"""indesign.flow(), mend_lone_lines(), extend_bleeds(), type_area(), path_through() and compare_text(): the work behind them, read when one of them is first called.

path_through and the comparing itself are Python alone and can be run without InDesign.
"""

import cmath
import collections
import contextlib
import difflib
import json
import math
import pathlib
import re
import unicodedata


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


def _wanted(host, last, page, new):
    """Where a frame like last is to stand on the page new: on its margins when last stands on those of its page, as far from the spine
    when one page is a left-hand and the other a right-hand one, and at the same place otherwise."""
    stands, height, width = _on_page(host, last, page)
    top, left, bottom, right = stands
    if _same(stands, _margins(page, height, width)):
        box = new.bounds
        return _margins(new, box[2] - box[0], box[3] - box[1])
    if {page.side.name, new.side.name} == {'LEFT_HAND', 'RIGHT_HAND'}:
        box = new.bounds
        across = box[3] - box[1]
        return [top, across - right, bottom, across - left]
    return stands


def _follow(host, last, page, new):
    """A copy of the frame last on the page new, where _wanted() says. All of its look comes with it: columns, insets, stroke, object
    style; its words are taken out."""
    wanted = _wanted(host, last, page, new)
    frame = last.duplicate(new)
    frame.parentStory.contents = ''
    now = _on_page(host, frame, new)[0]
    if not _same(now, wanted):
        frame.geometricBounds = [bound + to - at for bound, to, at in zip(frame.geometricBounds, wanted, now)]
    return frame


def _primary(page):
    """The ids of the frames of the primary text flow of the page's parent, [] when it has none."""
    parent = page.appliedMaster
    first = parent.primaryTextFrame if parent is not None else None
    return [one.id for one in first.parentStory.textContainers] if type(first).__name__ == 'TextFrame' else []


def _of_primary(frame, primary):
    held = frame.overriddenMasterPageItem if primary else None
    return held is not None and held.id in primary


def _waiting(page):
    """The frame InDesign itself put on the page from the primary text flow of its parent, no word in it yet, or None."""
    primary = _primary(page)
    for frame in (page.textFrames if primary else ()):
        if _of_primary(frame, primary) and not frame.parentStory.characters.length:
            return frame.parentStory.textContainers[0]
    return None


def _blank_after(document, page):
    """The page after this one when nothing stands on it yet - the waiting frame of a primary text flow aside - or None."""
    at = page.documentOffset + 1
    if at >= document.pages.length:
        return None
    follows = document.pages[at]
    if follows.parent.guides.length:
        return None
    stand = follows.pageItems.length
    return follows if not stand or (stand == 1 and _waiting(follows) is not None) else None


@contextlib.contextmanager
def _pages_our_own(document):
    """InDesign's Smart Text Reflow held off: it adds pages of its own between two requests of a script, at the end of the document, and a
    story threaded by both ran on in pages 1, 2, 5, 3, 4."""
    preferences = document.textPreferences
    on = preferences.smartTextReflow
    if on:
        preferences.smartTextReflow = False
    try:
        yield
    finally:
        if on:
            preferences.smartTextReflow = True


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
    with host.undo_step('Flow the text'), _pages_our_own(document):
        last = list(story.textContainers)[-1]           # (the reflow may have gone on from the one read above)
        page = last.parentPage
        while story.overflows and len(made) < most:
            new = _blank_after(document, page)          # (as InDesign's own autoflow: a page that is there is used first)
            added = new is None
            if added:
                new = document.pages.add(after, page)
                if new.appliedMaster != page.appliedMaster:
                    new.appliedMaster = page.appliedMaster
            # A page of a parent with a primary text flow comes with a frame of it: the text goes on in that one, which follows its
            # parent when another is applied - unless this text runs in frames of another place and size.
            frame = _waiting(new)
            if frame is not None and not (_of_primary(last, _primary(page)) or _same(_on_page(host, frame, new)[0], _wanted(host, last, page, new))):
                if added:
                    frame.remove()
                frame = None
            if frame is None:
                frame = _follow(host, last, page, new)
            last.nextTextFrame = frame
            story.recompose()
            if not frame.lines.count():         # (a frame a table runs on in holds no character, and one line)
                raise ValueError('indesign.flow(): what comes next does not go into a frame of this size, after "%s" on page %s - a table row, a '
                                 'picture or a keep option taller than the frame. Nothing was added.' % (last.contents[-20:].strip(), page.name))
            made.append(frame)
            last, page = frame, new
    return made


# ---- mend_lone_lines ----

Mended = collections.namedtuple('Mended', 'page tracking words')


class Mending(list):
    """What was tracked, in the order of the text; print() says it. left: the pages where a line still stands alone."""
    left = ()

    def __str__(self):
        said = ['%d LONE LINE(S) TAKEN AWAY%s' % (len(self), ', a paragraph tracked for each:' if self else '')]
        said += ['  p.%s, tracking %+g: "%s"' % (one.page, one.tracking, _short(one.words)) for one in self]
        if self.left:
            said.append('STILL ALONE - no paragraph of the page takes or gives a line within that much tracking: ' + '; '.join(self.left))
        return '\n'.join(said)

    __repr__ = __str__


def _by_character(text):
    """Whether it is written without spaces, Japanese or Chinese: a line alone is let stand there, and tracking would leave its grid."""
    return any(low <= ord(one) <= high for one in text for low, high in _WITHOUT_SPACES)


def _alone(columns, at):
    """Which line stands alone where column at begins: ('head', its words), ('foot', its words), or None."""
    above = [str(one) for one in columns[at - 1].lines.everyItem().contents]
    below = [str(one) for one in columns[at].lines.everyItem().contents]
    if not above or not below or above[-1].endswith('\r'):
        return None
    ends = below[0].endswith('\r') or (len(below) == 1 and at == len(columns) - 1)
    if ends and not _by_character(below[0]):
        return 'head', below[0]
    if not ends and (above[-2].endswith('\r') if len(above) > 1 else at == 1) and not _by_character(above[-1]):
        return 'foot', above[-1]
    return None


def _page_of(column):
    frames = column.parentTextFrames
    page = getattr(frames[0], 'parentPage', None) if frames else None
    return page.name if page is not None else 'pasteboard'


def mend_lone_lines(host, target, most):
    if isinstance(most, bool) or not isinstance(most, (int, float)) or not 1 <= most <= 100:
        raise ValueError('indesign.mend_lone_lines(): most is a number of thousandths of an em, 1 to 100 - not %r' % (most,))
    story = target if type(target).__name__ == 'Story' else getattr(target, 'parentStory', None)
    if type(story).__name__ != 'Story':
        raise ValueError('indesign.mend_lone_lines() takes a story or a text frame, not %r' % (target,))
    steps = [sign * size for size in sorted({min(most, 5 * k) for k in range(1, 21)}) for sign in (-1, 1)]
    out, left = Mending(), []
    with host.undo_step('Mend the lone lines'), _pages_our_own(story.parent):
        story.recompose()
        overset, at = story.overflows, 1
        while at < story.textColumns.length:
            columns = story.textColumns
            alone = _alone(columns, at)
            if alone is None:
                at += 1
                continue
            # A paragraph of the column above: one line fewer or more in it moves what follows. One that began before that column moves
            # what stands at its head too, which is looked at again.
            above = columns[at - 1]
            starts, begin = story.paragraphs.everyItem().index, above.index
            ends = starts[1:] + [story.characters.length]
            stop = begin + above.characters.length
            tried = []
            for number, (start, end) in enumerate(zip(starts, ends)):
                if start < stop and end > begin:
                    paragraph = story.paragraphs[number]
                    lines, tracking = paragraph.lines.length, set(paragraph.textStyleRanges.everyItem().tracking)
                    if lines > 2 and len(tracking) == 1 and not _by_character(str(paragraph.contents)):
                        tried.append((lines, paragraph, tracking.pop()))
            tried.sort(key=lambda one: -one[0])
            head = _alone(columns, at - 1) if at > 1 else None

            def mended():
                now = story.textColumns
                return _alone(now, at) is None and (at < 2 or _alone(now, at - 1) == head)

            done = False
            for step in steps:
                for lines, paragraph, was in tried:
                    paragraph.tracking = was + step
                    if paragraph.lines.length != lines and (overset or not story.overflows) and mended():
                        out.append(Mended(_page_of(paragraph), was + step, str(paragraph.contents)))
                        done = True
                        break
                    paragraph.tracking = was
                if done:
                    break
            if not done:
                left.append('p.%s, the %s: "%s"' % (_page_of(columns[at] if alone[0] == 'head' else above), alone[0], _short(alone[1].strip())))
            at += 1
    out.left = left
    return out


# ---- extend_bleeds ----

_BLEEDS = ('documentBleedTopOffset', 'documentBleedBottomOffset', 'documentBleedInsideOrLeftOffset', 'documentBleedOutsideOrRightOffset')
_EDGES = ('top', 'left', 'bottom', 'right')         # in the order of geometricBounds

Extended = collections.namedtuple('Extended', 'item page edges picture')


class Extending(list):
    """The items run out to the bleed, in the order of the pages; print() says them. left: those that were not, and why. bleed: what the
    document's bleed is, in words."""
    left, bleed = (), ''

    def __str__(self):
        said = ['%d ITEM(S) RUN OUT TO THE BLEED - %s' % (len(self), self.bleed)]
        for one in self:
            line = '  %s %s: %s' % (one.page, _called(one.item), ', '.join(one.edges))
            said.append(line + (' - ' + one.picture if one.picture else ''))
        if self.left:
            said.append('LEFT AS THEY WERE:')
            said += ['  ' + one for one in self.left]
        said.append('Asked are rectangles, pictures and straight lines that reach the trim or stop under 3 pt inside it (document.kesShortBleeds(True)), '
                    'at the spine too of a page that stands alone; not turned items or ovals, and not the spine of a parent page - it would show on the page beside.')
        return '\n'.join(said)

    __repr__ = __str__


def _called(item):
    said = '%s %s' % (type(item).__name__, item.id)
    link = item.allGraphics[0].itemLink if type(item).__name__ != 'GraphicLine' and len(item.allGraphics) else None
    return said + (' "%s"' % link.name if link is not None and link.isValid else '')


def _stands_on(item):
    page = item.parentPage
    if page is None:
        return 'pasteboard'
    return 'parent ' + page.parent.name if type(page.parent).__name__ == 'MasterSpread' else 'p.' + page.name


def _held(item):
    """Why an item is not to be touched, or None."""
    layer = item.itemLayer
    if layer is not None and layer.locked:
        return 'its layer "%s" is locked' % layer.name
    one = item
    while type(one).__name__ not in ('Spread', 'MasterSpread', 'Page', 'Document', 'NoneType'):
        if getattr(one, 'locked', False):
            return 'it is locked' if one == item else 'the %s it is in is locked' % type(one).__name__
        one = one.parent
    return None


def _reach(host, item, short):
    """One item run out by what is short at each of its edges; what there is to say of its picture, or ''. Raises ValueError, saying why, for
    one that is to stay as it was."""
    was = list(item.geometricBounds)
    outward = [-1, -1, 1, 1]
    words = type(item).__name__ == 'TextFrame'
    if words and item.textFramePreferences.autoSizingType != host.AutoSizingTypeEnum.OFF:
        raise ValueError('it sizes itself to its words')
    pictures = item.allGraphics if type(item).__name__ != 'GraphicLine' else []
    picture = pictures[0] if len(pictures) else None
    straight = picture is not None and picture.absoluteRotationAngle % 90 == 0 and not picture.absoluteShearAngle
    shown = list(was)                                   # what is seen: the frame, or as much of it as its picture fills
    if straight:
        inside = list(picture.geometricBounds)
        paints = item.fillColor is not None and item.fillColor.name not in ('None', 'Paper')
        covered = [(there - here) * way > -0.01 for here, there, way in zip(was, inside, outward)]
        if not paints:
            shown = [there if (there - here) * way < 0 else here for here, there, way in zip(was, inside, outward)]
    wanted = [at + way * short.get(edge, 0) for at, way, edge in zip(shown, outward, _EDGES)]
    frame = [min(a, b) if way < 0 else max(a, b) for a, b, way in zip(was, wanted, outward)]
    if words:
        story, set_in = item.parentStory, item.textFramePreferences.insetSpacing
        lines = [(one.baseline, one.horizontalOffset, str(one.contents)) for one in item.lines]
        item.geometricBounds = frame
        item.textFramePreferences.insetSpacing = [inset + abs(now - before) for inset, now, before in zip(set_in, frame, was)]
        story.recompose()
        now = [(one.baseline, one.horizontalOffset, str(one.contents)) for one in item.lines]
        if len(now) != len(lines) or any(abs(a[0] - b[0]) > 0.02 or abs(a[1] - b[1]) > 0.02 or a[2] != b[2] for a, b in zip(lines, now)):
            item.geometricBounds, item.textFramePreferences.insetSpacing = was, set_in
            story.recompose()
            raise ValueError('its words would move')
        return ''
    item.geometricBounds = frame
    if not straight:
        return 'its picture stands at an angle: see that it reaches' if picture is not None else ''
    inside = list(picture.geometricBounds)              # (a frame that fits its picture by itself has moved it)
    needs = [want if short.get(edge) else (at if full else there)
             for want, at, there, full, edge in zip(wanted, shown, inside, covered, _EDGES)]
    if all((there - need) * way > -0.01 for need, there, way in zip(needs, inside, outward)):
        return ''
    tall, wide = inside[2] - inside[0], inside[3] - inside[1]
    larger = max(1.0, (needs[2] - needs[0]) / tall, (needs[3] - needs[1]) / wide)
    tall, wide = tall * larger, wide * larger
    top, left = (min(needs[axis], max(needs[axis + 2] - size, (inside[axis] + inside[axis + 2] - size) / 2)) for axis, size in enumerate((tall, wide)))
    picture.geometricBounds = [top, left, top + tall, left + wide]
    return 'its picture ended there and is enlarged to %.1f%%: look at it' % (larger * 100) if larger > 1.0005 else ''


@contextlib.contextmanager
def _in_millimetres(host):
    preferences = host.app.scriptPreferences
    unit = preferences.measurementUnit
    preferences.measurementUnit = host.MeasurementUnits.MILLIMETERS
    try:
        yield
    finally:
        preferences.measurementUnit = unit


def _run_out(host, document, out, left):
    preferences = document.documentPreferences
    sizes = ['%.4g' % getattr(preferences, name) for name in _BLEEDS]
    out.bleed = 'the bleed is ' + (sizes[0] + ' mm' if len(set(sizes)) == 1 else 'top %s, bottom %s, inside %s, outside %s mm' % tuple(sizes))
    items = {}
    for item, edge, short, _ in document.kesShortBleeds(True):
        items.setdefault(item.id, (item, {}))[1][edge] = short
    done = []
    for item, short in items.values():
        why, picture = _held(item), ''
        if why is None:
            try:
                picture = _reach(host, item, short)
            except (ValueError, host.Error) as wrong:
                why = str(wrong)
        if why is None:
            done.append(Extended(item, _stands_on(item), [edge for edge in _EDGES if edge in short], picture))
        else:
            left.append('%s %s, %s: %s' % (_stands_on(item), _called(item), ', '.join(edge for edge in _EDGES if edge in short), why))
    still = {item.id for item, _, _, _ in document.kesShortBleeds(True)}
    for one in done:
        if one.item.id in still:
            left.append('%s %s: it was run out, and still stops short of the bleed' % (one.page, _called(one.item)))
        else:
            out.append(one)


def extend_bleeds(host, document, bleed):
    if type(document).__name__ != 'Document':
        raise ValueError('indesign.extend_bleeds() takes a document, not %r' % (document,))
    out, left = Extending(), []
    preferences = document.documentPreferences
    with host.undo_step('Extend to the bleed'):
        if bleed is not None or not any(getattr(preferences, name) for name in _BLEEDS):
            preferences.documentBleedUniformSize = True
            preferences.documentBleedTopOffset = '3mm' if bleed is None else bleed
        with _in_millimetres(host):
            _run_out(host, document, out, left)
    out.left = left
    return out


# ---- type_area ----

def type_area(host, document, style, characters, lines, vertical, top, inside):
    if type(document).__name__ != 'Document':
        raise ValueError('indesign.type_area() takes a document first, not %r' % (document,))
    if isinstance(style, str):
        named = [one for one in document.allParagraphStyles if one.name == style]
        if len(named) != 1:
            raise ValueError('indesign.type_area(): %s paragraph style of this document is named %r' % ('no' if not named else 'more than one', style))
        style = named[0]
    if type(style).__name__ != 'ParagraphStyle':
        raise ValueError('indesign.type_area(): style is a paragraph style, or its name - not %r' % (style,))
    for name, value in (('characters', characters), ('lines', lines)):
        if isinstance(value, bool) or not isinstance(value, int) or value < 1:
            raise ValueError('indesign.type_area(): %s is a whole number, 1 or more - not %r' % (name, value))
    size, leading = style.pointSize, style.leading
    if not isinstance(leading, (int, float)):
        raise ValueError('indesign.type_area(): the leading of %r is automatic - give the style a leading' % style.name)
    parent = document.masterSpreads[0]
    if any(page.textFrames.length for page in parent.pages):
        raise ValueError('indesign.type_area(): parent %r has text frames already' % parent.name)
    with host.undo_step('Type area'):
        # Points in one of the script's units of type, asked of the style itself: type_units= and the preferences both decide them.
        style.pointSize = '100pt'
        unit = 100.0 / style.pointSize
        style.pointSize = size
        length, depth = characters * size * unit, ((lines - 1) * leading + size) * unit
        tall, wide = (length, depth) if vertical else (depth, length)
        if vertical:
            document.documentPreferences.pageBinding = host.PageBindingOptions.RIGHT_TO_LEFT
        frames = {}
        for page in parent.pages:
            box = page.bounds
            page.marginPreferences.properties = {name: 0 for name in ('top', 'bottom', 'left', 'right')}
            (x0, y0), (x1, y1) = (page.resolve(corner, host.CoordinateSpaces.PASTEBOARD_COORDINATES)[0]
                                  for corner in (host.AnchorPoint.TOP_LEFT_ANCHOR, host.AnchorPoint.BOTTOM_RIGHT_ANCHOR))
            each = (y1 - y0) / (box[2] - box[0])            # points in one of the script's units of length
            head = (y1 - y0 - tall) / 2 / each if top is None else top
            spine = (x1 - x0 - wide) / 2 / each if inside is None else inside
            margins = page.marginPreferences
            margins.top, margins.left = head, spine
            room = [box[2] - box[0] - margins.top - tall / each, box[3] - box[1] - margins.left - wide / each]
            if min(room) < -0.001 or margins.top < 0 or margins.left < 0:
                raise ValueError('indesign.type_area(): %d characters by %d lines are %.1f x %.1f mm and do not go on this page' %
                                 (characters, lines, wide * 25.4 / 72, tall * 25.4 / 72))
            margins.bottom, margins.right = max(0, room[0]), max(0, room[1])
            place = _margins(page, box[2] - box[0], box[3] - box[1])
            frame = page.textFrames.add()
            if vertical:
                frame.parentStory.kesVertical = True
            now = _on_page(host, frame, page)[0]
            hair = 0.02 / each                              # (a frame of just that size may take a line fewer, by rounding)
            place[2], place[3] = place[2] + hair, place[3] + hair
            frame.geometricBounds = [bound + to - at for bound, to, at in zip(frame.geometricBounds, place, now)]
            frame.texts[0].appliedParagraphStyle = style
            frames[page.side.name] = frame
        order = ('RIGHT_HAND', 'LEFT_HAND', 'SINGLE_SIDED') if vertical else ('LEFT_HAND', 'RIGHT_HAND', 'SINGLE_SIDED')
        chain = [frames[side] for side in order if side in frames]
        if len(chain) == 2:
            chain[0].nextTextFrame = chain[1]
        parent.primaryTextFrame = chain[0]
        first = None
        for page in document.pages:
            if page.appliedMaster != parent:
                continue
            of = parent.pages[0] if parent.pages.length == 1 or parent.pages[0].side == page.side else parent.pages[1]
            its = of.marginPreferences
            page.marginPreferences.properties = {name: getattr(its, name) for name in ('top', 'bottom', 'left', 'right')}
            if first is None and not page.pageItems.length:
                first = frames[of.side.name].override(page)
    return first if first is not None else chain[0]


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

# What stands in a story's text and is no word of it: anchored objects, notes' and index marks, tables, breaks, joiners, a hyphen
# seen only at a line's end.
_NOT_WORDS = frozenset((0xFFFC, 0xFEFF, 0x04, 0x16, 0x03, 0x07, 0x08, 0xAD, 0x200B, 0x200C, 0x200D, 0x2060))
_TYPED = {0x2018: "'", 0x2019: "'", 0x201C: '"', 0x201D: '"', 0x2010: '-', 0x2011: '-', 0x2013: '-', 0x2014: '-', 0x2015: '-', 0x2212: '-',
          0x301C: '~', 0xFF5E: '~', 0x2028: ' ', 0x0B: ' ', 0x09: ' ', 0x0A: ' '}
_WITHOUT_SPACES = ((0x3040, 0x30FF), (0x3400, 0x9FFF), (0xAC00, 0xD7AF), (0x0E00, 0x0EFF))      # kana, kanji, hangul, Thai and Lao
MOST = 60


def _of_word(path, ask):
    """The words of a Word file's text, its changes taken as accepted, a paragraph a line - without its tables and notes, as a story's own
    words are without them - and how many formulas are left out of them."""
    lines, formulas = [], 0
    answer = json.loads(ask(str(path), 'text'))
    if answer['stopped']:
        raise ValueError('indesign.compare_text(): %s was not read to its end (%s)' % (path.name, answer['stopped']['why']))
    for item in answer['items']:
        if item['kind'] != 'paragraph' or 'in' in item:
            continue
        words = []
        for run in item.get('runs', ()):
            if run.get('math'):
                formulas += 1
            else:                                   # (a form of a letter is told beside the letter)
                words.append(run['text'] + (chr(int(run['variant'], 16)) if 'variant' in run else ''))
        lines.append(''.join(words).replace('\n', chr(0x2028)))
    return '\r'.join(lines), formulas


def _manuscript(given, ask):
    is_path = isinstance(given, pathlib.PurePath) or (isinstance(given, str) and len(given) < 1000 and '\n' not in given and '\r' not in given
                                                     and re.search(r'\.(docx|txt|md)$', given, re.I))
    if not is_path:
        if not isinstance(given, str):
            raise ValueError('indesign.compare_text(): the manuscript is its text, or the path of a .docx, .txt or .md file - not %r' % (given,))
        return given, 0
    path = pathlib.Path(given)
    if path.suffix.lower() == '.docx':
        if ask is None:
            raise ValueError('indesign.compare_text(): this build of the plug-in holds no reader of Word files (app.kesReadOffice): give the text')
        return _of_word(path, ask)
    data = path.read_bytes()
    for encoding in ('utf-8-sig', 'utf-16' if data[:2] in (b'\xff\xfe', b'\xfe\xff') else 'utf-8', 'cp932'):
        try:
            return data.decode(encoding), 0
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
    wanted, formulas = _manuscript(manuscript, getattr(host.app, 'kesReadOffice', None))
    found, counts = differences(words, wanted, how)
    out = Comparison()
    out.counted = '%d letters here, %d in the manuscript, compared %s' % (counts[0], counts[1], {
        'exact': 'as they are', 'typing': 'past the kind of quotation marks and dashes, widths, spaces and empty paragraphs',
        'letters': 'by letters and digits alone'}[how])
    if formulas:
        out.counted += '; the %d formula(s) of the manuscript are not compared' % formulas
    if how != 'exact':
        runs = [len(re.findall(r'[^\S\r\n\t]{2,}', one)) for one in (words, wanted)]
        if runs[0] != runs[1]:
            out.counted += "; runs of two spaces or more, which are looked past too: %d here, %d in the manuscript (how='exact' lists them)" % tuple(runs)
    for place, there, wanted in found:
        page = None
        if words:
            frames = text.characters[min(place, len(words) - 1)].parentTextFrames
            if frames:
                stood = getattr(frames[0], 'parentPage', None)
                page = stood.name if stood is not None else 'pasteboard'
        out.append(Difference(page, place, 'changed' if there and wanted else 'missing' if wanted else 'added', there, wanted))
    return out
