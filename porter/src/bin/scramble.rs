//! For testing: writes a copy of the game that looks like another version of it, and checks what the finder makes of it.
//!   scramble <game.exe> <client.dll> <out.exe> <seed> <how much code changes, 0-100>
//! Every function moves. Some are changed, some a lot. Fields inside objects and numbers in class tables shift.
use iced_x86::{BlockEncoder, BlockEncoderOptions, Instruction, InstructionBlock, OpKind, Register};
use std::collections::{BTreeMap, HashMap, HashSet};
use yorune_porter::port::{Kind, Read};
use yorune_porter::{build, find, image::Image, make::own_fields, port, token};

struct Dice(u64);
impl Dice {
    fn next(&mut self) -> u64 {
        self.0 = self.0.wrapping_add(0x9E37_79B9_7F4A_7C15);
        let z = (self.0 ^ (self.0 >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        let z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        z ^ (z >> 31)
    }
    fn below(&mut self, n: u64) -> u64 {
        self.next() % n.max(1)
    }
    fn chance(&mut self, percent: u64) -> bool {
        self.below(100) < percent
    }
}

/// The address an instruction like `lea rax, [table]` refers to.
fn points_at(image: &Image, rva: u32) -> Option<u32> {
    let step = token::steps(image, rva, rva + 15).into_iter().next()?;
    (step.ins.mnemonic() == iced_x86::Mnemonic::Lea && step.ins.is_ip_rel_memory_operand()).then(|| step.ins.ip_rel_memory_address().wrapping_sub(image.base) as u32)
}

fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect();
    let [game, client, out, seed, change] = &a[..] else { panic!("scramble <game> <client> <out> <seed> <change>") };
    let image = Image::open(std::path::Path::new(game)).unwrap();
    let raw = std::fs::read(client).unwrap();
    let (body, port) = port::detach(&raw);
    let port = port.expect("a client with a clue file");
    let mut dice = Dice(seed.parse().unwrap());
    let change: u64 = change.parse().unwrap();

    // ---- how objects and tables change: from some point on, everything is further away
    let named = ["LocalPlayer", "ClientInstance", "Level", "GameMode", "MinecraftGame", "LevelRenderer", "Options", "Item", "Dimension", "BlockSource"];
    let mut shift: HashMap<String, Vec<(u32, u32)>> = HashMap::new();
    let mut added: HashMap<String, Vec<u32>> = HashMap::new();
    for t in &port.tables {
        if named.contains(&t.name.as_str()) && dice.chance(70) {
            shift.insert(t.name.clone(), (0..1 + dice.below(2)).map(|_| (0x40 + 8 * dice.below(220) as u32, 8 * (1 + dice.below(6)) as u32)).collect());
        }
        if dice.chance(60) {
            added.insert(t.name.clone(), (0..1 + dice.below(3)).map(|_| dice.below(t.slots.len() as u64) as u32).collect());
        }
    }
    let moved_field = |class: &str, v: u32| v + shift.get(class).into_iter().flatten().filter(|s| v >= s.0).map(|s| s.1).sum::<u32>();
    let moved_slot = |class: &str, i: u32| i + added.get(class).into_iter().flatten().filter(|&&s| i >= s).count() as u32;

    // ---- where the tables are now (from the finder itself: on this version it is known to be right)
    let here = find::find(&image, &port, &|_| {});
    assert!(here.values.iter().zip(&port.wants).all(|(v, w)| v.as_ref().is_some_and(|v| v.value == w.old)), "first make the finder work on the real game");
    let mut class_of: HashMap<u32, Vec<&str>> = HashMap::new();
    for (t, at) in port.tables.iter().zip(&here.tables) {
        for i in 0..t.slots.len() as u32 {
            if let Some(f) = at.and_then(|(h, _)| image.pointer(h + 8 * i)) {
                class_of.entry(f).or_default().push(&t.name);
            }
        }
    }

    // other code that uses the same objects changes with them
    let mut elsewhere: HashMap<u32, Vec<(usize, u32)>> = HashMap::new();
    for w in port.wants.iter().filter(|w| w.kind == Kind::Field) {
        let class = w.group.rsplit_once('.').map_or("", |g| g.0);
        for c in w.clues.iter().filter(|c| c.read == Read::Offset) {
            if let Some(f) = here.places[c.shape as usize] {
                elsewhere.entry(f).or_default().push((c.step as usize, moved_field(class, w.old)));
            }
        }
    }

    // ---- every function gets a new place, small ones that are not in the function list too
    let mut functions = image.functions.clone();
    let listed: HashSet<u32> = functions.iter().map(|f| f.0).collect();
    let small: std::collections::BTreeSet<u32> = class_of.keys().copied().chain(here.places.iter().flatten().copied()).filter(|f| image.function_at(*f).is_none()).collect();
    for f in small {
        if let Some(l) = token::function(&image, f).last() {
            functions.push((f, l.rva(&image) + l.ins.len() as u32));
        }
    }
    let mut order: Vec<usize> = (0..functions.len()).collect();
    // The linker keeps the functions of one source file together, so blocks move, not single functions.
    let mut blocks: Vec<&mut [usize]> = order.chunks_mut(64).collect();
    for i in (1..blocks.len()).rev() {
        let j = dice.below(i as u64 + 1) as usize;
        blocks.swap(i, j);
    }
    let order: Vec<usize> = blocks.into_iter().flat_map(|b| b.to_vec()).collect();
    let last = image.sections.iter().map(|s| s.rva + s.size.max(s.raw_size)).max().unwrap();
    let text = (last + 0xFFFF) & !0xFFF;
    let mut place: HashMap<u32, u32> = HashMap::with_capacity(order.len());
    let mut at = text;
    for &i in &order {
        let (s, e) = functions[i];
        place.insert(s, at);
        at = (at + (e - s) + (e - s) / 8 + 48 + 15) & !15;
    }
    let text_end = (at + 0xFFF) & !0xFFF;

    // ---- the class tables move to a new part of the read-only data, with functions added
    let mut tables: Vec<u8> = Vec::new();
    let tables_rva = text_end;
    let mut head_moved: HashMap<u32, u32> = HashMap::new();
    let some_function = *place.values().next().unwrap();
    for (t, at) in port.tables.iter().zip(&here.tables) {
        let Some((head, _)) = *at else { continue };
        if head_moved.contains_key(&head) {
            continue;
        }
        tables.extend_from_slice(&[0; 8]);
        head_moved.insert(head, tables_rva + tables.len() as u32);
        let mut new: BTreeMap<u32, u32> = BTreeMap::new();
        for i in 0..t.slots.len() as u32 {
            new.insert(moved_slot(&t.name, i), image.pointer(head + 8 * i).unwrap());
        }
        for i in 0..=*new.keys().last().unwrap() {
            let f = new.get(&i).map_or(some_function, |f| *place.get(f).unwrap_or(f));
            tables.extend_from_slice(&(image.base + f as u64).to_le_bytes());
        }
    }

    // ---- write every function at its new place
    let mut code = vec![0xCCu8; (text_end - text) as usize];
    let mut entries: Vec<(u32, u32)> = Vec::with_capacity(order.len());
    let mut new_ip: HashMap<u32, u32> = HashMap::new(); // for the instructions the client asks about
    let asked: HashSet<u32> = port.wants.iter().filter(|w| w.kind == Kind::Address).map(|w| w.old).collect();
    let (mut changed, mut rewritten, mut failed) = (0, 0, 0);
    let mut touched: HashSet<u32> = HashSet::new();
    let mut switches: BTreeMap<u32, (u32, u32, HashMap<u32, u32>)> = BTreeMap::new(); // list of cases -> its function, where that went, and each instruction's new place
    for &i in &order {
        let (s, e) = functions[i];
        let steps = token::steps(&image, s, e);
        let mut fields: HashMap<usize, u32> = HashMap::new();
        if let Some(classes) = class_of.get(&s) {
            for (k, v) in own_fields(&steps) {
                fields.insert(k, moved_field(classes[0], v));
            }
        }
        fields.extend(elsewhere.get(&s).into_iter().flatten().copied());
        let amount = if dice.chance(change) { if dice.chance(15) { 40 } else { 3 + dice.below(12) } } else { 0 };
        changed += (amount > 0) as usize;
        rewritten += (amount == 40) as usize;
        if amount > 0 {
            touched.insert(s);
        }
        let mut list: Vec<Instruction> = Vec::with_capacity(steps.len() + 8);
        for (k, step) in steps.iter().enumerate() {
            let mut ins = step.ins;
            for o in 0..ins.op_count() {
                if matches!(ins.op_kind(o), OpKind::NearBranch64) {
                    let t = ins.near_branch_target().wrapping_sub(image.base) as u32;
                    if !(s..e).contains(&t) || t == s {
                        if let Some(n) = place.get(&t) {
                            ins.set_near_branch64(image.base + *n as u64);
                        }
                    }
                } else if ins.op_kind(o) == OpKind::Memory && ins.is_ip_rel_memory_operand() {
                    let t = ins.ip_rel_memory_address().wrapping_sub(image.base) as u32;
                    let n = head_moved.get(&t).or_else(|| place.get(&t)).copied().unwrap_or(t);
                    ins.set_memory_displacement64(image.base + n as u64);
                }
            }
            if let Some(&v) = fields.get(&k) {
                if v != ins.memory_displacement32() {
                    ins.set_memory_displacement64(v as u64);
                    ins.set_memory_displ_size(if v < 128 { 1 } else { 8 });
                }
            }
            let ends = matches!(ins.flow_control(), iced_x86::FlowControl::Return | iced_x86::FlowControl::UnconditionalBranch);
            if amount > 0 && !ends && dice.chance(amount) {
                match dice.below(4) {
                    0 => continue, // gone
                    1 => {
                        let mut copy = ins; // one more
                        copy.set_ip(0);
                        list.push(ins);
                        list.push(copy);
                        continue;
                    }
                    2 if !list.is_empty() => {
                        let at = list.len() - 1; // the compiler picked another order
                        list.insert(at, ins);
                        continue;
                    }
                    _ => {
                        if ins.op_count() == 2 && ins.op1_kind() == OpKind::Immediate32 && ins.op0_register() != Register::RSP {
                            ins.set_immediate32(ins.immediate32().wrapping_add(1));
                        }
                    }
                }
            }
            list.push(ins);
        }
        let start = place[&s];
        let options = BlockEncoderOptions::RETURN_NEW_INSTRUCTION_OFFSETS;
        let limit = ((e - s) + (e - s) / 8 + 48) as usize;
        match BlockEncoder::encode(64, InstructionBlock::new(&list, image.base + start as u64), options) {
            Ok(done) if done.code_buffer.len() <= limit => {
                let o = (start - text) as usize;
                code[o..o + done.code_buffer.len()].copy_from_slice(&done.code_buffer);
                if listed.contains(&s) {
                    entries.push((start, start + done.code_buffer.len() as u32));
                }
                // lists of cases: lea rcx, [list]; movsxd rax, [rcx + rax*4]
                let mut lists: Vec<u32> = Vec::new();
                for (k, step) in steps.iter().enumerate() {
                    if step.ins.mnemonic() == iced_x86::Mnemonic::Movsxd && step.ins.memory_index() != Register::None && step.ins.memory_index_scale() == 4 {
                        for near in &steps[k.saturating_sub(12)..k] {
                            if near.ins.mnemonic() == iced_x86::Mnemonic::Lea && near.ins.is_ip_rel_memory_operand() && near.ins.op0_register() == step.ins.memory_base() {
                                lists.push(near.ins.ip_rel_memory_address().wrapping_sub(image.base) as u32);
                            }
                        }
                    }
                }
                if !lists.is_empty() {
                    let mut to: HashMap<u32, u32> = HashMap::new();
                    for (ins, off) in list.iter().zip(&done.new_instruction_offsets) {
                        if ins.ip() != 0 && *off != u32::MAX {
                            to.entry(ins.ip().wrapping_sub(image.base) as u32).or_insert(start + off);
                        }
                    }
                    let mut next = start + done.code_buffer.len() as u32 - 1; // an instruction that is gone: the one after it
                    for step in steps.iter().rev() {
                        next = *to.entry(step.rva(&image)).or_insert(next);
                    }
                    for l in lists {
                        switches.insert(l, (s, e, to.clone()));
                    }
                }
                for (ins, off) in list.iter().zip(&done.new_instruction_offsets) {
                    let old = ins.ip().wrapping_sub(image.base) as u32;
                    if ins.ip() != 0 && asked.contains(&old) {
                        new_ip.insert(old, start + off);
                    }
                }
            }
            _ => failed += 1,
        }
    }
    entries.sort_unstable();

    // ---- the file: the old one, plus the new code, tables and function list; old tables point at the new functions
    let mut file = std::fs::read(game).unwrap();
    for s in image.sections.iter().filter(|s| s.name == ".rdata") {
        for o in (0..s.raw_size.saturating_sub(7)).step_by(8) {
            if let Some(n) = image.pointer(s.rva + o).and_then(|p| place.get(&p)) {
                let at = (s.raw + o) as usize;
                file[at..at + 8].copy_from_slice(&(image.base + *n as u64).to_le_bytes());
            }
        }
    }
    let heads: Vec<u32> = switches.keys().copied().collect();
    let mut cases = 0;
    for (n, (&list, (s, e, to))) in switches.iter().enumerate() {
        let Some(sec) = image.sections.iter().find(|x| x.name == ".rdata" && list >= x.rva && list < x.rva + x.raw_size) else { continue };
        let end = heads.get(n + 1).copied().unwrap_or(u32::MAX).min(sec.rva + sec.raw_size - 4);
        for at in (list..end).step_by(4) {
            let target = list.wrapping_add(image.read(at, 4).map_or(0, |b| u32::from_le_bytes(b.try_into().unwrap())));
            if !(*s..*e).contains(&target) {
                break;
            }
            let Some(new) = to.get(&target) else { break };
            let o = (sec.raw + at - sec.rva) as usize;
            file[o..o + 4].copy_from_slice(&new.wrapping_sub(list).to_le_bytes());
            cases += 1;
        }
    }
    println!("{} lists of cases, {cases} cases moved", switches.len());
    // a class's old table is gone, only the new one is used
    for (head, _) in here.tables.iter().flatten() {
        if let Some(sec) = image.sections.iter().find(|x| *head >= x.rva && *head < x.rva + x.raw_size) {
            let o = (sec.raw + head - sec.rva) as usize;
            file[o..o + 16].fill(0);
        }
    }
    let list_rva = (tables_rva + tables.len() as u32 + 0xFFF) & !0xFFF;
    let pe = u32::from_le_bytes(file[0x3C..0x40].try_into().unwrap()) as usize;
    let word = |rva: u32| image.read(rva, 4).map_or(0, |b| u32::from_le_bytes(b.try_into().unwrap()));
    let header_word = |o: usize| u32::from_le_bytes(file[o..o + 4].try_into().unwrap());

    // the function list keeps its records: large functions are in several parts, the later ones point at the first
    let (old_list, old_list_size) = (header_word(pe + 24 + 136), header_word(pe + 24 + 140));
    let details: HashMap<u32, u32> = (0..old_list_size / 12).map(|i| (word(old_list + 12 * i), word(old_list + 12 * i + 8))).collect();
    let came_from: HashMap<u32, u32> = place.iter().map(|(old, new)| (*new, *old)).collect();
    let new_end: HashMap<u32, u32> = entries.iter().copied().collect();
    let mut list: Vec<u8> = Vec::new();
    let mut parts: Vec<u8> = Vec::new();
    let parts_rva = list_rva + 12 * entries.len() as u32;
    for &(start, end) in &entries {
        let mut info = details.get(&came_from[&start]).copied().unwrap_or(0);
        let head = word(info).to_le_bytes();
        if info != 0 && (head[0] >> 3) & 4 != 0 {
            let chain = info + 4 + 2 * ((head[2] as u32 + 1) & !1);
            if let Some(first) = place.get(&word(chain)) {
                info = parts_rva + parts.len() as u32;
                for v in [0x21u32, *first, new_end.get(first).copied().unwrap_or(first + 1), word(chain + 8)] {
                    parts.extend_from_slice(&v.to_le_bytes());
                }
            }
        }
        for v in [start, end, info] {
            list.extend_from_slice(&v.to_le_bytes());
        }
    }
    let list_size = list.len() as u32;
    list.extend(parts);

    // the list of absolute addresses in the file: the old ones and the new tables
    let (old_reloc, old_reloc_size) = (header_word(pe + 24 + 152), header_word(pe + 24 + 156));
    let mut reloc = image.read(old_reloc, old_reloc_size as usize).unwrap().to_vec();
    let filled: Vec<u32> = tables.chunks_exact(8).enumerate().filter(|(_, v)| v.iter().any(|&b| b != 0)).map(|(i, _)| tables_rva + 8 * i as u32).collect();
    for page in filled.chunk_by(|a, b| a >> 12 == b >> 12) {
        let size = (8 + 2 * page.len() as u32 + 3) & !3;
        reloc.extend((page[0] & !0xFFF).to_le_bytes());
        reloc.extend(size.to_le_bytes());
        reloc.extend(page.iter().flat_map(|v| (0xA000 | (v & 0xFFF) as u16).to_le_bytes()));
        reloc.resize((reloc.len() + 3) & !3, 0);
    }
    let reloc_rva = (list_rva + list.len() as u32 + 0xFFF) & !0xFFF;
    let whole = (reloc_rva + reloc.len() as u32 + 0xFFF) & !0xFFF;

    // the old code is gone
    for &(s, e) in &functions {
        if let Some(sec) = image.sections.iter().find(|x| s >= x.rva && e <= x.rva + x.raw_size) {
            let o = (sec.raw + s - sec.rva) as usize;
            file[o..o + (e - s) as usize].fill(0xCC);
        }
    }
    let count = u16::from_le_bytes([file[pe + 6], file[pe + 7]]) as usize;
    let opt = u16::from_le_bytes([file[pe + 20], file[pe + 21]]) as usize;
    let mut header = pe + 24 + opt + 40 * count;
    for (name, rva, data) in [(b".text\0\0\0", text, &code), (b".rdata\0\0", tables_rva, &tables), (b".pdata\0\0", list_rva, &list), (b".reloc\0\0", reloc_rva, &reloc)] {
        while file.len() % 512 != 0 {
            file.push(0);
        }
        let raw = file.len() as u32;
        file.extend_from_slice(data);
        let mut h = [0u8; 40];
        h[..8].copy_from_slice(name);
        for (i, v) in [data.len() as u32, rva, data.len() as u32, raw].into_iter().enumerate() {
            h[8 + 4 * i..12 + 4 * i].copy_from_slice(&v.to_le_bytes());
        }
        let flags: u32 = if name.starts_with(b".text") { 0x6000_0020 } else { 0x4000_0040 };
        h[36..40].copy_from_slice(&flags.to_le_bytes());
        assert!(file[header..header + 40].iter().all(|&b| b == 0), "no room for another section");
        file[header..header + 40].copy_from_slice(&h);
        header += 40;
    }
    file[pe + 6..pe + 8].copy_from_slice(&(count as u16 + 4).to_le_bytes());
    file[pe + 24 + 136..pe + 24 + 140].copy_from_slice(&list_rva.to_le_bytes());
    file[pe + 24 + 140..pe + 24 + 144].copy_from_slice(&list_size.to_le_bytes());
    file[pe + 24 + 152..pe + 24 + 156].copy_from_slice(&reloc_rva.to_le_bytes());
    file[pe + 24 + 156..pe + 24 + 160].copy_from_slice(&(reloc.len() as u32).to_le_bytes());
    file[pe + 24 + 56..pe + 24 + 60].copy_from_slice(&whole.to_le_bytes());
    std::fs::write(out, &file).unwrap();
    drop(file);
    println!("{} functions moved, {changed} changed, {rewritten} of them a lot, {failed} lost", entries.len());

    // ---- what does the finder make of it?
    let game = Image::open(std::path::Path::new(out)).unwrap();
    let start = std::time::Instant::now();
    let found = find::find(&game, &port, &|_| {});
    let seconds = start.elapsed().as_secs_f32();
    let (mut right, mut missing, mut wrong, mut unchecked) = (0, 0, 0, 0);
    for (i, w) in port.wants.iter().enumerate() {
        let class = w.group.rsplit_once('.').map_or("", |g| g.0);
        let truth = match w.kind {
            Kind::Key => Some(w.old),
            Kind::Field => Some(moved_field(class, w.old)),
            Kind::Virtual => Some(8 * moved_slot(class, w.old / 8)),
            Kind::Address if w.clues.iter().any(|c| c.read == Read::Here) => new_ip.get(&w.old).copied().or(Some(w.old).filter(|&o| game.function_at(o).is_none() && image.function_at(o).is_none())),
            Kind::Address => Some(*place.get(&w.old).unwrap_or(&w.old)),
        };
        match &found.values[i] {
            Some(v) if v.weight == 0.0 => unchecked += 1,
            Some(v) if Some(v.value) == truth => right += 1,
            Some(v) if w.points.is_some() && points_at(&game, v.value).is_some_and(|t| Some(&t) == points_at(&image, w.old).and_then(|o| head_moved.get(&o).copied().or(Some(o))).as_ref()) => right += 1,
            Some(v) => {
                wrong += 1;
                println!("WRONG {} {:#x}: found {:#x}, should be {:x?}  {}+{} w{:.2} guessed {}", w.id, w.old, v.value, truth, v.agree, v.against, v.weight, v.guessed);
            }
            None => {
                missing += 1;
                println!("missing {}{}: {}", w.id, if w.core { " (core)" } else { "" }, found.reasons[i]);
            }
        }
    }
    println!("RESULT {right} right, {missing} missing, {wrong} WRONG, {unchecked} unchecked, {seconds:.1}s");
    match build::build(body, &port, &found, (26, 72)) {
        Ok(b) => println!("client built, switched off: {}", b.off.join(", ")),
        Err(e) => println!("refused: {}", e.0.len()),
    }
}
