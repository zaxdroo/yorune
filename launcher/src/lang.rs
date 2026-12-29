//! The launcher's languages. The words are in `lang_table.rs`, made by `lang_26_71.py`;
//! the English phrase in the code is the key, so anything not listed simply stays English.

use crate::lang_table::TABLE;
use std::borrow::Cow;
use std::collections::HashMap;
use std::sync::atomic::{AtomicU8, Ordering};
use std::sync::OnceLock;

/// Each language under its own name, in the table's column order.
pub const NAMES: [&str; 8] = ["English", "Español", "Português", "Français", "Deutsch", "Русский", "中文", "日本語"];
pub const JAPANESE: u8 = 7;

static CURRENT: AtomicU8 = AtomicU8::new(0);

pub fn set(language: u8) {
    CURRENT.store(language.min(NAMES.len() as u8 - 1), Ordering::Relaxed);
}

pub fn current() -> u8 {
    CURRENT.load(Ordering::Relaxed)
}

pub fn t(english: &str) -> &str {
    static ROWS: OnceLock<HashMap<&'static str, &'static [&'static str; 8]>> = OnceLock::new();
    let rows = ROWS.get_or_init(|| TABLE.iter().map(|r| (r[0], r)).collect());
    match rows.get(english) {
        Some(row) => row[current() as usize],
        None => english,
    }
}

fn fill(template: &str, args: &[String]) -> String {
    let mut parts = template.split("{}");
    let mut out = parts.next().unwrap_or_default().to_owned();
    let mut args = args.iter();
    for part in parts {
        match args.next() {
            Some(a) => out.push_str(a),
            None => out.push_str("{}"),
        }
        out.push_str(part);
    }
    out
}

/// A translated phrase with `{}` filled in.
pub fn tf(template: &str, args: &[&dyn std::fmt::Display]) -> String {
    let args: Vec<String> = args.iter().map(|a| a.to_string()).collect();
    fill(t(template), &args)
}

/// A message kept in English and translated when shown, so it follows a language change
/// and the launcher's log stays readable to whoever is helping.
#[derive(Clone, PartialEq, Eq)]
pub struct Msg {
    key: Cow<'static, str>,
    args: Vec<String>,
}

impl Msg {
    pub fn new(key: &'static str) -> Self {
        Self { key: Cow::Borrowed(key), args: Vec::new() }
    }

    pub fn with(key: &'static str, args: &[&dyn std::fmt::Display]) -> Self {
        Self { key: Cow::Borrowed(key), args: args.iter().map(|a| a.to_string()).collect() }
    }

    /// Text from Windows or elsewhere that has no translation.
    pub fn raw(text: impl Into<String>) -> Self {
        Self { key: Cow::Owned(text.into()), args: Vec::new() }
    }

    pub fn is(&self, key: &str) -> bool {
        self.key == key
    }

    pub fn shown(&self) -> String {
        fill(t(&self.key), &self.args)
    }

    pub fn english(&self) -> String {
        fill(&self.key, &self.args)
    }
}
