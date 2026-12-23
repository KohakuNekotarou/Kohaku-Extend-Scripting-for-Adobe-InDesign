//! The types a value may have: whether a text is one, and what was wanted, in words.

use crate::parse::Schema;
use crate::pattern::{Data, DataKind, Id, Node, Patterns, TEXT};

/// How many of a list of allowed values are said.
const SAID: usize = 12;

fn digits(text: &str) -> bool {
    !text.is_empty() && text.bytes().all(|b| b.is_ascii_digit())
}

fn unsigned(text: &str) -> &str {
    text.strip_prefix(['+', '-']).unwrap_or(text)
}

fn whole(text: &str) -> Option<i64> {
    if digits(unsigned(text)) { text.parse().ok() } else { None }
}

/// xsd:double's own spelling: Rust reads "inf", "nan" and "infinity" too, which it does not have.
fn real(text: &str) -> Option<f64> {
    match text {
        "INF" => return Some(f64::INFINITY),
        "-INF" => return Some(f64::NEG_INFINITY),
        "NaN" => return Some(f64::NAN),
        _ => {}
    }
    text.bytes().all(|b| b.is_ascii_digit() || matches!(b, b'.' | b'e' | b'E' | b'+' | b'-')).then(|| text.parse().ok()).flatten()
}

/// 2026-12-23T09:15:16, with a fraction and a time zone or without.
fn date_time(text: &str) -> bool {
    let Some((date, time)) = text.split_once('T') else { return false };
    let mut parts = date.strip_prefix('-').unwrap_or(date).split('-');
    let two = |part: Option<&str>, least: u8, most: u8| part.is_some_and(|p| p.len() == 2 && digits(p) && p.parse().is_ok_and(|n: u8| (least..=most).contains(&n)));
    let year = parts.next().is_some_and(|y| y.len() >= 4 && digits(y));
    if !(year && two(parts.next(), 1, 12) && two(parts.next(), 1, 31) && parts.next().is_none()) {
        return false;
    }
    let (time, zone) = match time.find(['Z', '+', '-']) {
        Some(at) => time.split_at(at),
        None => (time, ""),
    };
    let zone_right = matches!(zone, "" | "Z")
        || zone.strip_prefix(['+', '-']).and_then(|z| z.split_once(':')).is_some_and(|(h, m)| two(Some(h), 0, 14) && two(Some(m), 0, 59));
    let (time, fraction) = time.split_once('.').unwrap_or((time, "0"));
    let mut parts = time.split(':');
    zone_right && digits(fraction) && two(parts.next(), 0, 24) && two(parts.next(), 0, 59) && two(parts.next(), 0, 59) && parts.next().is_none()
}

pub fn fits(data: &Data, text: &str) -> bool {
    let text = if data.kind == DataKind::String { text } else { text.trim_matches([' ', '\t', '\r', '\n']) };
    let number = match data.kind {
        DataKind::String => return true,
        // (XML Schema has "1" for true as well: InDesign reads it as false.)
        DataKind::Boolean => return matches!(text, "true" | "false" | "0"),
        DataKind::DateTime => return date_time(text),
        DataKind::Int => whole(text).filter(|n| i32::try_from(*n).is_ok()).map(|n| n as f64),
        DataKind::Short => whole(text).filter(|n| i16::try_from(*n).is_ok()).map(|n| n as f64),
        DataKind::Double => real(text),
    };
    number.is_some_and(|n| data.least.is_none_or(|least| n >= least) && data.most.is_none_or(|most| n <= most))
}

fn bounds(data: &Data) -> String {
    match (data.least, data.most) {
        (Some(least), Some(most)) => format!(" from {least} to {most}"),
        (Some(least), None) => format!(" of {least} or more"),
        (None, Some(most)) => format!(" of {most} or less"),
        (None, None) => String::new(),
    }
}

/// One of the type, and several of it.
fn nouns(data: &Data) -> (String, String) {
    let (one, many) = match data.kind {
        DataKind::String => ("text", "texts"),
        DataKind::Boolean => ("true or false", "values, each true or false"),
        DataKind::Int | DataKind::Short => ("a whole number", "whole numbers"),
        DataKind::Double => ("a number", "numbers"),
        DataKind::DateTime => ("a date and time", "dates and times"),
    };
    (format!("{one}{}", bounds(data)), format!("{many}{}", bounds(data)))
}

struct Words<'a> {
    schema: &'a Schema,
    patterns: &'a Patterns<'a>,
}

/// What the patterns take, as a person says it: "a number from 0 to 100", "3 numbers", "one of Left, Right, Both".
pub fn wanted(schema: &Schema, patterns: &Patterns, all: &[Id]) -> String {
    Words { schema, patterns }.any_of(all)
}

impl Words<'_> {
    fn any_of(&self, all: &[Id]) -> String {
        let mut kinds: Vec<String> = Vec::new();
        let mut values: Vec<&str> = Vec::new();
        let mut left: Vec<Id> = all.iter().rev().copied().collect();
        while let Some(p) = left.pop() {
            let kind = match self.patterns.node(p) {
                Node::Choice(a, b) | Node::Group(a, b) | Node::Interleave(a, b) => {
                    left.extend([b, a]);
                    continue;
                }
                Node::OneOrMore(a) => {
                    left.push(a);
                    continue;
                }
                Node::Value(n) => {
                    let value = self.schema.values[n as usize].0.as_str();
                    if !values.contains(&value) {
                        values.push(value);
                    }
                    continue;
                }
                Node::Data(n) => nouns(&self.schema.data[n as usize]).0,
                Node::List(items) => self.list(items),
                _ if p == TEXT => "text".to_string(),
                _ => continue,
            };
            if !kinds.contains(&kind) {
                kinds.push(kind);
            }
        }
        match values.as_slice() {
            [] => {}
            [one] => kinds.push(format!("\"{one}\"")),
            many => {
                let more = many.len().saturating_sub(SAID);
                let end = if more > 0 { format!(" and {more} more") } else { String::new() };
                kinds.push(format!("one of {}{end}", many[..many.len() - more].join(", ")));
            }
        }
        if kinds.is_empty() { "nothing".to_string() } else { kinds.join(" or ") }
    }

    /// "3 numbers", "a list of texts", "a list: a number, true or false".
    fn list(&self, items: Id) -> String {
        let mut each: Vec<Id> = Vec::new();
        let mut any_number = false;
        let mut left = vec![items];
        while let Some(p) = left.pop() {
            match self.patterns.node(p) {
                Node::Group(a, b) => left.extend([b, a]),
                Node::OneOrMore(a) => {
                    any_number = true;
                    left.push(a);
                }
                Node::Choice(a, b) if self.patterns.nullable(p) => {
                    any_number = true;
                    left.extend([b, a].into_iter().filter(|x| self.patterns.node(*x) != Node::Empty));
                }
                Node::Empty => {}
                _ => each.push(p),
            }
        }
        let several = |p: Id| match self.patterns.node(p) {
            Node::Data(n) => nouns(&self.schema.data[n as usize]).1,
            _ => format!("values, each {}", self.any_of(&[p])),
        };
        match each.as_slice() {
            [] => "nothing".to_string(),
            [one, rest @ ..] if rest.iter().all(|p| p == one) => match (any_number, each.len()) {
                (true, _) => format!("a list of {}", several(*one)),
                (false, 1) => self.any_of(&[*one]),
                (false, n) => format!("{n} {}", several(*one)),
            },
            _ => format!("a list: {}", each.iter().map(|p| self.any_of(&[*p])).collect::<Vec<_>>().join(", ")),
        }
    }
}
