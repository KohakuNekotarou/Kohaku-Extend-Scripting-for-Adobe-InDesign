//! Files checked from a command line, with no InDesign:
//!   cargo run --release -p kid-idml --example validate -- [--quiet] SCHEMA_FOLDER FILE...
//! The folder is one app.generateIDMLSchema(folder, false) wrote; a FILE that begins with @ is a list of files, one a line.

use kid_idml::{Limits, check};
use std::path::Path;
use std::time::Instant;

fn main() {
    let mut words: Vec<String> = std::env::args().skip(1).collect();
    let quiet = words.first().is_some_and(|w| w == "--quiet");
    if quiet {
        words.remove(0);
    }
    let folder = Path::new(&words[0]);
    let text = |name: &str| std::fs::read_to_string(folder.join(name)).ok();
    let started = Instant::now();
    let schema = kid_rng::read(&text("IDMarkupLanguage.rnc").expect("the folder has no IDMarkupLanguage.rnc"), &|name| text(name)).expect("the schema was not read");
    println!("schema: {} elements, {:.2?}", schema.elements(), started.elapsed());
    for word in &words[1..] {
        let list = word.strip_prefix('@').map(|list| std::fs::read_to_string(list).unwrap());
        for path in list.as_deref().map_or(vec![word.as_str()], |list| list.lines().map(str::trim).filter(|l| !l.is_empty()).collect()) {
            let Ok(file) = std::fs::read(path) else {
                println!("FILE {path}: cannot be read");
                continue;
            };
            let started = Instant::now();
            let report = check(&file, &schema, &Limits::default());
            println!("FILE {path}: {} lines, {} harmless, {:.2?}", report.lines.len(), report.harmless.len(), started.elapsed());
            if !quiet {
                report.lines.iter().for_each(|line| println!("  {line}"));
                report.harmless.iter().for_each(|line| println!("  (harmless) {line}"));
            }
        }
    }
}
