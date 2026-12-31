//! Makes a client for the Minecraft that is installed: reads the game file, finds what moved, writes a new .dll.
//! The game file is only read, and the client it starts from is left alone.
use crate::lang::Msg;
use crate::logbook::detail;
use crate::{data_dir, win};
use std::path::{Path, PathBuf};
use std::sync::mpsc::Sender;
use std::time::Instant;
use yorune_porter::{build, find, image::Image, port};

pub enum News {
    Step(Msg),
    /// 0.0 to 1.0
    Progress(f32),
    Done(Box<Outcome>),
    Failed(Msg),
}

pub struct Outcome {
    /// "26.72"
    pub version: String,
    /// The new client; None when the current one already fits.
    pub file: Option<PathBuf>,
    pub found: usize,
    pub total: usize,
    pub moved: usize,
    /// Modules that had to be switched off, and how many chat commands.
    pub off: Vec<String>,
    pub commands: usize,
    /// What the client cannot do without and was not found: then there is no new client.
    pub blocked: Vec<String>,
    pub report: String,
}

/// Clients made by an earlier launcher are made again: it may have known less.
pub fn this_updater() -> u32 {
    yorune_porter::known::revision(&crate::self_update::version())
}

/// Where the clients made here are kept.
pub fn folder() -> Option<PathBuf> {
    data_dir::path().map(|d| d.join("Builds"))
}

/// `game`: the Minecraft to make it for.
pub fn start(client: PathBuf, game: win::Edition, tell: Sender<News>, wake: impl Fn() + Send + Sync + 'static) {
    std::thread::spawn(move || {
        let send = |news: News| {
            let _ = tell.send(news);
            wake();
        };
        let run = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| run(&client, &game, &send)));
        match run {
            Ok(Ok(outcome)) => send(News::Done(Box::new(outcome))),
            Ok(Err(why)) => send(News::Failed(why)),
            Err(_) => send(News::Failed(Msg::new("The update stopped unexpectedly"))),
        }
    });
}

fn run(client: &Path, game: &win::Edition, send: &(dyn Fn(News) + Sync)) -> Result<Outcome, Msg> {
    let no_game = || Msg::new("Could not find the Minecraft program");
    send(News::Step(Msg::new("Opening the game file")));
    let raw = std::fs::read(client).map_err(|e| Msg::raw(format!("{}: {e}", client.display())))?;
    let (body, clues) = port::detach(&raw);
    let clues = clues.ok_or_else(|| Msg::new("This build can't be updated. Use the one that came with the launcher."))?;
    let full = game.version.clone().ok_or_else(no_game)?;
    let version = build::shown_version(&full).ok_or_else(no_game)?;
    let shown = game.short().ok_or_else(no_game)?;
    let program = win::game_program(game.preview).ok_or_else(no_game)?;
    let began = Instant::now();
    let image = Image::open(&program).map_err(Msg::raw)?;
    detail("Port", format!("Read {} in {}. The client comes from {}, the game is {full}", program.display(), win::span(began.elapsed()), clues.game));
    let began = Instant::now();
    send(News::Progress(0.03));

    send(News::Step(Msg::new("Finding what moved")));
    let last = std::sync::Mutex::new((Instant::now(), 0.0f32));
    let found = find::find(&image, &clues, &|p| {
        // Several threads report; pass on what is new, not more than the screen can show.
        let mut l = last.lock().expect("no panics while held");
        if p > l.1 && (l.0.elapsed().as_millis() >= 25 || p >= 1.0) {
            *l = (Instant::now(), p);
            send(News::Progress(0.03 + 0.92 * p));
        }
    });

    let missing = found.values.iter().filter(|v| v.is_none()).count();
    detail("Port", format!("Looked for {} things in {}: {missing} not found", clues.wants.len(), win::span(began.elapsed())));
    send(News::Step(Msg::new("Building your client")));
    let total = clues.wants.len();
    let same = clues.game == full;
    let mut report = format!("Yorune update report\r\nFrom {} to {}\r\n", clues.game, game.label());
    let mut lines = |missing: &[(String, &'static str)]| {
        for (what, why) in missing {
            report.push_str(&format!("missing: {what} ({why})\r\n"));
        }
        for (want, value) in clues.wants.iter().zip(&found.values) {
            if let Some(v) = value.as_ref().filter(|v| v.value != want.old || v.weight == 0.0) {
                let how = if v.weight == 0.0 { "unchecked".to_owned() } else { format!("{} clues agree, {} against", v.agree, v.against) };
                report.push_str(&format!("{}: {:#x} -> {:#x} ({how})\r\n", want.id, want.old, v.value));
            }
        }
    };
    let mut outcome = match build::build(body, &clues, &found, version) {
        Err(build::Refused(missing)) => {
            lines(&missing);
            let blocked = missing.into_iter().map(|m| m.0).collect();
            let found = found.values.iter().flatten().count();
            Outcome { version: shown, file: None, found, total, moved: 0, off: Vec::new(), commands: 0, blocked, report: String::new() }
        }
        Ok(built) => {
            lines(&built.missing);
            let (commands, off): (Vec<String>, Vec<String>) = built.off.into_iter().partition(|m| m.starts_with("chat command"));
            let file = if same && built.missing.is_empty() && built.moved == 0 {
                None
            } else {
                Some(save(&built.client, version, game.preview)?)
            };
            Outcome { version: shown, file, found: built.found, total, moved: built.moved, off, commands: commands.len(), blocked: Vec::new(), report: String::new() }
        }
    };
    if !outcome.off.is_empty() {
        report.push_str(&format!("switched off: {}\r\n", outcome.off.join(", ")));
    }
    if let Some(d) = data_dir::path() {
        let _ = std::fs::write(d.join("update_report.txt"), &report);
    }
    outcome.report = report;
    send(News::Progress(1.0));
    Ok(outcome)
}

fn save(client: &[u8], version: (u32, u32), preview: bool) -> Result<PathBuf, Msg> {
    let failed = || Msg::new("Could not save the new client. Close Minecraft and try again.");
    let dir = folder().ok_or_else(failed)?;
    std::fs::create_dir_all(&dir).map_err(|_| failed())?;
    let file = dir.join(format!("Yorune_{}_{}{}.dll", version.0, version.1, if preview { "_Preview" } else { "" }));
    // Written beside it first, so a half written client is never left behind.
    let part = file.with_extension("part");
    std::fs::write(&part, port::made(client, this_updater())).map_err(|_| failed())?;
    std::fs::rename(&part, &file).map_err(|_| {
        let _ = std::fs::remove_file(&part);
        failed()
    })?;
    Ok(file)
}
