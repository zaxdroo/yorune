//! The layout with the tabs down the left side: a new launcher at the very top, then the tabs, and her below them.
use super::*;

pub(super) const SIDE_W: f32 = 212.0;
const ROW_H: f32 = 37.0;

const TABS: [(Tab, &str); 11] = [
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

impl LauncherApp {
    pub(super) fn render_sidebar(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let ctx = ui.ctx().clone();
        let full = ui.max_rect();
        self.drag_area(ui, &ctx, full);
        ui.painter().rect_filled(full, CornerRadius::ZERO, pal.paper_deep);
        ui.painter().vline(full.right() - pal.line * 0.5, full.y_range(), Stroke::new(pal.line, pal.ink));

        let left = full.left() + 14.0;
        let width = full.width() - 28.0;
        let mut y = full.top() + 14.0;
        y += self.render_download(ui, pal, Rect::from_min_size(Pos2::new(left, y), Vec2::new(width, 60.0)));

        // ---- the name
        let w = width - 26.0;
        let name = Rect::from_min_size(Pos2::new(left + 6.0, y + 6.0), Vec2::new(w, w / self.art.wordmark.aspect_ratio()));
        theme::image_tinted(ui.painter(), &self.art.wordmark, name, pal.ink);
        y = name.bottom() + 16.0;

        // ---- the tabs; the dark marker glides to the open one
        let listed = TABS.iter().position(|x| x.0 == self.tab); // the news page is not in the list
        let at = listed.unwrap_or(0);
        let top = y;
        let time = if self.cfg.mascot_animated { 0.2 } else { 0.0 };
        let mark = ctx.animate_value_with_time(ui.id().with("mark"), at as f32, time);
        let row = |i: f32| Rect::from_min_size(Pos2::new(left, top + i * (ROW_H + 2.0)), Vec2::new(width, ROW_H));
        // it stretches a little while it moves
        let stretch = (at as f32 - mark).abs().min(1.0) * 5.0;
        if listed.is_some() {
            ui.painter().rect_filled(row(mark).expand2(Vec2::new(-stretch * 0.4, stretch * 0.5)), pal.cr(13.0), pal.ink);
        }
        for (i, (tab, name)) in TABS.into_iter().enumerate() {
            let r = row(i as f32);
            let resp = ui.interact(r, ui.id().with(name), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
            let near = if listed.is_some() { (1.0 - (i as f32 - mark).abs()).clamp(0.0, 1.0) } else { 0.0 };
            let hover = ctx.animate_bool_with_time(resp.id, resp.hovered() && self.tab != tab, 0.12);
            if hover > 0.0 {
                ui.painter().rect_filled(r, pal.cr(13.0), pal.paper.gamma_multiply(hover * 0.9));
            }
            let fg = pal.ink.lerp_to_gamma(pal.paper, near);
            let shift = hover * 3.0 + near * 2.0;
            theme::tab_icon(ui.painter(), name, Pos2::new(r.left() + 20.0 + shift, r.center().y), fg, hover, pal.accent);
            let word = t(name);
            let font = theme::fit(ui.painter(), word, bold(14.5), r.width() - 62.0);
            ui.painter().text(Pos2::new(r.left() + 40.0 + shift, r.center().y), Align2::LEFT_CENTER, word, font, fg);
            if tab == Tab::Updates && self.newer.release.is_some() {
                let c = Pos2::new(r.right() - 16.0, r.center().y);
                let beat = if self.cfg.mascot_animated { (ctx.input(|i| i.time) * 4.0).sin() as f32 } else { 0.0 };
                ui.painter().circle(c, 5.0 + beat * 0.8, pal.accent, Stroke::new(1.6_f32, pal.ink));
            }
            if resp.clicked() {
                self.open_tab(tab);
            }
        }
        y = row(TABS.len() as f32).top() + 6.0;

        // ---- how the game is doing
        let line = Rect::from_min_max(Pos2::new(left, full.bottom() - 40.0), Pos2::new(left + width, full.bottom() - 12.0));
        let game = self.game_name();
        let (dot, word) = if self.dll_loaded {
            (pal.status_ok, t("Yorune is running").to_owned())
        } else if self.mc_pid.is_some() || !self.others.is_empty() {
            (pal.status_warn, tf("{} is open", &[&game]))
        } else {
            (pal.ink_soft, tf("{} is closed", &[&game]))
        };
        ui.painter().circle_filled(Pos2::new(line.left() + 10.0, line.center().y), 4.5, dot);
        let font = theme::fit(ui.painter(), &word, bold(12.5), width - 28.0);
        ui.painter().text(Pos2::new(line.left() + 22.0, line.center().y), Align2::LEFT_CENTER, word, font, pal.ink_soft);

        // ---- her, doing what the page is about; asleep when nothing has happened for a while
        let room = Rect::from_min_max(Pos2::new(left - 6.0, y), Pos2::new(left + width + 6.0, line.top() - 4.0));
        let asleep = self.last_touch.elapsed() > Duration::from_secs(75);
        let pose = match self.tab {
            // where you stand on the page yourself, she sits here
            Tab::Launch if !self.has_character() || self.busy => None,
            Tab::Updates | Tab::Credits => None,
            Tab::Builds if self.update.is_some() => None,
            Tab::Modules if self.modules_page.nothing_found => None,
            _ if !self.cfg.side_mascot => None,
            _ if asleep && self.cfg.mascot_naps => Some("nap"),
            Tab::Launch => Some("play"),
            Tab::Skins if self.character.shown("").is_none() && self.character.owned.is_empty() => None,
            Tab::Skins => Some("paint"),
            Tab::Locker => Some("play"),
            Tab::Modules => Some("play"),
            Tab::Builds => Some("box"),
            Tab::Theme => Some("paint"),
            Tab::Create => Some("wrench"),
            Tab::News if self.news_pose_taken() => None,
            Tab::Logs | Tab::News => Some("read"),
            Tab::Settings => Some("box"),
        };
        if let Some(pose) = pose.filter(|_| room.height() > 110.0) {
            self.render_pose(ui, pal, "side", pose, room);
        }
    }

    /// A newer launcher: the button to get it, at the top left. Returns the height it takes up.
    fn render_download(&mut self, ui: &mut egui::Ui, pal: &Palette, r: Rect) -> f32 {
        let ctx = ui.ctx().clone();
        let release = self.newer.release.clone();
        let show = release.is_some();
        // the rest moves down to make room for it
        let open = ctx.animate_bool_with_time(ui.id().with("download"), show, if self.cfg.mascot_animated { 0.3 } else { 0.0 });
        let Some(release) = release else { return (r.height() + 8.0) * open };
        let space = (r.height() + 8.0) * open;
        let getting = self.newer.progress;
        let resp = ui.interact(r, ui.id().with("get"), if getting.is_none() { Sense::click() } else { Sense::hover() });
        let hover = ctx.animate_bool_with_time(resp.id, resp.hovered() && getting.is_none(), 0.12);
        let press = ctx.animate_bool_with_time(resp.id.with("press"), resp.is_pointer_button_down_on(), 0.06);
        let time = ctx.input(|i| i.time) as f32;
        let wiggle = if self.cfg.mascot_animated && getting.is_none() { (time * 5.0).sin() * ((time * 0.7).sin().max(0.86) - 0.86) * 26.0 } else { 0.0 };
        let p = ui.painter().with_clip_rect(Rect::from_min_max(r.min - Vec2::splat(6.0), Pos2::new(r.right() + 6.0, r.top() + space + 2.0)));
        let face = r.translate(Vec2::new(wiggle, press * 4.0));
        let cr = pal.cr(15.0);
        p.rect_filled(r.translate(Vec2::new(wiggle, 4.0)), cr, pal.ink);
        p.rect(face, cr, if getting.is_some() { pal.paper_light } else { pal.accent.lerp_to_gamma(pal.accent_light, hover) }, Stroke::new((pal.line + 0.4).max(2.0), pal.ink), StrokeKind::Inside);
        if let Some(done) = getting {
            let fill = Rect::from_min_size(face.min, Vec2::new((face.width() * done).max(30.0), face.height())).shrink(2.0);
            p.rect_filled(fill, cr, pal.accent);
        }
        let c = Pos2::new(face.left() + 26.0, face.center().y);
        let hop = if self.cfg.mascot_animated { (time * 3.4).sin() * 2.0 } else { 0.0 };
        let s = Stroke::new(2.6_f32, pal.accent_fg);
        let tip = c + Vec2::new(0.0, 3.0 + hop);
        for (a, b) in [(tip - Vec2::new(0.0, 11.0), tip), (tip - Vec2::new(5.0, 5.0), tip), (tip - Vec2::new(-5.0, 5.0), tip), (c + Vec2::new(-8.0, 10.0), c + Vec2::new(8.0, 10.0))] {
            p.line_segment([a, b], s);
        }
        let (big, small) = match getting {
            Some(d) if d >= 1.0 => (t("Restarting...").to_owned(), String::new()),
            Some(d) => (format!("{:.0}%", d * 100.0), t("Downloading").to_owned()),
            None => (tf("Get {}", &[&release.version]), t("New version").to_owned()),
        };
        let x = face.left() + 48.0;
        let room = face.right() - x - 10.0;
        let both = !small.is_empty();
        p.text(Pos2::new(x, face.center().y - if both { 8.0 } else { 0.0 }), Align2::LEFT_CENTER, &big, theme::fit(&p, &big, black(16.5), room), pal.accent_fg);
        p.text(Pos2::new(x, face.center().y + 11.0), Align2::LEFT_CENTER, &small, theme::fit(&p, &small, bold(12.0), room), pal.accent_fg);
        ctx.request_repaint_after(Duration::from_millis(33));
        if resp.on_hover_cursor(egui::CursorIcon::PointingHand).clicked() && getting.is_none() && !self.busy {
            self.get_newer(&ctx, release);
        }
        space
    }

    /// Opens another page; the new one slides in.
    pub(super) fn open_tab(&mut self, tab: Tab) {
        if tab == Tab::Settings {
            self.open_settings(None); // a click on the tab always shows the tiles
        }
        if self.tab != tab {
            self.tab = tab;
            self.tab_since = Instant::now();
        }
    }

    /// Draws one of her poses standing on the bottom of `room`, as big as fits. `place` tells several spots apart.
    pub(super) fn render_pose(&mut self, ui: &mut egui::Ui, pal: &Palette, place: &'static str, name: &'static str, room: Rect) {
        let ctx = ui.ctx().clone();
        let animate = self.cfg.mascot_animated;
        let now = Instant::now();
        let clock = self.mascot.start.elapsed().as_secs_f32();
        let state = self.poses.entry(place).or_insert(Posing { name, since: now, poked: None, blink_at: now + Duration::from_secs(2), blinks: 0 });
        if state.name != name {
            *state = Posing { name, since: now, poked: None, ..*state };
        }
        let drawing = self.art.pose(&ctx, pal.accent_rgb, name);
        let k = (room.width() / drawing.size.x).min(room.height() / drawing.size.y);
        let size = drawing.size * k;
        let spot = Rect::from_min_size(Pos2::new(room.center().x - size.x / 2.0, room.bottom() - size.y), size);
        if pal.is_dark {
            // her black hair needs something light behind it
            ui.painter().rect_filled(spot.expand2(Vec2::new(8.0, 6.0)).intersect(room.expand(6.0)), pal.cr(18.0), Color32::from_rgb(0xF1, 0xEC, 0xE0));
        }
        let resp = ui.interact(spot, ui.id().with(("pose", place)), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
        if resp.clicked() {
            state.poked = Some(now);
        }
        let (mut sx, mut sy, mut lift, mut angle) = (1.0, 1.0, 0.0, 0.0);
        if animate {
            // pops up with a bounce when the pose changes
            let e = state.since.elapsed().as_secs_f32() / 0.42;
            if e < 1.0 {
                let grow = 1.0 - (1.0 - e).powi(3) * (e * 9.0).cos();
                sx *= 0.7 + 0.3 * grow;
                sy *= 0.55 + 0.45 * grow;
            }
            // breathes, and sways a little
            let breath = (clock * if name == "nap" { 1.1 } else { 1.8 }).sin();
            sy *= 1.0 + breath * 0.011;
            sx *= 1.0 - breath * 0.005;
            if !matches!(name, "nap" | "lounge" | "box") {
                angle += (clock * 0.9).sin() * 0.012;
            }
            if resp.hovered() {
                angle += (clock * 7.0).sin() * 0.012;
            }
            if name == "leap" {
                lift += (clock * 6.5).sin().abs() * size.y * 0.05;
            }
            if let Some(e) = state.poked.map(|t| t.elapsed().as_secs_f32() / 0.45).filter(|e| *e < 1.0) {
                let hop = (e * std::f32::consts::PI).sin();
                lift += hop * size.y * 0.09;
                let squash = (e * std::f32::consts::TAU).sin() * (1.0 - e) * 0.09;
                sy *= 1.0 + squash;
                sx *= 1.0 - squash * 0.7;
            }
        }
        if now >= state.blink_at + Duration::from_millis(130) {
            state.blinks = state.blinks.wrapping_add(1);
            // now and then twice in a row
            let wait = if state.blinks % 5 == 0 { 170 } else { 1700 + u64::from(state.blinks.wrapping_mul(2_654_435_761) >> 20) % 2600 };
            state.blink_at = now + Duration::from_millis(wait);
        }
        let shut = animate && (now >= state.blink_at || state.poked.is_some_and(|t| t.elapsed().as_millis() < 420));
        let her = Rect::from_min_max(Pos2::new(spot.center().x - size.x * sx / 2.0, spot.bottom() - lift - size.y * sy), Pos2::new(spot.center().x + size.x * sx / 2.0, spot.bottom() - lift));
        drawing.paint(ui.painter(), her, angle, shut);
        if animate && name == "nap" {
            // z z z
            for i in 0..3 {
                let e = (clock * 0.35 + i as f32 / 3.0).fract();
                let at = Pos2::new(her.left() + size.x * (0.42 + 0.1 * e) + (e * 7.0).sin() * 4.0, her.top() + 6.0 - e * 30.0);
                let fade = (e * std::f32::consts::PI).sin();
                ui.painter().text(at, Align2::CENTER_CENTER, "z", black(10.0 + 8.0 * e), pal.ink.gamma_multiply(fade));
            }
        }
        ctx.request_repaint_after(Duration::from_millis(if state.since.elapsed().as_millis() < 500 || state.poked.is_some_and(|t| t.elapsed().as_millis() < 500) { 16 } else { 33 }));
    }
}

/// One spot where she stands: which pose, since when, and her eyes.
#[derive(Clone, Copy)]
pub(super) struct Posing {
    name: &'static str,
    since: Instant,
    poked: Option<Instant>,
    blink_at: Instant,
    blinks: u32,
}
