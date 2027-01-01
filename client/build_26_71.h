/*
 * Building: a plan (one that comes with the client, or from a file), where it goes, what is missing, and the bot that builds it.
 *
 * A plan is a box of cells. Each cell names a kind of block, or 0xFFFF: whatever is there may stay. Kinds are kept the way the
 * game saves them (Bedrock's names), with what matters of their states: which way they face, which half, which axis.
 * Which way a block ends up facing depends on where you stand, where you look and which spot you click, and every block has rules of
 * its own. The game has one function that knows them all (slot 0x280 of a block's type). So before each block the bot asks it, for
 * every side and view, and takes one that gives what the plan wants. Afterwards it reads the block that is there, and if the server
 * made something else of it, breaks it and tries again.
 */
#include "buildfacts_26_71.h"
#define MC_ITEM_ICON     0xE662270u  /* draws an item: (ui, client, stack, x, y, scale, layer) */
#define MC_OPEN_BAG      0x20FEBF0u  /* (ClientInstance): what the inventory key does */
#define RVA_TESS         0x3A75C0u
#define RVA_DRAW_CTX     0x3A75B8u
#define RVA_CAMERA_AT    0x3A7658u
#define RVA_MAT_WORLD    0x3A7688u   /* hidden behind walls */
#define RVA_RIGHT_DOWN   0x09CE40u

#define BP_KINDS 640
#define BP_ROOM  600000
#define BP_QUADS 9000
#define BP_ANY   0xFFFFu
enum { BY_SKIP, BY_BLOCK, BY_FLOOR, BY_WATER, BY_LAVA, BY_SOIL, BY_SEED, BY_TURN, BY_DOUBLE };       /* how it is put down; TURN: doors and beds, no Block to ask about */
enum { C_ANY, C_DONE, C_TODO, C_SHORT, C_WRONG, C_CLEAR, C_BLOCKED, C_SET };    /* SET: it is there, but set differently: a repeater's delay */
enum { SET_NOT, SET_CLICK, SET_MORE };                                        /* how it is set: by clicking it, or by adding more of the same (candles, snow) */
typedef struct { char name[42]; int8_t face, axis, top, set, lies; uint8_t upper, how, item, touchy, adjust, each; int all; } BKind;      /* set: -1 = does not matter; lies: a rail along x (0) or z (2); each: so many of the item in one block.
                                                                                 face: 0 down 1 up 2 north 3 south 4 west 5 east; -1 = does not matter */
typedef struct { int16_t x, y, z; uint8_t side, color, look, arms, hide; uint16_t far; } BQuad;      /* side 6: all of it. look: it has pictures. hide: these sides lie against something that covers them */
#define LOOK_QUADS 24
#define LOOK_STEPS 1024
typedef struct { float p[4][3], t[4][2]; uint8_t side, arm, tint, face, edge; } LQuad;     /* face: the way it looks, 6 = to both. side: 0 to 5 = a whole side, hidden behind the next block; 6 = always there. arm: only with a neighbour on that side, + 1 */
typedef struct { uint8_t ok, whole, arms, quads, parts; float split, low[3], high[3];      /* parts 2: one above the other, split there */
                 LQuad q[LOOK_QUADS]; } Look;
typedef struct {
    int w, h, d, kinds, total, sink;                                         /* sink: so many layers go into the ground */
    BKind kind[BP_KINDS];
    uint16_t cell[BP_ROOM];
    uint8_t tree[BP_ROOM / 8 + 1];                                           /* a tree that grew there */
    uint8_t state[BP_ROOM], tries[BP_ROOM];                                  /* tries: 0x80 = the bot put something there */
    BQuad quad[BP_QUADS]; int quads;
    uint16_t order[BP_QUADS];
    uint8_t *made[BP_KINDS];                                                 /* a Block of each kind, in this world. Many items do not know theirs */
    Look look[BP_KINDS];                                                     /* what each kind looks like */
    struct { uint8_t *block; BKind is; } seen[256];
} Plan;
static struct {
    Plan *p;
    Cell at;
    int turn, w, d;                                                          /* w, d: as it is turned */
    int on, want, was_left, was_right, layer, floor;
    int scan, count_done, count_blocked, budget[BF_ITEMS], need[BF_ITEMS], fresh, passes, looked, new_icons, aimed, sorted, back;      /* back: look whether this build stood somewhere in this world */
    uint8_t can_make[BF_ITEMS];
    uint8_t *who;
    BuildFacts f;
    uint16_t file[BF_BUILDS][64];
} g_bp;

/* ---- small things ----------------------------------------------------------------------------------------------------- */

static const int8_t g_way[6][3] = {{0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
static int text_is(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static int is_word(const char *s, uint64_t n, const char *w) { uint64_t i = 0; while (i < n && w[i] == s[i]) i++; return i == n && !w[i]; }
static int begins(const char *s, const char *with) { while (*with && *s == *with) s++, with++; return !*with; }

/* "a=b c=d": what stands behind a word, or 0. */
static int swapped(const char *list, const char *s, uint64_t n, char *out, int cap) {
    while (*list) {
        uint64_t k = 0;
        while (list[k] != '=') k++;
        int same = k == n;
        for (uint64_t i = 0; same && i < n; i++) same = list[i] == s[i];
        list += k + 1;
        if (same) { int at = 0; while (*list && *list != ' ' && at + 1 < cap) out[at++] = *list++; out[at] = 0; return 1; }
        while (*list && *list != ' ') list++;
        while (*list == ' ') list++;
    }
    return 0;
}

/* Two names for one thing: a lamp that is on, a repeater with power, grass that grew over dirt. */
static const char SAME_NAMES[] = "flowing_water=water flowing_lava=lava powered_repeater=unpowered_repeater powered_comparator=unpowered_comparator lit_furnace=furnace lit_blast_furnace=blast_furnace "
    "lit_smoker=smoker lit_redstone_lamp=redstone_lamp unlit_redstone_torch=redstone_torch grass_block=dirt grass=dirt grass_path=dirt mycelium=dirt daylight_detector_inverted=daylight_detector "
    "lit_redstone_ore=redstone_ore lit_deepslate_redstone_ore=deepslate_redstone_ore cave_air=air void_air=air";
/* What you need in your hand, where that has another name. */
static const char ITEM_NAMES[] = "reeds=sugar_cane wheat=wheat_seeds carrots=carrot potatoes=potato beetroot=beetroot_seeds melon_stem=melon_seeds pumpkin_stem=pumpkin_seeds cocoa=cocoa_beans "
    "sweet_berry_bush=sweet_berries cave_vines=glow_berries cave_vines_body_with_berries=glow_berries cave_vines_head_with_berries=glow_berries torchflower_crop=torchflower_seeds pitcher_crop=pitcher_pod "
    "redstone_wire=redstone trip_wire=string unpowered_repeater=repeater unpowered_comparator=comparator water=water_bucket lava=lava_bucket farmland=dirt powder_snow=powder_snow_bucket "
    "standing_sign=oak_sign wall_sign=oak_sign darkoak_standing_sign=dark_oak_sign darkoak_wall_sign=dark_oak_sign standing_banner=banner wall_banner=banner bamboo_sapling=bamboo kelp=kelp";
static const char SKIPPED[] = "air structure_block piston_arm_collision sticky_piston_arm_collision moving_block fire soul_fire structure_void light_block bubble_column portal end_portal end_gateway frosted_ice "
    "invisible_bedrock info_update info_update2 reserved6 client_request_placeholder_block unknown";
static const char ON_FLOOR[] = "redstone_wire rail golden_rail detector_rail activator_rail unpowered_repeater unpowered_comparator snow_layer flower_pot cake dandelion poppy red_flower yellow_flower short_grass fern "
    "waterlily brewing_stand campfire soul_campfire reeds cactus bamboo bamboo_sapling kelp seagrass sea_pickle turtle_egg nether_sprouts crimson_roots warped_roots crimson_fungus warped_fungus "
    "red_mushroom brown_mushroom cornflower lily_of_the_valley oxeye_daisy azure_bluet blue_orchid allium red_tulip orange_tulip white_tulip pink_tulip sunflower lilac rose_bush peony tall_grass large_fern "
    "moss_carpet pale_moss_carpet deadbush azalea flowering_azalea pink_petals wildflowers";
static const char PETALS[] = "pink_petals wildflowers leaf_litter";
static const char SEEDS[] = "wheat carrots potatoes beetroot melon_stem pumpkin_stem torchflower_crop pitcher_crop nether_wart";

static int compass(const char *s, uint64_t n) {
    static const char names[6][6] = {"down", "up", "north", "south", "west", "east"};
    for (int i = 0; i < 6; i++) if (is_word(s, n, names[i])) return i;
    return -1;
}
static int turned(int face) { static const int8_t next[6] = {0, 1, 5, 4, 2, 3}; return face < 0 ? face : next[face]; }      /* a quarter to the right */
static float yaw_of(int face) { return face == 3 ? 0.0f : face == 4 ? 90.0f : face == 2 ? 180.0f : -90.0f; }

static void kind_new(BKind *k, const char *s, uint64_t n) {
    memset(k, 0, sizeof *k);
    k->face = k->axis = k->top = k->set = k->lies = -1;
    for (uint64_t i = 0; i < n; i++) if (s[i] == ':') { s += i + 1; n -= i + 1; break; }
    if (is_word(s, n, "daylight_detector") || is_word(s, n, "daylight_detector_inverted")) k->set = n > 17;
    if (swapped(SAME_NAMES, s, n, k->name, sizeof k->name)) return;
    for (uint64_t i = 0; i < n && i + 1 < sizeof k->name; i++) k->name[i] = s[i];
}

/* One state, as Bedrock names it. Everything that comes by itself (corners, connections, power, age) is left out. */
static void kind_state(BKind *k, const char *key, uint64_t n, const char *text, uint64_t tn, int v) {
    static const int8_t stairs[4] = {5, 4, 3, 2}, south_first[4] = {3, 4, 2, 5};
    if (listed("minecraft:cardinal_direction minecraft:facing_direction minecraft:block_face", key, n)) k->face = (int8_t)(text ? compass(text, tn) : v);
    else if (is_word(key, n, "facing_direction")) k->face = (int8_t)(v >= 0 && v < 6 ? v : -1);
    else if (is_word(key, n, "weirdo_direction")) k->face = stairs[v & 3];
    else if (is_word(key, n, "direction")) k->face = ends(k->name, length(k->name), "trapdoor") ? stairs[v & 3] : south_first[v & 3];
    else if (is_word(key, n, "torch_facing_direction") && text) k->face = (int8_t)(compass(text, tn) < 0 ? 1 : compass(text, tn));
    else if (is_word(key, n, "lever_direction") && text) k->face = (int8_t)(tn > 5 && text[0] == 'u' ? 1 : tn > 5 && text[0] == 'd' ? 0 : compass(text, tn));
    else if (is_word(key, n, "pillar_axis") && text && tn == 1) k->axis = (int8_t)(text[0] - 'x');
    else if (listed("upside_down_bit hanging top_slot_bit", key, n)) k->top = v != 0;
    else if (is_word(key, n, "minecraft:vertical_half") && text) k->top = text[0] == 't';
    else if (listed("upper_block_bit head_piece_bit", key, n)) k->upper = v != 0;
    else if (is_word(key, n, "liquid_depth")) k->upper = v != 0;             /* it flowed there */
    else if (listed("repeater_delay output_subtract_bit open_bit candles cluster_count", key, n) || (is_word(key, n, "height") && text_is(k->name, "snow_layer")) || (is_word(key, n, "growth") && listed(PETALS, k->name, length(k->name)))) k->set = (int8_t)(v & 7);
    else if (is_word(key, n, "persistent_bit")) k->set = v != 0;              /* leaves somebody put there */
    else if (is_word(key, n, "turtle_egg_count") && text && tn > 2) k->set = text[0] == 'o' ? 0 : text[0] == 'f' ? 3 : text[1] == 'w' ? 1 : 2;
    else if (is_word(key, n, "rail_direction")) k->lies = v == 1 || v == 2 || v == 3 ? 0 : v == 0 || v == 4 || v == 5 ? 2 : -1;
}

/* How it is put down, and what for that. */
static void kind_sort(BKind *k) {
    const char *s = k->name;
    uint64_t n = length(s);
    if (k->upper || listed(SKIPPED, s, n)) k->how = BY_SKIP;
    else if (is_word(s, n, "water")) k->how = BY_WATER;
    else if (is_word(s, n, "lava")) k->how = BY_LAVA;
    else if (is_word(s, n, "farmland")) k->how = BY_SOIL;
    else if (listed(SEEDS, s, n)) k->how = BY_SEED;
    else if ((ends(s, n, "_door") && !ends(s, n, "trapdoor")) || is_word(s, n, "bed")) k->how = BY_TURN;
    else if (contains(s, n, "double_", 7) && contains(s, n, "slab", 4)) { k->how = BY_DOUBLE; k->top = -1; }
    else if (listed(ON_FLOOR, s, n) || ends(s, n, "_carpet") || ends(s, n, "_pressure_plate") || ends(s, n, "_sapling")) k->how = BY_FLOOR;
    else k->how = BY_BLOCK;
    int more = ends(s, n, "candle") || listed("sea_pickle turtle_egg snow_layer", s, n) || listed(PETALS, s, n);
    int opens = ends(s, n, "trapdoor") || ends(s, n, "fence_gate") || ends(s, n, "_door");
    k->adjust = k->set < 0 || k->how == BY_SKIP ? SET_NOT : more ? SET_MORE : listed("unpowered_repeater unpowered_comparator lever daylight_detector", s, n) || (opens && !begins(s, "iron_")) ? SET_CLICK : SET_NOT;
    if (!k->adjust) k->set = -1;
    k->each = (uint8_t)(k->how == BY_DOUBLE ? 2 : k->adjust == SET_MORE ? 1 + k->set : 1);
    k->touchy = listed("chest trapped_chest ender_chest barrel hopper dropper dispenser furnace blast_furnace smoker crafting_table crafter", s, n) || ends(s, n, "shulker_box");
}
static void item_of_kind(const BKind *k, char *out, int cap) {
    if (swapped(ITEM_NAMES, k->name, length(k->name), out, cap)) return;
    int at = 0;
    for (const char *s = k->name; *s && at + 1 < cap; s++) {
        if (k->how == BY_DOUBLE && begins(s, "double_")) s += 7;
        out[at++] = *s;
    }
    out[at] = 0;
    if (ends(out, (uint64_t)at, "_standing_sign")) append(out, at - 14, cap, "_sign");
    else if (ends(out, (uint64_t)at, "_wall_sign")) append(out, at - 10, cap, "_sign");
}

static int same_block(const BKind *want, const BKind *is) {
    return text_is(want->name, is->name) && want->upper == is->upper && (want->face < 0 || is->face < 0 || want->face == is->face)
        && (want->axis < 0 || is->axis < 0 || want->axis == is->axis) && (want->top < 0 || is->top < 0 || want->top == is->top);
}

/* What a Block in the world is. */
static uint8_t *tag_find(uint8_t *map, const char *want, uint8_t **all, int cap) {      /* want: that entry; else all of them, in `all`, and a 0 */
    uint8_t *head = readable(map, 24) ? PTR(map, 8) : 0, *stack[24];
    int n = 0, at = 0;
    if (!readable(head, 0x20)) return 0;
    stack[n++] = PTR(head, 8);
    for (int i = 0; n && i < 64; i++) {
        uint8_t *e = stack[--n];
        if (!readable(e, 0x78) || U8(e, 0x19)) continue;
        uint64_t k;
        const char *s = str_at(e + 0x20, 64, &k);
        if (s && want && is_word(s, k, want)) return e + 0x40;
        if (s && !want && at + 1 < cap) all[at++] = e;
        if (n < 22) { stack[n++] = PTR(e, 0); stack[n++] = PTR(e, 0x10); }
    }
    if (!want) all[at] = 0;
    return 0;
}
static const BKind *block_is(uint8_t *block) {
    Plan *p = g_bp.p;
    uint32_t h = (uint32_t)((uint64_t)block >> 4) * 0x9E3779B1u >> 24;
    if (p->seen[h].block == block) return &p->seen[h].is;
    BKind *k = &p->seen[h].is;
    uint64_t n;
    const char *s = readable(block, 0x130) && readable(PTR(block, 0x68), 0x200) ? block_name(block, &n) : 0;
    p->seen[h].block = block;
    kind_new(k, s ? s : "unknown", s ? n : 7);
    uint8_t *states = s ? tag_find(block + OFF_BLOCK_TAG, "states", 0, 0) : 0, *e[24];
    if (!states || U8(states, 0x28) != 10) return k;
    tag_find(states, 0, e, 24);
    for (int i = 0; e[i]; i++) {
        uint8_t *v = e[i] + 0x40;
        uint64_t tn = 0;
        const char *key = str_at(e[i] + 0x20, 64, &n), *text = U8(v, 0x28) == 8 ? str_at(v + 8, 64, &tn) : 0;
        if (key) kind_state(k, key, n, text, tn, U8(v, 0x28) == 1 ? U8(v, 8) : U8(v, 0x28) == 3 ? I32(v, 8) : 0);
    }
    return k;
}
static uint8_t *block_there(Cell c) { int32_t at[3] = {c.x, c.y, c.z}; return g_blocks.get(g_blocks.source, at); }

/* ---- making a plan ----------------------------------------------------------------------------------------------------- */

static Plan *plan_memory(void) {
    typedef void *(*new_fn)(uint64_t);
    if (!g_bp.p) { g_bp.p = CALL(new_fn, RVA_OPERATOR_NEW)(sizeof(Plan)); if (g_bp.p) memset(g_bp.p, 0, sizeof(Plan)); }
    return g_bp.p;
}
static int plan_new(int w, int h, int d) {
    Plan *p = plan_memory();
    if (!p || w < 1 || h < 1 || d < 1 || w > 512 || h > 384 || d > 512 || (int64_t)w * h * d > BP_ROOM) return 0;
    p->w = w; p->h = h; p->d = d; p->kinds = 0; p->sink = 0;
    for (int i = 0; i < w * h * d; i++) p->cell[i] = BP_ANY;
    return 1;
}
static int kind_add(const BKind *k) {
    Plan *p = g_bp.p;
    for (int i = 0; i < p->kinds; i++) {
        BKind *o = &p->kind[i];
        if (o->face == k->face && o->axis == k->axis && o->top == k->top && o->upper == k->upper && o->set == k->set && o->lies == k->lies && text_is(o->name, k->name)) return i;
    }
    if (p->kinds >= BP_KINDS) return -1;
    p->kind[p->kinds] = *k;
    kind_sort(&p->kind[p->kinds]);
    return p->kinds++;
}
static void plan_set(int x, int y, int z, int kind) { Plan *p = g_bp.p; if (x >= 0 && y >= 0 && z >= 0 && x < p->w && y < p->h && z < p->d && kind >= 0) p->cell[(y * p->d + z) * p->w + x] = (uint16_t)kind; }

/* ---- the ones that come with it: written as boxes ------------------------------------------------------------------------- */

static int mk(const char *name, int face, int axis, int top, int upper) {
    BKind k;
    kind_new(&k, name, length(name));
    k.face = (int8_t)face; k.axis = (int8_t)axis; k.top = (int8_t)top; k.upper = (uint8_t)upper;
    return kind_add(&k);
}
static void bx(int x0, int y0, int z0, int x1, int y1, int z1, int kind) { for (int y = y0; y <= y1; y++) for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) plan_set(x, y, z, kind); }
static void ring(int x0, int y, int z0, int x1, int z1, int kind) { bx(x0, y, z0, x1, y, z0, kind); bx(x0, y, z1, x1, y, z1, kind); bx(x0, y, z0, x0, y, z1, kind); bx(x1, y, z0, x1, y, z1, kind); }
#define M(name) mk(name, -1, -1, -1, 0)

static void make_wheat(void) {
    plan_new(11, 3, 11);
    g_bp.p->sink = 1;
    int air = M("air");
    bx(0, 1, 0, 10, 2, 10, air);
    bx(1, 0, 1, 9, 0, 9, M("farmland"));
    ring(0, 0, 0, 10, 10, M("dirt"));
    plan_set(5, 0, 5, M("water"));
    bx(1, 1, 1, 9, 1, 9, M("wheat"));
    plan_set(5, 1, 5, air);
    ring(0, 1, 0, 10, 10, M("oak_fence"));
    plan_set(5, 1, 10, mk("fence_gate", 3, -1, -1, 0));
    int torch = mk("torch", 1, -1, -1, 0);
    plan_set(0, 2, 0, torch); plan_set(10, 2, 0, torch); plan_set(0, 2, 10, torch); plan_set(10, 2, 10, torch); plan_set(5, 2, 0, torch); plan_set(0, 2, 5, torch); plan_set(10, 2, 5, torch);
}

/* An observer sees the third piece of cane grow, the redstone behind it pushes all the pistons, the water takes the cane to the hopper. */
static void make_cane(void) {
    plan_new(10, 5, 5);
    g_bp.p->sink = 2;
    int stone = M("cobblestone"), glass = M("glass"), air = M("air");
    bx(0, 2, 0, 9, 4, 4, air);
    bx(1, 0, 3, 7, 0, 3, stone);                                              /* under the water */
    plan_set(8, 0, 3, mk("hopper", 5, -1, -1, 0));
    plan_set(9, 0, 3, M("chest"));
    plan_set(9, 1, 3, air);
    bx(0, 1, 1, 9, 1, 1, stone);
    bx(1, 1, 2, 8, 1, 2, M("dirt"));
    plan_set(0, 1, 2, stone); plan_set(9, 1, 2, stone); plan_set(0, 1, 3, stone);
    bx(0, 1, 4, 9, 1, 4, stone);
    bx(1, 1, 3, 8, 1, 3, air);
    plan_set(1, 1, 3, M("water"));
    bx(1, 2, 2, 8, 2, 2, M("reeds"));
    bx(1, 2, 0, 8, 3, 0, stone);
    bx(1, 2, 1, 8, 2, 1, stone);
    bx(1, 3, 1, 8, 3, 1, mk("piston", 2, -1, -1, 0));                         /* a piston's 2 pushes south */
    bx(1, 4, 1, 8, 4, 1, mk("observer", 3, -1, -1, 0));
    bx(1, 4, 0, 8, 4, 0, M("redstone_wire"));
    bx(0, 2, 4, 9, 4, 4, glass);
    bx(0, 2, 2, 0, 4, 3, glass); bx(9, 2, 2, 9, 4, 2, glass);
}

static void make_stone(void) {
    plan_new(6, 3, 3);
    int stone = M("cobblestone"), air = M("air");
    bx(0, 0, 0, 5, 1, 2, stone);
    bx(0, 2, 0, 5, 2, 2, air);
    plan_set(1, 1, 1, M("water"));
    plan_set(2, 1, 1, air); plan_set(2, 0, 1, air);                           /* the water falls in here and goes no further */
    plan_set(3, 1, 1, BP_ANY);                                                /* here the stone comes */
    plan_set(4, 1, 1, M("lava"));
    plan_set(3, 1, 2, air);                                                   /* the way in for your pickaxe */
}

static void make_house(void) {
    plan_new(7, 8, 7);
    g_bp.p->sink = 1;
    int planks = M("oak_planks"), air = M("air"), glass = M("glass"), log = mk("oak_log", -1, 1, -1, 0);
    bx(0, 1, 0, 6, 7, 6, air);
    bx(0, 0, 0, 6, 0, 6, planks);
    for (int y = 1; y < 4; y++) { ring(0, y, 0, 6, 6, planks); plan_set(0, y, 0, log); plan_set(6, y, 0, log); plan_set(0, y, 6, log); plan_set(6, y, 6, log); }
    bx(0, 2, 2, 0, 2, 4, glass); bx(6, 2, 2, 6, 2, 4, glass); bx(2, 2, 0, 4, 2, 0, glass);
    plan_set(1, 2, 6, glass); plan_set(5, 2, 6, glass);
    for (int i = 0; i < 3; i++) {
        bx(0, 4 + i, i, 6, 4 + i, i, mk("oak_stairs", 3, -1, 0, 0));          /* the roof climbs to the middle from both sides */
        bx(0, 4 + i, 6 - i, 6, 4 + i, 6 - i, mk("oak_stairs", 2, -1, 0, 0));
        bx(0, 4 + i, i + 1, 0, 4 + i, 5 - i, planks); bx(6, 4 + i, i + 1, 6, 4 + i, 5 - i, planks);
    }
    bx(0, 7, 3, 6, 7, 3, mk("oak_slab", -1, -1, 0, 0));
    bx(1, 6, 3, 5, 6, 3, planks);
    plan_set(3, 1, 6, mk("wooden_door", -1, -1, -1, 0)); plan_set(3, 2, 6, mk("wooden_door", -1, -1, -1, 1));
    plan_set(1, 1, 1, M("crafting_table"));
    plan_set(2, 1, 1, mk("furnace", 3, -1, -1, 0));
    plan_set(5, 1, 1, mk("chest", 3, -1, -1, 0)); plan_set(4, 1, 1, mk("chest", 3, -1, -1, 0));
    int torch = mk("torch", 1, -1, -1, 0);
    plan_set(1, 1, 5, torch); plan_set(5, 1, 5, torch);
}

static void make_portal(void) {
    plan_new(4, 5, 1);
    int o = M("obsidian"), stone = M("cobblestone");
    bx(1, 0, 0, 2, 0, 0, o); bx(0, 1, 0, 0, 3, 0, o); bx(3, 1, 0, 3, 3, 0, o); bx(1, 4, 0, 2, 4, 0, o);
    bx(1, 1, 0, 2, 3, 0, M("air"));
    plan_set(0, 0, 0, stone); plan_set(3, 0, 0, stone); plan_set(0, 4, 0, stone); plan_set(3, 4, 0, stone);
}

static void make_books(void) {
    plan_new(5, 2, 5);
    int air = M("air"), books = M("bookshelf");
    bx(0, 0, 0, 4, 1, 4, air);
    ring(0, 0, 0, 4, 4, books);
    plan_set(2, 0, 4, air);
    plan_set(2, 0, 2, M("enchanting_table"));
    int torch = mk("torch", 1, -1, -1, 0);
    plan_set(0, 1, 0, torch); plan_set(4, 1, 0, torch); plan_set(0, 1, 4, torch); plan_set(4, 1, 4, torch);
}

static void make_pen(void) {
    plan_new(9, 2, 9);
    bx(0, 0, 0, 8, 1, 8, M("air"));
    bx(1, 0, 1, 7, 1, 7, BP_ANY);
    ring(0, 0, 0, 8, 8, M("oak_fence"));
    plan_set(4, 0, 8, mk("fence_gate", 3, -1, -1, 0));
    int torch = mk("torch", 1, -1, -1, 0);
    plan_set(0, 1, 0, torch); plan_set(8, 1, 0, torch); plan_set(0, 1, 8, torch); plan_set(8, 1, 8, torch);
}

#define READY 7
static const char g_ready[READY][24] = {"Wheat Farm", "Sugar Cane Farm", "Stone Generator", "Starter House", "Nether Portal", "Enchanting Room", "Animal Pen"};
static void ready_make(int i) { if (i == 0) make_wheat(); else if (i == 1) make_cane(); else if (i == 2) make_stone(); else if (i == 3) make_house(); else if (i == 4) make_portal(); else if (i == 5) make_books(); else make_pen(); }

#undef M
#include "buildfile_26_71.h"
#include "buildbot_26_71.h"
