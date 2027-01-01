/*
 * A trip from the Seed page: what the way there takes, what is missing when it cannot go on, and the shelter at its end.
 *
 * Nothing in here is a guess dressed up as a fact. The blocks on the way are counted in the world as far as it is loaded, the rest by
 * what that part was like (that is why it says "about"). What a pickaxe is still good for comes from the pickaxe, how long a block
 * takes from the game's own reckoning. And when there is no way, the planner is asked again as if it had blocks, and then as if it had
 * a better tool: only what makes a way possible is named.
 */

static const char LIST_PICK[] = "stone deepslate granite diorite andesite tuff calcite dripstone_block cobblestone cobbled_deepslate mossy_cobblestone netherrack basalt smooth_basalt polished_basalt blackstone gilded_blackstone "
    "end_stone sandstone red_sandstone hardened_clay obsidian crying_obsidian amethyst_block budding_amethyst ancient_debris crimson_nylium warped_nylium brick_block prismarine dark_prismarine purpur_block "
    "raw_iron_block raw_copper_block raw_gold_block infested_stone infested_deepslate stone_bricks nether_brick quartz_block coral_block magma cinnabar sulfur";
static int wants_pick(const char *s, uint64_t n) {
    return listed(LIST_PICK, s, n) || ends(s, n, "_ore") || ends(s, n, "_terracotta") || ends(s, n, "_bricks") || ends(s, n, "_tiles") || ends(s, n, "_concrete") || ends(s, n, "sandstone");
}
static const char *known_name(Known *k, uint64_t *n) {
    const char *s = k->block ? block_name(k->block, n) : 0;
    if (s) for (uint64_t i = 0; i < *n; i++) if (s[i] == ':') { s += i + 1; *n -= i + 1; break; }
    return s;
}

/* What it carries for that. */
static void picks_of(uint8_t *lp, SeedNeeds *n) {
    Hotbar h;
    n->picks = n->in_bag = n->uses = 0;
    n->food = 0;
    if (!hotbar(lp, &h)) return;
    for (int i = 0; i < 36; i++) {
        uint64_t len;
        uint8_t *stack = stack_in(&h, i), *item = item_of(stack);
        const char *s = plain_name(item, &len);
        int gold = 0;
        if (!s) continue;
        if (i < 9) n->food += food_value(item, &gold) * U8(stack, 0x22);
        if (!ends(s, len, "_pickaxe")) continue;
        if (i > 8) { n->in_bag++; continue; }
        int left = uses_left(stack);
        n->picks++;
        n->uses += left < 0 ? 100000 : left;
    }
}

/* Is that part of the world there? At the very bottom lies bedrock. */
static int is_loaded(int x, int z, int bottom) { return look_now(x, bottom, z)->kind == HARD; }

/* Along the way it will take, as the crow flies: which blocks are in it. */
static void way_count(uint8_t *lp, const SeedTrip *to, SeedNeeds *n) {
    float *box = (float *)PTR(lp, OFF_BOX);
    if (!readable(box, 24)) return;
    Cell me = {down((box[0] + box[3]) * 0.5f), down(box[1] + 0.2f), down((box[2] + box[5]) * 0.5f)};
    int dim = which_dimension(lp), bottom = dim == 1 ? 0 : -64, dx = to->x - me.x, dz = to->z - me.z, far = (int)root((float)dx * (float)dx + (float)dz * (float)dz);
    int seen = 0, solid = 0, steps, top = me.y;
    float ticks = 0.0f;
    memset(n, 0, sizeof *n);
    n->creative = (uint8_t)is_creative(lp);
    picks_of(lp, n);
    n->hunger = (int)hunger(lp);
    int goal_y = to->y;
    if (to->flat) {                                                           /* up to the open sky, then on foot */
        for (int i = 0, y = me.y; i < 160 && y < 320; i++, y++) { Known *k = look_now(me.x, y, me.z); if (is_ground(k)) top = y + 1; }
        goal_y = top;
    }
    steps = to->flat ? top - me.y : far > whole(goal_y - me.y) ? far : whole(goal_y - me.y);
    if (steps > 6000) steps = 6000;
    for (int i = 1; i <= steps; i++) {
        float k = (float)i / (float)steps, reach = to->flat ? (float)(top - me.y) / (far > 1 ? (float)far : 1.0f) : 1.0f;
        if (reach > 1.0f) reach = 1.0f;
        int x = me.x + (int)((float)dx * k * reach), z = me.z + (int)((float)dz * k * reach), y = me.y + (int)((float)(goal_y - me.y) * k), was = me.y + (int)((float)(goal_y - me.y) * (float)(i - 1) / (float)steps);
        if (dim == 2 || !is_loaded(x, z, bottom)) continue;
        seen++;
        for (int up = 0; up < (y != was ? 3 : 2); up++) {
            Known *b = look_now(x, y + up, z);
            uint64_t len;
            const char *s = b->kind == SOLID ? known_name(b, &len) : 0;
            if (!s) continue;
            solid++;
            ticks += dig_ticks(b) + AIM;
            if (wants_pick(s, len)) n->dig++;
        }
    }
    n->sure = seen >= steps;
    if (!seen && steps && !to->flat) { n->dig = steps * 2; ticks = (float)steps * 2.0f * (n->picks ? 20.0f : 150.0f); }      /* nothing of it is loaded: a tunnel two high */
    else if (seen && seen < steps) { n->dig = (int)((float)n->dig * (float)steps / (float)seen); ticks *= (float)steps / (float)seen; solid = (int)((float)solid * (float)steps / (float)seen); }
    n->minutes = (int)((ticks + WALK * (float)far) / 1200.0f) + 1;
    n->hungry = (int)((0.1f * (float)far + 0.005f * (float)solid + 0.05f * (float)whole(goal_y - me.y)) / 4.0f);      /* what running, digging and jumping cost: 4 of that is one point */
    n->short_of = n->creative ? 0 : n->dig > 8 && !n->picks ? (n->in_bag ? 2 : 1) : n->dig > n->uses && n->picks ? 3 : n->hunger >= 0 && n->hunger + n->food < n->hungry + 2 ? 4 : 0;
    n->ready = 1;
}

/* The menu asks about a place while it is picked there. */
static struct { SeedTrip about; int asked, at; SeedNeeds is; } g_needs;
static void needs_tick(uint8_t *lp) {
    if (!g_needs.asked || g_now < g_needs.at) return;
    g_needs.asked = 0;
    g_needs.at = g_now + 30;
    if (!brain() || !blocks_open(lp, &g_blocks)) return;
    uint8_t *was = g_lp;
    g_lp = lp;
    ask_tools_again();
    way_count(lp, &g_needs.about, &g_needs.is);
    g_lp = was ? was : lp;
}

/* ---- closed in ----------------------------------------------------------------------------------------------------------- */

static void site_end(uint8_t *self);
static int pick_ready(uint8_t *lp) { SeedNeeds n; picks_of(lp, &n); return n.picks > 0; }

/* Is this a place to be closed in: dry, solid ground, room for the body. */
static int good_spot(int x, int y, int z) {
    if (!open_cell(look(x, y, z)) || !open_cell(look(x, y + 1, z)) || !(look(x, y - 1, z)->flags & IS_PLAIN) || !holds(look(x, y - 1, z)) || is_ladder(x, y, z)) return 0;
    for (int i = 0; i < 4; i++) for (int up = -1; up < 3; up++) { int k = look(x + g_side[i][0], y + up, z + g_side[i][1])->kind; if (k == LAVA || k == WATER || k == BAD) return 0; }
    return 1;
}
static int find_spot(Cell *out) {
    Cell me = g_bot.me;
    int least = 1 << 30;
    for (int x = -14; x <= 14; x++) for (int z = -14; z <= 14; z++) for (int y = -5; y <= 5; y++) {
        int far = whole(x) + whole(z) + 2 * whole(y);
        if (far >= least || (far < 2 && g_site.moves) || !good_spot(me.x + x, me.y + y, me.z + z) || avoided(me.x + x, me.y + y, me.z + z)) continue;
        least = far; out->x = me.x + x; out->y = me.y + y; out->z = me.z + z;
    }
    return least < 1 << 30;
}
/* Down into the ground, where there are no blocks for walls. Two deep, only the roof is missing then. */
static int can_dig_in(void) {
    Cell me = g_bot.me;
    for (int k = 1; k <= 2; k++) {
        Known *b = look(me.x, me.y - k, me.z);
        if (b->kind != SOLID || !(b->flags & IS_NATURAL) || cost_to_dig(me.x, me.y - k, me.z, b) >= FLOODS) return 0;
        for (int i = 0; i < 4; i++) if (!holds(look(me.x + g_side[i][0], me.y - k, me.z + g_side[i][1]))) return 0;
    }
    return holds(look(me.x, me.y - 3, me.z));
}

/* Until you are back: nobody gets in. Holes are closed again, it eats, and it hits back through a gap (protect does that). */
static void shelter_tick(uint8_t *self, uint8_t *lp, uint8_t *gm, Brain *b, float *box) {
    int need = blocks_to_close();
    (void)self;
    if (g_site.stay == 2 && g_bot.now % 20 == 0 && pick_ready(lp)) {          /* it only waited for a pickaxe */
        popup("Seed", "A pickaxe: on it goes");
        g_site.stay = g_site.shut = 0;
        trip_mode(TO_SITE);
        return;
    }
    if (!need && has(lp, MC_ON_GROUND)) {
        stand();
        if (g_dig.on) dig_stop(gm);
        if (!g_site.shut) { g_site.shut = 1; log_line("shelter: closed after ticks ", g_bot.now - g_site.since, ", blocks left ", g_have); popup("Seed", g_site.stay == 2 ? "Walled in. Put a pickaxe on the hotbar and it goes on" : "Walled in: nothing gets to you. Walk to take over"); }
        g_cover.shut = 1;                                                     /* what the part that watches out has to know */
        g_bot.status = g_site.stay == 2 ? "Safe: needs a pickaxe" : "Safe: walled in";
        return;
    }
    if (g_site.shut && need) { g_site.shut = 0; g_site.since = g_bot.now; g_cover.shut = 0; log_line("shelter: a hole, blocks needed ", need, ", has ", g_have); }
    g_bot.status = "Walling itself in";
    if (g_site.walking) {                                                     /* to a better place */
        int r = travel(lp, gm, b, box, g_site.spot, 0);
        if (!r) return;
        g_site.walking = 0; g_site.since = g_bot.now;
        if (r < 0) avoid(g_site.spot, 2400);
        return;
    }
    int bad = has(lp, MC_IN_WATER) || !has(lp, MC_ON_GROUND) || g_bot.now - g_site.since > 300 || (!g_site.digs && !good_spot(g_bot.me.x, g_bot.me.y, g_bot.me.z));
    if (bad && g_site.moves < 8 && (g_bot.now - g_site.since > 20 || has(lp, MC_IN_WATER))) {
        Cell to;
        g_site.moves++;
        g_site.digs = 0;
        if (find_spot(&to)) { g_site.spot = to; g_site.walking = 1; trip_mode(TO_SITE); log_line("shelter: another place, x ", to.x, " z ", to.z); return; }
    }
    if (g_site.digs) {                                                        /* it is digging itself in */
        Cell c = g_site.pit;
        if (g_bot.me.y > c.y) {
            Cell under = {c.x, g_bot.me.y - 1, c.z};
            if (walk_to(box, g_bot.me) < 0.2f) stand();
            if (look_at_cell(under)->kind == SOLID) { int r = dig(lp, gm, under); if (r < 0) { g_site.digs = 0; avoid(under, 2400); } }
            else if (g_dig.on) dig_stop(gm);
            return;
        }
        if (g_dig.on) dig_stop(gm);
    } else if (need > g_have && can_dig_in()) {
        g_site.digs = 1;
        g_site.pit = g_bot.me; g_site.pit.y -= 2;
        log_line("shelter: too few blocks, digs itself in. Needed ", need, ", has ", g_have);
        return;
    }
    if (g_have) {
        int r = close_in(lp, gm, box);
        if (r >= 0) return;
        if (strike_near(lp, gm)) { g_bot.status = "Pushing them out"; return; }      /* somebody stands in the gap */
    }
    stand();
    if (!g_have && !g_site.told && g_bot.now - g_site.since > 60) {
        char words[80];
        int at = append(words, 0, sizeof words, "No blocks to close itself in: put ");
        at = append_int(words, at, sizeof words, need);
        append(words, at, sizeof words, " dirt or cobblestone on the hotbar");
        popup("Seed", words);
        g_site.told = 1;
    }
    if (!g_have) g_bot.status = "Needs blocks to wall itself in";
}
/* You walk again: it lets go. 1 = your keys are down, it does nothing. */
static int shelter_keys(uint8_t *self) {
    if (!your_keys()) { g_site.keys = 0; return 0; }
    if (++g_site.keys > 8) {
        popup("Seed", g_site.shut ? "Your turn again. Dig your way out" : "Your turn again");
        log_line("shelter: you take over, closed ", g_site.shut, "", 0);
        site_end(self);
    }
    return 1;
}
static void shelter_begin(int stay) {
    g_site.stay = stay;
    g_site.since = g_bot.now;
    g_site.moves = g_site.digs = g_site.walking = g_site.told = g_site.shut = g_site.keys = 0;
    g_haul.phase = HAUL_NOT;
}
/* The trip is over, well or not. */
static void site_done(uint8_t *self) {
    if (!g_site.to.shelter) { site_end(self); return; }
    log_line("shelter: begins, blocks needed ", blocks_to_close(), ", has ", g_have);
    shelter_begin(1);
}

/* ---- why is there no way? --------------------------------------------------------------------------------------------------- */

static void why_begin(Brain *b, float *box, int what) {
    Cell me = g_bot.me, to = {g_site.to.x, g_site.to.y, g_site.to.z};
    float dx = (float)(to.x - me.x), dz = (float)(to.z - me.z), far = root(dx * dx + dz * dz), k = far > 32.0f ? 32.0f / far : 1.0f;
    Cell c = {me.x + (int)(dx * k), me.y + (int)((float)(to.y - me.y) * k), me.z + (int)(dz * k)};
    if (g_site.to.flat) c = far_side(me, dx, dz, far);
    g_site.why = what;
    g_wish = what;
    ask_tools_again();
    b->goal_count = 0;
    plan_begin(b, standing(box), c, 6);
}
/* A part of it in every tick. 1 = known now, in words; 2 = there is a way after all, only a slow one, and it lies ready. */
static int why_tick(Brain *b, float *box, char *words, int cap) {
    int r = 0, at;
    g_bot.status = "Finding out what is missing";
    stand();
    int g_had = g_have;                                                       /* counted anew in every tick */
    g_have = 999;
    for (int i = 0; i < 150 && !r && in_time(8); i++) r = plan_some(b, 200);
    if (!r) return 0;
    if (r < 0 && g_site.why == 1) { why_begin(b, box, 2); return 0; }
    words[0] = 0;
    if (r > 0) {
        int builds = 0;
        const char *block = 0;
        uint64_t n = 0;
        Cell w, open[8];
        for (int i = 0; i + 1 < b->steps; i++) {
            builds += to_build(b->path[i], b->path[i + 1], &w) != 0;
            int k = needed(b->path[i], b->path[i + 1], open);
            for (int j = 0; j < k && g_site.why == 2; j++) {
                Known *is = look_at_cell(open[j]);
                if (is->kind != SOLID) continue;
                g_wish = 0; is->ticks = -1.0f;
                if (dig_ticks(is) > TOO_HARD && !block) block = known_name(is, &n);      /* the first one that is too hard for what it has */
                g_wish = 2; is->ticks = -1.0f;
            }
        }
        if (block) {
            char name[34];
            pretty(name, sizeof name, block, n);
            at = append(words, 0, cap, name);
            append(words, at, cap, listed("obsidian crying_obsidian ancient_debris", block, n) ? " is in the way: needs a diamond pickaxe" : " is in the way: needs a better pickaxe");
        } else if (builds && (g_site.why == 1 || builds > g_had)) {
            at = append(words, 0, cap, "Needs about ");
            at = append_int(words, at, cap, builds);
            append(words, at, cap, " blocks to get across: dirt or cobblestone on the hotbar");
        }
    }
    int slow = r > 0 && g_site.why == 2 && !words[0];
    g_wish = g_site.why = 0;
    if (!slow) b->steps = 0;
    ask_tools_again();
    return slow ? 2 : 1;
}
