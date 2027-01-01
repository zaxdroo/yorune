/*
 * What the added modules share: reaching the game, items, blocks, entities and drawing.
 * Included by yorune_extras_26_71.c and yorune_bots_26_71.c, which first say where they are (MY_RVA, MY_ENTRY).
 */
#define RVA_GAME_DATA        0x3BA1C0u
#define RVA_CLIENT_INSTANCE  0x3BA1D0u
#define RVA_LOCAL_PLAYER     0x3BA1D8u
#define RVA_IAT_BADREAD      0x33A0F8u
#define RVA_IAT_GETMODULE    0x339FD8u
#define RVA_CAN_USE_KEYS     0x09CDE0u
#define RVA_IS_LEFT_DOWN     0x09CE30u
#define RVA_FOREACH_ENTITY   0x09D160u
#define RVA_ADD_POPUP        0x09EA10u  /* (gameData, shared_ptr *out, title, text, bool) */
#define RVA_GET_NAME_TAG     0x07A120u
#define RVA_GET_ATTRIBUTE    0x07A140u
#define RVA_STACK_DAMAGE     0x03B6B0u  /* short used(ItemStack *) */
#define RVA_STACK_MAX_DAMAGE 0x03C170u  /* short max(ItemStack *) */
#define RVA_CLOCK_NOW_MS     0x0026A0u
#define RVA_OPERATOR_NEW     0x2BE4F0u
#define RVA_IMODULE_CTOR     0x181B10u
#define RVA_REG_BOOL         0x183920u
#define RVA_REG_FLOAT        0x18D320u
#define RVA_DEFAULT_COND     0x3D5A18u
#define RVA_PLAIN_VTABLE     0x317F50u  /* ToggleSounds: nothing but the base class's functions */
#define RVA_DO_NOTHING       0x015BB0u
#define RVA_REGISTER_OTHERS  0x41C080u  /* AutoMace and SwordBot, and before them the client's last one */
#define RVA_RBTREE_INSERT    0x03D7C0u
#define RVA_MAP2_INSERT      0x221790u
#define RVA_DRAW_SET_COLOR   0x00BCD0u
#define RVA_GET_TESSELLATOR  0x00BE90u
#define RVA_GET_SCREEN_CTX   0x00BEA0u
#define RVA_GET_UI_MATERIAL  0x00BEB0u
#define RVA_TESS_BEGIN       0x02E6E0u
#define RVA_TESS_COLOR       0x02ECD0u
#define RVA_TESS_VERTEX      0x02E890u
#define RVA_RENDER_MESH      0x037930u
#define RVA_DRAW_TEXT        0x00C1B0u
#define RVA_TEXT_WIDTH       0x00B2A0u
#define RVA_TEXT_HEIGHT      0x00BED0u
#define RVA_DRAW_FLUSH       0x00BF10u

/* the game, 26.71 */
#define MC_CREATE_PACKET     0x2B8A550u
#define MC_BREAK_SPEED       0x33A4D90u /* float(player, block): share of the block broken per tick, held item included */
#define MC_GAME_TYPE         0x33CEA30u /* int(player + 8) */
/* A game number that must have room to grow: always stored in four bytes, so the updater can change it. */
#define ROOMY(n) ({ uint32_t v_; __asm__("movl %1, %0" : "=r"(v_) : "i"(n)); v_; })
#define OFF_CI_SENDER        0x200u
#define OFF_CI_GUI           0x678u
#define OFF_LEVEL_HIT        0x1E8u
#define VT_SWING             0x368u
#define VT_SPRINT            0x470u
#define VT_ARMOR             0x4D8u
#define VT_ATTACK            0x78u
#define VT_BUILD             0x30u
#define OFF_REGISTRY         0x10u
#define OFF_ENTITY           0x18u
#define OFF_LEVEL            0x200u
#define OFF_CATEGORIES       0x240u     /* 1 = player, 2 = mob */
#define OFF_STATE            0x248u
#define OFF_REMOVED          0x299u
#define OFF_SUPPLIES         0x5F8u
#define OFF_GAME_MODE        0xAE0u
#define HASH_BLOCK_SOURCE    0xA2E26A5Au

typedef struct {
    union { char buf[16]; const char *ptr; } u;
    uint64_t size, cap;
} Str;

typedef struct { uint8_t *ptr, *ctrl; } Shared;

#ifndef OWN_BASES                                           /* a test says where the client and the game are */
static inline uint8_t *dll_base(void) {
    uint8_t *p;
    __asm__("leaq " MY_ENTRY "(%%rip), %0" : "=r"(p));
    return p - MY_RVA;
}

static uint8_t *game_base(void) {
    uint8_t *peb;
    __asm__("movq %%gs:0x60, %0" : "=r"(peb));
    return *(uint8_t **)(peb + 0x10);
}
#endif

#define CALL(type, rva)  ((type)(dll_base() + (rva)))
#define PTR(p, off)      (*(uint8_t **)((uint8_t *)(p) + (off)))
#define I32(p, off)      (*(int32_t *)((uint8_t *)(p) + (off)))
#define U32(p, off)      (*(uint32_t *)((uint8_t *)(p) + (off)))
#define U64(p, off)      (*(uint64_t *)((uint8_t *)(p) + (off)))
#define F32(p, off)      (*(float *)((uint8_t *)(p) + (off)))
#define U8(p, off)       (*((uint8_t *)(p) + (off)))

static int readable(const void *p, uint64_t n) {
    typedef int (*bad_fn)(const void *, uint64_t);
    if ((uint64_t)p < 0x10000u) return 0;
    return !(*(bad_fn *)(dll_base() + RVA_IAT_BADREAD))(p, n);
}

/* ---- text ---------------------------------------------------------------------------------------- */

static uint64_t length(const char *s) {
    uint64_t n = 0;
    while (s[n]) n++;
    return n;
}

static int append(char *out, int at, int cap, const char *s) {
    while (*s && at + 1 < cap) out[at++] = *s++;
    out[at] = 0;
    return at;
}

static int append_int(char *out, int at, int cap, int v) {
    char digits[12];
    int n = 0;
    if (v < 0) { at = append(out, at, cap, "-"); v = -v; }
    do { digits[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 11);
    while (n && at + 1 < cap) out[at++] = digits[--n];
    out[at] = 0;
    return at;
}

/* A string the client only reads or copies: long ones stay in our memory. */
static void make_str(Str *s, const char *text) {
    uint64_t n = length(text);
    s->size = n;
    if (n < 16) {
        for (uint64_t i = 0; i <= n; i++) s->u.buf[i] = text[i];
        s->cap = 15;
    } else {
        s->u.ptr = text;
        s->cap = n | 15;
    }
}

/* The game's std::string at p, or 0 if it does not look like one. */
static const char *str_at(const uint8_t *p, uint64_t limit, uint64_t *n) {
    if (!readable(p, 32)) return 0;
    uint64_t size = U64(p, 16), cap = U64(p, 24);
    if (!size || size > limit || cap < size || cap > 65536) return 0;
    const char *text = cap >= 16 ? *(const char *const *)p : (const char *)p;
    if (!readable(text, size)) return 0;
    *n = size;
    return text;
}

/* "minecraft:oak_log" -> "Oak Log" */
static void pretty(char *out, int cap, const char *s, uint64_t n) {
    uint64_t i = 0;
    for (uint64_t k = 0; k < n; k++)
        if (s[k] == ':') i = k + 1;
    int at = 0, up = 1;
    for (; i < n && at + 1 < cap; i++) {
        char c = s[i] == '_' ? ' ' : s[i];
        if (up && c >= 'a' && c <= 'z') c = (char)(c - 32);
        up = c == ' ';
        out[at++] = c;
    }
    out[at] = 0;
}

static void copy_n(char *out, int cap, const char *s, uint64_t n) {
    int at = 0;
    for (uint64_t i = 0; i < n && at + 1 < cap; i++) out[at++] = s[i];
    out[at] = 0;
}

/* ---- the player, items and blocks ------------------------------------------------------------------ */

static uint8_t *local_player(void) {
    uint8_t *lp = PTR(dll_base(), RVA_LOCAL_PLAYER);
    return readable(lp, 0xB70) ? lp : 0;
}

static int keys_usable(void) {
    typedef uint8_t (*fn)(void);
    return CALL(fn, RVA_CAN_USE_KEYS)() != 0;
}

static int left_down(void) {
    typedef uint8_t (*fn)(void);
    return CALL(fn, RVA_IS_LEFT_DOWN)() != 0;
}

static int64_t now_ms(void) {
    typedef int64_t (*fn)(void);
    return CALL(fn, RVA_CLOCK_NOW_MS)();
}

typedef struct { uint8_t *supplies, *container; } Hotbar;

static int hotbar(uint8_t *lp, Hotbar *h) {
    h->supplies = PTR(lp, OFF_SUPPLIES);
    if (!readable(h->supplies, 0xC0) || U8(h->supplies, 0xB0)) return 0;   /* 0xB0: hand hidden by the game */
    h->container = PTR(h->supplies, 0xB8);
    if (!readable(h->container, 8) || !readable(*(void **)h->container, 0x40)) return 0;
    int slot = I32(h->supplies, 0x10);
    return slot >= 0 && slot < 9;
}

static uint8_t *stack_in(Hotbar *h, int slot) {
    typedef uint8_t *(*fn)(void *, int);
    uint8_t *stack = (*(fn **)h->container)[0x38 / 8](h->container, slot);
    return readable(stack, 0x28) ? stack : 0;
}

/* The Item a stack is made of; 0 for an empty slot. */
static uint8_t *item_of(uint8_t *stack) {
    if (!stack || !U8(stack, 0x22)) return 0;
    uint8_t **weak = (uint8_t **)PTR(stack, 8);
    if (!readable(weak, 8) || !readable(*weak, 0x230)) return 0;
    return *weak;
}

static const char *item_name(uint8_t *item, uint64_t *n) {
    return str_at(item + 0xD8, 64, n);
}

/* Uses left before it breaks, or -1 for something that does not wear out. */
static int uses_left(uint8_t *stack) {
    typedef int16_t (*fn)(void *);
    int most = CALL(fn, RVA_STACK_MAX_DAMAGE)(stack);
    if (most <= 0) return -1;
    int left = most - CALL(fn, RVA_STACK_DAMAGE)(stack);
    return left < 0 ? 0 : left;
}

/* Selects a hotbar slot and tells the server, as pressing its number does. */
static void select_slot(Hotbar *h, int slot) {
    I32(h->supplies, 0x10) = slot;
    uint8_t *ci = PTR(dll_base(), RVA_CLIENT_INSTANCE);
    uint8_t *sender = readable(ci, 0x208) ? PTR(ci, OFF_CI_SENDER) : 0;
    if (!readable(sender, 8)) return;
    Shared packet = {0, 0};
    typedef void *(*create_fn)(Shared *, int);
    ((create_fn)(game_base() + MC_CREATE_PACKET))(&packet, 0x30);          /* PlayerHotbarPacket */
    if (packet.ptr) {
        I32(packet.ptr, 0x30) = slot;
        *(uint16_t *)(packet.ptr + 0x34) = 1;                                /* select it; container 0 */
        typedef void (*send_fn)(void *, void *);
        (*(send_fn **)sender)[0x20 / 8](sender, packet.ptr);
    }
    if (packet.ctrl) {
        typedef void (*free_fn)(void *);
        free_fn *vt = *(free_fn **)packet.ctrl;
        if (!__atomic_sub_fetch((int32_t *)(packet.ctrl + 8), 1, __ATOMIC_ACQ_REL)) {
            vt[0](packet.ctrl);
            if (!__atomic_sub_fetch((int32_t *)(packet.ctrl + 12), 1, __ATOMIC_ACQ_REL)) vt[1](packet.ctrl);
        }
    }
}

static uint8_t *block_source(uint8_t *lp) {
    uint8_t *reg = PTR(lp, OFF_REGISTRY);
    if (!readable(reg, 0x78)) return 0;
    uint32_t id = U32(lp, OFF_ENTITY);
    int64_t *buckets = (int64_t *)PTR(reg, 0x48);
    uint64_t count = (uint64_t)(PTR(reg, 0x50) - (uint8_t *)buckets) / 8;
    uint8_t *nodes = PTR(reg, 0x68), *storage = 0;
    if (!count || count > 0x10000 || !readable(buckets, count * 8)) return 0;
    int64_t at = buckets[(count - 1) & HASH_BLOCK_SOURCE];
    for (int i = 0; at != -1 && i < 1000; i++) {
        uint8_t *node = nodes + at * 32;
        if (!readable(node, 24)) return 0;
        if (U32(node, 8) == HASH_BLOCK_SOURCE) { storage = PTR(node, 0x10); break; }
        at = *(int64_t *)node;
    }
    if (!readable(storage, 0x60)) return 0;
    uint64_t page_no = (id & 0x3FFFF) >> 11;
    uint8_t **pages = (uint8_t **)PTR(storage, 8);
    if (page_no >= (uint64_t)(PTR(storage, 0x10) - (uint8_t *)pages) / 8 || !readable(pages + page_no, 8)) return 0;
    uint32_t *page = (uint32_t *)pages[page_no];
    if (!readable(page, 0x2000)) return 0;
    uint32_t packed = page[id & 0x7FF];
    if (((id & 0xFFFC0000u) ^ packed) >= 0x3FFFFu) return 0;
    uint8_t **data = (uint8_t **)PTR(storage, 0x50);
    uint32_t index = packed & 0x3FFFF;
    if (!readable(data + (index >> 7), 8)) return 0;
    uint8_t *element = data[index >> 7] + (index & 0x7F) * 16;
    if (!readable(element, 8)) return 0;
    uint8_t *source = *(uint8_t **)element;
    return readable(source, 8) ? source : 0;
}

/* What the crosshair is on: 0 = a block, 1 = an entity, -1 = nothing. */
static int looking_at(uint8_t *lp, uint8_t **hit) {
    uint8_t *level = PTR(lp, OFF_LEVEL);
    if (!readable(level, 0x1F0)) return -1;
    *hit = PTR(level, OFF_LEVEL_HIT);
    if (!readable(*hit, 0x40)) return -1;
    int kind = I32(*hit, 0x18);
    return kind == 0 || kind == 1 ? kind : -1;
}

static uint8_t *block_at(uint8_t *lp, const int32_t *pos) {
    uint8_t *source = block_source(lp);
    if (!source) return 0;
    uint8_t *game = game_base(), **vt = *(uint8_t ***)source;
    uint32_t image = U32(game, U32(game, 0x3C) + 0x50);
    if (!readable(vt, 24) || (uint64_t)(vt[2] - game) >= image) return 0;
    typedef uint8_t *(*fn)(void *, const int32_t *);
    uint8_t *block = ((fn)vt[2])(source, pos);
    return readable(block, 0x70) && readable(PTR(block, 0x68), 0x200) ? block : 0;
}

/* The block's "minecraft:..." name; where it sits is found once by looking, so no offset is assumed. */
__attribute__((section(".data"))) static int32_t g_name_off = -1;

static const char *block_name(uint8_t *block, uint64_t *n) {
    uint8_t *legacy = PTR(block, 0x68);
    for (int off = g_name_off < 0 ? 0 : g_name_off; off <= 0x1E0; off += 8) {
        const char *s = str_at(legacy + off, 80, n);
        if (s && *n > 10) {
            const char *want = "minecraft:";
            int k = 0;
            while (k < 10 && s[k] == want[k]) k++;
            if (k == 10) { g_name_off = off; return s; }
        }
        if (g_name_off >= 0) return s;       /* a block added by an add-on has its own prefix */
    }
    return 0;
}

static int ends(const char *s, uint64_t n, const char *with) {
    uint64_t k = length(with);
    if (n < k) return 0;
    for (uint64_t i = 0; i < k; i++)
        if (s[n - k + i] != with[i]) return 0;
    return 1;
}

static float health(uint8_t *actor) {
    typedef uint8_t *(*fn)(void *, int);
    uint8_t *a = CALL(fn, RVA_GET_ATTRIBUTE)(actor, 7);
    return readable(a, 0x80) ? F32(a, 0x7C) : -1.0f;
}

/* First line of an actor's name tag, without colour codes. */
static int name_tag(uint8_t *actor, char *out, int cap) {
    typedef uint8_t *(*fn)(void *);
    uint64_t n;
    const char *s = str_at(CALL(fn, RVA_GET_NAME_TAG)(actor), 1024, &n);
    int at = 0;
    out[0] = 0;
    if (!s) return 0;
    for (uint64_t i = 0; i < n && s[i] != '\n' && at + 1 < cap; i++) {
        if ((uint8_t)s[i] == 0xC2 && i + 2 < n && (uint8_t)s[i + 1] == 0xA7) { i += 2; continue; }
        out[at++] = s[i];
    }
    while (at && ((uint8_t)out[at - 1] & 0xC0) == 0x80 && n > (uint64_t)at) at--;   /* not half a letter */
    if (at && (uint8_t)out[at - 1] >= 0xC0) at--;
    out[at] = 0;
    return at;
}

static float distance(uint8_t *a, uint8_t *b) {
    float *p = (float *)PTR(a, OFF_STATE), *q = (float *)PTR(b, OFF_STATE);
    if (!readable(p, 12) || !readable(q, 12)) return 1e9f;
    float x = p[0] - q[0], y = p[1] - q[1], z = p[2] - q[2], r = x * x + y * y + z * z;
    __asm__("sqrtss %1, %0" : "=x"(r) : "x"(r));
    return r;
}

static void popup(const char *title, const char *text) {
    Str a, b;
    make_str(&a, title);
    make_str(&b, text);
    Shared out = {0, 0};
    typedef void *(*fn)(void *, Shared *, Str *, Str *, uint8_t);
    CALL(fn, RVA_ADD_POPUP)(dll_base() + RVA_GAME_DATA, &out, &a, &b, 0);
    if (out.ctrl && !__atomic_sub_fetch((int32_t *)(out.ctrl + 8), 1, __ATOMIC_ACQ_REL)) {
        typedef void (*free_fn)(void *);
        free_fn *vt = *(free_fn **)out.ctrl;
        vt[0](out.ctrl);
        if (!__atomic_sub_fetch((int32_t *)(out.ctrl + 12), 1, __ATOMIC_ACQ_REL)) vt[1](out.ctrl);
    }
}

/* ---- drawing: off-white cards with an ink outline, like the menu ------------------------------------ */

typedef struct { float r, g, b, a; } Color;
static uint8_t *g_tess;

static void draw_begin(void) {
    typedef void *(*get_fn)(void);
    typedef void (*color_fn)(float, float, float, float);
    typedef void (*begin_fn)(void *, uint8_t, int, uint8_t);
    CALL(color_fn, RVA_DRAW_SET_COLOR)(1.0f, 1.0f, 1.0f, 1.0f);
    g_tess = CALL(get_fn, RVA_GET_TESSELLATOR)();
    if (g_tess) CALL(begin_fn, RVA_TESS_BEGIN)(g_tess, 2, 0, 0);
}

static void draw_end(void) {
    typedef void *(*get_fn)(void);
    typedef void (*mesh_fn)(void *, void *, void *);
    void *material = CALL(get_fn, RVA_GET_UI_MATERIAL)(), *screen = CALL(get_fn, RVA_GET_SCREEN_CTX)();
    if (screen && g_tess && material) CALL(mesh_fn, RVA_RENDER_MESH)(screen, g_tess, material);
    g_tess = 0;
}

static void rect(float x0, float y0, float x1, float y1, Color c) {
    if (!g_tess || x1 <= x0 || y1 <= y0) return;
    typedef void (*color_fn)(void *, float, float, float, float);
    typedef void (*vertex_fn)(void *, float, float, float);
    CALL(color_fn, RVA_TESS_COLOR)(g_tess, c.r, c.g, c.b, c.a);
    vertex_fn v = CALL(vertex_fn, RVA_TESS_VERTEX);
    v(g_tess, x0, y1, 0.0f); v(g_tess, x1, y1, 0.0f); v(g_tess, x1, y0, 0.0f);
    v(g_tess, x1, y0, 0.0f); v(g_tess, x0, y0, 0.0f); v(g_tess, x0, y1, 0.0f);
}

#define INK    ((Color){0.10f, 0.09f, 0.10f, 1.0f})
#define PAPER  ((Color){0.96f, 0.94f, 0.90f, 0.95f})
#define RED    ((Color){0.86f, 0.22f, 0.22f, 1.0f})
#define GREY   ((Color){0.42f, 0.40f, 0.40f, 1.0f})

static void card(float x0, float y0, float x1, float y1) {
    rect(x0 - 1.2f, y0 - 1.2f, x1 + 1.2f, y1 + 1.2f, INK);
    rect(x0, y0, x1, y1, PAPER);
}

static float text_width(const char *s, float size) {
    Str t;
    make_str(&t, s);
    typedef float (*fn)(const Str *, float, int);
    return CALL(fn, RVA_TEXT_WIDTH)(&t, size, 3);
}

static float text_height(float size) {
    typedef float (*fn)(float, int);
    return CALL(fn, RVA_TEXT_HEIGHT)(size, 3);
}

static void text(float x, float y, const char *s, float size, Color c) {
    if (!s[0]) return;
    Str t;
    make_str(&t, s);
    float pos[2] = {x, y}, color[4] = {c.r, c.g, c.b, c.a};
    typedef void (*fn)(const float *, const Str *, const float *, float, float, int, uint8_t);
    CALL(fn, RVA_DRAW_TEXT)(pos, &t, color, size, c.a, 3, 0);
}

static void flush(void) {
    typedef void (*fn)(void);
    CALL(fn, RVA_DRAW_FLUSH)();
}

/* Only while playing: never over a menu. */
static int can_draw(float *w, float *h) {
    if (!local_player() || !keys_usable()) return 0;
    uint8_t *ci = PTR(dll_base(), RVA_CLIENT_INSTANCE);
    uint8_t *gui = readable(ci, 0x680) ? PTR(ci, OFF_CI_GUI) : 0;
    if (!readable(gui, 0x58)) return 0;
    *w = F32(gui, 0x50);
    *h = F32(gui, 0x54);
    return *w > 50.0f && *h > 50.0f;
}

/* ---- entities ---------------------------------------------------------------------------------------- */

#define MC_ACTOR_TYPES       0x4F6BA419u /* ActorTypeComponent, 4 bytes each */
#define MC_ACTOR_OWNERS      0x85B93800u /* ActorOwnerComponent: the Actor of every entity, 8 bytes each */
#define MC_ON_GROUND         0xC29078A0u /* flags: an entity either has them or not */
#define MC_IN_WATER          0x78E89F39u
#define TYPE_PLAYER          319
#define TYPE_CRYSTAL         71
#define OFF_TICKS            0x1C0u
#define OFF_HURT             0x1C4u      /* 10 when hurt, then counts down */
#define OFF_BOX              0x250u      /* {min[3], max[3]} */
#define OFF_ROTATION         0x258u      /* {pitch, yaw} */
#define RVA_GROUND_AHEAD     0x426D20u   /* yorune_fix: something to stand on there, and no lava? */
#define IMMUNE_TICKS         10          /* a target cannot be hurt again sooner */

static uint8_t *pool(uint8_t *reg, uint32_t key) {
    if (!readable(reg, 0x78)) return 0;
    int64_t *buckets = (int64_t *)PTR(reg, 0x48);
    uint64_t count = (uint64_t)(PTR(reg, 0x50) - (uint8_t *)buckets) / 8;
    uint8_t *nodes = PTR(reg, 0x68);
    if (!count || count > 0x10000 || !readable(buckets, count * 8)) return 0;
    int64_t at = buckets[(count - 1) & key];
    for (int i = 0; at != -1 && i < 1000; i++) {
        uint8_t *node = nodes + at * 32;
        if (!readable(node, 24)) return 0;
        if (U32(node, 8) == key) return readable(PTR(node, 0x10), 0x60) ? PTR(node, 0x10) : 0;
        at = *(int64_t *)node;
    }
    return 0;
}

/* The entity's place in a pool, or -1 when it does not have that component. */
static int place_in(uint8_t *storage, uint32_t id) {
    if (!storage) return -1;
    uint64_t page_no = (id & 0x3FFFF) >> 11;
    uint8_t **pages = (uint8_t **)PTR(storage, 8);
    if (page_no >= (uint64_t)(PTR(storage, 0x10) - (uint8_t *)pages) / 8 || !readable(pages + page_no, 8)) return -1;
    uint32_t *page = (uint32_t *)pages[page_no];
    if (!readable(page, 0x2000)) return -1;
    uint32_t packed = page[id & 0x7FF];
    return ((id & 0xFFFC0000u) ^ packed) < 0x3FFFFu ? (int)(packed & 0x3FFFF) : -1;
}

static uint8_t *element(uint8_t *storage, uint32_t id, uint32_t stride) {
    int i = place_in(storage, id);
    uint8_t **data = i < 0 ? 0 : (uint8_t **)PTR(storage, 0x50);
    if (!readable(data + (i >> 7), 8)) return 0;
    uint8_t *e = data[i >> 7] + (uint32_t)(i & 0x7F) * stride;
    return readable(e, stride) ? e : 0;
}

#define MC_ABILITIES         0x68B75D48u /* AbilitiesComponent; AB_... are places in its plain layer */
#define ABILITIES_SIZE       0x5B8u
#define AB_INSTANT_KIND      0x18Cu      /* 2 = yes or no */
#define AB_INSTANT           0x190u      /* blocks break at once and are never used up */
/* In Creative? Most worlds do not say so of the player: his mode is "the world's", 5. What he may do tells it then. */
static int creative_mode(uint8_t *lp) {
    typedef int (*type_fn)(void *);
    int type = ((type_fn)(game_base() + MC_GAME_TYPE))(lp + 8);
    if (type != 5) return type == 1;
    uint8_t *ab = element(pool(PTR(lp, OFF_REGISTRY), MC_ABILITIES), U32(lp, OFF_ENTITY), ABILITIES_SIZE);
    return ab && U8(ab, AB_INSTANT_KIND) == 2 && U8(ab, AB_INSTANT) == 1;
}

static int has(uint8_t *actor, uint32_t key) {
    return place_in(pool(PTR(actor, OFF_REGISTRY), key), U32(actor, OFF_ENTITY)) >= 0;
}

typedef struct { uint8_t *actor; int type; } Someone;
static Someone g_all[512];                                    /* filled afresh by whoever needs it */

/* Everyone in the world, up to `cap`. */
static int everyone(uint8_t *lp, Someone *out, int cap) {
    uint8_t *reg = PTR(lp, OFF_REGISTRY), *owners = pool(reg, MC_ACTOR_OWNERS), *types = pool(reg, MC_ACTOR_TYPES);
    if (!owners || !types) return 0;
    uint32_t *id = (uint32_t *)PTR(owners, 0x20), *end = (uint32_t *)PTR(owners, 0x28);
    if (end < id || end - id > 20000 || (end > id && !readable(id, (uint64_t)(end - id) * 4))) return 0;
    int n = 0;
    for (; id < end && n < cap; id++) {
        if (*id >= 0xFFFC0000u) continue;                     /* a freed place */
        uint8_t *owner = element(owners, *id, 8), *type = element(types, *id, 4);
        uint8_t *actor = owner ? *(uint8_t **)owner : 0;
        if (!type || !readable(actor, 0x2A0) || U8(actor, OFF_REMOVED)) continue;
        out[n].actor = actor;
        out[n++].type = I32(type, 0);
    }
    return n;
}

static float root(float v) {
    __asm__("sqrtss %1, %0" : "=x"(v) : "x"(v));
    return v;
}

static float sine(float x) {                                 /* good to about 0.001 */
    const float pi = 3.14159265f;
    while (x > pi) x -= 2.0f * pi;
    while (x < -pi) x += 2.0f * pi;
    float s = x * x;
    return x * (1.0f - s / 6.0f * (1.0f - s / 20.0f * (1.0f - s / 42.0f * (1.0f - s / 72.0f))));
}

static uint32_t dice(void) {
    __attribute__((section(".data"))) static uint32_t s = 0x9E3779B9u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

static float flat_distance(uint8_t *a, uint8_t *b, float *x, float *z) {
    float *p = (float *)PTR(a, OFF_STATE), *q = (float *)PTR(b, OFF_STATE);
    if (!readable(p, 36) || !readable(q, 36)) return 1e9f;
    *x = q[0] - p[0];
    *z = q[2] - p[2];
    return root(*x * *x + *z * *z);
}

/* the player's movement keys as the game is about to use them */
#define MOVE_JUMP(m)     ((m)[0x10] |= 0x80u)
#define MOVE_FORWARD     0x20u        /* in byte 0x11, with 0x01 sprint, 0x40 back, 0x80 left; right is 0x01 in 0x12 */


/* ---- blocks and tools -------------------------------------------------------------------------------- */

typedef struct { uint8_t *source; uint8_t *(*get)(void *, const int32_t *); } Blocks;

static int blocks_open(uint8_t *lp, Blocks *b) {
    uint8_t *game = game_base();
    b->source = block_source(lp);
    if (!b->source) return 0;
    uint8_t **vt = *(uint8_t ***)b->source;
    if (!readable(vt, 24) || (uint64_t)(vt[2] - game) >= U32(game, U32(game, 0x3C) + 0x50)) return 0;
    b->get = (uint8_t *(*)(void *, const int32_t *))vt[2];
    return 1;
}

static uint8_t *legacy_at(Blocks *b, int x, int y, int z) {
    int32_t pos[3] = {x, y, z};
    uint8_t *block = b->get(b->source, pos);
    if (!readable(block, 0x70)) return 0;
    uint8_t *legacy = PTR(block, 0x68);
    return readable(legacy, 0x200) ? legacy : 0;
}

/* Air, for placing into (or something an explosion passes through). Unreadable counts as solid. */
static int empty_at(Blocks *b, int x, int y, int z) {
    int32_t pos[3] = {x, y, z};
    uint8_t *block = b->get(b->source, pos);
    uint64_t n;
    if (!readable(block, 0x70) || !readable(PTR(block, 0x68), 0x200)) return 0;
    const char *s = block_name(block, &n);
    return s && ends(s, n, ":air");
}

static int down(float v) {
    int i = (int)v;
    return v < (float)i ? i - 1 : i;
}

static float break_speed(uint8_t *lp, uint8_t *block) {
    typedef float (*fn)(void *, void *);
    return ((fn)(game_base() + MC_BREAK_SPEED))(lp, block);
}

#define RVA_AIMED_AT  0x03C520u  /* the entity under the crosshair */
#define VT_ITEM_DAMAGE 0x120u    /* Item::getAttackDamage */
/* Twice the damage, and one more for a sword: it wins against an axe that hits as hard. */
static int weapon_score(uint8_t *stack) {
    typedef int (*fn)(void *);
    uint8_t *item = item_of(stack);
    uint64_t n;
    if (!item || !readable(*(void **)item, VT_ITEM_DAMAGE + 8)) return 0;
    int damage = (*(fn **)item)[VT_ITEM_DAMAGE / 8](item);
    if (damage <= 0 || damage > 1000) return 0;
    const char *s = item_name(item, &n);
    return damage * 2 + (s && ends(s, n, "sword"));
}


typedef Str *(*name_fn)(void *, Str *);
#define NAME(id, words) static Str *id(void *self, Str *out) { (void)self; make_str(out, words); return out; }
