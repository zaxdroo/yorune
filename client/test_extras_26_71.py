#!/usr/bin/env python3
"""Runs the extra modules (yorune_extras_26_71.c) from the built DLL against a small fake world, in an emulator.

This checks what they decide to do. It cannot check that the running game lays its memory out as the code expects.
Usage: py test_extras_26_71.py
"""
import functools
import io
import struct
from concurrent.futures import ProcessPoolExecutor
from contextlib import redirect_stdout

from unicorn import UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_R8, UC_X86_REG_R9, UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_XMM0, UC_X86_REG_XMM1,
                               UC_X86_REG_XMM3)

import check_modules_26_71 as check
import test_fix_26_71 as fix
from test_fix_26_71 import BASE, GAME, World, check_that

EXTRAS = BASE + 0x45C000
check.Dll = functools.lru_cache(None)(check.Dll)          # every scene uses the same file: read it once
NAMES = ["AutoTool", "Refill", "ToolSaver", "BlockInfo", "PlayerAlert", "LowHealth",
         "Criticals", "WTap", "JumpReset", "TargetStrafe", "TargetHUD",
         "AutoWeapon", "KeepRange", "Juke", "HitTimer", "Speed", "LongJump", "AirStrafe", "FastFall", "Parkour", "FastSwim", "CameraNoClip"]
TICK, ENABLE, DISABLE, ATTACK, DRAW, MOVE = 0x40, 0x58, 0x60, 0x68, 0x78, 0x88
OWNERS, TYPES, GROUND, WATER, BLOCKS = 0x85B93800, 0x4F6BA419, 0xC29078A0, 0x78E89F39, 0xA2E26A5A


class Play(World):
    """A player with a hotbar, looking at a block, and a client that has just registered the modules."""

    def __init__(self, blocks=None):
        super().__init__(blocks or {})
        mu = self.mu
        for at in (0x2B8A000, 0x33A4000, 0x33CE000):
            mu.mem_map(GAME + at, 0x2000)
            self.mapped.append((GAME + at, 0x2000))
        self.settings, self.nodes, self.popups, self.packets, self.drawn, self.shapes = [], [], [], [], [], 0
        R = self.reg
        s = self.stubs
        s[BASE + 0x41C080] = lambda: 0
        s[BASE + 0x2BE4F0] = lambda: self.alloc(R(UC_X86_REG_RCX) + 16)
        s[BASE + 0x181B10] = lambda: 0
        s[BASE + 0x183920] = lambda: self.setting()
        s[BASE + 0x18D320] = lambda: self.setting()
        s[BASE + 0x03D7C0] = self.insert
        s[BASE + 0x221790] = lambda: 0
        s[BASE + 0x09EA10] = lambda: (self.popups.append(self.text(R(UC_X86_REG_R9))), 0)[1]
        s[BASE + 0x0026A0] = lambda: 123450
        s[GAME + 0x2B8A550] = self.make_packet
        s[GAME + 0x33A4D90] = self.speed
        s[GAME + 0x33CEA30] = lambda: self.game_type
        s[GAME + 0x9200] = self.item_at
        s[GAME + 0x9300] = lambda: (self.packets.append(self.i32(R(UC_X86_REG_RDX) + 0x30)), 0)[1]
        s[BASE + 0x03B6B0] = lambda: self.i32(R(UC_X86_REG_RCX) + 0x60)      # used
        s[BASE + 0x03C170] = lambda: self.i32(R(UC_X86_REG_RCX) + 0x64)      # at most
        s[BASE + 0x07A140] = lambda: self.health_of.get(R(UC_X86_REG_RCX), 0)
        s[BASE + 0x07A120] = lambda: self.tag_of.get(R(UC_X86_REG_RCX), 0)
        s[BASE + 0x09D160] = self.each_actor
        s[BASE + 0x00C1B0] = lambda: (self.drawn.append(self.text(R(UC_X86_REG_RDX))), 0)[1]
        s[BASE + 0x00B2A0] = lambda: self.answer(5.0 * len(self.text(R(UC_X86_REG_RCX))))
        s[BASE + 0x00BED0] = lambda: self.answer(9.0)
        for quiet in (0xBCD0, 0xBEA0, 0xBEB0, 0xBE90, 0xBF10, 0x2E6E0, 0x2ECD0, 0x37930):
            s[BASE + quiet] = lambda: BASE + 0x1000
        s[BASE + 0x2E890] = lambda: self.count_vertex()
        self.hooked, self.clock = {}, 1000000
        s[BASE + 0x280500] = self.hook
        self.game_type, self.speeds, self.health_of, self.tag_of, self.others = 0, {}, {}, {}, []

        self.lp = self.actor(0.5, 0.5, lp=True)
        self.q(self.lp + 0x248, self.u(self.lp + 0x248))
        self.top += 0x800                                                       # the player object is bigger than an actor
        self.gm = self.alloc(0x40)
        self.q(self.gm + 8, self.lp)
        self.supplies, self.container, table = self.alloc(0xD0), self.alloc(16), self.alloc(0x80)
        self.q(self.lp + 0x5F8, self.supplies)
        self.q(self.supplies + 0xB8, self.container)
        self.q(self.container, table)
        self.q(table + 0x38, GAME + 0x9200)
        level, self.hit = self.alloc(0x400), self.alloc(0x60)
        self.q(self.lp + 0x200, level)
        self.q(level + 0x1E8, self.hit)
        self.look(3)
        client, gui, sender, sender_table = self.alloc(0x700), self.alloc(0x80), self.alloc(16), self.alloc(0x40)
        self.q(BASE + 0x3BA1D0, client)
        self.q(client + 0x200, sender)
        self.q(client + 0x678, gui)
        self.put_floats(gui + 0x50, [640.0, 360.0])
        self.q(sender, sender_table)
        self.q(sender_table + 0x20, GAME + 0x9300)
        self.slots = [None] * 9
        self.empty = self.alloc(0x80)

        # the registry of entities, with the five kinds of component the PvP modules look at
        self.pools, self.count = {}, 0
        reg = self.u(self.lp + 0x10)
        source_pool = self.u(self.u(reg + 0x68) + 0x10)
        nodes = self.alloc(32 * 8)
        self.q(reg + 0x68, nodes)
        for i, (key, stride) in enumerate(((BLOCKS, 16), (OWNERS, 8), (TYPES, 4), (GROUND, 1), (WATER, 1))):
            store = source_pool if key == BLOCKS else self.alloc(0x60)
            self.q(nodes + 32 * i, i + 1 if i < 4 else 0xFFFFFFFFFFFFFFFF)
            mu.mem_write(nodes + 32 * i + 8, struct.pack("<I", key))
            self.q(nodes + 32 * i + 16, store)
            if key != BLOCKS:
                pages, page, data, items, ids = self.alloc(8), self.alloc(0x2000), self.alloc(8), self.alloc(128 * stride + 16), self.alloc(0x400)
                mu.mem_write(page, b"\xff" * 0x2000)
                self.q(store + 8, pages), self.q(store + 16, pages + 8), self.q(pages, page)
                self.q(store + 0x50, data), self.q(data, items), self.q(store + 0x20, ids), self.q(store + 0x28, ids)
                self.pools[key] = {"store": store, "page": page, "items": items, "ids": ids, "stride": stride, "list": []}
        self.hits, self.swings, self.sprints, self.built, self.edge = [], [], [], [], lambda x, z: True
        table = self.alloc(0x800)
        self.q(self.lp, table)
        self.q(table + 0x368, GAME + 0x9400), self.q(table + 0x470, GAME + 0x9410)
        self.armor = 20
        self.q(table + 0x4D8, GAME + 0x9440)
        s[GAME + 0x9440] = lambda: self.armor
        s[GAME + 0x9400] = lambda: (self.swings.append(1), 0)[1]
        s[GAME + 0x9410] = lambda: (self.sprints.append(R(UC_X86_REG_RDX) & 1), 0)[1]
        table = self.alloc(0x100)
        self.q(self.gm, table)
        self.q(table + 0x78, GAME + 0x9420), self.q(table + 0x30, GAME + 0x9430)
        s[GAME + 0x9420] = lambda: (self.hits.append(R(UC_X86_REG_RDX)), 0)[1]
        s[GAME + 0x9430] = lambda: (self.built.append((struct.unpack("<3i", bytes(mu.mem_read(R(UC_X86_REG_RDX), 12))), self.slot)), 0)[1]
        s[BASE + 0x426D20] = self.ground_ahead
        self.enter(self.lp, 319, 5)
        self.join(GROUND, self.lp)
        self.set_health(self.lp, 20.0)
        self.move = self.alloc(0x80)

        mu.hook_del(self.all_code)                                              # looking at every instruction is slow: only
        for at in s:                                                            # stop where a stand-in takes over
            mu.hook_add(UC_HOOK_CODE, self.on_code, begin=at, end=at)
        manager, head = self.alloc(0x100), self.alloc(0x40)
        self.q(manager, head)
        for link in (0, 8, 16):
            self.q(head + link, head)
        mu.mem_write(head + 0x18, b"\1\1")
        self.call(EXTRAS, manager)
        self.mods = {}
        self.mods = {self.module_name(n["module"]): n["module"] for n in self.nodes}

    # ---- stand-ins for the client and the game
    def answer(self, value):
        self.mu.reg_write(UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", value))[0])
        return 0

    def i32(self, at):
        return struct.unpack("<i", bytes(self.mu.mem_read(at, 4)))[0]

    def text(self, at):
        size, cap = self.u(at + 16), self.u(at + 24)
        return bytes(self.mu.mem_read(self.u(at) if cap >= 16 else at, size)).decode()

    def setting(self):
        self.settings.append((self.text(self.reg(UC_X86_REG_RDX)), self.text(self.reg(UC_X86_REG_R8))))
        return 0

    def hook(self):
        """The client puts a function of its own in place of one of the game's: remember it, and give it a way back."""
        what, by, way = self.reg(UC_X86_REG_RCX), self.reg(UC_X86_REG_RDX), self.reg(UC_X86_REG_R8)
        self.hooked[what - GAME] = by; self.q(way, GAME + 0x9450)
        return 0

    def count_vertex(self):
        self.shapes += 1
        return 0

    def insert(self):
        node = self.reg(UC_X86_REG_R8)
        self.nodes.append({"key": self.i32(node + 0x20) & 0xFFFFFFFF, "module": self.u(node + 0x28)})
        return 0

    def make_packet(self):
        self.q(self.reg(UC_X86_REG_RCX), self.alloc(0x100))
        return 0

    def item_at(self):
        slot = self.reg(UC_X86_REG_RDX) & 0xFFFFFFFF
        return self.slots[slot] or self.empty

    def speed(self):
        return self.answer(self.speeds.get(self.i32(self.supplies + 0x10), 0.01))

    def each_actor(self):
        """The client's loop is replaced by calling the module's own callback for each actor, from outside."""
        self.callback = self.reg(UC_X86_REG_RDX)
        code = b"\x53\x48\x83\xec\x20\x48\x89\xd3"                             # push rbx; sub rsp, 32; mov rbx, rdx
        for actor in self.others:
            holder = self.alloc(8)
            self.q(holder, actor)
            code += b"\x48\x89\xd9\x48\xba" + struct.pack("<Q", holder) + b"\x45\x31\xc0\x48\x8b\x03\xff\x50\x10"
        code += b"\x48\x83\xc4\x20\x5b\xc3"
        at = GAME + 0xA000
        self.mu.mem_write(at, code)
        self.mu.ctl_remove_cache(at, at + 0x1000)
        from unicorn.x86_const import UC_X86_REG_RIP
        self.mu.reg_write(UC_X86_REG_RIP, at)
        return None

    # ---- the world
    def module_name(self, module):
        out = self.alloc(32)
        self.call(self.u(self.u(module) + 8), module, out)
        return self.text(out)

    def item(self, name, count=1, used=0, most=0, kind=None):
        stack, weak, item = self.alloc(0x80), self.alloc(8), kind or self.alloc(0x300)
        self.q(stack + 8, weak)
        self.q(weak, item)
        self.mu.mem_write(stack + 0x22, bytes([count]))
        self.mu.mem_write(stack + 0x60, struct.pack("<ii", used, most))
        text = self.alloc(len(name) + 1)
        self.mu.mem_write(text, name.encode())
        self.q(item + 0xD8, text)
        self.q(item + 0xE8, len(name))
        self.q(item + 0xF0, max(16, len(name)))
        return stack, item

    def string(self, text):
        raw, at, data = text.encode(), self.alloc(32), self.alloc(len(text.encode()) + 1)
        self.mu.mem_write(data, raw)
        self.q(at, data)
        self.q(at + 16, len(raw))
        self.q(at + 24, max(16, len(raw)))
        return at

    def look(self, kind, pos=(0, 64, 2)):
        self.mu.mem_write(self.hit + 0x18, struct.pack("<i", kind))
        self.mu.mem_write(self.hit + 0x20, struct.pack("<3i", *pos))

    def mouse(self, down):
        self.mu.mem_write(BASE + 0x3BA538, bytes([down]))

    def keys(self, usable):
        self.mu.mem_write(self.u(BASE + 0x3BA1C8) + 0x200, bytes([usable]))

    slot = property(lambda self: self.i32(self.supplies + 0x10),
                    lambda self, v: self.mu.mem_write(self.supplies + 0x10, struct.pack("<i", v)))

    def run(self, module, what=TICK, times=1):
        at = self.mods[module]
        for _ in range(times):
            self.call(self.u(self.u(at) + what), at, self.gm)

    def stub(self, at, answer):
        self.stubs[at] = answer
        self.mu.hook_add(UC_HOOK_CODE, self.on_code, begin=at, end=at)

    # ---- the registry
    def join(self, key, actor, value=b"\0"):
        pool, entity = self.pools[key], self.i32(actor + 0x18)
        if entity not in pool["list"]:
            pool["list"].append(entity)
        self.store(pool)
        self.mu.mem_write(pool["items"] + pool["stride"] * pool["list"].index(entity), value)

    def leave(self, key, actor):
        pool, entity = self.pools[key], self.i32(actor + 0x18)
        at = pool["list"].index(entity)
        keep = [bytes(self.mu.mem_read(pool["items"] + pool["stride"] * i, pool["stride"])) for i in range(len(pool["list"])) if i != at]
        pool["list"].remove(entity)
        self.mu.mem_write(pool["page"] + 4 * entity, b"\xff" * 4)
        self.store(pool)
        self.mu.mem_write(pool["items"], b"".join(keep) + b"\0")

    def store(self, pool):
        for i, entity in enumerate(pool["list"]):
            self.mu.mem_write(pool["page"] + 4 * entity, struct.pack("<I", i))
            self.mu.mem_write(pool["ids"] + 4 * i, struct.pack("<I", entity))
        self.q(pool["store"] + 0x28, pool["ids"] + 4 * len(pool["list"]))

    def enter(self, actor, kind, entity):
        self.q(actor + 0x10, self.u(self.lp + 0x10))
        self.mu.mem_write(actor + 0x18, struct.pack("<I", entity))
        self.join(OWNERS, actor, struct.pack("<Q", actor))
        self.join(TYPES, actor, struct.pack("<i", kind))

    def someone(self, x, z, kind=319, name="Alex", hp=20.0, y=0.0):
        a = self.actor(x, z)
        if y:
            self.put_floats(self.u(a + 0x250), [x - 0.3, 64.0 + y, z - 0.3, x + 0.3, 65.8 + y, z + 0.3])
        self.count += 1
        self.enter(a, kind, 20 + self.count)
        self.mu.mem_write(a + 0x240, bytes([3 if kind == 319 else 0]))
        self.tag_of[a] = self.string(name)
        self.set_health(a, hp)
        return a

    def ground_ahead(self):
        x = struct.unpack("<f", struct.pack("<I", self.reg(UC_X86_REG_XMM1) & 0xFFFFFFFF))[0]
        z = struct.unpack("<f", struct.pack("<I", self.reg(UC_X86_REG_XMM3) & 0xFFFFFFFF))[0]
        return int(self.edge(x, z))

    def tick(self, *modules, times=1):
        """One game tick: the player's clock moves on, then the modules run."""
        for _ in range(times):
            self.mu.mem_write(self.lp + 0x1C0, struct.pack("<i", self.i32(self.lp + 0x1C0) + 1))
            hurt = self.i32(self.lp + 0x1C4)
            for m in modules:
                self.run(m)
            self.mu.mem_write(self.lp + 0x1C4, struct.pack("<i", max(0, hurt - 1)))

    def attack(self, target, *modules):
        for m in modules:
            at = self.mods[m]
            self.call(self.u(self.u(at) + ATTACK), at, target)

    def pressed(self, module, forward=True):
        """What the movement keys look like after the module had its say: W held by default."""
        self.mu.mem_write(self.move, bytes(0x64))
        if forward:
            self.mu.mem_write(self.move + 0x11, b"\x21")
            self.put_floats(self.move + 0x28, [1.0])
        at = self.mods[module]
        self.call(self.u(self.u(at) + MOVE), at, self.move)
        b = bytes(self.mu.mem_read(self.move, 0x64))
        side, ahead = struct.unpack_from("<2f", b, 0x24)
        return {"jump": bool(b[0x10] & 0x80), "sprint": bool(b[0x11] & 1), "w": bool(b[0x11] & 0x20), "s": bool(b[0x11] & 0x40),
                "a": bool(b[0x11] & 0x80), "d": bool(b[0x12] & 1), "side": side, "ahead": ahead}

    def set_health(self, actor, value):
        a = self.alloc(0x90)
        self.put_floats(a + 0x7C, [value])
        self.health_of[actor] = a

    def player(self, name, away, flags=3):
        a = self.actor(0.5, 0.5 + away)
        self.mu.mem_write(a + 0x240, bytes([flags]))
        self.tag_of[a] = self.string(name)
        self.others.append(a)
        return a


def registering():
    print("Registering")
    w = Play()
    check_that(f"all {len(NAMES)} are added", sorted(w.mods) == sorted(NAMES))
    keys = [n["key"] for n in w.nodes]
    old = {h for h in w.dll.hashes}
    check_that("none takes another module's place", len(set(keys)) == len(NAMES) and not old & set(keys))
    check_that("every setting name and tip is short enough", w.settings and all(len(a) < 16 and len(b) < 16 for a, b in w.settings))
    for name in NAMES:
        table = w.u(w.mods[name])
        inside = all(BASE <= w.u(table + 8 * i) < BASE + 0x560000 for i in range(40))
        check_that(f"{name}: every function it answers exists", inside)
    for name in NAMES:                                                     # nothing around at all: must stay calm
        w.run(name), w.run(name, DRAW), w.run(name, ENABLE), w.run(name, DISABLE)
    check_that("nothing happens with empty hands and nothing in view", not w.packets and not w.popups and not w.drawn)
    w.q(BASE + 0x3BA1D8, 0)
    for name in NAMES:
        w.run(name), w.run(name, DRAW)
    check_that("nothing happens outside a world", not w.packets and not w.popups and not w.drawn)


def bots():
    """The other block of modules, as it is in the client file: XrayBot and BaseFinder. How they play is tried in test_bots_26_71.py."""
    print("XrayBot and BaseFinder")
    global EXTRAS
    own = EXTRAS; EXTRAS = BASE + 0x468000       # how your own modules come before them is in test_own_26_71.py
    try: w = Play()
    finally: EXTRAS = own
    both = ["XrayBot", "BaseFinder", "AimAssist", "LagSwitch", "CrystalAura", "AutoCrystal"]
    check_that("they are added next to all the others", sorted(w.mods) == sorted(NAMES + both))
    keys = [n["key"] for n in w.nodes]
    check_that("none takes another module's place", len(set(keys)) == len(keys) and not set(w.dll.hashes) & set(keys))
    check_that("every setting name and tip is short enough", all(len(a) < 16 and len(b) < 16 for a, b in w.settings))
    for name in both:
        table = w.u(w.mods[name])
        check_that(f"{name}: every function it answers exists", all(BASE <= w.u(table + 8 * i) < BASE + 0x560000 for i in range(40)))
    for name in both: w.run(name, DISABLE)
    w.q(BASE + 0x3BA1D8, 0)
    for name in both: w.run(name), w.run(name, DRAW), w.run(name, 0x80), w.run(name, ENABLE), w.run(name, DISABLE)
    check_that("nothing happens outside a world", not w.packets and not w.popups and not w.drawn)


def autotool():
    print("AutoTool")

    def ready():
        w = Play({(0, 64, 2): "stone"})
        for i, name in enumerate(["minecraft:diamond_sword", "minecraft:iron_pickaxe", "minecraft:dirt", "minecraft:diamond_pickaxe"]):
            w.slots[i] = w.item(name, most=100 if i != 2 else 0)[0]
        w.speeds = {0: 0.01, 1: 0.05, 2: 0.01, 3: 0.09}
        w.look(0)
        return w

    w = ready()
    w.run("AutoTool")
    check_that("does nothing until you hold the mouse button", w.slot == 0 and not w.packets)
    w.mouse(1)
    w.run("AutoTool")
    check_that("takes the fastest tool", w.slot == 3 and w.packets == [3])
    w.run("AutoTool", times=20)
    check_that("then stays on it", w.slot == 3 and w.packets == [3])
    w.mouse(0)
    w.run("AutoTool", times=5)
    check_that("waits a moment before going back", w.slot == 3)
    w.run("AutoTool", times=2)
    check_that("goes back to what you held", w.slot == 0 and w.packets == [3, 0])
    w.mouse(1)
    w.run("AutoTool")
    w.slot = 2
    w.mouse(0)
    w.run("AutoTool", times=10)
    check_that("leaves you alone when you pick another slot yourself", w.slot == 2)

    w = ready()
    w.mu.mem_write(w.slots[3] + 0x60, struct.pack("<ii", 98, 100))          # 2 uses left
    w.mouse(1)
    w.run("AutoTool")
    check_that("skips a tool that is about to break", w.slot == 1)
    w = ready()
    w.game_type = 1
    w.mouse(1)
    w.run("AutoTool")
    check_that("does nothing in creative", w.slot == 0)
    w = ready()
    w.look(1)
    w.mouse(1)
    w.run("AutoTool")
    check_that("does nothing while hitting a mob", w.slot == 0)
    w = ready()
    w.keys(0)
    w.mouse(1)
    w.run("AutoTool")
    check_that("does nothing in a menu", w.slot == 0)
    w = ready()
    w.speeds = {i: 0.05 for i in range(9)}
    w.mouse(1)
    w.run("AutoTool")
    check_that("keeps your item when nothing is faster", w.slot == 0 and not w.packets)


def refill():
    print("Refill")
    w = Play()
    w.slots[2], stone = w.item("minecraft:stone", 1)
    w.slots[4] = w.item("minecraft:dirt", 9)[0]
    w.slots[7] = w.item("minecraft:stone", 64, kind=stone)[0]
    w.slot = 2
    w.run("Refill")
    check_that("does nothing while the stack lasts", w.slot == 2)
    w.slots[2] = None
    w.run("Refill")
    check_that("moves to the next stack of the same item", w.slot == 7 and w.packets == [7])
    w.slots[7] = None
    w.run("Refill", times=3)
    check_that("stays put when there is no other", w.slot == 7 and w.packets == [7])
    w.slots[2] = w.item("minecraft:stone", 5, kind=stone)[0]
    w.slot = 0
    w.run("Refill", times=3)
    check_that("does not move when you pick an empty slot", w.slot == 0)
    w.slot = 4
    w.run("Refill")
    w.keys(0)
    w.slots[4], w.slots[5] = None, w.slots[4]
    w.run("Refill")
    w.keys(1)
    w.run("Refill", times=2)
    check_that("does not follow items you move in an inventory", w.slot == 4)


def toolsaver():
    print("ToolSaver")
    w = Play()
    w.slots[0] = w.item("minecraft:diamond_pickaxe", used=70, most=100)[0]
    w.slots[1] = w.item("minecraft:iron_axe", used=0, most=100)[0]
    w.slots[2] = w.item("minecraft:dirt", 5)[0]
    w.run("ToolSaver", times=3)
    check_that("quiet at 30 uses", not w.popups)
    wear = lambda used: w.mu.mem_write(w.slots[0] + 0x60, struct.pack("<ii", used, 100))
    wear(80)
    w.run("ToolSaver", times=5)
    check_that("warns once at 20 uses", w.popups == ["Diamond Pickaxe: 20 uses left"])
    wear(98)
    w.run("ToolSaver")
    check_that("puts it away at 2 uses, for something that cannot break", w.slot == 2 and "put away" in w.popups[-1])
    w.run("ToolSaver", times=3)
    check_that("ignores things that do not wear out", w.slot == 2 and len(w.popups) == 2)


def blockinfo():
    print("BlockInfo")
    w = Play({(0, 64, 2): "deepslate_diamond_ore"})
    w.look(0)
    w.run("BlockInfo"), w.run("BlockInfo", DRAW)
    check_that("names the block", w.drawn == ["Deepslate Diamond Ore", "minecraft:deepslate_diamond_ore"])
    plain = w.shapes
    w.put_floats(w.gm + 0x24, [0.5])
    w.mouse(1)
    w.run("BlockInfo"), w.run("BlockInfo", DRAW)
    check_that("adds a bar while you break it", w.shapes - plain == plain + 6)
    w.drawn.clear()
    w.keys(0)
    w.run("BlockInfo"), w.run("BlockInfo", DRAW)
    check_that("is hidden in menus", not w.drawn)
    w.keys(1)
    w.look(0, (5, 70, 5))
    w.run("BlockInfo"), w.run("BlockInfo", DRAW)
    check_that("shows nothing for air", not w.drawn)
    mob = w.player("\u00a7cBig \u00a7lZombie\nline two", 4.0, flags=2)
    w.set_health(mob, 13.2)
    w.look(1)
    w.stub(BASE + 0x03C520, lambda: mob)
    w.run("BlockInfo"), w.run("BlockInfo", DRAW)
    check_that("names a mob, with its health and distance", w.drawn == ["Big Zombie", "14 health, 4 blocks away"])


def playeralert():
    print("PlayerAlert")
    w = Play()
    w.set_health(w.lp, 20.0)
    near = w.player("Alex", 10.0)
    w.player("Far Away", 60.0)
    w.player("Cow", 5.0, flags=2)
    w.run("PlayerAlert", times=4)
    check_that("tells you about a player in range, not mobs or far ones", w.popups == ["Alex is 10 blocks away"])
    w.run("PlayerAlert", times=40)
    check_that("only once", len(w.popups) == 1)
    w.run("PlayerAlert", DRAW)
    check_that("lists who is near", w.drawn[:2] == ["Alex", "10m"])
    move = lambda a, z: w.put_floats(w.u(a + 0x248), [0.5, 65.62, 0.5 + z])
    move(near, 34.0)
    w.run("PlayerAlert", times=8)
    move(near, 20.0)
    w.run("PlayerAlert", times=8)
    check_that("does not repeat itself at the edge of the range", len(w.popups) == 1)
    move(near, 90.0)
    w.run("PlayerAlert", times=8)
    move(near, 12.0)
    w.run("PlayerAlert", times=8)
    check_that("tells you again when they come back", w.popups[1:] == ["Alex is 12 blocks away"])
    for i in range(9):
        w.player(f"Bot{i}", 30.0 - 3 * i)
    w.drawn.clear()
    w.run("PlayerAlert", times=4)
    w.run("PlayerAlert", DRAW)
    check_that("a crowd gives one message", w.popups[-1].endswith("(+8 more)") and len(w.popups) == 3)
    away = [int(t[:-1]) for t in w.drawn[1::2]]
    check_that("and the six nearest, in order", len(away) == 6 and away == sorted(away) and away[0] == 6)


def lowhealth():
    print("LowHealth")
    w = Play()
    for hp, popups in ((20.0, 0), (7.0, 0), (5.5, 1), (4.0, 1), (6.5, 1), (12.0, 1), (3.0, 2)):
        w.set_health(w.lp, hp)
        w.run("LowHealth", times=3)
        check_that(f"{hp} health: {popups} message(s) so far", len(w.popups) == popups)
    check_that("says how much is left", w.popups == ["6 health left", "3 health left"])
    w.run("LowHealth", DRAW)
    check_that("draws the warning", w.drawn == ["Low health: 3"] and w.shapes > 12)
    w.set_health(w.lp, 0.0)
    w.drawn.clear()
    w.run("LowHealth"), w.run("LowHealth", DRAW)
    check_that("stops when you are dead", not w.drawn)


def flight(speed):
    """Heights above the ground, tick by tick, after leaving it at this speed (the game's own gravity)."""
    y, out = 0.0, []
    while y >= 0.0:
        y += speed
        speed = (speed - 0.08) * 0.98
        out.append(max(0.0, y))
    return out


def criticals():
    print("Criticals")
    for mini in (0, 1):
        w = Play()
        foe = w.someone(0.5, 3.0)
        w.mu.mem_write(w.mods["Criticals"] + 0x60, bytes([mini]))
        state, air, crits, hits, last = w.u(w.lp + 0x248), [], 0, 0, -99
        w.tick("Criticals", times=5)
        check_that(f"{'MiniHop' if mini else 'jumping'}: does nothing until you attack", not w.pressed("Criticals")["jump"] and w.floats(state + 28, 1)[0] == 0)
        before = 0.0
        for t in range(120):                                              # click every tick, on a server that follows the rules
            w.tick("Criticals")
            up = w.floats(state + 28, 1)[0]
            jump = w.pressed("Criticals")["jump"]
            if not air and (up or jump):
                air = flight(up or 0.42)
                w.leave(GROUND, w.lp)
            w.put_floats(state + 28, [0.0])
            now = air.pop(0) if air else 0.0
            falling, before = 0.0 < now < before, now
            if not air and w.i32(w.lp + 0x18) not in w.pools[GROUND]["list"]:
                w.join(GROUND, w.lp)
            w.attack(foe, "Criticals")
            if t - last >= 10:
                last, hits, crits = t, hits + 1, crits + falling
        print(f"       {crits} of {hits} hits critical")
        check_that(f"{'MiniHop: nearly every hit' if mini else 'jumping: at least two in five hits'} critical", crits >= hits * (0.8 if mini else 0.4))
    w = Play()
    foe = w.someone(0.5, 3.0)
    w.join(WATER, w.lp)
    w.attack(foe, "Criticals")
    w.tick("Criticals", times=8)
    check_that("does not jump in water, where hits cannot be critical", not w.pressed("Criticals")["jump"])
    w = Play()
    w.attack(w.someone(0.5, 3.0), "Criticals")
    w.tick("Criticals", times=40)
    check_that("stops when you stop attacking", not w.pressed("Criticals")["jump"])


def wtap():
    print("WTap")
    w = Play()
    foe = w.someone(0.5, 3.0)
    w.put_floats(w.u(w.lp + 0x248) + 24, [0.0, 0.0, 0.25])
    w.tick("WTap")
    check_that("leaves your keys alone before a hit", w.pressed("WTap")["w"])
    w.attack(foe, "WTap")
    keys = w.pressed("WTap")
    check_that("a hit lets go of W and sprint", not keys["w"] and not keys["sprint"] and keys["ahead"] == 0)
    w.tick("WTap", times=2)
    check_that("for two ticks", w.pressed("WTap")["w"] and w.sprints == [0, 0])
    w.tick("WTap")
    check_that("then sprints again", w.sprints[-1] == 1)
    w.attack(foe, "WTap")
    check_that("clicks that cannot hurt yet do not count", w.pressed("WTap")["w"])
    w.tick("WTap", times=8)
    w.attack(foe, "WTap")
    check_that("the next real hit does", not w.pressed("WTap")["w"])


def jumpreset():
    print("JumpReset")
    w = Play()
    w.tick("JumpReset")
    hurt = lambda: w.mu.mem_write(w.lp + 0x1C4, struct.pack("<i", 10))
    hurt()
    w.tick("JumpReset")
    check_that("jumps the moment you are hurt", w.pressed("JumpReset")["jump"])
    w.tick("JumpReset", times=3)
    check_that("once per hit", not w.pressed("JumpReset")["jump"])
    w.tick("JumpReset", times=10)
    w.leave(GROUND, w.lp)
    hurt()
    w.tick("JumpReset")
    check_that("not in mid-air", not w.pressed("JumpReset")["jump"])


def targetstrafe():
    print("TargetStrafe")
    import math
    for yaw in (0.0, 90.0, 200.0):
        w = Play()
        foe = w.someone(0.5, 4.0)
        w.put_floats(w.u(w.lp + 0x258), [0.0, yaw])
        state = w.u(w.lp + 0x248)
        w.tick("TargetStrafe")
        check_that("walks normally without a target", w.pressed("TargetStrafe")["w"] and not w.pressed("TargetStrafe")["a"])
        w.attack(foe, "TargetStrafe")
        x, z, angle, start, far = 0.5, 0.5, 0.0, None, []
        for t in range(160):
            w.put_floats(state, [x, 65.62, z, x, 65.62, z, 0.2, 0.0, 0.0])
            w.tick("TargetStrafe")
            if t % 10 == 0:
                w.attack(foe, "TargetStrafe")
            k = w.pressed("TargetStrafe")
            y = math.radians(yaw)                                             # walk where those keys go
            left, ahead = k["side"], k["ahead"]
            x += 0.2 * (-math.sin(y) * ahead + math.cos(y) * left)
            z += 0.2 * (math.cos(y) * ahead + math.sin(y) * left)
            now = math.atan2(z - 4.0, x - 0.5)
            if start is not None:
                angle += abs(math.remainder(now - start, 2 * math.pi))
            start = now
            far.append(math.hypot(x - 0.5, z - 4.0))
        check_that(f"looking {yaw:.0f}: goes round the target, {min(far[40:]):.1f} to {max(far[40:]):.1f} blocks away",
                   angle > 2 * math.pi and 1.6 < min(far[40:]) and max(far[40:]) < 3.6)
    check_that("does nothing without W", not any(w.pressed("TargetStrafe", forward=False)[k] for k in "wasd"))
    w.put_floats(state, [0.5, 65.62, 1.5, 0.5, 65.62, 1.5, 0.2, 0.0, 0.0])
    w.put_floats(w.u(w.lp + 0x258), [0.0, 0.0])
    w.edge = lambda x, z: x > 0.4
    ways = set()
    for _ in range(30):
        w.tick("TargetStrafe")
        k = w.pressed("TargetStrafe")
        ways.add(k["side"] >= 0)
    check_that("never steps towards a drop", ways == {True})


def crystalaura():
    """In the other block of modules, as it is in the client file. How it does against a server is tried in test_crystal_26_71.py."""
    print("CrystalAura")
    global EXTRAS
    own = EXTRAS; EXTRAS = BASE + 0x468000
    try: crystals()
    finally: EXTRAS = own


def crystals():
    floor = {(x, 63, z): "stone" for x in range(-6, 8) for z in range(-6, 12)}
    place = {**floor, (0, 63, 3): "obsidian", (3, 63, 1): "obsidian"}

    def ready(blocks, hp=20.0):
        w = Play(blocks)
        for name, number in (("obsidian", 49), ("bedrock", 7), ("stone", 1)):
            w.mu.mem_write(w.u(w.block(name) + 0x68) + 0x17E, struct.pack("<H", number))
        w.slots[0] = w.item("minecraft:diamond_sword")[0]
        w.slots[4] = w.item("minecraft:end_crystal", 64)[0]
        w.set_health(w.lp, hp)
        packet, table = w.alloc(0x200), w.alloc(0x20)
        w.q(packet, table), w.q(table + 8, GAME + 0x94A0), w.stub(GAME + 0x94A0, lambda: 0x90)
        game_tick = w.tick
        def tick(module, times=1):                                          # the game tells the server where you look after every tick
            for _ in range(times):
                game_tick(module)
                w.mu.mem_write(packet + 0x30, bytes(0x60))
                w.call(w.u(w.u(w.mods[module]) + 0xD8), w.mods[module], packet)
                w.view = w.floats(packet + 0x30, 2)
        w.tick = tick
        return w

    w = ready(place)
    w.tick("CrystalAura")
    check_that("does nothing without a player to fight", not w.built and not w.hits)
    foe = w.someone(0.5, 5.5)
    w.tick("CrystalAura")
    check_that("tells the server where it looks before it does anything", not w.built and w.view[0] > 20)
    w.tick("CrystalAura")
    check_that("places on the obsidian by the target", [b[0] for b in w.built] == [(0, 63, 3)])
    check_that("holding a crystal, then your sword again", w.built[0][1] == 4 and w.slot == 0 and w.packets == [4, 0])
    w.tick("CrystalAura", times=2)
    check_that("waits between actions", len(w.built) == 1)
    crystal = w.someone(0.5, 3.5, kind=71, name="")
    w.tick("CrystalAura", times=2)
    check_that("then blows it up", w.hits == [crystal] and len(w.swings) == 2)       # one swing for each

    w = ready(place)
    w.armor = 0
    w.someone(0.5, 5.5)
    w.tick("CrystalAura", times=8)
    check_that("not that close without armor", not w.built)
    w = ready(place, hp=6.0)
    w.someone(0.5, 5.5)
    w.someone(0.5, 1.8, kind=71, name="")
    w.tick("CrystalAura", times=8)
    check_that("never when it could kill you", not w.hits and not w.built)
    w = ready(floor)
    w.someone(0.5, 5.5)
    w.tick("CrystalAura", times=4)
    check_that("needs obsidian or bedrock", not w.built)
    w = ready({**place, (0, 64, 3): "stone"})
    w.someone(0.5, 5.5)
    w.tick("CrystalAura", times=4)
    check_that("and room on top", (0, 63, 3) not in [b[0] for b in w.built])
    w = ready(place)
    w.someone(0.5, 3.5)
    w.tick("CrystalAura", times=4)
    check_that("not where someone stands", (0, 63, 3) not in [b[0] for b in w.built])
    w = ready(place)
    w.slots[4] = None
    w.someone(0.5, 5.5)
    w.tick("CrystalAura", times=4)
    check_that("needs crystals", not w.built and w.slot == 0)


def targethud():
    print("TargetHUD")
    w = Play()
    foe = w.someone(0.5, 3.5, name="\u00a7bSteve", hp=13.4)
    w.tick("TargetHUD")
    w.run("TargetHUD", DRAW)
    check_that("hidden until you hit someone", not w.drawn)
    w.attack(foe, "TargetHUD")
    w.tick("TargetHUD")
    w.run("TargetHUD", DRAW)
    check_that("shows name, health and distance", w.drawn == ["Steve", "14 hp   3m   you lead"])
    for _ in range(3):
        w.tick("TargetHUD", times=10)
        w.attack(foe, "TargetHUD")
    w.tick("TargetHUD")
    w.drawn.clear()
    w.run("TargetHUD", DRAW)
    check_that("counts your combo", w.drawn[1].endswith("combo 4"))
    w.mu.mem_write(w.lp + 0x1C4, struct.pack("<i", 10))
    w.tick("TargetHUD")
    w.drawn.clear()
    w.run("TargetHUD", DRAW)
    check_that("until they hit you", "combo" not in w.drawn[1])
    w.leave(OWNERS, foe), w.leave(TYPES, foe)
    w.mu.mem_write(foe, b"\xcc" * 0x300)                                   # its memory is something else now
    w.tick("TargetHUD")
    w.drawn.clear()
    w.run("TargetHUD", DRAW)
    check_that("goes away when they leave", not w.drawn)


def vel(w, *v):
    at = w.u(w.lp + 0x248) + 24
    if v: w.put_floats(at, list(v))
    return w.floats(at, 3)


def flat(v): return (v[0] ** 2 + v[2] ** 2) ** 0.5


def autoweapon():
    print("AutoWeapon")
    def ready():
        w = Play()
        damage = {}
        def weapon(name, hits):
            stack, item = w.item(name)
            table = w.alloc(0x400)
            w.q(item, table), w.q(table + 0x120, GAME + 0x9500)
            damage[item] = hits
            return stack
        w.stub(GAME + 0x9500, lambda: damage.get(w.reg(UC_X86_REG_RCX), 0))
        w.slots[0], w.slots[2], w.slots[4], w.slots[6] = weapon("bread", 0), weapon("iron_sword", 6), weapon("diamond_axe", 7), weapon("diamond_sword", 7)
        return w, w.someone(0.5, 3.0)
    w, foe = ready()
    w.tick("AutoWeapon", times=3)
    check_that("leaves your hand alone when nobody fights", w.slot == 0 and not w.packets)
    w.attack(foe, "AutoWeapon"), w.tick("AutoWeapon")
    check_that("your click takes out the best one: the sword wins a tie", w.slot == 6 and w.packets == [6])
    w.tick("AutoWeapon", times=5), w.attack(foe, "AutoWeapon"), w.tick("AutoWeapon", times=5)
    check_that("and leaves it there", w.packets == [6])
    w.tick("AutoWeapon", times=45)
    check_that("puts back what you held after the fight", w.slot == 0 and w.packets == [6, 0])
    w.attack(foe, "AutoWeapon"), w.tick("AutoWeapon")
    w.slot = 3
    w.tick("AutoWeapon", times=60)
    check_that("your own choice wins", w.slot == 3)
    w, foe = ready()
    w.mu.mem_write(w.mods["AutoWeapon"] + 0x60, b"\0")
    w.attack(foe, "AutoWeapon"), w.tick("AutoWeapon", times=60)
    check_that("SwapBack off: stays", w.slot == 6)
    w, foe = ready()
    w.look(1), w.stub(BASE + 0x03C520, lambda: foe)
    w.tick("AutoWeapon")
    check_that("aiming alone does nothing", w.slot == 0)
    w.mu.mem_write(w.mods["AutoWeapon"] + 0x61, b"\1")
    w.tick("AutoWeapon")
    check_that("OnAim: aiming is enough", w.slot == 6)
    w, foe = ready()
    w.keys(0), w.attack(foe, "AutoWeapon"), w.tick("AutoWeapon")
    check_that("not in a menu", w.slot == 0)


def keeprange():
    print("KeepRange")
    w = Play()
    foe = w.someone(0.5, 2.5)                                                 # two blocks away, the limit is 2.6
    w.tick("KeepRange")
    check_that("walks normally before a fight", w.pressed("KeepRange")["w"])
    w.attack(foe, "KeepRange"), w.tick("KeepRange")
    k = w.pressed("KeepRange")
    check_that("lets go of W when close", not k["w"] and not k["sprint"] and k["ahead"] == 0 or k["s"])
    place = lambda away: w.put_floats(w.u(foe + 0x248), [0.5, 65.62, 0.5 + away])
    place(1.0); k = w.pressed("KeepRange")
    check_that("steps back when too close", k["s"] and k["ahead"] == -1 and not k["w"])
    w.edge = lambda x, z: z > 0.0
    k = w.pressed("KeepRange")
    check_that("but not over an edge", not k["s"] and not k["w"])
    place(3.5)
    check_that("walks up when far", w.pressed("KeepRange")["w"])
    check_that("without W it does nothing", not any(w.pressed("KeepRange", forward=False)[x] for x in "wasd"))
    place(1.0), w.tick("KeepRange", times=60)
    check_that("over when the fight is", w.pressed("KeepRange")["w"])


def juke():
    print("Juke")
    w = Play()
    foe = w.someone(0.5, 3.0)
    w.tick("Juke", times=3)
    check_that("walks straight without a target", not w.pressed("Juke")["a"] and not w.pressed("Juke")["d"])
    seen, runs = "", []
    for t in range(200):
        if t % 10 == 0: w.attack(foe, "Juke")
        w.tick("Juke")
        k = w.pressed("Juke")
        seen += "a" if k["a"] else "d" if k["d"] else "-"
        if not k["w"] or abs(k["side"] ** 2 + k["ahead"] ** 2 - 1) > 0.01: seen += "!"
    runs = [len(r) for r in seen.replace("ad", "a d").replace("da", "d a").split(" ")]
    check_that(f"left and right in uneven turns, still forward: {runs[1:9]}", "-" not in seen and "!" not in seen and len(set(runs[1:-1])) > 3 and max(runs) <= 16)
    w.mu.mem_write(w.move, bytes(0x64)), w.mu.mem_write(w.move + 0x11, b"\xa1"), w.put_floats(w.move + 0x24, [0.7, 0.7])
    at = w.mods["Juke"]; w.call(w.u(w.u(at) + MOVE), at, w.move)
    check_that("your own A or D wins", bytes(w.mu.mem_read(w.move + 0x11, 2)) == b"\xa1\0" and abs(w.floats(w.move + 0x24, 1)[0] - 0.7) < 1e-6)
    w.edge = lambda x, z: x > 0.4                                              # looking south, right is where x gets smaller
    bad = 0
    for t in range(60):
        if t % 10 == 0: w.attack(foe, "Juke")
        w.tick("Juke"); bad += w.pressed("Juke")["d"]
    check_that("never towards a drop", bad == 0)


def hittimer():
    print("HitTimer")
    w = Play()
    foe = w.someone(0.5, 3.0)
    w.tick("HitTimer"), w.run("HitTimer", DRAW)
    check_that("nothing without a fight", w.shapes == 0)
    fill = []
    s = w.stubs[BASE + 0x2E890]
    xs = []
    w.stubs[BASE + 0x2E890] = lambda: (xs.append(struct.unpack("<f", struct.pack("<I", w.reg(UC_X86_REG_XMM1) & 0xFFFFFFFF))[0]), 0)[1]
    w.attack(foe, "HitTimer")
    for _ in range(12):
        w.tick("HitTimer"); xs.clear(); w.run("HitTimer", DRAW); fill.append(round(max(xs[12:]) - 302.0) if xs[12:] else 0)
    check_that(f"fills up until they can be hurt again: {fill}", fill == sorted(fill) and fill[0] < 6 and fill[9] == 36 and fill[8] < 36)
    w.mu.mem_write(foe + 0x1C4, struct.pack("<i", 5))
    w.tick("HitTimer"); xs.clear(); w.run("HitTimer", DRAW)
    check_that("counts hits by others", round(max(xs[12:]) - 302.0) == 18)
    w.tick("HitTimer", times=70); xs.clear(); w.run("HitTimer", DRAW)
    check_that("gone after the fight", not xs)


def speed():
    print("Speed")
    for yaw, way in ((0.0, (0, 1)), (90.0, (-1, 0)), (180.0, (0, -1))):
        w = Play()
        w.put_floats(w.u(w.lp + 0x258), [0.0, yaw])
        w.pressed("Speed"), vel(w, 0.0, 0.0, 0.15), w.tick("Speed")
        v = vel(w)
        check_that(f"looking {yaw:.0f}: runs that way", abs(v[0] - 0.3 * way[0]) < 0.003 and abs(v[2] - 0.3 * way[1]) < 0.003 and v[1] == 0)
    vel(w, 0.0, 0.1, 0.0), w.leave(GROUND, w.lp), w.pressed("Speed"), w.tick("Speed")
    check_that("in the air too, without touching the height", abs(flat(vel(w)) - 0.38) < 0.003 and abs(vel(w)[1] - 0.1) < 1e-6)
    w.mu.mem_write(w.mods["Speed"] + 0x60, b"\0"), vel(w, 0.0, 0.1, 0.1), w.pressed("Speed"), w.tick("Speed")
    check_that("InAir off: only on the ground", abs(flat(vel(w)) - 0.1) < 1e-6)
    w = Play()
    vel(w, 0.0, 0.0, 0.9), w.pressed("Speed"), w.tick("Speed")
    check_that("never slows you down", abs(flat(vel(w)) - 0.9) < 1e-6)
    vel(w, 0.0, 0.0, 0.1), w.pressed("Speed", forward=False), w.tick("Speed")
    check_that("stands still without keys", abs(flat(vel(w)) - 0.1) < 1e-6)
    w.pressed("Speed"), w.tick("Speed", times=6), vel(w, 0.0, 0.0, 0.1), w.tick("Speed")
    check_that("old keys are forgotten", abs(flat(vel(w)) - 0.1) < 1e-6)
    w.join(WATER, w.lp), w.pressed("Speed"), w.tick("Speed")
    check_that("not in water", abs(flat(vel(w)) - 0.1) < 1e-6)


def longjump():
    print("LongJump")
    w = Play()
    w.pressed("LongJump"), vel(w, 0.0, 0.0, 0.15), w.tick("LongJump", times=2)
    check_that("nothing while walking", abs(flat(vel(w)) - 0.15) < 1e-6)
    w.leave(GROUND, w.lp), vel(w, 0.0, 0.33, 0.25), w.pressed("LongJump"), w.tick("LongJump")
    check_that("a jump is pushed on", abs(vel(w)[2] - 0.8) < 0.01 and abs(vel(w)[1] - 0.33) < 1e-6)
    vel(w, 0.0, 0.25, 0.7), w.pressed("LongJump"), w.tick("LongJump")
    check_that("once per jump", abs(vel(w)[2] - 0.7) < 1e-6)
    w.join(GROUND, w.lp), w.tick("LongJump"), w.leave(GROUND, w.lp), vel(w, 0.0, -0.08, 0.2), w.pressed("LongJump"), w.tick("LongJump")
    check_that("walking off an edge is not a jump", abs(vel(w)[2] - 0.2) < 1e-6)


def airstrafe():
    print("AirStrafe")
    w = Play()
    vel(w, 0.3, 0.1, 0.0), w.pressed("AirStrafe"), w.tick("AirStrafe")
    check_that("the ground is left alone", abs(vel(w)[0] - 0.3) < 1e-6)
    w.leave(GROUND, w.lp), w.pressed("AirStrafe"), w.tick("AirStrafe")
    v = vel(w)
    check_that("turns in the air at the same speed", abs(v[0]) < 0.002 and abs(v[2] - 0.3) < 0.002 and abs(v[1] - 0.1) < 1e-6)
    w.put_floats(w.mods["AirStrafe"] + 0x60, [50.0]), vel(w, 0.3, 0.1, 0.0), w.pressed("AirStrafe"), w.tick("AirStrafe")
    check_that("Control 50: half way", abs(vel(w)[0] - 0.15) < 0.002 and abs(vel(w)[2] - 0.15) < 0.002)


def fastfall():
    print("FastFall")
    def world(blocks):
        w = Play(blocks)
        w.tick("FastFall"), w.leave(GROUND, w.lp)
        return w
    w = world({(0, 61, 0): "stone"})
    vel(w, 0.1, -0.08, 0.0), w.tick("FastFall")
    check_that("drops off a ledge at once", vel(w)[1] == -1.0 and abs(vel(w)[0] - 0.1) < 1e-6)
    w = world({(0, 50, 0): "stone"})
    vel(w, 0.1, -0.08, 0.0), w.tick("FastFall")
    check_that("not into the deep", abs(vel(w)[1] + 0.08) < 1e-6)
    w = world({(0, 62, 0): "stone"})
    vel(w, 0.0, 0.3, 0.0), w.tick("FastFall"), vel(w, 0.0, -0.1, 0.0), w.tick("FastFall")
    check_that("a jump stays a jump", abs(vel(w)[1] + 0.1) < 1e-6)
    w.mu.mem_write(w.mods["FastFall"] + 0x60, b"\1"), w.tick("FastFall")
    check_that("Jumps on: those too", vel(w)[1] == -1.0)
    w = world({(0, 64, 0): "ladder", (0, 62, 0): "stone"})
    vel(w, 0.0, -0.15, 0.0), w.tick("FastFall")
    check_that("not on a ladder", abs(vel(w)[1] + 0.15) < 1e-6)


def parkour():
    print("Parkour")
    floor = {(x, 63, z): "stone" for x in (-1, 0, 1) for z in range(-2, 4)}     # ends at z = 4
    def run(blocks, v=0.153):
        """Runs along z and says where it jumped."""
        w, z = Play(blocks), 0.5
        for _ in range(40):
            w.put_floats(w.u(w.lp + 0x248), [0.5, 65.62, z, 0.5, 65.62, z, 0.0, 0.0, v])
            w.put_floats(w.u(w.lp + 0x250), [0.2, 64.0, z - 0.3, 0.8, 65.8, z + 0.3])
            w.tick("Parkour")
            if w.pressed("Parkour")["jump"]: return z
            z += v + 0.13
            if z - 0.3 > 4.0: return None if len(blocks) == len(floor) else z
        return -1
    z = run(floor)
    check_that(f"jumps in the last step before the edge: {z and round(z - 4.0, 2)} past it, 0.3 is the most", z is not None and 0.0 <= z - 4.0 <= 0.3)
    more = dict(floor); more.update({(x, 62, z): "stone" for x in (-1, 0, 1) for z in range(4, 9)})
    check_that("walks down a single step", (run(more) or 9) > 4.3)
    check_that("sneaking stays on the ground", run(floor, 0.035) in (None, -1))
    w = Play(floor)
    w.put_floats(w.u(w.lp + 0x250), [0.2, 64.0, 3.95, 0.8, 65.8, 4.55]), vel(w, 0.0, 0.0, 0.15), w.leave(GROUND, w.lp), w.tick("Parkour")
    check_that("not in mid-air", not w.pressed("Parkour")["jump"])


def fastswim():
    print("FastSwim")
    w = Play()
    vel(w, 0.0, 0.0, 0.05), w.pressed("FastSwim"), w.tick("FastSwim")
    check_that("nothing on land", abs(flat(vel(w)) - 0.05) < 1e-6)
    w.join(WATER, w.lp), w.pressed("FastSwim"), w.tick("FastSwim")
    check_that("swims faster", abs(vel(w)[2] - 0.33) < 0.003 and vel(w)[1] == 0)
    w.mu.mem_write(w.move, bytes(0x64)), w.mu.mem_write(w.move + 0x10, b"\x80")
    at = w.mods["FastSwim"]; w.call(w.u(w.u(at) + MOVE), at, w.move)
    vel(w, 0.0, 0.02, 0.0), w.tick("FastSwim")
    check_that("jump swims up", vel(w)[1] > 0.2)


PARTS = (registering, bots, autotool, refill, toolsaver, blockinfo, playeralert, lowhealth,
         criticals, wtap, jumpreset, targetstrafe, crystalaura, targethud,
         autoweapon, keeprange, juke, hittimer, speed, longjump, airstrafe, fastfall, parkour, fastswim)


def run_part(number):
    out = io.StringIO()
    with redirect_stdout(out):
        try:
            PARTS[number]()
        except Exception as error:                                        # one broken part must not hide the others
            check_that(f"{PARTS[number].__name__} ran to the end ({type(error).__name__}: {error})", False)
    return out.getvalue(), list(fix.failures)


def main():
    failures = []
    with ProcessPoolExecutor(6) as workers:
        for text, failed in workers.map(run_part, range(len(PARTS))):
            print(text, end="")
            failures += [f for f in failed if f not in failures]
    print("\n" + ("all extra module checks passed" if not failures else f"{len(failures)} FAILED: " + "; ".join(failures)))
    raise SystemExit(bool(failures))


if __name__ == "__main__":
    main()
