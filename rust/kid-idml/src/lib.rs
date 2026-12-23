//! An IDML, a snippet (IDMS) or an InCopy file (ICML, ICMA, ICAP) checked without being opened: against the schema the running
//! InDesign writes of itself, and for what no schema can say - a part the package does not have, a name that leads to nothing.
//!
//! InDesign opens a file with faults in it and drops, without a word, what it does not know. This says what and where.
//!
//! WHAT IT DOES NOT SAY. No fault found is not a promise that InDesign opens the file, nor that it looks as meant: the schema
//! gives many attributes no bounds. A file that could not be checked, or not to its end, is never answered with nothing: the
//! first line then begins "not checked".

#![forbid(unsafe_code)]

mod head;
mod parts;
mod refs;
mod words;
mod zip;

use kid_rng::Schema;
use std::time::Duration;

/// What a file may cost. Past one of them the check ends and says so.
pub struct Limits {
    /// Bytes of XML, over all parts.
    pub unpacked: usize,
    /// Elements in one another.
    pub depth: usize,
    /// Different lines in the answer; the rest are counted.
    pub lines: usize,
    pub time: Duration,
}

impl Default for Limits {
    fn default() -> Self {
        Self { unpacked: 512 << 20, depth: 512, lines: 200, time: Duration::from_secs(60) }
    }
}

pub struct Report {
    /// The faults, in the order of the parts and their lines.
    pub lines: Vec<String>,
    /// What InDesign writes itself, or puts right itself.
    pub harmless: Vec<String>,
}

pub fn check(file: &[u8], schema: &Schema, limits: &Limits) -> Report {
    parts::Check::new(schema, limits).run(file)
}
