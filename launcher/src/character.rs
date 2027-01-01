//! You in Minecraft: the skin the client saw in the game, your name, and the skins you bring yourself.
use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;
use std::fs;
use std::path::{Path, PathBuf};

/// A skin, always as a square of 64 (or 128, or 256) with both arms and legs of their own.
#[derive(Clone, PartialEq, Debug)]
pub struct Skin {
    pub side: usize,
    pub pixels: Vec<u8>,
    /// arms three wide instead of four
    pub slim: bool,
}

/// One box of the body: where its sides are in the picture, and its size.
pub const PARTS: [(usize, usize, usize, usize, usize); 6] = [(0, 0, 8, 8, 8), (16, 16, 8, 12, 4), (40, 16, 4, 12, 4), (32, 48, 4, 12, 4), (0, 16, 4, 12, 4), (16, 48, 4, 12, 4)];
/// The same boxes one layer further out: hat, jacket, sleeves, trousers.
pub const OVER: [(usize, usize); 6] = [(32, 0), (16, 32), (40, 32), (48, 48), (0, 32), (0, 48)];

/// The six sides of a box in the picture: top, bottom, its right, front, its left, back. As x, y, width, height.
pub fn sides(u: usize, v: usize, w: usize, h: usize, d: usize) -> [[usize; 4]; 6] {
    [[u + d, v, w, d], [u + d + w, v, w, d], [u, v + d, d, h], [u + d, v + d, w, h], [u + d + w, v + d, d, h], [u + 2 * d + w, v + d, w, h]]
}

impl Skin {
    /// From plain pixels (red, green, blue, see-through). Only the sizes Minecraft knows.
    pub fn from_pixels(w: usize, h: usize, pixels: &[u8], slim: Option<bool>) -> Option<Self> {
        if !matches!(w, 64 | 128 | 256) || (h != w && h * 2 != w) || pixels.len() != w * h * 4 {
            return None;
        }
        let k = w / 64;
        let mut s = Self { side: w, pixels: vec![0; w * w * 4], slim: false };
        s.pixels[..pixels.len()].copy_from_slice(pixels);
        if h * 2 == w {
            // the old format has one arm and one leg: the left ones are their mirror image
            for (from, to) in [(2, 3), (4, 5)] {
                let (u, v, bw, bh, d) = PARTS[from];
                let (tu, tv, ..) = PARTS[to];
                let (a, b) = (sides(u, v, bw, bh, d), sides(tu, tv, bw, bh, d));
                for (side, target) in [(0, 0), (1, 1), (2, 4), (3, 3), (4, 2), (5, 5)] {
                    for y in 0..a[side][3] * k {
                        for x in 0..a[side][2] * k {
                            let c = s.at((a[side][0] + a[side][2]) * k - 1 - x, a[side][1] * k + y);
                            s.put(b[target][0] * k + x, b[target][1] * k + y, c);
                        }
                    }
                }
            }
            // a hat without any see-through place was never meant to be one
            if (0..16 * k).all(|y| (32 * k..64 * k).all(|x| s.at(x, y)[3] > 127)) {
                for y in 0..16 * k {
                    for x in 32 * k..64 * k {
                        s.put(x, y, [0; 4]);
                    }
                }
            }
        }
        // the fourth column of a thin arm is empty
        let gap = (20..32).all(|y| (54..56).all(|x| s.at(x * k, y * k)[3] == 0));
        s.slim = slim.unwrap_or(gap && h == w);
        // the body itself is never see-through
        for (u, v, bw, bh, d) in PARTS {
            for [x0, y0, sw, sh] in sides(u, v, bw, bh, d) {
                for y in y0 * k..(y0 + sh) * k {
                    for x in x0 * k..(x0 + sw) * k {
                        let mut c = s.at(x, y);
                        if c[3] > 0 {
                            c[3] = 255;
                            s.put(x, y, c);
                        }
                    }
                }
            }
        }
        Some(s)
    }

    fn at(&self, x: usize, y: usize) -> [u8; 4] {
        let i = (y * self.side + x) * 4;
        [self.pixels[i], self.pixels[i + 1], self.pixels[i + 2], self.pixels[i + 3]]
    }
    fn put(&mut self, x: usize, y: usize, c: [u8; 4]) {
        let i = (y * self.side + x) * 4;
        self.pixels[i..i + 4].copy_from_slice(&c);
    }

    /// Is there a face and a chest where they belong? Looks put together in the Character Creator are laid out in their own way.
    pub fn is_plain(&self) -> bool {
        let k = self.side / 64;
        [(8, 8, 8, 8), (20, 20, 8, 12), (4, 20, 4, 12)].iter().all(|&(x0, y0, w, h)| {
            let solid = (0..h).flat_map(|y| (0..w).map(move |x| (x, y))).filter(|(x, y)| self.at((x0 + x) * k, (y0 + y) * k)[3] > 0).count();
            solid * 10 >= w * h * 9
        })
    }

    pub fn from_png(bytes: &[u8]) -> Result<Self, &'static str> {
        let img = image::load_from_memory_with_format(bytes, image::ImageFormat::Png).map_err(|_| "That is not a PNG picture")?.to_rgba8();
        let (w, h) = (img.width() as usize, img.height() as usize);
        Self::from_pixels(w, h, img.as_raw(), None).filter(Self::is_plain).ok_or("That is not a skin: it has to be 64 x 64, 64 x 32 or 128 x 128")
    }

    pub fn to_png(&self) -> Vec<u8> {
        let mut out = std::io::Cursor::new(Vec::new());
        let n = self.side as u32;
        let _ = image::write_buffer_with_format(&mut out, &self.pixels, n, n, image::ExtendedColorType::Rgba8, image::ImageFormat::Png);
        out.into_inner()
    }
}

// ---- what the client saw ------------------------------------------------------------------------------------------------

#[derive(Clone, Default, Debug)]
pub struct Me {
    pub name: String,
    pub skin: Option<Skin>,
}

fn me_file() -> Option<PathBuf> {
    Some(crate::data_dir::path()?.join("me.bin"))
}

/// The client writes it while you play: a few lines of text, then the picture.
pub fn read_me(bytes: &[u8]) -> Option<Me> {
    let cut = bytes.windows(2).position(|w| w == b"\n\n")?;
    let text = String::from_utf8_lossy(&bytes[..cut]).into_owned();
    let mut lines = text.lines();
    if lines.next()? != "YORUNE ME 1" {
        return None;
    }
    let mut me = Me::default();
    let (mut size, mut slim) = ([0usize; 2], false);
    for l in lines {
        let (key, value) = l.split_once(' ').unwrap_or((l, ""));
        match key {
            "name" => me.name = value.chars().filter(|c| !c.is_control()).take(24).collect(),
            "size" => size = value.split_once(' ').and_then(|(w, h)| Some([w.parse().ok()?, h.parse().ok()?])).unwrap_or_default(),
            "slim" => slim = value == "1",
            _ => {}
        }
    }
    me.skin = Skin::from_pixels(size[0], size[1], &bytes[cut + 2..], Some(slim)).filter(Skin::is_plain);
    Some(me)
}

/// Your name as Windows knows it from the Xbox app, for before the first game.
fn xbox_name() -> Option<String> {
    use windows_sys::Win32::System::Registry::{RegGetValueW, HKEY_CURRENT_USER, RRF_RT_REG_SZ};
    let wide = |s: &str| s.encode_utf16().chain([0]).collect::<Vec<u16>>();
    for value in ["ModernGamertag", "Gamertag"] {
        let mut out = [0u16; 64];
        let mut size = std::mem::size_of_val(&out) as u32;
        let r = unsafe { RegGetValueW(HKEY_CURRENT_USER, wide("Software\\Microsoft\\XboxLive").as_ptr(), wide(value).as_ptr(), RRF_RT_REG_SZ, std::ptr::null_mut(), out.as_mut_ptr().cast(), &mut size) };
        let n = out.iter().position(|c| *c == 0).unwrap_or(0);
        if r == 0 && n > 0 {
            return Some(String::from_utf16_lossy(&out[..n]));
        }
    }
    None
}

// ---- your own skins -----------------------------------------------------------------------------------------------------

#[derive(Clone)]
pub struct Owned {
    /// without ".png"
    pub name: String,
    pub skin: Skin,
}

pub fn folder() -> Option<PathBuf> {
    Some(crate::data_dir::path()?.join("MySkins"))
}

fn tidy_name(s: &str) -> String {
    let s: String = s.chars().map(|c| if c.is_alphanumeric() || " -_".contains(c) { c } else { '_' }).take(40).collect();
    let s = s.trim().to_owned();
    if s.is_empty() { "skin".into() } else { s }
}

/// Every skin in the folder, by name.
pub fn owned(dir: &Path) -> Vec<Owned> {
    let mut all: Vec<Owned> = fs::read_dir(dir)
        .into_iter()
        .flatten()
        .flatten()
        .filter(|e| e.path().extension().is_some_and(|x| x.eq_ignore_ascii_case("png")) && e.metadata().is_ok_and(|m| m.len() < 2_000_000))
        .filter_map(|e| Some(Owned { name: e.path().file_stem()?.to_string_lossy().into_owned(), skin: Skin::from_png(&fs::read(e.path()).ok()?).ok()? }))
        .collect();
    all.sort_by_key(|o| o.name.to_lowercase());
    all.truncate(200);
    all
}

/// Copies a skin into the folder. Returns the name it has there.
pub fn bring(dir: &Path, file: &Path) -> Result<String, &'static str> {
    if fs::metadata(file).map_or(true, |m| m.len() > 2_000_000) {
        return Err("That file is too big for a skin");
    }
    let bytes = fs::read(file).map_err(|_| "That file cannot be read")?;
    Skin::from_png(&bytes)?;
    fs::create_dir_all(dir).map_err(|_| "The skin could not be saved")?;
    let base = tidy_name(&file.file_stem().unwrap_or_default().to_string_lossy());
    let mut name = base.clone();
    for n in 2.. {
        match fs::read(dir.join(format!("{name}.png"))) {
            Err(_) => break,
            Ok(there) if there == bytes => return Ok(name),
            Ok(_) => name = format!("{base} {n}"),
        }
    }
    fs::write(dir.join(format!("{name}.png")), bytes).map_err(|_| "The skin could not be saved")?;
    Ok(name)
}

// ---- a skin pack, so that Minecraft takes it ------------------------------------------------------------------------------

fn crc32(bytes: &[u8]) -> u32 {
    !bytes.iter().fold(!0u32, |mut c, b| {
        c ^= u32::from(*b);
        for _ in 0..8 {
            c = if c & 1 == 1 { c >> 1 ^ 0xEDB8_8320 } else { c >> 1 };
        }
        c
    })
}

/// A zip file without compression.
fn zip(files: &[(&str, Vec<u8>)]) -> Vec<u8> {
    let (mut out, mut list) = (Vec::new(), Vec::new());
    for (name, data) in files {
        let at = out.len() as u32;
        let mut head = Vec::new();
        for v in [20u16, 0, 0, 0, 0x5A21] {
            head.extend(v.to_le_bytes());
        }
        for v in [crc32(data), data.len() as u32, data.len() as u32] {
            head.extend(v.to_le_bytes());
        }
        head.extend((name.len() as u16).to_le_bytes());
        head.extend(0u16.to_le_bytes());
        out.extend(b"PK\x03\x04");
        out.extend(&head);
        out.extend(name.as_bytes());
        out.extend(data);
        list.extend(b"PK\x01\x02");
        list.extend(20u16.to_le_bytes());
        list.extend(&head);
        list.extend([0u8; 10]);
        list.extend(at.to_le_bytes());
        list.extend(name.as_bytes());
    }
    let at = out.len() as u32;
    out.extend(&list);
    out.extend(b"PK\x05\x06\0\0\0\0");
    for v in [files.len() as u16; 2] {
        out.extend(v.to_le_bytes());
    }
    out.extend((list.len() as u32).to_le_bytes());
    out.extend(at.to_le_bytes());
    out.extend(0u16.to_le_bytes());
    out
}

/// A number for the pack that is always the same for the same skin: bringing it in twice gives one pack.
fn number_for(what: &str, skin: &Skin) -> String {
    let mut h = [0xcbf2_9ce4_8422_2325u64, 0x9e37_79b9_7f4a_7c15];
    for b in what.bytes().chain([u8::from(skin.slim)]).chain(skin.pixels.iter().copied()) {
        h[0] = (h[0] ^ u64::from(b)).wrapping_mul(0x0100_0000_01b3);
        h[1] = (h[1] ^ h[0]).rotate_left(23).wrapping_mul(0x0100_0000_01b3);
    }
    let (a, b) = (h[0], h[1]);
    format!("{:08x}-{:04x}-4{:03x}-{:04x}-{:012x}", a >> 32, a >> 16 & 0xFFFF, a & 0xFFF, b >> 48 & 0x3FFF | 0x8000, b & 0xFFFF_FFFF_FFFF)
}

pub fn pack(name: &str, skin: &Skin) -> Vec<u8> {
    let text = |v: serde_json::Value| serde_json::to_vec_pretty(&v).unwrap_or_default();
    let geometry = if skin.slim { "geometry.humanoid.customSlim" } else { "geometry.humanoid.custom" };
    let title = tidy_name(name);
    zip(&[
        ("manifest.json", text(serde_json::json!({
            "format_version": 1,
            "header": { "name": title, "uuid": number_for("pack", skin), "version": [1, 0, 0] },
            "modules": [{ "type": "skin_pack", "uuid": number_for("module", skin), "version": [1, 0, 0] }],
        }))),
        ("skins.json", text(serde_json::json!({
            "serialize_name": "yorune", "localization_name": "yorune",
            "skins": [{ "localization_name": "mine", "geometry": geometry, "texture": "skin.png", "type": "free" }],
        }))),
        ("texts/en_US.lang", format!("skinpack.yorune={title}\nskin.yorune.mine={title}\n").into_bytes()),
        ("texts/languages.json", b"[\"en_US\"]".to_vec()),
        ("skin.png", skin.to_png()),
    ])
}

/// Writes the pack beside the skins and says where.
pub fn write_pack(name: &str, skin: &Skin) -> Result<PathBuf, &'static str> {
    let dir = folder().ok_or("The skin could not be saved")?.join("Packs");
    let file = dir.join(format!("{}.mcpack", tidy_name(name)));
    fs::create_dir_all(&dir).and_then(|()| fs::write(&file, pack(name, skin))).map_err(|_| "The skin could not be saved")?;
    Ok(file)
}

// ---- how long you play ------------------------------------------------------------------------------------------------------

#[derive(Serialize, Deserialize, Default, Clone, Debug)]
#[serde(default)]
pub struct Times {
    /// seconds, by day: days since 1970, in your time zone
    pub days: BTreeMap<i64, u32>,
    pub total: u64,
    /// the game it counted last: when that was started (seconds since 1970), and how much of it is counted
    pub game: (i64, u32),
    /// what the launcher's log knows from before is in here
    pub from_log: bool,
}

impl Times {
    pub fn load() -> Self {
        crate::data_dir::path().and_then(|d| fs::read_to_string(d.join("play_time.json")).ok()).and_then(|s| serde_json::from_str(&s).ok()).unwrap_or_default()
    }
    pub fn save(&self) {
        if let (Some(d), Ok(s)) = (crate::data_dir::path(), serde_json::to_string(self)) {
            let _ = fs::write(d.join("play_time.json"), s);
        }
    }
    pub fn add(&mut self, day: i64, seconds: u32) {
        *self.days.entry(day).or_default() += seconds;
        self.total += u64::from(seconds);
        while self.days.len() > 1100 {
            self.days.pop_first();
        }
    }
    /// A game that has been open for `age`: what is not counted of it yet. Also finds what was played while the launcher was closed.
    /// `midnight`: so many seconds ago this day began; what was before that belongs to the day before.
    pub fn playing(&mut self, now: i64, age: u32, day: i64, midnight: u32) -> bool {
        let start = now - i64::from(age);
        if (start - self.game.0).abs() > 8 {
            self.game = (start, 0);
        }
        let more = age.saturating_sub(self.game.1);
        if more < 5 {
            return false;
        }
        self.game.1 = age;
        self.add(day, more.min(midnight));
        if more > midnight {
            self.add(day - 1, (more - midnight).min(86_400));
        }
        true
    }
    /// Adds what the log tells about earlier games: each part of the day once, however many games were open, and nothing that is counted already.
    /// `zone`: seconds the clock on the wall is ahead of the world's.
    /// `open`: since when a game is open right now, by the same clock: that one is counted by itself.
    pub fn take_log(&mut self, log: &str, zone: i64, open: i64) {
        if std::mem::replace(&mut self.from_log, true) {
            return;
        }
        let until = open.min(if self.game.0 == 0 { i64::MAX } else { self.game.0 + zone });
        for (from, to) in log_games(log) {
            let (mut from, to) = (from, to.min(until));
            while from < to {
                let day = from.div_euclid(86_400);
                let end = to.min((day + 1) * 86_400);
                self.add(day, (end - from) as u32);
                from = end;
            }
        }
    }
    /// How long on that day, in seconds.
    pub fn on(&self, day: i64) -> u32 {
        self.days.get(&day).copied().unwrap_or(0)
    }
    /// The first day on record.
    pub fn first_day(&self) -> Option<i64> {
        self.days.iter().find(|d| *d.1 >= 60).map(|d| *d.0)
    }
    /// The last seven days, today last.
    pub fn week(&self, today: i64) -> [u32; 7] {
        std::array::from_fn(|i| self.days.get(&(today - 6 + i as i64)).copied().unwrap_or(0))
    }
}

/// Seconds since midnight by the clock on the wall.
pub fn since_midnight() -> u32 {
    let hms = crate::win::now_hms(); // "13:05:59"
    hms.split(':').filter_map(|x| x.split('.').next()?.trim().parse::<u32>().ok()).take(3).fold(0, |a, x| a * 60 + x)
}

/// "1 h 05 min", "2 min 07 s", "4.2 s"
fn seconds_in(text: &str) -> Option<i64> {
    let mut all = 0.0;
    let mut words = text.split_whitespace();
    while let Some(n) = words.next() {
        all += n.parse::<f64>().ok()? * match words.next()? { "h" => 3600.0, "min" => 60.0, "s" => 1.0, _ => return None };
    }
    Some(all as i64)
}

/// When games were open, out of the launcher's log: from, to, in seconds since 1970 by the clock on the wall. Put together where they overlap.
fn log_games(log: &str) -> Vec<(i64, i64)> {
    let mut all: Vec<(i64, i64)> = log
        .lines()
        .filter_map(|l| {
            let at = l.strip_prefix('[')?;
            let n: Vec<i64> = at.get(..19)?.split(|c: char| !c.is_ascii_digit()).filter_map(|x| x.parse().ok()).collect();
            let [y, mo, d, h, mi, s] = n[..] else { return None };
            let text = l.split("Game      ").nth(1)?;
            let long = if let Some(r) = text.strip_prefix("Minecraft is open (PID ") {
                r.split("started ").nth(1)?.strip_suffix(" ago)")?
            } else if text.starts_with("Minecraft closed (PID ") || text.starts_with("PID ") {
                text.split("open for ").nth(1)?.split(',').next()?
            } else {
                return None;
            };
            let end = day_number(y, mo, d) * 86_400 + h * 3600 + mi * 60 + s;
            Some((end - seconds_in(long)?.clamp(0, 7 * 86_400), end))
        })
        .collect();
    all.sort_unstable();
    let mut out: Vec<(i64, i64)> = Vec::new();
    for (from, to) in all {
        match out.last_mut() {
            Some(last) if from <= last.1 => last.1 = last.1.max(to),
            _ => out.push((from, to)),
        }
    }
    out
}

/// Days since 1970 of a date.
pub fn day_number(y: i64, m: i64, d: i64) -> i64 {
    let (y, m) = if m > 2 { (y, m - 3) } else { (y - 1, m + 9) };
    y * 365 + y.div_euclid(4) - y.div_euclid(100) + y.div_euclid(400) + (m * 153 + 2) / 5 + d - 1 - 719_468
}

/// Year, month and day.
pub fn date_of(day: i64) -> (i64, i64, i64) {
    let z = day + 719_468;
    let era = z.div_euclid(146_097);
    let e = z - era * 146_097;
    let y = (e - e / 1460 + e / 36_524 - e / 146_096) / 365;
    let d = e - (365 * y + y / 4 - y / 100);
    let m = (5 * d + 2) / 153;
    let month = if m < 10 { m + 3 } else { m - 9 };
    (y + era * 400 + i64::from(month <= 2), month, d - (153 * m + 2) / 5 + 1)
}

/// Days since 1970 by the clock on the wall.
pub fn today() -> i64 {
    let stamp = crate::win::now_stamp(); // "2027-01-01 ..."
    let mut n = stamp.split(|c: char| !c.is_ascii_digit()).filter_map(|x| x.parse::<i64>().ok());
    let (y, m, d) = (n.next().unwrap_or(1970), n.next().unwrap_or(1), n.next().unwrap_or(1));
    day_number(y, m, d)
}

// ---- all of it, for the pages -------------------------------------------------------------------------------------------------

pub struct Character {
    pub me: Me,
    pub owned: Vec<Owned>,
    pub times: Times,
    xbox: Option<String>,
    seen: Option<std::time::SystemTime>,
    /// goes up when a picture changed
    pub turn: u32,
}

impl Character {
    pub fn new() -> Self {
        let mut c = Self { me: Me::default(), owned: folder().map(|d| owned(&d)).unwrap_or_default(), times: Times::load(), xbox: xbox_name(), seen: None, turn: 0 };
        c.look_again();
        if !c.times.from_log {
            let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_secs() as i64);
            // to the quarter of an hour: the two clocks are read one after the other
            let zone = ((today() * 86_400 + i64::from(since_midnight()) - now) as f64 / 900.0).round() as i64 * 900;
            let log = crate::logbook::file().and_then(|f| fs::read(f).ok()).unwrap_or_default();
            let oldest = crate::win::minecraft_instances().into_iter().map(|(_, age)| age.as_secs() as i64).max();
            c.times.take_log(&String::from_utf8_lossy(&log), zone, oldest.map_or(i64::MAX, |age| now + zone - age));
            c.times.save();
        }
        c
    }
    /// Has the client written something new?
    pub fn look_again(&mut self) {
        let Some(file) = me_file() else { return };
        let when = fs::metadata(&file).and_then(|m| m.modified()).ok();
        if when.is_none() || when == self.seen {
            return;
        }
        // half written: the next look gets it
        if let Some(me) = fs::read(&file).ok().and_then(|b| read_me(&b)) {
            self.seen = when;
            self.me = me;
            self.turn += 1;
        }
    }
    pub fn refresh(&mut self) {
        self.owned = folder().map(|d| owned(&d)).unwrap_or_default();
        self.turn += 1;
    }
    pub fn name(&self) -> Option<&str> {
        Some(self.me.name.as_str()).filter(|n| !n.is_empty()).or(self.xbox.as_deref())
    }
    /// The chosen one of your own skins, or the one from the game.
    pub fn shown(&self, chosen: &str) -> Option<&Skin> {
        self.owned.iter().find(|o| !chosen.is_empty() && o.name == chosen).map(|o| &o.skin).or(self.me.skin.as_ref())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// every side of every part in a colour of its own
    pub fn painted(side: usize, slim: bool) -> Vec<u8> {
        let k = side / 64;
        let mut px = vec![0u8; side * side * 4];
        for (i, (u, v, w, h, d)) in PARTS.into_iter().enumerate() {
            let w = if slim && (i == 2 || i == 3) { 3 } else { w };
            for (j, [x0, y0, sw, sh]) in sides(u, v, w, h, d).into_iter().enumerate() {
                for y in y0 * k..(y0 + sh) * k {
                    for x in x0 * k..(x0 + sw) * k {
                        px[(y * side + x) * 4..][..4].copy_from_slice(&[40 * i as u8, 40 * j as u8, 90, 255]);
                    }
                }
            }
        }
        px
    }

    #[test]
    fn skins() {
        for side in [64, 128] {
            for slim in [false, true] {
                let s = Skin::from_pixels(side, side, &painted(side, slim), None).unwrap();
                assert!(s.is_plain() && s.slim == slim, "{side} {slim}");
                assert_eq!(Skin::from_png(&s.to_png()).unwrap(), s);
            }
        }
        let old = &painted(64, false)[..64 * 32 * 4];
        let s = Skin::from_pixels(64, 32, old, None).unwrap();
        assert!(!s.slim && s.is_plain());
        // the front of the left arm is the front of the right one, its outer side the other's outer side
        assert_eq!(s.at(36, 52)[..2], s.at(44, 20)[..2]);
        assert_eq!(s.at(40, 52)[..2], s.at(40, 20)[..2]);
        for (w, h) in [(64, 63), (32, 32), (65, 65), (0, 0), (512, 512)] {
            assert!(Skin::from_pixels(w, h, &vec![255; w * h * 4], None).is_none());
        }
        assert!(Skin::from_pixels(64, 64, &[0; 64 * 64 * 4], None).is_some_and(|s| !s.is_plain()));
        assert!(Skin::from_png(b"no picture").is_err());
    }

    #[test]
    fn from_the_client() {
        let mut file = b"YORUNE ME 1\nname Some One\nslim 1\nsize 64 64\n\n".to_vec();
        file.extend(painted(64, true));
        let me = read_me(&file).unwrap();
        assert!(me.name == "Some One" && me.skin.as_ref().is_some_and(|s| s.slim));
        // cut off while it is being written: a name, but no picture
        assert!(read_me(&file[..file.len() - 9]).unwrap().skin.is_none());
        assert!(read_me(b"YORUNE ME 1\nname x").is_none() && read_me(b"something\n\n").is_none() && read_me(&[]).is_none());
        for n in 0..file.len().min(400) {
            let mut bad = file.clone();
            bad[n % 45] ^= (n * 7) as u8;
            let _ = read_me(&bad);
        }
    }

    #[test]
    fn packs() {
        let s = Skin::from_pixels(64, 64, &painted(64, true), None).unwrap();
        let p = pack("My / skin", &s);
        assert!(p.starts_with(b"PK\x03\x04") && p == pack("My / skin", &s));
        let text = String::from_utf8_lossy(&p).into_owned();
        assert!(text.contains("customSlim") && text.contains("skin_pack") && text.contains("My _ skin"));
        assert_eq!(crc32(b"123456789"), 0xCBF4_3926);
        if let Ok(to) = std::env::var("YORUNE_TEST_PACK") {
            fs::write(to, &p).unwrap();
        }
    }

    #[test]
    fn bringing_skins() {
        let dir = std::env::temp_dir().join(format!("yorune_skins_{}", std::process::id()));
        let from = dir.join("from");
        fs::create_dir_all(&from).unwrap();
        let (a, b) = (Skin::from_pixels(64, 64, &painted(64, true), None).unwrap(), Skin::from_pixels(64, 64, &painted(64, false), None).unwrap());
        let file = from.join("cool.png");
        fs::write(&file, a.to_png()).unwrap();
        let mine = dir.join("mine");
        assert_eq!(bring(&mine, &file).unwrap(), "cool");
        assert_eq!(bring(&mine, &file).unwrap(), "cool"); // the same again: no second one
        fs::write(&file, b.to_png()).unwrap();
        assert_eq!(bring(&mine, &file).unwrap(), "cool 2");
        fs::write(&file, b"nothing").unwrap();
        assert!(bring(&mine, &file).is_err() && bring(&mine, &dir.join("gone.png")).is_err());
        assert_eq!(owned(&mine).iter().map(|o| (o.name.as_str(), o.skin.slim)).collect::<Vec<_>>(), [("cool", true), ("cool 2", false)]);
        fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn play_time() {
        let mut t = Times::default();
        t.add(100, 60);
        t.add(100, 30);
        t.add(97, 10);
        assert_eq!(t.week(100), [0, 0, 0, 10, 0, 0, 90]);
        assert_eq!(t.week(101)[6], 0);
        for d in 0..200 {
            t.add(d, 1);
        }
        assert!(t.days.len() == 200 && t.total == 300);
        let mut t = Times::default();
        assert!(t.playing(10_000, 600, 5, 9999) && !t.playing(10_003, 603, 5, 9999) && t.playing(10_060, 661, 5, 9999));
        assert_eq!(t.total, 661); // the clock may be a second off, and nothing counts twice
        assert!(t.playing(20_000, 30, 6, 9999) && t.total == 691);
        // open since before midnight
        assert!(t.playing(30_000, 500, 7, 100) && t.days[&7] == 100 && t.days[&6] == 430);
        assert!((20_000..60_000).contains(&today()));
        for d in (-800_000..800_000).step_by(97) {
            let (y, m, k) = date_of(d);
            assert!(day_number(y, m, k) == d && (1..=12).contains(&m) && (1..=31).contains(&k));
        }
        assert!(date_of(20_818) == (2026, 12, 31) && date_of(day_number(2028, 2, 29)) == (2028, 2, 29));
    }

    #[test]
    fn times_out_of_the_log() {
        let log = "[2026-12-30 19:01:07.984] INFO     Game      Minecraft closed (PID 1): open for 6 min 26 s, with the client, most memory 1.8 GB. Code 0\n\
                   [2026-12-31 00:30:00.000] INFO     Game      Minecraft closed (PID 2): open for 1 h 20 min, with the client, most memory 1.7 GB. Code 0\n\
                   [2026-12-31 00:10:00.000] DETAIL   Game      PID 3: open for 30 min 00 s, uses 1.9 GB of memory (most: 3.4 GB)\n\
                   [2026-12-31 10:00:00.000] INFO     Game      Minecraft is open (PID 4, started 0.7 s ago)\n\
                   [2026-12-31 10:20:00.000] DETAIL   Game      PID 4: open for 20 min 00 s, uses 1.9 GB of memory (most: 3.4 GB)\n\
                   [2026-12-31 22:23:17.212] INFO     Game      Minecraft is open (PID 5, started 2 h 07 min ago)\n\
                   [2026-12-31 11:00:00.000] INFO     Launcher  Launcher closed after 1 h 35 min\n[broken\n\n";
        let (d30, d31) = (day_number(2026, 12, 30), day_number(2026, 12, 31));
        let mut t = Times::default();
        t.take_log(log, 0, i64::MAX);
        assert_eq!(t.days[&d30], 386 + 3000); // the game over midnight is split, the second one at the same time adds nothing
        assert_eq!(t.days[&d31], 1800 + 1200 + 7620);
        let whole = t.clone();
        t.take_log(log, 0, i64::MAX);
        assert!(t.total == whole.total, "only once");
        // a game that is counted already, started 20:16:17 on the wall, which is two hours ahead
        let mut t = Times { game: (d31 * 86_400 + 20 * 3600 + 977 - 7200, 60), ..Default::default() };
        t.take_log(log, 7200, i64::MAX);
        assert_eq!(t.days[&d31], 1800 + 1200);
        assert!(t.first_day() == Some(d30) && seconds_in("nothing").is_none() && seconds_in("4.2 s") == Some(4));
    }
}
