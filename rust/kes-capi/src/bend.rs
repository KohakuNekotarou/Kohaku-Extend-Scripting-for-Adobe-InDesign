//! The C entry points of a shape bent along a line (`include/kid/kid_bend.h`). Paths cross as `curve` says.

use kid_formula::curve::{self, Bend, Kept, Likeness, Pt};

use crate::answer::{KidAnswer, answered};
use crate::bytes_arg;
use crate::curve::{KidPaths, UNREADABLE, lists, paths_of, put_paths, with_paths};

/// `KidBend` of kid_bend.h: how a shape is bent, and what the bent item remembers of it.
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct KidBend {
    left: f64,
    top: f64,
    right: f64,
    bottom: f64,
    level: f64,
    offset: f64,
    twist: f64,
    matrix: [f64; 6],
    grown: [f64; 3],
    like: [f64; 10],
    frame: u64,
    token: u64,
    line: u32,
    own: u32,
    stretch: i32,
    flip: i32,
}

impl KidBend {
    fn how(&self) -> Bend {
        let KidBend { left, top, right, bottom, level, offset, twist, .. } = *self;
        Bend { left, top, right, bottom, level, stretch: self.stretch != 0, offset, flip: self.flip != 0, twist }
    }

    fn like(&self) -> Likeness {
        let [x, y, sums @ ..] = self.like;
        Likeness { frame: self.frame, middle: Pt::new(x, y), sums }
    }

    fn note(&mut self, like: &Likeness) {
        self.frame = like.frame;
        self.like[0] = like.middle.x;
        self.like[1] = like.middle.y;
        self.like[2..].copy_from_slice(&like.sums);
    }

    fn what(&self) -> Kept {
        Kept { like: self.like(), grown: self.grown, how: self.how(), matrix: self.matrix, line: self.line, own: self.own, token: self.token }
    }
}

/// Paths bent along the first path of `line`. The answer: yes or why not, and the paths made.
///
/// # Safety
/// paths and line as `lists` asks; how must be null or point to a KidBend.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_bend(paths: *const KidPaths, line: *const KidPaths, how: *const KidBend, scale: f64, tolerance: f64, most_knots: usize) -> *mut KidAnswer {
    // SAFETY: passed on from the caller's contract.
    let (paths, line, how) = unsafe { (lists(paths), lists(line), how.as_ref()) };
    answered(|| {
        let (Some(paths), Some(line), Some(how)) = (paths_of(paths), paths_of(line), how) else {
            return KidAnswer::no(UNREADABLE);
        };
        let mut made = Vec::new();
        let outcome = curve::bend(&paths, &line.into_iter().next().unwrap_or_default(), &how.how(), scale, tolerance, most_knots, &mut made);
        with_paths(outcome, &made)
    })
}

/// The bent paths as the item holds them, noted in `what`. The answer: yes.
///
/// # Safety
/// what must be null or point to a writable KidBend; written as `lists` asks.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_bend_taken(what: *mut KidBend, written: *const KidPaths) -> *mut KidAnswer {
    // SAFETY: passed on from the caller's contract.
    let (what, written) = unsafe { (what.as_mut(), lists(written)) };
    answered(|| {
        let (Some(what), Some(written)) = (what, paths_of(written)) else {
            return KidAnswer::no(UNREADABLE);
        };
        what.note(&curve::likeness(&written));
        KidAnswer::yes()
    })
}

/// Whether the paths are still those noted, as they were or made larger evenly - put into `what` then. The answer: yes or no.
///
/// # Safety
/// what must be null or point to a writable KidBend; now as `lists` asks.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_bend_same(what: *mut KidBend, now: *const KidPaths) -> *mut KidAnswer {
    // SAFETY: passed on from the caller's contract.
    let (what, now) = unsafe { (what.as_mut(), lists(now)) };
    answered(|| {
        let (Some(what), Some(now)) = (what, paths_of(now)) else {
            return KidAnswer::no(UNREADABLE);
        };
        let now = curve::likeness(&now);
        let Some([size, right, down]) = what.like().grown(&now) else {
            return KidAnswer::no(&b"the paths were changed"[..]);
        };
        let [before, x, y] = what.grown;
        what.grown = [size * before, size * x + right, size * y + down];
        what.note(&now);
        KidAnswer::yes()
    })
}

/// What a bent item remembers, and its shape as it was, as text for its label. The answer: text 0.
///
/// # Safety
/// what must be null or point to a KidBend; flat as `lists` asks.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_bend_keep(what: *const KidBend, flat: *const KidPaths) -> *mut KidAnswer {
    // SAFETY: passed on from the caller's contract.
    let (what, flat) = unsafe { (what.as_ref(), lists(flat)) };
    answered(|| {
        let (Some(what), Some(flat)) = (what, paths_of(flat)) else {
            return KidAnswer::no(UNREADABLE);
        };
        let mut answer = KidAnswer::yes();
        answer.text(curve::keep(&what.what(), &flat));
        answer
    })
}

/// What kid_bend_keep wrote, read back into `what`. The answer: yes with the paths - no when the text is none of its.
///
/// # Safety
/// text must be null or point to size readable bytes; what must be null or point to a writable KidBend.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_bend_kept(text: *const u8, size: usize, what: *mut KidBend) -> *mut KidAnswer {
    // SAFETY: passed on from the caller's contract.
    let (text, into) = unsafe { (bytes_arg(text, size), what.as_mut()) };
    answered(|| {
        let (Some((read, flat)), Some(into)) = (curve::kept(text), into) else {
            return KidAnswer::no(&b"the text is none that a bent item remembers"[..]);
        };
        let Bend { left, top, right, bottom, level, stretch, offset, flip, twist } = read.how;
        let Kept { like, grown, matrix, line, own, token, .. } = read;
        *into = KidBend { left, top, right, bottom, level, offset, twist, matrix, grown, like: [0.0; 10], frame: 0, token, line, own, stretch: i32::from(stretch), flip: i32::from(flip) };
        into.note(&like);
        let mut answer = KidAnswer::yes();
        put_paths(&mut answer, &flat);
        answer
    })
}
