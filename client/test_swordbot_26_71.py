#!/usr/bin/env python3
"""Runs the compiled SwordBot code, old and new, against the same scripted opponent.

The bot code is real; the fight is a simple model (flat ground, rough knockback, one opponent),
so the numbers compare the two bots with each other. They do not predict real matches.
Usage: py test_swordbot_26_71.py
"""
from concurrent.futures import ProcessPoolExecutor
import math
import random
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_RIP, UC_X86_REG_XMM3

import check_modules_26_71 as check
import test_fix_26_71 as world

ROOT = check.ROOT
BASE = check.BASE
OLD = ROOT / "test_baseline" / "swordbot"
FLAGS = ["-O2", "-fno-tree-slp-vectorize", "-fno-jump-tables", "-ffreestanding", "-mno-stack-arg-probe",
         "-fno-asynchronous-unwind-tables"]
# SwordBotState fields, by offset
FIELDS = dict(want_sprint=19, in_fwd=20, in_back=21, in_left=22, in_right=23, in_jump=24)
AIM_YAW = 36
failures = []


def symbols(source):
    """Addresses of the bot's functions and state, from a rebuild of the same source."""
    with tempfile.TemporaryDirectory() as t:
        script = Path(t) / "l.ld"
        script.write_text("ENTRY(hbext_entry_table)\nSECTIONS { . = 0x18041C000; .text : { *(.text.entry) *(.text*) }\n"
                          ".rdata ALIGN(16) : { *(.rodata*) *(.rdata*) } .data ALIGN(16) : { *(.data*) }\n"
                          ".bss ALIGN(16) : { *(.bss*) *(COMMON) }\n"
                          "/DISCARD/ : { *(.pdata*) *(.xdata*) *(.eh_frame*) *(.reloc*) } }\n")
        subprocess.run(["gcc", *FLAGS, "-c", str(source), "-o", f"{t}/h.o"], check=True, capture_output=True)
        subprocess.run(["ld", "-T", str(script), "-o", f"{t}/h.exe", f"{t}/h.o"], check=True, capture_output=True)
        out = subprocess.run(["nm", f"{t}/h.exe"], check=True, capture_output=True, text=True).stdout
    return {name: int(addr, 16) for addr, _, name in (line.split() for line in out.splitlines() if len(line.split()) == 3)}


class Arena(world.World):
    def __init__(self, dll_path, names, blocks=None, blob=None, **settings):
        real_root = check.ROOT
        dll = check.Dll(dll_path)
        floor = {(x, 63, z): "stone" for x in range(-24, 25) for z in range(-24, 25)} if blocks is None else blocks
        original = check.Dll
        check.Dll = lambda _path: dll            # World loads whichever build is under test
        try:
            super().__init__(floor)
        finally:
            check.Dll = original
        self.mu.hook_del(self.all_code)          # per-address hooks below are far faster
        if blob:                                 # try other bot code without rebuilding the DLL
            self.mu.mem_write(BASE + 0x41C000, blob)
        self.names = names
        self.now = 1000
        self.hp = {}
        self.attacks = []
        self.lp = self.actor(0.5, 0.5, lp=True)
        self.target = self.actor(0.5, 8.5)
        self.hp[self.lp] = self.hp[self.target] = 20.0

        mod = self.mod = self.alloc(0x100)
        options = dict(move=1, sword=0, strafe=1, wtap=1, crits=0, silent=0, mobs=1, eat=0, smart=1, edge=1)
        options.update(settings)
        for offset, key in ((0x60, "move"), (0x61, "sword"), (0x62, "strafe"), (0x63, "wtap"), (0x64, "crits"),
                            (0x65, "silent"), (0x66, "mobs"), (0x67, "eat"), (0x7A, "smart"), (0x7B, "edge")):
            self.mu.mem_write(mod + offset, bytes([options[key]]))
        self.put_floats(mod + 0x68, [3.0, 18.0, 12.0, 13.0])     # range, chase range, CPS, gap HP

        self.gm = self.alloc(0x40)
        table = self.alloc(0x100)
        self.q(self.gm, table)
        lp_table = self.alloc(0x800)
        self.q(self.lp, lp_table)
        self.attr = {}
        stubs = {
            BASE + 0x07A140: self.get_attr, BASE + 0x24B0: lambda: 0, BASE + 0x25C0: lambda: 1,
            BASE + 0x26A0: lambda: self.now, BASE + 0x1260: lambda: 1,
        }
        for slot, offset, at, action in ((table, 0x78, 0x9200, self.on_attack),
                                         (lp_table, 0x470, 0x9300, lambda: 0),
                                         (lp_table, 0x368, 0x9400, lambda: 0)):
            self.q(slot + offset, world.GAME + at)
            stubs[world.GAME + at] = action
        stubs[BASE + 0x9D160] = self.for_each
        self.stubs.update(stubs)
        self.stubs.pop(world.GAME + 0x9000)
        self.stubs[world.GAME + 0x9000] = lambda: 0 if self.is_mapped(self.reg(UC_X86_REG_RCX)) else 1
        for address in self.stubs:
            self.mu.hook_add(UC_HOOK_CODE, self.on_code, begin=address, end=address)
        self.holder = self.alloc(8)
        self.q(self.holder, self.target)
        self.call(names["swordbot_on_enable"], mod)

    def get_attr(self):
        actor, which = self.reg(UC_X86_REG_RCX), self.reg(UC_X86_REG_RDX) & 0xFFFFFFFF
        value = {7: self.hp.get(actor, 20.0), 14: 0.0, 1: 20.0}.get(which, 0.0)
        at = self.attr.setdefault((actor, which), self.alloc(0x80))
        self.put_floats(at + 0x7C, [value])
        return at

    def on_attack(self):
        self.attacks.append(self.now)
        return 1

    def for_each(self):
        function = self.reg(UC_X86_REG_RDX)
        self.mu.reg_write(UC_X86_REG_RCX, function)
        self.mu.reg_write(UC_X86_REG_RDX, self.holder)
        self.mu.reg_write(UC_X86_REG_RIP, self.u(self.u(function) + 16))

    def place(self, actor, x, y, z, vx=0.0, vy=0.0, vz=0.0, yaw=0.0):
        self.put_floats(self.u(actor + 0x248), [x, y + 1.62, z, x - vx, y + 1.62 - vy, z - vz, vx, vy, vz])
        self.put_floats(self.u(actor + 0x250), [x - 0.3, y, z - 0.3, x + 0.3, y + 1.8, z + 0.3, 0.6, 1.8])
        self.put_floats(self.u(actor + 0x258), [0.0, yaw])

    def tick(self):
        """One game tick of the bot. Returns what it pressed and whether it attacked."""
        before = len(self.attacks)
        self.call(self.names["swordbot_on_tick"], self.mod, self.gm)
        state = bytes(self.mu.mem_read(self.names["g_sb"], 64))
        keys = {name: state[offset] for name, offset in FIELDS.items()}
        keys["yaw"] = struct.unpack_from("<f", state, AIM_YAW)[0]
        keys["attacked"] = len(self.attacks) > before
        return keys


class Fighter:
    def __init__(self, x, z, yaw):
        self.x, self.y, self.z, self.yaw = x, 0.0, z, yaw
        self.vx = self.vy = self.vz = 0.0
        self.hurt = 0            # ticks of immunity left
        self.hits = self.sprint_hits = 0
        self.fresh_sprint = False

    @property
    def grounded(self):
        return self.y <= 0.0

    def walk(self, forward, side, sprint, jump):
        rad = math.radians(self.yaw)
        fx, fz = -math.sin(rad), math.cos(rad)
        sx, sz = fz, -fx                                    # left of where we face
        wx, wz = fx * forward + sx * side, fz * forward + sz * side
        length = math.hypot(wx, wz)
        speed = 0.28 if sprint and forward > 0 else 0.216
        if length:
            wx, wz = wx / length * speed, wz / length * speed
        grip = 0.55 if self.grounded else 0.12
        self.vx += (wx - self.vx) * grip
        self.vz += (wz - self.vz) * grip
        if jump and self.grounded:
            self.vy = 0.42

    def move(self):
        self.x += self.vx
        self.z += self.vz
        self.y = max(0.0, self.y + self.vy)
        self.vy = 0.0 if self.y == 0.0 and self.vy < 0 else (self.vy - 0.08) * 0.98
        self.hurt = max(0, self.hurt - 1)


def strike(attacker, victim, sprinting):
    if victim.hurt:
        return 0.0
    dx, dz = victim.x - attacker.x, victim.z - attacker.z
    dist = math.hypot(dx, dz) or 1.0
    if math.hypot(max(dist - 0.3, 0.0), max(victim.y - attacker.y - 1.62, 0.0)) > 3.0:
        return 0.0
    push = 0.4
    if sprinting and attacker.fresh_sprint:
        push += 0.35
        attacker.sprint_hits += 1
        attacker.fresh_sprint = False
    if victim.grounded and victim.vy > 0:                   # jumped as the hit landed
        push *= 0.65
    victim.vx, victim.vz = dx / dist * push, dz / dist * push
    victim.vy = max(victim.vy, 0.36)
    victim.hurt = 10
    attacker.hits += 1
    return 1.5 if attacker.vy < -0.05 and not attacker.grounded else 1.0


STYLES = {  # turn rate per tick, ticks of reaction delay, distance it likes to hold
    "rusher": dict(turn=14.0, delay=0, hold=2.2),
    "slow aim": dict(turn=10.0, delay=4, hold=2.2),
    "keeps distance": dict(turn=14.0, delay=2, hold=3.0),
}


def fight(arena, seed, seconds=25, style="rusher"):
    """The opponent: turns at a limited rate, walks in, strafes at random, swings when lined up."""
    habit = STYLES[style]
    seen = []
    rng = random.Random(seed)
    bot, foe = Fighter(0.5, 0.5, 0.0), Fighter(0.5 + rng.uniform(-2, 2), 7.5, 180.0)
    side, side_left, swing_wait, sprint_off = 1, 0, 0, 0
    skill = rng.uniform(0.8, 1.2)
    sprint_ticks = close_ticks = 0
    for _ in range(int(seconds * 20)):
        arena.now += 50
        clamp = lambda f: (min(max(f.x, -20.0), 20.0), min(max(f.z, -20.0), 20.0))
        bot.x, bot.z = clamp(bot)
        foe.x, foe.z = clamp(foe)
        arena.hp[arena.lp], arena.hp[arena.target] = max(20.0 - foe.hits * 0.5, 1.0), max(20.0 - bot.hits * 0.5, 1.0)
        arena.place(arena.lp, bot.x, 64 + bot.y, bot.z, bot.vx, bot.vy, bot.vz, bot.yaw)
        arena.place(arena.target, foe.x, 64 + foe.y, foe.z, foe.vx, 0.0 if foe.grounded else foe.vy, foe.vz, foe.yaw)
        keys = arena.tick()

        dist = math.hypot(bot.x - foe.x, bot.z - foe.z)
        close_ticks += dist <= 3.3
        sprinting = bool(keys["want_sprint"])
        sprint_ticks += sprinting
        if not sprinting:
            bot.fresh_sprint = True
        bot.yaw += ((keys["yaw"] - bot.yaw + 180) % 360 - 180) * 0.8
        bot.walk(keys["in_fwd"] - keys["in_back"], keys["in_left"] - keys["in_right"], sprinting, keys["in_jump"])
        if keys["attacked"]:
            strike(bot, foe, sprinting)

        seen.append((bot.x, bot.z))
        aim_x, aim_z = seen[max(0, len(seen) - 1 - habit["delay"])]
        want = math.degrees(math.atan2(-(aim_x - foe.x), aim_z - foe.z))
        turn = (want - foe.yaw + 180) % 360 - 180
        foe.yaw += max(-habit["turn"] * skill, min(habit["turn"] * skill, turn))
        side_left -= 1
        if side_left <= 0:
            side, side_left = rng.choice((-1, 0, 1)), rng.randint(6, 22)
        sprint_off = max(0, sprint_off - 1)
        forward = 1 if dist > habit["hold"] and not sprint_off else 0
        if habit["hold"] > 2.5 and dist < habit["hold"] - 0.7 and foe.hurt:
            forward = -1
        if sprint_off:
            foe.fresh_sprint = True
        foe.walk(forward, side if dist < 5 else 0, forward > 0, False)
        swing_wait -= 1
        if swing_wait <= 0 and abs(turn) < 25 and dist < 3.3:
            swing_wait = rng.randint(1, 3)
            if strike(foe, bot, forward > 0):
                sprint_off = rng.randint(2, 4)
        bot.move()
        foe.move()
    ticks = int(seconds * 20)
    return bot.hits, foe.hits, bot.sprint_hits, sprint_ticks / ticks, close_ticks / ticks


def check_that(name, ok):
    print(f"  {'ok  ' if ok else 'FAIL'} {name}")
    if not ok:
        failures.append(name)


def behaviour(new, names):
    print("New behaviour, one tick at a time")
    floor = lambda upto, under=None: {**{(x, 63, z): "stone" for x in range(-6, 7) for z in range(-6, upto)},
                                      **({(x, 63, z): under for x in range(-6, 7) for z in range(upto, 9)} if under else {})}

    def first_ticks(blocks, **settings):
        arena = Arena(new, names, blocks=blocks, **settings)
        for _ in range(3):
            arena.now += 50
            arena.place(arena.lp, 0.5, 64, 0.5)
            arena.place(arena.target, 0.5, 64, 4.5, yaw=180)
            keys = arena.tick()
        return keys

    check_that("walks at a target over solid ground", first_ticks(floor(9))["in_fwd"] == 1)
    check_that("stops at a drop (EdgeSafe on)", first_ticks(floor(1))["in_fwd"] == 0)
    check_that("stops at lava (EdgeSafe on)", first_ticks(floor(1, "lava"))["in_fwd"] == 0)
    check_that("walks off when EdgeSafe is off", first_ticks(floor(1), edge=0)["in_fwd"] == 1)

    def after_a_hit(side):
        """Hit once, then keep the target just out of range looking slightly to one side of us."""
        arena = Arena(new, names)
        arena.now += 50
        arena.place(arena.lp, 0.5, 64, 0.5)
        arena.place(arena.target, 0.5, 64, 3.0, yaw=180)
        arena.tick()
        for _ in range(3):
            arena.now += 50
            arena.place(arena.target, 0.5, 64, 4.0, yaw=180 + 14 * side)
            keys = arena.tick()
        return keys

    # looking to one side puts us on the other side of their crosshair; keep going that way
    for side, key, other, aim in ((1, "right", "left", "left"), (-1, "left", "right", "right")):
        keys = after_a_hit(side)
        check_that(f"while waiting, strafes away from a crosshair pointing to its {aim}",
                   keys[f"in_{key}"] and not keys[f"in_{other}"])

    for label in ("sprints steadily at close range",):
        arena = Arena(new, names)
        log = []
        for _ in range(60):
            arena.now += 50
            arena.place(arena.lp, 0.5, 64, 0.5)
            arena.place(arena.target, 0.5, 64, 3.0, yaw=180)
            log.append(arena.tick())
        sprint = "".join("S" if k["want_sprint"] else "." for k in log)
        check_that(f"{label} (no on-off flicker)", "S.S.S" not in sprint)


def ratio(dll, names, settings, style):
    """Hits dealt for every hit taken, over 24 fights with one kind of opponent."""
    arena = Arena(dll, names, **settings)
    dealt = taken = 0
    for seed in range(900, 924):
        arena.call(names["swordbot_on_enable"], arena.mod)
        result = fight(arena, seed, style=style)
        dealt, taken = dealt + result[0], taken + result[1]
    return dealt / max(taken, 1)


def main():
    old_dll, new_dll = OLD / "Yorune_26_71.dll", ROOT / "Yorune_26_71.dll"
    old_names = symbols(OLD / "hitbox_bow_ext_26_71.c")
    new_names = symbols(ROOT / "hitbox_bow_ext_26_71.c")
    behaviour(new_dll, new_names)

    print("\nHits dealt / hits taken over 24 fights of 25 s per opponent (above 1.00 = winning)")
    print(f"  {'':22}" + "".join(f"{style:>16}" for style in STYLES))
    kinds = (("old bot", old_dll, old_names, dict(smart=0, edge=0)), ("new, SmartFight off", new_dll, new_names, dict(smart=0)),
             ("new, SmartFight on", new_dll, new_names, {}))
    with ProcessPoolExecutor(6) as workers:                                  # every opponent on its own, side by side
        rows = [[workers.submit(ratio, dll, names, settings, style) for style in STYLES] for label, dll, names, settings in kinds]
        for (label, *_), row in zip(kinds, rows):
            print(f"  {label:22}" + "".join(f"{job.result():>16.2f}" for job in row), flush=True)
    print("\nall behaviour checks passed" if not failures else f"\n{len(failures)} checks failed")
    return bool(failures)


if __name__ == "__main__":
    sys.exit(main())
