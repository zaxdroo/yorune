//! Yorune's dynamic print-inspired theme system: light paper themes and dark ink themes,
//! each with one sharp accent color, crisp borders, and halftone shading.

use eframe::egui::{
    self, Align2, Color32, CornerRadius, FontData, FontDefinitions, FontFamily, FontId, Painter, Pos2, Rect, Response,
    Sense, Stroke, StrokeKind, TextureHandle, TextureOptions, Ui, Vec2,
};
use crate::lang::{self, t};
use crate::poses::{Drawing, DRAWINGS};
use std::collections::HashMap;
use std::ops::RangeInclusive;
use std::path::Path;

#[derive(Clone, Copy)]
pub struct ThemeDef {
    pub name: &'static str,
    pub paper: Color32,
    pub paper_deep: Color32,
    pub paper_light: Color32,
    pub ink: Color32,
    pub ink_soft: Color32,
    pub accent: [u8; 3],
    pub is_dark: bool,
}

pub const LAUNCHER_THEMES: [ThemeDef; 8] = [
    ThemeDef {
        name: "Yorune",
        paper: Color32::from_rgb(0xF1, 0xEC, 0xE0),
        paper_deep: Color32::from_rgb(0xE5, 0xDE, 0xCD),
        paper_light: Color32::from_rgb(0xFA, 0xF7, 0xEF),
        ink: Color32::from_rgb(0x15, 0x12, 0x0F),
        ink_soft: Color32::from_rgb(0x5A, 0x53, 0x49),
        accent: [0xFF, 0x62, 0x44],
        is_dark: false,
    },
    ThemeDef {
        name: "Sakura",
        paper: Color32::from_rgb(0xF6, 0xEE, 0xF0),
        paper_deep: Color32::from_rgb(0xEA, 0xDC, 0xE0),
        paper_light: Color32::from_rgb(0xFC, 0xF8, 0xF9),
        ink: Color32::from_rgb(0x1C, 0x14, 0x18),
        ink_soft: Color32::from_rgb(0x63, 0x51, 0x59),
        accent: [0xF2, 0x6D, 0x96],
        is_dark: false,
    },
    ThemeDef {
        name: "Matcha",
        paper: Color32::from_rgb(0xED, 0xF1, 0xE8),
        paper_deep: Color32::from_rgb(0xDE, 0xE5, 0xD6),
        paper_light: Color32::from_rgb(0xF6, 0xF9, 0xF3),
        ink: Color32::from_rgb(0x16, 0x1B, 0x15),
        ink_soft: Color32::from_rgb(0x51, 0x5D, 0x4E),
        accent: [0x4E, 0xA3, 0x58],
        is_dark: false,
    },
    ThemeDef {
        name: "Cobalt",
        paper: Color32::from_rgb(0xEC, 0xF0, 0xF6),
        paper_deep: Color32::from_rgb(0xDC, 0xE3, 0xEE),
        paper_light: Color32::from_rgb(0xF7, 0xF9, 0xFC),
        ink: Color32::from_rgb(0x12, 0x18, 0x24),
        ink_soft: Color32::from_rgb(0x4D, 0x58, 0x6B),
        accent: [0x3B, 0x82, 0xF6],
        is_dark: false,
    },
    ThemeDef {
        name: "Amber",
        paper: Color32::from_rgb(0xF4, 0xEC, 0xE0),
        paper_deep: Color32::from_rgb(0xE8, 0xDC, 0xC8),
        paper_light: Color32::from_rgb(0xFB, 0xF7, 0xF0),
        ink: Color32::from_rgb(0x1E, 0x17, 0x0F),
        ink_soft: Color32::from_rgb(0x64, 0x55, 0x42),
        accent: [0xE8, 0x9B, 0x22],
        is_dark: false,
    },
    ThemeDef {
        name: "Lavender",
        paper: Color32::from_rgb(0xF0, 0xEC, 0xF6),
        paper_deep: Color32::from_rgb(0xE3, 0xDC, 0xEE),
        paper_light: Color32::from_rgb(0xF8, 0xF6, 0xFC),
        ink: Color32::from_rgb(0x17, 0x13, 0x20),
        ink_soft: Color32::from_rgb(0x5B, 0x50, 0x6B),
        accent: [0x96, 0x66, 0xF5],
        is_dark: false,
    },
    ThemeDef {
        name: "Slate",
        paper: Color32::from_rgb(0x1B, 0x1E, 0x24),
        paper_deep: Color32::from_rgb(0x25, 0x2A, 0x33),
        paper_light: Color32::from_rgb(0x2D, 0x33, 0x3E),
        ink: Color32::from_rgb(0xEC, 0xEF, 0xF4),
        ink_soft: Color32::from_rgb(0xA0, 0xA8, 0xB8),
        accent: [0x48, 0xE0, 0xF5],
        is_dark: true,
    },
    ThemeDef {
        name: "Obsidian",
        paper: Color32::from_rgb(0x14, 0x12, 0x11),
        paper_deep: Color32::from_rgb(0x1E, 0x1B, 0x19),
        paper_light: Color32::from_rgb(0x26, 0x22, 0x1F),
        ink: Color32::from_rgb(0xF1, 0xEC, 0xE0),
        ink_soft: Color32::from_rgb(0xA6, 0x9C, 0x8E),
        accent: [0xFF, 0x62, 0x44],
        is_dark: true,
    },
];

#[derive(Clone, Copy)]
pub struct Palette {
    pub paper: Color32,
    pub paper_deep: Color32,
    pub paper_light: Color32,
    pub ink: Color32,
    pub ink_soft: Color32,
    pub accent: Color32,
    pub accent_light: Color32,
    pub accent_rgb: [u8; 3],
    pub accent_fg: Color32,
    pub status_ok: Color32,
    pub status_warn: Color32,
    pub status_err: Color32,
    pub log_bg: Color32,
    pub log_fg: Color32,
    pub is_dark: bool,
    pub corner_scale: f32,
    pub line: f32,
}

impl Palette {
    pub fn from_settings(theme_idx: usize, custom_accent: Option<[u8; 3]>, corners: u8, border_weight: u8) -> Self {
        let def = LAUNCHER_THEMES[theme_idx.min(LAUNCHER_THEMES.len() - 1)];
        let accent_rgb = custom_accent.unwrap_or(def.accent);
        let accent = Color32::from_rgb(accent_rgb[0], accent_rgb[1], accent_rgb[2]);
        let accent_light = accent.lerp_to_gamma(Color32::WHITE, 0.22);
        let lum = 0.299 * accent_rgb[0] as f32 + 0.587 * accent_rgb[1] as f32 + 0.114 * accent_rgb[2] as f32;
        let accent_fg = if lum > 118.0 {
            Color32::from_rgb(0x15, 0x12, 0x0F)
        } else {
            Color32::from_rgb(0xFA, 0xF7, 0xEF)
        };
        let corner_scale = match corners {
            0 => 1.0,
            1 => 0.45,
            _ => 0.0,
        };
        let line = match border_weight {
            0 => 1.4,
            1 => 2.0,
            _ => 2.8,
        };
        Self {
            paper: def.paper,
            paper_deep: def.paper_deep,
            paper_light: def.paper_light,
            ink: def.ink,
            ink_soft: def.ink_soft,
            accent,
            accent_light,
            accent_rgb,
            accent_fg,
            status_ok: if def.is_dark {
                Color32::from_rgb(0x52, 0xD6, 0x8A)
            } else {
                Color32::from_rgb(0x1F, 0x6B, 0x41)
            },
            status_warn: if def.is_dark {
                Color32::from_rgb(0xF5, 0xB8, 0x52)
            } else {
                Color32::from_rgb(0x9A, 0x4A, 0x00)
            },
            status_err: if def.is_dark {
                Color32::from_rgb(0xFF, 0x7A, 0x70)
            } else {
                Color32::from_rgb(0xB0, 0x1E, 0x14)
            },
            log_bg: if def.is_dark {
                Color32::from_rgb(0x0E, 0x0D, 0x0E)
            } else {
                def.ink
            },
            log_fg: if def.is_dark {
                def.ink
            } else {
                def.paper
            },
            is_dark: def.is_dark,
            corner_scale,
            line,
        }
    }

    pub fn cr(&self, base: f32) -> CornerRadius {
        CornerRadius::same((base * self.corner_scale).round() as u8)
    }
}

pub fn black(size: f32) -> FontId {
    FontId::new(size, FontFamily::Name("black".into()))
}
pub fn bold(size: f32) -> FontId {
    FontId::new(size, FontFamily::Name("bold".into()))
}
pub fn body(size: f32) -> FontId {
    FontId::new(size, FontFamily::Proportional)
}
pub fn mono(size: f32) -> FontId {
    FontId::new(size, FontFamily::Monospace)
}

pub struct MascotSet {
    pub hood: TextureHandle,
    pub wave: TextureHandle,
    pub blink: TextureHandle,
    pub wave_blink: TextureHandle,
    pub happy: TextureHandle,
}

pub struct Art {
    pub play_mascot: MascotSet,
    pub credits_mascot: MascotSet,
    /// Pure white alpha-cutout version of the wordmark so it can be tinted to any theme ink color.
    pub wordmark: TextureHandle,
    pub icon: TextureHandle,
    pub preview: TextureHandle,
    /// Her at the computer, for the update screen; loaded when it is first shown.
    desk: Option<([u8; 3], DeskSet)>,
    /// Her other poses, loaded when first shown.
    poses: HashMap<&'static str, ([u8; 3], Pose)>,
    play_accent: [u8; 3],
    credits_accent: [u8; 3],
    preview_accent: [u8; 3],
}

const DEFAULT_MASCOT_ACCENT: [u8; 3] = [255, 98, 68];

const PLAY_PNGS: [(&str, &[u8]); 5] = [
    ("hood", include_bytes!("../assets/girl_hood.png")),
    ("wave", include_bytes!("../assets/girl_wave.png")),
    ("blink", include_bytes!("../assets/girl_blink.png")),
    ("wave_blink", include_bytes!("../assets/girl_wave_blink.png")),
    ("happy", include_bytes!("../assets/girl_happy.png")),
];

const CREDITS_PNGS: [(&str, &[u8]); 5] = [
    ("mc_hood", include_bytes!("../assets/girl_mc_hood.png")),
    ("mc_wave", include_bytes!("../assets/girl_mc_wave.png")),
    ("mc_blink", include_bytes!("../assets/girl_mc_blink.png")),
    ("mc_wave_blink", include_bytes!("../assets/girl_mc_wave_blink.png")),
    ("mc_happy", include_bytes!("../assets/girl_mc_happy.png")),
];

/// One drawing of her, and the small picture that closes her eyes.
pub struct Pose {
    tex: TextureHandle,
    pub size: Vec2,
    shut: Option<(TextureHandle, Rect)>,
}

impl Pose {
    fn load(ctx: &egui::Context, d: &Drawing, accent: [u8; 3]) -> Self {
        let tex = |name: String, png: &[u8], at: [usize; 2]| {
            let p = eframe::icon_data::from_png_bytes(png).expect("embedded art is a valid PNG");
            let (w, h) = (p.width as usize, p.height as usize);
            let mut rgba = p.rgba;
            if accent != DEFAULT_MASCOT_ACCENT {
                let [l, t, r, b] = d.blush;
                let blush = (r > at[0] && b > at[1] && r > 0).then(|| (l.saturating_sub(at[0])..=r - at[0], t.saturating_sub(at[1])..=b - at[1]));
                recolor_mascot_rgba(&mut rgba, w, h, accent, blush);
            }
            let img = egui::ColorImage::from_rgba_unmultiplied([w, h], &rgba);
            let opts = TextureOptions { mipmap_mode: Some(egui::TextureFilter::Linear), ..TextureOptions::LINEAR };
            ctx.load_texture(name, img, opts)
        };
        let base = tex(d.name.to_owned(), d.png, [0, 0]);
        let shut = d.blink.as_ref().map(|(png, [x, y, w, h])| {
            (tex(format!("{} blink", d.name), png, [*x as usize, *y as usize]), Rect::from_min_size(Pos2::new(*x, *y), Vec2::new(*w, *h)))
        });
        Self { size: base.size_vec2(), tex: base, shut }
    }

    /// Turned around her feet by `angle`.
    pub fn paint(&self, p: &Painter, rect: Rect, angle: f32, shut: bool) {
        image_tilted(p, &self.tex, rect, angle);
        if let Some((tex, at)) = self.shut.as_ref().filter(|_| shut) {
            let k = Vec2::new(rect.width() / self.size.x, rect.height() / self.size.y);
            let part = Rect::from_min_size(rect.min + at.min.to_vec2() * k, at.size() * k);
            image_turned(p, tex, part, angle, Pos2::new(rect.center().x, rect.bottom()));
        }
    }
}

/// Her at the computer. The small pictures are laid over the big one; the numbers say where, in its pixels.
pub struct DeskSet {
    pub base: TextureHandle,
    pub size: Vec2,
    pub parts: Vec<(&'static str, TextureHandle, Rect)>,
}

const DESK_PARTS: [(&str, &[u8], [f32; 4]); 5] = [
    ("blink", include_bytes!("../assets/desk_blink.png"), [313.0, 194.0, 184.0, 107.0]),
    ("happy", include_bytes!("../assets/desk_happy.png"), [313.0, 194.0, 184.0, 137.0]),
    ("oops", include_bytes!("../assets/desk_oops.png"), [310.0, 164.0, 190.0, 170.0]),
    ("left", include_bytes!("../assets/desk_left.png"), [221.0, 506.0, 167.0, 130.0]),
    ("right", include_bytes!("../assets/desk_right.png"), [426.0, 512.0, 144.0, 124.0]),
];

impl DeskSet {
    fn load(ctx: &egui::Context, accent: [u8; 3]) -> Self {
        // where her cheeks are in the big picture
        const FACE: [usize; 4] = [330, 255, 485, 320];
        let tex = |name: &str, png: &[u8], at: [usize; 2]| {
            let d = eframe::icon_data::from_png_bytes(png).expect("embedded art is a valid PNG");
            let (w, h) = (d.width as usize, d.height as usize);
            let mut rgba = d.rgba;
            if accent != DEFAULT_MASCOT_ACCENT {
                let cheeks = (FACE[2] > at[0] && FACE[3] > at[1])
                    .then(|| (FACE[0].saturating_sub(at[0])..=FACE[2] - at[0], FACE[1].saturating_sub(at[1])..=FACE[3] - at[1]));
                recolor_mascot_rgba(&mut rgba, w, h, accent, cheeks);
            }
            let img = egui::ColorImage::from_rgba_unmultiplied([w, h], &rgba);
            let opts = TextureOptions { mipmap_mode: Some(egui::TextureFilter::Linear), ..TextureOptions::LINEAR };
            ctx.load_texture(name, img, opts)
        };
        let base = tex("desk", include_bytes!("../assets/desk.png"), [0, 0]);
        let size = base.size_vec2();
        let parts = DESK_PARTS
            .iter()
            .map(|(name, png, [x, y, w, h])| {
                (*name, tex(name, png, [*x as usize, *y as usize]), Rect::from_min_size(Pos2::new(*x, *y), Vec2::new(*w, *h)))
            })
            .collect();
        Self { base, size, parts }
    }

    /// Draws her into `rect` with these small pictures on top.
    pub fn paint(&self, p: &Painter, rect: Rect, show: &[&str]) {
        image(p, &self.base, rect);
        let k = rect.width() / self.size.x;
        for (_, tex, at) in self.parts.iter().filter(|x| show.contains(&x.0)) {
            image(p, tex, Rect::from_min_size(rect.min + at.min.to_vec2() * k, at.size() * k));
        }
    }
}

impl Art {
    fn load_mascot_tex(ctx: &egui::Context, name: &str, png: &[u8], accent: [u8; 3]) -> TextureHandle {
        let d = eframe::icon_data::from_png_bytes(png).expect("embedded art is a valid PNG");
        let w = d.width as usize;
        let h = d.height as usize;
        let mut rgba = d.rgba;
        if accent != DEFAULT_MASCOT_ACCENT {
            recolor_mascot_rgba(&mut rgba, w, h, accent, Some((360..=660, 390..=550)));
        }
        let img = egui::ColorImage::from_rgba_unmultiplied([w, h], &rgba);
        let opts = TextureOptions { mipmap_mode: Some(egui::TextureFilter::Linear), ..TextureOptions::LINEAR };
        ctx.load_texture(name, img, opts)
    }

    fn load_set(ctx: &egui::Context, pngs: &[(&str, &[u8]); 5], accent: [u8; 3]) -> MascotSet {
        MascotSet {
            hood: Self::load_mascot_tex(ctx, pngs[0].0, pngs[0].1, accent),
            wave: Self::load_mascot_tex(ctx, pngs[1].0, pngs[1].1, accent),
            blink: Self::load_mascot_tex(ctx, pngs[2].0, pngs[2].1, accent),
            wave_blink: Self::load_mascot_tex(ctx, pngs[3].0, pngs[3].1, accent),
            happy: Self::load_mascot_tex(ctx, pngs[4].0, pngs[4].1, accent),
        }
    }

    pub fn load(ctx: &egui::Context, initial_accent: [u8; 3]) -> Self {
        let tex = |name: &str, png: &[u8]| {
            let d = eframe::icon_data::from_png_bytes(png).expect("embedded art is a valid PNG");
            let img = egui::ColorImage::from_rgba_unmultiplied([d.width as usize, d.height as usize], &d.rgba);
            let opts = TextureOptions { mipmap_mode: Some(egui::TextureFilter::Linear), ..TextureOptions::LINEAR };
            ctx.load_texture(name, img, opts)
        };
        let wm_d = eframe::icon_data::from_png_bytes(include_bytes!("../assets/wordmark.png")).expect("embedded wordmark PNG");
        let mut wm_rgba = wm_d.rgba;
        for p in wm_rgba.chunks_exact_mut(4) {
            p[0] = 255;
            p[1] = 255;
            p[2] = 255;
        }
        let wm_img = egui::ColorImage::from_rgba_unmultiplied([wm_d.width as usize, wm_d.height as usize], &wm_rgba);
        let wm_opts = TextureOptions { mipmap_mode: Some(egui::TextureFilter::Linear), ..TextureOptions::LINEAR };

        Self {
            play_mascot: Self::load_set(ctx, &PLAY_PNGS, initial_accent),
            credits_mascot: Self::load_set(ctx, &CREDITS_PNGS, initial_accent),
            wordmark: ctx.load_texture("wordmark", wm_img, wm_opts),
            icon: tex("icon", include_bytes!("../assets/icon.png")),
            preview: ctx.load_texture("preview", recolor([255, 98, 68]), TextureOptions::LINEAR),
            play_accent: initial_accent,
            credits_accent: initial_accent,
            preview_accent: [255, 98, 68],
            desk: None,
            poses: HashMap::new(),
        }
    }

    pub fn pose(&mut self, ctx: &egui::Context, accent: [u8; 3], name: &'static str) -> &Pose {
        if self.poses.get(name).is_none_or(|p| p.0 != accent) {
            let d = DRAWINGS.iter().find(|d| d.name == name).unwrap_or(&DRAWINGS[0]);
            self.poses.insert(name, (accent, Pose::load(ctx, d, accent)));
        }
        &self.poses[name].1
    }

    pub fn desk(&mut self, ctx: &egui::Context, accent: [u8; 3]) -> &DeskSet {
        if self.desk.as_ref().is_none_or(|d| d.0 != accent) {
            self.desk = Some((accent, DeskSet::load(ctx, accent)));
        }
        &self.desk.as_ref().expect("just loaded").1
    }

    /// Recolors the active mascot set (Play sweater or Credits Minecraft hoodie) to match the launcher theme.
    pub fn ensure_mascot_color(&mut self, ctx: &egui::Context, credits: bool, accent: [u8; 3]) -> &MascotSet {
        if credits {
            if accent != self.credits_accent {
                self.credits_accent = accent;
                self.credits_mascot = Self::load_set(ctx, &CREDITS_PNGS, accent);
            }
            &self.credits_mascot
        } else {
            if accent != self.play_accent {
                self.play_accent = accent;
                self.play_mascot = Self::load_set(ctx, &PLAY_PNGS, accent);
            }
            &self.play_mascot
        }
    }

    /// The game draws her sweater in the chosen accent colour, so the preview does too.
    pub fn recolor_preview(&mut self, ctx: &egui::Context, accent: [u8; 3]) {
        if accent != self.preview_accent {
            self.preview_accent = accent;
            self.preview = ctx.load_texture("preview", recolor(accent), TextureOptions::LINEAR);
        }
    }
}

/// Replaces the coral sweater/inner-ear tone while keeping ink outlines, cream skin, and cheek blush intact.
/// `blush`: where on the picture the blush is, which stays as it is.
fn recolor_mascot_rgba(rgba: &mut [u8], w: usize, h: usize, accent: [u8; 3], blush: Option<(RangeInclusive<usize>, RangeInclusive<usize>)>) {
    const REF_R: f32 = 250.0;
    const REF_G: f32 = 111.0;
    const REF_B: f32 = 84.0;
    const RB_SPAN: f32 = (REF_R - REF_B) - 22.0;
    let ar = accent[0] as f32;
    let ag = accent[1] as f32;
    let ab = accent[2] as f32;

    for y in 0..h {
        let row = y * w * 4;
        for x in 0..w {
            if blush.as_ref().is_some_and(|b| b.0.contains(&x) && b.1.contains(&y)) {
                continue;
            }
            let i = row + x * 4;
            if rgba[i + 3] < 20 {
                continue;
            }
            let r = rgba[i] as f32;
            let g = rgba[i + 1] as f32;
            let b = rgba[i + 2] as f32;
            let t = ((r - b - 22.0) / RB_SPAN).clamp(0.0, 1.0);
            if t > 0.01 {
                rgba[i] = ((r - t * REF_R).max(0.0) + t * ar).clamp(0.0, 255.0) as u8;
                rgba[i + 1] = ((g - t * REF_G).max(0.0) + t * ag).clamp(0.0, 255.0) as u8;
                rgba[i + 2] = ((b - t * REF_B).max(0.0) + t * ab).clamp(0.0, 255.0) as u8;
            }
        }
    }
}

/// hood_weights.png stores, per pixel, how much is accent (R), paper (G) and blush (B); the rest is ink.
fn recolor(accent: [u8; 3]) -> egui::ColorImage {
    let paper = [0xF1u8, 0xEC, 0xE0];
    let ink_rgb = [0x15u8, 0x12, 0x0F];
    let d = eframe::icon_data::from_png_bytes(include_bytes!("../assets/hood_weights.png")).expect("embedded art is a valid PNG");
    let mut px = d.rgba;
    for p in px.chunks_exact_mut(4) {
        let w = [p[0], p[1], p[2]].map(|v| v as f32 / 255.0);
        let ink = (1.0 - w[0] - w[1] - w[2]).max(0.0);
        for (i, blush) in [255.0, 98.0, 68.0].into_iter().enumerate() {
            let v = accent[i] as f32 * w[0] + paper[i] as f32 * w[1] + blush * w[2] + ink_rgb[i] as f32 * ink;
            p[i] = v.min(255.0) as u8;
        }
    }
    egui::ColorImage::from_rgba_unmultiplied([d.width as usize, d.height as usize], &px)
}

pub fn app_icon() -> egui::IconData {
    eframe::icon_data::from_png_bytes(include_bytes!("../assets/icon.png")).expect("embedded icon is a valid PNG")
}

pub fn image(p: &Painter, tex: &TextureHandle, rect: Rect) {
    p.image(tex.id(), rect, Rect::from_min_max(Pos2::ZERO, Pos2::new(1.0, 1.0)), Color32::WHITE);
}

pub fn image_tinted(p: &Painter, tex: &TextureHandle, rect: Rect, tint: Color32) {
    p.image(tex.id(), rect, Rect::from_min_max(Pos2::ZERO, Pos2::new(1.0, 1.0)), tint);
}

/// Draws a sprite rotated around its bottom-center anchor so feet/hem stay planted.
pub fn image_tilted(p: &Painter, tex: &TextureHandle, rect: Rect, angle: f32) {
    if angle.abs() < 0.0005 {
        image(p, tex, rect);
        return;
    }
    image_turned(p, tex, rect, angle, Pos2::new(rect.center().x, rect.bottom()));
}

pub fn image_turned(p: &Painter, tex: &TextureHandle, rect: Rect, angle: f32, pivot: Pos2) {
    let (s, c) = angle.sin_cos();
    let rot = |pt: Pos2| {
        let d = pt - pivot;
        Pos2::new(pivot.x + d.x * c - d.y * s, pivot.y + d.x * s + d.y * c)
    };
    let mut mesh = egui::Mesh::with_texture(tex.id());
    let corners = [
        (rect.left_top(), Pos2::new(0.0, 0.0)),
        (rect.right_top(), Pos2::new(1.0, 0.0)),
        (rect.right_bottom(), Pos2::new(1.0, 1.0)),
        (rect.left_bottom(), Pos2::new(0.0, 1.0)),
    ];
    for (pos, uv) in corners {
        mesh.vertices.push(egui::epaint::Vertex { pos: rot(pos), uv, color: Color32::WHITE });
    }
    mesh.indices.extend_from_slice(&[0, 1, 2, 0, 2, 3]);
    p.add(mesh);
}

/// Crisp four-point manga sparkle tick matching the current palette.
pub fn sparkle(p: &Painter, center: Pos2, radius: f32, angle: f32, fill: Color32, outline: Color32) {
    if radius < 1.2 {
        return;
    }
    let inner = radius * 0.28;
    let mut pts = Vec::with_capacity(8);
    for i in 0..8 {
        let r = if i % 2 == 0 { radius } else { inner };
        let a = angle + i as f32 * std::f32::consts::FRAC_PI_4;
        pts.push(Pos2::new(center.x + a.cos() * r, center.y + a.sin() * r));
    }
    let mut mesh = egui::Mesh::default();
    mesh.colored_vertex(center, fill);
    for &pt in &pts {
        mesh.colored_vertex(pt, fill);
    }
    for i in 0..8u32 {
        mesh.indices.extend_from_slice(&[0, 1 + i, 1 + (i + 1) % 8]);
    }
    p.add(mesh);
    let mut closed = pts;
    closed.push(closed[0]);
    p.add(egui::Shape::line(closed, Stroke::new((radius * 0.16).clamp(1.2, 2.2), outline)));
}

pub fn install_fonts(ctx: &egui::Context) {
    let mut fonts = FontDefinitions::default();
    let win = std::env::var("WINDIR").unwrap_or_else(|_| "C:\\Windows".to_owned());
    let dir = Path::new(&win).join("Fonts");
    let fallback = fonts.families.get(&FontFamily::Proportional).cloned().unwrap_or_default();

    for (family, files) in [
        (FontFamily::Proportional, ["segoeui.ttf", "arial.ttf"]),
        (FontFamily::Name("bold".into()), ["segoeuib.ttf", "arialbd.ttf"]),
        (FontFamily::Name("black".into()), ["seguibl.ttf", "ariblk.ttf"]),
        (FontFamily::Monospace, ["CascadiaMono.ttf", "consola.ttf"]),
    ] {
        let mut list = Vec::new();
        if let Some((file, bytes)) = files.iter().find_map(|f| std::fs::read(dir.join(f)).ok().map(|b| (*f, b))) {
            fonts.font_data.insert(file.to_owned(), FontData::from_owned(bytes).into());
            list.push(file.to_owned());
        }
        // Chinese and Japanese letters. Both are always loaded so each can show its own name;
        // the chosen one goes first, because they draw some shared characters differently.
        let heavy = !matches!(family, FontFamily::Proportional | FontFamily::Monospace);
        let chinese = if heavy { "msyhbd.ttc" } else { "msyh.ttc" };
        let japanese = if heavy { "YuGothB.ttc" } else { "YuGothM.ttc" };
        let order = if lang::current() == lang::JAPANESE { [japanese, chinese] } else { [chinese, japanese] };
        for file in order {
            if !fonts.font_data.contains_key(file) {
                let Ok(bytes) = std::fs::read(dir.join(file)) else { continue };
                let mut font = FontData::from_owned(bytes);
                if file == japanese {
                    font.tweak.y_offset_factor = 0.25; // it sits high next to Segoe otherwise
                }
                fonts.font_data.insert(file.to_owned(), font.into());
            }
            list.push(file.to_owned());
        }
        list.extend(fallback.iter().cloned());
        fonts.families.insert(family, list);
    }
    ctx.set_fonts(fonts);
    // The pre-drawn discs leave a pale halo around small dots on light paper.
    ctx.options_mut(|o| o.tessellation_options.prerasterized_discs = false);
}

pub fn apply_visuals(ctx: &egui::Context, pal: &Palette) {
    let mut style = (*ctx.style()).clone();
    style.spacing.item_spacing = Vec2::new(10.0, 8.0);
    style.spacing.slider_rail_height = 6.0;
    style.spacing.interact_size = Vec2::new(40.0, 24.0);
    style.spacing.scroll = egui::style::ScrollStyle::solid();
    style.spacing.scroll.bar_width = 8.0;
    style.interaction.selectable_labels = false;

    let mut v = if pal.is_dark { egui::Visuals::dark() } else { egui::Visuals::light() };
    v.override_text_color = Some(pal.ink);
    v.panel_fill = pal.paper;
    v.window_fill = pal.paper_light;
    v.window_stroke = Stroke::new(pal.line, pal.ink);
    v.window_corner_radius = pal.cr(10.0);
    v.popup_shadow = egui::Shadow::NONE;
    v.extreme_bg_color = pal.paper_deep;
    v.faint_bg_color = pal.paper_deep;
    v.slider_trailing_fill = true;
    v.selection.bg_fill = pal.accent;
    v.selection.stroke = Stroke::new(1.0_f32, pal.ink);
    for (w, fill) in [
        (&mut v.widgets.inactive, pal.paper_deep),
        (&mut v.widgets.hovered, pal.paper_light),
        (&mut v.widgets.active, pal.accent),
        (&mut v.widgets.open, pal.paper_light),
    ] {
        w.bg_fill = fill;
        w.weak_bg_fill = fill;
        w.bg_stroke = Stroke::new(1.5_f32, pal.ink);
        w.fg_stroke = Stroke::new(1.5_f32, pal.ink);
        w.corner_radius = pal.cr(6.0);
        w.expansion = 0.0;
    }
    style.visuals = v;
    ctx.set_style(style);
}

/// Shrinks the font until the text fits: some languages need much longer words than English.
pub fn fit(p: &Painter, text: &str, mut font: FontId, max_w: f32) -> FontId {
    let w = p.layout_no_wrap(text.to_owned(), font.clone(), Color32::WHITE).size().x;
    if w > max_w && w > 0.0 {
        font.size *= (max_w / w).max(0.6);
    }
    font
}

/// The one loud button: accent with an ink outline, sitting on a solid ink block it presses down into.
pub fn big_button(ui: &mut Ui, pal: &Palette, label: &str, size: Vec2, enabled: bool) -> Response {
    let label = t(label);
    let (rect, resp) = ui.allocate_exact_size(size, if enabled { Sense::click() } else { Sense::hover() });
    let depth = 5.0;
    let press = ui.ctx().animate_value_with_time(
        resp.id,
        if !enabled || resp.is_pointer_button_down_on() { depth } else { 0.0 },
        0.06,
    );
    let face = Rect::from_min_size(rect.min + Vec2::new(0.0, press), Vec2::new(size.x, size.y - depth));
    let p = ui.painter();
    let cr = pal.cr(14.0);
    if enabled {
        p.rect_filled(Rect::from_min_max(rect.min + Vec2::new(0.0, depth), rect.max), cr, pal.ink);
    }
    let hot = ui.ctx().animate_bool_with_time(resp.id.with("hot"), enabled && resp.hovered(), 0.14);
    let fill = if enabled { pal.accent.lerp_to_gamma(pal.accent_light, hot) } else { pal.paper_deep };
    // it rises to meet the mouse
    let face = face.translate(Vec2::new(0.0, -1.5 * hot * (1.0 - press / depth)));
    let fg = if enabled { pal.accent_fg } else { pal.ink_soft };
    p.rect(face, cr, fill, Stroke::new((pal.line + 0.5).max(1.8), if enabled { pal.ink } else { pal.ink_soft }), StrokeKind::Inside);
    if hot > 0.0 {
        // a light band sweeps over it once
        let band = face.left() - 40.0 + (face.width() + 80.0) * hot;
        if hot < 1.0 {
            let clip = p.with_clip_rect(face.shrink(3.0));
            clip.line_segment([Pos2::new(band - 14.0, face.bottom()), Pos2::new(band + 14.0, face.top())], Stroke::new(16.0_f32, pal.paper_light.gamma_multiply(0.35)));
        }
    }
    let font = fit(p, label, black(22.0 + hot * 0.8), size.x - 24.0);
    p.text(face.center(), Align2::CENTER_CENTER, label, font, fg);
    pointer(resp, enabled)
}

pub fn button(ui: &mut Ui, pal: &Palette, label: &str, enabled: bool) -> Response {
    let label = t(label);
    let col = if enabled { pal.ink } else { pal.ink_soft };
    let g = ui.painter().layout_no_wrap(label.to_owned(), bold(13.5), col);
    let (rect, resp) =
        ui.allocate_exact_size(Vec2::new(g.size().x + 24.0, 32.0), if enabled { Sense::click() } else { Sense::hover() });
    let hot = ui.ctx().animate_bool_with_time(resp.id.with("hot"), enabled && resp.hovered(), 0.12);
    let down = ui.ctx().animate_bool_with_time(resp.id.with("down"), enabled && resp.is_pointer_button_down_on(), 0.05);
    let (fill, text) = (pal.paper_light.lerp_to_gamma(pal.ink, hot), col.lerp_to_gamma(pal.paper, hot));
    let rect = rect.translate(Vec2::new(0.0, down * 2.0 - hot));
    ui.painter().rect(rect, pal.cr(9.0), fill, Stroke::new(pal.line, col), StrokeKind::Inside);
    ui.painter().text(rect.center(), Align2::CENTER_CENTER, label, bold(13.5), text);
    pointer(resp, enabled)
}

pub fn accent_button(ui: &mut Ui, pal: &Palette, label: &str, enabled: bool) -> Response {
    let label = t(label);
    let g = ui.painter().layout_no_wrap(label.to_owned(), bold(13.5), pal.accent_fg);
    let (rect, resp) =
        ui.allocate_exact_size(Vec2::new(g.size().x + 24.0, 32.0), if enabled { Sense::click() } else { Sense::hover() });
    let hot = ui.ctx().animate_bool_with_time(resp.id.with("hot"), enabled && resp.hovered(), 0.12);
    let down = ui.ctx().animate_bool_with_time(resp.id.with("down"), enabled && resp.is_pointer_button_down_on(), 0.05);
    let fill = if enabled { pal.accent.lerp_to_gamma(pal.accent_light, hot) } else { pal.paper_deep };
    let fg = if enabled { pal.accent_fg } else { pal.ink_soft };
    let rect = rect.translate(Vec2::new(0.0, down * 2.0 - hot));
    ui.painter().rect(rect, pal.cr(9.0), fill, Stroke::new(pal.line, pal.ink), StrokeKind::Inside);
    ui.painter().text(rect.center(), Align2::CENTER_CENTER, label, bold(13.5), fg);
    pointer(resp, enabled)
}

/// Plain underlined text that acts as a button.
pub fn link(ui: &mut Ui, pal: &Palette, label: &str) -> Response {
    let label = t(label);
    let g = ui.painter().layout_no_wrap(label.to_owned(), bold(13.5), pal.ink);
    let (rect, resp) = ui.allocate_exact_size(Vec2::new(g.size().x, 24.0), Sense::click());
    let col = if resp.hovered() { pal.status_err } else { pal.ink };
    let r = ui.painter().text(rect.left_center(), Align2::LEFT_CENTER, label, bold(13.5), col);
    ui.painter().hline(r.x_range(), r.bottom(), Stroke::new(1.5_f32, col));
    pointer(resp, true)
}

/// Compact crisp status/metadata pill badge.
pub fn pill(ui: &mut Ui, pal: &Palette, text: &str, bg: Color32, fg: Color32) {
    let text = t(text);
    let g = ui.painter().layout_no_wrap(text.to_owned(), bold(12.0), fg);
    let (r, _) = ui.allocate_exact_size(Vec2::new(g.size().x + 16.0, 23.0), Sense::hover());
    ui.painter().rect(r, pal.cr(11.0), bg, Stroke::new(1.4_f32, pal.ink), StrokeKind::Inside);
    ui.painter().text(r.center(), Align2::CENTER_CENTER, text, bold(12.0), fg);
}

/// A row of joined choices. Returns true when the choice changed.
pub fn segmented(ui: &mut Ui, pal: &Palette, width: f32, opts: &[&str], val: &mut usize) -> bool {
    let (rect, _) = ui.allocate_exact_size(Vec2::new(width, 30.0), Sense::hover());
    let cr = pal.cr(9.0);
    ui.painter().rect_filled(rect, cr, pal.paper_light);
    let w = width / opts.len() as f32;
    let mut changed = false;
    for (i, opt) in opts.iter().enumerate() {
        let cell = Rect::from_min_size(rect.min + Vec2::new(w * i as f32, 0.0), Vec2::new(w, rect.height()));
        let resp = pointer(ui.interact(cell, ui.id().with((opts[0], opts.len(), i)), Sense::click()), true);
        let on = *val == i;
        if on {
            ui.painter().rect_filled(cell.shrink(3.5), pal.cr(6.0), pal.ink);
        } else if resp.hovered() {
            ui.painter().rect_filled(cell.shrink(3.5), pal.cr(6.0), pal.paper_deep);
        }
        let word = t(opt);
        let font = fit(ui.painter(), word, bold(12.5), w - 8.0);
        ui.painter().text(cell.center(), Align2::CENTER_CENTER, word, font, if on { pal.paper } else { pal.ink });
        if resp.clicked() && !on {
            *val = i;
            changed = true;
        }
    }
    ui.painter().rect_stroke(rect, cr, Stroke::new(pal.line, pal.ink), StrokeKind::Inside);
    changed
}

pub fn toggle(ui: &mut Ui, pal: &Palette, on: &mut bool) -> bool {
    let (rect, resp) = ui.allocate_exact_size(Vec2::new(44.0, 24.0), Sense::click());
    let clicked = resp.clicked();
    if clicked {
        *on = !*on;
    }
    let t = ui.ctx().animate_bool_with_time(resp.id, *on, 0.16);
    let hot = ui.ctx().animate_bool_with_time(resp.id.with("hot"), resp.hovered(), 0.1);
    let cr = pal.cr(12.0);
    ui.painter().rect(rect, cr, pal.paper_deep.lerp_to_gamma(pal.accent, t), Stroke::new(pal.line, pal.ink), StrokeKind::Inside);
    let x = egui::lerp(rect.left() + 12.0..=rect.right() - 12.0, t);
    // the knob grows on the way over
    let r = 6.5 + (t * std::f32::consts::PI).sin() * 1.8 + hot * 0.7;
    ui.painter().circle(Pos2::new(x, rect.center().y), r, pal.ink.lerp_to_gamma(pal.paper_light, t), Stroke::new(pal.line, pal.ink));
    pointer(resp, true);
    clicked
}

/// A small button that shows whether it is the chosen one.
pub fn chip(ui: &mut Ui, pal: &Palette, label: &str, on: bool) -> Response {
    let g = ui.painter().layout_no_wrap(label.to_owned(), bold(13.0), pal.ink);
    let (rect, resp) = ui.allocate_exact_size(Vec2::new(g.size().x + 22.0, 28.0), Sense::click());
    let hot = ui.ctx().animate_bool_with_time(resp.id.with("hot"), resp.hovered() && !on, 0.1);
    let lit = ui.ctx().animate_bool_with_time(resp.id.with("on"), on, 0.14);
    let fill = pal.paper_light.lerp_to_gamma(pal.paper_deep, hot).lerp_to_gamma(pal.ink, lit);
    let rect = rect.translate(Vec2::new(0.0, -hot));
    ui.painter().rect(rect, pal.cr(14.0), fill, Stroke::new(pal.line, pal.ink), StrokeKind::Inside);
    ui.painter().text(rect.center(), Align2::CENTER_CENTER, label, bold(13.0), pal.ink.lerp_to_gamma(pal.paper, lit));
    pointer(resp, true)
}

/// A named number between two limits. Returns the new one while it is dragged.
#[allow(clippy::too_many_arguments)]
pub fn slider(ui: &mut Ui, pal: &Palette, width: f32, name: &str, tip: &str, value: f64, min: f64, max: f64, whole: bool) -> Option<f64> {
    let (rect, resp) = ui.allocate_exact_size(Vec2::new(width, 42.0), Sense::click_and_drag());
    let track = Rect::from_min_max(Pos2::new(rect.left() + 8.0, rect.bottom() - 14.0), Pos2::new(rect.right() - 8.0, rect.bottom() - 6.0));
    let span = (max - min).max(1e-9);
    let mut new = None;
    if let Some(at) = resp.interact_pointer_pos().filter(|_| resp.dragged() || resp.clicked() || resp.is_pointer_button_down_on()) {
        let part = ((at.x - track.left()) / track.width()).clamp(0.0, 1.0) as f64;
        // steps a hand can hit
        let step = if whole { 1.0 } else if span > 20.0 { 0.5 } else if span > 4.0 { 0.1 } else { 0.01 };
        let v = (((min + part * span) / step).round() * step).clamp(min, max);
        let v = (v * 1000.0).round() / 1000.0;
        if (v - value).abs() > 1e-6 {
            new = Some(v);
        }
    }
    let shown = new.unwrap_or(value);
    let hot = ui.ctx().animate_bool_with_time(resp.id.with("hot"), resp.hovered() || resp.dragged(), 0.12);
    let part = ui.ctx().animate_value_with_time(resp.id.with("part"), (((shown - min) / span).clamp(0.0, 1.0)) as f32, if resp.dragged() { 0.03 } else { 0.16 });
    let p = ui.painter();
    let word = if whole { format!("{shown:.0}") } else if span > 4.0 { format!("{shown:.1}") } else { format!("{shown:.2}") };
    let w = p.layout_no_wrap(word.clone(), bold(14.0), pal.ink).size().x;
    p.text(Pos2::new(rect.left(), rect.top() + 10.0), Align2::LEFT_CENTER, name, fit(p, name, bold(14.0), width - w - 16.0), pal.ink);
    p.text(Pos2::new(rect.right(), rect.top() + 10.0), Align2::RIGHT_CENTER, word, bold(14.0), pal.ink);
    let cr = pal.cr(4.0);
    p.rect(track, cr, pal.paper_deep, Stroke::new(1.4_f32, pal.ink), StrokeKind::Outside);
    let x = egui::lerp(track.left()..=track.right(), part);
    p.rect_filled(Rect::from_min_max(track.min, Pos2::new(x, track.bottom())), cr, pal.accent);
    p.circle(Pos2::new(x, track.center().y), 7.5 + hot * 2.0, pal.paper_light, Stroke::new(pal.line + 0.4, pal.ink));
    let resp = pointer(resp, true);
    if !tip.is_empty() && !resp.dragged() {
        resp.on_hover_text(tip);
    }
    new
}

/// The little drawing beside a tab's name. `hover` (0 to 1) makes it move.
pub fn tab_icon(p: &Painter, tab: &str, c: Pos2, ink: Color32, hover: f32, accent: Color32) {
    let s = Stroke::new(2.1_f32, ink);
    let v = |x: f32, y: f32| c + Vec2::new(x, y);
    let line = |a: Pos2, b: Pos2| {
        p.line_segment([a, b], s);
    };
    let bob = (hover * std::f32::consts::PI).sin() * 2.0;
    match tab {
        "Play" => {
            let d = hover * 1.6;
            p.add(egui::Shape::convex_polygon(vec![v(-5.0 + d, -7.0), v(7.0 + d, 0.0), v(-5.0 + d, 7.0)], if hover > 0.0 { accent } else { ink }, s));
        }
        "Modules" => {
            // three sliders, whose knobs move
            for (i, (y, x)) in [(-5.5, 3.0), (0.0, -3.0), (5.5, 1.0)].into_iter().enumerate() {
                line(v(-7.5, y), v(7.5, y));
                let x = x * (1.0 - 2.0 * hover * if i == 2 { 0.4 } else { 1.0 });
                p.circle(v(x, y), 2.7, if hover > 0.0 { accent } else { ink }, Stroke::new(1.2_f32, ink));
            }
        }
        "Skins" => {
            // somebody small, who nods
            let y = bob * 0.8;
            p.rect(Rect::from_min_max(v(-3.6, -8.0 + y), v(3.6, -1.4 + y)), CornerRadius::same(1), if hover > 0.0 { accent } else { ink }, Stroke::new(1.2_f32, ink), StrokeKind::Inside);
            p.rect_filled(Rect::from_min_max(v(-3.6, -0.4), v(3.6, 8.0)), CornerRadius::same(1), ink);
            for x in [-6.4, 4.6] {
                p.rect_filled(Rect::from_min_max(v(x, -0.4), v(x + 1.8, 5.0)), CornerRadius::same(1), ink);
            }
        }
        "Locker" => {
            // a pair of wings that beat
            let up = 1.0 + bob * 0.35;
            for k in [-1.0, 1.0] {
                let fill = if hover > 0.0 { accent } else { ink };
                p.add(egui::Shape::convex_polygon(vec![v(k * 1.2, 1.0), v(k * 4.6, -5.0 - up), v(k * 8.4, -6.4 - up * 1.4), v(k * 6.6, 2.0 - up * 0.5)], fill, Stroke::new(1.2_f32, ink)));
                p.add(egui::Shape::convex_polygon(vec![v(k * 1.2, 1.4), v(k * 6.4, 3.2 - up * 0.5), v(k * 3.4, 7.6)], fill, Stroke::new(1.2_f32, ink)));
            }
        }
        "Create" => {
            // a pencil that writes
            let d = hover * 1.8;
            p.line_segment([v(5.5 + d, -6.5), v(-2.5 + d, 1.5)], Stroke::new(4.4_f32, ink));
            p.line_segment([v(5.0 + d, -6.0), v(-1.5 + d, 0.5)], Stroke::new(1.6_f32, if hover > 0.0 { accent } else { ink }));
            p.add(egui::Shape::convex_polygon(vec![v(-4.6 + d, 0.2), v(-1.4 + d, 3.4), v(-6.2 + d, 5.0)], ink, Stroke::NONE));
            line(v(-7.0, 7.5), v(-1.0 + hover * 8.0, 7.5));
        }
        "Builds" => {
            let lid = -3.0 - bob * 1.5;
            p.rect_stroke(Rect::from_min_max(v(-7.0, -2.0), v(7.0, 7.0)), CornerRadius::same(2), s, StrokeKind::Middle);
            line(v(-8.5, lid - 1.5), v(8.5, lid - 1.5));
            line(v(0.0, -2.0), v(0.0, 2.0));
        }
        "Menu style" => {
            let t = hover * 0.35;
            let turn = |x: f32, y: f32| v(x * t.cos() - y * t.sin(), x * t.sin() + y * t.cos());
            p.line_segment([turn(6.5, -7.0), turn(-1.5, 1.5)], Stroke::new(3.0_f32, ink));
            p.circle(turn(-4.0, 4.5), 3.6, accent, Stroke::new(1.6_f32, ink));
        }
        "Logs" => {
            for (i, (y, w)) in [(-6.0, 7.0), (-2.0, 3.0 + 4.0 * hover), (2.0, 6.0), (6.0, 1.0 + 5.0 * hover)].into_iter().enumerate() {
                let _ = i;
                line(v(-7.0, y), v(w, y));
            }
        }
        "Updates" => {
            let tip = 3.0 + bob * 1.4;
            line(v(0.0, -7.5 + bob), v(0.0, tip));
            line(v(-4.2, tip - 4.2), v(0.0, tip));
            line(v(4.2, tip - 4.2), v(0.0, tip));
            line(v(-7.0, 7.5), v(7.0, 7.5));
        }
        "Settings" => {
            let turn = hover * 0.9;
            for i in 0..8 {
                let a = turn + i as f32 * std::f32::consts::FRAC_PI_4;
                line(v(a.cos() * 4.8, a.sin() * 4.8), v(a.cos() * 7.8, a.sin() * 7.8));
            }
            p.circle_stroke(c, 4.6, s);
            p.circle_filled(c, 1.6, ink);
        }
        _ => {
            // a heart that beats
            let k = 1.0 + bob * 0.12;
            for x in [-3.2, 3.2] {
                p.circle_filled(v(x * k, -2.2 * k), 3.9 * k, if hover > 0.0 { accent } else { ink });
            }
            p.add(egui::Shape::convex_polygon(vec![v(-6.6 * k, -0.2 * k), v(6.6 * k, -0.2 * k), v(0.0, 7.4 * k)], if hover > 0.0 { accent } else { ink }, Stroke::NONE));
        }
    }
}

pub fn card(p: &Painter, pal: &Palette, rect: Rect, fill: Color32) {
    p.rect(rect, pal.cr(12.0), fill, Stroke::new(pal.line, pal.ink), StrokeKind::Inside);
}

pub fn heading(ui: &mut Ui, pal: &Palette, text: &str) {
    ui.label(egui::RichText::new(t(text)).font(black(28.0)).color(pal.ink));
}

pub fn section_label(ui: &mut Ui, pal: &Palette, text: &str) {
    ui.label(egui::RichText::new(t(text)).font(black(13.0)).color(pal.ink_soft));
}

pub fn label(ui: &mut Ui, pal: &Palette, text: &str) {
    ui.label(egui::RichText::new(t(text)).font(bold(13.5)).color(pal.ink));
}

/// Printed dots that shrink towards the left, like the shading in a comic.
pub fn halftone(p: &Painter, rect: Rect, pal: &Palette, strength: f32) {
    let step = 13.0;
    let dot_col = if pal.is_dark {
        pal.paper_deep.lerp_to_gamma(pal.accent, 0.28)
    } else {
        pal.paper_deep.lerp_to_gamma(pal.accent, 0.18)
    };
    let mut row = 0;
    let mut y = rect.bottom();
    while y > rect.top() {
        let mut x = rect.right() - if row % 2 == 0 { 0.0 } else { step * 0.5 };
        while x > rect.left() {
            let fx = (x - rect.left()) / rect.width();
            let fy = (y - rect.top()) / rect.height();
            let r = (fx * 0.75 + fy * 0.55 - 0.42) * 5.2 * strength;
            if r > 0.5 {
                p.circle_filled(Pos2::new(x, y), r.min(4.8), dot_col);
            }
            x -= step;
        }
        y -= step * 0.5;
        row += 1;
    }
}

/// Soft warm paper backing behind ink-outlined character art when a dark launcher theme is active.
pub fn mascot_dark_backdrop(p: &Painter, area: Rect, pal: &Palette, spot: Rect) {
    if !pal.is_dark {
        return;
    }
    let card_r = Rect::from_min_max(
        Pos2::new(spot.left() + spot.width() * 0.08, area.top() + 18.0),
        Pos2::new(area.right() - 18.0, area.bottom() + 16.0),
    );
    let paper = Color32::from_rgb(0xEC, 0xE6, 0xD9);
    let shade = paper.lerp_to_gamma(pal.accent, 0.16);
    p.rect(card_r, pal.cr(20.0), paper, Stroke::new(pal.line, pal.ink), StrokeKind::Inside);
    let step = 14.0;
    let mut row = 0;
    let mut y = card_r.bottom() - 8.0;
    while y > card_r.top() + 10.0 {
        let mut x = card_r.right() - 8.0 - if row % 2 == 0 { 0.0 } else { step * 0.5 };
        while x > card_r.left() + 8.0 {
            let fx = (x - card_r.left()) / card_r.width();
            let fy = (y - card_r.top()) / card_r.height();
            let r = (fx * 0.65 + fy * 0.45 - 0.35) * 4.4;
            if r > 0.6 {
                p.circle_filled(Pos2::new(x, y), r.min(4.0), shade);
            }
            x -= step;
        }
        y -= step * 0.55;
        row += 1;
    }
}

fn pointer(resp: Response, enabled: bool) -> Response {
    if enabled {
        resp.on_hover_cursor(egui::CursorIcon::PointingHand)
    } else {
        resp
    }
}
