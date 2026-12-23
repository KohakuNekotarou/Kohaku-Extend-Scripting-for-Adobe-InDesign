//! The objects a document names: whether each is in the file, whether a Self is given twice, and whether text frames that
//! follow one another say so of each other. A schema cannot say any of it: to it, a name is a string.
//!
//! WHICH ATTRIBUTES NAME AN OBJECT was measured, not guessed: in 44 IDML files InDesign wrote, an attribute of these names
//! never held anything but the Self of an element of the same file, "n" (none) or nothing.

use crate::words::{Open, Place, object, place, short};
use std::collections::{HashMap, HashSet};

const ATTRIBUTES: [&str; 92] = [
    "ActiveLayer", "AnchoredObjectStyle", "AnchoredParagraphStyle", "AppliedAlternateLayout", "AppliedCellStyle", "AppliedCharacterStyle",
    "AppliedConditions", "AppliedDocumentUser", "AppliedFormat", "AppliedGraphicObjectStyle", "AppliedGridObjectStyle", "AppliedMaster",
    "AppliedNamedGrid", "AppliedObjectStyle", "AppliedParagraphStyle", "AppliedTOCStyle", "AppliedTableStyle", "AppliedTextObjectStyle",
    "AppliedTrapPreset", "AssociatedTextVariable", "BaseColor", "BeforeGroupingLayerReference", "BodyRegionCellStyle",
    "BottomBorderStrokeColor", "BottomBorderStrokeGapColor", "BottomBorderStrokeType", "ColumnRuleStrokeColor", "ColumnRuleStrokeType",
    "Condition", "CrossReferenceStyle", "CrossReferenceTopicStyle", "Destination", "DestinationPage", "EndColumnFillColor",
    "EndColumnLineStyle", "EndColumnStrokeColor", "EndColumnStrokeGapColor", "EndRowFillColor", "EndRowStrokeColor",
    "EndRowStrokeGapColor", "EndRowStrokeType", "EndnoteMarkerStyle", "EndnoteTextRange", "EndnoteTextStyle", "EndnoteTitleStyle",
    "FillColor", "FootnoteMarkerStyle", "FootnoteTextStyle", "GapColor", "ItemLayer", "ItemRef", "LeftBorderStrokeColor",
    "LeftBorderStrokeGapColor", "LeftBorderStrokeType", "Level1Style", "Level2Style", "Level3Style", "Level4Style", "MarkupTag",
    "NextStyle", "NextTextFrame", "PageNumberStyle", "PageStart", "ParentStory", "PreviousTextFrame", "ReferencedTopic",
    "RightBorderStrokeColor", "RightBorderStrokeGapColor", "RightBorderStrokeType", "SectionHeadingStyle", "SourceEndnote",
    "StartColumnFillColor", "StartColumnStrokeColor", "StartColumnStrokeGapColor", "StartColumnStrokeType", "StartRowFillColor",
    "StartRowStrokeColor", "StartRowStrokeGapColor", "StartRowStrokeType", "StopColor", "Story", "StoryList", "StrokeColor", "StrokeType",
    "SwatchColorGroupReference", "SwatchItemRef", "TabOrder", "TitleStyle", "TopBorderStrokeColor", "TopBorderStrokeGapColor",
    "TopBorderStrokeType", "XMLContent",
];

/// Elements whose text names an object, when their type is "object".
const ELEMENTS: [&str; 24] = [
    "AppliedCharacterStyle", "AppliedNumberingList", "BasedOn", "BulletsCharacterStyle", "ContinuingRuleColor", "ContinuingRuleGapColor",
    "ContinuingRuleType", "Destination", "NumberingCharacterStyle", "ParagraphBorderColor", "ParagraphBorderGapColor",
    "ParagraphBorderType", "ParagraphShadingColor", "RuleAboveGapColor", "RuleAboveType", "RuleBelowGapColor", "RuleBelowType",
    "RuleColor", "RuleGapColor", "RuleType", "StrikeThroughGapColor", "StrikeThroughType", "UnderlineGapColor", "UnderlineType",
];

/// What InDesign itself leaves leading nowhere when it writes a part of a document.
const LEFT_OUT_OF_A_PART: [&str; 4] = ["AppliedAlternateLayout", "Destination", "Source", "Story"];

/// What a name that leads to nothing becomes: InDesign takes the document's own first style, and so these. (It looks for no other
/// name in the document, not for one every document has, nor when a snippet is placed: a frame's Color/Black becomes no colour.)
const TAKEN_ANYWAY: [&str; 4] =
    ["CharacterStyle/$ID/[No character style]", "ObjectStyle/$ID/[None]", "ParagraphStyle/$ID/NormalParagraphStyle", "StrokeStyle/$ID/Solid"];
/// Whose colour becomes none.
const SHAPES: [&str; 4] = ["Oval", "Polygon", "Rectangle", "TextFrame"];

/// The most names kept; past it nothing is said of any.
const KEPT: usize = 3_000_000;

struct Named {
    place: Place,
    object: String,
    /// The attribute; "" - the element's own text.
    attribute: &'static str,
    element: String,
    value: String,
    times: usize,
}

struct Frame {
    own: String,
    place: Place,
    object: String,
    previous: String,
    next: String,
}

struct Twice {
    place: Place,
    object: String,
    element: String,
    own: String,
    first: Place,
}

#[derive(Default)]
pub struct Refs {
    selves: HashMap<String, Place>,
    named: Vec<Named>,
    by_name: HashMap<(&'static str, String, String), usize>,
    frames: Vec<Frame>,
    twice: Vec<Twice>,
}

/// One thing found; `harmless` says why it is no fault, and is empty for one that is.
pub struct Found {
    pub place: Place,
    pub key: String,
    pub text: String,
    pub times: usize,
    pub harmless: &'static str,
}

fn none(name: &str) -> bool {
    name.is_empty() || name == "n"
}

impl Refs {
    /// An element with its attributes (local names); `open` ends with it.
    pub fn element(&mut self, open: &[Open], at: Place, attributes: &[(&str, &str)]) {
        let Some(top) = open.last() else { return };
        let (mut own, mut previous, mut next) = ("", "", "");
        for &(name, value) in attributes {
            match name {
                "Self" => own = value,
                "PreviousTextFrame" => previous = value,
                "NextTextFrame" => next = value,
                _ => {}
            }
            let table = ATTRIBUTES.binary_search(&name).ok().map(|n| ATTRIBUTES[n]);
            if let Some(attribute) = table.or((name == "Source" && top.name == "Hyperlink").then_some("Source")) {
                self.names(open, at, attribute, value);
            }
        }
        if own.is_empty() {
            return;
        }
        if !(none(previous) && none(next)) {
            self.frames.push(Frame { own: own.into(), place: at, object: object(open), previous: previous.into(), next: next.into() });
        }
        if let Some(first) = self.selves.get(own) {
            // (InDesign writes these two with a Self again and again itself.)
            if !matches!(top.name.as_str(), "XMLElement" | "XMLAttribute") {
                self.twice.push(Twice { place: at, object: object(open), element: top.name.clone(), own: own.into(), first: *first });
            }
        } else {
            self.selves.insert(own.into(), at);
        }
    }

    /// Whether the text of an element of this name and type is an object's name.
    pub fn is_name(element: &str, kind: Option<&str>) -> bool {
        kind == Some("object") && ELEMENTS.binary_search(&element).is_ok()
    }

    /// The text of such an element.
    pub fn text(&mut self, open: &[Open], at: Place, text: &str) {
        self.names(open, at, "", text.trim());
    }

    fn names(&mut self, open: &[Open], at: Place, attribute: &'static str, value: &str) {
        let Some(top) = open.last() else { return };
        if none(value) || self.too_many() {
            return;
        }
        let key = (attribute, top.name.clone(), value.to_string());
        if let Some(n) = self.by_name.get(&key) {
            self.named[*n].times += 1;
            return;
        }
        self.by_name.insert(key, self.named.len());
        self.named.push(Named { place: at, object: object(open), attribute, element: top.name.clone(), value: value.into(), times: 1 });
    }

    pub fn too_many(&self) -> bool {
        self.selves.len() + self.named.len() + self.twice.len() > KEPT
    }

    /// The name in a value that no element of the file has. A value is one name, or a list of them with the spaces in them
    /// written %20.
    fn missing<'v>(&self, value: &'v str) -> Option<&'v str> {
        let there = |name: &str| none(name) || self.selves.contains_key(name) || self.selves.contains_key(&name.replace("%20", " "));
        if there(value) {
            return None;
        }
        let mut words = value.split_ascii_whitespace();
        let first = words.clone().find(|word| !there(word))?;
        // (One name with spaces in it, unless some of its words are names themselves.)
        Some(if words.any(there) { first } else { value })
    }

    /// Everything found once the document is read. `placed`: it is a part of a document (a snippet, an ICML).
    pub fn finish(self, parts: &[String], placed: bool) -> Vec<Found> {
        let mut out = Vec::new();
        for one in &self.twice {
            let text = format!("{} - Self=\"{}\" is taken already, at {}", one.object, short(&one.own), place(parts, one.first));
            out.push(Found { place: one.place, key: format!("twice\0{}", one.element), text, times: 1, harmless: "" });
        }
        for one in &self.named {
            let tag = if one.attribute.is_empty() { one.element.as_str() } else { one.attribute };
            if placed && LEFT_OUT_OF_A_PART.contains(&tag) {
                continue;
            }
            let Some(name) = self.missing(&one.value) else { continue };
            let anyway = TAKEN_ANYWAY.contains(&name) || name == "Swatch/None" && SHAPES.contains(&one.element.as_str());
            let subject = if one.attribute.is_empty() { String::new() } else { format!("{} ", one.attribute) };
            let harmless = if anyway { "InDesign takes the same without it" } else { "" };
            let text = format!("{} - {subject}names \"{}\", which is not in this file", one.object, short(name));
            out.push(Found { place: one.place, key: format!("names\0{tag}\0{name}"), text, times: one.times, harmless });
        }
        self.chains(&mut out);
        out
    }

    fn chains(&self, out: &mut Vec<Found>) {
        let by_self: HashMap<&str, &Frame> = self.frames.iter().map(|f| (f.own.as_str(), f)).collect();
        let mut said: HashSet<(&str, &str)> = HashSet::new();
        for f in &self.frames {
            for (to, tag, back) in [(&f.next, "NextTextFrame", "PreviousTextFrame"), (&f.previous, "PreviousTextFrame", "NextTextFrame")] {
                if none(to) || !self.selves.contains_key(to) {
                    continue;
                }
                let answer = by_self.get(to.as_str()).map_or("n", |g| if back == "NextTextFrame" { g.next.as_str() } else { g.previous.as_str() });
                let pair = if tag == "NextTextFrame" { (f.own.as_str(), to.as_str()) } else { (to.as_str(), f.own.as_str()) };
                if answer != f.own && said.insert(pair) {
                    let text = format!("{} - its {tag} is \"{}\", whose {back} is \"{}\"", f.object, short(to), short(if answer.is_empty() { "n" } else { answer }));
                    out.push(Found { place: f.place, key: format!("chain\0{tag}"), text, times: 1, harmless: "" });
                }
            }
        }
    }
}
