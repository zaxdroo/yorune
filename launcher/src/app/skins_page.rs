//! Your character, in three dimensions, on the Play page and on a page of its own, with the skins you bring yourself.
use super::*;
use crate::character::{self, sides, Skin, OVER, PARTS};
use eframe::egui::{epaint::Vertex, Mesh, Painter, Shape, TextureHandle, TextureOptions};

/// How it stands in one place, and what the mouse does to it.
struct Stand {
    /// turned by hand, in radians
    yaw: f32,
    poked: Option<Instant>,
    head: Vec2,
    at: Instant,
}

pub(super) struct SkinsPage {
    /// by the name of the skin, "" is the one from the game
    drawn: HashMap<String, (u32, TextureHandle)>,
    stands: HashMap<&'static str, Stand>,
    note: Msg,
    bad: bool,
    saved: Instant,
    history: History,
}

/// What the play time card shows.
#[derive(Default)]
pub(super) struct History {
    /// None: today
    day: Option<i64>,
    /// so many weeks ago
    back: i64,
    /// the month in the calendar, while that is open
    pub(super) month: Option<(i64, i64)>,
}

/// A point of the body: to its left, up, to its front.
type P3 = [f32; 3];
fn turn(p: P3, yaw: f32, pitch: f32) -> P3 {
    let (s, c) = yaw.sin_cos();
    let (x, z) = (p[0] * c + p[2] * s, p[2] * c - p[0] * s);
    let (s, c) = pitch.sin_cos();
    [x, p[1] * c - z * s, z * c + p[1] * s]
}
/// Swings about a point: forwards, and to the side.
fn swing(p: P3, about: P3, front: f32, out: f32) -> P3 {
    let (x, y, z) = (p[0] - about[0], p[1] - about[1], p[2] - about[2]);
    let (s, c) = front.sin_cos();
    let (y, z) = (y * c - z * s, z * c + y * s);
    let (s, c) = out.sin_cos();
    [about[0] + x * c - y * s, about[1] + y * c + x * s, about[2] + z]
}

/// The outline around a set of points, in order.
fn hull(mut pts: Vec<Pos2>) -> Vec<Pos2> {
    pts.sort_by(|a, b| (a.x, a.y).partial_cmp(&(b.x, b.y)).unwrap_or(std::cmp::Ordering::Equal));
    let cross = |o: Pos2, a: Pos2, b: Pos2| (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
    let half = |pts: &mut dyn Iterator<Item = Pos2>| {
        let mut h: Vec<Pos2> = Vec::new();
        for p in pts {
            while h.len() > 1 && cross(h[h.len() - 2], h[h.len() - 1], p) <= 0.0 {
                h.pop();
            }
            h.push(p);
        }
        h.pop();
        h
    };
    let mut all = half(&mut pts.iter().copied());
    all.extend(half(&mut pts.iter().rev().copied()));
    all
}

struct Look {
    yaw: f32,
    pitch: f32,
    head: Vec2,
    /// how far arms and legs swing
    walk: f32,
    wave: f32,
    breath: f32,
}

/// Draws it standing on `feet`, `unit` is the size of one of its pixels.
fn paint(p: &Painter, tex: &TextureHandle, slim: bool, feet: Pos2, unit: f32, look: &Look, ink: Color32, line: f32) {
    let arm = if slim { 3.0 } else { 4.0 };
    // from, to, the joint it turns about, how far it swings forwards and out
    let bodies: [(P3, P3, P3, f32, f32); 6] = [
        ([-4.0, 24.0, -4.0], [4.0, 32.0, 4.0], [0.0, 24.0, 0.0], 0.0, 0.0),
        ([-4.0, 12.0, -2.0], [4.0, 24.0, 2.0], [0.0, 24.0, 0.0], 0.0, 0.0),
        ([-4.0 - arm, 12.0, -2.0], [-4.0, 24.0, 2.0], [-5.0, 22.0, 0.0], look.walk, -0.05 - look.breath * 0.03),
        ([4.0, 12.0, -2.0], [4.0 + arm, 24.0, 2.0], [5.0, 22.0, 0.0], -look.walk * (1.0 - look.wave), 0.05 + look.breath * 0.03 + look.wave * 2.55),
        ([-4.0, 0.0, -2.0], [0.0, 12.0, 2.0], [-2.0, 12.0, 0.0], -look.walk, 0.0),
        ([0.0, 0.0, -2.0], [4.0, 12.0, 2.0], [2.0, 12.0, 0.0], look.walk, 0.0),
    ];
    let place = |i: usize, c: P3| -> P3 {
        let (_, _, joint, front, out) = bodies[i];
        let c = if i == 0 {
            // it nods first and turns then: the other way round the neck would bend sideways
            let (s, k) = look.head.y.sin_cos();
            let y = c[1] - 24.0;
            let q = turn([c[0], y * k - c[2] * s, c[2] * k + y * s], look.head.x, 0.0);
            [q[0], 24.0 + q[1], q[2]]
        } else {
            swing(c, joint, front, out)
        };
        let c = if i < 4 { [c[0], c[1] + look.breath * 0.12, c[2]] } else { c };
        turn([c[0], c[1] - 16.0, c[2]], look.yaw, look.pitch)
    };
    let flat = |q: P3| Pos2::new(feet.x + q[0] * unit, feet.y - (q[1] + 16.0) * unit);
    // what is further away comes first
    let mut order: Vec<(f32, usize)> = (0..6).map(|i| (place(i, std::array::from_fn(|k| (bodies[i].0[k] + bodies[i].1[k]) * 0.5))[2], i)).collect();
    order.sort_by(|a, b| a.0.total_cmp(&b.0));

    // the ink line around all of it
    for &(_, i) in &order {
        let (a, b, ..) = bodies[i];
        let g = if i == 0 { 0.5 } else { 0.27 };
        let pts = (0..8).map(|n| flat(place(i, std::array::from_fn(|k| if n >> k & 1 == 1 { b[k] + g } else { a[k] - g })))).collect();
        p.add(Shape::convex_polygon(hull(pts), ink, Stroke::new(line * 2.0, ink)));
    }

    let sun = { let n = 1.0f32 / (0.45f32 * 0.45 + 0.75 * 0.75 + 0.6 * 0.6).sqrt(); [-0.45 * n, 0.75 * n, 0.6 * n] };
    let mut mesh = Mesh::with_texture(tex.id());
    for &(_, i) in &order {
        let (a, b, ..) = bodies[i];
        let (u, v, w, h, d) = PARTS[i];
        let w = if i == 2 || i == 3 { arm as usize } else { w };
        // 0: the far side of the outer layer, 1: the body, 2: the near side of the outer layer
        for pass in 0..3 {
            let g = if pass == 1 { 0.0 } else if i == 0 { 0.5 } else { 0.27 };
            let (u, v) = if pass == 1 { (u, v) } else { OVER[i] };
            let (x0, y0, z0, x1, y1, z1) = (a[0] - g, a[1] - g, a[2] - g, b[0] + g, b[1] + g, b[2] + g);
            // the corners as the picture shows them: top left, top right, bottom right, bottom left
            let faces: [([P3; 4], P3); 6] = [
                ([[x0, y1, z0], [x1, y1, z0], [x1, y1, z1], [x0, y1, z1]], [0.0, 1.0, 0.0]),
                ([[x0, y0, z0], [x1, y0, z0], [x1, y0, z1], [x0, y0, z1]], [0.0, -1.0, 0.0]),
                ([[x0, y1, z0], [x0, y1, z1], [x0, y0, z1], [x0, y0, z0]], [-1.0, 0.0, 0.0]),
                ([[x0, y1, z1], [x1, y1, z1], [x1, y0, z1], [x0, y0, z1]], [0.0, 0.0, 1.0]),
                ([[x1, y1, z1], [x1, y1, z0], [x1, y0, z0], [x1, y0, z1]], [1.0, 0.0, 0.0]),
                ([[x1, y1, z0], [x0, y1, z0], [x0, y0, z0], [x1, y0, z0]], [0.0, 0.0, -1.0]),
            ];
            let from = place(i, [0.0; 3]);
            for ((corners, out), [sx, sy, sw, sh]) in faces.into_iter().zip(sides(u, v, w, h, d)) {
                let n = place(i, out);
                let n: P3 = std::array::from_fn(|k| n[k] - from[k]);
                if (n[2] > 0.0) == (pass == 0) || n[2].abs() < 1e-4 {
                    continue;
                }
                let lit = (0.66 + 0.40 * (n[0] * sun[0] + n[1] * sun[1] + n[2] * sun[2]).max(0.0)).min(1.0) * if pass == 0 { 0.72 } else { 1.0 };
                let c = Color32::from_gray((lit * 255.0) as u8);
                let base = mesh.vertices.len() as u32;
                // a hair inside, so that no colour of a neighbour shines through
                let (l, t, r, e) = ((sx as f32 + 0.02) / 64.0, (sy as f32 + 0.02) / 64.0, ((sx + sw) as f32 - 0.02) / 64.0, ((sy + sh) as f32 - 0.02) / 64.0);
                for (q, uv) in corners.into_iter().zip([Pos2::new(l, t), Pos2::new(r, t), Pos2::new(r, e), Pos2::new(l, e)]) {
                    mesh.vertices.push(Vertex { pos: flat(place(i, q)), uv, color: c });
                }
                mesh.indices.extend([0, 1, 2, 0, 2, 3].map(|k| base + k));
            }
        }
    }
    p.add(mesh);
}

/// "1 h 12 min"
fn spell(seconds: u32) -> String {
    let m = seconds / 60;
    if m < 60 { tf("{} min", &[&m]) } else { tf("{} h {} min", &[&(m / 60), &(m % 60)]) }
}

const DAYS: [&str; 7] = ["Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"];
const MONTHS: [&str; 12] = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"];
/// 1970 began on a Thursday.
fn weekday(day: i64) -> &'static str {
    DAYS[(day + 3).rem_euclid(7) as usize]
}
/// "PLAYED TODAY", "YESTERDAY", "We, 30 December"
fn day_name(day: i64, today: i64) -> String {
    match today - day {
        0 => t("PLAYED TODAY").to_owned(),
        1 => t("YESTERDAY").to_owned(),
        _ => {
            let (_, m, d) = character::date_of(day);
            tf("{}, {} {}", &[&t(weekday(day)), &d, &t(MONTHS[(m - 1) as usize])])
        }
    }
}
/// A small round button with an arrow.
fn arrow(ui: &mut egui::Ui, pal: &Palette, c: Pos2, right: bool, enabled: bool, tip: &str) -> bool {
    let resp = ui.interact(Rect::from_center_size(c, Vec2::new(20.0, 26.0)), ui.id().with(("arrow", c.x as i32, right)), if enabled { Sense::click() } else { Sense::hover() });
    let hot = ui.ctx().animate_bool_with_time(resp.id, enabled && resp.hovered(), 0.1);
    let s = Stroke::new(2.6_f32, if enabled { pal.ink.lerp_to_gamma(pal.accent, hot) } else { pal.paper_deep });
    let k = if right { 1.0 } else { -1.0 };
    let tip_at = c + Vec2::new(k * (3.5 + hot), 0.0);
    for y in [-5.5, 5.5] {
        ui.painter().line_segment([tip_at, tip_at + Vec2::new(-k * 6.0, y)], s);
    }
    if !enabled {
        return false;
    }
    let clicked = resp.clicked();
    resp.on_hover_cursor(egui::CursorIcon::PointingHand).on_hover_text(t(tip));
    clicked
}

impl SkinsPage {
    /// for the pictures
    #[cfg(feature = "shots")]
    pub(super) fn show_days(&mut self, back: i64, month: Option<(i64, i64)>) {
        let today = character::today();
        self.history = History { day: (back > 0).then_some(today - back), back: back / 7, month };
    }

    pub fn new() -> Self {
        Self { drawn: HashMap::new(), stands: HashMap::new(), note: Msg::raw(""), bad: false, saved: Instant::now(), history: History::default() }
    }

    fn picture(&mut self, ctx: &egui::Context, key: &str, turn: u32, skin: &Skin) -> TextureHandle {
        if let Some((n, tex)) = self.drawn.get(key) {
            if *n == turn {
                return tex.clone();
            }
        }
        let img = egui::ColorImage::from_rgba_unmultiplied([skin.side, skin.side], &skin.pixels);
        let tex = ctx.load_texture(format!("skin {key}"), img, TextureOptions::NEAREST);
        self.drawn.insert(key.to_owned(), (turn, tex.clone()));
        tex
    }

    fn say(&mut self, r: Result<Msg, &'static str>) {
        self.bad = r.is_err();
        self.note = match r {
            Ok(m) => m,
            Err(e) => Msg::new(e),
        };
    }
}

impl LauncherApp {
    /// Is there a character to show on the Play page?
    pub(super) fn has_character(&self) -> bool {
        self.cfg.show_character && self.character.shown(&self.cfg.shown_skin).is_some()
    }

    /// Looks for what the client wrote, and counts the time you play.
    pub(super) fn tick_character(&mut self) {
        self.character.look_again();
        self.locker.follow(&self.character);
        if let Some(g) = self.games.first() {
            let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_secs() as i64);
            if self.character.times.playing(now, g.age.as_secs() as u32, character::today(), character::since_midnight()) && self.skins.saved.elapsed() > Duration::from_secs(20) {
                self.skins.saved = Instant::now();
                self.character.times.save();
            }
        }
    }

    /// Your character, as big as `room` allows: turns with the mouse, looks at it, waves when clicked. `place` tells several apart.
    fn render_character(&mut self, ui: &mut egui::Ui, pal: &Palette, place: &'static str, skin: &Skin, name: Option<&str>, room: Rect) {
        let ctx = ui.ctx().clone();
        let animate = self.cfg.mascot_animated;
        let now = Instant::now();
        let tag = if name.is_some() { 40.0 } else { 6.0 };
        // what it wears needs room: wings and a pet at the sides, a hat below the name
        let on = |k: usize| !self.locker.picks.worn[k].is_empty();
        let hat = if on(1) { 7.0 } else { 0.0 };
        let wide = if on(0) { 59.0 } else if on(5) { 44.0 } else { 21.0 };
        let unit = ((room.height() - tag - 16.0) / (34.5 + hat)).min(room.width() / wide).max(1.0);
        let feet = Pos2::new(room.center().x, room.bottom() - 12.0);
        let spot = Rect::from_min_max(feet - Vec2::new(10.0 * unit, 34.0 * unit), feet + Vec2::new(10.0 * unit, 4.0)).intersect(room);
        let resp = ui.interact(spot, ui.id().with(("character", place)), Sense::click_and_drag()).on_hover_cursor(egui::CursorIcon::Grab);
        let clock = self.mascot.start.elapsed().as_secs_f32();
        let mouse = ctx.input(|i| i.pointer.hover_pos());
        let stand = self.skins.stands.entry(place).or_insert(Stand { yaw: 0.0, poked: None, head: Vec2::ZERO, at: now });
        let dt = stand.at.elapsed().as_secs_f32().min(0.1);
        stand.at = now;
        if resp.dragged() {
            stand.yaw += resp.drag_delta().x * 0.012;
        } else if resp.double_clicked() {
            stand.yaw = 0.0;
        } else if resp.clicked() {
            stand.poked = Some(now);
        }
        let yaw = 0.42 + stand.yaw + if animate { (clock * 0.55).sin() * 0.10 } else { 0.0 };
        // the head follows the mouse, as far as a neck goes
        let eyes = feet - Vec2::new(0.0, 28.0 * unit);
        let want = match mouse.filter(|_| animate) {
            Some(m) => {
                let to = (m - eyes) / (14.0 * unit);
                let whole = yaw.sin().atan2(yaw.cos());
                Vec2::new((to.x.atan() * 0.9 - whole).clamp(-0.75, 0.75), (to.y.atan() * 0.55).clamp(-0.35, 0.45))
            }
            None => Vec2::new(-yaw.sin().atan2(yaw.cos()).clamp(-0.5, 0.5) * 0.6, 0.0),
        };
        stand.head += (want - stand.head) * (1.0 - (-dt * 9.0).exp());
        let e = stand.poked.map_or(9.0, |t| t.elapsed().as_secs_f32());
        let wave = if e < 1.7 { ((e / 0.22).min(1.0) * ((1.7 - e) / 0.25).min(1.0)) * (1.0 + (e * 13.0).sin() * 0.09) } else { 0.0 };
        let hop = if e < 0.36 { (e / 0.36 * std::f32::consts::PI).sin() } else { 0.0 };
        let moving = animate && (e < 2.0 || (want - stand.head).length() > 0.01);
        let look = Look { yaw, pitch: 0.13, head: stand.head, walk: if animate { (clock * 1.3).sin() * 0.06 } else { 0.0 } + hop * 0.5, wave, breath: if animate { (clock * 1.7).sin() } else { 0.0 } };

        let p = ui.painter().with_clip_rect(room.expand(4.0));
        // the ground it stands on
        let ground = Rect::from_center_size(feet + Vec2::new(0.0, -0.4 * unit), Vec2::new((17.0 - hop * 4.0) * unit, 4.2 * unit));
        p.add(Shape::ellipse_filled(ground.center(), ground.size() * 0.5, pal.ink.gamma_multiply(0.16)));
        // the same body the Locker draws, with what you picked there
        let d = f32::to_degrees;
        let mut pose = [0.0; 24];
        pose[1] = hop * 2.4;
        (pose[9], pose[10]) = (d(look.head.y), -d(look.head.x));
        (pose[12], pose[14]) = (-d(look.walk), 2.9 + look.breath * 1.7);
        (pose[15], pose[17]) = (d(look.walk) * (1.0 - look.wave), -2.9 - look.breath * 1.7 - d(look.wave * 2.55));
        (pose[18], pose[21]) = (d(look.walk), -d(look.walk));
        let worn = self.locker.picks.worn_models();
        let whole = room.expand2(Vec2::new(0.0, 3.0));
        let show = crate::locker::Show {
            skin: Some(skin), pose, worn: &worn, effect: None, time: clock, air: false, fast: 0.0, yaw: look.yaw, pitch: look.pitch, unit, spot: [0.0; 2], middle: [0.0, 16.0, 0.0],
            ink: if pal.is_dark { [0x0C, 0x0A, 0x08, 255] } else { pal.ink.to_array() }, line: (unit * 0.17).clamp(1.2, 2.6),
        };
        self.live_picture(ui, place, whole, feet - Vec2::new(0.0, 16.0 * unit), show);
        if let Some(name) = name {
            // above the head, as in the game
            let font = theme::fit(&p, name, bold(17.0), room.width() - 40.0);
            let w = p.layout_no_wrap(name.to_owned(), font.clone(), pal.ink).size().x;
            let at = Pos2::new(feet.x, (feet.y - (34.6 + hat + hop * 2.4) * unit - 15.0).max(room.top() + 15.0));
            let r = Rect::from_center_size(at, Vec2::new(w + 22.0, 28.0));
            p.rect_filled(r, pal.cr(7.0), Color32::from_black_alpha(if pal.is_dark { 165 } else { 215 }));
            p.text(r.center(), Align2::CENTER_CENTER, name, font, Color32::from_rgb(0xFA, 0xF6, 0xEC));
        }
        ctx.request_repaint_after(Duration::from_millis(if moving || resp.dragged() { 16 } else { 33 }));
    }

    /// The right half of the Play page: you, your name, and the way to other skins.
    pub(super) fn render_you(&mut self, ui: &mut egui::Ui, pal: &Palette, room: Rect) {
        let Some(skin) = self.character.shown(&self.cfg.shown_skin).cloned() else { return };
        let name = self.character.name().map(str::to_owned);
        let low = Rect::from_min_max(Pos2::new(room.left(), room.bottom() - 34.0), room.max);
        self.render_character(ui, pal, "play", &skin, name.as_deref(), Rect::from_min_max(room.min, Pos2::new(room.right(), low.top() - 14.0)));
        self.skin_buttons(ui, pal, low, true);
    }

    /// "Import skin", and "Skins" when that page is not open. In the middle of `row`.
    pub(super) fn skin_buttons(&mut self, ui: &mut egui::Ui, pal: &Palette, row: Rect, more: bool) {
        let wide = |ui: &egui::Ui, s: &str| ui.painter().layout_no_wrap(t(s).to_owned(), bold(13.5), pal.ink).size().x + 24.0;
        let w = wide(ui, "Import skin") + if more { wide(ui, "All skins") + 8.0 } else { 0.0 };
        let mut line = ui.new_child(UiBuilder::new().max_rect(Rect::from_min_size(Pos2::new(row.center().x - w * 0.5, row.top()), Vec2::new(w + 4.0, 32.0))).layout(egui::Layout::left_to_right(egui::Align::Center)));
        line.spacing_mut().item_spacing.x = 8.0;
        if accent_button(&mut line, pal, "Import skin", true).clicked() {
            self.import_skin();
        }
        if more && button(&mut line, pal, "All skins", true).clicked() {
            self.open_tab(Tab::Skins);
        }
    }

    pub(super) fn shown_key(&self) -> String {
        if self.character.owned.iter().any(|o| o.name == self.cfg.shown_skin) { self.cfg.shown_skin.clone() } else { String::new() }
    }

    fn import_skin(&mut self) {
        let Some(files) = rfd::FileDialog::new().add_filter("PNG", &["png"]).set_title(t("Pick a skin picture")).pick_files() else { return };
        self.take_skins(&files);
    }

    /// Skins from the file window, or dropped onto the launcher.
    pub(super) fn take_skins(&mut self, files: &[PathBuf]) {
        let Some(dir) = character::folder() else { return };
        for f in files {
            let r = character::bring(&dir, f);
            match &r {
                Ok(name) => {
                    logbook::info("Skins", format!("Took the skin {name}"));
                    self.cfg.shown_skin = name.clone();
                    self.cfg.show_character = true;
                    self.cfg.save();
                }
                Err(why) => logbook::warn("Skins", format!("{}: {why}", f.file_name().unwrap_or_default().to_string_lossy())),
            }
            self.skins.say(r.map(|name| Msg::with("{} is in your skins", &[&name])));
        }
        self.character.refresh();
        self.open_tab(Tab::Skins);
    }

    pub(super) fn render_skins_tab(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        ui.horizontal(|ui| {
            heading(ui, pal, "Skins");
            ui.add_space(8.0);
            pill(ui, pal, &tf("{} found", &[&self.character.owned.len()]), pal.paper_light, pal.ink);
            ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                if accent_button(ui, pal, "Import skin", true).clicked() {
                    self.import_skin();
                }
                if button(ui, pal, "Open folder", true).clicked() {
                    if let Some(d) = character::folder() {
                        let _ = fs::create_dir_all(&d);
                        win::open_path(&d);
                    }
                }
                if button(ui, pal, "Refresh", true).clicked() {
                    self.character.refresh();
                }
            });
        });
        ui.add_space(10.0);
        let all = ui.available_rect_before_wrap();
        let wide = (all.width() * 0.40).clamp(250.0, 380.0);
        let left = Rect::from_min_size(all.min, Vec2::new(wide, all.height()));
        let right = Rect::from_min_max(Pos2::new(left.right() + 18.0, all.top()), all.max);

        // ---- the chosen one, large
        card(ui.painter(), pal, left, pal.paper_light);
        if self.cfg.show_halftone {
            theme::halftone(&ui.painter().with_clip_rect(left.shrink(pal.line + 1.0)), left.shrink(pal.line + 3.0), pal, self.cfg.halftone_strength * 0.8);
        }
        let key = self.shown_key();
        let shown = self.character.shown(&key).cloned();
        let name = self.character.name().map(str::to_owned);
        // two buttons for your own skins: side by side, or one below the other
        let stacked = !key.is_empty() && wide < 330.0;
        let foot = if stacked { 116.0 } else { 78.0 };
        match &shown {
            Some(skin) => {
                let room = Rect::from_min_max(left.min + Vec2::new(10.0, 12.0), left.max - Vec2::new(10.0, foot));
                self.render_character(ui, pal, "page", skin, name.as_deref(), room);
            }
            None => {
                let room = Rect::from_min_max(left.min + Vec2::new(24.0, 66.0), left.max - Vec2::new(24.0, 14.0));
                self.render_pose(ui, pal, "skins", "look", room);
                let mut words = ui.new_child(UiBuilder::new().max_rect(Rect::from_min_max(left.min + Vec2::new(20.0, 16.0), Pos2::new(left.right() - 20.0, left.top() + 66.0))));
                words.vertical_centered(|ui| ui.add(Label::new(RichText::new(t("Play once with Yorune, and your character shows up here")).font(bold(14.5)).color(pal.ink)).wrap()));
            }
        }
        if let Some(skin) = &shown {
            let strip = Rect::from_min_max(Pos2::new(left.left() + 3.0, left.bottom() - foot - 4.0), left.max - Vec2::splat(3.0));
            ui.painter().rect_filled(strip, pal.cr(10.0), pal.paper_light);
            ui.painter().hline(strip.x_range().shrink(12.0), strip.top(), Stroke::new(1.4_f32, pal.paper_deep));
            let mut low = ui.new_child(UiBuilder::new().max_rect(Rect::from_min_max(Pos2::new(left.left() + 16.0, left.bottom() - foot), left.max - Vec2::new(16.0, 10.0))));
            low.vertical_centered(|ui| {
                let word = if skin.slim { "Slim arms" } else { "Wide arms" };
                let what = if key.is_empty() { t("The skin you wear in the game").to_owned() } else { format!("{key}  -  {}", t(word)) };
                ui.add(Label::new(RichText::new(what).font(body(13.0)).color(pal.ink_soft)).truncate());
                ui.add_space(4.0);
                let here = self.locker.picks.skin == key;
                if !here || !key.is_empty() {
                    let mut wear = false;
                    let mut pack = false;
                    let side_by_side = egui::Layout::left_to_right(egui::Align::Center);
                    ui.with_layout(if stacked { egui::Layout::top_down(egui::Align::Center) } else { side_by_side }, |ui| {
                        wear = accent_button(ui, pal, if here { "Take it off" } else { "Wear it now" }, true).on_hover_text(t("At once, also while you play")).clicked();
                        if !key.is_empty() {
                            pack = button(ui, pal, "Use in Minecraft", true).on_hover_text(t("For good, also without Yorune")).clicked();
                        }
                    });
                    if wear {
                        self.locker.picks.skin = if here { String::new() } else { key.clone() };
                        self.locker.keep();
                        self.skins.say(Ok(Msg::new(if self.locker.picks.skin.is_empty() { "Your own skin is back" } else { "It is on in the game" })));
                    }
                    if pack {
                        let r = character::write_pack(&key, skin);
                        match &r {
                            Ok(file) => {
                                logbook::info("Skins", format!("Handed the skin {key} to Minecraft as {}", file.display()));
                                win::open_path(file);
                            }
                            Err(why) => logbook::problem("Skins", *why),
                        }
                        self.skins.say(r.map(|_| Msg::new("Minecraft opens and takes it. Then pick it there: Dressing Room, Classic Skins")));
                    }
                } else {
                    ui.add(Label::new(RichText::new(t("Drag to turn it, click to say hello")).font(body(12.5)).color(pal.ink_soft)).truncate());
                }
            });
        }

        // ---- all of them
        let mut ui = ui.new_child(UiBuilder::new().max_rect(right));
        let ui = &mut ui;
        let word = self.skins.note.shown();
        if !word.is_empty() {
            ui.add(Label::new(RichText::new(word).font(bold(13.5)).color(if self.skins.bad { pal.status_err } else { pal.status_ok })).wrap());
            ui.add_space(6.0);
        }
        let mut list: Vec<(String, Option<Skin>)> = vec![(String::new(), self.character.me.skin.clone())];
        list.extend(self.character.owned.iter().map(|o| (o.name.clone(), Some(o.skin.clone()))));
        let (mut pick, mut gone) = (None, None);
        let bottom = 44.0;
        ScrollArea::vertical().id_salt("skins").max_height(ui.available_height() - bottom).auto_shrink([false, false]).show(ui, |ui| {
            let gap = 12.0;
            let room = ui.available_width() - 8.0;
            let n = (((room + gap) / (132.0 + gap)).floor() as usize).max(1);
            let size = Vec2::new((room - gap * (n - 1) as f32) / n as f32, 178.0);
            let rows = (list.len() + 1).div_ceil(n);
            for row in 0..rows {
                let (line, _) = ui.allocate_exact_size(Vec2::new(room, size.y + gap), Sense::hover());
                for col in 0..n {
                    let i = row * n + col;
                    if i > list.len() {
                        break;
                    }
                    let r = Rect::from_min_size(line.min + Vec2::new(col as f32 * (size.x + gap), 2.0), size - Vec2::new(0.0, 4.0));
                    if !ui.is_rect_visible(r) {
                        continue;
                    }
                    let resp = ui.interact(r, ui.id().with(("skin", i)), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
                    let hot = ui.ctx().animate_bool_with_time(resp.id.with("hot"), resp.hovered(), 0.12);
                    let r = r.translate(Vec2::new(0.0, -2.0 * hot));
                    let p = ui.painter().clone();
                    if i == list.len() {
                        // the last one is empty: a click brings another
                        p.rect(r, pal.cr(12.0), pal.paper.lerp_to_gamma(pal.paper_light, hot), Stroke::new(pal.line, pal.ink_soft), StrokeKind::Inside);
                        let c = r.center() - Vec2::new(0.0, 12.0);
                        for d in [Vec2::new(13.0 + hot * 2.0, 0.0), Vec2::new(0.0, 13.0 + hot * 2.0)] {
                            p.line_segment([c - d, c + d], Stroke::new(3.0_f32, pal.ink_soft));
                        }
                        let word = t("Import skin");
                        p.text(Pos2::new(c.x, r.bottom() - 24.0), Align2::CENTER_CENTER, word, theme::fit(&p, word, bold(13.0), size.x - 14.0), pal.ink_soft);
                        if resp.clicked() {
                            pick = Some(None);
                        }
                        continue;
                    }
                    let (name, skin) = &list[i];
                    let on = *name == key;
                    if on {
                        p.rect_filled(r.translate(Vec2::new(0.0, 4.0)), pal.cr(12.0), pal.ink);
                    }
                    card(&p, pal, r, if on { pal.accent } else { pal.paper_light.lerp_to_gamma(pal.paper_deep, hot) });
                    let fg = if on { pal.accent_fg } else { pal.ink };
                    if let Some(skin) = skin {
                        let tex = self.skins.picture(ui.ctx(), name, self.character.turn, skin);
                        let unit = (r.height() - 46.0) / 34.5;
                        let look = Look { yaw: 0.42 + hot * 0.5, pitch: 0.12, head: Vec2::new(-0.2 - hot * 0.35, 0.0), walk: hot * 0.35, wave: 0.0, breath: 0.0 };
                        paint(&p, &tex, skin.slim, Pos2::new(r.center().x, r.bottom() - 38.0), unit, &look, if pal.is_dark { Color32::from_rgb(0x0C, 0x0A, 0x08) } else { pal.ink }, 1.3);
                    } else {
                        p.text(r.center() - Vec2::new(0.0, 12.0), Align2::CENTER_CENTER, "?", black(46.0), pal.ink_soft);
                    }
                    let word = if name.is_empty() { t("From the game") } else { name };
                    let galley = p.layout_no_wrap(word.to_owned(), theme::fit(&p, word, bold(13.0), size.x - 16.0), fg);
                    p.with_clip_rect(r.shrink(6.0)).galley(Pos2::new((r.center().x - galley.size().x * 0.5).max(r.left() + 8.0), r.bottom() - 27.0), galley, fg);
                    if !name.is_empty() && (hot > 0.0 || on) {
                        let x = Rect::from_center_size(r.right_top() + Vec2::new(-17.0, 17.0), Vec2::splat(20.0));
                        let over = ui.interact(x, ui.id().with(("gone", i)), Sense::click()).on_hover_text(t("Take it out of the list")).on_hover_cursor(egui::CursorIcon::PointingHand);
                        let s = Stroke::new(2.2_f32, if over.hovered() { pal.status_err } else { fg });
                        for (a, b) in [(Vec2::new(-4.5, -4.5), Vec2::new(4.5, 4.5)), (Vec2::new(-4.5, 4.5), Vec2::new(4.5, -4.5))] {
                            p.line_segment([x.center() + a, x.center() + b], s);
                        }
                        if over.clicked() {
                            gone = Some(name.clone());
                            continue;
                        }
                    }
                    if resp.clicked() {
                        pick = Some(Some(name.clone()));
                    }
                }
            }
        });
        ui.add_space(8.0);
        ui.horizontal(|ui| {
            if toggle(ui, pal, &mut self.cfg.show_character) {
                self.cfg.save();
            }
            label(ui, pal, "Show it on the Play page");
            ui.add_space(14.0);
            if toggle(ui, pal, &mut self.locker.picks.share) {
                self.locker.keep();
            }
            label(ui, pal, "Other players see it");
            ui.add_space(6.0);
            if ui.available_width() > 320.0 { ui.add(Label::new(RichText::new(t("You can also drop a skin picture onto the launcher")).font(body(12.5)).color(pal.ink_soft)).truncate()); }
        });
        match pick {
            Some(None) => self.import_skin(),
            Some(Some(name)) if gone.is_none() => {
                self.cfg.shown_skin = name;
                self.cfg.save();
            }
            _ => {}
        }
        if let Some(name) = gone {
            // not deleted for good: it goes into a folder beside them
            if let Some(d) = character::folder() {
                let old = d.join("Removed");
                let _ = fs::create_dir_all(&old);
                let r = fs::rename(d.join(format!("{name}.png")), old.join(format!("{name}.png"))).map(|()| Msg::with("{} is in the folder Removed now", &[&name])).map_err(|_| "The skin could not be saved");
                self.skins.say(r);
            }
            self.character.refresh();
        }
    }

    /// How long you played, by day: a click on a day shows it, the arrows go to other weeks, the small calendar opens all of it.
    pub(super) fn render_play_time(&mut self, ui: &mut egui::Ui, pal: &Palette, width: f32) {
        let today = character::today();
        let state = &mut self.skins.history;
        let chosen = state.day.filter(|d| *d <= today).unwrap_or(today);
        let last = today - state.back * 7;
        let week = self.character.times.week(last);
        let first = self.character.times.first_day().unwrap_or(today);
        let (r, _) = ui.allocate_exact_size(Vec2::new(width, 96.0), Sense::hover());
        let p = ui.painter().clone();
        card(&p, pal, r, pal.paper_light);
        let x = r.left() + 18.0;
        let bars = Rect::from_min_max(Pos2::new(r.right() - (width * 0.44).clamp(150.0, 200.0) - 12.0, r.top() + 16.0), r.max - Vec2::new(36.0, 28.0));
        let room = bars.left() - 24.0 - x - 10.0;

        // ---- the chosen day
        let word = day_name(chosen, today);
        p.text(Pos2::new(x, r.top() + 21.0), Align2::LEFT_CENTER, &word, theme::fit(&p, &word, black(12.0), room), pal.ink_soft);
        let word = spell(self.character.times.on(chosen));
        let font = theme::fit(&p, &word, black(22.0), room - 32.0);
        let wide = p.layout_no_wrap(word.clone(), font.clone(), pal.ink).size().x;
        p.text(Pos2::new(x, r.top() + 46.0), Align2::LEFT_CENTER, &word, font, pal.ink);
        let open = Rect::from_center_size(Pos2::new(x + wide + 20.0, r.top() + 45.0), Vec2::new(24.0, 24.0));
        let resp = ui.interact(open.expand(3.0), ui.id().with("all days"), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand).on_hover_text(t("All days"));
        let hot = ui.ctx().animate_bool_with_time(resp.id, resp.hovered(), 0.12);
        let c = pal.ink_soft.lerp_to_gamma(pal.accent, hot);
        p.rect_stroke(open.shrink(3.0), pal.cr(4.0), Stroke::new(1.9_f32, c), StrokeKind::Inside);
        p.hline(open.shrink(4.0).x_range(), open.top() + 9.0, Stroke::new(1.7_f32, c));
        for k in [-4.0, 4.0] {
            p.vline(open.center().x + k, (open.top() + 1.0)..=(open.top() + 5.0), Stroke::new(1.9_f32, c));
        }
        p.rect_filled(Rect::from_center_size(open.center() + Vec2::new(2.5, 4.0), Vec2::splat(4.0)), CornerRadius::ZERO, c);
        if resp.clicked() {
            let (y, m, _) = character::date_of(chosen);
            state.month = Some((y, m));
        }
        let word = tf("{} in seven days", &[&spell(week.iter().sum())]);
        p.text(Pos2::new(x, r.top() + 73.0), Align2::LEFT_CENTER, &word, theme::fit(&p, &word, body(13.0), room), pal.ink_soft);

        // ---- the week
        let most = week.iter().copied().max().unwrap_or(0).max(3600) as f32;
        let step = bars.width() / 7.0;
        for (i, s) in week.into_iter().enumerate() {
            let day = last - 6 + i as i64;
            let c = bars.left() + step * (i as f32 + 0.5);
            let full = Rect::from_min_max(Pos2::new(c - step * 0.32, bars.top()), Pos2::new(c + step * 0.32, bars.bottom()));
            let hit = Rect::from_min_max(Pos2::new(c - step * 0.5, bars.top() - 6.0), Pos2::new(c + step * 0.5, bars.bottom() + 18.0));
            let resp = ui.interact(hit, ui.id().with(("day", i)), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
            let hot = ui.ctx().animate_bool_with_time(resp.id, resp.hovered(), 0.1);
            let on = day == chosen;
            p.rect_filled(full, pal.cr(4.0), pal.paper_deep.lerp_to_gamma(pal.ink_soft, hot * 0.35));
            if s > 0 {
                let h = (bars.height() * s as f32 / most).max(5.0);
                let bar = Rect::from_min_max(Pos2::new(full.left(), full.bottom() - h), full.max);
                p.rect(bar, pal.cr(4.0), if on { pal.accent } else { pal.ink_soft }, Stroke::new(1.3_f32, pal.ink), StrokeKind::Inside);
            }
            p.text(Pos2::new(c, bars.bottom() + 12.0), Align2::CENTER_CENTER, t(weekday(day)), if on { black(11.0) } else { bold(10.5) }, if on { pal.ink } else { pal.ink_soft });
            if on {
                p.hline((c - 5.0)..=(c + 5.0), bars.bottom() + 20.0, Stroke::new(2.0_f32, pal.accent));
            }
            if resp.clicked() {
                state.day = Some(day);
            }
            resp.on_hover_text(format!("{}: {}", day_name(day, today), spell(s)));
        }
        // ---- other weeks
        let mid = bars.center().y;
        if arrow(ui, pal, Pos2::new(bars.left() - 13.0, mid), false, last - 7 >= first, "Earlier") {
            state.back += 1;
            state.day = Some(last - 7);
        }
        if arrow(ui, pal, Pos2::new(bars.right() + 13.0, mid), true, state.back > 0, "Later") {
            state.back -= 1;
            state.day = if state.back == 0 { None } else { Some(last + 7) };
        }
    }

    /// Every day there is, a month at a time, over the page.
    pub(super) fn render_calendar(&mut self, ctx: &egui::Context, pal: &Palette) {
        let Some((y, m)) = self.skins.history.month else { return };
        let today = character::today();
        let screen = ctx.screen_rect();
        let size = Vec2::new((screen.width() - 60.0).min(620.0), (screen.height() - 60.0).min(520.0));
        let r = Rect::from_center_size(screen.center(), size);
        let mut close = ctx.input(|i| i.key_pressed(egui::Key::Escape));
        egui::Area::new(egui::Id::new("play time")).order(egui::Order::Foreground).fixed_pos(screen.min).show(ctx, |ui| {
            ui.set_clip_rect(screen);
            let back = ui.interact(screen, ui.id().with("outside"), Sense::click());
            let p = ui.painter().clone();
            p.rect_filled(screen, CornerRadius::ZERO, Color32::from_black_alpha(120));
            ui.interact(r, ui.id().with("inside"), Sense::click());
            close |= back.clicked();
            p.rect_filled(r.translate(Vec2::new(0.0, 6.0)), pal.cr(16.0), pal.ink);
            p.rect(r, pal.cr(16.0), pal.paper, Stroke::new((pal.line + 0.5).max(2.0), pal.ink), StrokeKind::Inside);
            let times = &self.character.times;
            let state = &mut self.skins.history;
            let chosen = state.day.filter(|d| *d <= today).unwrap_or(today);

            // ---- the head: what it is, the month, and out
            let top = r.top() + 32.0;
            p.text(Pos2::new(r.left() + 24.0, top), Align2::LEFT_CENTER, t("Play time"), theme::fit(&p, t("Play time"), black(22.0), size.x * 0.3), pal.ink);
            let x = Rect::from_center_size(Pos2::new(r.right() - 30.0, top), Vec2::splat(28.0));
            let resp = ui.interact(x, ui.id().with("x"), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
            let s = Stroke::new(2.6_f32, if resp.hovered() { pal.status_err } else { pal.ink });
            p.line_segment([x.center() - Vec2::splat(6.0), x.center() + Vec2::splat(6.0)], s);
            p.line_segment([x.center() + Vec2::new(-6.0, 6.0), x.center() + Vec2::new(6.0, -6.0)], s);
            close |= resp.clicked();
            let word = format!("{} {y}", t(MONTHS[(m - 1) as usize]));
            let mid = Pos2::new(r.center().x + 30.0, top);
            p.text(mid, Align2::CENTER_CENTER, &word, theme::fit(&p, &word, bold(16.0), 150.0), pal.ink);
            let begins = character::day_number(y, m, 1);
            let next = if m == 12 { (y + 1, 1) } else { (y, m + 1) };
            let ends = character::day_number(next.0, next.1, 1);
            let first = times.first_day().unwrap_or(today);
            if arrow(ui, pal, mid - Vec2::new(94.0, 0.0), false, begins > first, "Earlier") {
                state.month = Some(if m == 1 { (y - 1, 12) } else { (y, m - 1) });
            }
            if arrow(ui, pal, mid + Vec2::new(94.0, 0.0), true, ends <= today, "Later") {
                state.month = Some(next);
            }

            // ---- the days
            let foot = 84.0;
            let grid = Rect::from_min_max(Pos2::new(r.left() + 22.0, r.top() + 84.0), Pos2::new(r.right() - 22.0, r.bottom() - foot - 12.0));
            let lead = (begins + 3).rem_euclid(7);
            let rows = (lead + ends - begins + 6) / 7;
            let cell = Vec2::new(grid.width() / 7.0, grid.height() / rows as f32);
            for (i, name) in DAYS.into_iter().enumerate() {
                p.text(Pos2::new(grid.left() + cell.x * (i as f32 + 0.5), grid.top() - 13.0), Align2::CENTER_CENTER, t(name), bold(12.0), pal.ink_soft);
            }
            let most = (begins..ends).map(|d| times.on(d)).max().unwrap_or(0).max(3600) as f32;
            for day in begins..ends {
                let k = lead + day - begins;
                let c = Rect::from_min_size(grid.min + Vec2::new(cell.x * (k % 7) as f32, cell.y * (k / 7) as f32), cell).shrink(3.0);
                let s = times.on(day);
                let ahead = day > today;
                let resp = ui.interact(c, ui.id().with(("cell", day)), if ahead { Sense::hover() } else { Sense::click() });
                let hot = ui.ctx().animate_bool_with_time(resp.id, resp.hovered() && !ahead, 0.1);
                let on = day == chosen;
                let c = c.translate(Vec2::new(0.0, -1.5 * hot));
                let part = if s < 60 { 0.0 } else { 0.18 + 0.82 * s as f32 / most };
                let fill = if ahead { pal.paper } else { pal.paper_light.lerp_to_gamma(pal.accent, part) };
                let line = if on { Stroke::new(2.8_f32, pal.ink) } else if ahead { Stroke::new(1.0_f32, pal.paper_deep) } else { Stroke::new(1.2_f32, pal.ink_soft) };
                p.rect(c, pal.cr(8.0), fill, line, StrokeKind::Inside);
                let fg = if ahead { pal.paper_deep } else if part > 0.55 { pal.accent_fg } else { pal.ink };
                p.text(c.left_top() + Vec2::new(8.0, 6.0), Align2::LEFT_TOP, (day - begins + 1).to_string(), if day == today { black(12.0) } else { bold(11.5) }, fg);
                if s >= 60 {
                    p.text(c.center() + Vec2::new(0.0, if cell.y > 46.0 { 7.0 } else { 5.0 }), Align2::CENTER_CENTER, format!("{}:{:02}", s / 3600, s / 60 % 60), bold(14.0), fg);
                }
                if resp.clicked() {
                    state.day = Some(day);
                    state.back = (today - day) / 7;
                }
            }

            // ---- below: the chosen day, this month, the longest day, all of it
            let low = Rect::from_min_max(Pos2::new(r.left() + 22.0, r.bottom() - foot), r.max - Vec2::new(22.0, 18.0));
            let best = times.days.iter().max_by_key(|d| *d.1).map(|d| (*d.0, *d.1));
            let month: u32 = (begins..ends).map(|d| times.on(d)).sum();
            let facts = [(day_name(chosen, today), spell(times.on(chosen)), true), (t("THIS MONTH").to_owned(), spell(month), false), (t("LONGEST DAY").to_owned(), best.map_or_else(|| "-".into(), |b| spell(b.1)), false), (t("ALTOGETHER").to_owned(), spell(times.total.min(u64::from(u32::MAX)) as u32), false)];
            let w = (low.width() - 30.0) / 4.0;
            for (i, (name, what, on)) in facts.into_iter().enumerate() {
                let c = Rect::from_min_size(low.min + Vec2::new(i as f32 * (w + 10.0), 0.0), Vec2::new(w, low.height()));
                p.rect(c, pal.cr(10.0), if on { pal.ink } else { pal.paper_light }, Stroke::new(pal.line, pal.ink), StrokeKind::Inside);
                let (a, b) = if on { (pal.paper_deep, pal.paper) } else { (pal.ink_soft, pal.ink) };
                p.text(c.left_top() + Vec2::new(12.0, 19.0), Align2::LEFT_CENTER, &name, theme::fit(&p, &name, black(10.5), w - 20.0), a);
                p.text(c.left_top() + Vec2::new(12.0, 43.0), Align2::LEFT_CENTER, &what, theme::fit(&p, &what, black(16.0), w - 20.0), b);
            }
        });
        if close {
            self.skins.history.month = None;
        }
    }

    /// How many play with Yorune right now, at the left end of `room`. Returns how much of it is taken.
    pub(super) fn render_live(&mut self, ui: &mut egui::Ui, pal: &Palette, room: Rect) -> f32 {
        let Some(n) = self.live.count.filter(|_| self.cfg.welcomed) else { return 0.0 };
        let ctx = ui.ctx().clone();
        let long = tf("{} playing with Yorune", &[&n]);
        let word = if room.width() > 560.0 { long.clone() } else if room.width() > 330.0 { tf("{} live", &[&n]) } else { n.to_string() };
        let font = bold(13.0);
        let w = ui.painter().layout_no_wrap(word.clone(), font.clone(), pal.ink).size().x + 40.0;
        if room.width() < w {
            return 0.0;
        }
        let r = Rect::from_min_size(Pos2::new(room.left(), room.center().y - 14.0), Vec2::new(w, 28.0));
        let resp = ui.interact(r, ui.id().with("live"), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
        let hot = ctx.animate_bool_with_time(resp.id.with("hot"), resp.hovered(), 0.12);
        ui.painter().rect(r, pal.cr(14.0), pal.paper_light.lerp_to_gamma(pal.paper_deep, hot), Stroke::new(pal.line, pal.ink), StrokeKind::Inside);
        let dot = Pos2::new(r.left() + 16.0, r.center().y);
        let green = Color32::from_rgb(0x2F, 0xA3, 0x5B);
        if self.cfg.mascot_animated {
            // a ring that spreads, now and then
            let e = (ctx.input(|i| i.time) as f32 * 0.55).fract();
            ui.painter().circle_stroke(dot, 4.5 + e * 6.0, Stroke::new(1.6_f32, green.gamma_multiply(1.0 - e)));
            ctx.request_repaint_after(Duration::from_millis(50));
        }
        ui.painter().circle(dot, 4.5, green, Stroke::new(1.2_f32, pal.ink));
        ui.painter().text(Pos2::new(r.left() + 28.0, r.center().y), Align2::LEFT_CENTER, word, font, pal.ink);
        if resp.clicked() {
            self.open_tab(Tab::Settings);
            self.open_settings(Some(super::settings_page::Part::News));
        }
        resp.on_hover_text(format!("{long}\n{}", t("Everybody who has the game open with the client in it, counted anew every five minutes")));
        w
    }
}
