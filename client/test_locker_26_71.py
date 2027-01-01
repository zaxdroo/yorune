#!/usr/bin/env python3
"""The Locker: emotes, ways to move and things to wear. Runs the client's code on a made-up player whose bones become places the way the
game does it, and compares every limb and every piece of every model with what locker_kit_26_71.py says.

Usage: py test_locker_26_71.py [folder for pictures]
"""
import math, random, re, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import locker_26_71 as pack
import locker_kit_26_71 as kit
import locker_more_26_71 as models
import locker_moves2_26_71 as moves
import locker_sheet_26_71 as sheet
import test_build_26_71 as tb
ROOT = Path(__file__).resolve().parent
GAME = Path("C:/XboxGames/Minecraft for Windows/Content/Minecraft.Windows.exe")
DECL = r'''
double atof(const char *); int sscanf(const char *, const char *, ...);
#define N_BONES 17
static const char *const l_name[N_BONES] = {"root", "waist", "rightLeg", "leftLeg", "body", "cape", "head", "jacket", "leftArm", "leftItem", "leftPants", "leftSleeve", "rightArm", "rightItem", "rightPants", "rightSleeve", "hat"};
static const int l_up[N_BONES] = {-1, 0, 0, 0, 1, 4, 4, 4, 4, 8, 3, 8, 4, 12, 2, 12, 6};
static const float l_joint[N_BONES][3] = {{0, 0, 0}, {0, 12, 0}, {-1.9f, 12, 0}, {1.9f, 12, 0}, {0, 24, 0}, {0, 24, -3}, {0, 24, 0}, {0, 24, 0}, {5, 22, 0}, {6, 15, 1}, {1.9f, 12, 0}, {5, 22, 0}, {-5, 22, 0}, {-6, 15, 1}, {-1.9f, 12, 0}, {-5, 22, 0}, {0, 24, 0}};
static uint8_t l_bones[2][N_BONES * BONE], l_body[2][0x400], l_with[0x100], l_screen[0x40], l_pile[0x80], *l_list[2][2], l_opt[16]; static void *l_optvt[256], *l_mats[4]; static float l_mat[16]; static int l_see = 0, l_sees, l_free, l_caught, l_moving = 1, l_pinned; static char l_file[2400];
static int lk_on, lk_kind, lk_n, lk_begun; static float lk_v[8][3], lk_col[4];
static uint8_t **l_get(uint8_t *body, uint8_t *shape) { (void)shape; return l_list[body == l_body[1]]; }
static void *l_options(void *c) { (void)c; return l_opt; } static int l_view(void *o) { (void)o; return l_see; } static void l_set(void *o, int v) { (void)o; l_see = v; l_sees++; }
static uint8_t l_game[16]; static void l_freed(void *c) { if (c != l_game) printf("WRONG ONE\n"); l_free++; canuse = 0; } static void l_catch(void *c) { if (c != l_game) printf("WRONG ONE\n"); l_caught++; canuse = 1; }      /* the game has the mouse, or the cursor is free */
static uint16_t *l_light(void *s, uint16_t *out, const int32_t *at, uint8_t n) { (void)s; (void)at; (void)n; out[0] = 15; return out; } static int l_time(void *v) { (void)v; return 6000; }
static void lk_begin(void *t, uint8_t kind, int a, uint8_t b) { (void)t; (void)a; (void)b; if (lk_begun) printf("TWICE\n"); lk_begun = 1; lk_kind = kind; lk_n = 0; }
static void lk_color(void *t, float r, float g, float b, float a) { (void)t; lk_col[0] = r; lk_col[1] = g; lk_col[2] = b; lk_col[3] = a; }
static void lk_plain(void *t, float x, float y, float z) { (void)t; if (!lk_on) return; float *p = lk_v[lk_n++]; p[0] = x; p[1] = y; p[2] = z; if (lk_n == (lk_kind == 1 ? 8 : 3)) { int m = lk_kind == 1 ? 4 : 3; lk_n = 0; printf(lk_kind == 1 ? "P" : "T"); for (int i = 0; i < m; i++) for (int k = 0; k < 3; k++) printf(" %.4f", lk_v[i][k]); printf(" %.3f %.3f %.3f %.3f\n", lk_col[0], lk_col[1], lk_col[2], lk_col[3]); } }
static void lk_mesh(void *a, void *t, void *m) { (void)a; (void)t; (void)m; if (!lk_begun || lk_n) printf("BROKEN\n"); lk_begun = 0; }
static void l_words(const float *at, const Str *s, const float *c, float size, float a, int f, uint8_t b) { (void)a; (void)f; (void)b; if (lk_on) printf("W %.2f %.2f %.3f %.2f %.2f %.2f %s\n", at[0], at[1], size, c[0], c[1], c[2], s->cap >= 16 ? s->u.ptr : s->u.buf); }
static float l_wide(const Str *s, float size, int f) { (void)f; return (float)s->size * 5.2f * size; } static float l_tall(float size, int f) { (void)f; return 8.5f * size; }
/* the game's own: a fresh list of bones each frame. The cape and the legs move a little, as if walking. */
static void l_fresh(int who, float walk) {
    for (int i = 0; i < N_BONES; i++) { uint8_t *b = l_bones[who] + i * BONE; int u = l_up[i]; *(uint64_t *)b = (uint64_t)-2; for (int k = 0; l_name[i][k]; k++) { b[0x10 + k] = l_name[i][k]; *(uint64_t *)(b + 0x20) = k + 1; } *(uint64_t *)(b + 0x28) = 15;
        float *start = (float *)(b + BONE_START), *now = (float *)(b + BONE_PLACE); for (int k = 0; k < 3; k++) { start[k] = l_joint[i][k] - (u >= 0 ? l_joint[u][k] : k == 1 ? 24 : 0); start[3 + k] = 0; ((float *)(b + BONE_ONE))[k] = 1; ((float *)(b + BONE_JOINT))[k] = l_joint[i][k]; now[6 + k] = 1; }
        if (l_moving != 2 || (i != 0 && i != 1)) for (int k = 0; k < 6; k++) now[k] = start[k]; if (i == 2) now[3] = walk; if (i == 3) now[3] = -walk; if (i == 6) { now[3] = 11; now[4] = -23; } b[BONE_PINNED] = l_pinned && who == 1; }
}
/* game + 0x2F4A6D0, one bone: its place, then its turns; see test "the sums of the game" */
static void l_finish(int who) {
    for (int i = 0; i < N_BONES; i++) { uint8_t *b = l_bones[who] + i * BONE; float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, *p = (float *)(b + BONE_PLACE); if (l_up[i] >= 0) for (int k = 0; k < 16; k++) m[k] = ((float *)(l_bones[who] + l_up[i] * BONE + BONE_MATRIX))[k];
        for (int k = 0; k < 4; k++) m[12 + k] += p[0] * m[k] - p[1] * m[4 + k] + p[2] * m[8 + k]; float r[9], o[12]; lk_turn(r, p[3], p[4], p[5]); for (int c = 0; c < 3; c++) for (int k = 0; k < 4; k++) o[4 * c + k] = r[c] * m[k] + r[3 + c] * m[4 + k] + r[6 + c] * m[8 + k]; for (int k = 0; k < 12; k++) m[k] = o[k]; for (int k = 0; k < 16; k++) ((float *)(b + BONE_MATRIX))[k] = m[k]; }
}
/* something in the hand: the game asks again, with the place of the hand on top of the pile. 1: after the body, 2: before it as well */
static int l_hold = 1;
/* seen from outside: everybody's bones in one go, the pile says nothing, and your hand is asked for afterwards. 2: with empty hands, nobody asks */
static int l_crowd, l_places; static uint8_t *l_ring[2][5]; static void *l_bodyvt[2], *l_lpvt[256];
static uint8_t *l_ring2[2][5]; static uint8_t *l_holder2(void *who) { (void)who; return l_body[1]; }
static uint8_t *l_holder(void *who) { (void)who; return l_body[0]; } static uint8_t *l_same(void *body) { return body; }
static void l_finish(int who); static void l_placed(void *a, void *b, uint8_t **bones, void *d, void *e, void *f) { if (a != l_mats || b != l_list || f != l_opt) printf("WRONG GIVEN\n"); l_places++; l_finish(bones[0] == l_bones[1]); }
static void l_held(int who) { static float hand[16]; float *b = (float *)(l_bones[who] + 13 * BONE + BONE_MATRIX); for (int c = 0; c < 4; c++) for (int k = 0; k < 4; k++) hand[4 * c + k] = b[4 * c] * l_mat[k] + b[4 * c + 1] * l_mat[4 + k] + b[4 * c + 2] * l_mat[8 + k] + b[4 * c + 3] * l_mat[12 + k]; l_mats[1] = hand; lk_bones(l_body[who], l_body[who]); l_mats[1] = l_mat; }
static float l_yaw = 30, l_eye[3] = {3, 66, -4}; static int l_rel = 1, l_big;
static int l_skip;                                             /* this picture the game leaves the bones as they are */
/* your skin: a picture of 64 x 64, each dot says where it is */
static uint8_t l_px[64 * 64 * 4], l_look[0x200], *l_ref[2] = {l_look, 0}; static char l_id[48] = "5a1f0c2e-7b3d-4e88-a6c4-90d2b71e53fa.0", l_whole[48] = "5a1f0c2e-7b3d-4e88-a6c4-90d2b71e53fa.0"; char l_saved_[2400]; static int l_steps; RoomSkins l_room_skins; int l_room_has;
static void l_skin(void) { for (int i = 0; i < 64 * 64; i++) { l_px[4 * i] = (uint8_t)(60 + i % 64 * 2); l_px[4 * i + 1] = (uint8_t)(90 + i / 64 * 2); l_px[4 * i + 2] = 140; l_px[4 * i + 3] = (i / 64 < 16 && i % 64 >= 32) || (i / 64 >= 32 && i / 64 < 48) ? 0 : 255; }
    *(uint32_t *)(l_look + SKIN_FORMAT) = 4; *(uint32_t *)(l_look + SKIN_WIDTH) = *(uint32_t *)(l_look + SKIN_HEIGHT) = 64; *(void **)(l_look + SKIN_PIXELS) = l_px; *(uint64_t *)(l_look + SKIN_BYTES) = sizeof l_px; *(void **)l_look = l_whole; *(void **)(l_look + 0x20) = l_id; *(uint64_t *)(l_look + 0x10) = *(uint64_t *)(l_look + 0x30) = 38; *(uint64_t *)(l_look + 0x18) = *(uint64_t *)(l_look + 0x38) = 47; 
    static char shape[48] = "geometry.humanoid.customslim"; *(void **)(l_look + SKIN_SHAPE) = shape; *(uint64_t *)(l_look + SKIN_SHAPE + 16) = 28; *(uint64_t *)(l_look + SKIN_SHAPE + 24) = 31; *(void **)(lp + OFF_PLAYER_SKIN) = l_ref; }
static void l_skins(void) { l_room_has = 1; RoomSkins *r = &l_room_skins; memcpy(r->magic, "YSKINS1", 8); r->count = 2; for (int k = 0; k < 2; k++) { const char *n = k ? "Blue" : "Red"; for (int i = 0; n[i]; i++) r->skin[k].name[i] = n[i]; r->skin[k].slim = k; for (int i = 0; i < 64 * 64; i++) { r->skin[k].px[4 * i] = k ? 40 : 200; r->skin[k].px[4 * i + 1] = i % 64; r->skin[k].px[4 * i + 2] = k ? 220 : 60; r->skin[k].px[4 * i + 3] = l_px[4 * i + 3]; } } }
typedef struct { void **vt; int strong, weak; } LOwner; static LOwner l_owner, l_empties[8], l_pack_owner; static uint8_t l_emptyskin[8][0x200]; static int l_emptyn, l_freed_; static uint8_t l_pack[0x98]; static void *l_ownvt[2];
static uint8_t l_ready[8][CLIENT_SKIN_SIZE], *l_readypage[1]; static uint32_t l_readyid[8]; static uint8_t l_readylist[0x100], l_readyreg[0x200], l_mcs[0x200]; static int64_t l_readybucket[1]; static uint8_t l_readynode[32]; static int l_old, l_entries;
static void l_let(LOwner *o) { if (!o) return; if (--o->strong < 0) printf("WRONG count\n"); if (!o->strong && o != &l_owner) l_freed_++; }
static const char *l_nameof(uint8_t *skin) { uint64_t n = *(uint64_t *)(skin + 0x30), cap = *(uint64_t *)(skin + 0x38); return !n ? "" : cap > 15 ? *(char **)(skin + 0x20) : (char *)skin + 0x20; }
static int l_entry(const char *name) { for (int i = 0; i < 8; i++) if (l_readyid[i] != 0xFFFFFFFFu && text_is(l_nameof(*(uint8_t **)(l_ready[i] + 0x50)), name)) return i; return -1; }
static void l_add(uint8_t *skin, LOwner *o) { int i = 0; while (i < 7 && l_readyid[i] != 0xFFFFFFFFu) i++; memset(l_ready[i], 0, CLIENT_SKIN_SIZE); l_readyid[i] = (uint32_t)i; *(int *)(l_ready[i] + 4) = 1; *(void **)(l_ready[i] + 0x50) = skin; *(void **)(l_ready[i] + 0x58) = o; o->strong++; l_entries++; }
static void l_clean(void) { for (int i = 0; i < 8; i++) if (l_readyid[i] != 0xFFFFFFFFu && *(int *)(l_ready[i] + 4) <= 0) { l_readyid[i] = 0xFFFFFFFFu; l_let(*(LOwner **)(l_ready[i] + 0x58)); l_old++; } }
static void l_readymake(void) { for (int i = 0; i < 8; i++) l_readyid[i] = 0xFFFFFFFFu; l_readypage[0] = l_ready[0]; *(void **)(l_readylist + 0x20) = l_readyid; *(void **)(l_readylist + 0x28) = l_readyid + 8; *(void **)(l_readylist + 0x50) = l_readypage; uint8_t *r = l_readyreg + 0x30; *(void **)(r + 0x48) = l_readybucket; *(void **)(r + 0x50) = l_readybucket + 1; *(void **)(r + 0x68) = l_readynode; *(int64_t *)l_readynode = -1; *(uint32_t *)(l_readynode + 8) = MC_CLIENT_SKIN; *(void **)(l_readynode + 16) = l_readylist; *(void **)(l_mcs + OFF_MC_REGISTRY) = l_readyreg; *(void **)(ci + OFF_CI_MINECRAFT) = l_mcs; }
static void l_drop(void *c, uint8_t *name) { int i = l_entry(l_nameof(name - 0x20)); if (c != ci || i < 0 || l_steps % 3) printf("WRONG drop\n"); else if (--*(int *)(l_ready[i] + 4) != 0) printf("WRONG still worn\n"); l_steps++; }
static void l_make(void *c, void *holder, void *ref, uint8_t *pic, uint8_t *cape, uint8_t zero, void **nothing) { if (c != ci || holder != l_body[0] || ref != l_ref || pic != l_ref[0] + SKIN_FORMAT || cape || zero || nothing[7] || l_steps % 3 != 1) printf("WRONG make\n"); if (l_entry(l_nameof(l_ref[0])) >= 0) printf("WRONG the old picture is used again: purple\n"); l_add(l_ref[0], &l_owner); l_steps++; }
/* the look has a name, and you are told when it is there: between letting go and making, with the new name of the skin and its FNV number */
static uint8_t l_number(void *c) { (void)c; return 2; } static int l_tells; static char *l_last;
static char l_lettered[32][128]; static int l_letn; static void l_letter(void *to, const void *from) { const uint64_t *f = from; if (f[3] < 16 || f[2] > 120 || ((const uint8_t *)from)[32]) printf("WRONG letters\n"); char *b = l_lettered[l_letn++ % 32]; memcpy(b, (void *)f[0], f[2] + 1); uint64_t *t = to; t[0] = (uint64_t)b; t[2] = t[3] = f[2]; l_last = b; }
static void l_tell(uint8_t *name, void *who) { char w[128] = "minecraft:player.2."; int n = 19; const char *id = *(char **)(l_ref[0] + 0x20); for (; *id; id++) w[n++] = *id; uint64_t h = 0xcbf29ce484222325ull; for (int i = 0; i < n; i++) { h *= 0x100000001b3ull; h ^= (uint8_t)w[i]; }
    if (who != lp || l_steps % 3 != 1 || *(uint64_t *)name != h || *(char **)(name + 8) != l_last || *(uint64_t *)(name + 0x18) != (uint64_t)n || !lk_same(l_last, w, n) || name[0x28] || *(uint64_t *)(name + 0x30)) printf("WRONG tell\n"); l_tells++; }
static void l_wear(void *c, void *who, void *ref) { if (c != ci || who != lp || ref != l_ref || l_steps % 3 != 2) printf("WRONG wear\n"); l_steps++; }
/* the packet, and who still holds what: counted */
static int l_sent; static char l_told[64];
static void l_gone(void *o) { LOwner *e = o; if (o == &l_pack_owner) { l_freed_ += 10; LOwner *in = *(LOwner **)(l_pack + 0x48); l_let(in); } else if (e >= l_empties && e < l_empties + 8) l_freed_++; else printf("WRONG gone\n"); } static void l_gone2(void *o) { (void)o; }
static void *l_create(Shared *out, int id) { if (id != 0x5D) printf("WRONG packet %d\n", id); memset(l_pack, 0, sizeof l_pack); l_ownvt[0] = (void *)l_gone; l_ownvt[1] = (void *)l_gone2; int k = l_emptyn++ % 8; LOwner *e = &l_empties[k]; if (e->strong) printf("WRONG left over\n"); memset(l_emptyskin[k], 0, 0x200); *(uint64_t *)(l_emptyskin[k] + 0x18) = *(uint64_t *)(l_emptyskin[k] + 0x38) = *(uint64_t *)(l_emptyskin[k] + 0x58) = 15; e->vt = l_pack_owner.vt = l_owner.vt = l_ownvt; e->strong = e->weak = l_pack_owner.strong = l_pack_owner.weak = 1; *(void **)(l_pack + 0x40) = l_emptyskin[k]; *(void **)(l_pack + 0x48) = e; out->ptr = l_pack; out->ctrl = (uint8_t *)&l_pack_owner; return out; }
static void l_send(void *to, uint8_t *p) { (void)to; if (p != l_pack || *(uint64_t *)(p + 0x30) != 0x1111 || *(uint64_t *)(p + 0x38) != 0x2222 || *(void **)(p + 0x40) != l_ref[0] || *(void **)(p + 0x48) != &l_owner || l_owner.strong != 3) printf("WRONG send\n"); l_sent++; const char *n = *(char **)(l_ref[0] + 0x20); int i = 0; for (; n[i]; i++) l_told[i] = n[i]; l_told[i] = 0; }
static int l_hud = 1;                                          /* no screen of the game is open: then it takes the mouse in every picture, whoever freed it */
static void l_clean(void); static void l_frame(int ms) { l_clean();                                 /* one picture: bones, the body, the world, the screen */
    canuse = l_hud;
    fake_ms += ms; if (!l_skip) { l_fresh(0, 20); l_fresh(1, 20); } float *cam = (float *)(g_dll + RVA_CAMERA_AT); for (int k = 0; k < 3; k++) cam[k] = l_eye[k];
    float a = (180 - l_yaw) * RADIANS, s = lk_sine(a), c = cosine(a), u = .9375f * .0625f * (l_big ? 20 : 1), feet[3] = {(box[0] + box[3]) * .5f, box[1], (box[2] + box[5]) * .5f}; float m[16] = {-c * u, 0, s * u, 0, 0, -u, 0, 0, s * u, 0, c * u, 0, 0, 0, 0, 1};
    for (int k = 0; k < 3; k++) m[12 + k] = feet[k] - (l_rel ? l_eye[k] : 0) - 24 * m[4 + k]; for (int k = 0; k < 16; k++) l_mat[k] = m[k];
    if (l_crowd && l_see) {
        static float none[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; l_mats[1] = none; *(float *)(l_body[0] + BODY_BETWEEN) = .25f; float *bt = (float *)element(pool(PTR(lp, OFF_REGISTRY), HASH_BODY_TURN), U32(lp, OFF_ENTITY), 8); bt[0] = l_yaw - 360 + 15; bt[1] = l_yaw - 5;      /* a quarter of the way from -5 to +15 */
        for (int w = 0; w < 2; w++) { uint8_t *span[2] = {l_bones[w], (uint8_t *)(uint64_t)N_BONES}; lk_place(l_mats, l_list, span, 0, 0, l_opt); if (l_crowd == 1) lk_bones(l_body[w], l_body[w]); } l_mats[1] = l_mat;
    } else for (int w = 0; w < 2; w++) { if (l_hold == 2) l_held(w); lk_bones(l_body[w], l_body[w]); l_finish(w); if (l_hold) l_held(w); }
    bot_world(mod); bot_draw(mod, 0);
}
/* the same with everybody in one go also while you look out of your own eyes: your own body is not among them then */
static void l_frame2(int ms) { canuse = l_hud; fake_ms += ms; l_fresh(0, 20); l_fresh(1, 20); float *cam = (float *)(g_dll + RVA_CAMERA_AT); for (int k = 0; k < 3; k++) cam[k] = l_eye[k]; uint8_t *span[2] = {l_bones[1], (uint8_t *)(uint64_t)N_BONES}; lk_place(l_mats, l_list, span, 0, 0, l_opt); bot_world(mod); bot_draw(mod, 0); }
static void l_tick(float dx, float dz) { float y = st[1]; st[3] = st[0]; st[4] = y; st[5] = st[2]; st[0] += dx; st[2] += dz; box[0] += dx; box[3] += dx; box[2] += dz; box[5] += dz; put(3, 5, ground); locker_tick(lp); }
static void l_head(void) { l_eye[0] = (box[0] + box[3]) * .5f; l_eye[1] = box[1] + 1.62f; l_eye[2] = (box[2] + box[5]) * .5f; }      /* the camera where your eyes are */
static void l_start(const char *file) {
    land(0); place(.5f, ground_y + 1, .5f); l_eye[1] = ground_y + 3; int n = 0; while (file[n] && n < 1190) { l_file[n] = file[n] == '|' ? '\n' : file[n]; n++; }
    for (int i = 0; i < 2; i++) { l_list[i][0] = l_bones[i]; l_list[i][1] = l_bones[i] + sizeof l_bones[i]; *(void **)(l_body[i] + BODY_ACTOR) = i ? (void *)gm : (void *)lp; *(void **)(l_body[i] + BODY_CONTEXT) = l_with; }
    if (l_crowd) { l_lpvt[VT_BODY / 8] = (void *)l_holder; void **pv = *(void ***)lp; if (pv) for (int i = 0; i < 100; i++) l_lpvt[i] = pv[i]; *(void **)lp = l_lpvt; l_bodyvt[1] = (void *)l_same; *(void **)l_body[0] = l_bodyvt; g_lk_place = l_placed; *(void **)(l_body[0] + BODY_LISTS) = l_ring[0]; l_ring[0][0] = (uint8_t *)l_ring[1]; l_ring[1][0] = (uint8_t *)l_ring[0]; l_ring[1][3] = l_bones[0]; l_ring[1][4] = l_bones[0] + sizeof l_bones[0]; }
    *(void **)(l_with + 0x28) = l_screen; *(void **)(l_screen + 0x18) = l_pile; l_mats[1] = l_mat; *(void **)(l_pile + 0x48) = l_mats; *(uint64_t *)(l_pile + 0x50) = 4; *(uint64_t *)(l_pile + 0x58) = 0; *(uint64_t *)(l_pile + 0x60) = 2;
    static void *civt[512], *levt[512]; void **was = *(void ***)ci; if (was) for (int i = 0; i < 14; i++) civt[i] = was[i]; was = *(void ***)level; if (was) for (int i = 0; i < 20; i++) levt[i] = was[i]; *(void **)level = levt; civt[VT_CI_OPTIONS / 8] = l_options; civt[VT_CI_NUMBER / 8] = (void *)l_number; *(void **)ci = civt; l_optvt[VT_VIEW_GET / 8] = l_view; l_optvt[VT_VIEW_SET / 8] = l_set; *(void **)l_opt = l_optvt;
    levt[VT_LEVEL_TIME / 8] = l_time; game(MC_LIGHT, l_light); g_lk_bones = l_get; *(void **)(g_dll + RVA_THE_GAME) = l_game; stub(g_dll + RVA_FREE_MOUSE, l_freed); stub(g_dll + RVA_CATCH_MOUSE, l_catch); *(void **)(g_dll + RVA_TESS) = l_pile; *(void **)(g_dll + RVA_DRAW_CTX) = l_pile;
    stub(g_dll + RVA_RENDER_MESH, lk_mesh); stub(g_dll + RVA_TESS_VERTEX, lk_plain); stub(g_dll + RVA_TESS_BEGIN, lk_begin); stub(g_dll + RVA_TESS_COLOR, lk_color); stub(g_dll + RVA_DRAW_TEXT, l_words); stub(g_dll + RVA_TEXT_WIDTH, l_wide); stub(g_dll + RVA_TEXT_HEIGHT, l_tall); static void *some = l_pile; (void)some;
    ground = 1; for (int i = 0; i < 9; i++) st[i] = i > 2 && i < 6 ? st[i - 3] : st[i]; l_tick(0, 0);
}
static void l_say(int who) { for (int i = 0; i < N_BONES; i++) { printf("B %s", l_name[i]); float *m = (float *)(l_bones[who] + i * BONE + BONE_MATRIX); for (int k = 0; k < 16; k++) printf(" %.5f", m[k]); printf("\n"); } }
static int l_moved(int who) { uint8_t was[sizeof l_bones[0]]; for (unsigned i = 0; i < sizeof was; i++) was[i] = l_bones[who][i]; int k = l_moving; l_moving = 1; l_fresh(who, 20); l_moving = k; int n = 0; for (int i = 0; i < N_BONES; i++) for (int j = 0; j < 24; j++) n += was[i * BONE + BONE_PLACE + j] != l_bones[who][i * BONE + BONE_PLACE + j]; return n; }
'''
MAIN = r'''
    if (!strcmp(t, "play")) {                                                 /* play <file> <emote> <ms>: how the body stands then */
        if (argc > 5) l_crowd = atoi(argv[5]); l_start(argv[2]); l_see = 1; for (int i = 0; i < 4; i++) l_frame(5); g_lk.camera = 0; lk_play(atoi(argv[3])); int ms = atoi(argv[4]); g_lk.at = ms * .001f; WHO->weight = 1; l_frame(0); l_frame(0); l_say(0); printf("D other %d\n", l_moved(1)); return 0;
    }
    if (!strcmp(t, "walk")) {                                                 /* walk <file> <way> <clip> <how far, 1/1000> */
        l_start(argv[2]); l_see = 1; for (int i = 0; i < 4; i++) l_frame(5); WHO->walk = (int8_t)atoi(argv[3]); WHO->clip = atoi(argv[4]); WHO->pace = 0; WHO->phase = atoi(argv[5]) * .001f; WHO->fade = 1; WHO->walk_weight = 1; l_frame(0); l_frame(0); l_say(0); return 0;
    }
    if (!strcmp(t, "wear")) {                                                 /* wear <file> <emote or -1> <ms> <counted from the eye?> */
        if (argc > 7) l_crowd = atoi(argv[7]); l_start(argv[2]); l_rel = atoi(argv[5]); l_see = 1; l_hold = argc > 6 ? atoi(argv[6]) : 1; for (int i = 0; i < 4; i++) l_frame(5); g_lk.camera = 0; if (atoi(argv[3]) >= 0) { lk_play(atoi(argv[3])); g_lk.at = atoi(argv[4]) * .001f; WHO->weight = 1; } g_lk.clock = WHO->beat = atoi(argv[4]) * .001f; l_frame(0); lk_on = 1; l_frame(0); lk_on = 0; l_say(0); printf("D quads %d\n", g_lk.quads);
        l_big = 1; lk_on = 1; printf("D menu\n"); l_frame(0); l_big = 0; l_see = 0; l_head(); printf("D eyes\n"); l_frame(0); return 0;
    }
    if (!strcmp(t, "wheel")) {
        uint8_t *kd = g_dll + RVA_KEYS_DOWN; float *cur = (float *)(ci + OFF_CI_CURSOR_POS); *(float *)(gui + 0x40) = 1920; *(float *)(gui + 0x44) = 1080; *(float *)(gui + 0x50) = 640; *(float *)(gui + 0x54) = 360; cur[0] = 960; cur[1] = 540;
        l_start(argv[2]); l_frame(16); l_moving = 2; for (int i = 0; i < 4; i++) l_frame(16); printf("D start key %d emote %d moved %d\n", g_lk.key, g_lk.emote, l_moved(0));
        #define POINT(a, far) cur[0] = 960 + far * lk_sine(a * .785398f); cur[1] = 540 - far * cosine(a * .785398f); l_frame(16)
        #define TAP kd['G'] = 1; l_frame(16); l_frame(16); kd['G'] = 0; l_frame(16)
        #define WAIT(n) for (int i = 0; i < n; i++) l_frame(16)
        /* held, pointed at, let go */
        kd['G'] = 1; l_frame(16); printf("D open %d mouse %d at %d\n", g_lk.open, bots_wheel(), g_lk.pointed); WAIT(20); int f = l_free; WAIT(10); printf("D freed %d still %d\n", l_free - f, g_lk.open); printf("D before %d\n", g_lk.pointed);
        for (int i = 0; i < 8; i++) { POINT(i, 200); printf("D at %d %d\n", i, g_lk.pointed); } POINT(0, 0); printf("D middle %d\n", g_lk.pointed);
        right_now = 1; l_frame(16); printf("D turned %d %d\n", g_lk.page, g_lk.pointed); l_frame(16); POINT(7, 200); printf("D second %d slots %d %d\n", g_lk.pointed, g_lk.slot[15], g_lk.slot[10]); right_now = 0; l_frame(16); right_now = 1; l_frame(16); right_now = 0;
        POINT(2, 200); if (argc > 3) { WAIT(12); lk_on = 1; printf("D picture\n"); l_frame(16); lk_on = 0; }
        l_caught = 0; kd['G'] = 0; l_frame(16); printf("D chosen %d slot %d caught %d view %d open %d\n", g_lk.emote, g_lk.slot[2], l_caught, l_see, g_lk.open); for (int i = 0; i < 40; i++) { l_frame(16); if (i % 3 == 0) l_tick(0, 0); } printf("D playing %d moved %d other %d weight %.2f\n", g_lk.emote, l_moved(0) > 0, l_moved(1), WHO->weight);
        for (int i = 0; i < 3; i++) { l_tick(.2f, 0); l_frame(16); } printf("D walked %d view %d\n", g_lk.ending, l_see); WAIT(20); l_tick(0, 0); l_frame(16); printf("D after %d moved %d\n", g_lk.emote, l_moved(0)); for (int i = 0; i < 6; i++) l_tick(0, 0);
        /* a tap: it stays, the scroll wheel goes through all of them, a click picks */
        printf("D closed %d\n", bots_scroll(0)); TAP; WAIT(30); printf("D stays %d at %d\n", g_lk.open, g_lk.pointed); printf("D notches"); for (int i = 0; i < 9; i++) { int us = bots_scroll(0); l_frame(16); printf(" %d", us ? g_lk.pointed : -9); } printf("\nD up"); for (int i = 0; i < 3; i++) { bots_scroll(1); l_frame(16); printf(" %d", g_lk.pointed); } printf("\n"); bots_scroll(0); bots_scroll(0); l_frame(16); printf("D quick %d page %d\n", g_lk.pointed, g_lk.page);
        POINT(4, 200); printf("D points %d\n", g_lk.pointed); POINT(4.1f, 200); bots_scroll(0); l_frame(16); printf("D scrolls %d\n", g_lk.pointed); left_now = 1; l_frame(16); printf("D clicked %d open %d view %d\n", g_lk.emote, g_lk.open, l_see); l_frame(16); left_now = 0; WAIT(30); printf("D goeson %d %d\n", g_lk.emote, g_lk.ending);
        TAP; printf("D tapagain %d open %d view %d\n", g_lk.ending, g_lk.open, l_see); WAIT(30);
        TAP; printf("D last %d %d\n", g_lk.open, g_lk.pointed); WAIT(20); kd['G'] = 1; l_frame(16); kd['G'] = 0; printf("D pressed %d open %d\n", g_lk.emote, g_lk.open); WAIT(20); TAP; WAIT(30);
        TAP; WAIT(5); l_caught = 0; kd[27] = 1; l_hud = 0; l_frame(16); kd[27] = 0; l_frame(16); printf("D esc %d emote %d caught %d\n", g_lk.open, g_lk.emote, l_caught); l_hud = 1; WAIT(3);
        l_hud = 0; l_frame(16); kd['G'] = 1; l_frame(16); printf("D chat %d\n", g_lk.open); kd['G'] = 0; l_hud = 1; l_frame(16); kd['G'] = 1; l_frame(16); l_hud = 0; WAIT(6); printf("D screen %d\n", g_lk.open); l_hud = 1; kd['G'] = 0; WAIT(2);
        lk_play(2); WAIT(200); printf("D once %d moved %d view %d\n", g_lk.emote, l_moved(0), l_see);
        lk_play(0); l_see = 1; lk_stop(); printf("D own view %d\n", l_see); l_see = 0; WAIT(30);
        lk_play(0); WAIT(40); *(int *)(lp + OFF_HURT) = 10; l_tick(0, 0); printf("D hurt %d\n", g_lk.ending); *(int *)(lp + OFF_HURT) = 0; WAIT(30); return 0;
    }
    if (!strcmp(t, "shake")) {                                                /* the game works the bones out only in every third picture */
        l_start(argv[2]); l_see = 1; for (int i = 0; i < 60; i++) l_frame(16); float *h = (float *)(l_bones[0] + 6 * BONE + BONE_TURN), most = 0, lean = 0; l_moving = 3; for (int i = 0; i < 90; i++) { l_skip = i % 3; float was = h[0]; l_frame(0); float d = size_of(h[0] - was); if (d > most) most = d; d = size_of(h[0] - 11); if (d > lean) lean = d; } printf("D shake %.4f %.2f\n", most, lean); return 0;
    }
    if (!strcmp(t, "room")) {                                                 /* room <file> <part> <where on the page x> <y> <picture of: 0 the wheel, 1 the page>: open the wheel, click on the Locker, click on things */
        uint8_t *kd = g_dll + RVA_KEYS_DOWN; float *cur = (float *)(ci + OFF_CI_CURSOR_POS), b[4]; int gw = argc > 7 ? atoi(argv[7]) : 640, gh = argc > 8 ? atoi(argv[8]) : 360; *(float *)(gui + 0x40) = gw * 3; *(float *)(gui + 0x44) = gh * 3; *(float *)(gui + 0x50) = gw; *(float *)(gui + 0x54) = gh;
        #define AT(x, y) cur[0] = (x) * 3; cur[1] = (y) * 3
        #define CLICK left_now = 1; l_frame(16); left_now = 0; l_frame(16)
        AT(gw / 2, gh / 2); l_start(argv[2]); l_skin(); l_skins(); for (int i = 0; i < 5; i++) l_frame(16); kd['G'] = 1; l_frame(16); kd['G'] = 0; for (int i = 0; i < 30; i++) l_frame(16); lk_button(gw, gh, b); AT((b[0] + b[2]) / 2, (b[1] + b[3]) / 2); l_frame(16); l_frame(16); printf("D button %d\n", g_lk.on_button);
        if (!atoi(argv[6])) { lk_on = 1; printf("D picture\n"); l_frame(16); lk_on = 0; printf("D chosen\n"); return 0; }
        CLICK; for (int i = 0; i < 30; i++) l_frame(16); printf("D inside %d open %d\n", g_lk.in_room, g_lk.open); g_lr.part = atoi(argv[3]); AT(atof(argv[4]), atof(argv[5])); for (int i = 0; i < 20; i++) l_frame(16); lk_on = 1; printf("D picture\n"); l_frame(16); lk_on = 0; printf("D chosen\n");
        printf("D over %d count %d top %d\n", g_lr.over, room_count(g_lr.part), g_lr.top); CLICK; printf("D picked %s", l_saved_); bots_scroll(0); l_frame(16); printf("D top %d\n", g_lr.top); for (int i = 0; i < 90; i++) { bots_scroll(0); l_frame(16); } printf("D bottom %d quads %d\n", g_lr.top, g_lk.quads); CLICK; kd['G'] = 1; l_frame(16); kd['G'] = 0; l_frame(16); printf("D shut %d %d emote %d\n", g_lk.open, g_lk.in_room, g_lk.emote); return 0;
    }
    if (!strcmp(t, "skin")) {                                                 /* skin <file>: the calls that change it, in order */
        l_start(argv[2]); l_skin(); l_skins(); game(MC_SKIN_DROP, l_drop); game(MC_SKIN_MAKE, l_make); game(MC_SKIN_WEAR, l_wear); game(MC_CREATE_PACKET, l_create); game(MC_NAME_COPY, l_letter); game(MC_LOOK_TELL, l_tell); static void *sv[8]; static struct { void **vt; } sd = {sv}; sv[4] = (void *)l_send; *(void **)(ci + OFF_CI_SENDER) = &sd; l_readymake(); l_owner.strong = l_owner.weak = 1; l_ref[1] = (uint8_t *)&l_owner; l_add(l_look, &l_owner); put(9, *(uint32_t *)(lp + OFF_ENTITY), 1); uint8_t *me = element(pool(PTR(lp, OFF_REGISTRY), MC_USER_ID), *(uint32_t *)(lp + OFF_ENTITY), USER_ID_SIZE); U64(me, 0xB8) = 0x1111; U64(me, 0xC0) = 0x2222;  l_lpvt[VT_BODY / 8] = (void *)l_holder; *(void **)lp = l_lpvt; for (int i = 0; i < 59; i++) { l_tick(0, 0); l_frame(50); } printf("D early %d\n", l_steps); for (int i = 0; i < 5; i++) { l_tick(0, 0); l_frame(50); } printf("D first %d dot %d name %s\n", l_steps, l_px[4 * (20 * 64 + 41)], l_id); printf("D quiet %d\n", l_sent);
        for (int i = 0; i < 90; i++) { l_tick(0, 0); l_frame(50); } printf("D still %d\n", l_steps); { int8_t w[LK_WORN], k = -9; int ok = tag_read(l_told + 11, w, &k); printf("D told %d %d reads %d walk %d back %d left %d\n", l_sent, l_freed_, ok, k, !tag_read(l_id + 11, w, &k), l_owner.strong - 1); }
        /* the server sends it back: another copy, the same name. Then three quickly, one after the other */
        static uint8_t copy[0x200]; static char id2[48], wh2[48]; memcpy(copy, l_look, sizeof copy); memcpy(id2, l_id, 48); memcpy(wh2, l_whole, 48); *(void **)copy = wh2; *(void **)(copy + 0x20) = id2; l_ref[0] = copy; for (int i = 0; i < 8; i++) if (*(void **)(l_ready[i] + 0x50) == l_look) *(void **)(l_ready[i] + 0x50) = copy; g_lk.next_read = 1LL << 60; const char *tries[3] = {"Blue", "Red", "Blue"};
        for (int k = 0; k < 3; k++) { int i = 0; for (; tries[k][i]; i++) g_lr.skin[i] = tries[k][i]; g_lr.skin[i] = 0; for (int q = 0; q < 12; q++) { l_tick(0, 0); l_frame(50); } } for (int i = 0; i < 260; i++) { l_tick(0, 0); l_frame(50); } printf("D again %d %d dot %d told %d\n", l_steps, l_ref[0] == copy, l_px[4 * (20 * 64 + 41)], l_sent); g_lr.skin[0] = 0; g_lk.next_read = 1LL << 60; for (int i = 0; i < 20; i++) { l_tick(0, 0); l_frame(50); } printf("D back %d dot %d name %s\n", l_steps, l_px[4 * (20 * 64 + 41)], id2); for (int i = 0; i < 260; i++) { l_tick(0, 0); l_frame(50); } printf("D toldback %d\n", l_sent);
        g_lr.share = 0; g_lr.skin[0] = 'R'; g_lr.skin[1] = 'e'; g_lr.skin[2] = 'd'; g_lr.skin[3] = 0; for (int i = 0; i < 260; i++) { l_tick(0, 0); l_frame(50); } printf("D alone %d %d\n", l_steps, l_sent); printf("D tells %d\n", l_tells);
        /* the server puts the one on again that you came with; twice, and then you choose another one in the Dressing Room */
        g_lr.share = 1; static uint8_t back[3][0x200]; static char id3[3][48]; for (int k = 0; k < 3; k++) { memcpy(back[k], l_look, 0x200); memcpy(id3[k], k < 2 ? "5a1f0c2e-7b3d-4e88-a6c4-90d2b71e53fa.0" : "77777777-7b3d-4e88-a6c4-90d2b71e53fa.0", 39); *(void **)(back[k] + 0x20) = *(void **)back[k] = id3[k]; }
        for (int k = 0; k < 3; k++) { int was = l_steps, told = l_sent; int e = l_entry(l_nameof(l_ref[0])); if (e >= 0) *(int *)(l_ready[e] + 4) = 0; l_clean(); l_ref[0] = back[k]; l_add(back[k], &l_owner); for (int i = 0; i < 300; i++) { l_tick(0, 0); l_frame(50); } printf("D reset%d %d told %d\n", k, l_steps - was, l_sent - told); }
        int worn = 0; for (int i = 0; i < 8; i++) worn += l_readyid[i] != 0xFFFFFFFFu; printf("D left %d of %d thrown %d count %d\n", worn, l_entries, l_old, l_owner.strong); return 0;
    }
    if (!strcmp(t, "tag")) {                                                  /* written and read again; and what is no outfit */
        int bad = 0, wrong = 0; uint32_t h = 7; for (int n = 0; n < 4000; n++) { int8_t a[LK_WORN], b[LK_WORN], w, v; char t[28]; for (int i = 0; i < LK_WORN; i++) { h = h * 1103515245u + 12345u; int m = (int)(h >> 16) % LK_COUNT(0); a[i] = (int8_t)(LK_MODEL(m)->kind == i ? m : -1); } h = h * 1103515245u + 12345u; w = (int8_t)((int)(h >> 16) % (LK_COUNT(2) + 1) - 1); tag_write(t, a, w, h); t[27] = 0; if (!tag_read(t, b, &v) || v != w) bad++; for (int i = 0; i < LK_WORN; i++) bad += a[i] != b[i]; for (int i = 0; i < 27; i++) if (tag_value(t[i]) < 0) bad++;
            int at = (int)(h >> 8) % 22; char c = t[at]; t[at] = c == 'q' ? 'r' : 'q'; if (tag_read(t, b, &v)) wrong++; } int8_t b[LK_WORN], v; printf("D tags %d %d plain %d\n", bad, wrong, tag_read("8-db77-4e35-9bf7-1c64628ea3", b, &v)); return 0;
    }
    if (!strcmp(t, "other")) {                                                /* other <file> <what they have on> <how>: somebody else, three blocks away, drawn together with everybody */
        static uint8_t them[0x1000], look[0x200], *ref[2] = {look, 0}; static float ts[9], tb[8]; static void *tvt[256]; static char id[48] = "5a1f0c2e-7b3d-4e88-a6c4-90d2b71e53fa.0"; int how = atoi(argv[4]);
        l_crowd = 2; l_start(argv[2]); l_skin(); l_see = 0; l_head(); int8_t w[LK_WORN]; for (int i = 0; i < LK_WORN; i++) w[i] = -1; int m = lk_model(argv[3], (int)length(argv[3]), 0); if (m < 0) m = lk_model(argv[3], (int)length(argv[3]), 1); w[LK_MODEL(m)->kind] = (int8_t)m;
        if (how != 1) tag_write(id + 11, w, 8, 99); memcpy(look, l_look, sizeof look); *(void **)(look + 0x20) = id; *(void **)(them + OFF_PLAYER_SKIN) = ref; *(void **)(them + OFF_REGISTRY) = PTR(lp, OFF_REGISTRY); *(uint32_t *)(them + OFF_ENTITY) = 70; *(void **)(them + OFF_STATE) = ts; *(void **)(them + OFF_BOX) = tb; *(void **)(them + OFF_LEVEL) = level; *(void **)them = tvt; tvt[VT_BODY / 8] = (void *)l_holder2; *(void **)l_body[1] = l_bodyvt; *(void **)(l_body[1] + BODY_ACTOR) = them; *(void **)(l_body[1] + BODY_LISTS) = l_ring2[0]; l_ring2[0][0] = (uint8_t *)l_ring2[1]; l_ring2[1][0] = (uint8_t *)l_ring2[0]; l_ring2[1][3] = l_bones[1]; l_ring2[1][4] = l_bones[1] + sizeof l_bones[1];
        for (int i = 0; i < 8; i++) tb[i] = box[i]; tb[0] += 3; tb[3] += 3; for (int i = 0; i < 9; i++) ts[i] = st[i]; ts[0] += 3; ts[3] = ts[0]; ts[4] = ts[1]; ts[5] = ts[2]; put(0, 70, 1); put(1, 70, 1); put(5, 70, 1); *(void **)element(pool(PTR(lp, OFF_REGISTRY), MC_ACTOR_OWNERS), 70, 8) = them; *(int *)element(pool(PTR(lp, OFF_REGISTRY), MC_ACTOR_TYPES), 70, 4) = TYPE_PLAYER; float *bt = (float *)element(pool(PTR(lp, OFF_REGISTRY), HASH_BODY_TURN), 70, 8); bt[0] = bt[1] = 30;
        for (int i = 0; i < 60; i++) { if (i % 3 == 0) l_tick(0, 0); l_frame2(16); } lk_on = 1; printf("D theirs\n"); l_frame2(16); lk_on = 0; printf("D known %d moved %d mine %d walk %d\n", g_tell.n, l_moved(1) > 0, l_moved(0), g_more[0].p.walk); l_say(1);
        put(0, 70, 0); for (int i = 0; i < (int)sizeof them; i++) them[i] = 0xEE; lk_on = 1; printf("D gone\n"); l_frame2(16); lk_on = 0; for (int i = 0; i < 80; i++) { if (i % 3 == 0) l_tick(0, 0); l_frame2(16); } printf("D end %d\n", g_tell.n); return 0;
    }
    if (!strcmp(t, "near")) {                                                 /* near <file>: what flies about you, out of your own eyes; and a setting that is wrong */
        l_start(argv[2]); float *cam = l_eye; l_head(); for (int i = 0; i < 90; i++) l_frame(16); lk_on = 1; printf("D mine\n"); l_frame(16); lk_on = 0; printf("D eyes %d\n", lk_eyes(lp)); float turn[2]; camera_angles(lp, turn); printf("D turn %.2f\n", turn[1]);
        cam[2] += 4; for (int i = 0; i < 20; i++) l_frame(16); printf("D away %d moved %d\n", lk_eyes(lp), l_moved(0) > 0); return 0;
    }
    if (!strcmp(t, "go")) {                                                   /* a walk through standing, walking, running, jumping, sneaking: what is on, and no jumps in between */
        l_start(argv[2]); l_see = 1; float last[24] = {0}, most = 0; int seen_ = 0; for (int i = 0; i < 600; i++) { float fast = i < 100 ? 0 : i < 200 ? .1f : i < 300 ? .28f : 0; ground = !(i >= 320 && i < 400); box[4] = box[1] + (i >= 450 && i < 500 ? 1.5f : 1.8f); if (i % 3 == 0) l_tick(fast, 0); l_frame(16); seen_ |= 1 << (WHO->clip + 1); if (i > 20) for (int k = 0; k < 24; k++) { float d = size_of(WHO->other[k] - last[k]); if (d > most) most = d; } for (int k = 0; k < 24; k++) last[k] = WHO->other[k]; if (i == 475) printf("D sneak %.2f\n", WHO->walk_weight); if (i == 290) printf("D run %d %.2f\n", WHO->clip, WHO->walk_weight); }
        printf("D clips %d most %.1f\n", seen_, most); canuse = 1; left_now = 1; for (int i = 0; i < 30; i++) l_frame(16); float *r = (float *)(l_bones[0] + 12 * BONE + BONE_TURN), *l = (float *)(l_bones[0] + 8 * BONE + BONE_TURN); printf("D hit %.2f %.2f\n", r[0], l[0]); left_now = 0; return 0;
    }
    if (!strcmp(t, "eyes")) {                                                 /* your own eyes: the arm, and what it holds, are the game's */
        l_start(argv[2]); l_head(); l_frame(16); g_lk.camera = 0; l_moving = 2; int n = 0; for (int i = 0; i < 40; i++) { l_frame(16); n += l_moved(0); } printf("D own %d weight %.2f\n", n, WHO->walk_weight);
        lk_on = 1; printf("D words\n"); l_frame(16); lk_on = 0; printf("D told %s", g_lk.status); for (int i = 0; i < 1000; i++) l_frame(16); lk_on = 1; printf("D later\n"); l_frame(16); lk_on = 0; printf("D end\n");
        lk_play(0); for (int i = 0; i < 40; i++) { l_frame(16); n += l_moved(0); } printf("D emote %d on %d\n", n, g_lk.emote); l_see = 1; for (int i = 0; i < 3; i++) l_frame(16); printf("D behind %d\n", l_moved(0) > 0); l_see = 0; l_frame(16); n = l_moved(0); l_frame(16); printf("D back %d %d\n", n, l_moved(0));
        l_see = 1; for (int i = 0; i < 300; i++) l_frame(16); printf("D told2 %s", g_lk.status); return 0;
    }
    return 9;
}
int pid('''


def program(folder):
    src = tb.HARNESS.replace("    return 9;\n}\nint pid(", MAIN); at = src.index("static void ask_(int what, int v)"); src = src[:at] + DECL + src[at:]
    src = src.replace("const char *e = \"build_place.txt\";", "extern char *l_text(const char *, int *), l_saved_[]; int got_ = -1; char *own_ = l_text(name, &got_); if (own_) { if (got_ >= 0) { if (writing) return 0; for (int q = 0; q < got_ && q < size; q++) text[q] = own_[q]; return got_; } if (writing) { int q = 0; for (; q < size && q < 2390; q++) l_saved_[q] = own_[q] = text[q]; own_[q] = l_saved_[q] = 0; return q; } int q = 0; while (own_[q] && q < size) { text[q] = own_[q]; q++; } return q; } const char *e = \"build_place.txt\";")
    src = src.replace("int pid(", 'extern RoomSkins l_room_skins; extern int l_room_has; char *l_text(const char *name, int *n) { int k = (int)length(name); if (ends(name, k, "locker_skins.bin") && l_room_has) { *n = 16 + 2 * (int)sizeof(RoomSkin); return (char *)&l_room_skins; } return ends(name, k, "locker.txt") && !ends(name, k, "Logs\\\\locker.txt") ? l_file : 0; }\nint pid(', 1)
    exe = folder / "locker.exe"; (folder / "l.c").write_text(src, encoding="utf-8")
    subprocess.run(["gcc", "-O2", "-w", "-fno-builtin", "-I", str(ROOT), "-o", str(exe), str(folder / "l.c"), "-Wl,--allow-multiple-definition"], check=True); return exe


BONES = {kit.BODY: "body", kit.HEAD: "head", kit.RARM: "rightArm", kit.LARM: "leftArm", kit.RLEG: "rightLeg", kit.LLEG: "leftLeg"}


def bones_of(out):
    return {m[0]: list(map(float, m[1].split())) for m in re.findall(r"^B (\S+) (.*)$", out, re.M)}


def on_bone(m, joint, p):
    """A place on the straight body, moved by a bone of the game: back in our own way of counting."""
    q = (p[0] - joint[0], -(p[1] - joint[1]), -(p[2] - joint[2])); v = [sum(q[c] * m[4 * c + r] for c in range(3)) + m[12 + r] for r in range(3)]
    return [v[0], 24 - v[1], -v[2]]


def worst(out, pose, skip=()):
    b, want, most = bones_of(out), kit.body(pose), 0.0
    for bone, name in BONES.items():
        if name in skip: continue
        j = kit.JOINT[bone]
        for d in ((0, 0, 0), (3, -7, 2), (-2, 4, -3)):
            p = [j[k] + d[k] for k in range(3)]
            most = max(most, math.dist(on_bone(b[name], j, p), kit.put(want[bone], p)))
    return most


def pieces(m, base, t):
    """Every small flat piece of a model, by its four corners, in the order the packed data has them."""
    joint = (0, 24, 0) if m.bone == kit.HEAD else (0, 0, 0)
    for twice in ((1, -1) if m.twice else (1,)):
        places = {}
        for p in m.parts:
            w = kit.moved(p, t)
            if p.parent: w = kit.mul(places[id(p.parent)], w)
            places[id(p)] = w
            for s, d, a0, b0, a1, b1, c in p.flat:
                for face in ((4, 5) if s == 6 else (s,)):
                    ax = face // 2; a, b = [k for k in range(3) if k != ax]; pts = []
                    for i, j in ((a0, b0), (a1, b0), (a1, b1), (a0, b1)):
                        q = [0, 0, 0]; q[ax], q[a], q[b] = d + (s == 6 and face == 5), i, j
                        q = kit.put(w, [p.origin[k] + (p.low[k] + q[k]) * p.px for k in range(3)])
                        pts.append(kit.put(base, [q[0] * twice + joint[0], q[1] + joint[1], q[2] + joint[2]]))
                    yield pts, twice


def real_sums():
    """game + 0x2F4A6D0, run as it is in the game's file, against the sums this test uses."""
    from unicorn import Uc, UC_ARCH_X86, UC_MODE_64, UC_HOOK_MEM_UNMAPPED
    from unicorn.x86_const import UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_R8, UC_X86_REG_RSP
    f = open(GAME, "rb"); head = f.read(0x1000); pe = struct.unpack_from("<I", head, 60)[0]; n = struct.unpack_from("<H", head, pe + 6)[0]; o = pe + 24 + struct.unpack_from("<H", head, pe + 20)[0]; secs = [struct.unpack_from("<4I", head, o + 40 * i + 8) for i in range(n)]
    def page(rva):
        for vs, va, rs, ro in secs:
            if va <= rva < va + max(vs, rs): f.seek(ro + rva - va); return (f.read(min(0x1000, max(0, rs - (rva - va)))) + bytes(0x1000))[:0x1000]
        return bytes(0x1000)
    u = Uc(UC_ARCH_X86, UC_MODE_64); base = 0x140000000; u.mem_map(0x10000, 0x10000); u.mem_map(0x50000, 0x1000)
    def missing(uc, kind, at, n, v, _): uc.mem_map(at & ~0xFFF, 0x1000); uc.mem_write(at & ~0xFFF, page((at & ~0xFFF) - base)); return True
    u.hook_add(UC_HOOK_MEM_UNMAPPED, missing); rng, most = random.Random(5), 0.0
    for _ in range(60):
        place, turn = [rng.uniform(-20, 20) for _ in range(3)], [rng.uniform(-400, 400) for _ in range(3)]; up = kit.rot([rng.uniform(-180, 180) for _ in range(3)]); shift = [rng.uniform(-9, 9) for _ in range(3)]
        m = [up[r][c] if r < 3 else 0.0 for c in range(3) for r in range(4)] + shift + [1.0]
        bone = bytearray(0xF0); struct.pack_into("<9f", bone, 0x80, *place, *turn, 1, 1, 1); u.mem_write(0x10000, bytes(bone)); u.mem_write(0x10400, struct.pack("<16f", *m))
        u.mem_write(0x1F000, struct.pack("<Q", 0x50000)); u.reg_write(UC_X86_REG_RCX, 0x10000); u.reg_write(UC_X86_REG_RDX, 0); u.reg_write(UC_X86_REG_R8, 0x10400); u.reg_write(UC_X86_REG_RSP, 0x1F000)
        u.emu_start(base + 0x2F4A6D0, 0x50000, count=3000); got = struct.unpack("<16f", u.mem_read(0x10040, 64))
        want = [list(m[4 * c:4 * c + 4]) for c in range(4)]; want[3] = [want[3][k] + place[0] * want[0][k] - place[1] * want[1][k] + place[2] * want[2][k] for k in range(4)]; r = kit.rot(turn)
        want[:3] = [[sum(r[k][c] * want[k][i] for k in range(3)) for i in range(4)] for c in range(3)]
        most = max(most, max(abs(a - b) for a, b in zip(got, sum(want, []))))
    return most


def main():
    bad = []
    def check(what, ok, detail=""):
        print(("ok    " if ok else "WRONG ") + what + ("" if ok else f"  {str(detail)[:900]}"), flush=True); bad.append(what) if not ok else None
    data, sizes = pack.pack()
    check("the packed data is up to date", data == (ROOT.parent / "launcher/assets/locker.bin").read_bytes(), "run locker_26_71.py")
    names = [m.name for m in models.MODELS]; check("names are short and differ", len(set(names)) == len(names) and all(len(n.encode()) < 22 for n in names + [e["name"] for e in moves.EMOTES] + [w["name"] for w in moves.WALKS]), names)
    if GAME.exists(): most = real_sums(); check("the sums of the game for a bone are the ones used here", most < 0.02, most)
    with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(8) as pool:
        t = Path(t); exe = program(t)
        def play(*a):
            r = subprocess.run([str(exe), *map(str, a)], capture_output=True, text=True, timeout=60); return r.stdout + ("" if r.returncode == 0 else f"\nCRASH {r.returncode & 0xFFFFFFFF:#x}")
        said = lambda o, k: (lambda m: m.group(1).split() if m else ["?"])(re.search(rf"^D {k}\b ?(.*)$", o, re.M))
        empty = "YORUNE LOCKER 1|key 71|camera 1"
        rng = random.Random(3); jobs = []
        for i, e in enumerate(moves.EMOTES):
            for n in range(3):
                ms = int(rng.uniform(0, e["length"]) * 1000 * (1 if not e["flags"] & 1 else 2.5)); jobs.append((e, ms, pool.submit(play, "play", empty, i, ms)))
        off = [(e["name"], ms, round(d, 3)) for e, ms, j in jobs for d in [worst(j.result(), sheet.at_time(e["keys"], e["length"], ms / 1000, e["flags"] & 1))] if d > 0.25 or "CRASH" in j.result()]
        check(f"{len(moves.EMOTES)} emotes: every limb is where the preview has it", not off, off)
        check("nobody else moves", all(said(j.result(), "other") == ["0"] for _, _, j in jobs), "")
        jobs = [(w, c, k, n, d, pool.submit(play, "walk", empty, i, c, int(d * 1000))) for i, w in enumerate(moves.WALKS) for c, (k, n) in enumerate(w["clips"]) for d in (0.0, n * 0.37)]
        off = []
        for w, c, k, n, d, j in jobs:
            dist = worst(j.result(), sheet.at_time(k, n, int(d * 1000) / 1000), skip=("head",))
            if dist > 0.25: off.append((w["name"], c, d, round(dist, 3)))
        check(f"{len(moves.WALKS)} ways to move: every limb as well", not off, off)
        # what is worn
        kinds = ["wings", "head", "back", "tail", "face", "hands", "feet"]; jobs = []
        for m in models.MODELS:
            if m.kind in kinds: e = rng.choice([-1, 6, 9]); jobs.append((m, e, pool.submit(play, "wear", empty + f"|{m.kind} {m.name}", e, 620, rng.choice([0, 1]))))
        off, hidden = [], []
        for m, e, j in jobs:
            out = j.result(); menu = out.index("D menu") if "D menu" in out else len(out); got = [list(map(float, l.split()[1:])) for l in out[:menu].splitlines() if l.startswith("P ")]
            hidden += [m.name] * ("P " in out[menu:])
            pose = sheet.at_time(moves.EMOTES[e]["keys"], moves.EMOTES[e]["length"], .62, moves.EMOTES[e]["flags"] & 1) if e >= 0 else None
            both = {1: m.bone, -1: kit.OTHER.get(m.bone, m.bone)}; all_b = bones_of(out); j = kit.JOINT[m.bone]; u = .9375 / 16; a = math.radians(150)
            def world(p):
                x, y, z = p[0] * u, p[1] * u, p[2] * u; yaw = math.radians(30); return [x * math.cos(yaw) - z * math.sin(yaw) + .5 - 3, y, x * math.sin(yaw) + z * math.cos(yaw) + .5 + 4]
            want = [[on_bone(all_b[BONES[both[s]]], kit.JOINT[both[s]], p) for p in pts] for pts, s in pieces(m, (kit.rot((0, 0, 0)), [0, 0, 0]), .62)]
            # heights: taken from the lowest drawn place, the made-up ground is somewhere
            w2 = [[world(p) for p in pts] for pts in want]
            key = lambda q: tuple(round(sum(p[k] for p in q) / 4, 2) for k in (0, 2))
            have = {}
            for g in got: q = [g[3 * i:3 * i + 3] for i in range(4)]; have.setdefault(key(q), []).append(q)
            facing = lambda q: True
            found = near = 0; lift = None
            pool_ = [(sum(p[0] for p in q) / 4, sum(p[1] for p in q) / 4, sum(p[2] for p in q) / 4) for q in ([g[3 * i:3 * i + 3] for i in range(4)] for g in got)]; aim = [tuple(sum(p[k] for p in q) / 4 for k in range(3)) for q in w2]
            if not got: off.append((m.name, e, "nothing drawn")); continue
            lift = round(max(p[1] for p in pool_) - max(p[1] for p in aim), 0); lift = min((abs(sum(1 for p in pool_[:60] if min(math.dist((p[0], p[1] - s, p[2]), q) for q in aim) < .02) - 60), s) for s in [lift - 1, lift, lift + 1])[1]
            miss = sum(1 for p in pool_ if min(abs(p[0] - q[0]) + abs(p[1] - lift - q[1]) + abs(p[2] - q[2]) for q in aim) > .03)
            if miss or not .2 < len(got) / len(aim) < .75: off.append((m.name, e, miss, len(got), len(aim)))
        check(f"{len(jobs)} things to wear sit where the preview has them, on a moving body", not off, off); check("none of them in menus, or when you look out of your own eyes", not hidden, hidden)
        # out of your own eyes, and with something in the hand
        out = play("eyes", empty.replace("camera 1", "camera 0") + "|wings Angel wings|walk Catwalk"); check("out of your own eyes your hand stays the game's, also during an emote", said(out, "own") == ["0", "weight", "1.00"] and said(out, "emote") == ["0", "on", "0"], out[-600:])
        check("the change of the view counts at once, both ways", said(out, "behind") == ["1"] and said(out, "back") == ["0", "0"], out[-300:])
        part = lambda a, b: out[out.index(a):out.index(b)]; check("it says how to see yourself, for a moment", "Press F5 to see yourself" in part("D words", "D told") and "Press G for emotes" in out and "W " not in part("D later", "D end"), out[:900])
        check("locker_status.txt says what is drawn", said(out, "told")[:4] == ["view", "0", "worn", "1"] and re.match(r"view 1 worn 1 bones 17 place 1 pieces [1-9]", " ".join(said(out, "told2"))), (said(out, "told"), said(out, "told2")))
        # the Locker inside the game
        out = play("room", empty + "|emote1 Floss|emote2 Dab|walk Catwalk", 2, 150, 130, 1); check("a click left of the wheel opens the Locker", said(out, "button") == ["1"] and said(out, "inside") == ["1", "open", "1"], out[-400:])
        picked = out[out.index("D picked"):]; wings = [m.name for m in models.MODELS if m.kind == "wings"]; i = int(said(out, "over")[0])
        check("a click puts it on, and into the file", i >= 0 and f"wings {wings[i]}" in picked and "emote1 Floss" in picked and "walk Catwalk" in picked, picked[:300])
        down = play("room", empty, 0, 200, 200, 1); check("the scroll wheel goes down the list, and stops at its end", said(down, "top") == ["1"] and 3 <= int(said(down, "bottom")[0]) < 30 and said(down, "bottom")[2] == "0", (said(down, "top"), said(down, "bottom"))); check("the emote key shuts it and plays nothing", said(out, "shut") == ["0", "0", "emote", "-1"], said(out, "shut"))
        out = play("room", empty + "|emote1 Floss|emote2 Dab", 0, 200, 200, 1); i = int(said(out, "over")[0]); names = [e["name"] for e in moves.EMOTES]; check("an emote goes to the chosen place on the wheel", i >= 0 and f"emote1 {names[i]}" in out[out.index("D picked"):], out[out.index("D picked"):][:300])
        out = play("room", empty, 1, 200, 130, 1); check("your skins are there", said(out, "over") [2] == "3" and "From the game" in out and " Red" in out and " Blue" in out, said(out, "over"))
        sizes = [(w, h) for w, h in ((427, 240), (480, 270), (640, 360), (960, 540), (320, 240))]; broken = []
        for w, h in sizes:
            for p in range(12):
                o = play("room", empty + "|pet Ghost|aura Hearts", p, 2, 2, 1, w, h); pic = o[o.index("D picture"):o.index("D chosen")] if "D chosen" in o else ""
                off = [l for l in pic.splitlines() if l.startswith("T ") and not all(-1 <= v <= m + 1 for v, m in zip(map(float, l.split()[1:10]), (w, h, 1e9) * 3))]
                if "CRASH" in o or "BROKEN" in o or len(pic) < 20000 or len(off) > 12: broken.append((w, h, p, len(off), len(pic)))
        check("every part of it, at five sizes of the screen: nothing leaves the screen", not broken, broken)
        out = play("skin", empty + "|skin Red"); check("another skin: let go, made, put on, once; and your own comes back", "WRONG" not in out and said(out, "early") == ["0"] and said(out, "first")[:3] == ["3", "dot", "200"] and said(out, "still") == ["3"] and said(out, "back")[0] == "15" and said(out, "back")[2] == "142" and said(out, "first")[4] != said(out, "back")[4] != "5a1f0c2e-7b3d-4e88-a6c4-90d2b71e53fa.0", out)
        check("the others are told once it has been on for a moment, with your id, and nothing is kept", said(out, "quiet") == ["0"] and said(out, "told") == ["1", "22", "reads", "1", "walk", "-1", "back", "1", "left", "1"], (said(out, "quiet"), said(out, "told")))
        check("it may come back from the server as a copy; three in a row are told once", said(out, "again") == ["12", "1", "dot", "40", "told", "2"] and said(out, "toldback") == ["3"], (said(out, "again"), said(out, "toldback")))
        check("each time you are told when the new look is ready, by its name: or you would be purple", said(out, "tells") == [str(int(said(out, "alone")[0]) // 3)], said(out, "tells"))
        check("the server puts the first one on again: yours comes back, and the others are told; one you choose in the Dressing Room stays", said(out, "reset0") == ["3", "told", "1"] and said(out, "reset1") == ["3", "told", "1"] and said(out, "reset2")[0] == "0", (said(out, "reset0"), said(out, "reset1"), said(out, "reset2")))
        check("every new skin has a picture of its own, and the old ones are thrown away", said(out, "left")[0] == "1" and int(said(out, "left")[4]) == int(said(out, "left")[2]) - 1 and said(out, "left")[6] == "2", said(out, "left"))
        check("with the switch off it stays with you", said(out, "alone") == ["18", "3"], said(out, "alone"))
        # the others
        out = play("tag", empty); check("an outfit is written into the name of a skin and read again; anything else is not taken for one", said(out, "tags") == ["0", "0", "plain", "0"], said(out, "tags"))
        for name, kind in (("Dragon wings", "wings"), ("Golden crown", "head")):
            out = play("other", empty, name, 0); theirs = [list(map(float, l.split()[1:13])) for l in out[out.index("D theirs"):out.index("D known")].splitlines() if l.startswith("P ")] if "D known" in out else []
            mine = [list(map(float, l.split()[1:13])) for l in play("wear", empty + f"|{kind} {name}", -1, 0, 1, 1, 2).split("D menu")[0].splitlines() if l.startswith("P ")]
            x = [sum(q[0::3]) / 4 for q in theirs] or [0]; check(f"another player's {name}: on them, and they walk their way, without touching you", said(out, "known") == ["1", "moved", "1", "mine", "0", "walk", "8"] and len(theirs) > 60 and 1.2 < sum(x) / len(x) < 4.8 and abs(len(theirs) - len(mine)) < len(mine) * .5, (said(out, "known"), len(theirs), len(mine), sum(x) / len(x)))
            check("who leaves takes it along", "P " not in out[out.index("D gone"):] and said(out, "end") == ["0"] and "CRASH" not in out, out[-200:])
        out = play("other", empty, "Golden crown", 1); check("a player without Yorune has nothing on", said(out, "known")[:4] == ["0", "moved", "0", "mine"] and "P " not in out, said(out, "known"))
        # seen from outside the game draws everybody in one go
        for how, why in ((1, "with something in the hand"), (2, "with empty hands")):
            off = [(e["name"], round(d, 2)) for i, e in enumerate(moves.EMOTES) if i % 7 == how for o in [play("play", empty, i, 400, how)] for d in [worst(o, sheet.at_time(e["keys"], e["length"], .4, e["flags"] & 1))] if d > .25 or "CRASH" in o or "WRONG" in o or said(o, "other") != ["0"]]
            check(f"drawn together with everybody else, {why}: the emotes are there, and only on you", not off, off)
            pair = [[list(map(float, l.split()[1:13])) for l in play("wear", empty + "|wings Angel wings|head Golden crown|tail Nemu's cat tail", 6, 620, 1, 1, c).split("D menu")[0].splitlines() if l.startswith("P ")] for c in (0, how)]
            far = max((min(max(abs(x - y) for x, y in zip(p, q)) for q in pair[0]) for p in pair[1]), default=9); check(f"... and {why} what you wear sits in the same place", pair[1] and abs(len(pair[0]) - len(pair[1])) < 12 and far < .03, (len(pair[0]), len(pair[1]), far))
        out = play("near", empty + "|aura Snowfall|pet Ghost|wings Angel wings|walk Catwalk"); check("out of your own eyes there is nothing: no pet, no snow", said(out, "eyes") == ["1"] and "P " not in part("D mine", "D eyes"), out[:300])
        still = said(play("shake", empty + "|walk Gorilla|head Golden crown"), "shake"); check("the head keeps still when the game leaves the bones as they were", float(still[0]) < .1 and float(still[1]) > 1, still)
        check("a camera far behind you counts as third person, whatever the setting says", said(out, "away") == ["0", "moved", "1"], said(out, "away"))
        three = [[l for l in play("wear", empty + "|wings Angel wings|head Golden crown|walk Catwalk", 6, 620, rel, hold).split("D menu")[0].splitlines() if l.startswith("P ")] for rel in (0, 1) for hold in (0, 1, 2)]
        check("what you hold moves nothing of what you wear", three[0] and three[0] == three[1] == three[2] and three[3] and three[3] == three[4] == three[5], [len(x) for x in three])
        out = play("wear", empty + "|aura Hearts|pet Slime", 11, 900, 1); n = int(said(out, "quads")[0]); check("little pictures, a pet, and what comes with an emote", n > 120, out[-300:])
        # the wheel
        full = empty + "|emote1 Take the L|emote2 Floss|emote3 Dab|emote4 Wave|emote5 Backflip|emote6 Griddy|emote7 Sleep|emote8 Nothing like it|emote11 Splits|emote16 Hula|emote17 Dab"
        out = play("wheel", full); emote = [e["name"] for e in moves.EMOTES].index
        check("the mouse is taken from the game itself", "WRONG ONE" not in out, out[-200:]); check("the key opens the wheel, clicks stay out of the game, and something is picked at once", said(out, "open") == ["1", "mouse", "1", "at", "0"], said(out, "open"))
        check("the game takes the mouse back in every picture, and so does the wheel", said(out, "freed") == ["10", "still", "1"] and said(out, "before") == ["0"], said(out, "freed"))
        check("every slot can be pointed at, an empty one and the middle cannot", [said(out, f"at {i}") for i in range(8)] == [[str(i if i < 7 else -1)] for i in range(8)] and said(out, "middle") == ["-1"], [said(out, f"at {i}") for i in range(8)])
        check("a right click turns to the second page, and back", said(out, "turned") == ["8", "10"] and said(out, "second") == ["15", "slots", str(emote("Hula")), str(emote("Splits"))], (said(out, "turned"), said(out, "second")))
        check("letting go plays it, seen from the front", said(out, "chosen") == [str(emote("Dab")), "slot", str(emote("Dab")), "caught", "1", "view", "2", "open", "0"], said(out, "chosen"))
        check("a tap leaves it open, at the last one", said(out, "stays") == ["1", "at", "2"] and said(out, "closed") == ["0"], said(out, "stays"))
        check("the scroll wheel goes through all of them, over both pages and round", said(out, "notches") == "3 4 5 6 10 15 0 1 2".split() and said(out, "up") == "1 0 15".split() and said(out, "quick") == ["1", "page", "0"], (said(out, "notches"), said(out, "up"), said(out, "quick")))
        check("a moving mouse points again, a notch goes on from there", said(out, "points") == ["4"] and said(out, "scrolls") == ["5"], (said(out, "points"), said(out, "scrolls")))
        check("a click plays it, and it goes on", said(out, "clicked") == [str(emote("Griddy")), "open", "0", "view", "2"] and said(out, "goeson") == [str(emote("Griddy")), "0"], (said(out, "clicked"), said(out, "goeson")))
        check("the key a second time takes what is picked", said(out, "last") == ["1", "5"] and said(out, "pressed") == [str(emote("Griddy")), "open", "0"], (said(out, "last"), said(out, "pressed")))
        check("Esc shuts it and leaves the mouse to the game's screen", said(out, "esc") == ["0", "emote", "-1", "caught", "0"], said(out, "esc"))
        check("it plays, and only on you", said(out, "playing")[2:5] == ["1", "other", "0"], said(out, "playing")); check("walking ends it and the view comes back", said(out, "walked") == ["1", "view", "0"], said(out, "walked"))
        check("afterwards every bone is the game's again", said(out, "start")[-1] == "0" and said(out, "after") == ["-1", "moved", "0"], said(out, "after"))
        check("a tap while one plays ends it", said(out, "tapagain") == ["1", "open", "0", "view", "0"], said(out, "tapagain")); check("not while typing, and a screen closes the wheel", said(out, "chat") == ["0"] and said(out, "screen") == ["0"], out[-400:])
        check("one that is not a dance ends by itself", said(out, "once") == ["-1", "moved", "0", "view", "0"], said(out, "once")); check("a view you picked yourself stays", said(out, "own") == ["view", "1"], said(out, "own")); check("a hit ends it", said(out, "hurt") == ["1"], said(out, "hurt"))
        check("without a file there are eight emotes", said(play("wheel", ""), "chosen")[0] == "2", said(play("wheel", ""), "chosen"))
        for w in moves.WALKS:
            out = play("go", empty + f"|walk {w['name']}"); sneak, run, clips, hit = said(out, "sneak"), said(out, "run"), said(out, "clips"), said(out, "hit")
            ok = float(sneak[0]) == 0 and run == ["2", "1.00"] and int(clips[0]) == 31 and float(clips[2]) < 30 and abs(float(hit[0])) < .01; check(f"{w['name']}: stands, walks, runs, jumps, without a jerk; not while sneaking, and the hand that hits is free", ok, (sneak, run, clips, hit))
        if len(sys.argv) > 1: picture(Path(sys.argv[1]), play("wheel", full, 1), play("wear", empty + "|wings Dragon wings|head Golden crown|tail Nemu's cat tail|pet Little Nemu|aura Hearts", 18, 300, 1))
        if len(sys.argv) > 1:
            for p, n in ((0, "emotes"), (1, "skins"), (2, "wings"), (4, "back"), (11, "moves"), (7, "pet"), (6, "aura"), (9, "hands")): screen(Path(sys.argv[1]) / f"room_{n}.png", play("room", full + "|wings Dragon wings|head Golden crown|tail Nemu's cat tail|pet Little Nemu|walk Catwalk", p, 250, 190, 1))
            screen(Path(sys.argv[1]) / "wheel2.png", play("room", full + "|wings Dragon wings|head Golden crown|tail Nemu's cat tail", 0, 0, 0, 0))
    print("\n" + ("everything is right" if not bad else f"{len(bad)} wrong")); return bool(bad)


def screen(file, said):
    from PIL import Image, ImageDraw
    k = 2.5; img = Image.new("RGB", (int(640 * k), int(360 * k)), (120, 160, 110)); d = ImageDraw.Draw(img, "RGBA")
    for l in said[said.index("D picture"):said.index("D chosen")].splitlines():
        p = l.split()
        if l.startswith("T "): v = list(map(float, p[1:])); d.polygon([(v[i] * k, v[i + 1] * k) for i in (0, 3, 6)], tuple(int(max(0, min(1, c)) * 255) for c in v[9:13]))
        if l.startswith("W "): d.text((float(p[1]) * k, float(p[2]) * k), " ".join(p[7:]), tuple(int(float(c) * 255) for c in p[4:7]), font_size=int(float(p[3]) * 8.5 * k))
    img.save(file)


def picture(folder, wheel, worn):
    from PIL import Image, ImageDraw
    folder.mkdir(exist_ok=True); k = 3; img = Image.new("RGB", (640 * k, 360 * k), (120, 160, 110)); d = ImageDraw.Draw(img, "RGBA")
    for l in wheel[wheel.index("D picture"):].splitlines():
        p = l.split()
        if l.startswith("T "): v = list(map(float, p[1:])); d.polygon([(v[i] * k, v[i + 1] * k) for i in (0, 3, 6)], tuple(int(max(0, min(1, c)) * 255) for c in v[9:13]))
        if l.startswith("W "): d.text((float(p[1]) * k, float(p[2]) * k), " ".join(p[7:]), tuple(int(float(c) * 255) for c in p[4:7]), font_size=int(float(p[3]) * 8.5 * k))
        if l.startswith("D chosen"): break
    img.save(folder / "wheel.png")
    img = Image.new("RGB", (900, 900), (150, 190, 235)); d = ImageDraw.Draw(img, "RGBA")
    quads = [list(map(float, l.split()[1:])) for l in worn[:worn.index("D menu")].splitlines() if l.startswith("P ")]
    f = [-2.5, 0, 4.5]; n = math.hypot(f[0], f[2]); f = [f[0] / n, 0, f[2] / n]; r = [-f[2], 0, f[0]]; mid = sum(q[1] for q in quads) / len(quads)
    for q in quads:
        pts = []
        for i in range(4): x, y, z = q[3 * i:3 * i + 3]; w = x * f[0] + z * f[2]; pts.append((450 + (x * r[0] + z * r[2]) / w * 1500, 450 - (y - mid) / w * 1500))
        d.polygon(pts, tuple(int(max(0, min(1, c)) * 255) for c in q[12:16]))
    img.save(folder / "worn.png")


if __name__ == "__main__": sys.exit(main())
