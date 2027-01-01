#!/usr/bin/env python3
"""Static check: which client signatures (and the code using them) are outdated for the installed game.

Usage: py -P check_modules_26_71.py [path\\to\\Minecraft.Windows.exe]
Reads the RE dump, the patch manifest, Yorune_26_71.dll and the game exe. Changes nothing. Needs unicorn.
"""
import bisect
import json
import mmap
import os
import re
import struct
import sys
from pathlib import Path

from unicorn import UC_ARCH_X86, UC_MODE_64, Uc, UcError
from unicorn.x86_const import UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_RSP

FILE_BASE = 0x180000000
BASE = int(os.environ.get("YORUNE_BASE", "0x180000000"), 0)      # test_moved_26_71.py puts the client elsewhere, as Windows does
HOOKS_INIT = 0x1800A2920
RETURN_TRUE = 0x180003CF0

ROOT = Path(__file__).resolve().parent
GAME = Path(next((a for a in sys.argv[1:] if not a.startswith("-")), None) or r"C:\XboxGames\Minecraft for Windows\Content\Minecraft.Windows.exe")
DUMP = ROOT / "yorune_26_71_re_dump.json"
MANIFEST = ROOT / "yorune_26_71_patch_manifest.json"


def norm(sig):
    return tuple("?" if t.startswith("?") else t.upper() for t in sig.split())


def to_regex(tokens):
    while tokens and tokens[-1] == "?":
        tokens = tokens[:-1]
    return re.compile(b"".join(b"." if t == "?" else re.escape(bytes([int(t, 16)])) for t in tokens), re.S)


def sections(data):
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    count, opt_size = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    for i in range(count):
        off = pe + 24 + opt_size + 40 * i
        _, vaddr, raw_size, raw = struct.unpack_from("<IIII", data, off + 8)
        flags = struct.unpack_from("<I", data, off + 36)[0]
        if flags & 0x20000000:  # executable
            yield vaddr, raw, raw_size


def scan(data, secs, tokens, limit=3):
    hits, rx = [], to_regex(tokens)
    for vaddr, raw, size in secs:
        pos = raw
        while len(hits) < limit:
            m = rx.search(data, pos, raw + size)
            if not m:
                break
            hits.append(vaddr + m.start() - raw)
            pos = m.start() + 1
    return hits


def layout(d):
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    count, opt = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
    return pe, [struct.unpack_from("<IIII", d, pe + 24 + opt + 40 * i + 8) for i in range(count)]


def relocations(d):
    """File positions of the addresses Windows corrects when it puts the client elsewhere."""
    pe, secs = layout(d)
    off = lambda rva: next(raw + rva - va for vs, va, rs, raw in secs if va <= rva < va + max(vs, rs))
    rva, size = struct.unpack_from("<II", d, pe + 24 + 112 + 5 * 8)
    at, end, out = off(rva), off(rva) + size, []
    while at < end:
        page, n = struct.unpack_from("<II", d, at)
        if not n: break
        for i in range(at + 8, at + n, 2):
            e = struct.unpack_from("<H", d, i)[0]
            if e >> 12 == 10: out.append(off(page + (e & 0xFFF)))
        at += n
    return out


def moved(d, by):
    d = bytearray(d)
    for at in relocations(d): struct.pack_into("<Q", d, at, struct.unpack_from("<Q", d, at)[0] + by)
    return bytes(d)


class Dll:
    """Maps addresses inside the client DLL to the modules that depend on them."""

    def __init__(self, path):
        d = self.d = moved(path.read_bytes(), BASE - FILE_BASE) if BASE != FILE_BASE else path.read_bytes()
        pe = struct.unpack_from("<I", d, 0x3C)[0]
        count, opt = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
        self.secs = {}
        for i in range(count):
            off = pe + 24 + opt + 40 * i
            self.secs[d[off:off + 8].rstrip(b"\0").decode()] = struct.unpack_from("<IIII", d, off + 8)
        vsize, vaddr, rsize, raw = self.secs[".text"]
        self.tstart, self.tend = BASE + vaddr, BASE + vaddr + vsize
        _, _, psize, praw = self.secs[".pdata"]
        self.funcs = sorted((BASE + b, BASE + e) for b, e, _ in
                            (struct.unpack_from("<III", d, praw + i) for i in range(0, psize - 11, 12)) if b)
        self.starts = [f[0] for f in self.funcs]
        code = d[raw:raw + vsize]
        self.called_by, self.calls, leas = {}, {}, set()
        for m in re.finditer(rb"(?=([\xe8\xe9]|[\x48\x4c]\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d])(....))", code, re.S):
            at = self.tstart + m.start()
            target = at + len(m.group(1)) + 4 + struct.unpack("<i", m.group(2))[0]
            if len(m.group(1)) == 3:
                leas.add(target)
            if self.tstart <= target < self.tend:
                src, dst = self.func(at)[0], target
                if src != dst:
                    self.called_by.setdefault(dst, set()).add(src)
                    self.calls.setdefault(src, set()).add(dst)
        _, rva, rdsize, _ = self.secs[".rdata"]
        self.vheads = sorted(t for t in leas if BASE + rva <= t < BASE + rva + rdsize
                             and self.tstart <= self.qword(t) < self.tend)
        self.modules = self._module_names()
        self.by_slot_fn = {}
        for vt, name in self.modules.items():
            for slot in range(32):
                fn = self.qword(vt + 8 * slot)
                if self.tstart <= fn < self.tend:
                    self.by_slot_fn.setdefault(fn, set()).add(name)
        self.hashes = {}
        for name in self.modules.values():
            for text in (name, name.lower()):
                h = 0x811C9DC5
                for c in text.encode():
                    h = ((h ^ c) * 0x01000193) & 0xFFFFFFFF
                self.hashes.setdefault(h, name)

    def off(self, va):
        for vsize, vaddr, rsize, raw in self.secs.values():
            if vaddr <= va - BASE < vaddr + vsize:
                return raw + va - BASE - vaddr

    def qword(self, va):
        off = self.off(va)
        return 0 if off is None else struct.unpack_from("<Q", self.d, off)[0]

    def func(self, va):
        i = bisect.bisect_right(self.starts, va) - 1
        return self.funcs[i] if i >= 0 and va < self.funcs[i][1] else (va, va + 64)

    def _module_names(self):
        """Run each vtable's name getter (slot 1) in an emulator; the strings are scrambled in the file."""
        emu = Uc(UC_ARCH_X86, UC_MODE_64)
        emu.mem_map(BASE, 0x600000)
        for vsize, vaddr, rsize, raw in self.secs.values():
            emu.mem_write(BASE + vaddr, self.d[raw:raw + min(rsize, vsize)])
        emu.mem_map(0x10000, 0x100000)
        emu.mem_map(0x200000, 0x100000)
        found = {}
        for vt in self.vheads:
            fn = self.qword(vt + 8)
            if not self.tstart <= fn < self.tend:
                continue
            emu.mem_write(0x200000, bytes(0x4000))
            emu.mem_write(0xFFFF8, struct.pack("<Q", 0x20F000))
            for reg, value in ((UC_X86_REG_RSP, 0xFFFF8), (UC_X86_REG_RCX, 0x201000), (UC_X86_REG_RDX, 0x200000)):
                emu.reg_write(reg, value)
            try:
                emu.emu_start(fn, 0x20F000, timeout=200000, count=20000)
            except UcError:
                pass
            head = bytes(emu.mem_read(0x200000, 32))
            size, cap = struct.unpack_from("<QQ", head, 16)
            if 2 < size <= 15 and cap == 15 and all(32 <= c < 127 for c in head[:size]):
                found[vt] = head[:size].decode()
        return found

    def looked_up(self, fn):
        """Modules fetched by name hash (mov r8d, hash; call getModule) inside fn."""
        start, end = self.func(fn)
        body = self.d[self.off(start):self.off(start) + end - start]
        hits = (struct.unpack("<I", m.group(1))[0] for m in re.finditer(rb"(?=\x41\xb8(....))", body, re.S))
        return {self.hashes[h] for h in hits if h in self.hashes}

    def users(self, fn, hooks, depth=6):
        """Walk callers upward until reaching a module's own code or a hook handler."""
        modules, via, seen, front = set(), set(), {fn}, [fn]
        for _ in range(depth):
            nxt = []
            for f in front:
                if f in self.by_slot_fn and len(self.by_slot_fn[f]) <= 3:
                    modules |= self.by_slot_fn[f]
                elif f in hooks:
                    via.add(hooks[f])
                    modules |= self.looked_up(f)
                elif f != HOOKS_INIT:
                    nxt += [c for c in self.called_by.get(f, ()) if c not in seen]
                    seen.update(self.called_by.get(f, ()))
            front = nxt
        return modules, via


def main():
    dump = json.loads(DUMP.read_text(encoding="utf-8"))
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    built_for = manifest["target_mc_version"].split()[0]
    installed = GAME.parent / "appxmanifest.xml"
    found = re.search(r'<Identity[^>]*?Version="([\d.]+)"', installed.read_text(encoding="utf-8-sig")) if installed.exists() else None
    version = found.group(1) if found else "unknown"
    print(f"DLL patched for {built_for}; installed game {version}")

    resolvers = {r["sig_idx"]: r for r in manifest["signature_resolvers"]}
    counts, broken, drifted = {}, [], []
    with GAME.open("rb") as handle, mmap.mmap(handle.fileno(), 0, access=mmap.ACCESS_READ) as data:
        secs = list(sections(data))
        for sig in dump["signatures"]:
            idx, tokens = sig["idx"], norm(sig["pattern"] or "")
            raw = resolvers[idx]["mc_26_71_rva"]
            rva = int(raw, 16) if raw else None
            hits = scan(data, secs, tokens) if tokens else []     # no pattern: the one there was fits nothing in this version
            if rva is None:
                state = "broken" if not hits else "unused_match"
                broken.append((idx, tokens, len(hits)))
            elif rva in hits:
                state = "pattern_confirms"
            elif len(hits) == 1:
                state = "disagrees"
                drifted.append((idx, rva, hits[0], tokens))
            else:
                state = "hand_verified_only"
            counts[state] = counts.get(state, 0) + 1
            print(f"\r{idx + 1}/{len(dump['signatures'])}", end="", file=sys.stderr)
    print(file=sys.stderr)

    print(f"Signatures: {len(dump['signatures'])}  {counts}")
    dll = Dll(ROOT / "Yorune_26_71.dll")  # the built DLL: bridged paths no longer count
    by_idx = {s["idx"]: s for s in dump["signatures"]}
    hooks = {int(h["detour_va"], 16): h["hook_idx"] for h in dump["hooks_init_75"]
             if int(h["detour_va"], 16) != RETURN_TRUE}
    affected, unmapped = {}, []
    for idx, _, _ in broken:
        sig = by_idx[idx]
        own_hooks = [h for h in dump["hooks_init_75"] if h["sig_idx"] == idx]
        if not sig["all_uses"]:
            unmapped.append(f"#{idx}: nothing in the DLL uses it")
        for hook in own_hooks:
            fn = int(hook["detour_va"], 16)
            # the handler plus the functions it calls directly
            path = [] if fn == RETURN_TRUE else [fn, *dll.calls.get(fn, ())]
            names = set().union(*(dll.looked_up(f) for f in path))
            for name in names:
                affected.setdefault(name, set()).add(f"hook {hook['hook_idx']} (#{idx})")
            if not names:
                what = hook.get("note") or ("force-returns true" if fn == RETURN_TRUE else "no module looked up by name")
                unmapped.append(f"#{idx}: hook {hook['hook_idx']} is dead; {what}")
        if own_hooks:
            continue
        for use in sig["all_uses"]:
            names, via = dll.users(int(use["enclosing_fn"], 16), hooks)
            for name in names:
                affected.setdefault(name, set()).add(f"#{idx}")
            if not names:
                extra = f" (reached from hooks {sorted(via)})" if via else ""
                unmapped.append(f"#{idx}: could not tie to a module{extra}")

    everything = sorted(set(dll.modules.values()))
    print(f"\nModules in the DLL: {len(everything)}")
    print(f"\n== Modules with a broken dependency ({len(affected)}) ==")
    for name in sorted(affected):
        print(f"{name:18} {', '.join(sorted(affected[name]))}")
    print(f"\n== Broken but not tied to a module ({len(unmapped)}) ==")
    print("\n".join(unmapped))
    print(f"\n== No broken dependency found ({len(everything) - len(affected)}; not proof they work) ==")
    print(", ".join(n for n in everything if n not in affected))
    print(f"\n== Manifest address differs from the only pattern match ({len(drifted)}) ==")
    for idx, rva, hit, _ in drifted:
        print(f"#{idx}: manifest {rva:#x}, pattern {hit:#x}")


if __name__ == "__main__":
    main()
