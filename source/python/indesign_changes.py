"""indesign.take_word_changes(): the work behind it, read when it is first called.

The tracked changes of a Word file, written into the text that was set from it. Each is looked for by the words it stands between, and all
of them are found before one is written. What stands above take_word_changes is Python alone and can be run without InDesign.
"""

import bisect
import collections
import json
import pathlib
import unicodedata

MOST = 20           # the lines of each kind that print() shows
_ASIDE = frozenset((0xFFFC, 0xFEFF, 0x04, 0x16, 0x03, 0x07, 0x08, 0xAD, 0x200B, 0x200C, 0x200D, 0x2060))      # no words: looked past
_HOLDS = {0xFFFC: 'an anchored object', 0x04: 'a footnote', 0x16: 'a table', 0xFEFF: 'a note, an index mark or the end of a hyperlink'}
_TYPED = {one: said for said, all_of in (("'", (0x2018, 0x2019, 0x201A, 0x201B)), ('"', (0x201C, 0x201D, 0x201E, 0x201F, 0xAB, 0xBB)),
                                         ('-', (0x2010, 0x2011, 0x2012, 0x2013, 0x2014, 0x2015, 0x2212)), ('~', (0x301C, 0xFF5E))) for one in all_of}
_CAME, _GONE = ('inserted', 'moved_here'), ('deleted', 'moved_away')

# begin, end: in the words as they were before the changes; to, until: in the words as they are with them. like: 'before' when a paragraph that
# was put in looks as the one in front of it.
Edit = collections.namedtuple('Edit', 'begin end to until author like')
Change = collections.namedtuple('Change', 'state page was now around author why')


class Text:
    """One text of the Word file - its body, a cell, a note: the words before the changes and after them, and the edits between the two."""

    def __init__(self):
        self.before, self.after, self.edits, self._open, self._styles = '', '', [], None, []

    def add(self, words, state, author, style):
        if not words:
            return
        if state == 'same':
            self.close(style)
        elif self._open is None:
            self._open = [len(self.before), len(self.after), [], style if state == 'came' else None]
        elif state == 'came' and self._open[3] is None:
            self._open[3] = style
        if state != 'same' and author and author not in self._open[2]:
            self._open[2].append(author)
        if state != 'came':
            self.before += words
        if state != 'gone':
            self.after += words

    def close(self, style=None):
        if self._open is not None:
            begin, to, authors, own = self._open
            whole = self.after[to:].endswith('\r') and begin == len(self.before)
            ahead = self._styles[-1] if self._styles else None
            self.edits.append(Edit(begin, len(self.before), to, len(self.after), ', '.join(authors),
                                   'before' if whole and own == ahead and own != style else 'behind'))
            self._open = None

    def ends(self, style, state):
        if state == 'same':
            self._styles.append(style)


def _state(changes):
    kinds = [one['kind'] for one in changes or ()]
    came, gone = any(kind in _CAME for kind in kinds), any(kind in _GONE for kind in kinds)
    author = next((one.get('author') for one in reversed(changes or ()) if one['kind'] != 'look'), None)
    return ('never' if came and gone else 'came' if came else 'gone' if gone else 'same'), author


def texts_of(items):
    """The texts of an answer of kesReadOffice with "revisions":"both", and the words of which the look alone was changed."""
    out, looks = collections.OrderedDict(), []
    for item in items:
        if item['kind'] != 'paragraph':
            continue
        text, style = out.setdefault(item.get('in'), Text()), item.get('style')
        for run in item.get('runs') or ([{'text': item['text']}] if item.get('text') else []):
            state, author = _state(run.get('changes'))
            if state != 'never':
                text.add(run.get('text') or '', state, author, style)
            if state == 'same' and run.get('changes'):
                looks.append(run.get('text') or '')
        state, author = _state(item.get('end_changes'))
        if state != 'never':
            text.add('\r', state, author, style)
        text.ends(style, state)
    for text in out.values():
        text.close()
    return list(out.values()), looks


def folded(words):
    """The words as they are compared - quotation marks and dashes of one kind, one end for several empty paragraphs - and the place of each
    letter in them. Spaces are left as they are: a change may be of nothing else."""
    kept, places = [], []
    for place, letter in enumerate(words):
        if ord(letter) in _ASIDE:
            continue
        if letter in '\r\n':
            if kept and kept[-1] == '\r':
                continue
            said = '\r'
        elif letter.isspace():
            said = ' '
        else:
            if kept and unicodedata.combining(letter):
                whole = unicodedata.normalize('NFC', kept[-1] + letter)
                if len(whole) == 1:                 # (an accent that is written as a character of its own)
                    kept[-1] = whole
                    continue
            said = unicodedata.normalize('NFKC', letter.translate(_TYPED)).translate(_TYPED)
        for one in said:
            kept.append(one)
            places.append(place)
    if not kept or kept[-1] != '\r':                # (the end of the last paragraph, which Word writes and InDesign does not)
        kept.append('\r')
        places.append(len(words))
    return ''.join(kept), places + [len(words)]


def _spots(pattern, ahead, texts):
    out = []
    for number, (words, _) in enumerate(texts):
        at = words.find(pattern)
        while at >= 0 and len(out) < 50:
            out.append((number, at + ahead))
            at = words.find(pattern, at + 1)
    return out


def _enough(pattern, whole):
    return pattern == whole or sum(one.isalnum() for one in pattern) >= 6


def spots_of(words, begin, end, texts, one_side=False):
    """Where words[begin:end] stands in the texts, by what is around it: more of that until one place is left."""
    first, last = words.rfind('\r', 0, begin) + 1, words.find('\r', end)

    def ask(ahead, behind, inside=False):
        ahead = min(ahead, begin - first if inside else begin)
        behind = min(behind, max(0, last - end)) if inside else behind
        pattern = words[begin - ahead:end + behind]
        if pattern == words:                        # (a cell, a note: one that says just that, if there is one)
            alike = [(number, ahead) for number, one in enumerate(texts) if one[0] == words]
            if alike:
                return alike
        return _spots(pattern, ahead, texts) if _enough(pattern, words) else []
    if one_side:
        sides = ((40, 0), (0, 40), (20, 0), (0, 20))
        return next((found for found in (ask(*one, True) for one in sides) if len(found) == 1), [])
    several = ask(24, 24)
    if len(several) == 1:
        return several
    if several:
        for size in (48, 96, 200, 400, 800):
            for found in (ask(size, size), ask(size, 24), ask(24, size)):
                if len(found) == 1:
                    return found
                several = found if 0 < len(found) < len(several) else several
        return several
    # (What is around the paragraph may be otherwise in the layout: no more than the paragraph, then less of that.)
    for one in ((200, 200), (24, 24), (24, 8), (8, 24), (12, 12), (8, 8)):
        several = ask(*one, True)
        if several:
            return several
    return several


Found = collections.namedtuple('Found', 'state text begin end spots')


def find(text, holders):
    """Each edit of one text of the file: 'here' and its place in which of the holders (folded texts), 'already', 'several', 'nowhere', 'empty'."""
    before, at_before = folded(text.before)
    after, at_after = folded(text.after)
    out = []
    for edit in text.edits:
        begin, end = (bisect.bisect_left(at_before, place) for place in (edit.begin, edit.end))
        to, until = (bisect.bisect_left(at_after, place) for place in (edit.to, edit.until))
        if begin == end and to == until:
            out.append(Found('empty', 0, 0, 0, ()))
            continue
        spots = spots_of(before, begin, end, holders)
        if not spots:
            if spots_of(after, to, until, holders):
                out.append(Found('already', 0, 0, 0, ()))
                continue
            # (By one side alone: not a word that stands there twice - the one that stays would be taken for the one that goes.)
            gone = before[begin:end]
            twice = before.endswith(gone, 0, begin) or before.startswith(gone, end)
            spots = spots_of(before, begin, end, holders, True) if end > begin and not twice else []
        if len(spots) == 1:
            out.append(Found('here', spots[0][0], spots[0][1], spots[0][1] + end - begin, spots))
        else:
            out.append(Found('several' if spots else 'nowhere', 0, 0, end - begin, spots))
    # (One of several: the one that stands between those before it and behind it, as the changes do in the file.)
    for number, one in enumerate(out):
        if one.state == 'several':
            ahead = next((other for other in reversed(out[:number]) if other.state == 'here'), None)
            behind = next((other for other in out[number + 1:] if other.state == 'here'), None)
            between = [spot for spot in one.spots if (ahead or behind) and (ahead is None or spot[0] == ahead.text and spot[1] >= ahead.end)
                       and (behind is None or spot[0] == behind.text and spot[1] + one.end <= behind.begin)]
            edit = text.edits[number]
            if len(between) == 1:
                out[number] = Found('here', between[0][0], between[0][1], between[0][1] + one.end, between)
            elif len(spots_of(after, bisect.bisect_left(at_after, edit.to), bisect.bisect_left(at_after, edit.until), holders)) == 1:
                out[number] = Found('already', 0, 0, 0, ())
    return out


def _quoted(text, edit):
    """...the words [-that were there-]{+that are+} and what is behind them..."""
    was, now = text.before[edit.begin:edit.end], text.after[edit.to:edit.until]
    ahead, behind = text.before[max(0, edit.begin - 25):edit.begin], text.before[edit.end:edit.end + 25]
    said = ahead + ('[-%s-]' % _short(was) if was else '') + ('{+%s+}' % _short(now) if now else '') + behind
    return said.replace('\r', ' / ').replace('\n', ' / ').strip()


def _short(words):
    return words if len(words) <= 60 else words[:40] + ' ... ' + words[-15:]


class Taken(list):
    """The changes, one after the other as in the file. Each: state ('written', 'there already', 'not found', 'more than once', 'left'), page (where it
    stood), was, now, around (the words with the change in them), author, why. print() names those to look at."""
    name, notes = '', ()

    def __str__(self):
        count = collections.Counter(one.state for one in self)
        pages = list(dict.fromkeys(one.page for one in self if one.state == 'written' and one.page))
        said = []
        for state in ('written', 'there already', 'not found', 'more than once', 'left'):
            if count[state]:
                named = ' (p.%s%s)' % (', '.join(pages[:30]), ', ...' if len(pages) > 30 else '') if state == 'written' and pages else ''
                said.append('%d %s%s' % (count[state], state if state in ('written', 'there already') else state.upper(), named))
        lines = ['%d change(s) in %s: %s' % (len(self), self.name, ', '.join(said) or 'nothing to take over')]
        for state in ('not found', 'more than once', 'left'):
            some = [one for one in self if one.state == state]
            lines += ['  %s: %s%s%s' % (state.upper(), one.around, ' - ' + one.why if one.why else '', ' (%s)' % one.author if one.author else '')
                      for one in some[:MOST]]
            if len(some) > MOST:
                lines.append('  (and %d more: the answer is a list)' % (len(some) - MOST))
        return '\n'.join(lines + ['  ' + note for note in self.notes])

    __repr__ = __str__


def _items(ask, path, question):
    """All the items of an answer, and its last part."""
    items, begin = [], 1
    while True:
        answer = json.loads(ask(str(path), json.dumps(dict(question, **{'from': begin}))))
        if not answer.get('ok', True):
            raise ValueError('indesign.take_word_changes(): %s' % json.dumps(answer.get('error') or answer, ensure_ascii=False)[:300])
        items += answer['items']
        if not answer['more']:
            return items, answer
        if not answer['items']:
            raise ValueError('indesign.take_word_changes(): %s was not read to its end (%s)' % (path.name, (answer.get('stopped') or {}).get('why')))
        begin = answer['items'][-1]['n'] + 1


# ---- in InDesign ----

def _stories(host, target):
    kind = type(target).__name__
    if kind == 'Document':
        return target, list(target.stories)
    story = target if kind == 'Story' else getattr(target, 'parentStory', None)
    if type(story).__name__ != 'Story':
        raise ValueError('indesign.take_word_changes() writes into the text of a document, a story, a text frame or a stretch of text - not %r' % (target,))
    return host._document_of(story), [story]


def _style(document, style):
    if not isinstance(style, str):
        return style
    there = [one for one in document.allCharacterStyles if one.name == style]
    if not there:
        raise ValueError('indesign.take_word_changes(style=...): this document has no character style "%s" - it has: %s'
                         % (style, ', '.join(one.name for one in document.allCharacterStyles)))
    return there[0]


def _page(holder, place, length):
    if not length:
        return None
    frames = holder.characters[min(place, length - 1)].parentTextFrames
    page = getattr(frames[0], 'parentPage', None) if frames else None
    return page.name if page is not None else None


def _write(holder, words, begin, end, new, like):
    """The change itself. Answers where the new words stand."""
    if end > begin:
        letters = holder.characters.itemByRange(begin, end - 1)
        if new:
            letters.contents = new
        else:
            letters.remove()
    elif like == 'before' and begin > 0 and words[begin - 1] == '\r':
        holder.insertionPoints[begin - 1].contents = '\r' + new[:-1]       # (at the end of the paragraph in front: it looks as that one does)
    else:
        holder.insertionPoints[begin].contents = new
    return begin, begin + len(new)


class _Signed:
    """InDesign signs a tracked change with app.userName: while one is written that is the name the change has in Word, and afterwards the person's own."""

    def __init__(self, host):
        self.host, self.own = host, host.app.userName
        self.now, self.names, self.refused = self.own, [], ''

    def by(self, name):
        name = (name or '').strip() or self.own
        if name == self.now or self.refused:
            return
        try:
            if self.now == self.own:
                self.host.app.userName = self.own       # (refused where no name was ever given, which could not be put back; and while a story is checked out)
        except self.host.Error as error:
            self.refused = str(error).splitlines()[0]
            return
        try:
            self.host.app.userName = self.now = name
        except self.host.Error:                         # (a name InDesign does not take)
            self.back()
            return
        if name != self.own and name not in self.names:
            self.names.append(name)

    def back(self):
        if self.now != self.own:
            self.host.app.userName = self.now = self.own

    def said(self):
        if self.names:
            return ['tracked under the names they have in Word, dated now: ' + ', '.join(self.names[:10]) + (', ...' if len(self.names) > 10 else '')]
        return ['tracked as %s, not under the names they have in Word - app.userName cannot be written now: %s' % (self.own, self.refused)] if self.refused else []


def _not_taken(path, ask, looks, comments):
    notes = []
    if looks:
        notes.append('not taken over: %d change(s) of the look of words alone: %s' % (len(looks), ', '.join('"%s"' % _short(one) for one in looks[:5])))
    other = collections.Counter()
    for one in _items(ask, path, {'ask': 'revisions'})[0]:
        if one['of'] not in ('text', 'notes'):
            other['in its ' + one['of']] += 1
        elif one['what'] not in ('text', 'paragraph'):
            other['of a ' + one['what']] += 1
    if other:
        notes.append('not taken over: ' + ', '.join('%d %s' % (count, what) for what, count in other.items())
                     + ' - app.kesReadOffice(path, \'{"ask":"revisions"}\') tells them')
    if comments:
        notes.append('%d comment(s) beside the changes: app.kesReadOffice(path, \'{"ask":"comments"}\')' % comments)
    return notes


def take_word_changes(host, target, file, style, notes, track):
    document, stories = _stories(host, target)
    ask, path = getattr(host.app, 'kesReadOffice', None), pathlib.Path(str(file))
    if ask is None:
        raise ValueError('indesign.take_word_changes(): this build of the plug-in holds no reader of Word files (app.kesReadOffice)')
    style = _style(document, style) if style is not None else None
    items, answer = _items(ask, path, {'ask': 'text', 'revisions': 'both'})
    texts, looks = texts_of(items)
    comments = (answer.get('elsewhere') or {}).get('comments', 0)
    more, looked = texts_of(_items(ask, path, {'ask': 'notes', 'revisions': 'both'})[0])
    texts, looks = texts + more, looks + looked

    holders = host._carried('indesign_word')._texts(stories)
    there = [folded(words) for _, words in holders]
    found = [(text, edit, one) for text in texts for edit, one in zip(text.edits, find(text, there) if text.edits else ())]
    out, todo = [None] * len(found), []
    for number, (text, edit, one) in enumerate(found):
        was, now = text.before[edit.begin:edit.end], text.after[edit.to:edit.until]
        change = Change('not found', None, was, now, _quoted(text, edit), edit.author, '')
        if one.state == 'here':
            holder, words, places = holders[one.text] + (there[one.text][1],)
            if one.end > one.begin:
                begin, end = places[one.begin], min(places[one.end - 1] + 1, len(words))
            else:
                begin = end = places[one.begin - 1] + 1 if one.begin else places[0]
            holds = [_HOLDS[ord(letter)] for letter in words[begin:end] if ord(letter) in _HOLDS]
            page = _page(holder, begin, len(words))
            if words[begin:end] == now:
                change = change._replace(state='there already', page=page)
            elif holds:
                change = change._replace(state='left', page=page, why='p.%s: %s stands in these words' % (page, holds[0]))
            else:
                change = change._replace(state='written', page=page)
                todo.append((one.text, begin, end, number, edit.like))
        elif one.state == 'already':
            change = change._replace(state='there already')
        elif one.state == 'several':
            pages = [_page(holders[text_number][0], there[text_number][1][at], len(holders[text_number][1])) for text_number, at in one.spots[:6]]
            change = change._replace(state='more than once', why='%d places: p.%s' % (len(one.spots), ', '.join(dict.fromkeys(str(page) for page in pages))))
        elif one.state == 'empty':
            change = change._replace(state='left', why='an empty paragraph, or a character that is no word')
        out[number] = change

    todo.sort(key=lambda one: one[:3], reverse=True)
    with host.undo_step('Changes of ' + path.name):
        tracked, signed = [], _Signed(host)
        story_of = {which: holder.id if type(holder).__name__ == 'Story' else holder.texts[0].parentStory.id
                    for which, holder in ((which, holders[which][0]) for which in {one[0] for one in todo})}
        try:
            tracks = set()
            for number in set(story_of.values()):
                story = document.stories.itemByID(number)
                if track and not story.trackChanges:
                    story.trackChanges = True
                    tracked.append(story)
                if story.trackChanges:
                    tracks.add(number)
            last = None
            for which, begin, end, number, like in todo:
                holder, words = holders[which]
                change = out[number]
                if last is not None and last[0] == which and end > last[1]:
                    out[number] = change._replace(state='left', why='another change stands in the same words')
                    continue
                last = which, begin
                signed.by(change.author if story_of[which] in tracks else None)
                try:
                    begin, end = _write(holder, words, begin, end, change.now, like)
                    if style is not None and end > begin:
                        holder.characters.itemByRange(begin, end - 1).appliedCharacterStyle = style
                    if notes:
                        note = holder.insertionPoints[end].notes.add()
                        note.texts[0].contents = '%s%s' % ('was: ' + change.was.replace('\r', ' / ') if change.was else 'put in',
                                                           ' (%s)' % change.author if change.author else '')
                except host.Error as error:
                    out[number] = change._replace(state='left', why=str(error).splitlines()[0])
        finally:
            signed.back()
            for story in tracked:
                story.trackChanges = False
    taken = Taken(out)
    taken.name, taken.notes = path.name, signed.said() + _not_taken(path, ask, looks, comments)
    return taken
