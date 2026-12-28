//! A shape bent along a line: where its places go, what is refused, and what a bent item remembers.

use std::f64::consts::PI;

use kid_formula::curve::{Bend, Kept, Knot, Path, Pt, bend, bounds, keep, kept, length, likeness, points_along};

const FINE: f64 = 0.01;

fn line(points: &[(f64, f64)], closed: bool) -> Path {
    Path { knots: points.iter().map(|&(x, y)| Knot { into: Pt::new(x, y), at: Pt::new(x, y), out: Pt::new(x, y), kind: -1 }).collect(), closed }
}

/// A circle of four curves, begun at its rightmost place, going down first (clockwise as the eye sees it, y growing downward).
fn circle(x: f64, y: f64, r: f64) -> Path {
    let k = 0.552_284_749_830_793_6 * r;
    let knot = |at: (f64, f64), way: (f64, f64)| Knot {
        into: Pt::new(at.0 - way.0 * k, at.1 - way.1 * k),
        at: Pt::new(at.0, at.1),
        out: Pt::new(at.0 + way.0 * k, at.1 + way.1 * k),
        kind: -1,
    };
    Path { knots: vec![knot((x + r, y), (0.0, 1.0)), knot((x, y + r), (-1.0, 0.0)), knot((x - r, y), (0.0, -1.0)), knot((x, y - r), (1.0, 0.0))], closed: true }
}

/// The box 0, 0 to 100, 20 bent with the middle on the line.
fn how() -> Bend {
    Bend { left: 0.0, top: 0.0, right: 100.0, bottom: 20.0, level: 0.5, stretch: true, offset: 0.0, flip: false, twist: 0.0 }
}

fn bent(shape: &Path, along: &Path, how: &Bend) -> Path {
    let mut out = Vec::new();
    bend(std::slice::from_ref(shape), along, how, 1.0, FINE, 20000, &mut out).unwrap_or_else(|why| panic!("{}", String::from_utf8_lossy(&why)));
    assert_eq!(out.len(), 1);
    out.remove(0)
}

fn refused(shape: &Path, along: &Path, how: &Bend, scale: f64, most: usize) -> String {
    let mut out = vec![shape.clone()];
    let why = bend(std::slice::from_ref(shape), along, how, scale, FINE, most, &mut out).expect_err("bent");
    assert_eq!(out.len(), 1, "what was there is left as it was");
    String::from_utf8(why).unwrap()
}

#[track_caller]
fn near(a: (f64, f64), b: (f64, f64), within: f64) {
    assert!((a.0 - b.0).hypot(a.1 - b.1) <= within, "{a:?} is not {b:?}");
}

fn ends(path: &Path) -> ((f64, f64), (f64, f64)) {
    let (a, b) = (path.knots[0].at, path.knots[path.knots.len() - 1].at);
    ((a.x, a.y), (b.x, b.y))
}

#[test]
fn along_a_straight_line_as_long_as_the_shape_it_only_moves() {
    let shape = line(&[(0.0, 0.0), (100.0, 0.0), (100.0, 20.0), (0.0, 20.0)], true);
    let made = bent(&shape, &line(&[(300.0, 50.0), (400.0, 50.0)], false), &how());
    assert!(made.closed);
    assert_eq!(made.knots.len(), 4);
    for (knot, want) in made.knots.iter().zip([(300.0, 40.0), (400.0, 40.0), (400.0, 60.0), (300.0, 60.0)]) {
        near((knot.at.x, knot.at.y), want, 0.02);
    }
}

#[test]
fn round_a_circle_what_stands_up_goes_out() {
    // The line goes clockwise, so up from it is away from the middle.
    let ring = circle(0.0, 0.0, 200.0);
    let top = bent(&line(&[(0.0, 0.0), (100.0, 0.0)], false), &ring, &how());
    for place in points_along(std::slice::from_ref(&top), 50) {
        assert!((place.x.hypot(place.y) - 210.0).abs() < 0.15, "{} {}", place.x, place.y);
    }
    // Its two ends meet where the line begins, and the path is closed there.
    assert!(top.closed);
    near(ends(&top).0, (210.0, 0.0), 0.1);
    let bottom = bent(&line(&[(0.0, 20.0), (100.0, 20.0)], false), &ring, &how());
    assert!((length(&bottom) - 2.0 * PI * 190.0).abs() < 0.5);
}

#[test]
fn level_says_what_of_the_shape_lies_on_the_line() {
    let base = line(&[(0.0, 20.0), (100.0, 20.0)], false);
    let along = line(&[(0.0, 0.0), (100.0, 0.0)], false);
    for (level, y) in [(0.0, 0.0), (0.5, 10.0), (1.0, 20.0), (-1.0, -20.0)] {
        near(ends(&bent(&base, &along, &Bend { level, ..how() })).0, (0.0, y), 0.02);
    }
}

#[test]
fn kept_as_wide_as_it_is_it_begins_at_the_offset_and_runs_on_past_the_end() {
    let middle = line(&[(0.0, 10.0), (100.0, 10.0)], false);
    let along = line(&[(0.0, 0.0), (0.0, 60.0)], false);
    let made = ends(&bent(&middle, &along, &Bend { stretch: false, offset: 10.0, ..how() }));
    near(made.0, (0.0, 10.0), 0.02);
    near(made.1, (0.0, 110.0), 0.02);
    let before = ends(&bent(&middle, &along, &Bend { stretch: false, offset: -30.0, ..how() }));
    near(before.0, (0.0, -30.0), 0.02);
}

#[test]
fn an_offset_on_a_closed_line_goes_round() {
    let ring = circle(0.0, 0.0, 200.0);
    let middle = line(&[(0.0, 10.0), (100.0, 10.0)], false);
    let quarter = 2.0 * PI * 200.0 / 4.0;
    near(ends(&bent(&middle, &ring, &Bend { offset: quarter, ..how() })).0, (0.0, 200.0), 0.2);
    near(ends(&bent(&middle, &ring, &Bend { offset: -quarter, ..how() })).0, (0.0, -200.0), 0.2);
}

#[test]
fn flip_goes_the_other_way_and_stands_on_the_other_side() {
    let top = line(&[(0.0, 0.0), (100.0, 0.0)], false);
    let along = line(&[(100.0, 0.0), (0.0, 0.0)], false);
    let as_drawn = ends(&bent(&top, &along, &how()));
    near(as_drawn.0, (100.0, 10.0), 0.02);
    let turned = ends(&bent(&top, &along, &Bend { flip: true, ..how() }));
    near(turned.0, (0.0, -10.0), 0.02);
    near(turned.1, (100.0, -10.0), 0.02);
    // A closed line turned round still begins where it begins.
    let ring = circle(0.0, 0.0, 200.0);
    near(ends(&bent(&top, &ring, &Bend { flip: true, ..how() })).0, (190.0, 0.0), 0.1);
}

#[test]
fn round_a_closed_line_it_stands_outside_whichever_way_the_line_was_drawn() {
    let top = line(&[(0.0, 0.0), (100.0, 0.0)], false);
    let clockwise = circle(300.0, -700.0, 200.0);
    let mut other = clockwise.clone();
    other.knots.reverse();
    for knot in &mut other.knots {
        std::mem::swap(&mut knot.into, &mut knot.out);
    }
    for ring in [&clockwise, &other] {
        for (flip, off) in [(false, 210.0), (true, 190.0)] {
            for knot in &bent(&top, ring, &Bend { flip, ..how() }).knots {
                assert!(((knot.at.x - 300.0).hypot(knot.at.y + 700.0) - off).abs() < 0.1, "{flip} {knot:?}");
            }
        }
    }
}

#[test]
fn a_half_twist_brings_the_top_to_the_bottom() {
    let ring = circle(0.0, 0.0, 200.0);
    let top = bent(&line(&[(0.0, 0.0), (100.0, 0.0)], false), &ring, &Bend { twist: 1.0, ..how() });
    let (first, last) = ends(&top);
    near(first, (210.0, 0.0), 0.1);
    near(last, (190.0, 0.0), 0.1);
    // Edge-on half way: on the line itself.
    let half = points_along(std::slice::from_ref(&top), 3)[1];
    assert!((half.x.hypot(half.y) - 200.0).abs() < 0.6, "{} {}", half.x, half.y);
}

#[test]
fn at_a_corner_of_the_line_the_shape_is_not_torn() {
    let top = line(&[(0.0, 0.0), (100.0, 0.0)], false);
    for corner in [(100.0, 100.0), (100.0, -100.0)] {
        let made = bent(&top, &line(&[(0.0, 0.0), (100.0, 0.0), corner], false), &how());
        let places = points_along(std::slice::from_ref(&made), 2000);
        let step = length(&made) / 1999.0;
        assert!(places.windows(2).all(|two| (two[1].x - two[0].x).hypot(two[1].y - two[0].y) <= step * 1.01));
        // Away from the corner it stands on the line as if there were none.
        near(ends(&made).0, (0.0, -10.0), 0.02);
        assert!(length(&made) < 260.0, "{}", length(&made));
    }
}

#[test]
fn a_shape_with_no_width_stands_where_the_line_begins() {
    let post = line(&[(0.0, 0.0), (0.0, 20.0)], false);
    let made = ends(&bent(&post, &line(&[(50.0, 50.0), (50.0, 90.0)], false), &Bend { right: 0.0, ..how() }));
    near(made.0, (60.0, 50.0), 0.02);
    near(made.1, (40.0, 50.0), 0.02);
}

#[test]
fn a_scale_makes_what_stands_off_the_line_larger() {
    let mut out = Vec::new();
    let shape = line(&[(0.0, 0.0), (100.0, 0.0)], false);
    bend(&[shape], &line(&[(0.0, 0.0), (500.0, 0.0)], false), &Bend { stretch: false, offset: 10.0, ..how() }, 2.0, FINE, 100, &mut out).unwrap();
    let (first, last) = ends(&out[0]);
    near(first, (20.0, -20.0), 0.02);
    near(last, (220.0, -20.0), 0.02);
}

#[test]
fn what_cannot_be_bent_is_refused_in_words() {
    let shape = line(&[(0.0, 0.0), (100.0, 0.0)], false);
    let good = line(&[(0.0, 0.0), (100.0, 0.0)], false);
    for none in [line(&[(5.0, 5.0)], false), line(&[(5.0, 5.0), (5.0, 5.0)], true), Path::default()] {
        assert!(refused(&shape, &none, &how(), 1.0, 100).contains("no length"));
    }
    for wrong in [Bend { twist: f64::NAN, ..how() }, Bend { offset: f64::INFINITY, ..how() }, Bend { level: 1.0e300, ..how() }] {
        assert!(refused(&shape, &good, &wrong, 1.0, 100).contains("number"));
    }
    assert!(refused(&shape, &good, &how(), 0.0, 100).contains("number"));
    let many = refused(&shape, &circle(0.0, 0.0, 200.0), &Bend { twist: 200.0, ..how() }, 1.0, 20);
    assert!(many.contains("20 points") && !many.contains("formula"), "{many}");
}

#[test]
fn a_whole_shape_stays_inside_the_band_round_the_line() {
    let shape: Vec<Path> = (0..10).map(|i| circle(5.0 + f64::from(i) * 10.0, 10.0, 5.0)).collect();
    let mut out = Vec::new();
    bend(&shape, &circle(0.0, 0.0, 300.0), &how(), 1.0, FINE, 20000, &mut out).unwrap();
    assert_eq!(out.len(), 10);
    let (left, top, right, bottom) = bounds(&out).unwrap();
    assert!(left > -306.0 && top > -306.0 && right < 306.0 && bottom < 306.0);
    assert!(out.iter().all(|path| path.closed));
}

#[test]
fn small_shapes_keep_their_points_and_their_smoothness() {
    let shape: Vec<Path> = (0..200).map(|i| circle(5.0 + f64::from(i) * 10.0, 10.0, 4.0)).collect();
    let mut out = Vec::new();
    bend(&shape, &circle(0.0, 0.0, 300.0), &Bend { right: 2000.0, ..how() }, 1.0, 0.05, 20000, &mut out).unwrap();
    for path in &out {
        assert_eq!(path.knots.len(), 4);
        for knot in &path.knots {
            let (a, b) = (Pt::new(knot.at.x - knot.into.x, knot.at.y - knot.into.y), Pt::new(knot.out.x - knot.at.x, knot.out.y - knot.at.y));
            assert!((a.x * b.y - a.y * b.x).abs() <= 1.0e-9 * a.x.hypot(a.y) * b.x.hypot(b.y), "{knot:?}");
        }
    }
}

fn remembered() -> (Kept, Vec<Path>) {
    let flat = vec![circle(0.1, 1.0 / 3.0, 7.0), line(&[(1.0e-9, -0.0), (2.5, 1.0e7)], false)];
    let how = Bend { left: -0.1, top: 1.0 / 3.0, right: 1.0e6, bottom: 20.0, level: 0.25, stretch: false, offset: -12.5, flip: true, twist: 1.0 };
    (Kept { like: likeness(&flat), grown: [1.5, -0.25, 0.0], how, matrix: [1.0, 0.0, -0.1, 1.0, 1.0e5, 3.3], line: 271, own: 4_000_000_000, token: u64::MAX }, flat)
}

#[test]
fn what_a_bent_item_remembers_reads_back_to_the_last_bit() {
    let (what, flat) = remembered();
    let text = keep(&what, &flat);
    assert!(text.is_ascii());
    assert_eq!(kept(&text), Some((what, flat)));
}

#[test]
fn a_label_that_is_not_one_of_these_is_none() {
    let (what, flat) = remembered();
    let text = keep(&what, &flat);
    for cut in 0..text.len() {
        assert_eq!(kept(&text[..cut]), None, "cut at {cut}");
    }
    let mut more = text.clone();
    more.push(b' ');
    assert_eq!(kept(&more), None);
    let words = String::from_utf8(text).unwrap();
    for (from, to) in [("-12.5", "NaN"), ("-12.5", "inf"), ("-12.5", ""), ("271", "-1"), ("271", "2 71"), ("1 ", "9 ")] {
        assert_eq!(kept(words.replacen(from, to, 1).as_bytes()), None, "{from} to {to}");
    }
    assert_eq!(kept(b""), None);
    assert_eq!(kept("ラベル".as_bytes()), None);
}
