/*
 * Hitbox on the server's side. In a world that runs on this computer the server is part of the game, with its own copy of
 * every player and mob. It decides whether a hit counts, and where an arrow lands, by its own copies. Your hits it takes as
 * they come. While it moves something you shot, the boxes get the size set in Hitbox; right after that they get their own
 * size back, so nobody walks, falls or gets stuck any differently. Other people's servers run elsewhere: there
 * the hooks below only see things that are not a server's, and do nothing.
 * Both hooks run in the server's thread, the only one that changes what is touched here.
 */
#define RVA_HITBOX_TABLE     0x3186D0u   /* Hitbox's functions: how to know its module */
#define RVA_HOOK_CREATE      0x280500u   /* (what, by what, where to keep the way back) */
#define MC_HIT_CHECK         0x32D6A70u  /* ItemUseOnActorInventoryTransaction::handle(player, trusted) */
#define MC_SHOT_TICK         0x5131A70u  /* (actor, its ProjectileComponent): one step of its flight */
#define MC_SHOT_OWNER        0x53B36B0u  /* Actor *(ProjectileComponent + 0x70) */
#define MC_UNIQUE_ID         0x18F957AFu
#define HB_MOBS              0x60u
#define HB_HEIGHT            0x64u
#define HB_WIDTH             0x68u
#define HIT_KIND             0x70u       /* 1 = an attack */
#define SH_MOST              48

typedef struct { uint8_t *actor; uint32_t id; float real[6], grown[6]; } Grown;
typedef uint64_t (*hit_fn)(void *, uint8_t *, uint64_t, void *);
typedef uint64_t (*shot_fn)(uint8_t *, uint8_t *, void *, void *);
static struct {
    uint8_t *hitbox;
    uint8_t wanted, busy;                                     /* wanted: the switch in the menu */
    hit_fn hit;
    shot_fn shot;
    uint8_t *me;                                              /* whose number this is */
    int64_t my_id;
    int count;
    Grown grown[SH_MOST];
} g_srv;

static int64_t unique_id(uint8_t *actor) {
    uint8_t *id = readable(actor, 0x2A0) ? element(pool(PTR(actor, OFF_REGISTRY), MC_UNIQUE_ID), U32(actor, OFF_ENTITY), 8) : 0;
    return id ? *(int64_t *)id : 0;
}

/* The player on this computer, as the server knows them: both copies have the same number. */
/* Every tick, in your own thread: the next world may put you at the same address with another number, and the old number may be a friend's there. */
static void me_tick(uint8_t *lp) { int64_t id = unique_id(lp); if (id) { g_srv.my_id = id; g_srv.me = lp; } }
static int is_me(uint8_t *player) {
    uint8_t *lp = PTR(dll_base(), RVA_LOCAL_PLAYER);
    if (!lp || !player || player == lp) return 0;
    if (g_srv.me != lp) {
        int64_t id = unique_id(lp);
        if (!id) return 0;
        g_srv.my_id = id;
        g_srv.me = lp;
    }
    return unique_id(player) == g_srv.my_id;
}

static int on_server(uint8_t *actor) {
    uint8_t *level = PTR(actor, OFF_LEVEL);
    if (!readable(level, 0x300)) return 0;
    typedef uint8_t (*fn)(void *);
    return !(*(fn **)level)[VT_LEVEL_IS_CLIENT / 8](level);
}

static int hitbox_on(void) {
    typedef uint8_t (*fn)(void *);
    uint8_t *m = g_srv.hitbox;
    return m && g_srv.wanted && !g_srv.busy && (*(fn **)m)[0xC8 / 8](m);
}

/* Things a hit or an arrow goes through. */
static int lets_through(uint8_t *player, const float *at) {
    /* One text, not a list of texts: a list would hold addresses, and those are wrong wherever Windows puts the client. */
    static const char thin[] = "air\0water\0grass\0fern\0bush\0torch\0rail\0button\0carpet\0sapling\0_sign\0vine\0fire\0"
                               "_plate\0kelp\0snow_layer\0tulip\0poppy\0dandelion\0light_block\0wire\0reeds\0lever\0mushroom\0";
    int32_t cell[3];
    for (int i = 0; i < 3; i++) cell[i] = (int32_t)at[i] - (at[i] < (float)(int32_t)at[i]);
    uint64_t n;
    uint8_t *block = block_at(player, cell);
    const char *name = block ? block_name(block, &n) : 0;
    if (!name) return 1;
    for (const char *t = thin; *t; t += length(t) + 1)
        if (ends(name, n, t)) return !(*t == 'g' && ends(name, n, "minecraft:grass"));     /* that one is the block */
    return 0;
}

static int server_sees(uint8_t *player, const float *from, const float *box) {                    /* the middle, the head or the feet */
    float x = (box[0] + box[3]) * 0.5f, z = (box[2] + box[5]) * 0.5f, ys[3] = {(box[1] + box[4]) * 0.5f, box[4] - 0.15f, box[1] + 0.2f};
    for (int k = 0; k < 3; k++) {
        float dx = x - from[0], dy = ys[k] - from[1], dz = z - from[2];
        int steps = (int)(root(dx * dx + dy * dy + dz * dz) * 4.0f) + 1, clear = 1;
        for (int s = 1; s < steps && clear; s++) {
            float t = (float)s / (float)steps, at[3] = {from[0] + dx * t, from[1] + dy * t, from[2] + dz * t};
            clear = lets_through(player, at);
        }
        if (clear) return 1;
    }
    return 0;
}

/* Everyone the server has within `far` of that place gets the bigger box. */
static void grow(uint8_t *me, uint8_t *shot, const float *from, float far) {
    uint8_t *m = g_srv.hitbox, *owners = pool(PTR(me, OFF_REGISTRY), MC_ACTOR_OWNERS);
    float wide = F32(m, HB_WIDTH), high = F32(m, HB_HEIGHT);
    int with = U8(m, HB_MOBS) ? 3 : 1;
    g_srv.count = 0;
    if (!owners || !(wide > 0.0f && wide <= 16.0f && high > 0.0f && high <= 16.0f)) return;
    uint32_t *id = (uint32_t *)PTR(owners, 0x20), *end = (uint32_t *)PTR(owners, 0x28);
    uint8_t ***pages = (uint8_t ***)PTR(owners, 0x50);
    uint64_t all = end > id ? (uint64_t)(end - id) : 0;
    if (!all || all > 100000 || !readable(id, all * 4) || !readable(pages, ((all + 127) >> 7) * 8)) return;
    for (uint64_t i = 0; i < all && g_srv.count < SH_MOST; i++) {
        if (id[i] >= 0xFFFC0000u) continue;                   /* a freed place */
        uint8_t *a = pages[i >> 7][i & 127];
        if (!a || a == me || a == shot || U8(a, OFF_REMOVED) || !(U8(a, OFF_CATEGORIES) & with)) continue;
        float *box = (float *)PTR(a, OFF_BOX);
        if (!box) continue;
        float middle[3], d = 0;
        for (int k = 0; k < 3; k++) {
            middle[k] = (box[k] + box[k + 3]) * 0.5f;
            d += (middle[k] - from[k]) * (middle[k] - from[k]);
        }
        if (!(d < far * far) || !server_sees(me, from, box)) continue;
        Grown *g = &g_srv.grown[g_srv.count++];
        g->actor = a;
        g->id = id[i];
        for (int k = 0; k < 6; k++) g->real[k] = ((volatile float *)box)[k];
        for (int k = 0; k < 3; k++) {
            float half = (k == 1 ? high : wide) * 0.5f, now = (box[k + 3] - box[k]) * 0.5f;
            if (half < now) half = now;
            ((volatile float *)box)[k] = g->grown[k] = middle[k] - half;
            ((volatile float *)box)[k + 3] = g->grown[k + 3] = middle[k] + half;
        }
    }
}

/* Whoever died or left meanwhile is left alone. Whoever was pushed has a box that moved, or was made anew from the real size. */
static void put_back(uint8_t *registry) {
    uint8_t *owners = pool(registry, MC_ACTOR_OWNERS);
    for (int i = 0; i < g_srv.count; i++) {
        Grown *g = &g_srv.grown[i];
        uint8_t *owner = owners ? element(owners, g->id, 8) : 0;
        if (!owner || *(uint8_t **)owner != g->actor) continue;
        float *box = (float *)PTR(g->actor, OFF_BOX);
        if (!readable(box, 24)) continue;
        for (int k = 0; k < 3; k++) {
            float size = box[k + 3] - box[k], grown = g->grown[k + 3] - g->grown[k], off = size - grown;
            if (off > 0.01f || off < -0.01f) continue;
            float moved = box[k] - g->grown[k];
            ((volatile float *)box)[k] = g->real[k] + moved;
            ((volatile float *)box)[k + 3] = g->real[k + 3] + moved;
        }
    }
    g_srv.count = 0;
}

/* The server ignores a hit when its own box of the target is too far from your eyes, when you are more than 6.65 blocks apart,
 * or when you look the wrong way. It has a way to do without all of that, for players it trusts: your attacks get it. Whether
 * you and the target are alive and there is still looked at. */
static uint64_t server_hit(void *what, uint8_t *player, uint64_t trusted, void *more) {
    if (!(trusted & 0xFF) && hitbox_on() && readable(what, 0x80) && I32(what, HIT_KIND) == 1 && readable(player, 0x600) && on_server(player) && is_me(player))
        trusted = 1;
    return g_srv.hit(what, player, trusted, more);
}

static uint64_t server_shot(uint8_t *shot, uint8_t *data, void *c, void *d) {
    uint8_t *registry = 0;
    if (hitbox_on() && readable(shot, 0x2A0) && on_server(shot)) {
        float *state = (float *)PTR(shot, OFF_STATE);
        float fast = readable(state, 36) ? root(state[6] * state[6] + state[7] * state[7] + state[8] * state[8]) : 0.0f;
        typedef uint8_t *(*owner_fn)(void *);
        uint8_t *me = fast > 0.05f ? ((owner_fn)(game_base() + ROOMY(MC_SHOT_OWNER)))(data + 0x70) : 0;       /* one that is stuck does nothing */
        if (me && readable(me, 0x600) && is_me(me)) {
            g_srv.busy = 1;
            registry = PTR(shot, OFF_REGISTRY);
            float w = F32(g_srv.hitbox, HB_WIDTH), h = F32(g_srv.hitbox, HB_HEIGHT);
            grow(me, shot, state, (fast < 20.0f ? fast : 20.0f) + (w > h ? w : h) + 2.0f);
        }
    }
    uint64_t r = g_srv.shot(shot, data, c, d);
    if (registry) {
        put_back(registry);
        g_srv.busy = 0;
    }
    return r;
}

/* Runs while the client sets itself up: it switches all hooks on later, and off again when it leaves. */
static void server_hits_start(uint8_t *hitbox) {
    uint32_t check = ROOMY(MC_HIT_CHECK), tick = ROOMY(MC_SHOT_TICK), owner = ROOMY(MC_SHOT_OWNER);
    if (!hitbox || g_srv.hitbox) return;
    Str a, b;
    uint64_t cond[8];
    make_str(&a, "ServerSide");
    make_str(&b, "In your worlds");
    g_srv.wanted = 1;
    condition(cond, 0);
    typedef void (*reg_fn)(void *, Str *, Str *, uint8_t *, uint8_t, void *);
    CALL(reg_fn, RVA_REG_BOOL)(hitbox, &a, &b, &g_srv.wanted, 1, cond);
    condition(cond, 1);
    typedef int (*hook_fn)(void *, void *, void **);
    hook_fn hook = CALL(hook_fn, RVA_HOOK_CREATE);
    uint8_t *game = game_base();
    int ok = 0;                                               /* a zero: the updater did not find it in this game */
    if (check) ok |= !hook(game + check, (void *)server_hit, (void **)&g_srv.hit) && g_srv.hit;
    if (tick && owner) ok |= !hook(game + tick, (void *)server_shot, (void **)&g_srv.shot) && g_srv.shot;
    if (ok) g_srv.hitbox = hitbox;
}
