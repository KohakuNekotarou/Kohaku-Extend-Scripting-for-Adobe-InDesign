//! A ZIP file's entries, from its directory at the end. Only what an IDML needs: stored and deflated entries, no encryption,
//! no ZIP64. Nothing a size says is believed: what comes out is counted.

use std::borrow::Cow;
use std::collections::HashMap;

pub struct Entry {
    pub name: String,
    pub compressed: bool,
    method: u16,
    encrypted: bool,
    crc: u32,
    /// Where its own header stands in the file, and its data after it.
    at: usize,
    from: usize,
    to: usize,
}

impl Entry {
    /// Its name with / between folders: some tools for Windows write \ there.
    pub fn path(&self) -> Cow<'_, str> {
        if self.name.contains('\\') { self.name.replace('\\', "/").into() } else { self.name.as_str().into() }
    }
}

pub struct Zip<'a> {
    bytes: &'a [u8],
    /// In the order the entries stand in the file.
    pub entries: Vec<Entry>,
    by_name: HashMap<String, usize>,
    /// Names the package holds more than one of.
    pub twice: Vec<String>,
}

pub enum Unread {
    /// More would come out than is left of the limit.
    TooMuch,
    Damaged(String),
}

const END: usize = 22;
const HEAD: usize = 46;
const LOCAL: usize = 30;

fn two(bytes: &[u8], at: usize) -> Option<usize> {
    Some(usize::from(u16::from_le_bytes(bytes.get(at..at.checked_add(2)?)?.try_into().ok()?)))
}

fn four(bytes: &[u8], at: usize) -> Option<usize> {
    usize::try_from(u32::from_le_bytes(bytes.get(at..at.checked_add(4)?)?.try_into().ok()?)).ok()
}

fn crc32(data: &[u8]) -> u32 {
    const TABLE: [u32; 256] = {
        let mut table = [0u32; 256];
        let mut n = 0;
        while n < 256 {
            let mut c = n as u32;
            let mut bit = 0;
            while bit < 8 {
                c = if c & 1 == 1 { (c >> 1) ^ 0xEDB8_8320 } else { c >> 1 };
                bit += 1;
            }
            table[n] = c;
            n += 1;
        }
        table
    };
    !data.iter().fold(!0u32, |crc, byte| TABLE[usize::from(crc as u8 ^ byte)] ^ (crc >> 8))
}

impl<'a> Zip<'a> {
    pub fn open(bytes: &'a [u8]) -> Result<Self, String> {
        let damaged = |what: &str| format!("the ZIP file is damaged ({what})");
        let last = bytes.len().checked_sub(END).ok_or_else(|| damaged("it is cut off"))?;
        // (A comment of up to 65,535 bytes may follow the end record; its length must then be what follows.)
        let end = (last.saturating_sub(0xFFFF)..=last)
            .rev()
            .find(|&at| bytes[at..].starts_with(b"PK\x05\x06") && two(bytes, at + 20) == Some(bytes.len() - at - END))
            .ok_or_else(|| damaged("it has no directory at its end: it is cut off, or is not a ZIP file"))?;
        let field = |at| two(bytes, at).unwrap_or(0);
        let (count, all) = (field(end + 8), field(end + 10));
        let (size, start) = (four(bytes, end + 12).unwrap_or(0), four(bytes, end + 16).unwrap_or(0));
        if count == 0xFFFF || start == 0xFFFF_FFFF {
            return Err("it is a ZIP64 file, which no InDesign file is".into());
        }
        if count != all || start.checked_add(size).is_none_or(|to| to > end) {
            return Err(damaged("its directory is not where it says"));
        }
        let mut entries = Vec::new();
        let mut at = start;
        for _ in 0..count {
            let entry = Self::entry(bytes, at, start).ok_or_else(|| damaged("its directory cannot be read"))?;
            at = entry.1;
            entries.push(entry.0);
        }
        entries.sort_by_key(|e| e.at);
        if entries.windows(2).any(|pair| pair[1].at < pair[0].to) {
            return Err(damaged("two of its files stand in the same place"));
        }
        let mut by_name = HashMap::new();
        let mut twice = Vec::new();
        for (n, entry) in entries.iter().enumerate() {
            if by_name.insert(entry.path().into_owned(), n).is_some() && !twice.contains(&entry.name) {
                twice.push(entry.name.clone());
            }
        }
        Ok(Self { bytes, entries, by_name, twice })
    }

    /// The directory's entry at a place, and where the next one stands.
    fn entry(bytes: &[u8], at: usize, directory: usize) -> Option<(Entry, usize)> {
        if !bytes.get(at..)?.starts_with(b"PK\x01\x02") {
            return None;
        }
        let (flags, method) = (two(bytes, at + 8)?, two(bytes, at + 10)?);
        let (crc, packed) = (four(bytes, at + 16)?, four(bytes, at + 20)?);
        let (name, extra, comment) = (two(bytes, at + 28)?, two(bytes, at + 30)?, two(bytes, at + 32)?);
        let local = four(bytes, at + 42)?;
        let text = bytes.get(at + HEAD..at + HEAD + name)?;
        if !bytes.get(local..)?.starts_with(b"PK\x03\x04") {
            return None;
        }
        // (The file's own header may have another extra field than the directory's: its lengths lead to the data.)
        let from = local + LOCAL + two(bytes, local + 26)? + two(bytes, local + 28)?;
        let to = from.checked_add(packed).filter(|to| *to <= directory)?;
        let entry = Entry {
            name: String::from_utf8_lossy(text).into_owned(),
            compressed: method != 0,
            method: method as u16,
            encrypted: flags & 1 == 1,
            crc: crc as u32,
            at: local,
            from,
            to,
        };
        Some((entry, at + HEAD + name + extra + comment))
    }

    pub fn find(&self, name: &str) -> Option<&Entry> {
        self.by_name.get(name).map(|n| &self.entries[*n])
    }

    /// The entry's data. `left` is how much may still come out of the file, and what comes out is taken from it.
    pub fn read(&self, entry: &Entry, left: &mut usize) -> Result<Vec<u8>, Unread> {
        let damaged = |why: &str| Unread::Damaged(format!("its data in the ZIP file is damaged ({why})"));
        let data = &self.bytes[entry.from..entry.to];
        if entry.encrypted {
            return Err(Unread::Damaged("it is encrypted".into()));
        }
        let out = match entry.method {
            0 if data.len() > *left => return Err(Unread::TooMuch),
            0 => data.to_vec(),
            8 => match kid_pdf::inflate_raw(data, *left) {
                Ok(out) => out,
                Err(why) if why.contains("past the size allowed") => return Err(Unread::TooMuch),
                Err(why) => return Err(damaged(&why)),
            },
            other => return Err(Unread::Damaged(format!("it is compressed in a way that is not read here (method {other})"))),
        };
        *left -= out.len();
        if crc32(&out) != entry.crc { Err(damaged("its checksum is wrong")) } else { Ok(out) }
    }
}
