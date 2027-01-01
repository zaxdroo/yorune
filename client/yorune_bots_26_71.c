/*
 * BaseFinder and XrayBot.
 *
 * BaseFinder looks through the chunks around you for things players build, and groups what it finds into places.
 * XrayBot finds the blocks you picked, plans a way to them that never opens a block next to lava, walks and digs there,
 * and defends itself. It looks where it works without turning your camera.
 *
 * Built by build_bots.sh into a flat blob that patch_yorune_26_71.py places at .cgui + 0xC8000. (+ 0x40000 has signposts to here.) No imports, no relocations.
 * Setting names and tooltips stay within 15 letters: the client may free longer ones.
 */
#include <stdint.h>

#define BOTS_RVA             0x4F0000u
#define MY_RVA               BOTS_RVA
#define MY_ENTRY             "bots_entry_table"

void bots_register(void *manager);
void turn_camera(uint8_t *lp, const float *by);
int camera_angles(uint8_t *lp, float *out);
void *bots_seed(int what, const void *more);
void *bots_build(int what, const void *more);
int bots_wheel(void);
int bots_scroll(int up);

__attribute__((naked, section(".text.entry")))
void bots_entry_table(void) {
    __asm__(".p2align 3\n jmp bots_register\n"
            ".p2align 3\n jmp turn_camera\n"                   /* +0x08: also what applyTurnDelta leads to */
            ".p2align 3\n jmp camera_angles\n"                 /* +0x10 */
            ".p2align 3\n jmp bots_seed\n"                    /* +0x18: for the Seed page of the menu */
            ".p2align 3\n jmp bots_build\n"                   /* +0x20: for the Build page */
            ".p2align 3\n jmp bots_wheel\n"
            ".p2align 3\n jmp bots_scroll\n");               /* +0x28: is the emote wheel open? For the mouse. +0x30: a notch for it */
}

#include "yorune_shared_26_71.h"

#define RVA_REGISTER_EXTRAS  0x45C000u
#define RVA_IAT_GETPROC      0x339FE0u
#define OFF_CI_MINECRAFT     0x1E0u
#define OFF_MC_REGISTRY      0x130u      /* the registry the cameras live in, + 0x30 */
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
#define VT_BUILD_STOP        0x40u       /*           (): the click is over. Without it the game takes the spot of the click before */
#define VT_PLACED            0x280u      /* a block's type: (who, cell, side, spot, number) -> the Block it becomes */
#define VT_BLOCK_VARIANT     0x338u      /*           (Block): which of its pictures its states mean */
#define VT_BLOCK_SIDE        0x350u      /*           (side, Block): which side's picture is on that side */
#define VT_BLOCK_BOX         0x50u       /*           (Block, room for a box): how much room it takes up */
#define OFF_BLOCK_TAG        0xF8u       /* Block: how it is saved: {name, states, version} */
#define OFF_BLOCK_NUMBER     0x128u
#define OFF_LEVEL_BLOCKS     0x160u      /* Level: all blocks there are... */
#define OFF_BLOCKS_LIST      0x68u       /* ... as a list of Block */
#define VT_UI_PICTURE        0x100u      /* what a screen is drawn with: (result, where from, again) */
#define OFF_PLAYER_SKIN      0xAF0u      /* Player: what it looks like, held twice over */
#define OFF_PLAYER_NAME      0xC00u      /* Player: its name, a text */
#define OFF_PLAYER_CREATIVE  0x640u      /* the creative inventory: a list of items, 0x80 each */
#define OFF_HIT_KIND         0x18u       /* what the crosshair is on: {kind, side at 0x1C, cell at 0x20, spot at 0x2C} */
#define VT_DIG_STOP          0x20u       /*           (position) */
#define VT_GM_TICK           0x48u       /*           (): its dig clock goes on by one tick. The game does that only while a mouse button is held */
#define OFF_DIGGING          0xB62u      /* set while the player digs: without it, going on starts again */
#define MC_MOVE_INPUT        0x018B1887u /* MoveInputComponent: the movement keys, +0x10 as they are held */
#define MOVE_INPUT_SIZE      0x64
#define MC_EQUIPMENT         0xB06141A9u /* ActorEquipmentComponent: {what it holds, what it wears}, two boxes of things */
#define MC_EXTERNAL_DATA     0xA8A30F19u /* ExternalDataComponent, in the registry's own drawer: what the game asks about the player */
#define MC_DROP_SLOT         0x357F860u /* PlayerInventory: (slot, only clear it, all of it, container, scatter) */
#define MC_SEND_BAG          0x2091870u /* the server's copy of a player: (also which place is held) sends all of its bag */
#define MC_SAVE_ENCHANTS     0x32789F0u /* (stack, list): writes the enchantments of a stack */
#define MC_MAX_STACK         0x325FAF0u /* (stack): so many fit on one */
#define OFF_MG_SERVER_INST   0x16B8u    /* MinecraftGame: set while this computer runs the world */
#define OFF_CI_CURSOR_POS    0x5B0u
#define VT_CI_OPTIONS        0x4A8u      /* ClientInstance: the options */
#define VT_VIEW_GET          0x3B0u      /* Options: 0 your own eyes, 1 from behind, 2 from the front */
#define VT_VIEW_SET          0x3A8u
#define VT_LEVEL_TIME        0x410u      /* Level: the time of its days */
#define MC_BONES             0xA4D570u   /* (what holds a body, a shape) -> the list of its bones, right before they are drawn */
#define MC_PLACE_BONES       0x6242A20u  /* (ups, numbers, {bones, how many}, ...): everybody's bones become places here, in one go. Only your own arm goes the old way */
#define MC_SKIN_DROP         0x5C13550u  /* (ClientInstance, the skin's name): the game lets go of its picture */
#define MC_SKIN_MAKE         0x5C10440u  /* (ClientInstance, body, skin held twice over, its picture, the cape's, 0, a function or eight zeros): makes it ready to be drawn */
#define MC_SKIN_WEAR         0x5C13920u  /* (ClientInstance, player, skin held twice over): puts it on */
#define MC_LOOK_TELL         0x5C132C0u  /* (name of a look with its number, player): he is told as soon as it is ready. It takes the letters for itself */
#define MC_NAME_COPY         0x104E490u  /* (to, from): letters that belong to the game */
#define VT_CI_NUMBER         0x8A0u      /* ClientInstance: which player at this computer, 0 for the first */
#define MC_CLIENT_SKIN       0x83B213ABu /* ClientSkin: a skin made ready to be drawn. In the registry of OFF_MC_REGISTRY: +4 how many wear it, +0x50 the skin, held, +0x70 its picture */
#define CLIENT_SKIN_SIZE     0x180u
#define PACKET_SKIN          0x5D        /* PlayerSkinPacket: whose at 0x30, the skin held twice over at 0x40 */
#define MC_USER_ID           0x0B845379u /* UserEntityIdentifierComponent: +0xB8 the 16 bytes that tell players apart */
#define USER_ID_SIZE         0x250u
#define OFF_PLAYER_CAPE      0xB00u      /* Player: what else of its look is to begin anew */
#define SKIN_MADE_OF_PARTS   0x1EAu      /* put together in the Character Creator */
#define VT_BODY              0x358u      /* Player: what holds its body */
#define MC_LIGHT             0x3FEC5F0u  /* (blocks, answer, cell, least light of lamps): light of the sky, and of lamps in the upper byte */
#define VT_LEVEL_IS_CLIENT   0x9E8u      /* Level: is it only a copy of what a server has? */
#define AB_FLYING_KIND       0x174u      /* 2 = yes or no, 3 = a number */
#define AB_FLYING            0x178u
#define AB_MAY_FLY_KIND      0x180u
#define AB_MAY_FLY           0x184u
#define AB_SPEED_KIND        0x1A4u
#define AB_SPEED             0x1A8u
#define MC_USE_ITEM          0x3A9F070u  /* (GameMode, result, stack, hand): what the mouse button does. It tells the server; the function in GameMode's table (0x58) does not */
#define VT_RELEASE           0x80u       /* GameMode: lets go of it, before it is eaten */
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
#define IS_NATURAL  32u              /* part of the ground: near the place you picked it digs nothing else */
#define IS_RUBBLE   128u             /* what it builds its shelter from */
#define IS_DOOR     64u              /* walked through; a click opens it */
#define IS_PART     16u              /* not a whole block, like a slab or a fence: nothing to walk on, the feet end up at another height */

#define IS_LADDER   256u             /* climbed, up and down */
#define IS_LOW      512u             /* stairs, slabs, beds: walked on, but the feet may be half a block lower */
#define IS_TREE     1024u            /* leaves and trunks: not the ground */

typedef struct { uint8_t *block; float ticks; uint16_t flags; uint8_t kind, sign, tool; } Known;     /* ticks < 0: not asked yet */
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

/* Does the name end with one of the words in the list? */
static int ends_listed(const char *list, const char *s, uint64_t n) {
    while (*list) {
        uint64_t k = 0, i = 0;
        while (list[k] && list[k] != ' ') k++;
        while (k <= n && i < k && list[i] == s[n - k + i]) i++;
        if (i == k) return 1;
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
    "detector_rail activator_rail redstone_wire tripwire trip_wire light_block structure_void "
    /* plants: the player goes right through them, and falls through whoever thinks he can stand on them */
    "short_grass tallgrass tall_grass fern large_fern deadbush bush firefly_bush short_dry_grass tall_dry_grass leaf_litter pink_petals wildflowers cactus_flower "
    "dandelion golden_dandelion yellow_flower red_flower poppy blue_orchid allium azure_bluet red_tulip orange_tulip white_tulip pink_tulip oxeye_daisy cornflower lily_of_the_valley "
    "torchflower open_eyeblossom closed_eyeblossom double_plant sunflower lilac rose_bush peony pitcher_plant pitcher_crop torchflower_crop "
    "brown_mushroom red_mushroom crimson_fungus warped_fungus crimson_roots warped_roots nether_sprouts hanging_roots spore_blossom small_dripleaf_block "
    "cave_vines cave_vines_body_with_berries cave_vines_head_with_berries weeping_vines twisting_vines pale_hanging_moss mangrove_propagule reeds sugar_cane "
    "wheat carrots potatoes beetroot melon_stem pumpkin_stem nether_wart lever resin_clump "
    /* so low that one walks over it without a jump, or with a small one */
    "snow_layer";
/* Not as high or as wide as a whole block. */
static const char LIST_PART[] = "scaffolding azalea flowering_azalea big_dripleaf waterlily lantern soul_lantern copper_lantern chain iron_chain flower_pot cake candle sea_pickle turtle_egg "
    "sniffer_egg frog_spawn bamboo bamboo_sapling lightning_rod conduit skull bell cocoa chorus_plant chorus_flower end_rod grindstone stonecutter_block daylight_detector "
    "daylight_detector_inverted amethyst_cluster small_amethyst_bud medium_amethyst_bud large_amethyst_bud heavy_core dried_ghast enchanting_table brewing_stand hopper lectern "
    "sculk_sensor calibrated_sculk_sensor sculk_shrieker campfire soul_campfire anvil pointed_dripstone web dragon_egg";
/* The same by the end of the name. */
static const char ENDS_SOFT[] = "_sapling _carpet _button _sign _banner wall_banner";
static const char ENDS_PART[] = "_fence fence_gate _wall _pane _bars trapdoor _door _candle _head _skull _repeater _comparator _pressure_plate _lightning_rod _chain copper_lantern _anvil _shelf";

static const char LIST_WATER[] = "water flowing_water seagrass kelp bubble_column";
static const char LIST_BAD[] = "fire soul_fire cactus magma web powder_snow sweet_berry_bush campfire soul_campfire wither_rose portal end_portal end_gateway pointed_dripstone";
static const char LIST_HARD[] = "bedrock barrier border_block allow deny jigsaw structure_block end_portal_frame reinforced_deepslate command_block chain_command_block "
    "repeating_command_block chest trapped_chest ender_chest barrel furnace lit_furnace blast_furnace smoker hopper dropper dispenser bed beacon enchanting_table "
    "brewing_stand anvil lodestone respawn_anchor crafting_table jukebox lectern mob_spawner spawner trial_spawner vault sculk_shrieker sculk_sensor unknown";
static const char LIST_BLOCKS[] = "cobblestone cobbled_deepslate dirt coarse_dirt stone deepslate netherrack andesite diorite granite tuff calcite blackstone basalt "
    "end_stone stone_bricks deepslate_bricks mossy_cobblestone packed_ice hardened_clay";
static const char LIST_NATURAL[] = "stone deepslate dirt grass_block grass coarse_dirt dirt_with_roots podzol mycelium clay mud andesite diorite granite tuff calcite dripstone_block "
    "smooth_basalt basalt blackstone netherrack end_stone sandstone red_sandstone hardened_clay snow ice packed_ice blue_ice moss_block pale_moss_block soul_sand soul_soil magma "
    "crimson_nylium warped_nylium sculk amethyst_block";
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
#define MEMO        8192             /* a power of two */
#define LOG_ROOM    6000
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
    struct { uint64_t key; Known *is; uint32_t when; } memo[MEMO];             /* the planner asks for the same places again and again */
    char log[LOG_ROOM];
    int logged;
    int16_t top[128][128];           /* how high the natural ground is, around the start of a way */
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

static void blocks_changed(void);
static void forget_blocks(void) { blocks_changed(); if (g_brain) memset(g_brain->known, 0, sizeof g_brain->known); }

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
    else if (listed(LIST_WATER, s, n) || ends(s, n, "_coral") || contains(s, n, "_coral_fan", 10)) k->kind = WATER;       /* corals grow in water */
    else if (listed("lava flowing_lava", s, n)) k->kind = LAVA;
    else if ((ends(s, n, "_door") && !ends(s, n, "iron_door")) || ends(s, n, "fence_gate")) { k->kind = SOFT; k->flags |= IS_DOOR; }
    else if (listed(LIST_SOFT, s, n) || ends_listed(ENDS_SOFT, s, n)) k->kind = SOFT;
    else if (listed(LIST_BAD, s, n)) k->kind = BAD;
    else if (listed(LIST_HARD, s, n) || ends(s, n, "shulker_box")) k->kind = HARD;
    else k->kind = SOLID;
    if (listed(LIST_TORCH, s, n)) k->flags |= IS_TORCH;
    if (listed("cobblestone cobbled_deepslate", s, n)) k->flags |= IS_RUBBLE;
    if (listed(LIST_NATURAL, s, n) || ends(s, n, "_ore") || ends(s, n, "_leaves") || ends(s, n, "_terracotta") || listed(LIST_FALLING, s, n)) k->flags |= IS_NATURAL;
    if (listed(LIST_PART, s, n) || ends_listed(ENDS_PART, s, n)) k->flags |= IS_PART;
    if (listed("ladder", s, n)) { k->kind = SOFT; k->flags |= IS_LADDER; }
    if (ends(s, n, "stairs") || listed("bed", s, n) || (ends(s, n, "_slab") && !contains(s, n, "double", 6))) k->flags |= IS_LOW;
    if (ends(s, n, "_leaves") || ends(s, n, "_log") || ends(s, n, "_wood") || ends(s, n, "_stem") || ends(s, n, "_hyphae") || listed("leaves leaves2 log log2 mangrove_roots bee_nest cocoa brown_mushroom_block red_mushroom_block mushroom_stem", s, n)) k->flags |= IS_TREE;
    if (k->flags & IS_PART) {}
    else if (k->flags & IS_LOW) {}
    else if (k->kind == SOLID ? !ends(s, n, "door") && !ends(s, n, "button") && !ends(s, n, "gate") && !listed("lever", s, n) : listed("bedrock barrier reinforced_deepslate", s, n)) k->flags |= IS_PLAIN;
    if (listed(LIST_FALLING, s, n) || ends(s, n, "concrete_powder")) k->flags |= IS_FALLING;
    if (k->kind == SOFT && !(k->flags & IS_TORCH) && (g_want >> W_XRAY & 1) && on_xray_list(s, n)) { k->kind = SOLID; k->flags |= IS_PART; }      /* you want that plant */
    if (k->kind != SOLID) return;
    for (int i = 0; i < W_XRAY; i++) if ((g_want >> i & 1) && ends(s, n, g_ores[i])) k->flags |= IS_WANTED;
    if ((g_want >> W_XRAY & 1) && on_xray_list(s, n)) k->flags |= IS_WANTED;
}

static uint32_t g_memo;               /* which tick the memory is from; 0 = do not use it */
static void blocks_changed(void) { static uint32_t n; if (g_memo) g_memo = ++n ? n : ++n; }

static Known *look_now(int x, int y, int z) {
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

static Known *look(int x, int y, int z) {
    if (!g_memo || y >= 320 || y < -64) return look_now(x, y, z);
    uint64_t key = (uint64_t)((uint32_t)x & 0x3FFFFFFu) << 36 | (uint64_t)((uint32_t)z & 0x3FFFFFFu) << 10 | (uint32_t)(y + 64);
    uint32_t h = ((uint32_t)x * 31u + (uint32_t)z) * 151u + (uint32_t)y;
    h = (h ^ h >> 13) & (MEMO - 1);
    if (g_brain->memo[h].key != key || g_brain->memo[h].when != g_memo) {
        g_brain->memo[h].is = look_now(x, y, z);
        g_brain->memo[h].key = key;
        g_brain->memo[h].when = g_memo;
    }
    return g_brain->memo[h].is;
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
static int g_wish;                                                            /* 2: as if it had a good pickaxe, to find out what is missing */
static float dig_ticks(Known *k) {
    Hotbar h;
    if (g_wish == 2) return k->ticks = 12.0f;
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

/* Places where it got stuck and blocks that would not break: not that way again for a while, and twice as long each time. */
#define AVOIDED     48
static struct { Cell at; int until, times; } g_avoid[AVOIDED];
static int g_avoids, g_now;
static int g_glide, g_no_glide;                                              /* over open ground straight to this place on the way; and not before then again */
static void avoid(Cell c, int ticks) {
    int at = 0, times = 0;
    for (int i = 0; i < g_avoids; i++) {
        if (same_cell(g_avoid[i].at, c)) { at = i; times = g_avoid[i].until > g_now - 2400 ? g_avoid[i].times + 1 : 0; break; }
        if (g_avoid[i].until < g_avoid[at].until) at = i;
    }
    if (!same_cell(g_avoid[at].at, c) && g_avoids < AVOIDED) at = g_avoids++;
    g_avoid[at].at = c;
    g_avoid[at].times = times;
    g_avoid[at].until = g_now + (ticks << (times < 4 ? times : 4));
}
static int avoided(int x, int y, int z) {
    for (int i = 0; i < g_avoids; i++) if (g_avoid[i].at.x == x && g_avoid[i].at.z == z && g_avoid[i].at.y == y && g_avoid[i].until > g_now) return 1;
    return 0;
}

#define NEVER       1e9f
#define TOO_HARD    400.0f           /* ticks: obsidian without the right pick, and the like */

#define WALK        4.6f             /* ticks for one block on foot */
#define SWIM        16.0f            /* the current, the way back up, everything five times slower: only when there is no dry way */
#define UNDER       12.0f            /* more for each place with the head under water */
#define FLOODS      90.0f            /* opening a block that holds water back */
#define LAVA_EDGE   14.0f            /* walking right beside lava */
#define DIVE        6.5f             /* straight up or down in water */
#define AIM         7.0f             /* turning to a block and starting on it */

static float g_flood;                /* how much of the costs added up since it was set to 0 was only for that */
static int g_brave;                  /* it is in lava already: any block may go */
static int g_careful;                /* on the way to your place or chest: */
static Cell g_home;                  /* nothing that somebody built is broken around here */
#define HOME        24
/* what the part that builds (build_26_71.h) has to say about digging, standing and what is left over */
static int building(void);
static int plan_guards(int x, int y, int z);
static int job_digs(int x, int y, int z);
static int job_reach(Cell to, int x, int y, int z);
static int plan_needs(const char *s, uint64_t n);
static void helped(Cell c);
__attribute__((section(".data"))) static Cell g_dig_soft = {0, -999, 0};       /* a plant or the like that may be broken all the same */
/* How many ticks opening this block takes. Never next to lava; next to water only for a bot that may swim. */
static float cost_to_dig(int x, int y, int z, Known *k) {
    static const int8_t side[6][3] = {{0, 1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}};
    float ticks = dig_ticks(k), cost = 0.0f;
    if (g_careful && !(k->flags & IS_NATURAL) && whole(x - g_home.x) <= (g_careful > 1 ? 130 : HOME) && whole(z - g_home.z) <= (g_careful > 1 ? 130 : HOME)
        && !((k->flags & IS_RUBBLE) && whole(x - g_brain->start.x) <= 1 && whole(z - g_brain->start.z) <= 1)) return NEVER;      /* but for its own shelter */
    if (building() && plan_guards(x, y, z)) return NEVER;                    /* its own work */
    if (g_avoids && avoided(x, y, z) && !job_digs(x, y, z)) return NEVER;                          /* that did not work a moment ago */
    if (ticks > TOO_HARD || (g_head_wet && ticks * g_slow > 100.0f)) return NEVER;                   /* that takes longer than one breath */
    for (int i = 0; i < 6; i++) {
        Known *n = look(x + side[i][0], y + side[i][1], z + side[i][2]);
        if (n->kind == LAVA && !g_brave) return NEVER;
        if (n->kind == WATER) { if (!g_may_swim) return NEVER; if (!cost) g_flood += FLOODS; cost = FLOODS; }      /* it will flow in */
        if (i == 0 && (n->flags & IS_FALLING)) cost += g_torches ? 30.0f : 60.0f;
    }
    return cost + AIM + ticks * g_slow;
}

/* What it costs to have the body in this place. */
static float cost_to_enter(int x, int y, int z) {
    Known *k = look(x, y, z);
    if (k->kind == AIR || k->kind == SOFT) return k->flags & IS_DOOR ? 4.0f : 0.0f;
    if (k->kind == WATER) return g_may_swim ? 2.0f : NEVER;
    return k->kind == SOLID ? cost_to_dig(x, y, z, k) : NEVER;
}

/* More for a place right beside lava: one wrong step. */
static int holds(Known *k);
static float edge_cost(int x, int y, int z) {
    for (int i = 0; i < 4; i++) {
        int a = x + (i == 0) - (i == 1), b = z + (i == 2) - (i == 3);
        Known *k = look(a, y, b);
        if (k->kind == LAVA || (!holds(k) && look(a, y - 1, b)->kind == LAVA)) return LAVA_EDGE;
    }
    return 0.0f;
}

static int holds(Known *k) { return (k->kind == SOLID || k->kind == HARD) && !(k->flags & IS_PART); }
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

static float g_breath;                                                       /* ticks without air when it gets to the place that is looked at */
static float g_less_air;                                                     /* it had to turn back in the water: plan with so much less time under it, or it would try the same dive again */
static float g_dread;                                                        /* how much of a cost is only dislike: no time passes for it, so no breath either */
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

/* On a trip over land: how high the natural ground is there. Below that it is a cave, and every step in one costs a lot more. */
static int g_surface;
static void tops_forget(Brain *b) { for (int i = 0; i < 128; i++) for (int k = 0; k < 128; k++) b->top[i][k] = -999; }
static int is_ground(Known *k) { return k->kind == SOLID && (k->flags & IS_NATURAL) && !(k->flags & IS_TREE); }
static int top_from(int x, int z, int high, int low) { for (int y = high; y > low; y--) { Known *k = look(x, y, z); if (is_ground(k) || k->kind == WATER || k->kind == LAVA) return y; } return low; }
static float roof_cost(Brain *b, int x, int y, int z) {
    int i = x - b->start.x + 64, k = z - b->start.z + 64;
    if ((i | k) & ~127) return 0.0f;
    if (b->top[i][k] == -999) b->top[i][k] = (int16_t)top_from(x, z, b->start.y + 48, b->start.y - 50);
    int deep = b->top[i][k] - y;
    return deep <= 1 ? 0.0f : deep < 4 ? 14.0f : 45.0f;
}
static int is_ladder(int x, int y, int z) { return (look(x, y, z)->flags & IS_LADDER) != 0; }

static void consider(Brain *b, int from, int x, int y, int z, float cost) {
    float was = g_dread;
    if (g_surface && from >= 0 && cost < NEVER) { float more = roof_cost(b, x, y, z); cost += more; g_dread += more; }
    if (cost >= NEVER || whole(x - b->start.x) > SPAN || whole(z - b->start.z) > SPAN || y < -63 || y > 317 || (from >= 0 && g_avoids && avoided(x, y, z))) { g_dread = was; return; }
    if (from >= 0) g_breath = look(x, y + 1, z)->kind == WATER ? b->node[from].breath + (cost - g_dread - g_flood > 1.0f ? cost - g_dread - g_flood : 1.0f) : 0.0f;
    if (g_breath > 220.0f - g_less_air && b->dig_goal != 3) { g_dread = was; return; }                       /* it would not come up again */
    g_dread = was;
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
    if (g_surface) tops_forget(b);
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

static int g_goal_built;                                                      /* the place asked about gets a block under it on the way */
static int is_goal(Brain *b, int x, int y, int z) {
    if (b->dig_goal == 3) return open_cell(look(x, y + 1, z));               /* anywhere the head is in air */
    int flat = whole(x - b->goal.x) + whole(z - b->goal.z), up = b->goal.y - y;
    if (b->dig_goal == 7) {                                                  /* a chest: near enough, and nothing in between */
        float e[3] = {(float)x + 0.5f, (float)y + 1.62f, (float)z + 0.5f}, d[3] = {(float)b->goal.x + 0.5f - e[0], (float)b->goal.y + 0.5f - e[1], (float)b->goal.z + 0.5f - e[2]}, far = root(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (far > 3.6f || (!flat && up >= 0)) return 0;
        for (float t = 0.0f; t < far; t += 0.2f) {
            Cell c = {down(e[0] + d[0] * t / far), down(e[1] + d[1] * t / far), down(e[2] + d[2] * t / far)};
            Known *k = look_at_cell(c);
            if (c.x == b->goal.x && c.y == b->goal.y && c.z == b->goal.z) return 1;
            if (!open_cell(k) || k->flags & IS_DOOR) return 0;
        }
        return 1;
    }
    if (b->dig_goal == 8) return job_reach(b->goal, x, y, z) && (g_goal_built || holds(look(x, y - 1, z)) || look(x, y, z)->kind == WATER);      /* where the next block can be put from; over water it does not stay up */
    if (b->dig_goal == 5) return !flat && (up == 0 || up == 1);              /* right there */
    if (b->dig_goal == 6) return flat <= 4 && whole(up) <= 3;                /* about there */
    return b->dig_goal == 2 ? flat <= 1 && (up == 0 || (up == 1 && !flat)) : flat <= 1 && whole(up) <= 1;
}

/* The wanted block that is quickest to dig from here; -1 = none in reach. */
static int reach_any(Brain *b, int x, int y, int z, float *cost) {
    int best = -1, n = b->dig_goal == 4 ? b->goal_count : 1;
    float flood = 0.0f;
    *cost = NEVER;
    for (int i = 0; i < n; i++) {
        Cell g = b->dig_goal == 4 ? b->goals[i] : b->goal;
        if (!in_reach(x, y, z, g)) continue;
        g_flood = 0.0f;
        float dig = cost_to_dig(g.x, g.y, g.z, look_at_cell(g));
        if (dig < *cost) { *cost = dig; best = i; flood = g_flood; }
    }
    g_flood = flood;
    return best;
}

/* What has to be built to get from a to b: 0 = nothing, 1 = a floor to step on, 2 = a block under its own feet. */
static int to_build(Cell a, Cell b, Cell *where) {
    Known *floor = look(b.x, b.y - 1, b.z);
    where->x = b.x; where->y = b.y - 1; where->z = b.z;
    if ((look_at_cell(a)->flags | look_at_cell(b)->flags | floor->flags) & IS_LADDER) return 0;
    if (a.x == b.x && a.z == b.z) return b.y == a.y + 1 && look_at_cell(a)->kind != WATER && !holds(floor) ? 2 : 0;
    if (a.y != b.y || holds(floor) || look_at_cell(b)->kind == WATER) return 0;
    if (floor->kind == WATER && g_may_swim) {                                /* over water too, as long as there is something to build with */
        Known *under = look(a.x, a.y - 1, a.z);
        return g_have > 0 && !g_brain->no_build && look_at_cell(a)->kind != WATER && !(holds(under) && !(under->flags & IS_PLAIN));
    }
    return 1;
}

/* Both passes are done, or the second ran out of room: the best way there is. */
static int plan_end(Brain *b) {
    g_glide = 0;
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
        g_goal_built = me->built;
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
            if (reach_any(b, x, y, z, &dig) >= 0 && (me->breath <= 0.0f || me->breath + dig - g_flood + way_up(x, y, z, me->breath) < 265.0f - g_less_air)) put_node(b, i, ARRIVED, me->cost + dig, 0.0f);
        }
        int in_water = look(x, y, z)->kind == WATER;
        int afloat = !in_water && !built && look(x, y - 1, z)->kind == WATER;     /* over water it hangs a block lower than that: such a bank is too high */
        float roof = -1.0f;
        for (int d = 0; d < 4; d++) {
            int nx = x + side[d][0], nz = z + side[d][1];
            Known *floor = look(nx, y - 1, nz), *feet = look(nx, y, nz);
            g_flood = 0.0f;
            float level = cost_to_enter(nx, y, nz), head = cost_to_enter(nx, y + 1, nz);
            if (level + head < NEVER) {
                int over = floor->kind == WATER && feet->kind != WATER && !in_water && may_build;      /* a bridge, not a swim */
                g_dread = edge_cost(nx, y, nz) + (look(nx, y + 1, nz)->kind == WATER ? UNDER : 0.0f) + (feet->kind == WATER || floor->kind == WATER ? SWIM - 9.0f : 0.0f);
                level += g_dread - (feet->kind == WATER || floor->kind == WATER ? SWIM - 9.0f : 0.0f);
                if (may_build && !holds(floor) && !(building() && plan_guards(nx, y - 1, nz)) && (floor->kind == AIR || floor->kind == LAVA || over || (floor->kind == WATER && !g_may_swim))) {      /* put a floor there */
                    g_built = 1;
                    consider(b, i, nx, y, nz, WALK + 10.0f + level + head + (floor->kind == LAVA ? 25.0f : 0.0f));
                    g_built = 0;
                }
                if (floor->kind == SOLID && holds(look(nx, y - 2, nz))) {                           /* a step down, dug */
                    float dig = cost_to_enter(nx, y - 1, nz);
                    if (dig < NEVER) consider(b, i, nx, y - 1, nz, WALK + 2.0f + level + head + dig);
                }
                if (holds(floor)) {
                    consider(b, i, nx, y, nz, (feet->kind == WATER ? SWIM : WALK) + level + head);
                } else if (feet->kind == WATER || floor->kind == WATER) {
                    if (g_may_swim && !over) consider(b, i, nx, y, nz, SWIM + level + head);
                } else if ((feet->flags | floor->flags) & IS_LADDER) {        /* onto a ladder */
                    consider(b, i, nx, y, nz, WALK + 2.0f + level + head);
                } else if (open_cell(floor)) {
                    for (int k = 1; k <= 3; k++) {                                                  /* a drop that does not hurt */
                        Known *under = look(nx, y - k - 1, nz);
                        if (holds(under) || (under->kind == WATER && g_may_swim)) { consider(b, i, nx, y - k, nz, WALK + level + head + 2.0f * (float)k); break; }
                        if (!open_cell(under)) break;
                    }
                }
                g_dread = 0.0f;
            }
            if ((holds(feet) || (in_water && feet->kind == WATER)) && !afloat) {                    /* a step up */
                if (roof < 0.0f) roof = cost_to_enter(x, y + 2, z);
                float up = roof + cost_to_enter(nx, y + 1, nz) + cost_to_enter(nx, y + 2, nz);
                if (up < NEVER) consider(b, i, nx, y + 1, nz, WALK + 3.0f + up);
            }
        }
        if (is_ladder(x, y, z) || is_ladder(x, y - 1, z)) {                    /* up and down a ladder */
            if (roof < 0.0f) roof = cost_to_enter(x, y + 2, z);
            if (is_ladder(x, y, z) && roof < NEVER) consider(b, i, x, y + 1, z, 6.0f + roof);
            if (is_ladder(x, y - 1, z)) consider(b, i, x, y - 1, z, 7.0f);
        } else if (may_build && !in_water && !(building() && plan_guards(x, y, z))) {                                  /* up on a block under its own feet */
            if (roof < 0.0f) roof = cost_to_enter(x, y + 2, z);
            g_built = 1;
            if (roof < NEVER) consider(b, i, x, y + 1, z, 16.0f + roof);
            g_built = 0;
        }
        Known *below = look(x, y - 1, z);
        g_flood = 0.0f;
        if (below->kind == SOLID && lands(look(x, y - 2, z))) {
            float dig = cost_to_dig(x, y - 1, z, below);
            if (dig < NEVER) consider(b, i, x, y - 1, z, 3.0f + dig);
        }
        g_flood = 0.0f;
        g_dread = in_water ? UNDER : SWIM;
        if (g_may_swim && below->kind == WATER) consider(b, i, x, y - 1, z, DIVE + g_dread);
        g_dread = 0.0f;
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

/* ---- a small logbook: %LOCALAPPDATA%\\Yorune\\Logs\\xraybot.txt -------------------------------------------------------- */

static struct { int opened, last; } g_log;
static void log_line(const char *a, int x, const char *b, int y) {
    Brain *m = g_brain;
    if (!m || m->logged > LOG_ROOM - 160) return;
    int n = append_int(m->log, m->logged, LOG_ROOM, g_now / 20);
    n = append(m->log, n, LOG_ROOM, "s ");
    n = append(m->log, n, LOG_ROOM, a);
    n = append_int(m->log, n, LOG_ROOM, x);
    n = append(m->log, n, LOG_ROOM, b);
    if (*b) n = append_int(m->log, n, LOG_ROOM, y);
    m->logged = append(m->log, n, LOG_ROOM, "\r\n");
}

/* Writes a file under %LOCALAPPDATA% (more: at its end), or reads one. Gives how many bytes. */
static int file_work(const char *name, char *text, int size, int writing, int more) {
    typedef void *(*module_fn)(const uint16_t *);
    typedef void *(*proc_fn)(void *, const char *);
    typedef uint32_t (*env_fn)(const uint16_t *, uint16_t *, uint32_t);
    typedef void *(*open_fn)(const uint16_t *, uint32_t, uint32_t, void *, uint32_t, uint32_t, void *);
    typedef int32_t (*work_fn)(void *, void *, uint32_t, uint32_t *, void *);
    typedef int32_t (*close_fn)(void *);
    static const uint16_t kernel[] = {'k', 'e', 'r', 'n', 'e', 'l', '3', '2', '.', 'd', 'l', 'l', 0}, where[] = {'L', 'O', 'C', 'A', 'L', 'A', 'P', 'P', 'D', 'A', 'T', 'A', 0};
#if defined OWN_BASES && !defined REAL_FILES
    (void)kernel; (void)where; (void)name; (void)text; (void)size; (void)writing; (void)more;
#ifdef TEST_FILE
    return TEST_FILE(name, text, size, writing);
#endif
    return 0;                                                                 /* a test */
#else
    uint8_t *base = dll_base();
    void *lib = (*(module_fn *)(base + RVA_IAT_GETMODULE))(kernel);
    proc_fn proc = *(proc_fn *)(base + RVA_IAT_GETPROC);
    env_fn env = lib && proc ? (env_fn)proc(lib, "GetEnvironmentVariableW") : 0;
    open_fn open = env ? (open_fn)proc(lib, "CreateFileW") : 0;
    work_fn work = env ? (work_fn)proc(lib, writing ? "WriteFile" : "ReadFile") : 0;
    close_fn shut = env ? (close_fn)proc(lib, "CloseHandle") : 0;
    uint16_t path[320];
    uint32_t n = open && work && shut ? env(where, path, 260) : 0, did = 0;
    if (!n || n >= 260) return 0;
    for (const char *s = name; *s && n < 318; s++) path[n++] = (uint8_t)*s;
    path[n] = 0;
    void *h = open(path, !writing ? 0x80000000u : more ? 4u : 0x40000000u, writing ? 1 : 7, 0, !writing ? 3 : more ? 4 : 2, 0x80, 0);
    if (h == (void *)(intptr_t)-1) return 0;
    work(h, text, (uint32_t)size, &did, 0);
    shut(h);
    return (int)did;
#endif
}
static int file_put(const char *name, char *text, int size, int more) { return file_work(name, text, size, 1, more); }
static int file_get(const char *name, char *text, int size) { return file_work(name, text, size, 0, 0); }

static void log_write(int now) {
    Brain *m = g_brain;
    if (!m || !m->logged || (!now && g_now - g_log.last < 40)) return;
    g_log.last = g_now;
    file_put("\\Yorune\\Logs\\xraybot.txt", m->log, m->logged, g_log.opened);      /* the first time in a game from the start, then always at the end */
    g_log.opened = 1;
    m->logged = 0;
}

/* ---- looking somewhere without turning the camera --------------------------------------------------------------- */

static struct { float pitch, yaw, to_pitch, to_yaw; int ticks; } g_look;
static float g_told[2];                                                      /* the view the server has heard of: the one at the end of the tick before */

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

#include "cameraturn_26_71.h"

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
#define XB_EAT        0x88u

enum { SEARCH, PLAN, GO, DIG, COLLECT, WAIT };
#define FINDS       96
#define SHUNNED     160

typedef struct { Cell at; int until, times; } Shunned;
__attribute__((section(".data"))) static struct {
    int state, now, step, tries, stuck, mined, manual, wait, rest;
    float near, cheapest;                                                    /* cheapest: the shortest way to this target so far */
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
    int hurt_at, eaten, blows, thinks, began_log;
    int air_tries, gasps;                                                    /* gasps: how often it turned back for air since the last ore */
    int to_air;                                                              /* 1 = planning the way to air, 2 = on it, 3 = straight up */
    float level;                                                             /* the height to keep in water */
    int shuns, begin, gasp, dives, way, under;                                                   /* way: 0..3, where to explore; under: ticks without air */
    const char *status;
    char detail[64], name[40];
} g_bot = {.way = -1};

#define DROPS       48
typedef struct { uint8_t *actor; uint32_t id; int until, wait, tries; float last[3]; int kind; } Drop;             /* wait: not before then again */
#define SPOTS       8
static struct {
    Drop it[DROPS]; int n, at;
    struct { Cell at; int until; } spot[SPOTS]; int next;                    /* where wanted blocks broke a moment ago */
    struct { uint32_t id; int until; } gave[16]; int gaves;                  /* those it gave up on */
    uint8_t *old[64]; int olds, primed;                                      /* what lay around before: not from them */
} g_drops;      /* what fell out of the blocks it was after */
static void drops_forget(void) {
    g_drops.n = g_drops.olds = g_drops.primed = 0;
    g_drops.at = -1;
    for (int i = 0; i < SPOTS; i++) g_drops.spot[i].until = 0;
}
static struct { Cell at; int tries, wait, told, since; } g_torch, g_put;
static struct { Cell at, broke; int on, ticks, again, wanted, kind, loose; float share, mine; } g_dig;      /* broke, again: a block that keeps coming back; mine: how far it must be by its own reckoning, 1 = through */
static struct { int on, last, side, since, told; Cell at, to; int bad[4]; } g_lava;       /* last: when it was in there; side: which way out, + 1; bad: not that way before then */
static int g_push;                                                           /* the server does not finish blocks by itself: the game's dig clock has to run here too */
static struct { Cell find[FINDS], middle; int finds, r, dx, dy, dz, first, on, whole, done_at; } g_scan;      /* whole: 1 = it found some and stopped there, 2 = it looked through everything */
static void scan_reset(void) { g_scan.on = g_scan.whole = 0; }
static struct { float x, z; int on, jump, dive, run; } g_walk;                /* run: the way ahead is free and straight */

static struct { int wait, busy, rest, shot, after, hunt, fails, struck, duds, let_be; uint8_t *no_use; Cell prey; } g_mob;     /* hunt: 1 = planning the way to it, 2 = on it; struck: when it hit something last */

/* Everyone who may hurt it: where they are, how fast they come, and when they will be here. */
#define TRACKS      16
#define SAFE        9999
typedef struct { uint8_t *who; uint32_t id; int type, seen, eta, known; float at[3], box[6], far, closing; } Track;      /* eta: ticks until it can hurt; known: for how many ticks */
static struct { Track it[TRACKS]; int n, first, next, alarm, gold; float hp, blow; } g_watch;             /* first: the one that is here first, next: when; alarm: hurt by someone a moment ago; blow: what one hit costs */
static struct { int on, since, wait, shut, gain_at, told, tries; float best; } g_cover;             /* shut: nobody gets in */
static struct { int on, slot, count, ticks, wait, fails, gold; } g_eat;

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
static struct { int until, since, down; } g_sneak;                            /* while it sneaks, a click on a shelf or a chest puts a block there instead of using it */
static float hunger(uint8_t *lp);
static void let_go(uint8_t *keys);
static void gate_close(void);
static int your_keys(void);
static void bot_move(void *self, uint8_t *keys);

#define AGREES      24
static struct { Cell at; int since, until, times; } g_broken[AGREES];         /* times: how often lately */
static int g_refused, g_pause;                                               /* different blocks refused in a row; and then it stops for a while */
static int g_brokens, g_slowest;                                             /* the longest it has taken lately */
static void eat_stop(uint8_t *lp, uint8_t *gm, int wait);
static void owe_nothing(void);
static void log_write(int now); static void trip_reset(void);
static void bot_stop(void *self) {
    (void)self;
    log_write(1);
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
    if (g_eat.on && lp) eat_stop(lp, PTR(lp, OFF_GAME_MODE), 0);
    g_eat.on = g_eat.wait = g_eat.fails = g_cover.on = g_cover.wait = g_cover.shut = g_cover.told = g_watch.n = g_watch.alarm = 0;
    g_watch.next = SAFE;
    g_watch.hp = -1.0f;
    g_bot.state = SEARCH;
    g_bot.finds = g_bot.shuns = g_bot.done = g_bot.mined = g_bot.manual = g_bot.under = g_bot.has_target = g_bot.rest = g_bot.begin = g_bot.gasp = g_bot.gasps = g_bot.dives = g_bot.at_home = g_bot.went_back = 0;
    g_bot.idle = g_bot.retried = g_bot.to_air = 0;
    owe_nothing();
    g_bot.owed = g_bot.rescued = g_bot.nothing = g_bot.lost = g_bot.close = g_bot.exact = g_bot.note = g_bot.built = g_bot.taken = 0;
    g_less_air = 0.0f;
    g_bot.throwing = g_bot.thrown = g_bot.throw_wait = g_bot.legs = 0;
    for (int i = 0; i < 8; i++) g_bot.failed[i] = 0;
    g_been_reset();
    g_bot.began = g_bot.now;
    g_avoids = g_slowest = g_refused = g_pause = g_glide = g_no_glide = 0;
    for (int i = 0; i < AGREES; i++) g_broken[i].until = g_broken[i].times = 0;
    scan_reset();
    g_bot.going = g_bot.got = g_bot.vein = g_bot.vein_of = g_bot.settle = g_bot.quiet = g_bot.away = g_bot.paused_told = 0;
    g_bot.clock = 0;
    g_bot.bag = -1;
    drops_forget();
    g_torch.told = g_torch.tries = 0;
    g_bot.way = -1;
    g_bot.status = "Starting";
    g_bot.began_log = 0;
    trip_reset();
    g_bot.detail[0] = 0;
    if (g_brain) g_brain->steps = 0;
    forget_blocks();
}

static struct { Cell at; int until; } g_gap;
static void drops_from(Cell c, int kind);
static int kind_of_block(Known *k) {
    uint64_t n;
    const char *s = block_name(k->block, &n);
    for (int i = 0; s && i < W_XRAY; i++) if (ends(s, n, g_ores[i])) return i;
    return -1;
}
/* Blocks it has broken that still stand there: they go when the server has agreed, which takes some ticks. With a pickaxe that
   breaks at once the bot used to break them again and again meanwhile, and then thought the server had refused. */
static int still_there(Cell c) {
    for (int i = 0; i < AGREES; i++) if (g_broken[i].until > g_bot.now && same_cell(g_broken[i].at, c)) return 1;
    return 0;
}
static void broken(Cell c) {
    int i = 0;
    while (i < AGREES && !(same_cell(g_broken[i].at, c) && g_broken[i].times)) i++;
    if (i == AGREES) { i = g_brokens++ % AGREES; g_broken[i].times = 0; }
    else if (g_bot.now - g_broken[i].since > 600) g_broken[i].times = 0;
    g_broken[i].times++;
    g_broken[i].at = c;
    g_broken[i].since = g_bot.now;
    g_broken[i].until = g_bot.now + (g_slowest > 10 ? g_slowest * 2 : 20);
}
static int times_broken(Cell c) {
    for (int i = 0; i < AGREES; i++) if (g_broken[i].times && same_cell(g_broken[i].at, c) && g_bot.now - g_broken[i].since <= 600) return g_broken[i].times;
    return 0;
}
static void broken_forget(Cell c) { for (int i = 0; i < AGREES; i++) if (same_cell(g_broken[i].at, c)) g_broken[i].times = 0; }
static void through(Cell c, int agreed);
static void broken_tick(void) {                                              /* how long does the server take? */
    if (g_dig.on && g_dig.ticks && look_at_cell(g_dig.at)->kind != SOLID && look_at_cell(g_dig.at)->kind != HARD) {      /* the server has broken it */
        int ticks = g_dig.ticks;
        dig_stop(PTR(g_lp, OFF_GAME_MODE));                                    /* the game has to be told that nobody digs there any more */
        if (g_dig.wanted) log_line("an ore is through, ticks ", ticks, " kind ", g_dig.kind);
        through(g_dig.at, 1);
    }
    if (g_bot.now % 200 == 0 && g_slowest) g_slowest--;
    for (int i = 0; i < AGREES; i++) {
        if (!g_broken[i].until || look_at_cell(g_broken[i].at)->kind == SOLID) continue;
        int took = g_bot.now - g_broken[i].since;
        g_refused = 0;                                                        /* it does work here */
        if (took > g_slowest && took < 60) { g_slowest = took; log_line("the server takes ticks to break a block: ", took, "", 0); }
        g_broken[i].until = 0;
    }
}

static void refused(void) {
    if (++g_refused < 4) return;
    g_pause = g_bot.now + 600; g_refused = 2;
    popup("XrayBot", "Nothing breaks here: is this place protected?");
}

/* The block it was digging is through. agreed: it is gone already, else it goes when the server has agreed. */
static void through(Cell c, int agreed) {
    g_dig.on = g_dig.ticks = 0;
    g_dig.mine = 0.0f;
    g_bot.dives = 0;                                                          /* it gets somewhere */
    if (g_dig.loose || (look(c.x, c.y + 1, c.z)->flags & IS_FALLING)) g_bot.settle = 14;         /* that comes down now, or is falling already */
    broken(c);
    if (agreed) for (int i = 0; i < AGREES; i++) if (same_cell(g_broken[i].at, c)) g_broken[i].until = 0;
    if (agreed) g_refused = 0;
    g_dig.again = times_broken(c);
    g_dig.broke = c;
    g_gap.at = c;                                                             /* is there water or lava behind it? */
    g_gap.until = g_bot.now + 30;
    if (g_dig.wanted && g_dig.again == 1) { drops_from(c, g_dig.kind); if (!same_cell(c, g_bot.target)) g_bot.mined++; }
}

/* While it builds: in a world of one's own: several blocks in one tick, without waiting for the server to hear where it looks, unless that matters. In Creative it also
 * reaches further. If the server should not go along with that (`misses`), it is as careful as elsewhere. */
static struct { int on, far, misses; } g_quick;
static void quick_missed(void) {
    if (!g_quick.on || ++g_quick.misses <= 12) return;
    g_quick.on = g_quick.far = 0;
    log_line("build: the server does not keep up, slower from now on ", 0, "", 0);
}
/* Digs one block, a tick at a time. 1 = busy, 0 = it is open, -1 = this does not work. */
static int dig(uint8_t *lp, uint8_t *gm, Cell c) {
    Known *k = look_at_cell(c);
    if (k->kind != SOLID && !(same_cell(g_dig_soft, c) && k->kind == SOFT)) { if (g_dig.on) dig_stop(gm); return k->kind == AIR || k->kind == SOFT || k->kind == WATER ? 0 : -1; }
    if (still_there(c)) return 1;                                            /* broken already: wait for it */
    float *state = (float *)PTR(lp, OFF_STATE);
    float x = (float)c.x + 0.5f, y = (float)c.y + 0.5f, z = (float)c.z + 0.5f, ex = state[0] - x, ey = state[1] - y, ez = state[2] - z;
    if (ex * ex + ey * ey + ez * ez > (building() && g_quick.far ? 31.0f : 27.0f) || cost_to_dig(c.x, c.y, c.z, k) >= NEVER) { dig_stop(gm); return -1; }
    float off = face(lp, x, y, z);
    if (g_dig.on && !same_cell(g_dig.at, c)) dig_stop(gm);
    Hotbar h;
    if (hotbar(lp, &h) && I32(h.supplies, 0x10) != k->tool) { dig_stop(gm); select_slot(&h, k->tool); }
    if (off > 25.0f) return 1;
    if (times_broken(c) > (k->flags & IS_FALLING ? 40 : g_refused ? 1 : 3)) {
        dig_stop(gm); broken_forget(c);
        refused();
        log_line("a block does not go away, wanted ", (k->flags & IS_WANTED) != 0, "", 0); return -1; }                  /* the server says no */

    uint8_t side = size_of(ey) > size_of(ex) && size_of(ey) > size_of(ez) ? ey > 0.0f : size_of(ez) > size_of(ex) ? (ez > 0.0f ? 3 : 2) : ex > 0.0f ? 5 : 4;
    uint8_t finished = 0;
    typedef uint8_t (*start_fn)(void *, const Cell *, uint8_t, uint8_t *);
    typedef uint8_t (*go_fn)(void *, const Cell *, uint8_t, const float *, uint8_t *);
    typedef void (*swing_fn)(void *, uint8_t, int);
    /* Without this mark, going on would start again. It is only set for the call: when no mouse button is held and the
       mark is there, the game itself stops the digging every tick. */
    /* While no mouse button is held the game's own dig clock stands still, so it sees no progress, ever. The server reckons
       for itself and breaks the block when its time is up. So the bot reckons too, and waits that long and a little more. */
    if (!g_dig.on || !same_cell(g_dig.at, c)) { g_dig.ticks = 0; g_dig.mine = 0.0f; g_dig.wanted = k->flags & IS_WANTED; g_dig.kind = kind_of_block(k); g_dig.loose = look(c.x, c.y + 1, c.z)->flags & IS_FALLING; }
    float need = k->ticks * slow_here(), late = 14.0f + 1.5f * (float)g_slowest;
    if (need < 1.0f) need = 1.0f;
    U8(lp, OFF_DIGGING) = 1;
    if (!g_dig.on) {
        g_dig.at = c;
        if ((*(start_fn *)(*(uint8_t **)gm + ROOMY(VT_DIG_START)))(gm, &g_dig.at, side, &finished)) g_dig.on = 1;
    } else {
        typedef void (*tick_fn)(void *);
        if (g_push && !left_down()) (*(tick_fn *)(*(uint8_t **)gm + ROOMY(VT_GM_TICK)))(gm);
        if (!(*(go_fn *)(*(uint8_t **)gm + ROOMY(VT_DIG_GO)))(gm, &g_dig.at, side, state, &finished)) g_dig.on = 0;
    }
    U8(lp, OFF_DIGGING) = 0;
    blocks_changed();
    if (g_dig.ticks % 5 == 0) (*(swing_fn **)lp)[VT_SWING / 8](lp, 4, 0);
    g_dig.mine += 1.0f / need;
    g_dig.share = F32(gm, 0x24);
    if (!(g_dig.share > g_dig.mine)) g_dig.share = g_dig.mine;
    g_dig.share = between(g_dig.share, 0.0f, 1.0f);
    if (finished) { through(c, 0); return 1; }
    g_dig.ticks++;
    if (g_dig.mine < 1.0f || (g_dig.mine - 1.0f) * need < late) return 1;     /* not its time yet, or the server is still at it */
    if (!g_push) {                                                           /* it does not break by itself here: once more, with the clock running */
        log_line("waited long enough for a block, ticks ", g_dig.ticks, ": digs with the clock now, needs ", (int)need);
        g_push = 1;
        dig_stop(gm);
        g_dig.mine = 0.0f; g_dig.ticks = 0;
        return 1;
    }
    log_line("a block does not break, ticks ", g_dig.ticks, " needs ", (int)need);
    refused();
    dig_stop(gm);
    g_dig.mine = 0.0f; g_dig.ticks = 0;
    return -1;
}

/* Are you steering? Asked of the keyboard, because the bot writes to the game's movement keys itself. */
static int your_keys(void) {
    if (!keys_usable()) return 0;
    const uint8_t *down_now = dll_base() + RVA_KEYS_DOWN;
    return down_now['W'] || down_now['A'] || down_now['S'] || down_now['D'];
}

static void stand(void) { g_walk.on = 1; g_walk.x = g_walk.z = 0.0f; g_walk.jump = g_walk.run = 0; }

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

/* One click with what is in the hand. The game takes the spot from what the crosshair is on, and which way things face from the way you look:
 * both are lent to it for the call. spot: in the clicked block, 0 .. 1 (0 = the middle of that side); view: {pitch, yaw}, or 0. */
static void click_on(uint8_t *lp, uint8_t *gm, const int32_t *at, uint8_t side, const float *spot, const float *view) {
    typedef uint64_t (*build_fn)(void *, const int32_t *, uint8_t, uint32_t, uint8_t);
    typedef void (*stop_fn)(void *);
    static const int8_t way[6][3] = {{0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
    uint8_t *level = PTR(lp, OFF_LEVEL), *hit = readable(level, 0x1F0) ? PTR(level, OFF_LEVEL_HIT) : 0, was[0x20];
    float *turn = (float *)PTR(lp, OFF_ROTATION), before[2];
    int32_t on[3] = {at[0], at[1], at[2]};
    int lent = readable(hit, 0x40), turned_ = view && readable(turn, 8);
    if (lent) {
        for (int i = 0; i < 0x20; i++) was[i] = hit[OFF_HIT_KIND + i];
        I32(hit, OFF_HIT_KIND) = 0;
        U8(hit, 0x1C) = side;
        for (int i = 0; i < 3; i++) {
            I32(hit, 0x20 + 4 * i) = on[i];
            F32(hit, 0x2C + 4 * i) = (float)on[i] + (spot ? spot[i] : 0.5f + 0.5f * (float)way[side < 6 ? side : 1][i]);
        }
    }
    if (turned_) { before[0] = turn[0]; before[1] = turn[1]; turn[0] = view[0]; turn[1] = view[1]; }
    stop_fn stop = *(stop_fn *)(*(uint8_t **)gm + ROOMY(VT_BUILD_STOP));
    stop(gm);
    (*(build_fn *)(*(uint8_t **)gm + ROOMY(VT_BUILD)))(gm, on, side, 0, 0);
    stop(gm);
    if (turned_) { turn[0] = before[0]; turn[1] = before[1]; }
    if (lent) for (int i = 0; i < 0x20; i++) hit[OFF_HIT_KIND + i] = was[i];
    (*(void (***)(void *, uint8_t, int))lp)[VT_SWING / 8](lp, 4, 0);
    blocks_changed();
}

/* Sand and gravel that would come down when the way from a to n is opened: a torch under it breaks every block that falls.
   1 = busy with that, 0 = nothing to do (any more). */
static int stop_falling(uint8_t *lp, uint8_t *gm, const float *box, Cell a, Cell n) {
    int low = n.y > a.y ? n.y : a.y;                                         /* the lower one of the two blocks in front */
    if (!g_torches || (a.x == n.x && a.z == n.z)) return 0;
    Cell foot = {n.x, low, n.z};
    Known *spot = look_at_cell(foot), *floor = look(n.x, low - 1, n.z);
    int loose = (look(n.x, low + 1, n.z)->flags | look(n.x, low + 2, n.z)->flags) & IS_FALLING;
    if (loose) g_torch.since = same_cell(g_torch.at, foot) || !g_torch.tries ? g_bot.now : g_torch.since;
    else if (same_cell(g_torch.at, foot) && !g_torch.tries && g_bot.now - g_torch.since < 8) loose = 1;      /* it is on its way down, and not a block for the moment */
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
    int32_t on[3] = {n.x, low - 1, n.z};
    if (I32(h.supplies, 0x10) != slot) select_slot(&h, slot);
    click_on(lp, gm, on, 1, 0, 0);
    g_torch.tries++;
    g_torch.wait = 3;
    return 1;
}


/* Ordinary blocks on the hotbar: where, and how many in all. */
static int is_creative(uint8_t *lp);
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
        if (building() && (plan_needs(s, n) || !listed(LIST_BLOCKS, s, n))) continue;
        int have = U8(stack, 0x22);
        *count += have;
        if (have > most) { most = have; best = i; }
    }
    if (best >= 0 && building() && is_creative(lp)) *count = 999;            /* they are never used up there */
    return best;
}

/* Puts a block into a place, against one next to it. 1 = busy with it, 0 = it is there, -1 = it does not work. */
static int put_block(uint8_t *lp, uint8_t *gm, Cell into, Cell on) {
    if (holds(look_at_cell(into))) return 0;
    if (building() && look_at_cell(into)->kind == WATER && plan_guards(into.x, into.y, into.z)) return -1;      /* that water belongs to the build */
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
    int32_t at[3] = {on.x, on.y, on.z};
    click_on(lp, gm, at, side, 0, 0);
    helped(into);
    if (building()) broken_forget(into);                                     /* a pillar in the same place again: nobody has put that back */
    if (!g_put.tries) g_bot.built++;
    g_put.tries++;
    g_put.wait = 3;
    return 1;
}

/* It has just opened a block, and water or lava stands behind it: a block into that, before all of it runs in. 1 = busy with it. */
static int close_gap(uint8_t *lp, uint8_t *gm, Brain *b) {
    static const int8_t side[6][3] = {{0, 1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}};
    if (g_gap.until <= g_bot.now || !g_have || !U8(g_self, XB_BUILD) || look(g_bot.me.x, g_bot.me.y + 1, g_bot.me.z)->kind == WATER) return 0;
    for (int i = 0; i < 5; i++) {
        Cell w = {g_gap.at.x + side[i][0], g_gap.at.y + side[i][1], g_gap.at.z + side[i][2]};
        int kind = look_at_cell(w)->kind, wanted = 0;
        if ((kind != WATER && kind != LAVA) || avoided(w.x, w.y, w.z)) continue;
        for (int k = g_bot.step; kind == WATER && k < b->steps && k < g_bot.step + 4; k++) wanted |= same_cell(w, b->path[k]);
        if (wanted || (w.x == g_bot.me.x && w.z == g_bot.me.z && w.y >= g_bot.me.y && w.y <= g_bot.me.y + 1)) continue;      /* it goes through there, or stands in it */
        for (int k = 0; k < 6; k++) {
            Cell on = {w.x - side[k][0], w.y - side[k][1], w.z - side[k][2]};
            Known *o = look_at_cell(on);
            if (!holds(o) || !(o->flags & IS_PLAIN)) continue;
            if (g_dig.on) dig_stop(gm);
            stand();
            g_bot.status = kind == LAVA ? "Closing off lava" : "Closing off water";
            int r = put_block(lp, gm, w, on);
            if (r > 0) return 1;
            if (r < 0) avoid(w, 200);
            break;
        }
    }
    return 0;
}

/* Out of lava: to the nearest place where it can stand. */
static int nearest_shore(Cell *to) {
    int least = 1 << 30;
    Cell me = g_bot.me;
    for (int x = -6; x <= 6; x++) for (int z = -6; z <= 6; z++) for (int y = 3; y >= -1; y--) {
        Cell c = {me.x + x, me.y + y, me.z + z};
        int far = 2 * (x * x + z * z) + (y > 0 ? 3 * y * y : 0);
        if (far >= least || !holds(look(c.x, c.y - 1, c.z)) || look(c.x, c.y, c.z)->kind > WATER || look(c.x, c.y + 1, c.z)->kind > WATER) continue;
        int free_ = 1, most = whole(x) > whole(z) ? whole(x) : whole(z);
        for (int k = 1; k < most && free_; k++) {                            /* no wall in between */
            int a = me.x + x * k / most, d = me.z + z * k / most, top = me.y + (y > 0 ? y : 0);
            free_ = !holds(look(a, top, d)) && !holds(look(a, top + 1, d));
        }
        if (!free_) continue;
        least = far;
        *to = c;
    }
    return least < 1 << 30;
}

/* Lava at any part of the body, not only at its middle: that burns just the same. */
static int touches_lava(const float *box, Cell *at) {
    for (int y = down(box[1] + 0.05f); y <= down(box[4] - 0.1f); y++) for (int x = down(box[0] + 0.02f); x <= down(box[3] - 0.02f); x++) for (int z = down(box[2] + 0.02f); z <= down(box[5] - 0.02f); z++)
        if (look(x, y, z)->kind == LAVA) { at->x = x; at->y = y; at->z = z; return 1; }
    return 0;
}

/* Something solid beside a place that a block can be put against. Not what is under its own feet only: anything. */
static int support(Cell c, Cell *on) {
    static const int8_t side[6][3] = {{0, -1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}};
    for (int i = 0; i < 6; i++) {
        Cell a = {c.x + side[i][0], c.y + side[i][1], c.z + side[i][2]};
        Known *k = look_at_cell(a);
        if (holds(k) && k->flags & IS_PLAIN) { *on = a; return 1; }
    }
    return 0;
}

/* Out of lava on one of its four sides: how many ticks that takes. A wall is a step to climb; what is above it has to go; where there is
   no wall it builds one. In `todo` the next block for that: 1 = dig it, 2 = put it there against `on`, 0 = nothing, up and out.
   Wading takes more than a second for each block, but pushing against an edge lifts it out quickly. */
static float side_cost(const float *box, int i, int away, int *todo, Cell *what, Cell *on) {
    Cell me = g_bot.me;
    int dx = (i == 0) - (i == 1), dz = (i == 2) - (i == 3), top;
    float cost = 25.0f * (float)(away - 1);
    for (int n = 1; n < away; n++) if (holds(look(me.x + n * dx, me.y, me.z + n * dz)) || holds(look(me.x + n * dx, me.y + 1, me.z + n * dz))) return NEVER;
    dx *= away; dz *= away;
    Known *k = look(me.x + dx, me.y, me.z + dz);
    *todo = 0;
    float gap = dx > 0 ? (float)me.x + 1.0f - box[3] : dx < 0 ? box[0] - (float)me.x : dz > 0 ? (float)me.z + 1.0f - box[5] : box[2] - (float)me.z;
    cost += between(gap, 0.0f, 1.0f) * 25.0f;
    if (k->kind <= SOFT && holds(look(me.x + dx, me.y - 1, me.z + dz)) && look(me.x + dx, me.y + 1, me.z + dz)->kind <= SOFT) return cost + 14.0f;      /* dry ground right there */
    for (top = me.y; top < me.y + 4 && (look(me.x + dx, top + 1, me.z + dz)->kind == LAVA || look(me.x, top + 1, me.z)->kind == LAVA); top++) {}        /* the step has to end above the lava */
    if (top >= me.y + 4) top = me.y;
    cost += 22.0f * (float)(top - me.y);
    Cell step = {me.x + dx, top, me.z + dz};
    if (!holds(look_at_cell(step))) {
        int from = top;
        if (!g_have || k->kind == BAD || away > 1) return NEVER;
        for (; from >= me.y - 5; from--) {                                   /* from the ground up, if there is nothing to put it against */
            Cell c = {step.x, from, step.z};
            if (holds(look_at_cell(c))) return NEVER;
            if (avoided(c.x, c.y, c.z)) return NEVER;
            if (support(c, on)) { *todo = 2; *what = c; break; }
        }
        if (!*todo) return NEVER;
        cost += 6.0f * (float)(top - from + 1) + (gap < 0.0f ? 8.0f - gap * 25.0f : 0.0f);
        if (what->y == me.y - 5) return NEVER;
    }
    Cell over[5] = {{step.x, top + 1, step.z}, {step.x, top + 2, step.z}, {me.x + dx - (i == 0) + (i == 1), top + 2, me.z + dz - (i == 2) + (i == 3)}, {step.x, top + 3, step.z}, {me.x + dx - (i == 0) + (i == 1), top + 3, me.z + dz - (i == 2) + (i == 3)}};
    for (int n = 0; n < 5; n++) {                                            /* room for the body on top of it, and for its head on the way up */
        Known *o = look_at_cell(over[n]);
        if (n > 2 && o->kind != SOLID) continue;                              /* the edge only lifts it with more than half a block of air over its head */
        if (o->kind == HARD || o->kind == BAD) return NEVER;
        if (o->kind != SOLID) continue;
        float ticks = dig_ticks(o) * slow_here() + 3.0f;
        if (n > 2 && ticks > 30.0f) continue;
        if (ticks > 200.0f || avoided(over[n].x, over[n].y, over[n].z)) return NEVER;
        cost += ticks;
        if (*todo != 1) { *todo = 1; *what = over[n]; }                       /* first the way free, then the step: lava runs in slowly */
    }
    return cost;
}

/* It is in lava, or lava touches it: out, the quickest way there is. */
static void leave_lava(uint8_t *lp, uint8_t *gm, Brain *b, const float *box, Cell hot) {
    int feet_only = hot.y < g_bot.me.y;
    if (feet_only) g_bot.me.y = hot.y;                                        /* nearly out: its feet still hang in there */
    Cell me = g_bot.me, shore, what = me, on = me;
    if (g_bot.now - g_lava.last > 40) {
        log_line("in lava, health ", (int)health(lp), " blocks ", g_have);
        g_lava.since = g_bot.now; g_lava.side = 0;
        for (int i = 0; i < 4; i++) g_lava.bad[i] = 0;
    }
    g_lava.last = g_bot.now;
    g_lava.on = 1;
    if (g_eat.on) eat_stop(lp, gm, 20);
    g_mob.hunt = 0;
    if (g_cover.on) g_cover.on = g_cover.shut = 0;
    if (b->steps && g_bot.step + 1 < b->steps) avoid(b->path[g_bot.step + 1], 1200);
    b->steps = 0;                                                             /* that way was no good */
    stand();
    g_bot.status = "Getting out of lava";
    g_brave = 1;
    int wet = look_at_cell(me)->kind == LAVA, high = look(me.x, me.y + 1, me.z)->kind == LAVA;
    if (!wet && !high) {                                                      /* only its side: to the middle of its place, that is free */
        if (g_dig.on) dig_stop(gm);
        walk_to(box, me);
        g_walk.x = (float)me.x + 0.5f > (box[0] + box[3]) * 0.5f ? 1.0f : -1.0f; g_walk.z = (float)me.z + 0.5f > (box[2] + box[5]) * 0.5f ? 1.0f : -1.0f;
        if (hot.x == me.x) g_walk.x = 0.0f;
        if (hot.z == me.z) g_walk.z = 0.0f;
        if (g_walk.x != 0.0f && g_walk.z != 0.0f) { g_walk.x *= 0.7f; g_walk.z *= 0.7f; }
        g_lava.to = me;
        if (feet_only) { walk_to(box, me); g_walk.jump = 1; }
        g_brave = 0;
        return;
    }
    if (g_have) {                                                            /* a narrow place where it runs in at three spots or fewer: close them, and the rest dries up */
        int spots = 0;
        Cell into = me, by = me;
        for (int n = 8; n >= 0; n--) {
            Cell c = {me.x + (n < 8) * ((n / 2 == 0) - (n / 2 == 1)), me.y + (n == 8 ? 2 : n & 1), me.z + (n < 8) * ((n / 2 == 2) - (n / 2 == 3))};
            if (look_at_cell(c)->kind != LAVA) continue;
            spots++;
            if (box[0] < (float)c.x + 1.0f && box[3] > (float)c.x && box[2] < (float)c.z + 1.0f && box[5] > (float)c.z && box[1] < (float)c.y + 1.0f && box[4] > (float)c.y) continue;
            if (avoided(c.x, c.y, c.z) || !support(c, &on)) continue;
            into = c; by = on;
        }
        if (spots < 4 && !same_cell(into, me)) {
            if (g_dig.on) dig_stop(gm);
            g_brave = 0;
            g_walk.jump = 1;
            if (put_block(lp, gm, into, by) < 0) avoid(into, 200);
            return;
        }
    }
    int best = -1, todo = 0, is = 0;
    float least = NEVER;
    Cell w = me, a = me;
    for (int n = 0; n < 16; n++) {
        int i = n & 3;
        if (g_lava.bad[i] > g_bot.now) continue;
        float cost = side_cost(box, i, 1 + n / 4, &todo, &what, &on);
        if (cost < NEVER && i + 1 == g_lava.side && same_cell(g_lava.at, me)) cost -= 12.0f;      /* no going to and fro */
        if (cost < least) { least = cost; best = i; is = todo; w = what; a = on; }
    }
    int found = nearest_shore(&shore);
    if (found) {
        int far = whole(shore.x - me.x) > whole(shore.z - me.z) ? whole(shore.x - me.x) : whole(shore.z - me.z);
        if (25.0f * (float)far < least) best = -1;                            /* it is quicker to wade there */
        else found = 0;
    }
    if (best < 0) {
        if (g_dig.on) dig_stop(gm);
        if (found) { walk_to(box, shore); g_lava.to = shore; }
        else g_lava.to = me;
        g_walk.jump = 1;
        g_lava.side = 0;
        g_brave = 0;
        return;
    }
    if (best + 1 != g_lava.side || !same_cell(g_lava.at, me)) { g_lava.side = best + 1; g_lava.at = me; g_lava.told = g_bot.now; }
    else if (g_bot.now - g_lava.told > 50) { g_lava.bad[best] = g_bot.now + 80; g_lava.side = 0; }        /* that does not work: another side */
    Cell to = {me.x + (best == 0) - (best == 1), me.y, me.z + (best == 2) - (best == 3)};
    g_lava.to = to;
    if (is == 1) {
        if (dig(lp, gm, w) < 0) avoid(w, 100);
        walk_to(box, to);
    } else {
        if (g_dig.on) dig_stop(gm);
        int in = box[0] < (float)w.x + 1.0f && box[3] > (float)w.x && box[2] < (float)w.z + 1.0f && box[5] > (float)w.z && box[1] < (float)w.y + 1.0f && box[4] > (float)w.y;
        if (is == 2 && !in && put_block(lp, gm, w, a) < 0) avoid(w, 100);
        walk_to(box, is == 2 && in ? me : to);                                /* it stands in the way of its own block: back a little */
        if (is == 2 && !in) stand();
    }
    float l = root(g_walk.x * g_walk.x + g_walk.z * g_walk.z);
    if (l > 0.05f) { g_walk.x /= l; g_walk.z /= l; }                          /* as hard as it can */
    g_walk.jump = 1;
    g_brave = 0;
}

/* Out again: all the way over the edge first. What still runs after it is closed off for a while. 1 = still busy with that. */
static int after_lava(uint8_t *lp, const float *box) {
    if (g_lava.on && g_bot.now - g_lava.last < 30 && !(has(lp, MC_ON_GROUND) && holds(look(g_bot.me.x, g_bot.me.y - 1, g_bot.me.z)))) {
        float far = walk_to(box, g_lava.to), l = root(g_walk.x * g_walk.x + g_walk.z * g_walk.z);
        if (l > 0.05f && far > 0.2f) { g_walk.x /= l; g_walk.z /= l; }
        g_bot.status = "Getting out of lava";
        return 1;
    }
    if (g_lava.on) { g_lava.on = 0; g_lava.side = 0; log_line("out of lava, health ", (int)health(lp), " after ticks ", g_bot.now - g_lava.since); }
    if (g_bot.now - g_lava.last > 60) return 0;
    for (int y = 1; y >= 0; y--) for (int i = 0; i < 4; i++) {
        if (look(g_bot.me.x + (i == 0) - (i == 1), g_bot.me.y + y, g_bot.me.z + (i == 2) - (i == 3))->kind != LAVA) continue;
        g_gap.at = g_bot.me; g_gap.at.y += y; g_gap.until = g_bot.now + 2;
        return 0;
    }
    if (look(g_bot.me.x, g_bot.me.y + 2, g_bot.me.z)->kind == LAVA) { g_gap.at = g_bot.me; g_gap.at.y++; g_gap.until = g_bot.now + 2; }
    return 0;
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

static const int8_t g_side[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
static int open_side(int i) { Cell me = g_bot.me; return i == 8 ? !holds(look(me.x, me.y + 2, me.z)) : !holds(look(me.x + g_side[i & 3][0], me.y + (i > 3), me.z + g_side[i & 3][1])); }

/* How many blocks it takes to be closed in here. */
static int blocks_to_close(void) {
    int n = 0;
    for (int i = 0; i < 9; i++) n += open_side(i);
    if (open_side(8)) {                                                      /* the roof needs something to hold on to */
        int held = 0;
        for (int i = 0; i < 4; i++) held |= holds(look(g_bot.me.x + g_side[i][0], g_bot.me.y + 2, g_bot.me.z + g_side[i][1]));
        n += !held;
    }
    return n;
}

static int someone_in(Cell c) {
    for (int i = 0; i < g_watch.n; i++) {
        float *b = g_watch.it[i].box;
        if (b[0] < (float)c.x + 1.0f && b[3] > (float)c.x && b[1] < (float)c.y + 1.0f && b[4] > (float)c.y && b[2] < (float)c.z + 1.0f && b[5] > (float)c.z) return 1;
    }
    return 0;
}

/* Walls and a roof around itself, first where the danger comes from. 1 = busy, 0 = closed, -1 = not possible here (now). */
static int close_in(uint8_t *lp, uint8_t *gm, const float *box) {
    Cell me = g_bot.me, under = {me.x, me.y - 1, me.z};
    int from = 0, left = 0;
    if (g_watch.n) {
        float *at = g_watch.it[g_watch.first].at, x = at[0] - (float)me.x - 0.5f, z = at[2] - (float)me.z - 0.5f;
        from = size_of(x) > size_of(z) ? (x > 0.0f ? 0 : 2) : z > 0.0f ? 1 : 3;
    }
    for (int k = 0; k < 9; k++) {
        int i = k == 8 ? 8 : (k & 4) | ((k + from) & 3);
        if (!open_side(i)) continue;
        left++;
        Cell in, on;
        if (i < 8) {
            Cell c = {me.x + g_side[i & 3][0], me.y + (i > 3), me.z + g_side[i & 3][1]};
            in = c; on = c; on.y--;
            if (i < 4 && !holds(look_at_cell(on))) { in = on; on = under; }      /* no ground there: that first, against its own */
        } else {
            Cell c = {me.x, me.y + 2, me.z}, best = {0, -999, 0};
            for (int j = 0; j < 4; j++) {
                Cell a = {me.x + g_side[j][0], me.y + 2, me.z + g_side[j][1]}, wall = {a.x, a.y - 1, a.z};
                if (holds(look_at_cell(a)) && look_at_cell(a)->flags & IS_PLAIN) { best = a; break; }
                if (best.y < 0 && look_at_cell(wall)->flags & IS_PLAIN && !avoided(a.x, a.y, a.z) && !someone_in(a)) best = a;
            }
            if (best.y == -999) continue;
            in = c; on = best;
            if (!holds(look_at_cell(best))) { in = best; on = best; on.y--; }
        }
        if (avoided(in.x, in.y, in.z) || someone_in(in) || !(look_at_cell(on)->flags & IS_PLAIN)) continue;
        if (walk_to(box, me) < 0.15f) stand();                                /* the middle, so that nothing of it is in the way */
        int r = put_block(lp, gm, in, on);
        if (r < 0) { avoid(in, 60); continue; }
        if (r) return 1;
    }
    return left ? -1 : 0;
}

/* ---- quicker over open ground ---------------------------------------------------------------------------------------- */

static int hungry(void) { static int at; static float v; if (g_bot.now - at > 20 || g_bot.now < at || !at) { at = g_bot.now; v = hunger(g_lp); } return v >= 0.0f && v < 7.0f; }       /* too hungry to run */

/* Room for the body, and solid ground, all along a straight line at one height. */
static int clear_line(const float *box, Cell to, float wide) {
    float x = (box[0] + box[3]) * 0.5f, z = (box[2] + box[5]) * 0.5f, dx = (float)to.x + 0.5f - x, dz = (float)to.z + 0.5f - z, far = root(dx * dx + dz * dz);
    int steps = (int)(far * 2.5f) + 1;
    for (int i = 0; i <= steps; i++) {
        float k = (float)i / (float)steps, px = x + dx * k, pz = z + dz * k;
        for (int c = 0; c < 4; c++) {
            int a = down(px + (c & 1 ? wide : -wide)), d = down(pz + (c & 2 ? wide : -wide));
            Known *low = look(a, to.y, d), *high = look(a, to.y + 1, d);
            if (!open_cell(low) || !open_cell(high) || ((low->flags | high->flags) & IS_DOOR) || !holds(look(a, to.y - 1, d))) return 0;
        }
        if (edge_cost(down(px), to.y, down(pz)) > 0.0f) return 0;
    }
    return 1;
}

/* The way is made of steps north, east, south and west. Over open ground it goes straight instead. 1 = it does. */

static int all_quiet(void) {                                                 /* nobody about: with a monster near every step is a careful one */
    if (g_watch.alarm || g_mob.hunt || g_mob.busy) return 0;
    for (int i = 0; i < g_watch.n; i++) if (g_watch.it[i].far < 18.0f) return 0;
    return 1;
}
static int glide(uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    int from = g_bot.step;
    int off = !all_quiet() || has(lp, MC_IN_WATER) || g_bot.settle > 0 || g_bot.me.y != b->path[from].y;
    if (!g_glide && (off || !has(lp, MC_ON_GROUND))) return 0;                /* once on its way, a small step down does not matter */
    if (off) g_glide = 0;
    else {
    if (g_glide <= from + 1 || g_glide >= b->steps) {
        g_glide = 0;
        if (g_bot.stuck > 3 || from + 4 >= b->steps || g_no_glide > g_bot.now) return 0;
        int flat = from;
        while (flat + 1 < b->steps && flat < from + 14 && b->path[flat + 1].y == g_bot.me.y) flat++;
        for (int j = flat; j >= from + 4 && !g_glide; j -= j > from + 7 ? 3 : 1) if (clear_line(box, b->path[j], 0.36f)) g_glide = j;
        if (!g_glide) return 0;
        g_bot.near = 1e9f;
    } else if (g_bot.now % 4 == 0 && !clear_line(box, b->path[g_glide], 0.24f)) g_glide = 0;      /* something came in between */
    }
    int far_from = 0;
    if (g_glide) {
        Cell to = b->path[g_glide];
        float far = walk_to(box, to);
        if (g_dig.on) dig_stop(gm);
        face(lp, (float)to.x + 0.5f, (float)to.y + 1.62f, (float)to.z + 0.5f);
        g_bot.status = "On the way";
        if (far < 0.4f) { g_bot.step = g_glide; g_glide = 0; g_bot.stuck = 0; g_bot.near = 1e9f; return g_bot.step + 1 < b->steps; }
        g_walk.run = far > 2.2f && !hungry();
        if (far < g_bot.near - 0.03f) { g_bot.near = far; g_bot.stuck = 0; return 1; }
        if (++g_bot.stuck < 12) return 1;
        g_glide = 0;
        far_from = 1;
    }
    g_no_glide = g_bot.now + 100;
    /* back onto the way: the nearest place of it */
    int best = from, least = 1 << 30;
    for (int i = from; i < b->steps && i < from + 16; i++) {
        int d = whole(b->path[i].x - g_bot.me.x) + whole(b->path[i].z - g_bot.me.z) + 3 * whole(b->path[i].y - g_bot.me.y);
        if (d < least) { least = d; best = i; }
    }
    g_bot.step = best;
    g_bot.stuck = far_from ? 6 : 0;
    g_bot.near = 1e9f;
    return 0;
}

/* Three more places in the same direction, with nothing to break, build or fall into: also up and down a hill. */
static int run_ahead(Brain *b) {
    int s = g_bot.step;
    if (s + 4 >= b->steps || !all_quiet() || hungry()) return 0;
    int dx = b->path[s + 1].x - b->path[s].x, dz = b->path[s + 1].z - b->path[s].z;
    for (int i = s; i < s + 4; i++) {
        Cell a = b->path[i], n = b->path[i + 1], w, open[8];
        if (n.x - a.x != dx || n.z - a.z != dz || !(dx | dz) || whole(n.y - a.y) > 1 || to_build(a, n, &w) || edge_cost(n.x, n.y, n.z) > 0.0f || look_at_cell(n)->kind == WATER) return 0;
        for (int k = needed(a, n, open) - 1; k >= 0; k--) { Known *o = look_at_cell(open[k]); if (!open_cell(o) || o->flags & IS_DOOR) return 0; }
    }
    return 1;
}

/* One tick along the way. 1 = arrived, 0 = on it, -1 = the way is no good any more. */
static int follow(uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    int wet = has(lp, MC_IN_WATER);
    if (b->steps && glide(lp, gm, b, box)) return 0;
    float mx = (box[0] + box[3]) * 0.5f, mz = (box[2] + box[5]) * 0.5f;
    for (int i = 0; i < 2; i++) {
        if (g_bot.step + 1 >= b->steps) return 1;
        Cell n = b->path[g_bot.step + 1];
        float dx = (float)n.x + 0.5f - mx, dz = (float)n.z + 0.5f - mz;
        if (g_bot.me.x != n.x || g_bot.me.z != n.z || dx * dx + dz * dz > 0.09f || !(g_bot.me.y == n.y || (wet && whole(g_bot.me.y - n.y) <= 1) || (g_bot.me.y == n.y + 1 && look_at_cell(n)->kind == SOFT && has(lp, MC_ON_GROUND)))) break;      /* deep snow: on top of it */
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
    int count = needed(a, n, open), waiting = 0;
    for (int i = 0; i < count; i++) {
        Known *k = look_at_cell(open[i]);
        if (k->kind == LAVA || k->kind == BAD || k->kind == HARD || (k->kind == WATER && !g_may_swim)) return -1;
        if (k->kind != SOLID) continue;
        if (still_there(open[i])) { waiting = 1; continue; }
        if (walk_to(box, a) < (wet ? 0.12f : 0.25f) || (far_a && !wet)) stand();      /* dig from the middle, standing still; in water against the current */
        if (wet) keep_level(box, (float)a.y);
        if (wet && size_of(box[1] - (float)a.y) > 1.2f) {                    /* not there yet: do not try from here */
            g_bot.status = "Swimming";
            return ++g_bot.stuck > 90 ? -1 : 0;
        }
        int r = dig(lp, gm, open[i]);
        g_bot.status = "Digging";
        g_bot.stuck = 0;
        if (r < 0) { log_line("a block in the way will not break, y ", open[i].y, " x ", open[i].x); avoid(open[i], 600); avoid(n, 300); }
        return r < 0 ? -1 : 0;
    }
    if (waiting) {
        if (walk_to(box, a) < 0.25f || (far_a && !wet)) stand();
        if (wet) keep_level(box, (float)a.y);
        g_bot.status = "Digging";
        g_bot.stuck = 0;
        return 0;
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
        if (holds(under) || under->kind == WATER || (k == 1 && look_at_cell(n)->flags & IS_LADDER) || under->flags & IS_LADDER) break;
        if (k == 4) return -1;
    }
    float far = walk_to(box, n);
    g_walk.run = !wet && run_ahead(b);
    int above = wet && box[1] > (float)(a.y > n.y ? a.y : n.y) + 0.6f && look(g_bot.me.x, g_bot.me.y - 1, g_bot.me.z)->kind == WATER;
    if (above && !far_a) walk_to(box, a);                                    /* down to its height first, then across */
    face(lp, (float)n.x + 0.5f, (float)n.y + 1.62f, (float)n.z + 0.5f);
    if (wet) { g_walk.jump = (float)n.y + 0.1f > box[1]; g_walk.dive = above || (n.y < a.y && box[1] > (float)n.y + 0.15f); }
    if (g_bot.stuck == 5 || g_bot.stuck == 14) {                             /* a closed door: a click */
        Cell at[4] = {{n.x, n.y, n.z}, {a.x, a.y, a.z}, {n.x, n.y + 1, n.z}, {a.x, a.y + 1, a.z}};
        for (int i = 0; i < 4; i++) {
            if (!(look_at_cell(at[i])->flags & IS_DOOR)) continue;
            log_line("clicks a door, x ", at[i].x, " z ", at[i].z);
            click_on(lp, gm, &at[i].x, n.x > a.x ? 4 : n.x < a.x ? 5 : n.z > a.z ? 2 : 3, 0, 0);
            break;
        }
    }
    if (wet && g_walk.jump && g_bot.stuck > 8 && g_bot.stuck % 24 < 16) { walk_to(box, g_bot.me); g_walk.jump = 1; }      /* a shoulder is under an edge: to the middle, then up */
    int climbs = (look_at_cell(a)->flags | look_at_cell(n)->flags | look_at_cell(g_bot.me)->flags) & IS_LADDER;
    if (climbs && !wet) {                                                    /* up: the jump key; down: let it slide; off at the top: push on */
        g_walk.run = 0;
        g_walk.jump = box[1] < (float)n.y - 0.02f;
        g_bot.status = "Climbing";
    }
    if (wet || climbs) {}
    else if (n.y > a.y && has(lp, MC_ON_GROUND) && far < 1.35f && box[1] < (float)n.y - 0.1f) g_walk.jump = 1;
    else if (g_bot.stuck > 5 && has(lp, MC_ON_GROUND) && open_cell(look(g_bot.me.x, g_bot.me.y + 2, g_bot.me.z)) && open_cell(look(n.x, n.y + 2, n.z))) g_walk.jump = 1;       /* a low edge holds it back */
    if (!climbs) g_bot.status = wet ? "Swimming" : "On the way";
    float dy = size_of(box[1] - (float)n.y);
    if (far + dy < g_bot.near - 0.03f) { g_bot.near = far + dy; g_bot.stuck = 0; }
    else if (++g_bot.stuck > (wet ? 60 : 22)) { avoid(n, 400); return -1; }
    return 0;
}

static void shun(Cell c, int ticks) {
    int at = 0, times = 0;
    for (int i = 0; i < g_bot.shuns; i++) {
        if (same_cell(g_bot.shun[i].at, c)) { at = i; times = g_bot.shun[i].times + 1; break; }
        if (g_bot.shun[i].until < g_bot.shun[at].until) at = i;              /* no room: the one that is over first */
    }
    if (!times && g_bot.shuns < SHUNNED) at = g_bot.shuns++;
    g_bot.shun[at].at = c;
    g_bot.shun[at].times = times;
    g_bot.shun[at].until = g_bot.now + (ticks << (times < 4 ? times : 4));   /* it did not work again: twice as long each time, or it would keep turning back for it */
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
        if (c.y > -64 && c.y < 320 && (look_now(c.x, c.y, c.z)->flags & IS_WANTED) && g_scan.finds < FINDS && !shunned(c)) {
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
            g_scan.r = r + 1;                                                 /* from here on, when these are not enough */
            g_scan.dx = g_scan.dy = g_scan.dz = -(r + 1);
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
static const char LIST_JUNK[] = "gravel sand red_sand flint clay_ball rotten_flesh poisonous_potato spider_eye pointed_dripstone dripstone_block moss_block smooth_basalt magma soul_sand soul_soil crimson_nylium warped_nylium";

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

/* What is still owed, for each kind of ore (the last one: something from your Xray list). Debris is not paid for with quartz. */
static int g_owed[W_COUNT];
static int kind_of_loot(uint8_t *item);
static void pay(int kind, int many) {
    if (kind < 0 || kind >= W_COUNT) kind = W_XRAY;
    if (many > g_owed[kind]) many = g_owed[kind];
    g_owed[kind] -= many;
    g_bot.owed -= many;
}
static void owe_nothing(void) { for (int i = 0; i < W_COUNT; i++) g_owed[i] = 0; g_bot.owed = 0; }

/* Something you have switched on, lying there: its kind, else -1. */
static int wanted_drop(uint8_t *actor) {
    if (!readable(actor + ITEM_STACK, 0x28) || !g_self) return -1;
    uint8_t *item = item_of(actor + ITEM_STACK);
    int k = item ? kind_of_loot(item) : -1;
    return k >= 0 && U8(g_self, XB_ORES + k) ? k : -1;
}

/* A wanted block broke here: what shows up around it now fell out of it. */
static void drops_from(Cell c, int kind) {
    g_owed[kind < 0 ? W_XRAY : kind]++;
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
        pay(g_drops.it[k].kind, 1);
        if (x * x + z * z < 7.0f && size_of(y) < 3.0f) { g_bot.taken++; g_bot.note = 30; }     /* gone right beside it: picked up */
        else { g_bot.lost++; log_line("a drop is gone, far away, kind ", g_drops.it[k].kind, "", 0); }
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
        /* and whatever else you want that lies around here, whenever it came and from where: nothing of that stays behind */
        int kind = wanted_drop(a), rise = (int)size_of(at[1] - (float)g_bot.me.y);
        for (int k = 0; k < 16 && kind >= 0; k++) if (g_drops.gave[k].id == U32(a, OFF_ENTITY) && g_drops.gave[k].until > g_bot.now) kind = -2;
        if (kind == -2) continue;
        if (((near_by && !is_junk(a)) || (kind >= 0 && rise < 9)) && g_drops.n < DROPS) {
            Drop d = {a, U32(a, OFF_ENTITY), g_bot.now + 2400, 0, 0, {at[0], at[1], at[2]}, kind};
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
        Drop d = {a, U32(a, OFF_ENTITY), g_bot.now + 2400, 0, 1, {at[0], at[1], at[2]}, wanted_drop(a)};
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
            g_drops.gave[g_drops.gaves & 15].id = d->id;
            g_drops.gave[g_drops.gaves++ & 15].until = g_bot.now + 6000;
            log_line("cannot get a drop, kind ", d->kind, " below 1/10 blocks ", (int)(((float)g_bot.me.y - d->last[1]) * 10.0f));
            pay(d->kind, 1);
            *d = g_drops.it[--g_drops.n];
            g_bot.lost++;
            popup("XrayBot", "Could not reach something it dropped");
        }
    }
    g_drops.at = -1;
    g_bot.going = g_bot.close = g_bot.exact = 0;
}
static int drops_left(void) { for (int k = 0; k < g_drops.n; k++) if (g_drops.it[k].wait <= g_bot.now) return 1; return 0; }

/* The name of something somebody holds (armour 0: hand 0, other hand 1) or wears (armour 1: from the head down). */
static const char *worn_name(uint8_t *actor, int armour, int slot, uint64_t *n) {
    typedef uint8_t *(*fn)(void *, int);
    uint8_t *e = element(pool(PTR(actor, OFF_REGISTRY), MC_EQUIPMENT), U32(actor, OFF_ENTITY), 16), *box = e ? PTR(e, 8 * armour) : 0;
    if (!readable(box, 8) || !readable(*(void **)box, 0x40)) return 0;
    uint8_t *stack = (*(fn **)box)[0x38 / 8](box, slot), *item = readable(stack, 0x28) ? item_of(stack) : 0;
    return item ? item_name(item, n) : 0;
}
static int wears_gold(uint8_t *lp) {
    uint64_t n;
    for (int i = 0; i < 4; i++) { const char *s = worn_name(lp, 1, i, &n); if (s && contains(s, n, "golden_", 7)) return 1; }
    return 0;
}

/* The game marks most of its monsters with one bit, but not those of the Nether: piglins count as nobody in particular, hoglins as cattle. */
#define SHOOTER       0x40000000                                             /* our own mark: this one has a crossbow */
static int monster(int type) {
    int k = type & 0xFF;
    if (type >= 0x1000000) return 0;
    if (type == 0xB26 || type == 0x10B24) return g_watch.alarm > 0;           /* enderman, zombified piglin: they only fight back */
    if (!(type & 0x100)) return 0;
    if (k == 0x7B) return g_watch.alarm > 0 || !g_watch.gold;                 /* piglins let you be while you wear gold */
    if (k == 0x7C || k == 0x7E || k == 0x7F) return 1;                        /* hoglin, zoglin, piglin brute */
    if (k == 0x1C || k == 0x7A) return g_watch.alarm > 0;                     /* polar bear, bee */
    return (type & 0x800) && type < 0x1000000;
}
#define TYPE_CREEPER  0xB21

static int free_line(const float *from, float x, float y, float z) {
    for (int i = 1; i < 12; i++) {
        float t = (float)i / 12.0f;
        if (holds(look(down(from[0] + (x - from[0]) * t), down(from[1] + (y - from[1]) * t), down(from[2] + (z - from[2]) * t)))) return 0;
    }
    return 1;
}
static int sees(uint8_t *lp, const float *box) {                             /* its middle, its head or its feet */
    float *state = (float *)PTR(lp, OFF_STATE), x = (box[0] + box[3]) * 0.5f, z = (box[2] + box[5]) * 0.5f, tall = box[4] - box[1];
    return free_line(state, x, box[1] + tall * 0.7f, z) || free_line(state, x, box[4] - 0.1f, z) || free_line(state, x, box[1] + tall * 0.2f, z);
}

/* Those that hurt from afar: skeletons, strays, bogged, pillagers, witches, blazes. */
static int shoots(int type) { int k = type & 0xFF; return (type & SHOOTER) || k == 0x22 || k == 0x2E || k == 0x90 || k == 0x72 || k == 0x2D || k == 0x2B; }

/* Hitbox makes the boxes bigger, about their middle. The real body: 0.6 wide and 1.95 high, but for a few. */
static void real_size(const float *b, int type, float *out) {
    int k = type & 0xFF;
    float wide = k == 0x23 || k == 0x7C || k == 0x7E ? 0.7f : k == 0x25 || k == 0x2A ? 1.02f : 0.3f, high = k == 0x23 || k == 0x28 ? 0.45f : k == 0x7C || k == 0x7E ? 0.7f : k == 0x26 ? 1.45f : k == 0x25 || k == 0x2A ? 1.02f : 0.975f;
    for (int i = 0; i < 3; i++) {
        float mid = (b[i] + b[i + 3]) * 0.5f, half = (b[i + 3] - b[i]) * 0.5f, most = i == 1 ? high : wide;
        if (half > most) half = most;
        out[i] = mid - half;
        out[i + 3] = mid + half;
    }
}

/* Does the view the server knows about meet this body? It throws away every blow where it does not. */
static int view_meets(const float *eye, const float *view, const float *b, float far) {
    float y = wrapped(view[1]) * 0.01745329f, p = view[0] * 0.01745329f, flat = sine(p + 1.57079633f), v[3] = {-sine(y) * flat, -sine(p), sine(y + 1.57079633f) * flat};
    for (int i = 0; i <= (int)(far * 10.0f); i++) {
        int in = 1;
        for (int k = 0; k < 3; k++) { float at = eye[k] + v[k] * (float)i * 0.1f; in &= at > b[k] - 0.05f && at < b[k + 3] + 0.05f; }
        if (in) return 1;
    }
    return 0;
}
static int looks_at_it(uint8_t *lp, const float *b) { return view_meets((float *)PTR(lp, OFF_STATE), g_told, b, 3.25f); }

/* It was hurt and knows of nobody who did it: the logbook gets the kind of the nearest living thing. */
static void log_stranger(const float *me, int n) {
    int best = -1;
    float least = 6.0f;
    for (int i = 0; i < n; i++) {
        float *b = (float *)PTR(g_all[i].actor, OFF_BOX);
        if (g_all[i].actor == g_lp || !(g_all[i].type & 0x100) || !readable(b, 24)) continue;
        float x = (b[0] + b[3]) * 0.5f - me[0], y = b[1] - me[1], z = (b[2] + b[5]) * 0.5f - me[2], far = root(x * x + y * y + z * z);
        if (far < least) { least = far; best = i; }
    }
    if (best >= 0) log_line("  nobody it knows; the nearest is type ", g_all[best].type, " at blocks ", (int)least);
}

/* Once a tick: who is there, how fast they come, and how hard they hit. */
static void watch(uint8_t *lp) {
    float hp = health(lp), *me = (float *)PTR(lp, OFF_STATE);
    if (g_watch.alarm > 0) g_watch.alarm--;
    if (g_bot.now % 20 == 1) g_watch.gold = wears_gold(lp);
    float lost = g_watch.hp - hp;
    if (g_watch.hp >= 0.0f && hp >= 0.0f && lost > 0.4f) {
        int close = 0;
        for (int i = 0; i < g_watch.n; i++) close |= g_watch.it[i].far < 4.0f || (shoots(g_watch.it[i].type) && g_watch.it[i].seen);
        g_bot.hurt_at = g_bot.now;
        if ((close || I32(lp, OFF_HURT) > 0) && g_bot.now - g_lava.last > 10) { g_watch.alarm = 100; if (close) g_watch.blow = g_watch.blow > 0.0f ? g_watch.blow * 0.6f + lost * 0.4f : lost; }
    }
    g_watch.hp = hp;
    int n = everyone(lp, g_all, 512), old = g_watch.n;
    static uint8_t still[TRACKS];
    for (int k = 0; k < old; k++) still[k] = 0;
    for (int i = 0; i < n; i++) {
        uint8_t *a = g_all[i].actor;
        float *big = (float *)PTR(a, OFF_BOX), b[6];
        if (a == lp || !monster(g_all[i].type) || !readable(big, 24)) continue;
        real_size(big, g_all[i].type, b);
        if (0 || size_of(b[0] - me[0]) > 24.0f || size_of(b[2] - me[2]) > 24.0f || size_of(b[1] - me[1]) > 12.0f || health(a) == 0.0f) continue;       /* -1: not known, so it lives */
        uint32_t id = U32(a, OFF_ENTITY);
        int k = 0;
        for (; k < old; k++) if (g_watch.it[k].who == a && g_watch.it[k].id == id) break;
        float x = between(me[0], b[0], b[3]) - me[0], y = between(me[1], b[1], b[4]) - me[1], z = between(me[2], b[2], b[5]) - me[2], far = root(x * x + y * y + z * z);
        if (k == old) {
            if (g_watch.n >= TRACKS) {                                        /* full: only for someone nearer */
                int worst = -1;
                for (int j = old; j < g_watch.n; j++) if (worst < 0 || g_watch.it[j].far > g_watch.it[worst].far) worst = j;
                if (worst < 0 || g_watch.it[worst].far <= far) continue;
                k = worst;
            } else k = g_watch.n++;
            g_watch.it[k].who = a; g_watch.it[k].id = id; g_watch.it[k].known = 0; g_watch.it[k].closing = 0.0f; g_watch.it[k].far = far;
        } else still[k] = 1;
        Track *t = &g_watch.it[k];
        t->closing = t->closing * 0.8f + (t->far - far) * 0.2f;               /* blocks a tick, towards it */
        t->far = far;
        t->type = g_all[i].type;
        if ((t->type & 0xFF) == 0x7B || (t->type & 0xFF) == 0x72) {          /* a crossbow in its hand: it hurts from afar */
            uint64_t n;
            const char *s = worn_name(a, 0, 0, &n);
            if (s && contains(s, n, "crossbow", 8)) t->type |= SHOOTER;
        }
        t->known++;
        t->seen = far < 24.0f && sees(lp, b);
        for (int j = 0; j < 6; j++) t->box[j] = b[j];
        t->at[0] = (b[0] + b[3]) * 0.5f; t->at[1] = b[1]; t->at[2] = (b[2] + b[5]) * 0.5f;
    }
    int at = 0;
    for (int k = 0; k < g_watch.n; k++) if (k >= old || still[k]) { if (at != k) g_watch.it[at] = g_watch.it[k]; at++; }
    g_watch.n = at;
    if (g_bot.hurt_at == g_bot.now && !at) log_stranger(me, n);
    g_watch.next = SAFE;
    g_watch.first = 0;
    for (int k = 0; k < at; k++) {
        Track *t = &g_watch.it[k];
        float usual = (t->type & 0xFF) == 0x23 || (t->type & 0xFF) == 0x28 ? 0.18f : 0.13f, speed = t->closing > usual ? t->closing : usual, way = t->far - (t->type == TYPE_CREEPER ? 3.0f : 1.4f);
        if (shoots(t->type) && t->seen && t->far < 15.0f) t->eta = 10;
        else if (g_cover.shut) t->eta = SAFE;                                 /* nobody gets in */
        else if (t->seen) t->eta = way > 0.0f ? (int)(way / speed) : 0;
        else t->eta = way > 0.0f ? 30 + (int)(way * 2.0f / speed) : 30;       /* it has to find a way first */
        if (t->eta < g_watch.next) { g_watch.next = t->eta; g_watch.first = k; }
    }
}

/* What it may lose within so many ticks, when it does nothing about it. */
static float harm_in(int ticks) {
    float sum = 0.0f, one = g_watch.blow > 1.0f ? g_watch.blow : 3.0f, most;
    for (int k = 0; k < g_watch.n; k++) {
        Track *t = &g_watch.it[k];
        if (t->eta >= ticks) continue;
        if (t->type == TYPE_CREEPER) sum += ticks - t->eta > 30 ? 14.0f : 0.0f;
        else sum += one * (float)(1 + (ticks - t->eta) / (shoots(t->type) ? 45 : 25));
    }
    most = 14.0f + one * (float)(ticks / 10);                                 /* it cannot be hurt more often than that */
    return sum < most ? sum : most;
}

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
        for (int k = 0; k < 4; k++) {
            worth += good_step(c.x + way[k][0], c.y, c.z + way[k][1]) ? 0.25f : 0.0f;                              /* not into a corner */
            if (look(c.x + way[k][0], c.y - 1, c.z + way[k][1])->kind == LAVA) worth -= 1.5f;                      /* one blow, and it lies in there */
        }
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

/* A blow, and eight ticks later: did it count? */
static void log_hit(uint8_t *who, int now) {
    static struct { uint8_t *who; int at, was; } last;
    if (now) {
        last.who = who; last.at = g_bot.now; last.was = (int)health(who);
        g_bot.blows++;
        for (int i = 0; i < g_watch.n; i++) if (g_watch.it[i].who == who) log_line("hits type ", g_watch.it[i].type & 0xFF, " at 1/10 blocks ", (int)(g_watch.it[i].far * 10.0f));
    } else if (last.who && g_bot.now - last.at == 4) {
        for (int i = 0; i < g_watch.n; i++) if (g_watch.it[i].who == last.who) {
            int now_ = (int)health(last.who), counted = I32(last.who, OFF_HURT) > 0 || now_ < last.was;
            log_line("  its health was ", last.was, counted ? ", counted, now " : ", did NOT count, now ", now_);
            g_mob.duds = counted ? 0 : g_mob.duds + 1;
        }
        last.who = 0;
    }
}

/* One blow with the best weapon. */
static void strike(uint8_t *lp, uint8_t *gm, uint8_t *who) {
    typedef void (*swing_fn)(void *, uint8_t, int);
    typedef uint8_t (*attack_fn)(void *, void *, float *);
    Hotbar h;
    if (hotbar(lp, &h)) {
        int slot = I32(h.supplies, 0x10), best = slot, most = weapon_score(stack_in(&h, slot));
        for (int s = 0; s < 9; s++) { int v = weapon_score(stack_in(&h, s)); if (v > most) { most = v; best = s; } }
        if (best != slot) select_slot(&h, best);
    }
    (*(swing_fn **)lp)[VT_SWING / 8](lp, 4, 0);
    (*(attack_fn *)(*(uint8_t **)gm + ROOMY(VT_ATTACK)))(gm, who, (float *)PTR(who, OFF_STATE));
    if (g_mob.duds == 4) {                                                   /* four in a row for nothing: tell the server once more what it holds */
        Hotbar again;
        if (hotbar(lp, &again)) select_slot(&again, I32(again.supplies, 0x10));
        g_mob.duds++;
    } else if (g_mob.duds > 9) {                                             /* and then leave that one alone */
        g_mob.no_use = who; g_mob.let_be = g_bot.now + 300; g_mob.duds = 0;
        log_line("leaves one alone, type ", 0, "", 0);
    }
    log_hit(who, 1);
    g_mob.wait = 5;
    g_mob.struck = g_bot.now;
    g_mob.busy = 0;
}
/* Would a blow count now? Should its mark for that ever hang, a blow now and then goes out all the same. */
static int can_be_hurt(uint8_t *who) { return I32(who, OFF_HURT) <= 0 || g_bot.now - g_mob.struck > 14; }

/* Towards something, straight on. 0 = the ground there is no good. */
static int step_to(const float *box, const float *at) {
    float x = at[0] - (box[0] + box[3]) * 0.5f, z = at[2] - (box[2] + box[5]) * 0.5f, l = root(x * x + z * z);
    if (l < 0.3f) return 0;
    x /= l; z /= l;
    Cell me = g_bot.me, c = {down((box[0] + box[3]) * 0.5f + x * 0.9f), me.y, down((box[2] + box[5]) * 0.5f + z * 0.9f)};
    if (!same_cell(c, me) && !good_step(c.x, c.y, c.z)) return 0;
    g_walk.on = 1; g_walk.jump = 0; g_walk.x = x; g_walk.z = z;
    return 1;
}

/* Fights whatever comes close, and goes for what shoots or has hurt it. 1 while it needs both hands. */
static int defend(uint8_t *lp, uint8_t *gm, Brain *b, float *box, float low) {
    Foe foe[12], *hit = 0, *archer = 0, *creeper = 0;
    int foes = 0, close = 0;
    float hp = health(lp), least = 1e9f;
    int weak = hp >= 0.0f && hp < low;
    if (g_mob.rest > 0) g_mob.rest--;                                         /* only what is close enough to hit counts for now */
    for (int i = 0; i < g_watch.n && foes < 12; i++) {
        Track *t = &g_watch.it[i];
        if (t->who == g_mob.no_use && g_mob.let_be > g_bot.now) continue;     /* its blows do nothing there */
        int far_one = shoots(t->type), chased = g_mob.hunt && size_of(t->box[0] - (float)g_mob.prey.x) + size_of(t->box[2] - (float)g_mob.prey.z) < 3.0f;
        float reach = g_mob.rest ? 3.5f : chased ? 18.0f : far_one ? (g_watch.alarm ? 15.0f : 10.0f) : g_watch.alarm ? 8.0f : t->eta < 25 ? 6.0f : 3.5f;
        if (building() && !g_mob.rest) reach = far_one ? (g_watch.alarm ? 12.0f : 3.5f) : g_watch.alarm ? 6.0f : 3.5f;      /* it has work to do: only who really comes for it */
        if (t->far > reach || (!t->seen && !chased)) continue;                /* one it is after may hide for a moment */
        if (!far_one && !chased && !g_watch.alarm && t->far > 3.2f && t->known > 20 && t->closing < 0.02f) continue;      /* it cannot get here, or does not want to: no reason to stand and wait */
        Foe *f = &foe[foes++];
        f->who = t->who; f->box = t->box; f->far = t->far; f->type = t->type;
        if (t->far < least && t->seen) least = t->far;
        if (t->seen && t->far < 3.0f) close++;
        if (f->type == TYPE_CREEPER && t->far < 4.5f) creeper = f;
        if (t->far > 3.0f || !t->seen) {
            if (!far_one && !chased && !(g_watch.alarm && t->far > 3.3f && t->closing < 0.03f)) continue;        /* it comes by itself */
            if (chased) f->far -= 5.0f;                                       /* finish that one first */
            if (!archer || f->far < archer->far) archer = f;
        }
        else if (!hit || (can_be_hurt(f->who) && !can_be_hurt(hit->who)) || (can_be_hurt(f->who) == can_be_hurt(hit->who) && (f->type == TYPE_CREEPER || t->far < hit->far))) hit = f;
    }                                                                        /* the nearest one that can be hurt right now */
    if (!foes) return back_to_work(b);
    g_mob.after = 1;
    if (++g_mob.busy > (g_mob.hunt ? 400 : 200)) { g_mob.rest = 60; g_watch.alarm = 0; return back_to_work(b); }    /* it does not come closer: back to work */
    if (archer && !hit && least > 2.7f && !(creeper && creeper->far < 4.0f)) {
        int ok = hunt(lp, gm, b, box, archer);
        g_bot.status = "Hunting";
        if (!g_walk.on) stand();
        if (!ok) { g_mob.rest = 100; g_watch.alarm = 0; return back_to_work(b); }       /* no way to it: on with the work, that is out of its sight sooner */
        return 1;
    }
    g_mob.hunt = 0;
    if (g_dig.on) dig_stop(gm);
    g_bot.status = "Fighting";
    Foe *at = hit ? hit : &foe[0];
    if (!hit) for (int i = 1; i < foes; i++) if (foe[i].far < at->far) at = &foe[i];
    float mid[3] = {(at->box[0] + at->box[3]) * 0.5f, at->box[1] + (at->box[4] - at->box[1]) * 0.6f, (at->box[2] + at->box[5]) * 0.5f};
    face(lp, mid[0], mid[1], mid[2]);
    stand();
    int ready = !g_mob.wait && can_be_hurt(at->who);
    if (has(lp, MC_IN_WATER)) g_walk.jump = 1;
    else if (creeper && creeper->far < 4.0f && (g_mob.wait || weak)) step_around(box, creeper, 1);            /* hit it, and out of its reach */
    else if (least < 5.0f && (weak || close > 2)) step_around(box, foe, foes);
    else if (ready && at->far > 2.8f && at->far < 3.6f && at->type != TYPE_CREEPER) step_to(box, mid);        /* it can be hurt: go and do it */
    else if (!ready && least < 2.4f) step_around(box, foe, foes);                                             /* it cannot yet: out of its reach, your sword is longer */
    if (hit && ready && hit == at && looks_at_it(lp, at->box)) strike(lp, gm, hit->who);                      /* a tick after it has turned there */
    return 1;
}

/* ---- food and cover ------------------------------------------------------------------------------------------------- */

static float hunger(uint8_t *lp) {                                           /* 0 .. 20, or -1 when that cannot be seen */
    typedef uint8_t *(*fn)(void *, int);
    uint8_t *a = CALL(fn, RVA_GET_ATTRIBUTE)(lp, 1);
    float v = readable(a, 0x80) ? F32(a, 0x7C) : -1.0f;
    return v >= 0.0f && v <= 20.0f ? v : -1.0f;
}

/* What it fills: only what is good to eat. Golden apples are for bad moments. */
static int food_value(uint8_t *item, int *gold) {
    uint64_t n;
    const char *s = item ? item_name(item, &n) : 0;
    if (!s) return 0;
    for (uint64_t k = 0; k < n; k++) if (s[k] == ':') { s += k + 1; n -= k + 1; break; }
    *gold = listed("golden_apple enchanted_golden_apple", s, n);
    if (*gold) return 4;
    if (listed("cooked_beef cooked_porkchop pumpkin_pie rabbit_stew", s, n)) return 8;
    if (listed("golden_carrot cooked_mutton cooked_salmon mushroom_stew beetroot_soup cooked_chicken honey_bottle", s, n)) return 6;
    if (listed("bread cooked_cod cooked_rabbit baked_potato", s, n)) return 5;
    if (listed("apple carrot", s, n)) return 4;
    return listed("melon_slice cookie sweet_berries glow_berries dried_kelp beetroot beef porkchop mutton rabbit", s, n) ? 2 : 0;
}

/* The slot with the best thing to eat now, or -1. gold: golden apples, and nothing else. */
static int food_slot(uint8_t *lp, Hotbar *h, float hungry, int gold, int *value) {
    int best = -1, most = -99;
    if (!hotbar(lp, h)) return -1;
    for (int i = 0; i < 9; i++) {
        int is_gold = 0, v = food_value(item_of(stack_in(h, i)), &is_gold);
        if (!v || is_gold != gold) continue;
        int waste = v - (int)(20.0f - hungry), worth = waste > 0 ? v - 2 * waste : v;
        if (worth > most) { most = worth; best = i; *value = v; }
    }
    return best;
}

static void eat_stop(uint8_t *lp, uint8_t *gm, int wait) {
    (void)lp;
    typedef void (*release_fn)(void *);
    if (g_eat.on && gm) (*(release_fn *)(*(uint8_t **)gm + VT_RELEASE))(gm);
    g_eat.on = 0;
    g_eat.wait = g_bot.now + wait;
}

/* Starts eating, or goes on with it. 1 = its hands are full. */
static int eat(uint8_t *lp, uint8_t *gm, float hp, float low, int open) {
    Hotbar h;
    float full = hunger(lp);
    if (g_eat.on) {
        int left = 33 - g_eat.ticks;
        uint8_t *stack = hotbar(lp, &h) ? stack_in(&h, g_eat.slot) : 0;
        if (!stack || !item_of(stack) || U8(stack, 0x22) < g_eat.count) { g_eat.on = g_eat.fails = 0; g_eat.wait = g_bot.now + 6; g_bot.eaten++; log_line("eaten, hunger ", (int)full, " after ticks ", g_eat.ticks); return 0; }      /* it is down */
        if (I32(h.supplies, 0x10) != g_eat.slot) { g_eat.on = 0; g_eat.wait = g_bot.now + 10; return 0; }                    /* something else is in the hand now */
        if (open && left > 4 && harm_in(left) > (g_eat.gold ? hp - 1.0f : 3.5f)) { eat_stop(lp, gm, 20); return 0; }          /* not now: someone is here before it is down */
        if (++g_eat.ticks > 45) { log_line("the food did not go down, hunger ", (int)full, " tries ", g_eat.fails + 1); eat_stop(lp, gm, ++g_eat.fails > 1 ? 1200 : 40); return 0; }
        stand();
        g_bot.status = "Eating";
        return 1;
    }
    if (!U8(g_self, XB_EAT) || g_eat.wait > g_bot.now || full < 0.0f || g_bot.under || has(lp, MC_IN_WATER)) return 0;
    int value = 0, gold = 0, slot = -1;
    if (hp < low && harm_in(34) + 1.0f < hp) { slot = food_slot(lp, &h, full, 1, &value); gold = slot >= 0; }
    if (slot < 0 && full < 20.0f) {
        slot = food_slot(lp, &h, full, 0, &value);
        int wanted = full <= 20.0f - (float)value || full <= 14.0f || (hp < 18.0f && full < 18.0f);        /* nothing wasted, but below 18 no wound heals */
        if (!wanted || (open && g_watch.next < 36)) slot = -1;                /* 32 ticks, and nobody may be here before that */
    }
    if (slot < 0) return 0;
    if (g_dig.on) dig_stop(gm);
    stand();
    if (I32(h.supplies, 0x10) != slot) select_slot(&h, slot);
    uint8_t *stack = stack_in(&h, slot);
    if (!stack) return 0;
    typedef void *(*use_fn)(void *, void *, void *, uint32_t);
    uint32_t result[4] = {0, 0, 0, 0}, use = ROOMY(MC_USE_ITEM);
    if (!use) return 0;                                                       /* a game version where the updater did not find it */
    g_eat.on = 1; g_eat.slot = slot; g_eat.count = U8(stack, 0x22); g_eat.ticks = 0; g_eat.gold = gold;
    ((use_fn)(game_base() + use))(gm, result, stack, 0);
    log_line("eats: slot ", slot, " hunger ", (int)full);
    g_bot.status = "Eating";
    return 1;
}

static void cover_end(Brain *b, int wait) {
    log_line("out of cover, health ", (int)health(g_lp), " blocks ", g_have);
    g_cover.on = g_cover.shut = 0;
    g_cover.wait = g_bot.now + wait;
    b->steps = 0;
    if (g_bot.has_target) replan(b);
    else if (g_bot.state != WAIT) g_bot.state = SEARCH;
}

/* Hits whoever can be hit from where it stands. */
static int strike_near(uint8_t *lp, uint8_t *gm) {
    for (int i = 0; i < g_watch.n && !g_mob.wait && U8(g_self, XB_FIGHT); i++) {
        Track *t = &g_watch.it[i];
        if ((!t->seen && !g_watch.alarm) || t->far > 3.0f || !can_be_hurt(t->who)) continue;                 /* whoever reaches it past a corner can be reached too */
        face(lp, t->at[0], (t->box[1] + t->box[4]) * 0.5f, t->at[2]);
        stand();
        if (looks_at_it(lp, t->box)) strike(lp, gm, t->who);
        return 1;
    }
    return 0;
}

static int g_walls;                                                           /* it is closing itself in at the end of a trip */
/* Everything that keeps it alive, once a tick: watches, takes cover, eats, fights. 1 = no time for work. */
static int protect(uint8_t *self, uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    float hp = health(lp), low = F32(self, XB_HEALTH);
    int may_fight = U8(self, XB_FIGHT), dry = has(lp, MC_ON_GROUND) && !has(lp, MC_IN_WATER);
    if (g_mob.wait > 0) g_mob.wait--;
    if (g_cover.on && g_cover.shut) g_cover.shut = !blocks_to_close();
    watch(lp);
    int open = !g_cover.shut;
    log_hit(0, 0);
    if (building() && is_creative(lp)) return 0;                             /* nobody can hurt it there: on with the work */
    if (g_bot.hurt_at == g_bot.now) log_line("hurt, health ", (int)hp, ", monsters around ", g_watch.n);
    int weak = hp >= 0.0f && (hp < low || (g_watch.alarm && g_watch.next < 40 && hp - harm_in(50) < 2.0f && hp < low + 5.0f));
    if (!g_cover.on && weak && g_cover.wait <= g_bot.now && U8(self, XB_SHELTER) && dry && !g_eat.on) {
        int need = blocks_to_close();
        if (need <= g_have && (need < 10 || g_have > 0)) {
            if (hp < low && !g_bot.rest) popup("XrayBot", "Low health: resting");
            g_cover.on = 1; g_cover.shut = 0; g_cover.since = g_cover.gain_at = g_bot.now; g_cover.best = hp; g_cover.told = g_cover.tries = 0;
            if (g_dig.on) dig_stop(gm);
            g_mob.hunt = 0;
        }
    }
    if (g_cover.on) {
        if (!dry) { cover_end(b, 40); return 0; }
        if (!g_cover.shut) {
            if (strike_near(lp, gm)) { g_bot.status = "Covering up"; return 1; }      /* a blow in between: that throws them back, and there is time for the next block */
            int r = close_in(lp, gm, box);
            g_bot.status = "Covering up";
            if (r > 0 && g_bot.now - g_cover.since < 200) return 1;
            if (r) {                                                         /* someone stands in the gap, or there is nothing to build against */
                if (++g_cover.tries > 60 || r > 0) { cover_end(b, 200); return 0; }
                if (eat(lp, gm, hp, low, 1)) return 1;
                return may_fight ? defend(lp, gm, b, box, low) || (stand(), 1) : (stand(), 1);
            }
            g_cover.shut = 1;
            log_line("covered, health ", (int)hp, " after ticks ", g_bot.now - g_cover.since);
            g_cover.since = g_cover.gain_at = g_bot.now;
            return 1;
        }
        if (g_dig.on) dig_stop(gm);
        stand();
        g_mob.after = 0;
        if (!g_eat.on && strike_near(lp, gm)) { g_bot.status = "Hitting back"; return 1; }       /* past a corner they reach it, and it reaches them */
        if (eat(lp, gm, hp, low, 0)) { g_cover.gain_at = g_bot.now; return 1; }
        g_bot.status = "Safe: resting";
        if (hp > g_cover.best + 0.4f) { g_cover.best = hp; g_cover.gain_at = g_bot.now; }
        float enough = low + 8.0f < 19.0f ? low + 8.0f : 19.0f;
        if (hp >= enough || (hp >= low + 1.0f && g_bot.now - g_cover.gain_at > 200)) { g_bot.rest = 0; cover_end(b, 100); return 0; }
        if (g_bot.now - g_cover.gain_at > 300) {                             /* no wound heals on an empty stomach */
            g_bot.status = "Hurt: needs food";
            if (!g_cover.told) { g_cover.told = 1; popup("XrayBot", "Hurt and hungry: put food in the hotbar"); }
        }
        return 1;
    }
    if (g_walls && g_have) return 0;                                          /* the walls first: behind them nobody has to be fought */
    if (eat(lp, gm, hp, low, open)) return 1;
    return may_fight && defend(lp, gm, b, box, low);
}

/* Another target: count the failures from the start. */
static void new_target(void) { g_bot.tries = 0; g_bot.cheapest = 1e9f; }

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

/* The Nether has its bedrock at 0, and nothing below it. */
static int in_nether(void) { return g_bot.me.y >= 0 && look(g_bot.me.x, 0, g_bot.me.z)->kind == HARD && look(g_bot.me.x, -2, g_bot.me.z)->kind != SOLID && look(g_bot.me.x, -9, g_bot.me.z)->kind != SOLID; }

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
    int level = down(F32(self, XB_LEVEL));
    if (level < 8 && in_nether()) level = 15;                                 /* where most of the debris is */
    int up = level - g_bot.me.y, step = far * 3 / 4;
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
    new_target();
    append(g_bot.name, 0, sizeof g_bot.name, "new ground");
    replan(b);
    return 1;
}
static void way_failed(void) { if (g_bot.way >= 0 && g_bot.failed[g_bot.way] < 20) g_bot.failed[g_bot.way]++; }
static void way_worked(void) { for (int i = 0; i < 8; i++) g_bot.failed[i] = 0; g_bot.legs++; }

static void ink(float r, float g, float b, float a); static void box3(Cell c, int filled, float in); static void line3(const float *a, const float *b);
static int which_dimension(uint8_t *lp); static const char *plain_name(uint8_t *item, uint64_t *n);
static int g_walk_done(const float *box, Cell c) { return size_of((box[0] + box[3]) * 0.5f - (float)c.x - 0.5f) < 0.45f && size_of((box[2] + box[5]) * 0.5f - (float)c.z - 0.5f) < 0.45f; }
#include "trip_26_71.h"
#include "build_26_71.h"
#include "me_26_71.h"
static int building(void) { return g_bp.on; }

static void bot_think(void *self, void *gm) {
    uint8_t *lp;
    float *state = 0, *box;
    lp = local_player();
    g_walk.on = g_walk.run = 0;
    if (!lp || PTR(gm, 8) != lp) return;
    state = (float *)PTR(lp, OFF_STATE);
    box = (float *)PTR(lp, OFF_BOX);
    Brain *b = brain();
    if (b && !g_bot.began_log) { g_bot.began_log = 1; log_line("XrayBot is on, health ", (int)health(lp), " hunger ", (int)hunger(lp)); }
    if (!b || !readable(state, 36) || !readable(box, 24) || !readable(PTR(lp, OFF_ROTATION), 8) || !blocks_open(lp, &g_blocks)) return;
    if (g_lp != lp) { drops_forget(); g_bot.bag = -1; forget_blocks(); g_bot.state = SEARCH; scan_reset(); g_been_reset(); g_bot.finds = 0; owe_nothing(); g_avoids = 0; g_dig.on = 0; b->steps = 0; g_bot.at_home = g_bot.shuns = 0; }     /* another world */
    g_lp = lp;
    g_now = ++g_bot.now;
    g_self = self;
    g_tick_ms = now_ms();
    g_memo = 1;
    blocks_changed();
    float *view = (float *)PTR(lp, OFF_ROTATION);
    g_told[0] = g_look.ticks > 0 ? g_look.pitch : view[0];
    g_told[1] = g_look.ticks > 0 ? g_look.yaw : view[1];
    if (g_look.ticks > 0) g_look.ticks--;
    g_may_swim = U8(self, XB_SWIM);
    uint32_t want = 0;
    for (int i = 0; i < W_COUNT; i++) want |= (uint32_t)(U8(self, XB_ORES + i) != 0 && !(i < W_XRAY && enough(self, i))) << i;      /* of those there is enough */
    if (want != g_want) { g_want = want; forget_blocks(); scan_reset(); g_bot.finds = 0; if (!g_trip.mode) g_bot.state = SEARCH; }
    g_bot.me.x = down((box[0] + box[3]) * 0.5f);
    g_bot.me.y = down(box[1] + 0.2f);
    g_bot.me.z = down((box[2] + box[5]) * 0.5f);
    { Known *in = look_at_cell(g_bot.me); if (in->flags & IS_LOW && holds(in) && box[1] > (float)g_bot.me.y + 0.3f) g_bot.me.y++; }      /* on stairs or a slab: that counts as on top of it */
    if (!g_bot.at_home) { g_bot.home = g_bot.me; g_bot.at_home = 1; }
    g_bot.detail[0] = 0;

    if (g_bot.state == SEARCH || g_bot.state == PLAN) g_bot.thinks++;
    else g_bot.thinks = 0;
    int64_t clock = g_tick_ms;                                                /* no ticks for a while: the world stood still */
    if (g_bot.clock && clock - g_bot.clock > 4000 && g_bot.away && !g_bot.paused_told) {
        g_bot.paused_told = 1;
        popup("The world was paused", "Turn off Enable Game Pause in Settings");
    }
    g_bot.clock = clock;
    g_bot.away = !keys_usable();
    if (g_bot.away && !U8(self, XB_MENUS) && !g_site.stay && g_trip.mode != FILLING && !(g_bp.on && (g_job.fetch || g_store.phase == STORE_TAKE)) && !(g_site.on && g_haul.phase == HAUL_TAKE)) { dig_stop(gm); g_bot.status = "Menu open"; return; }
    Hotbar bar;
    int slot = torch_slot(lp, &bar);
    g_torches = U8(self, XB_TORCH) && slot >= 0;
    if (U8(self, XB_TORCH) && slot < 0 && g_bot.settle > 0 && !g_torch.told) {
        g_torch.told = 1;
        popup("XrayBot", "Put torches in your hotbar to stop gravel");
    }
    broken_tick();
    drops_tick(lp);
    block_slot(lp, &bar, &g_have);
    if (!U8(self, XB_BUILD) && !building() && !g_site.stay) g_have = 0;
    int bag = g_bot.now % 5 && !g_bot.owed ? -1 : in_bag(lp);
    if (bag >= 0) {
        int before[W_XRAY], known = 0;
        for (int i = 0; i < W_XRAY; i++) before[i] = g_trip.have[i];
        if (g_trip.mode != FILLING) count_loot(lp, g_trip.have);
        for (int i = 0; i < W_XRAY && g_bot.bag >= 0; i++) if (g_trip.have[i] > before[i]) {
            known += g_trip.have[i] - before[i];
            if (g_owed[i]) { pay(i, g_trip.have[i] - before[i]); g_bot.nothing = 0; log_line("got kind ", i, ", in the bag ", g_trip.have[i]); }
        }
        if (g_bot.bag >= 0 && bag > g_bot.bag) {
            int more = bag - g_bot.bag;
            g_bot.got += more;
            if (more > known) { pay(W_XRAY, more - known); g_bot.nothing = 0; }      /* it is really in the inventory */
            g_bot.note = 30;
        }
        g_bot.bag = bag;
    }
    g_bot.quiet++;
    if (g_bot.state == GO || g_bot.state == DIG || g_bot.state == COLLECT) g_bot.level = (float)g_bot.me.y;
    if (g_site.stay && shelter_keys(self)) return;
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
    Known *feet = look_at_cell(g_bot.me);
    Cell hot;
    if (touches_lava(box, &hot)) { 
        g_bot.seen_on = g_bot.now;
        leave_lava(lp, gm, b, box, hot);
        if (g_trip.mode) g_trip.leg = 0;
        else if (g_bot.state == GO || g_bot.state == DIG) g_bot.state = SEARCH;
        return;
    }
    if (after_lava(lp, box)) { g_bot.seen_on = g_bot.now; return; }
    if (feet->kind == BAD) {                                                  /* out of it, the way we came */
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
    if (!(g_bot.gasp || (g_bot.under > 180 && look(g_bot.me.x, g_bot.me.y + 1, g_bot.me.z)->kind == WATER)) || g_eat.on) {      /* air comes before everything else */
        if (protect(self, lp, gm, b, box)) {
            g_bot.seen_on = g_bot.now;
            if (look(g_bot.me.x, g_bot.me.y + 1, g_bot.me.z)->kind == WATER) g_bot.under++;
            return;
        }
    }
    if (!building() && close_gap(lp, gm, b)) { g_bot.seen_on = g_bot.now; return; }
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
        g_bot.air_tries = 0;
        g_bot.to_air = 0;
        g_bot.gasps++;
        g_less_air = between(g_less_air + 70.0f, 0.0f, 190.0f);
        if ((++g_bot.dives >= 3 || g_bot.gasps >= 6) && g_bot.has_target) { shun(g_bot.target, 6000); g_bot.dives = g_bot.gasps = 0; }      /* too deep for one breath */
        else if (!g_bot.has_target && !g_bot.going) { way_failed(); avoid(g_bot.me, 2400); }              /* on the way to new ground: not through this water again and again */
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
                if (r) g_bot.to_air = ++g_bot.air_tries > 4 ? 3 : 0;          /* also when it is there and still under water: that has flowed in meanwhile */
                else { g_bot.status = "Getting air"; return; }
            }
            g_bot.status = "Getting air";
            if (g_bot.to_air != 3) return;                                    /* 3: no way, so straight up */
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
        if (!g_bot.rest) popup("XrayBot", hunger(lp) >= 0.0f && hunger(lp) < 18.0f ? "Hurt and hungry: put food in the hotbar" : "Low health: resting");
        g_bot.rest = 1;
        dig_stop(gm);
        stand();
        if (has(lp, MC_IN_WATER)) g_walk.jump = 1;
        g_bot.status = hunger(lp) >= 0.0f && hunger(lp) < 18.0f ? "Hurt: needs food" : "Resting";
        return;
    }
    g_bot.rest = 0;
    if (!g_trip.mode && g_bot.state == SEARCH && !g_bot.owed && !drops_left() && all_done(self)) trip_start(self, 0);
    if (g_trip.mode) { trip_tick(self, lp, gm, b, box); return; }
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
        if (full && g_bot.state != COLLECT && trip_start(self, 1)) return;
        if (U8(self, XB_BAG) && full) {
            if (g_bot.state != WAIT) popup("XrayBot", "Your inventory is really full");
            g_bot.state = WAIT;
            g_bot.wait = 40;
        }
    }

    if (g_pause > g_bot.now) { dig_stop(gm); stand(); g_bot.seen_on = g_bot.now; g_bot.status = "Nothing breaks here"; return; }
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
            new_target();
            replan(b);
            goto plan;                                                        /* at once, not in the next tick */
        }
        if (!g_scan.on && g_scan.whole && (scan_far() > 14 || g_bot.now - g_scan.done_at > 400)) scan_reset();       /* that was somewhere else */
        if (!g_scan.on && g_scan.whole == 1) { g_scan.on = 1; g_scan.whole = 0; g_scan.finds = 0; g_scan.first = -1; }        /* nothing of that is left: on from where it stopped, not from the start */
        if (g_scan.on || !g_scan.whole) {
            int all = 0;
            for (int i = 0; i < 60 && !(all = scan_some(1000, range)) && in_time(8); i++) {}
            if (!all || g_bot.finds) break;                                   /* what it found is looked at in the next tick */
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
                    new_target();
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
        for (int i = 0; i < 150 && !r && in_time(8); i++) r = plan_some(b, 200);
        if (!r && b->pass && ++b->spent > 3) r = g_slow = 1.0f, plan_end(b);  /* a way is known: no more waiting for a better one */
        if (r > 0) {
            if (b->cost < g_bot.cheapest * 0.8f) { g_bot.cheapest = b->cost; g_bot.tries = 0; }      /* it got closer: that is no failure, however often the way changes */
            if (g_bot.has_target) {
                way_worked();                                                 /* only now: what cannot be reached says nothing about the direction */
                g_bot.target = b->goal;
                name_target();
                log_line("goes for an ore, steps ", b->steps, " thought for ticks ", g_bot.thinks);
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
            g_bot.has_target = 1;                                             /* it saw something on the way to new ground: that first */
            new_target();
            replan(b);
            goto plan;
        }
        if (!g_bot.going && g_bot.now % 5 == 0 && !g_dig.on && U8(self, XB_COLLECT) && drops_left() && has(lp, MC_ON_GROUND) && (!g_bot.has_target || g_bot.vein >= g_bot.vein_of)) {
            stand();
            g_bot.state = COLLECT;                                            /* something showed up late: that first */
            g_bot.has_target = g_bot.vein = g_bot.vein_of = g_bot.close = g_bot.exact = 0;
            b->steps = 0;
            break;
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
                new_target();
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
            g_bot.dives = g_bot.gasps = g_bot.went_back = g_bot.idle = g_bot.retried = 0;
            g_bot.has_target = 0;
            g_bot.vein = g_bot.vein > 0 ? g_bot.vein - 1 : 0;
            g_less_air = g_less_air > 30.0f ? g_less_air - 30.0f : 0.0f;
            Cell was = g_bot.target;
            if (vein_goals(b, was)) {                                         /* the whole vein first, then all that fell out of it */
                g_bot.has_target = 1;
                new_target();
                replan(b);
                goto plan;
            }
            g_bot.vein = g_bot.vein_of = 0;
            g_bot.state = U8(self, XB_COLLECT) ? COLLECT : SEARCH;
        } else if (r < 0) { log_line("gives up on an ore, y ", g_bot.target.y, " owed ", g_bot.owed); shun(g_bot.target, 2400); g_bot.has_target = 0; g_bot.state = SEARCH; }
        break;
    case COLLECT:                                                             /* go to each thing it dropped, until it is really picked up */
        g_bot.status = "Picking up";
        stand();
        if (has(lp, MC_IN_WATER)) keep_level(box, g_bot.level);
        Cell it;
        if (!next_drop(lp, &it)) {
            int since = g_bot.now - g_bot.broke_at, patience = g_bot.nothing >= 2 ? 24 : 34, back = 0;
            if (!g_bot.owed) { g_bot.state = SEARCH; g_bot.close = 0; break; }                   /* everything is confirmed: on to the next, without waiting */
            g_bot.status = "Looking for the drop";
            if (since > 12 && since % 6 == 0 && drops_rescue(lp)) break;
            for (int k = 0; k < SPOTS; k++) back |= g_drops.spot[k].until > g_bot.now && !still_there(g_drops.spot[k].at) && (look_at_cell(g_drops.spot[k].at)->flags & IS_WANTED);
            if (back) { log_line("the block came back, owed ", g_bot.owed, "", 0); owe_nothing(); g_bot.state = SEARCH; g_bot.close = 0; break; }      /* the server did not agree: once more */
            if (since < patience) break;
            if (++g_bot.nothing == 2) popup("XrayBot", "Nothing drops: is the pickaxe good enough?");
            log_line("nothing fell out, owed ", g_bot.owed, " things around ", g_drops.olds);
            g_bot.lost += g_bot.owed;
            owe_nothing();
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
            new_target();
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

/* ---- the Seed page of the menu ----------------------------------------------------------------------------------------
 * The page itself (seedmenu_26_71.h) only calculates and draws. What it has to know from the game, and the way to a structure, is here. */
#define OFF_LEVEL_DATA       0x90u       /* Level: what the world was made with */
#define OFF_LEVEL_VALUES     0x598u      /* LevelData: a list of its settings: {next, before, which, its name, ... the value at 0x48} */
#define VALUE_SEED           0x92eb667ea331f1e6ull
#define OFF_DIMENSION        0x1F0u      /* Actor */
#define OFF_DIM_LOW          0xC8u       /* Dimension: the lowest and the highest block, two bytes each */
typedef struct { uint64_t seed; int has_seed, dim, x, y, z, going; char status[48]; SeedNeeds needs; } SeedNews;      /* dim: 0, 1 Nether, 2 End, -1 = cannot tell */

static int world_seed(uint8_t *lp, uint64_t *seed) {
    uint8_t *level = PTR(lp, OFF_LEVEL), *data = readable(level, OFF_LEVEL_DATA + 8) ? PTR(level, OFF_LEVEL_DATA) : 0;
    uint8_t *head = readable(data, OFF_LEVEL_VALUES + 8) ? PTR(data, OFF_LEVEL_VALUES) : 0, *n = readable(head, 8) ? PTR(head, 0) : 0;
    for (int i = 0; i < 200 && n && n != head && readable(n, 0x70); i++, n = PTR(n, 0)) {
        if (*(uint64_t *)(n + 0x10) != VALUE_SEED) continue;
        *seed = *(uint64_t *)(n + 0x48);
        return 1;
    }
    return 0;
}
static int which_dimension(uint8_t *lp) {
    uint8_t *d = PTR(lp, OFF_DIMENSION);
    if (!readable(d, OFF_DIM_LOW + 4)) return -1;
    int low = *(int16_t *)(d + OFF_DIM_LOW), high = *(int16_t *)(d + OFF_DIM_LOW + 2);
    return low < 0 ? 0 : low == 0 && high == 128 ? 1 : low == 0 && high == 256 ? 2 : -1;
}

/* 0 = what there is to know, 1 = go to this place (SeedTrip), 2 = stop, 3 = so much memory, 4 = what would it take to go there? Called by the menu while it draws. */
void *bots_seed(int what, const void *more) {
    static SeedNews news;
    typedef void *(*new_fn)(uint64_t);
    if (what == 3) return CALL(new_fn, RVA_OPERATOR_NEW)(*(const uint64_t *)more);
    if (what == 1) { g_site.to = *(const SeedTrip *)more; g_site.want = 1; }
    if (what == 2) g_site.want = 2;
    if (what == 4) {
        const SeedTrip *t = more;
        if (t->x != g_needs.about.x || t->z != g_needs.about.z || t->y != g_needs.about.y) g_needs.is.ready = g_needs.at = 0;
        g_needs.about = *t; g_needs.asked = 1;
    }
    news.needs = g_needs.is;
    uint8_t *lp = local_player();
    float *box = lp ? (float *)PTR(lp, OFF_BOX) : 0;
    news.has_seed = 0; news.dim = -1; news.going = g_site.on || g_site.want == 1;
    append(news.status, 0, sizeof news.status, g_site.on && g_bot.status ? g_bot.status : "");
    if (!lp || !readable(box, 24)) return 0;
    news.x = down((box[0] + box[3]) * 0.5f); news.y = down(box[1] + 0.2f); news.z = down((box[2] + box[5]) * 0.5f);
    news.has_seed = world_seed(lp, &news.seed);
    news.dim = which_dimension(lp);
    return &news;
}

static void trip_reset(void) {
    g_careful = 0;
    memset(&g_trip, 0, sizeof g_trip);
}

/* The plan and the world, also while the bot is off: it goes on comparing, follows the crosshair, starts and stops. */
static void build_watch(uint8_t *self, uint8_t *me) {
    if (!g_bp.p || !g_bp.p->kinds) { g_bp.want = 0; return; }
    if (g_bp.who != me) {                                                     /* another world */
        if (g_bp.on) build_end(0);
        if (g_bp.who) g_bp.f.placed = g_bp.f.placing = 0;                    /* the first time it was put there a moment ago */
        memset(g_bp.p->seen, 0, sizeof g_bp.p->seen);
        g_help.n = 0; g_bp.back = 1;
        g_bp.looked = 0; g_bp.aimed = -1;
        plan_fresh();
        if (!brain()) return;
        forget_blocks();
        g_bp.who = me;
    }
    if (brain() && blocks_open(me, &g_blocks)) { g_memo = 0; store_watch(me); }
    place_back(me);
    if (!g_bp.on || g_store.phase != STORE_LAY) aside_back();
    count_bag(me);                                                            /* also before it is put anywhere: the menu shows it */
    if ((!g_bp.f.placed && !g_bp.f.placing) || !brain() || !blocks_open(me, &g_blocks)) { g_bp.want = 0; return; }
    g_memo = 0;
    if (g_bp.f.placing) place_tick(me);
    if (!g_bp.looked) looks_find(me);
    plan_compare(me, g_bp.on ? 12000 : 6000);
    g_bp.aimed = g_bp.on || g_bp.f.placing ? -1 : plan_aimed(me);
    if ((g_bp.want == 1 || g_bp.want == 3) && !g_bp.on && !g_site.on) {
        if (!is_on(self)) bot_stop(self);
        memset(&g_job, 0, sizeof g_job);
        g_bp.on = 1; g_bp.fresh = 0;
        g_lp = me; g_self = self;
        stock_begin(g_bp.want == 3);
        g_quick.misses = 0;
        plan_fresh();
        log_line("builds, blocks ", g_bp.p->total, " at x ", g_bp.at.x);
        trip_mode(BUILDING);
    }
    if (g_bp.on && g_bot.now % 200 == 0) place_save(1);                       /* the game may be closed at any moment */
    if (g_bp.on && (g_bp.want == 2 || g_trip.mode != BUILDING)) build_end(0);
    g_bp.want = 0;
    if (!g_bp.on && g_trip.mode == BUILDING) { if (is_on(self)) trip_mode(MINING); else bot_stop(self); }
}

static void me_tick(uint8_t *lp);
static void locker_tick(uint8_t *lp);
static void locker_world(uint8_t *lp);
static void locker_screen(uint8_t *lp);
static void bot_tick(void *self, void *gm) {
    uint8_t *me = local_player();
    g_walk.dive = 0;
    if (me && PTR(gm, 8) == me) {                                             /* this much also while it is off */
        places_load();
        if (g_site.want == 1) {                                              /* off to a structure, also while XrayBot is off */
            if (!g_site.on && !is_on(self)) bot_stop(self);
            g_site.want = 0; g_site.on = 1; g_haul.phase = 0; g_site.who = me; g_site.stay = g_site.shut = g_site.why = g_site.hinted = 0; g_site.hint[0] = 0;
            log_line("off to a structure, x ", g_site.to.x, " z ", g_site.to.z);
            g_lp = me;
            trip_mode(TO_SITE);
        }
        if (g_site.on && (g_site.want == 2 || g_site.who != me || g_trip.mode != TO_SITE)) site_end(self);
        g_site.want = 0;
        needs_tick(me);
        hand_tick(me);
        me_tick(me);
        me_write(me);
        locker_tick(me);
        g_walls = g_site.on && g_site.stay && !g_site.shut && !g_site.walking && !g_site.digs;
        build_watch(self, me);
        if (pick_tick(self, me, gm)) { g_walk.on = 0; gate_close(); g_bot.status = "You are picking a place"; return; }
    }
    if (!working(self)) return;
    bot_think(self, gm);
    g_memo = 0;                                                              /* nobody else tells it when a block changes */
    log_write(0);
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

static uint8_t *move_keys(uint8_t *lp) { return element(pool(PTR(lp, OFF_REGISTRY), MC_MOVE_INPUT), U32(lp, OFF_ENTITY), MOVE_INPUT_SIZE); }

static void let_go(uint8_t *keys) {                                           /* of forward, back, left, right, sprint and jump */
    keys[0x10] &= 0x7Fu;
    keys[0x11] &= 0x1Eu;
    keys[0x12] &= 0xFEu;
    if (g_sneak.down) { g_sneak.down = 0; keys[0x10] &= 0xFEu; }             /* only what the bot itself holds down */
    F32(keys, 0x24) = F32(keys, 0x28) = 0.0f;
}

/* The keys that go where the bot wants, from wherever the camera looks. Your own keys take over at once. */
static void bot_move(void *self, uint8_t *keys) {
    uint8_t *lp = local_player();
    if (!lp || !working(self) || g_pick.on || !g_walk.on || !(keys_usable() || g_gate.open) || your_keys()) return;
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
    else if (g_sneak.until > g_bot.now) { keys[0x10] |= 0x01u; g_sneak.down = 1; }
    if (g_walk.run && ahead > 0.72f && size_of(left) < 0.69f) keys[0x11] |= 0x01u;          /* sprint: the game allows it up to 45 degrees off the way you look (game + 0x98BBFD0); the camera stays yours */
    F32(keys, 0x24) = left;
    F32(keys, 0x28) = ahead;
}

/* The packet says you look there; the movement in it is turned so that you still go the same way. */
static void look_as(uint8_t *packet, int id, float pitch, float yaw) {
    if (id == 0x90) {                                                        /* PlayerAuthInput */
        static const uint8_t moves[3] = {0x5C, 0x64, 0x80};
        float turn = (yaw - F32(packet, 0x34)) * 0.01745329f, s = sine(wrapped(turn * 57.2957795f) * 0.01745329f), c = sine(wrapped(turn * 57.2957795f + 90.0f) * 0.01745329f);
        for (int i = 0; i < 3; i++) {
            float *v = (float *)(packet + moves[i]), x = v[0], y = v[1];
            v[0] = x * c + y * s;
            v[1] = -x * s + y * c;
        }
        float p = pitch * 0.01745329f, q = yaw * 0.01745329f, flat = sine(p + 1.57079633f);
        F32(packet, 0x30) = F32(packet, 0x6C) = pitch;
        F32(packet, 0x34) = F32(packet, 0x50) = F32(packet, 0x70) = yaw;
        F32(packet, 0x74) = -sine(q) * flat;
        F32(packet, 0x78) = -sine(p);
        F32(packet, 0x7C) = sine(q + 1.57079633f) * flat;
    } else if (id == 0x13) {                                                 /* MovePlayer */
        F32(packet, 0x44) = pitch;
        F32(packet, 0x48) = F32(packet, 0x4C) = yaw;
    }
}

/* Tells the server where the bot looks, and turns the movement with it so that it still goes the same way. */
static void bot_send(void *self, uint8_t *packet) {
    if (!working(self) || !readable(packet, 0x90)) return;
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
    if ((!U8(self, XB_FREE_LOOK) && !building()) || g_look.ticks <= 0) return;
    look_as(packet, id, g_look.pitch, g_look.yaw);
}

/* So that you see it too, from outside: the head and the body turn, the camera does not. */
static void bot_head(void *self, float *turn, float *head, uint8_t *yes) {
    if (!working(self) || !turn || !head || !yes || !U8(self, XB_FREE_LOOK) || g_look.ticks <= 0) return;
    *yes = 1;
    turn[0] = g_look.pitch;
    turn[1] = *head = g_look.yaw;
}

static void bot_body(void *self, uint8_t *yes) {
    uint8_t *lp = local_player();
    if (!working(self) || !yes || !lp || !U8(self, XB_FREE_LOOK) || g_look.ticks <= 0) return;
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
    if (lp) { places_world(self, lp); locker_world(lp); }
    if (lp && g_bp.who == lp) plan_world(lp);
    if (!working(self) || !lp || lp != g_lp || !b || !blocks_open(lp, &g_blocks)) return;
    if (!U8(self, XB_FREE_LOOK) && !building() && g_look.ticks > 0 && keys_usable()) {       /* turn the camera itself, smoothly */
        float turn[2], k = between(F32(dll_base(), RVA_DELTA_TIME), 0.001f, 0.05f) * 14.0f;
        if (camera_angles(lp, turn)) {
            float by[2] = {(turn[0] - g_look.pitch) * k, wrapped(g_look.yaw - turn[1]) * k};
            turn_camera(lp, by);
        }
    }
    if (g_site.on) { Cell c = {g_site.to.x, g_site.to.flat ? ground_near(g_site.to.x, g_site.to.z) : g_site.to.y, g_site.to.z}; ink(1.0f, 0.38f, 0.27f, 0.8f); mark(c, 0); }
    if (!U8(self, XB_PREVIEW) && !g_site.on) return;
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
    ink(1.0f, 0.2f, 0.2f, 0.9f);                                              /* red: the monsters it keeps an eye on */
    typedef void (*lines_fn)(const float *, const float *, float, uint8_t);
    for (int i = 0; i < g_watch.n; i++) if (g_watch.it[i].seen || g_watch.it[i].far < 8.0f) CALL(lines_fn, RVA_BOX_LINES)(g_watch.it[i].box, g_watch.it[i].box + 3, 1.0f, 1);
    if (g_dig.on) { ink(1.0f, 0.25f, 0.25f, 0.55f); box3(g_dig.at, 1, 0.46f * g_dig.share); }           /* shrinks as it breaks */
    ink(0.80f, 0.55f, 1.0f, 0.8f);
    for (int i = 0; i < g_bot.finds && i < 24; i++) if (!g_bot.has_target || !same_cell(g_bot.find[i], g_bot.target)) box3(g_bot.find[i], 0, 0.1f);
}

static const char LIST_WHO[] = "20zombie 21creeper 22skeleton 23spider 25slime 26enderman 27silverfish 28cave spider 2Awither skeleton 2Bblaze 2Dwitch 2Estray 2Fhusk 6Edrowned 72pillager 39vindicator 74zombie villager 90bogged 29ghast 2Amagma cube 7Bpiglin 7Choglin 7Ezoglin 7Fpiglin brute ";
static int hex(char c) { return c <= '9' ? c - '0' : c - 'A' + 10; }

/* "HP 14, food 17, 2 monsters, skeleton 6m" */
static void alive_text(uint8_t *lp, char *out, int cap) {
    int at = append(out, 0, cap, "HP "), hp = (int)(health(lp) + 0.99f), full = (int)hunger(lp), near = -1;
    at = append_int(out, at, cap, hp > 0 ? hp : 0);
    if (full >= 0) { at = append(out, at, cap, ", food "); at = append_int(out, at, cap, full); }
    for (int i = 0; i < g_watch.n; i++) if (near < 0 || g_watch.it[i].far < g_watch.it[near].far) near = i;
    if (near < 0) return;
    if (g_watch.n > 1) { at = append(out, at, cap, ", "); at = append_int(out, at, cap, g_watch.n); at = append(out, at, cap, " monsters"); }
    char name[20] = "monster";
    int type = g_watch.it[near].type & 0xFF;
    for (const char *s = LIST_WHO; *s;) {
        int n = 0, mine = (hex(s[0]) << 4 | hex(s[1])) == type;
        for (s += 2; *s && !(*s == ' ' && s[1] <= '9'); s++) if (mine && n < 19) name[n++] = *s;
        if (mine) name[n] = 0;
        while (*s == ' ') s++;
    }
    at = append(out, at, cap, ", ");
    at = append(out, at, cap, name);
    at = append(out, at, cap, " ");
    at = append_int(out, at, cap, (int)(g_watch.it[near].far + 0.5f));
    append(out, at, cap, "m");
}

static void bot_draw(void *self, void *ctx) {
    (void)ctx;
    float w, h;
    if (local_player()) locker_screen(local_player());
    if (g_bp.f.placing || g_bp.f.picking || building() || (g_bp.f.placed && !working(self) && !g_pick.on)) { if (g_bp.who == local_player() && can_draw(&w, &h) && local_player()) plan_draw(w, h); return; }
    if ((!g_pick.on && (!working(self) || !(U8(self, XB_INFO) || g_site.on))) || !can_draw(&w, &h) || !local_player()) return;
    if (g_pick.on) { if (g_brain && blocks_open(local_player(), &g_blocks)) pick_draw(local_player(), w, h); return; }
    char first[64], second[96];
    int going = g_bot.state == PLAN || g_bot.state == GO || g_bot.state == DIG, at = append(first, 0, sizeof first, g_bot.status ? g_bot.status : "Starting");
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
    char fourth[96], goal[96], place[96];
    int more = 0;
    goal_line(self, goal, sizeof goal);
    place[0] = 0;
    if (U8(self, XB_GO_SPOT) && g_place.has_spot) more = place_line(place, more, sizeof place, "End: ", g_place.spot, local_player());
    if (U8(self, XB_USE_CHEST) && g_place.has_chest) place_line(place, more, sizeof place, "Chest: ", g_place.chest, local_player());
    fourth[0] = 0;
    if (local_player()) alive_text(local_player(), fourth, sizeof fourth);
    float big = 0.9f, small = 0.72f, d = text_width(fourth, small), a = text_width(first, big), c = text_width(second, small), e = text_width(third, small), line = text_height(big), under = text_height(small);
    if (e > c) c = e;
    if (d > c) c = d;
    if ((d = text_width(goal, small)) > c) c = d;
    if ((d = text_width(place, small)) > c) c = d;
    float wide = (a > c ? a : c) + 14.0f, tall = line + (under + 1.5f) * (3.0f + (goal[0] != 0) + (place[0] != 0)) + 9.0f, x = 8.0f, y = h * 0.40f;
    if (wide < 96.0f) wide = 96.0f;
    draw_begin();
    card(x, y, x + wide, y + tall);
    if (g_dig.on) rect(x, y + tall - 2.2f, x + wide * g_dig.share, y + tall, RED);
    draw_end();
    text(x + 7.0f, y + 2.5f, first, big, INK);
    text(x + 7.0f, y + 3.5f + line, second, small, GREY);
    text(x + 7.0f, y + 5.0f + line + under, third, small, GREY);
    text(x + 7.0f, y + 6.5f + line + under * 2.0f, fourth, small, g_watch.next < 60 || (health(local_player()) < F32(self, XB_HEALTH)) ? RED : GREY);
    float at_y = y + 8.0f + line + under * 3.0f;
    if (goal[0]) { text(x + 7.0f, at_y, goal, small, INK); at_y += under + 1.5f; }
    if (place[0]) text(x + 7.0f, at_y, place, small, GREY);
    flush();
}
static uint8_t bot_awake(void *self) { (void)self; return 1; }               /* asked while it is off: places can be picked then too */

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
NAME(aim_name, "AimAssist")
NAME(lag_name, "LagSwitch")
NAME(crystal_name, "CrystalAura")
NAME(popper_name, "AutoCrystal")
enum { BOT, BASES, ASSIST, LAG, CRYSTAL, POPPER, COUNT };
static uint8_t g_added;
#define MODULE_ROOM 0x140
#include "yorune_adding_26_71.h"

#include "serverhit_26_71.h"
#include "serverfly_26_71.h"
#include "aimassist_26_71.h"
#include "lagswitch_26_71.h"
#include "crystal_26_71.h"
#include "locker_26_71.h"
int bots_wheel(void) { return locker_mouse(); }
int bots_scroll(int up) { return locker_scroll(up); }

void bots_register(void *manager) {
    typedef void (*others_fn)(void *);
    CALL(others_fn, RVA_REGISTER_EXTRAS)(manager);
    if (!manager || g_added) return;
    g_added = 1;
    g_manager = manager;
    server_hits_start(find_module(RVA_HITBOX_TABLE));
    server_fly_start(find_module(RVA_FLY_TABLE));
    locker_start();
    uint8_t *m;
    if ((m = add_module(manager, BOT, 4, "XrayBot", "Mines for you", bot_name, (void *)bot_tick, (void *)bot_stop, (void *)bot_draw))) {
        void *volatile *vt = g_table[BOT];
        listen(BOT, 0, (void *)bot_move);
        vt[0x80 / 8] = (void *)bot_world;
        vt[0xE8 / 8] = (void *)bot_awake;
        vt[0x100 / 8] = (void *)bot_screen;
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
        static const char stacks[] = "DiamondStacks\0DebrisStacks\0EmeraldStacks\0GoldStacks\0IronStacks\0RedstoneStacks\0LapisStacks\0CoalStacks\0CopperStacks\0QuartzStacks\0";
        const char *name = stacks;
        for (int i = 0; i < W_XRAY; i++, name += length(name) + 1) add_float(m, XB_STACKS + 4 * (uint32_t)i, name, "0 = no limit", 0.0f, 0.0f, 30.0f);
        add_bool(m, XB_PICK_SPOT, "PickSpot", "Click where", 0);
        add_bool(m, XB_PICK_CHEST, "PickChest", "Click a chest", 0);
        add_bool(m, XB_GO_SPOT, "GoToSpot", "When it is done", 1);
        add_bool(m, XB_USE_CHEST, "FillChest", "Put ores there", 1);
        add_bool(m, XB_PLACES, "ShowPlaces", "Mark them", 1);
        add_bool(m, XB_EXPLORE, "Explore", "Dig on if none", 1);
        add_bool(m, XB_FIGHT, "Fight", "Hit monsters", 1);
        add_bool(m, XB_SWIM, "Swim", "Go in water", 1);
        add_bool(m, XB_TORCH, "GravelTorch", "Stops falling", 1);
        add_bool(m, XB_MENUS, "WorkInMenus", "And tabbed out", 1);
        add_bool(m, XB_BUILD, "Build", "Bridge, go up", 1);
        add_bool(m, XB_SHELTER, "Shelter", "Walls when hurt", 1);
        add_bool(m, XB_EAT, "Eat", "Food in hotbar", 1);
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
    if ((m = add_module(manager, ASSIST, 0, "AimAssist", "Helps you aim", aim_name, (void *)aim_tick, (void *)aim_stop, 0))) {
        void *volatile *vt = g_table[ASSIST];
        vt[0x80 / 8] = (void *)aim_world;
        add_bool(m, AA_SWORD, "OnlySword", "Sword in hand", 1);
        add_bool(m, AA_CLICK, "OnClick", "While clicking", 0);
        add_bool(m, AA_MOBS, "Mobs", "Include mobs", 1);
        add_bool(m, AA_VERTICAL, "Vertical", "Up and down too", 1);
        add_float(m, AA_STRENGTH, "Strength", "How hard", 4.0f, 1.0f, 10.0f);
        add_float(m, AA_RANGE, "Range", "Blocks", 4.5f, 2.0f, 8.0f);
        add_float(m, AA_ANGLE, "Angle", "How wide", 80.0f, 10.0f, 180.0f);
    }
    if ((m = add_module(manager, CRYSTAL, 0, "CrystalAura", "End crystals", crystal_name, (void *)crystal_tick, (void *)boom_reset, 0))) {
        void *volatile *vt = g_table[CRYSTAL];
        vt[0xD8 / 8] = (void *)boom_send;
        add_bool(m, CA_PLACE, "Place", "Place crystals", 1);
        add_bool(m, CA_BREAK, "Break", "Blow them up", 1);
        add_bool(m, CA_SWITCH, "Switch", "From hotbar", 1);
        add_bool(m, CA_MOBS, "Mobs", "Include mobs", 0);
        add_float(m, CA_MIN, "MinDamage", "To them", 6.0f, 1.0f, 36.0f);
        add_float(m, CA_MAX_SELF, "SelfDamage", "Most to you", 14.0f, 0.0f, 36.0f);        /* what a crystal three blocks away does through full armour is 11 */
        add_float(m, CA_DELAY, "Delay", "Ticks between", 2.0f, 0.0f, 20.0f);
    }
    if ((m = add_module(manager, POPPER, 0, "AutoCrystal", "Places and pops crystals where you aim", popper_name, (void *)popper_tick, (void *)boom_reset, 0))) {
        void *volatile *vt = g_table[POPPER];
        vt[0xD8 / 8] = (void *)boom_send;
        add_bool(m, AC_CLICK, "OnClick", "Hold right", 1);
        add_bool(m, AC_PLACE, "Place", "Place crystals", 1);
        add_bool(m, AC_BREAK, "Break", "Blow them up", 1);
        add_bool(m, AC_OBSIDIAN, "Obsidian", "Put it first", 1);
        add_bool(m, AC_SAFE, "NotDeadly", "Stop if you die", 1);
        add_float(m, AC_DELAY, "Delay", "Ticks between", 0.0f, 0.0f, 10.0f);
    }
    if (lag_start() && (m = add_module(manager, LAG, 5, "LagSwitch", "Holds what you send, then sends it all", lag_name, (void *)lag_tick, (void *)lag_reset, (void *)lag_draw))) {
        void *volatile *vt = g_table[LAG];
        g_lag.module = m;
        vt[0x80 / 8] = (void *)lag_world;
        vt[0xD8 / 8] = (void *)lag_send;
        vt[0xE8 / 8] = (void *)lag_awake;
        add_float(m, LS_SECONDS, "Seconds", "How long", 1.5f, 0.2f, 8.0f);
        add_float(m, LS_PAUSE, "Pause", "Between two", 0.6f, 0.1f, 5.0f);
        add_bool(m, LS_REPEAT, "Repeat", "Again and again", 0);
        add_bool(m, LS_GHOST, "ShowGhost", "Where you seem", 1);
        add_bool(m, LS_INFO, "Info", "Time and count", 1);
    }
}
