//! What a composed line draws for its characters (text.kesGlyphs, text.kesGlyphSubstitutions): which glyphs stand for which
//! characters, and what a glyph that is not its character's own is - a ligature, an alternate an OpenType feature gives, a
//! change of case, a glyph put in by its ID, a variation sequence, another character's glyph, or nothing the font explains.
//!
//! Nothing here talks to InDesign: the plug-in's KESGlyphRuns.cpp reads a run's glyphs from the wax, asks the font for
//! each character's own glyph and for what reaches a glyph, and this decides. Measured on InDesign 21.6 (2026-12-19):
//!   - The Roman and the Japanese composers keep one glyph for one character: a ligature's glyph stands at its first
//!     character and each character after it holds the font's space glyph, the ligature's width shared among them.
//!   - The World-Ready composer maps a glyph to its characters itself (one glyph, three characters).
//!   - One character can hold several glyphs (a sharp s in All Caps: two S).
//!   - The font answers what reaches a glyph: the characters and the features (IPMFont::GetAllOTGlyphAccess), and which
//!     character a glyph is the own glyph of (IGlyphUtils::GetUnicodeForGlyphID, checked back with GetGlyphID).
//!     A ligature a font has no feature for but a character of its own (Arial's U+FB03) is reached by neither feature.
//!   - A run that keeps one glyph for one character can lose place holders (may_be_shifted, realigned).
//!
//! No unsafe code, no other crate.

#![forbid(unsafe_code)]

/// One glyph of a run as the wax maps it: its ID, and the run's characters it stands for.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct RunGlyph {
    pub gid: i32,
    pub char_from: usize,
    pub char_count: usize,
}

/// Glyphs drawn for characters: glyph_count glyphs from glyph_from stand for char_count characters from char_from.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Cluster {
    pub char_from: usize,
    pub char_count: usize,
    pub glyph_from: usize,
    pub glyph_count: usize,
}

/// What a place of a line is.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(i32)]
pub enum Kind {
    /// The characters' own glyphs, or nothing drawn that a reader would ask about (white space, a paragraph end).
    Own = 0,
    /// Several characters drawn as one glyph the font gives for them.
    Ligature = 1,
    /// One character drawn with another glyph the font gives for it.
    Alternate = 2,
    /// The glyph of the character's other case (All Caps, small caps a font has no glyphs for).
    Case = 3,
    /// A place holder that draws a glyph put in by its ID (the Glyphs panel).
    GlyphId = 4,
    /// A character and its variation selector.
    Variation = 5,
    /// The own glyph of a character that is not these, with no feature of the font leading there.
    OtherCharacter = 6,
    /// A glyph no character owns and no feature of the font gives for these characters.
    Unexplained = 7,
    /// Characters drawn as the one glyph of what they compose to: a letter and its combining accent.
    Composed = 8,
}

/// One way the font reaches a glyph: the characters, and whether only the 'aalt' feature leads there.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Access<'a> {
    pub chars: &'a [u32],
    pub aalt: bool,
}

/// One cluster with what the font says of it.
#[derive(Clone, Copy, Debug, Default)]
pub struct Place<'a> {
    /// The characters, and their compatibility decomposition (NFKD).
    pub chars: &'a [u32],
    pub chars_kd: &'a [u32],
    /// The glyphs drawn for them.
    pub glyphs: &'a [i32],
    /// Each character's own glyph in the font, set horizontally and vertically.
    pub own: &'a [i32],
    pub own_vertical: &'a [i32],
    /// For each glyph drawn, the character it is the own glyph of (0: none), and the NFKD of them all in order (empty
    /// when one has none).
    pub owners: &'a [u32],
    pub owners_kd: &'a [u32],
    /// How the font reaches the glyph, when one glyph is drawn.
    pub accesses: &'a [Access<'a>],
    /// The owners are the characters by canonical equivalence (their NFD is the same).
    pub canonical: bool,
}

const REPLACEMENT: u32 = 0xFFFD;
const SUBSTITUTE: u32 = 0x1A;
const OBJECT: u32 = 0xFFFC;

/// A character that draws nothing of its own and may stand inside what one glyph draws (Unicode's default ignorables).
pub fn is_unseen(c: u32) -> bool {
    matches!(c,
        0x00AD | 0x034F | 0x061C | 0x115F..=0x1160 | 0x17B4..=0x17B5 | 0x180B..=0x180F | 0x200B..=0x200F
        | 0x202A..=0x202E | 0x2060..=0x206F | 0x3164 | 0xFE00..=0xFE0F | 0xFEFF | 0xFFA0 | 0xFFF0..=0xFFF8
        | 0x1BCA0..=0x1BCA3 | 0x1D173..=0x1D17A | 0xE0000..=0xE0FFF)
}

/// A variation selector.
pub fn is_variation_selector(c: u32) -> bool {
    matches!(c, 0xFE00..=0xFE0F | 0xE0100..=0xE01EF | 0x180B..=0x180D | 0x180F)
}

/// An unseen character that is no variation selector - a discretionary hyphen, a zero width space, a joiner: it draws
/// nothing and changes no glyph. It may stand inside a ligature; after a glyph it is no part of what that glyph draws.
pub fn is_aside(c: u32) -> bool {
    is_unseen(c) && !is_variation_selector(c)
}

/// White space, a control character InDesign gives a meaning (a tab, a page number, an anchor), an inline object: what a
/// ligature never takes in.
pub fn is_white(c: u32) -> bool {
    c < 0x20 || (0x7F..=0x9F).contains(&c) || c == OBJECT || char::from_u32(c).is_some_and(char::is_whitespace)
}

fn is_blank(c: u32) -> bool {
    is_white(c) || is_unseen(c)
}

fn own_at(own: &[i32], at: usize) -> i32 {
    own.get(at).copied().unwrap_or(-1)
}

/// A run's glyphs gathered into what is drawn for which characters. glyphs is the run's, in order; chars, own and
/// own_vertical the run's characters and each one's own glyph in the run's font; space the font's space glyph.
/// A place holder - the space glyph standing for a character that is no white space, straight after a glyph that is not
/// its own character's - is taken into the cluster before it, and is not counted among the glyphs drawn.
/// An unseen character that is no selector (is_aside) is taken only inside a ligature - when a place holder of a
/// character that is seen follows it: after the last glyph of a word of small caps a discretionary hyphen is nothing of
/// that glyph (measured 2026-12-19: there it read the small cap's glyph, and after a plain letter the space glyph it is
/// drawn with).
/// The World-Ready composer maps the glyphs itself (measured 2026-12-23). Of what it shapes together - a letter and its marks, a
/// ligature - the first glyph is mapped to all the characters and each other to the last of them: one place, all its glyphs in
/// it. The space glyph of an unseen character in there is left out. (Set right to left the marks stand before their letter.)
/// A glyph mapped to no character is of the place the next glyph stands at when that is the same - the letter at a line's end,
/// whose hyphen is mapped to it - and else the character's it stands at, when no other glyph is.
pub fn clusters(glyphs: &[RunGlyph], chars: &[u32], own: &[i32], own_vertical: &[i32], space: i32) -> Vec<Cluster> {
    // The glyph at k is a place holder: the space glyph alone for one character that is no white space and whose own
    // glyph is another.
    let holder_at = |k: usize| -> bool {
        let g = glyphs[k];
        g.char_count == 1
            && glyphs.get(k + 1).is_none_or(|next| next.char_from != g.char_from || next.char_count != g.char_count)
            && space >= 0
            && g.gid == space
            && chars.get(g.char_from).is_some_and(|&c| !is_white(c))
            && own_at(own, g.char_from) != space
    };
    let aside_at = |at: usize| -> bool { chars.get(at).is_some_and(|&c| is_aside(c)) };
    // An unseen character's space glyphs, standing in a place of more characters.
    let nothing_in = |place: &Cluster, from: usize, to: usize| -> bool {
        space >= 0
            && glyphs[from..to].iter().all(|g| g.gid == space)
            && (place.char_from..place.char_from + place.char_count).any(|at| chars.get(at).is_some_and(|&c| is_unseen(c)))
    };
    let mut mapped = vec![false; chars.len()];
    for g in glyphs {
        let from = g.char_from.min(chars.len());
        mapped[from..from.saturating_add(g.char_count).min(chars.len())].fill(true);
    }
    let mut out: Vec<Cluster> = Vec::new();
    let mut i = 0;
    while i < glyphs.len() {
        let g = glyphs[i];
        let mut char_count = g.char_count;
        let mut j = i + 1;
        while j < glyphs.len() && glyphs[j].char_from == g.char_from && (char_count == 0 || glyphs[j].char_count == char_count) {
            char_count = glyphs[j].char_count;
            j += 1;
        }
        let mut cluster = Cluster { char_from: g.char_from, char_count, glyph_from: i, glyph_count: j - i };
        if cluster.char_count == 0 && mapped.get(cluster.char_from) == Some(&false) {
            cluster.char_count = 1;
        }
        let end = cluster.char_from + cluster.char_count;
        if let Some(last) = out.last_mut() {
            let last_end = last.char_from + last.char_count;
            if last.char_from < cluster.char_from && cluster.char_from < last_end && end <= last_end {
                if !nothing_in(last, i, j) {
                    last.glyph_count = j - last.glyph_from;
                }
                i = j;
                continue;
            }
        }
        while let Some(&last) = out.last() {
            if last.char_from <= cluster.char_from || last.char_from >= end || last.char_from + last.char_count > end {
                break;
            }
            if !nothing_in(&cluster, last.glyph_from, last.glyph_from + last.glyph_count) {
                cluster.glyph_from = last.glyph_from;
                cluster.glyph_count = j - last.glyph_from;
            }
            out.pop();
        }
        let holder = cluster.glyph_count == 1 && holder_at(i);
        let inside = holder && (!aside_at(g.char_from) || {
            let mut k = j;
            let mut at = g.char_from + 1;
            while k < glyphs.len() && holder_at(k) && glyphs[k].char_from == at && aside_at(at) {
                k += 1;
                at += 1;
            }
            k < glyphs.len() && holder_at(k) && glyphs[k].char_from == at
        });
        let taken = inside
            && out.last().is_some_and(|last| {
                let lead = glyphs[last.glyph_from].gid;
                last.glyph_count == 1
                    && last.char_count >= 1
                    && last.char_from + last.char_count == cluster.char_from
                    && lead >= 0
                    && lead != space
                    && lead != own_at(own, last.char_from)
                    && lead != own_at(own_vertical, last.char_from)
            });
        if taken {
            if let Some(last) = out.last_mut() {
                last.char_count += 1;
            }
        } else {
            out.push(cluster);
        }
        i = j;
    }
    out
}

/// One of the ways the font gives a glyph: the characters it stands for.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Form<'a> {
    pub gid: i32,
    pub chars: &'a [u32],
}

/// A run read again (realigned).
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Realigned {
    /// What is drawn for which characters, the place holders left out. The hyphen of a word broken at the line's end stands
    /// at the character after the run's last.
    pub places: Vec<Cluster>,
    /// The glyphs left over at the end that draw something: no character's.
    pub strays: Vec<usize>,
}

const MOST_CELLS: usize = 4_000_000;
const WIDEST: usize = 256;
const WRONG: u32 = 1000;

/// A run that keeps one glyph for one character; with a hyphen (its glyph, below 0 for none), one more glyph at the last.
fn one_for_one(glyphs: &[RunGlyph], chars: usize, hyphen: i32) -> bool {
    let broken = hyphen >= 0 && glyphs.len() == chars + 1;
    chars > 0
        && (glyphs.len() == chars || broken)
        && glyphs.iter().enumerate().all(|(i, g)| g.char_count == 1 && g.char_from == i.min(chars - 1))
}

/// True when a one-for-one run may have lost place holders (realigned): after a glyph that is not its character's own, one
/// that is the own glyph of a character further on, or no glyph at all (0). The font is asked for its forms only then.
///
/// Measured on InDesign 21.6.1 (2026-12-23, Segoe UI with discretionary ligatures, the Paragraph and the Single-line
/// composer; the World-Ready composer maps the glyphs itself and is right): the ffi, which that font makes in two steps - ff,
/// then ff and i -, is given one place holder of its two. Every glyph after it stands one character too early, and as many
/// places at the run's end keep what was in them: the box of a missing glyph, a space, or the letter that stood there, which
/// is drawn over the line's first one.
pub fn may_be_shifted(glyphs: &[RunGlyph], chars: &[u32], own: &[i32], own_vertical: &[i32], space: i32, hyphen: i32) -> bool {
    if !one_for_one(glyphs, chars.len(), hyphen) || own.len() != chars.len() || own_vertical.len() != chars.len() {
        return false;
    }
    let other = |k: usize| {
        let gid = glyphs[k].gid;
        gid >= 0 && gid != own[k] && gid != own_vertical[k] && gid != space
    };
    let Some(first) = (0..chars.len()).find(|&k| other(k) && glyphs[k].gid != 0) else {
        return false;
    };
    if glyphs.len() > chars.len() && glyphs[chars.len()].gid != hyphen {
        return true;
    }
    let mut later = std::collections::HashSet::new();
    for k in (first + 1..chars.len()).rev() {
        if other(k) && (glyphs[k].gid == 0 || glyphs[k].gid == hyphen || later.contains(&glyphs[k].gid)) {
            return true;
        }
        later.insert(own[k]);
        later.insert(own_vertical[k]);
    }
    false
}

/// A one-for-one run whose place holders InDesign lost (may_be_shifted), read again: which characters each glyph stands for
/// by what the font says of it, the place holders wherever they stand, and the glyphs left over at the end. forms: the ways
/// the font gives the run's glyphs that are not their characters' own. None when that explains no more of the run than the
/// places the wax gives (clusters) do, leaves half as much unexplained, or leaves glyphs over that are not what InDesign leaves
/// there: a font that draws the wrong letter is not explained away.
pub fn realigned(glyphs: &[RunGlyph], chars: &[u32], own: &[i32], own_vertical: &[i32], space: i32, hyphen: i32, forms: &[Form]) -> Option<Realigned> {
    if !one_for_one(glyphs, chars.len(), hyphen) || own.len() != chars.len() || own_vertical.len() != chars.len() {
        return None;
    }
    let mut forms_of: std::collections::HashMap<i32, Vec<&[u32]>> = std::collections::HashMap::new();
    for form in forms.iter().filter(|f| !f.chars.is_empty()) {
        forms_of.entry(form.gid).or_default().push(form.chars);
    }
    let same = |a: u32, b: u32| a == b || upper(&[a]) == upper(&[b]);
    // How many characters from c on a form covers; unseen ones may stand between its own.
    let covers = |form: &[u32], c: usize| -> Option<usize> {
        let mut at = c;
        for (i, &f) in form.iter().enumerate() {
            while i > 0 && chars.get(at).is_some_and(|&x| is_aside(x)) {
                at += 1;
            }
            if !chars.get(at).is_some_and(|&x| same(x, f)) {
                return None;
            }
            at += 1;
        }
        Some(at - c)
    };
    let spans = |gid: i32, c: usize| forms_of.get(&gid).into_iter().flatten().filter_map(move |form| covers(form, c));
    // The glyph says what the character says (the place after the last character is the hyphen's).
    let stands = |gid: i32, c: usize| -> bool {
        if c == chars.len() {
            return gid == hyphen;
        }
        gid == own[c]
            || gid == own_vertical[c]
            || (is_blank(chars[c]) && (gid < 0 || gid == space))
            || chars[c] == SUBSTITUTE
            || chars[c] == REPLACEMENT
            || spans(gid, c).any(|n| n == 1)
    };

    // How many of the wax's own places say something else than their characters.
    let wrong = clusters(glyphs, chars, own, own_vertical, space)
        .iter()
        .filter(|c| {
            let gid = glyphs[c.glyph_from].gid;
            let said = if c.char_count == 1 { stands(gid, c.char_from) } else { spans(gid, c.char_from).any(|n| n == c.char_count) };
            !said || (c.glyph_from + 1..c.glyph_from + c.glyph_count).any(|g| glyphs[g].gid != hyphen)
        })
        .count();
    if wrong == 0 {
        return None;
    }

    // What draws nothing at the end (a paragraph's end) stands where it is.
    let mut end = glyphs.len();
    while end > 0 && glyphs[end - 1].gid < 0 {
        end -= 1;
    }
    // The cheapest way from (glyph 0, character 0) to the last character. The characters are ahead of the glyphs by the place
    // holders still owed: a ligature of n characters owes n - 1.
    let longest = |g: usize| forms_of.get(&glyphs[g].gid).into_iter().flatten().map(|f| f.len() - 1).max().unwrap_or(0);
    let owing: usize = (0..end).map(longest).sum();
    let width = (owing + chars.iter().filter(|&&c| is_aside(c)).count()).min(WIDEST) + 1;
    if owing == 0 || (end + 1).checked_mul(width).is_none_or(|cells| cells > MOST_CELLS) {
        return None;
    }
    const HOLDER: u32 = 0;
    let mut cost = vec![u32::MAX; (end + 1) * width];
    let mut step = vec![HOLDER; (end + 1) * width]; // the characters the glyph before this cell stands for; HOLDER: it is one
    cost[0] = 0;
    let mut best: Option<(u32, usize, usize)> = None;
    for g in 0..=end {
        for owed in 0..width.min(end - g + 1) {
            let so_far = cost[g * width + owed];
            if so_far == u32::MAX {
                continue;
            }
            let c = g + owed;
            if c == end {
                let strays = (g..end).filter(|&k| glyphs[k].gid != space).count() as u32;
                if best.is_none_or(|(least, _, _)| so_far + strays <= least) {
                    best = Some((so_far + strays, g, owed));
                }
                continue;
            }
            let gid = glyphs[g].gid;
            let mut go = |owed: usize, more: u32, by: u32| {
                let cell = (g + 1) * width + owed;
                if so_far + more < cost[cell] {
                    cost[cell] = so_far + more;
                    step[cell] = by;
                }
            };
            go(owed, if stands(gid, c) { 0 } else { WRONG }, 1);
            for n in spans(gid, c) {
                if n > 1 && owed + n - 1 < width && c + n <= end {
                    go(owed + n - 1, 0, n as u32);
                }
            }
            if owed > 0 && gid == space {
                go(owed - 1, 0, HOLDER);
            }
        }
    }
    let (least, stray_from, mut owed) = best?;
    let strays: Vec<usize> = (stray_from..end).filter(|&k| glyphs[k].gid != space).collect();
    // What is left over is no glyph, or what stood at that place before the ligatures were made: its character's own glyph, the
    // hyphen, or the ligature another was made from.
    let left_there = |&k: &usize| {
        let gid = glyphs[k].gid;
        gid == 0 || (k == chars.len() && gid == hyphen) || (k < chars.len() && (gid == own[k] || gid == own_vertical[k] || spans(gid, k).next().is_some()))
    };
    if (least / WRONG) as usize * 2 > wrong || !strays.iter().all(left_there) {
        return None;
    }
    let mut places: Vec<Cluster> = (end..glyphs.len()).rev().map(|g| Cluster { char_from: g, char_count: 1, glyph_from: g, glyph_count: 1 }).collect();
    for g in (0..stray_from).rev() {
        let by = step[(g + 1) * width + owed] as usize;
        if by == HOLDER as usize {
            owed += 1;
        } else {
            owed -= by - 1;
            places.push(Cluster { char_from: g + owed, char_count: by, glyph_from: g, glyph_count: 1 });
        }
    }
    places.reverse();
    Some(Realigned { places, strays })
}

/// True when a cluster has nothing to tell: nothing is drawn, only white space or unseen characters stand there, or every
/// character that is seen is drawn with its own glyph (as set horizontally or vertically). The font need not be asked about it.
pub fn is_plain(chars: &[u32], glyphs: &[i32], own: &[i32], own_vertical: &[i32]) -> bool {
    if chars.is_empty() || glyphs.is_empty() || glyphs.iter().any(|&g| g < 0) {
        return true;
    }
    if chars.len() == 1 && chars[0] == SUBSTITUTE {
        return false;
    }
    if chars.iter().all(|&c| is_blank(c)) {
        return true;
    }
    glyphs.len() == chars.len()
        && glyphs.iter().enumerate().all(|(i, &g)| g == own_at(own, i) || g == own_at(own_vertical, i) || is_unseen(chars[i]))
}

fn seen(chars: &[u32]) -> Vec<u32> {
    chars.iter().copied().filter(|&c| !is_unseen(c)).collect()
}

/// For comparing what a glyph stands for with what is written: unseen characters dropped, and the characters InDesign
/// draws with another's glyph when the font lacks them taken as that one (a hyphen for the non-breaking hyphen).
fn folded(chars: &[u32]) -> Vec<u32> {
    chars
        .iter()
        .copied()
        .filter(|&c| !is_unseen(c))
        .map(|c| match c {
            0x2010 | 0x2011 => 0x2D,
            0x2044 => 0x2F,
            other => other,
        })
        .collect()
}

fn upper(chars: &[u32]) -> Vec<u32> {
    let mut out = Vec::with_capacity(chars.len());
    for &c in chars {
        match char::from_u32(c) {
            Some(ch) => out.extend(ch.to_uppercase().map(|u| if u == '\u{130}' { 'I' as u32 } else { u as u32 })),
            None => out.push(c),
        }
    }
    out
}

fn same_but_case(a: &[u32], b: &[u32]) -> bool {
    upper(&seen(a)) == upper(&seen(b))
}

/// What a cluster is, and which of its accesses says so (None where none does).
pub fn classify(p: &Place) -> (Kind, Option<usize>) {
    if is_plain(p.chars, p.glyphs, p.own, p.own_vertical) {
        return (Kind::Own, None);
    }
    if p.chars.len() == 1 && (p.chars[0] == SUBSTITUTE || p.chars[0] == REPLACEMENT) {
        return (Kind::GlyphId, None);
    }
    let visible = seen(p.chars);
    let several = visible.len() > 1 && p.glyphs.len() == 1;
    if p.glyphs.len() == 1 {
        if p.chars.len() >= 2 && !is_variation_selector(p.chars[0]) && p.chars[1..].iter().all(|&c| is_variation_selector(c)) {
            return (Kind::Variation, None);
        }
        let exact = |a: &Access| a.chars == p.chars;
        let loose = |a: &Access| seen(a.chars) == visible;
        let pick = p.accesses.iter().position(|a| !a.aalt && exact(a))
            .or_else(|| p.accesses.iter().position(|a| !a.aalt && loose(a)))
            .or_else(|| p.accesses.iter().position(|a| exact(a)))
            .or_else(|| p.accesses.iter().position(|a| loose(a)));
        if p.canonical && several {
            return (Kind::Composed, pick);
        }
        if pick.is_some() {
            return (if several { Kind::Ligature } else { Kind::Alternate }, pick);
        }
    }
    let owned = !p.owners.is_empty() && p.owners.len() == p.glyphs.len() && p.owners.iter().all(|&c| c != 0);
    if owned {
        if p.canonical && visible.len() > 1 {
            return (Kind::Composed, None);
        }
        if !p.owners_kd.is_empty() && !p.chars_kd.is_empty() && folded(p.owners_kd) == folded(p.chars_kd) {
            return (if several { Kind::Ligature } else { Kind::Alternate }, None);
        }
        if same_but_case(p.owners, p.chars) {
            return (Kind::Case, None);
        }
        return (Kind::OtherCharacter, None);
    }
    (Kind::Unexplained, None)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn text(s: &str) -> Vec<u32> {
        s.chars().map(|c| c as u32).collect()
    }

    fn one_for_one(gids: &[i32]) -> Vec<RunGlyph> {
        gids.iter().enumerate().map(|(i, &gid)| RunGlyph { gid, char_from: i, char_count: 1 }).collect()
    }

    fn cluster(char_from: usize, char_count: usize, glyph_from: usize, glyph_count: usize) -> Cluster {
        Cluster { char_from, char_count, glyph_from, glyph_count }
    }

    // The World-Ready composer's runs below as measured on InDesign 21.6.1 (2026-12-23).
    fn mapped(glyphs: &[(i32, usize, usize)]) -> Vec<RunGlyph> {
        glyphs.iter().map(|&(gid, char_from, char_count)| RunGlyph { gid, char_from, char_count }).collect()
    }

    #[test]
    fn a_letter_and_its_mark_are_one_place() {
        // Segoe UI: o and a cedilla, x
        let own = [82, 1157, 91];
        let got = clusters(&mapped(&[(82, 0, 2), (1157, 1, 1), (91, 2, 1)]), &[0x6F, 0x327, 0x78], &own, &own, 3);
        assert_eq!(got, vec![cluster(0, 2, 0, 2), cluster(2, 1, 2, 1)]);
        assert!(is_plain(&[0x6F, 0x327], &[82, 1157], &own[..2], &own[..2]));
    }

    #[test]
    fn a_mark_that_stands_before_its_letter_is_of_its_place() {
        // set right to left: the marks stand first in the run
        let own = [10, 11, 12, 13];
        let got = clusters(&mapped(&[(13, 3, 1), (12, 2, 1), (10, 0, 3)]), &[0x5E9, 0x5C1, 0x5B8, 0x5DC], &own, &own, 3);
        assert_eq!(got, vec![cluster(3, 1, 0, 1), cluster(0, 3, 1, 2)]);
    }

    #[test]
    fn the_hyphen_does_not_take_the_place_of_the_letter_before_it() {
        // "affil-" in Arial: the l mapped to no character, the line's hyphen to the l
        let chars = text("affil");
        let own = [68, 73, 73, 76, 79];
        let got = clusters(&mapped(&[(68, 0, 1), (73, 1, 1), (73, 2, 1), (76, 3, 1), (79, 4, 0), (16, 4, 1)]), &chars, &own, &own, 3);
        assert_eq!(got.last(), Some(&cluster(4, 1, 4, 2)));
        // after a ligature, "offi-": the hyphen stands with the ligature's last letter
        let got = clusters(&mapped(&[(80, 0, 1), (271, 1, 3), (14, 3, 1)]), &text("offi"), &[80, 71, 71, 74], &[80, 71, 71, 74], 1);
        assert_eq!(got, vec![cluster(0, 1, 0, 1), cluster(1, 3, 1, 2)]);
    }

    #[test]
    fn a_selector_mapped_with_its_character_has_no_place_of_its_own() {
        let got = clusters(&mapped(&[(0, 0, 2), (3, 1, 1), (0, 2, 1)]), &[0x845B, 0xE0100, 0x98FE], &[0, 0, 0], &[0, 0, 0], 3);
        assert_eq!(got, vec![cluster(0, 2, 0, 1), cluster(2, 1, 2, 1)]);
    }

    #[test]
    fn a_joined_sequence_the_font_has_not_is_plain() {
        // three emoji and the joiners between them in Segoe UI: a box each, the joiners a space
        let chars = [0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467];
        let own = [0, 0, 0, 0, 0];
        let got = clusters(&mapped(&[(0, 0, 0), (3, 0, 0), (0, 0, 5), (3, 4, 1), (0, 4, 1)]), &chars, &own, &own, 3);
        assert_eq!(got, vec![cluster(0, 5, 0, 5)]);
        assert!(is_plain(&chars, &[0, 3, 0, 3, 0], &own, &own));
    }

    #[test]
    fn a_composed_letter_and_one_more_mark_are_composed() {
        // a, a diaeresis, an acute: the glyph of U+00E4 and the acute's
        let chars = [0x61, 0x308, 0x301];
        let p = Place { owners: &[0xE4, 0x301], owners_kd: &chars, canonical: true, ..place(&chars, &[108, 583], &[68, 580, 583]) };
        assert_eq!(classify(&p), (Kind::Composed, None));
    }

    // Minion Pro as measured: o 80, f 71, i 74, c 68, e 70, the space 1, the ffi ligature 271.
    #[test]
    fn a_ligature_of_a_one_for_one_run_takes_its_place_holders() {
        let got = clusters(&one_for_one(&[80, 271, 1, 1, 68, 70]), &text("office"), &[80, 71, 71, 74, 68, 70], &[80, 71, 71, 74, 68, 70], 1);
        assert_eq!(got, vec![cluster(0, 1, 0, 1), cluster(1, 3, 1, 1), cluster(4, 1, 4, 1), cluster(5, 1, 5, 1)]);
    }

    #[test]
    fn two_equal_glyphs_are_two_clusters() {
        let got = clusters(&one_for_one(&[80, 71, 71]), &text("off"), &[80, 71, 71], &[80, 71, 71], 1);
        assert_eq!(got.len(), 3);
    }

    #[test]
    fn a_mapped_run_is_taken_as_the_wax_maps_it() {
        let glyphs = [RunGlyph { gid: 80, char_from: 0, char_count: 1 }, RunGlyph { gid: 271, char_from: 1, char_count: 3 }, RunGlyph { gid: 68, char_from: 4, char_count: 1 }];
        let got = clusters(&glyphs, &text("offic"), &[80, 71, 71, 74, 68], &[80, 71, 71, 74, 68], 1);
        assert_eq!(got, vec![cluster(0, 1, 0, 1), cluster(1, 3, 1, 1), cluster(4, 1, 2, 1)]);
    }

    #[test]
    fn several_glyphs_of_one_character_are_one_cluster() {
        let glyphs = [RunGlyph { gid: 54, char_from: 0, char_count: 1 }, RunGlyph { gid: 54, char_from: 0, char_count: 1 }];
        assert_eq!(clusters(&glyphs, &[0xDF], &[137], &[137], 3), vec![cluster(0, 1, 0, 2)]);
    }

    #[test]
    fn white_space_after_a_substituted_glyph_is_not_taken() {
        // a small cap (302, the a's own 66), then an em space drawn with the space glyph (its own 3025), then a tab
        let got = clusters(&one_for_one(&[302, 1, 1]), &[0x61, 0x2003, 0x09], &[66, 3025, 0], &[66, 3025, 0], 1);
        assert_eq!(got.len(), 3);
    }

    #[test]
    fn a_space_after_a_plain_letter_is_not_taken() {
        let got = clusters(&one_for_one(&[70, 1, 88]), &text("e w"), &[70, 1, 88], &[70, 1, 88], 1);
        assert_eq!(got.len(), 3);
    }

    #[test]
    fn a_letter_drawn_blank_after_a_plain_letter_stands_alone() {
        let got = clusters(&one_for_one(&[70, 1]), &text("eh"), &[70, 73], &[70, 73], 1);
        assert_eq!(got.len(), 2);
    }

    #[test]
    fn a_selector_is_taken() {
        let got = clusters(&one_for_one(&[1481, 1]), &[0x845B, 0xE0100], &[7652, 0], &[7652, 0], 1);
        assert_eq!(got, vec![cluster(0, 2, 0, 1)]);
    }

    #[test]
    fn an_unseen_character_after_a_substituted_glyph_stands_alone() {
        // a small cap c (304, the c's own 68), a discretionary hyphen, a small cap d: the hyphen is nothing of the c's glyph
        let got = clusters(&one_for_one(&[304, 1, 305]), &[0x63, 0xAD, 0x64], &[68, 14, 69], &[68, 14, 69], 1);
        assert_eq!(got.len(), 3);
        // at the run's end, and two of them (a zero width space, a non-joiner)
        let got = clusters(&one_for_one(&[304, 1, 1]), &[0x63, 0x200B, 0x200C], &[68, 0, 0], &[68, 0, 0], 1);
        assert_eq!(got.len(), 3);
    }

    #[test]
    fn an_unseen_character_inside_a_ligature_is_taken() {
        // o, f, a discretionary hyphen, f, i: the ffi ligature at the first f, place holders after it
        let got = clusters(&one_for_one(&[80, 271, 1, 1, 1]), &[0x6F, 0x66, 0xAD, 0x66, 0x69], &[80, 71, 14, 71, 74], &[80, 71, 14, 71, 74], 1);
        assert_eq!(got, vec![cluster(0, 1, 0, 1), cluster(1, 4, 1, 1)]);
        // and one after the ligature's last letter is not
        let got = clusters(&one_for_one(&[277, 1, 1]), &[0x66, 0x69, 0xAD], &[71, 74, 14], &[71, 74, 14], 1);
        assert_eq!(got, vec![cluster(0, 2, 0, 1), cluster(2, 1, 2, 1)]);
    }

    fn place<'a>(chars: &'a [u32], glyphs: &'a [i32], own: &'a [i32]) -> Place<'a> {
        Place { chars, chars_kd: chars, glyphs, own, own_vertical: own, ..Place::default() }
    }

    #[test]
    fn own_glyphs_and_blanks_are_plain() {
        assert_eq!(classify(&place(&[0x68], &[73], &[73])).0, Kind::Own);
        assert_eq!(classify(&place(&[0x2003], &[3], &[3025])).0, Kind::Own);
        assert_eq!(classify(&place(&[0x0D], &[-1], &[0])).0, Kind::Own);
        assert_eq!(classify(&place(&[0x09], &[3], &[0])).0, Kind::Own);
        assert_eq!(classify(&place(&[0xFE00], &[1], &[0])).0, Kind::Own);
    }

    #[test]
    fn a_vertical_form_is_the_characters_own() {
        let p = Place { chars: &[0xFF08], chars_kd: &[0x28], glyphs: &[7900], own: &[700], own_vertical: &[7900], ..Place::default() };
        assert_eq!(classify(&p).0, Kind::Own);
    }

    #[test]
    fn a_ligature_a_feature_gives() {
        let chars = text("ffi");
        let access = [Access { chars: &chars, aalt: false }];
        let p = Place { accesses: &access, owners: &[0], ..place(&chars, &[271], &[71, 71, 74]) };
        assert_eq!(classify(&p), (Kind::Ligature, Some(0)));
    }

    #[test]
    fn a_ligature_that_is_a_character_of_the_font() {
        // Arial: no feature, the glyph is U+FB03's own.
        let chars = text("ffi");
        let p = Place { owners: &[0xFB03], owners_kd: &chars, ..place(&chars, &[4232], &[73, 73, 76]) };
        assert_eq!(classify(&p), (Kind::Ligature, None));
    }

    #[test]
    fn an_alternate_prefers_the_feature_that_is_not_aalt() {
        let chars = text("s");
        let access = [Access { chars: &chars, aalt: true }, Access { chars: &chars, aalt: false }];
        let p = Place { accesses: &access, owners: &[0], ..place(&chars, &[320], &[84]) };
        assert_eq!(classify(&p), (Kind::Alternate, Some(1)));
        let only = [Access { chars: &chars, aalt: true }];
        let p = Place { accesses: &only, owners: &[0], ..place(&chars, &[320], &[84]) };
        assert_eq!(classify(&p), (Kind::Alternate, Some(0)));
    }

    #[test]
    fn a_traditional_form_is_an_alternate_though_another_character_owns_the_glyph() {
        let chars = [0x56FD];
        let access = [Access { chars: &chars, aalt: false }];
        let p = Place { accesses: &access, owners: &[0x570B], owners_kd: &[0x570B], ..place(&chars, &[4467], &[2051]) };
        assert_eq!(classify(&p), (Kind::Alternate, Some(0)));
    }

    #[test]
    fn the_other_case() {
        let p = Place { owners: &[0x43], owners_kd: &[0x43], ..place(&[0x63], &[36], &[68]) };
        assert_eq!(classify(&p).0, Kind::Case);
        let p = Place { owners: &[0x53, 0x53], owners_kd: &[0x53, 0x53], ..place(&[0xDF], &[54, 54], &[137]) };
        assert_eq!(classify(&p).0, Kind::Case);
        let p = Place { owners: &[0x130], owners_kd: &[0x49, 0x307], ..place(&[0x69], &[500], &[76]) };
        assert_eq!(classify(&p).0, Kind::Case);
        // with a soft hyphen taken into the cluster
        let p = Place { owners: &[0x43], owners_kd: &[0x43], ..place(&[0x63, 0xAD], &[36], &[68, 14]) };
        assert_eq!(classify(&p).0, Kind::Case);
    }

    #[test]
    fn another_characters_glyph() {
        // "hn" drawn with the Z caron's glyph, no feature leading there
        let chars = text("hn");
        let p = Place { owners: &[0x17D], owners_kd: &[0x5A, 0x30C], ..place(&chars, &[199], &[73, 79]) };
        assert_eq!(classify(&p), (Kind::OtherCharacter, None));
        // a letter drawn blank
        let p = Place { owners: &[0x20], owners_kd: &[0x20], ..place(&[0x68], &[1], &[73]) };
        assert_eq!(classify(&p).0, Kind::OtherCharacter);
    }

    #[test]
    fn a_ligature_the_font_gives_stays_one_whatever_owns_its_glyph() {
        let chars = text("hn");
        let access = [Access { chars: &chars, aalt: false }];
        let p = Place { accesses: &access, owners: &[0x17D], owners_kd: &[0x5A, 0x30C], ..place(&chars, &[199], &[73, 79]) };
        assert_eq!(classify(&p), (Kind::Ligature, Some(0)));
    }

    #[test]
    fn a_glyph_put_in_by_its_id() {
        assert_eq!(classify(&place(&[0xFFFD], &[300], &[0])).0, Kind::GlyphId);
        assert_eq!(classify(&place(&[0x1A], &[9000], &[0])).0, Kind::GlyphId);
        // the replacement character drawn as the font has it is plain
        assert_eq!(classify(&place(&[0xFFFD], &[412], &[412])).0, Kind::Own);
    }

    #[test]
    fn a_variation_sequence() {
        let p = Place { owners: &[0], ..place(&[0x845B, 0xE0100], &[1481], &[7652, 0]) };
        assert_eq!(classify(&p).0, Kind::Variation);
    }

    #[test]
    fn a_composed_accent_and_a_fallback() {
        let chars = [0x65, 0x301];
        let p = Place { owners: &[0xE9], owners_kd: &chars, canonical: true, ..place(&chars, &[112], &[72, 1171]) };
        assert_eq!(classify(&p), (Kind::Composed, None));
        // a feature of the font that says so is named with it
        let access = [Access { chars: &chars, aalt: false }];
        let p = Place { accesses: &access, ..p };
        assert_eq!(classify(&p), (Kind::Composed, Some(0)));
        // one character and its canonical twin (the Angstrom sign drawn with the A ring's glyph) is no composition
        let p = Place { chars_kd: &[0x41, 0x30A], owners: &[0xC5], owners_kd: &[0x41, 0x30A], canonical: true, ..place(&[0x212B], &[169], &[0]) };
        assert_eq!(classify(&p), (Kind::Alternate, None));
        // the non-breaking hyphen drawn with the hyphen's glyph (its NFKD is U+2010)
        let p = Place { chars_kd: &[0x2010], owners: &[0x2D], owners_kd: &[0x2D], ..place(&[0x2011], &[16], &[0]) };
        assert_eq!(classify(&p), (Kind::Alternate, None));
    }

    #[test]
    fn nothing_explains_it() {
        let p = Place { owners: &[0], ..place(&[0x68], &[900], &[73]) };
        assert_eq!(classify(&p), (Kind::Unexplained, None));
        // an access for other characters does not explain these
        let other = text("x");
        let access = [Access { chars: &other, aalt: false }];
        let p = Place { accesses: &access, owners: &[0], ..place(&[0x68], &[900], &[73]) };
        assert_eq!(classify(&p), (Kind::Unexplained, None));
    }

    #[test]
    fn short_lists_do_not_fault() {
        assert_eq!(classify(&Place::default()).0, Kind::Own);
        let p = Place { chars: &[0x68, 0x6E], chars_kd: &[], glyphs: &[199], own: &[], own_vertical: &[], owners: &[], owners_kd: &[], accesses: &[], canonical: false };
        assert_eq!(classify(&p).0, Kind::Unexplained);
        assert!(clusters(&[RunGlyph { gid: 1, char_from: 9, char_count: 1 }], &[], &[], &[], 1).len() == 1);
    }

    // Segoe UI with discretionary ligatures, as measured: o 82, f 73, i 76, c 70, e 72, l 79, u 88, a 68, n 81, H 43, x 91,
    // j 77, the space 3, the hyphen 16; fi 3513, fl 3514, ff 3515, ffi 3516, ffl 3517. Its ffi leaves one place holder of its
    // two: every glyph after it stands one character too early, and what is left over is drawn at the run's end.
    fn segoe(c: char) -> i32 {
        match c {
            'o' => 82, 'f' => 73, 'i' => 76, 'c' => 70, 'e' => 72, 'l' => 79, 'u' => 88, 'a' => 68, 'n' => 81, 'H' => 43, 'x' => 91,
            'd' => 71, 'j' => 77, 'A' => 36, ' ' => 3, '-' => 16, _ => 0,
        }
    }

    struct Run {
        glyphs: Vec<RunGlyph>,
        chars: Vec<u32>,
        own: Vec<i32>,
    }

    fn run(s: &str, gids: &[i32]) -> Run {
        let chars = text(s);
        let last = chars.len() - 1;
        let glyphs = gids.iter().enumerate().map(|(i, &gid)| RunGlyph { gid, char_from: i.min(last), char_count: 1 }).collect();
        Run { glyphs, own: s.chars().map(segoe).collect(), chars }
    }

    fn segoe_forms<T>(with: impl FnOnce(&[Form]) -> T) -> T {
        let (fi, fl, ff, ffi, ffl, two) = (text("fi"), text("fl"), text("ff"), text("ffi"), text("ffl"), vec![0xFB00, 0x69]);
        with(&[
            Form { gid: 3513, chars: &fi },
            Form { gid: 3514, chars: &fl },
            Form { gid: 3515, chars: &ff },
            Form { gid: 3516, chars: &two },
            Form { gid: 3516, chars: &ffi },
            Form { gid: 3517, chars: &ffl },
        ])
    }

    /// The run read again: what each character is drawn with - "82|3516|||70|72" - and the strays after a "+"; "as it is" for None.
    fn read_again(r: &Run, hyphen: i32) -> String {
        let Some(got) = segoe_forms(|forms| realigned(&r.glyphs, &r.chars, &r.own, &r.own, 3, hyphen, forms)) else {
            return "as it is".to_string();
        };
        assert!(may_be_shifted(&r.glyphs, &r.chars, &r.own, &r.own, 3, hyphen), "the font is asked for it");
        let mut shown = vec![String::new(); r.chars.len() + 1];
        let mut next = 0;
        for c in &got.places {
            assert_eq!(c.char_from, next, "the places follow one another");
            next = c.char_from + c.char_count;
            shown[c.char_from] = r.glyphs[c.glyph_from].gid.to_string();
        }
        if next == r.chars.len() {
            shown.pop();
        }
        let strays: Vec<String> = got.strays.iter().map(|&g| r.glyphs[g].gid.to_string()).collect();
        shown.join("|") + if strays.is_empty() { "" } else { "+" } + &strays.join(",")
    }

    #[test]
    fn a_ligature_short_of_a_place_holder_is_put_right() {
        let r = run("offi ce ff\r", &[82, 3516, 3, 3, 70, 72, 3, 3515, 3, 3, -1]);
        assert_eq!(read_again(&r, -1), "82|3516|||3|70|72|3|3515||-1");
        let r = run("officeoffice\r", &[82, 3516, 3, 70, 72, 82, 3516, 70, 3, 72, 3, 0, -1]);
        assert_eq!(read_again(&r, -1), "82|3516|||70|72|82|3516|||70|72|-1+0");
        let r = run("office fluff affine", &[82, 3516, 3, 70, 72, 3, 3514, 88, 3, 3515, 3, 3, 68, 3516, 81, 3, 72, 3, 0]);
        assert_eq!(read_again(&r, -1), "82|3516|||70|72|3|3514||88|3515||3|68|3516|||81|72+0");
    }

    #[test]
    fn a_first_step_left_over_at_the_end_is_a_stray() {
        // "offix effixe offi": the last places hold the ff the last ffi was made from, a space and the i
        let r = run("offix effixe offi\r", &[82, 3516, 3, 91, 3, 72, 3516, 91, 3, 72, 3, 82, 3516, 3, 3515, 3, 76, -1]);
        assert_eq!(read_again(&r, -1), "82|3516|||91|3|72|3516|||91|72|3|82|3516|||-1+3515,76");
    }

    #[test]
    fn a_letter_left_over_at_the_end_is_a_stray() {
        // "official affinity": the last two places hold what stood there before - a l
        let r = run("office official\r", &[82, 3516, 3, 70, 72, 3, 82, 3516, 70, 3, 76, 68, 79, 3, 79, -1]);
        assert_eq!(read_again(&r, -1), "82|3516|||70|72|3|82|3516|||70|76|68|79|-1+79");
    }

    #[test]
    fn the_hyphen_of_a_broken_word_keeps_its_place() {
        let r = run("official affin", &[82, 3516, 3, 70, 76, 68, 79, 3, 68, 3516, 81, 3, 16, 0, 16]);
        assert_eq!(read_again(&r, 16), "82|3516|||70|76|68|79|3|68|3516|||81|16+0,16");
        let r = run("fo diffi", &[73, 82, 3, 71, 76, 3516, 3, 16, 0]);
        assert_eq!(read_again(&r, 16), "73|82|3|71|76|3516|||16+0");
        // two glyphs at the last character that are no hyphen's: left as they are
        let r = run("fo diffi", &[73, 82, 3, 71, 76, 3516, 3, 16, 0]);
        assert_eq!(read_again(&r, -1), "as it is");
    }

    #[test]
    fn a_ligature_at_the_very_end() {
        let r = run("affi\r", &[68, 3516, 3, 0, -1]);
        assert_eq!(read_again(&r, -1), "68|3516|||-1+0");
    }

    #[test]
    fn a_run_that_is_right_is_left_alone() {
        for (s, gids) in [
            ("fiffle\r", vec![3513, 3, 3517, 3, 3, 72, -1]),
            ("fi fluff", vec![3513, 3, 3, 3514, 3, 88, 3515, 3]),
            ("face", vec![73, 68, 70, 72]),
        ] {
            assert_eq!(read_again(&run(s, &gids), -1), "as it is", "{s}");
        }
        // the World-Ready composer maps a glyph to its characters itself
        let chars = text("offic");
        let own: Vec<i32> = "offic".chars().map(segoe).collect();
        let mapped = [RunGlyph { gid: 82, char_from: 0, char_count: 1 }, RunGlyph { gid: 3516, char_from: 1, char_count: 3 }, RunGlyph { gid: 70, char_from: 4, char_count: 1 }];
        assert!(!may_be_shifted(&mapped, &chars, &own, &own, 3, -1));
        assert!(segoe_forms(|forms| realigned(&mapped, &chars, &own, &own, 3, -1, forms)).is_none());
    }

    #[test]
    fn a_font_that_draws_other_letters_is_not_explained_away() {
        // a font whose glyphs of a and e are each other's, no ligature in the run: a wrong letter stays a wrong letter
        let r = run("face aec", &[73, 72, 70, 68, 3, 72, 68, 70]);
        assert!(segoe_forms(|forms| realigned(&r.glyphs, &r.chars, &r.own, &r.own, 3, -1, forms)).is_none());
        // ... and beside a ligature that has all its place holders
        let r = run("affi ce ec", &[68, 3516, 3, 3, 3, 72, 70, 3, 70, 72]);
        assert!(segoe_forms(|forms| realigned(&r.glyphs, &r.chars, &r.own, &r.own, 3, -1, forms)).is_none());
        // one wrong letter in a shifted run is told as the one it is: the x of "effixe" drawn as an H
        let r = run("effixe", &[72, 3516, 3, 43, 72, 0]);
        assert_eq!(read_again(&r, -1), "72|3516|||43|72+0");
    }

    #[test]
    fn an_unseen_character_inside_a_shifted_ligature() {
        let r = run("of\u{AD}fice", &[82, 3516, 3, 3, 70, 72, 0]);
        assert_eq!(read_again(&r, -1), "82|3516||||70|72+0");
    }

    #[test]
    fn the_space_of_an_unseen_character_in_a_mapped_ligature_is_its_own() {
        // The World-Ready composer, Minion Pro, as measured: "of-fice" with a discretionary hyphen in it - its space glyph is
        // mapped to the ligature's last character - and "in-t", where it is mapped to no character.
        let chars = text("of\u{AD}fi");
        let own = [80, 71, 1, 71, 74];
        let glyphs = [(80, 0, 1), (271, 1, 4), (1, 4, 1)].map(|(gid, char_from, char_count)| RunGlyph { gid, char_from, char_count });
        let got = clusters(&glyphs, &chars, &own, &own, 1);
        assert_eq!(got.iter().map(|c| (c.char_from, c.char_count, c.glyph_from, c.glyph_count)).collect::<Vec<_>>(), [(0, 1, 0, 1), (1, 4, 1, 1)]);
        let chars = text("f\u{AD}\u{AD}i");
        let own = [71, 1, 1, 74];
        let glyphs = [(277, 0, 4), (1, 3, 1), (1, 3, 1)].map(|(gid, char_from, char_count)| RunGlyph { gid, char_from, char_count });
        assert_eq!(clusters(&glyphs, &chars, &own, &own, 1).len(), 1);
        let chars = text("n\u{AD}\u{AD}t");
        let own = [79, 1, 1, 85];
        let glyphs = [(79, 0, 1), (1, 1, 0), (1, 2, 0), (85, 3, 1)].map(|(gid, char_from, char_count)| RunGlyph { gid, char_from, char_count });
        let got = clusters(&glyphs, &chars, &own, &own, 1);
        assert_eq!(got.iter().map(|c| (c.char_from, c.char_count, c.glyph_from)).collect::<Vec<_>>(), [(0, 1, 0), (1, 1, 1), (2, 1, 2), (3, 1, 3)]);
    }

    #[test]
    fn a_glyph_mapped_to_no_character_is_that_of_the_one_it_stands_at() {
        // Sitka Banner, the World-Ready composer: a character the font has not, its box mapped to none.
        let chars = text("0\u{682A}\u{5F0F}x");
        let own = [1022, 0, 0, 201];
        let glyphs = [(1022, 0, 1), (0, 1, 0), (0, 2, 0), (201, 3, 1)].map(|(gid, char_from, char_count)| RunGlyph { gid, char_from, char_count });
        let got = clusters(&glyphs, &chars, &own, &own, 3);
        assert_eq!(got.iter().map(|c| (c.char_from, c.char_count, c.glyph_from)).collect::<Vec<_>>(), [(0, 1, 0), (1, 1, 1), (2, 1, 2), (3, 1, 3)]);
        // ... but not of one another glyph stands for, nor of one the run has not
        let glyphs = [(1022, 0, 1), (16, 0, 0), (16, 4, 0)].map(|(gid, char_from, char_count)| RunGlyph { gid, char_from, char_count });
        assert_eq!(clusters(&glyphs, &chars, &own, &own, 3).iter().map(|c| c.char_count).collect::<Vec<_>>(), [1, 0, 0]);
    }

    /// Numbers that look like chance and are the same in every run.
    struct Chance(u64);

    impl Chance {
        fn below(&mut self, n: usize) -> usize {
            self.0 = self.0.wrapping_mul(6_364_136_223_846_793_005).wrapping_add(1_442_695_040_888_963_407);
            ((self.0 >> 33) as usize) % n
        }
    }

    /// The text as Segoe UI draws it: each glyph and how many characters it stands for.
    fn drawn(s: &str) -> Vec<(i32, usize)> {
        let mut out = Vec::new();
        let mut rest = s;
        while let Some(c) = rest.chars().next() {
            let (gid, n) = [("ffi", 3516), ("ffl", 3517), ("ff", 3515), ("fi", 3513), ("fl", 3514)]
                .iter()
                .find(|(l, _)| rest.starts_with(l))
                .map_or((segoe(c), 1), |&(l, gid)| (gid, l.len()));
            out.push((gid, n));
            rest = &rest[n..];
        }
        out
    }

    #[test]
    fn any_text_that_lost_place_holders_is_put_right() {
        let mut chance = Chance(20_261_223);
        let (mut shifted, mut right) = (0, 0);
        for _ in 0..40_000 {
            let s: String = (0..1 + chance.below(24)).map(|_| ['o', 'f', 'f', 'f', 'i', 'i', 'c', 'e', 'l', 'u', 'a', 'x', ' '][chance.below(13)]).collect();
            let (mut full, mut gids, mut want) = (Vec::new(), Vec::new(), String::new());
            for (gid, n) in drawn(&s) {
                full.push(gid);
                full.extend(vec![3; n - 1]);
                gids.push(gid);
                gids.extend(vec![3; if n == 3 { 1 } else { n - 1 }]);
                want += &format!("{gid}{}", "|".repeat(n));
            }
            want.pop();
            assert_eq!(read_again(&run(&s, &full), -1), "as it is", "{s:?} with all its place holders");
            let lost = s.len() - gids.len();
            gids.extend(vec![0; lost]);
            let got = read_again(&run(&s, &gids), -1);
            if lost == 0 {
                assert_eq!(got, "as it is", "{s:?}");
                right += 1;
            } else {
                assert_eq!(got, format!("{want}+{}", vec!["0"; lost].join(",")), "{s:?} {gids:?}");
                shifted += 1;
            }
        }
        assert!(shifted > 3_000 && right > 3_000, "{shifted} {right}");
    }

    #[test]
    fn any_glyphs_at_all_do_not_fault() {
        let mut chance = Chance(1);
        let mut again = 0;
        for _ in 0..60_000 {
            let s: String = (0..1 + chance.below(14)).map(|_| ['o', 'f', 'i', 'l', ' ', '-', '\u{AD}', '\r'][chance.below(8)]).collect();
            let hyphen = if chance.below(2) == 0 { -1 } else { 16 };
            let n = s.chars().count() + if hyphen < 0 { 0 } else { chance.below(2) };
            let gids: Vec<i32> = (0..n).map(|_| [82, 73, 76, 79, 3, 3, 16, 0, -1, 3513, 3514, 3515, 3516, 3517][chance.below(14)]).collect();
            let r = run(&s, &gids);
            let places = clusters(&r.glyphs, &r.chars, &r.own, &r.own, 3);
            assert!(places.iter().map(|c| c.glyph_count).sum::<usize>() <= n, "{s:?} {gids:?}");
            let Some(got) = segoe_forms(|forms| realigned(&r.glyphs, &r.chars, &r.own, &r.own, 3, hyphen, forms)) else {
                continue;
            };
            again += 1;
            let (mut c, mut g) = (0, 0);
            for place in &got.places {
                assert!(place.char_from == c && place.char_count > 0 && place.glyph_from >= g && place.glyph_count == 1, "{s:?} {gids:?} {got:?}");
                c += place.char_count;
                g = place.glyph_from + 1;
            }
            assert!(c == r.chars.len() || c == r.chars.len() + 1, "{s:?} {gids:?} {got:?}");
            assert!(got.strays.iter().all(|&k| k < n && got.places.iter().all(|p| p.glyph_from != k)), "{s:?} {gids:?} {got:?}");
        }
        assert!(again > 100, "{again}");
    }

    #[test]
    fn short_and_long_runs_do_not_fault() {
        assert!(!may_be_shifted(&[], &[], &[], &[], 3, -1));
        assert!(realigned(&[], &[], &[], &[], 3, -1, &[]).is_none());
        let r = run("office", &[82, 3516, 3, 70, 72, 0]);
        assert!(realigned(&r.glyphs, &r.chars, &[], &[], 3, -1, &[]).is_none());
        // a long line of them: a hundred words, a hundred glyphs too early at its end
        let words = 100;
        let mut gids = Vec::new();
        for _ in 0..words {
            gids.extend([82, 3516, 3, 70, 72, 3]);
        }
        gids.extend(vec![0; words]);
        let r = run(&"office ".repeat(words), &gids);
        let got = segoe_forms(|forms| realigned(&r.glyphs, &r.chars, &r.own, &r.own, 3, -1, forms)).unwrap();
        assert_eq!((got.places.len(), got.strays.len()), (words * 5, words));
    }
}
