//! What is said of each fault, how the same fault many times is said once, and what is kept apart as harmless.

mod common;

use common::*;
use kid_idml::{Limits, check};

const NONE: [&str; 0] = [];
const STYLE: &str = r#"<ParagraphStyle Self="ParagraphStyle/Body" Name="Body"/>"#;

fn one(inside: &str) -> Vec<String> {
    lines(&single(inside))
}

#[test]
fn each_fault_in_words() {
    for (inside, said) in [
        (r#"<ParagraphStyle Self="p" Name="Body" PointSize="abc"/>"#, r#"ParagraphStyle "Body" - PointSize="abc" is not a number"#),
        (r#"<ParagraphStyle Self="p" Justification="Middle"/>"#, r#"ParagraphStyle "p" - Justification="Middle" is not one of LeftAlign, CenterAlign, RightAlign"#),
        (r#"<ParagraphStyle Self="p" Name="Body"><Properties><Leading type="unit">wide</Leading></Properties></ParagraphStyle>"#, r#"Leading of ParagraphStyle "Body" - the text "wide" is not a number"#),
        (r#"<ParagraphStyle Self="p" Name="Body"><Properties><Leading type="unit"/></Properties></ParagraphStyle>"#, r#"Leading of ParagraphStyle "Body" - is empty, and must be a number"#),
        (r#"<ParagraphStyle Name="Body"/>"#, r#"ParagraphStyle "Body" - has no Self, which it must have"#),
        (r#"<Spread Self="s"><TextFrame Self="f" ItemTransform="1"/></Spread>"#, r#"TextFrame "f" - ItemTransform="1" is not 2 numbers"#),
        (r#"<Story Self="s"><Bogus a="1">x<Br/></Bogus></Story>"#, r#"Bogus of Story "s" - InDesign's schema has no such element"#),
        (r#"<Story Self="s"><Br/></Story>"#, r#"Br of Story "s" - may not stand in Story here: InDesign's schema has it in another place, in another order, or fewer times"#),
        (r#"<ParagraphStyle Self="p" Name="$ID/" PointSize="abc"/>"#, r#"ParagraphStyle "p" - PointSize="abc" is not a number"#),
        (r#"<Story Self="s">loose</Story>"#, r#"Story "s" - may not have text straight in it ("loose")"#),
    ] {
        assert_eq!(one(inside), [format!("line 4: {said}")]);
    }
}

#[test]
fn a_long_value_is_cut() {
    let got = one(&format!(r#"<ParagraphStyle Self="p" PointSize="{}"/>"#, "語".repeat(500)));
    assert_eq!(got, [format!(r#"line 4: ParagraphStyle "p" - PointSize="{}..." is not a number"#, "語".repeat(80))]);
}

#[test]
fn same_fault_many_times_is_one_line() {
    let mut inside = String::new();
    for n in 0..300 {
        inside += &format!("<ParagraphStyle Self=\"p{n}\" PointSize=\"x{n}\"/>\n");
    }
    inside += "<ParagraphStyle Self=\"q\" Justification=\"Middle\"/><ParagraphStyle Self=\"r\" Justification=\"Center\"/>";
    assert_eq!(one(&inside), [
        r#"line 4: ParagraphStyle "p0" - PointSize="x0" is not a number (and 299 more like it)"#,
        r#"line 304: ParagraphStyle "q" - Justification="Middle" is not one of LeftAlign, CenterAlign, RightAlign"#,
        r#"line 304: ParagraphStyle "r" - Justification="Center" is not one of LeftAlign, CenterAlign, RightAlign"#,
    ]);
}

#[test]
fn past_the_most_lines_the_rest_is_counted() {
    let inside: String = (0..250).map(|n| format!("<Bogus{n}/>\n")).collect();
    let got = one(&inside);
    assert_eq!(got.len(), 201);
    assert_eq!(got[199], r#"line 203: Bogus199 of Document "d" - InDesign's schema has no such element"#);
    assert_eq!(got[200], "and 50 more");
}

#[test]
fn a_name_that_leads_nowhere() {
    let inside = format!(r#"{STYLE}<Story Self="s"><ParagraphStyleRange AppliedParagraphStyle="ParagraphStyle/見出し"/><ParagraphStyleRange AppliedParagraphStyle="ParagraphStyle/見出し"/><ParagraphStyleRange AppliedParagraphStyle="ParagraphStyle/Body"/></Story>"#);
    let said = r#"ParagraphStyleRange of Story "s" - AppliedParagraphStyle names "ParagraphStyle/見出し", which is not in this file"#;
    // (InDesign does not look for it in the document a snippet is placed in either.)
    assert_eq!(one(&inside), [format!("line 4: {said} (and 1 more like it)")]);
    assert_eq!(lines(&idml(&designmap(&inside), &[])), [format!("designmap.xml line 3: {said} (and 1 more like it)")]);
}

#[test]
fn none_is_no_name() {
    let inside = r#"<ParagraphStyle Self="p" NextStyle="n"/><Spread Self="s"><TextFrame Self="f" ParentStory="n" FillColor="" PreviousTextFrame="n" NextTextFrame="n"/></Spread>"#;
    assert_eq!(one(inside), NONE);
}

#[test]
fn a_property_that_names_an_object() {
    let based = |kind: &str, name: &str| format!(r#"{STYLE}<ParagraphStyle Self="p" Name="Next"><Properties><BasedOn type="{kind}">{name}</BasedOn></Properties></ParagraphStyle>"#);
    assert_eq!(one(&based("object", "ParagraphStyle/Body")), NONE);
    assert_eq!(one(&based("string", "anything")), NONE);
    assert_eq!(one(&based("object", "ParagraphStyle/Gone")), [r#"line 4: BasedOn of ParagraphStyle "Next" - names "ParagraphStyle/Gone", which is not in this file"#]);
}

#[test]
fn a_list_of_names() {
    let map = |list: &str| designmap(r#"<Story Self="a b"/><Story Self="c"/>"#).replace("Self=\"d\"", &format!("Self=\"d\" StoryList=\"{list}\""));
    for right in ["c a%20b", "a b", "c", ""] {
        assert_eq!(lines(&idml(&map(right), &[])), NONE, "{right}");
    }
    assert_eq!(lines(&idml(&map("c gone a%20b"), &[])), [r#"designmap.xml line 2: Document "d" - StoryList names "gone", which is not in this file"#]);
}

#[test]
fn what_a_part_of_a_document_may_leave_out() {
    // InDesign itself writes these into a snippet with nothing to lead to.
    let inside = r#"<Story Self="s" Destination="HyperlinkTextDestination/x"/>"#;
    assert_eq!(one(inside), NONE);
    assert_eq!(lines(&idml(&designmap(inside), &[])).len(), 1);
    let link = r#"<Hyperlink Self="h" Source="u1"/>"#;
    assert!(!one(link).iter().any(|line| line.contains("Source")));
    assert!(lines(&idml(&designmap(link), &[])).iter().any(|line| line.contains("Source names \"u1\"")));
}

#[test]
fn a_name_not_in_the_file_is_harmless_when_nothing_comes_of_it() {
    let inside = r#"<Story Self="s"><ParagraphStyleRange AppliedParagraphStyle="ParagraphStyle/$ID/NormalParagraphStyle"/></Story>"#;
    let report = run(&single(inside));
    assert_eq!(report.lines, NONE);
    assert_eq!(report.harmless, [r#"line 4: ParagraphStyleRange of Story "s" - AppliedParagraphStyle names "ParagraphStyle/$ID/NormalParagraphStyle", which is not in this file [harmless: InDesign takes the same without it]"#]);
    // A frame's colour becomes none, whatever it named; a style becomes the first one.
    for (inside, lines) in [
        (r#"<Spread Self="s"><TextFrame Self="f" FillColor="Swatch/None"/></Spread>"#, 0),
        (r#"<Spread Self="s"><TextFrame Self="f" FillColor="Color/Black"/></Spread>"#, 1),
        (r#"<Spread Self="s"><TextFrame Self="f" FillColor="Color/Paper"/></Spread>"#, 1),
        (r#"<Story Self="s"><ParagraphStyleRange AppliedParagraphStyle="ParagraphStyle/$ID/[No paragraph style]"/></Story>"#, 1),
    ] {
        let report = run(&single(inside));
        assert_eq!((report.lines.len(), report.harmless.len()), (lines, 1 - lines), "{inside}");
    }
}

#[test]
fn a_self_given_twice() {
    let inside = "<Color Self=\"c\" Name=\"Red\"/>\n<Color Self=\"c\" Name=\"Blue\"/>";
    assert_eq!(one(inside), [r#"line 5: Color "Blue" - Self="c" is taken already, at line 4"#]);
    let map = designmap(r#"<idPkg:Story src="a.xml"/><idPkg:Story src="b.xml"/>"#);
    let story = |inside| part("Story", inside);
    assert_eq!(lines(&idml(&map, &[("a.xml", story(r#"<Story Self="s"/>"#)), ("b.xml", story(r#"<Story Self="s"/>"#))])), [r#"b.xml line 3: Story "s" - Self="s" is taken already, at a.xml line 3"#]);
    // (InDesign gives an XML element's Self again itself.)
    assert_eq!(one("<XMLElement Self=\"x\"/><XMLElement Self=\"x\"/>"), NONE);
}

#[test]
fn frames_that_do_not_lead_to_each_other() {
    let frames = |a: &str, b: &str| format!(r#"<Spread Self="s"><TextFrame Self="a" PreviousTextFrame="n" NextTextFrame="{a}"/><TextFrame Self="b" PreviousTextFrame="{b}" NextTextFrame="n"/></Spread>"#);
    assert_eq!(one(&frames("b", "a")), NONE);
    assert_eq!(one(&frames("n", "n")), NONE);
    assert_eq!(one(&frames("b", "n")), [r#"line 4: TextFrame "a" - its NextTextFrame is "b", whose PreviousTextFrame is "n""#]);
    assert_eq!(one(&frames("n", "a")), [r#"line 4: TextFrame "b" - its PreviousTextFrame is "a", whose NextTextFrame is "n""#]);
}

#[test]
fn harmless_is_kept_apart() {
    let inside = r#"<ParagraphStyle Self="p"/><NumberingList Self="l"/><Story Self="s"><ParagraphStyleRange><CharacterStyleRange><Endnote/></CharacterStyleRange></ParagraphStyleRange><EndnoteRange Self="e"><Content>x</Content></EndnoteRange></Story>"#;
    let report = run(&idml(&designmap(inside), &[]));
    assert_eq!(report.lines, NONE);
    assert_eq!(report.harmless.len(), 3, "{:?}", report.harmless);
    for (line, start) in report.harmless.iter().zip(["NumberingList \"l\" - ", "Endnote of Story \"s\" - ", "Content of EndnoteRange \"e\" - "]) {
        assert!(line.starts_with(&format!("designmap.xml line 3: {start}")), "{line}");
        assert!(line.ends_with(" [harmless: InDesign writes this itself]"), "{line}");
    }
}

#[test]
fn the_most_lines_is_the_callers() {
    let file = single("<A/><B/><C/>");
    let report = check(&file, &schema(), &Limits { lines: 2, ..Limits::default() });
    assert_eq!(report.lines.len(), 3);
    assert_eq!(report.lines[2], "and 1 more");
}

#[test]
fn a_harmless_line_ends_in_its_mark() {
    let named = r#"<ParagraphStyleRange AppliedParagraphStyle="ParagraphStyle/$ID/NormalParagraphStyle"/>"#;
    let report = run(&single(&format!(r#"<Story Self="s">{named}{named}{named}</Story>"#)));
    assert_eq!(report.harmless.len(), 1);
    assert!(report.harmless[0].ends_with(" (and 2 more like it) [harmless: InDesign takes the same without it]"), "{}", report.harmless[0]);
    let others = r#"<Spread Self="t"><TextFrame Self="f" FillColor="Swatch/None"/></Spread><Story Self="s"><ParagraphStyleRange AppliedParagraphStyle="ParagraphStyle/$ID/NormalParagraphStyle"/></Story>"#;
    let report = check(&single(others), &schema(), &Limits { lines: 1, ..Limits::default() });
    assert_eq!(report.harmless[1], "and 1 more harmless");
}
