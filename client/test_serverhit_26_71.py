#!/usr/bin/env python3
"""Hitbox on the server's side: runs the client's own code against a small made-up server with players, mobs, walls and arrows.

The game around it is a stand-in, so what the real game does can only be seen there.
Usage: py test_serverhit_26_71.py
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
int printf(const char *, ...); void exit(int); double sqrt(double);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned long long, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall IsBadReadPtr(const void *, uint64_t);
static int bad;
static void check(const char *what, int ok) { printf("%s  %s\n", ok ? "ok   " : "WRONG", what); bad += !ok; }
/* ---- the game's store of components ---- */
typedef struct { uint8_t raw[0x60]; uint32_t *sparse[4]; uint32_t ids[600]; uint8_t *pages[8]; uint8_t data[600 * 8]; int n; } Pool;
typedef struct { uint8_t raw[0x80]; int64_t bucket[4]; uint8_t node[4 * 32]; } Reg;
static void pool_init(Pool *p) {
    for (int i = 0; i < 4; i++) { p->sparse[i] = VirtualAlloc(0, 0x2000, 0x3000, 4); for (int k = 0; k < 2048; k++) p->sparse[i][k] = 0xFFFFFFFFu; }
    for (int i = 0; i < 8; i++) p->pages[i] = p->data + i * 128 * 8;
    *(void **)(p->raw + 8) = p->sparse; *(void **)(p->raw + 0x10) = p->sparse + 4;
    *(void **)(p->raw + 0x20) = p->ids; *(void **)(p->raw + 0x28) = p->ids; *(void **)(p->raw + 0x50) = p->pages;
}
static void pool_add(Pool *p, uint32_t id, uint64_t v) {
    p->ids[p->n] = id; ((uint64_t *)p->data)[p->n] = v; p->sparse[(id & 0x3FFFF) >> 11][id & 0x7FF] = (id & 0xFFFC0000u) | (uint32_t)p->n; p->n++;
    *(void **)(p->raw + 0x28) = p->ids + p->n;
}
static void pool_drop(Pool *p, uint32_t id) {                  /* the last one takes its place, as in the game */
    int i = (int)(p->sparse[(id & 0x3FFFF) >> 11][id & 0x7FF] & 0x3FFFF), l = --p->n;
    p->ids[i] = p->ids[l]; ((uint64_t *)p->data)[i] = ((uint64_t *)p->data)[l];
    p->sparse[(p->ids[i] & 0x3FFFF) >> 11][p->ids[i] & 0x7FF] = (p->ids[i] & 0xFFFC0000u) | (uint32_t)i;
    p->sparse[(id & 0x3FFFF) >> 11][id & 0x7FF] = 0xFFFFFFFFu; *(void **)(p->raw + 0x28) = p->ids + p->n;
}
static void reg_init(Reg *r, Pool *owners, Pool *uids) {
    for (int i = 0; i < 4; i++) r->bucket[i] = -1;
    uint32_t key[2] = {MC_ACTOR_OWNERS, MC_UNIQUE_ID}; Pool *p[2] = {owners, uids};
    for (int i = 0; i < 2; i++) {
        uint8_t *n = r->node + i * 32; *(int64_t *)n = r->bucket[key[i] & 3]; r->bucket[key[i] & 3] = i;
        *(uint32_t *)(n + 8) = key[i]; *(void **)(n + 0x10) = p[i];
    }
    *(void **)(r->raw + 0x48) = r->bucket; *(void **)(r->raw + 0x50) = r->bucket + 4; *(void **)(r->raw + 0x68) = r->node; *(void **)(r->raw + 0x70) = r->node + 64;
}
/* ---- actors ---- */
typedef struct { uint8_t raw[0xC00]; float state[9], box[8]; int64_t uid; } Act;
static Act me_c, me_s, zombie, friend_, item, far_, arrow, crowd[80];
static Pool own_c, uid_c, own_s, uid_s; static Reg reg_c, reg_s;
static uint8_t lvl_c[0x400], lvl_s[0x400], hitbox[0x100]; static void *lvlvt[400], *hbvt[40]; static int enabled = 1;
static uint8_t is_client(uint8_t *l) { return l[0x238]; }
static uint8_t is_enabled(void *m) { (void)m; return (uint8_t)enabled; }
static void place(Act *a, float x, float y, float z) {
    float w = a->box[6], h = a->box[7]; a->state[0] = x; a->state[1] = y; a->state[2] = z;
    a->box[0] = x - w / 2; a->box[1] = y; a->box[2] = z - w / 2; a->box[3] = x + w / 2; a->box[4] = y + h; a->box[5] = z + w / 2;
}
static void act(Act *a, Reg *r, Pool *o, Pool *u, uint8_t *level, uint32_t id, int64_t uid, int cat, float w, float h, float x, float y, float z) {
    *(void **)(a->raw + 0x10) = r; *(uint32_t *)(a->raw + 0x18) = id; *(void **)(a->raw + 0x200) = level; a->raw[0x240] = (uint8_t)cat;
    *(void **)(a->raw + 0x248) = a->state; *(void **)(a->raw + 0x250) = a->box; a->box[6] = w; a->box[7] = h; a->uid = uid; place(a, x, y, z);
    pool_add(o, id, (uint64_t)a); pool_add(u, id, (uint64_t)uid);
}
/* ---- walls ---- */
static uint8_t stone[0x100], air[0x100], legs[2][0x300], src[16], *srcvt[4]; static int wall_x = 1000;
static uint8_t *get_block(void *s, const int32_t *p) { (void)s; return p[0] == wall_x ? stone : air; }
static uint8_t *source_of(void) { return src; }
/* ---- what the server does ---- */
static int hits, saw_big, mode_; static Act *owner_; static Act *hit_who;
static struct { uint8_t raw[0x70]; int kind; uint8_t rest[0x40]; Act *who; } attack = {{0}, 1};
static uint64_t real_hit(void *t, uint8_t *player, uint64_t trusted, void *more) {   /* game + 0x3A995A0: from the eyes to the box, 3 blocks */
    (void)more; Act *who = attack.who; if (t != &attack) return 99; if (trusted & 0xFF) { hits++; return 1; } Act *p = (Act *)player; float eye[3] = {p->state[0], p->state[1] + 1.62f, p->state[2]}, d = 0;
    for (int k = 0; k < 3; k++) { float v = eye[k] < who->box[k] ? who->box[k] : eye[k] > who->box[k + 3] ? who->box[k + 3] : eye[k]; d += (eye[k] - v) * (eye[k] - v); }
    int ok = sqrt(d) <= 3.0; hits += ok; saw_big = who->box[3] - who->box[0] > who->box[6] + 0.1f; return ok ? 1 : 7;
}
static uint64_t real_shot(uint8_t *shot, uint8_t *data, void *c, void *dd) {        /* a line against every box, 0.3 around it */
    (void)data; (void)c; (void)dd; Act *a = (Act *)shot; hit_who = 0;
    for (int i = 0; i < own_s.n; i++) {
        Act *t = ((Act **)own_s.data)[i]; if (t == a || t == owner_ || !(t->raw[0x240] & 3)) continue;
        float in = 0, out = 1; int miss = 0;
        for (int k = 0; k < 3; k++) {
            float v = a->state[6 + k], lo = t->box[k] - 0.3f - a->state[k], hi = t->box[k + 3] + 0.3f - a->state[k];
            if (v == 0) { if (lo > 0 || hi < 0) miss = 1; continue; }
            lo /= v; hi /= v; if (lo > hi) { float x = lo; lo = hi; hi = x; } if (lo > in) in = lo; if (hi < out) out = hi;
        }
        if (!miss && in <= out) { hit_who = t; break; }
    }
    if (hit_who && mode_ == 1) for (int k = 0; k < 6; k++) hit_who->box[k] += k % 3 == 0 ? 0.4f : k % 3 == 1 ? 0.2f : 0;    /* pushed */
    if (hit_who && mode_ == 2) place(hit_who, 9, 64, 5);                                                                     /* put somewhere: a new box */
    if (hit_who && mode_ == 3) { pool_drop(&own_s, *(uint32_t *)(hit_who->raw + 0x18)); pool_drop(&uid_s, *(uint32_t *)(hit_who->raw + 0x18)); }
    return 0;
}
static uint8_t *owner_of(void *p) { (void)p; return (uint8_t *)owner_; }
static void jump(uint8_t *at, void *to) { at[0] = 0x48; at[1] = 0xB8; *(void **)(at + 2) = to; at[10] = 0xFF; at[11] = 0xE0; }
static uint64_t (*det_hit)(void *, uint8_t *, uint64_t, void *), (*det_shot)(uint8_t *, uint8_t *, void *, void *); static int hooks;
static int fake_hook(uint8_t *what, void *by, void **back) {
    uint32_t rva = (uint32_t)(what - g_exe); hooks++;
    if (rva == MC_HIT_CHECK) { det_hit = by; *back = (void *)real_hit; return 0; }
    if (rva == MC_SHOT_TICK) { det_shot = by; *back = (void *)real_shot; return 0; }
    return 5;
}
static int regs; static uint8_t *reg_ptr; static char reg_name[16];
static void fake_reg(void *m, Str *a, Str *b, uint8_t *p, uint8_t v, void *c) { (void)m; (void)b; (void)c; regs++; reg_ptr = p; *p = v; for (int i = 0; i < 16; i++) reg_name[i] = a->u.buf[i]; }
static int own_size(Act *a) { return a->box[3] - a->box[0] < a->box[6] + 0.001f && a->box[3] - a->box[0] > a->box[6] - 0.001f && a->box[4] - a->box[1] < a->box[7] + 0.001f && a->box[4] - a->box[1] > a->box[7] - 0.001f; }
static int all_real(void) { int ok = 1; for (int i = 0; i < own_s.n; i++) ok &= own_size(((Act **)own_s.data)[i]); return ok; }
static void fly(float x, float y, float z, float vx, float vy, float vz) { place(&arrow, x, y, z); arrow.state[6] = vx; arrow.state[7] = vy; arrow.state[8] = vz; det_shot(arrow.raw, arrow.raw, 0, 0); }
int main(void) {
    g_dll = VirtualAlloc(0, 0x600000, 0x3000, 0x40); g_exe = VirtualAlloc(0, 0x6000000, 0x3000, 0x40);
    *(void **)(g_dll + RVA_IAT_BADREAD) = (void *)IsBadReadPtr; *(uint32_t *)(g_exe + 0x3C) = 0x100; *(uint32_t *)(g_exe + 0x150) = 0x6000000;
    jump(g_dll + RVA_HOOK_CREATE, fake_hook); jump(g_dll + RVA_REG_BOOL, fake_reg); jump(g_exe + MC_SHOT_OWNER, owner_of);
    lvlvt[VT_LEVEL_IS_CLIENT / 8] = (void *)is_client; *(void **)lvl_c = *(void **)lvl_s = lvlvt; lvl_c[0x238] = 1;
    hbvt[0xC8 / 8] = (void *)is_enabled; *(void **)hitbox = hbvt; hitbox[HB_MOBS] = 1; *(float *)(hitbox + HB_HEIGHT) = 3; *(float *)(hitbox + HB_WIDTH) = 4;
    pool_init(&own_c); pool_init(&uid_c); pool_init(&own_s); pool_init(&uid_s); reg_init(&reg_c, &own_c, &uid_c); reg_init(&reg_s, &own_s, &uid_s);
    /* blocks: the player's component holds a source whose third function gives the block */
    for (int i = 0; i < 2; i++) { const char *n = i ? "minecraft:air" : "minecraft:stone"; uint8_t *l = legs[i]; int k = 0; for (; n[k]; k++) l[0x20 + k] = (uint8_t)n[k]; *(uint64_t *)(l + 0x30) = (uint64_t)k; *(uint64_t *)(l + 0x38) = 15; }
    *(void **)(stone + 0x68) = legs[0]; *(void **)(air + 0x68) = legs[1];
    act(&me_c, &reg_c, &own_c, &uid_c, lvl_c, 5, -4294967295, 1, 0.6f, 1.8f, 0, 64, 0);
    act(&me_s, &reg_s, &own_s, &uid_s, lvl_s, 0x40003, -4294967295, 1, 0.6f, 1.8f, 0, 64, 0);
    act(&zombie, &reg_s, &own_s, &uid_s, lvl_s, 7, 100, 2, 0.6f, 1.95f, 5, 64, 0);
    act(&friend_, &reg_s, &own_s, &uid_s, lvl_s, 2100, 101, 1, 0.6f, 1.8f, 0, 64, 5);
    act(&item, &reg_s, &own_s, &uid_s, lvl_s, 9, 102, 4, 0.25f, 0.25f, 2, 64, 1);
    act(&far_, &reg_s, &own_s, &uid_s, lvl_s, 10, 103, 2, 0.6f, 1.95f, 40, 64, 40);
    act(&arrow, &reg_s, &own_s, &uid_s, lvl_s, 11, 104, 8, 0.25f, 0.25f, 0, 65, 0);
    *(void **)(g_dll + RVA_LOCAL_PLAYER) = &me_c;

    server_hits_start(hitbox);
    check("two hooks and one switch called ServerSide, on", hooks == 2 && regs == 1 && *reg_ptr == 1 && reg_name[0] == 'S' && reg_name[6] == 'S');
    server_hits_start(hitbox); check("a second start does nothing", hooks == 2 && regs == 1);
    owner_ = &me_s;

    uint64_t r = det_hit((attack.who = &zombie, &attack), me_s.raw, 0, 0);
    check("your hit on a mob 5 blocks away counts", r == 1);
    check("and on one 57 blocks away", det_hit((attack.who = &far_, &attack), me_s.raw, 0, 0) == 1);
    attack.kind = 0; check("talking to it from there does not", det_hit(&attack, me_s.raw, 0, 0) == 7); attack.kind = 1;
    check("... and everyone has their own size back", all_real());
    *reg_ptr = 0; check("switched off, it does not count", det_hit((attack.who = &zombie, &attack), me_s.raw, 0, 0) == 7 && !saw_big); *reg_ptr = 1;
    enabled = 0; check("Hitbox off: neither", det_hit((attack.who = &zombie, &attack), me_s.raw, 0, 0) == 7); enabled = 1;
    hitbox[HB_MOBS] = 0; fly(3.5f, 65, 1.6f, 3, 0, 0); check("Mobs off: a mob keeps its size for arrows", !hit_who); hitbox[HB_MOBS] = 1;
    check("someone else's hit is judged as always", det_hit((attack.who = &me_s, &attack), friend_.raw, 0, 0) == 7 && !saw_big && all_real());
    wall_x = 4; fly(3.5f, 65, 1.6f, 3, 0, 0); check("an arrow does not reach through a wall", !hit_who); wall_x = 1000;
    lvl_s[0x238] = 1; check("on someone else's server nothing changes", det_hit((attack.who = &zombie, &attack), me_s.raw, 0, 0) == 7 && !saw_big); lvl_s[0x238] = 0;
    check("nor on the client's own copy", (det_hit((attack.who = &zombie, &attack), me_c.raw, 0, 0), !saw_big));

    fly(3.5f, 65, 1.6f, 3, 0, 0); check("your arrow 1.6 blocks beside a mob hits it", hit_who == &zombie && all_real());
    fly(3.5f, 65, 2.6f, 3, 0, 0); check("2.6 beside it does not", !hit_who && all_real());
    enabled = 0; fly(3.5f, 65, 1.6f, 3, 0, 0); check("without Hitbox 1.6 misses too", !hit_who); enabled = 1;
    owner_ = &friend_; fly(3.5f, 65, 1.6f, 3, 0, 0); check("someone else's arrow misses", !hit_who); owner_ = 0; fly(3.5f, 65, 1.6f, 3, 0, 0); check("nobody's arrow misses", !hit_who); owner_ = &me_s;
    fly(5, 65, 1.6f, 0, 0, 0); check("one that is stuck in the ground does nothing", !hit_who || own_size(hit_who));
    mode_ = 1; float before = zombie.box[0]; fly(3.5f, 65, 1.6f, 3, 0, 0); check("a mob that is pushed back keeps the push and its own size", hit_who == &zombie && own_size(&zombie) && zombie.box[0] > before + 0.39f && zombie.box[0] < before + 0.41f);
    place(&zombie, 5, 64, 0); mode_ = 2; fly(3.5f, 65, 1.6f, 3, 0, 0); check("one that is moved elsewhere has the box it got there", own_size(&zombie) && zombie.box[0] > 8.6f && zombie.box[0] < 8.8f);
    place(&zombie, 5, 64, 0); mode_ = 3; int n = own_s.n; fly(3.5f, 65, 1.6f, 3, 0, 0); check("one that dies is left alone, the others are fine", own_s.n == n - 1 && all_real()); mode_ = 0;
    for (int i = 0; i < 80; i++) act(&crowd[i], &reg_s, &own_s, &uid_s, lvl_s, 3000 + (uint32_t)i, 200 + i, 2, 0.6f, 1.95f, 4 + (float)(i % 10) * 0.2f, 64, (float)(i / 10) * 0.2f);
    fly(3.5f, 65, 1.6f, 3, 0, 0); check("a crowd of 80", hit_who && all_real());
    *(void **)(own_s.raw + 0x20) = 0; fly(3.5f, 65, 1.6f, 3, 0, 0); check("a world that is closing", 1);
    *(void **)(own_s.raw + 0x20) = own_s.ids; *(void **)(g_dll + RVA_LOCAL_PLAYER) = 0; check("no player: as always", det_hit((attack.who = &far_, &attack), me_s.raw, 0, 0) == 7);
    printf(bad ? "FAILED\n" : "all right\n");
    return bad;
}
'''
def main():
    source = HARNESS
    with tempfile.TemporaryDirectory() as t:
        t = Path(t)
        # the way a player's view of the blocks is reached is tested elsewhere
        shared = (ROOT / "yorune_shared_26_71.h").read_text(encoding="utf-8")
        for f in ROOT.glob("*.h"): (t / f.name).write_bytes(f.read_bytes())
        start = shared.index("static uint8_t *block_at(uint8_t *lp, const int32_t *pos) {"); end = shared.index("\n}\n", start) + 3
        (t / "yorune_shared_26_71.h").write_text(shared[:start] + "static uint8_t *get_block(void *, const int32_t *);\nstatic uint8_t *block_at(uint8_t *lp, const int32_t *pos) { (void)lp; return get_block(0, pos); }\n" + shared[end:], encoding="utf-8")
        (t / "yorune_bots_26_71.c").write_bytes((ROOT / "yorune_bots_26_71.c").read_bytes()); (t / "h.c").write_text(source, encoding="utf-8")
        subprocess.run(["gcc", "-O1", "-w", "-fno-strict-aliasing", "h.c", "-o", "h.exe"], cwd=t, check=True)
        r = subprocess.run([str(t / "h.exe")], capture_output=True, text=True, timeout=60)
        print(r.stdout, end="")
        if r.returncode: sys.exit(f"exit {r.returncode:#x}")
main()
