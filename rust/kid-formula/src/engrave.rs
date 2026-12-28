//! Engraving: a picture shown by lines that follow its shapes - or guide paths near them - and are wider where it is
//! darker (pageItem.kesEngrave).
//!
//! The settings are one text of kesStyleEach's kind - "spacing = 1.2; width = thick * dark^0.7" - every name but width a
//! single number for the whole picture, width worked out at every place of every line.

use std::collections::VecDeque;

use crate::Program;
use crate::curve::{Path, Polyline, Pt, fit};
use crate::text::{Kind, plain, words};

/// The names a settings text may give, besides width - in the order Settings holds them.
pub const SETTINGS: [&str; 8] = ["spacing", "thin", "thick", "follow", "reach", "angle", "gap", "seed"];
/// What the width is worked out from, at a place: how dark the picture shows there on white paper (0 to 1), how much of
/// the place it draws on (0 to 1), and where the place is from the picture's top-left corner, in the rulers' unit.
const INPUTS: [&[u8]; 4] = [b"dark", b"cover", b"x", b"y"];
const LEAST_SPACING: f64 = 0.05;
const MOST_SPACING: f64 = 1000.0;
/// A line is never wider than this part of the spacing: wider, it would touch its neighbours.
pub const WIDEST: f64 = 0.95;

/// What a settings text says - the lengths in points, the angle in degrees.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Settings {
    /// How far apart the lines are.
    pub spacing: f64,
    /// The thinnest line and the thickest (the default width goes from one to the other as the picture darkens).
    pub thin: f64,
    pub thick: f64,
    /// How wide a part of the picture the lines' way is read over: larger, the lines follow only its large shapes.
    pub follow: f64,
    /// How far a guide path's pull reaches.
    pub reach: f64,
    /// The lines' way where neither the picture nor a guide gives one: counterclockwise from across, as the eye sees.
    pub angle: f64,
    /// Lines stop where the picture is lighter than this (0 to 1).
    pub gap: f64,
    /// Where the first line begins: another seed, another set of lines - the same seed, the same lines.
    pub seed: u64,
}

/// The defaults, in points (whatever the rulers' unit) - thick and follow are the spacing's.
const DEFAULT_SPACING: f64 = 1.5;
const DEFAULT_THIN: f64 = 0.1;
const DEFAULT_THICK: f64 = 0.8; // of the spacing
const DEFAULT_FOLLOW: f64 = 6.0; // of the spacing
const DEFAULT_REACH: f64 = 30.0;
const DEFAULT_ANGLE: f64 = 0.0;
const DEFAULT_GAP: f64 = 0.02;
const DEFAULT_SEED: f64 = 1.0;

/// How wide a line is at a place.
pub(crate) struct WidthRule {
    /// The settings text, when it gives width; None: from thin to thick as the place darkens.
    program: Option<Program>,
    thin: f64,
    thick: f64,
    unit: f64,
    line_unit: f64,
}

impl WidthRule {
    /// The width in points at a place: dark and cover 0 to 1, x and y in points from the picture's top-left. Not a
    /// number where the formula gives none.
    pub(crate) fn at(&mut self, dark: f64, cover: f64, x: f64, y: f64) -> f64 {
        match &mut self.program {
            None => self.thin + (self.thick - self.thin) * dark,
            Some(program) => {
                program.give(0, dark);
                program.give(1, cover);
                program.give(2, x / self.unit);
                program.give(3, y / self.unit);
                program.work();
                program.value(b"width") * self.line_unit
            }
        }
    }
}

/// The settings a text gives (unit: points in the rulers' unit, line_unit: points in a stroke's weight's unit).
pub fn settings(text: &[u8], unit: f64, line_unit: f64) -> Result<Settings, Vec<u8>> {
    read(text, unit, line_unit).map(|(s, _)| s)
}

/// The names a text gives a value to, by its own words: a name at a line's beginning followed by =.
fn assigned(text: &[u8]) -> Result<Vec<Vec<u8>>, Vec<u8>> {
    let tokens = words(&plain(text)?)?;
    let mut out: Vec<Vec<u8>> = Vec::new();
    let mut start = true;
    for (i, t) in tokens.iter().enumerate() {
        if t.kind == Kind::Sep {
            start = true;
            continue;
        }
        if start && t.kind == Kind::Name && tokens.get(i + 1).is_some_and(|n| n.kind == Kind::Op && n.text == b"=") && !out.contains(&t.text) {
            out.push(t.text.clone());
        }
        start = false;
    }
    Ok(out)
}

fn is_setting(name: &[u8]) -> bool {
    SETTINGS.iter().any(|s| s.as_bytes() == name)
}

/// How a setting's number is written in the formula: a length in the rulers' unit, a width in a stroke's, or as it is.
fn scale(name: &str, unit: f64, line_unit: f64) -> f64 {
    match name {
        "spacing" | "follow" | "reach" => unit,
        "thin" | "thick" => line_unit,
        _ => 1.0,
    }
}

fn text(s: &str) -> Vec<u8> {
    s.as_bytes().to_vec()
}

/// The settings and the width rule a text gives. Why not, in words that say what to write instead.
pub(crate) fn read(text_given: &[u8], unit: f64, line_unit: f64) -> Result<(Settings, WidthRule), Vec<u8>> {
    if !(unit > 0.0 && unit.is_finite() && line_unit > 0.0 && line_unit.is_finite()) {
        return Err(text("the units the lengths are read in are not numbers"));
    }
    let given_names = assigned(text_given)?;
    let gives = |name: &str| given_names.iter().any(|g| g == name.as_bytes());
    // The names that have a value before the first line: the place's, and every setting the text leaves out.
    let mut given: Vec<&[u8]> = INPUTS.to_vec();
    let left_out: Vec<&str> = SETTINGS.iter().copied().filter(|s| !gives(s)).collect();
    for s in &left_out {
        given.push(s.as_bytes());
    }
    // Nothing written - or only line breaks and semicolons: every setting its default, the width from thin to thick.
    let blank = words(&plain(text_given)?)?.iter().all(|t| t.kind == Kind::Sep || t.kind == Kind::End);
    let mut program = Program::new();
    program.compile_values(if blank { b"kmcp_blank = 0" } else { text_given }, &given)?;
    for name in given_names.iter().filter(|_| !blank) {
        if !is_setting(name) && name.as_slice() != b"width" && !program.uses(name) {
            return Err(crate::text::said(&[
                name,
                b" is given a value and nothing reads it: the settings are spacing, thin, thick, follow, reach, angle, gap, seed and width",
            ]));
        }
    }

    // The defaults of what is left out, in the formula's units - thick and follow the spacing's, so worked out twice.
    let default_of = |name: &str, spacing: f64| -> f64 {
        let points = match name {
            "spacing" => DEFAULT_SPACING,
            "thin" => DEFAULT_THIN,
            "thick" => DEFAULT_THICK * spacing,
            "follow" => DEFAULT_FOLLOW * spacing,
            "reach" => DEFAULT_REACH,
            "angle" => DEFAULT_ANGLE,
            "gap" => DEFAULT_GAP,
            _ => DEFAULT_SEED,
        };
        points / scale(name, unit, line_unit)
    };
    let give_left_out = |program: &mut Program, spacing: f64| {
        for (k, name) in left_out.iter().enumerate() {
            program.give(INPUTS.len() + k, default_of(name, spacing));
        }
    };
    let give_place = |program: &mut Program, dark: f64, cover: f64, x: f64, y: f64| {
        for (k, v) in [dark, cover, x, y].into_iter().enumerate() {
            program.give(k, v);
        }
    };
    let read_all = |program: &Program| -> [f64; 8] {
        let mut out = [0.0; 8];
        for (k, name) in SETTINGS.iter().enumerate() {
            out[k] = program.value(name.as_bytes()) * scale(name, unit, line_unit);
        }
        out
    };
    give_left_out(&mut program, DEFAULT_SPACING);
    give_place(&mut program, 0.0, 0.0, 0.0, 0.0);
    program.work();
    let spacing = program.value(b"spacing") * unit;
    give_left_out(&mut program, if spacing.is_finite() { spacing } else { DEFAULT_SPACING });
    program.work();
    let first = read_all(&program);
    give_place(&mut program, 1.0, 1.0, 100.0, 100.0);
    program.work();
    let second = read_all(&program);
    for (k, name) in SETTINGS.iter().enumerate() {
        let (a, b) = (first[k], second[k]);
        if a != b && !(a.is_nan() && b.is_nan()) {
            return Err(format!("{name} is one number for the whole picture: it cannot read dark, cover, x or y").into_bytes());
        }
    }
    let [spacing, thin, thick, follow, reach, angle, gap, seed] = first;
    let number = |v: f64| if v.is_finite() { format!("{v}") } else { "not a number".to_string() };
    if !(LEAST_SPACING..=MOST_SPACING).contains(&spacing) {
        return Err(format!(
            "spacing - how far apart the lines are - is {} points: it is from {LEAST_SPACING} to {MOST_SPACING} points",
            number(spacing)
        )
        .into_bytes());
    }
    if !(thin >= 0.0 && thin.is_finite()) {
        return Err(format!("thin - the thinnest line - is {}: it is 0 or more", number(thin)).into_bytes());
    }
    // The thinnest line left to its default is never wider than the thickest: spacing = 0.1 alone makes thick 0.08.
    let thin = if gives("thin") { thin } else { thin.min(thick) };
    if !(thick.is_finite() && thick >= thin) {
        return Err(format!("thin ({}) is more than thick ({}): the thinnest line is not wider than the thickest", number(thin), number(thick)).into_bytes());
    }
    if !(follow >= spacing / 2.0 && follow.is_finite()) {
        return Err(format!("follow - how wide a part of the picture the lines' way is read over - is {}: it is at least half the spacing", number(follow)).into_bytes());
    }
    if !(reach > 0.0 && reach.is_finite()) {
        return Err(format!("reach - how far a guide path's pull reaches - is {}: it is more than 0", number(reach)).into_bytes());
    }
    if !angle.is_finite() {
        return Err(text("angle - the lines' way where nothing else gives one, in degrees - is not a number"));
    }
    if !(0.0..=1.0).contains(&gap) {
        return Err(format!("gap - how light a place is where lines stop, 0 to 1 - is {}", number(gap)).into_bytes());
    }
    if !(0.0..2147483648.0).contains(&seed) {
        return Err(format!("seed - where the first line begins - is {}: a whole number from 0", number(seed)).into_bytes());
    }
    let thick = thick.min(WIDEST * spacing);
    let thin = thin.min(thick);
    let settings = Settings { spacing, thin, thick, follow, reach, angle, gap, seed: seed.round() as u64 };
    let rule = WidthRule { program: if gives("width") { Some(program) } else { None }, thin, thick, unit, line_unit };
    Ok((settings, rule))
}

// ---------------------------------------------------------------------------------------------------------------------
// The engraving: the picture's flow, the guides' pull, the lines traced along both, and the lines' outlines.

/// The picture as the plug-in drew it: how dark each place shows on white paper and how much of the place the picture
/// covers (0 to 1 each, rows from the top), and the box the grid fills, in pasteboard points (y grows downward).
pub struct Grid<'a> {
    pub dark: &'a [f32],
    pub cover: &'a [f32],
    pub width: usize,
    pub height: usize,
    pub left: f64,
    pub top: f64,
    pub right: f64,
    pub bottom: f64,
}

/// What an engraving made: one closed outline for each stretch of line, how many there are and how many knots.
#[derive(Debug)]
pub struct Made {
    pub paths: Vec<Path>,
    pub lines: usize,
    pub knots: usize,
}

/// The most pixels a picture is read at (the plug-in draws at most 1,600 on the longer side).
const MOST_PIXELS: usize = 16_000_000;
/// The most steps all the lines' centres may take together, by an estimate made before any line is traced.
const MOST_STEPS: f64 = 8.0e6;
/// The most places a spacing apart in the picture's box: where lines may begin, and what the tables over the box are as long as - no
/// more of them than there is memory for, which when it runs out takes InDesign with it.
const MOST_PLACES: f64 = 2.0e7;
/// The most steps one line takes, each way from where it begins.
const MOST_LINE_STEPS: usize = 10_000;
/// The most points the guides are read at, and the most work laying their pull over the picture.
const MOST_GUIDE_SAMPLES: usize = 1_000_000;
const MOST_GUIDE_WORK: f64 = 4.0e8;
/// How much the angle setting pulls - where neither the picture nor a guide gives a way, it is the way.
const ANGLE_PULL: f64 = 0.05;
/// Below this, a place gives no way at all: a line stops there.
const LEAST_FLOW: f64 = 1.0e-6;

fn nothing(gap: f64) -> Vec<u8> {
    format!("nothing to engrave: the picture draws nothing darker than gap {gap} (or nothing at all) inside its box").into_bytes()
}

/// A spacing to suggest, in the script's unit: rounded up to two decimals.
fn suggest(spacing_points: f64, factor: f64, unit: f64) -> f64 {
    (spacing_points / unit * factor * 100.0).ceil() / 100.0
}

fn too_fine(spacing_points: f64, factor: f64, unit: f64) -> Vec<u8> {
    format!("the engraving is too fine for this picture: make spacing {} or more", suggest(spacing_points, factor.max(1.1), unit)).into_bytes()
}

/// A value of a grid at a place given in pixels from the first pixel's centre: bilinear between centres, the edge's value
/// past the edge.
fn sample(data: &[f32], w: usize, h: usize, fx: f64, fy: f64) -> f64 {
    let fx = fx.clamp(0.0, (w - 1) as f64);
    let fy = fy.clamp(0.0, (h - 1) as f64);
    let (i, j) = (fx as usize, fy as usize);
    let (i1, j1) = ((i + 1).min(w - 1), (j + 1).min(h - 1));
    let (u, v) = (fx - i as f64, fy - j as f64);
    let at = |a: usize, b: usize| f64::from(data[b * w + a]);
    (at(i, j) * (1.0 - u) + at(i1, j) * u) * (1.0 - v) + (at(i, j1) * (1.0 - u) + at(i1, j1) * u) * v
}

/// The picture, read at any place of its box.
struct Picture<'a> {
    dark: &'a [f32],
    cover: &'a [f32],
    w: usize,
    h: usize,
    left: f64,
    top: f64,
    right: f64,
    bottom: f64,
    /// A pixel's size, in points.
    sx: f64,
    sy: f64,
}

impl<'a> Picture<'a> {
    fn of(grid: &Grid<'a>) -> Result<Picture<'a>, Vec<u8>> {
        let (w, h) = (grid.width, grid.height);
        let whole = w > 0 && h > 0 && w.checked_mul(h).is_some_and(|n| n <= MOST_PIXELS && grid.dark.len() == n && grid.cover.len() == n);
        let boxed = [grid.left, grid.top, grid.right, grid.bottom].iter().all(|v| v.is_finite()) && grid.right > grid.left && grid.bottom > grid.top;
        if !whole || !boxed {
            return Err(text("the picture could not be read: its grid of pixels is not whole"));
        }
        Ok(Picture {
            dark: grid.dark,
            cover: grid.cover,
            w,
            h,
            left: grid.left,
            top: grid.top,
            right: grid.right,
            bottom: grid.bottom,
            sx: (grid.right - grid.left) / w as f64,
            sy: (grid.bottom - grid.top) / h as f64,
        })
    }

    fn at(&self, data: &[f32], p: Pt) -> f64 {
        sample(data, self.w, self.h, (p.x - self.left) / self.sx - 0.5, (p.y - self.top) / self.sy - 0.5)
    }

    fn dark(&self, p: Pt) -> f64 {
        self.at(self.dark, p)
    }

    fn cover(&self, p: Pt) -> f64 {
        self.at(self.cover, p)
    }

    fn inside(&self, p: Pt) -> bool {
        p.x >= self.left && p.x <= self.right && p.y >= self.top && p.y <= self.bottom
    }

    /// Whether a line may begin here: on the picture, and darker than the gap.
    fn drawn(&self, p: Pt, gap: f64) -> bool {
        self.inside(p) && self.cover(p) >= 0.5 && self.dark(p) >= gap
    }
}

/// One line of a grid blurred, Gaussian: a small sigma with the kernel itself, a large one with three box passes.
fn blur_line(input: &[f64], sigma: f64, out: &mut Vec<f64>, spare: &mut Vec<f64>) {
    let n = input.len();
    out.clear();
    out.extend_from_slice(input);
    if n < 2 || !(sigma >= 0.5) {
        return;
    }
    let clamp = |k: isize| k.clamp(0, n as isize - 1) as usize;
    if sigma <= 3.0 {
        let r = (3.0 * sigma).ceil() as isize;
        let kernel: Vec<f64> = (-r..=r).map(|k| (-(k * k) as f64 / (2.0 * sigma * sigma)).exp()).collect();
        let total: f64 = kernel.iter().sum();
        for (i, o) in out.iter_mut().enumerate() {
            let mut sum = 0.0;
            for (j, k) in (-r..=r).enumerate() {
                sum += kernel[j] * input[clamp(i as isize + k)];
            }
            *o = sum / total;
        }
        return;
    }
    // Three boxes of one width make a Gaussian of nearly this sigma: each box's variance (w * w - 1) / 12.
    let mut width = (4.0 * sigma * sigma + 1.0).sqrt().floor() as usize;
    if width.is_multiple_of(2) {
        width -= 1;
    }
    let r = (width / 2) as isize;
    for _ in 0..3 {
        spare.clear();
        spare.extend_from_slice(out);
        let mut sum = 0.0;
        for k in -r..=r {
            sum += spare[clamp(k)];
        }
        for (i, o) in out.iter_mut().enumerate() {
            *o = sum / width as f64;
            sum += spare[clamp(i as isize + r + 1)] - spare[clamp(i as isize - r)];
        }
    }
}

/// A grid blurred across (sigma_x pixels) and down (sigma_y).
fn blur(data: &mut [f32], w: usize, h: usize, sigma_x: f64, sigma_y: f64) {
    let (mut line, mut out, mut spare) = (Vec::new(), Vec::new(), Vec::new());
    for row in data.chunks_mut(w) {
        line.clear();
        line.extend(row.iter().map(|&v| f64::from(v)));
        blur_line(&line, sigma_x, &mut out, &mut spare);
        for (v, &o) in row.iter_mut().zip(out.iter()) {
            *v = o as f32;
        }
    }
    for x in 0..w {
        line.clear();
        line.extend((0..h).map(|y| f64::from(data[y * w + x])));
        blur_line(&line, sigma_y, &mut out, &mut spare);
        for (y, &o) in out.iter().enumerate() {
            data[y * w + x] = o as f32;
        }
    }
}

/// The picture's own way at every pixel, as a doubled angle (a way and its opposite are one): along the places of equal
/// darkness, read over the follow setting's width (the structure tensor). Its length is how sure the way is, 0 to 1.
fn picture_flow(pic: &Picture, follow: f64) -> (Vec<f32>, Vec<f32>) {
    let (w, h) = (pic.w, pic.h);
    let mut d: Vec<f32> = pic.dark.to_vec();
    blur(&mut d, w, h, 1.0, 1.0);
    let n = w * h;
    let (mut xx, mut xy, mut yy) = (vec![0f32; n], vec![0f32; n], vec![0f32; n]);
    for y in 0..h {
        let (up, down) = (y.saturating_sub(1), (y + 1).min(h - 1));
        for x in 0..w {
            let (left, right) = (x.saturating_sub(1), (x + 1).min(w - 1));
            let gx = f64::from(d[y * w + right] - d[y * w + left]) / ((right - left).max(1) as f64 * pic.sx);
            let gy = f64::from(d[down * w + x] - d[up * w + x]) / ((down - up).max(1) as f64 * pic.sy);
            let i = y * w + x;
            xx[i] = (gx * gx) as f32;
            xy[i] = (gx * gy) as f32;
            yy[i] = (gy * gy) as f32;
        }
    }
    drop(d);
    for t in [&mut xx, &mut xy, &mut yy] {
        blur(t, w, h, follow / pic.sx, follow / pic.sy);
    }
    // The gradient's way doubled is (xx - yy, 2xy); the way along equal darkness is a quarter turn from it - doubled, the
    // opposite.
    for i in 0..n {
        let (a, b, c) = (f64::from(xx[i]), f64::from(xy[i]), f64::from(yy[i]));
        let t = a + c + 1.0e-12;
        xx[i] = (-(a - c) / t) as f32;
        xy[i] = (-2.0 * b / t) as f32;
    }
    (xx, xy)
}

/// The guides' pull: at every node of a lattice of the spacing, their way (doubled, of length 1) and how strongly they
/// pull there (0 to 1).
struct Pull {
    w: usize,
    h: usize,
    left: f64,
    top: f64,
    cell: f64,
    x: Vec<f32>,
    y: Vec<f32>,
    weight: Vec<f32>,
}

impl Pull {
    fn at(&self, p: Pt) -> (Pt, f64) {
        let (fx, fy) = ((p.x - self.left) / self.cell, (p.y - self.top) / self.cell);
        let way = Pt::new(sample(&self.x, self.w, self.h, fx, fy), sample(&self.y, self.w, self.h, fx, fy));
        (way, sample(&self.weight, self.w, self.h, fx, fy))
    }
}

/// The guides read every half spacing - each point with the way its piece goes, doubled - and their pull laid over the
/// picture's box. None when no guide has a length.
fn guide_pull(guides: &[Polyline], pic: &Picture, s: &Settings, unit: f64) -> Result<Option<Pull>, Vec<u8>> {
    let step = s.spacing / 2.0;
    let mut samples: Vec<(Pt, Pt)> = Vec::new();
    for guide in guides {
        let n = guide.points.len();
        if n < 2 {
            continue; // a point has no way
        }
        let pieces = if guide.closed { n } else { n - 1 };
        let mut carry = 0.0;
        for k in 0..pieces {
            let (a, b) = (guide.points[k], guide.points[(k + 1) % n]);
            let (dx, dy) = (b.x - a.x, b.y - a.y);
            let long = dx.hypot(dy);
            if !(long > 0.0) || !long.is_finite() || !a.x.is_finite() || !a.y.is_finite() {
                continue;
            }
            let doubled = 2.0 * dy.atan2(dx);
            let way = Pt::new(doubled.cos(), doubled.sin());
            let mut at = carry;
            while at <= long {
                samples.push((Pt::new(a.x + dx * at / long, a.y + dy * at / long), way));
                if samples.len() > MOST_GUIDE_SAMPLES {
                    return Err(format!("the guide paths are too long for this spacing: make spacing {} or more", suggest(s.spacing, 2.0, unit)).into_bytes());
                }
                at += step;
            }
            carry = at - long;
        }
    }
    if samples.is_empty() {
        return Ok(None);
    }
    let cell = s.spacing;
    let w = ((pic.right - pic.left) / cell).ceil() as usize + 1;
    let h = ((pic.bottom - pic.top) / cell).ceil() as usize + 1;
    let radius = 3.0 * s.reach;
    let across = ((2.0 * radius / cell).ceil() + 1.0).min(w as f64) * ((2.0 * radius / cell).ceil() + 1.0).min(h as f64);
    if samples.len() as f64 * across > MOST_GUIDE_WORK {
        return Err(text("the guides reach too far for this spacing: make reach smaller or spacing larger"));
    }
    let n = w * h;
    let (mut sum_x, mut sum_y, mut most) = (vec![0f64; n], vec![0f64; n], vec![0f64; n]);
    for (p, way) in &samples {
        let first = |v: f64| ((v - radius) / cell).floor().max(0.0) as usize;
        let last = |v: f64, size: usize| (((v + radius) / cell).ceil().max(0.0) as usize).min(size - 1);
        let (a0, a1) = (first(p.x - pic.left), last(p.x - pic.left, w));
        let (b0, b1) = (first(p.y - pic.top), last(p.y - pic.top, h));
        for b in b0..=b1 {
            for a in a0..=a1 {
                let (nx, ny) = (pic.left + a as f64 * cell, pic.top + b as f64 * cell);
                let d = (nx - p.x).hypot(ny - p.y);
                if d > radius {
                    continue;
                }
                let weight = (-(d / s.reach) * (d / s.reach)).exp();
                let i = b * w + a;
                sum_x[i] += weight * way.x;
                sum_y[i] += weight * way.y;
                if weight > most[i] {
                    most[i] = weight;
                }
            }
        }
    }
    let (mut x, mut y, mut weight) = (vec![0f32; n], vec![0f32; n], vec![0f32; n]);
    for i in 0..n {
        let long = sum_x[i].hypot(sum_y[i]);
        if long > 1.0e-12 {
            x[i] = (sum_x[i] / long) as f32;
            y[i] = (sum_y[i] / long) as f32;
        }
        weight[i] = most[i] as f32;
    }
    Ok(Some(Pull { w, h, left: pic.left, top: pic.top, cell, x, y, weight }))
}

/// The way lines go at any place: the guides' where they pull, the picture's where they do not, and the angle's where
/// neither gives one.
struct Flow<'a> {
    pic: Picture<'a>,
    x: Vec<f32>,
    y: Vec<f32>,
    pull: Option<Pull>,
    angle: Pt,
}

impl Flow<'_> {
    /// A way at a place, of length 1 - or the opposite one: the caller turns it to agree with where it was going.
    fn way(&self, p: Pt) -> Option<Pt> {
        let mut v = Pt::new(self.pic.at(&self.x, p), self.pic.at(&self.y, p));
        if let Some(pull) = &self.pull {
            let (g, w) = pull.at(p);
            v = Pt::new(w * g.x + (1.0 - w) * v.x, w * g.y + (1.0 - w) * v.y);
        }
        v = Pt::new(v.x + self.angle.x, v.y + self.angle.y);
        if !(v.x.hypot(v.y) >= LEAST_FLOW) {
            return None;
        }
        let half = v.y.atan2(v.x) / 2.0;
        Some(Pt::new(half.cos(), half.sin()))
    }
}

/// How many places a spacing apart stand across the picture's box, and how many down.
fn places_of(pic: &Picture, spacing: f64) -> (f64, f64) {
    (((pic.right - pic.left) / spacing).floor().max(1.0), ((pic.bottom - pic.top) / spacing).floor().max(1.0))
}

fn flow<'a>(grid: &Grid<'a>, guides: &[Polyline], s: &Settings, unit: f64) -> Result<Flow<'a>, Vec<u8>> {
    let pic = Picture::of(grid)?;
    let (cols, rows) = places_of(&pic, s.spacing);
    if cols * rows > MOST_PLACES {
        return Err(too_fine(s.spacing, (cols * rows / MOST_PLACES).sqrt() * 1.1, unit));
    }
    let pull = guide_pull(guides, &pic, s, unit)?;
    let (x, y) = picture_flow(&pic, s.follow);
    // The angle is counterclockwise as the eye sees it: the way (cos a, -sin a) with y downward - doubled, (cos 2a, -sin 2a).
    let a = s.angle.to_radians();
    let angle = Pt::new(ANGLE_PULL * (2.0 * a).cos(), -ANGLE_PULL * (2.0 * a).sin());
    Ok(Flow { pic, x, y, pull, angle })
}

/// A point of a traced line, kept where lines are looked for.
#[derive(Clone, Copy)]
struct Mark {
    p: Pt,
    line: u32,
    /// Steps from where its line began: forward up, backward down.
    index: i32,
}

/// The traced lines' points, in cells of the spacing.
struct Marks {
    left: f64,
    top: f64,
    cell: f64,
    w: usize,
    h: usize,
    cells: Vec<Vec<Mark>>,
}

impl Marks {
    fn new(pic: &Picture, cell: f64) -> Marks {
        let w = ((pic.right - pic.left) / cell).ceil() as usize + 1;
        let h = ((pic.bottom - pic.top) / cell).ceil() as usize + 1;
        Marks { left: pic.left, top: pic.top, cell, w, h, cells: vec![Vec::new(); w * h] }
    }

    fn place(&self, p: Pt) -> (isize, isize) {
        (((p.x - self.left) / self.cell).floor() as isize, ((p.y - self.top) / self.cell).floor() as isize)
    }

    fn add(&mut self, mark: Mark, touched: &mut Vec<usize>) {
        let (a, b) = self.place(mark.p);
        let i = b.clamp(0, self.h as isize - 1) as usize * self.w + a.clamp(0, self.w as isize - 1) as usize;
        self.cells[i].push(mark);
        touched.push(i);
    }

    /// How far the nearest point of another line is - or of `line` itself, more than `old` steps from `index`; `within`
    /// (at most a cell) when none is nearer.
    fn nearest(&self, p: Pt, within: f64, line: u32, index: i32, old: i32) -> f64 {
        // Only the cells the circle of `within` reaches: at most two each way.
        let (a0, b0) = self.place(Pt::new(p.x - within, p.y - within));
        let (a1, b1) = self.place(Pt::new(p.x + within, p.y + within));
        let mut near2 = within * within;
        for cb in b0.max(0)..=b1.min(self.h as isize - 1) {
            for ca in a0.max(0)..=a1.min(self.w as isize - 1) {
                for m in &self.cells[cb as usize * self.w + ca as usize] {
                    if m.line == line && (m.index - index).abs() <= old {
                        continue;
                    }
                    let (dx, dy) = (m.p.x - p.x, m.p.y - p.y);
                    near2 = near2.min(dx * dx + dy * dy);
                }
            }
        }
        near2.sqrt()
    }

    fn near(&self, p: Pt, within: f64, line: u32, index: i32, old: i32) -> bool {
        self.nearest(p, within, line, index, old) < within
    }

    /// A line taken back: its points are the last ones of every cell it touched.
    fn take_back(&mut self, line: u32, touched: &[usize]) {
        for &i in touched.iter().rev() {
            while self.cells[i].last().is_some_and(|m| m.line == line) {
                self.cells[i].pop();
            }
        }
    }
}

fn length_of(points: &[Pt]) -> f64 {
    points.windows(2).map(|w| (w[1].x - w[0].x).hypot(w[1].y - w[0].y)).sum()
}

/// How many steps a line's own point is old after: from there on it stands beside the line as another line's does.
const OLD: i32 = 8;

/// One line traced both ways from `seed`, its points kept in `marks`; None (and nothing kept) when it is shorter than
/// two spacings.
fn grow(flow: &Flow, marks: &mut Marks, seed: Pt, id: u32, s: &Settings) -> Option<Vec<Pt>> {
    let start = flow.way(seed)?;
    let step = s.spacing / 4.0;
    let keep_off = s.spacing / 2.0;
    let mut touched = Vec::new();
    marks.add(Mark { p: seed, line: id, index: 0 }, &mut touched);
    let mut halves: [Vec<Pt>; 2] = [Vec::new(), Vec::new()];
    for (half, sign) in halves.iter_mut().zip([1i32, -1i32]) {
        let mut p = seed;
        let mut going = Pt::new(start.x * f64::from(sign), start.y * f64::from(sign));
        let mut index = 0i32;
        for _ in 0..MOST_LINE_STEPS {
            // The midpoint's way (second-order Runge-Kutta), each way turned to agree with the one before it.
            let Some(mut first) = flow.way(p) else { break };
            if first.x * going.x + first.y * going.y < 0.0 {
                first = Pt::new(-first.x, -first.y);
            }
            let mid = Pt::new(p.x + first.x * step / 2.0, p.y + first.y * step / 2.0);
            if !flow.pic.inside(mid) {
                break;
            }
            let Some(mut second) = flow.way(mid) else { break };
            if second.x * first.x + second.y * first.y < 0.0 {
                second = Pt::new(-second.x, -second.y);
            }
            let next = Pt::new(p.x + second.x * step, p.y + second.y * step);
            if !flow.pic.inside(next) || flow.pic.cover(next) < 0.5 {
                break;
            }
            index += sign;
            if marks.near(next, keep_off, id, index, OLD) {
                break;
            }
            marks.add(Mark { p: next, line: id, index }, &mut touched);
            half.push(next);
            p = next;
            going = second;
        }
    }
    let [forward, backward] = halves;
    let mut line: Vec<Pt> = backward.into_iter().rev().collect();
    line.push(seed);
    line.extend(forward);
    if length_of(&line) < 2.0 * s.spacing {
        marks.take_back(id, &touched);
        return None;
    }
    Some(line)
}

/// The way across a line at its point i: a quarter turn from the way along it there.
fn across(line: &[Pt], i: usize) -> Pt {
    let (a, b) = (line[i.saturating_sub(1)], line[(i + 1).min(line.len() - 1)]);
    let (dx, dy) = (b.x - a.x, b.y - a.y);
    let long = dx.hypot(dy);
    if long > 0.0 { Pt::new(-dy / long, dx / long) } else { Pt::new(0.0, 0.0) }
}

/// The lines' centres: evenly spaced lines along the flow (Jobard and Lefer), the first from where the seed says, each
/// next one a spacing beside one already traced, and the places none reaches from a search in rows.
fn lines_of(flow: &Flow, s: &Settings, unit: f64) -> Result<Vec<Vec<Pt>>, Vec<u8>> {
    let pic = &flow.pic;
    let apart = s.spacing;
    let (cols, rows) = places_of(pic, apart);
    let places = cols * rows;
    let (cols, rows) = (cols as usize, rows as usize);
    let total = cols * rows;
    let node = |k: usize| Pt::new(pic.left + ((k % cols) as f64 + 0.5) * apart, pic.top + ((k / cols) as f64 + 0.5) * apart);
    // How much will be traced, estimated from a sample of the places before anything is: four steps to a spacing of line
    // for every place a line may be.
    let stride = ((places / 1.0e6).sqrt().ceil() as usize).max(1);
    let (mut looked, mut drawn) = (0usize, 0usize);
    for b in (0..rows).step_by(stride) {
        for a in (0..cols).step_by(stride) {
            looked += 1;
            if pic.drawn(node(b * cols + a), s.gap) {
                drawn += 1;
            }
        }
    }
    let steps = drawn as f64 / looked.max(1) as f64 * places * 4.0;
    if steps > MOST_STEPS {
        return Err(too_fine(s.spacing, (steps / MOST_STEPS).sqrt() * 1.1, unit));
    }

    let mut marks = Marks::new(pic, apart);
    let mut out: Vec<Vec<Pt>> = Vec::new();
    let mut queue: VecDeque<Pt> = VecDeque::new();
    let free = |marks: &Marks, p: Pt| !marks.near(p, 0.99 * apart, u32::MAX, 0, 0);
    let try_line = |marks: &mut Marks, queue: &mut VecDeque<Pt>, out: &mut Vec<Vec<Pt>>, p: Pt| -> bool {
        let Some(line) = grow(flow, marks, p, out.len() as u32, s) else { return false };
        // Not from the line's beginning on: and further on for each line: rings round one place would all begin side by side, and their thin ends make a
        // white seam across them.
        let from = line.len() * (out.len() * 5 % 13) / 13;
        for i in (0..line.len()).step_by(2).map(|i| (from + i) % line.len()) {
            let n = across(&line, i);
            for side in [1.0, -1.0] {
                queue.push_back(Pt::new(line[i].x + side * n.x * apart, line[i].y + side * n.y * apart));
            }
        }
        out.push(line);
        true
    };

    // The first line: the box's middle for seed 1, a place the seed picks for any other - moved on in rows to the first
    // place a line may begin.
    let target = if s.seed == 1 {
        Pt::new((pic.left + pic.right) / 2.0, (pic.top + pic.bottom) / 2.0)
    } else {
        let mut state = s.seed.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        let mut next = || {
            state = state.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
            (state >> 11) as f64 / (1u64 << 53) as f64
        };
        let (u, v) = (next(), next());
        Pt::new(pic.left + u * (pic.right - pic.left), pic.top + v * (pic.bottom - pic.top))
    };
    let a0 = (((target.x - pic.left) / apart).floor().max(0.0) as usize).min(cols - 1);
    let b0 = (((target.y - pic.top) / apart).floor().max(0.0) as usize).min(rows - 1);
    let k0 = b0 * cols + a0;
    for t in 0..total {
        let p = node((k0 + t) % total);
        if pic.drawn(p, s.gap) && try_line(&mut marks, &mut queue, &mut out, p) {
            break;
        }
    }
    // Then a spacing beside the lines traced, first in, first out; when none is left, the next free place in rows.
    let mut scan = 0usize;
    loop {
        while let Some(p) = queue.pop_front() {
            if pic.drawn(p, s.gap) && free(&marks, p) {
                try_line(&mut marks, &mut queue, &mut out, p);
            }
        }
        let mut began = false;
        while scan < total && !began {
            let p = node(scan);
            scan += 1;
            if pic.drawn(p, s.gap) && free(&marks, p) {
                began = try_line(&mut marks, &mut queue, &mut out, p);
            }
        }
        if !began {
            break;
        }
    }
    Ok(out)
}

/// The lines' centres for the picture, the guides and the settings - what the tests look at.
#[cfg(test)]
pub(crate) fn trace(grid: &Grid, guides: &[Polyline], s: &Settings) -> Result<Vec<Vec<Pt>>, Vec<u8>> {
    let flow = flow(grid, guides, s, 1.0)?;
    lines_of(&flow, s, 1.0)
}

/// The outlines of the lines: each line cut where the picture is lighter than the gap or the width is none, each stretch
/// as wide as the width rule says (at most WIDEST of the spacing, thinning to a point over a spacing at either end), its
/// two sides joined round its ends and followed with Bezier paths.
fn outlines(flow: &Flow, lines: &[Vec<Pt>], rule: &mut WidthRule, s: &Settings, unit: f64, most_knots: usize) -> Result<(Vec<Path>, usize), Vec<u8>> {
    let pic = &flow.pic;
    let widest = WIDEST * s.spacing;
    let tolerance = (s.spacing / 50.0).max(0.005);
    let mut paths: Vec<Path> = Vec::new();
    let mut made = 0usize;
    let refuse = || format!("the engraving needs more than {most_knots} points: make spacing {} or more", suggest(s.spacing, 1.5, unit)).into_bytes();
    let mut marks = Marks::new(pic, s.spacing);
    let mut touched = Vec::new();
    for (id, line) in lines.iter().enumerate() {
        for (i, &p) in line.iter().enumerate() {
            marks.add(Mark { p, line: id as u32, index: i as i32 }, &mut touched);
        }
        touched.clear();
    }
    for (id, line) in lines.iter().enumerate() {
        let n = line.len();
        let mut wide = vec![0.0f64; n];
        let mut keep = vec![false; n];
        for i in 0..n {
            let p = line[i];
            let dark = pic.dark(p);
            let w = rule.at(dark, pic.cover(p), p.x - pic.left, p.y - pic.top);
            // As much thinner as the next line is nearer than a spacing: lines that crowd are as dark together, and stay apart.
            let crowd = marks.nearest(p, s.spacing, id as u32, i as i32, OLD) / s.spacing;
            let w = if w.is_finite() { w.clamp(0.0, widest) * crowd } else { 0.0 };
            wide[i] = w;
            keep[i] = dark >= s.gap && w > 0.0;
        }
        let mut i = 0;
        while i < n {
            if !keep[i] {
                i += 1;
                continue;
            }
            let from = i;
            while i < n && keep[i] {
                i += 1;
            }
            let run = &line[from..i];
            if run.len() < 2 {
                continue;
            }
            let mut along = vec![0.0f64; run.len()];
            for k in 1..run.len() {
                along[k] = along[k - 1] + (run[k].x - run[k - 1].x).hypot(run[k].y - run[k - 1].y);
            }
            let long = along[run.len() - 1];
            if long < s.spacing {
                continue;
            }
            let m = run.len();
            let mut outline = vec![Pt::default(); 2 * m + 1];
            for k in 0..m {
                let thin_end = (along[k] / s.spacing).min((long - along[k]) / s.spacing).min(1.0);
                let half = wide[from + k] * thin_end / 2.0;
                let c = across(run, k);
                outline[k] = Pt::new(run[k].x + c.x * half, run[k].y + c.y * half);
                outline[2 * m - 1 - k] = Pt::new(run[k].x - c.x * half, run[k].y - c.y * half);
            }
            outline[2 * m] = outline[0];
            // Followed at one pace, by its length: a fit tells a corner by how the curve turns as it goes.
            let mut up_to = vec![0.0f64; outline.len()];
            for k in 1..outline.len() {
                up_to[k] = up_to[k - 1] + (outline[k].x - outline[k - 1].x).hypot(outline[k].y - outline[k - 1].y);
            }
            let around = up_to[up_to.len() - 1];
            if !(around > 0.0) {
                continue;
            }
            let mut curve = |u: f64, point: &mut Pt| -> bool {
                let at = u.clamp(0.0, 1.0) * around;
                let k = up_to.partition_point(|&reached| !(at < reached)).min(up_to.len() - 1).max(1);
                let span = up_to[k] - up_to[k - 1];
                let part = if span > 0.0 { (at - up_to[k - 1]) / span } else { 0.0 };
                let (a, b) = (outline[k - 1], outline[k]);
                *point = Pt::new(a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part);
                true
            };
            if made >= most_knots {
                return Err(refuse());
            }
            let had = paths.len();
            match fit(&mut curve, 0.0, 1.0, tolerance, most_knots - made, &mut paths) {
                Ok(()) => {}
                Err(no) if no.too_many => return Err(refuse()),
                Err(_) => {
                    paths.truncate(had);
                    continue;
                }
            }
            for path in &mut paths[had..] {
                path.closed = true;
                made += path.knots.len();
            }
            if made > most_knots {
                return Err(refuse());
            }
        }
    }
    Ok((paths, made))
}

/// The engraving of a picture: its outlines, as closed paths in the grid's points. guides: paths whose way the lines
/// take near them (within the reach setting). text: the settings (see read). unit, line_unit: points in the rulers' unit
/// and in a stroke weight's. most_knots: the ceiling on the knots of all the outlines together.
/// Why not, in words that say what to change: the settings, nothing dark enough to engrave, too fine an engraving.
pub fn engrave(grid: &Grid, guides: &[Polyline], text_given: &[u8], unit: f64, line_unit: f64, most_knots: usize) -> Result<Made, Vec<u8>> {
    let (s, mut rule) = read(text_given, unit, line_unit)?;
    let flow = flow(grid, guides, &s, unit)?;
    let lines = lines_of(&flow, &s, unit)?;
    if lines.is_empty() {
        return Err(nothing(s.gap));
    }
    let (paths, knots) = outlines(&flow, &lines, &mut rule, &s, unit, most_knots)?;
    if paths.is_empty() {
        return Err(nothing(s.gap));
    }
    Ok(Made { lines: paths.len(), knots, paths })
}

#[cfg(test)]
mod engrave_tests {
    use super::*;
    use crate::curve::bounds;

    /// A picture of w x h pixels over a box from (0, 0) to (right, bottom): dark from the place, covered all over.
    struct Pic {
        dark: Vec<f32>,
        cover: Vec<f32>,
        w: usize,
        h: usize,
        right: f64,
        bottom: f64,
    }

    impl Pic {
        fn new(w: usize, h: usize, right: f64, bottom: f64, dark: impl Fn(f64, f64) -> f64) -> Pic {
            let mut d = Vec::with_capacity(w * h);
            for y in 0..h {
                for x in 0..w {
                    let (px, py) = ((x as f64 + 0.5) * right / w as f64, (y as f64 + 0.5) * bottom / h as f64);
                    d.push(dark(px, py).clamp(0.0, 1.0) as f32);
                }
            }
            Pic { dark: d, cover: vec![1.0; w * h], w, h, right, bottom }
        }

        fn square(dark: impl Fn(f64, f64) -> f64) -> Pic {
            Pic::new(200, 200, 100.0, 100.0, dark)
        }

        fn grid(&self) -> Grid<'_> {
            Grid { dark: &self.dark, cover: &self.cover, width: self.w, height: self.h, left: 0.0, top: 0.0, right: self.right, bottom: self.bottom }
        }
    }

    fn go(pic: &Pic, guides: &[Polyline], text: &str) -> Result<Made, String> {
        engrave(&pic.grid(), guides, text.as_bytes(), 1.0, 1.0, 300_000).map_err(|e| String::from_utf8(e).unwrap())
    }

    fn centres(pic: &Pic, guides: &[Polyline], text: &str) -> Vec<Vec<Pt>> {
        let s = settings(text.as_bytes(), 1.0, 1.0).unwrap();
        trace(&pic.grid(), guides, &s).unwrap()
    }

    /// The sums of |dx| and |dy| over the centres' pieces whose middle `which` takes.
    fn moves(lines: &[Vec<Pt>], which: impl Fn(Pt) -> bool) -> (f64, f64) {
        let (mut across, mut down) = (0.0, 0.0);
        for line in lines {
            for w in line.windows(2) {
                if which(Pt::new((w[0].x + w[1].x) / 2.0, (w[0].y + w[1].y) / 2.0)) {
                    across += (w[1].x - w[0].x).abs();
                    down += (w[1].y - w[0].y).abs();
                }
            }
        }
        (across, down)
    }

    fn radial() -> Pic {
        Pic::square(|x, y| 1.0 - (x - 50.0).hypot(y - 50.0) / 70.0)
    }

    #[test]
    fn same_twice() {
        let pic = Pic::square(|x, y| (x + y) / 200.0);
        let (a, b) = (go(&pic, &[], "").unwrap(), go(&pic, &[], "").unwrap());
        assert!(a.lines > 10, "{} lines", a.lines);
        assert_eq!(a.paths, b.paths);
        assert_eq!((a.lines, a.knots), (b.lines, b.knots));
    }

    #[test]
    fn seed_moves_lines() {
        let pic = Pic::square(|x, y| (x + y) / 200.0);
        let (a, b) = (go(&pic, &[], "").unwrap(), go(&pic, &[], "seed = 7").unwrap());
        assert_ne!(a.paths, b.paths);
    }

    /// Lines of equal darkness that fan out from a point left of the picture: traced along them, lines that began a
    /// spacing apart on the right come together toward the left - and must stop before they do.
    fn fan() -> Pic {
        Pic::square(|x, y| 0.5 + 0.9 * (y - 50.0).atan2(x + 40.0) / std::f64::consts::PI)
    }

    #[test]
    fn lines_keep_apart() {
        let lines = centres(&fan(), &[], "");
        assert!(lines.len() > 10);
        let least = 1.5 / 2.0 * 0.99;
        // Each point against the points of the other lines near it, by cells of the spacing.
        let mut cells: std::collections::BTreeMap<(i64, i64), Vec<(usize, Pt)>> = std::collections::BTreeMap::new();
        for (l, line) in lines.iter().enumerate() {
            for &p in line {
                cells.entry(((p.x / 1.5).floor() as i64, (p.y / 1.5).floor() as i64)).or_default().push((l, p));
            }
        }
        for (&(a, b), here) in &cells {
            for (l, p) in here {
                for db in -1..=1 {
                    for da in -1..=1 {
                        for (m, q) in cells.get(&(a + da, b + db)).into_iter().flatten() {
                            if l != m {
                                let d = (p.x - q.x).hypot(p.y - q.y);
                                assert!(d >= least, "lines {l} and {m} come {d} apart at ({}, {})", p.x, p.y);
                            }
                        }
                    }
                }
            }
        }
    }

    #[test]
    fn lines_go_one_way() {
        // Round the middle the way turns all round - a line that did not keep to the way it was going would turn back.
        // (At the middle itself the way has no meaning and turns as fast as it likes.)
        for line in centres(&radial(), &[], "") {
            for w in line.windows(3) {
                if (w[1].x - 50.0).hypot(w[1].y - 50.0) < 12.0 {
                    continue;
                }
                let (a, b) = (Pt::new(w[1].x - w[0].x, w[1].y - w[0].y), Pt::new(w[2].x - w[1].x, w[2].y - w[1].y));
                assert!(a.x * b.x + a.y * b.y > 0.0, "a line turns back at ({}, {})", w[1].x, w[1].y);
            }
        }
    }

    #[test]
    fn bands_give_level_lines() {
        let lines = centres(&Pic::square(|_, y| y / 100.0), &[], "");
        let (across, down) = moves(&lines, |_| true);
        assert!(down / across < 0.1, "darker downward: lines across - {down} down to {across} across");
        // and they fill the picture: about the area over the spacing, the places lighter than the gap left out
        assert!(across > 0.5 * 100.0 * 100.0 / 1.5, "{across} of line");
        let lines = centres(&Pic::square(|x, _| x / 100.0), &[], "");
        let (across, down) = moves(&lines, |_| true);
        assert!(across / down < 0.1, "darker rightward: lines down - {across} across to {down} down");
    }

    #[test]
    fn a_guide_turns_lines() {
        let pic = Pic::square(|_, _| 0.5);
        let guide = Polyline { points: vec![Pt::new(50.0, -10.0), Pt::new(50.0, 110.0)], closed: false };
        let lines = centres(&pic, std::slice::from_ref(&guide), "reach = 10");
        let (across, down) = moves(&lines, |p| (p.x - 50.0).abs() <= 8.0);
        assert!(down > 0.0 && across / down < 0.2, "near the guide: {across} across to {down} down");
        let (across, down) = moves(&lines, |p| (p.x - 50.0).abs() >= 35.0);
        assert!(across > 0.0 && down / across < 0.2, "far from it: {down} down to {across} across");
        // and with no guide, all across (the angle setting's way where the picture gives none)
        let (across, down) = moves(&centres(&pic, &[], "reach = 10"), |_| true);
        assert!(down / across < 0.05);
    }

    #[test]
    fn a_guide_with_no_length_is_skipped() {
        let pic = Pic::square(|x, y| (x + y) / 200.0);
        let point = Polyline { points: vec![Pt::new(50.0, 50.0)], closed: false };
        let still = Polyline { points: vec![Pt::new(20.0, 20.0), Pt::new(20.0, 20.0)], closed: true };
        assert_eq!(go(&pic, &[point, still], "").unwrap().paths, go(&pic, &[], "").unwrap().paths);
    }

    #[test]
    fn gap_cuts() {
        let made = go(&Pic::square(|x, _| if x < 50.0 { 0.0 } else { 0.5 }), &[], "").unwrap();
        for path in &made.paths {
            for k in &path.knots {
                assert!(k.at.x >= 50.0 - 1.5, "a knot at ({}, {}) where the picture is white", k.at.x, k.at.y);
            }
        }
    }

    #[test]
    fn widths_stay_under_spacing() {
        let made = go(&Pic::square(|_, y| 0.3 + 0.5 * y / 100.0), &[], "width = 100").unwrap();
        assert!(made.lines > 10);
        for path in &made.paths {
            let (_, top, _, bottom) = bounds(std::slice::from_ref(path)).unwrap();
            assert!(bottom - top <= 0.95 * 1.5 + 2.0 * 0.03, "a line {} wide", bottom - top);
        }
    }

    #[test]
    fn outlines_are_closed_and_counted() {
        let made = go(&Pic::square(|x, y| (x + y) / 200.0), &[], "").unwrap();
        assert_eq!(made.lines, made.paths.len());
        assert_eq!(made.knots, made.paths.iter().map(|p| p.knots.len()).sum::<usize>());
        assert!(made.paths.iter().all(|p| p.closed && p.knots.len() >= 2));
    }

    #[test]
    fn too_many_points_names_a_spacing() {
        let pic = Pic::square(|x, y| (x + y) / 200.0);
        let why = String::from_utf8(engrave(&pic.grid(), &[], b"", 1.0, 1.0, 50).unwrap_err()).unwrap();
        assert!(why.contains("make spacing 2.25"), "{why}");
        // and a spacing too fine for the picture is refused before any line is traced, in the script's unit
        let big = Pic::new(400, 400, 2000.0, 2000.0, |_, _| 0.5);
        let why = go(&big, &[], "spacing = 0.1; thin = 0.01").unwrap_err();
        assert!(why.contains("too fine") && why.contains("make spacing"), "{why}");
        // - with a guide, too: before a table is made of its pull
        let guide = Polyline { points: vec![Pt::new(10.0, 10.0), Pt::new(20.0, 10.0)], closed: false };
        let why = go(&big, &[guide], "spacing = 0.1; thin = 0.01; reach = 1").unwrap_err();
        assert!(why.contains("too fine") && why.contains("make spacing"), "{why}");
    }

    #[test]
    fn nothing_dark_is_refused() {
        assert!(go(&Pic::square(|_, _| 0.0), &[], "").unwrap_err().contains("nothing to engrave"));
        let mut bare = Pic::square(|_, _| 0.7);
        bare.cover.iter_mut().for_each(|c| *c = 0.0);
        assert!(go(&bare, &[], "").unwrap_err().contains("nothing to engrave"));
    }

    #[test]
    fn a_broken_grid_is_refused() {
        let pic = Pic::square(|_, _| 0.5);
        let g = Grid { dark: &pic.dark[..10], cover: &pic.cover, width: 200, height: 200, left: 0.0, top: 0.0, right: 100.0, bottom: 100.0 };
        assert!(engrave(&g, &[], b"", 1.0, 1.0, 1000).is_err());
    }

    #[test]
    #[ignore = "timing: cargo test --release -p kid-formula engrave_speed -- --ignored --nocapture"]
    fn engrave_speed() {
        // A4 at spacing 1.5: 1,600 x 1,130 pixels over 595 x 842 points, a picture of waves.
        let pic = Pic::new(1130, 1600, 595.0, 842.0, |x, y| 0.5 + 0.4 * (x / 40.0 + (y / 60.0).sin() * 2.0).sin());
        let began = std::time::Instant::now();
        let made = go(&pic, &[], "").unwrap();
        println!("engrave A4: {} lines, {} knots, {:.2} s", made.lines, made.knots, began.elapsed().as_secs_f64());
    }
}

#[cfg(test)]
mod settings_tests {
    use super::*;

    fn s(text: &str) -> Settings {
        settings(text.as_bytes(), 1.0, 1.0).unwrap()
    }

    fn why(text: &str) -> String {
        String::from_utf8(settings(text.as_bytes(), 1.0, 1.0).expect_err("refused")).unwrap()
    }

    #[test]
    fn defaults() {
        let d = s("");
        assert_eq!((d.spacing, d.thin, d.thick, d.follow, d.reach, d.angle, d.gap, d.seed), (1.5, 0.1, 1.5 * 0.8, 9.0, 30.0, 0.0, 0.02, 1));
    }

    #[test]
    fn derived_from_spacing() {
        let d = s("spacing = 2");
        assert_eq!((d.thick, d.follow), (1.6, 12.0));
        assert_eq!(s("spacing = 2; thick = 1").thick, 1.0);
        // a setting may be worked out from another
        assert_eq!(s("spacing = 2; thick = spacing / 4").thick, 0.5);
        // a fine spacing alone: the thinnest line, left to its default, comes down to the thickest
        let fine = s("spacing = 0.1");
        assert_eq!((fine.thin, fine.thick), (fine.thick, 0.1 * 0.8));
        // but one given wider than the thickest is still refused
        assert!(why("spacing = 0.1; thin = 0.5").contains("thin"));
    }

    #[test]
    fn units() {
        let d = settings(b"spacing = 1; thin = 0.5; reach = 10", 72.0 / 25.4, 1.0).unwrap();
        assert_eq!(d.spacing, 72.0 / 25.4);
        assert_eq!(d.reach, 10.0 * 72.0 / 25.4);
        assert_eq!(d.thin, 0.5);
        let e = settings(b"thin = 0.5", 1.0, 2.0).unwrap();
        assert_eq!(e.thin, 1.0);
    }

    #[test]
    fn thick_is_capped() {
        assert_eq!(s("spacing = 1; thick = 5").thick, 0.95);
    }

    #[test]
    fn refusals() {
        assert!(why("spacing = 0").contains("spacing"));
        assert!(why("spacing = -1").contains("spacing"));
        assert!(why("spacing = 0/0").contains("spacing"));
        assert!(why("spaceing = 2").contains("nothing reads"));
        assert!(why("spacing = 1 + dark").contains("one number"));
        assert!(why("thin = 2; thick = 1").contains("thin"));
        assert!(why("gap = 2").contains("gap"));
        assert!(why("reach = 0").contains("reach"));
        assert!(settings(b"spacing = 1 .. 2", 1.0, 1.0).is_err());
        assert!(settings(b"width = ", 1.0, 1.0).is_err());
        assert!(settings(b"dark = 1", 1.0, 1.0).is_err());
    }

    #[test]
    fn width_rule() {
        let (_, mut w) = read(b"width = 2 * dark", 1.0, 1.0).unwrap();
        assert_eq!(w.at(0.25, 1.0, 0.0, 0.0), 0.5);
        let (d, mut w) = read(b"", 1.0, 1.0).unwrap();
        assert_eq!(w.at(1.0, 1.0, 0.0, 0.0), d.thick);
        assert_eq!(w.at(0.0, 1.0, 0.0, 0.0), d.thin);
        let (_, mut w) = read(b"k = 3; width = k * dark", 1.0, 1.0).unwrap();
        assert_eq!(w.at(0.5, 1.0, 0.0, 0.0), 1.5);
        // x and y reach the formula in the script's units; the width leaves it in points
        let (_, mut w) = read(b"width = x + y", 2.0, 3.0).unwrap();
        assert_eq!(w.at(0.0, 1.0, 4.0, 6.0), (2.0 + 3.0) * 3.0);
        // the width rule may read the settings, given or left to their defaults
        let (_, mut w) = read(b"spacing = 2; width = thick * dark", 1.0, 1.0).unwrap();
        assert_eq!(w.at(1.0, 1.0, 0.0, 0.0), 1.6);
    }
}
