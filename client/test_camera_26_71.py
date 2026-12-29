#!/usr/bin/env python3
"""CameraNoClip: runs the module from the built DLL in a small made-up world, and the game's own camera function with what it sets.

It cannot check that the running game keeps its cameras where the module looks for them.
Usage: py test_camera_26_71.py [game.exe]
"""
import math, mmap, struct, sys
from pathlib import Path
import pefile
from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED, UC_MODE_64, Uc
from unicorn.x86_const import *
import test_extras_26_71 as extras
from test_fix_26_71 import BASE, check_that, failures

GAME = Path(sys.argv[1] if len(sys.argv) > 1 else r"C:\XboxGames\Minecraft for Windows\Content\Minecraft.Windows.exe")
AVOID, ORBIT, SHOWN, CAMERA = 0x4D1D154D, 0x2F0FC33F, 0x119E772B, 0x4F6047C7
STEP = 0x7CE1360                    # the part of CameraAvoidanceSystem that moves the camera


class Studio(extras.Play):
    """The stand-in world, with cameras: 7 is third person, 8 the one from the front, 9 first person (nothing to avoid)."""
    def __init__(self, blocks=None):
        super().__init__(blocks)
        self.clock = 1000000
        self.stubs[BASE + 0x0026A0] = lambda: self.clock
        self.me = self.mods["CameraNoClip"]
        self.mu.mem_write(self.me + 0x60, b"\1")
        self.renderer(); self.new_world()

    def new_world(self):
        client, minecraft, owner = self.u(BASE + 0x3BA1D0), self.alloc(0x200), self.alloc(0x100)
        self.q(client + 0x1E0, minecraft), self.q(minecraft + 0x130, owner)
        reg, buckets, nodes = owner + 0x30, self.alloc(16), self.alloc(32 * 4)
        self.q(reg + 0x48, buckets), self.q(reg + 0x50, buckets + 8), self.q(reg + 0x68, nodes), self.q(reg + 0x70, nodes + 128)
        self.cam = {}
        for i, (key, stride, who) in enumerate(((AVOID, 0x40, (7, 8)), (ORBIT, 0x4C, (7, 8)), (SHOWN, 1, (7,)), (CAMERA, 0x128, (7, 8, 9)))):
            store = self.alloc(0x60)
            self.q(nodes + 32 * i, i + 1 if i < 3 else 0xFFFFFFFFFFFFFFFF), self.mu.mem_write(nodes + 32 * i + 8, struct.pack("<I", key)), self.q(nodes + 32 * i + 16, store)
            pages, page, data, items, ids = self.alloc(8), self.alloc(0x2000), self.alloc(8), self.alloc(128 * stride + 16), self.alloc(0x100)
            self.mu.mem_write(page, b"\xff" * 0x2000)
            self.q(store + 8, pages), self.q(store + 16, pages + 8), self.q(pages, page), self.q(store + 0x50, data), self.q(data, items), self.q(store + 0x20, ids)
            pool = self.cam[key] = {"store": store, "page": page, "items": items, "ids": ids, "stride": stride, "list": list(who)}
            self.store(pool)
        for who in (7, 8):
            self.put_floats(self.at(AVOID, who) + 0x30, [0.0, 0.25, 0.0, 4.0]), self.put_floats(self.at(ORBIT, who) + 0x30, [4.0])
        self.place(4.5)

    def at(self, key, who): return self.cam[key]["items"] + self.cam[key]["stride"] * self.cam[key]["list"].index(who)
    def place(self, z): self.put_floats(self.at(CAMERA, 7) + 0x48, [0.5, 65.6, z])
    def low(self, who): return round(self.floats(self.at(AVOID, who) + 0x34, 1)[0], 3)
    def stop(self): self.call(self.u(self.u(self.me) + extras.DISABLE), self.me)

    def frame(self):                                                            # a picture: the module, then the client's hook on hiding, then the game's search
        self.clock += 60; self.call(self.u(self.u(self.me) + extras.DRAW), self.me, 0)
        asked = getattr(self, "asked", 1); got = self.hook(asked); self.flips = getattr(self, "flips", 0) + (got != getattr(self, "last", asked)); self.last = got

    def renderer(self):
        """The game's renderer and its search, which begins where the renderer says the camera is."""
        self.made = getattr(self, "made", 0) + 1; self.lrp, self.search, table = self.alloc(0x1200), self.alloc(0x300), extras.GAME + 0x30000 + 0x200 * self.made      # class tables are inside the game
        self.q(self.lrp + 0x9A8, self.search), self.q(self.search, table), self.q(self.search + 8, self.lrp)
        for i in range(24): self.q(table + 8 * i, extras.GAME + 0x9600)
        self.q(table + 8, extras.GAME + 0x9500); self.table = table
        def begin(): s = self.reg(UC_X86_REG_RCX); self.mu.mem_write(s + 0x1CC, bytes(self.mu.mem_read(self.u(s + 8) + 0x654, 12))); return 0
        if self.made == 1: self.stub(extras.GAME + 0x9500, begin)
        self.put_floats(self.lrp + 0x654, [0.5, 65.6, 4.5])

    def begins(self):
        """Where a search begins now."""
        self.call(self.u(self.u(self.search) + 8), self.search); return [round(v, 2) for v in self.floats(self.search + 0x1CC, 3)]

    def hook(self, asked=1):
        """What the client's culling hook passes on, starting where it asks the module."""
        end = 0x1800AAF09; rsp = 0x1F0000 - 64                                  # the instruction after the call
        for r, v in ((UC_X86_REG_RSP, rsp), (UC_X86_REG_RCX, self.lrp), (UC_X86_REG_RDX, asked), (UC_X86_REG_RSI, 99), (UC_X86_REG_RDI, 99)): self.mu.reg_write(r, v)
        self.mu.emu_start(0x1800AAF04, end, count=20000)
        assert self.reg(UC_X86_REG_RDI) == self.lrp and self.reg(UC_X86_REG_RSP) == rsp and self.reg(UC_X86_REG_RIP) == end
        return self.reg(UC_X86_REG_RSI)


def module():
    print("The module")
    wall = {(x, y, z): "stone" for x in range(-3, 4) for y in range(60, 70) for z in (3, 4, 5, 6)}
    w = Studio(wall); head, there = [0.5, 65.62, 0.5], [0.5, 65.6, 4.5]
    check_that("off: nothing is touched", w.low(7) == 0.25 and w.hook(1) == 1 and w.hook(0) == 0 and w.u(w.search) == w.table and w.begins() == there)
    w.frame()
    check_that("every third-person camera may stay at its own distance", w.low(7) == 4.0 and w.low(8) == 4.0)
    check_that("behind a wall the game looks for what can be seen from your head", w.begins() == head)
    w.put_floats(w.at(ORBIT, 7) + 0x30, [6.5]), w.frame()
    check_that("follows when the distance changes, as in a boat", w.low(7) == 6.5 and w.low(8) == 4.0)
    w.place(2.5), w.frame()
    check_that("goes on for a moment after the wall", w.begins() == head)
    for _ in range(6): w.frame()
    check_that("in the open it looks from the camera again", w.begins() == there)
    w.place(0.5); w.frame()
    check_that("first person: nothing to do", w.begins() == there)
    w.flips = 0
    for i in range(300): w.place((4.5, 2.5, 0.5)[i // 10 % 3]); w.frame()
    check_that(f"in and out of walls and views for 300 pictures: the game's hiding is switched {w.flips} times, so nothing is built anew", w.flips == 0)
    other = w.search; w.renderer(); w.place(4.5); w.frame()
    check_that("the game makes a new search: that one is taken, the old one is given back", w.begins() == head and w.u(other) != w.table and w.u(w.u(other) + 8) == extras.GAME + 0x9500)
    w.mu.mem_write(w.me + 0x60, b"\0"); [w.frame() for _ in range(8)]
    check_that("ShowBehind off: looks from the camera, which still goes through", w.begins() == there and w.low(7) == 6.5)
    w.mu.mem_write(w.me + 0x60, b"\1"); w.frame()
    w.stop()
    check_that("switched off: everything is as it was", w.low(7) == 0.25 and w.low(8) == 0.25 and w.u(w.search) == w.table and w.begins() == there)
    w.frame(), w.put_floats(w.at(AVOID, 7) + 0x34, [0.5]), w.stop()
    check_that("a value the game set meanwhile is left alone", w.low(7) == 0.5 and w.low(8) == 0.25)
    w.put_floats(w.at(AVOID, 7) + 0x34, [4.0]), w.put_floats(w.at(ORBIT, 7) + 0x30, [4.0]), w.frame(), w.stop()
    check_that("left over from loading the client twice: back to the game's 0.25", w.low(7) == 0.25)
    w.frame(); old = w.at(AVOID, 7); w.new_world(); w.stop()
    check_that("another world: the old one's memory is not written to", round(w.floats(old + 0x34, 1)[0], 2) == 4.0 and w.low(7) == 0.25)
    w.frame()
    check_that("and it works in the new one", w.low(7) == 4.0)

    for what, change in (("a wild distance", lambda: w.put_floats(w.at(ORBIT, 7) + 0x30, [float("nan")])), ("a broken list", lambda: w.q(w.at(AVOID, 7) + 8, 0) or w.q(w.at(AVOID, 7), 5)),
                         ("numbers that cannot be right", lambda: w.put_floats(w.at(AVOID, 7) + 0x30, [-7.0, 1e9]))):
        w = Studio(wall); change(); before = bytes(w.mu.mem_read(w.at(AVOID, 7), 0x40)); w.frame()
        check_that(f"{what}: keeps its hands off", bytes(w.mu.mem_read(w.at(AVOID, 7), 0x40)) == before and w.low(8) == 4.0)
    w = Studio(wall); client = w.u(BASE + 0x3BA1D0)
    for what, at in (("no game", client + 0x1E0), ("no player", BASE + 0x3BA1D8)):
        w.frame(); keep = w.u(at); w.q(at, 0); w.frame(); ok = w.begins() == there; w.stop(); w.q(at, keep)
        check_that(f"{what}: does nothing", ok)


class Game:
    """The game's own code, read from its file as it is needed."""
    def __init__(self):
        with open(GAME, "rb") as f: self.mm = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        self.secs = [(s.VirtualAddress, s.SizeOfRawData, s.PointerToRawData) for s in pefile.PE(str(GAME), fast_load=True).sections]
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_64); self.base = 0x140000000
        for a, n in ((0x20000000, 0x100000), (0x200000, 0x100000), (0x7FF00000, 0x1000), (0x10800000, 0x800000)): mu.mem_map(a, n)
        mu.mem_write(0x10800000, b"\xc3" * 0x800000), mu.mem_write(0x7FF00000, b"\xc3" * 64)
        mu.hook_add(UC_HOOK_MEM_UNMAPPED, self.page)
        mu.hook_add(UC_HOOK_CODE, lambda *a: self.library(), begin=0x10800000, end=0x10FFFFFF)
        mu.hook_add(UC_HOOK_CODE, lambda *a: self.ray(), begin=0x7FF00010, end=0x7FF00010)

    def page(self, mu, kind, at, size, value, _):
        p = at & ~0xFFF
        if not self.base <= p < self.base + 0x20000000: return False
        mu.mem_map(p, 0x1000)
        for v, rs, raw in self.secs:
            if v <= p - self.base < v + rs: mu.mem_write(p, self.mm[raw + p - self.base - v:raw + min(p - self.base - v + 0x1000, rs)])
        return True

    def number(self, r): return struct.unpack("<f", struct.pack("<I", self.mu.reg_read(r) & 0xFFFFFFFF))[0]

    def library(self):                                                          # sinf and friends: the file holds their names there
        at = self.mu.reg_read(UC_X86_REG_RIP) - 0x0; o = next(raw + at - v for v, rs, raw in self.secs if v <= at < v + rs) + 2
        name = self.mm[o:o + 20].split(b"\0")[0].decode(); a, b = self.number(UC_X86_REG_XMM0), self.number(UC_X86_REG_XMM1)
        r = {"atan2f": lambda: math.atan2(a, b), "fmodf": lambda: math.fmod(a, b), "acosf": lambda: math.acos(a), "expf": lambda: math.exp(a), "sinf": lambda: math.sin(a), "cosf": lambda: math.cos(a)}[name]()
        self.mu.reg_write(UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", r))[0])

    def ray(self):                                                              # (world, answer, from, to): a wall from z = self.wall on
        out, a, b = (self.mu.reg_read(r) for r in (UC_X86_REG_RDX, UC_X86_REG_R8, UC_X86_REG_R9))
        a, b = (struct.unpack("<3f", bytes(self.mu.mem_read(p, 12))) for p in (a, b)); self.rays += 1
        hit = a[2] < self.wall < b[2]; t = (self.wall - a[2]) / (b[2] - a[2]) if hit else 0
        self.mu.mem_write(out, struct.pack("<3fB", *(p + (q - p) * t for p, q in zip(a, b)), hit)); self.mu.reg_write(UC_X86_REG_RAX, out)

    def frames(self, smallest, wall, n=30, away=4.0, smooth=0.0):
        """Where the camera ends up: its distance from the head after n frames."""
        self.wall, self.rays, mu, H = wall, 0, self.mu, 0x20000000; q = lambda a, v: mu.mem_write(a, struct.pack("<Q", v))
        entity, camera, avoid, cache, flag, view, store, world, table = (H + 0x1000 * i for i in range(1, 10))
        mu.mem_write(H, bytes(0x20000)); q(view, store), q(world, table), q(table + 0x70, 0x7FF00010)
        mu.mem_write(avoid + 0x30, struct.pack("<4f", smooth, smallest, 0.0, away))
        for _ in range(n):
            mu.mem_write(camera + 0x48, struct.pack("<3f", 0.5, 65.6, 0.5 + away)), mu.mem_write(cache, struct.pack("<5f", 0.5, 65.6, 0.5, away, away))
            sp = 0x2F0000 - 8; mu.mem_write(sp, struct.pack("<Q", 0x7FF00000) + bytes(32) + struct.pack("<QQQ", flag, view, world) + struct.pack("<f", 0.0166))
            for r, v in ((UC_X86_REG_RSP, sp), (UC_X86_REG_RCX, entity), (UC_X86_REG_RDX, camera), (UC_X86_REG_R8, avoid), (UC_X86_REG_R9, cache)): mu.reg_write(r, v)
            mu.emu_start(self.base + STEP, 0x7FF00000, count=200000)
            assert mu.reg_read(UC_X86_REG_RIP) == 0x7FF00000, hex(mu.reg_read(UC_X86_REG_RIP))
        x, y, z = struct.unpack("<3f", bytes(mu.mem_read(camera + 0x48, 12))); assert abs(x - 0.5) < 1e-4 and abs(y - 65.6) < 1e-3
        return z - 0.5


def search(g):
    """The game's own "begin": does it keep the place where the module changes it?"""
    H, mu = 0x20000000, g.mu; mu.mem_write(H, bytes(0x8000)); q = lambda a, v: mu.mem_write(a, struct.pack("<Q", v))
    me, lrp, count = H + 0x1000, H + 0x2000, H + 0x4000; q(me + 8, lrp), q(me + 0x10, count), mu.mem_write(count + 8, struct.pack("<II", 5, 5)), mu.mem_write(me + 0x1B0, b"\1")
    place = struct.pack("<3f", 12.5, 70.25, -8.75); mu.mem_write(lrp + 0x654, place); sp = 0x2F0000 - 8; mu.mem_write(sp, struct.pack("<Q", 0x7FF00000))
    mu.reg_write(UC_X86_REG_RSP, sp), mu.reg_write(UC_X86_REG_RCX, me); mu.emu_start(g.base + 0x5CF19F0, 0x7FF00000, count=100000)
    return mu.reg_read(UC_X86_REG_RIP) == 0x7FF00000 and bytes(mu.mem_read(me + 0x1CC, 12)) == place


def game():
    print("The game's own camera code")
    g = Game()
    check_that("its search keeps the place it begins at where the module changes it", search(g))
    near = g.frames(0.25, wall=2.0); rays = g.rays
    check_that(f"without the module a wall 1.5 blocks behind you pulls the camera in (to {near:.2f})", 0.2 < near < 1.6 and rays >= 8)
    check_that("with it the camera stays 4 blocks away, from the first frame on", all(abs(g.frames(4.0, 2.0, n) - 4.0) < 0.001 for n in (1, 2, 30)))
    check_that("also with your back against the wall, and in a boat's longer distance", abs(g.frames(4.0, 0.75) - 4.0) < 0.001 and abs(g.frames(6.5, 2.0, away=6.5) - 6.5) < 0.001)
    check_that("in the open it changes nothing", abs(g.frames(4.0, 99.0) - g.frames(0.25, 99.0)) < 0.001 and abs(g.frames(4.0, 99.0) - 4.0) < 0.001)
    check_that("also with a camera that glides", abs(g.frames(4.0, 2.0, 60, smooth=10.0) - 4.0) < 0.01)


if __name__ == "__main__":
    module()
    if GAME.exists(): game()
    print("all camera checks passed" if not failures else f"{len(failures)} FAILED")
    sys.exit(1 if failures else 0)
