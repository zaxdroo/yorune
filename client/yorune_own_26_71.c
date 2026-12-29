/*
 * Your own modules. The launcher checks and translates what you write (yorune-launcher/src/own.rs) into own_modules.bin;
 * this file adds those modules to the client and runs them. A program can only do what is listed here, it is stopped when
 * it runs too long, and every address it reads or writes is checked first.
 *
 * Built by build_own.sh into a flat blob that patch_yorune_26_71.py places at .cgui + 0x60000. No imports, no relocations.
 */
#include <stdint.h>

#define OWN_RVA              0x488000u
#define MY_RVA               OWN_RVA
#define MY_ENTRY             "own_entry_table"

void own_register(void *manager);

__attribute__((naked, section(".text.entry")))
void own_entry_table(void) {
    __asm__(".p2align 3\n jmp own_register\n");
}

#include "yorune_shared_26_71.h"

#define RVA_REGISTER_BOTS    0x468000u
#define RVA_KEYS_DOWN        0x3BA338u   /* one byte for each key */
#define RVA_IAT_GETPROC      0x339FE0u
#define COUNT                12          /* most of them at once */
#include "yorune_adding_26_71.h"

/* ---- the file, as own.rs writes it --------------------------------------------------------------------------------- */

#define MAGIC        0x4E574F59u         /* "YOWN" */
#define FORMAT       1u
#define FILE_MOST    (96u << 10)
enum { TICK, START, STOP, DRAW, MOVE, ATTACK, EVENTS };

typedef struct { char name[16], tip[16]; uint8_t kind, pad[3]; float value, low, high; } Setting;        /* kind: 0 switch, 1 number */
typedef struct {
    char name[16], tip[48];
    uint8_t category, settings, vars, pad;
    Setting setting[8];
    uint32_t start[EVENTS], code, code_size, texts, text_size;                /* start: where each event begins in the code, or -1 */
} Program;
typedef struct { uint32_t magic, format, client, stamp, size, count; } Head;

static uint8_t *g_file[2];               /* the one in use, and the one before: another thread may still be in that */
static int g_which;
static uint32_t g_stamp;
static struct {
    uint8_t *mod;
    Program *program;                    /* 0 = not in the file any more */
    char name[16];
    uint32_t shape;                      /* its settings: a change of those needs a new start of the client */
    double vars[32];
    int failed, says, line;
    const char *why;
} g_own[COUNT];
static int g_count, g_dirty = 1;
static char g_console[3000];
static int g_said;

/* ---- windows ------------------------------------------------------------------------------------------------------- */

typedef void *(*open_fn)(const uint16_t *, uint32_t, uint32_t, void *, uint32_t, uint32_t, void *);
typedef int32_t (*read_fn)(void *, void *, uint32_t, uint32_t *, void *);
typedef int32_t (*write_fn)(void *, const void *, uint32_t, uint32_t *, void *);
typedef int32_t (*close_fn)(void *);
typedef uint32_t (*env_fn)(const uint16_t *, uint16_t *, uint32_t);
typedef int32_t (*bad_write_fn)(void *, uint64_t);
static struct { int asked; open_fn open; read_fn read; write_fn write; close_fn close; env_fn env; bad_write_fn bad_write; } g_win;

static int windows(void) {
    if (!g_win.asked) {
        typedef void *(*module_fn)(const uint16_t *);
        typedef void *(*proc_fn)(void *, const char *);
        static const uint16_t kernel[] = {'k', 'e', 'r', 'n', 'e', 'l', '3', '2', '.', 'd', 'l', 'l', 0};
        uint8_t *base = dll_base();
        void *lib = (*(module_fn *)(base + RVA_IAT_GETMODULE))(kernel);
        proc_fn proc = *(proc_fn *)(base + RVA_IAT_GETPROC);
        g_win.asked = 1;
        if (lib && proc) {
            g_win.open = (open_fn)proc(lib, "CreateFileW");
            g_win.read = (read_fn)proc(lib, "ReadFile");
            g_win.write = (write_fn)proc(lib, "WriteFile");
            g_win.close = (close_fn)proc(lib, "CloseHandle");
            g_win.env = (env_fn)proc(lib, "GetEnvironmentVariableW");
            g_win.bad_write = (bad_write_fn)proc(lib, "IsBadWritePtr");
        }
    }
    return g_win.open && g_win.read && g_win.write && g_win.close && g_win.env;
}

static void *open_data(const char *name, int writing) {
    static const uint16_t where[] = {'L', 'O', 'C', 'A', 'L', 'A', 'P', 'P', 'D', 'A', 'T', 'A', 0};
    uint16_t path[320];
    if (!windows()) return 0;
    uint32_t n = g_win.env(where, path, 260);
    if (!n || n >= 260) return 0;
    for (const char *s = "\\Yorune\\"; *s; s++) path[n++] = (uint8_t)*s;
    for (const char *s = name; *s && n < 318; s++) path[n++] = (uint8_t)*s;
    path[n] = 0;
    void *h = writing ? g_win.open(path, 0x40000000u, 1, 0, 2, 0x80, 0) : g_win.open(path, 0x80000000u, 7, 0, 3, 0x80, 0);
    return h == (void *)(intptr_t)-1 ? 0 : h;
}

/* ---- telling the launcher how it goes ------------------------------------------------------------------------------ */

static void console(const char *name, const char *words) {
    char line[200];
    int n = append(line, 0, sizeof line, name);
    n = append(line, n, sizeof line, ": ");
    n = append(line, n, sizeof line, words);
    n = append(line, n, sizeof line, "\n");
    if (g_said + n >= (int)sizeof g_console) {                                /* the older half goes */
        int cut = g_said / 2;
        while (cut < g_said && g_console[cut++] != '\n') {}
        for (int i = cut; i < g_said; i++) g_console[i - cut] = g_console[i];
        g_said -= cut;
    }
    for (int i = 0; i < n; i++) g_console[g_said++] = line[i];
    g_dirty = 1;
}

/* own_status.txt: "YOWN1 <stamp>", then for each module its name, how it is and why, a line "--", and what they printed. */
static void write_status(void) {
    static char out[4600];
    uint32_t did;
    int n = append(out, 0, sizeof out, "YOWN1 ");
    n = append_int(out, n, sizeof out, (int)(g_stamp & 0x7FFFFFFF));
    n = append(out, n, sizeof out, "\n");
    for (int i = 0; i < g_count; i++) {
        n = append(out, n, sizeof out, g_own[i].name);
        n = append(out, n, sizeof out, "\t");
        n = append(out, n, sizeof out, !g_own[i].program ? "gone" : g_own[i].failed ? "failed" : g_own[i].mod ? "ok" : "taken");
        n = append(out, n, sizeof out, "\t");
        n = append_int(out, n, sizeof out, g_own[i].line);
        n = append(out, n, sizeof out, "\t");
        n = append(out, n, sizeof out, g_own[i].failed && g_own[i].why ? g_own[i].why : "");
        n = append(out, n, sizeof out, "\n");
    }
    n = append(out, n, sizeof out, "--\n");
    for (int i = 0; i < g_said && n < (int)sizeof out - 1; i++) out[n++] = g_console[i];
    void *h = open_data("own_status.txt", 1);
    if (!h) return;
    g_win.write(h, out, (uint32_t)n, &did, 0);
    g_win.close(h);
    g_dirty = 0;
}

/* ---- reading the file ---------------------------------------------------------------------------------------------- */

static uint32_t own_checksum(void) {                                          /* what the client's own file says about itself */
    uint8_t *base = dll_base();
    return U32(base, U32(base, 0x3C) + 24 + 64);
}

static uint32_t shape_of(const Program *p) {
    uint32_t h = 0x811C9DC5u;
    const uint8_t *s = (const uint8_t *)p->setting;
    for (uint32_t i = 0; i < p->settings * sizeof(Setting); i++) h = (h ^ s[i]) * 0x01000193u;
    return h ^ p->settings;
}

static int same_words(const char *a, const char *b) {
    int i = 0;
    while (a[i] && a[i] == b[i]) i++;
    return a[i] == b[i];
}

/* Plain letters only, and an end. */
static int plain(const char *s, int most, int name) {
    int n = 0;
    for (; n < most && s[n]; n++) {
        int letter = (s[n] >= 'A' && s[n] <= 'Z') || (s[n] >= 'a' && s[n] <= 'z') || (s[n] >= '0' && s[n] <= '9') || s[n] == '_';
        if (name ? !letter : s[n] < ' ' || s[n] > '~') return 0;
    }
    return n < most && (!name || n);
}

/* Is everything in it inside of it? */
static int sound(const uint8_t *file, uint32_t size) {
    const Head *h = (const Head *)file;
    if (size < sizeof(Head) || h->magic != MAGIC || h->format != FORMAT || h->size != size || h->count > COUNT) return 0;
    if (h->client != own_checksum()) return 0;                                /* made for another client: its offsets may be wrong here */
    if (sizeof(Head) + h->count * sizeof(Program) > size) return 0;
    const Program *p = (const Program *)(file + sizeof(Head));
    for (uint32_t i = 0; i < h->count; i++, p++) {
        if (!plain(p->name, 16, 1) || !plain(p->tip, 48, 0) || p->settings > 8 || p->vars > 32 || p->category > 6) return 0;
        if (p->code > size || p->code_size > size - p->code || p->texts > size || p->text_size > size - p->texts) return 0;
        if (p->text_size && file[p->texts + p->text_size - 1]) return 0;
        for (int k = 0; k < EVENTS; k++) if (p->start[k] != 0xFFFFFFFFu && p->start[k] >= p->code_size) return 0;
        for (int k = 0; k < p->settings; k++) if (!plain(p->setting[k].name, 16, 1) || !plain(p->setting[k].tip, 16, 0) || p->setting[k].kind > 1) return 0;
    }
    return 1;
}

/* Reads it when it is new. 1 = there is a new one in g_file[g_which]. */
static int load(void) {
    Head head;
    uint32_t got = 0;
    void *h = open_data("own_modules.bin", 0);
    if (!h) return 0;
    int ok = g_win.read(h, &head, sizeof head, &got, 0) && got == sizeof head && head.magic == MAGIC && head.stamp != g_stamp && head.size <= FILE_MOST;
    if (ok) {
        typedef void *(*new_fn)(uint64_t);
        int into = 1 - g_which;
        if (!g_file[into]) g_file[into] = CALL(new_fn, RVA_OPERATOR_NEW)(FILE_MOST);
        ok = 0;
        if (g_file[into]) {
            for (uint32_t i = 0; i < sizeof head; i++) g_file[into][i] = ((uint8_t *)&head)[i];
            got = 0;
            ok = g_win.read(h, g_file[into] + sizeof head, FILE_MOST - sizeof head, &got, 0) && sound(g_file[into], got + sizeof head);
            g_stamp = head.stamp;
            if (ok) g_which = into;
            else console("Client", head.client == own_checksum() ? "your modules could not be read" : "your modules were made for another client: open the launcher once");
        }
    }
    g_win.close(h);
    return ok;
}

/* ---- running ------------------------------------------------------------------------------------------------------- */

enum { OP_END, OP_NUM, OP_VAR, OP_SET, OP_SETTING, OP_GET, OP_PUT, OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_LT, OP_LE, OP_GT, OP_GE, OP_EQ, OP_NE,
       OP_NOT, OP_NEG, OP_JMP, OP_JZ, OP_CALL, OP_POP, OP_CLEAR, OP_LIT, OP_SHOW, OP_LINE, OP_BOOL };
enum { P_X, P_Y, P_Z, P_VX, P_VY, P_VZ, P_YAW, P_PITCH, P_HEALTH, P_GROUND, P_WATER, P_HURT, P_TICKS, P_SLOT, P_ADDRESS,
       T_FOUND, T_DISTANCE, T_X, T_Y, T_Z, T_HEALTH, T_HURT, T_PLAYER, T_ADDRESS, T_TYPE, G_TIME, G_GAME, G_CLIENT, S_WIDTH, S_HEIGHT, G_MENU, M_AHEAD, M_LEFT, FIELDS };
enum { F_KEY, F_MOUSE, F_ABS, F_MIN, F_MAX, F_FLOOR, F_ROUND, F_SQRT, F_SIN, F_COS, F_RANDOM, F_NEAR, F_BLOCK, F_HELD, F_COUNT, F_ATTACK, F_SWING, F_SAY,
       F_PRINT, F_TEXT, F_BOX, F_JUMP, F_SPRINT, F_FLOAT, F_INT, F_BYTE, F_POINTER, F_SETFLOAT, F_SETINT, F_SETBYTE, F_SOLID, F_FACE, F_DISTANCE, FUNCTIONS };
static const uint8_t g_args[FUNCTIONS] = {1, 0, 1, 2, 2, 1, 1, 1, 1, 1, 2, 1, 3, 0, 1, 0, 0, 0, 0, 4, 5, 0, 0, 1, 1, 1, 1, 2, 2, 2, 3, 3, 3};

typedef struct {
    int own, event, over;                                                     /* over: it went wrong */
    uint8_t *lp, *gm, *keys, *target;
    int type;
    float far, width, height;
    char words[160];
    int written;
} Run;

#define STEPS        20000               /* for one event; far more than anything sensible needs */
#define DEEP         24

static double down_d(double v) { double t = (double)(int64_t)v; return t > v ? t - 1.0 : t; }
static uint32_t words_hash(const char *s, uint64_t n) {
    uint32_t h = 0x811C9DC5u;
    for (uint64_t i = 0; i < n; i++) h = (h ^ (uint8_t)s[i]) * 0x01000193u;
    return h;
}
static uint32_t plain_hash(const char *s, uint64_t n) {                       /* without the "minecraft:" */
    for (uint64_t i = 0; i < n; i++) if (s[i] == ':') return words_hash(s + i + 1, n - i - 1);
    return words_hash(s, n);
}

static double fail(Run *r, const char *why) {
    if (!r->over) { r->over = 1; g_own[r->own].why = why; }
    return 0.0;
}

static float *state_of(uint8_t *actor) { float *s = actor ? (float *)PTR(actor, OFF_STATE) : 0; return readable(s, 36) ? s : 0; }
static float *box_of(uint8_t *actor) { float *s = actor ? (float *)PTR(actor, OFF_BOX) : 0; return readable(s, 24) ? s : 0; }
static float *turn_of(uint8_t *actor) { float *s = actor ? (float *)PTR(actor, OFF_ROTATION) : 0; return readable(s, 8) ? s : 0; }

static double get(Run *r, int field) {
    float *s, *b;
    switch (field) {
    case P_X: case P_Z: return (s = state_of(r->lp)) ? s[field == P_X ? 0 : 2] : 0.0;
    case P_Y: return (b = box_of(r->lp)) ? b[1] : 0.0;
    case P_VX: case P_VY: case P_VZ: return (s = state_of(r->lp)) ? s[6 + field - P_VX] : 0.0;
    case P_YAW: case P_PITCH: return (s = turn_of(r->lp)) ? s[field == P_YAW] : 0.0;
    case P_HEALTH: return r->lp ? health(r->lp) : 0.0;
    case P_GROUND: return r->lp && has(r->lp, MC_ON_GROUND);
    case P_WATER: return r->lp && has(r->lp, MC_IN_WATER);
    case P_HURT: return r->lp ? I32(r->lp, OFF_HURT) : 0.0;
    case P_TICKS: return r->lp ? I32(r->lp, OFF_TICKS) : 0.0;
    case P_SLOT: { Hotbar h; return r->lp && hotbar(r->lp, &h) ? I32(h.supplies, 0x10) + 1 : 0.0; }
    case P_ADDRESS: return (double)(uint64_t)r->lp;
    case T_FOUND: return r->target != 0;
    case T_DISTANCE: return r->target ? r->far : 1e9;
    case T_X: case T_Z: return (s = state_of(r->target)) ? s[field == T_X ? 0 : 2] : 0.0;
    case T_Y: return (b = box_of(r->target)) ? b[1] : 0.0;
    case T_HEALTH: return r->target ? health(r->target) : 0.0;
    case T_HURT: return r->target ? I32(r->target, OFF_HURT) : 0.0;
    case T_PLAYER: return r->target && r->type == 319;
    case T_ADDRESS: return (double)(uint64_t)r->target;
    case T_TYPE: return r->target ? r->type : 0.0;
    case G_TIME: return (double)(now_ms() % 1000000000) / 1000.0;
    case G_GAME: return (double)(uint64_t)game_base();
    case G_CLIENT: return (double)(uint64_t)dll_base();
    case S_WIDTH: return r->width;
    case S_HEIGHT: return r->height;
    case G_MENU: return !keys_usable();
    case M_AHEAD: return r->keys ? F32(r->keys, 0x28) : 0.0;
    case M_LEFT: return r->keys ? F32(r->keys, 0x24) : 0.0;
    }
    return 0.0;
}

static float sane(double v, double most) { return v != v ? 0.0f : (float)(v > most ? most : v < -most ? -most : v); }

static void put(Run *r, int field, double v) {
    float *s;
    switch (field) {
    case P_VX: case P_VY: case P_VZ: if ((s = state_of(r->lp))) s[6 + field - P_VX] = sane(v, 20.0); break;
    case P_YAW: if ((s = turn_of(r->lp))) s[1] = sane(v, 100000.0); break;
    case P_PITCH: if ((s = turn_of(r->lp))) s[0] = sane(v, 89.9); break;
    case P_SLOT: { Hotbar h; int to = (int)sane(v, 100.0) - 1; if (r->lp && to >= 0 && to < 9 && hotbar(r->lp, &h) && I32(h.supplies, 0x10) != to) select_slot(&h, to); break; }
    case M_AHEAD: if (r->keys) F32(r->keys, 0x28) = sane(v, 1.0); break;
    case M_LEFT: if (r->keys) F32(r->keys, 0x24) = sane(v, 1.0); break;
    }
}

/* An address a program may use: a sensible number, and memory that is there. */
static uint8_t *place(Run *r, double v, uint64_t size, int writing) {
    if (!(v >= 65536.0 && v < 140737488355328.0)) { fail(r, "that address is empty"); return 0; }
    uint8_t *p = (uint8_t *)(uint64_t)v;
    if (!readable(p, size)) { fail(r, "nothing is at that address"); return 0; }
    if (writing && (!g_win.bad_write || g_win.bad_write(p, size))) { fail(r, "that address cannot be changed"); return 0; }
    return p;
}

static void find_target(Run *r, float range) {
    Someone all[96];
    int n = r->lp ? everyone(r->lp, all, 96) : 0;
    float *me = state_of(r->lp);
    r->target = 0;
    r->far = range;
    for (int i = 0; me && i < n; i++) {
        uint8_t *a = all[i].actor;
        if (a == r->lp || !(U8(a, OFF_CATEGORIES) & 3) || health(a) <= 0.0f) continue;                   /* players and mobs that live */
        float *s = state_of(a);
        if (!s) continue;
        float x = s[0] - me[0], y = s[1] - me[1], z = s[2] - me[2], d = root(x * x + y * y + z * z);
        if (d <= r->far) { r->far = d; r->target = a; r->type = all[i].type; }
    }
}

static double call(Run *r, int f, const double *a) {
    Hotbar h;
    uint64_t n;
    uint8_t *p;
    switch (f) {
    case F_KEY: return keys_usable() && a[0] >= 0.0 && a[0] < 256.0 && (dll_base() + RVA_KEYS_DOWN)[(int)a[0]] != 0;
    case F_MOUSE: return left_down();
    case F_ABS: return a[0] < 0.0 ? -a[0] : a[0];
    case F_MIN: return a[0] < a[1] ? a[0] : a[1];
    case F_MAX: return a[0] > a[1] ? a[0] : a[1];
    case F_FLOOR: return a[0] > -1e15 && a[0] < 1e15 ? down_d(a[0]) : a[0];
    case F_ROUND: return a[0] > -1e15 && a[0] < 1e15 ? down_d(a[0] + 0.5) : a[0];
    case F_SQRT: return a[0] > 0.0 ? root((float)a[0]) : 0.0;
    case F_SIN: case F_COS: { float x = sane(a[0], 1e6) + (f == F_COS ? 90.0f : 0.0f); x -= 360.0f * (float)down(x / 360.0f); return sine(x * 0.01745329f); }
    case F_RANDOM: return a[0] + (a[1] - a[0]) * (double)(dice() & 0xFFFFFF) / 16777216.0;
    case F_NEAR: find_target(r, sane(a[0], 200.0)); return r->target != 0;
    case F_BLOCK: case F_SOLID: {
        Blocks b;
        int32_t at[3] = {down(sane(a[0], 3e7)), down(sane(a[1], 3e7)), down(sane(a[2], 3e7))};
        if (!r->lp || at[1] < -64 || at[1] > 319 || !blocks_open(r->lp, &b)) return 0.0;
        if (f == F_SOLID) return !empty_at(&b, at[0], at[1], at[2]);
        const char *s = block_name(b.get(b.source, at), &n);
        return s ? plain_hash(s, n) : 0.0;
    }
    case F_HELD: case F_COUNT: {
        if (!r->lp || !hotbar(r->lp, &h)) return 0.0;
        double sum = 0.0;
        for (int i = f == F_HELD ? I32(h.supplies, 0x10) : 0; i < 36; i++) {
            uint8_t *stack = stack_in(&h, i), *item = item_of(stack);
            const char *s = item ? item_name(item, &n) : 0;
            if (f == F_HELD) return s ? plain_hash(s, n) : 0.0;
            if (s && (double)plain_hash(s, n) == a[0]) sum += U8(stack, 0x22);
        }
        return sum;
    }
    case F_ATTACK: {
        if (!r->gm || !r->lp || !r->target || r->far > 6.0f) return 0.0;
        typedef uint8_t (*attack_fn)(void *, void *, float *);
        (*(attack_fn *)(*(uint8_t **)r->gm + ROOMY(VT_ATTACK)))(r->gm, r->target, state_of(r->target));
    }
    /* fall through: a hit swings the arm too */
    case F_SWING: {
        typedef void (*swing_fn)(void *, uint8_t, int);
        if (r->lp) (*(swing_fn **)r->lp)[VT_SWING / 8](r->lp, 4, 0);
        return 1.0;
    }
    case F_SAY: {
        int64_t now = now_ms();
        static int64_t last;
        if (now - last > 400) { last = now; popup(g_own[r->own].name, r->words); }                       /* not a hundred at once */
        return 1.0;
    }
    case F_PRINT: console(g_own[r->own].name, r->words); return 1.0;
    case F_TEXT: case F_BOX: {
        if (r->event != DRAW) return fail(r, "drawing only works in \"when draw\"");
        uint32_t c = (uint32_t)(int64_t)sane(a[f == F_TEXT ? 3 : 4], 16777215.0);
        Color ink = {(float)(c >> 16 & 255) / 255.0f, (float)(c >> 8 & 255) / 255.0f, (float)(c & 255) / 255.0f, f == F_TEXT ? 1.0f : 0.85f};
        float x = sane(a[0], 5000.0), y = sane(a[1], 5000.0);
        if (f == F_TEXT) text(x, y, r->words, sane(a[2], 6.0), ink);
        else { draw_begin(); rect(x, y, x + sane(a[2], 5000.0), y + sane(a[3], 5000.0), ink); draw_end(); }
        return 1.0;
    }
    case F_JUMP:
        if (r->keys) MOVE_JUMP(r->keys);
        else if (r->lp && has(r->lp, MC_ON_GROUND) && state_of(r->lp)) state_of(r->lp)[7] = 0.42f;
        return 1.0;
    case F_SPRINT: if (r->keys) r->keys[0x11] |= 0x01u; return 1.0;
    case F_FLOAT: return (p = place(r, a[0], 4, 0)) ? F32(p, 0) : 0.0;
    case F_INT: return (p = place(r, a[0], 4, 0)) ? I32(p, 0) : 0.0;
    case F_BYTE: return (p = place(r, a[0], 1, 0)) ? *p : 0.0;
    case F_POINTER: return (p = place(r, a[0], 8, 0)) ? (double)U64(p, 0) : 0.0;
    case F_SETFLOAT: if ((p = place(r, a[0], 4, 1))) F32(p, 0) = (float)a[1]; return 1.0;
    case F_SETINT: if ((p = place(r, a[0], 4, 1))) I32(p, 0) = (int32_t)(int64_t)(a[1] > -9e15 && a[1] < 9e15 ? a[1] : 0.0); return 1.0;
    case F_SETBYTE: if ((p = place(r, a[0], 1, 1))) *p = (uint8_t)(int64_t)(a[1] > -9e15 && a[1] < 9e15 ? a[1] : 0.0); return 1.0;
    case F_FACE: case F_DISTANCE: {
        float *s = state_of(r->lp), *t = turn_of(r->lp);
        if (!s || !t) return 0.0;
        float x = sane(a[0], 3e7) - s[0], y = sane(a[1], 3e7) - s[1], z = sane(a[2], 3e7) - s[2], flat = root(x * x + z * z);
        if (f == F_DISTANCE) return root(x * x + y * y + z * z);
        float v[2][2] = {{flat, y}, {-z, x}};                                 /* pitch and yaw, both as an arc tangent */
        for (int i = 0; i < 2; i++) {
            float dx = i ? -v[1][0] : v[0][0], dy = i ? -v[1][1] : -v[0][1], q = dx < 0 ? -dx : dx, w = dy < 0 ? -dy : dy;
            float k = q > w ? w / (q + 1e-9f) : q / (w + 1e-9f), m = k * k, g = (((-0.0464964749f * m + 0.15931422f) * m - 0.327622764f) * m * k + k) * 57.2957795f;
            if (w > q) g = 90.0f - g;
            if (dx < 0) g = 180.0f - g;
            t[i] = dy < 0 ? -g : g;
        }
        return 1.0;
    }
    }
    return 0.0;
}

static void write_number(Run *r, double v) {
    int cap = sizeof r->words;
    if (v != v) { r->written = append(r->words, r->written, cap, "?"); return; }
    if (v < 0.0) { r->written = append(r->words, r->written, cap, "-"); v = -v; }
    if (v >= 2147483647.0) {                                                  /* big ones are addresses */
        char hex[24];
        uint64_t n = v < 1.8e19 ? (uint64_t)v : 0;
        int k = 23;
        hex[k] = 0;
        do { hex[--k] = "0123456789ABCDEF"[n & 15]; n >>= 4; } while (n && k > 2);
        hex[--k] = 'x'; hex[--k] = '0';
        r->written = append(r->words, r->written, cap, hex + k);
        return;
    }
    int cents = (int)((v - (double)(int64_t)v) * 100.0 + 0.5), whole = (int)v;
    if (cents == 100) { whole++; cents = 0; }
    r->written = append_int(r->words, r->written, cap, whole);
    if (!cents) return;
    r->written = append(r->words, r->written, cap, cents < 10 ? ".0" : ".");
    r->written = append_int(r->words, r->written, cap, cents % 10 || cents < 10 ? cents : cents / 10);
}

static void run(int own, int event, uint8_t *gm, uint8_t *keys, uint8_t *hit) {
    Program *p = g_own[own].program;
    if (!p || g_own[own].failed || p->start[event] == 0xFFFFFFFFu) return;
    const uint8_t *file = (const uint8_t *)p;
    file = file >= g_file[0] && g_file[0] && file < g_file[0] + FILE_MOST ? g_file[0] : g_file[1];
    const uint8_t *code = file + p->code;
    const char *texts = (const char *)file + p->texts;
    Run r;
    for (uint32_t i = 0; i < sizeof r; i++) ((volatile uint8_t *)&r)[i] = 0;
    r.own = own; r.event = event; r.gm = gm; r.keys = keys; r.lp = local_player();
    if (!r.lp) return;
    if (event == DRAW && !can_draw(&r.width, &r.height)) return;
    if (hit) {
        float *s = state_of(hit), *me = state_of(r.lp);
        r.target = hit;
        if (s && me) { float x = s[0] - me[0], y = s[1] - me[1], z = s[2] - me[2]; r.far = root(x * x + y * y + z * z); }
    }
    double stack[DEEP], *vars = g_own[own].vars;
    uint32_t at = p->start[event], end = p->code_size;
    int top = 0, line = 0, steps = 0;
    #define NEED(k)  if (top < (k)) { fail(&r, "damaged"); break; }
    #define ROOM     if (top >= DEEP) { fail(&r, "too much in one line"); break; }
    #define BYTES(k) if (at + (k) > end) { fail(&r, "damaged"); break; }
    while (!r.over) {
        if (++steps > STEPS) { fail(&r, "it never ends: a loop runs for ever"); break; }
        BYTES(1);
        int op = code[at++];
        if (op == OP_END) break;
        if (op >= OP_ADD && op <= OP_NE) {
            NEED(2);
            double b = stack[--top], a = stack[top - 1], v = 0.0;
            switch (op) {
            case OP_ADD: v = a + b; break;
            case OP_SUB: v = a - b; break;
            case OP_MUL: v = a * b; break;
            case OP_DIV: v = b != 0.0 ? a / b : 0.0; break;
            case OP_MOD: v = b != 0.0 && a / b < 1e15 && a / b > -1e15 ? a - b * down_d(a / b) : 0.0; break;
            case OP_LT: v = a < b; break;
            case OP_LE: v = a <= b; break;
            case OP_GT: v = a > b; break;
            case OP_GE: v = a >= b; break;
            case OP_EQ: v = a == b; break;
            case OP_NE: v = a != b; break;
            }
            stack[top - 1] = v;
            continue;
        }
        switch (op) {
        case OP_NUM: { ROOM; BYTES(8); uint64_t v = 0; for (int i = 0; i < 8; i++) v |= (uint64_t)code[at++] << (8 * i); union { uint64_t u; double d; } u = {v}; stack[top++] = u.d; break; }
        case OP_VAR: ROOM; BYTES(1); stack[top++] = vars[code[at++] & 31]; break;
        case OP_SET: NEED(1); BYTES(1); vars[code[at++] & 31] = stack[--top]; break;
        case OP_SETTING: { ROOM; BYTES(1); int k = code[at++] & 7; stack[top++] = p->setting[k].kind ? F32(g_own[own].mod, 0x60 + 8 * k) : U8(g_own[own].mod, 0x60 + 8 * k); break; }
        case OP_GET: ROOM; BYTES(1); stack[top] = get(&r, code[at++]); top++; break;
        case OP_PUT: NEED(1); BYTES(1); top--; put(&r, code[at++], stack[top]); break;
        case OP_NOT: NEED(1); stack[top - 1] = stack[top - 1] == 0.0; break;
        case OP_BOOL: NEED(1); stack[top - 1] = stack[top - 1] != 0.0; break;
        case OP_NEG: NEED(1); stack[top - 1] = -stack[top - 1]; break;
        case OP_JMP: case OP_JZ: {
            BYTES(4);
            uint32_t to = (uint32_t)code[at] | (uint32_t)code[at + 1] << 8 | (uint32_t)code[at + 2] << 16 | (uint32_t)code[at + 3] << 24;
            at += 4;
            if (to >= end) { fail(&r, "damaged"); break; }
            if (op == OP_JZ) { NEED(1); if (stack[--top] != 0.0) break; }
            at = to;
            break;
        }
        case OP_CALL: {
            BYTES(1);
            int f = code[at++];
            if (f >= FUNCTIONS || top < g_args[f]) { fail(&r, "damaged"); break; }
            top -= g_args[f];
            ROOM;
            double v = call(&r, f, stack + top);
            stack[top++] = v;
            break;
        }
        case OP_POP: NEED(1); top--; break;
        case OP_CLEAR: r.written = 0; r.words[0] = 0; break;
        case OP_LIT: { BYTES(2); uint32_t t = (uint32_t)code[at] | (uint32_t)code[at + 1] << 8; at += 2; if (t < p->text_size) r.written = append(r.words, r.written, sizeof r.words, texts + t); break; }
        case OP_SHOW: NEED(1); write_number(&r, stack[--top]); break;
        case OP_LINE: BYTES(2); line = code[at] | code[at + 1] << 8; at += 2; break;
        default: fail(&r, "damaged");
        }
    }
    if (event == DRAW) flush();
    if (r.over) {                                                             /* it stays off until the module is changed */
        g_own[own].failed = 1;
        g_own[own].line = line;
        char say[96];
        int n = append(say, 0, sizeof say, "Line ");
        n = append_int(say, n, sizeof say, line);
        n = append(say, n, sizeof say, ": ");
        append(say, n, sizeof say, g_own[own].why);
        console(g_own[own].name, say);
        popup(g_own[own].name, say);
    }
}

/* ---- the modules ------------------------------------------------------------------------------------------------------ */

static int who(void *self) {
    for (int i = 0; i < g_count; i++) if (g_own[i].mod == self) return i;
    return -1;
}
static Str *own_name(void *self, Str *out) { int i = who(self); make_str(out, i < 0 ? "" : g_own[i].name); return out; }

/* The file changed: the new programs go to the modules that are there. New ones come with the next start of the client. */
static void match(void) {
    Head *h = (Head *)g_file[g_which];
    Program *list = (Program *)(h + 1);
    for (int i = 0; i < g_count; i++) {
        Program *now = 0;
        for (uint32_t k = 0; k < h->count; k++) if (same_words(list[k].name, g_own[i].name)) now = &list[k];
        g_own[i].failed = g_own[i].line = 0;
        g_own[i].why = 0;
        if (now && shape_of(now) != g_own[i].shape) { g_own[i].failed = 1; g_own[i].why = "its settings changed: load the client again"; }
        for (int k = 0; k < 32; k++) g_own[i].vars[k] = 0.0;
        g_own[i].program = now;
    }
    g_dirty = 1;
}

static void look_for_changes(void) {
    int64_t now = now_ms();
    static int64_t last;
    if (now - last < 700) return;
    last = now;
    if (load()) match();
    if (g_dirty) write_status();
}

static void own_tick(void *self, void *gm) { int i = who(self); if (i < 0) return; look_for_changes(); run(i, TICK, gm, 0, 0); }
static void own_start(void *self) { int i = who(self); if (i < 0) return; for (int k = 0; k < 32; k++) g_own[i].vars[k] = 0.0; if (g_own[i].line) { g_own[i].failed = g_own[i].line = 0; g_dirty = 1; } look_for_changes(); run(i, START, 0, 0, 0); }      /* switched on again: another try */
static void own_stop(void *self) { int i = who(self); if (i < 0) return; run(i, STOP, 0, 0, 0); look_for_changes(); }
static void own_draw(void *self, void *ctx) { (void)ctx; int i = who(self); if (i >= 0) run(i, DRAW, 0, 0, 0); }
static void own_move(void *self, uint8_t *keys) { int i = who(self); if (i >= 0 && keys_usable()) run(i, MOVE, 0, keys, 0); }
static void own_attack(void *self, uint8_t *actor) { int i = who(self); if (i >= 0 && readable(actor, 0x2A0)) run(i, ATTACK, 0, 0, actor); }

void own_register(void *manager) {
    typedef void (*others_fn)(void *);
    CALL(others_fn, RVA_REGISTER_BOTS)(manager);
    if (!manager || g_count || !load()) return;
    Head *h = (Head *)g_file[g_which];
    Program *p = (Program *)(h + 1);
    for (uint32_t i = 0; i < h->count; i++, p++) {
        int k = 0;
        for (; p->name[k]; k++) g_own[i].name[k] = p->name[k];
        g_own[i].name[k] = 0;
        g_own[i].program = p;
        g_own[i].shape = shape_of(p);
        g_count = (int)i + 1;
        uint8_t *m = add_module(manager, (int)i, p->category, g_own[i].name, p->tip, own_name, (void *)own_tick, (void *)own_stop, (void *)own_draw);
        g_own[i].mod = m;
        if (!m) { console(g_own[i].name, "there is a module with this name already"); continue; }
        g_table[i][0x58 / 8] = (void *)own_start;
        listen((int)i, (void *)own_attack, (void *)own_move);
        for (int s = 0; s < p->settings; s++) {
            Setting *t = &p->setting[s];
            if (t->kind) add_float(m, 0x60u + 8u * (uint32_t)s, t->name, t->tip, t->value, t->low, t->high);
            else add_bool(m, 0x60u + 8u * (uint32_t)s, t->name, t->tip, t->value != 0.0f);
        }
    }
    write_status();
}
