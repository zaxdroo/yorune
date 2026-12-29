#!/usr/bin/env python3
"""What the modules do with the game's objects: every virtual call and field access on the player,
other actors, the game mode and the level.

Usage: py audit_objects_26_71.py [--sites Class 0xOFFSET]
Offline: it reads Yorune_26_71.dll only. It follows object pointers from the places the client gets
them (module callbacks, globals, its own getters) and lists what is done with each. Check the lists
against the class tables in decompiler\\output\\classes.
"""
import argparse

from capstone import CS_ARCH_X86, CS_MODE_64, Cs
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG

import check_modules_26_71 as check

md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True
VOLATILE = ("rax", "rcx", "rdx", "r8", "r9", "r10", "r11")
ARGS = ("rcx", "rdx", "r8", "r9")
GLOBALS = {0x1803BA1D8: "LocalPlayer", 0x1803BA1D0: "ClientInstance", 0x1803BA1C8: "MinecraftGame"}
ON_TICK, ON_ATTACK = 0x40, 0x68                  # the module's own virtual table
# The client's shared getters and helpers that take an actor in rcx (see COMPANION_DISP32_PATCHES).
TAKES_ACTOR = {0x1800570E0: "Actor", 0x18007A7A0: "Actor", 0x18007A7B0: "Actor", 0x18007A7C0: "Actor",
               0x18007A7D0: "Player", 0x18007A7E0: "Player", 0x18007A9E0: "Player", 0x180079A30: "Actor",
               0x1800012F0: "Actor"}
PLAYERS = ("LocalPlayer", "Player", "Actor")
# Values that moved on 26.71: (kind, old) -> new
MOVED = {("field", 0x128): 0x150, ("field", 0x198): 0x1C0, ("field", 0x19C): 0x1C4, ("field", 0x1C8): 0x1F0,
         ("field", 0x1D8): 0x200, ("field", 0x210): 0x240, ("field", 0x218): 0x248, ("field", 0x220): 0x250,
         ("field", 0x228): 0x258, ("field", 0x269): 0x299, ("field", 0x5B8): 0x5F8, ("field", 0xAA0): 0xAE0,
         ("field", 0xB22): 0xB62, ("call", 0x4C8): 0x4D8}
# (object, offset of a pointer in it) -> what it points at
FIELDS = {("GameMode", 0x8): "LocalPlayer", ("LocalPlayer", 0x200): "Level", ("Player", 0x200): "Level",
          ("Actor", 0x200): "Level", ("LocalPlayer", 0xAE0): "GameMode", ("Player", 0xAE0): "GameMode"}


def wide(reg):
    name = md.reg_name(reg)
    if name is None:
        return None
    if name[0] == "r" and name[1:2].isdigit():
        return name.rstrip("dwb")
    return "r" + name[1:] if name[0] == "e" else name


class Audit:
    def __init__(self, dll):
        self.dll, self.cache = dll, {}
        self.uses = {}            # (class, "call" | "field", offset) -> {instruction address: (function, text)}
        self.seeds = {}           # function -> {register or "*register": class}
        self.returns = {}         # function -> class it returns
        self.done = set()
        self.changed = False

    def body(self, func):
        if func not in self.cache:
            start, end = self.dll.func(func)
            raw = self.dll.d[self.dll.off(start):self.dll.off(start) + end - start]
            self.cache[func] = {i.address: i for i in md.disasm(raw, start)}
        return self.cache[func]

    def note(self, kind, cls, offset, insn, func):
        self.uses.setdefault((cls, kind, offset), {})[insn.address] = (func, f"{insn.mnemonic} {insn.op_str}")

    def seed(self, func, key, cls):
        old = self.seeds.setdefault(func, {}).get(key)
        if old != cls and (old is None or old == "Actor"):
            self.seeds[func][key] = cls
            self.changed = True

    def walk(self, func, state, depth=0):
        key = (func, tuple(sorted(state.items())))
        if key in self.done:
            return
        self.done.add(key)
        code, todo, seen = self.body(func), [(func, dict(state))], set()
        while todo and len(seen) < 5000:
            at, state = todo.pop()
            while at in code and len(seen) < 5000:
                mark = (at, frozenset(state.items()))
                if mark in seen:
                    break
                seen.add(mark)
                i = code[at]
                m, ops, nxt = i.mnemonic, i.operands, at + i.size

                for op in ops:
                    if op.type == X86_OP_MEM and op.mem.base and m != "lea" and not op.mem.index:
                        cls = state.get(wide(op.mem.base))
                        if not cls or cls.startswith(("arg:", "&")):
                            continue
                        if cls.startswith("vt:"):
                            self.note("call", cls[3:], op.mem.disp, i, func)
                        elif op.mem.disp:
                            self.note("field", cls, op.mem.disp, i, func)

                if m == "call":
                    self.call(func, i, state, depth)
                    continue_as = None
                    if ops[0].type == X86_OP_IMM:
                        continue_as = self.returns.get(ops[0].imm)
                    elif ops[0].type == X86_OP_MEM and state.get(wide(ops[0].mem.base)) == "vt:ClientInstance" \
                            and ops[0].mem.disp == 0x68:
                        continue_as = "LocalPlayer"
                    for reg in VOLATILE:
                        state.pop(reg, None)
                    if continue_as:
                        state["rax"] = continue_as
                elif m == "jmp":
                    if ops[0].type != X86_OP_IMM:
                        break
                    if ops[0].imm not in code:
                        self.call(func, i, state, depth)
                        break
                    at = ops[0].imm
                    continue
                elif m.startswith("j"):
                    todo.append((ops[0].imm, dict(state)))
                elif m in ("ret", "int3", "ud2"):
                    cls = state.get("rax")
                    if m == "ret" and cls in PLAYERS + ("Level", "GameMode") and func not in self.returns:
                        self.returns[func] = cls
                        self.changed = True
                    break
                elif ops and m not in ("cmp", "test", "push"):
                    self.assign(i, m, ops, state, nxt)
                at = nxt

    def assign(self, i, m, ops, state, nxt):
        dst, src = ops[0], ops[1] if len(ops) > 1 else None
        if dst.type == X86_OP_REG:
            slot = wide(dst.reg)
        elif dst.type == X86_OP_MEM and wide(dst.mem.base) in ("rsp", "rbp") and not dst.mem.index:
            slot = f"{wide(dst.mem.base)}{dst.mem.disp}"
        else:
            return
        new = None
        if m == "mov" and src.type == X86_OP_REG:
            new = state.get(wide(src.reg))
        elif m == "mov" and src.type == X86_OP_MEM and src.mem.base and not src.mem.index:
            base = wide(src.mem.base)
            cls = state.get(base)
            if base == "rip":
                new = GLOBALS.get(nxt + src.mem.disp)
            elif base in ("rsp", "rbp"):
                new = state.get(f"{base}{src.mem.disp}")
            elif cls and cls.startswith("arg:"):
                new = "&" + cls[4:] if src.mem.disp == 0 else None
            elif cls and not cls.startswith(("vt:", "&")):
                if src.mem.disp == 0 and dst.type == X86_OP_REG:
                    new = "vt:" + cls
                else:
                    new = FIELDS.get((cls, src.mem.disp))
        if new:
            state[slot] = new
        else:
            state.pop(slot, None)

    def call(self, func, i, state, depth):
        op = i.operands[0]
        if op.type != X86_OP_IMM:
            return
        target = op.imm
        if target in TAKES_ACTOR:
            cls = state.get("rcx")
            if cls and cls.startswith("arg:"):          # this function was handed an actor
                self.seed(func, cls[4:], TAKES_ACTOR[target])
            elif cls and cls.startswith("&"):           # ... or a reference to one (a lambda)
                self.seed(func, "*" + cls[1:], TAKES_ACTOR[target])
        passed = {r: state[r] for r in ARGS if r in state and not state[r].startswith(("arg:", "&"))}
        if passed and depth < 3 and self.dll.func(target)[0] == target:
            self.walk(target, passed, depth + 1)

    def entry_state(self, func):
        state = {r: "arg:" + r for r in ARGS}
        for key, cls in self.seeds.get(func, {}).items():
            if key.startswith("*"):
                continue
            state[key] = cls
        return state

    def run(self):
        for vtable in self.dll.modules:
            for offset, cls in ((ON_TICK, "GameMode"), (ON_ATTACK, "Actor")):
                fn = self.dll.qword(vtable + offset)
                if self.dll.tstart <= fn < self.dll.tend:
                    self.seed(self.dll.func(fn)[0], "rdx", cls)
        for target, cls in TAKES_ACTOR.items():
            self.seed(target, "rcx", cls)
        functions = [f for f, _ in self.dll.funcs]
        for _ in range(4):                               # later rounds use what earlier rounds learned
            self.changed = False
            self.done.clear()
            for func in functions:
                state = self.entry_state(func)
                refs = {k[1:]: c for k, c in self.seeds.get(func, {}).items() if k.startswith("*")}
                for reg, cls in refs.items():
                    state[reg] = "arg:" + reg
                    FIELDS[("ref:" + cls, 0)] = cls
                    state[reg] = "ref:" + cls
                self.walk(func, state)
            if not self.changed:
                break


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--sites", nargs=2, metavar=("CLASS", "OFFSET"))
    args = parser.parse_args()
    dll = check.Dll(check.ROOT / "Yorune_26_71.dll")
    audit = Audit(dll)
    audit.run()

    def modules(sites):
        names = set()
        for func, _ in sites.values():
            names |= dll.users(func, {})[0]
        return names

    if args.sites:
        cls, offset = args.sites[0], int(args.sites[1], 0)
        for kind in ("call", "field"):
            for at, (func, text) in sorted(audit.uses.get((cls, kind, offset), {}).items()):
                print(f"{kind} {at:#x} in {func:#x} [{', '.join(sorted(dll.users(func, {})[0])[:6])}] {text}")
        return

    stale = [(cls, kind, offset) for cls, kind, offset in audit.uses if (kind, offset) in MOVED and cls in PLAYERS]
    print(f"Uses of values known to have moved: {len(stale)}")
    for cls, kind, offset in sorted(stale):
        for at, (func, text) in sorted(audit.uses[(cls, kind, offset)].items()):
            print(f"  STALE {at:#x} {text}  (now {MOVED[(kind, offset)]:#x})")

    for kind, title in (("call", "Virtual calls"), ("field", "Field accesses")):
        print(f"\n== {title} ==")
        for (cls, k, offset), sites in sorted(audit.uses.items()):
            if k != kind or cls.startswith("ref:"):
                continue
            names = sorted(modules(sites))
            shown = ", ".join(names[:5]) + (f" +{len(names) - 5}" if len(names) > 5 else "")
            print(f"{cls:15} +{offset:#06x}  {len(sites):3} sites  {shown}")


if __name__ == "__main__":
    main()
