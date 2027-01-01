/*
 * What the blocks of a plan look like, for the preview: their real pictures, on their real shapes. Part of build_26_71.h.
 *
 * The game keeps the pictures of all blocks on one big sheet ("atlas.terrain"), and for every block where on it each of its sides is.
 * Its own functions say which side shows which picture (a furnace has one front) and how much room the block takes up (a slab is half
 * as high). They are asked once for each kind in the plan. What cannot be found out keeps the plain coloured cube.
 */
#define RVA_UI_NOW        0x3A75A8u   /* what the game draws a screen with. Only good while a screen is being drawn */
#define RVA_NAME_CTOR     0x00B900u   /* (a name with its hash, text) */
#define RVA_MATERIAL      0x024F40u   /* (name) -> how something is drawn */
#define RVA_MESH_PICTURE  0x037A30u   /* like RVA_RENDER_MESH, with a picture */
#define RVA_TESS_SPOT     0x02E9D0u   /* (tessellator, x, y, z, u, v) */
#define MC_BLOCK_LOOK     0x5F96160u  /* (Block) -> what it looks like: {its shape at 0x10, a list of six sides at 0x60} */
typedef struct { uint8_t *at, *owner, *at2, *owner2; } Picture;
static struct { Picture sheet; uint8_t **material; int64_t next; float white[2]; } g_sheet;      /* white: a white dot on it, for plain colours among the pictures */

static void give_back(uint8_t *owner) {
    typedef void (*fn)(void *);
    if (!owner) return;
    if (__atomic_sub_fetch((int32_t *)(owner + 8), 1, __ATOMIC_ACQ_REL)) return;
    (*(fn **)owner)[0](owner);
    if (!__atomic_sub_fetch((int32_t *)(owner + 12), 1, __ATOMIC_ACQ_REL)) (*(fn **)owner)[1](owner);
}

/* Fetches the sheet of pictures. Only while a screen is being drawn; every second again, because another texture pack brings another sheet. */
static void sheet_fetch(void) {
    typedef void *(*name_fn)(void *, const char *);
    typedef uint8_t **(*material_fn)(void *);
    typedef void *(*picture_fn)(void *, Picture *, void *, uint8_t);
    typedef int64_t (*now_fn)(void);
    int64_t now = CALL(now_fn, RVA_CLOCK_NOW_MS)();
    uint8_t *ui = PTR(dll_base(), RVA_UI_NOW);
    if (now < g_sheet.next || !readable(ui, 8) || !readable(*(void **)ui, ROOMY(VT_UI_PICTURE) + 8)) return;
    g_sheet.next = now + 1000;
    if (!g_sheet.material) {
        uint64_t name[8];
        memset(name, 0, sizeof name);
        CALL(name_fn, RVA_NAME_CTOR)(name, "particles_blend");                /* a picture, a colour, see-through, hidden behind walls. 15 letters: they lie in the name itself */
        g_sheet.material = CALL(material_fn, RVA_MATERIAL)(name);
    }
    struct { uint32_t from, none; char text[16]; uint64_t length, room, hash, whole; } where;
    static const char sheet[] = "atlas.terrain";
    uint64_t hash = 0xCBF29CE484222325ull;
    memset(&where, 0, sizeof where);
    for (int i = 0; sheet[i]; i++) { where.text[i] = sheet[i]; where.length++; hash = hash * 0x100000001B3ull ^ (uint64_t)sheet[i]; }
    where.room = 15; where.hash = hash; where.whole = 0xCBF29CE484222325ull * 0x100000001B3ull ^ hash;
    Picture got = {0, 0, 0, 0}, old = g_sheet.sheet;
    (*(picture_fn *)(*(uint8_t **)ui + ROOMY(VT_UI_PICTURE)))(ui, &got, &where, 0);
    g_sheet.sheet = got;
    if (got.at != old.at) g_bp.looked = 0;                                    /* another sheet: everything is somewhere else on it */
    give_back(old.owner2); give_back(old.owner);
}
static int sheet_there(void) {
    uint8_t *m = g_sheet.sheet.at && readable(g_sheet.material, 8) ? *g_sheet.material : 0;
    return m && readable(m, 0x50) && PTR(m, 0x48) != 0;
}

/* ---- the shapes -------------------------------------------------------------------------------------------------------- */

typedef struct { float u0, v0, u1, v1; } Spot;
/* Where on the sheet the picture of a side is. Three lists inside each other: sides, what the states change, and several to pick from. */
static int picture_of(uint8_t *look, int side, int variant, Spot *s) {
    uint8_t *a = PTR(look, 0x60), *e = PTR(look, 0x68);
    if (e <= a || (uint64_t)(e - a) % 0xD0 || e - a > 0xD0 * 64) return 0;
    int n = (int)((e - a) / 0xD0);
    a += 0xD0 * (side < n ? side : n - 1);
    if (!readable(a, 0xD0)) return 0;
    e = PTR(a, 0x70); a = PTR(a, 0x68);
    if (e <= a || (uint64_t)(e - a) % 24 || e - a > 24 * 4096) return 0;
    n = (int)((e - a) / 24);
    a += 24 * (variant >= 0 && variant < n ? variant : 0);
    if (!readable(a, 16)) return 0;
    e = PTR(a, 8); a = PTR(a, 0);
    if (e <= a || !readable(a, 0x60)) return 0;
    *s = *(Spot *)(a + 4);
    return s->u0 >= 0.0f && s->v0 >= 0.0f && s->u1 <= 1.0f && s->v1 <= 1.0f && s->u1 > s->u0 && s->v1 > s->v0;
}
/* A point of a side: where that is in its picture. */
static void spot_at(const Spot *s, int side, const float *p, int axis, float *out) {
    float u = side == 2 ? 1.0f - p[0] : side == 4 ? p[2] : side == 5 ? 1.0f - p[2] : p[0], v = side < 2 ? p[2] : 1.0f - p[1];
    if (axis == 0 && side < 4) { u = side < 2 ? p[2] : p[1]; v = p[0]; }      /* a log that lies down: its bark lies too */
    if (axis == 2 && side > 3) { u = p[1]; v = p[2]; }
    out[0] = s->u0 + (s->u1 - s->u0) * between(u, 0.0f, 1.0f);
    out[1] = s->v0 + (s->v1 - s->v0) * between(v, 0.0f, 1.0f);
}
static const uint8_t CORNERS[6][4] = {{0, 1, 5, 4}, {2, 6, 7, 3}, {0, 2, 3, 1}, {4, 5, 7, 6}, {0, 4, 6, 2}, {1, 3, 7, 5}};      /* going round each side. 1: x, 2: y, 4: z */
static LQuad *quad_new(Look *l, int side, int arm, int tint) {
    if (l->quads >= LOOK_QUADS) return 0;
    LQuad *q = &l->q[l->quads++];
    q->side = q->face = (uint8_t)side; q->arm = (uint8_t)arm; q->tint = (uint8_t)tint; q->edge = 0;
    return q;
}
static void add_box(Look *l, const Spot *six, const float *low, const float *high, int arm, int axis, const uint8_t *tint) {
    for (int s = 0; s < 6; s++) {
        int a = s < 2 ? 1 : s < 4 ? 2 : 0;
        float edge = s & 1 ? high[a] : low[a];
        LQuad *q = quad_new(l, l->whole ? s : 6, arm, tint[s]);
        if (!q) return;
        q->face = (uint8_t)s;
        q->edge = edge <= 0.0f || edge >= 1.0f;
        for (int i = 0; i < 4; i++) {
            int c = CORNERS[s][i];
            for (int k = 0; k < 3; k++) q->p[i][k] = c & (1 << k) ? high[k] : low[k];
            float in[3] = {q->p[i][0], q->p[i][1] - (low[1] >= 1.0f ? 1.0f : 0.0f), q->p[i][2]};      /* the upper half of a door starts anew */
            spot_at(&six[s], s, in, axis, q->t[i]);
            if (edge <= 0.0f || edge >= 1.0f) q->p[i][a] += s & 1 ? -0.01f : 0.01f;      /* or it flickers with the block next to it */
        }
    }
}
/* A picture standing upright from one point of the floor to another. */
static void add_sheet(Look *l, const Spot *s, float x0, float z0, float x1, float z1, float up, int tint) {
    LQuad *q = quad_new(l, 6, 0, tint);
    if (!q) return;
    for (int i = 0; i < 4; i++) {
        int right = i == 1 || i == 2, top = i > 1;
        q->p[i][0] = right ? x1 : x0; q->p[i][1] = (top ? 1.0f : 0.0f) + up; q->p[i][2] = right ? z1 : z0;
        q->t[i][0] = right ? s->u1 : s->u0; q->t[i][1] = top ? s->v0 : s->v1;
    }
}

enum { AS_IS, LEAF_GREEN, WATER_BLUE, WIRE_RED };                             /* pictures that are grey on the sheet: the game colours them */
static const float TINTS[4][3] = {{1, 1, 1}, {0.50f, 0.72f, 0.32f}, {0.26f, 0.46f, 0.95f}, {0.85f, 0.08f, 0.05f}};
static int tint_of(const char *s, int side) {
    uint64_t n = length(s);
    if (is_word(s, n, "grass_block")) return side == 1 ? LEAF_GREEN : AS_IS;
    if (listed("short_grass tall_grass fern large_fern vine waterlily", s, n)) return LEAF_GREEN;
    if (ends(s, n, "_leaves")) return listed("cherry_leaves azalea_leaves azalea_leaves_flowered pale_oak_leaves", s, n) ? AS_IS : LEAF_GREEN;
    return is_word(s, n, "water") ? WATER_BLUE : is_word(s, n, "redstone_wire") ? WIRE_RED : AS_IS;
}

static void look_make(Look *l, const BKind *k, uint8_t *block) {
    typedef uint8_t *(*look_fn)(void *);
    typedef int (*variant_fn)(void *, void *);
    typedef uint8_t (*side_fn)(void *, uint32_t, void *);
    typedef const float *(*box_fn)(void *, void *, float *);
    uint8_t *type = PTR(block, 0x68), *vt = *(uint8_t **)type;
    uint64_t n = length(k->name);
    uint32_t ask = ROOMY(MC_BLOCK_LOOK);
    if (!ask || !readable(vt, ROOMY(VT_BLOCK_SIDE) + 8)) return;
    uint8_t *look = ((look_fn)(game_base() + ask))(block), tint[6];
    if (!readable(look, 0x70)) return;
    int variant = (*(variant_fn *)(vt + ROOMY(VT_BLOCK_VARIANT)))(type, block), shape = I32(look, 0x10);
    Spot six[6];
    for (int s = 0; s < 6; s++) {
        if (!picture_of(look, (*(side_fn *)(vt + ROOMY(VT_BLOCK_SIDE)))(type, (uint32_t)s, block), variant, &six[s])) return;
        tint[s] = (uint8_t)tint_of(k->name, s);
    }
    float box[6] = {0, 0, 0, 1, 1, 1}, *low = l->low, *high = l->high;
    const float *b = (*(box_fn *)(vt + ROOMY(VT_BLOCK_BOX)))(type, block, box);
    if (!readable(b, 24)) b = box;
    int good = 1;
    for (int i = 0; i < 3; i++) if (!(b[i] >= -0.01f && b[i] < b[i + 3] && b[i + 3] <= 1.01f)) good = 0;
    for (int i = 0; i < 3; i++) { low[i] = good ? between(b[i], 0.0f, 1.0f) : 0.0f; high[i] = good ? between(b[i + 3], 0.0f, 1.0f) : 1.0f; }
    int fence = ends(k->name, n, "fence"), wall = ends(k->name, n, "_wall"), pane = ends(k->name, n, "_pane") || ends(k->name, n, "_bars");
    l->whole = 0;
    if (shape == 1 || shape == 155 || k->how == BY_SEED) {     /* plants: two pictures crossed, or four in rows */
        if (k->how == BY_SEED) for (int i = 0; i < 2; i++) {
            float at = i ? 0.75f : 0.25f;
            add_sheet(l, &six[2], at, 0.0f, at, 1.0f, -0.06f, tint[2]); add_sheet(l, &six[2], 0.0f, at, 1.0f, at, -0.06f, tint[2]);
        } else { add_sheet(l, &six[2], 0.1f, 0.1f, 0.9f, 0.9f, 0.0f, tint[2]); add_sheet(l, &six[2], 0.1f, 0.9f, 0.9f, 0.1f, 0.0f, tint[2]); }
        for (int i = 0; i < 3; i++) { low[i] = i == 1 ? 0.0f : 0.1f; high[i] = 0.9f; }
    } else if (listed("glow_lichen sculk_vein vine resin_clump", k->name, n)) {      /* a thin sheet on every block it lies on */
        for (int s = 0; s < 6; s++) {
            int a = s < 2 ? 1 : s < 4 ? 2 : 0;
            LQuad *q = quad_new(l, 6, s + 1, tint[s]);
            for (int i = 0; q && i < 4; i++) {
                for (int m = 0; m < 3; m++) q->p[i][m] = CORNERS[s][i] & (1 << m) ? 1.0f : 0.0f;
                q->p[i][a] = s & 1 ? 0.95f : 0.05f;
                spot_at(&six[s], s, q->p[i], -1, q->t[i]);
            }
        }
        l->arms = 2;
        for (int i = 0; i < 3; i++) { low[i] = 0.0f; high[i] = 1.0f; }
    } else if (ends(k->name, n, "_stairs")) {                                 /* half a block, and a quarter on the side it goes up to */
        float a[3] = {0, k->top == 1 ? 0.5f : 0.0f, 0}, c[3] = {1, k->top == 1 ? 1.0f : 0.5f, 1}, d[3] = {0, k->top == 1 ? 0.0f : 0.5f, 0}, e[3] = {1, k->top == 1 ? 0.5f : 1.0f, 1};
        add_box(l, six, a, c, 0, -1, tint);
        if (k->face >= 2) { if (k->face & 1) d[k->face > 3 ? 0 : 2] = 0.5f; else e[k->face > 3 ? 0 : 2] = 0.5f; }
        add_box(l, six, d, e, 0, -1, tint);
        for (int i = 0; i < 3; i++) { low[i] = 0.0f; high[i] = 1.0f; }
        l->parts = 2; l->split = 0.5f;
    } else if (fence || wall || pane) {                                       /* a post, and arms to its neighbours */
        float r = fence ? 0.125f : wall ? 0.25f : 0.0625f, t = fence ? 0.0625f : wall ? 0.1875f : 0.0625f;
        float a[3] = {0.5f - r, 0, 0.5f - r}, c[3] = {0.5f + r, 1, 0.5f + r};
        add_box(l, six, a, c, 0, -1, tint);
        for (int s = 2; s < 6; s++) {
            int along = s < 4 ? 2 : 0, across = 2 - along;
            for (int i = 0; i < (fence ? 2 : 1); i++) {                       /* only the two big sides of each bar */
                float y0 = fence ? (i ? 0.75f : 0.375f) : 0.0f, y1 = fence ? y0 + 0.1875f : wall ? 0.8125f : 1.0f;
                LQuad *q = quad_new(l, 6, s + 1, tint[2]);
                for (int j = 0; q && j < 4; j++) {
                    int right = j == 1 || j == 2, up = j > 1;
                    float *p = q->p[j];
                    p[along] = s & 1 ? (right ? 1.0f : 0.5f + r) : (right ? 0.5f - r : 0.0f);
                    p[across] = 0.5f + (wall ? t : 0.0f); p[1] = up ? y1 : y0;
                    spot_at(&six[2], along == 0 ? 3 : 4, p, -1, q->t[j]);
                }
            }
        }
        l->arms = 1;
        for (int i = 0; i < 3; i++) { low[i] = a[i]; high[i] = c[i]; }
    } else if (k->how == BY_TURN && ends(k->name, n, "_door")) {              /* both halves of a door, on one edge: west, north, east, south as it is turned. The lower picture is on the sides "down" and "up" */
        int edge = k->face == 4 ? 1 : k->face == 2 ? 2 : k->face == 5 ? 3 : 0, a0 = edge & 1 ? 2 : 0;
        for (int i = 0; i < 3; i++) { low[i] = 0.0f; high[i] = 1.0f; }
        if (edge < 2) high[a0] = 0.1825f; else low[a0] = 0.8175f;
        float a[3] = {low[0], 1.0f, low[2]}, c[3] = {high[0], 2.0f, high[2]};
        Spot under[6], over[6];
        for (int s = 0; s < 6; s++) { under[s] = six[0]; over[s] = six[2]; }
        add_box(l, under, low, high, 0, -1, tint); add_box(l, over, a, c, 0, -1, tint);
        high[1] = 2.0f;
        l->parts = 3;
    } else if (ends(k->name, n, "torch") || is_word(k->name, n, "lever")) {   /* a stick: two dots wide in the middle of its picture, wherever it hangs */
        Spot s = six[2], end;
        float w = (s.u1 - s.u0) / 16.0f, h = (s.v1 - s.v0) / 16.0f, mid = (low[1] + high[1]) * 0.5f;
        s.u0 += w * 7.0f; s.u1 = s.u0 + w * 2.0f; s.v0 += h * 6.0f; end = s; end.v1 = end.v0 + h * 2.0f;
        for (int i = 0; i < 3; i += 2) { float at = (low[i] + high[i]) * 0.5f; at = at < 0.4f ? 0.125f : at > 0.6f ? 0.875f : 0.5f; low[i] = at - 0.0625f; high[i] = at + 0.0625f; }
        low[1] = between(mid - 0.3125f, 0.0f, 0.375f); high[1] = low[1] + 0.625f;
        for (int side = 0; side < 6; side++) six[side] = side < 2 ? end : s;
        add_box(l, six, low, high, 0, -1, tint);
        for (int i = 0; i < 6; i++) for (int j = 0; j < 4; j++) {             /* all of that spot on every side */
            LQuad *q = &l->q[i];
            int c = CORNERS[i][j], right = c & (i == 4 || i == 5 ? 4 : 1), up = i < 2 ? !(c & 4) : c & 2;
            q->t[j][0] = right ? six[i].u1 : six[i].u0; q->t[j][1] = up ? six[i].v0 : six[i].v1;
        }
    } else {
        if (ends(k->name, n, "fence_gate")) { int a = k->face == 4 || k->face == 5 ? 0 : 2; low[a] = 0.4375f; high[a] = 0.5625f; low[1] = 0.3125f; }
        if (k->how == BY_WATER || k->how == BY_LAVA) high[1] = 0.875f;
        l->whole = low[0] < 0.01f && low[1] < 0.01f && low[2] < 0.01f && high[0] > 0.99f && high[1] > 0.99f && high[2] > 0.99f;
        add_box(l, six, low, high, 0, k->axis, tint);
    }
    l->ok = 1;
}

/* Looks through all blocks the world knows for those of the plan. The names of a type are the same for all its states, so this is quick. */
static void looks_find(uint8_t *lp) {
    Plan *p = g_bp.p;
    uint8_t *level = PTR(lp, OFF_LEVEL), *all, **a, **e, *type = 0;
    g_bp.looked = 1;
    memset(p->look, 0, sizeof p->look);
    memset(p->made, 0, sizeof p->made);
    g_sheet.white[0] = -1.0f;
    if (!readable(level, ROOMY(OFF_LEVEL_BLOCKS) + 8) || !readable(all = PTR(level, ROOMY(OFF_LEVEL_BLOCKS)), ROOMY(OFF_BLOCKS_LIST) + 16)) return;
    a = (uint8_t **)PTR(all, ROOMY(OFF_BLOCKS_LIST)); e = (uint8_t **)PTR(all, ROOMY(OFF_BLOCKS_LIST) + 8);
    if (e <= a || e - a > 400000 || !readable(a, 8) || !readable(e - 1, 8)) return;
    static uint16_t same[96];
    int n = 0, exact = 0;
    for (; a < e; a++) {
        uint8_t *b = *a;
        if (!b || !readable(b, 0x130)) continue;
        if (PTR(b, 0x68) != type) {
            type = PTR(b, 0x68);
            n = 0;
            uint64_t len;
            const char *s = readable(type, 0x200) ? block_name(b, &len) : 0;
            if (!s) continue;
            BKind is;
            kind_new(&is, s, len);
            exact = ends(s, len, is.name);
            if (text_is(is.name, "white_concrete")) {
                Look white;
                memset(&white, 0, sizeof white);
                look_make(&white, &is, b);
                if (white.ok) for (int i = 0; i < 2; i++) g_sheet.white[i] = (white.q[0].t[0][i] + white.q[0].t[2][i]) * 0.5f;
            }
            for (int i = 0; i < p->kinds && n < 96; i++) if (p->kind[i].how != BY_SKIP && (!p->made[i] || p->look[i].ok < (exact ? 2 : 1)) && text_is(p->kind[i].name, is.name)) same[n++] = (uint16_t)i;
        }
        for (int i = 0; i < n; i++) {
            int k = same[i];
            if (p->made[k] && p->look[k].ok >= (exact ? 2 : 1)) continue;
            const BKind *is = block_is(b);
            if (!same_block(&p->kind[k], is)) continue;
            int its = exact && (p->kind[k].set < 0 || is->set < 0 || p->kind[k].set == is->set) ? 2 : 1;      /* its very name and setting; or only another name for it, until that comes */
            if (!p->made[k] || (exact && its == 2)) p->made[k] = b;
            if (p->look[k].ok >= its) continue;
            memset(&p->look[k], 0, sizeof p->look[k]);
            look_make(&p->look[k], &p->kind[k], b);
            if (p->look[k].ok) p->look[k].ok = (uint8_t)its;
        }
    }
    if (g_bp.passes) quads_make();
}

/* ---- drawing them ---------------------------------------------------------------------------------------------------------- */

typedef void (*spot_fn)(void *, float, float, float, float, float);
/* A plain colour among the pictures: the whole of a side, or only a frame along its edges. */
static void plain_side(uint8_t *t, spot_fn put, const float o[4][3], int color, float strong, int frame) {
    typedef void (*color_fn)(void *, float, float, float, float);
    CALL(color_fn, RVA_TESS_COLOR)(t, g_shown[color].r, g_shown[color].g, g_shown[color].b, strong);
    float u = g_sheet.white[0], v = g_sheet.white[1], mid[3];
    for (int k = 0; k < 3; k++) mid[k] = (o[0][k] + o[1][k] + o[2][k] + o[3][k]) * 0.25f;
    for (int e = 0; e < (frame ? 4 : 1); e++) for (int j = 0; j < 4; j++) {
        const float *a = frame ? o[j == 0 || j == 3 ? e : (e + 1) & 3] : o[j];
        float in = frame && j > 1 ? 0.07f : 0.0f;
        put(t, a[0] + (mid[0] - a[0]) * in, a[1] + (mid[1] - a[1]) * in, a[2] + (mid[2] - a[2]) * in, u, v);
    }
}
/* The sides of the preview with their pictures. What is far comes first: one looks through what is near. */
static void looks_show(const float *eye) {
    typedef void (*begin_fn)(void *, uint8_t, int, uint8_t);
    typedef void (*color_fn)(void *, float, float, float, float);
    typedef void (*mesh_fn)(void *, void *, void *, void *);
    Plan *p = g_bp.p;
    uint8_t *t = PTR(dll_base(), RVA_TESS), *with = PTR(dll_base(), RVA_DRAW_CTX);
    spot_fn put = CALL(spot_fn, RVA_TESS_SPOT);
    color_fn paint = CALL(color_fn, RVA_TESS_COLOR);
    static int from[LOOK_STEPS + 2];
    int n = 0, open = 0, at[3] = {down(eye[0]), down(eye[1]), down(eye[2])};
    if (!t || !with) return;
    memset(from, 0, sizeof from);
    for (int i = 0; i < p->quads; i++) {
        BQuad *q = &p->quad[i];
        q->far = 0xFFFF;
        if (!q->look) continue;
        float d[3] = {(float)(g_bp.at.x + q->x) + 0.5f - eye[0], (float)(g_bp.at.y + q->y) + 0.5f - eye[1], (float)(g_bp.at.z + q->z) + 0.5f - eye[2]};
        if (q->side < 6) {                                                    /* its back is turned to you */
            int a = q->side < 2 ? 1 : q->side < 4 ? 2 : 0;
            if (q->side & 1 ? d[a] > -0.5f : d[a] < 0.5f) continue;
        }
        /* So many cells it is away, added up along the three axes. A cell that hides another one always lies fewer of them away: on a straight
         * line from the eye none of the three ever shrinks. By the distance itself a slab and the block next to it came in the wrong order. */
        int far = whole(g_bp.at.x + q->x - at[0]) + whole(g_bp.at.y + q->y + (q->hide == 0x80) - at[1]) + whole(g_bp.at.z + q->z - at[2]);
        q->far = (uint16_t)(far > LOOK_STEPS - 1 ? 0 : LOOK_STEPS - 1 - far);
        from[q->far + 1]++;
        n++;
    }
    for (int i = 0; i < LOOK_STEPS; i++) from[i + 1] += from[i];
    for (int i = 0; i < p->quads; i++) if (p->quad[i].far != 0xFFFF) p->order[from[p->quad[i].far]++] = (uint16_t)i;
    ink(1.0f, 1.0f, 1.0f, 1.0f);
    for (int i = 0; i <= n; i++) {
        if (open && (i == n || open > 3600)) { CALL(mesh_fn, RVA_MESH_PICTURE)(with, t, g_sheet.material, &g_sheet.sheet); open = 0; }
        if (i == n) break;
        const BQuad *q = &p->quad[p->order[i]];
        const Look *l = &p->look[p->cell[plan_index(q->x, q->y, q->z)]];
        float o[3] = {(float)(g_bp.at.x + q->x) - eye[0], (float)(g_bp.at.y + q->y) - eye[1], (float)(g_bp.at.z + q->z) - eye[2]}, v[4][3];
        int near = o[0] * o[0] + o[1] * o[1] + o[2] * o[2] < 196.0f, back = l->parts == 2 && o[1] + l->split < 0.0f;      /* stairs: seen from above, the lower half comes first */
        for (int turn = 0; turn < (l->parts == 2 ? 2 : 1); turn++) for (int j = 0; j < l->quads; j++) {
            const LQuad *r = &l->q[j];
            if (l->parts == 3 && (r->p[0][1] + r->p[2][1] > 2.0f) != (q->hide == 0x80)) continue;      /* a door: each half with its own cell */
            if (l->parts == 2 && ((r->p[0][1] + r->p[2][1]) * 0.5f < l->split) != (turn ? !back : back)) continue;
            if (q->side < 6 ? r->side != q->side : (r->arm && !(q->arms & (1 << (r->arm - 1)))) || (r->edge && q->hide & (1 << r->face))) continue;
            for (int k = 0; k < 4; k++) for (int m = 0; m < 3; m++) v[k][m] = o[m] + r->p[k][m];
            if (q->side == 6 && r->face < 6) { float d = v[0][r->face < 2 ? 1 : r->face < 4 ? 2 : 0]; if (r->face & 1 ? d > 0.0f : d < 0.0f) continue; }
            if (!open) CALL(begin_fn, RVA_TESS_BEGIN)(t, 1, 0, 0);
            const float *c = TINTS[r->tint];
            float shade = r->face == 0 ? 0.62f : r->face == 1 || r->face == 6 ? 1.0f : r->face < 4 ? 0.88f : 0.76f;      /* or all sides of a cube look the same */
            if (q->color == 1) paint(t, c[0] * shade * 0.70f, c[1] * shade, c[2] * shade * 0.74f, 0.88f);
            else paint(t, c[0] * shade, c[1] * shade * 0.55f, c[2] * shade * 0.53f, 0.88f);
            for (int k = 0; k < 4; k++) put(t, v[k][0], v[k][1], v[k][2], r->t[k][0], r->t[k][1]);
            open++;
            if (g_sheet.white[0] < 0.0f || r->face == 6) continue;
            plain_side(t, put, v, q->color, 0.13f, 0);                        /* a breath of green or red, or dark blocks would show neither */
            open++;
            if (near) { plain_side(t, put, v, q->color, 0.80f, 1); open += 4; }
        }
    }
}
