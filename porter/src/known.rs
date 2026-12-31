//! What was read by hand in newer games, for the few values that the clues do not settle there.
use crate::find::Value;
use crate::image::Image;
use crate::port::{Kind, Port};
use serde::Deserialize;
use std::collections::HashMap;

#[derive(Deserialize)]
struct Game {
    /// when it was built, and how big it is in memory
    stamp: (u32, u32),
    /// read by hand
    checked: HashMap<String, u32>,
    /// not to be used there: it could not be confirmed, or works in another way
    lost: Vec<String>,
    /// the offsets and class table places found by themselves: they tell whether another game is still like this one
    found: HashMap<String, u32>,
}

/// Changes with everything this updater knows. `version` is the launcher's: each one brings its own client.
pub fn revision(version: &str) -> u32 {
    const SEARCH: &str = "2"; // raise it when the search itself gets better
    [version, SEARCH, include_str!("known.json")].iter().flat_map(|s| s.bytes()).fold(0x811C_9DC5, |h, b| (h ^ u32::from(b)).wrapping_mul(0x0100_0193))
}

/// Fills in what is missing. In exactly this game everything that was checked counts. In a game close to it only offsets do
/// (code always moves), and only when all but a few of the others are the same.
pub fn fill(image: &Image, port: &Port, values: &mut [Option<Value>], reasons: &mut [&'static str]) {
    let games: Vec<Game> = serde_json::from_str(include_str!("known.json")).expect("made by tools/make_known.py");
    let still = |g: &Game| {
        let seen: Vec<bool> = port.wants.iter().zip(values.iter()).filter_map(|(w, v)| Some(v.as_ref().filter(|v| !v.guessed)?.value == *g.found.get(&w.id)?)).collect();
        let same = seen.iter().filter(|&&s| s).count();
        (seen.len() >= 60 && same * 100 >= seen.len() * 97).then_some(same)
    };
    let exact = games.iter().find(|g| g.stamp == image.stamp);
    let Some(game) = exact.or_else(|| games.iter().filter_map(|g| Some((still(g)?, g))).max_by_key(|g| g.0).map(|g| g.1)) else { return };
    for (i, w) in port.wants.iter().enumerate() {
        if exact.is_some() && game.lost.contains(&w.id) {
            values[i] = None;
            reasons[i] = "it works differently in this version";
        }
        let Some(&value) = game.checked.get(&w.id) else { continue };
        let offset = matches!(w.kind, Kind::Field | Kind::Virtual);
        if exact.is_some() || offset && values[i].is_none() {
            values[i] = Some(Value { value, agree: 1, against: 0, weight: 1.0, guessed: exact.is_none() });
            reasons[i] = "";
        }
    }
}
