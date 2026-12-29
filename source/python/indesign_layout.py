"""indesign.flow(), indesign.path_through() and indesign.compare_text(): the work behind the three, read when one of them is first called.

path_through and the comparing itself are Python alone and can be run without InDesign.
"""

import cmath
import collections
import difflib
import math
import pathlib
import re
import unicodedata
import xml.etree.ElementTree
import zipfile


# ---- flow ----

def _same(a, b):
    return all(abs(x - y) < 0.01 for x, y in zip(a, b))


def _on_page(host, item, page):
    """Where an item stands on its page, in the units of the rulers from the page's top left corner: [top, left, bottom, right] - and the
    page's own height and width. (geometricBounds counts from the ruler's origin, page.bounds from the spread's, so neither serves.)"""
    anchors, space = host.AnchorPoint, host.CoordinateSpaces.PASTEBOARD_COORDINATES

    def corners(one):
        return one.resolve(anchors.TOP_LEFT_ANCHOR, space)[0], one.resolve(anchors.BOTTOM_RIGHT_ANCHOR, space)[0]

    (x0, y0), (x1, y1) = corners(page)
    (left, top), (right, bottom) = corners(item)
    box = page.bounds
    height, width = box[2] - box[0], box[3] - box[1]
    across, down = width / (x1 - x0), height / (y1 - y0)
    return [(top - y0) * down, (left - x0) * across, (bottom - y0) * down, (right - x0) * across], height, width


def _margins(page, height, width):
    margins = page.marginPreferences
    left, right = margins.left, margins.right
    if page.side.name == 'LEFT_HAND':           # (there left is the inside margin, at the spine)
        left, right = right, left
    return [margins.top, left, height - margins.bottom, width - right]


def _follow(host, last, page, new):
    """A copy of the frame last on the page new - on its margins when last stands on those of its page, as far from the spine when one
    page is a left-hand and the other a right-hand one, and at the same place otherwise. All of its look comes with it: columns,
    insets, stroke, object style; its words are taken out."""
    stands, height, width = _on_page(host, last, page)
    frame = last.duplicate(new)
    frame.parentStory.contents = ''
    now, height2, width2 = _on_page(host, frame, new)
    top, left, bottom, right = stands
    if _same(stands, _margins(page, height, width)):
        wanted = _margins(new, height2, width2)
    elif {page.side.name, new.side.name} == {'LEFT_HAND', 'RIGHT_HAND'}:
        wanted = [top, width2 - right, bottom, width2 - left]
    else:
        wanted = stands
    if not _same(now, wanted):
        frame.geometricBounds = [bound + to - at for bound, to, at in zip(frame.geometricBounds, wanted, now)]
    return frame


def _blank_after(document, page):
    """The page after this one when nothing stands on it yet, or None."""
    at = page.documentOffset + 1
    if at >= document.pages.length:
        return None
    follows = document.pages[at]
    return follows if not follows.pageItems.length and not follows.parent.guides.length else None


def flow(host, target, most):
    if isinstance(most, bool) or not isinstance(most, int) or most < 1:
        raise ValueError('indesign.flow(): most is a whole number of pages, 1 or more - not %r' % (most,))
    story = target if type(target).__name__ == 'Story' else getattr(target, 'parentStory', None)
    if type(story).__name__ != 'Story':
        raise ValueError('indesign.flow() takes a story or a text frame, not %r' % (target,))
    held = list(story.textContainers)
    if not held:
        raise ValueError('indesign.flow(): this story stands in no frame')
    last = held[-1]
    story.recompose()
    if not story.overflows:
        return []
    if type(last).__name__ != 'TextFrame':
        raise ValueError('indesign.flow(): the last frame of this story is text on a path - give it a frame to go on in first')
    page = last.parentPage
    if page is None:
        raise ValueError('indesign.flow(): the last frame of this story stands on no page')
    if last.absoluteRotationAngle or last.absoluteShearAngle:
        raise ValueError('indesign.flow(): the last frame of this story is turned or slanted')
    document = page.parent.parent
    after = host.LocationOptions.AFTER
    made = []
    with host.undo_step('Flow the text'):
        while story.overflows and len(made) < most:
            new = _blank_after(document, page)          # (as InDesign's own autoflow: a page that is there is used first)
            if new is None:
                new = document.pages.add(after, page)
                if new.appliedMaster != page.appliedMaster:
                    new.appliedMaster = page.appliedMaster
            frame = _follow(host, last, page, new)
            last.nextTextFrame = frame
            story.recompose()
            if not frame.lines.count():         # (a frame a table runs on in holds no character, and one line)
                raise ValueError('indesign.flow(): what comes next does not go into a frame of this size, after "%s" on page %s - a table row, a '
                                 'picture or a keep option taller than the frame. Nothing was added.' % (last.contents[-20:].strip(), page.name))
            made.append(frame)
            last, page = frame, new
    return made


# ---- path_through ----

def _hobby(points, closed):
    """The handles of a smooth curve through the points, by John Hobby's rule (the one METAFONT draws with): [(in, out), ...]."""
    count = len(points)
    spans = count if closed else count - 1
    chord = [points[(k + 1) % count] - points[k] for k in range(spans)]
    length = [abs(one) for one in chord]
    turn = [0.0] * count                                        # how much the line of points turns at each
    for k in range(count):
        if closed or 0 < k < count - 1:
            turn[k] = cmath.phase(chord[k % spans] / chord[k - 1])
    theta = [0.0] * count
    for _ in range(400):                                        # (each row outweighs its neighbours twice: this settles)
        moved = 0.0
        for k in range(count):
            if closed or 0 < k < count - 1:
                before, after = 1 / length[k - 1], 1 / length[k % spans]
                value = -(before * theta[k - 1] + after * theta[(k + 1) % count] + 2 * before * turn[k] + after * turn[(k + 1) % count]) \
                        / (2 * before + 2 * after)
            elif k == 0:
                value = -theta[1] - turn[1]
            else:
                value = -theta[k - 1]
            moved = max(moved, abs(value - theta[k]))
            theta[k] = value
        if moved < 1e-12:
            break

    def reach(a, b):
        above = 2 + math.sqrt(2) * (math.sin(a) - math.sin(b) / 16) * (math.sin(b) - math.sin(a) / 16) * (math.cos(a) - math.cos(b))
        return above / (3 * (1 + (math.sqrt(5) - 1) / 2 * math.cos(a) + (3 - math.sqrt(5)) / 2 * math.cos(b)))

    into, out = list(points), list(points)
    for k in range(spans):
        after = (k + 1) % count
        leaves, arrives = theta[k], -turn[after] - theta[after]
        out[k] = points[k] + cmath.exp(1j * leaves) * chord[k] * reach(leaves, arrives)
        into[after] = points[after] - cmath.exp(-1j * arrives) * chord[k] * reach(arrives, leaves)
    return list(zip(into, out))


def path_through(points, corners, closed):
    try:
        spots = [complex(float(x), float(y)) for x, y in points]
    except (TypeError, ValueError):
        raise ValueError('indesign.path_through(): points are [x, y] pairs of numbers, [[20, 30], [60, 10], ...]') from None
    count = len(spots)
    if count < 2 or (closed and count < 3):
        raise ValueError('indesign.path_through(): %d point(s) make no %s' % (count, 'closed shape' if closed else 'line'))
    if not all(cmath.isfinite(one) for one in spots):
        raise ValueError('indesign.path_through(): a point is not a number')
    for k in range(count if closed else count - 1):
        if abs(spots[(k + 1) % count] - spots[k]) < 1e-9:
            raise ValueError('indesign.path_through(): point %d is at the same place as the next one%s'
                             % (k, ' (a closed path needs no last point on the first)' if k == count - 1 else ''))
    sharp = set()
    for one in ([] if corners is None else corners):
        if isinstance(one, bool) or not isinstance(one, int) or not -count <= one < count:
            raise ValueError('indesign.path_through(): corners are the numbers of points, 0 to %d - not %r' % (count - 1, one))
        sharp.add(one % count)
    handles = [(one, one) for one in spots]
    if closed and not sharp:
        handles = _hobby(spots, True)
    else:
        # From corner to corner, each stretch a curve of its own; two points in a row that are both corners: a straight line.
        order = list(range(count))
        if closed:
            first = min(sharp)
            order = [(first + k) % count for k in range(count + 1)]
        ends = [k for k, one in enumerate(order) if k in (0, len(order) - 1) or one in sharp]
        for begin, end in zip(ends, ends[1:]):
            if end - begin < 2:
                continue
            stretch = _hobby([spots[one] for one in order[begin:end + 1]], False)
            for k, (into, out) in enumerate(stretch):
                one = order[begin + k]
                was_in, was_out = handles[one]
                handles[one] = (was_in if k == 0 else into, was_out if k == len(stretch) - 1 else out)
    path = []
    for spot, (into, out) in zip(spots, handles):
        anchor = [spot.real, spot.imag]
        path.append(anchor if into == spot == out else [[into.real, into.imag], anchor, [out.real, out.imag]])
    return path


# ---- compare_text ----

_WORD = '{http://schemas.openxmlformats.org/wordprocessingml/2006/main}'
# What stands in a story's text and is no word of it: anchored objects, notes' and index marks, tables, breaks, joiners, a hyphen
# seen only at a line's end.
_NOT_WORDS = frozenset((0xFFFC, 0xFEFF, 0x04, 0x16, 0x03, 0x07, 0x08, 0xAD, 0x200B, 0x200C, 0x200D, 0x2060))
_TYPED = {0x2018: "'", 0x2019: "'", 0x201C: '"', 0x201D: '"', 0x2010: '-', 0x2011: '-', 0x2013: '-', 0x2014: '-', 0x2015: '-', 0x2212: '-',
          0x301C: '~', 0xFF5E: '~', 0x2028: ' ', 0x0B: ' ', 0x09: ' ', 0x0A: ' '}
_WITHOUT_SPACES = ((0x3040, 0x30FF), (0x3400, 0x9FFF), (0xAC00, 0xD7AF), (0x0E00, 0x0EFF))      # kana, kanji, hangul, Thai and Lao
MOST = 60


# What a .docx holds beside its body's text as Word shows it with the changes accepted: words deleted or moved away, settings (a w:tab
# there is a tab stop), the reading over characters, tables, text boxes, and a second copy of what older versions cannot show.
_NOT_BODY = frozenset([_WORD + one for one in ('del', 'moveFrom', 'pPr', 'rPr', 'rt', 'tbl', 'txbxContent')]
                      + ['{http://schemas.openxmlformats.org/markup-compatibility/2006}Fallback'])
_WORD_SIGNS = {_WORD + 'tab': '\t', _WORD + 'br': chr(0x2028), _WORD + 'cr': chr(0x2028), _WORD + 'noBreakHyphen': chr(0x2011)}


def _of_word(path):
    with zipfile.ZipFile(path) as package:
        body = xml.etree.ElementTree.fromstring(package.read('word/document.xml')).find(_WORD + 'body')
    lines, words = [], []

    def read(parent):
        for one in parent:
            if one.tag in _NOT_BODY:
                continue
            if one.tag == _WORD + 't':
                words.append(one.text or '')
            elif one.tag in _WORD_SIGNS:
                words.append(_WORD_SIGNS[one.tag])
            else:
                read(one)
                # A paragraph whose own mark is deleted or moved away goes on in the next one.
                mark = one.find('%spPr/%srPr' % (_WORD, _WORD)) if one.tag == _WORD + 'p' else None
                if one.tag == _WORD + 'p' and (mark is None or not {_WORD + 'del', _WORD + 'moveFrom'} & {change.tag for change in mark}):
                    lines.append(''.join(words))
                    words.clear()

    read(body)
    return '\r'.join(lines + [''.join(words)] if words else lines)


def _manuscript(given):
    is_path = isinstance(given, pathlib.PurePath) or (isinstance(given, str) and len(given) < 1000 and '\n' not in given and '\r' not in given
                                                     and re.search(r'\.(docx|txt|md)$', given, re.I))
    if not is_path:
        if not isinstance(given, str):
            raise ValueError('indesign.compare_text(): the manuscript is its text, or the path of a .docx, .txt or .md file - not %r' % (given,))
        return given
    path = pathlib.Path(given)
    if path.suffix.lower() == '.docx':
        return _of_word(path)
    data = path.read_bytes()
    for encoding in ('utf-8-sig', 'utf-16' if data[:2] in (b'\xff\xfe', b'\xfe\xff') else 'utf-8', 'cp932'):
        try:
            return data.decode(encoding)
        except UnicodeDecodeError:
            continue
    raise ValueError('indesign.compare_text(): %s is neither UTF-8, UTF-16 nor Shift_JIS text' % path)


def _is_mark(letter):
    return unicodedata.combining(letter) != 0 or ord(letter) in (0xFF9E, 0xFF9F)


def _quoted(text, places, begin, end):
    if begin == end:
        return ''
    stop = places[end - 1] + 1
    while stop < len(text) and _is_mark(text[stop]):
        stop += 1
    return text[places[begin]:stop]


def _reduced(text, how):
    """The letters that count, and where each stands in the text. Not 'exact': one space for several, none at a paragraph's ends,
    no empty paragraph."""
    kept, places = [], []

    def end_paragraph():
        while kept and kept[-1] == ' ':
            kept.pop()
            places.pop()

    for place, letter in enumerate(text):
        if letter == '\r':
            if how != 'exact':
                end_paragraph()
                if not kept or kept[-1] == '\r':
                    continue
            said = letter
        elif ord(letter) in _NOT_WORDS:
            continue
        elif how == 'exact':
            said = letter
        else:
            said = unicodedata.normalize('NFKC', letter.translate(_TYPED)).translate(_TYPED)
            whole = unicodedata.normalize('NFC', kept[-1] + said) if kept and _is_mark(letter) else ''
            if len(whole) == 1:                     # (an accent, or a half-width kana's voice, written as a character of its own)
                kept[-1] = whole
                continue
            if how == 'letters':
                said = ''.join(one for one in said if one.isalnum())
            elif said.isspace():
                said = ' ' if kept and kept[-1] not in ' \r' else ''
        for one in said:
            kept.append(one)
            places.append(place)
    if how != 'exact':
        end_paragraph()
        if kept and kept[-1] == '\r':
            kept.pop()
            places.pop()
    return ''.join(kept), places


Difference = collections.namedtuple('Difference', 'page place kind there manuscript')


class Comparison(list):
    """The differences, in the order of the text; print() says them. Each: page (None: overset), place (story.characters[place]), kind
    ('changed', 'missing' from the document, 'added' in it), there (the document's words), manuscript (its words)."""
    counted = ''

    def __str__(self):
        if not self:
            return 'THE SAME: ' + self.counted
        lines = ['%d DIFFERENCE(S): %s' % (len(self), self.counted)]
        for one in self[:MOST]:
            where = 'p.%s' % one.page if one.page is not None else 'overset'
            said = {'changed': '"%s" - the manuscript has "%s"' % (_short(one.there), _short(one.manuscript)),
                    'missing': 'MISSING HERE: "%s"' % _short(one.manuscript),
                    'added': 'NOT IN THE MANUSCRIPT: "%s"' % _short(one.there)}[one.kind]
            lines.append('  %s, character %d: %s' % (where, one.place, said))
        if len(self) > MOST:
            lines.append('  (and %d more: the answer is a list)' % (len(self) - MOST))
        return '\n'.join(lines)

    __repr__ = __str__


def _short(text):
    text = text.replace('\r', chr(0xB6)).replace(chr(0x2028), ' / ')
    return text if len(text) <= 70 else text[:45] + ' ... ' + text[-20:]


def differences(there, manuscript, how):
    """Python alone: [(place in there, words there, words of the manuscript)], and how many letters of each were compared."""
    manuscript = manuscript.replace('\r\n', '\r').replace('\n', '\r')
    a, at_a = _reduced(there, how)
    b, at_b = _reduced(manuscript, how)
    counts = len(a.replace('\r', '')), len(b.replace('\r', ''))
    at_a.append(len(there))
    at_b.append(len(manuscript))
    lines_a, lines_b = _lines(a), _lines(b)
    starts_a, starts_b = _starts(lines_a), _starts(lines_b)
    found = []
    for tag, a0, a1, b0, b1 in difflib.SequenceMatcher(None, lines_a, lines_b, False).get_opcodes():
        if tag == 'equal':
            continue
        begin_a, begin_b = starts_a[a0], starts_b[b0]
        for i0, i1, j0, j1 in _inside(a[begin_a:starts_a[a1]], b[begin_b:starts_b[b1]]):
            i0, i1, j0, j1 = i0 + begin_a, i1 + begin_a, j0 + begin_b, j1 + begin_b
            found.append((at_a[i0], _quoted(there, at_a, i0, i1), _quoted(manuscript, at_b, j0, j1)))
    return found, counts


def _lines(text):
    # Each paragraph with its own return: a return that is there on one side alone is a difference too.
    return re.findall(r'[^\r]*\r|[^\r]+', text)


def _starts(lines):
    out = [0]
    for line in lines:
        out.append(out[-1] + len(line))
    return out


def _parts(text):
    # Words, where the writing parts them; letter by letter where it does not (Japanese, Chinese, Thai), and signs one by one.
    out = []
    for piece in re.findall(r'\w+ ?|\W', text):         # (a space with its word: half the pieces, and none of them everywhere)
        word = ''
        for one in piece:
            if any(low <= ord(one) <= high for low, high in _WITHOUT_SPACES):
                if word:
                    out.append(word)
                    word = ''
                out.append(one)
            else:
                word += one
        if word:
            out.append(word)
    return out


def _inside(a, b):
    parts_a, parts_b = _parts(a), _parts(b)
    starts_a, starts_b = _starts(parts_a), _starts(parts_b)
    begin, ends = 0, 0                              # what is alike at both ends is not weighed at all
    least = min(len(parts_a), len(parts_b))
    while begin < least and parts_a[begin] == parts_b[begin]:
        begin += 1
    while ends < least - begin and parts_a[-1 - ends] == parts_b[-1 - ends]:
        ends += 1
    middle_a, middle_b = parts_a[begin:len(parts_a) - ends], parts_b[begin:len(parts_b) - ends]
    seen = collections.Counter(middle_b)
    if sum(seen[one] for one in middle_a) > 20000000:       # (minutes of comparing: said as one difference)
        steps = [('replace', 0, len(middle_a), 0, len(middle_b))]
    else:
        steps = difflib.SequenceMatcher(None, middle_a, middle_b, False).get_opcodes()
    out = []
    for tag, i0, i1, j0, j1 in steps:
        if tag == 'equal':
            continue
        one = [starts_a[i0 + begin], starts_a[i1 + begin], starts_b[j0 + begin], starts_b[j1 + begin]]
        if out and one[0] - out[-1][1] <= 1 and one[2] - out[-1][3] <= 1:      # one letter alike between two differences: one difference
            out[-1][1], out[-1][3] = one[1], one[3]
        else:
            out.append(one)
    for one in out:
        while one[0] < one[1] and one[2] < one[3] and a[one[1] - 1] == b[one[3] - 1] and not a[one[1] - 1].isalnum():
            one[1] -= 1                             # ("brown " against "red ": the space is the same)
            one[3] -= 1
    return [tuple(one) for one in out]


def compare_text(host, target, manuscript, how):
    if how not in ('exact', 'typing', 'letters'):
        raise ValueError("indesign.compare_text(): how is 'exact', 'typing' or 'letters', not %r" % (how,))
    kind = type(target).__name__
    text = target.parentStory.texts[0] if kind == 'TextFrame' else target.texts[0] if kind in ('Story', 'Cell', 'Footnote', 'Endnote') else target
    words = getattr(text, 'contents', None)
    if not isinstance(words, str) or not hasattr(text, 'characters'):
        raise ValueError('indesign.compare_text() compares one text: a story, a text frame (its whole story), a cell or a stretch of text - not %r'
                         % (target,))
    found, counts = differences(words, _manuscript(manuscript), how)
    out = Comparison()
    out.counted = '%d letters here, %d in the manuscript, compared %s' % (counts[0], counts[1], {
        'exact': 'as they are', 'typing': 'past the kind of quotation marks and dashes, widths, spaces and empty paragraphs',
        'letters': 'by letters and digits alone'}[how])
    for place, there, wanted in found:
        page = None
        if words:
            frames = text.characters[min(place, len(words) - 1)].parentTextFrames
            if frames:
                stood = getattr(frames[0], 'parentPage', None)
                page = stood.name if stood is not None else 'pasteboard'
        out.append(Difference(page, place, 'changed' if there and wanted else 'missing' if wanted else 'added', there, wanted))
    return out
