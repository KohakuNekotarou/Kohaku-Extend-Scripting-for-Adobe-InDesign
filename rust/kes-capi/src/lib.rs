//! The C entry points of Kohaku Extend Scripting's Rust parts, which the plug-in calls: a module for each header in `include/kid`.
//!
//! A panic inside the library is caught at the entry point and reported as a "no": nothing unwinds into the caller, and
//! the default panic message (written to a console the plug-in does not have) is switched off. The unsafe code is the
//! boundary itself: reading the caller's pointers and handing pointers into an answer back.
//!
//! The small parts' answer (`include/kid/kid.h`) is kid-ffi's and reaches this library from there.

pub use kid_ffi::answer;
pub(crate) use kid_ffi::{bytes_arg, put, quiet_panics};

pub mod aki;
pub mod bend;
pub mod curve;
pub mod draw;
pub mod formula;
pub mod glyphs;
pub mod index;
pub mod engrave;
pub mod plugcfg;
pub mod repeat;
pub mod spatial;
pub mod svg;
pub mod tables;
