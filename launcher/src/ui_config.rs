use std::fs;
use std::path::PathBuf;

pub const CFG_MAGIC: u32 = 0x31495542; // 'BUI1'
pub const CFG_VERSION: u32 = 3;
pub const LOOK_YORUNE: u8 = 2;
pub const PRESET_YORUNE: usize = 7;
pub const MAX_FAVS: usize = 64;

/// Byte-for-byte mirror of `UiConfig` in `clickgui_sidebar_26_71.c` (332 bytes).
#[repr(C)]
#[derive(Clone, Copy, Debug)]
pub struct UiConfig {
    pub magic: u32,
    pub version: u32,
    pub ui_style: u8,        // 0=Classic, 1=Sidebar
    pub panel_look: u8,      // 0=Minecraft, 1=Modern, 2=Yorune
    pub font_choice: u8,     // 0=MC Pixel, 1=Smooth, 2=UI
    pub sidebar_side: u8,    // 0=Left, 1=Right
    pub columns: u8,         // 1, 2, or 3
    pub density: u8,         // 0=Cozy, 1=Compact
    pub settings_view: u8,   // 0=Inspector, 1=Inline
    pub corner_style: u8,    // 0=Rounded, 1=Soft, 2=Sharp
    pub toggle_style: u8,    // 0=Switch, 1=Dot, 2=Border
    pub border_style: u8,    // 0=Glow/Accent, 1=Outline, 2=Flat
    pub accent_mode: u8,     // 0=Solid, 1=Grad, 2=Wave
    pub preset_id: u8,       // 0..7
    pub show_tooltips: u8,
    pub show_keybinds: u8,
    pub show_tab_counts: u8,
    pub show_search_bar: u8,
    pub search_all_tabs: u8,
    pub animations: u8,
    pub accent_rgb: [u8; 3],
    pub base_rgb: [u8; 3],
    pub hide_mascot: u8,
    pub plain_title: u8,     // 1 = leave Minecraft's own title screen alone
    pub language: u8,        // the menu's language, same numbering as the launcher's
    pub panel_opacity: f32,
    pub backdrop_dim: f32,
    pub sidebar_width: f32,
    pub text_scale: f32,
    pub win_x: f32,
    pub win_y: f32,
    pub win_w: f32,
    pub win_h: f32,
    pub fav_count: u32,
    pub favs: [u32; MAX_FAVS],
    pub checksum: u32,
}

const _: () = assert!(std::mem::size_of::<UiConfig>() == 332 && std::mem::offset_of!(UiConfig, language) == 34);

#[derive(Clone, Copy)]
pub struct ThemePreset {
    pub name: &'static str,
    pub acc: [u8; 3],
    pub base: [u8; 3],
}

pub const PRESETS: [ThemePreset; 8] = [
    ThemePreset { name: "Diamond",   acc: [72, 224, 245],  base: [28, 30, 36] },
    ThemePreset { name: "Emerald",   acc: [62, 214, 108],  base: [26, 33, 29] },
    ThemePreset { name: "Gold",      acc: [245, 198, 66],  base: [34, 31, 24] },
    ThemePreset { name: "Redstone",  acc: [238, 72, 82],   base: [34, 26, 28] },
    ThemePreset { name: "Amethyst",  acc: [184, 128, 255], base: [30, 26, 39] },
    ThemePreset { name: "Netherite", acc: [222, 226, 232], base: [31, 31, 34] },
    ThemePreset { name: "ClassicMC", acc: [85, 214, 85],   base: [48, 48, 48] },
    ThemePreset { name: "Yorune",    acc: [255, 98, 68],   base: [241, 236, 224] },
];

/// Extra custom colour palettes applied directly to accent/base RGB while keeping `preset_id` in 0..7.
#[derive(Clone, Copy)]
pub struct ExtraSwatch {
    pub name: &'static str,
    pub acc: [u8; 3],
    pub dark_base: [u8; 3],
    pub paper_base: [u8; 3],
}

pub const EXTRA_SWATCHES: [ExtraSwatch; 8] = [
    ExtraSwatch { name: "Sakura",  acc: [242, 109, 150], dark_base: [34, 24, 30], paper_base: [246, 238, 240] },
    ExtraSwatch { name: "Matcha",  acc: [110, 190, 118], dark_base: [25, 34, 26], paper_base: [237, 241, 232] },
    ExtraSwatch { name: "Cobalt",  acc: [74, 144, 255],  dark_base: [22, 28, 40], paper_base: [234, 239, 247] },
    ExtraSwatch { name: "Sunset",  acc: [255, 136, 62],  dark_base: [36, 26, 22], paper_base: [246, 238, 228] },
    ExtraSwatch { name: "Mint",    acc: [68, 214, 186],  dark_base: [22, 34, 34], paper_base: [232, 242, 240] },
    ExtraSwatch { name: "Berry",   acc: [204, 88, 222],  dark_base: [33, 22, 38], paper_base: [243, 236, 246] },
    ExtraSwatch { name: "Copper",  acc: [220, 128, 86],  dark_base: [36, 27, 24], paper_base: [242, 235, 228] },
    ExtraSwatch { name: "Ink",     acc: [108, 116, 128], dark_base: [24, 25, 28], paper_base: [238, 238, 236] },
];

impl Default for UiConfig {
    fn default() -> Self {
        Self {
            magic: CFG_MAGIC,
            version: CFG_VERSION,
            ui_style: 1,
            panel_look: LOOK_YORUNE,
            font_choice: 1,
            sidebar_side: 0,
            columns: 2,
            density: 0,
            settings_view: 0,
            corner_style: 0,
            toggle_style: 0,
            border_style: 1,
            accent_mode: 0,
            preset_id: PRESET_YORUNE as u8,
            show_tooltips: 1,
            show_keybinds: 1,
            show_tab_counts: 1,
            show_search_bar: 1,
            search_all_tabs: 1,
            animations: 1,
            accent_rgb: PRESETS[PRESET_YORUNE].acc,
            base_rgb: PRESETS[PRESET_YORUNE].base,
            hide_mascot: 0,
            plain_title: 0,
            language: 0,
            panel_opacity: 1.0,
            backdrop_dim: 0.42,
            sidebar_width: 108.0,
            text_scale: 0.90,
            win_x: -1.0,
            win_y: -1.0,
            win_w: 0.0,
            win_h: 0.0,
            fav_count: 0,
            favs: [0; MAX_FAVS],
            checksum: 0,
        }
    }
}

impl UiConfig {
    pub fn apply_preset(&mut self, id: usize) {
        let idx = id.min(PRESETS.len() - 1);
        self.preset_id = idx as u8;
        self.accent_rgb = PRESETS[idx].acc;
        if idx == PRESET_YORUNE {
            self.set_look(LOOK_YORUNE);
        } else if self.panel_look != LOOK_YORUNE {
            self.base_rgb = PRESETS[idx].base;
        }
    }

    /// Same rule as the game: the Yorune look prints ink on paper, the others print light
    /// text on dark, so switching always brings a base colour that stays readable.
    pub fn set_look(&mut self, look: u8) {
        if look == LOOK_YORUNE {
            self.base_rgb = PRESETS[PRESET_YORUNE].base;
        } else if self.panel_look == LOOK_YORUNE {
            let dark = if (self.preset_id as usize) < PRESET_YORUNE { self.preset_id as usize } else { 3 };
            self.base_rgb = PRESETS[dark].base;
        }
        self.panel_look = look;
    }

    pub fn clamp_base(&mut self) {
        let paper = self.panel_look == LOOK_YORUNE;
        self.base_rgb = self.base_rgb.map(|c| if paper { c.max(180) } else { c.min(90) });
    }

    pub fn apply_swatch(&mut self, idx: usize) {
        let s = EXTRA_SWATCHES[idx.min(EXTRA_SWATCHES.len() - 1)];
        self.accent_rgb = s.acc;
        self.base_rgb = if self.panel_look == LOOK_YORUNE { s.paper_base } else { s.dark_base };
        self.clamp_base();
    }

    /// Every setting by name, for the log.
    pub fn fields(&self) -> std::collections::BTreeMap<String, String> {
        macro_rules! all {
            ($($f:ident)*) => { [$((stringify!($f).to_owned(), format!("{:?}", self.$f))),*].into() };
        }
        all!(ui_style panel_look font_choice sidebar_side columns density settings_view
            corner_style toggle_style border_style accent_mode preset_id show_tooltips show_keybinds
            show_tab_counts show_search_bar search_all_tabs animations accent_rgb base_rgb hide_mascot
            plain_title language panel_opacity backdrop_dim sidebar_width text_scale)
    }

    pub fn reset_window(&mut self) {
        self.win_x = -1.0;
        self.win_y = -1.0;
        self.win_w = 0.0;
        self.win_h = 0.0;
    }

    pub fn config_path() -> Option<PathBuf> {
        Some(crate::data_dir::path()?.join("sidebar_ui.bin"))
    }

    fn fnv1a(bytes: &[u8]) -> u32 {
        let mut h: u32 = 2166136261;
        for &b in bytes {
            h ^= b as u32;
            h = h.wrapping_mul(16777619);
        }
        h
    }

    pub fn load() -> (Self, bool) {
        let Some(path) = Self::config_path() else {
            return (Self::default(), false);
        };
        let Ok(bytes) = fs::read(&path) else {
            return (Self::default(), false);
        };
        if bytes.len() != std::mem::size_of::<Self>() {
            return (Self::default(), false);
        }
        let mut cfg = Self::default();
        // SAFETY: UiConfig is #[repr(C)], plain integer/float/byte fields, size == 332 verified above.
        unsafe {
            std::ptr::copy_nonoverlapping(bytes.as_ptr(), (&mut cfg as *mut Self).cast::<u8>(), bytes.len());
        }
        let expected = Self::fnv1a(&bytes[..bytes.len() - 4]);
        if cfg.magic != CFG_MAGIC || !matches!(cfg.version, 2 | CFG_VERSION) || cfg.checksum != expected {
            return (Self::default(), false);
        }
        if cfg.version == 2 {
            // First run after the redesign: take the new look, keep favourites and habits.
            cfg = Self {
                show_tooltips: cfg.show_tooltips,
                show_keybinds: cfg.show_keybinds,
                show_tab_counts: cfg.show_tab_counts,
                show_search_bar: cfg.show_search_bar,
                search_all_tabs: cfg.search_all_tabs,
                animations: cfg.animations,
                fav_count: cfg.fav_count,
                favs: cfg.favs,
                ..Self::default()
            };
        }
        cfg.panel_look = cfg.panel_look.min(LOOK_YORUNE);
        cfg.language = cfg.language.min(7);
        cfg.clamp_base();
        cfg.columns = cfg.columns.clamp(1, 3);
        cfg.panel_opacity = cfg.panel_opacity.clamp(0.50, 1.0);
        cfg.backdrop_dim = cfg.backdrop_dim.clamp(0.0, 0.75);
        cfg.sidebar_width = cfg.sidebar_width.clamp(88.0, 144.0);
        cfg.text_scale = cfg.text_scale.clamp(0.78, 1.15);
        (cfg, true)
    }

    /// The language can also be changed inside the game, so a style save keeps what the file has.
    pub fn keep_game_language(&mut self) {
        let (disk, found) = Self::load();
        if found {
            self.language = disk.language;
        }
    }

    pub fn save(&mut self) -> Result<PathBuf, String> {
        let path = Self::config_path().ok_or_else(|| "LOCALAPPDATA is not set".to_string())?;
        if let Some(dir) = path.parent() {
            fs::create_dir_all(dir).map_err(|e| format!("create dir failed: {e}"))?;
        }
        self.magic = CFG_MAGIC;
        self.version = CFG_VERSION;
        let len = std::mem::size_of::<Self>();
        let mut buf = vec![0u8; len];
        // SAFETY: UiConfig is #[repr(C)] plain data, len matches size_of.
        unsafe {
            std::ptr::copy_nonoverlapping((self as *const Self).cast::<u8>(), buf.as_mut_ptr(), len);
        }
        let csum = Self::fnv1a(&buf[..len - 4]);
        self.checksum = csum;
        buf[len - 4..len].copy_from_slice(&csum.to_le_bytes());
        fs::write(&path, &buf).map_err(|e| format!("write failed: {e}"))?;
        Ok(path)
    }
}
