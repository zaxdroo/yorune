/*
 * Yorune in-game menu (.cgui) for Minecraft 26.71
 *
 * Mounted as PE section ".cgui" at RVA 0x428000 (size 0x16000, RWX).
 * Keeps the Classic ClickGUI untouched and adds a sidebar menu in the Yorune ink
 * style (default, with the mascot), Minecraft-native or Modern rounded, with full
 * live customization, strict viewport clipping, fixed CCW triangle winding,
 * authentic Minecraft fonts (DefaultFont + MinecraftTen / Smooth / UI),
 * search, favorites, keybinds, Inspector/Inline settings, and persistence.
 */

#include <stdint.h>
#include "clickgui_art_26_71.h"
#include "yorune_lang_26_71.h"

/* ============================================================================
 * Verified original_client.dll / Yorune_26_71.dll RVAs
 * ============================================================================ */
#define CGUI_SECTION_RVA        0x428000u
#define HBEXT_SECTION_RVA       0x41C000u

#define RVA_CLASSIC_RENDER      0x1F18A0u
#define RVA_CLASSIC_WHEEL       0x1F23F0u
#define RVA_CLASSIC_KEYUPDATE   0x1F2400u
#define RVA_HBEXT_MOUSE_CLICK   (HBEXT_SECTION_RVA + 0x20u)
#define RVA_HBEXT_KEYHOOK       (HBEXT_SECTION_RVA + 0x40u)

#define RVA_CLOCK_NOW_MS        0x0026A0u
#define RVA_OPERATOR_DELETE     0x2BE540u
#define RVA_SETTING_SHOULD_SHOW 0x18F430u
#define RVA_ENUM_SHOULD_SHOW    0x18D010u

/* DrawUtils & Tessellator */
#define RVA_GET_TESSELLATOR     0x00BE90u
#define RVA_GET_SCREEN_CTX      0x00BEA0u
#define RVA_GET_UI_MATERIAL     0x00BEB0u
#define RVA_DRAW_SET_COLOR      0x00BCD0u
#define RVA_DRAW_FLUSH          0x00BF10u
#define RVA_DRAW_TEXT           0x00C1B0u
#define RVA_DRAW_GET_WIDTH      0x00B2A0u
#define RVA_DRAW_GET_HEIGHT     0x00BED0u
#define RVA_TESS_BEGIN          0x02E6E0u
#define RVA_TESS_COLOR          0x02ECD0u
#define RVA_TESS_VERTEX         0x02E890u
#define RVA_RENDER_MESH         0x037930u

/* Verified FontRepository IDs from original_client.dll @ 0x1802fa0c0 */
#define FONT_MC_TEN             1
#define FONT_MC_DEFAULT         2   /* Authentic pixelated Minecraft font */
#define FONT_SMOOTH             3   /* SmoothFontLatin */
#define FONT_UI                 6   /* UIFont */

/* Globals */
#define RVA_CLIENT_INSTANCE     0x3BA1D0u
#define RVA_LOCAL_PLAYER        0x3BA1D8u
#define RVA_SHOULD_LCLICK       0x3A766Au
#define RVA_SHOULD_RCLICK       0x3A766Bu
#define RVA_RESET_START_POS     0x3A25E9u
#define RVA_MODMGR_INIT         0x3D8CA0u
#define RVA_EMOTE_WHEEL         0x4F0028u   /* yorune_bots: is it open? */
#define RVA_EMOTE_SCROLL        0x4F0030u   /* (up) -> was it for the emotes? */
#define RVA_CLICKGUI_INIT       0x3D8D50u
#define RVA_TIMES_RENDERED      0x3D8E28u
#define RVA_CLICKGUI_MOD1       0x3D8E50u
#define RVA_CLICKGUI_MOD2       0x3D8E30u
#define RVA_CLICKGUI_MOD3       0x3BAA98u
#define RVA_MODMGR_MAP_HEAD     0x3D8CB0u

/* IAT imports */
#define RVA_IAT_GETMODHANDLEW   0x339FD8u
#define RVA_IAT_GETPROCADDR     0x339FE0u
#define RVA_IAT_SLEEP           0x33A0A8u
#define RVA_GAMEDATA_INIT       0x09E7C0u
#define RVA_MINECRAFT_GAME      0x3BA1C8u
#define RVA_IS_LOADING          0x037EA0u   /* the client's own: does the game say that a world is loading? */
#define VT_LOCAL_PLAYER         0x68u       /* ClientInstance: you, or nothing */
#define OFF_TICKS               0x1C0u      /* Actor: counts up while the world goes on */
/* A game number that must have room to grow: always stored in four bytes, so the updater can change it. */
#define ROOMY(n) ({ uint32_t v_; __asm__("movl %1, %0" : "=r"(v_) : "i"(n)); v_; })
#define OFF_MG_CHAT_FILTER      0x1C8u   /* what the NoFilter module writes to */

/* 26.71 ClientInstance / GuiData offsets */
#define OFF_CI_CURSOR_POS       0x5B0u
#define OFF_CI_GUI_DATA         0x678u
#define OFF_CI_GET_LP_VT        0x68u
#define OFF_GD_WIN_SIZE_REAL    0x40u
#define OFF_GD_WIN_SIZE         0x50u

/* Items tab: the client's own helpers around the game's items */
#define RVA_IAT_BADREADPTR      0x33A0F8u
#define RVA_STACK_CTOR          0x03C330u   /* ItemStack() */
#define RVA_STACK_ASSIGN        0x03C190u   /* ItemStackBase::operator= */
#define RVA_STACK_DTOR          0x0412C0u
#define RVA_ACTION_CTOR         0x040B80u   /* (action, slot, before, after, source) */
#define RVA_ACTION_ADD          0x0410E0u   /* (manager, action, 0) */
#define RVA_ACTION_DTOR         0x0411B0u
#define RVA_GET_SUPPLIES        0x07A7D0u
#define RVA_GET_TRANSACTIONS    0x07A7E0u
#define OFF_MG_SERVER_INST      0x16B8u     /* set while this computer runs the world */
#define OFF_PLAYER_CREATIVE     0x640u      /* std::vector<ItemInstance>: the creative inventory, in its order */
/* and the game's */
#define IM_MC_ICON              0xE662270u  /* draws an item in the menu: (ui, client, stack, x, y, scale, layer) */
#define IM_MC_NAME              0x3279210u  /* std::string name(stack), in the game's language */
#define IM_MC_SAVE_ENCHANTS     0x32789F0u  /* (stack, list) */
#define IM_MC_MAX_STACK         0x325FAF0u

#define PRIM_TRIANGLES          2u

/* SettingEntry ValueType values */
#define VT_FLOAT                0u
#define VT_INT                  3u
#define VT_BOOL                 4u
#define VT_ENUM                 6u

/* Tabs */
#define TAB_COMBAT              0
#define TAB_VISUAL              1
#define TAB_MOVEMENT            2
#define TAB_PLAYER              3
#define TAB_WORLD               4
#define TAB_MISC                5
#define TAB_CLIENT              6
#define TAB_ENABLED             7
#define TAB_FAVORITES           8
#define TAB_ITEMS               9
#define TAB_SEED                10
#define TAB_BUILD               11
#define TAB_CUSTOMIZE           12
#define TAB_COUNT               13

/* Config enums */
#define UI_STYLE_CLASSIC        0
#define UI_STYLE_SIDEBAR        1

#define LOOK_MINECRAFT          0   /* Beveled dark Minecraft inventory/slot style */
#define LOOK_MODERN             1   /* Smooth rounded dark glass style */
#define LOOK_YORUNE             2   /* Off-white paper, black ink, one accent, mascot */

#define FONT_CHOICE_MC          0   /* DefaultFont (2) + shadow + MinecraftTen brand */
#define FONT_CHOICE_SMOOTH      1   /* SmoothFontLatin (3) */
#define FONT_CHOICE_UI          2   /* UIFont (6) */

#define ACCENT_SOLID            0
#define ACCENT_GRADIENT         1
#define ACCENT_RAINBOW          2

#define BORDER_GLOW             0
#define BORDER_OUTLINE          1
#define BORDER_FLAT             2

#define CORNER_ROUNDED          0
#define CORNER_SOFT             1
#define CORNER_SHARP            2

#define TOGGLE_PILL             0
#define TOGGLE_DOT              1
#define TOGGLE_BORDER           2

#define SETTINGS_INSPECTOR      0
#define SETTINGS_INLINE         1

#define DENSITY_COZY            0
#define DENSITY_COMPACT         1

#define SIDE_LEFT               0
#define SIDE_RIGHT              1

#define MAX_MODS                220
#define MAX_FAVS                64
#define MAX_SEARCH              32
#define MAX_EXPANDED            32

#define CFG_MAGIC               0x31495542u /* 'BUI1' */
#define CFG_VERSION             3u  /* 3: Yorune look became the default */
#define PRESET_COUNT            8
#define PRESET_YORUNE           7

/* ============================================================================
 * Forward declarations & fixed-offset .entry jump table
 * ============================================================================ */
void cgui_render_dispatch(void);
void cgui_on_mouse_click(int button, uint8_t is_down);
void cgui_on_wheel_scroll(uint8_t direction);
uint8_t cgui_keyhook_keydown(int vk, uint8_t *cancel);
void cgui_on_key_update(int vk, uint8_t is_down, uint8_t *cancel);
uint8_t cgui_wait_for_game(void *module);
void cgui_module_list(void *self, void *ctx);
uint8_t cgui_draw_popups(void **list);
uint8_t cgui_draw_watermark(void);
void cgui_popups_tramp(void);
void cgui_watermark_tramp(void);
void cgui_before_screen_tramp(void);
void cgui_after_screen_tramp(void);
void cgui_nineslice_tramp(void);
void cgui_before_screen(void *scene);
void cgui_after_screen(void *scene, void *ctx);
uint8_t cgui_on_nineslice(void *ctx, void **tex, float *info);
uint8_t cgui_should_block_mouse(int button);
void cgui_items_tick(void *self, void *game_mode);
void *cgui_items_view(int what);
void *adopt_storage(uint8_t *storage, int which);
void found_storage_1(void);
void found_storage_2(void);
void cgui_tab_render(void);
void cgui_tab_key(int vk, uint8_t is_down);

__attribute__((naked, section(".entry")))
void cgui_entry_table(void) {
    __asm__(
        ".align 8\n"
        "jmp cgui_render_dispatch\n"   /* +0x00 */
        ".align 8\n"
        "jmp cgui_on_mouse_click\n"    /* +0x08 */
        ".align 8\n"
        "jmp cgui_on_wheel_scroll\n"   /* +0x10 */
        ".align 8\n"
        "jmp cgui_keyhook_keydown\n"   /* +0x18 */
        ".align 8\n"
        "jmp cgui_on_key_update\n"     /* +0x20 */
        ".align 8\n"
        "jmp cgui_wait_for_game\n"     /* +0x28 */
        ".align 8\n"
        "jmp cgui_module_list\n"       /* +0x30 */
        ".align 8\n"
        "jmp cgui_popups_tramp\n"      /* +0x38 */
        ".align 8\n"
        "jmp cgui_watermark_tramp\n"   /* +0x40 */
        ".align 8\n"
        "jmp cgui_draw_popups\n"       /* +0x48 (tests only) */
        ".align 8\n"
        "jmp cgui_draw_watermark\n"    /* +0x50 (tests only) */
        ".align 8\n"
        "jmp cgui_before_screen_tramp\n" /* +0x58 */
        ".align 8\n"
        "jmp cgui_nineslice_tramp\n"   /* +0x60 */
        ".align 8\n"
        "jmp cgui_after_screen_tramp\n" /* +0x68 */
        ".align 8\n"
        "jmp cgui_before_screen\n"     /* +0x70 (tests only) */
        ".align 8\n"
        "jmp cgui_on_nineslice\n"      /* +0x78 (tests only) */
        ".align 8\n"
        "jmp cgui_should_block_mouse\n" /* +0x80 */
        ".align 8\n"
        "jmp cgui_items_tick\n"       /* +0x88 */
        ".align 8\n"
        "jmp cgui_items_view\n"       /* +0x90 (tests only) */
        ".align 8\n"
        "jmp found_storage_1\n"       /* +0x98 */
        ".align 8\n"
        "jmp found_storage_2\n"       /* +0xA0 */
        ".align 8\n"
        ".float 6.0, 0.0\n"           /* +0xA8: how far down the HUD's boxes start; the Tab UI writes it */
        "jmp cgui_tab_render\n"       /* +0xB0 */
        ".align 8\n"
        "jmp cgui_tab_key\n"          /* +0xB8 */
        ".align 8\n"
        :::
    );
}

#ifdef TEST_BASE                    /* a test says where the client is */
static uint8_t *TEST_BASE;
static uint8_t *get_dll_base(void) { return TEST_BASE; }
#else
__attribute__((noinline))
static uint8_t *get_dll_base(void) {
    uint8_t *p;
    __asm__("leaq cgui_entry_table(%%rip), %0" : "=r"(p));
    return p - CGUI_SECTION_RVA;
}
#endif

/* ============================================================================
 * Types
 * ============================================================================ */
typedef struct {
    union {
        char        buf[16];
        const char *ptr;
    } u;
    uint64_t size;
    uint64_t cap;
} MsvcStdString;

typedef struct {
    float r, g, b, a;
} color4;

typedef struct {
    void    *mod;
    int32_t  cat;
    uint32_t hash;
    char     name[36];
} ModItem;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint8_t  ui_style;        /* 0=Classic, 1=Sidebar */
    uint8_t  panel_look;      /* 0=Minecraft, 1=Modern, 2=Yorune */
    uint8_t  font_choice;     /* 0=MC Pixel, 1=Smooth, 2=UI */
    uint8_t  sidebar_side;    /* 0=Left, 1=Right */
    uint8_t  columns;         /* 1, 2, or 3 */
    uint8_t  density;         /* 0=Cozy, 1=Compact */
    uint8_t  settings_view;   /* 0=Inspector, 1=Inline */
    uint8_t  corner_style;    /* 0=Rounded, 1=Soft, 2=Sharp */
    uint8_t  toggle_style;    /* 0=Switch, 1=Dot, 2=Border */
    uint8_t  border_style;    /* 0=Glow/Accent, 1=Outline/Classic, 2=Flat */
    uint8_t  accent_mode;     /* 0=Solid, 1=Grad, 2=Wave */
    uint8_t  preset_id;       /* 0..7 */
    uint8_t  show_tooltips;
    uint8_t  show_keybinds;
    uint8_t  show_tab_counts;
    uint8_t  show_search_bar;
    uint8_t  search_all_tabs;
    uint8_t  animations;
    uint8_t  accent_rgb[3];
    uint8_t  base_rgb[3];
    uint8_t  hide_mascot;
    uint8_t  plain_title;     /* 1 = leave Minecraft's own title screen alone */
    uint8_t  language;        /* column of yorune_lang_26_71.h: 0=English */
    float    panel_opacity;
    float    backdrop_dim;
    float    sidebar_width;
    float    text_scale;
    float    win_x;
    float    win_y;
    float    win_w;
    float    win_h;
    uint32_t fav_count;
    uint32_t favs[MAX_FAVS];
    uint32_t checksum;
} UiConfig;

#define DRAG_NONE          0
#define DRAG_WIN_MOVE      1
#define DRAG_WIN_RESIZE    2
#define DRAG_SET_FLOAT     3
#define DRAG_SET_INT       4
#define DRAG_CFG_ACC_R     10
#define DRAG_CFG_ACC_G     11
#define DRAG_CFG_ACC_B     12
#define DRAG_CFG_BASE_R    13
#define DRAG_CFG_BASE_G    14
#define DRAG_CFG_BASE_B    15
#define DRAG_CFG_OPACITY   16
#define DRAG_CFG_DIM       17
#define DRAG_CFG_SB_W      18
#define DRAG_CFG_SCALE     19
#define DRAG_ITEM_COUNT    20

typedef void *(*get_mod_w_fn)(const uint16_t *);
typedef void *(*get_proc_fn)(void *, const char *);
typedef uint32_t (*get_env_a_fn)(const char *, char *, uint32_t);
typedef int32_t (*create_dir_w_fn)(const uint16_t *, void *);
typedef void *(*create_file_w_fn)(const uint16_t *, uint32_t, uint32_t, void *, uint32_t, uint32_t, void *);
typedef int32_t (*read_file_fn)(void *, void *, uint32_t, uint32_t *, void *);
typedef int32_t (*write_file_fn)(void *, const void *, uint32_t, uint32_t *, void *);
typedef int32_t (*close_handle_fn)(void *);
typedef int16_t (*get_key_state_fn)(int);

typedef struct {
    uint8_t  cfg_loaded;
    uint8_t  apis_resolved;
    uint8_t  was_open;
    uint8_t  active_tab;
    uint8_t  active_only;
    uint8_t  search_focused;
    uint8_t  swallow_key;
    uint8_t  tab_pill_init;

    uint8_t  down_l, down_r, down_m;
    uint8_t  click_l, click_r, click_m;
    int32_t  wheel_delta;

    uint8_t  drag_kind;
    uint8_t  need_save;
    uint8_t  tess_open;
    uint8_t  text_shadow;
    int32_t  font_id;
    float    font_k;          /* per-font size normalization multiplier */
    void    *drag_entry;
    float    drag_off_x;
    float    drag_off_y;
    float    drag_bar_x;
    float    drag_bar_w;

    void    *binding_mod;
    void    *inspector_mod;
    uint32_t expanded_hashes[MAX_EXPANDED];
    uint32_t expanded_count;

    float    scroll_target;
    float    scroll_cur;
    float    insp_scroll_target;
    float    insp_scroll_cur;
    float    open_anim;
    float    tab_pill_y;
    float    side_target, side_cur, side_was;   /* the list of tabs: scrolled by so much */
    uint8_t  side_tab;
    float    dt;
    float    time_sec;
    int64_t  prev_ms;
    int64_t  last_save_ms;
    char     save_toast[32];
    float    save_toast_t;

    char     search[MAX_SEARCH];
    int32_t  search_len;

    const char *hover_tooltip;
    char        hover_tooltip_buf[128];

    ModItem  mods[MAX_MODS];
    int32_t  mod_count;

    uint8_t *base;
    float    mx, my;
    float    win_sw, win_sh;

    get_env_a_fn     fn_getenv;
    create_dir_w_fn  fn_mkdir;
    create_file_w_fn fn_create_file;
    read_file_fn     fn_read_file;
    write_file_fn    fn_write_file;
    close_handle_fn  fn_close_handle;
    get_key_state_fn fn_get_key_state;

    color4   c_bg;
    color4   c_sidebar;
    color4   c_header;
    color4   c_card;
    color4   c_card_hover;
    color4   c_card_on;
    color4   c_surface;
    color4   c_bevel_hi;
    color4   c_bevel_lo;
    color4   c_outline;
    color4   c_border;
    color4   c_divider;
    color4   c_accent;
    color4   c_accent2;
    color4   c_text;
    color4   c_text_dim;
    color4   c_text_muted;
    float    corner_r;
    float    card_r;
    float    ctrl_r;
    uint8_t  is_mc;
    uint8_t  is_ink;
    uint8_t  pad_theme[2];
    float    open_secs;
    float    wave_t;
    float    px;              /* one physical pixel in GUI units */
} UiState;

static UiConfig g_cfg;
static UiState  g_ui;
static void    *g_tess_ptr;
static int32_t  g_tess_verts;

/* ============================================================================
 * Minecraft-Themed Presets (100% inline strings => zero DIR64 relocs)
 * ============================================================================ */
typedef struct {
    char    name[12];
    uint8_t acc[3];
    uint8_t base[3];
} ThemePreset;

static const ThemePreset g_presets[PRESET_COUNT] = {
    { "Diamond",   {  72, 224, 245 }, {  28,  30,  36 } },
    { "Emerald",   {  62, 214, 108 }, {  26,  33,  29 } },
    { "Gold",      { 245, 198,  66 }, {  34,  31,  24 } },
    { "Redstone",  { 238,  72,  82 }, {  34,  26,  28 } },
    { "Amethyst",  { 184, 128, 255 }, {  30,  26,  39 } },
    { "Netherite", { 222, 226, 232 }, {  31,  31,  34 } },
    { "ClassicMC", {  85, 214,  85 }, {  48,  48,  48 } },
    { "Yorune",    { 255,  98,  68 }, { 241, 236, 224 } },
};

static const char g_tab_names[TAB_COUNT][12] = {
    "Combat",
    "Visual",
    "Movement",
    "Player",
    "World",
    "Misc",
    "Client",
    "Enabled",
    "Favorites",
    "Items",
    "Seed",
    "Build",
    "Customize"
};

/* ============================================================================
 * Freestanding Math, Memory & String Utilities
 * ============================================================================ */
static float f_min(float a, float b) { return a < b ? a : b; }
static float f_max(float a, float b) { return a > b ? a : b; }
static float f_clamp(float x, float lo, float hi) {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}
static float f_lerp(float a, float b, float t) { return a + (b - a) * t; }
static int i_clamp(int x, int lo, int hi) { return (x < lo) ? lo : (x > hi ? hi : x); }
static int i_round(float x) { return (x >= 0.0f) ? (int)(x + 0.5f) : (int)(x - 0.5f); }

static float f_sin(float x) {
    const float TWO_PI = 6.2831853f;
    const float PI     = 3.14159265f;
    while (x > PI)  x -= TWO_PI;
    while (x < -PI) x += TWO_PI;
    /* The series below drifts past a quarter turn, which left cracks at rounded corners. */
    if (x > PI * 0.5f)  x = PI - x;
    if (x < -PI * 0.5f) x = -PI - x;
    float x2 = x * x;
    return x * (1.0f - x2 * (0.16666667f - x2 * (0.00833333f - x2 * 0.00019841f)));
}
static float f_cos(float x) { return f_sin(x + 1.57079633f); }

static color4 c_rgba(float r, float g, float b, float a) {
    color4 c;
    c.r = f_clamp(r, 0.0f, 1.0f);
    c.g = f_clamp(g, 0.0f, 1.0f);
    c.b = f_clamp(b, 0.0f, 1.0f);
    c.a = f_clamp(a, 0.0f, 1.0f);
    return c;
}

static color4 c_lerp(color4 a, color4 b, float t) {
    t = f_clamp(t, 0.0f, 1.0f);
    color4 o;
    o.r = f_lerp(a.r, b.r, t);
    o.g = f_lerp(a.g, b.g, t);
    o.b = f_lerp(a.b, b.b, t);
    o.a = f_lerp(a.a, b.a, t);
    return o;
}

static color4 c_alpha(color4 c, float a) {
    c.a *= f_clamp(a, 0.0f, 1.0f);
    return c;
}

static color4 c_hsv(float h, float s, float v, float a) {
    while (h >= 1.0f) h -= 1.0f;
    while (h < 0.0f)  h += 1.0f;
    float hf = h * 6.0f;
    int sector = (int)hf;
    float f = hf - (float)sector;
    float p = v * (1.0f - s);
    float q = v * (1.0f - s * f);
    float t = v * (1.0f - s * (1.0f - f));
    switch (sector % 6) {
        case 0:  return c_rgba(v, t, p, a);
        case 1:  return c_rgba(q, v, p, a);
        case 2:  return c_rgba(p, v, t, a);
        case 3:  return c_rgba(p, q, v, a);
        case 4:  return c_rgba(t, p, v, a);
        default: return c_rgba(v, p, q, a);
    }
}

#define INK_R 0.082f
#define INK_G 0.071f
#define INK_B 0.059f
static color4 c_ink(float a)   { return c_rgba(INK_R, INK_G, INK_B, a); }
static color4 c_paper(float a) { return c_rgba(0.945f, 0.925f, 0.878f, a); }
/* A faint wash over whatever is below: light on the dark looks, ink on paper. */
static color4 c_wash(float a)  { return g_ui.is_ink ? c_ink(a * 0.9f) : c_rgba(1.0f, 1.0f, 1.0f, a); }

static float f_sqrt(float x) {
    __asm__("sqrtss %0, %0" : "+x"(x));
    return x;
}

static void mem_zero(void *p, uint64_t n) {
    uint8_t *d = (uint8_t *)p;
    for (uint64_t i = 0; i < n; i++) d[i] = 0;
}

static void mem_copy(void *dst, const void *src, uint64_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (uint64_t i = 0; i < n; i++) d[i] = s[i];
}

void *memcpy(void *dst, const void *src, uint64_t n) { mem_copy(dst, src, n); return dst; }
void *memset(void *dst, int val, uint64_t n) {
    uint8_t *d = (uint8_t *)dst;
    for (uint64_t i = 0; i < n; i++) d[i] = (uint8_t)val;
    return dst;
}

static uint64_t str_len(const char *s) {
    uint64_t n = 0;
    while (s && s[n]) n++;
    return n;
}

static uint64_t str_copy(char *dst, uint64_t cap, const char *src) {
    if (!cap) return 0;
    uint64_t i = 0;
    while (src && src[i] && i + 1 < cap) { dst[i] = src[i]; i++; }
    dst[i] = '\0';
    return i;
}

static uint64_t str_append(char *dst, uint64_t pos, uint64_t cap, const char *src) {
    if (!cap) return 0;
    while (src && *src && pos + 1 < cap) dst[pos++] = *src++;
    dst[pos] = '\0';
    return pos;
}

static char ch_lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

static int str_cmp_ci(const char *a, const char *b) {
    while (*a && *b) {
        char la = ch_lower(*a), lb = ch_lower(*b);
        if (la != lb) return (int)(uint8_t)la - (int)(uint8_t)lb;
        a++; b++;
    }
    return (int)(uint8_t)ch_lower(*a) - (int)(uint8_t)ch_lower(*b);
}

static int str_eq_ci(const char *a, const char *b) { return str_cmp_ci(a, b) == 0; }

static int str_contains_ci(const char *hay, const char *needle) {
    if (!needle || !needle[0]) return 1;
    for (int i = 0; hay[i]; i++) {
        int j = 0;
        while (needle[j] && hay[i + j] && ch_lower(hay[i + j]) == ch_lower(needle[j])) j++;
        if (!needle[j]) return 1;
    }
    return 0;
}

static uint32_t fnv1a_32(const char *s) {
    uint32_t h = 2166136261u;
    while (s && *s) { h ^= (uint32_t)(uint8_t)(*s++); h *= 16777619u; }
    return h;
}

static uint32_t fnv1a_bytes(const uint8_t *p, uint32_t n) {
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

static uint64_t fmt_uint(char *dst, uint64_t pos, uint64_t cap, uint32_t v) {
    char tmp[16]; int n = 0;
    if (v == 0) tmp[n++] = '0';
    else while (v > 0 && n < 15) { tmp[n++] = (char)('0' + (v % 10u)); v /= 10u; }
    while (n > 0 && pos + 1 < cap) dst[pos++] = tmp[--n];
    dst[pos] = '\0';
    return pos;
}

static uint64_t fmt_int(char *dst, uint64_t pos, uint64_t cap, int32_t v) {
    if (v < 0) {
        if (pos + 1 < cap) dst[pos++] = '-';
        return fmt_uint(dst, pos, cap, (uint32_t)(-(int64_t)v));
    }
    return fmt_uint(dst, pos, cap, (uint32_t)v);
}

static uint64_t fmt_float2(char *dst, uint64_t pos, uint64_t cap, float v) {
    if (v < 0.0f) { if (pos + 1 < cap) dst[pos++] = '-'; v = -v; }
    int32_t scaled = (int32_t)(v * 100.0f + 0.5f);
    pos = fmt_uint(dst, pos, cap, (uint32_t)(scaled / 100));
    if (pos + 1 < cap) dst[pos++] = '.';
    int32_t fp = scaled % 100;
    if (pos + 1 < cap) dst[pos++] = (char)('0' + (fp / 10));
    if (pos + 1 < cap) dst[pos++] = (char)('0' + (fp % 10));
    dst[pos] = '\0';
    return pos;
}

#define LANG_COUNT 8
#define TR_MAX 256

static uint16_t g_tr_at[TR_MAX];   /* where each phrase starts in g_tr_blob */
static int g_tr_count;

/* The menu's own words in the chosen language. Anything not listed comes back unchanged.
 * Only call this on the menu's labels: module and setting names stay English. */
static const char *tr(const char *s) {
    int lang = g_cfg.language;
    if (lang <= 0 || lang >= LANG_COUNT || !s || !s[0]) return s;
    if (!g_tr_count) {
        uint32_t off = 0;
        int n = 0;
        while (off + 1u < sizeof(g_tr_blob) && n < TR_MAX) {
            g_tr_at[n++] = (uint16_t)off;
            for (int k = 0; k < LANG_COUNT; k++) off += (uint32_t)str_len(g_tr_blob + off) + 1u;
        }
        g_tr_count = n;
    }
    for (int i = 0; i < g_tr_count; i++) {
        const char *p = g_tr_blob + g_tr_at[i];
        int j = 0;
        while (p[j] && p[j] == s[j]) j++;
        if (p[j] || s[j]) continue;
        for (int k = 0; k < lang; k++) p += str_len(p) + 1u;
        return p;
    }
    return s;
}

static void make_std_str(MsvcStdString *out, const char *s) {
    uint64_t len = str_len(s);
    out->size = len;
    if (len < 16u) {
        for (uint64_t i = 0; i < len; i++) out->u.buf[i] = s[i];
        out->u.buf[len] = '\0';
        out->cap = 15u;
    } else {
        out->u.ptr = s;
        out->cap = len | 15u;
    }
}

static const char *std_str_cstr(const MsvcStdString *s) {
    if (!s) return "";
    return (s->cap >= 16u) ? (s->u.ptr ? s->u.ptr : "") : s->u.buf;
}

static void free_std_str(uint8_t *base, MsvcStdString *s) {
    if (!s || s->cap < 16u) return;
    uint8_t *ptr = (uint8_t *)s->u.ptr;
    if (!ptr) return;
    uint64_t bytes = s->cap + 1u;
    void *raw = ptr;
    if (bytes >= 0x1000u) {
        raw = *(void **)(ptr - 8);
        bytes = s->cap + 0x28u;
    }
    typedef void (*del_fn)(void *, uint64_t);
    ((del_fn)(base + RVA_OPERATOR_DELETE))(raw, bytes);
    s->u.ptr = (const char *)0;
    s->size = 0;
    s->cap = 15u;
}

static void vk_to_name(int vk, char *out, uint64_t cap) {
    if (vk <= 0 || vk >= 0xFF) { str_copy(out, cap, tr("None")); return; }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        out[0] = (char)vk; out[1] = '\0'; return;
    }
    if (vk >= 0x70 && vk <= 0x7B) {
        uint64_t p = str_copy(out, cap, "F");
        fmt_uint(out, p, cap, (uint32_t)(vk - 0x70 + 1)); return;
    }
    if (vk >= 0x60 && vk <= 0x69) {
        uint64_t p = str_copy(out, cap, "N");
        fmt_uint(out, p, cap, (uint32_t)(vk - 0x60)); return;
    }
    const char *n = (const char *)0;
    if      (vk == 0x05) n = "MB4";
    else if (vk == 0x06) n = "MB5";
    else if (vk == 0x08) n = "BS";
    else if (vk == 0x09) n = "TAB";
    else if (vk == 0x0D) n = "ENT";
    else if (vk == 0x10) n = "SHF";
    else if (vk == 0x11) n = "CTL";
    else if (vk == 0x12) n = "ALT";
    else if (vk == 0x13) n = "PAU";
    else if (vk == 0x14) n = "CAP";
    else if (vk == 0x1B) n = "ESC";
    else if (vk == 0x20) n = "SPC";
    else if (vk == 0x21) n = "PGU";
    else if (vk == 0x22) n = "PGD";
    else if (vk == 0x23) n = "END";
    else if (vk == 0x24) n = "HOM";
    else if (vk == 0x25) n = "LFT";
    else if (vk == 0x26) n = "UP";
    else if (vk == 0x27) n = "RGT";
    else if (vk == 0x28) n = "DN";
    else if (vk == 0x2D) n = "INS";
    else if (vk == 0x2E) n = "DEL";
    else if (vk == 0xA0) n = "LSH";
    else if (vk == 0xA1) n = "RSH";
    else if (vk == 0xA2) n = "LCT";
    else if (vk == 0xA3) n = "RCT";
    else if (vk == 0xA4) n = "LAL";
    else if (vk == 0xA5) n = "RAL";
    else if (vk == 0xBA) n = ";";
    else if (vk == 0xBB) n = "=";
    else if (vk == 0xBC) n = ",";
    else if (vk == 0xBD) n = "-";
    else if (vk == 0xBE) n = ".";
    else if (vk == 0xBF) n = "/";
    else if (vk == 0xC0) n = "`";
    else if (vk == 0xDB) n = "[";
    else if (vk == 0xDC) n = "\\";
    else if (vk == 0xDD) n = "]";
    else if (vk == 0xDE) n = "'";
    if (n) { str_copy(out, cap, n); return; }
    static const char hx[] = "0123456789ABCDEF";
    if (cap >= 4) { out[0] = 'K'; out[1] = hx[(vk >> 4) & 0xF]; out[2] = hx[vk & 0xF]; out[3] = '\0'; }
}

/* ============================================================================
 * Module & ClickGui Accessors
 * ============================================================================ */
static inline void *mod_get_clickgui(uint8_t *base) {
    void *cg = *(void **)(base + RVA_CLICKGUI_MOD1);
    if (!cg) cg = *(void **)(base + RVA_CLICKGUI_MOD2);
    if (!cg) cg = *(void **)(base + RVA_CLICKGUI_MOD3);
    return cg;
}

static inline uint8_t mod_is_enabled(void *mod) {
    if (!mod) return 0;
    typedef uint8_t (*fn_t)(void *);
    return ((fn_t)(*(void ***)mod)[0xC8 / 8])(mod);
}

static inline void mod_toggle(void *mod) {
    if (!mod) return;
    typedef void (*fn_t)(void *);
    ((fn_t)(*(void ***)mod)[0xC0 / 8])(mod);
}

static inline void mod_set_enabled(void *mod, uint8_t en) {
    if (!mod) return;
    typedef void (*fn_t)(void *, uint8_t);
    ((fn_t)(*(void ***)mod)[0xB8 / 8])(mod, en);
}

static inline int mod_get_keybind(void *mod) {
    if (!mod) return 0;
    typedef int (*fn_t)(void *);
    return ((fn_t)(*(void ***)mod)[0x20 / 8])(mod);
}

static inline void mod_set_keybind(void *mod, int vk) {
    if (!mod) return;
    typedef void (*fn_t)(void *, int);
    ((fn_t)(*(void ***)mod)[0x28 / 8])(mod, vk);
}

static inline void mod_get_name(uint8_t *base, void *mod, char *out, uint64_t cap) {
    if (!mod) { str_copy(out, cap, ""); return; }
    typedef MsvcStdString *(*fn_t)(void *, MsvcStdString *);
    MsvcStdString s; mem_zero(&s, sizeof(s));
    ((fn_t)(*(void ***)mod)[0x08 / 8])(mod, &s);
    str_copy(out, cap, std_str_cstr(&s));
    free_std_str(base, &s);
}

static inline const char *mod_get_tooltip(void *mod) {
    if (!mod) return "";
    typedef const MsvcStdString *(*fn_t)(void *);
    const MsvcStdString *s = ((fn_t)(*(void ***)mod)[0xF0 / 8])(mod);
    return s ? std_str_cstr(s) : "";
}

static inline uint8_t clickgui_is_open(uint8_t *base) {
    void *cg = mod_get_clickgui(base);
    return cg ? mod_is_enabled(cg) : 0;
}

static inline int64_t get_now_ms(uint8_t *base) {
    typedef int64_t (*fn_t)(void);
    return ((fn_t)(base + RVA_CLOCK_NOW_MS))();
}

static inline uint8_t setting_should_show(uint8_t *base, void *entry) {
    if (!entry) return 0;
    typedef uint8_t (*fn_t)(void *);
    return ((fn_t)(base + RVA_SETTING_SHOULD_SHOW))(entry);
}

static inline uint8_t enum_entry_should_show(uint8_t *base, void *enum_entry) {
    if (!enum_entry) return 0;
    typedef uint8_t (*fn_t)(void *);
    return ((fn_t)(base + RVA_ENUM_SHOULD_SHOW))(enum_entry);
}

/* ============================================================================
 * Win32 API Resolution & Config Persistence
 * ============================================================================ */
static void resolve_win32_apis(uint8_t *base) {
    if (g_ui.apis_resolved) return;
    g_ui.apis_resolved = 1;
    get_mod_w_fn gm = *(get_mod_w_fn *)(base + RVA_IAT_GETMODHANDLEW);
    get_proc_fn gp  = *(get_proc_fn *)(base + RVA_IAT_GETPROCADDR);
    if (!gm || !gp) return;

    static const uint16_t k32_name[] = { 'k','e','r','n','e','l','3','2','.','d','l','l', 0 };
    static const uint16_t u32_name[] = { 'u','s','e','r','3','2','.','d','l','l', 0 };
    void *k32 = gm(k32_name);
    if (k32) {
        g_ui.fn_getenv       = (get_env_a_fn)gp(k32, "GetEnvironmentVariableA");
        g_ui.fn_mkdir        = (create_dir_w_fn)gp(k32, "CreateDirectoryW");
        g_ui.fn_create_file  = (create_file_w_fn)gp(k32, "CreateFileW");
        g_ui.fn_read_file    = (read_file_fn)gp(k32, "ReadFile");
        g_ui.fn_write_file   = (write_file_fn)gp(k32, "WriteFile");
        g_ui.fn_close_handle = (close_handle_fn)gp(k32, "CloseHandle");
    }
    void *u32 = gm(u32_name);
    if (u32) {
        g_ui.fn_get_key_state = (get_key_state_fn)gp(u32, "GetKeyState");
    }
}

static void cfg_copy_rgb(uint8_t *dst, const uint8_t *src) {
    dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2];
}

/* The Yorune look prints dark ink on paper, the others print light text on a dark base,
 * so changing between them always brings a base colour that stays readable. */
static void cfg_set_look(uint8_t look) {
    if (look == LOOK_YORUNE) {
        cfg_copy_rgb(g_cfg.base_rgb, g_presets[PRESET_YORUNE].base);
    } else if (g_cfg.panel_look == LOOK_YORUNE) {
        cfg_copy_rgb(g_cfg.base_rgb, g_presets[g_cfg.preset_id < PRESET_YORUNE ? g_cfg.preset_id : 3].base);
    }
    g_cfg.panel_look = look;
}

static void cfg_apply_preset(uint8_t id) {
    if (id >= PRESET_COUNT) id = PRESET_YORUNE;
    g_cfg.preset_id = id;
    cfg_copy_rgb(g_cfg.accent_rgb, g_presets[id].acc);
    if (id == PRESET_YORUNE) cfg_set_look(LOOK_YORUNE);
    else if (g_cfg.panel_look != LOOK_YORUNE) cfg_copy_rgb(g_cfg.base_rgb, g_presets[id].base);
}

static void cfg_reset_layout(void) {
    g_cfg.sidebar_side    = SIDE_LEFT;
    g_cfg.columns         = 2;
    g_cfg.density         = DENSITY_COZY;
    g_cfg.settings_view   = SETTINGS_INSPECTOR;
    g_cfg.corner_style    = CORNER_ROUNDED;
    g_cfg.toggle_style    = TOGGLE_PILL;
    g_cfg.sidebar_width   = 108.0f;
    g_cfg.text_scale      = 0.90f;
    g_cfg.win_x           = -1.0f;
    g_cfg.win_y           = -1.0f;
    g_cfg.win_w           = 0.0f;
    g_cfg.win_h           = 0.0f;
}

static void cfg_reset_theme(void) {
    g_cfg.font_choice     = FONT_CHOICE_SMOOTH;
    cfg_apply_preset(PRESET_YORUNE);
    g_cfg.hide_mascot     = 0;
    g_cfg.plain_title     = 0;
    g_cfg.accent_mode     = ACCENT_SOLID;
    g_cfg.panel_opacity   = 1.0f;
    g_cfg.backdrop_dim    = 0.42f;
    g_cfg.border_style    = BORDER_OUTLINE;
    g_cfg.show_tooltips   = 1;
    g_cfg.show_keybinds   = 1;
    g_cfg.show_tab_counts = 1;
    g_cfg.show_search_bar = 1;
    g_cfg.search_all_tabs = 1;
    g_cfg.animations      = 1;
}

static void cfg_init_defaults(void) {
    mem_zero(&g_cfg, sizeof(g_cfg));
    g_cfg.magic    = CFG_MAGIC;
    g_cfg.version  = CFG_VERSION;
    g_cfg.ui_style = UI_STYLE_SIDEBAR;
    cfg_reset_theme();
    cfg_reset_layout();
}

static int build_data_path_w(const char *name, uint16_t *out_dir, uint16_t *out_file, uint32_t cap) {
    if (!g_ui.fn_getenv) return 0;
    char dir_a[260];
    uint32_t n = g_ui.fn_getenv("LOCALAPPDATA", dir_a, 220);
    if (n == 0 || n >= 220) {
        n = g_ui.fn_getenv("APPDATA", dir_a, 220);
        if (n == 0 || n >= 220) return 0;
    }
    uint64_t p = str_append(dir_a, n, sizeof(dir_a), "\\Yorune");
    if (p + 24 >= cap) return 0;
    for (uint64_t i = 0; i <= p; i++) out_dir[i] = (uint16_t)(uint8_t)dir_a[i];

    char file_a[280];
    uint64_t pf = str_copy(file_a, sizeof(file_a), dir_a);
    pf = str_append(file_a, pf, sizeof(file_a), name);
    if (pf + 1 >= cap) return 0;
    for (uint64_t i = 0; i <= pf; i++) out_file[i] = (uint16_t)(uint8_t)file_a[i];
    return 1;
}

static int build_cfg_path_w(uint16_t *out_dir, uint16_t *out_file, uint32_t cap) {
    return build_data_path_w("\\sidebar_ui.bin", out_dir, out_file, cap);
}

static uint32_t cfg_checksum(const UiConfig *c) {
    return fnv1a_bytes((const uint8_t *)c, (uint32_t)((const uint8_t *)&c->checksum - (const uint8_t *)c));
}

static void cfg_save(uint8_t *base) {
    resolve_win32_apis(base);
    if (!g_ui.fn_create_file || !g_ui.fn_write_file || !g_ui.fn_close_handle) return;
    uint16_t dir_w[300], file_w[300];
    if (!build_cfg_path_w(dir_w, file_w, 300)) return;
    if (g_ui.fn_mkdir) g_ui.fn_mkdir(dir_w, (void *)0);
    g_cfg.magic = CFG_MAGIC;
    g_cfg.version = CFG_VERSION;
    g_cfg.checksum = cfg_checksum(&g_cfg);
    void *h = g_ui.fn_create_file(file_w, 0x40000000u, 0, (void *)0, 2u, 0x80u, (void *)0);
    if (!h || h == (void *)(intptr_t)-1) return;
    uint32_t written = 0;
    g_ui.fn_write_file(h, &g_cfg, sizeof(g_cfg), &written, (void *)0);
    g_ui.fn_close_handle(h);
    g_ui.need_save = 0;
    g_ui.last_save_ms = get_now_ms(base);
}

static void cfg_sanitize(uint8_t *base) {
    g_cfg.ui_style      = (g_cfg.ui_style <= 1) ? g_cfg.ui_style : UI_STYLE_SIDEBAR;
    g_cfg.panel_look    = (g_cfg.panel_look <= 2) ? g_cfg.panel_look : LOOK_YORUNE;
    for (int i = 0; i < 3; i++) {
        if (g_cfg.panel_look == LOOK_YORUNE && g_cfg.base_rgb[i] < 180) g_cfg.base_rgb[i] = g_presets[PRESET_YORUNE].base[i];
        if (g_cfg.panel_look != LOOK_YORUNE && g_cfg.base_rgb[i] > 90) g_cfg.base_rgb[i] = 90;
    }
    g_cfg.font_choice   = (g_cfg.font_choice <= 2) ? g_cfg.font_choice : FONT_CHOICE_SMOOTH;
    g_cfg.sidebar_side  = (g_cfg.sidebar_side <= 1) ? g_cfg.sidebar_side : SIDE_LEFT;
    g_cfg.columns       = (uint8_t)i_clamp((int)g_cfg.columns, 1, 3);
    g_cfg.density       = (g_cfg.density <= 1) ? g_cfg.density : DENSITY_COZY;
    g_cfg.settings_view = (g_cfg.settings_view <= 1) ? g_cfg.settings_view : SETTINGS_INSPECTOR;
    g_cfg.corner_style  = (g_cfg.corner_style <= 2) ? g_cfg.corner_style : CORNER_ROUNDED;
    g_cfg.toggle_style  = (g_cfg.toggle_style <= 2) ? g_cfg.toggle_style : TOGGLE_PILL;
    g_cfg.border_style  = (g_cfg.border_style <= 2) ? g_cfg.border_style : BORDER_OUTLINE;
    g_cfg.accent_mode   = (g_cfg.accent_mode <= 2) ? g_cfg.accent_mode : ACCENT_SOLID;
    if (g_cfg.language >= LANG_COUNT) g_cfg.language = 0;
    g_cfg.panel_opacity = f_clamp(g_cfg.panel_opacity, 0.50f, 1.0f);
    g_cfg.backdrop_dim  = f_clamp(g_cfg.backdrop_dim, 0.0f, 0.75f);
    g_cfg.sidebar_width = f_clamp(g_cfg.sidebar_width, 88.0f, 144.0f);
    g_cfg.text_scale    = f_clamp(g_cfg.text_scale, 0.78f, 1.15f);
    if (g_cfg.fav_count > MAX_FAVS) g_cfg.fav_count = MAX_FAVS;
    uint8_t *cg = (uint8_t *)mod_get_clickgui(base);
    if (cg) cg[0x61] = g_cfg.show_tooltips ? 1u : 0u;
}

static int64_t g_cfg_poll_ms;

static void cfg_load(uint8_t *base) {
    cfg_init_defaults();
    resolve_win32_apis(base);
    g_ui.cfg_loaded = 1;
    if (!g_ui.fn_create_file || !g_ui.fn_read_file || !g_ui.fn_close_handle) return;
    uint16_t dir_w[300], file_w[300];
    if (!build_cfg_path_w(dir_w, file_w, 300)) return;
    void *h = g_ui.fn_create_file(file_w, 0x80000000u, 3u, (void *)0, 3u, 0x80u, (void *)0);
    if (!h || h == (void *)(intptr_t)-1) return;
    UiConfig tmp;
    mem_zero(&tmp, sizeof(tmp));
    uint32_t got = 0;
    int32_t ok = g_ui.fn_read_file(h, &tmp, sizeof(tmp), &got, (void *)0);
    g_ui.fn_close_handle(h);
    if (ok && got == sizeof(tmp) && tmp.magic == CFG_MAGIC &&
        (tmp.version == CFG_VERSION || tmp.version == 2u) && tmp.checksum == cfg_checksum(&tmp)) {
        g_cfg = tmp;
        if (tmp.version == 2u) {
            /* First run after the redesign: take the new look, keep favourites and habits. */
            uint8_t keep[6] = { tmp.show_tooltips, tmp.show_keybinds, tmp.show_tab_counts,
                                tmp.show_search_bar, tmp.search_all_tabs, tmp.animations };
            cfg_reset_theme();
            cfg_reset_layout();
            g_cfg.ui_style        = UI_STYLE_SIDEBAR;
            g_cfg.show_tooltips   = keep[0]; g_cfg.show_keybinds   = keep[1];
            g_cfg.show_tab_counts = keep[2]; g_cfg.show_search_bar = keep[3];
            g_cfg.search_all_tabs = keep[4]; g_cfg.animations      = keep[5];
            g_cfg.plain_title = 0;
            g_ui.need_save = 1;
        }
        cfg_sanitize(base);
    }
    g_cfg_poll_ms = get_now_ms(base);
}

/* Periodically re-reads sidebar_ui.bin so edits saved from the launcher apply live without restarting. */
static void cfg_poll_reload(uint8_t *base, int64_t now) {
    if (!g_ui.cfg_loaded) { cfg_load(base); return; }
    if (g_ui.need_save) return;
    if (now - g_cfg_poll_ms < 700) return;
    if (g_ui.last_save_ms != 0 && now - g_ui.last_save_ms < 900) return;
    g_cfg_poll_ms = now;
    resolve_win32_apis(base);
    if (!g_ui.fn_create_file || !g_ui.fn_read_file || !g_ui.fn_close_handle) return;
    uint16_t dir_w[300], file_w[300];
    if (!build_cfg_path_w(dir_w, file_w, 300)) return;
    void *h = g_ui.fn_create_file(file_w, 0x80000000u, 3u, (void *)0, 3u, 0x80u, (void *)0);
    if (!h || h == (void *)(intptr_t)-1) return;
    UiConfig tmp;
    mem_zero(&tmp, sizeof(tmp));
    uint32_t got = 0;
    int32_t ok = g_ui.fn_read_file(h, &tmp, sizeof(tmp), &got, (void *)0);
    g_ui.fn_close_handle(h);
    if (ok && got == sizeof(tmp) && tmp.magic == CFG_MAGIC &&
        tmp.version == CFG_VERSION && tmp.checksum == cfg_checksum(&tmp) &&
        tmp.checksum != g_cfg.checksum) {
        g_cfg = tmp;
        cfg_sanitize(base);
    }
}

static void cfg_mark_dirty(void) { g_ui.need_save = 1; }
static void toast_set(const char *msg) {
    str_copy(g_ui.save_toast, sizeof(g_ui.save_toast), msg);
    g_ui.save_toast_t = 1.8f;
}

/* ============================================================================
 * Favorites & Expanded State
 * ============================================================================ */
static uint8_t fav_has(uint32_t h) {
    for (uint32_t i = 0; i < g_cfg.fav_count; i++) if (g_cfg.favs[i] == h) return 1;
    return 0;
}

static void fav_toggle(uint32_t h) {
    for (uint32_t i = 0; i < g_cfg.fav_count; i++) {
        if (g_cfg.favs[i] == h) {
            g_cfg.favs[i] = g_cfg.favs[g_cfg.fav_count - 1];
            g_cfg.fav_count--;
            cfg_mark_dirty();
            return;
        }
    }
    if (g_cfg.fav_count < MAX_FAVS) { g_cfg.favs[g_cfg.fav_count++] = h; cfg_mark_dirty(); }
}

static uint8_t exp_has(uint32_t h) {
    for (uint32_t i = 0; i < g_ui.expanded_count; i++) if (g_ui.expanded_hashes[i] == h) return 1;
    return 0;
}

static void exp_toggle(uint32_t h) {
    for (uint32_t i = 0; i < g_ui.expanded_count; i++) {
        if (g_ui.expanded_hashes[i] == h) {
            g_ui.expanded_hashes[i] = g_ui.expanded_hashes[g_ui.expanded_count - 1];
            g_ui.expanded_count--;
            return;
        }
    }
    if (g_ui.expanded_count < MAX_EXPANDED) g_ui.expanded_hashes[g_ui.expanded_count++] = h;
}

/* ============================================================================
 * Tessellator Primitives — ALL triangles strictly match MC's visible winding
 * (in +Y-down screen space: cross(v1-v0, v2-v0) < 0, identical to dr_rect!)
 * ============================================================================ */
static inline void dr_end(void);
static inline void dr_begin(void) {
    if (g_ui.tess_open && g_tess_verts < 18000) return;
    if (g_ui.tess_open) dr_end();       /* keep every mesh well under 16-bit index range */
    g_tess_verts = 0;
    typedef void *(*get_fn)(void);
    typedef void (*set_col_fn)(float, float, float, float);
    typedef void (*begin_fn)(void *, uint8_t, int, uint8_t);
    ((set_col_fn)(g_ui.base + RVA_DRAW_SET_COLOR))(1.0f, 1.0f, 1.0f, 1.0f);
    void *tess = ((get_fn)(g_ui.base + RVA_GET_TESSELLATOR))();
    g_tess_ptr = tess;
    if (tess) {
        ((begin_fn)(g_ui.base + RVA_TESS_BEGIN))(tess, PRIM_TRIANGLES, 0, 0);
        g_ui.tess_open = 1;
    }
}

static inline void dr_end(void) {
    if (!g_ui.tess_open) return;
    typedef void *(*get_fn)(void);
    typedef void (*mesh_fn)(void *, void *, void *);
    void *mat = ((get_fn)(g_ui.base + RVA_GET_UI_MATERIAL))();
    void *sc  = ((get_fn)(g_ui.base + RVA_GET_SCREEN_CTX))();
    if (sc && g_tess_ptr && mat) {
        ((mesh_fn)(g_ui.base + RVA_RENDER_MESH))(sc, g_tess_ptr, mat);
    }
    g_ui.tess_open = 0;
}

static inline void dr_flush_text(void) {
    typedef void (*fn_t)(void);
    ((fn_t)(g_ui.base + RVA_DRAW_FLUSH))();
}

static inline void dr_layer_break(void) {
    dr_end();
    dr_flush_text();
}

static inline void dr_color(color4 c) {
    if (!g_tess_ptr) return;
    typedef void (*fn_t)(void *, float, float, float, float);
    ((fn_t)(g_ui.base + RVA_TESS_COLOR))(g_tess_ptr, c.r, c.g, c.b, c.a);
}

static inline void dr_vtx(float x, float y) {
    if (!g_tess_ptr) return;
    g_tess_verts++;
    typedef void (*fn_t)(void *, float, float, float);
    ((fn_t)(g_ui.base + RVA_TESS_VERTEX))(g_tess_ptr, x, y, 0.0f);
}

static inline void dr_tri(float x0, float y0, float x1, float y1, float x2, float y2, color4 c) {
    if (c.a <= 0.002f) return;
    dr_begin();
    dr_color(c);
    dr_vtx(x0, y0);
    dr_vtx(x1, y1);
    dr_vtx(x2, y2);
}

static inline void dr_tri_vc(float x0, float y0, color4 c0,
                             float x1, float y1, color4 c1,
                             float x2, float y2, color4 c2) {
    dr_begin();
    dr_color(c0); dr_vtx(x0, y0);
    dr_color(c1); dr_vtx(x1, y1);
    dr_color(c2); dr_vtx(x2, y2);
}

static inline void dr_rect(float x0, float y0, float x1, float y1, color4 c) {
    if (x1 <= x0 || y1 <= y0 || c.a <= 0.002f) return;
    dr_begin();
    dr_color(c);
    dr_vtx(x0, y1); dr_vtx(x1, y1); dr_vtx(x1, y0);
    dr_vtx(x1, y0); dr_vtx(x0, y0); dr_vtx(x0, y1);
}

static inline void dr_rect_clip(float x0, float y0, float x1, float y1, float cy0, float cy1, color4 c) {
    if (y0 < cy0) y0 = cy0;
    if (y1 > cy1) y1 = cy1;
    dr_rect(x0, y0, x1, y1, c);
}

static inline void dr_rect_grad_h(float x0, float y0, float x1, float y1, color4 cl, color4 cr) {
    if (x1 <= x0 || y1 <= y0) return;
    dr_tri_vc(x0, y1, cl, x1, y1, cr, x1, y0, cr);
    dr_tri_vc(x1, y0, cr, x0, y0, cl, x0, y1, cl);
}

static void dr_line(float x0, float y0, float x1, float y1, float thick, color4 c) {
    if (c.a <= 0.002f) return;
    float dx = x1 - x0, dy = y1 - y0;
    float len2 = dx * dx + dy * dy;
    if (len2 < 0.0001f) return;
    float g = (len2 > 1.0f) ? (len2 * 0.5f) : 1.0f;
    for (int i = 0; i < 6; i++) g = 0.5f * (g + len2 / g);
    float nx = (-dy / g) * (thick * 0.5f);
    float ny = ( dx / g) * (thick * 0.5f);
    dr_begin();
    dr_color(c);
    dr_vtx(x0 + nx, y0 + ny); dr_vtx(x1 + nx, y1 + ny); dr_vtx(x1 - nx, y1 - ny);
    dr_vtx(x1 - nx, y1 - ny); dr_vtx(x0 - nx, y0 - ny); dr_vtx(x0 + nx, y0 + ny);
}

/* Fixed winding: (cx,cy) -> (nx,ny) -> (px,py) gives cross = -sin(da) < 0 (visible!) */
static void dr_corner_fan(float cx, float cy, float r, float start_ang, color4 c, int segs) {
    const float HALF_PI = 1.57079633f;
    if (g_ui.is_ink) {
        /* Finer curve with a one-pixel fade, so thick ink outlines look printed, not stepped. */
        color4 clear = c; clear.a = 0.0f;
        float ro = r + g_ui.px * 0.5f, ux = f_cos(start_ang), uy = f_sin(start_ang);
        segs = (r > 40.0f) ? 26 : ((r > 4.0f) ? 8 : 5);
        r = f_max(0.0f, r - g_ui.px * 0.5f);
        for (int i = 1; i <= segs; i++) {
            float a = start_ang + (HALF_PI * (float)i) / (float)segs;
            float vx = f_cos(a), vy = f_sin(a);
            dr_tri(cx, cy, cx + vx * r, cy + vy * r, cx + ux * r, cy + uy * r, c);
            dr_tri_vc(cx + ux * r, cy + uy * r, c, cx + vx * r, cy + vy * r, c, cx + vx * ro, cy + vy * ro, clear);
            dr_tri_vc(cx + ux * r, cy + uy * r, c, cx + vx * ro, cy + vy * ro, clear, cx + ux * ro, cy + uy * ro, clear);
            ux = vx; uy = vy;
        }
        return;
    }
    float px = cx + f_cos(start_ang) * r;
    float py = cy + f_sin(start_ang) * r;
    for (int i = 1; i <= segs; i++) {
        float a = start_ang + (HALF_PI * (float)i) / (float)segs;
        float nx = cx + f_cos(a) * r;
        float ny = cy + f_sin(a) * r;
        dr_tri(cx, cy, nx, ny, px, py, c);
        px = nx;
        py = ny;
    }
}

static void dr_round_rect(float x0, float y0, float x1, float y1, float r, color4 c) {
    if (x1 <= x0 || y1 <= y0 || c.a <= 0.002f) return;
    float max_r = f_min((x1 - x0) * 0.5f, (y1 - y0) * 0.5f);
    r = f_clamp(r, 0.0f, max_r);
    if (r < 0.75f) { dr_rect(x0, y0, x1, y1, c); return; }
    int segs = (r >= 6.0f) ? 6 : 4;
    dr_rect(x0 + r, y0, x1 - r, y1, c);
    dr_rect(x0, y0 + r, x0 + r, y1 - r, c);
    dr_rect(x1 - r, y0 + r, x1, y1 - r, c);
    dr_corner_fan(x1 - r, y0 + r, r, -1.57079633f, c, segs);
    dr_corner_fan(x1 - r, y1 - r, r,  0.0f,        c, segs);
    dr_corner_fan(x0 + r, y1 - r, r,  1.57079633f, c, segs);
    dr_corner_fan(x0 + r, y0 + r, r,  3.14159265f, c, segs);
}

static void dr_round_rect_side(float x0, float y0, float x1, float y1, float r, uint8_t round_left, color4 c) {
    if (x1 <= x0 || y1 <= y0 || c.a <= 0.002f) return;
    float max_r = f_min((x1 - x0) * 0.5f, (y1 - y0) * 0.5f);
    r = f_clamp(r, 0.0f, max_r);
    if (r < 0.75f) { dr_rect(x0, y0, x1, y1, c); return; }
    int segs = (r >= 6.0f) ? 6 : 4;
    if (round_left) {
        dr_rect(x0 + r, y0, x1, y1, c);
        dr_rect(x0, y0 + r, x0 + r, y1 - r, c);
        dr_corner_fan(x0 + r, y1 - r, r, 1.57079633f, c, segs);
        dr_corner_fan(x0 + r, y0 + r, r, 3.14159265f, c, segs);
    } else {
        dr_rect(x0, y0, x1 - r, y1, c);
        dr_rect(x1 - r, y0 + r, x1, y1 - r, c);
        dr_corner_fan(x1 - r, y0 + r, r, -1.57079633f, c, segs);
        dr_corner_fan(x1 - r, y1 - r, r,  0.0f,        c, segs);
    }
}

/* Fixed winding: cross = -ro*dr*sin(da) < 0 and -ri*dr*sin(da) < 0 (visible!) */
static void dr_corner_arc_border(float cx, float cy, float r, float w, float start_ang, color4 c, int segs) {
    const float HALF_PI = 1.57079633f;
    float ri = f_max(0.0f, r - w * 0.5f);
    float ro = r + w * 0.5f;
    float c0 = f_cos(start_ang), s0 = f_sin(start_ang);
    for (int i = 1; i <= segs; i++) {
        float a = start_ang + (HALF_PI * (float)i) / (float)segs;
        float c1 = f_cos(a), s1 = f_sin(a);
        dr_begin();
        dr_color(c);
        dr_vtx(cx + c0 * ri, cy + s0 * ri);
        dr_vtx(cx + c1 * ro, cy + s1 * ro);
        dr_vtx(cx + c0 * ro, cy + s0 * ro);
        dr_vtx(cx + c1 * ro, cy + s1 * ro);
        dr_vtx(cx + c0 * ri, cy + s0 * ri);
        dr_vtx(cx + c1 * ri, cy + s1 * ri);
        c0 = c1;
        s0 = s1;
    }
}

static void dr_rect_outline(float x0, float y0, float x1, float y1, float w, color4 c) {
    if (x1 <= x0 || y1 <= y0 || c.a <= 0.002f) return;
    dr_rect(x0, y0, x1, y0 + w, c);
    dr_rect(x0, y1 - w, x1, y1, c);
    dr_rect(x0, y0 + w, x0 + w, y1 - w, c);
    dr_rect(x1 - w, y0 + w, x1, y1 - w, c);
}

static void dr_round_border(float x0, float y0, float x1, float y1, float r, float w, color4 c) {
    if (x1 <= x0 || y1 <= y0 || c.a <= 0.002f) return;
    float max_r = f_min((x1 - x0) * 0.5f, (y1 - y0) * 0.5f);
    r = f_clamp(r, 0.0f, max_r);
    if (r < 0.75f) {
        dr_rect_outline(x0, y0, x1, y1, w, c);
        return;
    }
    float hw = w * 0.5f;
    int segs = (r >= 6.0f) ? 6 : 4;
    dr_rect(x0 + r, y0 - hw, x1 - r, y0 + hw, c);
    dr_rect(x0 + r, y1 - hw, x1 - r, y1 + hw, c);
    dr_rect(x0 - hw, y0 + r, x0 + hw, y1 - r, c);
    dr_rect(x1 - hw, y0 + r, x1 + hw, y1 - r, c);
    dr_corner_arc_border(x1 - r, y0 + r, r, w, -1.57079633f, c, segs);
    dr_corner_arc_border(x1 - r, y1 - r, r, w,  0.0f,        c, segs);
    dr_corner_arc_border(x0 + r, y1 - r, r, w,  1.57079633f, c, segs);
    dr_corner_arc_border(x0 + r, y0 + r, r, w,  3.14159265f, c, segs);
}

/* Fixed winding: (cx,cy) -> (nx,ny) -> (px,py) gives cross = -sin(da) < 0 (visible!) */
static void dr_circle(float cx, float cy, float r, color4 c, int segs) {
    if (r <= 0.1f || c.a <= 0.002f) return;
    if (g_ui.is_ink) {
        for (int q = 0; q < 4; q++) dr_corner_fan(cx, cy, r, 1.57079633f * (float)q, c, segs);
        return;
    }
    const float TWO_PI = 6.2831853f;
    float px = cx + r, py = cy;
    for (int i = 1; i <= segs; i++) {
        float a = (TWO_PI * (float)i) / (float)segs;
        float nx = cx + f_cos(a) * r;
        float ny = cy + f_sin(a) * r;
        dr_tri(cx, cy, nx, ny, px, py, c);
        px = nx;
        py = ny;
    }
}

/* Ink-outlined box: the outline is a full ink shape with the fill sitting inside it. */
static void dr_ink_box(float x0, float y0, float x1, float y1, float r, float w, color4 fill, color4 line, float alpha) {
    dr_round_rect(x0, y0, x1, y1, r, c_alpha(line, alpha));
    dr_round_rect(x0 + w, y0 + w, x1 - w, y1 - w, f_max(0.0f, r - w), c_alpha(fill, alpha));
}

/* Unit normal pointing out of the filled side of the edge a -> b. */
static void art_normal(const uint16_t *a, const uint16_t *b, float *nx, float *ny) {
    float dx = (float)b[0] - (float)a[0], dy = (float)b[1] - (float)a[1];
    float l = f_sqrt(dx * dx + dy * dy);
    if (l < 0.001f) { *nx = 0.0f; *ny = 0.0f; return; }
    *nx = dy / l;
    *ny = -dx / l;
}

/* Draws one picture from clickgui_art_26_71.h. Each edge gets a one-pixel fade so the
 * lines stay smooth (the game's menu material has no anti-aliasing of its own). */
static void dr_art(const uint16_t *xy, const uint16_t *tri, const uint16_t *ring, const uint16_t *shape,
                   int shapes, float x, float y, float k, float alpha) {
    for (int s = 0; s < shapes; s++) {
        const uint16_t *sh = shape + s * 5;
        color4 c = (sh[0] == 0) ? c_ink(alpha) : (sh[0] == 1 ? c_alpha(g_ui.c_accent, alpha) : (sh[0] == 2 ? c_paper(alpha) : c_rgba(1.0f, 0.384f, 0.267f, alpha)));
        color4 clear = c; clear.a = 0.0f;
        const uint16_t *t = tri + sh[1] * 3;
        for (int i = 0; i < sh[2]; i++, t += 3) {
            const uint16_t *a = xy + t[0] * 2, *b = xy + t[1] * 2, *d = xy + t[2] * 2;
            dr_tri(x + a[0] * k, y + a[1] * k, x + b[0] * k, y + b[1] * k, x + d[0] * k, y + d[1] * k, c);
        }
        for (int r = 0; r < sh[4]; r++) {
            const uint16_t *rg = ring + (sh[3] + r) * 2;
            const uint16_t *v = xy + rg[0] * 2;
            int n = rg[1];
            float px0 = 0.0f, py0 = 0.0f, qx0 = 0.0f, qy0 = 0.0f;
            for (int i = 0; i <= n; i++) {
                const uint16_t *a = v + ((i + n - 1) % n) * 2, *b = v + (i % n) * 2, *d = v + ((i + 1) % n) * 2;
                float ax, ay, bx, by;
                art_normal(a, b, &ax, &ay);
                art_normal(b, d, &bx, &by);
                float mx = ax + bx, my = ay + by;
                float l = f_sqrt(mx * mx + my * my);
                if (l < 0.35f) { mx = bx; my = by; l = 1.0f; }
                float px = x + b[0] * k, py = y + b[1] * k;
                float qx = px + mx / l * g_ui.px, qy = py + my / l * g_ui.px;
                if (i > 0) {
                    dr_tri_vc(px0, py0, c, px, py, c, qx, qy, clear);
                    dr_tri_vc(px0, py0, c, qx, qy, clear, qx0, qy0, clear);
                }
                px0 = px; py0 = py; qx0 = qx; qy0 = qy;
            }
        }
    }
}
#define DR_ART(name, SHAPES, x, y, k, a) \
    dr_art(art_##name##_xy, art_##name##_tri, art_##name##_ring, art_##name##_shape, SHAPES, x, y, k, a)

/* Authentic Minecraft beveled raised panel (outer dark line, bright top/left lip, dark bottom/right lip) */
static void dr_mc_bevel_box(float x0, float y0, float x1, float y1,
                            color4 fill, color4 hi, color4 lo, color4 outline, float alpha) {
    if (x1 <= x0 || y1 <= y0) return;
    dr_rect(x0, y0, x1, y1, c_alpha(fill, alpha));
    float b = 1.0f;
    if (outline.a > 0.002f) {
        dr_rect_outline(x0, y0, x1, y1, b, c_alpha(outline, alpha));
        x0 += b; y0 += b; x1 -= b; y1 -= b;
    }
    if (x1 <= x0 + 2.0f || y1 <= y0 + 2.0f) return;
    /* Top & left highlight */
    dr_rect(x0, y0, x1 - b, y0 + b, c_alpha(hi, alpha));
    dr_rect(x0, y0 + b, x0 + b, y1 - b, c_alpha(hi, alpha));
    /* Bottom & right shadow */
    dr_rect(x0, y1 - b, x1, y1, c_alpha(lo, alpha));
    dr_rect(x1 - b, y0, x1, y1 - b, c_alpha(lo, alpha));
}

/* Authentic Minecraft sunken slot (dark top/left inner shadow, faint bottom/right lip) */
static void dr_mc_slot(float x0, float y0, float x1, float y1, color4 fill, float alpha) {
    dr_mc_bevel_box(x0, y0, x1, y1,
                    fill,
                    c_rgba(0.0f, 0.0f, 0.0f, 0.45f),
                    c_rgba(1.0f, 1.0f, 1.0f, 0.11f),
                    c_rgba(0.0f, 0.0f, 0.0f, 0.55f),
                    alpha);
}

static void dr_panel(float x0, float y0, float x1, float y1, float r, color4 fill,
                     uint8_t active, uint8_t hovered, float alpha) {
    if (g_ui.is_ink) {
        dr_ink_box(x0, y0, x1, y1, r, 0.9f, fill, c_ink((active || hovered) ? 1.0f : 0.88f), alpha);
        return;
    }
    if (g_ui.is_mc) {
        color4 hi = active ? c_rgba(1.0f, 1.0f, 1.0f, 0.34f)
                           : (hovered ? c_rgba(1.0f, 1.0f, 1.0f, 0.22f) : c_rgba(1.0f, 1.0f, 1.0f, 0.13f));
        color4 lo = active ? c_rgba(0.0f, 0.0f, 0.0f, 0.40f) : c_rgba(0.0f, 0.0f, 0.0f, 0.46f);
        color4 ol = (active && g_cfg.toggle_style == TOGGLE_BORDER)
            ? g_ui.c_accent
            : (active ? c_lerp(c_rgba(0.0f, 0.0f, 0.0f, 0.90f), g_ui.c_accent, 0.45f)
                      : (hovered ? c_rgba(0.85f, 0.85f, 0.88f, 0.72f) : c_rgba(0.0f, 0.0f, 0.0f, 0.78f)));
        dr_mc_bevel_box(x0, y0, x1, y1, fill, hi, lo, ol, alpha);
    } else {
        dr_round_rect(x0, y0, x1, y1, r, c_alpha(fill, alpha));
        color4 bc = active
            ? c_alpha(g_ui.c_accent, (g_cfg.toggle_style == TOGGLE_BORDER ? 0.95f : 0.45f) * alpha)
            : c_rgba(1.0f, 1.0f, 1.0f, (hovered ? 0.16f : 0.06f) * alpha);
        dr_round_border(x0, y0, x1, y1, r, active && g_cfg.toggle_style == TOGGLE_BORDER ? 1.0f : 0.6f, bc);
    }
}

static void dr_shadow(float x0, float y0, float x1, float y1, float r, float alpha) {
    if (alpha <= 0.002f) return;
    if (g_ui.is_ink) {
        dr_round_rect(x0 + 2.0f, y0 + 4.0f, x1 + 2.0f, y1 + 4.0f, r, c_ink(alpha));
        return;
    }
    if (g_ui.is_mc) {
        /* Crisp Minecraft drop shadow offset */
        dr_rect(x0 + 3.0f, y0 + 3.0f, x1 + 3.0f, y1 + 3.0f, c_rgba(0.0f, 0.0f, 0.0f, 0.42f * alpha));
        return;
    }
    for (int i = 4; i >= 1; i--) {
        float spread = (float)i * 2.5f;
        float a = alpha * (0.26f / (float)i);
        dr_round_rect(x0 - spread, y0 - spread + 1.5f, x1 + spread, y1 + spread + 2.0f, r + spread, c_rgba(0.0f, 0.0f, 0.0f, a));
    }
}

/* ============================================================================
 * Typography Helpers (font-normalized for Minecraft DefaultFont / Smooth / UI)
 * ============================================================================ */
static float dr_text_w_f(const char *s, float sz, int fid) {
    if (!s || !s[0]) return 0.0f;
    MsvcStdString ms; make_std_str(&ms, s);
    typedef float (*fn_t)(const MsvcStdString *, float, int);
    return ((fn_t)(g_ui.base + RVA_DRAW_GET_WIDTH))(&ms, sz, fid);
}

static float dr_font_h_f(float sz, int fid) {
    typedef float (*fn_t)(float, int);
    return ((fn_t)(g_ui.base + RVA_DRAW_GET_HEIGHT))(sz, fid);
}

static void dr_text_f(float x, float y, const char *s, color4 c, float sz, int fid, uint8_t shadow) {
    if (!s || !s[0] || c.a <= 0.005f) return;
    MsvcStdString ms; make_std_str(&ms, s);
    float pos[2] = { x, y };
    float col[4] = { c.r, c.g, c.b, c.a };
    typedef void (*fn_t)(const float *, const MsvcStdString *, const float *, float, float, int, uint8_t);
    ((fn_t)(g_ui.base + RVA_DRAW_TEXT))(pos, &ms, col, sz, c.a, fid, shadow);
}

static inline float dr_text_w(const char *s, float sz) { return dr_text_w_f(s, sz * g_ui.font_k, g_ui.font_id); }
static inline float dr_font_h(float sz) { return dr_font_h_f(sz * g_ui.font_k, g_ui.font_id); }
static inline void dr_text(float x, float y, const char *s, color4 c, float sz, uint8_t force_shadow) {
    dr_text_f(x, y, s, c, sz * g_ui.font_k, g_ui.font_id, g_ui.is_ink ? 0u : (force_shadow ? 1u : g_ui.text_shadow));
}

/* translated words are often longer than the English they replace, so shrink before cutting */
static float fit_sz(const char *s, float max_w, float sz) {
    if (!g_cfg.language) return sz;
    float w = dr_text_w(s, sz);
    if (w <= max_w || w <= 0.0f) return sz;
    return sz * f_max(0.66f, max_w / w);
}

static void dr_text_clipped(float x, float y, float max_w, const char *s, color4 c, float sz) {
    if (!s || !s[0] || max_w <= 6.0f) return;
    if (dr_text_w(s, sz) <= max_w) { dr_text(x, y, s, c, sz, 0); return; }
    char buf[192];
    uint64_t len = str_copy(buf, sizeof(buf), s);
    while (len > 1) {
        /* step back a whole letter: half of a multi-byte one draws as garbage */
        do { len--; } while (len > 1 && ((uint8_t)buf[len] & 0xC0u) == 0x80u);
        buf[len] = '\0';
        char tmp[196];
        uint64_t p = str_copy(tmp, sizeof(tmp), buf);
        str_append(tmp, p, sizeof(tmp), "..");
        if (dr_text_w(tmp, sz) <= max_w) { dr_text(x, y, tmp, c, sz, 0); return; }
    }
}

static inline uint8_t hit(float x0, float y0, float x1, float y1) {
    return (g_ui.mx >= x0 && g_ui.mx <= x1 && g_ui.my >= y0 && g_ui.my <= y1) ? 1u : 0u;
}

static inline uint8_t rect_in_clip(float y0, float y1, float cy0, float cy1) {
    return (y0 >= cy0 - 0.5f && y1 <= cy1 + 0.5f) ? 1u : 0u;
}

/* ============================================================================
 * Vector Icons (winding fixed on filled star, circles, arcs!)
 * ============================================================================ */
static void dr_star_icon(float cx, float cy, float r, uint8_t filled, color4 c) {
    float pts[10][2];
    const float TWO_PI = 6.2831853f;
    for (int i = 0; i < 10; i++) {
        float ang = -1.57079633f + (TWO_PI * (float)i) / 10.0f;
        float rad = (i % 2 == 0) ? r : (r * 0.48f);
        pts[i][0] = cx + f_cos(ang) * rad;
        pts[i][1] = cy + f_sin(ang) * rad;
    }
    if (filled) {
        for (int i = 0; i < 10; i++) {
            int j = (i + 1) % 10;
            /* Winding matched to dr_rect: cross < 0 */
            dr_tri(cx, cy, pts[j][0], pts[j][1], pts[i][0], pts[i][1], c);
        }
    } else {
        for (int i = 0; i < 10; i++) {
            int j = (i + 1) % 10;
            dr_line(pts[i][0], pts[i][1], pts[j][0], pts[j][1], 0.8f, c);
        }
    }
}

static void dr_search_icon(float cx, float cy, float r, color4 c) {
    const float TWO_PI = 6.2831853f;
    float ox = cx - r * 0.15f, oy = cy - r * 0.15f, rad = r * 0.65f;
    for (int i = 0; i < 10; i++) {
        float a0 = (TWO_PI * (float)i) / 10.0f;
        float a1 = (TWO_PI * (float)(i + 1)) / 10.0f;
        dr_line(ox + f_cos(a0) * rad, oy + f_sin(a0) * rad,
                ox + f_cos(a1) * rad, oy + f_sin(a1) * rad, 0.9f, c);
    }
    dr_line(ox + rad * 0.72f, oy + rad * 0.72f, cx + r * 0.9f, cy + r * 0.9f, 1.05f, c);
}

static void dr_chevron(float cx, float cy, float sz, uint8_t down, color4 c) {
    if (down) {
        dr_line(cx - sz, cy - sz * 0.45f, cx, cy + sz * 0.55f, 1.0f, c);
        dr_line(cx, cy + sz * 0.55f, cx + sz, cy - sz * 0.45f, 1.0f, c);
    } else {
        dr_line(cx - sz * 0.45f, cy - sz, cx + sz * 0.55f, cy, 1.0f, c);
        dr_line(cx + sz * 0.55f, cy, cx - sz * 0.45f, cy + sz, 1.0f, c);
    }
}

static void dr_close_icon(float cx, float cy, float sz, color4 c) {
    dr_line(cx - sz, cy - sz, cx + sz, cy + sz, 1.1f, c);
    dr_line(cx - sz, cy + sz, cx + sz, cy - sz, 1.1f, c);
}

static void dr_tab_icon(int tab, float cx, float cy, float r, color4 c) {
    switch (tab) {
        case TAB_COMBAT: /* Sword */
            dr_line(cx - r * 0.8f, cy + r * 0.8f, cx + r * 0.8f, cy - r * 0.8f, 1.3f, c);
            dr_line(cx - r * 0.45f, cy + r * 0.05f, cx - r * 0.05f, cy + r * 0.45f, 1.1f, c);
            dr_line(cx - r * 0.75f, cy + r * 0.45f, cx - r * 0.45f, cy + r * 0.75f, 0.9f, c);
            break;
        case TAB_VISUAL: /* Eye */
            dr_line(cx - r * 0.95f, cy, cx, cy - r * 0.62f, 1.0f, c);
            dr_line(cx, cy - r * 0.62f, cx + r * 0.95f, cy, 1.0f, c);
            dr_line(cx + r * 0.95f, cy, cx, cy + r * 0.62f, 1.0f, c);
            dr_line(cx, cy + r * 0.62f, cx - r * 0.95f, cy, 1.0f, c);
            if (g_ui.is_mc) dr_rect(cx - 1.1f, cy - 1.1f, cx + 1.1f, cy + 1.1f, c);
            else dr_circle(cx, cy, r * 0.30f, c, 10);
            break;
        case TAB_MOVEMENT: /* Speed chevrons */
            dr_line(cx - r * 0.75f, cy - r * 0.6f, cx - r * 0.05f, cy, 1.1f, c);
            dr_line(cx - r * 0.05f, cy, cx - r * 0.75f, cy + r * 0.6f, 1.1f, c);
            dr_line(cx - r * 0.05f, cy - r * 0.6f, cx + r * 0.70f, cy, 1.1f, c);
            dr_line(cx + r * 0.70f, cy, cx - r * 0.05f, cy + r * 0.6f, 1.1f, c);
            break;
        case TAB_PLAYER: /* Steve head + shoulders */
            if (g_ui.is_mc) {
                dr_rect(cx - r * 0.42f, cy - r * 0.85f, cx + r * 0.42f, cy - r * 0.04f, c);
                dr_rect(cx - r * 0.72f, cy + r * 0.12f, cx + r * 0.72f, cy + r * 0.85f, c);
            } else {
                dr_circle(cx, cy - r * 0.42f, r * 0.36f, c, 12);
                dr_round_rect(cx - r * 0.70f, cy + r * 0.06f, cx + r * 0.70f, cy + r * 0.85f, r * 0.36f, c);
            }
            break;
        case TAB_WORLD: /* Minecraft Block / Cube */
            dr_line(cx, cy - r * 0.85f, cx + r * 0.8f, cy - r * 0.30f, 0.95f, c);
            dr_line(cx + r * 0.8f, cy - r * 0.30f, cx + r * 0.8f, cy + r * 0.45f, 0.95f, c);
            dr_line(cx + r * 0.8f, cy + r * 0.45f, cx, cy + r * 0.85f, 0.95f, c);
            dr_line(cx, cy + r * 0.85f, cx - r * 0.8f, cy + r * 0.45f, 0.95f, c);
            dr_line(cx - r * 0.8f, cy + r * 0.45f, cx - r * 0.8f, cy - r * 0.30f, 0.95f, c);
            dr_line(cx - r * 0.8f, cy - r * 0.30f, cx, cy - r * 0.85f, 0.95f, c);
            dr_line(cx - r * 0.8f, cy - r * 0.30f, cx, cy + r * 0.12f, 0.8f, c);
            dr_line(cx + r * 0.8f, cy - r * 0.30f, cx, cy + r * 0.12f, 0.8f, c);
            dr_line(cx, cy + r * 0.12f, cx, cy + r * 0.85f, 0.8f, c);
            break;
        case TAB_MISC: /* 2x2 inventory grid */
            dr_rect(cx - r * 0.78f, cy - r * 0.78f, cx - r * 0.14f, cy - r * 0.14f, c);
            dr_rect(cx + r * 0.14f, cy - r * 0.78f, cx + r * 0.78f, cy - r * 0.14f, c);
            dr_rect(cx - r * 0.78f, cy + r * 0.14f, cx - r * 0.14f, cy + r * 0.78f, c);
            dr_rect(cx + r * 0.14f, cy + r * 0.14f, cx + r * 0.78f, cy + r * 0.78f, c);
            break;
        case TAB_CLIENT: /* Command prompt >_ */
            dr_line(cx - r * 0.75f, cy - r * 0.45f, cx - r * 0.15f, cy, 1.05f, c);
            dr_line(cx - r * 0.15f, cy, cx - r * 0.75f, cy + r * 0.45f, 1.05f, c);
            dr_line(cx + r * 0.05f, cy + r * 0.42f, cx + r * 0.80f, cy + r * 0.42f, 1.05f, c);
            break;
        case TAB_ENABLED: /* Active power dot + ring */
            if (g_ui.is_mc) {
                dr_rect_outline(cx - r * 0.78f, cy - r * 0.78f, cx + r * 0.78f, cy + r * 0.78f, 0.9f, c_alpha(c, 0.70f));
                dr_rect(cx - r * 0.36f, cy - r * 0.36f, cx + r * 0.36f, cy + r * 0.36f, c);
            } else {
                dr_circle(cx, cy, r * 0.38f, c, 12);
                dr_round_border(cx - r * 0.80f, cy - r * 0.80f, cx + r * 0.80f, cy + r * 0.80f, r * 0.80f, 0.9f, c_alpha(c, 0.70f));
            }
            break;
        case TAB_FAVORITES:
            dr_star_icon(cx, cy, r * 0.92f, 1, c);
            break;
        case TAB_ITEMS: /* Chest */
            dr_rect_outline(cx - r * 0.85f, cy - r * 0.65f, cx + r * 0.85f, cy + r * 0.72f, 0.95f, c);
            dr_line(cx - r * 0.85f, cy - r * 0.08f, cx + r * 0.85f, cy - r * 0.08f, 0.9f, c);
            dr_rect(cx - r * 0.20f, cy - r * 0.28f, cx + r * 0.20f, cy + r * 0.24f, c);
            break;
        case TAB_SEED: /* Map pin */
            dr_line(cx - r * 0.62f, cy - r * 0.30f, cx, cy + r * 0.90f, 1.1f, c);
            dr_line(cx + r * 0.62f, cy - r * 0.30f, cx, cy + r * 0.90f, 1.1f, c);
            dr_line(cx - r * 0.62f, cy - r * 0.30f, cx, cy - r * 0.90f, 1.1f, c);
            dr_line(cx + r * 0.62f, cy - r * 0.30f, cx, cy - r * 0.90f, 1.1f, c);
            dr_rect(cx - r * 0.20f, cy - r * 0.45f, cx + r * 0.20f, cy - r * 0.05f, c);
            break;
        case TAB_BUILD: /* A house */
            dr_line(cx - r * 0.90f, cy - r * 0.02f, cx, cy - r * 0.85f, 1.05f, c);
            dr_line(cx + r * 0.90f, cy - r * 0.02f, cx, cy - r * 0.85f, 1.05f, c);
            dr_line(cx - r * 0.62f, cy - r * 0.10f, cx - r * 0.62f, cy + r * 0.80f, 0.95f, c);
            dr_line(cx + r * 0.62f, cy - r * 0.10f, cx + r * 0.62f, cy + r * 0.80f, 0.95f, c);
            dr_line(cx - r * 0.62f, cy + r * 0.80f, cx + r * 0.62f, cy + r * 0.80f, 0.95f, c);
            dr_rect(cx - r * 0.18f, cy + r * 0.22f, cx + r * 0.18f, cy + r * 0.80f, c);
            break;
        case TAB_CUSTOMIZE:
            dr_line(cx - r * 0.80f, cy - r * 0.50f, cx + r * 0.80f, cy - r * 0.50f, 0.95f, c);
            dr_line(cx - r * 0.80f, cy + r * 0.02f, cx + r * 0.80f, cy + r * 0.02f, 0.95f, c);
            dr_line(cx - r * 0.80f, cy + r * 0.52f, cx + r * 0.80f, cy + r * 0.52f, 0.95f, c);
            if (g_ui.is_mc) {
                dr_rect(cx - r * 0.45f, cy - r * 0.74f, cx - r * 0.05f, cy - r * 0.26f, c);
                dr_rect(cx + r * 0.15f, cy - r * 0.22f, cx + r * 0.55f, cy + r * 0.26f, c);
                dr_rect(cx - r * 0.30f, cy + r * 0.28f, cx + r * 0.10f, cy + r * 0.76f, c);
            } else {
                dr_circle(cx - r * 0.25f, cy - r * 0.50f, r * 0.27f, c, 10);
                dr_circle(cx + r * 0.35f, cy + r * 0.02f, r * 0.27f, c, 10);
                dr_circle(cx - r * 0.10f, cy + r * 0.52f, r * 0.27f, c, 10);
            }
            break;
        default:
            break;
    }
}

/* ============================================================================
 * Theme Computation
 * ============================================================================ */
static void compute_theme_colors(void) {
    g_ui.is_mc = (g_cfg.panel_look == LOOK_MINECRAFT) ? 1u : 0u;
    g_ui.is_ink = (g_cfg.panel_look == LOOK_YORUNE) ? 1u : 0u;

    /* only Minecraft's own font is sure to have Russian, Chinese and Japanese letters */
    if (g_cfg.font_choice == FONT_CHOICE_MC || g_cfg.language >= 5) {
        g_ui.font_id = FONT_MC_DEFAULT;
        g_ui.font_k = 0.86f;
        g_ui.text_shadow = 1u;
    } else if (g_cfg.font_choice == FONT_CHOICE_UI) {
        g_ui.font_id = FONT_UI;
        g_ui.font_k = 0.94f;
        g_ui.text_shadow = g_ui.is_mc ? 1u : 0u;
    } else {
        g_ui.font_id = FONT_SMOOTH;
        g_ui.font_k = 1.00f;
        g_ui.text_shadow = g_ui.is_mc ? 1u : 0u;
    }

    float op = g_cfg.panel_opacity;
    float br = (float)g_cfg.base_rgb[0] / 255.0f;
    float bg = (float)g_cfg.base_rgb[1] / 255.0f;
    float bb = (float)g_cfg.base_rgb[2] / 255.0f;
    float ar = (float)g_cfg.accent_rgb[0] / 255.0f;
    float ag = (float)g_cfg.accent_rgb[1] / 255.0f;
    float ab = (float)g_cfg.accent_rgb[2] / 255.0f;

    if (g_cfg.accent_mode == ACCENT_RAINBOW) {
        float h = g_ui.time_sec * 0.09f;
        g_ui.c_accent  = c_hsv(h, 0.65f, 0.96f, 1.0f);
        g_ui.c_accent2 = c_hsv(h + 0.14f, 0.62f, 0.96f, 1.0f);
    } else if (g_cfg.accent_mode == ACCENT_GRADIENT) {
        g_ui.c_accent  = c_rgba(ar, ag, ab, 1.0f);
        g_ui.c_accent2 = c_rgba(ar * 0.72f + 0.25f, ag * 0.78f + 0.16f, ab * 0.85f + 0.15f, 1.0f);
    } else {
        g_ui.c_accent  = c_rgba(ar, ag, ab, 1.0f);
        g_ui.c_accent2 = g_ui.c_accent;
    }

    if (g_ui.is_mc) {
        /* Authentic dark Minecraft Bedrock panel tone hierarchy */
        g_ui.c_bg         = c_rgba(br, bg, bb, op);
        g_ui.c_sidebar    = c_rgba(br * 0.72f, bg * 0.72f, bb * 0.72f, f_min(1.0f, op + 0.03f));
        g_ui.c_header     = c_rgba(br * 0.80f, bg * 0.80f, bb * 0.80f, f_min(1.0f, op + 0.04f));
        g_ui.c_card       = c_rgba(br * 1.18f + 0.02f, bg * 1.18f + 0.02f, bb * 1.18f + 0.02f, f_min(1.0f, op));
        g_ui.c_card_hover = c_rgba(br * 1.36f + 0.04f, bg * 1.36f + 0.04f, bb * 1.36f + 0.04f, f_min(1.0f, op));
        g_ui.c_card_on    = c_lerp(g_ui.c_card, g_ui.c_accent, 0.26f);
        g_ui.c_card_on.a  = f_min(1.0f, op);
        g_ui.c_surface    = c_rgba(br * 0.50f, bg * 0.50f, bb * 0.50f, f_min(1.0f, op + 0.02f));
        g_ui.c_bevel_hi   = c_rgba(1.0f, 1.0f, 1.0f, 0.18f);
        g_ui.c_bevel_lo   = c_rgba(0.0f, 0.0f, 0.0f, 0.48f);
        g_ui.c_outline    = c_rgba(0.0f, 0.0f, 0.0f, 0.96f);
        g_ui.corner_r = 0.0f;
        g_ui.card_r   = 0.0f;
        g_ui.ctrl_r   = 0.0f;
    } else {
        g_ui.c_bg         = c_rgba(br * 0.72f, bg * 0.72f, bb * 0.76f, op);
        g_ui.c_sidebar    = c_rgba(br * 0.56f, bg * 0.56f, bb * 0.60f, f_min(1.0f, op + 0.03f));
        g_ui.c_header     = c_rgba(br * 0.62f, bg * 0.62f, bb * 0.66f, f_min(1.0f, op + 0.04f));
        g_ui.c_card       = c_rgba(br * 0.90f + 0.025f, bg * 0.90f + 0.025f, bb * 0.90f + 0.03f, f_min(1.0f, op));
        g_ui.c_card_hover = c_rgba(br * 1.12f + 0.045f, bg * 1.12f + 0.045f, bb * 1.12f + 0.05f, f_min(1.0f, op));
        g_ui.c_card_on    = c_lerp(g_ui.c_card, g_ui.c_accent, 0.18f);
        g_ui.c_card_on.a  = f_min(1.0f, op);
        g_ui.c_surface    = c_rgba(br * 0.45f, bg * 0.45f, bb * 0.48f, f_min(1.0f, op));
        g_ui.c_bevel_hi   = c_rgba(1.0f, 1.0f, 1.0f, 0.10f);
        g_ui.c_bevel_lo   = c_rgba(0.0f, 0.0f, 0.0f, 0.35f);
        g_ui.c_outline    = c_rgba(0.0f, 0.0f, 0.0f, 0.55f);
        if (g_cfg.corner_style == CORNER_ROUNDED)      { g_ui.corner_r = 6.5f; g_ui.card_r = 4.0f; g_ui.ctrl_r = 3.2f; }
        else if (g_cfg.corner_style == CORNER_SOFT)    { g_ui.corner_r = 3.0f; g_ui.card_r = 2.2f; g_ui.ctrl_r = 1.8f; }
        else                                           { g_ui.corner_r = 0.0f; g_ui.card_r = 0.0f; g_ui.ctrl_r = 0.0f; }
    }

    g_ui.c_border = (g_cfg.border_style == BORDER_GLOW)
        ? c_alpha(g_ui.c_accent, 0.72f)
        : (g_cfg.border_style == BORDER_OUTLINE
            ? (g_ui.is_mc ? c_rgba(0.0f, 0.0f, 0.0f, 0.96f) : c_rgba(1.0f, 1.0f, 1.0f, 0.14f))
            : c_rgba(0.0f, 0.0f, 0.0f, 0.0f));
    g_ui.c_divider    = g_ui.is_mc ? c_rgba(0.0f, 0.0f, 0.0f, 0.58f) : c_rgba(1.0f, 1.0f, 1.0f, 0.08f);
    g_ui.c_text       = c_rgba(1.0f, 1.0f, 1.0f, 1.0f);
    g_ui.c_text_dim   = c_rgba(0.78f, 0.80f, 0.84f, 1.0f);
    g_ui.c_text_muted = c_rgba(0.55f, 0.58f, 0.64f, 1.0f);

    if (g_ui.is_ink) {
        g_ui.c_bg         = c_rgba(br, bg, bb, op);
        g_ui.c_sidebar    = c_rgba(br * 0.945f, bg * 0.935f, bb * 0.905f, op);
        g_ui.c_header     = g_ui.c_bg;
        g_ui.c_card       = c_rgba(br * 1.04f, bg * 1.045f, bb * 1.065f, op);
        g_ui.c_card_hover = c_rgba(br * 0.93f, bg * 0.92f, bb * 0.88f, op);
        g_ui.c_card_on    = g_ui.c_accent;
        g_ui.c_surface    = g_ui.c_card;
        g_ui.c_outline    = c_ink(1.0f);
        g_ui.c_border     = (g_cfg.border_style == BORDER_GLOW) ? g_ui.c_accent : c_ink(1.0f);
        g_ui.c_divider    = c_ink(0.20f);
        g_ui.c_text       = c_ink(1.0f);
        g_ui.c_text_dim   = c_rgba(0.20f, 0.18f, 0.155f, 1.0f);
        g_ui.c_text_muted = c_rgba(0.353f, 0.325f, 0.286f, 1.0f);
        g_ui.c_accent2    = c_lerp(g_ui.c_accent, c_ink(1.0f), 0.42f);   /* dark enough to read as text */
        if (g_cfg.corner_style == CORNER_ROUNDED) { g_ui.corner_r = 8.0f; g_ui.card_r = 5.0f; g_ui.ctrl_r = 4.5f; }
    }
}

/* ============================================================================
 * Module List Collection & Sorting (zero-alloc RB-tree walk)
 * ============================================================================ */
static void collect_all_modules(uint8_t *base) {
    g_ui.mod_count = 0;
    uint8_t *head = *(uint8_t **)(base + RVA_MODMGR_MAP_HEAD);
    if (!head) return;

    uint8_t *cur = *(uint8_t **)head;
    for (int steps = 0; steps < 512 && cur && cur != head && g_ui.mod_count < MAX_MODS; steps++) {
        if (cur[0x19] != 0) break;
        void *mod = *(void **)(cur + 0x20);
        if (mod) {
            int32_t cat = *(int32_t *)((uint8_t *)mod + 0x1C);
            if (cat >= 0 && cat <= 6) {
                ModItem *it = &g_ui.mods[g_ui.mod_count++];
                it->mod = mod;
                it->cat = cat;
                mod_get_name(base, mod, it->name, sizeof(it->name));
                it->hash = fnv1a_32(it->name);
            }
        }
        uint8_t *right = *(uint8_t **)(cur + 0x10);
        if (right && right[0x19] == 0) {
            cur = right;
            for (int d = 0; d < 64; d++) {
                uint8_t *l = *(uint8_t **)cur;
                if (!l || l[0x19] != 0) break;
                cur = l;
            }
        } else {
            uint8_t *parent = *(uint8_t **)(cur + 0x08);
            for (int d = 0; d < 64; d++) {
                if (!parent || parent[0x19] != 0) { cur = parent; break; }
                if (cur != *(uint8_t **)(parent + 0x10)) { cur = parent; break; }
                cur = parent;
                parent = *(uint8_t **)(parent + 0x08);
            }
        }
    }

    for (int i = 1; i < g_ui.mod_count; i++) {
        ModItem key = g_ui.mods[i];
        int j = i - 1;
        while (j >= 0 && str_cmp_ci(g_ui.mods[j].name, key.name) > 0) {
            g_ui.mods[j + 1] = g_ui.mods[j];
            j--;
        }
        g_ui.mods[j + 1] = key;
    }
}

/* ============================================================================
 * Reusable UI Widgets (strict clip-aware, MC beveled OR Modern rounded)
 * ============================================================================ */
static void draw_switch_widget(float x, float y, float w, float h, uint8_t on, uint8_t hovered, float alpha) {
    if (g_ui.is_ink) {
        float r = h * 0.5f, cy = y + r;
        dr_ink_box(x, y, x + w, y + h, r, 0.9f, on ? g_ui.c_accent : g_ui.c_card_hover, c_ink(1.0f), alpha);
        float kx = on ? (x + w - r) : (x + r);
        dr_circle(kx, cy, r - 1.6f + (hovered ? 0.3f : 0.0f), c_ink(alpha), 14);
        if (on) dr_circle(kx, cy, r - 2.5f, c_paper(alpha), 14);
        return;
    }
    if (g_ui.is_mc) {
        /* Crisp Minecraft beveled toggle switch */
        color4 track = on ? c_lerp(g_ui.c_accent, c_rgba(0.0f, 0.0f, 0.0f, 1.0f), 0.25f)
                          : c_rgba(0.11f, 0.11f, 0.13f, 0.95f);
        dr_mc_slot(x, y, x + w, y + h, track, alpha);
        float kw = h - 2.0f;
        float kx = on ? (x + w - kw - 1.0f) : (x + 1.0f);
        color4 knob = on ? c_rgba(0.95f, 0.96f, 0.98f, 1.0f) : (hovered ? c_rgba(0.75f, 0.77f, 0.80f, 1.0f) : c_rgba(0.58f, 0.60f, 0.64f, 1.0f));
        dr_mc_bevel_box(kx, y + 1.0f, kx + kw, y + h - 1.0f, knob,
                        c_rgba(1.0f, 1.0f, 1.0f, 0.55f),
                        c_rgba(0.0f, 0.0f, 0.0f, 0.45f),
                        c_rgba(0.0f, 0.0f, 0.0f, 0.85f), alpha);
        return;
    }
    float r = h * 0.5f;
    color4 track = on ? c_alpha(g_ui.c_accent, hovered ? 1.0f : 0.92f)
                      : c_rgba(1.0f, 1.0f, 1.0f, hovered ? 0.20f : 0.13f);
    dr_round_rect(x, y, x + w, y + h, r, c_alpha(track, alpha));
    float kr = (h - 2.6f) * 0.5f;
    float kx = on ? (x + w - kr - 1.4f) : (x + kr + 1.4f);
    dr_circle(kx, y + h * 0.5f, kr, c_rgba(1.0f, 1.0f, 1.0f, on ? alpha : 0.84f * alpha), 14);
}

static uint8_t draw_button_raw(float x, float y, float w, float h, const char *label,
                              uint8_t active, uint8_t accent_bg, float tsz,
                              float cy0, float cy1, float alpha) {
    if (!rect_in_clip(y, y + h, cy0, cy1)) return 0;
    uint8_t in_c = (g_ui.my >= cy0 && g_ui.my <= cy1);
    uint8_t hov = in_c && hit(x, y, x + w, y + h);
    color4 bg, tc;
    if (active) {
        bg = accent_bg ? c_alpha(g_ui.c_accent, g_ui.is_mc ? (hov ? 0.95f : 0.85f) : (hov ? 1.0f : 0.90f))
                       : c_lerp(g_ui.c_card_hover, g_ui.c_accent, 0.28f);
        tc = c_rgba(1.0f, 1.0f, 1.0f, 1.0f);
    } else {
        bg = g_ui.is_mc ? (hov ? g_ui.c_card_hover : g_ui.c_card)
                        : (hov ? c_rgba(1.0f, 1.0f, 1.0f, 0.13f) : c_rgba(1.0f, 1.0f, 1.0f, 0.06f));
        tc = hov ? g_ui.c_text : g_ui.c_text_dim;
    }
    if (g_ui.is_ink) {
        color4 fill = active ? c_ink(1.0f) : (hov ? g_ui.c_card_hover : g_ui.c_card);
        dr_ink_box(x, y, x + w, y + h, g_ui.ctrl_r, 0.8f, fill, c_ink(1.0f), alpha);
        tc = active ? c_paper(1.0f) : g_ui.c_text;
    } else if (g_ui.is_mc) {
        dr_mc_bevel_box(x, y, x + w, y + h, bg,
                        active ? c_rgba(1.0f, 1.0f, 1.0f, 0.36f) : c_rgba(1.0f, 1.0f, 1.0f, hov ? 0.26f : 0.16f),
                        c_rgba(0.0f, 0.0f, 0.0f, 0.45f),
                        hov ? c_rgba(0.95f, 0.96f, 0.98f, 0.82f) : c_rgba(0.0f, 0.0f, 0.0f, 0.85f),
                        alpha);
    } else {
        dr_round_rect(x, y, x + w, y + h, g_ui.ctrl_r, c_alpha(bg, alpha));
        if (active || hov) {
            dr_round_border(x, y, x + w, y + h, g_ui.ctrl_r, 0.6f,
                            active ? c_alpha(g_ui.c_accent2, 0.72f * alpha) : c_rgba(1.0f, 1.0f, 1.0f, 0.18f * alpha));
        }
    }
    tsz = fit_sz(label, w - 4.0f, tsz);
    float tw = dr_text_w(label, tsz);
    float fh = dr_font_h(tsz);
    dr_text(x + (w - tw) * 0.5f, y + (h - fh) * 0.5f - (g_ui.is_mc ? 0.2f : 0.3f), label, c_alpha(tc, alpha), tsz, 0);
    if (hov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) { g_ui.click_l = 0; return 1; }
    return 0;
}

static uint8_t draw_button_ex(float x, float y, float w, float h, const char *label,
                              uint8_t active, uint8_t accent_bg, float tsz,
                              float cy0, float cy1, float alpha) {
    return draw_button_raw(x, y, w, h, tr(label), active, accent_bg, tsz, cy0, cy1, alpha);
}

static void draw_slider_track_thumb(float bx, float by, float bw, float bh,
                                    float norm, uint8_t active_hov, float alpha) {
    float fw = f_clamp(norm, 0.0f, 1.0f) * bw;
    if (g_ui.is_ink) {
        dr_round_rect(bx, by, bx + bw, by + bh, bh * 0.5f, c_ink(0.22f * alpha));
        if (fw > 0.5f) dr_round_rect(bx, by, bx + fw, by + bh, bh * 0.5f, c_alpha(g_ui.c_accent, alpha));
        dr_circle(bx + fw, by + bh * 0.5f, active_hov ? 4.0f : 3.4f, c_ink(alpha), 16);
        dr_circle(bx + fw, by + bh * 0.5f, active_hov ? 3.0f : 2.5f, c_paper(alpha), 16);
        return;
    }
    if (g_ui.is_mc) {
        /* Authentic Minecraft recessed groove + square beveled knob */
        dr_mc_slot(bx, by - 1.0f, bx + bw, by + bh + 1.0f, c_rgba(0.08f, 0.08f, 0.10f, 0.96f), alpha);
        if (fw > 1.0f) dr_rect(bx + 1.0f, by, bx + f_max(1.0f, fw - 1.0f), by + bh, c_alpha(g_ui.c_accent, alpha));
        float kw = 6.0f, kh = 8.0f;
        float kx = f_clamp(bx + fw - kw * 0.5f, bx, bx + bw - kw);
        float ky = by + bh * 0.5f - kh * 0.5f;
        color4 kc = active_hov ? c_rgba(0.95f, 0.96f, 0.98f, 1.0f) : c_rgba(0.76f, 0.78f, 0.82f, 1.0f);
        dr_mc_bevel_box(kx, ky, kx + kw, ky + kh, kc,
                        c_rgba(1.0f, 1.0f, 1.0f, 0.52f),
                        c_rgba(0.0f, 0.0f, 0.0f, 0.45f),
                        c_rgba(0.0f, 0.0f, 0.0f, 0.92f), alpha);
    } else {
        dr_round_rect(bx, by, bx + bw, by + bh, bh * 0.5f, c_rgba(1.0f, 1.0f, 1.0f, 0.13f * alpha));
        if (fw > 0.5f) dr_round_rect(bx, by, bx + fw, by + bh, bh * 0.5f, c_alpha(g_ui.c_accent, alpha));
        dr_circle(bx + fw, by + bh * 0.5f, active_hov ? 3.8f : 2.9f, c_rgba(1.0f, 1.0f, 1.0f, alpha), 14);
    }
}

static uint8_t draw_cfg_slider_row(float x, float y, float w, float h, const char *label,
                                   const char *val_str, float norm, uint8_t drag_id,
                                   float *out_norm, float tsz, float cy0, float cy1, float alpha) {
    if (!rect_in_clip(y, y + h, cy0, cy1)) return 0;
    float bx = x + 4.0f, bw = w - 8.0f, by = y + h - 6.0f, bh = 3.0f;
    uint8_t in_c = (g_ui.my >= cy0 && g_ui.my <= cy1);
    uint8_t hov = in_c && hit(x, y, x + w, y + h);
    uint8_t dragging = (g_ui.drag_kind == drag_id);

    label = tr(label);
    dr_text_clipped(x + 4.0f, y + 1.0f, w - 34.0f, label, c_alpha((hov || dragging) ? g_ui.c_text : g_ui.c_text_dim, alpha),
                    fit_sz(label, w - 34.0f, tsz));
    float vw = dr_text_w(val_str, tsz * 0.90f);
    dr_text(x + w - 4.0f - vw, y + 1.0f, val_str, c_alpha(g_ui.c_text, alpha), tsz * 0.90f, 0);
    draw_slider_track_thumb(bx, by, bw, bh, norm, (hov || dragging), alpha);

    if (dragging) {
        if (g_ui.down_l) {
            *out_norm = f_clamp((g_ui.mx - g_ui.drag_bar_x) / f_max(1.0f, g_ui.drag_bar_w), 0.0f, 1.0f);
            return 1;
        } else {
            g_ui.drag_kind = DRAG_NONE;
            cfg_mark_dirty();
        }
    } else if (hov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
        g_ui.click_l = 0;
        g_ui.drag_kind = drag_id;
        g_ui.drag_bar_x = bx;
        g_ui.drag_bar_w = bw;
        *out_norm = f_clamp((g_ui.mx - bx) / f_max(1.0f, bw), 0.0f, 1.0f);
        return 1;
    }
    return 0;
}

static uint8_t draw_cfg_toggle_row(float x, float y, float w, float h, const char *label,
                                   uint8_t on, float tsz, float cy0, float cy1, float alpha) {
    if (!rect_in_clip(y, y + h, cy0, cy1)) return 0;
    uint8_t in_c = (g_ui.my >= cy0 && g_ui.my <= cy1);
    uint8_t hov = in_c && hit(x, y, x + w, y + h);
    if (hov) {
        if (g_ui.is_mc) dr_rect(x, y, x + w, y + h, c_rgba(1.0f, 1.0f, 1.0f, 0.06f * alpha));
        else dr_round_rect(x, y, x + w, y + h, g_ui.ctrl_r, c_wash(0.055f * alpha));
    }
    float fh = dr_font_h(tsz);
    label = tr(label);
    dr_text_clipped(x + 4.0f, y + (h - fh) * 0.5f - 0.2f, w - 30.0f, label,
                    c_alpha((on || hov) ? g_ui.c_text : g_ui.c_text_dim, alpha), fit_sz(label, w - 30.0f, tsz));
    draw_switch_widget(x + w - 22.0f, y + (h - 9.5f) * 0.5f, 18.0f, 9.5f, on, hov, alpha);
    if (hov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) { g_ui.click_l = 0; return 1; }
    return 0;
}

/* ============================================================================
 * Module Settings Renderer (shared by Inspector & Inline modes)
 * ============================================================================ */
static float calc_mod_settings_height(uint8_t *base, void *mod) {
    float row_h = (g_cfg.density == DENSITY_COMPACT) ? 14.5f : 17.0f;
    float s_h   = (g_cfg.density == DENSITY_COMPACT) ? 20.5f : 23.0f;
    float total = 0.0f;
    void **beg = *(void ***)((uint8_t *)mod + 0x48u);
    void **end = *(void ***)((uint8_t *)mod + 0x50u);
    if (beg && end && end > beg) {
        uint64_t n = (uint64_t)(end - beg);
        if (n > 64) n = 64;
        for (uint64_t i = 0; i < n; i++) {
            uint8_t *e = (uint8_t *)beg[i];
            if (!e) continue;
            const char *sn = std_str_cstr((const MsvcStdString *)e);
            if (str_eq_ci(sn, "enabled") || str_eq_ci(sn, "keybind")) continue;
            if (!setting_should_show(base, e)) continue;
            uint32_t vt = *(uint32_t *)(e + 0x40u);
            if (vt == VT_BOOL) total += row_h + 2.0f;
            else if (vt == VT_FLOAT || vt == VT_INT) total += s_h + 2.5f;
            else if (vt == VT_ENUM) {
                total += row_h + 2.0f;
                uint8_t *is_exp = *(uint8_t **)(e + 0x58u);
                if (is_exp && *is_exp) {
                    uint8_t *ed = *(uint8_t **)(e + 0x68u);
                    if (ed) {
                        uint8_t *eb = *(uint8_t **)(ed + 0x08u);
                        uint8_t *ee = *(uint8_t **)(ed + 0x10u);
                        if (eb && ee && ee > eb) {
                            uint64_t cnt = (uint64_t)(ee - eb) / 0x70u;
                            if (cnt > 24) cnt = 24;
                            int vis = 0;
                            for (uint64_t k = 0; k < cnt; k++) {
                                if (enum_entry_should_show(base, eb + k * 0x70u)) vis++;
                            }
                            int rows = (vis + 1) / 2;
                            total += (float)rows * 14.0f + 2.5f;
                        }
                    }
                }
            }
        }
    }
    return total + row_h + 4.0f;
}

static float render_mod_settings(void *mod, float x, float y, float w,
                                 float cy0, float cy1, float tsz, float alpha) {
    float row_h = (g_cfg.density == DENSITY_COMPACT) ? 14.5f : 17.0f;
    float s_h   = (g_cfg.density == DENSITY_COMPACT) ? 20.5f : 23.0f;
    float fh    = dr_font_h(tsz);
    float cy    = y;

    void **beg = *(void ***)((uint8_t *)mod + 0x48u);
    void **end = *(void ***)((uint8_t *)mod + 0x50u);
    if (beg && end && end > beg) {
        uint64_t n = (uint64_t)(end - beg);
        if (n > 64) n = 64;
        for (uint64_t i = 0; i < n; i++) {
            uint8_t *e = (uint8_t *)beg[i];
            if (!e) continue;
            const char *sn_raw = std_str_cstr((const MsvcStdString *)e);
            if (str_eq_ci(sn_raw, "enabled") || str_eq_ci(sn_raw, "keybind")) continue;
            if (!setting_should_show(g_ui.base, e)) continue;

            char sn[36];
            str_copy(sn, sizeof(sn), sn_raw);
            if (sn[0] >= 'a' && sn[0] <= 'z') sn[0] = (char)(sn[0] - 32);

            uint32_t vt = *(uint32_t *)(e + 0x40u);
            if (vt == VT_BOOL) {
                if (rect_in_clip(cy, cy + row_h, cy0, cy1)) {
                    uint8_t *val = *(uint8_t **)(e + 0x48u);
                    if (val) {
                        uint8_t hov = (g_ui.my >= cy0 && g_ui.my <= cy1) && hit(x, cy, x + w, cy + row_h);
                        if (hov) dr_rect(x, cy, x + w, cy + row_h, c_wash(0.055f * alpha));
                        dr_text_clipped(x + 4.0f, cy + (row_h - fh) * 0.5f - 0.2f, w - 30.0f, sn,
                                        c_alpha((*val || hov) ? g_ui.c_text : g_ui.c_text_dim, alpha), tsz);
                        draw_switch_widget(x + w - 21.0f, cy + (row_h - 9.0f) * 0.5f, 17.5f, 9.0f, *val, hov, alpha);
                        if (hov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
                            g_ui.click_l = 0; *val = (*val) ? 0u : 1u;
                        }
                    }
                }
                cy += row_h + 2.0f;
            } else if (vt == VT_FLOAT) {
                if (rect_in_clip(cy, cy + s_h, cy0, cy1)) {
                    float *val = *(float **)(e + 0x48u);
                    float *mn  = *(float **)(e + 0x58u);
                    float *mx  = *(float **)(e + 0x60u);
                    if (val && mn && mx && *mx > *mn) {
                        float minv = *mn, maxv = *mx;
                        float norm = f_clamp((*val - minv) / (maxv - minv), 0.0f, 1.0f);
                        char vbuf[20]; fmt_float2(vbuf, 0, sizeof(vbuf), *val);
                        uint8_t hov = (g_ui.my >= cy0 && g_ui.my <= cy1) && hit(x, cy, x + w, cy + s_h);
                        uint8_t drag = (g_ui.drag_kind == DRAG_SET_FLOAT && g_ui.drag_entry == e);
                        dr_text_clipped(x + 4.0f, cy + 1.0f, w - 34.0f, sn, c_alpha((hov || drag) ? g_ui.c_text : g_ui.c_text_dim, alpha), tsz);
                        float vw = dr_text_w(vbuf, tsz * 0.90f);
                        dr_text(x + w - 4.0f - vw, cy + 1.0f, vbuf, c_alpha(g_ui.c_text, alpha), tsz * 0.90f, 0);
                        float bx = x + 4.0f, bw = w - 8.0f, by = cy + s_h - 6.0f, bh = 3.0f;
                        draw_slider_track_thumb(bx, by, bw, bh, norm, (hov || drag), alpha);
                        if (drag) {
                            if (g_ui.down_l) {
                                float nn = f_clamp((g_ui.mx - g_ui.drag_bar_x) / f_max(1.0f, g_ui.drag_bar_w), 0.0f, 1.0f);
                                *val = minv + nn * (maxv - minv);
                            } else { g_ui.drag_kind = DRAG_NONE; g_ui.drag_entry = (void *)0; }
                        } else if (hov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
                            g_ui.click_l = 0; g_ui.drag_kind = DRAG_SET_FLOAT; g_ui.drag_entry = e;
                            g_ui.drag_bar_x = bx; g_ui.drag_bar_w = bw;
                            float nn = f_clamp((g_ui.mx - bx) / f_max(1.0f, bw), 0.0f, 1.0f);
                            *val = minv + nn * (maxv - minv);
                        }
                    }
                }
                cy += s_h + 2.5f;
            } else if (vt == VT_INT) {
                if (rect_in_clip(cy, cy + s_h, cy0, cy1)) {
                    int32_t *val = *(int32_t **)(e + 0x48u);
                    int32_t *mn  = *(int32_t **)(e + 0x58u);
                    int32_t *mx  = *(int32_t **)(e + 0x60u);
                    if (val && mn && mx && *mx > *mn) {
                        float minv = (float)*mn, maxv = (float)*mx;
                        float norm = f_clamp(((float)*val - minv) / (maxv - minv), 0.0f, 1.0f);
                        char vbuf[20]; fmt_int(vbuf, 0, sizeof(vbuf), *val);
                        uint8_t hov = (g_ui.my >= cy0 && g_ui.my <= cy1) && hit(x, cy, x + w, cy + s_h);
                        uint8_t drag = (g_ui.drag_kind == DRAG_SET_INT && g_ui.drag_entry == e);
                        dr_text_clipped(x + 4.0f, cy + 1.0f, w - 34.0f, sn, c_alpha((hov || drag) ? g_ui.c_text : g_ui.c_text_dim, alpha), tsz);
                        float vw = dr_text_w(vbuf, tsz * 0.90f);
                        dr_text(x + w - 4.0f - vw, cy + 1.0f, vbuf, c_alpha(g_ui.c_text, alpha), tsz * 0.90f, 0);
                        float bx = x + 4.0f, bw = w - 8.0f, by = cy + s_h - 6.0f, bh = 3.0f;
                        draw_slider_track_thumb(bx, by, bw, bh, norm, (hov || drag), alpha);
                        if (drag) {
                            if (g_ui.down_l) {
                                float nn = f_clamp((g_ui.mx - g_ui.drag_bar_x) / f_max(1.0f, g_ui.drag_bar_w), 0.0f, 1.0f);
                                *val = i_clamp(i_round(minv + nn * (maxv - minv)), *mn, *mx);
                            } else { g_ui.drag_kind = DRAG_NONE; g_ui.drag_entry = (void *)0; }
                        } else if (hov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
                            g_ui.click_l = 0; g_ui.drag_kind = DRAG_SET_INT; g_ui.drag_entry = e;
                            g_ui.drag_bar_x = bx; g_ui.drag_bar_w = bw;
                            float nn = f_clamp((g_ui.mx - bx) / f_max(1.0f, bw), 0.0f, 1.0f);
                            *val = i_clamp(i_round(minv + nn * (maxv - minv)), *mn, *mx);
                        }
                    }
                }
                cy += s_h + 2.5f;
            } else if (vt == VT_ENUM) {
                int32_t *val    = *(int32_t **)(e + 0x48u);
                uint8_t *is_exp = *(uint8_t **)(e + 0x58u);
                uint8_t *ed     = *(uint8_t **)(e + 0x68u);
                if (val && is_exp && ed) {
                    uint8_t *eb = *(uint8_t **)(ed + 0x08u);
                    uint8_t *ee = *(uint8_t **)(ed + 0x10u);
                    uint64_t cnt = (eb && ee && ee > eb) ? ((uint64_t)(ee - eb) / 0x70u) : 0;
                    if (cnt > 24) cnt = 24;
                    char cur_name[28]; str_copy(cur_name, sizeof(cur_name), "?");
                    if ((uint64_t)*val < cnt) {
                        str_copy(cur_name, sizeof(cur_name), std_str_cstr((const MsvcStdString *)(eb + (uint64_t)*val * 0x70u)));
                        if (cur_name[0] >= 'a' && cur_name[0] <= 'z') cur_name[0] = (char)(cur_name[0] - 32);
                    }
                    if (rect_in_clip(cy, cy + row_h, cy0, cy1)) {
                        uint8_t hov = (g_ui.my >= cy0 && g_ui.my <= cy1) && hit(x, cy, x + w, cy + row_h);
                        dr_panel(x, cy, x + w, cy + row_h, g_ui.ctrl_r,
                                 hov ? g_ui.c_card_hover : g_ui.c_surface, 0, hov, alpha);
                        dr_text_clipped(x + 5.0f, cy + (row_h - fh) * 0.5f - 0.2f, w * 0.46f, sn, c_alpha(g_ui.c_text_dim, alpha), tsz);
                        float cnw = dr_text_w(cur_name, tsz * 0.90f);
                        float max_cn = w * 0.46f - 11.0f;
                        if (cnw > max_cn) cnw = max_cn;
                        dr_text_clipped(x + w - 12.0f - cnw, cy + (row_h - fh) * 0.5f - 0.2f, max_cn + 2.0f,
                                        cur_name, c_alpha(g_ui.c_accent2, alpha), tsz * 0.90f);
                        dr_chevron(x + w - 6.5f, cy + row_h * 0.5f, 2.2f, *is_exp, c_alpha(g_ui.c_text_dim, alpha));
                        if (hov && (g_ui.click_l || g_ui.click_r) && g_ui.drag_kind == DRAG_NONE) {
                            g_ui.click_l = 0; g_ui.click_r = 0;
                            *is_exp = (*is_exp) ? 0u : 1u;
                        }
                    }
                    cy += row_h + 2.0f;

                    if (*is_exp && cnt > 0) {
                        int col = 0;
                        float cw = (w - 3.0f) * 0.5f, ch = 12.5f;
                        for (uint64_t k = 0; k < cnt; k++) {
                            uint8_t *ent = eb + k * 0x70u;
                            if (!enum_entry_should_show(g_ui.base, ent)) continue;
                            char en[24]; str_copy(en, sizeof(en), std_str_cstr((const MsvcStdString *)ent));
                            if (en[0] >= 'a' && en[0] <= 'z') en[0] = (char)(en[0] - 32);
                            float ex = x + (col ? (cw + 3.0f) : 0.0f);
                            if (draw_button_raw(ex, cy, cw, ch, en, (*val == (int32_t)k), 1, tsz * 0.80f, cy0, cy1, alpha)) {
                                *val = (int32_t)k;
                            }
                            col ^= 1;
                            if (col == 0) cy += ch + 1.5f;
                        }
                        if (col == 1) cy += ch + 1.5f;
                        cy += 1.0f;
                    }
                }
            }
        }
    }

    if (rect_in_clip(cy, cy + row_h, cy0, cy1)) {
        uint8_t listening = (g_ui.binding_mod == mod);
        char kn[16]; vk_to_name(mod_get_keybind(mod), kn, sizeof(kn));
        const char *kdisp = listening ? "..." : kn;
        uint8_t hov = (g_ui.my >= cy0 && g_ui.my <= cy1) && hit(x, cy, x + w, cy + row_h);
        color4 bg = listening ? (g_ui.is_ink ? g_ui.c_accent : c_rgba(0.85f, 0.62f, 0.12f, 0.30f)) : (hov ? g_ui.c_card_hover : g_ui.c_surface);
        dr_panel(x, cy, x + w, cy + row_h, g_ui.ctrl_r, bg, listening, hov, alpha);
        dr_text(x + 5.0f, cy + (row_h - fh) * 0.5f - 0.2f, tr("Keybind"), c_alpha(g_ui.c_text_dim, alpha), tsz, 0);
        float kw = dr_text_w(kdisp, tsz * 0.90f);
        dr_text(x + w - 5.0f - kw, cy + (row_h - fh) * 0.5f - 0.2f, kdisp,
                c_alpha((listening && !g_ui.is_ink) ? c_rgba(1.0f, 0.88f, 0.28f, 1.0f) : g_ui.c_text, alpha), tsz * 0.90f, 0);
        if (hov) {
            g_ui.hover_tooltip = listening ? "Press any key  |  ESC cancel  |  BS/DEL clear" : "LMB bind key  |  RMB unbind";
            if (g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
                g_ui.click_l = 0; g_ui.binding_mod = listening ? (void *)0 : mod; g_ui.search_focused = 0;
            } else if (g_ui.click_r && g_ui.drag_kind == DRAG_NONE) {
                g_ui.click_r = 0; mod_set_keybind(mod, 0); if (listening) g_ui.binding_mod = (void *)0;
            }
        }
    }
    return cy + row_h + 3.0f;
}

/* ============================================================================
 * Customize Tab (dynamic heights + STRICT per-widget vertical clipping!)
 * ============================================================================ */
static void draw_sec_card_bg(float x, float y, float w, float h, const char *title,
                             float cy0, float cy1, float tsz, float alpha) {
    float dy0 = f_max(y, cy0);
    float dy1 = f_min(y + h, cy1);
    if (dy1 <= dy0) return;
    if (g_ui.is_mc) {
        dr_rect(x, dy0, x + w, dy1, c_alpha(g_ui.c_card, alpha));
        /* Only draw top/bottom outlines if not cut by clip */
        dr_rect(x, dy0, x + 1.0f, dy1, c_rgba(0.0f, 0.0f, 0.0f, 0.72f * alpha));
        dr_rect(x + w - 1.0f, dy0, x + w, dy1, c_rgba(0.0f, 0.0f, 0.0f, 0.72f * alpha));
        if (y >= cy0) {
            dr_rect(x, y, x + w, y + 1.0f, c_rgba(0.0f, 0.0f, 0.0f, 0.72f * alpha));
            dr_rect(x + 1.0f, y + 1.0f, x + w - 1.0f, y + 2.0f, c_rgba(1.0f, 1.0f, 1.0f, 0.12f * alpha));
        }
        if (y + h <= cy1) {
            dr_rect(x, y + h - 1.0f, x + w, y + h, c_rgba(0.0f, 0.0f, 0.0f, 0.72f * alpha));
            dr_rect(x + 1.0f, y + h - 2.0f, x + w - 1.0f, y + h - 1.0f, c_rgba(0.0f, 0.0f, 0.0f, 0.35f * alpha));
        }
    } else {
        /* If clipped vertically, draw flat rect clipped cleanly; if fully visible, rounded */
        if (g_ui.is_ink && y >= cy0 && y + h <= cy1) {
            dr_ink_box(x, y, x + w, y + h, g_ui.card_r, 0.9f, g_ui.c_card, c_ink(1.0f), alpha);
        } else if (y >= cy0 && y + h <= cy1) {
            dr_round_rect(x, y, x + w, y + h, g_ui.card_r, c_alpha(g_ui.c_card, alpha));
            dr_round_border(x, y, x + w, y + h, g_ui.card_r, 0.55f, c_rgba(1.0f, 1.0f, 1.0f, 0.06f * alpha));
        } else {
            dr_rect(x, dy0, x + w, dy1, c_alpha(g_ui.c_card, alpha));
            dr_rect(x, dy0, x + (g_ui.is_ink ? 0.9f : 0.6f), dy1, g_ui.is_ink ? c_ink(alpha) : c_rgba(1.0f, 1.0f, 1.0f, 0.06f * alpha));
            dr_rect(x + w - (g_ui.is_ink ? 0.9f : 0.6f), dy0, x + w, dy1, g_ui.is_ink ? c_ink(alpha) : c_rgba(1.0f, 1.0f, 1.0f, 0.06f * alpha));
            if (g_ui.is_ink && y >= cy0) dr_rect(x, y, x + w, y + 0.9f, c_ink(alpha));
            if (g_ui.is_ink && y + h <= cy1) dr_rect(x, y + h - 0.9f, x + w, y + h, c_ink(alpha));
        }
    }
    if (rect_in_clip(y + 4.0f, y + 14.0f, cy0, cy1)) {
        dr_text(x + 7.0f, y + 4.5f, tr(title), c_alpha(g_ui.c_accent2, alpha), tsz * 0.88f, 0);
    }
}

static void render_customize_tab(float x, float y, float w, float h, float tsz, float alpha) {
    float cy0 = y + 3.0f;
    float cy1 = y + h - 3.0f;
    float pad = 7.0f;
    float cx  = x + pad;
    float cw  = w - pad * 2.0f - 5.0f;
    float gap = 6.0f;
    int split = (cw >= 270.0f) ? 1 : 0;
    float col_w = split ? (cw - gap) * 0.5f : cw;

    float cur_y = y + 6.0f - g_ui.scroll_cur;
    float content_top = cur_y;

    /* ---- Language: first, so it can be found while reading none of the others ---- */
    float sl_h = 54.0f;
    draw_sec_card_bg(cx, cur_y, cw, sl_h, "LANGUAGE", cy0, cy1, tsz, alpha);
    {
        static const char lang_names[LANG_COUNT][16] = {
            "English", "Español", "Português", "Français", "Deutsch", "Русский", "中文", "日本語"
        };
        /* each is written in itself, which only the Minecraft font is sure to have */
        int font_id = g_ui.font_id;
        float font_k = g_ui.font_k;
        g_ui.font_id = FONT_MC_DEFAULT;
        g_ui.font_k = 0.86f;
        float bw4 = (cw - 14.0f - 9.0f) * 0.25f;
        for (int i = 0; i < LANG_COUNT; i++) {
            float bx = cx + 7.0f + (float)(i % 4) * (bw4 + 3.0f);
            float by = cur_y + 17.0f + (float)(i / 4) * 16.5f;
            if (draw_button_raw(bx, by, bw4, 13.5f, lang_names[i], g_cfg.language == i, 1, tsz * 0.80f, cy0, cy1, alpha)) {
                g_cfg.language = (uint8_t)i;
                cfg_mark_dirty();
            }
        }
        g_ui.font_id = font_id;
        g_ui.font_k = font_k;
    }
    cur_y += sl_h + 7.0f;

    /* ---- Section 1: Style, Look, Font & Presets ---- */
    float s1_h = 80.0f;
    draw_sec_card_bg(cx, cur_y, cw, s1_h, "STYLE & PRESETS", cy0, cy1, tsz, alpha);
    {
        float iy = cur_y + 17.0f;
        float iw = cw - 14.0f;
        float ix = cx + 7.0f;
        /* Row 1: menu design, then the look of the sidebar menu */
        float bw5 = (iw - 12.0f) * 0.2f;
        if (draw_button_ex(ix, iy, bw5, 14.0f, "Sidebar", g_cfg.ui_style == UI_STYLE_SIDEBAR, 1, tsz * 0.80f, cy0, cy1, alpha)) {
            g_cfg.ui_style = UI_STYLE_SIDEBAR; cfg_mark_dirty();
        }
        if (draw_button_ex(ix + bw5 + 3.0f, iy, bw5, 14.0f, "Classic", g_cfg.ui_style == UI_STYLE_CLASSIC, 1, tsz * 0.80f, cy0, cy1, alpha)) {
            g_cfg.ui_style = UI_STYLE_CLASSIC; cfg_save(g_ui.base); g_ui.click_l = 0;
        }
        static const char look_names[3][8] = { "Yorune", "MC Look", "Modern" };
        static const uint8_t look_ids[3] = { LOOK_YORUNE, LOOK_MINECRAFT, LOOK_MODERN };
        for (int i = 0; i < 3; i++) {
            if (draw_button_ex(ix + (bw5 + 3.0f) * (float)(i + 2), iy, bw5, 14.0f, look_names[i], g_cfg.panel_look == look_ids[i], 1, tsz * 0.80f, cy0, cy1, alpha)) {
                cfg_set_look(look_ids[i]); cfg_mark_dirty();
            }
        }
        iy += 17.5f;

        /* Row 2: Font selector */
        float bw3 = (iw - 6.0f) / 3.0f;
        if (draw_button_ex(ix, iy, bw3, 13.5f, "MC Font", g_cfg.font_choice == FONT_CHOICE_MC, 1, tsz * 0.82f, cy0, cy1, alpha)) {
            g_cfg.font_choice = FONT_CHOICE_MC; cfg_mark_dirty();
        }
        if (draw_button_ex(ix + bw3 + 3.0f, iy, bw3, 13.5f, "Smooth", g_cfg.font_choice == FONT_CHOICE_SMOOTH, 1, tsz * 0.82f, cy0, cy1, alpha)) {
            g_cfg.font_choice = FONT_CHOICE_SMOOTH; cfg_mark_dirty();
        }
        if (draw_button_ex(ix + (bw3 + 3.0f) * 2.0f, iy, bw3, 13.5f, "UI Font", g_cfg.font_choice == FONT_CHOICE_UI, 1, tsz * 0.82f, cy0, cy1, alpha)) {
            g_cfg.font_choice = FONT_CHOICE_UI; cfg_mark_dirty();
        }
        iy += 18.0f;

        /* Row 3: theme swatches */
        float sg = 3.5f;
        float sw = (iw - sg * (float)(PRESET_COUNT - 1)) / (float)PRESET_COUNT;
        for (int i = 0; i < PRESET_COUNT; i++) {
            float sx = ix + (float)i * (sw + sg);
            if (rect_in_clip(iy, iy + 21.0f, cy0, cy1)) {
                uint8_t sel = (g_cfg.preset_id == i);
                uint8_t hov = (g_ui.my >= cy0 && g_ui.my <= cy1) && hit(sx, iy, sx + sw, iy + 21.0f);
                color4 ac = c_rgba((float)g_presets[i].acc[0] / 255.0f, (float)g_presets[i].acc[1] / 255.0f, (float)g_presets[i].acc[2] / 255.0f, alpha);
                color4 bc = c_rgba((float)g_presets[i].base[0] / 255.0f, (float)g_presets[i].base[1] / 255.0f, (float)g_presets[i].base[2] / 255.0f, alpha);
                /* On paper only the accent changes, so show it on paper there too. */
                if (g_ui.is_ink) bc = c_alpha(g_ui.c_bg, alpha);
                color4 nc = (bc.r > 0.5f) ? c_ink(sel ? 1.0f : 0.80f) : (sel ? c_rgba(1.0f, 1.0f, 1.0f, 1.0f) : c_rgba(0.78f, 0.80f, 0.84f, 1.0f));
                if (g_ui.is_ink) {
                    dr_ink_box(sx, iy, sx + sw, iy + 21.0f, g_ui.ctrl_r, sel ? 1.6f : 0.8f, hov ? g_ui.c_card_hover : bc, c_ink(1.0f), alpha);
                    dr_round_rect(sx + 3.5f, iy + 3.5f, sx + sw - 3.5f, iy + 8.0f, 1.8f, ac);
                } else if (g_ui.is_mc) {
                    dr_mc_bevel_box(sx, iy, sx + sw, iy + 21.0f, bc,
                                    c_rgba(1.0f, 1.0f, 1.0f, 0.16f), c_rgba(0.0f, 0.0f, 0.0f, 0.45f),
                                    sel ? ac : (hov ? c_rgba(1.0f, 1.0f, 1.0f, 0.72f) : c_rgba(0.0f, 0.0f, 0.0f, 0.85f)), alpha);
                    dr_rect(sx + 3.0f, iy + 3.0f, sx + sw - 3.0f, iy + 7.5f, ac);
                } else {
                    dr_round_rect(sx, iy, sx + sw, iy + 21.0f, g_ui.ctrl_r, bc);
                    dr_round_rect(sx + 3.0f, iy + 3.0f, sx + sw - 3.0f, iy + 7.5f, 1.8f, ac);
                    if (sel || hov) {
                        dr_round_border(sx, iy, sx + sw, iy + 21.0f, g_ui.ctrl_r, sel ? 1.0f : 0.6f,
                                        sel ? ac : c_rgba(1.0f, 1.0f, 1.0f, 0.28f * alpha));
                    }
                }
                if (sw >= 36.0f) {
                    float nsz = tsz * 0.68f;
                    dr_text_clipped(sx + 2.5f, iy + 10.0f, sw - 5.0f, g_presets[i].name,
                                    c_alpha(nc, alpha), nsz);
                } else {
                    char sn[3] = { g_presets[i].name[0], g_presets[i].name[1], '\0' };
                    float tw = dr_text_w(sn, tsz * 0.70f);
                    dr_text(sx + (sw - tw) * 0.5f, iy + 9.5f, sn, c_alpha(nc, alpha), tsz * 0.70f, 0);
                }
                if (hov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
                    g_ui.click_l = 0;
                    cfg_apply_preset((uint8_t)i);
                    cfg_mark_dirty();
                    toast_set(g_presets[i].name);
                }
            }
        }
    }
    cur_y += s1_h + 7.0f;

    /* ---- Section 2 (Colors) & Section 3 (Layout) — exact computed heights! ---- */
    float s2_h = 17.0f + 12.0f + 17.0f + (18.0f * 8.0f) + 6.0f;      /* 196 */
    float s3_h = 17.0f + 17.0f * 7.0f + 18.0f * 2.0f + 8.0f;         /* 180 */
    float pair_h = split ? f_max(s2_h, s3_h) : s2_h;
    float s2_y = cur_y;
    float s3_x = split ? (cx + col_w + gap) : cx;
    float s3_y = split ? cur_y : (cur_y + s2_h + 7.0f);
    float s2_draw_h = split ? pair_h : s2_h;
    float s3_draw_h = split ? pair_h : s3_h;

    draw_sec_card_bg(cx, s2_y, col_w, s2_draw_h, "COLORS & GLASS", cy0, cy1, tsz, alpha);
    {
        float iy = s2_y + 17.0f;
        float iw = col_w - 14.0f;
        float ix = cx + 7.0f;
        if (rect_in_clip(iy, iy + 8.0f, cy0, cy1)) {
            if (g_ui.is_mc) dr_mc_slot(ix, iy, ix + iw, iy + 8.0f, c_rgba(0, 0, 0, 0.4f), alpha);
            else dr_round_rect(ix, iy, ix + iw, iy + 8.0f, 3.0f, c_rgba(0, 0, 0, 0.30f * alpha));
            dr_rect_grad_h(ix + 1.0f, iy + 1.0f, ix + iw - 1.0f, iy + 7.0f,
                           c_alpha(g_ui.c_accent, alpha), c_alpha((g_ui.is_ink && g_cfg.accent_mode == ACCENT_SOLID) ? g_ui.c_accent : g_ui.c_accent2, alpha));
        }
        iy += 12.0f;

        float bw3 = (iw - 6.0f) / 3.0f;
        if (draw_button_ex(ix, iy, bw3, 13.5f, "Solid", g_cfg.accent_mode == ACCENT_SOLID, 1, tsz * 0.78f, cy0, cy1, alpha)) {
            g_cfg.accent_mode = ACCENT_SOLID; cfg_mark_dirty();
        }
        if (draw_button_ex(ix + bw3 + 3.0f, iy, bw3, 13.5f, "Grad", g_cfg.accent_mode == ACCENT_GRADIENT, 1, tsz * 0.78f, cy0, cy1, alpha)) {
            g_cfg.accent_mode = ACCENT_GRADIENT; cfg_mark_dirty();
        }
        if (draw_button_ex(ix + (bw3 + 3.0f) * 2.0f, iy, bw3, 13.5f, "Wave", g_cfg.accent_mode == ACCENT_RAINBOW, 1, tsz * 0.78f, cy0, cy1, alpha)) {
            g_cfg.accent_mode = ACCENT_RAINBOW; cfg_mark_dirty();
        }
        iy += 17.0f;

        /* Paper stays light and the dark looks stay dark, so text is always readable. */
        float base_lo = g_ui.is_ink ? 180.0f : 0.0f, base_span = g_ui.is_ink ? 75.0f : 90.0f;
        char vb[16]; float nn;
        fmt_uint(vb, 0, sizeof(vb), g_cfg.accent_rgb[0]);
        if (draw_cfg_slider_row(ix - 3.0f, iy, iw + 6.0f, 17.0f, "Accent R", vb, (float)g_cfg.accent_rgb[0] / 255.0f, DRAG_CFG_ACC_R, &nn, tsz * 0.84f, cy0, cy1, alpha))
            g_cfg.accent_rgb[0] = (uint8_t)i_clamp(i_round(nn * 255.0f), 0, 255);
        iy += 18.0f;
        fmt_uint(vb, 0, sizeof(vb), g_cfg.accent_rgb[1]);
        if (draw_cfg_slider_row(ix - 3.0f, iy, iw + 6.0f, 17.0f, "Accent G", vb, (float)g_cfg.accent_rgb[1] / 255.0f, DRAG_CFG_ACC_G, &nn, tsz * 0.84f, cy0, cy1, alpha))
            g_cfg.accent_rgb[1] = (uint8_t)i_clamp(i_round(nn * 255.0f), 0, 255);
        iy += 18.0f;
        fmt_uint(vb, 0, sizeof(vb), g_cfg.accent_rgb[2]);
        if (draw_cfg_slider_row(ix - 3.0f, iy, iw + 6.0f, 17.0f, "Accent B", vb, (float)g_cfg.accent_rgb[2] / 255.0f, DRAG_CFG_ACC_B, &nn, tsz * 0.84f, cy0, cy1, alpha))
            g_cfg.accent_rgb[2] = (uint8_t)i_clamp(i_round(nn * 255.0f), 0, 255);
        iy += 18.0f;
        fmt_uint(vb, 0, sizeof(vb), g_cfg.base_rgb[0]);
        if (draw_cfg_slider_row(ix - 3.0f, iy, iw + 6.0f, 17.0f, "Base R", vb, ((float)g_cfg.base_rgb[0] - base_lo) / base_span, DRAG_CFG_BASE_R, &nn, tsz * 0.84f, cy0, cy1, alpha))
            g_cfg.base_rgb[0] = (uint8_t)i_clamp(i_round(base_lo + nn * base_span), 0, 255);
        iy += 18.0f;
        fmt_uint(vb, 0, sizeof(vb), g_cfg.base_rgb[1]);
        if (draw_cfg_slider_row(ix - 3.0f, iy, iw + 6.0f, 17.0f, "Base G", vb, ((float)g_cfg.base_rgb[1] - base_lo) / base_span, DRAG_CFG_BASE_G, &nn, tsz * 0.84f, cy0, cy1, alpha))
            g_cfg.base_rgb[1] = (uint8_t)i_clamp(i_round(base_lo + nn * base_span), 0, 255);
        iy += 18.0f;
        fmt_uint(vb, 0, sizeof(vb), g_cfg.base_rgb[2]);
        if (draw_cfg_slider_row(ix - 3.0f, iy, iw + 6.0f, 17.0f, "Base B", vb, ((float)g_cfg.base_rgb[2] - base_lo) / base_span, DRAG_CFG_BASE_B, &nn, tsz * 0.84f, cy0, cy1, alpha))
            g_cfg.base_rgb[2] = (uint8_t)i_clamp(i_round(base_lo + nn * base_span), 0, 255);
        iy += 18.0f;
        fmt_float2(vb, 0, sizeof(vb), g_cfg.panel_opacity);
        if (draw_cfg_slider_row(ix - 3.0f, iy, iw + 6.0f, 17.0f, "Opacity", vb, (g_cfg.panel_opacity - 0.50f) / 0.50f, DRAG_CFG_OPACITY, &nn, tsz * 0.84f, cy0, cy1, alpha))
            g_cfg.panel_opacity = f_clamp(0.50f + nn * 0.50f, 0.50f, 1.0f);
        iy += 18.0f;
        fmt_float2(vb, 0, sizeof(vb), g_cfg.backdrop_dim);
        if (draw_cfg_slider_row(ix - 3.0f, iy, iw + 6.0f, 17.0f, "BG Dim", vb, g_cfg.backdrop_dim / 0.75f, DRAG_CFG_DIM, &nn, tsz * 0.84f, cy0, cy1, alpha))
            g_cfg.backdrop_dim = f_clamp(nn * 0.75f, 0.0f, 0.75f);
    }

    draw_sec_card_bg(s3_x, s3_y, col_w, s3_draw_h, "LAYOUT & STYLE", cy0, cy1, tsz, alpha);
    {
        float iy = s3_y + 17.0f;
        float iw = col_w - 14.0f;
        float ix = s3_x + 7.0f;
        float bw2 = (iw - 3.0f) * 0.5f;
        float bw3 = (iw - 6.0f) / 3.0f;

        if (draw_button_ex(ix, iy, bw2, 13.5f, "Left Bar", g_cfg.sidebar_side == SIDE_LEFT, 1, tsz * 0.80f, cy0, cy1, alpha)) { g_cfg.sidebar_side = SIDE_LEFT; cfg_mark_dirty(); }
        if (draw_button_ex(ix + bw2 + 3.0f, iy, bw2, 13.5f, "Right Bar", g_cfg.sidebar_side == SIDE_RIGHT, 1, tsz * 0.80f, cy0, cy1, alpha)) { g_cfg.sidebar_side = SIDE_RIGHT; cfg_mark_dirty(); }
        iy += 17.0f;

        if (draw_button_ex(ix, iy, bw3, 13.5f, "1 Col", g_cfg.columns == 1, 1, tsz * 0.78f, cy0, cy1, alpha)) { g_cfg.columns = 1; cfg_mark_dirty(); }
        if (draw_button_ex(ix + bw3 + 3.0f, iy, bw3, 13.5f, "2 Col", g_cfg.columns == 2, 1, tsz * 0.78f, cy0, cy1, alpha)) { g_cfg.columns = 2; cfg_mark_dirty(); }
        if (draw_button_ex(ix + (bw3 + 3.0f) * 2.0f, iy, bw3, 13.5f, "3 Col", g_cfg.columns == 3, 1, tsz * 0.78f, cy0, cy1, alpha)) { g_cfg.columns = 3; cfg_mark_dirty(); }
        iy += 17.0f;

        if (draw_button_ex(ix, iy, bw2, 13.5f, "Inspector", g_cfg.settings_view == SETTINGS_INSPECTOR, 1, tsz * 0.78f, cy0, cy1, alpha)) { g_cfg.settings_view = SETTINGS_INSPECTOR; cfg_mark_dirty(); }
        if (draw_button_ex(ix + bw2 + 3.0f, iy, bw2, 13.5f, "Inline", g_cfg.settings_view == SETTINGS_INLINE, 1, tsz * 0.78f, cy0, cy1, alpha)) { g_cfg.settings_view = SETTINGS_INLINE; cfg_mark_dirty(); }
        iy += 17.0f;

        if (draw_button_ex(ix, iy, bw2, 13.5f, "Cozy", g_cfg.density == DENSITY_COZY, 1, tsz * 0.78f, cy0, cy1, alpha)) { g_cfg.density = DENSITY_COZY; cfg_mark_dirty(); }
        if (draw_button_ex(ix + bw2 + 3.0f, iy, bw2, 13.5f, "Compact", g_cfg.density == DENSITY_COMPACT, 1, tsz * 0.78f, cy0, cy1, alpha)) { g_cfg.density = DENSITY_COMPACT; cfg_mark_dirty(); }
        iy += 17.0f;

        if (draw_button_ex(ix, iy, bw3, 13.5f, "Round", g_cfg.corner_style == CORNER_ROUNDED, 1, tsz * 0.76f, cy0, cy1, alpha)) { g_cfg.corner_style = CORNER_ROUNDED; if (g_ui.is_mc) g_cfg.panel_look = LOOK_MODERN; cfg_mark_dirty(); }
        if (draw_button_ex(ix + bw3 + 3.0f, iy, bw3, 13.5f, "Soft", g_cfg.corner_style == CORNER_SOFT, 1, tsz * 0.76f, cy0, cy1, alpha)) { g_cfg.corner_style = CORNER_SOFT; if (g_ui.is_mc) g_cfg.panel_look = LOOK_MODERN; cfg_mark_dirty(); }
        if (draw_button_ex(ix + (bw3 + 3.0f) * 2.0f, iy, bw3, 13.5f, "Sharp", g_cfg.corner_style == CORNER_SHARP, 1, tsz * 0.76f, cy0, cy1, alpha)) { g_cfg.corner_style = CORNER_SHARP; cfg_mark_dirty(); }
        iy += 17.0f;

        if (draw_button_ex(ix, iy, bw3, 13.5f, "Switch", g_cfg.toggle_style == TOGGLE_PILL, 1, tsz * 0.76f, cy0, cy1, alpha)) { g_cfg.toggle_style = TOGGLE_PILL; cfg_mark_dirty(); }
        if (draw_button_ex(ix + bw3 + 3.0f, iy, bw3, 13.5f, "Dot", g_cfg.toggle_style == TOGGLE_DOT, 1, tsz * 0.76f, cy0, cy1, alpha)) { g_cfg.toggle_style = TOGGLE_DOT; cfg_mark_dirty(); }
        if (draw_button_ex(ix + (bw3 + 3.0f) * 2.0f, iy, bw3, 13.5f, "Rim", g_cfg.toggle_style == TOGGLE_BORDER, 1, tsz * 0.76f, cy0, cy1, alpha)) { g_cfg.toggle_style = TOGGLE_BORDER; cfg_mark_dirty(); }
        iy += 17.0f;

        if (draw_button_ex(ix, iy, bw3, 13.5f, "Accent", g_cfg.border_style == BORDER_GLOW, 1, tsz * 0.76f, cy0, cy1, alpha)) { g_cfg.border_style = BORDER_GLOW; cfg_mark_dirty(); }
        if (draw_button_ex(ix + bw3 + 3.0f, iy, bw3, 13.5f, "Line", g_cfg.border_style == BORDER_OUTLINE, 1, tsz * 0.76f, cy0, cy1, alpha)) { g_cfg.border_style = BORDER_OUTLINE; cfg_mark_dirty(); }
        if (draw_button_ex(ix + (bw3 + 3.0f) * 2.0f, iy, bw3, 13.5f, "Flat", g_cfg.border_style == BORDER_FLAT, 1, tsz * 0.76f, cy0, cy1, alpha)) { g_cfg.border_style = BORDER_FLAT; cfg_mark_dirty(); }
        iy += 18.0f;

        char vb[16]; float nn;
        fmt_uint(vb, 0, sizeof(vb), (uint32_t)i_round(g_cfg.sidebar_width));
        if (draw_cfg_slider_row(ix - 3.0f, iy, iw + 6.0f, 17.0f, "Sidebar W", vb, (g_cfg.sidebar_width - 88.0f) / 56.0f, DRAG_CFG_SB_W, &nn, tsz * 0.84f, cy0, cy1, alpha))
            g_cfg.sidebar_width = f_clamp(88.0f + nn * 56.0f, 88.0f, 144.0f);
        iy += 18.0f;
        fmt_float2(vb, 0, sizeof(vb), g_cfg.text_scale);
        if (draw_cfg_slider_row(ix - 3.0f, iy, iw + 6.0f, 17.0f, "Text Scale", vb, (g_cfg.text_scale - 0.78f) / 0.37f, DRAG_CFG_SCALE, &nn, tsz * 0.84f, cy0, cy1, alpha))
            g_cfg.text_scale = f_clamp(0.78f + nn * 0.37f, 0.78f, 1.15f);
    }

    cur_y = split ? (s2_y + pair_h + 7.0f) : (s3_y + s3_h + 7.0f);

    /* ---- Section 4: Options & Actions (exact dynamic height, never overflows!) ---- */
    float row_step = 15.0f;
    float s4_h = split ? (17.0f + row_step * 3.0f + 22.0f) : (17.0f + row_step * 8.0f + 22.0f);
    draw_sec_card_bg(cx, cur_y, cw, s4_h, "OPTIONS & ACTIONS", cy0, cy1, tsz, alpha);
    {
        float iy = cur_y + 17.0f;
        float tw = split ? ((cw - 22.0f) / 3.0f) : (cw - 14.0f);
        static const char opt_names[8][12] = {
            "Tooltips", "Keybinds", "Tab Counts", "Search Bar", "Global Find", "Animations", "Mascot", "Title Art"
        };
        uint8_t show_mascot = !g_cfg.hide_mascot, title_art = !g_cfg.plain_title;
        uint8_t *opt_ptrs[8] = {
            &g_cfg.show_tooltips, &g_cfg.show_keybinds, &g_cfg.show_tab_counts,
            &g_cfg.show_search_bar, &g_cfg.search_all_tabs, &g_cfg.animations, &show_mascot, &title_art
        };
        for (int i = 0; i < 8; i++) {
            float ox = split ? (cx + 7.0f + (float)(i % 3) * (tw + 4.0f)) : (cx + 7.0f);
            float oy = split ? (iy + (float)(i / 3) * row_step) : (iy + (float)i * row_step);
            if (draw_cfg_toggle_row(ox, oy, tw, 13.5f, opt_names[i], *opt_ptrs[i], tsz * 0.80f, cy0, cy1, alpha)) {
                *opt_ptrs[i] ^= 1u;
                g_cfg.hide_mascot = !show_mascot;
                g_cfg.plain_title = !title_art;
                if (i == 0) {
                    uint8_t *cg = (uint8_t *)mod_get_clickgui(g_ui.base);
                    if (cg) cg[0x61] = g_cfg.show_tooltips ? 1u : 0u;
                }
                cfg_mark_dirty();
            }
        }
        float aby = cur_y + s4_h - 19.0f;
        float abw = (cw - 22.0f) / 3.0f;
        if (draw_button_ex(cx + 7.0f, aby, abw, 13.5f, "Save Now", 1, 1, tsz * 0.80f, cy0, cy1, alpha)) {
            cfg_save(g_ui.base); toast_set("Saved!");
        }
        if (draw_button_ex(cx + 11.0f + abw, aby, abw, 13.5f, "Reset Layout", 0, 0, tsz * 0.80f, cy0, cy1, alpha)) {
            cfg_reset_layout(); cfg_mark_dirty(); toast_set("Layout reset");
        }
        if (draw_button_ex(cx + 15.0f + abw * 2.0f, aby, abw, 13.5f, "Reset Theme", 0, 0, tsz * 0.80f, cy0, cy1, alpha)) {
            cfg_reset_theme(); cfg_mark_dirty(); toast_set("Theme reset");
        }
    }
    cur_y += s4_h + 10.0f;

    float content_h = cur_y - content_top;
    float max_scroll = f_max(0.0f, content_h - (h - 6.0f));
    if (hit(x, y, x + w, y + h) && g_ui.wheel_delta != 0) {
        g_ui.scroll_target = f_clamp(g_ui.scroll_target + (float)g_ui.wheel_delta * 26.0f, 0.0f, max_scroll);
        g_ui.wheel_delta = 0;
    }
    g_ui.scroll_target = f_clamp(g_ui.scroll_target, 0.0f, max_scroll);
    if (g_cfg.animations) g_ui.scroll_cur = f_lerp(g_ui.scroll_cur, g_ui.scroll_target, f_clamp(g_ui.dt * 16.0f, 0.0f, 1.0f));
    else g_ui.scroll_cur = g_ui.scroll_target;

    if (max_scroll > 1.0f) {
        float tx = x + w - 5.0f, ty = y + 5.0f, th = h - 10.0f;
        float bh = f_max(18.0f, th * (h / content_h));
        float by = ty + (th - bh) * (g_ui.scroll_cur / max_scroll);
        if (g_ui.is_mc) {
            dr_mc_slot(tx - 1.0f, ty, tx + 4.0f, ty + th, c_rgba(0.08f, 0.08f, 0.10f, 0.90f), alpha);
            dr_mc_bevel_box(tx, by, tx + 3.0f, by + bh, c_rgba(0.75f, 0.77f, 0.80f, 0.95f),
                            c_rgba(1.0f, 1.0f, 1.0f, 0.45f), c_rgba(0.0f, 0.0f, 0.0f, 0.45f),
                            c_rgba(0.0f, 0.0f, 0.0f, 0.70f), alpha);
        } else {
            dr_round_rect(tx, ty, tx + 2.8f, ty + th, 1.4f, c_wash(0.07f * alpha));
            dr_round_rect(tx, by, tx + 2.8f, by + bh, 1.4f, c_alpha(g_ui.c_accent, 0.80f * alpha));
        }
    }
}

static int32_t parse_int(const char *s);
#include "itemmenu_26_71.h"

/* The Seed tab lies in a place of its own (seedmenu_26_71.h, build_menu.sh). It draws with these. */
#include "seedmenu_26_71.h"
#if !defined(SEED_APART) && !defined(SEED_PAGE)                               /* tests that are about something else */
void seed_page(SeedUi *u, float x, float y, float w, float h, float tsz, float alpha) { (void)u; (void)x; (void)y; (void)w; (void)h; (void)tsz; (void)alpha; }
void build_page(SeedUi *u, float x, float y, float w, float h, float tsz, float alpha) { (void)u; (void)x; (void)y; (void)w; (void)h; (void)tsz; (void)alpha; }
#endif
static color4 sd_c(const SeedColor *c) { return c_rgba(c->r, c->g, c->b, c->a); }
static SeedColor sd_of(color4 c) { SeedColor s = { c.r, c.g, c.b, c.a }; return s; }
static void sd_rect(float x0, float y0, float x1, float y1, const SeedColor *c) { dr_rect(x0, y0, x1, y1, sd_c(c)); }
static void sd_box(float x, float y, float w, float h, int state, float alpha) {
    if (g_ui.is_mc) {
        dr_mc_slot(x, y, x + w, y + h, state == 2 ? c_lerp(g_ui.c_surface, g_ui.c_accent, 0.45f) : g_ui.c_surface, alpha);
        if (state == 1) dr_rect_outline(x, y, x + w, y + h, 0.8f, c_alpha(g_ui.c_text, 0.6f * alpha));
    } else dr_round_rect(x, y, x + w, y + h, 3.0f, state == 2 ? c_alpha(g_ui.c_accent, (g_ui.is_ink ? 0.85f : 0.40f) * alpha) : c_wash((state ? 0.13f : 0.05f) * alpha));
}
static void sd_say(float x, float y, float room, const char *s, const SeedColor *c, float size) { dr_text_clipped(x, y, room, s, sd_c(c), fit_sz(s, room, size)); }
static float sd_wide(const char *s, float size) { return dr_text_w(s, size); }
static float sd_high(float size) { return dr_font_h(size); }
static int sd_button(float x, float y, float w, float h, const char *s, int on, float size, float y0, float y1, float alpha) { return draw_button_ex(x, y, w, h, s, (uint8_t)on, 1, size, y0, y1, alpha); }
static void sd_tip(const char *s) { g_ui.hover_tooltip = s; }
static int64_t sd_now(void) { return get_now_ms(g_ui.base); }
/* An item of the game's list by its name; found once, then remembered. */
static const uint8_t *sd_entry(const char *name) {
    static struct { char name[34]; int at; const uint8_t *list; } seen[64];
    uint32_t h = 5381;
    for (const char *s = name; *s; s++) h = h * 33 + (uint8_t)*s;
    h &= 63;
    if (seen[h].list != g_items.list || str_cmp_ci(seen[h].name, name) != 0) {
        seen[h].list = g_items.list; seen[h].at = -1;
        str_copy(seen[h].name, sizeof(seen[h].name), name);
        for (int i = 0; i < g_items.total; i++) {
            uint8_t *item = im_item(g_items.list + (uint32_t)i * IM_ITEM_SIZE);
            if (item && str_cmp_ci(std_str_cstr((const MsvcStdString *)(item + 0xD8)), name) == 0) { seen[h].at = i; break; }
        }
    }
    return seen[h].at < 0 ? (const uint8_t *)0 : g_items.list + (uint32_t)seen[h].at * IM_ITEM_SIZE;
}
static void sd_item(const char *name, float x, float y, float alpha) {
    const uint8_t *e = alpha > 0.5f ? sd_entry(name) : (const uint8_t *)0;
    if (e) { dr_layer_break(); im_icon(e, x, y, 0.95f, 0); }
}
static int sd_label(const char *name, char *out, int cap) { const uint8_t *e = sd_entry(name); if (e) im_name(e, out, (uint64_t)cap); return e != 0; }
static void sd_give(const char *name, int count) {
    const uint8_t *e = sd_entry(name);
    if (!e) return;
    if (g_items.gifts < IM_GIFTS) { g_items.gift[g_items.gifts].at = (int)((e - g_items.list) / IM_ITEM_SIZE); g_items.gift[g_items.gifts++].count = count > 1728 ? 1728 : count; }
}
static void render_seed_tab(float x, float y, float w, float h, float tsz, float alpha, int build) {
    static SeedUi u;
    u.mx = g_ui.mx; u.my = g_ui.my; u.dt = g_cfg.animations ? g_ui.dt : 1.0f; u.wheel = g_ui.wheel_delta;
    u.click = g_ui.click_l; u.mc = g_ui.is_mc; u.ink = g_ui.is_ink; u.busy = g_ui.drag_kind != DRAG_NONE;
    u.text = sd_of(g_ui.c_text); u.dim = sd_of(g_ui.c_text_dim); u.muted = sd_of(g_ui.c_text_muted); u.accent = sd_of(g_ui.c_accent); u.line = sd_of(g_ui.c_divider);
    u.rect = sd_rect; u.box = sd_box; u.say = sd_say; u.wide = sd_wide; u.high = sd_high; u.button = sd_button; u.bar = im_scrollbar;
    u.tr = tr; u.tip = sd_tip; u.toast = toast_set; u.now = sd_now;
    if (build) {
        uint8_t *me = im_player();
        uint8_t known = me && im_refresh(me);
        u.item = known ? sd_item : 0; u.label = known ? sd_label : 0; u.give = known && im_own_world() ? sd_give : 0;
        build_page(&u, x, y, w, h, tsz, alpha);
    } else seed_page(&u, x, y, w, h, tsz, alpha);
    g_ui.wheel_delta = u.wheel;
    if (!u.click) g_ui.click_l = 0;
}
#include "reload_26_71.h"

/* tests: what the tab holds, or draw it */
void *cgui_items_view(int what) {
    if (what) render_items_tab(100.0f, 40.0f, 370.0f, 240.0f, 0.86f, 1.0f);
    return &g_items;
}

static uint8_t  g_tm_open;          /* 1 = full Yorune menu open on top of the main menu */
static int64_t  g_title_seen_ms;    /* timestamp of the last start_screen draw (survives toast_screen) */

/* ============================================================================
 * Main Sidebar ClickGUI Renderer (Layered so chrome always stays crisp!)
 * ============================================================================ */
static void render_sidebar_ui(uint8_t *base) {
    uint8_t *ci = *(uint8_t **)(base + RVA_CLIENT_INSTANCE);
    if (!ci) return;
    uint8_t *gd = *(uint8_t **)(ci + OFF_CI_GUI_DATA);
    if (!gd) return;

    float real_w = *(float *)(gd + OFF_GD_WIN_SIZE_REAL);
    float real_h = *(float *)(gd + OFF_GD_WIN_SIZE_REAL + 4);
    float sw     = *(float *)(gd + OFF_GD_WIN_SIZE);
    float sh     = *(float *)(gd + OFF_GD_WIN_SIZE + 4);
    if (sw <= 10.0f || sh <= 10.0f) return;

    float raw_mx = *(float *)(ci + OFF_CI_CURSOR_POS);
    float raw_my = *(float *)(ci + OFF_CI_CURSOR_POS + 4);
    g_ui.mx = (real_w > 1.0f) ? (raw_mx * sw / real_w) : raw_mx;
    g_ui.my = (real_h > 1.0f) ? (raw_my * sh / real_h) : raw_my;
    g_ui.win_sw = sw;
    g_ui.win_sh = sh;
    g_ui.hover_tooltip = (const char *)0;

    uint8_t mascot = (g_cfg.panel_look == LOOK_YORUNE && !g_cfg.hide_mascot);
    g_ui.px = (real_w > 1.0f) ? (sw / real_w) : 0.33f;
    if (g_cfg.win_w < 240.0f || g_cfg.win_h < 180.0f) {
        /* Leave a compact corner on the right for her without crowding the menu. */
        g_cfg.win_w = mascot ? f_clamp(sw * 0.77f, 350.0f, 640.0f) : f_clamp(sw * 0.78f, 400.0f, 640.0f);
        g_cfg.win_h = f_clamp(sh * 0.80f, 240.0f, 395.0f);
    }
    g_cfg.win_w = f_clamp(g_cfg.win_w, f_min(350.0f, sw - 12.0f), sw - 12.0f);
    g_cfg.win_h = f_clamp(g_cfg.win_h, f_min(215.0f, sh - 12.0f), sh - 12.0f);
    if (g_cfg.win_x < 0.0f || g_cfg.win_y < 0.0f) {
        g_cfg.win_x = mascot ? (sw * 0.03f) : ((sw - g_cfg.win_w) * 0.5f);
        g_cfg.win_y = (sh - g_cfg.win_h) * 0.5f;
    }

    if (g_ui.drag_kind == DRAG_WIN_MOVE) {
        if (g_ui.down_l) {
            g_cfg.win_x = g_ui.mx - g_ui.drag_off_x;
            g_cfg.win_y = g_ui.my - g_ui.drag_off_y;
        } else { g_ui.drag_kind = DRAG_NONE; cfg_mark_dirty(); }
    } else if (g_ui.drag_kind == DRAG_WIN_RESIZE) {
        if (g_ui.down_l) {
            g_cfg.win_w = f_clamp(g_ui.mx - g_cfg.win_x + g_ui.drag_off_x, f_min(350.0f, sw - 12.0f), sw - 12.0f);
            g_cfg.win_h = f_clamp(g_ui.my - g_cfg.win_y + g_ui.drag_off_y, f_min(215.0f, sh - 12.0f), sh - 12.0f);
        } else { g_ui.drag_kind = DRAG_NONE; cfg_mark_dirty(); }
    }
    g_cfg.win_x = f_clamp(g_cfg.win_x, 4.0f, f_max(4.0f, sw - g_cfg.win_w - 4.0f));
    g_cfg.win_y = f_clamp(g_cfg.win_y, 4.0f, f_max(4.0f, sh - g_cfg.win_h - 4.0f));

    if (g_cfg.animations) g_ui.open_anim = f_min(1.0f, g_ui.open_anim + g_ui.dt * 8.0f);
    else g_ui.open_anim = 1.0f;
    float alpha = g_ui.open_anim;
    if (g_ui.save_toast_t > 0.0f) g_ui.save_toast_t = f_max(0.0f, g_ui.save_toast_t - g_ui.dt);

    compute_theme_colors();
    collect_all_modules(base);

    int tab_counts[TAB_COUNT];
    int tab_on_counts[TAB_COUNT];
    mem_zero(tab_counts, sizeof(tab_counts));
    mem_zero(tab_on_counts, sizeof(tab_on_counts));
    for (int i = 0; i < g_ui.mod_count; i++) {
        int c = g_ui.mods[i].cat;
        uint8_t on = mod_is_enabled(g_ui.mods[i].mod);
        if (c >= 0 && c <= 6) { tab_counts[c]++; if (on) tab_on_counts[c]++; }
        if (on) tab_counts[TAB_ENABLED]++;
        if (fav_has(g_ui.mods[i].hash)) tab_counts[TAB_FAVORITES]++;
    }
    tab_counts[TAB_ITEMS] = g_items.total;

    float wx = g_cfg.win_x, wy = g_cfg.win_y, ww = g_cfg.win_w, wh = g_cfg.win_h;
    float sb_w = f_clamp(g_cfg.sidebar_width, 88.0f, f_min(144.0f, ww * 0.34f));
    float hdr_h = 28.0f, ftr_h = 17.0f;
    float tsz = 0.86f * g_cfg.text_scale;
    float fh = dr_font_h(tsz);

    uint8_t sb_left = (g_cfg.sidebar_side == SIDE_LEFT);
    float sb_x   = sb_left ? wx : (wx + ww - sb_w);
    float main_x = sb_left ? (wx + sb_w) : wx;
    float main_w = ww - sb_w;
    float body_y = wy + hdr_h;
    float body_h = wh - hdr_h - ftr_h;

    /* ---- Layer 0: Backdrop + Shell + Sidebar + Main Content ---- */
    if (g_cfg.backdrop_dim > 0.005f) {
        dr_rect(0.0f, 0.0f, sw, sh, c_rgba(0.0f, 0.0f, 0.0f, g_cfg.backdrop_dim * alpha));
    }
    if (mascot) {
        /* Compact companion in the bottom-right corner so she doesn't crowd gameplay or the menu. */
        float mh = sh * 0.40f, k = mh / ART_HOOD_H, mw = ART_HOOD_W * k;
        float ax = sw - mw - sw * 0.01f;
        g_ui.open_secs += g_ui.dt;
        uint8_t over = hit(ax + mw * 0.15f, sh - mh, ax + mw, sh) && !hit(wx, wy, wx + ww, wy + wh);
        uint8_t wave = over || g_ui.open_secs < 1.6f;
        if (g_cfg.animations) g_ui.wave_t = f_clamp(g_ui.wave_t + (wave ? g_ui.dt : -g_ui.dt) * 4.5f, 0.0f, 1.0f);
        else g_ui.wave_t = wave ? 1.0f : 0.0f;
        float ay = sh - mh + 4.0f - f_sin(g_ui.wave_t * 3.14159265f) * 4.0f + (1.0f - alpha) * 20.0f;
        if (wave) DR_ART(wave, ART_WAVE_SHAPES, ax, ay, k, alpha);
        else      DR_ART(hood, ART_HOOD_SHAPES, ax, ay, k, alpha);
    }
    dr_shadow(wx, wy, wx + ww, wy + wh, g_ui.corner_r, (g_ui.is_ink ? 1.0f : 0.72f) * alpha);

    if (g_ui.is_ink) {
        if (g_cfg.border_style != BORDER_FLAT) dr_round_rect(wx - 1.2f, wy - 1.2f, wx + ww + 1.2f, wy + wh + 1.2f, g_ui.corner_r + 1.2f, c_alpha(g_ui.c_border, alpha));
        dr_round_rect(wx, wy, wx + ww, wy + wh, g_ui.corner_r, c_alpha(g_ui.c_bg, alpha));
        dr_round_rect_side(sb_x, wy, sb_x + sb_w, wy + wh, g_ui.corner_r, sb_left, c_alpha(g_ui.c_sidebar, alpha));
    } else if (g_ui.is_mc) {
        dr_mc_bevel_box(wx, wy, wx + ww, wy + wh, g_ui.c_bg,
                        g_ui.c_bevel_hi, g_ui.c_bevel_lo, c_rgba(0.0f, 0.0f, 0.0f, 0.96f), alpha);
        dr_rect(sb_x + 2.0f, wy + 2.0f, sb_x + sb_w - (sb_left ? 0.0f : 2.0f), wy + wh - 2.0f, c_alpha(g_ui.c_sidebar, alpha));
        dr_rect(main_x + (sb_left ? 0.0f : 2.0f), wy + 2.0f, main_x + main_w - (sb_left ? 2.0f : 0.0f), wy + hdr_h, c_alpha(g_ui.c_header, alpha));
        dr_rect(main_x + (sb_left ? 0.0f : 2.0f), wy + wh - ftr_h, main_x + main_w - (sb_left ? 2.0f : 0.0f), wy + wh - 2.0f, c_alpha(g_ui.c_header, alpha));
        /* Accent strip under top edge */
        dr_rect_grad_h(wx + 2.0f, wy + 2.0f, wx + ww - 2.0f, wy + 3.5f,
                       c_alpha(g_ui.c_accent, 0.90f * alpha), c_alpha(g_ui.c_accent2, 0.90f * alpha));
    } else {
        dr_round_rect(wx, wy, wx + ww, wy + wh, g_ui.corner_r, c_alpha(g_ui.c_bg, alpha));
        dr_round_rect_side(sb_x, wy, sb_x + sb_w, wy + wh, g_ui.corner_r, sb_left, c_alpha(g_ui.c_sidebar, alpha));
        dr_rect_grad_h(wx + g_ui.corner_r, wy, wx + ww - g_ui.corner_r, wy + 1.5f,
                       c_alpha(g_ui.c_accent, 0.88f * alpha), c_alpha(g_ui.c_accent2, 0.88f * alpha));
    }

    float div_x = sb_left ? (wx + sb_w) : (wx + main_w);
    if (g_ui.is_ink) dr_rect(div_x, wy, div_x + 1.0f, wy + wh, c_ink(alpha));
    else dr_rect(div_x, wy + 2.0f, div_x + 1.0f, wy + wh - 2.0f, c_alpha(g_ui.c_divider, alpha));
    dr_rect(main_x, wy + hdr_h, main_x + main_w, wy + hdr_h + 1.0f, c_alpha(g_ui.c_divider, alpha));
    dr_rect(main_x, wy + wh - ftr_h, main_x + main_w, wy + wh - ftr_h + 1.0f, c_alpha(g_ui.c_divider, alpha));

    /* Brand mark in sidebar top */
    if (g_ui.is_ink) {
        float lw = f_min(sb_w - 20.0f, 76.0f), lk = lw / ART_LOGO_W;
        DR_ART(logo, ART_LOGO_SHAPES, sb_x + (sb_w - lw) * 0.5f, wy + (hdr_h + 2.0f - ART_LOGO_H * lk) * 0.5f, lk, alpha);
    } else {
        float bx = sb_x + 9.0f, by = wy + 8.0f;
        if (g_ui.is_mc) {
            dr_mc_bevel_box(bx, by, bx + 13.0f, by + 13.0f, g_ui.c_accent,
                            c_rgba(1.0f, 1.0f, 1.0f, 0.40f), c_rgba(0.0f, 0.0f, 0.0f, 0.45f),
                            c_rgba(0.0f, 0.0f, 0.0f, 0.90f), alpha);
        } else {
            dr_round_rect(bx, by, bx + 13.0f, by + 13.0f, 3.5f, c_alpha(g_ui.c_accent, alpha));
        }
        int bfid = (g_cfg.font_choice == FONT_CHOICE_MC) ? FONT_MC_TEN : g_ui.font_id;
        float bfz = (bfid == FONT_MC_TEN) ? (0.86f * g_cfg.text_scale) : (0.94f * g_cfg.text_scale);
        float bw_b = dr_text_w_f("Y", bfz * 0.92f, bfid);
        dr_text_f(bx + (13.0f - bw_b) * 0.5f, by + (13.0f - dr_font_h_f(bfz * 0.92f, bfid)) * 0.5f - 0.3f,
                  "Y", c_rgba(1.0f, 1.0f, 1.0f, alpha), bfz * 0.92f, bfid, 1u);
        dr_text_f(bx + 17.0f, wy + (hdr_h - dr_font_h_f(bfz, bfid)) * 0.5f - 0.4f,
                  "YORUNE", c_alpha(g_ui.c_text, alpha), bfz, bfid, 1u);
        if (sb_w >= 102.0f) {
            float vsz = 0.64f * g_cfg.text_scale;
            float vw = dr_text_w("26.71", vsz);
            dr_text(sb_x + sb_w - 7.0f - vw, wy + (hdr_h - dr_font_h(vsz)) * 0.5f + 0.3f,
                    "26.71", c_alpha(g_ui.c_accent2, 0.90f * alpha), vsz, 0);
        }
        dr_rect(sb_x + 7.0f, wy + hdr_h, sb_x + sb_w - 7.0f, wy + hdr_h + 1.0f, c_alpha(g_ui.c_divider, alpha));
    }

    /* Sidebar tabs */
    {
        /* Customize stays at the bottom; the others scroll when the window is too low for all of them. */
        float tab_h = f_clamp((body_h + ftr_h - 32.0f) / 12.8f, 15.5f, 22.0f);
        float tx = sb_x + 6.0f;
        float tw = sb_w - 12.0f;
        float list_y0 = wy + hdr_h + 4.0f, list_y1 = wy + wh - tab_h - 10.0f;
        float tab_at[TAB_COUNT], tab_ys[TAB_COUNT], tab_as[TAB_COUNT];
        float ty = 2.0f, rule_at = 0.0f;
        for (int t = 0; t < TAB_CUSTOMIZE; t++) {
            if (t == TAB_ENABLED) { rule_at = ty + 2.0f; ty += 6.0f; }
            tab_at[t] = ty;
            ty += tab_h + 2.0f;
        }
        float max_side = f_max(0.0f, ty - (list_y1 - list_y0));
        if (hit(sb_x, list_y0, sb_x + sb_w, list_y1) && g_ui.wheel_delta != 0) {
            g_ui.side_target += (float)g_ui.wheel_delta * 26.0f;
            g_ui.wheel_delta = 0;
        }
        if (g_ui.side_tab != g_ui.active_tab + 1) {          /* another tab was chosen: all of it in view */
            g_ui.side_tab = (uint8_t)(g_ui.active_tab + 1);
            if (g_ui.active_tab < TAB_CUSTOMIZE) {
                float at = tab_at[g_ui.active_tab];
                g_ui.side_target = f_clamp(g_ui.side_target, at + tab_h + 2.0f - (list_y1 - list_y0), at - 2.0f);
            }
        }
        g_ui.side_target = f_clamp(g_ui.side_target, 0.0f, max_side);
        if (g_cfg.animations) g_ui.side_cur = f_lerp(g_ui.side_cur, g_ui.side_target, f_clamp(g_ui.dt * 16.0f, 0.0f, 1.0f));
        else g_ui.side_cur = g_ui.side_target;
        for (int t = 0; t < TAB_COUNT; t++) {                /* what is half outside fades: nothing can be cut off here */
            tab_ys[t] = t == TAB_CUSTOMIZE ? wy + wh - tab_h - 6.0f : list_y0 + tab_at[t] - g_ui.side_cur;
            float out = f_max(list_y0 - tab_ys[t], tab_ys[t] + tab_h - list_y1);
            tab_as[t] = t == TAB_CUSTOMIZE ? 1.0f : f_clamp(1.0f - (out - 0.5f) / (tab_h * 0.4f), 0.0f, 1.0f);
        }
        float rule_y = list_y0 + rule_at - g_ui.side_cur;
        if (rule_y > list_y0 && rule_y < list_y1 - 1.0f) dr_rect(tx + 3.0f, rule_y, tx + tw - 3.0f, rule_y + 1.0f, c_alpha(g_ui.c_divider, alpha));
        if (max_side > 1.0f) {
            dr_rect(tx + 3.0f, list_y1 + 1.0f, tx + tw - 3.0f, list_y1 + 2.0f, c_alpha(g_ui.c_divider, alpha));
            im_scrollbar(sb_x + sb_w - 5.0f, list_y0, list_y1 - list_y0, g_ui.side_cur, max_side, ty, alpha);
        }

        /* The pill slides along the list, and moves with it when that scrolls. */
        int act = g_ui.active_tab < TAB_COUNT ? g_ui.active_tab : 0;
        float moved = act == TAB_CUSTOMIZE ? 0.0f : g_ui.side_cur - g_ui.side_was;
        g_ui.side_was = g_ui.side_cur;
        float target_y = tab_ys[act], pill_a = tab_as[act], shell_a = alpha;
        g_ui.tab_pill_y -= moved;
        if (!g_ui.tab_pill_init) { g_ui.tab_pill_y = target_y; g_ui.tab_pill_init = 1; }
        else if (g_cfg.animations) g_ui.tab_pill_y = f_lerp(g_ui.tab_pill_y, target_y, f_clamp(g_ui.dt * 18.0f, 0.0f, 1.0f));
        else g_ui.tab_pill_y = target_y;
        alpha = shell_a * pill_a;

        if (g_ui.is_ink) {
            dr_round_rect(tx, g_ui.tab_pill_y, tx + tw, g_ui.tab_pill_y + tab_h, g_cfg.corner_style == CORNER_ROUNDED ? tab_h * 0.5f : g_ui.ctrl_r, c_ink(alpha));
        } else if (g_ui.is_mc) {
            dr_mc_bevel_box(tx, g_ui.tab_pill_y, tx + tw, g_ui.tab_pill_y + tab_h,
                            c_lerp(g_ui.c_sidebar, g_ui.c_accent, 0.25f),
                            c_rgba(1.0f, 1.0f, 1.0f, 0.24f), c_rgba(0.0f, 0.0f, 0.0f, 0.42f),
                            c_rgba(0.0f, 0.0f, 0.0f, 0.85f), alpha);
            float bar_x = sb_left ? (tx + 1.0f) : (tx + tw - 3.5f);
            dr_rect(bar_x, g_ui.tab_pill_y + 2.0f, bar_x + 2.5f, g_ui.tab_pill_y + tab_h - 2.0f, c_alpha(g_ui.c_accent, alpha));
        } else {
            dr_round_rect(tx, g_ui.tab_pill_y, tx + tw, g_ui.tab_pill_y + tab_h, g_ui.ctrl_r, c_alpha(g_ui.c_accent, 0.19f * alpha));
            dr_round_border(tx, g_ui.tab_pill_y, tx + tw, g_ui.tab_pill_y + tab_h, g_ui.ctrl_r, 0.6f, c_alpha(g_ui.c_accent, 0.40f * alpha));
            float bar_x = sb_left ? tx : (tx + tw - 2.2f);
            dr_round_rect(bar_x, g_ui.tab_pill_y + 3.0f, bar_x + 2.2f, g_ui.tab_pill_y + tab_h - 3.0f, 1.1f, c_alpha(g_ui.c_accent, alpha));
        }

        for (int t = 0; t < TAB_COUNT; t++) {
            if (tab_as[t] < 0.02f) continue;
            alpha = shell_a * tab_as[t];
            float iy = tab_ys[t];
            uint8_t sel = (g_ui.active_tab == t);
            uint8_t hov = hit(tx, iy, tx + tw, iy + tab_h) && tab_as[t] > 0.3f;
            if (hov && !sel) {
                if (g_ui.is_mc) dr_rect(tx + 1.0f, iy + 1.0f, tx + tw - 1.0f, iy + tab_h - 1.0f, c_rgba(1.0f, 1.0f, 1.0f, 0.06f * alpha));
                else dr_round_rect(tx, iy, tx + tw, iy + tab_h, (g_ui.is_ink && g_cfg.corner_style == CORNER_ROUNDED) ? tab_h * 0.5f : g_ui.ctrl_r, c_wash(0.08f * alpha));
            }
            color4 ic = sel ? g_ui.c_accent2 : (hov ? g_ui.c_text : g_ui.c_text_muted);
            color4 tc = sel ? g_ui.c_text : (hov ? g_ui.c_text : g_ui.c_text_dim);
            if (g_ui.is_ink) {
                /* Follow the pill while it slides, so text never ends up dark on dark. */
                float under = f_clamp(1.0f - f_max(g_ui.tab_pill_y - iy, iy - g_ui.tab_pill_y) / (tab_h * 0.6f), 0.0f, 1.0f);
                ic = c_lerp(g_ui.c_text, g_ui.c_accent, under);
                tc = c_lerp(g_ui.c_text, c_paper(1.0f), under);
            }
            dr_tab_icon(t, tx + 11.0f, iy + tab_h * 0.5f, 3.6f, c_alpha(ic, alpha));
            dr_text_clipped(tx + 20.5f, iy + (tab_h - fh) * 0.5f - 0.2f, tw - 41.0f, tr(g_tab_names[t]),
                            c_alpha(tc, alpha), fit_sz(tr(g_tab_names[t]), tw - 41.0f, tsz * 0.94f));

            if (g_cfg.show_tab_counts && t < TAB_SEED) {
                char cbuf[16]; fmt_uint(cbuf, 0, sizeof(cbuf), (uint32_t)tab_counts[t]);
                float csz = 0.72f * g_cfg.text_scale;
                float ctw = dr_text_w(cbuf, csz);
                float bw = f_max(14.0f, ctw + 6.0f);
                float bh = 10.5f;
                float bx = tx + tw - bw - 3.0f;
                float by = iy + (tab_h - bh) * 0.5f;
                uint8_t has_on = (t <= 6 && tab_on_counts[t] > 0) || (t == TAB_ENABLED && tab_counts[t] > 0);
                color4 cbg = has_on ? c_alpha(g_ui.c_accent, 0.28f * alpha) : c_rgba(0.0f, 0.0f, 0.0f, 0.28f * alpha);
                color4 ctc = has_on ? g_ui.c_accent2 : g_ui.c_text_muted;
                if (g_ui.is_ink) {
                    if (has_on) dr_round_rect(bx, by, bx + bw, by + bh, bh * 0.5f, c_alpha(g_ui.c_accent, alpha));
                    ctc = has_on ? c_ink(1.0f) : (sel ? c_paper(0.80f) : g_ui.c_text_muted);
                } else if (g_ui.is_mc) {
                    dr_rect(bx, by, bx + bw, by + bh, cbg);
                    dr_rect_outline(bx, by, bx + bw, by + bh, 0.6f,
                                    has_on ? c_alpha(g_ui.c_accent, 0.55f * alpha) : c_rgba(0.0f, 0.0f, 0.0f, 0.45f * alpha));
                } else {
                    dr_round_rect(bx, by, bx + bw, by + bh, bh * 0.5f, cbg);
                }
                dr_text(bx + (bw - ctw) * 0.5f, by + (bh - dr_font_h(csz)) * 0.5f - 0.1f, cbuf, c_alpha(ctc, alpha), csz, 0);
            }

            if (hov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
                g_ui.click_l = 0;
                if (g_ui.active_tab != t) {
                    if (t == TAB_ITEMS || g_ui.active_tab == TAB_ITEMS) { g_ui.search[0] = '\0'; g_ui.search_len = 0; }
                    g_items.typing = 0;
                    g_ui.active_tab = (uint8_t)t;
                    g_ui.scroll_target = 0.0f;
                    g_ui.scroll_cur = 0.0f;
                }
            }
        }
        alpha = shell_a;
    }

    /* Main Content Area (clipped strictly inside [body_y+2, body_y+body_h-2]) */
    if (g_ui.active_tab == TAB_CUSTOMIZE) {
        render_customize_tab(main_x, body_y, main_w, body_h, tsz, alpha);
    } else if (g_ui.active_tab == TAB_ITEMS) {
        render_items_tab(main_x, body_y, main_w, body_h, tsz, alpha);
    } else if (g_ui.active_tab == TAB_SEED) {
        render_seed_tab(main_x, body_y, main_w, body_h, tsz, alpha, 0);
    } else if (g_ui.active_tab == TAB_BUILD) {
        render_seed_tab(main_x, body_y, main_w, body_h, tsz, alpha, 1);
    } else {
        int vis_idx[MAX_MODS];
        int vis_count = 0;
        uint8_t searching = (g_ui.search_len > 0);
        for (int i = 0; i < g_ui.mod_count; i++) {
            ModItem *m = &g_ui.mods[i];
            if (searching) {
                if (!str_contains_ci(m->name, g_ui.search)) continue;
                if (!g_cfg.search_all_tabs) {
                    if (g_ui.active_tab <= 6 && m->cat != g_ui.active_tab) continue;
                    if (g_ui.active_tab == TAB_ENABLED && !mod_is_enabled(m->mod)) continue;
                    if (g_ui.active_tab == TAB_FAVORITES && !fav_has(m->hash)) continue;
                }
            } else {
                if (g_ui.active_tab <= 6 && m->cat != g_ui.active_tab) continue;
                if (g_ui.active_tab == TAB_ENABLED && !mod_is_enabled(m->mod)) continue;
                if (g_ui.active_tab == TAB_FAVORITES && !fav_has(m->hash)) continue;
            }
            if (g_ui.active_only && g_ui.active_tab != TAB_ENABLED && !mod_is_enabled(m->mod)) continue;
            vis_idx[vis_count++] = i;
        }

        uint8_t show_insp = (g_cfg.settings_view == SETTINGS_INSPECTOR && g_ui.inspector_mod != (void *)0);
        ModItem *insp_item = (ModItem *)0;
        if (show_insp) {
            for (int i = 0; i < g_ui.mod_count; i++) {
                if (g_ui.mods[i].mod == g_ui.inspector_mod) { insp_item = &g_ui.mods[i]; break; }
            }
            if (!insp_item) { show_insp = 0; g_ui.inspector_mod = (void *)0; }
        }
        float insp_w = show_insp ? f_clamp(main_w * 0.40f, 140.0f, 200.0f) : 0.0f;
        float grid_x = main_x;
        float grid_w = main_w - insp_w;
        float pad = 7.0f;
        float gap = (g_cfg.density == DENSITY_COMPACT) ? 4.5f : 5.5f;

        int cols = (int)g_cfg.columns;
        if (cols > 2 && grid_w < 330.0f) cols = 2;
        if (cols > 1 && grid_w < 200.0f) cols = 1;
        float usable_w = grid_w - pad * 2.0f - 7.0f;
        float card_w = (usable_w - gap * (float)(cols - 1)) / (float)cols;
        float card_h = (g_cfg.density == DENSITY_COMPACT) ? 19.5f : 23.5f;

        float clip_y0 = body_y + 3.0f;
        float clip_y1 = body_y + body_h - 3.0f;

        if (vis_count == 0) {
            const char *msg = searching ? "No matching modules" :
                              (g_ui.active_tab == TAB_FAVORITES ? "Click the star on a module to pin it" :
                              (g_ui.active_tab == TAB_ENABLED ? "No modules enabled" : "No modules in this category"));
            msg = tr(msg);
            float msz = fit_sz(msg, grid_w - 8.0f, tsz);
            float mw = dr_text_w(msg, msz);
            dr_text(grid_x + (grid_w - mw) * 0.5f, body_y + body_h * 0.42f, msg, c_alpha(g_ui.c_text_muted, alpha), msz, 0);
        } else {
            float temp_y[3] = { 0.0f, 0.0f, 0.0f };
            float total_h = 0.0f;
            for (int vi = 0; vi < vis_count; vi++) {
                ModItem *m = &g_ui.mods[vis_idx[vi]];
                int c = 0;
                for (int k = 1; k < cols; k++) if (temp_y[k] < temp_y[c]) c = k;
                float extra = (g_cfg.settings_view == SETTINGS_INLINE && exp_has(m->hash))
                    ? (calc_mod_settings_height(base, m->mod) + 6.0f) : 0.0f;
                temp_y[c] += card_h + extra + gap;
            }
            for (int k = 0; k < cols; k++) if (temp_y[k] > total_h) total_h = temp_y[k];
            total_h += pad * 2.0f;

            float max_scroll = f_max(0.0f, total_h - body_h);
            if (hit(grid_x, body_y, grid_x + grid_w, body_y + body_h) && g_ui.wheel_delta != 0) {
                g_ui.scroll_target = f_clamp(g_ui.scroll_target + (float)g_ui.wheel_delta * 26.0f, 0.0f, max_scroll);
                g_ui.wheel_delta = 0;
            }
            g_ui.scroll_target = f_clamp(g_ui.scroll_target, 0.0f, max_scroll);
            if (g_cfg.animations) g_ui.scroll_cur = f_lerp(g_ui.scroll_cur, g_ui.scroll_target, f_clamp(g_ui.dt * 16.0f, 0.0f, 1.0f));
            else g_ui.scroll_cur = g_ui.scroll_target;

            float col_y[3] = {
                body_y + pad - g_ui.scroll_cur,
                body_y + pad - g_ui.scroll_cur,
                body_y + pad - g_ui.scroll_cur
            };

            for (int vi = 0; vi < vis_count; vi++) {
                ModItem *m = &g_ui.mods[vis_idx[vi]];
                int c = 0;
                for (int k = 1; k < cols; k++) if (col_y[k] < col_y[c]) c = k;

                uint8_t is_exp = (g_cfg.settings_view == SETTINGS_INLINE && exp_has(m->hash)) ? 1u : 0u;
                float extra_h = is_exp ? (calc_mod_settings_height(base, m->mod) + 6.0f) : 0.0f;
                float full_h = card_h + extra_h;
                float x0 = grid_x + pad + (float)c * (card_w + gap);
                float y0 = col_y[c];
                float x1 = x0 + card_w;
                float y1 = y0 + full_h;

                /* Draw card strictly if header fits inside viewport (or expanded body overlaps) */
                if (y1 > clip_y0 && y0 < clip_y1) {
                    uint8_t on = mod_is_enabled(m->mod);
                    uint8_t is_insp = (show_insp && g_ui.inspector_mod == m->mod);
                    uint8_t in_clip = (g_ui.my >= clip_y0 && g_ui.my <= clip_y1);
                    uint8_t hdr_vis = rect_in_clip(y0, y0 + card_h, clip_y0, clip_y1);
                    uint8_t hov_hdr = hdr_vis && in_clip && hit(x0, y0, x1, y0 + card_h);
                    uint8_t is_fav  = fav_has(m->hash);
                    uint8_t is_bind = (g_ui.binding_mod == m->mod);
                    int vk = mod_get_keybind(m->mod);

                    /* On paper an enabled card is solid accent; an opened one keeps paper so its settings read. */
                    uint8_t solid = (g_ui.is_ink && on && !is_exp);
                    color4 bg = (g_ui.is_ink && !solid) ? ((hov_hdr || is_insp) ? g_ui.c_card_hover : g_ui.c_card) : on ? (hov_hdr ? c_lerp(g_ui.c_card_on, g_ui.c_accent, 0.14f) : g_ui.c_card_on)
                                   : (hov_hdr ? g_ui.c_card_hover : g_ui.c_card);

                    /* Avoid drawing thin sliver cards at clip edges */
                    if (hdr_vis && !is_exp) {
                        dr_panel(x0, y0, x1, y1, g_ui.card_r, bg, (on || is_insp), hov_hdr, alpha);
                        if (on && !g_ui.is_ink) {
                            dr_rect(x0 + (g_ui.is_mc ? 2.0f : 1.5f), y0 + 4.0f,
                                    x0 + (g_ui.is_mc ? 4.2f : 3.5f), y0 + card_h - 4.0f, c_alpha(g_ui.c_accent, alpha));
                        }
                    } else if (is_exp) {
                        float dy0 = f_max(y0, clip_y0), dy1 = f_min(y1, clip_y1);
                        if (dy1 - dy0 > 2.0f) {
                            if (y0 >= clip_y0 && y1 <= clip_y1) {
                                dr_panel(x0, y0, x1, y1, g_ui.card_r, bg, (on || is_insp), hov_hdr, alpha);
                            } else {
                                dr_rect(x0, dy0, x1, dy1, c_alpha(bg, alpha));
                                dr_rect(x0, dy0, x0 + 1.0f, dy1, c_alpha(on ? g_ui.c_accent : g_ui.c_outline, 0.7f * alpha));
                                dr_rect(x1 - 1.0f, dy0, x1, dy1, c_alpha(on ? g_ui.c_accent : g_ui.c_outline, 0.7f * alpha));
                            }
                            if (on && hdr_vis && !g_ui.is_ink) {
                                dr_rect(x0 + 2.0f, y0 + 4.0f, x0 + 4.0f, y0 + card_h - 4.0f, c_alpha(g_ui.c_accent, alpha));
                            }
                        }
                    }

                    if (hdr_vis) {
                        float rx = x1 - 6.0f;
                        float mid_y = y0 + card_h * 0.5f;

                        if (g_cfg.toggle_style == TOGGLE_PILL) {
                            float tw = 17.0f, th = 9.2f;
                            rx -= tw;
                            draw_switch_widget(rx, mid_y - th * 0.5f, tw, th, on, hov_hdr, alpha);
                            rx -= 5.0f;
                        } else if (g_cfg.toggle_style == TOGGLE_DOT) {
                            rx -= 7.5f;
                            if (g_ui.is_mc) {
                                dr_rect(rx, mid_y - 3.0f, rx + 6.0f, mid_y + 3.0f,
                                        on ? c_alpha(g_ui.c_accent, alpha) : c_rgba(0.14f, 0.14f, 0.16f, alpha));
                                dr_rect_outline(rx, mid_y - 3.0f, rx + 6.0f, mid_y + 3.0f, 0.8f, c_rgba(0.0f, 0.0f, 0.0f, 0.85f * alpha));
                            } else {
                                dr_circle(rx + 3.0f, mid_y, on ? 3.3f : 2.5f,
                                          on ? c_alpha(g_ui.c_accent2, alpha) : c_wash(0.24f * alpha), 12);
                            }
                            rx -= 4.0f;
                        }

                        float chev_x0 = rx - 10.0f;
                        uint8_t chev_hov = in_clip && hit(chev_x0, y0 + 2.0f, rx + 2.0f, y0 + card_h - 2.0f);
                        dr_chevron(chev_x0 + 4.5f, mid_y, 2.4f, (is_exp || is_insp),
                                   c_alpha(solid ? g_ui.c_text : ((chev_hov || is_exp || is_insp) ? g_ui.c_accent2 : g_ui.c_text_muted), alpha));
                        rx = chev_x0 - 2.0f;

                        float star_x0 = rx - 10.0f;
                        uint8_t star_hov = in_clip && hit(star_x0, y0 + 2.0f, rx + 1.0f, y0 + card_h - 2.0f);
                        if (is_fav || hov_hdr || star_hov) {
                            dr_star_icon(star_x0 + 4.5f, mid_y, 3.3f, is_fav,
                                         is_fav ? (g_ui.is_ink ? c_ink(alpha) : c_rgba(0.98f, 0.80f, 0.26f, alpha))
                                                : c_alpha(star_hov ? g_ui.c_text : g_ui.c_text_muted, 0.72f * alpha));
                        }
                        if (!g_ui.is_ink || is_fav || hov_hdr) rx = star_x0 - 2.0f;

                        uint8_t badge_hit = 0;
                        if (g_cfg.show_keybinds && (is_bind || vk > 0)) {
                            char kb[16];
                            if (is_bind) str_copy(kb, sizeof(kb), "...");
                            else vk_to_name(vk, kb, sizeof(kb));
                            float ksz = 0.68f * g_cfg.text_scale;
                            float ktw = dr_text_w(kb, ksz);
                            float kbw = ktw + 6.0f;
                            float kbx0 = rx - kbw;
                            if (kbx0 > x0 + 50.0f) {
                                uint8_t bhov = in_clip && hit(kbx0, mid_y - 5.2f, rx, mid_y + 5.2f);
                                color4 bbg = is_bind ? c_rgba(0.94f, 0.70f, 0.16f, 0.34f * alpha)
                                                     : c_rgba(0.0f, 0.0f, 0.0f, (bhov ? 0.50f : 0.32f) * alpha);
                                color4 btc = is_bind ? c_rgba(1.0f, 0.88f, 0.30f, alpha) : c_alpha(g_ui.c_text_dim, alpha);
                                if (g_ui.is_ink) {
                                    dr_round_rect(kbx0, mid_y - 5.2f, rx, mid_y + 5.2f, 3.0f, c_ink((is_bind || bhov) ? alpha : 0.13f * alpha));
                                    btc = c_alpha((is_bind || bhov) ? c_paper(1.0f) : g_ui.c_text, alpha);
                                } else if (g_ui.is_mc) {
                                    dr_rect(kbx0, mid_y - 5.2f, rx, mid_y + 5.2f, bbg);
                                    dr_rect_outline(kbx0, mid_y - 5.2f, rx, mid_y + 5.2f, 0.6f, c_rgba(0.0f, 0.0f, 0.0f, 0.65f * alpha));
                                } else {
                                    dr_round_rect(kbx0, mid_y - 5.2f, rx, mid_y + 5.2f, 2.5f, bbg);
                                }
                                dr_text(kbx0 + (kbw - ktw) * 0.5f, mid_y - dr_font_h(ksz) * 0.5f - 0.1f, kb, btc, ksz, 0);
                                if (bhov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
                                    g_ui.click_l = 0; g_ui.binding_mod = is_bind ? (void *)0 : m->mod;
                                    g_ui.search_focused = 0; badge_hit = 1;
                                }
                                rx = kbx0 - 4.0f;
                            }
                        }

                        float name_x = x0 + (on ? 8.0f : 6.5f);
                        float max_nw = f_max(12.0f, rx - name_x);
                        uint8_t show_cat = (searching || g_ui.active_tab >= 7) && (g_cfg.density == DENSITY_COZY);
                        if (show_cat) {
                            dr_text_clipped(name_x, y0 + 2.8f, max_nw, m->name, c_alpha(on ? g_ui.c_text : g_ui.c_text_dim, alpha), tsz * 0.94f);
                            dr_text_clipped(name_x, y0 + 12.6f, max_nw, tr(g_tab_names[m->cat]), c_alpha(solid ? g_ui.c_text : g_ui.c_text_muted, alpha), tsz * 0.66f);
                        } else {
                            dr_text_clipped(name_x, y0 + (card_h - fh) * 0.5f - 0.2f, max_nw, m->name,
                                            c_alpha(on ? g_ui.c_text : g_ui.c_text_dim, alpha), tsz * 0.96f);
                        }

                        if (star_hov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
                            g_ui.click_l = 0; fav_toggle(m->hash);
                        } else if (chev_hov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
                            g_ui.click_l = 0;
                            if (g_cfg.settings_view == SETTINGS_INSPECTOR) {
                                g_ui.inspector_mod = (g_ui.inspector_mod == m->mod) ? (void *)0 : m->mod;
                                g_ui.insp_scroll_target = 0.0f; g_ui.insp_scroll_cur = 0.0f;
                            } else exp_toggle(m->hash);
                        } else if (hov_hdr && !badge_hit && g_ui.drag_kind == DRAG_NONE) {
                            if (g_ui.click_l) { g_ui.click_l = 0; g_ui.search_focused = 0; mod_toggle(m->mod); }
                            else if (g_ui.click_r) {
                                g_ui.click_r = 0; g_ui.search_focused = 0;
                                if (g_cfg.settings_view == SETTINGS_INSPECTOR) {
                                    g_ui.inspector_mod = (g_ui.inspector_mod == m->mod) ? (void *)0 : m->mod;
                                    g_ui.insp_scroll_target = 0.0f; g_ui.insp_scroll_cur = 0.0f;
                                } else exp_toggle(m->hash);
                            } else if (g_ui.click_m) {
                                g_ui.click_m = 0; g_ui.binding_mod = (g_ui.binding_mod == m->mod) ? (void *)0 : m->mod;
                                g_ui.search_focused = 0;
                            }
                        }

                        if (hov_hdr && g_cfg.show_tooltips) {
                            const char *tt = mod_get_tooltip(m->mod);
                            if (tt && tt[0]) {
                                str_copy(g_ui.hover_tooltip_buf, sizeof(g_ui.hover_tooltip_buf), tt);
                                g_ui.hover_tooltip = g_ui.hover_tooltip_buf;
                            }
                        }
                    }

                    if (is_exp) {
                        float sy = y0 + card_h + 1.0f;
                        if (sy >= clip_y0 && sy <= clip_y1) {
                            dr_rect(x0 + 6.0f, sy, x1 - 6.0f, sy + 0.8f, c_alpha(g_ui.c_divider, alpha));
                        }
                        float rail_y0 = f_max(sy + 3.0f, clip_y0), rail_y1 = f_min(y1 - 4.0f, clip_y1);
                        if (rail_y1 > rail_y0) dr_rect(x0 + 6.0f, rail_y0, x0 + 7.4f, rail_y1, c_alpha(g_ui.c_accent, 0.60f * alpha));
                        render_mod_settings(m->mod, x0 + 10.0f, sy + 3.0f, card_w - 15.0f, clip_y0, clip_y1, tsz * 0.86f, alpha);
                    }
                }
                col_y[c] += full_h + gap;
            }

            if (max_scroll > 1.0f) {
                float tx = grid_x + grid_w - 5.0f, ty = body_y + 5.0f, th = body_h - 10.0f;
                float bh = f_max(18.0f, th * (body_h / total_h));
                float by = ty + (th - bh) * (g_ui.scroll_cur / max_scroll);
                if (g_ui.is_mc) {
                    dr_mc_slot(tx - 1.0f, ty, tx + 4.0f, ty + th, c_rgba(0.08f, 0.08f, 0.10f, 0.90f), alpha);
                    dr_mc_bevel_box(tx, by, tx + 3.0f, by + bh, c_rgba(0.75f, 0.77f, 0.80f, 0.95f),
                                    c_rgba(1.0f, 1.0f, 1.0f, 0.45f), c_rgba(0.0f, 0.0f, 0.0f, 0.45f),
                                    c_rgba(0.0f, 0.0f, 0.0f, 0.70f), alpha);
                } else {
                    dr_round_rect(tx, ty, tx + 2.8f, ty + th, 1.4f, c_wash(0.07f * alpha));
                    dr_round_rect(tx, by, tx + 2.8f, by + bh, 1.4f, c_alpha(g_ui.c_accent, 0.80f * alpha));
                }
            }
        }

        /* Right Inspector Drawer */
        if (show_insp && insp_item) {
            float ix = main_x + main_w - insp_w;
            float iy = body_y;
            float ih = body_h;
            dr_rect(ix, iy + 1.0f, ix + insp_w - ((sb_left && !g_ui.is_ink) ? 2.0f : 0.0f), iy + ih - (g_ui.is_ink ? 0.0f : 1.0f), c_alpha(g_ui.c_sidebar, 0.96f * alpha));
            dr_rect(ix, iy + 1.0f, ix + 1.0f, iy + ih - 1.0f, c_alpha(g_ui.c_divider, alpha));

            float ihdr = 34.0f;
            uint8_t on = mod_is_enabled(insp_item->mod);
            dr_text_clipped(ix + 9.0f, iy + 6.0f, insp_w - 46.0f, insp_item->name, c_alpha(g_ui.c_text, alpha), tsz * 1.02f);
            dr_text(ix + 9.0f, iy + 19.0f, tr(g_tab_names[insp_item->cat]), c_alpha(g_ui.c_accent2, alpha), tsz * 0.74f, 0);

            float cx0 = ix + insp_w - 18.0f;
            uint8_t chov = hit(cx0, iy + 5.0f, cx0 + 13.0f, iy + 18.0f);
            dr_close_icon(cx0 + 6.5f, iy + 11.5f, 2.5f, c_alpha(chov ? g_ui.c_text : g_ui.c_text_muted, alpha));
            if (chov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) { g_ui.click_l = 0; g_ui.inspector_mod = (void *)0; }

            float sw_x = ix + insp_w - 27.0f, sw_y = iy + 20.0f;
            uint8_t swhov = hit(sw_x - 2.0f, sw_y - 2.0f, sw_x + 20.0f, sw_y + 11.0f);
            draw_switch_widget(sw_x, sw_y, 18.0f, 9.5f, on, swhov, alpha);
            if (swhov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) { g_ui.click_l = 0; mod_toggle(insp_item->mod); }

            dr_rect(ix + 8.0f, iy + ihdr, ix + insp_w - 8.0f, iy + ihdr + 1.0f, c_alpha(g_ui.c_divider, alpha));

            float s_y0 = iy + ihdr + 5.0f;
            float s_h  = ih - ihdr - 8.0f;
            float s_content_h = calc_mod_settings_height(base, insp_item->mod) + 6.0f;
            float s_max = f_max(0.0f, s_content_h - s_h);
            if (hit(ix, iy, ix + insp_w, iy + ih) && g_ui.wheel_delta != 0) {
                g_ui.insp_scroll_target = f_clamp(g_ui.insp_scroll_target + (float)g_ui.wheel_delta * 24.0f, 0.0f, s_max);
                g_ui.wheel_delta = 0;
            }
            g_ui.insp_scroll_target = f_clamp(g_ui.insp_scroll_target, 0.0f, s_max);
            if (g_cfg.animations) g_ui.insp_scroll_cur = f_lerp(g_ui.insp_scroll_cur, g_ui.insp_scroll_target, f_clamp(g_ui.dt * 16.0f, 0.0f, 1.0f));
            else g_ui.insp_scroll_cur = g_ui.insp_scroll_target;

            render_mod_settings(insp_item->mod, ix + 8.0f, s_y0 - g_ui.insp_scroll_cur, insp_w - 18.0f,
                                s_y0 - 1.0f, iy + ih - 3.0f, tsz * 0.86f, alpha);

            if (s_max > 1.0f) {
                float tx = ix + insp_w - 5.0f, th = s_h - 4.0f;
                float bh = f_max(16.0f, th * (s_h / s_content_h));
                float by = s_y0 + (th - bh) * (g_ui.insp_scroll_cur / s_max);
                if (g_ui.is_mc) {
                    dr_mc_slot(tx - 1.0f, s_y0, tx + 3.5f, s_y0 + th, c_rgba(0.08f, 0.08f, 0.10f, 0.90f), alpha);
                    dr_mc_bevel_box(tx, by, tx + 2.5f, by + bh, c_rgba(0.75f, 0.77f, 0.80f, 0.95f),
                                    c_rgba(1.0f, 1.0f, 1.0f, 0.45f), c_rgba(0.0f, 0.0f, 0.0f, 0.45f),
                                    c_rgba(0.0f, 0.0f, 0.0f, 0.70f), alpha);
                } else {
                    dr_round_rect(tx, s_y0, tx + 2.4f, s_y0 + th, 1.2f, c_wash(0.07f * alpha));
                    dr_round_rect(tx, by, tx + 2.4f, by + bh, 1.2f, c_alpha(g_ui.c_accent, 0.80f * alpha));
                }
            }
        }
    }

    dr_layer_break();

    /* ---- Layer 1: Header & Footer Chrome + Outer Border (ALWAYS cleanly on top!) ---- */
    {
        float hx = main_x + 9.0f;
        float hy = wy;
        float close_x = main_x + main_w - 22.0f;
        float close_y = hy + 6.5f;

        uint8_t chov = hit(close_x, close_y, close_x + 15.0f, close_y + 15.0f);
        if (chov) {
            if (g_ui.is_mc) dr_mc_bevel_box(close_x, close_y, close_x + 15.0f, close_y + 15.0f,
                                            c_rgba(0.84f, 0.22f, 0.28f, 0.92f),
                                            c_rgba(1.0f, 1.0f, 1.0f, 0.35f), c_rgba(0.0f, 0.0f, 0.0f, 0.45f),
                                            c_rgba(0.0f, 0.0f, 0.0f, 0.90f), alpha);
            else if (g_ui.is_ink) dr_circle(close_x + 7.5f, close_y + 7.5f, 7.5f, c_alpha(g_ui.c_accent, alpha), 20);
            else dr_round_rect(close_x, close_y, close_x + 15.0f, close_y + 15.0f, 3.5f, c_rgba(0.92f, 0.26f, 0.34f, 0.78f * alpha));
        }
        dr_close_icon(close_x + 7.5f, close_y + 7.5f, 3.0f, c_alpha(chov ? g_ui.c_text : g_ui.c_text_dim, alpha));
        if (chov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
            g_ui.click_l = 0;
            if (g_tm_open && g_title_seen_ms != 0) {
                g_tm_open = 0;
                g_ui.search_focused = 0;
                g_ui.binding_mod = (void *)0;
                g_ui.drag_kind = DRAG_NONE;
            } else {
                void *cg = mod_get_clickgui(base);
                if (cg) mod_set_enabled(cg, 0);
            }
        }

        float cl_sz = 0.76f * g_cfg.text_scale;
        float cl_w = f_max(40.0f, dr_text_w(tr(g_tm_open ? "Back" : "Classic"), cl_sz) + 12.0f);
        float cl_x = close_x - cl_w - 5.0f;
        float cl_y = hy + 6.5f;
        if (draw_button_ex(cl_x, cl_y, cl_w, 15.0f, g_tm_open ? "Back" : "Classic", 0, 0, cl_sz, wy, wy + hdr_h, alpha)) {
            if (g_tm_open && g_title_seen_ms != 0) {
                g_tm_open = 0;
                g_ui.drag_kind = DRAG_NONE;
            } else {
                g_cfg.ui_style = UI_STYLE_CLASSIC;
                cfg_save(base);
            }
            g_ui.search_focused = 0;
            g_ui.binding_mod = (void *)0;
            g_ui.click_l = 0;
        }

        float act_x = cl_x;
        if (g_ui.active_tab != TAB_ENABLED && g_ui.active_tab < TAB_ITEMS) {
            float act_w = f_max(36.0f, dr_text_w(tr("Active"), cl_sz) + 12.0f);
            act_x = cl_x - act_w - 4.0f;
            if (draw_button_ex(act_x, cl_y, act_w, 15.0f, "Active", g_ui.active_only, 1, cl_sz, wy, wy + hdr_h, alpha)) {
                g_ui.active_only ^= 1u;
                g_ui.scroll_target = 0.0f;
            }
        }

        float title_sz = 1.00f * g_cfg.text_scale;
        const char *title = tr(g_tab_names[g_ui.active_tab < TAB_COUNT ? g_ui.active_tab : 0]);
        dr_text(hx, hy + (hdr_h - dr_font_h(title_sz)) * 0.5f - 0.3f, title, c_alpha(g_ui.c_text, alpha), title_sz, 0);
        float title_end = hx + dr_text_w(title, title_sz) + 12.0f;

        if (g_cfg.show_search_bar && g_ui.active_tab < TAB_SEED && (act_x - title_end) >= 72.0f) {
            float sx0 = title_end, sx1 = act_x - 8.0f;
            if (sx1 - sx0 > 160.0f) sx0 = sx1 - 160.0f;
            float sy0 = hy + 6.0f, sy1 = hy + 22.0f;
            uint8_t shov = hit(sx0, sy0, sx1, sy1);
            if (g_ui.is_ink) {
                dr_ink_box(sx0, sy0, sx1, sy1, g_ui.ctrl_r, g_ui.search_focused ? 1.5f : 0.9f, shov ? g_ui.c_card_hover : g_ui.c_card, c_ink(1.0f), alpha);
            } else if (g_ui.is_mc) {
                dr_mc_slot(sx0, sy0, sx1, sy1, g_ui.c_surface, alpha);
                if (g_ui.search_focused) dr_rect_outline(sx0, sy0, sx1, sy1, 1.0f, c_alpha(g_ui.c_accent, alpha));
            } else {
                dr_round_rect(sx0, sy0, sx1, sy1, g_ui.ctrl_r, c_alpha(g_ui.c_surface, alpha));
                dr_round_border(sx0, sy0, sx1, sy1, g_ui.ctrl_r, 0.7f,
                                g_ui.search_focused ? c_alpha(g_ui.c_accent, alpha) : c_rgba(1.0f, 1.0f, 1.0f, shov ? 0.20f * alpha : 0.09f * alpha));
            }
            dr_search_icon(sx0 + 9.0f, (sy0 + sy1) * 0.5f, 3.2f,
                           c_alpha(g_ui.search_focused ? g_ui.c_accent2 : g_ui.c_text_muted, alpha));
            float s_tsz = 0.80f * g_cfg.text_scale;
            float s_fy = sy0 + (16.0f - dr_font_h(s_tsz)) * 0.5f - 0.1f;
            if (g_ui.search_len > 0) {
                dr_text_clipped(sx0 + 17.0f, s_fy, (sx1 - sx0) - 31.0f, g_ui.search, c_alpha(g_ui.c_text, alpha), s_tsz);
                float cx0 = sx1 - 12.0f;
                uint8_t clrhov = hit(cx0 - 2.0f, sy0, sx1, sy1);
                dr_close_icon(cx0 + 4.0f, (sy0 + sy1) * 0.5f, 2.2f, c_alpha(clrhov ? g_ui.c_text : g_ui.c_text_muted, alpha));
                if (clrhov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
                    g_ui.click_l = 0; g_ui.search[0] = '\0'; g_ui.search_len = 0; g_ui.scroll_target = 0.0f;
                }
            } else {
                dr_text_clipped(sx0 + 17.0f, s_fy, (sx1 - sx0) - 22.0f,
                                tr(g_cfg.search_all_tabs ? "Search all..." : "Search..."),
                                c_alpha(g_ui.c_text_muted, alpha), s_tsz);
            }
            if (g_ui.search_focused && (((int)(g_ui.time_sec * 2.0f)) & 1) == 0) {
                float caretx = sx0 + 17.5f + dr_text_w(g_ui.search, s_tsz);
                if (caretx < sx1 - 13.0f) dr_rect(caretx, sy0 + 3.5f, caretx + 1.0f, sy1 - 3.5f, c_alpha(g_ui.c_accent2, alpha));
            }
            if (shov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
                g_ui.click_l = 0; g_ui.search_focused = 1; g_ui.binding_mod = (void *)0;
            }
        }

        if (hit(wx, wy, wx + ww, wy + hdr_h) && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
            g_ui.click_l = 0; g_ui.search_focused = 0;
            g_ui.drag_kind = DRAG_WIN_MOVE;
            g_ui.drag_off_x = g_ui.mx - wx;
            g_ui.drag_off_y = g_ui.my - wy;
        }

        /* Footer */
        float fy = wy + wh - ftr_h;
        float f_tsz = 0.72f * g_cfg.text_scale;
        const char *status = (g_ui.save_toast_t > 0.0f) ? g_ui.save_toast :
                             (g_ui.binding_mod ? "Press any key to bind (ESC cancel, BS/DEL clear)" :
                             (g_ui.hover_tooltip ? g_ui.hover_tooltip :
                             (g_ui.active_tab == TAB_SEED ? "Pick structures, then click a place" :
                             (g_ui.active_tab == TAB_BUILD ? "Pick a build, place it, then build it" :
                             (g_ui.active_tab == TAB_ITEMS ? "LMB Pick  |  RMB Take  |  Ctrl+F Search" :
                              "LMB Toggle  |  RMB Settings  |  MMB Bind  |  Ctrl+F Search")))));
        status = tr(status);
        dr_text_clipped(main_x + 9.0f, fy + (ftr_h - dr_font_h(f_tsz)) * 0.5f - 0.1f, main_w - 28.0f, status,
                        c_alpha((g_ui.save_toast_t > 0.0f || g_ui.binding_mod) ? g_ui.c_accent2 : g_ui.c_text_muted, alpha),
                        fit_sz(status, main_w - 28.0f, f_tsz));

        float gx = wx + ww - 3.5f, gy = wy + wh - 3.5f;
        uint8_t ghov = hit(wx + ww - 13.0f, wy + wh - 13.0f, wx + ww + 2.0f, wy + wh + 2.0f);
        color4 gc = c_alpha(ghov ? g_ui.c_accent2 : g_ui.c_text_muted, alpha);
        dr_line(gx - 7.5f, gy, gx, gy - 7.5f, 1.0f, gc);
        dr_line(gx - 4.0f, gy, gx, gy - 4.0f, 1.0f, gc);
        if (ghov && g_ui.click_l && g_ui.drag_kind == DRAG_NONE) {
            g_ui.click_l = 0;
            g_ui.drag_kind = DRAG_WIN_RESIZE;
            g_ui.drag_off_x = (wx + ww) - g_ui.mx;
            g_ui.drag_off_y = (wy + wh) - g_ui.my;
        }

        if (g_ui.is_ink) {
            /* Outline is already part of the shell. */
        } else if (g_cfg.border_style == BORDER_GLOW) {
            if (g_ui.is_mc) dr_rect_outline(wx, wy, wx + ww, wy + wh, 1.0f, c_alpha(g_ui.c_accent, 0.85f * alpha));
            else dr_round_border(wx, wy, wx + ww, wy + wh, g_ui.corner_r, 1.0f, c_alpha(g_ui.c_accent, 0.72f * alpha));
        } else if (g_cfg.border_style == BORDER_OUTLINE && !g_ui.is_mc) {
            dr_round_border(wx, wy, wx + ww, wy + wh, g_ui.corner_r, 0.75f, c_rgba(1.0f, 1.0f, 1.0f, 0.14f * alpha));
        }
    }

    dr_layer_break();

    if (g_ui.click_l) g_ui.search_focused = 0;

    if (g_ui.need_save && g_ui.drag_kind == DRAG_NONE) {
        int64_t now = get_now_ms(base);
        if (now - g_ui.last_save_ms > 600) cfg_save(base);
    }
}

/* ============================================================================
 * Classic Mode Switcher Button
 * ============================================================================ */
static void render_classic_switcher_pill(uint8_t *base) {
    uint8_t *ci = *(uint8_t **)(base + RVA_CLIENT_INSTANCE);
    if (!ci) return;
    uint8_t *gd = *(uint8_t **)(ci + OFF_CI_GUI_DATA);
    if (!gd) return;
    float real_w = *(float *)(gd + OFF_GD_WIN_SIZE_REAL);
    float real_h = *(float *)(gd + OFF_GD_WIN_SIZE_REAL + 4);
    float sw = *(float *)(gd + OFF_GD_WIN_SIZE);
    float sh = *(float *)(gd + OFF_GD_WIN_SIZE + 4);
    if (sw <= 10.0f || sh <= 10.0f) return;

    float raw_mx = *(float *)(ci + OFF_CI_CURSOR_POS);
    float raw_my = *(float *)(ci + OFF_CI_CURSOR_POS + 4);
    g_ui.mx = (real_w > 1.0f) ? (raw_mx * sw / real_w) : raw_mx;
    g_ui.my = (real_h > 1.0f) ? (raw_my * sh / real_h) : raw_my;

    compute_theme_colors();
    float tsz = 0.84f;
    float bw = dr_text_w(tr("Sidebar UI"), tsz) + 26.0f;
    float bh = 19.0f;
    float bx = sw - bw - 8.0f, by = sh - bh - 8.0f;
    uint8_t hov = hit(bx, by, bx + bw, by + bh);

    color4 pc = c_rgba(1.0f, 1.0f, 1.0f, 1.0f);
    if (g_ui.is_ink) {
        dr_ink_box(bx, by, bx + bw, by + bh, 6.0f, 1.0f, hov ? g_ui.c_accent : g_ui.c_bg, c_ink(1.0f), 1.0f);
        pc = c_ink(1.0f);
    } else if (g_ui.is_mc) {
        dr_mc_bevel_box(bx, by, bx + bw, by + bh,
                        hov ? g_ui.c_accent : c_rgba(0.18f, 0.18f, 0.20f, 0.96f),
                        c_rgba(1.0f, 1.0f, 1.0f, 0.28f), c_rgba(0.0f, 0.0f, 0.0f, 0.46f),
                        c_rgba(0.0f, 0.0f, 0.0f, 0.95f), 1.0f);
    } else {
        dr_round_rect(bx, by, bx + bw, by + bh, 5.0f, hov ? g_ui.c_accent : c_rgba(0.10f, 0.11f, 0.14f, 0.94f));
        dr_round_border(bx, by, bx + bw, by + bh, 5.0f, 0.8f, c_alpha(g_ui.c_accent, 0.85f));
    }
    dr_tab_icon(TAB_CUSTOMIZE, bx + 10.5f, by + bh * 0.5f, 3.6f, pc);
    dr_text(bx + 19.5f, by + (bh - dr_font_h(tsz)) * 0.5f - 0.1f, tr("Sidebar UI"), pc, tsz, 1u);
    dr_layer_break();

    if (hov && g_ui.click_l) {
        g_ui.click_l = 0;
        g_cfg.ui_style = UI_STYLE_SIDEBAR;
        g_ui.open_anim = 0.0f;
        cfg_save(base);
    }
}

/* ============================================================================
 * The launcher's Modules page
 *
 * The launcher writes module_edits.txt: "YORUNE1 <number>" and then one change per line,
 * "module<tab>setting<tab>value". "@on" switches the module, "@key" sets its key. A file is used once,
 * when its number is new. modules_live.txt tells the launcher how everything is set right now.
 * ============================================================================ */
#define EDITS_EVERY_MS          300
#define LIVE_EVERY_MS           1000

static int64_t  g_edits_ms, g_live_ms;
static uint32_t g_edits_seen, g_live_hash;
static uint8_t  g_edits_ready;

static int32_t parse_int(const char *s) {
    int neg = (*s == '-');
    int64_t v = 0;
    for (s += neg; *s >= '0' && *s <= '9' && v < 0x7FFFFFFF; s++) v = v * 10 + (*s - '0');
    if (v > 0x7FFFFFFF) v = 0x7FFFFFFF;
    return (int32_t)(neg ? -v : v);
}

static float parse_float(const char *s) {
    int neg = (*s == '-');
    float v = 0.0f, part = 0.1f;
    for (s += neg; *s >= '0' && *s <= '9'; s++) v = v * 10.0f + (float)(*s - '0');
    if (*s == '.') for (s++; *s >= '0' && *s <= '9'; s++, part *= 0.1f) v += (float)(*s - '0') * part;
    return neg ? -v : v;
}

/* The module's setting with this name, or nothing. */
static uint8_t *find_setting(void *mod, const char *name) {
    void **beg = *(void ***)((uint8_t *)mod + 0x48u), **end = *(void ***)((uint8_t *)mod + 0x50u);
    for (int i = 0; beg && end && beg + i < end && i < 64; i++) {
        if (beg[i] && str_eq_ci(std_str_cstr((const MsvcStdString *)beg[i]), name)) return (uint8_t *)beg[i];
    }
    return (uint8_t *)0;
}

static void apply_edit(void *mod, const char *name, const char *key, const char *value) {
    if (str_eq_ci(key, "@on")) {
        uint8_t want = parse_int(value) != 0;
        if (!str_eq_ci(name, "ClickGui") && mod_is_enabled(mod) != want) mod_set_enabled(mod, want);
        return;
    }
    if (str_eq_ci(key, "@key")) {
        int vk = parse_int(value);
        if (vk >= 0 && vk < 256) mod_set_keybind(mod, vk);
        return;
    }
    uint8_t *e = find_setting(mod, key);
    void *val = e ? *(void **)(e + 0x48u) : (void *)0;
    if (!val) return;
    void *low = *(void **)(e + 0x58u), *high = *(void **)(e + 0x60u);
    switch (*(uint32_t *)(e + 0x40u)) {
    case VT_BOOL:
        *(uint8_t *)val = parse_int(value) != 0;
        break;
    case VT_FLOAT:
        if (low && high) *(float *)val = f_clamp(parse_float(value), *(float *)low, *(float *)high);
        break;
    case VT_INT:
        if (low && high) *(int32_t *)val = i_clamp(parse_int(value), *(int32_t *)low, *(int32_t *)high);
        break;
    case VT_ENUM: {
        uint8_t *list = *(uint8_t **)(e + 0x68u);
        int64_t count = list ? (*(uint8_t **)(list + 0x10u) - *(uint8_t **)(list + 0x08u)) / 0x70 : 0;
        int32_t v = parse_int(value);
        if (v >= 0 && v < count) *(int32_t *)val = v;
        break;
    }
    }
}

static void *open_data_file(uint8_t *base, const char *name, int writing) {
    resolve_win32_apis(base);
    if (!g_ui.fn_create_file || !g_ui.fn_read_file || !g_ui.fn_write_file || !g_ui.fn_close_handle) return (void *)0;
    uint16_t dir_w[300], file_w[300];
    if (!build_data_path_w(name, dir_w, file_w, 300)) return (void *)0;
    void *h = writing ? g_ui.fn_create_file(file_w, 0x40000000u, 1u, (void *)0, 2u, 0x80u, (void *)0)
                      : g_ui.fn_create_file(file_w, 0x80000000u, 7u, (void *)0, 3u, 0x80u, (void *)0);
    return h == (void *)(intptr_t)-1 ? (void *)0 : h;
}

static void edits_poll(uint8_t *base, int64_t now) {
    if (now - g_edits_ms < EDITS_EVERY_MS) return;
    g_edits_ms = now;
    static char text[4096];
    uint32_t got = 0;
    void *h = open_data_file(base, "\\module_edits.txt", 0);
    if (h) {
        int32_t ok = g_ui.fn_read_file(h, text, sizeof(text) - 1, &got, (void *)0);
        g_ui.fn_close_handle(h);
        if (!ok) got = 0;
    }
    text[got] = 0;
    static const char head[] = "YORUNE1 ";
    int same = got > 8;
    for (int i = 0; same && i < 8; i++) same = text[i] == head[i];
    uint32_t number = same ? (uint32_t)parse_int(text + 8) : 0;
    /* What is there at the start is already in the settings the client has just loaded. */
    if (!g_edits_ready) { g_edits_ready = 1; g_edits_seen = number; return; }
    if (!number || number == g_edits_seen) return;
    /* The last line is always complete: the launcher ends the file with a dot. */
    if (got < 2 || text[got - 1] != '.') return;
    g_edits_seen = number;
    collect_all_modules(base);
    char *p = text;
    while (*p && *p != '\n') p++;
    for (uint8_t more = *p != 0; more; ) {
        char *part[3] = { ++p, 0, 0 };
        int n = 1;
        for (; *p && *p != '\n'; p++) {
            if (*p == '\r') *p = 0;
            else if (*p == '\t') { *p = 0; if (n < 3) part[n++] = p + 1; }
        }
        if (!*p) break;                       /* the dot */
        *p = 0;
        for (int i = 0; n == 3 && i < g_ui.mod_count; i++) {
            if (str_eq_ci(g_ui.mods[i].name, part[0])) { apply_edit(g_ui.mods[i].mod, g_ui.mods[i].name, part[1], part[2]); break; }
        }
    }
    g_live_ms = 0;                            /* tell the launcher right away */
}

typedef struct { void *file; uint32_t used; uint32_t hash; char buf[512]; } LiveOut;

static void live_put(LiveOut *o, const char *s) {
    for (; *s; s++) {
        o->hash = (o->hash ^ (uint8_t)*s) * 0x01000193u;
        if (!o->file) continue;
        o->buf[o->used++] = *s;
        if (o->used == sizeof(o->buf)) {
            uint32_t written = 0;
            g_ui.fn_write_file(o->file, o->buf, o->used, &written, (void *)0);
            o->used = 0;
        }
    }
}

static void live_number(LiveOut *o, int64_t v) {
    char t[24];
    int i = 23;
    uint64_t u = v < 0 ? (uint64_t)-v : (uint64_t)v;
    t[i] = 0;
    do { t[--i] = (char)('0' + u % 10); u /= 10; } while (u && i > 1);
    if (v < 0) t[--i] = '-';
    live_put(o, t + i);
}

/* Four decimals, which is finer than any slider. */
static void live_fraction(LiveOut *o, float f) {
    if (!(f > -1.0e9f && f < 1.0e9f)) f = 0.0f;
    if (f < 0.0f) { live_put(o, "-"); f = -f; }
    uint64_t v = (uint64_t)((double)f * 10000.0 + 0.5);
    live_number(o, (int64_t)(v / 10000));
    char t[6] = { '.', (char)('0' + v / 1000 % 10), (char)('0' + v / 100 % 10), (char)('0' + v / 10 % 10), (char)('0' + v % 10), 0 };
    live_put(o, t);
}

static void live_everything(LiveOut *o) {
    live_put(o, "YORUNE1\n");
    for (int m = 0; m < g_ui.mod_count; m++) {
        void *mod = g_ui.mods[m].mod;
        live_put(o, g_ui.mods[m].name);
        live_put(o, "\t@on\t");  live_number(o, mod_is_enabled(mod) != 0);
        live_put(o, "\t@key\t"); live_number(o, mod_get_keybind(mod));
        void **beg = *(void ***)((uint8_t *)mod + 0x48u), **end = *(void ***)((uint8_t *)mod + 0x50u);
        for (int i = 0; beg && end && beg + i < end && i < 64; i++) {
            uint8_t *e = (uint8_t *)beg[i];
            void *val = e ? *(void **)(e + 0x48u) : (void *)0;
            uint32_t kind = e ? *(uint32_t *)(e + 0x40u) : 99u;
            if (!val || !(kind == VT_BOOL || kind == VT_INT || kind == VT_FLOAT || kind == VT_ENUM)) continue;
            live_put(o, "\t");
            live_put(o, std_str_cstr((const MsvcStdString *)e));
            live_put(o, "\t");
            if (kind == VT_FLOAT) live_fraction(o, *(float *)val);
            else live_number(o, kind == VT_BOOL ? *(uint8_t *)val != 0 : *(int32_t *)val);
        }
        live_put(o, "\n");
    }
    live_put(o, ".");
}

static void live_poll(uint8_t *base, int64_t now) {
    if (g_live_ms != 0 && now - g_live_ms < LIVE_EVERY_MS) return;
    g_live_ms = now;
    collect_all_modules(base);
    LiveOut o;
    o.file = (void *)0; o.used = 0; o.hash = 0x811C9DC5u;
    live_everything(&o);                      /* only adds it up */
    if (o.hash == g_live_hash) return;
    uint32_t hash = o.hash;
    o.file = open_data_file(base, "\\modules_live.txt", 1);
    if (!o.file) return;
    o.used = 0;
    live_everything(&o);
    uint32_t written = 0;
    if (o.used) g_ui.fn_write_file(o.file, o.buf, o.used, &written, (void *)0);
    g_ui.fn_close_handle(o.file);
    g_live_hash = hash;
}

static void launcher_poll(uint8_t *base, int64_t now) {
    if (*(uint8_t *)(base + RVA_MODMGR_INIT) != 1u) return;
    edits_poll(base, now);
    live_poll(base, now);
}

/* ============================================================================
 * Hook Entrypoints
 * ============================================================================ */
void cgui_render_dispatch(void) {
    uint8_t *base = get_dll_base();
    g_ui.base = base;
    int64_t now = get_now_ms(base);
    cfg_poll_reload(base, now);
    launcher_poll(base, now);
    if (g_ui.prev_ms != 0) {
        int64_t diff = now - g_ui.prev_ms;
        g_ui.dt = (diff > 0) ? f_clamp((float)diff / 1000.0f, 0.001f, 0.05f) : 0.016f;
    } else g_ui.dt = 0.016f;
    g_ui.prev_ms = now;
    g_ui.time_sec += g_ui.dt;

    if (g_cfg.ui_style == UI_STYLE_CLASSIC) {
        typedef void (*fn_t)(void);
        ((fn_t)(base + RVA_CLASSIC_RENDER))();
        if (clickgui_is_open(base)) render_classic_switcher_pill(base);
        g_ui.click_l = 0; g_ui.click_r = 0; g_ui.click_m = 0; g_ui.wheel_delta = 0; g_ui.was_open = 0;
        return;
    }

    if (*(uint8_t *)(base + RVA_MODMGR_INIT) != 1u || *(uint8_t *)(base + RVA_CLICKGUI_INIT) != 1u) {
        g_ui.click_l = 0; g_ui.click_r = 0; g_ui.click_m = 0; g_ui.wheel_delta = 0;
        return;
    }

    int32_t *tr = (int32_t *)(base + RVA_TIMES_RENDERED);
    if (*tr < 10) *tr += 1;

    uint8_t *ci = *(uint8_t **)(base + RVA_CLIENT_INSTANCE);
    if (!ci) return;
    typedef void *(*get_lp_fn)(void *);
    void *lp = ((get_lp_fn)(*(void ***)ci)[OFF_CI_GET_LP_VT / 8])(ci);
    *(void **)(base + RVA_LOCAL_PLAYER) = lp;
    if (!lp) {
        void *cg = mod_get_clickgui(base);
        if (cg) mod_set_enabled(cg, 0);
        g_ui.was_open = 0;
        return;
    }

    if (!g_ui.was_open) {
        g_ui.was_open = 1;
        g_ui.open_secs = 0.0f;
        g_ui.wave_t = 0.0f;
        g_ui.open_anim = 0.0f;
        g_ui.binding_mod = (void *)0;
        g_ui.search_focused = 0;
        g_ui.drag_kind = DRAG_NONE;
        g_ui.click_l = 0; g_ui.click_r = 0; g_ui.click_m = 0; g_ui.wheel_delta = 0;
        g_items.typing = 0; g_items.wanted = IM_IDLE;
    }

    render_sidebar_ui(base);

    g_ui.click_l = 0; g_ui.click_r = 0; g_ui.click_m = 0; g_ui.wheel_delta = 0;
    *(uint8_t *)(base + RVA_SHOULD_LCLICK) = 0;
    *(uint8_t *)(base + RVA_SHOULD_RCLICK) = 0;
    *(uint8_t *)(base + RVA_RESET_START_POS) = 0;
}

/* ============================================================================
 * HUD in the ink style: module list, watermark and pop-ups
 *
 * Only used with the Yorune look. With the other looks each hook hands over to the
 * client's own drawing, so nothing changes there.
 * ============================================================================ */
#define RVA_ORIG_MODULE_LIST    0x142AC0u
#define RVA_HUD_MODULE          0x3B8460u
#define RVA_POPUPS_MODULE       0x3B84E0u
#define RVA_CAN_USE_MOVE_KEYS   0x09CDE0u
#define RVA_IS_LEFT_DOWN        0x09CE30u

#define OFF_MOD_VISIBLE         0x18u   /* "visible" setting: show in the list */
#define OFF_LIST_CLICK_TOGGLE   0x60u
#define OFF_LIST_OPACITY        0x6Cu
#define OFF_HUD_SHOW_KEYBINDS   0x67u
#define OFF_HUD_SCALE           0x74u

/* pop-up entry */
#define OFF_POP_TEXT            0x20u
#define OFF_POP_ALWAYS          0x40u
#define OFF_POP_LEFT            0x44u   /* seconds left */
#define OFF_POP_ALIVE           0x48u
#define OFF_POP_TARGET          0x4Cu   /* 1 = showing, 0 = leaving */
#define OFF_POP_FADE            0x50u

static float    g_list_anim[MAX_MODS];
static int64_t  g_list_ms, g_pop_ms, g_wm_ms;
static uint8_t  g_list_was_down;
static uint8_t  g_title_on;         /* the screen being drawn right now uses our ink title art */
static uint8_t  g_title_screen_on;  /* Minecraft's start_screen is currently visible */
static float    g_tm_x, g_tm_y, g_tm_w, g_tm_h; /* main-menu button rect when closed */
static struct { void *entry; float total; } g_pop_total[12];

/* Set up what the drawing helpers need. When require_ink is 0, allows all looks (used by main-menu panel). */
static uint8_t hud_begin_ex(uint8_t *base, int64_t now, uint8_t require_ink) {
    g_ui.base = base;
    cfg_poll_reload(base, now);
    launcher_poll(base, now);
    if (require_ink && g_cfg.panel_look != LOOK_YORUNE) return 0;
    uint8_t *ci = *(uint8_t **)(base + RVA_CLIENT_INSTANCE);
    uint8_t *gd = ci ? *(uint8_t **)(ci + OFF_CI_GUI_DATA) : (uint8_t *)0;
    if (!gd) return 0;
    float real_w = *(float *)(gd + OFF_GD_WIN_SIZE_REAL), real_h = *(float *)(gd + OFF_GD_WIN_SIZE_REAL + 4);
    g_ui.win_sw = *(float *)(gd + OFF_GD_WIN_SIZE);
    g_ui.win_sh = *(float *)(gd + OFF_GD_WIN_SIZE + 4);
    if (g_ui.win_sw <= 10.0f || g_ui.win_sh <= 10.0f || real_w <= 1.0f || real_h <= 1.0f) return 0;
    g_ui.px = g_ui.win_sw / real_w;
    g_ui.mx = *(float *)(ci + OFF_CI_CURSOR_POS) * g_ui.px;
    g_ui.my = *(float *)(ci + OFF_CI_CURSOR_POS + 4) * g_ui.win_sh / real_h;
    if (g_cfg.accent_mode == ACCENT_RAINBOW) g_ui.time_sec = (float)(now % 1000000) * 0.001f;
    compute_theme_colors();
    return 1;
}

static uint8_t hud_begin(uint8_t *base, int64_t now) {
    return hud_begin_ex(base, now, 1);
}

static float hud_dt(int64_t *last, int64_t now) {
    int64_t diff = now - *last;
    *last = now;
    return (diff > 0 && diff < 1000) ? f_min((float)diff * 0.001f, 0.05f) : 0.016f;
}

/* One step of the staircase: straight on top and on the screen side, rounded bottom-left. */
static void dr_stair(float x, float y, float x1, float y1, float r, color4 c) {
    r = f_min(r, y1 - y);
    dr_rect(x, y, x1, y1 - r, c);
    dr_rect(x + r, y1 - r, x1, y1, c);
    dr_corner_fan(x + r, y1 - r, r, 1.57079633f, c, 5);
}

/* Replaces the Arraylist module's draw function (vtable slot). */
void cgui_module_list(void *self, void *ctx) {
    uint8_t *base = get_dll_base();
    int64_t now = get_now_ms(base);
    if (!self || !hud_begin(base, now)) {
        typedef void (*orig_fn)(void *, void *);
        ((orig_fn)(base + RVA_ORIG_MODULE_LIST))(self, ctx);
        return;
    }
    if (g_title_on) return;                 /* it would cover the title screen's own buttons */
    float dt = hud_dt(&g_list_ms, now);
    uint8_t *list = (uint8_t *)self;
    uint8_t *hud = *(uint8_t **)(base + RVA_HUD_MODULE);
    float scale = hud ? f_clamp(*(float *)(hud + OFF_HUD_SCALE), 0.4f, 2.0f) : 1.0f;
    uint8_t keys = hud ? hud[OFF_HUD_SHOW_KEYBINDS] : 0;
    float alpha = f_clamp(*(float *)(list + OFF_LIST_OPACITY), 0.0f, 1.0f);

    collect_all_modules(base);
    static uint8_t order[MAX_MODS];
    static float   width[MAX_MODS], keyw[MAX_MODS];
    int n = 0;
    float sz = 0.92f * scale, ksz = 0.70f * scale;
    for (int i = 0; i < g_ui.mod_count; i++) {
        void *mod = g_ui.mods[i].mod;
        uint8_t on = mod != (void *)hud && ((uint8_t *)mod)[OFF_MOD_VISIBLE] && mod_is_enabled(mod);
        g_list_anim[i] = f_lerp(g_list_anim[i], on ? 1.0f : 0.0f, f_min(1.0f, dt * 13.0f));
        if (g_list_anim[i] < 0.02f) { if (!on) g_list_anim[i] = 0.0f; continue; }
        if (on && g_list_anim[i] > 0.995f) g_list_anim[i] = 1.0f;
        int vk = keys ? mod_get_keybind(mod) : 0;
        char kb[16];
        keyw[i] = 0.0f;
        if (vk > 0) { vk_to_name(vk, kb, sizeof(kb)); keyw[i] = dr_text_w(kb, ksz); }
        width[i] = 5.0f * scale + dr_text_w(g_ui.mods[i].name, sz) + (keyw[i] > 0.0f ? keyw[i] + 9.0f * scale : 0.0f) + 7.0f * scale;
        int j = n++;
        while (j > 0 && width[order[j - 1]] < width[i]) { order[j] = order[j - 1]; j--; }
        order[j] = (uint8_t)i;
    }

    float sw = g_ui.win_sw, rh = 12.0f * scale, line = 1.1f, r = 3.6f * scale, strip = 2.6f * scale;
    typedef uint8_t (*flag_fn)(void);
    uint8_t cursor = !((flag_fn)(base + RVA_CAN_USE_MOVE_KEYS))();
    uint8_t down = ((flag_fn)(base + RVA_IS_LEFT_DOWN))();
    void *clicked = (void *)0;

    /* Ink first and paper on top, so the rows share one outline. */
    for (int pass = 0; pass < 2; pass++) {
        float y = 0.0f;
        for (int k = 0; k < n; k++) {
            int i = order[k];
            float a = g_list_anim[i], x = sw - width[i] * a, h = rh * a;
            if (pass == 0) {
                dr_stair(x - line, y - line, sw, y + h + line, r + line, c_ink(alpha));
            } else {
                uint8_t hov = cursor && list[OFF_LIST_CLICK_TOGGLE] && hit(x, y, sw, y + h);
                dr_stair(x, y, sw, y + h, r, c_alpha(hov ? g_ui.c_card_hover : g_ui.c_bg, alpha));
                if (hov && down && !g_list_was_down) clicked = g_ui.mods[i].mod;
            }
            y += h;
        }
        if (pass == 1 && y > 0.0f) {
            dr_rect(sw - strip, 0.0f, sw, y, c_alpha(g_ui.c_accent, alpha));
            dr_rect(sw - strip - 0.8f, 0.0f, sw - strip, y, c_ink(alpha));
        }
    }
    float y = 0.0f;
    for (int k = 0; k < n; k++) {
        int i = order[k];
        float a = g_list_anim[i], x = sw - width[i] * a + 5.0f * scale, mid = y + rh * a * 0.5f;
        y += rh * a;
        if (a < 0.45f) continue;                    /* no room for text yet */
        float ta = f_clamp((a - 0.45f) * 2.0f, 0.0f, 1.0f);
        dr_text(x, mid - dr_font_h(sz) * 0.5f, g_ui.mods[i].name, c_alpha(g_ui.c_text, ta), sz, 0);
        if (keyw[i] > 0.0f) {
            char kb[16]; vk_to_name(mod_get_keybind(g_ui.mods[i].mod), kb, sizeof(kb));
            float kx = sw - 7.0f * scale - keyw[i] - 2.0f * scale;
            dr_round_rect(kx - 2.5f * scale, mid - 4.0f * scale, kx + keyw[i] + 2.5f * scale, mid + 4.0f * scale, 2.2f * scale, c_ink(ta));
            dr_text(kx, mid - dr_font_h(ksz) * 0.5f, kb, c_paper(ta), ksz, 0);
        }
    }
    dr_layer_break();
    g_list_was_down = down;
    if (clicked) mod_toggle(clicked);
}

/* Bottom-right badge: the logo, the version, and her looking over the top of it. */
uint8_t cgui_draw_watermark(void) {
    uint8_t *base = get_dll_base();
    int64_t now = get_now_ms(base);
    if (!hud_begin(base, now)) return 0;
    g_wm_ms = now;
    float lw = 58.0f, lk = lw / ART_LOGO_W, lh = ART_LOGO_H * lk;
    float vsz = 0.72f, vw = dr_text_w("26.71", vsz);
    float h = 22.0f, w = 8.0f + lw + 6.0f + vw + 9.0f + 5.0f;
    float x1 = g_ui.win_sw - 7.0f, y1 = g_ui.win_sh - 8.0f, x0 = x1 - w, y0 = y1 - h;
    if (!g_cfg.hide_mascot) {
        float k = 34.0f / ART_PEEK_H;
        DR_ART(peek, ART_PEEK_SHAPES, x0 + 8.0f, y0 - 30.0f, k, 1.0f);
    }
    dr_round_rect(x0 + 1.5f, y0 + 2.5f, x1 + 1.5f, y1 + 2.5f, 7.0f, c_ink(1.0f));
    dr_ink_box(x0, y0, x1, y1, 7.0f, 1.1f, g_ui.c_bg, c_ink(1.0f), 1.0f);
    DR_ART(logo, ART_LOGO_SHAPES, x0 + 8.0f, y0 + (h - lh) * 0.5f, lk, 1.0f);
    float px0 = x0 + 8.0f + lw + 6.0f, my = (y0 + y1) * 0.5f;
    dr_round_rect(px0, my - 5.5f, px0 + vw + 9.0f, my + 5.5f, 5.5f, c_alpha(g_ui.c_accent, 1.0f));
    dr_text(px0 + 4.5f, my - dr_font_h(vsz) * 0.5f, "26.71", c_ink(1.0f), vsz, 0);
    dr_layer_break();
    return 1;
}

/* Copies one line of at most max_w, breaking at a space when it can. Skips Minecraft colour
 * codes, which are meant for dark backgrounds. Returns where the next line starts. */
static const char *hud_wrap(const char *s, char *out, int cap, float max_w, float sz) {
    int n = 0, space_n = 0;
    const char *space_s = (const char *)0;
    while (*s && *s != '\n') {
        if ((uint8_t)s[0] == 0xC2u && (uint8_t)s[1] == 0xA7u) { s += s[2] ? 3 : 2; continue; }
        if (n == 0 && *s == ' ') { s++; continue; }
        if (*s == ' ') { space_n = n; space_s = s; }
        if (n + 1 >= cap) break;
        out[n++] = *s++;
        out[n] = '\0';
        if (((uint8_t)*s & 0xC0u) != 0x80u && dr_text_w(out, sz) > max_w) {
            if (space_s) { out[space_n] = '\0'; return space_s; }
            break;
        }
    }
    out[n] = '\0';
    return *s == '\n' ? s + 1 : s;
}

#include "tabui_26_71.h"

static float pop_total(void *entry, float left) {
    int slot = 0;
    for (int i = 0; i < 12; i++) {
        if (g_pop_total[i].entry == entry) {
            if (left > g_pop_total[i].total) g_pop_total[i].total = left;
            return g_pop_total[i].total;
        }
        if (g_pop_total[i].total < g_pop_total[slot].total) slot = i;
    }
    g_pop_total[slot].entry = entry;
    g_pop_total[slot].total = left;
    return left;
}

/* list: begin/end of the client's shared_ptr<pop-up> vector. Does the same bookkeeping as the
 * client's loop (timer, fade, "finished" flag) and draws the cards. */
/* Main-menu "Yorune Menu" button; clicking it opens the full sidebar client menu right over start_screen. */
static void render_title_client_menu(uint8_t *base, int64_t now) {
    if (!hud_begin_ex(base, now, 0)) {
        g_tm_w = 0.0f; g_tm_h = 0.0f;
        return;
    }

    if (g_ui.prev_ms != 0) {
        int64_t diff = now - g_ui.prev_ms;
        g_ui.dt = (diff > 0) ? f_clamp((float)diff / 1000.0f, 0.001f, 0.05f) : 0.016f;
    } else g_ui.dt = 0.016f;
    g_ui.prev_ms = now;
    g_ui.time_sec += g_ui.dt;

    if (g_tm_open) {
        if (*(uint8_t *)(base + RVA_MODMGR_INIT) != 1u || *(uint8_t *)(base + RVA_CLICKGUI_INIT) != 1u) {
            g_ui.click_l = 0; g_ui.click_r = 0; g_ui.click_m = 0; g_ui.wheel_delta = 0;
            return;
        }
        render_sidebar_ui(base);
        g_ui.click_l = 0; g_ui.click_r = 0; g_ui.click_m = 0; g_ui.wheel_delta = 0;
        *(uint8_t *)(base + RVA_SHOULD_LCLICK) = 0;
        *(uint8_t *)(base + RVA_SHOULD_RCLICK) = 0;
        *(uint8_t *)(base + RVA_RESET_START_POS) = 0;
        return;
    }

    /* Closed: draw one crisp Yorune button in the top-left corner of the main menu. */
    float px = 10.0f, py = 10.0f, pw = 106.0f, ph = 24.0f;
    g_tm_x = px; g_tm_y = py; g_tm_w = pw; g_tm_h = ph;
    uint8_t hov = hit(px, py, px + pw, py + ph);
    float r = g_ui.is_ink ? 7.0f : f_min(6.0f, g_ui.corner_r);
    if (g_ui.is_ink) {
        dr_round_rect(px + 1.5f, py + 2.2f, px + pw + 1.5f, py + ph + 2.2f, r, c_ink(1.0f));
        dr_ink_box(px, py, px + pw, py + ph, r, 1.1f, hov ? g_ui.c_card_hover : g_ui.c_bg, c_ink(1.0f), 1.0f);
        float lw = 54.0f, lk = lw / ART_LOGO_W;
        DR_ART(logo, ART_LOGO_SHAPES, px + 8.0f, py + (ph - ART_LOGO_H * lk) * 0.5f, lk, 1.0f);
    } else if (g_ui.is_mc) {
        dr_mc_bevel_box(px, py, px + pw, py + ph, hov ? g_ui.c_card_hover : g_ui.c_bg,
                        g_ui.c_bevel_hi, g_ui.c_bevel_lo, c_rgba(0.0f, 0.0f, 0.0f, 0.96f), 1.0f);
        dr_text(px + 9.0f, py + (ph - dr_font_h(0.84f)) * 0.5f, "Yorune", g_ui.c_text, 0.84f, 0);
    } else {
        dr_round_rect(px, py, px + pw, py + ph, r, hov ? g_ui.c_card_hover : g_ui.c_bg);
        dr_round_border(px, py, px + pw, py + ph, r, 1.0f, hov ? g_ui.c_accent : g_ui.c_border);
        dr_text(px + 9.0f, py + (ph - dr_font_h(0.84f)) * 0.5f, "Yorune", g_ui.c_text, 0.84f, 0);
    }
    float bx0 = px + pw - 36.0f, by0 = py + 5.0f, bx1 = px + pw - 7.0f, by1 = py + ph - 5.0f;
    dr_round_rect(bx0, by0, bx1, by1, 4.0f, hov ? c_ink(1.0f) : g_ui.c_accent);
    float bsz = 0.64f;
    color4 bfg = (hov && g_ui.is_ink) ? g_ui.c_bg : (hov ? c_rgba(0.98f, 0.98f, 0.98f, 1.0f) : c_rgba(0.08f, 0.08f, 0.08f, 1.0f));
    const char *menu_word = tr("MENU");
    bsz = fit_sz(menu_word, bx1 - bx0 - 3.0f, bsz);
    dr_text((bx0 + bx1 - dr_text_w(menu_word, bsz)) * 0.5f, (by0 + by1 - dr_font_h(bsz)) * 0.5f, menu_word, bfg, bsz, 0);

    if (hov && g_ui.click_l) {
        g_tm_open = 1;
        g_ui.open_secs = 0.0f;
        g_ui.wave_t = 0.0f;
        g_ui.open_anim = 0.0f;
        g_ui.binding_mod = (void *)0;
        g_ui.search_focused = 0;
        g_ui.drag_kind = DRAG_NONE;
        g_ui.wheel_delta = 0;
    }
    g_ui.click_l = 0;
    g_ui.click_r = 0;
    g_ui.click_m = 0;
    dr_layer_break();
}

uint8_t cgui_draw_popups(void **list) {
    uint8_t *base = get_dll_base();
    int64_t now = get_now_ms(base);
    if (!hud_begin(base, now)) return 0;
    float dt = hud_dt(&g_pop_ms, now);
    void *mod = *(void **)(base + RVA_POPUPS_MODULE);
    uint8_t enabled = mod ? mod_is_enabled(mod) : 0;
    float bottom = g_ui.win_sh - 12.0f - ((now - g_wm_ms < 250) ? (g_cfg.hide_mascot ? 26.0f : 56.0f) : 0.0f);
    float sz = 0.90f, lh = 10.5f;

    for (void **p = (void **)list[0]; p != (void **)list[1]; p += 2) {
        uint8_t *e = (uint8_t *)p[0];
        if (!e || (!enabled && !e[OFF_POP_ALWAYS])) continue;
        float *left = (float *)(e + OFF_POP_LEFT), *target = (float *)(e + OFF_POP_TARGET), *fade = (float *)(e + OFF_POP_FADE);
        *fade = f_lerp(*fade, *target, f_min(1.0f, dt * 10.0f));
        if (*target == 0.0f && *fade < 0.004f) e[OFF_POP_ALIVE] = 0;
        float total = pop_total(e, *left);
        if (*target == 1.0f && *left <= 0.0f && *left > -1.0f) *target = 0.0f;
        else if (*left > 0.0f && *fade > 0.9f) *left -= dt;
        if (*fade < 0.01f) continue;

        char lines[3][96];
        int n = 0;
        float tw = 0.0f, max_w = f_min(190.0f, g_ui.win_sw * 0.42f);
        const char *s = std_str_cstr((const MsvcStdString *)(e + OFF_POP_TEXT));
        while (*s && n < 3) {
            s = hud_wrap(s, lines[n], sizeof(lines[n]), max_w, sz);
            if (!lines[n][0]) continue;
            tw = f_max(tw, dr_text_w(lines[n], sz));
            n++;
        }
        if (!n) continue;
        float h = f_max(24.0f, (float)n * lh + 11.0f), w = 27.0f + tw + 10.0f;
        float a = f_clamp(*fade, 0.0f, 1.0f);
        float x0 = g_ui.win_sw - (w + 8.0f) * a, y1 = bottom, y0 = y1 - h, x1 = x0 + w;
        bottom -= (h + 7.0f) * a;

        dr_round_rect(x0 + 1.5f, y0 + 2.5f, x1 + 1.5f, y1 + 2.5f, 6.5f, c_ink(1.0f));
        dr_ink_box(x0, y0, x1, y1, 6.5f, 1.1f, g_ui.c_bg, c_ink(1.0f), 1.0f);
        dr_circle(x0 + 14.0f, y0 + 12.0f, 7.6f, g_ui.c_accent, 20);
        float ck = 9.6f / ART_CAT_H;
        DR_ART(cat, ART_CAT_SHAPES, x0 + 14.0f - ART_CAT_W * ck * 0.5f, y0 + 11.6f - 4.8f, ck, 1.0f);
        if (total > 0.01f && *left > 0.0f) {
            float bw = (w - 13.0f) * f_clamp(*left / total, 0.0f, 1.0f);
            dr_round_rect(x0 + 6.5f, y1 - 3.8f, x0 + 6.5f + bw, y1 - 2.2f, 0.8f, g_ui.c_accent);
        }
        float ty = y0 + (h - (float)n * lh) * 0.5f - (n > 1 ? 1.0f : 0.6f);
        for (int i = 0; i < n; i++)
            dr_text(x0 + 27.0f, ty + (float)i * lh + (lh - dr_font_h(sz)) * 0.5f, lines[i], g_ui.c_text, sz, 0);
    }
    dr_layer_break();
    return 1;
}

/* ============================================================================
 * Title screen
 * ============================================================================ */
#define OFF_MG_TEXTURES         0x6C8u
#define RVA_TEXTURE_LIST        0x020DD0u

static int64_t g_title_ms;
static float   g_title_wave;

static void dr_diamond(float cx, float cy, float r, color4 c) {
    dr_tri(cx - r, cy, cx, cy + r, cx + r, cy, c);
    dr_tri(cx - r, cy, cx + r, cy, cx, cy - r, c);
}

/* A blocky cloud: ink shape first, then the light shape one line smaller. */
static void dr_cloud(float x, float y, float b, float line) {
    static const uint8_t cells[3][3] = { { 2, 5, 0 }, { 1, 8, 1 }, { 0, 10, 2 } };   /* first, last, row */
    for (int pass = 0; pass < 2; pass++) {
        float g = pass ? 0.0f : line;
        for (int i = 0; i < 3; i++)
            dr_rect(x + cells[i][0] * b - g, y + cells[i][2] * b * 0.8f - g, x + cells[i][1] * b + g,
                    y + (cells[i][2] + 1) * b * 0.8f + g, pass ? c_rgba(0.985f, 0.972f, 0.94f, 1.0f) : c_ink(1.0f));
    }
}

/* Stepped hills made of blocks, drawn as columns down to the bottom of the screen. */
static void dr_hills(const uint8_t *h, int n, float block, float shift, float base_y, float line, color4 fill, color4 edge) {
    float sw = g_ui.win_sw, sh = g_ui.win_sh;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; ; i++) {
            float x = shift + (float)i * block;
            if (x > sw) break;
            float y = base_y - (float)h[i % n] * block * 0.5f;
            if (pass == 0) dr_rect(x - line, y - line, x + block + line, sh, edge);
            else           dr_rect(x, y, x + block + 0.05f, sh, fill);
        }
    }
}

static void draw_title_scene(int64_t now) {
    static const uint8_t far_h[16]  = { 2, 3, 3, 4, 5, 5, 4, 3, 3, 2, 2, 3, 4, 4, 3, 2 };
    /* tall on the left: she stands behind it, above the tile Minecraft puts there */
    static const uint8_t near_h[20] = { 6, 6, 6, 6, 6, 6, 4, 2, 0, 0, 1, 1, 0, 0, 1, 2, 2, 3, 2, 1 };
    float sw = g_ui.win_sw, sh = g_ui.win_sh, u = sh / 1080.0f;     /* sizes below are for a 1080p screen */
    float dt = hud_dt(&g_title_ms, now), t = (float)(now % 4000000) * 0.001f;
    float line = f_max(3.4f * u, g_ui.px * 2.0f);

    dr_rect(0.0f, 0.0f, sw, sh, g_ui.c_bg);

    /* sun, with printed dots fading up into it */
    float cx = sw - 300.0f * u, cy = 560.0f * u, r = 345.0f * u;
    dr_circle(cx, cy, r + line, c_ink(1.0f), 8);
    dr_circle(cx, cy, r, g_ui.c_accent, 8);
    color4 dots = c_lerp(g_ui.c_accent, c_ink(1.0f), 0.30f);
    float step = 21.0f * u;
    for (int j = 0; j < 34; j++) {
        float y = cy + r - (float)j * step * 0.5f;
        float size = (1.0f - (float)j / 34.0f) * 10.5f * u;
        for (int i = -18; i <= 18; i++) {
            float x = cx + ((float)i + ((j & 1) ? 0.5f : 0.0f)) * step;
            float dx = x - cx, dy = y - cy, lim = r - size - 2.0f * u;
            if (lim > 0.0f && dx * dx + dy * dy < lim * lim) dr_diamond(x, y, size, dots);
        }
    }

    /* dots in the top corner, so the paper is not empty */
    for (int j = 0; j < 15; j++)
        for (int i = 0; i < 40; i++) {
            float size = (9.5f - (float)i * 0.17f - (float)j * 0.55f) * u;
            if (size < 1.2f * u) break;
            dr_diamond(sw - ((float)i + ((j & 1) ? 0.5f : 0.0f)) * step, (float)j * step * 0.5f, size, g_ui.c_card_hover);
        }

    float span = sw + 460.0f * u;
    for (int i = 0; i < 3; i++) {
        static const uint8_t cy_[3] = { 34, 9, 47 }, cs_[3] = { 30, 22, 25 };
        float x = (float)i * 0.37f * span + t * (5.0f + 2.0f * (float)i) * u;
        while (x > span) x -= span;
        dr_cloud(x - 400.0f * u, (float)cy_[i] * 10.0f * u, (float)cs_[i] * u, line * 0.8f);
    }

    dr_hills(far_h, 16, 96.0f * u, -30.0f * u, 800.0f * u, line, g_ui.c_card_hover, c_ink(1.0f));

    /* her: smaller companion peeking behind the left hill */
    if (!g_cfg.hide_mascot) {
        float k = 0.420f * u, x = 22.0f * u, y = 148.0f * u;
        uint8_t over = hit(x + 40.0f * u, y, x + ART_HOOD_W * k, y + 390.0f * u)
            && !(g_tm_w > 1.0f && hit(g_tm_x, g_tm_y, g_tm_x + g_tm_w, g_tm_y + g_tm_h));
        g_title_wave = f_clamp(g_title_wave + (over ? dt : -dt) * 4.5f, 0.0f, 1.0f);
        y += f_sin(t * 1.5f) * 2.5f * u - f_sin(g_title_wave * 3.14159265f) * 10.0f * u;
        if (over) DR_ART(wave, ART_WAVE_SHAPES, x, y, k, 1.0f);
        else      DR_ART(hood, ART_HOOD_SHAPES, x, y, k, 1.0f);
    }

    /* the ground she stands behind */
    dr_hills(near_h, 20, 100.0f * u, -10.0f * u, 838.0f * u, line, c_ink(1.0f), c_ink(1.0f));
    for (int i = 0; ; i++) {
        /* a strip of accent-coloured grass along every step, with a few blocks hanging down */
        float x = -10.0f * u + (float)i * 100.0f * u, y = 838.0f * u - (float)near_h[i % 20] * 50.0f * u, b = 12.5f * u;
        if (x > sw) break;
        dr_rect(x, y, x + 100.05f * u, y + b, g_ui.c_accent);
        static const uint8_t drip[8] = { 1, 0, 2, 1, 0, 0, 1, 0 };
        for (int j = 0; j < 8; j++) {
            float d = (float)drip[(i * 3 + j) & 7] * b;
            if (d > 0.0f) dr_rect(x + (float)j * b, y + b, x + (float)(j + 1) * b, y + b + d, g_ui.c_accent);
        }
    }
    dr_end();
}

/* Called for every game screen just before the game draws it. */
void cgui_before_screen(void *scene) {
    uint8_t *base = get_dll_base();
    g_title_on = 0;
    uint8_t *info = scene ? *(uint8_t **)((uint8_t *)scene + 0x50) : (uint8_t *)0;
    uint8_t *named = info ? *(uint8_t **)(info + 8) : (uint8_t *)0;
    const char *sname = named ? std_str_cstr((const MsvcStdString *)(named + 0x20)) : "";
    if (!str_eq_ci(sname, "start_screen")) {
        if (!str_eq_ci(sname, "toast_screen") && !str_eq_ci(sname, "debug_screen")) {
            g_title_screen_on = 0;
            g_title_seen_ms = 0;
            g_tm_open = 0;
            g_tm_w = 0.0f; g_tm_h = 0.0f;
        }
        return;
    }
    g_title_screen_on = 1;
    int64_t now = get_now_ms(base);
    g_title_seen_ms = now;
    if (!hud_begin(base, now) || g_cfg.plain_title) return;
    g_title_on = 1;
    draw_title_scene(now);
}

/* Called right after orig_render_screen returns so our main-menu client panel always draws ON TOP
 * of start_screen even when the pop-up vector is empty. */
void cgui_after_screen(void *scene, void *ctx) {
    (void)ctx;
    uint8_t *base = get_dll_base();
    uint8_t *info = scene ? *(uint8_t **)((uint8_t *)scene + 0x50) : (uint8_t *)0;
    uint8_t *named = info ? *(uint8_t **)(info + 8) : (uint8_t *)0;
    if (!named || !str_eq_ci(std_str_cstr((const MsvcStdString *)(named + 0x20)), "start_screen")) return;
    if (*(uint8_t *)(base + RVA_CLICKGUI_INIT) == 1u && clickgui_is_open(base)) return;
    int64_t now = get_now_ms(base);
    g_title_screen_on = 1;
    g_title_seen_ms = now;
    render_title_client_menu(base, now);
}

/* Finds a texture's resource name the way the client does: by walking the loaded textures. */
static const char *texture_name(uint8_t *base, void **tex) {
    uint8_t *mg = *(uint8_t **)(base + RVA_MINECRAFT_GAME);
    if (!mg || !tex) return "";
    typedef uint8_t **(*list_fn)(void *);
    uint8_t **holder = ((list_fn)(base + RVA_TEXTURE_LIST))(*(void **)(mg + OFF_MG_TEXTURES));
    uint8_t *head = holder ? *holder : (uint8_t *)0;
    if (!head) return "";
    uint8_t *n = *(uint8_t **)head;
    for (int guard = 0; guard < 20000 && n != head; guard++) {
        uint8_t *t = *(uint8_t **)(n + 0x58);
        if (t && *(void **)(t + 8) == tex[1]) return std_str_cstr((const MsvcStdString *)(n + 0x28));
        uint8_t *r = *(uint8_t **)(n + 0x10);
        if (!r[0x19]) {
            n = r;
            while (!(*(uint8_t **)n)[0x19]) n = *(uint8_t **)n;
        } else {
            uint8_t *p = *(uint8_t **)(n + 8);
            while (!p[0x19] && n == *(uint8_t **)(p + 0x10)) { n = p; p = *(uint8_t **)(p + 8); }
            n = p;
        }
    }
    return "";
}

#ifdef TITLE_LOG
char g_title_log[6000];
static int g_title_log_n;
static void title_log(const char *s, float *r) {
    char e[160]; uint64_t p = str_copy(e, 120, s);
    for (int i = 0; i < 4; i++) { p = str_append(e, p, 150, " "); p = fmt_int(e, p, 150, (int)r[i]); }
    str_append(e, p, 158, "\n");
    if (str_contains_ci(g_title_log, e)) return;
    g_title_log_n = (int)str_append(g_title_log, (uint64_t)g_title_log_n, sizeof(g_title_log), e);
}
#endif

/* The stretchable box behind every button on the title screen. Returns 1 when drawn here. */
uint8_t cgui_on_nineslice(void *ctx, void **tex, float *info) {
    (void)ctx;
    if (!g_title_on || !info) return 0;
    const char *name = texture_name(g_ui.base, tex);
    float x0 = info[0], y0 = info[1], x1 = info[0x60 / 4], y1 = info[0x60 / 4 + 1];
#ifdef TITLE_LOG
    float rr[4] = { x0, y0, x1, y1 };
    title_log(name, rr);
#endif
    if (str_contains_ci(name, "focus_border")) return 1;
    if (!str_contains_ci(name, "button_borderless")) return 0;
    uint8_t strong = str_contains_ci(name, "realms");      /* its label is always white */
    uint8_t hov = str_contains_ci(name, "hover") || str_contains_ci(name, "pressed");
    float r = f_min(5.5f, (y1 - y0) * 0.3f);
    dr_round_rect(x0 + 0.6f, y0 + 1.6f, x1 + 0.6f, y1 + 1.6f, r, c_ink(1.0f));
    dr_ink_box(x0, y0, x1, y1, r, 1.0f, hov ? c_ink(1.0f) : (strong ? c_lerp(g_ui.c_accent, c_ink(1.0f), 0.12f) : g_ui.c_card), c_ink(1.0f), 1.0f);
    if (hov) dr_round_border(x0 + 1.6f, y0 + 1.6f, x1 - 1.6f, y1 - 1.6f, f_max(1.0f, r - 1.6f), 0.8f, g_ui.c_accent);
    dr_end();
    return 1;
}

/* Stand in for "call DrawUtils::setCtx" just before the game draws a screen; rsi is the screen. */
__attribute__((naked)) void cgui_before_screen_tramp(void) {
    __asm__(
        "subq $0x28, %%rsp\n"
        "call dll_set_ctx\n"
        "movq %%rsi, %%rcx\n"
        "call cgui_before_screen\n"
        "addq $0x28, %%rsp\n"
        "ret\n" :::);
}
/* Runs right around orig_render_screen(scene, ctx); restores both args of dll_set_ctx(ctx, [ci+0x678])
 * and draws our main-menu client panel cleanly on top of start_screen. */
__attribute__((naked)) void cgui_after_screen_tramp(void) {
    __asm__(
        "subq $0x38, %%rsp\n"
        "movq %%rcx, 0x20(%%rsp)\n"
        "movq %%rdx, 0x28(%%rsp)\n"
        "call *dll_orig_render_screen(%%rip)\n"
        "movq %%rax, 0x30(%%rsp)\n"
        "movq dll_client_instance(%%rip), %%rax\n"
        "testq %%rax, %%rax\n"
        "je 1f\n"
        "movq 0x678(%%rax), %%rdx\n"
        "testq %%rdx, %%rdx\n"
        "je 1f\n"
        "movq 0x28(%%rsp), %%rcx\n"
        "call dll_set_ctx\n"
        "movq 0x20(%%rsp), %%rcx\n"
        "movq 0x28(%%rsp), %%rdx\n"
        "call cgui_after_screen\n"
        "1: movq 0x30(%%rsp), %%rax\n"
        "addq $0x38, %%rsp\n"
        "ret\n" :::);
}
/* Runs ahead of the client's own drawNineslice hook, which keeps handling everything else. */
__attribute__((naked)) void cgui_nineslice_tramp(void) {
    __asm__(
        "movq %%rcx, 8(%%rsp)\n"
        "movq %%rdx, 16(%%rsp)\n"
        "movq %%r8, 24(%%rsp)\n"
        "movq %%r9, 32(%%rsp)\n"
        "subq $0x28, %%rsp\n"
        "call cgui_on_nineslice\n"
        "addq $0x28, %%rsp\n"
        "testb %%al, %%al\n"
        "jne 1f\n"
        "movq 8(%%rsp), %%rcx\n"
        "movq 16(%%rsp), %%rdx\n"
        "movq 24(%%rsp), %%r8\n"
        "movq 32(%%rsp), %%r9\n"
        "jmp dll_nineslice_hook\n"
        "1: ret\n" :::);
}
/* Jumped to from the middle of the client's render function. When the ink version drew, go on
 * after the original block; otherwise redo the two instructions the jump replaced and go back. */
__attribute__((naked)) void cgui_watermark_tramp(void) {
    __asm__(
        "call cgui_draw_watermark\n"
        "testb %%al, %%al\n"
        "jne dll_watermark_done\n"
        "movq dll_client_instance(%%rip), %%rax\n"
        "movq 0x678(%%rax), %%rax\n"
        "jmp dll_watermark_resume\n" :::);
}
__attribute__((naked)) void cgui_popups_tramp(void) {
    __asm__(
        "movq %%rsi, %%rcx\n"
        "call cgui_draw_popups\n"
        "testb %%al, %%al\n"
        "jne dll_popups_done\n"
        "movq dll_client_instance(%%rip), %%rax\n"
        "movq 0x678(%%rax), %%rax\n"
        "jmp dll_popups_resume\n" :::);
}

/* Runs on the client's own start-up thread, in place of its single GameData::init call.
 * That call fails when Minecraft has not created its window and game objects yet, and the
 * client then unloaded itself straight away. Ask again until the game is there. */
uint8_t cgui_wait_for_game(void *module) {
    uint8_t *base = get_dll_base();
    typedef uint8_t (*init_fn)(void *);
    typedef void (*sleep_fn)(uint32_t);
    init_fn init = (init_fn)(base + RVA_GAMEDATA_INIT);
    sleep_fn nap = *(sleep_fn *)(base + RVA_IAT_SLEEP);
    int found = 0;
    for (int i = 0; i < 480 && !found; i++) {       /* two minutes */
        found = init(module);
        if (!found) nap(250);
    }
    if (!found) return 0;

    /* The main object appears a few seconds before the parts it points to. Loading a config
     * switches modules on right away, and those use the parts, so wait until they are all there
     * and have stayed the same for a while. Give up after 40 seconds and carry on. */
    void *seen[3] = { 0, 0, 0 };
    int steady = 0;
    for (int i = 0; i < 400 && steady < 15; i++) {
        uint8_t *mg = *(uint8_t **)(base + RVA_MINECRAFT_GAME);
        uint8_t *ci = *(uint8_t **)(base + RVA_CLIENT_INSTANCE);
        uint8_t *gd = ci ? *(uint8_t **)(ci + OFF_CI_GUI_DATA) : (uint8_t *)0;
        void *now[3] = { mg ? *(void **)(mg + OFF_MG_CHAT_FILTER) : (void *)0, ci, gd };
        uint8_t ready = now[0] && now[1] && now[2] && *(float *)(gd + OFF_GD_WIN_SIZE) > 10.0f;
        steady = (ready && now[0] == seen[0] && now[1] == seen[1] && now[2] == seen[2]) ? steady + 1 : 0;
        for (int k = 0; k < 3; k++) seen[k] = now[k];
        nap(100);
        init(module);                               /* follow the game if it swaps an object */
    }

    /* Not in the middle of loading a world. The client used to ask the game alone, without end; but on
     * some servers the game says "loading" for as long as you play there, and the client never started.
     * You are there and the world goes on: that is no loading. Otherwise give up after 110 seconds
     * (the launcher waits 130) and carry on. */
    typedef uint8_t (*loading_fn)(void *);
    typedef uint8_t *(*player_fn)(void *);
    uint8_t *who = 0;
    int ticks = 0, goes_on = 0;
    for (int i = 0; i < 440 && goes_on < 3; i++) {
        uint8_t *mg = *(uint8_t **)(base + RVA_MINECRAFT_GAME), *ci = *(uint8_t **)(base + RVA_CLIENT_INSTANCE);
        if (!mg || !((loading_fn)(base + RVA_IS_LOADING))(mg)) break;
        if (ci && i >= 4) {                         /* most are done by now */
            uint8_t *you = (*(player_fn *)(*(uint8_t **)ci + ROOMY(VT_LOCAL_PLAYER)))(ci);
            int now = you ? *(int *)(you + OFF_TICKS) : 0;
            goes_on = you && you == who && now != ticks ? goes_on + 1 : 0;
            who = you; ticks = now;
        }
        nap(250);
        init(module);
    }
    return 1;
}

/* Returns 1 when Minecraft must ignore mouse clicks/scroll (in-game ClickGUI open,
 * main-menu Yorune menu open, or clicking directly on the top-left Yorune MENU button). */
uint8_t cgui_should_block_mouse(int button) {
    uint8_t *base = get_dll_base();
    if (*(uint8_t *)(base + RVA_CLICKGUI_INIT) == 1u && clickgui_is_open(base)) return 1;
    if (button && ((int (*)(void))(base + RVA_EMOTE_WHEEL))()) return 1;
    if (g_title_seen_ms != 0 && (get_now_ms(base) - g_title_seen_ms) < 250) {
        if (g_tm_open) return 1;
        if (button != 4 && button != 0 && g_tm_w > 1.0f && hit(g_tm_x, g_tm_y, g_tm_x + g_tm_w, g_tm_y + g_tm_h)) return 1;
    }
    return 0;
}

void cgui_on_mouse_click(int button, uint8_t is_down) {
    uint8_t *base = get_dll_base();
    if (g_title_seen_ms != 0 && (get_now_ms(base) - g_title_seen_ms) < 250 && !clickgui_is_open(base)) {
        if (g_tm_open) {
            if (button == 1) { g_ui.down_l = is_down; if (is_down) g_ui.click_l = 1; }
            else if (button == 2) { g_ui.down_r = is_down; if (is_down) g_ui.click_r = 1; }
            else if (button == 3) { g_ui.down_m = is_down; if (is_down) g_ui.click_m = 1; }
            return;
        }
        if (g_tm_w > 1.0f && hit(g_tm_x, g_tm_y, g_tm_x + g_tm_w, g_tm_y + g_tm_h)) {
            if (button == 1) { g_ui.down_l = is_down; if (is_down) g_ui.click_l = 1; }
            return;
        }
    }
    if (button == 1) { g_ui.down_l = is_down; if (is_down) g_ui.click_l = 1; }
    else if (button == 2) { g_ui.down_r = is_down; if (is_down) g_ui.click_r = 1; }
    else if (button == 3) { g_ui.down_m = is_down; if (is_down) g_ui.click_m = 1; }
    typedef void (*fn_t)(int, uint8_t);
    ((fn_t)(base + RVA_HBEXT_MOUSE_CLICK))(button, is_down);
}

void cgui_on_wheel_scroll(uint8_t direction) {
    uint8_t *base = get_dll_base();
    if (!g_ui.cfg_loaded) cfg_load(base);
    if (g_title_seen_ms != 0 && (get_now_ms(base) - g_title_seen_ms) < 250 && g_tm_open && !clickgui_is_open(base)) {
        g_ui.wheel_delta += direction ? -1 : 1;
        return;
    }
    if (!clickgui_is_open(base) && ((int (*)(int))(base + RVA_EMOTE_SCROLL))(direction)) return;
    if (g_cfg.ui_style == UI_STYLE_SIDEBAR && clickgui_is_open(base)) {
        g_ui.wheel_delta += direction ? -1 : 1;
        return;
    }
    typedef void (*fn_t)(uint8_t);
    ((fn_t)(base + RVA_CLASSIC_WHEEL))(direction);
}

uint8_t cgui_keyhook_keydown(int vk, uint8_t *cancel) {
    uint8_t *base = get_dll_base();
    if (!g_ui.cfg_loaded) cfg_load(base);
    resolve_win32_apis(base);

    uint8_t title_menu_open = (g_tm_open && g_title_seen_ms != 0 && (get_now_ms(base) - g_title_seen_ms) < 250);
    if (title_menu_open || (g_cfg.ui_style == UI_STYLE_SIDEBAR && clickgui_is_open(base))) {
        if (vk == 0x1B && title_menu_open && g_ui.binding_mod == (void *)0 && !g_ui.search_focused) {
            g_tm_open = 0;
            g_ui.drag_kind = DRAG_NONE;
            g_ui.swallow_key = 1; if (cancel) *cancel = 1; return 1;
        }
        if (vk == 'F' && g_ui.fn_get_key_state && (g_ui.fn_get_key_state(0x11) & (int16_t)0x8000)) {
            if (g_ui.active_tab >= TAB_SEED) g_ui.active_tab = TAB_COMBAT;
            g_ui.search_focused = 1; g_ui.binding_mod = (void *)0; g_items.typing = 0;
            g_ui.swallow_key = 1; if (cancel) *cancel = 1; return 1;
        }
        if (g_ui.active_tab == TAB_ITEMS && im_key(vk)) { g_ui.swallow_key = 1; if (cancel) *cancel = 1; return 1; }
        if (g_ui.binding_mod != (void *)0) {
            if (vk == 0x1B) g_ui.binding_mod = (void *)0;
            else if (vk == 0x08 || vk == 0x2E) { mod_set_keybind(g_ui.binding_mod, 0); g_ui.binding_mod = (void *)0; }
            else if (vk > 0 && vk < 0xFF) { mod_set_keybind(g_ui.binding_mod, vk); g_ui.binding_mod = (void *)0; }
            g_ui.swallow_key = 1; if (cancel) *cancel = 1; return 1;
        }
        if (g_ui.search_focused) {
            if (vk == 0x1B) {
                if (g_ui.search_len > 0) { g_ui.search[0] = '\0'; g_ui.search_len = 0; g_ui.scroll_target = 0.0f; }
                else g_ui.search_focused = 0;
            } else if (vk == 0x0D) {
                g_ui.search_focused = 0;
            } else if (vk == 0x08) {
                if (g_ui.search_len > 0) { g_ui.search[--g_ui.search_len] = '\0'; g_ui.scroll_target = 0.0f; }
            } else {
                char ch = 0;
                if (vk >= 'A' && vk <= 'Z') ch = (char)(vk + 32);
                else if (vk >= '0' && vk <= '9') ch = (char)vk;
                else if (vk == 0x20) ch = ' ';
                else if (vk == 0xBD) ch = '-';
                if (ch && g_ui.search_len + 1 < MAX_SEARCH) {
                    g_ui.search[g_ui.search_len++] = ch; g_ui.search[g_ui.search_len] = '\0';
                    g_ui.scroll_target = 0.0f;
                }
            }
            g_ui.swallow_key = 1; if (cancel) *cancel = 1; return 1;
        }
    } else {
        g_ui.binding_mod = (void *)0; g_ui.search_focused = 0; g_ui.was_open = 0;
    }

    typedef uint8_t (*fn_t)(int, uint8_t *);
    return ((fn_t)(base + RVA_HBEXT_KEYHOOK))(vk, cancel);
}

void cgui_on_key_update(int vk, uint8_t is_down, uint8_t *cancel) {
    uint8_t *base = get_dll_base();
    if (g_ui.swallow_key) { g_ui.swallow_key = 0; if (cancel) *cancel = 1; return; }
    typedef void (*fn_t)(int, uint8_t, uint8_t *);
    ((fn_t)(base + RVA_CLASSIC_KEYUPDATE))(vk, is_down, cancel);
    if (!clickgui_is_open(base)) {
        g_ui.was_open = 0; g_ui.binding_mod = (void *)0;
        g_ui.search_focused = 0; g_ui.drag_kind = DRAG_NONE;
    }
}
