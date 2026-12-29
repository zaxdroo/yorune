#!/usr/bin/env python3
"""XrayBot in menus: runs the game's own movement step (ClientInputUpdateSystem) with the keys the bot holds, once with the game's
answer to "may the player move?" in a menu (no) and once with the bot's (yes).
Usage: py test_menu_keys_26_71.py [game.exe]"""
import struct, sys
from unicorn import UC_HOOK_CODE
from unicorn.x86_const import *
import test_camera_26_71 as camera
from test_fix_26_71 import check_that, failures
STEP, H, STOP, ASK = 0x7B696D0, 0x20000000, 0x7FF00000, 0x7FF00020


class Keys(camera.Game):
    def __init__(self):
        super().__init__(); mu = self.mu; mu.mem_map(0, 0x10000); self.asked = 0; self.answer = 0
        mu.reg_write(UC_X86_REG_GS_BASE, 0x1000); mu.mem_write(0x1058, struct.pack("<Q", 0x2000)); mu.mem_write(0x2000, struct.pack("<Q", 0x4000) * 128)      # thread-local storage, all zero
        mu.mem_write(ASK, b"\xc3" * 0x100)
        def ask(*_): self.asked += 1; mu.reg_write(UC_X86_REG_RAX, self.answer)
        def one(*_): mu.reg_write(UC_X86_REG_XMM0, 0x3F800000)
        def no(*_): mu.reg_write(UC_X86_REG_RAX, 0)
        for i, f in enumerate((ask, no, one)): mu.hook_add(UC_HOOK_CODE, f, begin=ASK + 16 * i, end=ASK + 16 * i)

    def step(self, answer, held):
        """held: the 16 bytes of keys. Gives the player's keys and movement after the game's step."""
        mu = self.mu; self.answer = answer; q = lambda a, v: mu.mem_write(a, struct.pack("<Q", v)); mu.mem_write(H, bytes(0x40000))
        P = [H + 0x1000 * i for i in range(20)]                                 # one page for every parameter
        move, asked = P[9], P[10]; mu.mem_write(move + 0x10, held); mu.mem_write(asked, held)
        nothing, there = H + 0x20000, H + 0x21000                               # two kinds of storage: without the player, and with
        q(there + 8, there + 0x100), q(there + 16, there + 0x108), q(there + 0x100, there + 0x800), q(there + 0x50, there + 0x200), q(there + 0x200, there + 0x400)
        for p, s in ((12, there), (13, nothing), (14, nothing), (15, nothing)): q(P[p], s)
        registry, table, thing, holder = H + 0x24000, H + 0x25000, H + 0x26000, H + 0x27000
        q(P[16], registry), q(registry + 0x30, registry + 0x200), q(registry + 0x38, registry + 0x208), q(registry + 0x50, registry + 0x300), q(registry + 0x58, registry + 0x330)
        q(registry + 0x310, holder), mu.mem_write(registry + 0x328, struct.pack("<I", 0xA8A30F19)), q(holder, thing), q(thing, table)
        for i in range(20): q(table + 8 * i, ASK + 16)
        q(table + 8, ASK), q(table + 0x38, ASK + 32), q(P[18], table)
        sp = 0x2F0000 - 8; mu.mem_write(sp, struct.pack("<Q", STOP) + bytes(32) + b"".join(struct.pack("<Q", p) for p in P[5:19]))
        for r, v in ((UC_X86_REG_RSP, sp), (UC_X86_REG_RCX, P[1]), (UC_X86_REG_RDX, P[2]), (UC_X86_REG_R8, P[3]), (UC_X86_REG_R9, P[4])): mu.reg_write(r, v)
        mu.emu_start(self.base + STEP, STOP, count=200000); assert mu.reg_read(UC_X86_REG_RIP) == STOP, hex(mu.reg_read(UC_X86_REG_RIP))
        b = bytes(mu.mem_read(move, 0x64)); return {"now": struct.unpack_from("<I", b, 0)[0], "held": struct.unpack_from("<I", b, 0x10)[0], "side": struct.unpack_from("<f", b, 0x24)[0], "ahead": struct.unpack_from("<f", b, 0x28)[0]}


def held(forward=0, back=0, left=0, right=0, jump=0):                            # as bot_move sets them
    b = bytearray(16); b[1] = 0x20 * forward | 0x40 * back | 0x80 * left; b[2] = right; b[0] = 0x80 * jump; return bytes(b)


if __name__ == "__main__":
    if not camera.GAME.exists(): print("Minecraft is not installed here: nothing to test"); sys.exit(0)
    print("The game's own movement step, in a menu"); g = Keys()
    r = g.step(0, held(forward=1, jump=1)); check_that("as it is: the keys are wiped, you stand still", g.asked == 1 and r["now"] == r["held"] == 0 and r["side"] == r["ahead"] == 0)
    r = g.step(1, held(forward=1)); check_that(f"with the bot's answer: forward ({r['ahead']:.2f})", r["ahead"] > 0.9 and abs(r["side"]) < 0.01 and r["now"] & 0x2000 and r["held"] & 0x2000)
    r = g.step(1, held(back=1)); check_that("back", r["ahead"] < -0.9 and abs(r["side"]) < 0.01)
    r = g.step(1, held(left=1)); s = g.step(1, held(right=1)); check_that("left and right", r["side"] > 0.9 and s["side"] < -0.9)
    r = g.step(1, held(forward=1, jump=1)); check_that("jumping", r["now"] & 0x80 and r["ahead"] > 0.9)
    r = g.step(1, held()); check_that("no key: stands still", r["side"] == r["ahead"] == 0)
    print("all key checks passed" if not failures else f"{len(failures)} FAILED"); sys.exit(1 if failures else 0)
