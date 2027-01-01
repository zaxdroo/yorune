//! The client's modules and their settings, as the Modules page shows and changes them.
//!
//! The client keeps its settings in Configs\default.conf: it reads them when it starts and writes them when it stops.
//! While it runs, changes go to it through module_edits.txt, and modules_live.txt says how everything is set.
use crate::logbook::{detail, good, info, problem, warn};
use serde::Deserialize;
use serde_json::{Map, Value};
use std::collections::BTreeMap;
use std::fs;
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant, SystemTime};

#[derive(Deserialize)]
pub struct Module {
    pub name: String,
    pub category: usize,
    pub tip: String,
    pub settings: Vec<Setting>,
    /// one you wrote yourself
    #[serde(skip)]
    pub own: bool,
}

#[derive(Deserialize)]
pub struct Setting {
    pub name: String,
    #[serde(default)]
    pub tip: String,
    #[serde(flatten)]
    pub kind: Kind,
}

#[derive(Deserialize)]
#[serde(tag = "kind", rename_all = "lowercase")]
pub enum Kind {
    Bool { default: bool },
    Int { default: i64, min: i64, max: i64 },
    Float { default: f64, min: f64, max: f64 },
    Choice { default: i64, choices: Vec<String> },
}

impl Kind {
    pub fn default(&self) -> Value {
        match self {
            Kind::Bool { default } => (*default).into(),
            Kind::Int { default, .. } | Kind::Choice { default, .. } => (*default).into(),
            Kind::Float { default, .. } => (*default).into(),
        }
    }
}

pub const CATEGORIES: [&str; 7] = ["Combat", "Visual", "Movement", "Player", "World", "Misc", "Client"];

/// What the client calls the two things every module has.
const ON: &str = "enabled";
const KEY: &str = "keybind";
/// The client looks for a new file about three times a second.
const TOGETHER: Duration = Duration::from_millis(2500);
const WAIT: Duration = Duration::from_millis(250);

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Link {
    /// The game is closed, or runs without the client: changes are kept for next time.
    Off,
    /// The client is running and listens.
    Live,
    /// A client from before the launcher could talk to it: changes wait until the game is closed.
    Deaf,
}

pub struct Modules {
    pub list: Vec<Module>,
    dir: PathBuf,
    saved: Map<String, Value>,
    /// (module, setting) -> value, from the running client
    live: BTreeMap<(String, String), Value>,
    live_seen: Option<SystemTime>,
    pub link: Link,
    /// Changed here and not written yet.
    dirty: BTreeMap<(String, String), Value>,
    dirty_since: Option<Instant>,
    /// Sent to the client lately: a file can be replaced before it was read, so they are sent again.
    sent: Vec<(Instant, (String, String), Value)>,
    number: u32,
    /// Everything changed while a deaf client ran, to be written again when it is gone.
    later: BTreeMap<(String, String), Value>,
    /// The settings file could not be written.
    pub trouble: bool,
}

impl Modules {
    pub fn new(dir: PathBuf) -> Self {
        let list: Vec<Module> = serde_json::from_str(include_str!("../assets/modules.json")).expect("embedded list is valid");
        let mut m = Self {
            list,
            dir,
            saved: Map::new(),
            live: BTreeMap::new(),
            live_seen: None,
            link: Link::Off,
            dirty: BTreeMap::new(),
            dirty_since: None,
            sent: Vec::new(),
            number: SystemTime::now().duration_since(SystemTime::UNIX_EPOCH).map_or(1, |d| d.as_secs() as u32 & 0x3FFF_FFFF),
            later: BTreeMap::new(),
            trouble: false,
        };
        m.reload();
        m
    }

    /// The ones you wrote yourself, among the others.
    pub fn set_own<'a>(&mut self, all: impl Iterator<Item = &'a crate::own::Program>) {
        self.list.retain(|m| !m.own);
        for p in all {
            let mut settings = vec![Setting { name: "Visible".into(), tip: "Show it in the module list".into(), kind: Kind::Bool { default: true } }];
            settings.extend(p.settings.iter().map(|s| Setting {
                name: s.name.clone(),
                tip: s.tip.clone(),
                kind: if s.number { Kind::Float { default: f64::from(s.value), min: f64::from(s.low), max: f64::from(s.high) } } else { Kind::Bool { default: s.value != 0.0 } },
            }));
            self.list.push(Module { name: p.name.clone(), category: p.category, tip: p.about.clone(), settings, own: true });
        }
        self.list.sort_by_key(|m| m.name.to_lowercase());
    }

    fn conf(&self) -> PathBuf {
        self.dir.join("Configs").join("default.conf")
    }

    fn read(path: &Path) -> Option<Map<String, Value>> {
        serde_json::from_slice::<Value>(&fs::read(path).ok()?).ok()?.as_object().cloned()
    }

    /// Reads the settings file again: the client may have written it.
    pub fn reload(&mut self) {
        if let Some(m) = Self::read(&self.conf()) {
            self.saved = m;
        }
    }

    fn get(&self, module: &str, key: &str) -> Option<Value> {
        let id = (module.to_owned(), key.to_owned());
        let live = if self.link == Link::Live { self.live.get(&id) } else { None };
        let sent = self.sent.iter().rev().find(|s| s.1 == id).map(|s| &s.2);
        self.dirty.get(&id).or(sent).or(live).or_else(|| self.later.get(&id)).cloned().or_else(|| self.saved.get(module)?.get(key).cloned())
    }

    pub fn is_on(&self, module: &str) -> bool {
        self.get(module, ON).and_then(|v| v.as_bool()).unwrap_or(false)
    }

    pub fn key(&self, module: &str) -> i64 {
        self.get(module, KEY).and_then(|v| v.as_i64()).unwrap_or(0)
    }

    pub fn value(&self, module: &str, setting: &Setting) -> Value {
        self.get(module, &setting.name).unwrap_or_else(|| setting.kind.default())
    }

    pub fn set_on(&mut self, module: &str, on: bool) {
        self.change(module, ON, on.into());
    }

    pub fn set_key(&mut self, module: &str, key: i64) {
        self.change(module, KEY, key.into());
    }

    pub fn set(&mut self, module: &str, setting: &str, value: Value) {
        self.change(module, setting, value);
    }

    /// Puts the module's settings back; whether it is on and its key stay.
    pub fn reset(&mut self, index: usize) {
        let m = &self.list[index];
        let all: Vec<(String, Value)> = m.settings.iter().map(|s| (s.name.clone(), s.kind.default())).collect();
        let name = m.name.clone();
        for (key, value) in all {
            self.change(&name, &key, value);
        }
    }

    fn change(&mut self, module: &str, key: &str, value: Value) {
        self.dirty.insert((module.to_owned(), key.to_owned()), value);
        self.dirty_since.get_or_insert_with(Instant::now);
    }

    /// Call often. `running`: how long the game with the client in it has been open.
    pub fn tick(&mut self, running: Option<Duration>) {
        let was = self.link;
        match running {
            Some(age) => {
                let path = self.dir.join("modules_live.txt");
                let written = fs::metadata(&path).and_then(|m| m.modified()).ok();
                let started = SystemTime::now().checked_sub(age).unwrap_or(SystemTime::UNIX_EPOCH);
                match written.filter(|w| *w >= started) {
                    Some(w) => {
                        if self.live_seen != Some(w) {
                            if let Some(l) = fs::read_to_string(&path).ok().and_then(|t| self.parse_live(&t)) {
                                self.tell_live(&l);
                                self.live = l;
                                self.live_seen = Some(w);
                            }
                        }
                        if self.live_seen.is_some() {
                            self.link = Link::Live;
                        }
                    }
                    None => self.link = Link::Deaf,
                }
            }
            None => self.link = Link::Off,
        }
        match (was, self.link) {
            (Link::Off | Link::Live, Link::Deaf) => detail("Modules", "The client is in the game, but has not said how its modules are set"),
            (Link::Live | Link::Deaf, Link::Off) => info("Modules", "The client is gone: changes are kept for the next time"),
            _ => {}
        }
        if self.link != Link::Live {
            self.live_seen = None;
        }
        if was != Link::Off && self.link == Link::Off {
            // The client wrote its settings on the way out: put back what it never heard.
            self.reload();
            if !self.later.is_empty() {
                info("Modules", format!("Writing {} changes again that the client did not hear about", self.later.len()));
            }
            for (id, v) in std::mem::take(&mut self.later) {
                self.dirty.entry(id).or_insert(v);
                self.dirty_since.get_or_insert_with(Instant::now);
            }
        }
        self.sent.retain(|s| s.0.elapsed() < TOGETHER);
        if self.dirty_since.is_some_and(|t| t.elapsed() >= WAIT) {
            self.write();
        }
    }

    /// One change in words: "Killaura Range: 3 → 4.2".
    fn words(&self, module: &str, key: &str, old: Option<&Value>, new: &Value) -> String {
        let kind = self.list.iter().find(|m| m.name == module).and_then(|m| m.settings.iter().find(|s| s.name == key)).map(|s| &s.kind);
        let show = |v: &Value| match (key, kind, v) {
            (KEY, _, v) => match key_name(v.as_i64().unwrap_or(0)) {
                k if k.is_empty() => "no key".to_owned(),
                k => k,
            },
            (_, Some(Kind::Choice { choices, .. }), v) => {
                v.as_i64().and_then(|i| choices.get(i as usize).cloned()).unwrap_or_else(|| v.to_string())
            }
            (_, _, Value::Bool(b)) => if *b { "on" } else { "off" }.to_owned(),
            (_, _, v) => v.as_f64().map_or_else(|| v.to_string(), |f| ((f * 1000.0).round() / 1000.0).to_string()),
        };
        let name = match key {
            ON => String::new(),
            KEY => " key".to_owned(),
            k => format!(" {k}"),
        };
        match old.map(show).filter(|o| *o != show(new)) {
            Some(o) if key != ON => format!("{module}{name}: {o} → {}", show(new)),
            _ => format!("{module}{name}: {}", show(new)),
        }
    }

    /// Writes down what is different in what the client says now.
    fn tell_live(&self, now: &BTreeMap<(String, String), Value>) {
        let on: Vec<String> = now.iter().filter(|(id, v)| id.1 == ON && **v == Value::Bool(true)).map(|(id, _)| id.0.clone()).collect();
        if self.link != Link::Live {
            let modules = now.keys().filter(|id| id.1 == ON).count();
            good("Modules", format!("Connected to the client: {modules} modules, {} on", on.len()));
            detail("Modules", format!("On: {}", if on.is_empty() { "none".to_owned() } else { some(&on, 200) }));
            if modules != self.list.len() {
                warn("Modules", format!("The launcher knows {} modules, so this client is another version", self.list.len()));
            }
            return;
        }
        // whether a module is on is in the client's own log
        let close = |a: &Value, b: &Value| a == b || a.as_f64().zip(b.as_f64()).is_some_and(|(a, b)| (a - b).abs() < 0.0005);
        let different = now.iter().filter(|(id, v)| id.1 != ON && self.live.get(*id).is_some_and(|o| !close(o, v)));
        let (mut mine, mut theirs) = (Vec::new(), Vec::new());
        for (id, v) in different {
            let sent = self.sent.iter().any(|s| s.1 == *id && close(&s.2, v));
            if sent { &mut mine } else { &mut theirs }.push(self.words(&id.0, &id.1, self.live.get(id), v));
        }
        if !mine.is_empty() {
            detail("Modules", format!("The client took over: {}", some(&mine, 8)));
        }
        if !theirs.is_empty() {
            info("Modules", format!("Changed in the game: {}", some(&theirs, 8)));
        }
    }

    /// Is there something that has not been written yet?
    pub fn waiting(&self) -> bool {
        self.dirty_since.is_some()
    }

    pub fn write(&mut self) {
        self.dirty_since = None;
        let changes = std::mem::take(&mut self.dirty);
        if changes.is_empty() {
            return;
        }
        // Start from what is in the file now, not from what it was: only these values are changed.
        let path = self.conf();
        let old = fs::read(&path).ok();
        let mut all = match &old {
            Some(raw) => match serde_json::from_slice::<Value>(raw).ok().and_then(|v| v.as_object().cloned()) {
                Some(m) => m,
                None => {
                    // Not readable as settings: leave it alone.
                    problem("Modules", format!("{} can't be read as settings, so nothing was changed", path.display()));
                    self.trouble = true;
                    return;
                }
            },
            None => Map::from_iter([("from".to_owned(), "Yorune".into()), ("prefix".to_owned(), ".".into())]),
        };
        let mut told = Vec::new();
        for ((module, key), value) in &changes {
            told.push(self.words(module, key, all.get(module).and_then(|m| m.get(key)), value));
            let entry = all.entry(module.clone()).or_insert_with(|| Value::Object(Map::new()));
            if let Some(o) = entry.as_object_mut() {
                o.insert(key.clone(), value.clone());
            }
        }
        self.trouble = !Self::save(&path, old.as_deref(), &all);
        if self.trouble {
            problem("Modules", format!("Could not write {}", path.display()));
        }
        let how = match self.link {
            Link::Live => "and sent to the game",
            Link::Deaf => "for when the game is closed",
            Link::Off => "for the next game",
        };
        info("Modules", format!("Changed in the launcher, {how}: {}", some(&told, 8)));
        self.saved = all;
        match self.link {
            Link::Live => {
                let now = Instant::now();
                for (id, v) in changes {
                    self.sent.retain(|s| s.1 != id);
                    self.sent.push((now, id, v));
                }
                self.send();
            }
            Link::Deaf => self.later.extend(changes),
            Link::Off => {}
        }
    }

    fn save(path: &Path, old: Option<&[u8]>, all: &Map<String, Value>) -> bool {
        let Some(dir) = path.parent() else { return false };
        let _ = fs::create_dir_all(dir);
        if let Some(old) = old {
            // The file as it was before the launcher first changed it.
            let first = path.with_extension("conf.before_launcher");
            if !first.exists() && fs::write(&first, old).is_err() {
                return false;
            }
        }
        let part = path.with_extension("conf.part");
        let Ok(text) = serde_json::to_string_pretty(all) else { return false };
        fs::write(&part, text).and_then(|()| fs::rename(&part, path)).is_ok()
    }

    fn send(&mut self) {
        self.number += 1;
        let mut text = format!("YORUNE1 {}\n", self.number);
        for (_, (module, key), value) in &self.sent {
            let key = match key.as_str() {
                ON => "@on",
                KEY => "@key",
                k => k,
            };
            let value = match value {
                Value::Bool(b) => (*b as u8).to_string(),
                Value::Number(n) => n.as_i64().map_or_else(|| format!("{:.5}", n.as_f64().unwrap_or(0.0)), |i| i.to_string()),
                _ => continue,
            };
            let line = format!("{module}\t{key}\t{value}\n");
            if text.len() + line.len() > 4000 {
                break; // what the client reads at once; a module has far fewer settings than this
            }
            text.push_str(&line);
        }
        text.push('.');
        let path = self.dir.join("module_edits.txt");
        let part = self.dir.join("module_edits.part");
        let _ = fs::write(&part, text).and_then(|()| fs::rename(&part, &path));
    }

    /// "module<tab>setting<tab>value<tab>setting<tab>value..." on every line, a dot at the end.
    fn parse_live(&self, text: &str) -> Option<BTreeMap<(String, String), Value>> {
        let body = text.strip_prefix("YORUNE1\n")?.strip_suffix('.')?;
        let mut out = BTreeMap::new();
        for line in body.lines() {
            let mut parts = line.split('\t');
            let name = parts.next()?;
            let module = self.list.iter().find(|m| m.name == name);
            while let (Some(key), Some(value)) = (parts.next(), parts.next()) {
                let kind = module.and_then(|m| m.settings.iter().find(|s| s.name == key)).map(|s| &s.kind);
                let (key, value) = match (key, kind) {
                    ("@on", _) => (ON, Value::Bool(value != "0")),
                    ("@key", _) => (KEY, value.parse::<i64>().ok()?.into()),
                    (k, Some(Kind::Bool { .. })) => (k, Value::Bool(value != "0")),
                    (k, Some(Kind::Float { .. })) => (k, value.parse::<f64>().ok()?.into()),
                    (k, Some(_)) => (k, value.parse::<i64>().ok()?.into()),
                    _ => continue,
                };
                out.insert((name.to_owned(), key.to_owned()), value);
            }
        }
        Some(out)
    }
}

/// The first few of a list, and how many more there are.
fn some(all: &[String], most: usize) -> String {
    let more = all.len().saturating_sub(most);
    let first = all[..all.len() - more].join(", ");
    if more > 0 { format!("{first} and {more} more") } else { first }
}

/// What a key is called, by its Windows number.
pub fn key_name(key: i64) -> String {
    let named = match key {
        0 => "",
        0x01 => "LMB",
        0x02 => "RMB",
        0x04 => "MMB",
        0x05 => "Mouse 4",
        0x06 => "Mouse 5",
        0x08 => "Backspace",
        0x09 => "Tab",
        0x0D => "Enter",
        0x10 | 0xA0 => "Shift",
        0xA1 => "Right Shift",
        0x11 | 0xA2 => "Ctrl",
        0xA3 => "Right Ctrl",
        0x12 | 0xA4 => "Alt",
        0xA5 => "Right Alt",
        0x14 => "Caps Lock",
        0x1B => "Esc",
        0x20 => "Space",
        0x21 => "Page Up",
        0x22 => "Page Down",
        0x23 => "End",
        0x24 => "Home",
        0x25 => "Left",
        0x26 => "Up",
        0x27 => "Right",
        0x28 => "Down",
        0x2D => "Insert",
        0x2E => "Delete",
        0xBA => ";",
        0xBB => "=",
        0xBC => ",",
        0xBD => "-",
        0xBE => ".",
        0xBF => "/",
        0xC0 => "`",
        0xDB => "[",
        0xDC => "\\",
        0xDD => "]",
        0xDE => "'",
        _ => {
            return match key {
                0x30..=0x39 | 0x41..=0x5A => char::from(key as u8).to_string(),
                0x60..=0x69 => format!("Num {}", key - 0x60),
                0x70..=0x87 => format!("F{}", key - 0x6F),
                _ => format!("{key}"),
            }
        }
    };
    named.to_owned()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn fresh(conf: Option<&str>) -> (PathBuf, Modules) {
        static COUNT: std::sync::atomic::AtomicU32 = std::sync::atomic::AtomicU32::new(0);
        let n = COUNT.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
        let dir = std::env::temp_dir().join(format!("yorune-modules-{}-{n}", std::process::id()));
        let _ = fs::remove_dir_all(&dir);
        fs::create_dir_all(dir.join("Configs")).unwrap();
        if let Some(c) = conf {
            fs::write(dir.join("Configs/default.conf"), c).unwrap();
        }
        (dir.clone(), Modules::new(dir))
    }
    fn on_disk(dir: &Path) -> Value {
        serde_json::from_slice(&fs::read(dir.join("Configs/default.conf")).unwrap()).unwrap()
    }
    const CONF: &str = r#"{"Killaura":{"CPS":40,"enabled":false,"keybind":0},"friends":["Alex"],"Xray":{"blocks":["ore"],"enabled":true}}"#;

    #[test]
    fn the_list_is_complete() {
        let (dir, m) = fresh(None);
        assert_eq!(m.list.len(), 162);
        assert!(m.list.iter().all(|x| x.category < 7 && !x.name.is_empty()));
        for s in m.list.iter().flat_map(|x| &x.settings) {
            match &s.kind {
                Kind::Int { default, min, max } => assert!(min < max && (min..=max).contains(&default), "{}", s.name),
                Kind::Float { default, min, max } => assert!(min < max && default >= min && default <= max, "{}", s.name),
                Kind::Choice { default, choices } => assert!((*default as usize) < choices.len(), "{}", s.name),
                Kind::Bool { .. } => {}
            }
        }
        fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn closed_game_changes_only_what_was_changed() {
        let (dir, mut m) = fresh(Some(CONF));
        assert!(m.is_on("Xray") && !m.is_on("Killaura"));
        m.set_on("Killaura", true);
        m.set("Killaura", "Hit Range", 4.5.into());
        m.set_key("Fly", 0x46);
        assert!(m.is_on("Killaura"), "shown at once");
        m.write();
        let c = on_disk(&dir);
        assert_eq!((c["Killaura"]["enabled"].clone(), c["Killaura"]["CPS"].clone(), c["Killaura"]["Hit Range"].clone()), (true.into(), 40.into(), 4.5.into()));
        assert_eq!((c["friends"][0].clone(), c["Xray"]["blocks"][0].clone(), c["Fly"]["keybind"].clone()), ("Alex".into(), "ore".into(), 0x46.into()));
        assert!(!dir.join("module_edits.txt").exists(), "nobody to tell");
        assert_eq!(fs::read_to_string(dir.join("Configs/default.conf.before_launcher")).unwrap(), CONF);
        // the client wrote something in between: it is kept
        let mut c = on_disk(&dir);
        c["Spider"] = serde_json::json!({"enabled": true});
        fs::write(dir.join("Configs/default.conf"), c.to_string()).unwrap();
        m.set_on("Fly", true);
        m.write();
        assert_eq!(on_disk(&dir)["Spider"]["enabled"], true);
        fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn a_running_client_is_told() {
        let (dir, mut m) = fresh(Some(CONF));
        fs::write(dir.join("modules_live.txt"), "YORUNE1\nKillaura\t@on\t1\t@key\t82\tCPS\t12\tHit Range\t3.2500\nOther\t@on\t0\t@key\t0\tWhat\tever\n.").unwrap();
        m.tick(Some(Duration::from_secs(60)));
        assert_eq!(m.link, Link::Live);
        assert!(m.is_on("Killaura") && m.key("Killaura") == 82, "as it is now, not as it was saved");
        let range = m.list.iter().position(|x| x.name == "Killaura").map(|i| m.list[i].settings.iter().position(|s| s.name == "Hit Range").map(|k| (i, k)).unwrap()).unwrap();
        assert_eq!(m.value("Killaura", &m.list[range.0].settings[range.1]), Value::from(3.25));
        m.set("Killaura", "CPS", 15.into());
        m.write();
        m.set_on("Killaura", false);
        m.write();
        let sent = fs::read_to_string(dir.join("module_edits.txt")).unwrap();
        assert!(sent.starts_with("YORUNE1 ") && sent.ends_with('.'));
        assert!(sent.contains("Killaura\tCPS\t15\n") && sent.contains("Killaura\t@on\t0\n"), "both, in case the first was missed: {sent}");
        assert_eq!(on_disk(&dir)["Killaura"]["CPS"], 15, "and saved, in case the game crashes");
        assert!(!m.is_on("Killaura"), "not back to the old report");
        fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn an_old_client_cannot_undo_changes() {
        let (dir, mut m) = fresh(Some(CONF));
        m.tick(Some(Duration::from_secs(60)));
        assert_eq!(m.link, Link::Deaf);
        m.set("Killaura", "CPS", 7.into());
        m.write();
        fs::write(dir.join("Configs/default.conf"), CONF).unwrap(); // it saves its own on the way out
        m.tick(None);
        std::thread::sleep(WAIT + Duration::from_millis(30));
        m.tick(None);
        assert_eq!(on_disk(&dir)["Killaura"]["CPS"], 7);
        // a report from an earlier game does not count
        let (dir2, mut m) = fresh(Some(CONF));
        fs::write(dir2.join("modules_live.txt"), "YORUNE1\n.").unwrap();
        std::thread::sleep(Duration::from_millis(60));
        m.tick(Some(Duration::from_millis(5)));
        assert_eq!(m.link, Link::Deaf);
        fs::remove_dir_all(dir).unwrap();
        fs::remove_dir_all(dir2).unwrap();
    }

    #[test]
    fn a_broken_file_is_left_alone() {
        let (dir, mut m) = fresh(Some("{not json"));
        m.set_on("Fly", true);
        m.write();
        assert!(m.trouble);
        assert_eq!(fs::read_to_string(dir.join("Configs/default.conf")).unwrap(), "{not json");
        let (dir2, mut m) = fresh(None);
        m.set_on("Fly", true);
        m.write();
        assert!(on_disk(&dir2)["Fly"]["enabled"] == true && !m.trouble);
        fs::remove_dir_all(dir).unwrap();
        fs::remove_dir_all(dir2).unwrap();
    }
}
