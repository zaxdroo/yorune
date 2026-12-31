//! Create: write your own modules, look up the offsets they can use, and see what they can do.
use super::*;
use crate::offsets::Offsets;
use crate::own::{self, Problem, Program};
use crate::own_examples::ALL as EXAMPLES;
use eframe::egui::{text::LayoutJob, FontId, TextFormat};
use std::path::Path;

/// How a module does in the running game, from own_status.txt.
#[derive(Clone, Default)]
struct Report {
    /// ok, failed, gone, taken
    how: String,
    line: usize,
    why: String,
}

struct OwnFile {
    path: PathBuf,
    text: String,
    saved: String,
    /// The last version without mistakes: that one stays in the game while you write.
    good: Option<Program>,
    name: String,
    problems: Vec<Problem>,
    changed: Option<Instant>,
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub(super) enum Side {
    Mine,
    Offsets,
    Help,
}

pub(super) struct CreatePage {
    pub side: Side,
    files: Vec<OwnFile>,
    loaded: bool,
    chosen: usize,
    offsets: Option<Result<Arc<Offsets>, String>>,
    offsets_of: Option<(PathBuf, u64)>,
    offsets_rx: Option<mpsc::Receiver<Result<Offsets, String>>>,
    /// Something changed: write the client's file again.
    dirty: bool,
    written: Vec<u8>,
    reports: HashMap<String, Report>,
    console: Vec<String>,
    last_look: Instant,
    cursor: usize,
    /// to put in at the cursor
    insert: Option<String>,
    choosing: bool,
    /// asked once whether to delete
    sure: Option<Instant>,
    search: String,
    class: String,
    offset: String,
    copied: Option<(Instant, String)>,
    help_search: String,
}

fn hue(pal: &Palette, light: [u8; 3], dark: [u8; 3]) -> Color32 {
    let c = if pal.is_dark { dark } else { light };
    Color32::from_rgb(c[0], c[1], c[2])
}

/// The code in colours: words of the language, what it can do, values, names, numbers and notes.
fn colours(text: &str, pal: &Palette, font: FontId) -> LayoutJob {
    let mut job = LayoutJob::default();
    let mut add = |s: &str, c: Color32| job.append(s, 0.0, TextFormat::simple(font.clone(), c));
    let (word, can, value, name, number) =
        (hue(pal, [0xC2, 0x3B, 0x22], [0xFF, 0x8A, 0x70]), hue(pal, [0x1F, 0x5F, 0xB5], [0x7F, 0xB8, 0xFF]), hue(pal, [0x12, 0x7A, 0x55], [0x6F, 0xD6, 0xA8]), hue(pal, [0x8A, 0x55, 0x00], [0xF2, 0xC1, 0x6B]), hue(pal, [0x7A, 0x3E, 0xA8], [0xC9, 0x9B, 0xF5]));
    let mut rest = text;
    while let Some(c) = rest.chars().next() {
        let line = rest.find('\n').unwrap_or(rest.len());
        // what stands behind "name" and "about" is not code
        let begins = text.len() == rest.len() || text.as_bytes()[text.len() - rest.len() - 1] == b'\n';
        if let Some(w) = ["name ", "about "].into_iter().find(|w| begins && rest.starts_with(w)) {
            add(w, word);
            add(&rest[w.len()..line], pal.ink);
            rest = &rest[line..];
            continue;
        }
        let (n, colour) = if c == '#' {
            (line, pal.ink_soft)
        } else if c == '"' {
            let mut open = false;
            let end = rest[1..line.max(1)].char_indices().find(|(_, c)| {
                open = if *c == '{' { true } else if *c == '}' { false } else { open };
                *c == '"' && !open
            });
            (end.map_or(line.max(1), |e| e.0 + 2), name)
        } else if c.is_ascii_digit() {
            (rest.find(|c: char| !c.is_ascii_alphanumeric() && c != '.').unwrap_or(rest.len()), number)
        } else if c.is_alphabetic() || c == '_' {
            let n = rest.find(|c: char| !c.is_alphanumeric() && c != '_' && c != '.').unwrap_or(rest.len());
            (n, match own::sort_of(&rest[..n]) { Some(0) => word, Some(1) => can, Some(_) => value, None => pal.ink })
        } else {
            (rest.find(|c: char| c == '#' || c == '"' || c.is_alphanumeric() || c == '_').unwrap_or(rest.len()).max(c.len_utf8()), pal.ink)
        };
        add(&rest[..n], colour);
        rest = &rest[n..];
    }
    if text.is_empty() {
        add("", pal.ink);
    }
    job
}

impl CreatePage {
    pub fn new() -> Self {
        let now = Instant::now();
        Self {
            side: Side::Mine, files: Vec::new(), loaded: false, chosen: 0, offsets: None, offsets_of: None, offsets_rx: None, dirty: false, written: Vec::new(), reports: HashMap::new(), console: Vec::new(),
            last_look: now - Duration::from_secs(9), cursor: 0, insert: None, choosing: false, sure: None, search: String::new(), class: String::new(), offset: "Actor.state".into(), copied: None, help_search: String::new(),
        }
    }

    pub fn count(&self) -> usize {
        self.files.iter().filter(|f| f.good.is_some()).count()
    }
    pub fn touch(&mut self) {
        self.dirty = true;
    }

    fn folder() -> Option<PathBuf> {
        Some(crate::data_dir::path()?.join("MyModules"))
    }

    fn load(&mut self) {
        self.loaded = true;
        let Some(files) = Self::folder().and_then(|d| fs::read_dir(d).ok()) else { return };
        let mut paths: Vec<PathBuf> = files.flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e.eq_ignore_ascii_case("txt"))).collect();
        paths.sort();
        for path in paths {
            if let Ok(text) = fs::read_to_string(&path) {
                let text = text.replace("\r\n", "\n");
                self.files.push(OwnFile { path, saved: text.clone(), text, good: None, name: String::new(), problems: Vec::new(), changed: Some(Instant::now()) });
            }
        }
        self.dirty = true;
    }

    /// Checks all files again. `taken`: the names of the client's own modules.
    fn check(&mut self, taken: &[String]) {
        let Some(offsets) = self.offsets.as_ref().map(|o| o.clone().unwrap_or_default()) else { return };
        let mut names: Vec<String> = Vec::new();
        for f in &mut self.files {
            let (p, mut problems) = own::translate(&f.text, &offsets);
            if !p.name.is_empty() {
                let line = f.text.lines().position(|l| l.trim_start().starts_with("name")).map_or(1, |l| l + 1);
                if taken.iter().any(|t| t.eq_ignore_ascii_case(&p.name)) {
                    problems.push(Problem { line, text: format!("The client has a module \"{}\" already, take another name", p.name) });
                } else if names.iter().any(|n| n.eq_ignore_ascii_case(&p.name)) {
                    problems.push(Problem { line, text: format!("Another one of your modules is called \"{}\"", p.name) });
                }
                names.push(p.name.clone());
                f.name = p.name.clone();
            }
            if problems.is_empty() {
                f.good = Some(p);
            }
            f.problems = problems;
        }
        self.dirty = true;
    }

    fn save(f: &mut OwnFile) {
        if f.text == f.saved {
            return;
        }
        if let Some(d) = f.path.parent() {
            let _ = fs::create_dir_all(d);
        }
        match fs::write(&f.path, f.text.replace('\n', "\r\n")) {
            Ok(()) => f.saved = f.text.clone(),
            Err(e) => logbook::problem("Create", format!("Could not save {}: {e}", f.path.display())),
        }
        // the file is called like the module
        if f.problems.is_empty() && !f.name.is_empty() {
            let to = f.path.with_file_name(format!("{}.txt", f.name));
            if to != f.path && !to.exists() && fs::rename(&f.path, &to).is_ok() {
                f.path = to;
            }
        }
    }

    fn add(&mut self, text: &str) {
        let Some(dir) = Self::folder() else { return };
        // HighJump, HighJump2, HighJump3
        let first = text.lines().find_map(|l| l.trim().strip_prefix("name ")).unwrap_or("MyModule").trim().to_owned();
        let used = |n: &str| self.files.iter().any(|f| f.name.eq_ignore_ascii_case(n)) || dir.join(format!("{n}.txt")).exists();
        let name = if used(&first) { (2..).map(|i| format!("{}{i}", first.chars().take(13).collect::<String>())).find(|n| !used(n)).unwrap_or(first.clone()) } else { first.clone() };
        let text = text.replacen(&format!("name {first}"), &format!("name {name}"), 1);
        self.files.push(OwnFile { path: dir.join(format!("{name}.txt")), saved: String::new(), text, good: None, name, problems: Vec::new(), changed: Some(Instant::now() - Duration::from_secs(1)) });
        self.chosen = self.files.len() - 1;
        self.choosing = false;
        self.sure = None;
    }

    /// Into a folder beside the others, where it can be found again.
    fn delete(&mut self, i: usize) {
        let f = self.files.remove(i);
        if let Some(gone) = f.path.parent().map(|d| d.join("Deleted")) {
            let _ = fs::create_dir_all(&gone);
            let _ = fs::write(gone.join(f.path.file_name().unwrap_or_default()), f.text.replace('\n', "\r\n"));
            let _ = fs::remove_file(&f.path);
        }
        logbook::info("Create", format!("Moved your module {} to MyModules\\Deleted", f.name));
        self.chosen = self.chosen.min(self.files.len().saturating_sub(1));
        self.dirty = true;
    }

    /// Writes what the client reads. Only when it is different from before.
    pub fn write(&mut self, on: bool) {
        self.dirty = false;
        let Some(Ok(offsets)) = &self.offsets else { return };
        let Some(to) = crate::data_dir::path().map(|d| d.join("own_modules.bin")) else { return };
        let all: Vec<Program> = if on { self.files.iter().filter_map(|f| f.good.clone()).take(own::MOST).collect() } else { Vec::new() };
        let same = own::pack(&all, offsets.client, 0);
        if same == self.written || all.is_empty() && self.written.is_empty() && !to.exists() {
            return;
        }
        let stamp = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(1, |d| d.as_millis() as u32 | 1);
        // whole or not at all: the game may read it at any moment
        let part = to.with_extension("new");
        match fs::write(&part, own::pack(&all, offsets.client, stamp)).and_then(|()| fs::rename(&part, &to)) {
            Ok(()) => {
                logbook::detail("Create", format!("{} own modules are ready for the client: {}", all.len(), all.iter().map(|p| p.name.as_str()).collect::<Vec<_>>().join(", ")));
                self.written = same;
            }
            Err(e) => logbook::problem("Create", format!("Could not write your modules for the client: {e}")),
        }
    }

    fn read_status(&mut self) {
        let Some(text) = crate::data_dir::path().and_then(|d| fs::read(d.join("own_status.txt")).ok()).map(|b| String::from_utf8_lossy(&b).into_owned()) else { return };
        let (head, said) = text.split_once("--\n").unwrap_or((&text, ""));
        self.reports = head
            .lines()
            .skip(1)
            .filter_map(|l| {
                let mut p = l.split('\t');
                Some((p.next()?.to_owned(), Report { how: p.next()?.to_owned(), line: p.next()?.parse().unwrap_or(0), why: p.next().unwrap_or("").to_owned() }))
            })
            .collect();
        self.console = said.lines().map(str::to_owned).collect();
    }

    #[cfg(feature = "shots")]
    pub fn show_for_pictures(&mut self, step: usize) {
        self.side = [Side::Mine, Side::Mine, Side::Offsets, Side::Help][step.min(3)];
        self.choosing = step == 1;
        if self.files.is_empty() {
            for i in [1, 3, 7, 2] {
                self.add(EXAMPLES[i].text);
            }
            let broken = self.files[3].text.replace("player.health * 5", "player.helth * 5");
            self.files[3].text = broken;
            self.files[3].changed = Some(Instant::now());
        }
        self.chosen = if step == 0 { 3 } else { 0 };
        self.reports.insert("PowerJump".into(), Report { how: "ok".into(), ..Default::default() });
        self.console = vec!["MyOffsets: eyes at 65.62, hurt 0, state at 0x1D2A9F3C480".into(), "MyOffsets: eyes at 66.04, hurt 0, state at 0x1D2A9F3C480".into()];
    }
}

impl LauncherApp {
    /// Keeps your modules checked, saved, and ready for the client, whichever page is open.
    pub(super) fn tick_create(&mut self, ctx: &egui::Context) {
        let build = self.selected_build().map(|b| (b.path.clone(), b.modified_epoch));
        let c = &mut self.create;
        if !c.loaded && (self.tab == Tab::Create || self.opened.elapsed() > Duration::from_millis(600)) {
            c.load();
        }
        // the offsets of the chosen client, read on the side
        if c.offsets_of != build && c.loaded && c.offsets_rx.is_none() {
            c.offsets_of = build.clone();
            match build {
                Some((path, _)) => {
                    let others: Vec<PathBuf> = self.builds.iter().filter(|b| b.has_clues).map(|b| b.path.clone()).collect();
                    let (tx, rx) = mpsc::channel();
                    let wake = ctx.clone();
                    thread::spawn(move || {
                        let _ = tx.send(Offsets::read(&path, &others));
                        wake.request_repaint();
                    });
                    c.offsets_rx = Some(rx);
                }
                None => c.offsets = Some(Err("No client is chosen".into())),
            }
        }
        let taken = || self.modules_page.modules.as_ref().map_or(Vec::new(), |m| m.list.iter().filter(|x| !x.own).map(|x| x.name.clone()).collect::<Vec<_>>());
        if let Some(r) = c.offsets_rx.as_ref().and_then(|rx| rx.try_recv().ok()) {
            c.offsets_rx = None;
            if let Err(e) = &r {
                logbook::warn("Create", format!("No offsets for the chosen client: {e}"));
            }
            c.offsets = Some(r.map(Arc::new));
            c.written.clear();
            c.check(&taken());
        }
        // a moment after the last letter
        if c.offsets.is_some() && c.files.iter().any(|f| f.changed.is_some_and(|t| t.elapsed() > Duration::from_millis(450))) {
            c.check(&taken());
            for f in &mut c.files {
                f.changed = None;
                CreatePage::save(f);
            }
        } else if c.files.iter().any(|f| f.changed.is_some()) {
            ctx.request_repaint_after(Duration::from_millis(200));
        }
        if c.dirty && c.offsets.is_some() {
            c.write(self.cfg.own_modules);
            if let Some(m) = &mut self.modules_page.modules {
                let all: Vec<&Program> = if self.cfg.own_modules { c.files.iter().filter_map(|f| f.good.as_ref()).collect() } else { Vec::new() };
                m.set_own(all.into_iter());
            }
        }
        if self.tab == Tab::Create && c.last_look.elapsed() > Duration::from_millis(700) && self.games.iter().any(|g| g.loaded) {
            c.last_look = Instant::now();
            c.read_status();
        }
    }

    pub(super) fn render_create_tab(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let head = ui.max_rect();
        heading(ui, pal, "Create");
        let mut top = ui.new_child(UiBuilder::new().max_rect(Rect::from_min_size(head.min, Vec2::new(head.width(), 38.0))).layout(egui::Layout::right_to_left(egui::Align::Center)));
        let mut v = match self.create.side { Side::Mine => 0, Side::Offsets => 1, Side::Help => 2 };
        if segmented(&mut top, pal, 360.0, &["My modules", "Offsets", "How it works"], &mut v) {
            self.create.side = [Side::Mine, Side::Offsets, Side::Help][v];
        }
        ui.add_space(8.0);
        match self.create.side {
            Side::Mine => self.render_mine(ui, pal),
            Side::Offsets => self.render_offsets(ui, pal),
            Side::Help => self.render_help(ui, pal),
        }
    }

    // ---- my modules -----------------------------------------------------------------------------------------------------

    fn render_mine(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let in_game = self.games.iter().any(|g| g.loaded);
        let on = self.cfg.own_modules;
        let c = &mut self.create;
        // ---- one chip for each
        ui.horizontal_wrapped(|ui| {
            ui.spacing_mut().item_spacing = Vec2::new(6.0, 6.0);
            let mut open = None;
            for (i, f) in c.files.iter().enumerate() {
                let name = if f.name.is_empty() { f.path.file_stem().map_or(String::new(), |s| s.to_string_lossy().into_owned()) } else { f.name.clone() };
                let word = if f.problems.is_empty() { name } else { format!("{name}  !") };
                if theme::chip(ui, pal, &word, c.chosen == i && !c.choosing).clicked() {
                    open = Some(i);
                }
            }
            if let Some(i) = open {
                c.chosen = i;
                c.choosing = false;
                c.sure = None;
            }
            if theme::chip(ui, pal, &format!("+ {}", t("New")), c.choosing).clicked() {
                c.choosing = !c.choosing;
            }
        });
        ui.add_space(8.0);
        if c.choosing || c.files.is_empty() {
            self.render_new(ui, pal);
            return;
        }
        let help = self.cfg.editor_help;
        let c = &mut self.create;
        let area = ui.available_rect_before_wrap();
        let side = if help { 226.0 } else { 0.0 };
        let left = Rect::from_min_max(area.min, Pos2::new(area.right() - if help { side + 12.0 } else { 0.0 }, area.bottom()));
        let low = 118.0;
        let edit = Rect::from_min_max(left.min, Pos2::new(left.right(), left.bottom() - low - 10.0));
        let below = Rect::from_min_max(Pos2::new(left.left(), left.bottom() - low), left.max);

        // ---- the editor
        card(ui.painter(), pal, edit, pal.paper_light);
        let size = [12.0, 13.5, 16.0][usize::from(self.cfg.editor_size.min(2))];
        let i = c.chosen.min(c.files.len() - 1);
        c.chosen = i;
        let bad: Vec<usize> = c.files[i].problems.iter().map(|p| p.line).collect();
        let failed = c.reports.get(&c.files[i].name).filter(|r| in_game && r.how == "failed").map(|r| r.line);
        let id = egui::Id::new(("own editor", &c.files[i].path));
        if let Some(what) = c.insert.take() {
            // at the cursor; a whole line gets its own
            let text = &mut c.files[i].text;
            let at = text.char_indices().nth(c.cursor).map_or(text.len(), |x| x.0);
            text.insert_str(at, &what);
            c.cursor += what.chars().count();
            c.files[i].changed = Some(Instant::now());
            let mut state = egui::TextEdit::load_state(ui.ctx(), id).unwrap_or_default();
            state.cursor.set_char_range(Some(egui::text::CCursorRange::one(egui::text::CCursor::new(c.cursor))));
            state.store(ui.ctx(), id);
            ui.ctx().memory_mut(|m| m.request_focus(id));
        }
        let mut inner = ui.new_child(UiBuilder::new().max_rect(edit.shrink(5.0)));
        inner.set_clip_rect(edit.shrink(3.0));
        let gutter = size * 2.4;
        ScrollArea::both().id_salt(("own scroll", i)).auto_shrink([false, false]).show(&mut inner, |ui| {
            let room = ui.available_size();
            ui.horizontal_top(|ui| {
                ui.add_space(gutter);
                let mut lay = |ui: &egui::Ui, text: &str, _wrap: f32| {
                    let mut job = colours(text, pal, mono(size));
                    job.wrap.max_width = f32::INFINITY;
                    ui.fonts(|f| f.layout_job(job))
                };
                let f = &mut c.files[i];
                let out = egui::TextEdit::multiline(&mut f.text)
                    .id(id)
                    .code_editor()
                    .frame(false)
                    .desired_width((room.x - gutter - 10.0).max(200.0))
                    .min_size(Vec2::new(0.0, room.y - 6.0))
                    .margin(egui::Margin::symmetric(6, 4))
                    .layouter(&mut lay)
                    .show(ui);
                if out.response.changed() {
                    f.changed = Some(Instant::now());
                }
                if let Some(r) = out.cursor_range {
                    c.cursor = r.primary.ccursor.index;
                }
                // ---- numbers of the lines, and a mark where something is wrong
                let p = ui.painter();
                for (n, row) in out.galley.rows.iter().enumerate() {
                    let y = out.galley_pos.y + row.rect.center().y;
                    let wrong = bad.contains(&(n + 1)) || failed == Some(n + 1);
                    if wrong {
                        let r = Rect::from_min_max(Pos2::new(edit.left() + 3.0, out.galley_pos.y + row.rect.top()), Pos2::new(edit.right() - 3.0, out.galley_pos.y + row.rect.bottom()));
                        p.rect_filled(r, CornerRadius::same(3), pal.status_err.gamma_multiply(0.14));
                    }
                    p.text(Pos2::new(out.galley_pos.x - 12.0, y), Align2::RIGHT_CENTER, n + 1, mono(size * 0.82), if wrong { pal.status_err } else { pal.ink_soft });
                }
            });
        });

        // ---- how it is, and what it says
        card(ui.painter(), pal, below, pal.paper_deep);
        let mut inner = ui.new_child(UiBuilder::new().max_rect(below.shrink2(Vec2::new(14.0, 9.0))));
        let ui2 = &mut inner;
        let f = &c.files[i];
        let report = c.reports.get(&f.name).cloned().filter(|_| in_game);
        let (word, colour) = if f.changed.is_some() || c.offsets.is_none() {
            (t("Checking...").to_owned(), pal.ink_soft)
        } else if !f.problems.is_empty() {
            (if f.problems.len() == 1 { t("1 thing to fix").to_owned() } else { tf("{} things to fix", &[&f.problems.len()]) }, pal.status_err)
        } else if !on {
            (t("Fine, but own modules are switched off in Settings").to_owned(), pal.status_warn)
        } else {
            match report.as_ref().map(|r| r.how.as_str()) {
                Some("ok") => (t("Running in your game").to_owned(), pal.status_ok),
                Some("failed") => (tf("Stopped in line {}", &[&report.as_ref().map_or(0, |r| r.line)]), pal.status_err),
                _ if in_game => (t("Fine. It shows up when you load the client again").to_owned(), pal.status_warn),
                _ => (t("Fine. It is in the menu the next time you play").to_owned(), pal.status_ok),
            }
        };
        let mut again = None;
        ui2.horizontal(|ui| {
            ui.label(RichText::new(word).font(black(14.0)).color(colour));
            if let Some(p) = f.good.as_ref().filter(|_| f.problems.is_empty()) {
                ui.label(RichText::new(format!("{}   {}", p.events().collect::<Vec<_>>().join(", "), win::size(p.size() as u64))).font(body(12.5)).color(pal.ink_soft));
            }
            ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                let asking = c.sure.is_some_and(|t| t.elapsed() < Duration::from_secs(4));
                if link(ui, pal, if asking { "Really delete it?" } else { "Delete" }).clicked() {
                    if asking {
                        again = Some(true);
                    } else {
                        c.sure = Some(Instant::now());
                    }
                }
                ui.add_space(8.0);
                if link(ui, pal, "Copy it all").clicked() {
                    ui.ctx().copy_text(f.text.clone());
                    c.copied = Some((Instant::now(), String::new()));
                }
                if c.copied.as_ref().is_some_and(|x| x.1.is_empty() && x.0.elapsed() < Duration::from_secs(2)) {
                    ui.label(RichText::new(t("Copied")).font(bold(12.5)).color(pal.status_ok));
                }
            });
        });
        let mut jump = None;
        ScrollArea::vertical().id_salt(("own says", i)).auto_shrink([false, false]).stick_to_bottom(f.problems.is_empty()).show(ui2, |ui| {
            ui.spacing_mut().item_spacing.y = 2.0;
            for p in &f.problems {
                let r = ui.add(Label::new(RichText::new(format!("{}  {}", tf("Line {}:", &[&p.line]), p.text)).font(body(13.5)).color(pal.ink)).wrap().sense(Sense::click())).on_hover_cursor(egui::CursorIcon::PointingHand);
                if r.clicked() {
                    jump = Some(p.line);
                }
            }
            if let Some(r) = report.filter(|r| f.problems.is_empty() && !r.why.is_empty()) {
                ui.label(RichText::new(&r.why).font(body(13.5)).color(pal.status_err));
            }
            if f.problems.is_empty() {
                for l in c.console.iter().rev().take(60).rev() {
                    ui.label(RichText::new(l).font(mono(12.0)).color(pal.ink_soft));
                }
                if c.console.is_empty() {
                    ui.label(RichText::new(t("What print writes shows up here while you play.")).font(body(13.0)).color(pal.ink_soft));
                }
            }
        });
        if let Some(line) = jump {
            let at = f.text.split('\n').take(line - 1).map(|l| l.chars().count() + 1).sum::<usize>();
            let mut state = egui::TextEdit::load_state(ui.ctx(), id).unwrap_or_default();
            state.cursor.set_char_range(Some(egui::text::CCursorRange::one(egui::text::CCursor::new(at))));
            state.store(ui.ctx(), id);
            ui.ctx().memory_mut(|m| m.request_focus(id));
        }
        if again == Some(true) {
            c.delete(i);
            return;
        }

        // ---- what can be put in
        if help {
            let r = Rect::from_min_max(Pos2::new(area.right() - side, area.top()), area.max);
            card(ui.painter(), pal, r, pal.paper_light);
            let mut inner = ui.new_child(UiBuilder::new().max_rect(r.shrink2(Vec2::new(12.0, 10.0))).id_salt("own help"));
            let ui = &mut inner;
            ui.add(egui::TextEdit::singleline(&mut c.help_search).hint_text(t("Search...")).font(body(13.0)).margin(egui::Margin::symmetric(9, 5)).desired_width(f32::INFINITY));
            ui.add_space(4.0);
            let needle = c.help_search.trim().to_lowercase();
            ScrollArea::vertical().id_salt("own help list").auto_shrink([false, false]).show(ui, |ui| {
                ui.spacing_mut().item_spacing.y = 3.0;
                let mut group = |ui: &mut egui::Ui, title: &str, all: Vec<(String, String, String)>| {
                    let all: Vec<_> = all.into_iter().filter(|(n, h, a)| needle.is_empty() || [n, h, a].iter().any(|s| s.to_lowercase().contains(&needle))).collect();
                    if all.is_empty() {
                        return;
                    }
                    section_label(ui, pal, title);
                    for (name, put, about) in all {
                        let (r, resp) = ui.allocate_exact_size(Vec2::new(ui.available_width() - 8.0, 21.0), Sense::click());
                        let resp = resp.on_hover_cursor(egui::CursorIcon::PointingHand).on_hover_text(about);
                        if resp.hovered() {
                            ui.painter().rect_filled(r, pal.cr(6.0), pal.paper_deep);
                        }
                        ui.painter().text(r.left_center() + Vec2::new(6.0, 0.0), Align2::LEFT_CENTER, &name, mono(12.5), pal.ink);
                        if resp.clicked() {
                            c.insert = Some(put);
                        }
                    }
                    ui.add_space(6.0);
                };
                group(ui, "VALUES", own::fields().into_iter().map(|h| (h.name.to_owned(), h.name.to_owned(), if h.how.is_empty() { h.about.to_owned() } else { format!("{} ({})", h.about, h.how) })).collect());
                group(ui, "WHAT IT CAN DO", own::functions().into_iter().map(|h| (h.name.to_owned(), h.how.split(" == ").next().unwrap_or(h.how).to_owned(), format!("{}\n{}", h.how, h.about))).collect());
                if let Some(Ok(o)) = &c.offsets {
                    group(ui, "OFFSETS", o.list.iter().filter(|e| e.sure && (!needle.is_empty() || e.class() == "Actor" || e.class() == "Player")).map(|e| (e.name.clone(), format!("offset(\"{}\")", e.name), format!("{}  {}", e.shown(), e.about))).collect());
                }
            });
        }
    }

    /// Something to begin with.
    fn render_new(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let ctx = ui.ctx().clone();
        label(ui, pal, "Begin with one of these. Each one works as it is.");
        ui.add_space(8.0);
        let mut take = None;
        let full_up = self.create.files.len() >= own::MOST;
        ScrollArea::vertical().id_salt("own new").auto_shrink([false, false]).show(ui, |ui| {
            let full = ui.available_width() - 10.0;
            let gap = 12.0;
            let columns = (full / 250.0).floor().clamp(2.0, 4.0);
            let w = (full - gap * (columns - 1.0)) / columns;
            for line in EXAMPLES.chunks(columns as usize) {
                let (r, _) = ui.allocate_exact_size(Vec2::new(full, 84.0), Sense::hover());
                for (i, e) in line.iter().enumerate() {
                    let tile = Rect::from_min_size(r.min + Vec2::new(i as f32 * (w + gap), 0.0), Vec2::new(w, 78.0));
                    let resp = ui.interact(tile, ui.id().with(e.name), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
                    let hot = ctx.animate_bool_with_time(resp.id, resp.hovered(), 0.12);
                    let p = ui.painter();
                    p.rect_filled(tile.translate(Vec2::new(0.0, 3.0)), pal.cr(14.0), pal.ink);
                    let face = tile.translate(Vec2::new(0.0, -hot * 2.0));
                    p.rect(face, pal.cr(14.0), if i == 0 && e.name == "Empty" { pal.accent.lerp_to_gamma(pal.accent_light, hot) } else { pal.paper_light }, Stroke::new(pal.line, pal.ink), StrokeKind::Inside);
                    let ink = if e.name == "Empty" { pal.accent_fg } else { pal.ink };
                    p.text(face.min + Vec2::new(16.0, 17.0), Align2::LEFT_TOP, t(e.name), theme::fit(p, t(e.name), black(17.0), w - 30.0), ink);
                    p.text(face.min + Vec2::new(16.0, 45.0), Align2::LEFT_TOP, t(e.about), theme::fit(p, t(e.about), body(13.0), w - 30.0), if e.name == "Empty" { pal.accent_fg } else { pal.ink_soft });
                    if resp.clicked() && !full_up {
                        take = Some(e.text);
                    }
                }
                ui.add_space(8.0);
            }
            ui.add_space(4.0);
            ui.horizontal(|ui| {
                if button(ui, pal, "Take a file someone gave you", !full_up).clicked() {
                    if let Some(text) = rfd::FileDialog::new().add_filter("Yorune module", &["txt"]).pick_file().and_then(|p| fs::read_to_string(p).ok()).filter(|t| t.len() < 60_000) {
                        self.create.add(&text.replace("\r\n", "\n"));
                    }
                }
                if button(ui, pal, "Open the folder", true).clicked() {
                    if let Some(d) = CreatePage::folder() {
                        let _ = fs::create_dir_all(&d);
                        win::open_path(&d);
                    }
                }
            });
            if full_up {
                ui.add_space(6.0);
                ui.label(RichText::new(tf("{} modules are the most. Delete one first.", &[&own::MOST])).font(bold(13.5)).color(pal.status_warn));
            }
            ui.add_space(6.0);
            ui.add(Label::new(RichText::new(t("A module can read and change the game's memory, but not your files or the internet. Read what someone else wrote before you use it.")).font(body(13.0)).color(pal.ink_soft)).wrap());
        });
        if let Some(text) = take {
            self.create.add(text);
        }
    }

    // ---- offsets ----------------------------------------------------------------------------------------------------------

    fn render_offsets(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let c = &mut self.create;
        let o = match &c.offsets {
            Some(Ok(o)) => o.clone(),
            other => {
                label(ui, pal, if other.is_none() { "Loading..." } else { "The chosen client has no list of offsets" });
                if let Some(Err(e)) = other {
                    ui.label(RichText::new(e).font(body(13.0)).color(pal.ink_soft));
                }
                return;
            }
        };
        ui.horizontal(|ui| {
            ui.add(egui::TextEdit::singleline(&mut c.search).hint_text(t("Name, number, meaning or module...")).font(body(14.0)).margin(egui::Margin::symmetric(12, 7)).desired_width(270.0));
            ui.add_space(6.0);
            let name = self.cfg.selected_dll.as_deref().map(Path::new).and_then(Path::file_name).map_or(String::new(), |n| n.to_string_lossy().into_owned());
            ui.add(Label::new(RichText::new(format!("{}   {}   {}", tf("{} values", &[&o.list.len()]), tf("Minecraft {}", &[&win::Edition { preview: false, version: Some(o.game.clone()) }.short().unwrap_or_default()]), name)).font(bold(13.0)).color(pal.ink_soft)).truncate());
        });
        ui.add_space(6.0);
        // ---- what they belong to
        let mut classes: Vec<(&str, usize)> = Vec::new();
        for e in &o.list {
            match classes.iter_mut().find(|x| x.0 == e.class()) {
                Some(x) => x.1 += 1,
                None => classes.push((e.class(), 1)),
            }
        }
        classes.sort_by_key(|x| std::cmp::Reverse(x.1));
        let first = ["Actor", "Player", "GameMode", "ClientInstance", "Level", "key", "game"];
        ui.horizontal_wrapped(|ui| {
            ui.spacing_mut().item_spacing = Vec2::new(5.0, 5.0);
            if theme::chip(ui, pal, t("All"), c.class.is_empty()).clicked() {
                c.class.clear();
            }
            for name in first.iter().copied().chain(classes.iter().map(|x| x.0).filter(|n| !first.contains(n)).take(5)) {
                if theme::chip(ui, pal, name, c.class == name).clicked() {
                    c.class = if c.class == name { String::new() } else { name.to_owned() };
                }
            }
        });
        ui.add_space(6.0);
        let needle = c.search.trim().to_lowercase();
        let hex = needle.trim_start_matches("+").trim_start_matches("0x");
        let number = u32::from_str_radix(hex, 16).ok().filter(|_| hex.len() >= 2);
        let shown: Vec<&crate::offsets::Entry> = o
            .list
            .iter()
            .filter(|e| c.class.is_empty() || e.class() == c.class)
            .filter(|e| needle.is_empty() || e.name.to_lowercase().contains(&needle) || e.about.to_lowercase().contains(&needle) || number == Some(e.value) || e.modules.iter().any(|m| m.to_lowercase() == needle))
            .collect();
        if !shown.iter().any(|e| e.name == c.offset) {
            if let Some(e) = shown.first() {
                c.offset = e.name.clone();
            }
        }
        let area = ui.available_rect_before_wrap();
        let wide = (area.width() * 0.42).clamp(290.0, 480.0);
        let left = Rect::from_min_max(area.min, Pos2::new(area.right() - wide - 14.0, area.bottom()));
        let right = Rect::from_min_max(Pos2::new(left.right() + 14.0, area.top()), area.max);
        let mut list = ui.new_child(UiBuilder::new().max_rect(left));
        if shown.is_empty() {
            label(&mut list, pal, "Nothing like that");
        }
        const H: f32 = 30.0;
        ScrollArea::vertical().id_salt(("offsets", &c.class)).auto_shrink([false, false]).show_rows(&mut list, H, shown.len(), |ui, rows| {
            ui.spacing_mut().item_spacing.y = 0.0;
            for e in &shown[rows] {
                let (r, resp) = ui.allocate_exact_size(Vec2::new(ui.available_width() - 10.0, H + 3.0), Sense::click());
                let mine = e.name == c.offset;
                let r = r.shrink2(Vec2::new(0.0, 1.5));
                let p = ui.painter();
                if mine {
                    p.rect_filled(r, pal.cr(8.0), pal.ink);
                } else if resp.hovered() {
                    p.rect_filled(r, pal.cr(8.0), pal.paper_deep);
                }
                let (ink, soft) = if mine { (pal.paper, pal.paper) } else { (pal.ink, pal.ink_soft) };
                let value = p.text(Pos2::new(r.right() - 10.0, r.center().y), Align2::RIGHT_CENTER, e.shown(), mono(13.0), if mine { pal.paper } else { hue(pal, [0x7A, 0x3E, 0xA8], [0xC9, 0x9B, 0xF5]) });
                let kind = p.text(Pos2::new(value.left() - 12.0, r.center().y), Align2::RIGHT_CENTER, t(&e.kind), body(12.0), soft);
                p.text(Pos2::new(r.left() + 10.0, r.center().y), Align2::LEFT_CENTER, &e.name, theme::fit(p, &e.name, bold(13.5), kind.left() - r.left() - 22.0), ink);
                if resp.on_hover_cursor(egui::CursorIcon::PointingHand).clicked() {
                    c.offset = e.name.clone();
                }
            }
        });

        // ---- the chosen one
        card(ui.painter(), pal, right, pal.paper_light);
        let Some(e) = shown.iter().find(|e| e.name == c.offset) else { return };
        let mut inner = ui.new_child(UiBuilder::new().max_rect(right.shrink2(Vec2::new(18.0, 14.0))).id_salt("offset"));
        let ui = &mut inner;
        let mut copy = None;
        let mut use_it = None;
        ScrollArea::vertical().id_salt(("offset", &e.name)).auto_shrink([false, false]).show(ui, |ui| {
            ui.spacing_mut().item_spacing.y = 5.0;
            ui.add(Label::new(RichText::new(&e.name).font(black(20.0)).color(pal.ink)).wrap());
            ui.horizontal_wrapped(|ui| {
                ui.spacing_mut().item_spacing = Vec2::new(6.0, 4.0);
                pill(ui, pal, &e.shown(), pal.accent, pal.accent_fg);
                pill(ui, pal, &e.kind, pal.paper, pal.ink);
                if !e.sure {
                    pill(ui, pal, "Not certain", pal.paper, pal.status_warn);
                }
                if e.core {
                    pill(ui, pal, "Everything needs it", pal.paper, pal.ink);
                }
            });
            ui.add_space(2.0);
            ui.add(Label::new(RichText::new(&e.about).font(body(14.5)).color(pal.ink)).wrap());
            ui.add_space(6.0);
            ui.horizontal_wrapped(|ui| {
                ui.spacing_mut().item_spacing = Vec2::new(6.0, 6.0);
                if button(ui, pal, "Copy the number", true).clicked() {
                    copy = Some(format!("0x{:X}", e.value));
                }
                if button(ui, pal, "Copy the name", true).clicked() {
                    copy = Some(e.name.clone());
                }
                if accent_button(ui, pal, "Use in my module", !c.files.is_empty()).clicked() {
                    use_it = Some(e.example().map_or_else(|| format!("offset(\"{}\")", e.name), |x| format!("{x}\n")));
                }
            });
            if let Some((_, what)) = c.copied.as_ref().filter(|x| !x.1.is_empty() && x.0.elapsed() < Duration::from_secs(2)) {
                ui.label(RichText::new(tf("Copied {}", &[what])).font(bold(12.5)).color(pal.status_ok));
            }
            if let Some(x) = e.example() {
                ui.add_space(6.0);
                section_label(ui, pal, "IN YOUR MODULE");
                let mut job = colours(&x, pal, mono(12.5));
                job.wrap.max_width = ui.available_width() - 24.0;
                let g = ui.fonts(|f| f.layout_job(job));
                let (r, _) = ui.allocate_exact_size(Vec2::new(ui.available_width() - 4.0, g.size().y + 16.0), Sense::hover());
                ui.painter().rect_filled(r, pal.cr(8.0), pal.paper_deep);
                ui.painter().galley(r.min + Vec2::new(10.0, 8.0), g, pal.ink);
            }
            ui.add_space(6.0);
            section_label(ui, pal, "USED BY");
            let who = if e.core { t("The client itself, and with it every module").to_owned() } else if e.modules.is_empty() { t("The client itself").to_owned() } else { e.modules.join(", ") };
            ui.add(Label::new(RichText::new(who).font(body(13.5)).color(pal.ink)).wrap());
        });
        if let Some(s) = copy {
            ui.ctx().copy_text(s.clone());
            c.copied = Some((Instant::now(), s));
        }
        if let Some(s) = use_it {
            c.insert = Some(s);
            c.side = Side::Mine;
            c.choosing = false;
        }
    }

    // ---- help --------------------------------------------------------------------------------------------------------------

    fn render_help(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        ScrollArea::vertical().id_salt("own guide").auto_shrink([false, false]).show(ui, |ui| {
            let w = (ui.available_width() - 14.0).min(1000.0);
            ui.set_max_width(w);
            ui.spacing_mut().item_spacing.y = 5.0;
            let say = |ui: &mut egui::Ui, s: &str| {
                ui.add(Label::new(RichText::new(t(s)).font(body(14.5)).color(pal.ink)).wrap());
            };
            let code = |ui: &mut egui::Ui, s: &str| {
                let g = ui.fonts(|f| f.layout_job(colours(s, pal, mono(13.0))));
                let (r, _) = ui.allocate_exact_size(Vec2::new(w, g.size().y + 20.0), Sense::hover());
                ui.painter().rect(r, pal.cr(10.0), pal.paper_light, Stroke::new(1.4_f32, pal.ink), StrokeKind::Inside);
                ui.painter().galley(r.min + Vec2::new(14.0, 10.0), g, pal.ink);
                ui.add_space(6.0);
            };
            let title = |ui: &mut egui::Ui, s: &str| {
                ui.add_space(6.0);
                ui.label(RichText::new(t(s)).font(black(18.0)).color(pal.ink));
            };
            title(ui, "A module in one minute");
            say(ui, "First its name and its settings, then what happens when. This one jumps higher:");
            code(ui, EXAMPLES[1].text.trim_end());
            say(ui, "It is saved and checked while you write. When it is fine, it shows up in the game's menu like every other module: switch it on, give it a key, change its settings.");
            title(ui, "When things happen");
            for (e, about) in [("tick", "20 times a second. Most things belong here."), ("draw", "For every picture on the screen: text and box."), ("move", "Before the game reads your movement keys, so you can change them."), ("attack", "When you hit someone. target is who."), ("start", "Once, when it is switched on."), ("stop", "Once, when it is switched off.")] {
                ui.horizontal(|ui| {
                    ui.label(RichText::new(format!("when {e}")).font(mono(13.5)).color(hue(pal, [0xC2, 0x3B, 0x22], [0xFF, 0x8A, 0x70])));
                    ui.add(Label::new(RichText::new(t(about)).font(body(14.0)).color(pal.ink)).wrap());
                });
            }
            title(ui, "Choices and loops");
            code(ui, "if player.health < 6 and not menu\n  say \"Careful, {player.health} left\"\nelse if player.water\n  jump()\nelse\n  stop            # nothing more this time\nend\n\nrepeat 3\n  y += 1\nend");
            say(ui, "A value you name yourself, like y, keeps its number until the module is switched off.");
            title(ui, "Settings");
            code(ui, "number Power 0.6 from 0.1 to 2 \"How high\"\nswitch OnlyGround on \"On the ground\"");
            title(ui, "Memory and offsets");
            say(ui, "An offset says how far into something a value is. Always write offset(\"name\") instead of the number: then your module still works when the client is made for a new version of Minecraft.");
            code(ui, "state = pointer(player.address + offset(\"Actor.state\"))\nheight = float(state + 0x4)");
            say(ui, "A wrong address stops your module and says in which line. It does not crash the game. Writing wrong numbers to right addresses can, so try new things in a test world.");
            for (name, all) in [("Everything it can do", own::functions()), ("Every value", own::fields())] {
                title(ui, name);
                for h in all {
                    ui.horizontal(|ui| {
                        let left = if h.how.is_empty() || h.how.starts_with("you") { h.name } else { h.how };
                        let (r, _) = ui.allocate_exact_size(Vec2::new(300.0, 18.0), Sense::hover());
                        let font = theme::fit(ui.painter(), left, mono(12.5), 294.0);
                        ui.painter().text(r.left_center(), Align2::LEFT_CENTER, left, font, hue(pal, [0x1F, 0x5F, 0xB5], [0x7F, 0xB8, 0xFF]));
                        ui.add(Label::new(RichText::new(h.about).font(body(13.5)).color(pal.ink)).wrap());
                    });
                }
            }
            ui.add_space(20.0);
        });
    }
}
