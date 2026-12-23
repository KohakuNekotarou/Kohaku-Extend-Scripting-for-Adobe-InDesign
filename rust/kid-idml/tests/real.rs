//! What InDesign wrote has no fault; and one thing broken in it is the one line of the answer.
//!
//! Only where the files are: KES_IDML_SCHEMA is a folder app.generateIDMLSchema(folder, false) wrote, KES_IDML_CORPUS one with
//! files the same InDesign wrote (all of it is looked through), and in it the folder broken-idml that mutate.py makes.

use kid_idml::{Limits, Report, check};
use kid_rng::{Schema, read};
use std::path::{Path, PathBuf};

fn given() -> Option<(Schema, PathBuf)> {
    let schema = PathBuf::from(std::env::var_os("KES_IDML_SCHEMA")?);
    let text = |name: &str| std::fs::read_to_string(schema.join(name)).ok();
    let read = read(&text("IDMarkupLanguage.rnc")?, &|name| text(name)).unwrap();
    Some((read, PathBuf::from(std::env::var_os("KES_IDML_CORPUS")?)))
}

fn run(schema: &Schema, path: &Path) -> Report {
    check(&std::fs::read(path).unwrap(), schema, &Limits::default())
}

#[test]
fn what_indesign_wrote_has_no_fault() {
    let Some((schema, corpus)) = given() else { return };
    let mut seen = 0;
    for folder in [corpus.clone(), corpus.join("content")] {
        for file in std::fs::read_dir(folder).unwrap() {
            let path = file.unwrap().path();
            let end = path.extension().and_then(|e| e.to_str()).unwrap_or("");
            if ["idml", "idms", "icml", "icma", "icap"].contains(&end) {
                assert_eq!(run(&schema, &path).lines, [""; 0], "{}", path.display());
                seen += 1;
            }
        }
    }
    assert!(seen > 5, "{seen}");
}

#[test]
fn one_thing_broken_is_one_line() {
    let Some((schema, corpus)) = given() else { return };
    for (file, said) in [
        ("00-same", None),
        ("01-number-not-a-number", Some("PointSize=\"abc\" is not a number")),
        ("02-attribute-misspelt", Some("InDesign's schema gives it no attribute PointSiz")),
        ("03-enum-unknown", Some("Justification=\"Middle\" is not one of ")),
        // The schema gives a tint no bounds: this one is not found, and nothing here says it is.
        ("04-tint-out-of-range", None),
        ("05-self-missing", Some("has no Self, which it must have")),
        ("06-unknown-element", Some("Contents of ")),
        ("07-parentstory-dangling", Some("ParentStory names \"u99999\", which is not in this file")),
        ("08-style-dangling", Some("AppliedParagraphStyle names \"ParagraphStyle/Nowhere\", which is not in this file")),
        ("09-text-in-paragraph-range", Some("may not have text straight in it (\"loose text\")")),
        ("10-boolean-yes", Some("Visible=\"yes\" is not true or false")),
        ("11-matrix-five-numbers", Some("is not 6 numbers")),
        ("12-frame-inside-content", Some("TextFrame \"x1\" - may not stand in Content here")),
    ] {
        let lines = run(&schema, &corpus.join("broken-idml").join(format!("{file}.idml"))).lines;
        match said {
            None => assert_eq!(lines, [""; 0], "{file}"),
            Some(said) => assert!(lines.len() == 1 && lines[0].contains(said), "{file}: {lines:?}"),
        }
    }
}
