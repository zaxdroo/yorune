/*
 * Fly on the server's side. In a world that runs on this computer the server moves its own copy of you, from the keys you
 * press, and compares: whoever is somewhere else is put back, and whoever says they fly without being allowed to is told
 * to stop. While Fly is on, the server's copy of you flies too, and the place you say you are at counts, unless it is too far
 * from the server's own (it just teleported you). Other people's servers run elsewhere: nothing here happens for them.
 * The hook runs in the server's thread, for every player and tick, right where the server compares the two places.
 */
#define RVA_FLY_TABLE        0x304880u   /* Fly's functions: how to know its module */
#define MC_MOVE_CHECK        0xC9C96C0u  /* (entity, what the player told, who to answer, its rules, vehicle, its state, the view) */
#define MC_FALL_DISTANCE     0xCE6B34F6u /* float */
#define MC_PASSENGER         0x98E40C0Eu
#define MC_GAME_KINDS        0x88D3EDDFu /* int: 0 survival, 1 creative, 6 spectator */
#define MC_ABILITIES         0x68B75D48u /* AbilitiesComponent; AB_... are places in its plain layer */
#define ABILITIES_SIZE       0x5B8u
#define FLY_SPEED            0x6Cu
#define FLY_MODE             0xC0u       /* 0 = Creative, 6 = LifeBoat: these two use the game's own flying */
#define NORMAL_SPEED         0.05f
#define RULE_FAR             8           /* float: how far off (squared) the player's own place is still taken */
#define RULE_ON              0xC         /* byte: is it taken at all? */

typedef uint64_t (*move_fn)(uint32_t *, uint8_t *, void *, uint8_t *, void *, float *, uint8_t **);
static struct {
    uint8_t *fly, wanted;                                     /* wanted: the switch in the menu */
    move_fn check;
    uint8_t *who;                                             /* the server's copy of you that was made to fly */
    int fresh;                                                /* ticks since then in which nothing takes it away again */
    int32_t type;                                             /* how it was before */
    uint8_t may_kind, may, speed_kind;
    float speed;
} g_sky;

static uint8_t *abilities(uint8_t *reg, uint32_t id) { return element(pool(reg, MC_ABILITIES), id, ABILITIES_SIZE); }

static int32_t game_type(uint8_t *reg, uint32_t id) {
    uint8_t *t = element(pool(reg, MC_GAME_KINDS), id, 4);
    return t ? *(int32_t *)t : -1;
}

static void sky_give(uint8_t *me, uint8_t *reg, uint32_t id) {
    uint8_t *ab = abilities(reg, id), *lp = PTR(dll_base(), RVA_LOCAL_PLAYER);
    if (!ab) return;
    if (g_sky.who != me) {
        g_sky.who = me;
        g_sky.fresh = 30;
        g_sky.type = game_type(reg, id);
        g_sky.may_kind = U8(ab, AB_MAY_FLY_KIND);
        g_sky.may = U8(ab, AB_MAY_FLY);
        g_sky.speed_kind = U8(ab, AB_SPEED_KIND);
        g_sky.speed = F32(ab, AB_SPEED);
    }
    uint8_t *mine = readable(lp, 0x2A0) ? abilities(PTR(lp, OFF_REGISTRY), U32(lp, OFF_ENTITY)) : 0;
    uint8_t now = 1;                                          /* jumping twice stops and starts it, as in Creative */
    if (g_sky.fresh > 0) g_sky.fresh--;
    else if (mine) now = U8(mine, AB_FLYING) != 0;
    U8(ab, AB_FLYING_KIND) = 2;
    U8(ab, AB_FLYING) = now;
    U8(ab, AB_MAY_FLY_KIND) = 2;
    U8(ab, AB_MAY_FLY) = 1;
    U8(ab, AB_SPEED_KIND) = 3;
    F32(ab, AB_SPEED) = F32(g_sky.fly, FLY_SPEED) * NORMAL_SPEED;
}

static void sky_take(uint8_t *me, uint8_t *reg, uint32_t id) {
    uint8_t *ab = g_sky.who == me ? abilities(reg, id) : 0;
    g_sky.who = 0;
    if (!ab) return;
    int32_t type = game_type(reg, id);
    U8(ab, AB_FLYING) = 0;
    U8(ab, AB_MAY_FLY_KIND) = g_sky.may_kind;
    U8(ab, AB_MAY_FLY) = type == g_sky.type ? g_sky.may : type == 1 || type == 6;       /* the game mode was changed meanwhile */
    U8(ab, AB_SPEED_KIND) = g_sky.speed_kind;
    F32(ab, AB_SPEED) = g_sky.speed;
}

static uint64_t server_move(uint32_t *entity, uint8_t *told, void *user, uint8_t *rules, void *ride, float *state, uint8_t **view) {
    typedef uint8_t (*fn)(void *);
    uint8_t *m = g_sky.fly, *reg, *owner, *me = 0;
    int on = m && g_sky.wanted && (*(fn **)m)[0xC8 / 8](m), hand = hand_wanted();
    if ((on || g_sky.who || hand) && readable(entity, 4) && readable(view, 8) && *view) {
        reg = *view + 0x30;
        owner = element(pool(reg, MC_ACTOR_OWNERS), *entity, 8);
        me = owner ? *(uint8_t **)owner : 0;
        if (!readable(me, 0x600) || PTR(me, OFF_REGISTRY) != reg || U8(me, OFF_REMOVED) || !on_server(me) || !is_me(me)) me = 0;
    }
    if (!me) return g_sky.check(entity, told, user, rules, ride, state, view);
    if (hand) hand_server(me);
    int mode = I32(m, FLY_MODE);
    if (on && (mode == 0 || mode == 6)) sky_give(me, reg, *entity);
    else if (g_sky.who) sky_take(me, reg, *entity);
    if (!on || has(me, MC_PASSENGER) || !readable(rules, 0x20)) return g_sky.check(entity, told, user, rules, ride, state, view);
    uint8_t *fall = element(pool(reg, MC_FALL_DISTANCE), *entity, 4);
    if (fall) *(float *)fall = 0.0f;
    uint8_t *lp = PTR(dll_base(), RVA_LOCAL_PLAYER);
    float *mine = readable(lp, 0x2A0) ? (float *)PTR(lp, OFF_STATE) : 0, fast = 0.0f;
    if (readable(mine, 36)) fast = root(mine[6] * mine[6] + mine[7] * mine[7] + mine[8] * mine[8]);
    if (!(fast >= 0.0f && fast < 20.0f)) fast = 20.0f;
    float was = F32(rules, RULE_FAR), far = (fast + 4.0f) * (fast + 4.0f);
    uint8_t took = U8(rules, RULE_ON);
    if (took != 1 || !(was >= far)) {
        F32(rules, RULE_FAR) = far;
        U8(rules, RULE_ON) = 1;
    }
    uint64_t r = g_sky.check(entity, told, user, rules, ride, state, view);
    F32(rules, RULE_FAR) = was;
    if (took != 1) U8(rules, RULE_ON) = took;                 /* otherwise the game has used it up itself */
    return r;
}

/* Runs while the client sets itself up, like server_hits_start. */
static void server_fly_start(uint8_t *fly) {
    uint32_t check = ROOMY(MC_MOVE_CHECK);
    if (!fly || !check || g_sky.fly) return;                  /* a zero: the updater did not find it in this game */
    typedef int (*hook_fn)(void *, void *, void **);
    if (CALL(hook_fn, RVA_HOOK_CREATE)(game_base() + check, (void *)server_move, (void **)&g_sky.check) || !g_sky.check) return;
    Str a, b;
    uint64_t cond[8];
    make_str(&a, "ServerSide");
    make_str(&b, "In your worlds");
    g_sky.wanted = 1;
    condition(cond, 0);
    typedef void (*reg_fn)(void *, Str *, Str *, uint8_t *, uint8_t, void *);
    CALL(reg_fn, RVA_REG_BOOL)(fly, &a, &b, &g_sky.wanted, 1, cond);
    condition(cond, 1);
    g_sky.fly = fly;
}
