"""indesign.merge_fields() and merge_records(): InDesign's own data merge, its fields placed and its records merged in one call each, and what
was changed by hand carried from one merge to the next. Read when one of them is first called.

The reading of the list and the comparing are Python alone and can be run without InDesign.
"""

import contextlib
import csv
import difflib
import io
import json
import os
import pathlib
import re
import tempfile
import uuid
import warnings

MARK = 'kes.merge'          # the script label: on a document merge_records() made, what each card said and how it looked; on an item, whose it is
FIELD = re.compile(r'<<([^<>\r\n]+)>>')
GRAPHICS = ('Image', 'EPS', 'PDF', 'ImportedPage', 'WMF', 'PICT', 'Graphic', 'Movie', 'Sound')
FRAMES = ('Rectangle', 'Oval', 'Polygon')
STRAIGHT = {0x2018: "'", 0x2019: "'", 0x201c: '"', 0x201d: '"', 0xfeff: None}
HOLDS = re.compile('[\x03\x04\x05\x16%s]' % chr(0xfffc))        # a table, a note, an anchored item
MOST = 12                   # lines of one kind in an answer
PIECE = 60000               # the most of a label under one key: one of more than 65,535 characters is cut as its document is saved


# ---- the list ------------------------------------------------------------------------------------------------------------------------------

def read_list(source):
    """(the heads, the rows) of a list as InDesign takes it - commas, or tabs in a .txt; None when it cannot be read, or holds no record."""
    try:
        if os.path.getsize(source) > 4000000:
            return None
        with open(source, 'rb') as file:
            data = file.read()
        if data[:2] in (b'\xff\xfe', b'\xfe\xff'):
            text = data.decode('utf-16')
        else:
            try:
                text = data.decode('utf-8-sig')
            except UnicodeDecodeError:
                text = data.decode('mbcs' if os.name == 'nt' else 'latin-1', 'replace')
        rows = [row for row in csv.reader(io.StringIO(text, newline=''), delimiter='\t' if source.lower().endswith('.txt') else ',') if any(row)]
    except (OSError, UnicodeError, csv.Error):
        return None
    return (rows[0], rows[1:]) if len(rows) > 1 else None


def source_and_gone(host, merge):
    """(the file of the list, [the pictures InDesign does not find]) - by InDesign's own report, of the records and the fields the merge takes."""
    lines = []
    with tempfile.TemporaryDirectory() as folder:
        report = os.path.join(folder, 'missing.txt')
        merge.dataMergePreferences.alertMissingImages(host.File(report))        # (written too when nothing is missing: it names the list)
        if os.path.exists(report):
            with open(report, encoding='utf-16') as file:
                lines = file.read().splitlines()
    gone = list(dict.fromkeys(found.group(1).strip() for found in (re.match(r'\d+\) (.+)', line) for line in lines) if found))      # (each file once)
    return next((line.partition(': ')[2].strip() for line in lines if line.startswith('Data Source File: ')), ''), gone


def bare(head):
    """A column's name as a field: a picture's without its @, a QR code's without its #."""
    return head[1:] if head[:1] in ('@', '#') else head


def who(row):
    """A record in words: the first of what it says."""
    return ', '.join([cell for cell in row if cell][:3])


def chosen(selection, one, several, count):
    """The numbers of the records a merge takes, from 1."""
    if selection == 'ONE_RECORD':
        return [int(one)]
    if selection != 'RANGE':
        return list(range(1, count + 1))
    out = []
    for part in str(several).split(','):
        found = re.fullmatch(r'\s*(\d+)\s*(?:(-)\s*(\d*))?\s*', part)
        if found:
            first = int(found.group(1))
            last = first if not found.group(2) else int(found.group(3) or count)
            out += [n for n in range(first, last + 1) if n <= count]
    return out


def lines_of(text):
    """What a text says, line by line, without what a merge or a typographer does to it: empty lines, curled quotes, spaces."""
    said = (' '.join(line.translate(STRAIGHT).split()) for line in re.split('[\r\n]', text))
    return [line for line in said if line]


def expected(pattern, values):
    return FIELD.sub(lambda found: values.get(found.group(1), found.group(0)), pattern)


def telling(lists, asked):
    """The column that tells the records apart in each of the lists [(heads, rows)] - the one asked for, or the first filled and different in
    every record of each. None: there is none."""
    heads = [[bare(head) for head in some] for some, _ in lists]
    if asked is not None:
        if any(asked not in some for some in heads):
            raise ValueError('key=%r is no column of the list: it has %s' % (asked, ', '.join(heads[0])))
        for some, (_, rows) in zip(heads, lists):
            values = [row[some.index(asked)].strip() if len(row) > some.index(asked) else '' for row in rows]
            twice = next((value for value in values if values.count(value) > 1), None)
            if twice is not None:
                raise ValueError('key=%r does not tell the records apart: %d of them have "%s" there' % (asked, values.count(twice), twice))
        return asked
    for head in lists[0][0]:
        name = bare(head)
        if head[:1] in ('@', '#') or any(name not in some for some in heads):
            continue
        for some, (_, rows) in zip(heads, lists):
            values = [row[some.index(name)].strip() if len(row) > some.index(name) else '' for row in rows]
            if not all(values) or len(set(values)) != len(values):
                break
        else:
            return name
    return None


def keyed(heads, rows, key):
    """{what tells a record: its number, from 1} - the whole record, and which of those alike it is, when no column tells them."""
    out, seen = {}, {}
    at = [bare(head) for head in heads].index(key) if key is not None else None
    for n, row in enumerate(rows, 1):
        if at is not None:
            out.setdefault((row[at] if len(row) > at else '').strip(), n)
        else:
            seen[tuple(row)] = seen.get(tuple(row), 0) + 1
            out[tuple(row), seen[tuple(row)]] = n
    return out


# ---- merge_fields --------------------------------------------------------------------------------------------------------------------------

class Placed(list):
    """The places that take their words from the list now, (where, what) each. unused: the columns no field shows."""
    source, records, unused = '', 0, ()

    def __str__(self):
        said = ['%d PLACE(S) FILLED FROM "%s"%s' % (len(self), os.path.basename(self.source), ', %d record(s)' % self.records if self.records else '')]
        said += ['  %s: %s' % one for one in self]
        if self.unused:
            said.append('  no field shows: %s' % ', '.join(self.unused))
        return '\n'.join(said)

    __repr__ = __str__


@contextlib.contextmanager
def _asking_nothing(host):
    """No question of InDesign's stops what is done, and every length is in points."""
    preferences = host.app.scriptPreferences
    level, unit = preferences.userInteractionLevel, preferences.measurementUnit
    preferences.userInteractionLevel = host.UserInteractionLevels.NEVER_INTERACT
    preferences.measurementUnit = host.MeasurementUnits.POINTS
    try:
        yield
    finally:
        preferences.measurementUnit = unit
        preferences.userInteractionLevel = level


@contextlib.contextmanager
def _unseen(host):
    """What is opened, marked and closed here for the merge's own sake: no work of the script's, and nothing for File > Open Recent."""
    host._host._recent_kept(('s', '1'))
    host._host._own_documents(('s', '1'))
    try:
        yield
    finally:
        host._host._own_documents(('s', '0'))
        host._host._recent_kept(('s', '0'))


@contextlib.contextmanager
def _own_writes(host):
    """Writes to the copy a merge is made of: no task start is taken of it. The document that comes of them is the script's."""
    host._host._own_writes(('s', '1'))
    try:
        yield
    finally:
        host._host._own_writes(('s', '0'))


def _beside(document, name):
    """A file by its whole path, or by its name beside the document's own file."""
    path = pathlib.Path(str(name))
    if path.is_absolute():
        return path
    if not document.saved:
        raise ValueError('"%s" would be beside "%s", which has no file yet: give the whole path' % (name, document.name))
    return pathlib.Path(str(document.fullName)).parent / path


def _page_of(item):
    page = getattr(item, 'parentPage', None)
    if page is None:
        return 'the pasteboard'
    return 'the parent page ' + page.name if type(page.parent).__name__ == 'MasterSpread' else 'p.' + page.name


def _field(fields, name):
    if name in fields:
        return fields[name]
    if name[:1] in ('@', '#') and name[1:] in fields:
        return fields[name[1:]]
    near = [one for one in fields if one.lower() == name.lower()]
    raise ValueError('the list has no column "%s"%s' % (name, ': did you mean "%s"?' % near[0] if near else ' - it has ' + ', '.join(fields)))


def _the_one(host, document, place, words):
    """The one text that says these words, in the document or in a frame, a story, a cell of it."""
    book = host._carried('indesign_book')
    where = place if hasattr(place, 'findText') else place.parentStory
    with book._FindChange(host) as app:
        app.findTextPreferences.findWhat = words.translate(book.PLAIN)
        found = list(where.findText())
        if len(found) == 1:
            return found[0]
        said = ', '.join(page or kind for kind, page, _ in (book._stands(host, one) for one in found[:MOST]))
    if not found:
        raise ValueError('"%s" stands nowhere in %s' % (words, '"%s"' % document.name if place == document else 'that %s' % type(place).__name__))
    raise ValueError('"%s" stands in %d places (%s): name the one as (its frame, %r)' % (words, len(found), said, words))


def _spot(host, document, place, says, fields):
    """What a place is to become, all of it looked up before anything is changed: ('picture', item, field), or
    ('words', owner, [(from, to, [words or field, ...]), ...], page, says)."""
    if not isinstance(says, str) or not FIELD.search(says):
        raise ValueError('%r is no field: a place says its fields as <<%s>>' % (says, next(iter(fields))))
    alone = FIELD.fullmatch(says)
    field = _field(fields, alone.group(1)) if alone else None
    if field is not None and field.fieldType.name != 'TEXT_FIELD':
        item = place
        if isinstance(place, str):
            named = [link for link in document.links if link.name == place]
            if len(named) != 1:
                raise ValueError('"%s" is the name of %d linked pictures, and <<%s>> goes into the frame of one: give the frame itself' % (
                    place, len(named), field.fieldName))
            item = named[0].parent
        if type(item).__name__ in GRAPHICS:
            item = item.parent
        if type(item).__name__ not in FRAMES:
            raise ValueError('<<%s>> is a column of %s: it goes into a frame for a picture, not into %s' % (
                field.fieldName, 'pictures' if field.fieldType.name == 'IMAGE_FIELD' else 'QR codes', type(item).__name__))
        return 'picture', item, field
    for piece in FIELD.findall(says):
        if _field(fields, piece).fieldType.name != 'TEXT_FIELD':
            raise ValueError('<<%s>> is a column of pictures (its head begins with @ or #): it goes alone into a frame of its own, not among words' % piece)
    if isinstance(place, str):
        text = _the_one(host, document, document, place)
    elif isinstance(place, tuple):
        text = _the_one(host, document, *place)
    else:
        text = place.parentStory if type(place).__name__ == 'TextFrame' else place
    if type(text).__name__ in FRAMES or not hasattr(text, 'insertionPoints'):
        raise ValueError('%s holds no words, and <<%s>> is a column of words%s' % (type(text).__name__, FIELD.search(says).group(1),
            ': to be one of pictures its head in the list begins with @, to be a QR code with #' if type(text).__name__ in FRAMES else ''))
    words = str(text.contents)
    whole = type(text).__name__ in ('Story', 'Cell', 'Footnote', 'Endnote')
    owner = text if whole else text.parent
    start = 0 if whole or not len(text.insertionPoints) else text.insertionPoints[0].index
    if type(text).__name__ == 'Paragraph' and words.endswith('\r'):
        words = words[:-1]
    if HOLDS.search(words):
        raise ValueError('"%s" holds more than words (a table, a note, an anchored item), which would go with them: name the words themselves' % words[:40])
    if '\n' in says and '\r' not in says and '\r' in words:
        says = says.replace('\n', '\r')
    olds, news = words.split('\r'), says.split('\r')
    least = min(len(olds), len(news))
    olds, news = olds[:least - 1] + ['\r'.join(olds[least - 1:])], news[:least - 1] + ['\r'.join(news[least - 1:])]
    ranges, at = [], start
    for old, new in zip(olds, news):
        ranges.append((at, at + len(old), [_field(fields, piece) if n % 2 else piece for n, piece in enumerate(FIELD.split(new)) if n % 2 or piece]))
        at += len(old) + 1
    frames = text.textContainers if type(text).__name__ == 'Story' else (getattr(text, 'parentTextFrames', None) or ())
    return 'words', owner, ranges, _page_of(frames[0]) if len(frames) else 'text that does not fit', says


def _put(document, owner, start, end, pieces):
    """Words and fields in the place of the characters from start to end, looking as the first of these does."""
    story = owner if type(owner).__name__ == 'Story' else owner.insertionPoints[0].parentStory
    at = start + 1 if end > start else start
    for piece in pieces:
        count = len(owner.characters)
        if isinstance(piece, str):
            owner.insertionPoints[at].contents = piece
        else:
            document.dataMergeTextPlaceholders.add(story, owner.insertionPoints[at], piece)
        at += len(owner.characters) - count
    if end - start > 1:
        owner.characters.itemByRange(at, at + end - start - 2).remove()
    if end > start:
        owner.characters[start].remove()


def merge_fields(host, document, data, places):
    if type(document).__name__ != 'Document':
        raise TypeError('indesign.merge_fields(document, data, places): a document, not %r' % (document,))
    if not isinstance(places, dict) or not places:
        raise TypeError("indesign.merge_fields(document, data, places): places says what becomes what, {'Sample Person': '<<First name>> <<Last name>>', picture: '<<Photo>>'}")
    out, merge = Placed(), document.dataMergeProperties
    with _asking_nothing(host), warnings.catch_warnings(record=True) as told:
        warnings.simplefilter('always')
        with host.undo_step('Place the merge fields'):
            if data is not None:
                source = _beside(document, data)
                if not source.is_file():
                    raise ValueError('there is no list at %s' % source)
                merge.selectDataSource(host.File(str(source)))
            fields = {field.fieldName: field for field in merge.dataMergeFields}
            if not fields:
                raise ValueError('"%s" has no list yet: name the file as the second argument' % document.name)
            work = [_spot(host, document, place, says, fields) for place, says in places.items()]
            texts = [(one, *ranged) for one in work if one[0] == 'words' for ranged in one[2]]
            for a in texts:
                if any(a is not b and a[0][1] == b[0][1] and a[1] < b[2] and b[1] < a[2] for b in texts):
                    raise ValueError('two of the places are the same words: "%s"' % a[0][4])
            # (the last of a text first, so that the places before it stay where they are)
            for one, start, end, pieces in sorted(texts, key=lambda entry: -entry[1]):
                _put(document, one[1], start, end, pieces)
            for one in work:
                if one[0] == 'picture':
                    kind = 'Qrcode' if one[2].fieldType.name == 'QRCODE_FIELD' else 'Image'
                    getattr(document, 'dataMerge%sPlaceholders' % kind).add(one[1], one[2])
                    out.append(('%s, %s %d' % (_page_of(one[1]), type(one[1]).__name__, one[1].id), '<<%s>>, %s' % (
                        one[2].fieldName, 'a QR code' if kind == 'Qrcode' else 'a picture')))
                else:
                    out.append((one[3], one[4].replace('\r', ' / ')))
        out.source, _ = source_and_gone(host, merge)
        shown = {field.fieldName for kind in ('Image', 'Qrcode') for field in _fields_in(document, kind).values()}
    listed = read_list(out.source) if out.source else None
    if listed:
        out.records = len(listed[1])
    if len(document.stories):
        shown |= {name for text in document.stories.everyItem().contents if type(text) is str for name in FIELD.findall(text)}
    out.unused = [name for name in fields if name not in shown]
    for one in dict.fromkeys(str(one.message) for one in told):
        warnings.warn(one, stacklevel=3)
    return out


def _fields_in(document, kind):
    """{the id of a frame: the field it takes its picture, or its QR code, from}."""
    return {one.placeholderPageItem.id: one.field for one in getattr(document, 'dataMerge%sPlaceholders' % kind)}


# ---- merge_records: the design and the cards made of it ------------------------------------------------------------------------------------

class Part:
    """An item of the design: what it says or shows of a record, and where it stands."""
    __slots__ = ('kind', 'bounds', 'page', 'text', 'field', 'grows')

    def __init__(self, kind, bounds, page, text, field, grows):
        self.kind, self.bounds, self.page, self.text, self.field, self.grows = kind, list(bounds), page, text, field, grows

    def role(self):
        """What it is to a card, in another design of the same cards too."""
        if self.field:
            return 'picture ' + self.field
        if self.text is not None:
            return 'text ' + self.text
        top, left, bottom, right = self.bounds
        return '%s %.0f x %.0f' % (self.kind, right - left, bottom - top)


class Card:
    """One record as merged: record (its number in the list), who, page, values ({column: words}), items ([the items of its card])."""

    def __init__(self, record, row, values):
        self.record, self.who, self.values, self.page, self.items, self.parts = record, who(row), values, '', [], {}

    def __repr__(self):
        return 'record %d (%s) p.%s' % (self.record, self.who, self.page)


class Merged(list):
    """A Card for each record. document: the merged document (None after trial=True). Printed it says what came out."""
    document = None

    def __init__(self):
        super().__init__()
        self.head, self.good, self.wrong, self.kept, self.left, self.notes, self.new, self.gone, self.changed = '', [], [], [], [], [], [], [], []
        self._hand = set()          # (record, the number of a part): what was carried over
        self._base = {}             # what the merge itself made: where each frame stands, and its picture in it

    def __str__(self):
        said = [self.head] + ['  ' + one for one in self.good]
        for title, some in (('', self.wrong), ('THE LIST, SINCE THE MERGE BEFORE - new: ', self.new), ('  gone: ', self.gone), ('  changed: ', self.changed)):
            said += (['  [!] ' + one for one in some] if not title else
                     ['  ' + title + '; '.join(some[:MOST]) + (' +%d more' % (len(some) - MOST) if len(some) > MOST else '')] if some else [])
        for title, some in (('KEPT, AS CHANGED SINCE THE MERGE BEFORE, by hand or by a script', self.kept), ('[!] LEFT TO YOU', self.left)):
            if some:
                said.append('  %s - %d:' % (title, len(some)))
                said += ['    ' + one for one in some]
        return '\n'.join(said + ['  [i] ' + one for one in self.notes])

    __repr__ = __str__


def _items(where):
    return [item for item in where.allPageItems if type(item).__name__ not in GRAPHICS]


def _parts(host, design):
    """The items of the design, each marked with its number: a merge copies the mark to every card."""
    pictures = {one: field.fieldName for kind in ('Image', 'Qrcode') for one, field in _fields_in(design, kind).items()}
    parts, seen = [], set()
    for number, page in enumerate(design.pages):
        for item in _items(page):
            kind, text, grows = type(item).__name__, None, False
            if kind == 'TextFrame':
                grows = item.textFramePreferences.autoSizingType != host.AutoSizingTypeEnum.OFF
                story = item.parentStory
                if story.id not in seen:
                    seen.add(story.id)
                    text = str(story.contents)
            item.insertLabel(MARK, str(len(parts)))
            parts.append(Part(kind, item.geometricBounds, number, text, pictures.get(item.id), grows))
    return parts


def _offsets(items, parts):
    """Where the cards of a page stand, as far from where the design has them: [(down, across)], told by the items of their design's size."""
    out = []
    for number, bounds in items:
        was = parts[number].bounds
        if not parts[number].grows and abs((bounds[2] - bounds[0]) - (was[2] - was[0])) < 0.05 and abs((bounds[3] - bounds[1]) - (was[3] - was[1])) < 0.05:
            at = bounds[0] - was[0], bounds[1] - was[1]
            if not any(abs(at[0] - one[0]) < 0.5 and abs(at[1] - one[1]) < 0.5 for one in out):
                out.append(at)
    return out


def _dealt(host, made, parts, columns_first):
    """[(the page's name, {the number of a part: its item})], a card each, in the order of the records - or None, when they cannot be told apart."""
    pages, cards = 1 + max((part.page for part in parts), default=0), []
    for page in made.pages:
        items = _items(page)
        if not items:
            continue
        marks = [item.extractLabel(MARK) for item in items]
        marked = [(int(mark), item, bounds) for mark, item, (bounds,) in zip(marks, items, host.read(items, 'geometricBounds')) if mark.isdigit()]
        if pages > 1:                   # (a design of several pages: every record takes them all)
            if page.documentOffset % pages == 0:
                cards.append((page.name, {}))
            if not cards:
                return None
            for number, item, _ in marked:
                if number in cards[-1][1]:
                    return None
                cards[-1][1][number] = item
            continue
        places = _offsets([(number, bounds) for number, _, bounds in marked], parts)
        if not places:
            return None
        places.sort(key=(lambda at: (round(at[1]), at[0])) if columns_first else (lambda at: (round(at[0]), at[1])))
        dealt = [{} for _ in places]
        for number, item, bounds in marked:
            was = parts[number].bounds
            near = sorted(range(len(places)), key=lambda n: abs(bounds[0] - was[0] - places[n][0]) + abs(bounds[1] - was[1] - places[n][1]))
            free = next((n for n in near if number not in dealt[n]), None)
            if free is None:
                return None
            dealt[free][number] = item
        cards += [(page.name, one) for one in dealt]
    return cards


# ---- how a card's words look ---------------------------------------------------------------------------------------------------------------

LOOK = (('appliedParagraphStyle.name', 'paragraph style'), ('appliedCharacterStyle.name', 'character style'), ('appliedFont.fontFamily', 'font'),
        ('fontStyle', 'font style'), ('pointSize', 'size'), ('leading', 'leading'), ('tracking', 'tracking'), ('horizontalScale', 'horizontal scale'),
        ('verticalScale', 'vertical scale'), ('baselineShift', 'baseline shift'), ('skew', 'skew'), ('fillColor.name', 'colour'), ('fillTint', 'tint'),
        ('strokeColor.name', 'stroke colour'), ('strokeWeight', 'stroke weight'), ('capitalization', 'capitals'), ('position', 'position'),
        ('underline', 'underline'), ('strikeThru', 'strikethrough'), ('hyphenation', 'hyphenation'), ('justification', 'alignment'),
        ('spaceBefore', 'space before'), ('spaceAfter', 'space after'), ('leftIndent', 'left indent'), ('rightIndent', 'right indent'),
        ('firstLineIndent', 'first line indent'))
ENUM = '\x00'


def _value(one):
    """A value of a look as a list in JSON holds it: an enumerator by its name."""
    if isinstance(one, float):
        return round(one, 4)
    if one is None or isinstance(one, (bool, int, str)):
        return one
    return ENUM + repr(one)


def _back(host, one):
    if isinstance(one, str) and one.startswith(ENUM):
        enumeration, _, name = one[1:].partition('.')
        return getattr(getattr(host, enumeration), name)
    return one


def _said(one):
    if isinstance(one, str) and one.startswith(ENUM):
        return one.rpartition('.')[2].lower().replace('_', ' ')
    return '%.4g' % one if isinstance(one, float) else str(one)


def _looks(host, stories):
    """How the words of each story look: [[(how many characters, (a value for each of LOOK)), ...], ...]."""
    runs, counts = [], []
    for story in stories:
        some = list(story.textStyleRanges)
        counts.append(len(some))
        runs += some
    rows = iter(host.read(runs, 'length', *(name for name, _ in LOOK)) if runs else ())
    out = []
    for count in counts:
        out.append([(row[0], tuple(map(_value, row[1:]))) for row in (next(rows) for _ in range(count))])
    return out


def each_character(runs):
    return [look for count, look in runs for _ in range(count)]


def _same(a, b):
    """[(where in a, where in b, how long)] - what two texts have in common. What they begin and end with is taken first: most differ in a word."""
    if a == b:
        return [(0, 0, len(a))]
    least = min(len(a), len(b))
    head = next((n for n in range(least) if a[n] != b[n]), least)
    tail = next((n for n in range(least - head) if a[-1 - n] != b[-1 - n]), least - head)
    middle = difflib.SequenceMatcher(None, a[head:len(a) - tail], b[head:len(b) - tail], autojunk=False).get_matching_blocks()
    return [(0, 0, head)] + [(head + one.a, head + one.b, one.size) for one in middle] + [(len(a) - tail, len(b) - tail, tail)]


def told_apart(base, base_runs, now, now_runs):
    """Whether looks_changed can hold them against each other: a look for every character."""
    return sum(count for count, _ in base_runs) == len(base) and sum(count for count, _ in now_runs) == len(now)


def looks_changed(base, base_runs, now, now_runs, new):
    """[(from, to, {the number in LOOK: the value})] - how the words of new are to look other than the merge made them: as now looks other than
    base did. new is now, or now with what the list changed."""
    was, are = each_character(base_runs), each_character(now_runs)
    if len(was) != len(base) or len(are) != len(now) or not base:
        return []
    before = {b + n: a + n for a, b, size in _same(base, now) for n in range(size)}
    different, last = [], None
    for n in range(len(now)):
        last = before.get(n, last)                      # (a character put in by hand is held against the one before it)
        reference = was[last if last is not None else 0]
        different.append({k: value for k, (value, old) in enumerate(zip(are[n], reference)) if value != old})
    if new == now:
        at = dict(enumerate(range(len(now))))
    else:
        at = {a + n: b + n for a, b, size in _same(new, now) for n in range(size)}
    out = []
    for n in range(len(new)):
        changes = different[at[n]] if n in at else (out[-1][2] if out and out[-1][1] == n else {})
        if not changes:
            continue
        if out and out[-1][1] == n and out[-1][2] == changes:
            out[-1][1] = n + 1
        else:
            out.append([n, n + 1, changes])
    return [tuple(one) for one in out]


# ---- what a merge leaves in the document it made, for the next -----------------------------------------------------------------------------

def _written(host, made, source, listed, parts, cards):
    """Marks every item with its card and part, and keeps in the document what each said, how it looked and where it stood."""
    own = uuid.uuid4().hex[:8]
    looks, base = {}, {}
    frames = [(card, number, item) for card in cards for number, item in card.parts.items()]
    texts = [(card, number, item.parentStory) for card, number, item in frames if parts[number].text is not None]
    styled = _looks(host, [story for _, _, story in texts])
    words = [text for text, in host.read([story for _, _, story in texts], 'contents')] if texts else []
    for (card, number, item), (bounds,) in zip(frames, host.read([item for _, _, item in frames], 'geometricBounds')):
        base['%d:%d' % (card.record, number)] = {'b': [round(one, 3) for one in bounds]}
    for (card, number, _), text, runs in zip(texts, words, styled):
        entry = base['%d:%d' % (card.record, number)]
        entry['t'] = str(text)
        entry['l'] = [[count, looks.setdefault(look, len(looks))] for count, look in runs]
    for card, number, item in frames:
        if parts[number].field:
            base['%d:%d' % (card.record, number)].update(_picture(item))
        item.insertLabel(MARK, '%s:%d:%d' % (own, card.record, number))
    whole = json.dumps({
        'id': own, 'list': source, 'heads': listed[0], 'rows': {card.record: listed[1][card.record - 1] for card in cards},
        'roles': [part.role() for part in parts], 'looks': [list(look) for look in looks], 'base': base}, separators=(',', ':'))
    for n, at in enumerate(range(0, len(whole), PIECE), 1):
        made.insertLabel(_key_of(n), whole[at:at + PIECE])
    return base


def _key_of(piece):
    return MARK if piece == 1 else '%s.%d' % (MARK, piece)


def _picture(frame):
    """The picture a frame shows, by its file and where it stands in the frame."""
    graphics = frame.allGraphics
    if not len(graphics):
        return {'p': None}
    link = graphics[0].itemLink
    return {'p': str(link.filePath) if link is not None and link.isValid else '', 'g': [round(one, 3) for one in graphics[0].geometricBounds]}


def _kept_of(document):
    """What merge_records() left in a document it made, or None."""
    whole = more = document.extractLabel(MARK)
    n = 1
    while more:
        n += 1
        more = document.extractLabel(_key_of(n))
        whole += more
    try:
        return json.loads(whole)
    except ValueError:
        return None


# ---- merge_records: what was changed by hand, carried over ---------------------------------------------------------------------------------

def shift_of(moves):
    """How far a card as a whole stands from where it was: what most of its items moved by, nothing when that is not told."""
    counted = {}
    for move in moves:
        near = next((one for one in counted if abs(one[0] - move[0]) < 0.05 and abs(one[1] - move[1]) < 0.05), tuple(move))
        counted[near] = counted.get(near, 0) + 1
    if not counted:
        return 0.0, 0.0
    most = max(counted.values())
    top = [one for one, count in counted.items() if count == most]
    still = [one for one in top if abs(one[0]) < 0.05 and abs(one[1]) < 0.05]
    return top[0] if len(top) == 1 and not still and most > 1 else (0.0, 0.0)


def pairs(old_roles, new_roles):
    """{the number of a part of the old design: its number in the new}, by what it is to a card; those alike in their order."""
    waiting = {}
    for number, role in enumerate(new_roles):
        waiting.setdefault(role, []).append(number)
    return {number: waiting[role].pop(0) for number, role in enumerate(old_roles) if waiting.get(role)}


def _short(text, most=60):
    text = text.replace(chr(0xfeff), '').replace('\r', ' / ').replace('\n', ' ')
    return text if len(text) <= most else text[:most] + '...'


def _line_changed(old, new):
    """The lines that differ, for a person: '"Northlight Press" -> "Northlight Press, London"'."""
    a, b = old.split('\r'), new.split('\r')
    said = []
    for kind, a1, a2, b1, b2 in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
        if kind != 'equal':
            said.append('"%s" -> "%s"' % (_short(' / '.join(a[a1:a2])), _short(' / '.join(b[b1:b2]))))
    return '; '.join(said)


def _set_words(owner, changes):
    for start, end, words in sorted(changes, reverse=True):
        if end > start and words:
            owner.characters.itemByRange(start, end - 1).contents = words
        elif end > start:
            owner.characters.itemByRange(start, end - 1).remove()
        else:
            owner.insertionPoints[start].contents = words


def _set_look(host, owner, start, end, changes, looks_now):
    text = owner.characters.itemByRange(start, end - 1)
    if 2 in changes or 3 in changes:                        # (a font and its style go together)
        text.appliedFont = looks_now[2]
        text.fontStyle = looks_now[3]
    for number in sorted(changes):
        name = LOOK[number][0]
        if number not in (2, 3):
            setattr(text, name[:-5] if name.endswith('.name') else name, _back(host, changes[number]))


def _millimetres(points):
    return '%.4g' % (points * 25.4 / 72)


def _size(bounds):
    return '%s x %s' % (_millimetres(bounds[3] - bounds[1]), _millimetres(bounds[2] - bounds[0]))


class _Hand:
    """The document of the merge before, held against what that merge wrote in it."""

    def __init__(self, host, document, kept):
        self.host, self.document, self.kept, self.base = host, document, kept, kept['base']
        self.items, self.twice, self.added = {}, set(), []
        for spread in document.spreads:
            for item in _items(spread):
                mark = item.extractLabel(MARK)
                own, _, place = mark.partition(':')
                if own == kept['id'] and place in self.base:
                    if place in self.items:
                        self.twice.add(place)
                    self.items[place] = item
                elif not mark and type(item.parent).__name__ in ('Spread', 'Page'):
                    self.added.append(item)
        self.places = [place for place in self.items if place not in self.twice]
        self.bounds = dict(zip(self.places, (row[0] for row in host.read([self.items[place] for place in self.places], 'geometricBounds')))) if self.places else {}
        texts = [place for place in self.places if 't' in self.base[place]]
        stories = [self.items[place].parentStory for place in texts]
        self.words = dict(zip(texts, (str(text) for text, in host.read(stories, 'contents')))) if texts else {}
        self.looks = dict(zip(texts, _looks(host, stories)))

    def look_of(self, place):
        return [(count, tuple(self.kept['looks'][number])) for count, number in self.base[place]['l']]


def _carry(host, hand, card, record, pair, out):
    """One card's changes by hand, put into the card of the new merge."""
    xml = host._carried('indesign_xml')
    numbers = [int(place.partition(':')[2]) for place in hand.base if place.partition(':')[0] == str(record)]
    there = [number for number in numbers if '%d:%d' % (record, number) in hand.bounds]
    was = {number: hand.base['%d:%d' % (record, number)]['b'] for number in there}
    now = {number: hand.bounds['%d:%d' % (record, number)] for number in there}
    down, across = shift_of([(now[n][0] - was[n][0], now[n][1] - was[n][1]) for n in there
                             if abs((now[n][2] - now[n][0]) - (was[n][2] - was[n][0])) < 0.05 and abs((now[n][3] - now[n][1]) - (was[n][3] - was[n][1])) < 0.05])
    name = '%s: ' % card.who
    if abs(down) > 0.05 or abs(across) > 0.05:
        out.left.append(name + 'its card was moved as a whole by hand, by %s, %s mm (across, down): it stands where the merge puts it' % (
            _millimetres(across), _millimetres(down)))
    for number in numbers:
        place, entry = '%d:%d' % (record, number), hand.base['%d:%d' % (record, number)]
        role = hand.kept['roles'][number]
        item = card.parts.get(pair.get(number, -1))
        if place in hand.twice:
            out.left.append(name + 'its %s stands twice in "%s": what was changed in either is not carried' % (role, hand.document.name))
            continue
        if place not in hand.items:
            out.left.append(name + 'its %s was taken out by hand, and is there again' % _short(role))
            continue
        moved = [a - b - c for a, b, c in zip(now[number], was[number], (down, across, down, across))]
        reshaped = any(abs(one) > 0.05 for one in moved)
        old = hand.items[place]
        words, looks = hand.words.get(place), []
        if words is not None:
            looks = looks_changed(entry['t'], hand.look_of(place), words, hand.looks[place], words)
            if not told_apart(entry['t'], hand.look_of(place), words, hand.looks[place]):
                out.left.append(name + 'how the words of its %s look could not be read: what was changed of that by hand is not carried' % _short(role))
        shown = _picture(old) if 'p' in entry else None
        swapped = shown is not None and (shown['p'] or '').lower() != (entry['p'] or '').lower()
        cropped = shown is not None and not swapped and shown['p'] is not None and any(
            abs(a - b - c) > 0.05 for a, b, c in zip(shown['g'], entry['g'], (down, across, down, across)))
        if not (reshaped or looks or swapped or cropped or (words is not None and words != entry['t'])):
            continue
        if item is None:
            out.left.append(name + 'its %s was changed by hand, and the design has no such place any more' % _short(role))
            continue
        said = []
        if words is not None and (words != entry['t'] or looks):
            story = item.parentStory
            made = str(story.contents)
            wanted = made
            if words != entry['t']:
                wanted = words if made == entry['t'] else xml.merged(words, entry['t'], made)
                if wanted is None or HOLDS.search(wanted) or HOLDS.search(made):
                    out.left.append(name + ('changed by hand and in the list both: by hand %s; the list has it "%s" now' % (_line_changed(entry['t'], words), _short(made))
                                            if wanted is None else 'something other than words was put into them by hand: %s' % _line_changed(entry['t'], words)))
                    wanted = made
                elif wanted != made:
                    _set_words(story, xml.edits(made, wanted))
                    if str(story.contents) != wanted:
                        out.left.append(name + 'its words did not come out as by hand: "%s"' % _short(str(story.contents)))
                    said.append(_line_changed(made, wanted))
            runs = each_character(hand.looks[place])
            base, base_runs = entry['t'], hand.look_of(place)
            if not base and wanted == words:                # (nothing stood there: held against how the words look as they were put in)
                base, base_runs = words, _looks(host, [story])[0]
            by_hand = {a + n: b + n for a, b, size in _same(wanted, words) for n in range(size)}
            at_first = {b + n: a + n for a, b, size in _same(base, words) for n in range(size)}
            for start, end, changes in looks_changed(base, base_runs, words, hand.looks[place], wanted):
                at = by_hand.get(start, 0)          # (by its place: the same letters may stand before it, in another look)
                try:
                    _set_look(host, story, start, end, changes, runs[at])
                    first = each_character(base_runs)[next((at_first[n] for n in range(at, -1, -1) if n in at_first), 0)]
                    said.append('%s on "%s"' % (', '.join('%s %s -> %s' % (LOOK[k][1], _said(first[k]), _said(value)) for k, value in sorted(changes.items())),
                                                _short(wanted[start:end], 40)))
                    # (read back: what InDesign took is what is said)
                    after = each_character(_looks(host, [story])[0])[start]
                    other = [LOOK[k][1] for k, value in changes.items() if after[k] != value]
                    if other:
                        out.left.append(name + '%s on "%s" did not come out as by hand' % (', '.join(other), _short(wanted[start:end], 40)))
                except (host.Error, AttributeError, TypeError, ValueError) as wrong:
                    out.left.append(name + '%s on "%s" could not be set: %s' % (', '.join(LOOK[k][1] for k in changes), _short(wanted[start:end], 40), wrong))
        if swapped or cropped:
            frame = [a - b for a, b in zip(item.geometricBounds, was[number])]
            if swapped and shown['p'] and os.path.isfile(shown['p']):
                item.place(host.File(shown['p']))
            if shown['p'] is None or not len(item.allGraphics) or swapped and not (shown['p'] and os.path.isfile(shown['p'])):
                out.left.append(name + 'its picture was %s by hand' % ('taken out' if shown['p'] is None else 'changed for "%s"' % os.path.basename(shown['p'])))
            else:
                item.allGraphics[0].geometricBounds = [a + b - c for a, b, c in zip(shown['g'], frame, (down, across, down, across))]
                said.append('picture "%s" -> "%s"' % (os.path.basename(entry['p'] or 'none'), os.path.basename(shown['p'])) if swapped else 'its picture stands in the frame as by hand')
        if reshaped:
            inside = item.allGraphics[0].geometricBounds if shown is not None and len(item.allGraphics) else None
            item.geometricBounds = [a + b for a, b in zip(item.geometricBounds, moved)]
            if inside is not None and len(item.allGraphics):
                item.allGraphics[0].geometricBounds = inside
            old_size, new_size = _size(was[number]), _size(now[number])
            said.append('frame %s -> %s mm' % (old_size, new_size) if old_size != new_size else 'frame moved by %s, %s mm (across, down)' % (
                _millimetres(moved[1]), _millimetres(moved[0])))
        if said:
            out.kept.append(name + '; '.join(said))
            out._hand.add((card.record, pair[number]))


def _lists_compared(kept, listed, key, out):
    """What the list says otherwise since the merge before."""
    heads, rows = [bare(head) for head in listed[0]], listed[1]
    old_heads = [bare(head) for head in kept['heads']]
    numbers = sorted(kept['rows'], key=int)
    before = {one: numbers[n - 1] for one, n in keyed(old_heads, [kept['rows'][number] for number in numbers], key).items()}
    after = keyed(heads, rows, key)
    both = [head for head in heads if head in old_heads]
    out.new = [who(rows[n - 1]) for one, n in after.items() if one not in before]
    out.gone = [who(kept['rows'][number]) for one, number in before.items() if one not in after]
    for one, n in after.items():
        if one in before:
            old, new = kept['rows'][before[one]], rows[n - 1]
            cells = [(head, old[old_heads.index(head)] if len(old) > old_heads.index(head) else '', new[heads.index(head)] if len(new) > heads.index(head) else '') for head in both]
            some = ['%s "%s" -> "%s"' % cell for cell in cells if cell[1] != cell[2]]
            if some:
                out.changed.append('%s: %s' % (who(new), ', '.join(some)))
    return {int(number): after[one] for one, number in before.items() if one in after}


# ---- merge_records -------------------------------------------------------------------------------------------------------------------------

def _leaves_room(frame, picture):
    """Whether a picture leaves part of its frame empty, each [top, left, bottom, right]: more than a hundredth of the frame's longer side."""
    slack = max(frame[2] - frame[0], frame[3] - frame[1]) / 100
    return any(there > edge + slack for there, edge in zip(picture[:2], frame[:2])) or any(there < edge - slack for there, edge in zip(picture[2:], frame[2:]))


def _checked(host, out, parts, listed, blank, fitting):
    """Every card held against its record: its words, what does not fit, its pictures and its QR codes."""
    made = out.document
    over = host._carried('indesign_book')._overset(host, made)
    frames = [(card, number, item) for card in out for number, item in card.parts.items()]
    texts = [(card, number, item) for card, number, item in frames if parts[number].text is not None and FIELD.search(parts[number].text)]
    right, hand, other = 0, 0, {}
    for (card, number, _), (words,) in zip(texts, host.read([item.parentStory for _, _, item in texts], 'contents') if texts else ()):
        if lines_of(str(words)) == lines_of(expected(parts[number].text, card.values)):
            right += 1
        elif (card.record, number) in out._hand:
            hand += 1
        else:
            other.setdefault(card.record, '%r: "%s"' % (card, _short(str(words))))
    if texts:
        out.good.append('the words of the list: in %d of the %d texts with a field%s' % (right, len(texts), ', %d changed since the merge before' % hand if hand > 0 else ''))
    if other:
        out.wrong.append('NOT WHAT THE LIST SAYS - %d: %s' % (len(other), '; '.join(list(other.values())[:MOST])))
    stories = {item.parentStory.id: card for card, number, item in frames if parts[number].text is not None}
    said = ['%s - %s' % (repr(stories[one]) if one in stories else where, what) for one, (where, what) in over.items()]
    out.good += [] if said else ['all the text fits']
    out.wrong += ['TEXT THAT DOES NOT FIT - %d: %s' % (len(said), '; '.join(said[:MOST]) + (' +%d more' % (len(said) - MOST) if len(said) > MOST else ''))] if said else []
    codes = {bare(head) for head in listed[0] if head.startswith('#')}
    for title, some in (('picture', [one for one in frames if parts[one[1]].field and parts[one[1]].field not in codes]),
                        ('QR code', [one for one in frames if parts[one[1]].field in codes])):
        if not some:
            continue
        none, wrong, short = [], [], []
        for card, number, item in some:
            wanted = card.values.get(parts[number].field, '')
            if not len(item.allGraphics):
                none.append('%r%s' % (card, ' - ' + (os.path.basename(wanted) + (' is not there' if title == 'picture' else '') if wanted else 'the list names none')))
            elif title == 'QR code':
                says = ' '.join(str(one) for one in item.kesQRCodeContents)
                if says != wanted:
                    wrong.append('%r says "%s"' % (card, says))
            elif (card.record, number) not in out._hand:
                stands = out._base.get('%d:%d' % (card.record, number), {})
                if 'g' in stands and _leaves_room(stands['b'], stands['g']):
                    short.append(repr(card))
        out.good.append('%d of %d %ss%s' % (len(some) - len(none) - len(wrong), len(some), title, ' that hold what the list says' if title == 'QR code' else
                                               ', %d of them not filling the frame (the design\'s dataMergeOptions.fittingOption is %s): %s' % (
                                                   len(short), fitting, '; '.join(short[:3]) + (' +%d more' % (len(short) - 3) if len(short) > 3 else '')) if short else ''))
        if none:
            out.wrong.append('FRAMES WITHOUT THEIR %s - %d: %s' % (title.upper(), len(none), '; '.join(none[:MOST]) + (' +%d more' % (len(none) - MOST) if len(none) > MOST else '')))
        if wrong:
            out.wrong.append('QR CODES THAT SAY SOMETHING ELSE - %d: %s' % (len(wrong), '; '.join(wrong[:MOST])))
    empty = 0 if blank else sum(line.strip(' \t' + chr(0xfeff)) == '' and chr(0xfeff) in line for text in (made.stories.everyItem().contents if len(made.stories) else [])
                                if type(text) is str for line in text.split('\r'))
    if empty:
        out.wrong.append("LINES LEFT EMPTY - %d, where a field had nothing: the design's dataMergeOptions.removeBlankLines = True takes such a line away" % empty)


def _in_copy(design, thing):
    """A place named for the design's own document, in the copy: words stay words, an item or a story is the one of its number."""
    if isinstance(thing, str):
        return thing
    if isinstance(thing, tuple):
        return (_in_copy(design, thing[0]), *thing[1:])
    same = (design.stories if type(thing).__name__ == 'Story' else design.pageItems).itemByID(thing.id) if hasattr(thing, 'id') else None
    if same is None or not same.isValid:
        raise ValueError('places= names a %s: with merge_records() a place is the words themselves, a frame, or (a frame, words)' % type(thing).__name__)
    return same.getElements()[0]


def merge_records(host, document, to, keep, key, trial, data=None, places=None):
    app = host.app
    if type(document).__name__ != 'Document':
        raise TypeError('indesign.merge_records(document): a document, the design with its fields - not %r' % (document,))
    if data is not None and not places:
        raise ValueError("data= goes with places=, what becomes what: {'Sample Person': '<<First name>> <<Last name>>', picture: '<<Photo>>'}")
    if data is None and not len(document.dataMergeProperties.dataMergeFields):
        raise ValueError('"%s" has no list to merge: indesign.merge_fields(document, \'list.csv\', {...}) gives it one, and places its fields - or data=, places= here put them into a copy alone' % document.name)
    if not places and not any(len(getattr(document, 'dataMerge%sPlaceholders' % kind)) for kind in ('Text', 'Image', 'Qrcode')):
        raise ValueError('no field of the list stands in "%s": indesign.merge_fields(document, None, {...}) places them' % document.name)
    book = host._carried('indesign_book')
    target = _beside(document, to) if to is not None else None
    if target is not None and target.suffix.lower() != '.indd':
        target = target.with_name(target.name + '.indd')
    if target is not None and document.saved and book._key(target) == book._key(document.fullName):
        raise ValueError('to= is the design itself')
    if target is not None and not target.parent.is_dir():
        raise ValueError('there is no folder %s' % target.parent)
    old, opened, kept = None, False, None
    with _asking_nothing(host):
        try:
            if keep is not None and keep is not False:
                if type(keep).__name__ == 'Document':
                    old = keep
                else:
                    if keep is True and target is None:
                        raise ValueError('keep=True is the document to= names: name it')
                    file = target if keep is True else _beside(document, keep)
                    old = book._open_one(host, file)
                    if old is None:
                        if not os.path.isfile(file):
                            raise ValueError('keep=: there is no document at %s' % file)
                        with _unseen(host):
                            old, opened = app.open(host.File(str(file)), False), True
                kept = _kept_of(old)
                if kept is None:
                    raise ValueError('keep=: "%s" was not made by indesign.merge_records(), so nothing tells what was changed by hand in it from what a merge wrote. Nothing was '
                                     'merged: carry its changes over yourself, this once - the next merge finds those made after this one' % old.name)
            there = book._open_one(host, target) if target is not None else None
            if not trial and there is not None and there != old and there.modified:
                raise ValueError('"%s" is open and holds changes that are not saved: save or close it first, or keep=True carries them over' % there.name)
            with _unseen(host) if trial else contextlib.nullcontext():       # (the cards of a trial are no document of the script's)
                out = _merged(host, document, old, kept, key, target, there, trial, data, places)
        finally:
            if opened and old.isValid:
                with _unseen(host):
                    old.close(host.SaveOptions.NO)
    return out


def _merged(host, document, old, kept, key, target, there, trial, data, places):
    app, out, book = host.app, Merged(), host._carried('indesign_book')
    had = {one.id for one in app.documents}
    try:
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder, warnings.catch_warnings():
            warnings.simplefilter('ignore')             # (what they say is in the answer)
            # The merge is made of a copy: the design is not touched, not by the marks either.
            file = os.path.join(folder, os.path.splitext(document.name)[0] + '.indd')
            try:
                document.saveACopy(host.File(file))
            except host.Error as wrong:
                if 'inside a trial' not in str(wrong):
                    raise
                raise RuntimeError('InDesign makes no merged document inside a trial (trial=true, app.kesTrial) or a read. Call merge_records() in a plain run_python - '
                                   'merge_records(design, trial=True) makes the cards there, reads them and leaves nothing behind') from None
            with _unseen(host):
                design = app.open(host.File(file), False)
            had.add(design.id)
            try:
                if places:
                    source = _beside(document, data) if data is not None else None
                    with _unseen(host), _own_writes(host), warnings.catch_warnings(record=True) as told:
                        warnings.simplefilter('always')
                        placed = merge_fields(host, design, source, {_in_copy(design, place): says for place, says in places.items()})
                    out.notes += [str(one.message) for one in told]
                    if placed.unused:
                        out.notes.append('no field shows: %s' % ', '.join(placed.unused))
                merge = design.dataMergeProperties
                with _own_writes(host):
                    source, _ = source_and_gone(host, merge)
                if not os.path.isfile(source):
                    raise ValueError('the list of "%s" is not there: %s' % (document.name, source or '(no file)'))
                with _own_writes(host):
                    merge.updateDataSource()
                fields = {field.fieldName for field in merge.dataMergeFields}
                listed = read_list(source)
                if listed is None:
                    raise ValueError('the list cannot be read, or holds no record: %s' % source)
                heads = [bare(head) for head in listed[0]]
                with _unseen(host):
                    parts = _parts(host, design)
                lost = {name for part in parts if part.text for name in FIELD.findall(part.text)} - fields
                if lost:
                    raise ValueError('the list has no column %s, which the design shows - it has %s' % (', '.join('"%s"' % name for name in sorted(lost)), ', '.join(heads)))
                settings = merge.dataMergePreferences
                records = chosen(settings.recordSelection.name, settings.recordNumber, settings.recordRange, len(listed[1]))
                blank = design.dataMergeOptions.removeBlankLines
                fitting = design.dataMergeOptions.fittingOption.name
                columns_first = settings.arrangeBy.name == 'COLUMNS_FIRST'
                with _own_writes(host):
                    merge.mergeRecords()
            finally:
                with _unseen(host):
                    design.close(host.SaveOptions.NO)
        made = [one for one in app.documents if one.id not in had]
        if not made:
            raise RuntimeError('InDesign made no document, and raised no error: a data merge makes none inside a trial, a read or an indesign.undo_step(). Call merge_records() in a '
                               'plain run_python - trial=True leaves nothing behind there')
        if len(made) > 1:
            raise RuntimeError("the merge parted itself into %d documents: the design's dataMergeOptions.documentSize is the most pages of one" % len(made))
        out.document, doc = made[0], made[0]
        key = telling([listed] + ([(kept['heads'], list(kept['rows'].values()))] if kept else []), key)
        cards = _dealt(host, doc, parts, columns_first)
        count = '%d RECORD(S) of "%s" on %d page(s)' % (len(records), os.path.basename(source), len(doc.pages))
        if cards is None or len(cards) != len(records):
            out.notes.append('which card is which record could not be told (%s card(s) for %d record(s)): nothing was held against the list%s' % (
                len(cards) if cards is not None else 'no', len(records), ', and NOTHING WAS CARRIED OVER from "%s"' % old.name if old is not None else ''))
            if old is not None:
                raise RuntimeError(out.notes[-1])
        else:
            for record, (page, items) in zip(records, cards):
                row = listed[1][record - 1]
                card = Card(record, row, {head: row[n] if len(row) > n else '' for n, head in enumerate(heads)})
                card.page, card.parts, card.items = page, items, list(items.values())
                out.append(card)
            out._base = _written(host, doc, source, listed, parts, out)
            if old is not None:
                same = _lists_compared(kept, listed, key, out)
                hand, by_record = _Hand(host, old, kept), {card.record: card for card in out}
                pair = pairs(kept['roles'], [part.role() for part in parts])
                for record in sorted(map(int, kept['rows'])):
                    if same.get(record) in by_record:
                        _carry(host, hand, by_record[same[record]], record, pair, out)
                    else:
                        changed = [place for place in hand.words if place.startswith('%d:' % record) and hand.words[place] != kept['base'][place]['t']]
                        if changed:
                            out.left.append('%s: gone from the list, and with it what was changed by hand: %s' % (
                                who(kept['rows'][str(record)]), '; '.join(_line_changed(kept['base'][place]['t'], hand.words[place]) for place in changed)))
                for item in hand.added:
                    out.left.append('%s %d on %s was put there by hand, on no card of the merge: it is not in the new document' % (type(item).__name__, item.id, _page_of(item)))
                if key is None:
                    out.notes.append('no column tells the records apart: a record is taken for the one before when all of it is the same - key=<a column> says which tells them')
            _checked(host, out, parts, listed, blank, fitting)
        # (the link of a list stays out of date after updateDataSource() too: what this InDesign took in itself is told by the file's time)
        stale = [link for link in document.links if link.name == os.path.basename(source) and link.status.name == 'LINK_OUT_OF_DATE']
        if stale and not places and host._list_taken.get(document.id) != (os.path.normcase(source), os.path.getmtime(source)):
            out.notes.append('merged with the list as its file is now; "%s" itself may hold it as it was: document.dataMergeProperties.updateDataSource()' % document.name)
        if trial:
            doc.close(host.SaveOptions.NO)
            out.document = None
            out.head = count + ' - A TRIAL: made, read and closed again; nothing is saved, and the design is as it was'
            if there is not None and there != old and there.modified:
                out.notes.append('"%s" is open and holds changes that are not saved: without trial=True nothing is merged until it is saved or closed, or keep=True carries them over' % there.name)
            elif target is not None and target.exists() and old is None:
                out.notes.append('%s is there, and the merge itself writes over it: with keep=True what was changed in it by hand is carried over' % target.name)
        elif target is None:
            out.head = count + ': "%s", open and not saved' % doc.name
        else:
            over = target.exists()
            if there is not None:
                # (what was changed in it by hand and not saved goes into its file first: the new one may fail to be written. close(YES) closes it when
                #  the file cannot be written, and the changes are gone; save() leaves it open.)
                if there.modified:
                    there.save()
                there.close(host.SaveOptions.NO)
            elif old is not None and old.saved and book._key(old.fullName) == book._key(target):
                old.close(host.SaveOptions.NO)
            doc.save(host.File(str(target)))
            out.head = count + ': "%s", saved%s' % (doc.name, ' over the one that was there' if over else '')
        return out
    except BaseException:
        for one in [one for one in app.documents if one.id not in had]:
            one.close(host.SaveOptions.NO)
        raise
