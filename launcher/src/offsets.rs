//! Every value of the game the client works with: what it is, how big it is in this client, and who uses it.
//! The values are read out of the client file itself, so a client that was made for another version shows its own.
use serde::Deserialize;
use std::collections::{BTreeMap, HashMap};
use std::fs;
use std::path::{Path, PathBuf};
use yorune_porter::port::{self, Kind};

#[derive(Deserialize)]
struct Known(String, String, String, bool);

#[derive(Clone, Debug)]
pub struct Entry {
    pub name: String,
    /// float, int, byte, pointer, text, function, address, key
    pub kind: String,
    pub about: String,
    /// the name and the meaning are certain
    pub sure: bool,
    pub value: u32,
    /// the whole client needs it
    pub core: bool,
    pub modules: Vec<String>,
}

impl Entry {
    /// Actor.state -> Actor
    pub fn class(&self) -> &str {
        self.name.split('.').next().unwrap_or("")
    }
    pub fn shown(&self) -> String {
        match self.kind.as_str() {
            "address" => format!("game + 0x{:X}", self.value),
            "key" => format!("0x{:08X}", self.value),
            _ => format!("+0x{:X}", self.value),
        }
    }
    /// A line for your own module that uses it, where that makes sense.
    pub fn example(&self) -> Option<String> {
        let name = &self.name;
        let owner = match self.class() {
            "Actor" | "Player" => "player.address",
            _ => return None,
        };
        let at = format!("{owner} + offset(\"{name}\")");
        Some(match (name.as_str(), self.kind.as_str()) {
            ("Actor.state", _) => format!("height = float(pointer({at}) + 0x4)"),
            ("Actor.box", _) => format!("width = float(pointer({at}) + 0x18)"),
            ("Actor.rotation", _) => format!("look = float(pointer({at}) + 0x4)"),
            ("Player.supplies", _) => format!("slot = int(pointer({at}) + 0x10)"),
            (_, "float") => format!("value = float({at})"),
            (_, "int") => format!("value = int({at})"),
            (_, "byte") => format!("value = byte({at})"),
            (_, "pointer") => format!("value = pointer({at})"),
            _ => return None,
        })
    }
}

#[derive(Default)]
pub struct Offsets {
    pub list: Vec<Entry>,
    /// 1.26.7101.0
    pub game: String,
    /// What the client file says about itself: programs are made for exactly one client.
    pub client: u32,
    index: HashMap<String, usize>,
}

impl Offsets {
    pub fn get(&self, name: &str) -> Option<u32> {
        self.index.get(&name.to_lowercase()).map(|&i| self.list[i].value)
    }

    /// From a client file. One that the updater made has no list of its own: `others` are clients that may be its original.
    pub fn read(path: &Path, others: &[PathBuf]) -> Result<Self, String> {
        let file = fs::read(path).map_err(|e| e.to_string())?;
        let client = checksum(&file).ok_or("not a program file")?;
        let (_, clues) = port::detach(&file);
        let clues = match clues {
            Some(c) => c,
            None if port::was_made(&file) => others
                .iter()
                .filter(|p| p.as_path() != path)
                .find_map(|p| port::detach(&fs::read(p).ok()?).1)
                .ok_or("the client it was made from is gone")?,
            None => return Err("it has no list of its values".into()),
        };
        let known: HashMap<String, Known> = serde_json::from_str(include_str!("../assets/offsets.json")).expect("embedded list is valid");
        // the numbers stand in the client's own code
        let mut found: BTreeMap<u32, u32> = BTreeMap::new();
        for s in &clues.sites {
            let at = s.at as usize;
            let Some(b) = file.get(at..at + s.width as usize) else { continue };
            let raw = b.iter().rev().fold(0u64, |v, &x| v << 8 | u64::from(x)) as u32;
            let mask = if s.width >= 4 { u32::MAX } else { (1 << (8 * u32::from(s.width))) - 1 };
            let value = raw.wrapping_sub(s.add as u32) & mask;
            let want = &clues.wants[s.want as usize];
            // where a value was not found, the code was changed to do without: then this is not it
            if value != want.old && !port::was_made(&file) {
                continue;
            }
            found.entry(s.want).or_insert(value);
        }
        let mut list: Vec<Entry> = Vec::new();
        for (i, w) in clues.wants.iter().enumerate() {
            let value = found.get(&(i as u32)).copied().unwrap_or(w.old);
            let mut modules: Vec<String> = w.modules.iter().map(|m| if m.starts_with("chat command") { "a chat command".to_owned() } else { m.clone() }).collect();
            modules.sort();
            modules.dedup();
            let e = match known.get(&w.id) {
                Some(Known(name, kind, about, sure)) => Entry { name: name.clone(), kind: kind.clone(), about: about.clone(), sure: *sure, value, core: w.core, modules },
                None => {
                    let kind = match w.kind { Kind::Address => "address", Kind::Field => "value", Kind::Virtual => "function", Kind::Key => "key" };
                    let name = if w.kind == Kind::Address { format!("game.place{}", w.id.trim_start_matches("sig.")) } else { format!("game.{}", w.id) };
                    Entry { name, kind: kind.into(), about: "A place in the game's code the client uses. Its exact meaning isn't known.".into(), sure: false, value, core: w.core, modules }
                }
            };
            list.push(e);
        }
        list.sort_by_key(|e| e.name.to_lowercase());
        let index = list.iter().enumerate().map(|(i, e)| (e.name.to_lowercase(), i)).collect();
        Ok(Self { list, game: clues.game, client, index })
    }
}

/// The checksum in the file's own header; the client compares it with its own.
pub fn checksum(file: &[u8]) -> Option<u32> {
    let word = |at: usize| Some(u32::from_le_bytes(file.get(at..at + 4)?.try_into().ok()?));
    let pe = word(0x3C)? as usize;
    (file.get(pe..pe + 4)? == b"PE\0\0").then(|| word(pe + 24 + 64)).flatten()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn of_the_client_in_the_folder() {
        let here = Path::new("../Yorune_26_71.dll");
        let here = if here.exists() { here } else { Path::new("../client/Yorune_26_71.dll") };
        let o = Offsets::read(here, &[]).unwrap();
        assert!(o.list.len() >= 260, "{}", o.list.len());
        assert_eq!((o.get("Actor.state"), o.get("actor.box"), o.get("Player.destroyingBlock")), (Some(0x248), Some(0x250), Some(0xB62)));
        assert_eq!(o.get("GameMode.attack"), Some(0x78));
        assert!(o.get("nothing").is_none() && o.client != 0 && o.game.starts_with("1.26.71"));
        let mut names: Vec<_> = o.list.iter().map(|e| &e.name).collect();
        names.dedup();
        assert_eq!(names.len(), o.list.len());
    }
}
