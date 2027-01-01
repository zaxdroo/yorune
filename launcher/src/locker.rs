//! The Locker: what there is to wear and to do, what you picked, and a small drawer for it.
//!
//! The data is made by `locker_26_71.py` in the client's folder, which also says how it is laid out. The client reads the very same bytes and
//! does the same sums (`locker_26_71.h`), so what moves here is what moves in the game.
use crate::character::{sides, Skin, OVER, PARTS};
use std::fs;
use std::path::PathBuf;
use std::sync::LazyLock;

static BYTES: &[u8] = include_bytes!("../assets/locker.bin");

/// A place: to its left, up from the ground, to its front. In pixels of a skin.
pub type P3 = [f32; 3];
pub type Pose = [f32; 24];

pub const KINDS: [&str; 9] = ["wings", "head", "back", "tail", "aura", "pet", "face", "hands", "feet"];
/// The wheel has two pages.
pub const SLOTS: usize = 16;
pub const PAGE: usize = 8;

pub struct Model {
    pub name: &'static str,
    pub tip: &'static str,
    /// a place in KINDS, 9: comes with an emote
    pub kind: usize,
    bone: usize,
    twice: bool,
    parts: std::ops::Range<usize>,
    colours: usize,
    how: u8,
    pub count: usize,
    life: f32,
    radius: f32,
    rise: f32,
    flat: bool,
}
struct Part {
    parent: Option<usize>,
    moves: u8,
    glow: bool,
    px: f32,
    at: P3,
    rot: P3,
    amp: P3,
    origin: P3,
    speed: f32,
    phase: f32,
    quads: std::ops::Range<usize>,
}
pub struct Clip {
    keys: std::ops::Range<usize>,
    pub length: f32,
    pub repeats: bool,
    pub effect: Option<usize>,
    pub best: f32,
}
pub struct Emote {
    pub name: &'static str,
    pub tip: &'static str,
    pub clip: Clip,
}
pub struct Walk {
    pub name: &'static str,
    pub tip: &'static str,
    /// standing, walking, running, in the air
    pub clips: Vec<Clip>,
}
pub struct Data {
    pub models: Vec<Model>,
    parts: Vec<Part>,
    pub emotes: Vec<Emote>,
    pub walks: Vec<Walk>,
    keys: Vec<(f32, Pose)>,
    quads: usize,
    colours: usize,
}

fn u16_at(at: usize) -> usize {
    usize::from(u16::from_le_bytes([BYTES[at], BYTES[at + 1]]))
}
fn i16_at(at: usize) -> f32 {
    f32::from(i16::from_le_bytes([BYTES[at], BYTES[at + 1]]))
}
fn u32_at(at: usize) -> usize {
    u32::from_le_bytes([BYTES[at], BYTES[at + 1], BYTES[at + 2], BYTES[at + 3]]) as usize
}
fn text(at: usize, most: usize) -> &'static str {
    let b = &BYTES[at..(at + most).min(BYTES.len())];
    std::str::from_utf8(&b[..b.iter().position(|c| *c == 0).unwrap_or(b.len())]).unwrap_or("")
}

pub static DATA: LazyLock<Data> = LazyLock::new(|| {
    let list = |i: usize| u32_at(12 + 4 * i);
    let (texts, three) = (list(7), |at: usize, by: f32| -> P3 { std::array::from_fn(|k| i16_at(at + 2 * k) / by) });
    let clip = |at: usize| {
        let (n, first) = (u16_at(at), u16_at(at + 2));
        Clip { keys: first..first + n, length: u16_at(at + 4) as f32 * 0.01, repeats: BYTES[at + 6] & 1 == 1, effect: usize::from(BYTES[at + 7]).checked_sub(1), best: f32::from(BYTES[at + 9]) * 0.01 }
    };
    let models = (0..u16_at(6)).map(|i| {
        let a = list(0) + 42 * i;
        let first = u16_at(a + 28);
        Model {
            name: text(a, 22), tip: text(texts + u16_at(a + 22), 200), kind: BYTES[a + 24].into(), bone: BYTES[a + 25].into(), twice: BYTES[a + 26] == 1, parts: first..first + usize::from(BYTES[a + 27]),
            colours: u16_at(a + 32), how: BYTES[a + 34], count: BYTES[a + 35].into(), life: u16_at(a + 36) as f32 * 0.01, radius: BYTES[a + 38].into(), rise: BYTES[a + 39].into(), flat: BYTES[a + 40] == 1,
        }
    }).collect::<Vec<_>>();
    let parts = (0..models.iter().map(|m| m.parts.end).max().unwrap_or(0)).map(|i| {
        let a = list(1) + 38 * i;
        let (n, first) = (u16_at(a + 32), u32_at(a + 34));
        Part { parent: usize::try_from(BYTES[a] as i8).ok(), moves: BYTES[a + 1], glow: BYTES[a + 2] == 1, px: f32::from(BYTES[a + 3]) / 16.0, at: three(a + 4, 16.0), rot: three(a + 10, 10.0), amp: three(a + 16, 10.0), origin: three(a + 22, 16.0), speed: u16_at(a + 28) as f32 * 0.01, phase: i16_at(a + 30) * 0.01, quads: first..first + n }
    }).collect();
    let emotes = (0..u16_at(8)).map(|i| { let a = list(4) + 34 * i; Emote { name: text(a, 22), tip: text(texts + u16_at(a + 32), 200), clip: clip(a + 22) } }).collect::<Vec<_>>();
    let walks = (0..u16_at(10)).map(|i| { let a = list(5) + 72 * i; Walk { name: text(a, 22), tip: text(texts + u16_at(a + 22), 200), clips: (0..4).map(|c| clip(a + 24 + 12 * c)).collect() } }).collect::<Vec<_>>();
    let last = emotes.iter().map(|e| e.clip.keys.end).chain(walks.iter().flat_map(|w: &Walk| w.clips.iter().map(|c| c.keys.end))).max().unwrap_or(0);
    let keys = (0..last).map(|i| { let a = list(6) + 50 * i; (u16_at(a) as f32 * 0.01, std::array::from_fn(|k| i16_at(a + 2 + 2 * k) * 0.1)) }).collect();
    Data { models, parts, emotes, walks, keys, quads: list(2), colours: list(3) }
});

impl Data {
    pub fn model(&self, kind: usize, name: &str) -> Option<usize> {
        self.models.iter().position(|m| m.kind == kind && m.name == name)
    }
    pub fn emote(&self, name: &str) -> Option<usize> {
        self.emotes.iter().position(|e| e.name == name)
    }
}

// ---- what you picked -------------------------------------------------------------------------------------------------------

#[derive(Clone, PartialEq, Debug)]
pub struct Picks {
    /// the key that opens the wheel, as Windows counts them
    pub key: u8,
    /// 0 the view stays, 1 from the front, 2 from behind
    pub camera: u8,
    pub slots: [String; SLOTS],
    pub worn: [String; KINDS.len()],
    pub walk: String,
    /// one of your own skins, worn in the game. Empty: the one the game gives you
    pub skin: String,
    /// do the other players get to see that skin?
    pub share: bool,
}
impl Default for Picks {
    fn default() -> Self {
        Self { key: b'G', camera: 1, slots: std::array::from_fn(|i| DATA.emotes.get(i).filter(|_| i < PAGE).map_or(String::new(), |e| e.name.to_owned())), worn: Default::default(), walk: String::new(), skin: String::new(), share: true }
    }
}
impl Picks {
    fn file() -> Option<PathBuf> {
        Some(crate::data_dir::path()?.join("locker.txt"))
    }
    pub fn load() -> Self {
        Self::file().and_then(|f| fs::read_to_string(f).ok()).map_or_else(Self::default, |s| Self::read(&s))
    }
    fn read(s: &str) -> Self {
        let mut p = Self { slots: Default::default(), ..Self::default() };
        for line in s.lines() {
            let (k, v) = line.trim().split_once(' ').unwrap_or((line.trim(), ""));
            match k {
                "key" => p.key = v.parse().ok().filter(|k| *k > 0).unwrap_or(p.key),
                "camera" => p.camera = v.parse().ok().filter(|c| *c < 3).unwrap_or(p.camera),
                "skin" => p.skin = v.to_owned(),
                "share" => p.share = v != "0",
                "walk" if DATA.walks.iter().any(|w| w.name == v) => p.walk = v.to_owned(),
                _ => {
                    if let Some(i) = KINDS.iter().position(|n| *n == k) {
                        if DATA.model(i, v).is_some() {
                            p.worn[i] = v.to_owned();
                        }
                    } else if let Some(i) = k.strip_prefix("emote").and_then(|n| n.parse::<usize>().ok()).filter(|n| (1..=SLOTS).contains(n)) {
                        if DATA.emote(v).is_some() {
                            p.slots[i - 1] = v.to_owned();
                        }
                    }
                }
            }
        }
        p
    }
    fn write(&self) -> String {
        let mut s = format!("YORUNE LOCKER 1\nkey {}\ncamera {}\n", self.key, self.camera);
        for (i, e) in self.slots.iter().enumerate().filter(|(_, e)| !e.is_empty()) {
            s += &format!("emote{} {e}\n", i + 1);
        }
        for (k, v) in KINDS.iter().zip(&self.worn).filter(|(_, v)| !v.is_empty()) {
            s += &format!("{k} {v}\n");
        }
        if !self.walk.is_empty() {
            s += &format!("walk {}\n", self.walk);
        }
        if !self.skin.is_empty() {
            s += &format!("skin {}\n", self.skin);
        }
        if !self.share {
            s += "share 0\n";
        }
        s
    }
    /// The client looks at this file every second. In one go, so that it never reads half of it.
    pub fn save(&self) {
        let Some(f) = Self::file() else { return };
        let _ = f.parent().map(fs::create_dir_all);
        let new = f.with_extension("new");
        if fs::write(&new, self.write()).is_err() || fs::rename(&new, &f).is_err() {
            crate::logbook::problem("Locker", "What you picked could not be saved");
        }
    }
    /// When the file was last written, by us or by the Locker inside the game.
    pub fn written() -> Option<std::time::SystemTime> {
        fs::metadata(Self::file()?).and_then(|m| m.modified()).ok()
    }
    pub fn worn_models(&self) -> Vec<usize> {
        self.worn.iter().enumerate().filter_map(|(k, n)| DATA.model(k, n)).collect()
    }
}

// ---- your skins, for the Locker inside the game ------------------------------------------------------------------------------

const SIDE: usize = 64;
/// All of them in one file, 64 x 64 each: the client cannot read PNG pictures.
fn packed(skins: &[(&str, &Skin)]) -> Vec<u8> {
    let skins = &skins[..skins.len().min(64)];
    let mut out = b"YSKINS1\0".to_vec();
    out.extend((skins.len() as u32).to_le_bytes());
    out.extend([0; 4]);
    for (name, skin) in skins {
        let mut word = [0u8; 64];
        let mut n = name.len().min(63);
        while !name.is_char_boundary(n) {
            n -= 1;
        }
        word[..n].copy_from_slice(&name.as_bytes()[..n]);
        out.extend(word);
        out.extend([u8::from(skin.slim), 0, 0, 0, 0, 0, 0, 0]);
        let k = skin.side / SIDE;
        for y in 0..SIDE {
            for x in 0..SIDE {
                let i = (y * k * skin.side + x * k) * 4;
                out.extend(&skin.pixels[i..i + 4]);
            }
        }
    }
    out
}
pub fn hand_over(skins: &[(&str, &Skin)]) {
    let Some(f) = crate::data_dir::path().map(|d| d.join("locker_skins.bin")) else { return };
    let all = packed(skins);
    if fs::read(&f).is_ok_and(|old| old == all) {
        return;
    }
    let new = f.with_extension("new");
    if fs::write(&new, all).is_err() || fs::rename(&new, &f).is_err() {
        crate::logbook::problem("Locker", "Your skins could not be handed to the game");
    }
}

// ---- sums ---------------------------------------------------------------------------------------------------------------------

#[derive(Clone, Copy)]
pub struct Mat {
    r: [f32; 9],
    t: P3,
}
/// R = Rz Ry Rx, degrees.
fn rot(a: P3) -> [f32; 9] {
    let [(sx, cx), (sy, cy), (sz, cz)] = a.map(|a| a.to_radians().sin_cos());
    [cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx, sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx, -sy, cy * sx, cy * cx]
}
impl Mat {
    fn turned(a: P3, t: P3) -> Self {
        Self { r: rot(a), t }
    }
    fn way(&self, p: P3) -> P3 {
        std::array::from_fn(|i| self.r[3 * i] * p[0] + self.r[3 * i + 1] * p[1] + self.r[3 * i + 2] * p[2])
    }
    fn put(&self, p: P3) -> P3 {
        let q = self.way(p);
        std::array::from_fn(|i| q[i] + self.t[i])
    }
    fn then(&self, b: &Self) -> Self {
        let mut r = [0.0; 9];
        for i in 0..3 {
            for j in 0..3 {
                r[3 * i + j] = (0..3).map(|k| self.r[3 * i + k] * b.r[3 * k + j]).sum();
            }
        }
        Self { r, t: self.put(b.t) }
    }
    fn about(joint: P3, a: P3, shift: P3) -> Self {
        let m = Self::turned(a, [0.0; 3]);
        let back = m.way(joint);
        Self { r: m.r, t: std::array::from_fn(|i| joint[i] - back[i] + shift[i]) }
    }
}

/// The pose between two keys: a smooth line through all of them, never beyond a turning point.
pub fn pose(c: &Clip, t: f32) -> Pose {
    let keys = &DATA.keys[c.keys.clone()];
    let n = keys.len() as i32;
    let t = if c.repeats { t.rem_euclid(c.length) } else { t.clamp(0.0, keys[keys.len() - 1].0) };
    let i = keys.iter().rposition(|k| k.0 <= t + 1e-6).unwrap_or(0) as i32;
    let at = |j: i32| {
        if c.repeats {
            let k = &keys[j.rem_euclid(n) as usize];
            (k.0 + c.length * j.div_euclid(n) as f32, &k.1)
        } else {
            let k = &keys[j.clamp(0, n - 1) as usize];
            (k.0, &k.1)
        }
    };
    let ((t0, a), (t1, b), (t2, d), (t3, e)) = (at(i - 1), at(i), at(i + 1), at(i + 2));
    if n == 1 || t2 - t1 <= 1e-5 {
        return *b;
    }
    let (step, u) = (t2 - t1, (t - t1) / (t2 - t1));
    let (u2, u3) = (u * u, u * u * u);
    std::array::from_fn(|v| {
        let (mut a, b, mut d, mut e) = (a[v], b[v], d[v], e[v]);
        if c.repeats && i + 1 >= n && (d - b).abs() > 300.0 {
            // a full turn: the next round begins where this one ends
            let turn = if b > d { 360.0 } else { -360.0 };
            while (d - b).abs() > 180.0 {
                d += turn;
                e += turn;
            }
        }
        while c.repeats && i == 0 && (a - b).abs() > 300.0 {
            a += if a > b { -360.0 } else { 360.0 };
        }
        let mut m0 = (d - a) * step / (t2 - t0).max(1e-5);
        let mut m1 = (e - b) * step / (t3 - t1).max(1e-5);
        if (d - b) * (a - b) >= 0.0 {
            m0 = 0.0;
        }
        if (b - d) * (e - d) >= 0.0 {
            m1 = 0.0;
        }
        (2.0 * u3 - 3.0 * u2 + 1.0) * b + (u3 - 2.0 * u2 + u) * m0 + (3.0 * u2 - 2.0 * u3) * d + (u3 - u2) * m1
    })
}

const JOINTS: [P3; 6] = [[0.0, 24.0, 0.0], [0.0, 24.0, 0.0], [-5.0, 22.0, 0.0], [5.0, 22.0, 0.0], [-1.9, 12.0, 0.0], [1.9, 12.0, 0.0]];
/// Where each bone is: body, head, right and left arm, right and left leg.
fn bones(p: &Pose) -> [Mat; 6] {
    let a = |i: usize| [p[i], -p[i + 1], -p[i + 2]];
    let whole = Mat::turned(a(3), [p[0], p[1], p[2]]);
    let waist = whole.then(&Mat::about([0.0, 12.0, 0.0], a(6), [0.0; 3]));
    std::array::from_fn(|i| match i {
        0 => waist,
        1..=3 => waist.then(&Mat::about(JOINTS[i], a(6 + 3 * i), [0.0; 3])),
        _ => whole.then(&Mat::about(JOINTS[i], a(6 + 3 * i), [0.0; 3])),
    })
}

/// How high the middle of the body is.
pub fn middle(p: &Pose) -> f32 {
    bones(p)[0].put([0.0, 16.0, 0.0])[1]
}

fn part_at(p: &Part, t: f32, air: bool, fast: f32) -> Mat {
    use std::f32::consts::TAU;
    let s = (TAU * (t * p.speed * if air && p.moves == 2 { 2.6 } else { 1.0 } + p.phase).fract()).sin();
    let (mut at, mut r) = (p.at, p.rot);
    for i in 0..3 {
        match p.moves {
            1 => r[i] += p.amp[i] * s,
            2 => r[i] += p.amp[i] * s * if air { 2.4 } else { 1.0 },
            3 => r[i] += p.amp[i] * (t * p.speed).fract(),
            4 => at[i] += p.amp[i] * s,
            5 => r[i] += p.amp[i] * (0.15 * s + fast),
            _ => {}
        }
    }
    Mat::turned(r, at)
}

fn dice(i: usize, round: i32, what: u32) -> f32 {
    let mut h = (i as u32).wrapping_mul(374_761_393).wrapping_add((round as u32).wrapping_mul(668_265_263)).wrapping_add(what.wrapping_mul(2_246_822_519));
    h = (h ^ h >> 13).wrapping_mul(1_274_126_177);
    ((h ^ h >> 16) & 0xFFFF) as f32 / 65536.0
}
/// Where a little picture is, and how big.
fn fly(m: &Model, i: usize, t: f32) -> (P3, f32) {
    use std::f32::consts::TAU;
    let run = t / m.life + i as f32 / m.count as f32;
    let round = run.floor() as i32;
    let f = run - run.floor();
    let (b, c, turn) = (dice(i, round, 2), dice(i, round, 3), TAU * dice(i, round, 1));
    let part = |x: f32| x.clamp(0.0, 1.0);
    match m.how {
        0 => {
            let r = m.radius * (0.45 + 0.55 * b);
            ([r * turn.cos() + (f * 7.0 + turn).sin() * 0.8, 2.0 + c * 6.0 + m.rise * f, r * turn.sin()], part(f * 6.0) * part((1.0 - f) * 3.0))
        }
        1 => {
            let g = TAU * (i as f32 / m.count as f32 + t / m.life).fract();
            let y = if m.flat { 4.0 + (g * 2.0 + t).sin() } else { 16.0 + 9.0 * (g * 2.0 + i as f32 * 1.7).sin() };
            ([m.radius * g.cos(), y, m.radius * g.sin()], if m.flat { 1.0 } else { 0.75 + 0.25 * (t * 6.0 + i as f32 * 2.0).sin() })
        }
        2 => {
            let r = m.radius * b.sqrt();
            ([r * turn.cos() + (f * 6.0 + turn).sin() * 1.5, m.rise * (1.0 - f), r * turn.sin()], part(f * 8.0) * part((1.0 - f) * 8.0))
        }
        3 => {
            let s = if i & 1 == 1 { 1.0 } else { -1.0 };
            ([s * (2.0 + m.radius * f), 27.0 + 8.0 * f - m.rise * 2.6 * f * f, 4.5 + 2.0 * b * f], part((1.0 - f) * 4.0))
        }
        _ => ([(b - 0.5) * 2.0 * m.radius * (0.4 + f), 35.0 + m.rise * f, 0.0], part(f * 5.0) * part((1.0 - f) * 3.0) * (0.7 + 0.5 * f)),
    }
}

// ---- drawing ---------------------------------------------------------------------------------------------------------------------

/// A picture that knows how far away each of its dots is.
struct Canvas {
    w: usize,
    h: usize,
    dots: Vec<[u8; 4]>,
    near: Vec<f32>,
}
enum Ink<'a> {
    Plain([u8; 4]),
    /// a part of a skin: x, y, width, height, in the 64 by 64 places
    Skin(&'a Skin, [f32; 4]),
}
impl Canvas {
    /// The corners go round; the first is the top left of a picture, the second its top right.
    fn quad(&mut self, p: [P3; 4], ink: &Ink, lit: f32) {
        let (ax, ay, bx, by) = (p[1][0] - p[0][0], p[1][1] - p[0][1], p[3][0] - p[0][0], p[3][1] - p[0][1]);
        let size = ax * by - ay * bx;
        if size.abs() < 1e-6 {
            return;
        }
        let low = |k: usize| p.iter().map(|q| q[k]).fold(f32::MAX, f32::min);
        let high = |k: usize| p.iter().map(|q| q[k]).fold(f32::MIN, f32::max);
        let (x0, x1) = (low(0).floor().max(0.0) as usize, (high(0).ceil().max(0.0) as usize).min(self.w));
        let (y0, y1) = (low(1).floor().max(0.0) as usize, (high(1).ceil().max(0.0) as usize).min(self.h));
        let (za, zb) = (p[1][2] - p[0][2], p[3][2] - p[0][2]);
        let shade = |c: u8| (f32::from(c) * lit).min(255.0) as u8;
        for y in y0..y1 {
            for x in x0..x1 {
                let (dx, dy) = (x as f32 + 0.5 - p[0][0], y as f32 + 0.5 - p[0][1]);
                let (u, v) = ((dx * by - dy * bx) / size, (dy * ax - dx * ay) / size);
                // a hair more than the side itself: no gaps between neighbours
                if !(-0.004..=1.004).contains(&u) || !(-0.004..=1.004).contains(&v) {
                    continue;
                }
                let z = p[0][2] + u * za + v * zb;
                let i = y * self.w + x;
                if z <= self.near[i] {
                    continue;
                }
                let c = match ink {
                    Ink::Plain(c) => *c,
                    Ink::Skin(s, [sx, sy, sw, sh]) => {
                        let k = s.side as f32 / 64.0;
                        let (px, py) = (((sx + u.clamp(0.0, 0.999) * sw) * k) as usize, ((sy + v.clamp(0.0, 0.999) * sh) * k) as usize);
                        let q = (py * s.side + px) * 4;
                        let c = [s.pixels[q], s.pixels[q + 1], s.pixels[q + 2], s.pixels[q + 3]];
                        if c[3] < 100 {
                            continue;
                        }
                        [c[0], c[1], c[2], 255]
                    }
                };
                let c = [shade(c[0]), shade(c[1]), shade(c[2]), c[3]];
                let d = &mut self.dots[i];
                if c[3] > 250 || d[3] == 0 {
                    *d = c;
                } else {
                    let a = u32::from(c[3]);
                    for k in 0..3 {
                        d[k] = ((u32::from(c[k]) * a + u32::from(d[k]) * (255 - a)) / 255) as u8;
                    }
                    d[3] = d[3].max(c[3]);
                }
                if c[3] > 200 {
                    self.near[i] = z;
                }
            }
        }
    }

    /// An ink line around everything that is there.
    fn outline(&mut self, ink: [u8; 4], wide: f32) {
        let (w, h) = (self.w, self.h);
        let mut far: Vec<f32> = self.dots.iter().map(|d| if d[3] > 0 { 0.0 } else { 1e9 }).collect();
        let d2 = std::f32::consts::SQRT_2;
        for y in 0..h {
            for x in 0..w {
                let i = y * w + x;
                let mut f = far[i];
                if x > 0 { f = f.min(far[i - 1] + 1.0); }
                if y > 0 {
                    f = f.min(far[i - w] + 1.0);
                    if x > 0 { f = f.min(far[i - w - 1] + d2); }
                    if x + 1 < w { f = f.min(far[i - w + 1] + d2); }
                }
                far[i] = f;
            }
        }
        for y in (0..h).rev() {
            for x in (0..w).rev() {
                let i = y * w + x;
                let mut f = far[i];
                if x + 1 < w { f = f.min(far[i + 1] + 1.0); }
                if y + 1 < h {
                    f = f.min(far[i + w] + 1.0);
                    if x > 0 { f = f.min(far[i + w - 1] + d2); }
                    if x + 1 < w { f = f.min(far[i + w + 1] + d2); }
                }
                far[i] = f;
                if f > 0.0 && f < wide + 1.0 {
                    self.dots[i] = [ink[0], ink[1], ink[2], ((wide + 1.0 - f).min(1.0) * 255.0) as u8];
                }
            }
        }
    }
}

/// What to draw.
pub struct Show<'a> {
    pub skin: Option<&'a Skin>,
    pub pose: Pose,
    pub worn: &'a [usize],
    /// what comes with an emote, and for how long already
    pub effect: Option<(usize, f32)>,
    pub time: f32,
    pub air: bool,
    /// how fast it goes, 0 to 1
    pub fast: f32,
    pub yaw: f32,
    pub pitch: f32,
    /// so many dots for a pixel of the skin
    pub unit: f32,
    /// where this place is in the picture, and which place that is
    pub spot: [f32; 2],
    pub middle: P3,
    pub ink: [u8; 4],
    pub line: f32,
}

fn turned(p: P3, yaw: f32, pitch: f32) -> P3 {
    let (s, c) = yaw.sin_cos();
    let (x, z) = (p[0] * c + p[2] * s, p[2] * c - p[0] * s);
    let (s, c) = pitch.sin_cos();
    [x, p[1] * c - z * s, z * c + p[1] * s]
}

/// A picture of somebody, `w` by `h` dots, nothing behind them.
pub fn draw(w: usize, h: usize, s: &Show) -> Vec<u8> {
    let mut c = Canvas { w, h, dots: vec![[0; 4]; w * h], near: vec![f32::MIN; w * h] };
    let eye = |p: P3| {
        let q = turned(std::array::from_fn(|k| p[k] - s.middle[k]), s.yaw, s.pitch);
        [s.spot[0] + q[0] * s.unit, s.spot[1] - q[1] * s.unit, q[2] * s.unit]
    };
    let light = |n: P3, glow: bool| {
        let n = turned(n, s.yaw, s.pitch);
        let l = (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]).sqrt().max(1e-6);
        let sun = (-0.424 * n[0] + 0.707 * n[1] + 0.566 * n[2]) / l;
        (n[2], if glow { 1.0 } else { (0.66 + 0.40 * sun.max(0.0)).min(1.0) })
    };
    let at = bones(&s.pose);
    if let Some(skin) = s.skin {
        let arm = if skin.slim { 3.0 } else { 4.0 };
        let boxes: [(usize, P3, P3); 6] = [(1, [-4.0, 24.0, -4.0], [4.0, 32.0, 4.0]), (0, [-4.0, 12.0, -2.0], [4.0, 24.0, 2.0]), (2, [-4.0 - arm, 12.0, -2.0], [-4.0, 24.0, 2.0]), (3, [4.0, 12.0, -2.0], [4.0 + arm, 24.0, 2.0]), (4, [-4.0, 0.0, -2.0], [0.0, 12.0, 2.0]), (5, [0.0, 0.0, -2.0], [4.0, 12.0, 2.0])];
        for over in [false, true] {
            for (i, (bone, a, b)) in boxes.iter().enumerate() {
                let (u, v, bw, bh, bd) = PARTS[i];
                let bw = if i == 2 || i == 3 { arm as usize } else { bw };
                let (u, v) = if over { OVER[i] } else { (u, v) };
                let g = if !over { 0.0 } else { [0.5, 0.25, 0.28, 0.28, 0.22, 0.24][i] };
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
                for ((q, n), [sx, sy, sw, sh]) in faces.into_iter().zip(sides(u, v, bw, bh, bd)) {
                    let (front, lit) = light(at[*bone].way(n), false);
                    if front <= 0.0 && !over {
                        continue;
                    }
                    c.quad(q.map(|p| eye(at[*bone].put(p))), &Ink::Skin(skin, [sx as f32, sy as f32, sw as f32, sh as f32]), if front > 0.0 { lit } else { lit * 0.72 });
                }
            }
        }
    }
    // things that can be seen through come last
    for clear in [false, true] {
        for m in s.worn.iter().filter_map(|i| DATA.models.get(*i)).filter(|m| m.bone < 7) {
            let base_of = |bone: usize| match bone {
                6 => Mat::turned([0.0; 3], if s.skin.is_some() { [13.0, 25.0, -1.0] } else { [0.0; 3] }),
                b if b == 1 => at[b].then(&Mat::turned([0.0; 3], [0.0, 24.0, 0.0])),
                b => at[b],
            };
            // the second one of a pair hangs on the other arm or leg
            let bases = [base_of(m.bone), base_of(if (2..6).contains(&m.bone) { m.bone ^ 1 } else { m.bone })];
            let mut places: Vec<Mat> = Vec::new();
            for p in &DATA.parts[m.parts.clone()] {
                let own = part_at(p, s.time, s.air, s.fast);
                let own = p.parent.map_or(own, |q| places[q].then(&own));
                places.push(own);
                for (base, mirror) in bases.iter().zip([1.0, -1.0]).take(if m.twice { 2 } else { 1 }) {
                    piece(&mut c, m, p, &own, mirror, clear, &|q| eye(base.put(q)), &|n| light(base.way(n), p.glow));
                }
            }
        }
    }
    if s.line > 0.0 {
        c.outline(s.ink, s.line);
    }
    let around = s.worn.iter().filter_map(|i| DATA.models.get(*i)).filter(|m| m.bone == 7).map(|m| (m, s.time)).chain(s.effect.and_then(|(i, t)| Some((DATA.models.get(i)?, t))));
    for (m, t) in around {
        for i in 0..m.count {
            let (place, big) = fly(m, i, t);
            if big <= 0.02 {
                continue;
            }
            let mid = eye(place);
            let lean: f32 = match m.how { 2 => (t * 2.0 + i as f32).sin() * 40.0, 0 => (t * 2.5 + i as f32 * 1.3).sin() * 12.0, _ => 0.0 };
            let (sn, cs) = lean.to_radians().sin_cos();
            let p = &DATA.parts[m.parts.start + i % m.parts.len()];
            let own = Mat::turned([0.0; 3], [0.0; 3]);
            for clear in [false, true] {
                piece(&mut c, m, p, &own, 1.0, clear, &|q| { let k = s.unit * big; [mid[0] + (q[0] * cs - q[1] * sn) * k, mid[1] - (q[1] * cs + q[0] * sn) * k, mid[2] + q[2] * k] }, &|n| (n[2], 1.0));
            }
        }
    }
    c.dots.into_iter().flatten().collect()
}

#[allow(clippy::too_many_arguments)]
fn piece(c: &mut Canvas, m: &Model, p: &Part, own: &Mat, mirror: f32, clear: bool, eye: &dyn Fn(P3) -> P3, light: &dyn Fn(P3) -> (f32, f32)) {
    let swap = |q: P3| [q[0] * mirror, q[1], q[2]];
    for i in p.quads.clone() {
        let q = &BYTES[DATA.quads + 5 * i..DATA.quads + 5 * i + 5];
        let (side, k) = (usize::from(q[0] & 7), DATA.colours + 4 * (m.colours + usize::from(q[0] >> 3)));
        let colour = [BYTES[k], BYTES[k + 1], BYTES[k + 2], BYTES[k + 3]];
        if (colour[3] < 255) != clear {
            continue;
        }
        for face in if side == 6 { 4..=5 } else { side..=side } {
            let ax = face / 2;
            let (a, b) = match ax { 0 => (1, 2), 1 => (0, 2), _ => (0, 1) };
            let mut n = [0.0; 3];
            n[ax] = if face & 1 == 1 { 1.0 } else { -1.0 };
            let (front, lit) = light(swap(own.way(n)));
            if front <= 1e-4 {
                continue;
            }
            let (wide, tall) = (f32::from((q[4] & 15) + 1), f32::from((q[4] >> 4) + 1));
            let corner = |i: f32, j: f32| {
                let mut l = [0.0; 3];
                l[ax] = f32::from(q[1]) + if side == 6 && face == 5 { 1.0 } else { 0.0 };
                l[a] = f32::from(q[2]) + i * wide;
                l[b] = f32::from(q[3]) + j * tall;
                eye(swap(own.put(std::array::from_fn(|k| p.origin[k] + l[k] * p.px))))
            };
            c.quad([corner(0.0, 0.0), corner(1.0, 0.0), corner(1.0, 1.0), corner(0.0, 1.0)], &Ink::Plain(colour), lit);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn everything_is_there() {
        assert!(DATA.emotes.len() >= 50 && DATA.walks.len() == 12 && DATA.emotes[0].name == "Take the L");
        for k in 0..KINDS.len() {
            assert!(DATA.models.iter().filter(|m| m.kind == k).count() >= 5, "{}", KINDS[k]);
        }
        for m in &DATA.models {
            assert!(!m.name.is_empty() && !m.parts.is_empty() && (m.kind == KINDS.len() || !m.tip.is_empty()), "{}", m.name);
        }
        for e in &DATA.emotes {
            assert!(e.clip.length > 0.2 && !e.tip.is_empty() && e.clip.effect.is_none_or(|i| i < DATA.models.len()), "{}", e.name);
        }
    }

    #[test]
    fn a_dance_has_no_jerk() {
        for e in &DATA.emotes {
            let (mut last, n) = (pose(&e.clip, 0.0), (e.clip.length * 400.0) as usize);
            for i in 1..=n * if e.clip.repeats { 2 } else { 1 } {
                let now = pose(&e.clip, i as f32 * e.clip.length / n as f32);
                for k in 0..24 {
                    let mut d = (now[k] - last[k]).abs();
                    if k > 2 { d = d.min((d - 360.0).abs()).min((d - 720.0).abs()); }
                    assert!(d < 9.0, "{} jumps by {d} at {i}", e.name);
                }
                last = now;
            }
        }
    }

    #[test]
    fn skins_for_the_game() {
        let skin = Skin::from_pixels(128, 128, &[200; 128 * 128 * 4], Some(true)).unwrap();
        let b = packed(&[("Ünï", &skin), (&"x".repeat(90), &skin)]);
        assert_eq!(b.len(), 16 + 2 * (72 + 64 * 64 * 4));
        assert_eq!((&b[..8], b[8], &b[16..21], b[21], b[80], b[88]), (&b"YSKINS1\0"[..], 2, "Ünï".as_bytes(), 0, 1, 200));
        assert_eq!(b[16 + 72 + 16384 + 63], 0);
    }

    #[test]
    fn what_you_pick_is_kept() {
        let mut p = Picks::default();
        assert_eq!(p.slots[0], "Take the L");
        p.slots[3].clear();
        p.worn[0] = "Dragon wings".into();
        p.worn[5] = "Little Nemu".into();
        p.worn[8] = "Roller skates".into();
        p.slots[15] = "Griddy".into();
        p.walk = "Ninja".into();
        p.key = 0x70;
        p.camera = 2;
        p.skin = "My skin 2".into();
        p.share = false;
        assert_eq!(Picks::read(&p.write()), p);
        // names that are gone, and a line nobody knows
        let q = Picks::read("YORUNE LOCKER 1\nwings Nothing\nemote1 Gone\nemote99 Dab\nkey 0\ncamera 9\nhello\nhead Halo\n");
        assert_eq!((q.worn[0].as_str(), q.worn[1].as_str(), q.slots[0].as_str(), q.key, q.camera), ("", "Halo", "", b'G', 1));
    }

    #[test]
    fn everybody_can_be_drawn() {
        let skin = Skin::from_pixels(64, 64, &[255; 64 * 64 * 4], Some(false)).unwrap();
        for i in 0..DATA.models.len() {
            let show = Show { skin: Some(&skin), pose: [0.0; 24], worn: &[i], effect: None, time: 0.4, air: false, fast: 0.0, yaw: if matches!(DATA.models[i].kind, 0 | 2 | 3) { 2.7 } else { 0.4 }, pitch: 0.13, unit: 3.0, spot: [80.0, 130.0], middle: [0.0; 3], ink: [0, 0, 0, 255], line: 1.0 };
            let with = draw(160, 150, &show);
            let without = draw(160, 150, &Show { worn: &[], ..show });
            assert!(with.chunks(4).zip(without.chunks(4)).filter(|(a, b)| a != b).count() > 30, "{}", DATA.models[i].name);
        }
    }
}
