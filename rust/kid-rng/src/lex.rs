//! The compact syntax's words. Comments go here, and so does what InDesign lets leak out of one.

#[derive(Clone, Debug, PartialEq)]
pub enum Kind {
    /// A name or a keyword: `element`, `xsd:double`, `x:xmpmeta`, `x:*`.
    Name(String),
    /// A quoted text, its quotes off.
    Text(String),
    /// An operator or a bracket.
    Sign(&'static str),
    End,
}

#[derive(Clone, Debug)]
pub struct Token {
    pub kind: Kind,
    pub line: usize,
}

const SIGNS: [&str; 15] = ["|=", "&=", "{", "}", "(", ")", "|", ",", "&", "?", "*", "+", "=", "-", "["];

fn begins_name(c: char) -> bool {
    c.is_ascii_alphabetic() || c == '_'
}

fn in_name(c: char) -> bool {
    c.is_ascii_alphanumeric() || matches!(c, '_' | '.' | '-')
}

fn name_length(text: &str) -> usize {
    if text.starts_with(begins_name) { text.find(|c| !in_name(c)).unwrap_or(text.len()) } else { 0 }
}

/// Whether a line can stand where a definition may begin.
fn begins_a_definition(line: &str) -> bool {
    let line = line.trim_start();
    if line.starts_with('#') || line.starts_with('}') {
        return true;
    }
    let (name, rest) = line.split_at(name_length(line));
    let rest = rest.trim_start();
    !name.is_empty()
        && (rest.starts_with('=')
            || rest.starts_with("|=")
            || rest.starts_with("&=")
            || match name {
                "include" => rest.starts_with('"'),
                "grammar" | "div" => rest.starts_with('{'),
                "datatypes" | "namespace" | "default" => rest.contains('='),
                _ => false,
            })
}

/// The words of a schema file; what is no part of the syntax is refused, by its line.
pub fn words(text: &str) -> Result<Vec<Token>, String> {
    let text = text.strip_prefix('\u{feff}').unwrap_or(text);
    let mut out: Vec<Token> = Vec::new();
    let (mut at, mut line) = (0, 1);
    // How many brackets stand open, and how many of them are a grammar's own: with no other open, definitions stand here.
    let (mut open, mut grammars) = (0usize, 0usize);
    while let Some(c) = text[at..].chars().next() {
        let rest = &text[at..];
        if c == '\n' {
            line += 1;
            at += 1;
        } else if c.is_whitespace() {
            at += c.len_utf8();
        } else if c == '#' {
            at += rest.find('\n').unwrap_or(rest.len());
            // A help text of several lines is written behind one '#', so its later lines stand bare. Between two
            // definitions nothing but a definition can stand: lines that are none are taken as the comment going on.
            let between = open == grammars
                && match out.last().map(|t| &t.kind) {
                    None | Some(Kind::Name(_) | Kind::Text(_)) => true,
                    Some(Kind::Sign(sign)) => matches!(*sign, "}" | ")" | "?" | "*" | "+" | "{"),
                    Some(Kind::End) => false,
                };
            while between && at < text.len() {
                let next = &text[at + 1..];
                let end = next.find('\n').unwrap_or(next.len());
                if begins_a_definition(&next[..end]) {
                    break;
                }
                at += 1 + end;
                line += 1;
            }
        } else if c == '"' || c == '\'' {
            let body = &rest[1..];
            match body.find([c, '\n']) {
                Some(end) if body[end..].starts_with(c) => {
                    out.push(Token { kind: Kind::Text(body[..end].to_string()), line });
                    at += end + 2;
                }
                _ => return Err(format!("line {line}: a quoted text that does not end on its line")),
            }
        } else if begins_name(c) {
            let mut n = name_length(rest);
            if let Some(after) = rest[n..].strip_prefix(':') {
                n += match name_length(after) {
                    0 if after.starts_with('*') => 2,
                    0 => 0,
                    local => 1 + local,
                };
            }
            out.push(Token { kind: Kind::Name(rest[..n].to_string()), line });
            at += n;
        } else if let Some(sign) = SIGNS.iter().find(|s| rest.starts_with(**s)) {
            match *sign {
                "{" => {
                    grammars += usize::from(open == grammars && out.last().is_some_and(|t| t.kind == Kind::Name("grammar".into())));
                    open += 1;
                }
                "}" => {
                    grammars -= usize::from(open == grammars && open > 0);
                    open = open.saturating_sub(1);
                }
                _ => {}
            }
            out.push(Token { kind: Kind::Sign(sign), line });
            at += sign.len();
        } else {
            return Err(format!("line {line}: \"{c}\" is no part of the syntax this reads"));
        }
    }
    out.push(Token { kind: Kind::End, line });
    Ok(out)
}
