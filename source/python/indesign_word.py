"""indesign.place_word() and indesign.draw_formulas(): the work behind the two, read when one of them is first called.

InDesign's own import of a Word file leaves the formulas out and does not say so. So a copy of the file is placed that has a mark where
each formula stood, and the marks are then replaced by InDesign's formula objects, made from the MathML that app.kesReadOffice tells.
What stands above _held is Python alone and can be run without InDesign.
"""

import collections
import contextlib
import html
import json
import os
import pathlib
import re
import tempfile
import xml.parsers.expat
import xml.sax.saxutils
import zipfile

# Word's namespaces, and those of the strict form of the standard.
_WORDS = ('http://schemas.openxmlformats.org/wordprocessingml/2006/main', 'http://purl.oclc.org/ooxml/wordprocessingml/main')
_MATHS = ('http://schemas.openxmlformats.org/officeDocument/2006/math', 'http://purl.oclc.org/ooxml/officeDocument/math')
_AWAY = frozenset(space + ' ' + name for space in _WORDS for name in ('del', 'moveFrom'))
_FALLBACK = 'http://schemas.openxmlformats.org/markup-compatibility/2006 Fallback'      # what is there a second time, for older programs
_OLE = 'urn:schemas-microsoft-com:office:office OLEObject'
_BODIES = ('document', 'footnotes', 'endnotes')         # the parts InDesign brings; not the headers, footers and comments

# begin, end: its bytes in the part. own: it stands on a line of its own. away: deleted or moved away. again: in a Fallback.
# xmls: each formula in it as XML that can be read alone. run: what goes around a mark in its place.
Spot = collections.namedtuple('Spot', 'begin end own away again xmls run')
Formula = collections.namedtuple('Formula', 'number own xml times')
# mathml: None when there is none. line: the formula in one line. align: left, right, center, centerGroup; None in a line of text.
# label: the number of the formula, '(1)', which is not in the mathml.
Read = collections.namedtuple('Read', 'mathml line align lost label', defaults=('',))


def spots(data):
    """The formulas in a part of a Word file, in order, and how many of the old kinds (Equation Editor's, MathType's) there are."""
    found, old = [], 0
    scope, fresh, path = {}, {}, []         # prefix: [namespaces]; those the next element declares; the elements that are open
    parser = xml.parsers.expat.ParserCreate(namespace_separator=' ')
    now = None

    def raw(at):
        return re.compile(rb'<([^\s/>]+)').match(data, at).group(1)

    def end_of(at, name):                    # (an empty element's end is told behind it, another's before its end tag)
        tag = re.compile(rb'</' + re.escape(name) + rb'\s*>').match(data, at)
        return tag.end() if tag else at

    def declare(prefix, uri):
        scope.setdefault(prefix, []).append(uri)
        fresh[prefix] = uri

    def start(name, attributes):
        nonlocal now, old
        at = parser.CurrentByteIndex
        space, _, local = name.rpartition(' ')
        if now is None:
            if space in _MATHS and local in ('oMath', 'oMathPara'):
                outer = {prefix: uris[-1] for prefix, uris in scope.items() if uris and uris[-1] and prefix not in fresh}
                now = {'at': at, 'depth': len(path), 'own': local == 'oMathPara', 'name': raw(at), 'outer': outer, 'pieces': [], 'look': {}}
                now['words'] = next(prefix for prefix, uris in scope.items() if uris and uris[-1] in _WORDS)
            elif name == _OLE and attributes.get('ProgID', '').startswith('Equation') and _FALLBACK not in path:
                old += 1
        if now is not None:
            depth = now['depth'] + now['own']
            if len(path) == depth and local == 'oMath':
                now['pieces'].append([at, raw(at), 0, 0])       # begin, name, end, how many elements are in it
            elif len(path) > depth and now['pieces']:
                now['pieces'][-1][2] += 1
                if space in _WORDS and local in ('color', 'sz') and path[-1] == space + ' rPr':
                    now['look'].setdefault(local, attributes.get(space + ' val'))
        path.append(name)
        fresh.clear()

    def end(name):
        nonlocal now
        at = parser.CurrentByteIndex
        path.pop()
        if now is None:
            return
        if len(path) == now['depth'] + now['own'] and now['pieces']:
            piece = now['pieces'][-1]
            piece[3] = end_of(at, piece[1])
        if len(path) == now['depth']:
            found.append(finish(now, end_of(at, now['name'])))
            now = None

    def finish(one, stop):
        xmls = []
        for begin, _, elements, close in one['pieces']:
            if not elements:
                continue
            text = data[begin:close]
            if one['own']:
                text = data[one['at']:one['pieces'][0][0]] + text + b'</' + one['name'] + b'>'
            named = b''.join(b' xmlns' + (b':' + prefix.encode() if prefix else b'') + b'=' + xml.sax.saxutils.quoteattr(uri).encode()
                             for prefix, uri in sorted(one['outer'].items(), key=str) if not prefix or prefix.encode() in text)
            head = 1 + len(one['name'])
            xmls.append((text[:head] + named + text[head:]).decode('utf-8'))
        w = one['words'] + ':' if one['words'] else ''
        look = ''.join('<%s%s %sval=%s/>' % (w, name, w, xml.sax.saxutils.quoteattr(one['look'][name])) for name in ('color', 'sz')
                       if one['look'].get(name))
        if look:
            look = '<%srPr>%s</%srPr>' % (w, look, w)
        return Spot(one['at'], stop, one['own'], bool(_AWAY.intersection(path)), _FALLBACK in path, xmls,
                    ('<%sr>%s<%st>' % (w, look, w), '</%st></%sr>' % (w, w), '<%sr><%sbr/></%sr>' % (w, w, w)))

    parser.StartNamespaceDeclHandler = declare
    parser.EndNamespaceDeclHandler = lambda prefix: scope[prefix].pop()
    parser.StartElementHandler = start
    parser.EndElementHandler = end
    parser.Parse(data, True)
    return found, old


class Marked:
    """A Word file with its formulas taken out and a mark in the place of each, written into folder. path: the file to place - the one
    given, when it has no formula. formulas: each different one once. old: how many of the old kinds there are. tag: something of this
    time alone in its marks, so that one that an earlier time left in the document is not taken for one of these."""
    FORMS = tuple((chr(left) + 'EQ ', chr(right)) for left, right in ((0x27E6, 0x27E7), (0x2E28, 0x2E29), (0x27EA, 0x27EB), (0x2983, 0x2984)))

    def __init__(self, path, folder, tag=''):
        path = pathlib.Path(path)
        self.path, self.formulas, self.old, self._tag = str(path), [], 0, tag
        try:
            with zipfile.ZipFile(path) as package:
                if not any(name.startswith('word/') and name.endswith('.xml') for name in package.namelist()):
                    raise ValueError('%s is not a Word document' % path.name)
                self._read(package)
                if self.formulas:
                    self.path = str(pathlib.Path(folder) / path.name)
                    self._write(package)
        except zipfile.BadZipFile:
            with open(path, 'rb') as file:
                old = file.read(4) == bytes((0xD0, 0xCF, 0x11, 0xE0))
            raise ValueError(('%s is an old .doc, or it is locked with a password: save it in Word as a .docx without one' if old else
                              '%s is not a Word document, or not all of it is there') % path.name) from None
        except xml.parsers.expat.ExpatError as error:
            raise ValueError('%s cannot be read: its XML is broken (%s)' % (path.name, error)) from None

    def _read(self, package):
        self._parts, numbers, times = {}, {}, collections.Counter()
        self.authors = []           # of the tracked changes
        for info in package.infolist():
            if not re.match(r'word/[^/]+\.xml$', info.filename):
                continue
            data = package.read(info)
            if data[:2] in (b'\xff\xfe', b'\xfe\xff'):
                data = re.sub('encoding=(["\']).*?\\1', 'encoding="UTF-8"', data.decode('utf-16'), count=1).encode('utf-8')
            root = re.search(rb'<(?:[\w.-]+:)?(\w+)', data)
            if root is not None and root.group(1).decode() in _BODIES:
                for name in re.findall(rb'<\w+:(?:ins|del|moveFrom|moveTo)\s[^>]*?\w+:author="([^"]*)"', data):
                    if html.unescape(name.decode('utf-8', 'replace')) not in self.authors:
                        self.authors.append(html.unescape(name.decode('utf-8', 'replace')))
            if root is None or root.group(1).decode() not in _BODIES or (b'oMath' not in data and b'Equation' not in data):
                continue
            found, old = spots(data)
            self.old += old
            if found:
                self._parts[info.filename] = data, found
            for spot in found:
                for one in () if spot.away else spot.xmls:
                    if one not in numbers:
                        numbers[one] = len(numbers) + 1, spot.own
                    times[one] += not spot.again
        self._numbers = numbers
        self._form = next((form for form in self.FORMS if not any(form[0][0].encode() in data for data, _ in self._parts.values())), self.FORMS[-1])
        self.formulas = [Formula(number, own, one, times[one]) for one, (number, own) in numbers.items()]

    def _write(self, package):
        with zipfile.ZipFile(self.path, 'w') as copy:
            for info in package.infolist():
                data, found = self._parts.get(info.filename, (None, ()))
                if data is None:
                    data = package.read(info)
                out, at = [], 0
                for spot in found:
                    opened, closed, line = spot.run
                    marks = [] if spot.away else [opened + self.mark(self._numbers[one][0]) + closed for one in spot.xmls]
                    out += [data[at:spot.begin], line.join(marks).encode('utf-8')]
                    at = spot.end
                copy.writestr(info.filename, b''.join(out) + data[at:], info.compress_type)

    def mark(self, number):
        return self._form[0] + self._tag + str(number) + self._form[1]

    @property
    def marks(self):
        return re.compile(re.escape(self._form[0] + self._tag) + r'(\d+)' + re.escape(self._form[1]))


_PACKAGE = 'http://schemas.openxmlformats.org/package/2006/'
_SMALL = {
    '[Content_Types].xml': '<Types xmlns="' + _PACKAGE + 'content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.'
                           'relationships+xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.'
                           'wordprocessingml.document.main+xml"/></Types>',
    '_rels/.rels': '<Relationships xmlns="' + _PACKAGE + 'relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/'
                   'officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>'}


def _asked(xmls, folder, ask):
    # A Word file with a paragraph for each formula: side by side in one they would be told as one.
    path = pathlib.Path(folder) / 'formulas.docx'
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as package:
        for name, text in _SMALL.items():
            package.writestr(name, text)
        package.writestr('word/document.xml', '<w:document xmlns:w="%s"><w:body>%s</w:body></w:document>'
                         % (_WORDS[0], ''.join('<w:p>%s</w:p>' % one for one in xmls)))
    answer = json.loads(ask(str(path), '{"ask":"text","mathml":true}'))
    if answer['stopped']:
        raise ValueError('indesign.place_word(): the formulas of the file were not read to the end (%s), so nothing was placed' % answer['stopped']['why'])
    told = []
    for _, item in zip(xmls, answer['items'], strict=True):
        runs = [run for run in item.get('runs', ()) if run.get('math')]
        line = ''.join(run['text'] for run in runs)
        told.append((runs[0]['mathml'], line, runs[0].get('align')) if len(runs) == 1 else (None, line, None))
    return told, '; '.join(problem['why'] for problem in answer['problems']) or None


_NUMBERED = re.compile(r'<mlabeledtr>(<mtd>.*?</mtd>)(.*?)</mlabeledtr>', re.S)


def _number_off(mathml):
    """(the MathML, the number it had as text). InDesign draws a row with a number as wide as nothing: the number is set as text, and of
    several each stands in its row."""
    found = _NUMBERED.findall(mathml or '')
    if not found:
        return mathml, ''
    if len(found) > 1:
        return _NUMBERED.sub(r'<mtr>\2\1</mtr>', mathml), ''
    return _NUMBERED.sub(r'<mtr>\2</mtr>', mathml), html.unescape(re.sub('<[^>]*>', '', found[0][0]))


def _joined(mathml):
    """The MathML as InDesign draws it well: a sign such as = at the start of a cell made one between two sides (else it stands close to
    what is before it), and the arrow over one letter the short one (the other is longer than the letter, and than the formula's box)."""
    def one(hit):
        sign = ord(html.unescape(hit.group(3))[0])
        if chr(sign) in '=<>' or any(low <= sign <= high for low, high in ((0x2190, 0x21FF), (0x2208, 0x220D), (0x223C, 0x228B))):
            return hit.group(1) + '<mi></mi>' + hit.group(2)
        return hit.group()
    arrow = '(<mover accent="true"><(m[in])[^>]*>[^<]</\\2><mo>)%s(</mo></mover>)' % chr(0x2192)
    mathml = re.sub(arrow, lambda hit: hit.group(1) + chr(0x20D7) + hit.group(3), mathml)
    return re.sub('(<mtd[^>]*>)(<mo[^>]*>([^<]+)</mo>)', one, mathml)


def mathml_of(formulas, folder, ask):
    """{number: Read}. ask(file, question): app.kesReadOffice. What was lost is told of all together, so then each is asked alone."""
    told, lost = _asked([one.xml for one in formulas], folder, ask)
    out = {}
    for one, (mathml, line, align) in zip(formulas, told):
        if not line.strip():                # (nothing but spaces: InDesign would draw it as large as nothing)
            mathml, line = None, ''
        mathml, label = _number_off(mathml)
        out[one.number] = Read(mathml and _joined(mathml), line, align, _asked([one.xml], folder, ask)[1] if lost else None, label)
    return out


# at: the character it is in holder. item: the frame of a formula, None of one that is there as text.
Put = collections.namedtuple('Put', 'number at state why holder item')


def _put_in(holders, marks, told, make, take, insert, refused):
    """Each mark of the texts replaced, from the back, so that the places before it stay as they are."""
    out = []
    for holder, words in holders:
        done = []
        for hit in reversed(list(marks.finditer(words))):
            begin, end = hit.span()
            if take(holder, begin, end) != hit.group():
                raise ValueError('indesign.place_word(): the text is not where it was counted to be (%s), so nothing was placed' % hit.group())
            number, item = int(hit.group(1)), None
            one = told[number]
            why = one.lost
            if one.mathml:
                try:
                    item, why = make(number, holder, begin)
                except refused as error:
                    why = str(error)
            label, ahead = one.label if item is not None else '', ''
            alone = _alone(words, begin, marks)
            sits = alone and one.align is not None and not label
            if label:
                ahead, label = ('\t', '\t' + label) if alone else ('', chr(0x2003) + label)
            insert(holder, begin, end, ahead, one.line if item is None else item, label, sits)
            done.append((number, begin + len(ahead), item, why, end - begin - len(ahead + label) - (1 if item is not None else len(one.line))))
        shorter = 0
        for number, at, item, why, less in reversed(done):
            state = 'formula' if item is not None else 'text' if told[number].line else 'nothing'       # (nothing: it was deleted in Word)
            out.append(Put(number, at - shorter, state, why, holder, item))
            shorter += less
    return out


def _alone(words, at, marks):
    """Whether the paragraph of the mark at this place holds nothing but marks."""
    end = words.find('\r', at)
    return not marks.sub('', words[words.rfind('\r', 0, at) + 1:end if end >= 0 else len(words)]).strip()


Row = collections.namedtuple('Row', 'first count baseline top bottom')


def _crowded(rows, formulas, air=0.0):
    """[(n, n + 1, points)]: the lines that a formula in one of the two brings closer than air, a share of the height of the upper one,
    and by how much. formulas: (character, top, bottom); one that is not at the baseline of its line stands in text that does not run
    across the page, of which nothing is said here."""
    tops, bottoms, has = [row.top for row in rows], [row.bottom for row in rows], set()
    for at, top, bottom in formulas:
        for n, row in enumerate(rows):
            if row.first <= at < row.first + row.count and top - 1 <= row.baseline <= bottom + 1:
                tops[n], bottoms[n] = min(tops[n], top), max(bottoms[n], bottom)
                has.add(n)
    short = [bottoms[n] - tops[n + 1] + air * (rows[n].bottom - rows[n].top) for n in range(len(rows) - 1)]
    return [(n, n + 1, need) for n, need in enumerate(short) if rows[n + 1].baseline > rows[n].baseline and need > 0.05 and (n in has or n + 1 in has)]


# ---- in InDesign ----

@contextlib.contextmanager
def _held(host, document):
    """No question of InDesign's (a missing font's stops a script), every length in points, and no link to the copy that is placed.
    enableRedraw is let be: a script in Python is not painted between its steps anyway."""
    script, text = host.app.scriptPreferences, document.textPreferences
    wanted = [(script, 'userInteractionLevel', host.UserInteractionLevels.NEVER_INTERACT), (script, 'measurementUnit', host.MeasurementUnits.POINTS),
              (text, 'linkTextFilesWhenImporting', False)]
    before = [(thing, name, getattr(thing, name)) for thing, name, _ in wanted]
    try:
        for thing, name, value in wanted:
            setattr(thing, name, value)
        yield
    finally:
        for thing, name, value in reversed(before):
            setattr(thing, name, value)


def _texts(stories):
    """[(what holds a text, its words)]: the stories, the cells of their tables and their notes."""
    out, seen = [], set()
    todo = [(story, story.contents) for story in stories if story.textContainers]
    while todo:
        holder, words = todo.pop(0)
        if not isinstance(words, str):
            continue
        out.append((holder, words))
        if type(holder).__name__ == 'Footnote':         # (the character of its number stands in its own words; it holds no table and no note)
            continue
        if chr(0x16) in words:
            for table in holder.tables:
                if table.id not in seen:
                    seen.add(table.id)
                    # (a cell's own contents stop where the cell is full: its text's go on)
                    cells = table.cells.everyItem()
                    todo += [(cell, cell.texts[0].contents if over else words) for cell, words, over in zip(list(table.cells), cells.contents, cells.overflows)]
        if chr(0x04) in words:
            todo += [(note, note.contents) for note in holder.footnotes]
    return out


def _shape(host, math):
    """What InDesign drew the formula as: its SVG with its size, the em of its letters, how far it hangs below the line, in points, and what
    it says of letters that it has not."""
    data = json.loads(host.app.kesIdmlValue(math, 'MathmlSvgData'))
    head = re.match('<svg[^>]*>', data['svg_str']).group()
    tall = re.search(r' height="([\d.]+)ex"', head)
    if not tall or not float(tall.group(1)) or not data['width']:
        raise _Not('InDesign draws nothing of it')
    ex = data['height'] / float(tall.group(1))
    down = re.search(r'vertical-align: (-?[\d.]+)', head)
    none = ''.join(dict.fromkeys(html.unescape(''.join(re.findall('<text[^>]*>([^<]*)</text>', data['svg_str'])))))
    # (its letters are drawn with an x of 0.442 em)
    return data, ex / 0.442, -float(down.group(1)) * ex if down else 0.0, 'InDesign has no "%s" for a formula: boxes stand there' % none if none else None


def _scaled(host, item, by):
    item.transform(host.CoordinateSpaces.INNER_COORDINATES, host.AnchorPoint.TOP_LEFT_ANCHOR, [by, 0, 0, by, 0, 0])


def _in_line(host, item, where, offset):
    settings = item.anchoredObjectSettings
    settings.insertAnchoredObject(where, host.AnchorPosition.INLINE_POSITION)
    settings.anchorYoffset = offset


def _ink(host, document, letter):
    """The colour of a text as MathML says it (#RRGGBB), None for black, which a formula has by itself. (In the MathML: an RGB colour, as
    Word's are, given to appliedMathMLSwatch ends InDesign 21.6.)"""
    ink, tint = letter.fillColor, letter.fillTint
    if type(ink).__name__ == 'Tint':
        ink, tint = ink.baseColor, ink.tintValue
    if type(ink).__name__ != 'Color' or ink.space == host.ColorSpace.CMYK and list(ink.colorValue) == [0, 0, 0, 100]:
        rgb = 0, 0, 0
    elif ink.space == host.ColorSpace.RGB:
        rgb = ink.colorValue
    else:
        tried = document.colors.add(model=host.ColorModel.PROCESS, space=ink.space, colorValue=ink.colorValue)
        tried.space = host.ColorSpace.RGB
        rgb = tried.colorValue
        tried.remove()
    share = tint / 100 if 0 <= tint <= 100 else 1
    said = '#%02X%02X%02X' % tuple(round(255 - (255 - value) * share) for value in rgb)
    return None if said == '#000000' else said


def _stands(host, item):
    """The top and the bottom of an item, None when it is overset."""
    try:
        bounds = item.geometricBounds
        return bounds[0], bounds[2]
    except host.Error:
        return None


def _rows(host, holder):
    """The lines of a text that stand somewhere: a line that is overset has no place."""
    rows = []
    for one in holder.textContainers if type(holder).__name__ == 'Story' else (holder,):
        with contextlib.suppress(host.Error):
            rows += [Row(first, count, base, base - up, base + down)
                     for first, count, base, up, down in host.read(one.lines, 'index', 'length', 'baseline', 'ascent', 'descent')]
    return rows


_AIR = 0.4          # between a formula on a line of its own and the next line, of the height of a line


def _settle(host, holder, puts, own, compose):
    """Room for the formulas on lines of their own that touch the next line; answers all that still touch one. More than once: the room
    sends lines on to the next page, and two that stood on two pages are then one above the other. But once for each two lines: there
    are styles whose paragraphs take no room between them."""
    given = set()
    for last in (False,) * 5 + (True,):
        rows = _rows(host, holder)
        stand = [(put.at,) + bounds for put, bounds in [(put, _stands(host, put.item)) for put in puts] if bounds]

        def inside(n):
            return [put for put in puts if rows[n].first <= put.at < rows[n].first + rows[n].count]

        moved = False
        for upper, lower, need in () if last else _crowded(rows, stand, _AIR):
            behind = rows[lower].first
            if behind in given or holder.characters[behind - 1].contents != '\r':        # (two lines of one paragraph)
                continue
            for n, side in ((upper, 'spaceAfter'), (lower, 'spaceBefore')):
                if any(id(put) in own for put in inside(n)):
                    paragraph = holder.characters[rows[n].first].paragraphs[0]
                    setattr(paragraph, side, getattr(paragraph, side) + need)
                    given.add(behind)
                    moved = True
                    break
        if not moved:
            def bare(n):        # (a line of nothing but formulas, or a table: no letters reach below it)
                inline = len(inside(n))
                return rows[n].count <= inline + 1 if inline else rows[n].count == 1 and holder.characters[rows[n].first].contents == chr(0x16)

            rows = [row._replace(top=row.baseline, bottom=row.baseline) if bare(n) else row for n, row in enumerate(rows)]
            return {id(put) for upper, lower, _ in _crowded(rows, stand) for put in inside(upper) + inside(lower)}
        compose()


MOST = 40
Placement = collections.namedtuple('Placement', 'number page own item text state why')


class Placed(list):
    """The formulas, a text after the other: those of the story, of its cells, of its notes and boxes; print() says what there is to know of them. Each: number; page (its name; None: overset);
    own (it stands on a line of its own); item (its frame, item.mathObjects[0] the formula); text (it in one line); state: 'formula',
    'text' (InDesign would not make it: it is there as that text), 'left out' (its place was not found in what InDesign brought in);
    why (of one that is text, or that has lost something)."""
    notes = ()

    def __str__(self):
        there = [one for one in self if one.state == 'formula']
        lines = ['PLACED' + (', with %d formula(s)%s' % (len(there), ' that InDesign can edit' if there else '') if self else '')]
        for state, said in (('text', 'AS TEXT, for InDesign made no formula of it'), ('left out', 'NOT PUT IN, for its place was not found in the text:'),
                            ('formula', 'NOT ALL OF IT')):
            some = [one for one in self if one.state == state and (one.why or state != 'formula')]
            for one in some[:MOST]:
                lines.append('  %s: %s"%s"%s' % (said, 'p.%s ' % one.page if one.page else '', _short(one.text), ' - ' + one.why if one.why else ''))
            if len(some) > MOST:
                lines.append('  (and %d more: the answer is a list)' % (len(some) - MOST))
        return '\n'.join(lines + ['  ' + note for note in self.notes])

    __repr__ = __str__


def _short(text):
    return text if len(text) <= 70 else text[:45] + ' ... ' + text[-20:]


def _pages(puts):
    return ', '.join(dict.fromkeys(str(one.page) for one in puts if one.page))


def _mine(document, styles):
    """{Word's name of a style: the document's own style, of paragraphs or of characters} - from the names place_word() was given."""
    kinds = [('paragraph', document.allParagraphStyles), ('character', document.allCharacterStyles)]
    out = {}
    for word, own in styles.items():
        if not isinstance(own, str):
            out[word] = own
            continue
        there = [style for _, all_of in kinds for style in all_of if style.name == own]
        if not there:
            raise ValueError('indesign.place_word(styles=...): this document has no style "%s" to put for Word\'s "%s" - its paragraph styles: %s; '
                             'its character styles: %s' % ((own, word) + tuple(', '.join(style.name for style in all_of) for _, all_of in kinds)))
        out[word] = there
    return out


def _dressed(host, document, stories, mine, before, noted):
    """The document's own styles in the place of Word's, and what came with the file for those alone taken away; what there is to say of it.
    noted: the notes that were there before."""
    came = {kind: [one for one in getattr(document, kind) if one.id not in ids] for kind, ids in before.items()}
    styles = {'ParagraphStyle': came['allParagraphStyles'], 'CharacterStyle': came['allCharacterStyles']}
    done, absent, gone = [], [], []
    for word, own in mine.items():
        # (InDesign writes some of Word's own names with a capital: "Footnote text".)
        its = next((style for same in (str, str.lower) for some in styles.values() for style in some if same(style.name) == same(word)), None)
        if its is None:
            absent.append(word)
            continue
        kind = type(its).__name__
        put = next((style for style in (own if isinstance(own, list) else [own]) if type(style).__name__ == kind), None)
        if put is None:
            raise ValueError('indesign.place_word(styles=...): Word\'s "%s" is a %s, and what is to take its place is not' % (word, kind))
        styles[kind].remove(its)
        its.remove(put)
        if word.lower() == 'footnote text' and kind == 'ParagraphStyle':        # (InDesign sets its notes in the style of its own footnote options)
            for note, _ in _texts(stories):
                if type(note).__name__ == 'Footnote' and note.id not in noted:
                    note.paragraphs.everyItem().applyParagraphStyle(put, False)
        done.append('%s -> %s' % (word, put.name))
    used = {kind: set() for kind in styles}
    for holder, _ in _texts(stories):
        for one, other in host.read(holder.textStyleRanges, 'appliedParagraphStyle.id', 'appliedCharacterStyle.id'):
            used['ParagraphStyle'].add(one)
            used['CharacterStyle'].add(other)
    left = []
    for kind, some in styles.items():
        over = {style.id: getattr(style.basedOn, 'id', None) for style in some}
        based = set()
        for one in used[kind]:
            while (one := over.get(one)) and one not in based:
                based.add(one)
        for style in some:
            if style.id in used[kind] or style.id in based:
                left.append(style.name)
            else:
                gone.append(style.name)
                style.remove()
    if not any(style.isValid for style in styles['ParagraphStyle']):
        some = [table for table in came['kinsokuTables'] if table.name.startswith('Word_')]
        gone += [table.name for table in some]
        for table in some:
            table.remove()
    unused = {swatch.id for swatch in document.unusedSwatches if swatch.name}
    for color in came['colors']:
        if color.id in unused:
            gone.append(color.name)
            color.remove()
    notes = []
    if done:
        notes.append('YOUR STYLES IN THE PLACE OF WORD\'S: ' + ', '.join(done) + (' - gone with them: ' + ', '.join(gone) if gone else ''))
    if left:
        notes.append('STILL WORD\'S, on text: ' + ', '.join(left))
    if absent:
        notes.append('not in this file, or the document\'s own already: ' + ', '.join(absent))
    return notes


_KINDS = ('allParagraphStyles', 'allCharacterStyles', 'colors', 'kinsokuTables')


def place_word(host, target, file, styles=None):
    story = target if type(target).__name__ == 'Story' else getattr(target, 'parentStory', None)
    if type(story).__name__ != 'Story' or not hasattr(target, 'place'):
        raise ValueError('indesign.place_word() puts a Word file into text: a text frame, a story, an insertion point or a stretch of text - not %r'
                         % (target,))
    held = list(story.textContainers)
    if not held:
        raise ValueError('indesign.place_word(): this story stands in no frame')
    app, document = host.app, host._document_of(story)
    if not hasattr(app, 'kesReadOffice'):
        raise ValueError('indesign.place_word(): this build of the plug-in holds no reader of Word files (app.kesReadOffice)')
    mine, dressed = _mine(document, styles or {}), []
    page, layer = getattr(held[0], 'parentPage', None) or document.pages[0], getattr(held[0], 'itemLayer', None) or document.activeLayer
    made = {}

    def make(number, holder, begin):
        if type(holder).__name__ == 'Story' and not any(_stands(host, frame) for frame in holder.textContainers):
            raise _Not('the text box it is in stands in text that does not fit')
        ink = _ink(host, document, holder.characters[begin])
        key = number, ink
        if key not in made:
            frame = None
            try:
                told_so = told[number].mathml.replace('<math', '<math mathcolor="%s"' % ink, 1) if ink else told[number].mathml
                math = document.createFromMathML(told_so, page, layer, [20, 20])
                frame = math.parent
                made[key] = frame, _shape(host, math)
            except (host.Error, _Not) as error:
                if frame is not None:
                    frame.remove()
                made[key] = error
        if isinstance(made[key], Exception):
            raise made[key]
        frame, shape = made[key]
        return (frame.duplicate(), shape), shape[3]

    def take(holder, begin, end):
        return ''.join(holder.characters.itemByRange(begin, end - 1).contents)

    def insert(holder, begin, end, ahead, what, behind, sits):
        size = holder.characters[begin].pointSize
        letters = holder.characters.itemByRange(begin, end - 1)
        if isinstance(what, str):
            if what:
                letters.contents = what
            else:
                letters.remove()
            return
        item, (_, em, hangs, _) = what
        _scaled(host, item, size / em)
        # (Inside the mark: in its size and colour. By itself it stands on the line whole: InDesign makes no room for what hangs below one.)
        _in_line(host, item, holder.insertionPoints[begin + 1], 0 if sits else -hangs * size / em)
        for letters, words in (holder.characters.itemByRange(begin + 2, end), behind), (holder.characters[begin], ahead):
            if words:
                letters.contents = words
            else:
                letters.remove()

    with tempfile.TemporaryDirectory(prefix='kes-word-') as folder:
        marked = Marked(file, folder, os.urandom(2).hex() + '-')
        told = mathml_of(marked.formulas, folder, app.kesReadOffice) if marked.formulas else {}
        with host.undo_step('Place ' + pathlib.Path(file).name), _held(host, document):
            before = {number for number, in host.read(document.stories, 'id')}
            had = {kind: {one.id for one in getattr(document, kind)} for kind in _KINDS} if mine else {}
            noted = {note.id for one in document.stories for note in one.footnotes} if mine else set()
            target.place(host.File(marked.path), False)
            # (A mark in a story that was there before: a document has one story for all its endnotes.)
            stories = [story] + [document.stories.itemByID(number) for number, words in host.read(document.stories, 'id', 'contents')
                                 if number != story.id and (number not in before or marked.formulas and marked.marks.search(str(words)))]
            if mine:
                dressed = _dressed(host, document, stories, mine, had, noted)
            more = _room(host, story) if marked.formulas else []
            texts = [(holder, words) for holder, words in _texts(stories) if marked.marks.search(words)] if marked.formulas else []
            puts = []
            for one in texts:           # (each formula makes its text longer: what comes behind it needs its room again)
                more += _room(host, story)
                puts += [put._replace(item=put.item and put.item[0]) for put in _put_in([one], marked.marks, told, make, take, insert, (host.Error, _Not))]
            for one in made.values():
                if not isinstance(one, Exception):
                    one[0].remove()
            own, touching = _arrange(host, texts, puts, marked, told, stories)
            more += _room(host, story) if marked.formulas else []
            found = collections.Counter(put.number for put in puts)
            puts = [put for put in puts if put.state != 'nothing']
            out = Placed(Placement(put.number, _page(host, put), id(put) in own, put.item, told[put.number].line, put.state, put.why or told[put.number].lost)
                         for put in puts)
            for one in marked.formulas:
                out += [Placement(one.number, None, one.own, None, told[one.number].line, 'left out',
                                  'if %s is found anywhere in the document, that is its place' % marked.mark(one.number))] * (one.times - found[one.number])
            out.notes = dressed + _notes(out, [one for one, put in zip(out, puts) if id(put) in touching], marked, stories, more)
    return out


class _Not(Exception):
    """Why a formula cannot be put in. (InDesign 21.6 ends when one goes into a text box that is anchored in overset text.)"""


def _room(host, story):
    """The pages a text needs, so that all of it stands somewhere; answers the frames it added. In text that is overset InDesign tells of
    no words in the cells of a table, and a text box has no place."""
    try:
        frames = host.flow(story, 2000)
        if not story.overflows:
            return frames
        why = 'it is longer than 2000 pages'
    except ValueError as error:
        why = str(error)
    raise ValueError('indesign.place_word(): the text does not fit, and cannot be given the room it needs (%s). Nothing was placed.' % why)


def _across(host, holder, at):
    """How wide the column is that a character stands in; 0 when it is overset."""
    if type(holder).__name__ == 'Cell':
        return holder.width - holder.leftInset - holder.rightInset
    frames = holder.characters[at].parentTextFrames
    return frames[0].textFramePreferences.textColumnFixedWidth if frames else 0


def _arrange(host, texts, puts, marked, told, stories):
    """The paragraphs of the formulas on lines of their own set as Word sets them, with room around them."""
    just = host.Justification
    sides = {'left': just.LEFT_ALIGN, 'right': just.RIGHT_ALIGN}
    numbers = {one.number for one in marked.formulas if one.own}

    def compose():
        for story in stories:
            story.recompose()

    own, touching = set(), set()        # (by id(): two that are alike are not one)
    for holder, words in texts:
        here = [put for put in puts if put.holder is holder]
        for put, hit in zip(here, marked.marks.finditer(words)):
            if put.number in numbers and put.state != 'nothing' and _alone(words, hit.start(), marked.marks):
                paragraph = holder.characters[put.at].paragraphs[0]
                width = _across(host, holder, put.at) if told[put.number].label and put.item is not None else 0
                paragraph.justification = just.LEFT_ALIGN if width else sides.get(told[put.number].align, just.CENTER_ALIGN)
                if paragraph.firstLineIndent:
                    paragraph.firstLineIndent = 0
                if width:
                    right = width - paragraph.rightIndent
                    paragraph.tabList = [{'alignment': host.TabStopAlignment.CENTER_ALIGN, 'position': (paragraph.leftIndent + right) / 2},
                                         {'alignment': host.TabStopAlignment.RIGHT_ALIGN, 'position': right}]
                own.add(id(put))
    compose()
    for holder, _ in texts:
        here = [put for put in puts if put.holder is holder and put.item is not None]
        if here:
            touching |= _settle(host, holder, here, own, compose)
    return own, touching


def _page(host, put):
    try:
        if put.item is not None and _stands(host, put.item) is None:
            return None
        page = put.item.parentPage if put.item is not None else put.holder.characters[put.at].parentTextFrames[0].parentPage
        return page.name if page is not None else None
    except (host.Error, IndexError):
        return None


def _notes(placed, touching, marked, stories, more):
    notes = []
    if marked.authors:
        notes.append('TRACKED CHANGES CAME WITHOUT WHO MADE THEM (InDesign leaves the names out): in the file they are by ' + ', '.join(marked.authors))
    if more:
        notes.append('The text goes on in %d frame(s) added for it, to p.%s' % (len(more), more[-1].parentPage.name))
    if touching:
        notes.append('CLOSE: formulas touch the line above or below on p.%s - more leading there, or a line of their own' % _pages(touching))
    if marked.old:
        notes.append('%d formula(s) of the old kinds (Equation Editor, MathType) are pictures, as Word has them' % marked.old)
    small = [story for story in stories if story.textContainers and story.overflows]
    if small:
        notes.append('TEXT THAT DOES NOT FIT ITS FRAME: %s' % ', '.join('p.%s "%s"' % (getattr(story.textContainers[0].parentPage, 'name', '-'), ' '.join(str(story.contents)[:60].split()))
                                                                        for story in small[:5]))
    if any(one.state == 'formula' for one in placed):
        notes.append('InDesign draws a formula in RGB: for print in black alone, indesign.draw_formulas(a copy of the document)')
    return notes


def draw_formulas(host, document, color):
    if type(document).__name__ != 'Document':
        raise ValueError('indesign.draw_formulas() takes a document, not %r' % (document,))
    left = []
    with host.undo_step('Draw the formulas'), _held(host, document):
        for frame in {item.id: item for item in document.allPageItems}.values():       # (one in a cell of a cell is told twice)
            if type(frame).__name__ not in ('Rectangle', 'Oval', 'Polygon') or not len(frame.mathObjects):
                continue
            math, letter = frame.mathObjects[0], frame.parent
            in_text = type(letter).__name__ == 'Character'
            try:
                data, _, _, boxes = _shape(host, math)
                top, start, bottom, end = frame.geometricBounds         # (one in text that does not fit has none)
                by, tall = (end - start) / data['width'], (bottom - top) / data['height']
                if (abs(tall - by) > 0.02 * by or frame.absoluteRotationAngle or frame.absoluteShearAngle or type(letter).__name__ == 'Group'
                        or in_text and frame.anchoredObjectSettings.anchoredPosition != host.AnchorPosition.INLINE_POSITION):
                    raise _Not('it does not stand as it was made')
            except (host.Error, _Not):
                left.append(frame)
                continue
            box = re.match('<svg[^>]*viewBox="([^ "]+) ([^ "]+) ([^ "]+) ([^ "]+)"[^>]*>', data['svg_str'])
            if boxes or box is None:        # (its letters would be missing, or it has a number in its MathML and is as wide as nothing)
                left.append(frame)
                continue
            svg = re.sub(' width="[^"]*" height="[^"]*"', ' width="%.4fpt" height="%.4fpt"' % (data['width'], data['height']), box.group(), count=1)
            # (With an empty rectangle of the whole size: without it the shapes would be as large as their ink, and stand elsewhere.)
            svg += '<rect x="%s" y="%s" width="%s" height="%s" fill="none" stroke="none"/>' % box.groups() + data['svg_str'][box.end():]
            shape = (frame.parentPage or document.pages[0]).kesPlaceSVG(svg, [20, 20])
            ink = color or (letter.fillColor if in_text else 'Black')
            for part in [shape] + list(getattr(shape, 'allPageItems', ())):
                if type(part).__name__ != 'Group' and part.fillColor.name != 'None':
                    part.fillColor, part.strokeColor = ink, 'None'
            shape.insertLabel('mathml', math.mathmlDescription)
            _scaled(host, shape, by)
            if in_text:
                _in_line(host, shape, letter.insertionPoints[-1], frame.anchoredObjectSettings.anchorYoffset)      # (behind it: in its size and colour)
            else:
                at, now = (one.resolve(host.AnchorPoint.TOP_LEFT_ANCHOR, host.CoordinateSpaces.PASTEBOARD_COORDINATES)[0] for one in (frame, shape))
                shape.move(None, [at[0] - now[0], at[1] - now[1]])
            frame.remove()
    return left
