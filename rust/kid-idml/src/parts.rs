//! The file taken apart and walked: a package's parts in the place of the lines that call for them, so that the whole is
//! checked as the one document the schema describes.

use crate::head;
use crate::refs::Refs;
use crate::words::{self, Lines, Open, Place};
use crate::zip::{Entry, Unread, Zip};
use crate::{Limits, Report};
use kid_rng::{Checker, Fault, Name, Schema};
use kx::core::error::XmlError;
use kx::xml::{OwnedName, ParseOptions, XmlEvent, XmlPull};
use std::collections::HashSet;
use std::sync::Arc;
use std::time::Instant;

const PACKAGING: &str = "http://ns.adobe.com/AdobeInDesign/idml/1.0/packaging";
const IDML: &str = "application/vnd.adobe.indesign-idml-package";
/// What InDesign's own files begin with - a document, a template, a book, a library.
const INDESIGN: &[u8] = b"\x06\x06\xED\xF5\xD8\x1D\x46\xE5\xBD\x31\xEF\xE7\xFE\x74\xB7\x1D";
/// The most that may be worked out and kept for one document (Checker::remembered) - only a hostile file comes near it.
const REMEMBERED: usize = 2_000_000;
const ENTITIES: u64 = 1_000_000;
const NOT_LOOKED_UP: &str = "the objects named (styles, stories, colors) were not looked up, as not all of the file could be read";

/// What ends the whole check.
enum Stop {
    /// Nothing can be said of the file, and why.
    Refused(String),
    /// What was found until then stands.
    Short(String),
}

/// What a stretch of XML is.
#[derive(Clone, Copy)]
enum Role<'r> {
    /// A document in one file.
    Whole,
    /// An IDML's designmap.xml, which calls for the parts of this package.
    Map(&'r Zip<'r>),
    /// A part, with the name of the element that called for it.
    Part(&'r str),
}

struct Document<'s> {
    checker: Checker<'s>,
    refs: Refs,
    open: Vec<Open>,
    /// Its root was read.
    begun: bool,
    /// All of it was read.
    whole: bool,
}

pub struct Check<'s> {
    schema: &'s Schema,
    limits: &'s Limits,
    started: Instant,
    options: ParseOptions,
    left: usize,
    elements: usize,
    parts: Vec<String>,
    lines: Lines,
    harmless: Lines,
    /// What could not be read, and why.
    unread: Vec<String>,
    newer: Option<String>,
    /// Said only before a line that may come of it.
    older: Option<String>,
    of_its_age: bool,
    looked_up: bool,
    /// The files designmap.xml calls for.
    called: HashSet<String>,
}

/// "21.5" as two numbers.
fn version(text: &str) -> Option<(u32, u32)> {
    let (major, minor) = text.split_once('.')?;
    Some((major.parse().ok()?, minor.parse().ok()?))
}

/// A src as InDesign follows it: /, ./, // and ../ as in any path - but \ and %20 are what they are.
fn path(src: &str) -> String {
    let mut steps: Vec<&str> = Vec::new();
    for step in src.split('/') {
        match step {
            "" | "." => {}
            ".." => drop(steps.pop()),
            step => steps.push(step),
        }
    }
    steps.join("/")
}

fn begins_as_xml(file: &[u8]) -> bool {
    let text = [&b"\xEF\xBB\xBF"[..], b"\xFF\xFE", b"\xFE\xFF"].iter().find_map(|mark| file.strip_prefix(*mark)).unwrap_or(file);
    text.iter().find(|b| !matches!(b, 0 | b' ' | b'\t' | b'\r' | b'\n')) == Some(&b'<')
}

/// Why a document with this root is not one the schema is of.
fn wrong_root(name: &OwnedName) -> Option<String> {
    Some(match name.local.as_str() {
        "Document" if name.uri.is_empty() => return None,
        root @ ("SnippetRoot" | "AssignmentRoot") => {
            format!("this is InDesign CS3's form (its root is {root}), which has no schema - written again by InDesign, it can be checked")
        }
        "docu" => "this is an old INX (its root is docu), which has no schema - written again by InDesign as an IDML, it can be checked".into(),
        part if name.uri == PACKAGING => format!("this is one part of an IDML (its root is idPkg:{part}) - the whole IDML is what can be checked"),
        other => format!("this is not a file of InDesign's - its root is {}, not Document", words::short(other)),
    })
}

impl<'s> Check<'s> {
    pub fn new(schema: &'s Schema, limits: &'s Limits) -> Self {
        let started = Instant::now();
        let time = limits.time;
        let options = ParseOptions {
            element_lines: true,
            max_entity_expansion: ENTITIES,
            stop: Some(Arc::new(move || started.elapsed() > time)),
            ..ParseOptions::default()
        };
        Self {
            schema,
            limits,
            started,
            options,
            left: limits.unpacked,
            elements: 0,
            parts: Vec::new(),
            lines: Lines::new(limits.lines),
            harmless: Lines::new(limits.lines),
            unread: Vec::new(),
            newer: None,
            older: None,
            of_its_age: false,
            looked_up: true,
            called: HashSet::new(),
        }
    }

    pub fn run(mut self, file: &[u8]) -> Report {
        let mut first = Vec::new();
        match self.file(file) {
            Ok(()) => {}
            Err(Stop::Refused(why)) => return Report { lines: vec![format!("not checked: {why}")], harmless: Vec::new() },
            Err(Stop::Short(why)) => {
                self.looked_up = false;
                first.push(format!("not checked to the end: {why}"));
            }
        }
        let more = self.unread.len().saturating_sub(self.limits.lines);
        first.extend(self.unread.iter().take(self.limits.lines).map(|why| format!("not checked to the end: {why}")));
        if more > 0 {
            first.push(format!("and {more} more parts not checked to the end"));
        }
        let lines = self.lines.finish(&self.parts, "more");
        first.extend(self.newer.map(|newer| if lines.is_empty() { newer } else { format!("{newer}: what follows may be what only the newer one knows") }));
        first.extend(self.older.filter(|_| self.of_its_age));
        first.extend(lines);
        if !self.looked_up {
            first.push(NOT_LOOKED_UP.into());
        }
        Report { lines: first, harmless: self.harmless.finish(&self.parts, "more harmless") }
    }

    fn file(&mut self, file: &[u8]) -> Result<(), Stop> {
        if file.is_empty() {
            Err(Stop::Refused("the file is empty".into()))
        } else if file.starts_with(b"PK") {
            self.package(file)
        } else if begins_as_xml(file) {
            self.parts.push(String::new());
            self.document(file, Role::Whole, true)
        } else if file.starts_with(INDESIGN) {
            Err(Stop::Refused("this is an InDesign document, template, book or library, which is not XML - export the document as an IDML, and check that".into()))
        } else {
            Err(Stop::Refused("this is neither a ZIP file (IDML, ICAP) nor XML (IDMS, ICML, ICMA)".into()))
        }
    }

    fn package(&mut self, file: &[u8]) -> Result<(), Stop> {
        let zip = Zip::open(file).map_err(Stop::Refused)?;
        let incopy = |name: &str| name.rsplit_once('.').is_some_and(|(_, end)| ["icma", "icml", "icmt"].iter().any(|e| end.eq_ignore_ascii_case(e)));
        let map = zip.find("designmap.xml");
        if map.is_none() && !zip.entries.iter().any(|e| e.name.to_ascii_lowercase().ends_with(".icma")) {
            return Err(Stop::Refused(match zip.entries.iter().find(|e| e.path().ends_with("/designmap.xml")) {
                Some(e) => format!("designmap.xml is in a folder of the ZIP file ({}), and must be at its top", words::short(&e.name)),
                None => "this ZIP file has neither a designmap.xml (an IDML) nor an .icma (an InCopy package)".into(),
            }));
        }
        self.mimetype(&zip, map.is_some())?;
        for name in &zip.twice {
            let part = self.part(name);
            self.lines.add(Place { part, line: 0 }, format!("twice\0{name}"), "is in the package twice".into(), 1);
        }
        for entry in zip.entries.iter().filter(|e| e.name.contains('\\')) {
            let part = self.part(&entry.name);
            self.lines.add(Place { part, line: 0 }, "backslash".into(), "has \\ in its name in the package, where / must stand".into(), 1);
        }
        if let Some(map) = map {
            let text = self.read(&zip, map)?.map_err(|why| Stop::Refused(format!("designmap.xml - {why}")))?;
            self.parts.push(map.name.clone());
            self.document(&text, Role::Map(&zip), false)?;
            self.uncalled(&zip);
            return Ok(());
        }
        for entry in zip.entries.iter().filter(|e| incopy(&e.name)) {
            let name = words::short(&entry.name);
            let done = match self.read(&zip, entry)? {
                Ok(text) => {
                    self.parts.push(entry.name.clone());
                    self.document(&text, Role::Whole, true)
                }
                Err(why) => Err(Stop::Refused(why)),
            };
            match done {
                Err(Stop::Refused(why)) => self.unread.push(if why.starts_with(&name) { why } else { format!("{name} - {why}") }),
                other => other?,
            }
        }
        Ok(())
    }

    /// XML the package holds and designmap.xml leaves out. (Of a map that was not read to its end nothing can be said.)
    fn uncalled(&mut self, zip: &Zip) {
        if !self.unread.is_empty() {
            return;
        }
        for entry in &zip.entries {
            let path = entry.path();
            let ours = path.to_ascii_lowercase().ends_with(".xml") && path != "designmap.xml" && !path.starts_with("META-INF/") && !path.starts_with("__MACOSX/");
            if ours && !self.called.contains(path.as_ref()) {
                let part = self.part(&entry.name);
                self.lines.add(Place { part, line: 0 }, "uncalled".into(), "is in the package, and designmap.xml does not call for it".into(), 1);
            }
        }
    }

    /// What the format asks of the entry that says what the package is. (InDesign 21.6.1 opens an IDML with any other in it, and
    /// one with none.)
    fn mimetype(&mut self, zip: &Zip, idml: bool) -> Result<(), Stop> {
        let said = match zip.find("mimetype") {
            None => "is not in the package".into(),
            Some(_) if zip.entries[0].name != "mimetype" => "must be the first file in the package".into(),
            Some(entry) if entry.compressed => "must be in the package without compression".into(),
            Some(entry) => match self.read(zip, entry)? {
                Err(why) => why,
                Ok(text) => {
                    let text = String::from_utf8_lossy(&text);
                    let right = if idml { text.trim_end() == IDML } else { text.starts_with("application/vnd.adobe.") };
                    if right {
                        return Ok(());
                    }
                    format!("says \"{}\", and must say {}", words::short(&text), if idml { IDML } else { "what kind of InCopy package this is" })
                }
            },
        };
        let part = self.part("mimetype");
        let (to, why) = if idml { (&mut self.harmless, "InDesign does not look at it, though another program may") } else { (&mut self.lines, "") };
        to.add_harmless(Place { part, line: 0 }, "mimetype".into(), said, 1, why);
        Ok(())
    }

    fn part(&mut self, name: &str) -> usize {
        self.parts.push(name.to_string());
        self.parts.len() - 1
    }

    /// An entry's data, or why it could not be had.
    fn read(&mut self, zip: &Zip, entry: &Entry) -> Result<Result<Vec<u8>, String>, Stop> {
        match zip.read(entry, &mut self.left) {
            Ok(data) => Ok(Ok(data)),
            Err(Unread::Damaged(why)) => Ok(Err(why)),
            Err(Unread::TooMuch) => Err(Stop::Refused(format!("the file unpacks to more than {} MB", self.limits.unpacked >> 20))),
        }
    }

    /// One document, from the part last named on.
    fn document(&mut self, text: &[u8], role: Role, placed: bool) -> Result<(), Stop> {
        let mut doc = Document { checker: Checker::new(self.schema), refs: Refs::default(), open: Vec::new(), begun: false, whole: true };
        self.walk(&mut doc, text, self.parts.len() - 1, role)?;
        if !doc.whole || doc.refs.too_many() {
            self.looked_up = false;
            return Ok(());
        }
        for found in doc.refs.finish(&self.parts, placed) {
            let to = if found.harmless.is_empty() { &mut self.lines } else { &mut self.harmless };
            to.add_harmless(found.place, found.key, found.text, found.times, found.harmless);
        }
        Ok(())
    }

    fn walk(&mut self, doc: &mut Document<'s>, text: &[u8], part: usize, role: Role) -> Result<(), Stop> {
        let options = self.options.clone();
        // Whether each element open in this part was given to the checker: a part's own root is not, nor what calls for one.
        let mut given: Vec<bool> = Vec::new();
        let mut gathered = String::new();
        let mut line = 1;
        let mut aids: Vec<String> = Vec::new();
        let mut start: Option<(OwnedName, Vec<(OwnedName, String)>)> = None;
        let mut xml = match XmlPull::from_reader(text, &options) {
            Ok(xml) => xml,
            Err(error) => return self.broken(doc, part, &error, 0),
        };
        loop {
            let event = match xml.next_event() {
                Ok(Some(event)) => event,
                Ok(None) => return Ok(()),
                Err(error) => return self.broken(doc, part, &error, given.iter().filter(|g| **g).count()),
            };
            match event {
                XmlEvent::ElementLine(n) => line = n,
                XmlEvent::StartElement { name, .. } => {
                    self.text(doc, &mut gathered, false);
                    start = Some((name, Vec::new()));
                }
                XmlEvent::Attribute { name, value, .. } => {
                    if let Some((_, attributes)) = &mut start {
                        attributes.push((name, value));
                    }
                }
                XmlEvent::EndStartTag => {
                    let Some((name, attributes)) = start.take() else { continue };
                    if doc.open.len() >= self.limits.depth {
                        return Err(Stop::Refused(format!("its elements stand in one another more than {} deep", self.limits.depth)));
                    }
                    let at = Place { part, line };
                    let mut pass = false;
                    if given.is_empty() {
                        match role {
                            Role::Part(wanted) => pass = self.part_root(&name, wanted, at),
                            _ => {
                                if let Some(why) = wrong_root(&name) {
                                    return Err(Stop::Refused(why));
                                }
                                for (n, text) in head::faults(text, &aids, matches!(role, Role::Map(_)), self.here()).into_iter().enumerate() {
                                    self.lines.add(Place { part, line: 1 }, format!("head\0{part}\0{n}"), text, 1);
                                }
                            }
                        }
                    } else if let (Role::Map(zip), PACKAGING, 1) = (role, name.uri.as_str(), given.len()) {
                        pass = true;
                        self.call(doc, zip, &name.local, &attributes, at)?;
                    }
                    given.push(!pass);
                    if !pass {
                        self.start(doc, at, name, &attributes)?;
                    }
                }
                XmlEvent::EndElement => {
                    if given.pop() == Some(true) {
                        self.text(doc, &mut gathered, true);
                        let faults = doc.checker.end();
                        self.faults(doc, faults);
                        doc.open.pop();
                    }
                    gathered.clear();
                }
                XmlEvent::ProcessingInstruction { target, data } if target == "aid" && given.is_empty() => aids.push(data),
                XmlEvent::Characters(text) | XmlEvent::ElementContentWhitespace(text) | XmlEvent::CharactersUnescaped(text) => gathered.push_str(&text),
                _ => {}
            }
        }
    }

    /// The root of a part called for: whether it is only the part's wrapping, and not an element of the document.
    fn part_root(&mut self, name: &OwnedName, wanted: &str, at: Place) -> bool {
        let wrapping = name.uri == PACKAGING;
        if !(wrapping && name.local == wanted) {
            let (is, more) = if wrapping { (format!("idPkg:{}", name.local), "") } else { (name.local.clone(), ", with this in it") };
            self.lines.add(at, format!("root\0{is}\0{wanted}"), format!("{} - designmap.xml calls for idPkg:{wanted} here{more}", words::short(&is)), 1);
        }
        wrapping
    }

    /// designmap.xml calls for a part: it is walked here.
    fn call(&mut self, doc: &mut Document<'s>, zip: &Zip, kind: &str, attributes: &[(OwnedName, String)], at: Place) -> Result<(), Stop> {
        let Some((_, name)) = attributes.iter().find(|(name, _)| name.local == "src") else {
            self.lines.add(at, format!("src\0{kind}"), format!("idPkg:{} - has no src, which it must have", words::short(kind)), 1);
            return Ok(());
        };
        let path = path(name);
        let entry = zip.find(&path);
        self.called.insert(path);
        let Some(entry) = entry else {
            doc.whole = false;
            let text = format!("idPkg:{} - names the file {}, which is not in the package", words::short(kind), words::short(name));
            self.lines.add(at, format!("part\0{name}"), text, 1);
            return Ok(());
        };
        match self.read(zip, entry)? {
            Ok(text) => {
                let part = self.part(name);
                self.walk(doc, &text, part, Role::Part(kind))
            }
            Err(why) => {
                doc.whole = false;
                self.unread.push(format!("{} - {why}", words::short(name)));
                Ok(())
            }
        }
    }

    fn start(&mut self, doc: &mut Document<'s>, at: Place, name: OwnedName, attributes: &[(OwnedName, String)]) -> Result<(), Stop> {
        self.elements += 1;
        if self.elements.is_multiple_of(256) {
            if self.started.elapsed() > self.limits.time {
                return Err(self.out_of_time());
            }
            if doc.checker.remembered() > REMEMBERED {
                return Err(Stop::Short("its elements are of too many different kinds".into()));
            }
        }
        let given: Vec<(Name, &str)> = attributes.iter().map(|(n, value)| (Name { uri: &n.uri, local: &n.local }, value.as_str())).collect();
        let mut plain: Vec<(&str, &str)> = attributes.iter().filter(|(n, _)| n.uri.is_empty()).map(|(n, value)| (n.local.as_str(), value.as_str())).collect();
        let value = |wanted: &str| plain.iter().find(|(name, value)| *name == wanted && !value.is_empty()).map(|(_, value)| *value);
        let names = Refs::is_name(&name.local, value("type"));
        let label = value("Name").filter(|name| *name != "$ID/").or(value("Self")).map(str::to_string);
        let faults = doc.checker.start(Name { uri: &name.uri, local: &name.local }, &given);
        // (What an attribute names is nothing to InDesign when it does not know the attribute.)
        plain.retain(|(name, _)| !faults.iter().any(|fault| matches!(fault, Fault::UnknownAttribute { name: unknown } if unknown == name)));
        doc.begun = true;
        doc.open.push(Open { label, name: name.local, at, names });
        self.faults(doc, faults);
        doc.refs.element(&doc.open, at, &plain);
        Ok(())
    }

    /// The text gathered since the last tag; `end`: the element's own end comes after it.
    fn text(&mut self, doc: &mut Document<'s>, gathered: &mut String, end: bool) {
        if gathered.is_empty() {
            return;
        }
        let faults = doc.checker.text(gathered);
        self.faults(doc, faults);
        if end && let Some(top) = doc.open.last().filter(|top| top.names) {
            doc.refs.text(&doc.open, top.at, gathered);
        }
        gathered.clear();
    }

    fn faults(&mut self, doc: &Document, faults: Vec<Fault>) {
        let Some(top) = doc.open.last() else { return };
        for fault in faults {
            if let (1, Fault::AttributeValue { name, value, wanted }) = (doc.open.len(), &fault)
                && name == "DOMVersion"
                && let (Some(file), Some(here)) = (version(value), version(wanted.trim_matches('"')))
            {
                // (Either is read all the same.)
                if file > here {
                    self.newer = Some(format!("the file is of a newer version ({value}) than this InDesign ({}.{})", here.0, here.1));
                } else if file.0 < here.0 {
                    self.older = Some(format!("the file is of an older version ({value}) than this InDesign ({}.{}): what follows may only be what has been renamed or given up since", here.0, here.1));
                }
                continue;
            }
            let (key, text) = words::say(&doc.open, &fault);
            if words::harmless(&doc.open, &fault) {
                self.harmless.add_harmless(top.at, key, text, 1, "InDesign writes this itself");
            } else {
                self.of_its_age |= match &fault {
                    Fault::UnknownElement | Fault::ElementNotHere | Fault::UnknownAttribute { .. } | Fault::AttributeMissing { .. } => true,
                    Fault::AttributeValue { wanted, .. } | Fault::TextValue { wanted, .. } => wanted.contains("one of "),
                    _ => false,
                };
                self.lines.add(top.at, key, text, 1);
            }
        }
    }

    /// The version of the InDesign that wrote the schema: the one DOMVersion it gives.
    fn here(&self) -> Option<(u32, u32)> {
        let name = |local| Name { uri: "", local };
        Checker::new(self.schema).start(name("Document"), &[(name("DOMVersion"), "")]).into_iter().find_map(|fault| match fault {
            Fault::AttributeValue { name, wanted, .. } if name == "DOMVersion" => version(wanted.trim_matches('"')),
            _ => None,
        })
    }

    fn out_of_time(&self) -> Stop {
        Stop::Short(format!("{} seconds were not enough", self.limits.time.as_secs()))
    }

    /// The part cannot be read on: said, and its elements still open are ended (`open` of them, without a word).
    fn broken(&mut self, doc: &mut Document<'s>, part: usize, error: &XmlError, open: usize) -> Result<(), Stop> {
        match error.code {
            "KXLM0002" => return Err(self.out_of_time()),
            "XML-LIMIT" => return Err(Stop::Refused(format!("its XML is too large to be read ({})", error.message))),
            _ => {}
        }
        let at = words::place(&self.parts, Place { part, line: error.line });
        let why = if error.message.contains("target 'xml' is reserved") && !doc.begun {
            format!("{at}, column {}: <?xml ... ?> must be the very first thing in the file, and something stands before it", error.column)
        } else {
            let what = if error.code == "XML-ENC" { "this check cannot read it" } else { "it is not well-formed XML" };
            format!("{at}, column {}: {what} ({})", error.column, error.message)
        };
        if !doc.begun {
            return Err(Stop::Refused(why));
        }
        for _ in 0..open {
            doc.checker.end();
            doc.open.pop();
        }
        doc.whole = false;
        self.unread.push(why);
        Ok(())
    }
}
