#!/usr/bin/env python3
"""The launcher's Modules page: runs the in-game menu's own code with stand-in modules and real files.

Usage: py test_edits_26_71.py
"""
import os, subprocess, sys, tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parent
HARNESS = r'''
#include "clickgui_sidebar_26_71.c"
void *bots_build(int what, const void *more) { (void)what; (void)more; return 0; }
int printf(const char *, ...); int strcmp(const char *, const char *); char *gets_s(char *, unsigned long long); int fflush(void *);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned long long, unsigned long, unsigned long);
__declspec(dllimport) void *__stdcall GetModuleHandleW(const unsigned short *);
__declspec(dllimport) void *__stdcall GetProcAddress(void *, const char *);
__asm__(".globl dll_client_instance, dll_watermark_done, dll_watermark_resume, dll_set_ctx\n"
        ".globl dll_orig_render_screen, dll_nineslice_hook, dll_popups_done, dll_popups_resume\n"
        "dll_client_instance:\ndll_watermark_done:\ndll_watermark_resume:\ndll_set_ctx:\n"
        "dll_orig_render_screen:\ndll_nineslice_hook:\ndll_popups_done:\ndll_popups_resume:\n .quad 0\n");
typedef struct { void **vt; uint8_t pad[0x14]; int32_t cat; uint8_t on; uint8_t pad2[0x48 - 0x21]; void **beg, **end, **cap; const char *name; int key, turned; } Mod;
typedef struct { MsvcStdString name, tip; uint32_t kind, x; void *val, *def, *lo, *hi, *extra; } Entry;
static void put(MsvcStdString *s, const char *t) { uint64_t n = 0; char *d = (char *)s; mem_zero(s, sizeof(*s)); while (t[n]) { d[n] = t[n]; n++; } *(uint64_t *)(d + 16) = n; *(uint64_t *)(d + 24) = 15; }
static MsvcStdString *v_name(Mod *m, MsvcStdString *o) { put(o, m->name); return o; }
static int v_key(Mod *m) { return m->key; }
static void v_setkey(Mod *m, int k) { m->key = k; }
static void v_set(Mod *m, uint8_t on) { if (m->on != on) m->turned++; m->on = on; }
static uint8_t v_on(Mod *m) { return m->on; }
static int64_t g_now = 5000;
static int64_t clock_now(void) { return g_now; }
static void nothing(void) {}
static void stub(uint8_t *at, void *to) { at[0] = 0x48; at[1] = 0xB8; *(void **)(at + 2) = to; at[10] = 0xFF; at[11] = 0xE0; }
static uint8_t b1; static float f1 = 3.0f, flo = 1.0f, fhi = 7.0f, fneg = -0.25f, nlo = -1.0f; static int32_t i1 = 5, ilo = 0, ihi = 20, e1 = 0;
static uint8_t choices[3 * 0x70]; static struct { void *owner; uint8_t *a, *b, *c; } en;
int main(void) {
    uint8_t *base = VirtualAlloc(0, 0x600000, 0x3000, 0x40);
    *(void **)(base + RVA_IAT_GETMODHANDLEW) = (void *)GetModuleHandleW; *(void **)(base + RVA_IAT_GETPROCADDR) = (void *)GetProcAddress;
    stub(base + RVA_CLOCK_NOW_MS, clock_now); stub(base + RVA_OPERATOR_DELETE, nothing);
    *(uint8_t *)(base + RVA_MODMGR_INIT) = 1;
    static void *vt[40]; vt[1] = v_name; vt[4] = v_key; vt[5] = v_setkey; vt[0xB8 / 8] = v_set; vt[0xC8 / 8] = v_on;
    static Entry en1, en2, en3, en4, en5;
    put(&en1.name, "Block"); en1.kind = VT_BOOL; en1.val = &b1;
    put(&en2.name, "Hit Range"); en2.kind = VT_FLOAT; en2.val = &f1; en2.lo = &flo; en2.hi = &fhi;
    put(&en3.name, "CPS"); en3.kind = VT_INT; en3.val = &i1; en3.lo = &ilo; en3.hi = &ihi;
    en.a = choices; en.b = choices + sizeof(choices); put(&en4.name, "Mode"); en4.kind = VT_ENUM; en4.val = &e1; en4.extra = &en;
    put(&en5.name, "Bias"); en5.kind = VT_FLOAT; en5.val = &fneg; en5.lo = &nlo; en5.hi = &fhi;
    static void *list[5] = { &en1, &en2, &en3, &en4, &en5 };
    static Mod mods[3] = { { .name = "Killaura" }, { .name = "ClickGui", .cat = 6 }, { .name = "Fly", .cat = 2 } };
    static uint8_t node[4][0x40]; /* a tree that leans to the right */
    for (int i = 0; i < 3; i++) { mods[i].vt = vt; }
    mods[0].beg = list; mods[0].end = list + 5;
    uint8_t *head = node[3]; head[0x19] = 1; *(void **)(base + RVA_MODMGR_MAP_HEAD) = head;
    for (int i = 0; i < 3; i++) { *(void **)(node[i]) = head; *(void **)(node[i] + 8) = i ? node[i - 1] : head; *(void **)(node[i] + 16) = i < 2 ? node[i + 1] : head; *(void **)(node[i] + 0x20) = &mods[i]; }
    *(void **)head = node[0]; *(void **)(head + 8) = node[0]; *(void **)(head + 16) = node[2];
    char line[64];
    while (gets_s(line, 60)) {           /* one word per step: how many milliseconds go by */
        g_now += parse_int(line);
        launcher_poll(base, g_now);
        printf("%d %d %d %.4f %d %d %.4f %d %d %d\n", mods[0].on, mods[0].key, b1, f1, i1, e1, fneg, mods[1].on, mods[2].on, mods[0].turned);
        fflush(0);
    }
    return 0;
}
'''
# the client's start: the game's objects come late, and some servers let the game say "loading" for as long as you play there
START = r'''
#define TEST_BASE g_base
#include "clickgui_sidebar_26_71.c"
void *bots_build(int what, const void *more) { (void)what; (void)more; return 0; }
int printf(const char *, ...); int atoi(const char *); __declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned long long, unsigned long, unsigned long);
__asm__(".globl dll_client_instance, dll_watermark_done, dll_watermark_resume, dll_set_ctx\n"
        ".globl dll_orig_render_screen, dll_nineslice_hook, dll_popups_done, dll_popups_resume\n"
        "dll_client_instance:\ndll_watermark_done:\ndll_watermark_resume:\ndll_set_ctx:\n"
        "dll_orig_render_screen:\ndll_nineslice_hook:\ndll_popups_done:\ndll_popups_resume:\n .quad 0\n");
static void stub(uint8_t *at, void *to) { at[0] = 0x48; at[1] = 0xB8; *(void **)(at + 2) = to; at[10] = 0xFF; at[11] = 0xE0; }
static int ms, there, loaded, comes, goes, asked; static uint8_t mg[0x2000], ci[0x1000], gd[0x200], you[0x400]; static void *civt[512];
static void nap(uint32_t n) { ms += (int)n; if (ms >= comes && ms < goes) *(int *)(you + OFF_TICKS) = (ms - comes) / 50; }
static uint8_t init(void *m) { (void)m; int is = ms >= there; *(void **)(g_base + RVA_MINECRAFT_GAME) = is ? mg : 0; *(void **)(g_base + RVA_CLIENT_INSTANCE) = is ? ci : 0; return (uint8_t)is; }
static uint8_t loading(void *m) { if (m != mg) printf("WRONG GAME "); return ms < loaded; }
static uint8_t *player(void *c) { if (c != ci) printf("WRONG CLIENT "); asked++; return ms >= comes ? you : 0; }
int main(int n, char **a) {      /* when: the game is there, it stops saying "loading", you are in the world, the world stands still */
    there = atoi(a[1]); loaded = atoi(a[2]); comes = atoi(a[3]); goes = atoi(a[4]);
    g_base = VirtualAlloc(0, 0x600000, 0x3000, 0x40); *(void **)(g_base + RVA_IAT_SLEEP) = nap; stub(g_base + RVA_GAMEDATA_INIT, init); stub(g_base + RVA_IS_LOADING, loading);
    *(void **)ci = civt; civt[VT_LOCAL_PLAYER / 8] = player; *(void **)(mg + OFF_MG_CHAT_FILTER) = mg; *(void **)(ci + OFF_CI_GUI_DATA) = gd; *(float *)(gd + OFF_GD_WIN_SIZE) = 400;
    int ok = cgui_wait_for_game(0); printf("%d %d %d\n", ok, ms, asked); return 0;
}
'''
failed = []
def check(what, ok, detail=""):
    print("  ok  " if ok else "  FAIL", what, "" if ok else detail)
    if not ok: failed.append(what)

with tempfile.TemporaryDirectory() as tmp:
    c = Path(tmp) / "s.c"; exe = Path(tmp) / "s.exe"; c.write_text(START.replace('"clickgui_sidebar_26_71.c"', f'"{(ROOT / "clickgui_sidebar_26_71.c").as_posix()}"'), encoding="utf-8")
    subprocess.run(["gcc", "-O1", "-w", "-fno-jump-tables", "-I", str(ROOT), str(c), "-o", str(exe)], check=True); never = 10 ** 9
    def begin(*when): return [int(x) for x in subprocess.run([str(exe), *map(str, when)], capture_output=True, text=True, timeout=20).stdout.split()]
    r = begin(0, 0, never, never); check("nothing is loading: starts within 2 seconds, without asking for you", r[0] == 1 and r[1] < 2000 and r[2] == 0, r)
    r = begin(3000, 0, never, never); check("the game is still opening: waits for it", r[0] == 1 and 4000 < r[1] < 6000, r)
    r = begin(0, 9000, 8800, never); check("a world is loading: waits until that is done", r[0] == 1 and 9000 <= r[1] < 9600, r)
    r = begin(0, never, 0, never); check("on a server where the game says so for ever: you are there, so it starts", r[0] == 1 and r[1] < 4500, r)
    r = begin(0, never, 20000, never); check("the same while you join: starts when you are there", r[0] == 1 and 20500 < r[1] < 22000, r)
    r = begin(0, never, 0, 1); check("you are there but the world stands still: that counts as loading, and has an end before the launcher's 130 seconds", r[0] == 1 and 100000 < r[1] < 125000, r)
    r = begin(never, 0, never, never); check("no game: gives up after two minutes", r[0] == 0 and 119000 < r[1] < 121000, r)
    tmp = Path(tmp); c = tmp / "h.c"; exe = tmp / "h.exe"; (tmp / "Yorune").mkdir()
    c.write_text(HARNESS.replace('"clickgui_sidebar_26_71.c"', f'"{(ROOT / "clickgui_sidebar_26_71.c").as_posix()}"'), encoding="utf-8")
    subprocess.run(["gcc", "-O1", "-w", "-fno-jump-tables", "-I", str(ROOT), str(c), "-o", str(exe)], check=True)
    edits, live = tmp / "Yorune/module_edits.txt", tmp / "Yorune/modules_live.txt"
    def start(): return subprocess.Popen([str(exe)], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, env={**os.environ, "LOCALAPPDATA": str(tmp)})
    def step(p, ms=400):
        p.stdin.write(f"{ms}\n"); p.stdin.flush(); v = p.stdout.readline().split()
        return dict(zip("on key block range cps mode bias gui fly turned".split(), v))
    def send(n, *lines, end=".", mark="YORUNE1"): edits.write_bytes((f"{mark} {n}\n" + "".join(f"{a}\t{b}\t{v}\n" for a, b, v in lines) + end).encode())

    send(7, ("Killaura", "@on", 1))
    p = start(); s = step(p)
    check("a file from before the start is left alone", s["on"] == "0", s)
    check("says how everything is set", "Killaura\t@on\t0\t@key\t0\tBlock\t0\tHit Range\t3.0000\tCPS\t5\tMode\t0\tBias\t-0.2500\n" in live.read_text(), live.read_text())
    check("the report is complete", live.read_text().startswith("YORUNE1\n") and live.read_text().endswith("\n."))
    send(8, ("Killaura", "@on", 1), ("Killaura", "@key", 82), ("Killaura", "Block", 1), ("Killaura", "Hit Range", "4.25"), ("Killaura", "CPS", 12), ("Killaura", "Mode", 2), ("killaura", "bias", "-0.75"), ("Fly", "@on", 1))
    s = step(p)
    check("switches, keys, numbers and choices", [s[k] for k in ("on", "key", "block", "range", "cps", "mode", "bias", "fly")] == ["1", "82", "1", "4.2500", "12", "2", "-0.7500", "1"], s)
    check("the report follows at once", "@on\t1\t@key\t82\tBlock\t1\tHit Range\t4.2500\tCPS\t12\tMode\t2\tBias\t-0.7500" in live.read_text())
    s = step(p); s = step(p)
    check("a file is used once", s["turned"] == "1", s)
    when = live.stat().st_mtime_ns; step(p, 1500); step(p, 1500)
    check("nothing is written while nothing changes", live.stat().st_mtime_ns == when)
    send(9, ("Killaura", "Hit Range", "99"), ("Killaura", "CPS", -5), ("Killaura", "Mode", 3), ("Killaura", "@key", 9999), ("Killaura", "Bias", "-1000000"))
    s = step(p)
    check("values out of range are held back", [s[k] for k in ("range", "cps", "mode", "key", "bias")] == ["7.0000", "0", "2", "82", "-1.0000"], s)
    send(10, ("Nobody", "@on", 1), ("Killaura", "Nothing", 1), ("ClickGui", "@on", 1), ("Killaura", "", ""), ("Fly", "@on", 0))
    s = step(p)
    check("unknown names do nothing, and the rest still counts", s["gui"] == "0" and s["fly"] == "0" and s["on"] == "1", s)
    before = step(p)
    send(11, ("Killaura", "CPS", 9), end="")
    s = step(p); check("a half written file waits", s["cps"] == before["cps"], s)
    send(11, ("Killaura", "CPS", 9)); s = step(p); check("and is used when it is whole", s["cps"] == "9", s)
    send(12, ("Killaura", "CPS", 3), mark="SOMETHING"); s = step(p); check("another file's format is ignored", s["cps"] == "9", s)
    for junk in (b"", b"YORUNE1", b"YORUNE1 13", b"YORUNE1 13\n.", b"YORUNE1 14\n\t\t\t\t\n\n\n.", os.urandom(4096), b"YORUNE1 15\n" + b"A" * 9000, b"YORUNE1 16\nKillaura\t@on"):
        edits.write_bytes(junk); s = step(p)
    check("junk does nothing", s and s["cps"] == "9" and p.poll() is None, s)
    edits.unlink(); s = step(p); send(17, ("Killaura", "@on", 0)); s = step(p); check("still listening afterwards", s["on"] == "0", s)
    p.stdin.close(); p.wait(5); check("ends without a crash", p.returncode == 0, p.returncode)
print("\nall launcher control checks passed" if not failed else f"\n{len(failed)} check(s) failed"); sys.exit(bool(failed))
