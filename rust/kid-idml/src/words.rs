//! What is said of a fault, and the lines of an answer: the same fault again is counted on its first line.

use kid_rng::Fault;
use std::collections::HashMap;

/// Where in the file something stands: the part's number in reading order, and the line in it (0 - the part itself).
#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub struct Place {
    pub part: usize,
    pub line: u32,
}

/// An element being read.
pub struct Open {
    pub name: String,
    /// Its Name, or else its Self.
    pub label: Option<String>,
    pub at: Place,
    /// Its text is an object's name.
    pub names: bool,
}

/// The most of a value that is said.
const SAID: usize = 80;

pub fn short(text: &str) -> String {
    let mut chars = text.chars();
    let mut out: String = chars.by_ref().take(SAID).map(|c| if c.is_control() { ' ' } else { c }).collect();
    if chars.next().is_some() {
        out.push_str("...");
    }
    out
}

/// "ParagraphStyle "Body"", "Leading of ParagraphStyle "Body"".
pub fn object(open: &[Open]) -> String {
    let Some(top) = open.last() else { return String::new() };
    let labelled = |o: &Open| o.label.as_ref().map(|label| format!("{} \"{}\"", o.name, short(label)));
    if let Some(own) = labelled(top) {
        return own;
    }
    match open.iter().rev().find_map(labelled) {
        Some(owner) => format!("{} of {owner}", top.name),
        None => top.name.clone(),
    }
}

/// The parts' names by their numbers; an empty one is of a file that has no parts.
pub fn place(parts: &[String], at: Place) -> String {
    let name = parts.get(at.part).map_or("", String::as_str);
    match (name, at.line) {
        ("", line) => format!("line {line}"),
        (name, 0) => name.to_string(),
        (name, line) => format!("{name} line {line}"),
    }
}

/// Which faults are the same one again, and the fault in words.
pub fn say(open: &[Open], fault: &Fault) -> (String, String) {
    let name = open.last().map_or("", |o| o.name.as_str());
    let key = |kind: &str, more: &str| format!("{kind}\0{name}\0{more}");
    // A value that is none of a fixed list is a mistake of its own; a thousand different non-numbers are one.
    let of = |wanted: &str, value: &str| if wanted.contains("one of ") || wanted.starts_with('"') { value.to_string() } else { String::new() };
    let (key, what) = match fault {
        Fault::UnknownElement => (key("element", ""), "InDesign's schema has no such element".to_string()),
        Fault::ElementNotHere => {
            let parent = open.len().checked_sub(2).map_or("", |n| open[n].name.as_str());
            (key("place", parent), format!("may not stand in {parent} here: InDesign's schema has it in another place, in another order, or fewer times"))
        }
        Fault::UnknownAttribute { name } => (key("attribute", name), format!("InDesign's schema gives it no attribute {}", short(name))),
        Fault::AttributeValue { name, value, wanted } => {
            (key("value", &format!("{name}\0{}", of(wanted, value))), format!("{}=\"{}\" is not {wanted}", short(name), short(value)))
        }
        Fault::AttributeMissing { names } => (key("missing", &names.join(" ")), format!("has no {}, which it must have", names.join(" or "))),
        Fault::TextNotHere { text } => (key("text", ""), format!("may not have text straight in it (\"{}\")", short(text))),
        Fault::TextValue { text, wanted } if text.is_empty() => (key("empty", ""), format!("is empty, and must be {wanted}")),
        Fault::TextValue { text, wanted } => (key("textvalue", &of(wanted, text)), format!("the text \"{}\" is not {wanted}", short(text))),
        Fault::Incomplete => (key("incomplete", ""), "ends before something that must be in it".to_string()),
    };
    (key, format!("{} - {what}", object(open)))
}

/// What InDesign writes itself although its schema does not have it so.
pub fn harmless(open: &[Open], fault: &Fault) -> bool {
    let (Some(top), Some(parent)) = (open.last(), open.len().checked_sub(2).map(|n| open[n].name.as_str())) else { return false };
    let known = match parent {
        "Document" => matches!(top.name.as_str(), "NumberingList" | "NamedGrid" | "Condition"),
        "EndnoteRange" => top.name == "Content",
        "CharacterStyleRange" => top.name == "Endnote",
        _ => false,
    };
    known && matches!(fault, Fault::UnknownElement | Fault::ElementNotHere)
}

struct Line {
    place: Place,
    text: String,
    times: usize,
    /// Why it is harmless; empty for a fault.
    why: &'static str,
}

pub struct Lines {
    most: usize,
    lines: Vec<Line>,
    by_key: HashMap<String, usize>,
    left_out: usize,
}

impl Lines {
    pub fn new(most: usize) -> Self {
        Self { most, lines: Vec::new(), by_key: HashMap::new(), left_out: 0 }
    }

    pub fn add(&mut self, place: Place, key: String, text: String, times: usize) {
        self.add_harmless(place, key, text, times, "");
    }

    pub fn add_harmless(&mut self, place: Place, key: String, text: String, times: usize, why: &'static str) {
        if let Some(n) = self.by_key.get(&key) {
            self.lines[*n].times += times;
        } else if self.lines.len() < self.most {
            self.by_key.insert(key, self.lines.len());
            self.lines.push(Line { place, text, times, why });
        } else {
            self.left_out += times;
        }
    }

    /// In the order of the parts and their lines; `left_out` says what the ones past the most were.
    pub fn finish(mut self, parts: &[String], left_out: &str) -> Vec<String> {
        self.lines.sort_by_key(|line| line.place);
        let mut out: Vec<String> = Vec::with_capacity(self.lines.len() + 1);
        for line in &self.lines {
            let more = if line.times > 1 { format!(" (and {} more like it)", line.times - 1) } else { String::new() };
            let mark = if line.why.is_empty() { String::new() } else { format!(" [harmless: {}]", line.why) };
            out.push(format!("{}: {}{more}{mark}", place(parts, line.place), line.text));
        }
        if self.left_out > 0 {
            out.push(format!("and {} {left_out}", self.left_out));
        }
        out
    }
}
