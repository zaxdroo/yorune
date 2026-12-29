#!/usr/bin/env python3
"""Offline crash test for the built DLL: missing addresses here, wrong addresses and outdated
offsets in deep_checks_26_71.py.

Usage: py test_modules_26_71.py
A signature that was not recovered resolves to 0. This follows that 0 from every lookup through
branches, called functions and stored variables, and reports each place where the client would call
or read it. It runs offline: it does not start, inject into or control the game.
"""
import json
import re
import struct
import sys

from capstone import CS_ARCH_X86, CS_MODE_64, Cs
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG

import check_modules_26_71 as check

md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True
VOLATILE = ("rax", "rcx", "rdx", "r8", "r9", "r10", "r11")
ARGS = ("rcx", "rdx", "r8", "r9")
JUMP_IF_ZERO, JUMP_IF_NOT_ZERO = ("je",), ("jne",)


def full(reg):
    """eax -> rax, r8d -> r8, so partial registers share one slot."""
    name = md.reg_name(reg)
    if name is None:
        return None
    if name[0] == "r" and name[1:2].isdigit():
        return name.rstrip("dwb")
    short = {"al": "rax", "bl": "rbx", "cl": "rcx", "dl": "rdx", "sil": "rsi", "dil": "rdi", "bpl": "rbp"}
    if name in short:
        return short[name]
    core = name[1:] if name[0] in "er" else name
    return {"ax": "rax", "bx": "rbx", "cx": "rcx", "dx": "rdx", "si": "rsi", "di": "rdi", "bp": "rbp",
            "sp": "rsp", "ip": "rip"}.get(core, name)


class Explorer:
    def __init__(self, dll):
        self.dll = dll
        self.cache = {}
        self.getters = set()
        self.origin = None
        self.faults = {}          # getter-independent: address -> description
        self.null_globals = set()
        self.api_args = set()

    def insns(self, func):
        if func not in self.cache:
            start, end = self.dll.func(func)
            off = self.dll.off(start)
            self.cache[func] = {i.address: i for i in md.disasm(self.dll.d[off:off + end - start], start)}
        return self.cache[func]

    def key(self, insn, op):
        """Name of a memory slot: a global, or a base register plus displacement."""
        base = full(op.mem.base) if op.mem.base else None
        if base == "rip":
            return ("g", insn.address + insn.size + op.mem.disp)
        if base in ("rsp", "rbp") and not op.mem.index:
            return (base, op.mem.disp)
        return None

    def run(self, func, start, nulls, depth=0, seen_calls=frozenset()):
        """Walk every path from start. nulls maps register or slot -> offset from the missing address.
        Returns what the function hands back when that is the same on every path, else None."""
        results = set()
        body = self.insns(func)
        todo = [(start, dict(nulls), None, False)]
        seen, steps = set(), 0
        while todo and steps < 6000:
            at, state, zero_flag, after_null = todo.pop()
            while at in body and steps < 6000:
                mark = (at, frozenset(state.items()), zero_flag)
                if mark in seen:
                    break
                seen.add(mark)
                steps += 1
                i = body[at]
                m, ops, nxt = i.mnemonic, i.operands, at + i.size
                if m != "lea" and not m.startswith("nop"):
                    for op in ops:
                        if op.type == X86_OP_MEM and op.mem.base and full(op.mem.base) in state:
                            self.faults[self.origin[1] or at] = (self.origin[0], f"reads or writes through it: {m} {i.op_str}")
                            state.pop(full(op.mem.base))

                if m == "call":
                    result = self.call(func, i, state, depth, seen_calls)
                    for reg in VOLATILE:
                        state.pop(reg, None)
                    if result is not None:   # a helper that passes the missing address on
                        state["rax"] = result
                    if ops[0].type == X86_OP_IMM and ops[0].imm in self.getters:
                        state["rax"] = 0
                    zero_flag = None
                elif m == "jmp":
                    if ops[0].type != X86_OP_IMM:
                        if ops[0].type == X86_OP_REG and full(ops[0].reg) in state:
                            self.faults[self.origin[1] or at] = (self.origin[0], f"jumps to it: {i.op_str}")
                        break
                    if ops[0].imm not in body:  # tail call
                        results.add(self.call(func, i, state, depth, seen_calls))
                        break
                    at = ops[0].imm
                    continue
                elif m.startswith("j"):
                    target = ops[0].imm
                    if zero_flag is not None and m in JUMP_IF_ZERO + JUMP_IF_NOT_ZERO:
                        after_null = True
                        at = target if zero_flag == (m in JUMP_IF_ZERO) else nxt
                        continue
                    todo.append((target, dict(state), zero_flag, after_null))
                elif m in ("ret", "int3", "ud2"):
                    if m == "ret":
                        results.add(state.get("rax"))
                    break
                elif m in ("test", "cmp"):
                    a, b = ops
                    zero_flag = None
                    value = self.value(i, a, state)
                    against_zero = (m == "test" and a.type == b.type == X86_OP_REG and a.reg == b.reg) or \
                                   (m == "cmp" and b.type == X86_OP_IMM and b.imm == 0)
                    if value is not None and against_zero:
                        zero_flag = value == 0
                elif ops:
                    self.assign(i, m, ops, state, after_null)
                    if m not in ("mov", "lea", "movsxd", "movzx", "movups", "movaps", "movdqu"):
                        zero_flag = None
                at = nxt
        return results.pop() if len(results) == 1 and not todo else None

    def value(self, insn, op, state):
        if op.type == X86_OP_REG:
            return state.get(full(op.reg))
        if op.type == X86_OP_MEM:
            return state.get(self.key(insn, op))
        return None

    def assign(self, i, m, ops, state, after_null):
        dst = ops[0]
        slot = full(dst.reg) if dst.type == X86_OP_REG else self.key(i, dst) if dst.type == X86_OP_MEM else None
        if slot is None or m.startswith("push"):
            return
        new = None
        if m in ("mov", "movsxd") and len(ops) == 2:
            new = self.value(i, ops[1], state)
        elif m == "lea":
            mem = ops[1].mem
            if mem.base and full(mem.base) in state and not mem.index:
                new = state[full(mem.base)] + mem.disp
        elif m in ("add", "sub") and len(ops) == 2 and slot in state and ops[1].type == X86_OP_IMM:
            new = state[slot] + (ops[1].imm if m == "add" else -ops[1].imm)
        elif m == "xor" and ops[1].type == X86_OP_REG and dst.type == X86_OP_REG and dst.reg == ops[1].reg:
            new = 0 if after_null else None  # "xor eax, eax" on the failed-lookup branch
        if new is None:
            state.pop(slot, None)
        else:
            state[slot] = new
            if isinstance(slot, tuple) and slot[0] == "g":
                self.null_globals.add(slot[1])

    def call(self, func, i, state, depth, seen_calls):
        op = i.operands[0]
        if self.value(i, op, state) is not None:
            self.faults[self.origin[1] or i.address] = (self.origin[0], f"calls it: {i.mnemonic} {i.op_str}")
            return
        passed = {reg: state[reg] for reg in ARGS if reg in state}
        if not passed:
            return
        if op.type != X86_OP_IMM:
            self.api_args.add((i.address, f"{i.mnemonic} {i.op_str}"))
            return
        target = op.imm
        mark = (target, tuple(sorted(passed.items())))
        if depth < 3 and mark not in seen_calls and self.dll.func(target)[0] == target:
            outer = self.origin
            if outer[1] is None:
                self.origin = (func, i.address)
            result = self.run(target, target, passed, depth + 1, seen_calls | {mark})
            self.origin = outer
            return result

    def test(self, func, nulls):
        self.origin = (func, None)
        self.run(func, func, nulls)


def readers(dll, targets):
    """Functions that load or call through one of these variables."""
    if not targets:
        return set()
    size = dll.tend - dll.tstart
    code = dll.d[dll.off(dll.tstart):dll.off(dll.tstart) + size]
    found = set()
    for m in re.finditer(rb"(?=([\x48\x4c]\x8b[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]|\xff[\x15\x25])(....))", code, re.S):
        at = dll.tstart + m.start()
        if at + len(m.group(1)) + 4 + struct.unpack("<i", m.group(2))[0] in targets:
            found.add(dll.func(at)[0])
    return found


def missing_hooks(dll, hooks):
    """Hooks that setup never created leave a null variable; find code that uses one anyway."""
    import deep_checks_26_71 as deep
    deep.hook_targets(dll, deep.Game())
    start, end = dll.func(check.HOOKS_INIT)
    code = dll.d[dll.off(start):dll.off(start) + end - start]
    vsize, vaddr = dll.secs[".data"][:2]
    stored = set()
    for m in re.finditer(rb"(?=[\x48\x4c]\x89[\x05\x0d\x15\x1d\x25\x2d\x35\x3d](....))", code, re.S):
        slot = start + m.start() + 7 + struct.unpack("<i", m.group(1))[0]
        if check.BASE + vaddr <= slot < check.BASE + vaddr + vsize:
            stored.add(slot)
    null = {s for s in stored if not any(deep.hook_targets.memory.mem_read(s, 8))}
    ex = Explorer(dll)
    for func in sorted(readers(dll, null)):
        if func != check.HOOKS_INIT and func not in hooks:    # a hook's own handler never runs without it
            ex.test(func, {("g", s): 0 for s in null})
    print(f"\n== Hooks never created: {len(null)}; code that would crash using one ({len(ex.faults)}) ==")
    for at, (func, what) in sorted(ex.faults.items()):
        print(f"  {at:#x}  [{', '.join(sorted(dll.users(func, hooks)[0])) or hex(func)}]  {what}")
    if not ex.faults:
        print("none")


def main():
    dll = check.Dll(check.ROOT / "Yorune_26_71.dll")
    dump = json.loads(check.DUMP.read_text(encoding="utf-8"))
    manifest = json.loads(check.MANIFEST.read_text(encoding="utf-8"))
    missing = [r["sig_idx"] for r in manifest["signature_resolvers"] if not r["mc_26_71_rva"]]
    hooks = {int(h["detour_va"], 16): h["hook_idx"] for h in dump["hooks_init_75"]}

    crashes, safe, tested = {}, [], 0
    for idx in missing:
        sites = []
        for use in dump["signatures"][idx]["all_uses"]:
            getter = dll.func(int(use["enclosing_fn"], 16))[0]
            if getter == check.HOOKS_INIT:
                continue
            sites.append(getter)
        if not sites:
            continue
        tested += 1
        ex = Explorer(dll)
        ex.getters = set(sites)
        for caller in sorted(set().union(*(dll.called_by.get(g, ()) for g in ex.getters))):
            ex.test(caller, {})
        # second pass: other code that reads a variable which now holds the missing address
        vsize, vaddr = dll.secs[".data"][:2]
        stored = {g for g in ex.null_globals if check.BASE + vaddr <= g < check.BASE + vaddr + vsize}
        for func in sorted(readers(dll, stored)):
            ex.test(func, {("g", g): 0 for g in stored})
        if ex.faults:
            crashes[idx] = ex.faults
        else:
            safe.append(idx)

    print(f"Missing signatures: {len(missing)}; used outside hook setup: {tested}")
    print(f"\n== Would crash when reached ({len(crashes)} signatures) ==")
    broken_modules = set()
    for idx, faults in crashes.items():
        print(f"\nSignature #{idx}")
        for at, (func, what) in sorted(faults.items()):
            names, via = dll.users(func, hooks)
            broken_modules |= names
            where = ", ".join(sorted(names)) or (f"hooks {sorted(via)}" if via else "no module identified")
            print(f"  {at:#x}  [{where}]  {what}")
    print(f"\n== Handled without a crash ({len(safe)} signatures) ==")
    print(", ".join(f"#{i}" for i in safe) or "none")
    print(f"\n== Modules with a crash path ({len(broken_modules)}) ==")
    print(", ".join(sorted(broken_modules)) or "none")

    missing_hooks(dll, hooks)
    if "--quick" in sys.argv:
        return
    import deep_checks_26_71  # wrong addresses and outdated offsets
    deep_checks_26_71.main()


if __name__ == "__main__":
    main()
