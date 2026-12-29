use crate::lang::{self, tf};
use std::fs;
use std::path::{Path, PathBuf};
use std::time::SystemTime;

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Compat {
    Match,
    Mismatch(String),
    Base,
    Unknown,
}

#[derive(Clone, Debug)]
pub struct DllBuild {
    pub path: PathBuf,
    pub name: String,
    pub size_bytes: u64,
    pub modified_epoch: u64,
    pub modified_label: String,
    pub target_ver: Option<String>,
    pub pe_valid: bool,
    pub has_hbext: bool,
    pub has_cgui: bool,
    /// It carries what is needed to move it to another version of Minecraft.
    pub has_clues: bool,
    /// It was made by the updater.
    pub made_here: bool,
}

impl DllBuild {
    pub fn compat_against(&self, installed_mc: Option<&str>) -> Compat {
        let lower = self.name.to_ascii_lowercase();
        if lower.contains("(2)") || (self.target_ver.is_none() && !self.has_hbext && !self.has_cgui) {
            return Compat::Base;
        }
        let Some(tgt) = self.target_ver.as_deref() else {
            return Compat::Unknown;
        };
        let Some(mc) = installed_mc else {
            return Compat::Unknown;
        };
        if let Some((maj, min)) = yorune_porter::build::shown_version(mc) {
            let mc_short = format!("{maj}.{min}");
            if tgt == mc_short {
                return Compat::Match;
            } else {
                return Compat::Mismatch(tgt.to_owned());
            }
        }
        Compat::Unknown
    }

    pub fn size_label(&self) -> String {
        if self.size_bytes >= 1_048_576 {
            format!("{:.2} MB", self.size_bytes as f64 / 1_048_576.0)
        } else {
            format!("{} KB", self.size_bytes / 1024)
        }
    }
}

pub fn scan_dll_builds(dirs: &[String], extra_selected: Option<&str>) -> Vec<DllBuild> {
    let mut seen = Vec::<PathBuf>::new();
    let mut out = Vec::<DllBuild>::new();

    let mut try_push = |p: PathBuf| {
        if !p.is_file() {
            return;
        }
        let canon = strip_verbatim(fs::canonicalize(&p).unwrap_or_else(|_| p.clone()));
        let key = PathBuf::from(canon.to_string_lossy().to_ascii_lowercase());
        if seen.contains(&key) {
            return;
        }
        seen.push(key);
        if let Some(b) = inspect_dll(&canon) {
            out.push(b);
        }
    };

    if let Some(sel) = extra_selected {
        try_push(PathBuf::from(sel));
    }

    for dir in dirs {
        let Ok(rd) = fs::read_dir(dir) else { continue };
        for entry in rd.flatten() {
            let path = entry.path();
            let is_dll = path
                .extension()
                .and_then(|s| s.to_str())
                .map(|s| s.eq_ignore_ascii_case("dll"))
                .unwrap_or(false);
            if is_dll {
                try_push(path);
            }
        }
    }

    out.sort_by(|a, b| {
        b.has_cgui
            .cmp(&a.has_cgui)
            .then_with(|| b.target_ver.cmp(&a.target_ver))
            .then_with(|| b.modified_epoch.cmp(&a.modified_epoch))
            .then_with(|| a.name.cmp(&b.name))
    });
    out
}

pub fn strip_verbatim(p: PathBuf) -> PathBuf {
    let s = p.to_string_lossy();
    if let Some(stripped) = s.strip_prefix(r"\\?\") {
        PathBuf::from(stripped)
    } else {
        p
    }
}

pub fn inspect_dll(path: &Path) -> Option<DllBuild> {
    let meta = fs::metadata(path).ok()?;
    let size_bytes = meta.len();
    let mod_time = meta.modified().ok();
    let modified_epoch = mod_time
        .and_then(|t| t.duration_since(SystemTime::UNIX_EPOCH).ok())
        .map(|d| d.as_secs())
        .unwrap_or(0);
    let modified_label = format_age(mod_time);

    let name = path.file_name()?.to_string_lossy().into_owned();
    let target_ver = infer_target_version(&name);

    let mut pe_valid = false;
    let mut has_hbext = false;
    let mut has_cgui = false;
    let (mut has_clues, mut made_here) = (false, false);

    if let Ok(bytes) = fs::read(path) {
        has_clues = yorune_porter::port::has_clues(&bytes);
        made_here = yorune_porter::port::was_made(&bytes);
        if bytes.len() >= 0x40 && &bytes[0..2] == b"MZ" {
            let pe_off = u32::from_le_bytes([bytes[0x3C], bytes[0x3D], bytes[0x3E], bytes[0x3F]]) as usize;
            if pe_off + 24 + 0x48 <= bytes.len() && &bytes[pe_off..pe_off + 4] == b"PE\0\0" {
                let machine = u16::from_le_bytes([bytes[pe_off + 4], bytes[pe_off + 5]]);
                let num_sec = u16::from_le_bytes([bytes[pe_off + 6], bytes[pe_off + 7]]) as usize;
                let opt_sz = u16::from_le_bytes([bytes[pe_off + 20], bytes[pe_off + 21]]) as usize;
                let opt_off = pe_off + 24;
                if machine == 0x8664 && opt_off + 68 <= bytes.len() {
                    let magic = u16::from_le_bytes([bytes[opt_off], bytes[opt_off + 1]]);
                    if magic == 0x20B {
                        pe_valid = true;
                        let sec_off = opt_off + opt_sz;
                        for i in 0..num_sec {
                            let o = sec_off + i * 40;
                            if o + 40 > bytes.len() {
                                break;
                            }
                            let raw_name = &bytes[o..o + 8];
                            let end = raw_name.iter().position(|&c| c == 0).unwrap_or(8);
                            let sname = String::from_utf8_lossy(&raw_name[..end]).into_owned();
                            if sname == ".hbext" {
                                has_hbext = true;
                            }
                            if sname == ".cgui" {
                                has_cgui = true;
                            }
                        }
                    }
                }
            }
        }
    }

    Some(DllBuild {
        path: path.to_path_buf(),
        name,
        size_bytes,
        modified_epoch,
        modified_label,
        target_ver,
        pe_valid,
        has_hbext,
        has_cgui,
        has_clues,
        made_here,
    })
}

/// The part of a .dll that an address belongs to.
pub fn part_at(path: &Path, address: u64) -> Option<String> {
    let b = fs::read(path).ok()?;
    let u32_at = |o: usize| Some(u32::from_le_bytes(b.get(o..o + 4)?.try_into().ok()?) as usize);
    let pe = u32_at(0x3C)?;
    let first = pe + 24 + (u32_at(pe + 20)? & 0xFFFF);
    (0..(u32_at(pe + 6)? & 0xFFFF)).map(|i| first + i * 40).find_map(|o| {
        let (size, start) = (u32_at(o + 8)? as u64, u32_at(o + 12)? as u64);
        let name = String::from_utf8_lossy(b.get(o..o + 8)?).trim_end_matches('\0').to_owned();
        (start..start + size).contains(&address).then_some(name)
    })
}

fn infer_target_version(filename: &str) -> Option<String> {
    let stem = filename.trim_end_matches(".dll").trim_end_matches(".DLL");
    let tokens: Vec<&str> = stem.split(|c: char| !c.is_ascii_digit()).filter(|s| !s.is_empty()).collect();
    for w in tokens.windows(2) {
        if w[0].len() == 2 && ("26"..="35").contains(&w[0]) && (2..=3).contains(&w[1].len()) {
            return Some(format!("{}.{}", w[0], w[1]));
        }
    }
    None
}

fn format_age(t: Option<SystemTime>) -> String {
    let Some(t) = t else { return "—".to_owned() };
    let Ok(el) = SystemTime::now().duration_since(t) else {
        return lang::t("just now").to_owned();
    };
    let s = el.as_secs();
    if s < 60 {
        tf("{}s ago", &[&(s)])
    } else if s < 3600 {
        tf("{}m ago", &[&(s / 60)])
    } else if s < 86_400 {
        tf("{}h ago", &[&(s / 3600)])
    } else {
        tf("{}d ago", &[&(s / 86_400)])
    }
}
