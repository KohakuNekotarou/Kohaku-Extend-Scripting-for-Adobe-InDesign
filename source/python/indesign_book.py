"""indesign.each_chapter(), change_text() and find_text(): the work behind them, read when one is first called."""

import difflib
import os
import pathlib
import time
import unicodedata


class _TakeBack(Exception):
    pass


# What came of a chapter, in the order it is told.
SAVED, WOULD, BLOCKED, OPEN, SAME, NOT_SAVED, FAILED, HALF, NOT_OPENED, NOT_REACHED = (
    'saved', 'would change', 'would change and COULD NOT BE SAVED', 'changed and left open, NOT SAVED', 'unchanged', 'NOT SAVED',
    'FAILED and left as it was', 'FAILED AFTER THE FUNCTION HAD SAVED IT', 'NOT OPENED', 'NOT REACHED')
ORDER = (SAVED, WOULD, BLOCKED, OPEN, SAME, NOT_SAVED, FAILED, HALF, NOT_OPENED, NOT_REACHED)
MOST = 12           # lines of one kind in the summary
_TOLD = set()       # (a chapter's file, a note) once told: told again, it is named and no more
_LISTED = {}        # a book's file, or a list's first: the names of the paragraph styles its contents are made from


class Chapter:
    """What came of one chapter: name, what ('saved', 'unchanged', ...), value (what the function answered), why, notes, pages (how many
    more it has now), headings (what the contents list and is otherwise now: (its words, its page, its words now, its page now), None
    where there is none)."""

    def __init__(self, name):
        self.name, self.what, self.value, self.why, self.notes, self.pages, self.headings = name, NOT_REACHED, None, '', [], 0, []
        self.told = set()           # of the notes, those an earlier call has told
        self.looked = None          # what a change can break was looked for: its headings too (True), without them (False), not (None)

    def __repr__(self):
        return self.name + ': ' + self.what + (' (%r)' % (self.value,) if self.value is not None else '') + (' - ' + self.why if self.why else '')


class Chapters(list):
    """A Chapter for each of the book, in its order. Printed it is a summary: those that came out alike are named together."""

    def __init__(self, title, count, tried):
        super().__init__()
        self.title, self.count, self.tried, self.seconds, self.last, self.alone, self.printed = title, count, tried, 0.0, [], '', False

    def __str__(self):
        return repr(self).split('\n')[0] + ' (all of it stands above)' if self.printed else repr(self)

    def _named(self, some):
        at = {id(one): n for n, one in enumerate(self)}
        runs = []
        for one in some:
            if runs and at[id(one)] == at[id(runs[-1][1])] + 1:
                runs[-1][1] = one
            else:
                runs.append([one, one])

        return ', '.join(_short(a.name) if a is b else _short(a.name) + (', ' if at[id(b)] == at[id(a)] + 1 else ' - ') + _short(b.name) for a, b in runs)

    @staticmethod
    def _alike(some, key):
        groups = {}
        for one in some:
            groups.setdefault(key(one), []).append(one)
        return list(groups.items())

    @staticmethod
    def _answer(value, several):
        """What the function gave, for a line of chapters it gave the same: no number that could be read as theirs."""
        if value is None:
            return ''
        if isinstance(value, Changed):
            return ', ' + value.places(several)
        return ', fix answered ' + repr(value)[:80] + (' for each' if several else '')

    def __repr__(self):
        counts = [(what, sum(one.what == what for one in self)) for what in ORDER]
        lines = ['%s: %d chapter%s in %.0f s - %s' % (self.title, self.count, '' if self.count == 1 else 's', self.seconds,
                                                     ', '.join('%d %s' % (count, what) for what, count in counts if count) or self.alone or 'none looked at')]
        if self.tried and any(one.what in (WOULD, BLOCKED) for one in self):
            lines[0] += '. A TRY: nothing was saved - save=True does it'
        for what in ORDER:
            some = [one for one in self if one.what == what]
            groups = self._alike(some, lambda one: (self._answer(one.value, False), one.why))
            if len(groups) > MOST:          # (each its own answer: the names, and the answers are in the list itself)
                groups = [((None, why), alike) for why, alike in self._alike(some, lambda one: one.why)]
            for (value, why), alike in groups:
                value = ', fix answered each its own (.value)' if value is None else self._answer(alike[0].value, len(alike) > 1)
                lines.append('  %s%s%s: %s' % (what, value, ' - ' + why if why else '', self._named(alike)))
        notes = self._alike([(one, note) for one in self for note in one.notes if note not in one.told], lambda pair: pair[1])
        for note, alike in notes[:2 * MOST]:
            lines.append('  [!] %s: %s' % (self._named([pair[0] for pair in alike]), note))
        if len(notes) > 2 * MOST:
            lines.append('  [!] +%d more: a chapter\'s .notes' % (len(notes) - 2 * MOST))
        # (only what was: a chapter whose fix raised is not among them, nor headings that no contents tells from the text)
        looked = [one for one in self if one.looked is not None and one.what in (SAVED, WOULD, OPEN, BLOCKED, NOT_SAVED)]
        if looked:
            headed = [one for one in looked if one.looked]
            unsaved = [one for one in looked if one.what in (OPEN, NOT_SAVED)]
            lines.append('  looked for in the %d that %schanged%s, and told here where there is any: text over its frame or its cell, pink boxes%s' % (
                len(looked), 'would have ' if self.tried else '', ' (%s too, not saved)' % self._named(unsaved) if unsaved and not self.tried else '', '' if not headed else ', a heading of the contents left last on its page'
                + (' (that not in %s)' % self._named([one for one in looked if not one.looked]) if len(headed) < len(looked) else '')))
        # (told before: of the chapters this call changed)
        told = self._alike([(one, note.split(' - ')[0]) for one in self if one.what != SAME for note in one.notes if note in one.told],
                           lambda pair: pair[1])
        if told:
            lines.append('  [!] as told before: ' + '; '.join(self._named([pair[0] for pair in alike]) + ' ' + note for note, alike in told[:MOST])
                         + (' +%d more' % (len(told) - MOST) if len(told) > MOST else ''))
        # (not what a file that cannot be written would have had)
        numbers = [one.value for one in self if one.what != NOT_SAVED and isinstance(one.value, (int, float)) and not isinstance(one.value, bool)]
        if len(numbers) > 1:
            changed = all(isinstance(number, Changed) for number in numbers)
            lines.append(('  in all: %s place' + ('' if sum(numbers) == 1 else 's') if changed else '  the answers of fix added up: %s') % sum(numbers))
        longer = [one for one in self if one.pages and one.what != NOT_SAVED]
        if longer:
            lines.append('  pages: ' + ', '.join('%s %+d' % (self._named([one]), one.pages) for one in longer)
                         + (' - the chapters after it move by as many' if self.tried else ''))
        moved = [(one, heading) for one in self if one.what != NOT_SAVED for heading in one.headings]
        if moved:
            lines.append('  headings the contents list, now otherwise: ' + '; '.join(
                '%s %s' % (self._named([one]), _heading(*heading)) for one, heading in moved[:MOST])
                + (' +%d more: a chapter\'s .headings' % (len(moved) - MOST) if len(moved) > MOST else ''))
        return '\n'.join(lines + ['  ' + line for line in self.last])


def _heading(was, page, now, page_now):
    def said(words, on):
        return '"%s" %s' % (words if len(words) <= 40 else words[:40] + '...', 'p.' + on if on else 'in text that does not fit')

    if was is None:
        return 'NEW ' + said(now, page_now)
    if now is None:
        return 'GONE ' + said(was, page)
    if was != now:
        return said(was, page) + ' -> ' + said(now, page_now)
    return said(was, page) + ' -> ' + ('p.' + page_now if page_now else 'in text that does not fit')


def _short(name):
    return name[:-5] if name.lower().endswith('.indd') else name


def _key(file):
    return os.path.normcase(os.path.abspath(str(file)))


def _words(error):
    text = ' '.join(str(error).split())
    return text if len(text) <= 240 else text[:240] + ' ...'


def _open_one(host, path):
    key, own, documents = _key(path), os.path.basename(str(path)).lower(), host.app.documents
    for document, (name,) in zip(documents, host.read(documents, 'name')) if len(documents) else ():
        if name.lower() == own and document.saved and _key(document.fullName) == key:
            return document
    return None


def _on(item):
    page = getattr(item, 'parentPage', None)
    return 'p.' + page.name if page is not None else 'the pasteboard'


def _tables(document):
    """Its tables, a collection for each depth: those in the text and in its footnotes, those in their cells, and so on."""
    if not len(document.stories):
        return
    stories = document.stories.everyItem()
    for tables in (stories.tables.everyItem(), stories.footnotes.everyItem().texts.everyItem().tables.everyItem()):
        while len(list(tables)):
            yield tables
            tables = tables.cells.everyItem().tables.everyItem()


def _overset(host, document):
    """{what does not fit - a story's id, or a cell's table and name: (its page, what and where it is)}."""
    over = {}
    for story, runs in host.read(document.stories, 'id', 'overflows'):
        if runs:
            text = document.stories.itemByID(story)
            frames = text.textContainers
            if frames:
                # (a frame too small for a line holds no place of the text)
                ends = next((frame.insertionPoints[-1].index for frame in reversed(frames) if len(frame.insertionPoints)), 0)
                left = text.insertionPoints[-1].index - ends
                words = ' '.join(str(text.characters.itemByRange(ends, ends + min(left, 16) - 1).contents).split()) if left > 0 else ''
                over[story] = _on(frames[-1]), '%s %d: %d character(s) over%s' % (
                    type(frames[-1]).__name__, frames[-1].id, left, ', "%s%s"' % (words, '...' if left > 16 else '') if words else '')
    for table in (table for tables in _tables(document) for table in tables):
        for name, runs in host.read(table.cells, 'name', 'overflows'):
            if runs:
                frames = table.storyOffset.parentTextFrames
                over[table.id, name] = _on(frames[0]) if frames else 'in text that does not fit', 'cell %s of Table %d' % (name, table.id)
    return over


def _pink(host, document):
    """({(the page, the font): the characters} that their font has no glyph for, which InDesign draws as pink boxes; {the id of a story
    that could not be read, something of it not fitting where it stands: why})."""
    boxes, unread = {}, {}
    for story in document.stories:
        try:
            found = story.kesMissingGlyphs
        except host.Error as error:
            unread[story.id] = _words(error)
            continue
        for one in found:
            page = getattr(one.parentTextFrames[0], 'parentPage', None) if one.parentTextFrames else None
            font = one.appliedFont
            boxes.setdefault(('p.' + page.name if page is not None else 'the pasteboard',
                              str(getattr(font, 'fullName', font)).replace('\t', ' ')), []).append(str(one.contents))
    return boxes, unread


def _glyphs(host, chapter, document, before, changed):
    boxes, unread = _pink(host, document)
    count, (were, unread_before) = sum(map(len, boxes.values())), before
    were, whole = sum(map(len, were.values())), not unread_before
    if count:
        where = ['%s "%s" in %s' % (page, ''.join(dict.fromkeys(letters))[:20], font) for (page, font), letters in boxes.items()]
        chapter.notes.append('%d character(s) drawn as PINK BOXES, their font having no glyph for them%s: %s%s' % (
            count, ' - %d of them new' % (count - were) if whole and count > were else '', '; '.join(where[:3]), '; ...' if len(where) > 3 else ''))
    if not changed:
        return
    notes = [story for story, why in unread.items() if 'a footnote or other content' in why]
    for say, some in (('a footnote or other content does not fit where it stands any more', [one for one in notes if one not in unread_before]),
                      ('a footnote or other content that did not fit before either', [one for one in notes if one in unread_before])):
        if some:
            chapter.notes.append('%s (%s)' % (say, ', '.join(dict.fromkeys(_begins(document, one) for one in some[:MOST]))))
    if unread:
        chapter.notes.append('PINK BOXES NOT LOOKED FOR in what does not fit: the text that begins on %s' % ', '.join(
            dict.fromkeys(_begins(document, one) for one in list(unread)[:MOST])) + (' +%d more' % (len(unread) - MOST) if len(unread) > MOST else ''))


def _begins(document, story):
    frames = document.stories.itemByID(story).textContainers
    return _on(frames[0]) if frames else 'no page'


def _last_there(host, paragraph):
    """Whether a heading is the last of its frame or its column, what it stands over being in the next - and not sent there by its own style."""
    after = paragraph.insertionPoints[-1]
    here, there = paragraph.insertionPoints[0].parentTextFrames, after.parentTextFrames
    if not here or paragraph.contents[-1:] != '\r':
        return False
    if there and there[0].id == here[0].id:
        if here[0].textFramePreferences.textColumnCount < 2 or paragraph.parentStory.storyPreferences.storyOrientation != host.StoryHorizontalOrVertical.HORIZONTAL:
            return False
        if after.baseline >= paragraph.insertionPoints[0].baseline:
            return False
    return after.paragraphs[0].startParagraph == host.StartParagraph.ANYWHERE


def _headings(host, document, listed, last=None):
    """[(the words, the page's name)] of what the contents list, in the order of the text. last: a list for those left the last of their
    page, each with how many of the same words stand before it."""
    if not listed or not len(document.stories):
        return []
    paragraphs = document.stories.everyItem().paragraphs.everyItem()
    made = host.StoryTypes.TOC_STORY, host.StoryTypes.INDEXING_STORY
    found = []
    for paragraph, (style, kind) in zip(paragraphs, host.read(paragraphs, 'appliedParagraphStyle.name', 'parentStory.storyType')):
        words = ' '.join(str(paragraph.contents).split()) if style in listed and kind not in made else ''
        if words:
            frames = paragraph.insertionPoints[0].parentTextFrames
            found.append((words, getattr(getattr(frames[0], 'parentPage', None), 'name', '') if frames else ''))
            if last is not None and _last_there(host, paragraph):
                last.append(found[-1] + (sum(one == words for one, _ in found[:-1]),))
    return found


def _otherwise(was, now):
    """What a list of headings has otherwise than one before it: (the words, the page, the words now, the page now)."""
    out = []
    for what, a, a_end, b, b_end in difflib.SequenceMatcher(None, [words for words, _ in was], [words for words, _ in now], False).get_opcodes():
        for n in range(max(a_end - a, b_end - b)):
            before, after = (was[a + n] if a + n < a_end else (None, None)), (now[b + n] if b + n < b_end else (None, None))
            if before != after:
                out.append(before + after)
    return out


def _locked(document):
    """{the name of a locked layer with text on it: that text}."""
    return {layer.name: tuple(layer.textFrames.everyItem().contents) for layer in document.layers if layer.locked and len(layer.textFrames)}


def _not_there(host, chapter, document, locked_before):
    status = host.FontStatus
    gone = sorted({name.replace('\t', ' ') for name, now in host.read(document.fonts, 'name', 'status')
                   if now in (status.NOT_AVAILABLE, status.SUBSTITUTED)})
    if gone:
        chapter.notes.append('font not on this PC - its lines can break otherwise here than where it is: ' + ', '.join(gone))
    lost = []
    for link, (name, now) in zip(document.links, host.read(document.links, 'name', 'status')):
        if now == host.LinkStatus.LINK_MISSING:
            page = getattr(link.parent, 'parentPage', None) if len(lost) < MOST else None
            lost.append('"%s"%s' % (name, ' (p.%s)' % page.name if page is not None else ''))
    if lost:
        chapter.notes.append('placed file(s) not there: ' + ', '.join(lost[:MOST]) + (' +%d more' % (len(lost) - MOST) if len(lost) > MOST else ''))
    chapter.notes.extend(getattr(chapter.value, 'notes', ()))
    # (not of a layer whose text the function did change, and not when it was change_text, which says what it left)
    locked = [] if isinstance(chapter.value, Changed) else [name for name, text in _locked(document).items() if locked_before.get(name) == text]
    if locked:
        chapter.notes.append('text on a locked layer (%s) - Find/Change passes it by, and layer.locked = False lets it in' % ', '.join(locked))


def _fits(host, chapter, document, before):
    now = _overset(host, document)
    new = ['%s, %s' % where for one, where in now.items() if one not in before]
    if new:
        chapter.notes.append('text does not fit any more (%s)' % ('; '.join(new[:MOST]) + (' +%d more' % (len(new) - MOST) if len(new) > MOST else '')))
    old = [page for one, (page, _) in now.items() if one in before]
    if old:
        chapter.notes.append('text that did not fit before either (%s)' % ', '.join(dict.fromkeys(old)))


def _written(path):
    try:
        return os.stat(path).st_mtime_ns
    except OSError:
        return None


def _save(host, chapter, document, path):
    if document.converted:
        chapter.what, chapter.why = NOT_SAVED, ('made in an older InDesign: saved, it is a file of this one - document.save(File(path)) in '
                                                'the function does it')
        return
    try:
        document.save()
        chapter.what = SAVED
    except host.Error as error:
        chapter.what, chapter.why = NOT_SAVED, _words(error)


def _one(host, chapter, path, fix, save, listed):
    path = str(path)
    if not os.path.exists(path):
        chapter.what, chapter.why = NOT_OPENED, 'its file is not there'
        return
    # (one that cannot be written is tried: it is told of only when it would have changed)
    blocked = save and not os.access(path, os.W_OK)
    save = save and not blocked
    document = _open_one(host, path)
    was_open = document is not None
    was_modified = was_open and document.modified
    if not was_open:
        try:
            document = host.app.open(host.File(path), False)
        except host.Error as error:
            chapter.what, chapter.why = NOT_OPENED, _words(error)
            return
    changed, at = False, _written(path)
    try:
        before, count, pages = _overset(host, document), document.kesChangeCount, len(document.pages)
        locked, boxes = _locked(document), _pink(host, document)
        listed.update(name for style in document.tocStyles for name, in host.read(style.tocStyleEntries, 'name'))
        last_before = []
        headings = _headings(host, document, listed, last_before)

        def work():
            nonlocal changed
            chapter.value = fix(document)
            if not document.isValid:
                raise RuntimeError('the function closed the document - opening, saving and closing are done here')
            changed = document.kesChangeCount != count
            if changed:
                document.recompose()
                _fits(host, chapter, document, before)
                chapter.pages = len(document.pages) - pages
                last, were = [], {(words, nth) for words, _, nth in last_before}
                chapter.headings = _otherwise(headings, _headings(host, document, listed, last))
                for say, some in (('a heading is the last line of its page now, its text on the next, and was not before this change',
                                   [one for one in last if (one[0], one[2]) not in were]),
                                  ('a heading is the last line of its page, its text on the next, as it was before this change',
                                   [one for one in last if (one[0], one[2]) in were])):
                    if some:
                        chapter.notes.append(say + ': ' + '; '.join('"%s" p.%s' % one[:2] for one in some[:MOST])
                                             + (' +%d more' % (len(some) - MOST) if len(some) > MOST else ''))
                chapter.looked = bool(listed)
            _glyphs(host, chapter, document, boxes, changed)
            _not_there(host, chapter, document, locked)

        try:
            if was_open:                # (a step of undo: taken back whole when the function raises, and after a try)
                with host.undo_step('Each chapter'):
                    work()
                    if not save:
                        raise _TakeBack()
            else:
                work()
        except _TakeBack:
            pass
        if not changed:
            chapter.what = SAME
        elif blocked:
            chapter.what, chapter.why = NOT_SAVED, 'it would have changed, and its file is read-only'
        elif not save:
            chapter.what = WOULD
            if not os.access(path, os.W_OK):
                chapter.what, chapter.why = BLOCKED, 'its file is read-only'
        elif was_modified:
            chapter.what, chapter.why = OPEN, 'it was open with changes of its own, which a save would write too'
        else:
            _save(host, chapter, document, path)
    except Exception as error:
        chapter.what, chapter.why = FAILED, '%s: %s' % (type(error).__name__, _words(error))
    finally:
        if not was_open and document.isValid:
            document.close(host.SaveOptions.NO)
    if chapter.what != SAVED and _written(path) != at:
        if chapter.what == FAILED:
            chapter.what = HALF
        else:
            chapter.notes.append('THE FUNCTION SAVED IT ITSELF: its file is written')


def _several(names):
    names = [_short(name) for name in names]
    return ', '.join(names[:MOST]) + (' +%d more' % (len(names) - MOST) if len(names) > MOST else '')


def _references(host, book, out, files):
    """The contents, the index and the cross-references made to agree, with every chapter open, and the chapters that changed saved."""
    # (closed after its own work, each is opened again here: with thirty of them open, every opening, change and saving took twice as long)
    stand = []                  # (the document, its file, opened here, had changes of its own, its count of changes)
    try:
        for file in files:
            document = _open_one(host, file)
            mine = document is None
            if mine:
                try:
                    document = host.app.open(host.File(str(file)), False)
                except host.Error as error:
                    out.last.append('CONTENTS, INDEX AND CROSS-REFERENCES NOT MADE RIGHT: %s does not open - %s' % (os.path.basename(str(file)), _words(error)))
                    return
            stand.append((document, str(file), mine, not mine and document.modified, document.kesChangeCount))
        rows = book.kesUpdateReferences()
        kinds = {}
        for row in rows:
            if row[0] == 'updated':
                kinds[row[1]] = kinds.get(row[1], 0) + 1
        saved, unsaved = [], []
        for document, file, mine, modified, count in stand:
            if document.kesChangeCount == count or not document.modified:
                continue
            if modified:
                unsaved.append(document.name + ' (it was open with changes of its own)')
                continue
            try:
                document.save()
                saved.append(document.name)
            except host.Error as error:
                unsaved.append('%s (%s)' % (document.name, 'read-only' if not os.access(file, os.W_OK) else _words(error)))
        out.last.append('contents, index and cross-references: ' + (', '.join('%d %s' % (count, kind) for kind, count in kinds.items()) + ' made right'
                                                                    if kinds else 'nothing was out of date') + (', saved in ' + _several(saved) if saved else ''))
        if unsaved:
            out.last.append('[!] what they changed could NOT BE SAVED in: ' + ', '.join(unsaved))
        left = [row for row in rows if row[0] in ('left', 'failed')]
        for row in left[:MOST]:
            out.last.append('[!] still: ' + ' '.join(str(cell) for cell in row[1:] if cell))
        if len(left) > MOST:
            out.last.append('+%d more: book.kesCheckReferences()' % (len(left) - MOST))
    except host.Error as error:
        out.last.append('CONTENTS, INDEX AND CROSS-REFERENCES NOT MADE RIGHT: ' + _words(error))
    finally:
        for document, file, mine, modified, count in reversed(stand):
            if mine:
                document.close(host.SaveOptions.NO)


def _chapters(book):
    """(what a book or a list of files is called, [(a chapter's name, its file)]) - None for the second when it is neither."""
    if type(book).__name__ == 'Book':
        return book.name, [(content.name, content.fullName) for content in book.bookContents]
    if isinstance(book, (list, tuple)):
        return '%d files' % len(book), [(pathlib.Path(str(file)).name, pathlib.Path(str(file))) for file in book]
    return '', None


def each_chapter(host, book, fix, save, references):
    if fix is not None and not callable(fix):
        raise TypeError('indesign.each_chapter(book, fix): fix is a function that is given each document - not %r' % (fix,))
    if fix is None and not references:
        raise TypeError('indesign.each_chapter(book, fix): a function to do in each chapter, or references=True')
    title, chapters = _chapters(book)
    if chapters is None:
        raise TypeError('indesign.each_chapter(book, fix): an open book (app.books[0]) or a list of files - not %r' % (book,))
    if type(book).__name__ != 'Book':
        book = None
        if references:
            raise TypeError('indesign.each_chapter(): references=True is for a book, not for a list of files')
    out = Chapters(title, len(chapters), not save)
    if fix is None:
        out.alone = 'their contents, index and cross-references alone' if save else 'nothing was done'
    listed = _LISTED.setdefault(_key(book.fullName if book is not None else chapters[0][1]), set()) if chapters else set()
    preferences, begun = host.app.scriptPreferences, time.time()
    level = preferences.userInteractionLevel
    # (no question of a missing font or link stops it at the thirtieth chapter)
    preferences.userInteractionLevel = host.UserInteractionLevels.NEVER_INTERACT
    try:
        for name, _ in chapters if fix is not None else ():
            out.append(Chapter(name))
        for chapter, (_, path) in zip(out, chapters):
            _one(host, chapter, path, fix, save, listed)
            now = {(_key(path), note) for note in chapter.notes}
            chapter.told = {note for _, note in now & _TOLD}
            _TOLD.update(now)
            first = [one for one in out if one.what != NOT_REACHED]
            if len(first) == 3 and len(chapters) > 3 and all(one.what in (FAILED, HALF) and one.why == first[0].why for one in first):
                out.last.append('stopped: the function failed alike in the first three')
                break
        if book is not None and save:
            if any(one.what == SAVED and one.pages for one in out):
                if book.automaticPagination:
                    book.repaginate()
                    out.last.append('chapters got longer or shorter, and the book was paginated again: it ends on page '
                                    + book.bookContents[-1].documentPageRange.split('-')[-1])
                else:
                    out.last.append('[!] chapters got longer or shorter, and this book does not number its pages by itself: book.repaginate()')
            if references:
                _references(host, book, out, [path for _, path in chapters])
            elif any(one.what == SAVED for one in out):
                out.last.append('contents, index and cross-references were not looked at: each_chapter(book, None, save=True, references=True) makes them right')
            if book.modified:
                try:
                    book.save()
                except host.Error as error:
                    out.last.append('[!] THE BOOK FILE COULD NOT BE SAVED: ' + _words(error))
        elif references:
            out.last.append('references=True goes with save=True: not done in a try - book.kesCheckReferences() says what is out of date')
    except BaseException:           # (stopped by the person: what is saved by now is told all the same)
        out.seconds = time.time() - begun
        print(out)
        raise
    finally:
        preferences.userInteractionLevel = level
    out.seconds = time.time() - begun
    if any(one.what in (FAILED, HALF, NOT_OPENED) for one in out):
        # (said at once: a script that does not print the answer goes on as if every chapter were done)
        print(repr(out))
        out.printed = True
    return out


# ---- indesign.change_text() ------------------------------------------------------------------------------------------

# What Find/Change reads as something else than itself.
PLAIN = str.maketrans({'^': '^^', '\t': '^t', '\r': '^p', '\n': '^n'})
EVERYWHERE = {'caseSensitive': True, 'kanaSensitive': True, 'widthSensitive': True, 'wholeWord': False, 'includeFootnotes': True,
              'includeHiddenLayers': True, 'includeMasterPages': True, 'includeLockedLayersForFind': True, 'includeLockedStoriesForFind': True}
TELL = 300          # finds looked at one by one, for where they stand


def _kinds_said(kinds, locks):
    """'11 in text, 1 in tables; 1 of them on a locked layer' - '' for places all in plain text and open to all."""
    said = ', '.join('%d %s' % (count, kind) for kind, count in kinds.items()) if any(kind != 'in text' for kind in kinds) else ''
    of = ', '.join('%d %s%s' % (count, 'of them ' if said else '', lock) for lock, count in locks.items())
    return said + ('; ' if said and of else '') + of


def _count(kinds, kind):
    if kind:
        kinds[kind] = kinds.get(kind, 0) + 1


class Changed(int):
    """How many places indesign.change_text() changed. kinds: {what they stood in: how many}. locks: {'on a locked layer': how many of
    them}. notes: what it left, in words."""

    def __new__(cls, count, kinds, notes, locks=None):
        self = super().__new__(cls, count)
        self.kinds, self.notes, self.locks = kinds, notes, locks or {}
        return self

    def _where(self):
        return _kinds_said(self.kinds, self.locks)

    def places(self, each):
        """'12 places each (11 in text, 1 in tables)'."""
        where = self._where()
        return '%d place%s%s%s' % (self, '' if self == 1 else 's', ' each' if each else '', ' (%s)' % where if where else '')

    def __repr__(self):
        where = self._where()
        return '\n'.join(['%d changed%s' % (self, ': ' + where if where else '')] + ['  [!] ' + note for note in self.notes])


class _FindChange:
    """The settings of Find/Change: a person's, set aside for as long as others are needed."""
    NAMES = 'findTextPreferences', 'changeTextPreferences'

    def __init__(self, host):
        self.host, self.app = host, host.app

    def __enter__(self):
        self.were = [(name, getattr(self.app, name).properties) for name in self.NAMES]
        options = self.app.findChangeTextOptions
        self.options = {name: getattr(options, name) for name in EVERYWHERE}
        self._clear()
        for name, value in EVERYWHERE.items():
            setattr(options, name, value)
        return self.app

    def _clear(self):
        for name in self.NAMES:
            setattr(self.app, name, self.host.NothingEnum.NOTHING)

    def __exit__(self, *_):
        for name, value in self.options.items():
            setattr(self.app.findChangeTextOptions, name, value)
        self._clear()
        for name, were in self.were:
            settings = getattr(self.app, name)
            empty = settings.properties
            for key, value in were.items():
                if key not in ('parent', 'isValid') and value != empty.get(key):
                    setattr(settings, key, value)


def _lock(frame):
    """What keeps a person's hand off a frame: 'on a locked layer', 'in a locked frame', ''."""
    if frame is None:
        return ''
    return 'on a locked layer' if frame.itemLayer.locked else 'in a locked frame' if frame.locked else ''


def _stands(host, text):
    """(what a find stands in, its page in words, its frame)."""
    if type(text.parent).__name__ == 'Note':
        return 'in notes (Type > Notes)', _stands(host, text.parent.storyOffset)[1], None
    frames = text.parentTextFrames
    if not frames:
        return 'in text that does not fit', '', None
    frame = frames[0]
    page = getattr(frame, 'parentPage', None)
    where = 'p.' + page.name if page is not None else 'the pasteboard'
    if page is not None and type(page.parent).__name__ == 'MasterSpread':
        return 'on parent pages', 'the parent page ' + page.name, frame
    if not frame.itemLayer.visible:
        return 'on hidden layers', where, frame
    return {'Cell': 'in tables', 'Footnote': 'in footnotes', 'Endnote': 'in endnotes'}.get(type(text.parent).__name__, 'in text'), where, frame


def _no_text(host, document):
    """What a document says that is no text, read once for all that is looked for."""
    information = document.metadataPreferences
    values = [(name, getattr(information, name)) for name in ('documentTitle', 'author', 'description', 'keywords', 'jobName', 'copyrightNotice')]
    bookmarks = list(document.bookmarks)
    for bookmark in bookmarks:
        bookmarks.extend(bookmark.bookmarks)            # (those under it, looked at in their turn)
    items = [item for item in document.allPageItems if hasattr(item, 'objectExportOptions')]        # (a picture has none, its frame has)
    return {
        'information': [(name, value if isinstance(value, str) else ' '.join(map(str, value or ()))) for name, value in values],
        'sections': [(section.pageStart, str(section.marker)) for section in document.sections if section.marker],
        'variables': [(variable.name, str(variable.variableOptions.contents)) for variable in document.textVariables
                      if variable.variableType == host.VariableTypes.CUSTOM_TEXT_TYPE],
        'topics': [topic.name for index in document.indexes for topic in index.allTopics],
        'contents': [(style.name, str(style.title)) for style in document.tocStyles],
        'bookmarks': [bookmark.name for bookmark in bookmarks],
        'addresses': [(name, str(address)) for name, address in host.read(document.hyperlinkURLDestinations, 'name', 'destinationURL')],
        'alternative': [(item, str(words)) for item, (words,) in zip(items, host.read(items, 'objectExportOptions.customAltText')) if words]}


def _once(kept, name, read):
    """What read() gives, read once for a document: kept is its dict, None to read each time."""
    if kept is None:
        return read()
    if name not in kept:
        kept[name] = read()
    return kept[name]


def _elsewhere(host, document, find, kept=None):
    """What is no text, and says it too: Find/Change does not look there."""
    said, read = [], _once(kept, 'no text', lambda: _no_text(host, document))

    def some(one, more, names):
        names = [name for name in names if name]
        if names:
            said.append('%s %s%s' % (one if len(names) == 1 else more, ', '.join('"%s"' % name for name in names[:3]), ' +%d more' % (len(names) - 3) if len(names) > 3 else ''))

    said.extend('the file information (%s)' % name for name, value in read['information'] if find in value)
    said.extend('the section marker of p.' + page.name for page, marker in read['sections'] if find in marker)
    # (kept as Find/Change writes it: ^^ for ^)
    some('the text variable', 'the text variables', [name for name, contents in read['variables'] if find in contents or find.translate(PLAIN) in contents])
    some('the index topic', 'the index topics', [name for name in read['topics'] if find in name])
    some('the title of the contents style', 'the titles of the contents styles', [name for name, title in read['contents'] if find in title])
    some('the bookmark', 'the bookmarks', [name for name in read['bookmarks'] if find in name])
    some('the address of the hyperlink destination', 'the addresses of the hyperlink destinations', [name for name, address in read['addresses'] if find in address])
    pages = [getattr(item, 'parentPage', None) for item, words in read['alternative'] if find in words]
    if pages:
        said.append('the alternative text of %d object(s) (%s)' % (len(pages), ', '.join(dict.fromkeys('p.' + page.name if page is not None else 'the pasteboard' for page in pages))))
    return said


def _hidden(host, document, find, kept=None):
    """How many times the text stands in what a condition hides: Find/Change passes it by."""
    def read():
        if all(visible for visible, in host.read(document.conditions, 'visible')) or not len(document.stories):
            return []
        stories = document.stories.everyItem()
        return [str(words) for some in (stories, stories.footnotes.everyItem(), *(tables.cells.everyItem() for tables in _tables(document)))
                for words, in host.read(some.hiddenTexts.everyItem().texts.everyItem(), 'contents')]

    return sum(_bare(words).count(find) for words in _once(kept, 'hidden', read))


def _folded(text):
    """(the text without blanks and marks nobody sees, widths and capitals told alike; for each of its characters, the place of the one it was made of)."""
    out, at = [], []
    for n, one in enumerate(text):
        for character in unicodedata.normalize('NFKD', one).casefold():
            if not character.isspace() and unicodedata.category(character) not in ('Cc', 'Cf', 'Zs', 'Co'):
                out.append(character)
                at.append(n)
    return ''.join(out), at


def _bare(words):
    """A text without what stands in it unseen: the anchor of a note or an index entry, a discretionary hyphen. Find/Change reads over them."""
    return ''.join(one for one in str(words) if unicodedata.category(one) != 'Cf')


def _spelled_otherwise(host, document, find, change, kept=None, met=()):
    """[(as it is written, how many, the page of the first)] of places that read like what was looked for and are not it: a blank or an
    unseen mark in it, another width, other capitals. met: as Find/Change's own finds are written - "Mid(a note's anchor)ori" is one for
    'Midori'."""
    folded, _ = _folded(find)
    if len(folded) < 2 or not len(document.stories):
        return []

    def all_read():
        stories = document.stories.everyItem()
        return [(body, str(words)) + _folded(str(words))
                # (a cell's own contents stop where the cell is full: its text's go on)
                for some in (document.stories, stories.footnotes.everyItem(), *(tables.cells.everyItem().texts.everyItem() for tables in _tables(document)))
                for body, (words,) in zip(some, host.read(some, 'contents')) if len(str(words)) >= 2]

    said = {}
    for body, words, read, at in _once(kept, 'folded', all_read):
        n = read.find(folded)
        while n >= 0:
            end = n + len(folded)
            whole = end == len(read) or not unicodedata.combining(read[end])           # (not the "to" of a "do", which is it and a mark)
            there = words[at[n]:at[end - 1] + 1]
            if whole and there != find and there not in change and there not in met:
                said.setdefault(there, []).append((body, at[n]))
            n = read.find(folded, n + len(folded))
    out = []
    for there, places in said.items():
        body, n = places[0]
        try:
            _, page, _ = _stands(host, body.characters[n])
        except (host.Error, IndexError):
            page = ''
        shown = ''.join(one if one.isprintable() else '<U+%04X>' % ord(one) for one in there)
        out.append((shown, len(places), page))
    return out


def change_text(host, target, find, change, locked):
    for name, value in (('find', find), ('change', change)):
        if not isinstance(value, str):
            raise TypeError('indesign.change_text(document, find, change): %s is a text - not %r' % (name, value))
    if not find:
        raise ValueError('indesign.change_text(document, find, change): find is empty')
    if not hasattr(target, 'changeText'):
        raise TypeError('indesign.change_text(document, find, change): a document, a story or a text - not %r' % (target,))
    kinds, notes, changed, locks, met = {}, [], 0, {}, ()
    document = target if type(target).__name__ == 'Document' else (target if type(target).__name__ == 'Story' else target.parentStory).parent

    def anchors():
        return dict(host.read(document.hyperlinkTextDestinations, 'id', 'name'))
    with _FindChange(host) as app:
        app.findTextPreferences.findWhat = find.translate(PLAIN)
        found = target.findText()
        left = []
        if found:
            stood, met = anchors(), {words for words, in host.read(found, 'contents')}
            stands = [_stands(host, text) for text in found[:TELL]]
            options = app.findChangeTextOptions
            options.includeLockedStoriesForFind = False
            options.includeLockedLayersForFind = bool(locked)
            reached = target.findText()
            if len(reached) < len(found):
                open_to_it = {text.toSpecifier() for text in reached}
                left = [n for n, text in enumerate(found[:TELL]) if text.toSpecifier() not in open_to_it]
                places = {}
                for n in left:
                    _, page, frame = stands[n]
                    layer = frame.itemLayer if frame is not None else None
                    what = 'on the locked layer "%s"' % layer.name if layer is not None and layer.locked else 'in a locked story' if locked else 'in a locked frame'
                    places.setdefault(what, []).append(page)
                notes.append('%d NOT CHANGED: %s%s' % (len(found) - len(reached), '; '.join(
                    what + ' (' + ', '.join(dict.fromkeys(page for page in pages if page)) + ')' for what, pages in places.items()) or 'locked',
                    '' if locked else ' - locked=True changes them too, and leaves them locked'))
            app.changeTextPreferences.changeTo = change.translate(PLAIN)
            changed = len(target.changeText()) if reached else 0
            # (a note's anchor and an index entry's go in front of the new word: InDesign keeps them)
            there = anchors()
            gone = ['"%s"' % name for one, name in stood.items() if one not in there]
            if gone:
                notes.append('GONE WITH THE WORD IT STOOD INSIDE: the text anchor %s%s - what linked to it (a link, a cross-reference, a bookmark) leads nowhere now' % (
                    ', '.join(gone[:MOST]), ' +%d more' % (len(gone) - MOST) if len(gone) > MOST else ''))
            for n, (kind, _, frame) in enumerate(stands):
                if n not in left:
                    _count(kinds, kind)
                    _count(locks, _lock(frame) if locked else '')
            if len(found) > TELL:
                kinds, locks = {}, {}
    if type(target).__name__ == 'Document':
        alike = ['"%s"%s%s' % (words, ' x%d' % count if count > 1 else '', ' (%s%s)' % ('the first on ' if count > 1 else '', page) if page else '')
                 for words, count, page in _spelled_otherwise(host, target, find, change, None, met)]
        if alike:
            notes.append('WRITTEN OTHERWISE, and not changed: ' + ', '.join(alike[:MOST]) + (' +%d more' % (len(alike) - MOST) if len(alike) > MOST else ''))
        hidden = _hidden(host, target, find)
        if hidden:
            notes.append('%d NOT CHANGED: in text hidden by a condition - condition.visible = True lets Find/Change in' % hidden)
        said = _elsewhere(host, target, find)
        if said:
            notes.append('STILL SAID, being no text: ' + ', '.join(said[:MOST]) + (' +%d more' % (len(said) - MOST) if len(said) > MOST else ''))
    return Changed(changed, kinds, notes, locks)


# ---- indesign.find_text() --------------------------------------------------------------------------------------------

AROUND = 12         # characters shown on each side of a find
EACH = 24           # finds told one by one
LOOKED_IN = ('looked in: all text, past the last frame too; tables, footnotes, endnotes, notes, parent pages, hidden and locked layers; what a condition hides or '
             'Track Changes keeps as deleted (not in cells); file information, section markers, text variables, index topics, titles of contents, bookmarks, '
             'hyperlink addresses, alternative texts')


class Place:
    """One place a text stands in: chapter, page ('p.12'), kind ('in text', 'in tables', ...), word (the find with what it is written
    together with), line (the find in brackets, with the words around it), lock ('on a locked layer', 'in a locked frame', '')."""

    def __init__(self, chapter, page, kind, word, line, lock=''):
        self.chapter, self.page, self.kind, self.word, self.line, self.lock = chapter, page, kind, word, line, lock

    def __repr__(self):
        return ' '.join(part for part in (_short(self.chapter), self.page, self.kind) if part) + ': ' + self.line


class Found(list):
    """The places a text stands in, in the order of the chapters. chapters: a Chapter for each, its value the number of finds in it.
    files: {the name of a placed file: how many times it is placed}. Printed it is a summary."""

    def __init__(self, find, chapters, book):
        super().__init__()
        self.find, self.chapters, self.book, self.files, self.whole = find, chapters, book, {}, True      # (whole: documents, not a story or a text of one)
        self.otherwise = {}         # {a place that reads like it, as written: [(its chapter, how many, the page of the first)]}

    def _at(self, place):
        return ' '.join(part for part in (_short(place.chapter) if self.book else '', place.page) if part)

    def _written(self):
        """The words the find is part of, and how many of each: a name inside a longer one shows here."""
        words = {}
        for place in self:
            words.setdefault(place.word, []).append(place)
        if list(words) in ([], [self.find]):
            return ''
        said = ['"%s" %d%s' % (word, len(places), ' (%s)' % ', '.join(self._at(place) for place in places) if len(places) < 4 else '')
                for word, places in sorted(words.items(), key=lambda pair: -len(pair[1]))]
        return '; '.join(said[:MOST]) + (' +%d more: .word of each' % (len(said) - MOST) if len(said) > MOST else '')

    def __repr__(self):
        return '\n'.join(self._lines())

    def _lines(self, alone=True):
        """What is printed. alone: not one of several, whose placed files are told once."""
        chapters, kinds, locks = self.chapters, {}, {}
        for place in self:
            _count(kinds, place.kind)
            _count(locks, place.lock)
        said = _kinds_said(kinds, locks)
        having = [one for one in chapters if one.value]
        lines = ['"%s": %d place%s in %s%s' % (
            self.find, len(self), '' if len(self) == 1 else 's',
            ('%d of the %d chapters of %s (%.0f s)' % (len(having), chapters.count, chapters.title, chapters.seconds) if alone else '%d chapters' % len(having))
            if self.book else chapters.title,
            ' - ' + said if said else '')]
        if self.book and self:
            none = [one for one in chapters if one.value == 0]
            lines.append('  ' + '; '.join('%s: %d%s' % (chapters._named(alike), count, ' each' if len(alike) > 1 else '')
                                          for count, alike in chapters._alike(having, lambda one: one.value))
                         + ('; none in ' + chapters._named(none) if none and alone else ''))
        if len(self) <= EACH:
            for (kind, line), alike in chapters._alike(self, lambda place: (place.kind, place.line)):          # (a line said over and over: once)
                at = {}
                for place in alike:
                    at[self._at(place)] = at.get(self._at(place), 0) + 1
                lines.append('  %s%s: %s' % (', '.join(where + (' x%d' % count if count > 1 else '') for where, count in at.items()),
                                             '' if kind == 'in text' else ' ' + kind, line))
        else:
            written = self._written()
            if written:
                lines.append('  written in: ' + written)
            if alone:
                lines.append('  each one: .chapter, .page, .kind, .line of the items of this list')
        if alone:
            lines.extend(self._not_looked_at())
        if self.otherwise:
            lines.append('  [!] WRITTEN OTHERWISE, and not counted: ' + self._otherwise())
        for note, alike in chapters._alike([(one, note) for one in chapters for note in one.notes], lambda pair: pair[1]):
            lines.append('  [!] %s%s' % (chapters._named([pair[0] for pair in alike]) + ': ' if self.book else '', note))
        return lines + (self._placed() if alone else [])

    def _otherwise(self):
        said = []
        for words, places in self.otherwise.items():
            chapter, _, page = places[0]
            count = sum(count for _, count, _ in places)
            first = ' '.join(part for part in (_short(chapter.name) if self.book else '', page) if part)
            said.append('"%s"%s%s%s' % (words, ' x%d' % count if count > 1 else '', ' in %d chapters' % len(places) if len(places) > 1 else '',
                                        ' (%s%s)' % ('the first in ' if count > 1 else '', first) if first else ''))
        return ', '.join(said[:MOST]) + (' +%d more' % (len(said) - MOST) if len(said) > MOST else '')

    def _not_looked_at(self):
        chapters = self.chapters
        return ['  [!] NOT LOOKED AT - %s: %s' % (why, chapters._named(alike))
                for why, alike in chapters._alike([one for one in chapters if one.value is None], lambda one: one.why)]

    def _placed(self):
        names = ['"%s"%s' % (name, ' x%d' % count if count > 1 else '') for name, count in self.files.items()]
        reach = []
        if LOOKED_IN not in _TOLD and self.whole and all(one.value is not None for one in self.chapters):
            _TOLD.add(LOOKED_IN)
            reach = ['  ' + LOOKED_IN]
        if names:
            reach.append('  words inside placed files are not looked at: ' + ', '.join(names[:MOST]) + (' +%d more: .files' % (len(names) - MOST) if len(names) > MOST else ''))
        return reach


class Several(list):
    """A Found for each of the texts looked for at once, in the order they were given."""

    def __repr__(self):
        first = self[0]
        chapters = first.chapters
        lines = ['%d texts, looked for in %s:' % (len(self), 'the %d chapters of %s at once (%.0f s)' % (chapters.count, chapters.title, chapters.seconds)
                                                  if first.book else chapters.title)]
        none = [found.find for found in self if not found and not found.otherwise and not any(one.notes for one in found.chapters)]
        told = {}                   # the places, each with the word it is in, and the notes -> the text they were told of
        for found in self:
            if found.find in none:
                continue
            key = (tuple((place.chapter, place.page, place.kind, place.word) for place in found), tuple(note for one in found.chapters for note in one.notes),
                   found._otherwise())
            if key in told and found:
                lines.append('"%s": the same %d places as "%s", in the same words' % (found.find, len(found), told[key]))
                continue
            told[key] = found.find
            lines.extend(found._lines(False))
        if any(len(found) > EACH for found in self):
            lines.append('each place: .chapter, .page, .kind, .line of the items of [0], [1] ...')
        if none:
            lines.append('NOWHERE: ' + ', '.join('"%s"' % find for find in none))
        return '\n'.join(lines + first._not_looked_at() + first._placed())


def _in_a_word(character):
    """Whether a character goes on a word: letters, digits, kanji, katakana - hiragana mostly stands between words."""
    return character.isalnum() and not 0x3041 <= ord(character) <= 0x309F


def _around(text, find):
    """(the word a find is part of, the find with the words around it)."""
    paragraph = text.paragraphs[0]
    words, n = str(paragraph.contents), text.index - paragraph.index
    if words[n:n + len(find)] != find:
        n = words.find(find)
        if n < 0:                   # (over the end of a paragraph)
            return find, '[' + ' '.join(find.split()) + ']'
    end = n + len(find)
    a, b = n, end
    while a > 0 and n - a < AROUND and _in_a_word(words[a - 1]):
        a -= 1
    while b < len(words) and b - end < AROUND and _in_a_word(words[b]):
        b += 1

    def shown(some):
        return ''.join(one if one.isprintable() else ' ' for one in some)

    return shown(words[a:b]), ('...' if n > AROUND else '') + shown(words[max(0, n - AROUND):n]).lstrip() + '[' + shown(words[n:end]) + ']' + (
        shown(words[end:end + AROUND]).rstrip() + ('...' if len(words.rstrip()) > end + AROUND else ''))


def _deleted(host, document, find, kept=None):
    """How many times the text stands in what Track Changes keeps as deleted: neither the text's contents nor Find/Change has it."""
    def read():
        if not len(document.stories):
            return []
        changes = document.stories.everyItem().changes.everyItem()
        return [str(change.texts[0].contents) for change, (kind,) in zip(changes, host.read(changes, 'changeType')) if kind == host.ChangeTypes.DELETED_TEXT and len(change.texts)]

    return sum(_bare(words).count(find) for words in _once(kept, 'deleted', read))


def _look(host, app, chapter, target, find, out, kept):
    app.findTextPreferences.findWhat = find.translate(PLAIN)
    found = target.findText()
    for text in found:
        kind, page, frame = _stands(host, text)
        out.append(Place(chapter.name, page, kind, *_around(text, find), _lock(frame)))
    chapter.what, chapter.value = SAME, len(found)
    if type(target).__name__ != 'Document':
        out.whole = False
        return
    for words, count, page in _spelled_otherwise(host, target, find, '', kept, {words for words, in host.read(found, 'contents')} if found else ()):
        out.otherwise.setdefault(words, []).append((chapter, count, page))
    hidden = _hidden(host, target, find, kept)
    if hidden:
        chapter.notes.append('IN TEXT HIDDEN BY A CONDITION, and not counted: %d - condition.visible = True shows it' % hidden)
    deleted = _deleted(host, target, find, kept)
    if deleted:
        chapter.notes.append('IN DELETED TEXT THAT TRACK CHANGES KEEPS, and not counted: %d - it is text again if the deletion is rejected' % deleted)
    said = _elsewhere(host, target, find, kept)
    if said:
        chapter.notes.append('SAID OUTSIDE THE TEXT TOO: ' + ', '.join(said[:MOST]) + (' +%d more' % (len(said) - MOST) if len(said) > MOST else ''))
    for name, in _once(kept, 'links', lambda: list(host.read(target.links, 'name'))):
        out.files[name] = out.files.get(name, 0) + 1


def find_text(host, target, find):
    finds = [find] if isinstance(find, str) else list(dict.fromkeys(find)) if isinstance(find, (list, tuple)) else []
    if not finds or not all(isinstance(one, str) and one for one in finds):
        raise TypeError('indesign.find_text(book, find): find is a text, or a list of texts - not %r' % (find,))
    title, chapters = _chapters(target)
    if chapters is None and not hasattr(target, 'findText'):
        raise TypeError('indesign.find_text(book, find): an open book (app.books[0]), a list of files, a document, a story or a text - not %r' % (target,))
    if chapters is None:
        title, chapters, targets = str(getattr(target, 'name', '')) or 'the ' + type(target).__name__.lower(), [(str(getattr(target, 'name', '')), None)], target
    else:
        targets = None
    out = Several()
    for one in finds:
        summary = Chapters(title, len(chapters), False)
        summary.extend(Chapter(name) for name, _ in chapters)
        out.append(Found(one, summary, targets is None))
    preferences, begun = host.app.scriptPreferences, time.time()
    level = preferences.userInteractionLevel
    preferences.userInteractionLevel = host.UserInteractionLevels.NEVER_INTERACT
    try:
        with _FindChange(host) as app:
            def look(n, target):
                kept = {}
                for found in out:
                    _look(host, app, found.chapters[n], target, found.find, found, kept)

            for n, (_, path) in enumerate(chapters):
                if path is None:
                    look(n, targets)
                    continue
                document = _open_one(host, path)
                mine = document is None
                if mine:
                    try:
                        document = app.open(host.File(str(path)), False)
                    except host.Error as error:
                        for found in out:
                            found.chapters[n].what = NOT_OPENED
                            found.chapters[n].why = _words(error) if os.path.exists(str(path)) else 'its file is not there'
                        continue
                try:
                    look(n, document)
                finally:
                    if mine:
                        document.close(host.SaveOptions.NO)
    finally:
        preferences.userInteractionLevel = level
    for found in out:
        found.chapters.seconds = time.time() - begun
    return out[0] if isinstance(find, str) else out
