"""indesign_show - a thing of InDesign's in the fewest words that say all of it: what the last expression of a tool's run gives when it is an object of the DOM
(or a list of them), and what indesign.show() prints. Made for an AI that reads it and writes the next line from it: boxes are geometricBounds as they
are, names are the DOM's, an id stands in front; what is as InDesign makes it by itself is not said, and what is cut is said to be cut.
It only reads. Read when it is first needed (indesign.py, _carried)."""
import re

UNITS = {'MILLIMETERS': 'mm', 'POINTS': 'pt', 'CENTIMETERS': 'cm', 'INCHES': 'in', 'INCHES_DECIMAL': 'in', 'PICAS': 'picas', 'CICEROS': 'ciceros', 'Q': 'Q', 'HA': 'ha',
         'PIXELS': 'px', 'AGATES': 'agates', 'AMERICAN_POINTS': 'US pt', 'MILS': 'mils', 'U': 'U', 'BAI': 'bai'}
POINTS = {'MILLIMETERS': 72 / 25.4, 'CENTIMETERS': 720 / 25.4, 'INCHES': 72.0, 'INCHES_DECIMAL': 72.0, 'PICAS': 12.0, 'CICEROS': 12.7878751998, 'Q': 18 / 25.4, 'HA': 18 / 25.4, 'AGATES': 72 / 14}
SIGNS = {'\r': '', '\n': ' / ', '\t': '\t', '\x16': '<table>', '\x04': '<footnote>', chr(0xfffc): '<anchored>', '\x18': '<page number>', '\x19': '<section name>', '\x07': '<indent here>',
         '\x08': '<right tab>', '\x03': '<end nested style>', chr(0xfeff): '<mark>', chr(0xad): '<soft hyphen>', chr(0x2028): ' / '}
PICTURES = ('Image', 'PDF', 'EPS', 'WMF', 'PICT', 'ImportedPage', 'Graphic')
ITEMS = 120         # lines of a document's items before the pages are counted instead
STYLES = 40
WHOLE = 12000       # characters of a story's words that are given whole
LINES = 60          # things of a list that have a line each
VALUES = 90         # properties of a thing that are all said


class _Seen:
    """One reading: what was looked up once (fonts, colours), and the units."""

    def __init__(self, indesign):
        self.i = indesign
        self.names = {}
        self.strokes = None

    def name(self, one):
        # A font, a colour, a style, by its name - asked once for each.
        if one is None or isinstance(one, str):
            return one or ''
        key = getattr(one, '_spec', None) or id(one)
        if key not in self.names:
            try:
                said = str(one.name).replace('\t', ' ')
                if kind(one) in LISTS:
                    said = self.grouped(one.parent) + said
                self.names[key] = said
            except Exception:
                self.names[key] = '?'
        return self.names[key]

    def grouped(self, group):
        # 'Screen:' before the name of a style that stands in the group Screen: two groups can each have a style of one name.
        said = ''
        while kind(group).endswith('StyleGroup'):
            said, group = self.name(group) + ':' + said, group.parent
        return said

    def points(self, one, weight):
        # A stroke's weight in points: it is read in the script's unit, or in the document's own for strokes.
        if self.strokes is None:
            try:
                unit = word(self.i.app.scriptPreferences.measurementUnit)
                if unit == 'AUTO_VALUE':
                    unit = word(up_to_document(one).viewPreferences.strokeMeasurementUnits)
            except Exception:
                unit = 'POINTS'
            self.strokes = POINTS.get(unit, 1.0)
        return weight * self.strokes if isinstance(weight, (int, float)) else weight


def num(x):
    if isinstance(x, float):
        x = round(x, 3)
        return '%d' % x if x == int(x) else ('%.3f' % x).rstrip('0')
    return str(x)


def box(bounds):
    return ' '.join(num(x) for x in bounds)


def word(value):
    # An enumerator by its own word: TextWrapModes.BOUNDING_BOX_TEXT_WRAP -> BOUNDING_BOX_TEXT_WRAP. A file's path, a date: as they are.
    if isinstance(value, float):
        return num(value)
    first, dot, last = str(value).rpartition('.')
    return last if dot and first.isidentifier() and last.isidentifier() and not isinstance(value, str) else str(value)


def text(words, most=None):
    if most is not None:
        words = str(words).replace(chr(0xfeff), '')     # (an XML tag's ends: not in what is said in short)
    said = ''.join(SIGNS.get(c, c if c >= ' ' else '<%02x>' % ord(c)) for c in str(words))
    return said if most is None or len(said) <= most else said[:most].rstrip() + '...'


def read(seen, things, *names):
    # One request for each name; where the things do not all have a name, each is asked by itself and None stands for what one has not.
    things = list(things)
    if not things:
        return []
    columns = []
    for name in names:
        try:
            columns.append([row[0] for row in seen.i.read(things, name)])
        except Exception:
            column = []
            for one in things:
                try:
                    value = one
                    for step in name.split('.'):
                        value = getattr(value, step) if value is not None else None
                    column.append(value)
                except Exception:
                    column.append(None)
            columns.append(column)
    return list(zip(*columns))


def kind(one):
    return type(one).__name__


def rows_of(seen, things, *names):
    # read(), kind by kind, in the order of things.
    kinds, out = {}, [None] * len(things)
    for n, one in enumerate(things):
        kinds.setdefault(kind(one), []).append(n)
    for places in kinds.values():
        for n, row in zip(places, read(seen, [things[n] for n in places], *names)):
            out[n] = row
    return out


# ---- stories ----------------------------------------------------------------------------------------------------------

def story_lines(seen, stories):
    """{id: (words of its frame's line, overset, frames)} for the stories of a document, in few requests."""
    said = {}
    for story, row in zip(stories, read(seen, stories, 'id', 'length', 'contents', 'overflows', 'textContainers', 'kesVertical')):
        number, length, words, over, frames, runs = row
        words = words if isinstance(words, str) else str(words)
        try:
            styles = [seen.name(one) for one in story.paragraphs.everyItem().appliedParagraphStyle] if length else []
        except Exception:
            styles = []
        made = bracketed(counted(styles)) if styles else ''
        tables = table_heads(seen, story) if '\x16' in words else []
        short = text(words.replace(chr(0xfeff), '').replace('\r', ' / ').strip(' /'), 60)
        if tables and set(short) <= set('<table> /'):
            short = ''
        line = 'story %d %s%s%s%s' % (number, 'VERTICAL ' if runs else '', made + ' ' if made else '', '"%s"' % short if short else ('' if tables else 'empty'), ' (%d characters)' % length if len(words) > 60 else '')
        said[number] = (line.strip() + (', ' + '; '.join(tables) if tables else ''), over, [one for one in (frames or []) if one is not None])
    return said


def bracketed(name):
    return name if name[:1] == '[' and name[-1:] == ']' and ', ' not in name else '[%s]' % name


def counted(names):
    count = {}
    for one in names:
        count[one] = count.get(one, 0) + 1
    return ', '.join(name + (' x%d' % n if n > 1 else '') for name, n in count.items())


def table_heads(seen, story):
    out = []
    for table in story.tables:
        number, head, across = read(seen, [table], 'id', 'headerRowCount', 'columnCount')[0]
        first = [text(one, 20) for one in table.rows[0].cells.everyItem().contents][:8]
        out.append('table %d, %d rows x %d columns%s: %s ...' % (number, len(table.rows), across, ' (%d header)' % head if head else '', ' | '.join(first)))
    return out


# ---- items ------------------------------------------------------------------------------------------------------------

BASE = ('id', 'name', 'geometricBounds', 'itemLayer', 'fillColor', 'strokeColor', 'strokeWeight', 'rotationAngle', 'locked', 'visible', 'nonprinting', 'label', 'appliedObjectStyle', 'fillTint', 'strokeTint')
# What is said besides where it is otherwise than InDesign makes it: (the property, what it is then, how it is said - None: by its name).
MORE = (('strokeType.name', 'Solid', 'stroke type'), ('strokeAlignment', 'CENTER_ALIGNMENT', 'stroke'), ('shearAngle', 0.0, 'sheared'), ('horizontalScale', 100.0, None), ('verticalScale', 100.0, None),
        ('overprintFill', False, 'fill overprints'), ('overprintStroke', False, 'stroke overprints'), ('textWrapPreferences.textWrapMode', 'NONE', 'wrap'),
        ('transparencySettings.blendingSettings.opacity', 100.0, 'opacity'), ('transparencySettings.blendingSettings.blendMode', 'NORMAL', 'blend'),
        ('transparencySettings.dropShadowSettings.mode', 'NONE', 'shadow'), ('fillTransparencySettings.blendingSettings.opacity', 100.0, 'fill opacity'),
        ('strokeTransparencySettings.blendingSettings.opacity', 100.0, 'stroke opacity'), ('objectExportOptions.customAltText', '', 'alt text'))
MORE_TEXT = (('textFramePreferences.textColumnCount', 1, 'columns'), ('textFramePreferences.insetSpacing', [0.0, 0.0, 0.0, 0.0], 'inset'), ('textFramePreferences.verticalJustification', 'TOP_ALIGN', 'vertical'),
             ('textFramePreferences.autoSizingType', 'OFF', 'auto-size'), ('textFramePreferences.ignoreWrap', False, 'ignores wrap'), ('textFramePreferences.firstBaselineOffset', 'ASCENT_OFFSET', 'first baseline'))
MORE_FRAME = (('frameFittingOptions.autoFit', False, 'autoFit'),)
CORNERS = ('topLeftCornerOption', 'topRightCornerOption', 'bottomLeftCornerOption', 'bottomRightCornerOption', 'topLeftCornerRadius', 'topRightCornerRadius', 'bottomLeftCornerRadius', 'bottomRightCornerRadius')


def more_words(seen, things):
    # For each thing what it has otherwise than InDesign makes one: asked kind by kind, one request for a property.
    said, kinds = [''] * len(things), {}
    for n, one in enumerate(things):
        kinds.setdefault(kind(one), []).append(n)
    for sort, places in kinds.items():
        some = [things[n] for n in places]
        if sort in PICTURES or not hasattr(some[0], 'transparencySettings'):
            continue
        asked = MORE + (MORE_TEXT if sort == 'TextFrame' else MORE_FRAME if sort in ('Rectangle', 'Oval', 'Polygon') else ())
        for n, row in zip(places, read(seen, some, *[name for name, _, _ in asked])):
            for (name, plain, words), value in zip(asked, row):
                if value is None or value == plain or word(value) == word(plain) or isinstance(plain, list) and not any(value if isinstance(value, list) else [value]):
                    continue
                said[n] += ', ' + (words if value is True else '%s %s' % (words or name, box(value) if isinstance(value, list) else '"%s"' % text(value, 40) if name.endswith('Text') else word(value)))
        if sort in ('Rectangle', 'TextFrame', 'Polygon', 'GraphicLine'):
            for n, row in zip(places, read(seen, some, *CORNERS)):
                shapes = [word(x) for x in row[:4]]
                if None not in row and any(x != 'NONE' for x in shapes):
                    each = ['%s %s' % (shape, num(size)) if shape != 'NONE' else 'none' for shape, size in zip(shapes, row[4:])]
                    said[n] += ', corners ' + (each[0] if len(set(each)) == 1 else ' / '.join(each) + ' (top left, top right, bottom left, bottom right)')
    return said


def item_lines(seen, things, story=None, usual=None, place=''):
    """A line for each item, a group's own under it. story: story_lines() of its document; usual: the layer that is not said."""
    things = [one for one in things if one is not None]
    out = []            # (id, kind, box, what is said behind the box, the lines under it)
    for one, row, besides in zip(things, rows_of(seen, things, *BASE), more_words(seen, things)):
        number, name, bounds, layer, fill, stroke, weight, turn, locked, visible, quiet, label, look, tint, line_tint = row
        sort = kind(one)
        said = ''
        if label:
            said += ', label "%s"' % text(label, 40)
        if sort == 'Group':
            fill = stroke = None        # (its items say theirs)
        if fill is not None and seen.name(fill) not in ('None', ''):
            said += ', fill ' + seen.name(fill) + tinted(tint)
        if stroke is not None and weight and seen.name(stroke) not in ('None', ''):
            said += ', stroke %s %s%s' % (num(seen.points(one, weight)), seen.name(stroke), tinted(line_tint))
        if turn:
            said += ', turned %s' % num(turn)
        if look is not None and seen.name(look)[:1] not in ('[', ''):
            said += ', object style ' + seen.name(look)
        said += ''.join(', ' + what for what, so in (('LOCKED', locked), ('HIDDEN', visible is False), ('nonprinting', quiet)) if so)
        if layer is not None and usual is not None and seen.name(layer) != usual:
            said += ', on ' + seen.name(layer)
        said += besides
        below = []
        if sort == 'TextFrame':
            said += frame_words(seen, one, story)
        elif sort == 'Group':
            inside = list(one.pageItems)
            said += ', holding %d' % len(inside)
            below = item_lines(seen, inside, story, seen.name(layer) if layer is not None and usual is not None else usual, place + '  ')
        elif sort in PICTURES:
            said += picture_words(seen, one)
        elif sort == 'MultiStateObject':
            said += ', states ' + ', '.join(text(x, 20) for x in one.states.everyItem().name)
        else:
            said += held_words(seen, one, bounds)
        out.append((number, sort + (' "%s"' % text(name, 40) if name else ''), bounds, said, below))
    return folded(out, place)


def tinted(tint):
    return ' %s%%' % num(tint) if isinstance(tint, (int, float)) and 0 <= tint < 100 else ''


def folded(rows, place):
    # Cut marks, rules, the boxes of a grid: what stands in a row and differs in nothing but its place is one line.
    said, n = [], 0
    while n < len(rows):
        number, sort, bounds, words, below = rows[n]
        end = n + 1
        while end < len(rows) and not below and bounds and rows[end][1] == sort and rows[end][3] == words and not rows[end][4] and rows[end][2]:
            end += 1
        if end - n >= 5:
            all_of = [one[2] for one in rows[n:end]]
            said.append('%s%d %s%s: %s ... %s, all within %s' % (place, end - n, sort, words, number, rows[end - 1][0], box(
                [min(one[0] for one in all_of), min(one[1] for one in all_of), max(one[2] for one in all_of), max(one[3] for one in all_of)])))
            n = end
            continue
        said.append('%s%s %s %s%s' % (place, number, sort, box(bounds) if bounds else 'no box', words))
        said += below
        n += 1
    return said


def held_words(seen, one, bounds):
    said = ''
    try:
        for graphic in list(one.allGraphics)[:1]:
            said += ', holds %s%s' % (kind(graphic), picture_words(seen, graphic, bounds))
    except Exception:
        pass
    try:
        for path in one.textPaths:
            said += ', text on its path: story %d "%s"' % (path.parentStory.id, text(path.contents, 40))
    except Exception:
        pass
    return said


def frame_words(seen, one, story):
    try:
        number = one.parentStory.id
    except Exception:
        return ''
    if story is None or number not in story:
        story = story_lines(seen, [one.parentStory])
    line, over, frames = story[number]
    ids = [row[0] for row in rows_of(seen, frames, 'id')]
    mine = one.id
    at = ids.index(mine) if mine in ids else 0
    thread = ''
    if len(ids) > 1:
        chain = ' > '.join(str(x) for x in ids) if len(ids) <= 12 else '%d ... %d' % (ids[0], ids[-1])
        thread = ', frame %d of %d' % (at + 1, len(ids)) + (' (%s)' % chain if at == 0 else '')
        line = line if at == 0 else 'story %d' % number
    return ', ' + line + thread + (', OVERSET' if over and at == len(ids) - 1 else '')


def picture_words(seen, graphic, frame=None):
    said = ''
    try:
        link = graphic.itemLink
        if link is not None:
            name, status = read(seen, [link], 'name', 'status')[0]
            said += ' ' + name + ('' if word(status) == 'NORMAL' else ' ' + word(status))
    except Exception:
        pass
    ppi, scale, bounds, space = read(seen, [graphic], 'effectivePpi', 'horizontalScale', 'geometricBounds', 'space')[0]
    if ppi:
        said += ' %s ppi' % '/'.join(dict.fromkeys(num(round(x)) for x in ppi))
    if scale is not None:
        said += ' at %s%%' % num(round(scale, 1))
    if space:
        said += ' ' + str(space)
    try:
        path = graphic.clippingPath
        sort, names = word(path.clippingType), list(path.photoshopPathNames)
        if sort != 'NONE':
            said += ', clipped by %s%s' % (sort, ' "%s"' % path.appliedPathName if sort == 'PHOTOSHOP_PATH' else '')
        elif names:
            said += ', has a path for clipping: ' + ', '.join('"%s"' % one for one in names[:4])
    except Exception:
        pass
    if frame and bounds and any(abs(a - b) > 0.05 for a, b in zip(frame, bounds)):
        said += ', picture box ' + box(bounds)
    return said


# ---- a document -------------------------------------------------------------------------------------------------------

def units(seen, document):
    view = document.viewPreferences
    try:
        own = seen.i.app.scriptPreferences.measurementUnit
    except Exception:
        own = None
    if own is not None and word(own) != 'AUTO_VALUE':
        return UNITS.get(word(own), word(own).lower())
    a, b = (UNITS.get(word(x), word(x).lower()) for x in (view.verticalMeasurementUnits, view.horizontalMeasurementUnits))
    return a if a == b else '%s down, %s across' % (a, b)


def page_lines(pages, names):
    # (n, what is said of the page, its items' lines): pages a story only runs on through are one line.
    import re
    goes = lambda lines: re.fullmatch(r'  (\d+) (.*, )frame (\d+) of (\d+)', lines[0]) if len(lines) == 1 else None
    said, i = [], 0
    while i < len(pages):
        n, line, lines = pages[i]
        first, end = goes(lines), i + 1
        while first and end < len(pages):
            other = goes(pages[end][2])
            if not other or pages[end][0] != pages[end - 1][0] + 1 or pages[end][1] != line or other[2] != first[2] or int(other[3]) != int(first[3]) + end - i or other[4] != first[4]:
                break
            end += 1
        if first and end - i >= 4:
            said.append('p.%s-%s (%d pages)%s: one each, %s ... %s %sframes %s-%d of %s' % (names[n], names[pages[end - 1][0]], end - i, line, first[1], goes(pages[end - 1][2])[1], first[2], first[3], int(first[3]) + end - i - 1, first[4]))
            i = end
            continue
        said.append('p.%s' % names[n] + (' (page %d of the file)' % (n + 1) if str(n + 1) != names[n] else '') + line + ':')
        said += lines
        i += 1
    return said


def paged(at, names):
    # p.1-50 (50 pages); p.3, 5, 7, 9 ... 299 (149 pages): places in the file, said by the pages' names.
    runs = []
    for n in at:
        if runs and n == runs[-1][1] + 1:
            runs[-1][1] = n
        else:
            runs.append([n, n])
    words = [names[a] if a == b else '%s-%s' % (names[a], names[b]) for a, b in runs]
    return 'p.%s%s' % (', '.join(words) if len(words) <= 12 else '%s ... %s' % (', '.join(words[:5]), words[-1]), ' (%d pages)' % len(at) if len(at) > 1 else '')


def commonest(names):
    return max(dict.fromkeys(names), key=names.count) if names else None


def document_lines(seen, d, short=False):
    pref = d.documentPreferences
    unit = units(seen, d)
    pages = list(d.pages)
    page = read(seen, pages, 'name', 'bounds', 'appliedMaster', 'id', 'marginPreferences.top', 'marginPreferences.left', 'marginPreferences.bottom', 'marginPreferences.right',
                'marginPreferences.columnCount', 'marginPreferences.columnGutter')
    sizes, margins = ['%s x %s' % (num(row[1][3] - row[1][1]), num(row[1][2] - row[1][0])) for row in page], [(row[4:8], row[8], row[9]) for row in page]
    usual, margin = commonest(sizes), commonest(margins)
    bleed = [pref.documentBleedTopOffset, pref.documentBleedInsideOrLeftOffset, pref.documentBleedBottomOffset, pref.documentBleedOutsideOrRightOffset]
    head = '%s: %d page%s %s %s (wide x high)%s' % (d.name, len(pages), '' if len(pages) == 1 else 's', usual, unit, ', facing' if pref.facingPages else '')
    head += '; margins %s (top left bottom right)%s' % (box(margin[0]), ', %d columns, gutter %s' % (margin[1], num(margin[2])) if margin[1] > 1 else '')
    head += '; bleed %s; %s' % (num(bleed[0]) if len(set(bleed)) == 1 else box(bleed), 'never saved' if not d.saved else 'changed since it was saved' if d.modified else 'saved')
    if short:
        return [head]
    origin, zero = word(d.viewPreferences.rulerOrigin), d.zeroPoint
    said = [head, "Boxes are geometricBounds: top left bottom right in %s from each %s%s, front item first; type, leading, strokes in pt. An item's look, turn, corners, wrap, effects, columns, inset are said where they are not InDesign's default." % (
        unit, {'PAGE_ORIGIN': "page's corner", 'SPREAD_ORIGIN': "SPREAD's corner", 'SPINE_ORIGIN': "spread's SPINE"}.get(origin, origin), ', ZERO POINT MOVED to %s' % box(zero) if any(zero) else '')]
    layers = read(seen, d.layers, 'name', 'visible', 'locked', 'printable')
    if len(layers) > 1 or layers[0][1:] != (True, False, True):
        said.append('layers, top first: ' + ', '.join(name + ''.join(' (%s)' % what for what, so in (('hidden', not there), ('locked', locked), ('not printed', not printed)) if so)
                                                      for name, there, locked, printed in layers))
    sections = read(seen, d.sections, 'pageStart.name', 'length', 'sectionPrefix', 'alternateLayout')
    if len(sections) > 1:
        said.append('sections: ' + '; '.join('from p.%s, %s page(s)%s%s' % (row[0], row[1], ', prefix "%s"' % row[2] if row[2] else '', ', layout "%s"' % row[3] if row[3] else '') for row in sections))
    flat = [one for spread in d.spreads for one in spread.pageItems]
    few = len(d.stories) <= 300
    story = story_lines(seen, list(d.stories)) if few and len(flat) <= ITEMS else {}
    layer = commonest([seen.name(row[0]) for row in rows_of(seen, flat, 'itemLayer')]) if len(layers) > 1 else None
    if layer and len(flat) <= ITEMS:
        said.append('on layer %s unless said' % layer)
    where = {}
    for one, row in zip(flat, rows_of(seen, flat, 'parentPage')):
        where.setdefault(row[0].id if row[0] is not None else None, []).append(one)
    alike, sample, full = {}, None, []
    for n, row in enumerate(page):
        mine = where.get(row[3], [])
        line = ' [%s]' % seen.name(row[2]) if row[2] is not None else ' [no parent]'
        if sizes[n] != usual:
            line += ' %s' % sizes[n]
        if margins[n] != margin:
            line += ' margins %s%s' % (box(margins[n][0]), ', %d columns' % margins[n][1] if margins[n][1] > 1 else '')
        if len(flat) > ITEMS or not mine:
            alike.setdefault(line + ': ' + (counted([kind(one) for one in mine]) or 'nothing of its own'), []).append(n)
            if mine and len(mine) <= ITEMS // 3 and (sample is None or len(mine) > len(sample[1]) and n < 8):
                sample = (row[0], mine)
            if len(flat) > ITEMS:
                continue
        if mine:
            full.append((n, line, item_lines(seen, mine, story, layer, '  ')))
    said += page_lines(full, [row[0] for row in page])
    for line, at in alike.items():
        said.append(paged(at, [row[0] for row in page]) + line)
    if len(flat) > ITEMS:
        said.append('(%d items: counted only%s. End on a page - doc.pages[n] - for its own.)' % (len(flat), ', but for p.%s, below' % sample[0] if sample else ''))
        if sample:
            said.append('p.%s:' % sample[0])
            said.extend(item_lines(seen, sample[1], story_lines(seen, [x for x in dict.fromkeys(row[0] for row in rows_of(seen, sample[1], 'parentStory')) if x is not None]), layer, '  '))
        over = [(number, frames[-1]) for number, full, frames in read(seen, d.stories, 'id', 'overflows', 'textContainers') if full and frames]
        if over:
            pages = rows_of(seen, [frame for _, frame in over], 'parentPage.name', 'id')
            said.append('OVERSET: ' + listed(['story %d in %s (%s)' % (number, at[1], 'p.' + at[0] if at[0] else 'pasteboard') for (number, _), at in zip(over, pages)], 30))
    if where.get(None):
        said.append('on the pasteboard:')
        said.extend(item_lines(seen, where[None][:ITEMS], story, layer, '  '))
    for one in d.masterSpreads:
        held = list(one.pageItems)
        used = sum(1 for row in page if row[2] is not None and row[2].id == one.id)
        said.append('parent %s, on %d page(s)%s' % (one.name, used, ':' if held else ': empty'))
        said.extend(item_lines(seen, held[:ITEMS], story, layer, '  '))
    for number, (line, over, frames) in story.items():
        if not frames and 'empty' not in line:
            said.append('in no frame: ' + line)
    return said + style_list(seen, d) + swatch_list(seen, d) + also(seen, d, few)


def also(seen, d, few):
    count = []
    for what in ('hyperlinks', 'bookmarks', 'conditions', 'articles', 'buttons', 'formFields', 'crossReferenceSources'):
        try:
            count.append((len(getattr(d, what)), what))
        except Exception:
            pass
    for what in ('tables', 'footnotes', 'endnotes', 'notes', 'changes'):
        try:
            count.append((sum(len(getattr(one, what)) for one in d.stories) if few else 0, {'changes': 'tracked changes'}.get(what, what)))
        except Exception:
            pass
    try:
        count.append((len(d.xmlElements[0].xmlElements), 'XML elements under the root'))
    except Exception:
        pass
    there = ['%d %s' % (n, what[:-1] if n == 1 and what.endswith('s') else what) for n, what in count if n]
    return ['it has too: ' + ', '.join(there)] if there else []


LOOK = ('name', 'appliedFont', 'fontStyle', 'pointSize', 'leading', 'justification', 'fillColor', 'spaceBefore', 'spaceAfter', 'firstLineIndent', 'leftIndent', 'basedOn', 'kesUseCount')


def style_list(seen, d):
    said = []
    styles = d.allParagraphStyles
    groups = [seen.grouped(group) for group, in read(seen, styles, 'parent')]
    rows = [(group + row[0],) + row[1:] for row, group in zip(read(seen, styles, *LOOK), groups) if row[0][:1] != '[']
    used = [row for row in rows if row[12] != 0]
    if used:
        said.append('paragraph styles in use (size/leading, paragraphs%s):' % ('; Group:Style stands in a style group' if any(groups) else ''))
        said.extend('  ' + style_words(seen, row) for row in used[:STYLES])
        if len(used) > STYLES:
            said.append('  and %d more in use - end on doc.allParagraphStyles for all' % (len(used) - STYLES))
    idle = [row[0] for row in rows if row[12] == 0]
    if idle:
        said.append('paragraph styles not in use: ' + listed(idle, 20))
    for words, held in (('character styles', d.allCharacterStyles), ('object styles', d.allObjectStyles), ('table styles', d.allTableStyles), ('cell styles', d.allCellStyles)):
        names = [seen.grouped(group) + name for name, group in read(seen, held, 'name', 'parent') if name[:1] != '[']
        if names:
            said.append('%s: %s' % (words, listed(names, STYLES)))
    return said


def listed(names, most):
    return ', '.join(names[:most]) + (', and %d more' % (len(names) - most) if len(names) > most else '')


def style_words(seen, row):
    name, font, face, size, leading, align, fill, before, after, first, left, base, used = row
    font = seen.name(font)
    said = '%s: %s%s %s/%s' % (name, font, '' if not face or font.endswith(str(face)) else ' ' + str(face), num(size) if size is not None else '?', num(leading) if isinstance(leading, (int, float)) else 'auto')
    if fill is not None and seen.name(fill) != 'Black':
        said += ' ' + seen.name(fill)
    if align is not None and word(align) != 'LEFT_ALIGN':
        said += ', ' + word(align)
    for what, value in (('space before', before), ('after', after), ('first line', first), ('left', left)):
        if value:
            said += ', %s %s' % (what, num(value))
    base = seen.name(base)
    if base and base[:1] != '[':
        said += ', based on ' + base
    return said + (' (%d)' % used if used else '')


def swatch_list(seen, d):
    said = []
    for one in d.swatches:
        name = one.name
        if name not in ('None', 'Registration', 'Paper', 'Black') and not name.startswith('C='):
            said.append(swatch_words(seen, one))
    return ['swatches made: ' + '; '.join(said[:STYLES]) + ('; and %d more' % (len(said) - STYLES) if len(said) > STYLES else '')] if said else []


def swatch_words(seen, one):
    try:
        color = one.getElements()[0]
    except Exception:
        color = one
    sort = kind(color)
    if sort == 'Color':
        model, space, value = read(seen, [color], 'model', 'space', 'colorValue')[0]
        return '%s%s %s %s' % (one.name, ' SPOT' if word(model) == 'SPOT' else '', word(space), box(value))
    if sort == 'Gradient':
        return '%s, a %s gradient: %s' % (one.name, word(color.type).lower(), ' > '.join('%s at %s' % (seen.name(c), num(x)) for c, x in read(seen, color.gradientStops, 'stopColor', 'location')))
    if sort == 'Tint':
        return '%s, %s%% of %s' % (one.name, num(color.tintValue), seen.name(color.baseColor))
    return '%s (%s)' % (one.name, sort)


# ---- words ------------------------------------------------------------------------------------------------------------

def column_starts(seen, paragraphs):
    """Where a story that runs through several columns or frames stands: [(the character one begins with, 'p.3, column 2')]. [] for the text of
    a cell or a note, and for a story of one column."""
    try:
        story = paragraphs[0].parent
        if kind(story) != 'Story' or len(story.textColumns) < 2:
            return []
        rows = [(at, frames[0]) for at, frames in read(seen, story.textColumns, 'index', 'parentTextFrames') if frames]
        frames = {frame.id: frame for _at, frame in rows}
        pages = {number: 'p.' + page.name if page is not None else 'pasteboard' for number, page in rows_of(seen, list(frames.values()), 'id', 'parentPage')}
        across = {number: count for number, count in zip(frames, (frame.textFramePreferences.textColumnCount for frame in frames.values()))}
        said, before, n = [], None, 0
        for at, frame in rows:
            n, before = n + 1 if frame.id == before else 1, frame.id
            said.append((at, pages[frame.id] + (', frame %d' % frame.id if list(pages.values()).count(pages[frame.id]) > 1 else '') + (', column %d' % n if across[frame.id] > 1 else '')))
        if story.overflows:
            said.append((story.textColumns[-1].insertionPoints[-1].index, 'OVERSET, in no frame'))
        return said
    except Exception:
        return []


def paragraph_lines(seen, paragraphs, whole=WHOLE):
    """n [Style + what is set by hand over it] words - and, under it, the runs whose formatting is their own."""
    rows = read(seen, paragraphs, 'contents', 'appliedParagraphStyle', 'kesOverrides')
    starts = column_starts(seen, paragraphs) if rows else []
    begins = [row[0] for row in read(seen, paragraphs, 'index')] if starts else []
    stands = None
    total = sum(len(str(row[0])) for row in rows)
    most = cut_evenly([str(row[0]) for row in rows], whole)[1]
    said = []
    marks = sum(str(row[0]).count(chr(0xfeff)) for row in rows)
    for n, (words, style, own) in enumerate(rows):
        here = [where for at, where in starts if at <= begins[n]][-1:] if starts else []
        if here and here[0] != stands:
            stands = here[0]
            said.append(stands + ':')
        words = str(words).replace(chr(0xfeff), '')
        line, below, length = '%d [%s' % (n, seen.name(style).strip('[]')), [], len(words.rstrip('\r'))
        for piece in own or []:
            run, values = piece[0], piece[1]
            shown = ', '.join('%s %s' % (name, value_words(seen, value)) for name, value in values.items())
            part = str(run.contents).rstrip('\r').replace(chr(0xfeff), '')
            if len(part) >= length:
                line += ' + ' + shown
            else:
                below.append('    "%s": %s' % (text(part, 60), shown))
        said.append(line + '] ' + text(words, most) + (' (%d characters)' % len(words) if most is not None and len(text(words)) > most else ''))
        said.extend(below)
    if marks:
        said.append('(XML tags: their %d marks in the words are not shown - setting contents takes them, and the tags, away; indesign.change_text keeps them)' % marks)
    if most is not None:
        said.append('(%d characters in all: what is longer than %d is cut. End on fewer paragraphs - story.paragraphs.itemByRange(3, 9) - for all their words.)' % (total, most))
    return said


def value_words(seen, value):
    if word(value) == 'NOTHING' and not isinstance(value, (str, int, float, list, tuple, dict)):
        return 'not set'
    if value is None or isinstance(value, (bool, int, float)):
        return num(value)
    if isinstance(value, str):
        return '"%s"' % text(value, 40)
    if isinstance(value, (list, tuple)):
        return '(%s)' % ' '.join(value_words(seen, one) for one in value)
    if isinstance(value, dict):
        return '{%s}' % ', '.join('%s %s' % (k, value_words(seen, v)) for k, v in value.items())
    if hasattr(value, '_spec'):
        try:
            if kind(value) in TEXTS:
                return '"%s"' % text(value.contents, 30)
            name = seen.name(value)
            return name if name != '?' else kind(value) + (' %s' % value.id if hasattr(value, 'id') else ' {%s}' % ', '.join(
                '%s %s' % (k, value_words(seen, v)) for k, v in value.properties.items() if k != 'parent'))
        except Exception:
            return kind(value)
    return word(value)


def story_whole(seen, story):
    line, over, frames = story_lines(seen, [story])[story.id]
    head = 'story %d%s, %d characters, %d paragraphs' % (story.id, ', VERTICAL' if story.kesVertical else '', story.length, len(story.paragraphs))
    if frames:
        at = [(row[0], 'p.' + row[1].name if row[1] is not None else 'pasteboard') for row in rows_of(seen, frames, 'id', 'parentPage')]
        head += ', in ' + ' > '.join('%d (%s)' % one for one in at[:12]) + (' ... %d frames' % len(at) if len(at) > 12 else '')
    said = [head + (', OVERSET' if over else '') + '. In [ ]: the paragraph style + what is set by hand over it.']
    said += paragraph_lines(seen, story.paragraphs)
    for table in story.tables:
        said += table_lines(seen, table)
    for n, words in enumerate(story.footnotes.everyItem().contents if len(story.footnotes) else []):
        said.append('footnote %d: %s' % (n + 1, text(words, 200)))
    return said


def table_lines(seen, table):
    number, head, foot, across, look = read(seen, [table], 'id', 'headerRowCount', 'footerRowCount', 'columnCount', 'appliedTableStyle')[0]
    wide, high = [num(x) for x in table.columns.everyItem().width], [num(x) for x in table.rows.everyItem().height]
    same = lambda values: '%s each' % values[0] if len(set(values)) == 1 else ' '.join(values)
    said = ['table %d, %d rows x %d columns%s%s; columns wide %s; rows high %s%s' % (number, len(high), across, ', %d header' % head if head else '', ', %d footer' % foot if foot else '', same(wide), same(high[:40]),
                                                                                   ', style ' + seen.name(look) if seen.name(look)[:1] != '[' else '')]
    lines, alike = {}, {}
    for name, words, fill, tint, down, over, full, style in read(seen, table.cells, 'name', 'contents', 'fillColor', 'fillTint', 'rowSpan', 'columnSpan', 'overflows', 'appliedCellStyle'):
        lines.setdefault(int(name.partition(':')[2]), []).append(text(words, 60))
        own = [what for what, so in (('spans %d rows x %d columns' % (down, over), down * over > 1), ('OVERSET', full), ('fill ' + seen.name(fill) + tinted(tint), seen.name(fill) not in ('None', '')),
                                     ('cell style ' + seen.name(style), seen.name(style)[:1] not in ('[', ''))) if so]
        if own:
            alike.setdefault(', '.join(own), []).append(name)
    for n in sorted(lines)[:60]:
        said.append('  row %d | %s' % (n, ' | '.join(lines[n])))
    if len(lines) > 60:
        said.append('  ... %d rows more' % (len(lines) - 60))
    for what, names in alike.items():
        said.append('  %s: cells %s' % (what, listed(names, 20)))
    return said + ['  (a cell by column:row - table.cells.itemByName("0:1"))']


# ---- a style, a setting, anything else ------------------------------------------------------------------------------

LEFT_OUT = {'id', 'index', 'parent', 'isValid', 'properties', 'label', 'kesLabels', 'styleUniqueId', 'kesUseCount', 'name', 'basedOn', 'previewColor'}


def style_whole(seen, style):
    own = style.properties
    base = own.get('basedOn')
    first = False
    if not hasattr(base, '_spec'):
        try:
            base = getattr(up_to_document(style), LISTS[kind(style)])[0]       # (what a style based on none begins with)
            first = base.id == style.id
        except Exception:
            base = None
    under = base.properties if hasattr(base, '_spec') else {}
    head = '%s %s "%s"' % (own.get('id', ''), kind(style), own.get('name', ''))
    if kind(style) == 'ParagraphStyle':
        head += '\n  ' + style_words(seen, read(seen, [style], *LOOK)[0])
    if first:
        return [head, '  what the others begin with: .properties has its %d values' % len(own)]
    other = ['%s %s' % (name, value_words(seen, value)) for name, value in own.items() if name not in LEFT_OUT and (name not in under or not same(under[name], value)) and value_words(seen, value) != 'not set']
    return [head, '  %s: %s' % ('otherwise than in %s' % bracketed(under['name']) if under else 'every value', ', '.join(other) or 'nothing')]


LISTS = {'ParagraphStyle': 'paragraphStyles', 'CharacterStyle': 'characterStyles', 'ObjectStyle': 'objectStyles', 'TableStyle': 'tableStyles', 'CellStyle': 'cellStyles'}


def up_to_document(one):
    for _ in range(12):
        if kind(one) in ('Document', 'Application'):
            break
        one = one.parent
    return one


def same(a, b):
    if isinstance(a, float) and isinstance(b, float):
        return abs(a - b) < 0.0005
    if isinstance(a, (list, tuple)) and isinstance(b, (list, tuple)):
        return len(a) == len(b) and all(same(x, y) for x, y in zip(a, b))
    if hasattr(a, '_spec') and hasattr(b, '_spec'):
        if a._spec == b._spec:
            return True
        if kind(a) != kind(b) or hasattr(a, 'id') or hasattr(b, 'id'):
            return False
        one, other = a.properties, b.properties     # (a bundle of settings, which each thing has of its own)
        return all(same(value, other.get(name)) for name, value in one.items() if name != 'parent')
    return a == b


def values_of(one):
    try:
        return {name: value for name, value in one.properties.items() if name not in ('properties', 'isValid', 'kesLabels', 'parent', 'index', 'allPageItems', 'allGraphics')}
    except Exception:
        return {}


def headed(one, values):
    return '%s%s%s' % (kind(one), ' %s' % values['id'] if 'id' in values else '', ' "%s"' % text(values['name'], 60) if values.get('name') else '')


def valued(seen, values, most=VALUES):
    said = ['%s %s' % (name, value_words(seen, value)) for name, value in values.items() if name not in ('id', 'name') and not (name == 'label' and not value)]
    return ', '.join(said[:most]) + (' ... and %d values more (.properties has them all)' % (len(said) - most) if len(said) > most else '')


def anything(seen, one):
    values = values_of(one)
    return ['%s: %s' % (headed(one, values), valued(seen, values))]


def alike_lines(seen, things):
    # Things of one kind: for each what it has otherwise than the others, and once what they all have.
    rows = [values_of(one) for one in things[:LINES]]
    alike = {name for name in rows[0] if all(name in row and same(row[name], rows[0][name]) for row in rows[1:])}
    said = ['%s%s' % (headed(one, row), ': ' + valued(seen, other) if other else '') for one, row in zip(things, rows) for other in [{k: v for k, v in row.items() if k not in alike and k not in ('id', 'name')}]]
    if len(things) > LINES:
        said.append('... and %d more' % (len(things) - LINES))
    both = {name: rows[0][name] for name in rows[0] if name in alike and name not in ('id', 'name')}
    if both:
        said.append('alike in all: ' + valued(seen, both, 40))
    return said


def application_lines(seen, app):
    said = ['InDesign %s; documents open: %s' % (app.version, len(app.documents) or 'none')]
    for one in app.documents:
        said += ['  ' + document_lines(seen, one, True)[0] + ('' if one.visible else ', NO WINDOW')]
    for one in app.books:
        said += ['  ' + line for line in book_lines(seen, one)]
    held = app.selection if len(app.documents) else []
    return said + (['selected:'] + ['  ' + one for one in list_lines(seen, list(held))] if held else [])


def book_lines(seen, book):
    rows = read(seen, book.bookContents, 'name', 'documentPageRange', 'status')
    source, auto, folder = book.styleSourceDocument, book.automaticPagination, book.filePath if book.saved else None
    open_now = {one.name for one in seen.i.app.documents}
    said = ['book "%s", %d chapters%s%s; style source %s%s' % (book.name, len(rows), ' in %s' % folder if folder else ', never saved', ', changed since it was saved' if book.modified else '', seen.name(source) or 'none',
                                                            '' if auto else '; page numbers are NOT brought up to date by themselves')]
    for name, pages, status in rows:
        said.append('  %s: p.%s%s%s' % (name, pages, '' if word(status) == 'NORMAL' else ' ' + word(status), ', open' if name in open_now else ''))
    return said


def text_lines(seen, things):
    # Whole paragraphs as a story's are; a part of one by what it looks like.
    said, whole = [], []
    for one in things:
        held = list(one.paragraphs)
        if sum(len(str(x)) for x in (p.contents for p in held)) <= len(str(one.contents)) + 1 and held:
            whole += held
            continue
        font, size, leading, style, letters, fill = (read(seen, [one], name)[0][0] for name in ('appliedFont', 'pointSize', 'leading', 'appliedParagraphStyle', 'appliedCharacterStyle', 'fillColor'))
        said.append('%s at %s "%s" in %s: %s %s/%s %s%s' % (kind(one), one.index, text(one.contents, 200), bracketed(seen.name(style)), seen.name(font), num(size), num(leading) if isinstance(leading, (int, float)) else 'auto',
                                                          seen.name(fill), '' if seen.name(letters)[:1] in ('[', '') else ', character style ' + seen.name(letters)))
    return (paragraph_lines(seen, whole) if whole else []) + said


def cell_lines(seen, things):
    said = []
    for one in things:
        if kind(one) != 'Cell':
            said.append('%s %d, %s: %s' % (kind(one), one.index, num(one.height if kind(one) == 'Row' else one.width), ' | '.join(text(x, 60) for x in one.cells.everyItem().contents)))
            continue
        name, words, wide, high, fill, style, a, b, c, e, over = read(seen, [one], 'name', 'contents', 'width', 'height', 'fillColor', 'appliedCellStyle', 'topInset', 'leftInset', 'bottomInset', 'rightInset', 'overflows')[0]
        said.append('cell %s "%s" %s wide %s high, insets %s%s%s%s' % (name, text(words, 200), num(wide), num(high), num(a) if a == b == c == e else box((a, b, c, e)), '' if seen.name(fill) in ('None', '') else ', fill ' + seen.name(fill),
                                                                      '' if seen.name(style)[:1] in ('[', '') else ', cell style ' + seen.name(style), ', OVERSET' if over else ''))
        if words:
            said += ['  ' + line for line in paragraph_lines(seen, one.paragraphs)]
    return said


TEXTS = ('Text', 'Paragraph', 'Line', 'Word', 'Character', 'TextColumn', 'TextStyleRange', 'InsertionPoint')


def lines_of(seen, one):
    sort = kind(one)
    if sort == 'Document':
        return document_lines(seen, one)
    if sort in ('Page', 'Spread', 'MasterSpread'):
        held = list(one.pageItems)
        parent = one.appliedMaster if sort != 'Spread' else None
        return ['%s %s%s, %d item(s)%s' % (sort, one.name or one.id, ' [%s]' % seen.name(parent) if parent is not None else '', len(held), ':' if held else '')] + item_lines(seen, held, place='  ')
    if sort == 'Story':
        return story_whole(seen, one)
    if sort == 'Application':
        return application_lines(seen, one)
    if sort == 'Book':
        return book_lines(seen, one)
    if sort in TEXTS:
        return text_lines(seen, [one])
    if sort in ('Cell', 'Row', 'Column'):
        return cell_lines(seen, [one])
    if sort == 'Table':
        return table_lines(seen, one)
    if sort in ('ParagraphStyle', 'CharacterStyle', 'ObjectStyle', 'TableStyle', 'CellStyle'):
        return style_whole(seen, one)
    if sort in ('Swatch', 'Color', 'Gradient', 'Tint'):
        return [swatch_words(seen, one)]
    if is_item(one):
        return item_lines(seen, [one])
    return anything(seen, one)


def is_item(one):
    try:
        return one.geometricBounds is not None and one.itemLayer is not None
    except Exception:
        return False


def list_lines(seen, things):
    kinds = {kind(one) for one in things}
    if kinds == {'Document'}:
        return [document_lines(seen, one, True)[0] for one in things]
    if kinds <= {'Cell', 'Row', 'Column'}:
        return cell_lines(seen, things[:LINES]) + (['... and %d more' % (len(things) - LINES)] if len(things) > LINES else [])
    if kinds <= {'ParagraphStyle'}:
        return [style_words(seen, row) for row in read(seen, things, *LOOK)]
    if kinds <= set(TEXTS):
        return paragraph_lines(seen, things) if kinds == {'Paragraph'} else text_lines(seen, things)
    if kinds <= {'Link'}:
        return ['%s %s, in %s %s, %s' % (name, word(status), kind(parent), parent.id if parent is not None else '', path) for name, status, path, parent in read(seen, things, 'name', 'status', 'filePath', 'parent')]
    if kinds <= {'Story'}:
        return [line + (', OVERSET' if over else '') + (', in ' + ' > '.join(str(x.id) for x in frames) if frames else ', in no frame') for line, over, frames in story_lines(seen, things).values()]
    if kinds <= {'Swatch', 'Color', 'Gradient', 'Tint'}:
        return [swatch_words(seen, one) for one in things]
    if is_item(things[0]):
        return item_lines(seen, things[:ITEMS]) + (['... and %d more' % (len(things) - ITEMS)] if len(things) > ITEMS else [])
    if len(kinds) == 1 and len(things) > 1 and not kinds & {'Page', 'Spread', 'MasterSpread', 'Table', 'CharacterStyle', 'ObjectStyle', 'TableStyle', 'CellStyle'}:
        return alike_lines(seen, things)
    said = []
    for one in things:
        said += [headed(one, values_of(one)) + ', what the others begin with'] if kind(one).endswith('Style') and len(things) > 1 and seen.name(one) in ('[None]', '[No Paragraph Style]') else lines_of(seen, one)
    return said


# ---- a file -------------------------------------------------------------------------------------------------------------

def cut_evenly(texts, whole=WHOLE):
    # The texts, the long ones cut alike so that all are at most whole together; and the length they were cut to (None: none was).
    if sum(len(one) for one in texts) <= whole:
        return texts, None
    left, most = whole, 40
    for n, length in enumerate(sorted(len(one) for one in texts)):
        most = max(40, left // (len(texts) - n))
        if length > most:
            break
        left -= length
    return [one if len(one) <= most else one[:most].rstrip() + '... (%d characters)' % len(one) for one in texts], most


def run_together(lines):
    """Lines as they are to be read: letters set one by one (text on a curve) as the word they make, and what stands again and again -
    a sheet of nine labels - once, with how often."""
    from math import gcd
    out, n = [], 0
    while n < len(lines):
        end = n
        while end < len(lines) and len(lines[end].strip()) == 1 and not lines[end].strip().isdigit():
            end += 1
        if end - n >= 4:
            letters, times = [], 0
            for one in lines[n:end]:
                if letters and letters[-1][0] == one.strip():
                    letters[-1][1] += 1
                else:
                    letters.append([one.strip(), 1])
            for _, count in letters:
                times = gcd(times, count)
            out.append(''.join(one * (count // times) for one, count in letters) + (' (x%d)' % times if times > 1 else ''))
            n = end
        else:
            out.append(lines[n])
            n += 1
    lines, out, n = out, [], 0
    while n < len(lines):
        for period in range(1, min(40, (len(lines) - n) // 2) + 1):
            block, times = lines[n:n + period], 1
            while lines[n + times * period:n + (times + 1) * period] == block:
                times += 1
            if times >= 3 or times == 2 and period >= 3:
                out.append(('(%s) x%d' if period > 1 else '%s (x%d)') % (' / '.join(block), times))
                n += times * period
                break
        else:
            out.append(lines[n])
            n += 1
    return out


def laid_words(laid):
    # Whether all that is drawn in a spot ink lies over what is under it.
    over, out_of_it = (laid.get('overprint', 0), laid.get('knock_out', 0)) if laid else (0, 0)
    return ' (%s)' % ', '.join(words % n for words, n in (('%d overprint', over), ('%d knock out what is under', out_of_it)) if n) if over or out_of_it else ''


# What stands in a line of its element: its words are that element's.
IN_LINE = ('Span', 'Link', 'Reference', 'Em', 'Strong', 'Quote', 'Code', 'Sub', 'Ruby', 'RB', 'RT', 'RP', 'Warichu', 'WT', 'WP', 'Annot', 'Lbl', 'LBody', 'Form', 'NonStruct')


def read_aloud(app, path, told):
    """What a reader for the blind says of a tagged PDF, in its order: [(page, what it is and its words)], the pages with characters that no tag has, the pictures
    without a description."""
    import json
    tags = json.loads(app.kesReadPDF(path, '{"ask":"tags","kinds":"tag"}'))
    held = {one['id']: one for one in tags['tags'] or ()}

    def words(one):
        said = ''
        for part in one.get('content') or ():
            if isinstance(part, str):
                said += part
            elif 'tag' in part and part['tag'] in held:
                inner = held[part['tag']]
                if inner['type'] in IN_LINE or inner['type'] in ('P', 'L', 'LI') and one['type'] in ('TH', 'TD', 'LI', 'LBody'):
                    said += (' ' if said and inner['type'] not in IN_LINE else '') + (inner.get('alt') or words(inner))
        return one.get('actual') or said
    rows, untold, inside, cells = [], [], set(), {}
    for one in tags['tags'] or ():
        sort, here = one['type'] or one['name'], words(one)
        for part in one.get('content') or ():
            if isinstance(part, dict) and part.get('tag') in held and (held[part['tag']]['type'] in IN_LINE and sort not in ('Document', 'Part', 'Art', 'Sect', 'Div', 'Figure') or sort in ('TH', 'TD', 'LI', 'LBody') and held[part['tag']]['type'] in ('P', 'L', 'LI') or one['id'] in inside):
                inside.add(part['tag'])
        if one['id'] in inside:
            continue
        if sort in ('TH', 'TD'):
            if cells.get('row') is None:
                cells['row'] = len(rows)
                rows.append((one.get('page'), sort + ' ' + text(here)))
            else:
                rows[cells['row']] = (rows[cells['row']][0], rows[cells['row']][1] + ' | ' + text(here))
            continue
        if sort == 'TR':
            cells['row'] = None
            continue
        if sort in ('Figure', 'Formula'):
            rows.append((one.get('page'), '%s, described "%s"' % (sort, text(one['alt'])) if one.get('alt') else '%s, NO DESCRIPTION' % sort))
            if not one.get('alt'):
                untold.append('p.%s' % one.get('page'))
        elif here.strip():
            rows.append((one.get('page'), '%s %s' % (sort, text(here))))
    return rows, ['p.%d (%d characters)' % (one['page'], one['untagged']) for one in tags['pages'] if one.get('untagged')], untold


def unmarked(app, path):
    """What a tagged PDF draws besides its words and marks neither as read (a tag) nor as decoration: a checker of its tags names each. Alike ones together."""
    import json
    drawn, mm = {}, lambda points: num(round(points * 25.4 / 72, 1))
    for page in json.loads(app.kesReadPDF(path, '{"ask":"objects","kinds":"rule,rectangle,shape,image"}'))['pages']:
        for one in page['objects']:
            if one.get('tag') is not None or one.get('artifact') or one.get('invisible'):
                continue
            if one['kind'] == 'rule':
                (left, top), (right, foot) = one['from'], one['to']
                what = 'rule %s mm long at %s, %s' % (mm(((right - left) ** 2 + (foot - top) ** 2) ** 0.5), mm(min(left, right)), mm(min(top, foot)))
            else:
                left, top, wide, high = one.get('seen') or one['box']
                what = '%s %s x %s mm at %s, %s' % ({'image': 'picture'}.get(one['kind'], one['kind']), mm(wide), mm(high), mm(left), mm(top))
            drawn.setdefault(what, []).append(str(page['page']))
    return ['%s (p.%s)' % (what, listed(list(dict.fromkeys(on)), 12).replace(', ', ',')) for what, on in drawn.items()]


def plain_pages(app, path):
    return [run_together([line for line in page.split('\n') if line.strip()]) for page in str(app.kesReadPDF(path, 'plain')).split('\f')]


def tagged_lines(app, path, info):
    """The words of a tagged PDF as they are read aloud, page by page; and what is on the pages and is not read."""
    rows, untagged, untold = read_aloud(app, path, info)
    pages = {}
    for page, what in rows:
        pages.setdefault(page, []).append(what)
    said = ['TAGGED, language %s, title %s. Below: what is read aloud, in that order, each with its tag.' % (info.get('language') or 'NOT SAID', '"%s"' % info['title'] if info.get('title') else 'NOT SAID')]
    if untold:
        said.append('[!] PICTURES WITHOUT A DESCRIPTION: %s' % listed(untold, 20))
    if untagged:
        said.append('[!] WORDS THAT NO TAG HAS, NOR MARKED AS DECORATION: %s' % listed(untagged, 20))
    try:
        loose = unmarked(app, path)
    except Exception:
        loose = []
    if loose:
        said.append('[!] DRAWN, AND MARKED NEITHER AS READ NOR AS DECORATION (size at x, y from the corner): %s. InDesign leaves an item of a parent page so, whatever its applyTagType; item.override(page) gets it marked as decoration' % listed(loose, 12))
    silent = {}
    squeezed = lambda words: ''.join(words.split())
    try:
        for n, lines in enumerate(plain_pages(app, path)):
            aloud = squeezed(' '.join(pages.get(n + 1, ())))
            for line in lines:
                if squeezed(line) not in aloud:
                    silent.setdefault(squeezed(line).rstrip('0123456789'), []).append((n + 1, line))
    except Exception:
        pass
    if silent:
        # (a foot with its number is one line for all its pages)
        said.append('on the page and not read aloud: ' + listed(['p.%s "%s"' % (listed([str(page) for page, _line in on], 6).replace(', ', ','), text(on[0][1], 60)) for on in silent.values()], 12))
    words, most = cut_evenly([' / '.join(pages[page]) for page in sorted(pages, key=lambda page: page or 0)])
    return said + ['p.%s: %s' % (page, line) for page, line in zip(sorted(pages, key=lambda page: page or 0), words)]


def epub_lines(path):
    """An e-book: what it says of itself, its contents, and the words of each of its files with what each is."""
    import html.parser
    import posixpath
    import urllib.parse
    import zipfile
    blocks = ('h1', 'h2', 'h3', 'h4', 'h5', 'h6', 'p', 'li', 'td', 'th', 'figcaption', 'div', 'aside')

    class Words(html.parser.HTMLParser):
        def __init__(self):
            super().__init__()
            self.out, self.what, self.words, self.off = [], '', '', 0

        def end(self):
            if self.words.strip():
                self.out.append((self.what or 'text', text(' '.join(self.words.split()))))
            self.words = ''

        def handle_starttag(self, tag, found):
            found = dict(found)
            if tag in ('head', 'script', 'style'):
                self.off += 1
            elif tag in blocks:
                self.end()
                self.what = tag
            elif tag in ('img', 'image', 'svg') and 'alt' in found or tag == 'img':
                self.end()
                self.out.append(('picture', 'described "%s"' % found['alt'] if found.get('alt') else 'NO DESCRIPTION (%s)' % posixpath.basename(found.get('src') or '?')))
            elif tag == 'br':
                self.words += ' '

        def handle_endtag(self, tag):
            if tag in ('head', 'script', 'style'):
                self.off -= 1
            elif tag in blocks:
                self.end()

        def handle_data(self, data):
            self.words += '' if self.off else data

    def read_words(source):
        one = Words()
        one.feed(source)
        one.end()
        return one.out
    first = lambda pattern, source: (re.findall(pattern, source, re.S) or [''])[0]
    with zipfile.ZipFile(path) as book:
        names = book.namelist()
        opf = first(r'full-path="([^"]+)"', book.read('META-INF/container.xml').decode('utf-8', 'replace'))
        pack, root = book.read(opf).decode('utf-8', 'replace'), posixpath.dirname(opf)
        items = {}
        for tag in re.findall(r'<item\s[^>]*>', pack):
            held = dict(re.findall(r'([\w:-]+)="([^"]*)"', tag))
            held['at'] = posixpath.normpath(posixpath.join(root, urllib.parse.unquote(held.get('href', ''))))
            items[held.get('id')] = held
        say = lambda name: html_words(first(r'<dc:%s[^>]*>(.*?)</dc:%s>' % (name, name), pack))
        said = ['%s: EPUB %s, %s; title %s, language %s%s' % (path.replace('\\', '/').rpartition('/')[2], first(r'<package[^>]*\sversion="([^"]+)"', pack) or '?', 'FIXED LAYOUT' if 'pre-paginated' in pack else 'reflowable (its letters can be made bigger)',
                                                         '"%s"' % say('title') if say('title') else 'NOT SAID', say('language') or 'NOT SAID', ', by ' + say('creator') if say('creator') else '')]
        nav = [held for held in items.values() if 'nav' in held.get('properties', '').split()]
        if nav:
            inside = first(r'<nav[^>]*epub:type="toc".*?</nav>', book.read(nav[0]['at']).decode('utf-8', 'replace')) or ''
            said.append('contents: ' + (listed(['"%s"' % html_words(one) for one in re.findall(r'<a\s[^>]*>(.*?)</a>', inside, re.S)], 60) or 'NONE'))
        else:
            said.append('contents: ' + ('toc.ncx' if any(name.endswith('.ncx') for name in names) else 'NONE'))
        pages = []
        for number in re.findall(r'<itemref\s[^>]*idref="([^"]+)"', pack):
            held = items.get(number)
            if held and held['at'] in names:
                pages.append((posixpath.basename(held['at']), ' / '.join('%s %s' % one for one in read_words(book.read(held['at']).decode('utf-8', 'replace')))))
        words, most = cut_evenly([line for _name, line in pages])
        said += ['%s: %s' % (name, line or 'no words') for (name, _line), line in zip(pages, words)]
        pictures = [(posixpath.basename(name), (book.getinfo(name).file_size + 1023) // 1024) for name in names if name.lower().endswith(('.jpg', '.jpeg', '.png', '.gif', '.svg', '.webp'))]
        if pictures:
            said.append('picture files: ' + listed(['%s %d KB' % one for one in pictures], 20))
        fonts = [posixpath.basename(name) for name in names if name.lower().endswith(('.ttf', '.otf', '.woff', '.woff2'))]
        said.append('fonts in it: ' + (listed(fonts, 12) if fonts else 'none'))
    return said


def html_words(source):
    import html
    return ' '.join(html.unescape(re.sub(r'<[^>]*>', '', source)).split())


def pdf_lines(seen, path):
    import json
    app = seen.i.app
    told = json.loads(app.kesReadPDF(path, 'print'))
    said = ['%s: %d page(s), %s' % (path.replace('\\', '/').rpartition('/')[2], told['pages'], '; '.join('p.%s %s x %s mm%s' % (
        one['pages'], num(one['trim_width_height'][0]), num(one['trim_width_height'][1]), ', bleed ' + (num(one['bleed_left_top_right_bottom'][0]) if len(set(one['bleed_left_top_right_bottom'])) == 1 else box(one['bleed_left_top_right_bottom']))
        if any(one['bleed_left_top_right_bottom']) else ', no bleed') for one in told['sizes_mm']))]
    where = lambda some: ', '.join('%s p.%s' % pair for pair in some.items())
    facts = ['says it is ' + ', '.join(told['claims']) if told['claims'] else 'claims no standard', 'output intent ' + ', '.join(str(one) for one in told['output_intents']) if told['output_intents'] else '',
             'spot inks: ' + ', '.join('%s p.%s%s' % (ink, pages, laid_words(told.get('spot_inks_laid', {}).get(ink))) for ink, pages in told['spot_inks'].items()) if told['spot_inks'] else 'no spot ink', 'RGB or Lab: ' + where(told['rgb_or_lab']) if told['rgb_or_lab'] else 'nothing in RGB or Lab',
             'overprints besides black: ' + where(told['overprints_besides_black']) if told['overprints_besides_black'] else '',
             'WHITE THAT OVERPRINTS (gone on paper): %s' % told['white_that_overprints'] if told['white_that_overprints'] else '',
             'FONTS NOT EMBEDDED: %s' % ', '.join(str(one) for one in told['fonts_not_embedded']) if told['fonts_not_embedded'] else 'every font embedded']
    said.append('; '.join(one for one in facts if one))
    pictures = {}
    for one in told['pictures']:
        pictures.setdefault('%s ppi %s' % (one['ppi'], one['color']), []).append(str(one['page']))
    if pictures:
        said.append('pictures: ' + '; '.join('%d of %s (p.%s)' % (len(on), what, listed(list(dict.fromkeys(on)), 12)) for what, on in pictures.items()))
    try:
        links = str(seen.i.pdf_links(path)).split('\n')
        said += links[:40] + (['... %d lines more: print(indesign.pdf_links(path))' % (len(links) - 40)] if len(links) > 40 else []) if len(links) > 1 or 'no link' not in links[0] else ['no link, button or bookmark']
    except Exception:
        pass
    try:
        info = json.loads(app.kesReadPDF(path, 'info'))
        if info.get('tagged'):
            return said + tagged_lines(app, path, info)
        said.append('not tagged: nothing says in what order it is read aloud, nor what a picture shows')
    except Exception as error:
        said.append('its tags are not told: %s' % error)
    try:
        words, most = cut_evenly([' / '.join(lines) for lines in plain_pages(app, path)])
        said += ['p.%d: %s' % (n + 1, page or 'no words') for n, page in enumerate(words)]
    except Exception as error:
        said.append('its words are not told: %s' % error)
    return said


def word_lines(seen, path):
    import json
    told = json.loads(seen.i.app.kesReadOffice(path, '{"ask":"text","detail":"text"}'))
    cells, lines, tables = {}, [], {}
    for one in told['items']:
        if one['kind'] == 'table':
            tables[one['n']] = (len(lines), one)
            lines.append('')
        elif one['kind'] == 'cell':
            cells[one['n']] = (one, [])
        elif one.get('in') in cells:
            cells[one['in']][1].append(text(one.get('text', '')))
        elif 'text' in one:
            lines.append('%s [%s] %s' % (one['n'], one.get('style', ''), text(one['text'])))
    for number, (at, table) in tables.items():
        rows = {}
        for one, words in cells.values():
            if one['in'] == number:
                rows.setdefault(one['row'], []).append(' / '.join(words))
        lines[at] = '%s table, %s rows x %s columns%s' % (number, table['rows'], table['columns'], ''.join('\n  ' + ' | '.join(rows[n]) for n in sorted(rows)))
    lines, most = cut_evenly(lines)
    more = ['%s: %s' % (name, told[name]) for name in ('more', 'elsewhere', 'hidden', 'unusual', 'problems', 'stopped') if told.get(name) and told[name] not in ({}, []) and not (isinstance(told[name], dict) and not any(told[name].values()))]
    return ['%s, a Word file: n [style] words' % path.replace('\\', '/').rpartition('/')[2]] + lines + more


def sheet_lines(seen, path):
    import json
    app, said, many = seen.i.app, [], 0
    told = json.loads(app.kesReadOffice(path, 'info'))
    for sheet in told['sheets']:
        if sheet.get('kind') != 'cells':
            said.append('sheet %d "%s" (%s)' % (sheet['n'], sheet['name'], sheet.get('kind')))
            continue
        held = json.loads(app.kesReadOffice(path, json.dumps({'ask': 'cells', 'sheet': sheet['n']})))
        said.append('sheet %d "%s" %s%s' % (sheet['n'], sheet['name'], held.get('range') or 'empty', ', MORE THAN IS TOLD HERE' if held.get('more') else ''))
        rows = {}
        for cell in held['items']:
            letters = cell['at'].rstrip('0123456789')
            rows.setdefault(int(cell['at'][len(letters):]), []).append((letters, text(str(cell.get('shown', '')))))
        last = max((len(row) for row in rows.values()), default=0)
        for n in sorted(rows):
            # (a row with a gap in it says which column each value stands in)
            said.append('  %d | %s' % (n, ' | '.join(value if len(rows[n]) == last else '%s %s' % (at, value) for at, value in rows[n])))
    lines = [line for line in said]
    total, kept = 0, []
    for line in lines:
        total += len(line) + 1
        if total > WHOLE:
            kept.append('... %d lines more: app.kesReadOffice(path, \'{"ask":"cells","sheet":1,"range":"A1:D9"}\')' % (len(lines) - len(kept)))
            break
        kept.append(line)
    return ['%s, an Excel file: row | what each cell shows' % path.replace('\\', '/').rpartition('/')[2]] + kept


def plain_lines(path):
    with open(path, 'rb') as file:
        raw = file.read()
    for how in ('utf-8-sig', 'utf-16' if raw[:2] in (b'\xff\xfe', b'\xfe\xff') else 'utf-8', 'cp932', 'cp1252'):
        try:
            words = raw.decode(how)
            break
        except UnicodeDecodeError:
            continue
    else:
        words, how = raw.decode('latin-1'), 'unknown'
    return ['%s: %d bytes, read as %s%s' % (path.replace('\\', '/').rpartition('/')[2], len(raw), how, ', cut at %d characters' % WHOLE if len(words) > WHOLE else ''), words[:WHOLE]]


def file_lines(indesign, path):
    """A file as it is read here: a PDF, a Word, Excel or PowerPoint file, a text; None for another kind."""
    seen, end = _Seen(indesign), path.lower().rpartition('.')[2]
    if end == 'pdf' or end == 'ai':
        return pdf_lines(seen, path)
    if end == 'epub':
        return epub_lines(path)
    if end in ('docx', 'docm', 'dotx'):
        return word_lines(seen, path)
    if end in ('xlsx', 'xlsm', 'xltx'):
        return sheet_lines(seen, path)
    if end in ('pptx', 'pptm'):
        return [str(seen.i.app.kesReadOffice(path, '{"ask":"frames","detail":"text"}'))[:WHOLE]]
    if end in ('txt', 'csv', 'tsv', 'md', 'json', 'xml', 'xsl', 'xslt', 'html', 'htm', 'css', 'js', 'jsx', 'py', 'srt', 'rtf', 'svg', 'ini', 'log'):
        return plain_lines(path)
    return None


def shown(indesign, thing, called=''):
    """The lines of a thing of InDesign's, or of several; None for what is none. called: the method whose answer it is - a document that save() gave back is one line."""
    seen = _Seen(indesign)
    if isinstance(thing, (indesign._Collection, indesign._Collections, indesign._Many)):
        things = list(thing)
        return '\n'.join(list_lines(seen, things)) if things else 'none: ' + repr(thing)
    if isinstance(thing, indesign._Object):
        if called in ('save', 'saveACopy', 'revert') and kind(thing) == 'Document':
            return document_lines(seen, thing, True)[0]
        return '\n'.join(lines_of(seen, thing)) if thing.isValid else None
    if isinstance(thing, (list, tuple)) and thing and all(isinstance(one, indesign._Object) and one.isValid for one in thing):
        return '\n'.join(list_lines(seen, list(thing)))
    return None
