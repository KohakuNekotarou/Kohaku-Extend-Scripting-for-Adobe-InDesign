//! A document's elements checked as they come: James Clark's derivatives ("An algorithm for RELAX NG validation"). What may
//! still stand in an element is a pattern; each attribute, child and text that comes leaves the pattern of what may come
//! after it.
//!
//! Two things differ from the paper. What an element's parent may hold after it is not written into the element's own
//! pattern but kept beside it (`Way`), so that a pattern depends on nothing around it, and what was once worked out for a
//! kind of element holds for all of that kind. And a fault does not end the check: what was wrong is stepped over, in the
//! way that leaves what follows, if it is right, without a fault.

use crate::parse::Schema;
use crate::pattern::{EMPTY, Id, NOT_ALLOWED, NameClass, Node, Patterns, QuickMap, TEXT};
use crate::types;
use std::collections::HashMap;
use std::rc::Rc;

/// An element's or an attribute's name: its namespace ("" for none) and its local part.
#[derive(Clone, Copy, Debug)]
pub struct Name<'a> {
    pub uri: &'a str,
    pub local: &'a str,
}

/// One thing that is not as the schema says.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Fault {
    /// The schema has no element of this name. What is in it is not looked at.
    UnknownElement,
    /// The schema has the element, and not in this place: under another parent, in another order, or once more than it may
    /// be. What is in it is checked.
    ElementNotHere,
    UnknownAttribute { name: String },
    /// `wanted` in words: "a number from 0 to 100", "one of Left, Right".
    AttributeValue { name: String, value: String, wanted: String },
    /// The names that must stand there - or, where the schema leaves a choice, the ones it leaves it between.
    AttributeMissing { names: Vec<String> },
    TextNotHere { text: String },
    TextValue { text: String, wanted: String },
    /// The element ends, and something that must be in it has not come.
    Incomplete,
}

/// One way the schema can be read so far, for one open element.
#[derive(Clone, Copy, PartialEq)]
struct Way {
    /// What may still stand in the element.
    content: Id,
    /// Which way of its parent it goes with, and what may stand in the parent after it.
    parent: usize,
    rest: Id,
}

#[derive(Default)]
struct Level {
    ways: Vec<Way>,
    /// An unknown element, or one in it: nothing is checked.
    passed_over: bool,
    /// Checked by itself, being out of place: its end tells the parent nothing.
    apart: bool,
    /// A child here was a fault, which is reason enough for what then seems to be missing.
    faulted: bool,
    children: bool,
    text: bool,
    blank: String,
}

/// An attribute pattern: its own number, and its value's pattern.
type Attribute = (Id, Id);

/// The attribute patterns of an element's content, by the number of the name they take.
#[derive(Default)]
struct Attributes {
    named: QuickMap<u32, Vec<Attribute>>,
    /// Those that take more than one name.
    wide: Vec<(NameClass, Attribute)>,
}
/// What an element of some name opens: its content, and what may follow it.
type Opened = (Id, Id);

/// One document being checked.
pub struct Checker<'s> {
    schema: &'s Schema,
    patterns: Patterns<'s>,
    levels: Vec<Level>,
    opened: QuickMap<(Id, u32), Rc<[Opened]>>,
    attributes: QuickMap<Id, Rc<Attributes>>,
    /// Sets of attribute patterns that take the same attribute, where there is more than one of them.
    sets: HashMap<Vec<Id>, u32>,
    taken: QuickMap<(Id, u32), Id>,
    swapped: QuickMap<(Id, Id), Id>,
}

/// A name as the schema knows it: its number there, or NAMELESS with its namespace to go by.
#[derive(Clone, Copy)]
struct Known<'a> {
    number: u32,
    uri: &'a str,
}

const NAMELESS: u32 = u32::MAX;

/// Marks the number of a set of patterns, where a pattern's own number could stand.
const MANY: u32 = 1 << 31;

/// The most of a wrong text that is kept in a fault.
const KEPT: usize = 200;

fn kept(text: &str) -> String {
    text.trim().chars().take(KEPT).collect()
}

fn blank(text: &str) -> bool {
    text.bytes().all(|b| matches!(b, b' ' | b'\t' | b'\r' | b'\n'))
}

impl<'s> Checker<'s> {
    pub fn new(schema: &'s Schema) -> Self {
        let document = Level { ways: vec![Way { content: schema.start, parent: 0, rest: EMPTY }], ..Level::default() };
        Self {
            schema,
            patterns: Patterns::on(&schema.patterns),
            levels: vec![document],
            opened: QuickMap::default(),
            attributes: QuickMap::default(),
            sets: HashMap::new(),
            taken: QuickMap::default(),
            swapped: QuickMap::default(),
        }
    }

    /// How much has been worked out and kept - it grows with the kinds of elements met, not with their number.
    pub fn remembered(&self) -> usize {
        self.patterns.len() - self.schema.patterns.len() + self.opened.len() + self.attributes.len() + self.taken.len() + self.swapped.len()
    }

    /// An element begins, with all its attributes (without the namespace declarations).
    pub fn start(&mut self, name: Name, attributes: &[(Name, &str)]) -> Vec<Fault> {
        let mut faults = Vec::new();
        let Some(above) = self.levels.last_mut() else { return faults };
        if above.passed_over {
            self.levels.push(Level { passed_over: true, ..Level::default() });
            return faults;
        }
        above.children = true;
        let known = self.known(name);
        let mut level = Level::default();
        for at in 0..self.top().ways.len() {
            let content = self.top().ways[at].content;
            for &(content, rest) in self.opens(content, known).iter() {
                let way = Way { content, parent: at, rest };
                if !level.ways.contains(&way) {
                    level.ways.push(way);
                }
            }
        }
        if level.ways.is_empty() {
            if let Some(above) = self.levels.last_mut() {
                above.faulted = true;
            }
            let schema = self.schema;
            for element in schema.elements.iter().filter(|e| e.name == NameClass::One(known.number)) {
                let way = Way { content: element.content, parent: 0, rest: EMPTY };
                if !level.ways.contains(&way) {
                    level.ways.push(way);
                }
            }
            level.apart = true;
            level.passed_over = level.ways.is_empty();
            faults.push(if level.passed_over { Fault::UnknownElement } else { Fault::ElementNotHere });
        }
        if !level.passed_over {
            self.attributes(&mut level.ways, attributes, &mut faults);
        }
        self.levels.push(level);
        faults
    }

    /// Text in the open element: the whole of it up to the next child or the element's end, in one call.
    pub fn text(&mut self, text: &str) -> Vec<Fault> {
        let outside = self.levels.len() < 2;
        let Some(level) = self.levels.last_mut() else { return Vec::new() };
        if level.passed_over || outside {
            return Vec::new();
        }
        if blank(text) {
            // (Spaces between children say nothing; alone in an element they may be its value. The end tells which.)
            level.blank = text.to_string();
            return Vec::new();
        }
        level.text = true;
        let children = level.children;
        let before = std::mem::take(&mut level.ways);
        let mut ways = Vec::with_capacity(before.len());
        for way in &before {
            let content = self.after_text(way.content, text);
            if content != NOT_ALLOWED {
                ways.push(Way { content, ..*way });
            }
        }
        let mut faults = Vec::new();
        if ways.is_empty() {
            let wanted = self.text_wanted(&before);
            if wanted.is_empty() || children {
                faults.push(Fault::TextNotHere { text: kept(text) });
                ways = before;
            } else {
                faults.push(Fault::TextValue { text: kept(text), wanted: types::wanted(self.schema, &self.patterns, &wanted) });
                ways = before.iter().map(|way| Way { content: self.without_values(way.content), ..*way }).collect();
            }
        }
        if let Some(level) = self.levels.last_mut() {
            level.ways = ways;
        }
        faults
    }

    /// The open element ends.
    pub fn end(&mut self) -> Vec<Fault> {
        let mut faults = Vec::new();
        if self.levels.len() < 2 {
            return faults;
        }
        let Some(mut level) = self.levels.pop() else { return faults };
        if level.passed_over {
            return faults;
        }
        let empty = !level.children && !level.text;
        if empty {
            for way in &mut level.ways {
                let with = self.after_text(way.content, &level.blank);
                way.content = self.patterns.choice(way.content, with);
            }
        }
        let whole: Vec<Way> = level.ways.iter().copied().filter(|way| self.patterns.nullable(way.content)).collect();
        if whole.is_empty() {
            if !level.faulted {
                let wanted = if empty { self.text_wanted(&level.ways) } else { Vec::new() };
                faults.push(if wanted.is_empty() {
                    Fault::Incomplete
                } else {
                    Fault::TextValue { text: String::new(), wanted: types::wanted(self.schema, &self.patterns, &wanted) }
                });
            }
        } else {
            level.ways = whole;
        }
        if !level.apart
            && let Some(above) = self.levels.last_mut()
        {
            let before = std::mem::take(&mut above.ways);
            for way in &level.ways {
                let after = Way { content: way.rest, ..before[way.parent] };
                if !above.ways.contains(&after) {
                    above.ways.push(after);
                }
            }
        }
        faults
    }

    fn top(&self) -> &Level {
        &self.levels[self.levels.len() - 1]
    }

    fn attributes(&mut self, ways: &mut Vec<Way>, attributes: &[(Name, &str)], faults: &mut Vec<Fault>) {
        // (The patterns are the element's from before its first attribute: one given twice, or two that rule each other out, are
        // told by what is left of the content.)
        let patterns: Vec<Rc<Attributes>> = ways.iter().map(|way| self.attributes_of(way.content)).collect();
        for &(name, value) in attributes {
            let known = self.known(name);
            let mut named: Vec<Attribute> = Vec::new();
            for of in &patterns {
                let wide = of.wide.iter().filter(|(class, _)| self.takes(*class, known)).map(|(_, one)| one);
                for one in of.named.get(&known.number).into_iter().flatten().chain(wide) {
                    if !named.contains(one) {
                        named.push(*one);
                    }
                }
            }
            if named.is_empty() {
                faults.push(Fault::UnknownAttribute { name: name.local.to_string() });
                continue;
            }
            let mut right: Vec<Id> = Vec::new();
            for &(id, pattern) in &named {
                if self.accepts(pattern, value) {
                    right.push(id);
                }
            }
            let wrong = right.is_empty();
            if wrong {
                right = named.iter().map(|(id, _)| *id).collect();
            }
            let set = match (right.as_slice(), self.sets.get(&right)) {
                ([one], _) => *one,
                (_, Some(&n)) => n,
                (_, None) => {
                    let n = MANY | self.sets.len() as u32;
                    self.sets.insert(right.clone(), n);
                    n
                }
            };
            let mut after = Vec::with_capacity(ways.len());
            for way in ways.iter() {
                let content = match self.taken.get(&(way.content, set)) {
                    Some(&id) => id,
                    None => {
                        let id = self.after_attribute(way.content, &right);
                        self.taken.insert((way.content, set), id);
                        id
                    }
                };
                if content != NOT_ALLOWED {
                    after.push(Way { content, ..*way });
                }
            }
            if wrong {
                let wanted: Vec<Id> = named.iter().map(|(_, pattern)| *pattern).collect();
                let wanted = types::wanted(self.schema, &self.patterns, &wanted);
                faults.push(Fault::AttributeValue { name: name.local.to_string(), value: value.to_string(), wanted });
            }
            if !after.is_empty() {
                *ways = after;
            } else if !wrong {
                // (It belongs to another way the element could have been written, which an earlier attribute has ruled out.)
                faults.push(Fault::UnknownAttribute { name: name.local.to_string() });
            }
        }
        let closed: Vec<Way> = ways.iter().map(|way| Way { content: self.swap_attributes(way.content, NOT_ALLOWED), ..*way }).filter(|way| way.content != NOT_ALLOWED).collect();
        if closed.is_empty() {
            let mut names = Vec::new();
            if let Some(way) = ways.first() {
                self.missing(way.content, &mut names);
            }
            faults.push(Fault::AttributeMissing { names });
            for way in ways.iter_mut() {
                way.content = self.swap_attributes(way.content, EMPTY);
            }
        } else {
            *ways = closed;
        }
    }

    fn known<'n>(&self, name: Name<'n>) -> Known<'n> {
        let number = self.schema.numbers.get(name.local).and_then(|of| of.iter().find(|&&n| self.schema.names[n as usize].0 == name.uri)).copied();
        Known { number: number.unwrap_or(NAMELESS), uri: name.uri }
    }

    fn takes(&self, class: NameClass, name: Known) -> bool {
        match class {
            NameClass::Any => true,
            NameClass::AnyOf(n) => self.schema.names[n as usize].0 == name.uri,
            NameClass::One(n) => n == name.number,
        }
    }

    fn opens(&mut self, p: Id, name: Known) -> Rc<[Opened]> {
        // (A name the schema does not write can only meet a wildcard, and which one may hang on its namespace.)
        let keep = name.number != NAMELESS || name.uri.is_empty();
        if keep && let Some(found) = self.opened.get(&(p, name.number)) {
            return found.clone();
        }
        let mut out: Vec<Opened> = Vec::new();
        match self.patterns.node(p) {
            Node::Element(n) => {
                let element = &self.schema.elements[n as usize];
                if self.takes(element.name, name) {
                    out.push((element.content, EMPTY));
                }
            }
            Node::Choice(a, b) => {
                out.extend(self.opens(a, name).iter());
                out.extend(self.opens(b, name).iter());
            }
            Node::Group(a, b) => {
                for &(content, rest) in self.opens(a, name).iter() {
                    out.push((content, self.patterns.group(rest, b)));
                }
                if self.patterns.nullable(a) {
                    out.extend(self.opens(b, name).iter());
                }
            }
            Node::Interleave(a, b) => {
                for &(content, rest) in self.opens(a, name).iter() {
                    out.push((content, self.patterns.interleave(rest, b)));
                }
                for &(content, rest) in self.opens(b, name).iter() {
                    out.push((content, self.patterns.interleave(a, rest)));
                }
            }
            Node::OneOrMore(a) => {
                let more = self.patterns.optional(p);
                for &(content, rest) in self.opens(a, name).iter() {
                    out.push((content, self.patterns.group(rest, more)));
                }
            }
            _ => {}
        }
        let mut once: Vec<Opened> = Vec::with_capacity(out.len());
        for one in out {
            if !once.contains(&one) {
                once.push(one);
            }
        }
        let once: Rc<[Opened]> = once.into();
        if keep {
            self.opened.insert((p, name.number), once.clone());
        }
        once
    }

    fn attributes_of(&mut self, p: Id) -> Rc<Attributes> {
        if let Some(found) = self.attributes.get(&p) {
            return found.clone();
        }
        let mut out = Attributes::default();
        let mut left = vec![p];
        while let Some(p) = left.pop() {
            match self.patterns.node(p) {
                Node::Attribute(NameClass::One(name), value) => {
                    let of = out.named.entry(name).or_default();
                    if !of.contains(&(p, value)) {
                        of.push((p, value));
                    }
                }
                Node::Attribute(name, value) => {
                    if !out.wide.contains(&(name, (p, value))) {
                        out.wide.push((name, (p, value)));
                    }
                }
                Node::Choice(a, b) | Node::Group(a, b) | Node::Interleave(a, b) => left.extend([b, a].into_iter().filter(|x| self.patterns.has_attributes(*x))),
                Node::OneOrMore(a) => left.push(a),
                _ => {}
            }
        }
        let out = Rc::new(out);
        self.attributes.insert(p, out.clone());
        out
    }

    /// What is left of p once an attribute has come that the patterns of this set take.
    fn after_attribute(&mut self, p: Id, set: &[Id]) -> Id {
        if !self.patterns.has_attributes(p) {
            return NOT_ALLOWED;
        }
        match self.patterns.node(p) {
            Node::Attribute(..) if set.contains(&p) => EMPTY,
            Node::Choice(a, b) => {
                let a = self.after_attribute(a, set);
                let b = self.after_attribute(b, set);
                self.patterns.choice(a, b)
            }
            Node::Group(a, b) => {
                let x = self.after_attribute(a, set);
                let y = self.after_attribute(b, set);
                let x = self.patterns.group(x, b);
                let y = self.patterns.group(a, y);
                self.patterns.choice(x, y)
            }
            Node::Interleave(a, b) => {
                let x = self.after_attribute(a, set);
                let y = self.after_attribute(b, set);
                let x = self.patterns.interleave(x, b);
                let y = self.patterns.interleave(a, y);
                self.patterns.choice(x, y)
            }
            Node::OneOrMore(a) => {
                let x = self.after_attribute(a, set);
                let more = self.patterns.optional(p);
                self.patterns.group(x, more)
            }
            _ => NOT_ALLOWED,
        }
    }

    /// p with every attribute still in it replaced: by NOT_ALLOWED when no more can come, by EMPTY to go on without them.
    fn swap_attributes(&mut self, p: Id, by: Id) -> Id {
        if !self.patterns.has_attributes(p) {
            return p;
        }
        if let Some(&found) = self.swapped.get(&(p, by)) {
            return found;
        }
        let out = match self.patterns.node(p) {
            Node::Attribute(..) => by,
            Node::Choice(a, b) => {
                let (a, b) = (self.swap_attributes(a, by), self.swap_attributes(b, by));
                self.patterns.choice(a, b)
            }
            Node::Group(a, b) => {
                let (a, b) = (self.swap_attributes(a, by), self.swap_attributes(b, by));
                self.patterns.group(a, b)
            }
            Node::Interleave(a, b) => {
                let (a, b) = (self.swap_attributes(a, by), self.swap_attributes(b, by));
                self.patterns.interleave(a, b)
            }
            Node::OneOrMore(a) => {
                let a = self.swap_attributes(a, by);
                self.patterns.one_or_more(a)
            }
            _ => p,
        };
        self.swapped.insert((p, by), out);
        out
    }

    /// The attributes without which p cannot stand.
    fn missing(&mut self, p: Id, names: &mut Vec<String>) {
        if self.swap_attributes(p, NOT_ALLOWED) != NOT_ALLOWED {
            return;
        }
        match self.patterns.node(p) {
            Node::Attribute(NameClass::One(n), _) => {
                let name = &self.schema.names[n as usize].1;
                if !names.contains(name) {
                    names.push(name.clone());
                }
            }
            Node::Choice(a, b) | Node::Group(a, b) | Node::Interleave(a, b) => {
                self.missing(a, names);
                self.missing(b, names);
            }
            Node::OneOrMore(a) => self.missing(a, names),
            _ => {}
        }
    }

    fn accepts(&mut self, p: Id, value: &str) -> bool {
        if p == TEXT || (self.patterns.nullable(p) && blank(value)) {
            return true;
        }
        let after = self.after_text(p, value);
        self.patterns.nullable(after)
    }

    fn after_text(&mut self, p: Id, text: &str) -> Id {
        match self.patterns.node(p) {
            Node::Text => p,
            Node::Value(n) => {
                let (value, spaces_count) = &self.schema.values[n as usize];
                let same = if *spaces_count { value == text } else { value.split(' ').filter(|w| !w.is_empty()).eq(text.split_ascii_whitespace()) };
                if same { EMPTY } else { NOT_ALLOWED }
            }
            Node::Data(n) => {
                if types::fits(&self.schema.data[n as usize], text) {
                    EMPTY
                } else {
                    NOT_ALLOWED
                }
            }
            Node::List(items) => {
                let mut left = items;
                for word in text.split_ascii_whitespace() {
                    left = self.after_text(left, word);
                    if left == NOT_ALLOWED {
                        break;
                    }
                }
                if self.patterns.nullable(left) { EMPTY } else { NOT_ALLOWED }
            }
            Node::Choice(a, b) => {
                let (a, b) = (self.after_text(a, text), self.after_text(b, text));
                self.patterns.choice(a, b)
            }
            Node::Group(a, b) => {
                let x = self.after_text(a, text);
                let x = self.patterns.group(x, b);
                if !self.patterns.nullable(a) {
                    return x;
                }
                let y = self.after_text(b, text);
                self.patterns.choice(x, y)
            }
            Node::Interleave(a, b) => {
                let (x, y) = (self.after_text(a, text), self.after_text(b, text));
                let x = self.patterns.interleave(x, b);
                let y = self.patterns.interleave(a, y);
                self.patterns.choice(x, y)
            }
            Node::OneOrMore(a) => {
                let x = self.after_text(a, text);
                let more = self.patterns.optional(p);
                self.patterns.group(x, more)
            }
            _ => NOT_ALLOWED,
        }
    }

    /// The values (types, fixed values, lists) that may stand as an element's text.
    fn text_wanted(&self, ways: &[Way]) -> Vec<Id> {
        let mut out = Vec::new();
        let mut left: Vec<Id> = ways.iter().rev().map(|way| way.content).collect();
        while let Some(p) = left.pop() {
            match self.patterns.node(p) {
                Node::Value(_) | Node::Data(_) | Node::List(_) if !out.contains(&p) => out.push(p),
                Node::Choice(a, b) | Node::Group(a, b) | Node::Interleave(a, b) => left.extend([b, a]),
                Node::OneOrMore(a) => left.push(a),
                _ => {}
            }
        }
        out
    }

    /// p as if its value had come, whatever it was.
    fn without_values(&mut self, p: Id) -> Id {
        match self.patterns.node(p) {
            Node::Value(_) | Node::Data(_) | Node::List(_) => EMPTY,
            Node::Choice(a, b) => {
                let (a, b) = (self.without_values(a), self.without_values(b));
                self.patterns.choice(a, b)
            }
            Node::Group(a, b) => {
                let (a, b) = (self.without_values(a), self.without_values(b));
                self.patterns.group(a, b)
            }
            Node::Interleave(a, b) => {
                let (a, b) = (self.without_values(a), self.without_values(b));
                self.patterns.interleave(a, b)
            }
            Node::OneOrMore(a) => {
                let a = self.without_values(a);
                self.patterns.one_or_more(a)
            }
            _ => p,
        }
    }
}
