/*
 * End crystals. AutoCrystal: you aim. Hold the right mouse button with crystals in your hand, and where you look it puts one
 * down, blows it up, puts the next one down. CrystalAura picks the enemies and the places by itself.
 * A server throws a hit away when the view it last heard of does not meet what was hit. So both tell it where they look first,
 * and act a tick later. Your camera stays where it is.
 */
#define RVA_IS_RIGHT_DOWN 0x09CE40u
#define CA_PLACE      0x60u
#define CA_BREAK      0x61u
#define CA_SWITCH     0x62u
#define CA_MOBS       0x63u
#define CA_MIN        0x64u      /* least damage worth it */
#define CA_MAX_SELF   0x68u
#define CA_DELAY      0x6Cu
#define AC_CLICK      0x60u
#define AC_PLACE      0x61u
#define AC_BREAK      0x62u
#define AC_OBSIDIAN   0x63u
#define AC_SAFE       0x64u
#define AC_DELAY      0x68u
#define BOOM_REACH    3.0f       /* from your eyes to its box: what a server lets you hit */
#define BOOM_WAIT     10         /* ticks until the same is tried once more */
#define BOOM_KEPT     6

static struct {
    float pitch, yaw, told[2];                                /* told: the view in the last packet */
    int until, known, wait, warned, at;
    struct { int32_t x, y, z; int when; } put[BOOM_KEPT];     /* where one was put down and has not shown up yet */
    struct { uint32_t id; int when; } hit[BOOM_KEPT];         /* the ones that were hit and are not gone yet */
} g_boom;

static void boom_reset(void *self) { (void)self; memset(&g_boom, 0, sizeof g_boom); }

/* How much of a hit gets through armour: 4% less for each point. Enchantments are not counted, so real damage is lower. */
static float through_armor(uint8_t *player) {
    typedef int (*fn)(void *);
    uint8_t *table = readable(player, 8) ? *(uint8_t **)player : 0;
    if (!readable(table, 0x4E0)) return 1.0f;
    int points = (*(fn **)player)[VT_ARMOR / 8](player);                      /* getArmorValue */
    points = points < 0 ? 0 : points > 20 ? 20 : points;
    return 1.0f - 0.04f * (float)points;
}

/* Damage an end crystal exploding at a point does to a player. */
static float blast(Blocks *b, uint8_t *actor, float x, float y, float z) {
    float *box = (float *)PTR(actor, OFF_BOX);
    if (!readable(box, 24)) return 0.0f;
    float tx = (box[0] + box[3]) * 0.5f, ty = box[1], tz = (box[2] + box[5]) * 0.5f;
    float dx = tx - x, dy = ty - y, dz = tz - z, far = root(dx * dx + dy * dy + dz * dz);
    if (far >= 12.0f) return 0.0f;
    int seen = 0;
    for (int part = 0; part < 3; part++) {                                 /* feet, middle and head: is there a wall between? */
        float py = box[1] + (box[4] - box[1]) * (0.1f + 0.4f * (float)part);
        int open = 1, steps = (int)(far * 2.0f) + 1;
        for (int i = 1; i < steps && open; i++) {
            float t = (float)i / (float)steps;
            int bx = down(x + (tx - x) * t), by = down(y + 0.4f + (py - y - 0.4f) * t), bz = down(z + (tz - z) * t);
            open = empty_at(b, bx, by, bz);
        }
        seen += open;
    }
    float hit = (1.0f - far / 12.0f) * (float)seen / 3.0f;
    return hit > 0.0f ? ((hit * hit + hit) * 0.5f * 7.0f * 12.0f + 1.0f) * through_armor(actor) : 0.0f;
}

static int in_the_way(Someone *all, int n, int x, int y, int z) {
    for (int i = 0; i < n; i++) {
        float *box = (float *)PTR(all[i].actor, OFF_BOX);
        if (readable(box, 24) && box[3] > (float)x && box[0] < (float)x + 1.0f && box[4] > (float)y && box[1] < (float)y + 2.0f &&
            box[5] > (float)z && box[2] < (float)z + 1.0f) return 1;
    }
    return 0;
}

static void boom_face(uint8_t *lp, float x, float y, float z) {
    float *eye = (float *)PTR(lp, OFF_STATE), dx = x - eye[0], dy = y - eye[1], dz = z - eye[2], flat = root(dx * dx + dz * dz);
    if (flat > 0.02f) g_boom.yaw = wrapped(turn_of(dz, dx) - 90.0f);
    else g_boom.yaw = g_boom.told[1];
    g_boom.pitch = between(-turn_of(dy, flat), -89.0f, 89.0f);
    g_boom.until = I32(lp, OFF_TICKS) + 1;
}

/* Every packet you send. Runs while one of the two is on. */
static void boom_send(void *self, uint8_t *packet) {
    typedef int (*id_fn)(void *);
    uint8_t *lp = local_player();
    (void)self;
    if (!lp || !readable(packet, 0x90)) return;
    int id = (*(id_fn **)packet)[1](packet);
    if (id != 0x90 && id != 0x13) return;
    if (I32(lp, OFF_TICKS) <= g_boom.until) look_as(packet, id, g_boom.pitch, g_boom.yaw);
    if (id != 0x90) return;
    g_boom.told[0] = F32(packet, 0x30);
    g_boom.told[1] = F32(packet, 0x34);
    g_boom.known = 1;
}

static float boom_far(uint8_t *lp, const float *box) {
    float *eye = (float *)PTR(lp, OFF_STATE), d = 0.0f;
    for (int k = 0; k < 3; k++) {
        float out = eye[k] < box[k] ? box[k] - eye[k] : eye[k] > box[k + 3] ? eye[k] - box[k + 3] : 0.0f;
        d += out * out;
    }
    return root(d);
}

static int boom_sees(uint8_t *lp, const float *box, float far) { return g_boom.known && view_meets((float *)PTR(lp, OFF_STATE), g_boom.told, box, far); }

/* Is it one of the two things a crystal stands on? */
static int boom_ground(Blocks *b, int x, int y, int z) {
    int32_t at[3] = {x, y, z};
    uint64_t n;
    uint8_t *block = b->get(b->source, at);
    const char *s = readable(block, 0x70) && readable(PTR(block, 0x68), 0x200) ? block_name(block, &n) : 0;
    return s && (ends(s, n, ":obsidian") || ends(s, n, ":bedrock"));
}

static int boom_was_put(int now, int x, int y, int z) {
    for (int i = 0; i < BOOM_KEPT; i++)
        if (g_boom.put[i].when && now - g_boom.put[i].when < BOOM_WAIT && g_boom.put[i].x == x && g_boom.put[i].y == y && g_boom.put[i].z == z) return 1;
    return 0;
}

static int boom_was_hit(int now, uint32_t id) {
    for (int i = 0; i < BOOM_KEPT; i++) if (g_boom.hit[i].when && now - g_boom.hit[i].when < BOOM_WAIT && g_boom.hit[i].id == id) return 1;
    return 0;
}

/* Hits it, or looks there first. 1 = this tick is used up. */
static int boom_pop(uint8_t *lp, uint8_t *gm, uint8_t *crystal, int now) {
    typedef void (*swing_fn)(void *, uint8_t, int);
    typedef uint8_t (*attack_fn)(void *, void *, float *);
    float *box = (float *)PTR(crystal, OFF_BOX);
    uint32_t id = U32(crystal, OFF_ENTITY);
    if (boom_was_hit(now, id)) return 1;                      /* the server is about to blow it up */
    int sees = boom_sees(lp, box, BOOM_REACH + 0.5f);
    if (!sees || now <= g_boom.until) boom_face(lp, (box[0] + box[3]) * 0.5f, box[1] + 0.3f, (box[2] + box[5]) * 0.5f);      /* your own view will do, if it is on it */
    if (!sees) return 1;
    int x = down((box[0] + box[3]) * 0.5f), y = down(box[1] + 0.01f) - 1, z = down((box[2] + box[5]) * 0.5f);
    for (int i = 0; i < BOOM_KEPT; i++) if (g_boom.put[i].x == x && g_boom.put[i].y == y && g_boom.put[i].z == z) g_boom.put[i].when = 0;
    int i = g_boom.at++ % BOOM_KEPT;
    g_boom.hit[i].id = id;
    g_boom.hit[i].when = now;
    (*(swing_fn **)lp)[VT_SWING / 8](lp, 4, 0);
    (*(attack_fn *)(*(uint8_t **)gm + ROOMY(VT_ATTACK)))(gm, crystal, (float *)PTR(crystal, OFF_STATE));
    return 1;
}

/* Uses what is in that slot on a block, and takes back what you held. */
static void boom_put(uint8_t *lp, uint8_t *gm, Hotbar *h, int slot, const int32_t *on, uint8_t side, const int32_t *into, int now) {
    typedef uint64_t (*build_fn)(void *, const int32_t *, uint8_t, uint32_t, uint8_t);
    int held = I32(h->supplies, 0x10), i = g_boom.at++ % BOOM_KEPT;
    if (slot != held) select_slot(h, slot);
    (*(build_fn *)(*(uint8_t **)gm + ROOMY(VT_BUILD)))(gm, on, side, 0, 0);
    (*(void (***)(void *, uint8_t, int))lp)[VT_SWING / 8](lp, 4, 0);
    if (slot != held) select_slot(h, held);
    g_boom.put[i].x = into[0]; g_boom.put[i].y = into[1]; g_boom.put[i].z = into[2];
    g_boom.put[i].when = now;
}

static int boom_find(Hotbar *h, const char *what) {           /* the slot you hold first */
    int held = I32(h->supplies, 0x10);
    for (int i = 0; i < 9; i++) {
        int s = i == 0 ? held : i <= held ? i - 1 : i;
        uint64_t n;
        uint8_t *item = item_of(stack_in(h, s));
        const char *name = item ? item_name(item, &n) : 0;
        if (!name) continue;
        for (uint64_t k = 0; k < n; k++) if (name[k] == ':') { name += k + 1; n -= k + 1; break; }
        if (listed(what, name, n)) return s;
    }
    return -1;
}

static int boom_ready(uint8_t *lp, void *gm, Blocks *b) {
    float *me = (float *)PTR(lp, OFF_BOX);
    if (!lp || PTR(gm, 8) != lp || !keys_usable() || !readable(me, 24) || !readable(PTR(lp, OFF_STATE), 36) || health(lp) <= 0.0f || !blocks_open(lp, b)) return 0;
    if (g_boom.wait > 0) { g_boom.wait--; return 0; }
    return 1;
}

/* ---- CrystalAura ---------------------------------------------------------------------------------------------------- */

static void crystal_tick(void *self, void *gm) {
    typedef uint8_t (*valid_fn)(void *, uint8_t);
    uint8_t *lp = local_player(), *targets[4];
    Someone *all = g_all;
    Blocks b;
    if (!lp || !boom_ready(lp, gm, &b)) return;
    int n = everyone(lp, all, 512), count = 0, now = I32(lp, OFF_TICKS), mobs = U8(self, CA_MOBS);
    for (int i = 0; i < n && count < 4; i++) {
        uint8_t *a = all[i].actor;
        if (a != lp && (all[i].type == TYPE_PLAYER || (mobs && U8(a, OFF_CATEGORIES) & 2)) && distance(lp, a) < 10.0f && health(a) > 0.0f && CALL(valid_fn, RVA_IS_VALID_TARGET)(a, (uint8_t)mobs)) targets[count++] = a;
    }
    if (!count) return;
    float least = F32(self, CA_MIN), most_self = F32(self, CA_MAX_SELF), mine = health(lp);
    if (most_self > mine - 1.0f) most_self = mine - 1.0f;                     /* never enough to kill you */

    if (U8(self, CA_BREAK)) {
        uint8_t *best = 0;
        float score = 0.0f;
        for (int i = 0; i < n; i++) {
            float *box = (float *)PTR(all[i].actor, OFF_BOX);
            if (all[i].type != TYPE_CRYSTAL || !readable(box, 24) || !readable(PTR(all[i].actor, OFF_STATE), 12) || boom_far(lp, box) > BOOM_REACH || boom_was_hit(now, U32(all[i].actor, OFF_ENTITY))) continue;
            float x = (box[0] + box[3]) * 0.5f, y = box[1], z = (box[2] + box[5]) * 0.5f, self_hurt = blast(&b, lp, x, y, z), hurt = 0.0f;
            for (int t = 0; t < count; t++) { float d = blast(&b, targets[t], x, y, z); if (d > hurt) hurt = d; }
            if (hurt >= least && self_hurt <= most_self && hurt - 0.5f * self_hurt > score) { score = hurt - 0.5f * self_hurt; best = all[i].actor; }
        }
        if (best) {
            boom_pop(lp, gm, best, now);
            if (boom_was_hit(now, U32(best, OFF_ENTITY))) g_boom.wait = (int)F32(self, CA_DELAY);
            return;
        }
    }
    Hotbar h;
    if (!U8(self, CA_PLACE) || !hotbar(lp, &h)) return;
    int slot = boom_find(&h, "end_crystal");
    if (slot < 0 || (slot != I32(h.supplies, 0x10) && !U8(self, CA_SWITCH))) return;

    int32_t spot[3] = {0, 0, 0};
    float score = 0.0f;
    for (int t = 0; t < count; t++) {
        float *box = (float *)PTR(targets[t], OFF_BOX);
        if (!readable(box, 24)) continue;
        int cx = down((box[0] + box[3]) * 0.5f), cy = down(box[1] + 0.01f), cz = down((box[2] + box[5]) * 0.5f);
        for (int y = cy - 3; y <= cy + 1; y++)
            for (int x = cx - 4; x <= cx + 4; x++)
                for (int z = cz - 4; z <= cz + 4; z++) {
                    float mx = (float)x + 0.5f, my = (float)y + 1.0f, mz = (float)z + 0.5f, room[6] = {mx - 0.9f, my, mz - 0.9f, mx + 0.9f, my + 1.8f, mz + 0.9f};
                    if (boom_far(lp, room) > BOOM_REACH || !boom_ground(&b, x, y, z) || !empty_at(&b, x, y + 1, z) || !empty_at(&b, x, y + 2, z)) continue;
                    if (in_the_way(all, n, x, y + 1, z) || boom_was_put(now, x, y, z)) continue;
                    float hurt = blast(&b, targets[t], mx, my, mz), self_hurt = blast(&b, lp, mx, my, mz), s = hurt - 0.5f * self_hurt;
                    if (hurt < least || self_hurt > most_self || s <= score) continue;
                    score = s;
                    spot[0] = x, spot[1] = y, spot[2] = z;
                }
    }
    if (score <= 0.0f) return;
    float x = (float)spot[0], y = (float)spot[1], z = (float)spot[2], top[6] = {x, y + 0.8f, z, x + 1.0f, y + 1.6f, z + 1.0f};
    boom_face(lp, x + 0.5f, y + 1.3f, z + 0.5f);                             /* where the crystal is going to be */
    if (!boom_sees(lp, top, 6.0f)) return;
    boom_put(lp, gm, &h, slot, spot, 1, spot, now);                          /* on top of it */
    g_boom.wait = (int)F32(self, CA_DELAY);
}

/* ---- AutoCrystal ---------------------------------------------------------------------------------------------------- */

static int right_down(void) {
    typedef uint8_t (*fn)(void);
    return CALL(fn, RVA_IS_RIGHT_DOWN)() != 0;
}

/* Would one there kill you? It says so, now and then. */
static int popper_deadly(void *self, uint8_t *lp, Blocks *b, float x, float y, float z, int now) {
    if (!U8(self, AC_SAFE) || blast(b, lp, x, y, z) < health(lp) - 1.0f) return 0;
    if (!g_boom.warned || now - g_boom.warned > 100) { popup("AutoCrystal", "Too close: that could kill you"); g_boom.warned = now; }
    return 1;
}

static void popper_tick(void *self, void *gm) {
    typedef uint8_t *(*aimed_fn)(void *);
    uint8_t *lp = local_player(), *hit, *crystal = 0;
    Blocks b;
    Hotbar h;
    if (!lp || !boom_ready(lp, gm, &b) || (U8(self, AC_CLICK) && !right_down()) || !hotbar(lp, &h)) return;
    int held = I32(h.supplies, 0x10), slot = boom_find(&h, "end_crystal"), stone = boom_find(&h, "obsidian"), kind = looking_at(lp, &hit), now = I32(lp, OFF_TICKS);
    if (slot < 0 || (held != slot && !(held == stone && U8(self, AC_OBSIDIAN))) || kind < 0) return;      /* you hold something else: that is for eating, or whatever it is for */
    int n = everyone(lp, g_all, 512), x = I32(hit, 0x20), y = I32(hit, 0x24), z = I32(hit, 0x28);
    uint8_t *aimed = kind == 1 ? CALL(aimed_fn, RVA_AIMED_AT)(PTR(lp, OFF_LEVEL)) : 0;
    for (int i = 0; i < n && !crystal; i++) {                                /* the one you look at, or the one on the block you look at */
        float *box = (float *)PTR(g_all[i].actor, OFF_BOX);
        if (g_all[i].type != TYPE_CRYSTAL || !readable(box, 24) || !readable(PTR(g_all[i].actor, OFF_STATE), 12)) continue;
        if (g_all[i].actor == aimed || (kind == 0 && down((box[0] + box[3]) * 0.5f) == x && down((box[2] + box[5]) * 0.5f) == z && down(box[1] + 0.01f) == y + 1)) crystal = g_all[i].actor;
    }
    if (crystal) {
        float *box = (float *)PTR(crystal, OFF_BOX);
        if (!U8(self, AC_BREAK) || boom_far(lp, box) > BOOM_REACH || popper_deadly(self, lp, &b, (box[0] + box[3]) * 0.5f, box[1], (box[2] + box[5]) * 0.5f, now)) return;
        boom_pop(lp, gm, crystal, now);
        if (boom_was_hit(now, U32(crystal, OFF_ENTITY))) g_boom.wait = (int)F32(self, AC_DELAY);
        return;
    }
    if (kind != 0 || !U8(self, AC_PLACE)) return;
    int32_t on[3] = {x, y, z}, into[3] = {x, y, z};
    int side = 1, ground = boom_ground(&b, x, y, z);
    if (!ground) {                                                           /* no obsidian yet: put some there first */
        if (!U8(self, AC_OBSIDIAN) || stone < 0 || (side = U8(hit, 0x1C)) > 5) return;
        into[side < 2 ? 1 : side < 4 ? 2 : 0] += side & 1 ? 1 : -1;
        if (!empty_at(&b, into[0], into[1], into[2])) return;
    }
    if (!empty_at(&b, into[0], into[1] + 1, into[2]) || !empty_at(&b, into[0], into[1] + 2, into[2])) return;
    if (in_the_way(g_all, n, into[0], into[1] + ground, into[2]) || boom_was_put(now, into[0], into[1] - !ground, into[2])) return;
    if (popper_deadly(self, lp, &b, (float)into[0] + 0.5f, (float)into[1] + 1.0f, (float)into[2] + 0.5f, now)) return;
    int32_t mark[3] = {into[0], into[1] - !ground, into[2]};                 /* obsidian is remembered one lower, so that the crystal can follow at once */
    boom_put(lp, gm, &h, ground ? slot : stone, on, (uint8_t)side, mark, now);
    g_boom.wait = ground ? (int)F32(self, AC_DELAY) : 0;
}
