#!/usr/bin/env python3
"""Runs the client's own Actor::getAttribute on attributes laid out as in the running game (read there on 2026-12-30).

Usage: py test_attributes_26_71.py [client.dll]
"""
import struct, sys
from pathlib import Path
from unicorn import UC_ARCH_X86, UC_MODE_64, Uc
from unicorn.x86_const import UC_X86_REG_GS_BASE, UC_X86_REG_RAX, UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_RSP
FILE = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent / "Yorune_26_71.dll"
BASE, HEAP, STACK = 0x180000000, 0x10000000, 0x20000000
NAMES = {2: "minecraft:player.hunger", 3: "minecraft:player.saturation", 7: "minecraft:health", 8: "minecraft:follow_range", 14: "minecraft:absorption"}
VALUES = {2: 16.0, 3: 5.0, 7: 11.144, 8: 16.0, 14: 0.5}


def main():
    d = FILE.read_bytes(); pe = struct.unpack_from("<I", d, 0x3C)[0]; n = struct.unpack_from("<H", d, pe + 6)[0]; o = pe + 24 + struct.unpack_from("<H", d, pe + 20)[0]
    mu = Uc(UC_ARCH_X86, UC_MODE_64); mu.mem_map(BASE, 0x600000); mu.mem_map(HEAP, 0x100000); mu.mem_map(STACK, 0x20000)
    for i in range(n):
        _, va, rs, raw = struct.unpack_from("<IIII", d, o + 40 * i + 8); mu.mem_write(BASE + va, d[raw:raw + rs])
    top = [HEAP + 0x100]
    def new(data):
        at = top[0]; mu.mem_write(at, data); top[0] += (len(data) + 31) & ~15; return at
    q = lambda *v: struct.pack(f"<{len(v)}Q", *v)
    values = b""
    for k in sorted(NAMES):
        text = NAMES[k].encode(); attribute = new(struct.pack("<II", 0x100, k) + q(0x1234 + k, new(text + b"\0next"), len(text), 0, 0, 1))      # {flags, number}, hash, text, length
        one = bytearray(0x88); struct.pack_into("<QQ", one, 0, 0x7000, attribute); struct.pack_into("<f", one, 0x7C, VALUES[k]); values += one
    v = new(values); numbers = new(struct.pack(f"<{len(NAMES)}I", *sorted(NAMES)))
    component = new(q(numbers, numbers + 4 * len(NAMES), 0, v, v + len(values), 0).ljust(0x50, b"\0"))
    page = new(struct.pack("<I", 0) * 1 + b"\xff" * 0x1FFC); pages = new(q(page)); packed = new(q(component))
    storage = new(q(0, pages, pages + 8, 0, 0, 0, 0, 0, 0, 0, packed)); node = new(struct.pack("<qIIQQ", -1, 0xFD3B0613, 0, storage, 0)); bucket = new(q(0))
    registry = new(b"\0" * 0x48 + q(bucket, bucket + 8, 0, 0, node, node + 32)); actor = new(q(0, 0, registry) + struct.pack("<I", 0) + b"\0" * 64)
    bad = 0
    for number, name in ((1, "minecraft:player.hunger"), (2, "minecraft:player.saturation"), (7, "minecraft:health"), (14, "minecraft:absorption"), (15, None)):
        mu.mem_write(STACK + 0x10000, q(0x30000000)); mu.reg_write(UC_X86_REG_RSP, STACK + 0x10000); mu.reg_write(UC_X86_REG_RCX, actor); mu.reg_write(UC_X86_REG_RDX, number)
        mu.emu_start(BASE + 0x7A140, 0x30000000, count=200000)
        at = mu.reg_read(UC_X86_REG_RAX); got = struct.unpack("<f", mu.mem_read(at + 0x7C, 4))[0] if at else None
        want = next((VALUES[k] for k in NAMES if NAMES[k] == name), None); ok = got is None if want is None else got is not None and abs(got - want) < 1e-4
        print(("ok    " if ok else "WRONG ") + f"number {number:2} ({name or 'one it does not have'}): {got}"); bad += not ok
    print("all right" if not bad else f"{bad} WRONG"); return 1 if bad else 0


if __name__ == "__main__": sys.exit(main())
