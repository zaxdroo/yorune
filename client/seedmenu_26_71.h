/*
 * The Seed tab of the in-game menu: which structures are near, where they are, and "Take me there".
 *
 * It is built as an object of its own (build_menu.sh) and lies in its own place, because the menu's block is full. So it calls the
 * menu only through SeedUi, and the game only through bots_seed (yorune_bots_26_71.c): in here there is nothing but arithmetic
 * and drawing. The rules for the structures are in seedmath_26_71.h.
 */
#ifndef SEEDMENU_H
#define SEEDMENU_H
#include <stdint.h>

typedef struct { float r, g, b, a; } SeedColor;
typedef struct {
    float mx, my, dt;
    int wheel;
    uint8_t click, mc, ink, busy;                                            /* busy: something is being dragged */
    SeedColor text, dim, muted, accent, line;
    void (*rect)(float, float, float, float, const SeedColor *);
    void (*box)(float x, float y, float w, float h, int state, float alpha);  /* a cell: 0 = plain, 1 = under the mouse, 2 = chosen */
    void (*say)(float x, float y, float room, const char *s, const SeedColor *, float size);
    float (*wide)(const char *s, float size);
    float (*high)(float size);
    int (*button)(float x, float y, float w, float h, const char *s, int on, float size, float y0, float y1, float alpha);
    void (*bar)(float x, float y, float h, float at, float most, float all, float alpha);
    const char *(*tr)(const char *);
    void (*tip)(const char *);
    void (*toast)(const char *);
    int64_t (*now)(void);
    /* for the Build page; any of them may be missing */
    void (*item)(const char *name, float x, float y, float alpha);            /* the icon of an item, 16 wide */
    int (*label)(const char *name, char *out, int cap);                       /* its name in your language */
    void (*give)(const char *name, int count);
} SeedUi;
void build_page(SeedUi *u, float x, float y, float w, float h, float tsz, float alpha);
void *bots_build(int what, const void *more);
void seed_page(SeedUi *u, float x, float y, float w, float h, float tsz, float alpha);

/* what the bot's part answers; the same as there */
/* what the way takes and what of that is there: trip_26_71.h, SeedNeeds. short_of: 1 a pickaxe, 2 it lies in the bag, 3 it will break before that, 4 food */
typedef struct { int ready, sure, creative, dig, picks, in_bag, uses, hunger, food, hungry, minutes, short_of; } SeedWay;
typedef struct { uint64_t seed; int has_seed, dim, x, y, z, going; char status[48]; SeedWay needs; } SeedFacts;
typedef struct { int32_t x, y, z, flat, loot, gentle; char name[28]; int32_t shelter, anyway; } SeedGoal;
void *bots_seed(int what, const void *more);

#ifdef SEED_PAGE
#include "seedmath_26_71.h"
#include "structure_icons_26_71.h"
#include "buildfacts_26_71.h"

#define KEPT 14                                                               /* the nearest ones of each kind */
#define ROW_L 17.0f
#define ROW_R 21.0f
typedef struct { int32_t x, z; int16_t y; uint8_t sure, kind; int64_t far; } Found;
typedef struct { int gx, gz, ring, at, done, n; Found f[KEPT]; } Hunt;

/* names, 20 letters each: no pointers in here */
static const char g_kind_name[S_KINDS][20] = {"Village", "Pillager Outpost", "Desert Pyramid", "Jungle Temple", "Witch Hut", "Igloo", "Ocean Monument", "Woodland Mansion", "Shipwreck",
    "Ocean Ruins", "Buried Treasure", "Ruined Portal", "Mineshaft", "Stronghold", "Ancient City", "Trial Chambers", "Trail Ruins", "Abandoned Camp",
    "Nether Fortress", "Bastion Remnant", "Ruined Portal", "End City"};
static const uint8_t g_order[3][18] = {{S_VILLAGE, S_STRONGHOLD, S_CITY, S_TRIAL, S_MANSION, S_MONUMENT, S_OUTPOST, S_PYRAMID, S_JUNGLE, S_HUT, S_IGLOO, S_MINESHAFT, S_PORTAL, S_SHIPWRECK, S_TREASURE, S_RUIN, S_TRAIL, S_CAMP},
    {S_FORTRESS, S_BASTION, S_HELLPORTAL}, {S_ENDCITY}};
static const uint8_t g_many[3] = {18, 3, 1};
/* about how high they lie; 127 = on the ground */
static const int8_t g_height[S_KINDS] = {127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 20, -10, -45, -28, 127, 127, 62, 45, 40, 127};

static struct {
    World *w;
    Holds holds;
    int asked, dim, seen_dim, on_x, on_z, no_loot, no_walls, has_pick;
    uint32_t want[3];                                                        /* the kinds that are switched on, for each dimension */
    Hunt hunt[S_KINDS];
    Found pick;
    float left, left_to, right, right_to;
    char seed[24];
} g_seed;

static float sq(float v) { __asm__("sqrtss %1, %0" : "=x"(v) : "x"(v)); return v; }
static int put_s(char *out, int at, int cap, const char *s) { while (*s && at + 1 < cap) out[at++] = *s++; out[at] = 0; return at; }
static int put_i(char *out, int at, int cap, int64_t v) {
    char d[24];
    int n = 0;
    uint64_t u = v < 0 ? 0 - (uint64_t)v : (uint64_t)v;
    do { d[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (v < 0) d[n++] = '-';
    while (n && at + 1 < cap) out[at++] = d[--n];
    out[at] = 0;
    return at;
}

/* ---- looking for them ------------------------------------------------------------------------------------------------- */

static void hunt_start(int kind) {
    Hunt *h = &g_seed.hunt[kind];
    int s = g_rule[kind].spacing;
    h->gx = grid_of(grid_of(g_seed.on_x, 16), s);
    h->gz = grid_of(grid_of(g_seed.on_z, 16), s);
    h->ring = h->at = h->done = h->n = 0;
}
static void hunts_start(void) { for (int i = 0; i < S_KINDS; i++) hunt_start(i); }

static void keep(int kind, Spot c, int sure) {
    Hunt *h = &g_seed.hunt[kind];
    Found f;
    int64_t dx, dz;
    f.x = c.x * 16 + 8; f.z = c.z * 16 + 8;
    dx = f.x - g_seed.on_x; dz = f.z - g_seed.on_z;
    f.far = dx * dx + dz * dz; f.sure = (uint8_t)sure; f.kind = (uint8_t)kind; f.y = g_height[kind];
    if (h->n == KEPT && h->f[KEPT - 1].far <= f.far) return;
    if (f.y == 127 && g_rule[kind].dim == 0) { int high; biome_at(g_seed.w, f.x >> 2, AT_SURFACE, f.z >> 2, &high); f.y = (int16_t)(high < 63 ? 63 : high); }
    else if (f.y == 127) f.y = 62;
    int i = h->n < KEPT ? h->n++ : KEPT - 1;
    for (; i > 0 && h->f[i - 1].far > f.far; i--) h->f[i] = h->f[i - 1];
    h->f[i] = f;
}

/* One square of its grid further out, ring by ring. 1 = there is nothing more to look for. */
static int hunt_step(int kind) {
    Hunt *h = &g_seed.hunt[kind];
    int s = g_rule[kind].spacing, most = kind == S_MINESHAFT ? 1600 : kind == S_TREASURE ? 3200 : 16000;
    if (h->done) return 1;
    if (kind == S_STRONGHOLD && !h->ring && !h->at) {                        /* the first three hang on the villages */
        if (!holds_some(g_seed.w, &g_seed.holds, 1)) return 0;
        for (int i = 0; i < g_seed.w->holds; i++) keep(kind, g_seed.w->hold[i], 1);
    }
    int r = h->ring, side = r * 2, dx, dz;
    if (!r) dx = dz = 0;
    else {
        int k = h->at / side, i = h->at % side;
        dx = k == 0 ? i - r : k == 1 ? r : k == 2 ? r - i : -r;
        dz = k == 0 ? -r : k == 1 ? i - r : k == 2 ? r : r - i;
    }
    Spot c;
    int yes = site_in(g_seed.w, kind, h->gx + dx, h->gz + dz, &c);
    if (yes) keep(kind, c, yes);
    if (++h->at < (r ? side * 4 : 1)) return 0;
    h->at = 0;
    h->ring++;
    int64_t sure = (int64_t)r * s * 16;                                      /* whatever comes now is at least this far away */
    if (sure > most || (h->n == KEPT && h->f[KEPT - 1].far < sure * sure)) h->done = 1;
    return h->done;
}

/* A little in every picture, so that nothing stutters. */
static int hunt_some(SeedUi *u) {
    int64_t end = u->now() + 4;
    int busy = 0;
    static int turn;
    for (int i = 0; i < g_many[g_seed.dim]; i++) {
        int kind = g_order[g_seed.dim][(i + turn) % g_many[g_seed.dim]];
        if (!(g_seed.want[g_seed.dim] >> kind & 1) || g_seed.hunt[kind].done) continue;
        busy = 1;
        for (int k = 0; k < 400 && !hunt_step(kind); k++) if (u->now() >= end) break;
        if (u->now() >= end) { turn = i + turn; break; }
    }
    return busy;
}

/* ---- drawing ---------------------------------------------------------------------------------------------------------- */

static SeedColor faded(SeedColor c, float a) { c.a *= a; return c; }

static void icon(SeedUi *u, int kind, float x, float y, float size, float alpha) {
    float k = size / (float)g_icon_size[kind];
    for (int i = g_icon_first[kind]; i < g_icon_first[kind + 1]; i++) {
        const uint8_t *r = g_icon_rect[i];
        uint32_t v = g_icon_color[r[4]];
        SeedColor c = {(float)(v >> 16) / 255.0f, (float)(v >> 8 & 255) / 255.0f, (float)(v & 255) / 255.0f, alpha};
        u->rect(x + (float)r[0] * k, y + (float)r[1] * k, x + (float)(r[0] + r[2]) * k, y + (float)(r[1] + r[3]) * k, &c);
    }
}
static int over(SeedUi *u, float x, float y, float w, float h) { return u->mx >= x && u->mx < x + w && u->my >= y && u->my < y + h; }
static int clicked(SeedUi *u, int on) { if (!on || !u->click || u->busy) return 0; u->click = 0; return 1; }
static int in_view(float y, float h, float y0, float y1) { return y >= y0 - 0.5f && y + h <= y1 + 0.5f; }
static void slide(SeedUi *u, float *at, float *to, float most, int on) {
    if (on && u->wheel) { *to += (float)u->wheel * 26.0f; u->wheel = 0; }
    *to = *to < 0.0f ? 0.0f : *to > most ? most : *to;
    float k = u->dt * 16.0f;
    *at += (*to - *at) * (k > 1.0f ? 1.0f : k);
    if (*at > most) *at = most;
}
static void middle_text(SeedUi *u, float x, float y, float w, const char *s, float size, float alpha) {
    s = u->tr(s);
    float t = u->wide(s, size);
    SeedColor c = faded(u->muted, alpha);
    u->say(x + (t < w - 10.0f ? (w - t) * 0.5f : 5.0f), y, w - 10.0f, s, &c, size);
}

/* "312 m north east" as an arrow on the compass: north is -z */
static const char *way(int dx, int dz) {
    static const char names[8][3] = {"S", "SW", "W", "NW", "N", "NE", "E", "SE"};
    int ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz, i;
    if (ax * 5 < az * 2) i = dz > 0 ? 0 : 4;
    else if (az * 5 < ax * 2) i = dx > 0 ? 6 : 2;
    else i = dz > 0 ? (dx > 0 ? 7 : 1) : dx > 0 ? 5 : 3;
    return names[i];
}
static int far_text(char *out, int cap, int dx, int dz) {
    int at = put_i(out, 0, cap, (int64_t)(sq((float)dx * (float)dx + (float)dz * (float)dz) + 0.5f));
    at = put_s(out, at, cap, "m ");
    return put_s(out, at, cap, way(dx, dz));
}
static int place_of(char *out, int cap, const Found *f, int height) {
    int at = put_s(out, 0, cap, "X ");
    at = put_i(out, at, cap, f->x);
    if (height) { at = put_s(out, at, cap, "  Y ~"); at = put_i(out, at, cap, f->y); }
    at = put_s(out, at, cap, "  Z ");
    return put_i(out, at, cap, f->z);
}

static SeedGoal goal_of(const Found *f) {
    SeedGoal g;
    g.x = f->x; g.y = f->y; g.z = f->z;
    g.flat = g_height[f->kind] == 127;
    g.loot = !g_seed.no_loot;
    g.gentle = f->kind == S_VILLAGE || f->kind == S_OUTPOST || f->kind == S_CAMP;          /* doors instead of holes in the walls */
    put_s(g.name, 0, sizeof g.name, g_kind_name[f->kind]);
    g.shelter = !g_seed.no_walls;
    g.anyway = 0;
    return g;
}
static void go_there(SeedUi *u, const Found *f, int anyway) {
    SeedGoal g = goal_of(f);
    g.anyway = anyway;
    bots_seed(1, &g);
    u->toast("On the way! Close the menu to watch");
}

/* What it still needs for that way, in one line. 1 = something is missing. */
static int needs_text(SeedUi *u, const SeedWay *n, char *out, int cap) {
    int at = 0;
    out[0] = 0;
    if (!n->ready) return 0;
    if (n->short_of == 1) {
        at = put_s(out, 0, cap, u->tr("Needs a pickaxe")); at = put_s(out, at, cap, ": ~"); at = put_i(out, at, cap, n->dig); at = put_s(out, at, cap, " "); put_s(out, at, cap, u->tr("blocks to dig"));
    } else if (n->short_of == 2) put_s(out, 0, cap, u->tr("Put your pickaxe on the hotbar"));
    else if (n->short_of == 3) {
        at = put_s(out, 0, cap, u->tr("Pickaxe breaks on the way")); at = put_s(out, at, cap, ": "); at = put_i(out, at, cap, n->uses); at = put_s(out, at, cap, " / ~"); put_i(out, at, cap, n->dig);
    } else if (n->short_of == 4) put_s(out, 0, cap, u->tr("Take food along: too hungry for that way"));
    else {
        at = put_s(out, 0, cap, u->tr("You have what it takes"));
        if (n->dig && !n->creative) { at = put_s(out, at, cap, ", ~"); at = put_i(out, at, cap, n->dig); at = put_s(out, at, cap, " "); at = put_s(out, at, cap, u->tr("blocks to dig")); }
        at = put_s(out, at, cap, ", ~"); at = put_i(out, at, cap, n->minutes); put_s(out, at, cap, " min");
    }
    return n->short_of != 0;
}

/* The kinds: click one to look for it, click again to leave it out. */
static void kinds(SeedUi *u, float x, float y, float w, float h, float tsz, float alpha, const SeedFacts *f) {
    int n = g_many[g_seed.dim];
    float all = (float)n * ROW_L, most = all > h ? all - h : 0.0f;
    slide(u, &g_seed.left, &g_seed.left_to, most, over(u, x, y, w, h));
    for (int i = 0; i < n; i++) {
        int kind = g_order[g_seed.dim][i], on = g_seed.want[g_seed.dim] >> kind & 1;
        float ry = y + (float)i * ROW_L - g_seed.left, rw = w - 7.0f;
        if (!in_view(ry, ROW_L - 1.5f, y, y + h)) continue;
        int o = over(u, x, ry, rw, ROW_L - 1.5f);
        u->box(x, ry, rw, ROW_L - 1.5f, on ? 2 : o, alpha);
        icon(u, kind, x + 2.5f, ry + 1.2f, 13.0f, alpha * (on || o ? 1.0f : 0.75f));
        char t[24];
        float room = rw - 21.0f, ty = ry + (ROW_L - 1.5f - u->high(tsz * 0.88f)) * 0.5f;
        const Hunt *k = &g_seed.hunt[kind];
        if (on && k->n && rw > 104.0f) {
            float d;
            t[put_i(t, 0, 20, (int64_t)(sq((float)(k->f[0].x - f->x) * (float)(k->f[0].x - f->x) + (float)(k->f[0].z - f->z) * (float)(k->f[0].z - f->z)) + 0.5f))] = 0;
            d = u->wide(t, tsz * 0.74f);
            SeedColor c = faded(u->text, alpha);
            u->say(x + rw - d - 4.0f, ry + (ROW_L - 1.5f - u->high(tsz * 0.74f)) * 0.5f, d + 3.0f, t, &c, tsz * 0.74f);
            room -= d + 5.0f;
        }
        SeedColor c = faded(on || o ? u->text : u->dim, alpha);
        u->say(x + 18.5f, ty, room, u->tr(g_kind_name[kind]), &c, tsz * 0.88f);
        if (clicked(u, o)) { g_seed.want[g_seed.dim] ^= 1u << kind; g_seed.right_to = 0.0f; }
    }
    u->bar(x + w - 4.5f, y, h, g_seed.left, most, all, alpha);
}

/* What it found, the nearest first. */
static void places(SeedUi *u, float x, float y, float w, float h, float tsz, float alpha, const SeedFacts *f, int busy) {
    static Found list[KEPT * 18];
    int n = 0, any = 0;
    for (int i = 0; i < g_many[g_seed.dim]; i++) {
        int kind = g_order[g_seed.dim][i];
        const Hunt *k = &g_seed.hunt[kind];
        if (!(g_seed.want[g_seed.dim] >> kind & 1)) continue;
        any = 1;
        for (int j = 0; j < k->n; j++) {
            int64_t dx = k->f[j].x - f->x, dz = k->f[j].z - f->z;
            int at = n++;
            for (; at > 0 && list[at - 1].far > dx * dx + dz * dz; at--) list[at] = list[at - 1];
            list[at] = k->f[j];
            list[at].far = dx * dx + dz * dz;
        }
    }
    if (!n) { middle_text(u, x, y + h * 0.40f, w, !any ? "Pick a structure on the left" : busy ? "Looking..." : "Nothing near you", tsz, alpha); return; }
    float all = (float)n * ROW_R, most = all > h ? all - h : 0.0f;
    slide(u, &g_seed.right, &g_seed.right_to, most, over(u, x, y, w, h));
    for (int i = 0; i < n; i++) {
        float ry = y + (float)i * ROW_R - g_seed.right, rw = w - 7.0f;
        if (!in_view(ry, ROW_R - 1.5f, y, y + h)) continue;
        const Found *p = &list[i];
        int o = over(u, x, ry, rw, ROW_R - 1.5f), on = g_seed.has_pick && p->x == g_seed.pick.x && p->z == g_seed.pick.z && p->kind == g_seed.pick.kind;
        char t[64], d[24];
        u->box(x, ry, rw, ROW_R - 1.5f, on ? 2 : o, alpha);
        icon(u, p->kind, x + 3.0f, ry + 2.2f, 15.0f, alpha);
        far_text(d, sizeof d, p->x - f->x, p->z - f->z);
        float dw = u->wide(d, tsz * 0.84f);
        SeedColor c = faded(u->text, alpha), m = faded(on ? u->text : u->muted, alpha);
        u->say(x + rw - dw - 4.0f, ry + (ROW_R - 1.5f - u->high(tsz * 0.84f)) * 0.5f, dw + 3.0f, d, &c, tsz * 0.84f);
        put_s(t, put_s(t, 0, sizeof t, u->tr(g_kind_name[p->kind])), sizeof t, p->sure == 2 ? " ?" : "");
        u->say(x + 22.0f, ry + 1.6f, rw - dw - 30.0f, t, &c, tsz * 0.86f);
        place_of(t, sizeof t, p, 0);
        u->say(x + 22.0f, ry + 10.6f, rw - dw - 30.0f, t, &m, tsz * 0.74f);
        if (o && p->sure == 2) u->tip("Maybe: the ground there decides");
        if (clicked(u, o)) { g_seed.pick = *p; g_seed.has_pick = 1; }
    }
    u->bar(x + w - 4.5f, y, h, g_seed.right, most, all, alpha);
}

void seed_page(SeedUi *u, float x, float y, float w, float h, float tsz, float alpha) {
    const SeedFacts *f = (const SeedFacts *)bots_seed(0, 0);
    if (!f) { middle_text(u, x, y + h * 0.42f, w, "Join a world first", tsz, alpha); return; }
    if (!f->has_seed || !f->seed) { middle_text(u, x, y + h * 0.42f, w, "This server keeps its seed secret", tsz, alpha); return; }
    if (!g_seed.w) {
        uint64_t size = sizeof(World);
        if (g_seed.asked) return;
        g_seed.asked = 1;
        g_seed.w = (World *)bots_seed(3, &size);
        if (!g_seed.w) return;
        g_seed.w->climates = g_seed.w->ready = 0;
        g_seed.want[0] = 1u << S_VILLAGE; g_seed.want[1] = 1u << S_FORTRESS | 1u << S_BASTION; g_seed.want[2] = 1u << S_ENDCITY;
        g_seed.seen_dim = -9;
    }
    if (f->dim != g_seed.seen_dim) { g_seed.seen_dim = f->dim; if (f->dim >= 0) g_seed.dim = f->dim; g_seed.has_pick = 0; g_seed.left_to = g_seed.right_to = 0.0f; }
    /* in another dimension: eight blocks there are one in the Nether */
    SeedFacts here = *f;
    if (f->dim >= 0 && f->dim != g_seed.dim) {
        if (f->dim == 1 && g_seed.dim == 0) { here.x = f->x * 8; here.z = f->z * 8; }
        else if (f->dim == 0 && g_seed.dim == 1) { here.x = grid_of(f->x, 8); here.z = grid_of(f->z, 8); }
        else here.x = here.z = 0;
    }
    int64_t mx = here.x - g_seed.on_x, mz = here.z - g_seed.on_z;
    if (!g_seed.w->ready || g_seed.w->seed != f->seed || mx * mx + mz * mz > 300ll * 300ll) {
        if (!g_seed.w->ready || g_seed.w->seed != f->seed) { world_make(g_seed.w, f->seed); g_seed.holds.on = 0; g_seed.has_pick = 0; }
        g_seed.on_x = here.x; g_seed.on_z = here.z;
        hunts_start();
        put_i(g_seed.seed, put_s(g_seed.seed, 0, sizeof g_seed.seed, ""), sizeof g_seed.seed, (int64_t)f->seed);
    }
    int busy = hunt_some(u);

    /* the seed, and which dimension */
    float pad = 6.0f, bw = w > 330.0f ? 52.0f : 42.0f, ty = y + 5.0f;
    float bx = x + w - pad - bw * 3.0f - 4.0f, size = tsz * 0.90f;
    SeedColor c = faded(u->muted, alpha);
    const char *word = u->tr("Seed");
    float ww = u->wide(word, size);
    u->say(x + pad, ty + 2.0f, bx - x - pad, word, &c, size);
    c = faded(u->text, alpha);
    u->say(x + pad + ww + 5.0f, ty + 2.0f, bx - x - pad - ww - 9.0f, g_seed.seed, &c, size);
    for (int i = 0; i < 3; i++) {
        static const char names[3][10] = {"Overworld", "Nether", "End"};
        if (u->button(bx + (float)i * (bw + 2.0f), ty, bw, 13.0f, names[i], g_seed.dim == i, tsz * 0.80f, y, y + h, alpha)) { g_seed.dim = i; g_seed.has_pick = 0; g_seed.left_to = g_seed.right_to = 0.0f; g_seed.w->ready = 0; }
    }

    /* the two lists */
    float top = ty + 18.0f, low = y + h - 44.0f, lw = w * 0.42f;
    if (lw < 96.0f) lw = 96.0f;
    if (lw > 176.0f) lw = 176.0f;
    kinds(u, x + pad, top, lw, low - top, tsz, alpha, &here);
    places(u, x + pad + lw + 3.0f, top, w - lw - pad * 2.0f - 3.0f, low - top, tsz, alpha, &here, busy);

    /* below: the one you picked, and the bot */
    c = faded(u->line, alpha);
    u->rect(x + pad, low + 3.0f, x + w - pad, low + 4.0f, &c);
    float gw = w > 330.0f ? 84.0f : 72.0f, tw = w > 330.0f ? 58.0f : 44.0f, gy = low + 9.0f, room = w - pad * 2.0f - gw - tw - 33.0f;
    char t[120];
    if (f->going) {
        c = faded(u->text, alpha);
        put_s(t, 0, sizeof t, u->tr("The bot is on its way"));
        u->say(x + pad + 2.0f, gy, room + tw + 24.0f, t, &c, tsz * 0.90f);
        c = faded(u->muted, alpha);
        u->say(x + pad + 2.0f, gy + 10.0f, room + tw + 24.0f, u->tr(f->status), &c, tsz * 0.78f);
        if (u->button(x + w - pad - gw, gy + 1.0f, gw, 27.0f, "Stop", 0, tsz * 0.92f, y, y + h, alpha)) bots_seed(2, 0);
        return;
    }
    if (!g_seed.has_pick) { middle_text(u, x, gy + 5.0f, w, "Click a place to go there", tsz * 0.88f, alpha); return; }
    const Found *p = &g_seed.pick;
    icon(u, p->kind, x + pad + 2.0f, gy, 19.0f, alpha);
    int at = put_s(t, 0, sizeof t, u->tr(g_kind_name[p->kind]));
    at = put_s(t, at, sizeof t, "  ");
    far_text(t + at, (int)sizeof t - at, p->x - here.x, p->z - here.z);
    c = faded(u->text, alpha);
    u->say(x + pad + 26.0f, gy, room, t, &c, tsz * 0.90f);
    place_of(t, sizeof t, p, 1);
    c = faded(u->muted, alpha);
    u->say(x + pad + 26.0f, gy + 10.0f, room, t, &c, tsz * 0.78f);
    if (over(u, x + w - pad - gw - tw - 3.0f, gy + 1.0f, tw, 13.0f)) u->tip("Empties the chests there into your bag");
    if (u->button(x + w - pad - gw - tw - 3.0f, gy + 1.0f, tw, 13.0f, "Take loot", !g_seed.no_loot, tsz * 0.78f, y, y + h, alpha)) g_seed.no_loot ^= 1;
    if (over(u, x + w - pad - gw - tw - 3.0f, gy + 15.0f, tw, 13.0f)) u->tip("When it is there it walls itself in, so nothing can kill you while you are away");
    if (u->button(x + w - pad - gw - tw - 3.0f, gy + 15.0f, tw, 13.0f, "Wall in", !g_seed.no_walls, tsz * 0.78f, y, y + h, alpha)) g_seed.no_walls ^= 1;
    int missing = 0;
    if (f->dim < 0 || f->dim == g_seed.dim) {                                 /* what it takes: counted in the world, by the bot's part */
        SeedGoal g = goal_of(p);
        bots_seed(4, &g);
        missing = needs_text(u, &f->needs, t, sizeof t);
        SeedColor red = {0.86f, 0.22f, 0.22f, alpha};
        u->say(x + pad + 26.0f, gy + 19.5f, room, t, missing ? &red : &c, tsz * 0.78f);
        if (t[0] && over(u, x + pad + 26.0f, gy + 18.0f, room, 11.0f)) u->tip(f->needs.sure ? "Counted in the blocks on the way there" : "Part of the way is not loaded yet: that part is estimated from the rest");
    }
    if (f->dim >= 0 && f->dim != g_seed.dim) {
        static const char go[3][20] = {"In the Overworld", "In the Nether", "In the End"};
        u->button(x + w - pad - gw, gy + 1.0f, gw, 27.0f, go[g_seed.dim], 0, tsz * 0.84f, y, y + h, alpha * 0.5f);
    } else if (u->button(x + w - pad - gw, gy + 1.0f, gw, 27.0f, missing ? "Go anyway" : "Take me there", !missing, tsz * 0.92f, y, y + h, alpha)) go_there(u, p, missing);
}
#include "buildmenu_26_71.h"
#endif
#endif
