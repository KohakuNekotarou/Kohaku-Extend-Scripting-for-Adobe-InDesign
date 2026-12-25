//! Edges that were meant to run off a page and do not run far enough: an item that reaches the trim, or almost, and stops short of
//! the bleed. Cut a hair off, such a page shows a hair of paper.

use crate::Rect;

/// An edge of a thing or of a page, as the caller's mask has it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Side {
    Left = 1,
    Top = 2,
    Right = 4,
    Bottom = 8,
}

pub const SIDES: [Side; 4] = [Side::Left, Side::Top, Side::Right, Side::Bottom];

/// A page: its trim, and how far its bleed goes past each edge of it (left, top, right, bottom) - nothing where another page lies.
#[derive(Clone, Copy, Debug)]
pub struct Page {
    pub trim: Rect,
    pub bleed: [f64; 4],
}

/// An edge that stops short: whose, which, by how much, and of what bleed.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Short {
    pub thing: u32,
    pub side: Side,
    pub by: f64,
    pub bleed: f64,
}

/// How far a thing's edge stands past the trim's (below 0: inside the page).
fn past(thing: &Rect, trim: &Rect, side: Side) -> f64 {
    match side {
        Side::Left => trim.left - thing.left,
        Side::Top => trim.top - thing.top,
        Side::Right => thing.right - trim.right,
        Side::Bottom => thing.bottom - trim.bottom,
    }
}

/// The edges that stop short of the bleed, things in order, a thing's edges left, top, right, bottom. An edge counts from `near`
/// inside the trim on: farther in, it was never meant for the page's edge. One within `tolerance` of the bleed reaches it. sides: which
/// edges of each thing are asked. A thing that lies on no page - in the bleed, on the pasteboard - has none.
pub fn short_of_bleed(things: &[Rect], sides: &[u8], pages: &[Page], near: f64, tolerance: f64) -> Vec<Short> {
    let mut found = Vec::new();
    for (i, (thing, &asked)) in things.iter().zip(sides).enumerate() {
        for (s, &side) in SIDES.iter().enumerate() {
            if asked & side as u8 == 0 {
                continue;
            }
            let worst = pages
                .iter()
                .filter(|p| {
                    p.bleed[s] > tolerance
                        && thing.left < p.trim.right
                        && p.trim.left < thing.right
                        && thing.top < p.trim.bottom
                        && p.trim.top < thing.bottom
                })
                .filter_map(|p| {
                    let reach = past(thing, &p.trim, side);
                    (reach >= -near && reach < p.bleed[s] - tolerance).then_some((p.bleed[s] - reach, p.bleed[s]))
                })
                .max_by(|a, b| a.0.total_cmp(&b.0));
            if let Some((by, bleed)) = worst {
                found.push(Short { thing: i as u32, side, by, bleed });
            }
        }
    }
    found
}

#[cfg(test)]
mod tests {
    use super::*;

    const ALL: u8 = 15;

    /// A right-hand page of 300 x 400 with 9 of bleed, none at its spine.
    fn right_page() -> Page {
        Page { trim: Rect::new(0.0, 0.0, 300.0, 400.0), bleed: [0.0, 9.0, 9.0, 9.0] }
    }

    fn asked(rect: Rect, pages: &[Page]) -> Vec<(Side, f64)> {
        short_of_bleed(&[rect], &[ALL], pages, 2.0, 0.05).iter().map(|s| (s.side, s.by)).collect()
    }

    #[test]
    fn an_edge_out_to_the_bleed_or_past_it_is_right() {
        assert!(asked(Rect::new(200.0, 10.0, 309.0, 60.0), &[right_page()]).is_empty());
        assert!(asked(Rect::new(200.0, 10.0, 350.0, 60.0), &[right_page()]).is_empty());
        // (3 mm written in millimetres and read back in points)
        assert!(asked(Rect::new(200.0, 10.0, 308.96, 60.0), &[right_page()]).is_empty());
    }

    #[test]
    fn short_by_a_point_at_the_trim_and_just_inside_it() {
        assert_eq!(asked(Rect::new(200.0, 70.0, 308.0, 120.0), &[right_page()]), vec![(Side::Right, 1.0)]);
        assert_eq!(asked(Rect::new(200.0, 70.0, 300.0, 120.0), &[right_page()]), vec![(Side::Right, 9.0)]);
        assert_eq!(asked(Rect::new(200.0, 70.0, 299.0, 120.0), &[right_page()]), vec![(Side::Right, 10.0)]);
        // farther in it was meant to stand there
        assert!(asked(Rect::new(200.0, 70.0, 297.0, 120.0), &[right_page()]).is_empty());
    }

    #[test]
    fn a_page_wide_picture_that_stops_at_the_trim_is_short_at_every_edge_but_the_spine() {
        assert_eq!(
            asked(Rect::new(0.0, 0.0, 300.0, 400.0), &[right_page()]),
            vec![(Side::Top, 9.0), (Side::Right, 9.0), (Side::Bottom, 9.0)]
        );
    }

    #[test]
    fn across_two_pages_an_edge_is_said_once() {
        let left = Page { trim: Rect::new(-300.0, 0.0, 0.0, 400.0), bleed: [9.0, 9.0, 0.0, 9.0] };
        assert_eq!(
            asked(Rect::new(-309.0, -8.0, 309.0, 200.0), &[left, right_page()]),
            vec![(Side::Top, 1.0)]
        );
    }

    #[test]
    fn off_the_pages_and_with_no_bleed_there_is_nothing_to_say() {
        assert!(asked(Rect::new(50.0, -8.0, 120.0, -2.0), &[right_page()]).is_empty());
        let none = Page { trim: Rect::new(0.0, 0.0, 300.0, 400.0), bleed: [0.0; 4] };
        assert!(asked(Rect::new(0.0, 0.0, 300.0, 400.0), &[none]).is_empty());
    }

    #[test]
    fn only_the_edges_asked() {
        let rule = Rect::new(100.0, 0.0, 300.0, 1.0);
        let found = short_of_bleed(&[rule], &[Side::Left as u8 | Side::Right as u8], &[right_page()], 2.0, 0.05);
        assert_eq!(found, vec![Short { thing: 0, side: Side::Right, by: 9.0, bleed: 9.0 }]);
    }
}
