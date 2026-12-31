//! The clue file: everything needed to move one build of the client to another version of the game.
use serde::{Deserialize, Serialize};

/// Raised whenever fingerprints or this layout change.
pub const FORMAT: u32 = 6;
const MARK: &[u8; 8] = b"YORUPORT";
/// At the end of a client that was made by the updater.
pub const MADE: &[u8; 8] = b"YORUMADE";

#[derive(Serialize, Deserialize, Default)]
pub struct Port {
    pub format: u32,
    /// The game version the client was built for, such as 1.26.7101.0
    pub game: String,
    /// Checksum of the client these byte positions belong to.
    pub client: u64,
    pub shapes: Vec<Shape>,
    pub tables: Vec<Table>,
    pub wants: Vec<Want>,
    pub sites: Vec<Site>,
    pub modules: Vec<Module>,
    pub version: VersionPlaces,
    /// What the game stores under a key, and how many bytes one takes. Sizes that are easy to see in its code only.
    #[serde(default)]
    pub sizes: Vec<(u32, u32)>,
}

/// Where the client says which version of the game it is for.
#[derive(Serialize, Deserialize, Default)]
pub struct VersionPlaces {
    /// the 26 of 26.71, four bytes
    pub major_at: u32,
    /// its 7, four bytes
    pub tens_at: u32,
    /// "26.71" as text
    pub texts: Vec<u32>,
    pub shown: String,
}

/// A function of the old game, as fingerprints.
#[derive(Serialize, Deserialize, Default)]
pub struct Shape {
    pub tokens: Packed,
    /// Its rarest groups of four instructions, by position. These are what is searched for.
    pub rare: Packed,
    /// How much the function most like it, in the old game, looks like it: 0 not at all, 1 the same.
    pub twin: f32,
}

/// A class's virtual functions, by shape.
#[derive(Serialize, Deserialize)]
pub struct Table {
    pub name: String,
    pub slots: Vec<u32>,
    /// For the small functions: which field they use. It tells apart those that are otherwise the same.
    pub marks: Vec<u32>,
    /// code that points at the table
    pub clues: Vec<Clue>,
    /// for each function: where it uses the object itself, as (instruction, offset)
    #[serde(default)]
    pub fields: Vec<Vec<(u32, u32)>>,
}

#[derive(Serialize, Deserialize, Clone, Copy, PartialEq, Eq, Debug, Default)]
pub enum Kind {
    /// a place in the game's code
    #[default]
    Address,
    /// how far into an object a value is
    Field,
    /// how far into a class's table a virtual function is
    Virtual,
    /// a number made from a name, which only has to be in the game's code somewhere
    Key,
}

#[derive(Serialize, Deserialize, Clone, Copy, PartialEq, Eq, PartialOrd, Ord, Debug)]
pub enum Read {
    /// the instruction itself
    Here,
    /// the start of the function
    Start,
    /// the number added to a register in a memory access
    Offset,
    /// the last plain number in the instruction
    Number,
    /// the function it calls
    Call,
}

#[derive(Serialize, Deserialize, Clone, Copy, Debug)]
pub struct Clue {
    pub shape: u32,
    pub step: u32,
    pub read: Read,
    /// added to what was read
    pub add: i32,
}

#[derive(Serialize, Deserialize)]
pub struct Want {
    pub id: String,
    /// for people: what it is
    pub name: String,
    pub kind: Kind,
    /// fields of one object move together
    pub group: String,
    pub old: u32,
    pub clues: Vec<Clue>,
    /// table and number, for functions that are in one
    pub slot: Option<(u32, u32)>,
    /// For a function with identical twins: the functions stored around it, and how many places away they are.
    pub near: Vec<(u32, i32)>,
    /// It is an instruction that points at this table: any such instruction will do.
    pub points: Option<u32>,
    /// Useless without this other value: then it counts as missing too.
    pub needs: Option<u32>,
    /// the value it is a fixed distance from
    pub with: Option<u32>,
    /// The client cannot run without it.
    pub core: bool,
    /// Otherwise: the modules that need it.
    pub modules: Vec<String>,
    /// Must be the same number of bytes of instructions here as before, because the client overwrites them.
    pub span: u32,
    /// The client overwrites these with code of its own that uses the same registers: they have to be exactly the same.
    #[serde(default)]
    pub bytes: Packed,
    /// It is the size of what the game stores under this key.
    #[serde(default)]
    pub size_of: Option<u32>,
}

/// Bytes of the client that hold a value.
#[derive(Serialize, Deserialize)]
pub struct Site {
    pub at: u32,
    pub width: u8,
    pub want: u32,
    pub add: i32,
    /// What to write from `at - before` on when the value was not found.
    pub without: Option<(u32, Packed)>,
}

/// Changes that switch a module off for good.
#[derive(Serialize, Deserialize)]
pub struct Module {
    pub name: String,
    pub off: Vec<(u32, Packed)>,
}

/// Bytes, written as text so the file stays readable JSON inside.
#[derive(Default, Clone, PartialEq)]
pub struct Packed(pub Vec<u8>);

impl Packed {
    pub fn words(&self) -> Vec<u16> {
        self.0.chunks_exact(2).map(|c| u16::from_le_bytes([c[0], c[1]])).collect()
    }
    pub fn from_words(words: &[u16]) -> Self {
        Packed(words.iter().flat_map(|w| w.to_le_bytes()).collect())
    }
}
impl Serialize for Packed {
    fn serialize<S: serde::Serializer>(&self, s: S) -> Result<S::Ok, S::Error> {
        s.serialize_str(&self.0.iter().map(|b| format!("{b:02x}")).collect::<String>())
    }
}
impl<'de> Deserialize<'de> for Packed {
    fn deserialize<D: serde::Deserializer<'de>>(d: D) -> Result<Self, D::Error> {
        let s = String::deserialize(d)?;
        let digit = |c: u8| (c as char).to_digit(16).map(|v| v as u8);
        s.as_bytes()
            .chunks(2)
            .map(|c| Some(digit(c[0])? << 4 | digit(*c.get(1)?)?))
            .collect::<Option<Vec<u8>>>()
            .map(Packed)
            .ok_or_else(|| serde::de::Error::custom("not hexadecimal"))
    }
}

/// Of everything but the program file's own checksum, which changes when something is added at the end.
pub fn checksum(data: &[u8]) -> u64 {
    let pe = data.get(0x3C..0x40).map_or(0, |b| u32::from_le_bytes([b[0], b[1], b[2], b[3]]) as usize);
    let skip = pe + 24 + 64..pe + 24 + 68;
    data.iter().enumerate().filter(|(i, _)| !skip.contains(i)).fold(0xCBF2_9CE4_8422_2325, |h, (_, &b)| (h ^ b as u64).wrapping_mul(0x100_0000_01B3))
}

/// Can this client be moved to another version? Looks at the last bytes only.
pub fn has_clues(file: &[u8]) -> bool {
    file.ends_with(MARK)
}
pub fn was_made(file: &[u8]) -> bool {
    file.ends_with(MADE)
}
pub fn made_by(file: &[u8]) -> Option<u32> {
    let rest = file.strip_suffix(MADE)?;
    Some(u32::from_le_bytes(rest.get(rest.len().checked_sub(4)?..)?.try_into().ok()?))
}

/// The client as the updater saves it: with a mark that says so, and which updater it was.
pub fn made(client: &[u8], by: u32) -> Vec<u8> {
    let mut out = client.to_vec();
    out.extend_from_slice(&by.to_le_bytes());
    out.extend_from_slice(MADE);
    crate::build::set_checksum(&mut out);
    out
}

/// The clue file travels at the end of the client, where Windows ignores it: data, its size, a mark.
pub fn attach(client: &[u8], port: &Port) -> Vec<u8> {
    let packed = miniz_oxide::deflate::compress_to_vec(&serde_json::to_vec(port).expect("plain data"), 9);
    let mut out = client.to_vec();
    out.extend_from_slice(&packed);
    out.extend_from_slice(&(packed.len() as u64).to_le_bytes());
    out.extend_from_slice(MARK);
    crate::build::set_checksum(&mut out);
    out
}

/// Splits a client file into the client itself and its clue file. An old kind of clue file is cut off, but not used.
pub fn detach(file: &[u8]) -> (&[u8], Option<Port>) {
    let Some(n) = file.len().checked_sub(16).filter(|_| file.ends_with(MARK)) else { return (file, None) };
    let size = u64::from_le_bytes(file[n..n + 8].try_into().expect("8 bytes")) as usize;
    let Some(start) = n.checked_sub(size) else { return (file, None) };
    let read = || {
        let json = miniz_oxide::inflate::decompress_to_vec_with_limit(&file[start..n], 64 << 20).ok()?;
        serde_json::from_slice::<Port>(&json).ok()
    };
    (&file[..start], read().filter(|p| p.format == FORMAT && p.client == checksum(&file[..start])))
}
