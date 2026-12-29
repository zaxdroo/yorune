//! Minecraft news: a headline with its picture at the top right, and the page it opens.
use super::*;
use crate::news::{days_ago, Fetcher, Got, Kind, Part, Story};
use eframe::egui::{text::LayoutJob, Galley, TextFormat, TextureHandle, TextureOptions};

enum Picture {
    Coming,
    Here(TextureHandle, Instant),
    None,
}

pub(super) struct NewsDesk {
    fetcher: Option<Fetcher>,
    stories: Vec<Story>,
    pictures: HashMap<String, Picture>,
    notes: HashMap<String, Option<Vec<Part>>>,
    next_check: Instant,
    asking: bool,
    failed: bool,
    /// 0 = everything, 1 = updates of the game, 2 = the rest
    filter: usize,
    open: Option<Story>,
    opened: Instant,
    /// the page to go back to
    came_from: Tab,
    began: Instant,
}

const EVERY: Duration = Duration::from_secs(60 * 60);
/// Shape of the news pictures.
const WIDE: f32 = 772.0 / 350.0;

impl NewsDesk {
    pub(super) fn new() -> Self {
        let now = Instant::now();
        // the window comes first
        Self { fetcher: None, stories: Vec::new(), pictures: HashMap::new(), notes: HashMap::new(), next_check: now + Duration::from_millis(900), asking: false, failed: false, filter: 0, open: None, opened: now, came_from: Tab::Launch, began: now }
    }

    fn ask(&mut self, ctx: &egui::Context) {
        let wake = ctx.clone();
        self.fetcher.get_or_insert_with(|| Fetcher::new(move || wake.request_repaint())).stories();
        self.asking = true;
        self.next_check = Instant::now() + EVERY;
    }

    pub(super) fn tick(&mut self, ctx: &egui::Context, on: bool) {
        if on && !self.asking && Instant::now() >= self.next_check {
            self.ask(ctx);
        }
        while let Some(got) = self.fetcher.as_ref().and_then(|f| f.got.try_recv().ok()) {
            match got {
                Got::Stories(result) => {
                    self.asking = false;
                    self.failed = result.is_err();
                    match result {
                        Ok(s) => {
                            if s != self.stories {
                                logbook::detail("News", format!("{} stories about Minecraft, the newest from {}", s.len(), s.first().map_or("nowhere", |s| s.date.as_str())));
                            }
                            // pictures that did not come get another chance
                            self.pictures.retain(|_, p| !matches!(p, Picture::None));
                            self.notes.retain(|_, n| n.is_some());
                            self.stories = s;
                        }
                        Err(_) => self.next_check = Instant::now() + Duration::from_secs(300),
                    }
                }
                Got::Picture(name, image) => {
                    let picture = image.map_or(Picture::None, |i| Picture::Here(ctx.load_texture(format!("news {name}"), i, TextureOptions::LINEAR), Instant::now()));
                    self.pictures.insert(name, picture);
                }
                Got::Notes(name, parts) => {
                    self.notes.insert(name, parts);
                }
            }
        }
    }

    /// Paints a story's picture so that it fills `r`, cut to its shape. `zoom` makes it a little bigger.
    fn paint(&mut self, ui: &egui::Ui, pal: &Palette, story: &Story, r: Rect, corners: CornerRadius, zoom: f32) {
        ui.painter().rect_filled(r, corners, pal.paper_deep);
        let Some(name) = &story.picture else { return self.no_picture(ui, pal, r) };
        match self.pictures.get(name) {
            None => {
                if let Some(f) = &self.fetcher {
                    f.picture(name);
                    self.pictures.insert(name.clone(), Picture::Coming);
                }
            }
            Some(Picture::Coming) => {
                // three dots, one after the other
                let time = ui.input(|i| i.time) as f32;
                for i in 0..3 {
                    let up = (time * 5.0 - i as f32 * 0.7).sin().max(0.0);
                    let size = (r.height() * 0.05).clamp(1.5, 5.0);
                    ui.painter().circle_filled(r.center() + Vec2::new((i as f32 - 1.0) * size * 3.4, -up * size * 1.6), size, pal.ink_soft);
                }
                ui.ctx().request_repaint_after(Duration::from_millis(50));
            }
            Some(Picture::None) => self.no_picture(ui, pal, r),
            Some(Picture::Here(tex, since)) => {
                let come = (since.elapsed().as_secs_f32() / 0.25).min(1.0);
                if come < 1.0 {
                    ui.ctx().request_repaint();
                }
                let (have, want) = (tex.aspect_ratio(), r.aspect_ratio());
                let part = if have > want { Vec2::new(want / have, 1.0) } else { Vec2::new(1.0, have / want) } / (1.0 + zoom);
                let uv = Rect::from_center_size(Pos2::new(0.5, 0.5), part);
                egui::Image::new(tex).uv(uv).corner_radius(corners).tint(Color32::WHITE.gamma_multiply(come)).paint_at(ui, r);
            }
        }
    }

    fn no_picture(&self, ui: &egui::Ui, pal: &Palette, r: Rect) {
        theme::sparkle(ui.painter(), r.center(), (r.height() * 0.2).min(26.0), 0.2, pal.accent, pal.ink);
    }

    fn shown(&self) -> Vec<Story> {
        self.stories.iter().filter(|s| self.filter == 0 || (self.filter == 1) == (s.kind == Kind::Update)).cloned().collect()
    }
}

fn when(date: &str) -> String {
    match days_ago(date) {
        0 => t("Today").to_owned(),
        n @ 1..=30 => tf("{}d ago", &[&n]),
        _ => date.to_owned(),
    }
}

/// Text in at most so many lines, with dots where it was cut.
fn lines(p: &egui::Painter, text: &str, font: egui::FontId, colour: Color32, width: f32, rows: usize) -> Arc<Galley> {
    let mut job = LayoutJob::single_section(text.to_owned(), TextFormat::simple(font, colour));
    job.wrap.max_width = width;
    job.wrap.max_rows = rows;
    p.ctx().fonts(|f| f.layout_job(job))
}

/// A small label; returns its right side.
fn tag(p: &egui::Painter, pal: &Palette, at: Pos2, story: &Story) -> f32 {
    let update = story.kind == Kind::Update;
    let word = if update { tf("Update {}", &[&story.version]) } else { t("News").to_owned() };
    let g = p.layout_no_wrap(word, bold(11.5), if update { pal.accent_fg } else { pal.ink });
    let r = Rect::from_min_size(at, Vec2::new(g.size().x + 14.0, 20.0));
    p.rect(r, pal.cr(10.0), if update { pal.accent } else { pal.paper }, Stroke::new(1.4_f32, pal.ink), StrokeKind::Inside);
    p.galley(r.center() - g.size() / 2.0, g, pal.ink);
    r.right()
}

impl LauncherApp {
    /// The headline beside the window buttons. It changes every few seconds; a click opens the page.
    pub(super) fn render_headline(&mut self, ui: &mut egui::Ui, pal: &Palette, room: Rect) {
        if !self.cfg.news || !self.cfg.welcomed || self.tab == Tab::News || self.news.stories.is_empty() || room.width() < 50.0 {
            return;
        }
        let ctx = ui.ctx().clone();
        let turns = self.cfg.news_turn != 0;
        let turn_every = [9.0e9, 4.0, 7.0, 15.0][usize::from(self.cfg.news_turn.min(3))];
        let wanted: Vec<Story> = self.news.stories.iter().filter(|s| self.cfg.news_about == 0 || (self.cfg.news_about == 1) == (s.kind == Kind::Update)).take(4).cloned().collect();
        let many = wanted.len();
        if many == 0 {
            return;
        }
        let clock = if turns { self.news.began.elapsed().as_secs_f32() / turn_every } else { 0.0 };
        let story = wanted[clock as usize % many].clone();
        let words = room.width() >= 150.0;
        let r = Rect::from_min_max(Pos2::new(room.right() - if words { room.width().min(318.0) } else { 50.0 }, room.top()), room.max);
        let resp = ui.interact(r, ui.id().with("headline"), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
        let hot = ctx.animate_bool_with_time(resp.id.with("hot"), resp.hovered(), 0.12);
        let cr = pal.cr(11.0);
        let face = r.translate(Vec2::new(0.0, -hot));
        ui.painter().rect_filled(r.translate(Vec2::new(0.0, 2.0)), cr, pal.ink);
        ui.painter().rect(face, cr, pal.paper_light.lerp_to_gamma(pal.paper_deep, hot), Stroke::new(pal.line, pal.ink), StrokeKind::Inside);
        // each headline slides in from below
        let turn = clock.fract() * turn_every;
        let come = if self.cfg.mascot_animated && clock >= 1.0 { (turn / 0.3).min(1.0) } else { 1.0 };
        let slide = (1.0 - come).powi(3) * 12.0;
        let picture = Rect::from_min_size(face.min + Vec2::splat(4.0), Vec2::new(if words { 58.0 } else { face.width() - 8.0 }, face.height() - 8.0));
        self.news.paint(ui, pal, &story, picture, pal.cr(8.0), hot * 0.12);
        let fresh = self.news.stories.first().is_some_and(|s| s.id != self.cfg.news_seen);
        if words {
            let x = picture.right() + 9.0;
            let width = face.right() - x - if fresh { 24.0 } else { 12.0 };
            let p = ui.painter().with_clip_rect(face.shrink(2.0));
            let small = if story.kind == Kind::Update { tf("Update {}", &[&story.version]) } else { t("Minecraft news").to_owned() };
            let small = lines(&p, &format!("{small}  ·  {}", when(&story.date)), bold(10.5), pal.ink_soft, width, 1);
            let big = lines(&p, &story.title, bold(13.0), pal.ink, width, 1);
            let top = face.center().y - (small.size().y + big.size().y) / 2.0 + slide;
            let below = top + small.size().y;
            p.galley(Pos2::new(x, top), small, pal.ink);
            p.galley(Pos2::new(x, below), big, pal.ink);
        }
        if fresh {
            // not looked at yet
            ui.painter().circle(Pos2::new(face.right() - 12.0, if words { face.center().y } else { face.top() + 6.0 }), 4.5, pal.accent, Stroke::new(1.5_f32, pal.ink));
        }
        if turns {
            let wait = if come < 1.0 { 0.016 } else { (turn_every - turn).max(0.02) };
            ctx.request_repaint_after(Duration::from_secs_f32(wait));
        }
        if resp.clicked() {
            self.open_news();
        }
    }

    /// She is on the page itself while there is nothing to read.
    pub(super) fn news_pose_taken(&self) -> bool {
        self.news.open.is_none() && self.news.shown().is_empty()
    }

    pub(super) fn open_news(&mut self) {
        if self.tab != Tab::News {
            self.news.came_from = self.tab;
        }
        self.news.open = None;
        self.open_tab(Tab::News);
        if let Some(s) = self.news.stories.first().filter(|s| s.id != self.cfg.news_seen) {
            self.cfg.news_seen = s.id.clone();
            self.cfg.save();
        }
    }

    pub(super) fn render_news_tab(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let ctx = ui.ctx().clone();
        if let Some(story) = self.news.open.clone() {
            self.render_story(ui, pal, &story);
            return;
        }
        let head = ui.max_rect();
        heading(ui, pal, "Minecraft news");
        let mut side = ui.new_child(UiBuilder::new().max_rect(Rect::from_min_size(head.min, Vec2::new(head.width(), 38.0))).layout(egui::Layout::right_to_left(egui::Align::Center)));
        if button(&mut side, pal, "Back", true).clicked() {
            self.open_tab(self.news.came_from);
        }
        if button(&mut side, pal, if self.news.asking { "Loading..." } else { "Refresh" }, !self.news.asking).clicked() {
            self.news.ask(&ctx);
        }
        ui.add_space(4.0);
        segmented(ui, pal, 330.0, &["All", "Game updates", "News"], &mut self.news.filter);
        ui.add_space(10.0);

        let stories = self.news.shown();
        if stories.is_empty() {
            let word = if self.news.failed { "Couldn't load the news. Check your internet." } else if self.news.asking { "Loading..." } else { "Nothing here yet" };
            label(ui, pal, word);
            let room = ui.available_rect_before_wrap().shrink2(Vec2::new(40.0, 10.0));
            self.render_pose(ui, pal, "news", if self.news.failed { "nap" } else { "read" }, room);
            return;
        }
        let mut open = None;
        ScrollArea::vertical().id_salt(("news", self.news.filter)).auto_shrink([false, false]).show(ui, |ui| {
            ui.spacing_mut().item_spacing.y = 0.0;
            let full = ui.available_width() - 12.0;
            // ---- the newest, big
            let first = &stories[0];
            let (r, resp) = ui.allocate_exact_size(Vec2::new(full, 196.0), Sense::click());
            let (face, hot) = self.story_card(ui, pal, r, &resp);
            let picture = Rect::from_min_size(face.min + Vec2::splat(9.0), Vec2::new(((face.height() - 18.0) * WIDE).min(face.width() * 0.52), face.height() - 18.0));
            self.news.paint(ui, pal, first, picture, pal.cr(11.0), hot * 0.06);
            let p = ui.painter();
            let (x, width) = (picture.right() + 18.0, face.right() - picture.right() - 34.0);
            let right = tag(p, pal, Pos2::new(x, face.top() + 16.0), first);
            p.text(Pos2::new(right + 9.0, face.top() + 26.0), Align2::LEFT_CENTER, when(&first.date), bold(12.0), pal.ink_soft);
            let title = lines(p, &first.title, black(21.0), pal.ink, width, 2);
            let below = face.top() + 44.0 + title.size().y + 7.0;
            p.galley(Pos2::new(x, face.top() + 44.0), title, pal.ink);
            let rows = (((face.bottom() - 12.0 - below) / 18.0) as usize).max(1);
            p.galley(Pos2::new(x, below), lines(p, &first.text, body(13.5), pal.ink_soft, width, rows), pal.ink);
            if resp.clicked() {
                open = Some(first.clone());
            }
            ui.add_space(12.0);

            // ---- the others
            let gap = 12.0;
            let columns = (full / 265.0).floor().clamp(2.0, 5.0);
            let w = (full - gap * (columns - 1.0)) / columns;
            let h = (w - 14.0) / WIDE + 95.0;
            for row in stories[1..].chunks(columns as usize) {
                let (line, _) = ui.allocate_exact_size(Vec2::new(full, h), Sense::hover());
                if ui.is_rect_visible(line.expand(h)) {
                    for (i, s) in row.iter().enumerate() {
                        let r = Rect::from_min_size(line.min + Vec2::new(i as f32 * (w + gap), 0.0), Vec2::new(w, h));
                        let resp = ui.interact(r, ui.id().with(("story", &s.id)), Sense::click());
                        let (face, hot) = self.story_card(ui, pal, r, &resp);
                        let picture = Rect::from_min_size(face.min + Vec2::splat(7.0), Vec2::new(w - 14.0, (w - 14.0) / WIDE));
                        self.news.paint(ui, pal, s, picture, pal.cr(9.0), hot * 0.08);
                        let p = ui.painter();
                        let y = picture.bottom() + 7.0;
                        let right = tag(p, pal, Pos2::new(face.left() + 10.0, y), s);
                        p.text(Pos2::new(right + 8.0, y + 10.0), Align2::LEFT_CENTER, when(&s.date), bold(11.5), pal.ink_soft);
                        p.galley(Pos2::new(face.left() + 11.0, y + 25.0), lines(p, &s.title, bold(14.0), pal.ink, w - 22.0, 2), pal.ink);
                        if resp.clicked() {
                            open = Some(s.clone());
                        }
                    }
                }
                ui.add_space(gap);
            }
        });
        if let Some(s) = open {
            self.news.open = Some(s);
            self.news.opened = Instant::now();
        }
    }

    /// The card under a story; it rises to the mouse. Returns where it is now, and how much the mouse is on it.
    fn story_card(&self, ui: &egui::Ui, pal: &Palette, r: Rect, resp: &egui::Response) -> (Rect, f32) {
        let hot = ui.ctx().animate_bool_with_time(resp.id.with("hot"), resp.hovered(), 0.14);
        if resp.hovered() {
            ui.ctx().set_cursor_icon(egui::CursorIcon::PointingHand);
        }
        let r = Rect::from_min_max(r.min + Vec2::new(0.0, 3.0), r.max - Vec2::new(0.0, 4.0));
        let face = r.translate(Vec2::new(0.0, -2.5 * hot));
        if hot > 0.0 {
            ui.painter().rect_filled(r.translate(Vec2::new(0.0, 3.0 * hot)), pal.cr(14.0), pal.ink);
        }
        ui.painter().rect(face, pal.cr(14.0), pal.paper_light, Stroke::new(pal.line, pal.ink), StrokeKind::Inside);
        (face, hot)
    }

    /// One story: its picture, its words, and for an update everything that changed.
    fn render_story(&mut self, ui: &mut egui::Ui, pal: &Palette, story: &Story) {
        if let (Some(n), Some(f)) = (&story.notes, &self.news.fetcher) {
            if !self.news.notes.contains_key(n) {
                f.notes(n);
                self.news.notes.insert(n.clone(), Some(Vec::new())); // on its way
            }
        }
        let mut back = ui.input(|i| i.key_pressed(egui::Key::Escape) || i.pointer.button_pressed(egui::PointerButton::Extra1));
        ui.horizontal(|ui| {
            back |= button(ui, pal, "Back", true).clicked();
            if let Some(link) = &story.link {
                if accent_button(ui, pal, "Read on minecraft.net", true).clicked() {
                    logbook::info("News", format!("Opened {link}"));
                    win::open_path(std::path::Path::new(link));
                }
            }
        });
        if back {
            self.news.open = None;
            return;
        }
        ui.add_space(8.0);
        // comes up from below
        let come = if self.cfg.mascot_animated { (self.news.opened.elapsed().as_secs_f32() / 0.24).min(1.0) } else { 1.0 };
        if come < 1.0 {
            ui.ctx().request_repaint();
        }
        ui.multiply_opacity(come);
        ScrollArea::vertical().id_salt(("story", &story.id)).auto_shrink([false, false]).show(ui, |ui| {
            ui.add_space((1.0 - come).powi(3) * 22.0);
            #[cfg(feature = "shots")]
            if ui.ctx().screen_rect().width() < 1010.0 && self.news.opened.elapsed().as_secs() < 90 {
                ui.scroll_with_delta(Vec2::new(0.0, -60.0)); // a picture from further down
            }
            let w = (ui.available_width() - 12.0).min(820.0);
            let (r, _) = ui.allocate_exact_size(Vec2::new(w, (w / WIDE).min(ui.ctx().screen_rect().height() * 0.46)), Sense::hover());
            self.news.paint(ui, pal, story, r, pal.cr(14.0), 0.0);
            ui.painter().rect_stroke(r, pal.cr(14.0), Stroke::new(pal.line + 0.4, pal.ink), StrokeKind::Inside);
            ui.add_space(12.0);
            let (line, _) = ui.allocate_exact_size(Vec2::new(w, 22.0), Sense::hover());
            let right = tag(ui.painter(), pal, line.min, story);
            ui.painter().text(Pos2::new(right + 9.0, line.top() + 10.0), Align2::LEFT_CENTER, when(&story.date), bold(12.5), pal.ink_soft);
            ui.add_space(4.0);
            ui.set_max_width(w);
            let say = |ui: &mut egui::Ui, words: &str, font: egui::FontId, colour: Color32| {
                ui.add(Label::new(RichText::new(words).font(font).color(colour)).wrap());
            };
            say(ui, &story.title, black(27.0), pal.ink);
            ui.add_space(6.0);
            let parts = story.notes.as_ref().and_then(|n| self.news.notes.get(n));
            match parts {
                Some(Some(parts)) if !parts.is_empty() => {
                    for part in parts {
                        match part {
                            Part::Head(n, words) => {
                                ui.add_space(if *n <= 1 { 14.0 } else { 9.0 });
                                say(ui, words, black(match n { 0 | 1 => 21.0, 2 => 17.5, _ => 15.5 }), pal.ink);
                                ui.add_space(2.0);
                            }
                            Part::Text(words) => say(ui, words, body(14.5), pal.ink),
                            Part::Point(deep, words) => {
                                let inset = 8.0 + 18.0 * f32::from(deep.saturating_sub(1));
                                ui.horizontal_top(|ui| {
                                    ui.add_space(inset);
                                    let (dot, _) = ui.allocate_exact_size(Vec2::new(6.0, 18.0), Sense::hover());
                                    ui.painter().circle_filled(dot.center() + Vec2::new(0.0, 1.0), if *deep > 1 { 2.0 } else { 3.0 }, pal.accent);
                                    ui.vertical(|ui| say(ui, words, body(14.0), pal.ink));
                                });
                            }
                        }
                    }
                }
                other => {
                    say(ui, &story.text, body(15.5), pal.ink);
                    ui.add_space(8.0);
                    match other {
                        Some(Some(_)) => label(ui, pal, "Loading..."),
                        Some(None) => label(ui, pal, "Couldn't load the news. Check your internet."),
                        None => {}
                    }
                }
            }
            ui.add_space(24.0);
        });
    }

    /// Pictures of every state for the tests.
    #[cfg(feature = "shots")]
    pub(super) fn news_for_pictures(&mut self, filter: usize, story: Option<Kind>) {
        self.news.filter = filter;
        self.news.open = story.and_then(|k| self.news.stories.iter().find(|s| s.kind == k).cloned());
    }
    #[cfg(feature = "shots")]
    pub(super) fn news_ready(&self) -> bool {
        self.news.failed || !self.news.stories.is_empty()
    }
}
