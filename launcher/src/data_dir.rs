//! Where the client keeps its configs, logs and pictures: %LOCALAPPDATA%\\Yorune.

use std::fs;
use std::path::PathBuf;

const BANNER: &[u8] = include_bytes!("../assets/banner.png");
const ICON: &[u8] = include_bytes!("../assets/icon.png");
/// Sizes of the pictures the client used to download for itself.
const OLD_BANNER_LEN: u64 = 98_018;
const OLD_ICON_LEN: u64 = 122_019;

fn base() -> Option<PathBuf> {
    std::env::var_os("LOCALAPPDATA").or_else(|| std::env::var_os("APPDATA")).map(PathBuf::from)
}

pub fn path() -> Option<PathBuf> {
    Some(base()?.join("Yorune"))
}

/// Runs before anything is loaded: puts our pictures in the client's folder.
pub fn prepare() {
    let Some(new) = path() else { return };
    let images = new.join("Images");
    if fs::create_dir_all(&images).is_ok() {
        for (name, ours, old_len) in [("banner.png", BANNER, OLD_BANNER_LEN), ("icon.png", ICON, OLD_ICON_LEN)] {
            let p = images.join(name);
            if fs::metadata(&p).map(|m| m.len() == old_len).unwrap_or(true) {
                let _ = fs::write(&p, ours);
            }
        }
    }
}
