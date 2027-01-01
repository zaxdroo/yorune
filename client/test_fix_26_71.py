#!/usr/bin/env python3
"""Runs the built AirJump / AirSwim / Hitbox code against a small fake world, in an emulator.

This checks the logic. It cannot check that the game lays its memory out the way the code expects.
Usage: py test_fix_26_71.py
"""
import math
import struct

from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED
from unicorn.x86_const import UC_X86_REG_RAX, UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_RIP, UC_X86_REG_RSP, UC_X86_REG_R8, UC_X86_REG_R9

import check_modules_26_71 as check
import deep_checks_26_71 as deep

BASE = check.BASE
FIX = BASE + 0x426D00
GAME, HEAP = 0x140000000, 0x3000000
KEYS = BASE + 0x3BA338
DONE = 0x1F8000
failures = []


class World:
    def __init__(self, blocks):
        dll = check.Dll(check.ROOT / "Yorune_26_71.dll")
        self.dll = dll
        mu = self.mu = deep.Uc(deep.UC_ARCH_X86, deep.UC_MODE_64)
        mu.mem_map(BASE, 0x600000)
        for vsize, vaddr, rsize, raw in dll.secs.values():
            mu.mem_write(BASE + vaddr, dll.d[raw:raw + min(rsize, vsize)])
        mu.mem_map(0, 0x10000)
        mu.mem_map(0x100000, 0x100000)
        mu.mem_map(HEAP, 0x200000)
        mu.mem_map(GAME, 0x100000)
        self.top = HEAP + 0x1000
        self.mapped = [(BASE, 0x600000), (HEAP, 0x200000), (GAME, 0x100000), (0x100000, 0x100000)]
        self.q(0x60, self.alloc(0x20))                                # gs:[0x60] -> PEB
        self.q(self.u(0x60) + 0x10, GAME)
        mu.mem_write(GAME + 0x3C, struct.pack("<I", 0x80))
        mu.mem_write(GAME + 0x80 + 0x50, struct.pack("<I", 0x100000))  # SizeOfImage
        self.blocks = blocks                                           # {(x, y, z): name}
        self.cache = {}
        self.stubs = {}
        self.q(BASE + 0x33A0F8, GAME + 0x9000)                         # IsBadReadPtr
        self.stubs[GAME + 0x9000] = lambda: 0 if self.is_mapped(self.reg(UC_X86_REG_RCX)) else 1
        self.stubs[GAME + 0x9100] = self.get_block
        self.stubs[BASE + 0x1260] = lambda: 1                          # isValidTarget
        self.all_code = mu.hook_add(UC_HOOK_CODE, self.on_code)
        mu.hook_add(UC_HOOK_MEM_UNMAPPED, lambda *a: False)
        game = self.alloc(0x300)
        mu.mem_write(game + 0x200, b"\1")                              # keys usable
        self.q(BASE + 0x3BA1C8, game)

    # memory helpers
    def alloc(self, size):
        at = self.top
        self.top += (size + 31) & ~15
        return at

    def q(self, at, value):
        self.mu.mem_write(at, struct.pack("<Q", value))

    def u(self, at):
        return struct.unpack("<Q", bytes(self.mu.mem_read(at, 8)))[0]

    def floats(self, at, n):
        return list(struct.unpack(f"<{n}f", bytes(self.mu.mem_read(at, 4 * n))))

    def put_floats(self, at, values):
        self.mu.mem_write(at, struct.pack(f"<{len(values)}f", *values))

    def is_mapped(self, at):
        return any(start <= at < start + size for start, size in self.mapped)

    def reg(self, r):
        return self.mu.reg_read(r)

    def on_code(self, mu, address, size, _):
        stub = self.stubs.get(address)
        if stub:
            result = stub()
            if result is not None:                    # an ordinary stub: return to the caller
                rsp = self.reg(UC_X86_REG_RSP)
                mu.reg_write(UC_X86_REG_RSP, rsp + 8)
                mu.reg_write(UC_X86_REG_RIP, self.u(rsp))
                mu.reg_write(UC_X86_REG_RAX, result)

    def block(self, name):
        if name not in self.cache:
            block, legacy = self.alloc(0x80), self.alloc(0x220)
            self.q(block + 0x68, legacy)
            full = ("minecraft:" + name).encode()
            text = self.alloc(len(full) + 1)
            self.mu.mem_write(text, full)
            at = legacy + 0xA8
            if len(full) < 16:
                self.mu.mem_write(at, full + b"\0")
            else:
                self.q(at, text)
            self.q(at + 0x10, len(full))
            self.q(at + 0x18, 15 if len(full) < 16 else len(full))
            self.cache[name] = block
        return self.cache[name]

    def get_block(self):
        pos = struct.unpack("<3i", bytes(self.mu.mem_read(self.reg(UC_X86_REG_RDX), 12)))
        return self.block(self.blocks.get(pos, "air"))

    def actor(self, x, z, lp=False):
        """An entity standing on y=64 with a player-sized box."""
        actor, sv, box, rot = self.alloc(0x600), self.alloc(0x40), self.alloc(0x40), self.alloc(0x20)
        self.q(actor + 0x248, sv)
        self.q(actor + 0x250, box)
        self.q(actor + 0x258, rot)
        self.put_floats(sv, [x, 65.62, z, x, 65.62, z, 0, 0, 0])
        self.put_floats(box, [x - 0.3, 64.0, z - 0.3, x + 0.3, 65.8, z + 0.3, 0.6, 1.8])
        if lp:
            self.q(BASE + 0x3BA1D8, actor)
            self.give_block_source(actor)
        return actor

    def give_block_source(self, actor):
        """The entity registry layout the client reads: one BlockSourceComponent for entity 5."""
        reg, buckets, nodes, storage = self.alloc(0x80), self.alloc(16), self.alloc(64), self.alloc(0x60)
        self.q(actor + 0x10, reg)
        self.mu.mem_write(actor + 0x18, struct.pack("<I", 5))
        self.q(reg + 0x48, buckets)
        self.q(reg + 0x50, buckets + 8)
        self.q(reg + 0x68, nodes)
        self.q(buckets, 0)
        self.q(nodes, 0xFFFFFFFFFFFFFFFF)
        self.mu.mem_write(nodes + 8, struct.pack("<I", 0xA2E26A5A))
        self.q(nodes + 0x10, storage)
        pages, page, data, elements = self.alloc(8), self.alloc(0x2000), self.alloc(8), self.alloc(0x800)
        self.q(storage + 8, pages)
        self.q(storage + 0x10, pages + 8)
        self.q(pages, page)
        self.mu.mem_write(page + 4 * 5, struct.pack("<I", 0))
        self.q(storage + 0x50, data)
        self.q(data, elements)
        source, table = self.alloc(16), self.alloc(64)
        self.q(elements, source)
        self.q(source, table)
        self.q(table + 16, GAME + 0x9100)

    def call(self, function, *args):
        rsp = 0x1F0000 - 8
        self.q(rsp, DONE)
        self.mu.reg_write(UC_X86_REG_RSP, rsp)
        for reg, value in zip((UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_R8, UC_X86_REG_R9), args):
            self.mu.reg_write(reg, value)
        self.mu.emu_start(function, DONE, count=getattr(self, "most", 4_000_000))
        assert self.reg(UC_X86_REG_RIP) == DONE, f"did not return from {function:#x}"
        return self.reg(UC_X86_REG_RAX) & 0xFF


def check_that(name, ok):
    print(f"  {'ok  ' if ok else 'FAIL'} {name}")
    if not ok:
        failures.append(name)


def movement():
    print("AirJump")
    w = World({})
    lp = w.actor(0.5, 0.5, lp=True)
    me, gm = w.alloc(0x100), w.alloc(0x20)
    w.q(gm + 8, lp)
    sv = w.u(lp + 0x248)
    speed = lambda: w.floats(sv + 24, 3)
    press = lambda vk, down: w.mu.mem_write(KEYS + vk, bytes([down]))
    jump = FIX + 0x00
    w.call(jump, me, gm)
    check_that("does nothing without space", speed()[1] == 0)
    press(0x20, 1)
    w.call(jump, me, gm)
    check_that("jumps when space goes down, in mid-air too", abs(speed()[1] - 0.42) < 1e-6)
    w.put_floats(sv + 24, [0, -0.1, 0])
    w.call(jump, me, gm)
    check_that("holding space does not keep jumping", abs(speed()[1] + 0.1) < 1e-6)
    press(0x20, 0)
    w.call(jump, me, gm)
    press(0x20, 1)
    w.call(jump, me, gm)
    check_that("a second press jumps again", abs(speed()[1] - 0.42) < 1e-6)
    press(0x20, 0)

    print("AirSwim")
    w.stubs[BASE + 0x17BB00] = lambda: 0          # the flag write goes through the live game
    swim = FIX + 0x08
    rot = w.u(lp + 0x258)
    w.put_floats(sv + 24, [0.1, -0.5, 0.1])
    w.call(swim, me, gm)
    check_that("sinks slowly instead of falling", abs(speed()[1] + 0.02) < 1e-6)
    press(ord("W"), 1)
    for yaw, pitch in ((0, 0), (90, 0), (180, 30), (-90, -60)):
        w.put_floats(rot, [pitch, yaw])
        w.call(swim, me, gm)
        y, p = math.radians(yaw), math.radians(pitch)
        want = [-math.sin(y) * math.cos(p) * 0.28, -math.sin(p) * 0.28, math.cos(y) * math.cos(p) * 0.28]
        check_that(f"W swims where you look (yaw {yaw}, pitch {pitch})",
                   all(abs(a - b) < 0.003 for a, b in zip(speed(), want)))
    press(ord("W"), 0)
    press(0x20, 1)
    w.call(swim, me, gm)
    check_that("space rises", abs(speed()[1] - 0.2) < 1e-6)
    press(0x20, 0)
    press(0x10, 1)
    w.call(swim, me, gm)
    check_that("shift dives", abs(speed()[1] + 0.2) < 1e-6)


def hitbox():
    print("Hitbox: is the target allowed to grow?")
    wall = lambda name, heights: {(x, y, 2): name for x in (-1, 0, 1) for y in heights}
    cases = [("open air", {}, True),
             ("target standing in cobweb", {(0, 64, 4): "web"}, False),
             ("cobweb at the target's head", {(0, 65, 4): "web"}, False),
             ("cobweb wall in between", wall("web", (63, 64, 65, 66)), False),
             ("stone wall in between", wall("stone", (63, 64, 65, 66)), False),
             ("one block of cover (head still visible)", wall("stone", (64,)), True),
             ("short grass in between", wall("short_grass", (64, 65)), True),
             ("water in between", wall("water", (63, 64, 65, 66)), True),
             ("a full grass block wall", wall("grass_block", (63, 64, 65, 66)), False)]
    for name, blocks, allowed in cases:
        w = World(blocks)
        w.actor(0.5, 0.5, lp=True)
        target = w.actor(0.5, 4.5)
        check_that(f"bow assist, {name}", w.call(FIX + 0x18, target, 1) == int(allowed))

        # the melee path: the existing expansion runs, then blocked targets go back to real size
        box = w.u(target + 0x250)
        real = w.floats(box, 8)
        grown = [-0.5, 64.0, 3.5, 1.5, 68.0, 5.5, 2.0, 4.0]
        mod = w.alloc(0x100)
        w.mu.mem_write(mod + 0x6C, struct.pack("<f", 7.0))
        holder = w.alloc(8)
        w.q(holder, target)
        w.stubs[BASE + 0x41C088] = lambda: (w.put_floats(box, grown), 0)[1]
        w.stubs[BASE + 0x1CA600] = lambda: (w.put_floats(box, real), 0)[1]

        def for_each(w=w, holder=holder):             # call the client's callback for our one entity
            function = w.reg(UC_X86_REG_RDX)
            w.mu.reg_write(UC_X86_REG_RCX, function)
            w.mu.reg_write(UC_X86_REG_RDX, holder)
            w.mu.reg_write(UC_X86_REG_RIP, w.u(w.u(function) + 16))

        w.stubs[BASE + 0x9D160] = for_each
        w.call(FIX + 0x10, mod)
        expected = grown if allowed else real
        check_that(f"melee hitbox, {name}", all(abs(a - b) < 1e-5 for a, b in zip(w.floats(box, 8), expected)))


def second_load():
    """The client was removed and loaded again while the game stayed open: its entity lists of last time are still
    in the game, and their function table was unloaded with the old client."""
    print("Loading the client again without restarting the game")
    table, w = BASE + 0x318A40, World({})
    w.q(BASE + 0x339FD8, GAME + 0x9010)
    w.stubs[GAME + 0x9010] = lambda: GAME
    blocks, mine = w.alloc(0x800), w.alloc(0x12000)                                    # per-thread memory of the client
    for i in range(0x100): w.q(blocks + 8 * i, mine)
    w.q(0x58, blocks), w.mu.mem_write(mine + 0x110E4, b"\0\0\0\x80")
    for getter, name in ((0x1801CA8A0, "Hitbox"), (0x180099640, "the other one")):
        for kind, before, after in (("left by a removed client", 0x7FF821538A40, table), ("our own", table, table), ("the game's", GAME + 0x5000, GAME + 0x5000)):
            w.stubs[BASE + 0x2BE590] = lambda w=w: (w.mu.mem_write(w.reg(UC_X86_REG_RCX), b"\xff" * 4), 0)[1]        # once-only set-up: begin
            w.stubs[BASE + 0x2BE670] = lambda w=w: (w.mu.mem_write(w.reg(UC_X86_REG_RCX), b"\1\0\0\x80"), 0)[1]      # ... and done
            reg, buckets, nodes, held = w.alloc(0x80), w.alloc(16), w.alloc(64), w.alloc(0x80)
            storage, entities = held + 0x10, w.alloc(64)
            w.q(reg + 0x48, buckets), w.q(reg + 0x50, buckets + 8), w.q(reg + 0x68, nodes), w.q(reg + 0x70, nodes + 32)
            w.q(nodes, 0xFFFFFFFFFFFFFFFF), w.mu.mem_write(nodes + 8, struct.pack("<I", 0x137FE8E9)), w.q(nodes + 16, storage)
            w.q(storage, before), w.q(storage + 0x20, entities), w.q(storage + 0x28, entities), w.q(storage + 0x38, 0x7FF8215F5A88)
            w.mu.mem_write(storage + 0x40, b"\1"), w.q(storage + 0x48, 0x3FFFF)
            w.call(getter, reg, 0x137FE8E9)
            got = w.reg(UC_X86_REG_RAX)
            info = w.u(storage + 0x38)
            check_that(f"{name}, {kind}", got == storage and w.u(storage) == after and
                       (BASE <= info < BASE + 0x600000 if before not in (table, GAME + 0x5000) else info == 0x7FF8215F5A88))
            if kind == "our own" or before == GAME + 0x5000: continue
            try: w.mu.reg_write(UC_X86_REG_RAX, 0); w.call(w.u(w.u(storage) + 0x18), storage); ok = True      # what crashed: emptying it
            except Exception: ok = False
            check_that(f"{name}, {kind}: emptying it works", ok)


if __name__ == "__main__":
    movement()
    hitbox()
    second_load()
    print("\nall passed" if not failures else f"\n{len(failures)} failed")
    raise SystemExit(bool(failures))
