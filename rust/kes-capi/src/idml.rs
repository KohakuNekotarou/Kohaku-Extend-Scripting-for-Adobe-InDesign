//! The C entry points of app.kesValidateFile (`include/kid/kid_idml.h`, rust/kid-idml over rust/kid-rng): InDesign's own schema
//! read once and held, and files checked against it.

use crate::answer::{KidAnswer, answered};
use crate::path_arg;
use kid_idml::{Limits, check};
use kid_rng::Schema;
use std::fs::File;
use std::io::Read;
use std::panic::{self, AssertUnwindSafe};
use std::path::Path;

/// The schema a folder held, or why it was not read.
pub struct KidIdmlSchema {
    read: Result<Schema, String>,
}

/// The most bytes a file to be checked may have.
const LARGEST: u64 = 512 << 20;

fn read_schema(folder: &Path) -> Result<Schema, String> {
    const MAIN: &str = "IDMarkupLanguage.rnc";
    let main = std::fs::read(folder.join(MAIN)).map_err(|e| format!("{MAIN} could not be read: {e}"))?;
    let text = |bytes: Vec<u8>| String::from_utf8_lossy(&bytes).into_owned();
    // (A name the schema includes is a file beside it, and nothing with a way in it.)
    let beside = |name: &str| if name.contains(['/', '\\', ':']) { None } else { std::fs::read(folder.join(name)).ok().map(text) };
    kid_rng::read(&text(main), &beside).map_err(|why| format!("the schema was not understood: {why}"))
}

fn read_file(path: &Path) -> Result<Vec<u8>, String> {
    let could_not = |e: std::io::Error| format!("the file could not be read: {e}");
    let file = File::open(path).map_err(could_not)?;
    if file.metadata().map_err(could_not)?.len() > LARGEST {
        return Err(format!("the file is larger than {} MB", LARGEST >> 20));
    }
    let mut out = Vec::new();
    file.take(LARGEST).read_to_end(&mut out).map_err(could_not)?;
    Ok(out)
}

/// Reads the schema app.generateIDMLSchema(folder, false) wrote. Never null; whether it was read, kid_idml_schema_ok says.
///
/// # Safety
/// folder must be null or point to len readable UTF-16 code units.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_idml_schema(folder: *const u16, len: usize) -> *mut KidIdmlSchema {
    crate::quiet_panics();
    // SAFETY: passed on from the caller's contract.
    let folder = unsafe { path_arg(folder, len) };
    let read = panic::catch_unwind(AssertUnwindSafe(|| read_schema(&folder))).unwrap_or_else(|_| Err("an internal error of the schema's reader stopped the work".to_owned()));
    Box::into_raw(Box::new(KidIdmlSchema { read }))
}

/// A "yes": one whole number, how many elements the schema has. A "no": why it was not read.
///
/// # Safety
/// schema must be null or one kid_idml_schema gave and kid_idml_schema_free has not taken.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_idml_schema_ok(schema: *const KidIdmlSchema) -> *mut KidAnswer {
    // SAFETY: passed on from the caller's contract.
    let schema = unsafe { schema.as_ref() };
    answered(|| match schema.map(|held| &held.read) {
        Some(Ok(schema)) => {
            let mut answer = KidAnswer::yes();
            answer.count(schema.elements());
            answer
        }
        Some(Err(why)) => KidAnswer::no(why.as_str()),
        None => KidAnswer::no("no schema"),
    })
}

/// Checks a file. A "yes": two whole numbers - how many lines, how many harmless ones - and as many texts, the lines first. A
/// "no": the file or the schema was not read, and why.
///
/// # Safety
/// schema as for kid_idml_schema_ok; path must be null or point to len readable UTF-16 code units.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_idml_check(schema: *const KidIdmlSchema, path: *const u16, len: usize) -> *mut KidAnswer {
    // SAFETY: passed on from the caller's contract.
    let (schema, path) = unsafe { (schema.as_ref(), path_arg(path, len)) };
    answered(|| {
        let schema = match schema.map(|held| &held.read) {
            Some(Ok(schema)) => schema,
            Some(Err(why)) => return KidAnswer::no(why.as_str()),
            None => return KidAnswer::no("no schema"),
        };
        let file = match read_file(&path) {
            Ok(file) => file,
            Err(why) => return KidAnswer::no(why),
        };
        let report = check(&file, schema, &Limits::default());
        let mut answer = KidAnswer::yes();
        answer.count(report.lines.len()).count(report.harmless.len());
        for line in report.lines.into_iter().chain(report.harmless) {
            answer.text(line);
        }
        answer
    })
}

/// Gives a schema back.
///
/// # Safety
/// schema must be null or one kid_idml_schema gave and kid_idml_schema_free has not taken.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn kid_idml_schema_free(schema: *mut KidIdmlSchema) {
    if !schema.is_null() {
        // SAFETY: the caller's contract - a box of kid_idml_schema's, given back once.
        drop(unsafe { Box::from_raw(schema) });
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::answer::{kid_free, kid_ints, kid_ok, kid_text, kid_why};
    use std::os::windows::ffi::OsStrExt;
    use std::path::PathBuf;

    struct Folder(PathBuf);

    impl Drop for Folder {
        fn drop(&mut self) {
            let _ = std::fs::remove_dir_all(&self.0);
        }
    }

    fn folder(name: &str, files: &[(&str, &str)]) -> Folder {
        let path = std::env::temp_dir().join(format!("kes-idml-{}-{name}", std::process::id()));
        std::fs::create_dir_all(&path).unwrap();
        for (name, text) in files {
            std::fs::write(path.join(name), text).unwrap();
        }
        Folder(path)
    }

    fn wide(path: &Path) -> Vec<u16> {
        path.as_os_str().encode_wide().collect()
    }

    /// What an answer holds: Ok(the whole numbers, the texts) or Err(why).
    fn take(answer: *mut KidAnswer, texts: usize) -> Result<(Vec<i64>, Vec<String>), String> {
        let bytes = |at: *const u8, len: usize| if len == 0 { String::new() } else { String::from_utf8(unsafe { std::slice::from_raw_parts(at, len) }.to_vec()).unwrap() };
        unsafe {
            let (mut at, mut len) = (std::ptr::null(), 0);
            let out = if kid_ok(answer) == 1 {
                let (mut numbers, mut count) = (std::ptr::null(), 0);
                kid_ints(answer, &mut numbers, &mut count);
                let numbers = std::slice::from_raw_parts(numbers, count).to_vec();
                let texts = (0..texts).map(|n| {
                    kid_text(answer, n, &mut at, &mut len);
                    bytes(at, len)
                });
                Ok((numbers, texts.collect()))
            } else {
                kid_why(answer, &mut at, &mut len);
                Err(bytes(at, len))
            };
            kid_free(answer);
            out
        }
    }

    const FILE: &str = "<?xml version=\"1.0\"?><?aid style=\"50\" type=\"snippet\" readerVersion=\"6.0\" featureSet=\"257\"?><?aid SnippetType=\"PageItem\"?><Document DOMVersion=\"21.5\" Size=\"x\"/>";
    const MAIN: &str = "include \"datatype.rnc\"\nstart = element Document { attribute DOMVersion { \"21.5\" }, attribute Size { size }? }";

    #[test]
    fn a_schema_is_read_and_a_file_checked() {
        let at = folder("見本", &[("IDMarkupLanguage.rnc", MAIN), ("datatype.rnc", "size = xsd:double"), ("文書.idms", FILE)]);
        let (dir, file) = (wide(&at.0), wide(&at.0.join("文書.idms")));
        unsafe {
            let schema = kid_idml_schema(dir.as_ptr(), dir.len());
            assert_eq!(take(kid_idml_schema_ok(schema), 0), Ok((vec![1], vec![])));
            let said = "line 1: Document - Size=\"x\" is not a number".to_string();
            assert_eq!(take(kid_idml_check(schema, file.as_ptr(), file.len()), 1), Ok((vec![1, 0], vec![said])));
            let gone = wide(&at.0.join("none.idms"));
            assert!(take(kid_idml_check(schema, gone.as_ptr(), gone.len()), 0).unwrap_err().starts_with("the file could not be read: "));
            kid_idml_schema_free(schema);
        }
    }

    #[test]
    fn a_schema_that_is_not_there_or_not_understood_says_why() {
        let at = folder("none", &[]);
        let bad = folder("bad", &[("IDMarkupLanguage.rnc", "start = element a { b }")]);
        for (folder, why) in [(&at, "IDMarkupLanguage.rnc could not be read: "), (&bad, "the schema was not understood: ")] {
            let dir = wide(&folder.0);
            unsafe {
                let schema = kid_idml_schema(dir.as_ptr(), dir.len());
                assert!(take(kid_idml_schema_ok(schema), 0).unwrap_err().starts_with(why));
                assert!(take(kid_idml_check(schema, dir.as_ptr(), dir.len()), 0).unwrap_err().starts_with(why));
                kid_idml_schema_free(schema);
            }
        }
        unsafe {
            assert_eq!(take(kid_idml_schema_ok(std::ptr::null()), 0), Err("no schema".into()));
            assert_eq!(take(kid_idml_check(std::ptr::null(), std::ptr::null(), 0), 0), Err("no schema".into()));
            kid_idml_schema_free(std::ptr::null_mut());
        }
    }
}
