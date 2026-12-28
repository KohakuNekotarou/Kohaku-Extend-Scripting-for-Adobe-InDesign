//! The C entry points of the engraving (`include/kid/kid_engrave.h`): a picture's darkness turned into lines that
//! follow it, each a closed outline as wide as the picture is dark there.

use kid_formula::curve::Polyline;
use kid_formula::engrave::{self, Grid};

use crate::answer::{KidAnswer, answered, array_arg};
use crate::bytes_arg;
use crate::curve::{KidPaths, UNREADABLE, lists, paths_of, put_paths};

/// The most pixels on a side of the picture the Rust part reads: the plug-in draws at most 1,600 on the longer side.
const MOST_SIDE: usize = 1600;
const NO_PIXELS: &[u8] = b"the picture's pixels were not given to the Rust part";

/// The settings a text gives, in points and degrees. The answer: yes with eight real numbers - spacing, thin, thick,
/// follow, reach, angle, gap, seed - or why not.
///
/// # Safety
/// text must be null or point to len readable bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_engrave_settings(text: *const u8, len: usize, unit: f64, line_unit: f64) -> *mut KidAnswer {
    // SAFETY: passed on from the caller's contract.
    let text = unsafe { bytes_arg(text, len) };
    answered(|| match engrave::settings(text, unit, line_unit) {
        Ok(s) => {
            let mut answer = KidAnswer::yes();
            for value in [s.spacing, s.thin, s.thick, s.follow, s.reach, s.angle, s.gap, s.seed as f64] {
                answer.real(value);
            }
            answer
        }
        Err(why) => KidAnswer::no(why),
    })
}

/// The engraving of a picture: how dark each pixel shows and how much of it the picture covers (0 to 1, rows from the
/// top), over a box in pasteboard points. The answer: yes with two whole numbers - how many outlines, how many knots -
/// and the outlines after them as kid_curve answers paths; or why not.
///
/// # Safety
/// dark and cover must each be null or point to width * height readable floats; guides null or a KidPaths as
/// kid_curve.h says; text null or len readable bytes - all valid and unchanged during the call.
#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn kid_engrave(
    dark: *const f32,
    cover: *const f32,
    width: usize,
    height: usize,
    left: f64,
    top: f64,
    right: f64,
    bottom: f64,
    guides: *const KidPaths,
    text: *const u8,
    len: usize,
    unit: f64,
    line_unit: f64,
    most_knots: usize,
) -> *mut KidAnswer {
    // Only a grid of a size the Rust part reads is read at all.
    let fits = width <= MOST_SIDE && height <= MOST_SIDE;
    let count = if fits { width * height } else { 0 };
    // SAFETY: passed on from the caller's contract - count is width * height, or nothing.
    let (dark, cover, text, guides) = unsafe { (array_arg(dark, count), array_arg(cover, count), bytes_arg(text, len), lists(guides)) };
    answered(|| {
        if !fits {
            return KidAnswer::no(format!("the picture is {width} x {height} pixels: the Rust part reads at most 1600 on a side"));
        }
        if count == 0 || dark.len() != count || cover.len() != count {
            return KidAnswer::no(NO_PIXELS);
        }
        let paths = if guides.0.is_empty() && guides.1.is_empty() { Some(Vec::new()) } else { paths_of(guides) };
        let Some(paths) = paths else {
            return KidAnswer::no(UNREADABLE);
        };
        let lines: Vec<Polyline> = paths.iter().map(|p| Polyline { points: p.knots.iter().map(|k| k.at).collect(), closed: p.closed }).collect();
        let grid = Grid { dark, cover, width, height, left, top, right, bottom };
        match engrave::engrave(&grid, &lines, text, unit, line_unit, most_knots) {
            Ok(made) => {
                let mut answer = KidAnswer::yes();
                answer.count(made.lines).count(made.knots);
                put_paths(&mut answer, &made.paths);
                answer
            }
            Err(why) => KidAnswer::no(why),
        }
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::answer::{kid_free, kid_ints, kid_ok, kid_reals, kid_why};

    /// What an answer holds - yes or no, its reason, its two lists - and the answer given back.
    fn read(answer: *mut KidAnswer) -> (bool, String, Vec<i64>, Vec<f64>) {
        let (mut why, mut why_len) = (std::ptr::null(), 0usize);
        let (mut ints, mut int_count) = (std::ptr::null(), 0usize);
        let (mut reals, mut real_count) = (std::ptr::null(), 0usize);
        // SAFETY: an answer this library returned, read and then given back once.
        unsafe {
            let ok = kid_ok(answer) != 0;
            kid_why(answer, &mut why, &mut why_len);
            kid_ints(answer, &mut ints, &mut int_count);
            kid_reals(answer, &mut reals, &mut real_count);
            let out = (ok, String::from_utf8_lossy(bytes_arg(why, why_len)).into_owned(), array_arg(ints, int_count).to_vec(), array_arg(reals, real_count).to_vec());
            kid_free(answer);
            out
        }
    }

    fn settings(text: &str) -> (bool, String, Vec<f64>) {
        // SAFETY: the text's own bytes.
        let (ok, why, _, reals) = read(unsafe { kid_engrave_settings(text.as_ptr(), text.len(), 1.0, 1.0) });
        (ok, why, reals)
    }

    /// A gradient picture of w x h pixels over a box from (0, 0) to (w, h) points.
    fn gradient(w: usize, h: usize) -> (Vec<f32>, Vec<f32>) {
        let dark = (0..w * h).map(|i| (i % w + i / w) as f32 / (w + h) as f32).collect();
        (dark, vec![1.0; w * h])
    }

    fn engrave_with(dark: *const f32, cover: *const f32, w: usize, h: usize, guides: Option<&KidPaths>, text: &str) -> (bool, String, Vec<i64>, Vec<f64>) {
        let guides = guides.map_or(std::ptr::null(), |g| g as *const KidPaths);
        // SAFETY: dark and cover are null or w * h long, guides null or whole, the text its own bytes.
        read(unsafe { kid_engrave(dark, cover, w, h, 0.0, 0.0, w as f64, h as f64, guides, text.as_ptr(), text.len(), 1.0, 1.0, 300_000) })
    }

    #[test]
    fn settings_through_the_c_entry() {
        let (ok, why, reals) = settings("spacing = 2");
        assert!(ok, "{why}");
        assert_eq!(reals.len(), 8);
        assert_eq!((reals[0], reals[2]), (2.0, 1.6));
        let (ok, why, reals) = settings("spacing = 0");
        assert!(!ok && why.contains("spacing") && reals.is_empty(), "{why}");
    }

    #[test]
    fn engraving_through_the_c_entry() {
        let (dark, cover) = gradient(20, 20);
        let (ok, why, ints, reals) = engrave_with(dark.as_ptr(), cover.as_ptr(), 20, 20, None, "");
        assert!(ok, "{why}");
        // lines, knots, then the paths as kid_curve answers them: how many, and for each its closed mark and knots
        let (lines, knots) = (ints[0], ints[1]);
        assert!(lines > 0 && knots > 0);
        assert_eq!(ints[2], lines);
        assert_eq!(reals.len() as i64, 6 * knots);
        assert_eq!(ints[3], 1, "the outlines are closed");
    }

    #[test]
    fn guides_cross_as_paths() {
        let (dark, cover) = gradient(20, 20);
        // one open path of two knots, from (10, 0) to (10, 20), handles on the anchors
        let ints = [1i64, 0, 2, 0, 0];
        let reals = [10.0, 0.0, 10.0, 0.0, 10.0, 0.0, 10.0, 20.0, 10.0, 20.0, 10.0, 20.0];
        let given = KidPaths { ints: ints.as_ptr(), int_count: ints.len(), reals: reals.as_ptr(), real_count: reals.len() };
        let (ok, why, with_guide, _) = engrave_with(dark.as_ptr(), cover.as_ptr(), 20, 20, Some(&given), "reach = 5");
        assert!(ok, "{why}");
        let (_, _, without, _) = engrave_with(dark.as_ptr(), cover.as_ptr(), 20, 20, None, "reach = 5");
        assert_ne!(with_guide, without, "the guide changed nothing");
        // paths announced and not there
        let short = [1i64, 0, 5, 0];
        let broken = KidPaths { ints: short.as_ptr(), int_count: short.len(), reals: reals.as_ptr(), real_count: 6 };
        let (ok, why, _, _) = engrave_with(dark.as_ptr(), cover.as_ptr(), 20, 20, Some(&broken), "");
        assert!(!ok && why.contains("could not be read"), "{why}");
    }

    #[test]
    fn a_missing_or_oversized_picture_is_refused() {
        let (dark, cover) = gradient(20, 20);
        let (ok, why, _, _) = engrave_with(std::ptr::null(), cover.as_ptr(), 20, 20, None, "");
        assert!(!ok && why.contains("pixels"), "{why}");
        let (ok, why, _, _) = engrave_with(dark.as_ptr(), cover.as_ptr(), 0, 20, None, "");
        assert!(!ok && why.contains("pixels"), "{why}");
        // more than 1,600 on a side is refused before anything is read
        let (ok, why, _, _) = engrave_with(dark.as_ptr(), cover.as_ptr(), 1601, 1, None, "");
        assert!(!ok && why.contains("1600"), "{why}");
        let (ok, why, _, _) = engrave_with(dark.as_ptr(), cover.as_ptr(), usize::MAX, 2, None, "");
        assert!(!ok && why.contains("1600"), "{why}");
    }
}
