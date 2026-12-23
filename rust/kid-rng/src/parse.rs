//! The compact syntax read into patterns. What InDesign's schema uses, and no more: a form that is not known is refused by
//! its line, because one passed over would make a schema that finds less wrong than it says.

use crate::lex::{Kind, Token, words};
use crate::pattern::{Data, DataKind, EMPTY, Id, NOT_ALLOWED, NameClass, Node, Patterns, TEXT};
use std::collections::HashMap;

/// How deep brackets, or definitions that call each other, may go.
const DEEPEST: usize = 200;

enum Ast {
    Fixed(Id),
    Many(Join, Vec<Ast>),
    Optional(Box<Ast>),
    Star(Box<Ast>),
    Plus(Box<Ast>),
    Attribute(NameClass, Box<Ast>),
    List(Box<Ast>),
    Value(u32),
    Data(u32),
    Element(u32),
    Name(String, String),
}

#[derive(Clone, Copy, PartialEq)]
enum Join {
    Choice,
    Group,
    Interleave,
}

pub struct Element {
    pub name: NameClass,
    pub content: Id,
}

/// A schema that has been read. It does not change, and any number of checks may use it at once.
pub struct Schema {
    pub(crate) patterns: Patterns<'static>,
    pub(crate) elements: Vec<Element>,
    /// Namespace and local name of every name the schema writes.
    pub(crate) names: Vec<(String, String)>,
    /// A fixed value, and whether its spaces count (`string "..."`).
    pub(crate) values: Vec<(String, bool)>,
    pub(crate) data: Vec<Data>,
    /// Every name's number, by its local part (more than one where namespaces share it).
    pub(crate) numbers: HashMap<String, Vec<u32>>,
    pub(crate) start: Id,
}

impl Schema {
    /// How many element patterns it holds.
    pub fn elements(&self) -> usize {
        self.elements.len()
    }
}

/// Reads a schema: main's text, and included() for a file it includes by name (None: there is no such file).
/// Err: which line cannot be read, and why.
pub fn read(main: &str, included: &dyn Fn(&str) -> Option<String>) -> Result<Schema, String> {
    let mut reader = Reader { included, ..Reader::new(included) };
    reader.file(main, "", 0)?;
    reader.finish()
}

struct Reader<'f> {
    included: &'f dyn Fn(&str) -> Option<String>,
    namespaces: HashMap<String, String>,
    /// The prefixes bound to the XML Schema datatypes.
    types: Vec<String>,
    definitions: HashMap<String, Ast>,
    elements: Vec<(NameClass, Ast)>,
    names: Vec<(String, String)>,
    values: Vec<(String, bool)>,
    data: Vec<Data>,
}

struct Tokens<'t> {
    all: Vec<Token>,
    at: usize,
    /// "" for the first file, "datatype.rnc " for one it includes: stands before "line 3".
    file: &'t str,
}

impl Tokens<'_> {
    fn peek(&self) -> &Kind {
        &self.all[self.at].kind
    }

    fn is(&self, sign: &str) -> bool {
        matches!(self.peek(), Kind::Sign(s) if *s == sign)
    }

    fn next(&mut self) -> Kind {
        let kind = self.peek().clone();
        self.at = (self.at + 1).min(self.all.len() - 1);
        kind
    }

    /// The place of the token last taken.
    fn place(&self) -> String {
        format!("{}line {}", self.file, self.all[self.at.saturating_sub(1)].line)
    }

    fn take(&mut self, sign: &str) -> Result<(), String> {
        match self.next() {
            Kind::Sign(s) if s == sign => Ok(()),
            other => Err(format!("{}: {} where \"{sign}\" should stand", self.place(), said(&other))),
        }
    }

    fn text(&mut self) -> Result<String, String> {
        match self.next() {
            Kind::Text(text) => Ok(text),
            other => Err(format!("{}: {} where a quoted text should stand", self.place(), said(&other))),
        }
    }

    fn name(&mut self) -> Result<String, String> {
        match self.next() {
            Kind::Name(name) => Ok(name),
            other => Err(format!("{}: {} where a name should stand", self.place(), said(&other))),
        }
    }
}

fn said(kind: &Kind) -> String {
    match kind {
        Kind::Name(name) => format!("\"{name}\""),
        Kind::Text(text) => format!("the text \"{text}\""),
        Kind::Sign(sign) => format!("\"{sign}\""),
        Kind::End => "the end of the file".to_string(),
    }
}

/// The number of an item in a list that holds each once.
fn number<T: PartialEq>(list: &mut Vec<T>, item: T) -> u32 {
    let at = list.iter().position(|x| *x == item).unwrap_or_else(|| {
        list.push(item);
        list.len() - 1
    });
    at as u32
}

impl<'f> Reader<'f> {
    fn new(included: &'f dyn Fn(&str) -> Option<String>) -> Self {
        Self {
            included,
            // (Both are bound from the start, by the syntax's own rules.)
            namespaces: HashMap::from([("xml".to_string(), "http://www.w3.org/XML/1998/namespace".to_string())]),
            types: vec!["xsd".to_string()],
            definitions: HashMap::new(),
            elements: Vec::new(),
            names: Vec::new(),
            values: Vec::new(),
            data: Vec::new(),
        }
    }

    fn file(&mut self, text: &str, name: &str, depth: usize) -> Result<(), String> {
        if depth > 8 {
            return Err(format!("{name} is included too deep"));
        }
        let file = if name.is_empty() { String::new() } else { format!("{name} ") };
        let mut t = Tokens { all: words(text).map_err(|why| format!("{file}{why}"))?, at: 0, file: &file };
        while *t.peek() != Kind::End {
            match t.peek() {
                Kind::Name(word) if word == "datatypes" => {
                    t.next();
                    let prefix = t.name()?;
                    t.take("=")?;
                    let uri = t.text()?;
                    if uri != "http://www.w3.org/2001/XMLSchema-datatypes" {
                        return Err(format!("{}: datatypes other than XML Schema's: {uri}", t.place()));
                    }
                    self.types.push(prefix);
                }
                Kind::Name(word) if word == "namespace" => {
                    t.next();
                    let prefix = t.name()?;
                    t.take("=")?;
                    let uri = t.text()?;
                    self.namespaces.insert(prefix, uri);
                }
                Kind::Name(word) if word == "grammar" => {
                    t.next();
                    t.take("{")?;
                    while !t.is("}") {
                        self.definition(&mut t, depth)?;
                    }
                    t.next();
                }
                _ => self.definition(&mut t, depth)?,
            }
        }
        Ok(())
    }

    fn definition(&mut self, t: &mut Tokens, depth: usize) -> Result<(), String> {
        let name = t.name()?;
        if name == "include" {
            let file = t.text()?;
            let text = (self.included)(&file).ok_or_else(|| format!("{}: there is no file \"{file}\" to include", t.place()))?;
            return self.file(&text, &file, depth + 1);
        }
        let sign = t.next();
        let place = t.place();
        let pattern = match sign {
            Kind::Sign("=" | "|=" | "&=") => self.pattern(t, 0)?,
            other => return Err(format!("{place}: {} after \"{name}\", where \"=\" should stand", said(&other))),
        };
        let whole = match (self.definitions.remove(&name), &sign) {
            (None, _) => pattern,
            (Some(_), Kind::Sign("=")) => return Err(format!("{place}: \"{name}\" is defined a second time")),
            (Some(before), Kind::Sign("|=")) => Ast::Many(Join::Choice, vec![before, pattern]),
            (Some(before), _) => Ast::Many(Join::Interleave, vec![before, pattern]),
        };
        self.definitions.insert(name, whole);
        Ok(())
    }

    fn pattern(&mut self, t: &mut Tokens, depth: usize) -> Result<Ast, String> {
        if depth > DEEPEST {
            return Err(format!("{}: brackets nested too deep", t.place()));
        }
        let first = self.repeated(t, depth)?;
        let mut items = vec![first];
        let mut join = None;
        loop {
            let this = match t.peek() {
                Kind::Sign("|") => Join::Choice,
                Kind::Sign(",") => Join::Group,
                Kind::Sign("&") => Join::Interleave,
                _ => break,
            };
            t.next();
            if join.is_some_and(|j| j != this) {
                return Err(format!("{}: two different operators side by side, without brackets", t.place()));
            }
            join = Some(this);
            items.push(self.repeated(t, depth)?);
        }
        Ok(match join {
            None => items.remove(0),
            Some(join) => Ast::Many(join, items),
        })
    }

    fn repeated(&mut self, t: &mut Tokens, depth: usize) -> Result<Ast, String> {
        let one = self.single(t, depth)?;
        let whole = match t.peek() {
            Kind::Sign("?") => Ast::Optional(Box::new(one)),
            Kind::Sign("*") => Ast::Star(Box::new(one)),
            Kind::Sign("+") => Ast::Plus(Box::new(one)),
            _ => return Ok(one),
        };
        t.next();
        Ok(whole)
    }

    /// What stands between { and }; nothing at all is nothing.
    fn body(&mut self, t: &mut Tokens, depth: usize) -> Result<Ast, String> {
        t.take("{")?;
        let inside = if t.is("}") { Ast::Fixed(EMPTY) } else { self.pattern(t, depth + 1)? };
        t.take("}")?;
        Ok(inside)
    }

    fn name_class(&mut self, t: &mut Tokens) -> Result<NameClass, String> {
        if t.is("*") {
            t.next();
            return Ok(NameClass::Any);
        }
        let name = t.name()?;
        let (uri, local) = match name.split_once(':') {
            None => (String::new(), name.as_str()),
            Some((prefix, local)) => match self.namespaces.get(prefix) {
                Some(uri) => (uri.clone(), local),
                None => return Err(format!("{}: no namespace is declared for \"{prefix}\"", t.place())),
            },
        };
        Ok(match local {
            "*" => NameClass::AnyOf(number(&mut self.names, (uri, String::new()))),
            _ => NameClass::One(number(&mut self.names, (uri, local.to_string()))),
        })
    }

    fn single(&mut self, t: &mut Tokens, depth: usize) -> Result<Ast, String> {
        let word = match t.next() {
            Kind::Text(text) => return Ok(self.value(text, false)),
            Kind::Sign("(") => {
                if t.is(")") {
                    t.next();
                    return Ok(Ast::Fixed(EMPTY));
                }
                let inside = self.pattern(t, depth + 1)?;
                t.take(")")?;
                return Ok(inside);
            }
            Kind::Name(word) => word,
            other => return Err(format!("{}: {} where a pattern should stand", t.place(), said(&other))),
        };
        Ok(match word.as_str() {
            "element" => {
                let name = self.name_class(t)?;
                let content = self.body(t, depth)?;
                self.elements.push((name, content));
                Ast::Element(self.elements.len() as u32 - 1)
            }
            "attribute" => Ast::Attribute(self.name_class(t)?, Box::new(self.body(t, depth)?)),
            "list" => Ast::List(Box::new(self.body(t, depth)?)),
            "text" => Ast::Fixed(TEXT),
            "empty" => Ast::Fixed(EMPTY),
            "notAllowed" => Ast::Fixed(NOT_ALLOWED),
            "string" | "token" => match t.peek() {
                Kind::Text(_) => {
                    let text = t.text()?;
                    self.value(text, word == "string")
                }
                _ => self.typed(t, DataKind::String)?,
            },
            "mixed" | "parent" | "external" | "grammar" | "default" | "div" | "inherit" => {
                return Err(format!("{}: \"{word}\" is a form this does not read", t.place()));
            }
            _ => match word.split_once(':') {
                None => Ast::Name(word, t.place()),
                Some((prefix, kind)) if self.types.iter().any(|p| p == prefix) => {
                    let kind = match kind {
                        "string" => DataKind::String,
                        "boolean" => DataKind::Boolean,
                        "int" => DataKind::Int,
                        "short" => DataKind::Short,
                        "double" => DataKind::Double,
                        "dateTime" => DataKind::DateTime,
                        _ => return Err(format!("{}: the type \"{word}\" is not known", t.place())),
                    };
                    self.typed(t, kind)?
                }
                Some((prefix, _)) => return Err(format!("{}: no datatypes are declared for \"{prefix}\"", t.place())),
            },
        })
    }

    fn value(&mut self, text: String, spaces_count: bool) -> Ast {
        let text = if spaces_count { text } else { text.split_whitespace().collect::<Vec<_>>().join(" ") };
        Ast::Value(number(&mut self.values, (text, spaces_count)))
    }

    /// A type, with the bounds that may stand after it in { }.
    fn typed(&mut self, t: &mut Tokens, kind: DataKind) -> Result<Ast, String> {
        let mut data = Data { kind, least: None, most: None };
        if t.is("{") {
            t.next();
            while !t.is("}") {
                let bound = t.name()?;
                let place = t.place();
                t.take("=")?;
                let text = t.text()?;
                let numbers = matches!(kind, DataKind::Int | DataKind::Short | DataKind::Double);
                let slot = match bound.as_str() {
                    "minInclusive" if numbers => &mut data.least,
                    "maxInclusive" if numbers => &mut data.most,
                    _ => return Err(format!("{place}: \"{bound}\" is a limit this does not know for that type")),
                };
                *slot = Some(text.trim().parse().map_err(|_| format!("{place}: \"{text}\" is no number"))?);
            }
            t.next();
        }
        Ok(Ast::Data(number(&mut self.data, data)))
    }

    fn finish(self) -> Result<Schema, String> {
        let mut making = Making { definitions: &self.definitions, made: HashMap::new(), patterns: Patterns::new() };
        let start = making.named("start", "", 0).map_err(|why| if self.definitions.contains_key("start") { why } else { "it defines no \"start\"".into() })?;
        let mut elements = Vec::with_capacity(self.elements.len());
        for (name, content) in &self.elements {
            elements.push(Element { name: *name, content: making.pattern(content, 0)? });
        }
        let mut numbers: HashMap<String, Vec<u32>> = HashMap::new();
        for (n, (_, local)) in self.names.iter().enumerate() {
            numbers.entry(local.clone()).or_default().push(n as u32);
        }
        Ok(Schema { patterns: making.patterns, elements, names: self.names, values: self.values, data: self.data, numbers, start })
    }
}

/// The definitions turned into numbered patterns. An element inside one is only its number, so a schema that nests an
/// element in itself ends here.
struct Making<'d> {
    definitions: &'d HashMap<String, Ast>,
    /// None while a definition is being made: met again then, it is its own beginning.
    made: HashMap<&'d str, Option<Id>>,
    patterns: Patterns<'static>,
}

impl<'d> Making<'d> {
    fn named(&mut self, name: &str, place: &str, depth: usize) -> Result<Id, String> {
        let before = if place.is_empty() { String::new() } else { format!("{place}: ") };
        let Some((name, ast)) = self.definitions.get_key_value(name) else {
            return Err(format!("{before}\"{name}\" is defined nowhere"));
        };
        match self.made.get(name.as_str()) {
            Some(Some(id)) => return Ok(*id),
            Some(None) => return Err(format!("{before}\"{name}\" is defined by itself, with no element between")),
            None => {}
        }
        self.made.insert(name, None);
        let id = self.pattern(ast, depth + 1)?;
        self.made.insert(name, Some(id));
        Ok(id)
    }

    fn pattern(&mut self, ast: &'d Ast, depth: usize) -> Result<Id, String> {
        if depth > 4 * DEEPEST {
            return Err("its definitions call each other too deep".into());
        }
        Ok(match ast {
            Ast::Fixed(id) => *id,
            Ast::Many(join, items) => {
                let items = items.iter().map(|item| self.pattern(item, depth + 1)).collect::<Result<Vec<_>, _>>()?;
                let join = match join {
                    Join::Choice => Patterns::choice,
                    Join::Group => Patterns::group,
                    Join::Interleave => Patterns::interleave,
                };
                self.patterns.joined(&items, join)
            }
            Ast::Optional(one) => {
                let one = self.pattern(one, depth + 1)?;
                self.patterns.optional(one)
            }
            Ast::Star(one) => {
                let one = self.pattern(one, depth + 1)?;
                let many = self.patterns.one_or_more(one);
                self.patterns.optional(many)
            }
            Ast::Plus(one) => {
                let one = self.pattern(one, depth + 1)?;
                self.patterns.one_or_more(one)
            }
            Ast::Attribute(name, value) => {
                let value = self.pattern(value, depth + 1)?;
                self.patterns.number(Node::Attribute(*name, value))
            }
            Ast::List(items) => {
                let items = self.pattern(items, depth + 1)?;
                self.patterns.number(Node::List(items))
            }
            Ast::Value(n) => self.patterns.number(Node::Value(*n)),
            Ast::Data(n) => self.patterns.number(Node::Data(*n)),
            Ast::Element(n) => self.patterns.number(Node::Element(*n)),
            Ast::Name(name, place) => self.named(name, place, depth)?,
        })
    }
}
