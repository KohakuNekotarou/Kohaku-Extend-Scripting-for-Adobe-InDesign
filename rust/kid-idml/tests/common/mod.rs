//! A small schema in IDML's manner, and ZIP files made in memory.
#![allow(dead_code)]

use kid_idml::{Limits, Report, check};
use kid_rng::{Schema, read};

pub const SCHEMA: &str = r#"
start = Document
Document = element Document {
  attribute DOMVersion { "21.5" }, attribute Self { xsd:string }, attribute StoryList { list { xsd:string* } }?, attribute ActiveLayer { xsd:string }?,
  ( Color*, NumberingList*, ParagraphStyle*, Layer*, Spread*, Story*, XMLElement* )
}
Color = element Color { attribute Self { xsd:string }, attribute Name { xsd:string }?, attribute BaseColor { xsd:string }? }
NumberingList = element NumberingList { attribute Self { xsd:string } }
Layer = element Layer { attribute Self { xsd:string } }
ParagraphStyle = element ParagraphStyle {
  attribute Self { xsd:string }, attribute Name { xsd:string }?, attribute PointSize { xsd:double }?, attribute NextStyle { xsd:string }?,
  attribute Justification { "LeftAlign" | "CenterAlign" | "RightAlign" }?,
  element Properties { element BasedOn { (attribute type { string "object" }, xsd:string) | (attribute type { string "string" }, xsd:string) }?, element Leading { attribute type { string "unit" }, xsd:double }? }?
}
Spread = element Spread { attribute Self { xsd:string }, TextFrame* }
TextFrame = element TextFrame {
  attribute Self { xsd:string }, attribute ParentStory { xsd:string }?, attribute FillColor { xsd:string }?, attribute PreviousTextFrame { xsd:string }?, attribute NextTextFrame { xsd:string }?,
  attribute ItemTransform { list { xsd:double, xsd:double } }?
}
Story = element Story { attribute Self { xsd:string }, attribute Destination { xsd:string }?, (ParagraphStyleRange | EndnoteRange)* }
ParagraphStyleRange = element ParagraphStyleRange { attribute AppliedParagraphStyle { xsd:string }?, CharacterStyleRange* }
CharacterStyleRange = element CharacterStyleRange { (element Content { text } | element Br { empty })* }
EndnoteRange = element EndnoteRange { attribute Self { xsd:string }, CharacterStyleRange* }
Endnote = element Endnote { empty }
XMLElement = element XMLElement { attribute Self { xsd:string } }
"#;

pub fn schema() -> Schema {
    read(SCHEMA, &|_| None).unwrap()
}

pub fn run(file: &[u8]) -> Report {
    check(file, &schema(), &Limits::default())
}

pub fn lines(file: &[u8]) -> Vec<String> {
    run(file).lines
}

/// A whole document in one file, as a snippet or an ICML is.
pub fn single(inside: &str) -> Vec<u8> {
    format!("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n{AID}{KIND}\n<Document DOMVersion=\"21.5\" Self=\"d\">\n{inside}\n</Document>").into_bytes()
}

/// The first lines InDesign asks a snippet for.
pub const AID: &str = r#"<?aid style="50" type="snippet" readerVersion="6.0" featureSet="257" ?>"#;
pub const KIND: &str = r#"<?aid SnippetType="PageItem"?>"#;
/// And a designmap.xml.
pub const MAP_AID: &str = r#"<?aid style="50" type="document" readerVersion="6.0" featureSet="257" ?>"#;

pub const MIME: &str = "application/vnd.adobe.indesign-idml-package";
pub const NS: &str = "xmlns:idPkg=\"http://ns.adobe.com/AdobeInDesign/idml/1.0/packaging\"";

pub fn designmap(inside: &str) -> String {
    format!("<?xml version=\"1.0\" encoding=\"UTF-8\"?>{MAP_AID}\n<Document {NS} DOMVersion=\"21.5\" Self=\"d\">\n{inside}\n</Document>")
}

pub fn part(kind: &str, inside: &str) -> String {
    format!("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<idPkg:{kind} {NS} DOMVersion=\"21.5\">\n{inside}\n</idPkg:{kind}>")
}

#[derive(Clone)]
pub struct Entry {
    pub name: String,
    pub method: u16,
    pub data: Vec<u8>,
    pub crc: u32,
    pub size: u32,
}

pub fn crc32(data: &[u8]) -> u32 {
    let mut crc = !0u32;
    for byte in data {
        crc ^= u32::from(*byte);
        for _ in 0..8 {
            crc = (crc >> 1) ^ (0xEDB8_8320 & (crc & 1).wrapping_neg());
        }
    }
    !crc
}

pub fn stored(name: &str, data: &[u8]) -> Entry {
    Entry { name: name.into(), method: 0, data: data.to_vec(), crc: crc32(data), size: data.len() as u32 }
}

/// Method 8, in blocks that are not compressed.
pub fn deflated(name: &str, data: &[u8]) -> Entry {
    let mut out = Vec::new();
    let mut chunks = data.chunks(65535).peekable();
    while let Some(chunk) = chunks.next() {
        out.push(u8::from(chunks.peek().is_none()));
        out.extend((chunk.len() as u16).to_le_bytes());
        out.extend((!(chunk.len() as u16)).to_le_bytes());
        out.extend(chunk);
    }
    Entry { name: name.into(), method: 8, data: out, crc: crc32(data), size: data.len() as u32 }
}

/// Method 8: one space, and then 258 more of it for every match.
pub fn swelling(name: &str, matches: usize) -> Entry {
    let mut bits: Vec<bool> = vec![true, true, false];
    let mut code = |value: u32, length: u32| bits.extend((0..length).rev().map(|n| value >> n & 1 == 1));
    code(0x30 + 0x20, 8);
    for _ in 0..matches {
        code(0b1100_0101, 8);
        code(0, 5);
    }
    code(0, 7);
    let data = bits.chunks(8).map(|byte| byte.iter().enumerate().fold(0, |sum, (n, bit)| sum | u8::from(*bit) << n)).collect();
    Entry { name: name.into(), method: 8, data, crc: 0, size: 100 }
}

pub fn zip(entries: &[Entry]) -> Vec<u8> {
    let mut out: Vec<u8> = Vec::new();
    let mut directory: Vec<u8> = Vec::new();
    for e in entries {
        let at = out.len() as u32;
        let mut common: Vec<u8> = Vec::new();
        for n in [20u16, 0, e.method, 0, 0] {
            common.extend(n.to_le_bytes());
        }
        for n in [e.crc, e.data.len() as u32, e.size] {
            common.extend(n.to_le_bytes());
        }
        common.extend((e.name.len() as u16).to_le_bytes());
        common.extend(0u16.to_le_bytes());
        out.extend(b"PK\x03\x04");
        out.extend(&common);
        out.extend(e.name.as_bytes());
        out.extend(&e.data);
        directory.extend(b"PK\x01\x02\x14\x00");
        directory.extend(&common);
        directory.extend([0u8; 10]);
        directory.extend(at.to_le_bytes());
        directory.extend(e.name.as_bytes());
    }
    let at = out.len() as u32;
    out.extend(&directory);
    out.extend(b"PK\x05\x06\0\0\0\0");
    out.extend((entries.len() as u16).to_le_bytes());
    out.extend((entries.len() as u16).to_le_bytes());
    out.extend((directory.len() as u32).to_le_bytes());
    out.extend(at.to_le_bytes());
    out.extend(0u16.to_le_bytes());
    out
}

/// An IDML of these parts, the first of them designmap.xml's text.
pub fn idml(map: &str, parts: &[(&str, String)]) -> Vec<u8> {
    let mut entries = vec![stored("mimetype", MIME.as_bytes()), deflated("designmap.xml", map.as_bytes())];
    entries.extend(parts.iter().map(|(name, text)| deflated(name, text.as_bytes())));
    zip(&entries)
}
