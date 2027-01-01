#!/usr/bin/env python3
"""AutoCrystal and CrystalAura: the client's own code in a small made-up fight, against a server with a delay and the real one's rules.

The server only counts a hit when the view it was last told meets the crystal, at most 3 blocks from the eyes to its box.
The game around it is a stand-in, so how it goes against a real server can only be seen there.
Usage: py test_crystal_26_71.py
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
int printf(const char *, ...); double sin(double), cos(double), atan2(double, double), sqrt(double), floor(double);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned long long, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall IsBadReadPtr(const void *, uint64_t);
static int bad;
static void check(const char *what, int ok) { printf("%s  %s\n", ok ? "ok   " : "WRONG", what); bad += !ok; }
typedef struct { uint8_t raw[0x60]; uint32_t *sparse[4]; uint32_t ids[600]; uint8_t *pages[8]; uint8_t data[600 * 8]; int n, size; } Pool;
static struct Reg { uint8_t raw[0x80]; int64_t bucket[4]; uint8_t node[4 * 32]; } reg; static Pool owners, types;
static void pool_init(Pool *p, int size, uint32_t key, int at) {
    p->size = size; for (int i = 0; i < 4; i++) { p->sparse[i] = VirtualAlloc(0, 0x2000, 0x3000, 4); for (int k = 0; k < 2048; k++) p->sparse[i][k] = 0xFFFFFFFFu; }
    for (int i = 0; i < 8; i++) p->pages[i] = p->data + i * 128 * size;
    *(void **)(p->raw + 8) = p->sparse; *(void **)(p->raw + 0x10) = p->sparse + 4; *(void **)(p->raw + 0x20) = *(void **)(p->raw + 0x28) = p->ids; *(void **)(p->raw + 0x50) = p->pages;
    if (!at) for (int i = 0; i < 4; i++) reg.bucket[i] = -1;
    uint8_t *n = reg.node + at * 32; *(int64_t *)n = reg.bucket[key & 3]; reg.bucket[key & 3] = at; *(uint32_t *)(n + 8) = key; *(void **)(n + 0x10) = p;
    *(void **)(reg.raw + 0x48) = reg.bucket; *(void **)(reg.raw + 0x50) = reg.bucket + 4; *(void **)(reg.raw + 0x68) = reg.node; *(void **)(reg.raw + 0x70) = reg.node + (at + 1) * 32;
}
static uint8_t *pool_add(Pool *p, uint32_t id) { p->ids[p->n] = id; p->sparse[(id & 0x3FFFF) >> 11][id & 0x7FF] = (id & 0xFFFC0000u) | (uint32_t)p->n; *(void **)(p->raw + 0x28) = p->ids + ++p->n; return p->data + (p->n - 1) * p->size; }
static void pool_drop(Pool *p, uint32_t id) {
    int i = (int)(p->sparse[(id & 0x3FFFF) >> 11][id & 0x7FF] & 0x3FFFF), l = --p->n; p->ids[i] = p->ids[l]; for (int k = 0; k < p->size; k++) p->data[i * p->size + k] = p->data[l * p->size + k];
    p->sparse[(p->ids[i] & 0x3FFFF) >> 11][p->ids[i] & 0x7FF] = (p->ids[i] & 0xFFFC0000u) | (uint32_t)i; p->sparse[(id & 0x3FFFF) >> 11][id & 0x7FF] = 0xFFFFFFFFu; *(void **)(p->raw + 0x28) = p->ids + p->n;
}
/* ---- who is there ---- */
typedef struct { uint8_t raw[0xC00]; float state[9], box[8], turn[4]; int used, friendly; float hp; uint32_t id; int dies; } Act;
static Act me, foe, cow, boom[40]; static uint32_t next = 5; static void *lpvt[256]; static int armor_ = 20, swings;
static int armor_of(void *a) { return a == &me || a == &foe ? armor_ : 0; }
static void swing_(void *a, uint8_t k, int s) { (void)a; (void)k; (void)s; swings++; }
static void body(Act *a, float x, float y, float z, float w, float h, float eye) { a->state[0] = x; a->state[1] = y + eye; a->state[2] = z; a->box[0] = x - w / 2; a->box[1] = y; a->box[2] = z - w / 2; a->box[3] = x + w / 2; a->box[4] = y + h; a->box[5] = z + w / 2; }
static void enter(Act *a, int type, int cat) {
    a->id = next++; a->used = 1; *(void **)a->raw = lpvt; *(void **)(a->raw + 0x10) = &reg; *(uint32_t *)(a->raw + 0x18) = a->id; *(void **)(a->raw + OFF_STATE) = a->state; *(void **)(a->raw + OFF_BOX) = a->box; *(void **)(a->raw + OFF_ROTATION) = a->turn; a->raw[0x240] = (uint8_t)cat; a->hp = 20;
    *(void **)pool_add(&owners, a->id) = a; *(int32_t *)pool_add(&types, a->id) = type;
}
static void leave(Act *a) { pool_drop(&owners, a->id); pool_drop(&types, a->id); a->used = 0; }
/* ---- blocks: a stone floor at 63, and what is put on it ---- */
static uint8_t kinds[4][0x100], legs[4][0x300]; static struct { int x, y, z, k; } set_[64]; static int sets; enum { K_AIR, K_STONE, K_OBS, K_CRY };
static int kind_at(int x, int y, int z) { for (int i = sets - 1; i >= 0; i--) if (set_[i].x == x && set_[i].y == y && set_[i].z == z) return set_[i].k; return y <= 63 ? K_STONE : K_AIR; }
static void put(int x, int y, int z, int k) { set_[sets].x = x; set_[sets].y = y; set_[sets].z = z; set_[sets++].k = k; }
static uint8_t *get_block(void *s, const int32_t *p) { (void)s; return kinds[kind_at(p[0], p[1], p[2])]; }
/* ---- what you hold ---- */
static uint8_t supplies[0x100], *cont[1], stacks[9][0x40], items[9][0x300], *weak[9]; static void *contvt[16]; static int crystals = 64, picks;
static uint8_t *get_stack(void *c, int slot) { (void)c; return slot >= 0 && slot < 9 ? stacks[slot] : 0; }
static void slot_(int s, const char *n) { stacks[s][0x22] = n != 0; int k = 0; for (; n && n[k]; k++) items[s][0x100 + k] = (uint8_t)n[k]; items[s][0x100 + k] = 0; *(void **)(items[s] + 0xD8) = items[s] + 0x100; *(uint64_t *)(items[s] + 0xE8) = (uint64_t)k; *(uint64_t *)(items[s] + 0xF0) = 31; weak[s] = items[s]; *(void **)(stacks[s] + 8) = &weak[s]; }
static int same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static const char *held(void) { int s = *(int *)(supplies + 0x10); return stacks[s][0x22] ? (char *)items[s] + 0x100 : ""; }
/* ---- the server: hears everything a tick at a time, answers after a delay ---- */
static int lag = 2, clock_, places, pops, missed, denied, told_ok; static float server_view[2]; static struct { int at, x, y, z; } coming[64]; static int n_coming;
static int meets(Act *t, const float *view, double *how) {
    double p = view[0] * 0.017453292, y = view[1] * 0.017453292, d[3] = {-sin(y) * cos(p), -sin(p), cos(y) * cos(p)}, in = 0, out = 99;
    for (int k = 0; k < 3; k++) { double lo = (t->box[k] - me.state[k]) / (d[k] + 1e-12), hi = (t->box[k + 3] - me.state[k]) / (d[k] + 1e-12); if (lo > hi) { double x = lo; lo = hi; hi = x; } if (lo > in) in = lo; if (hi < out) out = hi; }
    *how = in; return in <= out;
}
static uint64_t build_(void *g, const int32_t *p, uint8_t side, uint32_t hand, uint8_t x) {
    (void)g; (void)hand; (void)x; static const int d[6][3] = {{0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}};
    if (same(held(), "obsidian")) { put(p[0] + d[side][0], p[1] + d[side][1], p[2] + d[side][2], K_OBS); return 1; }
    if (!same(held(), "end_crystal") || kind_at(p[0], p[1], p[2]) != K_OBS || kind_at(p[0], p[1] + 1, p[2]) || crystals <= 0) { denied++; return 0; }
    for (int i = 0; i < n_coming; i++) if (coming[i].x == p[0] && coming[i].z == p[2]) { denied++; return 0; }
    for (int i = 0; i < 40; i++) if (boom[i].used && down(boom[i].state[0]) == p[0] && down(boom[i].state[2]) == p[2] && boom[i].dies) { denied++; return 0; }
    coming[n_coming].at = clock_ + lag; coming[n_coming].x = p[0]; coming[n_coming].y = p[1]; coming[n_coming++].z = p[2]; places++; crystals--; return 1;
}
static uint8_t attack_(void *g, void *who, float *at) {
    (void)g; (void)at; Act *a = who; double how; if (!a->used || a->dies) { missed++; return 0; }
    if (!meets(a, server_view, &how) || how > 3.0) { missed++; return 0; }
    a->dies = clock_ + lag; pops++; return 1;
}
/* ---- the crosshair: the first thing the camera's ray meets, up to 5 blocks ---- */
static uint8_t level_[0x400], hit_[0x80]; static uint8_t *aimed_; static uint8_t *aimed_at(void *l) { (void)l; return aimed_; }
static void crosshair(void) {
    double p = me.turn[0] * 0.017453292, y = me.turn[1] * 0.017453292, d[3] = {-sin(y) * cos(p), -sin(p), cos(y) * cos(p)}, how, best = 5; int last[3] = {0}, kind = 3; aimed_ = 0;
    for (double t = 0; t < 5; t += 0.01) { int c[3]; for (int k = 0; k < 3; k++) c[k] = (int)floor(me.state[k] + d[k] * t); if (t > 0 && kind_at(c[0], c[1], c[2])) { best = t; kind = 0; hit_[0x1C] = (uint8_t)(last[1] > c[1] ? 1 : last[1] < c[1] ? 0 : last[2] > c[2] ? 3 : last[2] < c[2] ? 2 : last[0] > c[0] ? 5 : 4); for (int k = 0; k < 3; k++) *(int *)(hit_ + 0x20 + 4 * k) = c[k]; break; } for (int k = 0; k < 3; k++) last[k] = c[k]; }
    for (int i = -1; i < 40; i++) { Act *a = i < 0 ? &foe : &boom[i]; if (a->used && meets(a, me.turn, &how) && how < best) { best = how; kind = 1; aimed_ = a->raw; } }
    *(int *)(hit_ + 0x18) = kind;
}
static void aim(float x, float y, float z) { float dx = x - me.state[0], dy = y - me.state[1], dz = z - me.state[2]; me.turn[1] = (float)(atan2(dz, dx) * 57.29578) - 90; me.turn[0] = -(float)(atan2(dy, sqrt(dx * dx + dz * dz)) * 57.29578); }
static int keys_ = 1, right_, popups; static uint8_t can_keys(void) { return (uint8_t)keys_; } static uint8_t rights(void) { return (uint8_t)right_; }
static uint8_t valid(void *a, uint8_t mobs) { return !((Act *)a)->friendly && (mobs || a != &cow); }
static float *hp_of(void *a, uint64_t *id) { (void)id; static float at[64]; at[0x7C / 4] = ((Act *)a)->hp; return at; }
static void jump(uint8_t *at, void *to) { at[0] = 0x48; at[1] = 0xB8; *(void **)(at + 2) = to; at[10] = 0xFF; at[11] = 0xE0; }
static uint8_t mod[0x100], gm[16]; static void *gmvt[40]; static void *pvt[4]; static int pid(void *p) { (void)p; return 0x90; } static float walk_[2], went[2];
static void ticks(void (*module)(void *, void *), int n) {
    for (int i = 0; i < n; i++) {
        clock_++; *(int *)(me.raw + OFF_TICKS) = clock_;
        for (int k = 0; k < n_coming; k++) if (coming[k].at <= clock_) { for (int b = 0; b < 40; b++) if (!boom[b].used) { boom[b].dies = 0; body(&boom[b], (float)coming[k].x + 0.5f, (float)coming[k].y + 1, (float)coming[k].z + 0.5f, 2, 2, 0); enter(&boom[b], TYPE_CRYSTAL, 0); break; } coming[k--] = coming[--n_coming]; }
        for (int b = 0; b < 40; b++) if (boom[b].used && boom[b].dies && boom[b].dies <= clock_) leave(&boom[b]);
        crosshair(); if (module) module(mod, gm);
        static uint8_t packet[0x200]; *(void **)packet = pvt; F32(packet, 0x30) = me.turn[0]; F32(packet, 0x34) = me.turn[1]; F32(packet, 0x64) = walk_[0]; F32(packet, 0x68) = walk_[1]; if (module) boom_send(mod, packet);
        server_view[0] = F32(packet, 0x30); server_view[1] = F32(packet, 0x34); double y = server_view[1] * 0.017453292; went[0] = (float)(F32(packet, 0x64) * cos(y) - F32(packet, 0x68) * sin(y)); went[1] = (float)(F32(packet, 0x68) * cos(y) + F32(packet, 0x64) * sin(y));
    }
}
static void fresh(void) {
    boom_reset(0); for (int b = 0; b < 40; b++) if (boom[b].used) leave(&boom[b]); if (foe.used) leave(&foe); if (cow.used) leave(&cow);
    n_coming = sets = places = pops = missed = denied = swings = popups = 0; crystals = 64; me.hp = 20; armor_ = 20; lag = 2; keys_ = 1; right_ = 1; foe.friendly = 0; for (int i = 0; i < 9; i++) slot_(i, 0); slot_(0, "end_crystal"); slot_(1, "obsidian"); slot_(2, "diamond_sword"); *(int *)(supplies + 0x10) = 0;
    for (int i = 0; i < 0x100; i++) mod[i] = 0; body(&me, 0.5f, 64, 0.5f, 0.6f, 1.8f, 1.62f);
}
static void auto_(void) { fresh(); mod[AC_CLICK] = mod[AC_PLACE] = mod[AC_BREAK] = mod[AC_OBSIDIAN] = mod[AC_SAFE] = 1; put(0, 63, 3, K_OBS); aim(0.5f, 64, 3.5f); ticks(0, 1); }
static void aura(void) { fresh(); mod[CA_PLACE] = mod[CA_BREAK] = mod[CA_SWITCH] = 1; F32(mod, CA_MIN) = 6; F32(mod, CA_MAX_SELF) = 14; F32(mod, CA_DELAY) = 0; put(0, 63, 3, K_OBS); body(&foe, 0.5f, 64, 5.5f, 0.6f, 1.8f, 1.62f); enter(&foe, 319, 3); me.turn[0] = 0; me.turn[1] = 90; ticks(0, 1); }
static uint64_t fake_popup(void *a, void *b, void *c, void *d, uint8_t e) { (void)a; (void)b; (void)c; (void)d; (void)e; popups++; *(uint64_t *)b = *((uint64_t *)b + 1) = 0; return 0; }
static void *create(Shared *out, int id) { (void)id; out->ptr = out->ctrl = 0; picks++; return out; }
int main(void) {
    g_dll = VirtualAlloc(0, 0x600000, 0x3000, 0x40); g_exe = VirtualAlloc(0, 0x6000000, 0x3000, 0x40); *(void **)(g_dll + RVA_IAT_BADREAD) = (void *)IsBadReadPtr; *(uint32_t *)(g_exe + 0x3C) = 0x100; *(uint32_t *)(g_exe + 0x150) = 0x6000000;
    jump(g_dll + RVA_CAN_USE_KEYS, can_keys); jump(g_dll + RVA_IS_RIGHT_DOWN, rights); jump(g_dll + RVA_IS_VALID_TARGET, valid); jump(g_dll + RVA_GET_ATTRIBUTE, hp_of); jump(g_dll + RVA_AIMED_AT, aimed_at); jump(g_dll + RVA_ADD_POPUP, fake_popup); jump(g_exe + MC_CREATE_PACKET, create);
    const char *names[4] = {"minecraft:air", "minecraft:stone", "minecraft:obsidian", "minecraft:crying_obsidian"};
    for (int i = 0; i < 4; i++) { uint8_t *l = legs[i]; int k = 0; for (; names[i][k]; k++) l[0x200 + k] = (uint8_t)names[i][k]; *(void **)(l + 0x20) = l + 0x200; *(uint64_t *)(l + 0x30) = (uint64_t)k; *(uint64_t *)(l + 0x38) = 31; *(void **)(kinds[i] + 0x68) = l; }
    pool_init(&owners, 8, MC_ACTOR_OWNERS, 0); pool_init(&types, 4, MC_ACTOR_TYPES, 1); lpvt[VT_ARMOR / 8] = (void *)armor_of; lpvt[VT_SWING / 8] = (void *)swing_; body(&me, 0.5f, 64, 0.5f, 0.6f, 1.8f, 1.62f); enter(&me, 319, 3);
    static uint8_t ci[0x700], sender[16]; *(void **)(ci + OFF_CI_SENDER) = sender; *(void **)(g_dll + RVA_CLIENT_INSTANCE) = ci; *(void **)(g_dll + RVA_LOCAL_PLAYER) = &me; *(void **)gm = gmvt; *(void **)(gm + 8) = &me; gmvt[VT_ATTACK / 8] = (void *)attack_; gmvt[VT_BUILD / 8] = (void *)build_; pvt[1] = (void *)pid;
    *(void **)(me.raw + OFF_SUPPLIES) = supplies; *(void **)(supplies + 0xB8) = cont; cont[0] = (void *)contvt; contvt[0x38 / 8] = (void *)get_stack; *(void **)(me.raw + OFF_LEVEL) = level_; *(void **)(level_ + OFF_LEVEL_HIT) = hit_;
    static uint8_t data_[0x400]; *(void **)(g_dll + RVA_GAME_DATA) = data_;

    printf("AutoCrystal\n");
    auto_(); right_ = 0; ticks(popper_tick, 40); check("nothing until you hold the right button", !places && !pops); right_ = 1; ticks(popper_tick, 200);
    printf("       10 seconds at 100 ms: %d placed, %d popped, %d hits for nothing, %d refused\n", places, pops, missed, denied);
    check("holding it: one after the other, five a second", pops >= 45 && places - pops <= 1 && places >= pops); check("no hit is wasted, nothing is refused", !missed && !denied); check("your camera and your hand stay as they are", *(int *)(supplies + 0x10) == 0);
    auto_(); lag = 0; ticks(popper_tick, 200); int quick = pops; check("on a server without delay it is much faster", quick >= 60 && !missed); auto_(); lag = 6; ticks(popper_tick, 200); check("with 300 ms of delay it is slower, and still wastes nothing", pops >= 12 && !missed && !denied);
    auto_(); F32(mod, AC_DELAY) = 6; ticks(popper_tick, 200); check("Delay makes it slower", pops < 18 && pops > 5);
    auto_(); mod[AC_BREAK] = 0; ticks(popper_tick, 60); check("Break off: one crystal, left standing", places == 1 && !pops); auto_(); mod[AC_PLACE] = 0; ticks(popper_tick, 60); check("Place off: it places none", !places);
    auto_(); slot_(0, "diamond_sword"); ticks(popper_tick, 60); check("a sword in your hand: right click stays yours", !places && !swings); slot_(3, "end_crystal"); *(int *)(supplies + 0x10) = 0; ticks(popper_tick, 60); check("also with crystals elsewhere on the hotbar", !places);
    auto_(); sets = 0; ticks(popper_tick, 60); check("plain stone: it puts obsidian there, then goes on", kind_at(0, 64, 3) == K_OBS && sets == 1 && pops >= 5 && *(int *)(supplies + 0x10) == 0);
    auto_(); sets = 0; mod[AC_OBSIDIAN] = 0; ticks(popper_tick, 60); check("Obsidian off: stone does nothing", !sets && !places); auto_(); sets = 0; slot_(1, 0); ticks(popper_tick, 60); check("no obsidian on the hotbar: the same", !sets && !places);
    auto_(); sets = 0; put(0, 63, 3, K_CRY); slot_(1, "crying_obsidian"); ticks(popper_tick, 60); check("crying obsidian is something else", !places && sets == 1);
    auto_(); put(0, 65, 3, K_STONE); aim(0.5f, 64, 3.1f); ticks(popper_tick, 60); check("no room for a crystal: nothing", !places && !denied);
    auto_(); body(&foe, 0.5f, 64, 3.6f, 0.6f, 1.8f, 1.62f); enter(&foe, 319, 3); aim(0.5f, 64, 3.1f); ticks(popper_tick, 60); check("someone stands on it: nothing", !places);
    auto_(); armor_ = 0; ticks(popper_tick, 200); check("without armour that close it would kill you: it does not, and says so", !places && popups >= 1 && popups <= 2); mod[AC_SAFE] = 0; ticks(popper_tick, 60); check("NotDeadly off: your choice", places > 3); auto_(); me.hp = 3; ticks(popper_tick, 60); check("nor with little health left", !places);
    auto_(); keys_ = 0; ticks(popper_tick, 60); check("a menu is open: nothing", !places); auto_(); aim(0.5f, 70, 0.6f); ticks(popper_tick, 60); check("looking at the sky: nothing", !places);
    auto_(); mod[AC_CLICK] = 0; right_ = 0; ticks(popper_tick, 60); check("OnClick off: looking is enough", pops > 5);
    auto_(); put(2, 63, 2, K_OBS); int at = 0; for (int i = 0; i < 40; i++) { if (i % 2) aim(0.5f, 64, 3.5f); else aim(2.5f, 64, 2.5f); at = missed; ticks(popper_tick, 5); } check("jumping between two places wastes no hit", !missed && pops > 10); (void)at;
    auto_(); body(&boom[0], 0.5f, 64, 3.5f, 2, 2, 0); boom[0].dies = 0; enter(&boom[0], TYPE_CRYSTAL, 0); aim(0.5f, 63.8f, 3.0f); me.turn[1] = 0; ticks(popper_tick, 10); check("a crystal that was there before is popped too", pops >= 1);

    printf("CrystalAura\n");
    aura(); ticks(crystal_tick, 200); printf("       10 seconds at 100 ms: %d placed, %d popped, %d hits for nothing, %d refused\n", places, pops, missed, denied); check("it works while you look elsewhere", pops >= 20 && !missed && !denied && me.turn[1] == 90);
    aura(); walk_[0] = 0; walk_[1] = 1; float worst = 0; for (int i = 0; i < 60; i++) { ticks(crystal_tick, 1); float ex = went[0] + 1, ez = went[1]; ex = ex * ex + ez * ez; if (ex > worst) worst = ex; } walk_[1] = 0; check("you still walk the way you want", worst < 0.001f && pops > 3);
    aura(); leave(&foe); ticks(crystal_tick, 60); check("nobody there: nothing", !places); aura(); foe.friendly = 1; ticks(crystal_tick, 60); check("a friend: nothing", !places);
    aura(); leave(&foe); body(&cow, 0.5f, 64, 5.5f, 0.9f, 1.4f, 0); enter(&cow, 0x100B, 2); ticks(crystal_tick, 60); check("a mob: only with Mobs on", !places); mod[CA_MOBS] = 1; ticks(crystal_tick, 60); check("... then yes", pops > 3);
    aura(); me.hp = 5; ticks(crystal_tick, 60); check("never when it could kill you", !places); aura(); F32(mod, CA_MAX_SELF) = 1; ticks(crystal_tick, 60); check("SelfDamage counts", !places);
    aura(); *(int *)(supplies + 0x10) = 2; ticks(crystal_tick, 60); check("Switch: takes crystals from the hotbar and gives the sword back", pops > 3 && *(int *)(supplies + 0x10) == 2); aura(); mod[CA_SWITCH] = 0; *(int *)(supplies + 0x10) = 2; ticks(crystal_tick, 60); check("Switch off: only with them in your hand", !places);
    aura(); sets = 0; put(0, 63, 6, K_OBS); ticks(crystal_tick, 60); check("a place too far to hit it again: nothing", !places); aura(); sets = 0; put(0, 63, 3, K_CRY); ticks(crystal_tick, 60); check("crying obsidian: nothing", !places);
    aura(); for (int i = 0; i < 200; i++) { body(&foe, 0.5f + (float)sin(i * 0.05) * 1.5f, 64, 5.0f, 0.6f, 1.8f, 1.62f); body(&me, 0.5f + (float)sin(i * 0.1) * 0.8f, 64, 0.5f, 0.6f, 1.8f, 1.62f); ticks(crystal_tick, 1); } printf("       both moving: %d popped, %d hits for nothing\n", pops, missed); check("both of you moving: still no hit wasted", pops > 12 && missed <= pops / 10);
    *(void **)(g_dll + RVA_LOCAL_PLAYER) = 0; crystal_tick(mod, gm); popper_tick(mod, gm); check("outside a world: nothing", 1);
    printf(bad ? "FAILED\n" : "all right\n");
    return bad;
}
'''
with tempfile.TemporaryDirectory() as t:
    t = Path(t)
    shared = (ROOT / "yorune_shared_26_71.h").read_text(encoding="utf-8")
    for f in ROOT.glob("*.h"): (t / f.name).write_bytes(f.read_bytes())
    start = shared.index("static int blocks_open(uint8_t *lp, Blocks *b) {"); end = shared.index("\n}\n", start) + 3      # the way to the blocks is tested elsewhere
    (t / "yorune_shared_26_71.h").write_text(shared[:start] + "static uint8_t *get_block(void *, const int32_t *);\nstatic int blocks_open(uint8_t *lp, Blocks *b) { b->source = lp; b->get = get_block; return 1; }\n" + shared[end:], encoding="utf-8")
    (t / "yorune_bots_26_71.c").write_bytes((ROOT / "yorune_bots_26_71.c").read_bytes()); (t / "h.c").write_text(HARNESS, encoding="utf-8")
    subprocess.run(["gcc", "-O1", "-w", "-fno-strict-aliasing", "h.c", "-o", "h.exe"], cwd=t, check=True)
    r = subprocess.run([str(t / "h.exe")], capture_output=True, text=True, timeout=60)
    print(r.stdout, end="")
    if r.returncode: sys.exit(f"exit {r.returncode:#x}")
