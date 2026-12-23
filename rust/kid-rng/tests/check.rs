//! One thing wrong gives one fault, and what comes after it, being right, gives none.

use kid_rng::{Checker, Fault, Name, Schema, read};

fn schema(text: &str) -> Schema {
    read(text, &|_| None).unwrap()
}

/// A small document, written as calls: "<a x=1 y=2" begins an element, ">" ends one, anything else is text.
fn faults(schema: &Schema, steps: &[&str]) -> Vec<Fault> {
    let mut check = Checker::new(schema);
    let mut out = Vec::new();
    for step in steps {
        out.extend(if let Some(tag) = step.strip_prefix('<') {
            let mut words = tag.split(' ');
            let name = words.next().unwrap();
            let attributes: Vec<_> = words.map(|w| w.split_once('=').unwrap()).map(|(n, v)| (Name { uri: "", local: n }, v)).collect();
            check.start(Name { uri: "", local: name }, &attributes)
        } else if *step == ">" {
            check.end()
        } else {
            check.text(step)
        });
    }
    out
}

const PLAIN: &str = r#"
start = Doc
Doc = element Doc {
  attribute Self { xsd:string },
  attribute Size { xsd:double }?,
  attribute Tint { xsd:double { minInclusive="0" maxInclusive="100" } }?,
  attribute Count { xsd:int }?,
  attribute On { xsd:boolean }?,
  attribute When { xsd:dateTime }?,
  attribute Side { "Left" | "Right" | "Both" }?,
  attribute Matrix { list { xsd:double, xsd:double, xsd:double } }?,
  attribute Refs { list { xsd:string* } }?,
  ( element Item { attribute Name { xsd:string }?, text }* & element Once { empty }? & Nest* & element Pair { element One { text }, element Two { text } }? )
}
Nest = element Nest { element Leaf { xsd:double }*, Nest* }
"#;

#[test]
fn a_right_document_has_no_fault() {
    let s = schema(PLAIN);
    let right = [
        "<Doc Self=d Size=1.5e3 Tint=100 Count=-3 On=true When=2026-12-23T09:15:16Z Side=Both Refs=", "\n  ", "<Once", ">", "\n", "<Item Name=x", "some text", ">", "<Item", ">", "<Nest", "<Leaf", " 12 ", ">", "<Nest", ">", ">",
        "<Pair", "<One", ">", " ", "<Two", "t", ">", ">", "\n", ">",
    ];
    assert_eq!(faults(&s, &right), []);
}

#[test]
fn an_unknown_element_is_one_fault_and_what_is_in_it_none() {
    let s = schema(PLAIN);
    assert_eq!(faults(&s, &["<Doc Self=d", "<Strange a=1", "text", "<Stranger", ">", ">", "<Item", ">", "<Once", ">", ">"]), [Fault::UnknownElement]);
}

#[test]
fn an_element_out_of_place_is_one_fault_and_its_own_inside_is_checked() {
    let s = schema(PLAIN);
    assert_eq!(faults(&s, &["<Doc Self=d", "<Leaf", "5", ">", "<Item", ">", ">"]), [Fault::ElementNotHere]);
    let inside = faults(&s, &["<Doc Self=d", "<Leaf", "five", ">", ">"]);
    assert_eq!(inside, [Fault::ElementNotHere, Fault::TextValue { text: "five".into(), wanted: "a number".into() }]);
    // Allowed once, there twice.
    assert_eq!(faults(&s, &["<Doc Self=d", "<Once", ">", "<Item", ">", "<Once", ">", ">"]), [Fault::ElementNotHere]);
}

#[test]
fn a_wrong_order_is_not_also_incomplete() {
    let s = schema(PLAIN);
    assert_eq!(faults(&s, &["<Doc Self=d", "<Pair", "<Two", ">", "<One", ">", ">", ">"]), [Fault::ElementNotHere]);
}

#[test]
fn an_unknown_attribute() {
    let s = schema(PLAIN);
    assert_eq!(faults(&s, &["<Doc Self=d Bogus=1 Size=2", "<Item", ">", ">"]), [Fault::UnknownAttribute { name: "Bogus".into() }]);
}

#[test]
fn a_wrong_value_says_what_was_wanted() {
    let s = schema(PLAIN);
    for (attribute, wanted) in [
        ("Size=abc", "a number"),
        ("Size=1,5", "a number"),
        ("Tint=101", "a number from 0 to 100"),
        ("Count=1.5", "a whole number"),
        ("Count=99999999999", "a whole number"),
        ("On=yes", "true or false"),
        ("On=1", "true or false"),
        ("When=yesterday", "a date and time"),
        ("Side=Top", "one of Left, Right, Both"),
        ("Matrix=1", "3 numbers"),
    ] {
        let (name, value) = attribute.split_once('=').unwrap();
        let wrong = Fault::AttributeValue { name: name.into(), value: value.into(), wanted: wanted.into() };
        assert_eq!(faults(&s, &[&format!("<Doc {attribute} Self=d"), "<Item", ">", ">"]), [wrong]);
    }
}

#[test]
fn many_choices_are_not_all_said() {
    let names: Vec<_> = (1..=15).map(|n| format!("\"V{n:02}\"")).collect();
    let s = schema(&format!("start = element a {{ attribute v {{ {} }} }}", names.join(" | ")));
    let wanted = "one of V01, V02, V03, V04, V05, V06, V07, V08, V09, V10, V11, V12 and 3 more";
    assert_eq!(faults(&s, &["<a v=x", ">"]), [Fault::AttributeValue { name: "v".into(), value: "x".into(), wanted: wanted.into() }]);
}

#[test]
fn a_missing_attribute() {
    let s = schema(PLAIN);
    assert_eq!(faults(&s, &["<Doc Size=1", "<Item", ">", ">"]), [Fault::AttributeMissing { names: vec!["Self".into()] }]);
    // One of two will do: neither is said to be the one that is missing alone.
    let either = schema("start = element a { (attribute b { text } | attribute c { text }), attribute d { text } }");
    assert_eq!(faults(&either, &["<a d=1", ">"]), [Fault::AttributeMissing { names: vec!["b".into(), "c".into()] }]);
}

#[test]
fn text_where_none_may_stand() {
    let s = schema(PLAIN);
    assert_eq!(faults(&s, &["<Doc Self=d", "<Item", ">", " stray ", "<Once", ">", ">"]), [Fault::TextNotHere { text: "stray".into() }]);
}

#[test]
fn an_element_that_ends_early() {
    let s = schema(PLAIN);
    assert_eq!(faults(&s, &["<Doc Self=d", "<Pair", "<One", ">", ">", "<Item", ">", ">"]), [Fault::Incomplete]);
    // A number was wanted, and nothing stands there: that is a wrong value, not an unfinished element.
    assert_eq!(faults(&s, &["<Doc Self=d", "<Nest", "<Leaf", ">", ">", ">"]), [Fault::TextValue { text: "".into(), wanted: "a number".into() }]);
}

#[test]
fn an_empty_text_is_a_string() {
    let s = schema("start = element a { element b { xsd:string }*, element c { attribute v { xsd:string } }? }");
    assert_eq!(faults(&s, &["<a", "<b", ">", "<b", "  ", ">", "<c v=", ">", ">"]), []);
}

#[test]
fn a_type_attribute_picks_the_content() {
    // As IDML writes a property: what may stand in the element hangs on its type attribute.
    let s = schema("start = element p { (attribute type { string \"unit\" }, xsd:double) | (attribute type { string \"enumeration\" }, (\"Auto\" | \"None\")) | (attribute type { string \"list\" }, element i { text }*) }");
    assert_eq!(faults(&s, &["<p type=unit", "12", ">"]), []);
    assert_eq!(faults(&s, &["<p type=enumeration", "Auto", ">"]), []);
    assert_eq!(faults(&s, &["<p type=list", "<i", ">", ">"]), []);
    assert_eq!(faults(&s, &["<p type=unit", "Auto", ">"]), [Fault::TextValue { text: "Auto".into(), wanted: "a number".into() }]);
    assert_eq!(faults(&s, &["<p type=enumeration", "Autos", ">"]), [Fault::TextValue { text: "Autos".into(), wanted: "one of Auto, None".into() }]);
}

#[test]
fn two_elements_of_one_name_are_told_apart_by_what_is_in_them() {
    let s = schema("start = element a { (element b { attribute x { text }, element c { empty } }, element d { empty }) | (element b { attribute y { text } }, element e { empty }) }");
    assert_eq!(faults(&s, &["<a", "<b x=1", "<c", ">", ">", "<d", ">", ">"]), []);
    assert_eq!(faults(&s, &["<a", "<b y=1", ">", "<e", ">", ">"]), []);
    assert_eq!(faults(&s, &["<a", "<b y=1", ">", "<d", ">", ">"]), [Fault::ElementNotHere]);
}

#[test]
fn any_name_and_a_namespace() {
    let s = schema("namespace m = \"urn:m\"\nstart = element a { element m:meta { any }?, element b { empty }? }\nany = (element * { any } | attribute * { text } | text)*");
    let mut c = Checker::new(&s);
    let of = |uri: &'static str, local: &'static str| Name { uri, local };
    assert_eq!(c.start(of("", "a"), &[]), []);
    assert_eq!(c.start(of("urn:m", "meta"), &[(of("urn:q", "v"), "1"), (of("", "w"), "2")]), []);
    assert_eq!(c.start(of("urn:z", "deep"), &[]), []);
    assert_eq!(c.text("words"), []);
    assert_eq!(c.end(), []);
    assert_eq!(c.end(), []);
    assert_eq!(c.start(of("urn:m", "b"), &[]), [Fault::UnknownElement]);
    assert_eq!(c.end(), []);
    assert_eq!(c.start(of("", "b"), &[]), []);
    assert_eq!(c.end(), []);
    assert_eq!(c.end(), []);
}

#[test]
fn a_root_that_is_not_the_schemas() {
    let s = schema(PLAIN);
    assert_eq!(faults(&s, &["<Item", "x", ">"]), [Fault::ElementNotHere]);
    assert_eq!(faults(&s, &["<Other", "<Item", ">", ">"]), [Fault::UnknownElement]);
}

#[test]
fn more_ends_than_starts_are_no_panic() {
    let s = schema(PLAIN);
    let mut c = Checker::new(&s);
    assert_eq!(c.end(), []);
    assert_eq!(c.text("x"), []);
    assert_eq!(c.end(), []);
}

#[test]
fn what_is_remembered_does_not_grow_with_the_document() {
    let s = schema(PLAIN);
    let mut c = Checker::new(&s);
    let plain = |n| Name { uri: "", local: n };
    c.start(plain("Doc"), &[(plain("Self"), "d")]);
    let mut after_ten = 0;
    for n in 0..5000 {
        let name = format!("item {n}");
        assert_eq!(c.start(plain("Item"), &[(plain("Name"), &name)]), []);
        assert_eq!(c.text(&name), []);
        assert_eq!(c.end(), []);
        if n == 10 {
            after_ten = c.remembered();
        }
    }
    assert_eq!(c.remembered(), after_ten);
}
