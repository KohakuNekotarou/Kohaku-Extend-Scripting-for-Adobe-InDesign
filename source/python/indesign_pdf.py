"""indesign_pdf - what can be pressed in a PDF, a line for each: indesign.pdf_links(). The file is read by app.kesReadPDF(); here its answer is put into words.
Read when it is first called (indesign.py, _carried)."""
import json
import os
import re

ALONE = 'the only one of its name'      # a radio button that is a choice of one
FOLDS = 3           # the same words with the same address on so many pages are one line
LEADER = re.compile('([._%s%s])' % (chr(0xb7), chr(0x2026)) + r'\1{3,}')


class Pressed:
    """One link, bookmark, button or form field. kind ('link', 'bookmark', 'button', ...); page (its place in the file, from 1; None for a bookmark); words (a link's,
    or the name of a button); leads (where it goes, or what a press does); wrong (why it leads nowhere, or None); shown, printed (of a button); raw (the answer of
    kesReadPDF for it)."""
    __slots__ = ('kind', 'page', 'words', 'leads', 'wrong', 'shown', 'printed', 'later', 'raw')

    def __init__(self, kind, page, words, leads, wrong, raw):
        self.kind, self.page, self.words, self.leads, self.wrong, self.raw = kind, page, words, leads, wrong, raw
        self.shown, self.printed, self.later = raw.get('shown'), raw.get('printed'), False

    def __repr__(self):
        said = '%s "%s"' % (self.kind, _short(self.words)) if self.kind != 'link' else '"%s"' % _short(self.words)
        if self.kind not in ('link', 'bookmark'):
            said += '' if self.shown else ' (not on screen until an action shows it%s)' % (', and prints then' if self.later else '')
            said += ', PRINTED' if self.printed and self.kind not in FILLED else ''
            said += ', described as "%s"' % _short(self.raw['tip'], 40) if self.raw.get('tip') and self.kind in FILLED else ''
        return '%s -> %s%s' % (said, self.leads, '  [!] ' + self.wrong if self.wrong else '')


class Links(list):
    """The links, the buttons and form fields, the bookmarks: a Pressed for each. print() says them page by page."""
    file, notes = '', ()

    def __str__(self):
        count = {}
        for one in self:
            count[one.kind] = count.get(one.kind, 0) + 1
        said = ['%s: %s' % (self.file, ', '.join('%d %s%s' % (n, kind, '' if n == 1 else 'es' if kind.endswith('x') else 's') for kind, n in count.items()) or 'no link, button or bookmark')]
        alone = [one for one in self if one.wrong == ALONE]
        wrong = [one for one in self if one.wrong and one.wrong != ALONE]
        if wrong:
            said.append('[!] LEADS NOWHERE - %d: %s' % (len(wrong), '; '.join('%s"%s" (%s)' % ('p.%d ' % one.page if one.page else '', _short(one.words), one.wrong) for one in wrong)))
        if alone:
            said.append('[!] A CHOICE OF ONE - %d radio button(s), each the only one of its name: choosing another lets it stay chosen. The buttons of one choice have one and the same name: %s' % (
                len(alone), ', '.join('"%s"' % _short(one.words) for one in alone)))
        fields = [one for one in self if one.kind not in ('link', 'bookmark')]
        filled = [one for one in fields if one.kind in FILLED]
        if fields:
            printed = [one for one in fields if one.printed]
            pressed = [one for one in printed if one.kind not in FILLED]
            buttons = len(fields) - len(filled)
            names = ['[!] ITS BUTTON(S) ' + ', '.join('p.%s "%s"' % (one.page, _short(one.words)) for one in pressed)] if pressed else []
            if len(printed) > len(pressed):
                names.append('%s place(s) to fill in' % ('its %d' % len(filled) if len(printed) - len(pressed) == len(filled) else '%d of its %d' % (len(printed) - len(pressed), len(filled))))
            said.append('  printed with the pages: %s' % (', and '.join(names) or 'none of the buttons and fields')
                        + (' - not its %d button(s)' % buttons if buttons and not pressed and names else ''))
        untold = list(dict.fromkeys(_short(one.words) for one in filled if not one.raw.get('tip')))
        if untold:
            said.append('  without a description, which a reader for the blind says in its place: %s' % ', '.join('"%s"' % one for one in untold))
        pages, alike = {}, {}
        for one in self:
            if one.kind != 'bookmark':
                # ("Next page.Page 4" on page 4: a button is often named by its page)
                line = repr(one)
                alike.setdefault(re.sub(r'\b%d\b(?=.*" -> )' % one.page, '<its page>', line) if one.page and one.kind != 'link' else line, []).append((one.page, line))
        for alike_line, on in alike.items():
            on_pages = sorted({page for page, _ in on if page})
            if len(on_pages) >= FOLDS:
                said.append('  p.%s, each: %s' % (_ranges(on_pages), alike_line))
            else:
                for page in dict.fromkeys(page for page, _ in on):
                    lines = [line for at, line in on if at == page]
                    for line in dict.fromkeys(lines):
                        pages.setdefault(page, []).append(line + (' (%d such)' % lines.count(line) if lines.count(line) > 1 else ''))
        for page in sorted(pages, key=lambda page: page or 1 << 30):
            said.append('  p.%d' % page if page else '  on no page')
            said += ['    ' + line for line in pages[page]]
        marks = [one for one in self if one.kind == 'bookmark']
        if marks:
            said.append('  bookmarks')
            said += ['    %s"%s" -> %s%s' % ('  ' * (one.raw.get('level', 1) - 1), _short(one.words), one.leads, '  [!] ' + one.wrong if one.wrong else '') for one in marks]
        return '\n'.join(said + ['  [i] ' + one for one in self.notes])

    __repr__ = __str__


def _short(text, most=70):
    text = LEADER.sub('...', ' '.join((text or '').split()))
    return text if len(text) <= most else text[:most - 3] + '...'


def _ranges(pages):
    runs = []
    for page in pages:
        if runs and page == runs[-1][1] + 1:
            runs[-1][1] = page
        else:
            runs.append([page, page])
    return ', '.join('%d' % a if a == b else '%d-%d' % (a, b) for a, b in runs)


def leads(to):
    """(where a link, a bookmark or an action goes, why it goes nowhere or None)."""
    if not to:
        return 'nowhere', 'the file says no place'
    kind = to.get('kind')
    if kind == 'page':
        return ('p.%d' % to['page'], None) if to.get('page') else ('a page', 'there is no such page' + (' (%s)' % to['name'] if to.get('name') else ''))
    if kind == 'uri':
        return (to['uri'], None) if to.get('uri') else ('an address', 'the address is empty')
    if kind in ('file', 'launch'):
        return 'the file %s%s' % (to.get('file') or to.get('embedded') or '?', ', p.%d' % to['page'] if to.get('page') else ''), None
    return str(to.get('name') or to.get('action') or kind), None


# What a field that is no button is there for.
FILLED = {'text': 'to type in', 'checkbox': 'to tick', 'radio': 'one of %d to choose', 'choice': 'to choose from a list', 'signature': 'to sign'}


def does(field):
    """(what a press does, in words; why it does nothing, or None)."""
    said, wrong = [], None
    for action in field.get('actions') or ():
        what, why = action.get('does'), None
        if what in ('goto', 'url', 'file'):
            what, why = leads(action.get('to'))
        elif what in ('show', 'hide', 'reset', 'submit'):
            targets = action.get('targets')
            if targets == [] and not action.get('except'):
                why = '%s: the file does not say what' % what
            for one in targets or ():
                if one.get('id') is None and one.get('page') is None:
                    why = '%s "%s": there is no such button' % (what, one.get('name'))
            what = '%s %s%s' % (what, 'all but ' if action.get('except') and targets else '', 'all fields' if targets is None or (action.get('except') and not targets) else ', '.join(
                'itself' if one.get('id') is not None and one.get('id') == field.get('id') else '"%s"' % one.get('name') for one in targets))
        elif what in ('script', 'media', 'other'):
            what = action.get('written') or what
        else:
            what = str(what).replace('_', ' ')
        said.append((action.get('on') or 'release', what))
        wrong = wrong or why
    if not said:
        return 'nothing', 'a press does nothing' if field.get('kind') == 'button' else None
    lines, before = [], 'release'
    for on, what in said:
        lines.append(what if on == before else '%s: %s' % (on.replace('_', ' '), what))
        before = on
    return ', '.join(lines), wrong


def of(tags, fields, name):
    """The answers of kesReadPDF to tags and to fields, as one list."""
    out = Links()
    out.file = name
    for page in tags.get('pages') or ():
        for link in page.get('links') or ():
            to, why = leads(link.get('to'))
            words = ' '.join(one.get('text') or '' for one in link.get('on') or ()).strip()
            out.append(Pressed('link', page['page'], words or '(no words)', to, why, link))
    for page in (fields.get('pages') or []) + [{'page': None, 'fields': fields.get('unplaced') or []}]:
        for field in page.get('fields') or ():
            to, why = does(field) if field.get('kind') == 'button' or field.get('actions') else (FILLED.get(field.get('kind'), 'to fill in'), None)
            one = Pressed(field.get('kind') or 'field', page['page'], field.get('name') or '(no name)', to, why, field)
            one.later = not one.shown and 'print' in (field.get('flags') or ()) and not one.printed
            out.append(one)
    # (the radio buttons of one choice have one name)
    group = {}
    for one in out:
        if one.kind == 'radio':
            group[one.words] = group.get(one.words, 0) + 1
    for one in out:
        if one.kind == 'radio' and '%d' in one.leads:
            one.leads = one.leads % group[one.words]
            one.wrong = one.wrong or (ALONE if group[one.words] == 1 else None)
    for mark in tags.get('bookmarks') or ():
        to, why = leads(mark.get('to'))
        out.append(Pressed('bookmark', None, mark.get('title') or '', to, why, mark))
    notes = ['its words are not told: %s' % tags['withheld']] if tags.get('withheld') else []
    for answer in (tags, fields):
        notes += ['%s: %s' % (one.get('code'), one.get('why')) for one in (answer.get('problems') or ())[:3]]
        if answer.get('stopped'):
            notes.append('not read to its end: %s' % answer['stopped'])
    out.notes = list(dict.fromkeys(notes))
    return out


def pdf_links(host, file, password=None):
    path = os.path.abspath(str(file))
    if not os.path.isfile(path):
        raise ValueError('there is no file at %s' % path)
    asked = {'kesPassword': password} if password else {}
    tags, fields = (json.loads(host.app.kesReadPDF(host.File(path), question, **asked)) for question in ('{"ask":"tags","kinds":"bookmark,link"}', 'fields'))
    return of(tags, fields, os.path.basename(path))
