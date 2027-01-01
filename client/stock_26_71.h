/*
 * "Get it all": in Creative, in a world of your own, the whole lot for a build comes into your bag. When that is too small for it, the
 * bot puts chests down beside the build and fills them: as many as the build really takes, a few to spare and something to climb on. Then it can be built
 * in Survival too. Part of build_26_71.h.
 */
static struct { int on, boxes, since, most[BF_ITEMS], spare[BF_ITEMS]; const char *climb; int climbs; uint64_t ours; } g_stock;      /* on: 1 = about to start, 2 = at it; spare: a few more than the plan says, some get lost; climb, climbs: what it gets besides to climb on, and how much; ours: places of the bag it has filled */

static void stock_begin(int on) {
    memset(&g_stock, 0, sizeof g_stock);
    g_stock.on = on;
    g_store.phase = STORE_NOT; g_store.give = 0;
    g_store.failed = g_store.stows = g_store.stow = g_store.stow_told = g_store.spot_no = g_store.full_told = 0;
}
static int plan_has(const char *s) { for (int i = 0; i < g_bp.f.items; i++) if (item_fits(g_bp.f.item[i].name, s, length(s))) return 1; return 0; }
static int stack_most(uint8_t *lp, const char *want) {
    typedef uint8_t (*most_fn)(void *);
    static uint8_t box[STACK_ROOM] __attribute__((aligned(16)));
    uint8_t *from = creative_find(lp, want);
    if (!from) return 0;
    stack_make(box, from);
    int most = ((most_fn)(game_base() + ROOMY(MC_MAX_STACK)))(box);
    stack_end(box);
    return most > 0 ? most : 1;
}
/* So much of it is neither in the bag nor in a chest yet. */
static int stock_short(uint8_t *lp, Hotbar *h, int i) {
    const BuildItem *it = &g_bp.f.item[i];
    int n = g_stock.most[i] ? it->need + g_stock.spare[i] - carried(h, it->name) - store_count(lp, it->name) : 0;
    return n > 0 ? n : 0;
}
/* What comes next, and how much of it; 0 = it has everything. */
static const char *stock_next(uint8_t *lp, Hotbar *h, int *row, int *more) {
    for (; *row < g_bp.f.items; ++*row) if ((*more = stock_short(lp, h, *row))) return g_bp.f.item[*row].name;
    *more = g_stock.climb ? g_stock.climbs - carried(h, g_stock.climb) - store_count(lp, g_stock.climb) : 0;
    return *more > 0 ? g_stock.climb : 0;
}
static void stock_end(const char *say) {
    for (int i = 0; i < g_bp.f.items; i++) if (!g_stock.most[i] && g_bp.f.item[i].need > g_bp.f.item[i].have) {      /* nobody can have that in Creative */
        char name[34], words[96];
        pretty(name, sizeof name, g_bp.f.item[i].name, length(g_bp.f.item[i].name));
        int at = append(words, 0, sizeof words, "Got all but this, it is not in Creative: ");
        append(words, at, sizeof words, name);
        build_end(words);
        return;
    }
    build_end(say);
}
static void stock_some(uint8_t *lp) {
    BuildFacts *f = &g_bp.f;
    Hotbar h;
    stand();
    g_bot.status = "Getting everything";
    if (!f->makes) { build_end("That works only in Creative, in a world of your own"); return; }
    if (g_bp.passes < 1 || !hotbar(lp, &h)) return;
    if (g_store.failed >= 3) { stock_end("It could not put all of it into chests: there is no good place beside the build"); return; }
    if (g_stock.on == 1) {
        int stacks = 0, room = 0;
        for (int i = 0; i < f->items; i++) {
            g_stock.most[i] = stack_most(lp, f->item[i].name);
            int need = f->item[i].need;
            g_stock.spare[i] = g_stock.most[i] > 1 && need > 7 ? 1 + need / 16 : 0;
            if (g_stock.most[i]) stacks += (stock_short(lp, &h, i) + g_stock.most[i] - 1) / g_stock.most[i];
        }
        if (!stacks) { stock_end("You have all of it already"); return; }
        static const char soil[3][12] = {"dirt", "cobblestone", "netherrack"};
        for (int i = 2; i >= 0; i--) if (!plan_has(soil[i]) && creative_find(lp, soil[i])) g_stock.climb = soil[i];
        int high = 1 + f->total / 400;                                       /* stacks of it: a big build takes more */
        g_stock.climbs = 64 * (high > 6 ? 6 : high);
        if (g_stock.climb) stacks += g_stock.climbs / 64;
        for (int i = 0; i < 36; i++) room += !item_of(stack_in(&h, i));
        g_stock.boxes = stacks > room;
        g_stock.on = 2;
        log_line("gets everything, stacks ", stacks, ", room in the bag ", room);
    }
    int given = 0, next = 0, more = 0, bare = 0, free_ = 0;
    const char *name = 0;
    for (int i = 0; i < 36; i++) if (!item_of(stack_in(&h, i))) g_stock.ours &= ~(1ull << i);
    for (int k = 0; k < 36 && given < 9; k++) {
        int slot = k;
        if (item_of(stack_in(&h, slot))) continue;
        free_++;
        if (!(name = stock_next(lp, &h, &next, &more))) break;
        if ((slot = hand_add(lp, &h, name, &more)) < 0) { if (next < f->items) g_stock.most[next] = 0; else g_stock.climb = 0; continue; }
        g_stock.ours |= 1ull << slot;
        given++;
    }
    if (given) { g_stock.since = g_bot.now; return; }
    name = stock_next(lp, &h, &next, &more);
    if (!g_stock.boxes) { stock_end(name ? "Your bag is full: put away what this build does not need" : "All of it is in your bag"); return; }
    if (g_stock.ours) {
        for (int i = 0; i < 36; i++) bare |= g_stock.ours >> i & 1 && stack_bare(stack_in(&h, i));
        if (bare && g_bot.now - g_stock.since < 400) return;                  /* until the server has given them its numbers: before that none of them can be moved */
        if (bare || !store_give(lp, g_stock.ours)) stock_end("It could not put all of it into chests: there is no good place beside the build");
        return;
    }
    if (!name) { stock_end("All of it is in the chests beside the build"); return; }
    if (free_ || !store_stow(lp, &h)) stock_end("Your bag is full: put away what this build does not need");
}
