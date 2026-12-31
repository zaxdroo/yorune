#!/usr/bin/env python3
"""Show where a Minecraft crash dump stopped. Usage: py dump_stack_26_71.py <file.dmp> [...]

Prints the faulting instruction and every address on the crashing thread's stack that points into
the game or the client, newest first. The list is a scan, so it can include stale entries.
"""
import datetime
import mmap
import os
import struct
import sys
from pathlib import Path


class Dump:
    def __init__(self, path):
        handle = open(path, "rb")
        d = self.d = mmap.mmap(handle.fileno(), 0, access=mmap.ACCESS_READ)
        assert d[:4] == b"MDMP", "not a minidump"
        count, directory, _, stamp = struct.unpack_from("<IIII", d, 8)
        self.when = datetime.datetime.fromtimestamp(stamp)
        self.streams = {}
        for i in range(count):
            kind, size, rva = struct.unpack_from("<III", d, directory + 12 * i)
            self.streams[kind] = (rva, size)
        self.ranges = []                              # (start, size, file offset)
        if 9 in self.streams:                         # full dump memory
            rva = self.streams[9][0]
            n, at = struct.unpack_from("<QQ", d, rva)
            for i in range(n):
                start, size = struct.unpack_from("<QQ", d, rva + 16 + 16 * i)
                self.ranges.append((start, size, at))
                at += size
        if 5 in self.streams:                         # smaller dumps: listed regions (stacks and nearby)
            rva = self.streams[5][0]
            for i in range(struct.unpack_from("<I", d, rva)[0]):
                start, size, at = struct.unpack_from("<QII", d, rva + 4 + 16 * i)
                self.ranges.append((start, size, at))
        self.modules = []
        rva = self.streams[4][0]
        for i in range(struct.unpack_from("<I", d, rva)[0]):
            entry = rva + 4 + 108 * i
            base, size = struct.unpack_from("<QI", d, entry)
            name_rva = struct.unpack_from("<I", d, entry + 20)[0]
            length = struct.unpack_from("<I", d, name_rva)[0]
            name = d[name_rva + 4:name_rva + 4 + length].decode("utf-16le")
            self.modules.append((base, size, Path(name).name))

    def read(self, address, size):
        for start, length, at in self.ranges:
            if start <= address < start + length:
                return self.d[at + address - start:at + min(address - start + size, length)]
        return b""

    def where(self, address):
        for base, size, name in self.modules:
            if base <= address < base + size:
                return name, address - base

    def crash(self):
        rva = self.streams[6][0]
        thread = struct.unpack_from("<I", self.d, rva)[0]
        code = struct.unpack_from("<I", self.d, rva + 8)[0]
        address = struct.unpack_from("<Q", self.d, rva + 24)[0]
        parameters = struct.unpack_from("<QQ", self.d, rva + 40)
        context = struct.unpack_from("<I", self.d, rva + 8 + 152 + 4)[0]
        names = "rax rcx rdx rbx rsp rbp rsi rdi r8 r9 r10 r11 r12 r13 r14 r15".split()
        registers = dict(zip(names, struct.unpack_from("<16Q", self.d, context + 0x78)))
        return thread, code, address, parameters, registers


PREVIEW = [False]        # the dump is of Minecraft Preview


def file_of(name):
    if name.lower().startswith("minecraft"):
        return Path(rf"C:\XboxGames\Minecraft {'Preview ' if PREVIEW[0] else ''}for Windows\Content") / name
    here = Path(__file__).resolve().parent / name
    return here if here.exists() else Path(os.environ.get("LOCALAPPDATA", "")) / "Yorune" / "Builds" / name


def on_disk(found):
    """The 7 bytes before an address, from the game or DLL file itself."""
    name, offset = found
    path = file_of(name)
    if path not in IMAGES:
        handle = open(path, "rb")
        data = IMAGES[path] = mmap.mmap(handle.fileno(), 0, access=mmap.ACCESS_READ)
    data = IMAGES[path]
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    count, opt = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    for i in range(count):
        vsize, vaddr, rsize, raw = struct.unpack_from("<IIII", data, pe + 24 + opt + 40 * i + 8)
        if vaddr <= offset - 7 < vaddr + rsize:
            return data[raw + offset - 7 - vaddr:raw + offset - vaddr]
    return b""


IMAGES = {}


def image(name):
    """(data, sections) of the game or DLL file, for their unwind tables."""
    path = file_of(name)
    if path not in IMAGES:
        handle = open(path, "rb")
        IMAGES[path] = mmap.mmap(handle.fileno(), 0, access=mmap.ACCESS_READ)
    data = IMAGES[path]
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    count, opt = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    sections = {}
    for i in range(count):
        off = pe + 24 + opt + 40 * i
        sections[data[off:off + 8].rstrip(b"\0").decode()] = struct.unpack_from("<IIII", data, off + 8)
    return data, sections


def function_entry(name, rva):
    data, sections = image(name)
    size, _, _, raw = sections[".pdata"]
    low, high = 0, size // 12 - 1
    while low <= high:
        middle = (low + high) // 2
        begin, end, unwind = struct.unpack_from("<III", data, raw + 12 * middle)
        if rva < begin:
            high = middle - 1
        elif rva >= end:
            low = middle + 1
        else:
            return begin, end, unwind


def unwind(dump, dll, rip, registers):
    """One frame up: the caller's return address, using the Windows x64 unwind codes. None if unknown."""
    found = dump.where(rip)
    if not found or not found[0].lower().startswith(("minecraft.windows", "yorune")):
        return None
    name, rva = found
    entry = function_entry(name, rva)
    value = lambda at: struct.unpack("<Q", dump.read(at, 8))[0]
    if entry:
        data, sections = image(name)
        offset_of = lambda a: next(raw + a - va for vs, va, rs, raw in sections.values() if va <= a < va + max(vs, rs))
        begin, _, info = entry
        order = "rax rcx rdx rbx rsp rbp rsi rdi r8 r9 r10 r11 r12 r13 r14 r15".split()
        chained = False
        while True:
            at = offset_of(info)
            flags, prolog, count, frame = data[at] >> 3, data[at + 1], data[at + 2], data[at + 3]
            done = 0xFF if chained or rva - begin >= prolog else rva - begin
            i = 0
            while i < count:
                where, code = data[at + 4 + 2 * i], data[at + 5 + 2 * i]
                op, extra = code & 15, code >> 4
                slots = {0: 1, 1: 2 if extra == 0 else 3, 2: 1, 3: 1, 4: 2, 5: 3, 8: 2, 9: 3, 10: 1}.get(op, 1)
                if where <= done:
                    if op == 0:
                        registers[order[extra]] = value(registers["rsp"])
                        registers["rsp"] += 8
                    elif op == 1:
                        size = (struct.unpack_from("<H", data, at + 6 + 2 * i)[0] * 8 if extra == 0
                                else struct.unpack_from("<I", data, at + 6 + 2 * i)[0])
                        registers["rsp"] += size
                    elif op == 2:
                        registers["rsp"] += extra * 8 + 8
                    elif op == 3:
                        registers["rsp"] = registers[order[frame & 15]] - (frame >> 4) * 16
                    elif op == 4:
                        registers[order[extra]] = value(registers["rsp"] + 8 * struct.unpack_from("<H", data, at + 6 + 2 * i)[0])
                i += slots
            if not flags & 4:
                break
            begin, _, info = struct.unpack_from("<III", data, at + 4 + 2 * ((count + 1) & ~1))
            chained = True
    back = value(registers["rsp"])
    registers["rsp"] += 8
    return back


def call_chain(dump):
    registers = dump.crash()[4]
    context = struct.unpack_from("<I", dump.d, dump.streams[6][0] + 8 + 152 + 4)[0]
    rip = struct.unpack_from("<Q", dump.d, context + 0xF8)[0]
    print("  call chain (newest first):")
    for _ in range(40):
        found = dump.where(rip)
        if not found:
            break
        print(f"    {found[0]}+{found[1]:#x}")
        try:
            rip = unwind(dump, None, rip, registers)
        except (struct.error, StopIteration, KeyError):
            print("    (cannot unwind past this frame)")
            break
        if rip is None:
            break


def report(path, frames=30):
    dump = Dump(path)
    PREVIEW[0] = any("preview" in m[2].lower() for m in dump.modules)
    thread, code, address, parameters, registers = dump.crash()
    at = dump.where(address)
    print(f"{Path(path).name}  written {dump.when:%m-%d %H:%M:%S}")
    access = {0: "reading", 1: "writing", 8: "running"}.get(parameters[0], "?")
    print(f"  stopped at {at[0]}+{at[1]:#x} with {code:#x}, {access} {parameters[1]:#x}" if at else
          f"  stopped at {address:#x} with {code:#x}, {access} {parameters[1]:#x}")
    print("  " + "  ".join(f"{k}={registers[k]:x}" for k in ("rax", "rcx", "rdx", "r8", "r9")))
    call_chain(dump)
    print("  everything on the stack that looks like a return address:")
    stack = dump.read(registers["rsp"], 0x3000)
    shown = 0
    for i in range(0, len(stack) - 7, 8):
        value = struct.unpack_from("<Q", stack, i)[0]
        found = dump.where(value)
        if found and (found[0].lower().startswith(("minecraft.windows", "yorune"))):
            before = dump.read(value - 7, 7) or on_disk(found)   # a return address follows a call
            if len(before) == 7 and (before[2] == 0xE8 or any(before[k] == 0xFF and before[k + 1] & 0x38 == 0x10
                                                             for k in (0, 1, 4, 5))):
                print(f"    rsp+{i:#x}  {found[0]}+{found[1]:#x}")
                shown += 1
                if shown >= frames:
                    break
    return dump


if __name__ == "__main__":
    for name in sys.argv[1:]:
        report(name)
