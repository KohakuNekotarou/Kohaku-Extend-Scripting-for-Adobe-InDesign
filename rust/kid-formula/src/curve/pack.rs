//! Paths as a number that changes when any knot does, and as text that reads back to the last bit.

use super::{Knot, Path, Pt};

const BASE64: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

fn fnv(h: &mut u64, bytes: &[u8]) {
    for &byte in bytes {
        *h ^= u64::from(byte);
        *h = h.wrapping_mul(1_099_511_628_211);
    }
}

fn six(knot: &Knot) -> [f64; 6] {
    [knot.into.x, knot.into.y, knot.at.x, knot.at.y, knot.out.x, knot.out.y]
}

/// A number that changes when any knot does (FNV-1a over every number, each path's closed mark and the counts).
pub fn hash(paths: &[Path]) -> u64 {
    let mut h: u64 = 14_695_981_039_346_656_037;
    fnv(&mut h, &(paths.len() as u64).to_le_bytes());
    for path in paths {
        fnv(&mut h, &[u8::from(path.closed)]);
        fnv(&mut h, &(path.knots.len() as u64).to_le_bytes());
        for knot in &path.knots {
            for value in six(knot) {
                fnv(&mut h, &value.to_le_bytes());
            }
        }
    }
    h
}

/// What paths are known again by, also when all of them together were made larger or smaller evenly, or moved: how many
/// knots each has and which are closed, the middle of all their points, and sums of how far the points are from it, every
/// point with a weight of its own. One point elsewhere changes the sums each in its own way; a size is one factor in all.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Likeness {
    pub frame: u64,
    pub middle: Pt,
    pub sums: [f64; 8],
}

/// How far a sum may be off, of the size of them all: well over what is lost when an item is made larger or its document
/// is written as text, and well under a thousandth of a point in a drawing of a thousand.
const ALIKE: f64 = 1.0e-9;

/// What is no distance, in points.
const STILL: f64 = 1.0e-7;

/// The weight of a point in one of the four sums: from -1 to 1, and the same every time (splitmix64).
fn weight(point: usize, sum: usize) -> f64 {
    let mut z = ((point as u64) * 4 + sum as u64 + 1).wrapping_mul(0x9e37_79b9_7f4a_7c15);
    z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9);
    z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb);
    ((z ^ (z >> 31)) >> 11) as f64 / (1u64 << 52) as f64 - 1.0
}

pub fn likeness(paths: &[Path]) -> Likeness {
    let mut like = Likeness { frame: 14_695_981_039_346_656_037, ..Likeness::default() };
    for path in paths {
        fnv(&mut like.frame, &[u8::from(path.closed)]);
        fnv(&mut like.frame, &(path.knots.len() as u64).to_le_bytes());
    }
    let points: Vec<Pt> = paths.iter().flat_map(|path| &path.knots).flat_map(|knot| [knot.into, knot.at, knot.out]).collect();
    if points.is_empty() {
        return like;
    }
    let many = points.len() as f64;
    like.middle = Pt::new(points.iter().map(|p| p.x).sum::<f64>() / many, points.iter().map(|p| p.y).sum::<f64>() / many);
    for (i, point) in points.iter().enumerate() {
        for sum in 0..4 {
            let weight = weight(i, sum);
            like.sums[sum] += weight * (point.x - like.middle.x);
            like.sums[sum + 4] += weight * (point.y - like.middle.y);
        }
    }
    like
}

impl Likeness {
    /// As a word for a label: sixteen hexadecimal digits a number.
    pub fn word(&self) -> String {
        let numbers = [self.middle.x, self.middle.y].into_iter().chain(self.sums).map(f64::to_bits);
        std::iter::once(self.frame).chain(numbers).map(|bits| format!("{bits:016x}")).collect()
    }

    fn is_one_place(&self) -> bool {
        self.sums.iter().all(|sum| sum.abs() <= STILL)
    }

    /// What word wrote, read back.
    pub fn from_word(word: &[u8]) -> Option<Likeness> {
        let (words, rest) = word.as_chunks::<16>();
        let mut bits = [0u64; 11];
        if words.len() != bits.len() || !rest.is_empty() || !word.iter().all(u8::is_ascii_hexdigit) {
            return None;
        }
        for (into, digits) in bits.iter_mut().zip(words) {
            *into = u64::from_str_radix(std::str::from_utf8(digits).ok()?, 16).ok()?;
        }
        let [frame, x, y, sums @ ..] = bits;
        Some(Likeness { frame, middle: Pt::new(f64::from_bits(x), f64::from_bits(y)), sums: sums.map(f64::from_bits) })
    }

    /// How the paths of `now` come from these: [s, x, y], every point p being s p + (x, y) now - [1, 0, 0] when they are the
    /// same. None when they are other paths: a point elsewhere, wider and not as much higher, turned over.
    pub fn grown(&self, now: &Likeness) -> Option<[f64; 3]> {
        // All the points in one place, before and now: moved at most, and no size to read.
        if self.frame == now.frame && self.is_one_place() && now.is_one_place() {
            let moved = |a: f64, b: f64| if (b - a).abs() <= STILL { 0.0 } else { b - a };
            return Some([1.0, moved(self.middle.x, now.middle.x), moved(self.middle.y, now.middle.y)]);
        }
        let size = self.sums.iter().map(|sum| sum * sum).sum::<f64>();
        let scale = self.sums.iter().zip(&now.sums).map(|(a, b)| a * b).sum::<f64>() / size;
        if self.frame != now.frame || !scale.is_finite() || scale <= 0.0 {
            return None;
        }
        let off = ALIKE * scale * size.sqrt();
        if self.sums.iter().zip(&now.sums).any(|(a, b)| (b - scale * a).abs() > off) {
            return None;
        }
        let scale = if (scale - 1.0).abs() <= ALIKE { 1.0 } else { scale };
        let moved = |a: f64, b: f64| if scale == 1.0 && (b - a).abs() <= STILL { 0.0 } else { b - scale * a };
        Some([scale, moved(self.middle.x, now.middle.x), moved(self.middle.y, now.middle.y)])
    }
}

/// `paths` as text that unpack reads back to the last bit - for a label.
pub fn pack(paths: &[Path]) -> Vec<u8> {
    let mut bytes: Vec<u8> = Vec::new();
    bytes.extend_from_slice(b"KP1");
    bytes.extend_from_slice(&(paths.len() as u32).to_le_bytes());
    for path in paths {
        bytes.push(u8::from(path.closed));
        bytes.extend_from_slice(&(path.knots.len() as u32).to_le_bytes());
        for knot in &path.knots {
            bytes.extend_from_slice(&knot.kind.to_le_bytes());
            for value in six(knot) {
                bytes.extend_from_slice(&value.to_le_bytes());
            }
        }
    }
    let mut text = Vec::with_capacity(bytes.len().div_ceil(3) * 4);
    for chunk in bytes.chunks(3) {
        let left = chunk.len();
        let v = (u32::from(chunk[0]) << 16) | (u32::from(chunk.get(1).copied().unwrap_or(0)) << 8) | u32::from(chunk.get(2).copied().unwrap_or(0));
        text.push(BASE64[(v >> 18) as usize & 63]);
        text.push(BASE64[(v >> 12) as usize & 63]);
        text.push(if left > 1 { BASE64[(v >> 6) as usize & 63] } else { b'=' });
        text.push(if left > 2 { BASE64[v as usize & 63] } else { b'=' });
    }
    text
}

/// What pack wrote, read back. None when the text is none of pack's: not base64, cut short, a number that is none, or
/// something left over.
pub fn unpack(text: &[u8]) -> Option<Vec<Path>> {
    if !text.len().is_multiple_of(4) {
        return None;
    }
    let mut bytes: Vec<u8> = Vec::with_capacity(text.len() / 4 * 3);
    for (i, quad) in text.chunks(4).enumerate() {
        let last = (i + 1) * 4 == text.len();
        let mut v: u32 = 0;
        let mut pad = 0;
        for (k, &c) in quad.iter().enumerate() {
            if c == b'=' {
                if !last || k < 2 {
                    return None;
                }
                pad += 1;
                v <<= 6;
                continue;
            }
            if pad != 0 {
                return None;
            }
            v = (v << 6) | BASE64.iter().position(|&letter| letter == c)? as u32;
        }
        bytes.push((v >> 16) as u8);
        if pad < 2 {
            bytes.push((v >> 8) as u8);
        }
        if pad < 1 {
            bytes.push(v as u8);
        }
    }
    let mut at: usize = 0;
    let mut take = |n: usize| -> Option<&[u8]> {
        let taken = bytes.get(at..at.checked_add(n)?)?;
        at += n;
        Some(taken)
    };
    if take(3)? != b"KP1" {
        return None;
    }
    let count = u32::from_le_bytes(take(4)?.try_into().ok()?);
    if count > 100_000 {
        return None;
    }
    let mut paths = Vec::new();
    for _ in 0..count {
        let closed = take(1)?[0];
        if closed > 1 {
            return None;
        }
        let knots = u32::from_le_bytes(take(4)?.try_into().ok()?) as usize;
        let mut path = Path { knots: Vec::new(), closed: closed != 0 };
        // (Fifty-two bytes a knot: what is not there to be read is not made room for.)
        let rest = take(knots.checked_mul(52)?)?;
        for record in rest.as_chunks::<52>().0 {
            let kind = i32::from_le_bytes(record[..4].try_into().ok()?);
            let mut values = [0.0f64; 6];
            for (value, eight) in values.iter_mut().zip(record[4..].as_chunks::<8>().0) {
                *value = f64::from_le_bytes(*eight);
                if !value.is_finite() {
                    return None;
                }
            }
            path.knots.push(Knot { into: Pt::new(values[0], values[1]), at: Pt::new(values[2], values[3]), out: Pt::new(values[4], values[5]), kind });
        }
        paths.push(path);
    }
    if at != bytes.len() {
        return None;
    }
    Some(paths)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn paths_are_known_again_when_they_are_made_larger_or_moved() {
        let knot = |x: f64, y: f64| Knot { into: Pt::new(x - 3.0, y + 1.0), at: Pt::new(x, y), out: Pt::new(x + 3.0, y - 1.0), kind: 0 };
        let paths = vec![
            Path { knots: (0..500).map(|i| knot(f64::from(i) * 1.7 - 200.0, f64::from(i % 7) * 31.0)).collect(), closed: true },
            Path { knots: vec![knot(0.1, 1.0 / 3.0), knot(9.0, 9.0)], closed: false },
        ];
        let mapped = |s: f64, t: f64, x: f64, y: f64| {
            let to = |p: Pt| Pt::new(p.x * s + x, p.y * t + y);
            paths.iter().map(|path| Path { knots: path.knots.iter().map(|k| Knot { into: to(k.into), at: to(k.at), out: to(k.out), kind: k.kind }).collect(), closed: path.closed }).collect::<Vec<_>>()
        };
        let was = likeness(&paths);
        assert_eq!(was.grown(&was), Some([1.0, 0.0, 0.0]));
        assert_eq!(Likeness::from_word(was.word().as_bytes()), Some(was));
        assert_eq!(Likeness::from_word(&was.word().as_bytes()[1..]), None);
        assert_eq!(Likeness::from_word(was.word().replace('0', "+").as_bytes()), None);
        for (s, x, y) in [(1.5, 0.0, 0.0), (1.0, 40.0, -3.0), (0.01, 7000.0, 1.0), (3.0, -20.0, 20.0)] {
            let [scale, right, down] = was.grown(&likeness(&mapped(s, s, x, y))).unwrap();
            assert!((scale - s).abs() < 1.0e-9 && (right - x).abs() < 1.0e-6 && (down - y).abs() < 1.0e-6, "{s} {x} {y}");
        }
        for (s, t) in [(1.5, 1.0), (1.5, 1.5001), (-1.0, 1.0), (-1.0, -1.0), (0.0, 0.0)] {
            assert_eq!(was.grown(&likeness(&mapped(s, t, 0.0, 0.0))), None, "{s} {t}");
        }
        let mut other = paths.clone();
        other[0].knots[250].at.x += 0.001;
        assert_eq!(was.grown(&likeness(&other)), None);
        other = paths.clone();
        other[1].closed = true;
        assert_eq!(was.grown(&likeness(&other)), None);
        other = paths.clone();
        other[0].knots.pop();
        assert_eq!(was.grown(&likeness(&other)), None);
        assert_eq!(likeness(&[]).grown(&likeness(&[])), Some([1.0, 0.0, 0.0]));
        let dot = |x: f64, y: f64| likeness(&[Path { knots: vec![Knot { into: Pt::new(x, y), at: Pt::new(x, y), out: Pt::new(x, y), kind: 0 }], closed: false }]);
        assert_eq!(dot(0.1, 1.0 / 3.0).grown(&dot(0.1, 1.0 / 3.0)), Some([1.0, 0.0, 0.0]));
        assert_eq!(dot(1.0, 2.0).grown(&dot(4.0, 0.0)), Some([1.0, 3.0, -2.0]));
        assert_eq!(dot(1.0, 2.0).grown(&was), None);
    }

    #[test]
    fn packed_and_read_back() {
        let knot = |x: f64, kind: i32| Knot { into: Pt::new(x - 1.0, 0.5), at: Pt::new(x, 1.0 / 3.0), out: Pt::new(x + 1.0, -0.0), kind };
        let paths = vec![Path { knots: vec![knot(0.0, -1), knot(2.5, 7), knot(1e300, 0)], closed: true }, Path { knots: vec![knot(9.0, 3)], closed: false }, Path::default()];
        let text = pack(&paths);
        assert_eq!(unpack(&text), Some(paths.clone()));
        assert_ne!(hash(&paths), hash(&paths[..2]));
        assert_eq!(hash(&[]), {
            let mut h = 14_695_981_039_346_656_037u64;
            fnv(&mut h, &[0; 8]);
            h
        });
        assert_eq!(pack(&[]), b"S1AxAAAAAA==");
        assert_eq!(unpack(b"S1AxAAAAAA=="), Some(Vec::new()));
        for bad in [&b"S1AxAAAAAA="[..], b"S1AxAAAAAA=A", b"S1AyAAAAAA==", b"S1Ax AAAAA==", b"=1AxAAAAAA==", b"S1AxAAAAAAAA", b"S1AxAQAAAA=="] {
            assert_eq!(unpack(bad), None);
        }
        let mut cut = text.clone();
        cut.truncate(cut.len() - 4);
        assert_eq!(unpack(&cut), None);
    }
}
