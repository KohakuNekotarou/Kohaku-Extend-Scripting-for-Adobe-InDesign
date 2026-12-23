//! What the file is made of: the package, its parts, and what no answer can be given about.

mod common;

use common::*;
use kid_idml::{Limits, check};
use std::time::Duration;

const NONE: [&str; 0] = [];

fn story(inside: &str) -> String {
    part("Story", inside)
}

const MAP: &str = r#"<idPkg:Styles src="Resources/Styles.xml"/>
<idPkg:Spread src="Spreads/Spread_a.xml"/>
<idPkg:Story src="Stories/Story_b.xml"/>"#;

fn sound() -> Vec<(&'static str, String)> {
    vec![
        ("Resources/Styles.xml", part("Styles", r#"<ParagraphStyle Self="ParagraphStyle/Body" Name="Body"/>"#)),
        ("Spreads/Spread_a.xml", part("Spread", r#"<Spread Self="a"><TextFrame Self="f" ParentStory="b" PreviousTextFrame="n" NextTextFrame="n"/></Spread>"#)),
        ("Stories/Story_b.xml", story(r#"<Story Self="b"><ParagraphStyleRange AppliedParagraphStyle="ParagraphStyle/Body"/></Story>"#)),
    ]
}

#[test]
fn a_snippet_and_an_icml_have_no_faults() {
    let file = single(r#"<ParagraphStyle Self="ParagraphStyle/Body"/><Story Self="b"><ParagraphStyleRange AppliedParagraphStyle="ParagraphStyle/Body"><CharacterStyleRange><Content>a<?ACE 18?>b</Content><!-- c --><Br/></CharacterStyleRange></ParagraphStyleRange></Story>"#);
    let report = run(&file);
    assert_eq!(report.lines, NONE);
    assert_eq!(report.harmless, NONE);
}

#[test]
fn an_idml_is_checked_as_one_document() {
    assert_eq!(lines(&idml(&designmap(MAP), &sound())), NONE);
    let mut parts = sound();
    parts[2].1 = story("<Story Self=\"b\">\n<ParagraphStyleRange Bogus=\"1\"/>\n</Story>");
    assert_eq!(lines(&idml(&designmap(MAP), &parts)), [r#"Stories/Story_b.xml line 4: ParagraphStyleRange of Story "b" - InDesign's schema gives it no attribute Bogus"#]);
}

#[test]
fn an_order_wrong_between_parts_is_found() {
    let map = "<idPkg:Story src=\"Stories/Story_b.xml\"/>\n<idPkg:Styles src=\"Resources/Styles.xml\"/>\n<idPkg:Spread src=\"Spreads/Spread_a.xml\"/>";
    let got = lines(&idml(&designmap(map), &sound()));
    assert_eq!(got.len(), 2, "{got:?}");
    assert!(got[0].starts_with("Resources/Styles.xml line 3: ParagraphStyle \"Body\" - may not stand in Document here"), "{got:?}");
}

#[test]
fn old_forms_are_not_checked() {
    for (root, form) in [("SnippetRoot", "InDesign CS3's form"), ("AssignmentRoot", "InDesign CS3's form"), ("docu", "an old INX")] {
        let got = lines(format!("<?xml version=\"1.0\"?><{root}><a/></{root}>").as_bytes());
        assert_eq!(got.len(), 1);
        assert!(got[0].starts_with(&format!("not checked: this is {form} (its root is {root})")), "{got:?}");
    }
}

#[test]
fn other_files_are_not_checked() {
    for (file, why) in [
        (&b""[..], "not checked: the file is empty"),
        (b"\x06\x06\xED\xF5\xD8\x1D\x46\xE5", "not checked: this is neither a ZIP file (IDML, ICAP) nor XML (IDMS, ICML, ICMA)"),
        (b"<html><body/></html>", "not checked: this is not a file of InDesign's - its root is html, not Document"),
    ] {
        assert_eq!(lines(file), [why]);
    }
    let bare = lines(story("<Story Self=\"b\"/>").as_bytes());
    assert_eq!(bare, ["not checked: this is one part of an IDML (its root is idPkg:Story) - the whole IDML is what can be checked"]);
    let other = lines(&zip(&[stored("word/document.xml", b"<a/>")]));
    assert_eq!(other, ["not checked: this ZIP file has neither a designmap.xml (an IDML) nor an .icma (an InCopy package)"]);
    let folder = lines(&zip(&[stored("book/mimetype", MIME.as_bytes()), stored("book/designmap.xml", b"<a/>")]));
    assert_eq!(folder, ["not checked: designmap.xml is in a folder of the ZIP file (book/designmap.xml), and must be at its top"]);
}

#[test]
fn broken_xml_says_line_and_column() {
    let got = lines(&single("<Color Self=\"c\" Bogus=\"1\"/>\n<Color Self=\"e\"></Colour>"));
    assert_eq!(got.len(), 3, "{got:?}");
    assert!(got[0].starts_with("not checked to the end: line 5, column "), "{got:?}");
    assert!(got[0].contains("not well-formed XML"), "{got:?}");
    assert!(got[1].starts_with("line 4: Color \"c\" - "), "{got:?}");
    assert_eq!(got[2], "the objects named (styles, stories, colors) were not looked up, as not all of the file could be read");
}

#[test]
fn a_broken_part_leaves_the_others_checked() {
    let mut parts = sound();
    parts[0].1 = part("Styles", "<ParagraphStyle Self=\"p\">");
    parts[2].1 = story("<Story Self=\"b\" Bogus=\"1\"/>");
    let got = lines(&idml(&designmap(MAP), &parts));
    assert_eq!(got.len(), 3, "{got:?}");
    assert!(got[0].starts_with("not checked to the end: Resources/Styles.xml line 4, column "), "{got:?}");
    assert!(got[1].starts_with("Stories/Story_b.xml line 3: Story \"b\" - "), "{got:?}");
}

#[test]
fn a_part_named_but_missing() {
    let mut parts = sound();
    parts.remove(2);
    let got = lines(&idml(&designmap(MAP), &parts));
    assert_eq!(got, ["designmap.xml line 5: idPkg:Story - names the file Stories/Story_b.xml, which is not in the package", "the objects named (styles, stories, colors) were not looked up, as not all of the file could be read"]);
}

#[test]
fn a_part_that_is_another_part() {
    let mut parts = sound();
    parts[2].1 = part("Spread", r#"<Story Self="b"/>"#);
    let got = lines(&idml(&designmap(MAP), &parts));
    assert_eq!(got, ["Stories/Story_b.xml line 2: idPkg:Spread - designmap.xml calls for idPkg:Story here"]);
    // Without its wrapping, as a hand might write it.
    parts[2].1 = r#"<Story Self="b"/>"#.to_string();
    assert_eq!(lines(&idml(&designmap(MAP), &parts)), ["Stories/Story_b.xml line 1: Story - designmap.xml calls for idPkg:Story here, with this in it"]);
}

#[test]
fn mimetype_is_harmless_in_an_idml_and_the_rest_checked() {
    let map = deflated("designmap.xml", designmap(r#"<Color Self="c" Bogus="1"/>"#).as_bytes());
    let sorted = stored("mimetype", MIME.as_bytes());
    let bogus = r#"designmap.xml line 3: Color "c" - InDesign's schema gives it no attribute Bogus"#;
    for (entries, said) in [
        (vec![map.clone()], "mimetype: is not in the package"),
        (vec![map.clone(), sorted.clone()], "mimetype: must be the first file in the package"),
        (vec![deflated("mimetype", MIME.as_bytes()), map.clone()], "mimetype: must be in the package without compression"),
        (vec![stored("mimetype", b"application/zip"), map.clone()], "mimetype: says \"application/zip\", and must say application/vnd.adobe.indesign-idml-package"),
    ] {
        let report = run(&zip(&entries));
        assert_eq!(report.lines, [bogus]);
        assert_eq!(report.harmless, [format!("{said} [harmless: InDesign does not look at it, though another program may]")]);
    }
    let report = run(&zip(&[sorted, map]));
    assert_eq!((report.lines, report.harmless), (vec![bogus.to_string()], vec![]));
    // InDesign opens no InCopy package, so there it is not known to be nothing.
    let package = zip(&[deflated("mimetype", b"application/vnd.adobe.incopy-package"), deflated("a.icma", &single(""))]);
    assert_eq!(lines(&package), ["mimetype: must be in the package without compression"]);
}

#[test]
fn folder_entries_are_passed_over_and_a_name_given_twice_is_said() {
    let mut entries = vec![stored("mimetype", MIME.as_bytes()), stored("Stories/", b""), deflated("designmap.xml", designmap(r#"<idPkg:Story src="Stories/s.xml"/>"#).as_bytes())];
    entries.push(deflated("Stories/s.xml", story(r#"<Story Self="s"/>"#).as_bytes()));
    assert_eq!(lines(&zip(&entries)), NONE);
    entries.push(deflated("Stories/s.xml", story(r#"<Story Self="t"/>"#).as_bytes()));
    assert_eq!(lines(&zip(&entries)), ["Stories/s.xml: is in the package twice"]);
}

#[test]
fn a_bom_and_utf_16_are_said_and_what_follows_is_still_checked() {
    let text = String::from_utf8(single(r#"<ParagraphStyle Self="ParagraphStyle/見出し" Name="見出し" PointSize="大"/>"#)).unwrap();
    let number = r#"line 4: ParagraphStyle "見出し" - PointSize="大" is not a number"#;
    let said = ["line 1: is in UTF-16, and must be in UTF-8 - InDesign does not read the file", number];
    let mut utf8 = vec![0xEF, 0xBB, 0xBF];
    utf8.extend(text.as_bytes());
    assert_eq!(lines(&utf8), ["line 1: begins with a byte order mark (BOM) - InDesign does not read the file", number]);
    let text = text.replace("UTF-8", "UTF-16");
    let little: Vec<u8> = [0xFEFF].into_iter().chain(text.encode_utf16()).flat_map(u16::to_le_bytes).collect();
    assert_eq!(lines(&little), said);
    let big: Vec<u8> = [0xFEFF].into_iter().chain(text.encode_utf16()).flat_map(u16::to_be_bytes).collect();
    assert_eq!(lines(&big), said);
}

#[test]
fn an_incopy_package_is_checked_file_by_file() {
    let good = single(r#"<Story Self="b"/>"#);
    let wrong = single(r#"<Story Self="b" Bogus="1"/>"#);
    let old = b"<?xml version=\"1.0\"?>\n<SnippetRoot/>";
    let kind = stored("mimetype", b"application/vnd.adobe.incopy-package");
    let file = zip(&[kind, deflated("a.icma", &good), deflated("a.xml", b"<other/>"), deflated("content/b.icml", &wrong), deflated("content/c.icml", old), deflated("Manifest.injb", b"<JobBag/>")]);
    let got = lines(&file);
    assert_eq!(got.len(), 2, "{got:?}");
    assert!(got[0].starts_with("not checked to the end: content/c.icml - this is InDesign CS3's form"), "{got:?}");
    assert_eq!(got[1], r#"content/b.icml line 4: Story "b" - InDesign's schema gives it no attribute Bogus"#);
}

#[test]
fn a_newer_file_says_so_first_and_an_older_one_nothing() {
    let text = String::from_utf8(single(r#"<Color Self="c" New="1"/>"#)).unwrap();
    let got = lines(text.replace("DOMVersion=\"21.5\"", "DOMVersion=\"22.0\"").as_bytes());
    assert_eq!(got.len(), 2, "{got:?}");
    assert_eq!(got[0], "the file is of a newer version (22.0) than this InDesign (21.5): what follows may be what only the newer one knows");
    // With nothing found there is nothing it could explain.
    assert_eq!(lines(String::from_utf8(single("")).unwrap().replace("DOMVersion=\"21.5\"", "DOMVersion=\"99.0\"").as_bytes()), ["the file is of a newer version (99.0) than this InDesign (21.5)"]);
    let plain = String::from_utf8(single("")).unwrap();
    for older in ["7.0", "21.0", "9.10"] {
        assert_eq!(lines(plain.replace("DOMVersion=\"21.5\"", &format!("DOMVersion=\"{older}\"")).as_bytes()), NONE);
    }
    assert_eq!(lines(plain.replace("DOMVersion=\"21.5\"", "DOMVersion=\"new\"").as_bytes()), [r#"line 3: Document "d" - DOMVersion="new" is not "21.5""#]);
}

#[test]
fn an_older_file_with_faults_says_so_first() {
    let older = |inside: &str| String::from_utf8(single(inside)).unwrap().replace("DOMVersion=\"21.5\"", "DOMVersion=\"13.0\"").into_bytes();
    let said = "the file is of an older version (13.0) than this InDesign (21.5): what follows may only be what has been renamed or given up since";
    assert_eq!(lines(&older(r#"<Color Self="c" Old="1"/>"#)), [said, r#"line 4: Color "c" - InDesign's schema gives it no attribute Old"#]);
    // A name that leads to nothing, and a number that is none, have nothing to do with the version.
    assert_eq!(lines(&older(r#"<Color Self="c" BaseColor="Color/x"/>"#)).len(), 1);
    assert_eq!(lines(&older(r#"<ParagraphStyle Self="p" PointSize="24pt"/>"#)).len(), 1);
    // InDesign renames nothing within one version.
    let same = String::from_utf8(single(r#"<Color Self="c" Old="1"/>"#)).unwrap().replace("DOMVersion=\"21.5\"", "DOMVersion=\"21.0\"");
    assert_eq!(lines(same.as_bytes()).len(), 1);
}

#[test]
fn an_attribute_the_schema_does_not_have_is_one_line() {
    assert_eq!(lines(&single(r#"<Layer Self="l" FillColor="Color/x"/>"#)), [r#"line 4: Layer "l" - InDesign's schema gives it no attribute FillColor"#]);
}

#[test]
fn the_first_lines_indesign_asks_for() {
    let text = String::from_utf8(single("")).unwrap();
    let start = "line 1: ";
    let ends = " - InDesign ends unexpectedly (crashes) when the file is placed";
    for (was, is, said) in [
        ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>", "", "does not begin with <?xml version=\"1.0\" encoding=\"UTF-8\"?> - InDesign does not read the file".to_string()),
        ("<?xml", "\u{FEFF}<?xml", "begins with a byte order mark (BOM) - InDesign does not read the file".into()),
        (AID, "", format!("has no <?aid style=\"50\" type=\"snippet\" readerVersion=\"6.0\" featureSet=\"257\"?> before its first element{ends}").replace(ends, " - InDesign does not read the file")),
        (" featureSet=\"257\"", "", "its <?aid ... ?> has no featureSet (InDesign writes \"257\") - InDesign does not read the file".into()),
        (" style=\"50\"", " style=\"33\"", "its <?aid ... ?> has style=\"33\", and must have \"50\" - InDesign does not read the file".into()),
        ("type=\"snippet\"", "type=\"document\"", "its <?aid ... ?> has type=\"document\", and must have \"snippet\" - InDesign does not read the file".into()),
        ("readerVersion=\"6.0\"", "readerVersion=\"22.0\"", "its <?aid ... ?> has readerVersion=\"22.0\", which asks for a newer InDesign than this one (21.5) - InDesign does not read the file".into()),
        ("readerVersion=\"6.0\"", "readerVersion=\"6\"", "its <?aid ... ?> has readerVersion=\"6\", and must have a version like \"6.0\" - InDesign does not read the file".into()),
        ("featureSet=\"257\"", "featureSet=\"x\"", "its <?aid ... ?> has featureSet=\"x\", and must have a number like \"257\" - InDesign does not read the file".into()),
        (KIND, "", format!("has no <?aid SnippetType=\"PageItem\"?> (or \"InCopyInterchange\") on its own after the first <?aid ... ?>{ends}")),
        (KIND, "<?aid SnippetType=\"Nonsense\"?>", format!("has SnippetType=\"Nonsense\", which is no kind of snippet InDesign has (PageItem, InCopyInterchange){ends}")),
    ] {
        let changed = text.replacen(was, is, 1);
        assert_ne!(changed, text);
        assert_eq!(lines(changed.as_bytes()), [format!("{start}{said}")], "{was} -> {is}");
    }
    // The kind first: InDesign takes it for none.
    let swapped = text.replacen(&format!("{AID}{KIND}"), &format!("{KIND}{AID}"), 1);
    assert_eq!(lines(swapped.as_bytes()).len(), 1);
    // Values in single quotes are none to it.
    let single_quotes = text.replacen(AID, &AID.replace('"', "'"), 1);
    assert_eq!(lines(single_quotes.as_bytes()), ["line 1: its <?aid ... ?> has its values in single quotes, and must have them in double ones - InDesign does not read the file"]);
    // What it does not mind.
    for (was, is) in [
        (AID, "<!-- by a script --><?aid type=\"snippet\" featureSet = \"257\"\n readerVersion=\"6.0\"  style=\"50\" product=\"x\"?>"),
        ("readerVersion=\"6.0\"", "readerVersion=\"6.0.0\""),
        ("readerVersion=\"6.0\"", "readerVersion=\"21.5\""),
        ("PageItem", "InCopyInterchange"),
        (AID, "<?aid style=\"50\" type=\"assignment\" readerVersion=\"6.0\" featureSet=\"257\"?>"),
    ] {
        assert_eq!(lines(text.replacen(was, is, 1).as_bytes()), NONE, "{was} -> {is}");
    }
}

#[test]
fn the_first_lines_of_an_idml() {
    let map = designmap(MAP);
    for (was, is, said) in [
        (MAP_AID, "", "has no <?aid style=\"50\" type=\"document\" readerVersion=\"6.0\" featureSet=\"257\"?> before its first element"),
        ("<?xml", "\u{FEFF}<?xml", "begins with a byte order mark (BOM)"),
    ] {
        assert_eq!(lines(&idml(&map.replacen(was, is, 1), &sound())), [format!("designmap.xml line 1: {said} - InDesign does not read the file")]);
    }
    // A part may do without them.
    let mut parts = sound();
    parts[2].1 = parts[2].1.replacen("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", "\u{FEFF}", 1);
    assert_eq!(lines(&idml(&map, &parts)), NONE);
}

#[test]
fn utf_16_is_read_in_a_part_and_not_in_a_file_of_its_own() {
    let utf_16 = |text: &str| [0xFF, 0xFE].into_iter().chain(text.replace("UTF-8", "UTF-16").encode_utf16().flat_map(u16::to_le_bytes)).collect::<Vec<u8>>();
    assert_eq!(lines(&utf_16(&String::from_utf8(single("")).unwrap())), ["line 1: is in UTF-16, and must be in UTF-8 - InDesign does not read the file"]);
    let entries = [stored("mimetype", MIME.as_bytes()), deflated("designmap.xml", designmap(r#"<idPkg:Story src="s.xml"/>"#).as_bytes()), deflated("s.xml", &utf_16(&story(r#"<Story Self="s"/>"#)))];
    assert_eq!(lines(&zip(&entries)), NONE);
}

#[test]
fn a_blank_line_before_the_first_is_said_as_it_is() {
    let mut file = b"\n".to_vec();
    file.extend(single(""));
    assert_eq!(lines(&file), ["not checked: line 2, column 1: <?xml ... ?> must be the very first thing in the file, and something stands before it"]);
}

#[test]
fn a_src_is_followed_as_a_path() {
    let map = |src: &str| designmap(&format!(r#"<idPkg:Story src="{src}"/>"#));
    let parts = [("Stories/a.xml", story(r#"<Story Self="a"/>"#))];
    for right in ["Stories/a.xml", "./Stories/a.xml", "/Stories/a.xml", "Stories//a.xml", "Stories/./a.xml", "Stories/../Stories/a.xml"] {
        assert_eq!(lines(&idml(&map(right), &parts)), NONE, "{right}");
    }
    for wrong in ["Stories\\a.xml", "stories/a.xml", "Stories%2Fa.xml", "Stories/a.xml ", "../a.xml"] {
        assert!(lines(&idml(&map(wrong), &parts))[0].contains("which is not in the package"), "{wrong}");
    }
}

#[test]
fn an_encoding_that_is_not_read_is_not_called_broken() {
    let text = String::from_utf8(single("")).unwrap().replace("encoding=\"UTF-8\"", "encoding=\"Shift_JIS\"");
    assert_eq!(lines(text.as_bytes()), ["not checked: line 1, column 1: this check cannot read it (the encoding Shift_JIS is not supported)"]);
    let part = "<?xml version=\"1.0\" encoding=\"Shift_JIS\"?><a/>".to_string();
    let mut parts = sound();
    parts[2].1 = part.clone();
    assert_eq!(lines(&idml(&designmap(MAP), &parts))[0], "not checked to the end: Stories/Story_b.xml line 1, column 1: this check cannot read it (the encoding Shift_JIS is not supported)");
    assert_eq!(lines(&idml(&part, &sound())), ["not checked: designmap.xml line 1, column 1: this check cannot read it (the encoding Shift_JIS is not supported)"]);
    let icap = zip(&[stored("mimetype", b"application/vnd.adobe.incopy-package"), deflated("a.icma", &single("")), deflated("content/s.icml", part.as_bytes())]);
    assert_eq!(lines(&icap), ["not checked to the end: content/s.icml line 1, column 1: this check cannot read it (the encoding Shift_JIS is not supported)"]);
}

#[test]
fn an_indesign_document_is_told_what_to_do() {
    let mut file = b"\x06\x06\xED\xF5\xD8\x1D\x46\xE5\xBD\x31\xEF\xE7\xFE\x74\xB7\x1DDOCUMENT".to_vec();
    file.resize(4096, 0);
    assert_eq!(lines(&file), ["not checked: this is an InDesign document, template, book or library, which is not XML - export the document as an IDML, and check that"]);
}

#[test]
fn a_part_the_map_does_not_call_for() {
    let mut parts = sound();
    parts.push(("Stories/Story_new.xml", story(r#"<Story Self="n"/>"#)));
    parts.push(("Stories/Story_new2.xml", story(r#"<Story Self="n2"/>"#)));
    parts.push(("META-INF/container.xml", "<container/>".into()));
    parts.push(("__MACOSX/Stories/._Story_b.xml", String::new()));
    parts.push((".DS_Store", String::new()));
    assert_eq!(lines(&idml(&designmap(MAP), &parts)), ["Stories/Story_new.xml: is in the package, and designmap.xml does not call for it (and 1 more like it)"]);
}

#[test]
fn backslashes_in_the_package_are_one_line() {
    let parts: Vec<(String, String)> = sound().into_iter().map(|(name, text)| (name.replace('/', "\\"), text)).collect();
    let parts: Vec<(&str, String)> = parts.iter().map(|(name, text)| (name.as_str(), text.clone())).collect();
    assert_eq!(lines(&idml(&designmap(MAP), &parts)), ["Resources\\Styles.xml: has \\ in its name in the package, where / must stand (and 2 more like it)"]);
}

#[test]
fn a_cut_zip() {
    let whole = idml(&designmap(MAP), &sound());
    for cut in 0..whole.len() {
        let got = lines(&whole[..cut]);
        assert_eq!(got.len(), 1, "{cut}: {got:?}");
        assert!(got[0].starts_with("not checked: "), "{cut}: {got:?}");
    }
}

#[test]
fn a_zip_with_any_byte_changed_is_no_panic() {
    let whole = idml(&designmap(MAP), &sound());
    let schema = schema();
    for at in 0..whole.len() {
        for change in [0x01, 0x80, 0xFF] {
            let mut file = whole.clone();
            file[at] ^= change;
            check(&file, &schema, &Limits::default());
        }
    }
}

#[test]
fn damaged_data_is_said() {
    let mut entries = vec![stored("mimetype", MIME.as_bytes()), deflated("designmap.xml", designmap(MAP).as_bytes())];
    entries.extend(sound().iter().map(|(name, text)| deflated(name, text.as_bytes())));
    entries[4].crc ^= 1;
    let got = lines(&zip(&entries));
    assert_eq!(got[0], "not checked to the end: Stories/Story_b.xml - its data in the ZIP file is damaged (its checksum is wrong)");
    entries[1].crc ^= 1;
    assert_eq!(lines(&zip(&entries)), ["not checked: designmap.xml - its data in the ZIP file is damaged (its checksum is wrong)"]);
}

#[test]
fn a_zip_that_swells_past_the_limit() {
    let file = zip(&[stored("mimetype", MIME.as_bytes()), swelling("designmap.xml", 200_000)]);
    let limits = Limits { unpacked: 10 << 20, ..Limits::default() };
    let report = check(&file, &schema(), &limits);
    assert_eq!(report.lines, ["not checked: the file unpacks to more than 10 MB"]);
}

#[test]
fn one_part_named_again_and_again_is_held_to_the_limit() {
    let map = designmap(&r#"<idPkg:Story src="s.xml"/>"#.repeat(5000));
    let big = story(&format!("<!--{}--><Story Self=\"s\"/>", " ".repeat(100_000)));
    let limits = Limits { unpacked: 20 << 20, ..Limits::default() };
    assert_eq!(check(&idml(&map, &[("s.xml", big)]), &schema(), &limits).lines, ["not checked: the file unpacks to more than 20 MB"]);
}

#[test]
fn two_entries_over_the_same_bytes() {
    let mut file = idml(&designmap(MAP), &sound());
    // The last entry of the directory is made to lead to the first one's data.
    let last = file.windows(4).rposition(|w| w == b"PK\x01\x02").unwrap();
    file[last + 42..last + 46].fill(0);
    let got = lines(&file);
    assert_eq!(got, ["not checked: the ZIP file is damaged (two of its files stand in the same place)"]);
}

#[test]
fn nesting_past_the_limit() {
    let file = single(&("<a>".repeat(600) + &"</a>".repeat(600)));
    assert_eq!(lines(&file), ["not checked: its elements stand in one another more than 512 deep"]);
}

#[test]
fn nesting_up_to_the_limit_is_checked() {
    let nested = |n: usize| single(&format!("{}{}", "<Group>".repeat(n), "</Group>".repeat(n)));
    let limits = Limits { depth: 10, ..Limits::default() };
    let refused = |n: usize| check(&nested(n), &schema(), &limits).lines.iter().any(|line| line.contains("more than 10 deep"));
    // (Document is the first of them.)
    assert!(!refused(9));
    assert!(refused(10));
}

#[test]
fn entity_bomb() {
    let mut text = String::from("<?xml version=\"1.0\"?><!DOCTYPE Document [<!ENTITY a \"0123456789\">");
    for (name, of) in ["b", "c", "d", "e", "f", "g", "h", "i"].into_iter().zip(["a", "b", "c", "d", "e", "f", "g", "h"]) {
        text += &format!("<!ENTITY {name} \"{}\">", format!("&{of};").repeat(10));
    }
    text += "]><Document DOMVersion=\"21.5\" Self=\"d\"><Story Self=\"&i;\"/></Document>";
    let got = lines(text.as_bytes());
    assert_eq!(got.len(), 1, "{got:?}");
    assert!(got[0].starts_with("not checked: "), "{got:?}");
}

#[test]
fn an_outside_file_is_not_read() {
    let text = "<?xml version=\"1.0\"?><!DOCTYPE Document [<!ENTITY x SYSTEM \"file:///C:/Windows/win.ini\">]>\n<Document DOMVersion=\"21.5\" Self=\"d\"><Story Self=\"b\">&x;</Story></Document>";
    let got = lines(text.as_bytes());
    assert!(got[0].starts_with("not checked"), "{got:?}");
    assert!(!got.iter().any(|line| line.contains("[fonts]")), "{got:?}");
}

#[test]
fn time_runs_out() {
    let limits = Limits { time: Duration::ZERO, ..Limits::default() };
    let file = single(&r#"<Color Self="c"/>"#.repeat(20_000));
    let got = check(&file, &schema(), &limits).lines;
    assert_eq!(got[0], "not checked to the end: 0 seconds were not enough");
}
