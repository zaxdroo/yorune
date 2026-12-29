#!/usr/bin/env python3
"""Deeper offline checks: run the DLL's own code against the real game image, in an emulator.

Nothing is started, injected or controlled. Used by test_modules_26_71.py, or run directly.
"""
import bisect
import json
import mmap
import re
import struct

from capstone import CS_ARCH_X86, CS_MODE_64, Cs
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG
from unicorn import (UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_READ, UC_HOOK_MEM_UNMAPPED, UC_HOOK_MEM_WRITE,
                     UC_MODE_64, Uc, UcError, x86_const as x86)
from unicorn.x86_const import (UC_X86_REG_R8, UC_X86_REG_RAX, UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_RIP,
                               UC_X86_REG_RSP)

import check_modules_26_71 as check

md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True
BASE = check.BASE
MAP_GLOBAL = 0x1803B87B0          # the client's signature name -> address table
CREATE_HOOK = 0x180280500
HEAP, STACK_TOP, DONE = 0x2000000, 0x1F0000, 0x1F8000


class Game:
    """The installed Minecraft.Windows.exe: sections, function starts, instruction boundaries."""

    def __init__(self):
        handle = check.GAME.open("rb")
        d = self.d = mmap.mmap(handle.fileno(), 0, access=mmap.ACCESS_READ)
        pe = struct.unpack_from("<I", d, 0x3C)[0]
        count, opt = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
        self.base = struct.unpack_from("<Q", d, pe + 24 + 24)[0]
        self.size = struct.unpack_from("<I", d, pe + 24 + 56)[0]
        self.secs = {}
        for i in range(count):
            off = pe + 24 + opt + 40 * i
            self.secs[d[off:off + 8].rstrip(b"\0").decode()] = struct.unpack_from("<IIII", d, off + 8)
        vsize, _, _, raw = self.secs[".pdata"]
        entries = sorted(e for e in (struct.unpack_from("<III", d, raw + i) for i in range(0, vsize - 11, 12)) if e[0])
        self.starts = [e[0] for e in entries]
        self.entries = entries

    def off(self, rva):
        for vsize, vaddr, rsize, raw in self.secs.values():
            if vaddr <= rva < vaddr + rsize:
                return raw + rva - vaddr

    def read(self, rva, n):
        off = self.off(rva)
        return b"" if off is None else self.d[off:off + n]

    def function(self, rva):
        """(start, end) of the function holding rva, following chained unwind records to the real start."""
        i = bisect.bisect_right(self.starts, rva) - 1
        if i < 0 or rva >= self.entries[i][1]:
            return None
        start, end, unwind = self.entries[i]
        for _ in range(8):
            off = self.off(unwind)
            if off is None or not (self.d[off] >> 3) & 4:  # not chained
                break
            codes = self.d[off + 2]
            start, _, unwind = struct.unpack_from("<III", self.d, off + 4 + 2 * ((codes + 1) & ~1))
        return start, end

    def is_entry(self, rva):
        found = self.function(rva)
        if found:
            return found[0] == rva
        return self.read(rva - 1, 1) in (b"\xcc", b"\xc3")  # leaf function after padding or a return


def load_machine(dll, game):
    mu = Uc(UC_ARCH_X86, UC_MODE_64)
    mu.mem_map(BASE, 0x500000)
    for vsize, vaddr, rsize, raw in dll.secs.values():
        mu.mem_write(BASE + vaddr, dll.d[raw:raw + min(rsize, vsize)])
    mu.mem_map(game.base, (game.size + 0xFFFF) & ~0xFFFF)
    for vsize, vaddr, rsize, raw in game.secs.values():
        mu.mem_write(game.base + vaddr, game.d[raw:raw + min(rsize, vsize or rsize)])
    mu.mem_map(0, 0x10000)                     # gs: and tls slots read as zero
    mu.mem_map(0x100000, 0x100000)             # stack
    mu.mem_map(HEAP, 0x400000)
    return mu


MASK = 0xFFF                       # bucket mask of the stand-in table


def bucket_of(key):
    """MSVC std::hash of a 64-bit key (FNV-1a over its bytes), reduced to a bucket."""
    h = 0xCBF29CE484222325
    for byte in struct.pack("<Q", key):
        h = ((h ^ byte) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h & MASK


def fill_signature_map(mu, dll, values):
    """Write an MSVC unordered_map holding hash -> address, as the resolvers would."""
    head, table = HEAP + 0x300000, HEAP + 0x340000
    groups = {}
    for key, value in values:
        groups.setdefault(bucket_of(key), []).append((key, value))
    nodes, spans = [], {}
    for index, members in groups.items():
        first = len(nodes)
        nodes += members
        spans[index] = (first, len(nodes) - 1)
    at = [head + 0x40 * (i + 1) for i in range(len(nodes))]
    chain = [head] + at + [head]
    for i, (node, (key, value)) in enumerate(zip(at, nodes)):
        mu.mem_write(node, struct.pack("<QQQQ", chain[i + 2], chain[i], key, value))
    mu.mem_write(table, struct.pack("<QQ", head, head) * (MASK + 1))
    for index, (first, last) in spans.items():
        mu.mem_write(table + 16 * index, struct.pack("<QQ", at[first], at[last]))
    mu.mem_write(MAP_GLOBAL + 0x58, struct.pack("<Q", head))
    mu.mem_write(MAP_GLOBAL + 0x68, struct.pack("<Q", table))
    mu.mem_write(MAP_GLOBAL + 0x80, struct.pack("<Q", MASK))


def signature_values(game):
    manifest = json.loads(check.MANIFEST.read_text(encoding="utf-8"))
    return [(int(r["hash_key"], 16), game.base + int(r["mc_26_71_rva"], 16) if r["mc_26_71_rva"] else 0)
            for r in manifest["signature_resolvers"]]


def hook_targets(dll, game, values=None):
    """Run the hook setup routine and record what it asks MinHook to hook."""
    mu = load_machine(dll, game)
    fill_signature_map(mu, dll, values or signature_values(game))
    hooks, heap = [], [HEAP]

    def on_code(mu, address, size, _):
        first = bytes(mu.mem_read(address, 2))
        if first[0] not in (0xE8, 0xFF, 0x41, 0x48):
            return
        ins = next(md.disasm(bytes(mu.mem_read(address, size)), address))
        if ins.mnemonic != "call":
            return
        rcx, rdx = mu.reg_read(UC_X86_REG_RCX), mu.reg_read(UC_X86_REG_RDX)
        direct = int(ins.op_str, 16) if ins.op_str.startswith("0x") else 0
        result = 0
        if direct == CREATE_HOOK:
            hooks.append((rcx, rdx))
        elif direct == 0x1802BE4F0:                 # operator new
            result = heap[0]
            heap[0] += (rcx + 31) & ~15
        elif not direct:                            # import: IsBadReadPtr and friends
            result = 0 if game.base <= rcx < game.base + game.size else 1
        mu.reg_write(UC_X86_REG_RAX, result)
        mu.reg_write(UC_X86_REG_RIP, address + size)

    def on_unmapped(mu, access, address, size, value, _):
        mu.mem_map(address & ~0xFFFF, 0x20000)
        return True

    start, end = dll.func(check.HOOKS_INIT)
    mu.hook_add(UC_HOOK_CODE, on_code, begin=start, end=end - 1)
    mu.hook_add(UC_HOOK_MEM_UNMAPPED, on_unmapped)
    mu.reg_write(UC_X86_REG_RSP, STACK_TOP - 8)
    mu.mem_write(STACK_TOP - 8, struct.pack("<Q", DONE))
    try:
        mu.emu_start(start, DONE, count=3_000_000)
        stopped = None
    except UcError as error:
        stopped = f"{error} at {mu.reg_read(UC_X86_REG_RIP):#x}"
    hook_targets.memory = mu                    # what the client's variables hold after setup
    if mu.reg_read(UC_X86_REG_RIP) != DONE and not stopped:
        stopped = f"did not finish, at {mu.reg_read(UC_X86_REG_RIP):#x}"
    return hooks, stopped


def check_hooks(dll, game, values=None):
    dump = json.loads(check.DUMP.read_text(encoding="utf-8"))
    numbers = {int(h["detour_va"], 16): h["hook_idx"] for h in dump["hooks_init_75"]}
    hooks, stopped = hook_targets(dll, game, values)
    bad, seen = [], {}
    for target, detour in hooks:
        rva = target - game.base
        name = f"hook {numbers.get(detour, '?')} (handler {detour:#x})"
        if not 0 <= rva < game.size:
            bad.append(f"{name}: target {target:#x} is outside the game")
        elif not game.is_entry(rva):
            found = game.function(rva)
            inside = f", {rva - found[0]:#x} bytes into the function at {found[0]:#x}" if found else ""
            bad.append(f"{name}: target {rva:#x} is not the start of a function{inside}")
        elif seen.setdefault(rva, detour) != detour:
            bad.append(f"{name}: target {rva:#x} is already hooked by another handler")
    return hooks, bad, stopped


NOP, PATCH, SAVE, READ = 0x180002C40, 0x180002D70, 0x180002E10, 0x180002CD0
REAL_CALLS = (0x1802F5520, 0x1802F5BD0)       # memcpy, memset: run them
CONDITIONAL = {"ja", "jae", "jb", "jbe", "je", "jne", "jg", "jge", "jl", "jle", "js", "jns", "jo", "jno", "jp", "jnp"}


class PathRunner:
    """Runs one DLL function down every branch and records what it does to the game image."""

    def __init__(self, dll, game):
        self.dll, self.game = dll, game
        self.mu = load_machine(dll, game)
        fill_signature_map(self.mu, dll, signature_values(game))
        self.getters = {}          # lookup function -> address it returns
        self.patches, self.calls, self.reads = {}, {}, {}
        self.saved = set()
        self.journal, self.pc, self.func = [], 0, 0
        self.pending, self.copies = None, HEAP + 0x100000
        self.fake = HEAP + 0x200000
        self.mu.hook_add(UC_HOOK_MEM_WRITE, self.on_write)
        self.mu.hook_add(UC_HOOK_MEM_READ, self.on_read, begin=game.base, end=game.base + game.size - 1)
        self.mu.hook_add(UC_HOOK_MEM_UNMAPPED, self.on_unmapped)
        self.decoded = {}

    def table(self, values):
        fill_signature_map(self.mu, self.dll, values)

    def on_unmapped(self, mu, access, address, size, value, _):
        try:
            mu.mem_map(address & ~0xFFFF, 0x20000)
        except UcError:
            return False
        return True

    def on_write(self, mu, access, address, size, value, _):
        self.journal.append((address, bytes(mu.mem_read(address, size))))
        rva = address - self.game.base
        if 0 <= rva < self.game.size:
            data = (value & ((1 << 8 * min(size, 8)) - 1)).to_bytes(size, "little")
            if self.pending and self.pending[0] + len(self.pending[1]) == rva:
                self.pending[1] += data
            else:
                self.flush()
                self.pending = [rva, bytearray(data)]

    def flush(self):
        if self.pending:
            rva, data = self.pending
            self.patches.setdefault((rva, len(data)), {}).setdefault(bytes(data), self.func)
            self.pending = None

    def on_read(self, mu, access, address, size, value, _):
        if BASE <= self.pc < BASE + 0x500000:
            self.reads.setdefault((address - self.game.base, size), self.func)

    def decode(self, address):
        if address not in self.decoded:
            self.decoded[address] = next(md.disasm(bytes(self.mu.mem_read(address, 15)), address), None)
        return self.decoded[address]

    def constant(self, address):
        """True for bytes fixed by the code itself (stack or .rdata), not ones saved while running."""
        vsize, vaddr = self.dll.secs[".rdata"][:2]
        return 0x100000 <= address < 0x200000 or BASE + vaddr <= address < BASE + vaddr + vsize

    def put(self, address, data):
        self.journal.append((address, bytes(self.mu.mem_read(address, len(data)))))
        self.mu.mem_write(address, data)

    def helper(self, target, rcx, rdx, r8):
        """Stand in for the client's byte helpers. Returns the value they leave in rax."""
        length = (rdx if target in (NOP, SAVE) else r8) & 0xFFFFFFFF
        if not rcx or not 0 < length <= 64:
            return 0
        rva = rcx - self.game.base
        inside = 0 <= rva < self.game.size
        if target == SAVE and inside:
            self.saved.add(rva)
            self.copies += 64
            self.put(self.copies, self.game.read(rva, length))
            return self.copies
        if target == READ and inside and rdx:
            self.saved.add(rva)
            self.put(rdx, self.game.read(rva, length))
        elif target == NOP and inside:
            self.patches.setdefault((rva, length), {}).setdefault(b"\x90" * length, self.func)
        elif target == PATCH and inside and rdx:
            if self.constant(rdx):
                self.patches.setdefault((rva, length), {}).setdefault(bytes(self.mu.mem_read(rdx, length)), self.func)
            else:
                self.saved.add(rva)
        return 0

    def run(self, func, budget=6000):
        mu = self.mu
        self.func = func
        start, end = self.dll.func(func)
        for reg in (UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_R8):
            mu.reg_write(reg, self.fake)
        mu.reg_write(UC_X86_REG_RSP, STACK_TOP - 0x2008)
        mark_all = len(self.journal)
        todo, visits, at = [], {}, start
        previous = None
        while budget:
            budget -= 1
            visits[at] = visits.get(at, 0) + 1
            ins = self.decode(at) if start <= at < end or at in self.inner else None
            if ins is None or visits[at] > 3 or ins.mnemonic in ("ret", "int3", "ud2"):
                if not todo:
                    break
                self.flush()
                at, context, mark = todo.pop()
                self.undo(mark)
                mu.context_restore(context)
                continue
            self.pc = at
            nxt = at + ins.size
            if not 0x110000 <= mu.reg_read(UC_X86_REG_RSP) < STACK_TOP:  # a path that lost its stack
                at = 0
                continue
            if ins.mnemonic == "call" or ins.mnemonic == "jmp" and ins.operands[0].type == X86_OP_IMM \
                    and not start <= ins.operands[0].imm < end and at not in self.inner:
                at = self.call(ins, nxt)
                continue
            mu.reg_write(UC_X86_REG_RIP, at)
            try:
                mu.emu_start(at, BASE + 0x4FFFFF, count=1)
            except UcError:
                at = 0
                continue
            after = mu.reg_read(UC_X86_REG_RIP)
            # never guess at the lookup's own "is this the entry?" test: that would hand out a neighbour's address
            lookup = previous is not None and previous.mnemonic == "cmp" and "+ 0x10]" in previous.op_str
            previous = ins
            if ins.mnemonic in CONDITIONAL and not lookup:
                other = ins.operands[0].imm if after == nxt else nxt
                if visits.get(other, 0) < 2:
                    todo.append((other, mu.context_save(), len(self.journal)))
            at = after
        self.flush()
        self.undo(mark_all, keep_globals=True)

    inner = frozenset()

    def undo(self, mark, keep_globals=False):
        vsize, vaddr = self.dll.secs[".data"][:2]
        while len(self.journal) > mark:
            address, old = self.journal.pop()
            if keep_globals and BASE + vaddr <= address < BASE + vaddr + vsize:
                value = struct.unpack("<Q", bytes(self.mu.mem_read(address & ~7, 8)))[0]
                if self.game.base <= value < self.game.base + self.game.size:
                    continue  # a recovered address stored for later: keep it for the next function
            self.mu.mem_write(address, old)

    def call(self, ins, nxt):
        mu = self.mu
        op = ins.operands[0]
        rcx, rdx, r8 = (mu.reg_read(r) for r in (UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_R8))
        target = None
        if op.type == X86_OP_IMM:
            target = op.imm
        elif op.type == X86_OP_REG:
            name = md.reg_name(op.reg)
            target = mu.reg_read(getattr(x86, "UC_X86_REG_" + name.upper()))
        elif op.type == X86_OP_MEM and md.reg_name(op.mem.base) == "rip":
            target = struct.unpack("<Q", bytes(mu.mem_read(nxt + op.mem.disp, 8)))[0]
        if target is not None and self.game.base <= target < self.game.base + self.game.size:
            self.calls.setdefault(target - self.game.base, self.func)
        into_game = 0 <= rcx - self.game.base < self.game.size
        if target in REAL_CALLS and into_game:  # memcpy or memset aimed at the game
            if target == REAL_CALLS[0]:
                self.helper(PATCH, rcx, rdx, r8)
            elif 0 < r8 <= 64:
                self.patches.setdefault((rcx - self.game.base, r8), {}).setdefault(bytes([rdx & 0xFF]) * r8, self.func)
            return nxt
        if target in self.getters:  # answer the cached lookup directly
            mu.reg_write(UC_X86_REG_RAX, self.getters[target])
            return nxt
        if target == REAL_CALLS[0] and 0 < r8 <= 0x10000 and rcx and rdx:
            self.put(rcx, bytes(mu.mem_read(rdx, r8)))
            mu.reg_write(UC_X86_REG_RAX, rcx)
            return nxt
        if target == REAL_CALLS[1] and 0 < r8 <= 0x10000 and rcx:
            self.put(rcx, bytes([rdx & 0xFF]) * r8)
            mu.reg_write(UC_X86_REG_RAX, rcx)
            return nxt

        result = self.helper(target, rcx, rdx, r8) if target in (NOP, PATCH, SAVE, READ) else self.fake
        following = self.decode(nxt)
        if following is None or (following.mnemonic, following.op_str) != ("sub", "rsp, rax"):  # keep __chkstk's size
            mu.reg_write(UC_X86_REG_RAX, result)
        return nxt if ins.mnemonic == "call" else 0


def layout(game, rva):
    """Instructions of the game function holding rva, as {start: instruction}."""
    found = game.function(rva)
    if not found:
        return {}
    start = found[0]
    end = game.function(rva)[1]
    return {i.address: i for i in md.disasm(game.read(start, end - start), start)}


def containing(instructions, rva):
    for address, ins in instructions.items():
        if address <= rva < address + ins.size:
            return ins


def check_game_use(dll, game, values=None):
    """Run every function that consumes a recovered address and judge what it does with it."""
    dump = json.loads(check.DUMP.read_text(encoding="utf-8"))
    runner = PathRunner(dll, game)
    consumers = set()
    values = values or signature_values(game)
    values_by_hash = dict(values)
    runner.table(values)
    values = values_by_hash
    for sig in dump["signatures"]:
        for use in sig["all_uses"]:
            func = dll.func(int(use["enclosing_fn"], 16))
            if func[0] == check.HOOKS_INIT:
                continue
            if func[1] - func[0] <= 160:     # the small cached-lookup getter
                runner.getters[func[0]] = values[int(sig["hash_key"], 16)]
                consumers |= dll.called_by.get(func[0], set())
            else:
                consumers.add(func[0])
    for helper in (NOP, PATCH, SAVE):
        consumers |= dll.called_by.get(helper, set())
    consumers.discard(check.HOOKS_INIT)
    for _ in range(2):                        # second round sees globals filled by the first
        for func in sorted(consumers):
            runner.run(func)

    code = game.secs[".text"]
    in_code = lambda rva: code[1] <= rva < code[1] + code[0]
    findings = []
    for rva, func in sorted(runner.calls.items()):
        if not game.is_entry(rva):
            findings.append((func, f"calls {rva:#x}, which is not the start of a function"))
    for (rva, size), variants in sorted(runner.patches.items()):
        if not in_code(rva):
            continue
        ins = layout(game, rva)
        first, last = containing(ins, rva), containing(ins, rva + size - 1)
        inside_field = first is not None and first is last and rva > first.address
        if first is None or last is None or not inside_field and (
                first.address != rva or last.address + last.size != rva + size):
            findings.append((variants[next(iter(variants))], f"patches {size} bytes at {rva:#x}, cutting through an instruction"))
        original = game.read(rva, size)
        if len(variants) > 1 and original not in variants and rva not in runner.saved:
            written = " / ".join(sorted(v.hex() for v in variants))
            findings.append((variants[next(iter(variants))],
                             f"restores the wrong bytes at {rva:#x}: game has {original.hex()}, DLL writes {written}"))
    for (rva, size), func in sorted(runner.reads.items()):
        if not in_code(rva) or size < 4:
            continue
        ins = containing(layout(game, rva), rva)
        if ins is None:
            continue
        offset = rva - ins.address
        fields = {o for o, width in ((ins.disp_offset, ins.disp_size), (ins.imm_offset, ins.imm_size)) if o and width == size}
        if offset not in fields:  # a number the client reads out of code must be that instruction's operand
            findings.append((func, f"reads {size} bytes at {rva:#x}, not an operand of '{ins.mnemonic} {ins.op_str}'"))
    stats = dict(functions=len(consumers), calls=len(runner.calls), patch_sites=len(runner.patches),
                 reads=len(runner.reads))
    return findings, stats


GLOBALS = {0x1803BA1D0: "ClientInstance", 0x1803BA1C8: "MinecraftGame"}
VOLATILE = ("rax", "rcx", "rdx", "r8", "r9", "r10", "r11")


def moved_offsets():
    """Offsets that are different on 26.71, per object: before (read from the original client) -> now."""
    import patch_yorune_26_71 as port
    original = check.Dll(check.ROOT / "original_client.dll")
    dump = json.loads(check.DUMP.read_text(encoding="utf-8"))
    at = lambda off: struct.unpack_from("<i", original.d, off)[0]
    moved = {"ClientInstance": {}, "MinecraftGame": {}, "ClientInstance vtable": {}}
    for site in dump["client_instance_member_access_sites"]:
        moved["ClientInstance"][at(int(site["disp_file_off"], 16))] = int(site["member_offset"], 16)
    for site in dump["client_instance_getlocalplayer_patch_sites"]:
        moved["ClientInstance vtable"][at(int(site["disp_file_off"], 16))] = 0x68
    for va, now, label in port.CURRENT_NUMBERS:
        for name in ("ClientInstance", "MinecraftGame"):
            if label.startswith(name + "::") and "vtable" not in label:
                off = original.off(va)
                before = at(off + port.find_number(md, original.d[off:off + 15], va)[0])
                if before != now:
                    moved[name].setdefault(before, now)
    return moved


def wide(reg):
    name = md.reg_name(reg)
    if name is None:
        return None
    if name[0] == "r" and name[1:2].isdigit():
        return name.rstrip("dwb")
    return "r" + name[1:] if name[0] == "e" else name


def old_offset_uses(dll, moved, untouched):
    """Follow the two root objects through the code; return accesses at a pre-move offset."""
    cache, hits, done = {}, {}, set()

    def body(func):
        if func not in cache:
            start, end = dll.func(func)
            cache[func] = {i.address: i for i in md.disasm(dll.d[dll.off(start):dll.off(start) + end - start], start)}
        return cache[func]

    def walk(func, start_state, depth):
        code, todo, seen = body(func), [(func, start_state)], set()
        while todo and len(seen) < 4000:
            at, state = todo.pop()
            while at in code and len(seen) < 4000:
                mark = (at, frozenset(state.items()))
                if mark in seen:
                    break
                seen.add(mark)
                i = code[at]
                m, ops, nxt = i.mnemonic, i.operands, at + i.size
                for op in ops:
                    if op.type == X86_OP_MEM and op.mem.base and m != "lea":
                        kind = state.get(wide(op.mem.base))
                        if kind and op.mem.disp in moved.get(kind, {}) and not op.mem.index and untouched(i):
                            hits[at] = (func, kind, op.mem.disp, moved[kind][op.mem.disp], f"{m} {i.op_str}")
                if m == "call":
                    if ops[0].type == X86_OP_IMM and depth < 2:
                        passed = {r: state[r] for r in ("rcx", "rdx", "r8", "r9") if r in state}
                        target = ops[0].imm
                        key = (target, tuple(sorted(passed.items())))
                        if passed and key not in done and dll.func(target)[0] == target:
                            done.add(key)
                            walk(target, passed, depth + 1)
                    for reg in VOLATILE:
                        state.pop(reg, None)
                elif m == "jmp":
                    if ops[0].type != X86_OP_IMM:
                        break
                    at = ops[0].imm
                    continue
                elif m.startswith("j"):
                    todo.append((ops[0].imm, dict(state)))
                elif m in ("ret", "int3"):
                    break
                elif ops and ops[0].type == X86_OP_REG and m not in ("cmp", "test", "push"):
                    new = None
                    if m == "mov" and ops[1].type == X86_OP_REG:
                        new = state.get(wide(ops[1].reg))
                    elif m == "mov" and ops[1].type == X86_OP_MEM and ops[1].mem.base:
                        base = wide(ops[1].mem.base)
                        if base == "rip":
                            new = GLOBALS.get(nxt + ops[1].mem.disp)
                        elif ops[1].mem.disp == 0 and state.get(base) == "ClientInstance":
                            new = "ClientInstance vtable"
                    if new:
                        state[wide(ops[0].reg)] = new
                    else:
                        state.pop(wide(ops[0].reg), None)
                at = nxt

    for func in sorted(readers(dll, set(GLOBALS))):
        walk(func, {}, 0)
    return hits


def readers(dll, targets):
    size = dll.tend - dll.tstart
    code = dll.d[dll.off(dll.tstart):dll.off(dll.tstart) + size]
    found = set()
    for m in re.finditer(rb"(?=([\x48\x4c]\x8b[\x05\x0d\x15\x1d\x25\x2d\x35\x3d])(....))", code, re.S):
        at = dll.tstart + m.start()
        if at + 7 + struct.unpack("<i", m.group(2))[0] in targets:
            found.add(dll.func(at)[0])
    return found


def computed_offsets(dll, moved, untouched):
    """Old offsets added to an object's address (add rcx, 0x420 or mov r9d, 0x260; add r9, [object]), not used directly."""
    size = dll.tend - dll.tstart
    code = dll.d[dll.off(dll.tstart):dll.off(dll.tstart) + size]
    adds = {dll.func(dll.tstart + m.start())[0] for m in re.finditer(rb"[\x48\x4c]\x03[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]", code)}
    hits = {}
    for func in readers(dll, set(GLOBALS)) | adds:
        start, end = dll.func(func)
        numbers, objects = {}, {}
        for i in md.disasm(dll.d[dll.off(start):dll.off(start) + end - start], start):
            ops = i.operands
            if i.mnemonic == "call":
                numbers.clear()
                objects.clear()
            if len(ops) < 2 or ops[0].type != X86_OP_REG:
                continue
            reg, src, kind = wide(ops[0].reg), ops[1], None
            if src.type == X86_OP_MEM and src.mem.base and md.reg_name(src.mem.base) == "rip":
                kind = GLOBALS.get(i.address + i.size + src.mem.disp)
            other = wide(src.reg) if src.type == X86_OP_REG else None
            hit = None
            if i.mnemonic == "add":
                if kind and reg in numbers:
                    hit = kind, *numbers[reg]
                elif reg in objects and other in numbers:
                    hit = objects[reg], *numbers[other]
                elif reg in numbers and other in objects:
                    hit = objects[other], *numbers[reg]
                elif reg in objects and src.type == X86_OP_IMM:
                    hit = objects[reg], src.imm, i
            elif i.mnemonic == "lea" and src.mem.base and not src.mem.index and wide(src.mem.base) in objects:
                hit = objects[wide(src.mem.base)], src.mem.disp, i
            if hit and hit[1] in moved.get(hit[0], {}) and untouched(hit[2]):
                hits[hit[2].address] = (func, hit[0], hit[1], moved[hit[0]][hit[1]], f"{hit[2].mnemonic} {hit[2].op_str}")
            numbers.pop(reg, None)
            objects.pop(reg, None)
            if i.mnemonic == "mov":
                if kind:
                    objects[reg] = kind
                elif src.type == X86_OP_IMM:
                    numbers[reg] = src.imm, i
                elif other in objects:
                    objects[reg] = objects[other]
    return hits


def check_offsets(dll):
    original = check.Dll(check.ROOT / "original_client.dll")
    same = lambda i: original.d[original.off(i.address):original.off(i.address) + i.size] == bytes(i.bytes)
    moved = moved_offsets()
    everything = lambda i: True
    return ({**old_offset_uses(dll, moved, same), **computed_offsets(dll, moved, same)},
            {**old_offset_uses(original, moved, everything), **computed_offsets(original, moved, everything)})


def self_test(dll, game):
    """Plant known-bad addresses and make sure each check notices. A check that stays quiet is useless."""
    dump = json.loads(check.DUMP.read_text(encoding="utf-8"))
    good = signature_values(game)
    keys = {int(s["hash_key"], 16): s["idx"] for s in dump["signatures"]}

    def planted(changes):
        return [(key, changes[keys[key]](value) if keys[key] in changes and value else value) for key, value in good]

    hooked = next(h["sig_idx"] for h in dump["hooks_init_75"] if h["target_kind"] == "direct_sig"
                  and good[h["sig_idx"]][1])
    _, hook_bad, _ = check_hooks(dll, game, planted({hooked: lambda v: v + 5}))
    patch_bad, _ = check_game_use(dll, game, planted({103: lambda v: v + 1}))          # Swing patches here
    read_bad, _ = check_game_use(dll, game, planted({88: lambda v: v + 0x40, 102: lambda v: v + 0x40}))
    return {"hook into the middle of a function": bool(hook_bad),
            "patch cutting through an instruction": any("cutting" in w for _, w in patch_bad),
            "data read from the wrong instruction": any("reads" in w for _, w in read_bad)}


def main():
    dll, game = check.Dll(check.ROOT / "Yorune_26_71.dll"), Game()
    hooks, bad, stopped = check_hooks(dll, game)
    print(f"\n== Hooks placed by the DLL ({len(hooks)}); wrong targets ({len(bad)}) ==")
    print("\n".join(bad) or "none")
    if stopped:
        print("hook setup emulation stopped early:", stopped)

    findings, stats = check_game_use(dll, game)
    print(f"\n== Use of recovered addresses: {stats} ==")
    for func, what in findings:
        names, via = dll.users(func, {})
        print(f"  [{', '.join(sorted(names)) or hex(func)}] {what}")
    if not findings:
        print("none")

    missed, before = check_offsets(dll)
    print(f"\n== Outdated offsets: {len(before)} uses traced in the unported DLL, {len(missed)} still not updated ==")
    for at, (func, kind, old, new, text) in sorted(missed.items()):
        names, via = dll.users(func, {})
        print(f"  {at:#x} [{', '.join(sorted(names)[:4]) or hex(func)}] {kind} {old:#x} (now {new:#x}): {text}")

    print("\n== Self-test: planted mistakes caught ==")
    for name, caught in self_test(dll, game).items():
        print(f"  {'yes' if caught else 'NO'}  {name}")


if __name__ == "__main__":
    main()
