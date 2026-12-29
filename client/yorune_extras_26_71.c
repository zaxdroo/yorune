/*
 * Extra modules: AutoTool, Refill, ToolSaver, BlockInfo, PlayerAlert, LowHealth, and for PvP Criticals, WTap,
 * JumpReset, TargetStrafe, CrystalAura, TargetHUD.
 *
 * Built by build_extras.sh into a flat blob that patch_yorune_26_71.py places at .cgui + 0x29000.
 * They are registered like the client's own modules, so the menu, module list, keybinds and saved
 * settings treat them the same. No imports and no relocations: everything is reached from the DLL base.
 * Setting names and tooltips stay within 15 letters: the client may free longer ones.
 */
#include <stdint.h>

#define EXTRAS_RVA           0x451000u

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

void extras_register(void *manager);

__attribute__((naked, section(".text.entry")))
void extras_entry_table(void) {
    __asm__(".p2align 3\n jmp extras_register\n");
}

static inline uint8_t *dll_base(void) {
    uint8_t *p;
    __asm__("leaq extras_entry_table(%%rip), %0" : "=r"(p));
    return p - EXTRAS_RVA;
}

static uint8_t *game_base(void) {
    uint8_t *peb;
    __asm__("movq %%gs:0x60, %0" : "=r"(peb));
    return *(uint8_t **)(peb + 0x10);
}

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

/* ---- AutoTool ---------------------------------------------------------------------------------------- */

#define AT_SWAP_BACK  0x60u
#define AT_SAVE       0x61u
#define AT_KEEP       0x64u

/* -1 = none. `ours` is the slot AutoTool chose, `before` the one to go back to. */
__attribute__((section(".data"))) static struct { int ours, before, idle; } g_tool = {-1, -1, 0};

static float break_speed(uint8_t *lp, uint8_t *block) {
    typedef float (*fn)(void *, void *);
    return ((fn)(game_base() + MC_BREAK_SPEED))(lp, block);
}

static void autotool_stop(void *self) {
    (void)self;
    g_tool.ours = g_tool.before = -1;
    g_tool.idle = 0;
}

static void autotool_tick(void *self, void *gm) {
    uint8_t *lp = local_player(), *hit;
    Hotbar h;
    if (!lp || PTR(gm, 8) != lp || !hotbar(lp, &h)) return;
    int slot = I32(h.supplies, 0x10);
    if (g_tool.ours >= 0 && slot != g_tool.ours) autotool_stop(self);        /* the player picked another slot */

    int breaking = keys_usable() && left_down() && looking_at(lp, &hit) == 0;
    if (!breaking) {
        if (g_tool.ours >= 0 && ++g_tool.idle >= 6) {
            if (U8(self, AT_SWAP_BACK) && g_tool.before >= 0) select_slot(&h, g_tool.before);
            autotool_stop(self);
        }
        return;
    }
    g_tool.idle = 0;
    typedef int (*type_fn)(void *);
    if (((type_fn)(game_base() + MC_GAME_TYPE))(lp + 8) == 1) return;          /* creative breaks at once */
    int32_t pos[3] = {I32(hit, 0x20), I32(hit, 0x24), I32(hit, 0x28)};
    uint8_t *block = block_at(lp, pos);
    if (!block) return;

    int keep = (int)F32(self, AT_KEEP), best = slot;
    float now = 0.0f, most = 0.0f;
    for (int i = 0; i < 9; i++) {
        int s = i == 0 ? slot : i <= slot ? i - 1 : i;                       /* the held one first */
        uint8_t *stack = stack_in(&h, s);
        int worn = 0;
        if (U8(self, AT_SAVE) && item_of(stack)) {
            int left = uses_left(stack);
            worn = left >= 0 && left <= keep;
        }
        I32(h.supplies, 0x10) = s;                                           /* the game looks at what is held */
        float speed = worn ? 0.0f : break_speed(lp, block);
        if (!(speed >= 0.0f && speed < 1e6f)) speed = 0.0f;
        if (s == slot) now = most = speed;
        else if (speed > most * 1.02f + 1e-7f) { most = speed; best = s; }
    }
    I32(h.supplies, 0x10) = slot;
    if (best == slot || most <= now * 1.05f) return;
    if (g_tool.before < 0) g_tool.before = slot;
    select_slot(&h, best);
    g_tool.ours = best;
}

/* ---- Refill ------------------------------------------------------------------------------------------ */

static struct { uint8_t *item, *block; int slot; } g_refill;

static void refill_stop(void *self) {
    (void)self;
    g_refill.item = 0;
}

static void refill_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    Hotbar h;
    if (!lp || PTR(gm, 8) != lp || !hotbar(lp, &h)) return;
    if (!keys_usable()) { refill_stop(self); return; }                        /* moving things in an inventory */
    int slot = I32(h.supplies, 0x10);
    uint8_t *stack = stack_in(&h, slot), *item = item_of(stack);
    if (item) {
        g_refill.item = item;
        g_refill.block = PTR(stack, 0x18);
        g_refill.slot = slot;
        return;
    }
    if (!g_refill.item || g_refill.slot != slot) { refill_stop(self); return; }
    for (int s = 0; s < 9; s++) {
        uint8_t *other = s == slot ? 0 : stack_in(&h, s);
        if (item_of(other) == g_refill.item && PTR(other, 0x18) == g_refill.block) { select_slot(&h, s); break; }
    }
    refill_stop(self);
}

/* ---- ToolSaver ---------------------------------------------------------------------------------------- */

#define TS_SWAP       0x60u
#define TS_WARN       0x64u
#define TS_KEEP       0x68u

static struct { uint8_t *item; int slot, last, warned; } g_saver;

static void saver_stop(void *self) {
    (void)self;
    g_saver.item = 0;
}

static void saver_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    Hotbar h;
    if (!lp || PTR(gm, 8) != lp || !hotbar(lp, &h)) return;
    int slot = I32(h.supplies, 0x10);
    uint8_t *stack = stack_in(&h, slot), *item = item_of(stack);
    int left = item ? uses_left(stack) : -1;
    if (left < 0) { saver_stop(self); return; }
    if (item != g_saver.item || slot != g_saver.slot || left > g_saver.last) g_saver.warned = 0;
    g_saver.item = item;
    g_saver.slot = slot;
    g_saver.last = left;

    char name[40] = "Tool", message[80];
    uint64_t n;
    const char *raw = item_name(item, &n);
    if (raw) pretty(name, sizeof name, raw, n);
    if (U8(self, TS_SWAP) && left <= (int)F32(self, TS_KEEP)) {
        for (int pass = 0; pass < 2; pass++)                                  /* something that cannot break, else anything */
            for (int s = 0; s < 9; s++) {
                uint8_t *other = stack_in(&h, s);
                int uses = s == slot ? 0 : item_of(other) ? uses_left(other) : -1;
                if (uses >= 0 && (pass == 0 || uses <= (int)F32(self, TS_KEEP))) continue;
                select_slot(&h, s);
                int at = append(message, 0, sizeof message, name);
                at = append(message, at, sizeof message, " put away: ");
                at = append_int(message, at, sizeof message, left);
                append(message, at, sizeof message, " uses left");
                popup("ToolSaver", message);
                saver_stop(self);
                return;
            }
    }
    if (left <= (int)F32(self, TS_WARN) && !g_saver.warned) {
        g_saver.warned = 1;
        int at = append(message, 0, sizeof message, name);
        at = append(message, at, sizeof message, ": ");
        at = append_int(message, at, sizeof message, left);
        append(message, at, sizeof message, " uses left");
        popup("ToolSaver", message);
    }
}

/* ---- BlockInfo ---------------------------------------------------------------------------------------- */

#define BI_ID         0x60u
#define BI_PROGRESS   0x61u
#define BI_ENTITIES   0x62u

static struct { char name[48], detail[80]; float progress; int show; } g_info;

static void info_stop(void *self) {
    (void)self;
    g_info.show = 0;
}

static void info_tick(void *self, void *gm) {
    uint8_t *lp = local_player(), *hit;
    g_info.show = 0;
    if (!lp || PTR(gm, 8) != lp) return;
    int kind = looking_at(lp, &hit);
    g_info.progress = 0.0f;
    g_info.detail[0] = 0;
    if (kind == 0) {
        int32_t pos[3] = {I32(hit, 0x20), I32(hit, 0x24), I32(hit, 0x28)};
        uint8_t *block = block_at(lp, pos);
        uint64_t n;
        const char *raw = block ? block_name(block, &n) : 0;
        if (!raw || ends(raw, n, ":air")) return;
        pretty(g_info.name, sizeof g_info.name, raw, n);
        if (U8(self, BI_ID)) copy_n(g_info.detail, sizeof g_info.detail, raw, n);
        float done = F32(gm, 0x24);
        if (U8(self, BI_PROGRESS) && left_down() && done > 0.0f && done <= 1.0f) g_info.progress = done;
        g_info.show = 1;
    } else if (kind == 1 && U8(self, BI_ENTITIES)) {
        typedef uint8_t *(*fn)(void *);
        uint8_t *actor = CALL(fn, 0x03C520u)(PTR(lp, OFF_LEVEL));
        if (!readable(actor, 0x2A0) || U8(actor, OFF_REMOVED)) return;
        uint8_t is = U8(actor, OFF_CATEGORIES);
        if (!(is & 3)) return;
        if (!name_tag(actor, g_info.name, sizeof g_info.name)) append(g_info.name, 0, sizeof g_info.name, is & 1 ? "Player" : "Mob");
        float hp = health(actor);
        int at = 0;
        if (hp >= 0.0f && hp < 100000.0f) {
            at = append_int(g_info.detail, at, sizeof g_info.detail, (int)(hp + 0.99f));
            at = append(g_info.detail, at, sizeof g_info.detail, " health, ");
        }
        at = append_int(g_info.detail, at, sizeof g_info.detail, (int)(distance(lp, actor) + 0.5f));
        append(g_info.detail, at, sizeof g_info.detail, " blocks away");
        g_info.show = 1;
    }
}

static void info_draw(void *self, void *ctx) {
    (void)self, (void)ctx;
    float w, h;
    if (!g_info.show || !can_draw(&w, &h)) return;
    float big = 1.0f, small = 0.72f, a = text_width(g_info.name, big), b = text_width(g_info.detail, small);
    if (!g_info.detail[0]) b = 0.0f;
    float wide = (a > b ? a : b) + 16.0f, x = (w - wide) * 0.5f, y = 8.0f;
    float line = text_height(big), under = b > 0.0f ? text_height(small) + 1.0f : 0.0f, tall = line + under + 7.0f;
    draw_begin();
    card(x, y, x + wide, y + tall);
    if (g_info.progress > 0.0f) rect(x, y + tall - 2.2f, x + wide * g_info.progress, y + tall, RED);
    draw_end();
    text((w - a) * 0.5f, y + 3.0f, g_info.name, big, INK);
    if (b > 0.0f) text((w - b) * 0.5f, y + 3.5f + line, g_info.detail, small, GREY);
    flush();
}

/* ---- PlayerAlert ---------------------------------------------------------------------------------------- */

#define PA_LIST       0x60u
#define PA_POPUP      0x61u
#define PA_RANGE      0x64u

#define MOST_SHOWN    6
#define MOST_KNOWN    48

typedef struct { char name[32]; float away; } Near;
typedef struct { uint8_t *actor; int seen; } Known;       /* only compared, never read through */
static struct { Near near[MOST_SHOWN]; int count; Known known[MOST_KNOWN]; int tick; uint8_t *me; } g_alert;

typedef struct { void **vt; void *ctx; uint64_t pad[5]; void *self_ptr; } Function;   /* MSVC std::function */
typedef struct { uint8_t *lp; float range; int pops; char first[32]; float away; } Search;

static void alert_actor(void *fn, uint8_t **actor_ptr, uint8_t *regular) {
    (void)regular;
    Search *s = ((Function *)fn)->ctx;
    uint8_t *actor = *actor_ptr;
    if (!actor || actor == s->lp || !readable(actor, 0x2A0) || !(U8(actor, OFF_CATEGORIES) & 1) || U8(actor, OFF_REMOVED)) return;
    float away = distance(s->lp, actor);
    Known *mine = 0, *oldest = &g_alert.known[0];
    for (int i = 0; i < MOST_KNOWN; i++) {
        Known *k = &g_alert.known[i];
        if (k->actor == actor) { mine = k; break; }
        if (k->seen < oldest->seen) oldest = k;
    }
    if (away > s->range * (mine ? 1.2f : 1.0f)) {            /* a little slack, so the edge does not flicker */
        if (mine) mine->actor = 0;
        return;
    }
    Near now;
    now.away = away;
    if (!name_tag(actor, now.name, sizeof now.name)) append(now.name, 0, sizeof now.name, "Player");
    if (!mine) {
        mine = oldest;
        mine->actor = actor;
        if (!s->pops++) {
            for (int i = 0; i < 32; i++) s->first[i] = now.name[i];
            s->away = away;
        }
    }
    mine->seen = g_alert.tick;
    int at = g_alert.count < MOST_SHOWN ? g_alert.count++ : MOST_SHOWN;   /* keep the nearest few, in order */
    while (at > 0 && g_alert.near[at - 1].away > away) {
        if (at < MOST_SHOWN) g_alert.near[at] = g_alert.near[at - 1];
        at--;
    }
    if (at < MOST_SHOWN) g_alert.near[at] = now;
}

static void alert_stop(void *self) {
    (void)self;
    g_alert.count = 0;
    g_alert.tick = 0;
    for (int i = 0; i < MOST_KNOWN; i++) g_alert.known[i].actor = 0, g_alert.known[i].seen = 0;
}

static void alert_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    if (lp != g_alert.me) { alert_stop(self); g_alert.me = lp; }              /* another world */
    if (++g_alert.tick % 4) return;                                          /* five times a second is plenty */
    g_alert.count = 0;
    Search s;
    s.lp = lp;
    s.range = F32(self, PA_RANGE);
    s.pops = 0;
    void *vt[3] = {0, 0, (void *)&alert_actor};
    Function fn = {vt, &s, {0, 0, 0, 0, 0}, 0};
    fn.self_ptr = &fn;
    typedef void (*each_fn)(void *, void *);
    CALL(each_fn, RVA_FOREACH_ENTITY)(dll_base() + RVA_GAME_DATA, &fn);
    for (int i = 0; i < MOST_KNOWN; i++)                                      /* gone: tell again if they return */
        if (g_alert.known[i].actor && g_alert.tick - g_alert.known[i].seen > 60) g_alert.known[i].actor = 0;
    if (!s.pops || !U8(self, PA_POPUP)) return;
    char message[96];
    int at = append(message, 0, sizeof message, s.first);
    at = append(message, at, sizeof message, " is ");
    at = append_int(message, at, sizeof message, (int)(s.away + 0.5f));
    at = append(message, at, sizeof message, " blocks away");
    if (s.pops > 1) {
        at = append(message, at, sizeof message, " (+");
        at = append_int(message, at, sizeof message, s.pops - 1);
        append(message, at, sizeof message, " more)");
    }
    popup("PlayerAlert", message);
}

static void alert_draw(void *self, void *ctx) {
    (void)ctx;
    float w, h;
    if (!U8(self, PA_LIST) || !g_alert.count || !can_draw(&w, &h)) return;
    float size = 0.85f, line = text_height(size) + 2.0f, wide = 0.0f;
    char away[MOST_SHOWN][12];
    for (int i = 0; i < g_alert.count; i++) {
        append(away[i], append_int(away[i], 0, 12, (int)(g_alert.near[i].away + 0.5f)), 12, "m");
        float t = text_width(g_alert.near[i].name, size) + text_width(away[i], size) + 10.0f;
        if (t > wide) wide = t;
    }
    float x = 6.0f, tall = line * (float)g_alert.count + 6.0f, y = (h - tall) * 0.5f;
    draw_begin();
    card(x, y, x + wide + 12.0f, y + tall);
    rect(x, y, x + 2.4f, y + tall, RED);
    draw_end();
    for (int i = 0; i < g_alert.count; i++) {
        float row = y + 3.0f + line * (float)i;
        text(x + 7.0f, row, g_alert.near[i].name, size, INK);
        text(x + wide + 7.0f - text_width(away[i], size), row, away[i], size, GREY);
    }
    flush();
}

/* ---- LowHealth -------------------------------------------------------------------------------------------- */

#define LH_BORDER     0x60u
#define LH_POPUP      0x61u
#define LH_BELOW      0x64u

static struct { float hp; int low; } g_low;

static void low_stop(void *self) {
    (void)self;
    g_low.low = 0;
}

static void low_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    float hp = health(lp), below = F32(self, LH_BELOW);
    int was = g_low.low;
    g_low.hp = hp;
    g_low.low = hp > 0.0f && hp <= (was ? below + 1.0f : below);              /* one point of slack */
    if (!g_low.low || was || !U8(self, LH_POPUP)) return;
    char message[40];
    int at = append_int(message, 0, sizeof message, (int)(hp + 0.99f));
    append(message, at, sizeof message, " health left");
    popup("LowHealth", message);
}

static void low_draw(void *self, void *ctx) {
    (void)ctx;
    float w, h;
    if (!g_low.low || !can_draw(&w, &h)) return;
    float beat = (float)(now_ms() % 900) / 900.0f;
    beat = beat < 0.5f ? beat * 2.0f : 2.0f - beat * 2.0f;                     /* 0 .. 1 .. 0 */
    char label[24];
    append(label, append_int(label, append(label, 0, sizeof label, "Low health: "), sizeof label, (int)(g_low.hp + 0.99f)), sizeof label, "");
    float size = 1.05f, wide = text_width(label, size), tall = text_height(size), x = (w - wide) * 0.5f, y = h * 0.66f;
    draw_begin();
    if (U8(self, LH_BORDER)) {
        float t = 3.0f + 3.0f * beat;
        Color c = RED;
        c.a = 0.35f + 0.45f * beat;
        rect(0.0f, 0.0f, w, t, c);
        rect(0.0f, h - t, w, h, c);
        rect(0.0f, t, t, h - t, c);
        rect(w - t, t, w, h - t, c);
    }
    card(x - 7.0f, y - 3.0f, x + wide + 7.0f, y + tall + 3.0f);
    draw_end();
    text(x, y, label, size, RED);
    flush();
}

/* ---- fighting: shared by the PvP modules --------------------------------------------------------------------- */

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

/* What every PvP module wants to know. The first one to run in a tick brings it up to date. */
static struct {
    uint8_t *me, *target;
    int stamp;               /* the player's tick it was updated in */
    int since_attack;        /* ticks since the last click on the target */
    int since_hit;           /* ticks since the last one that could hurt */
    int combo;               /* those in a row without being hurt back */
    int my_hurt;             /* hurt timer last tick */
    int just_hurt;           /* hurt this very tick */
} g_fight;

static void fight_tick(uint8_t *lp) {
    int now = I32(lp, OFF_TICKS);
    if (g_fight.me == lp && g_fight.stamp == now) return;
    if (g_fight.me != lp) { g_fight.target = 0; g_fight.me = lp; g_fight.my_hurt = 0; g_fight.combo = 0; }
    g_fight.stamp = now;
    if (g_fight.since_attack < 10000) g_fight.since_attack++;
    if (g_fight.since_hit < 10000) g_fight.since_hit++;
    int hurt = I32(lp, OFF_HURT);
    g_fight.just_hurt = hurt > g_fight.my_hurt && hurt >= 8;
    g_fight.my_hurt = hurt;
    if (g_fight.just_hurt) g_fight.combo = 0;
    if (!g_fight.target) return;
    int n = everyone(lp, g_all, 512), found = 0;             /* is the target still there? its memory may be gone */
    for (int i = 0; i < n; i++) found |= g_all[i].actor == g_fight.target;
    if (!found || g_fight.since_attack > 100) { g_fight.target = 0; g_fight.combo = 0; }
}

/* Called for each click on something. Says whether it can hurt, by the time since the last that did. */
static int fight_attack(uint8_t *actor) {
    uint8_t *lp = local_player();
    if (!lp || !readable(actor, 0x2A0) || !(U8(actor, OFF_CATEGORIES) & 3)) return 0;
    fight_tick(lp);
    if (actor != g_fight.target) { g_fight.target = actor; g_fight.combo = 0; g_fight.since_hit = IMMUNE_TICKS; }
    else if (!g_fight.since_attack) return !g_fight.since_hit;    /* another module already counted this one */
    g_fight.since_attack = 0;
    if (g_fight.since_hit < IMMUNE_TICKS) return 0;
    g_fight.since_hit = 0;
    g_fight.combo++;
    return 1;
}

/* the player's movement keys as the game is about to use them */
#define MOVE_JUMP(m)     ((m)[0x10] |= 0x80u)
#define MOVE_FORWARD     0x20u        /* in byte 0x11, with 0x01 sprint, 0x40 back, 0x80 left; right is 0x01 in 0x12 */

static void sprint(uint8_t *lp, uint8_t on) {
    typedef void (*fn)(void *, uint8_t);
    (*(fn **)lp)[VT_SPRINT / 8](lp, on);
}

static float flat_distance(uint8_t *a, uint8_t *b, float *x, float *z) {
    float *p = (float *)PTR(a, OFF_STATE), *q = (float *)PTR(b, OFF_STATE);
    if (!readable(p, 36) || !readable(q, 36)) return 1e9f;
    *x = q[0] - p[0];
    *z = q[2] - p[2];
    return root(*x * *x + *z * *z);
}

/* ---- Criticals ------------------------------------------------------------------------------------------------- */

/* The game makes a hit critical when the attacker is falling: off the ground with some fall distance, not in water, not
 * riding. The server works that out from your movement, so the only way is to really be falling when a hit counts. */
#define CR_MINI       0x60u

static struct { int jump; } g_crit;

static void crit_stop(void *self) { (void)self; g_crit.jump = 0; }

static void crit_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    fight_tick(lp);
    if (g_crit.jump) g_crit.jump--;
    float x, z;
    if (!g_fight.target || g_fight.since_attack > 12 || !keys_usable() || flat_distance(lp, g_fight.target, &x, &z) > 6.0f) return;
    if (!has(lp, MC_ON_GROUND) || has(lp, MC_IN_WATER)) return;
    /* A jump of 0.42 starts to fall 7 ticks later, a hop of 0.2 after 4: leave so that this is when the target can be hurt. */
    if (U8(self, CR_MINI)) {
        float *state = (float *)PTR(lp, OFF_STATE);
        if (g_fight.since_hit >= IMMUNE_TICKS - 4 && readable(state, 36)) state[7] = 0.2f;
    } else if (g_fight.since_hit == IMMUNE_TICKS - 7 || g_fight.since_hit == IMMUNE_TICKS - 6 || g_fight.since_hit > IMMUNE_TICKS) {
        g_crit.jump = 2;                              /* any later and the next hit would land on the way up */
    }
}

static void crit_attack(void *self, uint8_t *actor) { (void)self; fight_attack(actor); }

static void crit_move(void *self, uint8_t *keys) {
    (void)self;
    if (g_crit.jump && keys_usable()) MOVE_JUMP(keys);
}

/* ---- WTap --------------------------------------------------------------------------------------------------------- */

#define WT_TICKS      0x60u

static struct { int left, again; } g_wtap;

static void wtap_stop(void *self) { (void)self; g_wtap.left = g_wtap.again = 0; }

static void wtap_attack(void *self, uint8_t *actor) {
    uint8_t *lp = local_player();
    if (!fight_attack(actor) || !lp || g_wtap.left) return;
    float *state = (float *)PTR(lp, OFF_STATE);
    if (!readable(state, 36) || state[6] * state[6] + state[8] * state[8] < 0.01f) return;    /* standing still */
    g_wtap.left = (int)F32(self, WT_TICKS);
    g_wtap.again = 0;
}

static void wtap_tick(void *self, void *gm) {
    (void)self;
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    fight_tick(lp);
    if (g_wtap.left > 0) {
        sprint(lp, 0);
        if (!--g_wtap.left) g_wtap.again = 1;
    } else if (g_wtap.again) {
        g_wtap.again = 0;
        sprint(lp, 1);
    }
}

static void wtap_move(void *self, uint8_t *keys) {
    (void)self;
    if (!g_wtap.left) return;
    keys[0x11] &= (uint8_t)~(MOVE_FORWARD | 0x01u);
    if (F32(keys, 0x28) > 0.0f) F32(keys, 0x28) = 0.0f;
}

/* ---- JumpReset ----------------------------------------------------------------------------------------------------- */

#define JR_CHANCE     0x60u

static int g_reset_jump;

static void reset_stop(void *self) { (void)self; g_reset_jump = 0; }

static void reset_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    fight_tick(lp);
    if (g_reset_jump) g_reset_jump--;
    if (g_fight.just_hurt && keys_usable() && has(lp, MC_ON_GROUND) && (float)(dice() % 100u) < F32(self, JR_CHANCE)) g_reset_jump = 2;
}

static void reset_move(void *self, uint8_t *keys) {
    (void)self;
    if (g_reset_jump && keys_usable()) MOVE_JUMP(keys);
}

/* ---- TargetStrafe --------------------------------------------------------------------------------------------------- */

#define TS2_JUMP      0x60u
#define TS2_KEEP      0x64u      /* distance to circle at */

__attribute__((section(".data"))) static struct { float side; int flip, slow; } g_strafe = {1.0f, 40, 0};

static void strafe_stop(void *self) { (void)self; g_strafe.flip = 40; g_strafe.slow = 0; }

static void strafe_attack(void *self, uint8_t *actor) { (void)self; fight_attack(actor); }

static void strafe_tick(void *self, void *gm) {
    (void)self;
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    fight_tick(lp);
    if (g_strafe.flip) g_strafe.flip--;
}

static void strafe_move(void *self, uint8_t *keys) {
    uint8_t *lp = local_player();
    if (!lp || !g_fight.target || !keys_usable() || !(keys[0x11] & MOVE_FORWARD)) return;      /* only while W is held */
    float x, z, far = flat_distance(lp, g_fight.target, &x, &z);
    float *state = (float *)PTR(lp, OFF_STATE), *turn = (float *)PTR(lp, OFF_ROTATION), *box = (float *)PTR(lp, OFF_BOX);
    if (far > 8.0f || far < 0.05f || !readable(turn, 8) || !readable(box, 24)) return;
    x /= far, z /= far;
    float in = (far - F32(self, TS2_KEEP)) * 1.2f;                        /* closer or further, while going round */
    in = in > 1.0f ? 1.0f : in < -1.0f ? -1.0f : in;

    /* turn round now and then, and when something is in the way */
    g_strafe.slow = state[6] * state[6] + state[8] * state[8] < 0.0036f ? g_strafe.slow + 1 : 0;
    if (!g_strafe.flip || g_strafe.slow > 5) {
        g_strafe.side = -g_strafe.side;
        g_strafe.flip = 30 + (int)(dice() % 40u);
        g_strafe.slow = 0;
    }
    typedef uint8_t (*ground_fn)(void *, float, float, float);
    float wx = 0.0f, wz = 0.0f;
    for (int attempt = 0; attempt < 2; attempt++) {
        wx = x * in - z * g_strafe.side;
        wz = z * in + x * g_strafe.side;
        float n = root(wx * wx + wz * wz);
        wx /= n, wz /= n;
        if (!has(lp, MC_ON_GROUND) || CALL(ground_fn, RVA_GROUND_AHEAD)(lp, state[0] + wx * 0.9f, box[1], state[2] + wz * 0.9f)) break;
        g_strafe.side = -g_strafe.side;                                    /* a drop or lava that way */
        if (attempt) return;                                              /* both ways: your own keys decide */
    }

    /* the keys that go that way from where the player looks */
    float yaw = turn[1] * 0.01745329f, s = sine(yaw), c = sine(yaw + 1.57079633f);
    float forward = -s * wx + c * wz, left = c * wx + s * wz;
    int f = forward > 0.25f ? 1 : forward < -0.25f ? -1 : 0, l = left > 0.25f ? 1 : left < -0.25f ? -1 : 0;
    keys[0x11] &= 0x1Fu;
    keys[0x12] &= 0xFEu;
    if (f > 0) keys[0x11] |= 0x20u;
    if (f < 0) keys[0x11] |= 0x40u;
    if (l > 0) keys[0x11] |= 0x80u;
    if (l < 0) keys[0x12] |= 0x01u;
    float k = f && l ? 0.70710678f : 1.0f;
    F32(keys, 0x24) = (float)l * k;
    F32(keys, 0x28) = (float)f * k;
    if (U8(self, TS2_JUMP) && has(lp, MC_ON_GROUND)) MOVE_JUMP(keys);
}

/* ---- CrystalAura --------------------------------------------------------------------------------------------------- */

#define CA_PLACE      0x60u
#define CA_BREAK      0x61u
#define CA_SWITCH     0x62u
#define CA_MIN        0x64u      /* least damage worth it */
#define CA_MAX_SELF   0x68u
#define CA_DELAY      0x6Cu
#define CA_REACH      4.5f

static int g_crystal_wait;

static void crystal_stop(void *self) { (void)self; g_crystal_wait = 0; }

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

static float eye_distance(float *box, float x, float y, float z) {
    float dx = (box[0] + box[3]) * 0.5f - x, dy = box[1] + 1.62f - y, dz = (box[2] + box[5]) * 0.5f - z;
    return root(dx * dx + dy * dy + dz * dz);
}

static int in_the_way(Someone *all, int n, int x, int y, int z) {
    for (int i = 0; i < n; i++) {
        float *box = (float *)PTR(all[i].actor, OFF_BOX);
        if (readable(box, 24) && box[3] > (float)x && box[0] < (float)x + 1.0f && box[4] > (float)y && box[1] < (float)y + 2.0f &&
            box[5] > (float)z && box[2] < (float)z + 1.0f) return 1;
    }
    return 0;
}

static void crystal_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp || !keys_usable()) return;
    if (g_crystal_wait > 0) { g_crystal_wait--; return; }
    Someone *all = g_all;
    Blocks b;
    float *me = (float *)PTR(lp, OFF_BOX), mine = health(lp);
    int n = everyone(lp, all, 512);
    if (!n || mine <= 0.0f || !readable(me, 24) || !blocks_open(lp, &b)) return;

    uint8_t *targets[4];
    int count = 0;
    for (int i = 0; i < n && count < 4; i++)
        if (all[i].type == TYPE_PLAYER && all[i].actor != lp && distance(lp, all[i].actor) < 10.0f && health(all[i].actor) > 0.0f)
            targets[count++] = all[i].actor;
    if (!count) return;
    float least = F32(self, CA_MIN), most_self = F32(self, CA_MAX_SELF);
    if (most_self > mine - 1.0f) most_self = mine - 1.0f;                     /* never enough to kill you */

    if (U8(self, CA_BREAK)) {
        uint8_t *best = 0;
        float score = 0.0f;
        for (int i = 0; i < n; i++) {
            if (all[i].type != TYPE_CRYSTAL) continue;
            float *at = (float *)PTR(all[i].actor, OFF_STATE), *box = (float *)PTR(all[i].actor, OFF_BOX);
            if (!readable(at, 12) || !readable(box, 24)) continue;
            float x = (box[0] + box[3]) * 0.5f, y = box[1], z = (box[2] + box[5]) * 0.5f;
            if (eye_distance(me, x, y + 0.8f, z) > CA_REACH) continue;
            float self_hurt = blast(&b, lp, x, y, z), hurt = 0.0f;
            for (int t = 0; t < count; t++) { float d = blast(&b, targets[t], x, y, z); if (d > hurt) hurt = d; }
            if (hurt >= least && self_hurt <= most_self && hurt - 0.5f * self_hurt > score) { score = hurt - 0.5f * self_hurt; best = all[i].actor; }
        }
        if (best) {
            typedef void (*swing_fn)(void *, uint8_t, int);
            typedef uint8_t (*attack_fn)(void *, void *, float *);
            (*(swing_fn **)lp)[VT_SWING / 8](lp, 4, 0);
            (*(attack_fn *)(*(uint8_t **)gm + ROOMY(VT_ATTACK)))(gm, best, (float *)PTR(best, OFF_STATE));
            g_crystal_wait = (int)F32(self, CA_DELAY);
            return;
        }
    }
    if (!U8(self, CA_PLACE)) return;

    Hotbar h;
    if (!hotbar(lp, &h)) return;
    int slot = I32(h.supplies, 0x10), crystals = -1;
    for (int i = 0; i < 9; i++) {
        int s = i == 0 ? slot : i <= slot ? i - 1 : i;
        uint8_t *item = item_of(stack_in(&h, s));
        uint64_t len;
        const char *s_name = item ? item_name(item, &len) : 0;
        if (s_name && ends(s_name, len, "end_crystal")) { crystals = s; break; }
        if (!U8(self, CA_SWITCH)) break;
    }
    if (crystals < 0) return;

    int32_t spot[3] = {0, 0, 0};
    float score = 0.0f;
    for (int t = 0; t < count; t++) {
        float *box = (float *)PTR(targets[t], OFF_BOX);
        if (!readable(box, 24)) continue;
        int cx = down((box[0] + box[3]) * 0.5f), cy = down(box[1] + 0.01f), cz = down((box[2] + box[5]) * 0.5f);
        for (int y = cy - 3; y <= cy + 1; y++)
            for (int x = cx - 4; x <= cx + 4; x++)
                for (int z = cz - 4; z <= cz + 4; z++) {
                    float mx = (float)x + 0.5f, my = (float)y + 1.0f, mz = (float)z + 0.5f;
                    if (eye_distance(me, mx, my, mz) > CA_REACH) continue;
                    uint8_t *legacy = legacy_at(&b, x, y, z);
                    if (!legacy) continue;
                    int id = *(uint16_t *)(legacy + 0x17E);
                    if ((id != 49 && id != 7) || !empty_at(&b, x, y + 1, z) || !empty_at(&b, x, y + 2, z)) continue;   /* obsidian, bedrock */
                    if (in_the_way(all, n, x, y + 1, z)) continue;
                    float hurt = blast(&b, targets[t], mx, my, mz), self_hurt = blast(&b, lp, mx, my, mz), s = hurt - 0.5f * self_hurt;
                    if (hurt < least || self_hurt > most_self || s <= score) continue;
                    score = s;
                    spot[0] = x, spot[1] = y, spot[2] = z;
                }
    }
    if (score <= 0.0f) return;
    typedef uint64_t (*build_fn)(void *, const int32_t *, uint8_t, uint32_t, uint8_t);
    if (crystals != slot) select_slot(&h, crystals);
    (*(build_fn *)(*(uint8_t **)gm + ROOMY(VT_BUILD)))(gm, spot, 1, 0, 0);                           /* on top of it */
    if (crystals != slot) select_slot(&h, slot);
    g_crystal_wait = (int)F32(self, CA_DELAY);
}

/* ---- TargetHUD ------------------------------------------------------------------------------------------------------- */

static struct { char name[32], detail[48]; float hp, full, shown; int show; } g_target;

static void target_stop(void *self) { (void)self; g_target.show = 0; g_target.full = 20.0f; }

static void target_attack(void *self, uint8_t *actor) {
    (void)self;
    if (actor != g_fight.target) g_target.full = 20.0f, g_target.shown = -1.0f;
    fight_attack(actor);
}

static void target_tick(void *self, void *gm) {
    (void)self;
    uint8_t *lp = local_player(), *t;
    g_target.show = 0;
    if (!lp || PTR(gm, 8) != lp) return;
    fight_tick(lp);
    if (!(t = g_fight.target)) return;
    if (!name_tag(t, g_target.name, sizeof g_target.name))
        append(g_target.name, 0, sizeof g_target.name, U8(t, OFF_CATEGORIES) & 1 ? "Player" : "Mob");
    float hp = health(t), me = health(lp);
    if (!(hp >= 0.0f && hp < 100000.0f)) hp = 0.0f;
    g_target.hp = hp;
    if (hp > g_target.full) g_target.full = hp;
    int at = append_int(g_target.detail, 0, sizeof g_target.detail, (int)(hp + 0.99f));
    at = append(g_target.detail, at, sizeof g_target.detail, " hp   ");
    at = append_int(g_target.detail, at, sizeof g_target.detail, (int)(distance(lp, t) + 0.5f));
    at = append(g_target.detail, at, sizeof g_target.detail, "m   ");
    if (g_fight.combo > 1) {
        at = append(g_target.detail, at, sizeof g_target.detail, "combo ");
        append_int(g_target.detail, at, sizeof g_target.detail, g_fight.combo);
    } else {
        append(g_target.detail, at, sizeof g_target.detail, me >= hp ? "you lead" : "behind");
    }
    g_target.show = 1;
}

static void target_draw(void *self, void *ctx) {
    (void)self, (void)ctx;
    float w, h;
    if (!g_target.show || !can_draw(&w, &h)) return;
    float big = 0.95f, small = 0.72f, a = text_width(g_target.name, big), b = text_width(g_target.detail, small);
    float wide = (a > b ? a : b) + 16.0f, line = text_height(big), under = text_height(small), x = w * 0.5f + 26.0f, y = h * 0.5f + 16.0f;
    if (wide < 86.0f) wide = 86.0f;
    float tall = line + under + 12.0f;
    if (g_target.shown < 0.0f) g_target.shown = g_target.hp;
    g_target.shown += (g_target.hp - g_target.shown) * 0.2f;                    /* the bar slides */
    float share = g_target.shown / g_target.full;
    share = share < 0.0f ? 0.0f : share > 1.0f ? 1.0f : share;
    draw_begin();
    card(x, y, x + wide, y + tall);
    rect(x + 6.0f, y + tall - 6.0f, x + wide - 6.0f, y + tall - 3.0f, (Color){0.80f, 0.78f, 0.74f, 1.0f});
    rect(x + 6.0f, y + tall - 6.0f, x + 6.0f + (wide - 12.0f) * share, y + tall - 3.0f, RED);
    draw_end();
    text(x + 7.0f, y + 2.5f, g_target.name, big, INK);
    text(x + 7.0f, y + 3.0f + line, g_target.detail, small, GREY);
    flush();
}

/* ---- adding them to the client ------------------------------------------------------------------------------ */

typedef Str *(*name_fn)(void *, Str *);
#define NAME(id, words) static Str *id(void *self, Str *out) { (void)self; make_str(out, words); return out; }
NAME(autotool_name, "AutoTool")
NAME(refill_name, "Refill")
NAME(saver_name, "ToolSaver")
NAME(info_name, "BlockInfo")
NAME(alert_name, "PlayerAlert")
NAME(low_name, "LowHealth")
NAME(crit_name, "Criticals")
NAME(wtap_name, "WTap")
NAME(reset_name, "JumpReset")
NAME(strafe_name, "TargetStrafe")
NAME(crystal_name, "CrystalAura")
NAME(target_name, "TargetHUD")

enum { AUTOTOOL, REFILL, SAVER, INFO, ALERT, LOW, CRIT, WTAP, RESET, STRAFE, CRYSTAL, TARGET, COUNT };
static void *g_table[COUNT][40], *g_ref_table[2];
static uint8_t g_added;

static void keep(void *self) { (void)self; }              /* the client never frees its modules while it runs */

static uint32_t name_hash(const char *s) {
    uint32_t h = 0x811C9DC5u;
    while (*s) h = (h ^ (uint8_t)*s++) * 0x01000193u;
    return h;
}

static void condition(uint64_t cond[8], int done) {       /* "always shown", in the form settings want */
    typedef void *(*copy_fn)(void *, void *);
    typedef void (*drop_fn)(void *, uint8_t);
    if (!done) {
        for (int i = 0; i < 8; i++) cond[i] = 0;
        void *always = *(void **)(dll_base() + RVA_DEFAULT_COND);
        if (always) cond[7] = (uint64_t)(*(copy_fn **)always)[0](always, cond);
    } else if (cond[7]) {
        void *copy = (void *)cond[7];
        (*(drop_fn **)copy)[4](copy, copy != (void *)cond);
    }
}

static void add_bool(uint8_t *mod, uint32_t off, const char *name, const char *tip, uint8_t value) {
    Str a, b;
    uint64_t cond[8];
    make_str(&a, name);
    make_str(&b, tip);
    mod[off] = value;
    condition(cond, 0);
    typedef void (*fn)(void *, Str *, Str *, uint8_t *, uint8_t, void *);
    CALL(fn, RVA_REG_BOOL)(mod, &a, &b, mod + off, value, cond);
    condition(cond, 1);
}

static void add_float(uint8_t *mod, uint32_t off, const char *name, const char *tip, float value, float low, float high) {
    Str a, b;
    uint64_t cond[8];
    make_str(&a, name);
    make_str(&b, tip);
    F32(mod, off) = value;
    condition(cond, 0);
    typedef void (*fn)(void *, Str *, Str *, float *, float, float, float, void *);
    CALL(fn, RVA_REG_FLOAT)(mod, &a, &b, (float *)(mod + off), value, low, high, cond);
    condition(cond, 1);
}

static uint8_t *add_module(uint8_t *manager, int which, int category, const char *plain, const char *tip, name_fn name, void *tick,
                           void *stop, void *draw) {
    uint8_t *base = dll_base();
    typedef void *(*new_fn)(uint64_t);
    new_fn make = CALL(new_fn, RVA_OPERATOR_NEW);
    uint8_t *control = make(0xB0);
    if (!control) return 0;
    for (int i = 0; i < 0xB0; i++) ((volatile uint8_t *)control)[i] = 0;
    void *volatile *ref = g_ref_table;
    ref[0] = ref[1] = (void *)keep;
    *(void **)control = g_ref_table;
    U64(control, 8) = 0x0000006400000064ull;
    uint8_t *mod = control + 0x10;

    Str words;
    make_str(&words, tip);
    typedef void (*ctor_fn)(void *, int, int, Str *);
    CALL(ctor_fn, RVA_IMODULE_CTOR)(mod, 0, category, &words);
    void *volatile *vt = g_table[which];
    void **plain_vt = (void **)(base + RVA_PLAIN_VTABLE);
    for (int i = 0; i < 40; i++) vt[i] = i < 36 ? plain_vt[i] : (void *)(base + RVA_DO_NOTHING);
    vt[0x08 / 8] = (void *)name;
    vt[0x40 / 8] = tick;
    vt[0x58 / 8] = vt[0x60 / 8] = stop;                    /* start and stop both begin afresh */
    if (draw) vt[0x78 / 8] = draw;
    *(void **)mod = g_table[which];

    /* std::map<uint32_t, std::shared_ptr<IModule>>: find the place, then let the client link the node in */
    uint32_t hash = name_hash(plain);
    uint8_t *head = *(uint8_t **)manager, *at = PTR(head, 8), *parent = head;
    int left = 0;
    while (!U8(at, 0x19)) {
        uint32_t key = U32(at, 0x20);
        if (key == hash) return 0;
        parent = at;
        left = key > hash;
        at = left ? PTR(at, 0) : PTR(at, 0x10);
    }
    uint8_t *node = make(0x38);
    if (!node) return 0;
    PTR(node, 0) = PTR(node, 8) = PTR(node, 0x10) = head;
    *(uint16_t *)(node + 0x18) = 0;
    U64(node, 0x20) = hash;
    PTR(node, 0x28) = mod;
    PTR(node, 0x30) = control;
    struct { uint8_t *parent; uint32_t left, pad; } place = {parent, (uint32_t)left, 0};
    typedef void *(*insert_fn)(void *, void *, void *);
    CALL(insert_fn, RVA_RBTREE_INSERT)(manager, &place, node);
    Shared shared = {mod, control};
    typedef void (*second_fn)(void *, uint32_t *, Shared *);
    CALL(second_fn, RVA_MAP2_INSERT)(manager + 0x20, &hash, &shared);
    return mod;
}

/* what a module does when you attack something, and with the movement keys */
static void listen(int which, void *attack, void *move) {
    void *volatile *vt = g_table[which];
    if (attack) vt[0x68 / 8] = attack;
    if (move) vt[0x88 / 8] = move;
}

void extras_register(void *manager) {
    typedef void (*others_fn)(void *);
    CALL(others_fn, RVA_REGISTER_OTHERS)(manager);
    if (!manager || g_added) return;
    g_added = 1;
    autotool_stop(0);
    uint8_t *m;
    if ((m = add_module(manager, AUTOTOOL, 3, "AutoTool", "Best tool", autotool_name, (void *)autotool_tick, (void *)autotool_stop, 0))) {
        add_bool(m, AT_SWAP_BACK, "SwapBack", "Restore slot", 1);
        add_bool(m, AT_SAVE, "SaveTools", "Skip worn tools", 1);
        add_float(m, AT_KEEP, "KeepUses", "Uses to keep", 3.0f, 1.0f, 50.0f);
    }
    add_module(manager, REFILL, 3, "Refill", "Next same stack", refill_name, (void *)refill_tick, (void *)refill_stop, 0);
    if ((m = add_module(manager, SAVER, 3, "ToolSaver", "Stops breaking", saver_name, (void *)saver_tick, (void *)saver_stop, 0))) {
        add_bool(m, TS_SWAP, "PutAway", "Swap at the end", 1);
        add_float(m, TS_WARN, "WarnAt", "Uses left", 20.0f, 1.0f, 200.0f);
        add_float(m, TS_KEEP, "KeepUses", "Uses to keep", 2.0f, 1.0f, 20.0f);
    }
    if ((m = add_module(manager, INFO, 1, "BlockInfo", "Name what I see", info_name, (void *)info_tick, (void *)info_stop, (void *)info_draw))) {
        add_bool(m, BI_ID, "ShowId", "minecraft: name", 1);
        add_bool(m, BI_PROGRESS, "Progress", "Breaking bar", 1);
        add_bool(m, BI_ENTITIES, "Entities", "Players, mobs", 1);
    }
    if ((m = add_module(manager, ALERT, 5, "PlayerAlert", "Players nearby", alert_name, (void *)alert_tick, (void *)alert_stop, (void *)alert_draw))) {
        add_bool(m, PA_LIST, "List", "Show who", 1);
        add_bool(m, PA_POPUP, "Popup", "Tell me once", 1);
        add_float(m, PA_RANGE, "Range", "Blocks", 32.0f, 5.0f, 100.0f);
    }
    if ((m = add_module(manager, LOW, 1, "LowHealth", "Health warning", low_name, (void *)low_tick, (void *)low_stop, (void *)low_draw))) {
        add_bool(m, LH_BORDER, "Border", "Red edges", 1);
        add_bool(m, LH_POPUP, "Popup", "Tell me once", 1);
        add_float(m, LH_BELOW, "Below", "Health points", 6.0f, 1.0f, 19.0f);
    }
    if ((m = add_module(manager, CRIT, 0, "Criticals", "Falling hits", crit_name, (void *)crit_tick, (void *)crit_stop, 0))) {
        listen(CRIT, (void *)crit_attack, (void *)crit_move);
        add_bool(m, CR_MINI, "MiniHop", "Tiny hops", 0);
    }
    if ((m = add_module(manager, WTAP, 0, "WTap", "More knockback", wtap_name, (void *)wtap_tick, (void *)wtap_stop, 0))) {
        listen(WTAP, (void *)wtap_attack, (void *)wtap_move);
        add_float(m, WT_TICKS, "Ticks", "How long", 2.0f, 1.0f, 5.0f);
    }
    if ((m = add_module(manager, RESET, 0, "JumpReset", "Jump when hit", reset_name, (void *)reset_tick, (void *)reset_stop, 0))) {
        listen(RESET, 0, (void *)reset_move);
        add_float(m, JR_CHANCE, "Chance", "Percent", 100.0f, 1.0f, 100.0f);
    }
    if ((m = add_module(manager, STRAFE, 0, "TargetStrafe", "Circle target", strafe_name, (void *)strafe_tick, (void *)strafe_stop, 0))) {
        listen(STRAFE, (void *)strafe_attack, (void *)strafe_move);
        add_bool(m, TS2_JUMP, "Jump", "Hop around", 0);
        add_float(m, TS2_KEEP, "Distance", "Blocks", 2.6f, 1.0f, 5.0f);
    }
    if ((m = add_module(manager, CRYSTAL, 0, "CrystalAura", "End crystals", crystal_name, (void *)crystal_tick, (void *)crystal_stop, 0))) {
        add_bool(m, CA_PLACE, "Place", "Place crystals", 1);
        add_bool(m, CA_BREAK, "Break", "Blow them up", 1);
        add_bool(m, CA_SWITCH, "Switch", "From hotbar", 1);
        add_float(m, CA_MIN, "MinDamage", "To them", 6.0f, 1.0f, 36.0f);
        add_float(m, CA_MAX_SELF, "MaxSelf", "To you", 10.0f, 0.0f, 36.0f);
        add_float(m, CA_DELAY, "Delay", "Ticks between", 2.0f, 0.0f, 20.0f);
    }
    if ((m = add_module(manager, TARGET, 1, "TargetHUD", "Target's health", target_name, (void *)target_tick, (void *)target_stop, (void *)target_draw)))
        listen(TARGET, (void *)target_attack, 0);
}
