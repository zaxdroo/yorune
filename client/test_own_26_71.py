#!/usr/bin/env python3
"""Your own modules: translated by the launcher's own code and run by the built client in a small fake world.

Usage: py test_own_26_71.py        (needs Rust, for the launcher's translator)
"""
import os, struct, subprocess, sys, tempfile
from concurrent.futures import ProcessPoolExecutor
from contextlib import redirect_stdout
from pathlib import Path
import io

from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_R8, UC_X86_REG_R9, UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_RSP

import test_extras_26_71 as extras
import test_fix_26_71 as fix
from test_extras_26_71 import ATTACK, BASE, DISABLE, DRAW, ENABLE, GAME, MOVE, TICK, Play, check_that

ROOT = Path(__file__).resolve().parent
LAUNCHER = next(p for p in (ROOT / "yorune-launcher", ROOT.parent / "launcher") if p.is_dir())
CLIENT = ROOT / "Yorune_26_71.dll"
MODULES = {
    "jump": 'name HighJump\nabout Jump higher\ncategory Movement\nnumber Power 0.6 from 0.1 to 2 "How high"\nswitch Ground on "On the ground"\nwhen tick\nif (player.ground or not Ground) and key("SPACE")\nplayer.vy = Power\nend\nend',
    "maths": 'name Maths\nwhen tick\na = 2 + 3 * 4 - 10 / 4\nb = (2 + 3) * 4 % 7\nc = -a + abs(-3) + min(4, 9) + max(4, 9)\nd = floor(-1.5) + round(2.5) + sqrt(81)\ne = 1 < 2 and 3 >= 3 and not (2 == 3) or 1 != 1\nn = 0\nrepeat 5\nn += 2\nend\nwhile n > 3\nn -= 3\nend\nif a > 100\nf = 1\nelse if a > 10\nf = 2\nelse\nf = 3\nend\nprint "{a} {b} {c} {d} {e} {n} {f} {sin(30)} {cos(180)} {1 / 0}"\nend',
    "loop": 'name Endless\nwhen tick\nprint "begin"\nwhile 1\nx = 1\nend\nend',
    "memory": 'name Memory\nwhen tick\nstate = pointer(player.address + offset("Actor.state"))\nprint "eyes {float(state + 0x4)} hurt {int(player.address + offset("Actor.hurtTime"))}"\nset_float(state + 0x1C, 0.25)\nend',
    "bad": 'name BadAddress\nwhen tick\nprint "before"\nx = float(0x123456789AB)\nprint "after"\nend',
    "fight": 'name Fighter\nnumber Range 5 from 1 to 9\nwhen tick\nif near(Range)\nprint "at {target.distance}, health {target.health}, player {target.player}"\nattack()\nend\nend\nwhen attack\nprint "hit {target.health}"\nend',
    "draw": 'name Painter\nwhen draw\nbox(10, 10, 50, 5, "#FF5533")\ntext(10, 20, "Speed {player.vx * 10}", 1, "white")\nend\nwhen start\nsay "Hello {player.health}"\nend\nwhen stop\nprint "bye"\nend',
    "move": 'name Walker\nwhen move\nmove.ahead = 1\nmove.left = -5\nsprint()\njump()\nend',
    "blocks": 'name Blocks\nwhen tick\nif block(0, 64, 2) == "stone" and solid(0, 64, 2) and not solid(0, 70, 0)\nprint "held {held() == "diamond_sword"} torches {count("torch")} slot {player.slot}"\nplayer.slot = 3\nend\nend',
    "keeps": 'name Keeps\nwhen tick\nn += 1\nprint "{n}"\nend',
}


class Own(Play):
    """The client with a file of your own modules in its folder, and Windows' file functions played by Python."""

    def __init__(self, data, blocks=None):
        self.files, self.handles, self.wrote = {"own_modules.bin": data}, {}, {}
        self.missing, self.clock = None, 1000
        old, extras.EXTRAS = extras.EXTRAS, BASE + 0x488000
        try: super().__init__(blocks)
        finally: extras.EXTRAS = old

    def call(self, at, *args):
        if self.missing is None:                                                # the first call registers the modules: Windows has to be there
            self.missing = []
            self.mu.mem_write(BASE, CLIENT.read_bytes()[:0x400])                 # the file's head, as Windows loads it
            names = ["CreateFileW", "ReadFile", "WriteFile", "CloseHandle", "GetEnvironmentVariableW", "IsBadWritePtr"]
            self.procs = {n: GAME + 0x9500 + 16 * i for i, n in enumerate(names)}
            here = {GAME + 0x9600: lambda: 0x1234, GAME + 0x9610: self.proc, **{self.procs[n]: getattr(self, "win_" + n) for n in names}}
            for a, f in here.items():
                self.stubs[a] = f
                self.mu.hook_add(UC_HOOK_CODE, self.on_code, begin=a, end=a)
            self.old_module = self.u(BASE + 0x339FD8)
            self.q(BASE + 0x339FE0, GAME + 0x9610)
            self.stubs[BASE + 0x0026A0] = lambda: self.clock
        self.q(BASE + 0x339FD8, GAME + 0x9600)
        try: return super().call(at, *args)
        finally: self.q(BASE + 0x339FD8, self.old_module)

    def cstr(self, at):
        out = b""
        while (c := bytes(self.mu.mem_read(at, 1))) != b"\0": out += c; at += 1
        return out.decode()

    def wide(self, at):
        out = ""
        while c := struct.unpack("<H", bytes(self.mu.mem_read(at, 2)))[0]: out += chr(c); at += 2
        return out

    def proc(self): return self.procs.get(self.cstr(self.reg(UC_X86_REG_RDX)), 0)

    def win_GetEnvironmentVariableW(self):
        s = "C:\\Data"; self.mu.mem_write(self.reg(UC_X86_REG_RDX), s.encode("utf-16le") + b"\0\0"); return len(s)

    def win_CreateFileW(self):
        name = self.wide(self.reg(UC_X86_REG_RCX)); assert name.startswith("C:\\Data\\Yorune\\"), name
        name = name.rsplit("\\", 1)[1]
        if self.reg(UC_X86_REG_RDX) & 0x40000000: self.wrote[name] = b""
        elif name not in self.files: return 0xFFFFFFFFFFFFFFFF
        h = 0x100 + len(self.handles); self.handles[h] = [name, 0]; return h

    def win_ReadFile(self):
        h = self.handles[self.reg(UC_X86_REG_RCX)]; part = self.files[h[0]][h[1]:h[1] + (self.reg(UC_X86_REG_R8) & 0xFFFFFFFF)]
        self.mu.mem_write(self.reg(UC_X86_REG_RDX), part); h[1] += len(part); self.mu.mem_write(self.reg(UC_X86_REG_R9), struct.pack("<I", len(part))); return 1

    def win_WriteFile(self):
        h = self.handles[self.reg(UC_X86_REG_RCX)]; self.wrote[h[0]] += bytes(self.mu.mem_read(self.reg(UC_X86_REG_RDX), self.reg(UC_X86_REG_R8) & 0xFFFFFFFF)); return 1

    def win_CloseHandle(self): return 1
    def win_IsBadWritePtr(self): return 0 if self.reg(UC_X86_REG_RCX) < 0x100000000000 else 1

    def later(self, ms=1000): self.clock += ms

    def status(self):
        head, _, said = self.wrote.get("own_status.txt", b"").decode().partition("--\n")
        rows = [l.split("\t") for l in head.splitlines()[1:]]
        return {r[0]: r[1:] for r in rows}, said.splitlines()

    def words(self, name, times=1):
        for _ in range(times): self.run(name); self.later()
        self.run(name)
        return self.status()


def scene(name):
    data = {p.stem: p.read_bytes() for p in Path(os.environ["OWN_TO"]).glob("*.bin")}
    f32 = lambda w, at: struct.unpack("<f", bytes(w.mu.mem_read(at, 4)))[0]
    if name == "adding":
        w = Own(data["jump"])
        check_that("your module is added next to all the others", "HighJump" in w.mods and "XrayBot" in w.mods and "AutoTool" in w.mods)
        check_that("its settings too", ("Power", "How high") in w.settings and ("Ground", "On the ground") in w.settings)
        table = w.u(w.mods["HighJump"])
        check_that("every function it answers exists", all(BASE <= w.u(table + 8 * i) < BASE + 0x5A0000 for i in range(40)))
        check_that("the launcher is told that it is fine", w.status()[0].get("HighJump", [""])[0] == "ok")
        w.put_floats(w.mods["HighJump"] + 0x60, [0.6]); w.mu.mem_write(w.mods["HighJump"] + 0x68, b"\1")
        speed = w.u(w.lp + 0x248) + 28
        w.put_floats(speed, [0.0]); w.run("HighJump"); check_that("nothing without the key", f32(w, speed) == 0.0)
        w.mu.mem_write(BASE + 0x3BA338 + 0x20, b"\1"); w.run("HighJump"); check_that("with the key it jumps as high as the setting says", abs(f32(w, speed) - 0.6) < 1e-5)
        w.put_floats(speed, [0.0]); w.keys(False); w.run("HighJump"); check_that("not while a menu is open", f32(w, speed) == 0.0)
    if name == "maths":
        said = Own(data["maths"]).words("Maths")[1]
        # 11.5 | 20 % 7 | -11.5+3+4+9 | -2+3+9 | 1 | 10 -> 1 | 2 | 0.5 | -1 | 0
        check_that("counting, comparing, loops and choices", said and said[0] == "Maths: 11.5 6 4.5 10 1 1 2 0.5 -1 0")
        if not said or said[0] != "Maths: 11.5 6 4.5 10 1 1 2 0.5 -1 0": print("      ", said[:2])
    if name == "loop":
        w = Own(data["loop"]); rows, said = w.words("Endless", 3)
        check_that("a loop without an end is stopped, and says where", rows["Endless"][0] == "failed" and "for ever" in rows["Endless"][2] and int(rows["Endless"][1]) in (4, 5))
        check_that("it is switched off after that, not tried again and again", sum("begin" in l for l in said) == 1 and len(w.popups) == 1)
        w.run("Endless", ENABLE); w.later(); w.run("Endless"); check_that("switching it on again gives it another try", sum("begin" in l for l in (w.later(), w.run("Endless"), w.status()[1])[2]) == 2)
    if name == "memory":
        w = Own(data["memory"]); state = w.u(w.lp + 0x248); w.put_floats(state, [1.0, 65.5, 2.0]); w.mu.mem_write(w.lp + 0x1C4, struct.pack("<i", 7))
        said = w.words("Memory")[1]
        check_that("reads the game's memory with the offsets' names", said[0] == "Memory: eyes 65.5 hurt 7")
        check_that("and changes it", f32(w, state + 28) == 0.25)
    if name == "bad":
        w = Own(data["bad"]); rows, said = w.words("BadAddress")
        check_that("a wrong address stops the module, not the game", rows["BadAddress"][0] == "failed" and rows["BadAddress"][1] == "4" and "nothing is at that address" in rows["BadAddress"][2] and not any("after" in l for l in said))
    if name == "fight":
        w = Own(data["fight"]); w.put_floats(w.mods["Fighter"] + 0x60, [5.0]); w.words("Fighter")
        check_that("nobody near: no hit", not w.hits)
        a = w.someone(0.5, 3.0, hp=14.0); said = w.words("Fighter")[1]
        if a:
            check_that("finds who is near and hits", bool(w.hits) and w.hits[0] == a and any("health 14, player 1" in l for l in said))
            w.call(w.u(w.u(w.mods["Fighter"]) + ATTACK), w.mods["Fighter"], a); w.later(); w.run("Fighter")
            check_that("\"when attack\" knows whom you hit", any("hit 14" in l for l in w.status()[1]))
    if name == "draw":
        w = Own(data["draw"]); before = w.shapes; w.put_floats(w.u(w.lp + 0x248) + 24, [0.215]); w.run("Painter", DRAW)
        check_that("draws a box and words", w.shapes > before and any("Speed 2.15" in str(d) for d in w.drawn))
        w.run("Painter", ENABLE); check_that("\"when start\" and say", w.popups == ["Hello 20"])
        w.run("Painter", DISABLE); w.later(); w.run("Painter"); w.later(); w.run("Painter"); check_that("\"when stop\"", any("bye" in l for l in w.status()[1]))
    if name == "move":
        w = Own(data["move"]); w.mu.mem_write(w.move, bytes(0x40)); w.call(w.u(w.u(w.mods["Walker"]) + MOVE), w.mods["Walker"], w.move)
        check_that("changes your movement keys, within their limits", f32(w, w.move + 0x28) == 1.0 and f32(w, w.move + 0x24) == -1.0 and w.mu.mem_read(w.move + 0x10, 1)[0] & 0x80 and w.mu.mem_read(w.move + 0x11, 1)[0] & 1)
    if name == "blocks":
        w = Own(data["blocks"], {(0, 64, 2): "stone"}); w.slots[0] = w.item("minecraft:diamond_sword")[0]; w.slots[4] = w.item("minecraft:torch", 12)[0]
        w.item_at = lambda: (lambda i: w.slots[i] if i < 9 and w.slots[i] else w.empty)(w.reg(UC_X86_REG_RDX) & 0xFFFFFFFF); w.stubs[GAME + 0x9200] = w.item_at
        said = w.words("Blocks")[1]
        check_that("blocks, what you hold and what you have", said and said[0] == "Blocks: held 1 torches 12 slot 1")
        check_that("chooses a slot", w.slot == 2)
        if not said or "held 1" not in said[0]: print("      ", said[:3])
    if name == "changes":
        w = Own(data["keeps"]); w.words("Keeps", 2)
        new = bytearray(data["keeps"]); new[12:16] = struct.pack("<I", 77); i = new.index(struct.pack("<d", 1.0)); new[i:i + 8] = struct.pack("<d", 100.0); w.files["own_modules.bin"] = bytes(new)
        said = w.words("Keeps", 2)[1]; check_that("a change is taken over while you play", "Keeps: 100" in said and "Keeps: 5" not in said)
        other = bytearray(data["jump"]); other[12:16] = struct.pack("<I", 78); w.files["own_modules.bin"] = bytes(other); rows = w.words("Keeps", 2)[0]
        check_that("a module that is gone stops", rows["Keeps"][0] == "gone")
        same = bytearray(data["jump"]); w2 = Own(bytes(same)); same[12:16] = struct.pack("<I", 9); same[24 + 68 + 36:24 + 68 + 40] = struct.pack("<f", 0.9); w2.files["own_modules.bin"] = bytes(same)
        check_that("changed settings need a new start, and it says so", "settings changed" in w2.words("HighJump", 2)[0]["HighJump"][2])
    if name == "damaged":
        good = data["jump"]; calm = 0; import random; rnd = random.Random(5)
        for i in range(24):
            b = bytearray(good)
            if i == 0: b = b""
            elif i == 1: b = good[:30]
            elif i == 2: b[8:12] = b"\1\2\3\4"                                     # made for another client
            else:
                for _ in range(rnd.randint(1, 12)): b[rnd.randrange(8, len(b))] = rnd.randrange(256)
            try:
                w = Own(bytes(b))
                for m in w.mods:
                    if m not in ("XrayBot", "BaseFinder", "AimAssist", "LagSwitch", "CrystalAura", "AutoCrystal") and m not in extras.NAMES: w.run(m), w.run(m, DRAW), w.run(m, ENABLE)
                calm += 1
                if i == 2: told = any("another client" in l for l in w.status()[1]) or w.status() == ({}, [])
            except Exception as e: print("      ", i, type(e).__name__, e)
        check_that("damaged files do no harm", calm == 24); check_that("one for another client is not run", told)
        w = Own(good); w.files.clear(); check_that("nor does a missing file", w.words("HighJump", 2) is not None)
    if name == "none":
        w = Own(b""); check_that("without own modules everything is as before", sorted(w.mods) == sorted(extras.NAMES + ["XrayBot", "BaseFinder", "AimAssist", "LagSwitch", "CrystalAura", "AutoCrystal"]) and not w.popups)


def part(name):
    out = io.StringIO()
    with redirect_stdout(out):
        try: scene(name)
        except Exception as e: check_that(f"{name} ran to the end ({type(e).__name__}: {e})", False)
    return out.getvalue(), list(fix.failures)


def main():
    with tempfile.TemporaryDirectory() as t:
        (Path(t) / "in").mkdir(); (Path(t) / "out").mkdir()
        for n, text in MODULES.items(): (Path(t) / "in" / f"{n}.txt").write_text(text, encoding="utf-8")
        os.environ.update(OWN_FROM=str(Path(t) / "in"), OWN_TO=str(Path(t) / "out"), OWN_CLIENT=str(CLIENT))
        r = subprocess.run(["cargo", "test", "--release", "--offline", "--quiet", "translate_folder", "--", "--ignored"], cwd=LAUNCHER, capture_output=True, text=True)
        if r.returncode: print(r.stdout[-1500:], r.stderr[-1500:]); return 1
        bad = []
        with ProcessPoolExecutor(6) as pool:
            for text, failed in pool.map(part, ["adding", "maths", "loop", "memory", "bad", "fight", "draw", "move", "blocks", "changes", "damaged", "none"]):
                print(text, end=""); bad += [f for f in failed if f not in bad]
    print("\n" + ("all checks of your own modules passed" if not bad else f"{len(bad)} FAILED: " + "; ".join(bad)))
    return bool(bad)


if __name__ == "__main__": sys.exit(main())
