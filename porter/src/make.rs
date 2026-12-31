//! Makes the clue file, on the version of the game the client was built for.
use crate::find::{every_function, rare_grams, read, scan, table_length};
use crate::image::Image;
use crate::port::*;
use crate::token::{align, function, grams, likeness, mark, tokens, Step};
use iced_x86::{FlowControl, InstructionInfoFactory, Mnemonic, OpAccess, OpKind, Register};
use serde::Deserialize;
use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet};

#[derive(Deserialize)]
pub struct Spec {
    pub game: String,
    pub tables: Vec<SpecTable>,
    pub wants: Vec<SpecWant>,
    pub sites: Vec<SpecSite>,
    pub modules: Vec<Module>,
    pub version: VersionPlaces,
}
#[derive(Deserialize)]
pub struct SpecTable {
    pub name: String,
    pub rva: u32,
    pub count: u32,
}
#[derive(Deserialize, Default)]
pub struct SpecWant {
    pub id: String,
    pub name: String,
    pub kind: Kind,
    pub old: u32,
    #[serde(default)]
    pub group: String,
    /// class whose functions use it through `this`, or whose table it is a number in
    #[serde(default)]
    pub table: String,
    /// addresses of (or close to) instructions that contain it
    #[serde(default)]
    pub evidence: Vec<u32>,
    /// Not a class with a table: found where a pointer read from this offset is used.
    #[serde(default)]
    pub through: Vec<u32>,
    /// ... or where what it points at is used with one of these offsets.
    #[serde(default)]
    pub into: Vec<u32>,
    /// ... or where the same object is used with one of these offsets too.
    #[serde(default)]
    pub beside: Vec<u32>,
    /// Its distance from this other value never changes.
    #[serde(default)]
    pub with: Option<String>,
    #[serde(default)]
    pub needs: Option<String>,
    #[serde(default)]
    pub core: bool,
    #[serde(default)]
    pub modules: Vec<String>,
    #[serde(default)]
    pub span: u32,
    #[serde(default)]
    pub bytes: Packed,
    #[serde(default)]
    pub size_of: Option<u32>,
}
#[derive(Deserialize)]
pub struct SpecSite {
    pub at: u32,
    pub width: u8,
    pub want: String,
    #[serde(default)]
    pub add: i32,
    #[serde(default)]
    pub without: Option<(u32, Packed)>,
}

const SAVED: [Register; 7] =
    [Register::RBX, Register::RSI, Register::RDI, Register::R12, Register::R13, Register::R14, Register::R15];

/// Every place a virtual function reads or writes its own object: (instruction number, offset).
pub fn own_fields(steps: &[Step]) -> Vec<(usize, u32)> {
    let mut held: HashSet<Register> = HashSet::from([Register::RCX]);
    let mut factory = InstructionInfoFactory::new();
    let mut out = Vec::new();
    for (i, step) in steps.iter().enumerate() {
        let ins = &step.ins;
        let memory = (0..ins.op_count()).any(|o| ins.op_kind(o) == OpKind::Memory);
        if memory && held.contains(&ins.memory_base()) && ins.memory_index() == Register::None && !ins.has_segment_prefix() {
            out.push((i, ins.memory_displacement32()));
        }
        let copied = ins.mnemonic() == Mnemonic::Mov
            && ins.op1_kind() == OpKind::Register
            && ins.op0_kind() == OpKind::Register
            && held.contains(&ins.op1_register());
        match ins.flow_control() {
            FlowControl::Call | FlowControl::IndirectCall | FlowControl::UnconditionalBranch | FlowControl::Return
            | FlowControl::IndirectBranch => held.retain(|r| SAVED.contains(r)),
            _ => {}
        }
        for used in factory.info(ins).used_registers() {
            if matches!(used.access(), OpAccess::Write | OpAccess::ReadWrite | OpAccess::CondWrite | OpAccess::ReadCondWrite) {
                held.remove(&used.register().full_register());
            }
        }
        if copied {
            held.insert(ins.op0_register());
        }
    }
    out
}

/// Uses of an object that is not `this`: reached through a known pointer, or recognised by its other fields.
fn chained_uses(steps: &[Step], wants: &[(usize, &SpecWant)]) -> Vec<(usize, usize)> {
    let mut from: HashMap<Register, (usize, u32)> = HashMap::new(); // register -> where it was loaded, from which offset
    let mut uses: Vec<(usize, usize, u32)> = Vec::new(); // (object, instruction, offset)
    let mut version: HashMap<Register, usize> = HashMap::new();
    let mut out = Vec::new();
    for (i, step) in steps.iter().enumerate() {
        let ins = &step.ins;
        let memory = (0..ins.op_count()).any(|o| ins.op_kind(o) == OpKind::Memory);
        let base = ins.memory_base();
        let plain = memory && base.is_gpr64() && !matches!(base, Register::RSP | Register::RBP) && ins.memory_index() == Register::None;
        if plain {
            let offset = ins.memory_displacement32();
            for (w, _) in wants.iter().filter(|(_, w)| w.into.contains(&offset)) {
                if let Some(&(at, _)) = from.get(&base).filter(|x| x.1 == wants.iter().find(|y| y.0 == *w).map_or(0, |y| y.1.old)) {
                    out.push((*w, at));
                }
            }
            for (w, want) in wants.iter().filter(|(_, w)| w.old == offset) {
                if from.get(&base).is_some_and(|&(at, v)| i - at <= 12 && want.through.contains(&v)) {
                    out.push((*w, i));
                }
            }
            uses.push((base as usize * 100_000 + version.get(&base).copied().unwrap_or(0), i, offset));
        }
        if matches!(ins.flow_control(), FlowControl::Call | FlowControl::IndirectCall) {
            for r in [Register::RAX, Register::RCX, Register::RDX, Register::R8, Register::R9, Register::R10, Register::R11] {
                from.remove(&r);
                version.insert(r, i + 1);
            }
        }
        if ins.op_count() > 0 && ins.op0_kind() == OpKind::Register && !matches!(ins.mnemonic(), Mnemonic::Cmp | Mnemonic::Test) {
            let r = ins.op0_register().full_register();
            from.remove(&r);
            version.insert(r, i + 1);
            if ins.mnemonic() == Mnemonic::Mov && plain {
                from.insert(r, (i, ins.memory_displacement32()));
            }
        }
    }
    for (w, want) in wants.iter().filter(|(_, w)| !w.beside.is_empty()) {
        for u in uses.iter().filter(|u| u.2 == want.old) {
            let others: HashSet<u32> = uses.iter().filter(|o| o.0 == u.0 && o.2 != want.old && want.beside.contains(&o.2)).map(|o| o.2).collect();
            if others.len() >= if want.beside.len() > 7 { 4 } else { 2 } {
                out.push((*w, u.1));
                break;
            }
        }
    }
    out.sort_unstable();
    out.dedup_by_key(|x| x.0);
    out
}

pub fn make(image: &Image, client: &[u8], spec: Spec, say: &(dyn Fn(&str) + Sync)) -> Result<Port, String> {
    let quiet = |_: f32| {};
    // A small function has no entry in the unwind table; functions start on multiples of 16.
    let start_of = |rva: u32| {
        image.function_at(rva).map_or_else(
            || {
                let start = rva & !15;
                if function(image, start).iter().any(|s| s.rva(image) == rva) { start } else { rva }
            },
            |f| f.0,
        )
    };
    // ---- the class tables
    let mut table_index = HashMap::new();
    let mut table_functions: Vec<Vec<u32>> = Vec::new();
    for t in &spec.tables {
        table_index.insert(t.name.clone(), table_functions.len());
        let list: Option<Vec<u32>> = (0..t.count).map(|i| image.pointer(t.rva + 8 * i)).collect();
        table_functions.push(list.ok_or(format!("{}: its table cannot be read", t.name))?);
    }

    // ... and those that hold a wanted function: its neighbours there say which function it is
    say("reading the class tables");
    let heads: Vec<u32> = scan(image, &[], &HashSet::new(), &quiet).heads;
    let homes: HashMap<u32, usize> = spec
        .wants
        .iter()
        .filter(|w| w.kind == Kind::Address && image.is_code(w.old))
        .map(|w| (start_of(w.old), usize::MAX))
        .collect();
    let mut home: HashMap<u32, (u32, u32)> = HashMap::new(); // function -> table, number
    for (t, list) in table_functions.iter().enumerate() {
        for (i, f) in list.iter().enumerate().filter(|(_, f)| homes.contains_key(f)) {
            home.entry(*f).or_insert((t as u32, i as u32));
        }
    }
    let mut extra: Vec<(String, u32)> = Vec::new();
    for s in image.sections.iter().filter(|s| s.name == ".rdata") {
        for at in (s.rva..s.rva + s.raw_size.saturating_sub(8)).step_by(8) {
            let Some(f) = image.pointer(at).filter(|f| homes.contains_key(f) && !home.contains_key(f)) else { continue };
            let Some(&head) = heads.get(heads.partition_point(|&h| h <= at).wrapping_sub(1)) else { continue };
            let slot = (at - head) / 8;
            let len = table_length(image, head, 400);
            if slot as usize >= len || len < 4 {
                continue;
            }
            let t = extra.iter().position(|e| e.1 == head).unwrap_or_else(|| {
                extra.push((format!("table {head:x}"), head));
                extra.len() - 1
            });
            home.insert(f, ((table_functions.len() + t) as u32, slot));
        }
    }
    // ... and those a wanted instruction points at
    let mut points: HashMap<usize, u32> = HashMap::new();
    for (w, want) in spec.wants.iter().enumerate().filter(|(_, w)| w.kind == Kind::Address && image.is_code(w.old)) {
        let Some(ins) = crate::token::steps(image, want.old, want.old + 15).into_iter().next() else { continue };
        if ins.ins.mnemonic() != Mnemonic::Lea || !ins.ins.is_ip_rel_memory_operand() {
            continue;
        }
        let head = ins.ins.ip_rel_memory_address().wrapping_sub(image.base) as u32;
        let len = table_length(image, head, 400);
        if image.is_code(head) || len < 2 {
            continue;
        }
        let t = spec.tables.iter().position(|t| t.rva == head).unwrap_or_else(|| {
            table_functions.len()
                + extra.iter().position(|e| e.1 == head).unwrap_or_else(|| {
                    extra.push((format!("table {head:x}"), head));
                    extra.len() - 1
                })
        });
        points.insert(w, t as u32);
    }
    let mut table_heads: Vec<u32> = spec.tables.iter().map(|t| t.rva).chain(extra.iter().map(|e| e.1)).collect();
    table_heads.truncate(spec.tables.len() + extra.len());
    let head_index: HashMap<u32, usize> = table_heads.iter().enumerate().map(|(i, &h)| (h, i)).collect();
    let mut names: Vec<String> = spec.tables.iter().map(|t| t.name.clone()).collect();
    for (name, head) in extra {
        let last = home.values().filter(|h| h.0 as usize == table_functions.len()).map(|h| h.1).max().unwrap_or(0);
        let len = table_length(image, head, 400).min(last as usize + 40);
        table_functions.push((0..len as u32).filter_map(|i| image.pointer(head + 8 * i)).collect());
        names.push(name);
    }

    // ---- where each value could be read: want -> [(function, instruction, how, add)]
    let mut code: HashMap<u32, Vec<Step>> = HashMap::new();
    for &f in table_functions.iter().flatten() {
        code.entry(f).or_insert_with(|| function(image, f));
    }
    let mut options: Vec<Vec<(u32, usize, Read, i32)>> = vec![Vec::new(); spec.wants.len()];
    let mut fields: HashMap<&str, BTreeMap<u32, Vec<(u32, usize)>>> = HashMap::new();
    for (t, list) in spec.tables.iter().zip(&table_functions) {
        let entry = fields.entry(t.name.as_str()).or_default();
        for &f in list.iter().collect::<BTreeSet<_>>() {
            let steps = code.entry(f).or_insert_with(|| function(image, f));
            let mut seen = HashSet::new();
            for (i, offset) in own_fields(steps) {
                if seen.insert(offset) {
                    entry.entry(offset).or_default().push((f, i));
                }
            }
        }
    }
    let mut wanted_calls: HashMap<u32, usize> = HashMap::new();
    for (w, want) in spec.wants.iter().enumerate() {
        match want.kind {
            Kind::Address if !image.is_code(want.old) => {
                wanted_calls.insert(want.old, w);
            }
            Kind::Address => {
                let f = start_of(want.old);
                let steps = code.entry(f).or_insert_with(|| function(image, f));
                if f == want.old {
                    options[w].push((f, 0, Read::Start, 0));
                    wanted_calls.insert(f, w);
                } else {
                    let i = steps.iter().position(|s| s.rva(image) == want.old).ok_or(format!("{}: {:#x} is not an instruction", want.id, want.old))?;
                    options[w].push((f, i, Read::Here, 0));
                }
            }
            Kind::Field => {
                if let Some(places) = fields.get(want.table.as_str()).and_then(|t| t.get(&want.old)) {
                    options[w].extend(places.iter().map(|&(f, i)| (f, i, Read::Offset, 0)));
                }
            }
            Kind::Key => {}
            Kind::Virtual => {
                if !want.table.is_empty() && !table_index.contains_key(&want.table) {
                    return Err(format!("{}: no table called {}", want.id, want.table));
                }
            }
        }
        if want.kind != Kind::Address {
            for &at in &want.evidence {
                let f = start_of(at);
                let steps = code.entry(f).or_insert_with(|| function(image, f));
                for how in [Read::Offset, Read::Number] {
                    let near = steps
                        .iter()
                        .enumerate()
                        .filter(|(_, s)| read(image, s, how, f) == Some(want.old) && !s.ins.is_ip_rel_memory_operand())
                        .min_by_key(|(_, s)| s.rva(image).abs_diff(at));
                    if let Some((i, _)) = near {
                        options[w].push((f, i, how, 0));
                        break;
                    }
                }
            }
        }
    }

    // ---- who calls the wanted functions
    say("reading the whole game");
    let chained: Vec<(usize, &SpecWant)> = spec.wants.iter().enumerate().filter(|(_, w)| !w.through.is_empty() || !w.beside.is_empty() || !w.into.is_empty()).collect();
    let own = spec.wants.len(); // numbers from here on are tables
    let calls = every_function(image, &quiet, Vec::new, |out: &mut Vec<(usize, u32, usize, Read)>, f, steps| {
        for (i, s) in steps.iter().enumerate() {
            if s.ins.mnemonic() == Mnemonic::Lea && s.ins.is_ip_rel_memory_operand() {
                if let Some(&t) = read(image, s, Read::Offset, f).and_then(|t| head_index.get(&t)) {
                    out.push((own + t, f, i, Read::Offset));
                }
            }
            if let Some(&w) = read(image, s, Read::Call, f).and_then(|t| wanted_calls.get(&t)) {
                out.push((w, f, i, Read::Call));
            } else if s.ins.is_ip_rel_memory_operand() {
                if let Some(&w) = read(image, s, Read::Offset, f).and_then(|t| wanted_calls.get(&t)) {
                    out.push((w, f, i, Read::Offset));
                }
            }
        }
        out.extend(chained_uses(steps, &chained).into_iter().map(|(w, i)| (w, f, i, Read::Offset)));
    });
    let mut callers: Vec<Vec<(u32, usize, Read)>> = vec![Vec::new(); own + table_heads.len()];
    options.resize(own + table_heads.len(), Vec::new());
    for (w, f, i, how) in calls.into_iter().flatten() {
        callers[w].push((f, i, how));
    }
    for (w, list) in callers.iter_mut().enumerate() {
        list.sort_unstable();
        list.dedup_by_key(|c| c.0);
        // spread over the game instead of the first few neighbours
        let every = (list.len() / 16).max(1);
        for &(f, i, how) in list.iter().step_by(every).take(16) {
            code.entry(f).or_insert_with(|| function(image, f));
            options[w].push((f, i, how, 0));
        }
    }

    // ---- which of those functions can be told apart from the rest of the game
    let mut around = Vec::new();
    for w in spec.wants.iter().filter(|w| w.kind == Kind::Address) {
        if let Ok(i) = image.functions.binary_search_by_key(&start_of(w.old), |x| x.0) {
            around.extend(image.functions[i.saturating_sub(12)..(i + 13).min(image.functions.len())].iter().map(|f| f.0));
        }
    }
    for &f in &around {
        code.entry(f).or_insert_with(|| function(image, f));
    }
    let candidates: Vec<u32> = around.into_iter().chain(options.iter().flatten().map(|o| o.0)).chain(table_functions.iter().flatten().copied()).collect::<BTreeSet<_>>().into_iter().collect();
    let words: Vec<Vec<u16>> = candidates.iter().map(|f| tokens(&code[f])).collect();
    let mut wanted: HashMap<u64, u32> = HashMap::new();
    words.iter().flat_map(|w| grams(w)).for_each(|g| {
        wanted.insert(g, 0);
    });
    let keys: HashSet<u32> = spec.wants.iter().filter(|w| w.kind == Kind::Key).map(|w| w.old).collect();
    let sizes = scan(image, &[], &keys, &quiet).sizes;
    say("counting how rare each piece is");
    let counts = every_function(image, &quiet, HashMap::new, |n: &mut HashMap<u64, u32>, _, steps| {
        for g in grams(&tokens(steps)).filter(|g| wanted.contains_key(g)).collect::<HashSet<_>>() {
            *n.entry(g).or_default() += 1;
        }
    });
    for (g, n) in counts.into_iter().flatten() {
        *wanted.get_mut(&g).expect("only wanted ones were counted") += n;
    }
    let rare: Vec<Vec<u16>> = words
        .iter()
        .map(|w| {
            let mut all: Vec<(u32, usize)> = grams(w).enumerate().map(|(i, g)| (wanted[&g], i)).filter(|x| x.0 <= 400).collect();
            all.sort_unstable();
            all.truncate(64);
            all.into_iter().filter(|x| x.1 < u16::MAX as usize).map(|x| x.1 as u16).collect()
        })
        .collect();
    let searched: Vec<Vec<u64>> = words.iter().zip(&rare).map(|(w, r)| if r.len() >= 4 { rare_grams(w, r) } else { Vec::new() }).collect();
    say("checking which functions are one of a kind");
    let self_scan = scan(image, &searched, &HashSet::new(), &quiet);
    let mut lead: HashMap<u32, f32> = HashMap::new();
    for (i, &f) in candidates.iter().enumerate() {
        let found = self_scan.best[i].iter().any(|b| b.1 == f);
        let second = self_scan.best[i]
            .iter()
            .filter(|b| b.1 != f)
            .map(|b| {
                let other = tokens(&function(image, b.1));
                likeness(&align(&words[i], &other), other.len())
            })
            .fold(0.0, f32::max);
        lead.insert(f, if found { 1.0 - second } else { 0.0 });
    }
    let in_tables: HashSet<u32> = table_functions.iter().flatten().copied().collect();

    // ---- keep the best few clues for each value
    let mut port = Port { format: FORMAT, game: spec.game, client: checksum(client), ..Default::default() };
    let position: HashMap<u32, usize> = candidates.iter().enumerate().map(|(i, &f)| (f, i)).collect();
    let mut shape_of: HashMap<u32, u32> = HashMap::new();
    let mut used: HashSet<u32> = HashSet::new();
    let mut keep = |port: &mut Port, f: u32| -> u32 {
        *shape_of.entry(f).or_insert_with(|| {
            port.shapes.push(Shape { tokens: Packed::from_words(&words[position[&f]]), rare: Packed::from_words(&rare[position[&f]]), twin: 1.0 - lead[&f] });
            port.shapes.len() as u32 - 1
        })
    };
    let good = |o: &(u32, usize, Read, i32)| {
        let (n, lead) = (code[&o.0].len(), lead[&o.0]);
        let own = matches!(o.2, Read::Start | Read::Here);
        let edge = o.1.min(n.saturating_sub(o.1 + 1)).min(3) as f32 * 0.05;
        let size = if n < 12 { 0.0 } else if n <= 700 { 0.3 } else { 0.1 };
        (if own { 10.0 } else { 0.0 }) + lead.min(0.5) + size + edge
    };
    let mut want_index: HashMap<String, u32> = HashMap::new();
    let needs: Vec<Option<String>> = spec.wants.iter().map(|w| w.needs.clone()).collect();
    let with: Vec<Option<String>> = spec.wants.iter().map(|w| w.with.clone()).collect();
    for (w, want) in spec.wants.into_iter().enumerate() {
        let mut list = std::mem::take(&mut options[w]);
        list.sort_by(|a, b| good(b).total_cmp(&good(a)).then(a.cmp(b)));
        let mut clues = Vec::new();
        let mut chosen = HashSet::new();
        let mut small = 0;
        for o in &list {
            let own = matches!(o.2, Read::Start | Read::Here);
            let clear = lead[&o.0] >= 0.1;
            // a small one is still useful when the class table says which it is
            let by_table = !clear && in_tables.contains(&o.0) && small < 2;
            if clues.len() >= 6 || !(own || clear || by_table) || !chosen.insert(o.0) {
                continue;
            }
            small += by_table as u32;
            used.insert(o.0);
            clues.push(Clue { shape: keep(&mut port, o.0), step: o.1 as u32, read: o.2, add: o.3 });
        }
        let slot = match want.kind {
            Kind::Virtual if !want.table.is_empty() => Some((table_index[&want.table] as u32, want.old / 8)),
            Kind::Address => home.get(&start_of(want.old)).copied(),
            _ => None,
        };
        // A place inside a function is not the function's own address: the table only helps to find the function.
        let slot = slot.filter(|_| want.kind == Kind::Virtual || start_of(want.old) == want.old);
        let mut near = Vec::new();
        let f = start_of(want.old);
        if let (Kind::Address, true, Ok(i)) = (want.kind, lead.get(&f).is_some_and(|&l| l < 0.1), image.functions.binary_search_by_key(&f, |x| x.0)) {
            for d in (-12i32..=12).filter(|&d| d != 0) {
                let Some(g) = usize::try_from(i as i32 + d).ok().and_then(|k| image.functions.get(k)).map(|x| x.0) else { continue };
                if near.len() < 8 && lead.get(&g).is_some_and(|&l| l >= 0.1) {
                    used.insert(g);
                    near.push((keep(&mut port, g), d));
                }
            }
        }
        want_index.insert(want.id.clone(), w as u32);
        port.wants.push(Want {
            id: want.id,
            name: want.name,
            kind: want.kind,
            group: want.group,
            old: want.old,
            clues,
            slot,
            near,
            points: points.get(&w).copied(),
            needs: None,
            with: None,
            core: want.core,
            modules: want.modules,
            span: want.span,
            bytes: want.bytes,
            size_of: want.size_of,
        });
    }
    for (w, id) in with.into_iter().enumerate() {
        port.wants[w].with = id.and_then(|id| want_index.get(&id).copied());
        port.wants[w].needs = needs[w].as_ref().and_then(|id| want_index.get(id).copied());
    }
    for (t, (name, list)) in names.iter().zip(&table_functions).enumerate() {
        let mut places = std::mem::take(&mut options[own + t]);
        places.retain(|o| lead[&o.0] >= 0.1);
        places.sort_by(|a, b| good(b).total_cmp(&good(a)).then(a.cmp(b)));
        let clues = places.iter().take(4).map(|o| {
            used.insert(o.0);
            Clue { shape: keep(&mut port, o.0), step: o.1 as u32, read: o.2, add: 0 }
        }).collect();
        let slots = list
            .iter()
            .map(|f| {
                keep(&mut port, *f)
            })
            .collect();
        let marks = list.iter().map(|f| mark(&code[f])).collect();
        let fields = list
            .iter()
            .map(|f| {
                let mut seen = HashSet::new();
                own_fields(&code[f]).into_iter().filter(|u| t < spec.tables.len() && u.1 >= 8 && u.1 < 0x8000 && seen.insert(u.1)).map(|(i, o)| (i as u32, o)).collect()
            })
            .collect();
        port.tables.push(Table { name: name.clone(), slots, marks, clues, fields });
    }
    for s in spec.sites {
        let want = *want_index.get(&s.want).ok_or(format!("a site needs {}, which is not listed", s.want))?;
        port.sites.push(Site { at: s.at, width: s.width, want, add: s.add, without: s.without });
    }
    port.sizes = sizes;
    port.modules = spec.modules;
    port.version = spec.version;
    // The start of a long function is enough when it only helps to line a table up.
    for (f, &id) in &shape_of {
        let shape = &mut port.shapes[id as usize];
        if !used.contains(f) && shape.tokens.0.len() > 1600 {
            shape.tokens.0.truncate(160);
            shape.rare.0.clear();
        }
    }
    Ok(port)
}
