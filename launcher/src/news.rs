//! News about Minecraft, from the feed of Mojang's own launcher: the stories, their pictures and the notes of each update.
//! Everything is kept in %LOCALAPPDATA%\Yorune\News, so it is there without internet too.

use crate::{logbook, self_update};
use eframe::egui::ColorImage;
use serde_json::Value;
use std::collections::HashSet;
use std::fs;
use std::path::PathBuf;
use std::sync::{mpsc, Arc, Mutex};
use std::thread;

const SITE: &str = "https://launchercontent.mojang.com/v2/";
/// How many of each kind are kept.
const MOST: usize = 24;

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Kind {
    News,
    Update,
}

#[derive(Clone, PartialEq, Debug)]
pub struct Story {
    pub id: String,
    pub kind: Kind,
    pub title: String,
    /// The version of an update.
    pub version: String,
    /// 2026-12-29
    pub date: String,
    pub text: String,
    /// Name of the picture on the site.
    pub picture: Option<String>,
    /// Where minecraft.net says more.
    pub link: Option<String>,
    /// File with everything that changed.
    pub notes: Option<String>,
}

/// One paragraph of an update's notes.
#[derive(Clone, PartialEq, Debug)]
pub enum Part {
    Head(u8, String),
    Point(u8, String),
    Text(String),
}

pub enum Got {
    Stories(Result<Vec<Story>, String>),
    Picture(String, Option<ColorImage>),
    Notes(String, Option<Vec<Part>>),
}

enum Job {
    Stories,
    Picture(String),
    Notes(String),
}

/// The threads that get things, so that the window never waits.
pub struct Fetcher {
    jobs: mpsc::Sender<Job>,
    pub got: mpsc::Receiver<Got>,
}

impl Fetcher {
    pub fn new(wake: impl Fn() + Clone + Send + 'static) -> Self {
        let (jobs, todo) = mpsc::channel();
        let (tx, got) = mpsc::channel();
        let todo = Arc::new(Mutex::new(todo));
        for _ in 0..3 {
            let (todo, tx, wake) = (todo.clone(), tx.clone(), wake.clone());
            thread::spawn(move || loop {
                let job = match todo.lock() {
                    Ok(q) => q.recv(),
                    Err(_) => return,
                };
                let answer = match job {
                    Ok(Job::Stories) => Got::Stories(stories()),
                    Ok(Job::Picture(name)) => {
                        let image = picture(&name);
                        Got::Picture(name, image)
                    }
                    Ok(Job::Notes(name)) => {
                        let parts = notes(&name);
                        Got::Notes(name, parts)
                    }
                    Err(_) => return,
                };
                if tx.send(answer).is_err() {
                    return;
                }
                wake();
            });
        }
        Self { jobs, got }
    }

    pub fn stories(&self) {
        let _ = self.jobs.send(Job::Stories);
    }
    pub fn picture(&self, name: &str) {
        let _ = self.jobs.send(Job::Picture(name.to_owned()));
    }
    pub fn notes(&self, name: &str) {
        let _ = self.jobs.send(Job::Notes(name.to_owned()));
    }
}

fn folder() -> Option<PathBuf> {
    Some(crate::data_dir::path()?.join("News"))
}

/// Only plain names: they become part of an address and of a file name.
fn plain(name: &str) -> bool {
    !name.is_empty() && name.len() < 160 && !name.starts_with('.') && !name.contains("..") && name.bytes().all(|b| b.is_ascii_alphanumeric() || b"._-".contains(&b))
}

/// From the disk if it is there, or else from the site. The lists are asked for anew each time, and the disk is for when that fails.
fn fetch(address: &str, file: &str, most: usize, anew: bool) -> Result<Vec<u8>, String> {
    let kept = folder().map(|f| f.join(file));
    let old = || kept.as_ref().and_then(|p| fs::read(p).ok()).filter(|b| !b.is_empty());
    if let Some(b) = old().filter(|_| !anew) {
        return Ok(b);
    }
    match self_update::get(&format!("{SITE}{address}"), most, &|_, _| {}) {
        Ok(b) => {
            if let Some(p) = &kept {
                let _ = p.parent().map(fs::create_dir_all);
                let _ = fs::write(p, &b);
            }
            Ok(b)
        }
        Err(e) => old().ok_or(e),
    }
}

fn stories() -> Result<Vec<Story>, String> {
    let list = |name: &str, read: fn(&Value) -> Option<Story>| -> Result<Vec<Story>, String> {
        let raw = fetch(name, name, 4 << 20, true)?;
        let all: Value = serde_json::from_slice(&raw).map_err(|e| e.to_string())?;
        Ok(all["entries"].as_array().ok_or("no stories in it")?.iter().filter_map(read).take(MOST).collect())
    };
    let (news, updates) = (list("news.json", read_news), list("bedrockPatchNotes.json", read_update));
    for e in [&news, &updates].into_iter().filter_map(|r| r.as_ref().err()) {
        logbook::warn("News", format!("Could not get part of the Minecraft news: {e}"));
    }
    let mut all = match (news, updates) {
        (Err(e), Err(_)) => return Err(e),
        (a, b) => [a.unwrap_or_default(), b.unwrap_or_default()].concat(),
    };
    all.sort_by(|a, b| b.date.cmp(&a.date));
    tidy(&all);
    Ok(all)
}

/// Throws away the pictures and notes of stories that are gone.
fn tidy(all: &[Story]) {
    let used: HashSet<String> = all.iter().flat_map(|s| [s.picture.as_ref().map(|p| format!("pic_{p}")), s.notes.as_ref().map(|n| format!("note_{n}"))]).flatten().collect();
    let Some(files) = folder().and_then(|f| fs::read_dir(f).ok()) else { return };
    for f in files.flatten() {
        let name = f.file_name().to_string_lossy().into_owned();
        if (name.starts_with("pic_") || name.starts_with("note_")) && !used.contains(&name) {
            let _ = fs::remove_file(f.path());
        }
    }
}

fn word(v: &Value) -> String {
    // one line, without anything a screen cannot show
    v.as_str().unwrap_or_default().split_whitespace().collect::<Vec<_>>().join(" ").chars().filter(|c| !c.is_control()).take(1200).collect()
}

fn read_common(e: &Value, kind: Kind, image: &Value) -> Option<Story> {
    let title = word(&e["title"]);
    let date: String = e["date"].as_str()?.chars().take(10).collect();
    if title.is_empty() || days(&date).is_none() {
        return None;
    }
    let picture = image["url"].as_str().and_then(|u| u.strip_prefix("/v2/images/")).filter(|n| plain(n)).map(str::to_owned);
    Some(Story { id: word(&e["id"]), kind, title, version: String::new(), date, text: String::new(), picture, link: None, notes: None })
}

/// What is for this edition of the game; the feed has Java and the other games in it too.
fn read_news(e: &Value) -> Option<Story> {
    let here = e["newsType"].as_array().is_some_and(|k| k.iter().any(|k| k == "Bedrock"));
    if !here || matches!(e["category"].as_str(), Some(c) if c.contains("Java") || c.contains("Dungeons") || c.contains("Legends")) {
        return None;
    }
    let mut s = read_common(e, Kind::News, &e["newsPageImage"])?;
    s.text = word(&e["text"]);
    s.link = e["readMoreLink"].as_str().and_then(good_link);
    Some(s)
}

fn read_update(e: &Value) -> Option<Story> {
    if e["patchNoteType"].as_str().is_some_and(|k| k != "retail") {
        return None;
    }
    let mut s = read_common(e, Kind::Update, &e["image"])?;
    s.version = word(&e["version"]);
    s.text = word(&e["shortText"]);
    // it often begins with its own title, glued to the first word
    if let Some(rest) = s.text.strip_prefix(s.title.as_str()) {
        s.text = rest.trim_start().to_owned();
    }
    if !s.text.is_empty() && !s.text.ends_with(['.', '!', '?']) {
        s.text.push_str("...");
    }
    s.notes = e["contentPath"].as_str().and_then(|p| p.strip_prefix("bedrockPatchNotes/")).filter(|n| plain(n)).map(str::to_owned);
    Some(s)
}

/// Only Minecraft's own site is ever opened.
fn good_link(url: &str) -> Option<String> {
    let rest = url.strip_prefix("https://")?;
    let host = rest.split(['/', '?', '#']).next()?;
    let ours = host == "minecraft.net" || host.ends_with(".minecraft.net") && host.bytes().all(|b| b.is_ascii_alphanumeric() || b"-.".contains(&b));
    (ours && url.len() < 400 && url.bytes().all(|b| b.is_ascii_graphic() && !b"\"'<>\\^`{|}".contains(&b))).then(|| url.to_owned())
}

fn picture(name: &str) -> Option<ColorImage> {
    if !plain(name) {
        return None;
    }
    let file = format!("pic_{name}");
    let raw = fetch(&format!("images/{name}"), &file, 6 << 20, false).map_err(|e| logbook::detail("News", format!("No picture {name}: {e}"))).ok()?;
    let image = decode(&raw);
    if image.is_none() {
        // half a file: get it again another time
        if let Some(p) = folder().map(|f| f.join(&file)) {
            let _ = fs::remove_file(p);
        }
    }
    image
}

fn decode(raw: &[u8]) -> Option<ColorImage> {
    let mut reader = image::ImageReader::new(std::io::Cursor::new(raw)).with_guessed_format().ok()?;
    let mut limits = image::Limits::default();
    limits.max_image_width = Some(5000);
    limits.max_image_height = Some(5000);
    limits.max_alloc = Some(128 << 20);
    reader.limits(limits);
    let mut image = reader.decode().ok()?;
    if image.width() > 900 || image.height() > 900 {
        image = image.resize(900, 900, image::imageops::FilterType::Triangle);
    }
    let rgba = image.to_rgba8();
    Some(ColorImage::from_rgba_unmultiplied([rgba.width() as usize, rgba.height() as usize], &rgba))
}

fn notes(name: &str) -> Option<Vec<Part>> {
    if !plain(name) {
        return None;
    }
    let raw = fetch(&format!("bedrockPatchNotes/{name}"), &format!("note_{name}"), 4 << 20, false).ok()?;
    let all: Value = serde_json::from_slice(&raw).ok()?;
    Some(parts(all["body"].as_str()?)).filter(|p| !p.is_empty())
}

/// The words of a page, without its code: headings, points and paragraphs.
fn parts(html: &str) -> Vec<Part> {
    let (mut out, mut text, mut lists) = (Vec::new(), String::new(), 0u8);
    let mut next = Part::Text(String::new());
    let mut hidden = false;
    let mut rest = html;
    let mut close = |text: &mut String, next: &Part| {
        let words = unescape(text).split_whitespace().collect::<Vec<_>>().join(" ");
        text.clear();
        if !words.is_empty() && out.len() < 1500 {
            out.push(match next {
                Part::Head(n, _) => Part::Head(*n, words),
                Part::Point(n, _) => Part::Point(*n, words),
                Part::Text(_) => Part::Text(words),
            });
        }
    };
    while let Some(at) = rest.find('<') {
        if !hidden {
            text.push_str(&rest[..at]);
        }
        let Some(end) = rest[at..].find('>') else { break };
        let tag = &rest[at + 1..at + end];
        rest = &rest[at + end + 1..];
        let shut = tag.starts_with('/');
        let name: String = tag.trim_start_matches('/').chars().take_while(char::is_ascii_alphanumeric).collect::<String>().to_ascii_lowercase();
        match name.as_str() {
            "script" | "style" => hidden = !shut,
            "h1" | "h2" | "h3" | "h4" | "h5" | "h6" => {
                close(&mut text, &next);
                next = if shut { Part::Text(String::new()) } else { Part::Head(name.as_bytes()[1] - b'0', String::new()) };
            }
            "ul" | "ol" => {
                close(&mut text, &next);
                lists = if shut { lists.saturating_sub(1) } else { (lists + 1).min(6) };
                next = if lists > 0 { Part::Point(lists, String::new()) } else { Part::Text(String::new()) };
            }
            "li" => {
                close(&mut text, &next);
                next = Part::Point(lists.max(1), String::new());
            }
            "p" | "div" | "br" | "tr" | "pre" | "table" => close(&mut text, &next),
            "td" | "th" => text.push(' '),
            _ => {}
        }
    }
    text.push_str(rest);
    close(&mut text, &next);
    out
}

fn unescape(s: &str) -> String {
    let mut out = String::with_capacity(s.len());
    let mut rest = s;
    while let Some(at) = rest.find('&') {
        out.push_str(&rest[..at]);
        rest = &rest[at..];
        let code = rest.char_indices().take(12).find(|(_, c)| *c == ';').map(|(i, _)| i);
        let letter = code.and_then(|e| match &rest[1..e] {
            "amp" => Some('&'),
            "lt" => Some('<'),
            "gt" => Some('>'),
            "quot" => Some('"'),
            "apos" => Some('\''),
            "nbsp" => Some(' '),
            n => n.strip_prefix('#').and_then(|n| match n.strip_prefix(['x', 'X']) {
                Some(h) => u32::from_str_radix(h, 16).ok(),
                None => n.parse().ok(),
            }).and_then(char::from_u32),
        });
        match (code, letter) {
            (Some(e), Some(c)) => {
                out.push(c);
                rest = &rest[e + 1..];
            }
            _ => {
                out.push('&');
                rest = &rest[1..];
            }
        }
    }
    out + rest
}

/// Days since 1970 of a date like 2026-12-29.
fn days(date: &str) -> Option<i64> {
    let mut n = date.split('-').map(|x| x.parse::<i64>().ok());
    let (y, m, d) = (n.next()??, n.next()??, n.next()??);
    if n.next().is_some() || !(1970..3000).contains(&y) || !(1..=12).contains(&m) || !(1..=31).contains(&d) {
        return None;
    }
    let (y, m) = if m > 2 { (y, m - 3) } else { (y - 1, m + 9) };
    Some(y * 365 + y / 4 - y / 100 + y / 400 + (m * 153 + 2) / 5 + d - 719_469)
}

/// How many days ago that was; never less than none.
pub fn days_ago(date: &str) -> i64 {
    let today = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_secs() as i64 / 86_400);
    days(date).map_or(0, |d| (today - d).max(0))
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn dates() {
        assert_eq!(days("1970-01-01"), Some(0));
        assert_eq!(days("2000-02-29"), Some(11_016));
        assert_eq!(days("2026-12-29"), Some(20_816));
        assert!(["", "2026", "2026-13-01", "2026-12-29-1", "x-y-z"].iter().all(|d| days(d).is_none()));
    }

    #[test]
    fn stories_of_this_game_only() {
        let story = |category: &str, kinds: Value, link: &str, image: &str| json!({"title": " Big  news ", "category": category, "date": "2026-12-26", "text": "Hello\nyou", "newsPageImage": {"url": image}, "readMoreLink": link, "newsType": kinds, "id": "a"});
        let s = read_news(&story("Minecraft for Windows", json!(["News page", "Bedrock"]), "https://www.minecraft.net/article/x?OCID=Launcher", "/v2/images/A1.png")).unwrap();
        assert_eq!((s.title.as_str(), s.text.as_str(), s.picture.as_deref(), s.link.is_some()), ("Big news", "Hello you", Some("A1.png"), true));
        assert!(read_news(&story("Minecraft: Java Edition", json!(["Java", "Bedrock"]), "", "")).is_none());
        assert!(read_news(&story("Minecraft for Windows", json!(["Java"]), "", "")).is_none());
        for bad in ["/v2/images/../../x.png", "https://evil.example/a.png", "/v2/images/a/b.png", "/v2/images/"] {
            assert!(read_news(&story("Minecraft for Windows", json!(["Bedrock"]), "", bad)).unwrap().picture.is_none(), "{bad}");
        }
        assert!(read_news(&json!({"title": 5})).is_none() && read_update(&json!(null)).is_none());
        let u = read_update(&json!({"title": "26.60 Changelog", "version": "26.60", "patchNoteType": "retail", "date": "2026-10-27T10:00:00Z", "shortText": "26.60 ChangelogBrrr! Cold", "contentPath": "bedrockPatchNotes/ab12.json", "image": {"url": "/v2/images/26.60.jpg"}})).unwrap();
        assert_eq!((u.date.as_str(), u.text.as_str(), u.notes.as_deref()), ("2026-10-27", "Brrr! Cold...", Some("ab12.json")));
    }

    #[test]
    fn only_minecrafts_site_is_opened() {
        assert!(good_link("https://www.minecraft.net/article/farm-it?OCID=Launcher").is_some() && good_link("https://minecraft.net/x").is_some());
        for bad in ["http://www.minecraft.net/", "https://minecraft.net.evil.com/", "https://evilminecraft.net/", "https://evil.com/.minecraft.net", "https://a@evil.com/", "https://x@y.minecraft.net/", "file:///C:/x", "https://www.minecraft.net/ & calc", ""] {
            assert!(good_link(bad).is_none(), "{bad}");
        }
    }

    #[test]
    fn notes_without_their_code() {
        let p = parts("<p>Hi &amp; <b>bye</b>!<h1>Caves</h1><ul><li>One<ul><li>Two &lt;3<li>&#8217;x&bogus;</ul><li>Three</ul><script>alert(1)</script><p>End");
        let s = |x: &str| x.to_owned();
        assert_eq!(p, [Part::Text(s("Hi & bye!")), Part::Head(1, s("Caves")), Part::Point(1, s("One")), Part::Point(2, s("Two <3")), Part::Point(2, s("\u{2019}x&bogus;")), Part::Point(1, s("Three")), Part::Text(s("End"))]);
        assert!(parts("").is_empty() && parts("<<<>>&#99999999;&").len() < 3 && parts("a<b").len() == 1);
    }

    #[test]
    fn broken_pictures() {
        assert!(decode(b"").is_none() && decode(b"\x89PNG\r\n\x1a\nxxxx").is_none() && decode(b"\xff\xd8\xff\xe0 no").is_none());
    }
}
