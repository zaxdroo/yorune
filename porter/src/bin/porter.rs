//! For developers:
//!   porter make <game.exe> <client.dll> <spec.json> <out.dll>    add the clue file to a client
//!   porter find <game.exe> <client.dll> [out.dll]                show what is found in a game, and build for it
//!   porter why <game.exe> <client.dll> <id ...>                  show what every clue of these values says
//!   porter names <game.exe> <client.dll> <offsets.json> <out>    write down what it recognises in a game, for the decompiler
use std::path::Path;
use yorune_porter::{build, find, image::Image, make, port};

fn main() {
    if let Err(e) = run() {
        eprintln!("{e}");
        std::process::exit(1);
    }
}

fn run() -> Result<(), String> {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let file = |p: &str| std::fs::read(p).map_err(|e| format!("{p}: {e}"));
    let start = std::time::Instant::now();
    match args.iter().map(String::as_str).collect::<Vec<_>>()[..] {
        ["make", game, client, spec, out] => {
            let image = Image::open(Path::new(game))?;
            let raw = file(client)?;
            let (body, _) = port::detach(&raw);
            let spec = serde_json::from_slice(&file(spec)?).map_err(|e| format!("spec: {e}"))?;
            let port = make::make(&image, body, spec, &|s| eprintln!("{:5.1}s {s}", start.elapsed().as_secs_f32()))?;
            let whole = port::attach(body, &port);
            eprintln!("{:5.1}s {} shapes, {} values, {} places, {} KB of clues", start.elapsed().as_secs_f32(), port.shapes.len(), port.wants.len(), port.sites.len(), (whole.len() - body.len()) / 1024);
            for w in port.wants.iter().filter(|w| w.clues.len() < 2 && w.slot.is_none() && w.with.is_none() && w.kind != port::Kind::Key) {
                println!("few clues ({}): {} {}", w.clues.len(), w.id, w.name);
            }
            std::fs::write(out, whole).map_err(|e| e.to_string())
        }
        ["find", game, client, ref rest @ ..] => {
            let image = Image::open(Path::new(game))?;
            let raw = file(client)?;
            let (body, port) = port::detach(&raw);
            let port = port.ok_or("this client has no clue file")?;
            let slow = std::env::var_os("PORTER_TIMES").is_some();
            let from = std::time::Instant::now();
            let found = find::find(&image, &port, &|p| if slow { eprintln!("{:.2}s {:.0}%", from.elapsed().as_secs_f32(), p * 100.0) });
            let mut wrong = 0;
            for (i, w) in port.wants.iter().enumerate() {
                match &found.values[i] {
                    Some(v) => {
                        wrong += (v.value != w.old) as u32;
                        println!("{:44} {:#x} -> {:#x}  {}+{} w{:.2}{}", w.id, w.old, v.value, v.agree, v.against, v.weight, if v.guessed { " from its neighbours" } else { "" });
                    }
                    None => println!("{:44} {:#x} MISSING: {}{}", w.id, w.old, found.reasons[i], if w.core { " (core)" } else { "" }),
                }
            }
            for (t, f) in port.tables.iter().zip(&found.tables) {
                println!("table {:24} {:3} -> {}", t.name, t.slots.len(), f.map_or("not found".into(), |f| format!("{} at {:#x}", f.1, f.0)));
            }
            let missing = found.values.iter().filter(|v| v.is_none()).count();
            println!("{} values, {missing} missing, {wrong} moved; {}/{} functions matched; {:.1}s", port.wants.len(), found.matched, port.shapes.len(), start.elapsed().as_secs_f32());
            println!("the file says it is {:?}", found.file_version);
            match build::build(body, &port, &found, build::shown_version(&port.game).ok_or("version")?) {
                Ok(b) => {
                    println!("client built; switched off: {}", if b.off.is_empty() { "nothing".into() } else { b.off.join(", ") });
                    let mut same = body.to_vec();
                    build::set_checksum(&mut same);
                    println!("identical to the original: {}", b.client == same);
                    if let [out] = rest {
                        std::fs::write(out, b.client).map_err(|e| e.to_string())?;
                    }
                }
                Err(build::Refused(list)) => println!("no client: {} core values missing", list.len()),
            }
            Ok(())
        }
        ["why", game, client, ref ids @ ..] => {
            let raw = file(client)?;
            let (image, port) = (Image::open(Path::new(game))?, port::detach(&raw).1.ok_or("this client has no clue file")?);
            find::why(&image, &port, ids);
            let found = find::find(&image, &port, &|_| {});
            for w in port.wants.iter().filter(|w| ids.contains(&w.id.as_str())) {
                if let Some((t, s)) = w.slot {
                    println!("== {}", w.id);
                    find::why_slot(&image, &port, &found, t, s);
                }
            }
            Ok(())
        }
        ["names", game, client, names, out] => {
            let image = Image::open(Path::new(game))?;
            let raw = file(client)?;
            let port = port::detach(&raw).1.ok_or("this client has no clue file")?;
            // [name, kind, about, certain] by id
            let known: std::collections::HashMap<String, (String, String, String, bool)> = serde_json::from_slice(&file(names)?).map_err(|e| format!("{names}: {e}"))?;
            let found = find::find(&image, &port, &|_| {});
            let head = file(game)?;
            let word = |at: usize| head.get(at..at + 4).map_or(0, |b| u32::from_le_bytes([b[0], b[1], b[2], b[3]]));
            let pe = word(0x3C) as usize;
            let mut text = format!("# Made by the updater from the fingerprints of game {}. Which game this was read from:\ngame | {:x} | {:x}\n", port.game, word(pe + 8), word(pe + 24 + 56));
            for (t, f) in port.tables.iter().zip(&found.tables) {
                if let Some((rva, slots)) = f {
                    text += &format!("table | {} | {rva:x} | {slots}\n", t.name);
                }
            }
            let mut lost = 0;
            for (i, w) in port.wants.iter().enumerate() {
                if let (Some(n), Some(v)) = (w.id.strip_prefix("sig."), &found.values[i]) {
                    text += &format!("sig | {n} | {:x}\n", v.value);
                }
                let Some((name, _, about, sure)) = known.get(&w.id) else { continue };
                let kind = match w.kind {
                    port::Kind::Address => "func",
                    port::Kind::Virtual => "slot",
                    port::Kind::Field => "field",
                    port::Kind::Key => continue, // the decompiler works those out itself
                };
                match &found.values[i] {
                    Some(v) => text += &format!("{kind} | {name} | {:x} | {}{about}\n", v.value, if *sure { "" } else { "(not certain) " }),
                    None => {
                        lost += 1;
                        text += &format!("lost | {name} | {}\n", found.reasons[i]);
                    }
                }
            }
            std::fs::write(out, text).map_err(|e| format!("{out}: {e}"))?;
            println!("{} values recognised, {lost} not; {}/{} functions alike; {:.1}s", port.wants.len() - found.values.iter().filter(|v| v.is_none()).count(), found.matched, port.shapes.len(), start.elapsed().as_secs_f32());
            Ok(())
        }
        _ => Err("porter make <game> <client> <spec> <out>  |  porter find <game> <client> [out]  |  porter names <game> <client> <offsets.json> <out>".into()),
    }
}
