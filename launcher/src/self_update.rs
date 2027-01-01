//! Looks on GitHub for a newer launcher and client, and puts them in place when asked to.
//! Everything comes over HTTPS from this project's releases, and a file is only used when its checksum matches.
use crate::lang::Msg;
use crate::logbook::{detail, good, info, problem};
use crate::win::{size, span};
use serde::Deserialize;
use std::path::{Path, PathBuf};
use std::sync::mpsc::Sender;
use windows_sys::Win32::Networking::WinHttp::*;
use windows_sys::Win32::Security::Cryptography::{BCryptHash, BCRYPT_SHA256_ALG_HANDLE};

const LATEST: &str = "https://api.github.com/repos/zaxdroo/yorune/releases/latest";
const FILES: &str = "https://github.com/zaxdroo/yorune/releases/download/";
const MOST: usize = 80 << 20;
/// Found by make_download.py in the finished program, to be sure the right one is packed.
#[used]
static STAMP: &str = concat!("yorune-launcher-version:", include_str!("../version.txt"));

#[derive(Clone, Debug, PartialEq)]
pub struct Release {
    pub version: String,
    url: String,
    sha256: String,
}

#[cfg(feature = "shots")]
impl Release {
    pub fn for_pictures() -> Option<Self> {
        Some(Release { version: "26.71.2".into(), url: String::new(), sha256: String::new() })
    }
}

/// What GitHub has.
pub struct Latest {
    pub version: String,
    /// what is new in it, as plain lines
    pub notes: Vec<String>,
    /// None: this launcher is as new.
    pub newer: Option<Release>,
}

pub enum News {
    Checked(Result<Latest, String>),
    Progress(f32),
    /// The new files are in place; the client's path is given. The new launcher can be started.
    Installed(PathBuf),
    Failed(Msg),
}

pub fn version() -> String {
    #[cfg(feature = "shots")]
    if let Ok(v) = std::env::var("YORUNE_PRETEND_VERSION") {
        return v;
    }
    STAMP.rsplit(':').next().unwrap_or_default().trim().to_owned()
}

/// "26.71.2" as numbers, so that 26.71.10 is newer than 26.71.9.
fn numbers(v: &str) -> Option<Vec<u32>> {
    let mut n = v.trim().trim_start_matches('v').split('.').map(|p| p.parse().ok()).collect::<Option<Vec<u32>>>()?;
    while n.last() == Some(&0) {
        n.pop();
    }
    (!n.is_empty()).then_some(n)
}

/// The release text without its formatting, up to the part on how to install.
fn plain(notes: &str) -> Vec<String> {
    let lines = notes.lines().map(str::trim).take_while(|l| !l.trim_start_matches('#').trim().eq_ignore_ascii_case("install"));
    let mut out: Vec<String> = Vec::new();
    for line in lines {
        let mut text = line.replace("**", "").replace('`', "");
        // [words](address) -> words
        while let Some((a, b)) = text.find("](").and_then(|m| Some((text[..m].rfind('[')?, m))) {
            let end = text[b..].find(')').map_or(text.len(), |e| b + e + 1);
            text = format!("{}{}{}", &text[..a], &text[a + 1..b], &text[end..]);
        }
        if text.is_empty() && out.last().is_none_or(|l| l.is_empty()) {
            continue;
        }
        out.push(text.chars().take(600).collect());
    }
    while out.last().is_some_and(|l| l.is_empty()) {
        out.pop();
    }
    out.truncate(60);
    out
}

fn newest(json: &[u8], mine: &str) -> Result<Latest, String> {
    #[derive(Deserialize)]
    struct Asset {
        name: String,
        browser_download_url: String,
        digest: Option<String>,
    }
    #[derive(Deserialize)]
    struct Found {
        tag_name: String,
        body: Option<String>,
        assets: Vec<Asset>,
    }
    let found: Found = serde_json::from_slice(json).map_err(|e| format!("GitHub's answer was not understood: {e}"))?;
    let (Some(new), Some(old)) = (numbers(&found.tag_name), numbers(mine)) else { return Err("odd version number".into()) };
    let version = found.tag_name.trim_start_matches('v').to_owned();
    let notes = plain(found.body.as_deref().unwrap_or_default());
    if new <= old {
        return Ok(Latest { version, notes, newer: None });
    }
    let asset = found.assets.into_iter().find(|a| a.name.starts_with("Yorune-") && a.name.ends_with(".zip"));
    let asset = asset.ok_or("the release has no zip yet")?;
    let sha256 = asset.digest.as_deref().and_then(|d| d.strip_prefix("sha256:")).filter(|d| d.len() == 64);
    let sha256 = sha256.ok_or("the release has no checksum")?.to_ascii_lowercase();
    if !asset.browser_download_url.starts_with(FILES) {
        return Err("the file is not from this project".into());
    }
    let newer = Some(Release { version: version.clone(), url: asset.browser_download_url, sha256 });
    Ok(Latest { version, notes, newer })
}

pub fn check(tell: Sender<News>, wake: impl Fn() + Send + 'static) {
    std::thread::spawn(move || {
        let result = get(LATEST, 1 << 20, &|_, _| {}).and_then(|json| newest(&json, &version()));
        let _ = tell.send(News::Checked(result));
        wake();
    });
}

pub fn install(release: Release, tell: Sender<News>, wake: impl Fn() + Send + 'static) {
    std::thread::spawn(move || {
        let send = |news| {
            let _ = tell.send(news);
            wake();
        };
        let last = std::cell::Cell::new(0.0f32);
        let began = std::time::Instant::now();
        info("Update", format!("Downloading {}", release.url));
        let zip = get(&release.url, MOST, &|got, all| {
            let p = got as f32 / all.unwrap_or(got).max(1) as f32;
            if p - last.get() >= 0.01 {
                last.set(p);
                send(News::Progress(p));
            }
        });
        let done = match zip {
            Err(e) => {
                problem("Update", format!("The download failed after {}: {e}", span(began.elapsed())));
                Err(Msg::new("The download failed. Check your internet and try again."))
            }
            Ok(zip) if sha256(&zip) != release.sha256 => {
                problem("Update", format!("Got {}, but its checksum is {} and not {}", size(zip.len() as u64), sha256(&zip), release.sha256));
                Err(Msg::new("The download was damaged. Try again."))
            }
            Ok(zip) => {
                good("Update", format!("Got {} in {}, the checksum is right ({}...)", size(zip.len() as u64), span(began.elapsed()), &release.sha256[..16]));
                std::env::current_exe().map_err(|e| Msg::raw(e.to_string())).and_then(|exe| put_in_place(&zip, &exe))
            }
        };
        send(match done {
            Ok(client) => News::Installed(client),
            Err(why) => News::Failed(why),
        });
    });
}

/// Swaps in the files from the zip. The ones they replace stay beside them, ending in .previous.
/// Windows lets a running program be renamed, so the launcher can do this to itself, and to a client that is in use.
fn put_in_place(zip: &[u8], exe: &Path) -> Result<PathBuf, Msg> {
    let damaged = || Msg::new("The download was damaged. Try again.");
    let blocked = || Msg::new("Couldn't replace the old files. Move the launcher to a normal folder, such as Documents.");
    let folder = exe.parent().ok_or_else(blocked)?;
    let (mut launcher, mut client) = (None, None);
    for (name, data) in unzip(zip).ok_or_else(damaged)? {
        let name = name.rsplit('/').next().unwrap_or_default().to_owned();
        let program = data.len() > 0x10000 && data.starts_with(b"MZ");
        let plain = name.bytes().all(|b| b.is_ascii_alphanumeric() || b"_.".contains(&b));
        if name == "YoruneLauncher.exe" && program {
            launcher = Some(data);
        } else if name.starts_with("Yorune_") && name.ends_with(".dll") && plain && program {
            client = Some((name, data));
        }
    }
    let (launcher, (client_name, client)) = launcher.zip(client).ok_or_else(damaged)?;
    let client_file = folder.join(client_name);
    let mut undo: Vec<(PathBuf, PathBuf)> = Vec::new();
    for (file, data) in [(client_file.as_path(), &client), (exe, &launcher)] {
        let new = with_ending(file, ".new");
        let old = with_ending(file, ".previous");
        let step = std::fs::write(&new, data).and_then(|()| {
            if file.exists() {
                let _ = std::fs::remove_file(&old);
                std::fs::rename(file, &old)?;
                undo.push((old.clone(), file.to_path_buf()));
            }
            std::fs::rename(&new, file)
        });
        if let Err(e) = step {
            problem("Update", format!("Could not replace {}: {e}. Everything is put back.", file.display()));
            let _ = std::fs::remove_file(&new);
            for (old, file) in undo.iter().rev() {
                let _ = std::fs::remove_file(file);
                let _ = std::fs::rename(old, file);
            }
            return Err(blocked());
        }
        detail("Update", format!("Put {} in place ({})", file.display(), size(data.len() as u64)));
    }
    Ok(client_file)
}

fn with_ending(file: &Path, ending: &str) -> PathBuf {
    let mut name = file.as_os_str().to_owned();
    name.push(ending);
    name.into()
}

pub fn sha256(data: &[u8]) -> String {
    let mut hash = [0u8; 32];
    let ok = unsafe { BCryptHash(BCRYPT_SHA256_ALG_HANDLE, std::ptr::null(), 0, data.as_ptr(), data.len() as u32, hash.as_mut_ptr(), 32) };
    if ok != 0 {
        return String::new(); // matches nothing
    }
    hash.iter().map(|b| format!("{b:02x}")).collect()
}

/// The files in a zip: names and contents.
fn unzip(zip: &[u8]) -> Option<Vec<(String, Vec<u8>)>> {
    let u16_at = |o: usize| Some(u16::from_le_bytes(zip.get(o..o + 2)?.try_into().ok()?) as usize);
    let u32_at = |o: usize| Some(u32::from_le_bytes(zip.get(o..o + 4)?.try_into().ok()?) as usize);
    let end = (0..=zip.len().checked_sub(22)?).rev().take(70_000).find(|&o| zip[o..].starts_with(b"PK\x05\x06"))?;
    let (count, mut at) = (u16_at(end + 10)?, u32_at(end + 16)?);
    let mut out = Vec::new();
    for _ in 0..count.min(64) {
        if !zip.get(at..)?.starts_with(b"PK\x01\x02") {
            return None;
        }
        let (method, packed, size, name_len) = (u16_at(at + 10)?, u32_at(at + 20)?, u32_at(at + 24)?, u16_at(at + 28)?);
        let local = u32_at(at + 42)?;
        let name = String::from_utf8(zip.get(at + 46..at + 46 + name_len)?.to_vec()).ok()?;
        let start = local + 30 + u16_at(local + 26)? + u16_at(local + 28)?;
        let data = zip.get(start..start.checked_add(packed)?)?;
        let data = match method {
            0 => data.to_vec(),
            8 => miniz_oxide::inflate::decompress_to_vec_with_limit(data, size.min(MOST)).ok()?,
            _ => return None,
        };
        if data.len() != size {
            return None;
        }
        out.push((name, data));
        at += 46 + name_len + u16_at(at + 30)? + u16_at(at + 32)?;
    }
    Some(out)
}

/// Downloads a file with Windows' own HTTPS.
pub(crate) fn get(url: &str, most: usize, progress: &dyn Fn(u64, Option<u64>)) -> Result<Vec<u8>, String> {
    match request("YoruneLauncher", "GET", url, None, most, progress)? {
        (200, data) => Ok(data),
        (other, _) => Err(format!("the server answered {other}")),
    }
}

/// Any request. `agent` is what the launcher calls itself there. Says what the server answered, and the text or file with it.
pub(crate) fn request(agent: &str, method: &str, url: &str, header: Option<&str>, most: usize, progress: &dyn Fn(u64, Option<u64>)) -> Result<(u32, Vec<u8>), String> {
    #[cfg(feature = "shots")]
    let url = &std::env::var("YORUNE_TEST_SERVER").map_or(url.to_owned(), |s| format!("{s}/{}", url.rsplit('/').next().unwrap_or_default()));
    let (secure, rest) = match url.strip_prefix("https://") {
        Some(r) => (true, r),
        None if cfg!(feature = "shots") => (false, url.strip_prefix("http://").ok_or("bad address")?),
        None => return Err("only https".into()),
    };
    let (host, path) = rest.split_once('/').ok_or("bad address")?;
    let (host, port) = match host.split_once(':') {
        Some((h, p)) => (h, p.parse().map_err(|_| "bad address")?),
        None => (host, if secure { 443 } else { 80 }),
    };
    let wide = |s: &str| s.encode_utf16().chain([0]).collect::<Vec<u16>>();
    struct Handle(*mut std::ffi::c_void);
    impl Drop for Handle {
        fn drop(&mut self) {
            if !self.0.is_null() {
                unsafe { WinHttpCloseHandle(self.0) };
            }
        }
    }
    let failed = |what: &str| format!("{what}: {}", std::io::Error::last_os_error());
    let own = |h: *mut std::ffi::c_void, what: &str| if h.is_null() { Err(failed(what)) } else { Ok(Handle(h)) };
    unsafe {
        let none = std::ptr::null();
        let session = own(WinHttpOpen(wide(agent).as_ptr(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, none, none, 0), "internet")?;
        WinHttpSetTimeouts(session.0, 8000, 8000, 15000, 20000);
        let site = own(WinHttpConnect(session.0, wide(host).as_ptr(), port, 0), "connecting")?;
        let flags = if secure { WINHTTP_FLAG_SECURE } else { 0 };
        let request = own(
            WinHttpOpenRequest(site.0, wide(method).as_ptr(), wide(&format!("/{path}")).as_ptr(), none, none, std::ptr::null(), flags),
            "asking",
        )?;
        if let Some(h) = header {
            if WinHttpAddRequestHeaders(request.0, wide(h).as_ptr(), u32::MAX, WINHTTP_ADDREQ_FLAG_ADD) == 0 {
                return Err(failed("asking"));
            }
        }
        if WinHttpSendRequest(request.0, none, 0, std::ptr::null(), 0, 0, 0) == 0 || WinHttpReceiveResponse(request.0, std::ptr::null_mut()) == 0 {
            return Err(failed("no answer"));
        }
        let number = |what: u32| {
            let (mut v, mut size) = (0u32, 4u32);
            let ok = WinHttpQueryHeaders(request.0, what | WINHTTP_QUERY_FLAG_NUMBER, none, (&mut v as *mut u32).cast(), &mut size, std::ptr::null_mut());
            (ok != 0).then_some(v)
        };
        let status = number(WINHTTP_QUERY_STATUS_CODE).unwrap_or(0);
        let all = number(WINHTTP_QUERY_CONTENT_LENGTH).map(u64::from);
        let mut out = Vec::new();
        let mut part = vec![0u8; 64 << 10];
        loop {
            let mut got = 0u32;
            if WinHttpReadData(request.0, part.as_mut_ptr().cast(), part.len() as u32, &mut got) == 0 {
                return Err(failed("the download stopped"));
            }
            if got == 0 {
                break;
            }
            out.extend_from_slice(&part[..got as usize]);
            if out.len() > most {
                return Err("the file is too big".into());
            }
            progress(out.len() as u64, all);
        }
        if all.is_some_and(|a| a != out.len() as u64) {
            return Err("the download stopped early".into());
        }
        Ok((status, out))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn answer(tag: &str, url: &str, digest: &str) -> Vec<u8> {
        format!(r#"{{"tag_name":"{tag}","assets":[{{"name":"Yorune-1.zip","browser_download_url":"{url}","digest":{digest}}}]}}"#).into_bytes()
    }
    const GOOD: &str = "https://github.com/zaxdroo/yorune/releases/download/v1/Yorune-1.zip";

    #[test]
    fn versions() {
        let sum = format!("\"sha256:{}\"", "ab".repeat(32));
        for (tag, mine, newer) in [("v26.71.2", "26.71.1", true), ("v26.71.10", "26.71.9", true), ("v26.71", "26.71.1", false),
                                   ("v26.71.1", "26.71.1", false), ("v26.80", "26.71.5", true), ("v26.71.0", "26.71", false), ("v27.0", "26.71", true)] {
            assert_eq!(newest(&answer(tag, GOOD, &sum), mine).unwrap().newer.is_some(), newer, "{tag} after {mine}");
        }
        assert!(newest(&answer("v99", "https://example.com/Yorune-1.zip", &sum), "1").is_err(), "another site");
        assert!(newest(&answer("v99", GOOD, "null"), "1").is_err(), "no checksum");
        assert!(newest(b"<html>", "1").is_err());
    }

    #[test]
    fn notes() {
        let text = "Hello **you**.\r\n\r\n\r\n## New\n- See [here](https://x.y/z) and `this`\n\n## Install\n1. Download";
        assert_eq!(plain(text), ["Hello you.", "", "## New", "- See here and this"]);
        assert!(plain("[broken](").len() < 2 && plain("").is_empty());
    }

    #[test]
    fn checksums_and_zips() {
        assert_eq!(sha256(b"abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        for junk in [&b""[..], b"PK\x05\x06", &[0; 100], b"not a zip at all, but long enough to look"] {
            assert!(unzip(junk).is_none_or(|z| z.is_empty()));
        }
    }

    #[test]
    fn nothing_changes_when_it_cannot_finish() {
        let dir = std::env::temp_dir().join(format!("yorune-test-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let exe = dir.join("YoruneLauncher.exe");
        std::fs::write(&exe, b"old").unwrap();
        assert!(put_in_place(b"junk", &exe).is_err());
        assert_eq!(std::fs::read(&exe).unwrap(), b"old");
        assert_eq!(std::fs::read_dir(&dir).unwrap().count(), 1);
        std::fs::remove_dir_all(&dir).unwrap();
    }
}
