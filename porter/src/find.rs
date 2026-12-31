//! Finds the old game's functions in another version and reads the wanted values out of them.
use crate::image::Image;
use crate::port::{Kind, Port, Read, Table};
use crate::token::{align, function, grams, likeness, mark, steps, tokens, Step};
use iced_x86::{FlowControl, OpKind};
use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Mutex;

/// Which function of the new game an old one became.
pub struct Match {
    pub start: u32,
    pub likeness: f32,
    /// how much better it fits than the next best function
    pub lead: f32,
    pub map: Vec<Option<u32>>,
    pub steps: Vec<Step>,
}

#[derive(Clone, Debug)]
pub struct Value {
    pub value: u32,
    /// how many clues agreed, and how many said something else
    pub agree: u32,
    pub against: u32,
    pub weight: f32,
    /// worked out from its neighbours
    pub guessed: bool,
}

pub struct Found {
    pub values: Vec<Option<Value>>,
    /// Why a value is missing.
    pub reasons: Vec<&'static str>,
    pub matched: usize,
    /// where each old function is now
    pub places: Vec<Option<u32>>,
    pub tables: Vec<Option<(u32, usize)>>,
    /// The game's version as its program file has it: that is where the client looks.
    pub file_version: Option<[u32; 4]>,
}

struct Quick(Vec<u64>);
impl Quick {
    fn new() -> Self {
        Quick(vec![0; 1 << 18])
    }
    fn spot(g: u64) -> (usize, u64) {
        let h = g.wrapping_mul(0x9E37_79B9_7F4A_7C15) >> 40;
        ((h >> 6) as usize, 1 << (h & 63))
    }
    fn set(&mut self, g: u64) {
        let (i, b) = Self::spot(g);
        self.0[i] |= b;
    }
    fn has(&self, g: u64) -> bool {
        let (i, b) = Self::spot(g);
        self.0[i] & b != 0
    }
}

pub fn workers() -> usize {
    // One core is left for the game and the window.
    std::thread::available_parallelism().map_or(4, |n| n.get()).saturating_sub(1).clamp(1, 12)
}

/// Runs over every function of the game on several threads.
pub fn every_function<T: Send>(
    image: &Image,
    done: &(dyn Fn(f32) + Sync),
    start: impl Fn() -> T + Sync,
    each: impl Fn(&mut T, u32, &[Step]) + Sync,
) -> Vec<T> {
    const BLOCK: usize = 512;
    let next = AtomicUsize::new(0);
    let results = Mutex::new(Vec::new());
    let total = image.functions.len();
    std::thread::scope(|scope| {
        for _ in 0..workers() {
            scope.spawn(|| {
                let mut state = start();
                loop {
                    let from = next.fetch_add(BLOCK, Ordering::Relaxed);
                    if from >= total {
                        break;
                    }
                    for &(s, e) in &image.functions[from..(from + BLOCK).min(total)] {
                        each(&mut state, s, &steps(image, s, e));
                    }
                    done(from as f32 / total as f32);
                }
                results.lock().expect("no panics while held").push(state);
            });
        }
    });
    results.into_inner().expect("no panics while held")
}

/// Works out one thing per number, spread over the cores, in order.
fn on_all_cores<T: Send>(count: usize, done: &(dyn Fn(f32) + Sync), each: impl Fn(usize) -> T + Sync) -> Vec<T> {
    let next = AtomicUsize::new(0);
    let results = Mutex::new(Vec::with_capacity(count));
    std::thread::scope(|scope| {
        for _ in 0..workers() {
            scope.spawn(|| loop {
                let i = next.fetch_add(1, Ordering::Relaxed);
                if i >= count {
                    break;
                }
                let one = each(i);
                results.lock().expect("no panics while held").push((i, one));
                if i % 32 == 0 || count < 200 {
                    done(i as f32 / count as f32);
                }
            });
        }
    });
    let mut all = results.into_inner().expect("no panics while held");
    all.sort_by_key(|r| r.0);
    all.into_iter().map(|r| r.1).collect()
}

pub struct Scan {
    /// per shape: the best fitting functions, best first
    pub best: Vec<Vec<(f32, u32)>>,
    /// places in the read-only data that code points at: tables start there
    pub heads: Vec<u32>,
    /// for each of those, one instruction that points at it
    pub pointers: HashMap<u32, u32>,
    /// plain numbers from the wanted list that the code contains
    pub keys: HashSet<u32>,
    /// for those that are keys of the game's store: how many bytes one of what it keeps there takes, if the code shows it
    pub sizes: Vec<(u32, u32)>,
}

/// One pass over the whole game, looking for the rare instruction groups of every wanted function.
pub fn scan(image: &Image, shapes: &[Vec<u64>], keys: &HashSet<u32>, done: &(dyn Fn(f32) + Sync)) -> Scan {
    let mut index: HashMap<u64, Vec<u32>> = HashMap::new();
    let mut quick = Quick::new();
    for (i, rare) in shapes.iter().enumerate() {
        for &g in rare.iter().collect::<HashSet<_>>() {
            index.entry(g).or_default().push(i as u32);
            quick.set(g);
        }
    }
    let size: Vec<f32> = shapes.iter().map(|r| r.iter().collect::<HashSet<_>>().len().max(1) as f32).collect();
    struct State {
        best: Vec<Vec<(f32, u32)>>,
        heads: HashMap<u32, u32>,
        keys: HashSet<u32>,
        sizes: BTreeMap<(u32, u32), u32>,
        hits: Vec<u64>,
        count: HashMap<u32, u32>,
    }
    let states = every_function(
        image,
        done,
        || State { best: vec![Vec::new(); shapes.len()], heads: HashMap::new(), keys: HashSet::new(), sizes: BTreeMap::new(), hits: Vec::new(), count: HashMap::new() },
        |s, start, code| {
            // Things are stored in pages of 128: "look up this key", "its place & 127", "times the size".
            let (mut asked, mut left, mut place) = (0, 0u32, false);
            for step in code {
                let ins = &step.ins;
                if let Some(key) = (0..ins.op_count()).filter(|&o| ins.op_kind(o) == OpKind::Immediate32).map(|_| ins.immediate32()).find(|k| keys.contains(k)) {
                    (asked, left, place) = (key, 80, false);
                } else if left > 0 {
                    left -= 1;
                    let number = (ins.op_count() > 1).then(|| read(image, step, Read::Number, start)).flatten();
                    match ins.mnemonic() {
                        iced_x86::Mnemonic::And if number == Some(0x7F) => place = true,
                        iced_x86::Mnemonic::Imul if place && ins.op_count() == 3 => {
                            if let Some(n) = number {
                                *s.sizes.entry((asked, n)).or_default() += 1;
                            }
                            left = 0;
                        }
                        // a small one, worked out in another way
                        iced_x86::Mnemonic::Shl | iced_x86::Mnemonic::Lea if place => left = 0,
                        _ if place && ins.memory_index() != iced_x86::Register::None && ins.memory_index_scale() > 1 => left = 0,
                        _ => {}
                    }
                }
                if step.ins.mnemonic() == iced_x86::Mnemonic::Lea && step.ins.is_ip_rel_memory_operand() {
                    let at = step.rva(image);
                    let head = step.ins.ip_rel_memory_address().wrapping_sub(image.base) as u32;
                    s.heads.entry(head).and_modify(|a| *a = at.min(*a)).or_insert(at);
                }
                if step.ins.op_count() == 2 && step.ins.op1_kind() == OpKind::Immediate32 && keys.contains(&step.ins.immediate32()) {
                    s.keys.insert(step.ins.immediate32());
                }
            }
            s.hits.clear();
            s.hits.extend(grams(&tokens(code)).filter(|&g| quick.has(g)));
            s.hits.sort_unstable();
            s.hits.dedup();
            s.count.clear();
            for g in &s.hits {
                for &i in index.get(g).into_iter().flatten() {
                    *s.count.entry(i).or_default() += 1;
                }
            }
            for (&i, &n) in &s.count {
                let score = n as f32 / size[i as usize];
                if score >= 0.12 {
                    keep(&mut s.best[i as usize], (score, start));
                }
            }
        },
    );
    let mut best = vec![Vec::new(); shapes.len()];
    let mut pointers: HashMap<u32, u32> = HashMap::new();
    let mut present = HashSet::new();
    let mut seen: BTreeMap<u32, BTreeMap<u32, u32>> = BTreeMap::new();
    for s in states {
        present.extend(s.keys);
        s.sizes.into_iter().for_each(|((key, size), n)| *seen.entry(key).or_default().entry(size).or_default() += n);
        for (all, some) in best.iter_mut().zip(s.best) {
            for b in some {
                keep(all, b);
            }
        }
        for (head, at) in s.heads {
            pointers.entry(head).and_modify(|a| *a = at.min(*a)).or_insert(at);
        }
    }
    pointers.retain(|&h, _| h % 8 == 0 && image.pointer(h).is_some_and(|p| image.is_code(p)));
    let mut heads: Vec<u32> = pointers.keys().copied().collect();
    heads.sort_unstable();
    let sizes = seen.into_iter().filter_map(|(key, votes)| {
        let (&size, &n) = votes.iter().max_by_key(|v| v.1)?;
        (n >= 5 && n * 5 >= votes.values().sum::<u32>() * 3).then_some((key, size))
    }).collect();
    Scan { best, heads, pointers, keys: present, sizes }
}

fn keep(best: &mut Vec<(f32, u32)>, new: (f32, u32)) {
    // The address breaks ties, so the result does not depend on which thread was first.
    let at = best.partition_point(|b| (b.0, std::cmp::Reverse(b.1)) > (new.0, std::cmp::Reverse(new.1)));
    if at < 4 {
        best.insert(at, new);
        best.truncate(4);
    }
}

pub fn rare_grams(tokens: &[u16], rare: &[u16]) -> Vec<u64> {
    let all: Vec<u64> = grams(tokens).collect();
    rare.iter().filter_map(|&i| all.get(i as usize).copied()).collect()
}

fn compare(old: &[u16], image: &Image, start: u32) -> Match {
    let steps = function(image, start);
    let new = tokens(&steps);
    let map = align(old, &new);
    Match { start, likeness: likeness(&map, new.len()), lead: 1.0, map, steps }
}

/// For developers: what every clue of one value says, and how well its functions fit.
pub fn why(image: &Image, port: &Port, ids: &[&str]) {
    let old: Vec<Vec<u16>> = port.shapes.iter().map(|s| s.tokens.words()).collect();
    let rare: Vec<Vec<u64>> = port.shapes.iter().zip(&old).map(|(s, t)| rare_grams(t, &s.rare.words())).collect();
    let scan = scan(image, &rare, &HashSet::new(), &|_| {});
    for w in port.wants.iter().filter(|w| ids.contains(&w.id.as_str())) {
        println!("== {} {} {:#x} slot {:?} points {:?}", w.id, w.name, w.old, w.slot.map(|(t, n)| (&port.tables[t as usize].name, n)), w.points.map(|t| &port.tables[t as usize].name));
        for c in &w.clues {
            let i = c.shape as usize;
            println!("  clue {:?} add {} at step {} of {} steps, twin {:.2}", c.read, c.add, c.step, old[i].len(), port.shapes[i].twin);
            let mut fits: Vec<Match> = scan.best[i].iter().map(|&(_, f)| compare(&old[i], image, f)).collect();
            fits.sort_by(|a, b| b.likeness.total_cmp(&a.likeness));
            for m in fits.iter().take(3) {
                let step = if c.read == Read::Start { m.steps.first() } else { m.map[c.step as usize].map(|j| &m.steps[j as usize]) };
                let v = step.and_then(|s| read(image, s, c.read, m.start)).map(|v| v.wrapping_add_signed(c.add));
                println!("    {:#x} likeness {:.2} of {} steps, settled {:.2} -> {:x?}", m.start, m.likeness, m.steps.len(), settled(&m.map, c.step as usize), v);
            }
        }
    }
}

/// For developers: the functions around one place in a class table, and where they went.
pub fn why_slot(image: &Image, port: &Port, found: &Found, table: u32, slot: u32) {
    let (t, Some((head, _))) = (&port.tables[table as usize], found.tables[table as usize]) else { return println!("  no table") };
    let old: Vec<Vec<u16>> = port.shapes.iter().map(|s| s.tokens.words()).collect();
    let len = table_length(image, head, t.slots.len() + 48);
    let lined = line_up(image, &old, t, head, len, &mut HashMap::new());
    println!("  table {} of {} at {head:#x}, {len} long; score {:.1}", t.name, t.slots.len(), lined.score);
    for i in slot.saturating_sub(7)..(slot + 8).min(t.slots.len() as u32) {
        let o = &old[t.slots[i as usize] as usize];
        let near: Vec<String> = (i.saturating_sub(1)..(i + 6).min(len as u32)).filter_map(|j| {
            let l = compare(o, image, image.pointer(head + 8 * j)?);
            (l.likeness >= 0.35).then(|| format!("{j}:{:.2}/{}", l.likeness, l.steps.len()))
        }).collect();
        println!("  {} {i} ({} steps, {:x}) -> {:?} odd {}   {}", if i == slot { ">" } else { " " }, o.len(), t.marks[i as usize], lined.slots[i as usize], lined.odd[i as usize], near.join(" "));
    }
}

/// Which offset of an object became which: (old, new, how many functions say so), from every function of its class that is
/// still recognisable. Fields keep their order, so what does not fit in between the others is left out.
fn moved_fields(image: &Image, old: &[Vec<u16>], table: &Table, lined: &Lined) -> Vec<(u32, u32, u32)> {
    let mut votes: BTreeMap<(u32, u32), u32> = BTreeMap::new();
    let mut seen = HashSet::new();
    for (slot, fields) in table.fields.iter().enumerate().filter(|f| !f.1.is_empty()) {
        let Some((new, true)) = lined.slots[slot] else { continue };
        let Some(f) = image.pointer(lined.head + 8 * new).filter(|&f| seen.insert((table.slots[slot], f))) else { continue };
        let m = compare(&old[table.slots[slot] as usize], image, f);
        if m.likeness < 0.5 {
            continue;
        }
        let now: HashMap<usize, u32> = crate::make::own_fields(&m.steps).into_iter().collect();
        for &(step, was) in fields {
            let is = m.map.get(step as usize).copied().flatten().and_then(|j| now.get(&(j as usize)));
            if let Some(&is) = is {
                *votes.entry((was, is)).or_default() += 1;
            }
        }
    }
    // the heaviest chain that rises on both sides
    let all: Vec<(u32, u32, u32)> = votes.into_iter().map(|((a, b), n)| (a, b, n)).collect();
    let mut best: Vec<(u32, Option<usize>)> = Vec::with_capacity(all.len());
    for (i, x) in all.iter().enumerate() {
        let before = (0..i).filter(|&k| all[k].0 < x.0 && all[k].1 < x.1).max_by_key(|&k| (best[k].0, k));
        best.push((x.2 + before.map_or(0, |k| best[k].0), before));
    }
    let mut chain = Vec::new();
    let mut at = (0..all.len()).max_by_key(|&k| best[k].0);
    while let Some(k) = at {
        chain.push(all[k]);
        at = best[k].1;
    }
    chain.reverse();
    chain
}

/// Where a field is now, judged by the rest of its object: (offset, seen itself).
fn by_object(moves: &[(u32, u32, u32)], old: u32) -> Option<(u32, bool)> {
    if moves.len() < 8 {
        return None;
    }
    let i = moves.partition_point(|m| m.0 < old);
    let shift = |m: &(u32, u32, u32)| m.1 as i64 - m.0 as i64;
    // One function alone may be mistaken: then what is around it has to agree.
    let around = (i >= 2).then(|| shift(&moves[i - 1]) == shift(&moves[i - 2])).unwrap_or(false).then(|| shift(&moves[i - 1]));
    match moves.get(i) {
        Some(m) if m.0 == old => {
            let next = moves.get(i + 1).map(shift);
            (m.2 >= 2 || around == Some(shift(m)) || next == Some(shift(m))).then_some((m.1, true))
        }
        Some(m) if i > 0 && shift(m) == shift(&moves[i - 1]) => Some(((old as i64 + shift(m)) as u32, false)),
        _ => None,
    }
}

/// How much a match counts. A near copy elsewhere in the game makes it worth less. A long function that nothing else comes
/// close to is the right one, even when a good part of it was changed.
fn worth(m: &Match, old: usize) -> f32 {
    let clear = old >= 120 && m.steps.len() >= 120 && m.likeness >= 0.6 && m.lead >= 0.35;
    if clear { m.likeness.max(0.85) } else { m.likeness * (0.6 + 2.0 * m.lead).min(1.0) }
}

/// Is this instruction surrounded by others that also match? Then it is the same one.
fn settled(map: &[Option<u32>], step: usize) -> f32 {
    let Some(here) = map.get(step).copied().flatten() else { return 0.0 };
    let (mut same, mut looked) = (0.0, 0.0);
    for d in [-3i64, -2, -1, 1, 2, 3] {
        let i = step as i64 + d;
        if i < 0 || i as usize >= map.len() {
            continue;
        }
        looked += 1.0;
        if map[i as usize] == u32::try_from(here as i64 + d).ok() {
            same += 1.0;
        }
    }
    if looked == 0.0 { 1.0 } else { same / looked }
}

pub fn read(image: &Image, step: &Step, how: Read, start: u32) -> Option<u32> {
    let ins = &step.ins;
    match how {
        Read::Start => Some(start),
        Read::Here => Some(step.rva(image)),
        Read::Call => (ins.flow_control() == FlowControl::Call || ins.flow_control() == FlowControl::UnconditionalBranch)
            .then(|| ins.near_branch_target())
            .and_then(|t| u32::try_from(t.checked_sub(image.base)?).ok())
            .filter(|&t| image.is_code(t)),
        Read::Offset => (0..ins.op_count()).any(|i| ins.op_kind(i) == OpKind::Memory).then(|| {
            if ins.is_ip_rel_memory_operand() {
                ins.ip_rel_memory_address().wrapping_sub(image.base) as u32
            } else {
                ins.memory_displacement32()
            }
        }),
        Read::Number => (0..ins.op_count()).rev().find_map(|i| {
            matches!(
                ins.op_kind(i),
                OpKind::Immediate8 | OpKind::Immediate16 | OpKind::Immediate32 | OpKind::Immediate64 | OpKind::Immediate8to16
                    | OpKind::Immediate8to32 | OpKind::Immediate8to64 | OpKind::Immediate32to64
            )
            .then(|| ins.immediate(i) as u32)
        }),
    }
}

/// A class table in the new game, lined up with the old one: new number for each old number.
struct Lined {
    score: f32,
    head: u32,
    new_len: usize,
    slots: Vec<Option<(u32, bool)>>,
    odd: Vec<bool>, // seems to have moved while nothing around it did
    order: Vec<Option<u32>>, // for those that match nothing: where they are by the order of the table
}

/// Tables can follow each other without a gap, so this may run into the next one. That does no harm: order decides.
pub fn table_length(image: &Image, head: u32, most: usize) -> usize {
    (0..most as u32).take_while(|i| image.pointer(head + 8 * i).is_some_and(|p| image.is_code(p))).count()
}

fn line_up(image: &Image, old: &[Vec<u16>], class: &Table, head: u32, len: usize, cache: &mut HashMap<u32, (Vec<u16>, u32)>) -> Lined {
    let table = &class.slots;
    const FIRST: usize = 80;
    let new: Vec<(Vec<u16>, u32)> = (0..len as u32)
        .map(|i| {
            let f = image.pointer(head + 8 * i).unwrap_or(0);
            cache
                .entry(f)
                .or_insert_with(|| {
                    let steps = function(image, f);
                    (tokens(&steps).into_iter().take(FIRST).collect(), mark(&steps))
                })
                .clone()
        })
        .collect();
    let short = |t: &[u16]| t[..t.len().min(FIRST)].to_vec();
    // Fields move too, many by the same amount: which amounts turn up again and again between functions that match?
    let mut amounts: BTreeMap<i64, u32> = BTreeMap::new();
    for i in 0..table.len() {
        let near: BTreeSet<i64> = (i.saturating_sub(4)..(i + 5).min(len))
            .filter(|&j| class.marks[i] != 0 && new[j].1 != 0 && old[table[i] as usize] == new[j].0)
            .map(|j| new[j].1 as i64 - class.marks[i] as i64)
            .collect();
        near.into_iter().for_each(|d| *amounts.entry(d).or_default() += 1);
    }
    let mut amounts: Vec<(u32, i64)> = amounts.into_iter().filter(|a| a.0.abs() <= 0x200 && a.1 >= 4).map(|a| (a.1, a.0)).collect();
    amounts.sort_unstable_by(|a, b| b.cmp(a));
    amounts.truncate(3);
    let same_field = |was: u32, now: u32| was != 0 && now != 0 && (was == now || amounts.iter().any(|a| a.1 == now as i64 - was as i64));
    let score = |i: usize, j: usize| -> f32 {
        let a = short(&old[table[i] as usize]);
        let b = &new[j].0;
        if a == *b {
            let field = if same_field(class.marks[i], new[j].1) { 0.3 } else { 0.0 };
            return 1.0 + (a.len().min(24) as f32) / 24.0 + field; // long ones say more
        }
        let l = likeness(&align(&a, b), b.len());
        if l < 0.45 { -0.4 } else { l * (a.len().min(24) as f32) / 24.0 }
    };
    let (n, m) = (table.len(), len);
    const REACH: i64 = 40;
    const SKIP: f32 = 0.06;
    let w = m + 1;
    let mut best = vec![0f32; (n + 1) * w];
    for i in 0..n {
        best[i * w + m] = (i as f32 - n as f32) * SKIP; // old ones that are gone from the end
    }
    let mut pair = vec![f32::MIN; n * m.max(1)];
    for i in (0..n).rev() {
        for j in (0..m).rev() {
            // Leaving one out costs a little, so that tables stored one after the other are not mixed up.
            let mut b = best[(i + 1) * w + j].max(best[i * w + j + 1]) - SKIP;
            if (i as i64 - j as i64).abs() <= REACH {
                let s = score(i, j);
                pair[i * m + j] = s;
                b = b.max(best[(i + 1) * w + j + 1] + s);
            }
            best[i * w + j] = b;
        }
    }
    let score = best[0];
    let mut slots: Vec<Option<(u32, bool)>> = vec![None; n];
    let mut plain = vec![false; n]; // matches something that says who it is
    let (mut i, mut j) = (0, 0);
    while i < n && j < m {
        let here = best[i * w + j];
        let s = pair[i * m + j];
        if s > 0.0 && (best[(i + 1) * w + j + 1] + s - here).abs() < 1e-4 {
            slots[i] = Some((j as u32, false));
            // Clear when it is long enough, or when it is the only one hereabouts that uses this field, before and after.
            let (a, b) = (i.saturating_sub(12)..(i + 13).min(n), j.saturating_sub(12)..(j + 13).min(m));
            let own_field = class.marks[i] != 0
                && old[table[i] as usize] == new[j].0
                && class.marks[a].iter().filter(|&&m| m == class.marks[i]).count() == 1
                && same_field(class.marks[i], new[j].1)
                && new[b].iter().filter(|x| same_field(class.marks[i], x.1)).count() == 1;
            plain[i] = s >= 0.6 && old[table[i] as usize].len() >= 7 || own_field;
            i += 1;
            j += 1;
        } else if best[(i + 1) * w + j] >= best[i * w + j + 1] {
            i += 1;
        } else {
            j += 1;
        }
    }
    // Small functions look alike. One is certain when the clear ones on both sides moved by the same amount.
    let shift = |i: usize| slots[i].map(|(j, _)| j as i64 - i as i64);
    let sure: Vec<bool> = (0..n)
        .map(|i| {
            if slots[i].is_none() || plain[i] {
                return slots[i].is_some();
            }
            let before = (0..i).rev().find(|&k| plain[k]).and_then(shift);
            let after = (i + 1..n).find(|&k| plain[k]).and_then(shift);
            let edge = if i == 0 || before.is_none() { Some(0) } else { before };
            edge == shift(i) && (after.is_none() || after == shift(i))
        })
        .collect();
    for (s, sure) in slots.iter_mut().zip(sure) {
        if let Some(s) = s {
            s.1 = sure;
        }
    }
    // Two neighbours can seem to have changed places, when the compiler put a small function into another one or took it out.
    // If everything around has moved by one amount and a single slot by another, that slot cannot be trusted.
    let near = |slots: &[Option<(u32, bool)>], k: &mut dyn Iterator<Item = usize>| -> Vec<i64> {
        k.filter_map(|k| slots[k].filter(|s| s.1).map(|s| s.0 as i64 - k as i64)).take(3).collect()
    };
    let odd: Vec<bool> = (0..n)
        .map(|i| {
            let Some((j, _)) = slots[i] else { return false };
            let (before, after) = (near(&slots, &mut (0..i).rev()), near(&slots, &mut (i + 1..n)));
            let around = before.first().filter(|&&d| before.len() == 3 && after.len() == 3 && before.iter().chain(&after).all(|&x| x == d));
            around.is_some_and(|&d| d != j as i64 - i as i64)
        })
        .collect();
    for (s, _) in slots.iter_mut().zip(&odd).filter(|x| *x.1) {
        *s = None;
    }
    // What was written anew matches nothing. When the table around it did not change, it is still in its old place;
    // something of it, or of what is right next to it, has to be recognisable.
    let mut order: Vec<Option<u32>> = vec![None; n];
    for i in (0..n).filter(|&i| slots[i].is_none()) {
        let (before, after) = (near(&slots, &mut (0..i).rev()), near(&slots, &mut (i + 1..n)));
        let Some(&d) = before.first() else { continue };
        let same = before.len() == 3 && after.len() == 3 && before.iter().chain(&after).all(|&x| x == d);
        let j = i as i64 + d;
        if !same || j < 0 || j >= m as i64 || slots.iter().flatten().any(|s| s.0 as i64 == j) {
            continue;
        }
        let beside = |k: usize| k < n && slots[k].is_some_and(|s| s.1);
        let l = likeness(&align(&short(&old[table[i] as usize]), &new[j as usize].0), new[j as usize].0.len());
        if l >= 0.3 || i > 0 && beside(i - 1) && beside(i + 1) {
            order[i] = Some(j as u32);
        }
    }
    Lined { score, head, new_len: m, slots, odd, order }
}

pub fn find(image: &Image, port: &Port, done: &(dyn Fn(f32) + Sync)) -> Found {
    let old: Vec<Vec<u16>> = port.shapes.iter().map(|s| s.tokens.words()).collect();
    let rare: Vec<Vec<u64>> = port.shapes.iter().zip(&old).map(|(s, t)| rare_grams(t, &s.rare.words())).collect();
    let keys = port.wants.iter().filter(|w| w.kind == Kind::Key).map(|w| w.old).collect();
    let scan = scan(image, &rare, &keys, &|p| done(p * 0.5));

    let mut matches: Vec<Option<Match>> = on_all_cores(old.len(), &|p| done(0.5 + p * 0.12), |i| {
        let (tokens, best, shape) = (&old[i], &scan.best[i], &port.shapes[i]);
        let mut fits: Vec<Match> = best.iter().map(|&(_, f)| compare(tokens, image, f)).collect();
        fits.sort_by(|a, b| b.likeness.total_cmp(&a.likeness).then(a.start.cmp(&b.start)));
        let second = fits.get(1).map_or(0.0, |m| m.likeness);
        fits.into_iter().next().and_then(|mut m| {
            m.lead = m.likeness - second;
            // If the real one changed a lot, its lookalike fits better than it does. It cannot fit better than it did before.
            (m.likeness >= 0.5 && m.lead >= 0.08 && m.likeness > shape.twin + 0.04).then_some(m)
        })
    });
    done(0.62);

    // ---- class tables: found through the functions already matched, then used to match the small ones
    let known: HashSet<u32> = matches.iter().flatten().map(|m| m.start).collect();
    let mut places: HashMap<u32, Vec<u32>> = HashMap::new();
    for s in image.sections.iter().filter(|s| s.name == ".rdata") {
        for (i, c) in image.read_up_to(s.rva, s.raw_size as usize).chunks_exact(8).enumerate() {
            let p = u64::from_le_bytes(c.try_into().expect("8 bytes")).wrapping_sub(image.base);
            if p < u32::MAX as u64 && known.contains(&(p as u32)) {
                places.entry(p as u32).or_default().push(s.rva + 8 * i as u32);
            }
        }
    }
    let lined: Vec<Option<Lined>> = on_all_cores(port.tables.len(), &|p| done(0.62 + p * 0.33), |i| {
        let table = &port.tables[i];
        let mut cache = HashMap::new();
        let mut votes: BTreeMap<u32, f32> = BTreeMap::new();
        let mut asked = 0;
        for (slot, &shape) in table.slots.iter().enumerate() {
            let Some(m) = &matches[shape as usize] else { continue };
            asked += 1;
            for &at in places.get(&m.start).into_iter().flatten() {
                let Some(&head) = scan.heads.get(scan.heads.partition_point(|&h| h <= at).wrapping_sub(1)) else { continue };
                let moved = ((at - head) / 8) as i64 - slot as i64;
                if moved.abs() <= 40 {
                    *votes.entry(head).or_default() += 1.0 - moved.abs() as f32 * 0.002;
                }
            }
        }
        let mut pointed = HashSet::new(); // heads that the code which used the old table points at
        for clue in &table.clues {
            let Some(m) = &matches[clue.shape as usize] else { continue };
            let trust = settled(&m.map, clue.step as usize);
            let at = m.map[clue.step as usize].and_then(|j| read(image, &m.steps[j as usize], Read::Offset, m.start));
            if let Some(head) = at.filter(|h| trust >= 0.5 && image.pointer(*h).is_some_and(|p| image.is_code(p))) {
                *votes.entry(head).or_default() += 4.0 * trust * m.likeness;
                pointed.insert(head);
            }
        }
        // Classes built from the same parent look alike: compare the best few in full.
        let most = votes.values().copied().fold(0.0, f32::max);
        let mut top: Vec<(f32, u32)> = votes.iter().filter(|v| *v.1 >= 2.0 && *v.1 >= asked as f32 * 0.25 && *v.1 >= most * 0.6).map(|(&h, &v)| (v, h)).collect();
        top.sort_by(|a, b| b.0.total_cmp(&a.0).then(a.1.cmp(&b.1)));
        top.into_iter()
                .take(6)
                .map(|(v, head)| (v, line_up(image, &old, table, head, table_length(image, head, table.slots.len() + 48), &mut cache)))
                .max_by(|a, b| (a.1.score + a.0 * 0.5).total_cmp(&(b.1.score + b.0 * 0.5)).then(b.1.head.cmp(&a.1.head)))
                .map(|(_, mut l)| {
                    // A tiny table has nothing clear in it. If the right code points at it and nothing moved, it is the same.
                    if pointed.contains(&l.head) && table.slots.len() <= 12 {
                        for (i, s) in l.slots.iter_mut().enumerate() {
                            if let Some((j, sure)) = s {
                                *sure |= *j as usize == i;
                            }
                        }
                    }
                    l
                })
    });
    for (table, lined) in port.tables.iter().zip(&lined) {
        let Some(lined) = lined else { continue };
        for (slot, &shape) in table.slots.iter().enumerate() {
            let Some((new, true)) = lined.slots[slot] else { continue };
            let Some(f) = image.pointer(lined.head + 8 * new) else { continue };
            let have = &matches[shape as usize];
            if have.as_ref().is_some_and(|m| m.start == f) {
                continue;
            }
            let m = compare(&old[shape as usize], image, f);
            if m.likeness >= 0.6 && have.as_ref().is_none_or(|h| h.likeness < m.likeness) {
                matches[shape as usize] = Some(m);
            }
        }
    }
    let moves: Vec<Vec<(u32, u32, u32)>> = on_all_cores(port.tables.len(), &|_| {}, |t| match &lined[t] {
        Some(lined) => moved_fields(image, &old, &port.tables[t], lined),
        None => Vec::new(),
    });
    done(0.95);

    // ---- let every clue vote
    let mut values: Vec<Option<Value>> = Vec::new();
    let mut reasons = Vec::new();
    for want in &port.wants {
        if want.kind == Kind::Key {
            let here = scan.keys.contains(&want.old);
            let size = |list: &[(u32, u32)]| list.iter().find(|s| s.0 == want.old).map(|s| s.1);
            let moves = port.wants.iter().any(|w| w.size_of == Some(want.old)); // the client knows how to go along with it
            let grown = !moves && size(&port.sizes).is_some_and(|old| size(&scan.sizes).is_some_and(|new| new != old));
            values.push((here && !grown).then_some(Value { value: want.old, agree: 1, against: 0, weight: 1.0, guessed: false }));
            reasons.push(if grown { "it has another size now" } else if here { "" } else { "the game no longer has it" });
            continue;
        }
        if let Some(key) = want.size_of {
            let size = scan.sizes.iter().find(|s| s.0 == key).map(|s| s.1);
            values.push(size.map(|value| Value { value, agree: 1, against: 0, weight: 1.0, guessed: false }));
            reasons.push(if size.is_some() { "" } else { "its code was not found" });
            continue;
        }
        if want.clues.is_empty() && want.slot.is_none() && want.with.is_none() {
            // Code always moves, so an address without a clue is lost.
            if want.kind == Kind::Address {
                values.push(None);
                reasons.push("its code was not found");
                continue;
            }
            // Nothing in the game shows where it is. It stays as it was, and is counted as unchecked.
            values.push(Some(Value { value: want.old, agree: 0, against: 0, weight: 0.0, guessed: true }));
            reasons.push("");
            continue;
        }
        let mut votes: BTreeMap<u32, (f32, u32)> = BTreeMap::new();
        if let Some((table, slot)) = want.slot {
            if let Some(Some((new, sure))) = lined[table as usize].as_ref().map(|l| l.slots[slot as usize]) {
                let head = lined[table as usize].as_ref().map_or(0, |l| l.head);
                let value = if want.kind == Kind::Address { image.pointer(head + 8 * new) } else { Some(8 * new) };
                // For an address, the function that is there now has to be the same one. Its class may have been mistaken
                // for a relative, so when it has identical twins this is not enough by itself.
                let trust = match (want.kind, value) {
                    (Kind::Address, Some(f)) => {
                        let own = want.clues.iter().find(|c| c.read == Read::Start).map(|c| c.shape as usize);
                        let alike = own.map_or(0.0, |s| compare(&old[s], image, f).likeness);
                        let twin = own.map_or(1.0, |s| port.shapes[s].twin);
                        if alike < 0.8 { 0.0 } else if twin > 0.96 { 0.55 } else { alike }
                    }
                    _ => 1.0,
                };
                if let Some(value) = value.filter(|_| trust > 0.0) {
                    let v = votes.entry(value).or_default();
                    v.0 += trust * if sure { 1.0 } else { 0.3 };
                    v.1 += 1;
                }
            }
        }
        let by_order = want.slot.filter(|_| want.kind == Kind::Virtual).and_then(|(t, s)| lined[t as usize].as_ref()?.order[s as usize]);
        if let Some(own) = want.clues.iter().find(|c| matches!(c.read, Read::Start | Read::Here)).filter(|_| !want.near.is_empty()) {
            // Look between the neighbours for the function that is the same as the old one.
            // Neighbours on both sides have to agree.
            let mut spots: BTreeMap<u32, (u32, u32)> = BTreeMap::new();
            for &(shape, away) in &want.near {
                let Some(i) = matches[shape as usize].as_ref().and_then(|m| image.functions.binary_search_by_key(&m.start, |f| f.0).ok()) else { continue };
                if let Some(f) = usize::try_from(i as i64 - away as i64).ok().and_then(|k| image.functions.get(k)) {
                    let s = spots.entry(f.0).or_default();
                    *(if away < 0 { &mut s.0 } else { &mut s.1 }) += 1;
                }
            }
            let all: u32 = spots.values().map(|s| s.0 + s.1).sum();
            if let Some((&f, &(before, after))) = spots.iter().max_by_key(|s| s.1 .0 + s.1 .1) {
                let n = before + after;
                let m = compare(&old[own.shape as usize], image, f);
                let step = if own.read == Read::Start { m.steps.first() } else { m.map[own.step as usize].map(|j| &m.steps[j as usize]) };
                if let (true, Some(value)) = (before > 0 && after > 0 && n >= 3 && n * 4 >= all * 3 && m.likeness >= 0.85, step.and_then(|s| read(image, s, own.read, f))) {
                    let v = votes.entry(value).or_default();
                    v.0 += 0.9;
                    v.1 += n;
                }
            }
        }
        for clue in &want.clues {
            let Some(m) = &matches[clue.shape as usize] else { continue };
            let trust = if clue.read == Read::Start { 1.0 } else { settled(&m.map, clue.step as usize) };
            if trust < 0.5 {
                continue;
            }
            let step = if clue.read == Read::Start { m.steps.first() } else { m.map[clue.step as usize].map(|j| &m.steps[j as usize]) };
            let Some(value) = step.and_then(|s| read(image, s, clue.read, m.start)) else { continue };
            // A function that only hands the value out, found by its place in the class table: nothing to misread.
            let hands_out = clue.read == Read::Offset && old[clue.shape as usize].len() <= 3 && m.likeness == 1.0;
            let v = votes.entry(value.wrapping_add_signed(clue.add)).or_default();
            v.0 += if hands_out { 1.5 } else { 0.0 };
            v.0 += trust * worth(m, old[clue.shape as usize].len());
            v.1 += 1;
        }
        if let Some(at) = want.points.filter(|_| votes.is_empty()).and_then(|t| lined[t as usize].as_ref()).and_then(|l| scan.pointers.get(&l.head)) {
            votes.insert(*at, (0.9, 1));
        }
        // The object's own code knows best. Other clues can come from another class that happens to use the same numbers.
        let table = (want.kind == Kind::Field).then(|| port.tables.iter().position(|t| want.group.strip_suffix(".f") == Some(&t.name))).flatten();
        if let Some((value, seen)) = table.and_then(|t| by_object(&moves[t], want.old)) {
            values.push(Some(Value { value, agree: votes.get(&value).map_or(0, |v| v.1) + seen as u32, against: votes.iter().filter(|v| *v.0 != value).map(|v| v.1 .1).sum(), weight: if seen { 2.0 } else { 0.8 }, guessed: !seen }));
            reasons.push("");
            continue;
        }
        if let Some(m) = table.map(|t| &moves[t]).filter(|m| m.len() >= 8) {
            // at least it has to lie between the ones before and after it
            let i = m.partition_point(|x| x.0 < want.old);
            let (from, to) = (i.checked_sub(1).map_or(0, |k| m[k].1), m[i..].iter().find(|x| x.0 > want.old).map_or(u32::MAX, |x| x.1));
            votes.retain(|&v, _| v > from && v < to);
        }
        if let Some(j) = by_order.filter(|_| votes.is_empty()) {
            values.push(Some(Value { value: 8 * j, agree: 1, against: 0, weight: 0.7, guessed: true }));
            reasons.push("");
            continue;
        }
        let all: f32 = votes.values().map(|v| v.0).sum();
        let count: u32 = votes.values().map(|v| v.1).sum();
        let best = votes.iter().max_by(|a, b| a.1 .0.total_cmp(&b.1 .0)).map(|(v, n)| (*v, *n));
        let (value, reason) = match best {
            None => (None, "its code was not found"),
            Some((_, (w, _))) if w < 0.68 => (None, "the match was too weak"),
            Some((_, (w, _))) if w < 2.0 * (all - w) => (None, "the clues disagreed"),
            Some((v, (w, n))) => (Some(Value { value: v, agree: n, against: count - n, weight: w, guessed: false }), ""),
        };
        values.push(value);
        reasons.push(reason);
    }

    crate::known::fill(image, port, &mut values, &mut reasons);

    // ---- code the client overwrites must be laid out the same
    for (i, want) in port.wants.iter().enumerate().filter(|(_, w)| w.span > 0) {
        let same = values[i].as_ref().is_some_and(|v| {
            let Some((_, end)) = image.function_at(v.value) else { return false };
            let new = steps(image, v.value, end.min(v.value + want.span + 16));
            want.clues.iter().filter(|c| c.read == Read::Here).any(|c| {
                let old = &old[c.shape as usize][c.step as usize..];
                let mut at = 0;
                for (o, s) in old.iter().zip(&new) {
                    if at >= want.span {
                        break;
                    }
                    if *o != s.token {
                        return false;
                    }
                    at += s.ins.len() as u32;
                }
                at == want.span
            })
        });
        let same = same && (want.bytes.0.is_empty() || values[i].as_ref().is_some_and(|v| image.read(v.value, want.bytes.0.len()).is_some_and(|b| b == want.bytes.0)));
        if values[i].is_some() && !same {
            values[i] = None;
            reasons[i] = "the code there is laid out differently";
        }
    }

    // ---- fields of one object keep their order; a missing one between two that moved together moved with them
    let mut groups: BTreeMap<&str, Vec<usize>> = BTreeMap::new();
    for (i, w) in port.wants.iter().enumerate().filter(|(_, w)| matches!(w.kind, Kind::Field | Kind::Virtual) && !w.group.is_empty()) {
        groups.entry(&w.group).or_default().push(i);
        let _ = i;
    }
    for list in groups.values_mut() {
        list.sort_by_key(|&i| port.wants[i].old);
        loop {
            let have: Vec<usize> = list.iter().copied().filter(|&i| values[i].is_some()).collect();
            let v = |i: usize| values[i].as_ref().expect("filtered");
            let Some(bad) = have.windows(2).find(|p| v(p[0]).value >= v(p[1]).value && port.wants[p[0]].old != port.wants[p[1]].old) else { break };
            let drop = if v(bad[0]).weight < v(bad[1]).weight { bad[0] } else { bad[1] };
            values[drop] = None;
            reasons[drop] = "it is out of order";
        }
        for &i in list.iter() {
            // part of a bigger value inside the same object
            if let (None, Some(with)) = (&values[i], port.wants[i].with) {
                if let Some(v) = &values[with as usize] {
                    let value = port.wants[i].old.wrapping_add(v.value.wrapping_sub(port.wants[with as usize].old));
                    values[i] = Some(Value { value, agree: 0, against: 0, weight: 0.6, guessed: true });
                    reasons[i] = "";
                }
            }
        }
        for k in 0..list.len() {
            let i = list[k];
            let odd = |(t, s): (u32, u32)| lined[t as usize].as_ref().is_some_and(|l| l.odd[s as usize]);
            if values[i].is_some() || port.wants[i].kind == Kind::Virtual && port.wants[i].slot.is_none_or(odd) {
                continue;
            }
            let shift = |j: &usize| values[*j].as_ref().filter(|v| !v.guessed).map(|v| v.value as i64 - port.wants[*j].old as i64);
            let before = list[..k].iter().rev().find_map(shift);
            let after = list[k + 1..].iter().find_map(shift);
            if let (Some(a), Some(b)) = (before, after) {
                if a == b {
                    let value = (port.wants[i].old as i64 + a) as u32;
                    values[i] = Some(Value { value, agree: 0, against: 0, weight: 0.5, guessed: true });
                    reasons[i] = "";
                }
            }
        }
    }
    for (i, want) in port.wants.iter().enumerate() {
        if let Some(n) = want.needs.filter(|&n| values[n as usize].is_none()) {
            values[i] = None;
            reasons[i] = reasons[n as usize];
        }
    }
    done(1.0);
    Found {
        values,
        reasons,
        file_version: image.file_version(),
        matched: matches.iter().flatten().count(),
        places: matches.iter().map(|m| m.as_ref().map(|m| m.start)).collect(),
        tables: lined.iter().map(|l| l.as_ref().map(|l| (l.head, l.new_len))).collect(),
    }
}

#[cfg(test)]
mod tests {
    use super::by_object;

    #[test]
    fn a_field_moves_with_its_object() {
        let m: Vec<(u32, u32, u32)> = [(8, 8, 3), (0x10, 0x10, 1), (0x20, 0x20, 1), (0x200, 0x200, 1), (0x230, 0x238, 3), (0x300, 0x308, 1), (0x6C0, 0x6C8, 1), (0x6F0, 0x6F8, 1), (0x700, 0x9000, 1), (0x760, 0x9788, 4)].into();
        assert_eq!(by_object(&m, 0x278), Some((0x280, false)), "between two that moved by 8");
        assert_eq!(by_object(&m, 0x6C8), Some((0x6D0, false)));
        assert_eq!(by_object(&m, 0x6C0), Some((0x6C8, true)));
        assert_eq!(by_object(&m, 0x210), None, "something was added right here: before or after it?");
        assert_eq!(by_object(&m, 0x700), None, "one function against everything around it");
        assert_eq!(by_object(&m, 0x760), Some((0x9788, true)));
        assert_eq!(by_object(&m[..5], 0x10), None, "too little to go by");
    }
}
