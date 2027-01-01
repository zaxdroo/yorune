//! The Locker: emotes for the wheel in the game, things to wear, and other ways to move. You try them on here.
use super::*;
use crate::character::Skin;
use crate::locker::{self, Picks, Show, DATA, PAGE, SLOTS};
use eframe::egui::{TextureHandle, TextureOptions};

/// The parts of the page. 0: emotes, 1 to 9: things to wear (a place in KINDS, and one more), 10: ways to move.
const MOVES: usize = 10;
const PARTS: [(&str, usize); 11] = [("Emotes", 0), ("Wings", 1), ("Head", 2), ("Face", 7), ("On the back", 3), ("Tail", 4), ("Hands", 8), ("Feet", 9), ("Pet", 6), ("Aura", 5), ("Moves", MOVES)];

pub(super) struct LockerPage {
    pub(super) picks: Picks,
    part: usize,
    /// the place on the wheel that the next emote goes to
    slot: usize,
    /// waiting for a key
    asking: bool,
    /// what you last clicked or point at, and since when
    playing: Option<(usize, Instant)>,
    pictures: HashMap<(usize, usize, String, u32, bool), TextureHandle>,
    live: HashMap<&'static str, TextureHandle>,
    /// the big one turns to show what it is about
    yaw: f32,
    by_hand: f32,
    seen: Instant,
    /// the chosen and the one under the mouse, for the words below the big picture
    about: Option<(&'static str, &'static str)>,
    /// the file as we know it, when we last looked at it, and which skins the game has
    file: Option<std::time::SystemTime>,
    looked: Instant,
    handed: Option<u32>,
}

impl LockerPage {
    pub fn new() -> Self {
        Self { picks: Picks::load(), part: 0, slot: 0, asking: false, playing: None, pictures: HashMap::new(), live: HashMap::new(), yaw: 0.42, by_hand: 0.0, seen: Instant::now(), about: None, file: Picks::written(), looked: Instant::now(), handed: None }
    }
    /// What was changed in the game shows up here, and the game gets your skins.
    pub(super) fn follow(&mut self, character: &crate::character::Character) {
        #[cfg(not(feature = "shots"))]
        {
            if self.handed != Some(character.turn) {
                self.handed = Some(character.turn);
                locker::hand_over(&character.owned.iter().map(|o| (o.name.as_str(), &o.skin)).collect::<Vec<_>>());
            }
            if self.looked.elapsed().as_millis() < 900 {
                return;
            }
            self.looked = Instant::now();
            let when = Picks::written();
            // not while it is being written
            if when != self.file && when.and_then(|w| w.elapsed().ok()).is_none_or(|age| age.as_millis() > 300) {
                self.file = when;
                self.picks = Picks::load();
            }
        }
        #[cfg(feature = "shots")]
        let _ = (character, self.looked, self.file, self.handed);
    }
    pub(super) fn keep(&mut self) {
        self.picks.save();
        self.file = Picks::written();
    }
    #[cfg(feature = "shots")]
    pub(super) fn show_for_pictures(&mut self, part: usize, emote: usize) {
        self.part = part;
        if self.playing.is_none_or(|p| p.0 != emote) {
            self.playing = Some((emote, Instant::now()));
        }
        self.picks = Picks::default();
        if std::env::var_os("YORUNE_SHOTS_MORE").is_some() {
            self.picks.slots = std::array::from_fn(|i| DATA.emotes[i * 3 + 9].name.to_owned());
            for (k, n) in [(0, "Galaxy wings"), (1, "Flower crown"), (6, "Heart glasses"), (7, "Boxing gloves"), (8, "Bunny slippers"), (5, "Penguin")] {
                self.picks.worn[k] = n.into();
            }
            return;
        }
        for (k, n) in [(0, "Dragon wings"), (1, "Golden crown"), (3, "Nemu's cat tail"), (5, "Little Nemu")] {
            self.picks.worn[k] = n.into();
        }
    }
}

/// What the tile shows, in one still moment.
struct Still {
    pose: locker::Pose,
    worn: Option<usize>,
    effect: Option<(usize, f32)>,
    yaw: f32,
    /// how many pixels of the skin fit from top to bottom
    tall: f32,
    middle: f32,
    body: bool,
    air: bool,
    time: f32,
}

fn key_word(key: u8) -> String {
    match key {
        b'0'..=b'9' | b'A'..=b'Z' => char::from(key).to_string(),
        0x70..=0x87 => format!("F{}", key - 0x6F),
        0x09 => "Tab".into(),
        0x21 => "Page Up".into(),
        0x22 => "Page Down".into(),
        0x23 => "End".into(),
        0x24 => "Home".into(),
        0x2D => "Insert".into(),
        0xBA => ";".into(),
        0xBB => "=".into(),
        0xBC => ",".into(),
        0xBD => "-".into(),
        0xBE => ".".into(),
        0xBF => "/".into(),
        0xC0 => "`".into(),
        0xDB => "[".into(),
        0xDC => "\\".into(),
        0xDD => "]".into(),
        0xDE => "'".into(),
        _ => format!("#{key}"),
    }
}
/// Keys the game needs itself, or that make no sense to hold.
fn taken(key: i64) -> bool {
    matches!(key, 0x0D | 0x1B | 0x20 | 0x25..=0x28 | 0x31..=0x39) || b"WASDETQBF".contains(&(key as u8)) && key < 0x5B
}

impl LauncherApp {
    /// A picture of you that changes all the time, drawn into `room`. The place `middle` of the body is at `at`.
    #[allow(clippy::too_many_arguments)]
    pub(super) fn live_picture(&mut self, ui: &egui::Ui, name: &'static str, room: Rect, at: Pos2, mut show: Show) {
        let ctx = ui.ctx();
        let k = ctx.pixels_per_point();
        let (w, h) = (((room.width() * k) as usize).clamp(8, 1600), ((room.height() * k) as usize).clamp(8, 1600));
        show.unit *= k;
        show.line *= k;
        show.spot = [(at.x - room.left()) * k, (at.y - room.top()) * k];
        let img = egui::ColorImage::from_rgba_unmultiplied([w, h], &locker::draw(w, h, &show));
        let tex = match self.locker.live.get_mut(name) {
            Some(t) => {
                t.set(img, TextureOptions::LINEAR);
                t.clone()
            }
            None => {
                let t = ctx.load_texture(format!("live {name}"), img, TextureOptions::LINEAR);
                self.locker.live.insert(name, t.clone());
                t
            }
        };
        theme::image(ui.painter(), &tex, Rect::from_min_size(room.min, Vec2::new(w as f32, h as f32) / k));
    }

    fn outline(pal: &Palette) -> [u8; 4] {
        if pal.is_dark { [0x0C, 0x0A, 0x08, 255] } else { pal.ink.to_array() }
    }

    fn still(part: usize, i: usize) -> Still {
        let stand = { let mut p = [0.0; 24]; (p[14], p[17]) = (4.0, -4.0); p };
        let plain = Still { pose: stand, worn: None, effect: None, yaw: 0.42, tall: 42.0, middle: 17.5, body: true, air: false, time: 0.35 };
        match part {
            0 => { let c = &DATA.emotes[i].clip; let t = c.length * c.best; let pose = locker::pose(c, t); Still { pose, effect: c.effect.map(|e| (e, t + 0.5)), tall: 46.0, middle: 1.5 + locker::middle(&pose), ..plain } }
            MOVES => { let c = &DATA.walks[i].clips[2]; Still { pose: locker::pose(c, 0.0), yaw: 0.9, tall: 44.0, ..plain } }
            _ if DATA.models[i].name == "Balloons" => Still { worn: Some(i), yaw: 2.72, tall: 46.0, middle: 22.0, ..plain },
            _ if DATA.models[i].name == "Peacock tail" => Still { worn: Some(i), yaw: 2.9, tall: 46.0, middle: 18.0, ..plain },
            _ => match DATA.models[i].kind {
                0 => Still { worn: Some(i), yaw: 2.9, tall: 50.0, middle: 18.0, ..plain },
                1 => Still { worn: Some(i), yaw: 0.5, tall: 27.0, middle: 30.5, ..plain },
                2 => Still { worn: Some(i), yaw: 2.72, tall: 32.0, middle: 17.0, ..plain },
                3 => Still { worn: Some(i), yaw: 2.3, tall: 30.0, middle: 13.5, ..plain },
                4 => Still { worn: Some(i), tall: 46.0, ..plain },
                6 => Still { worn: Some(i), yaw: 0.45, tall: 19.0, middle: 27.0, ..plain },
                7 => Still { worn: Some(i), yaw: 0.5, tall: 30.0, middle: 15.0, ..plain },
                8 => Still { worn: Some(i), yaw: 0.6, tall: 17.0, middle: 5.0, ..plain },
                _ => Still { worn: Some(i), yaw: 0.6, tall: 16.0, middle: 0.8, body: false, ..plain },
            },
        }
    }

    fn tile_picture(&mut self, ui: &egui::Ui, pal: &Palette, part: usize, i: usize, key: &str, skin: Option<&Skin>, size: f32, made: &mut u32) -> Option<TextureHandle> {
        let id = (part, i, key.to_owned(), self.character.turn, pal.is_dark);
        if let Some(t) = self.locker.pictures.get(&id) {
            return Some(t.clone());
        }
        if *made >= 6 {
            ui.ctx().request_repaint();
            return None; // a few at a time: the page opens at once
        }
        *made += 1;
        let s = Self::still(part, i);
        let n = (size * ui.ctx().pixels_per_point() * 1.5) as usize;
        let show = Show {
            skin: skin.filter(|_| s.body), pose: s.pose, worn: s.worn.as_slice(), effect: s.effect, time: s.time, air: s.air, fast: 0.0, yaw: s.yaw, pitch: 0.14, unit: n as f32 / s.tall,
            spot: [n as f32 * 0.5, n as f32 * 0.5], middle: [0.0, s.middle, 0.0], ink: Self::outline(pal), line: n as f32 * 0.011,
        };
        let img = egui::ColorImage::from_rgba_unmultiplied([n, n], &locker::draw(n, n, &show));
        let t = ui.ctx().load_texture(format!("locker {part} {i}"), img, TextureOptions::LINEAR);
        self.locker.pictures.retain(|k, _| k.2 == id.2 && k.3 == id.3);
        self.locker.pictures.insert(id, t.clone());
        Some(t)
    }

    pub(super) fn render_locker_tab(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let ctx = ui.ctx().clone();
        let before = self.locker.picks.clone();
        ui.horizontal(|ui| {
            heading(ui, pal, "Locker");
            ui.add_space(8.0);
            let worn = self.locker.picks.worn.iter().filter(|w| !w.is_empty()).count() + usize::from(!self.locker.picks.walk.is_empty());
            if worn > 0 {
                pill(ui, pal, &tf("{} on", &[&worn]), pal.paper_light, pal.ink);
            }
            ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                let word = if self.locker.asking { t("Press a key...").to_owned() } else { tf("Emote key: {}", &[&key_word(self.locker.picks.key)]) };
                if accent_button(ui, pal, &word, true).on_hover_text(t("Press it in the game, scroll or point at an emote, then click")).clicked() {
                    self.locker.asking = !self.locker.asking;
                }
                let mut view = [1usize, 2, 0][usize::from(self.locker.picks.camera.min(2))];
                // front, behind, leave it
                let order = [1u8, 2, 0];
                view = order.iter().position(|o| *o == self.locker.picks.camera).unwrap_or(view);
                if theme::segmented(ui, pal, 270.0, &["From the front", "From behind", "As it is"], &mut view) {
                    self.locker.picks.camera = order[view];
                }
            });
        });
        if self.locker.asking {
            let pressed = ctx.input(|i| i.events.iter().find_map(|e| match e { egui::Event::Key { key, pressed: true, .. } => Some(*key), _ => None }));
            if let Some(k) = pressed {
                self.locker.asking = false;
                if let Some(n) = modules_page::windows_key(k).filter(|n| !taken(*n)) {
                    self.locker.picks.key = n as u8;
                }
            }
        }
        ui.add_space(10.0);

        // the one you put on in the game comes first
        let worn = Some(&self.locker.picks.skin).filter(|s| self.character.owned.iter().any(|o| o.name == **s)).cloned();
        let key = worn.clone().unwrap_or_else(|| self.shown_key());
        let skin = self.character.shown(worn.as_ref().unwrap_or(&self.cfg.shown_skin)).cloned();
        let all = ui.available_rect_before_wrap();
        let left = Rect::from_min_size(all.min, Vec2::new((all.width() * 0.36).clamp(230.0, 360.0), all.height()));
        let right = Rect::from_min_max(Pos2::new(left.right() + 18.0, all.top()), all.max);
        let hovered = self.locker_tiles(ui, pal, right, &key, skin.as_ref());
        self.locker_mirror(ui, pal, left, skin.as_ref(), hovered);
        if self.locker.picks != before {
            self.locker.keep();
        }
    }

    /// The big picture: you, with everything on, and with what is under the mouse.
    fn locker_mirror(&mut self, ui: &mut egui::Ui, pal: &Palette, left: Rect, skin: Option<&Skin>, hovered: Option<(usize, usize)>) {
        card(ui.painter(), pal, left, pal.paper_light);
        if self.cfg.show_halftone {
            theme::halftone(&ui.painter().with_clip_rect(left.shrink(pal.line + 1.0)), left.shrink(pal.line + 3.0), pal, self.cfg.halftone_strength * 0.8);
        }
        let foot = 84.0;
        let room = Rect::from_min_max(left.min + Vec2::splat(pal.line + 2.0), left.max - Vec2::new(pal.line + 2.0, foot));
        let resp = ui.interact(room, ui.id().with("mirror"), Sense::click_and_drag()).on_hover_cursor(egui::CursorIcon::Grab);
        let now = Instant::now();
        let dt = self.locker.seen.elapsed().as_secs_f32().min(0.1);
        self.locker.seen = now;
        let clock = self.mascot.start.elapsed().as_secs_f32();
        if resp.dragged() {
            self.locker.by_hand += resp.drag_delta().x * 0.012;
        } else if resp.double_clicked() {
            self.locker.by_hand = 0.0;
        }
        // what it is about: the one under the mouse, else what you did last
        let mut worn: Vec<usize> = self.locker.picks.worn_models();
        let mut walk = DATA.walks.iter().position(|w| w.name == self.locker.picks.walk);
        let part = self.locker.part;
        let mut emote = self.locker.playing;
        match hovered {
            Some((0, i)) => {
                if emote.is_none_or(|e| e.0 != i) {
                    emote = Some((i, now));
                    self.locker.playing = emote;
                }
            }
            Some((MOVES, i)) => {
                walk = Some(i);
                emote = None;
            }
            Some((_, i)) => {
                worn.retain(|w| DATA.models[*w].kind != DATA.models[i].kind);
                worn.push(i);
                emote = None;
            }
            None if part != 0 => emote = None,
            None => {}
        }
        let back = matches!(part, 1 | 3 | 4);
        let want = self.locker.by_hand + if back { 2.65 } else if part == MOVES { 0.85 } else { 0.42 };
        self.locker.yaw += (want - self.locker.yaw) * (1.0 - (-dt * if resp.dragged() { 30.0 } else { 7.0 }).exp());
        let (mut pose, mut effect, mut air, mut fast) = ([0.0; 24], None, false, 0.0);
        let breath = (clock * 1.7).sin();
        (pose[14], pose[17]) = (4.0 + breath * 1.5, -4.0 - breath * 1.5);
        self.locker.about = None;
        if let Some((i, since)) = emote {
            let e = &DATA.emotes[i];
            let t = since.elapsed().as_secs_f32();
            // what ends by itself begins again after a while
            let t = if e.clip.repeats { t } else { t % (e.clip.length + 0.9) };
            pose = locker::pose(&e.clip, t);
            effect = e.clip.effect.map(|m| (m, t));
            self.locker.about = Some((e.name, e.tip));
        } else if let Some(i) = walk.filter(|_| part == MOVES) {
            // stands, walks, runs and jumps, one after the other
            let w = &DATA.walks[i];
            let round = clock % 9.0;
            let (c, speed) = if round < 2.0 { (0, 1.0) } else if round < 4.5 { (1, 4.3) } else if round < 7.5 { (2, 5.6) } else { (3, 1.0) };
            pose = locker::pose(&w.clips[c], clock * speed);
            pose[1] += if c == 3 { ((round - 7.5) / 1.5 * std::f32::consts::PI).sin() * 7.0 } else { 0.0 };
            air = c == 3;
            fast = [0.0, 0.3, 0.8, 0.0][c];
            self.locker.about = Some((w.name, w.tip));
        } else if let Some(m) = hovered.map(|h| h.1).or_else(|| (1..MOVES).contains(&part).then(|| DATA.model(part - 1, &self.locker.picks.worn[part - 1])).flatten()) {
            self.locker.about = Some((DATA.models[m].name, DATA.models[m].tip));
        }
        // wings and a pet need room at the sides
        let wide = if worn.iter().any(|w| DATA.models[*w].kind == 0) { 57.0 } else if worn.iter().any(|w| DATA.models[*w].kind == 5) { 42.0 } else { 34.0 };
        // closer to what you are picking
        let (want, look_at) = match part {
            2 | 7 => (room.height() / 25.0, 28.5),
            8 => (room.height() / 33.0, 16.0),
            9 => (room.height() / 22.0, 6.5),
            _ => ((room.height() / 44.0).min(room.width() / wide), 17.0),
        };
        let unit = ui.ctx().animate_value_with_time(ui.id().with("size"), want, 0.22);
        let look_at = ui.ctx().animate_value_with_time(ui.id().with("look at"), look_at, 0.22);
        let feet = Pos2::new(room.center().x, room.bottom() - room.height() * 0.5 + look_at * unit);
        ui.painter().with_clip_rect(room).add(egui::Shape::ellipse_filled(feet - Vec2::new(0.0, 0.3 * unit), Vec2::new(8.5 * unit, 2.1 * unit), pal.ink.gamma_multiply(0.16)));
        let show = Show { skin, pose, worn: &worn, effect, time: clock, air, fast, yaw: self.locker.yaw, pitch: 0.13, unit, spot: [0.0; 2], middle: [0.0, 16.0, 0.0], ink: Self::outline(pal), line: (unit * 0.17).clamp(1.0, 2.4) };
        self.live_picture(ui, "mirror", room, feet - Vec2::new(0.0, 16.0 * unit), show);

        let strip = Rect::from_min_max(Pos2::new(left.left() + 3.0, left.bottom() - foot), left.max - Vec2::splat(3.0));
        ui.painter().hline(strip.x_range().shrink(12.0), strip.top(), Stroke::new(1.4_f32, pal.paper_deep));
        let mut low = ui.new_child(UiBuilder::new().max_rect(strip.shrink2(Vec2::new(14.0, 10.0))));
        low.vertical_centered(|ui| {
            let (name, tip) = self.locker.about.unwrap_or(("", ""));
            let (name, tip) = match name {
                "" if part == 0 => (t("Emotes"), t("Press it in the game, scroll or point at an emote, then click")),
                "" => (t("Nothing on"), t("Point at something to try it on")),
                // what things are called, and about them, is written in English only
                _ => (name, if self.cfg.language == 0 { tip } else { "" }),
            };
            ui.add(Label::new(RichText::new(name).font(bold(16.0)).color(pal.ink)).truncate());
            ui.add_space(2.0);
            if !tip.is_empty() {
                ui.add(Label::new(RichText::new(tip).font(body(13.0)).color(pal.ink_soft)).wrap());
            }
        });
        if self.cfg.mascot_animated || emote.is_some() {
            ui.ctx().request_repaint_after(Duration::from_millis(if emote.is_some() || resp.dragged() || part == MOVES { 16 } else { 33 }));
        }
    }

    /// The right side. Gives back what the mouse is on: (part, which).
    fn locker_tiles(&mut self, ui: &mut egui::Ui, pal: &Palette, right: Rect, key: &str, skin: Option<&Skin>) -> Option<(usize, usize)> {
        let mut ui = ui.new_child(UiBuilder::new().max_rect(right));
        let ui = &mut ui;
        let mut hovered = None;
        ui.horizontal_wrapped(|ui| {
            ui.spacing_mut().item_spacing = Vec2::new(6.0, 6.0);
            for (word, part) in PARTS {
                if theme::chip(ui, pal, t(word), self.locker.part == part).clicked() {
                    self.locker.part = part;
                    self.locker.by_hand = 0.0;
                }
            }
        });
        ui.add_space(8.0);
        let part = self.locker.part;
        if part == 0 {
            self.wheel_row(ui, pal, key, skin);
            ui.add_space(8.0);
        }
        // the first one takes things off again
        let mut list: Vec<Option<usize>> = Vec::new();
        match part {
            0 => list.extend((0..DATA.emotes.len()).map(Some)),
            MOVES => list.extend(std::iter::once(None).chain((0..DATA.walks.len()).map(Some))),
            _ => list.extend(std::iter::once(None).chain(DATA.models.iter().enumerate().filter(|(_, m)| m.kind == part - 1).map(|(i, _)| Some(i)))),
        }
        let name_of = |i: usize| match part { 0 => DATA.emotes[i].name, MOVES => DATA.walks[i].name, _ => DATA.models[i].name };
        let note = 26.0;
        let mut made = 0;
        ScrollArea::vertical().id_salt(("locker", part)).max_height(ui.available_height() - note).auto_shrink([false, false]).show(ui, |ui| {
            let gap = 10.0;
            let room = ui.available_width() - 8.0;
            let n = (((room + gap) / (118.0 + gap)).floor() as usize).max(1);
            let wide = (room - gap * (n - 1) as f32) / n as f32;
            let size = Vec2::new(wide, wide.min(128.0) + 26.0);
            for row in 0..list.len().div_ceil(n) {
                let (line, _) = ui.allocate_exact_size(Vec2::new(room, size.y + gap), Sense::hover());
                for col in 0..n {
                    let Some(&item) = list.get(row * n + col) else { break };
                    let r = Rect::from_min_size(line.min + Vec2::new(col as f32 * (size.x + gap), 2.0), size - Vec2::new(0.0, 4.0));
                    if !ui.is_rect_visible(r) {
                        continue;
                    }
                    let resp = ui.interact(r, ui.id().with(("tile", part, row * n + col)), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
                    let hot = ui.ctx().animate_bool_with_time(resp.id.with("hot"), resp.hovered(), 0.12);
                    let r = r.translate(Vec2::new(0.0, -2.0 * hot));
                    let word = item.map_or(t("Nothing"), name_of);
                    let picks = &self.locker.picks;
                    let on = match (part, item) {
                        (0, Some(_)) => picks.slots.iter().any(|s| s == word),
                        (MOVES, None) => picks.walk.is_empty(),
                        (MOVES, _) => picks.walk == word,
                        (p, None) => picks.worn[p - 1].is_empty(),
                        (p, _) => picks.worn[p - 1] == word,
                    };
                    let p = ui.painter().clone();
                    if on {
                        p.rect_filled(r.translate(Vec2::new(0.0, 4.0)), pal.cr(12.0), pal.ink);
                    }
                    card(&p, pal, r, if on { pal.accent } else { pal.paper_light.lerp_to_gamma(pal.paper_deep, hot) });
                    let fg = if on { pal.accent_fg } else { pal.ink };
                    let pic = Rect::from_center_size(Pos2::new(r.center().x, r.top() + (r.height() - 22.0) * 0.5), Vec2::splat((r.height() - 30.0).min(r.width() - 8.0)));
                    match item {
                        Some(i) => {
                            if let Some(tex) = self.tile_picture(ui, pal, part, i, key, skin, pic.width(), &mut made) {
                                theme::image(&p, &tex, pic.expand(3.0 * hot));
                            }
                        }
                        None => {
                            p.circle_stroke(pic.center(), 17.0, Stroke::new(3.0_f32, if on { fg } else { pal.ink_soft }));
                            p.line_segment([pic.center() + Vec2::new(-12.0, 12.0), pic.center() + Vec2::new(12.0, -12.0)], Stroke::new(3.0_f32, if on { fg } else { pal.ink_soft }));
                        }
                    }
                    p.text(Pos2::new(r.center().x, r.bottom() - 15.0), Align2::CENTER_CENTER, word, theme::fit(&p, word, bold(13.0), r.width() - 12.0), fg);
                    if part == 0 {
                        if let Some(s) = self.locker.picks.slots.iter().position(|s| s == word) {
                            let c = r.left_top() + Vec2::new(15.0, 15.0);
                            p.circle_filled(c, 9.5, pal.ink);
                            p.text(c, Align2::CENTER_CENTER, s + 1, bold(12.0), pal.paper_light);
                        }
                    }
                    if resp.hovered() {
                        hovered = item.map(|i| (part, i));
                    }
                    if resp.clicked() {
                        let picks = &mut self.locker.picks;
                        match (part, item) {
                            (0, Some(i)) => {
                                // on the wheel once: from where it was it moves to the chosen place
                                let old = picks.slots.iter().position(|s| s == word);
                                let here = std::mem::replace(&mut picks.slots[self.locker.slot], word.to_owned());
                                if let Some(o) = old.filter(|o| *o != self.locker.slot) {
                                    picks.slots[o] = here;
                                }
                                self.locker.slot = (self.locker.slot + 1) % SLOTS;
                                self.locker.playing = Some((i, Instant::now()));
                            }
                            (MOVES, _) => picks.walk = if on { String::new() } else { item.map_or(String::new(), |_| word.to_owned()) },
                            (q, _) => picks.worn[q - 1] = if on { String::new() } else { item.map_or(String::new(), |_| word.to_owned()) },
                        }
                    }
                }
            }
        });
        ui.add_space(6.0);
        let word = t("Players with Yorune see it on you. Press F5 in the game to see yourself.");
        ui.add(Label::new(RichText::new(word).font(body(12.5)).color(pal.ink_soft)).truncate());
        hovered
    }

    /// The places of the wheel: two pages of eight.
    fn wheel_row(&mut self, ui: &mut egui::Ui, pal: &Palette, key: &str, skin: Option<&Skin>) {
        let gap = 6.0;
        let room = ui.available_width() - 8.0;
        let wide = ((room - gap * (PAGE - 1) as f32) / PAGE as f32).min(84.0);
        let tall = wide.min(50.0);
        let (line, _) = ui.allocate_exact_size(Vec2::new(room, (tall + 5.0) * 2.0 + 1.0), Sense::hover());
        let mut made = 4;
        for i in 0..SLOTS {
            let r = Rect::from_min_size(line.min + Vec2::new((i % PAGE) as f32 * (wide + gap), 2.0 + (i / PAGE) as f32 * (tall + 5.0)), Vec2::new(wide, tall));
            let resp = ui.interact(r, ui.id().with(("slot", i)), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
            let chosen = self.locker.slot == i;
            let p = ui.painter().clone();
            p.rect(r, pal.cr(11.0), if chosen { pal.accent } else if resp.hovered() { pal.paper_light } else { pal.paper_deep }, Stroke::new(if chosen { pal.line + 0.6 } else { pal.line }, pal.ink), StrokeKind::Inside);
            let name = self.locker.picks.slots[i].clone();
            if let Some(e) = DATA.emote(&name) {
                let side = r.height() - 6.0;
                if let Some(tex) = self.tile_picture(ui, pal, 0, e, key, skin, 90.0, &mut made) {
                    theme::image(&p, &tex, Rect::from_center_size(r.center(), Vec2::splat(side)));
                }
                if resp.hovered() {
                    let x = Rect::from_center_size(r.right_top() + Vec2::new(-11.0, 11.0), Vec2::splat(15.0));
                    let over = ui.interact(x, ui.id().with(("empty", i)), Sense::click()).on_hover_text(t("Take it off the wheel"));
                    let s = Stroke::new(2.0_f32, if over.hovered() { pal.status_err } else { pal.ink });
                    for (a, b) in [(Vec2::new(-4.0, -4.0), Vec2::new(4.0, 4.0)), (Vec2::new(-4.0, 4.0), Vec2::new(4.0, -4.0))] {
                        p.line_segment([x.center() + a, x.center() + b], s);
                    }
                    if over.clicked() {
                        self.locker.picks.slots[i].clear();
                    }
                }
                if resp.clicked() {
                    self.locker.playing = Some((e, Instant::now()));
                }
            }
            p.text(r.left_top() + Vec2::new(7.0, 5.0), Align2::LEFT_TOP, i + 1, bold(12.0), if chosen { pal.accent_fg } else { pal.ink_soft });
            if resp.clicked() {
                self.locker.slot = i;
            }
            if !name.is_empty() {
                resp.on_hover_text(name);
            } else if i >= PAGE {
                resp.on_hover_text(t("The second page: right click while the wheel is open"));
            }
        }
    }
}
