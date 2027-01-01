/*
 * Things in the bag, without opening it. Part of the bots block, included by build_26_71.h.
 *
 * Only for worlds that run on this computer. There the world's server keeps a bag of its own for you, and gives every stack a number. Whoever moves
 * a stack has to name its number. What the Items page, "Get them" and .dupe put into your bag had none on your side: each click
 * on it was refused, and the thing jumped back. So whenever something without a number lies there, the server is asked to send all
 * of the bag again, as it does when you join.
 * The bot needs no inventory screen there either: the server swaps places, several at once, and in Creative things simply come into the bag.
 */
#define RVA_MINECRAFT_GAME   0x3BA1C8u
#define RVA_GET_TRANSACTIONS 0x07A7E0u
#define RVA_ACTION_CTOR      0x040B80u   /* (action, slot, before, after, source) */
#define RVA_ACTION_ADD       0x0410E0u
#define RVA_ACTION_DTOR      0x0411B0u
#define RVA_STACK_CTOR       0x03C330u
#define RVA_STACK_ASSIGN     0x03C190u
#define RVA_STACK_DTOR       0x0412C0u
#define STACK_ROOM           0x140
#define STACK_NUMBER         0x80        /* the server's number for it; what kind of number at 0x90, 0 = the server's own */
#define VT_BAG_SET           0x60        /* Inventory: (place, stack) */
#define VT_BAG_ADD           0x58        /*            (stack): into the first empty place */
#define VT_BAG_EMPTY         0xE0        /*            (): which one that is, or -1 */
#define FROM_NOWHERE         99999

/* The server part runs in the server's thread (serverfly_26_71.h), the rest in yours: they only share this. You write down what is to be
 * done and set `busy`; the server does all of it in one of its ticks, sends the bag once, and takes `busy` away. */
enum { H_SWAP, H_CLEAR, H_KEEP, H_BACK, H_ENCHANT };                                     /* change places; throw away one single thing the bot has made; lay a thing of yours aside, and back */
#define H_MOST 12
static struct {
    volatile int there, busy, send, beats;                                    /* there: the server's side has been heard of; beats: it goes up with each of its ticks */
    int n, waited, tries, done_at, moving;                                    /* moving: places of the hotbar that are changing, a bit for each */
    uint32_t look;
    int64_t next;
    struct { int what, a, b; char name[34]; } op[H_MOST];
} g_hand;
static struct { uint8_t box[0x140] __attribute__((aligned(16))); volatile int on; int slot; uint8_t *level; } g_aside;      /* the server's alone, but for `on` */
static Enchants g_enchants_;                                                 /* for H_ENCHANT; not touched while `busy` */

static int own_world(void) {
    uint8_t *mg = PTR(dll_base(), RVA_MINECRAFT_GAME);
    return mg && readable(mg + OFF_MG_SERVER_INST, 8) && PTR(mg, OFF_MG_SERVER_INST) != 0;
}
static void stack_make(uint8_t *box, const uint8_t *from) {
    typedef void (*make_fn)(void *);
    typedef void (*copy_fn)(void *, const void *);
    memset(box, 0, STACK_ROOM);
    CALL(make_fn, RVA_STACK_CTOR)(box);
    CALL(copy_fn, RVA_STACK_ASSIGN)(box, from);
}
static int stack_bare(const uint8_t *s) { return item_of((uint8_t *)s) && readable(s, 0x98) && !U8(s, 0x90) && I32(s, STACK_NUMBER) <= 0; }
static void stack_none(uint8_t *box) { typedef void (*make_fn)(void *); memset(box, 0, STACK_ROOM); CALL(make_fn, RVA_STACK_CTOR)(box); }
static void stack_end(uint8_t *box) { typedef void (*fn)(void *); CALL(fn, RVA_STACK_DTOR)(box); }
static void stack_set(Hotbar *h, int slot, uint8_t *stack) { typedef void (*fn)(void *, int, void *); (*(fn **)h->container)[VT_BAG_SET / 8](h->container, slot, stack); }

/* ---- in the server's thread, for the server's copy of you ---- */
static int hand_wanted(void) { return 1; }                                    /* it also has to be known that the server is alive */
static int hand_is(uint8_t *stack, const char *want) { uint64_t n; const char *s = stack ? plain_name(item_of(stack), &n) : 0; return s && item_fits(want, s, n); }
static void hand_server(uint8_t *me) {
    typedef void (*send_fn)(void *, int);
    static uint8_t x[STACK_ROOM] __attribute__((aligned(16))), y[STACK_ROOM] __attribute__((aligned(16)));
    uint32_t send = ROOMY(MC_SEND_BAG);
    Hotbar h;
    g_hand.there = send != 0;
    g_hand.beats++;
    if (!send) { g_hand.busy = g_hand.send = 0; return; }
    if (g_hand.busy && hotbar(me, &h)) {
        int wait = 0;                                                         /* what has just been given is still on its way here */
        for (int i = 0; i < g_hand.n; i++) wait |= g_hand.op[i].what == H_SWAP && g_hand.op[i].name[0] && !hand_is(stack_in(&h, g_hand.op[i].a), g_hand.op[i].name);
        if (!wait || ++g_hand.waited > 12) {
            for (int i = 0; i < g_hand.n; i++) {
                int what = g_hand.op[i].what, a = g_hand.op[i].a, b = g_hand.op[i].b;
                uint8_t *p = stack_in(&h, a), *q = stack_in(&h, b);
                if (!p || !q) continue;
                if (what == H_SWAP && a != b && (!g_hand.op[i].name[0] || hand_is(p, g_hand.op[i].name))) {
                    stack_make(x, p); stack_make(y, q);
                    stack_set(&h, a, y); stack_set(&h, b, x);
                    stack_end(x); stack_end(y);
                }
                if ((what == H_CLEAR && hand_is(p, g_hand.op[i].name) && U8(p, 0x22) == 1) || (what == H_KEEP && !g_aside.on)) {
                    if (what == H_KEEP) { stack_make(g_aside.box, p); g_aside.slot = a; g_aside.level = PTR(me, OFF_LEVEL); }
                    stack_none(x);
                    stack_set(&h, a, x);
                    stack_end(x);
                    if (what == H_KEEP) g_aside.on = 1;
                }
                if (what == H_ENCHANT && hand_is(p, g_hand.op[i].name)) {     /* written here, others see it and it counts; on your side alone it would only be for show */
                    typedef void (*save_fn)(void *, void *);
                    struct { uint64_t slots; void *part[3][3]; } all;
                    memset(&all, 0, sizeof all);
                    all.part[0][0] = g_enchants_.row; all.part[0][1] = all.part[0][2] = g_enchants_.row + g_enchants_.n;
                    stack_make(x, p);
                    ((save_fn)(game_base() + ROOMY(MC_SAVE_ENCHANTS)))(x, &all);
                    stack_set(&h, a, x);
                    stack_end(x);
                }
                if (what == H_BACK && g_aside.on) {
                    if (g_aside.level == PTR(me, OFF_LEVEL)) { stack_set(&h, g_aside.slot, g_aside.box); stack_end(g_aside.box); }
                    g_aside.on = 0;
                }
            }
            g_hand.send = 1;
            __atomic_store_n(&g_hand.busy, 0, __ATOMIC_RELEASE);
        }
    }
    if (g_hand.send && !--g_hand.send) ((send_fn)(game_base() + send))(me, 0);
}

/* ---- in yours ---- */
static struct { char name[40][34]; int n; } g_gave;                           /* what the bot has made */
/* Every tick: is the server still the one of this world, and does something without a number lie in the bag? */
static struct { uint8_t *level; int beats; int64_t alive; } g_world_;
/* This computer runs the world, and has run it just now: not somebody else's world after your own. */
static int hand_alive(void) { return g_hand.there && own_world() && now_ms() - g_world_.alive < 3000; }
static void hand_tick(uint8_t *lp) {
    static int ticks;
    Hotbar h;
    if (g_world_.level != PTR(lp, OFF_LEVEL)) {                               /* another world: what was asked for in the last one is not for this one */
        g_world_.level = PTR(lp, OFF_LEVEL); g_world_.alive = 0;
        g_hand.n = g_hand.moving = g_hand.tries = 0; g_hand.next = 0;
        g_hand.busy = g_hand.send = g_hand.there = 0;
        g_gave.n = 0;
    }
    if (g_world_.beats != g_hand.beats) { g_world_.beats = g_hand.beats; g_world_.alive = now_ms(); }
    if (++ticks % 2 || !hand_alive() || g_hand.send || g_hand.busy || !hotbar(lp, &h)) return;      /* often: until then it can neither be dropped nor handed to anybody */
    int loose = 0;
    for (int i = 0; i < 36 && !loose; i++) loose = stack_bare(stack_in(&h, i));
    int64_t now = now_ms();
    if (!loose) { g_hand.tries = 0; return; }
    if (now < g_hand.next) return;
    if (g_hand.tries < 6) g_hand.tries++;
    g_hand.next = now + (200 << g_hand.tries);
    g_hand.send = 3;                                                          /* so many ticks later: the server has to have heard of it first */
}
static int hand_free(void) { return hand_alive() && !g_hand.busy; }
static void hand_op(int what, int a, int b, const char *name) {
    if (g_hand.n >= H_MOST) return;
    g_hand.op[g_hand.n].what = what; g_hand.op[g_hand.n].a = a; g_hand.op[g_hand.n].b = b;
    append(g_hand.op[g_hand.n++].name, 0, 34, name ? name : "");
    if (what == H_SWAP) g_hand.moving |= (a < 9 ? 1 << a : 0) | (b < 9 ? 1 << b : 0);
}
static void hand_begin(void) { g_hand.n = g_hand.waited = g_hand.moving = 0; }
static uint32_t bag_look(Hotbar *h);
static int hand_go(Hotbar *h) {
    if (!g_hand.n) return 0;
    g_hand.look = bag_look(h); g_hand.done_at = 0;
    __atomic_store_n(&g_hand.busy, 1, __ATOMIC_RELEASE);
    return 1;
}
/* Is the last of it still on its way to you? Until then your hotbar shows what the server's no longer has. */
static int hand_moving(Hotbar *h) {
    if (g_hand.busy) return 1;
    if (!g_hand.moving) return 0;
    if (!g_hand.done_at) g_hand.done_at = g_bot.now;
    if (bag_look(h) == g_hand.look && g_bot.now - g_hand.done_at < 12) return 1;
    g_hand.moving = 0;
    return 0;
}
/* One line of what the server is told: what a place held before and holds after. */
static void hand_report(uint8_t *manager, void *before, void *after) {
    typedef void *(*make_fn)(void *, int, void *, void *, void *);
    typedef void (*add_fn)(void *, void *, int);
    typedef void (*end_fn)(void *);
    static uint8_t action[0x240] __attribute__((aligned(16)));
    int32_t from[3] = {FROM_NOWHERE, 0xFF, 0};
    CALL(make_fn, RVA_ACTION_CTOR)(action, 0, before, after, from);
    CALL(add_fn, RVA_ACTION_ADD)(manager, action, 0);
    CALL(end_fn, RVA_ACTION_DTOR)(action);
}
/* The game's own list of everything there is in Creative: where that is in it, or 0. */
static uint8_t *creative_find(uint8_t *lp, const char *want) {
    uint8_t *a = PTR(lp, OFF_PLAYER_CREATIVE), *e = PTR(lp, OFF_PLAYER_CREATIVE + 8);
    if (e <= a || e - a > 0x80 * 20000 || !readable(a, 0x80) || !readable(e - 0x80, 0x80)) return 0;
    for (; a < e; a += 0x80) {
        uint64_t n;
        uint8_t **held = (uint8_t **)PTR(a, 8);                               /* whatever its count says */
        const char *s = readable(held, 8) && readable(*held, 0x230) ? plain_name(*held, &n) : 0;
        if (s && item_fits(want, s, n)) return a;
    }
    return 0;
}
/* Creative: so many of it, a stack at most, into the first empty place, the way the Items page gives things. What lies in a place already cannot be
 * written over like that: the server takes it back at once. Says where it lies, or -1. */
static int hand_add(uint8_t *lp, Hotbar *h, const char *want, int *count) {
    typedef uint8_t *(*get_fn)(void *);
    typedef uint8_t (*most_fn)(void *);
    typedef int (*empty_fn)(void *);
    typedef uint8_t (*add_fn)(void *, void *);
    static uint8_t box[STACK_ROOM] __attribute__((aligned(16)));
    uint8_t *from = creative_find(lp, want), *manager = CALL(get_fn, RVA_GET_TRANSACTIONS)(lp);
    int to = from && manager ? (*(empty_fn **)h->container)[VT_BAG_EMPTY / 8](h->container) : -1, k = 0;
    if (to < 0 || to > 35) return -1;
    stack_make(box, from);
    int most = *count > 1 ? ((most_fn)(game_base() + ROOMY(MC_MAX_STACK)))(box) : 1;
    if (*count > most) *count = most > 0 ? most : 1;
    U8(box, 0x22) = (uint8_t)*count;
    hand_report(manager, box, 0);
    (*(add_fn **)h->container)[VT_BAG_ADD / 8](h->container, box);            /* this tells the rest by itself */
    stack_end(box);
    if (*count == 1) {
        while (k < g_gave.n && !text_is(g_gave.name[k], want)) k++;
        if (k == g_gave.n) { if (g_gave.n == 40) k = g_gave.n = 0; append(g_gave.name[g_gave.n++], 0, 34, want); }
    }
    return to;
}
/* One of those the bot has made, alone in its place: that may go again. */
static int is_gift(uint8_t *stack) { if (!item_of(stack) || U8(stack, 0x22) != 1 || PTR(stack, 0x10)) return 0; for (int i = 0; i < g_gave.n; i++) if (hand_is(stack, g_gave.name[i])) return 1; return 0; }
/* Something of yours that makes room for a moment lies with the server: back with it. */
static void aside_back(void) {
    if (!g_aside.on || !hand_free()) return;
    Hotbar h;
    uint8_t *lp = local_player();
    if (!lp || !hotbar(lp, &h)) return;
    hand_begin(); hand_op(H_BACK, 0, 0, 0); hand_go(&h);
}
