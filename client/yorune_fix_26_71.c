/*
 * AirJump and AirSwim for Minecraft 26.71, and a "blocked target" rule for Hitbox.
 *
 * Built by build_fix.sh into a flat blob that patch_yorune_26_71.py places at .hbext + 0xAD00.
 * Everything is reached relative to the DLL base; no imports and no relocations.
 */
#include <stdint.h>

#define FIX_RVA             0x426D00u

#define RVA_GAME_DATA       0x3BA1C0u
#define RVA_LOCAL_PLAYER    0x3BA1D8u
#define RVA_KEYS_DOWN       0x3BA338u
#define RVA_IAT_BADREAD     0x33A0F8u
#define RVA_IS_VALID_TARGET 0x001260u
#define RVA_CAN_USE_KEYS    0x09CDE0u
#define RVA_FOREACH_ENTITY  0x09D160u
#define RVA_AIRJUMP_ONTICK  0x18F770u
#define RVA_AIRSWIM_SETFLAG 0x17BB00u   /* AirSwim::onEnable: sets the swimming flag */
#define RVA_HITBOX_RESTORE1 0x1CA600u   /* puts one entity back to its real size */
#define RVA_HITBOX_SMART    0x41C088u   /* existing build-aware Hitbox expansion */

#define OFF_ACTOR_REG       0x10u
#define OFF_ACTOR_ID        0x18u
#define OFF_ACTOR_SV        0x248u      /* {pos[3], prevPos[3], velocity[3]} */
#define OFF_ACTOR_AABB      0x250u      /* {min[3], max[3], width, height} */
#define OFF_ACTOR_ROT       0x258u      /* {pitch, yaw} in degrees */
#define HASH_BLOCK_SOURCE   0xA2E26A5Au /* BlockSourceComponent */

void airjump_on_tick(void *self, void *gm);
void airswim_on_tick(void *self, void *gm);
void hitbox_checked(void *hitbox_mod);
uint8_t hitbox_bow_is_target(void *ent, uint8_t mobs);
uint8_t ground_ahead(uint8_t *lp, float x, float feet_y, float z);
void *own_window(const uint16_t *class_name, const uint16_t *title);

__attribute__((naked, section(".text.entry")))
void fix_entry_table(void) {
    __asm__(
        ".p2align 3\n jmp airjump_on_tick\n"      /* +0x00 */
        ".p2align 3\n jmp airswim_on_tick\n"      /* +0x08 */
        ".p2align 3\n jmp hitbox_checked\n"       /* +0x10 */
        ".p2align 3\n jmp hitbox_bow_is_target\n" /* +0x18 */
        ".p2align 3\n jmp ground_ahead\n"         /* +0x20 */
        ".p2align 3\n jmp own_window\n"           /* +0x28 */
    );
}

static inline uint8_t *dll_base(void) {
    uint8_t *p;
    __asm__("leaq fix_entry_table(%%rip), %0" : "=r"(p));
    return p - FIX_RVA;
}

#define PTR(p, off)  (*(uint8_t **)((uint8_t *)(p) + (off)))
#define U32(p, off)  (*(uint32_t *)((uint8_t *)(p) + (off)))
#define U64(p, off)  (*(uint64_t *)((uint8_t *)(p) + (off)))

static int readable(const void *p, uint64_t n) {
    typedef int (*bad_fn)(const void *, uint64_t);
    if ((uint64_t)p < 0x10000u) return 0;
    return !(*(bad_fn *)(dll_base() + RVA_IAT_BADREAD))(p, n);
}

/* ---- movement ------------------------------------------------------------ */

static uint8_t *tick_player(void *gm) {
    uint8_t *lp = PTR(gm, 8);
    return readable(lp, 0x600) ? lp : 0;
}

static int keys_usable(void) {
    typedef uint8_t (*can_fn)(void);
    return ((can_fn)(dll_base() + RVA_CAN_USE_KEYS))() != 0;
}

static int key_down(int vk) {
    return (dll_base() + RVA_KEYS_DOWN)[vk] != 0;
}

static float wave(float x) { /* sine, good to about 0.001 */
    const float pi = 3.14159265f;
    while (x > pi) x -= 2.0f * pi;
    while (x < -pi) x += 2.0f * pi;
    float x2 = x * x;
    return x * (1.0f - x2 / 6.0f * (1.0f - x2 / 20.0f * (1.0f - x2 / 42.0f * (1.0f - x2 / 72.0f))));
}

__attribute__((section(".data"))) static uint8_t g_space_was_down = 0;

void airjump_on_tick(void *self, void *gm) {
    if (*((uint8_t *)self + 0x64)) { /* "Legacy": the original always-on-ground behaviour */
        typedef void (*tick_fn)(void *, void *);
        ((tick_fn)(dll_base() + RVA_AIRJUMP_ONTICK))(self, gm);
        return;
    }
    uint8_t *lp = tick_player(gm);
    uint8_t down = lp && keys_usable() && key_down(0x20);
    if (down && !g_space_was_down) {
        float *sv = (float *)PTR(lp, OFF_ACTOR_SV);
        if (readable(sv, 36)) sv[7] = 0.42f; /* vanilla jump speed, from anywhere */
    }
    g_space_was_down = down;
}

void airswim_on_tick(void *self, void *gm) {
    uint8_t *lp = tick_player(gm);
    if (!lp) return;
    typedef void (*flag_fn)(void *);
    ((flag_fn)(dll_base() + RVA_AIRSWIM_SETFLAG))(self);
    if (!keys_usable()) return;

    float *sv = (float *)PTR(lp, OFF_ACTOR_SV);
    float *rot = (float *)PTR(lp, OFF_ACTOR_ROT);
    if (!readable(sv, 36) || !readable(rot, 8)) return;

    const float rad = 0.01745329f;
    float pitch = rot[0] * rad, yaw = rot[1] * rad;
    float flat = wave(pitch + 1.57079633f); /* cos */
    if (key_down('W')) {                    /* swim where you look */
        sv[6] = -wave(yaw) * flat * 0.28f;
        sv[7] = -wave(pitch) * 0.28f;
        sv[8] = wave(yaw + 1.57079633f) * flat * 0.28f;
    } else {                                /* drift and sink slowly, as in water */
        sv[6] *= 0.6f;
        sv[7] = -0.02f;
        sv[8] *= 0.6f;
    }
    if (key_down(0x20)) sv[7] = 0.2f;       /* space: rise */
    if (key_down(0x10)) sv[7] = -0.2f;      /* shift: dive */
}

/* ---- is the target blocked? ---------------------------------------------- */

static uint8_t *block_source(uint8_t *lp) {
    uint8_t *reg = PTR(lp, OFF_ACTOR_REG);
    if (!readable(reg, 0x78)) return 0;
    uint32_t id = U32(lp, OFF_ACTOR_ID);
    int64_t *buckets = (int64_t *)PTR(reg, 0x48);
    uint64_t count = (PTR(reg, 0x50) - (uint8_t *)buckets) / 8;
    uint8_t *nodes = PTR(reg, 0x68);
    if (!count || count > 0x10000 || !readable(buckets, count * 8)) return 0;
    int64_t at = buckets[(count - 1) & HASH_BLOCK_SOURCE];
    uint8_t *storage = 0;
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
    uint32_t index = packed & 0x3FFFF;
    uint8_t **data = (uint8_t **)PTR(storage, 0x50);
    if (!readable(data + (index >> 7), 8)) return 0;
    uint8_t *element = data[index >> 7] + (index & 0x7F) * 16;
    if (!readable(element, 8)) return 0;
    uint8_t *source = *(uint8_t **)element;
    return readable(source, 8) ? source : 0;
}

/* Where the block's "minecraft:..." name sits; found once by looking, so no offset is assumed. */
__attribute__((section(".data"))) static int32_t g_name_off = -1;

static const char *string_at(uint8_t *s, uint64_t *len) {
    uint64_t size = U64(s, 0x10), cap = U64(s, 0x18);
    if (size < 11 || size > 80 || cap < size || cap > 4096) return 0;
    const char *text = cap >= 16 ? *(const char **)s : (const char *)s;
    if (!readable(text, size)) return 0;
    const char *want = "minecraft:";
    for (int i = 0; i < 10; i++)
        if (text[i] != want[i]) return 0;
    *len = size - 10;
    return text + 10;
}

/* Name of the block at a position, without the "minecraft:" prefix; 0 if it cannot be read. */
static const char *block_name(uint8_t *source, int x, int y, int z, uint64_t *len) {
    uint8_t *gbase;
    __asm__("movq %%gs:0x60, %0\n movq 0x10(%0), %0" : "=r"(gbase));
    uint32_t image = U32(gbase, U32(gbase, 0x3C) + 0x50);
    uint8_t **vt = *(uint8_t ***)source;
    if (!readable(vt, 24) || (uint64_t)(vt[2] - gbase) >= image) return 0;
    int32_t pos[3] = {x, y, z};
    typedef uint8_t *(*get_fn)(void *, const int32_t *);
    uint8_t *block = ((get_fn)vt[2])(source, pos);
    if (!readable(block, 0x70)) return 0;
    uint8_t *legacy = PTR(block, 0x68);
    if (!readable(legacy, 0x200)) return 0;
    if (g_name_off < 0) {
        for (int off = 0; off <= 0x1E0; off += 8)
            if (string_at(legacy + off, len)) { g_name_off = off; break; }
        if (g_name_off < 0) return 0;
    }
    return string_at(legacy + g_name_off, len);
}

static int same(const char *a, uint64_t len, const char *b) {
    uint64_t i = 0;
    for (; i < len && b[i]; i++)
        if (a[i] != b[i]) return 0;
    return i == len && !b[i];
}

static int ends_with(const char *a, uint64_t len, const char *b) {
    uint64_t n = 0;
    while (b[n]) n++;
    return len >= n && same(a + len - n, n, b);
}

/* Blocks you can attack straight through. Cobweb is deliberately not one of them. */
static int see_through(const char *n, uint64_t len) {
    static const char names[] =
        "air\0water\0flowing_water\0short_grass\0tall_grass\0tallgrass\0fern\0large_fern\0deadbush\0dead_bush\0"
        "seagrass\0kelp\0vine\0snow_layer\0fire\0soul_fire\0reeds\0sugar_cane\0redstone_wire\0trip_wire\0"
        "tripwire\0lever\0brown_mushroom\0red_mushroom\0poppy\0dandelion\0yellow_flower\0red_flower\0"
        "light_block\0structure_void\0";
    for (const char *p = names; *p;) {
        if (same(n, len, p)) return 1;
        while (*p) p++;
        p++;
    }
    return ends_with(n, len, "torch") || ends_with(n, len, "rail") || ends_with(n, len, "button") ||
           ends_with(n, len, "carpet") || ends_with(n, len, "sapling") || ends_with(n, len, "_sign") ||
           ends_with(n, len, "pressure_plate") || ends_with(n, len, "tulip") || ends_with(n, len, "light_block");
}

static int floor_i(float v) {
    int i = (int)v;
    return v < (float)i ? i - 1 : i;
}

/* A straight line from the eyes to a point: does it pass only through see-through blocks? */
static int line_clear(uint8_t *source, const float eye[3], float x, float y, float z) {
    float dx = x - eye[0], dy = y - eye[1], dz = z - eye[2];
    float far = dx * dx + dy * dy + dz * dz, len;
    __asm__("sqrtss %1, %0" : "=x"(len) : "x"(far));
    int steps = (int)(len / 0.2f) + 1;
    if (steps > 64) steps = 64;
    int last[3] = {floor_i(eye[0]), floor_i(eye[1]), floor_i(eye[2])};
    for (int s = 1; s <= steps; s++) {
        float t = (float)s / (float)steps;
        int c[3] = {floor_i(eye[0] + dx * t), floor_i(eye[1] + dy * t), floor_i(eye[2] + dz * t)};
        if (c[0] == last[0] && c[1] == last[1] && c[2] == last[2]) continue;
        last[0] = c[0], last[1] = c[1], last[2] = c[2];
        uint64_t n;
        const char *name = block_name(source, c[0], c[1], c[2], &n);
        if (name && !see_through(name, n)) return 0;
    }
    return 1;
}

/* Blocked = standing in cobweb, or no clear line to the body, the head or the feet. */
static int blocked(uint8_t *lp, uint8_t *ent) {
    float *box = (float *)PTR(ent, OFF_ACTOR_AABB), *mine = (float *)PTR(lp, OFF_ACTOR_AABB);
    uint8_t *source = block_source(lp);
    if (!source || !readable(box, 32) || !readable(mine, 32)) return 0;

    for (int x = floor_i(box[0]); x <= floor_i(box[3]); x++)
        for (int y = floor_i(box[1] + 0.05f); y <= floor_i(box[4] - 0.05f); y++)
            for (int z = floor_i(box[2]); z <= floor_i(box[5]); z++) {
                uint64_t n;
                const char *name = block_name(source, x, y, z, &n);
                if (name && same(name, n, "web")) return 1;
            }

    float eye[3] = {0.5f * (mine[0] + mine[3]), mine[4] - 0.18f, 0.5f * (mine[2] + mine[5])};
    float x = 0.5f * (box[0] + box[3]), z = 0.5f * (box[2] + box[5]);
    return !line_clear(source, eye, x, 0.5f * (box[1] + box[4]), z) &&
           !line_clear(source, eye, x, box[4] - 0.15f, z) && !line_clear(source, eye, x, box[1] + 0.2f, z);
}

/* ---- several copies of the game ------------------------------------------ */

#define RVA_IAT_GETMODULE   0x339FD8u   /* GetModuleHandleW */
#define RVA_IAT_GETPROC     0x339FE0u   /* GetProcAddress */

/* Stands in for the client's FindWindowW("Bedrock", "Minecraft"): with two games open that could
 * return the other game's window, and keys would then never reach this one. */
void *own_window(const uint16_t *class_name, const uint16_t *title) {
    uint8_t *base = dll_base();
    typedef void *(*module_fn)(const uint16_t *);
    typedef void *(*proc_fn)(void *, const char *);
    typedef void *(*find_fn)(void *, void *, const uint16_t *, const uint16_t *);
    typedef uint32_t (*owner_fn)(void *, uint32_t *);
    static const uint16_t user32[] = {'u', 's', 'e', 'r', '3', '2', '.', 'd', 'l', 'l', 0};
    void *lib = (*(module_fn *)(base + RVA_IAT_GETMODULE))(user32);
    proc_fn proc = *(proc_fn *)(base + RVA_IAT_GETPROC);
    find_fn find = (find_fn)proc(lib, "FindWindowExW");
    owner_fn owner = (owner_fn)proc(lib, "GetWindowThreadProcessId");
    uint32_t me;
    __asm__("movl %%gs:0x40, %0" : "=r"(me)); /* this process's id, from the TEB */
    void *window = 0;
    for (int i = 0; i < 64 && (window = find(0, window, class_name, title)); i++) {
        uint32_t pid = 0;
        owner(window, &pid);
        if (pid == me) return window;
    }
    return 0;
}

/* ---- SwordBot ledge guard ------------------------------------------------ */

/* Is there something to stand on within three blocks below (x, feet, z), and no lava?
 * Answers yes when blocks cannot be read, so it never freezes the bot by mistake. */
uint8_t ground_ahead(uint8_t *lp, float x, float feet_y, float z) {
    uint8_t *source = block_source(lp);
    if (!source) return 1;
    int bx = floor_i(x), bz = floor_i(z), top = floor_i(feet_y + 0.2f);
    for (int y = top; y >= top - 3; y--) {
        uint64_t n;
        const char *name = block_name(source, bx, y, bz, &n);
        if (!name) return 1;
        if (same(name, n, "lava") || same(name, n, "flowing_lava")) return 0;
        if (y < top && !same(name, n, "air")) return 1;
    }
    return 0;
}

/* ---- Hitbox -------------------------------------------------------------- */

typedef struct {
    uint8_t *lp;
    float range;
    uint8_t mobs;
} Pass;

typedef struct { /* MSVC std::function layout, as used by the other extension */
    void **vt;
    Pass *ctx;
    uint64_t pad[5];
    void *self_ptr;
} FakeStdFunc;

static int is_target(uint8_t *ent, uint8_t mobs) {
    typedef uint8_t (*valid_fn)(void *, uint8_t);
    return ((valid_fn)(dll_base() + RVA_IS_VALID_TARGET))(ent, mobs);
}

static void restore_if_blocked(void *fn_obj, void **actor_ptr, uint8_t *is_regular) {
    (void)is_regular;
    Pass *pass = ((FakeStdFunc *)fn_obj)->ctx;
    uint8_t *ent = *actor_ptr;
    if (!ent || ent == pass->lp || !is_target(ent, pass->mobs)) return;
    float *a = (float *)PTR(ent, OFF_ACTOR_SV), *b = (float *)PTR(pass->lp, OFF_ACTOR_SV);
    if (!readable(a, 12) || !readable(b, 12)) return;
    float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    if (dx * dx + dy * dy + dz * dz >= pass->range * pass->range) return;

    typedef void (*restore_fn)(void *, void **);
    restore_fn restore = (restore_fn)(dll_base() + RVA_HITBOX_RESTORE1);
    float *box = (float *)PTR(ent, OFF_ACTOR_AABB);
    if (!readable(box, 32)) return;
    float grown[8];
    for (int i = 0; i < 8; i++) grown[i] = ((volatile float *)box)[i];
    restore(0, actor_ptr); /* test against the real size */
    if (!blocked(pass->lp, ent))
        for (int i = 0; i < 8; i++) ((volatile float *)box)[i] = grown[i];
}

void hitbox_checked(void *hitbox_mod) {
    uint8_t *base = dll_base();
    typedef void (*hb_fn)(void *);
    ((hb_fn)(base + RVA_HITBOX_SMART))(hitbox_mod);

    Pass pass;
    pass.lp = PTR(base, RVA_LOCAL_PLAYER);
    if (!pass.lp) return;
    pass.range = *(float *)((uint8_t *)hitbox_mod + 0x6C);
    pass.mobs = *((uint8_t *)hitbox_mod + 0x60);

    void *fn_vt[3] = {0, 0, (void *)&restore_if_blocked};
    FakeStdFunc fn = {fn_vt, &pass, {0, 0, 0, 0, 0}, 0};
    fn.self_ptr = &fn;
    typedef void (*foreach_fn)(void *, void *);
    ((foreach_fn)(base + RVA_FOREACH_ENTITY))(base + RVA_GAME_DATA, &fn);
}

/* Stands in for Target::isValidTarget inside the bow aim assist. */
uint8_t hitbox_bow_is_target(void *ent, uint8_t mobs) {
    uint8_t *lp = PTR(dll_base(), RVA_LOCAL_PLAYER);
    if (!is_target(ent, mobs)) return 0;
    return !(lp && blocked(lp, ent));
}
