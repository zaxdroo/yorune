#!/usr/bin/env python3
"""Fly on both sides: the client's own code against a small made-up world whose server checks every step, as the game's does.

The game around it is a stand-in (its check is copied in short: see real_check), so what the real game does can only be seen there.
Usage: py test_fly_26_71.py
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
int printf(const char *, ...);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned long long, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall IsBadReadPtr(const void *, uint64_t);
/* the player's side, from the other source file */
void side_enable(void *), side_tick(void *, void *), side_disable(void *);
static int bad;
static void check(const char *what, int ok) { printf("%s  %s\n", ok ? "ok   " : "WRONG", what); bad += !ok; }
/* ---- the game's store of components ---- */
typedef struct { uint8_t raw[0x60]; uint32_t *sparse[4]; uint32_t ids[8]; uint8_t *pages[1]; uint8_t data[8 * 0x5B8]; int n, size; } Pool;
typedef struct { uint8_t raw[0x80]; int64_t bucket[8]; uint8_t node[8 * 32]; int n; } Reg;
static uint8_t *pool_add(Pool *p, uint32_t id) {
    p->ids[p->n] = id; p->sparse[(id & 0x3FFFF) >> 11][id & 0x7FF] = (id & 0xFFFC0000u) | (uint32_t)p->n; *(void **)(p->raw + 0x28) = p->ids + ++p->n;
    return p->data + (p->n - 1) * p->size;
}
static void pool_empty(Pool *p) { for (int i = 0; i < 4; i++) for (int k = 0; k < 2048; k++) p->sparse[i][k] = 0xFFFFFFFFu; p->n = 0; *(void **)(p->raw + 0x28) = p->ids; }
enum { OWNER, UID, ABIL, FALL, RIDE, TYPE, KINDS };
static const uint32_t key[KINDS] = {MC_ACTOR_OWNERS, MC_UNIQUE_ID, MC_ABILITIES, MC_FALL_DISTANCE, MC_PASSENGER, MC_GAME_KINDS}; static const int size_[KINDS] = {8, 8, 0x5B8, 4, 16, 4};
static Pool pools[2][KINDS]; static struct { uint8_t before[0x30]; Reg reg; } worlds[2];
static void world(int w) {
    Reg *r = &worlds[w].reg; for (int i = 0; i < 8; i++) r->bucket[i] = -1;
    for (int k = 0; k < KINDS; k++) {
        Pool *p = &pools[w][k]; p->size = size_[k]; p->pages[0] = p->data;
        for (int i = 0; i < 4; i++) p->sparse[i] = VirtualAlloc(0, 0x2000, 0x3000, 4);
        *(void **)(p->raw + 8) = p->sparse; *(void **)(p->raw + 0x10) = p->sparse + 4; *(void **)(p->raw + 0x20) = p->ids; *(void **)(p->raw + 0x50) = p->pages; pool_empty(p);
        uint8_t *n = r->node + k * 32; *(int64_t *)n = r->bucket[key[k] & 7]; r->bucket[key[k] & 7] = k; *(uint32_t *)(n + 8) = key[k]; *(void **)(n + 0x10) = p;
    }
    *(void **)(r->raw + 0x48) = r->bucket; *(void **)(r->raw + 0x50) = r->bucket + 8; *(void **)(r->raw + 0x68) = r->node; *(void **)(r->raw + 0x70) = r->node + KINDS * 32;
}
typedef struct { uint8_t raw[0xC00]; float state[9], *fall; uint8_t *ab; int32_t *type; uint32_t id; } Act;
static uint8_t lvl[2][0x400]; static void *lvlvt[400], *flyvt[40]; static uint8_t fly_[0x100]; static int enabled;
static uint8_t is_client(uint8_t *l) { return l[0x238]; }
static uint8_t is_enabled(void *m) { (void)m; return (uint8_t)enabled; }
static void act(Act *a, int w, uint32_t id, int64_t uid) {
    memset(a, 0, sizeof *a); a->id = id; *(void **)(a->raw + 0x10) = &worlds[w].reg; *(uint32_t *)(a->raw + 0x18) = id; *(void **)(a->raw + 0x200) = lvl[w]; *(void **)(a->raw + 0x248) = a->state;
    *(void **)pool_add(&pools[w][OWNER], id) = a; *(int64_t *)pool_add(&pools[w][UID], id) = uid; a->ab = pool_add(&pools[w][ABIL], id); a->fall = (float *)pool_add(&pools[w][FALL], id); a->type = (int32_t *)pool_add(&pools[w][TYPE], id);
    memset(a->ab, 0, 0x5B8); a->ab[0x174] = a->ab[0x180] = 2; a->ab[0x178] = a->ab[0x184] = 0; a->ab[0x1A4] = 3; *(float *)(a->ab + 0x1A8) = 0.05f; *a->type = 0; *a->fall = 0;
}
/* ---- the world ---- */
static Act me_c, me_s, other; static uint8_t told[0x108], rules[0x48]; static int sent_back, took, checks, stops; static uint64_t weird;
static void go(Act *a, const float *to) { for (int k = 0; k < 3; k++) a->state[k] = to[k]; }
/* game + 0xC9C96C0: with the rule on and near enough the player's own place counts, else it stays and the player is put back */
static uint64_t real_check(uint32_t *entity, uint8_t *t, void *user, uint8_t *r, void *ride, float *state, uint8_t **view) {
    float *p = (float *)(t + 0x38), d = 0; checks++; if ((uint64_t)user != 77 || (uint64_t)ride != 88 || !entity || !view) weird++;
    for (int k = 0; k < 3; k++) d += (state[k] - p[k]) * (state[k] - p[k]);
    if (r[0xC] == 1 && d <= *(float *)(r + 8)) { took++; for (int k = 0; k < 3; k++) state[k] = p[k]; } else if (d > 0.0001f) sent_back = 1;
    r[0xC] = 0; return 5;
}
static move_fn det; static int hooks, regs; static uint8_t *reg_ptr;
static int fake_hook(uint8_t *what, void *by, void **back) { hooks++; if ((uint32_t)(what - g_exe) != MC_MOVE_CHECK) return 5; det = by; *back = (void *)real_check; return 0; }
static void fake_reg(void *m, Str *a, Str *b, uint8_t *p, uint8_t v, void *c) { (void)b; (void)c; regs += m == fly_ && a->u.buf[0] == 'S' && a->u.buf[6] == 'S'; reg_ptr = p; *p = v; }
static void jump(uint8_t *at, void *to) { at[0] = 0x48; at[1] = 0xB8; *(void **)(at + 2) = to; at[10] = 0xFF; at[11] = 0xE0; }
/* the first Fly, as it is in the client: switching on, every tick, switching off */
static float kept;
static void old_enable(uint8_t *f) { if (!*(void **)(g_dll + RVA_LOCAL_PLAYER)) return; if (I32(f, 0xC0) == 0) { me_c.ab[0x174] = 2; me_c.ab[0x178] = 1; kept = me_c.ab[0x1A4] == 3 ? *(float *)(me_c.ab + 0x1A8) : 0; } }
static void old_tick(uint8_t *f, void *g) { (void)g; if (!*(void **)(g_dll + RVA_LOCAL_PLAYER)) return; if (I32(f, 0xC0) == 0) { me_c.ab[0x180] = 2; me_c.ab[0x184] = 1; me_c.ab[0x1A4] = 3; *(float *)(me_c.ab + 0x1A8) = *(float *)(f + 0x6C); } }
static void old_disable(uint8_t *f) { if (!*(void **)(g_dll + RVA_LOCAL_PLAYER)) return; if (I32(f, 0xC0) == 0) { me_c.ab[0x180] = 2; me_c.ab[0x184] = 0; me_c.ab[0x178] = 0; me_c.ab[0x1A4] = 3; *(float *)(me_c.ab + 0x1A8) = kept; } }
/* one player tick on one side: 1 forward, 1 up while flying; else it falls */
static void steps(Act *a, int keys) {
    float v = a->ab[0x178] ? *(float *)(a->ab + 0x1A8) * 10.92f : 0.2f;
    a->state[6] = 0; a->state[8] = keys & 1 ? v : 0; a->state[7] = a->ab[0x178] ? (keys & 2 ? 0.375f : 0) : a->state[1] > 64 ? a->state[7] - 0.08f : 0;
    for (int k = 0; k < 3; k++) a->state[k] += a->state[6 + k];
    if (a->state[1] < 64) a->state[1] = 64;
    if (a->ab[0x178] || a->state[1] <= 64) *a->fall = 0; else if (a->state[7] < 0) *a->fall -= a->state[7];
}

static int hacked;                                             /* a Fly mode that moves the player itself */
static void server_side(Act *a, int keys, int flies, const float *at) {
    steps(a, keys); for (int k = 0; k < 3; k++) ((float *)(told + 0x38))[k] = at[k];
    if (flies != a->ab[0x178]) { stops += !a->ab[0x178]; memcpy(me_c.ab, a->ab, 0x5B8); }            /* game + 0x35FC4B0: "no, you ..." and all its own abilities */
    uint8_t *view = (uint8_t *)&worlds[1]; uint32_t e[2] = {a->id, 1}; sent_back = 0;
    if (det(e, told, (void *)77, rules, (void *)88, a->state, &view) != 5) weird++;
    if (sent_back) go(&me_c, a->state);
}
static int backs;
static void run(int ticks, int keys) {
    for (int i = 0; i < ticks; i++) {
        if (enabled) side_tick(fly_, 0);
        if (hacked) { me_c.state[1] += 0.5f; me_c.state[2] += 1.5f; me_c.state[7] = 0.5f; me_c.state[8] = 1.5f; } else steps(&me_c, keys);
        server_side(&me_s, keys, me_c.ab[0x178], me_c.state); backs += sent_back;
    }
}
static void on(void) { enabled = 1; side_enable(fly_); }
static void off(void) { enabled = 0; side_disable(fly_); }
static int near_(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }
uint8_t *hb_base(void) { return g_dll; }
int main(void) {
    g_dll = VirtualAlloc(0, 0x600000, 0x3000, 0x40); g_exe = VirtualAlloc(0, 0xE000000, 0x3000, 0x40);
    *(void **)(g_dll + RVA_IAT_BADREAD) = (void *)IsBadReadPtr; *(uint32_t *)(g_exe + 0x3C) = 0x100; *(uint32_t *)(g_exe + 0x150) = 0xE000000;
    jump(g_dll + RVA_HOOK_CREATE, fake_hook); jump(g_dll + RVA_REG_BOOL, fake_reg); jump(g_dll + 0x1721B0, old_enable); jump(g_dll + 0x1723C0, old_tick); jump(g_dll + 0x173360, old_disable);
    lvlvt[VT_LEVEL_IS_CLIENT / 8] = (void *)is_client; *(void **)lvl[0] = *(void **)lvl[1] = lvlvt; lvl[0][0x238] = 1;
    flyvt[0xC8 / 8] = (void *)is_enabled; *(void **)fly_ = flyvt; F32(fly_, 0x6C) = 1.0f; I32(fly_, 0xC0) = 0;
    world(0); world(1); act(&me_c, 0, 5, -4294967295); act(&other, 1, 6, 101); act(&me_s, 1, 0x40003, -4294967295);
    float start[3] = {0, 64, 0}; go(&me_c, start); go(&me_s, start); go(&other, start); *(void **)(g_dll + RVA_LOCAL_PLAYER) = &me_c;
    det = real_check;
    on(); run(40, 3); check("without the server's side Fly is told to stop and put back, as you saw it", stops > 0 && backs > 0 && me_s.state[1] < 65); off();
    act(&other, 1, 7, 102); go(&me_c, start); go(&me_s, start); stops = backs = 0; me_c.ab[0x178] = 0; me_c.state[7] = me_s.state[7] = 0; run(3, 0); stops = backs = 0;

    server_fly_start(fly_); check("one hook and a switch called ServerSide in Fly, on", hooks == 1 && regs == 1 && *reg_ptr == 1); server_fly_start(fly_); check("a second start does nothing", hooks == 1 && regs == 1);
    run(5, 1); check("Fly off: the game's own check, and nothing is taken over", took == 0 && me_s.ab[0x184] == 0);
    float z = me_c.state[2]; on(); run(40, 3); float up = me_c.state[1];
    check("Fly on, from the ground: up 15 blocks in two seconds and never put back (told to stop once at most)", up > 78 && stops <= 1 && !backs && near_(me_s.state[1], up) && near_(me_s.state[2], me_c.state[2]));
    check("speed 1 is the normal Creative speed (11 blocks a second)", me_c.state[2] - z > 20 && me_c.state[2] - z < 23);
    run(40, 0); check("it stays up there without a key", me_c.state[1] == up && me_s.state[1] == up);
    F32(fly_, 0x6C) = 5.0f; z = me_c.state[2]; run(20, 1); check("speed 5: 55 blocks a second, on both sides", me_c.state[2] - z > 50 && !backs && near_(me_s.state[2], me_c.state[2])); F32(fly_, 0x6C) = 1.0f;
    stops = 0; me_c.ab[0x178] = me_s.ab[0x178] = 0; run(4, 0); check("jumping twice (the game tells both sides) stops it", me_s.ab[0x178] == 0 && me_c.ab[0x178] == 0 && me_c.state[1] < up); me_c.ab[0x178] = me_s.ab[0x178] = 1; run(4, 0); check("... and starts it again", me_s.ab[0x178] == 1 && me_c.ab[0x178] == 1 && !stops);
    check("no height is counted for a fall", *me_s.fall == 0);
    { float far_[3] = {500, 70, 500}; go(&me_s, far_); run(1, 0); check("teleported by the server: you go there, not back", backs == 1 && near_(me_c.state[0], 500) && near_(me_s.state[0], 500)); backs = 0; run(20, 2); check("... and fly on there", !backs && me_c.state[1] > 76); }
    server_side(&other, 0, 0, start); check("another player in your world is judged as always", other.ab[0x184] == 0 && !sent_back);
    { int t = took; float cheat[3] = {3, 64, 0}; go(&other, start); server_side(&other, 0, 0, cheat); check("... and put back when it cheats", took == t); go(&me_c, me_s.state); }
    { int64_t *mine = (int64_t *)element(pool(PTR(&me_c, OFF_REGISTRY), MC_UNIQUE_ID), U32(&me_c, OFF_ENTITY), 8), *servers = (int64_t *)element(pool(PTR(&me_s, OFF_REGISTRY), MC_UNIQUE_ID), U32(&me_s, OFF_ENTITY), 8), *friends = (int64_t *)element(pool(PTR(&other, OFF_REGISTRY), MC_UNIQUE_ID), U32(&other, OFF_ENTITY), 8), was = *mine, f = *friends;
      check("your number is read again all the time: in the next world you may be at the same address, and your old number may be a friend's", is_me((uint8_t *)&me_s) && !is_me((uint8_t *)&other) && (*mine = *servers = 777, *friends = was, is_me((uint8_t *)&other)) && (me_tick((uint8_t *)&me_c), is_me((uint8_t *)&me_s) && !is_me((uint8_t *)&other))); *mine = *servers = was; *friends = f; me_tick((uint8_t *)&me_c); }
    pool_add(&pools[1][RIDE], me_s.id); { int t = took; run(3, 0); check("riding something: not taken over", took == t); } pool_empty(&pools[1][RIDE]);
    off(); check("off: the player's side is as before", me_c.ab[0x178] == 0 && me_c.ab[0x184] == 0 && near_(*(float *)(me_c.ab + 0x1A8), 0.05f));
    run(4, 0); check("off: the server's too, and you fall", me_c.ab[0x178] == 0 && me_c.ab[0x184] == 0 && me_s.ab[0x178] == 0 && me_s.ab[0x184] == 0 && near_(*(float *)(me_s.ab + 0x1A8), 0.05f) && near_(*(float *)(me_c.ab + 0x1A8), 0.05f) && me_c.state[7] < 0 && near_(me_c.state[1], me_s.state[1]));
    run(200, 0); stops = backs = 0;

    *me_s.type = 0; on(); run(5, 0); *me_s.type = 1; run(2, 0); off(); run(2, 0); check("game mode changed to Creative meanwhile: you may still fly afterwards", me_s.ab[0x184] == 1); *me_s.type = 0; me_s.ab[0x184] = me_c.ab[0x184] = 0; run(300, 0);
    *reg_ptr = 0; took = 0; on(); run(10, 2); check("the switch off: nothing is taken over", took == 0 && me_s.ab[0x184] == 0); off(); *reg_ptr = 1; run(200, 0);
    lvl[1][0x238] = 1; took = 0; on(); run(10, 2); check("someone else's server: nothing happens", took == 0 && me_s.ab[0x184] == 0); off(); lvl[1][0x238] = 0; run(200, 0);

    stops = backs = 0; I32(fly_, 0xC0) = 2; on(); hacked = 1; run(40, 0); hacked = 0;
    check("Motion mode: 60 blocks along, 20 up, never put back", !backs && near_(me_s.state[1], me_c.state[1]) && near_(me_s.state[2], me_c.state[2]) && me_s.state[1] > 82);
    check("... without the game's flying, and no fall is counted", me_s.ab[0x178] == 0 && me_s.ab[0x184] == 0 && *me_s.fall == 0); off(); I32(fly_, 0xC0) = 0; run(300, 0);

    rules[0xC] = 1; F32(rules, 8) = 9; run(1, 0); check("a rule the server has set itself is used as it is", F32(rules, 8) == 9 && rules[0xC] == 0);
    on(); run(1, 0); check("and gets its number back", F32(rules, 8) == 9 && rules[0xC] == 0); off(); run(2, 0);
    { on(); run(5, 0); pool_empty(&pools[0][ABIL]); pool_empty(&pools[0][OWNER]); pool_empty(&pools[0][UID]); pool_empty(&pools[0][FALL]); pool_empty(&pools[0][TYPE]); act(&me_c, 0, 9, -4294967295); me_c.state[1] = me_s.state[1]; go(&me_c, me_s.state); run(3, 0); check("a new world with Fly still on: you fly there too", me_c.ab[0x178] == 1); off(); }
    { Act *l = *(void **)(g_dll + RVA_LOCAL_PLAYER); *(void **)(g_dll + RVA_LOCAL_PLAYER) = 0; on(); side_tick(fly_, 0); off(); check("no player: nothing", 1); *(void **)(g_dll + RVA_LOCAL_PLAYER) = l; }
    me_c.ab[0x1A4] = 1; on(); run(3, 0); off(); check("a player without a speed gets the normal one back", near_(*(float *)(me_c.ab + 0x1A8), 0.05f));
    { uint8_t *none = 0; uint32_t e[2] = {me_s.id, 1}; enabled = 1; det(e, told, (void *)77, rules, (void *)88, me_s.state, &none); uint32_t gone[2] = {1234, 1}; uint8_t *v = (uint8_t *)&worlds[1]; det(gone, told, (void *)77, rules, (void *)88, me_s.state, &v); enabled = 0; check("a view without a world, a player who has left", 1); }
    check("the game always gets its own inputs", weird == 0 && checks > 500);
    printf(bad ? "FAILED\n" : "all right\n");
    return bad;
}
'''
SIDE = r'''
#include <stdint.h>
uint8_t *hb_base(void);
#define get_dll_base hb_base
'''
def real_game():
    """The game's own check of a player's place (game + 0xC9C96C0), run in an emulator on made-up memory: do the numbers mean what serverfly_26_71.h says?"""
    import re, struct
    try: from unicorn import Uc, UC_ARCH_X86, UC_MODE_64, UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED, UcError; from unicorn.x86_const import UC_X86_REG_RCX as RCX, UC_X86_REG_RDX as RDX, UC_X86_REG_R8 as R8, UC_X86_REG_R9 as R9, UC_X86_REG_RSP as RSP, UC_X86_REG_RIP as RIP, UC_X86_REG_GS_BASE as GS, UC_X86_REG_RAX as RAX
    except ImportError: print("skipped  the game's own check: no emulator here"); return
    exe = Path(r"C:\XboxGames\Minecraft for Windows\Content\Minecraft.Windows.exe")
    if not exe.exists(): print("skipped  the game's own check: the game is not installed"); return
    text = (ROOT / "serverfly_26_71.h").read_text(encoding="utf-8")
    num = lambda n: int(re.search(rf"^#define {n}\s+(0x[0-9A-Fa-f]+|\d+)", text, re.M)[1], 0)
    CHECK, FAR, ON, OWNERS = num("MC_MOVE_CHECK"), num("RULE_FAR"), num("RULE_ON"), 0x85B93800
    bad = 0
    with open(exe, "rb") as f:
        head = f.read(0x1000); pe = struct.unpack_from("<I", head, 0x3C)[0]; count = struct.unpack_from("<H", head, pe + 6)[0]; opt = struct.unpack_from("<H", head, pe + 20)[0]; base = struct.unpack_from("<Q", head, pe + 48)[0]
        secs = [struct.unpack_from("<IIII", head, pe + 24 + opt + 40 * i + 8) for i in range(count)]
        def page(rva):
            for v, a, rs, raw in secs:
                if a <= rva < a + max(v, rs):
                    f.seek(raw + rva - a); return f.read(max(0, min(0x1000, rs - (rva - a)))).ljust(0x1000, b"\0") if rva - a < rs else bytes(0x1000)
        for what, rule, away, riding, want in (("far off, without the rule", 0, 5.0, 0, "back"), ("far off, with the rule", 1, 5.0, 0, "taken"), ("further than the rule allows", 1, 9.0, 0, "back"), ("riding: the vehicle counts", 1, 5.0, 1, "")):
            u = Uc(UC_ARCH_X86, UC_MODE_64); H = 0x10000000; u.mem_map(H, 0x200000); u.mem_map(0x7000000, 0x100000); u.mem_map(0x6000000, 0x10000); u.reg_write(GS, 0x6000000); u.mem_write(0x6000058, struct.pack("<Q", 0x6001000)); u.mem_write(0x6001000, struct.pack("<Q", 0x6002000) * 512); u.mem_write(0x6002000, struct.pack("<I", 0x7FFFFFFF) * 0x800)
            at = [H]
            def new(n, data=b""):
                p = at[0]; at[0] += (n + 31) & ~31; u.mem_write(p, data); return p
            q = lambda p, v: u.mem_write(p, struct.pack("<Q", v & 2**64 - 1)); d = lambda p, v: u.mem_write(p, struct.pack("<I", v & 2**32 - 1)); fl = lambda p, *v: u.mem_write(p, struct.pack(f"<{len(v)}f", *v))
            E, ID = new(0x200), 0x40003; reg = E + 0x30; keys = {}
            def store(key, size, ids=(ID,)):
                s = new(0x80); pages = new(8); sparse = new(0x2000, b"\xff" * 0x2000); q(pages, sparse); q(s + 8, pages); q(s + 0x10, pages + 8)
                packed = new(64); [d(packed + 4 * i, x) for i, x in enumerate(ids)]; q(s + 0x20, packed); q(s + 0x28, packed + 4 * len(ids))
                data = new(max(size, 1) * 128); dp = new(8); q(dp, data); q(s + 0x50, dp); [d(sparse + 4 * (x & 0x7FF), x & 0xFFFC0000 | i) for i, x in enumerate(ids)]; keys[key] = s; return s, data
            _, owner = store(OWNERS, 8); _, state = store(0x1B5D5238, 0x24); _, rot = store(0x75DF36B7, 16); _, replay = store(0x9FC78512, 0x20); store(0x9671BA31, 0x14, ()); store(0xC29078A0, 0, ()); store(0xF95D258F, 0, (ID,))
            ride, _ = store(0x98E40C0E, 16, (ID,) if riding else ()); _, pen = store(0x256B41F6, 0x38)
            buckets = new(8 * 16, b"\xff" * 128); nodes = new(32 * len(keys))
            for i, (k, s) in enumerate(keys.items()):
                b = buckets + 8 * (k & 15); q(nodes + 32 * i, struct.unpack("<q", u.mem_read(b, 8))[0]); d(nodes + 32 * i + 8, k); q(nodes + 32 * i + 16, s); q(b, i)
            q(reg + 0x48, buckets); q(reg + 0x50, buckets + 128); q(reg + 0x68, nodes); q(reg + 0x70, nodes + 32 * len(keys))
            yes = 0x6008000; u.mem_write(yes, b"\x31\xC0\xC3"); vt = new(0xC00); [q(vt + 8 * i, yes) for i in range(0x180)]; other = new(0x40); q(other, vt); level = new(0x100); q(level, vt)
            u.mem_write(yes + 16, b"\x48\xB8" + struct.pack("<Q", other) + b"\xC3"); q(vt + 0xA40, yes + 16)
            actor = new(0xC00); q(actor + 8, E); q(actor + 16, reg); d(actor + 24, ID); q(actor + 0x200, level); q(owner, actor); q(replay + 0x10, other)
            fl(state, 0, 70, 0); told = new(0x108); fl(told + 0x38, away, 70, 0); rules = new(0x48); fl(rules + FAR, 64.0); u.mem_write(rules + ON, bytes([rule]))
            ctx = new(16); d(ctx, ID); view = new(0x60); q(view, E); q(view + 0x38, 4); passenger = new(16); q(passenger, ride); d(passenger + 8, ID)
            seen = []
            def code(uc, a, n, _):
                r = a - base
                if r == 0xC87F70: seen.append(("taken", uc.reg_read(RCX) == actor + 8, struct.unpack("<3f", uc.mem_read(uc.reg_read(RDX), 12)) == (away, 70.0, 0.0)))
                elif r == 0x10CEFD40 - 0: pass
                elif a == yes: seen.append(("call",)); return
                else: return
                sp = uc.reg_read(RSP); uc.reg_write(RIP, struct.unpack("<Q", uc.mem_read(sp, 8))[0]); uc.reg_write(RSP, sp + 8)
            u.hook_add(UC_HOOK_CODE, code)
            def missing(uc, kind, a, n, v, _):
                r = (a & ~0xFFF) - base; data = page(r) if 0x1000 <= r < 0x20000000 else None
                if data is None: return False
                if r == 0x10CEF000: data = data[:0xD40] + struct.pack("<Q", 0x6008100) + data[0xD48:]          # calls through a pointer are checked first: plain here
                uc.mem_map(a & ~0xFFF, 0x1000); uc.mem_write(a & ~0xFFF, data); return True
            u.hook_add(UC_HOOK_MEM_UNMAPPED, missing); u.mem_write(0x6008100, b"\xFF\xE0")
            sp = 0x70F0008; q(sp, 0x6009000); q(sp + 0x28, passenger); q(sp + 0x30, state); q(sp + 0x38, view); u.mem_write(0x6009000, b"\xF4")
            u.reg_write(RSP, sp); u.reg_write(RCX, ctx); u.reg_write(RDX, told); u.reg_write(R8, new(0x250)); u.reg_write(R9, rules)
            try: u.emu_start(base + CHECK, 0x6009000, timeout=20_000_000, count=2_000_000); err = "" if u.reg_read(RIP) == 0x6009000 else "did not end"
            except UcError as e: err = f"{e} at game + {u.reg_read(RIP) - base:#x}"
            took = [s for s in seen if s[0] == "taken"]; left = u.mem_read(rules + ON, 1)[0]
            ok = not err and ((took == [("taken", True, True)]) if want == "taken" else not took) and (want == "" or left == 0)
            print("ok    " if ok else "WRONG ", f"the game's own check, {what}: {'your place counts' if took else 'not taken'}", err); bad += not ok
    if bad: sys.exit("the game's own check does something else")
def main():
    with tempfile.TemporaryDirectory() as t:
        t = Path(t)
        for f in ROOT.glob("*.h"): (t / f.name).write_bytes(f.read_bytes())
        (t / "yorune_bots_26_71.c").write_bytes((ROOT / "yorune_bots_26_71.c").read_bytes()); (t / "h.c").write_text(HARNESS, encoding="utf-8")
        # the player's side: its own lines, cut out of the other file
        text = (ROOT / "hitbox_bow_ext_26_71.c").read_text(encoding="utf-8")
        defines = "\n".join(l for l in text.split("\n") if l.startswith(("#define AB_", "#define NORMAL_SPEED", "#define OFF_FLY_", "#define RVA_FLY_", "#define ENTT_ABILITIES")))
        state = text[text.rindex("typedef struct {", 0, text.index("} FlySpState;")):text.index("} FlySpState;")] + "} FlySpState;\nstatic FlySpState g_fly_sp;\n"
        code = text[text.index("static void *entt_try_get("):text.index("/* ============================================================================\n * ClickGUI In-Menu Keybind System")]
        (t / "side.c").write_text(SIDE + defines + "\n" + state + code + "\nvoid side_enable(void *f) { fly_sp_on_enable(f); }\nvoid side_tick(void *f, void *g) { fly_sp_on_tick(f, g); }\nvoid side_disable(void *f) { fly_sp_on_disable(f); }\n", encoding="utf-8")
        subprocess.run(["gcc", "-O1", "-w", "-fno-strict-aliasing", "h.c", "side.c", "-o", "h.exe"], cwd=t, check=True)
        r = subprocess.run([str(t / "h.exe")], capture_output=True, text=True, timeout=60)
        print(r.stdout, end="")
        if r.returncode: sys.exit(f"exit {r.returncode:#x}")
main(); real_game()
