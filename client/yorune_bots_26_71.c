/*
 * BaseFinder and XrayBot.
 *
 * BaseFinder looks through the chunks around you for things players build, and groups what it finds into places.
 * XrayBot finds the blocks you picked, plans a way to them that never opens a block next to lava, walks and digs there,
 * and defends itself. It looks where it works without turning your camera.
 *
 * Built by build_bots.sh into a flat blob that patch_yorune_26_71.py places at .cgui + 0x40000. No imports, no relocations.
 * Setting names and tooltips stay within 15 letters: the client may free longer ones.
 */
#include <stdint.h>

#define BOTS_RVA             0x468000u
#define MY_RVA               BOTS_RVA
#define MY_ENTRY             "bots_entry_table"

void bots_register(void *manager);

__attribute__((naked, section(".text.entry")))
void bots_entry_table(void) {
    __asm__(".p2align 3\n jmp bots_register\n");
}

#include "yorune_shared_26_71.h"

#define RVA_REGISTER_EXTRAS  0x45C000u
#define RVA_DELTA_TIME       0x3BA31Cu
#define RVA_KEYS_DOWN        0x3BA338u   /* one byte for each key */
#define RVA_XRAY_TABLE       0x2FF970u   /* Xray's functions: how to know its module */
#define OFF_XRAY_LIST        0x68u       /* std::vector<std::string>, what .xray changes */
#define RVA_BOX_LINES        0x0111C0u   /* (low, high, 1, through walls) */
#define RVA_BOX_FILLED       0x011A60u   /* (low, high, 1, through walls, outline) */
#define RVA_LINE             0x010F70u   /* (from, to, through walls) */
#define HASH_BODY_TURN       0xD7F64BBAu
#define HASH_HEAD_TURN       0xBABE7211u
#define VT_DIG_START         0x08u       /* GameMode: (position, face, bool *done) */
#define VT_DIG_GO            0x18u       /*           (position, face, player position, bool *done) */
#define VT_DIG_STOP          0x20u       /*           (position) */
#define OFF_DIGGING          0xB62u      /* set while the player digs: without it, going on starts again */
#define MC_MOVE_INPUT        0x018B1887u /* MoveInputComponent, 0x64 bytes: the movement keys, +0x10 as they are held */
#define MC_EXTERNAL_DATA     0xA8A30F19u /* ExternalDataComponent, in the registry's own drawer: what the game asks about the player */
#define MC_DROP_SLOT         0x357F860u /* PlayerInventory: (slot, only clear it, all of it, container, scatter) */
#define OFF_BAG_EMPTY        0xE0u       /* Inventory: the first empty place, or -1 */

/* gcc may turn copying a struct into these */
void *memcpy(void *to, const void *from, uint64_t n) { uint8_t *a = to; const uint8_t *b = from; while (n--) *a++ = *b++; return to; }
void *memset(void *to, int v, uint64_t n) { volatile uint8_t *a = to; while (n--) *a++ = (uint8_t)v; return to; }

static float size_of(float v) { return v < 0.0f ? -v : v; }
static int whole(int v) { return v < 0 ? -v : v; }
static float between(float v, float low, float high) { return v < low ? low : v > high ? high : v; }

/* ---- knowing blocks --------------------------------------------------------------------------------------------- */

enum { AIR, SOFT, WATER, LAVA, SOLID, HARD, BAD };          /* SOFT is walked through; BAD hurts; HARD is never dug */
#define IS_WANTED   1u
#define IS_FALLING  2u
#define IS_TORCH    4u
#define IS_PLAIN    8u               /* a block can be put against it without using it */

typedef struct { uint8_t *block; float ticks; uint8_t kind, flags, sign, tool; } Known;     /* ticks < 0: not asked yet */
#define KNOWN       1024
#define NO_SIGN     255

typedef struct { int x, y, z; } Cell;

static int same_cell(Cell a, Cell b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

/* Is the name one of the words in the list? */
static int listed(const char *list, const char *s, uint64_t n) {
    while (*list) {
        uint64_t k = 0;
        while (list[k] && list[k] != ' ') k++;
        if (k == n) {
            uint64_t i = 0;
            while (i < n && list[i] == s[i]) i++;
            if (i == n) return 1;
        }
        list += k;
        while (*list == ' ') list++;
    }
    return 0;
}

static int contains(const char *s, uint64_t n, const char *what, uint64_t k) {
    for (uint64_t i = 0; k && i + k <= n; i++) {
        uint64_t j = 0;
        while (j < k && s[i + j] == what[j]) j++;
        if (j == k) return 1;
    }
    return 0;
}

static const char LIST_SOFT[] = "torch soul_torch copper_torch redstone_torch unlit_redstone_torch underwater_torch glow_lichen sculk_vein vine rail golden_rail "
    "detector_rail activator_rail redstone_wire tripwire trip_wire light_block structure_void";
static const char LIST_WATER[] = "water flowing_water seagrass kelp bubble_column";
static const char LIST_BAD[] = "fire soul_fire cactus magma web powder_snow sweet_berry_bush campfire soul_campfire wither_rose portal end_portal end_gateway pointed_dripstone";
static const char LIST_HARD[] = "bedrock barrier border_block allow deny jigsaw structure_block end_portal_frame reinforced_deepslate command_block chain_command_block "
    "repeating_command_block chest trapped_chest ender_chest barrel furnace lit_furnace blast_furnace smoker hopper dropper dispenser bed beacon enchanting_table "
    "brewing_stand anvil lodestone respawn_anchor crafting_table jukebox lectern mob_spawner spawner trial_spawner vault sculk_shrieker sculk_sensor unknown";
static const char LIST_BLOCKS[] = "cobblestone cobbled_deepslate dirt coarse_dirt stone deepslate netherrack andesite diorite granite tuff calcite blackstone basalt "
    "end_stone stone_bricks deepslate_bricks mossy_cobblestone packed_ice hardened_clay";
static const char LIST_TORCH[] = "torch soul_torch copper_torch underwater_torch";       /* what a falling block breaks on */
static const char LIST_FALLING[] = "sand red_sand gravel suspicious_sand suspicious_gravel";

/* What makes a place look lived in: points for one, and which switch it belongs to. */
typedef struct { char name[18]; uint8_t points, group; } Sign;
enum { STORAGE, REDSTONE, MAGIC, CRAFTING, FARM, VILLAGE };
static const Sign g_signs[] = {
    {"chest", 3, STORAGE}, {"trapped_chest", 5, STORAGE}, {"barrel", 3, STORAGE}, {"*shulker_box", 12, STORAGE}, {"ender_chest", 10, STORAGE}, {"hopper", 5, STORAGE},
    {"beacon", 25, MAGIC}, {"enchanting_table", 12, MAGIC}, {"brewing_stand", 5, MAGIC}, {"conduit", 20, MAGIC}, {"respawn_anchor", 10, MAGIC},
    {"lodestone", 8, MAGIC}, {"netherite_block", 30, MAGIC}, {"diamond_block", 20, MAGIC}, {"emerald_block", 15, MAGIC}, {"iron_block", 6, MAGIC}, {"bookshelf", 1, MAGIC},
    {"observer", 6, REDSTONE}, {"piston", 4, REDSTONE}, {"sticky_piston", 4, REDSTONE}, {"dispenser", 3, REDSTONE}, {"dropper", 4, REDSTONE},
    {"*_repeater", 3, REDSTONE}, {"*_comparator", 5, REDSTONE}, {"redstone_block", 4, REDSTONE}, {"slime", 5, REDSTONE}, {"honey_block", 5, REDSTONE},
    {"furnace", 2, CRAFTING}, {"lit_furnace", 4, CRAFTING}, {"blast_furnace", 2, CRAFTING}, {"smoker", 2, CRAFTING}, {"crafting_table", 2, CRAFTING}, {"*anvil", 8, CRAFTING},
    {"bed", 5, CRAFTING}, {"jukebox", 6, CRAFTING}, {"scaffolding", 4, CRAFTING}, {"noteblock", 4, CRAFTING},
    {"farmland", 1, FARM}, {"composter", 2, FARM}, {"beehive", 4, FARM}, {"ladder", 1, FARM}, {"*_planks", 1, FARM}, {"glass", 1, FARM},
    {"bell", 0, VILLAGE},
};
#define SIGNS       (sizeof g_signs / sizeof g_signs[0])

static uint8_t sign_of(const char *s, uint64_t n) {
    for (uint32_t i = 0; i < SIGNS; i++) {
        const char *want = g_signs[i].name;
        if (*want == '*' ? ends(s, n, want + 1) : length(want) == n && ends(s, n, want)) return (uint8_t)i;
    }
    return NO_SIGN;
}

/* ---- planning a way --------------------------------------------------------------------------------------------- */

#define NODES       20000
#define SLOTS       65536            /* a power of two */
#define LONGEST     400
#define GOALS       24
#define SPAN        62               /* how far from the start it may lead */
typedef struct { uint32_t key; uint16_t from; uint8_t closed, built; float cost, guess, breath; } Node;      /* built: it stands on a block it put there; breath: ticks without air by then */

/* One module's working memory; too big for the client's own, so it is asked for once. */
typedef struct {
    Known known[KNOWN];
    Known sky, floor;
    Node node[NODES];
    uint16_t slot[SLOTS], heap[NODES], place[NODES];
    int nodes, open;
    Cell start, goal, path[LONGEST];
    int dig_goal, steps;             /* dig_goal: 0 = a place, 1 = a block to dig, 2 = something lying there */
    int pass, quick, first_steps;
    float limit, eager;              /* no way that takes longer than this; how much it is drawn to the goal */
    Cell first[LONGEST], first_goal;
    Cell goals[GOALS];               /* dig_goal 4: any of these blocks, whichever is quickest */
    int goal_count, no_build, spent; /* spent: ticks used on looking for a better way */
    float cost;
} Brain;

static Brain *g_brain;
static uint8_t *g_self;             /* XrayBot */
static void *g_manager;
static uint32_t g_want;              /* which blocks XrayBot is after: one bit for each switch */
static uint8_t *g_lp;
static Blocks g_blocks;
static int g_may_swim;
static int g_have;                   /* blocks on the hotbar it may build with */
static int g_torches;                /* there are torches on the hotbar, and they may be used */
static float g_slow = 1.0f;          /* how much slower it digs in the place that is looked at: water, and nothing underfoot */

static Brain *brain(void) {
    typedef void *(*new_fn)(uint64_t);
    if (!g_brain) {
        Brain *b = CALL(new_fn, RVA_OPERATOR_NEW)(sizeof(Brain));
        if (!b) return 0;
        memset(b, 0, sizeof(Brain));
        b->sky.kind = AIR; b->floor.kind = HARD; b->sky.sign = b->floor.sign = NO_SIGN;
        g_brain = b;
    }
    return g_brain;
}

static void forget_blocks(void) { if (g_brain) memset(g_brain->known, 0, sizeof g_brain->known); }

static uint8_t *find_module(uint32_t table) {
    uint8_t *head = g_manager ? *(uint8_t **)g_manager : 0, *want = dll_base() + table, *stack[48];
    int n = 0;
    if (!readable(head, 0x20)) return 0;
    stack[n++] = PTR(head, 8);
    for (int i = 0; n && i < 600; i++) {
        uint8_t *at = stack[--n];
        if (!readable(at, 0x38) || U8(at, 0x19)) continue;
        uint8_t *mod = PTR(at, 0x28);
        if (readable(mod, 8) && PTR(mod, 0) == want) return mod;
        if (n < 46) { stack[n++] = PTR(at, 0); stack[n++] = PTR(at, 0x10); }
    }
    return 0;
}

static int on_xray_list(const char *s, uint64_t n) {
    uint8_t *xray = find_module(RVA_XRAY_TABLE);
    if (!readable(xray, 0x78)) return 0;
    uint8_t *at = PTR(xray, OFF_XRAY_LIST), *end = PTR(xray, OFF_XRAY_LIST + 8);
    if (end < at || (uint64_t)(end - at) > 256 * 32 || (end - at) % 32) return 0;
    for (; at < end; at += 32) {
        uint64_t k;
        const char *w = str_at(at, 64, &k);
        if (w && contains(s, n, w, k)) return 1;
    }
    return 0;
}

enum { W_DIAMOND, W_DEBRIS, W_EMERALD, W_GOLD, W_IRON, W_REDSTONE, W_LAPIS, W_COAL, W_COPPER, W_QUARTZ, W_XRAY, W_COUNT };
static const char g_ores[W_XRAY][16] = {"diamond_ore", "ancient_debris", "emerald_ore", "gold_ore", "iron_ore", "redstone_ore", "lapis_ore", "coal_ore", "copper_ore", "quartz_ore"};

static void learn(Known *k, uint8_t *block) {
    uint64_t n;
    k->block = block;
    k->ticks = -1.0f;
    k->kind = HARD;                                                          /* what cannot be read is left alone */
    k->flags = 0;
    k->sign = NO_SIGN;
    if (!readable(block, 0x70) || !readable(PTR(block, 0x68), 0x200)) return;
    const char *s = block_name(block, &n);
    if (!s) return;
    for (uint64_t i = 0; i < n; i++) if (s[i] == ':') { s += i + 1; n -= i + 1; break; }
    k->sign = sign_of(s, n);
    if (listed("air", s, n)) k->kind = AIR;
    else if (listed(LIST_WATER, s, n)) k->kind = WATER;
    else if (listed("lava flowing_lava", s, n)) k->kind = LAVA;
    else if (listed(LIST_SOFT, s, n)) k->kind = SOFT;
    else if (listed(LIST_BAD, s, n)) k->kind = BAD;
    else if (listed(LIST_HARD, s, n) || ends(s, n, "shulker_box")) k->kind = HARD;
    else k->kind = SOLID;
    if (listed(LIST_TORCH, s, n)) k->flags |= IS_TORCH;
    if (k->kind == SOLID ? !ends(s, n, "door") && !ends(s, n, "button") && !ends(s, n, "gate") && !listed("lever", s, n) : listed("bedrock barrier reinforced_deepslate", s, n)) k->flags |= IS_PLAIN;
    if (listed(LIST_FALLING, s, n) || ends(s, n, "concrete_powder")) k->flags |= IS_FALLING;
    if (k->kind != SOLID) return;
    for (int i = 0; i < W_XRAY; i++) if ((g_want >> i & 1) && ends(s, n, g_ores[i])) k->flags |= IS_WANTED;
    if ((g_want >> W_XRAY & 1) && on_xray_list(s, n)) k->flags |= IS_WANTED;
}

static Known *look(int x, int y, int z) {
    Brain *b = g_brain;
    if (y >= 320) return &b->sky;
    if (y < -64) return &b->floor;
    int32_t pos[3] = {x, y, z};
    uint8_t *block = g_blocks.get(g_blocks.source, pos);
    if (!block) return &b->floor;
    uint32_t h = (uint32_t)((uint64_t)block >> 4) * 0x9E3779B1u >> 22;
    for (int i = 0; i < 24; i++, h = (h + 1) & (KNOWN - 1)) {
        Known *k = &b->known[h];
        if (k->block == block) return k;
        if (!k->block || i == 23) { learn(k, block); return k; }
    }
    return &b->floor;
}

static Known *look_at_cell(Cell c) { return look(c.x, c.y, c.z); }

/* The game digs five times slower with the eyes in water, and five times slower again with nothing underfoot. */
static float slow_here(void) {
    float *state = (float *)PTR(g_lp, OFF_STATE), slow = has(g_lp, MC_ON_GROUND) ? 1.0f : 5.0f;
    return look(down(state[0]), down(state[1]), down(state[2]))->kind == WATER ? slow * 5.0f : slow;
}
static int g_head_wet, g_under;                                              /* g_under: ticks it has been without air */
static float slow_at(int x, int y, int z, int built) {
    g_head_wet = look(x, y + 1, z)->kind == WATER;
    int under = look(x, y - 1, z)->kind;
    return (built || under == SOLID || under == HARD ? 1.0f : 5.0f) * (g_head_wet ? 5.0f : 1.0f);
}

/* The tool on the hotbar that breaks it fastest, and how many ticks that takes. */
static float dig_ticks(Known *k) {
    Hotbar h;
    if (k->ticks >= 0.0f) return k->ticks;
    k->ticks = 100000.0f;
    k->tool = 0;
    if (!hotbar(g_lp, &h)) { k->ticks = -1.0f; return 100000.0f; }
    int slot = I32(h.supplies, 0x10);
    float most = 0.0f;
    k->tool = (uint8_t)slot;
    for (int i = 0; i < 9; i++) {
        int s = i == 0 ? slot : i <= slot ? i - 1 : i;
        I32(h.supplies, 0x10) = s;                                           /* the game looks at what is held */
        float v = break_speed(g_lp, k->block);
        if (v > most * 1.02f + 1e-7f && v < 1e6f) { most = v; k->tool = (uint8_t)s; }
    }
    I32(h.supplies, 0x10) = slot;
    most *= slow_here();                                                     /* as it would be on dry ground */
    if (most > 0.00001f) k->ticks = 1.0f / most;
    return k->ticks;
}

static void ask_tools_again(void) { for (int i = 0; i < KNOWN; i++) g_brain->known[i].ticks = -1.0f; }

#define NEVER       1e9f
#define TOO_HARD    400.0f           /* ticks: obsidian without the right pick, and the like */

#define WALK        4.6f             /* ticks for one block on foot */
#define SWIM        9.0f
#define DIVE        6.5f             /* straight up or down in water */
#define AIM         7.0f             /* turning to a block and starting on it */

/* How many ticks opening this block takes. Never next to lava; next to water only for a bot that may swim. */
static float cost_to_dig(int x, int y, int z, Known *k) {
    static const int8_t side[6][3] = {{0, 1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}};
    float ticks = dig_ticks(k), cost = 0.0f;
    if (ticks > TOO_HARD || (g_head_wet && ticks * g_slow > 100.0f)) return NEVER;                   /* that takes longer than one breath */
    for (int i = 0; i < 6; i++) {
        Known *n = look(x + side[i][0], y + side[i][1], z + side[i][2]);
        if (n->kind == LAVA) return NEVER;
        if (n->kind == WATER) { if (!g_may_swim) return NEVER; cost = 25.0f; }                       /* it will flow in */
        if (i == 0 && (n->flags & IS_FALLING)) cost += g_torches ? 30.0f : 60.0f;
    }
    return cost + AIM + ticks * g_slow;
}

/* What it costs to have the body in this place. */
static float cost_to_enter(int x, int y, int z) {
    Known *k = look(x, y, z);
    if (k->kind == AIR || k->kind == SOFT) return 0.0f;
    if (k->kind == WATER) return g_may_swim ? 2.0f : NEVER;
    return k->kind == SOLID ? cost_to_dig(x, y, z, k) : NEVER;
}

static int holds(Known *k) { return k->kind == SOLID || k->kind == HARD; }
static int lands(Known *k) { return holds(k) || (k->kind == WATER && g_may_swim); }       /* falling onto it is fine */
static int open_cell(Known *k) { return k->kind == AIR || k->kind == SOFT; }

static uint32_t key_of(Brain *b, int x, int y, int z) { return (uint32_t)(x - b->start.x + 64) | (uint32_t)(z - b->start.z + 64) << 7 | (uint32_t)(y + 64) << 14; }
static Cell cell_of(Brain *b, uint32_t key) { Cell c = {(int)(key & 127) - 64 + b->start.x, (int)(key >> 14) - 64, (int)(key >> 7 & 127) - 64 + b->start.z}; return c; }

static void heap_up(Brain *b, int i) {
    uint16_t me = b->heap[i];
    while (i > 0) {
        int up = (i - 1) / 2;
        if (b->node[b->heap[up]].guess <= b->node[me].guess) break;
        b->heap[i] = b->heap[up]; b->place[b->heap[i]] = (uint16_t)i; i = up;
    }
    b->heap[i] = me; b->place[me] = (uint16_t)i;
}

static int heap_take(Brain *b) {
    int first = b->heap[0], n = --b->open, i = 0;
    if (!n) return first;
    uint16_t me = b->heap[n];
    for (;;) {
        int down_ = i * 2 + 1;
        if (down_ >= n) break;
        if (down_ + 1 < n && b->node[b->heap[down_ + 1]].guess < b->node[b->heap[down_]].guess) down_++;
        if (b->node[b->heap[down_]].guess >= b->node[me].guess) break;
        b->heap[i] = b->heap[down_]; b->place[b->heap[i]] = (uint16_t)i; i = down_;
    }
    b->heap[i] = me; b->place[me] = (uint16_t)i;
    return first;
}

static float apart(Cell to, int x, int y, int z) {
    return WALK * (float)(whole(x - to.x) + whole(z - to.z)) + (to.y > y ? WALK : 2.0f) * (float)whole(y - to.y);
}
static float left_to_go(Brain *b, int x, int y, int z) {
    if (b->dig_goal == 3) return 0.0f;
    if (b->dig_goal != 4) return apart(b->goal, x, y, z);
    float least = 1e9f;
    for (int i = 0; i < b->goal_count; i++) { float v = apart(b->goals[i], x, y, z); if (v < least) least = v; }
    return least;
}

/* Places where it got stuck: not that way again for a while. */
#define AVOIDED     16
static struct { Cell at; int until; } g_avoid[AVOIDED];
static int g_avoids, g_now;
static void avoid(Cell c, int ticks) {
    int i = g_avoids++ % AVOIDED;
    g_avoid[i].at = c;
    g_avoid[i].until = g_now + ticks;
}
static int avoided(int x, int y, int z) {
    for (int i = 0; i < AVOIDED && i < g_avoids; i++) if (g_avoid[i].until > g_now && g_avoid[i].at.x == x && g_avoid[i].at.y == y && g_avoid[i].at.z == z) return 1;
    return 0;
}
static float g_breath;                                                       /* ticks without air when it gets to the place that is looked at */
static int g_built;                                                          /* the place that is looked at gets a floor put under it */

#define ARRIVED     0xFFFFFFFFu      /* not a place: the wanted block, dug */
static void put_node(Brain *b, int from, uint32_t key, float cost, float left) {
    if (cost + left >= b->limit) return;                                     /* the way that is known already is better */
    uint32_t h = key * 0x9E3779B1u >> 16;
    while (b->slot[h] && b->node[b->slot[h] - 1].key != key) h = (h + 1) & (SLOTS - 1);
    int i = b->slot[h] - 1;
    if (i >= 0) {
        if (b->node[i].closed || b->node[i].cost <= cost) return;
    } else {
        if (b->nodes >= NODES) return;
        i = b->nodes++;
        b->slot[h] = (uint16_t)(i + 1);
        b->node[i].key = key;
        b->node[i].closed = 0;
        b->place[i] = (uint16_t)b->open;
        b->heap[b->open++] = (uint16_t)i;
    }
    b->node[i].from = (uint16_t)(from + 1);
    b->node[i].cost = cost;
    b->node[i].built = (uint8_t)g_built;
    b->node[i].breath = g_breath;
    b->node[i].guess = cost + left * b->eager;
    heap_up(b, b->place[i]);
}

static void consider(Brain *b, int from, int x, int y, int z, float cost) {
    if (cost >= NEVER || whole(x - b->start.x) > SPAN || whole(z - b->start.z) > SPAN || y < -63 || y > 317 || (from >= 0 && g_avoids && avoided(x, y, z))) return;
    if (from >= 0) g_breath = look(x, y + 1, z)->kind == WATER ? b->node[from].breath + cost : 0.0f;
    if (g_breath > 220.0f && b->dig_goal != 3) return;                       /* it would not come up again */
    put_node(b, from, key_of(b, x, y, z), cost + (from < 0 ? 0.0f : b->node[from].cost), left_to_go(b, x, y, z));
}

/* Can the wanted block be dug from here? It has to touch the body, so nothing is in between. */
static int in_reach(int x, int y, int z, Cell t) {
    int away = whole(t.x - x) + whole(t.z - z);
    if (away == 1) return t.y == y || t.y == y + 1;
    return !away && (t.y == y + 2 || (t.y == y - 1 && lands(look(x, y - 2, z))));
}

static void plan_pass(Brain *b, int pass) {
    b->spent = 0;
    g_built = 0;
    g_breath = look(b->start.x, b->start.y + 1, b->start.z)->kind == WATER ? (float)g_under : 0.0f;
    memset(b->slot, 0, sizeof b->slot);
    b->nodes = b->open = 0;
    b->pass = pass;
    b->eager = pass ? 1.0f : b->quick ? 2.0f : 6.0f;
    consider(b, -1, b->start.x, b->start.y, b->start.z, 0.0f);
}

static void plan_begin(Brain *b, Cell from, Cell to, int dig) {
    b->start = from; b->goal = to; b->dig_goal = dig;
    b->steps = b->first_steps = 0;
    b->quick = b->no_build = 0;
    b->limit = NEVER;
    plan_pass(b, 0);
}

/* One quick pass only: for something that will not wait. */
static void plan_quick(Brain *b, Cell from, Cell to, int air) {
    plan_begin(b, from, to, 0);
    b->dig_goal = air ? 3 : 0;
    b->quick = 1;
    plan_pass(b, 0);
}

/* To whichever of some blocks is quickest to get. */
static void plan_any(Brain *b, Cell from) {
    b->no_build = 0;
    b->start = from; b->goal = b->goals[0]; b->dig_goal = 4;
    b->steps = b->first_steps = b->quick = 0;
    b->limit = NEVER;
    plan_pass(b, 0);
}

/* From a place under water back to air: straight up if that is open, or else as it came. */
static float way_up(int x, int y, int z, float came) {
    int deep = 1;
    while (deep < 40 && look(x, y + 1 + deep, z)->kind == WATER) deep++;
    float up = DIVE * (float)deep;
    return up < came && open_cell(look(x, y + 1 + deep, z)) ? up : came;
}

static int is_goal(Brain *b, int x, int y, int z) {
    if (b->dig_goal == 3) return open_cell(look(x, y + 1, z));               /* anywhere the head is in air */
    int flat = whole(x - b->goal.x) + whole(z - b->goal.z), up = b->goal.y - y;
    if (b->dig_goal == 5) return !flat && (up == 0 || up == 1);              /* right there */
    if (b->dig_goal == 6) return flat <= 4 && whole(up) <= 3;                /* about there */
    return b->dig_goal == 2 ? flat <= 1 && (up == 0 || (up == 1 && !flat)) : flat <= 1 && whole(up) <= 1;
}

/* The wanted block that is quickest to dig from here; -1 = none in reach. */
static int reach_any(Brain *b, int x, int y, int z, float *cost) {
    int best = -1, n = b->dig_goal == 4 ? b->goal_count : 1;
    *cost = NEVER;
    for (int i = 0; i < n; i++) {
        Cell g = b->dig_goal == 4 ? b->goals[i] : b->goal;
        if (!in_reach(x, y, z, g)) continue;
        float dig = cost_to_dig(g.x, g.y, g.z, look_at_cell(g));
        if (dig < *cost) { *cost = dig; best = i; }
    }
    return best;
}

/* What has to be built to get from a to b: 0 = nothing, 1 = a floor to step on, 2 = a block under its own feet. */
static int to_build(Cell a, Cell b, Cell *where) {
    Known *floor = look(b.x, b.y - 1, b.z);
    where->x = b.x; where->y = b.y - 1; where->z = b.z;
    if (a.x == b.x && a.z == b.z) return b.y == a.y + 1 && look_at_cell(a)->kind != WATER && !holds(floor) ? 2 : 0;
    return a.y == b.y && !holds(floor) && !(floor->kind == WATER && g_may_swim) && look_at_cell(b)->kind != WATER ? 1 : 0;
}

/* Both passes are done, or the second ran out of room: the best way there is. */
static int plan_end(Brain *b) {
    if (!b->first_steps) return -1;
    int build = 0;
    Cell w;
    for (int i = 0; i + 1 < b->first_steps; i++) build += to_build(b->first[i], b->first[i + 1], &w) != 0;
    if (build > g_have) {                                                    /* not enough blocks for that: a way without */
        b->no_build = 1;
        b->first_steps = 0;
        b->limit = NEVER;
        plan_pass(b, 0);
        return 0;
    }
    b->steps = b->first_steps;
    b->cost = b->limit;
    b->goal = b->first_goal;
    for (int i = 0; i < b->steps; i++) b->path[i] = b->first[i];
    return 1;
}

/* Works on the plan for a while. 1 = there is a way, 0 = not finished, -1 = there is none. */
static int plan_some(Brain *b, int most) {
    static const int8_t side[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    while (most--) {
        if (!b->open || b->nodes >= (b->pass ? NODES / 2 : NODES)) return g_slow = 1.0f, g_head_wet = 0, plan_end(b);
        int i = heap_take(b);
        Node *me = &b->node[i];
        me->closed = 1;
        Cell c = me->key == ARRIVED ? b->goal : cell_of(b, me->key);
        int x = c.x, y = c.y, z = c.z;
        if (me->key == ARRIVED || (b->dig_goal != 1 && b->dig_goal != 4 && is_goal(b, x, y, z))) {
            int n = 0, last = me->key == ARRIVED ? me->from : i + 1;
            for (int at = last; at; at = b->node[at - 1].from) n++;
            if (n <= LONGEST) {
                b->first_steps = n;
                b->first_goal = b->goal;
                if (me->key == ARRIVED && b->dig_goal == 4) {
                    Cell at = cell_of(b, b->node[last - 1].key);
                    float dig;
                    int which = (g_slow = slow_at(at.x, at.y, at.z, b->node[last - 1].built), reach_any(b, at.x, at.y, at.z, &dig));
                    if (which >= 0) b->first_goal = b->goals[which];
                }
                b->limit = me->cost;
                for (int at = last; at; at = b->node[at - 1].from) b->first[--n] = cell_of(b, b->node[at - 1].key);
            }
            if (b->pass || b->quick) return g_slow = 1.0f, g_head_wet = 0, plan_end(b);
            plan_pass(b, 1);                                                 /* a way is known; is there a faster one? */
            continue;
        }
        int built = me->built, may_build = g_have > 0 && !b->no_build && (built || (look(x, y - 1, z)->flags & IS_PLAIN));
        g_slow = slow_at(x, y, z, built);
        g_built = 0;
        if (b->dig_goal == 1 || b->dig_goal == 4) {
            float dig;
            /* a place under water has to be left again too */
            if (reach_any(b, x, y, z, &dig) >= 0 && (me->breath <= 0.0f || me->breath + dig + way_up(x, y, z, me->breath) < 265.0f)) put_node(b, i, ARRIVED, me->cost + dig, 0.0f);
        }
        int in_water = look(x, y, z)->kind == WATER;
        float roof = -1.0f;
        for (int d = 0; d < 4; d++) {
            int nx = x + side[d][0], nz = z + side[d][1];
            Known *floor = look(nx, y - 1, nz), *feet = look(nx, y, nz);
            float level = cost_to_enter(nx, y, nz), head = cost_to_enter(nx, y + 1, nz);
            if (level + head < NEVER) {
                if (may_build && !holds(floor) && (floor->kind == AIR || floor->kind == LAVA || (floor->kind == WATER && !g_may_swim))) {      /* put a floor there */
                    g_built = 1;
                    consider(b, i, nx, y, nz, WALK + 10.0f + level + head + (floor->kind == LAVA ? 25.0f : 0.0f));
                    g_built = 0;
                }
                if (holds(floor)) {
                    consider(b, i, nx, y, nz, (feet->kind == WATER ? SWIM : WALK) + level + head);
                    if (floor->kind == SOLID && holds(look(nx, y - 2, nz))) {                       /* a step down, dug */
                        float dig = cost_to_enter(nx, y - 1, nz);
                        if (dig < NEVER) consider(b, i, nx, y - 1, nz, WALK + 2.0f + level + head + dig);
                    }
                } else if (feet->kind == WATER || floor->kind == WATER) {
                    if (g_may_swim) consider(b, i, nx, y, nz, SWIM + level + head);
                } else if (open_cell(floor)) {
                    for (int k = 1; k <= 3; k++) {                                                  /* a drop that does not hurt */
                        Known *under = look(nx, y - k - 1, nz);
                        if (holds(under) || (under->kind == WATER && g_may_swim)) { consider(b, i, nx, y - k, nz, WALK + level + head + 2.0f * (float)k); break; }
                        if (!open_cell(under)) break;
                    }
                }
            }
            if (holds(feet) || (in_water && feet->kind == WATER)) {                                 /* a step up */
                if (roof < 0.0f) roof = cost_to_enter(x, y + 2, z);
                float up = roof + cost_to_enter(nx, y + 1, nz) + cost_to_enter(nx, y + 2, nz);
                if (up < NEVER) consider(b, i, nx, y + 1, nz, WALK + 3.0f + up);
            }
        }
        if (may_build && !in_water) {                                         /* up on a block under its own feet */
            if (roof < 0.0f) roof = cost_to_enter(x, y + 2, z);
            g_built = 1;
            if (roof < NEVER) consider(b, i, x, y + 1, z, 16.0f + roof);
            g_built = 0;
        }
        Known *below = look(x, y - 1, z);
        if (below->kind == SOLID && lands(look(x, y - 2, z))) {
            float dig = cost_to_dig(x, y - 1, z, below);
            if (dig < NEVER) consider(b, i, x, y - 1, z, 3.0f + dig);
        }
        if (g_may_swim && below->kind == WATER) consider(b, i, x, y - 1, z, DIVE);
        if (in_water && g_may_swim) {
            Known *above = look(x, y + 2, z);
            if (above->kind == WATER || open_cell(above)) consider(b, i, x, y + 1, z, DIVE);
        }
    }
    g_slow = 1.0f;
    g_head_wet = 0;
    return 0;
}

/* The blocks that have to be open to go from one place on the way to the next, in the order to open them. */
static int needed(Cell a, Cell b, Cell *out) {
    int n = 0;
    if (a.x == b.x && a.z == b.z) {
        Cell c = {a.x, b.y > a.y ? b.y + 1 : b.y, a.z};
        out[n++] = c;
        return n;
    }
    if (b.y > a.y) { Cell c = {a.x, a.y + 2, a.z}; out[n++] = c; }
    int top = b.y > a.y ? b.y + 1 : a.y + 1;
    for (int y = top; y >= b.y && n < 6; y--) { Cell c = {b.x, y, b.z}; out[n++] = c; }
    return n;
}

/* ---- looking somewhere without turning the camera --------------------------------------------------------------- */

static struct { float pitch, yaw, to_pitch, to_yaw; int ticks; } g_look;

static float turn_of(float dz, float dx) {                                   /* atan2 in degrees, good to about 0.3 */
    float a = size_of(dx), b = size_of(dz), t = a > b ? b / (a + 1e-9f) : a / (b + 1e-9f), s = t * t;
    float r = (((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * t + t) * 57.2957795f;
    if (b > a) r = 90.0f - r;
    if (dx < 0.0f) r = 180.0f - r;
    return dz < 0.0f ? -r : r;
}

static float wrapped(float a) {
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}

/* Turns towards a point, quickly but not at once. Says how far it still is, in degrees. */
static float face(uint8_t *lp, float x, float y, float z) {
    float *state = (float *)PTR(lp, OFF_STATE), *turn = (float *)PTR(lp, OFF_ROTATION);
    if (!readable(state, 36) || !readable(turn, 8)) return 0.0f;
    float dx = x - state[0], dy = y - state[1], dz = z - state[2], flat = root(dx * dx + dz * dz);
    if (g_look.ticks <= 0) { g_look.pitch = turn[0]; g_look.yaw = turn[1]; }
    if (flat > 0.05f) g_look.to_yaw = turn_of(dz, dx) - 90.0f;
    else g_look.to_yaw = g_look.yaw;
    g_look.to_pitch = between(-turn_of(dy, flat), -89.0f, 89.0f);
    float a = wrapped(g_look.to_yaw - g_look.yaw), b = g_look.to_pitch - g_look.pitch;
    g_look.yaw = wrapped(g_look.yaw + between(a, -90.0f, 90.0f));
    g_look.pitch += between(b, -60.0f, 60.0f);
    g_look.ticks = 4;
    float left = size_of(wrapped(g_look.to_yaw - g_look.yaw)) + size_of(g_look.to_pitch - g_look.pitch);
    return left;
}

/* ---- XrayBot ------------------------------------------------------------------------------------------------------ */

#define XB_ORES       0x60u      /* one byte for each of W_... */
#define XB_EXPLORE    0x6Bu
#define XB_FIGHT      0x6Cu
#define XB_SWIM       0x6Du
#define XB_FREE_LOOK  0x6Eu
#define XB_PREVIEW    0x6Fu
#define XB_INFO       0x70u
#define XB_BAG        0x71u
#define XB_COLLECT    0x72u
#define XB_TORCH      0x73u
#define XB_RANGE      0x74u
#define XB_LEVEL      0x78u
#define XB_HEALTH     0x7Cu
#define XB_MENUS      0x80u
#define XB_BUILD      0x81u
#define XB_SHELTER    0x82u
#define XB_JUNK       0x83u
#define XB_KEEP       0x84u

enum { SEARCH, PLAN, GO, DIG, COLLECT, WAIT };
#define FINDS       96
#define SHUNNED     48

typedef struct { Cell at; int until; } Shunned;
__attribute__((section(".data"))) static struct {
    int state, now, step, tries, stuck, mined, manual, wait, rest;
    float near;
    Cell target, me;
    int has_target;
    Cell find[FINDS];
    int finds, done; 
    Shunned shun[SHUNNED];
    Cell home;                                                               /* where you turned it on */
    int at_home, went_back;
    int vein, vein_of;                                                       /* how much of the vein is left, and how big it was */
    int bag, got, quiet;                                                     /* wanted things in the inventory, picked up so far; ticks since the last one */
    int idle, retried;
    int owed, broke_at, rescued, nothing, lost, close, exact, note;          /* pickups: how many are not confirmed yet, and what was tried */
    int built, began, taken, seen_on;
    int throwing, thrown, throw_wait;                                        /* making room */
    int legs, failed[8];                                                     /* exploring: how far it got, and which ways did not work */
    float seen_at[3];
    int going;                                                               /* it is on its way to something it dropped */
    int settle, paused_told, away;                                           /* settle: something is still falling */
    int64_t clock;
    int wet_steps;                                                           /* how many places it went through since it had air */
    Cell was_at;
    Cell last_air;                                                           /* where it could breathe last */
    int to_air;                                                              /* 1 = planning the way to air, 2 = on it, 3 = straight up */
    float level;                                                             /* the height to keep in water */
    int shuns, begin, gasp, dives, way, under;                                                   /* way: 0..3, where to explore; under: ticks without air */
    const char *status;
    char detail[64], name[40];
} g_bot = {.status = "Starting", .way = -1};

#define DROPS       24
typedef struct { uint8_t *actor; uint32_t id; int until, wait, tries; float last[3]; } Drop;             /* wait: not before then again */
#define SPOTS       8
static struct {
    Drop it[DROPS]; int n, at;
    struct { Cell at; int until; } spot[SPOTS]; int next;                    /* where wanted blocks broke a moment ago */
    uint8_t *old[64]; int olds, primed;                                      /* what lay around before: not from them */
} g_drops;      /* what fell out of the blocks it was after */
static void drops_forget(void) {
    g_drops.n = g_drops.olds = g_drops.primed = 0;
    g_drops.at = -1;
    for (int i = 0; i < SPOTS; i++) g_drops.spot[i].until = 0;
}
static struct { Cell at; int tries, wait, told; } g_torch, g_put;
static struct { Cell at, broke; int on, ticks, limit, again, still; float share, best; } g_dig;    /* broke, again: a block that keeps coming back */
static struct { Cell find[FINDS], middle; int finds, r, dx, dy, dz, first, on, whole, done_at; } g_scan;      /* whole: 1 = it found some and stopped there, 2 = it looked through everything */
static void scan_reset(void) { g_scan.on = g_scan.whole = 0; }
static struct { float x, z; int on, jump, dive; } g_walk;
static struct { int wait, busy, rest, shot, after, hunt, fails; Cell prey; } g_mob;     /* hunt: 1 = planning the way to it, 2 = on it */

static void dig_stop(uint8_t *gm) {
    if (g_dig.on && gm && g_lp) {
        typedef void (*stop_fn)(void *, const Cell *);
        (*(stop_fn *)(*(uint8_t **)gm + ROOMY(VT_DIG_STOP)))(gm, &g_dig.at);
        U8(g_lp, OFF_DIGGING) = 0;
    }
    g_dig.on = 0;
    g_dig.share = 0.0f;
}

#define BEEN        64
static struct { Cell at[BEEN]; int n; } g_been;
static void g_been_reset(void) { g_been.n = 0; }

static uint8_t *move_keys(uint8_t *lp);
static void let_go(uint8_t *keys);
static void gate_close(void);
static int your_keys(void);
static void bot_move(void *self, uint8_t *keys);

static void bot_stop(void *self) {
    (void)self;
    uint8_t *lp = local_player();
    if (lp && g_dig.on) { g_lp = lp; dig_stop(PTR(lp, OFF_GAME_MODE)); }
    g_dig.on = 0;
    if (lp && g_walk.on && !your_keys()) {                                    /* no key stays down */
        uint8_t *keys = move_keys(lp);
        if (keys) let_go(keys);
    }
    g_walk.on = 0;
    gate_close();
    g_look.ticks = 0;
    g_mob.busy = g_mob.rest = g_mob.shot = g_mob.after = g_mob.hunt = g_mob.fails = 0;
    g_bot.state = SEARCH;
    g_bot.finds = g_bot.shuns = g_bot.done = g_bot.mined = g_bot.manual = g_bot.under = g_bot.has_target = g_bot.rest = g_bot.begin = g_bot.gasp = g_bot.dives = g_bot.at_home = g_bot.went_back = 0;
    g_bot.idle = g_bot.retried = g_bot.to_air = 0;
    g_bot.owed = g_bot.rescued = g_bot.nothing = g_bot.lost = g_bot.close = g_bot.exact = g_bot.note = g_bot.built = g_bot.taken = 0;
    g_bot.throwing = g_bot.thrown = g_bot.throw_wait = g_bot.legs = 0;
    for (int i = 0; i < 8; i++) g_bot.failed[i] = 0;
    g_been_reset();
    g_bot.began = g_bot.now;
    g_avoids = 0;
    scan_reset();
    g_bot.going = g_bot.got = g_bot.vein = g_bot.vein_of = g_bot.settle = g_bot.quiet = g_bot.away = g_bot.paused_told = 0;
    g_bot.clock = 0;
    g_bot.bag = -1;
    drops_forget();
    g_torch.told = g_torch.tries = 0;
    g_bot.way = -1;
    g_bot.status = "Starting";
    g_bot.detail[0] = 0;
    if (g_brain) g_brain->steps = 0;
    forget_blocks();
}

/* Digs one block, a tick at a time. 1 = busy, 0 = it is open, -1 = this does not work. */
static int dig(uint8_t *lp, uint8_t *gm, Cell c) {
    Known *k = look_at_cell(c);
    if (k->kind != SOLID) { if (g_dig.on) dig_stop(gm); return k->kind == AIR || k->kind == SOFT || k->kind == WATER ? 0 : -1; }
    float *state = (float *)PTR(lp, OFF_STATE);
    float x = (float)c.x + 0.5f, y = (float)c.y + 0.5f, z = (float)c.z + 0.5f, ex = state[0] - x, ey = state[1] - y, ez = state[2] - z;
    if (ex * ex + ey * ey + ez * ez > 27.0f || cost_to_dig(c.x, c.y, c.z, k) >= NEVER) { dig_stop(gm); return -1; }
    float off = face(lp, x, y, z);
    if (g_dig.on && !same_cell(g_dig.at, c)) dig_stop(gm);
    Hotbar h;
    if (hotbar(lp, &h) && I32(h.supplies, 0x10) != k->tool) { dig_stop(gm); select_slot(&h, k->tool); }
    if (off > 25.0f) return 1;
    if (g_dig.again > (k->flags & IS_FALLING ? 40 : 3) && same_cell(g_dig.broke, c)) { dig_stop(gm); g_dig.again = 0; return -1; }                  /* the server says no */

    uint8_t side = size_of(ey) > size_of(ex) && size_of(ey) > size_of(ez) ? ey > 0.0f : size_of(ez) > size_of(ex) ? (ez > 0.0f ? 3 : 2) : ex > 0.0f ? 5 : 4;
    uint8_t finished = 0;
    typedef uint8_t (*start_fn)(void *, const Cell *, uint8_t, uint8_t *);
    typedef uint8_t (*go_fn)(void *, const Cell *, uint8_t, const float *, uint8_t *);
    typedef void (*swing_fn)(void *, uint8_t, int);
    /* Without this mark, going on would start again. It is only set for the call: when no mouse button is held and the
       mark is there, the game itself stops the digging every tick. */
    U8(lp, OFF_DIGGING) = 1;
    if (!g_dig.on) {
        if (!same_cell(g_dig.at, c)) { g_dig.ticks = g_dig.still = 0; g_dig.best = 0.0f; }
        g_dig.at = c;
        g_dig.limit = (int)(k->ticks * slow_here() * 2.0f) + 120;
        if ((*(start_fn *)(*(uint8_t **)gm + ROOMY(VT_DIG_START)))(gm, &g_dig.at, side, &finished)) g_dig.on = 1;
    } else if (!(*(go_fn *)(*(uint8_t **)gm + ROOMY(VT_DIG_GO)))(gm, &g_dig.at, side, state, &finished)) g_dig.on = 0;
    U8(lp, OFF_DIGGING) = 0;
    if (g_dig.ticks % 5 == 0) (*(swing_fn **)lp)[VT_SWING / 8](lp, 4, 0);
    g_dig.share = between(F32(gm, 0x24), 0.0f, 1.0f);
    if (g_dig.share > g_dig.best) { g_dig.best = g_dig.share; g_dig.still = 0; }
    else g_dig.still++;
    if (finished) {
        g_dig.on = 0;
        g_dig.ticks = g_dig.still = 0;
        g_dig.best = 0.0f;
        g_bot.dives = 0;                                                      /* it gets somewhere */
        if (look(c.x, c.y + 1, c.z)->flags & IS_FALLING) g_bot.settle = 14;     /* that comes down now */
        g_dig.again = same_cell(g_dig.broke, c) ? g_dig.again + 1 : 1;
        g_dig.broke = c;
    }
    if (++g_dig.ticks > g_dig.limit || g_dig.still > 25) { dig_stop(gm); g_dig.ticks = g_dig.still = 0; g_dig.best = 0.0f; return -1; }
    return 1;
}

/* Are you steering? Asked of the keyboard, because the bot writes to the game's movement keys itself. */
static int your_keys(void) {
    if (!keys_usable()) return 0;
    const uint8_t *down_now = dll_base() + RVA_KEYS_DOWN;
    return down_now['W'] || down_now['A'] || down_now['S'] || down_now['D'];
}

static void stand(void) { g_walk.on = 1; g_walk.x = g_walk.z = 0.0f; g_walk.jump = 0; }

/* Walks to the middle of a place, slower for the last bit. Says how far it is. */
static float walk_to(const float *box, Cell c) {
    float dx = (float)c.x + 0.5f - (box[0] + box[3]) * 0.5f, dz = (float)c.z + 0.5f - (box[2] + box[5]) * 0.5f, far = root(dx * dx + dz * dz);
    g_walk.on = 1;
    g_walk.jump = 0;
    float k = far > 0.03f ? between(far * 2.5f + 0.2f, 0.0f, 1.0f) / far : 0.0f;
    g_walk.x = dx * k;
    g_walk.z = dz * k;
    return far;
}

/* Goes to a height in water, and stays there. */
static void keep_level(const float *box, float y) { g_walk.jump = box[1] < y; g_walk.dive = box[1] > y + 0.35f; }

/* A place on the hotbar with torches, or -1. */
static int torch_slot(uint8_t *lp, Hotbar *h) {
    if (!hotbar(lp, h)) return -1;
    for (int i = 0; i < 9; i++) {
        uint64_t n;
        uint8_t *item = item_of(stack_in(h, i));
        const char *s = item ? item_name(item, &n) : 0;
        if (!s) continue;
        for (uint64_t k = 0; k < n; k++) if (s[k] == ':') { s += k + 1; n -= k + 1; break; }
        if (listed("torch soul_torch copper_torch", s, n)) return i;
    }
    return -1;
}

/* Sand and gravel that would come down when the way from a to n is opened: a torch under it breaks every block that falls.
   1 = busy with that, 0 = nothing to do (any more). */
static int stop_falling(uint8_t *lp, uint8_t *gm, const float *box, Cell a, Cell n) {
    int low = n.y > a.y ? n.y : a.y;                                         /* the lower one of the two blocks in front */
    if (!g_torches || (a.x == n.x && a.z == n.z)) return 0;
    Cell foot = {n.x, low, n.z};
    Known *spot = look_at_cell(foot), *floor = look(n.x, low - 1, n.z);
    int loose = (look(n.x, low + 1, n.z)->flags | look(n.x, low + 2, n.z)->flags) & IS_FALLING;
    if (!loose || !holds(floor) || (floor->flags & IS_FALLING) || spot->flags & IS_TORCH) return 0;      /* already there */
    if (!same_cell(g_torch.at, foot)) { g_torch.at = foot; g_torch.tries = g_torch.wait = 0; }
    if (g_torch.tries >= 12) return 0;                                       /* it does not stay there: dig it all instead */
    if (walk_to(box, a) < 0.25f || g_bot.me.x != a.x || g_bot.me.z != a.z) stand();
    g_bot.status = "Placing a torch";
    if (spot->kind == SOLID) {                                               /* the lower one first, so that the torch is in before the rest falls */
        if (dig(lp, gm, foot) < 0) { g_torch.tries = 12; return 0; }
        spot = look_at_cell(foot);
        if (spot->kind != AIR) return 1;
        g_torch.wait = 0;
    }
    if (spot->kind != AIR) return 0;
    face(lp, (float)n.x + 0.5f, (float)low, (float)n.z + 0.5f);
    if (g_torch.wait > 0) { g_torch.wait--; return 1; }
    Hotbar h;
    int slot = torch_slot(lp, &h);
    if (slot < 0) { g_torches = 0; return 0; }
    typedef uint64_t (*build_fn)(void *, const int32_t *, uint8_t, uint32_t, uint8_t);
    int32_t on[3] = {n.x, low - 1, n.z};
    if (I32(h.supplies, 0x10) != slot) select_slot(&h, slot);
    (*(build_fn *)(*(uint8_t **)gm + ROOMY(VT_BUILD)))(gm, on, 1, 0, 0);
    (*(void (***)(void *, uint8_t, int))lp)[VT_SWING / 8](lp, 4, 0);
    g_torch.tries++;
    g_torch.wait = 3;
    return 1;
}


/* Ordinary blocks on the hotbar: where, and how many in all. */
static int block_slot(uint8_t *lp, Hotbar *h, int *count) {
    int best = -1, most = 0;
    *count = 0;
    if (!hotbar(lp, h)) return -1;
    for (int i = 0; i < 9; i++) {
        uint64_t n;
        uint8_t *stack = stack_in(h, i), *item = item_of(stack);
        const char *s = item ? item_name(item, &n) : 0;
        if (!s) continue;
        for (uint64_t k = 0; k < n; k++) if (s[k] == ':') { s += k + 1; n -= k + 1; break; }
        if (!listed(LIST_BLOCKS, s, n) && !ends(s, n, "_planks") && !ends(s, n, "_wool") && !ends(s, n, "_concrete")) continue;
        int have = U8(stack, 0x22);
        *count += have;
        if (have > most) { most = have; best = i; }
    }
    return best;
}

/* Puts a block into a place, against one next to it. 1 = busy with it, 0 = it is there, -1 = it does not work. */
static int put_block(uint8_t *lp, uint8_t *gm, Cell into, Cell on) {
    if (holds(look_at_cell(into))) return 0;
    if (!same_cell(g_put.at, into)) { g_put.at = into; g_put.tries = g_put.wait = 0; }
    int dx = into.x - on.x, dy = into.y - on.y, dz = into.z - on.z;
    uint8_t side = dy > 0 ? 1 : dy < 0 ? 0 : dz > 0 ? 3 : dz < 0 ? 2 : dx > 0 ? 5 : 4;
    float off = face(lp, (float)on.x + 0.5f + (float)dx * 0.5f, (float)on.y + 0.5f + (float)dy * 0.5f, (float)on.z + 0.5f + (float)dz * 0.5f);
    if (g_put.wait > 0) { g_put.wait--; return 1; }
    if (g_put.tries >= 6) { g_put.tries = 0; return -1; }
    Hotbar h;
    int count, slot = block_slot(lp, &h, &count);
    if (slot < 0) return -1;
    if (I32(h.supplies, 0x10) != slot) select_slot(&h, slot);
    if (off > 40.0f) return 1;
    typedef uint64_t (*build_fn)(void *, const int32_t *, uint8_t, uint32_t, uint8_t);
    int32_t at[3] = {on.x, on.y, on.z};
    (*(build_fn *)(*(uint8_t **)gm + ROOMY(VT_BUILD)))(gm, at, side, 0, 0);
    (*(void (***)(void *, uint8_t, int))lp)[VT_SWING / 8](lp, 4, 0);
    if (!g_put.tries) g_bot.built++;
    g_put.tries++;
    g_put.wait = 3;
    return 1;
}

/* A floor over a hole or lava, or a block under its own feet. 1 = busy, 0 = nothing to build, -1 = it does not work. */
static int build_step(uint8_t *lp, uint8_t *gm, const float *box, Cell a, Cell n) {
    Cell w;
    int what = to_build(a, n, &w), r;
    if (!what) return 0;
    if (!U8(g_self, XB_BUILD)) return -1;
    if (walk_to(box, a) < 0.2f) stand();
    Cell under = {a.x, a.y - 1, a.z};
    if (what == 1) {
        g_bot.status = look_at_cell(w)->kind == LAVA ? "Bridging lava" : "Building a bridge";
        r = put_block(lp, gm, w, under);
    } else {
        g_bot.status = "Building up";
        r = 1;
        if (box[1] > (float)a.y + 1.0f) r = put_block(lp, gm, w, under);      /* it is in the air: now there is room under it */
        else if (has(lp, MC_ON_GROUND)) g_walk.jump = 1;
        face(lp, (float)a.x + 0.5f, (float)a.y - 0.5f, (float)a.z + 0.5f);
        if (++g_bot.stuck > 60) r = -1;
    }
    if (what == 1) g_bot.stuck = 0;
    return r;
}

/* Walls around itself for a rest: feet first, then the head. 1 = still busy. */
static int shelter(uint8_t *lp, uint8_t *gm, const float *box) {
    static const int8_t side[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    if (!U8(g_self, XB_SHELTER) || !g_have || has(lp, MC_IN_WATER) || !has(lp, MC_ON_GROUND)) return 0;
    for (int i = 0; i < 8; i++) {
        Cell in = {g_bot.me.x + side[i & 3][0], g_bot.me.y + (i > 3), g_bot.me.z + side[i & 3][1]}, on = {in.x, in.y - 1, in.z};
        if (!open_cell(look_at_cell(in)) || !(look_at_cell(on)->flags & IS_PLAIN) || !holds(look_at_cell(on)) || avoided(in.x, in.y, in.z)) continue;
        if (walk_to(box, g_bot.me) < 0.15f) stand();                          /* the middle, so that nothing of it is in the way */
        int r = put_block(lp, gm, in, on);
        if (r < 0) { avoid(in, 100); continue; }
        if (r) return 1;
    }
    return 0;
}

/* One tick along the way. 1 = arrived, 0 = on it, -1 = the way is no good any more. */
static int follow(uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    int wet = has(lp, MC_IN_WATER);
    float mx = (box[0] + box[3]) * 0.5f, mz = (box[2] + box[5]) * 0.5f;
    for (int i = 0; i < 2; i++) {
        if (g_bot.step + 1 >= b->steps) return 1;
        Cell n = b->path[g_bot.step + 1];
        float dx = (float)n.x + 0.5f - mx, dz = (float)n.z + 0.5f - mz;
        if (g_bot.me.x != n.x || g_bot.me.z != n.z || dx * dx + dz * dz > 0.09f || !(g_bot.me.y == n.y || (wet && whole(g_bot.me.y - n.y) <= 1))) break;
        Cell w;
        if (to_build(b->path[g_bot.step], n, &w)) break;                      /* not before there is something to stand on */
        if (g_bot.me.y != n.y) {                                              /* in water it may be a little off, but not with a block in between */
            Cell in[8];
            int shut = 0;
            for (int k = needed(b->path[g_bot.step], n, in) - 1; k >= 0; k--) shut |= look_at_cell(in[k])->kind == SOLID;
            if (shut) break;
        }
        g_bot.step++;
        g_bot.stuck = 0;
        g_bot.near = 1e9f;
    }
    if (g_bot.step + 1 >= b->steps) return 1;
    Cell a = b->path[g_bot.step], n = b->path[g_bot.step + 1], open[8];
    int far_a = whole(g_bot.me.x - a.x) + whole(g_bot.me.z - a.z), far_n = whole(g_bot.me.x - n.x) + whole(g_bot.me.z - n.z);
    if ((far_a > 1 && far_n > 1) || g_bot.me.y < (a.y < n.y ? a.y : n.y) - 1 || g_bot.me.y > (a.y > n.y ? a.y : n.y) + 1) return -1;

    if (stop_falling(lp, gm, box, a, n)) { if (wet) keep_level(box, (float)a.y); g_bot.stuck = 0; return 0; }
    int count = needed(a, n, open);
    for (int i = 0; i < count; i++) {
        Known *k = look_at_cell(open[i]);
        if (k->kind == LAVA || k->kind == BAD || k->kind == HARD || (k->kind == WATER && !g_may_swim)) return -1;
        if (k->kind != SOLID) continue;
        if (walk_to(box, a) < 0.25f || far_a) stand();                       /* dig from the middle, standing still */
        if (wet) keep_level(box, (float)a.y);
        if (wet && size_of(box[1] - (float)a.y) > 1.2f) {                    /* not there yet: do not try from here */
            g_bot.status = "Swimming";
            return ++g_bot.stuck > 90 ? -1 : 0;
        }
        int r = dig(lp, gm, open[i]);
        g_bot.status = "Digging";
        g_bot.stuck = 0;
        if (r < 0) avoid(n, 600);
        return r < 0 ? -1 : 0;
    }
    if (g_dig.on) dig_stop(gm);
    if (g_bot.settle > 0) {                                                  /* let it come down before walking under it */
        g_bot.settle--;
        if (walk_to(box, a) < 0.25f || far_a) stand();
        if (wet) keep_level(box, (float)a.y);
        g_bot.status = "Waiting for it to fall";
        return 0;
    }
    int building = build_step(lp, gm, box, a, n);
    if (building < 0) { avoid(n, 600); return -1; }
    if (building) return 0;
    for (int k = 1; k <= 4; k++) {                                           /* what is below may have changed */
        Known *under = look(n.x, n.y - k, n.z);
        if (under->kind == LAVA || (under->kind == BAD && k == 1)) return -1;
        if (holds(under) || under->kind == WATER) break;
        if (k == 4) return -1;
    }
    float far = walk_to(box, n);
    int above = wet && box[1] > (float)(a.y > n.y ? a.y : n.y) + 0.6f && look(g_bot.me.x, g_bot.me.y - 1, g_bot.me.z)->kind == WATER;
    if (above && !far_a) walk_to(box, a);                                    /* down to its height first, then across */
    face(lp, (float)n.x + 0.5f, (float)n.y + 1.62f, (float)n.z + 0.5f);
    if (wet) { g_walk.jump = (float)n.y + 0.1f > box[1]; g_walk.dive = above || (n.y < a.y && box[1] > (float)n.y + 0.15f); }
    else if (n.y > a.y && has(lp, MC_ON_GROUND) && far < 1.35f && box[1] < (float)n.y - 0.1f) g_walk.jump = 1;
    g_bot.status = wet ? "Swimming" : "On the way";
    float dy = size_of(box[1] - (float)n.y);
    if (far + dy < g_bot.near - 0.03f) { g_bot.near = far + dy; g_bot.stuck = 0; }
    else if (++g_bot.stuck > (wet ? 60 : 22)) { avoid(n, 400); return -1; }
    return 0;
}

static void shun(Cell c, int ticks) {
    int at = g_bot.shuns < SHUNNED ? g_bot.shuns++ : (int)(dice() % SHUNNED);
    g_bot.shun[at].at = c;
    g_bot.shun[at].until = g_bot.now + ticks;
}

static int shunned(Cell c) {
    for (int i = 0; i < g_bot.shuns; i++) if (g_bot.shun[i].until > g_bot.now && same_cell(g_bot.shun[i].at, c)) return 1;
    return 0;
}

/* Takes as many steps as fit into some milliseconds of this tick. */
static int64_t g_tick_ms;
static int in_time(int ms) { return now_ms() - g_tick_ms < ms; }

/* The search: shells around where it began, nearest first. It goes on while the bot digs, so the next one is known in time. */
static int scan_some(int most, int range) {
    if (!g_scan.on) {
        g_scan.on = 1;
        g_scan.middle = g_bot.me;
        g_scan.r = g_scan.dx = g_scan.dy = g_scan.dz = g_scan.finds = 0;
        g_scan.first = -1;
    }
    while (most-- > 0) {
        int r = g_scan.r;
        Cell c = {g_scan.middle.x + g_scan.dx, g_scan.middle.y + g_scan.dy, g_scan.middle.z + g_scan.dz};
        if (c.y > -64 && c.y < 320 && (look_at_cell(c)->flags & IS_WANTED) && g_scan.finds < FINDS && !shunned(c)) {
            g_scan.find[g_scan.finds++] = c;
            if (g_scan.first < 0) g_scan.first = r;
        }
        int edge = whole(g_scan.dx) == r || whole(g_scan.dy) == r;
        g_scan.dz += edge || !r ? 1 : 2 * r;                                 /* only the shell, not what is inside */
        if (g_scan.dz <= r) continue;
        g_scan.dz = -r;
        if (++g_scan.dy <= r) continue;
        g_scan.dy = -r;
        if (++g_scan.dx <= r) continue;
        if (r >= range || (g_scan.first >= 0 && r >= g_scan.first + 5) || g_scan.finds >= FINDS) {
            g_scan.on = 0;
            g_scan.done_at = g_bot.now;
            g_scan.whole = r >= range ? 2 : 1;
            for (int i = 0; i < g_scan.finds; i++) g_bot.find[i] = g_scan.find[i];
            g_bot.finds = g_scan.finds;
            return 1;
        }
        g_scan.r = r + 1;
        g_scan.dx = g_scan.dy = g_scan.dz = -(r + 1);
    }
    return 0;
}
static int scan_far(void) { return whole(g_scan.middle.x - g_bot.me.x) + whole(g_scan.middle.y - g_bot.me.y) + whole(g_scan.middle.z - g_bot.me.z); }

static void name_target(void) {
    uint64_t n;
    const char *s = block_name(look_at_cell(g_bot.target)->block, &n);
    if (s) pretty(g_bot.name, sizeof g_bot.name, s, n);
}

/* Could the body ever be in a place from which this can be dug? Tells what lava has closed in, without a long search. */
static int touchable(Cell c) {
    static const int8_t at[10][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {1, -1, 0}, {-1, -1, 0}, {0, -1, 1}, {0, -1, -1}, {0, 1, 0}, {0, -2, 0}};
    for (int i = 0; i < 10; i++) {
        int x = c.x + at[i][0], y = c.y + at[i][1], z = c.z + at[i][2];
        if (cost_to_enter(x, y, z) < NEVER && cost_to_enter(x, y + 1, z) < NEVER) return 1;
    }
    return 0;
}

/* The finds that are worth a way, nearest first; the planner picks the quickest of them. */
static int pick_goals(Brain *b) {
    float far[GOALS];
    b->goal_count = 0;
    for (int i = 0; i < g_bot.finds; i++) {
        Cell c = g_bot.find[i];
        Known *k = look_at_cell(c);
        if (!(k->flags & IS_WANTED)) { g_bot.find[i--] = g_bot.find[--g_bot.finds]; continue; }
        if (shunned(c)) continue;
        if (cost_to_dig(c.x, c.y, c.z, k) >= NEVER || !touchable(c)) { shun(c, 2400); continue; }
        float v = apart(c, g_bot.me.x, g_bot.me.y, g_bot.me.z);
        if (b->goal_count == GOALS && v >= far[GOALS - 1]) continue;
        int n = b->goal_count < GOALS ? b->goal_count++ : GOALS - 1;
        for (; n > 0 && far[n - 1] > v; n--) { far[n] = far[n - 1]; b->goals[n] = b->goals[n - 1]; }
        far[n] = v; b->goals[n] = c;
    }
    return b->goal_count;
}

/* ---- picking up what it mined --------------------------------------------------------------------------------------- */

static const char LIST_LOOT[] = "diamond ancient_debris emerald raw_gold gold_nugget raw_iron redstone lapis_lazuli coal raw_copper quartz";

/* Is this what the ores give (or on your Xray list)? */
static int is_loot(uint8_t *item) {
    uint64_t n;
    const char *s = item ? item_name(item, &n) : 0;
    if (!s) return 0;
    for (uint64_t k = 0; k < n; k++) if (s[k] == ':') { s += k + 1; n -= k + 1; break; }
    return listed(LIST_LOOT, s, n) || ends(s, n, "_ore") || ((g_want >> W_XRAY & 1) && on_xray_list(s, n));
}

/* Surely something else, like the stone it dug through? What cannot be read is not junk. With your own Xray list
   anything may be wanted, so then nothing is. */
#define ITEM_STACK    0x3E8u
static int is_junk(uint8_t *actor) {
    if ((g_want >> W_XRAY & 1) || !readable(actor + ITEM_STACK, 0x28)) return 0;
    uint8_t *item = item_of(actor + ITEM_STACK);
    uint64_t n;
    return item && item_name(item, &n) && !is_loot(item);
}

/* How many of the things it is after are in the inventory; -1 when that cannot be seen. */
static int in_bag(uint8_t *lp) {
    Hotbar h;
    int sum = 0;
    if (!hotbar(lp, &h)) return -1;
    for (int i = 0; i < 36; i++) {
        uint8_t *stack = stack_in(&h, i);
        if (is_loot(item_of(stack))) sum += U8(stack, 0x22);
    }
    return sum;
}

/* What nobody needs. Blocks it can build with are junk too, beyond what it keeps. */
static const char LIST_JUNK[] = "gravel sand red_sand flint clay_ball rotten_flesh poisonous_potato spider_eye pointed_dripstone dripstone_block moss_block smooth_basalt magma";

typedef struct { int empty, room, junk, junk_count; } Bag;                    /* room: a stack of what it is after is not full yet; junk: the slot to throw out */

static void look_into(uint8_t *lp, Bag *bag, int keep) {
    Hotbar h;
    int blocks = 0, stack_of[36], best = -1, most = -1;
    bag->empty = 36; bag->room = 1; bag->junk = -1; bag->junk_count = 0;
    if (!hotbar(lp, &h)) return;
    bag->empty = bag->room = 0;
    for (int i = 0; i < 36; i++) {
        uint8_t *stack = stack_in(&h, i), *item = item_of(stack);
        uint64_t n;
        const char *s = item ? item_name(item, &n) : 0;
        stack_of[i] = 0;
        if (!item) { bag->empty++; continue; }
        if (!s) continue;
        int have = U8(stack, 0x22);
        if (is_loot(item)) { bag->room |= have < 64; continue; }
        for (uint64_t k = 0; k < n; k++) if (s[k] == ':') { s += k + 1; n -= k + 1; break; }
        if (listed(LIST_BLOCKS, s, n)) { stack_of[i] = have; blocks += have; }
        else if (listed(LIST_JUNK, s, n)) { bag->junk_count++; if (have + 200 > most) { most = have + 200; best = i; } }
    }
    /* the blocks: what is on the hotbar is kept first, because it builds from there */
    for (int i = 35; i >= 0; i--) {
        if (!stack_of[i] || blocks - stack_of[i] < keep) continue;
        blocks -= stack_of[i];
        bag->junk_count++;
        if (stack_of[i] > most) { most = stack_of[i]; best = i; }              /* the biggest first */
    }
    bag->junk = most >= 200 || most >= 16 || !bag->empty ? best : -1;        /* a few pieces are not worth the stop */
}

static int is_item(uint8_t *actor) { return (U8(actor, OFF_CATEGORIES + 1) & 4) != 0; }
static float *middle_of(uint8_t *actor, float *at) {
    float *box = (float *)PTR(actor, OFF_BOX);
    if (!readable(box, 24)) return 0;
    at[0] = (box[0] + box[3]) * 0.5f; at[1] = box[1] + 0.05f; at[2] = (box[2] + box[5]) * 0.5f;
    return at;
}

/* A wanted block broke here: what shows up around it now fell out of it. */
static void drops_from(Cell c) {
    int i = g_drops.next++ % SPOTS;
    g_drops.spot[i].at = c;
    g_drops.spot[i].until = g_bot.now + 40;
    g_bot.owed++;
    g_bot.broke_at = g_bot.now;
    g_bot.rescued = 0;
}
static int drops_coming(void) {
    for (int i = 0; i < SPOTS; i++) if (g_drops.spot[i].until > g_bot.now) return 1;
    return 0;
}

/* Notices new things on the ground, and forgets those that are gone: picked up, or out of the world. */
static void drops_tick(uint8_t *lp) {
    int n = everyone(lp, g_all, 512), olds = 0;
    float at[3];
    uint8_t *old[64];
    for (int k = 0; k < g_drops.n; k++) {
        int there = 0;
        for (int i = 0; i < n && !there; i++) there = g_all[i].actor == g_drops.it[k].actor && U32(g_all[i].actor, OFF_ENTITY) == g_drops.it[k].id;
        if (there && g_bot.now <= g_drops.it[k].until) { g_drops.it[k].last[0] = 0; float *m = middle_of(g_drops.it[k].actor, at); if (m) for (int j = 0; j < 3; j++) g_drops.it[k].last[j] = m[j]; continue; }
        float x = g_drops.it[k].last[0] - (float)g_bot.me.x - 0.5f, y = g_drops.it[k].last[1] - (float)g_bot.me.y, z = g_drops.it[k].last[2] - (float)g_bot.me.z - 0.5f;
        if (g_bot.owed) g_bot.owed--;
        if (x * x + z * z < 7.0f && size_of(y) < 3.0f) { g_bot.taken++; g_bot.note = 30; }     /* gone right beside it: picked up */
        else g_bot.lost++;
        g_drops.it[k--] = g_drops.it[--g_drops.n];
        g_bot.close = g_bot.exact = 0;
    }
    for (int i = 0; i < n; i++) {
        uint8_t *a = g_all[i].actor;
        if (!is_item(a) || !middle_of(a, at)) continue;
        if (size_of(at[0] - (float)g_bot.me.x) > 12.0f || size_of(at[2] - (float)g_bot.me.z) > 12.0f) continue;
        int known = !g_drops.primed, taken = 0, near_by = 0;
        for (int k = 0; k < g_drops.olds; k++) known |= g_drops.old[k] == a;
        for (int k = 0; k < g_drops.n; k++) taken |= g_drops.it[k].actor == a;
        if (taken) continue;
        for (int k = 0; k < SPOTS && !known; k++) {
            if (g_drops.spot[k].until <= g_bot.now) continue;
            float x = at[0] - (float)g_drops.spot[k].at.x - 0.5f, y = at[1] - (float)g_drops.spot[k].at.y - 0.3f, z = at[2] - (float)g_drops.spot[k].at.z - 0.5f;
            near_by |= x * x + z * z < 2.6f && y < 1.2f && y > -3.5f;
        }
        if (near_by && g_drops.n < DROPS && !is_junk(a)) {
            Drop d = {a, U32(a, OFF_ENTITY), g_bot.now + 2400, 0, 0, {at[0], at[1], at[2]}};
            g_drops.it[g_drops.n++] = d;
        } else if (olds < 64) old[olds++] = a;
    }
    for (int k = 0; k < olds; k++) g_drops.old[k] = old[k];
    g_drops.olds = olds;
    g_drops.primed = 1;
}

/* Something broke and nothing was seen to fall out: whatever lies near those places may be it. */
static int drops_rescue(uint8_t *lp) {
    int n = everyone(lp, g_all, 512), found = 0;
    float at[3];
    for (int i = 0; i < n && g_drops.n < DROPS; i++) {
        uint8_t *a = g_all[i].actor;
        if (!is_item(a) || !middle_of(a, at)) continue;
        int near_by = 0, taken = 0;
        for (int k = 0; k < SPOTS; k++) {
            float x = at[0] - (float)g_drops.spot[k].at.x - 0.5f, y = at[1] - (float)g_drops.spot[k].at.y, z = at[2] - (float)g_drops.spot[k].at.z - 0.5f;
            near_by |= g_drops.spot[k].until > g_bot.now - 200 && g_drops.spot[k].until && x * x + z * z < 30.0f && y < 3.0f && y > -9.0f;
        }
        for (int k = 0; k < g_drops.n; k++) taken |= g_drops.it[k].actor == a;
        if (!near_by || taken || is_junk(a)) continue;
        Drop d = {a, U32(a, OFF_ENTITY), g_bot.now + 2400, 0, 1, {at[0], at[1], at[2]}};
        g_drops.it[g_drops.n++] = d;
        found++;
    }
    return found;
}

/* The nearest thing to pick up: 1 and where it is. */
static int next_drop(uint8_t *lp, Cell *where) {
    float *me = (float *)PTR(lp, OFF_STATE), least = 1e9f, at[3];
    g_drops.at = -1;
    for (int k = 0; k < g_drops.n; k++) {
        if (g_drops.it[k].wait > g_bot.now || !middle_of(g_drops.it[k].actor, at)) continue;
        float x = at[0] - me[0], y = at[1] - me[1] + 1.6f, z = at[2] - me[2], far = x * x + 2.0f * y * y + z * z;
        if (far > 900.0f || far >= least) continue;
        least = far;
        g_drops.at = k;
        where->x = down(at[0]); where->y = down(at[1] + 0.1f); where->z = down(at[2]);
    }
    return g_drops.at >= 0;
}

/* Blocks of the same vein that are left around c, up to 40. */
static int vein_size(Cell c) {
    Cell list[40];
    int n = 0;
    list[n++] = c;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 27 && n < 40; k++) {
            Cell o = {list[i].x + k % 3 - 1, list[i].y + k / 3 % 3 - 1, list[i].z + k / 9 - 1};
            if (!(look_at_cell(o)->flags & IS_WANTED)) continue;
            int known = 0;
            for (int j = 0; j < n; j++) known |= same_cell(list[j], o);
            if (!known) list[n++] = o;
        }
    return look_at_cell(c)->flags & IS_WANTED ? n : n - 1;
}

/* The blocks of the vein that c was in, as goals for the planner. */
static int vein_goals(Brain *b, Cell c) {
    b->goal_count = 0;
    for (int k = 0; k < 125 && b->goal_count < GOALS; k++) {
        Cell o = {c.x + k % 5 - 2, c.y + k / 5 % 5 - 2, c.z + k / 25 - 2};
        Known *it = look_at_cell(o);
        if ((it->flags & IS_WANTED) && !shunned(o) && cost_to_dig(o.x, o.y, o.z, it) < NEVER && touchable(o)) b->goals[b->goal_count++] = o;
    }
    return b->goal_count;
}

/* It did not get the one it was going for: later again, and after three times not any more. */
static void lose_drop(void) {
    if (g_drops.at >= 0 && g_drops.at < g_drops.n) {
        Drop *d = &g_drops.it[g_drops.at];
        d->wait = g_bot.now + 200;
        if (++d->tries >= 3) {
            *d = g_drops.it[--g_drops.n];
            g_bot.lost++;
            if (g_bot.owed) g_bot.owed--;
            popup("XrayBot", "Could not reach something it dropped");
        }
    }
    g_drops.at = -1;
    g_bot.going = g_bot.close = g_bot.exact = 0;
}
static int drops_left(void) { for (int k = 0; k < g_drops.n; k++) if (g_drops.it[k].wait <= g_bot.now) return 1; return 0; }

static int monster(int type) {                                               /* Monster is one bit; two of them only fight back */
    return (type & 0x800) && type < 0x1000000 && type != 0xB26 && type != 0x10B24;
}
#define TYPE_CREEPER  0xB21

static int sees(uint8_t *lp, const float *box) {
    float *state = (float *)PTR(lp, OFF_STATE), x = (box[0] + box[3]) * 0.5f, y = box[1] + (box[4] - box[1]) * 0.7f, z = (box[2] + box[5]) * 0.5f;
    for (int i = 1; i < 12; i++) {
        float t = (float)i / 12.0f;
        Known *k = look(down(state[0] + (x - state[0]) * t), down(state[1] + (y - state[1]) * t), down(state[2] + (z - state[2]) * t));
        if (holds(k)) return 0;
    }
    return 1;
}

/* Those that hurt from afar: skeletons, strays, bogged, pillagers, witches, blazes. */
static int shoots(int type) { int k = type & 0xFF; return k == 0x22 || k == 0x2E || k == 0x90 || k == 0x72 || k == 0x2D || k == 0x2B; }

/* A step to the side that ends on solid ground with nothing bad near it. */
static int good_step(int x, int y, int z) {
    if (!open_cell(look(x, y, z)) || !open_cell(look(x, y + 1, z)) || !holds(look(x, y - 1, z))) return 0;
    for (int i = 0; i < 4; i++) { int k = look(x + (i == 0) - (i == 1), y, z + (i == 2) - (i == 3))->kind; if (k == LAVA || k == BAD) return 0; }
    return 1;
}

static void replan(Brain *b); static Cell standing(const float *box);
typedef struct { uint8_t *who; float *box, far; int type; } Foe;

/* Steps away from all of them. 0 = there is nowhere better. */
static int step_around(const float *box, Foe *foe, int foes) {
    static const int8_t way[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    Cell me = g_bot.me, best = me;
    float most = -1e9f;
    for (int i = -1; i < 8; i++) {
        Cell c = {me.x + (i < 0 ? 0 : way[i][0]), me.y, me.z + (i < 0 ? 0 : way[i][1])};
        if (i >= 0 && !good_step(c.x, c.y, c.z)) {                            /* a step down or up is fine too */
            if (i > 3) continue;
            if (open_cell(look(c.x, c.y, c.z)) && open_cell(look(c.x, c.y + 1, c.z)) && good_step(c.x, c.y - 1, c.z)) c.y--;
            else if (good_step(c.x, c.y + 1, c.z) && open_cell(look(me.x, me.y + 2, me.z))) c.y++;
            else continue;
        }
        if (i > 3 && !(good_step(c.x, c.y, me.z) && good_step(me.x, c.y, c.z))) continue;             /* no cutting corners */
        float worth = 0.0f, x = (float)c.x + 0.5f, z = (float)c.z + 0.5f;
        for (int k = 0; k < foes; k++) {
            float *it = foe[k].box, dx = x - (it[0] + it[3]) * 0.5f, dz = z - (it[2] + it[5]) * 0.5f, far = root(dx * dx + dz * dz);
            worth -= 6.0f / (far + 0.3f);
        }
        for (int k = 0; k < 4; k++) worth += good_step(c.x + way[k][0], c.y, c.z + way[k][1]) ? 0.25f : 0.0f;      /* not into a corner */
        if (worth > most + 0.01f) { most = worth; best = c; }
    }
    if (same_cell(best, me)) return 0;
    walk_to(box, best);
    g_walk.jump = best.y > me.y;
    float l = root(g_walk.x * g_walk.x + g_walk.z * g_walk.z);
    if (l > 0.01f) { g_walk.x /= l; g_walk.z /= l; }
    return 1;
}

/* Goes to one that shoots, around corners and through walls if it has to. 0 = there is no way. */
static int hunt(uint8_t *lp, uint8_t *gm, Brain *b, float *box, Foe *it) {
    Cell at = {down((it->box[0] + it->box[3]) * 0.5f), down(it->box[1] + 0.2f), down((it->box[2] + it->box[5]) * 0.5f)};
    if (!g_mob.hunt || whole(at.x - g_mob.prey.x) + whole(at.z - g_mob.prey.z) > 2 || whole(at.y - g_mob.prey.y) > 1) {
        if (!has(lp, MC_ON_GROUND) && !has(lp, MC_IN_WATER)) return 1;
        g_mob.prey = at;
        g_mob.hunt = 1;
        plan_quick(b, standing(box), at, 0);
    }
    if (g_mob.hunt == 1) {
        int r = plan_some(b, 500);
        if (r < 0) { g_mob.hunt = 0; return 0; }
        if (!r) return 1;
        g_mob.hunt = 2;
        g_bot.step = g_bot.stuck = 0;
        g_bot.near = 1e9f;
    }
    int r = follow(lp, gm, b, box);
    if (r) g_mob.hunt = 0;
    return r >= 0 || ++g_mob.fails < 4;
}

/* The fight is over: the bot may stand somewhere else now, so the old way is no good. */
static int back_to_work(Brain *b) {
    g_mob.busy = g_mob.hunt = g_mob.fails = 0;
    if (!g_mob.after) return 0;
    g_mob.after = 0;
    b->steps = 0;
    if (g_bot.has_target) replan(b);
    else if (g_bot.state != WAIT) g_bot.state = SEARCH;
    return 0;
}

/* Fights whatever comes close, and goes for what shoots. 1 while it needs both hands. */
static int defend(uint8_t *lp, uint8_t *gm, Brain *b, float *box, float low) {
    Foe foe[12], *hit = 0, *archer = 0, *creeper = 0;
    int n, foes = 0;
    if (g_mob.wait > 0) g_mob.wait--;
    if (I32(lp, OFF_HURT) > 0) g_mob.shot = 100;                              /* it was hurt a moment ago */
    else if (g_mob.shot > 0) g_mob.shot--;
    if (g_mob.rest > 0) g_mob.rest--;                                         /* only what is close enough to hit counts for now */
    n = everyone(lp, g_all, 512);
    float *state = (float *)PTR(lp, OFF_STATE), least = 1e9f;
    for (int i = 0; i < n && foes < 12; i++) {
        float *it = (float *)PTR(g_all[i].actor, OFF_BOX);
        if (!monster(g_all[i].type) || g_all[i].actor == lp || !readable(it, 24) || health(g_all[i].actor) <= 0.0f) continue;
        float dx = between(state[0], it[0], it[3]) - state[0], dy = between(state[1], it[1], it[4]) - state[1], dz = between(state[2], it[2], it[5]) - state[2];
        float far = root(dx * dx + dy * dy + dz * dz);
        int chased = g_mob.hunt && shoots(g_all[i].type) && size_of(it[0] - (float)g_mob.prey.x) + size_of(it[2] - (float)g_mob.prey.z) < 3.0f;
        if (far > (g_mob.rest ? 3.5f : chased ? 18.0f : shoots(g_all[i].type) && g_mob.shot ? 14.0f : 5.0f)) continue;
        int seen = sees(lp, it);
        if (!seen && !chased) continue;                                       /* one it is after may hide for a moment */
        Foe *f = &foe[foes++];
        f->who = g_all[i].actor; f->box = it; f->far = far; f->type = g_all[i].type;
        if (far < least && seen) least = far;
        if (f->type == TYPE_CREEPER && far < 4.5f) creeper = f;
        if (far > 3.0f || !seen) {
            if (!shoots(f->type)) continue;
            if (chased) f->far -= 5.0f;                                       /* finish that one first */
            if (!archer || f->far < archer->far) archer = f;
        }
        else if (!hit || (I32(f->who, OFF_HURT) <= 0 && I32(hit->who, OFF_HURT) > 0) || ((I32(f->who, OFF_HURT) <= 0) == (I32(hit->who, OFF_HURT) <= 0) && (f->type == TYPE_CREEPER || far < hit->far))) hit = f;
    }                                                                        /* the nearest one that can be hurt right now */
    if (!foes) return back_to_work(b);
    g_mob.after = 1;
    if (++g_mob.busy > (g_mob.hunt ? 400 : 200)) { g_mob.rest = 60; g_mob.shot = 0; return back_to_work(b); }    /* it does not come closer: back to work */
    if (archer && !hit && least > 2.7f && !(creeper && creeper->far < 4.0f)) {
        int ok = hunt(lp, gm, b, box, archer);
        g_bot.status = "Hunting";
        if (!g_walk.on) stand();
        if (!ok) { g_mob.rest = 100; g_mob.shot = 0; return back_to_work(b); }       /* no way to it: on with the work, that is out of its sight sooner */
        return 1;
    }
    g_mob.hunt = 0;
    if (g_dig.on) dig_stop(gm);
    g_bot.status = "Fighting";
    Foe *at = hit ? hit : &foe[0];
    face(lp, (at->box[0] + at->box[3]) * 0.5f, at->box[1] + (at->box[4] - at->box[1]) * 0.6f, (at->box[2] + at->box[5]) * 0.5f);

    Hotbar h;
    if (hotbar(lp, &h)) {
        int slot = I32(h.supplies, 0x10), best = slot, most = weapon_score(stack_in(&h, slot));
        for (int s = 0; s < 9; s++) { int v = weapon_score(stack_in(&h, s)); if (v > most) { most = v; best = s; } }
        if (best != slot) select_slot(&h, best);
    }
    stand();
    float hp = health(lp);
    int weak = hp >= 0.0f && hp < low;
    if (has(lp, MC_IN_WATER)) g_walk.jump = 1;
    else if (creeper && (creeper->far < 4.0f && (g_mob.wait || weak))) step_around(box, creeper, 1);          /* hit it, and out of its reach */
    else if (least < 2.7f || (weak && least < 5.0f)) step_around(box, foe, foes);                             /* your sword reaches further than their hands */
    if (hit && !g_mob.wait && I32(hit->who, OFF_HURT) <= 0) {
        typedef void (*swing_fn)(void *, uint8_t, int);
        typedef uint8_t (*attack_fn)(void *, void *, float *);
        (*(swing_fn **)lp)[VT_SWING / 8](lp, 4, 0);
        (*(attack_fn *)(*(uint8_t **)gm + ROOMY(VT_ATTACK)))(gm, hit->who, (float *)PTR(hit->who, OFF_STATE));
        g_mob.wait = 5;
        g_mob.busy = 0;
    }
    return 1;
}

static void replan(Brain *b) {
    ask_tools_again();
    b->steps = 0;
    if (!g_bot.has_target) b->goal_count = 0;
    g_bot.begin = 1;
    g_bot.state = PLAN;
}

/* The place the player really stands on: at an edge that is the block next to the one its middle is over. */
static Cell standing(const float *box) {
    Cell me = g_bot.me;
    if (holds(look(me.x, me.y - 1, me.z))) return me;
    for (int i = 0; i < 4; i++) {
        Cell c = {down(box[i & 1 ? 3 : 0]), me.y, down(box[i & 2 ? 5 : 2])};
        if (holds(look(c.x, c.y - 1, c.z)) && open_cell(look_at_cell(c)) && open_cell(look(c.x, c.y + 1, c.z)) && whole(c.x - me.x) + whole(c.z - me.z) == 1) return c;
    }
    return me;
}

/* Throws one stack of junk away, to where there is most room and where it does not go next. 1 = busy with it. */
static int throw_junk(uint8_t *lp, uint8_t *gm, const float *box, Brain *b, int slot) {
    static const int8_t side[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    Cell me = g_bot.me, next = b->steps && g_bot.step + 1 < b->steps ? b->path[g_bot.step + 1] : g_bot.target;
    int best = 0, most = -99;
    for (int i = 0; i < 4; i++) {
        int far = 0;
        while (far < 6 && open_cell(look(me.x + side[i][0] * (far + 1), me.y + 1, me.z + side[i][1] * (far + 1)))) far++;
        if (side[i][0] * (next.x - me.x) + side[i][1] * (next.z - me.z) > 0) far -= 5;                       /* not onto its own way */
        if (far > most) { most = far; best = i; }
    }
    if (most < 3 && g_bot.throw_wait < 200) { g_bot.throw_wait += 40; return 0; }      /* it would only pick it up again: from somewhere else, unless that goes on */
    if (g_bot.throw_wait > 40) g_bot.throw_wait = 0;
    if (g_dig.on) dig_stop(gm);
    stand();
    if (walk_to(box, me) < 0.2f) stand();
    g_bot.status = "Throwing out junk";
    float *state = (float *)PTR(lp, OFF_STATE);
    float off = face(lp, state[0] + (float)side[best][0] * 4.0f, state[1] + 0.6f, state[2] + (float)side[best][1] * 4.0f);
    if (g_bot.throw_wait > 0) { g_bot.throw_wait--; return 1; }
    if (off > 20.0f) return 1;
    typedef uint8_t (*drop_fn)(void *, int, int, int, int, int);
    uint8_t *bag = PTR(lp, OFF_SUPPLIES);
    if (!readable(bag, 0xC0) || U8(bag, 0xB0)) return 0;                      /* not while a chest or the like is open */
    ((drop_fn)(game_base() + MC_DROP_SLOT))(bag, slot, 0, 1, 0, 0);
    g_bot.thrown++;
    g_bot.throw_wait = 4;
    return 1;
}

/* Places it has looked around from already. */

static void remember_here(Cell c) { g_been.at[g_been.n++ % BEEN] = c; }

/* Nothing in range: on to ground it has not looked at yet, at the height you set, and past lava and water where it can. */
static int explore(uint8_t *self, uint8_t *lp, Brain *b, int range) {
    static const int8_t side[8][2] = {{0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}};
    if (!U8(self, XB_EXPLORE)) return 0;
    if (g_bot.way < 0) g_bot.way = (down(F32(PTR(lp, OFF_ROTATION), 4) / 45.0f + 0.5f)) & 7;                  /* first the way you look */
    int worst = 99, best = 0;
    for (int i = 0; i < 8; i++) if (g_bot.failed[i] < worst) worst = g_bot.failed[i];
    /* as far as it could see, so that the next look shows new ground; shorter when nothing worked */
    int far = range + range / 4;
    far = far < 14 ? 14 : far > 36 ? 36 : far;
    if (worst > 0) far = far / (worst + 1) > 5 ? far / (worst + 1) : 5;
    int up = down(F32(self, XB_LEVEL)) - g_bot.me.y, step = far * 3 / 4;
    up = up > step ? step : up < -step ? -step : up;
    float most = -1e9f;
    Cell to = g_bot.me;
    for (int i = 0; i < 8; i++) {
        int d = i & 1 ? far * 3 / 4 : far;
        Cell c = {g_bot.me.x + side[i][0] * d, g_bot.me.y + up, g_bot.me.z + side[i][1] * d};
        float near_by = 1e9f;
        for (int k = 0; k < BEEN && k < g_been.n; k++) {
            float x = (float)(c.x - g_been.at[k].x), y = (float)(c.y - g_been.at[k].y), z = (float)(c.z - g_been.at[k].z), v = root(x * x + y * y * 0.5f + z * z);
            if (v < near_by) near_by = v;
        }
        float worth = near_by > (float)range * 1.6f ? (float)range * 1.6f : near_by;                         /* new ground */
        int turn = whole(i - g_bot.way);
        worth -= (float)(turn > 4 ? 8 - turn : turn) * 1.5f + (float)(g_bot.failed[i] - worst) * 40.0f;       /* rather on than back */
        for (int k = 1; k <= 8; k++) {
            int kind = look(g_bot.me.x + side[i][0] * d * k / 8, g_bot.me.y + up * k / 8, g_bot.me.z + side[i][1] * d * k / 8)->kind;
            if (kind == LAVA) worth -= 5.0f;
            else if (kind == WATER) worth -= 2.0f;
            else if (kind == AIR) worth += 0.8f;                              /* a cave: quicker than digging */
        }
        if (worth > most) { most = worth; best = i; to = c; }
    }
    g_bot.way = best;
    g_bot.target = to;
    g_bot.has_target = 0;
    append(g_bot.name, 0, sizeof g_bot.name, "new ground");
    replan(b);
    return 1;
}
static void way_failed(void) { if (g_bot.way >= 0 && g_bot.failed[g_bot.way] < 20) g_bot.failed[g_bot.way]++; }
static void way_worked(void) { for (int i = 0; i < 8; i++) g_bot.failed[i] = 0; g_bot.legs++; }

static void bot_think(void *self, void *gm) {
    uint8_t *lp;
    float *state = 0, *box;
    lp = local_player();
    g_walk.on = 0;
    if (!lp || PTR(gm, 8) != lp) return;
    state = (float *)PTR(lp, OFF_STATE);
    box = (float *)PTR(lp, OFF_BOX);
    Brain *b = brain();
    if (!b || !readable(state, 36) || !readable(box, 24) || !readable(PTR(lp, OFF_ROTATION), 8) || !blocks_open(lp, &g_blocks)) return;
    if (g_lp != lp) { drops_forget(); g_bot.bag = -1; forget_blocks(); g_bot.state = SEARCH; scan_reset(); g_been_reset(); g_bot.finds = g_bot.owed = 0; g_avoids = 0; g_dig.on = 0; b->steps = 0; g_bot.at_home = g_bot.shuns = 0; }     /* another world */
    g_lp = lp;
    g_now = ++g_bot.now;
    g_self = self;
    g_tick_ms = now_ms();
    if (g_look.ticks > 0) g_look.ticks--;
    g_may_swim = U8(self, XB_SWIM);
    uint32_t want = 0;
    for (int i = 0; i < W_COUNT; i++) want |= (uint32_t)(U8(self, XB_ORES + i) != 0) << i;
    if (want != g_want) { g_want = want; forget_blocks(); scan_reset(); g_bot.finds = 0; g_bot.state = SEARCH; }
    g_bot.me.x = down((box[0] + box[3]) * 0.5f);
    g_bot.me.y = down(box[1] + 0.2f);
    g_bot.me.z = down((box[2] + box[5]) * 0.5f);
    if (!g_bot.at_home) { g_bot.home = g_bot.me; g_bot.at_home = 1; }
    g_bot.detail[0] = 0;

    int64_t clock = g_tick_ms;                                                /* no ticks for a while: the world stood still */
    if (g_bot.clock && clock - g_bot.clock > 4000 && g_bot.away && !g_bot.paused_told) {
        g_bot.paused_told = 1;
        popup("The world was paused", "Turn off Enable Game Pause in Settings");
    }
    g_bot.clock = clock;
    g_bot.away = !keys_usable();
    if (g_bot.away && !U8(self, XB_MENUS)) { dig_stop(gm); g_bot.status = "Menu open"; return; }
    Hotbar bar;
    int slot = torch_slot(lp, &bar);
    g_torches = U8(self, XB_TORCH) && slot >= 0;
    if (U8(self, XB_TORCH) && slot < 0 && g_bot.settle > 0 && !g_torch.told) {
        g_torch.told = 1;
        popup("XrayBot", "Put torches in your hotbar to stop gravel");
    }
    drops_tick(lp);
    block_slot(lp, &bar, &g_have);
    if (!U8(self, XB_BUILD)) g_have = 0;
    int bag = g_bot.now % 5 && !g_bot.owed ? -1 : in_bag(lp);
    if (bag >= 0) {
        if (g_bot.bag >= 0 && bag > g_bot.bag) {
            int more = bag - g_bot.bag;
            g_bot.got += more;
            g_bot.owed -= more < g_bot.owed ? more : g_bot.owed;              /* it is really in the inventory */
            g_bot.nothing = 0;
            g_bot.note = 30;
        }
        g_bot.bag = bag;
    }
    g_bot.quiet++;
    if (g_bot.state == GO || g_bot.state == DIG || g_bot.state == COLLECT) g_bot.level = (float)g_bot.me.y;
    if (your_keys()) g_bot.manual = 30;
    if (g_bot.manual > 0) { g_bot.manual--; dig_stop(gm); g_bot.status = "You are steering"; if (!g_bot.manual) g_bot.state = SEARCH; return; }
    float moved = size_of(box[0] - g_bot.seen_at[0]) + size_of(box[1] - g_bot.seen_at[1]) + size_of(box[2] - g_bot.seen_at[2]);
    if (moved > 0.8f || g_dig.on || g_bot.state == WAIT || g_bot.rest || (g_bot.state == SEARCH && !g_bot.gasp)) {
        for (int i = 0; i < 3; i++) g_bot.seen_at[i] = box[i];
        g_bot.seen_on = g_bot.now;
    } else if (g_bot.now - g_bot.seen_on > 160) {                            /* eight seconds and nothing happened: forget the plan, and not this way again */
        g_bot.seen_on = g_bot.now;
        if (b->steps && g_bot.step + 1 < b->steps) avoid(b->path[g_bot.step + 1], 1200);
        if (g_bot.state == GO && g_bot.has_target) shun(g_bot.target, 1200);
        b->steps = 0;
        g_bot.to_air = g_bot.gasp = g_bot.going = g_bot.has_target = 0;
        g_bot.state = SEARCH;
    }
    if (U8(self, XB_FIGHT) && defend(lp, gm, b, box, F32(self, XB_HEALTH))) return;
    Known *feet = look_at_cell(g_bot.me);
    if (feet->kind == LAVA || feet->kind == BAD) {                            /* out of it, the way we came */
        dig_stop(gm);
        stand();
        if (b->steps && g_bot.step < b->steps) walk_to(box, b->path[g_bot.step ? g_bot.step - 1 : 0]);
        g_walk.jump = 1;
        g_bot.status = "Getting out";
        return;
    }
    for (int i = 1; i >= 0; i--) {                                           /* something fell on it: out of there first */
        Cell in = {g_bot.me.x, g_bot.me.y + i, g_bot.me.z};
        if (!(look_at_cell(in)->flags & IS_FALLING) || box[1] > (float)in.y + 0.9f) continue;
        stand();
        g_bot.status = "Digging itself out";
        if (dig(lp, gm, in) >= 0) return;
    }
    int deep = 0, up_free;
    while (deep < 40 && look(g_bot.me.x, g_bot.me.y + 1 + deep, g_bot.me.z)->kind == WATER) deep++;
    up_free = open_cell(look(g_bot.me.x, g_bot.me.y + 1 + deep, g_bot.me.z));
    if (deep) g_bot.under++;
    else { g_bot.under -= g_bot.under > 4 ? 4 : g_bot.under; g_bot.last_air = g_bot.me; g_bot.wet_steps = 0; }
    if (deep && !same_cell(g_bot.me, g_bot.was_at)) g_bot.wet_steps++;
    g_bot.was_at = g_bot.me;
    g_under = g_bot.under;
    int back = up_free ? 8 * deep : 20 + 10 * g_bot.wet_steps;                               /* the way it came */
    if (deep && !g_bot.gasp && b->steps && g_bot.state == GO) {               /* or on, when there is air ahead sooner */
        int on = 10, i = g_bot.step + 1;
        for (; i < b->steps && on < back; i++) {
            Cell c = b->path[i];
            on += look_at_cell(c)->kind == SOLID ? 80 : 10;
            if (look(c.x, c.y + 1, c.z)->kind != WATER) break;
        }
        if (i < b->steps && on < back) back = on;
    }
    if (g_bot.under + back > 260 && deep && !g_bot.gasp) {                    /* there is air for 300 ticks, and it has to last for the way back */
        g_bot.gasp = 1;
        g_bot.to_air = 0;
        if (++g_bot.dives >= 3 && g_bot.has_target) { shun(g_bot.target, 6000); g_bot.dives = 0; }      /* too deep for one breath */
    }
    if (g_bot.gasp && g_bot.under < 20) { g_bot.gasp = 0; b->steps = 0; }
    if (g_bot.gasp) {
        g_bot.state = SEARCH;
        g_bot.going = 0;
        stand();
        if (deep && !up_free && g_bot.to_air != 3) {                          /* something is overhead: find the way out */
            if (!g_bot.to_air) { plan_quick(b, standing(box), g_bot.last_air, 1); g_bot.to_air = 1; }
            if (g_bot.to_air == 1) {
                int r = plan_some(b, 1500);
                if (r > 0) { g_bot.to_air = 2; g_bot.step = g_bot.stuck = 0; g_bot.near = 1e9f; }
                else if (r < 0) g_bot.to_air = 3;
            }
            if (g_bot.to_air == 2) {
                int r = follow(lp, gm, b, box);
                if (r < 0) g_bot.to_air = 0;
                else if (!r) { g_bot.status = "Getting air"; return; }
            }
            g_bot.status = "Getting air";
            if (g_bot.to_air != 3) return;
        }
        Known *above = look(g_bot.me.x, g_bot.me.y + 2, g_bot.me.z);
        walk_to(box, g_bot.me);                                               /* the middle, or an edge overhead holds it back */
        g_walk.jump = 1;
        g_walk.dive = 0;
        g_bot.status = "Getting air";
        if (above->kind == SOLID && deep) { Cell up = {g_bot.me.x, g_bot.me.y + 2, g_bot.me.z}; dig(lp, gm, up); }
        else if (g_dig.on) dig_stop(gm);
        return;
    }
    float hp = health(lp), low = F32(self, XB_HEALTH);
    if (hp >= 0.0f && !g_mob.rest && (hp < low || (g_bot.rest && hp < low + 4.0f))) {      /* never while something shoots at it */
        if (!g_bot.rest) popup("XrayBot", "Low health: resting");
        g_bot.rest = 1;
        dig_stop(gm);
        stand();
        if (has(lp, MC_IN_WATER)) g_walk.jump = 1;
        g_bot.status = shelter(lp, gm, box) ? "Building a shelter" : "Resting";
        return;
    }
    g_bot.rest = 0;
    if (g_bot.now % 10 == 0 || g_bot.throwing) {
        Bag in;
        look_into(lp, &in, down(F32(self, XB_KEEP)));
        if (U8(self, XB_JUNK) && in.junk >= 0 && has(lp, MC_ON_GROUND) && (in.empty <= 4 || (g_bot.throwing && in.empty < 12))) {
            g_bot.throwing = 1;                                               /* before it is full, and then enough for a while */
            if (throw_junk(lp, gm, box, b, in.junk)) return;
        }
        if (g_bot.throwing) {
            g_bot.throwing = 0;
            if (g_bot.state == GO || g_bot.state == DIG) replan(b);
        }
        int full = !in.empty && !in.room;                                     /* a stack that is not full has room too */
        if (U8(self, XB_BAG) && full) {
            if (g_bot.state != WAIT) popup("XrayBot", "Your inventory is really full");
            g_bot.state = WAIT;
            g_bot.wait = 40;
        }
    }

    int range = (int)F32(self, XB_RANGE);
    if (U8(self, XB_EXPLORE) && range < 40) range = 40;                       /* while it explores it looks as far as it can: that finds four times as much */
    if (g_bot.note > 0) g_bot.note--;
    if (g_bot.state != SEARCH && g_bot.state != PLAN) {                       /* looks ahead a little in every tick, so that the next one is known already */
        if (g_scan.on || !g_scan.whole || g_bot.now - g_scan.done_at > 100 || scan_far() > 6) for (int i = 0; i < 4 && !scan_some(1000, range) && in_time(3); i++) {}
    }

    int r;
    switch (g_bot.state) {
    case WAIT:
        dig_stop(gm);
        g_bot.status = "Inventory full";
        if (--g_bot.wait <= 0) g_bot.state = SEARCH;
        break;
    case SEARCH:
        g_bot.status = "Searching";
        g_bot.going = 0;
        stand();
        if (has(lp, MC_IN_WATER)) keep_level(box, g_bot.level);
        if (U8(self, XB_COLLECT) && (drops_left() || g_bot.owed)) { g_bot.state = COLLECT; g_bot.close = 0; break; }     /* never leaves anything behind */
        if (g_bot.finds && pick_goals(b)) {
            g_bot.has_target = 1;
            g_bot.tries = 0;
            replan(b);
            goto plan;                                                        /* at once, not in the next tick */
        }
        if (!g_scan.on && (scan_far() > 2 || (g_scan.whole == 1 && g_scan.done_at < g_bot.now - 1))) scan_reset();       /* that was looked for somewhere else, or not to the end */
        if (g_scan.on || !g_scan.whole) {
            for (int i = 0; i < 40 && !scan_some(1000, range) && in_time(6); i++) {}
            break;                                                            /* what it found is looked at in the next tick */
        }
        {
            scan_reset();
            g_bot.finds = 0;
            g_bot.done++;
            remember_here(g_bot.me);
            if (!explore(self, lp, b, range)) {
                int away = whole(g_bot.home.x - g_bot.me.x) + whole(g_bot.home.y - g_bot.me.y) + whole(g_bot.home.z - g_bot.me.z);
                if (!g_bot.went_back && away > 6) {                           /* there may be more around the place it started from */
                    g_bot.went_back = 1;
                    g_bot.target = g_bot.home;
                    g_bot.has_target = 0;
                    append(g_bot.name, 0, sizeof g_bot.name, "the start");
                    replan(b);
                } else {
                    g_bot.status = "Nothing in range";
                    g_bot.state = SEARCH;
                    if (g_bot.shuns && g_bot.retried < 2 && ++g_bot.idle > 5) {       /* what it gave up on may work from here */
                        g_bot.idle = g_bot.shuns = 0;
                        g_bot.retried++;
                    }
                }
            }
        }
        break;
    case PLAN:
    plan:
        g_bot.status = "Planning";
        stand();
        if (has(lp, MC_IN_WATER)) keep_level(box, g_bot.level);
        if (g_bot.begin) {                                                    /* never from the middle of a jump */
            if (!has(lp, MC_ON_GROUND) && !has(lp, MC_IN_WATER) && g_bot.begin++ < 40) break;
            g_bot.begin = 0;
            if (g_bot.has_target && b->goal_count) plan_any(b, standing(box));
            else plan_begin(b, standing(box), g_bot.target, g_bot.going ? (g_bot.exact ? 5 : 2) : g_bot.has_target ? 1 : 6);
        }
        r = 0;
        for (int i = 0; i < 40 && !r && in_time(6); i++) r = plan_some(b, 200);
        if (!r && b->pass && ++b->spent > 6) r = g_slow = 1.0f, plan_end(b);  /* a way is known: no more waiting for a better one */
        if (r > 0) {
            if (g_bot.has_target) {
                g_bot.target = b->goal;
                name_target();
                int left = vein_size(g_bot.target);
                if (!g_bot.vein || left > g_bot.vein) { g_bot.vein_of = left + (g_bot.vein ? g_bot.vein_of - g_bot.vein : 0); g_bot.vein = left; }
            } g_bot.state = GO; g_bot.step = 0; g_bot.stuck = 0; g_bot.near = 1e9f; }
        else if (r < 0) {
            b->steps = 0;
            if (g_bot.going) lose_drop();
            else if (g_bot.has_target) { for (int i = 0; i < b->goal_count; i++) shun(b->goals[i], 1200); g_bot.vein = 0; }      /* none of them */
            else way_failed();                                                /* no way there: another direction */
            g_bot.state = SEARCH;
            g_bot.has_target = 0;
        }
        break;
    case GO:
        if (g_bot.has_target && !(look_at_cell(g_bot.target)->flags & IS_WANTED)) { dig_stop(gm); g_bot.state = SEARCH; break; }     /* gone */
        if (!g_bot.has_target && !g_bot.going && g_bot.now % 5 == 0 && !g_dig.on && g_bot.finds && has(lp, MC_ON_GROUND) && pick_goals(b)) {
            way_worked();
            g_bot.has_target = 1;                                             /* it saw something on the way to new ground: that first */
            g_bot.tries = 0;
            replan(b);
            goto plan;
        }
        r = follow(lp, gm, b, box);
        if (r > 0 && !g_bot.going && !g_bot.has_target) way_worked();
        if (r > 0 && g_bot.going) { stand(); g_bot.going = 0; g_bot.state = COLLECT; b->steps = 0; break; }
        if (r > 0) { stand(); g_bot.stuck = 0; g_bot.state = g_bot.has_target ? DIG : SEARCH; b->steps = g_bot.has_target ? b->steps : 0; }
        else if (r < 0) {
            dig_stop(gm);
            stand();
            if (++g_bot.tries <= 3) { if (g_bot.has_target && g_bot.vein) vein_goals(b, g_bot.target); replan(b); }
            else {
                g_bot.tries = 0;
                if (g_bot.going) lose_drop();
                else if (g_bot.has_target) shun(g_bot.target, 2400);
                else way_failed();
                g_bot.state = SEARCH;
            }
        }
        break;
    case DIG:
        g_bot.status = "Digging";
        Cell from = b->steps ? b->path[b->steps - 1] : g_bot.me;              /* dig from where the plan said, also when it drifts */
        if (whole(from.x - g_bot.me.x) + whole(from.z - g_bot.me.z) > 1) from = g_bot.me;
        if (walk_to(box, from) < 0.25f) stand();
        if (has(lp, MC_IN_WATER)) {
            keep_level(box, (float)from.y);
            if (size_of(box[1] - (float)from.y) > 1.2f && ++g_bot.stuck < 90) { g_bot.status = "Swimming"; break; }
        }
        r = dig(lp, gm, g_bot.target);
        if (r == 0) {
            g_bot.mined++;
            g_bot.dives = g_bot.went_back = g_bot.idle = g_bot.retried = 0;
            g_bot.has_target = 0;
            drops_from(g_bot.target);
            g_bot.vein = g_bot.vein > 0 ? g_bot.vein - 1 : 0;
            Cell was = g_bot.target;
            if (vein_goals(b, was)) {                                         /* the whole vein first, then all that fell out of it */
                g_bot.has_target = 1;
                g_bot.tries = 0;
                replan(b);
                goto plan;
            }
            g_bot.vein = g_bot.vein_of = 0;
            g_bot.state = U8(self, XB_COLLECT) ? COLLECT : SEARCH;
        } else if (r < 0) { shun(g_bot.target, 2400); g_bot.has_target = 0; g_bot.state = SEARCH; }
        break;
    case COLLECT:                                                             /* go to each thing it dropped, until it is really picked up */
        g_bot.status = "Picking up";
        stand();
        if (has(lp, MC_IN_WATER)) keep_level(box, g_bot.level);
        Cell it;
        if (!next_drop(lp, &it)) {
            int since = g_bot.now - g_bot.broke_at, patience = g_bot.nothing >= 2 ? 14 : 30;
            if (!g_bot.owed) { g_bot.state = SEARCH; g_bot.close = 0; break; }                   /* everything is confirmed: on to the next, without waiting */
            g_bot.status = "Looking for the drop";
            if (since > 12 && !g_bot.rescued) { g_bot.rescued = 1; if (drops_rescue(lp)) break; }
            if (since < patience) break;
            if (++g_bot.nothing == 2) popup("XrayBot", "Nothing drops: is the pickaxe good enough?");
            g_bot.lost += g_bot.owed;
            g_bot.owed = 0;
            g_bot.state = SEARCH;
            break;
        }
        {
            Drop *d = &g_drops.it[g_drops.at];
            float *things = (float *)PTR(d->actor, OFF_BOX), high = things[1] - box[1], x = (things[0] + things[3]) * 0.5f, z = (things[2] + things[5]) * 0.5f;
            float ox = x - (box[0] + box[3]) * 0.5f, oz = z - (box[2] + box[5]) * 0.5f, off = root(ox * ox + oz * oz);
            int flat = whole(it.x - g_bot.me.x) + whole(it.z - g_bot.me.z);
            Known *way = look(it.x, g_bot.me.y, it.z);
            int open = open_cell(way) || way->kind == WATER, level = high > -0.45f && high < 2.2f;
            if (flat <= 1 && level && (open || off < 1.1f) && g_bot.close < (g_bot.exact ? 60 : 30)) {     /* right onto it, until it is gone */
                g_bot.close++;
                if (off > 0.12f && open && (!flat || way->kind == WATER || holds(look(it.x, g_bot.me.y - 1, it.z)))) {
                    float k = between(off * 3.0f, 0.2f, 1.0f) / off;
                    g_walk.on = 1; g_walk.x = ox * k; g_walk.z = oz * k;
                }
                if (has(lp, MC_IN_WATER)) keep_level(box, things[1] - 0.6f);
                break;
            }
            if (g_bot.exact && g_bot.close >= 60) { lose_drop(); break; }     /* it stood right there and it did not come along */
            g_bot.exact = g_bot.close >= 30;                                  /* close was not enough: the very place where it lies */
            if (g_bot.exact) g_bot.close = 0;
            g_bot.target = it;
            g_bot.has_target = 0;
            g_bot.going = 1;
            g_bot.tries = 0;
            append(g_bot.name, 0, sizeof g_bot.name, "what it dropped");
            replan(b);
            goto plan;
        }
        break;
    }
    if (g_bot.state != SEARCH || !g_scan.on) return;
    int at = append_int(g_bot.detail, 0, sizeof g_bot.detail, g_scan.r * 100 / (range > 0 ? range : 1));
    append(g_bot.detail, at, sizeof g_bot.detail, "% looked through");
}

/* ---- keys in a menu --------------------------------------------------------------------------------------------
 * Every tick the game asks an object whether you may move. In a menu or another window it says no: all movement keys are
 * wiped, and the server hears that you stand still. Whoever is moved all the same gets pulled back. So while the bot works
 * there, that one question is answered with yes, and the bot holds real keys: the game and the server see the same. */
#define GATE_COPY 40
static struct { void **object, **before; void *table[GATE_COPY + 1]; int open; } g_gate;

static uint8_t gate_answer(void *self) {
    typedef uint8_t (*ask_fn)(void *);
    return g_gate.open || ((ask_fn)g_gate.before[1])(self);
}

static void gate_close(void) {
    g_gate.open = 0;
    if (g_gate.object && readable(g_gate.object, 8) && *g_gate.object == (void *)(g_gate.table + 1)) *g_gate.object = g_gate.before;
    g_gate.object = 0;
}

/* registry + 0x20 .. + 0x28: a list of 0x30 bytes each, +0x10 the thing, +0x28 what it is, +0x2C 4 = empty. */
static void **gate_find(uint8_t *reg) {
    if (!readable(reg, 0x78)) return 0;
    uint8_t *at = PTR(reg, 0x20), *end = PTR(reg, 0x28), *game = game_base();
    uint32_t image = U32(game, U32(game, 0x3C) + 0x50);
    if (end <= at || (uint64_t)(end - at) > 0x30u * 4096u || (uint64_t)(end - at) % 0x30u || !readable(at, (uint64_t)(end - at))) return 0;
    for (; at < end; at += 0x30) {
        if (U32(at, 0x28) != MC_EXTERNAL_DATA || U8(at, 0x2C) == 4) continue;
        void **object = readable(PTR(at, 0x10), 8) ? *(void ***)PTR(at, 0x10) : 0;
        if (!readable(object, 8)) return 0;
        void **table = *object;
        if (table == g_gate.table + 1) return object;
        if (!readable(table - 1, (GATE_COPY + 1) * 8)) return 0;
#ifndef OWN_BASES
        for (int i = 0; i < 3; i++) if ((uint64_t)((uint8_t *)table[i] - game) >= image) return 0;       /* not the game's own code */
#endif
        (void)image;
        return object;
    }
    return 0;
}

static int gate_open(uint8_t *lp) {
    void **object = gate_find(PTR(lp, OFF_REGISTRY));
    if (!object) { gate_close(); return 0; }
    if (*object != (void *)(g_gate.table + 1)) {
        g_gate.before = *object;
        for (int i = 0; i <= GATE_COPY; i++) g_gate.table[i] = g_gate.before[i - 1];
        g_gate.table[2] = (void *)gate_answer;
        g_gate.object = object;
        *object = g_gate.table + 1;
    }
    g_gate.open = 1;
    return 1;
}

/* Only when the game does not let the keys through: it is moved the way the keys would have moved it. */
static void drive(uint8_t *lp) {
    float *state = (float *)PTR(lp, OFF_STATE), *speed = state + 6;
    if (!readable(state, 36)) return;
    float x = g_walk.x, z = g_walk.z;
    if (has(lp, MC_IN_WATER)) {
        speed[0] = speed[0] * 0.8f + x * 0.02f;
        speed[2] = speed[2] * 0.8f + z * 0.02f;
        if (g_walk.jump) speed[1] = g_bot.stuck > 12 ? 0.3f : between(speed[1] + 0.05f, -0.5f, 0.12f);          /* 0.3: over the edge, out of the water */
    } else if (has(lp, MC_ON_GROUND)) {
        speed[0] = x * 0.2158f;
        speed[2] = z * 0.2158f;
        if (g_walk.jump) speed[1] = 0.42f;
    } else {
        speed[0] += x * 0.02f;
        speed[2] += z * 0.02f;
    }
}

static void bot_tick(void *self, void *gm) {
    g_walk.dive = 0;
    bot_think(self, gm);
    if (g_walk.on && g_walk.dive && !g_walk.jump && g_lp && g_lp == local_player() && has(g_lp, MC_IN_WATER)) {
        float *state = (float *)PTR(g_lp, OFF_STATE);
        if (readable(state, 36) && state[7] > -0.16f) state[7] = between(state[7] - 0.05f, -0.16f, 1.0f);
    }
    if (!g_walk.on || !g_lp || g_lp != local_player() || (g_bot.away && !U8(self, XB_MENUS))) { gate_close(); return; }
    if (!g_bot.away) gate_close();
    else if (!gate_open(g_lp)) { drive(g_lp); return; }
    uint8_t *keys = move_keys(g_lp);                                          /* every tick, not only with every picture: when the picture stutters, */
    if (keys) bot_move(self, keys);                                           /* several ticks would go by with the old keys, and it walks too far */
}

static uint8_t *move_keys(uint8_t *lp) { return element(pool(PTR(lp, OFF_REGISTRY), MC_MOVE_INPUT), U32(lp, OFF_ENTITY), 0x64); }

static void let_go(uint8_t *keys) {                                           /* of forward, back, left, right, sprint and jump */
    keys[0x10] &= 0x7Fu;
    keys[0x11] &= 0x1Eu;
    keys[0x12] &= 0xFEu;
    F32(keys, 0x24) = F32(keys, 0x28) = 0.0f;
}

/* The keys that go where the bot wants, from wherever the camera looks. Your own keys take over at once. */
static void bot_move(void *self, uint8_t *keys) {
    (void)self;
    uint8_t *lp = local_player();
    if (!lp || !g_walk.on || !(keys_usable() || g_gate.open) || your_keys()) return;
    float *turn = (float *)PTR(lp, OFF_ROTATION);
    if (!readable(turn, 8)) return;
    float yaw = turn[1] * 0.01745329f, s = sine(yaw), c = sine(yaw + 1.57079633f);
    float ahead = -s * g_walk.x + c * g_walk.z, left = c * g_walk.x + s * g_walk.z;
    let_go(keys);
    if (ahead > 0.3f) keys[0x11] |= 0x20u;
    if (ahead < -0.3f) keys[0x11] |= 0x40u;
    if (left > 0.3f) keys[0x11] |= 0x80u;
    if (left < -0.3f) keys[0x12] |= 0x01u;
    if (g_walk.jump) MOVE_JUMP(keys);
    F32(keys, 0x24) = left;
    F32(keys, 0x28) = ahead;
}

/* Tells the server where the bot looks, and turns the movement with it so that it still goes the same way. */
static void bot_send(void *self, uint8_t *packet) {
    if (!readable(packet, 0x90)) return;
    typedef int (*id_fn)(void *);
    int id = (*(id_fn **)packet)[1](packet);
    if (id == 0x90 && g_walk.on && g_bot.away && !g_gate.open) {             /* no keys there: say how it moves all the same */
        static const uint8_t moves[3] = {0x5C, 0x64, 0x80};
        float yaw = wrapped(F32(packet, 0x34)) * 0.01745329f, s = sine(yaw), c = sine(yaw + 1.57079633f);
        for (int i = 0; i < 3; i++) {
            F32(packet, moves[i]) = c * g_walk.x + s * g_walk.z;
            F32(packet, moves[i] + 4) = -s * g_walk.x + c * g_walk.z;
        }
    }
    if (!U8(self, XB_FREE_LOOK) || g_look.ticks <= 0) return;
    if (id == 0x90) {                                                        /* PlayerAuthInput */
        static const uint8_t moves[3] = {0x5C, 0x64, 0x80};
        float turn = (g_look.yaw - F32(packet, 0x34)) * 0.01745329f, s = sine(wrapped(turn * 57.2957795f) * 0.01745329f), c = sine(wrapped(turn * 57.2957795f + 90.0f) * 0.01745329f);
        for (int i = 0; i < 3; i++) {
            float *v = (float *)(packet + moves[i]), x = v[0], y = v[1];
            v[0] = x * c + y * s;
            v[1] = -x * s + y * c;
        }
        float p = g_look.pitch * 0.01745329f, q = g_look.yaw * 0.01745329f, flat = sine(p + 1.57079633f);
        F32(packet, 0x30) = F32(packet, 0x6C) = g_look.pitch;
        F32(packet, 0x34) = F32(packet, 0x50) = F32(packet, 0x70) = g_look.yaw;
        F32(packet, 0x74) = -sine(q) * flat;
        F32(packet, 0x78) = -sine(p);
        F32(packet, 0x7C) = sine(q + 1.57079633f) * flat;
    } else if (id == 0x13) {                                                 /* MovePlayer */
        F32(packet, 0x44) = g_look.pitch;
        F32(packet, 0x48) = F32(packet, 0x4C) = g_look.yaw;
    }
}

/* So that you see it too, from outside: the head and the body turn, the camera does not. */
static void bot_head(void *self, float *turn, float *head, uint8_t *yes) {
    if (!turn || !head || !yes || !U8(self, XB_FREE_LOOK) || g_look.ticks <= 0) return;
    *yes = 1;
    turn[0] = g_look.pitch;
    turn[1] = *head = g_look.yaw;
}

static void bot_body(void *self, uint8_t *yes) {
    uint8_t *lp = local_player();
    if (!yes || !lp || !U8(self, XB_FREE_LOOK) || g_look.ticks <= 0) return;
    *yes = 1;
    float *body = (float *)element(pool(PTR(lp, OFF_REGISTRY), HASH_BODY_TURN), U32(lp, OFF_ENTITY), 8);
    if (body) body[0] = g_look.yaw;
}

static void ink(float r, float g, float b, float a) {
    typedef void (*fn)(float, float, float, float);
    CALL(fn, RVA_DRAW_SET_COLOR)(r, g, b, a);
}

static void box3(Cell c, int filled, float in) {
    float low[3] = {(float)c.x + in, (float)c.y + in, (float)c.z + in}, high[3] = {(float)c.x + 1.0f - in, (float)c.y + 1.0f - in, (float)c.z + 1.0f - in};
    typedef void (*lines_fn)(const float *, const float *, float, uint8_t);
    typedef void (*filled_fn)(const float *, const float *, float, uint8_t, uint8_t);
    if (filled) CALL(filled_fn, RVA_BOX_FILLED)(low, high, 1.0f, 1, 1);
    else CALL(lines_fn, RVA_BOX_LINES)(low, high, 1.0f, 1);
}

static void line3(const float *a, const float *b) {
    typedef void (*fn)(const float *, const float *, uint8_t);
    CALL(fn, RVA_LINE)(a, b, 1);
}

/* The blocks it is going to put down. */
static int builds_left(Brain *b, int draw) {
    int n = 0;
    Cell w;
    for (int i = g_bot.step; b->steps && i + 1 < b->steps; i++) {
        if (!to_build(b->path[i], b->path[i + 1], &w)) continue;
        if (draw && ++n <= 32) box3(w, 0, 0.08f);
        else if (!draw) n++;
    }
    return n;
}

static int blocks_left(Brain *b, int draw) {
    int n = 0;
    for (int i = g_bot.step; b->steps && i + 1 < b->steps; i++) {
        Cell open[8];
        int count = needed(b->path[i], b->path[i + 1], open);
        for (int k = 0; k < count; k++) {
            if (look_at_cell(open[k])->kind != SOLID) continue;
            n++;
            if (draw && n <= 48 && !(g_dig.on && same_cell(open[k], g_dig.at))) box3(open[k], 0, 0.04f);
        }
    }
    return n;
}

/* The preview: the way in blue, what will be broken in orange, what will be built in light blue, what is being broken in red, the goal in green. */
static void bot_world(void *self) {
    uint8_t *lp = local_player();
    Brain *b = g_brain;
    if (!lp || lp != g_lp || !b || !blocks_open(lp, &g_blocks)) return;
    if (!U8(self, XB_FREE_LOOK) && g_look.ticks > 0 && keys_usable()) {       /* turn the camera itself, smoothly */
        float *turn = (float *)PTR(lp, OFF_ROTATION), k = between(F32(dll_base(), RVA_DELTA_TIME), 0.001f, 0.05f) * 14.0f;
        if (readable(turn, 8)) {
            turn[0] = between(turn[0] + (g_look.pitch - turn[0]) * k, -89.0f, 89.0f);
            turn[1] = wrapped(turn[1] + wrapped(g_look.yaw - turn[1]) * k);
            float *head = (float *)element(pool(PTR(lp, OFF_REGISTRY), HASH_HEAD_TURN), U32(lp, OFF_ENTITY), 8);
            if (head) head[0] = turn[1];
        }
    }
    if (!U8(self, XB_PREVIEW)) return;
    if (g_bot.state == GO || g_bot.state == DIG) {
        ink(0.25f, 0.65f, 1.0f, 1.0f);
        for (int i = g_bot.step; g_bot.state == GO && i + 1 < b->steps; i++) {
            float p[3] = {(float)b->path[i].x + 0.5f, (float)b->path[i].y + 0.2f, (float)b->path[i].z + 0.5f};
            float q[3] = {(float)b->path[i + 1].x + 0.5f, (float)b->path[i + 1].y + 0.2f, (float)b->path[i + 1].z + 0.5f};
            line3(p, q);
        }
        ink(1.0f, 0.62f, 0.16f, 1.0f);
        if (g_bot.state == GO) blocks_left(b, 1);
    ink(0.25f, 0.85f, 0.95f, 1.0f);                                          /* light blue: what it will build */
    builds_left(b, 1);
        if (g_bot.has_target) { ink(0.25f, 0.95f, 0.45f, 0.45f); box3(g_bot.target, 1, 0.0f); }
    }
    if (g_dig.on) { ink(1.0f, 0.25f, 0.25f, 0.55f); box3(g_dig.at, 1, 0.5f * g_dig.share); }           /* shrinks as it breaks */
    ink(0.80f, 0.55f, 1.0f, 0.8f);
    for (int i = 0; i < g_bot.finds && i < 24; i++) if (!g_bot.has_target || !same_cell(g_bot.find[i], g_bot.target)) box3(g_bot.find[i], 0, 0.1f);
}

static void bot_draw(void *self, void *ctx) {
    (void)ctx;
    float w, h;
    if (!U8(self, XB_INFO) || !can_draw(&w, &h)) return;
    char first[64], second[96];
    int going = g_bot.state == PLAN || g_bot.state == GO || g_bot.state == DIG, at = append(first, 0, sizeof first, g_bot.status);
    if (going && g_bot.name[0]) { at = append(first, at, sizeof first, ": "); append(first, at, sizeof first, g_bot.name); }
    at = append(second, 0, sizeof second, g_bot.detail);
    if ((g_bot.state == GO || g_bot.state == DIG) && g_brain && local_player() == g_lp && blocks_open(g_lp, &g_blocks)) {
        int dx = g_bot.target.x - g_bot.me.x, dy = g_bot.target.y - g_bot.me.y, dz = g_bot.target.z - g_bot.me.z;
        int left = g_brain->steps - g_bot.step, dig = g_bot.state == GO ? blocks_left(g_brain, 0) + g_bot.has_target : 1, put = g_bot.state == GO ? builds_left(g_brain, 0) : 0;
        at = append_int(second, at, sizeof second, (int)(root((float)(dx * dx + dy * dy + dz * dz)) + 0.5f));
        at = append(second, at, sizeof second, "m, ");
        at = append_int(second, at, sizeof second, dig);
        at = append(second, at, sizeof second, " to break");
        if (put) { at = append(second, at, sizeof second, ", "); at = append_int(second, at, sizeof second, put); at = append(second, at, sizeof second, " to build"); }
        if (g_bot.state == GO && g_brain->steps > 0) {
            at = append(second, at, sizeof second, ", ");
            at = append_int(second, at, sizeof second, 1 + (int)(g_brain->cost * (float)left / (float)g_brain->steps * 0.05f));
            at = append(second, at, sizeof second, "s");
        }
        if (g_bot.vein_of > 1 && g_bot.vein && g_bot.has_target) {
            at = append(second, at, sizeof second, ", vein ");
            at = append_int(second, at, sizeof second, g_bot.vein_of - g_bot.vein + 1);
            at = append(second, at, sizeof second, "/");
            at = append_int(second, at, sizeof second, g_bot.vein_of);
        }
    }
    if (g_bot.state == COLLECT && g_drops.n) { at = append_int(second, at, sizeof second, g_drops.n); at = append(second, at, sizeof second, " on the ground"); }
    else if (g_bot.state != GO && g_bot.state != DIG && g_bot.note > 0) at = append(second, at, sizeof second, "Got it");
    char third[96];
    at = append_int(third, 0, sizeof third, g_bot.mined);
    at = append(third, at, sizeof third, " mined, ");
    at = append_int(third, at, sizeof third, g_bot.got);
    at = append(third, at, sizeof third, " picked up");
    if (g_bot.lost) { at = append(third, at, sizeof third, ", "); at = append_int(third, at, sizeof third, g_bot.lost); at = append(third, at, sizeof third, " lost"); }
    if (g_have) { at = append(third, at, sizeof third, ", "); at = append_int(third, at, sizeof third, g_have); at = append(third, at, sizeof third, " blocks"); }
    if (g_bot.thrown) { at = append(third, at, sizeof third, ", "); at = append_int(third, at, sizeof third, g_bot.thrown); append(third, at, sizeof third, " thrown out"); }
    float big = 0.9f, small = 0.72f, a = text_width(first, big), c = text_width(second, small), e = text_width(third, small), line = text_height(big), under = text_height(small);
    if (e > c) c = e;
    float wide = (a > c ? a : c) + 14.0f, tall = line + under * 2.0f + 12.0f, x = 8.0f, y = h * 0.40f;
    if (wide < 96.0f) wide = 96.0f;
    draw_begin();
    card(x, y, x + wide, y + tall);
    if (g_dig.on) rect(x, y + tall - 2.2f, x + wide * g_dig.share, y + tall, RED);
    draw_end();
    text(x + 7.0f, y + 2.5f, first, big, INK);
    text(x + 7.0f, y + 3.5f + line, second, small, GREY);
    text(x + 7.0f, y + 5.0f + line + under, third, small, GREY);
    flush();
}

/* ---- BaseFinder --------------------------------------------------------------------------------------------------- */

#define BF_GROUPS     0x60u      /* STORAGE .. FARM */
#define BF_VILLAGES   0x65u      /* hide them */
#define BF_LIST       0x66u
#define BF_POPUP      0x67u
#define BF_BOXES      0x68u
#define BF_LINES      0x69u
#define BF_CHUNKS     0x6Cu
#define BF_SCORE      0x70u
#define BF_SPEED      0x74u

#define PLACES      40
#define SEEN        2048
#define NEAR_BY     22           /* finds this close belong together */

typedef struct { float x, y, z; int n, score, village, told; uint8_t count[SIGNS]; } Place;
typedef struct { int x, z, when; } Seen;
static Place g_places[PLACES];
static Seen g_seen[SEEN];
static struct { uint8_t *me; int now, on, cx, cz, x, y, z, solid, places, chunks, first, ring; } g_base;

static void base_stop(void *self) {
    (void)self;
    memset(g_seen, 0, sizeof g_seen);
    g_base.on = g_base.places = g_base.chunks = 0;
    g_base.me = 0;
}

static Seen *seen(int x, int z) {
    uint32_t h = ((uint32_t)x * 0x9E3779B1u ^ (uint32_t)z * 0x85EBCA6Bu) >> 21;
    for (int i = 0; i < 16; i++, h = (h + 1) & (SEEN - 1)) if (!g_seen[h].when || (g_seen[h].x == x && g_seen[h].z == z) || i == 15) return &g_seen[h];
    return 0;
}

static int sure_seen(int x, int z) { Seen *s = seen(x, z); return s->when && s->x == x && s->z == z && (s->when > 0 || g_base.now < -s->when); }

/* The nearest chunk that was not looked through yet. */
static int next_chunk(int x, int z, int range) {
    for (int r = 0; r <= range; r++)
        for (int i = -r; i <= r; i++)
            for (int k = -r; k <= r; k += whole(i) == r || !r ? 1 : 2 * r)
                if (!sure_seen(x + i, z + k)) { g_base.cx = x + i; g_base.cz = z + k; g_base.ring = r; return 1; }
    return 0;
}

static int points(Place *p, uint8_t *self) {
    int sum = 0;
    for (uint32_t i = 0; i < SIGNS; i++) {
        if (!p->count[i] || g_signs[i].group == VILLAGE || (self && !U8(self, BF_GROUPS + g_signs[i].group))) continue;
        sum += g_signs[i].points * (p->count[i] < 5 ? p->count[i] : 5);      /* a hundred planks are not a hundred bases */
    }
    return sum;
}

static void found(uint8_t *self, int x, int y, int z, uint8_t sign) {
    Place *best = 0;
    float fx = (float)x + 0.5f, fy = (float)y + 0.5f, fz = (float)z + 0.5f, least = (float)(NEAR_BY * NEAR_BY);
    for (int i = 0; i < g_base.places; i++) {
        float dx = g_places[i].x - fx, dy = (g_places[i].y - fy) * 0.7f, dz = g_places[i].z - fz, far = dx * dx + dy * dy + dz * dz;
        if (far < least) { least = far; best = &g_places[i]; }
    }
    if (!best) {
        int at = g_base.places;
        if (at < PLACES) g_base.places++;
        else for (int i = at = 0; i < PLACES; i++) if (g_places[i].score < g_places[at].score) at = i;       /* the least likely one makes room */
        best = &g_places[at];
        memset(best, 0, sizeof *best);
    }
    float n = (float)++best->n;
    best->x += (fx - best->x) / n; best->y += (fy - best->y) / n; best->z += (fz - best->z) / n;
    if (best->count[sign] < 250) best->count[sign]++;
    if (g_signs[sign].group == VILLAGE) best->village = 1;
    best->score = points(best, self);
}

static int shown(uint8_t *self, Place *p) { return p->score >= (int)F32(self, BF_SCORE) && !(p->village && U8(self, BF_VILLAGES)); }

/* "Chest x6, Beacon": the three things that say the most */
static int contents(Place *p, uint8_t *self, char *out, int at, int cap) {
    uint8_t used[SIGNS];
    for (uint32_t i = 0; i < SIGNS; i++) used[i] = 0;
    for (int k = 0; k < 3; k++) {
        int best = -1, most = 0;
        for (uint32_t i = 0; i < SIGNS; i++) {
            int v = used[i] || !p->count[i] || g_signs[i].group == VILLAGE || !U8(self, BF_GROUPS + g_signs[i].group) ? 0 : g_signs[i].points * (p->count[i] < 5 ? p->count[i] : 5);
            if (v > most) { most = v; best = (int)i; }
        }
        if (best < 0) break;
        used[best] = 1;
        char name[24];
        const char *s = g_signs[best].name;
        while (*s == '*' || *s == '_') s++;
        pretty(name, sizeof name, s, length(s));
        if (k) at = append(out, at, cap, ", ");
        at = append(out, at, cap, name);
        if (p->count[best] > 1) { at = append(out, at, cap, " x"); at = append_int(out, at, cap, p->count[best]); }
    }
    return at;
}

static int spot(char *out, int at, int cap, Place *p) {
    at = append_int(out, at, cap, down(p->x));
    at = append(out, at, cap, " ");
    at = append_int(out, at, cap, down(p->y));
    at = append(out, at, cap, " ");
    return append_int(out, at, cap, down(p->z));
}

static void base_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    float *state = (float *)PTR(lp, OFF_STATE);
    if (!brain() || !readable(state, 36) || !blocks_open(lp, &g_blocks)) return;
    if (g_base.me != lp) { base_stop(self); forget_blocks(); g_base.me = lp; }                         /* another world */
    g_base.now++;
    int x = down(state[0]) >> 4, z = down(state[2]) >> 4, range = (int)F32(self, BF_CHUNKS);
    for (int budget = (int)(F32(self, BF_SPEED) * 1000.0f); budget > 0;) {
        if (!g_base.on) {
            if (!next_chunk(x, z, range)) break;
            g_base.on = 1;
            g_base.x = g_base.z = g_base.solid = 0;
            g_base.y = -64;
        }
        for (; budget > 0 && g_base.y < 320; budget -= 16) {                  /* 16 blocks in a row at a time */
            for (int i = 0; i < 16; i++) {
                int bx = g_base.cx * 16 + i, bz = g_base.cz * 16 + g_base.z;
                Known *k = look(bx, g_base.y, bz);
                if (k->kind != AIR) g_base.solid++;
                if (k->sign != NO_SIGN && (g_signs[k->sign].group == VILLAGE || U8(self, BF_GROUPS + g_signs[k->sign].group))) found(self, bx, g_base.y, bz, k->sign);
            }
            if (++g_base.z == 16) { g_base.z = 0; if (++g_base.y == 65 && !g_base.solid) g_base.y = 320; }   /* not loaded: do not read the rest */
        }
        if (g_base.y < 320) break;
        g_base.on = 0;
        Seen *s = seen(g_base.cx, g_base.cz);
        s->x = g_base.cx; s->z = g_base.cz;
        s->when = g_base.solid ? g_base.now : -(g_base.now + 200);             /* all air: not loaded yet, try again later */
        if (g_base.solid) g_base.chunks++;
        for (int i = 0; i < g_base.places; i++) {
            Place *p = &g_places[i];
            p->score = points(p, self);
            if (p->told || !shown(self, p)) continue;
            p->told = 1;
            if (!U8(self, BF_POPUP)) continue;
            char words[80];
            int at = spot(words, 0, sizeof words, p);
            at = append(words, at, sizeof words, ": ");
            contents(p, self, words, at, sizeof words);
            popup("Base found?", words);
        }
    }
}

static void base_world(void *self) {
    uint8_t *lp = local_player();
    if (!lp || lp != g_base.me) return;
    float *state = (float *)PTR(lp, OFF_STATE);
    if (!readable(state, 36)) return;
    for (int i = 0; i < g_base.places; i++) {
        Place *p = &g_places[i];
        if (!shown(self, p)) continue;
        ink(1.0f, 0.42f, 0.33f, 0.5f);
        Cell c = {down(p->x), down(p->y), down(p->z)};
        if (U8(self, BF_BOXES)) box3(c, 1, -0.5f);
        float from[3] = {state[0], state[1] - 1.5f, state[2]}, to[3] = {p->x, p->y, p->z};
        ink(1.0f, 0.42f, 0.33f, 1.0f);
        if (U8(self, BF_LINES)) line3(from, to);
    }
}

static void base_draw(void *self, void *ctx) {
    (void)ctx;
    float w, h;
    uint8_t *lp = local_player();
    if (!U8(self, BF_LIST) || !lp || lp != g_base.me || !can_draw(&w, &h)) return;
    float *state = (float *)PTR(lp, OFF_STATE);
    if (!readable(state, 36)) return;
    static const char ways[8][3] = {"S", "SW", "W", "NW", "N", "NE", "E", "SE"};
    char line[4][2][80];
    Place *order[4];
    int n = 0, all = 0;
    for (int i = 0; i < g_base.places; i++) {
        if (!shown(self, &g_places[i])) continue;
        all++;
        int at = n < 4 ? n++ : 4;
        while (at > 0 && order[at - 1]->score < g_places[i].score) { if (at < 4) order[at] = order[at - 1]; at--; }
        if (at < 4) order[at] = &g_places[i];
    }
    char title[64];
    int at = append(title, 0, sizeof title, all ? "Bases: " : "No bases yet, ");
    if (all) { at = append_int(title, at, sizeof title, all); at = append(title, at, sizeof title, ", "); }
    at = append_int(title, at, sizeof title, g_base.chunks);
    append(title, at, sizeof title, " chunks searched");
    float big = 0.85f, small = 0.72f, wide = text_width(title, big), top = text_height(big), row = text_height(small);
    for (int i = 0; i < n; i++) {
        float dx = order[i]->x - state[0], dz = order[i]->z - state[2];
        at = append_int(line[i][0], 0, 80, (int)(root(dx * dx + dz * dz) + 0.5f));
        at = append(line[i][0], at, 80, "m ");
        at = append(line[i][0], at, 80, ways[down((turn_of(dz, dx) - 90.0f) / 45.0f + 0.5f) & 7]);
        at = append(line[i][0], at, 80, "   ");
        at = spot(line[i][0], at, 80, order[i]);
        at = append(line[i][0], at, 80, "   score ");
        append_int(line[i][0], at, 80, order[i]->score);
        line[i][1][0] = 0;
        contents(order[i], self, line[i][1], 0, 80);
        for (int k = 0; k < 2; k++) { float v = text_width(line[i][k], small); if (v > wide) wide = v; }
    }
    float x = 8.0f, y = h * 0.52f, tall = top + 7.0f + (float)n * (row * 2.0f + 5.0f);
    draw_begin();
    card(x, y, x + wide + 14.0f, y + tall);
    draw_end();
    text(x + 7.0f, y + 2.5f, title, big, INK);
    for (int i = 0; i < n; i++) {
        float ly = y + top + 6.0f + (float)i * (row * 2.0f + 5.0f);
        text(x + 7.0f, ly, line[i][0], small, RED);
        text(x + 7.0f, ly + row + 1.0f, line[i][1], small, GREY);
    }
    flush();
}

/* ---- adding them to the client ------------------------------------------------------------------------------------ */

NAME(bot_name, "XrayBot")
NAME(base_name, "BaseFinder")
enum { BOT, BASES, COUNT };
static uint8_t g_added;
#include "yorune_adding_26_71.h"

void bots_register(void *manager) {
    typedef void (*others_fn)(void *);
    CALL(others_fn, RVA_REGISTER_EXTRAS)(manager);
    if (!manager || g_added) return;
    g_added = 1;
    g_manager = manager;
    uint8_t *m;
    if ((m = add_module(manager, BOT, 4, "XrayBot", "Mines for you", bot_name, (void *)bot_tick, (void *)bot_stop, (void *)bot_draw))) {
        void *volatile *vt = g_table[BOT];
        listen(BOT, 0, (void *)bot_move);
        vt[0x80 / 8] = (void *)bot_world;
        vt[0xD8 / 8] = (void *)bot_send;
        vt[0x120 / 8] = (void *)bot_head;
        vt[0x128 / 8] = (void *)bot_body;
        add_bool(m, XB_ORES + W_DIAMOND, "Diamond", "Look for it", 1);
        add_bool(m, XB_ORES + W_DEBRIS, "AncientDebris", "Look for it", 1);
        add_bool(m, XB_ORES + W_EMERALD, "Emerald", "Look for it", 1);
        add_bool(m, XB_ORES + W_GOLD, "Gold", "Look for it", 0);
        add_bool(m, XB_ORES + W_IRON, "Iron", "Look for it", 0);
        add_bool(m, XB_ORES + W_REDSTONE, "Redstone", "Look for it", 0);
        add_bool(m, XB_ORES + W_LAPIS, "Lapis", "Look for it", 0);
        add_bool(m, XB_ORES + W_COAL, "Coal", "Look for it", 0);
        add_bool(m, XB_ORES + W_COPPER, "Copper", "Look for it", 0);
        add_bool(m, XB_ORES + W_QUARTZ, "Quartz", "Look for it", 0);
        add_bool(m, XB_ORES + W_XRAY, "XrayList", "Your Xray list", 0);
        add_bool(m, XB_EXPLORE, "Explore", "Dig on if none", 1);
        add_bool(m, XB_FIGHT, "Fight", "Hit monsters", 1);
        add_bool(m, XB_SWIM, "Swim", "Go in water", 1);
        add_bool(m, XB_TORCH, "GravelTorch", "Stops falling", 1);
        add_bool(m, XB_MENUS, "WorkInMenus", "And tabbed out", 1);
        add_bool(m, XB_BUILD, "Build", "Bridge, go up", 1);
        add_bool(m, XB_SHELTER, "Shelter", "Walls to rest", 1);
        add_bool(m, XB_FREE_LOOK, "FreeLook", "Camera is yours", 1);
        add_bool(m, XB_PREVIEW, "Preview", "Way and blocks", 1);
        add_bool(m, XB_INFO, "Info", "What it does", 1);
        add_bool(m, XB_BAG, "StopWhenFull", "Inventory full", 1);
        add_bool(m, XB_COLLECT, "Collect", "Pick up drops", 1);
        add_bool(m, XB_JUNK, "DropJunk", "Stone, dirt etc", 1);
        add_float(m, XB_KEEP, "KeepBlocks", "For building", 64.0f, 0.0f, 320.0f);
        add_float(m, XB_RANGE, "Range", "Search blocks", 24.0f, 6.0f, 48.0f);
        add_float(m, XB_LEVEL, "ExploreLevel", "Height to dig", -53.0f, -58.0f, 120.0f);
        add_float(m, XB_HEALTH, "RestBelow", "Health points", 8.0f, 0.0f, 19.0f);
    }
    if ((m = add_module(manager, BASES, 4, "BaseFinder", "Finds bases", base_name, (void *)base_tick, (void *)base_stop, (void *)base_draw))) {
        void *volatile *vt = g_table[BASES];
        vt[0x80 / 8] = (void *)base_world;
        add_bool(m, BF_GROUPS + STORAGE, "Storage", "Chests, boxes", 1);
        add_bool(m, BF_GROUPS + REDSTONE, "Redstone", "Pistons etc", 1);
        add_bool(m, BF_GROUPS + MAGIC, "Valuables", "Beacons etc", 1);
        add_bool(m, BF_GROUPS + CRAFTING, "Crafting", "Furnaces, beds", 1);
        add_bool(m, BF_GROUPS + FARM, "Building", "Planks, farms", 0);
        add_bool(m, BF_VILLAGES, "HideVillages", "They have bells", 1);
        add_bool(m, BF_LIST, "List", "Show places", 1);
        add_bool(m, BF_POPUP, "Popup", "Tell me once", 1);
        add_bool(m, BF_BOXES, "Boxes", "Mark places", 1);
        add_bool(m, BF_LINES, "Lines", "Lines to them", 0);
        add_float(m, BF_CHUNKS, "Chunks", "How far", 6.0f, 1.0f, 12.0f);
        add_float(m, BF_SCORE, "MinScore", "How sure", 25.0f, 5.0f, 150.0f);
        add_float(m, BF_SPEED, "Speed", "1000 blocks", 6.0f, 1.0f, 20.0f);
    }
}
