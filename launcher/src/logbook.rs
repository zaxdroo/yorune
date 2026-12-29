//! What the launcher did and what it noticed, kept in Logs\launcher.txt so it is still there after a crash or a restart.
//! Any thread may write. The client's own logs.txt is read into the same kind of lines, so both fit on one page.
use crate::win;
use std::collections::{BTreeMap, VecDeque};
use std::fs::{self, File, OpenOptions};
use std::io::Write;
use std::path::{Path, PathBuf};
use std::sync::Mutex;
use std::time::{Duration, Instant};

#[derive(Clone, Copy, PartialEq, Eq, PartialOrd, Ord, Debug)]
pub enum Level {
    /// Only of interest when looking for the cause of something.
    Detail,
    Info,
    Good,
    Warning,
    Problem,
}

const NAMES: [(Level, &str); 5] =
    [(Level::Detail, "DETAIL"), (Level::Info, "INFO"), (Level::Good, "OK"), (Level::Warning, "WARNING"), (Level::Problem, "PROBLEM")];

#[derive(Clone, PartialEq, Debug)]
pub struct Line {
    /// "2026-12-29 03:21:07.123", so sorting the text sorts the time
    pub at: String,
    pub level: Level,
    pub area: String,
    pub text: String,
}

impl Line {
    /// As it stands in the file; further lines of the text are indented.
    pub fn written(&self) -> String {
        let name = NAMES.iter().find(|n| n.0 == self.level).map_or("INFO", |n| n.1);
        format!("[{}] {name:<8} {:<9} {}", self.at, self.area, self.text.replace('\n', "\n    "))
    }

    fn read(line: &str) -> Option<Self> {
        let (at, rest) = stamp(line)?;
        let (name, rest) = rest.split_once(' ')?;
        let level = NAMES.iter().find(|n| n.1 == name)?.0;
        let (area, text) = rest.trim_start().split_once(' ')?;
        Some(Self { at: at.to_owned(), level, area: area.to_owned(), text: text.trim_start().to_owned() })
    }
}

/// Splits "[2026-12-29 03:21:07.123] words".
fn stamp(line: &str) -> Option<(&str, &str)> {
    let (at, rest) = line.strip_prefix('[')?.split_once("] ")?;
    (at.len() == 23 && at.is_ascii() && at.as_bytes()[4] == b'-' && at.as_bytes()[13] == b':').then_some((at, rest))
}

const KEPT: usize = 4000;
const BIGGEST: u64 = 2 << 20;

struct Book {
    lines: VecDeque<Line>,
    file: Option<File>,
    number: u64,
}

static BOOK: Mutex<Book> = Mutex::new(Book { lines: VecDeque::new(), file: None, number: 0 });

fn book() -> std::sync::MutexGuard<'static, Book> {
    // also usable while another thread is failing: that is when it matters most
    BOOK.lock().unwrap_or_else(|e| e.into_inner())
}

pub fn write(level: Level, area: &'static str, text: impl Into<String>) {
    let line = Line { at: win::now_stamp(), level, area: area.to_owned(), text: tidy(text.into().trim_end()) };
    let mut b = book();
    if let Some(f) = &mut b.file {
        let _ = f.write_all((line.written() + "\r\n").as_bytes());
    }
    b.lines.push_back(line);
    if b.lines.len() > KEPT {
        b.lines.pop_front();
    }
    b.number += 1;
}

pub fn detail(area: &'static str, text: impl Into<String>) {
    write(Level::Detail, area, text)
}
pub fn info(area: &'static str, text: impl Into<String>) {
    write(Level::Info, area, text)
}
pub fn good(area: &'static str, text: impl Into<String>) {
    write(Level::Good, area, text)
}
pub fn warn(area: &'static str, text: impl Into<String>) {
    write(Level::Warning, area, text)
}
pub fn problem(area: &'static str, text: impl Into<String>) {
    write(Level::Problem, area, text)
}

pub fn folder() -> Option<PathBuf> {
    Some(crate::data_dir::path()?.join("Logs"))
}

pub fn file() -> Option<PathBuf> {
    Some(folder()?.join("launcher.txt"))
}

/// The last words of a launcher that closed the way it should.
pub const CLOSED: &str = "Launcher closed";
pub const RESTARTS: &str = "Restarting as the new launcher";

/// Starts writing to the file and brings back what is in it. Says whether the launcher before this one closed normally.
pub fn open() -> bool {
    let Some(path) = file() else { return true };
    let _ = fs::create_dir_all(path.parent().unwrap_or(Path::new("")));
    let mut clean = true;
    let old = fs::read(&path).unwrap_or_default();
    let old = parse(&String::from_utf8_lossy(&old));
    if let Some(last) = old.last() {
        clean = last.text.starts_with(CLOSED) || last.text.starts_with(RESTARTS);
    }
    if fs::metadata(&path).is_ok_and(|m| m.len() > BIGGEST) {
        let _ = fs::rename(&path, path.with_file_name("launcher.before.txt"));
    }
    let file = OpenOptions::new().create(true).append(true).open(&path).ok();
    let mut b = book();
    b.file = file;
    b.lines = old.into_iter().rev().take(KEPT / 2).rev().collect();
    b.number += 1;
    clean
}

fn parse(text: &str) -> Vec<Line> {
    let mut out: Vec<Line> = Vec::new();
    for raw in text.lines() {
        if let Some(l) = Line::read(raw) {
            out.push(l);
        } else if let (Some(last), Some(more)) = (out.last_mut(), raw.strip_prefix("    ")) {
            last.text.push('\n');
            last.text.push_str(more);
        }
    }
    out
}

/// Goes up with every new line.
pub fn number() -> u64 {
    book().number
}

pub fn lines() -> Vec<Line> {
    book().lines.iter().cloned().collect()
}

pub fn clear() {
    let mut b = book();
    b.lines.clear();
    b.number += 1;
    if let (true, Some(path)) = (b.file.is_some(), file()) {
        let _ = OpenOptions::new().write(true).truncate(true).open(path);
    }
}

/// Logs get shown to others: the user's folder, which has their name in it, becomes "~".
pub fn tidy(text: &str) -> String {
    static HOME: std::sync::OnceLock<Option<String>> = std::sync::OnceLock::new();
    match HOME.get_or_init(|| std::env::var("USERPROFILE").ok().filter(|h| h.len() > 3)) {
        Some(home) => without(text, home),
        None => text.to_owned(),
    }
}

fn without(text: &str, home: &str) -> String {
    let mut out = text.to_owned();
    // also as it is written inside JSON
    for home in [home.replace('\\', "\\\\"), home.replace('\\', "/"), home.to_owned()] {
        // to_ascii_lowercase keeps every byte where it was
        let small = home.to_ascii_lowercase();
        let mut from = 0;
        while let Some(at) = out[from..].to_ascii_lowercase().find(&small).map(|a| a + from) {
            let end = at + home.len();
            if out[end..].chars().next().is_none_or(|c| !c.is_alphanumeric()) {
                out.replace_range(at..end, "~");
                from = at + 1;
            } else {
                from = end; // somebody whose name only starts the same
            }
        }
    }
    out
}

/// The client's logs.txt.
pub fn read_client(text: &str) -> Vec<Line> {
    let mut out: Vec<Line> = Vec::new();
    for raw in text.lines().filter(|l| !l.trim().is_empty()) {
        match stamp(raw) {
            Some((at, words)) => {
                let low = words.to_ascii_lowercase();
                let has = |w: &[&str]| w.iter().any(|w| low.contains(w));
                let module = low.starts_with("enabled ") || low.starts_with("disabled ");
                let level = match () {
                    _ if module => Level::Info,
                    _ if has(&["failed", "error", "exception", "crash"]) => Level::Problem,
                    _ if has(&["warning", "invalid", "timed out", "not found", "unsupported"]) => Level::Warning,
                    _ if has(&["initialized client!", "injection completed"]) => Level::Good,
                    _ => Level::Info,
                };
                let area = if module { "Module" } else { "Client" };
                out.push(Line { at: at.to_owned(), level, area: area.to_owned(), text: words.to_owned() });
            }
            None => {
                if let Some(last) = out.last_mut() {
                    last.text.push('\n');
                    last.text.push_str(raw);
                }
            }
        }
    }
    out
}

/// Keeps the client's log of the last game: the client starts its file anew every time.
pub fn keep_client_log() {
    let (Some(data), Some(folder)) = (crate::data_dir::path(), folder()) else { return };
    let log = data.join("logs.txt");
    let Ok(raw) = fs::read(&log) else { return };
    let text = String::from_utf8_lossy(&raw);
    let Some((at, _)) = text.lines().find_map(stamp) else { return };
    let name = format!("game {}.txt", at[..19].replace(':', "-"));
    let copy = folder.join(&name);
    if fs::create_dir_all(&folder).is_err() || fs::metadata(&copy).is_ok_and(|m| m.len() == raw.len() as u64) {
        return;
    }
    if fs::write(&copy, &raw).is_ok() {
        detail("Client", format!("Kept the client's log of the game before as Logs\\{name}"));
    }
    // the ten newest stay; their names sort by time
    let mut all: Vec<PathBuf> = fs::read_dir(&folder).into_iter().flatten().flatten().map(|e| e.path()).collect();
    all.retain(|p| p.file_name().and_then(|n| n.to_str()).is_some_and(|n| n.starts_with("game 2") && n.ends_with(".txt")));
    all.sort();
    for old in all.iter().rev().skip(10) {
        let _ = fs::remove_file(old);
    }
}

/// Settings change with every pixel of a dragged slider: this writes down what became of it once it is left alone.
#[derive(Default)]
pub struct Settled {
    told: Option<BTreeMap<String, String>>,
    now: BTreeMap<String, String>,
    since: Option<Instant>,
}

impl Settled {
    pub fn see(&mut self, now: BTreeMap<String, String>) {
        if self.told.is_none() {
            self.told = Some(now.clone());
        }
        if self.now != now {
            self.now = now;
            self.since = Some(Instant::now());
        }
    }

    /// What changed, as "name: old → new".
    pub fn changes(&mut self, at_once: bool) -> Vec<String> {
        if !self.since.is_some_and(|s| at_once || s.elapsed() > Duration::from_millis(1200)) {
            return Vec::new();
        }
        self.since = None;
        let told = self.told.replace(self.now.clone()).unwrap_or_default();
        self.now
            .iter()
            .filter(|(k, v)| told.get(*k) != Some(v))
            .map(|(k, v)| format!("{}: {} → {v}", k.replace('_', " "), told.get(k).map_or("nothing", |s| s)))
            .collect()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_is_written_can_be_read_again() {
        let l = |level, text: &str| Line { at: "2026-12-29 03:21:07.123".into(), level, area: "Game".into(), text: text.into() };
        let all = [l(Level::Info, "one"), l(Level::Problem, "two\nwith more\n  and more"), l(Level::Detail, "[x] three"), l(Level::Good, "a  b")];
        let text: String = all.iter().map(|l| l.written() + "\r\n").collect();
        assert_eq!(parse(&text), all);
        assert!(parse("junk\n[2026] INFO Game x\n    lost\n[aaaaaaaaaaaaaaaaaaaaaaa] INFO Game x").is_empty());
    }

    #[test]
    fn the_name_of_the_user_stays_out() {
        let home = r"C:\Users\Some One";
        assert_eq!(without(r"at C:\Users\Some One\a.dll and c:\users\some one", home), r"at ~\a.dll and ~");
        assert_eq!(without(r#"["C:\\Users\\Some One\\x"] C:/Users/Some One/y"#, home), r#"["~\\x"] ~/y"#);
        assert_eq!(without(r"C:\Users\Some Ones\a é", home), r"C:\Users\Some Ones\a é");
        assert_eq!(without("", home), "");
    }

    #[test]
    fn the_client_log() {
        let text = "[2026-12-28 22:35:49.694] ZipPackAccessStrategy VTable invalid!\n[2026-12-28 22:35:50.024] Initialized client!\r\n\
                    [2026-12-28 22:36:58.583] Enabled ErrorThing\nmore\n[2026-12-28 22:36:59.000] Failed to initialize client";
        let l = read_client(text);
        let got: Vec<_> = l.iter().map(|l| (l.level, l.area.as_str())).collect();
        assert_eq!(got, [(Level::Warning, "Client"), (Level::Good, "Client"), (Level::Info, "Module"), (Level::Problem, "Client")]);
        assert_eq!(l[2].text, "Enabled ErrorThing\nmore");
        assert!(read_client("no time here").is_empty());
    }

    #[test]
    fn only_the_end_of_a_drag_is_told() {
        let f = |v: &str| BTreeMap::from([("corner_size".to_owned(), v.to_owned()), ("other".to_owned(), "x".to_owned())]);
        let mut s = Settled::default();
        s.see(f("1"));
        assert!(s.changes(true).is_empty());
        for v in ["2", "3", "4"] {
            s.see(f(v));
            assert!(s.changes(false).is_empty());
        }
        assert_eq!(s.changes(true), ["corner size: 1 → 4"]);
        assert!(s.changes(true).is_empty());
    }
}
