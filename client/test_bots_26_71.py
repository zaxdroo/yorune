#!/usr/bin/env python3
"""XrayBot and BaseFinder: plays them in a small made-up world with walking, jumping, swimming, digging, lava and monsters.

It is the modules' own code; the game around it is a stand-in, so what the real game does can only be seen there.
Usage: py test_bots_26_71.py
"""
import re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
ROOT = Path(__file__).resolve().parent
HARNESS = r'''
#include <stdint.h>
#define OWN_BASES
static uint8_t *g_dll, *g_exe;
#define dll_base() g_dll
#define game_base() g_exe
#include "yorune_bots_26_71.c"
#ifdef XB_TORCH
#define GOT g_bot.got
#ifndef XB_BUILD                                              /* the bot before it could build */
#define XB_BUILD 0x81u
#define XB_SHELTER 0x82u
#endif
#ifndef XB_JUNK                                               /* the bot before it threw anything out */
#define XB_JUNK 0x83u
#define XB_KEEP 0x84u
#define MC_DROP_SLOT 0x357F860u
#endif
#else                                                          /* the bot before that */
#define XB_TORCH 0x73u
#define XB_MENUS 0x80u
#define GOT 0
#endif
static int64_t fake_ms = 1000; static int64_t f_clock(void) { return fake_ms; }
int printf(const char *, ...); int atoi(const char *); int strcmp(const char *, const char *); double sqrt(double); int snprintf(char *, unsigned long long, const char *, ...);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned long long, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall IsBadReadPtr(const void *, uint64_t);
#define SX 160
#define SY 128
static uint8_t w[SX][SY][SX];                                  /* x and z from -80, y from -64 */
enum { B_AIR, B_STONE, B_DIAMOND, B_LAVA, B_WATER, B_BEDROCK, B_GRAVEL, B_CHEST, B_BEACON, B_BELL, B_BED, B_GRASS, B_IRON, B_TORCH, B_OBSIDIAN, B_FARM, B_CUSTOM, B_COUNT };
static const char *names[B_COUNT] = {"air", "stone", "deepslate_diamond_ore", "lava", "water", "bedrock", "gravel", "chest", "beacon", "bell", "bed", "short_grass", "iron_ore", "torch", "obsidian", "farmland", "amethyst_block"};
static uint8_t blk[B_COUNT][0x100], leg[B_COUNT][0x300];
static int gets_; static uint8_t lvl[SX][SY][SX];              /* how far water has flowed: 0 = a source */
#define LV(x, y, z) lvl[(x) + 80][(y) + 64][(z) + 80]
 static int loaded = 1000;
static uint8_t at_(int x, int y, int z) { x += 80; y += 64; z += 80; if (y < 0) return B_BEDROCK; if (y >= SY || x < 0 || z < 0 || x >= SX || z >= SX) return B_AIR; return w[x][y][z]; }
static void set_(int x, int y, int z, uint8_t v) { x += 80; y += 64; z += 80; if (x >= 0 && y >= 0 && z >= 0 && x < SX && y < SY && z < SX) w[x][y][z] = v; }
static uint8_t *get_block(void *s, const int32_t *p) { (void)s; gets_++; if (p[0] > loaded) return blk[B_AIR]; return blk[at_(p[0], p[1], p[2])]; }
static uint32_t seed = 12345; static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
/* the player */
static uint8_t lp[0x1000], gm[0x200], ci[0x1000], gui[0x100], mg[0x1000], sup[0x200], reg[0x100], level[0x400], attr[0x90], mod[0x100], basem[0x100], xray[0x100], keys[0x100];
static float st[9], box[8], rot[2]; static void *lpvt[256], *gmvt[32], *bagvt[40], *srcvt[8]; static struct { void **vt; } bag = {bagvt}, src = {srcvt}, sender; static void *sendvt[8];
static uint8_t items[36][0x100], item[9][0x300]; static void *held[9]; static void *itemvt[64];
static float hp = 20; static int ground, wet, tick_, dead;
/* what may go wrong */
static int inv_kind[36], inv_have[36], use_inv, thrown_, thrown_good; static int cobs, placed, scatter, late = 2, still_, longest_, stood_; static int picked, dropped, bagged, torched, torches_ = 0, fallen, swallowed;
static int near_throw, drowned; static float armour = 1; static int boom, in_lava, too_far, bad_dig, near_lava, walls, blocked, digs, broke, stops, hits, popups, swings, protect_, slots, full_, packets; static char last_popup[200];
static int solid(int x, int y, int z) { uint8_t b = at_(x, y, z); return !(b == B_AIR || b == B_LAVA || b == B_WATER || b == B_GRASS || b == B_TORCH); }
static int fl(float v);
static int eyes_wet(void) { return at_(fl(st[0]), fl(st[1]), fl(st[2])) == B_WATER; }
static int fl(float v) { int i = (int)v; return v < i ? i - 1 : i; }
static int clash(float x, float y, float z) { for (int i = fl(x - .3f); i <= fl(x + .2999f); i++) for (int j = fl(y); j <= fl(y + 1.7999f); j++) for (int k = fl(z - .3f); k <= fl(z + .2999f); k++) if (solid(i, j, k)) return 1; return 0; }
/* monsters */
typedef struct { uint8_t a[0x700]; float b[8], s[9]; int type; float hp; int cool, fuse, shots; uint8_t at[0x90]; } Mob; static Mob mobs[12]; static int nmobs;
/* the registry: five lists */
#define POOLS 7
static uint8_t store[POOLS][0x100], nodes[POOLS * 32], ownd[128 * 8], typd[128 * 4], srcd[16 * 16], bodyd[64], headd[64]; static int64_t bucket[1]; static uint32_t page[POOLS][2048], ids[POOLS][128]; static void *pages[POOLS][1], *data[POOLS][1];
static void put(int p, uint32_t id, int yes) { uint32_t *n = ids[p]; int c = (int)(*(uint32_t **)(store[p] + 0x28) - n), at = -1; for (int i = 0; i < c; i++) if (n[i] == id) at = i; if (yes && at < 0) { n[c] = id; page[p][id] = c; c++; } if (!yes && at >= 0) { n[at] = n[--c]; page[p][n[at]] = at; page[p][id] = 0xFFFFFFFF; } *(uint32_t **)(store[p] + 0x28) = n + c; }
static void *lp_get(void *c) { (void)c; return lp; }
static uint8_t canuse = 1; static uint8_t f_can(void) { return canuse; }
static uint8_t f_no(void) { return 0; }
static float dry_speed(void *b); static int eyes_wet(void); static float f_speed(void *p, void *b) { (void)p; return dry_speed(b) / (ground ? 1 : 5) / (eyes_wet() ? 5 : 1); }
static float dry_speed(void *b) { int slot = *(int *)(sup + 0x10), k = (int)(((uint8_t *)b - blk[0]) / 0x100); if (k == B_BEDROCK || k == B_WATER) return 0; if (k == B_GRASS || k == B_TORCH) return 1;
    if (k == B_GRAVEL) return slot == 2 ? 0.2f : 0.05f; if (k == B_OBSIDIAN) return slot == 1 ? 0.0053f : 0.0002f; return slot == 1 ? (k == B_STONE ? 0.15f : 0.08f) : 0.006f; }
static uint8_t *f_attr(uint8_t *a, int id) { (void)id; if (a == lp) { *(float *)(attr + 0x7C) = hp; return attr; } for (int i = 0; i < nmobs; i++) if (mobs[i].a == a) { *(float *)(mobs[i].at + 0x7C) = mobs[i].hp; return mobs[i].at; } return 0; }
static void f_popup(void *d, void *o, Str *a, Str *b, uint8_t c) { (void)d; (void)o; (void)a; (void)c; popups++; const char *s = b->cap >= 16 ? b->u.ptr : b->u.buf; snprintf(last_popup, 200, "%s", s); }
static void f_packet(void *sh, int id) { (void)id; static uint8_t pk[0x100]; *(void **)sh = pk; }
static void f_send(void *s, uint8_t *p) { (void)s; packets++; *(int *)(sup + 0x10) = *(int *)(p + 0x30); }
static uint8_t *bag_get(void *b, int i) { (void)b; if (i < 0 || i > 35) return 0; if (use_inv && (i > 5 || i == 4)) { *(void **)(items[i] + 8) = &held[inv_kind[i] ? inv_kind[i] : 4]; items[i][0x22] = inv_have[i]; } else if (i > 8) items[i][0x22] = bagged > 64 * (i - 9) ? (bagged - 64 * (i - 9) > 64 ? 64 : bagged - 64 * (i - 9)) : 0; return items[i]; }
static int bag_empty(void *b) { (void)b; if (use_inv) { for (int i = 0; i < 36; i++) if ((i > 5 || i == 4) && !inv_have[i]) return i; return -1; } return full_ ? -1 : 12; }
/* room for one more of a kind: 1 and it is in */
static int take_(int kind) { if (!use_inv) return !full_; if (kind == 5 && cobs && cobs < 64) { cobs++; items[5][0x22] = cobs; return 1; } for (int k = 0; k < 2; k++) for (int i = 0; i < 36; i++) if ((i > 5 || i == 4) && (k ? !inv_have[i] : inv_have[i] && inv_kind[i] == kind && inv_have[i] < 64)) { inv_kind[i] = kind; inv_have[i]++; return 1; } return 0; }
static int f_damage(uint8_t *it) { int i = (int)((it - item[0]) / 0x300); return i == 0 ? 7 : i == 1 ? 5 : 0; }
static int dx_, dy_, dz_; static float prog; static int digging;
static void check_dig(const int32_t *p) { float ex = st[0] - p[0] - .5f, ey = st[1] - p[1] - .5f, ez = st[2] - p[2] - .5f; if (ex * ex + ey * ey + ez * ez > 30) too_far++;
    int k = at_(p[0], p[1], p[2]); if (k == B_BEDROCK || k == B_CHEST || k == B_BEACON || k == B_AIR) bad_dig++;
    static const int d[6][3] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}; for (int i = 0; i < 6; i++) if (at_(p[0] + d[i][0], p[1] + d[i][1], p[2] + d[i][2]) == B_LAVA) near_lava++;
    float yaw = g_look.yaw * 0.0174533f, pit = g_look.pitch * 0.0174533f, vx = -sine(yaw) * sine(pit + 1.5707963f), vy = -sine(pit), vz = sine(yaw + 1.5707963f) * sine(pit + 1.5707963f), n = root(ex * ex + ey * ey + ez * ez); if (-(ex * vx + ey * vy + ez * vz) / n < 0.8f) bad_dig++; }
typedef struct { uint8_t a[0x700]; float b[8], s[9]; int on, kind, age; } Item; static Item things[48];
typedef struct { int on, x, z, wait; float y, v; } Fall; static Fall falls[64];
static void put(int, uint32_t, int); static void lists(void);
static void drop(int x, int y, int z, int kind) { for (int i = 0; i < (kind == B_DIAMOND || kind == B_CUSTOM ? 48 : 26); i++) if (!things[i].on && things[i].age >= 0) { Item *t = &things[i]; if (kind == B_DIAMOND) dropped++; t->on = 1; t->kind = kind; t->age = 0; *(int *)(t->a + 0x240) = 0x400; if (!scatter) { *(void **)(t->a + 0x3E8 + 8) = &held[kind == B_DIAMOND ? 4 : kind == B_CUSTOM ? 6 : 5]; t->a[0x3E8 + 0x22] = 1; } t->s[0] = x + .5f + (float)(rnd() % 40) / 100 - .2f; t->s[1] = y + .4f; t->s[2] = z + .5f + (float)(rnd() % 40) / 100 - .2f; t->s[4] = 0; *(void **)(t->a + OFF_BOX) = t->b; *(void **)(t->a + OFF_STATE) = t->s; *(void **)(t->a + OFF_REGISTRY) = reg; *(uint32_t *)(t->a + OFF_ENTITY) = 40 + i; for (int k = 0; k < 6; k++) t->b[k] = t->s[k % 3] + (k > 2 ? .125f : -.125f); return; } }
static void break_(int x, int y, int z) { int k = at_(x, y, z); digs++; broke++; if (protect_ == 1) return; if (k == B_TORCH) torches_++; set_(x, y, z, B_AIR); if (k == B_DIAMOND || k == B_STONE || k == B_CUSTOM) drop(x, y, z, k); }
/* what the world does by itself each tick */
static void world_(void) {
    int px = fl(st[0]), py = fl(st[1]), pz = fl(st[2]);
    for (int x = px - 8; x <= px + 8; x++) for (int z = pz - 8; z <= pz + 8; z++) for (int y = py - 6; y <= py + 10; y++) if (at_(x, y, z) == B_GRAVEL && (at_(x, y - 1, z) == B_AIR || at_(x, y - 1, z) == B_WATER || at_(x, y - 1, z) == B_TORCH)) for (int i = 0; i < 64; i++) if (!falls[i].on) { falls[i] = (Fall){1, x, z, 2, (float)y, 0}; set_(x, y, z, B_AIR); break; }
    for (int i = 0; i < 64; i++) { Fall *f = &falls[i]; if (!f->on) continue; if (f->wait-- > 0) continue; f->v = (f->v + .04f) * .98f; float ny = f->y - f->v; int c = fl(ny), k = at_(f->x, c, f->z);
        if (k == B_TORCH) { f->on = 0; fallen++; drop(f->x, c + 1, f->z, B_GRAVEL); } else if (solid(f->x, c, f->z)) { f->on = 0; int y = c + 1; while (at_(f->x, y, f->z) == B_GRAVEL) y++; set_(f->x, y, f->z, B_GRAVEL); } else f->y = ny; }
    if (solid(px, py, pz)) { swallowed++; if (tick_ % 10 == 0) hp -= 1; }
    for (int i = 0; i < 48; i++) { Item *t = &things[i]; if (t->age < 0) { if (++t->age == 0) t->on = 0; continue; } if (!t->on) continue; t->age++; if (t->age <= 12 && scatter && t->age > 1) { float vx = (i & 1 ? .16f : -.16f), vz = (i & 2 ? .13f : -.13f); if (!solid(fl(t->s[0] + vx), fl(t->s[1]), fl(t->s[2]))) t->s[0] += vx; if (!solid(fl(t->s[0]), fl(t->s[1]), fl(t->s[2] + vz))) t->s[2] += vz; } if (t->age == late) { put(0, 40 + i, 1); put(1, 40 + i, 1); lists(); }
        int in = at_(fl(t->s[0]), fl(t->s[1]), fl(t->s[2])); t->s[4] = in == B_WATER ? (t->s[4] + .03f > .04f ? .04f : t->s[4] + .03f) : (t->s[4] - .04f) * .98f; float ny = t->s[1] + t->s[4]; if (solid(fl(t->s[0]), fl(ny), fl(t->s[2]))) { t->s[4] = 0; ny = t->s[4] > 0 ? t->s[1] : (float)fl(ny) + 1.001f; if (solid(fl(t->s[0]), fl(ny), fl(t->s[2]))) ny = t->s[1]; } t->s[1] = ny;
        for (int k = 0; k < 6; k++) t->b[k] = t->s[k % 3] + (k > 2 ? .125f : -.125f); if (in == B_LAVA) { put(0, 40 + i, 0); put(1, 40 + i, 0); t->on = 0; t->age = -5; lists(); continue; }
        if (t->age > 12 && t->b[0] < box[3] + 1 && t->b[3] > box[0] - 1 && t->b[1] < box[4] + .5f && t->b[4] > box[1] - .5f && t->b[2] < box[5] + 1 && t->b[5] > box[2] - 1) { if (!take_(t->kind == B_DIAMOND ? 4 : t->kind == B_CUSTOM ? 6 : 5)) continue; if (t->kind == B_DIAMOND) { picked++; bagged++; } put(0, 40 + i, 0); put(1, 40 + i, 0); t->on = 0; t->age = -5; lists(); } }
    if (tick_ % 5 == 0) for (int x = px - 9; x <= px + 9; x++) for (int z = pz - 9; z <= pz + 9; z++) for (int y = py - 6; y <= py + 6; y++) { if (at_(x, y, z) != B_AIR || x < -78 || z < -78 || x > 78 || z > 78 || y < -62 || y > 60) continue; int l = 9; if (at_(x, y + 1, z) == B_WATER) l = 1; static const int d[4][2] = {{1,0},{-1,0},{0,1},{0,-1}}; for (int i = 0; i < 4 && l > 1; i++) { int a = x + d[i][0], b = z + d[i][1]; if (at_(a, y, b) == B_WATER && (LV(a, y, b) == 0 || solid(a, y - 1, b)) && LV(a, y, b) + 1 < l) l = LV(a, y, b) + 1; } if (l <= 7) { set_(x, y, z, B_WATER); LV(x, y, z) = l; } }
}
static uint8_t f_drop(uint8_t *bag, int slot, int only, int all, int box_, int scatter_) { (void)scatter_; if (bag != sup || only || !all || box_ || slot < 0 || slot > 35) { bad_dig++; return 0; } int kind = slot == 5 ? 5 : inv_kind[slot], have = slot == 5 ? cobs : slot < 4 ? 1 : inv_have[slot]; if (!have) return 0;
    if (kind == 4 || kind == 6 || slot < 4) { thrown_good++; bad_dig++; } thrown_++; if (slot == 5) { cobs = 0; items[5][0x22] = 0; } else inv_have[slot] = 0;
    float yaw = g_look.yaw * .0174533f, x = st[0], z = st[2]; int far = 0; for (; far < 30; far++) { float nx = x - sine(yaw) * .1f, nz = z + sine(yaw + 1.5707963f) * .1f; if (solid(fl(nx), fl(st[1]), fl(nz))) break; x = nx; z = nz; } if (far < 11) near_throw++;
    drop(fl(x), fl(st[1] - .6f), fl(z), B_GRAVEL); for (int i = 0; i < 48; i++) if (things[i].on && things[i].age == 0) things[i].age = -0; return 1; }
static uint64_t g_build(void *g, const int32_t *p, uint8_t face, uint32_t h, uint8_t s) { (void)g; (void)h; (void)s; static const int d[6][3] = {{0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}}; int slot = *(int *)(sup + 0x10); int more = use_inv && (slot == 4 || slot > 5) && slot < 9 && inv_kind[slot] == 5 && inv_have[slot]; if (face > 5 || (slot != 3 && slot != 5 && !more)) { bad_dig++; return 0; } int x = p[0] + d[face][0], y = p[1] + d[face][1], z = p[2] + d[face][2], k = at_(x, y, z), under = at_(p[0], p[1], p[2]);
    if (under == B_CHEST || under == B_BEACON) { bad_dig++; return 0; } if (!solid(p[0], p[1], p[2]) || !(k == B_AIR || k == B_WATER || k == B_LAVA)) return 0; float ex = st[0] - x - .5f, ey = st[1] - y - .5f, ez = st[2] - z - .5f; if (ex * ex + ey * ey + ez * ez > 30) { too_far++; return 0; }
    if (slot == 3) { if (torches_ < 1 || face != 1 || k != B_AIR) return 0; set_(x, y, z, B_TORCH); torches_--; torched++; items[3][0x22] = torches_; return 1; }
    if ((cobs < 1 && !more) || (box[0] < x + 1 && box[3] > x && box[1] < y + 1 && box[4] > y && box[2] < z + 1 && box[5] > z)) return 0; set_(x, y, z, B_STONE); if (more) inv_have[slot]--; else cobs--; placed++; items[5][0x22] = cobs; return 1; }
static uint8_t g_start(void *g, const int32_t *p, uint8_t face, uint8_t *done) { (void)g; if (face > 5) bad_dig++; check_dig(p); dx_ = p[0]; dy_ = p[1]; dz_ = p[2]; prog = 0; digging = 1; if (f_speed(0, blk[at_(dx_, dy_, dz_)]) >= 1) { *done = 1; break_(dx_, dy_, dz_); digging = 0; } return 1; }
static uint8_t g_go(void *g, const int32_t *p, uint8_t face, const float *me, uint8_t *done) { (void)g; (void)face; if (me != st || !digging || p[0] != dx_ || p[1] != dy_ || p[2] != dz_ || !lp[0xB62]) { bad_dig++; return 0; } check_dig(p); prog += f_speed(0, blk[at_(dx_, dy_, dz_)]); *(float *)(gm + 0x24) = prog; if (prog >= 1) { *done = 1; prog = 0; *(float *)(gm + 0x24) = 0; digging = 0; break_(dx_, dy_, dz_); } return 1; }
static void g_stop(void *g, const int32_t *p) { (void)g; (void)p; stops++; digging = 0; prog = 0; *(float *)(gm + 0x24) = 0; }
static uint8_t g_attack(void *g, uint8_t *who, float *at) { (void)g; (void)at; for (int i = 0; i < nmobs; i++) if (mobs[i].a == who) { hits++; mobs[i].hp -= *(int *)(sup + 0x10) == 0 ? 8 : 2; *(int *)(who + OFF_HURT) = 10; float dx = mobs[i].s[0] - st[0], dz = mobs[i].s[2] - st[2], n = root(dx * dx + dz * dz) + 0.01f; mobs[i].s[0] += dx / n * 1.2f; mobs[i].s[2] += dz / n * 1.2f; } return 1; }
static void v_swing(void *a, uint8_t b, int c) { (void)a; (void)c; if (b != 4) bad_dig++; swings++; }
/* drawing */
static int boxes, fills, lines, texts, badtext, open_; static char hud[2][200]; static int hudn;
static void d_box(const float *a, const float *b, float k, uint8_t t) { boxes++; if (k != 1 || !t || !(b[0] > a[0])) badtext++; }
static void d_fill(const float *a, const float *b, float k, uint8_t t, uint8_t o) { (void)o; fills++; if (k != 1 || !t || !(b[0] > a[0])) badtext++; }
static void d_line(const float *a, const float *b, uint8_t t) { (void)a; (void)b; lines++; if (!t) badtext++; }
static float letters(const Str *s, float sz) { return (float)s->size * 5.2f * sz; }
static float t_w(const Str *s, float sz, int f) { (void)f; return letters(s, sz); } static float t_h(float sz, int f) { (void)f; return 9 * sz; }
static void t_draw(const float *p, const Str *s, const float *c, float sz, float a, int f, uint8_t sh) { (void)c; (void)a; (void)f; (void)sh; texts++; if (p[0] < 0 || p[1] < 0 || p[0] + letters(s, sz) > 640 || p[1] + 9 * sz > 360 || s->size > 90) badtext++; if (hudn < 2) snprintf(hud[hudn++], 200, "%s", s->cap >= 16 ? s->u.ptr : s->u.buf); }
static void *t_any(void) { return gui; }
static int settings, longs; static void r_set(void *m, Str *a, Str *b) { (void)m; settings++; if (a->size > 15 || b->size > 15) longs++; }
static void *f_new(uint64_t n) { return VirtualAlloc(0, n + 64, 0x3000, 4); }
static void stub(uint8_t *at, void *to) { at[0] = 0x48; at[1] = 0xB8; *(void **)(at + 2) = to; at[10] = 0xFF; at[11] = 0xE0; }
static void game(uint32_t rva, void *to) { VirtualAlloc(g_exe + (rva & ~0xFFFu), 0x2000, 0x1000, 0x40); stub(g_exe + rva, to); }
static void body(void) { box[0] = st[0] - .3f; box[3] = st[0] + .3f; box[1] = st[1] - 1.62f; box[4] = box[1] + 1.8f; box[2] = st[2] - .3f; box[5] = st[2] + .3f; }
static void place(float x, float y, float z) { st[0] = x; st[1] = y + 1.62f; st[2] = z; st[6] = st[7] = st[8] = 0; body(); }
static int spin = 1; static uint8_t you[4]; static float walked;
/* The game asks this object every tick whether the player may move; in a menu it says no and all keys are wiped. The server works out the
 * same movement from the same keys: whoever is pushed without them is put back to where the server has him. */
static int pulled, noframes, stutter, asked; static float sync_[3], was_[2], owe_;
static uint8_t gate_ask(void *o) { (void)o; asked++; return canuse; } static uint8_t gate_two(void *o) { (void)o; return 0; }
static void *gatevt[41] = {0, 0, gate_ask, gate_two}, *gate[2] = {gatevt + 1}, *holder[1] = {gate}; static uint8_t ctx_[0x90];
static void ctx_make(void) { for (int i = 0; i < 3; i++) { *(uint32_t *)(ctx_ + 0x30 * i + 0x28) = i == 1 ? 0xA8A30F19u : 0x1234u + i; ctx_[0x30 * i + 0x2C] = 1; *(void **)(ctx_ + 0x30 * i + 0x10) = i == 1 ? (void *)holder : (void *)gatevt; } *(void **)(reg + 0x20) = ctx_; *(void **)(reg + 0x28) = ctx_ + sizeof ctx_; }
static void server_(void) { float x = st[6] - was_[0], z = st[8] - was_[1]; owe_ += (size_of(x) + size_of(z)) * 2; if (owe_ == 0) { sync_[0] = st[0]; sync_[1] = st[1]; sync_[2] = st[2]; } else if (owe_ > .4f) { st[0] = sync_[0]; st[1] = sync_[1]; st[2] = sync_[2]; st[6] = st[7] = st[8] = 0; owe_ = 0; pulled++; body(); } }
static void lists(void) { for (int i = 0; i < 48; i++) if (things[i].on && things[i].age >= late) { *(void **)(ownd + 8 * page[0][40 + i]) = things[i].a; *(int *)(typd + 4 * page[1][40 + i]) = 64; } for (int i = 0; i < nmobs; i++) if (mobs[i].hp > 0) { *(void **)(ownd + 8 * page[0][20 + i]) = mobs[i].a; *(int *)(typd + 4 * page[1][20 + i]) = mobs[i].type; } }
static void step_(void) {                                       /* one tick of the game: keys, moving, then the modules */
    tick_++; *(int *)(lp + OFF_TICKS) = tick_;
    if (spin) { rot[1] += (float)((int)(rnd() % 41) - 20); if (rot[1] > 180) rot[1] -= 360; if (rot[1] < -180) rot[1] += 360; rot[0] = (float)((int)(rnd() % 100) - 50); }
    float yaw0 = rot[1], pit0 = rot[0];
    server_();
    int picture = !noframes && (!stutter || tick_ % stutter == 0);
    if (picture) for (int i = 0; i < 0x64; i++) keys[i] = 0;
    g_dll[RVA_KEYS_DOWN + 'W'] = you[0]; if (you[0] && canuse) { keys[0x11] |= 0x20; *(float *)(keys + 0x28) = 1; }
    if (picture) bot_move(mod, keys);
    if (!((uint8_t (*)(void *))(*(void ***)gate)[1])(gate)) for (int i = 0; i < 0x64; i++) keys[i] = 0;
    float l = *(float *)(keys + 0x24), f = *(float *)(keys + 0x28), y = rot[1] * 0.01745329f, s = sine(y), c = sine(y + 1.57079633f), wx = c * l - s * f, wz = s * l + c * f; int jump = keys[0x10] >> 7;
    if (l * l + f * f > 1.05f) bad_dig++;
    float feet = box[1]; wet = at_(fl(st[0]), fl(feet + .4f), fl(st[2])) == B_WATER;
    float drag = wet ? .8f : ground ? .546f : .91f; st[6] += wx * (wet ? .02f : ground ? .1f : .02f); st[8] += wz * (wet ? .02f : ground ? .1f : .02f); if (wet) st[7] = st[7] + (jump ? .04f : 0); else if (jump && ground) st[7] = .42f;
    if (clash(st[0], feet + .01f, st[2])) { float mx = fl(st[0]) + .5f - st[0], mz = fl(st[2]) + .5f - st[2]; st[0] += mx > .05f ? .05f : mx < -.05f ? -.05f : mx; st[2] += mz > .05f ? .05f : mz < -.05f ? -.05f : mz; }      /* something landed in it: the game pushes it out */
    float nx = st[0] + st[6], ny = feet + st[7], nz = st[2] + st[8]; blocked = 0;
    if (clash(st[0], ny, st[2])) { ground = st[7] < 0; if (ground) { ny = (float)fl(feet + 0.001f); if (clash(st[0], ny, st[2])) ny = feet; } else ny = feet; st[7] = 0; } else ground = 0;
    if (clash(nx, ny, st[2])) { nx = st[0]; if (size_of(wx) > .5f) blocked = 1; st[6] = 0; } if (clash(nx, ny, nz)) { nz = st[2]; if (size_of(wz) > .5f) blocked = 1; st[8] = 0; }
    st[6] *= drag; st[8] *= drag; st[7] = wet ? st[7] * .8f - .005f : (st[7] - .08f) * .98f; if (ground && st[7] < 0) st[7] = wet ? -.005f : -.0784f;
    if (wet && (blocked) && jump) st[7] = .3f;                  /* climbing out of water */
    walls += blocked; walked += size_of(nx - st[0]) + size_of(nz - st[2]); st[0] = nx; st[1] = ny + 1.62f; st[2] = nz; body();
    if (!ground && clash(st[0], ny - .01f, st[2])) ground = 1;
    put(3, 5, ground); put(4, 5, at_(fl(st[0]), fl(ny + .4f), fl(st[2])) == B_WATER);
    if (at_(fl(st[0]), fl(ny + .1f), fl(st[2])) == B_LAVA) { in_lava++; hp -= 2; }
    for (int i = 0; i < nmobs; i++) { Mob *m = &mobs[i]; if (m->hp <= 0) { put(0, 20 + i, 0); put(1, 20 + i, 0); lists(); continue; } int *hu = (int *)(m->a + OFF_HURT); if (*hu > 0) --*hu; float dx = st[0] - m->s[0], dz = st[2] - m->s[2], dy = box[1] - (m->s[1] - 1.62f), n = root(dx * dx + dz * dz);
        if (n > (m->type == 0x110B22 ? 9.f : .9f) && m->type != 0x1310) { float tx = m->s[0] + dx / n * .12f, tz = m->s[2] + dz / n * .12f; if (!clash(tx, m->s[1] - 1.62f, m->s[2])) m->s[0] = tx; if (!clash(m->s[0], m->s[1] - 1.62f, tz)) m->s[2] = tz; }
        if (!clash(m->s[0], m->s[1] - 1.62f - .2f, m->s[2])) m->s[1] -= .2f; if (m->cool) m->cool--; float harm = 0; if (m->type == 0xB21) { if (n < 3 && g_brain && sees(lp, m->b)) m->fuse++; else if (m->fuse) m->fuse--; if (m->fuse > 30) { harm = 25; m->hp = 0; boom++; } } else if (m->type == 0x110B22) { if (!m->cool && n < 14 && g_brain && sees(lp, m->b)) { harm = 3; m->cool = 40; } } else if (m->type != 0x1310 && !m->cool && n < 1.5f && size_of(dy) < 1.5f) { harm = 3; m->cool = 20; } int *mine = (int *)(lp + OFF_HURT); if (harm && !*mine) { if (m->type == 0x110B22 && (m->shots++ & 1)) harm = 0; else { hp -= harm * armour; *mine = 10; } }
        m->b[0] = m->s[0] - .3f; m->b[3] = m->s[0] + .3f; m->b[1] = m->s[1] - 1.62f; m->b[4] = m->b[1] + 1.8f; m->b[2] = m->s[2] - .3f; m->b[5] = m->s[2] + .3f; }
    { static int air; air = eyes_wet() ? air + 1 : 0; if (air > 300 && air % 20 == 0) { hp -= 2; drowned++; } } if (hp <= 0) dead = 1; if (*(int *)(lp + OFF_HURT) > 0) --*(int *)(lp + OFF_HURT); if (tick_ % 80 == 0 && hp < 20) hp++;
    /* the game's own input code: no mouse button is held, so it lets go of what is being dug */
    if (lp[0xB62]) { lp[0xB62] = 0; g_stop(gm, 0); }
    world_(); fake_ms += 50; was_[0] = st[6]; was_[1] = st[8];
    bot_tick(mod, gm);
    if (!digging && g_walk.x == 0 && g_walk.z == 0 && !g_walk.jump && !(wet)) { if (++still_ > longest_) longest_ = still_; if (still_ == 10) stood_ += 10; else if (still_ > 10) stood_++; } else still_ = 0;
    if (rot[1] != yaw0 || rot[0] != pit0) bad_dig++;             /* the camera is yours */
}
static void mob(float x, float y, float z, int type, float life) { Mob *m = &mobs[nmobs]; m->type = type; m->hp = life; m->s[0] = x; m->s[1] = y + 1.62f; m->s[2] = z; *(void **)(m->a + OFF_BOX) = m->b; *(void **)(m->a + OFF_STATE) = m->s; *(void **)(m->a + OFF_REGISTRY) = reg; *(uint32_t *)(m->a + OFF_ENTITY) = 20 + nmobs; m->b[0] = x - .3f; m->b[3] = x + .3f; m->b[1] = y; m->b[4] = y + 1.8f; m->b[2] = z - .3f; m->b[5] = z + .3f;
    put(0, 20 + nmobs, 1); put(1, 20 + nmobs, 1); nmobs++; lists(); }
static void fill(int x0, int y0, int z0, int x1, int y1, int z1, uint8_t v) { for (int x = x0; x <= x1; x++) for (int y = y0; y <= y1; y++) for (int z = z0; z <= z1; z++) set_(x, y, z, v); }
static int count(uint8_t v) { int n = 0; for (int x = 0; x < SX; x++) for (int y = 0; y < SY; y++) for (int z = 0; z < SX; z++) n += w[x][y][z] == v; return n; }
/* diamonds that are left although nothing dangerous touches them */
static int easy(void) { int n = 0; for (int x = -79; x < 79; x++) for (int y = -62; y < 60; y++) for (int z = -79; z < 79; z++) if (at_(x, y, z) == B_DIAMOND) n += at_(x + 1, y, z) != B_LAVA && at_(x - 1, y, z) != B_LAVA && at_(x, y + 1, z) != B_LAVA && at_(x, y - 1, z) != B_LAVA && at_(x, y, z + 1) != B_LAVA && at_(x, y, z - 1) != B_LAVA; return n; }
static void report(const char *what) { printf("%s ticks=%d mined=%d left=%d picked=%d dropped=%d got=%d torched=%d fallen=%d swallowed=%d placed=%d hp=%.0f lava=%d far=%d bad=%d nearlava=%d walls=%d digs=%d hits=%d dead=%d popups=%d walked=%.0f pos=%d,%d,%d status=%s gets=%d pulled=%d\n", what, tick_, g_bot.mined, count(B_DIAMOND), picked, dropped, GOT, torched, fallen, swallowed, placed, hp, in_lava, too_far, bad_dig, near_lava, walls, digs, hits, dead, popups, walked, g_bot.me.x, g_bot.me.y, g_bot.me.z, g_bot.status, gets_ / (tick_ ? tick_ : 1), pulled); }
static void set(uint32_t off, int v) { mod[off] = (uint8_t)v; }
int main(int argc, char **argv) {
    const char *t = argv[1]; seed = argc > 2 ? 777u * (uint32_t)atoi(argv[2]) + 1 : 1;
    g_dll = VirtualAlloc(0, 0x600000, 0x3000, 0x40); g_exe = VirtualAlloc(0, 0x10000000, 0x2000, 0x40); VirtualAlloc(g_exe, 0x1000, 0x1000, 4); *(uint32_t *)(g_exe + 0x3C) = 0x80; *(uint32_t *)(g_exe + 0xD0) = 0x10000000;
    game(0x500000, get_block); srcvt[2] = g_exe + 0x500000;
    *(void **)(g_dll + RVA_IAT_BADREAD) = (void *)IsBadReadPtr;
    for (int i = 0; i < B_COUNT; i++) { static char full[B_COUNT][40]; snprintf(full[i], 40, "minecraft:%s", names[i]); make_str((Str *)(leg[i] + 0xA8), full[i]); *(void **)(blk[i] + 0x68) = leg[i]; }
    stub(g_dll + RVA_CAN_USE_KEYS, f_can); stub(g_dll + RVA_IS_LEFT_DOWN, f_no); stub(g_dll + RVA_CLOCK_NOW_MS, f_clock); stub(g_dll + RVA_GET_ATTRIBUTE, f_attr); stub(g_dll + RVA_ADD_POPUP, f_popup); stub(g_dll + RVA_OPERATOR_NEW, f_new); stub(g_dll + RVA_REGISTER_EXTRAS, f_no); stub(g_dll + RVA_IMODULE_CTOR, f_no);
    stub(g_dll + RVA_REG_BOOL, r_set); stub(g_dll + RVA_REG_FLOAT, r_set); stub(g_dll + RVA_RBTREE_INSERT, f_no); stub(g_dll + RVA_MAP2_INSERT, f_no);
    stub(g_dll + RVA_BOX_LINES, d_box); stub(g_dll + RVA_BOX_FILLED, d_fill); stub(g_dll + RVA_LINE, d_line); stub(g_dll + RVA_DRAW_SET_COLOR, f_no); stub(g_dll + RVA_GET_TESSELLATOR, t_any); stub(g_dll + RVA_GET_SCREEN_CTX, t_any); stub(g_dll + RVA_GET_UI_MATERIAL, t_any);
    stub(g_dll + RVA_TESS_BEGIN, f_no); stub(g_dll + RVA_TESS_COLOR, f_no); stub(g_dll + RVA_TESS_VERTEX, f_no); stub(g_dll + RVA_RENDER_MESH, f_no); stub(g_dll + RVA_DRAW_TEXT, t_draw); stub(g_dll + RVA_TEXT_WIDTH, t_w); stub(g_dll + RVA_TEXT_HEIGHT, t_h); stub(g_dll + RVA_DRAW_FLUSH, f_no);
    game(MC_BREAK_SPEED, f_speed); game(MC_CREATE_PACKET, f_packet); game(MC_DROP_SLOT, f_drop); set(XB_JUNK, 1); *(float *)(mod + XB_KEEP) = 64;
    *(void **)(g_dll + RVA_LOCAL_PLAYER) = lp; *(void **)(g_dll + RVA_CLIENT_INSTANCE) = ci; *(void **)(ci + OFF_CI_GUI) = gui; *(float *)(gui + 0x50) = 640; *(float *)(gui + 0x54) = 360; sender.vt = sendvt; sendvt[4] = f_send; *(void **)(ci + OFF_CI_SENDER) = &sender;
    *(void **)lp = lpvt; lpvt[VT_SWING / 8] = v_swing; *(void **)(lp + OFF_STATE) = st; *(void **)(lp + OFF_BOX) = box; *(void **)(lp + OFF_ROTATION) = rot; *(void **)(lp + OFF_REGISTRY) = reg; *(uint32_t *)(lp + OFF_ENTITY) = 5; *(void **)(lp + OFF_SUPPLIES) = sup; *(void **)(lp + OFF_LEVEL) = level; *(void **)(lp + OFF_GAME_MODE) = gm;
    *(void **)gm = gmvt; *(void **)(gm + 8) = lp; gmvt[1] = g_start; gmvt[3] = g_go; gmvt[4] = g_stop; gmvt[VT_ATTACK / 8] = g_attack;
    *(void **)(sup + 0xB8) = &bag; bagvt[7] = bag_get; bagvt[0xE0 / 8] = bag_empty;
    static const char *tool[7] = {"diamond_sword", "diamond_pickaxe", "iron_shovel", "minecraft:torch", "diamond", "minecraft:cobblestone", "minecraft:amethyst_shard"}; itemvt[VT_ITEM_DAMAGE / 8] = f_damage;
    for (int i = 0; i < 7; i++) { held[i] = item[i]; *(void **)(items[i] + 8) = &held[i]; items[i][0x22] = 1; *(void **)item[i] = itemvt; make_str((Str *)(item[i] + 0xD8), tool[i]); }
    static const uint32_t key[POOLS] = {MC_ACTOR_OWNERS, MC_ACTOR_TYPES, HASH_BLOCK_SOURCE, MC_ON_GROUND, MC_IN_WATER, HASH_BODY_TURN, 0x018B1887u}; void *dat[POOLS] = {ownd, typd, srcd, 0, 0, bodyd, keys}; ctx_make();
    *(void **)(reg + 0x48) = bucket; *(void **)(reg + 0x50) = bucket + 1; *(void **)(reg + 0x68) = nodes; *(void **)(reg + 0x70) = nodes + sizeof nodes;
    for (int p = 0; p < POOLS; p++) { for (int i = 0; i < 2048; i++) page[p][i] = 0xFFFFFFFF; *(int64_t *)(nodes + 32 * p) = p + 1 < POOLS ? p + 1 : -1; *(uint32_t *)(nodes + 32 * p + 8) = key[p]; *(void **)(nodes + 32 * p + 16) = store[p]; pages[p][0] = page[p]; data[p][0] = dat[p]; *(void **)(store[p] + 8) = pages[p]; *(void **)(store[p] + 16) = pages[p] + 1; *(void **)(store[p] + 0x20) = *(void **)(store[p] + 0x28) = ids[p]; *(void **)(store[p] + 0x50) = data[p]; }
    put(0, 5, 1); put(1, 5, 1); put(2, 5, 1); put(5, 5, 1); put(6, 5, 1); *(void **)ownd = lp; *(int *)typd = 319; *(void **)srcd = &src;
    for (int i = 0; i < 9; i++) if (i > 2) items[i][0x22] = 0; for (int i = 9; i < 36; i++) *(void **)(items[i] + 8) = &held[4]; gmvt[VT_BUILD / 8] = g_build; set(XB_TORCH, 1); set(XB_MENUS, 1); set(XB_BUILD, 1); set(XB_SHELTER, 1);
    set(XB_ORES, 1); set(XB_FIGHT, 1); set(XB_SWIM, 1); set(XB_FREE_LOOK, 1); set(XB_PREVIEW, 1); set(XB_INFO, 1); set(XB_BAG, 1); set(XB_COLLECT, 1); *(float *)(mod + XB_RANGE) = 24; *(float *)(mod + XB_LEVEL) = -53; *(float *)(mod + XB_HEALTH) = 8; bot_stop(mod);

    if (!strcmp(t, "stutter")) { stutter = 8; t = "mine"; }
    if (!strcmp(t, "mine")) {                                    /* rock with caves, lava, water, gravel and diamonds: a new one for each number */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-79, -64, -79, 79, -62, 79, B_BEDROCK);
        for (int i = 0; i < 260; i++) { int x = (int)(rnd() % 90) - 45, y = (int)(rnd() % 60) - 50, z = (int)(rnd() % 90) - 45, r = 1 + rnd() % 4; for (int a = -r; a <= r; a++) for (int b = -r / 2; b <= r / 2; b++) for (int c = -r; c <= r; c++) if (a * a + 2 * b * b + c * c <= r * r) set_(x + a, y + b, z + c, B_AIR); }
        for (int i = 0; i < 70; i++) { int x = (int)(rnd() % 90) - 45, y = (int)(rnd() % 50) - 50, z = (int)(rnd() % 90) - 45; uint8_t v = i % 3 == 0 ? B_WATER : i % 3 == 1 ? B_LAVA : B_GRAVEL; if (whole(x) < 5 && whole(z) < 5) continue; for (int a = 0; a < 3; a++) for (int b = 0; b < 2; b++) for (int c = 0; c < 3; c++) set_(x + a, y + b, z + c, v); }
        for (int i = 0; i < 26; i++) { int x = (int)(rnd() % 40) - 20, y = (int)(rnd() % 30) - 30, z = (int)(rnd() % 40) - 20; for (int k = 0; k < 3; k++) set_(x + (int)(rnd() % 2), y + (int)(rnd() % 2), z + (int)(rnd() % 2), B_DIAMOND); }
        fill(-2, -10, -2, 2, -7, 2, B_AIR); place(0.5f, -10, 0.5f); int had = count(B_DIAMOND); printf("had=%d\n", had);
        int done_ = 0; for (int i = 0; i < 12000 && !dead && !in_lava; i++) { step_(); if (count(B_DIAMOND) > 4) { done_ = tick_; } else if (done_ == tick_ - 1) printf("stood=%d longest=%d fast=%d\n", stood_, longest_, done_); } printf("easy=%d\n", easy()); report("end");
    } else if (!strcmp(t, "lavaring")) {                          /* a diamond in lava, and one behind a wall of lava with a way round */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-2, 0, -2, 2, 2, 2, B_AIR); fill(8, -1, -1, 10, 1, 1, B_LAVA); set_(9, 0, 0, B_DIAMOND); fill(-6, -3, -4, -6, 6, 4, B_LAVA); set_(-12, 0, 0, B_DIAMOND); place(.5f, 0, .5f);
        for (int i = 0; i < 4000 && !dead; i++) step_(); report("end");
    } else if (!strcmp(t, "bedrock")) {                          /* walled in: nothing to do, and no fidgeting */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-4, -2, -4, 4, 5, 4, B_BEDROCK); fill(-2, 0, -2, 2, 2, 2, B_AIR); set_(9, 0, 0, B_DIAMOND); place(.5f, 0, .5f); for (int i = 0; i < 2500; i++) step_(); report("end");
    } else if (!strcmp(t, "water") || !strcmp(t, "nowater")) {     /* a lake in between; the way round is long */
        fill(-79, -64, -79, 79, 40, 79, B_BEDROCK); fill(-3, 0, -3, 20, 4, 3, B_AIR); fill(4, -3, -3, 14, -1, 3, B_WATER); fill(4, -3, -3, 14, 0, 3, B_WATER); set_(18, 1, 0, B_DIAMOND); set_(17, -1, 0, B_STONE); place(.5f, 0, .5f); set(XB_SWIM, t[0] == 'w');
        for (int i = 0; i < 1500 && !g_bot.mined; i++) step_(); report("end");
    } else if (!strcmp(t, "dive")) {                              /* the diamond is at the bottom of deep water */
        fill(-79, -64, -79, 79, 40, 79, B_BEDROCK); fill(-3, 0, -3, 20, 6, 3, B_AIR); fill(4, -12, -3, 14, -1, 3, B_WATER); set_(9, -12, 0, B_DIAMOND); place(.5f, 0, .5f); int under = 0, most = 0;
        for (int i = 0; i < 2500; i++) { step_(); under = at_(fl(st[0]), fl(st[1]), fl(st[2])) == B_WATER ? under + 1 : 0; if (under > most) most = under; } printf("under=%d\n", most); report("end");
    } else if (!strcmp(t, "climb")) {                             /* up, down and along */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-2, 0, -2, 2, 2, 2, B_AIR); set_(8, 9, 0, B_DIAMOND); set_(-8, -9, 3, B_DIAMOND); set_(0, 4, 12, B_DIAMOND); place(.5f, 0, .5f); for (int i = 0; i < 3000 && g_bot.mined < 3; i++) step_(); report("end");
    } else if (!strcmp(t, "explore")) {                           /* nothing near: digs to the level and finds the far one */
        fill(-79, -64, -79, 79, 60, 79, B_STONE); fill(-2, 0, -2, 2, 2, 2, B_AIR); fill(-60, -40, -60, 60, -34, 60, B_STONE); for (int x = -70; x <= 70; x += 7) for (int z = -70; z <= 70; z += 7) if (whole(x) + whole(z) > 20) set_(x, -41, z, B_DIAMOND);
        place(.5f, 0, .5f); set(XB_EXPLORE, 1); *(float *)(mod + XB_LEVEL) = -40; spin = 0; rot[1] = 90; for (int i = 0; i < 9000 && g_bot.mined < 3; i++) step_(); report("end");
    } else if (!strcmp(t, "mobs")) {                              /* a hall with monsters, one of them a creeper */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-2, 0, -6, 24, 3, 6, B_AIR); set_(23, 0, 0, B_DIAMOND); set_(24, 1, 3, B_DIAMOND); set_(24, 0, 3, B_DIAMOND); place(.5f, 0, .5f);
        mob(10, 0, 0, 0x30B20, 20); mob(14, 0, 3, 0x110B22, 20); mob(18, 0, -3, 0xB21, 20); mob(12, 0, -4, 0x1310, 10); mob(21, 0, 4, 0x30B20, 20); for (int i = 0; i < 3000 && !dead; i++) step_(); int alive = 0; for (int i = 0; i < nmobs; i++) alive += mobs[i].hp > 0; printf("alive=%d cow=%.0f boom=%d\n", alive, mobs[3].hp, boom); report("end");
    } else if (!strcmp(t, "raid")) {                              /* twelve monsters, one after the other, while it mines */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-10, 0, -10, 10, 3, 10, B_AIR); for (int i = 0; i < 14; i++) set_((int)(rnd() % 24) - 12, (int)(rnd() % 6) - 2, rnd() % 2 ? 12 : -12, B_DIAMOND); fill(4, -1, 4, 6, -1, 6, B_LAVA); place(.5f, 0, .5f); if (argc > 3) armour = .4f;
        for (int i = 0; i < 4000 && !dead; i++) { if (i % 180 == 100 && nmobs < 12) { static const int kind[4] = {0x30B20, 0x30B20, 0x110B22, 0xB21}; mob((float)((int)(rnd() % 17) - 8) + .5f, 0, rnd() % 2 ? 8.5f : -8.5f, kind[rnd() % 4], 20); } step_(); } int alive = 0; for (int i = 0; i < nmobs; i++) alive += mobs[i].hp > 0; printf("alive=%d of %d boom=%d\n", alive, nmobs, boom); report("end");
    } else if (!strcmp(t, "gravel") || !strcmp(t, "gravel0")) {    /* tall gravel in the way, with torches and without */
        fill(-79, -64, -79, 79, 40, 79, B_BEDROCK); fill(-2, 0, -2, 2, 2, 2, B_AIR); fill(3, 0, -2, 7, 12, 2, B_GRAVEL); fill(5, 1, -2, 5, 2, 2, B_STONE); fill(8, 0, -2, 10, 2, 2, B_AIR); set_(11, 0, 0, B_DIAMOND); set_(11, 1, 0, B_DIAMOND); if (!t[6]) { torches_ = 6; items[3][0x22] = 6; } place(.5f, 0, .5f); for (int i = 0; i < 3000 && picked < 2; i++) step_(); report("end");
    } else if (!strcmp(t, "bridge") || !strcmp(t, "nobridge") || !strcmp(t, "lavalake")) {      /* a wide, deep gap, or a lake of lava, and the ore behind it */
        fill(-79, -64, -79, 79, 40, 79, B_BEDROCK); fill(-3, 0, -3, 16, 4, 3, B_AIR); if (t[0] == 'l') fill(3, -2, -3, 11, -1, 3, B_LAVA); else fill(3, -30, -3, 11, -1, 3, B_AIR); set_(17, 1, 0, B_DIAMOND); place(.5f, 0, .5f); if (t[0] != 'n') { cobs = 30; items[5][0x22] = 30; } int low = 0; for (int i = 0; i < 2500 && !picked && !dead; i++) { step_(); if (box[1] < -1.5f) low++; } printf("fell=%d\n", low); report("end");
    } else if (!strcmp(t, "tower")) {                             /* an ore high up in a big room that cannot be dug */
        fill(-79, -64, -79, 79, 40, 79, B_BEDROCK); fill(-5, 0, -5, 5, 16, 5, B_AIR); set_(3, 12, 6, B_DIAMOND); place(.5f, 0, .5f); cobs = 40; items[5][0x22] = 40; for (int i = 0; i < 2500 && !picked && !dead; i++) step_(); report("end");
    } else if (!strcmp(t, "shelter")) {                           /* hurt, in the open, and zombies on the way */
        fill(-79, -64, -79, 79, 40, 79, B_BEDROCK); fill(-12, 0, -12, 12, 4, 12, B_AIR); set_(13, 1, 0, B_DIAMOND); place(.5f, 0, .5f); cobs = 30; items[5][0x22] = 30; hp = 5; for (int i = 0; i < 2600 && !picked && !dead; i++) { if (i == 60) { mob(11, 0, 9, 0x30B20, 20); mob(-11, 0, 9, 0x30B20, 20); mob(0, 0, -11, 0x30B20, 20); } if (i == 55) printf("walls=%d\n", placed); step_(); } report("end");
    } else if (!strcmp(t, "sealed")) {                            /* many ores that lava has closed in, and one that can be had */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-2, 0, -2, 2, 2, 2, B_AIR); for (int i = 0; i < 24; i++) { int x = (i % 5) * 4 - 8, z = (i / 5) * 4 - 8, y = 7 + i % 2; fill(x - 1, y - 1, z - 1, x + 1, y + 1, z + 1, B_LAVA); set_(x, y, z, B_DIAMOND); } set_(14, 0, 3, B_DIAMOND); place(.5f, 0, .5f); int first = 0; for (int i = 0; i < 2500 && !picked; i++) { step_(); if (!first && (digging || g_walk.x || g_walk.z)) first = tick_; } printf("first=%d\n", first); report("end");
    } else if (!strcmp(t, "scatter")) {                           /* what falls out flies away, shows up late, and falls into holes */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-8, 0, -8, 8, 2, 8, B_AIR); for (int i = 0; i < 14; i++) { set_((int)(rnd() % 15) - 7, -1, (int)(rnd() % 15) - 7, B_AIR); set_((int)(rnd() % 15) - 7, (int)(rnd() % 3), rnd() % 2 ? 9 : -9, B_DIAMOND); } scatter = 1; late = 9; place(.5f, 0, .5f); for (int i = 0; i < 5000 && (count(B_DIAMOND) || picked < dropped); i++) step_(); report("end");
    } else if (!strcmp(t, "junk")) {                              /* long digging with an inventory that fills up */
        use_inv = 1; fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-2, 0, -2, 2, 2, 2, B_AIR); for (int i = 0; i < 90; i++) set_((int)(rnd() % 44) - 22, (int)(rnd() % 20) - 10, (int)(rnd() % 44) - 22, B_DIAMOND); for (int i = 6; i < 33; i++) { inv_kind[i] = 5; inv_have[i] = 60; } place(.5f, 0, .5f); int least = 36;
        for (int i = 0; i < 9000 && count(B_DIAMOND) > 6; i++) { step_(); int e = 0; for (int k = 0; k < 36; k++) e += (k > 5 || k == 4) && !inv_have[k]; if (i > 300 && e < least) least = e; } printf("thrown=%d good=%d wall=%d least=%d drowned=%d\n", thrown_, thrown_good, near_throw, least, drowned); report("end");
    } else if (!strcmp(t, "stacks")) {                            /* no empty slot, but the diamonds' stacks have room */
        use_inv = 1; set(XB_JUNK, 0); fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-2, 0, -2, 2, 2, 2, B_AIR); for (int i = 0; i < 12; i++) set_((i % 4) * 4 - 6, 0, i < 6 ? 7 : -7, B_DIAMOND); for (int i = 0; i < 36; i++) { inv_kind[i] = i % 2 ? 5 : 4; inv_have[i] = i % 2 ? 64 : 30; } place(.5f, 0, .5f); for (int i = 0; i < 3000 && picked < 8; i++) step_(); int had = picked; printf("got=%d\n", had);
        for (int i = 0; i < 36; i++) inv_have[i] = 64; cobs = 64; items[5][0x22] = 64; torches_ = 9; items[3][0x22] = 9; set_(0, 0, 9, B_DIAMOND); for (int i = 0; i < 200; i++) step_(); printf("really=%s,%d,%s\n", g_bot.status, picked - had, last_popup); report("end");
    } else if (!strcmp(t, "wander")) {                            /* big ground, few ores, all of them out of sight at first: caves, water and lava in between */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-79, -64, -79, 79, -63, 79, B_BEDROCK);
        for (int i = 0; i < 300; i++) { int x = (int)(rnd() % 150) - 75, y = (int)(rnd() % 50) - 58, z = (int)(rnd() % 150) - 75, r = 1 + rnd() % 4; uint8_t v = i % 9 == 0 ? B_LAVA : i % 7 == 0 ? B_WATER : B_AIR; if (v == B_LAVA && r > 2) r = 2; for (int a = -r; a <= r; a++) for (int b = -r / 2; b <= r / 2; b++) for (int c = -r; c <= r; c++) if (a * a + 2 * b * b + c * c <= r * r) { int q = y + b; if (v == B_AIR || q <= y) set_(x + a, q, z + c, v); } }
        int put_ = 0; for (int i = 0; i < 400 && put_ < 24; i++) { int x = (int)(rnd() % 150) - 75, y = (int)(rnd() % 16) - 58, z = (int)(rnd() % 150) - 75; if (whole(x) < 30 && whole(z) < 30) continue; for (int k = 0; k < 4; k++) set_(x + (int)(rnd() % 2), y + (int)(rnd() % 2), z + (int)(rnd() % 2), B_DIAMOND); put_++; }
        fill(-1, 0, -1, 1, 2, 1, B_AIR); use_inv = 1; torches_ = 20; items[3][0x22] = 20; cobs = 30; items[5][0x22] = 30; place(.5f, 0, .5f); set(XB_EXPLORE, 1); int all = count(B_DIAMOND); for (int i = 0; i < 24000 && !dead; i++) step_(); printf("all=%d drowned=%d\n", all, drowned); report("end");
    } else if (!strcmp(t, "wayround") || !strcmp(t, "shortcut")) { /* a wall in between, and an open way around it: short, or very long */
        int far = t[0] == 'w' ? 7 : 60; fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(0, 0, 0, 1, 2, far, B_AIR); fill(0, 0, far, 8, 2, far + 1, B_AIR); fill(7, 0, 0, 8, 2, far, B_AIR); set_(9, 1, 0, B_DIAMOND); place(.5f, 0, .5f); for (int i = 0; i < 3000 && !picked; i++) step_(); report("end");
    } else if (!strcmp(t, "sea")) {                               /* ores in the walls, the ceiling and the floor of deep water */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-3, 0, -4, 16, 4, 4, B_AIR); fill(2, -8, -4, 14, -1, 4, B_WATER); fill(4, -3, -2, 8, -2, 2, B_STONE); set_(9, -4, 5, B_DIAMOND); set_(9, -5, 5, B_DIAMOND); set_(15, -6, 0, B_DIAMOND); set_(6, -3, 0, B_DIAMOND); set_(11, -9, -2, B_DIAMOND); set_(1, -3, -3, B_DIAMOND); place(-1.5f, 0, .5f); int under = 0, most = 0;
        for (int i = 0; i < 6000 && picked < 6; i++) { step_(); under = eyes_wet() ? under + 1 : 0; if (under > most) most = under; } printf("under=%d\n", most); report("end");
    } else if (!strcmp(t, "menu") || !strcmp(t, "behind")) {      noframes = t[0] == 'b';                              /* a menu is open all the time */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-2, 0, -2, 2, 2, 2, B_AIR); set_(8, 3, 0, B_DIAMOND); set_(-6, -2, 9, B_DIAMOND); set_(0, 0, -9, B_DIAMOND); fill(3, 0, -5, 5, 2, 5, B_AIR); fill(-5, -2, 4, -3, 0, 7, B_WATER); place(.5f, 0, .5f); canuse = 0; you[0] = 1; for (int i = 0; i < 5000 && picked < 3; i++) step_(); report("end");
        printf("before=%d\n", popups); fake_ms += 9000; step_(); printf("popups=%d %s\n", popups, last_popup);
    } else if (!strcmp(t, "you")) {                               /* you press W, open a menu, have a full bag, are hurt */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-2, 0, -2, 2, 2, 2, B_AIR); set_(12, 0, 0, B_DIAMOND); set_(0, 0, 14, B_DIAMOND); place(.5f, 0, .5f);
        for (int i = 0; i < 60; i++) step_(); int before = digs; you[0] = 1; for (int i = 0; i < 40; i++) step_(); int during = digs; printf("steer=%d,%s\n", during - before, g_bot.status); you[0] = 0;
        for (int i = 0; i < 60; i++) step_(); printf("again=%s\n", g_bot.status); set(XB_MENUS, 0); canuse = 0; before = digs; for (int i = 0; i < 40; i++) step_(); set(XB_MENUS, 1); printf("menu=%d,%s,%d\n", digs - before, g_bot.status, digging); canuse = 1;
        full_ = 1; for (int i = 0; i < 60; i++) step_(); before = digs; for (int i = 0; i < 40; i++) step_(); printf("full=%d,%s,%s\n", digs - before, g_bot.status, last_popup); full_ = 0; for (int i = 0; i < 90; i++) step_(); hp = 6; step_(); before = digs; for (int i = 0; i < 40; i++) step_(); printf("hurt=%d,%s\n", digs - before, g_bot.status); hp = 10; step_(); printf("still=%s\n", g_bot.status); hp = 13; for (int i = 0; i < 3000 && g_bot.mined < 2; i++) step_(); report("end");
    } else if (!strcmp(t, "protected")) {                         /* the server puts every block back */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-2, 0, -2, 2, 2, 2, B_AIR); set_(6, 0, 0, B_DIAMOND); place(.5f, 0, .5f); protect_ = 1; for (int i = 0; i < 1500; i++) step_(); report("end");
    } else if (!strcmp(t, "draw")) {
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-2, 0, -2, 2, 2, 2, B_AIR); set_(10, 0, 0, B_DIAMOND); set_(12, 3, 4, B_DIAMOND); place(.5f, 0, .5f); int most = 0, all = 0; for (int i = 0; i < 400; i++) { step_(); boxes = fills = lines = 0; hudn = 0; bot_world(mod); bot_draw(mod, 0); if (lines > most) most = lines; if (boxes > all) all = boxes; if (i == 90) printf("hud=%s|%s\n", hud[0], hud[1]); if (i == 90) printf("shapes=%d,%d,%d\n", boxes, fills, lines); }
        printf("most=%d,%d badtext=%d\n", most, all, badtext); set(XB_PREVIEW, 0); boxes = fills = lines = 0; bot_world(mod); printf("off=%d\n", boxes + fills + lines);
        /* the packet: same way in the world, another look */
        int wrong = 0; for (int i = 0; i < 500; i++) { static uint8_t pk[0x100]; static void *pvt[2]; static int id; id = 0x90; extern int pid(void *); *(void **)pk = pvt; pvt[1] = pid; float yaw = (float)(rnd() % 360) - 180, l = (float)(rnd() % 200) / 100 - 1, f = (float)(rnd() % 200) / 100 - 1; F32(pk, 0x34) = yaw; F32(pk, 0x44) = 7; for (int k = 0; k < 3; k++) { int o = k == 0 ? 0x5C : k == 1 ? 0x64 : 0x80; F32(pk, o) = l; F32(pk, o + 4) = f; }
            g_look.ticks = 3; g_look.yaw = (float)(rnd() % 360) - 180; g_look.pitch = (float)(rnd() % 160) - 80; bot_send(mod, pk); float a = yaw * .01745329f, b = F32(pk, 0x34) * .01745329f; float x0 = sine(a + 1.5707963f) * l - sine(a) * f, z0 = sine(a) * l + sine(a + 1.5707963f) * f;
            for (int k = 0; k < 3; k++) { int o = k == 0 ? 0x5C : k == 1 ? 0x64 : 0x80; float L = F32(pk, o), Fw = F32(pk, o + 4), x1 = sine(b + 1.5707963f) * L - sine(b) * Fw, z1 = sine(b) * L + sine(b + 1.5707963f) * Fw; if (size_of(x1 - x0) + size_of(z1 - z0) > .02f) wrong++; } if (F32(pk, 0x34) != g_look.yaw || F32(pk, 0x30) != g_look.pitch || F32(pk, 0x44) != 7) wrong++; }
        printf("packet=%d\n", wrong); float tr[2] = {1, 2}, hd = 3; uint8_t yes = 0; bot_head(mod, tr, &hd, &yes); bot_body(mod, &yes); printf("head=%d\n", yes == 1 && tr[1] == g_look.yaw && hd == g_look.yaw && *(float *)bodyd == g_look.yaw);
    } else if (!strcmp(t, "camera")) {                            /* FreeLook off: the camera itself turns */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-2, 0, -2, 2, 2, 2, B_AIR); set_(-9, 0, 0, B_DIAMOND); place(.5f, 0, .5f); spin = 0; set(XB_FREE_LOOK, 0); rot[1] = -90; *(float *)(g_dll + RVA_DELTA_TIME) = .016f; for (int i = 0; i < 160; i++) { step_(); for (int k = 0; k < 3; k++) bot_world(mod); } printf("yaw=%.0f\n", rot[1]);
    } else if (!strcmp(t, "xraylist")) {                          /* blocks named in Xray's own list */
        fill(-79, -64, -79, 79, 40, 79, B_STONE); fill(-2, 0, -2, 2, 2, 2, B_AIR); set_(8, 0, 0, B_CUSTOM); set_(0, 0, 8, B_CHEST); place(.5f, 0, .5f); static uint8_t head[64], node[64]; static Str list[2]; static void *mgr[8]; static uint8_t *hp_ = head;
        head[0x19] = 1; *(void **)(head + 8) = node; *(void **)node = head; *(void **)(node + 0x10) = head; *(void **)(node + 0x28) = xray; mgr[0] = hp_; g_manager = mgr; *(void **)xray = g_dll + RVA_XRAY_TABLE; make_str(&list[0], "amethyst"); make_str(&list[1], "chest"); *(void **)(xray + 0x68) = list; *(void **)(xray + 0x70) = list + 2;
        set(XB_ORES, 0); for (int i = 0; i < 200; i++) step_(); printf("none=%d\n", g_bot.mined); set(XB_ORES + W_XRAY, 1); for (int i = 0; i < 800; i++) step_(); printf("custom=%d chest=%d\n", count(B_CUSTOM), count(B_CHEST)); report("end");
    } else if (!strcmp(t, "bases")) {
        fill(-79, -64, -79, 79, 0, 79, B_STONE); fill(-79, -64, -79, 79, -64, 79, B_BEDROCK); place(.5f, 1, .5f);
        fill(30, 1, 30, 33, 1, 31, B_CHEST); set_(31, 2, 30, B_BEACON); set_(32, 1, 35, B_BED); fill(-50, 1, -40, -48, 1, -40, B_CHEST); set_(-49, 1, -42, B_BED); set_(-47, 1, -42, B_BED); set_(-49, 3, -45, B_BELL); set_(-50, 1, -44, B_BEACON); set_(10, -30, -60, B_CHEST);
        for (int g = 0; g < 4; g++) basem[BF_GROUPS + g] = 1; basem[BF_VILLAGES] = basem[BF_LIST] = basem[BF_POPUP] = basem[BF_BOXES] = basem[BF_LINES] = 1; *(float *)(basem + BF_CHUNKS) = 5; *(float *)(basem + BF_SCORE) = 25; *(float *)(basem + BF_SPEED) = 6; loaded = 47; base_stop(basem);
        int most = 0; for (int i = 0; i < 2500; i++) { int g0 = gets_; base_tick(basem, gm); if (gets_ - g0 > most) most = gets_ - g0; } hudn = 0; boxes = fills = lines = 0; base_draw(basem, 0); base_world(basem);
        printf("popups=%d,%s\nlist=%s|%s\nshapes=%d,%d chunks=%d places=%d most=%d badtext=%d\n", popups, last_popup, hud[0], hud[1], fills, lines, g_base.chunks, g_base.places, most, badtext);
        basem[BF_VILLAGES] = 0; hudn = 0; base_draw(basem, 0); printf("withvillage=%s\n", hud[0]); int c0 = g_base.chunks; loaded = 1000; for (int i = 0; i < 1500; i++) base_tick(basem, gm); printf("later=%d\n", g_base.chunks - c0);
    } else if (!strcmp(t, "register")) { static uint8_t hd[64]; static void *mgr[8]; hd[0x19] = 1; *(void **)(hd + 8) = hd; mgr[0] = hd; bots_register(mgr); printf("settings=%d longs=%d\n", settings, longs); int bad = 0; for (int m = 0; m < COUNT; m++) for (int i = 0; i < 40; i++) bad += !g_table[m][i] && i * 8 != 0; printf("ok\n"); }
    return 0;
}
int pid(void *p) { (void)p; return 0x90; }
'''


def main():
    bad = []
    def check(what, ok, detail=""):
        print(("ok    " if ok else "WRONG ") + what + ("" if ok else f"  {detail}"), flush=True); bad.append(what) if not ok else None
    with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(8) as pool:
        exe = Path(t) / "bots.exe"; (Path(t) / "h.c").write_text(HARNESS, encoding="utf-8")
        subprocess.run(["gcc", "-O2", "-w", "-fno-builtin", "-I", str(ROOT), "-o", str(exe), str(Path(t) / "h.c"), "-Wl,--allow-multiple-definition"], check=True)
        def play(*args):
            r = subprocess.run([str(exe), *map(str, args)], capture_output=True, text=True, timeout=100)
            return r.returncode, r.stdout
        worlds = [pool.submit(play, "mine", n) for n in range(1, 13)]
        wander = [pool.submit(play, "wander", n) for n in range(1, 7)]
        runs = {n: pool.submit(play, n) for n in "junk stacks bridge nobridge lavalake tower shelter sealed scatter gravel gravel0 wayround shortcut sea menu behind lavaring bedrock water nowater dive climb explore mobs you protected draw camera xraylist bases register".split()}
        def one(n): code, out = runs[n].result(); return out if code == 0 else out + f"\nCRASH {code & 0xFFFFFFFF:#x}"
        num = lambda out, k: (lambda m: float(m.group(1)) if m else -999)(re.search(rf"\b{k}=(-?[\d.]+)", out))
        safe = lambda o: num(o, "lava") == 0 and num(o, "bad") == 0 and num(o, "nearlava") == 0 and num(o, "far") == 0 and num(o, "dead") == 0 and "CRASH" not in o
        got = had = 0; lost = [0, 0]
        for n, w in enumerate(worlds, 1):
            code, out = w.result(); had += num(out, "had"); got += num(out, "had") - num(out, "left"); lost[0] += num(out, "dropped") - num(out, "picked"); lost[1] += num(out, "dropped"); last = out.strip().splitlines()[-1] if out.strip() else ""
            check(f"world {n}: {num(out, 'had') - num(out, 'left'):.0f} of {num(out, 'had'):.0f} diamonds ({num(out, 'easy'):.0f} left that lava does not touch), no lava, no foolish digging, {num(out, 'walls'):.0f} of {num(out, 'ticks'):.0f} ticks against a wall",
                  code == 0 and num(out, "lava") == 0 and num(out, "bad") == 0 and num(out, "nearlava") == 0 and num(out, "far") == 0 and num(out, "dead") == 0 and num(out, "had") - num(out, "left") >= 0.85 * num(out, "had") and num(out, "walls") < 0.06 * num(out, "ticks"), (hex(code & 0xFFFFFFFF), last))
        print(f"      {got:.0f} of {had:.0f} in all twelve worlds")
        check(f"picks up {lost[1] - lost[0]:.0f} of the {lost[1]:.0f} diamonds that fell out", lost[0] <= 0.02 * lost[1], lost)
        waits = [(num(w.result()[1], "longest"), num(w.result()[1], "stood"), num(w.result()[1], "fast")) for w in worlds]; share = 100 * sum(w[1] for w in waits) / sum(w[2] for w in waits)
        check(f"never stands around: longest wait {max(w[0] for w in waits) / 20:.1f} s, waits over half a second are {share:.1f}% of the time, {sum(w[2] for w in waits):.0f} ticks for all twelve worlds", max(w[0] for w in waits) <= 40 and share < 5 and min(w[2] for w in waits) > 0, waits)
        o = one("junk"); check(f"throws out junk in time: {num(o, 'thrown'):.0f} stacks, never a good one, never less than {num(o, 'least'):.0f} free slots", num(o, "thrown") >= 8 and num(o, "good") == 0 and num(o, "least") >= 1 and num(o, "mined") >= 40 and num(o, "bad") == 0, o)
        o = one("stacks"); check("no empty slot, but diamonds still fit onto the stacks: goes on", num(o, "got") == 8, o); check("every slot has 64: really full, and it says so", "really=Inventory full,0,Your inventory is really full" in o, o)
        far = [w.result() for w in wander]; found = sum(num(o, "mined") for c, o in far); every = sum(num(o, "all") for c, o in far)
        check(f"nothing in sight: finds {found:.0f} of {every:.0f} by itself in six big worlds, 20 minutes each", all(c == 0 and safe(o) for c, o in far) and min(num(o, "mined") for c, o in far) >= 12, "\n".join(o for c, o in far))
        o = one("sealed"); check(f"24 ores closed in by lava: starts for the good one after {num(o, 'first') / 20:.1f} s", num(o, "picked") == 1 and num(o, "first") <= 20 and num(o, "nearlava") == 0, o)
        o = one("scatter"); check(f"drops that fly off, come late and fall into holes: picks up {num(o, 'picked'):.0f} of {num(o, 'dropped'):.0f}", num(o, "picked") == num(o, "dropped") > 5 and num(o, "left") == 0, o)
        o = one("bridge"); check(f"bridges a deep gap ({num(o, 'placed'):.0f} blocks)", safe(o) and num(o, "picked") == 1 and num(o, "fell") == 0, o)
        o = one("lavalake"); check(f"bridges a lake of lava ({num(o, 'placed'):.0f} blocks)", safe(o) and num(o, "picked") == 1 and num(o, "fell") == 0, o)
        o = one("nobridge"); check("without blocks it stays on its side", safe(o) and num(o, "picked") == 0 and num(o, "fell") == 0, o)
        o = one("tower"); check(f"goes up on its own blocks ({num(o, 'placed'):.0f}) to an ore 12 high", safe(o) and num(o, "picked") == 1, o)
        o = one("shelter"); check(f"hurt: walls itself in with {num(o, 'walls'):.0f} blocks, rests, and goes on", num(o, "dead") == 0 and num(o, "walls") >= 8 and num(o, "picked") == 1, o)
        o = one("wayround"); check(f"walks around a wall when that is faster ({num(o, 'ticks'):.0f} ticks)", num(o, "picked") == 1 and num(o, "digs") <= 3 and num(o, "ticks") <= 140, o)
        o = one("shortcut"); check(f"digs through when the way around is very long ({num(o, 'ticks'):.0f} ticks)", num(o, "picked") == 1 and num(o, "digs") > 4, o)
        o = one("sea"); check(f"ores around deep water: gets {num(o, 'picked'):.0f} of 6 in {num(o, 'ticks'):.0f} ticks, longest dive {num(o, 'under'):.0f}", safe(o) and num(o, "picked") == 6 and num(o, "under") < 290, o)
        o = one("gravel"); check(f"falling gravel: {num(o, 'torched'):.0f} torches break {num(o, 'fallen'):.0f} blocks of it", num(o, "picked") == 2 and num(o, "torched") > 0 and num(o, "fallen") > 2 and num(o, "swallowed") == 0 and num(o, "bad") == 0, o)
        o = one("gravel0"); check("gravel without torches: gets there too", num(o, "picked") == 2 and num(o, "swallowed") < 20 and num(o, "dead") == 0, o)
        o = one("menu"); check(f"goes on in a menu while W is held there ({num(o, 'ticks'):.0f} ticks), the server never pulls it back", safe(o) and num(o, "picked") == 3 and num(o, "pulled") == 0, o)
        o = one("behind"); check(f"also behind other windows, without a picture ({num(o, 'ticks'):.0f} ticks)", safe(o) and num(o, "picked") == 3 and num(o, "pulled") == 0, o)
        check("outside menus it is never pulled back either", all(num(w.result()[1], "pulled") == 0 for w in worlds), [num(w.result()[1], "pulled") for w in worlds])
        check("says so when the game stood still", "before=0" in o and "popups=1 Turn off Enable Game Pause in Settings" in o, o)
        o = one("lavaring"); check("leaves the diamond in the lava, gets the other one the long way", safe(o) and num(o, "mined") == 1 and num(o, "left") == 1, o)
        o = one("bedrock"); check("walled in by bedrock: gives up calmly", safe(o) and num(o, "digs") == 0 and num(o, "walked") < 6, o)
        o = one("water"); check("swims across a lake", safe(o) and num(o, "mined") == 1, o)
        o = one("nowater"); check("Swim off: stays out of the water", safe(o) and num(o, "mined") == 0 and num(o, "walked") < 40, o)
        o = one("dive"); check(f"dives for one and comes up for air in time (longest {num(o, 'under'):.0f} ticks, 300 is too long)", safe(o) and num(o, "mined") == 1 and num(o, "under") < 290, o)
        o = one("climb"); check("digs up, down and along", safe(o) and num(o, "mined") == 3, o)
        o = one("explore"); check("nothing near: digs to the level you set and finds more", safe(o) and num(o, "mined") == 3, o)
        o = one("mobs"); check(f"beats the monsters, leaves the cow alone, {num(o, 'hp'):.0f} health left", safe(o) and num(o, "alive") == 1 and num(o, "boom") == 0 and num(o, "cow") == 10 and num(o, "mined") == 3, o)
        for armour, need in (("iron armour", 11), ("no armour", 6)):
            raids = [r.result() for r in [pool.submit(play, "raid", n, *(["armour"] if need > 6 else [])) for n in range(1, 13)]]; lived = sum(c == 0 and safe(o) for c, o in raids)
            check(f"twelve monsters at it while it mines, {armour}: lives through {lived} of 12 such attacks", lived >= need, "\n".join(o for c, o in raids if num(o, "dead") or c))
        o = one("you"); check("your W takes over, and it goes on by itself afterwards", "steer=0,You are steering" in o and "again=You" not in o, o)
        check("stops in a menu, with a full inventory and when hurt", "menu=0,Menu open,0" in o and "full=" in o and "hurt=0,Resting" in o and "still=Resting" in o and num(o, "mined") == 2, o)
        o = one("protected"); check("a server that puts blocks back: gives up instead of digging for ever", "CRASH" not in o and num(o, "digs") < 60, o)
        o = one("draw"); check("preview: the way, the blocks to break, the goal", re.search(r"shapes=([1-9]\d*),([1-9]\d*),([1-9]\d*)", o) and num(o, "badtext") == 0 and "off=0" in o, o)
        check("info card: " + (re.search(r"hud=(.*)", o) or [0, "?"])[1], re.search(r"hud=(On the way|Digging): Deepslate Diamond Ore\|\d+m, \d+ to break, \d+s", o) or re.search(r"hud=(On the way|Digging): Deepslate Diamond Ore\|\d+m, \d+ to break", o), o)
        check("the server sees it look where it works, and still walk the same way", "packet=0" in o and "head=1" in o, o)
        o = one("camera"); check("FreeLook off: turns the camera to the work", abs(abs(num(o, "yaw")) - 90) < 25 and num(o, "yaw") > 0, o)
        o = one("xraylist"); check("follows your Xray list, but never breaks a chest", "none=0" in o and "custom=0 chest=1" in o and safe(o), o)
        o = one("bases"); check("finds the base and says what is in it: " + (re.search(r"popups=1,(.*)", o) or [0, "?"])[1], re.search(r"popups=1,3\d 1 3\d: .*Beacon", o), o)
        check("list: " + (re.search(r"list=(.*)", o) or [0, "?"])[1], re.search(r"list=Bases: 1, \d+ chunks searched\|4\dm SE   3\d 1 3\d   score \d+", o) and num(o, "badtext") == 0, o)
        check("the village is hidden until you ask for it", "withvillage=Bases: 2" in o, o)
        check(f"at most {num(o, 'most'):.0f} blocks a tick, and chunks that load later are searched later", num(o, "most") <= 6200 and num(o, "later") > 0, o)
        o = one("register"); check("41 settings, all names and tips short enough", "settings=41 longs=0" in o and "ok" in o, o)
    print("all good" if not bad else f"{len(bad)} WRONG"); return 1 if bad else 0


if __name__ == "__main__": sys.exit(main())
