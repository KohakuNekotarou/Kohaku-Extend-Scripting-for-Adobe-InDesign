//! A RELAX NG schema in the compact syntax, read, and a document's elements checked against it as they come.
//!
//! It knows nothing of InDesign: kid-idml hands it the schema InDesign writes of its own IDML (app.generateIDMLSchema) and
//! the elements of a file. The forms it reads are the ones that schema uses; any other is refused (parse.rs). The one
//! thing taken from InDesign's writing is a comment whose later lines have lost their '#' (lex.rs).
//!
//! No unsafe code, no other crate.

#![forbid(unsafe_code)]

mod check;
mod lex;
mod parse;
mod pattern;
mod types;

pub use check::{Checker, Fault, Name};
pub use parse::{Schema, read};
