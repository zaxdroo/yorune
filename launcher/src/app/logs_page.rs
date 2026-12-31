//! The Logs page: what the launcher and the client wrote down, in one list or apart, and a report to send to somebody.
use super::*;
use crate::logbook::{Level, Line};

const ROW: f32 = 19.0;
const TIME_W: f32 = 98.0;
const AREA_W: f32 = 82.0;

enum Row {
    Day(String),
    Text { first: Option<(String, String)>, level: Level, text: String },
}

/// What the rows on screen were made for.
#[derive(PartialEq, Clone)]
struct Made {
    lines: u64,
    view: usize,
    filter: String,
    problems: bool,
    details: bool,
    letters: usize,
}

pub(super) struct LogsPage {
    /// 0 = everything, 1 = the client, 2 = the launcher
    pub view: usize,
    pub filter: String,
    pub problems_only: bool,
    details: bool,
    live: bool,
    client: Vec<Line>,
    client_seen: Option<(std::time::SystemTime, u64)>,
    launcher: Vec<Line>,
    launcher_seen: Option<u64>,
    /// goes up when one of the two has something new
    lines: u64,
    made: Option<Made>,
    rows: Vec<Row>,
    shown: usize,
    problems: usize,
    /// the report that was just saved
    pub saved: Option<(Instant, Result<PathBuf, String>)>,
}

impl LogsPage {
    pub fn new() -> Self {
        Self {
            view: 0,
            filter: String::new(),
            problems_only: false,
            details: true,
            live: true,
            client: Vec::new(),
            client_seen: None,
            launcher: Vec::new(),
            launcher_seen: None,
            lines: 0,
            made: None,
            rows: Vec::new(),
            shown: 0,
            problems: 0,
            saved: None,
        }
    }

    /// Reads what is new. Files are only opened when they have changed.
    fn refresh(&mut self) {
        let number = logbook::number();
        if self.launcher_seen != Some(number) {
            self.launcher_seen = Some(number);
            self.launcher = logbook::lines();
            self.lines += 1;
        }
        let Some(path) = crate::data_dir::path().map(|d| d.join("logs.txt")) else { return };
        let seen = fs::metadata(&path).ok().and_then(|m| Some((m.modified().ok()?, m.len())));
        if seen != self.client_seen {
            let raw = fs::read(&path).unwrap_or_default();
            let mut lines = logbook::read_client(&String::from_utf8_lossy(&raw));
            let extra = lines.len().saturating_sub(4000);
            lines.drain(..extra);
            self.client = lines;
            self.client_seen = seen;
            self.lines += 1;
        }
    }

    fn matching(&self) -> Vec<&Line> {
        let find = self.filter.trim().to_lowercase();
        let from: [&[Line]; 2] = match self.view {
            1 => [&self.client, &[]],
            2 => [&[], &self.launcher],
            _ => [&self.client, &self.launcher],
        };
        let mut all: Vec<&Line> = from
            .into_iter()
            .flatten()
            .filter(|l| if self.problems_only { l.level >= Level::Warning } else { self.details || l.level != Level::Detail })
            .filter(|l| find.is_empty() || l.text.to_lowercase().contains(&find) || l.area.to_lowercase().contains(&find) || l.at.contains(&find))
            .collect();
        all.sort_by(|a, b| a.at.cmp(&b.at));
        all
    }

    fn make_rows(&mut self, letters: usize) {
        let want = Made { lines: self.lines, view: self.view, filter: self.filter.clone(), problems: self.problems_only, details: self.details, letters };
        if self.made.as_ref() == Some(&want) {
            return;
        }
        let mut rows = Vec::new();
        let (mut shown, mut problems, mut day) = (0, 0, String::new());
        for l in self.matching() {
            shown += 1;
            problems += (l.level == Level::Problem) as usize;
            if l.at[..10] != day {
                day = l.at[..10].to_owned();
                rows.push(Row::Day(day.clone()));
            }
            let mut first = Some((l.at[11..].to_owned(), l.area.clone()));
            for text in l.text.lines().flat_map(|t| fold(t, letters)) {
                rows.push(Row::Text { first: first.take(), level: l.level, text });
            }
        }
        (self.rows, self.shown, self.problems, self.made) = (rows, shown, problems, Some(want));
    }

    fn as_text(&self) -> String {
        self.matching().iter().map(|l| l.written() + "\r\n").collect()
    }
}

/// Breaks a long line at a space, or anywhere when there is none. Wide letters count twice.
fn fold(text: &str, letters: usize) -> Vec<String> {
    let wide = |c: char| if (c as u32) < 0x1100 { 1 } else { 2 };
    let mut out = Vec::new();
    let mut rest = text;
    loop {
        let (mut used, mut space, mut end) = (0, None, rest.len());
        for (i, c) in rest.char_indices() {
            used += wide(c);
            if used > letters.max(10) {
                end = i;
                break;
            }
            if c == ' ' {
                space = Some(i + 1);
            }
        }
        if end < rest.len() {
            // a word is kept whole unless that would leave most of the line empty
            end = space.filter(|&s| s * 2 > end).unwrap_or(end);
        }
        out.push(rest[..end].trim_end().to_owned());
        rest = &rest[end..];
        if rest.is_empty() {
            return out;
        }
    }
}

impl LauncherApp {
    /// Everything somebody needs to find out what went wrong, in one file. It is only saved, never sent.
    pub(super) fn save_report(&self) -> Result<PathBuf, String> {
        let folder = logbook::folder().ok_or("LOCALAPPDATA is not set")?;
        fs::create_dir_all(&folder).map_err(|e| e.to_string())?;
        let mut out = format!("Yorune report, {}\r\n\r\n== COMPUTER ==\r\n", win::now_stamp());
        let mut add = |s: String| out.push_str(&(logbook::tidy(&s).replace("\r\n", "\n").replace('\n', "\r\n") + "\r\n"));
        win::about_computer().into_iter().for_each(&mut add);
        add(self.about_screen.clone());
        add(format!("\n== LAUNCHER {} ==", self_update::version()));
        self.cfg.fields().into_iter().for_each(|(k, v)| add(format!("{k}: {v}")));
        add("\n== GAME ==".to_owned());
        for g in &self.installed {
            add(format!("Installed: {}", g.edition.label()));
        }
        if self.installed.is_empty() {
            add("Installed: not found".to_owned());
        }
        for g in &self.games {
            add(format!("Running: PID {}, for {}, client in it: {}", g.pid, win::span(g.age), g.loaded));
        }
        for o in &self.others {
            add(format!("Also running, left alone: PID {}, {}", o.pid, o.label));
        }
        add("\n== CLIENTS ==".into());
        for b in &self.builds {
            add(self.about_build(b));
        }
        add("\n== MODULES THAT ARE ON ==".into());
        if let Some(m) = &self.modules_page.modules {
            let on: Vec<&str> = m.list.iter().map(|x| x.name.as_str()).filter(|n| m.is_on(n)).collect();
            add(on.join(", "));
        }
        for (name, lines) in [("LAUNCHER LOG", logbook::lines()), ("CLIENT LOG", self.logs.client.clone())] {
            add(format!("\n== {name} =="));
            lines.iter().for_each(|l| add(l.written()));
        }
        if let Some(r) = Self::data_dir().and_then(|d| fs::read_to_string(d.join("update_report.txt")).ok()) {
            add(format!("\n== LAST MINECRAFT UPDATE ==\n{r}"));
        }
        let file = folder.join(format!("report {}.txt", win::now_stamp()[..19].replace(':', "-")));
        fs::write(&file, out).map_err(|e| e.to_string())?;
        Ok(file)
    }

    pub(super) fn render_logs_tab(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        if self.logs.live {
            self.logs.refresh();
        }
        let (mut report, mut clear) = (false, false);

        ui.horizontal(|ui| {
            heading(ui, pal, "Logs");
            ui.add_space(10.0);
            segmented(ui, pal, 270.0, &["Everything", "Game", "Launcher"], &mut self.logs.view);
            ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                report = theme::accent_button(ui, pal, "Save report", true).on_hover_text(t("Everything needed to find a problem, in one file. Nothing is sent.")).clicked();
                if button(ui, pal, "Copy", self.logs.shown > 0).clicked() {
                    ui.ctx().copy_text(logbook::tidy(&self.logs.as_text()));
                }
                let file = if self.logs.view == 2 { logbook::file() } else { Self::data_dir().map(|d| d.join("logs.txt")) };
                if self.logs.view == 0 {
                    if button(ui, pal, "Open folder", true).clicked() {
                        logbook::folder().iter().for_each(|d| win::open_path(d));
                    }
                } else if button(ui, pal, "Open file", file.as_ref().is_some_and(|f| f.is_file())).clicked() {
                    file.iter().for_each(|f| win::open_path(f));
                }
                if self.logs.view == 2 {
                    clear = button(ui, pal, "Clear", !self.logs.launcher.is_empty()).clicked();
                }
            });
        });
        if report {
            let made = self.save_report();
            match &made {
                Ok(p) => {
                    logbook::good("Launcher", format!("Saved a report: {}", p.display()));
                    win::reveal_in_explorer(p);
                }
                Err(e) => logbook::problem("Launcher", format!("Could not save the report: {e}")),
            }
            self.logs.saved = Some((Instant::now(), made));
        }
        if clear {
            logbook::clear();
        }
        ui.add_space(6.0);

        let logs = &mut self.logs;
        ui.horizontal(|ui| {
            ui.add(egui::TextEdit::singleline(&mut logs.filter).hint_text(t("Type to filter log lines...")).desired_width((ui.available_width() * 0.24).min(210.0)));
            if !logs.filter.is_empty() && link(ui, pal, "Clear").clicked() {
                logs.filter.clear();
            }
            ui.add_space(8.0);
            for (on, name) in [(&mut logs.problems_only, "Problems only"), (&mut logs.details, "Details"), (&mut logs.live, "Live")] {
                toggle(ui, pal, on);
                label(ui, pal, name);
                ui.add_space(6.0);
            }
            ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                match &logs.saved {
                    Some((at, made)) if at.elapsed() < Duration::from_secs(6) => match made {
                        Ok(_) => pill(ui, pal, "Report saved", pal.paper_light, pal.status_ok),
                        Err(_) => pill(ui, pal, "Could not save it", pal.paper_light, pal.status_err),
                    },
                    _ => {
                        pill(ui, pal, &tf("{} lines", &[&logs.shown]), pal.paper_light, pal.ink);
                        if logs.problems > 0 {
                            pill(ui, pal, &tf("Problems: {}", &[&logs.problems]), pal.status_err, pal.paper);
                        }
                    }
                }
            });
        });
        ui.add_space(6.0);

        let r = ui.available_rect_before_wrap();
        card(ui.painter(), pal, r, pal.log_bg);
        let inner = r.shrink2(Vec2::new(14.0, 10.0));
        let font = mono(12.5);
        // measured on a whole line: letters are moved to full pixels
        let letter = (ui.fonts(|f| f.layout_no_wrap("0".repeat(50), font.clone(), pal.log_fg).size().x) / 50.0).max(1.0);
        logs.make_rows(((inner.width() - TIME_W - AREA_W - 34.0) / letter) as usize);

        // the paper behind the lines is dark in every theme
        let dim = pal.log_fg.gamma_multiply(0.55);
        let color = |level: Level| match level {
            Level::Detail => pal.log_fg.gamma_multiply(0.68),
            Level::Info => pal.log_fg,
            Level::Good => Color32::from_rgb(0x86, 0xD9, 0x92),
            Level::Warning => Color32::from_rgb(0xF4, 0xC0, 0x5A),
            Level::Problem => Color32::from_rgb(0xFF, 0x86, 0x7A),
        };
        let mut l = ui.new_child(UiBuilder::new().max_rect(inner));
        l.spacing_mut().item_spacing.y = 0.0;
        if logs.rows.is_empty() {
            l.label(RichText::new(t("No matching log lines.")).font(font).color(pal.log_fg));
            return;
        }
        ScrollArea::vertical().id_salt(("log", logs.view)).auto_shrink([false, false]).stick_to_bottom(true).show_rows(&mut l, ROW, logs.rows.len(), |ui, range| {
            for row in &logs.rows[range] {
                let (r, _) = ui.allocate_exact_size(Vec2::new(ui.available_width(), ROW), Sense::hover());
                let p = ui.painter().clone();
                let y = r.center().y;
                match row {
                    Row::Day(day) => {
                        let words = p.text(Pos2::new(r.left(), y), Align2::LEFT_CENTER, day, bold(12.0), dim);
                        p.hline(words.right() + 10.0..=r.right() - 14.0, y, Stroke::new(1.0_f32, dim.gamma_multiply(0.5)));
                    }
                    Row::Text { first, level, text } => {
                        let col = color(*level);
                        if *level >= Level::Warning {
                            p.rect_filled(r.with_max_x(r.right() - 10.0), CornerRadius::ZERO, col.gamma_multiply(0.10));
                            p.rect_filled(r.with_max_x(r.left() + 3.0), CornerRadius::ZERO, col);
                        }
                        if let Some((time, area)) = first {
                            p.text(Pos2::new(r.left() + 8.0, y), Align2::LEFT_CENTER, time, mono(11.5), dim);
                            p.text(Pos2::new(r.left() + 8.0 + TIME_W, y), Align2::LEFT_CENTER, area, bold(12.0), pal.accent_light);
                        }
                        let place = r.with_min_x(r.left() + 8.0 + TIME_W + AREA_W);
                        let mut line = ui.new_child(UiBuilder::new().max_rect(place).layout(egui::Layout::left_to_right(egui::Align::Center)));
                        line.add(egui::Label::new(RichText::new(text).font(font.clone()).color(col)).extend());
                    }
                }
            }
        });
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn long_lines_are_folded_without_losing_anything() {
        for text in ["", "short", "a rather long line with many words in it, more than fit", &"x".repeat(95), "日本語の長い行はここで折り返されます", " two  spaces and     more than that "] {
            let rows = fold(text, 20);
            assert!(rows.iter().all(|r| r.chars().map(|c| if (c as u32) < 0x1100 { 1 } else { 2 }).sum::<usize>() <= 20), "{rows:?}");
            let bare = |s: &str| s.chars().filter(|c| *c != ' ').collect::<String>();
            assert_eq!(bare(&rows.concat()), bare(text));
        }
        assert_eq!(fold("one two three four five", 12), ["one two", "three four", "five"]);
    }
}
