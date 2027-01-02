"""indesign.look(x): which picture a thing is - of which pages, and of which part of them. It is drawn by who runs the script (KESDomRequest::Looks)."""
import os

PAGES = 20          # pages in one picture, at most
FIRST = 4           # pages of a PDF, when none is named
OF_TEXT = ('Story', 'XmlStory', 'Footnote', 'Endnote', 'Table', 'Row', 'Column', 'Cell')       # besides show.TEXTS
ALONE = 4           # pages a text or a table stands on that are each drawn by themselves; on more, the pages are drawn together


def _short(words, most=40):
    words = ' '.join(str(words).replace(chr(0xfeff), '').split())
    return '"%s"' % (words if len(words) <= most else words[:most].rstrip() + '...')


def _union(boxes):
    return [min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes)]


class _Look:
    def __init__(self, indesign, dpi):
        self.i = indesign
        self.show = indesign._carried('indesign_show')
        self.seen = self.show._Seen(indesign)
        self.dpi = float(dpi or 0)

    def ask(self, document, target, what, box=None, pad=False, pages=''):
        wire = self.i._wire
        print(self.i._ask(('s', 'look'), wire(document), ('s', target), ('s', pages), ('s', what), wire(box), ('b', bool(pad)), ('f', self.dpi))[1])

    def name(self, page):
        return 'p.%s' % page.name

    def number(self, page):
        # Its place in the document from 1; 0 for a parent's page, which has none.
        return 0 if self.show.kind(page.parent) == 'MasterSpread' else page.documentOffset + 1

    def part(self, page, box):
        # A box in the numbers geometricBounds has, as shares of the page: whatever the units and wherever the rulers begin.
        top, left, bottom, right = page.bounds
        return [(box[0] - top) / (bottom - top), (box[1] - left) / (right - left), (box[2] - top) / (bottom - top), (box[3] - left) / (right - left)]

    def file(self, path, page):
        path = os.path.abspath(path)
        if not os.path.exists(path):
            print('[no picture of %s: there is no such file]' % path)
            return
        pages = '' if page is None else str(page) if not isinstance(page, (list, tuple)) else ','.join(str(n) for n in page)
        name, has = os.path.basename(path), ''
        if path.lower().endswith('.pdf'):
            pages, has = self.held(path, pages)
            if not pages and has:
                print('[no picture of %s p.%s: it has %s]' % (name, page, has))
                return
        self.ask(None, 'pdf:' + path, name + (' p.' + pages if pages else '') + (' (it has %s)' % has if has else ''), pages=pages)

    def held(self, path, pages):
        # The pages asked for that a PDF has, its first ones when none is named; and how many it has, when that is not what was asked for.
        # (InDesign places page 1 for a page that is not there, so one too many would cost the whole picture.)
        try:
            count = int(self.i.app.kesPDFPageCount(path))
            if not pages:
                last = min(count, FIRST)
                return '1-%d' % last if last > 1 else '1', '%d pages' % count if count > last else ''
            asked = []
            for part in pages.replace(' ', '').split(','):
                first, _dash, last = part.partition('-')
                asked.append((int(first), int(last or first)))
        except Exception:
            return pages, ''
        there = [(first, min(last, count)) for first, last in asked if first <= count]
        if there == asked:
            return pages, ''
        return ','.join('%d-%d' % one if one[1] > one[0] else str(one[0]) for one in there), '%d page%s' % (count, '' if count == 1 else 's')

    def pages(self, pages, rect):
        document = self.show.up_to_document(pages[0])
        for page in [page for page in pages if not self.number(page)]:
            parent = page.parent
            self.ask(document, 'parent:' + parent.name, 'the parent ' + parent.name)
        pages = [page for page in pages if self.number(page)]
        if rect is not None:
            for page in pages:
                self.ask(document, 'page:%d' % self.number(page), 'a part of ' + self.name(page), self.part(page, rect))
        elif pages:
            self.together(document, [(self.number(page), self.name(page)) for page in pages])

    def together(self, document, pages):
        said = ', '.join(name for _n, name in pages[:PAGES]) if len(pages) <= 6 else '%s ... %s, %d pages' % (pages[0][1], pages[:PAGES][-1][1], len(pages[:PAGES]))
        self.ask(document, 'page:' + ','.join(str(n) for n, _name in pages[:PAGES]), said + (' (of %d: %d are the most in one picture)' % (len(pages), PAGES) if len(pages) > PAGES else ''))

    def document(self, document):
        names = list(document.pages.everyItem().name)
        self.together(document, [(n + 1, 'p.%s' % name) for n, name in enumerate(names)])

    def places(self, one):
        # Where a text, a table or its cells stand: [(page, box)], the page None on the pasteboard.
        sort = self.show.kind(one)
        if sort in ('Table', 'Row', 'Column', 'Cell'):
            cells = [one] if sort == 'Cell' else list(one.cells)
            return [(page, box) for page, box in self.show.read(self.seen, cells, 'kesParentPage', 'kesGeometricBounds') if box]
        if sort not in self.show.TEXTS:
            return [(page, box) for text in one.texts for page, box in text.kesLineBoxes]
        return [(page, box) for page, box in one.kesLineBoxes]

    def boxes(self, places, what):
        # One picture for each page they stand on.
        on = {}
        for page, box in places:
            on.setdefault(page.id, (page, []))[1].append(box)
        document = self.show.up_to_document(places[0][0])
        numbers = [(self.number(page), self.name(page)) for page, _boxes in on.values()]
        if len(on) > ALONE and all(n for n, _name in numbers):
            self.together(document, numbers)
            return
        for (number, name), (page, boxes) in zip(numbers, on.values()):
            if number:
                self.ask(document, 'page:%d' % number, '%s on %s' % (what, name), self.part(page, _union(boxes)), True)
            else:
                self.ask(document, 'parent:' + page.parent.name, '%s on the parent %s' % (what, page.parent.name))

    def items(self, items, alone):
        rows = self.show.rows_of(self.seen, items, 'parentPage', 'visibleBounds', 'id')
        where = lambda one, number: '%s %d' % (self.show.kind(one), number)
        if alone:
            ids = ','.join(str(row[2]) for row in rows)
            self.ask(self.show.up_to_document(items[0]), 'item:' + ids, '%s by %s' % (', '.join(where(one, row[2]) for one, row in zip(items[:6], rows)), 'itself' if len(items) == 1 else 'themselves'))
            return
        for one, (page, _box, number) in zip(items, rows):
            if page is None:
                self.ask(self.show.up_to_document(one), 'item:%d' % number, where(one, number) + ', off the pages')
        places = [(page, box) for page, box, _number in rows if page is not None]
        if places:
            on = [(one, row[2]) for one, row in zip(items, rows) if row[0] is not None]
            self.boxes(places, where(*on[0]) if len(on) == 1 else '%d items' % len(on))


def look(indesign, thing, rect=None, dpi=None, page=None, alone=False):
    # A PICTURE THAT CANNOT BE DRAWN IS WORDS, NO ERROR: one would end the script, and take back the work that was to be seen.
    try:
        _look(indesign, thing, rect, dpi, page, alone)
    except Exception as error:
        print('[no picture: %s]' % error)


def _look(indesign, thing, rect, dpi, page, alone):
    looking = _Look(indesign, dpi)
    show = looking.show
    if isinstance(thing, (str, os.PathLike)):
        looking.file(os.fspath(thing), page)
        return
    if isinstance(thing, indesign._Object):
        things = [thing]
    else:
        things = [one for one in thing if one is not None] if thing is not None else []
    if not things:
        print('[no picture: there is nothing in what was given to look at]')
        return
    things = [one.parent if show.kind(one) == 'Link' else one for one in things]
    if show.kind(things[0]) == 'Application':
        things = [things[0].activeDocument]
    kinds = {show.kind(one) for one in things}
    if len(kinds) > 1:
        # (a page, and a frame on it: each sort as it is looked at by itself)
        sorts = {}
        for one in things:
            kind = show.kind(one)
            sorts.setdefault('text' if kind in show.TEXTS + OF_TEXT else 'item' if show.is_item(one) else kind, []).append(one)
        if len(sorts) > 1:
            for some in sorts.values():
                _look(indesign, some, None, dpi, None, alone)
            return
    if rect is not None and kinds != {'Page'}:
        print('[rect= goes with a page: indesign.look(doc.pages[0], rect=[top, left, bottom, right]) - all of it is drawn]')
    if kinds == {'Document'}:
        for one in things:
            looking.document(one)
    elif kinds == {'Page'}:
        looking.pages(things, rect)
    elif kinds <= {'Spread', 'MasterSpread'}:
        for one in things:
            document = show.up_to_document(one)
            if show.kind(one) == 'Spread':
                looking.ask(document, 'spread:%d' % (one.index + 1), 'the spread of ' + ', '.join('p.%s' % name for name in one.pages.everyItem().name))
            else:
                looking.ask(document, 'parent:' + one.name, 'the parent ' + one.name)
    elif all(show.is_item(one) for one in things):
        looking.items(things, alone)
    elif not all(show.kind(one) in show.TEXTS + OF_TEXT for one in things):
        print('[no picture: a %s stands on no page - give a page, an item, a text, a table, a document, a file]' % sorted(kinds)[0])
    else:
        for_words = {'Table': 'the table', 'Row': 'the row', 'Column': 'the column', 'Cell': 'the cell'}
        places, off = [], 0
        for one in things:
            for page, box in looking.places(one):
                if page is None:
                    off += 1
                else:
                    places.append((page, box))
        first = show.kind(things[0])
        what = for_words.get(first) or _short(things[0].contents if first in show.TEXTS + ('Story', 'XmlStory') else things[0].texts[0].contents)
        if len(things) > 1:
            what += ' and %d more' % (len(things) - 1)
        if places:
            looking.boxes(places, what)
        else:
            print('[no picture of %s: %s]' % (what, 'its frame stands on no page' if off else 'it is overset, laid out nowhere'))
