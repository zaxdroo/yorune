/*
 * Chests with the materials for a build. You pick them by opening them once; from then on what lies in them counts as
 * if you carried it, and the bot goes there and takes it in parts as large as the bag has room for. Part of build_26_71.h.
 * What is in a chest only its open screen tells, so that is read each time one of them is open, whoever opened it.
 */
#define STORES      24
#define STORE_KINDS 54
typedef struct { Cell at; int dim, slots, kinds, used, ours; int64_t bad; struct { char name[34]; int16_t n; } has[STORE_KINDS]; } Store;      /* used: places taken; ours: the bot put it there; bad: until then it does not count, the bot could not get to it */
enum { STORE_NOT, STORE_GO, STORE_TAKE, STORE_SPOT, STORE_LAY };                /* the last two: off to where a new chest goes, putting it down */
static struct {
    Store *all;
    uint8_t *level;                                                           /* the world they are in */
    Cell aimed;
    int64_t clicked, seen, opened, read, since, sent_at, next_at;             /* times: you clicked on `aimed`, a chest's screen was there, it came up, it was read */
    int n, phase, now, pass, clicks, next, finished, sent, stuck, moves, full_told, which, added;
    uint32_t looked_like;
    char item[34];
    uint64_t give;                                                            /* places of the bag that go into the chest, a bit for each. 0: it takes things out */
    Cell spot, no_spot[8];
    int spot_no, failed, lays, lay_next, inside, got, tight, stow, stows, stow_told;          /* no_spot: where it did not work; failed: chests that were no use; stow: these are your own things; tight: it has put something back to make room, so it takes only what comes up next */
} g_store;

static int store_find(Cell c, int dim) { for (int i = 0; i < g_store.n; i++) if (same_cell(g_store.all[i].at, c) && g_store.all[i].dim == dim) return i; return -1; }
/* The other half of a double chest. */
static int store_twin(Cell c, Cell *other) {
    for (int i = 0; i < 4; i++) {
        Known *k = look(c.x, c.y, c.z), *o = look(c.x + g_side[i][0], c.y, c.z + g_side[i][1]);
        if (k->sign < 2 && o->sign == k->sign) { other->x = c.x + g_side[i][0]; other->y = c.y; other->z = c.z + g_side[i][1]; return 1; }
    }
    return 0;
}
static int store_counts(const Store *s, uint8_t *lp) { return s->dim == which_dimension(lp) && s->bad < now_ms(); }
static int store_has(const Store *s, const char *want) { int n = 0; for (int i = 0; i < s->kinds; i++) if (item_fits(want, s->has[i].name, length(s->has[i].name))) n += s->has[i].n; return n; }
static int store_count(uint8_t *lp, const char *want) { int n = 0; for (int i = 0; i < g_store.n; i++) if (store_counts(&g_store.all[i], lp)) n += store_has(&g_store.all[i], want); return n; }
static void store_forget(void) { g_store.n = g_store.phase = 0; g_store.give = 0; g_bp.f.chests = g_bp.f.picking = 0; }

static int store_new(Cell c, int dim) {
    typedef void *(*new_fn)(uint64_t);
    if (!g_store.all) g_store.all = CALL(new_fn, RVA_OPERATOR_NEW)(sizeof(Store) * STORES);
    if (!g_store.all || g_store.n >= STORES) return -1;
    Store *s = &g_store.all[g_store.n];
    memset(s, 0, sizeof *s);
    s->at = c; s->dim = dim; s->slots = 27;
    return g_store.n++;
}

/* Every tick, while no screen is open: which chest do you click on? And is each of them still there? */
static void store_watch(uint8_t *lp) {
    uint8_t *hit;
    if (g_store.level != PTR(lp, OFF_LEVEL)) { if (g_store.level) store_forget(); g_store.level = PTR(lp, OFF_LEVEL); }      /* another world */
    if (!g_bp.f.picking && !g_store.n) return;
    if (keys_usable() && right_held() && looking_at(lp, &hit) == 0) {
        Cell c = {I32(hit, 0x20), I32(hit, 0x24), I32(hit, 0x28)};
        if (is_store(c)) { g_store.aimed = c; g_store.clicked = now_ms(); }
    }
    static int turn;
    if (g_store.n && ++turn % 20 == 0) {
        int i = turn / 20 % g_store.n;
        Cell c = g_store.all[i].at;
        if (g_store.all[i].dim == which_dimension(lp) && !is_store(c) && look_now(c.x, -64, c.z)->kind == HARD) { g_store.all[i] = g_store.all[--g_store.n]; g_store.phase = 0; }      /* somebody broke it. The bedrock: that part of the world is there */
    }
    g_bp.f.chests = g_store.n;
}

typedef uint8_t *(*chest_fn)(void *, const Str *, int);
typedef void (*chest_put_fn)(void *, uint32_t, const Str *, int);
static uint8_t *store_slot(void *screen, int i) {
    Str area;
    make_str(&area, "container_items");
    uint8_t *stack = ((chest_fn)(game_base() + ROOMY(MC_GET_SLOT)))(screen, &area, i);
    return readable(stack, 0x28) ? stack : 0;
}
static void store_read(Store *s, void *screen) {
    s->kinds = s->used = 0;
    for (int i = 0; i < s->slots; i++) {
        uint8_t *stack = store_slot(screen, i);
        uint64_t n;
        const char *name = stack ? plain_name(item_of(stack), &n) : 0;
        if (!name) continue;
        s->used++;
        int k = 0;
        while (k < s->kinds && !is_word(name, n, s->has[k].name)) k++;
        if (k == s->kinds) {
            if (k >= STORE_KINDS) continue;
            s->kinds++; s->has[k].n = 0;
            int at = 0;
            while (at < (int)n && at < 33) { s->has[k].name[at] = name[at]; at++; }
            s->has[k].name[at] = 0;
        }
        s->has[k].n += U8(stack, 0x22);
    }
}
/* Things of the build that lie in it. */
static int store_useful(const Store *s) {
    int n = 0;
    if (g_bp.p && g_bp.p->kinds) for (int i = 0; i < g_bp.f.items; i++) n += store_has(s, g_bp.f.item[i].name);
    return n;
}

static int store_hotbar(uint8_t *lp, Hotbar *h) {                              /* like hotbar(), but also while a chest is open */
    h->supplies = PTR(lp, OFF_SUPPLIES);
    if (!readable(h->supplies, 0xC0)) return 0;
    h->container = PTR(h->supplies, 0xB8);
    return readable(h->container, 8) && readable(*(void **)h->container, 0x40);
}
static int carried(Hotbar *h, const char *want) {
    int have = 0;
    for (int i = 0; i < 36; i++) { uint64_t n; uint8_t *stack = stack_in(h, i); const char *s = plain_name(item_of(stack), &n); if (s && item_fits(want, s, n)) have += U8(stack, 0x22); }
    return have;
}
static int climbs(const char *s, uint64_t n) { return listed(LIST_BLOCKS, s, n) && !plan_needs(s, n); }

/* The bot has the chest open: what does it take next? First a stack of everything that comes up soon, then one of all the rest, then more. Gives its place, or -1. */
static int store_choose(void *screen, Hotbar *h, const Store *s, int room) {
    BuildFacts *f = &g_bp.f;
    for (; g_store.pass < 4; g_store.pass++) for (int i = 0; i < s->slots; i++) {
        uint64_t n;
        uint8_t *stack = store_slot(screen, i);
        const char *name = stack ? plain_name(item_of(stack), &n) : 0;
        if (!name) continue;
        if (g_store.pass == 0) { if (item_fits(g_store.item, name, n) && !carried(h, g_store.item)) return i; continue; }
        if (room < (g_store.pass == 3 ? 4 : 2)) return -1;
        for (int k = 0; k < f->items; k++) {
            if (!item_fits(f->item[k].name, name, n)) continue;
            int have = carried(h, f->item[k].name), soon = g_store.pass > 1 && !g_store.tight;
            for (int w = 0; w < g_job.wants; w++) soon |= text_is(g_job.want[w], f->item[k].name);
            if (soon && have < f->item[k].need && (g_store.pass == 3 ? f->item[k].name[0] != '*' : !have)) return i;
        }
    }
    return -1;
}
/* What it dug up on the way goes into the chest when there is no room left; the biggest stack stays to climb on. Gives the place in the bag, or -1. */
static int store_surplus(Hotbar *h) {
    int keep = -1, most = 0, other = -1;
    for (int i = 0; i < 36; i++) {
        uint64_t n;
        uint8_t *stack = stack_in(h, i);
        const char *s = plain_name(item_of(stack), &n);
        if (!s || !climbs(s, n) || item_fits(g_store.item, s, n)) continue;
        int needed = 0;                                                       /* the build takes that too: what it has just taken out does not go back in */
        for (int k = 0; k < g_bp.f.items && !needed; k++) { const BuildItem *it = &g_bp.f.item[k]; needed = it->need > 0 && item_fits(it->name, s, n) && carried(h, it->name) - U8(stack, 0x22) < it->need; }
        if (needed) continue;
        if (U8(stack, 0x22) > most) { if (keep >= 0) other = keep; keep = i; most = U8(stack, 0x22); } else other = i;
    }
    return other;
}

/* Still no room: something the build takes later goes back, for now. */
static int store_later(Hotbar *h) {
    for (int i = 35; i >= 0; i--) {
        uint64_t n;
        const char *s = plain_name(item_of(stack_in(h, i)), &n);
        if (!s || wished(s, n) || item_fits(g_store.item, s, n) || is_tool(s, n)) continue;
        for (int k = 0; k < g_bp.f.items; k++) if (item_fits(g_bp.f.item[k].name, s, n)) return i;
    }
    return -1;
}

/* The game calls this with every picture while a chest, or any other such screen, is open. 1 = the bot is at work in there. */
static int store_screen(uint8_t *lp, void *screen) {
    typedef void (*exit_fn)(void *);
    uint32_t get = ROOMY(MC_GET_SLOT), put = ROOMY(MC_AUTO_PLACE);
    int64_t clock = now_ms();
    int mine = g_bp.on && g_store.phase == STORE_TAKE;
    if (!get || !put || (!mine && !g_bp.f.picking && !g_store.n)) return 0;
    if (clock - g_store.seen > 400) {                                         /* it has just come up */
        g_store.opened = clock; g_store.read = 0; g_store.which = -1; g_store.added = 0;
        if (mine) g_store.which = g_store.now;
        else if (clock - g_store.clicked < 2500) {
            Cell c = g_store.aimed, twin;
            int dim = which_dimension(lp), i = store_find(c, dim), two = store_twin(c, &twin);
            if (i < 0 && two) i = store_find(twin, dim);
            if (i < 0 && g_bp.f.picking) { i = store_new(c, dim); g_store.added = i >= 0; }
            if (i >= 0) { g_store.all[i].slots = two ? 54 : 27; g_store.all[i].bad = 0; }
            g_store.which = i;
        }
        g_store.clicked = 0;
    }
    g_store.seen = clock;
    if (g_store.which < 0 || g_store.which >= g_store.n || clock - g_store.opened < 350) return mine;      /* what is in it may still be on its way */
    Store *s = &g_store.all[g_store.which];
    if (!mine) {
        if (clock - g_store.read < 250) return 0;
        g_store.read = clock;
        store_read(s, screen);
        if (g_store.added) {
            char words[80];
            int n = store_useful(s), at = append(words, 0, sizeof words, "Chest added: ");
            g_store.added = 0;
            if (n) { at = append_int(words, at, sizeof words, n); append(words, at, sizeof words, " things for this build"); }
            else append(words, at, sizeof words, "nothing for this build in it");
            popup("Build", words);
            log_line("a chest is picked, things for the build ", n, "", 0);
        }
        return 0;
    }
    Hotbar h;
    if (g_store.finished || !store_hotbar(lp, &h)) return 1;
    uint32_t look_ = bag_look(&h);
    if (g_store.sent) {
        if (look_ != g_store.looked_like) { g_store.sent = 0; g_store.moves++; g_store.stuck = 0; g_store.next_at = clock + 120; }
        else if (clock - g_store.sent_at > 1200) { g_store.sent = 0; g_store.stuck++; }
        return 1;
    }
    if (clock < g_store.next_at) return 1;
    int room = 0;
    for (int i = 0; i < 36; i++) room += !item_of(stack_in(&h, i));
    if (g_store.give) {                                                       /* out of the bag, into the chest */
        Str area;
        int i = 0;
        while (i < 36 && !(g_store.give >> i & 1 && item_of(stack_in(&h, i)))) i++;
        if (i < 36 && g_store.stuck < 3 && g_store.moves < 60) {
            make_str(&area, i < 9 ? "hotbar_items" : "inventory_items");
            g_store.sent = 1; g_store.sent_at = clock; g_store.looked_like = look_;
            ((chest_put_fn)(game_base() + put))(screen, 0x7FFFFFFFu, &area, i < 9 ? i : i - 9);
            return 1;
        }
        if (clock < g_store.next_at + 250) return 1;                          /* until the last one shows in there */
        store_read(s, screen);
        if (i < 36) { if (s->used < s->slots) { s->bad = clock + 60000; g_store.failed++; } else if (!g_store.moves) g_store.failed++; }      /* it takes no more, and it is not full */
        log_line("chest: put in ", g_store.moves, ", places taken ", s->used);
        g_store.give = 0;
        g_store.finished = 1;
        (*(exit_fn **)screen)[VT_SCREEN_EXIT / 8](screen);
        return 1;
    }
    if (g_store.stuck < 3 && g_store.moves < 60) {
        Str area;
        int space = 0;
        for (int k = 0; k < s->slots && !space && room < 3; k++) { uint8_t *in = store_slot(screen, k); space = !in || !item_of(in); }
        int i = space ? store_surplus(&h) : -1;                               /* a chest that is full takes nothing */
        if (space && i < 0 && (i = store_later(&h)) >= 0) g_store.tight = 1;
        if (i >= 0) { make_str(&area, i < 9 ? "hotbar_items" : "inventory_items"); if (i >= 9) i -= 9; }
        else if (room && (i = store_choose(screen, &h, s, room)) >= 0) make_str(&area, "container_items");
        if (i >= 0) {
            g_store.sent = 1; g_store.sent_at = clock; g_store.looked_like = look_;
            ((chest_put_fn)(game_base() + put))(screen, 0x7FFFFFFFu, &area, i);
            return 1;
        }
    }
    store_read(s, screen);
    if (!g_store.moves) {                                                     /* not again at once: it would go on like that for ever */
        s->bad = clock + 20000;
        if (!room && !g_store.full_told) popup("Build", "Your bag is full: put away what this build does not need");
        g_store.full_told = 1;
    }
    log_line("chest: moves ", g_store.moves, ", room left ", room);
    g_store.finished = 1;
    (*(exit_fn **)screen)[VT_SCREEN_EXIT / 8](screen);
    return 1;
}

/* Is that in one of the chests? Then off to the nearest one. */
static int store_try(uint8_t *lp, const char *item) {
    Hotbar h;
    if (!hotbar(lp, &h) || find_item(&h, item, 0, 36) >= 0) return 0;         /* it has some: getting more does not help */
    int best = -1, least = 1 << 30;
    for (int i = 0; i < g_store.n; i++) {
        Store *s = &g_store.all[i];
        int far = far_from_me(s->at);
        if (store_counts(s, lp) && store_has(s, item) && far < least) { least = far; best = i; }
    }
    if (best < 0) return 0;
    append(g_store.item, 0, sizeof g_store.item, item);
    g_store.now = best; g_store.phase = STORE_GO; g_store.give = 0; g_store.since = now_ms();
    trip_mode(BUILDING);
    log_line("off to a chest, x ", g_store.all[best].at.x, " z ", g_store.all[best].at.z);
    return 1;
}
static void store_bad(const char *say) {
    Store *s = &g_store.all[g_store.now];
    s->bad = now_ms() + 90000;
    g_store.phase = STORE_NOT;
    if (g_store.give) g_store.failed++;
    g_store.give = 0;
    log_line("a chest is no use for now, x ", s->at.x, " z ", s->at.z);
    popup("Build", say);
    trip_mode(BUILDING);
}

/* ---- a chest of its own, for what the bag has no room for: only in Creative in a world of your own, where things come from nowhere ---- */

static int chest_fits(uint8_t *lp, int x, int y, int z) {                     /* can one stand there, and does it open, and can one get at it? */
    static const int8_t way[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    Cell c = {x, y, z}, under = {x, y - 1, z};
    int beside = 0;
    if (look(x, y, z)->kind != AIR || look(x, y + 1, z)->kind != AIR || !(look(x, y - 1, z)->flags & IS_PLAIN) || same_cell(c, g_bot.me)) return 0;
    if (leans(under) != 2 || is_store(under) || is_helper(under)) return 0;
    for (int i = 0; i < 4; i++) {
        int a = x + way[i][0], b = z + way[i][1];
        Cell next = {a, y, b};
        if (is_store(next)) return 0;                                         /* they would become one double chest */
        beside += open_cell(look(a, y, b)) && open_cell(look(a, y + 1, b)) && holds(look(a, y - 1, b));
    }
    for (int i = 0; i < 8 && i < g_store.spot_no; i++) if (same_cell(g_store.no_spot[i], c)) return 0;
    return beside && !stands_in(lp, c);
}
/* Beside the build, never over or under it: near where the bot is, and in a row with the one before. */
static int chest_spot(uint8_t *lp, Cell *out) {
    Cell me = g_bot.me;
    int x0 = g_bp.at.x - 2, x1 = g_bp.at.x + g_bp.w + 1, z0 = g_bp.at.z - 2, z1 = g_bp.at.z + g_bp.d + 1, dim = which_dimension(lp);
    for (int pass = 0; pass < 2; pass++) {
        Cell mid = me;
        int least = 1 << 30;
        if (!pass) {                                                          /* the nearest point around the build */
            if (mid.x < x0) mid.x = x0; else if (mid.x > x1) mid.x = x1;
            if (mid.z < z0) mid.z = z0; else if (mid.z > z1) mid.z = z1;
            if (mid.x > x0 && mid.x < x1 && mid.z > z0 && mid.z < z1) {
                int a = mid.x - x0, b = x1 - mid.x, c = mid.z - z0, d = z1 - mid.z;
                if (a <= b && a <= c && a <= d) mid.x = x0; else if (b <= c && b <= d) mid.x = x1; else if (c <= d) mid.z = z0; else mid.z = z1;
            }
            mid.y = g_bp.at.y + g_bp.p->sink;
        }
        for (int x = mid.x - 12; x <= mid.x + 12; x++) for (int z = mid.z - 12; z <= mid.z + 12; z++) {
            if (x >= x0 + 1 && x <= x1 - 1 && z >= z0 + 1 && z <= z1 - 1) continue;      /* the build, and one around it */
            for (int y = mid.y + 8; y >= mid.y - 8; y--) {
                if (look(x, y, z)->kind != AIR || look(x, y - 1, z)->kind == AIR) continue;
                if (!chest_fits(lp, x, y, z)) break;
                int far = (whole(x - mid.x) + whole(z - mid.z)) * 2 + whole(y - mid.y) * 3;
                for (int i = 0; i < g_store.n; i++) {
                    Cell o = g_store.all[i].at;
                    if (g_store.all[i].ours && g_store.all[i].dim == dim && o.y == y && whole(o.x - x) + whole(o.z - z) == 2 && (o.x == x || o.z == z)) { far -= 12; break; }
                }
                if (far < least) { least = far; out->x = x; out->y = y; out->z = z; }
                break;
            }
        }
        if (least < 1 << 30) return 1;
    }
    return 0;
}
/* These places of the bag go into a chest: one of its own that still has room, or a new one. 1 = it is on its way. */
static int store_give(uint8_t *lp, uint64_t give) {
    int n = 0, best = -1, least = 1 << 30;
    for (int i = 0; i < 36; i++) n += give >> i & 1;
    for (int i = 0; i < g_store.n; i++) {
        Store *s = &g_store.all[i];
        int far = far_from_me(s->at);
        if (s->ours && store_counts(s, lp) && s->slots - s->used >= n + 3 && far < least) { least = far; best = i; }
    }
    g_store.give = give;
    g_store.since = now_ms();
    if (best >= 0) { g_store.now = best; g_store.phase = STORE_GO; }
    else if (g_store.n < STORES && creative_find(lp, "chest") && chest_spot(lp, &g_store.spot)) { g_store.phase = STORE_SPOT; g_store.lays = g_store.got = g_store.lay_next = g_store.inside = 0; }
    else { g_store.give = 0; return 0; }
    job_over(0);                                                              /* whatever it was at comes up again */
    g_job.free = 0;
    trip_mode(BUILDING);
    return 1;
}
static void chest_gives_up(uint8_t *lp) {                                     /* not there: somewhere else */
    log_line("a chest cannot go there, x ", g_store.spot.x, " z ", g_store.spot.z);
    g_store.no_spot[g_store.spot_no++ & 7] = g_store.spot;
    g_store.lays = g_store.got = g_store.lay_next = g_store.inside = 0;
    g_store.phase = STORE_SPOT;
    trip_mode(BUILDING);
    g_store.since = now_ms();
    if (g_store.spot_no < 6 && chest_spot(lp, &g_store.spot)) return;
    g_store.phase = STORE_NOT; g_store.give = 0; g_store.failed = 3;
}
/* A chest for the hotbar. With a bag full to the last place one thing makes way for a moment. */
static int chest_hand(uint8_t *lp, Hotbar *h) {
    int r = supply(lp, h, "chest");
    if (r || !hand_free() || g_aside.on) return r || !hand_free();
    int to = -1;
    for (int odd = 0; odd < 2 && to < 0; odd++) for (int i = 8; i >= 0 && to < 0; i--) if (odd || !PTR(stack_in(h, i), 0x10)) to = i;
    hand_begin(); hand_op(H_KEEP, to, to, 0); g_hand.moving = 1 << to;
    return hand_go(h);
}
static void chest_lay(uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    Cell c = g_store.spot, under = {c.x, c.y - 1, c.z};
    Hotbar h;
    g_bot.status = "Putting a chest down";
    if (is_store(c)) {
        int i = store_find(c, which_dimension(lp));
        if (i < 0) i = store_new(c, which_dimension(lp));
        if (i < 0) { g_store.phase = STORE_NOT; g_store.give = 0; g_store.failed = 3; return; }
        g_store.all[i].ours = 1;
        g_store.now = i; g_store.phase = STORE_GO; g_store.since = now_ms();
        log_line("puts a chest down, x ", c.x, " z ", c.z);
        trip_mode(BUILDING);
        return;
    }
    if (g_store.phase == STORE_SPOT) {
        int r = !chest_fits(lp, c.x, c.y, c.z) || g_trip.fails > 2 || now_ms() - g_store.since > 90000 ? -1 : travel(lp, gm, b, box, c, 3);
        if (!r) return;
        if (r < 0) { dig_stop(gm); chest_gives_up(lp); return; }
        g_store.phase = STORE_LAY;
    }
    stand();
    if (g_dig.on) dig_stop(gm);
    if (body_in(box, c)) { if (++g_store.inside > 60) chest_gives_up(lp); else walk_to(box, g_bot.me); return; }
    if (!hotbar(lp, &h)) return;
    int slot = find_item(&h, "chest", 0, 9);
    if (slot < 0) {
        if (!g_store.got) g_store.got = g_bot.now;
        if (hand_moving(&h)) return;
        if (g_bot.now - g_store.got > 100 || !chest_hand(lp, &h)) chest_gives_up(lp);
        return;
    }
    if (hand_moving(&h)) return;
    if (I32(h.supplies, 0x10) != slot) { select_slot(&h, slot); if (g_store.lay_next < g_bot.now + 3) g_store.lay_next = g_bot.now + 3; }
    float off = face(lp, (float)c.x + 0.5f, (float)c.y, (float)c.z + 0.5f);
    if (off > 10.0f || g_bot.now < g_store.lay_next) return;
    if (++g_store.lays > 5) { chest_gives_up(lp); return; }
    g_store.lay_next = g_bot.now + 12 + g_slowest;
    int32_t at[3] = {under.x, under.y, under.z};
    click_on(lp, gm, at, 1, 0, 0);
}
/* The bag is full of things this build does not need: some of them go into a chest beside it. Tools, food and the hotbar stay. */
static int store_stow(uint8_t *lp, Hotbar *h) {
    uint64_t give = 0;
    int n = 0;
    if (g_store.stows >= 6 || g_store.failed >= 3) return 0;
    for (int i = 35; i >= 9 && n < 12; i--) {
        uint64_t k;
        uint8_t *stack = stack_in(h, i);
        const char *s = plain_name(item_of(stack), &k);
        int ours = !s || stack_bare(stack) || is_tool(s, k);
        for (int j = 0; j < g_bp.f.items && !ours; j++) ours = item_fits(g_bp.f.item[j].name, s, k);
        if (!ours) { give |= 1ull << i; n++; }
    }
    if (!n || !store_give(lp, give)) return 0;
    g_store.stows++; g_store.stow = 1;
    return 1;
}

/* 1 = it is on its way to a chest, or in one. */
static int store_tick(uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    if (g_store.phase >= STORE_SPOT) { chest_lay(lp, gm, b, box); return 1; }
    if (!g_store.phase || g_store.now >= g_store.n) { g_store.phase = STORE_NOT; g_store.give = 0; return 0; }
    Cell c = g_store.all[g_store.now].at;
    int64_t clock = now_ms();
    if (far_from_me(c) < 10 && !is_store(c)) { g_store.all[g_store.now] = g_store.all[--g_store.n]; g_store.phase = STORE_NOT; g_store.give = 0; log_line("a chest is gone, x ", c.x, " z ", c.z); trip_mode(BUILDING); return 1; }
    if (g_store.phase == STORE_GO) {
        g_bot.status = "Off to a chest";
        int r = g_trip.fails > 2 || clock - g_store.since > 90000 ? -1 : travel(lp, gm, b, box, c, 2);
        if (!r) return 1;
        if (r < 0) { dig_stop(gm); store_bad("It cannot get to one of the chests"); return 1; }
        g_store.phase = STORE_TAKE;
        g_store.clicks = g_store.next = g_store.finished = g_store.sent = g_store.stuck = g_store.moves = g_store.pass = g_store.tight = 0;
        if (!g_store.give) bag_wishes(lp, g_store.item);
        return 1;
    }
    int open = clock - g_store.seen < 250;
    stand();
    if (g_dig.on) dig_stop(gm);
    g_bot.status = g_store.give ? "Putting things into the chest" : "Taking blocks out of the chest";
    if (g_store.finished) { if (!open) {
        if (g_store.stow && !g_store.stow_told && g_store.moves) { g_store.stow_told = 1; popup("Build", "Your bag was full: some of your things are in the chest beside the build"); }
        g_store.stow = 0; g_store.phase = STORE_NOT; g_job.wait = 6; g_bp.scan = 0; trip_mode(BUILDING); if (g_job.phase != P_PICK) g_job.phase = P_GO; } return 1; }
    float off = face(lp, (float)c.x + 0.5f, (float)c.y + 0.5f, (float)c.z + 0.5f);
    if (open || off > 10.0f || g_bot.now < g_store.next) return 1;
    if (++g_store.clicks > 4) { store_bad("One of the chests does not open"); return 1; }
    g_store.next = g_bot.now + 25;
    int32_t at[3] = {c.x, c.y, c.z};
    uint8_t side = g_bot.me.x > c.x ? 5 : g_bot.me.x < c.x ? 4 : g_bot.me.z > c.z ? 3 : g_bot.me.z < c.z ? 2 : 1;
    click_on(lp, gm, at, side, 0, 0);
    return 1;
}
/* Shown while they are picked, and while a build is there. */
static void store_show(uint8_t *lp) {
    for (int i = 0; i < g_store.n; i++) {
        if (g_store.all[i].dim != which_dimension(lp)) continue;
        if (g_store.all[i].bad > now_ms()) ink(0.95f, 0.25f, 0.25f, 0.9f); else ink(0.20f, 0.75f, 1.0f, 0.9f);
        box3(g_store.all[i].at, 1, 0.0f);
    }
}
