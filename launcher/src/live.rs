//! How many people play with Yorune right now. Every launcher whose game has the client in it raises a counter once in five minutes, and
//! every launcher reads that number. The counter belongs to a free public service (Abacus). Nothing about you goes there: no name, no
//! account, no version, only "one more". A new counter starts every five minutes; whoever started one also deletes it again.
#![cfg_attr(feature = "shots", allow(unused))]
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{mpsc, Arc};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

const SITE: &str = "https://abacus.jasoncameron.dev";
const ROOM: &str = "73552df933a5d4185c91";
/// so many seconds one counter lasts
const EVERY: u64 = 300;

/// (method, address, key to delete with) -> (answer, text)
type Ask<'a> = &'a dyn Fn(&str, &str, Option<&str>) -> Result<(u32, String), String>;

#[derive(Default)]
struct Counter {
    /// the counter this launcher is in already
    counted: u64,
    /// counters it started, with the key to delete them
    mine: Vec<(u64, String)>,
}

fn value(text: &str) -> Result<u32, String> {
    let v: serde_json::Value = serde_json::from_str(text).map_err(|_| "a strange answer")?;
    v["value"].as_i64().or_else(|| v["value"].as_str()?.parse().ok()).and_then(|n| u32::try_from(n).ok()).ok_or_else(|| "a strange answer".into())
}

impl Counter {
    fn look(slot: u64, ask: Ask) -> Result<u32, String> {
        match ask("GET", &format!("{SITE}/get/{ROOM}/{slot}"), None)? {
            (200, text) => value(&text),
            (404, _) => Ok(0),
            (other, _) => Err(format!("the server answered {other}")),
        }
    }

    /// Counts itself in when it has to, and says how many there are.
    fn round(&mut self, now: u64, playing: bool, ask: Ask) -> Result<u32, String> {
        let slot = now / EVERY;
        let here = if playing && self.counted != slot {
            let n = match ask("GET", &format!("{SITE}/create/{ROOM}/{slot}?initializer=1"), None)? {
                (201, text) => {
                    if let Some(key) = serde_json::from_str::<serde_json::Value>(&text).ok().and_then(|v| Some(v["admin_key"].as_str()?.to_owned())) {
                        self.mine.push((slot, key));
                    }
                    1
                }
                (409, _) => match ask("GET", &format!("{SITE}/hit/{ROOM}/{slot}"), None)? {
                    (200, text) => value(&text)?,
                    (other, _) => return Err(format!("the server answered {other}")),
                },
                (other, _) => return Err(format!("the server answered {other}")),
            };
            self.counted = slot;
            n
        } else {
            Self::look(slot, ask)?
        };
        // the one before is complete, this one is still filling
        let before = Self::look(slot - 1, ask)?;
        self.mine.retain(|(old, key)| {
            let over = old + 2 <= slot;
            if over {
                let _ = ask("POST", &format!("{SITE}/delete/{ROOM}/{old}"), Some(key));
            }
            !over
        });
        Ok(here.max(before).max(u32::from(playing)))
    }
}

pub struct Live {
    /// None: switched off, or nobody answers
    pub count: Option<u32>,
    rx: mpsc::Receiver<Option<u32>>,
    playing: Arc<AtomicBool>,
    wanted: Arc<AtomicBool>,
}

impl Live {
    pub fn new(wake: impl Fn() + Send + 'static) -> Self {
        let (tx, rx) = mpsc::channel();
        let (playing, wanted) = (Arc::new(AtomicBool::new(false)), Arc::new(AtomicBool::new(false)));
        #[cfg(feature = "shots")]
        {
            // pictures never count anybody
            let _ = (tx, wake);
            return Self { count: Some(12), rx, playing, wanted };
        }
        #[cfg(not(feature = "shots"))]
        {
            let (p, w) = (playing.clone(), wanted.clone());
            std::thread::spawn(move || {
                let note = crate::data_dir::path().map(|d| d.join("live.txt"));
                // a launcher that is opened twice in five minutes is still one
                let mut c = Counter { counted: note.as_ref().and_then(|f| std::fs::read_to_string(f).ok()?.trim().parse().ok()).unwrap_or(0), ..Default::default() };
                let ask = |method: &str, url: &str, key: Option<&str>| {
                    let auth = key.map(|k| format!("Authorization: Bearer {k}"));
                    crate::self_update::request("launcher", method, url, auth.as_deref(), 4096, &|_, _| {}).map(|(s, b)| (s, String::from_utf8_lossy(&b).into_owned()))
                };
                let (mut last, mut was, mut bad) = (None::<Instant>, false, 0u32);
                loop {
                    std::thread::sleep(Duration::from_millis(1500));
                    if !w.load(Ordering::Relaxed) {
                        last = None;
                        continue;
                    }
                    let now_playing = p.load(Ordering::Relaxed);
                    let now = SystemTime::now().duration_since(UNIX_EPOCH).map_or(0, |d| d.as_secs());
                    // once a minute; at once when you start to play; less and less often while nobody answers
                    let wait = Duration::from_secs(60 * u64::from((1 + bad).min(10)));
                    if last.is_some_and(|l| l.elapsed() < wait) && (was == now_playing || bad > 0) || now < EVERY * 10 {
                        continue;
                    }
                    (last, was) = (Some(Instant::now()), now_playing);
                    let counted = c.counted;
                    let r = c.round(now, now_playing, &ask);
                    if c.counted != counted {
                        if let Some(f) = &note {
                            let _ = std::fs::write(f, c.counted.to_string());
                        }
                    }
                    bad = if r.is_ok() { 0 } else { bad + 1 };
                    if r.is_ok() || bad == 3 {
                        if tx.send(r.ok()).is_err() {
                            return;
                        }
                        wake();
                    }
                }
            });
            Self { count: None, rx, playing, wanted }
        }
    }

    pub fn tick(&mut self, wanted: bool, playing: bool) {
        self.playing.store(playing, Ordering::Relaxed);
        self.wanted.store(wanted, Ordering::Relaxed);
        while let Ok(n) = self.rx.try_recv() {
            self.count = n;
        }
        if !wanted && !cfg!(feature = "shots") {
            self.count = None;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::RefCell;
    use std::collections::HashMap;

    /// the service, as it answered when it was tried
    fn server(all: &RefCell<HashMap<String, (i64, String)>>, method: &str, url: &str, key: Option<&str>) -> Result<(u32, String), String> {
        let path = url.strip_prefix(SITE).unwrap().split('?').next().unwrap().to_owned();
        let mut p = path.splitn(4, '/').skip(1);
        let (what, room, slot) = (p.next().unwrap(), p.next().unwrap(), p.next().unwrap().to_owned());
        assert!(room == ROOM && slot.parse::<u64>().is_ok());
        assert_eq!(method == "POST", what == "delete");
        let mut all = all.borrow_mut();
        Ok(match (what, all.get_mut(&slot)) {
            ("create", Some(_)) => (409, r#"{"error":"Key already exists, please use a different key."}"#.into()),
            ("create", None) => {
                all.insert(slot.clone(), (1, format!("key{slot}")));
                (201, format!(r#"{{"admin_key":"key{slot}","key":"{slot}","namespace":"{ROOM}","value":1}}"#))
            }
            ("hit", Some(c)) => {
                c.0 += 1;
                (200, format!(r#"{{"value":{}}}"#, c.0))
            }
            ("get", Some(c)) => (200, format!(r#"{{"value":{}}}"#, c.0)),
            ("delete", Some(c)) => {
                assert_eq!(key, Some(c.1.as_str()));
                all.remove(&slot);
                (200, r#"{"status":"ok"}"#.into())
            }
            _ => (404, r#"{"error":"Key not found"}"#.into()),
        })
    }

    #[test]
    fn counting() {
        let all = RefCell::new(HashMap::new());
        let ask = |m: &str, u: &str, k: Option<&str>| server(&all, m, u, k);
        let (mut a, mut b, mut c) = (Counter::default(), Counter::default(), Counter::default());
        let t = 1_800_000_000;
        assert_eq!(c.round(t, false, &ask), Ok(0)); // nobody there, and looking counts nobody
        assert_eq!(a.round(t + 1, true, &ask), Ok(1));
        assert_eq!(b.round(t + 2, true, &ask), Ok(2));
        for s in [10, 70, 130] {
            assert_eq!(a.round(t + s, true, &ask), Ok(2)); // once in five minutes, however often it looks
        }
        assert_eq!(c.round(t + 131, false, &ask), Ok(2));
        // the next five minutes: still two at once, though only one has counted itself yet
        assert_eq!(a.round(t + 301, true, &ask), Ok(2));
        assert_eq!(c.round(t + 302, false, &ask), Ok(2));
        // b has left: two rounds later it is gone, and old counters are deleted
        assert_eq!(a.round(t + 601, true, &ask), Ok(1));
        assert_eq!(c.round(t + 1300, false, &ask), Ok(0));
        for k in 3..40 {
            a.round(t + 300 * k, true, &ask).unwrap();
        }
        assert!(all.borrow().len() <= 2, "{:?}", all.borrow());
    }

    #[test]
    fn trouble() {
        let mut a = Counter::default();
        for (code, text) in [(500, ""), (429, "{}"), (200, "<html>"), (200, r#"{"value":-4}"#)] {
            assert!(a.round(1_800_000_000, false, &|_, _, _| Ok((code, text.to_owned()))).is_err());
        }
        assert!(a.round(1_800_000_000, true, &|_, _, _| Err("no internet".into())).is_err() && a.counted == 0);
    }

    /// Asks the real service, without counting anybody: cargo test -- --ignored the_real_service
    #[test]
    #[ignore]
    fn the_real_service() {
        let ask = |m: &str, u: &str, _: Option<&str>| crate::self_update::request("launcher", m, u, None, 4096, &|_, _| {}).map(|(s, b)| (s, String::from_utf8_lossy(&b).into_owned()));
        let now = SystemTime::now().duration_since(UNIX_EPOCH).unwrap().as_secs();
        println!("playing now: {:?}", Counter::default().round(now, false, &ask).unwrap());
    }
}
