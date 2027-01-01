/*
 * Comparing the plan with the world, showing it, and building it. Part of build_26_71.h.
 */

/* ---- where a cell of the plan lies in the world ---------------------------------------------------------------------------- */

static int plan_index(int x, int y, int z) {                                  /* as it is turned -> as it is kept */
    Plan *p = g_bp.p;
    int ox = x, oz = z;
    if (g_bp.turn == 1) { ox = z; oz = p->d - 1 - x; }
    else if (g_bp.turn == 2) { ox = p->w - 1 - x; oz = p->d - 1 - z; }
    else if (g_bp.turn == 3) { ox = p->w - 1 - z; oz = x; }
    return (y * p->d + oz) * p->w + ox;
}
static Cell plan_cell(int i) {
    Plan *p = g_bp.p;
    int ox = i % p->w, oz = i / p->w % p->d, x = ox, z = oz;
    if (g_bp.turn == 1) { x = p->d - 1 - oz; z = ox; }
    else if (g_bp.turn == 2) { x = p->w - 1 - ox; z = p->d - 1 - oz; }
    else if (g_bp.turn == 3) { x = oz; z = p->w - 1 - ox; }
    Cell c = {g_bp.at.x + x, g_bp.at.y + i / (p->w * p->d), g_bp.at.z + z};
    return c;
}
/* The number of the cell at a place in the world, or -1. */
static int plan_at(Cell c) {
    if (!g_bp.p || !g_bp.f.placed || !g_bp.p->kinds) return -1;
    int x = c.x - g_bp.at.x, y = c.y - g_bp.at.y, z = c.z - g_bp.at.z;
    if (x < 0 || y < 0 || z < 0 || x >= g_bp.w || z >= g_bp.d || y >= g_bp.p->h) return -1;
    return plan_index(x, y, z);
}
static const BKind *plan_wants(Cell c) { int i = plan_at(c); return i < 0 || g_bp.p->cell[i] == BP_ANY ? 0 : &g_bp.p->kind[g_bp.p->cell[i]]; }

static void plan_fresh(void) { g_bp.scan = g_bp.count_done = g_bp.count_blocked = g_bp.passes = 0; g_bp.floor = 1 << 30; if (g_bp.p) g_bp.p->quads = 0; }

/* A quarter to the right, about its middle. */
static void plan_turn(void) {
    Plan *p = g_bp.p;
    if (!p || !p->kinds) return;
    for (int i = 0; i < p->kinds; i++) {
        BKind *k = &p->kind[i];
        k->face = (int8_t)turned(k->face);
        if (k->axis == 0 || k->axis == 2) k->axis = (int8_t)(2 - k->axis);
    }
    int w = g_bp.w, d = g_bp.d;
    g_bp.turn = (g_bp.turn + 1) & 3;
    g_bp.w = d; g_bp.d = w;
    g_bp.at.x += (w - d) / 2; g_bp.at.z += (d - w) / 2;
    g_bp.looked = 0;
    plan_fresh();
}

/* ---- blocks the bot puts down only to climb or to hold something: they go away again at the end ------------------------------ */

#define HELPERS 256
static struct { Cell at[HELPERS]; int n; } g_help;
static int is_helper(Cell c) { for (int i = 0; i < g_help.n; i++) if (same_cell(g_help.at[i], c)) return 1; return 0; }
static void helped(Cell c) { if (g_bp.on && !is_helper(c) && g_help.n < HELPERS) g_help.at[g_help.n++] = c; }

/* ---- comparing ------------------------------------------------------------------------------------------------------------------ */

static int is_creative(uint8_t *lp) { return creative_mode(lp); }
static const char *plain_name(uint8_t *item, uint64_t *n) {
    const char *s = item ? item_name(item, n) : 0;
    if (s) for (uint64_t k = 0; k < *n; k++) if (s[k] == ':') { s += k + 1; *n -= k + 1; break; }
    return s;
}
static int item_fits(const char *want, const char *s, uint64_t n) { return want[0] == '*' ? ends(s, n, want + 1) : is_word(s, n, want); }
/* Where that lies in the bag, between two places; -1 = nowhere. */
static int find_item(Hotbar *h, const char *want, int from, int to) {
    for (int i = from; i < to; i++) {
        uint64_t n;
        const char *s = plain_name(item_of(stack_in(h, i)), &n);
        if (s && item_fits(want, s, n)) return i;
    }
    return -1;
}
#include "hand_26_71.h"
static int item_row(const char *name) {
    BuildFacts *f = &g_bp.f;
    for (int i = 0; i < f->items; i++) if (text_is(f->item[i].name, name)) return i;
    if (f->items >= BF_ITEMS) return BF_ITEMS - 1;
    append(f->item[f->items].name, 0, sizeof f->item[0].name, name);
    f->item[f->items].all = f->item[f->items].need = f->item[f->items].have = 0;
    return f->items++;
}

/* A new plan is there: what is it made of? */
static void plan_ready(void) {
    Plan *p = g_bp.p;
    BuildFacts *f = &g_bp.f;
    f->items = f->total = f->done = f->blocked = 0;
    p->total = 0;
    for (int i = 0; i < p->kinds; i++) p->kind[i].all = 0;
    for (int i = 0; i < p->w * p->h * p->d; i++) {
        p->state[i] = p->tries[i] = 0;
        p->tree[i >> 3] = 0;
        if (p->cell[i] != BP_ANY) p->kind[p->cell[i]].all++;
    }
    for (int i = 0; i < p->kinds; i++) {
        BKind *k = &p->kind[i];
        char name[34];
        if (k->how == BY_SKIP) { k->item = 255; continue; }
        item_of_kind(k, name, sizeof name);
        k->item = (uint8_t)item_row(name);
        f->item[k->item].all += k->all * k->each;
        p->total += k->all;
        if (k->how == BY_SOIL) f->item[item_row("*_hoe")].all = 1;
    }
    g_bp.looked = 0; g_bp.new_icons = 1; g_bp.sorted = 0; g_bp.aimed = -1;
    f->total = p->total;
    f->w = p->w; f->h = p->h; f->d = p->d;
    g_bp.turn = f->turn = 0;
    g_bp.w = p->w; g_bp.d = p->d;
    plan_fresh();
}

static int store_count(uint8_t *lp, const char *want); static int bag_stuck(Hotbar *h, int row, int make);
static void count_bag(uint8_t *lp) {
    BuildFacts *f = &g_bp.f;
    Hotbar h;
    if (!hotbar(lp, &h)) return;
    for (int i = 0; i < f->items; i++) f->item[i].have = f->item[i].stored = 0;
    for (int i = 0; i < 36; i++) {
        uint64_t n;
        uint8_t *stack = stack_in(&h, i);
        const char *s = plain_name(item_of(stack), &n);
        if (!s) continue;
        for (int k = 0; k < f->items; k++) if (item_fits(f->item[k].name, s, n)) f->item[k].have += U8(stack, 0x22);
    }
    f->makes = is_creative(lp) && own_world();
    for (int i = 0; i < f->items; i++) { f->item[i].stored = store_count(lp, f->item[i].name); if (!f->makes) f->item[i].have += f->item[i].stored; }
    if (f->makes && !g_bp.sorted) for (int i = g_bp.sorted = 1; i <= f->items; i++) g_bp.can_make[i - 1] = creative_find(lp, f->item[i - 1].name) != 0;
    if (is_creative(lp)) for (int i = 0; i < f->items; i++) if (f->item[i].have || (f->makes && g_bp.can_make[i])) f->item[i].have = 9999;      /* one is enough there, and in your own world it comes by itself */
    for (int i = 0; g_bp.on && i < f->items; i++) if (bag_stuck(&h, i, f->makes && g_bp.can_make[i])) f->item[i].have = f->item[i].stored;
}

static int half_double(const BKind *want, const BKind *is) {                  /* one half of a double slab is there */
    char name[42];
    if (want->how != BY_DOUBLE) return 0;
    item_of_kind(want, name, sizeof name);
    return text_is(name, is->name);
}
/* A trunk that grew there, with leaves nobody put there: that may go. Looks at all logs that touch each other; whoever built with logs keeps them. */
static int is_log(const BKind *k) { uint64_t n = length(k->name); return (ends(k->name, n, "_log") || listed("log log2 mangrove_roots", k->name, n)) && !begins(k->name, "stripped_"); }
static int same_wood(const char *log, const char *leaves) {                   /* acacia_log, acacia_leaves */
    int n = 0;
    while (log[n] && log[n] == leaves[n]) n++;
    return (begins(log + n, "og") && begins(leaves + n, "eaves")) || text_is(log, "mangrove_roots");
}
/* Does it touch anything somebody built? The build itself does not count. */
static int stands_free(const Cell *at, int n) {
    for (int k = 0; k < n; k++) for (int s = 0; s < 6; s++) {
        Cell o = {at[k].x + g_way[s][0], at[k].y + g_way[s][1], at[k].z + g_way[s][2]};
        Known *there = look_now(o.x, o.y, o.z);
        const BKind *w = plan_wants(o);
        int j = 0;
        while (j < n && !same_cell(at[j], o)) j++;
        if (j < n || (open_cell(there) && !(there->flags & (IS_TORCH | IS_DOOR | IS_LADDER))) || there->flags & IS_NATURAL || is_helper(o)) continue;
        if (!w || !same_block(w, block_is(there->block))) return 0;
    }
    return 1;
}
/* Do such trees grow around here? */
static int grows_here(Cell c, const char *wood) {
    static char asked[42];
    static int when, yes;
    if (text_is(asked, wood) && when == g_bp.passes / 64 + 1) return yes;
    append(asked, 0, sizeof asked, wood); when = g_bp.passes / 64 + 1; yes = 0;
    for (int y = -8; y <= 14 && !yes; y += 2) for (int z = -24; z <= 24 && !yes; z += 2) for (int x = -24; x <= 24; x += 2) {
        Known *k = look_now(c.x + x, c.y + y, c.z + z);
        if (k->kind != SOLID) continue;
        const BKind *is = block_is(k->block);
        if (is->set == 0 && same_wood(wood, is->name)) { yes = 1; break; }
    }
    return yes;
}
/* What is left of a tree somebody felled: one or two logs, upright, touching nothing that was built, on the ground or where such trees grow. */
static int is_stump(const Cell *at, int n, const BKind *wood) {
    if (n < 1 || n > 2 || wood->axis != 1 || !stands_free(at, n)) return 0;
    for (int k = 0; k < n; k++) if (look_now(at[k].x, at[k].y - 1, at[k].z)->flags & IS_NATURAL) return 1;
    return grows_here(at[0], wood->name);
}
static int is_tree(int i, Cell c) {
    static Cell at[96];
    static struct { Cell c; int pass; } no[32];
    static BKind wood_;
    Plan *p = g_bp.p;
    int n = 1, leaves = 0;
    if (p->tree[i >> 3] >> (i & 7) & 1) return 1;
    if (!is_log(block_is(block_there(c)))) return 0;
    uint32_t h = (uint32_t)(c.x * 7 + c.y * 3 + c.z * 13) & 31;
    if (same_cell(no[h].c, c) && no[h].pass == g_bp.passes / 16 + 1) return 0;      /* asked not long ago */
    at[0] = c;
    wood_ = *block_is(block_there(c));
    for (int k = 0; k < n; k++) for (int y = -1; y < 2; y++) for (int z = -1; z < 2; z++) for (int x = -1; x < 2; x++) {
        Cell o = {at[k].x + x, at[k].y + y, at[k].z + z};
        Known *there = look_now(o.x, o.y, o.z);
        if (there->kind != SOLID || (!x && !y && !z)) continue;
        const BKind *is = block_is(there->block);
        if (ends(is->name, length(is->name), "leaves") || listed("leaves2 mangrove_propagule", is->name, length(is->name))) { leaves += is->set == 0 && same_wood(wood_.name, is->name); continue; }
        if (!is_log(is) || !text_is(is->name, wood_.name) || is_helper(o)) continue;
        int j = 0;
        while (j < n && !same_cell(at[j], o)) j++;
        if (j < n) continue;
        if (n >= 96) { leaves = 0; n = 0; goto out; }                         /* that much wood is a house */
        at[n++] = o;
    }
out:
    int low = 1 << 30, feet = 0;                                              /* a trunk is one, or two by two */
    for (int k = 0; k < n; k++) if (at[k].y < low) low = at[k].y;
    for (int k = 0; k < n; k++) feet += at[k].y == low;
    if ((leaves < 6 || feet > 4) && !is_stump(at, n, &wood_)) { no[h].c = c; no[h].pass = g_bp.passes / 16 + 1; return 0; }
    for (int k = 0; k < n; k++) { int j = plan_at(at[k]); if (j >= 0) p->tree[j >> 3] |= (uint8_t)(1 << (j & 7)); }
    return 1;
}
static int cell_state(int i, Cell c) {
    Plan *p = g_bp.p;
    if (p->cell[i] == BP_ANY) return C_ANY;
    const BKind *want = &p->kind[p->cell[i]], *is;
    Known *k = look_now(c.x, c.y, c.z);
    if (k->kind != AIR && listed("piston_arm_collision sticky_piston_arm_collision moving_block", block_is(block_there(c))->name, length(block_is(block_there(c))->name))) return want->how == BY_SKIP ? C_ANY : C_BLOCKED;      /* a piston is at work */
    if (want->how == BY_SKIP) {
        if (k->kind != SOLID || (!want->upper && !text_is(want->name, "air"))) return C_ANY;
        if (want->upper) { if (is_helper(c)) return C_CLEAR; if (text_is(block_is(block_there(c))->name, want->name)) return C_ANY; }      /* the upper half of a door comes with the lower one, if there is room */
        else if (is_helper(c)) return C_ANY;                                  /* that goes at the end */
        return g_bp.f.keep ? C_ANY : (k->flags & IS_NATURAL) || p->tries[i] & 0x80 || is_tree(i, c) ? C_CLEAR : C_BLOCKED;
    }
    is = block_is(block_there(c));
    if (same_block(want, is)) return want->set < 0 || is->set < 0 || is->set == want->set || (want->adjust == SET_MORE && is->set > want->set) || (p->tries[i] & 0x40) ? C_DONE : C_SET;
    if (k->kind == AIR || k->kind == WATER || k->kind == LAVA) return C_TODO;
    if (half_double(want, is) || (want->how == BY_SOIL && text_is(is->name, "dirt"))) return C_TODO;
    if (k->kind == SOFT) return (p->tries[i] & 0x80) || !(k->flags & (IS_DOOR | IS_LADDER)) ? C_WRONG : C_BLOCKED;
    if ((p->tries[i] & 0x80) || is_helper(c) || (k->kind == SOLID && ((k->flags & IS_NATURAL) || is_tree(i, c)))) return C_WRONG;
    return C_BLOCKED;                                                         /* somebody built that: it stays */
}

/* The faces of the preview that can be seen, once in every pass. */
static uint8_t shown_as(int state) { return state == C_TODO ? 1 : state == C_SHORT ? 2 : state == C_WRONG || state == C_CLEAR ? 3 : state == C_BLOCKED ? 4 : state == C_SET ? 5 : 0; }
static int in_layer(int y) { return !g_bp.f.layers || y == g_bp.layer; }
static int connects(int x, int y, int z) {                                   /* does a fence reach over to that cell? */
    Plan *p = g_bp.p;
    if (x < 0 || z < 0 || x >= g_bp.w || z >= g_bp.d) return 0;
    int k = p->cell[plan_index(x, y, z)];
    return k != BP_ANY && p->look[k].ok && (p->look[k].arms == 1 || p->look[k].whole || ends(p->kind[k].name, length(p->kind[k].name), "fence_gate"));
}
/* Does what comes there cover that side of this one completely? Then nobody sees it, and both drawn on top of each other look torn. */
static int covered(const Look *l, int side, int next, uint8_t color) {
    Plan *p = g_bp.p;
    const Look *o = &p->look[p->cell[next]];
    const BKind *k = &p->kind[p->cell[next]];
    if (shown_as(p->state[next]) != color || !o->ok) return 0;
    if (ends(k->name, length(k->name), "glass") || ends(k->name, length(k->name), "_leaves")) return l == o;      /* one looks through these */
    if (o->whole) return 1;
    if (o->parts > 1 || o->arms || o->quads != 6 || k->how == BY_TURN || k->how == BY_SEED) return 0;      /* only what is one box */
    int a = side < 2 ? 1 : side < 4 ? 2 : 0;
    if (side & 1 ? o->low[a] > 0.001f : o->high[a] < 0.999f) return 0;
    for (int i = 0; i < 3; i++) if (i != a && (o->low[i] > l->low[i] + 0.001f || o->high[i] < l->high[i] - 0.001f)) return 0;
    return 1;
}
static int lies_on(int x, int y, int z) {                                     /* is there something for a vine to lie on, in the plan? */
    Plan *p = g_bp.p;
    if (x < 0 || y < 0 || z < 0 || x >= g_bp.w || y >= p->h || z >= g_bp.d) return 0;
    int k = p->cell[plan_index(x, y, z)];
    return k != BP_ANY && p->look[k].whole;
}
static void quads_make(void) {
    Plan *p = g_bp.p;
    int n = 0;
    for (int y = 0; y < p->h; y++) {
        if (!in_layer(y)) continue;
        for (int z = 0; z < g_bp.d; z++) for (int x = 0; x < g_bp.w; x++) {
            int at = plan_index(x, y, z);
            uint8_t c = shown_as(p->state[at]);
            if (!c) continue;
            const Look *l = c <= 2 && p->look[p->cell[at]].ok ? &p->look[p->cell[at]] : 0;
            if (l && !l->whole) {                                             /* not a cube: all of it */
                if (n >= BP_QUADS) continue;
                BQuad *q = &p->quad[n++];
                q->x = (int16_t)x; q->y = (int16_t)y; q->z = (int16_t)z; q->side = 6; q->color = c; q->look = 1; q->arms = q->hide = 0;
                for (int s = 0; s < 6; s++) {
                    int a = x + g_way[s][0], b = y + g_way[s][1], e = z + g_way[s][2];
                    if (a >= 0 && b >= 0 && e >= 0 && a < g_bp.w && b < p->h && e < g_bp.d && in_layer(b) && covered(l, s, plan_index(a, b, e), c)) q->hide |= (uint8_t)(1 << s);
                }
                if (l->parts == 3) { q->hide = 0; if (n < BP_QUADS) { p->quad[n] = *q; p->quad[n++].hide = 0x80; } }
                if (l->arms == 1) for (int s = 2; s < 6; s++) if (connects(x + g_way[s][0], y, z + g_way[s][2])) q->arms |= (uint8_t)(1 << s);
                if (l->arms == 2) {
                    for (int s = 0; s < 6; s++) if (lies_on(x + g_way[s][0], y + g_way[s][1], z + g_way[s][2])) q->arms |= (uint8_t)(1 << s);
                    if (!q->arms) q->arms = 1;
                }
                continue;
            }
            for (int s = 0; s < 6 && n < BP_QUADS; s++) {
                int a = x + g_way[s][0], b = y + g_way[s][1], e = z + g_way[s][2];
                if (a >= 0 && b >= 0 && e >= 0 && a < g_bp.w && b < p->h && e < g_bp.d && in_layer(b)) {
                    int next = plan_index(a, b, e);
                    if (l ? covered(l, s, next, c) : shown_as(p->state[next]) == c && (c > 2 || !p->look[p->cell[next]].ok || p->look[p->cell[next]].whole)) continue;
                }
                BQuad *q = &p->quad[n++];
                q->x = (int16_t)x; q->y = (int16_t)y; q->z = (int16_t)z; q->side = (uint8_t)s; q->color = c; q->look = l != 0; q->arms = q->hide = 0;
            }
        }
    }
    p->quads = n;
}

/* A part of the plan in every tick. At the end of a pass everybody hears what is missing. */
static void plan_compare(uint8_t *lp, int most) {
    Plan *p = g_bp.p;
    BuildFacts *f = &g_bp.f;
    int all = p->w * p->h * p->d, layer = p->w * p->d;
    if (!g_bp.scan) {
        count_bag(lp);
        for (int i = 0; i < BF_ITEMS; i++) { g_bp.need[i] = 0; g_bp.budget[i] = i < f->items ? f->item[i].have : 0; }
        g_bp.count_done = g_bp.count_blocked = 0;
        g_bp.floor = 1 << 30;
    }
    for (; g_bp.scan < all && most > 0; g_bp.scan++) {
        int i = g_bp.scan;
        if (p->cell[i] == BP_ANY) { p->state[i] = C_ANY; continue; }
        most--;
        const BKind *k = &p->kind[p->cell[i]];
        int s = cell_state(i, plan_cell(i));
        if (g_bp.on && s == C_TODO && p->state[i] == C_DONE && p->tries[i] & 0x80) quick_missed();      /* it stood there, and the server has taken it back */
        if (k->how != BY_SKIP) {
            if (s == C_DONE) g_bp.count_done++;
            else if (s != C_BLOCKED) {
                int two = s != C_SET ? k->each : k->adjust == SET_MORE ? 1 : 0;
                if (k->how == BY_SOIL && s == C_TODO && look_at_cell(plan_cell(i))->kind == SOLID) two = 0;      /* dirt already */
                g_bp.need[k->item] += two;
                if ((s == C_TODO || s == C_SET) && g_bp.budget[k->item] < two) s = C_SHORT;
                g_bp.budget[k->item] -= two;
            }
        }
        if (s == C_BLOCKED) g_bp.count_blocked++;
        if ((s == C_TODO || s == C_SHORT || s == C_WRONG || s == C_SET) && i / layer < g_bp.floor) g_bp.floor = i / layer;
        p->state[i] = (uint8_t)s;
    }
    if (g_bp.scan < all) return;
    g_bp.scan = 0;
    g_bp.passes++;
    f->done = g_bp.count_done;
    f->blocked = g_bp.count_blocked;
    for (int i = 0; i < f->items; i++) f->item[i].need = f->item[i].name[0] == '*' ? f->done < f->total : g_bp.need[i];
    g_bp.layer = g_bp.floor < p->h ? g_bp.floor : p->h - 1;
    quads_make();
}

/* ---- showing it ---------------------------------------------------------------------------------------------------------------------- */

static const Color g_shown[6] = {{0, 0, 0, 0}, {0.25f, 0.95f, 0.40f, 0.30f}, {1.0f, 0.22f, 0.22f, 0.34f}, {1.0f, 0.62f, 0.15f, 0.30f}, {0.60f, 0.35f, 1.0f, 0.34f}, {0.20f, 0.60f, 1.0f, 0.34f}};      /* green, red, orange: goes away, violet: in the way, blue: has to be set */
static uint8_t *mesh_begin(Color c, int mode) {
    typedef void (*begin_fn)(void *, uint8_t, int, uint8_t);
    uint8_t *t = PTR(dll_base(), RVA_TESS);
    if (!t || !PTR(dll_base(), RVA_DRAW_CTX)) return 0;
    ink(c.r, c.g, c.b, c.a);
    CALL(begin_fn, RVA_TESS_BEGIN)(t, (uint8_t)mode, 0, 0);
    return t;
}
static void mesh_end(uint8_t *t) {
    typedef void (*mesh_fn)(void *, void *, void *);
    CALL(mesh_fn, RVA_RENDER_MESH)(PTR(dll_base(), RVA_DRAW_CTX), t, PTR(dll_base(), RVA_MAT_WORLD));
}
#include "buildlook_26_71.h"

/* A corner of a side of what a quad stands for: of the cell, or of the room a smaller block takes up. */
static void corner(const BQuad *q, int side, int i, float *out) {
    int c = CORNERS[side][i];
    const Look *l = q->side == 6 ? &g_bp.p->look[g_bp.p->cell[plan_index(q->x, q->y, q->z)]] : 0;
    for (int k = 0; k < 3; k++) out[k] = c & (1 << k) ? (l ? l->high[k] : 0.97f) : (l ? l->low[k] : 0.03f);
}
static void plan_show(const float *me) {
    typedef void (*vertex_fn)(void *, float, float, float);
    Plan *p = g_bp.p;
    vertex_fn v = CALL(vertex_fn, RVA_TESS_VERTEX);
    const float *from = (const float *)(dll_base() + RVA_CAMERA_AT);
    float o[3] = {(float)g_bp.at.x - from[0], (float)g_bp.at.y - from[1], (float)g_bp.at.z - from[2]}, k[3];
    int pictures = sheet_there();
    for (int color = 5; color > 0; color--) {
        if (color == 2 && pictures) looks_show(from);                         /* over what will be dug away */
        uint8_t *t = 0;
        for (int i = 0; i < p->quads; i++) {                                  /* without pictures: coloured cubes */
            const BQuad *q = &p->quad[i];
            if (q->color != color || (pictures && q->look) || q->hide == 0x80) continue;
            for (int side = q->side == 6 ? 0 : q->side; side < (q->side == 6 ? 6 : q->side + 1); side++) {
                if (!t && !(t = mesh_begin(g_shown[color], 1))) return;
                for (int j = 0; j < 8; j++) {                                 /* from both sides */
                    corner(q, side, j < 4 ? j : 7 - j, k);
                    v(t, o[0] + (float)q->x + k[0], o[1] + (float)q->y + k[1], o[2] + (float)q->z + k[2]);
                }
            }
        }
        if (t) mesh_end(t);
        t = 0;
        for (int i = 0, n = 0; i < p->quads && n < 1200; i++) {               /* edges, for what is near */
            const BQuad *q = &p->quad[i];
            float dx = (float)(g_bp.at.x + q->x) + 0.5f - me[0], dy = (float)(g_bp.at.y + q->y) + 0.5f - me[1], dz = (float)(g_bp.at.z + q->z) + 0.5f - me[2];
            if (q->color != color || (pictures && q->look) || dx * dx + dy * dy + dz * dz > 100.0f) continue;
            Color c = g_shown[color];
            c.a = 0.85f;
            for (int side = q->side == 6 ? 0 : q->side; side < (q->side == 6 ? 2 : q->side + 1); side++) {
                if (!t && !(t = mesh_begin(c, 4))) return;
                n++;
                for (int j = 0; j < 8; j++) {
                    corner(q, side, (j + 1) / 2 & 3, k);
                    v(t, o[0] + (float)q->x + k[0], o[1] + (float)q->y + k[1], o[2] + (float)q->z + k[2]);
                    if (side == 1 && q->side == 6 && !(j & 1)) {              /* and the four that stand up */
                        v(t, o[0] + (float)q->x + k[0], o[1] + (float)q->y + k[1], o[2] + (float)q->z + k[2]);
                        k[1] = p->look[p->cell[plan_index(q->x, q->y, q->z)]].low[1];
                        v(t, o[0] + (float)q->x + k[0], o[1] + (float)q->y + k[1], o[2] + (float)q->z + k[2]);
                        corner(q, side, (j + 1) / 2 & 3, k);
                    }
                }
            }
        }
        if (t) mesh_end(t);
    }
}
static void store_show(uint8_t *lp);
static void plan_world(uint8_t *lp) {
    if (g_bp.f.picking || g_bp.f.placed) store_show(lp);
    float *me = (float *)PTR(lp, OFF_STATE);
    if (!g_bp.p || !readable(me, 12) || (!g_bp.f.placed && !g_bp.f.placing)) return;
    if (g_bp.f.placed) plan_show(me);
    if (g_bp.f.placing || !g_bp.p->quads) {                                   /* the box it takes up */
        typedef void (*lines_fn)(const float *, const float *, float, uint8_t);
        float low[3] = {(float)g_bp.at.x, (float)g_bp.at.y, (float)g_bp.at.z}, high[3] = {low[0] + (float)g_bp.w, low[1] + (float)g_bp.p->h, low[2] + (float)g_bp.d};
        ink(0.35f, 0.80f, 1.0f, 1.0f);
        CALL(lines_fn, RVA_BOX_LINES)(low, high, 1.0f, 1);
    }
}

/* ---- where it stands, kept in a small file: after a new start it is there again, and the bot still knows its own pillars ---------- */

#define PLACE_FILE "\\Yorune\\build_place.txt"
static int world_seed(uint8_t *lp, uint64_t *seed);
static char g_place_text[7000];
static void place_save(int keep) {
    BuildFacts *f = &g_bp.f;
    uint8_t *lp = local_player();
    uint64_t seed;
    char *out = g_place_text;
    int cap = sizeof g_place_text, n = 0;
    if (!lp || lp != g_bp.who || (keep && (!f->placed || f->loaded < 0 || !world_seed(lp, &seed)))) return;
    if (keep) {
        n = append(out, n, cap, f->build[f->loaded]);
        int v[8] = {g_bp.at.x, g_bp.at.y, g_bp.at.z, g_bp.turn, which_dimension(lp), (int)(uint32_t)seed, (int)(uint32_t)(seed >> 32), g_help.n};
        for (int i = 0; i < 8; i++) { n = append(out, n, cap, i ? " " : "\r\n"); n = append_int(out, n, cap, v[i]); }
        for (int i = 0; i < g_help.n; i++) {
            const int c[3] = {g_help.at[i].x, g_help.at[i].y, g_help.at[i].z};
            for (int k = 0; k < 3; k++) { n = append(out, n, cap, k ? " " : "\r\n"); n = append_int(out, n, cap, c[k]); }
        }
    }
    n = append(out, n, cap, "\r\n");
    file_put(PLACE_FILE, out, n, 0);
}
static int number_at(const char *s, int n, int *at, int *v) {
    int i = *at;
    while (i < n && s[i] != '-' && (s[i] < '0' || s[i] > '9')) i++;
    int minus = i < n && s[i] == '-';
    int64_t x = 0;
    i += minus;
    if (i >= n || s[i] < '0' || s[i] > '9') return 0;
    while (i < n && s[i] >= '0' && s[i] <= '9' && x < 10000000000ll) x = x * 10 + s[i++] - '0';
    *at = i; *v = (int)(minus ? -x : x);
    return 1;
}
/* The build was picked again, in the same world: back to its place. */
static void place_back(uint8_t *lp) {
    BuildFacts *f = &g_bp.f;
    uint64_t seed;
    int v[8], at = 0, n;
    if (!g_bp.back || f->placed || f->placing || f->loaded < 0) return;
    if (!world_seed(lp, &seed)) return;
    g_bp.back = 0;
    n = file_get(PLACE_FILE, g_place_text, sizeof g_place_text - 1);
    const char *name = f->build[f->loaded];
    while (at < n && name[at] && g_place_text[at] == name[at]) at++;
    if (!at || at >= n || name[at] || g_place_text[at] != '\r') return;
    for (int i = 0; i < 8; i++) if (!number_at(g_place_text, n, &at, &v[i])) return;
    Cell to = {v[0], v[1], v[2]};
    const float *me = (const float *)PTR(lp, OFF_STATE);
    if (v[3] < 0 || v[3] > 3 || v[4] != which_dimension(lp) || (uint32_t)v[5] != (uint32_t)seed || (uint32_t)v[6] != (uint32_t)(seed >> 32) || !readable(me, 12)) return;
    if (whole(to.x - down(me[0])) > 200 || whole(to.z - down(me[2])) > 200 || to.y < -64 || to.y > 319) return;      /* far away: put it where you are now */
    while (g_bp.turn != v[3]) plan_turn();
    g_bp.at = to;
    f->turn = g_bp.turn; f->x = to.x; f->y = to.y; f->z = to.z;
    for (g_help.n = 0; g_help.n < v[7] && g_help.n < HELPERS; g_help.n++) { Cell *c = &g_help.at[g_help.n]; if (!number_at(g_place_text, n, &at, &c->x) || !number_at(g_place_text, n, &at, &c->y) || !number_at(g_place_text, n, &at, &c->z)) break; }
    f->placed = 1;
    plan_fresh();
    popup("Build", "It is back where it was");
    log_line("build: back in its place, x ", to.x, " z ", to.z);
}

/* ---- putting it somewhere: it follows the crosshair until you click -------------------------------------------------------------- */

static int plan_placing(void) { return g_bp.f.placing != 0; }
static int right_held(void) { typedef uint8_t (*fn)(void); return CALL(fn, RVA_RIGHT_DOWN)() != 0; }
static void place_tick(uint8_t *lp) {
    BuildFacts *f = &g_bp.f;
    uint8_t *hit;
    float *turn = (float *)PTR(lp, OFF_ROTATION), *eye = (float *)PTR(lp, OFF_STATE);
    int left = left_down(), right = right_held();
    if (f->placing == 2) { if (!left && !right) f->placing = 0; g_bp.was_left = left; g_bp.was_right = right; return; }      /* the click that set it down is over */
    if (!keys_usable() || !readable(turn, 8) || !readable(eye, 12)) { g_bp.was_left = g_bp.was_right = 1; return; }
    if (left && !g_bp.was_left) plan_turn();
    Cell c;
    if (looking_at(lp, &hit) == 0) {
        int s = U8(hit, 0x1C) < 6 ? U8(hit, 0x1C) : 1;
        c.x = I32(hit, 0x20) + g_way[s][0]; c.y = I32(hit, 0x24) + g_way[s][1]; c.z = I32(hit, 0x28) + g_way[s][2];
    } else {                                                                  /* further away: on the ground there */
        float y = turn[1] * 0.01745329f, far = 8.0f;
        c.x = down(eye[0] - sine(y) * far); c.z = down(eye[2] + sine(y + 1.57079633f) * far); c.y = down(eye[1]) + 3;
        for (int i = 0; i < 24 && !holds(look(c.x, c.y - 1, c.z)); i++) c.y--;
    }
    g_bp.at.x = c.x - g_bp.w / 2; g_bp.at.y = c.y - g_bp.p->sink; g_bp.at.z = c.z - g_bp.d / 2;
    if (g_bp.passes && (g_bp.at.x != f->x || g_bp.at.y != f->y || g_bp.at.z != f->z)) plan_fresh();
    f->x = g_bp.at.x; f->y = g_bp.at.y; f->z = g_bp.at.z;
    f->placed = 1;
    if (right && !g_bp.was_right) { f->placing = 2; g_help.n = 0; plan_fresh(); place_save(1); popup("Build", "There it goes. Start the bot on the Build page"); }
    g_bp.was_left = left; g_bp.was_right = right;
}

/* ---- the bot: which block next ---------------------------------------------------------------------------------------------------- */

enum { JOB_NONE, JOB_PUT, JOB_BREAK, JOB_HELP };
#define LATERS 64
static struct {
    int kind, i, phase, since, wait, tick, acted, free, flips, had, fails,      /* free: nothing solid, so you may stand in its place; had: how it was set before the click */
         travel_fails, brave, done_told, missing_told;
    Cell at, on, stood; int moved;                                            /* where it stood last, and since when */
    struct { int i, until; } later[LATERS];
    int push_i, push_n, push_on, push_told, push_rounds; Cell push_to;                     /* the one who stands in the way */
    int most_done, least_help, better_at, closing;                            /* when it last got any further; closing: it does not any more, it only tidies up */
    int laters, stand;                                                        /* stand: 0 anywhere near, 1 close and above, 2 two away, 3 close and below */
    int8_t turn_by[4];                                                        /* doors, beds: how they turn against the view, found by trying */
    /* the bag */
    int fetch, screen, clicks, next, finished, moves, sent, stuck, odd;       /* sent: a click is on its way, and the bag has not changed yet */
    uint32_t looked_like; int64_t sent_at, next_at;
    int bag_dead, handed, full, climbed; uint8_t refusals[BF_ITEMS]; uint32_t refused_look[BF_ITEMS];              /* what did not stay on the hotbar, how often, and where it lay in the bag then */
    int near_[BF_ITEMS];                                                      /* how soon each thing comes up: found while it looks for the next job */
    char want[9][34], never[34]; int wants;                                   /* never: the last thing it could not put where it belongs */
} g_job;
enum { P_PICK, P_GO, P_ACT, P_CHECK };

#define TRIED_OUT (1 << 29)                                                    /* tried often enough: that one is left out */
static void later(int i, int ticks) {
    int at = 0;
    for (int k = 0; k < g_job.laters; k++) { if (g_job.later[k].i == i) { at = k; if (g_job.later[k].until >= TRIED_OUT) return; goto set; } if (g_job.later[k].until < g_job.later[at].until) at = k; }
    if (g_job.laters < LATERS) at = g_job.laters++;
set:
    g_job.later[at].i = i;
    g_job.later[at].until = g_bot.now + ticks;
}
static int is_never(int i) { for (int k = 0; k < g_job.laters; k++) if (g_job.later[k].i == i) return g_job.later[k].until >= TRIED_OUT; return 0; }
static int is_later(int i) { for (int k = 0; k < g_job.laters; k++) if (g_job.later[k].i == i) return g_job.later[k].until > g_bot.now; return 0; }

/* Does a click on it put a block there, or open it? 2 = good, 1 = will do, 0 = no. */
static int leans(Cell c) {
    Known *k = look_at_cell(c);
    uint8_t *block = block_there(c);
    const BKind *is;
    if ((k->kind != SOLID && k->kind != HARD) || !(is = block_is(block))) return 0;
    uint64_t n = length(is->name);
    if (is->touchy || listed("noteblock jukebox beacon anvil enchanting_table brewing_stand daylight_detector dragon_egg bell cauldron composter lectern grindstone stonecutter_block loom smithing_table cartography_table "
        "respawn_anchor lodestone command_block structure_block jigsaw bed cake flower_pot campfire soul_campfire beehive bee_nest decorated_pot chiseled_bookshelf vault trial_spawner mob_spawner unknown", is->name, n)
        || ends(is->name, n, "_door") || ends(is->name, n, "trapdoor") || ends(is->name, n, "fence_gate") || ends(is->name, n, "_anvil") || ends(is->name, n, "_shelf") || ends(is->name, n, "_repeater") || ends(is->name, n, "_comparator")) return 0;
    return k->flags & IS_PLAIN ? 2 : k->flags & IS_LOW || ends(is->name, n, "_fence") || ends(is->name, n, "_wall") || ends(is->name, n, "_leaves") ? 1 : 0;
}
static Cell next_to(Cell c, int side) { Cell n = {c.x + g_way[side][0], c.y + g_way[side][1], c.z + g_way[side][2]}; return n; }

/* What hangs on a wall hangs on the side that is clicked, whatever the game's function says about the block of its item. */
static int on_wall(const BKind *k) { uint64_t n = length(k->name); return k->face >= 2 && (ends(k->name, n, "wall_banner") || ends(k->name, n, "wall_sign")); }
static int on_top(const BKind *k) { uint64_t n = length(k->name); return ends(k->name, n, "standing_banner") || ends(k->name, n, "standing_sign"); }
/* A click uses this one, unless you sneak. */
static int holds_up(Cell c) {
    Known *k = look_at_cell(c);
    const BKind *is;
    if (leans(c)) return 1;
    if ((k->kind != SOLID && k->kind != HARD) || !(is = block_is(block_there(c)))) return 0;
    uint64_t n = length(is->name);
    return is->touchy || ends(is->name, n, "_shelf") || listed("noteblock jukebox beacon loom smithing_table cartography_table stonecutter_block lodestone respawn_anchor chiseled_bookshelf beehive bee_nest command_block", is->name, n);
}

/* A slab clicked on its flat half with the same slab becomes a double one, instead of a second one next to it. */
static int fills_up(const BKind *want, Cell on, int side) {
    if (side > 1 || !contains(want->name, length(want->name), "slab", 4)) return 0;
    const BKind *is = block_is(block_there(on));
    char item[42];
    item_of_kind(want, item, sizeof item);
    return text_is(is->name, item) && is->top == (side == 0);
}

/* A hopper points at what it was clicked on. If the plan has a chest there, the hopper has to come first, or the click opens the chest. */
static int hopper_target(int i, Cell c, Cell *t) {
    const BKind *k = &g_bp.p->kind[g_bp.p->cell[i]];
    if (!text_is(k->name, "hopper") || k->face < 0 || k->face == 1) return 0;
    *t = next_to(c, k->face);
    const BKind *w = plan_wants(*t);
    return w && w->touchy;
}
static int waits_for_hopper(Cell c) {
    for (int s = 1; s < 6; s++) {
        Cell n = next_to(c, s), t;
        int i = plan_at(n);
        if (i < 0 || g_bp.p->cell[i] == BP_ANY || g_bp.p->state[i] == C_DONE || g_bp.p->state[i] == C_ANY) continue;
        if (hopper_target(i, n, &t) && same_cell(t, c)) return 1;
    }
    return 0;
}

/* What comes first. A circuit is put together before anything drives it: pistons, then what watches them, then what gives power. */
#define RANKS 9
static int put_rank(const BKind *k) {
    uint64_t n = length(k->name);
    if (listed("piston sticky_piston", k->name, n)) return 6;
    if (is_word(k->name, n, "observer")) return 7;
    if (listed("redstone_torch redstone_block daylight_detector", k->name, n)) return 8;
    return k->how == BY_WATER ? 1 : k->how == BY_LAVA ? 2 : k->how == BY_SOIL ? 3 : k->how == BY_FLOOR || k->how == BY_TURN || ends(k->name, length(k->name), "torch") ? 4 : k->how == BY_SEED ? 5 : 0;
}
static int can_lean(const BKind *k, Cell c) {
    if (k->how == BY_SEED || k->how == BY_FLOOR || k->how == BY_TURN) {
        Known *u = look(c.x, c.y - 1, c.z);
        return (u->kind == SOLID || u->kind == HARD) && leans(next_to(c, 0));
    }
    if (k->how == BY_SOIL && look_at_cell(c)->kind == SOLID) return 1;
    if (k->how == BY_DOUBLE && look_at_cell(c)->kind == SOLID) return 1;
    if (k->axis >= 0) { int s = k->axis == 0 ? 4 : k->axis == 1 ? 0 : 2; return leans(next_to(c, s)) || leans(next_to(c, s + 1)); }
    if (text_is(k->name, "hopper") && k->face != 1 && k->face >= 0) return leans(next_to(c, k->face));
    if (on_wall(k)) return holds_up(next_to(c, k->face ^ 1));
    if (on_top(k)) return leans(next_to(c, 0));
    for (int s = 0; s < 6; s++) if (leans(next_to(c, s)) && !fills_up(k, next_to(c, s), s ^ 1)) return 1;
    return 0;
}
#ifndef OWN_COSTS
#define OWN_COSTS 1
#endif
#ifndef UP_TOO
#define UP_TOO 1
#endif
#define SWITCH_COSTS 30                                                       /* so many blocks further away is as good as opening the bag. In a world of one's own it does not have to */
static int far_from_me(Cell c) { return whole(c.x - g_bot.me.x) + whole(c.z - g_bot.me.z) + 2 * whole(c.y - g_bot.me.y); }

/* Will something stand next to it that is still to come? Then no pillar is needed. */
static int support_comes(const BKind *k, Cell c) {
    int rank = put_rank(k), floor = k->how == BY_SEED || k->how == BY_FLOOR || k->how == BY_TURN;
    for (int s = 0; s < (floor ? 1 : 6); s++) {
        int i = plan_at(next_to(c, s));
        if (i < 0 || g_bp.p->cell[i] == BP_ANY || g_bp.p->state[i] != C_TODO) continue;
        const BKind *o = &g_bp.p->kind[g_bp.p->cell[i]];
        if (put_rank(o) > rank && !o->touchy && o->how == BY_BLOCK) return 1;
    }
    return 0;
}
/* Of two jobs the one that can be done from here comes first, or it would walk to and fro. */
static int job_far(Cell c) {
    float dx = (float)(g_bot.me.x - c.x), dy = (float)g_bot.me.y + 1.62f - (float)c.y - 0.5f, dz = (float)(g_bot.me.z - c.z);
    return far_from_me(c) + (dx * dx + dy * dy + dz * dz > (g_quick.far ? 24.0f : 15.0f) ? 1000 : 0);
}

/* May a block that only holds something go there? Not where a finished part of the build lies, a rail for instance. */
static int prop_fits(Cell c) {
    int i = plan_at(c);
    return open_cell(look_at_cell(c)) && (i < 0 || g_bp.p->cell[i] == BP_ANY || look_at_cell(c)->kind != SOFT || g_bp.p->kind[g_bp.p->cell[i]].how == BY_SKIP);
}
/* Something hangs in the air: where does the next block of a pillar for it go? Under it, or if that is taken, beside it. */
static int prop_find(Cell to, Cell *out) {
    static const uint8_t side[5] = {0, 2, 3, 4, 5};
    for (int k = 0; k < 5; k++) {
        Cell c = next_to(to, side[k]);
        int n = 0;
        if (k && plan_wants(c) && plan_wants(c)->how != BY_SKIP) continue;
        for (; n < 48 && prop_fits(c); n++) {
            Cell under = next_to(c, 0);
            if (!open_cell(look_at_cell(under))) { if (!leans(under)) n = 99; break; }
            c = under;
        }
        if (n < 48 && prop_fits(c)) { *out = c; return 1; }
    }
    return 0;
}

/* Finds the next thing to do. First what has to go, from the top; then the plan from the ground up: blocks, water, soil, small things, seeds. */
static int job_find(void) {
    Plan *p = g_bp.p;
    int layer = p->w * p->d, best = -1, least = 1 << 30, waiting = 0, hung = -1;
    for (int y = p->h - 1; y >= 0 && best < 0; y--) for (int i = y * layer; i < (y + 1) * layer; i++) {
        if (p->state[i] != C_WRONG && p->state[i] != C_CLEAR) continue;
        Cell c = plan_cell(i);
        if (is_later(i) && !(is_never(i) && p->tries[i] & 0x80 && !(p->tries[i] & 0x40))) { if (!is_never(i)) waiting = 1; continue; }      /* what came out wrong for good goes away, once */
        if (waits_for_hopper(c)) continue;
        int far = far_from_me(c);
        if (far < least) { least = far; best = i; }
    }
    if (best >= 0) { g_job.kind = JOB_BREAK; g_job.i = best; g_job.at = plan_cell(best); return 1; }
    static uint8_t rank_of[BP_KINDS];
    struct { int best, y, far, open, next, next_far; } at[RANKS];             /* next: one layer further up, but in reach from here */
    int first = RANKS;                                                        /* the lowest rank with something that can be done */
    for (int r = 0; r < RANKS; r++) { at[r].best = at[r].open = at[r].next = -1; at[r].far = at[r].next_far = 1 << 30; }
    for (int k = 0; k < p->kinds; k++) rank_of[k] = (uint8_t)put_rank(&p->kind[k]);
    uint8_t held[BF_ITEMS];                                                   /* what lies on the hotbar comes first: getting something else takes its time */
    Hotbar h;
    int bar = g_lp && hotbar(g_lp, &h), costs = own_world() ? OWN_COSTS : SWITCH_COSTS;
    for (int k = 0; k < BF_ITEMS; k++) { int at_ = !bar || k >= g_bp.f.items ? 0 : find_item(&h, g_bp.f.item[k].name, 0, 9); held[k] = (uint8_t)(at_ >= 0 && !(g_hand.moving >> at_ & 1)); }
    for (int k = 0; k < BF_ITEMS; k++) g_job.near_[k] = 1 << 30;
    for (int i = 0; i < layer * p->h; i++) {
        if (p->state[i] != C_TODO) continue;
        int r = rank_of[p->cell[i]], y = i / layer, thing = p->kind[p->cell[i]].item;
        if (thing < BF_ITEMS && y <= g_bp.floor + 2) { int soon = far_from_me(plan_cell(i)) + 12 * (y > g_bp.floor ? y - g_bp.floor : 0) + 200 * r; if (soon < g_job.near_[thing]) g_job.near_[thing] = soon; }
        if (r > first || (at[r].best >= 0 && y > at[r].y + (UP_TOO && g_quick.on))) continue;
        const BKind *k = &p->kind[p->cell[i]];
        Cell c = plan_cell(i), t;
        if (is_later(i)) { if (!is_never(i)) waiting = 1; continue; }
        if (k->touchy && waits_for_hopper(c)) continue;
        if (hopper_target(i, c, &t) && !leans(t) && open_cell(look_at_cell(t))) {      /* something to click on, where the chest comes later */
            g_job.kind = JOB_HELP; g_job.i = i; g_job.at = t;
            return 1;
        }
        if (on_wall(k) && !can_lean(k, c)) {                                  /* no pillar helps that: it needs its wall */
            int w = plan_at(next_to(c, k->face ^ 1));
            if (w >= 0 && (p->state[w] == C_TODO || p->state[w] == C_SHORT || p->state[w] == C_WRONG) && !is_never(w)) { if (hung < 0) hung = i; }
            else { later(i, TRIED_OUT + 1000); append(g_job.never, 0, sizeof g_job.never, g_bp.f.item[k->item].name); }
            continue;
        }
        if (!can_lean(k, c)) { if (support_comes(k, c)) { if (hung < 0) hung = i; } else if (at[r].open < 0) at[r].open = i; continue; }
        int far = job_far(c) + (k->item < BF_ITEMS && !held[k->item] ? costs : 0);
        if (at[r].best >= 0 && y > at[r].y) { if (far < 1000 && far < at[r].next_far) { at[r].next_far = far; at[r].next = i; } continue; }
        if (far < at[r].far) { at[r].far = far; at[r].best = i; at[r].y = y; if (r < first) first = r; }
    }
    for (int r = 0; r < RANKS; r++) {
        if (at[r].best >= 0 && at[r].far >= 1000 && at[r].next >= 0) at[r].best = at[r].next;
        if (at[r].best >= 0) { g_job.kind = JOB_PUT; g_job.i = at[r].best; g_job.at = plan_cell(g_job.i); return 1; }
        if (at[r].open >= 0) {                                                /* it hangs in the air: a pillar under it, from the ground */
            int open = at[r].open;
            Cell c;
            if (!prop_find(plan_cell(open), &c)) { later(open, ++p->tries[open] % 0x40 > 7 ? TRIED_OUT + 1000 : 400); append(g_job.never, 0, sizeof g_job.never, g_bp.f.item[p->kind[p->cell[open]].item].name); return 0; }
            g_job.kind = JOB_HELP; g_job.i = open; g_job.at = c;
            return 1;
        }
    }
    for (int levers = 0; levers < 2 && best < 0; levers++) for (int i = 0; i < p->w * p->h * p->d; i++) {      /* all of it stands: now how things are set, and levers last */
        if (p->state[i] != C_SET || text_is(p->kind[p->cell[i]].name, "lever") != levers) continue;
        if (is_later(i)) { if (!is_never(i)) waiting = 1; continue; }
        int far = job_far(plan_cell(i));
        if (far < least) { least = far; best = i; }
    }
    if (best >= 0) { g_job.kind = JOB_PUT; g_job.i = best; g_job.at = plan_cell(best); return 1; }
    if (hung >= 0) { later(hung, 200); return 0; }
    return waiting ? 0 : -1;
}

/* ---- the bot: how a block has to be clicked ------------------------------------------------------------------------------------------- */

typedef struct { Cell on; uint8_t side; float spot[3], yaw, pitch; } Click;    /* spot: in the clicked block, 0 .. 1 */

/* What would it become? Asked of the game itself, as if you stood here and looked there. */
static uint8_t *would_be(uint8_t *lp, uint8_t *block, Cell c, const Click *k) {
    typedef uint8_t *(*placed_fn)(void *, void *, const Cell *, uint8_t, const float *, uint16_t);
    uint8_t *type = readable(block, 0x130) ? PTR(block, 0x68) : 0;
    float *turn = (float *)PTR(lp, OFF_ROTATION), was[2];
    if (!readable(type, 8) || !readable(*(void **)type, ROOMY(VT_PLACED) + 8) || !readable(turn, 8)) return 0;
    was[0] = turn[0]; was[1] = turn[1];
    turn[0] = k->pitch; turn[1] = k->yaw;
    uint8_t *r = (*(placed_fn *)(*(uint8_t **)type + ROOMY(VT_PLACED)))(type, lp, &c, k->side, k->spot, *(uint16_t *)(block + OFF_BLOCK_NUMBER));
    turn[0] = was[0]; turn[1] = was[1];
    return readable(r, 0x130) ? r : 0;
}
static void click_view(const float *eye, Click *k) {
    float dx = (float)k->on.x + k->spot[0] - eye[0], dy = (float)k->on.y + k->spot[1] - eye[1], dz = (float)k->on.z + k->spot[2] - eye[2], flat = root(dx * dx + dz * dz);
    k->yaw = flat > 0.05f ? wrapped(turn_of(dz, dx) - 90.0f) : 0.0f;
    k->pitch = between(-turn_of(dy, flat), -89.0f, 89.0f);
}
#define ARM (g_quick.far ? 5.6f : 4.6f)
static float click_far(const float *eye, const Click *k) {
    float dx = (float)k->on.x + k->spot[0] - eye[0], dy = (float)k->on.y + k->spot[1] - eye[1], dz = (float)k->on.z + k->spot[2] - eye[2];
    return root(dx * dx + dy * dy + dz * dz);
}

static int goes_by_view(const BKind *k) { return k->face >= 0 || k->axis >= 0 || k->top >= 0 || k->lies >= 0 || k->how == BY_TURN; }
/* A click that gives what the plan wants, from here. 1 = found, 0 = not from here, -1 = nothing to click on. */
static int click_find(uint8_t *lp, const BKind *want, Cell c, uint8_t *block, int itself, Click *out) {
    static const uint8_t order[6] = {1, 2, 3, 4, 5, 0};
    const float *eye = (const float *)PTR(lp, OFF_STATE);
    int any = 0, picky = want->face >= 0 || want->axis >= 0 || want->top >= 0;
    if (itself) {                                                             /* a click on it sets it */
        out->on = c; out->side = 1;
        out->spot[0] = out->spot[2] = 0.5f; out->spot[1] = 0.1f;
        click_view(eye, out);
        return click_far(eye, out) <= ARM;
    }
    if ((want->how == BY_SOIL || want->how == BY_DOUBLE) && look_at_cell(c)->kind == SOLID) {      /* on the block itself */
        const BKind *is = block_is(block_there(c));
        out->on = c; out->side = want->how == BY_DOUBLE && is->top == 1 ? 0 : 1;
        out->spot[0] = out->spot[2] = 0.5f; out->spot[1] = want->how == BY_DOUBLE ? 0.5f : 1.0f;
        click_view(eye, out);
        return click_far(eye, out) <= ARM;
    }
    int wall = on_wall(want), top = on_top(want);
    for (int good = 2; good >= 1; good--) for (int o = 0; o < 6; o++) {
        int s = order[o];                                                     /* the side of the neighbour that is clicked */
        Click k;
        k.on = next_to(c, s ^ 1); k.side = (uint8_t)s;
        if (wall ? good != 2 || s != want->face || !holds_up(k.on) : leans(k.on) != good || (top && s != 1)) continue;
        if (fills_up(want, k.on, s)) continue;
        if (s == 0 && ends(want->name, length(want->name), "torch")) continue;      /* none hangs from the ceiling */
        if ((want->how == BY_SEED || want->how == BY_FLOOR || want->how == BY_TURN) && s != 1) continue;
        any = 1;
        for (int half = 0; half < (s > 1 ? 2 : 1); half++) {
            for (int i = 0; i < 3; i++) k.spot[i] = 0.5f + 0.5f * (float)g_way[s][i];
            if (s > 1) k.spot[1] = (want->top == 1) != (half == 1) ? 0.75f : 0.25f;
            if (click_far(eye, &k) > ARM) continue;
            click_view(eye, &k);
            if (want->how == BY_TURN) {                                        /* a door: by its own turn, learned */
                k.yaw = want->face < 0 ? k.yaw : wrapped(yaw_of(want->face) + 90.0f * (float)g_job.turn_by[is_word(want->name, length(want->name), "bed")]);
                *out = k;
                return 1;
            }
            if (want->lies >= 0) k.yaw = want->lies ? 0.0f : 90.0f;           /* a rail lies the way you look, when it is alone */
            if (!picky || !block || wall || top) { *out = k; return 1; }
            if (g_quick.on) {                                                 /* the view the server knows already: then it goes at once */
                Click as = k;
                as.yaw = g_told[1]; as.pitch = g_told[0];
                uint8_t *r = would_be(lp, block, c, &as);
                if (r && (same_block(want, block_is(r)) || half_double(want, block_is(r)))) { *out = as; return 1; }
            }
            for (int view = 0; view < 5; view++) {
                if (view) k.yaw = view == 4 ? -90.0f : 90.0f * (float)(view - 1);
                uint8_t *r = would_be(lp, block, c, &k);
                if (!r) continue;
                if (same_block(want, block_is(r)) || half_double(want, block_is(r))) { *out = k; return 1; }
            }
        }
    }
    return any ? 0 : -1;
}

/* ---- the bot: blocks from the bag to the hotbar ------------------------------------------------------------------------------------- */

static int plan_needs(const char *s, uint64_t n) {                            /* not for climbing: the plan wants all of it */
    BuildFacts *f = &g_bp.f;
    for (int i = 0; i < f->items; i++) if (item_fits(f->item[i].name, s, n)) return f->item[i].need + 8 > f->item[i].have;
    return 0;
}
/* What should lie on the hotbar: what is next, then what is used most, and something to climb on. */
static void wish(const char *name) { for (int i = 0; i < g_job.wants; i++) if (text_is(g_job.want[i], name)) return; if (g_job.wants < 8) append(g_job.want[g_job.wants++], 0, 34, name); }
static void bag_wishes(uint8_t *lp, const char *now) {                        /* now: 0 = whatever the job at hand takes */
    BuildFacts *f = &g_bp.f;
    Plan *p = g_bp.p;
    Hotbar h;
    g_job.wants = 0;
    if (now) wish(now);
    else if (g_job.kind == JOB_PUT && p->kind[p->cell[g_job.i]].item < f->items) wish(f->item[p->kind[p->cell[g_job.i]].item].name);
    if (hotbar(lp, &h)) {
        for (int i = 0; i < 36; i++) {
            uint64_t n;
            const char *s = plain_name(item_of(stack_in(&h, i)), &n);
            if (s && listed(LIST_BLOCKS, s, n) && !plan_needs(s, n)) { char t[34]; int at = 0; while (at < (int)n && at < 33) t[at] = s[at], at++; t[at] = 0; wish(t); break; }
        }
    }
    if (own_world()) for (int n = 0; n < 7; n++) {                            /* what is nearest comes up next */
        static int last;
        int best = -1;
        if (!n) last = -1;
        for (int k = 0; k < f->items; k++) if (g_job.near_[k] < 1 << 30 && g_job.near_[k] * 128 + k > last && (best < 0 || g_job.near_[k] < g_job.near_[best])) best = k;
        if (best < 0) break;
        last = g_job.near_[best] * 128 + best;
        wish(f->item[best].name);
    }
    for (int i = 0; i < p->w * p->h * p->d && g_job.wants < 6; i++)           /* in the order they come up */
        if ((p->state[i] == C_TODO || (p->state[i] == C_SET && p->kind[p->cell[i]].adjust == SET_MORE)) && p->kind[p->cell[i]].how != BY_SKIP) { wish(f->item[p->kind[p->cell[i]].item].name); if (p->kind[p->cell[i]].how == BY_SOIL) wish("*_hoe"); }
}
/* The same lies on the hotbar further to the left. */
static int again(Hotbar *h, int i) { uint8_t *it = item_of(stack_in(h, i)); for (int k = 0; k < i; k++) if (item_of(stack_in(h, k)) == it) return 1; return 0; }
static int wished(const char *s, uint64_t n) { for (int i = 0; i < g_job.wants; i++) if (item_fits(g_job.want[i], s, n)) return 1; return 0; }

static int is_tool(const char *s, uint64_t n) { return ends(s, n, "_pickaxe") || ends(s, n, "_axe") || ends(s, n, "_shovel") || ends(s, n, "_sword") || ends(s, n, "_hoe") || contains(s, n, "cooked", 6) || ends(s, n, "bread") || contains(s, n, "apple", 5); }
/* What the bag looks like: any change gives another number. */
static uint32_t bag_look(Hotbar *h) {
    uint32_t v = 2166136261u;
    for (int i = 0; i < 36; i++) { uint8_t *s = stack_in(h, i), *item = item_of(s); v = (v ^ (uint32_t)((uint64_t)item >> 4) ^ (item ? (uint32_t)U8(s, 0x22) << 24 : 0)) * 16777619u; }
    return v;
}
/* Where one thing lies in the bag, and how much of it: what the bot picks up meanwhile makes no difference here. */
static uint32_t lies_there(Hotbar *h, const char *item) {
    uint32_t v = 2166136261u;
    for (int i = 9; i < 36; i++) { uint8_t *s = stack_in(h, i); uint64_t n; const char *is = plain_name(item_of(s), &n); if (is && item_fits(item, is, n)) v = (v ^ (uint32_t)(i << 8 | U8(s, 0x22))) * 16777619u; }
    return v;
}
/* The game calls this while the bag is open, with every picture it draws. One shift-click, and then nothing until the bag has really
 * changed: the server answers later than that, and whoever clicks on by what the bag looked like before moves things to and fro. */
static int bag_screen(uint8_t *lp, void *screen) {
    typedef void (*place_fn)(void *, uint32_t, const Str *, int);
    typedef void (*exit_fn)(void *);
    uint32_t put = ROOMY(MC_AUTO_PLACE);
    Hotbar h;
    Str area;
    if (!g_bp.on || !g_job.fetch || !put || !hotbar(lp, &h)) return 0;
    int64_t clock = now_ms();
    if (g_bot.now - g_job.screen > 10) { g_job.moves = g_job.finished = g_job.sent = g_job.stuck = g_job.odd = 0; g_job.next_at = clock + 200; }
    g_job.screen = g_bot.now;
    if (g_job.finished) return 1;
    uint32_t look_ = bag_look(&h);
    if (g_job.sent) {
        if (look_ != g_job.looked_like) { g_job.sent = 0; g_job.next_at = clock + 120; }
        else if (clock - g_job.sent_at > 1200) { g_job.sent = 0; g_job.stuck++; g_job.next_at = clock; log_line("bag: nothing moved, time ", g_job.stuck, ", move ", g_job.moves); }
        return 1;
    }
    if (clock < g_job.next_at) return 1;
    int empty = 0, from = -1, room = 0;
    for (int i = 0; i < 9; i++) empty += !item_of(stack_in(&h, i));
    for (int i = 9; i < 36; i++) room += !item_of(stack_in(&h, i));
    for (int i = 0; i < g_job.wants && from < 0; i++) if (find_item(&h, g_job.want[i], 0, 9) < 0) from = find_item(&h, g_job.want[i], 9, 36);
    g_job.full = from >= 0 && !empty && !room;                                /* nothing can change places there */
    if (from >= 0 && g_job.stuck < 3 && ++g_job.moves < 30) {
        g_job.sent = 1; g_job.sent_at = clock; g_job.looked_like = look_;
        if (empty) {
            make_str(&area, "inventory_items");
            ((place_fn)(game_base() + put))(screen, 0x7FFFFFFFu, &area, from - 9);
            return 1;
        }
        for (int tools = 0; tools < 2 && room; tools++) for (int i = 8; i >= 0; i--) {      /* full: something that is not needed goes into the bag, tools and food last */
            uint64_t n;
            const char *s = plain_name(item_of(stack_in(&h, i)), &n);
            if (!s || (wished(s, n) && !again(&h, i))) continue;
            if (!tools && is_tool(s, n)) continue;
            make_str(&area, "hotbar_items");
            ((place_fn)(game_base() + put))(screen, 0x7FFFFFFFu, &area, i);
            return 1;
        }
    }
    g_job.finished = 1;
    g_job.sent = 0;
    (*(exit_fn **)screen)[VT_SCREEN_EXIT / 8](screen);
    return 1;
}
/* 1 = still at it, 0 = the bag is shut again. */
static int fetching(void) {
    typedef void (*open_fn)(void *);
    uint32_t run = ROOMY(MC_OPEN_BAG);
    int open = g_bot.now - g_job.screen < 5;
    if (!g_job.fetch) return 0;
    stand();
    g_bot.status = "Taking blocks out of the bag";
    if (open) return 1;
    if (g_job.finished || g_job.clicks > 3 || !run) { g_job.fetch = 0; g_job.wait = 8; return 0; }      /* a moment, in case the server takes it back */
    if (g_bot.now < g_job.next || !keys_usable()) return 1;
    g_job.clicks++;
    g_job.next = g_bot.now + 30;
    ((open_fn)(game_base() + run))(PTR(dll_base(), RVA_CLIENT_INSTANCE));
    return 1;
}
static void fetch_start(uint8_t *lp, const char *now) {
    bag_wishes(lp, now);
    g_job.fetch = 1;
    g_job.clicks = g_job.next = g_job.finished = 0;
    g_job.screen = -100;
}

/* Blocks to climb on are no part of the plan: they share the last row. */
/* What has to change before it tries again: where that lies in the bag, or in Creative what is on the hotbar. */
static uint32_t refused_by(Hotbar *h, const char *item, int make) {
    if (!make) return lies_there(h, item);
    uint32_t v = 2166136261u;
    for (int i = 0; i < 9; i++) v = (v ^ (uint32_t)((uint64_t)item_of(stack_in(h, i)) >> 4)) * 16777619u;
    return v | 1;
}
/* It did not come out the last time, and nothing has changed since: for now that does not count as yours. */
static int bag_stuck(Hotbar *h, int row, int make) { return g_bp.on && g_job.refused_look[row] && find_item(h, g_bp.f.item[row].name, 0, 9) < 0 && g_job.refused_look[row] == refused_by(h, g_bp.f.item[row].name, make); }
static int bag_row(const char *item) { for (int i = 0; i < g_bp.f.items; i++) if (text_is(g_bp.f.item[i].name, item)) return i; return BF_ITEMS - 1; }
static void bag_worked(const char *item) { int row = bag_row(item); if (g_job.refusals[row]) g_job.refusals[row] = g_job.bag_dead = 0; }
/* 1 = it goes to get it. After three times in vain it says so, once, and leaves everything it asked for alone until you have moved it. */
/* A place on the hotbar for something that comes next: one that is empty, or what is not needed soon, tools last. Not one of `not_`, a bit for each. */
static int bar_place(Hotbar *h, int not_, int tools_too) {
    for (int i = 0; i < 9; i++) if (!(not_ >> i & 1) && !item_of(stack_in(h, i))) return i;
    for (int tools = 0; tools < 1 + tools_too; tools++) for (int i = 8; i >= 0; i--) {
        if (not_ >> i & 1) continue;
        uint64_t n;
        uint8_t *stack = stack_in(h, i);
        const char *s = plain_name(item_of(stack), &n);
        if (!s || (wished(s, n) && !again(h, i))) continue;
        if (tools || !is_tool(s, n)) return i;
    }
    return -1;
}
/* In a world of one's own: brings what comes up next to the hotbar, all of it at once, and what there is none of is made. item: what is needed now, or 0
 * = ahead of time, while the bot is at work. 1 = the server is at it, 2 = it only waits or makes room first, 0 = there is no way. */
static int supply(uint8_t *lp, Hotbar *h, const char *item) {
    if (!hand_alive()) return 0;
    if (!hand_free() || hand_moving(h)) return 2;
    int creative = is_creative(lp), taken = 0, got = 0, short_of = 0;
    bag_wishes(lp, item);
    hand_begin();
    for (int w = 0; w < g_job.wants; w++) {
        const char *name = g_job.want[w];
        int from, to, one = 1;
        if (find_item(h, name, 0, 9) >= 0) continue;
        if ((to = bar_place(h, taken, item != 0 && !w)) < 0) break;
        from = find_item(h, name, 9, 36);
        if (from < 0 && creative && creative_find(lp, name)) {
            from = hand_add(lp, h, name, &one);
            if (from < 0) { short_of = 1; continue; }
            got++;
            if (from < 9) { taken |= 1 << from; g_hand.moving |= 1 << from; if (g_hand.send < 2) g_hand.send = 2; continue; }      /* it lies on the hotbar already */
        }
        if (from < 0) continue;
        taken |= 1 << to;
        hand_op(H_SWAP, from, to, name);
    }
    if (got) log_line("creative, made for the hotbar: ", got, "", 0);
    if (g_hand.n) return hand_go(h);
    if (got) { g_hand.look = bag_look(h) ^ 1; return 1; }
    if (!short_of) return 0;
    for (int i = 35; i >= 0 && g_hand.n < 4; i--) {                           /* the bag is full: what the bot has made and no longer needs goes */
        uint64_t n;
        uint8_t *stack = stack_in(h, i);
        const char *s = plain_name(item_of(stack), &n);
        if (!s || !is_gift(stack) || wished(s, n)) continue;
        char t[34];
        int at = 0;
        while (at < (int)n && at < 33) { t[at] = s[at]; at++; }
        t[at] = 0;
        hand_op(H_CLEAR, i, i, t);
        if (i < 9) g_hand.moving |= 1 << i;
    }
    g_hand.moving |= g_hand.n ? 1 << 9 : 0;
    return hand_go(h) ? 2 : 0;
}
static int store_stow(uint8_t *lp, Hotbar *h);
/* 1 = it goes to get it. After three times in vain it says so, once, and leaves everything it asked for alone until you have moved it. */
static int bag_try(uint8_t *lp, Hotbar *h, const char *item) {
    int row = bag_row(item), in_bag = find_item(h, item, 9, 36), own = own_world(), make = own && is_creative(lp) && creative_find(lp, item) != 0;
    uint32_t lies = refused_by(h, item, make);
    if ((in_bag < 0 && !make) || g_job.refused_look[row] == lies) return 0;
    if (++g_job.refusals[row] < (g_job.bag_dead ? 2 : 4)) {
        if (own && g_job.refusals[row] < 4) {
            int r = supply(lp, h, item);
            if (r) { if (r == 2) g_job.refusals[row]--; g_job.looked_like = g_hand.look; g_job.handed = g_bot.now; stand(); return 1; }
        }
        if (in_bag >= 0) { fetch_start(lp, item); return 1; }
        if (make && store_stow(lp, h)) { g_job.refusals[row] = 0; return 1; }
        if (make) g_job.full = 1;
    }
    char name[34], words[96];
    const char *s = item[0] == '*' ? "hoe" : item;
    pretty(name, sizeof name, s, length(s));
    int at = append(words, 0, sizeof words, "It cannot get this out of your bag: put ");
    at = append(words, at, sizeof words, name);
    append(words, at, sizeof words, " on the hotbar yourself");
    if (!g_job.bag_dead) popup("Build", g_job.full ? "Your bag is full: put away what this build does not need" : words);
    log_line("bag: does not come to the hotbar, stuck ", g_job.stuck, ", moves ", g_job.moves);
    g_job.bag_dead = 1;
    for (int i = 0; i < g_job.wants; i++) { int other = bag_row(g_job.want[i]); g_job.refusals[other] = 2; g_job.refused_look[other] = refused_by(h, g_job.want[i], make); }      /* it asked for these at the same time */
    g_job.refusals[row] = 2; g_job.refused_look[row] = lies;
    return 0;
}
/* The server was asked to do it: until it has. 1 = still waiting. */
static int handing(uint8_t *lp) {
    Hotbar h;
    if (!g_job.handed) return 0;
    stand();
    if (g_bot.now - g_job.handed < 40 && hotbar(lp, &h) && hand_moving(&h)) return 1;
    g_job.handed = 0;
    return 0;
}
static void build_end(const char *say); static void job_over(int wait); static Someone *stands_in(uint8_t *lp, Cell c); static int body_in(const float *box, Cell c);
#include "store_26_71.h"
#include "stock_26_71.h"
/* Something to climb on, out of the bag or a chest: 1 = it is on its way, 0 = there is none, or it lies on the hotbar already. */
static int climb_try(uint8_t *lp, Hotbar *h) {
    int count;
    if (block_slot(lp, h, &count) >= 0 && count >= 8) { bag_worked("cobblestone"); return 0; }
    if (!hotbar(lp, h)) return 0;                                             /* two or three are no help on the way up */
    char t[34];
    for (int i = 9; i < 36; i++) {
        uint64_t n;
        const char *s = plain_name(item_of(stack_in(h, i)), &n);
        if (!s || !climbs(s, n) || (count && U8(stack_in(h, i), 0x22) < 8)) continue;
        int at = 0;
        while (at < (int)n && at < 33) { t[at] = s[at]; at++; }
        t[at] = 0;
        if (bag_try(lp, h, t)) return 1;
    }
    if (own_world() && is_creative(lp) && !plan_needs("cobblestone", 11) && bag_try(lp, h, "cobblestone")) return 1;
    for (int i = 0; i < g_store.n; i++) for (int k = 0; store_counts(&g_store.all[i], lp) && k < g_store.all[i].kinds; k++) { const char *s = g_store.all[i].has[k].name; if (climbs(s, length(s)) && store_try(lp, s)) return 1; }
    return 0;
}

/* ---- the bot: one tick ----------------------------------------------------------------------------------------------------------------------- */

/* Is this a good place to stand for the job? Asked by the planner too. */
static int job_reach(Cell to, int x, int y, int z) {
    int flat = whole(x - to.x) > whole(z - to.z) ? whole(x - to.x) : whole(z - to.z), up = to.y - y;
    if (!g_job.free && x == to.x && z == to.z && (up == 0 || up == 1)) return 0;      /* in its place */
    if (g_job.kind != JOB_BREAK && x == to.x && z == to.z && up > 1) return 0;
    float dx = (float)(x - to.x), dy = (float)y + 1.62f - (float)to.y - 0.5f, dz = (float)(z - to.z);
    if (dx * dx + dy * dy + dz * dz > (g_quick.far && !g_job.stand ? 24.0f : 15.0f)) return 0;
    if (g_job.stand == 1) return flat <= 1 && up < 0;
    if (g_job.stand == 2) return flat >= 2;
    if (g_job.stand == 3) return flat <= 1 && up >= 2;
    return 1;
}
/* It is at the very block it is to break: that it got stuck there on its way once does not matter now. */
static int job_digs(int x, int y, int z) { return g_bp.on && g_job.kind == JOB_BREAK && g_job.phase == P_ACT && g_job.at.x == x && g_job.at.y == y && g_job.at.z == z; }
/* What the planner may not touch: the build itself. */
static int plan_guards(int x, int y, int z) {
    Cell c = {x, y, z};
    if (!g_bp.on || g_job.brave > g_bot.now || (g_job.phase == P_ACT && g_job.kind == JOB_BREAK && same_cell(c, g_job.at))) return 0;
    const BKind *w = plan_wants(c);
    return w && w->how != BY_SKIP;
}

static void build_end(const char *say) {
    place_save(1);
    if (say) popup("Build", say);
    if (g_dig.on && g_lp) dig_stop(PTR(g_lp, OFF_GAME_MODE));
    g_bp.on = 0;
    g_dig_soft.y = -999;
    g_store.phase = STORE_NOT; g_store.give = 0; g_stock.on = 0;
}

/* Can one stand where this is or comes? */
static int job_free(void) {
    if (g_job.kind != JOB_PUT) return 0;
    const BKind *k = &g_bp.p->kind[g_bp.p->cell[g_job.i]];
    uint64_t n = length(k->name);
    return g_bp.p->state[g_job.i] == C_SET || k->how == BY_SEED || (k->how == BY_SOIL && look_at_cell(g_job.at)->kind == SOLID) || listed("redstone_wire rail golden_rail detector_rail activator_rail reeds torch redstone_torch soul_torch lever trip_wire", k->name, n)
        || ends(k->name, n, "_sapling") || ends(k->name, n, "_carpet") || ends(k->name, n, "_button") || ends(k->name, n, "_pressure_plate");
}
static void job_over(int wait) { g_job.kind = JOB_NONE; g_job.phase = P_PICK; g_job.wait = wait; g_job.stand = 0; g_dig_soft.y = -999; }
static void job_recheck(void) {                                               /* this one cell again, now */
    int i = plan_at(g_job.at);
    if (i < 0) return;
    int s = cell_state(i, g_job.at);
    if (s == C_DONE && g_bp.p->state[i] != C_DONE) g_bp.f.done++;
    g_bp.p->state[i] = (uint8_t)s;
}
static int body_in(const float *box, Cell c) { return box[3] > (float)c.x + 0.01f && box[0] < (float)c.x + 0.99f && box[4] > (float)c.y + 0.01f && box[1] < (float)c.y + 0.90f && box[5] > (float)c.z + 0.01f && box[2] < (float)c.z + 0.99f; }

/* Whoever stands where a block goes, animals and villagers too: the game takes no block there then. 0 = nobody. */
static Someone *stands_in(uint8_t *lp, Cell c) {
    static Someone all[512];
    static int n, at = -1;
    if (at != g_bot.now) { at = g_bot.now; n = everyone(lp, all, 512); }
    for (int i = 0; i < n; i++) {
        if (all[i].actor == lp || (all[i].type < 0x100 && all[i].type != 0x3D && all[i].type != 0x5A)) continue;      /* things lying there and arrows do not matter; an armour stand and a boat do */
        const float *a = (const float *)PTR(all[i].actor, OFF_BOX);
        if (readable(a, 24) && a[0] < (float)c.x + 1.0f && a[3] > (float)c.x && a[1] < (float)c.y + 1.0f && a[4] > (float)c.y && a[2] < (float)c.z + 1.0f && a[5] > (float)c.z) return &all[i];
    }
    return 0;
}
/* Somebody is in the way. First something else is built; if he is still there the third time, it goes and pushes him out. A monster it hits. 1 = this tick is used up. */
static int make_way(uint8_t *lp, uint8_t *gm, Brain *b, float *box, Someone *who, Cell c) {
    const float *a = (const float *)PTR(who->actor, OFF_BOX);
    g_bot.status = "Somebody is in the way";
    if (g_job.push_i != g_job.i) { g_job.push_i = g_job.i; g_job.push_on = 0; }      /* counted for all of them together, or with two in the way it would go from one to the other for ever */
    float far = 99.0f;                                                        /* only for those it watches out for anyway: not for animals, villagers or piglins it is at peace with */
    for (int i = 0; i < g_watch.n; i++) if (g_watch.it[i].who == who->actor) far = g_watch.it[i].far;
    if (far < 3.0f) {
        face(lp, (a[0] + a[3]) * 0.5f, (a[1] + a[4]) * 0.5f, (a[2] + a[5]) * 0.5f);
        stand();
        if (!g_mob.wait && can_be_hurt(who->actor) && looks_at_it(lp, a)) strike(lp, gm, who->actor);
        if (++g_job.push_on > 100) { g_job.push_on = 0; later(g_job.i, 40); job_over(0); }
        return 1;
    }
    if (!g_job.push_on) {
        if (++g_job.push_n < 3) { later(g_job.i, 25); job_over(0); return 1; }
        g_job.push_n = 0; g_job.push_on = 1; g_job.push_to = c;
        while (g_job.push_to.y > -60 && open_cell(look(c.x, g_job.push_to.y - 1, c.z)) && c.y - g_job.push_to.y < 3) g_job.push_to.y--;
        log_line("build: somebody is in the way, goes there, x ", c.x, " z ", c.z);
        trip_mode(BUILDING);
    }
    int r = travel(lp, gm, b, box, g_job.push_to, 0);
    if (r || ++g_job.push_on > 120) {
        if (++g_job.push_rounds > 3 && !g_job.push_told) { g_job.push_told = 1; popup("Build", "Something alive is stuck where a block goes: please get it out of there"); log_line("build: cannot push it out, x ", c.x, " z ", c.z); }
        g_job.push_on = 0; later(g_job.i, g_job.push_told ? 400 : r < 0 ? 100 : 8); job_over(0);
    }
    return 1;
}

/* While it walks: what is in reach goes down in passing, if it is on the hotbar and no view has to be heard first. Never where it is about to walk. */
static void in_passing(uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    Plan *p = g_bp.p;
    Hotbar h;
    const float *eye = (const float *)PTR(lp, OFF_STATE);
    int put = 0, hand = -1;
    if (!g_quick.on || g_dig.on || !hotbar(lp, &h) || hand_moving(&h) || I32(h.supplies, 0x10) > 8) return;
    for (int y = g_bot.me.y - 4; y <= g_bot.me.y + 3 && y <= g_bp.at.y + g_bp.floor + 1 && put < 4; y++) for (int z = g_bot.me.z - 4; z <= g_bot.me.z + 4; z++) for (int x = g_bot.me.x - 4; x <= g_bot.me.x + 4 && put < 4; x++) {
        Cell c = {x, y, z};
        int i = plan_at(c), slot, way = 0;
        if (i < 0 || p->state[i] != C_TODO || i == g_job.i || is_later(i)) continue;
        const BKind *want = &p->kind[p->cell[i]];
        if (want->how != BY_BLOCK || put_rank(want) || want->touchy || on_wall(want) || !can_lean(want, c)) continue;
        float dx = (float)x + 0.5f - eye[0], dy = (float)y + 0.5f - eye[1], dz = (float)z + 0.5f - eye[2];
        if (dx * dx + dy * dy + dz * dz > 24.0f) continue;
        for (int k = g_bot.step > 0 ? g_bot.step - 1 : 0; k < b->steps && k < g_bot.step + 8 && !way; k++) way = b->path[k].x == x && b->path[k].z == z && y >= b->path[k].y && y <= b->path[k].y + 2;
        if (way || (whole(x - g_bot.me.x) <= 1 && whole(z - g_bot.me.z) <= 1 && y >= g_bot.me.y) || body_in(box, c) || stands_in(lp, c)) continue;
        slot = find_item(&h, g_bp.f.item[want->item].name, 0, 9);
        if (slot < 0 || (hand >= 0 && slot != hand)) continue;                /* one kind in a tick */
        uint8_t *block = PTR(stack_in(&h, slot), 0x18);
        Click k;
        if (click_find(lp, want, c, readable(block, 0x130) ? block : p->made[p->cell[i]], 0, &k) <= 0) continue;
        if (goes_by_view(want) && (size_of(wrapped(g_told[1] - k.yaw)) > 2.0f || size_of(g_told[0] - k.pitch) > 3.0f)) continue;
        if (hand < 0) { hand = slot; if (I32(h.supplies, 0x10) != slot) select_slot(&h, slot); }
        int32_t on[3] = {k.on.x, k.on.y, k.on.z};
        float view[2] = {k.pitch, k.yaw};
        click_on(lp, gm, on, k.side, k.spot, view);
        p->tries[i] |= 0x80;
        p->state[i] = (uint8_t)cell_state(i, c);
        if (p->state[i] == C_DONE) g_bp.f.done++; else later(i, 30);
        put++;
    }
}
static void build_some(uint8_t *self, uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    Plan *p = g_bp.p;
    BuildFacts *f = &g_bp.f;
    Hotbar h;
    (void)self;
    append(g_bot.name, 0, sizeof g_bot.name, f->loaded >= 0 ? f->build[f->loaded] : "");
    if (g_bot.now % 3 == 0 && !g_stock.on && !g_store.phase && g_bp.passes && !g_job.handed && !g_job.fetch && hand_free() && hotbar(lp, &h)) supply(lp, &h, 0);
    if (fetching() || handing(lp) || store_tick(lp, gm, b, box)) { g_job.since = g_job.moved = g_bot.now; return; }
    if (g_job.wait > 0) { g_job.wait--; stand(); return; }
    if (g_stock.on) { stock_some(lp); return; }
    if (g_job.phase == P_PICK) {
        int r;
        stand();
        if (has(lp, MC_IN_WATER)) keep_level(box, g_bot.level);
        if (g_bp.passes < 1) { g_bot.status = "Looking at the plan"; return; }
        if (f->done > g_job.most_done || !g_job.better_at) { g_job.most_done = f->done; g_job.least_help = g_help.n; g_job.better_at = g_bot.now; }
        else if (g_help.n < g_job.least_help) { g_job.least_help = g_help.n; g_job.better_at = g_bot.now; }
        r = g_job.closing ? -1 : job_find();
        if (r < 0 && !g_job.closing) g_job.better_at = g_bot.now;             /* it waits for you to bring something */
        else if (!g_job.closing && g_bot.now - g_job.better_at > 4800) {      /* four minutes of work and not one block more: enough */
            log_line("build: gets no further, done ", f->done, " of ", f->total);
            g_job.closing = 1; r = -1;
            for (int i = 0; i < p->w * p->h * p->d && !g_job.never[0]; i++) if (p->state[i] == C_TODO || p->state[i] == C_WRONG) { int kind = p->cell[i]; if (kind != BP_ANY && p->kind[kind].item < f->items) append(g_job.never, 0, sizeof g_job.never, f->item[p->kind[kind].item].name); }
        }
        if (r > 0) {
            g_job.phase = P_GO; g_job.since = g_bot.now; g_job.stand = 0; g_job.done_told = g_job.climbed = 0; g_job.flips = 0; g_job.had = -1; g_job.free = job_free();
            trip_mode(BUILDING);
            return;
        }
        if (g_bp.fresh < 2 && !g_job.closing) { g_bp.fresh++; g_bot.status = "Checking"; g_job.wait = 10; plan_fresh(); return; }      /* look at all of it once more before it says so */
        for (int left = g_help.n; left > 0; left--) {                         /* the pillars go away again: the nearest first, each from its top */
            int k = 0, least = 1 << 30;
            for (int q = 0; q < left; q++) { Cell o = g_help.at[q]; int far = job_far(o) * 4 - 9 * (o.y - g_bot.me.y); if (far < least) { least = far; k = q; } }
            { Cell o = g_help.at[k]; g_help.at[k] = g_help.at[left - 1]; g_help.at[left - 1] = o; k = left - 1; }      /* looked at: to the end */
            Cell c = g_help.at[k];
            const BKind *w = plan_wants(c);
            int there = look_at_cell(c)->kind == SOLID;
            if (there && w && w->how != BY_SKIP) continue;                    /* something else comes there: its own job, soon */
            if (there && g_job.fails < 6) {
                g_job.kind = JOB_BREAK; g_job.i = -1; g_job.at = c; g_job.phase = P_GO; g_job.since = g_bot.now; g_job.stand = 0;
                trip_mode(BUILDING);
                g_bot.status = "Cleaning up";
                return;
            }
            g_help.at[k] = g_help.at[--g_help.n]; g_job.fails = 0;
        }
        if (r == 0) { g_bot.status = "Waiting"; g_job.wait = 20; g_bp.fresh = 0; return; }
        if (f->done + f->blocked < f->total) {
            int most = -1;
            for (int i = 0; i < f->items && !g_job.closing; i++) if (f->item[i].need > f->item[i].have && (most < 0 || f->item[i].need - f->item[i].have > f->item[most].need - f->item[most].have)) most = i;
            g_bot.status = "Needs more blocks";
            if (most >= 0) {
                char name[34], words[80];
                pretty(name, sizeof name, f->item[most].name[0] == '*' ? "hoe" : f->item[most].name, f->item[most].name[0] == '*' ? 3 : length(f->item[most].name));
                int at = append(words, 0, sizeof words, "Get "), n = f->item[most].need - f->item[most].have;
                at = append_int(words, at, sizeof words, n);
                at = append(words, at, sizeof words, " more ");
                append(words, at, sizeof words, name);
                if (f->makes && g_job.full) append(words, 0, sizeof words, "Your bag is full: put away what this build does not need");
                append(g_bot.detail, 0, sizeof g_bot.detail, words);
                if (!g_job.missing_told) popup("Build", words);
                g_job.missing_told = 1;
            }
            else if (g_job.closing && g_job.push_told) { build_end("Something alive is stuck where a block goes: the rest stands"); return; }
            else if (g_job.never[0]) {                                        /* everything else stands */
                char name[34], words[96];
                pretty(name, sizeof name, g_job.never, length(g_job.never));
                int at = append(words, 0, sizeof words, "Done, all but ");
                at = append_int(words, at, sizeof words, f->total - f->done - f->blocked);
                at = append(words, at, sizeof words, " it cannot put there: ");
                append(words, at, sizeof words, name);
                build_end(words);
                return;
            }
            g_job.wait = 20; g_bp.fresh = 0;
            return;
        }
        if (g_job.closing) { build_end(g_job.push_told ? "Something alive is stuck where a block goes: the rest stands" : "It gets no further with this build"); return; }
        build_end(f->blocked ? "Done, but something stood in the way (violet)" : "Done!");
        return;
    }
    Cell c = g_job.at;
    if (!same_cell(g_job.stood, g_bot.me) || g_dig.on) { g_job.stood = g_bot.me; g_job.moved = g_bot.now; }
    if (g_job.moved < g_job.since) g_job.moved = g_job.since;
    if (g_bot.now - g_job.moved > 160 && !g_job.push_on) {                                      /* whatever it is: something else first */
        log_line("build: gets nowhere, x ", c.x, " y ", c.y); log_line("  phase ", g_job.phase, " kind ", g_job.kind); log_line("  stands at x ", g_bot.me.x, " z ", g_bot.me.z);
        if (g_job.i >= 0) later(g_job.i, 200); else g_job.fails += 2;
        g_trip.turn = g_trip.leg = 0; job_over(0);
        return;
    }
    if (g_bot.now - g_job.since > 900) { log_line("build: gives up on a block for now, x ", c.x, " y ", c.y); if (g_job.i >= 0) later(g_job.i, 1200); else g_job.fails += 2; job_over(g_job.i < 0 ? 15 : 0); return; }
    if (g_job.phase == P_GO) {
        g_bot.status = "On the way";
        if (!g_job.climbed && c.y > g_bot.me.y + 2) { g_job.climbed = 1; if (climb_try(lp, &h)) return; }      /* without blocks on the hotbar there is no way up */
        Cell at = standing(box);                                              /* on an edge that is not the cell its middle is in */
        int r = (has(lp, MC_ON_GROUND) || has(lp, MC_IN_WATER)) && job_reach(c, at.x, at.y, at.z) ? 1 : travel(lp, gm, b, box, c, 3);
        if (!r) { in_passing(lp, gm, b, box); return; }
        if (r < 0 || g_trip.fails > 2) {
            log_line("build: cannot get near, x ", c.x, " y ", c.y);
            if (g_job.stand) { g_job.stand = 0; if (g_job.i >= 0) later(g_job.i, 600); job_over(0); return; }
            if (g_job.i >= 0) later(g_job.i, 600); else g_job.fails += 2;
            if (++g_job.travel_fails > 5) { g_job.travel_fails = 0; g_job.brave = g_bot.now + 400; log_line("build: shut in, breaks a way out ", 0, "", 0); }
            job_over(g_job.i < 0 ? 15 : 0);
            return;
        }
        g_job.travel_fails = 0;
        g_job.phase = P_ACT; g_job.tick = 0;
    }
    stand();
    if (g_bot.now % 2 && walk_to(box, g_bot.me) < 0.2f) stand();
    if (g_job.kind == JOB_BREAK) {
        Known *k = look_at_cell(c);
        g_bot.status = "Making room";
        Cell on = {c.x, c.y + 1, c.z};
        Someone *who = g_job.i >= 0 && !g_dig.on ? stands_in(lp, on) : 0;
        if (who) { make_way(lp, gm, b, box, who, on); return; }               /* or he falls into the hole, and there he stays */
        if (k->kind != SOLID) g_dig_soft = c;
        int careful = g_careful;
        g_careful = 0;
        int r = k->kind == AIR || k->kind == WATER || k->kind == LAVA ? 0 : dig(lp, gm, c);
        g_careful = careful;
        if (r > 0) return;
        dig_stop(gm);
        if (r < 0) { log_line("build: a block does not go away, x ", c.x, " y ", c.y); if (g_job.i >= 0 && is_never(g_job.i)) p->tries[g_job.i] |= 0x40; if (g_job.i >= 0) later(g_job.i, 900); else g_job.fails += 2; }
        else job_recheck();
        int i = g_job.i;
        if (r == 0 && i >= 0 && !is_later(i) && p->state[i] == C_TODO && put_rank(&p->kind[p->cell[i]]) == 0 && can_lean(&p->kind[p->cell[i]], c) && !waits_for_hopper(c)) {      /* and at once what belongs there: no open pit for animals to fall into, or for you */
            job_over(0);
            g_job.kind = JOB_PUT; g_job.i = i; g_job.at = c; g_job.phase = P_GO; g_job.since = g_bot.now; g_job.flips = 0; g_job.had = -1; g_job.free = job_free();
            trip_mode(BUILDING);
            return;
        }
        job_over(r < 0 && i < 0 ? 15 : 0);
        return;
    }
    if (g_dig.on) dig_stop(gm);
    if (!g_job.free && g_job.phase == P_ACT) {
        Someone *who = stands_in(lp, c);
        if (who) { make_way(lp, gm, b, box, who, c); return; }
    }
    if (!g_job.free && body_in(box, c)) {                                     /* it drifted into the place: back to the middle of its own */
        if (++g_job.flips > 40) { log_line("build: stands in the way of itself, x ", c.x, " y ", c.y); later(g_job.i, 60); job_over(0); return; }
        if (same_cell(g_bot.me, c)) g_job.phase = P_GO; else walk_to(box, g_bot.me);
        return;
    }
    if (g_job.kind == JOB_HELP) {
        g_bot.status = "Building a support";
        int count, slot = block_slot(lp, &h, &count);
        if (slot < 0) {
            if (climb_try(lp, &h)) return;
            if (!g_job.missing_told && !g_job.bag_dead) { popup("Build", "It needs some dirt or cobblestone to climb on"); g_job.missing_told = 1; }
            later(g_job.i, 400); job_over(10);
            return;
        }
        g_job.fails = 0;
        for (int s = 0; s < 6; s++) {
            Cell on = next_to(c, s);
            if (!leans(on)) continue;
            int r = put_block(lp, gm, c, on);
            if (r > 0) return;
            if (r < 0) later(g_job.i, 400);
            job_over(0);
            return;
        }
        later(g_job.i, 400); job_over(0);
        return;
    }
    const BKind *want = &p->kind[p->cell[g_job.i]];
    if (g_job.phase == P_CHECK) {                                             /* did it come, and the right way round? */
        g_bot.status = "Building";
        job_recheck();
        int s = p->state[g_job.i];
        if (s == C_DONE) { p->tries[g_job.i] &= 0xC0; job_over(0); return; }
        if (s == C_SET) {                                                     /* one click further, or nothing yet */
            int now = block_is(block_there(c))->set;
            if (now == g_job.had && g_bot.now - g_job.acted < 10 + g_slowest) return;
            if (now == g_job.had && ++p->tries[g_job.i] % 0x40 > 6) { log_line("build: cannot be set, x ", c.x, " y ", c.y); p->tries[g_job.i] = 0xC0; job_recheck(); job_over(0); return; }      /* a circuit holds it, or the server does not let it */
            if (g_job.had < 0) { job_over(0); return; }                      /* it was only just put there: its turn comes */
            g_job.phase = P_ACT; g_job.tick = 0; g_job.since = g_bot.now;
            return;
        }
        if (s == C_TODO && (want->how == BY_SOIL || want->how == BY_DOUBLE) && look_at_cell(c)->kind == SOLID && g_bot.now - g_job.acted > 1) { g_job.phase = P_ACT; g_job.tick = 0; g_job.since = g_bot.now; if ((++p->tries[g_job.i] & 0x3F) > 8) { later(g_job.i, 900); job_over(0); } return; }
        if (s == C_WRONG && want->how == BY_TURN) g_job.turn_by[is_word(want->name, length(want->name), "bed")] = (int8_t)((g_job.turn_by[is_word(want->name, length(want->name), "bed")] + 1) & 3);
        if (s == C_TODO && !g_job.free && stands_in(lp, c)) { later(g_job.i, 20); job_over(0); return; }      /* he walked into it in the last moment: no fault of the block */
        if (s == C_TODO && g_bot.now - g_job.acted < 10 + g_slowest) return;  /* it may still come */
        int times = ++p->tries[g_job.i] & 0x3F;
        if (s == C_TODO && g_quick.on && !on_wall(want)) quick_missed();
        int shelf = on_wall(want) && !leans(next_to(c, want->face ^ 1));      /* each try that fails may put one more on the shelf */
        if (times > (shelf ? 2 : 4)) {
            log_line("build: does not come out right, x ", c.x, " y ", c.y);
            char words[110];
            const BKind *is = block_is(block_there(c));
            int at = append(words, 0, sizeof words, "  there is ");
            at = append(words, at, sizeof words, is->name); at = append(words, at, sizeof words, " "); at = append_int(words, at, sizeof words, is->face);
            at = append(words, at, sizeof words, ", wanted "); at = append(words, at, sizeof words, want->name); append(words, at, sizeof words, " ");
            log_line(words, want->face, "", 0);
            if (times > 7 || shelf) { later(g_job.i, TRIED_OUT + 1000); append(g_job.never, 0, sizeof g_job.never, g_bp.f.item[want->item].name); }      /* that is how it is: no more of it */
            else later(g_job.i, 400);
        }
        job_over(0);
        return;
    }
    /* what is needed in the hand */
    char item[34];
    int hoe = want->how == BY_SOIL && look_at_cell(c)->kind == SOLID, set = p->state[g_job.i] == C_SET;
    if (hoe) append(item, 0, sizeof item, "*_hoe"); else item_of_kind(want, item, sizeof item);
    if (!hotbar(lp, &h)) return;
    g_bot.status = "Building";
    int slot = set && want->adjust == SET_CLICK ? I32(h.supplies, 0x10) : find_item(&h, item, 0, 9);
    if (slot >= 0 && hand_moving(&h) && g_hand.moving >> slot & 1) { stand(); return; }      /* just now something else comes there */
    if (slot < 0) {
        if (bag_try(lp, &h, item) || store_try(lp, item)) return;
        g_job.fails = 0;
        later(g_job.i, 200);                                                  /* used up: the next pass says what is missing */
        job_over(0);
        return;
    }
    g_job.fails = 0;
    bag_worked(item);
    if (I32(h.supplies, 0x10) != slot) select_slot(&h, slot);
    uint8_t *stack = stack_in(&h, slot), *block = stack ? PTR(stack, 0x18) : 0;
    Click k;
    int r = click_find(lp, want, c, readable(block, 0x130) ? block : p->made[p->cell[g_job.i]], set, &k);      /* the items of repeaters, comparators and hoppers do not know their block */
    if (r <= 0) {                                                             /* not from here: some blocks go by where you stand */
        if (r == 0 && g_job.stand < 3) { g_job.stand++; g_job.phase = P_GO; trip_mode(BUILDING); return; }
        log_line(r ? "build: nothing to click on, x " : "build: no click gives the right way round, x ", c.x, " y ", c.y);
        if ((++p->tries[g_job.i] & 0x3F) > (r ? 30 : 5)) { later(g_job.i, TRIED_OUT + 1000); append(g_job.never, 0, sizeof g_job.never, item); } else later(g_job.i, r ? 100 : 600);
        job_over(0);
        return;
    }
    if (g_look.ticks <= 0) { g_look.pitch = ((float *)PTR(lp, OFF_ROTATION))[0]; g_look.yaw = ((float *)PTR(lp, OFF_ROTATION))[1]; }
    g_look.yaw = g_look.to_yaw = k.yaw; g_look.pitch = g_look.to_pitch = k.pitch; g_look.ticks = 4;
    int matters = goes_by_view(want) || set;
    if ((matters || !g_quick.on) && (size_of(wrapped(g_told[1] - k.yaw)) > 2.0f || size_of(g_told[0] - k.pitch) > 3.0f)) { if (++g_job.tick > 40) { later(g_job.i, 200); job_over(0); } return; }      /* the server has to hear it first */
    if (!set && on_wall(want) && !leans(k.on)) {                              /* a shelf: the server has to know that you sneak, or it puts the thing in there */
        if (g_sneak.until <= g_bot.now) g_sneak.since = g_bot.now;
        g_sneak.until = g_bot.now + 3;
        if (!g_sneak.down || g_bot.now - g_sneak.since < 7) return;
    }
    { int32_t on[3] = {k.on.x, k.on.y, k.on.z}; float view[2] = {k.pitch, k.yaw}; click_on(lp, gm, on, k.side, k.spot, view); }
    p->tries[g_job.i] |= 0x80;
    broken_forget(c);                                                         /* if it has to go again, that is not the server's doing */
    g_job.had = set ? block_is(block_there(c))->set : -1;
    g_job.acted = g_bot.now;
    g_job.phase = P_CHECK;
    g_bp.fresh = 0;
    g_job.missing_told = 0;
}

/* What can follow at once does: the next block is chosen, and looked at, in the tick in which the last one stands. */
static void build_tick(uint8_t *self, uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    g_quick.on = own_world() && g_quick.misses <= 12;
    g_quick.far = g_quick.on && is_creative(lp);
    for (int n = 0; n < (g_quick.on ? 16 : 3); n++) {
        int before = g_job.phase;
        build_some(self, lp, gm, b, box);
        if (!g_bp.on || g_job.wait > 0 || g_job.fetch || g_dig.on) return;
        if (before == P_CHECK && g_job.phase == P_PICK && !g_job.fails) continue;
        if (g_quick.on && before != P_CHECK && g_job.phase == P_CHECK) { job_recheck(); if (g_bp.p->state[g_job.i] == C_DONE) continue; }      /* it stands already */
        if (before == P_PICK && g_job.phase == P_GO && job_reach(g_job.at, g_bot.me.x, g_bot.me.y, g_bot.me.z) && has(lp, MC_ON_GROUND)) continue;
        return;
    }
}

/* ---- the card on the screen -------------------------------------------------------------------------------------------------------------------- */

/* The game's own picture of an item, as in the inventory. */
static void icon(int row, float x, float y, float scale) {
    typedef void *(*get_fn)(void);
    typedef void (*make_fn)(void *);
    typedef void (*copy_fn)(void *, const void *);
    typedef void (*icon_fn)(void *, void *, void *, float, float, float, int);
    static uint8_t stack[0x140] __attribute__((aligned(16)));
    static uint8_t *list;
    static int16_t where[BF_ITEMS];                                           /* its place in the creative inventory + 1; -1: not there */
    uint8_t *lp = local_player(), *a = PTR(lp, OFF_PLAYER_CREATIVE), *e = PTR(lp, OFF_PLAYER_CREATIVE + 8);
    if (e <= a || e - a > 0x80 * 20000 || !readable(a, 0x80) || !readable(e - 0x80, 0x80)) return;
    if (list != a || g_bp.new_icons) { memset(where, 0, sizeof where); list = a; g_bp.new_icons = 0; }
    if (!where[row]) {
        const char *want = g_bp.f.item[row].name;
        where[row] = -1;
        for (uint8_t *k = a; k < e; k += 0x80) {
            uint64_t n;
            uint8_t **held = (uint8_t **)PTR(k, 8);                           /* whatever its count says */
            const char *s = readable(held, 8) && readable(*held, 0x230) ? plain_name(*held, &n) : 0;
            if (s && item_fits(want, s, n)) { where[row] = (int16_t)((k - a) / 0x80 + 1); break; }
        }
    }
    void *ui[4] = {0, 0, CALL(get_fn, RVA_GET_SCREEN_CTX)(), 0};
    if (where[row] < 1 || !ui[2]) return;
    memset(stack, 0, sizeof stack);
    CALL(make_fn, RVA_STACK_CTOR)(stack);
    CALL(copy_fn, RVA_STACK_ASSIGN)(stack, a + 0x80 * (where[row] - 1));
    stack[0xBC] = 0;                                                          /* no shine */
    ((icon_fn)(game_base() + MC_ITEM_ICON))(ui, PTR(dll_base(), RVA_CLIENT_INSTANCE), stack, x, y, scale, 90);
    CALL(make_fn, RVA_STACK_DTOR)(stack);
}
static void need_text(int row, char *out, int cap) {
    const BuildItem *it = &g_bp.f.item[row];
    const char *s = it->name[0] == '*' ? "hoe" : it->name;
    char name[34];
    pretty(name, sizeof name, s, length(s));
    int at = append_int(out, 0, cap, it->need - it->have);
    at = append(out, at, cap, " ");
    append(out, at, cap, name);
}
/* "Repeater, delay 3": how it has to be set. */
static void set_text(const BKind *k, char *name, int cap) {
    int at = (int)length(name);
    uint64_t n = length(k->name);
    if (!k->adjust) return;
    if (k->adjust == SET_MORE || ends(k->name, n, "repeater")) { at = append(name, at, cap, k->adjust == SET_MORE ? ", " : ", delay "); at = append_int(name, at, cap, k->set + 1); if (k->adjust == SET_MORE) append(name, at, cap, " of them"); return; }
    append(name, at, cap, ends(k->name, n, "comparator") ? (k->set ? ", subtract" : ", compare") : ends(k->name, n, "detector") ? (k->set ? ", for night" : ", for day") : is_word(k->name, n, "lever") ? (k->set ? ", on" : ", off") : k->set ? ", open" : ", shut");
}
/* What the preview wants where you look: its name and picture under the crosshair, for building by hand. */
static void aimed_draw(float w, float h) {
    int i = g_bp.aimed;
    if (i < 0 || g_bp.on || !g_bp.passes) return;
    const BKind *k = &g_bp.p->kind[g_bp.p->cell[i]];
    if (k->item >= g_bp.f.items) return;
    const char *s = g_bp.f.item[k->item].name;
    char name[56];
    int have = g_bp.p->state[i] == C_TODO, set = g_bp.p->state[i] == C_SET;
    pretty(name, sizeof name, s, length(s));
    set_text(k, name, sizeof name);
    float size = 0.78f, tall = 15.0f, wide = text_width(name, size) + 25.0f, x = (w - wide) * 0.5f, y = h * 0.5f + 14.0f;
    draw_begin();
    card(x, y, x + wide, y + tall);
    rect(x, y + tall - 1.8f, x + wide, y + tall, have ? (Color){0.20f, 0.66f, 0.36f, 1.0f} : set ? (Color){0.13f, 0.48f, 0.90f, 1.0f} : RED);
    draw_end();
    text(x + 19.0f, y + (tall - text_height(size)) * 0.5f - 0.6f, name, size, have || set ? INK : RED);
    flush();
    icon(k->item, x + 3.0f, y + 0.6f, 0.8f);
}
/* Which cell of the plan you look at: the first one still to be built, and nothing real in front of it. */
static int plan_aimed(uint8_t *lp) {
    const float *eye = (const float *)PTR(lp, OFF_STATE), *turn = (const float *)PTR(lp, OFF_ROTATION);
    if (!g_bp.passes || !readable(eye, 12) || !readable(turn, 8)) return -1;
    float up = turn[0] * 0.01745329f, y = turn[1] * 0.01745329f, flat = sine(up + 1.57079633f), d[3] = {-sine(y) * flat, -sine(up), sine(y + 1.57079633f) * flat};
    for (int i = 1; i < 90; i++) {
        float f = (float)i * 0.08f;
        Cell c = {down(eye[0] + d[0] * f), down(eye[1] + d[1] * f), down(eye[2] + d[2] * f)};
        int at = plan_at(c);
        if (at >= 0 && (g_bp.p->state[at] == C_TODO || g_bp.p->state[at] == C_SHORT || g_bp.p->state[at] == C_SET) && in_layer(at / (g_bp.p->w * g_bp.p->d))) return at;
        Known *k = look_at_cell(c);
        if (k->kind == SOLID || k->kind == HARD) return -1;
    }
    return -1;
}

static void plan_draw(float w, float h) {
    BuildFacts *f = &g_bp.f;
    char first[64], second[96], third[32], name[56];
    int at;
    sheet_fetch();
    if (f->placing) {
        float a = text_width("Right click: put it here", 0.95f), b = text_width("Left click: turn it", 0.75f), wide = (a > b ? a : b) + 16.0f, tall = text_height(0.95f) + text_height(0.75f) + 10.0f, x = (w - wide) * 0.5f, y = h * 0.62f;
        draw_begin(); card(x, y, x + wide, y + tall); draw_end();
        text(x + 8.0f, y + 3.0f, "Right click: put it here", 0.95f, INK);
        text(x + 8.0f, y + 5.0f + text_height(0.95f), "Left click: turn it", 0.75f, GREY);
        flush();
        return;
    }
    aimed_draw(w, h);
    if (f->picking) {
        at = append_int(third, 0, sizeof third, f->chests); append(third, at, sizeof third, f->chests == 1 ? " chest" : " chests");
        float a = text_width("Open the chests with your materials", 0.95f), wide = a + 16.0f, tall = text_height(0.95f) + text_height(0.75f) + 10.0f, x = (w - wide) * 0.5f, y = h * 0.62f;
        draw_begin(); card(x, y, x + wide, y + tall); draw_end();
        text(x + 8.0f, y + 3.0f, "Open the chests with your materials", 0.95f, INK);
        text(x + 8.0f, y + 5.0f + text_height(0.95f), third, 0.75f, GREY);
        flush();
    }
    if (!f->placed && !g_bp.on) return;
    append(first, 0, sizeof first, f->loaded >= 0 ? f->build[f->loaded] : "Build");
    at = append_int(second, 0, sizeof second, f->done);
    at = append(second, at, sizeof second, " of ");
    at = append_int(second, at, sizeof second, f->total);
    if (g_bp.on && g_bot.status) { at = append(second, at, sizeof second, ", "); append(second, at, sizeof second, g_bot.status); }
    int row[6], rows = 0, more = 0;
    for (int i = 0; i < f->items; i++) if (f->item[i].need > f->item[i].have) { if (rows < 6) row[rows++] = i; else more++; }
    if (!g_bp.passes) rows = more = 0;
    third[0] = 0;
    if (rows) append(third, 0, sizeof third, "You still need");
    else if (g_bp.passes && f->done < f->total) append(third, 0, sizeof third, "You have all of it");
    float big = 0.9f, small = 0.72f, line = text_height(big), under = text_height(small), high = 13.5f, wide = text_width(first, big), v;
    if ((v = text_width(second, small)) > wide) wide = v;
    for (int i = 0; i < rows; i++) { need_text(row[i], name, sizeof name); if ((v = text_width(name, small) + 17.0f) > wide) wide = v; }
    wide += 14.0f;
    if (wide < 96.0f) wide = 96.0f;
    float x = 8.0f, y = h * 0.34f, head = line + under * (third[0] ? 2.0f : 1.0f) + 9.0f, tall = head + (float)rows * high + (more ? under + 1.0f : 0.0f) + 4.0f;
    draw_begin();
    card(x, y, x + wide, y + tall);
    rect(x, y + tall - 2.2f, x + wide * (f->total ? (float)f->done / (float)f->total : 0.0f), y + tall, (Color){0.20f, 0.66f, 0.36f, 1.0f});
    draw_end();
    text(x + 7.0f, y + 2.5f, first, big, INK);
    text(x + 7.0f, y + 3.5f + line, second, small, GREY);
    if (third[0]) text(x + 7.0f, y + 5.0f + line + under, third, small, rows ? RED : (Color){0.13f, 0.52f, 0.27f, 1.0f});
    for (int i = 0; i < rows; i++) { need_text(row[i], name, sizeof name); text(x + 22.0f, y + head + (float)i * high + (high - under) * 0.5f, name, small, INK); }
    if (more) { at = append(name, 0, sizeof name, "and "); at = append_int(name, at, sizeof name, more); append(name, at, sizeof name, " more"); text(x + 22.0f, y + head + (float)rows * high, name, small, GREY); }
    flush();
    for (int i = 0; i < rows; i++) icon(row[i], x + 6.0f, y + head + (float)i * high, 0.78f);
}

/* ---- what the menu calls -------------------------------------------------------------------------------------------------------------------------- */

static void plan_remove(void) { g_bp.f.placed = g_bp.f.placing = 0; g_bp.want = 0; if (g_bp.on) build_end(0); plan_fresh(); }

/* Called by the menu while it draws. */
void *bots_build(int what, const void *more) {
    BuildFacts *f = &g_bp.f;
    static int began;
    int v = more ? *(const int *)more : 0;
    if (!began) { began = 1; f->loaded = -1; g_dig_soft.y = -999; files_look(); }
    if (what == BD_FILES) { files_look(); append(f->note, 0, sizeof f->note, ""); }
    if (what == BD_FOLDER) folder_open();
    if (what == BD_LOAD && v >= 0 && v < f->builds) {
        const char *bad = 0;
        plan_remove();
        if (v < READY) { if (plan_memory()) ready_make(v); else bad = "Not enough memory"; }
        else bad = file_load(v);
        if (!bad && !g_bp.p->kinds) bad = "This file has no blocks";
        if (bad) { f->loaded = -1; if (g_bp.p) g_bp.p->kinds = 0; append(f->note, 0, sizeof f->note, bad); }
        else { f->loaded = v; f->note[0] = 0; plan_ready(); g_bp.back = 1; }
    }
    if (g_bp.p && g_bp.p->kinds && f->loaded >= 0) {
        if (what == BD_PLACE) { plan_remove(); g_bp.back = 0; f->placing = 1; g_bp.was_left = g_bp.was_right = 1; }
        if (what == BD_TURN) { plan_turn(); if (f->placed && !f->placing) place_save(1); }
        if (what == BD_MOVE && f->placed) { const int *by = more; g_bp.at.x += by[0]; g_bp.at.y += by[1]; g_bp.at.z += by[2]; plan_fresh(); place_save(1); }
        if (what == BD_START && f->placed && !f->placing) g_bp.want = 1;
        if (what == BD_LAYERS) { f->layers ^= 1; if (g_bp.passes) quads_make(); }
        if (what == BD_KEEP) { f->keep ^= 1; plan_fresh(); }
    }
    if (what == BD_STOP) g_bp.want = 2;
    if (what == BD_CHESTS && local_player()) f->picking ^= 1;
    if (what == BD_STOCK && f->placed && !f->placing && f->makes && !g_bp.on) g_bp.want = 3;
    if (what == BD_START || what == BD_STOCK) f->picking = 0;
    if (what == BD_FORGET) store_forget();
    if (what == BD_ENCHANT) {
        uint8_t *lp = local_player(), *held;
        const Enchants *e = more;
        uint64_t n;
        Hotbar h;
        f->enchant = EN_NO_WAY;
        if (lp && hand_alive() && hotbar(lp, &h)) {
            int slot = I32(h.supplies, 0x10), at = 0;
            held = slot >= 0 && slot < 9 ? stack_in(&h, slot) : 0;
            const char *s = plain_name(item_of(held), &n);
            f->enchant = !s ? EN_EMPTY : !hand_free() || g_hand.send ? EN_BUSY : EN_DONE;
            if (f->enchant == EN_DONE) {
                char name[34];
                while (at < (int)n && at < 33) { name[at] = s[at]; at++; }
                name[at] = 0;
                g_enchants_ = *e;
                if (g_enchants_.n > 48) g_enchants_.n = 48;
                hand_begin(); hand_op(H_ENCHANT, slot, slot, name); hand_go(&h);
            }
        }
    }
    if (what == BD_REMOVE) { plan_remove(); place_save(0); g_bp.back = 0; }
    f->x = g_bp.at.x; f->y = g_bp.at.y; f->z = g_bp.at.z;
    f->turn = g_bp.turn;
    f->going = g_bp.on || g_bp.want == 1 || g_bp.want == 3;
    f->stocking = g_bp.want == 3 || (g_bp.on && g_stock.on);
    f->in_world = local_player() != 0;
    append(f->status, 0, sizeof f->status, g_bp.on && g_bot.status ? g_bot.status : "");
    return f;
}
