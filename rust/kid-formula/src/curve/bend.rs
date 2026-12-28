//! A shape bent along a line - its box's left edge brought to where the line begins, what stands up in it standing off the
//! line - and what a bent item remembers of itself, as text for a label.

use std::f64::consts::PI;

use super::bezier::{Bezier, Measured, beziers, gauss, going, joined, larger, measure, norm, on, turn, unit};
use super::fit::{NoFit, fit};
use super::pack::{Likeness, pack, unpack};
use super::{Knot, Path, Pt};

/// How a shape is bent.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Bend {
    /// The box the shape is taken to fill (a group's items have one between them); y grows downward.
    pub left: f64,
    pub top: f64,
    pub right: f64,
    pub bottom: f64,
    /// What of the box lies on the line: 0 its bottom, 1 its top. Past either, the shape stands off the line.
    pub level: f64,
    /// The box made as wide as the line is long; else left as wide as it is.
    pub stretch: bool,
    /// How far along the line the box begins. A closed line goes round; an open one runs on straight past its ends.
    pub offset: f64,
    /// The line followed the other way: an open one from its end to its beginning. A closed one is followed clockwise,
    /// however it was drawn, so that the shape stands outside it, as InDesign's own text on a path does - and turned, inside.
    pub flip: bool,
    /// Half turns the shape makes about the line on the line's whole length, seen from above: a closed line and 1 make a
    /// Moebius band.
    pub twist: f64,
}

impl Bend {
    fn numbers(&self) -> [f64; 7] {
        [self.left, self.top, self.right, self.bottom, self.level, self.offset, self.twist]
    }
}

/// How a curve is cut to find a place on it by its length.
const CUTS: usize = 64;
/// Two pieces of a line that part by less than this (radians) meet smoothly.
const SMOOTH: f64 = 1.0e-3;

/// A corner of the line: where it is, how far to either side of it the line's way is turned little by little, the way
/// where that begins, and how far it turns.
struct Corner {
    at: f64,
    reach: f64,
    from: f64,
    by: f64,
}

/// A line measured, for its places to be asked for by the thousand.
struct Line {
    curves: Vec<Bezier>,
    /// Of each curve: how long the line is where each of its cuts begins, and where it ends.
    cuts: Vec<[f64; CUTS + 1]>,
    /// And how fast it goes there, a cut long.
    speeds: Vec<[f64; CUTS + 1]>,
    total: f64,
    closed: bool,
    corners: Vec<Corner>,
}

/// An angle as the nearest way round to it, -pi to pi.
fn nearest(angle: f64) -> f64 {
    angle - 2.0 * PI * (angle / (2.0 * PI)).round()
}

fn angle(way: Pt) -> f64 {
    way.y.atan2(way.x)
}

/// The way a curve begins (or, turned round, ends).
fn beginning(z: &Bezier) -> f64 {
    let least = 1.0e-9 * (norm(z.p1 - z.p0) + norm(z.p2 - z.p1) + norm(z.p3 - z.p2));
    let way = [z.p1, z.p2, z.p3].into_iter().find_map(|p| unit(p - z.p0, least));
    angle(way.unwrap_or(Pt::new(1.0, 0.0)))
}

fn ending(z: &Bezier) -> f64 {
    angle(Pt::default() - {
        let back = beginning(&Bezier { p0: z.p3, p1: z.p2, p2: z.p1, p3: z.p0 });
        Pt::new(back.cos(), back.sin())
    })
}

impl Line {
    /// None when the path has no length. Its corners are not looked for (turned).
    fn new(path: &Path) -> Option<Line> {
        let Measured { curves, lengths, total } = measure(path);
        if !(total > 0.0) || !total.is_finite() {
            return None;
        }
        let curves: Vec<Bezier> = curves.into_iter().zip(lengths).filter(|&(_, length)| length > 1.0e-9 * total).map(|(z, _)| z).collect();
        let mut begun = 0.0;
        let mut cuts = Vec::with_capacity(curves.len());
        let mut speeds = Vec::with_capacity(curves.len());
        for z in &curves {
            let mut at = [begun; CUTS + 1];
            let mut speed = [norm(going(z, 0.0)) / CUTS as f64; CUTS + 1];
            for i in 0..CUTS {
                let (from, to) = (i as f64 / CUTS as f64, (i + 1) as f64 / CUTS as f64);
                at[i + 1] = at[i] + gauss(z, from, to);
                speed[i + 1] = norm(going(z, to)) / CUTS as f64;
            }
            begun = at[CUTS];
            cuts.push(at);
            speeds.push(speed);
        }
        Some(Line { curves, cuts, speeds, total: begun, closed: path.closed, corners: Vec::new() })
    }

    /// The line's corners, each with the stretch its turn is spread over: `reach` to either side, but never past half way to
    /// the next corner, nor past an end.
    fn turned(&self, reach: f64) -> Vec<Corner> {
        let count = self.curves.len();
        let mut found: Vec<(f64, f64)> = Vec::new();
        for i in 0..count {
            if i + 1 == count && !self.closed {
                break;
            }
            let by = nearest(beginning(&self.curves[(i + 1) % count]) - ending(&self.curves[i]));
            if by.abs() > SMOOTH {
                found.push((self.cuts[i][CUTS], by));
            }
        }
        let places: Vec<f64> = found.iter().map(|corner| corner.0).collect();
        let mut corners: Vec<Corner> = Vec::with_capacity(found.len() + 1);
        for (i, &(at, by)) in found.iter().enumerate() {
            let before = if i > 0 {
                (at - places[i - 1]) / 2.0
            } else if self.closed {
                (at + self.total - places[places.len() - 1]) / 2.0
            } else {
                at
            };
            let after = if i + 1 < places.len() {
                (places[i + 1] - at) / 2.0
            } else if self.closed {
                (places[0] + self.total - at) / 2.0
            } else {
                self.total - at
            };
            let reach = reach.min(before).min(after);
            // The turn from one side of the stretch to the other: the line's own up to the corner, the corner's, and the line's
            // own after it.
            let (from, to) = (self.way(at - reach), self.way(at + reach));
            let (arrives, leaves) = (self.arrives(at), self.leaves(at));
            corners.push(Corner { at, reach, from, by: nearest(arrives - from) + by + nearest(to - leaves) });
        }
        // The corner where a closed line begins is the one where it ends.
        if let Some(last) = corners.last().filter(|last| self.closed && last.at >= self.total) {
            let first = Corner { at: 0.0, ..*last };
            corners.insert(0, first);
        }
        corners
    }

    fn arrives(&self, at: f64) -> f64 {
        let i = self.cuts.partition_point(|cuts| cuts[CUTS] < at).min(self.curves.len() - 1);
        ending(&self.curves[i])
    }

    fn leaves(&self, at: f64) -> f64 {
        let i = self.cuts.partition_point(|cuts| cuts[CUTS] <= at);
        beginning(&self.curves[if i < self.curves.len() { i } else { 0 }])
    }

    /// The curve at a length along the line, and where on the curve. `at` is 0 to the line's length.
    fn find(&self, at: f64) -> (usize, f64) {
        let i = self.cuts.partition_point(|cuts| cuts[CUTS] <= at).min(self.curves.len() - 1);
        let cuts = &self.cuts[i];
        let k = (cuts.partition_point(|&begun| begun <= at).max(1) - 1).min(CUTS - 1);
        let (span, into) = (cuts[k + 1] - cuts[k], at - cuts[k]);
        if !(span > 0.0) {
            return (i, k as f64 / CUTS as f64);
        }
        // Within the cut the length grows as the cubic that has its length and its speeds at both ends.
        let (v0, v1) = (self.speeds[i][k], self.speeds[i][k + 1]);
        let (a, b) = (v0 + v1 - 2.0 * span, 3.0 * span - 2.0 * v0 - v1);
        let mut t = (into / span).clamp(0.0, 1.0);
        for _ in 0..3 {
            let miss = ((a * t + b) * t + v0) * t - into;
            let speed = (3.0 * a * t + 2.0 * b) * t + v0;
            if miss.abs() <= 1.0e-12 * span || !(speed > 1.0e-6 * span) {
                break;
            }
            t = (t - miss / speed).clamp(0.0, 1.0);
        }
        (i, (k as f64 + t) / CUTS as f64)
    }

    /// The way the line itself goes at a length along it (round a closed one).
    fn way(&self, at: f64) -> f64 {
        let at = if self.closed { at.rem_euclid(self.total) } else { at.clamp(0.0, self.total) };
        let (i, u) = self.find(at);
        let z = &self.curves[i];
        if u <= 0.0 {
            return beginning(z);
        }
        if u >= 1.0 {
            return ending(z);
        }
        let way = going(z, u);
        if norm(way) > 1.0e-9 * self.total {
            return angle(way);
        }
        // It stands still here: the way it goes just beside.
        angle(on(z, (u + 1.0e-3).min(1.0)) - on(z, (u - 1.0e-3).max(0.0)))
    }

    /// The place at a length along the line, and the way a shape there goes.
    fn place(&self, at: f64) -> (Pt, f64) {
        let along = if self.closed { at.rem_euclid(self.total) } else { at.clamp(0.0, self.total) };
        let (i, u) = self.find(along);
        let place = on(&self.curves[i], u);
        let next = self.corners.partition_point(|corner| corner.at < along);
        let near = [next.checked_sub(1), Some(next)].into_iter().flatten().filter_map(|i| self.corners.get(i)).find(|corner| (along - corner.at).abs() < corner.reach);
        let way = match near {
            Some(corner) => corner.from + corner.by * (along - (corner.at - corner.reach)) / (2.0 * corner.reach),
            None => self.way(along),
        };
        // Past an open line's end it runs on straight.
        let past = at - along;
        if self.closed || past == 0.0 { (place, way) } else { (place + Pt::new(way.cos(), way.sin()) * past, way) }
    }
}

/// `path` gone the other way; a closed one still begins where it began.
fn reversed(path: &Path) -> Path {
    let mut turned = path.clone();
    turned.knots.reverse();
    for knot in &mut turned.knots {
        std::mem::swap(&mut knot.into, &mut knot.out);
    }
    if path.closed && !turned.knots.is_empty() {
        turned.knots.rotate_right(1);
    }
    turned
}

/// Whether a closed path goes round counterclockwise as the eye sees it, y growing downward: by the area it goes round.
fn counterclockwise(path: &Path) -> bool {
    const STEPS: u32 = 8;
    let mut area = 0.0;
    for curve in beziers(path) {
        let mut from = curve.p0;
        for step in 1..=STEPS {
            let to = on(&curve, f64::from(step) / f64::from(STEPS));
            area += from.x * to.y - to.x * from.y;
            from = to;
        }
    }
    path.closed && area < 0.0
}

/// Bends every path of `paths` along `line` as `how` says, adding the bent paths to `out`. `scale` is how many times as
/// large the shape has been made since its box was taken: what it is off the line, how wide it is when it is not stretched,
/// and the offset are that many times as large. At a corner of the line the shape is turned little by little, over about its
/// own height to either side, so that it is not torn. Why not, when the line has no length, a number is none, or the bent
/// paths need more knots than `most_knots` - `out` is then as it was.
pub fn bend(paths: &[Path], line: &Path, how: &Bend, scale: f64, tolerance: f64, most_knots: usize, out: &mut Vec<Path>) -> Result<(), Vec<u8>> {
    let held = how.numbers().iter().all(|n| n.is_finite()) && [how.level, how.offset, how.twist].iter().all(|n| n.abs() <= 1.0e6);
    if !held || !(scale > 0.0 && scale <= 1.0e6) || !(how.right >= how.left) || !(how.bottom >= how.top) {
        return Err(b"a number given for the bend is not one a shape can be bent by".to_vec());
    }
    let (width, height) = (how.right - how.left, how.bottom - how.top);
    let on_the_line = how.bottom - how.level * height;
    let reach = height * scale * larger(how.level.abs(), (1.0 - how.level).abs());
    let Some(mut followed) = (if how.flip != counterclockwise(line) { Line::new(&reversed(line)) } else { Line::new(line) }) else {
        return Err(b"the line to bend along has no length: it needs two points apart".to_vec());
    };
    followed.corners = followed.turned(reach);
    let along = if !how.stretch {
        scale
    } else if width > 0.0 {
        followed.total / width
    } else {
        0.0
    };
    let moved = |from: Pt| -> Pt {
        let at = how.offset * scale + (from.x - how.left) * along;
        let (place, way) = followed.place(at);
        let off = (on_the_line - from.y) * scale * (how.twist * PI * at / followed.total).cos();
        place + Pt::new(way.sin(), -way.cos()) * off
    };
    let ceiling = || format!("the bent paths need more than {most_knots} points: a simpler shape or line, or fewer twists").into_bytes();
    let before = out.len();
    let mut made: usize = 0;
    for path in paths {
        let done = if made >= most_knots { Err(NoFit { why: Vec::new(), too_many: true }) } else { one_bent(path, &moved, tolerance, most_knots - made) };
        match done {
            Ok(bent) => {
                made += bent.knots.len();
                out.push(bent);
            }
            Err(no) => {
                out.truncate(before);
                return Err(if no.too_many { ceiling() } else { no.why });
            }
        }
    }
    Ok(())
}

/// How often a curve of the shape is halved before it is fitted as a whole instead.
const HALVINGS: usize = 3;

/// One path with every place moved: each of its curves by itself, so that its points stay its points.
fn one_bent(path: &Path, moved: &dyn Fn(Pt) -> Pt, tolerance: f64, most: usize) -> Result<Path, NoFit> {
    let curves = beziers(path);
    if curves.is_empty() {
        let mut one = path.clone();
        for knot in &mut one.knots {
            let to = moved(knot.at);
            *knot = Knot { into: to, at: to, out: to, kind: -1 };
        }
        return Ok(one);
    }
    let mut list: Vec<Bezier> = Vec::with_capacity(curves.len());
    for curve in curves {
        // A straight piece has no handles, so that going along it slows down to nothing at both ends: one at an even pace instead.
        let straight = curve.p1 == curve.p0 && curve.p2 == curve.p3;
        let z = if straight { Bezier { p1: curve.p0 + (curve.p3 - curve.p0) * (1.0 / 3.0), p2: curve.p3 - (curve.p3 - curve.p0) * (1.0 / 3.0), ..curve } } else { curve };
        let goes = |u: f64| moved(on(&z, u));
        let had = list.len();
        if !halved(&goes, 0.0, 1.0, HALVINGS, tolerance, &mut list) {
            // It bends too much for that: followed with as few curves as will do.
            list.truncate(had);
            let mut fitted: Vec<Path> = Vec::new();
            fit(&mut |u, point| { *point = goes(u); true }, 0.0, 1.0, tolerance, most, &mut fitted)?;
            for piece in fitted.iter().flat_map(beziers) {
                // Where the line turns back on itself within a curve the shape is thrown over: a straight piece across.
                if let Some(before) = list.last().map(|z| z.p3).filter(|&before| before != piece.p0) {
                    list.push(Bezier { p0: before, p1: before, p2: piece.p0, p3: piece.p0 });
                }
                list.push(piece);
            }
        }
        if straight {
            list[had..].iter_mut().for_each(without_handles);
        }
        if list.len() > most {
            return Err(NoFit { why: Vec::new(), too_many: true });
        }
    }
    if !path.closed && list.len() + 1 > most {
        return Err(NoFit { why: Vec::new(), too_many: true });
    }
    let mut bent = joined(&list, None);
    let (first, last) = (0, bent.knots.len() - 1);
    // Back where it began: a closed path, and an open one bent once round a closed line.
    let size = list.iter().map(|z| norm(z.p3 - z.p0)).fold(0.0, larger);
    if path.closed || (last > 1 && norm(bent.knots[last].at - bent.knots[first].at) <= 1.0e-6 * size) {
        bent.knots[first].into = bent.knots[last].into;
        bent.knots.truncate(last);
        bent.closed = true;
    }
    bent.knots.iter_mut().for_each(evened);
    Ok(bent)
}

/// The curve `goes` from u0 to u1 as Beziers that begin and end where it does and go the way it goes there, halved up to
/// `more` times until they are within the tolerance of it. False when that is not enough (`out` then holds part of them).
fn halved(goes: &dyn Fn(f64) -> Pt, u0: f64, u1: f64, more: usize, tolerance: f64, out: &mut Vec<Bezier>) -> bool {
    let width = u1 - u0;
    let (p0, p3) = (goes(u0), goes(u1));
    // How fast it goes at either end, from places inside alone: a corner of the line at an end is none of this curve's.
    let step = 1.0e-4 * width;
    let speed = |end: Pt, one: Pt, two: Pt| (one * 4.0 - end * 3.0 - two) * (width / (2.0 * step));
    let z = Bezier {
        p0,
        p1: p0 + speed(p0, goes(u0 + step), goes(u0 + 2.0 * step)) * (1.0 / 3.0),
        p2: p3 + speed(p3, goes(u1 - step), goes(u1 - 2.0 * step)) * (1.0 / 3.0),
        p3,
    };
    let near = (1..8).all(|k| {
        let v = f64::from(k) / 8.0;
        norm(on(&z, v) - goes(u0 + width * v)) <= tolerance
    });
    if near {
        out.push(z);
        return true;
    }
    let middle = (u0 + u1) / 2.0;
    more > 0 && halved(goes, u0, middle, more - 1, tolerance, out) && halved(goes, middle, u1, more - 1, tolerance, out)
}

/// A curve that is as good as straight: its handles taken away.
fn without_handles(z: &mut Bezier) {
    let chord = z.p3 - z.p0;
    let length = norm(chord);
    let off = |p: Pt| ((p.x - z.p0.x) * chord.y - (p.y - z.p0.y) * chord.x).abs();
    if larger(off(z.p1), off(z.p2)) <= 1.0e-7 * length * length {
        (z.p1, z.p2) = (z.p0, z.p3);
    }
}

/// A point the path goes through smoothly but for the arithmetic: its two handles put in one line.
fn evened(knot: &mut Knot) {
    let (into, out) = (knot.at - knot.into, knot.out - knot.at);
    let (Some(a), Some(b)) = (unit(into, 0.0), unit(out, 0.0)) else {
        return;
    };
    if turn(a, b) < SMOOTH && let Some(way) = unit(a + b, 0.0) {
        knot.into = knot.at - way * norm(into);
        knot.out = knot.at + way * norm(out);
    }
}

/// What a bent item remembers besides its shape as it was.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Kept {
    /// Of the bent paths, as the item held them once they were written: paths changed since are told by it, and what was
    /// only made larger is told from what was drawn anew.
    pub like: Likeness,
    /// What making the item larger did to its paths since it was first bent (Likeness::grown), all of it together: InDesign
    /// scales an item by its points and not by its matrix, unless its preferences say otherwise.
    pub grown: [f64; 3],
    pub how: Bend,
    /// From the item's own coordinates, which its shape as it was is in, to those `how`'s box is in.
    pub matrix: [f64; 6],
    /// The line's number in its document, and this item's own: a copy of the item is told by it.
    pub line: u32,
    pub own: u32,
    /// The line's own mark, which its copies and a document written out and read in again carry along.
    pub token: u64,
}

/// `what`, and the item's shape as it was, as text that kept reads back to the last bit - for a label.
pub fn keep(what: &Kept, flat: &[Path]) -> Vec<u8> {
    let mut text = format!("1 {:016x} {} {}", what.like.frame, u8::from(what.how.stretch), u8::from(what.how.flip));
    let Pt { x, y } = what.like.middle;
    for number in what.how.numbers().iter().chain(&what.matrix).chain(&what.grown).chain(&[x, y]).chain(&what.like.sums) {
        text.push_str(&format!(" {number:?}"));
    }
    text.push_str(&format!(" {} {} {:016x} ", what.line, what.own, what.token));
    let mut text = text.into_bytes();
    text.extend_from_slice(&pack(flat));
    text
}

/// What keep wrote, read back. None when the text is none of keep's.
pub fn kept(text: &[u8]) -> Option<(Kept, Vec<Path>)> {
    let words: Vec<&str> = std::str::from_utf8(text).ok()?.split(' ').collect();
    let words: [&str; 34] = words.try_into().ok()?;
    let flag = |word: &str| match word {
        "0" => Some(false),
        "1" => Some(true),
        _ => None,
    };
    let sixteen = |word: &str| if word.len() == 16 { u64::from_str_radix(word, 16).ok() } else { None };
    if words[0] != "1" {
        return None;
    }
    let mut numbers = [0.0f64; 26];
    for (number, word) in numbers.iter_mut().zip(&words[4..30]) {
        *number = word.parse().ok().filter(|n: &f64| n.is_finite())?;
    }
    let [left, top, right, bottom, level, offset, twist, ma, mb, mc, md, me, mf, size, across, down, x, y, sums @ ..] = numbers;
    let how = Bend { left, top, right, bottom, level, stretch: flag(words[2])?, offset, flip: flag(words[3])?, twist };
    let like = Likeness { frame: sixteen(words[1])?, middle: Pt::new(x, y), sums };
    let (matrix, grown) = ([ma, mb, mc, md, me, mf], [size, across, down]);
    let what = Kept { like, grown, how, matrix, line: words[30].parse().ok()?, own: words[31].parse().ok()?, token: sixteen(words[32])? };
    Some((what, unpack(words[33].as_bytes())?))
}
