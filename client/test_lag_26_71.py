#!/usr/bin/env python3
"""LagSwitch and Blink: the client's own code between a made-up game and a made-up server.

The game around it is a stand-in, so what a real server makes of it can only be seen there. With the game installed it also
checks that the hooked function is the one that hands a packet's bytes to the connection.
Usage: py test_lag_26_71.py
"""
import subprocess, sys, tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parent
HARNESS = r'''
#include <stdint.h>
#define OWN_BASES
static uint8_t *g_dll, *g_exe;
#define dll_base() g_dll
#define game_base() g_exe
#include "yorune_bots_26_71.c"
int printf(const char *, ...); void *malloc(uint64_t); void free(void *); int strcmp(const char *, const char *);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned long long, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall IsBadReadPtr(const void *, uint64_t);
__declspec(dllimport) void *__stdcall CreateThread(void *, uint64_t, void *, void *, unsigned long, void *);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *, unsigned long);
static int bad;
static void check(const char *what, int ok) { printf("%s  %s\n", ok ? "ok   " : "WRONG", what); bad += !ok; }
/* ---- what arrives ---- */
typedef struct { void *net; int first_id; int id, number, size, rel, comp, right; int64_t at; } Got;
static Got got[9000]; static int n_got; static int64_t clock_ = 1000000; static uint8_t net_a[64], net_b[64], id_a[LAG_ID], id_b[LAG_ID];
static void real_send(void *net, void *to, void *packet, const Str *data) {
    const uint8_t *d = (const uint8_t *)(data->cap > 15 ? data->u.ptr : data->u.buf); Got *g = &got[n_got++];
    g->net = net; g->first_id = *(uint8_t *)to; g->id = d[0]; g->number = d[1] | d[2] << 8; g->size = (int)data->size; g->rel = *(int *)((uint8_t *)packet + 0xC); g->comp = *(int *)((uint8_t *)packet + 0x28); g->at = clock_;
    g->right = d[data->size] == 0; for (uint64_t i = 3; i < data->size; i++) g->right &= d[i] == (uint8_t)(d[1] + i * 7);
}
static int64_t fake_clock(void) { return clock_; }
/* ---- modules ---- */
static uint8_t lag_[0x140], blink_[0x100]; static void *vt_lag[40], *vt_blink[40]; static int on_lag, on_blink, turned_off;
static uint8_t lag_enabled(void *m) { (void)m; return (uint8_t)on_lag; }
static uint8_t blink_enabled(void *m) { (void)m; return (uint8_t)on_blink; }
static void set_lag(void *m, uint8_t v) { lag_reset(m); turned_off += !v; on_lag = v; }
static void *fake_new(uint64_t n) { return malloc(n); }
static void (*det)(void *, uint8_t *, uint8_t *, const Str *);
static int fake_hook(uint8_t *what, void *by, void **back) { det = what == g_exe + MC_SEND_BYTES ? by : 0; *back = (void *)real_send; return !det; }
static void jump(uint8_t *at, void *to) { at[0] = 0x48; at[1] = 0xB8; *(void **)(at + 2) = to; at[10] = 0xFF; at[11] = 0xE0; }
/* ---- the game: a packet lives only while it is sent, and its text is one buffer used again and again ---- */
typedef struct { void **vt; uint8_t raw[0x70]; int id; } Packet; static void *pvt[8]; static int id_of(Packet *p) { return p->id; }
static uint8_t scratch[0x90000]; static int number, twice;
static void send_(int id, int size, void *net, uint8_t *to, int yours) {
    Packet *p = malloc(sizeof *p); for (int i = 0; i < (int)sizeof p->raw; i++) p->raw[i] = 0; p->vt = pvt; p->id = id; *(int *)((uint8_t *)p + 0xC) = 2 + id % 2; *(int *)((uint8_t *)p + 0x28) = 1 + id % 3; number += yours;
    scratch[0] = (uint8_t)id; scratch[1] = (uint8_t)number; scratch[2] = (uint8_t)(number >> 8); for (int i = 3; i < size; i++) scratch[i] = (uint8_t)(scratch[1] + i * 7); scratch[size] = 0;
    Str s; s.size = (uint64_t)size; if (size < 16) { s.cap = 15; for (int i = 0; i <= size; i++) s.u.buf[i] = (char)scratch[i]; } else { s.cap = 0x90000; s.u.ptr = (char *)scratch; }
    if (yours) lag_send(lag_, (uint8_t *)p);
    det(net, to, (uint8_t *)p, &s); if (twice) det(net, to, (uint8_t *)p, &s);
    for (int i = 0; i < size + 1; i++) scratch[i] = 0xEE; for (int i = 0; i < (int)sizeof *p; i++) ((uint8_t *)p)[i] = 0xDD; free(p);
}
static void you(int id, int size) { send_(id, size, net_a, id_a, 1); }
static uint8_t lp[0x2000], gm[0x40]; static float box[6] = {0, 64, 0, 0.6f, 65.8f, 0.6f};
static void ticks(int n) { for (int i = 0; i < n; i++) { clock_ += 50; box[0] += 0.28f; box[3] += 0.28f; if (on_lag) lag_tick(lag_, gm); you(0x90, 120 + i % 40); if (i % 5 == 0) you(0x1E, 12); } }
static int in_order(int from) { int ok = 1; for (int i = from; i < n_got; i++) { ok &= got[i].right && got[i].rel == 2 + got[i].id % 2 && got[i].comp == 1 + got[i].id % 3; if (i > from) ok &= got[i].number == got[i - 1].number + 1; } return ok; }
static void set(float seconds, float pause, int repeat) { F32(lag_, LS_SECONDS) = seconds; F32(lag_, LS_PAUSE) = pause; U8(lag_, LS_REPEAT) = (uint8_t)repeat; }
static unsigned long __stdcall other_thread(void *p) { det(net_a, id_a, p, &(Str){.u.ptr = (char *)scratch, .size = 40, .cap = 50}); return 0; }
int main(void) {
    g_dll = VirtualAlloc(0, 0x600000, 0x3000, 0x40); g_exe = VirtualAlloc(0, 0x3000000, 0x3000, 0x40);
    *(void **)(g_dll + RVA_IAT_BADREAD) = (void *)IsBadReadPtr; *(uint32_t *)(g_exe + 0x3C) = 0x100; *(uint32_t *)(g_exe + 0x150) = 0x3000000;
    jump(g_dll + RVA_HOOK_CREATE, fake_hook); jump(g_dll + RVA_OPERATOR_NEW, fake_new); jump(g_dll + RVA_CLOCK_NOW_MS, fake_clock);
    pvt[1] = (void *)id_of; vt_lag[0xC8 / 8] = (void *)lag_enabled; vt_lag[0xB8 / 8] = (void *)set_lag; vt_blink[0xC8 / 8] = (void *)blink_enabled; *(void **)lag_ = vt_lag; *(void **)blink_ = vt_blink;
    for (uint32_t i = 0; i < LAG_ID; i++) { id_a[i] = (uint8_t)(i + 1); id_b[i] = (uint8_t)(i + 2); }
    *(void **)(lp + OFF_BOX) = box; *(void **)(gm + 8) = lp; g_lag.module = lag_;
    check("one function is hooked", lag_start() && det); check("and only once", !lag_start());
    set(1.5f, 0.6f, 0);

    you(0x01, 5000); ticks(20); int n = n_got; check("off: everything goes out at once, also before the world is there", n == 25 && in_order(0));
    *(void **)(g_dll + RVA_LOCAL_PLAYER) = lp; *(void **)(g_dll + RVA_BLINK) = blink_;
    ticks(20); check("off: the same in a world", n_got == n + 24 && in_order(0));

    n = n_got; set_lag(lag_, 1); int64_t t0 = clock_; ticks(29); check("on: nothing arrives for a second and a half", n_got == n && g_lag.count == 35);
    check("the game's own server and others still send", (send_(0x6F, 60, net_b, id_b, 0), n_got == n + 1 && got[n].net == net_b)); n = n_got;
    ticks(5); int64_t t1 = got[n].at - t0; int first = n; while (first + 1 < n_got && got[first + 1].at == got[n].at) first++;
    check("then all of it at once, in the right order, byte for byte", first - n + 1 >= 36 && in_order(n + 1) && got[n].right && t1 >= 1450 && t1 <= 1650);
    check("sent the way each packet asked for", got[n].rel == 2 && got[n].comp == 1); check("and it has switched itself off", turned_off == 1 && !on_lag && !g_lag.count);
    n = n_got; ticks(10); check("after that everything goes out at once again", n_got == n + 12);

    n = n_got; set(1.0f, 0.5f, 1); set_lag(lag_, 1); int bursts = 0, most = 0, run = 0; int64_t last = 0, gap = 0;
    ticks(200); for (int i = n; i < n_got; i++) { if (got[i].at == last) run++; else { if (i > n && got[i].at - last > 900) bursts++; if (i > n && got[i].at - last > gap) gap = got[i].at - last; last = got[i].at; run = 1; } if (run > most) most = run; }
    check("Repeat: six times in ten seconds", bursts + 1 == 6 && most >= 20 && gap <= 1100 && in_order(n) && on_lag);
    if (bad) printf("  bursts %d, most at once %d, longest silence %d, in order %d\n", bursts, most, (int)gap, in_order(n));
    ticks(5); while (!g_lag.holding) ticks(1); ticks(3); n = n_got; int waiting = (int)g_lag.count; set_lag(lag_, 0); ticks(1); check("switched off in the middle: what waits goes out with the next packet", waiting > 0 && n_got >= n + waiting + 1 && in_order(n));

    set(8.0f, 0.5f, 0); set_lag(lag_, 1); ticks(10); n = n_got; you(PACKET_DISCONNECT, 20); check("leaving a server: what waits goes first, then the goodbye", n_got > n + 10 && got[n_got - 1].id == PACKET_DISCONNECT && in_order(n));
    set_lag(lag_, 1); ticks(10); n = n_got; send_(PACKET_SETTINGS, 20, net_b, id_b, 1); check("a new server gets nothing from the old one", n_got == n + 1 && got[n].net == net_b && !g_lag.count);
    set_lag(lag_, 1); ticks(10); n = n_got; send_(0x90, 20, net_a, id_b, 1); check("nor does another connection of the same network", n_got == n && g_lag.count == 1); set_lag(lag_, 0); send_(0x90, 20, net_a, id_b, 1); check("... which gets only its own", n_got == n + 2 && in_order(n));
    set_lag(lag_, 1); ticks(5); n = n_got; *(void **)(g_dll + RVA_LOCAL_PLAYER) = 0; you(0x90, 100); check("no player any more: nothing is held", n_got > n + 5 && in_order(n)); *(void **)(g_dll + RVA_LOCAL_PLAYER) = lp;

    set_lag(lag_, 1); ticks(1); n = n_got; Packet *p = malloc(sizeof *p); p->vt = pvt; p->id = 9; lag_send(lag_, (uint8_t *)p); WaitForSingleObject(CreateThread(0, 0, other_thread, p, 0, 0), 5000);
    check("a server thread that happens on the same address is not held", n_got == n + 1); g_lag.mine = 0; set_lag(lag_, 0); ticks(1);

    set_lag(lag_, 1); ticks(1); n = n_got; twice = 1; you(0x90, 50); twice = 0; check("a packet a module sends twice waits twice", n_got == n && g_lag.count == 4); set_lag(lag_, 0); ticks(1); check("... and arrives twice, where it belongs", n_got == n + 6 && got[n + 2].number == got[n + 3].number && got[n + 4].number == got[n + 3].number + 1);
    set(8.0f, 0.5f, 0); set_lag(lag_, 1); n = n_got; for (int i = 0; i < 14; i++) { clock_ += 50; you(0x90, 60000); } check("too much to keep: it lets go early and loses nothing", n_got == n + 14 && in_order(n) && g_lag.used <= LAG_ROOM);
    set_lag(lag_, 0); ticks(1); set_lag(lag_, 1); n = n_got; you(0x90, 0x80001); check("one packet bigger than all the room goes straight out", n_got == n + 1 && got[n].right); set_lag(lag_, 0); ticks(1);

    n = n_got; on_blink = 1; ticks(400); check("Blink: nothing arrives in 20 seconds", n_got == n && g_lag.count == 480); on_blink = 0; ticks(1); check("off again: all of it, in order", n_got == n + 482 && in_order(n));
    set_lag(lag_, 1); ticks(3); clock_ -= 100000; ticks(5); check("a clock that is set back does not hold forever", g_lag.holding); set(1.0f, 0.5f, 0); ticks(30); check("...", !g_lag.count && !on_lag);
    printf(bad ? "FAILED\n" : "all right\n");
    return bad;
}
'''

def game():
    """The game's own function, run on a copy: given only what LagSwitch keeps, it hands the bytes to the right connection."""
    import mmap, struct, pefile
    from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED, UC_MODE_64, Uc
    from unicorn.x86_const import UC_X86_REG_GS_BASE, UC_X86_REG_R8, UC_X86_REG_R9, UC_X86_REG_RAX, UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_RIP, UC_X86_REG_RSP
    exe = Path(r"C:\XboxGames\Minecraft for Windows\Content\Minecraft.Windows.exe")
    if not exe.exists(): print("  skipped: the game is not installed"); return 0
    send = int(next(l for l in (ROOT / "lagswitch_26_71.h").read_text(encoding="utf-8").split("\n") if "define MC_SEND_BYTES" in l).split()[2].rstrip("u"), 16)
    with exe.open("rb") as f: pe = pefile.PE(data=mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ), fast_load=True)
    B, u = 0x140000000, Uc(UC_ARCH_X86, UC_MODE_64); size = pe.OPTIONAL_HEADER.SizeOfImage
    def missing(uc, kind, at, n, v, _):
        rva = (at & ~0xFFF) - B
        if not 0x1000 <= rva < size: return False
        uc.mem_map(at & ~0xFFF, 0x1000); uc.mem_write(at & ~0xFFF, pe.get_data(rva, 0x1000)[:0x1000].ljust(0x1000, b"\0")); return True
    u.hook_add(UC_HOOK_MEM_UNMAPPED, missing); u.mem_map(0x10000, 0x30000); u.mem_map(0x50000, 0x1000)
    q = lambda at, v: u.mem_write(at, struct.pack("<Q", v))
    seen = []
    def back(uc, value=0):
        sp = uc.reg_read(UC_X86_REG_RSP); uc.reg_write(UC_X86_REG_RAX, value); uc.reg_write(UC_X86_REG_RIP, struct.unpack("<Q", uc.mem_read(sp, 8))[0]); uc.reg_write(UC_X86_REG_RSP, sp + 8)
    def code(uc, at, n, _):
        if at in (B + 0x100E9EB8, B + 0x100E9EDC): back(uc)                                   # a lock
        elif at == 0x11000:
            text = uc.reg_read(UC_X86_REG_RDX); p, length = struct.unpack("<QQ", uc.mem_read(text, 8) + uc.mem_read(text + 16, 8))
            seen.append((uc.reg_read(UC_X86_REG_RCX), bytes(uc.mem_read(p, length)), uc.reg_read(UC_X86_REG_R8) & 0xFFFFFFFF, uc.reg_read(UC_X86_REG_R9) & 0xFFFFFFFF)); back(uc)
    for at in (B + 0x100E9EB8, B + 0x100E9EDC, 0x11000): u.hook_add(UC_HOOK_CODE, code, begin=at, end=at)
    u.mem_write(0x11000, b"\xc3" * 16); net, conns, packet, text, bytes_ = 0x12000, 0x13000, 0x51000 - 0x40, 0x14000, 0x15000
    for i in range(3):                                                                       # three connections, each with somebody at the other end
        c = 0x20000 + i * 0x1000; q(conns + 8 * i, c); u.mem_write(c, bytes((k * 3 + i) & 0xFF for k in range(0xA8)) + struct.pack("<I", 3)); q(c + 0x118, c + 0x800); q(c + 0x800, 0x16000)
    q(0x16008, 0x11000); q(net + 0xC0, conns); q(net + 0xC8, conns + 24)
    u.mem_write(packet, bytes(0x40)); u.mem_write(packet + 0xC, struct.pack("<I", 2)); u.mem_write(packet + 0x28, struct.pack("<I", 1))
    data = b"\x90\x01walking about"; u.mem_write(bytes_, data); q(text, bytes_); q(text + 16, len(data)); q(text + 24, 31)
    who = 0x17000; u.mem_write(who, bytes(u.mem_read(0x21000, 0xB0)))                       # a copy of the second one's id
    def run():
        u.reg_write(UC_X86_REG_RSP, 0x3F000); q(0x3F000, 0x11F00)
        for r, v in ((UC_X86_REG_RCX, net), (UC_X86_REG_RDX, who), (UC_X86_REG_R8, packet), (UC_X86_REG_R9, text)): u.reg_write(r, v)
        u.emu_start(B + send, 0x11F00, count=20000)
    def say(what, ok): print("ok    " if ok else "WRONG ", what); return not ok
    run(); bad = say("the game's own function gives the kept bytes to the right connection", seen == [(0x21800, data, 2, 1)])
    u.mem_write(0x21000 + 0x199, b"\1"); run(); bad += say("one that is closing gets nothing, and nothing breaks", len(seen) == 1)
    u.mem_write(who, bytes(0xA8)); run(); bad += say("one that is gone: the same", len(seen) == 1)
    return bad


def main():
    with tempfile.TemporaryDirectory() as t:
        t = Path(t)
        for f in [*ROOT.glob("*.h"), ROOT / "yorune_bots_26_71.c"]: (t / f.name).write_bytes(f.read_bytes())
        (t / "h.c").write_text(HARNESS, encoding="utf-8")
        subprocess.run(["gcc", "-O1", "-w", "-fno-strict-aliasing", "h.c", "-o", "h.exe"], cwd=t, check=True)
        r = subprocess.run([str(t / "h.exe")], capture_output=True, text=True, timeout=60)
        print(r.stdout, end="")
        if r.returncode: sys.exit(f"exit {r.returncode:#x}")
    if game(): sys.exit("FAILED")


if __name__ == "__main__": main()
