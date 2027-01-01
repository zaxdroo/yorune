//! Settings: tiles for each kind; one opens its page, and the X at the top left goes back.
use super::*;

#[derive(Clone, Copy, PartialEq, Eq)]
pub(super) enum Part {
    Look,
    Window,
    Language,
    Mascot,
    Starting,
    News,
    Modules,
    Files,
}

/// name, what is in it
const PARTS: [(Part, &str, &str); 8] = [
    (Part::Look, "Look", "Theme, colours, corners and lines"),
    (Part::Window, "Window", "Size, full screen, always on top"),
    (Part::Language, "Language", "For the launcher and the in-game menu"),
    (Part::Mascot, "Mascot", "What she does, and where"),
    (Part::Starting, "Starting the game", "Loading, waiting, and what comes after"),
    (Part::News, "News and updates", "Headlines and new versions"),
    (Part::Modules, "Own modules", "The ones you write yourself"),
    (Part::Files, "Files and backup", "Folders, saving and starting over"),
];

pub(super) struct SettingsPage {
    pub open: Option<Part>,
    since: Instant,
    said: Option<(Instant, Msg, bool)>,
}

impl SettingsPage {
    pub fn new() -> Self {
        Self { open: None, since: Instant::now(), said: None }
    }
}

/// One line of a page: words on the left, something to change on the right.
fn row(ui: &mut egui::Ui, pal: &Palette, w: f32, title: &str, note: &str, add: &mut dyn FnMut(&mut egui::Ui)) {
    let (r, _) = ui.allocate_exact_size(Vec2::new(w, 58.0), Sense::hover());
    card(ui.painter(), pal, r, pal.paper_light);
    let mut c = ui.new_child(UiBuilder::new().max_rect(r.shrink2(Vec2::new(16.0, 0.0))).layout(egui::Layout::right_to_left(egui::Align::Center)));
    add(&mut c);
    // the words go in the space the control left over
    let room = (c.min_rect().left() - r.left() - 28.0).max(120.0);
    for (text, y, font, colour) in [(t(title), 10.0, bold(15.0), pal.ink), (t(note), 31.0, body(13.0), pal.ink_soft)] {
        let font = theme::fit(ui.painter(), text, font, room);
        ui.painter().text(r.left_top() + Vec2::new(16.0, y), Align2::LEFT_TOP, text, font, colour);
    }
}

fn part_icon(p: &egui::Painter, pal: &Palette, part: Part, c: Pos2, hot: f32) {
    let s = Stroke::new(2.4_f32, pal.ink);
    let v = |x: f32, y: f32| c + Vec2::new(x, y);
    let fill = pal.accent;
    match part {
        Part::Look => {
            for (i, (x, y)) in [(-6.0, -4.0), (6.0, -4.0), (0.0, 6.0)].into_iter().enumerate() {
                let k = 1.0 + hot * 0.18;
                p.circle(v(x * k, y * k), 7.0, [fill, pal.paper, pal.ink][i], s);
            }
        }
        Part::Window => {
            let g = hot * 2.0;
            p.rect(Rect::from_center_size(c, Vec2::new(26.0 + g, 20.0 + g)), CornerRadius::same(4), pal.paper, s, StrokeKind::Middle);
            p.line_segment([v(-13.0 - g / 2.0, -4.0 - g / 2.0), v(13.0 + g / 2.0, -4.0 - g / 2.0)], s);
            p.circle_filled(v(8.5, -7.0), 1.8, fill);
        }
        Part::Language => {
            p.circle(c, 12.0, pal.paper, s);
            p.add(egui::Shape::ellipse_stroke(c, Vec2::new(5.0 + hot * 3.0, 12.0), s));
            p.line_segment([v(-12.0, 0.0), v(12.0, 0.0)], s);
        }
        Part::Mascot => {
            // two ears and a face
            let ear = hot * 1.6;
            for x in [-1.0, 1.0] {
                p.add(egui::Shape::convex_polygon(vec![v(x * 10.0, -2.0), v(x * (9.0 + ear * 0.4), -14.0 - ear), v(x * 2.0, -7.0)], fill, s));
            }
            p.circle(v(0.0, 1.5), 10.5, pal.paper, s);
            for x in [-4.0, 4.0] {
                p.circle_filled(v(x, 1.0), 1.7, pal.ink);
            }
        }
        Part::Starting => {
            let d = hot * 2.5;
            p.add(egui::Shape::convex_polygon(vec![v(-7.0 + d, -11.0), v(11.0 + d, 0.0), v(-7.0 + d, 11.0)], fill, s));
        }
        Part::News => {
            p.rect(Rect::from_center_size(c, Vec2::new(24.0, 24.0)), CornerRadius::same(4), pal.paper, s, StrokeKind::Middle);
            p.rect_filled(Rect::from_min_max(v(-8.0, -8.0), v(1.0, 0.0)), CornerRadius::same(2), fill);
            for (y, x) in [(-6.5, 4.0), (-1.5, 4.0)] {
                p.line_segment([v(x, y), v(8.0, y)], Stroke::new(2.0_f32, pal.ink));
            }
            p.line_segment([v(-8.0, 5.0), v(8.0 - 6.0 * (1.0 - hot), 5.0)], Stroke::new(2.0_f32, pal.ink));
        }
        Part::Modules => {
            for (x, w) in [(-1.0_f32, 8.0_f32), (1.0, 8.0)] {
                let x0 = x * (6.0 + hot * 2.0);
                p.line_segment([v(x0, -9.0), v(x0 + x * w, 0.0)], s);
                p.line_segment([v(x0 + x * w, 0.0), v(x0, 9.0)], s);
            }
            p.line_segment([v(2.5, -10.0), v(-2.5, 10.0)], Stroke::new(2.8_f32, fill));
        }
        Part::Files => {
            let lift = hot * 2.5;
            p.rect(Rect::from_min_max(v(-13.0, -8.0), v(13.0, 11.0)), CornerRadius::same(3), fill, s, StrokeKind::Middle);
            p.rect(Rect::from_min_max(v(-13.0, -12.0 - lift), v(-1.0, -7.0 - lift * 0.4)), CornerRadius::same(2), pal.paper, s, StrokeKind::Middle);
        }
    }
}

impl LauncherApp {
    /// A line about how it is set now, for the tile.
    fn part_now(&self, part: Part) -> String {
        let on = |b: bool| t(if b { "On" } else { "Off" }).to_owned();
        match part {
            Part::Look => LAUNCHER_THEMES[self.cfg.launcher_theme.min(7)].name.to_owned(),
            Part::Window => if self.window.full { t("Full screen").to_owned() } else { format!("{:.0}%", self.cfg.window_size[0] / window::NORMAL.x * 100.0) },
            Part::Language => lang::NAMES[usize::from(self.cfg.language)].to_owned(),
            Part::Mascot => on(self.cfg.mascot_animated),
            Part::Starting => format!("{:.1} s", self.cfg.load_delay_ms as f32 / 1000.0),
            Part::News => on(self.cfg.news),
            Part::Modules => if self.cfg.own_modules { tf("{} of {}", &[&self.create.count(), &crate::own::MOST]) } else { on(false) },
            Part::Files => String::new(),
        }
    }

    pub(super) fn render_settings_tab(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        match self.settings.open {
            None => self.render_settings_tiles(ui, pal),
            Some(part) => self.render_settings_part(ui, pal, part),
        }
    }

    fn render_settings_tiles(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        heading(ui, pal, "Settings");
        ui.add_space(10.0);
        let ctx = ui.ctx().clone();
        let gone = self.settings.since.elapsed().as_secs_f32();
        let mut open = None;
        ScrollArea::vertical().id_salt("settings_tiles").auto_shrink([false, false]).show(ui, |ui| {
            ui.spacing_mut().item_spacing.y = 0.0;
            let full = ui.available_width() - 10.0;
            let gap = 14.0;
            let columns = if full > 1500.0 { 4.0_f32 } else { 2.0 };
            let w = (full - gap * (columns - 1.0)) / columns;
            let rows = (PARTS.len() as f32 / columns).ceil();
            // as high as fits, within reason
            let h = ((ui.available_height() - 8.0) / rows - gap).clamp(92.0, 176.0);
            for (n, line) in PARTS.chunks(columns as usize).enumerate() {
                let (r, _) = ui.allocate_exact_size(Vec2::new(full, h), Sense::hover());
                for (i, (part, name, note)) in line.iter().enumerate() {
                    let tile = Rect::from_min_size(r.min + Vec2::new(i as f32 * (w + gap), 0.0), Vec2::new(w, h - 5.0));
                    let resp = ui.interact(tile, ui.id().with(name), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
                    let hot = ctx.animate_bool_with_time(resp.id.with("hot"), resp.hovered(), 0.13);
                    let down = ctx.animate_bool_with_time(resp.id.with("down"), resp.is_pointer_button_down_on(), 0.06);
                    let k = (n * columns as usize + i) as f32;
                    let come = if self.cfg.mascot_animated { ((gone - k * 0.025) / 0.2).clamp(0.0, 1.0) } else { 1.0 };
                    if come < 1.0 {
                        ctx.request_repaint();
                    }
                    let mut p = ui.painter().clone();
                    p.multiply_opacity(come);
                    let face = tile.translate(Vec2::new(0.0, (1.0 - come).powi(2) * 16.0 - hot * 2.0 + down * 5.0));
                    p.rect_filled(tile.translate(Vec2::new(0.0, 4.0)), pal.cr(16.0), pal.ink);
                    p.rect(face, pal.cr(16.0), pal.paper_light.lerp_to_gamma(pal.paper_deep, hot * 0.45), Stroke::new(pal.line, pal.ink), StrokeKind::Inside);
                    part_icon(&p, pal, *part, Pos2::new(face.left() + 38.0, face.center().y), hot);
                    let x = face.left() + 72.0;
                    let now = self.part_now(*part);
                    let g = p.layout_no_wrap(now.clone(), bold(12.0), pal.ink_soft);
                    let right = face.right() - 16.0;
                    let title = t(name);
                    let font = theme::fit(&p, title, black(17.0), right - x - if now.is_empty() { 0.0 } else { g.size().x + 10.0 });
                    p.text(Pos2::new(x, face.center().y - 11.0), Align2::LEFT_CENTER, title, font, pal.ink);
                    p.text(Pos2::new(right, face.center().y - 11.0), Align2::RIGHT_CENTER, now, bold(12.0), pal.ink_soft);
                    let note = t(note);
                    p.text(Pos2::new(x, face.center().y + 12.0), Align2::LEFT_CENTER, note, theme::fit(&p, note, body(13.0), right - x), pal.ink_soft);
                    if resp.clicked() {
                        open = Some(*part);
                    }
                }
                ui.add_space(gap);
            }
        });
        if let Some(part) = open {
            self.open_settings(Some(part));
        }
    }

    pub(super) fn open_settings(&mut self, part: Option<Part>) {
        self.settings.open = part;
        self.settings.since = Instant::now();
    }

    fn render_settings_part(&mut self, ui: &mut egui::Ui, pal: &Palette, part: Part) {
        let ctx = ui.ctx().clone();
        let name = PARTS.iter().find(|p| p.0 == part).map_or("", |p| p.1);
        // ---- the X, and where we are
        let mut back = ui.input(|i| i.key_pressed(egui::Key::Escape) || i.pointer.button_pressed(egui::PointerButton::Extra1));
        ui.horizontal(|ui| {
            let (r, resp) = ui.allocate_exact_size(Vec2::splat(38.0), Sense::click());
            let resp = resp.on_hover_cursor(egui::CursorIcon::PointingHand).on_hover_text(t("Back"));
            let hot = ctx.animate_bool_with_time(resp.id.with("hot"), resp.hovered(), 0.12);
            ui.painter().rect(r, pal.cr(12.0), pal.paper_light.lerp_to_gamma(pal.accent, hot), Stroke::new(pal.line + 0.3, pal.ink), StrokeKind::Inside);
            let (d, turn) = (6.5, if self.cfg.mascot_animated { hot * std::f32::consts::FRAC_PI_2 } else { 0.0 });
            let s = Stroke::new(3.0_f32, pal.ink.lerp_to_gamma(pal.accent_fg, hot));
            for a in [std::f32::consts::FRAC_PI_4, 3.0 * std::f32::consts::FRAC_PI_4] {
                let v = Vec2::angled(a + turn) * d * 1.3;
                ui.painter().line_segment([r.center() - v, r.center() + v], s);
            }
            back |= resp.clicked();
            ui.add_space(6.0);
            ui.label(RichText::new(t(name)).font(black(28.0)).color(pal.ink));
        });
        if back {
            self.open_settings(None);
            return;
        }
        ui.add_space(10.0);
        let come = if self.cfg.mascot_animated { (self.settings.since.elapsed().as_secs_f32() / 0.2).min(1.0) } else { 1.0 };
        if come < 1.0 {
            ctx.request_repaint();
        }
        ui.multiply_opacity(come);
        let mut save = false;
        let mut picked = None;
        ScrollArea::vertical().id_salt(("settings", name)).auto_shrink([false, false]).show(ui, |ui| {
            ui.add_space((1.0 - come).powi(2) * 14.0);
            let w = (ui.available_width() - 12.0).min(920.0);
            match part {
                Part::Look => save |= self.settings_look(ui, pal, w),
                Part::Window => save |= self.settings_window(ui, pal, w),
                Part::Language => {
                    picked = language_grid(ui, pal, w);
                    ui.add_space(8.0);
                    let mut again = false;
                    row(ui, pal, w, "Welcome screen", "The first page a new launcher shows", &mut |ui| again |= button(ui, pal, "Show", true).clicked());
                    if again {
                        self.cfg.welcomed = false;
                        save = true;
                    }
                }
                Part::Mascot => {
                    let cfg = &mut self.cfg;
                    row(ui, pal, w, "Animations", "Blinking, breathing, hover hops, click bounces and reactions", &mut |ui| save |= toggle(ui, pal, &mut cfg.mascot_animated));
                    row(ui, pal, w, "Sparkles", "Ink-outlined sparkle ticks when clicked or after loading", &mut |ui| save |= toggle(ui, pal, &mut cfg.mascot_sparkles));
                    row(ui, pal, w, "Cursor lean", "Subtle parallax tilt toward the mouse pointer", &mut |ui| save |= toggle(ui, pal, &mut cfg.mascot_cursor_lean));
                    row(ui, pal, w, "Beside the tabs", "She sits under the tabs and does what the page is about", &mut |ui| save |= toggle(ui, pal, &mut cfg.side_mascot));
                    row(ui, pal, w, "Falls asleep", "After a while without a mouse or a key", &mut |ui| save |= toggle(ui, pal, &mut cfg.mascot_naps));
                }
                Part::Starting => {
                    let cfg = &mut self.cfg;
                    row(ui, pal, w, "Launch by itself", "Starts Minecraft and loads Yorune when versions match", &mut |ui| save |= toggle(ui, pal, &mut cfg.auto_load_on_launch));
                    row(ui, pal, w, "Close after loading", "Shuts this window once Yorune is in the game", &mut |ui| save |= toggle(ui, pal, &mut cfg.close_on_load));
                    row(ui, pal, w, "Put away after loading", "Makes this window small once Yorune is in the game", &mut |ui| save |= toggle(ui, pal, &mut cfg.minimize_on_load));
                    row(ui, pal, w, "First page", "What you see when the launcher opens", &mut |ui| {
                        let mut v = cfg.start_page as usize;
                        if segmented(ui, pal, 330.0, &["Play", "Modules", "News", "Last one"], &mut v) {
                            cfg.start_page = v as u8;
                            save = true;
                        }
                    });
                    row(ui, pal, w, "Wait before loading", "Extra pause after the game window appears", &mut |ui| {
                        if button(ui, pal, "+", cfg.load_delay_ms < 15_000).clicked() {
                            cfg.load_delay_ms = (cfg.load_delay_ms + 500).min(15_000);
                            save = true;
                        }
                        ui.add_sized(Vec2::new(62.0, 24.0), Label::new(RichText::new(format!("{:.1} s", cfg.load_delay_ms as f32 / 1000.0)).font(bold(15.0)).color(pal.ink)));
                        if button(ui, pal, "-", cfg.load_delay_ms > 500).clicked() {
                            cfg.load_delay_ms = cfg.load_delay_ms.saturating_sub(500).max(500);
                            save = true;
                        }
                    });
                    row(ui, pal, w, "Let Minecraft read the file", "Required so Minecraft UWP can load the DLL", &mut |ui| save |= toggle(ui, pal, &mut cfg.grant_uwp_acl));
                }
                Part::News => {
                    let cfg = &mut self.cfg;
                    section_label(ui, pal, "NEWS");
                    ui.add_space(2.0);
                    row(ui, pal, w, "Minecraft news", "Headlines at the top right, from Mojang's own launcher", &mut |ui| save |= toggle(ui, pal, &mut cfg.news));
                    row(ui, pal, w, "Headlines change", "How long each one stays", &mut |ui| {
                        let mut v = cfg.news_turn as usize;
                        if segmented(ui, pal, 330.0, &["Never", "Fast", "Normal", "Slow"], &mut v) {
                            cfg.news_turn = v as u8;
                            save = true;
                        }
                    });
                    row(ui, pal, w, "Headlines are about", "The page always has everything", &mut |ui| {
                        let mut v = cfg.news_about as usize;
                        if segmented(ui, pal, 330.0, &["All", "Game updates", "News"], &mut v) {
                            cfg.news_about = v as u8;
                            save = true;
                        }
                    });
                    ui.add_space(10.0);
                    section_label(ui, pal, "LIVE PLAYERS");
                    ui.add_space(2.0);
                    row(ui, pal, w, "How many play with Yorune right now", "Counts you in while you play. No name and no account, only \"one more\"", &mut |ui| save |= toggle(ui, pal, &mut cfg.live_players));
                    ui.add_space(10.0);
                    section_label(ui, pal, "UPDATES");
                    ui.add_space(2.0);
                    row(ui, pal, w, "New versions of the launcher", "Look for new versions while the launcher is open", &mut |ui| save |= toggle(ui, pal, &mut cfg.check_updates));
                    row(ui, pal, w, "How often", "Asking GitHub for the newest version", &mut |ui| {
                        let mut v = cfg.check_every as usize;
                        if segmented(ui, pal, 330.0, &["10 min", "30 min", "2 h"], &mut v) {
                            cfg.check_every = v as u8;
                            save = true;
                        }
                    });
                }
                Part::Modules => {
                    let was = self.cfg.own_modules;
                    let cfg = &mut self.cfg;
                    row(ui, pal, w, "Use my own modules", "Puts the ones from the Create page into the client", &mut |ui| save |= toggle(ui, pal, &mut cfg.own_modules));
                    row(ui, pal, w, "Letters in the editor", "How big your code is written", &mut |ui| {
                        let mut v = cfg.editor_size as usize;
                        if segmented(ui, pal, 260.0, &["Small", "Normal", "Big"], &mut v) {
                            cfg.editor_size = v as u8;
                            save = true;
                        }
                    });
                    row(ui, pal, w, "Help beside the editor", "Everything a module can do, one click away", &mut |ui| save |= toggle(ui, pal, &mut cfg.editor_help));
                    let mut go = false;
                    row(ui, pal, w, "Write one", "Opens the Create page", &mut |ui| go |= accent_button(ui, pal, "Create", true).clicked());
                    if was != self.cfg.own_modules {
                        self.create.touch();
                    }
                    if go {
                        self.open_tab(Tab::Create);
                    }
                }
                Part::Files => save |= self.settings_files(ui, pal, w),
            }
            ui.add_space(16.0);
        });
        if save {
            self.cfg.save();
        }
        if let Some(language) = picked {
            self.set_language(&ctx, language);
        }
    }

    fn settings_look(&mut self, ui: &mut egui::Ui, pal: &Palette, w: f32) -> bool {
        let mut save = false;
        section_label(ui, pal, "LAUNCHER THEME");
        ui.add_space(2.0);
        let gap = 8.0;
        let sw = (w - gap * 3.0) / 4.0;
        egui::Grid::new("launcher_themes").spacing(Vec2::splat(gap)).show(ui, |ui| {
            for (i, th) in LAUNCHER_THEMES.iter().enumerate() {
                let on = self.cfg.launcher_theme == i;
                let (r, resp) = ui.allocate_exact_size(Vec2::new(sw, 46.0), Sense::click());
                let bg = if on { pal.ink } else if resp.hovered() { pal.paper_deep } else { pal.paper_light };
                card(ui.painter(), pal, r, bg);
                let dot = Pos2::new(r.left() + 19.0, r.center().y);
                ui.painter().circle(dot, 9.0, th.paper, Stroke::new(1.6_f32, if on { pal.paper } else { pal.ink }));
                ui.painter().circle_filled(Pos2::new(dot.x + 12.0, dot.y), 5.0, Color32::from_rgb(th.accent[0], th.accent[1], th.accent[2]));
                ui.painter().text(Pos2::new(dot.x + 24.0, dot.y), Align2::LEFT_CENTER, th.name, bold(13.0), if on { pal.paper } else { pal.ink });
                if resp.on_hover_cursor(egui::CursorIcon::PointingHand).clicked() {
                    self.cfg.launcher_theme = i;
                    self.cfg.custom_accent = None;
                    save = true;
                }
                if i % 4 == 3 {
                    ui.end_row();
                }
            }
        });
        ui.add_space(8.0);
        let cfg = &mut self.cfg;
        row(ui, pal, w, "Custom accent", "Override the active launcher theme's accent color", &mut |ui| {
            if cfg.custom_accent.is_some() && link(ui, pal, "Reset").clicked() {
                cfg.custom_accent = None;
                save = true;
            }
            let mut rgb = cfg.custom_accent.unwrap_or(LAUNCHER_THEMES[cfg.launcher_theme.min(7)].accent);
            ui.label(RichText::new(hex_rgb(rgb)).font(mono(12.5)).color(pal.ink_soft));
            if ui.color_edit_button_srgb(&mut rgb).changed() {
                cfg.custom_accent = Some(rgb);
                save = true;
            }
        });
        row(ui, pal, w, "Tabs", "Where you switch between the pages", &mut |ui| {
            let mut v = cfg.layout as usize;
            if segmented(ui, pal, 290.0, &["Tabs on the left", "Tabs on top"], &mut v) {
                cfg.layout = v as u8;
                save = true;
            }
        });
        row(ui, pal, w, "Halftone shading", "Manga dot pattern behind the mascot", &mut |ui| {
            if cfg.show_halftone {
                ui.spacing_mut().slider_width = 110.0;
                save |= ui.add(egui::Slider::new(&mut cfg.halftone_strength, 0.3..=1.6).show_value(false)).changed();
            }
            save |= toggle(ui, pal, &mut cfg.show_halftone);
        });
        row(ui, pal, w, "Launcher corners", "Corner roundness across cards, pills and buttons", &mut |ui| {
            let mut v = cfg.launcher_corners as usize;
            if segmented(ui, pal, 220.0, &["Round", "Soft", "Sharp"], &mut v) {
                cfg.launcher_corners = v as u8;
                save = true;
            }
        });
        row(ui, pal, w, "Border weight", "Ink stroke thickness on cards and the window frame", &mut |ui| {
            let mut v = cfg.border_weight as usize;
            if segmented(ui, pal, 220.0, &["Thin", "Normal", "Bold"], &mut v) {
                cfg.border_weight = v as u8;
                save = true;
            }
        });
        save
    }

    fn settings_window(&mut self, ui: &mut egui::Ui, pal: &Palette, w: f32) -> bool {
        let ctx = ui.ctx().clone();
        let mut save = false;
        let (mut size, mut step, mut full) = (None, None, self.window.full);
        let now = self.size_now(&ctx);
        row(ui, pal, w, "Full screen", "F11, or twice quickly on the top edge", &mut |ui| {
            if toggle(ui, pal, &mut full) {
                step = Some(2);
            }
        });
        let is_full = self.window.full;
        row(ui, pal, w, "Window size", "Ctrl and + or -, or pull at any edge", &mut |ui| {
            if button(ui, pal, "+", !is_full && now < 1.7).clicked() {
                step = Some(1);
            }
            ui.add_sized(Vec2::new(58.0, 24.0), Label::new(RichText::new(if is_full { "-".into() } else { format!("{:.0}%", now * 100.0) }).font(bold(15.0)).color(pal.ink)));
            if button(ui, pal, "-", !is_full && now > 0.66).clicked() {
                step = Some(0);
            }
            ui.add_space(6.0);
            for (word, s) in [("Big", 1.3), ("Normal", 1.0), ("Small", 0.7)] {
                if theme::chip(ui, pal, t(word), !is_full && (now - s).abs() < 0.02).clicked() {
                    size = Some(s);
                }
            }
        });
        let cfg = &mut self.cfg;
        row(ui, pal, w, "Size of everything", "Words, buttons and pictures, as far as they fit", &mut |ui| {
            let mut v = match cfg.ui_size { x if x < 0.95 => 0, x if x < 1.08 => 1, x if x < 1.2 => 2, _ => 3 };
            if segmented(ui, pal, 330.0, &["Small", "Normal", "Bigger", "Biggest"], &mut v) {
                cfg.ui_size = [0.88, 1.0, 1.14, 1.28][v];
                save = true;
            }
        });
        row(ui, pal, w, "Open in full screen", "Every time the launcher starts", &mut |ui| save |= toggle(ui, pal, &mut cfg.start_full));
        row(ui, pal, w, "Remember the size", "Opens as big as it was closed", &mut |ui| save |= toggle(ui, pal, &mut cfg.keep_size));
        let mut top = false;
        row(ui, pal, w, "Always on top", "Stays in front of other windows", &mut |ui| top |= toggle(ui, pal, &mut cfg.on_top));
        if top {
            save = true;
            self.keep_on_top(&ctx);
        }
        match step {
            Some(2) => self.set_full(&ctx, full),
            Some(s) => self.step_size(&ctx, s == 1),
            None => {}
        }
        if let Some(s) = size {
            self.set_size(&ctx, s);
        }
        save
    }

    fn settings_files(&mut self, ui: &mut egui::Ui, pal: &Palette, w: f32) -> bool {
        let mut save = false;
        let mut said = None;
        let folder = |ui: &mut egui::Ui, title: &str, note: &str, sub: &str| {
            let mut hit = false;
            row(ui, pal, w, title, note, &mut |ui| hit |= button(ui, pal, "Open", true).clicked());
            if let Some(base) = Self::data_dir().filter(|_| hit) {
                let dir = if sub.is_empty() { base } else { base.join(sub) };
                let _ = fs::create_dir_all(&dir);
                win::open_path(&dir);
            }
        };
        section_label(ui, pal, "FOLDERS");
        ui.add_space(2.0);
        folder(ui, "Data folder", "Everything Yorune keeps on this computer", "");
        folder(ui, "Module settings", "What is on in the game, and how", "Configs");
        folder(ui, "My modules", "The ones you wrote, as text files", "MyModules");
        folder(ui, "Logs", "What happened, for finding problems", "Logs");
        ui.add_space(10.0);
        section_label(ui, pal, "BACKUP");
        ui.add_space(2.0);
        row(ui, pal, w, "Save the launcher's settings", "Into a file you can keep or take along", &mut |ui| {
            if button(ui, pal, "Save", true).clicked() {
                if let Some(to) = rfd::FileDialog::new().set_file_name("yorune-launcher.json").add_filter("Settings", &["json"]).save_file() {
                    let r = serde_json::to_string_pretty(&self.cfg).map_err(|e| e.to_string()).and_then(|s| fs::write(&to, s).map_err(|e| e.to_string()));
                    said = Some(match r { Ok(()) => (Msg::new("Saved"), true), Err(e) => (Msg::raw(e), false) });
                }
            }
        });
        row(ui, pal, w, "Load them again", "From a file that was saved here", &mut |ui| {
            if button(ui, pal, "Load", true).clicked() {
                if let Some(from) = rfd::FileDialog::new().add_filter("Settings", &["json"]).pick_file() {
                    match LauncherConfig::from_file(&from) {
                        Some(new) => {
                            let keep = (self.cfg.selected_dll.clone(), self.cfg.scan_dirs.clone());
                            self.cfg = new;
                            (self.cfg.selected_dll, self.cfg.scan_dirs) = keep;
                            save = true;
                            said = Some((Msg::new("Loaded"), true));
                        }
                        None => said = Some((Msg::new("These are not the launcher's settings"), false)),
                    }
                }
            }
        });
        row(ui, pal, w, "Start over", "Everything in Settings as it was when it was new", &mut |ui| {
            if button(ui, pal, "Reset launcher prefs", true).clicked() {
                let old = self.cfg.clone();
                self.cfg = LauncherConfig { scan_dirs: old.scan_dirs, selected_dll: old.selected_dll, language: old.language, welcomed: old.welcomed, news_seen: old.news_seen, ..LauncherConfig::default() };
                save = true;
                said = Some((Msg::new("Everything is as new"), true));
            }
        });
        if let Some((m, good)) = said {
            if self.cfg.language != lang::current() {
                self.set_language(ui.ctx(), self.cfg.language);
            }
            self.settings.said = Some((Instant::now(), m, good));
        }
        if let Some((_, m, good)) = self.settings.said.as_ref().filter(|s| s.0.elapsed() < Duration::from_secs(5)) {
            ui.add_space(4.0);
            ui.label(RichText::new(m.shown()).font(bold(14.0)).color(if *good { pal.status_ok } else { pal.status_err }));
        }
        save
    }
}
