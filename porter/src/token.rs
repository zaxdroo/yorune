//! Turns machine code into fingerprints that survive a recompile: what each instruction does, without the addresses,
//! registers, stack positions and field offsets that differ between versions.
use crate::image::Image;
use iced_x86::{Code, Decoder, DecoderOptions, FlowControl, Instruction, Mnemonic, OpKind, Register};

pub struct Step {
    pub ins: Instruction,
    pub token: u16,
}

impl Step {
    pub fn rva(&self, image: &Image) -> u32 {
        (self.ins.ip() - image.base) as u32
    }
}

fn mix(h: u64, v: u64) -> u64 {
    (h ^ v).wrapping_mul(0x9E37_79B9_7F4A_7C15).rotate_left(29)
}

/// For testing: do not look at texts, because the test uses them to know the right answers.
pub static IGNORE_TEXT: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);

/// Text the program refers to is the best clue there is.
fn text_at(image: &Image, rva: u32) -> Option<u64> {
    if IGNORE_TEXT.load(std::sync::atomic::Ordering::Relaxed) {
        return None;
    }
    let bytes = image.read_up_to(rva, 64);
    let len = bytes.iter().position(|&b| b == 0).unwrap_or(bytes.len());
    let text = &bytes[..len];
    (len >= 4 && text.iter().all(|&b| (32..127).contains(&b))).then(|| text.iter().fold(7, |h, &b| mix(h, b as u64)))
}

pub fn token(image: &Image, ins: &Instruction) -> u16 {
    let branch = matches!(ins.flow_control(), FlowControl::ConditionalBranch | FlowControl::UnconditionalBranch);
    let mut h = if branch { 0x10000 + ins.mnemonic() as u64 } else { ins.code() as u64 };
    let on_stack = ins.op_count() > 0 && ins.op0_kind() == OpKind::Register && ins.op0_register() == Register::RSP;
    for op in 0..ins.op_count() {
        match ins.op_kind(op) {
            OpKind::Memory => {
                let base = ins.memory_base();
                let kind = if ins.is_ip_rel_memory_operand() {
                    let at = ins.ip_rel_memory_address().wrapping_sub(image.base) as u32;
                    match ins.mnemonic() {
                        Mnemonic::Lea => text_at(image, at).unwrap_or(1),
                        // a number kept beside the code, such as a speed or an angle
                        Mnemonic::Movss | Mnemonic::Mulss | Mnemonic::Addss | Mnemonic::Subss | Mnemonic::Divss
                        | Mnemonic::Ucomiss | Mnemonic::Comiss
                            if image.sections.iter().any(|s| s.name == ".rdata" && at >= s.rva && at - s.rva < s.size) =>
                        {
                            image.read(at, 4).map_or(1, |b| b.iter().fold(9, |h, &b| mix(h, b as u64)))
                        }
                        _ => 1,
                    }
                } else if matches!(base, Register::RSP | Register::RBP) {
                    2
                } else {
                    3
                };
                h = mix(h, kind);
                if ins.memory_index() != Register::None {
                    h = mix(h, 40 + ins.memory_index_scale() as u64);
                }
                if ins.has_segment_prefix() {
                    h = mix(h, 50);
                }
            }
            OpKind::Immediate8 | OpKind::Immediate8_2nd | OpKind::Immediate16 | OpKind::Immediate32 | OpKind::Immediate64
            | OpKind::Immediate8to16 | OpKind::Immediate8to32 | OpKind::Immediate8to64 | OpKind::Immediate32to64
                if !on_stack =>
            {
                h = mix(h, ins.immediate(op) ^ 0x5555);
            }
            _ => {}
        }
    }
    let h = mix(h, 1);
    (h ^ (h >> 16) ^ (h >> 32) ^ (h >> 48)) as u16
}

fn padding(ins: &Instruction) -> bool {
    matches!(ins.mnemonic(), Mnemonic::Nop | Mnemonic::Int3)
}

/// Everything between two addresses, in order. Alignment padding is left out.
pub fn steps(image: &Image, start: u32, end: u32) -> Vec<Step> {
    let code = image.read_up_to(start, (end - start) as usize);
    let mut decoder = Decoder::with_ip(64, code, image.base + start as u64, DecoderOptions::NONE);
    let mut out = Vec::with_capacity(code.len() / 4);
    let mut ins = Instruction::default();
    while decoder.can_decode() {
        decoder.decode_out(&mut ins);
        if ins.code() == Code::INVALID {
            break;
        }
        if !padding(&ins) {
            out.push(Step { ins, token: token(image, &ins) });
        }
    }
    out
}

/// The function that starts at this address. Small functions have no entry in the unwind table: those are read up to
/// their last instruction.
pub fn function(image: &Image, start: u32) -> Vec<Step> {
    if let Some((s, e)) = image.function_at(start) {
        if s == start {
            return steps(image, s, e);
        }
    }
    let code = image.read_up_to(start, 0x400);
    let mut decoder = Decoder::with_ip(64, code, image.base + start as u64, DecoderOptions::NONE);
    let (mut out, mut furthest) = (Vec::new(), 0);
    while decoder.can_decode() {
        let ins = decoder.decode();
        if ins.code() == Code::INVALID || ins.mnemonic() == Mnemonic::Int3 {
            break;
        }
        if !padding(&ins) {
            out.push(Step { ins, token: token(image, &ins) });
        }
        let flow = ins.flow_control();
        if flow == FlowControl::ConditionalBranch {
            furthest = furthest.max(ins.near_branch_target());
        }
        let ends = matches!(flow, FlowControl::Return | FlowControl::UnconditionalBranch | FlowControl::IndirectBranch);
        if ends && ins.next_ip() > furthest {
            break;
        }
    }
    out
}

/// The field a small function uses, or 0. Lookalikes often differ only in this.
pub fn mark(steps: &[Step]) -> u32 {
    if steps.len() > 6 {
        return 0;
    }
    let plain = |s: &&Step| {
        (0..s.ins.op_count()).any(|o| s.ins.op_kind(o) == OpKind::Memory)
            && !s.ins.is_ip_rel_memory_operand()
            && !matches!(s.ins.memory_base(), Register::RSP | Register::RBP)
            && s.ins.memory_displacement32() != 0
    };
    steps.iter().find(plain).map_or(0, |s| s.ins.memory_displacement32())
}

pub fn tokens(steps: &[Step]) -> Vec<u16> {
    steps.iter().map(|s| s.token).collect()
}

/// Four instructions in a row.
pub fn grams(tokens: &[u16]) -> impl Iterator<Item = u64> + '_ {
    tokens.windows(4).map(|w| w.iter().fold(0, |h, &t| h << 16 | t as u64))
}

/// Which instruction of `a` is which instruction of `b`: the longest run of matches in the same order.
pub fn align(a: &[u16], b: &[u16]) -> Vec<Option<u32>> {
    let mut map = vec![None; a.len()];
    align_part(a, b, 0, 0, &mut map);
    map
}

fn align_part(a: &[u16], b: &[u16], a0: usize, b0: usize, map: &mut [Option<u32>]) {
    let mut front = 0;
    while front < a.len() && front < b.len() && a[front] == b[front] {
        map[a0 + front] = Some((b0 + front) as u32);
        front += 1;
    }
    let (a, b, a0, b0) = (&a[front..], &b[front..], a0 + front, b0 + front);
    let mut back = 0;
    while back < a.len() && back < b.len() && a[a.len() - 1 - back] == b[b.len() - 1 - back] {
        back += 1;
        map[a0 + a.len() - back] = Some((b0 + b.len() - back) as u32);
    }
    let (a, b) = (&a[..a.len() - back], &b[..b.len() - back]);
    if a.is_empty() || b.is_empty() {
        return;
    }
    if a.len() * b.len() <= 4_000_000 {
        let w = b.len() + 1;
        let mut len = vec![0u16; (a.len() + 1) * w];
        for i in (0..a.len()).rev() {
            for j in (0..b.len()).rev() {
                len[i * w + j] = if a[i] == b[j] {
                    len[(i + 1) * w + j + 1] + 1
                } else {
                    len[(i + 1) * w + j].max(len[i * w + j + 1])
                };
            }
        }
        let (mut i, mut j) = (0, 0);
        while i < a.len() && j < b.len() {
            if a[i] == b[j] {
                map[a0 + i] = Some((b0 + j) as u32);
                i += 1;
                j += 1;
            } else if len[(i + 1) * w + j] >= len[i * w + j + 1] {
                i += 1;
            } else {
                j += 1;
            }
        }
        return;
    }
    // Too long to compare everything: pin the runs that appear once on both sides, then fill in between.
    use std::collections::HashMap;
    let once = |t: &[u16]| {
        let mut seen: HashMap<u64, (usize, u32)> = HashMap::new();
        for (i, g) in grams(t).enumerate() {
            let e = seen.entry(g).or_insert((i, 0));
            e.1 += 1;
        }
        seen
    };
    let (in_a, in_b) = (once(a), once(b));
    let mut pins: Vec<(usize, usize)> = in_a
        .iter()
        .filter(|(_, v)| v.1 == 1)
        .filter_map(|(g, v)| in_b.get(g).filter(|w| w.1 == 1).map(|w| (v.0, w.0)))
        .collect();
    pins.sort_unstable();
    // longest rising chain
    let mut best: Vec<usize> = Vec::new();
    let mut before = vec![usize::MAX; pins.len()];
    for i in 0..pins.len() {
        let at = best.partition_point(|&k| pins[k].1 < pins[i].1);
        if at > 0 {
            before[i] = best[at - 1];
        }
        if at == best.len() {
            best.push(i);
        } else {
            best[at] = i;
        }
    }
    let Some(&last) = best.last() else { return };
    let (mut chain, mut k) = (Vec::new(), last);
    while k != usize::MAX {
        chain.push(pins[k]);
        k = before[k];
    }
    chain.reverse();
    let (mut i, mut j) = (0, 0);
    for (x, y) in chain.into_iter().chain([(a.len(), b.len())]) {
        if x >= i && y >= j {
            if (x - i) * (y - j) <= 4_000_000 {
                align_part(&a[i..x], &b[j..y], a0 + i, b0 + j, map);
            }
            if x < a.len() {
                map[a0 + x] = Some((b0 + y) as u32);
            }
            (i, j) = (x + 1, y + 1);
        }
    }
}

/// 1.0 when two functions are the same, 0.0 when nothing matches.
pub fn likeness(map: &[Option<u32>], new_len: usize) -> f32 {
    let same = map.iter().flatten().count();
    2.0 * same as f32 / (map.len() + new_len).max(1) as f32
}
