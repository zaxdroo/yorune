use serde::{Deserialize, Serialize};
use std::fs;
use std::path::PathBuf;

#[derive(Clone, Debug, Serialize, Deserialize)]
#[serde(default)]
pub struct LauncherConfig {
    pub selected_dll: Option<String>,
    pub scan_dirs: Vec<String>,
    pub load_delay_ms: u32,
    pub close_on_load: bool,
    pub grant_uwp_acl: bool,
    pub auto_load_on_launch: bool,

    // Launcher theme & appearance
    pub launcher_theme: usize,
    pub custom_accent: Option<[u8; 3]>,
    pub show_halftone: bool,
    pub halftone_strength: f32,
    pub launcher_corners: u8, // 0=Rounded, 1=Soft, 2=Sharp
    pub border_weight: u8,    // 0=Thin, 1=Normal, 2=Bold

    // Mascot motion preferences
    pub mascot_animated: bool,
    pub mascot_sparkles: bool,
    pub mascot_cursor_lean: bool,

    pub language: u8,   // column of lang_table: 0=English
    pub welcomed: bool, // the welcome screen has been closed once
    /// Ask GitHub now and then whether there is a newer launcher.
    pub check_updates: bool,
    pub layout: u8, // 0 = tabs on the left, 1 = tabs along the top
    /// Show news about Minecraft, from Mojang's own launcher feed.
    pub news: bool,
    /// The newest story when the news were last opened.
    pub news_seen: String,
    pub news_turn: u8,  // 0 = never, 1 = fast, 2 = normal, 3 = slow
    pub news_about: u8, // 0 = all, 1 = updates of the game, 2 = the rest
    pub check_every: u8, // 0 = 10 minutes, 1 = 30, 2 = 2 hours

    // The window
    pub window_size: [f32; 2],
    pub ui_size: f32, // 1 = normal
    pub start_full: bool,
    pub was_full: bool,
    pub keep_size: bool,
    pub on_top: bool,

    pub side_mascot: bool,
    pub mascot_naps: bool,
    pub minimize_on_load: bool,
    pub start_page: u8, // 0 = Play, 1 = Modules, 2 = News, 3 = the last one
    pub last_page: u8,

    // Your own modules
    pub own_modules: bool,
    pub editor_size: u8, // 0 = small, 1 = normal, 2 = big
    pub editor_help: bool,

    /// Shows how many play with Yorune right now, and counts you in while you do.
    pub live_players: bool,
    /// Your character on the Play page, in place of her.
    pub show_character: bool,
    /// One of your own skins; empty = the one you wear in the game.
    pub shown_skin: String,
}

impl Default for LauncherConfig {
    fn default() -> Self {
        let mut dirs = Vec::new();
        if let Ok(exe) = std::env::current_exe() {
            if let Some(dir) = exe.parent() {
                dirs.push(dir.to_string_lossy().into_owned());
                // If running from target/release inside workspace, also scan workspace root.
                if let Some(p1) = dir.parent() {
                    if let Some(p2) = p1.parent() {
                        if let Some(ws) = p2.parent() {
                            let s = ws.to_string_lossy().into_owned();
                            if !dirs.contains(&s) {
                                dirs.push(s);
                            }
                        }
                    }
                }
            }
        }
        if let Ok(cwd) = std::env::current_dir() {
            let s = cwd.to_string_lossy().into_owned();
            if !dirs.contains(&s) {
                dirs.push(s);
            }
        }
        Self {
            selected_dll: None,
            scan_dirs: dirs,
            load_delay_ms: 2500,
            close_on_load: false,
            grant_uwp_acl: true,
            auto_load_on_launch: false,

            launcher_theme: 0,
            custom_accent: None,
            show_halftone: true,
            halftone_strength: 1.0,
            launcher_corners: 0,
            border_weight: 1,

            mascot_animated: true,
            mascot_sparkles: true,
            mascot_cursor_lean: true,

            language: 0,
            welcomed: false,
            check_updates: true,
            layout: 0,
            news: true,
            news_seen: String::new(),
            news_turn: 2,
            news_about: 0,
            check_every: 1,
            window_size: [1160.0, 700.0],
            ui_size: 1.0,
            start_full: false,
            was_full: false,
            keep_size: true,
            on_top: false,
            side_mascot: true,
            mascot_naps: true,
            minimize_on_load: false,
            start_page: 0,
            last_page: 0,
            own_modules: true,
            editor_size: 1,
            editor_help: true,
            live_players: true,
            show_character: true,
            shown_skin: String::new(),
        }
    }
}

impl LauncherConfig {
    pub fn path() -> Option<PathBuf> {
        Some(crate::data_dir::path()?.join("launcher.json"))
    }

    pub fn load() -> Self {
        let Some(p) = Self::path() else {
            return Self::default();
        };
        let Ok(raw) = fs::read_to_string(p) else {
            return Self::default();
        };
        let mut cfg: Self = serde_json::from_str(&raw).unwrap_or_else(|e| {
            crate::logbook::warn("Settings", format!("launcher.json could not be understood, so everything is as new: {e}"));
            Self::default()
        });
        cfg.tidy();
        cfg
    }

    /// Settings that were saved into a file.
    pub fn from_file(path: &std::path::Path) -> Option<Self> {
        let raw: serde_json::Value = serde_json::from_str(&fs::read_to_string(path).ok()?).ok()?;
        raw.get("launcher_theme")?; // any other file would count as "everything as new"
        let mut cfg: Self = serde_json::from_value(raw).ok()?;
        cfg.tidy();
        Some(cfg)
    }

    /// Nothing outside of its limits, whatever the file says.
    fn tidy(&mut self) {
        let cfg = self;
        if cfg.scan_dirs.is_empty() {
            cfg.scan_dirs = Self::default().scan_dirs;
        }
        cfg.load_delay_ms = cfg.load_delay_ms.clamp(500, 15_000);
        cfg.halftone_strength = cfg.halftone_strength.clamp(0.25, 1.8);
        cfg.launcher_corners = cfg.launcher_corners.min(2);
        cfg.border_weight = cfg.border_weight.min(2);
        cfg.language = cfg.language.min(7);
        cfg.layout = cfg.layout.min(1);
        let sane = |v: f32, low: f32, high: f32, normal: f32| if v.is_finite() { v.clamp(low, high) } else { normal };
        cfg.window_size = [sane(cfg.window_size[0], 700.0, 8000.0, 1160.0), sane(cfg.window_size[1], 434.0, 5000.0, 700.0)];
        cfg.ui_size = sane(cfg.ui_size, 0.8, 1.4, 1.0);
        cfg.halftone_strength = sane(cfg.halftone_strength, 0.25, 1.8, 1.0);
        cfg.news_turn = cfg.news_turn.min(3);
        cfg.news_about = cfg.news_about.min(2);
        cfg.check_every = cfg.check_every.min(2);
        cfg.start_page = cfg.start_page.min(3);
        cfg.editor_size = cfg.editor_size.min(2);
    }

    /// Every setting by name, for the log.
    pub fn fields(&self) -> std::collections::BTreeMap<String, String> {
        let all = serde_json::to_value(self).ok().and_then(|v| v.as_object().cloned()).unwrap_or_default();
        all.into_iter().map(|(k, v)| (k, crate::logbook::tidy(&v.to_string()))).collect()
    }

    pub fn save(&self) {
        let Some(p) = Self::path() else { return };
        if let Some(dir) = p.parent() {
            let _ = fs::create_dir_all(dir);
        }
        if let Ok(s) = serde_json::to_string_pretty(self) {
            if let Err(e) = fs::write(&p, s) {
                crate::logbook::problem("Settings", format!("Could not save {}: {e}", p.display()));
            }
        }
    }
}
