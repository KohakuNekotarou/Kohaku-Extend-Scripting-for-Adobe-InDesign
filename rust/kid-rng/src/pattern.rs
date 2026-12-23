//! The patterns a schema is made of, each kept once and named by its number - so that two that are equal have one number,
//! and what was once worked out for one can be looked up.

use std::collections::HashMap;
use std::hash::{BuildHasherDefault, Hasher};

/// A pattern's number.
pub type Id = u32;

pub const EMPTY: Id = 0;
pub const NOT_ALLOWED: Id = 1;
pub const TEXT: Id = 2;

/// Which names an element or an attribute pattern takes.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum NameClass {
    Any,
    /// Any name of the namespace (a number of Schema::names, whose local part is not looked at).
    AnyOf(u32),
    /// A number of Schema::names.
    One(u32),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum Node {
    Empty,
    NotAllowed,
    Text,
    Choice(Id, Id),
    Group(Id, Id),
    Interleave(Id, Id),
    OneOrMore(Id),
    Attribute(NameClass, Id),
    List(Id),
    /// A number of Schema::values.
    Value(u32),
    /// A number of Schema::data.
    Data(u32),
    /// A number of Schema::elements.
    Element(u32),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DataKind {
    String,
    Boolean,
    Int,
    Short,
    Double,
    DateTime,
}

/// A type of the XML Schema datatypes, with the bounds the schema sets.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Data {
    pub kind: DataKind,
    pub least: Option<f64>,
    pub most: Option<f64>,
}

/// A fast hash for small numbers (the multiply-and-rotate of FxHash): the tables here are asked millions of times, and
/// their keys are this crate's own numbers, not somebody else's text.
#[derive(Default)]
pub struct Quick(u64);

impl Quick {
    fn add(&mut self, word: u64) {
        self.0 = (self.0.rotate_left(5) ^ word).wrapping_mul(0x517c_c1b7_2722_0a95);
    }
}

impl Hasher for Quick {
    fn finish(&self) -> u64 {
        self.0
    }
    fn write(&mut self, bytes: &[u8]) {
        for &b in bytes {
            self.add(u64::from(b));
        }
    }
    fn write_u32(&mut self, n: u32) {
        self.add(u64::from(n));
    }
    fn write_usize(&mut self, n: usize) {
        self.add(n as u64);
    }
    fn write_isize(&mut self, n: isize) {
        self.add(n as u64);
    }
}

pub type QuickMap<K, V> = HashMap<K, V, BuildHasherDefault<Quick>>;

const NULLABLE: u8 = 1;
const ATTRIBUTES: u8 = 2;

/// The patterns made so far. A second one may stand on a first, its numbers going on from there: the schema's own are
/// shared by every check, and what a check makes goes with it.
#[derive(Default)]
pub struct Patterns<'b> {
    base: Option<&'b Patterns<'b>>,
    first: usize,
    nodes: Vec<(Node, u8)>,
    numbers: QuickMap<Node, Id>,
}

impl<'b> Patterns<'b> {
    pub fn new() -> Self {
        let mut made = Self::default();
        for node in [Node::Empty, Node::NotAllowed, Node::Text] {
            made.number(node);
        }
        made
    }

    pub fn on(base: &'b Patterns<'b>) -> Self {
        Self { base: Some(base), first: base.len(), ..Self::default() }
    }

    pub fn len(&self) -> usize {
        self.first + self.nodes.len()
    }

    fn entry(&self, id: Id) -> (Node, u8) {
        match (id as usize).checked_sub(self.first) {
            Some(own) => self.nodes[own],
            None => self.base.map_or((Node::NotAllowed, 0), |b| b.entry(id)),
        }
    }

    pub fn node(&self, id: Id) -> Node {
        self.entry(id).0
    }

    /// Whether the pattern takes nothing at all as well.
    pub fn nullable(&self, id: Id) -> bool {
        self.entry(id).1 & NULLABLE != 0
    }

    /// Whether an attribute stands in it (outside the elements in it).
    pub fn has_attributes(&self, id: Id) -> bool {
        self.entry(id).1 & ATTRIBUTES != 0
    }

    pub fn number(&mut self, node: Node) -> Id {
        if let Some(&id) = self.base.and_then(|b| b.numbers.get(&node)).or_else(|| self.numbers.get(&node)) {
            return id;
        }
        let flags = match node {
            Node::Empty | Node::Text => NULLABLE,
            Node::Attribute(..) => ATTRIBUTES,
            Node::Choice(a, b) => self.entry(a).1 | self.entry(b).1,
            Node::Group(a, b) | Node::Interleave(a, b) => {
                let (a, b) = (self.entry(a).1, self.entry(b).1);
                (a & b & NULLABLE) | ((a | b) & ATTRIBUTES)
            }
            Node::OneOrMore(a) => self.entry(a).1,
            _ => 0,
        };
        let id = self.len() as Id;
        self.nodes.push((node, flags));
        self.numbers.insert(node, id);
        id
    }

    pub fn choice(&mut self, a: Id, b: Id) -> Id {
        let (a, b) = (a.min(b), a.max(b));
        if a == NOT_ALLOWED || a == b {
            return b;
        }
        if b == NOT_ALLOWED {
            return a;
        }
        // (Nothing or X is X, when X takes nothing already.)
        if a == EMPTY && self.nullable(b) {
            return b;
        }
        for (one, other) in [(a, b), (b, a)] {
            if let Node::Choice(x, y) = self.node(one)
                && (x == other || y == other)
            {
                return one;
            }
        }
        self.number(Node::Choice(a, b))
    }

    pub fn group(&mut self, a: Id, b: Id) -> Id {
        match (a, b) {
            (NOT_ALLOWED, _) | (_, NOT_ALLOWED) => NOT_ALLOWED,
            (EMPTY, x) | (x, EMPTY) => x,
            _ => self.number(Node::Group(a, b)),
        }
    }

    pub fn interleave(&mut self, a: Id, b: Id) -> Id {
        match (a, b) {
            (NOT_ALLOWED, _) | (_, NOT_ALLOWED) => NOT_ALLOWED,
            (EMPTY, x) | (x, EMPTY) => x,
            _ => self.number(Node::Interleave(a, b)),
        }
    }

    pub fn one_or_more(&mut self, a: Id) -> Id {
        if matches!(a, EMPTY | NOT_ALLOWED | TEXT) || matches!(self.node(a), Node::OneOrMore(_)) {
            return a;
        }
        self.number(Node::OneOrMore(a))
    }

    pub fn optional(&mut self, a: Id) -> Id {
        self.choice(a, EMPTY)
    }

    /// Many joined by one operator, as a tree no deeper than it must be: InDesign's choices have hundreds of branches, and
    /// everything here goes down a pattern by calling itself.
    pub fn joined(&mut self, items: &[Id], join: fn(&mut Self, Id, Id) -> Id) -> Id {
        match items {
            [] => EMPTY,
            [one] => *one,
            _ => {
                let (left, right) = items.split_at(items.len() / 2);
                let left = self.joined(left, join);
                let right = self.joined(right, join);
                join(self, left, right)
            }
        }
    }
}
