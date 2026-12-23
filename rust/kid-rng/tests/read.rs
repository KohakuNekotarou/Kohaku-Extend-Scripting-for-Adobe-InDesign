//! What the reader takes and what it refuses. The refusals matter as much: a form passed over in silence would make a
//! schema that finds nothing wrong.

use kid_rng::{Schema, read};

fn one(text: &str) -> Result<Schema, String> {
    read(text, &|_| None)
}

fn why(text: &str) -> String {
    match one(text) {
        Ok(_) => panic!("read, and it should not have been"),
        Err(why) => why,
    }
}

#[test]
fn reads_every_form_the_schema_uses() {
    let main = r##"# a comment
datatypes xsd = "http://www.w3.org/2001/XMLSchema-datatypes"
namespace x="adobe:ns:meta/"

grammar {
start = A
include "types.rnc"
A = element a {
  attribute one { xsd:string },
  attribute two { xsd:double {minInclusive="0" maxInclusive="100"} }?,
  attribute three { "x" | "y" }?,
  attribute four { list { xsd:double ,xsd:double } }?,
  attribute five { list { xsd:string * } }?,
  attribute six { T }?,
  attribute * { text }*,
  ( ( element b { text }* & element c { xsd:int }? & element x:d { empty }+ ) | element e { () } )
}
}
"##;
    let types = "grammar {\nT = xsd:boolean | xsd:short | xsd:dateTime | string \"s\" | token \"t\"\n}\n";
    let schema = read(main, &|name| (name == "types.rnc").then(|| types.to_string())).unwrap();
    assert_eq!(schema.elements(), 5);
}

#[test]
fn leaked_comment_lines_are_passed_over() {
    // InDesign writes a help text of several lines behind one '#': the lines after the first stand bare in the file.
    let text = "grammar {\nstart = A\n# Metadata\n\nSchema for x:\n|| Key || Required? ||\n| title | yes | The folio's (e.g., \"#42\") |\n\n@example(app.f({ [ 1 ]);)\nA = element a { B }\n# another\nB = text\n}\n";
    assert_eq!(one(text).unwrap().elements(), 1);
}

#[test]
fn a_comment_inside_a_definition_hides_nothing() {
    let text = "grammar {\nstart = element a {\n# about b\n  attribute b { text }\n# about c\n, element c { text } }\n}\n";
    assert_eq!(one(text).unwrap().elements(), 2);
}

#[test]
fn an_unknown_form_is_refused() {
    let minus = why("grammar {\nstart = A\nA = element a { text - \"x\" }\n}\n");
    assert!(minus.contains("line 3") && minus.contains('-'), "{minus}");
    let facet = why("start = element a {\n xsd:string { pattern = \"a\" } }");
    assert!(facet.contains("line 2") && facet.contains("pattern"), "{facet}");
    let kind = why("start = element a { xsd:gYear }");
    assert!(kind.contains("gYear"), "{kind}");
    let prefix = why("start = element q:a { text }");
    assert!(prefix.contains("q"), "{prefix}");
    assert!(why("start = element a { text } }").contains("line 1"));
    assert!(why("start = element a { text, }").contains("line 1"));
    assert!(why("start = element a { text , text | text }").contains("line 1"));
}

#[test]
fn an_undefined_name_is_refused() {
    let gone = why("start = A\nA = element a { Gone }");
    assert!(gone.contains("Gone"), "{gone}");
    assert!(why("A = element a { text }").contains("start"));
    assert!(why("include \"far.rnc\"\nstart = text").contains("far.rnc"));
}

#[test]
fn a_name_defined_twice_is_refused_and_a_combined_one_is_not() {
    assert!(why("start = A\nA = element a { text }\nA = element b { text }").contains("A"));
    assert_eq!(one("start = A\nA = element a { text }\nA |= element b { text }").unwrap().elements(), 2);
}

#[test]
fn a_loop_outside_an_element_is_refused() {
    assert!(why("start = A\nA = A").contains("A"));
    assert!(why("start = A\nA = element a { B }\nB = C?\nC = B | text").contains("B"));
    // Through an element it is only a tree that may be deep.
    assert_eq!(one("start = A\nA = element a { A* }").unwrap().elements(), 1);
}

#[test]
fn nesting_without_end_is_refused() {
    let deep = format!("start = element a {{ {}text{} }}", "(".repeat(5000), ")".repeat(5000));
    assert!(why(&deep).contains("deep"));
}

#[test]
fn a_schema_can_be_kept_and_shared() {
    fn shared<T: Send + Sync + 'static>() {}
    shared::<Schema>();
}

/// The files InDesign itself wrote, when the folder is named: KES_IDML_SCHEMA=<folder>, KES_IDML_SCHEMA_ELEMENTS=<how many>.
#[test]
fn indesign_schema_reads() {
    let Ok(folder) = std::env::var("KES_IDML_SCHEMA") else { return };
    let file = |name: &str| std::fs::read_to_string(std::path::Path::new(&folder).join(name)).ok();
    let schema = read(&file("IDMarkupLanguage.rnc").unwrap(), &file).unwrap();
    println!("elements {}", schema.elements());
    if let Ok(count) = std::env::var("KES_IDML_SCHEMA_ELEMENTS") {
        assert_eq!(schema.elements().to_string(), count);
    }
}
