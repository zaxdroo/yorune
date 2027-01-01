#!/usr/bin/env python3
"""AimAssist: the client's own code in a small made-up fight, with 20 ticks and any number of frames a second.

The game around it is a stand-in, so how it feels can only be tried in the game.
Usage: py test_aim_26_71.py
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
int printf(const char *, ...); double sin(double), cos(double), atan2(double, double), sqrt(double), fabs(double);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned long long, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall IsBadReadPtr(const void *, uint64_t);
static int bad;
static void check(const char *what, int ok) { printf("%s  %s\n", ok ? "ok   " : "WRONG", what); bad += !ok; }
typedef struct { uint8_t raw[0x60]; uint32_t *sparse[4]; uint32_t ids[600]; uint8_t *pages[8]; uint8_t data[600 * 0x4C]; int n, size; } Pool;
static struct Reg { uint8_t raw[0x80]; int64_t bucket[4]; uint8_t node[4 * 32]; } reg, *to = &reg; static Pool owners, types, heads, looks, orbits, act_;
static struct { uint8_t before[0x30]; struct Reg reg; uint8_t more[0x80]; } cams;
static void pool_init(Pool *p, int size, uint32_t key, int at) {
    p->size = size; for (int i = 0; i < 4; i++) { p->sparse[i] = VirtualAlloc(0, 0x2000, 0x3000, 4); for (int k = 0; k < 2048; k++) p->sparse[i][k] = 0xFFFFFFFFu; }
    for (int i = 0; i < 8; i++) p->pages[i] = p->data + i * 128 * size;
    *(void **)(p->raw + 8) = p->sparse; *(void **)(p->raw + 0x10) = p->sparse + 4; *(void **)(p->raw + 0x20) = *(void **)(p->raw + 0x28) = p->ids; *(void **)(p->raw + 0x50) = p->pages;
    if (!at) for (int i = 0; i < 4; i++) to->bucket[i] = -1;
    uint8_t *n = to->node + at * 32; *(int64_t *)n = to->bucket[key & 3]; to->bucket[key & 3] = at; *(uint32_t *)(n + 8) = key; *(void **)(n + 0x10) = p;
    *(void **)(to->raw + 0x48) = to->bucket; *(void **)(to->raw + 0x50) = to->bucket + 4; *(void **)(to->raw + 0x68) = to->node; *(void **)(to->raw + 0x70) = to->node + (at + 1) * 32;
}
static uint8_t *pool_add(Pool *p, uint32_t id) { p->ids[p->n] = id; p->sparse[(id & 0x3FFFF) >> 11][id & 0x7FF] = (id & 0xFFFC0000u) | (uint32_t)p->n; *(void **)(p->raw + 0x28) = p->ids + ++p->n; return p->data + (p->n - 1) * p->size; }
static void pool_drop(Pool *p) { uint32_t id = p->ids[--p->n]; p->sparse[(id & 0x3FFFF) >> 11][id & 0x7FF] = 0xFFFFFFFFu; *(void **)(p->raw + 0x28) = p->ids + p->n; }
typedef struct { uint8_t raw[0xC00]; float state[9], box[8], turn[4]; int friendly, mob; } Act;
static Act me, foe, foe2, pet; static uint32_t next = 5; static float stale[4], shown_[2];
static void place(Act *a, float x, float y, float z) { float w = 0.6f, h = 1.8f; a->state[0] = x; a->state[1] = y + 1.62f; a->state[2] = z; a->box[0] = x - w / 2; a->box[1] = y; a->box[2] = z - w / 2; a->box[3] = x + w / 2; a->box[4] = y + h; a->box[5] = z + w / 2; }
static void act(Act *a, float x, float z) {
    uint32_t id = next++; *(void **)(a->raw + 0x10) = &reg; *(uint32_t *)(a->raw + 0x18) = id; *(void **)(a->raw + OFF_STATE) = a->state; *(void **)(a->raw + OFF_BOX) = a->box; *(void **)(a->raw + OFF_ROTATION) = a == &me ? stale : a->turn;
    *(void **)pool_add(&owners, id) = a; *(int32_t *)pool_add(&types, id) = 319; pool_add(&heads, id); place(a, x, 64, z);
}
/* what you hold */
static uint8_t supplies[0x100], *cont[1], stack_[0x40], item_[0x300], *weak[1]; static void *contvt[16];
static uint8_t *get_stack(void *c, int slot) { (void)c; return slot == 0 ? stack_ : 0; }
static void hold(const char *n) { stack_[0x22] = n != 0; int k = 0; for (; n && n[k]; k++) item_[0x100 + k] = (uint8_t)n[k]; item_[0x100 + k] = 0; *(void **)(item_ + 0xD8) = item_ + 0x100; *(uint64_t *)(item_ + 0xE8) = (uint64_t)k; *(uint64_t *)(item_ + 0xF0) = 31; }
/* the camera: it has the direction, and the player gets a copy of it every tick, whatever else was written there */
static float *look_(int i) { return (float *)(looks.data + i * 0x14); }
static uint8_t *orbit_(void) { return orbits.data; }
static float rad(float d) { return d * 0.01745329252f; }
static void aim_cameras(float pitch, float yaw) {                /* someone puts the view there */
    for (int i = 0; i < 2; i++) { look_(i)[0] = half_turn(rad(180 - yaw)); look_(i)[1] = rad(-pitch); look_(i)[2] = 0; look_(i)[3] = rad(-89.9f); look_(i)[4] = rad(89.9f); }
    F32(orbit_(), 0x34) = half_turn(rad(yaw)); F32(orbit_(), 0x38) = rad(-pitch); F32(orbit_(), 0xC) = F32(orbit_(), 0x14) = -99; F32(orbit_(), 0x10) = F32(orbit_(), 0x18) = 99;
}
static int keys_ = 1, mouse_, asked;
static uint8_t can_keys(void) { return (uint8_t)keys_; }
static uint8_t clicks(void) { return (uint8_t)mouse_; }
static uint8_t valid(void *a, uint8_t mobs) { asked++; return !((Act *)a)->friendly && (mobs || !((Act *)a)->mob); }
static uint8_t stone[0x100], air[0x100], legs[2][0x300]; static int wall_z = 1000;
static uint8_t *get_block(void *s, const int32_t *p) { (void)s; return p[2] == wall_z ? stone : air; }
static void jump(uint8_t *at, void *to) { at[0] = 0x48; at[1] = 0xB8; *(void **)(at + 2) = to; at[10] = 0xFF; at[11] = 0xE0; }
static uint8_t mod[0x100], gm[16];
static float D(float a) { while (a > 180) a -= 360; while (a < -180) a += 360; return a; }
/* the truth, with real mathematics: does the crosshair hit that one's box? */
static int on(Act *t) {
    double p = me.turn[0] * 0.017453292, y = me.turn[1] * 0.017453292, d[3] = {-sin(y) * cos(p), -sin(p), cos(y) * cos(p)}, e[3] = {me.state[0], me.state[1], me.state[2]}, in = 0, out = 99;
    for (int k = 0; k < 3; k++) { double lo = (t->box[k] - e[k]) / (d[k] + 1e-12), hi = (t->box[k + 3] - e[k]) / (d[k] + 1e-12); if (lo > hi) { double x = lo; lo = hi; hi = x; } if (lo > in) in = lo; if (hi < out) out = hi; }
    return in <= out;
}
static float jerk;                                             /* the biggest turn it made in one frame, as degrees a second */
static int fps = 60; static float ticks_;
static void frame(void) {
    if (me.turn[0] != shown_[0] || me.turn[1] != shown_[1]) aim_cameras(me.turn[0], me.turn[1]);        /* your mouse */
    ticks_ += 20.0f / (float)fps; if (ticks_ >= 1) { ticks_ -= 1; stale[0] = me.turn[0]; stale[1] = me.turn[1]; aim_tick(mod, gm); }
    *(float *)(g_dll + RVA_DELTA_TIME) = 1.0f / (float)fps; float a = me.turn[0], b = me.turn[1]; aim_world(mod);
    for (int i = 0; i < 2; i++) { look_(i)[0] = half_turn(look_(i)[0] + look_(i)[2]); look_(i)[2] = 0; }                 /* game + 0xF1DB7B0 */
    float was[2] = {rad(-me.turn[0]), half_turn(rad(180 - me.turn[1]))}; if (size_of(look_(0)[1] - was[0]) + size_of(half_turn(look_(0)[0] - was[1])) > 1e-5f) { me.turn[0] = -look_(0)[1] / 0.01745329252f; me.turn[1] = D(180 - look_(0)[0] / 0.01745329252f); }
    shown_[0] = me.turn[0]; shown_[1] = me.turn[1];
    float t = (float)(fabs(me.turn[0] - a) + fabs(D(me.turn[1] - b))) * (float)fps; if (t > jerk) jerk = t;
}
static void fresh(float yaw, float pitch) { aim_stop(mod); me.turn[0] = pitch; me.turn[1] = yaw; aim_cameras(pitch, yaw); stale[0] = shown_[0] = pitch; stale[1] = shown_[1] = yaw; jerk = 0; ticks_ = 1; }
static float aimed(float secs) { for (int i = 0; i < (int)(secs * (float)fps); i++) frame(); return me.turn[1]; }
static uint32_t seed; static float noise(void) { seed = seed * 1103515245u + 12345u; return (float)((seed >> 16) & 0x7FFF) / 16384.0f - 1.0f; }
/* A fight of 30 seconds: they run around you, your hand follows late and a bit wrong. How often is the crosshair on them? */
static float fight(int helped) {
    int hit = 0, all = 0; float ang = 0, dir = 1, lag = 0, wob = 0; seed = 7; fresh(0, 8);
    for (int i = 0; i < 30 * fps; i++) {
        float t = 1.0f / (float)fps; if (i % (fps * 3 / 2) == 0) dir = noise() > 0 ? 1.0f : -1.0f; ang += dir * t * 1.5f;
        if (i % (fps / 20) == 0) place(&foe, (float)sin(ang) * 3.0f, 64 + (i / fps % 3 == 0 ? 0.6f : 0), (float)cos(ang) * 3.0f);
        float want = (float)(-atan2(foe.state[0], foe.state[2]) * 57.29578); lag += (D(want - me.turn[1]) * 7.0f - lag) * t * 12.0f; if (i % (fps / 4) == 0) wob = noise() * 40.0f;
        me.turn[1] = D(me.turn[1] + (lag + wob) * t); me.turn[0] += (8.0f - me.turn[0]) * t + wob * 0.2f * t;
        if (helped) frame(); hit += on(&foe); all++;
    }
    return 100.0f * (float)hit / (float)all;
}
int main(void) {
    g_dll = VirtualAlloc(0, 0x600000, 0x3000, 0x40); g_exe = VirtualAlloc(0, 0x1000, 0x3000, 4); *(void **)(g_dll + RVA_IAT_BADREAD) = (void *)IsBadReadPtr;
    jump(g_dll + RVA_CAN_USE_KEYS, can_keys); jump(g_dll + RVA_IS_LEFT_DOWN, clicks); jump(g_dll + RVA_IS_VALID_TARGET, valid);
    for (int i = 0; i < 2; i++) { const char *n = i ? "minecraft:air" : "minecraft:stone"; uint8_t *l = legs[i]; int k = 0; for (; n[k]; k++) l[0x20 + k] = (uint8_t)n[k]; *(uint64_t *)(l + 0x30) = (uint64_t)k; *(uint64_t *)(l + 0x38) = 15; }
    *(void **)(stone + 0x68) = legs[0]; *(void **)(air + 0x68) = legs[1];
    pool_init(&owners, 8, MC_ACTOR_OWNERS, 0); pool_init(&types, 4, MC_ACTOR_TYPES, 1); pool_init(&heads, 8, HASH_HEAD_TURN, 2);
    { static uint8_t ci[0x700], mc[0x200]; to = &cams.reg; pool_init(&looks, 0x14, MC_CAMERA_LOOK, 0); pool_init(&orbits, 0x4C, MC_CAMERA_ORBIT, 1); pool_init(&act_, 1, MC_CAMERA_ACTIVE, 2); pool_add(&looks, 3); pool_add(&looks, 4); pool_add(&orbits, 5); pool_add(&act_, 3);
      *(void **)(g_dll + RVA_CLIENT_INSTANCE) = ci; *(void **)(ci + OFF_CI_MINECRAFT) = mc; *(void **)(mc + OFF_MC_REGISTRY) = &cams; }
    act(&me, 0, 0); *(void **)(g_dll + RVA_LOCAL_PLAYER) = &me; *(void **)(gm + 8) = &me;
    *(void **)(me.raw + OFF_SUPPLIES) = supplies; *(void **)(supplies + 0xB8) = cont; cont[0] = (void *)contvt; contvt[0x38 / 8] = (void *)get_stack; weak[0] = item_; *(void **)(stack_ + 8) = weak; hold("minecraft:diamond_sword");
    mod[AA_SWORD] = 1; mod[AA_MOBS] = 1; mod[AA_VERTICAL] = 1; F32(mod, AA_STRENGTH) = 4; F32(mod, AA_RANGE) = 4.5f; F32(mod, AA_ANGLE) = 80;

    fresh(0, 0); aimed(1); check("nobody there: the camera stays", me.turn[1] == 0 && me.turn[0] == 0);
    { fresh(10, 5); float by[2] = {3, 8}; stale[0] = stale[1] = 0; turn_camera(me.raw, by); float now[2]; camera_angles(me.raw, now); int ok = fabs(now[0] - 2) < 0.01 && fabs(now[1] - 18) < 0.01; frame(); check("turning 3 up and 8 right does exactly that, once", ok && fabs(me.turn[0] - 2) < 0.01 && fabs(me.turn[1] - 18) < 0.01);
      check("the third person camera turns the same way", fabs(F32(orbit_(), 0x34) - rad(18)) < 1e-4 && fabs(F32(orbit_(), 0x38) - rad(-2)) < 1e-4);
      orbit_()[0x20] = orbit_()[0x21] = 1; aim_cameras(0, 0); turn_camera(me.raw, by); check("... or the other way round when it is made so", fabs(F32(orbit_(), 0x34) - rad(-8)) < 1e-4 && fabs(F32(orbit_(), 0x38) - rad(-3)) < 1e-4); orbit_()[0x20] = orbit_()[0x21] = 0;
      fresh(0, -80); by[0] = 60; by[1] = 0; turn_camera(me.raw, by); check("not further up than the game allows", fabs(look_(0)[1] - rad(89.9f)) < 1e-4); by[0] = 1e30f; by[1] = 0.0f / 0.0f; turn_camera(me.raw, by); check("nonsense is ignored", look_(0)[2] == look_(0)[2] && look_(0)[2] == 0); }
    act(&foe, 0, 3);
    fresh(25, 0); aimed(0.5f); check("someone 25 degrees beside your crosshair: on them within half a second", on(&foe));
    { float y = me.turn[1]; aimed(1.5f); check("it stops where the body begins, not in its middle", fabs(me.turn[1]) > 1.5 && fabs(me.turn[1]) < fabs(y) + 0.1f && on(&foe)); }
    fresh(25, 0); aimed(2); check("smooth: never more than 160 degrees a second", jerk <= 161); float at60 = 0; fresh(25, 0); at60 = aimed(0.2f);
    fps = 240; fresh(25, 0); float at240 = aimed(0.2f); fps = 30; fresh(25, 0); float at30 = aimed(0.2f); fps = 60; check("the same with 30, 60 and 240 frames a second", fabs(at240 - at60) < 3 && fabs(at30 - at60) < 3);
    fresh(3, 5); aimed(1); check("already on them: it leaves the camera alone", me.turn[1] == 3 && me.turn[0] == 5);
    fresh(-20, -25); aimed(1); check("up and down too", on(&foe)); mod[AA_VERTICAL] = 0; fresh(-20, -25); aimed(1); check("... unless Vertical is off", me.turn[0] == -25 && fabs(me.turn[1]) < 15); mod[AA_VERTICAL] = 1;
    fresh(60, 0); aimed(1); check("60 degrees beside: too far for Angle 80", me.turn[1] == 60); fresh(179, 0); aimed(1); check("behind you: nothing", me.turn[1] == 179);
    place(&foe, 0, 64, -3); fresh(-165, 0); aimed(1); check("across the south (from -165 to 180) it takes the short way", on(&foe)); place(&foe, 0, 64, 3);
    fresh(25, 0); hold("minecraft:bow"); aimed(1); check("a bow in your hand: nothing", me.turn[1] == 25); hold(0); aimed(1); check("an empty hand: nothing", me.turn[1] == 25); mod[AA_SWORD] = 0; aimed(1); check("OnlySword off: anything will do", on(&foe)); mod[AA_SWORD] = 1; hold("minecraft:netherite_sword");
    mod[AA_CLICK] = 1; fresh(25, 0); aimed(1); check("OnClick: nothing without clicking", me.turn[1] == 25); mouse_ = 1; aimed(1); check("... and with it, it helps", on(&foe)); mouse_ = 0; mod[AA_CLICK] = 0;
    keys_ = 0; fresh(25, 0); aimed(1); check("a menu is open: nothing", me.turn[1] == 25); keys_ = 1;
    wall_z = 1; aimed(1); check("a wall between you: nothing", me.turn[1] == 25); wall_z = 1000;
    place(&foe, 0, 64, 6); aimed(1); check("6 blocks away: out of range", me.turn[1] == 25); place(&foe, 0, 64, 3);
    foe.friendly = 1; aimed(1); check("a friend: nothing", me.turn[1] == 25); foe.friendly = 0; foe.mob = 1; mod[AA_MOBS] = 0; aimed(1); check("Mobs off: not at a mob", me.turn[1] == 25); mod[AA_MOBS] = 1; aimed(1); check("Mobs on: at a mob too", on(&foe)); foe.mob = 0;
    fresh(20, 0); for (int i = 0; i < 60; i++) { me.turn[1] += 2; frame(); } check("you pull the mouse away: it does not hold on", me.turn[1] > 100);
    act(&foe2, 1.8f, 2.6f); fresh(-18, 5); { int flips = 0, was = 0; for (int i = 0; i < 180; i++) { frame(); int w = g_aim.who == foe2.raw ? 2 : 1; flips += was && w != was; was = w; } check("between two it picks one and stays on it", flips == 0 && (on(&foe) || on(&foe2))); }
    { fresh(-60, 5); aimed(0.2f); uint8_t *w = g_aim.who; float y = me.turn[1]; check("the one beside you is taken", w == foe2.raw); pool_drop(&owners); pool_drop(&types); aim_world(mod); check("they leave between two ticks: nothing breaks", me.turn[1] == y); aim_tick(mod, gm); check("... and they are forgotten", g_aim.who != foe2.raw); }
    float alone = fight(0), with = fight(1); printf("       30 seconds of fighting: the crosshair is on them %.0f%% of the time, with help %.0f%%\n", alone, with);
    check("it makes a clear difference", with > alone + 10); F32(mod, AA_STRENGTH) = 10; float hard = fight(1); F32(mod, AA_STRENGTH) = 1; float soft = fight(1); printf("       Strength 1: %.0f%%, 4: %.0f%%, 10: %.0f%%\n", soft, with, hard); check("more Strength helps more", soft < with && with < hard && soft >= alone - 1);
    F32(mod, AA_STRENGTH) = 10; place(&foe, 0.01f, 60, 0.01f); fresh(0, 80); aimed(1); check("someone right below you: the camera does not spin", fabs(me.turn[1]) < 1); place(&foe, 0, 64, 3);
    { void *ci_ = *(void **)(g_dll + RVA_CLIENT_INSTANCE); *(void **)(g_dll + RVA_CLIENT_INSTANCE) = 0; float by[2] = {2, 5}; stale[0] = 0; stale[1] = 0; turn_camera(me.raw, by); check("a game without such cameras: the player is turned", stale[0] == -2 && stale[1] == 5); *(void **)(g_dll + RVA_CLIENT_INSTANCE) = ci_; }
    *(void **)(g_dll + RVA_LOCAL_PLAYER) = 0; aim_tick(mod, gm); aim_world(mod); check("no player: nothing", 1); *(void **)(g_dll + RVA_LOCAL_PLAYER) = &me;
    { int ok = 1; for (int i = 0; i < 20000; i++) { place(&foe, noise() * 4, 64 + noise() * 3, noise() * 4); if (i % 50 == 0) fresh(noise() * 180, noise() * 89); frame(); ok &= me.turn[0] >= -89.01f && me.turn[0] <= 89.01f && me.turn[1] >= -180.01f && me.turn[1] <= 180.01f; } check("20,000 random frames: the camera always stays within what the game allows", ok); }
    printf(bad ? "FAILED\n" : "all right\n");
    return bad;
}
'''
with tempfile.TemporaryDirectory() as t:
    t = Path(t)
    shared = (ROOT / "yorune_shared_26_71.h").read_text(encoding="utf-8")
    for f in ROOT.glob("*.h"): (t / f.name).write_bytes(f.read_bytes())
    start = shared.index("static uint8_t *block_at(uint8_t *lp, const int32_t *pos) {"); end = shared.index("\n}\n", start) + 3      # the way to the blocks is tested elsewhere
    (t / "yorune_shared_26_71.h").write_text(shared[:start] + "static uint8_t *get_block(void *, const int32_t *);\nstatic uint8_t *block_at(uint8_t *lp, const int32_t *pos) { (void)lp; return get_block(0, pos); }\n" + shared[end:], encoding="utf-8")
    (t / "yorune_bots_26_71.c").write_bytes((ROOT / "yorune_bots_26_71.c").read_bytes()); (t / "h.c").write_text(HARNESS, encoding="utf-8")
    subprocess.run(["gcc", "-O1", "-w", "-fno-strict-aliasing", "h.c", "-o", "h.exe"], cwd=t, check=True)
    r = subprocess.run([str(t / "h.exe")], capture_output=True, text=True, timeout=60)
    print(r.stdout, end="")
    if r.returncode: sys.exit(f"exit {r.returncode:#x}")
