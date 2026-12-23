//! The first lines of a file. InDesign looks at them before it reads anything, and what it asks of them is in no schema. Each
//! of these was measured with InDesign 21.6.1, one thing changed at a time in files it reads.

use crate::words::short;

const NOT_READ: &str = "InDesign does not read the file";
/// Without a kind it knows, InDesign reads through nothing: placing the file by hand or by script ends it.
const ENDS: &str = "InDesign ends unexpectedly (crashes) when the file is placed";
const KINDS: [&str; 8] =
    ["ApplicationPreferences", "AutoCorrect", "DocumentElement", "DocumentResource", "InCopyInterchange", "PageItem", "PreflightProfile", "XMLElement"];

/// name="value" again and again: what an <?aid ... ?> holds. (InDesign takes double quotes only.)
fn values(mut data: &str) -> Vec<(&str, &str)> {
    let mut out = Vec::new();
    while let Some((name, rest)) = data.split_once('=') {
        let Some((value, rest)) = rest.trim_start().strip_prefix('"').and_then(|rest| rest.split_once('"')) else { break };
        out.push((name.trim(), value));
        data = rest;
    }
    out
}

/// The first two numbers of "6.0" or "6.0.1".
fn version(text: &str) -> Option<(u32, u32)> {
    let mut numbers = text.split('.');
    Some((numbers.next()?.parse().ok()?, numbers.next()?.parse().ok()?))
}

/// What is wrong with the first lines. `aids`: what each <?aid ... ?> before the root holds; `map`: it is a package's
/// designmap.xml; `here`: the version of this InDesign.
pub fn faults(file: &[u8], aids: &[String], map: bool, here: Option<(u32, u32)>) -> Vec<String> {
    let mut out = Vec::new();
    if file.starts_with(b"\xEF\xBB\xBF") {
        out.push(format!("begins with a byte order mark (BOM) - {NOT_READ}"));
    } else if file.starts_with(b"\xFF\xFE") || file.starts_with(b"\xFE\xFF") {
        out.push(format!("is in UTF-16, and must be in UTF-8 - {NOT_READ}"));
    } else if !file.starts_with(b"<?xml") {
        out.push(format!("does not begin with <?xml version=\"1.0\" encoding=\"UTF-8\"?> - {NOT_READ}"));
    }
    let mut kind = if map { "document" } else { "snippet" };
    let first = aids.iter().position(|aid| values(aid).iter().any(|(name, _)| ["style", "type", "readerVersion", "featureSet"].contains(name)));
    let Some(first) = first else {
        if aids.iter().any(|aid| aid.contains("='")) {
            out.push(format!("its <?aid ... ?> has its values in single quotes, and must have them in double ones - {NOT_READ}"));
            return out;
        }
        out.push(format!("has no <?aid style=\"50\" type=\"{kind}\" readerVersion=\"6.0\" featureSet=\"257\"?> before its first element - {NOT_READ}"));
        return out;
    };
    let given = values(&aids[first]);
    let value = |wanted: &str| given.iter().find(|(name, _)| *name == wanted).map(|(_, value)| *value);
    if !map && value("type") == Some("assignment") {
        kind = "assignment";
    }
    for (name, written) in [("style", "50"), ("type", kind), ("readerVersion", "6.0"), ("featureSet", "257")] {
        let Some(value) = value(name) else {
            out.push(format!("its <?aid ... ?> has no {name} (InDesign writes \"{written}\") - {NOT_READ}"));
            continue;
        };
        let wrong = match name {
            "readerVersion" => match (version(value), here) {
                (None, _) => format!("and must have a version like \"{written}\""),
                (Some(asked), Some(here)) if asked > here => format!("which asks for a newer InDesign than this one ({}.{})", here.0, here.1),
                _ => continue,
            },
            "featureSet" if value.parse::<u32>().is_ok_and(|n| n > 0) => continue,
            "featureSet" => format!("and must have a number like \"{written}\""),
            _ if value == written => continue,
            _ => format!("and must have \"{written}\""),
        };
        out.push(format!("its <?aid ... ?> has {name}=\"{}\", {wrong} - {NOT_READ}", short(value)));
    }
    if kind == "snippet" {
        let kinds: Vec<&str> = aids[first + 1..].iter().flat_map(|aid| values(aid)).filter(|(name, _)| *name == "SnippetType").map(|(_, value)| value).collect();
        match kinds.first() {
            None => out.push(format!("has no <?aid SnippetType=\"PageItem\"?> (or \"InCopyInterchange\") on its own after the first <?aid ... ?> - {ENDS}")),
            Some(kind) if !KINDS.contains(kind) => {
                out.push(format!("has SnippetType=\"{}\", which is no kind of snippet InDesign has (PageItem, InCopyInterchange) - {ENDS}", short(kind)));
            }
            _ => {}
        }
    }
    out
}
