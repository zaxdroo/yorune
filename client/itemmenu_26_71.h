/*
 * The Items tab of the in-game menu: every item of the creative inventory with its icon, a search, a count and
 * enchantments up to level 32767. Included by clickgui_sidebar_26_71.c, which also holds the game numbers (IM_...).
 *
 * Only for worlds this computer runs: items are added the way the client's own .dupe command does it, and that is
 * refused when there is no local server. The menu only asks; cgui_items_tick does it in the player's own tick.
 */
#define IM_ITEM_SIZE       0x80u     /* one entry of the creative list */
#define IM_MOST            4096
#define IM_KINDS           42
#define IM_CELL            20.0f
#define IM_ROW             12.0f
#define IM_LAYER           90
#define IM_GIFTS           64
#define IM_TOP_LEVEL       32767     /* the game saves levels in two bytes */

enum { IM_IDLE, IM_GIVE, IM_ENCHANT_HELD };

/* id in the game, name, and the level "Ultimate" uses: some would flood or freeze the world at the top level */
typedef struct { uint8_t id; char name[23]; uint16_t best; } ImEnchant;
static const ImEnchant g_enchants[IM_KINDS] = {
    { 9, "Sharpness", 32767 }, { 10, "Smite", 32767 }, { 11, "Bane of Arthropods", 32767 }, { 13, "Fire Aspect", 32767 },
    { 12, "Knockback", 100 }, { 14, "Looting", 100 }, { 17, "Unbreaking", 32767 }, { 26, "Mending", 1 },
    { 15, "Efficiency", 32767 }, { 18, "Fortune", 100 }, { 16, "Silk Touch", 1 },
    { 0, "Protection", 32767 }, { 1, "Fire Protection", 32767 }, { 3, "Blast Protection", 32767 }, { 4, "Projectile Protection", 32767 },
    { 2, "Feather Falling", 32767 }, { 5, "Thorns", 32767 }, { 6, "Respiration", 32767 }, { 8, "Aqua Affinity", 1 },
    { 7, "Depth Strider", 3 }, { 25, "Frost Walker", 2 }, { 36, "Soul Speed", 10 }, { 37, "Swift Sneak", 5 },
    { 19, "Power", 32767 }, { 20, "Punch", 100 }, { 21, "Flame", 1 }, { 22, "Infinity", 1 },
    { 33, "Multishot", 1 }, { 34, "Piercing", 127 }, { 35, "Quick Charge", 5 },
    { 29, "Impaling", 32767 }, { 30, "Riptide", 10 }, { 31, "Loyalty", 10 }, { 32, "Channeling", 1 },
    { 39, "Density", 32767 }, { 40, "Breach", 32767 }, { 38, "Wind Burst", 10 }, { 41, "Lunge", 10 },
    { 23, "Luck of the Sea", 100 }, { 24, "Lure", 5 },
    { 27, "Curse of Binding", 0 }, { 28, "Curse of Vanishing", 0 },
};

static struct {
    const uint8_t *list, *end;       /* the player's creative list the rest was made from */
    int32_t  total, shown, pick;     /* pick: place in the list, -1 for none */
    int32_t  count, level;
    uint16_t place[IM_MOST];         /* the entries that match the search */
    uint16_t on[IM_KINDS];           /* level of each enchantment, 0 = off */
    char     searched[MAX_SEARCH], name[64];
    char     typed[6];
    uint8_t  typing, wanted, ready;
    float    scroll, scroll_to, below, below_to;
    struct { int at, count; } gift[IM_GIFTS];      /* the Build page asked for these */
    int      gifts;
} g_items;

static uint8_t g_item_box[0x140] __attribute__((aligned(16)));    /* an ItemStack, and at +0xBC whether it shines */

/* ---- the game ------------------------------------------------------------------------------------------------ */

static uint8_t *im_game(void) { return (uint8_t *)(*(get_mod_w_fn *)(g_ui.base + RVA_IAT_GETMODHANDLEW))((const uint16_t *)0); }

__attribute__((noinline)) static uint8_t *im_player(void) {
    uint8_t *ci = *(uint8_t **)(g_ui.base + RVA_CLIENT_INSTANCE);
    if (!ci) return (uint8_t *)0;
    return ((uint8_t *(*)(void *))(*(void ***)ci)[OFF_CI_GET_LP_VT / 8])(ci);
}

static uint8_t im_own_world(void) {
    uint8_t *mg = *(uint8_t **)(g_ui.base + RVA_MINECRAFT_GAME);
    return mg && *(void **)(mg + OFF_MG_SERVER_INST) != (void *)0;
}

static uint8_t *im_item(const uint8_t *entry) {
    uint8_t **held = *(uint8_t ***)(entry + 8);
    return held ? *held : (uint8_t *)0;
}

static void im_make(uint8_t *box, const uint8_t *entry) {
    ((void (*)(void *))(g_ui.base + RVA_STACK_CTOR))(box);
    ((void (*)(void *, const void *))(g_ui.base + RVA_STACK_ASSIGN))(box, entry);
}
static void im_drop(uint8_t *box) { ((void (*)(void *))(g_ui.base + RVA_STACK_DTOR))(box); }

static void im_name(const uint8_t *entry, char *out, uint64_t cap) {
    MsvcStdString s;
    s.size = 0; s.cap = 15u; s.u.buf[0] = '\0';
    ((void *(*)(const void *, MsvcStdString *))(im_game() + IM_MC_NAME))(entry, &s);
    const char *from = std_str_cstr(&s);
    uint64_t n = 0;
    while (*from && *from != '\n' && n + 1 < cap) {
        if ((uint8_t)from[0] == 0xC2u && (uint8_t)from[1] == 0xA7u && from[2]) { from += 3; continue; }   /* a colour code */
        out[n++] = *from++;
    }
    while (*from && n > 0 && ((uint8_t)*from & 0xC0u) == 0x80u && ((uint8_t)out[n - 1] & 0x80u)) {        /* cut inside a letter */
        if (((uint8_t)out[--n] & 0xC0u) == 0xC0u) break;
    }
    out[n] = '\0';
    free_std_str(g_ui.base, &s);
}

/* The game's own function for an icon that flies into a slot: sets up drawing, draws, and cleans up. */
static void im_icon(const uint8_t *entry, float x, float y, float scale, uint8_t shine) {
    typedef void (*icon_fn)(void *ui, void *client, void *stack, float x, float y, float scale, int layer);
    void *ui[4] = { (void *)0, (void *)0, ((void *(*)(void))(g_ui.base + RVA_GET_SCREEN_CTX))(), (void *)0 };
    if (!ui[2] || !im_item(entry)) return;
    im_make(g_item_box, entry);
    g_item_box[0xBC] = shine;
    ((icon_fn)(im_game() + IM_MC_ICON))(ui, *(void **)(g_ui.base + RVA_CLIENT_INSTANCE), g_item_box, x, y, scale, IM_LAYER);
    im_drop(g_item_box);
}

static int im_chosen(void) {
    int n = 0;
    for (int i = 0; i < IM_KINDS; i++) if (g_items.on[i]) n++;
    return n;
}

/* Writes the whole list at once: adding one by one, the game refuses those that do not go together. */
static void im_enchant(uint8_t *stack) {
    static struct { uint32_t id, level; } rows[IM_KINDS];
    struct { uint64_t slots; void *part[3][3]; } all;
    mem_zero(&all, sizeof(all));
    int n = 0;
    for (int i = 0; i < IM_KINDS; i++) {
        if (!g_items.on[i]) continue;
        rows[n].id = g_enchants[i].id; rows[n].level = g_items.on[i]; n++;
    }
    all.part[0][0] = rows; all.part[0][1] = rows + n; all.part[0][2] = rows + n;
    ((void (*)(void *, void *))(im_game() + IM_MC_SAVE_ENCHANTS))(stack, &all);
}

/* One line of an inventory transaction: what slot `at` of `source` held before and holds after. */
static void im_report(void *manager, int source, int at, void *before, void *after) {
    static uint8_t action[0x240] __attribute__((aligned(16)));
    int32_t from[3] = { source, source ? 0xFF : 0, 0 };
    ((void *(*)(void *, int, void *, void *, void *))(g_ui.base + RVA_ACTION_CTOR))(action, at, before, after, from);
    ((void (*)(void *, void *, int))(g_ui.base + RVA_ACTION_ADD))(manager, action, 0);
    ((void (*)(void *))(g_ui.base + RVA_ACTION_DTOR))(action);
}
#define IM_FROM_NOWHERE 99999

static const char *im_give(uint8_t *manager, void *bag) {
    void **vt = *(void ***)bag;
    int left = g_items.count, given = 0;
    if (g_items.pick < 0 || g_items.pick >= g_items.total) return "Pick an item first";
    const uint8_t *entry = g_items.list + (uint32_t)g_items.pick * IM_ITEM_SIZE;
    if (!im_item(entry)) return "Pick an item first";
    while (left > 0) {
        if (((int (*)(void *))vt[0xE0 / 8])(bag) < 0) break;                        /* no empty slot */
        im_make(g_item_box, entry);
        int most = ((uint8_t (*)(void *))(im_game() + IM_MC_MAX_STACK))(g_item_box);
        int now = left < most ? left : most;
        if (now < 1) now = 1;
        g_item_box[0x22] = (uint8_t)now;
        if (im_chosen()) im_enchant(g_item_box);
        im_report(manager, IM_FROM_NOWHERE, 0, g_item_box, (void *)0);               /* the slot's own change reports the rest */
        ((uint8_t (*)(void *, void *))vt[0x58 / 8])(bag, g_item_box);
        im_drop(g_item_box);
        left -= now; given += now;
    }
    return given ? (left > 0 ? "Inventory full" : "Given!") : "Inventory full";
}

#include "buildfacts_26_71.h"
void *bots_build(int what, const void *more);
static const char *im_enchant_held(uint8_t *manager, uint8_t *supplies, void *bag) {
    int at = *(int32_t *)(supplies + 0x10);
    uint8_t *held = ((uint8_t *(*)(void *, int))(*(void ***)bag)[0x38 / 8])(bag, at);
    if (!held || !im_item(held) || !held[0x22]) return "Hold an item first";
    Enchants e;                                                                       /* in a world of one's own the server writes it: then it is real for everybody */
    e.n = 0;
    for (int i = 0; i < IM_KINDS && e.n < 48; i++) if (g_items.on[i]) { e.row[e.n][0] = g_enchants[i].id; e.row[e.n++][1] = g_items.on[i]; }
    const BuildFacts *f = (const BuildFacts *)bots_build(BD_ENCHANT, &e);
    if (f && f->enchant == EN_BUSY) { g_items.wanted = IM_ENCHANT_HELD; return "Enchanted!"; }
    if (f && f->enchant == EN_EMPTY) return "Hold an item first";
    if (f && f->enchant == EN_DONE) return "Enchanted!";
    im_report(manager, 0, at, held, (void *)0);
    im_report(manager, IM_FROM_NOWHERE, 0, (void *)0, held);
    im_enchant(held);
    im_report(manager, IM_FROM_NOWHERE, 0, held, (void *)0);
    im_report(manager, 0, at, (void *)0, held);
    return "Enchanted!";
}

/* What the Build page asked for: one kind after the other, a stack at a time. */
static void im_gifts(uint8_t *manager, void *bag) {
    int pick = g_items.pick, count = g_items.count, got = 0, full = 0;
    uint16_t on[IM_KINDS];
    for (int i = 0; i < IM_KINDS; i++) { on[i] = g_items.on[i]; g_items.on[i] = 0; }
    for (int i = 0; i < g_items.gifts && !full; i++) {
        g_items.pick = g_items.gift[i].at; g_items.count = g_items.gift[i].count;
        const char *said = im_give(manager, bag);
        got += str_cmp_ci(said, "Given!") == 0;
        full = str_cmp_ci(said, "Inventory full") == 0;
    }
    for (int i = 0; i < IM_KINDS; i++) g_items.on[i] = on[i];
    g_items.pick = pick; g_items.count = count; g_items.gifts = 0;
    toast_set(full ? "Your bag is full: build a part, then get the rest" : got ? "Given!" : "Inventory full");
}

/* The menu module's tick (its slot was empty). It runs while the menu is open. */
void cgui_items_tick(void *self, void *game_mode) {
    (void)self; (void)game_mode;
    uint8_t what = g_items.wanted;
    if (!what && !g_items.gifts) return;
    g_items.wanted = IM_IDLE;
    uint8_t *me = im_player();
    if (!me || !im_own_world()) { g_items.gifts = 0; if (me) toast_set("Only in your own worlds"); return; }
    if (*(const uint8_t **)(me + OFF_PLAYER_CREATIVE) != g_items.list) { g_items.gifts = 0; return; }        /* the list was replaced since the click */
    uint8_t *supplies = ((uint8_t *(*)(void *))(g_ui.base + RVA_GET_SUPPLIES))(me);
    uint8_t *manager = ((uint8_t *(*)(void *))(g_ui.base + RVA_GET_TRANSACTIONS))(me);
    void *bag = supplies ? *(void **)(supplies + 0xB8) : (void *)0;
    if (!bag || !manager) { g_items.gifts = 0; return; }
    if (g_items.gifts) { im_gifts(manager, bag); if (!what) return; }
    toast_set(what == IM_GIVE ? im_give(manager, bag) : im_enchant_held(manager, supplies, bag));
}

/* ---- the list and the search ---------------------------------------------------------------------------------- */

static void im_search(void) {
    char id_like[MAX_SEARCH];
    str_copy(g_items.searched, sizeof(g_items.searched), g_ui.search);
    str_copy(id_like, sizeof(id_like), g_ui.search);
    for (char *c = id_like; *c; c++) if (*c == ' ') *c = '_';
    g_items.shown = 0;
    for (int i = 0; i < g_items.total; i++) {
        const uint8_t *entry = g_items.list + (uint32_t)i * IM_ITEM_SIZE;
        uint8_t *item = im_item(entry);
        if (!item) continue;
        if (id_like[0]) {
            char name[96];
            if (!str_contains_ci(std_str_cstr((const MsvcStdString *)(item + 0xD8)), id_like)) {
                im_name(entry, name, sizeof(name));
                if (!str_contains_ci(name, g_ui.search)) continue;
            }
        }
        g_items.place[g_items.shown++] = (uint16_t)i;
    }
    g_items.scroll = g_items.scroll_to = 0.0f;
}

/* Is there a list to show? Looks at it again when the game has replaced it. */
__attribute__((noinline)) static uint8_t im_refresh(uint8_t *me) {
    const uint8_t *list = *(const uint8_t **)(me + OFF_PLAYER_CREATIVE), *end = *(const uint8_t **)(me + OFF_PLAYER_CREATIVE + 8);
    if (!g_items.ready) { g_items.ready = 1; g_items.count = 1; g_items.level = IM_TOP_LEVEL; g_items.pick = -1; }
    if (list != g_items.list || end != g_items.end) {
        uint64_t bytes = (uint64_t)(end - list);
        g_items.list = list; g_items.end = end; g_items.total = 0; g_items.shown = 0; g_items.pick = -1;
        g_items.wanted = IM_IDLE;
        if (!list || end <= list || bytes % IM_ITEM_SIZE || bytes > IM_MOST * IM_ITEM_SIZE) return 0;
        if ((*(int32_t (**)(const void *, uint64_t))(g_ui.base + RVA_IAT_BADREADPTR))(list, bytes)) return 0;
        g_items.total = (int32_t)(bytes / IM_ITEM_SIZE);
        im_search();
    } else if (g_items.total && str_cmp_ci(g_items.searched, g_ui.search) != 0) im_search();
    return g_items.total > 0;
}

/* ---- keys: typing a level ------------------------------------------------------------------------------------- */

static uint8_t im_key(int vk) {
    if (!g_items.typing) return 0;
    int n = (int)str_len(g_items.typed);
    int digit = (vk >= '0' && vk <= '9') ? vk - '0' : (vk >= 0x60 && vk <= 0x69) ? vk - 0x60 : -1;
    if (digit >= 0 && n < 5) { g_items.typed[n] = (char)('0' + digit); g_items.typed[n + 1] = '\0'; }
    else if (vk == 0x08 && n > 0) g_items.typed[n - 1] = '\0';
    else if (vk == 0x0D || vk == 0x1B) g_items.typing = 0;
    if (g_items.typed[0]) g_items.level = i_clamp(parse_int(g_items.typed), 1, IM_TOP_LEVEL);
    return 1;
}

/* ---- drawing -------------------------------------------------------------------------------------------------- */

static void im_message(float x, float y, float w, float h, const char *msg, float tsz, float alpha) {
    msg = tr(msg);
    float sz = fit_sz(msg, w - 12.0f, tsz);
    float tw = f_min(dr_text_w(msg, sz), w - 12.0f);
    dr_text_clipped(x + (w - tw) * 0.5f, y + h * 0.42f, w - 10.0f, msg, c_alpha(g_ui.c_text_muted, alpha), sz);
}

static void im_scrollbar(float x, float y, float h, float at, float most, float total, float alpha) {
    if (most <= 1.0f) return;
    float bh = f_max(14.0f, h * (h / total));
    float by = y + (h - bh) * f_clamp(at / most, 0.0f, 1.0f);
    dr_round_rect(x, y, x + 2.4f, y + h, 1.2f, c_wash(0.07f * alpha));
    dr_round_rect(x, by, x + 2.4f, by + bh, 1.2f, c_alpha(g_ui.c_accent, 0.80f * alpha));
}

static void im_slide(float *at, float *to, float most, uint8_t over, float step) {
    if (over && g_ui.wheel_delta != 0) { *to += (float)g_ui.wheel_delta * step; g_ui.wheel_delta = 0; }
    *to = f_clamp(*to, 0.0f, most);
    *at = g_cfg.animations ? f_lerp(*at, *to, f_clamp(g_ui.dt * 16.0f, 0.0f, 1.0f)) : *to;
}

static void im_cell(float x, float y, float s, uint8_t picked, uint8_t over, float alpha) {
    if (g_ui.is_mc) {
        dr_mc_slot(x, y, x + s, y + s, picked ? c_lerp(g_ui.c_surface, g_ui.c_accent, 0.45f) : g_ui.c_surface, alpha);
        if (over) dr_rect_outline(x, y, x + s, y + s, 0.8f, c_alpha(g_ui.c_text, 0.7f * alpha));
    } else if (picked || over) {
        dr_round_rect(x, y, x + s, y + s, 3.0f, picked ? c_alpha(g_ui.c_accent, 0.85f * alpha) : c_wash(0.13f * alpha));
    } else dr_round_rect(x, y, x + s, y + s, 3.0f, c_wash(0.05f * alpha));
}

static void im_panel(float x, float y, float w, float h, float tsz, float alpha) {
    float y1 = y + h - 4.0f, in = x + 7.0f, iw = w - 14.0f, bsz = tsz * 0.84f;
    const uint8_t *entry = g_items.pick >= 0 ? g_items.list + (uint32_t)g_items.pick * IM_ITEM_SIZE : (const uint8_t *)0;
    dr_rect(x, y + 1.0f, x + 1.0f, y + h - 1.0f, c_alpha(g_ui.c_divider, alpha));

    /* what is picked */
    im_cell(in, y + 5.0f, 24.0f, 0, 0, alpha);
    dr_text_clipped(in + 28.0f, y + 6.5f, iw - 28.0f, entry ? g_items.name : tr("Pick an item"),
                    c_alpha(entry ? g_ui.c_text : g_ui.c_text_muted, alpha), tsz);
    if (entry && im_item(entry))
        dr_text_clipped(in + 28.0f, y + 18.0f, iw - 28.0f, std_str_cstr((const MsvcStdString *)(im_item(entry) + 0xD8)),
                        c_alpha(g_ui.c_text_muted, alpha), tsz * 0.76f);

    /* how many */
    char num[8]; fmt_int(num, 0, sizeof(num), g_items.count);
    float norm = (float)(g_items.count - 1) / 63.0f;
    if (draw_cfg_slider_row(x + 3.0f, y + 32.0f, w - 6.0f, 18.0f, "Count", num, norm, DRAG_ITEM_COUNT, &norm, bsz, y, y1, alpha))
        g_items.count = i_clamp(1 + i_round(norm * 63.0f), 1, 64);

    /* which level a click puts on */
    float ly = y + 53.0f, fx = in + iw - 40.0f;
    dr_text_clipped(in, ly + 2.0f, iw - 44.0f, tr("Level"), c_alpha(g_ui.c_text_dim, alpha), bsz);
    uint8_t fhov = hit(fx, ly, fx + 40.0f, ly + 12.0f);
    if (g_ui.is_ink) dr_ink_box(fx, ly, fx + 40.0f, ly + 12.0f, g_ui.ctrl_r, g_items.typing ? 1.4f : 0.8f, g_ui.c_card, c_ink(1.0f), alpha);
    else {
        dr_round_rect(fx, ly, fx + 40.0f, ly + 12.0f, g_ui.is_mc ? 0.0f : 3.0f, c_alpha(g_ui.c_surface, alpha));
        dr_rect_outline(fx, ly, fx + 40.0f, ly + 12.0f, 0.7f, g_items.typing ? c_alpha(g_ui.c_accent, alpha) : c_wash((fhov ? 0.30f : 0.14f) * alpha));
    }
    char lev[8]; fmt_int(lev, 0, sizeof(lev), g_items.level);
    const char *shown = g_items.typing ? g_items.typed : lev;
    float lw = dr_text_w(shown, bsz);
    dr_text(fx + (40.0f - lw) * 0.5f, ly + (12.0f - dr_font_h(bsz)) * 0.5f - 0.2f, shown, c_alpha(g_ui.c_text, alpha), bsz, 0);
    if (g_items.typing && (((int)(g_ui.time_sec * 2.0f)) & 1) == 0)
        dr_rect(fx + 20.5f + lw * 0.5f, ly + 2.5f, fx + 21.3f + lw * 0.5f, ly + 9.5f, c_alpha(g_ui.c_accent2, alpha));
    if (g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
        if (fhov) { g_ui.click_l = 0; g_items.typing = 1; g_items.typed[0] = '\0'; g_ui.search_focused = 0; }
        else g_items.typing = 0;
    }
    static const int16_t quick[5] = { 1, 5, 100, 1000, IM_TOP_LEVEL };
    float qw = (iw - 8.0f) / 5.0f;
    for (int i = 0; i < 5; i++) {
        char q[8]; fmt_int(q, 0, sizeof(q), quick[i]);
        float qz = tsz * 0.74f, tw = dr_text_w(q, qz);
        if (tw > qw - 3.0f) qz *= (qw - 3.0f) / tw;
        if (draw_button_raw(in + (float)i * (qw + 2.0f), ly + 15.0f, qw, 12.0f, q, g_items.level == quick[i], 1, qz, y, y1, alpha)) {
            g_items.level = quick[i]; g_items.typing = 0;
        }
    }

    /* the enchantments */
    float ey = ly + 31.0f, by = y1 - 32.0f, eh = by - 3.0f - ey;
    float all = (float)IM_KINDS * IM_ROW, most = f_max(0.0f, all - eh);
    im_slide(&g_items.below, &g_items.below_to, most, hit(x, ey, x + w, ey + eh), 24.0f);
    for (int i = 0; i < IM_KINDS; i++) {
        float ry = ey + (float)i * IM_ROW - g_items.below;
        if (!rect_in_clip(ry, ry + IM_ROW - 1.0f, ey, ey + eh)) continue;
        uint8_t on = g_items.on[i] != 0, over = hit(in, ry, in + iw - 5.0f, ry + IM_ROW - 1.0f);
        if (on) dr_round_rect(in, ry, in + iw - 5.0f, ry + IM_ROW - 1.0f, g_ui.is_mc ? 0.0f : 3.0f, c_alpha(g_ui.c_accent, (g_ui.is_ink ? 0.90f : 0.32f) * alpha));
        else if (over) dr_round_rect(in, ry, in + iw - 5.0f, ry + IM_ROW - 1.0f, g_ui.is_mc ? 0.0f : 3.0f, c_wash(0.09f * alpha));
        float ty = ry + (IM_ROW - 1.0f - dr_font_h(bsz)) * 0.5f - 0.2f, room = iw - 11.0f;
        if (on) {
            char l[8]; fmt_int(l, 0, sizeof(l), g_items.on[i]);
            float tw = dr_text_w(l, bsz);
            dr_text(in + iw - 8.0f - tw, ty, l, c_alpha(g_ui.c_text, alpha), bsz, 0);
            room -= tw + 4.0f;
        }
        dr_text_clipped(in + 3.0f, ty, room, g_enchants[i].name, c_alpha((on || over) ? g_ui.c_text : g_ui.c_text_dim, alpha), bsz);
        if (over && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {              /* another level: change it; the same: off */
            g_ui.click_l = 0;
            g_items.on[i] = g_items.on[i] == (uint16_t)g_items.level ? 0 : (uint16_t)g_items.level;
        }
    }
    im_scrollbar(x + w - 5.0f, ey, eh, g_items.below, most, all, alpha);

    float half = (iw - 3.0f) * 0.5f;
    if (draw_button_ex(in, by, half, 13.0f, "Ultimate", 0, 1, bsz, y, y1, alpha))
        for (int i = 0; i < IM_KINDS; i++) g_items.on[i] = g_enchants[i].best;
    if (draw_button_ex(in + half + 3.0f, by, half, 13.0f, "Clear", 0, 0, bsz, y, y1, alpha))
        for (int i = 0; i < IM_KINDS; i++) g_items.on[i] = 0;
    if (draw_button_ex(in, by + 16.0f, half, 15.0f, "Give", entry != (const uint8_t *)0, 1, tsz * 0.92f, y, y1, alpha) && entry)
        g_items.wanted = IM_GIVE;
    if (draw_button_ex(in + half + 3.0f, by + 16.0f, half, 15.0f, "Enchant held", 0, 0, tsz * 0.92f, y, y1, alpha))
        g_items.wanted = IM_ENCHANT_HELD;

    if (entry && alpha > 0.5f) {
        dr_layer_break();
        im_icon(entry, in + 2.0f, y + 7.0f, 1.25f, im_chosen() != 0);
    }
}

__attribute__((noinline)) static void render_items_tab(float x, float y, float w, float h, float tsz, float alpha) {
    uint8_t *me = im_player();
    if (!me || !im_own_world()) {
        im_message(x, y, w, h, me ? "Only in your own worlds" : "Open one of your worlds first", tsz, alpha);
        return;
    }
    if (!im_refresh(me)) { im_message(x, y, w, h, "The game has no item list yet", tsz, alpha); return; }

    float pw = f_clamp(w * 0.46f, 138.0f, 200.0f), gw = w - pw, pad = 6.0f;
    int cols = (int)((gw - pad * 2.0f - 4.0f) / IM_CELL);
    if (cols < 1) cols = 1;
    float left = x + pad + (gw - pad * 2.0f - 4.0f - (float)cols * IM_CELL) * 0.5f, top = y + 5.0f, tall = h - 9.0f;
    int rows = (g_items.shown + cols - 1) / cols;
    float all = (float)rows * IM_CELL, most = f_max(0.0f, all - tall);
    im_slide(&g_items.scroll, &g_items.scroll_to, most, hit(x, y, x + gw, y + h), IM_CELL * 2.0f);
    if (!g_items.shown) im_message(x, y, gw, h, "No matching items", tsz, alpha);

    int first = (int)(g_items.scroll / IM_CELL) * cols, last = first + ((int)(tall / IM_CELL) + 2) * cols;
    if (last > g_items.shown) last = g_items.shown;
    for (int turn = 0; turn < 2; turn++) {                                      /* the cells, then the icons over them */
        if (turn == 1) { if (alpha <= 0.5f) break; dr_layer_break(); }
        for (int i = first; i < last; i++) {
            float cx = left + (float)(i % cols) * IM_CELL, cy = top + (float)(i / cols) * IM_CELL - g_items.scroll;
            if (!rect_in_clip(cy, cy + IM_CELL, top, top + tall)) continue;
            int at = g_items.place[i];
            const uint8_t *entry = g_items.list + (uint32_t)at * IM_ITEM_SIZE;
            if (turn == 1) { im_icon(entry, cx + 1.5f, cy + 1.5f, 1.0f, 0); continue; }
            uint8_t over = hit(cx, cy, cx + IM_CELL - 1.2f, cy + IM_CELL - 1.2f);
            im_cell(cx, cy, IM_CELL - 1.0f, at == g_items.pick, over, alpha);
            if (!over) continue;
            im_name(entry, g_ui.hover_tooltip_buf, sizeof(g_ui.hover_tooltip_buf));
            g_ui.hover_tooltip = g_ui.hover_tooltip_buf;
            if (g_ui.drag_kind != DRAG_NONE || !(g_ui.click_l || g_ui.click_r)) continue;
            if (g_ui.click_r) g_items.wanted = IM_GIVE;                         /* right click: pick it and take it */
            g_ui.click_l = g_ui.click_r = 0; g_ui.search_focused = 0; g_items.typing = 0;
            g_items.pick = at;
            im_name(entry, g_items.name, sizeof(g_items.name));
        }
    }
    im_scrollbar(x + gw - 5.0f, top, tall, g_items.scroll, most, all, alpha);
    im_panel(x + gw, y, pw, h, tsz, alpha);
}
