//! Your own modules: a small language, its checker, and the translation into what the client runs (yorune_own_26_71.c).
//! One module is one text file in %LOCALAPPDATA%\Yorune\MyModules.

use crate::offsets::Offsets;
use std::collections::BTreeMap;

pub const MOST: usize = 12;
const EVENTS: [&str; 6] = ["tick", "start", "stop", "draw", "move", "attack"];
const FORMAT: u32 = 1;

#[derive(Clone, PartialEq, Debug)]
pub struct Problem {
    /// from 1
    pub line: usize,
    pub text: String,
}

#[derive(Clone, PartialEq, Debug)]
pub struct Setting {
    pub name: String,
    pub tip: String,
    pub number: bool,
    pub value: f32,
    pub low: f32,
    pub high: f32,
}

#[derive(Clone, Debug, Default)]
pub struct Program {
    pub name: String,
    pub about: String,
    pub category: usize,
    pub settings: Vec<Setting>,
    vars: Vec<String>,
    start: [Option<u32>; 6],
    code: Vec<u8>,
    texts: Vec<u8>,
}

impl Program {
    pub fn events(&self) -> impl Iterator<Item = &'static str> + '_ {
        EVENTS.iter().zip(&self.start).filter(|(_, s)| s.is_some()).map(|(e, _)| *e)
    }
    pub fn size(&self) -> usize {
        self.code.len() + self.texts.len()
    }
}

// ---- what the client can do: the order is the same there ----------------------------------------------------------------

#[derive(Clone, Copy, PartialEq)]
enum Arg {
    Number,
    /// a key: "R", "SPACE"
    Key,
    /// a name of a block or item: "diamond_ore"
    Name,
    /// "red" or "#FF8800"
    Colour,
    /// words with {values} in them
    Words,
}
use Arg::*;

pub struct Help {
    pub name: &'static str,
    pub how: &'static str,
    pub about: &'static str,
}

/// name, what it takes, how it is written, what it does
const FUNCTIONS: [(&str, &[Arg], &str, &str); 33] = [
    ("key", &[Key], "key(\"R\")", "Is this key held down? Letters, numbers, SPACE, SHIFT, CTRL, ALT, TAB, F1 to F12, the arrows."),
    ("mouse", &[], "mouse()", "Is the left mouse button held down?"),
    ("abs", &[Number], "abs(x)", "Without its minus sign."),
    ("min", &[Number, Number], "min(a, b)", "The smaller one."),
    ("max", &[Number, Number], "max(a, b)", "The bigger one."),
    ("floor", &[Number], "floor(x)", "The whole number below it. floor(player.x) is the block you are in."),
    ("round", &[Number], "round(x)", "The nearest whole number."),
    ("sqrt", &[Number], "sqrt(x)", "Square root."),
    ("sin", &[Number], "sin(degrees)", "Sine, in degrees."),
    ("cos", &[Number], "cos(degrees)", "Cosine, in degrees."),
    ("random", &[Number, Number], "random(1, 6)", "Some number between the two."),
    ("near", &[Number], "near(6)", "Finds the nearest player or mob that close. Then target.x, target.health and so on are about that one."),
    ("block", &[Number, Number, Number], "block(x, y, z) == \"stone\"", "Which block is there?"),
    ("held", &[], "held() == \"diamond_sword\"", "What do you hold?"),
    ("count", &[Name], "count(\"torch\")", "How many of these you have in your inventory."),
    ("attack", &[], "attack()", "Hits the target of near(). In \"when tick\" only."),
    ("swing", &[], "swing()", "Swings your arm."),
    ("say", &[Words], "say \"Hello {player.health}\"", "Shows a message at the edge of the screen."),
    ("print", &[Words], "print \"x is {player.x}\"", "Writes a line into the console below, to see what is going on."),
    ("text", &[Number, Number, Words, Number, Colour], "text(10, 10, \"Hi\", 1, \"white\")", "Writes on the screen: x, y, words, size, colour. In \"when draw\" only."),
    ("box", &[Number, Number, Number, Number, Colour], "box(10, 10, 50, 5, \"#FF5533\")", "A filled box: x, y, width, height, colour. In \"when draw\" only."),
    ("jump", &[], "jump()", "Jumps."),
    ("sprint", &[], "sprint()", "Sprints. In \"when move\" only."),
    ("float", &[Number], "float(address)", "The number with a point that is stored at an address."),
    ("int", &[Number], "int(address)", "The whole number that is stored at an address."),
    ("byte", &[Number], "byte(address)", "The small number, 0 to 255, that is stored at an address."),
    ("pointer", &[Number], "pointer(address)", "The address that is stored at an address."),
    ("set_float", &[Number, Number], "set_float(address, 1.5)", "Changes the number with a point at an address."),
    ("set_int", &[Number, Number], "set_int(address, 5)", "Changes the whole number at an address."),
    ("set_byte", &[Number, Number], "set_byte(address, 1)", "Changes the small number at an address."),
    ("solid", &[Number, Number, Number], "solid(x, y, z)", "Is there anything but air?"),
    ("face", &[Number, Number, Number], "face(target.x, target.y + 1.5, target.z)", "Turns you towards a place."),
    ("distance", &[Number, Number, Number], "distance(x, y, z)", "How far away a place is from your eyes."),
];
const SAY: usize = 17;
const PRINT: usize = 18;
/// Where these only work.
const ONLY: [(&str, &str); 4] = [("attack", "tick"), ("text", "draw"), ("box", "draw"), ("sprint", "move")];

/// name, may be changed, what it is
const FIELDS: [(&str, bool, &str); 33] = [
    ("player.x", false, "Where you are, east and west."),
    ("player.y", false, "Where your feet are, up and down."),
    ("player.z", false, "Where you are, north and south."),
    ("player.vx", true, "Your speed east. Blocks per tick: walking is about 0.22."),
    ("player.vy", true, "Your speed up. A jump is 0.42."),
    ("player.vz", true, "Your speed south."),
    ("player.yaw", true, "Which way you look, in degrees: 0 is south, 90 is west."),
    ("player.pitch", true, "How far you look down, -90 to 90."),
    ("player.health", false, "Your health, 20 is full."),
    ("player.ground", false, "Do you stand on something?"),
    ("player.water", false, "Are you in water?"),
    ("player.hurt", false, "10 when you were just hurt, then down to 0."),
    ("player.ticks", false, "Counts up 20 times a second."),
    ("player.slot", true, "Your chosen hotbar slot, 1 to 9."),
    ("player.address", false, "Where the game keeps you. Add an offset to it."),
    ("target.found", false, "Did near() find anyone?"),
    ("target.distance", false, "How far away the target is."),
    ("target.x", false, "Where it is, east and west."),
    ("target.y", false, "Where its feet are."),
    ("target.z", false, "Where it is, north and south."),
    ("target.health", false, "Its health."),
    ("target.hurt", false, "10 when it was just hurt, then down to 0. It can't be hurt again before that."),
    ("target.player", false, "Is it a player?"),
    ("target.address", false, "Where the game keeps it."),
    ("target.type", false, "The number of its kind. 319 is a player."),
    ("time", false, "Seconds, with a point."),
    ("game.address", false, "Where the game's program begins. Add an address offset to it."),
    ("client.address", false, "Where the client begins."),
    ("screen.width", false, "How wide the screen is. In \"when draw\" only."),
    ("screen.height", false, "How high the screen is. In \"when draw\" only."),
    ("menu", false, "Is a menu or the chat open?"),
    ("move.ahead", true, "Your keys: 1 is ahead, -1 is back. In \"when move\" only."),
    ("move.left", true, "Your keys: 1 is left, -1 is right. In \"when move\" only."),
];

const COLOURS: [(&str, u32); 14] = [
    ("white", 0xFFFFFF), ("black", 0x15120F), ("red", 0xE5383B), ("orange", 0xFF7A2F), ("yellow", 0xFFD23F), ("green", 0x3FBF6B), ("blue", 0x3A86FF),
    ("light_blue", 0x5CC8F5), ("purple", 0x9B5DE5), ("pink", 0xFF7EB6), ("grey", 0x8A8580), ("gray", 0x8A8580), ("brown", 0x8B5E3C), ("coral", 0xFF6B4A),
];

const KEYS: [(&str, u8); 26] = [
    ("SPACE", 0x20), ("SHIFT", 0x10), ("CTRL", 0x11), ("ALT", 0x12), ("TAB", 0x09), ("ENTER", 0x0D), ("BACKSPACE", 0x08), ("LEFT", 0x25), ("UP", 0x26), ("RIGHT", 0x27), ("DOWN", 0x28),
    ("INSERT", 0x2D), ("DELETE", 0x2E), ("HOME", 0x24), ("END", 0x23), ("PAGEUP", 0x21), ("PAGEDOWN", 0x22), ("CAPSLOCK", 0x14), (",", 0xBC), (".", 0xBE), ("-", 0xBD), ("+", 0xBB), (";", 0xBA), ("/", 0xBF), ("[", 0xDB), ("]", 0xDD),
];

const WORDS: [&str; 23] = ["name", "about", "category", "number", "switch", "from", "to", "on", "off", "when", "if", "else", "end", "while", "repeat", "stop", "and", "or", "not", "true", "false", "offset", "leave"];

pub fn functions() -> Vec<Help> {
    let mut all: Vec<Help> = FUNCTIONS.iter().map(|f| Help { name: f.0, how: f.2, about: f.3 }).collect();
    all.push(Help { name: "offset", how: "offset(\"Actor.state\")", about: "One of the values on the Offsets page. It stays right when the client is made for a new version of the game." });
    all
}
pub fn fields() -> Vec<Help> {
    FIELDS.iter().map(|f| Help { name: f.0, how: if f.1 { "you can change it" } else { "" }, about: f.2 }).collect()
}
/// For colouring the text: a word of the language, something it can do, or a value.
pub fn sort_of(word: &str) -> Option<u8> {
    if WORDS.contains(&word) || EVENTS.contains(&word) {
        Some(0)
    } else if FUNCTIONS.iter().any(|f| f.0 == word) {
        Some(1)
    } else if FIELDS.iter().any(|f| f.0 == word || f.0.split('.').next() == Some(word)) {
        Some(2)
    } else {
        None
    }
}

// ---- ops, as in yorune_own_26_71.c -----------------------------------------------------------------------------------------

mod op {
    pub const END: u8 = 0;
    pub const NUM: u8 = 1;
    pub const VAR: u8 = 2;
    pub const SET: u8 = 3;
    pub const SETTING: u8 = 4;
    pub const GET: u8 = 5;
    pub const PUT: u8 = 6;
    pub const ADD: u8 = 7;
    pub const SUB: u8 = 8;
    pub const MUL: u8 = 9;
    pub const DIV: u8 = 10;
    pub const MOD: u8 = 11;
    pub const LT: u8 = 12;
    pub const LE: u8 = 13;
    pub const GT: u8 = 14;
    pub const GE: u8 = 15;
    pub const EQ: u8 = 16;
    pub const NE: u8 = 17;
    pub const NOT: u8 = 18;
    pub const NEG: u8 = 19;
    pub const JMP: u8 = 20;
    pub const JZ: u8 = 21;
    pub const CALL: u8 = 22;
    pub const POP: u8 = 23;
    pub const CLEAR: u8 = 24;
    pub const LIT: u8 = 25;
    pub const SHOW: u8 = 26;
    pub const LINE: u8 = 27;
    pub const BOOL: u8 = 28;
}

fn hash(s: &str) -> u32 {
    s.bytes().fold(0x811C_9DC5, |h, b| (h ^ u32::from(b)).wrapping_mul(0x0100_0193))
}

// ---- words and signs ----------------------------------------------------------------------------------------------------------

#[derive(Clone, PartialEq, Debug)]
enum Token {
    Num(f64),
    Str(String),
    Word(String),
    Sign(&'static str),
}

fn split(line: &str) -> Result<Vec<Token>, String> {
    const SIGNS: [&str; 20] = ["==", "!=", "<=", ">=", "+=", "-=", "*=", "/=", "<", ">", "=", "+", "-", "*", "/", "%", "(", ")", ",", "~"];
    let mut out = Vec::new();
    let mut rest = line.trim_start();
    while let Some(c) = rest.chars().next() {
        if c == '#' {
            break;
        }
        if c == '"' {
            // between { and } there may be quotes too: "Only {count("torch")} left"
            let mut open = false;
            let whole = rest[1..].char_indices().find(|(_, c)| {
                open = if *c == '{' { true } else if *c == '}' { false } else { open };
                *c == '"' && !open
            });
            let end = whole.map(|w| w.0).or_else(|| rest[1..].find('"')).ok_or("The closing \" is missing")?;
            out.push(Token::Str(rest[1..=end].to_owned()));
            rest = &rest[end + 2..];
        } else if c.is_ascii_digit() || c == '.' && rest[1..].starts_with(|c: char| c.is_ascii_digit()) {
            let hex = rest.len() > 2 && rest[..2].eq_ignore_ascii_case("0x");
            let n = if hex { 2 + rest[2..].find(|c: char| !c.is_ascii_hexdigit()).unwrap_or(rest.len() - 2) } else { rest.find(|c: char| !c.is_ascii_digit() && c != '.').unwrap_or(rest.len()) };
            let v = if hex { u64::from_str_radix(&rest[2..n], 16).ok().map(|v| v as f64) } else { rest[..n].parse().ok() };
            out.push(Token::Num(v.ok_or_else(|| format!("\"{}\" is not a number", &rest[..n]))?));
            rest = &rest[n..];
        } else if c.is_alphabetic() || c == '_' {
            let n = rest.find(|c: char| !c.is_alphanumeric() && c != '_' && c != '.').unwrap_or(rest.len());
            out.push(Token::Word(rest[..n].trim_end_matches('.').to_owned()));
            rest = &rest[n..];
        } else if let Some(s) = SIGNS.iter().find(|s| rest.starts_with(**s)) {
            out.push(Token::Sign(s));
            rest = &rest[s.len()..];
        } else {
            return Err(format!("\"{c}\" does not belong here"));
        }
        rest = rest.trim_start();
    }
    Ok(out)
}

/// How many letters have to change to make one word the other.
fn apart(a: &str, b: &str) -> usize {
    let (a, b): (Vec<char>, Vec<char>) = (a.to_lowercase().chars().collect(), b.to_lowercase().chars().collect());
    let mut row: Vec<usize> = (0..=b.len()).collect();
    for i in 1..=a.len() {
        let mut last = row[0];
        row[0] = i;
        for j in 1..=b.len() {
            let now = (last + usize::from(a[i - 1] != b[j - 1])).min(row[j] + 1).min(row[j - 1] + 1);
            last = std::mem::replace(&mut row[j], now);
        }
    }
    row[b.len()]
}

fn meant<'a>(word: &str, all: impl Iterator<Item = &'a str>) -> String {
    all.map(|w| (apart(word, w), w)).min().filter(|(d, w)| *d <= 1 + w.len() / 4).map_or(String::new(), |(_, w)| format!(". Did you mean \"{w}\"?"))
}

// ---- the checker, which writes the program at the same time -----------------------------------------------------------------

enum Block {
    If { next: Option<usize>, ends: Vec<usize> },
    /// "while" and "repeat"
    Loop { top: usize, out: usize },
}

struct Maker<'a> {
    p: Program,
    offsets: &'a Offsets,
    event: usize,
    blocks: Vec<(usize, Block)>,
    /// used, but never given a value: name -> line
    read: BTreeMap<String, usize>,
    written: Vec<String>,
    tokens: Vec<Token>,
    at: usize,
    hidden: usize,
}

type Done<T = ()> = Result<T, String>;

impl Maker<'_> {
    fn byte(&mut self, b: u8) {
        self.p.code.push(b);
    }
    fn number(&mut self, v: f64) {
        self.byte(op::NUM);
        self.p.code.extend(v.to_le_bytes());
    }
    /// A jump whose goal is not known yet.
    fn jump(&mut self, how: u8) -> usize {
        self.byte(how);
        self.p.code.extend([0; 4]);
        self.p.code.len() - 4
    }
    fn land(&mut self, at: usize) {
        let here = self.p.code.len() as u32;
        self.p.code[at..at + 4].copy_from_slice(&here.to_le_bytes());
    }
    fn back(&mut self, how: u8, to: usize) {
        self.byte(how);
        self.p.code.extend((to as u32).to_le_bytes());
    }
    fn peek(&self) -> Option<&Token> {
        self.tokens.get(self.at)
    }
    fn next(&mut self) -> Option<Token> {
        self.at += 1;
        self.tokens.get(self.at - 1).cloned()
    }
    fn sign(&mut self, s: &str) -> bool {
        let yes = matches!(self.peek(), Some(Token::Sign(x)) if *x == s);
        self.at += usize::from(yes);
        yes
    }
    fn word(&mut self, s: &str) -> bool {
        let yes = matches!(self.peek(), Some(Token::Word(x)) if x == s);
        self.at += usize::from(yes);
        yes
    }
    fn need(&mut self, s: &str) -> Done {
        if self.sign(s) { Ok(()) } else { Err(format!("\"{s}\" is missing here{}", self.found())) }
    }
    fn found(&self) -> String {
        match self.peek() {
            None => " at the end of the line".into(),
            Some(Token::Num(n)) => format!(", before {n}"),
            Some(Token::Str(s)) => format!(", before \"{s}\""),
            Some(Token::Word(s)) => format!(", before {s}"),
            Some(Token::Sign(s)) => format!(", before {s}"),
        }
    }
    fn done(&self) -> Done {
        if self.at >= self.tokens.len() { Ok(()) } else { Err(format!("There is something left over{}", self.found())) }
    }

    fn var(&mut self, name: &str) -> Done<u8> {
        if let Some(i) = self.p.vars.iter().position(|v| v == name) {
            return Ok(i as u8);
        }
        if self.p.vars.len() >= 32 {
            return Err("These are too many different values: 32 is the most".into());
        }
        self.p.vars.push(name.to_owned());
        Ok(self.p.vars.len() as u8 - 1)
    }

    // or, and, not, comparing, + -, * / %, one thing
    fn value(&mut self) -> Done {
        self.both()?;
        while self.word("or") {
            self.byte(op::NOT);
            let yes = self.jump(op::JZ);
            self.both()?;
            self.byte(op::BOOL);
            let out = self.jump(op::JMP);
            self.land(yes);
            self.number(1.0);
            self.land(out);
        }
        Ok(())
    }
    fn both(&mut self) -> Done {
        self.not()?;
        while self.word("and") {
            let no = self.jump(op::JZ);
            self.not()?;
            self.byte(op::BOOL);
            let out = self.jump(op::JMP);
            self.land(no);
            self.number(0.0);
            self.land(out);
        }
        Ok(())
    }
    fn not(&mut self) -> Done {
        if self.word("not") {
            self.not()?;
            self.byte(op::NOT);
            return Ok(());
        }
        self.compare()
    }
    fn compare(&mut self) -> Done {
        self.sum()?;
        for (s, o) in [("==", op::EQ), ("!=", op::NE), ("<=", op::LE), (">=", op::GE), ("<", op::LT), (">", op::GT)] {
            if self.sign(s) {
                self.sum()?;
                self.byte(o);
                return Ok(());
            }
        }
        if matches!(self.peek(), Some(Token::Sign("="))) {
            return Err("To compare two things, write == with two signs".into());
        }
        Ok(())
    }
    fn sum(&mut self) -> Done {
        self.product()?;
        loop {
            let o = if self.sign("+") { op::ADD } else if self.sign("-") { op::SUB } else { return Ok(()) };
            self.product()?;
            self.byte(o);
        }
    }
    fn product(&mut self) -> Done {
        self.single()?;
        loop {
            let o = if self.sign("*") { op::MUL } else if self.sign("/") { op::DIV } else if self.sign("%") { op::MOD } else { return Ok(()) };
            self.single()?;
            self.byte(o);
        }
    }
    fn single(&mut self) -> Done {
        match self.next() {
            Some(Token::Num(n)) => self.number(n),
            Some(Token::Str(s)) => self.number(f64::from(hash(s.trim_start_matches("minecraft:")))),
            Some(Token::Sign("(")) => {
                self.value()?;
                self.need(")")?;
            }
            Some(Token::Sign("-")) => {
                self.single()?;
                self.byte(op::NEG);
            }
            Some(Token::Word(w)) => return self.named(&w),
            Some(_) => {
                self.at -= 1;
                return Err(format!("A value is missing here{}", self.found()));
            }
            None => return Err("A value is missing at the end of the line".into()),
        }
        Ok(())
    }
    fn named(&mut self, w: &str) -> Done {
        if matches!(w, "true" | "on") {
            self.number(1.0);
        } else if matches!(w, "false" | "off") {
            self.number(0.0);
        } else if w == "offset" {
            self.need("(")?;
            let Some(Token::Str(name)) = self.next() else { return Err("Write the offset's name in \"quotes\"".into()) };
            self.need(")")?;
            match self.offsets.get(&name) {
                Some(v) => self.number(f64::from(v)),
                None if self.offsets.list.is_empty() => return Err("The chosen client has no list of offsets".into()),
                None => return Err(format!("There is no offset \"{name}\"{}", meant(&name, self.offsets.list.iter().map(|e| e.name.as_str())))),
            }
        } else if let Some(f) = FUNCTIONS.iter().position(|f| f.0 == w) {
            return self.call(f);
        } else if let Some(i) = self.p.settings.iter().position(|s| s.name == w) {
            self.byte(op::SETTING);
            self.byte(i as u8);
        } else if let Some(i) = FIELDS.iter().position(|f| f.0 == w) {
            self.only_field(w)?;
            self.byte(op::GET);
            self.byte(i as u8);
        } else if WORDS.contains(&w) {
            return Err(format!("\"{w}\" does not belong here"));
        } else if w.contains('.') || matches!(self.peek(), Some(Token::Sign("("))) {
            let all = FUNCTIONS.iter().map(|f| f.0).chain(FIELDS.iter().map(|f| f.0));
            return Err(format!("\"{w}\" is not known{}", meant(w, all)));
        } else {
            let v = self.var(w)?;
            self.byte(op::VAR);
            self.byte(v);
            self.read.entry(w.to_owned()).or_insert(usize::MAX);
        }
        Ok(())
    }
    fn only_field(&self, w: &str) -> Done {
        let here = EVENTS[self.event];
        if w.starts_with("screen.") && here != "draw" {
            return Err(format!("{w} only works in \"when draw\""));
        }
        if w.starts_with("move.") && here != "move" {
            return Err(format!("{w} only works in \"when move\""));
        }
        Ok(())
    }
    /// The name is read; now its values. Leaves the answer.
    fn call(&mut self, f: usize) -> Done {
        let (name, args, how, _) = FUNCTIONS[f];
        if let Some((_, only)) = ONLY.iter().find(|(n, o)| *n == name && *o != EVENTS[self.event]) {
            return Err(format!("{name} only works in \"when {only}\""));
        }
        // say "..." and print "..." go without the brackets too
        let bare = (f == SAY || f == PRINT) && !matches!(self.peek(), Some(Token::Sign("(")));
        if !bare {
            self.need("(").map_err(|_| format!("Write it like this: {how}"))?;
        }
        for (i, a) in args.iter().enumerate() {
            if i > 0 {
                self.need(",").map_err(|_| format!("{name} takes {} values: {how}", args.len()))?;
            }
            self.argument(*a).map_err(|e| if matches!(self.peek(), Some(Token::Sign(")"))) && self.at > 0 && matches!(self.tokens[self.at - 1], Token::Sign("(" | ",")) { format!("Write it like this: {how}") } else { e })?;
        }
        if !bare {
            self.need(")").map_err(|e| if matches!(self.peek(), Some(Token::Sign(","))) { format!("{name} takes {} values: {how}", args.len()) } else { e })?;
        }
        self.byte(op::CALL);
        self.byte(f as u8);
        Ok(())
    }
    fn argument(&mut self, a: Arg) -> Done {
        if a == Number {
            return self.value();
        }
        let Some(Token::Str(s)) = self.peek().cloned() else {
            return match a {
                Words => Err("The words belong in \"quotes\"".into()),
                // a colour or a name can also be worked out
                Colour | Name => self.value(),
                _ => Err("Write the key in \"quotes\", like \"R\"".into()),
            };
        };
        self.at += 1;
        match a {
            Key => {
                let up = s.to_uppercase();
                let b = up.as_bytes();
                let code = if b.len() == 1 && b[0].is_ascii_alphanumeric() {
                    Some(b[0])
                } else if let Some(n) = up.strip_prefix('F').and_then(|n| n.parse::<u8>().ok()).filter(|n| (1..=12).contains(n)) {
                    Some(0x6F + n)
                } else {
                    KEYS.iter().find(|k| k.0 == up).map(|k| k.1)
                };
                let code = code.ok_or_else(|| format!("There is no key \"{s}\"{}", meant(&up, KEYS.iter().map(|k| k.0))))?;
                self.number(f64::from(code));
            }
            Name => self.number(f64::from(hash(s.trim_start_matches("minecraft:")))),
            Colour => {
                let c = match s.strip_prefix('#') {
                    Some(h) if h.len() == 6 => u32::from_str_radix(h, 16).ok(),
                    Some(_) => None,
                    None => COLOURS.iter().find(|c| c.0 == s.to_lowercase()).map(|c| c.1),
                };
                let c = c.ok_or_else(|| format!("There is no colour \"{s}\"{}. A colour can also be written as \"#FF8800\"", meant(&s, COLOURS.iter().map(|c| c.0))))?;
                self.number(f64::from(c));
            }
            Words => self.words(&s)?,
            Number => {}
        }
        Ok(())
    }
    /// "Health {player.health}": the words, with the values worked out in between.
    fn words(&mut self, s: &str) -> Done {
        self.byte(op::CLEAR);
        let mut rest = s;
        while !rest.is_empty() {
            let open = rest.find('{').unwrap_or(rest.len());
            if open > 0 {
                let at = self.p.texts.len();
                if at + open > 60_000 {
                    return Err("There is too much text in this module".into());
                }
                self.p.texts.extend(rest[..open].bytes());
                self.p.texts.push(0);
                self.byte(op::LIT);
                self.p.code.extend((at as u16).to_le_bytes());
            }
            if open == rest.len() {
                break;
            }
            let close = rest[open..].find('}').ok_or("The closing } is missing in the words")? + open;
            let inner = split(&rest[open + 1..close])?;
            let (old, at) = (std::mem::replace(&mut self.tokens, inner), std::mem::replace(&mut self.at, 0));
            let r = if self.tokens.is_empty() { Err("There is nothing between { and }".into()) } else { self.value().and_then(|()| self.done()) };
            (self.tokens, self.at) = (old, at);
            r?;
            self.byte(op::SHOW);
            rest = &rest[close + 1..];
        }
        Ok(())
    }

    fn statement(&mut self, line: usize) -> Done {
        let Some(Token::Word(first)) = self.peek().cloned() else { return Err("A line begins with a word: a name, \"if\", \"say\"...".into()) };
        // a loop that never ends is reported where it begins, not at its end
        if first != "end" {
            self.byte(op::LINE);
            self.p.code.extend((line.min(65_535) as u16).to_le_bytes());
        }
        self.at = 1;
        match first.as_str() {
            "if" => {
                self.value()?;
                self.word("then");
                let next = self.jump(op::JZ);
                self.blocks.push((line, Block::If { next: Some(next), ends: Vec::new() }));
            }
            "else" => {
                let Some((_, Block::If { next: Some(next), .. })) = self.blocks.last() else { return Err("\"else\" without an \"if\" before it".into()) };
                let next = *next;
                let end = self.jump(op::JMP);
                self.land(next);
                let again = if self.word("if") {
                    self.value()?;
                    self.word("then");
                    Some(self.jump(op::JZ))
                } else {
                    None
                };
                if let Some((_, Block::If { next, ends })) = self.blocks.last_mut() {
                    *next = again;
                    ends.push(end);
                }
            }
            "while" => {
                let top = self.p.code.len();
                self.value()?;
                let out = self.jump(op::JZ);
                self.blocks.push((line, Block::Loop { top, out }));
            }
            "repeat" => {
                self.hidden += 1;
                let var = self.var(&format!("~{}", self.hidden))?;
                self.value()?;
                self.p.code.extend([op::SET, var]);
                let top = self.p.code.len();
                self.p.code.extend([op::VAR, var]);
                self.number(0.0);
                self.byte(op::GT);
                let out = self.jump(op::JZ);
                self.p.code.extend([op::VAR, var]);
                self.number(1.0);
                self.p.code.extend([op::SUB, op::SET, var]);
                self.blocks.push((line, Block::Loop { top, out }));
            }
            "end" => match self.blocks.pop() {
                Some((_, Block::If { next, ends })) => {
                    for at in ends.into_iter().chain(next) {
                        self.land(at);
                    }
                }
                Some((_, Block::Loop { top, out })) => {
                    self.back(op::JMP, top);
                    self.land(out);
                }
                None => return Err("\"end\" with nothing to end".into()),
            },
            "stop" | "leave" => self.byte(op::END),
            _ => {
                let name = first.clone();
                let sign = match self.peek() {
                    Some(Token::Sign(s @ ("=" | "+=" | "-=" | "*=" | "/="))) => Some(*s),
                    _ => None,
                };
                if let Some(sign) = sign {
                    self.at += 1;
                    let field = FIELDS.iter().position(|f| f.0 == name);
                    if let Some(i) = field {
                        if !FIELDS[i].1 {
                            return Err(format!("{name} can only be read, not changed"));
                        }
                        self.only_field(&name)?;
                    } else if self.p.settings.iter().any(|s| s.name == name) {
                        return Err(format!("{name} is a setting: it is changed in the menu, not by the module"));
                    } else if WORDS.contains(&name.as_str()) || FUNCTIONS.iter().any(|f| f.0 == name) {
                        return Err(format!("\"{name}\" already means something, take another name"));
                    } else if name.contains('.') {
                        return Err(format!("\"{name}\" is not known{}", meant(&name, FIELDS.iter().filter(|f| f.1).map(|f| f.0))));
                    }
                    let var = if field.is_none() { self.var(&name)? } else { 0 };
                    let (get, put) = match field {
                        Some(i) => ([op::GET, i as u8], [op::PUT, i as u8]),
                        None => ([op::VAR, var], [op::SET, var]),
                    };
                    if sign != "=" {
                        self.p.code.extend(get);
                    }
                    self.value()?;
                    match sign {
                        "+=" => self.byte(op::ADD),
                        "-=" => self.byte(op::SUB),
                        "*=" => self.byte(op::MUL),
                        "/=" => self.byte(op::DIV),
                        _ => {}
                    }
                    self.p.code.extend(put);
                    if field.is_none() {
                        self.written.push(name);
                    }
                } else if let Some(f) = FUNCTIONS.iter().position(|f| f.0 == name) {
                    self.call(f)?;
                    self.byte(op::POP);
                } else {
                    let all = FUNCTIONS.iter().map(|f| f.0).chain(["if", "else", "end", "while", "repeat", "stop", "when", "number", "switch", "name", "about", "category"]);
                    return Err(format!("\"{name}\" does nothing here{}", meant(&name, all)));
                }
            }
        }
        self.done()
    }
}

fn good_name(s: &str) -> Done {
    if s.is_empty() || !s.starts_with(|c: char| c.is_ascii_alphabetic()) || !s.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'_') {
        return Err(format!("\"{s}\" cannot be a name: use letters, numbers and _, and begin with a letter"));
    }
    if s.len() > 15 { Err(format!("\"{s}\" is too long: 15 letters is the most")) } else { Ok(()) }
}

fn short(s: &str, most: usize) -> String {
    let mut out = String::new();
    for c in s.chars().filter(|c| c.is_ascii() && !c.is_ascii_control()) {
        if out.len() + 1 > most {
            break;
        }
        out.push(c);
    }
    out
}

/// Checks a module and translates it. Every problem is reported, not only the first.
pub fn translate(text: &str, offsets: &Offsets) -> (Program, Vec<Problem>) {
    let mut m = Maker { p: Program { category: 5, ..Default::default() }, offsets, event: 0, blocks: Vec::new(), read: BTreeMap::new(), written: Vec::new(), tokens: Vec::new(), at: 0, hidden: 0 };
    let mut bad: Vec<Problem> = Vec::new();
    let mut inside: Option<usize> = None; // the line of the "when"
    let mut first_read: BTreeMap<String, usize> = BTreeMap::new();
    for (i, line) in text.lines().enumerate() {
        let n = i + 1;
        let mut say = |text: String| bad.push(Problem { line: n, text });
        let tokens = match split(line) {
            Ok(t) if t.is_empty() => continue,
            Ok(t) => t,
            Err(e) => {
                say(e);
                continue;
            }
        };
        (m.tokens, m.at) = (tokens, 0);
        let first = if let Token::Word(w) = &m.tokens[0] { w.clone() } else { String::new() };
        if inside.is_none() {
            // ---- the head of the module
            let rest = line.trim_start().strip_prefix(first.as_str()).unwrap_or("").split('#').next().unwrap_or("").trim();
            let plain = rest.trim_matches('"').to_owned();
            let r: Done = (|| {
                match first.as_str() {
                    "name" => {
                        good_name(&plain)?;
                        m.p.name = plain;
                    }
                    "about" => m.p.about = short(line.trim_start()["about".len()..].trim().trim_matches('"'), 47),
                    "category" => {
                        let all = crate::modules::CATEGORIES;
                        m.p.category = all.iter().position(|c| c.eq_ignore_ascii_case(&plain)).ok_or_else(|| format!("There is no category \"{plain}\". There are: {}", all.join(", ")))?;
                    }
                    "number" | "switch" => {
                        let number = first == "number";
                        let how = if number { "number Power 0.5 from 0 to 2 \"How strong\"" } else { "switch OnlyGround on \"Only on the ground\"" };
                        let wrong = || format!("Write it like this: {how}");
                        if m.p.settings.len() >= 8 {
                            return Err("8 settings are the most".into());
                        }
                        m.at = 1;
                        let Some(Token::Word(name)) = m.next() else { return Err(wrong()) };
                        good_name(&name)?;
                        if m.p.settings.iter().any(|s| s.name == name) {
                            return Err(format!("There is a setting \"{name}\" already"));
                        }
                        if sort_of(&name).is_some() || name == "Visible" {
                            return Err(format!("\"{name}\" already means something, take another name"));
                        }
                        let one = |m: &mut Maker| -> Done<f32> {
                            let minus = m.sign("-");
                            match m.next() {
                                Some(Token::Num(v)) => Ok(if minus { -v as f32 } else { v as f32 }),
                                _ => Err(wrong()),
                            }
                        };
                        let (mut low, mut high) = (0.0, 1.0);
                        let value = if number {
                            let v = one(&mut m)?;
                            if !m.word("from") {
                                return Err(wrong());
                            }
                            low = one(&mut m)?;
                            if !m.word("to") {
                                return Err(wrong());
                            }
                            high = one(&mut m)?;
                            if low >= high || v < low || v > high {
                                return Err(format!("{v} is not between {low} and {high}"));
                            }
                            v
                        } else if m.word("on") {
                            1.0
                        } else if m.word("off") {
                            0.0
                        } else {
                            return Err(wrong());
                        };
                        let tip = if let Some(Token::Str(s)) = m.peek().cloned() { m.at += 1; s } else { String::new() };
                        m.done()?;
                        m.p.settings.push(Setting { name, tip: short(&tip, 15), number, value, low, high });
                    }
                    "when" => {
                        let e = EVENTS.iter().position(|e| *e == plain).ok_or_else(|| format!("There is no \"when {plain}\". There are: {}", EVENTS.join(", ")))?;
                        if m.p.start[e].is_some() {
                            return Err(format!("There is a \"when {plain}\" already"));
                        }
                        m.event = e;
                        m.p.start[e] = Some(m.p.code.len() as u32);
                        inside = Some(n);
                    }
                    _ => {
                        let all = ["name", "about", "category", "number", "switch", "when"];
                        return Err(if FUNCTIONS.iter().any(|f| f.0 == first) || matches!(first.as_str(), "if" | "while" | "repeat") || m.tokens.get(1) == Some(&Token::Sign("=")) {
                            format!("\"{first}\" has to be inside of a \"when tick\" ... \"end\"")
                        } else if first == "end" {
                            "\"end\" with nothing to end".into()
                        } else {
                            format!("\"{first}\" is not known here{}", meant(&first, all.into_iter()))
                        });
                    }
                }
                Ok(())
            })();
            if let Err(e) = r {
                say(e);
            }
        } else if first == "when" {
            say(format!("The \"when\" in line {} has no \"end\" yet", inside.unwrap_or(0)));
            inside = None;
            m.blocks.clear();
        } else if first == "end" && m.blocks.is_empty() {
            m.byte(op::END);
            inside = None;
        } else {
            let depth = m.blocks.len();
            if let Err(e) = m.statement(n) {
                say(e);
                // keep the ends matching, so that one mistake is not reported twice
                if matches!(first.as_str(), "if" | "while" | "repeat") && m.blocks.len() == depth {
                    m.blocks.push((n, Block::If { next: None, ends: Vec::new() }));
                }
            }
            for (name, _) in m.read.iter().filter(|(_, l)| **l == usize::MAX) {
                first_read.entry(name.clone()).or_insert(n);
            }
        }
    }
    let last = text.lines().count().max(1);
    if let Some(when) = inside {
        let open = m.blocks.last().map_or(when, |b| b.0);
        bad.push(Problem { line: last, text: format!("The \"end\" for line {open} is missing") });
    }
    for (name, line) in first_read {
        if !m.written.contains(&name) {
            let all = m.written.iter().map(String::as_str).chain(m.p.settings.iter().map(|s| s.name.as_str())).chain(FUNCTIONS.iter().map(|f| f.0)).chain(FIELDS.iter().map(|f| f.0));
            bad.push(Problem { line, text: format!("\"{name}\" never gets a value{}", meant(&name, all)) });
        }
    }
    if m.p.name.is_empty() && !bad.iter().any(|b| b.text.contains("cannot be a name") || b.text.contains("too long")) {
        bad.push(Problem { line: 1, text: "The module needs a name: write  name MyModule".into() });
    }
    if bad.is_empty() && m.p.start.iter().all(Option::is_none) {
        bad.push(Problem { line: last, text: "It does nothing yet: add a  when tick ... end".into() });
    }
    bad.sort_by_key(|b| b.line);
    (m.p, bad)
}

/// The file for the client. `client`: its checksum, `stamp`: another number every time.
pub fn pack(all: &[Program], client: u32, stamp: u32) -> Vec<u8> {
    let all = &all[..all.len().min(MOST)];
    const HEAD: usize = 24;
    const ONE: usize = 16 + 48 + 4 + 8 * 48 + 6 * 4 + 16;
    let mut out = vec![0u8; HEAD + ONE * all.len()];
    let put = |out: &mut [u8], at: usize, s: &str, room: usize| {
        let s = short(s, room - 1);
        out[at..at + s.len()].copy_from_slice(s.as_bytes());
    };
    for (i, p) in all.iter().enumerate() {
        let code = out.len() as u32;
        out.extend(&p.code);
        let texts = out.len() as u32;
        out.extend(&p.texts);
        let at = HEAD + ONE * i;
        put(&mut out, at, &p.name, 16);
        put(&mut out, at + 16, &p.about, 48);
        out[at + 64] = p.category as u8;
        out[at + 65] = p.settings.len() as u8;
        out[at + 66] = p.vars.len() as u8;
        for (k, s) in p.settings.iter().enumerate() {
            let at = at + 68 + 48 * k;
            put(&mut out, at, &s.name, 16);
            put(&mut out, at + 16, &s.tip, 16);
            out[at + 32] = u8::from(s.number);
            for (j, v) in [s.value, s.low, s.high].into_iter().enumerate() {
                out[at + 36 + 4 * j..at + 40 + 4 * j].copy_from_slice(&v.to_le_bytes());
            }
        }
        let starts = p.start.iter().map(|s| s.unwrap_or(u32::MAX));
        for (j, v) in starts.chain([code, p.code.len() as u32, texts, p.texts.len() as u32]).enumerate() {
            out[at + 452 + 4 * j..at + 456 + 4 * j].copy_from_slice(&v.to_le_bytes());
        }
    }
    let size = out.len() as u32;
    for (j, v) in [0x4E57_4F59, FORMAT, client, stamp, size, all.len() as u32].into_iter().enumerate() {
        out[4 * j..4 * j + 4].copy_from_slice(&v.to_le_bytes());
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    fn check(text: &str) -> Vec<(usize, String)> {
        translate(text, &Offsets::default()).1.into_iter().map(|p| (p.line, p.text)).collect()
    }
    fn body(lines: &str) -> Vec<(usize, String)> {
        check(&format!("name Test\nwhen tick\n{lines}\nend"))
    }

    #[test]
    fn good_ones() {
        for t in crate::own_examples::ALL {
            let o = Offsets::read(std::path::Path::new(if std::path::Path::new("../Yorune_26_71.dll").exists() { "../Yorune_26_71.dll" } else { "../client/Yorune_26_71.dll" }), &[]).unwrap();
            let (p, bad) = translate(t.text, &o);
            assert!(bad.is_empty(), "{}: {bad:?}", t.name);
            assert!(!p.name.is_empty() && p.events().count() > 0);
        }
    }

    /// The client has no two modules with one name.
    #[test]
    fn examples_have_their_own_names() {
        let there = include_str!("../assets/modules.json");
        for t in crate::own_examples::ALL {
            let name = t.text.lines().next().unwrap().trim_start_matches("name ");
            assert!(!there.to_lowercase().contains(&format!("\"name\":\"{}\"", name.to_lowercase())), "{name}");
        }
    }

    #[test]
    fn mistakes_are_explained() {
        let has = |all: Vec<(usize, String)>, line: usize, words: &str| assert!(all.iter().any(|(l, t)| *l == line && t.contains(words)), "{words}: {all:?}");
        has(check("when tick\nend"), 1, "needs a name");
        has(check("name My Module\nwhen tick\nend"), 1, "cannot be a name");
        has(check("name Aaaaaaaaaaaaaaaaaaaa\nwhen tick\nend"), 1, "15 letters");
        has(check("name A\nwhen tik\nend"), 2, "There are: tick");
        has(check("name A\nnumber Power 5 from 0 to 2\nwhen tick\nend"), 2, "not between");
        has(check("name A\nnumber Power\nwhen tick\nend"), 2, "Write it like this");
        has(check("name A\nsay \"x\""), 2, "inside of a");
        has(check("name A\nwhen tick\nif player.ground\nend"), 4, "line 2 is missing");
        has(body("player.vz = playr.vx"), 3, "Did you mean \"player.vx\"");
        has(body("player.x = 5"), 3, "only be read");
        has(body("if player.ground = 1\nend"), 3, "==");
        has(body("say \"hello"), 3, "closing \"");
        has(body("say \"a {player.x\""), 3, "closing }");
        has(body("if key(\"SPCE\")\nend"), 3, "Did you mean \"SPACE\"");
        has(body("x = speeed + 1"), 3, "never gets a value");
        has(body("text(1, 2, \"a\", 1, \"red\")"), 3, "when draw");
        has(body("jmp()"), 3, "Did you mean \"jump\"");
        has(body("x = min(1)"), 3, "takes 2 values");
        has(body("x = offset(\"Actor.state\")"), 3, "no list of offsets");
        has(body("x = (1 + 2"), 3, "\")\" is missing");
        has(body("else"), 3, "without an \"if\"");
        has(body("x = 1 $ 2"), 3, "does not belong");
        assert_eq!(body("if playr.ground\n  say \"x\"\nend").len(), 1, "one mistake, one message");
    }

    #[test]
    fn odd_text_never_breaks_it() {
        let words = ["if", "end", "when tick", "name A", "\"", "{", "}", "(", ")", "=", "==", "player.vy", "say", "0x", "0xZ", "1.2.3", ".", "-", "#", "é", "日本", "offset(\"", "number", "from", "repeat 5", "while 1", "\u{0}", "else if", "\t"];
        let mut seed = 7u32;
        for _ in 0..4000 {
            let mut t = String::new();
            for _ in 0..14 {
                seed = seed.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
                t.push_str(words[(seed >> 16) as usize % words.len()]);
                t.push(if seed & 0x4000 == 0 { ' ' } else { '\n' });
            }
            let (p, bad) = translate(&t, &Offsets::default());
            let packed = pack(&[p], 1, 2);
            assert!(packed.len() > 24 && bad.iter().all(|b| b.line >= 1));
        }
    }

    #[test]
    fn layout() {
        let (p, bad) = translate("name Layout\nabout Hello\ncategory Movement\nnumber Power 0.5 from 0 to 2 \"Strong\"\nwhen tick\nsay \"hi\"\nend", &Offsets::default());
        assert!(bad.is_empty());
        let b = pack(&[p], 0x1234, 9);
        let word = |at: usize| u32::from_le_bytes(b[at..at + 4].try_into().unwrap());
        assert_eq!((word(0), word(8), word(12), word(16) as usize, word(20)), (0x4E57_4F59, 0x1234, 9, b.len(), 1));
        assert_eq!((&b[24..30], b[24 + 64], b[24 + 65]), (&b"Layout"[..], 2, 1));
        assert_eq!(f32::from_le_bytes(b[24 + 68 + 36..24 + 68 + 40].try_into().unwrap()), 0.5);
    }

    /// For test_own_26_71.py: translates the files in a folder for a client, the way the launcher does.
    #[test]
    #[ignore = "a tool for another test"]
    fn translate_folder() {
        let (from, client, to) = (std::env::var("OWN_FROM").unwrap(), std::env::var("OWN_CLIENT").unwrap(), std::env::var("OWN_TO").unwrap());
        let o = Offsets::read(std::path::Path::new(&client), &[]).unwrap();
        let mut files: Vec<_> = std::fs::read_dir(from).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == "txt")).collect();
        files.sort();
        for f in files {
            let (p, bad) = translate(&std::fs::read_to_string(&f).unwrap(), &o);
            assert!(bad.is_empty(), "{}: {bad:?}", f.display());
            let name = f.file_stem().unwrap().to_string_lossy().into_owned();
            std::fs::write(format!("{to}/{name}.bin"), pack(&[p], o.client, 1)).unwrap();
        }
    }
}
