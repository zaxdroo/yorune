//! For testing on two real versions of a program:   realtest <old.exe> <new.exe> [how many]
//! A text used by one function only, in both versions, says for certain which function became which. The finder gets
//! those functions as its task, without being allowed to look at any text, and its answers are compared.
use std::collections::{HashMap, HashSet};
use std::path::Path;
use std::sync::atomic::Ordering;
use yorune_porter::port::{Kind, Port, VersionPlaces};
use yorune_porter::{find, image::Image, make, token};

/// text -> the only function that uses it
fn owners(image: &Image) -> HashMap<Vec<u8>, u32> {
    let parts = find::every_function(image, &|_| {}, Vec::new, |out: &mut Vec<(Vec<u8>, u32)>, f, steps| {
        for s in steps {
            if s.ins.mnemonic() == iced_x86::Mnemonic::Lea && s.ins.is_ip_rel_memory_operand() {
                let bytes = image.read_up_to(s.ins.ip_rel_memory_address().wrapping_sub(image.base) as u32, 240);
                let len = bytes.iter().position(|&b| b == 0).unwrap_or(0);
                if len >= 10 && bytes[..len].iter().all(|&b| (32..127).contains(&b)) {
                    out.push((bytes[..len].to_vec(), f));
                }
            }
        }
    });
    let mut all: HashMap<Vec<u8>, HashSet<u32>> = HashMap::new();
    for (t, f) in parts.into_iter().flatten() {
        all.entry(t).or_default().insert(f);
    }
    all.into_iter().filter(|(_, f)| f.len() == 1).map(|(t, f)| (t, *f.iter().next().unwrap())).collect()
}

fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect();
    let (old, new) = (Image::open(Path::new(&a[0])).unwrap(), Image::open(Path::new(&a[1])).unwrap());
    let many: usize = a.get(2).map_or(2000, |n| n.parse().unwrap());
    let (was, is) = (owners(&old), owners(&new));
    let mut pairs: HashMap<u32, HashSet<u32>> = HashMap::new();
    for (text, f) in &was {
        if let Some(g) = is.get(text) {
            pairs.entry(*f).or_default().insert(*g);
        }
    }
    // Functions that were split or merged point in two directions: those prove nothing.
    let mut back: HashMap<u32, u32> = HashMap::new();
    pairs.values().flatten().for_each(|g| *back.entry(*g).or_default() += 1);
    let mut truth: Vec<(u32, u32)> = pairs
        .into_iter()
        .filter(|(_, g)| g.len() == 1)
        .map(|(f, g)| (f, *g.iter().next().unwrap()))
        .filter(|(_, g)| back[g] == 1)
        .collect();
    let mix = |f: u32| (f as u64).wrapping_mul(0x9E37_79B9_7F4A_7C15);
    truth.sort_by_key(|t| mix(t.0));
    println!("{} and {} functions; {} known for certain in both", old.functions.len(), new.functions.len(), truth.len());
    if a.len() > 3 {
        tables(&old, &new, &truth, &a[3..]);
        return;
    }
    truth.truncate(many);

    token::IGNORE_TEXT.store(true, Ordering::Relaxed);
    // how different is the real new version?
    let (mut same, mut like) = (0, 0.0);
    for &(f, g) in &truth {
        let (x, y) = (token::tokens(&token::function(&old, f)), token::tokens(&token::function(&new, g)));
        same += (x == y) as usize;
        like += token::likeness(&token::align(&x, &y), y.len());
    }
    println!("of {} tried: {:.0}% have the same instructions, on average they are {:.0}% alike", truth.len(), 100.0 * same as f32 / truth.len() as f32, 100.0 * like / truth.len() as f32);
    let spec = make::Spec {
        game: "old".into(),
        tables: Vec::new(),
        wants: truth.iter().map(|t| make::SpecWant { id: format!("{:x}", t.0), name: String::new(), kind: Kind::Address, old: t.0, ..Default::default() }).collect(),
        sites: Vec::new(),
        modules: Vec::new(),
        version: VersionPlaces::default(),
    };
    let port: Port = make::make(&old, &[0; 0x200], spec, &|_| {}).unwrap();
    let found = find::find(&new, &port, &|_| {});
    let (mut right, mut wrong, mut missing) = (0, 0, 0);
    for ((f, g), v) in truth.iter().zip(&found.values) {
        match v {
            Some(v) if v.value == *g => right += 1,
            Some(v) => {
                wrong += 1;
                if wrong <= 12 {
                    let text = was.iter().filter(|(t, o)| *o == f && is.get(*t) == Some(g)).map(|(t, _)| String::from_utf8_lossy(t).into_owned()).next().unwrap_or_default();
                    let new_text = is.iter().filter(|(_, o)| **o == v.value).map(|(t, _)| String::from_utf8_lossy(t).into_owned()).next().unwrap_or_default();
                    println!("WRONG {f:#x}: found {:#x}, should be {g:#x} ({}+{} w{:.2})  \"{:.60}\" / \"{:.60}\"", v.value, v.agree, v.against, v.weight, text, new_text);
                }
            }
            None => missing += 1,
        }
    }
    let n = truth.len() as f32;
    println!("REAL TEST {right} right ({:.1}%), {missing} not found ({:.1}%), {wrong} WRONG ({:.2}%)", 100.0 * right as f32 / n, 100.0 * missing as f32 / n, 100.0 * wrong as f32 / n);
}

/// Class tables and fields:   realtest <old> <new> 0 Name:address:count ...
/// Every place in the tables and every field the classes use is asked for. Functions known for certain say which
/// place in the table is which, and (where the code is the same) where each field is now.
fn tables(old: &Image, new: &Image, truth: &[(u32, u32)], list: &[String]) {
    let known: HashMap<u32, u32> = truth.iter().copied().collect();
    let mut spec = make::Spec { game: "old".into(), tables: Vec::new(), wants: Vec::new(), sites: Vec::new(), modules: Vec::new(), version: VersionPlaces::default() };
    let mut field_truth: HashMap<String, HashMap<u32, u32>> = HashMap::new();
    for t in list {
        let p: Vec<&str> = t.split(':').collect();
        let (name, rva, count) = (p[0], u32::from_str_radix(p[1], 16).unwrap(), p[2].parse::<u32>().unwrap());
        spec.tables.push(make::SpecTable { name: name.into(), rva, count });
        let mut fields = std::collections::BTreeSet::new();
        for i in 0..count {
            spec.wants.push(make::SpecWant { id: format!("{name}.v.{i}"), kind: Kind::Virtual, old: 8 * i, table: name.into(), group: format!("{name}.v"), ..Default::default() });
            let Some(f) = old.pointer(rva + 8 * i) else { continue };
            let code = token::function(old, f);
            let own = make::own_fields(&code);
            fields.extend(own.iter().map(|x| x.1).filter(|&v| v >= 0x20 && v < 0x4000));
            if let Some(&g) = known.get(&f) {
                let now = token::function(new, g);
                if token::tokens(&code) == token::tokens(&now) {
                    for (k, v) in own {
                        *field_truth.entry(format!("{name}.f.{v:x}")).or_default().entry(now[k].ins.memory_displacement32()).or_default() += 1;
                    }
                }
            }
        }
        spec.wants.extend(fields.into_iter().map(|v| make::SpecWant { id: format!("{name}.f.{v:x}"), kind: Kind::Field, old: v, table: name.into(), group: format!("{name}.f"), ..Default::default() }));
    }
    token::IGNORE_TEXT.store(true, Ordering::Relaxed);
    let port: Port = make::make(old, &[0; 0x200], spec, &|_| {}).unwrap();
    let found = find::find(new, &port, &|_| {});
    for (t, name) in list.iter().map(|t| t.split(':').next().unwrap()).enumerate() {
        let Some((head, len)) = found.tables[t] else {
            println!("{name}: table not found");
            continue;
        };
        let place: HashMap<u32, u32> = (0..len as u32).filter_map(|j| new.pointer(head + 8 * j).map(|g| (g, j))).collect();
        let rva = u32::from_str_radix(list[t].split(':').nth(1).unwrap(), 16).unwrap();
        for (kind, what) in [(Kind::Virtual, "functions"), (Kind::Field, "fields")] {
            let (mut right, mut wrong, mut missing, mut all, mut moved) = (0, Vec::new(), 0, 0, 0);
            for (w, v) in port.wants.iter().zip(&found.values).filter(|(w, _)| w.kind == kind && w.group.starts_with(&format!("{name}."))) {
                all += 1;
                let now = if kind == Kind::Virtual {
                    old.pointer(rva + w.old).and_then(|f| known.get(&f)).and_then(|g| place.get(g)).map(|j| 8 * j)
                } else {
                    field_truth.get(&w.id).filter(|m| m.len() == 1).map(|m| *m.keys().next().unwrap())
                };
                let v = v.as_ref().filter(|v| v.weight > 0.0);
                moved += v.is_some_and(|v| v.value != w.old) as u32;
                match (v, now) {
                    (None, _) => missing += 1,
                    (Some(v), Some(n)) if v.value == n => right += 1,
                    (Some(v), Some(n)) => wrong.push(format!("{} -> {:#x}, should be {n:#x} ({}+{} w{:.1})", w.id, v.value, v.agree, v.against, v.weight)),
                    _ => {}
                }
            }
            println!("{name:12} {all:4} {what:9}: {} found ({moved} moved), {} could be checked: {right} right, {} WRONG {}", all - missing, right + wrong.len(), wrong.len(), wrong.join("; "));
        }
    }
}
