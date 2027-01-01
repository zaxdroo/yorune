#!/usr/bin/env python3
"""Windows puts the client at another address every time. This runs its own added code at such an address, as in the real game.

An address that is written into the added code and not corrected by Windows points nowhere then: that crashed the game on 2026-12-30.
Usage: py test_moved_26_71.py [client.dll]
"""
import os, struct, sys
from pathlib import Path
os.environ["YORUNE_BASE"] = "0x7ff80aeb0000"
FILE = Path(sys.argv.pop(1)).resolve() if len(sys.argv) > 1 else None
import check_modules_26_71 as check
import test_extras_26_71 as extras
GAME_FILE = check.GAME
from test_extras_26_71 import BASE, DISABLE, ENABLE, OWNERS, Play, TICK, TYPES, check_that, fix


def plain_code(d, at):
    """`mov byte ptr [rsp + 0x1xx], 0` has the bytes c6 84 24 xx 01 00 00 00, which read like 0x1xx2484c6, and `cmp byte ptr [rsp + 0x1xx], 0` has 80 bc 24 xx 01 00 00 00, with `dword` 83 bc 24. Only those, and only where the code
    before it leads exactly there. (The build scripts refuse real addresses as well, before the parts are put together.)"""
    if d[at:at + 3] not in (b"\xc6\x84\x24", b"\x80\xbc\x24", b"\x83\xbc\x24") or d[at + 7] != 0: return False
    from capstone import CS_ARCH_X86, CS_MODE_64, Cs
    ends = 0
    for back in range(24, 72):
        for i in Cs(CS_ARCH_X86, CS_MODE_64).disasm(d[at - back:at + 8], 0):
            if i.address == back: ends += i.mnemonic in ("mov", "cmp") and i.size == 8 and i.op_str.startswith(("byte ptr [rsp + ", "dword ptr [rsp + "))
    return ends >= 24


def written_addresses():
    print("Addresses written into the added code")
    d = (FILE or check.ROOT / "Yorune_26_71.dll").read_bytes(); pe, secs = check.layout(d)
    size, fixed, found = struct.unpack_from("<I", d, pe + 24 + 56)[0], set(check.relocations(d)), []
    names = [d[pe + 24 + struct.unpack_from("<H", d, pe + 20)[0] + 40 * i:][:8].rstrip(b"\0").decode() for i in range(len(secs))]
    for name, (vs, va, rs, raw) in zip(names, secs):
        if name not in (".hbext", ".cgui"): continue
        for at in range(raw, raw + min(vs, rs) - 7, 8):
            v = struct.unpack_from("<Q", d, at)[0]
            if check.FILE_BASE + 0x1000 <= v < check.FILE_BASE + size and at not in fixed and not plain_code(d, at): found.append(hex(va + at - raw))
    check_that(f"none that Windows does not correct {found[:4] or ''}", not found)
    check_that("the ones it does correct are known", len(fixed) > 1000)


def world():
    own = extras.EXTRAS; extras.EXTRAS = BASE + 0x468000
    try: w = Play()
    finally: extras.EXTRAS = own
    w.asked = []
    w.stubs[BASE + 0x1260] = lambda: (w.asked.append(1), 1)[1]
    return w


def aim():
    print("AimAssist, the real client file at another address")
    w = world(); f = lambda at, n=3: list(struct.unpack(f"<{n}f", bytes(w.mu.mem_read(at, 4 * n))))
    foe = w.actor(1.6, 3.4); w.enter(foe, 319, 6)
    for a, x, z in ((w.lp, 0.5, 0.5), (foe, 1.6, 3.4)):
        box = w.alloc(32); w.put_floats(box, [x - 0.3, 64.0, z - 0.3, x + 0.3, 65.8, z + 0.3]); w.q(a + 0x250, box)
        turn = w.alloc(16); w.put_floats(turn, [0.0, 0.0]); w.q(a + 0x258, turn)
    turn = w.u(w.lp + 0x258); w.put_floats(BASE + 0x3BA31C, [1 / 60])
    w.slots[0] = w.item("minecraft:diamond_sword")[0]
    w.run("AimAssist", ENABLE)
    w.run("AimAssist", TICK); check_that("it looks for walls between you and them, and does not crash", bool(w.asked))
    for _ in range(30): w.run("AimAssist", 0x80)
    yaw = f(turn, 2)[1]; check_that(f"the camera turns towards them ({yaw:.1f} degrees)", -21 < yaw < -8)
    w.put_floats(turn, [0.0, 0.0]); w.slots[0] = w.item("minecraft:bow")[0]; w.run("AimAssist", TICK), w.run("AimAssist", 0x80)
    check_that("not with a bow", f(turn, 2)[1] == 0)
    w.run("AimAssist", DISABLE)
    w = world(); no_files(w); w.run("XrayBot", 0x78), w.run("XrayBot", 0x80); check_that("XrayBot's card before its first tick", True)
    w = world(); before = w.u(w.gm); no_files(w)
    for slot in (0x40, 0x78, 0x80, 0xE8): w.run("XrayBot", slot)
    check_that("switched off, it runs through and leaves your clicks alone", w.u(w.gm) == before)


def no_body(w):
    from unicorn import UC_HOOK_CODE
    lp, at = w.u(BASE + 0x3BA1D8), fix.GAME + 0x9660                        # the player says it has no body
    if lp: w.stubs[at] = lambda: 0; w.mu.hook_add(UC_HOOK_CODE, w.on_code, begin=at, end=at); w.q(w.u(lp) + 0x358, at)


def no_files(w):
    """GetModuleHandleW and GetProcAddress: there are no files here."""
    from unicorn import UC_HOOK_CODE
    no_body(w)
    for at, imported, answer in ((fix.GAME + 0x9600, 0x339FD8, fix.GAME), (fix.GAME + 0x9610, 0x339FE0, 0)):       # GetModuleHandleW and GetProcAddress: no files here
        w.stubs[at] = lambda answer=answer: answer; w.mu.hook_add(UC_HOOK_CODE, w.on_code, begin=at, end=at); w.q(BASE + imported, at)


def locker():
    print("The Locker, the real client file at another address")
    w = world(); no_files(w); mouse = []; game, table = w.alloc(0x400), w.alloc(0x800); w.q(game, table); w.q(BASE + 0x3BA1C8, game); w.mu.mem_write(game + 0x200, b"\1")       # MinecraftGame: it takes the mouse, and lets it go
    from unicorn import UC_HOOK_CODE
    for at, slot, what in ((fix.GAME + 0x9620, 0x438, "taken"), (fix.GAME + 0x9630, 0x440, "free")):
        w.stubs[at] = lambda what=what: (mouse.append(what), 0)[1]; w.mu.hook_add(UC_HOOK_CODE, w.on_code, begin=at, end=at); w.q(table + slot, at)
    # the player's own function for its body, and a body without bones
    body = w.alloc(0x400); ring, mine = w.alloc(0x40), w.alloc(0x40); asked = []; lp_ = w.u(BASE + 0x3BA1D8); w.q(body, mine); w.q(body + 0xC0, lp_); w.q(body + 0x330, ring); w.q(ring, ring)
    for at, where, answer in ((fix.GAME + 0x9640, w.u(lp_) + 0x358, lambda: (asked.append(1), body)[1]), (fix.GAME + 0x9650, mine + 8, lambda: body)):
        w.stubs[at] = answer; w.mu.hook_add(UC_HOOK_CODE, w.on_code, begin=at, end=at); w.q(where, at)
    key = BASE + 0x3BA338 + 71; ask = lambda: w.call(BASE + 0x4F0028) & 0xFF
    at = fix.GAME + 0x9670; w.stubs[at] = lambda: (mouse.append("by itself"), 0)[1]; w.mu.hook_add(UC_HOOK_CODE, w.on_code, begin=at, end=at); w.q(BASE + 0x3BAAC8, at)
    # the client's own hook on "the game takes the mouse", from its question on: what comes before needs the storage of a thread
    start = w.alloc(64); w.mu.mem_write(start, bytes.fromhex("55564883ec28488d6c24204889ce48b8") + struct.pack("<Q", BASE + 0xAF648) + b"\xff\xe0")
    grabs = lambda: (w.call(start, game), mouse.count("by itself"))[1]
    w.run("XrayBot", 0x40), w.run("XrayBot", 0x80), w.run("XrayBot", 0x78); check_that("the wheel is shut", ask() == 0)
    check_that("with the wheel shut the game may take the mouse", grabs() == 1)
    check_that("both ways your body is drawn are hooked", 0xA4D570 in w.hooked and 0x6242A20 in w.hooked)
    check_that("the player is asked for its body", len(asked) > 0)
    w.mu.mem_write(key, b"\1"); w.run("XrayBot", 0x80), w.run("XrayBot", 0x78); check_that("the key opens it, and it is drawn", ask() == 1)
    notch = lambda: w.call(BASE + 0x4F0030, 0) & 0xFF; check_that("a notch of the scroll wheel is for the emotes", notch() == 1); w.run("XrayBot", 0x80), w.run("XrayBot", 0x78)
    check_that("with the wheel open it may not", grabs() == 1)
    w.mu.mem_write(key, b"\0"); w.run("XrayBot", 0x80), w.run("XrayBot", 0x78); w.mu.mem_write(key, b"\1"); w.run("XrayBot", 0x80), w.run("XrayBot", 0x78); check_that("a tap leaves it open, the second one shuts it, and a notch is the game's again", ask() == 0 and notch() == 0)
    check_that("the cursor was let go through the game's own function, and given back at the end", mouse.count("free") >= 1 and mouse[-1] == "taken")



def lag():
    print("LagSwitch, the real client file at another address")
    from unicorn.x86_const import UC_X86_REG_R9
    from unicorn import UC_HOOK_CODE
    w = world(); came = []; clock = [1000000]; SEND = 0x2B96420
    for at, answer in ((BASE + 0x26A0, lambda: clock[0]), (fix.GAME + 0x9450, lambda: (came.append(w.text(w.reg(UC_X86_REG_R9))), 0)[1]), (fix.GAME + 0x9460, lambda: 0x90)):
        if at not in w.stubs: w.mu.hook_add(UC_HOOK_CODE, w.on_code, begin=at, end=at)
        w.stubs[at] = answer
    check_that("the function that sends your packets is hooked", SEND in w.hooked)
    net, to, packet, table = w.alloc(16), w.alloc(0xB0), w.alloc(0x80), w.alloc(0x40); w.q(packet, table), w.q(table + 8, fix.GAME + 0x9460)
    switch = w.mods["LagSwitch"]; plain = w.u(switch); mine = w.alloc(40 * 8); w.mu.mem_write(mine, bytes(w.mu.mem_read(plain, 40 * 8)))
    def turn(on):                                                          # the client's own switch needs more of the client than there is here
        at = fix.GAME + 0x9470 + 16 * on
        if at not in w.stubs: w.mu.hook_add(UC_HOOK_CODE, w.on_code, begin=at, end=at)
        w.stubs[at] = lambda: int(on); w.q(mine + 0xC8, at); w.q(switch, mine)
        w.run("LagSwitch", ENABLE if on else DISABLE)
    def send(words):
        clock[0] += 50; w.call(w.u(w.u(switch) + 0xD8), switch, packet); w.call(w.hooked[SEND], net, to, packet, w.string(words))
    turn(False); send("one"); check_that("off: your packets go out", came == ["one"])
    turn(True); [send(x) for x in ("two", "a longer text than fits inside", "four")]; check_that("on: they wait", came == ["one"])
    w.run("LagSwitch", 0x78), w.run("LagSwitch", 0x80), w.run("LagSwitch"); check_that("it says so", any("3 waiting" in x for x in w.drawn))
    turn(False); send("five"); check_that("off again: all of them, in order", came == ["one", "two", "a longer text than fits inside", "four", "five"])


def build():
    print("The Build page's part, the real client file at another address")
    from unicorn import UC_HOOK_CODE
    from unicorn.x86_const import UC_X86_REG_RAX, UC_X86_REG_RCX
    w = world(); no_body(w); w.most = 60_000_000; w.slots += [None] * 27; big = 0x30000000; w.mu.mem_map(big, 0x800000); w.mapped.append((big, 0x800000)); left = [big]
    def new():                                                              # the plan needs more memory than there is here
        n = w.reg(UC_X86_REG_RCX); at = left[0] if n > 0x10000 else w.alloc(n)
        if n > 0x10000: left[0] += (n + 31) & ~15
        return at
    w.stubs[BASE + 0x2BE4F0] = new
    for at, imported, answer in ((fix.GAME + 0x9600, 0x339FD8, fix.GAME), (fix.GAME + 0x9610, 0x339FE0, 0)):       # GetModuleHandleW and GetProcAddress: no files here
        w.stubs[at] = lambda answer=answer: answer; w.mu.hook_add(UC_HOOK_CODE, w.on_code, begin=at, end=at); w.q(BASE + imported, at)
    ask = lambda what, v=0: (w.mu.mem_write(more, struct.pack("<i", v)), w.call(BASE + 0x4F0020, what, more), w.reg(UC_X86_REG_RAX))[2]
    more = w.alloc(16); facts = ask(0); n = lambda i: struct.unpack("<i", bytes(w.mu.mem_read(facts + 4 * i, 4)))[0]
    check_that("seven builds come with it", n(0) == 7 and n(1) == 7)
    sizes = []
    for i in range(7): ask(1, i); sizes.append(n(6))
    check_that(f"each of them can be made {sizes}", sizes == [248, 136, 32, 198, 14, 20, 36] and n(2) == 6)
    ask(2); ask(5); ask(3); w.run("XrayBot"), w.run("XrayBot", 0x80), w.run("XrayBot", 0x78); check_that("shown, turned and started, it runs through", True)


def mouse(function, component, delta):
    """The game's own mouse code for one camera, run on a copy of it."""
    import math
    from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED, UC_MODE_64, Uc
    from unicorn.x86_const import UC_X86_REG_R8, UC_X86_REG_R9, UC_X86_REG_RSP, UC_X86_REG_XMM0, UC_X86_REG_XMM1
    d = GAME_FILE.open("rb"); head = d.read(0x1000); _, secs = check.layout(head)
    def page(rva):
        for vs, va, rs, raw in secs:
            if va <= rva < va + rs: d.seek(raw + rva - va); return d.read(0x1000).ljust(0x1000, b"\0")
    u = Uc(UC_ARCH_X86, UC_MODE_64); base = 0x140000000; u.mem_map(0x10000, 0x20000)
    def missing(uc, kind, at, n, v, _):
        rva = (at & ~0xFFF) - base; data = page(rva) if 0x1000 <= rva < 0x14000000 else None
        if data is None: return False
        if rva == 0x10CF7000: data = data[:0x7F0] + struct.pack("<Q", 0x11000) + data[0x7F8:]              # fmodf
        uc.mem_map(at & ~0xFFF, 0x1000); uc.mem_write(at & ~0xFFF, data); return True
    f = lambda r: struct.unpack("<f", struct.pack("<I", u.reg_read(r) & 0xFFFFFFFF))[0]
    def fmod(uc, at, n, _): uc.reg_write(UC_X86_REG_XMM0, struct.unpack("<I", struct.pack("<f", math.fmod(f(UC_X86_REG_XMM0), f(UC_X86_REG_XMM1))))[0])
    u.hook_add(UC_HOOK_MEM_UNMAPPED, missing); u.hook_add(UC_HOOK_CODE, fmod, begin=0x11000, end=0x11000)
    u.mem_write(0x11000, b"\xc3"); u.mem_write(0x12000, component); u.mem_write(0x13000, struct.pack("<2f", *delta)); u.mem_write(0x20000, struct.pack("<Q", 0x11100))
    u.reg_write(UC_X86_REG_RSP, 0x20000); u.reg_write(UC_X86_REG_R8, 0x12000); u.reg_write(UC_X86_REG_R9, 0x13000); u.emu_start(base + function, 0x11100, count=1000)
    return bytes(u.mem_read(0x12000, len(component)))


def turning():
    print("Turning the camera")
    if not GAME_FILE.exists(): print("  skipped: the game is not installed"); return
    import random
    rnd = random.Random(5); w = world(); client = w.u(BASE + 0x3BA1D0); mc, owner = w.alloc(0x200), w.alloc(0x100); w.q(client + 0x1E0, mc); w.q(mc + 0x130, owner)
    reg = owner + 0x30; buckets, nodes = w.alloc(8), w.alloc(64); w.q(reg + 0x48, buckets); w.q(reg + 0x50, buckets + 8); w.q(reg + 0x68, nodes); w.q(reg + 0x70, nodes + 64); w.q(buckets, 0); data = []
    for i, (key, size) in enumerate(((0xCEB578F1, 0x14), (0x2F0FC33F, 0x4C))):
        store, pages, page, dp, items, ids = w.alloc(0x60), w.alloc(8), w.alloc(0x2000), w.alloc(8), w.alloc(size * 128), w.alloc(8)
        w.mu.mem_write(page, b"\xff" * 0x2000); w.mu.mem_write(page + 4 * 7, struct.pack("<I", 0)); w.mu.mem_write(ids, struct.pack("<I", 7)); w.q(pages, page); w.q(dp, items)
        for off, v in ((8, pages), (16, pages + 8), (0x20, ids), (0x28, ids + 4), (0x50, dp)): w.q(store + off, v)
        w.q(nodes + 32 * i, 1 if i == 0 else 0xFFFFFFFFFFFFFFFF); w.mu.mem_write(nodes + 32 * i + 8, struct.pack("<I", key)); w.q(nodes + 32 * i + 16, store); data.append(items)
    delta, worst = w.alloc(16), 0.0
    for n in range(40):
        by = (rnd.uniform(-30, 30), rnd.uniform(-60, 60)); look = struct.pack("<5f", rnd.uniform(-3.1, 3.1), rnd.uniform(-1.5, 1.5), 0, -1.56, 1.56)
        orbit = bytearray(0x4C); struct.pack_into("<4f", orbit, 0xC, -1.5, 1.5, -3.2, 3.2); orbit[0x20], orbit[0x21] = n & 1, n >> 1 & 1; struct.pack_into("<2f", orbit, 0x34, rnd.uniform(-3.1, 3.1), rnd.uniform(-1.4, 1.4))
        w.mu.mem_write(data[0], look); w.mu.mem_write(data[1], bytes(orbit)); w.put_floats(delta, by)
        w.call(BASE + 0x7A9F0, w.lp, delta)                                # where Aimbot, BowAimbot and AntiAFK go
        for at, before, function in ((data[0], look, 0xF1DB8F0), (data[1], bytes(orbit), 0x7CE0ED0)):
            game, ours = mouse(function, before, by), bytes(w.mu.mem_read(at, len(before)))
            for k in range(0, len(before), 4):
                if k == 0x20 and len(before) > 0x20: continue
                worst = max(worst, abs(struct.unpack_from("<f", game, k)[0] - struct.unpack_from("<f", ours, k)[0]))
    check_that(f"40 turns end exactly where the game's own mouse code puts both cameras (off by {worst:.6f} at most)", worst < 1e-4)


if __name__ == "__main__":
    if FILE:
        import test_fix_26_71 as f
        plain = check.Dll; check.Dll = lambda path: plain(FILE)
    written_addresses()
    try: aim()
    except Exception as error: check_that(f"AimAssist ran to the end ({type(error).__name__}: {error})", False)
    if not FILE:
        try: build()
        except Exception as error: check_that(f"the Build page's part ran to the end ({type(error).__name__}: {error})", False)
        try: locker()
        except Exception as error: check_that(f"the Locker ran to the end ({type(error).__name__}: {error})", False)
        try: lag()
        except Exception as error: check_that(f"LagSwitch ran to the end ({type(error).__name__}: {error})", False)
        try: turning()
        except Exception as error: check_that(f"turning ran to the end ({type(error).__name__}: {error})", False)
    extras.PARTS = (extras.registering, extras.bots, extras.crystalaura, extras.blockinfo, extras.targetstrafe, extras.autotool)
    if not FILE:
        for part in extras.PARTS: part()
    print("\n" + ("all right" if not fix.failures else f"{len(fix.failures)} FAILED: " + "; ".join(fix.failures)))
    raise SystemExit(bool(fix.failures))
