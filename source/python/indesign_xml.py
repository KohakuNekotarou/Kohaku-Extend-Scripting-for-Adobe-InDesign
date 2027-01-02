"""indesign.update_xml(): new XML data brought into a document that was made from XML - only what differs, so that what was changed by
hand stays.

The document's own XML, the new data and (when given) the data the document was made from are read in ONE form: each is what InDesign's XML
export writes of it - the data files imported first into a document of their own, through the style sheet the document's import uses. What an
import adds, resolves or drops is so the same on every side, and what is left between them is a difference.

The first half of this file is Python alone (trees, matching, decisions) and can be run without InDesign;
the second half reads and writes the document.
"""

import collections
import difflib
import os
import re
import tempfile
import unicodedata
import urllib.parse
import xml.parsers.expat

MARK = chr(0xFEFF)              # where a tag begins or ends in a story's text (and other markers of InDesign's)
ANCHOR = chr(0xFFFC)            # an anchored object
TABLE = chr(0x16)               # a table
PARAGRAPH = chr(0x2029)         # the export's paragraph return
LINE = chr(0x2028)              # the export's forced line break
PICTURES = {'.jpg', '.jpeg', '.png', '.tif', '.tiff', '.psd', '.ai', '.eps', '.pdf', '.gif', '.bmp', '.svg', '.webp', '.heic', '.jp2', '.indd',
            '.idms', '.wmf', '.emf', '.pct', '.dcs'}
ROWS, ROW = '#rows', '#row'       # a table's rows, which XML has no elements for: its cells stand one after another
MOST = 40                       # the lines of one kind the answer shows
OTHERS = 12                     # of its kind are read, to know what an element has that the rest do not


class Node:
    """An element: texts[0], kids[0], texts[1], kids[1] ... texts[-1] is its content in order."""
    __slots__ = ('tag', 'attrs', 'texts', 'kids')

    def __init__(self, tag, attrs=None):
        self.tag = tag
        self.attrs = dict(attrs or {})
        self.texts = ['']
        self.kids = []

    def words(self):
        out = [self.texts[0]]
        for kid, text in zip(self.kids, self.texts[1:]):
            out.append(kid.words())
            out.append(text)
        return ''.join(out)

    def walk(self):
        yield self
        for kid in self.kids:
            yield from kid.walk()


def parse(text):
    """The tree of an exported file's text. Comments and processing instructions are left out; names stay as they are written (aid:pstyle)."""
    text = re.sub('[' + chr(0) + '-' + chr(8) + chr(11) + chr(12) + chr(14) + '-' + chr(31) + ']', '', text.lstrip(MARK))
    top = Node('')
    stack = [top]
    parser = xml.parsers.expat.ParserCreate('utf-8')
    parser.buffer_text = True

    def start(tag, attrs):
        node = Node(tag, attrs)
        stack[-1].kids.append(node)
        stack[-1].texts.append('')
        stack.append(node)

    def data(words):
        stack[-1].texts[-1] += words

    parser.StartElementHandler = start
    parser.EndElementHandler = lambda tag: stack.pop()
    parser.CharacterDataHandler = data
    parser.Parse(re.sub(r'^<\?xml[^>]*\?>', '', text).encode('utf-8'), True)
    return top.kids[0]


def plain(text):
    return ' '.join(text.replace(MARK, '').split())


def tokens(text):
    return re.findall(r'[A-Za-z0-9' + chr(0xC0) + '-' + chr(0x24F) + r']+|\s|.', text, re.S)


def short(text, most=60):
    text = plain(text)
    return text if len(text) <= most else text[:most - 3] + '...'


# ---- which element is which ------------------------------------------------------------------------------------------------------------

def value_of(node, name):
    """A key's value: an attribute, or the words of a child of that name."""
    if name in node.attrs:
        return node.attrs[name]
    for kid in node.kids:
        if kid.tag == name:
            return plain(kid.words()) or None
    return None


def key_for(one, other, asked=None):
    """The name that tells elements of one tag apart on both sides, or None: match them by their order and their words."""
    if asked:
        for side in (one, other):
            values = [value_of(node, asked) for node in side]
            twice = [value for value, many in collections.Counter(v for v in values if v is not None).items() if many > 1]
            if twice:
                raise ValueError("update_xml(): key=%r stands on more than one <%s>: %s" % (asked, side[0].tag, ', '.join(map(repr, twice[:5]))))
        if any(value_of(node, asked) is not None for node in one) and any(value_of(node, asked) is not None for node in other):
            return asked
        return None
    names = set(one[0].attrs)
    for node in one[1:] + other:
        names &= set(node.attrs)
    best = None
    for name in names:
        if name == 'href' or name.startswith(('xmlns', 'aid')):
            continue
        a, b = [node.attrs[name] for node in one], [node.attrs[name] for node in other]
        if len(set(a)) != len(a) or len(set(b)) != len(b):
            continue
        named = name in ('id', 'xml:id')
        common = len(set(a) & set(b))
        if not named and (common * 2 < min(len(a), len(b)) or max(len(a), len(b)) == 1):
            continue
        rank = (named, common)
        if best is None or rank > best[0]:
            best = (rank, name)
    return best[1] if best else None


def signature(node):
    return (plain(node.words()), tuple(sorted((k, v) for k, v in node.attrs.items() if k != 'href')))


def alike(a, b):
    a, b = plain(a.words()), plain(b.words())
    if a == b:
        return 1.0
    return difflib.SequenceMatcher(None, tokens(a), tokens(b), autojunk=False).ratio()


def match(one, other, asked=None, keys=None):
    """{index in other: index in one} for the elements that are the same one."""
    pairs = {}
    tags = {}
    for side, nodes in enumerate((one, other)):
        for i, node in enumerate(nodes):
            tags.setdefault(node.tag, ([], []))[side].append(i)
    for tag, (a, b) in tags.items():
        if not a or not b:
            continue
        key = key_for([one[i] for i in a], [other[j] for j in b], asked)
        if key:
            if keys is not None:
                keys[tag] = key
            where = {value_of(one[i], key): i for i in a}
            for j in b:
                value = value_of(other[j], key)
                if value is not None and value in where:
                    pairs[j] = where[value]
            continue
        if len(a) == len(b) == 1:
            pairs[b[0]] = a[0]
            continue
        found = difflib.SequenceMatcher(None, [signature(one[i]) for i in a], [signature(other[j]) for j in b], autojunk=False)
        for kind, a1, a2, b1, b2 in found.get_opcodes():
            if kind == 'equal':
                pairs.update(zip(b[b1:b2], a[a1:a2]))
            elif kind == 'replace':
                pairs.update(nearest([(i, one[i]) for i in a[a1:a2]], [(j, other[j]) for j in b[b1:b2]]))
    return pairs


def nearest(one, other):
    """The pairs of two short runs that are most alike, their order kept."""
    if len(one) == len(other) or len(one) * len(other) > 2500:
        return {j: i for (i, _), (j, _) in zip(one, other)}
    n, m = len(one), len(other)
    score = [[0.0] * (m + 1) for _ in range(n + 1)]
    ratio = [[alike(a, b) for _, b in other] for _, a in one]
    for x in range(n - 1, -1, -1):
        for y in range(m - 1, -1, -1):
            score[x][y] = max(score[x + 1][y], score[x][y + 1], score[x + 1][y + 1] + ratio[x][y] if ratio[x][y] > 0.3 else 0)
    pairs, x, y = {}, 0, 0
    while x < n and y < m:
        if ratio[x][y] > 0.3 and score[x][y] == score[x + 1][y + 1] + ratio[x][y]:
            pairs[other[y][0]] = one[x][0]
            x, y = x + 1, y + 1
        elif score[x][y] == score[x + 1][y]:
            x += 1
        else:
            y += 1
    return pairs


def rising(numbers):
    """The longest run of numbers that only rises: what stays where it is while the others move."""
    if not numbers:
        return set()
    best, back = [1] * len(numbers), [-1] * len(numbers)
    for i in range(len(numbers)):
        for j in range(i):
            if numbers[j] < numbers[i] and best[j] + 1 > best[i]:
                best[i], back[i] = best[j] + 1, j
    i = max(range(len(numbers)), key=best.__getitem__)
    out = set()
    while i >= 0:
        out.add(numbers[i])
        i = back[i]
    return out


# ---- words -----------------------------------------------------------------------------------------------------------------------------

def edits(old, new, strict=True):
    """[(from, to, words)] that make new of old - whole words, so that what is formatted beside them stays. Not strict: a break or a space
    where the other side has any white space is no difference."""
    a, b = tokens(old), tokens(new)
    same = (lambda t: t) if strict else (lambda t: ' ' if t.isspace() else t)
    where = [0]
    for token in a:
        where.append(where[-1] + len(token))
    out = []
    for kind, a1, a2, b1, b2 in difflib.SequenceMatcher(None, [same(t) for t in a], [same(t) for t in b], autojunk=False).get_opcodes():
        if kind == 'equal':
            continue
        words = ''.join(b[b1:b2])
        if not strict and not words.strip() and not ''.join(a[a1:a2]).strip():
            continue
        out.append((where[a1], where[a2], words))
    return out


def edited(text, changes):
    for start, end, words in sorted(changes, reverse=True):
        text = text[:start] + words + text[end:]
    return text


def merged(doc, old, new):
    """doc with what changed from old to new, or None when the words that changed do not stand in doc as they were."""
    d, o, n = tokens(doc), tokens(old), tokens(new)
    same = lambda t: ' ' if t.isspace() else t
    at = {}
    for i, j, size in difflib.SequenceMatcher(None, [same(t) for t in o], [same(t) for t in d], autojunk=False).get_matching_blocks():
        for k in range(size):
            at[i + k] = j + k
    where = [0]
    for token in d:
        where.append(where[-1] + len(token))
    out = []
    for kind, o1, o2, n1, n2 in difflib.SequenceMatcher(None, [same(t) for t in o], [same(t) for t in n], autojunk=False).get_opcodes():
        if kind == 'equal':
            continue
        if o1 == o2:
            if o1 in at and (o1 == 0 or at.get(o1 - 1) == at[o1] - 1):
                j = at[o1]
            elif o1 - 1 in at:
                j = at[o1 - 1] + 1
            else:
                return None
            out.append((where[j], where[j], ''.join(n[n1:n2])))
            continue
        places = [at.get(k) for k in range(o1, o2)]
        if None in places or places != list(range(places[0], places[0] + len(places))):
            return None
        out.append((where[places[0]], where[places[-1] + 1], ''.join(n[n1:n2])))
    return edited(doc, out)


# ---- pictures --------------------------------------------------------------------------------------------------------------------------

PLACED = re.compile(r'(?i)^file:///[a-z]:')

def picture_path(href, base):
    """The file an href names, or None when it names no picture of this PC."""
    if not href:
        return None
    text = urllib.parse.unquote(href)
    found = re.match(r'(?i)^([a-z][a-z0-9+.-]+):(.*)$', text)
    if found:
        if found.group(1).lower() != 'file':
            return None
        text = found.group(2)
        if re.match(r'^/{0,3}[A-Za-z]:', text):
            text = text.lstrip('/')
        elif text.startswith('//localhost/'):
            text = text[12:]
        else:
            text = text.lstrip('/')
    if os.path.splitext(text)[1].lower() not in PICTURES:
        return None
    return os.path.normpath(os.path.join(base, text))


def same_picture(one, other):
    if one is None or other is None:
        return one == other
    if os.path.normcase(one) == os.path.normcase(other):
        return True
    if os.path.basename(one).lower() != os.path.basename(other).lower():
        return False
    if not os.path.exists(one) or not os.path.exists(other):
        return os.path.exists(one) == os.path.exists(other)
    if os.path.getsize(one) != os.path.getsize(other):
        return False
    with open(one, 'rb') as a, open(other, 'rb') as b:
        return a.read() == b.read()


# ---- what is to be done ----------------------------------------------------------------------------------------------------------------

class Plan:
    """What makes one element of the document the data's: attrs [(name, was, will be)], final [('keep', i, j, Plan) | ('add', j, Node) |
    ('hand', i)] its children in their order to come, gone [i], moved {i}, gaps the text before, between and after them (None: as it is).
    rows: of a table, the same entries by the row (the cells of them are what final has), or None."""
    __slots__ = ('doc', 'new', 'attrs', 'final', 'gone', 'moved', 'gaps', 'picture', 'label', 'rows')

    def __init__(self, doc, new, label):
        self.doc, self.new, self.label = doc, new, label
        self.attrs, self.final, self.gone, self.moved, self.gaps, self.picture, self.rows = [], [], [], set(), [], None, None

    def structure(self):
        return bool(self.gone or self.moved or any(entry[0] == 'add' for entry in self.final))

    def own(self):
        return bool(self.attrs or self.picture or self.structure() or any(gap is not None for gap in self.gaps))

    def __bool__(self):
        return self.own() or any(entry[0] == 'keep' and entry[3] for entry in self.final)


class Compare:
    """The decisions, all of them: what the answer lists is what is done."""

    def __init__(self, doc, new, old=None, key=None, doc_base='', new_base='', old_base=''):
        self.asked = key
        self.keys = {}
        self.bases = doc_base, new_base, old_base
        self.said = collections.OrderedDict((name, []) for name in ('new', 'gone', 'changed', 'moved', 'conflicts', 'kept', 'missing', 'not_done'))
        self.unused = collections.Counter()
        self.pairs_in_doc = {(node.tag, kid.tag) for node in doc.walk() for kid in node.kids}
        self.tags_in_doc = {node.tag for node in doc.walk()}
        self.has_old = old is not None
        self.fresh = False          # deciding for a copy of a neighbour: what it holds of the neighbour's goes
        self.breaks = 0
        self._learn(doc, new, old)
        self.root = self.plan(doc, new, old, '')

    # -- what the layout adds to the data, learned from what is the same on both sides

    def _learn(self, doc, new, old):
        equal = total = 0
        around = collections.defaultdict(collections.Counter)
        stands = collections.defaultdict(list)
        after = collections.defaultdict(collections.Counter)
        for node in doc.walk():
            for i, kid in enumerate(node.kids[:-1]):
                if not node.texts[i + 1].strip():
                    after[node.tag, kid.tag][node.texts[i + 1]] += 1
        todo = [(doc, old if old is not None else new)]
        while todo:
            d, n = todo.pop()
            pairs = match(d.kids, n.kids, self.asked)
            todo.extend((d.kids[i], n.kids[j]) for j, i in pairs.items())
            if [kid.tag for kid in d.kids] != [kid.tag for kid in n.kids]:
                continue
            for at, (a, b) in enumerate(zip(d.texts, n.texts)):
                if not a.strip() and not b.strip():
                    if a or b:
                        total += 1
                        equal += a == b
                    continue
                stands[d.tag, at].append(a)
                if plain(a) != plain(b) and b.strip() in a:
                    start = a.index(b.strip()) if b.strip() else len(a)
                    first, last = a[:start], a[start + len(b.strip()):]
                    if tokens(first) + tokens(b.strip()) + tokens(last) == tokens(a):
                        around[d.tag, at][first, last] += 1
        self.strict = equal * 2 >= total        # the breaks between the tags are the data's, not the layout's
        self.around = {}
        for place, found in around.items():
            (first, last), many = found.most_common(1)[0]
            # Told by most of them - or by one, where every other stands in the same words, and those are more than figures.
            said = [text for text in stands[place] if text.startswith(first) and text.endswith(last) and len(text) >= len(first) + len(last)]
            if many > 1 and many * 2 >= len(stands[place]) or len(said) == len(stands[place]) > 1 and re.search(r'[^\W\d_]|[^\w\s.,]', first + last):
                self.around[place] = first, last
        self.between = {place: found.most_common(1)[0][0] for place, found in after.items()}

    # -- names

    def name(self, node, above, among=None):
        if node.tag == ROW:
            return '%s row "%s"' % (above, short(node.words(), 40))
        key = self.keys.get(node.tag)
        value = value_of(node, key) if key else None
        if value is not None:
            words = plain(node.kids[0].words() if node.kids else node.words())
            return '%s %s%s' % (node.tag, value, ' "%s"' % short(words, 40) if words and words != value else '')
        text = node.tag
        if among is not None and among > 1:
            words = short(node.words(), 40)
            text += ' "%s"' % words if words else ''
        return (above + ' > ' if above else '') + text

    # -- the decisions

    def words(self, d, n, o, place, label):
        """The words that are to stand where d stands, or None: d stays."""
        same = (lambda a, b: a == b) if self.strict else (lambda a, b: plain(a) == plain(b))
        if same(d, n):
            return None
        if not d.strip() and not n.strip():
            if not self.strict or (o is not None and o == n):
                return None
            self.breaks += 1
            return n
        if o is not None:
            if plain(o) == plain(n):
                if plain(d) != plain(n):
                    self.said['kept'].append('%s: "%s" (the data says "%s", as before)' % (label, short(d), short(n)))
                return None
            if plain(o) == plain(d):
                target = edited(d, edits(d, n, self.strict))
            else:
                target = merged(d, o, n)
                if target is None or merged(d, n, o) is not None:
                    if plain(d) == plain(n):
                        pass
                    elif merged(d, n, o) is not None:       # what the data changed stands there already, with the document's own beside it
                        self.said['kept'].append('%s: "%s" (the data says "%s")' % (label, short(d), short(n)))
                    else:
                        self.said['conflicts'].append('%s: the document says "%s", the data said "%s" and says "%s" now'
                                                      % (label, short(d), short(o), short(n)))
                    return None
        else:
            before, behind = self.around.get(place, ('', ''))
            if (before or behind) and d.startswith(before) and d.endswith(behind) and len(d) >= len(before) + len(behind):
                inner = d[len(before):len(d) - len(behind)]
                if plain(inner) == plain(n):
                    return None
                target = before + edited(inner, edits(inner, n.strip(), self.strict)) + behind
            else:
                target = edited(d, edits(d, n, self.strict))
        if target == d:
            return None
        self.said['changed'].append('%s: "%s" -> "%s"' % (label, short(d), short(target)))
        return target

    def attributes(self, plan, d, n, o):
        for name in list(n.attrs) + [name for name in d.attrs if name not in n.attrs]:
            was, now = d.attrs.get(name), n.attrs.get(name)
            if was == now and name != 'href' or name.startswith('xmlns'):
                continue
            if name.startswith('aid') and 'aid:table' in d.attrs:
                continue            # the layout's: how many rows there are, a column's width, a header row
            if name == 'href':
                here, there = picture_path(was, self.bases[0]), picture_path(now, self.bases[1])
                if here is not None or there is not None:
                    self.picture(plan, d, n, o, here, there)
                    continue
                if was == now:
                    continue
            before = o.attrs.get(name) if o is not None else None
            if o is not None and before == now:
                self.said['kept'].append('%s @%s: %s (the data says %s, as before)' % (plan.label, name, was, now))
                continue
            if o is not None and was is not None and before != was:
                self.said['conflicts'].append('%s @%s: the document says %s, the data said %s and says %s now' % (plan.label, name, was, before, now))
                continue
            plan.attrs.append((name, was, now))
            self.said['changed'].append('%s @%s: %s -> %s' % (plan.label, name, 'none' if was is None else was, 'none' if now is None else now))

    def picture(self, plan, d, n, o, here, there):
        if there is None:
            self.said['not_done'].append('%s: the data names no picture now, the document shows %s' % (plan.label, os.path.basename(here)))
            return
        shown = PLACED.match(d.attrs.get('href', '') or '') is not None     # (Work.read)
        if o is not None and shown and same_picture(picture_path(o.attrs.get('href'), self.bases[2]), there):
            if not same_picture(here, there):
                self.said['kept'].append('%s: %s (the data says %s, as before)' % (plan.label, os.path.basename(here), os.path.basename(there)))
            return
        if not os.path.exists(there):
            self.said['missing'].append('%s: %s' % (plan.label, there))
            if self.fresh:
                plan.picture = None, shown
            return
        if shown and same_picture(here, there):
            return
        plan.picture = there, shown
        self.said['changed'].append('%s: picture %s -> %s' % (plan.label, os.path.basename(here) if here and shown else 'none', os.path.basename(there)))

    def plan(self, d, n, o, above, label=None):
        plan = Plan(d, n, label if label is not None else self.name(n, above))
        if d.tag == ROW:
            return self.cells(plan, d, n, o)
        rows = d.tag == ROWS
        if not rows:
            self.attributes(plan, d, n, o)
        if d.attrs.get('aid:table') == 'table' or n.attrs.get('aid:table') == 'table':
            return self.table(plan, d, n, o)
        asked, keys = (None, None) if rows else (self.asked, self.keys)
        pairs = match(d.kids, n.kids, asked, keys)
        old_of_new = match(o.kids, n.kids, asked) if o is not None else {}
        old_of_doc = match(o.kids, d.kids, asked) if o is not None else {}
        tags = collections.Counter(kid.tag for kid in n.kids)
        above = plan.label if above or self.keys.get(n.tag) else ''
        skipped = set()
        entries = {}
        for j, kid in enumerate(n.kids):
            if j in pairs:
                i = pairs[j]
                k = old_of_new.get(j)
                name = self.name(kid, above, tags[kid.tag])
                entries[j] = ('keep', i, j, self.plan(d.kids[i], kid, o.kids[k] if k is not None else None, above or ' ', name))
            elif j in old_of_new:
                skipped.add(j)
                self.said['kept'].append('%s: stays out (it stands in the data, as before, and not in the document)' % self.name(kid, above, 2))
            elif not rows and (d.tag, kid.tag) not in self.pairs_in_doc and (len(self.tags_in_doc) > 1 and d.kids):
                skipped.add(j)
                self.unused['<%s> in <%s>' % (kid.tag, d.tag)] += 1
            else:
                entries[j] = ('add', j, kid)
        # The order: the data's - the document's own, when only the document changed it.
        kept = [j for j in sorted(entries) if entries[j][0] == 'keep']
        by_hand = False
        if o is not None:
            olds = [old_of_new[j] for j in kept if j in old_of_new]
            by_hand = olds == sorted(olds) and [pairs[j] for j in kept] != sorted(pairs[j] for j in kept)
            if rows and not by_hand:
                # A row that moves is made anew (Work.table): one with words changed by hand stays, and so the order does.
                stay = rising([pairs[j] for j in kept])
                by_hand = any(pairs[j] not in stay and (j not in old_of_new or plain(d.kids[pairs[j]].words()) != plain(o.kids[old_of_new[j]].words()))
                              for j in kept)
        if by_hand:
            self.said['kept'].append('%s: the order of its %s' % (plan.label, 'rows' if rows else 'elements'))
            kept.sort(key=pairs.get)
        else:
            stay = rising([pairs[j] for j in kept])
            plan.moved = {pairs[j] for j in kept if pairs[j] not in stay}
            for j in kept:
                if pairs[j] in plan.moved:
                    self.said['moved'].append(self.name(n.kids[j], above, tags[n.kids[j].tag]))
        final = [entries[j] for j in kept]
        for j in sorted(entries):
            if entries[j][0] == 'add':
                before = [k for k in entries if k < j]
                at = final.index(entries[max(before)]) + 1 if before else 0
                final.insert(at, entries[j])
                name = self.name(n.kids[j], above, 2)
                shows = picture_path(n.kids[j].attrs.get('href'), self.bases[1])
                self.said['new'].append(name + (': the picture %s' % os.path.basename(shows) if shows else ''))
                for node in n.kids[j].walk():
                    shows = picture_path(node.attrs.get('href'), self.bases[1])
                    if shows and not os.path.exists(shows):
                        self.said['missing'].append('%s: %s' % (name, shows))
        taken = set(pairs.values())
        for i, kid in enumerate(d.kids):
            if i in taken:
                continue
            if o is not None and i not in old_of_doc:
                before = [entry for entry in final if entry[0] != 'add' and entry[1] < i]
                at = final.index(max(before, key=lambda entry: entry[1])) + 1 if before else 0
                final.insert(at, ('hand', i))
                self.said['kept'].append('%s: added by hand' % self.name(kid, above, 2))
            else:
                plan.gone.append(i)
                self.said['gone'].append(self.name(kid, above, 2) + (' (the document had changed it: "%s")' % short(kid.words())
                                         if o is not None and i in old_of_doc and plain(o.kids[old_of_doc[i]].words()) != plain(kid.words()) else ''))
        plan.final = final
        if not rows:
            self.gaps(plan, d, n, o, skipped, old_of_new, by_hand)
        return plan

    def gaps(self, plan, d, n, o, skipped, old_of_new, by_hand):
        """The text at each place between the children to come."""
        final = plan.final
        leaf = not d.kids and not n.kids
        for at in range(len(final) + 1):
            left = final[at - 1] if at else None
            right = final[at] if at < len(final) else None
            there = self.gap(n, left and self.where(left, 1), right and self.where(right, 1), skipped) if not by_hand else None
            here = self.gap(d, left and self.where(left, 0), right and self.where(right, 0), set(plan.gone))
            before = None
            if o is not None:
                a, b = (left and self.old(left, old_of_new)), (right and self.old(right, old_of_new))
                if a != -1 and b != -1:
                    before = self.gap(o, a, b, set())
            target = None
            if there is None and here is None:
                target = None
            elif here is None:                      # a new neighbour, or one that moved here
                target = there if (self.strict or there and there.strip()) else self.break_between(d, left, right, n)
            elif there is not None:
                pure = here
                if plan.gone and not here.strip() and not there.strip() and not self.strict:
                    target = self.after_removal(plan, d, left, right, here)
                else:
                    target = self.words(pure, there, before, (d.tag, at), plan.label if leaf or len(final) == 0 else plan.label + ' (its own text)')
            plan.gaps.append(target)

    @staticmethod
    def where(entry, side):
        """An entry's index in the document (0) or in the data (1); -1: it is not there."""
        if entry[0] == 'keep':
            return entry[1 + side]
        if entry[0] == 'add':
            return entry[1] if side else -1
        return -1 if side else entry[1]

    @staticmethod
    def old(entry, old_of_new):
        return old_of_new.get(entry[2], -1) if entry[0] == 'keep' else -1

    @staticmethod
    def gap(node, a, b, but):
        """The text between children a and b (None: the element's edge), when nothing stands between them but the ones in but."""
        if a == -1 or b == -1:
            return None
        first = 0 if a is None else a + 1
        last = len(node.kids) if b is None else b
        if last < first or any(i not in but for i in range(first, last)):
            return None
        return ''.join(node.texts[first:last + 1])

    def break_between(self, d, left, right, n):
        if left is None or right is None:
            edge = d.texts[0 if left is None else -1]
            return edge if not edge.strip() else ''
        tag = (n if left[0] != 'hand' else d).kids[self.where(left, 1 if left[0] != 'hand' else 0)].tag
        return self.between.get((d.tag, tag), '')

    @staticmethod
    def after_removal(plan, d, left, right, here):
        """What stays of the breaks about an element that goes: the one before it - the one behind it when it was the last."""
        first = 0 if left is None else left[1] + 1
        last = len(d.kids) if right is None else right[1]
        if first == last:
            return None
        target = d.texts[last] if right is None else d.texts[first]
        return target if target != here else None

    def cells(self, plan, d, n, o):
        """Cells that stand for each other by their places."""
        for i, (a, b) in enumerate(zip(d.kids, n.kids)):
            k = o.kids[i] if o is not None and len(o.kids) == len(n.kids) else None
            plan.final.append(('keep', i, i, self.plan(a, b, k, plan.label, '%s cell %d' % (plan.label, i + 1))))
        plan.gaps = [None] * (len(plan.final) + 1)
        return plan

    @staticmethod
    def rows(table):
        """A table as rows with cells in them, the words of the first cell their key; None: a cell reaches over more than one row or column."""
        wide = table.attrs.get('aid:tcols', '')
        wide = int(wide) if wide.isdigit() else 0
        if not wide or len(table.kids) % wide or any(kid.attrs.get(name, '1') != '1' for kid in table.kids for name in ('aid:crows', 'aid:ccols')):
            return None
        out = Node(ROWS)
        for at in range(0, len(table.kids), wide):
            row = Node(ROW, {'#': plain(table.kids[at].words())})
            row.kids = table.kids[at:at + wide]
            row.texts = [''] + [' '] * (wide - 1) + ['']
            out.kids.append(row)
            out.texts.append('')
        return out

    def table(self, plan, d, n, o):
        same = d.attrs.get('aid:tcols') == n.attrs.get('aid:tcols')
        here, there = (self.rows(d), self.rows(n)) if same else (None, None)
        if here is None or there is None or not here.kids or not there.kids:
            if same and len(d.kids) == len(n.kids):
                return self.cells(plan, d, n, o)
            self.said['not_done'].append('%s: the table has %s column(s) and %d cell(s), the data %s and %d - its columns, and the rows of a table with '
                                         'merged cells, are not added or taken out here; make them the data\'s and call again'
                                         % (plan.label, d.attrs.get('aid:tcols'), len(d.kids), n.attrs.get('aid:tcols'), len(n.kids)))
            plan.attrs = []
            plan.final = [('keep', i, i, Plan(kid, kid, '')) for i, kid in enumerate(d.kids)]
            plan.gaps = [None] * (len(plan.final) + 1)
            return plan
        before = self.rows(o) if o is not None and o.attrs.get('aid:tcols') == d.attrs.get('aid:tcols') else None
        found = self.plan(here, there, before, ' ', plan.label)
        wide = len(here.kids[0].kids)
        plan.rows = [('add', entry[2], there.kids[entry[2]]) if entry[0] == 'keep' and entry[1] in found.moved else entry for entry in found.final]
        for entry in plan.rows:
            for k in range(wide):
                if entry[0] == 'keep':
                    plan.final.append(('keep', entry[1] * wide + k, entry[2] * wide + k, entry[3].final[k][3]))
                elif entry[0] == 'add':
                    plan.final.append(('add', entry[1] * wide + k, entry[2].kids[k]))
                else:
                    plan.final.append(('hand', entry[1] * wide + k))
        plan.gone = [i * wide + k for i in sorted(set(found.gone) | found.moved) for k in range(wide)]
        plan.gaps = [None] * (len(plan.final) + 1)
        return plan


# ---- a story's text --------------------------------------------------------------------------------------------------------------------

class Lost(Exception):
    """The document is not what its export said: what was begun is taken back."""


LOST = 'the words of <%s> stand in the document otherwise than in its XML'


def to_story(text):
    return text.replace(PARAGRAPH, '\r').replace(LINE, '\n')


def spans(text, node, at=0):
    """Where each piece of node's own text stands in an element's text as the DOM gives it: a list, for each piece, of the place of each of
    its characters and of its end. And where the element ends."""
    out = []
    for i, piece in enumerate(node.texts):
        places = []
        for wanted in to_story(piece):
            while at < len(text) and text[at] != wanted:
                if text[at] not in (MARK, ANCHOR) and unicodedata.category(text[at])[0] != 'C':
                    raise Lost(LOST % node.tag)
                at += 1
            if at >= len(text):
                raise Lost(LOST % node.tag)
            places.append(at)
            at += 1
        places.append(at)
        out.append(places)
        if i < len(node.kids):
            kid = node.kids[i]
            if at < len(text) and text[at] == ANCHOR:
                at += 1
            elif kid.attrs.get('aid:table') == 'table':
                while at < len(text) and text[at] in (MARK, TABLE):
                    at += 1
            elif at < len(text) and text[at] == MARK:
                _, at = spans(text, kid, at + 1)
                if at >= len(text) or text[at] != MARK:
                    raise Lost(LOST % kid.tag)
                at += 1
            else:
                raise Lost(LOST % kid.tag)
    return out, at


def together(places):
    """[(first, last)] of places that stand one after another. What stands between two such runs is a footnote's mark, an index entry or an
    object in the text that has no tag - the export leaves them out without a word, so nothing would say that they went with the words."""
    runs = []
    for place in places:
        if runs and runs[-1][1] == place - 1:
            runs[-1][1] = place
        else:
            runs.append([place, place])
    return [tuple(run) for run in runs]


# ---- the document ----------------------------------------------------------------------------------------------------------------------

KINDS = (('new', 'NEW'), ('gone', 'GONE'), ('changed', 'CHANGED'), ('moved', 'MOVED'), ('missing', '[!] PICTURE FILE NOT FOUND'),
         ('conflicts', '[!] CHANGED IN THE DOCUMENT AND IN THE DATA - the document\'s stays, decide'), ('formatted', '[i] HAD FORMATTING OF ITS OWN (a person\'s or a script\'s), and changed or taken out - look at it'),
         ('not_done', '[!] NOT DONE'), ('left', '[!] LEFT TO YOU'), ('kept', 'KEPT AS CHANGED BY HAND'))


class Update:
    """What update_xml() found, and did when apply=True. new, gone, changed, moved, missing, conflicts, formatted, not_done, left and kept are lists of
    lines; applied says whether the document was changed. Its text is all of them."""

    def __init__(self, about, said, notes):
        self.about, self.notes, self.applied = about, notes, False
        for name, _ in KINDS:
            setattr(self, name, list(said.get(name, ())))

    def __bool__(self):
        return any(getattr(self, name) for name in ('new', 'gone', 'changed', 'moved'))

    def __repr__(self):
        lines = [self.about]
        for name, head in KINDS:
            found = getattr(self, name)
            if found:
                lines.append('%s (%d):' % (head, len(found)))
                lines.extend('  ' + line for line in found[:MOST])
                if len(found) > MOST:
                    lines.append('  ... and %d more: .%s' % (len(found) - MOST, name))
        if not self:
            lines.append('Nothing in the data differs from the document.')
        lines.extend(self.notes)
        return '\n'.join(lines)

    __str__ = __repr__


class _With:
    """Settings of an object for the length of a block: only those that differ are written, and put back."""

    def __init__(self, target, **wanted):
        self.target, self.wanted, self.was = target, wanted, []

    def __enter__(self):
        for name, value in self.wanted.items():
            was = getattr(self.target, name)
            if was != value:
                setattr(self.target, name, value)
                self.was.append((name, was))
        return self

    def __exit__(self, *_):
        for name, was in reversed(self.was):
            setattr(self.target, name, was)
        return False


class Work:
    """One call's work: the document's element the data is about, and what writes to it."""

    def __init__(self, indesign, document, folder):
        self.ind, self.document, self.folder = indesign, document, folder
        self.file = os.path.join(folder, 'now.xml')
        self.known, self.places, self.stood, self.usual, self.styles, self.count = {}, {}, {}, {}, [], 0

    def _exports(self, document):
        ind = self.ind
        return _With(document.xmlExportPreferences, allowTransform=False, viewAfterExport=False, exportFromSelected=False, characterReferences=False,
                     excludeDtd=True, exportUntaggedTablesFormat=ind.XMLExportUntaggedTablesFormat.NONE, fileEncoding=ind.XMLFileEncoding.UTF8,
                     copyOriginalImages=False, copyOptimizedImages=False, copyFormattedImages=False)

    def export(self, element):
        element.exportFile(self.ind.ExportFormat.XML, self.file)
        with open(self.file, encoding='utf-8-sig') as file:
            return parse(file.read())

    @staticmethod
    def graphic(element):
        """The picture an element shows - its content itself, or what the frame that is its content holds. None: it shows none."""
        content = element.xmlContent
        if type(content).__name__ in ('Rectangle', 'Oval', 'Polygon'):
            content = content.graphics[0] if len(content.graphics) else None
        return content if hasattr(content, 'itemLink') and content.itemLink is not None else None

    def read(self, element):
        """The document's element as its export says it, each picture by the file it shows: a placed picture is exported by its full path only as
        long as nobody writes its href - a relative one set on it is exported as it stands."""
        asks = lambda node: picture_path(node.attrs.get('href'), '') is not None and not PLACED.match(node.attrs['href'])

        def look(node, element):
            if asks(node):
                shown = self.graphic(element)
                if shown is not None:
                    node.attrs['href'] = 'file:///' + urllib.parse.quote(shown.itemLink.filePath.replace('\\', '/'), safe='/:')
            if any(asks(one) for kid in node.kids for one in kid.walk()):
                for kid, one in zip(node.kids, self.children(element, node)):
                    look(kid, one)

        node = self.export(element)
        look(node, element)
        return node

    def imported(self, path, sheet):
        """The data as an import of it into this document reads it."""
        app, ind = self.ind.app, self.ind
        ours = self.document.xmlImportPreferences
        other = app.documents.add(False)
        try:
            theirs = other.xmlImportPreferences
            for name in ('ignoreWhitespace', 'importCALSTables', 'importTextIntoTables'):
                setattr(theirs, name, getattr(ours, name))
            theirs.importStyle = ind.XMLImportStyles.MERGE_IMPORT
            theirs.allowTransform = bool(sheet)
            if sheet:
                theirs.transformFilename = sheet
                if ours.transformParameters:
                    theirs.transformParameters = ours.transformParameters
            with _With(app.scriptPreferences, userInteractionLevel=ind.UserInteractionLevels.NEVER_INTERACT):
                other.importXML(str(path))
            with self._exports(other):
                return self.export(other.xmlElements[0])
        finally:
            other.close(ind.SaveOptions.NO)

    # -- looking before anything is changed

    def children(self, element, node):
        kids = list(element.xmlElements)
        if len(kids) != len(node.kids):
            raise Lost('<%s> holds %d elements and its export %d' % (node.tag, len(kids), len(node.kids)))
        return kids

    def neighbours(self, plan, root):
        """The elements of the document a new one can be a copy of, by their parent's name and their own - found before anything changes."""
        wanted = set()

        def ask(plan):
            for entry in plan.final:
                if entry[0] == 'keep':
                    if entry[3].picture and not entry[3].picture[1]:
                        wanted.add((plan.new.tag, entry[3].new.tag))
                    ask(entry[3])
                elif entry[0] == 'add':
                    wanted.add((plan.new.tag, entry[2].tag))
                    for node in entry[2].walk():
                        wanted.update((node.tag, kid.tag) for kid in node.kids)

        def find(node, element):
            here = [kid for kid in node.kids if (node.tag, kid.tag) in wanted]
            below = [kid for kid in node.kids if kid.kids]
            if not here and not below:
                return
            for kid, one in zip(node.kids, self.children(element, node)):
                if (node.tag, kid.tag) in wanted:
                    self.known.setdefault((node.tag, kid.tag), []).append([kid, one])
                    self.places[id(kid)] = self.known[node.tag, kid.tag][-1]
                find(kid, one)

        ask(plan)
        if wanted:
            find(plan.doc, root)

    def by_hand(self, plan, element, found):
        """The changed and the gone that hold formatting of their own."""
        if len(found) >= MOST or self.count > 400:
            return
        text = any(gap is not None for gap in plan.gaps) and not plan.structure()
        if text:
            self.count += 1
            own = self.own_look(element)
            if own:
                found.append('%s: %s' % (plan.label, own))
        if plan.gone or any(entry[0] == 'keep' and entry[3] for entry in plan.final):
            kids = self.children(element, plan.doc)
            if plan.rows is not None:
                return self.cells_by_hand(plan, kids, found)
            for i in plan.gone:
                self.count += 1
                own = self.own_look(kids[i])
                if own:
                    found.append('%s > %s, taken out: %s' % (plan.label, short(plan.doc.kids[i].words(), 40), own))
            for entry in plan.final:
                if entry[0] == 'keep' and entry[3]:
                    self.by_hand(entry[3], kids[entry[1]], found)

    def cells_by_hand(self, plan, kids, found):
        """...in a table: a cell with a look none of those near it in its column has. A column set to the right by hand is no news of each cell."""
        wide = len(plan.final) // len(plan.rows)
        told = [(i, '%s > %s, taken out' % (plan.label, short(plan.doc.kids[i].words(), 40))) for i in plan.gone]
        told += [(entry[1], entry[3].label) for entry in plan.final if entry[0] == 'keep' and entry[3]]
        name = lambda look: look and (look[0].id, repr(sorted(look[1].items())))
        for i, label in told[:200]:
            if len(found) >= MOST:
                return
            look = self.look(kids[i])
            if look is None and self.formatted(kids[i]) or look is not None and look[1] and not any(
                    name(self.look(kids[other])) == name(look) for other in (i - wide, i + wide, i - 2 * wide, i + 2 * wide) if 0 <= other < len(kids)):
                found.append('%s: %s' % (label, self.told_look(self.set_over(kids[i]))))

    def in_frames(self, compare, plan, element, left):
        """What is about the frames where an element stands in one of its own: a new one has none, and that of one taken out stays."""
        if not plan.structure() or len(left) >= MOST:
            return
        kids = self.children(element, plan.doc)
        for i in plan.gone:
            if type(kids[i].xmlContent).__name__ == 'Story':
                left.append('%s: the frame it stands in stays, empty' % compare.name(plan.doc.kids[i], plan.label, 2))
        for entry in plan.final:
            if entry[0] == 'add':
                beside = self.neighbour(entry[2], element.markupTag.name)
                if beside is not None and type(beside[1].xmlContent).__name__ == 'Story':
                    left.append('%s: goes into the structure only - every <%s> here stands in a frame of its own: make one, frame.placeXML(element)' % (
                        compare.name(entry[2], plan.label, 2), entry[2].tag))
            elif entry[0] == 'keep' and entry[3]:
                self.in_frames(compare, entry[3], kids[entry[1]], left)

    @staticmethod
    def formatted(element):
        try:        # (its texts, not its paragraphs: those hold what stands beside it on the line, too)
            return any(text.kesOverrides for text in element.texts)
        except Exception:
            return False

    @staticmethod
    def set_over(element):
        """[(words, {property: value, in words})] - what is set over the styles in it, where there is anything to see of it."""
        try:
            runs = [(plain(str(text.contents)), look) for one in element.texts for text, look in one.kesOverrides]
        except Exception:
            return []
        return [(words, {name: short(str(getattr(value, 'name', value)), 30) for name, value in look.items()}) for words, look in runs if words]

    @staticmethod
    def told_look(runs):
        said = ['%s%s on "%s"' % (', '.join('%s %s' % one for one in list(look.items())[:3]), ', ...' if len(look) > 3 else '', short(words, 24)) for words, look in runs[:2]]
        return '; '.join(said) + (' and %d more' % (len(runs) - 2) if len(runs) > 2 else '')

    def own_look(self, element):
        """What is set over the styles in this one and not in most others of its kind, in words; '' for nothing."""
        runs = self.set_over(element)
        if not runs:
            return ''
        above = element.parent
        kind = (above.markupTag.name if type(above).__name__ == 'XMLElement' else '', element.markupTag.name)
        if kind not in self.usual:
            try:
                others = self.document.xmlElements[0].evaluateXPathExpression('//%s/%s' % kind)[:OTHERS]
            except Exception:       # (a name with a prefix)
                others = []
            has = collections.Counter(one for other in others for one in {one for _, look in self.set_over(other) for one in look.items()})
            self.usual[kind] = {one for one, times in has.items() if times * 2 > len(others)} if len(others) > 2 else set()
        own = [(words, {name: value for name, value in look.items() if (name, value) not in self.usual[kind]}) for words, look in runs]
        return self.told_look([run for run in own if run[1]])

    # -- changing

    def attribute(self, element, name, value):
        one = element.xmlAttributes.itemByName(name)
        if value is None:
            if one.isValid:
                one.remove()
        elif one.isValid:
            one.value = value
        else:
            element.xmlAttributes.add(name, value)

    def apply(self, compare, plan, element):
        """Makes the element what the plan says; answers the element (another one, when it was put in anew)."""
        if plan.picture:
            path, shown = plan.picture
            if path is None:
                return self.anew(element, None, plan.new)
            if not shown:
                return self.anew(element, self.neighbour(plan.new, element.parent.markupTag.name), plan.new, compare)
            self.relink(element, path, compare.fresh)
            href = element.xmlAttributes.itemByName('href')
            if href.isValid and not PLACED.match(href.value):
                href.value = plan.new.attrs['href']
        for name, _, now in plan.attrs:
            self.attribute(element, name, now)
        if plan.rows is not None:
            return self.table(compare, plan, element)
        ind = self.ind
        if plan.own() or plan.final:
            kids = self.children(element, plan.doc) if plan.doc.kids else []
            beside = {i: self.read_styles(kids[i]) for i in self.beside(plan)}
            self.stood.update((id(plan.doc.kids[i]), styles) for i, styles in beside.items())
            for i in sorted(plan.gone, reverse=True):
                kids[i].remove()
            before = None
            for entry in plan.final:
                if entry[0] == 'add':
                    continue
                i = entry[1]
                if i in plan.moved:
                    kids[i] = self.put(element, kids[i], before, plan, kids)
                    self.moved(plan.doc.kids[i], kids[i])
                before = kids[i]
            for entry in plan.final:
                if entry[0] == 'keep' and entry[3]:
                    kids[entry[1]] = self.apply(compare, entry[3], kids[entry[1]])
            before = None
            for at, entry in enumerate(plan.final):
                if entry[0] == 'add':
                    after = next((kids[one[1]] for one in plan.final[at + 1:] if one[0] != 'add'), None)
                    before = self.add(compare, element, entry[2], before, after, plan.gaps[at] if at < len(plan.gaps) else None)
                else:
                    before = kids[entry[1]]
            self.styles.extend((kids[i], styles) for i, styles in beside.items())
        self.write(element, plan.gaps)
        return element

    def table(self, compare, plan, element):
        """A table's rows and words. InDesign makes the elements of a new row's cells itself, and gives the row the look of the one it is put beside."""
        where, body = self.ind.LocationOptions, self.ind.RowTypes.BODY_ROW
        grid = element.xmlContent
        wide = len(plan.final) // len(plan.rows)
        stand = list(range(len(plan.doc.kids) // wide))         # the rows as they stand: one of the document's by its number, a new one by its entry
        before = None
        for entry in plan.rows:
            if entry[0] == 'add':
                at = stand.index(before) + 1 if before is not None else 0
                above, below = grid.rows[at - 1] if at else None, grid.rows[at] if at < len(stand) else None
                if above is None or above.rowType != body and below is not None and below.rowType == body:
                    grid.rows.add(where.BEFORE, below)
                else:
                    grid.rows.add(where.AFTER, above)
                before = 'new', entry[1]
                stand.insert(at, before)
            else:
                before = entry[1]
        wanted = [('new', entry[1]) if entry[0] == 'add' else entry[1] for entry in plan.rows]
        for at in range(len(stand) - 1, -1, -1):
            if stand[at] not in wanted:
                grid.rows[at].remove()
        kids = list(element.xmlElements)
        if len(kids) != len(plan.final):
            raise Lost('the table <%s> holds %d cells, not %d' % (plan.new.tag, len(kids), len(plan.final)))
        there = [at for at, entry in enumerate(plan.rows) if entry[0] != 'add' and grid.rows[at].rowType == body] if wanted != list(range(len(wanted))) else []
        for at, entry in enumerate(plan.rows):
            near = sorted(there, key=lambda other: abs(other - at))[:6] if entry[0] == 'add' else ()
            for k in range(wide):
                one = kids[at * wide + k]
                if entry[0] == 'add':
                    looks = [self.look(kids[other * wide + k]) for other in near]
                    self.build(one, entry[2].kids[k], compare)
                    self.usual_look(one, [look for look in looks if look is not None])
                elif entry[0] == 'keep' and entry[3].final[k][3]:
                    self.apply(compare, entry[3].final[k][3], one)
        return element

    @staticmethod
    def look(element):
        """A cell's paragraph style and what is set over it, where all of its words have the same; None: they differ, or there are none."""
        if not len(element.characters):
            return None
        found = [(paragraph.appliedParagraphStyle, paragraph.kesOverrides) for paragraph in element.paragraphs]
        style, runs = found[0]
        over = runs[0][1] if runs else {}
        if any(other.id != style.id or len(runs) > 1 or (runs[0][1] if runs else {}) != over for other, runs in found):
            return None
        return style, over

    def usual_look(self, element, looks):
        """A new cell has the look of the cell beside it: what was set by hand in that one alone is not the new one's."""
        if not looks or not len(element.characters):
            return
        name = lambda look: (look[0].id, repr(sorted(look[1].items())))
        many = collections.Counter(name(look) for look in looks)
        style, over = usual = max(looks, key=lambda look: (many[name(look)], -len(look[1])))
        now = self.look(element)
        if now is None or name(now) == name(usual):
            return
        for paragraph in element.paragraphs:
            paragraph.applyParagraphStyle(style, True)
            for one, value in over.items():
                setattr(paragraph, one, value)

    @staticmethod
    def beside(plan):
        """The children that stay whose paragraphs a change beside them can take in: those that move, and those next to what comes or goes."""
        out = set(plan.moved)
        for at, entry in enumerate(plan.final):
            if entry[0] == 'add' or entry[0] == 'keep' and entry[1] in plan.moved:
                out.update(one[1] for one in plan.final[max(0, at - 1):at + 2] if one[0] != 'add')
        for i in plan.gone:
            out.update((i - 1, i + 1))
        return sorted(i for i in out if 0 <= i < len(plan.doc.kids) and i not in plan.gone)

    def moved(self, node, element):
        """An element that moved is another object to InDesign, and so is all in it."""
        if id(node) in self.places:
            self.places[id(node)][1] = element
        if any(id(one) in self.places for one in node.walk()):
            for kid, one in zip(node.kids, element.xmlElements):
                self.moved(kid, one)

    def put(self, parent, one, before, plan, kids):
        where = self.ind.LocationOptions
        if before is not None:
            return one.move(where.AFTER, before)
        first = next((kids[i] for i in range(len(kids)) if i not in plan.gone and kids[i] is not one), None)
        return one.move(where.BEFORE, first) if first is not None else one

    def neighbour(self, node, above):
        """[its tree, the element] - the best one to copy for a new one: the same children, and nothing formatted by hand. None: there is none."""
        asked = collections.Counter(kid.tag for kid in node.kids)
        picture = picture_path(node.attrs.get('href'), '') is not None

        def far(pair):
            has = collections.Counter(kid.tag for kid in pair[0].kids)
            return sum(((asked - has) + (has - asked)).values()) + len(set(pair[0].attrs) ^ set(node.attrs))

        found = sorted((pair for pair in self.known.get((above, node.tag), ()) if pair[1].isValid), key=far)
        if picture:
            found = [pair for pair in found if PLACED.match(pair[0].attrs.get('href', ''))][:40]
            sizes = [self.size(one) for _, one in found]
            usual = collections.Counter(size for size in sizes if size is not None).most_common(1)
            return next((pair for pair, size in zip(found, sizes) if usual and size == usual[0][0]), None)
        least = far(found[0]) if found else 0
        for pair in [pair for pair in found if far(pair) == least][:6]:
            if not self.formatted(pair[1]):
                return pair
        return found[0] if found else None

    @staticmethod
    def frame(element):
        content = element.xmlContent
        return content.parent if hasattr(content, 'itemLink') else content

    def size(self, element):
        try:
            frame = self.frame(element)
            box = frame.geometricBounds
            return round(box[2] - box[0], 1), round(box[3] - box[1], 1), round(frame.rotationAngle, 1)
        except Exception:
            return None

    def add(self, compare, parent, node, before, after, gap):
        where = self.ind.LocationOptions
        shows = picture_path(node.attrs.get('href'), compare.bases[1])
        template = None if shows and not os.path.exists(shows) else self.neighbour(node, parent.markupTag.name)
        if after is None and gap and PARAGRAPH in gap:
            # Its break first: put behind words without one, it would take part in their paragraph.
            parent.insertTextAsContent('\r', self.ind.XMLElementPosition.ELEMENT_END)
        if template is None:
            one = parent.xmlElements.add(node.tag)
            styles = None
        else:
            styles = self.usual(template, (parent.markupTag.name, node.tag))
            one = template[1].duplicate()
        if after is not None:
            one = one.move(where.BEFORE, after)
        elif template is not None:
            one = one.move(where.AT_END, parent)
        return self.fill(compare, one, node, styles)

    def anew(self, element, template, node, compare=None):
        """The element made again: a picture's frame where there was none, or none where the frame showed another picture."""
        parent, where = element.parent, self.ind.LocationOptions
        if template is None:
            one = parent.xmlElements.add(node.tag)
        else:
            one = template[1].duplicate()
        one = one.move(where.AFTER, element)
        element.remove()
        if template is None:
            for name, value in node.attrs.items():
                self.attribute(one, name, value)
            return one
        return self.fill(compare, one, node, None)

    def fill(self, compare, one, node, styles):
        """A copy of a neighbour, or an empty element, made what the data says."""
        for name in [found.name for found in one.xmlAttributes if found.name not in node.attrs and found.name != 'href']:
            self.attribute(one, name, None)
        said, was, compare.said, compare.fresh = compare.said, compare.fresh, collections.defaultdict(list), True
        try:
            if styles is None and not node.kids and picture_path(node.attrs.get('href'), '') is None or styles is None and not len(one.xmlElements):
                self.build(one, node, compare)
            else:
                one = self.apply(compare, compare.plan(self.read(one), node, None, ' ', ' '), one)
        finally:
            compare.said, compare.fresh = said, was
        if styles:
            self.styles.append((one, styles))
        return one

    def build(self, one, node, compare):
        """An element there is no example of in the document: its words, its children, and the style its tag is mapped to."""
        for name, value in node.attrs.items():
            if not (name.startswith('aid') and 'aid:table' in node.attrs):
                self.attribute(one, name, value)
        end = self.ind.XMLElementPosition.ELEMENT_END
        for i, text in enumerate(node.texts):
            if text:
                one.insertTextAsContent(to_story(text), end)
            if i < len(node.kids):
                self.add(compare, one, node.kids[i], None, None, None)
        for mapped in self.document.xmlImportMaps:
            if mapped.markupTag.name == node.tag and len(one.texts):
                style = mapped.mappedStyle
                text = one.texts[0]
                if type(style).__name__ == 'CharacterStyle':
                    text.applyCharacterStyle(style)
                else:
                    text.applyParagraphStyle(style)

    def relink(self, element, path, fresh):
        content = self.graphic(element)
        if content is None:
            raise Lost('<%s> holds no placed picture' % element.markupTag.name)
        frame = content.parent
        shape, box = content.geometricBounds, frame.geometricBounds
        content.itemLink.relink(str(path))
        if fresh:
            fits = self.ind.FitOptions
            full = shape[0] <= box[0] + 0.5 and shape[1] <= box[1] + 0.5 and shape[2] >= box[2] - 0.5 and shape[3] >= box[3] - 0.5
            frame.fit(fits.FILL_PROPORTIONALLY if full else fits.PROPORTIONALLY)
            frame.fit(fits.CENTER_CONTENT)

    def write(self, element, gaps):
        """The element's own words: gaps are what is to stand between its children (None: what stands there)."""
        if all(gap is None for gap in gaps):
            return
        node = self.export(element)
        if len(node.texts) != len(gaps):
            raise Lost('<%s> holds %d elements, not %d' % (node.tag, len(node.kids), len(gaps) - 1))
        if all(gap is None or gap == text for gap, text in zip(gaps, node.texts)):
            return
        if not node.kids and not node.texts[0]:
            if gaps[0]:
                element.insertTextAsContent(to_story(gaps[0]), self.ind.XMLElementPosition.ELEMENT_START)
            return
        places, _ = spans(element.texts[0].contents, node)
        for at in range(len(gaps) - 1, -1, -1):
            if gaps[at] is None or gaps[at] == node.texts[at]:
                continue
            for start, end, words in sorted(edits(node.texts[at], gaps[at]), reverse=True):
                if start == end:
                    element.insertionPoints[places[at][start]].contents = to_story(words)
                    continue
                runs = together(places[at][start:end])
                for first, last in reversed(runs[1:] if words else runs):
                    element.characters.itemByRange(first, last).remove()
                if words:
                    element.characters.itemByRange(*runs[0]).contents = to_story(words)

    # -- the styles about what was put in

    def texts_of(self, element, above=()):
        yield above, element
        for kid in element.xmlElements:
            yield from self.texts_of(kid, above + (kid.markupTag.name,))

    def read_styles(self, element):
        out = {}
        for path, one in self.texts_of(element):
            if path not in out and self.own_words(one):
                out[path] = [(paragraph.appliedParagraphStyle, not paragraph.kesOverrides) for paragraph in one.paragraphs]
        return out

    @staticmethod
    def own_words(element):
        """Whether it holds words outside its children: the paragraphs of the others are their children's to say."""
        if not len(element.characters):
            return False
        if not len(element.xmlElements):
            return True
        text = element.texts[0].contents
        inside = sum(len(plain(kid.texts[0].contents)) for kid in element.xmlElements if len(kid.characters))
        return len(plain(text.replace(ANCHOR, ''))) > inside + len(element.xmlElements)

    def usual(self, template, kind):
        """The styles of the element copied - without what was formatted by hand in it, where another of its kind has none."""
        styles = dict(self.stood.get(id(template[0])) or self.read_styles(template[1]))
        for node, other in self.known.get(kind, ())[:8]:
            if all(clean for found in styles.values() for _, clean in found):
                break
            if node is template[0] or not other.isValid:
                continue
            theirs = self.stood.get(id(node)) or self.read_styles(other)
            for path, found in styles.items():
                also = theirs.get(path, ())
                styles[path] = [(style, clean or any(one.id == style.id and good for one, good in also)) for style, clean in found]
        return styles

    def put_styles(self):
        for element, styles in self.styles:
            for path, one in self.texts_of(element):
                if not styles.get(path) or not len(one.characters):
                    continue
                for at, paragraph in enumerate(one.paragraphs):
                    style, clean = styles[path][min(at, len(styles[path]) - 1)]
                    if paragraph.appliedParagraphStyle.id != style.id:
                        paragraph.applyParagraphStyle(style, clean)
                    elif clean and paragraph.kesOverrides:
                        paragraph.clearOverrides(self.ind.OverrideType.ALL)

    def paragraphs(self):
        return [(story, self.ind.read(story.paragraphs, 'contents', 'appliedParagraphStyle')) for story in self.document.stories]

    def same_styles(self, before):
        """A paragraph whose words are what they were has the style it had: words put in beside it can take it into their paragraph."""
        for story, was in before:
            if not story.isValid:
                continue
            now = self.ind.read(story.paragraphs, 'contents', 'appliedParagraphStyle')
            if [row[1] and row[1].id for row in was] == [row[1] and row[1].id for row in now]:
                continue
            clean = lambda text: text.replace(MARK, '')
            found = difflib.SequenceMatcher(None, [clean(row[0]) for row in was], [clean(row[0]) for row in now], autojunk=False)
            wanted = {j + k: was[i + k][1] for i, j, size in found.get_matching_blocks() for k in range(size)}
            by_words = collections.defaultdict(dict)
            for text, style in was:
                if style is not None:
                    by_words[clean(text)][style.id] = style
            for j, (text, style) in enumerate(now):
                known = by_words.get(clean(text), {})
                one = wanted.get(j) or (next(iter(known.values())) if len(known) == 1 else None)
                if one is not None and style is not None and one.id != style.id and clean(text).strip():
                    story.paragraphs[j].applyParagraphStyle(one, False)

    # -- the check at the end

    def wrong(self, compare, plan, node):
        """What does not stand as the plan said it would: lines, none when all does."""
        out = []
        if plan.doc is plan.new:
            return out              # left as it was, and said so (Compare.table)
        for name, _, now in plan.attrs:
            if node.attrs.get(name) != now:
                out.append('%s @%s is %r, not %r' % (plan.label, name, node.attrs.get(name), now))
        if len(plan.final) != len(node.kids):
            return out + ['%s holds %d elements, not %d' % (plan.label, len(node.kids), len(plan.final))]
        for at, gap in enumerate(plan.gaps):
            if gap is not None and gap != node.texts[at]:
                out.append('%s: "%s" stands where "%s" should' % (plan.label, short(node.texts[at]), short(gap)))
        for entry, kid in zip(plan.final, node.kids):
            if entry[0] == 'keep':
                out.extend(self.wrong(compare, entry[3], kid))
            elif entry[0] == 'add':
                said, compare.said, compare.fresh = compare.said, collections.defaultdict(list), False
                try:
                    if compare.plan(kid, entry[2], None, ' ', ' '):
                        lines = [line for lines in compare.said.values() for line in lines]
                        out.append('the new %s: %s' % (entry[2].tag, '; '.join(lines[:3]) or 'its breaks'))
                finally:
                    compare.said = said
        return out


def find_root(element, node, tag):
    """The element of the document the data's root stands for: the first of its name, from the root down."""
    level = [(element, node)]
    while level:
        for one, tree in level:
            if tree.tag == tag:
                return one, tree
        level = [(kid, tree.kids[i]) for one, tree in level for i, kid in enumerate(one.xmlElements)]
    return None, None


def update(indesign, target, data, old=None, key=None, apply=False, style_sheet=None):
    data = os.path.abspath(os.fspath(data))
    old = os.path.abspath(os.fspath(old)) if old is not None else None
    for path in (data, old):
        if path is not None and not os.path.isfile(path):
            raise FileNotFoundError('update_xml(): no file at %s' % path)
    kind = type(target).__name__
    if kind not in ('Document', 'XMLElement'):
        raise TypeError('update_xml() takes a Document or an XMLElement, not %s' % kind)
    document = target if kind == 'Document' else indesign._document_of(target)
    preferences = document.xmlImportPreferences
    if style_sheet is None:
        sheet = preferences.transformFilename if preferences.allowTransform else None
        if sheet is not None and not isinstance(sheet, (str, os.PathLike)):
            raise ValueError("update_xml(): the document's import takes the style sheet the XML itself names - give style_sheet= its file, or False for none")
    else:
        sheet = style_sheet or None
    if sheet and not os.path.isfile(sheet):
        raise FileNotFoundError("update_xml(): the style sheet of the document's import is not at %s - give style_sheet= its file, or False for none" % sheet)
    with tempfile.TemporaryDirectory(prefix='kes-xml-') as folder:
        work = Work(indesign, document, folder)
        new = work.imported(data, sheet)
        before = work.imported(old, sheet) if old else None
        with work._exports(document):
            element = target if kind == 'XMLElement' else document.xmlElements[0]
            tree = work.read(element)
            element, tree = find_root(element, tree, new.tag)
            if element is None:
                raise ValueError("update_xml(): the data's root is <%s>, and %s has no element of that name" % (new.tag, document.name))
            if before is not None and before.tag != new.tag:
                raise ValueError('update_xml(): the root of old= is <%s>, the data\'s <%s>' % (before.tag, new.tag))
            path = document.fullName if document.saved else None
            compare = Compare(tree, new, before, key, os.path.dirname(path) if path else '', os.path.dirname(data), os.path.dirname(old) if old else '')
            plan = compare.root
            work.neighbours(plan, element)
            found = []
            work.by_hand(plan, element, found)
            left = []
            work.in_frames(compare, plan, element, left)
            said = dict(compare.said, formatted=found, left=left)
            answer = Update(*_words(compare, document, data, old, sheet, said))
            if not apply or not plan:
                if plan:
                    answer.notes.append('NOTHING IS CHANGED YET: apply=True does this, as one step of undo.')
                return answer
            pages = len(document.pages)
            with indesign.undo_step('Update from XML'):
                styles = work.paragraphs()
                try:
                    element = work.apply(compare, plan, element)
                    work.put_styles()
                    work.same_styles(styles)
                    wrong = work.wrong(compare, plan, work.read(element))
                except Lost as lost:
                    wrong = [str(lost)]
                if wrong:
                    raise indesign.Error(0, 'update_xml(): the result is not what the data says, so ALL OF IT WAS TAKEN BACK: ' + '; '.join(wrong[:4]))
            answer.applied = True
            now = len(document.pages)
            answer.notes.append('DONE, in one step of undo, and read back: the document holds the data%s.%s' % (
                ' but for the lines marked [!]' if answer.missing or answer.conflicts or answer.not_done or answer.left else '',
                ' Pages: %d, were %d.' % (now, pages) if now != pages else ''))
            return answer


def _words(compare, document, data, old, sheet, said):
    about = '%s against "%s"' % (os.path.basename(data), document.name)
    more = []
    if sheet:
        more.append('through %s' % os.path.basename(sheet))
    if compare.keys:
        more.append('matched by ' + ', '.join('%s of <%s>' % (key, tag) for tag, key in sorted(compare.keys.items())[:6]))
    if old:
        more.append('made from %s' % os.path.basename(old))
    notes = []
    for (tag, _), (first, last) in list(compare.around.items())[:8]:
        notes.append('[i] <%s>: the layout\'s own words stay about the data\'s: "%s...%s"' % (tag, short(first, 30), short(last, 30)))
    for what, many in compare.unused.most_common(8):
        notes.append('[i] %s: %d in the data, none in the document - the layout does not show them; not brought in.' % (what, many))
    if not old and (compare.said['changed'] or compare.said['gone']):
        notes.append('[i] Words changed by hand cannot be told from the data\'s without old= (the XML the document was made from): they are listed above as '
                     'changed. Formatting, frames and positions stay either way.')
    return about + (' (%s)' % '; '.join(more) if more else ''), said, notes
