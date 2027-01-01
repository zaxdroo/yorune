use crate::character::Character;
use crate::builds::{scan_dll_builds, strip_verbatim, Compat, DllBuild};
use crate::lang::{self, t, tf, Msg};
use crate::launcher_cfg::LauncherConfig;
use crate::live::Live;
use crate::logbook;
use crate::self_update;
use crate::theme::{
    self, accent_button, big_button, black, body, bold, button, card, heading, label, link, mono, pill, section_label, segmented,
    toggle, Art, Palette, LAUNCHER_THEMES,
};
use crate::ui_config::{UiConfig, EXTRA_SWATCHES, LOOK_YORUNE, PRESETS};
use crate::updater;
use crate::win;
use eframe::egui::{
    self, Align2, Color32, CornerRadius, Label, Pos2, Rect, RichText, ScrollArea, Sense, Stroke, StrokeKind, UiBuilder,
    Vec2,
};
use std::collections::{HashMap, HashSet};
use std::fs;
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{mpsc, Arc};
use std::thread;
use std::time::{Duration, Instant};

pub mod window;
mod create_page;
mod modules_page;
mod locker_page;
mod logs_page;
mod news_page;
mod settings_page;
mod sidebar;
mod skins_page;
use locker_page::LockerPage;
use skins_page::SkinsPage;
use logs_page::LogsPage;
use modules_page::ModulesPage;
use news_page::NewsDesk;
use create_page::CreatePage;
use settings_page::SettingsPage;
use window::Window;
use sidebar::{Posing, SIDE_W};

#[derive(Clone, Copy, PartialEq, Eq)]
enum Tab {
    Launch,
    Modules,
    /// your character, and skins
    Skins,
    /// emotes, and things to wear
    Locker,
    /// your own modules, and the offsets
    Create,
    Builds,
    Theme,
    Logs,
    Updates,
    Settings,
    Credits,
    /// Not in the list of tabs: the headline at the top right opens it.
    News,
}

enum WorkerMsg {
    Status(Msg),
    Installed(Vec<win::Installed>),
    JobDone { ok: bool, msg: Msg, loaded: bool },
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum Start {
    Waiting,
    Running,
    Quit,
}

fn hex_rgb(c: [u8; 3]) -> String {
    format!("#{:02X}{:02X}{:02X}", c[0], c[1], c[2])
}

/// What the client's own log says about a start that began after `since`.
fn client_start_state(since: std::time::SystemTime) -> Start {
    let Some(dir) = crate::data_dir::path() else { return Start::Waiting };
    let log = dir.join("logs.txt");
    let fresh = fs::metadata(&log).and_then(|m| m.modified()).map(|t| t >= since).unwrap_or(false);
    if !fresh {
        return Start::Waiting;
    }
    let bytes = fs::read(&log).unwrap_or_default();
    let text = String::from_utf8_lossy(&bytes);
    let run = text.rsplit("Starting up...").next().unwrap_or("");
    if run.contains("Failed to initialize client") {
        return Start::Quit;
    }
    if run.contains("Initialized client!") {
        return Start::Running;
    }
    Start::Waiting
}

/// The last lines of the client's log, for when it did not start.
fn client_last_words(since: std::time::SystemTime) -> String {
    let log = crate::data_dir::path().map(|d| d.join("logs.txt")).unwrap_or_default();
    if !fs::metadata(&log).and_then(|m| m.modified()).is_ok_and(|t| t >= since) {
        return "It wrote nothing to its log.".to_owned();
    }
    let raw = fs::read(&log).unwrap_or_default();
    let text = String::from_utf8_lossy(&raw).into_owned();
    let lines: Vec<&str> = text.lines().collect();
    format!("The last it wrote:\n{}", lines[lines.len().saturating_sub(5)..].join("\n"))
}

struct Spark {
    /// Position normalized to the mascot rect (0..1).
    x: f32,
    y: f32,
    vx: f32,
    vy: f32,
    born: Instant,
    life: f32,
    size: f32,
    rot: f32,
    spin: f32,
    accent: bool,
}

struct MascotAnim {
    start: Instant,
    rng: u64,
    next_blink: Instant,
    blink_end: Option<Instant>,
    double_blink: bool,
    was_hovering: bool,
    was_over_launch: bool,
    hover_pop_at: Option<Instant>,
    happy_until: Option<Instant>,
    click_at: Option<Instant>,
    shake_at: Option<Instant>,
    lean_x: f32,
    lean_ang: f32,
    sparks: Vec<Spark>,
}

impl MascotAnim {
    fn new() -> Self {
        let now = Instant::now();
        let seed = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .map(|d| d.as_nanos() as u64)
            .unwrap_or(0x9E37_79B9_7F4A_7C15)
            ^ 0xA076_1D64_78BD_642F;
        let mut s = Self {
            start: now,
            rng: if seed == 0 { 1 } else { seed },
            next_blink: now + Duration::from_millis(1800),
            blink_end: None,
            double_blink: false,
            was_hovering: false,
            was_over_launch: false,
            hover_pop_at: None,
            happy_until: None,
            click_at: None,
            shake_at: None,
            lean_x: 0.0,
            lean_ang: 0.0,
            sparks: Vec::new(),
        };
        s.next_blink = now + Duration::from_secs_f32(s.rand_range(1.6, 3.0));
        s
    }

    fn rand01(&mut self) -> f32 {
        let mut x = self.rng;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        self.rng = x;
        ((x >> 40) as f32) / ((1u32 << 24) as f32)
    }

    fn rand_range(&mut self, lo: f32, hi: f32) -> f32 {
        lo + (hi - lo) * self.rand01()
    }

    fn spawn_sparks(&mut self, count: usize, burst: bool) {
        let now = Instant::now();
        let anchors = [(0.22, 0.24), (0.74, 0.16), (0.82, 0.34), (0.16, 0.42), (0.48, 0.09)];
        for i in 0..count {
            if self.sparks.len() >= 18 {
                self.sparks.remove(0);
            }
            let (ax, ay) = anchors[i % anchors.len()];
            let accent = i % 2 == 0;
            let spread = if burst { 0.16 } else { 0.10 };
            let vx = self.rand_range(-spread, spread) + if ax < 0.5 { -0.04 } else { 0.04 };
            let vy = self.rand_range(-0.18, -0.09);
            let sp = Spark {
                x: ax + self.rand_range(-0.04, 0.04),
                y: ay + self.rand_range(-0.04, 0.04),
                vx,
                vy,
                born: now,
                life: self.rand_range(0.55, if burst { 1.15 } else { 0.85 }),
                size: self.rand_range(if burst { 8.0 } else { 6.5 }, if burst { 15.0 } else { 11.5 }),
                rot: self.rand_range(0.0, std::f32::consts::FRAC_PI_2),
                spin: self.rand_range(-1.6, 1.6),
                accent,
            };
            self.sparks.push(sp);
        }
    }

    fn trigger_happy(&mut self, secs: f32, sparks: usize, burst: bool, with_sparks: bool) {
        let now = Instant::now();
        let until = now + Duration::from_secs_f32(secs);
        self.happy_until = Some(match self.happy_until {
            Some(prev) if prev > until => prev,
            _ => until,
        });
        self.click_at = Some(now);
        self.shake_at = None;
        self.blink_end = None;
        self.double_blink = false;
        if with_sparks {
            self.spawn_sparks(sparks, burst);
        }
    }

    fn trigger_perk(&mut self) {
        self.hover_pop_at = Some(Instant::now());
    }

    fn trigger_shake(&mut self) {
        self.shake_at = Some(Instant::now());
        self.happy_until = None;
    }

    fn is_happy(&self, now: Instant) -> bool {
        self.happy_until.is_some_and(|t| now < t)
    }

    fn is_blinking(&self, now: Instant) -> bool {
        self.blink_end.is_some_and(|t| now < t)
    }

    fn is_active(&self, now: Instant) -> bool {
        self.is_happy(now)
            || self.is_blinking(now)
            || self.hover_pop_at.is_some_and(|t| now.duration_since(t).as_secs_f32() < 0.35)
            || self.click_at.is_some_and(|t| now.duration_since(t).as_secs_f32() < 0.45)
            || self.shake_at.is_some_and(|t| now.duration_since(t).as_secs_f32() < 0.55)
            || !self.sparks.is_empty()
    }

    fn tick(&mut self, now: Instant, dt: f32, pointer_norm: Option<Vec2>, animate: bool) {
        if !animate {
            self.blink_end = None;
            self.sparks.clear();
            self.lean_x = 0.0;
            self.lean_ang = 0.0;
            return;
        }
        if self.is_happy(now) {
            if self.next_blink < now + Duration::from_millis(900) {
                self.next_blink = now + Duration::from_secs_f32(self.rand_range(1.4, 2.8));
            }
        } else if let Some(end) = self.blink_end {
            if now >= end {
                self.blink_end = None;
                if self.double_blink {
                    self.double_blink = false;
                    self.next_blink = now + Duration::from_millis(125);
                } else {
                    self.next_blink = now + Duration::from_secs_f32(self.rand_range(2.6, 5.4));
                }
            }
        } else if now >= self.next_blink {
            let dur_ms = if self.double_blink { 105 } else { self.rand_range(115.0, 148.0) as u64 };
            self.blink_end = Some(now + Duration::from_millis(dur_ms));
            if !self.double_blink && self.rand01() < 0.22 {
                self.double_blink = true;
            }
        }

        let (tx, tang) = match pointer_norm {
            Some(v) => (v.x * 5.0, v.x * 0.014),
            None => (0.0, 0.0),
        };
        let k = (dt * 7.5).min(1.0);
        self.lean_x += (tx - self.lean_x) * k;
        self.lean_ang += (tang - self.lean_ang) * k;

        self.sparks.retain(|s| now.duration_since(s.born).as_secs_f32() < s.life);
    }
}

/// The update screen: what the worker said last, and what she is doing.
struct Update {
    rx: mpsc::Receiver<updater::News>,
    version: String,
    step: Msg,
    progress: f32,
    /// the bar follows the progress smoothly
    shown: f32,
    began: Instant,
    outcome: Option<Result<updater::Outcome, Msg>>,
    copied: bool,
    typist: Typist,
}

/// Her hands and eyes at the computer.
struct Typist {
    /// Which hand is up, and until when.
    hand: Option<&'static str>,
    hand_until: Instant,
    blink_at: Instant,
    seed: u32,
}

impl Typist {
    fn new() -> Self {
        let now = Instant::now();
        Self { hand: None, hand_until: now + Duration::from_millis(250), blink_at: now + Duration::from_millis(900), seed: 0x5EED }
    }

    fn rand(&mut self, from: f32, to: f32) -> Duration {
        self.seed = self.seed.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
        Duration::from_secs_f32(from + (to - from) * ((self.seed >> 8) as f32 / 16_777_216.0))
    }

    /// The small pictures to lay over her this moment. She works while `face` is None.
    fn pose(&mut self, animate: bool, face: Option<&'static str>) -> Vec<&'static str> {
        let now = Instant::now();
        let mut show = Vec::new();
        if animate && face.is_none() && now >= self.hand_until {
            // Bursts of keys, one hand then the other, with a pause to read now and then.
            self.hand = match self.hand {
                Some(_) if self.seed % 9 == 0 => None,
                Some("left") => Some("right"),
                Some(_) => Some("left"),
                None => Some(if self.seed % 2 == 0 { "left" } else { "right" }),
            };
            let wait = if self.hand.is_none() { self.rand(0.35, 0.8) } else { self.rand(0.09, 0.2) };
            self.hand_until = now + wait;
        }
        if face.is_none() {
            show.extend(self.hand);
        }
        if now >= self.blink_at + Duration::from_millis(130) {
            self.blink_at = now + self.rand(1.6, 4.2);
        }
        match face {
            Some("oops") | None if animate && now >= self.blink_at => show.push("blink"),
            Some(f) => show.push(f),
            None => {}
        }
        show
    }
}

/// A newer launcher on GitHub: what is known about it, and how far getting it is.
struct Newer {
    rx: mpsc::Receiver<self_update::News>,
    tx: mpsc::Sender<self_update::News>,
    next_check: Instant,
    checking: bool,
    release: Option<self_update::Release>,
    /// How much is downloaded, while it is.
    progress: Option<f32>,
    /// What GitHub said last.
    latest: Option<self_update::Latest>,
    note: Option<Msg>,
    failed: bool,
    typist: Typist,
    /// The version whose message was closed with "Later", and when the message came up.
    later: Option<String>,
    since: Option<Instant>,
}

impl Newer {
    fn new() -> Self {
        let (tx, rx) = mpsc::channel();
        // The window comes first.
        Self { rx, tx, next_check: Instant::now() + Duration::from_secs(2), checking: false, release: None, progress: None, latest: None, note: None, failed: false, typist: Typist::new(), later: None, since: None }
    }
}

struct Game {
    pid: u32,
    age: Duration,
    loaded: bool,
}

/// A running Minecraft the chosen client is not made for, such as the Preview: it is left alone.
struct Other {
    pid: u32,
    label: String,
}

/// A running game, looked after to tell how it went.
struct Watched {
    game: Option<win::Watch>,
    loaded: bool,
    since: Instant,
    /// how long it had been open when it was first seen
    age: Duration,
    told: Instant,
    peak: u64,
}

pub struct LauncherApp {
    art: Art,
    mascot: MascotAnim,
    tab: Tab,
    logs: LogsPage,
    /// graphics card and screen, for the log
    about_screen: String,
    /// how the running games are doing, by process
    watched: HashMap<u32, Watched>,
    cfg_settled: logbook::Settled,
    menu_settled: logbook::Settled,
    opened: Instant,
    cfg: LauncherConfig,
    visual_key: Option<(usize, Option<[u8; 3]>, u8, u8)>,
    ui_cfg: UiConfig,
    ui_cfg_saved: UiConfig,
    ui_cfg_dirty: bool,
    ui_cfg_live_sync: bool,
    ui_cfg_note: Msg,
    ui_cfg_exists: bool,

    builds: Vec<DllBuild>,
    /// The Minecraft everything is about right now: the open one, or the one that would be opened.
    game: Option<win::Edition>,
    installed: Vec<win::Installed>,
    mc_checked: bool,
    mc_pid: Option<u32>,
    dll_loaded: bool,
    /// Every running copy of the game.
    games: Vec<Game>,
    others: Vec<Other>,
    /// Copies the user unticked; the rest get the client on "Load".
    skipped: HashSet<u32>,
    last_poll: Instant,

    busy: bool,
    status_line: Msg,
    status_err: bool,
    status_ok: bool,
    cancel_flag: Arc<AtomicBool>,
    rx: mpsc::Receiver<WorkerMsg>,
    tx: mpsc::Sender<WorkerMsg>,
    did_auto_load: bool,
    update: Option<Update>,
    newer: Newer,
    modules_page: ModulesPage,
    news: NewsDesk,
    character: Character,
    skins: SkinsPage,
    locker: LockerPage,
    live: Live,
    create: CreatePage,
    settings: SettingsPage,
    window: Window,
    /// where she stands, by place
    poses: HashMap<&'static str, Posing>,
    /// when the open page was opened
    tab_since: Instant,
    /// when the mouse or keyboard was last used
    last_touch: Instant,
}

impl LauncherApp {
    pub fn new(cc: &eframe::CreationContext<'_>) -> Self {
        crate::data_dir::prepare();
        let cfg = LauncherConfig::load();
        lang::set(cfg.language);
        theme::install_fonts(&cc.egui_ctx);
        let pal = Palette::from_settings(cfg.launcher_theme, cfg.custom_accent, cfg.launcher_corners, cfg.border_weight);
        theme::apply_visuals(&cc.egui_ctx, &pal);

        let (ui_cfg, ui_cfg_exists) = UiConfig::load();
        let builds = scan_dll_builds(&cfg.scan_dirs, cfg.selected_dll.as_deref());

        let mut app_cfg = cfg;
        if app_cfg.selected_dll.is_none()
            || !builds.iter().any(|b| Some(b.path.to_string_lossy().as_ref()) == app_cfg.selected_dll.as_deref())
        {
            if let Some(first) = builds.first() {
                app_cfg.selected_dll = Some(first.path.to_string_lossy().into_owned());
                app_cfg.save();
            }
        }

        let about_screen = {
            use eframe::glow::HasContext;
            let gl = |what| cc.gl.as_ref().map(|gl| unsafe { gl.get_parameter_string(what) }).unwrap_or_default();
            format!("Graphics: {}, OpenGL {}", gl(eframe::glow::RENDERER), gl(eframe::glow::VERSION))
        };

        let (tx, rx) = mpsc::channel();
        let tx_ver = tx.clone();
        thread::spawn(move || {
            let _ = tx_ver.send(WorkerMsg::Installed(win::installed_games()));
        });

        let mc_pid = win::find_game(None);
        let dll_loaded = match (mc_pid, app_cfg.selected_dll.as_deref()) {
            (Some(pid), Some(p)) => win::is_module_loaded(pid, PathBuf::from(p).as_path()),
            _ => false,
        };

        let visual_key = Some((
            app_cfg.launcher_theme,
            app_cfg.custom_accent,
            app_cfg.launcher_corners,
            app_cfg.border_weight,
        ));

        let full = app_cfg.start_full || app_cfg.keep_size && app_cfg.was_full;
        let first = match app_cfg.start_page { 1 => Tab::Modules, 2 => Tab::News, 3 => match app_cfg.last_page { 1 => Tab::Modules, 2 => Tab::Create, 3 => Tab::Builds, 4 => Tab::Theme, 5 => Tab::Logs, 6 => Tab::Settings, 7 => Tab::Skins, 8 => Tab::Locker, _ => Tab::Launch }, _ => Tab::Launch };
        let mut app = Self {
            art: Art::load(&cc.egui_ctx, pal.accent_rgb),
            mascot: MascotAnim::new(),
            tab: first,
            logs: LogsPage::new(),
            about_screen,
            watched: HashMap::new(),
            cfg_settled: Default::default(),
            menu_settled: Default::default(),
            opened: Instant::now(),
            cfg: app_cfg,
            visual_key,
            ui_cfg,
            ui_cfg_saved: ui_cfg,
            ui_cfg_dirty: false,
            ui_cfg_live_sync: true,
            ui_cfg_note: Msg::new(if ui_cfg_exists { "Synced with game" } else { "Defaults, not saved yet" }),
            ui_cfg_exists,
            builds,
            game: None,
            installed: Vec::new(),
            mc_checked: false,
            mc_pid,
            dll_loaded,
            games: Vec::new(),
            others: Vec::new(),
            skipped: HashSet::new(),
            last_poll: Instant::now() - Duration::from_secs(5),
            busy: false,
            status_line: Msg::new("Ready"),
            status_err: false,
            status_ok: false,
            cancel_flag: Arc::new(AtomicBool::new(false)),
            rx,
            tx,
            did_auto_load: false,
            update: None,
            newer: Newer::new(),
            modules_page: ModulesPage::new(),
            news: NewsDesk::new(),
            character: Character::new(),
            skins: SkinsPage::new(),
            locker: LockerPage::new(),
            live: Live::new({ let c = cc.egui_ctx.clone(); move || c.request_repaint() }),
            create: CreatePage::new(),
            settings: SettingsPage::new(),
            window: Window::new(full),
            poses: HashMap::new(),
            tab_since: Instant::now(),
            last_touch: Instant::now(),
        };
        app.log_start();
        app.cfg_settled.see(app.cfg.fields());
        app.menu_settled.see(app.ui_cfg.fields());
        app
    }

    fn palette(&self) -> Palette {
        Palette::from_settings(
            self.cfg.launcher_theme,
            self.cfg.custom_accent,
            self.cfg.launcher_corners,
            self.cfg.border_weight,
        )
    }

    fn selected_build(&self) -> Option<&DllBuild> {
        let sel = self.cfg.selected_dll.as_deref()?;
        self.builds.iter().find(|b| b.path.to_string_lossy().eq_ignore_ascii_case(sel))
    }

    /// What this launcher is, where it runs and what it found, for whoever reads the log.
    fn log_start(&mut self) {
        if let Ok(exe) = std::env::current_exe() {
            logbook::detail("Launcher", format!("Program: {}", exe.display()));
        }
        if let Some(d) = Self::data_dir() {
            logbook::detail("Launcher", format!("Data folder: {}", d.display()));
        }
        for fact in win::about_computer().into_iter().chain([self.about_screen.clone()]) {
            logbook::detail("Computer", fact);
        }
        let c = &self.cfg;
        let on = |b: bool| if b { "on" } else { "off" };
        logbook::detail(
            "Settings",
            format!(
                "Language {}, theme {}, wait {} ms before loading, load by itself {}, close after loading {}, set file access {}, look for new launchers {}",
                lang::NAMES[c.language as usize], LAUNCHER_THEMES[c.launcher_theme.min(LAUNCHER_THEMES.len() - 1)].name, c.load_delay_ms,
                on(c.auto_load_on_launch), on(c.close_on_load), on(c.grant_uwp_acl), on(c.check_updates),
            ),
        );
        self.log_builds();
    }

    fn about_build(&self, b: &DllBuild) -> String {
        let chosen = if self.cfg.selected_dll.as_deref().is_some_and(|s| s.eq_ignore_ascii_case(&b.path.to_string_lossy())) { " (chosen)" } else { "" };
        let mut is = vec![b.target_ver.as_ref().map_or("version unknown".to_owned(), |v| format!("for {v}")), b.size_label()];
        for (yes, what) in [(!b.pe_valid, "NOT A WORKING .DLL"), (b.has_cgui, "Yorune menu"), (b.has_clues, "can be moved to other versions"), (b.made_here, "made by the launcher")] {
            if yes {
                is.push(what.to_owned());
            }
        }
        format!("{}{chosen}: {}", b.path.display(), is.join(", "))
    }

    fn log_builds(&self) {
        logbook::info("Builds", format!("Found {} client files in {} folders", self.builds.len(), self.cfg.scan_dirs.len()));
        for b in &self.builds {
            logbook::detail("Builds", self.about_build(b));
        }
        if let Some(b) = self.selected_build().filter(|b| !b.pe_valid) {
            logbook::problem("Builds", format!("The chosen client {} is damaged or not a .dll", b.name));
        }
    }

    fn data_dir() -> Option<PathBuf> {
        crate::data_dir::path()
    }

    fn refresh_builds(&mut self) {
        self.builds = scan_dll_builds(&self.cfg.scan_dirs, self.cfg.selected_dll.as_deref());
        let valid = self
            .cfg
            .selected_dll
            .as_deref()
            .is_some_and(|s| self.builds.iter().any(|b| b.path.to_string_lossy().eq_ignore_ascii_case(s)));
        if !valid {
            self.cfg.selected_dll = self.builds.first().map(|b| b.path.to_string_lossy().into_owned());
            self.cfg.save();
        }
        self.log_builds();
    }

    fn start_load_job(&mut self, launch_if_closed: bool) {
        if self.busy {
            return;
        }
        let Some(build) = self.selected_build().cloned() else {
            logbook::warn("Load", "No client is chosen, so nothing was loaded");
            self.status_line = Msg::new("No DLL selected");
            self.status_err = true;
            self.status_ok = false;
            return;
        };

        self.create.write(self.cfg.own_modules); // your own modules, for exactly this client
        self.busy = true;
        self.status_err = false;
        self.status_ok = false;
        self.status_line = Msg::new("Preparing...");
        self.cancel_flag.store(false, Ordering::Relaxed);

        let cancel = self.cancel_flag.clone();
        let tx = self.tx.clone();
        let delay_ms = self.cfg.load_delay_ms;
        let do_acl = self.cfg.grant_uwp_acl;
        let dll_path = build.path.clone();
        let dll_name = build.name.clone();

        // With several games open, load into each ticked one; otherwise the only one (starting it if needed).
        let targets: Vec<u32> = if self.games.len() > 1 { self.chosen() } else { Vec::new() };
        if self.games.len() > 1 && targets.is_empty() {
            self.busy = false;
            self.status_line = Msg::new("Tick a game first");
            self.status_err = true;
            return;
        }

        thread::spawn(move || {
            let send_log = |s: String| logbook::info("Load", s);
            let all = Instant::now();
            logbook::keep_client_log();
            match fs::read(&dll_path) {
                Ok(raw) => logbook::detail("Load", format!("{}: {}, checksum {}", dll_path.display(), win::size(raw.len() as u64), &self_update::sha256(&raw)[..16])),
                Err(e) => logbook::problem("Load", format!("{} can't be read: {e}", dll_path.display())),
            }
            let send_status = |s: Msg| {
                let _ = tx.send(WorkerMsg::Status(s));
            };

            // The client downloads the old name's pictures when ours are missing, so put ours back first.
            crate::data_dir::prepare();

            if do_acl {
                send_status(Msg::new("Checking UWP read access..."));
                match win::grant_uwp_acl(&dll_path) {
                    Ok(()) => logbook::detail("Load", format!("Minecraft may read {dll_name}")),
                    Err(e) => logbook::warn("Load", format!("Could not let Minecraft read {dll_name}: {e}")),
                }
            }

            let load_one = |wanted: Option<u32>| -> (bool, Msg, bool) {
            let done = |ok: bool, msg: Msg, loaded: bool| (ok, msg, loaded);
            let mut pid = wanted.or_else(|| win::find_game(Some(&build)));
            let just_launched = pid.is_none();

            if pid.is_none() {
                if !launch_if_closed {
                    return done(false, Msg::new("Minecraft is not running"), false);
                }
                send_status(Msg::new("Launching Minecraft..."));
                send_log("Minecraft is closed, opening it".to_owned());
                if let Err(e) = win::launch_minecraft(build.preview) {
                    return done(false, Msg::raw(e), false);
                }

                let start = Instant::now();
                while start.elapsed() < Duration::from_secs(35) {
                    if cancel.load(Ordering::Relaxed) {
                        return done(false, Msg::new("Cancelled"), false);
                    }
                    if let Some(found) = win::find_game(Some(&build)) {
                        pid = Some(found);
                        send_log(format!("Minecraft started after {} (PID {found})", win::span(start.elapsed())));
                        break;
                    }
                    send_status(Msg::new("Waiting for Minecraft process..."));
                    thread::sleep(Duration::from_millis(250));
                }
            }

            let Some(target_pid) = pid else {
                return done(false, Msg::new("Timed out waiting for Minecraft.Windows.exe"), false);
            };

            // whoever picked it: never into a Minecraft this client is not made for
            let edition = win::Edition::of_running(target_pid);
            if !edition.takes(Some(&build)) {
                logbook::warn("Load", format!("PID {target_pid} is {}, and {dll_name} is made for {}: not loaded", edition.label(), build.target_ver.as_deref().unwrap_or("another version")));
                return done(false, Msg::with("{} is open, but this client isn't made for it", &[&edition.label()]), false);
            }

            if win::is_module_loaded(target_pid, &dll_path) {
                return done(true, Msg::with("{} is already loaded (PID {})", &[&dll_name, &target_pid]), true);
            }

            let wait = |total: Duration, label: &'static str, keep_going: &dyn Fn() -> bool| -> bool {
                let start = Instant::now();
                while start.elapsed() < total && keep_going() {
                    if cancel.load(Ordering::Relaxed) {
                        return false;
                    }
                    send_status(Msg::new(label));
                    thread::sleep(Duration::from_millis(200));
                }
                !cancel.load(Ordering::Relaxed)
            };

            if just_launched {
                let opened = Instant::now();
                let alive = wait(Duration::from_secs(90), "Waiting for Minecraft to open...", &|| {
                    win::find_game(Some(&build)).is_some() && !win::has_visible_window(target_pid)
                });
                logbook::detail("Load", format!("Its window {} after {}, now waiting {delay_ms} ms", if win::has_visible_window(target_pid) { "came" } else { "did not come" }, win::span(opened.elapsed())));
                if !alive || !wait(Duration::from_millis(delay_ms as u64), "Letting the game settle...", &|| true) {
                    return done(false, Msg::new("Cancelled"), false);
                }
            }

            const TRIES: u32 = 8;
            for attempt in 1..=TRIES {
                if !win::minecraft_instances().iter().any(|&(p, _)| p == target_pid) {
                    return done(false, Msg::new("Minecraft closed before the client could start"), false);
                }
                send_status(Msg::with("Loading {}...", &[&dll_name]));
                send_log(format!("Loading {} into PID {target_pid} (try {attempt})", dll_path.display()));
                let before = std::time::SystemTime::now();
                if let Err(e) = win::load_dll_into_process(target_pid, &dll_path) {
                    return done(false, Msg::raw(e), false);
                }
                let state = std::cell::Cell::new(Start::Waiting);
                let began = Instant::now();
                let go = wait(Duration::from_secs(130), "In the game, starting up...", &|| {
                    let mut now = client_start_state(before);
                    if now == Start::Waiting && began.elapsed() > Duration::from_secs(1) && !win::is_module_loaded(target_pid, &dll_path) {
                        now = Start::Quit;
                    }
                    state.set(now);
                    now == Start::Waiting
                });
                if !go {
                    return done(false, Msg::new("Cancelled"), win::is_module_loaded(target_pid, &dll_path));
                }
                if state.get() == Start::Running {
                    logbook::good("Load", format!("The client started in {} (try {attempt})", win::span(began.elapsed())));
                } else {
                    logbook::warn("Load", format!("The client did not start within {}. {}", win::span(began.elapsed()), client_last_words(before)));
                }
                match state.get() {
                    Start::Running => return done(true, Msg::with("{} is running", &[&dll_name]), true),
                    Start::Waiting => {
                        return done(false, Msg::new("It's in the game but never finished starting. Check Logs"), true);
                    }
                    Start::Quit => {
                        send_log("The client quit because the game wasn't ready yet".to_owned());
                        if !wait(Duration::from_secs(4), "Game wasn't ready, trying again...", &|| true) {
                            return done(false, Msg::new("Cancelled"), false);
                        }
                    }
                }
            }
            done(false, Msg::with("The client quit {} times while starting. Check Logs", &[&TRIES]), false)
            };

            let (ok, msg, loaded) = if targets.is_empty() {
                load_one(None)
            } else {
                let mut result = (true, Msg::new("Ready"), true);
                for (n, &pid) in targets.iter().enumerate() {
                    send_log(format!("Game {} of {} (PID {pid})", n + 1, targets.len()));
                    let one = load_one(Some(pid));
                    result = (one.0, one.1, one.2);
                    if !one.0 {
                        break;
                    }
                }
                if result.0 && targets.len() > 1 {
                    result.1 = Msg::with("{} is running in {} games", &[&dll_name, &targets.len()]);
                }
                result
            };
            let words = format!("{} ({} in all)", msg.english(), win::span(all.elapsed()));
            logbook::write(if ok { logbook::Level::Good } else if msg.is("Cancelled") { logbook::Level::Info } else { logbook::Level::Problem }, "Load", words);
            let _ = tx.send(WorkerMsg::JobDone { ok, msg, loaded });
        });
    }

    fn drain_worker(&mut self, ctx: &egui::Context) {
        while let Ok(msg) = self.rx.try_recv() {
            match msg {
                WorkerMsg::Status(s) => {
                    if s != self.status_line {
                        logbook::detail("Load", s.english());
                    }
                    self.status_line = s;
                    self.status_err = false;
                    self.status_ok = false;
                }
                WorkerMsg::Installed(found) => {
                    for g in &found {
                        logbook::info("Game", format!("{} is installed", g.edition.label()));
                    }
                    if found.is_empty() {
                        logbook::warn("Game", "Could not find out which Minecraft is installed");
                    }
                    self.installed = found;
                    self.mc_checked = true;
                    self.follow_game(&[]);
                }
                WorkerMsg::JobDone { ok, msg, loaded } => {
                    self.busy = false;
                    self.dll_loaded = loaded;
                    self.status_line = msg.clone();
                    self.status_ok = ok;
                    self.status_err = !ok;
                    if ok && loaded {
                        self.mascot.trigger_happy(2.4, 7, true, self.cfg.mascot_sparkles);
                    } else if !ok && !msg.is("Cancelled") {
                        self.mascot.trigger_shake();
                    }
                    if ok && loaded && self.cfg.close_on_load {
                        ctx.send_viewport_cmd(egui::ViewportCommand::Close);
                    } else if ok && loaded && self.cfg.minimize_on_load {
                        ctx.send_viewport_cmd(egui::ViewportCommand::Minimized(true));
                    }
                }
            }
        }
    }

    /// Running games that are ticked and do not have the client yet.
    fn chosen(&self) -> Vec<u32> {
        self.games.iter().filter(|g| !g.loaded && !self.skipped.contains(&g.pid)).map(|g| g.pid).collect()
    }

    /// One row per running game: tick it, or bring it to the front to see which it is.
    fn render_games(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let mut flip = None;
        for (n, game) in self.games.iter().enumerate() {
            ui.horizontal(|ui| {
                ui.spacing_mut().item_spacing.x = 8.0;
                if game.loaded {
                    pill(ui, pal, "loaded", pal.paper_light, pal.status_ok);
                } else {
                    let mut on = !self.skipped.contains(&game.pid);
                    if theme::toggle(ui, pal, &mut on) {
                        flip = Some(game.pid);
                    }
                }
                let minutes = game.age.as_secs() / 60;
                let opened = if minutes == 0 { t("just now").to_owned() } else { tf("{} min ago", &[&minutes]) };
                ui.label(RichText::new(tf("Game {}  ·  opened {}", &[&(n + 1), &opened])).font(bold(14.0)).color(pal.ink));
                if link(ui, pal, "Show").clicked() {
                    win::show_window(game.pid);
                }
            });
        }
        if let Some(pid) = flip {
            if !self.skipped.remove(&pid) {
                self.skipped.insert(pid);
            }
        }
    }

    /// Writes down settings that were changed, once they are left alone.
    fn log_settings(&mut self, at_once: bool) {
        self.cfg_settled.see(self.cfg.fields());
        self.menu_settled.see(self.ui_cfg.fields());
        for (area, changes) in [("Settings", self.cfg_settled.changes(at_once)), ("Menu", self.menu_settled.changes(at_once))] {
            if !changes.is_empty() {
                logbook::info(area, changes.join("\n"));
            }
        }
    }

    /// Tells when a game opens, gets the client, and closes, and how it closed.
    fn watch_games(&mut self, client: Option<&std::path::Path>) {
        const TELL_EVERY: Duration = Duration::from_secs(10 * 60);
        let now = Instant::now();
        for g in &self.games {
            let game = if self.watched.contains_key(&g.pid) { None } else { win::Watch::open(g.pid) };
            if game.is_none() && !self.watched.contains_key(&g.pid) && g.age < Duration::from_secs(5) {
                // While a game crashes, Windows makes a copy of it for a moment that nobody may look at.
                continue;
            }
            let w = self.watched.entry(g.pid).or_insert_with(|| {
                logbook::info("Game", format!("Minecraft is open (PID {}, started {} ago)", g.pid, win::span(g.age)));
                match game.as_ref().and_then(|w| w.program()) {
                    Some(p) => logbook::detail("Game", format!("Its program: {}", p.display())),
                    None => logbook::detail("Game", "Windows does not let the launcher look at it, so its end can't be explained"),
                }
                Watched { game, loaded: false, since: now, age: g.age, told: now, peak: 0 }
            });
            if g.loaded != w.loaded {
                w.loaded = g.loaded;
                if g.loaded {
                    let place = client.and_then(|c| win::find_module(g.pid, c)).map_or(String::new(), |(base, _)| format!(", at {base:#x}"));
                    logbook::good("Game", format!("The client is in the game (PID {}{place})", g.pid));
                } else {
                    logbook::info("Game", format!("The client left the game (PID {})", g.pid));
                }
            }
            if let Some((used, peak)) = w.game.as_ref().and_then(|w| w.memory()) {
                w.peak = peak;
                if w.told.elapsed() >= TELL_EVERY {
                    w.told = now;
                    logbook::detail("Game", format!("PID {}: open for {}, uses {} of memory (most: {})", g.pid, win::span(g.age), win::size(used), win::size(peak)));
                }
            }
        }
        let games = &self.games;
        self.watched.retain(|pid, w| {
            let gone = !games.iter().any(|g| g.pid == *pid);
            if gone {
                let code = w.game.as_ref().and_then(|w| w.exit_code());
                let open = win::span(w.age + w.since.elapsed());
                let with = if w.loaded { "with" } else { "without" };
                let words = format!("Minecraft closed (PID {pid}): open for {open}, {with} the client, most memory {}", win::size(w.peak));
                match code {
                    // Windows ends store games with 1, also when all is well
                    Some(c) if c > 1 => logbook::problem("Game", format!("{words}. Code {c:#010X}: {}", win::meaning(c))),
                    Some(c) => logbook::info("Game", format!("{words}. Code {c}")),
                    None => logbook::info("Game", words),
                }
                explain_end(*pid, client.map(|c| c.to_path_buf()));
            }
            !gone
        });
    }

    fn poll_runtime(&mut self) {
        if self.last_poll.elapsed() < Duration::from_millis(900) {
            return;
        }
        self.last_poll = Instant::now();
        let before = self.games.len();
        let prev_pid = self.mc_pid;
        let running: Vec<(u32, Duration, win::Edition)> = win::minecraft_instances().into_iter().map(|(pid, age)| (pid, age, win::Edition::of_running(pid))).collect();
        self.follow_game(&running);
        let path = self.selected_build().map(|b| b.path.clone());
        let client = self.selected_build().cloned();
        let known: Vec<u32> = self.others.iter().map(|o| o.pid).collect();
        (self.games, self.others) = (Vec::new(), Vec::new());
        for (pid, age, edition) in running {
            if edition.takes(client.as_ref()) {
                self.games.push(Game { pid, age, loaded: path.as_deref().is_some_and(|p| win::is_module_loaded(pid, p)) });
                continue;
            }
            // one that is just closing no longer says what it is
            if edition.version.is_none() && !edition.preview {
                continue;
            }
            if !known.contains(&pid) {
                logbook::info("Game", format!("{} is open too (PID {pid}). The chosen client isn't made for it, so it is left alone", edition.label()));
            }
            self.others.push(Other { pid, label: edition.label() });
        }
        self.watch_games(path.as_deref());
        self.tick_character();
        self.log_settings(false);
        let alive: HashSet<u32> = self.games.iter().map(|g| g.pid).collect();
        self.skipped.retain(|p| alive.contains(p));
        self.mc_pid = self.games.first().map(|g| g.pid);
        if (prev_pid.is_none() && self.mc_pid.is_some()) || (before > 0 && self.games.len() > before) {
            self.mascot.trigger_happy(0.75, 3, false, self.cfg.mascot_sparkles);
        }
        self.dll_loaded = !self.games.is_empty() && self.games.iter().all(|g| g.loaded);
        if !self.did_auto_load && self.cfg.auto_load_on_launch && !self.busy && !self.dll_loaded {
            if self.selected_build().is_some_and(|b| !b.stale && b.compat_against(self.game.as_ref()) == Compat::Match) {
                self.did_auto_load = true;
                self.start_load_job(true);
            }
        }
    }

    /// Works out which Minecraft it is about, and takes the client that was made for it when there is one.
    fn follow_game(&mut self, running: &[(u32, Duration, win::Edition)]) {
        let fits = |e: &win::Edition, b: Option<&DllBuild>| b.is_some_and(|b| b.compat_against(Some(e)) == Compat::Match);
        let mine = self.selected_build().cloned();
        let mine = mine.as_ref();
        let mut open = running.iter().map(|r| &r.2).filter(|e| e.version.is_some());
        let mut here = self.installed.iter().map(|g| &g.edition);
        let next = open.clone().find(|e| fits(e, mine)).or_else(|| open.next()).or_else(|| here.clone().find(|e| fits(e, mine))).or_else(|| here.next()).cloned();
        if next == self.game {
            return;
        }
        self.game = next;
        let Some(game) = &self.game else { return };
        logbook::info("Game", format!("Now it is about {}{}", game.label(), if running.is_empty() { "" } else { ", which is open" }));
        let other = self.builds.iter().find(|b| b.pe_valid && fits(game, Some(b))).filter(|_| !fits(game, mine) && !self.busy);
        if let Some((path, name)) = other.map(|b| (b.path.to_string_lossy().into_owned(), b.name.clone())) {
            logbook::good("Game", format!("Chose {name}: it is made for this Minecraft"));
            self.cfg.selected_dll = Some(path);
            self.cfg.save();
            return;
        }
        match self.selected_build().map(|b| (b.compat_against(self.game.as_ref()), &b.name)) {
            Some((Compat::Match, name)) => logbook::good("Game", format!("{name} is made for this version")),
            Some((Compat::Mismatch(made), name)) => logbook::warn("Game", format!("{name} is made for {made}, not for this version")),
            Some((_, name)) => logbook::warn("Game", format!("It is not known which version {name} is made for")),
            None => {}
        }
    }

    /// "26.71", or "Preview 1.27.22"
    fn game_version(&self) -> Option<String> {
        self.game.as_ref()?.short()
    }

    /// "Minecraft 26.71"
    fn game_name(&self) -> String {
        self.game_version().map_or("Minecraft".into(), |v| format!("Minecraft {v}"))
    }
}

/// Windows writes down a crash a moment after it: look for that, and say where it was.
fn explain_end(pid: u32, client: Option<PathBuf>) {
    thread::spawn(move || {
        for wait in [2, 4, 8] {
            thread::sleep(Duration::from_secs(wait));
            let Some(crash) = win::crash_record(pid) else { continue };
            match crash {
                win::Crash::Hung => logbook::problem("Game", format!("Windows says: Minecraft (PID {pid}) stopped answering and was closed")),
                win::Crash::Stopped { module, version, code, offset } => {
                    let ours = client.filter(|c| c.file_name().is_some_and(|n| n.to_string_lossy().eq_ignore_ascii_case(&module)));
                    let place = match &ours {
                        Some(c) => format!("in the client, {module}+{offset:#x} (part {})", crate::builds::part_at(c, offset).unwrap_or_else(|| "unknown".into())),
                        None => format!("in {module} {version} +{offset:#x}"),
                    };
                    logbook::problem("Game", format!("Windows says: Minecraft (PID {pid}) crashed {place}\nCode {code:#010X}: {}", win::meaning(code)));
                }
            }
            return;
        }
        logbook::detail("Game", format!("Windows wrote down no crash for PID {pid}"));
    });
}

/// One button per language, each written in itself. Returns a newly picked one.
fn language_grid(ui: &mut egui::Ui, pal: &Palette, width: f32) -> Option<u8> {
    let gap = 8.0;
    let cell = Vec2::new((width - gap * 3.0) / 4.0, 36.0);
    let mut picked = None;
    egui::Grid::new("languages").spacing(Vec2::splat(gap)).show(ui, |ui| {
        for (i, name) in lang::NAMES.iter().enumerate() {
            let on = lang::current() as usize == i;
            let (r, resp) = ui.allocate_exact_size(cell, Sense::click());
            let fill = if on { pal.ink } else if resp.hovered() { pal.paper_deep } else { pal.paper_light };
            card(ui.painter(), pal, r, fill);
            let font = theme::fit(ui.painter(), name, bold(14.0), cell.x - 10.0);
            ui.painter().text(r.center(), Align2::CENTER_CENTER, name, font, if on { pal.paper } else { pal.ink });
            if resp.on_hover_cursor(egui::CursorIcon::PointingHand).clicked() && !on {
                picked = Some(i as u8);
            }
            if i % 4 == 3 {
                ui.end_row();
            }
        }
    });
    picked
}

const NAV_H: f32 = 60.0;
const MARGIN: f32 = 40.0;

/// The picture frame of the news test, for its made-up mouse.
#[cfg(feature = "shots")]
static NEWS_FRAME: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);
#[cfg(feature = "shots")]
static CREATE_FRAME: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);

impl eframe::App for LauncherApp {
    /// Test only: a real click on the headline, and one on the newest story.
    #[cfg(feature = "shots")]
    fn raw_input_hook(&mut self, _ctx: &egui::Context, raw: &mut egui::RawInput) {
        let create = CREATE_FRAME.load(Ordering::Relaxed);
        if create % 45 == 9 && matches!(create / 45, 14 | 15) {
            for pressed in [true, false] {
                raw.events.push(egui::Event::Key { key: egui::Key::F11, physical_key: None, pressed, repeat: false, modifiers: Default::default() });
            }
        }
        let frame = if create > 0 { create } else { NEWS_FRAME.load(Ordering::Relaxed) };
        let at = match frame / 45 {
            1 if create > 0 => Pos2::new(900.0, 160.0),  // the tile "Window"
            3 if create > 0 => return,
            13 if create > 0 => Pos2::new(257.0, 63.0), // the X
            1 => Pos2::new(960.0, 24.0),
            3 => Pos2::new(700.0, 260.0),
            _ => return,
        };
        let press = |pressed| egui::Event::PointerButton { pos: at, button: egui::PointerButton::Primary, pressed, modifiers: Default::default() };
        match frame % 45 {
            10 => raw.events.push(egui::Event::PointerMoved(at)),
            13 => raw.events.push(press(true)),
            15 => raw.events.push(press(false)),
            _ => {}
        }
    }

    fn on_exit(&mut self, _gl: Option<&eframe::glow::Context>) {
        // the last change may be a quarter of a second old
        if let Some(m) = self.modules_page.modules.as_mut().filter(|m| m.waiting()) {
            m.write();
        }
        self.cfg.last_page = match self.tab { Tab::Modules => 1, Tab::Create => 2, Tab::Builds => 3, Tab::Theme => 4, Tab::Logs => 5, Tab::Settings => 6, Tab::Skins => 7, Tab::Locker => 8, _ => 0 };
        self.cfg.was_full = self.window.full;
        self.cfg.save();
        self.log_settings(true);
        logbook::info("Launcher", format!("{} after {}", logbook::CLOSED, win::span(self.opened.elapsed())));
    }

    fn update(&mut self, ctx: &egui::Context, _frame: &mut eframe::Frame) {
        self.drain_worker(ctx);
        self.drain_update();
        self.look_for_newer(ctx);
        self.poll_runtime();
        self.tick_modules();
        self.live.tick(self.cfg.live_players && self.cfg.welcomed, self.games.iter().any(|g| g.loaded));
        self.news.tick(ctx, self.cfg.news && self.cfg.welcomed);
        self.tick_window(ctx);
        self.tick_create(ctx);
        // a skin picture dropped onto the window
        let dropped: Vec<PathBuf> = ctx.input(|i| i.raw.dropped_files.iter().filter_map(|f| f.path.clone()).filter(|p| p.extension().is_some_and(|e| e.eq_ignore_ascii_case("png"))).collect());
        if !dropped.is_empty() && self.cfg.welcomed {
            self.take_skins(&dropped);
        }
        #[cfg(feature = "shots")]
        self.take_shots(ctx);

        let pal = self.palette();
        let key = Some((
            self.cfg.launcher_theme,
            self.cfg.custom_accent,
            self.cfg.launcher_corners,
            self.cfg.border_weight,
        ));
        if key != self.visual_key {
            self.visual_key = key;
            theme::apply_visuals(ctx, &pal);
        }
        if ctx.input(|i| !i.events.is_empty() || i.pointer.is_moving()) {
            self.last_touch = Instant::now();
        }

        let mascot_tab = !self.cfg.welcomed || matches!(self.tab, Tab::Launch | Tab::Credits | Tab::Updates) || self.update.is_some() && self.tab == Tab::Builds;
        let repaint_ms = if mascot_tab && self.cfg.mascot_animated {
            if self.mascot.is_active(Instant::now()) { 16 } else { 33 }
        } else if self.busy {
            100
        } else {
            450
        };
        // Nobody is looking: save the work.
        let away = !ctx.input(|i| i.focused) && !self.busy;
        ctx.request_repaint_after(Duration::from_millis(if away { repaint_ms.max(120) } else { repaint_ms }));

        // The welcome screen has no tabs yet.
        let side = self.cfg.layout == 0 && self.cfg.welcomed;
        if side {
            egui::SidePanel::left("side")
                .exact_width(SIDE_W)
                .resizable(false)
                .show_separator_line(false)
                .frame(egui::Frame::NONE.fill(pal.paper_deep))
                .show(ctx, |ui| self.render_sidebar(ui, &pal));
            egui::TopBottomPanel::top("strip")
                .exact_height(44.0)
                .show_separator_line(false)
                .frame(egui::Frame::NONE.fill(pal.paper))
                .show(ctx, |ui| {
                    let full = ui.max_rect();
                    self.drag_area(ui, ctx, full);
                    let cy = full.center().y + 2.0;
                    let mut room = Rect::from_min_max(Pos2::new(full.left() + 26.0, cy - 16.0), Pos2::new(full.right() - 146.0, cy + 16.0));
                    let taken = self.render_live(ui, &pal, room);
                    room.min.x += if taken > 0.0 { taken + 14.0 } else { 0.0 };
                    self.render_headline(ui, &pal, room);
                    self.window_buttons(ui, ctx, &pal, full, cy);
                });
        } else {
            egui::TopBottomPanel::top("nav")
                .exact_height(NAV_H)
                .show_separator_line(false)
                .frame(egui::Frame::NONE.fill(pal.paper))
                .show(ctx, |ui| self.render_nav(ui, ctx, &pal));
        }

        egui::CentralPanel::default().frame(egui::Frame::NONE.fill(pal.paper)).show(ctx, |ui| {
            if !self.cfg.welcomed {
                self.render_welcome(ui, &pal);
                return;
            }
            // A newly opened page slides in and fades up.
            let come = if self.cfg.mascot_animated { (self.tab_since.elapsed().as_secs_f32() / 0.26).min(1.0) } else { 1.0 };
            if come < 1.0 {
                ctx.request_repaint();
            }
            let left = (1.0 - come).powi(3);
            let area = ui.max_rect().translate(if side { Vec2::new(0.0, left * 34.0) } else { Vec2::new(left * 40.0, 0.0) });
            let mut whole = ui.new_child(UiBuilder::new().max_rect(area));
            whole.multiply_opacity(1.0 - left);
            let ui = &mut whole;
            match self.tab {
                Tab::Launch => return self.render_launch_tab(ui, &pal),
                Tab::Builds if self.update.is_some() => return self.render_update(ui, &pal),
                Tab::Updates => return self.render_updates_tab(ui, &pal),
                Tab::Credits => return self.render_credits_tab(ui, &pal),
                _ => {}
            }
            let margin = if side { 26.0 } else { MARGIN };
            let inner = Rect::from_min_max(area.min + Vec2::new(margin, if side { 0.0 } else { 10.0 }), area.max - Vec2::new(margin, 20.0));
            let mut page = ui.new_child(UiBuilder::new().max_rect(inner));
            match self.tab {
                Tab::Modules => self.render_modules_tab(&mut page, &pal),
                Tab::Skins => self.render_skins_tab(&mut page, &pal),
                Tab::Locker => self.render_locker_tab(&mut page, &pal),
                Tab::Create => self.render_create_tab(&mut page, &pal),
                Tab::Builds => self.render_builds_tab(&mut page, &pal),
                Tab::Theme => self.render_theme_tab(&mut page, &pal),
                Tab::Logs => self.render_logs_tab(&mut page, &pal),
                Tab::News => self.render_news_tab(&mut page, &pal),
                _ => self.render_settings_tab(&mut page, &pal),
            }
        });

        // with the tabs on the left, the button at the top left says it
        if !side {
            self.announce_newer(ctx, &pal);
        }

        if self.tab == Tab::Launch {
            self.render_calendar(ctx, &pal);
        }
        let screen = ctx.screen_rect();
        let top = ctx.layer_painter(egui::LayerId::new(egui::Order::Foreground, egui::Id::new("frame")));
        if !self.window.full {
            top.rect_stroke(screen, CornerRadius::ZERO, Stroke::new((pal.line + 0.5).max(2.0), pal.ink), StrokeKind::Inside);
        }
        self.resize_edges(ctx, screen);
    }
}

impl LauncherApp {
    fn render_nav(&mut self, ui: &mut egui::Ui, ctx: &egui::Context, pal: &Palette) {
        let full = ui.max_rect();
        self.drag_area(ui, ctx, full);

        let cy = full.center().y + 2.0;
        let tabs = [
            (Tab::Launch, "Play"),
            (Tab::Modules, "Modules"),
            (Tab::Skins, "Skins"),
            (Tab::Locker, "Locker"),
            (Tab::Create, "Create"),
            (Tab::Builds, "Builds"),
            (Tab::Theme, "Menu style"),
            (Tab::Logs, "Logs"),
            (Tab::Updates, "Updates"),
            (Tab::Settings, "Settings"),
            (Tab::Credits, "Credits"),
        ];
        // some languages need more room than there is: then everything moves closer together
        let words: f32 = tabs.iter().map(|(_, n)| ui.painter().layout_no_wrap(t(n).to_owned(), bold(14.5), pal.ink).size().x).sum();
        let room = full.width() - 146.0 - 62.0 - if self.newer.release.is_some() { 14.0 } else { 0.0 };
        let left = ((room - words) / tabs.len() as f32 - 3.0).clamp(8.0, 24.0);
        let letters = 14.5 * ((room - (left + 3.0) * tabs.len() as f32) / words).min(1.0);
        let mut x = full.left() + if left < 24.0 { 14.0 } else { MARGIN - 12.0 };
        for (tab, name) in tabs {
            if !self.cfg.welcomed {
                break; // nothing to switch between until the welcome screen is closed
            }
            let on = self.tab == tab;
            let word = t(name);
            let new = tab == Tab::Updates && self.newer.release.is_some();
            let w = ui.painter().layout_no_wrap(word.to_owned(), bold(letters), pal.ink).size().x + left + if new { 14.0 } else { 0.0 };
            let r = Rect::from_min_size(Pos2::new(x, cy - 16.0), Vec2::new(w, 32.0));
            let resp = ui.interact(r, ui.id().with(name), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
            let cr = pal.cr(16.0);
            if on {
                ui.painter().rect_filled(r, cr, pal.ink);
            } else if new {
                // a newer launcher is waiting: the tab lights up until it is opened
                ui.painter().rect(r, cr, pal.accent, Stroke::new((pal.line + 0.3).max(1.8), pal.ink), StrokeKind::Inside);
            } else if resp.hovered() {
                ui.painter().rect_filled(r, cr, pal.paper_deep);
            }
            let fg = if on { pal.paper } else if new { pal.accent_fg } else { pal.ink };
            let mid = r.center() - Vec2::new(if new { 7.0 } else { 0.0 }, 0.0);
            ui.painter().text(mid, Align2::CENTER_CENTER, word, bold(letters), fg);
            if new {
                let hop = if self.cfg.mascot_animated { (ctx.input(|i| i.time) * 3.2).sin() as f32 * 1.4 } else { 0.0 };
                let tip = Pos2::new(r.right() - 15.0, r.center().y + 4.0 + hop);
                for from in [Vec2::new(0.0, -8.5), Vec2::new(-3.8, -3.8), Vec2::new(3.8, -3.8)] {
                    ui.painter().line_segment([tip + from, tip], Stroke::new(2.0_f32, fg));
                }
                ctx.request_repaint_after(Duration::from_millis(50));
            }
            if resp.clicked() {
                self.open_tab(tab);
            }
            x += w + 3.0;
        }

        let mut room = Rect::from_min_max(Pos2::new(x + 10.0, cy - 19.0), Pos2::new(full.right() - 146.0, cy + 19.0));
        // the headline needs 50 at least
        let taken = self.render_live(ui, pal, Rect::from_min_max(room.min, Pos2::new(room.right() - if self.cfg.news { 60.0 } else { 0.0 }, room.bottom())));
        room.min.x += if taken > 0.0 { taken + 10.0 } else { 0.0 };
        self.render_headline(ui, pal, room);
        self.window_buttons(ui, ctx, pal, full, cy);
    }

    fn window_buttons(&mut self, ui: &mut egui::Ui, ctx: &egui::Context, pal: &Palette, full: Rect, cy: f32) {
        for (i, id) in ["close", "full", "minimize"].into_iter().enumerate() {
            let c = Pos2::new(full.right() - 32.0 - 40.0 * i as f32, cy);
            let resp = ui.interact(Rect::from_center_size(c, Vec2::splat(34.0)), ui.id().with(id), Sense::click());
            let hot = resp.hovered();
            if hot {
                ui.painter().circle_filled(c, 16.5, if id == "close" { pal.accent } else { pal.paper_deep });
            }
            let s = Stroke::new(2.3_f32, if hot && id == "close" { pal.accent_fg } else { pal.ink });
            let d = 5.0;
            if id == "close" {
                ui.painter().line_segment([c - Vec2::splat(d), c + Vec2::splat(d)], s);
                ui.painter().line_segment([c + Vec2::new(-d, d), c + Vec2::new(d, -d)], s);
            } else if id == "full" {
                // four corners: outwards to fill the screen, inwards to go back
                let (far, long) = (6.0, 4.0);
                for (x, y) in [(-1.0_f32, -1.0_f32), (1.0, -1.0), (-1.0, 1.0), (1.0, 1.0)] {
                    let tip = c + if self.window.full { Vec2::new(x * (far - long), y * (far - long)) } else { Vec2::new(x * far, y * far) };
                    let k = if self.window.full { 1.0 } else { -1.0 };
                    ui.painter().line_segment([tip, tip + Vec2::new(x * k * long, 0.0)], s);
                    ui.painter().line_segment([tip, tip + Vec2::new(0.0, y * k * long)], s);
                }
            } else {
                ui.painter().line_segment([c - Vec2::new(6.0, 0.0), c + Vec2::new(6.0, 0.0)], s);
            }
            if resp.clicked() && id == "full" {
                self.set_full(ctx, !self.window.full);
            } else if resp.clicked() {
                ctx.send_viewport_cmd(if id == "close" {
                    egui::ViewportCommand::Close
                } else {
                    egui::ViewportCommand::Minimized(true)
                });
            }
        }
    }

    /// Asks GitHub every half hour while the launcher is open, and handles the answers.
    fn look_for_newer(&mut self, ctx: &egui::Context) {
        while let Ok(news) = self.newer.rx.try_recv() {
            match news {
                self_update::News::Checked(result) => {
                    self.newer.checking = false;
                    self.newer.failed = result.is_err();
                    match result {
                        Ok(latest) => {
                            logbook::detail("Update", format!("GitHub's newest launcher is {}, this is {}", latest.version, self_update::version()));
                            if let Some(r) = latest.newer.as_ref().filter(|r| self.newer.release.as_ref() != Some(r)) {
                                logbook::good("Update", format!("Launcher {} is available (this is {})", r.version, self_update::version()));
                                self.mascot.trigger_happy(1.2, 4, false, self.cfg.mascot_sparkles);
                            }
                            if latest.newer.as_ref().map(|r| &r.version) != self.newer.release.as_ref().map(|r| &r.version) {
                                self.newer.since = None; // a new message for a new version
                            }
                            self.newer.release = latest.newer.clone();
                            self.newer.latest = Some(latest);
                            self.newer.note = None;
                        }
                        Err(e) => {
                            self.newer.note = Some(Msg::new("Couldn't reach GitHub"));
                            logbook::warn("Update", format!("Could not look for a newer launcher: {e}"));
                        }
                    }
                }
                self_update::News::Progress(p) => self.newer.progress = Some(p),
                self_update::News::Installed(client) => {
                    logbook::good("Update", "The new launcher is in place");
                    self.cfg.selected_dll = Some(client.to_string_lossy().into_owned());
                    self.cfg.save();
                    logbook::info("Update", logbook::RESTARTS);
                    match win::restart() {
                        Ok(()) => ctx.send_viewport_cmd(egui::ViewportCommand::Close),
                        Err(e) => self.newer_failed(Msg::raw(e)),
                    }
                }
                self_update::News::Failed(why) => self.newer_failed(why),
            }
        }
        let quiet = !self.busy && self.newer.progress.is_none() && self.update.as_ref().is_none_or(|u| u.outcome.is_some());
        if self.cfg.check_updates && self.cfg.welcomed && quiet && !self.newer.checking && Instant::now() >= self.newer.next_check {
            self.check_newer(ctx);
        }
    }

    fn check_newer(&mut self, ctx: &egui::Context) {
        self.newer.checking = true;
        self.newer.next_check = Instant::now() + Duration::from_secs([10, 30, 120][usize::from(self.cfg.check_every.min(2))] * 60);
        let wake = ctx.clone();
        self_update::check(self.newer.tx.clone(), move || wake.request_repaint());
    }

    fn newer_failed(&mut self, why: Msg) {
        logbook::problem("Update", format!("The launcher was not updated: {}", why.english()));
        self.newer.progress = None;
        self.newer.note = Some(why);
        self.newer.failed = true;
        self.open_tab(Tab::Updates); // where the message is
    }

    fn get_newer(&mut self, ctx: &egui::Context, release: self_update::Release) {
        logbook::info("Update", format!("Getting launcher {}", release.version));
        self.newer.progress = Some(0.0);
        self.newer.failed = false;
        self.newer.note = None;
        self.open_tab(Tab::Updates);
        let wake = ctx.clone();
        self_update::install(release, self.newer.tx.clone(), move || wake.request_repaint());
    }

    /// Comes up by itself, on any page, when a new launcher was released.
    fn announce_newer(&mut self, ctx: &egui::Context, pal: &Palette) {
        let Some(release) = self.newer.release.clone() else { return };
        let closed = self.newer.later.as_ref() == Some(&release.version);
        let working = self.update.as_ref().is_some_and(|u| u.outcome.is_none());
        if closed || working || self.tab == Tab::Updates || !self.cfg.welcomed || self.newer.progress.is_some() || self.busy {
            return;
        }
        let since = *self.newer.since.get_or_insert_with(Instant::now);
        // slides up from the bottom edge
        let come = if self.cfg.mascot_animated { (since.elapsed().as_secs_f32() / 0.35).min(1.0) } else { 1.0 };
        let come = 1.0 - (1.0 - come).powi(3);
        if come < 1.0 {
            ctx.request_repaint();
        }
        let screen = ctx.screen_rect();
        let size = Vec2::new((screen.width() - 80.0).min(560.0), 64.0);
        let at = Pos2::new(screen.center().x - size.x / 2.0, screen.bottom() - (size.y + 22.0) * come);
        let (mut get, mut later) = (false, false);
        egui::Area::new(egui::Id::new("announce")).fixed_pos(at).order(egui::Order::Foreground).show(ctx, |ui| {
            let (r, _) = ui.allocate_exact_size(size, Sense::hover());
            let cr = pal.cr(20.0);
            let line = Stroke::new((pal.line + 0.8).max(2.4), pal.ink);
            ui.painter().rect_filled(r.translate(Vec2::new(0.0, 5.0)), cr, pal.ink);
            ui.painter().rect(r, cr, pal.accent, line, StrokeKind::Inside);
            let icon = Rect::from_center_size(Pos2::new(r.left() + 36.0, r.center().y), Vec2::splat(42.0));
            theme::image(ui.painter(), &self.art.icon, icon);
            let mut row = ui.new_child(UiBuilder::new().max_rect(Rect::from_min_max(Pos2::new(r.left() + 68.0, r.top()), Pos2::new(r.right() - 16.0, r.bottom()))));
            row.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                ui.spacing_mut().item_spacing.x = 10.0;
                later = button(ui, pal, "Later", true).clicked();
                get = button(ui, pal, "Get it", true).clicked();
                ui.with_layout(egui::Layout::left_to_right(egui::Align::Center), |ui| {
                    ui.add(Label::new(RichText::new(tf("Yorune {} is out!", &[&release.version])).font(black(18.0)).color(pal.accent_fg)).truncate());
                });
            });
        });
        if get {
            self.get_newer(ctx, release);
        } else if later {
            self.newer.later = Some(release.version);
        }
    }

    /// The Updates page: which launcher this is, which is the newest, what is new in it, and the button to get it.
    fn render_updates_tab(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let area = ui.max_rect();
        let ctx = ui.ctx().clone();
        let animate = self.cfg.mascot_animated;
        if self.newer.latest.is_none() && self.newer.note.is_none() && !self.newer.checking {
            self.check_newer(&ctx); // opened before the first look
        }
        let getting = self.newer.progress;
        let release = self.newer.release.clone();

        // ---- she sits at the bottom right, and types while the download runs
        let desk_w = (area.width() * 0.44).min((area.height() - 90.0) * 1.27);
        let mood = if getting.is_some() { None } else if self.newer.failed { Some("oops") } else { Some("happy") };
        let pose = self.newer.typist.pose(animate, mood);
        let art = self.art.desk(&ctx, pal.accent_rgb);
        let size = Vec2::new(desk_w, desk_w * art.size.y / art.size.x);
        let floor = area.bottom() - 26.0;
        let spot = Rect::from_min_size(Pos2::new(area.right() - MARGIN - size.x + 6.0, floor - size.y), size);
        if self.cfg.show_halftone {
            theme::halftone(ui.painter(), area, pal, 0.6 * self.cfg.halftone_strength);
        }
        if pal.is_dark {
            let card = Rect::from_min_max(spot.min - Vec2::new(8.0, 26.0), spot.max + Vec2::new(8.0, 0.0));
            ui.painter().rect(card, pal.cr(24.0), Color32::from_rgb(0xF1, 0xEC, 0xE0), Stroke::new(2.0_f32, pal.ink), StrokeKind::Outside);
        }
        art.paint(ui.painter(), spot, &pose);

        // ---- words on the left
        let col = Rect::from_min_max(area.min + Vec2::new(MARGIN, 16.0), Pos2::new(spot.left() - 26.0, area.bottom() - 18.0));
        let mut child = ui.new_child(UiBuilder::new().max_rect(col));
        let ui = &mut child;
        ui.spacing_mut().item_spacing.y = 6.0;
        let text = |ui: &mut egui::Ui, s: String, font: egui::FontId, c: Color32| {
            ui.add(Label::new(RichText::new(s).font(font).color(c)).wrap());
        };
        let title = match (&release, &self.newer.latest) {
            (Some(r), _) => tf("Version {} is ready", &[&r.version]),
            (None, Some(_)) => t("You have the newest version").to_owned(),
            (None, None) if self.newer.checking => t("Checking...").to_owned(),
            _ => t("Couldn't reach GitHub").to_owned(),
        };
        text(ui, title, black(28.0), pal.ink);
        text(ui, tf("This is version {}", &[&self_update::version()]), bold(15.0), pal.ink_soft);
        ui.add_space(6.0);

        let wide = Vec2::new(col.width().min(420.0), 60.0);
        if let Some(p) = getting {
            let (r, _) = ui.allocate_exact_size(wide, Sense::hover());
            let cr = pal.cr(18.0);
            ui.painter().rect_filled(r, cr, pal.paper_deep);
            let fill = Rect::from_min_size(r.min, Vec2::new((r.width() * p).max(30.0), r.height()));
            ui.painter().rect_filled(fill, cr, pal.accent);
            ui.painter().rect_stroke(r, cr, Stroke::new((pal.line + 0.5).max(2.0), pal.ink), StrokeKind::Inside);
            let word = if p >= 1.0 { t("Restarting...").to_owned() } else { format!("{:.0}%", p * 100.0) };
            ui.painter().text(r.center(), Align2::CENTER_CENTER, word, black(22.0), if p > 0.55 { pal.accent_fg } else { pal.ink });
        } else if let Some(r) = release {
            if big_button(ui, pal, &tf("Get {}", &[&r.version]), wide, !self.busy).clicked() {
                self.get_newer(&ctx, r);
            }
            text(ui, t("It replaces this launcher and your client, then restarts.").to_owned(), body(13.5), pal.ink_soft);
        }
        ui.horizontal(|ui| {
            if getting.is_none() && button(ui, pal, "Check now", !self.newer.checking).clicked() {
                self.check_newer(&ctx);
            }
            if let Some(note) = self.newer.note.as_ref().filter(|_| self.newer.failed) {
                ui.add(Label::new(RichText::new(note.shown()).font(bold(14.0)).color(pal.status_err)).wrap());
            }
        });

        if let Some(latest) = self.newer.latest.as_ref().filter(|l| !l.notes.is_empty()) {
            ui.add_space(8.0);
            section_label(ui, pal, &tf("WHAT'S NEW IN {}", &[&latest.version]));
            let left = (ui.available_height() - 40.0).max(80.0);
            ScrollArea::vertical().id_salt("notes").max_height(left).auto_shrink([false, true]).show(ui, |ui| {
                ui.spacing_mut().item_spacing.y = 5.0;
                for line in &latest.notes {
                    if line.is_empty() {
                        ui.add_space(3.0);
                    } else if line.starts_with('#') {
                        text(ui, line.trim_start_matches('#').trim().to_owned(), bold(16.0), pal.ink);
                    } else if let Some(point) = line.strip_prefix("- ") {
                        text(ui, format!("·  {point}"), body(14.5), pal.ink);
                    } else {
                        text(ui, line.clone(), body(14.5), pal.ink);
                    }
                }
            });
        }
        ui.with_layout(egui::Layout::bottom_up(egui::Align::Min), |ui| {
            ui.horizontal(|ui| {
                if toggle(ui, pal, &mut self.cfg.check_updates) {
                    self.cfg.save();
                }
                ui.label(RichText::new(t("Look for new versions while the launcher is open")).font(body(14.0)).color(pal.ink));
            });
        });
    }

    fn compat_text(&self, b: &DllBuild, pal: &Palette) -> (String, Color32) {
        if !b.pe_valid {
            return (t("This file is damaged or isn't a client").to_owned(), pal.status_err);
        }
        match (b.compat_against(self.game.as_ref()), self.game_version()) {
            (Compat::Match, Some(v)) if b.made_here => (tf("Made by the updater for {}, not tested", &[&v]), pal.status_warn),
            (Compat::Match, Some(v)) => (tf("Made for your Minecraft, {}", &[&v]), pal.status_ok),
            (Compat::Mismatch(made), Some(v)) => (tf("Made for {}, but you have {}", &[&made, &v]), pal.status_warn),
            (Compat::Base, _) => (t("Original file, not patched for your Minecraft").to_owned(), pal.status_warn),
            _ if !self.mc_checked => (t("Checking your Minecraft version...").to_owned(), pal.ink_soft),
            (_, None) => (t("Minecraft doesn't seem to be installed").to_owned(), pal.status_warn),
            _ => (t("Can't tell which Minecraft this is for").to_owned(), pal.ink_soft),
        }
    }

    fn pick_dll(&mut self) {
        let Some(p) = rfd::FileDialog::new().add_filter("DLL", &["dll"]).pick_file() else { return };
        let clean = strip_verbatim(p);
        if let Some(parent) = clean.parent() {
            let ps = parent.to_string_lossy().into_owned();
            if !self.cfg.scan_dirs.iter().any(|d| d.eq_ignore_ascii_case(&ps)) {
                self.cfg.scan_dirs.push(ps);
            }
        }
        self.cfg.selected_dll = Some(clean.to_string_lossy().into_owned());
        self.cfg.save();
        self.refresh_builds();
    }

    /// Renders our animated Yorune mascot on the right side of Play (sweater) and Credits (Minecraft hoodie).
    fn render_mascot(&mut self, ui: &mut egui::Ui, area: Rect, col_right: f32, pal: &Palette, credits_mc: bool) {
        let ctx = ui.ctx().clone();
        let now = Instant::now();
        let dt = ctx.input(|i| i.predicted_dt).clamp(0.001, 0.05);
        let animate = self.cfg.mascot_animated;

        if self.cfg.show_halftone {
            theme::halftone(
                &ui.painter().with_clip_rect(area),
                Rect::from_min_max(Pos2::new(area.left() + area.width() * 0.40, area.top()), area.max),
                pal,
                self.cfg.halftone_strength,
            );
        }

        if !credits_mc && self.cfg.welcomed && !self.busy && self.has_character() {
            let room = Rect::from_min_max(Pos2::new(col_right + 24.0, area.top() + 18.0), area.max - Vec2::new(26.0, 20.0));
            self.render_you(ui, pal, room);
            return;
        }
        if !credits_mc && self.cfg.welcomed && (self.busy || self.dll_loaded) {
            let room = Rect::from_min_max(Pos2::new((col_right + 20.0).min(area.right() - 260.0), area.top() + 24.0), area.max - Vec2::new(26.0, 18.0));
            let pose = if self.busy { "leap" } else { "stand" };
            self.render_pose(ui, pal, "play", pose, room);
            return;
        }

        let set_aspect = self.art.play_mascot.hood.aspect_ratio();
        // beside the cards, never behind them
        let h = (area.height() * 0.97).min(area.width() * 0.56).min((area.right() - col_right - 4.0) * 1.06 / set_aspect);
        let w = h * set_aspect;
        let spot = Rect::from_min_size(Pos2::new(area.right() - w - 8.0, area.bottom() - h), Vec2::new(w, h));
        theme::mascot_dark_backdrop(&ui.painter().with_clip_rect(area), area, pal, spot);

        let hit_left = (col_right + 8.0).max(spot.left() + w * 0.14);
        let hit_rect = Rect::from_min_max(
            Pos2::new(hit_left.min(spot.right() - 10.0), spot.top() + h * 0.06),
            spot.max,
        );
        let her_resp = ui
            .interact(hit_rect, egui::Id::new("mascot_pet").with(credits_mc), Sense::click())
            .on_hover_cursor(egui::CursorIcon::PointingHand);
        let over_her = her_resp.hovered();
        if her_resp.clicked() && animate {
            self.mascot.trigger_happy(1.25, 5, false, self.cfg.mascot_sparkles);
        }

        let pointer_norm = if animate && self.cfg.mascot_cursor_lean {
            ctx.input(|i| i.pointer.hover_pos()).filter(|p| area.contains(*p)).map(|p| {
                let rel = (p - spot.center()) / (area.size() * 0.5);
                Vec2::new(rel.x.clamp(-1.0, 1.0), rel.y.clamp(-1.0, 1.0))
            })
        } else {
            None
        };

        let launch_btn_hovered =
            self.tab == Tab::Launch && ctx.memory(|m| m.data.get_temp::<bool>(egui::Id::new("over_launch"))).unwrap_or(false);
        if animate && ((over_her && !self.mascot.was_hovering) || (launch_btn_hovered && !self.mascot.was_over_launch)) {
            self.mascot.trigger_perk();
        }
        self.mascot.was_hovering = over_her;
        self.mascot.was_over_launch = launch_btn_hovered;
        self.mascot.tick(now, dt, pointer_norm, animate);

        let wave = credits_mc || self.dll_loaded || over_her || self.busy || launch_btn_hovered || !self.cfg.welcomed;
        let happy = animate && self.mascot.is_happy(now);
        let blinking = animate && self.mascot.is_blinking(now);

        let mut lift = 0.0;
        let mut sy = 1.0;
        let mut sx = 1.0;
        let mut rx = 0.0;
        let mut ang = 0.0;

        if animate {
            let elapsed = now.duration_since(self.mascot.start).as_secs_f32();
            let breath_rate = if self.busy { 2.8 } else { 1.65 };
            let breath = (elapsed * breath_rate).sin();
            lift += breath * if self.busy { 3.5 } else { 2.2 };
            sy *= 1.0 + breath * 0.0055;

            if let Some(t) = self.mascot.hover_pop_at {
                let e = now.duration_since(t).as_secs_f32();
                if e < 0.34 {
                    let p = (e / 0.34 * std::f32::consts::PI).sin();
                    lift += p * 9.0;
                    sy *= 1.0 + p * 0.018;
                    sx *= 1.0 - p * 0.008;
                    ang += p * 0.018;
                }
            }
            if let Some(t) = self.mascot.click_at {
                let e = now.duration_since(t).as_secs_f32();
                if e < 0.42 {
                    let p = (e / 0.42).clamp(0.0, 1.0);
                    let hop = (p * std::f32::consts::PI).sin() * (-p * 2.1).exp() * 2.0;
                    let squash = (p * std::f32::consts::TAU).sin() * (1.0 - p) * 0.04;
                    lift += hop * 11.0;
                    sy *= 1.0 + squash;
                    sx *= 1.0 - squash * 0.8;
                    ang += (p * std::f32::consts::PI * 2.0).sin() * (1.0 - p) * 0.025;
                }
            }
            if let Some(t) = self.mascot.shake_at {
                let e = now.duration_since(t).as_secs_f32();
                if e < 0.52 {
                    let decay = (1.0 - e / 0.52).powi(2);
                    let osc = (e * 34.0).sin();
                    rx += osc * 9.5 * decay;
                    ang += osc * 0.022 * decay;
                }
            }
            let smile_bob = ctx.animate_bool_with_time(egui::Id::new("hop"), wave || happy, 0.22);
            lift = (lift + smile_bob * 4.0).clamp(-4.0, 16.0);
            ang = (self.mascot.lean_ang + ang).clamp(-0.042, 0.042);
        }

        let scaled_w = w * sx;
        let scaled_h = h * sy;
        let extra_bottom = 18.0 + (scaled_w * 0.5 * ang.abs().sin());
        let bottom_y = area.bottom() + extra_bottom - lift;
        let cx = spot.center().x + self.mascot.lean_x + rx;
        let her = Rect::from_min_max(
            Pos2::new(cx - scaled_w * 0.5, bottom_y - scaled_h),
            Pos2::new(cx + scaled_w * 0.5, bottom_y),
        );

        let set = self.art.ensure_mascot_color(&ctx, credits_mc, pal.accent_rgb);
        let tex = if happy {
            &set.happy
        } else if blinking {
            if wave { &set.wave_blink } else { &set.blink }
        } else if wave {
            &set.wave
        } else {
            &set.hood
        };

        let mp = ui.painter().with_clip_rect(area);
        theme::image_tilted(&mp, tex, her, ang);

        if animate && self.cfg.mascot_sparkles {
            let outline = if pal.is_dark { Color32::from_rgb(0x15, 0x12, 0x0F) } else { pal.ink };
            for sp in &self.mascot.sparks {
                let age = now.duration_since(sp.born).as_secs_f32();
                let t = (age / sp.life).clamp(0.0, 1.0);
                let env = if t < 0.2 { t / 0.2 } else { (1.0 - t) / 0.8 };
                let px = her.left() + (sp.x + sp.vx * age) * her.width();
                let py = her.top() + (sp.y + sp.vy * age) * her.height();
                let col = if sp.accent { pal.accent } else { pal.paper_light };
                theme::sparkle(&mp, Pos2::new(px, py), sp.size * env, sp.rot + sp.spin * age, col, outline);
            }
        }
    }

    fn set_language(&mut self, ctx: &egui::Context, language: u8) {
        self.cfg.language = language;
        self.cfg.save();
        lang::set(language);
        theme::install_fonts(ctx);
        // The game's menu re-reads its settings file while it runs, so change that too.
        let (mut game, _) = UiConfig::load();
        game.language = language;
        match game.save() {
            Ok(_) => self.ui_cfg_exists = true,
            Err(e) => logbook::problem("Settings", format!("Could not change the menu's language: {e}")),
        }
        self.ui_cfg.language = language;
        self.ui_cfg_saved.language = language;
        self.refresh_builds(); // their "3m ago" labels are written when they are scanned
    }

    fn render_welcome(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let area = ui.max_rect();
        let ctx = ui.ctx().clone();
        let col_w = (area.width() * 0.45).clamp(400.0, 480.0);
        let col = Rect::from_min_max(
            area.min + Vec2::new(MARGIN, 4.0),
            Pos2::new(area.left() + MARGIN + col_w, area.bottom() - 10.0),
        );
        self.render_mascot(ui, area, col.right(), pal, false);

        let mut ui = ui.new_child(UiBuilder::new().max_rect(col));
        let ui = &mut ui;
        let wm_w = col_w * 0.6;
        let (wm, _) = ui.allocate_exact_size(Vec2::new(wm_w, wm_w / self.art.wordmark.aspect_ratio()), Sense::hover());
        theme::image_tinted(ui.painter(), &self.art.wordmark, wm, pal.ink);
        ui.add_space(6.0);
        heading(ui, pal, "Welcome!");
        section_label(ui, pal, "Pick your language");
        if let Some(language) = language_grid(ui, pal, col_w) {
            self.set_language(&ctx, language);
        }
        ui.add_space(10.0);

        for (n, (title, note)) in [
            ("Press Launch to open Minecraft", "Yorune loads into the game by itself."),
            ("Open the menu in game", "Press Insert to open or close it."),
            ("Make it yours", "Colours and layout are under Menu style."),
        ]
        .into_iter()
        .enumerate()
        {
            let (r, _) = ui.allocate_exact_size(Vec2::new(col_w, 40.0), Sense::hover());
            let dot = Pos2::new(r.left() + 16.0, r.center().y);
            ui.painter().circle(dot, 14.0, pal.accent, Stroke::new(pal.line, pal.ink));
            ui.painter().text(dot, Align2::CENTER_CENTER, n + 1, black(14.0), pal.accent_fg);
            for (text, y, font, colour) in [(t(title), 2.0, bold(14.5), pal.ink), (t(note), 21.0, body(13.0), pal.ink_soft)] {
                let font = theme::fit(ui.painter(), text, font, col_w - 44.0);
                ui.painter().text(r.left_top() + Vec2::new(42.0, y), Align2::LEFT_TOP, text, font, colour);
            }
        }
        ui.add_space(10.0);

        if big_button(ui, pal, "Get started", Vec2::new(col_w, 64.0), true).clicked() {
            self.cfg.welcomed = true;
            self.cfg.save();
            self.tab = Tab::Launch;
        }
    }

    fn render_launch_tab(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let area = ui.max_rect();
        let ctx = ui.ctx().clone();
        let col_w = (area.width() * 0.43).clamp(390.0, 470.0);
        let col = Rect::from_min_max(
            area.min + Vec2::new(MARGIN, 30.0),
            Pos2::new(area.left() + MARGIN + col_w, area.bottom() - 20.0),
        );

        self.render_mascot(ui, area, col.right(), pal, false);

        let mut ui = ui.new_child(UiBuilder::new().max_rect(col));
        let ui = &mut ui;

        // With the tabs on the left the name is there already.
        let side = self.cfg.layout == 0;
        if !side {
            let (wm, _) = ui.allocate_exact_size(Vec2::new(col_w, col_w / self.art.wordmark.aspect_ratio()), Sense::hover());
            theme::image_tinted(ui.painter(), &self.art.wordmark, wm, pal.ink);
            ui.add_space(18.0);
        }

        let game = self.game_name();
        let several = self.games.len() > 1;
        let state = if self.busy {
            t("Getting ready").to_owned()
        } else if several {
            let loaded = self.games.iter().filter(|g| g.loaded).count();
            tf("{} games open, Yorune in {}", &[&self.games.len(), &loaded])
        } else if self.dll_loaded {
            t("Yorune is running").to_owned()
        } else if self.mc_pid.is_some() || !self.others.is_empty() {
            tf("{} is open", &[&game])
        } else {
            tf("{} is closed", &[&game])
        };
        ui.add(Label::new(RichText::new(state).font(black(if side { 34.0 } else { 22.0 })).color(pal.ink)).wrap());
        ui.add_space(if side { 8.0 } else { 4.0 });

        if several {
            self.render_games(ui, pal);
        } else {
        // Quick detail badges summarizing live client, theme and runtime state.
        let look_name = match self.ui_cfg.panel_look {
            0 => "Minecraft",
            1 => "Modern",
            _ => "Yorune",
        };
        ui.horizontal_wrapped(|ui| {
            ui.spacing_mut().item_spacing = Vec2::new(6.0, 4.0);
            if let Some(pid) = self.mc_pid {
                pill(ui, pal, &format!("PID {pid}"), pal.paper_light, pal.status_ok);
            }
            pill(ui, pal, &tf("Menu: {}", &[&t(look_name)]), pal.paper_light, pal.ink);
            pill(ui, pal, &tf("{} cols", &[&self.ui_cfg.columns]), pal.paper_light, pal.ink);
            if self.ui_cfg.fav_count > 0 {
                pill(ui, pal, &tf("{} favs", &[&self.ui_cfg.fav_count]), pal.accent, pal.accent_fg);
            }
        });
        }
        for o in &self.others {
            ui.add(Label::new(RichText::new(tf("{} is open, but this client isn't made for it", &[&o.label])).font(body(13.5)).color(pal.status_warn)).wrap());
        }
        ui.add_space(6.0);

        // Chosen build
        let (r, _) = ui.allocate_exact_size(Vec2::new(col_w, 74.0), Sense::hover());
        card(ui.painter(), pal, r, pal.paper_light);
        let build = self.selected_build().cloned();
        let mut row = ui.new_child(UiBuilder::new().max_rect(r.shrink2(Vec2::new(18.0, 12.0))));
        {
            row.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                if link(ui, pal, if build.is_some() { "Change" } else { "Find one" }).clicked() {
                    self.open_tab(Tab::Builds);
                }
                ui.add_space(6.0);
                ui.with_layout(egui::Layout::top_down(egui::Align::Min), |ui| {
                    ui.spacing_mut().item_spacing.y = 3.0;
                    let (title, note, c) = match &build {
                        Some(b) => {
                            let (t, c) = self.compat_text(b, pal);
                            (b.name.clone(), t, c)
                        }
                        None => (t("No build chosen").to_owned(), t("Pick a Yorune .dll to start").to_owned(), pal.status_warn),
                    };
                    ui.add(Label::new(RichText::new(title).font(bold(16.0)).color(pal.ink)).truncate());
                    ui.add(Label::new(RichText::new(note).font(body(13.5)).color(c)).truncate());
                });
            });
        }
        ui.add_space(8.0);

        let size = Vec2::new(col_w, 69.0);
        let mut over_launch = false;
        if self.busy {
            let r = big_button(ui, pal, "Cancel", size, true);
            if r.clicked() {
                self.cancel_flag.store(true, Ordering::Relaxed);
                self.status_line = Msg::new("Cancelling...");
            }
        } else if build.is_none() {
            let r = big_button(ui, pal, "Choose a DLL", size, true);
            over_launch = r.hovered();
            if r.clicked() {
                self.pick_dll();
            }
        } else if self.dll_loaded {
            big_button(ui, pal, "Loaded", size, false);
        } else if self.needs_update() {
            let v = self.game_version().unwrap_or_default();
            let r = big_button(ui, pal, &tf("Update for {}", &[&v]), size, true);
            over_launch = r.hovered();
            if r.clicked() {
                self.open_tab(Tab::Builds);
                self.start_update(&ctx);
            }
        } else {
            let count = self.chosen().len();
            let label = match (several, self.mc_pid.is_some()) {
                (true, _) if count == 0 => "Tick a game".to_owned(),
                (true, _) if count == 1 => "Load into 1 game".to_owned(),
                (true, _) => tf("Load into {} games", &[&count]),
                (false, true) => "Load into game".to_owned(),
                (false, false) => "Launch".to_owned(),
            };
            let r = big_button(ui, pal, &label, size, !several || count > 0);
            over_launch = r.hovered();
            if r.clicked() {
                self.start_load_job(true);
            }
        }
        ctx.memory_mut(|m| m.data.insert_temp(egui::Id::new("over_launch"), over_launch));
        ui.add_space(4.0);

        ui.horizontal(|ui| {
            if self.mc_pid.is_some() && !self.busy && link(ui, pal, "Open another Minecraft").clicked() {
                match win::launch_extra_minecraft(self.game.as_ref().is_some_and(|g| g.preview)) {
                    Ok(()) => logbook::info("Game", "Started another Minecraft"),
                    Err(e) => {
                        self.status_line = Msg::raw(e.clone());
                        self.status_err = true;
                        self.status_ok = false;
                        logbook::problem("Game", e);
                    }
                }
            }
            if self.mc_pid.is_none() && !self.busy {
                if link(ui, pal, "Open Minecraft without Yorune").clicked() {
                    match win::launch_minecraft(self.game.as_ref().is_some_and(|g| g.preview)) {
                        Ok(()) => logbook::info("Game", "Opened Minecraft without the client"),
                        Err(e) => {
                            self.status_line = Msg::raw(e.clone());
                            self.status_err = true;
                            self.status_ok = false;
                            logbook::problem("Game", e);
                        }
                    }
                }
            }
        });
        if !self.status_line.is("Ready") {
            let col = if self.status_err {
                pal.status_err
            } else if self.status_ok {
                pal.status_ok
            } else {
                pal.ink
            };
            ui.label(RichText::new(self.status_line.shown()).font(bold(14.0)).color(col));
        }
        if ui.available_height() > 104.0 && !several {
            ui.add_space(6.0);
            self.render_play_time(ui, pal, col_w);
        }
        if side {
            self.render_active(ui, pal);
        }
    }

    /// The client to start an update from: the chosen one if it can be updated, or another that can.
    fn update_source(&self) -> Option<PathBuf> {
        let chosen = self.selected_build().filter(|b| b.has_clues);
        chosen.or_else(|| self.builds.iter().find(|b| b.has_clues)).map(|b| b.path.clone())
    }

    fn needs_update(&self) -> bool {
        self.selected_build().is_some_and(|b| b.stale || matches!(b.compat_against(self.game.as_ref()), Compat::Mismatch(_))) && self.update_source().is_some()
    }

    fn start_update(&mut self, ctx: &egui::Context) {
        let (Some(from), Some(game), None) = (self.update_source(), self.game.clone(), &self.update) else { return };
        let (tx, rx) = mpsc::channel();
        let now = Instant::now();
        let version = game.short().unwrap_or_default();
        logbook::info("Port", format!("Making a client for Minecraft {version} from {}", from.display()));
        self.update = Some(Update {
            rx,
            version,
            step: Msg::new("Opening the game file"),
            progress: 0.0,
            shown: 0.0,
            began: now,
            outcome: None,
            copied: false,
            typist: Typist::new(),
        });
        let wake = ctx.clone();
        updater::start(from, game, tx, move || wake.request_repaint());
    }

    fn drain_update(&mut self) {
        let mut finished = None;
        if let Some(u) = &mut self.update {
            while let Ok(news) = u.rx.try_recv() {
                match news {
                    updater::News::Step(s) => {
                        logbook::detail("Port", format!("{} (after {})", s.english(), win::span(u.began.elapsed())));
                        u.step = s;
                    }
                    updater::News::Progress(p) => u.progress = u.progress.max(p),
                    updater::News::Done(o) => {
                        use logbook::Level::{Good, Problem, Warning};
                        let off = if o.off.is_empty() { "none".to_owned() } else { o.off.join(", ") };
                        let took = win::span(u.began.elapsed());
                        finished = Some(match (&o.file, o.blocked.is_empty()) {
                            (_, false) => (Problem, format!("No client for {}: {} needed things were not found: {}", o.version, o.blocked.len(), o.blocked.join(", "))),
                            (None, _) => (Good, format!("The client already fits Minecraft {} (checked in {took})", o.version)),
                            (Some(f), _) => (
                                if o.off.is_empty() { Good } else { Warning },
                                format!("Made {} in {took}: {} of {} found, {} moved, modules switched off: {off}, chat commands switched off: {}", f.display(), o.found, o.total, o.moved, o.commands),
                            ),
                        });
                        if !o.report.is_empty() {
                            logbook::detail("Port", o.report.replace("\r\n", "\n"));
                        }
                        u.outcome = Some(Ok(*o));
                    }
                    updater::News::Failed(why) => {
                        finished = Some((logbook::Level::Problem, format!("It did not work: {}", why.english())));
                        u.outcome = Some(Err(why));
                    }
                }
            }
        }
        if let Some((level, line)) = finished {
            logbook::write(level, "Port", line);
            if let Some(dir) = updater::folder().filter(|d| d.is_dir()) {
                let dir = dir.to_string_lossy().into_owned();
                if !self.cfg.scan_dirs.iter().any(|d| d.eq_ignore_ascii_case(&dir)) {
                    self.cfg.scan_dirs.push(dir);
                    self.cfg.save();
                }
            }
            self.refresh_builds();
        }
    }

    /// Her at the computer while the client is updated, and what came of it.
    fn render_update(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let area = ui.max_rect();
        let ctx = ui.ctx().clone();
        let animate = self.cfg.mascot_animated;
        let Some(u) = &mut self.update else { return };
        let dt = ctx.input(|i| i.stable_dt).min(0.1);
        u.shown += (u.progress - u.shown) * (dt * 9.0).min(1.0);
        if u.outcome.is_some() {
            u.shown = u.progress;
        }

        // ---- she sits at the bottom left, on a line that runs across the window
        let desk_w = (area.width() * 0.5).min((area.height() - 60.0) * 1.27);
        let face = match &u.outcome {
            Some(Ok(o)) if o.blocked.is_empty() => Some("happy"),
            Some(_) => Some("oops"),
            None => None,
        };
        let pose = u.typist.pose(animate, face);
        let art = self.art.desk(&ctx, pal.accent_rgb);
        let size = Vec2::new(desk_w, desk_w * art.size.y / art.size.x);
        let floor = area.bottom() - 26.0;
        let spot = Rect::from_min_size(Pos2::new(area.left() + MARGIN - 6.0, floor - size.y), size);
        if self.cfg.show_halftone {
            theme::halftone(ui.painter(), area, pal, 0.6 * self.cfg.halftone_strength);
        }
        if pal.is_dark {
            // her black hair needs something light behind it
            let card = Rect::from_min_max(spot.min - Vec2::new(8.0, 26.0), spot.max + Vec2::new(8.0, 0.0));
            ui.painter().rect(card, pal.cr(24.0), Color32::from_rgb(0xF1, 0xEC, 0xE0), Stroke::new(2.0_f32, pal.ink), StrokeKind::Outside);
        }
        art.paint(ui.painter(), spot, &pose);

        // ---- words on the right
        let col = Rect::from_min_max(Pos2::new(spot.right() + 34.0, area.top() + 34.0), Pos2::new(area.right() - MARGIN, floor));
        let mut child = ui.new_child(UiBuilder::new().max_rect(col));
        let ui = &mut child;
        ui.spacing_mut().item_spacing.y = 6.0;
        let text = |ui: &mut egui::Ui, s: String, font: egui::FontId, c: Color32| {
            ui.add(Label::new(RichText::new(s).font(font).color(c)).wrap());
        };
        let (mut close, mut use_file, mut copy) = (false, None, None);
        match &u.outcome {
            None => {
                ui.add_space((col.height() * 0.24).min(120.0));
                text(ui, t("Updating Yorune").to_owned(), black(30.0), pal.ink);
                text(ui, tf("For Minecraft {}", &[&u.version]), bold(16.0), pal.ink_soft);
                ui.add_space(20.0);
                let percent = (u.shown * 100.0).round().clamp(0.0, 100.0);
                ui.horizontal(|ui| {
                    ui.label(RichText::new(format!("{percent:.0}%")).font(black(44.0)).color(pal.ink));
                });
                let (r, _) = ui.allocate_exact_size(Vec2::new(col.width(), 26.0), Sense::hover());
                let cr = pal.cr(13.0);
                ui.painter().rect_filled(r, cr, pal.paper_deep);
                let fill = Rect::from_min_size(r.min, Vec2::new((r.width() * u.shown).max(18.0), r.height()));
                ui.painter().rect_filled(fill, cr, pal.accent);
                ui.painter().rect_stroke(r, cr, Stroke::new((pal.line + 0.5).max(2.0), pal.ink), StrokeKind::Inside);
                ui.add_space(6.0);
                text(ui, u.step.shown(), bold(16.0), pal.ink);
                let gone = u.began.elapsed().as_secs_f32();
                let left = if u.progress >= 0.93 {
                    t("Almost done").to_owned()
                } else if gone < 0.6 || u.progress < 0.06 {
                    t("Working out the time...").to_owned()
                } else {
                    tf("About {} s left", &[&((gone / u.progress * (1.0 - u.progress)).ceil().max(1.0) as u32)])
                };
                text(ui, left, body(15.0), pal.ink_soft);
            }
            Some(Err(why)) => {
                ui.add_space((col.height() * 0.24).min(120.0));
                text(ui, t("Couldn't update by itself").to_owned(), black(28.0), pal.ink);
                text(ui, why.shown(), body(16.0), pal.ink);
                ui.add_space(14.0);
                close = button(ui, pal, "Back", true).clicked();
            }
            Some(Ok(o)) if !o.blocked.is_empty() => {
                text(ui, t("Couldn't update by itself").to_owned(), black(28.0), pal.ink);
                text(ui, tf("Too much changed in Minecraft {}. The client can't run without these:", &[&o.version]), body(15.0), pal.ink);
                ui.add_space(4.0);
                for b in o.blocked.iter().take(9) {
                    text(ui, format!("·  {b}"), bold(14.0), pal.ink);
                }
                if o.blocked.len() > 9 {
                    text(ui, tf("and {} more", &[&(o.blocked.len() - 9)]), body(14.0), pal.ink_soft);
                }
                ui.add_space(12.0);
                ui.horizontal(|ui| {
                    if accent_button(ui, pal, if u.copied { "Copied" } else { "Copy report" }, true).clicked() {
                        copy = Some(o.report.clone());
                    }
                    close = button(ui, pal, "Back", true).clicked();
                });
            }
            Some(Ok(o)) => {
                let same = o.file.is_none();
                ui.add_space((col.height() * 0.12).min(60.0));
                let title = if same { t("Everything still fits").to_owned() } else { tf("Ready for Minecraft {}", &[&o.version]) };
                text(ui, title, black(28.0), pal.ink);
                if same {
                    text(ui, tf("Your client is already right for Minecraft {}.", &[&o.version]), body(16.0), pal.ink);
                }
                text(ui, tf("Found {} of {}, and {} had moved", &[&o.found, &o.total, &o.moved]), bold(15.0), pal.ink_soft);
                ui.add_space(8.0);
                let mut off = o.off.clone();
                if o.commands > 0 {
                    off.push(tf("{} chat commands", &[&o.commands]));
                }
                if !off.is_empty() {
                    text(ui, t("Switched off, because they weren't found:").to_owned(), body(15.0), pal.ink);
                    ScrollArea::vertical().id_salt("off").max_height(96.0).show(ui, |ui| text(ui, off.join(", "), bold(15.0), pal.ink));
                } else if !same {
                    text(ui, t("Nothing had to be switched off.").to_owned(), body(15.0), pal.ink);
                }
                if !same {
                    ui.add_space(4.0);
                    text(ui, t("Nobody has tried this build yet. If the game crashes, pick your old one again.").to_owned(), body(14.0), pal.status_warn);
                }
                ui.add_space(12.0);
                ui.horizontal(|ui| {
                    if let Some(f) = &o.file {
                        if accent_button(ui, pal, "Use it", true).clicked() {
                            use_file = Some(f.clone());
                        }
                        if button(ui, pal, if u.copied { "Copied" } else { "Copy report" }, true).clicked() {
                            copy = Some(o.report.clone());
                        }
                    }
                    close = button(ui, pal, "Back", true).clicked();
                });
            }
        }
        if let Some(text) = copy {
            ctx.copy_text(text);
            u.copied = true;
        }
        if let Some(f) = use_file {
            self.cfg.selected_dll = Some(f.to_string_lossy().into_owned());
            self.cfg.save();
            self.refresh_builds();
            self.update = None;
            self.tab = Tab::Launch;
            self.last_poll = Instant::now() - Duration::from_secs(5);
        } else if close {
            self.update = None;
        }
    }

    fn render_builds_tab(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        ui.horizontal(|ui| {
            heading(ui, pal, "Builds");
            ui.add_space(8.0);
            pill(ui, pal, &tf("{} found", &[&self.builds.len()]), pal.paper_light, pal.ink);
            ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                if button(ui, pal, "Refresh", true).clicked() {
                    self.refresh_builds();
                }
                if self.update_source().is_some() {
                    if let Some(v) = self.game_version() {
                        let fits = self.builds.iter().any(|b| b.has_clues && b.compat_against(self.game.as_ref()) == Compat::Match);
                        let label = if fits { t("Check offsets").to_owned() } else { tf("Update for {}", &[&v]) };
                        let clicked = if fits { button(ui, pal, &label, !self.busy) } else { accent_button(ui, pal, &label, !self.busy) }.clicked();
                        if clicked {
                            self.start_update(ui.ctx());
                        }
                    }
                }
                if button(ui, pal, "Add folder", true).clicked() {
                    if let Some(dir) = rfd::FileDialog::new().pick_folder() {
                        let s = strip_verbatim(dir).to_string_lossy().into_owned();
                        if !self.cfg.scan_dirs.iter().any(|d| d.eq_ignore_ascii_case(&s)) {
                            self.cfg.scan_dirs.push(s);
                            self.cfg.save();
                        }
                        self.refresh_builds();
                    }
                }
                if button(ui, pal, "Add DLL", true).clicked() {
                    self.pick_dll();
                }
            });
        });
        ui.add_space(8.0);

        let mut pick: Option<String> = None;
        let mut reveal: Option<PathBuf> = None;
        let mut remove_dir: Option<usize> = None;
        let selected = self.cfg.selected_dll.clone().unwrap_or_default();
        let list_h = (ui.available_height() - 88.0).max(160.0);
        if self.builds.is_empty() {
            // nothing to list: what to do, in the middle, with her beside it
            let (r, _) = ui.allocate_exact_size(Vec2::new(ui.available_width(), list_h), Sense::hover());
            card(ui.painter(), pal, r, pal.paper_light);
            if self.cfg.show_halftone {
                theme::halftone(&ui.painter().with_clip_rect(r.shrink(pal.line + 1.0)), r.shrink(pal.line + 3.0), pal, self.cfg.halftone_strength * 0.8);
            }
            let half = r.center().x - 10.0;
            self.render_pose(ui, pal, "builds", "look", Rect::from_min_max(r.min + Vec2::new(20.0, 22.0), Pos2::new(half - 20.0, r.bottom() - 14.0)));
            let mut words = ui.new_child(UiBuilder::new().max_rect(Rect::from_min_max(Pos2::new(half, r.center().y - 74.0), r.max - Vec2::splat(20.0))));
            words.add(Label::new(RichText::new(t("No build chosen")).font(black(24.0)).color(pal.ink)).wrap());
            words.add_space(4.0);
            words.add(Label::new(RichText::new(t("No builds here yet. Add a DLL, or a folder that has one.")).font(body(14.5)).color(pal.ink_soft)).wrap());
            words.add_space(12.0);
            if accent_button(&mut words, pal, "Add DLL", true).clicked() {
                self.pick_dll();
            }
        } else {

        ScrollArea::vertical().id_salt("builds").max_height(list_h).auto_shrink([false, false]).show(ui, |ui| {
            for b in &self.builds {
                let path = b.path.to_string_lossy().into_owned();
                let on = path.eq_ignore_ascii_case(&selected);
                let (r, resp) = ui.allocate_exact_size(Vec2::new(ui.available_width() - 6.0, 68.0), Sense::click());
                let fill = if on { pal.accent } else if resp.hovered() { pal.paper_deep } else { pal.paper_light };
                let fg = if on { pal.accent_fg } else { pal.ink };
                card(ui.painter(), pal, r, fill);

                let dot = Pos2::new(r.left() + 26.0, r.center().y);
                ui.painter().circle(dot, 9.0, pal.paper_light, Stroke::new(2.0_f32, pal.ink));
                if on {
                    ui.painter().circle_filled(dot, 4.5, pal.ink);
                }
                let (note, c) = self.compat_text(b, pal);
                let mut row = ui.new_child(UiBuilder::new().max_rect(Rect::from_min_max(
                    Pos2::new(r.left() + 48.0, r.top() + 10.0),
                    Pos2::new(r.right() - 16.0, r.bottom() - 8.0),
                )));
                {
                    row.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                        if link(ui, pal, "Show file").clicked() {
                            reveal = Some(b.path.clone());
                        }
                        ui.add_space(8.0);
                        let meta = format!("{}, {}", b.size_label(), b.modified_label);
                        ui.label(RichText::new(meta).font(body(13.0)).color(if on { fg } else { pal.ink_soft }));
                        ui.add_space(8.0);
                        pill(
                            ui,
                            pal,
                            if b.pe_valid { "PE OK" } else { "BAD PE" },
                            if on { pal.paper_light } else { pal.paper_deep },
                            if b.pe_valid { pal.ink } else { pal.status_err },
                        );
                        ui.add_space(8.0);
                        ui.with_layout(egui::Layout::top_down(egui::Align::Min), |ui| {
                            ui.spacing_mut().item_spacing.y = 2.0;
                            ui.add(Label::new(RichText::new(&b.name).font(bold(15.5)).color(fg)).truncate());
                            ui.add(Label::new(RichText::new(note).font(body(13.5)).color(if on { fg } else { c })).truncate());
                        });
                    });
                }
                if resp.on_hover_cursor(egui::CursorIcon::PointingHand).clicked() {
                    pick = Some(path);
                }
            }
        });
        }

        ui.add_space(6.0);
        section_label(ui, pal, "WATCHED FOLDERS");
        ui.add_space(2.0);
        ui.horizontal_wrapped(|ui| {
            ui.spacing_mut().item_spacing = Vec2::new(6.0, 4.0);
            for (i, d) in self.cfg.scan_dirs.iter().enumerate() {
                let short = PathBuf::from(d)
                    .file_name()
                    .map(|n| n.to_string_lossy().into_owned())
                    .unwrap_or_else(|| d.clone());
                let g = ui.painter().layout_no_wrap(format!("{short}  x"), body(12.5), pal.ink);
                let (r, resp) = ui.allocate_exact_size(Vec2::new(g.size().x + 16.0, 24.0), Sense::click());
                ui.painter().rect(
                    r,
                    pal.cr(8.0),
                    if resp.hovered() { pal.paper_deep } else { pal.paper_light },
                    Stroke::new(1.3_f32, pal.ink),
                    StrokeKind::Inside,
                );
                ui.painter().text(r.center(), Align2::CENTER_CENTER, format!("{short}  x"), body(12.5), pal.ink);
                if resp.on_hover_text(d).on_hover_cursor(egui::CursorIcon::PointingHand).clicked() && self.cfg.scan_dirs.len() > 1 {
                    remove_dir = Some(i);
                }
            }
        });

        if let Some(i) = remove_dir {
            self.cfg.scan_dirs.remove(i);
            self.cfg.save();
            self.refresh_builds();
        }
        if let Some(p) = reveal {
            win::reveal_in_explorer(&p);
        }
        if let Some(sel) = pick {
            self.cfg.selected_dll = Some(sel.clone());
            self.cfg.save();
            logbook::info("Builds", format!("Chose {sel}"));
            self.last_poll = Instant::now() - Duration::from_secs(5);
            self.poll_runtime();
        }
    }

    fn render_theme_tab(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        ui.horizontal(|ui| {
            heading(ui, pal, "Menu style");
            ui.add_space(6.0);
            pill(ui, pal, "In-game menu", pal.paper_light, pal.ink_soft);
            if self.ui_cfg.ui_style == 0 {
                pill(ui, pal, "Classic ignores theme", pal.status_warn, Color32::WHITE);
            }
            ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                let save_resp = if self.ui_cfg_dirty {
                    theme::accent_button(ui, pal, "Save to game", true)
                } else {
                    button(ui, pal, "Save to game", true)
                };
                if save_resp.clicked() {
                    self.ui_cfg.keep_game_language();
                    match self.ui_cfg.save() {
                        Ok(p) => {
                            self.ui_cfg_saved = self.ui_cfg;
                            self.ui_cfg_dirty = false;
                            self.ui_cfg_exists = true;
                            self.ui_cfg_note = Msg::with("Saved at {}", &[&win::now_hms()]);
                            logbook::info("Menu", format!("Saved the menu style to {}", p.display()));
                        }
                        Err(e) => {
                            self.ui_cfg_note = Msg::raw(e.clone());
                            logbook::problem("Menu", format!("Could not save the menu style: {e}"));
                        }
                    }
                }
                if button(ui, pal, "Undo", self.ui_cfg_dirty || self.ui_cfg.checksum != self.ui_cfg_saved.checksum).clicked() {
                    self.ui_cfg = self.ui_cfg_saved;
                    self.ui_cfg_dirty = false;
                    if self.ui_cfg_live_sync {
                        self.ui_cfg.keep_game_language();
                        let _ = self.ui_cfg.save();
                        self.ui_cfg_note = Msg::with("Reverted at {}", &[&win::now_hms()]);
                    } else {
                        self.ui_cfg_note = Msg::new("Back to saved style");
                    }
                }
                if button(ui, pal, "Defaults", true).clicked() {
                    let prev_favs = self.ui_cfg.favs;
                    let prev_fc = self.ui_cfg.fav_count;
                    self.ui_cfg = UiConfig { favs: prev_favs, fav_count: prev_fc, ..UiConfig::default() };
                    self.ui_cfg_dirty = true;
                    if self.ui_cfg_live_sync {
                        self.ui_cfg.keep_game_language();
                        if let Ok(_) = self.ui_cfg.save() {
                            self.ui_cfg_dirty = false;
                            self.ui_cfg_exists = true;
                            self.ui_cfg_note = Msg::with("Reset & synced {}", &[&win::now_hms()]);
                        }
                    } else {
                        self.ui_cfg_note = Msg::new("Defaults, click Save to apply");
                    }
                }
                ui.add_space(4.0);
                toggle(ui, pal, &mut self.ui_cfg_live_sync);
                label(ui, pal, "Live");
            });
        });
        ui.horizontal(|ui| {
            let c = if self.ui_cfg_dirty { pal.status_warn } else { pal.ink_soft };
            ui.label(
                RichText::new(t("Edits the in-game ClickGUI & main-menu panel (launcher colors are in Settings)."))
                    .font(body(12.5))
                    .color(pal.ink_soft),
            );
            ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                ui.add(Label::new(RichText::new(self.ui_cfg_note.shown()).font(bold(12.5)).color(c)).truncate());
            });
        });
        ui.add_space(4.0);

        let area = ui.available_rect_before_wrap();
        let left_w = area.width() * 0.51;
        let left = Rect::from_min_size(area.min, Vec2::new(left_w, area.height()));
        let right = Rect::from_min_max(Pos2::new(left.right() + 24.0, area.top()), area.max);
        let mut changed = false;

        // Left: live menu preview + presets + extra color swatches + summary details
        let mut l = ui.new_child(UiBuilder::new().max_rect(left));
        let preview_h = (area.height() - 188.0).max(175.0);
        let (pr, _) = l.allocate_exact_size(Vec2::new(left_w, preview_h), Sense::hover());
        card(l.painter(), pal, pr, pal.paper_deep);
        self.paint_menu_preview(l.painter(), pr.shrink(18.0), pal);

        l.add_space(6.0);
        section_label(&mut l, pal, "PRESETS");
        let gap = 6.0;
        let pw = (left_w - gap * 3.0) / 4.0;
        egui::Grid::new("presets").spacing(Vec2::splat(gap)).show(&mut l, |ui| {
            for (i, preset) in PRESETS.iter().enumerate() {
                let on = self.ui_cfg.preset_id as usize == i && self.ui_cfg.accent_rgb == preset.acc;
                let (r, resp) = ui.allocate_exact_size(Vec2::new(pw, 34.0), Sense::click());
                let fill = if on { pal.ink } else if resp.hovered() { pal.paper_deep } else { pal.paper_light };
                card(ui.painter(), pal, r, fill);
                let c = Pos2::new(r.left() + 16.0, r.center().y);
                let [ar, ag, ab] = preset.acc;
                ui.painter().circle(c, 6.5, Color32::from_rgb(ar, ag, ab), Stroke::new(1.8_f32, if on { pal.paper } else { pal.ink }));
                let name = if preset.name == "ClassicMC" { "Classic" } else { preset.name };
                ui.painter().text(
                    Pos2::new(c.x + 12.0, c.y),
                    Align2::LEFT_CENTER,
                    name,
                    bold(12.0),
                    if on { pal.paper } else { pal.ink },
                );
                if resp.on_hover_cursor(egui::CursorIcon::PointingHand).clicked() {
                    self.ui_cfg.apply_preset(i);
                    changed = true;
                }
                if i % 4 == 3 {
                    ui.end_row();
                }
            }
        });

        l.add_space(4.0);
        section_label(&mut l, pal, "EXTRA PALETTES");
        l.horizontal_wrapped(|ui| {
            ui.spacing_mut().item_spacing = Vec2::new(6.0, 4.0);
            for (i, sw) in EXTRA_SWATCHES.iter().enumerate() {
                let on = self.ui_cfg.accent_rgb == sw.acc;
                let (r, resp) = ui.allocate_exact_size(Vec2::new((left_w - 7.0 * 6.0) / 8.0, 26.0), Sense::click());
                let col = Color32::from_rgb(sw.acc[0], sw.acc[1], sw.acc[2]);
                ui.painter().rect(
                    r,
                    pal.cr(7.0),
                    col,
                    Stroke::new(if on { 2.6_f32 } else { 1.4_f32 }, pal.ink),
                    StrokeKind::Inside,
                );
                if on {
                    ui.painter().circle_filled(r.center(), 3.5, pal.paper_light);
                }
                if resp.on_hover_text(sw.name).on_hover_cursor(egui::CursorIcon::PointingHand).clicked() {
                    self.ui_cfg.apply_swatch(i);
                    changed = true;
                }
            }
        });

        l.add_space(4.0);
        l.horizontal(|ui| {
            pill(ui, pal, &tf("{} favs", &[&self.ui_cfg.fav_count]), pal.paper_light, pal.ink);
            pill(ui, pal, "sidebar_ui.bin (332 B)", pal.paper_light, pal.ink_soft);
            if link(ui, pal, "Reset win pos").clicked() {
                self.ui_cfg.reset_window();
                changed = true;
            }
        });

        // Right: full scrollable UiConfig controls
        let mut r = ui.new_child(UiBuilder::new().max_rect(right));
        ScrollArea::vertical().id_salt("style").auto_shrink([false, false]).show(&mut r, |ui| {
            ui.spacing_mut().item_spacing.y = 6.0;
            let w = ui.available_width() - 10.0;
            let cfg = &mut self.ui_cfg;
            // longer words elsewhere need a wider name column
            let label_w = if lang::current() == 0 { 76.0 } else { 96.0 };
            let mut choice = |ui: &mut egui::Ui, name: &str, opts: &[&str], val: &mut u8, base: u8| {
                ui.horizontal(|ui| {
                    let (lr, _) = ui.allocate_exact_size(Vec2::new(label_w, 30.0), Sense::hover());
                    let font = theme::fit(ui.painter(), t(name), bold(13.0), label_w - 4.0);
                    ui.painter().text(lr.left_center(), Align2::LEFT_CENTER, t(name), font, pal.ink);
                    let mut i = val.saturating_sub(base) as usize;
                    if segmented(ui, pal, (w - label_w - 10.0).max(120.0), opts, &mut i) {
                        *val = i as u8 + base;
                        changed = true;
                    }
                });
            };

            section_label(ui, pal, "LAYOUT");
            choice(ui, "Menu", &["Classic", "Sidebar"], &mut cfg.ui_style, 0);
            let mut look = (cfg.panel_look + 1) % 3;
            let was = look;
            choice(ui, "Look", &["Yorune", "Minecraft", "Modern"], &mut look, 0);
            if look != was {
                cfg.set_look((look + 2) % 3);
            }
            choice(ui, "Tabs on", &["Left", "Right"], &mut cfg.sidebar_side, 0);
            choice(ui, "Columns", &["1", "2", "3"], &mut cfg.columns, 1);
            choice(ui, "Density", &["Cozy", "Compact"], &mut cfg.density, 0);
            choice(ui, "Settings", &["Inspector", "Inline"], &mut cfg.settings_view, 0);

            ui.add_space(4.0);
            section_label(ui, pal, "SHAPE & EFFECTS");
            choice(ui, "Font", &["Pixel", "Smooth", "Plain"], &mut cfg.font_choice, 0);
            choice(ui, "Corners", &["Round", "Soft", "Sharp"], &mut cfg.corner_style, 0);
            choice(ui, "Toggles", &["Switch", "Dot", "Border"], &mut cfg.toggle_style, 0);
            choice(ui, "Border", &["Accent", "Outline", "None"], &mut cfg.border_style, 0);
            choice(ui, "Accent fx", &["Solid", "Grad", "Wave"], &mut cfg.accent_mode, 0);

            ui.add_space(4.0);
            section_label(ui, pal, "COLORS");
            ui.horizontal_wrapped(|ui| {
                label(ui, pal, "Accent");
                changed |= ui.color_edit_button_srgb(&mut cfg.accent_rgb).changed();
                ui.label(RichText::new(hex_rgb(cfg.accent_rgb)).font(mono(12.0)).color(pal.ink_soft));
                if link(ui, pal, "Copy").clicked() {
                    ui.ctx().copy_text(hex_rgb(cfg.accent_rgb));
                }
                if link(ui, pal, "Match launcher").clicked() {
                    cfg.accent_rgb = pal.accent_rgb;
                    changed = true;
                }
            });
            ui.horizontal_wrapped(|ui| {
                label(ui, pal, "Base bg");
                if ui.color_edit_button_srgb(&mut cfg.base_rgb).changed() {
                    cfg.clamp_base();
                    changed = true;
                }
                ui.label(RichText::new(hex_rgb(cfg.base_rgb)).font(mono(12.0)).color(pal.ink_soft));
                ui.label(
                    RichText::new(t(if cfg.panel_look == LOOK_YORUNE { "(paper)" } else { "(dark)" }))
                        .font(body(12.0))
                        .color(pal.ink_soft),
                );
            });

            ui.add_space(4.0);
            section_label(ui, pal, "SIZING");
            ui.spacing_mut().slider_width = (w - label_w - 70.0).max(80.0);
            let mut slide = |ui: &mut egui::Ui, name: &str, val: &mut f32, lo: f32, hi: f32, fmt: &dyn Fn(f32) -> String| {
                ui.horizontal(|ui| {
                    let (lr, _) = ui.allocate_exact_size(Vec2::new(label_w, 24.0), Sense::hover());
                    let font = theme::fit(ui.painter(), t(name), bold(13.0), label_w - 4.0);
                    ui.painter().text(lr.left_center(), Align2::LEFT_CENTER, t(name), font, pal.ink);
                    changed |= ui.add(egui::Slider::new(val, lo..=hi).show_value(false)).changed();
                    ui.label(RichText::new(fmt(*val)).font(body(13.0)).color(pal.ink));
                });
            };
            slide(ui, "Opacity", &mut cfg.panel_opacity, 0.5, 1.0, &|v| format!("{:.0}%", v * 100.0));
            slide(ui, "Dim game", &mut cfg.backdrop_dim, 0.0, 0.75, &|v| format!("{:.0}%", v * 100.0));
            slide(ui, "Tab width", &mut cfg.sidebar_width, 88.0, 144.0, &|v| format!("{v:.0}"));
            slide(ui, "Text size", &mut cfg.text_scale, 0.78, 1.15, &|v| format!("{:.0}%", v * 100.0));

            ui.add_space(4.0);
            section_label(ui, pal, "DETAILS & TOGGLES");
            let mut tog_pair = |ui: &mut egui::Ui, l_name: &str, l_val: &mut u8, r_name: &str, r_val: &mut u8| {
                ui.horizontal(|ui| {
                    let half = (w - 16.0) * 0.5;
                    ui.allocate_ui_with_layout(Vec2::new(half, 26.0), egui::Layout::left_to_right(egui::Align::Center), |ui| {
                        let mut b = *l_val != 0;
                        if toggle(ui, pal, &mut b) {
                            *l_val = b as u8;
                            changed = true;
                        }
                        label(ui, pal, l_name);
                    });
                    ui.allocate_ui_with_layout(Vec2::new(half, 26.0), egui::Layout::left_to_right(egui::Align::Center), |ui| {
                        let mut b = *r_val != 0;
                        if toggle(ui, pal, &mut b) {
                            *r_val = b as u8;
                            changed = true;
                        }
                        label(ui, pal, r_name);
                    });
                });
            };
            tog_pair(ui, "Tooltips", &mut cfg.show_tooltips, "Keybinds", &mut cfg.show_keybinds);
            tog_pair(ui, "Tab counts", &mut cfg.show_tab_counts, "Search bar", &mut cfg.show_search_bar);
            tog_pair(ui, "Search all", &mut cfg.search_all_tabs, "Animations", &mut cfg.animations);
            if cfg.panel_look == LOOK_YORUNE {
                ui.horizontal(|ui| {
                    let half = (w - 16.0) * 0.5;
                    ui.allocate_ui_with_layout(Vec2::new(half, 26.0), egui::Layout::left_to_right(egui::Align::Center), |ui| {
                        let mut on = cfg.hide_mascot == 0;
                        if toggle(ui, pal, &mut on) {
                            cfg.hide_mascot = !on as u8;
                            changed = true;
                        }
                        label(ui, pal, "Mascot");
                    });
                    ui.allocate_ui_with_layout(Vec2::new(half, 26.0), egui::Layout::left_to_right(egui::Align::Center), |ui| {
                        let mut on = cfg.plain_title == 0;
                        if toggle(ui, pal, &mut on) {
                            cfg.plain_title = !on as u8;
                            changed = true;
                        }
                        label(ui, pal, "Title screen");
                    });
                });
            }
            ui.add_space(6.0);
        });

        if changed {
            if self.ui_cfg_live_sync {
                self.ui_cfg.keep_game_language();
                match self.ui_cfg.save() {
                    Ok(_) => {
                        self.ui_cfg_dirty = false;
                        self.ui_cfg_exists = true;
                        self.ui_cfg_note = Msg::with("Live synced {}", &[&win::now_hms()]);
                    }
                    Err(e) => {
                        self.ui_cfg_dirty = true;
                        if !self.ui_cfg_note.is(&e) {
                            logbook::problem("Menu", format!("Could not save the menu style: {e}"));
                        }
                        self.ui_cfg_note = Msg::raw(e);
                    }
                }
            } else {
                self.ui_cfg_dirty = true;
                self.ui_cfg_note = Msg::new("Not saved yet - click Save to game");
            }
        }
    }

    /// Stand-in for the in-game menu, reflecting layout, shape, toggles, accent effects, and text scale.
    fn paint_menu_preview(&mut self, p: &egui::Painter, bounds: Rect, pal: &Palette) {
        self.art.recolor_preview(p.ctx(), self.ui_cfg.accent_rgb);
        let c = &self.ui_cfg;
        // Subtle backdrop dim wash inside preview card
        if c.backdrop_dim > 0.01 {
            p.rect_filled(bounds.expand(8.0), pal.cr(8.0), Color32::from_black_alpha((c.backdrop_dim * 130.0) as u8));
        }

        let h = bounds.height().min(bounds.width() / 1.55);
        let mut win = Rect::from_center_size(bounds.center(), Vec2::new(h * 1.55, h));
        let u = h / 100.0;
        let ts = c.text_scale.clamp(0.78, 1.15);
        let ink_look = c.panel_look == LOOK_YORUNE;
        if ink_look && c.ui_style == 1 && c.hide_mascot == 0 {
            win = Rect::from_min_size(
                bounds.left_center() - Vec2::new(0.0, h * 0.42),
                Vec2::new(bounds.width() * 0.70, h * 0.84),
            );
            let mh = h * 0.70;
            let floor = bounds.bottom() + 18.0;
            let her = Rect::from_min_max(
                Pos2::new(bounds.right() + 14.0 - mh * self.art.preview.aspect_ratio(), floor - mh),
                Pos2::new(bounds.right() + 14.0, floor),
            );
            theme::image(p, &self.art.preview, her);
        }
        let h = win.height();
        let u = if ink_look { u * 0.84 } else { u };
        let cr = |px: f32| {
            let mult = match c.corner_style {
                0 => 1.0,
                1 => 0.45,
                _ => 0.0,
            };
            CornerRadius::same(if c.panel_look == 0 { 0 } else { (px * u * mult) as u8 })
        };
        let shade = |k: f32| {
            let [r, g, b] = c.base_rgb.map(|v| (v as f32 * k).clamp(0.0, 255.0) as u8);
            Color32::from_rgba_unmultiplied(r, g, b, (c.panel_opacity * 255.0) as u8)
        };
        let acc = Color32::from_rgb(c.accent_rgb[0], c.accent_rgb[1], c.accent_rgb[2]);
        let acc_at = |idx: usize| -> Color32 {
            match c.accent_mode {
                1 => acc.lerp_to_gamma(Color32::from_rgb(255, 210, 130), (idx as f32 * 0.14).min(0.65)),
                2 => {
                    p.ctx().request_repaint_after(Duration::from_millis(50));
                    let phase = (p.ctx().input(|i| i.time) * 1.4 + idx as f64 * 0.55) as f32;
                    let s = phase.sin() * 0.5 + 0.5;
                    Color32::from_rgb(
                        (110.0 + 130.0 * s) as u8,
                        (110.0 + 130.0 * (phase + 2.1).sin().mul_add(0.5, 0.5)) as u8,
                        (110.0 + 130.0 * (phase + 4.2).sin().mul_add(0.5, 0.5)) as u8,
                    )
                }
                _ => acc,
            }
        };
        let text = |pos: Pos2, s: &str, size: f32, col: Color32| {
            p.text(pos, Align2::LEFT_CENTER, t(s), bold(size * u * ts), col);
        };
        let fg_dark = Color32::from_rgb(0x15, 0x12, 0x0F);
        let white = if ink_look && c.ui_style == 1 { fg_dark } else { Color32::from_rgb(0xF2, 0xF2, 0xF2) };
        let grey = if ink_look && c.ui_style == 1 { Color32::from_rgb(0x5A, 0x53, 0x49) } else { Color32::from_rgb(0xAA, 0xAC, 0xB2) };

        if c.ui_style == 0 {
            let w = (win.width() - 16.0 * u) / 5.0;
            for (i, name) in ["Combat", "Visual", "Movement", "Player", "World"].iter().enumerate() {
                let x = win.left() + i as f32 * (w + 4.0 * u);
                let r = Rect::from_min_size(Pos2::new(x, win.top()), Vec2::new(w, (88.0 - (i % 3) as f32 * 14.0) * u));
                p.rect_filled(r, cr(2.0), Color32::from_rgb(0x18, 0x18, 0x18));
                text(Pos2::new(x + 2.5 * u, r.top() + 6.0 * u), name, 4.8, white);
                p.hline(r.x_range(), r.top() + 12.0 * u, Stroke::new(1.0_f32, acc_at(i)));
            }
            return;
        }

        if ink_look {
            p.rect_filled(win.translate(Vec2::new(2.0, 4.0)), cr(5.0), fg_dark);
        }
        p.rect_filled(win, cr(5.0), shade(1.0));
        let sw = win.width() * (c.sidebar_width / 480.0);
        let on_left = c.sidebar_side == 0;
        let sx = if on_left { win.left() } else { win.right() - sw };
        let side = Rect::from_min_size(Pos2::new(sx, win.top()), Vec2::new(sw, h));
        p.rect_filled(side, cr(5.0), shade(if ink_look { 0.93 } else { 0.72 }));
        if ink_look {
            let lw = sw * 0.78;
            let logo = Rect::from_center_size(
                Pos2::new(side.center().x, win.top() + 7.5 * u),
                Vec2::new(lw, lw / self.art.wordmark.aspect_ratio()),
            );
            theme::image_tinted(p, &self.art.wordmark, logo, fg_dark);
            p.vline(if on_left { side.right() } else { side.left() }, side.y_range(), Stroke::new(1.0_f32, fg_dark));
        } else {
            text(Pos2::new(sx + 4.0 * u, win.top() + 7.5 * u), "YORUNE", 5.8, white);
        }
        for (i, (name, cnt)) in [("Combat", "15"), ("Visual", "26"), ("Movement", "29"), ("Player", "24"), ("World", "7"), ("Misc", "23")]
            .iter()
            .enumerate()
        {
            let row_step = if c.density == 1 { 10.2 } else { 12.0 };
            let r = Rect::from_min_size(
                Pos2::new(sx + 2.5 * u, win.top() + (16.0 + row_step * i as f32) * u),
                Vec2::new(sw - 5.0 * u, (row_step - 1.5) * u),
            );
            if i == 0 && ink_look {
                p.rect_filled(r, cr(4.0), fg_dark);
            } else if i == 0 {
                p.rect_filled(r, cr(2.0), acc_at(0).gamma_multiply(0.30));
                let bx = if on_left { r.left() } else { r.right() - 1.2 * u };
                p.rect_filled(Rect::from_min_size(Pos2::new(bx, r.top()), Vec2::new(1.2 * u, r.height())), CornerRadius::ZERO, acc_at(0));
            }
            text(
                Pos2::new(r.left() + 3.5 * u, r.center().y),
                name,
                4.4,
                if ink_look {
                    if i == 0 { Color32::from_rgb(0xF1, 0xEC, 0xE0) } else { fg_dark }
                } else if i == 0 {
                    white
                } else {
                    grey
                },
            );
            if c.show_tab_counts != 0 {
                p.text(
                    Pos2::new(r.right() - 3.5 * u, r.center().y),
                    Align2::RIGHT_CENTER,
                    *cnt,
                    bold(3.6 * u * ts),
                    if i == 0 && ink_look { acc_at(0) } else { grey },
                );
            }
        }

        let mx = if on_left { win.left() + sw } else { win.left() };
        let mw = win.width() - sw;
        text(Pos2::new(mx + 5.0 * u, win.top() + 7.5 * u), "Combat", 5.4, white);
        if c.show_search_bar != 0 {
            let sr = Rect::from_min_size(Pos2::new(mx + mw * 0.44, win.top() + 4.0 * u), Vec2::new(mw * 0.48, 7.2 * u));
            p.rect(sr, cr(2.0), shade(0.90), Stroke::new(1.0_f32, if ink_look { fg_dark } else { grey }), StrokeKind::Inside);
            text(Pos2::new(sr.left() + 2.5 * u, sr.center().y), "Search...", 3.4, grey);
        }
        p.hline(
            mx..=mx + mw,
            win.top() + 14.0 * u,
            Stroke::new(1.0_f32, if ink_look { Color32::from_black_alpha(50) } else { Color32::from_white_alpha(28) }),
        );
        let cols = c.columns.clamp(1, 3) as usize;
        let gap = if c.density == 1 { 2.0 * u } else { 3.0 * u };
        let card_h = if c.density == 1 { 9.5 * u } else { 12.0 * u };
        let row_step = card_h + gap;
        let rows = if c.density == 1 { 6 } else { 5 };
        let cw = (mw - 10.0 * u - gap * (cols as f32 - 1.0)) / cols as f32;
        for row in 0..rows {
            for col in 0..cols {
                let r = Rect::from_min_size(
                    Pos2::new(mx + 5.0 * u + col as f32 * (cw + gap), win.top() + 18.0 * u + row as f32 * row_step),
                    Vec2::new(cw, card_h),
                );
                let on = (row + col) % 3 == 0;
                let a = acc_at(row + col);
                p.rect_filled(r, cr(2.0), if ink_look { if on { a } else { shade(1.05) } } else { shade(1.35) });
                if on && !ink_look {
                    p.rect_filled(r, cr(2.0), a.gamma_multiply(c.toggle_style.eq(&2).then_some(0.14).unwrap_or(0.22)));
                }
                let stroke_col = if on && c.toggle_style == 2 {
                    a
                } else if ink_look {
                    fg_dark
                } else if on {
                    a
                } else {
                    Color32::from_black_alpha(130)
                };
                p.rect_stroke(r, cr(2.0), Stroke::new(if on && c.toggle_style == 2 { 1.8_f32 } else { 1.0_f32 }, stroke_col), StrokeKind::Inside);
                p.rect_filled(
                    Rect::from_min_size(Pos2::new(r.left() + 3.5 * u, r.center().y - 1.2 * u), Vec2::new(cw * 0.36, 2.2 * u)),
                    CornerRadius::ZERO,
                    if on { white } else { grey.gamma_multiply(0.75) },
                );
                if c.show_keybinds != 0 && cw > 26.0 * u {
                    p.rect_filled(
                        Rect::from_center_size(Pos2::new(r.right() - 15.0 * u, r.center().y), Vec2::new(5.5 * u, 3.6 * u)),
                        cr(1.0),
                        Color32::from_black_alpha(45),
                    );
                }
                match c.toggle_style {
                    1 => {
                        p.circle_filled(
                            Pos2::new(r.right() - 5.5 * u, r.center().y),
                            2.2 * u,
                            if on { a } else { Color32::from_black_alpha(95) },
                        );
                    }
                    2 => {}
                    _ => {
                        let t = Rect::from_center_size(Pos2::new(r.right() - 7.0 * u, r.center().y), Vec2::new(8.0 * u, 4.4 * u));
                        if ink_look {
                            let k = Pos2::new(if on { t.right() - t.height() * 0.5 } else { t.left() + t.height() * 0.5 }, t.center().y);
                            p.rect(t, cr(2.2), if on { a } else { Color32::from_rgb(0xE5, 0xDE, 0xCD) }, Stroke::new(1.0_f32, fg_dark), StrokeKind::Inside);
                            p.circle_filled(k, t.height() * 0.30, fg_dark);
                        } else {
                            p.rect_filled(t, cr(2.0), if on { a } else { Color32::from_black_alpha(120) });
                        }
                    }
                }
            }
        }
        let edge = match c.border_style {
            0 => acc_at(0),
            1 => Color32::from_black_alpha(230),
            _ => return,
        };
        p.rect_stroke(win, cr(5.0), Stroke::new(2.0_f32, edge), StrokeKind::Inside);
    }

    fn render_credits_tab(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let area = ui.max_rect();
        let col_w = (area.width() * 0.45).clamp(390.0, 470.0);
        let col = Rect::from_min_max(
            area.min + Vec2::new(MARGIN, 18.0),
            Pos2::new(area.left() + MARGIN + col_w, area.bottom() - 20.0),
        );

        // Reuse the original Yorune mascot design here, gently smiling and blinking.
        self.render_mascot(ui, area, col.right(), pal, true);

        let mut ui = ui.new_child(UiBuilder::new().max_rect(col));
        let ui = &mut ui;

        ui.horizontal(|ui| {
            let (ir, _) = ui.allocate_exact_size(Vec2::splat(34.0), Sense::hover());
            theme::image(ui.painter(), &self.art.icon, ir);
            ui.add_space(4.0);
            heading(ui, pal, "Credits");
        });
        ui.add_space(4.0);
        let mc_label = self.game_name();
        ui.horizontal_wrapped(|ui| {
            ui.spacing_mut().item_spacing = Vec2::new(6.0, 4.0);
            pill(ui, pal, &format!("Yorune {}", self_update::version()), pal.accent, pal.accent_fg);
            pill(ui, pal, &mc_label, pal.paper_light, pal.ink);
            pill(ui, pal, "CC BY-NC 4.0", pal.paper_light, pal.ink_soft);
        });
        ui.add_space(10.0);

        let credit_card = |ui: &mut egui::Ui, title: &str, body_text: &str, extra: &str| {
            let cw = ui.available_width() - 6.0;
            let frame = egui::Frame::NONE
                .fill(pal.paper_light)
                .stroke(Stroke::new(pal.line, pal.ink))
                .corner_radius(pal.cr(12.0))
                .inner_margin(egui::Margin::symmetric(16, 11));
            frame.show(ui, |ui| {
                ui.set_width((cw - 32.0).max(100.0));
                ui.spacing_mut().item_spacing.y = 3.0;
                ui.label(RichText::new(t(title)).font(black(12.5)).color(pal.accent));
                ui.add(Label::new(RichText::new(t(body_text)).font(bold(13.5)).color(pal.ink)).wrap());
                ui.add(Label::new(RichText::new(t(extra)).font(body(12.5)).color(pal.ink_soft)).wrap());
            });
        };

        ScrollArea::vertical().id_salt("credits").auto_shrink([false, false]).show(ui, |ui| {
            ui.spacing_mut().item_spacing.y = 8.0;
            credit_card(
                ui,
                "ORIGINAL CLIENT",
                "By Intop, marioCST, NRGJobro, White & HackerHansen",
                "Updated by Strayings",
            );
            credit_card(
                ui,
                "FOUNDATION & HOOKS",
                "Built on Horion, with libhat by Brady",
                "Sidebar ClickGUI, Yorune print theme & native Rust launcher",
            );
            credit_card(
                ui,
                "LIBRARIES",
                "eframe / egui, rfd, serde, serde_json, windows-sys",
                "Single-binary launcher with embedded sprites & zero external assets",
            );
            credit_card(
                ui,
                "MASCOT & LICENSE",
                "Yorune catgirl mascot (classic sweater & Minecraft hoodie)",
                "Click her on Play or Credits to interact  |  Licensed CC BY-NC 4.0",
            );

            ui.add_space(4.0);
            let sw = ui.available_width() - 6.0;
            let (sr, _) = ui.allocate_exact_size(Vec2::new(sw, 56.0), Sense::hover());
            card(ui.painter(), pal, sr, pal.paper_deep);
            ui.painter().text(sr.left_top() + Vec2::new(16.0, 11.0), Align2::LEFT_TOP, t("ACTIVE PALETTE"), black(11.5), pal.ink_soft);
            let step = ((sw - 32.0) / 4.0).max(74.0);
            let mut sx = sr.left() + 16.0;
            for (name, c) in [
                ("Paper", pal.paper),
                ("Card", pal.paper_light),
                ("Ink", pal.ink),
                ("Accent", pal.accent),
            ] {
                let chip = Rect::from_min_size(Pos2::new(sx, sr.top() + 30.0), Vec2::new(14.0, 14.0));
                ui.painter().rect(chip, pal.cr(4.0), c, Stroke::new(1.4_f32, pal.ink), StrokeKind::Inside);
                ui.painter().text(Pos2::new(chip.right() + 6.0, chip.center().y), Align2::LEFT_CENTER, t(name), bold(12.0), pal.ink);
                sx += step;
            }
        });
    }
}

#[cfg(feature = "shots")]
impl LauncherApp {
    /// Pictures of the update screen: halfway, finished, refused, and finished on a dark theme.
    fn update_shots(&mut self, step: usize) {
        let now = Instant::now();
        let outcome = |blocked: &[&str], off: &[&str]| updater::Outcome {
            version: "26.72".into(), file: Some(PathBuf::from("Yorune_26_72.dll")), found: 251, total: 256, moved: 143,
            off: off.iter().map(|s| s.to_string()).collect(), commands: off.len(), blocked: blocked.iter().map(|s| s.to_string()).collect(), report: String::new(),
        };
        self.tab = Tab::Builds;
        self.cfg.welcomed = true;
        self.cfg.launcher_theme = if step == 3 { 6 } else { 0 };
        self.cfg.language = if step == 4 { 4 } else { 0 };
        lang::set(self.cfg.language);
        self.newer.release = self_update::Release::for_pictures().filter(|_| step != 8);
        let notes = "The launcher can now update itself.\n\n## New\n- Updates for Minecraft: when your game gets a new version, the launcher can make a client for it.\n- Updates for the launcher: this page.\n- AutoClicker and TriggerBot are ready for versions where the attack has moved.";
        self.newer.latest = Some(self_update::Latest { version: if step == 8 { "26.71.1" } else { "26.71.2" }.into(), notes: notes.lines().map(String::from).collect(), newer: None });
        self.newer.progress = (step == 6).then_some(0.63);
        if step >= 5 {
            self.tab = if step == 9 { Tab::Launch } else { Tab::Updates };
            self.cfg.launcher_theme = if step == 7 { 6 } else { 0 };
            self.cfg.language = if step == 9 { 5 } else { 0 };
            lang::set(self.cfg.language);
            self.update = None;
            return;
        }
        self.update = Some(Update {
            rx: mpsc::channel().1, version: "26.72".into(), step: Msg::new("Finding what moved"), progress: 0.62, shown: 0.62,
            began: now - Duration::from_millis(3100), copied: false,
            typist: Typist { hand: Some("left"), hand_until: now + Duration::from_secs(9), blink_at: now + Duration::from_secs(9), seed: 1 },
            outcome: match step {
                0 | 4 => None,
                2 => Some(Ok(outcome(&["LocalPlayer value +0x248", "Screen drawing", "Player::attack"], &[]))),
                _ => Some(Ok(outcome(&[], &["AutoMine", "BlockESP"]))),
            },
        });
    }

    /// Settings, the Create page and the window in every size.
    fn create_shots(&mut self, ctx: &egui::Context, frame: u64, each: u64) {
        use settings_page::Part;
        let step = (frame / each) as usize;
        CREATE_FRAME.store(frame + 1, Ordering::Relaxed);
        let sizes = [(1160, 700), (1160, 700), (1160, 700), (1160, 700), (1160, 700), (1160, 700), (1160, 700), (1160, 700), (700, 434), (700, 434), (1880, 1000), (1880, 1000), (1880, 1000), (1160, 700), (0, 0), (0, 0)];
        if step >= sizes.len() {
            eframe::App::on_exit(self, None);
            std::process::exit(0);
        }
        self.cfg.welcomed = true;
        self.cfg.check_updates = false;
        self.cfg.keep_size = false;
        self.cfg.on_top = false;
        if frame % each == 0 {
            self.cfg.launcher_theme = if step == 6 || step == 7 { 6 } else { 0 };
            self.cfg.language = if step == 7 || step == 9 { 5 } else { 0 };
            self.cfg.layout = (step == 9) as u8;
            lang::set(self.cfg.language);
            theme::install_fonts(ctx);
            let part = |app: &mut Self, p| {
                app.open_tab(Tab::Settings);
                app.open_settings(p);
            };
            match step {
                0 => part(self, None),
                1 => part(self, None),
                13 => part(self, Some(Part::Files)),
                14 | 15 => {}
                6 => part(self, Some(Part::Look)),
                7 | 11 => part(self, None),
                2..=5 => self.open_tab(Tab::Create),
                9 | 10 => self.open_tab(Tab::Launch),
                12 => self.open_tab(Tab::Modules),
                _ => self.open_tab(Tab::Create),
            }
        }
        if frame % each == 2 && self.tab == Tab::Create {
            self.create.show_for_pictures(match step { 2 => 0, 3 => 1, 4 => 2, 5 => 3, 8 => 0, _ => 2 });
        }
        if frame % each == 1 && sizes[step].0 > 0 {
            let s = Vec2::new(sizes[step].0 as f32, sizes[step].1 as f32);
            ctx.send_viewport_cmd(egui::ViewportCommand::InnerSize(s / ctx.zoom_factor()));
        }
        if frame % each == each - 6 {
            ctx.send_viewport_cmd(egui::ViewportCommand::Screenshot(egui::UserData::new(step)));
        }
        self.keep_shots(ctx);
    }

    /// The headline, the page, both kinds of story, a dark theme, another language, tabs on top, and the switch.
    fn news_shots(&mut self, ctx: &egui::Context, mut frame: u64, each: u64) {
        static FROM: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);
        self.cfg.welcomed = true;
        self.cfg.check_updates = false;
        if !self.news_ready() && self.opened.elapsed().as_secs() < 30 {
            FROM.store(frame + 1, Ordering::Relaxed);
            ctx.request_repaint_after(Duration::from_millis(30));
            return;
        }
        frame -= FROM.load(Ordering::Relaxed).min(frame);
        NEWS_FRAME.store(frame, Ordering::Relaxed);
        let step = (frame / each) as usize;
        if step >= 12 {
            eframe::App::on_exit(self, None);
            std::process::exit(0);
        }
        use crate::news::Kind;
        if frame % each == 0 {
            self.cfg.launcher_theme = if step == 6 || step == 7 { 6 } else { 0 };
            self.cfg.language = [0, 0, 0, 0, 0, 0, 0, 4, 5, 0, 0, 7][step];
            self.cfg.layout = matches!(step, 8 | 9) as u8;
            lang::set(self.cfg.language);
            theme::install_fonts(ctx);
            self.tab = if matches!(step, 0 | 8 | 9) { Tab::Launch } else if step == 5 { Tab::Modules } else { Tab::Launch };
            if !matches!(step, 0 | 1 | 5 | 8 | 9) {
                self.open_news();
            }
            self.news_for_pictures([0, 0, 1, 0, 0, 0, 0, 2, 0, 0, 0, 0][step], match step { 7 => Some(Kind::News), 4 | 10 => Some(Kind::Update), _ => None });
        }
        self.shoot(ctx, frame, each, step >= 8);
    }

    fn take_shots(&mut self, ctx: &egui::Context) {
        const EACH: u64 = 45;
        let mut frame = ctx.cumulative_pass_nr();
        if std::env::var_os("YORUNE_SHOTS_LOGS").is_some() {
            // A while for things to happen that end up in the log, then pictures.
            static FROM: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);
            self.cfg.welcomed = true;
            if self.opened.elapsed().as_secs() < 26 {
                if !self.did_auto_load && self.games.first().is_some_and(|g| g.age.as_secs() >= 2) {
                    self.did_auto_load = true;
                    self.cfg.load_delay_ms += 250; // a changed setting
                    self.start_load_job(false);
                }
                self.tab = Tab::Logs;
                FROM.store(frame + 1, Ordering::Relaxed);
                ctx.request_repaint_after(Duration::from_millis(30));
                return;
            }
            frame -= FROM.load(Ordering::Relaxed);
        }
        let step = (frame / EACH) as usize;
        let small = step >= 8;
        if std::env::var_os("YORUNE_SHOTS_CREATE").is_some() {
            return self.create_shots(ctx, frame, EACH);
        }
        if std::env::var_os("YORUNE_SHOTS_NEWS").is_some() {
            return self.news_shots(ctx, frame, EACH);
        }
        if std::env::var_os("YORUNE_SHOTS_LOCKER").is_some() {
            let all = [(0, 0), (1, 0), (2, 0), (7, 0), (3, 0), (4, 0), (8, 0), (9, 0), (6, 0), (5, 0), (10, 0), (0, 37)];
            if step >= all.len() {
                std::process::exit(0);
            }
            self.cfg.welcomed = true;
            self.cfg.check_updates = false;
            if frame % EACH == 0 {
                self.open_tab(Tab::Locker);
                self.cfg.launcher_theme = if step == 9 { 6 } else { 0 };
                self.cfg.language = if step == 10 { 4 } else { 0 };
                self.cfg.layout = (step == 11) as u8;
                lang::set(self.cfg.language);
            }
            self.locker.show_for_pictures(all[step].0, all[step].1);
            return self.shoot(ctx, frame, EACH, small);
        }
        if std::env::var_os("YORUNE_SHOTS_PAGES").is_some() {
            if step >= 20 {
                std::process::exit(0);
            }
            self.cfg.welcomed = true;
            self.cfg.check_updates = false;
            if frame % EACH == 0 {
                let order = [Tab::Launch, Tab::Modules, Tab::Modules, Tab::Modules, Tab::Builds, Tab::Theme, Tab::Logs, Tab::Updates, Tab::Settings, Tab::Credits, Tab::Modules, Tab::Launch, Tab::Launch, Tab::Modules, Tab::Skins, Tab::Skins, Tab::Launch, Tab::Launch, Tab::Launch, Tab::Settings];
                self.open_tab(order[step]);
                self.cfg.launcher_theme = if matches!(step, 10 | 15 | 18) { 6 } else { 0 };
                self.cfg.language = if step == 13 { 5 } else if matches!(step, 15 | 18) { 4 } else { 0 };
                self.cfg.layout = (step == 12) as u8;
                lang::set(self.cfg.language);
                self.newer.release = self_update::Release::for_pictures().filter(|_| step >= 3);
                self.newer.latest = Some(self_update::Latest { version: "26.71.3".into(), notes: vec!["What is new goes here.".into()], newer: None });
            }
            self.dll_loaded = step == 11;
            self.busy = step == 12;
            if step == 7 {
                self.newer.progress = Some(0.42);
            } else {
                self.newer.progress = None;
            }
            let (y, m, _) = crate::character::date_of(crate::character::today());
            self.skins.show_days(if step == 16 { 9 } else { i64::from(step == 17) * 3 }, matches!(step, 17 | 18).then_some(if step == 17 { (y - i64::from(m == 1), if m == 1 { 12 } else { m - 1 }) } else { (y, m) }));
            if step == 19 && frame % EACH == 0 {
                self.open_settings(Some(settings_page::Part::News));
            }
            match step {
                1 => self.modules_page.show_for_pictures(0, "Killaura", ""),
                2 => self.modules_page.show_for_pictures(1, "Arraylist", ""),
                3 => self.modules_page.show_for_pictures(0, "", "banana"),
                10 | 13 => self.modules_page.show_for_pictures(0, "SwordBot", ""),
                _ => {}
            }
        } else if std::env::var_os("YORUNE_SHOTS_LOGS").is_some() {
            if step >= 9 {
                eframe::App::on_exit(self, None);
                std::process::exit(0);
            }
            let (view, filter, problems) = [(0, "", false), (1, "", false), (2, "", false), (0, "", true), (0, "swordbot", false), (0, "nothing like it", false), (0, "", false), (0, "", false), (2, "", false)][step];
            self.logs.view = view;
            self.logs.filter = filter.to_owned();
            self.logs.problems_only = problems;
            self.cfg.launcher_theme = if step == 6 { 6 } else { 0 };
            self.cfg.language = if step == 7 { 5 } else { 0 };
            lang::set(self.cfg.language);
            if frame % EACH == 0 && step == 2 {
                match self.save_report() {
                    Ok(p) => self.logs.saved = Some((Instant::now(), Ok(p))),
                    Err(e) => logbook::problem("Launcher", e),
                }
            }
        } else if std::env::var_os("YORUNE_SHOTS_UPDATE").is_some() {
            if step >= 10 {
                std::process::exit(0);
            }
            self.cfg.check_updates = false;
            self.update_shots(step);
        } else if std::env::var_os("YORUNE_SHOTS_WAIT").is_some() {
            // Nobody touches it: only pictures.
            self.cfg.welcomed = true;
            if step >= 12 {
                std::process::exit(0);
            }
        } else if std::env::var_os("YORUNE_SHOTS_INSTALL").is_some() {
            // Finds a newer launcher and gets it, as if the notice had been clicked.
            self.cfg.welcomed = true;
            if let (Some(r), None) = (self.newer.release.clone(), self.newer.progress) {
                self.newer.progress = Some(0.0);
                let wake = ctx.clone();
                self_update::install(r, self.newer.tx.clone(), move || wake.request_repaint());
            }
        } else if std::env::var_os("YORUNE_SHOTS_RUN").is_some() {
            // The real thing, on the game file named in YORUNE_GAME: a picture every so often until it is done.
            self.cfg.welcomed = true;
            if self.update.is_none() && self.mc_checked {
                self.open_tab(Tab::Builds);
                self.start_update(ctx);
            }
            if self.update.as_ref().is_some_and(|u| u.outcome.is_some() && u.began.elapsed().as_secs() > 12) {
                std::process::exit(0);
            }
        } else {
        let all = [Tab::Launch, Tab::Launch, Tab::Launch, Tab::Builds, Tab::Theme, Tab::Logs, Tab::Settings, Tab::Credits];
        if step >= all.len() * 2 {
            std::process::exit(0);
        }
        self.tab = all[step % 8];
        self.cfg.welcomed = step % 8 != 0;
        self.dll_loaded = step % 8 == 2;
        }
        self.shoot(ctx, frame, EACH, small);
    }

    fn shoot(&mut self, ctx: &egui::Context, frame: u64, each: u64, small: bool) {
        let step = (frame / each) as usize;
        if frame % each == 1 {
            let s = if small { Vec2::new(1000.0, 620.0) } else { Vec2::new(1160.0, 700.0) };
            ctx.send_viewport_cmd(egui::ViewportCommand::InnerSize(s));
        }
        if frame % each == each - 6 {
            ctx.send_viewport_cmd(egui::ViewportCommand::Screenshot(egui::UserData::new(step)));
        }
        self.keep_shots(ctx);
    }

    fn keep_shots(&self, ctx: &egui::Context) {
        let shots: Vec<_> = ctx.input(|i| {
            i.raw.events.iter().filter_map(|e| match e {
                egui::Event::Screenshot { image, user_data, .. } => Some((image.clone(), user_data.clone())),
                _ => None,
            }).collect()
        });
        for (img, ud) in shots {
            let n = ud.data.as_ref().and_then(|d| d.downcast_ref::<usize>().copied()).unwrap_or(99);
            let dir = std::env::var("YORUNE_SHOTS").unwrap_or_default();
            let _ = fs::write(format!("{dir}/{n:02}_{}x{}.rgba", img.size[0], img.size[1]), img.as_raw());
        }
        ctx.request_repaint();
    }
}
