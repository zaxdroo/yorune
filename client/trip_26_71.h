/*
 * XrayBot: how much of each ore you want, where it goes when it has that, and the chest it fills.
 *
 * Places are picked by clicking. While PickSpot or PickChest is on, the functions the game calls for your clicks are ours:
 * so the very block you click is known, and the click breaks and opens nothing, also in Creative. The places are kept in
 * %LOCALAPPDATA%\Yorune\xraybot_places.txt.
 */

#define XB_STACKS     0x8Cu      /* ten numbers: stacks of each ore, 0 = as many as there are */
#define XB_PICK_SPOT  0xB4u
#define XB_PICK_CHEST 0xB5u
#define XB_GO_SPOT    0xB6u
#define XB_USE_CHEST  0xB7u
#define XB_PLACES     0xB8u
#define MC_GET_SLOT   0x1675820u /* ContainerScreenController: (std::string *area, place) -> ItemStack */
#define MC_AUTO_PLACE 0x169BC20u /*                            (most, std::string *area, place): shift-click */
#define VT_SCREEN_EXIT 0x60u

enum { MINING, TO_CHEST, FILLING, TO_SPOT, GO_BACK, DONE, TO_SITE, BUILDING };

/* A structure picked on the menu's Seed page. It goes there also while XrayBot itself is off. */
typedef struct { int32_t x, y, z, flat, loot, gentle; char name[28]; int32_t shelter, anyway; } SeedTrip;      /* flat: on the surface, wherever that is there; loot: empty the chests there; gentle: people live there, dig through nothing they built */
/* What the way takes, and what of that is there. short_of: 1 a pickaxe, 2 it lies in the bag, 3 it will break before that, 4 food. The same in seedmenu_26_71.h */
typedef struct { int ready, sure, creative, dig, picks, in_bag, uses, hunger, food, hungry, minutes, short_of; } SeedNeeds;
static struct {
    int on, want, said;                                                       /* want: 1 = go, 2 = stop */
    uint8_t *who;
    SeedTrip to;
    int stay, shut, since, moves, digs, walking, told, keys, why, hinted;     /* stay: 1 = there, closes itself in until you are back; 2 = until it has a pickaxe */
    Cell spot, pit;
    char hint[96];                                                            /* why the straight way does not go, found out when it failed */
} g_site;
static void bot_stop(void *self);

/* What it does there: looks for chests, goes to each of them, and takes what is worth taking. */
#define HAUL_MOST 48
enum { HAUL_NOT, HAUL_LOOK, HAUL_GO, HAUL_TAKE };
static struct {
    int phase, n, now, opened, moved, looks, since, full;                    /* now: which chest; looks: how often it looked around */
    int x, y, z, rough;                                                      /* how far it has looked; rough: second try, through a wall if need be */
    int screen, beat, slot, had, clicks, next, finished, slots;              /* the open chest */
    Cell from, at[HAUL_MOST];
    uint8_t state[HAUL_MOST];                                                /* 1 = been there */
} g_haul;

static struct { Cell spot, chest; int has_spot, has_chest, loaded; } g_place;
static struct {
    int mode, back, leg, turn, fails, spent, last, best_at, best;
    Cell mine;                                                               /* where it was when the bag was full */
    int clicks, next_click, screen, beat, area, at, finished, was, shown;    /* the chest */
    int have[W_XRAY], put[W_XRAY], before[W_XRAY], told;
} g_trip;
static struct { int on; void **object, **before; void *table[26]; } g_pick;     /* on: 1 = a spot, 2 = a chest */

static int is_on(void *self) {
    typedef uint8_t (*fn)(void *);
    return (*(fn **)self)[0xC8 / 8](self);
}

static int working(void *self) { return is_on(self) || g_site.on || building(); }
static void build_tick(uint8_t *self, uint8_t *lp, uint8_t *gm, Brain *b, float *box);
static int bag_screen(uint8_t *lp, void *screen); static int store_screen(uint8_t *lp, void *screen);
static int plan_placing(void);

/* ---- a small file for the places ------------------------------------------------------------------------------------ */

static void places_save(void) {
    char out[120];
    int n = append(out, 0, sizeof out, "spot ");
    const Cell *c = &g_place.spot;
    for (int k = 0; k < 2; k++) {
        n = append_int(out, n, sizeof out, k ? g_place.has_chest : g_place.has_spot);
        n = append(out, n, sizeof out, " "); n = append_int(out, n, sizeof out, c->x);
        n = append(out, n, sizeof out, " "); n = append_int(out, n, sizeof out, c->y);
        n = append(out, n, sizeof out, " "); n = append_int(out, n, sizeof out, c->z);
        n = append(out, n, sizeof out, k ? "\r\n" : "\r\nchest ");
        c = &g_place.chest;
    }
    file_put("\\Yorune\\xraybot_places.txt", out, n, 0);
}

static void places_load(void) {
    char in[160];
    int v[8] = {0}, k = 0, n;
    if (g_place.loaded) return;
    g_place.loaded = 1;
    n = file_get("\\Yorune\\xraybot_places.txt", in, sizeof in);
    for (int i = 0; i < n && k < 8; i++) {
        int minus = in[i] == '-', at = i + minus, x = 0, digits = 0;
        while (at < n && in[at] >= '0' && in[at] <= '9' && digits < 9) { x = x * 10 + in[at++] - '0'; digits++; }
        if (!digits) continue;
        v[k++] = minus ? -x : x;
        i = at - 1;
    }
    if (k < 8) return;
    Cell a = {v[1], v[2], v[3]}, b = {v[5], v[6], v[7]};
    g_place.has_spot = v[0] == 1; g_place.spot = a;
    g_place.has_chest = v[4] == 1; g_place.chest = b;
}

static int place_text(char *out, int at, int cap, const char *what, Cell c) {
    at = append(out, at, cap, what);
    at = append_int(out, at, cap, c.x); at = append(out, at, cap, " ");
    at = append_int(out, at, cap, c.y); at = append(out, at, cap, " ");
    return append_int(out, at, cap, c.z);
}

/* ---- picking them ---------------------------------------------------------------------------------------------------- */

/* A chest, a barrel, a shulker box ... anything with places for things that opens at a click. */
static int is_store(Cell c) {
    uint64_t n;
    const char *s = block_name(look_now(c.x, c.y, c.z)->block, &n);
    if (!s) return 0;
    for (uint64_t k = 0; k < n; k++) if (s[k] == ':') { s += k + 1; n -= k + 1; break; }
    return ends(s, n, "chest") || listed("barrel", s, n) || ends(s, n, "shulker_box");
}

/* Where the bot would stand for a click on this side of this block: next to it, and down to the ground. */
static Cell spot_of(Cell c, uint8_t side) {
    static const int8_t way[6][3] = {{0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
    if (!holds(look_now(c.x, c.y, c.z)) || side > 5) side = 1;
    if (open_cell(look_now(c.x, c.y, c.z))) side = 6;                        /* grass and the like: right there */
    if (side < 6) { c.x += way[side][0]; c.y += way[side][1]; c.z += way[side][2]; }
    for (int i = 0; i < 24 && c.y > -63 && !holds(look_now(c.x, c.y - 1, c.z)); i++) c.y--;
    return c;
}

static void pick_this(const int32_t *at, uint8_t side) {
    Cell c = {at[0], at[1], at[2]};
    char words[80];
    if (!g_pick.on || !g_self || g_pick.on == 3) return;                      /* 3: a build is being put somewhere, build_26_71.h looks at the buttons itself */
    if (g_pick.on == 2) {
        if (!is_store(c)) { popup("XrayBot", "That is no chest, barrel or shulker box"); return; }
        g_place.chest = c; g_place.has_chest = 1;
        place_text(words, 0, sizeof words, "Chest saved: ", c);
        U8(g_self, XB_USE_CHEST) = 1;
    } else {
        c = spot_of(c, side);
        g_place.spot = c; g_place.has_spot = 1;
        place_text(words, 0, sizeof words, "Place saved: ", c);
        U8(g_self, XB_GO_SPOT) = 1;
    }
    U8(g_self, XB_PICK_SPOT) = U8(g_self, XB_PICK_CHEST) = 0;
    g_pick.on = 0;
    places_save();
    popup("XrayBot", words);
}

static uint8_t pick_dig(void *gm, const int32_t *at, uint8_t side, uint8_t *done) { (void)gm; if (done) *done = 0; pick_this(at, side); return 0; }
static uint8_t pick_go(void *gm, const int32_t *at, uint8_t side, const float *me, uint8_t *done) { (void)gm; (void)at; (void)side; (void)me; if (done) *done = 0; return 0; }
static uint64_t pick_use(void *gm, const int32_t *at, uint8_t side, uint32_t hand, uint8_t x) { (void)gm; (void)hand; (void)x; pick_this(at, side); return 1; }
static uint8_t pick_nothing(void) { return 0; }

static void pick_end(void) {
    if (g_pick.object && readable(g_pick.object, 8) && *g_pick.object == (void *)(g_pick.table + 1)) *g_pick.object = g_pick.before;
    g_pick.object = 0;
}

/* Every tick, also while the bot is off. 1 = you are picking, so it does nothing itself. */
static int pick_tick(uint8_t *self, uint8_t *lp, uint8_t *gm) {
    int want = plan_placing() ? 3 : U8(self, XB_PICK_SPOT) ? 1 : U8(self, XB_PICK_CHEST) ? 2 : 0;
    if (g_pick.on == 1 && U8(self, XB_PICK_CHEST)) { want = 2; U8(self, XB_PICK_SPOT) = 0; }      /* the other one was switched on */
    if (!want || !brain() || !blocks_open(lp, &g_blocks)) { g_pick.on = 0; pick_end(); return 0; }
    if (g_pick.on != want && want != 3) popup("XrayBot", want == 1 ? "Click the block where it should end up" : "Click the chest it should fill");
    g_pick.on = want;
    g_self = self;
    if (*(void ***)gm != g_pick.table + 1) {
        if (!readable(*(void ***)gm - 1, sizeof g_pick.table)) return 1;
        g_pick.object = (void **)gm;
        g_pick.before = *(void ***)gm;
        for (int i = 0; i < 26; i++) g_pick.table[i] = g_pick.before[i - 1];
        void *volatile *t = (void *volatile *)(g_pick.table + 1);
        t[ROOMY(VT_DIG_START) / 8] = (void *)pick_dig;
        t[ROOMY(VT_DIG_GO) / 8] = (void *)pick_go;
        t[2] = (void *)pick_nothing;                                         /* breaking at once */
        t[ROOMY(VT_BUILD) / 8] = t[5] = (void *)pick_use;
        t[ROOMY(VT_ATTACK) / 8] = t[14] = (void *)pick_nothing;              /* hitting, and talking to somebody */
        *(void ***)gm = g_pick.table + 1;
    }
    return 1;
}

/* What the click would pick right now. 0 = nothing. */
static int pick_aim(uint8_t *lp, Cell *c) {
    uint8_t *hit;
    if (!g_pick.on || g_pick.on == 3 || looking_at(lp, &hit) != 0) return 0;
    Cell at = {I32(hit, 0x20), I32(hit, 0x24), I32(hit, 0x28)};
    *c = g_pick.on == 1 ? spot_of(at, U8(hit, 0x1C)) : at;
    return g_pick.on == 1 || is_store(at) ? 1 : -1;
}

/* ---- how much of what ------------------------------------------------------------------------------------------------ */

/* Which of the ten ores this came from, or -1. */
static int kind_of_loot(uint8_t *item) {
    static const char names[] = "diamond\0ancient_debris\0emerald\0raw_gold\0raw_iron\0redstone\0lapis_lazuli\0coal\0raw_copper\0quartz\0";
    uint64_t n;
    const char *s = item ? item_name(item, &n) : 0, *t = names;
    if (!s) return -1;
    for (uint64_t k = 0; k < n; k++) if (s[k] == ':') { s += k + 1; n -= k + 1; break; }
    for (int i = 0; i < W_XRAY; i++, t += length(t) + 1) if ((length(t) == n && ends(s, n, t)) || ends(s, n, g_ores[i])) return i;
    if (listed("gold_nugget", s, n)) return W_GOLD;                           /* what gold ore in the Nether gives */
    return -1;
}

static void count_loot(uint8_t *lp, int *out) {
    Hotbar h;
    int now[W_XRAY] = {0};
    if (!hotbar(lp, &h)) return;                                             /* cannot be seen: what was known stays */
    for (int i = 0; i < 36; i++) {
        uint8_t *stack = stack_in(&h, i);
        int k = kind_of_loot(item_of(stack));
        if (k >= 0) now[k] += U8(stack, 0x22);
    }
    for (int i = 0; i < W_XRAY; i++) out[i] = now[i];
}

static int stacks_of(uint8_t *self, int i) { float v = F32(self, XB_STACKS + 4 * (uint32_t)i); return v > 0.0f && v < 1000.0f ? (int)(v + 0.5f) : 0; }
static int enough(uint8_t *self, int i) { int s = stacks_of(self, i); return s && g_trip.have[i] + g_trip.put[i] >= s * 64; }

/* It has all you asked for. Never when something has no limit. */
static int all_done(uint8_t *self) {
    int some = 0;
    if (U8(self, XB_ORES + W_XRAY)) return 0;
    for (int i = 0; i < W_XRAY; i++) if (U8(self, XB_ORES + i)) { if (!enough(self, i)) return 0; some = 1; }
    return some;
}

/* ---- the way there --------------------------------------------------------------------------------------------------- */

static void trip_mode(int mode) {
    g_trip.mode = mode;
    g_trip.leg = g_trip.turn = g_trip.fails = g_trip.clicks = g_trip.finished = g_trip.area = g_trip.at = g_trip.beat = g_trip.next_click = 0;
    g_trip.best = 1 << 30;
    g_trip.best_at = g_bot.now;
    g_trip.screen = -100;
    g_bot.has_target = g_bot.going = 0;
    g_careful = mode == TO_SITE ? 1 + (g_site.to.gentle != 0) : mode == BUILDING ? 2 : mode == TO_CHEST || mode == TO_SPOT;
    g_bot.state = mode == MINING ? SEARCH : GO;
    if (g_brain) g_brain->steps = 0;
    if (mode == MINING) { scan_reset(); g_bot.finds = 0; }
}

/* The height of the ground at a place, as far as that is loaded; else the height it is at. */
static int ground_near(int x, int z) {
    int y = g_bot.me.y, top = top_from(x, z, y + 48, y - 50);                /* the ground itself, not a tree or a roof on it */
    return top <= y - 50 ? y : top + 1;
}

/* Over open land: a place about 32 blocks on, and not at the bottom of a ravine or a lake if its other side can be seen. */
static Cell far_side(Cell me, float dx, float dz, float far) {
    Cell best = me;
    for (float d = 32.0f; d <= 56.0f; d += 4.0f) {
        float k = far > d ? d / far : 1.0f;
        Cell c = {me.x + (int)(dx * k), 0, me.z + (int)(dz * k)};
        c.y = ground_near(c.x, c.z);
        int under = look(c.x, c.y - 1, c.z)->kind;
        if (d == 32.0f) best = c;
        if (c.y > me.y - 14 && under != WATER && under != LAVA) return c;
        if (k == 1.0f) break;
    }
    return best;
}

/* However far: in legs of what is loaded around it. near_by: 1 = beside it is enough, 2 = a chest: within reach. 1 = there, 0 = on the way, -1 = it cannot get there. */
static int travel(uint8_t *lp, uint8_t *gm, Brain *b, float *box, Cell to, int near_by) {
    static const int8_t turns[8] = {0, 1, -1, 2, -2, 3, -3, 4};
    static const int8_t side[8][2] = {{0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}};
    Cell me = g_bot.me;
    int dx = to.x - me.x, dy = to.y - me.y, dz = to.z - me.z, flat = whole(dx) + whole(dz), r;
    g_home = to;
    b->goal = near_by >= 2 && !g_trip.leg ? to : b->goal;
    if (near_by == 3) { Cell at = standing(box); if ((has(lp, MC_ON_GROUND) || has(lp, MC_IN_WATER)) && job_reach(to, at.x, at.y, at.z)) return 1; }      /* where the next block can be put from */
    else if (near_by == 2) { int was = b->dig_goal; Cell old = b->goal; b->goal = to; b->dig_goal = 7; int is = (has(lp, MC_ON_GROUND) || is_ladder(me.x, me.y, me.z)) && is_goal(b, me.x, me.y, me.z); b->dig_goal = was; b->goal = old; if (is) return 1; }
    else if (near_by ? flat <= 1 && whole(dy) <= 1 : !flat && !dy && g_walk_done(box, to)) return 1;
    if (flat + whole(dy) < g_trip.best - 3) { g_trip.best = flat + whole(dy); g_trip.best_at = g_bot.now; g_trip.fails = g_trip.turn = 0; }
    else if (g_bot.now - g_trip.best_at > 3000) return -1;                   /* two and a half minutes and no closer */
    if (g_bot.now - g_trip.last > 1) g_trip.leg = 0;                         /* it fought, ate or fled in between */
    g_trip.last = g_bot.now;
    g_bot.target = to;
    g_bot.state = GO;
    if (!g_trip.leg) {
        stand();
        if (has(lp, MC_IN_WATER)) keep_level(box, g_bot.level);
        if (!has(lp, MC_ON_GROUND) && !has(lp, MC_IN_WATER)) return 0;
        ask_tools_again();
        b->goal_count = 0;
        g_trip.spent = 0;
        if (whole(dx) <= 34 && whole(dz) <= 34 && whole(dy) <= 30 && g_trip.turn < 2) plan_begin(b, standing(box), to, near_by == 3 ? 8 : near_by == 2 ? 7 : near_by ? 0 : 5);
        else {
            float far = root((float)(dx * dx + dz * dz)), k = 1.0f;
            int way = far < 1.0f ? 0 : down((turn_of((float)dz, (float)dx) - 90.0f) / 45.0f + 0.5f) + turns[g_trip.turn & 7];
            if (far > 32.0f) k = 32.0f / far;
            Cell c = {me.x + (int)((float)dx * k), me.y + (int)((float)dy * k), me.z + (int)((float)dz * k)};
            if (g_trip.turn) { int l = g_trip.turn < 5 ? 22 : 14; c.x = me.x + side[way & 7][0] * l; c.z = me.z + side[way & 7][1] * l; c.y = me.y + (dy > 8 ? 8 : dy < -8 ? -8 : dy); }
            if (g_trip.mode == TO_SITE && g_site.to.flat) { if (g_trip.turn) c.y = ground_near(c.x, c.z); else c = far_side(me, (float)dx, (float)dz, far); }
            plan_begin(b, standing(box), c, 6);
        }
        g_trip.leg = 1;
    }
    if (g_trip.leg == 1) {
        g_bot.status = "Planning";
        stand();
        if (has(lp, MC_IN_WATER)) keep_level(box, g_bot.level);
        r = 0;
        for (int i = 0; i < 150 && !r && in_time(8); i++) r = plan_some(b, 200);
        if (!r && b->pass && ++g_trip.spent > 3) r = g_slow = 1.0f, plan_end(b);
        if (!r) return 0;
        if (r < 0) {
            b->steps = g_trip.leg = 0;
            log_line("no way on from here, y ", me.y, ", tries another direction ", g_trip.turn + 1);
            if (near_by == 3 && g_trip.turn && whole(dx) <= 34 && whole(dz) <= 34 && whole(dy) <= 30) { g_trip.turn = 0; return -1; }      /* it is right here: walking about does not help, something else comes first */
            if (++g_trip.turn > 7) { g_trip.turn = 0; if (++g_trip.fails > 3) return -1; }
            return 0;
        }
        g_trip.leg = 2;
        g_bot.step = g_bot.stuck = 0;
        g_bot.near = 1e9f;
    }
    r = follow(lp, gm, b, box);
    if (!r) return 0;
    dig_stop(gm);
    stand();
    b->steps = g_trip.leg = 0;
    if (r < 0 && ++g_trip.fails > 14) return -1;
    return 0;
}

/* ---- filling the chest ------------------------------------------------------------------------------------------------ */

/* A chest at a structure is open: everything but rubbish goes into the bag, one shift-click at a time. */
static int is_rubbish(uint8_t *item) {
    uint64_t n;
    const char *s = item_name(item, &n);
    if (!s) return 1;
    for (uint64_t k = 0; k < n; k++) if (s[k] == ':') { s += k + 1; n -= k + 1; break; }
    return listed(LIST_JUNK, s, n) || listed("string stick wheat_seeds pumpkin_seeds melon_seeds beetroot_seeds torchflower_seeds deadbush dead_bush snowball egg brown_egg blue_egg", s, n);
}
static void haul_screen(void *screen) {
    typedef uint8_t *(*slot_fn)(void *, const Str *, int);
    typedef void (*place_fn)(void *, uint32_t, const Str *, int);
    typedef void (*exit_fn)(void *);
    uint32_t get = ROOMY(MC_GET_SLOT), put = ROOMY(MC_AUTO_PLACE);
    Str area;
    if (g_bot.now - g_haul.screen > 10) { g_haul.beat = 6; g_haul.slot = 0; g_haul.had = 0; g_haul.opened++; }      /* it has just opened: what is in it may still be on its way */
    g_haul.screen = g_bot.now;
    if (g_haul.finished || --g_haul.beat > 0) return;
    g_haul.beat = 2;
    make_str(&area, "container_items");
    for (; g_haul.slot < g_haul.slots; g_haul.slot++, g_haul.had = 0) {
        uint8_t *stack = ((slot_fn)(game_base() + get))(screen, &area, g_haul.slot), *item = readable(stack, 0x28) ? item_of(stack) : 0;
        if (!item) { if (g_haul.had > 0) { g_haul.moved++; g_haul.full = 0; } continue; }
        if (is_rubbish(item)) continue;
        int count = U8(stack, 0x22);
        if (g_haul.had > 0 && count >= g_haul.had) { g_haul.full++; g_haul.had = 0; if (g_haul.full > 2) break; continue; }      /* it did not go in */
        if (g_haul.had > 0) g_haul.full = 0;                                  /* a part of it went in */
        g_haul.had = count;
        ((place_fn)(game_base() + put))(screen, 0x7FFFFFFFu, &area, g_haul.slot);
        return;
    }
    g_haul.finished = 1;
    (*(exit_fn **)screen)[VT_SCREEN_EXIT / 8](screen);
}

/* The game calls this while a chest is open: one shift-click at a time, on what the bot mined and nothing else. */
static void bot_screen(void *self, void *screen) {
    typedef uint8_t *(*slot_fn)(void *, const Str *, int);
    typedef void (*place_fn)(void *, uint32_t, const Str *, int);
    typedef void (*exit_fn)(void *);
    static const uint8_t most[3] = {27, 9, 36};
    uint8_t *lp = local_player();
    uint32_t get = ROOMY(MC_GET_SLOT), put = ROOMY(MC_AUTO_PLACE);
    if (lp && lp == g_lp && building() && bag_screen(lp, screen)) return;
    if (lp && blocks_open(lp, &g_blocks) && store_screen(lp, screen)) return;
    if (g_site.on && g_haul.phase == HAUL_TAKE && lp && lp == g_lp && get && put) { haul_screen(screen); return; }
    if (!is_on(self) || g_trip.mode != FILLING || !lp || lp != g_lp || !get || !put) return;
    if (g_bot.now - g_trip.screen > 10) { g_trip.beat = 6; g_trip.area = g_trip.at = 0; g_trip.was = in_bag(lp); count_loot(lp, g_trip.before); }      /* it has just opened: what is in it may still be on its way */
    g_trip.screen = g_bot.now;
    if (g_trip.finished || --g_trip.beat > 0) return;
    g_trip.beat = 2;
    while (g_trip.area < 3) {
        Str area;
        make_str(&area, g_trip.area == 0 ? "inventory_items" : g_trip.area == 1 ? "hotbar_items" : "combined_hotbar_and_inventory_items");
        while (g_trip.at < most[g_trip.area]) {
            int at = g_trip.at++;
            uint8_t *stack = ((slot_fn)(game_base() + get))(screen, &area, at);
            if (!readable(stack, 0x28) || !is_loot(item_of(stack))) continue;
            ((place_fn)(game_base() + put))(screen, 0x7FFFFFFFu, &area, at);
            return;
        }
        g_trip.area++;
        g_trip.at = 0;
    }
    int left = in_bag(lp);                                                   /* once through all of it: is everything in? */
    if (left > 0 && left < g_trip.was) { g_trip.was = left; g_trip.area = g_trip.at = 0; g_trip.beat = 8; return; }
    g_trip.finished = left > 0 ? 2 : 1;                                      /* 2: nothing more goes in */
    int after[W_XRAY] = {0};
    count_loot(lp, after);
    for (int i = 0; i < W_XRAY; i++) { if (g_trip.before[i] > after[i]) g_trip.put[i] += g_trip.before[i] - after[i]; g_trip.have[i] = after[i]; }
    log_line("chest: left in the bag ", left, " clicks ", g_trip.clicks);
    (*(exit_fn **)screen)[VT_SCREEN_EXIT / 8](screen);
}

static void after_chest(uint8_t *self, int worked) {
    if (g_trip.back && worked) { trip_mode(GO_BACK); return; }
    trip_mode(U8(self, XB_GO_SPOT) && g_place.has_spot ? TO_SPOT : DONE);
    if (g_trip.mode == DONE) popup("XrayBot", worked ? "Done: it is all in the chest" : "Stopped: look at the chest");
}

static void fill_chest(uint8_t *self, uint8_t *lp, uint8_t *gm, float *box) {
    Cell c = g_place.chest;
    (void)box;
    stand();
    if (g_dig.on) dig_stop(gm);
    g_bot.status = "Filling the chest";
    float off = face(lp, (float)c.x + 0.5f, (float)c.y + 0.5f, (float)c.z + 0.5f);
    int open = g_bot.now - g_trip.screen < 5;
    if (g_trip.finished) {
        if (open) return;
        if (g_trip.finished == 2) popup("XrayBot", "The chest is full");
        after_chest(self, g_trip.finished == 1);
        return;
    }
    if (open) return;                                                        /* bot_screen does it */
    if (!in_bag(lp)) { after_chest(self, 1); return; }
    if (!is_store(c)) { popup("XrayBot", "The chest is gone"); after_chest(self, 0); return; }
    if (off > 10.0f || g_bot.now < g_trip.next_click) return;
    if (++g_trip.clicks > 6) { popup("XrayBot", "The chest does not open"); after_chest(self, 0); return; }
    g_trip.next_click = g_bot.now + 30;
    int32_t at[3] = {c.x, c.y, c.z};
    uint8_t side = g_bot.me.x > c.x ? 5 : g_bot.me.x < c.x ? 4 : g_bot.me.z > c.z ? 3 : g_bot.me.z < c.z ? 2 : 1;
    click_on(lp, gm, at, side, 0, 0);
}

/* It has what you wanted, or its bag is full. 0 = there is nowhere to go. */
static int trip_start(uint8_t *self, int full) {
    int chest = U8(self, XB_USE_CHEST) && g_place.has_chest, spot = U8(self, XB_GO_SPOT) && g_place.has_spot;
    if (full && !(chest && in_bag(g_lp) > 0)) return 0;
    g_trip.back = full;
    g_trip.mine = g_bot.me;
    log_line(full ? "bag full, loot " : "got everything, loot ", in_bag(g_lp), " blocks ", g_have);
    popup("XrayBot", full ? "Bag full: off to the chest" : chest ? "Got it all: off to the chest" : spot ? "Got it all: off to your place" : "Done: got everything you wanted");
    trip_mode(chest ? TO_CHEST : spot ? TO_SPOT : DONE);
    return 1;
}

static void site_end(uint8_t *self) {
    g_site.on = g_site.stay = g_site.shut = g_site.why = g_wish = g_surface = 0;
    g_haul.phase = HAUL_NOT;
    g_cover.shut = 0;
    if (g_dig.on && g_lp) dig_stop(PTR(g_lp, OFF_GAME_MODE));
    if (is_on(self)) trip_mode(MINING);
    else bot_stop(self);
}

static void site_done(uint8_t *self);
static void haul_new_way(int gentle) { trip_mode(TO_SITE); g_careful = gentle ? 2 : 0; g_haul.since = g_bot.now; }

/* Looks through everything around it for chests, a part in each tick. 1 = done. */
static int haul_look(void) {
    enum { WIDE = 64, HIGH = 28 };
    for (; g_haul.x <= WIDE; g_haul.x++, g_haul.z = -WIDE) for (; g_haul.z <= WIDE; g_haul.z++) {
        if (!in_time(6)) return 0;
        for (int y = -HIGH; y <= HIGH; y++) {
            Cell c = {g_haul.from.x + g_haul.x, g_haul.from.y + y, g_haul.from.z + g_haul.z};
            int known = look_now(c.x, c.y, c.z)->sign > 3 || g_haul.n >= HAUL_MOST;           /* 0 .. 3: chest, trapped chest, barrel, shulker box */
            if (whole(c.x - g_site.to.x) > 110 || whole(c.z - g_site.to.z) > 110) known = 1;
            for (int i = 0; i < g_haul.n && !known; i++) known = same_cell(g_haul.at[i], c);
            if (known) continue;
            g_haul.state[g_haul.n] = 0;
            g_haul.at[g_haul.n++] = c;
        }
    }
    return 1;
}
static void haul_look_again(void) { g_haul.phase = HAUL_LOOK; g_haul.from = g_bot.me; g_haul.x = g_haul.z = -64; g_haul.y = 0; g_haul.looks++; }

static void haul_end(uint8_t *self) {
    char words[80];
    int at;
    if (g_haul.opened) {
        at = append(words, 0, sizeof words, g_haul.full > 2 ? "Bag full: " : "Done: ");
        at = append_int(words, at, sizeof words, g_haul.opened); at = append(words, at, sizeof words, g_haul.opened == 1 ? " chest, " : " chests, ");
        at = append_int(words, at, sizeof words, g_haul.moved); append(words, at, sizeof words, g_haul.moved == 1 ? " thing taken" : " things taken");
    } else append(words, 0, sizeof words, g_haul.n ? "It could not get to the chests" : "You are there. No chests here");
    popup("Seed", words);
    log_line("loot: chests seen ", g_haul.n, " opened ", g_haul.opened);
    log_line("  things taken ", g_haul.moved, " looked around times ", g_haul.looks);
    site_done(self);
}

static void haul_tick(uint8_t *self, uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    Cell c = g_haul.at[g_haul.now];
    if (g_haul.phase == HAUL_LOOK) {
        stand();
        if (has(lp, MC_IN_WATER)) keep_level(box, g_bot.level);
        g_bot.status = "Looking for chests";
        if (!haul_look()) return;
        int best = -1, least = 1 << 30;
        for (int i = 0; i < g_haul.n; i++) {
            int far = whole(g_haul.at[i].x - g_bot.me.x) + whole(g_haul.at[i].z - g_bot.me.z) + 2 * whole(g_haul.at[i].y - g_bot.me.y);
            if (!g_haul.state[i] && far < least) { least = far; best = i; }
        }
        if (best < 0 || g_haul.full > 2) { haul_end(self); return; }
        g_haul.now = best;
        g_haul.rough = 0;
        haul_new_way(g_site.to.gentle);
        g_haul.phase = HAUL_GO;
        return;
    }
    if (g_haul.phase == HAUL_GO) {
        append(g_bot.name, 0, sizeof g_bot.name, "to a chest");
        Cell me = g_bot.me;
        int gone = !is_store(c), far = whole(c.x - me.x) + whole(c.z - me.z) + whole(c.y - me.y);
        g_surface = g_site.to.flat && top_from(c.x, c.z, c.y + 40, c.y - 1) <= c.y + 3;
        int r = gone || g_bot.now - g_haul.since > 700 + 8 * far || g_trip.fails > 1 ? -1 : travel(lp, gm, b, box, c, 2);
        if (!r) return;
        if (r < 0 && !gone && !g_haul.rough && g_site.to.gentle) { log_line("no open way to a chest, x ", c.x, ": through the wall, z ", c.z); g_haul.rough = 1; haul_new_way(0); return; }      /* no door leads there */
        g_haul.state[g_haul.now] = 1;
        if (r < 0) {
            log_line("cannot get to a chest, x ", c.x, " y ", c.y);
            dig_stop(gm);
            if (g_haul.looks > 60) haul_end(self); else haul_look_again();
            return;
        }
        g_haul.phase = HAUL_TAKE;
        log_line("at a chest, x ", c.x, " z ", c.z);
        g_haul.clicks = g_haul.next = g_haul.finished = 0; g_haul.screen = -100;
        g_haul.slots = 27;
        for (int i = 0; i < 4; i++) if (look(c.x, c.y, c.z)->sign < 2 && look(c.x + g_side[i][0], c.y, c.z + g_side[i][1])->sign == look(c.x, c.y, c.z)->sign) {      /* two in one: the other half is the same chest */
            Cell other = {c.x + g_side[i][0], c.y, c.z + g_side[i][1]};
            g_haul.slots = 54;
            for (int k = 0; k < g_haul.n; k++) if (same_cell(g_haul.at[k], other)) g_haul.state[k] = 1;
        }
        return;
    }
    /* open it, and wait until haul_screen has emptied it */
    int open = g_bot.now - g_haul.screen < 5;
    stand();
    if (g_dig.on) dig_stop(gm);
    g_bot.status = "Taking the loot";
    if (g_haul.finished || g_haul.clicks > 4) { if (!open) haul_look_again(); return; }
    float off = face(lp, (float)c.x + 0.5f, (float)c.y + 0.5f, (float)c.z + 0.5f);
    if (open || off > 10.0f || g_bot.now < g_haul.next) return;
    if (++g_haul.clicks > 4) { log_line("a chest does not open, x ", c.x, " y ", c.y); return; }
    g_haul.next = g_bot.now + 25;
    int32_t at[3] = {c.x, c.y, c.z};
    uint8_t side = g_bot.me.x > c.x ? 5 : g_bot.me.x < c.x ? 4 : g_bot.me.z > c.z ? 3 : g_bot.me.z < c.z ? 2 : 1;
    click_on(lp, gm, at, side, 0, 0);
}

#include "needs_26_71.h"

/* Its last pickaxe is gone, and there is stone ahead? */
static int pick_gone(uint8_t *lp) {
    SeedNeeds n;
    if (g_site.to.anyway || g_bot.now % 20 || g_dig.on || is_creative(lp) || pick_ready(lp)) return 0;
    way_count(lp, &g_site.to, &n);
    return n.dig > 8 ? n.dig : 0;
}

/* To a structure from the menu, and what is to do there. */
static void go_to_site(uint8_t *self, uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    Cell to = {g_site.to.x, g_site.to.y, g_site.to.z};
    int dx = whole(to.x - g_bot.me.x), dz = whole(to.z - g_bot.me.z), near_by = dx < 26 && dz < 26;
    g_surface = g_site.to.flat;
    if (g_bot.now - g_site.said > 200) { g_site.said = g_bot.now; log_line(g_bot.status ? g_bot.status : "?", g_bot.me.y, " high, blocks to go ", dx + dz); log_line("  x ", g_bot.me.x, " z ", g_bot.me.z); }
    if (g_site.to.flat) to.y = dx < 48 && dz < 48 ? ground_near(to.x, to.z) : g_bot.me.y;
    int dy = whole(to.y - g_bot.me.y), r = dx <= 6 && dz <= 6 && (g_site.to.flat || dy <= 8) ? 1 : 0;
    char words[96];
    if (g_site.stay) { shelter_tick(self, lp, gm, b, box); return; }
    if (g_haul.phase) { haul_tick(self, lp, gm, b, box); return; }
    if (g_site.why) {
        int is = why_tick(b, box, words, sizeof words);
        if (!is) return;
        if (is == 2) {                                                        /* through hard blocks, one after the other */
            log_line("a slow way through, steps ", b->steps, "", 0);
            g_trip.leg = 2; g_trip.last = g_bot.now; g_trip.best_at = g_bot.now; g_trip.turn = g_trip.fails = 0;
            g_bot.step = g_bot.stuck = 0; g_bot.near = 1e9f;
            g_site.hinted = 0;
            return;
        }
        append(g_site.hint, 0, sizeof g_site.hint, words);
        log_line(words[0] ? words : "no straight way, whatever it had: height", g_bot.me.y, "", 0);
        g_trip.leg = 0; g_trip.last = g_bot.now;                              /* now it looks for a way round */
        return;
    }
    if (!g_site.hinted && (g_trip.turn || g_trip.fails > 3) && has(lp, MC_ON_GROUND) && !g_dig.on) {      /* the first time the straight way fails */
        g_site.hinted = 1;
        why_begin(b, box, 1);
        return;
    }
    int left = pick_gone(lp);
    if (left) {
        int k = append(words, 0, sizeof words, "No pickaxe left: about ");
        k = append_int(words, k, sizeof words, left);
        append(words, k, sizeof words, " blocks are still to dig");
        popup("Seed", words);
        log_line("no pickaxe left, to dig ", left, "", 0);
        if (g_dig.on) dig_stop(gm);
        shelter_begin(2);
        return;
    }
    int at = append(g_bot.name, 0, sizeof g_bot.name, "to ");
    append(g_bot.name, at, sizeof g_bot.name, g_site.to.name);
    if (!r && g_site.hint[0] && g_bot.now - g_trip.best_at > 900) { log_line("no way round either, x ", g_bot.me.x, " z ", g_bot.me.z); r = -1; dig_stop(gm); }      /* it knows what is missing: no use in wandering about */
    if (!r) r = travel(lp, gm, b, box, to, 1);
    if (!r) return;
    if (g_site.to.loot && (r > 0 || near_by)) {
        log_line("at the structure, blocks away ", dx + dz, ", height ", g_bot.me.y);
        memset(&g_haul, 0, sizeof g_haul);
        dig_stop(gm);
        haul_look_again();
        return;
    }
    at = append(words, 0, sizeof words, r > 0 || near_by ? "You are there: " : "It cannot get to: ");
    append(words, at, sizeof words, g_site.to.name);
    if (r < 0 && !near_by) append(words, 0, sizeof words, g_site.hint[0] ? g_site.hint : "It found no way there, and more blocks or a better pickaxe would not change that");
    popup("Seed", words);
    log_line("the way to a structure ends, there: ", r > 0, " blocks away ", dx + dz);
    site_done(self);
}

static void trip_tick(uint8_t *self, uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    int r;
    g_bot.seen_on = g_bot.now;
    switch (g_trip.mode) {
    case TO_CHEST:
        append(g_bot.name, 0, sizeof g_bot.name, "to the chest");
        r = travel(lp, gm, b, box, g_place.chest, 1);
        if (r > 0) trip_mode(FILLING);
        else if (r < 0) { popup("XrayBot", "It cannot get to the chest"); after_chest(self, 0); }
        break;
    case FILLING:
        g_bot.state = WAIT;
        fill_chest(self, lp, gm, box);
        break;
    case TO_SPOT:
        append(g_bot.name, 0, sizeof g_bot.name, "to your place");
        r = travel(lp, gm, b, box, g_place.spot, 0);
        if (r) { popup("XrayBot", r > 0 ? "Done: it is where you wanted it" : "It cannot get to your place"); log_line("the end, there: ", r > 0, "", 0); trip_mode(DONE); }
        break;
    case TO_SITE:
        go_to_site(self, lp, gm, b, box);
        break;
    case BUILDING:
        build_tick(self, lp, gm, b, box);
        break;
    case GO_BACK:
        append(g_bot.name, 0, sizeof g_bot.name, "back to work");
        r = travel(lp, gm, b, box, g_trip.mine, 1);
        if (r) trip_mode(MINING);
        break;
    default:
        dig_stop(gm);
        stand();
        if (has(lp, MC_IN_WATER)) g_walk.jump = 1;
        g_bot.state = WAIT;
        g_bot.status = "Done";
    }
}

/* ---- on the screen ------------------------------------------------------------------------------------------------------ */

static int place_line(char *out, int at, int cap, const char *what, Cell c, uint8_t *lp) {
    float *me = (float *)PTR(lp, OFF_STATE);
    if (at) at = append(out, at, cap, "   ");
    at = place_text(out, at, cap, what, c);
    if (!readable(me, 36)) return at;
    float x = (float)c.x + 0.5f - me[0], y = (float)c.y - me[1] + 1.6f, z = (float)c.z + 0.5f - me[2];
    at = append(out, at, cap, " (");
    at = append_int(out, at, cap, (int)(root(x * x + y * y + z * z) + 0.5f));
    return append(out, at, cap, "m)");
}

/* "Diamond 23 of 64, Coal 5 of 128" */
static void goal_line(uint8_t *self, char *out, int cap) {
    int at = 0;
    out[0] = 0;
    for (int i = 0; i < W_XRAY && at < cap - 36; i++) {
        if (!U8(self, XB_ORES + i) || !stacks_of(self, i)) continue;
        char name[24];
        pretty(name, sizeof name, g_ores[i], length(g_ores[i]) - (i == W_DEBRIS ? 0 : 4));
        if (at) at = append(out, at, cap, ", ");
        at = append(out, at, cap, name);
        at = append(out, at, cap, " ");
        at = append_int(out, at, cap, g_trip.have[i] + g_trip.put[i]);
        at = append(out, at, cap, " of ");
        at = append_int(out, at, cap, stacks_of(self, i) * 64);
    }
}

/* A box through all walls and a beam above it, so that it is found from afar. */
static void mark(Cell c, int filled) {
    float a[3] = {(float)c.x + 0.5f, (float)c.y + 1.0f, (float)c.z + 0.5f}, b[3] = {a[0], a[1] + 48.0f, a[2]};
    box3(c, 0, -0.02f);
    if (filled) box3(c, 1, 0.05f);
    line3(a, b);
}

static void places_world(uint8_t *self, uint8_t *lp) {
    Cell c;
    int aim = g_pick.on && g_brain && blocks_open(lp, &g_blocks) ? pick_aim(lp, &c) : 0;
    if (U8(self, XB_PLACES) || g_pick.on) {
        if (g_place.has_spot) { ink(0.25f, 0.95f, 0.45f, 0.6f); mark(g_place.spot, 0); }
        if (g_place.has_chest) { ink(1.0f, 0.78f, 0.2f, 0.6f); mark(g_place.chest, 0); }
    }
    if (!aim) return;
    if (aim < 0) ink(1.0f, 0.25f, 0.25f, 0.45f);                             /* not a chest */
    else if (g_pick.on == 1) ink(0.25f, 0.95f, 0.45f, 0.45f);
    else ink(1.0f, 0.78f, 0.2f, 0.45f);
    mark(c, 1);
}

/* The card while you pick, in the middle of the screen. */
static void pick_draw(uint8_t *lp, float w, float h) {
    char first[64], second[96];
    Cell c;
    int aim = pick_aim(lp, &c);
    append(first, 0, sizeof first, g_pick.on == 1 ? "Click where the bot should end up" : "Click the chest it should fill");
    if (aim > 0) place_text(second, 0, sizeof second, g_pick.on == 1 ? "Here: " : "This one: ", c);
    else append(second, 0, sizeof second, aim < 0 ? "This is no chest, barrel or shulker box" : "Aim at a block close to you");
    float a = text_width(first, 0.95f), b = text_width(second, 0.75f), wide = (a > b ? a : b) + 16.0f, tall = text_height(0.95f) + text_height(0.75f) + 10.0f, x = (w - wide) * 0.5f, y = h * 0.62f;
    draw_begin();
    card(x, y, x + wide, y + tall);
    draw_end();
    text(x + 8.0f, y + 3.0f, first, 0.95f, INK);
    text(x + 8.0f, y + 5.0f + text_height(0.95f), second, 0.75f, aim < 0 ? RED : GREY);
    flush();
}
