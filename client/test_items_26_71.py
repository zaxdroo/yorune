#!/usr/bin/env python3
"""The Items tab: runs the menu's own code with a stand-in world, and the game's own code on the enchantments it writes.

Whether the running game shows the icons and keeps the items can only be seen in the game.
Usage: py test_items_26_71.py [folder for preview pictures]
"""
import os, re, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
ROOT = Path(__file__).resolve().parent
HARNESS = r'''
#include "clickgui_sidebar_26_71.c"
int printf(const char *, ...); int snprintf(char *, unsigned long long, const char *, ...); int atoi(const char *);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned long long, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned int);
__asm__(".globl dll_client_instance, dll_watermark_done, dll_watermark_resume, dll_set_ctx\n"
        ".globl dll_orig_render_screen, dll_nineslice_hook, dll_popups_done, dll_popups_resume\n"
        "dll_client_instance:\ndll_watermark_done:\ndll_watermark_resume:\ndll_set_ctx:\n"
        "dll_orig_render_screen:\ndll_nineslice_hook:\ndll_popups_done:\ndll_popups_resume:\n .quad 0\n");
#define N 1900
static uint8_t *g_base, *g_game, g_screen[64];
static int g_rec, g_open, g_live, g_verts, g_icons, g_bad;
static float g_col[4], g_tri[3][6]; static int g_tn;
static void stub(uint8_t *at, void *to) { at[0] = 0x48; at[1] = 0xB8; *(void **)(at + 2) = to; at[10] = 0xFF; at[11] = 0xE0; }
static float letters(const MsvcStdString *s, float sz) { float w = 0; for (const uint8_t *p = (const uint8_t *)std_str_cstr(s); *p; p++) if ((*p & 0xC0) != 0x80) w += (*p >= 0xE3 ? 9.0f : 5.2f) * sz; return w; }
static float f_w(const MsvcStdString *s, float sz, int f) { (void)f; return letters(s, sz); }
static float f_h(float sz, int f) { (void)f; return 9.0f * sz; }
static float g_box_[4] = { -1e9f, -1e9f, 1e9f, 1e9f };
static void inside(float x, float y, const char *what) { if (x < g_box_[0] - 1.5f || y < g_box_[1] - 1.5f || x > g_box_[2] + 1.5f || y > g_box_[3] + 1.5f) { if (g_bad++ < 5) printf("OUT %s %.1f %.1f\n", what, x, y); } }
static void f_text(const float *p, const MsvcStdString *s, const float *c, float sz, float a, int f, uint8_t sh) { (void)f; (void)sh;
    inside(p[0], p[1], std_str_cstr(s)); inside(p[0] + letters(s, sz), p[1] + 9.0f * sz, std_str_cstr(s));
    if (g_rec) printf("T %.2f %.2f %.3f %.3f %.3f %.3f %.3f %s\n", p[0], p[1], sz, c[0], c[1], c[2], a, std_str_cstr(s)); }
static void *f_screen(void) { return g_screen; }
static void f_begin(void *t, uint8_t a, int b, uint8_t c) { (void)t; (void)a; (void)b; (void)c; if (g_open) g_bad++; g_open = 1; g_tn = 0; }
static void f_mesh(void *a, void *b, void *c) { (void)a; (void)b; (void)c; g_open = 0; }
static void f_color(void *t, float r, float g, float b, float a) { (void)t; g_col[0] = r; g_col[1] = g; g_col[2] = b; g_col[3] = a; }
static void f_vtx(void *t, float x, float y, float z) { (void)t; (void)z; inside(x, y, "shape"); g_verts++;
    if (!g_rec) return; float *v = g_tri[g_tn++]; v[0] = x; v[1] = y; for (int i = 0; i < 4; i++) v[2 + i] = g_col[i];
    if (g_tn == 3) { g_tn = 0; printf("V"); for (int i = 0; i < 3; i++) for (int k = 0; k < 6; k++) printf(" %.3f", g_tri[i][k]); printf("\n"); } }
static void f_none(void) {}
/* the world */
static uint8_t g_list[N + 3][0x80], g_items_[N + 3][0x100], g_me[0x1000], g_mg[0x2000], g_ci[0x1000], g_sup[0x100]; static void *g_held[N + 3];
static void *g_lp, *g_civt[40], *g_bagvt[40]; static struct { void **vt; } g_bag = { g_bagvt };
static uint8_t g_slot[36][0x98]; static char g_log[8192]; static int g_ln;
#define LOG(...) (g_ln += snprintf(g_log + g_ln, sizeof(g_log) - g_ln, __VA_ARGS__))
static int item_no(const uint8_t *s) { uint8_t *i = im_item(s); return i ? (int)((i - g_items_[0]) / 0x100) : -1; }
static void *v_player(void *ci) { (void)ci; return g_lp; }
static void s_ctor(uint8_t *s) { if ((uint64_t)s & 15) g_bad++; mem_zero(s, 0x98); g_live++; }
static void s_set(uint8_t *s, const uint8_t *from) { mem_copy(s, from, 0x80); }
static void s_dtor(uint8_t *s) { (void)s; g_live--; }
static uint8_t s_most(uint8_t *s) { return item_no(s) % 3 == 0 ? 1 : 64; }
static void *s_name(const uint8_t *s, MsvcStdString *o) { static char t[64]; snprintf(t, 64, "\xC2\xA7" "bFancy Thing No. %d of the World", item_no(s)); make_std_str(o, t); return o; }
static void s_save(uint8_t *s, uint8_t *all) { uint32_t *b = *(uint32_t **)(all + 8), *e = *(uint32_t **)(all + 16); LOG("ench%d:", item_no(s)); for (; b != e; b += 2) LOG(" %u=%u", b[0], b[1]); LOG(";"); }
static void *a_ctor(int32_t *a, int at, uint8_t *b, uint8_t *c, int32_t *src) { LOG("act(%d,%d,%d) slot%d %d>%d x%d;", src[0], src[1], src[2], at, b ? item_no(b) : -1, c ? item_no(c) : -1, (b ? b : c)[0x22]); a[0] = 1; return a; }
static void a_add(void *m, int32_t *a, int z) { if (m != g_me + 0xAB0 || a[0] != 1 || z) g_bad++; }
static void *b_get(void *b, int i) { (void)b; return g_slot[i]; }
static int b_empty(void *b) { (void)b; for (int i = 0; i < 36; i++) if (!im_item(g_slot[i])) return i; return -1; }
static uint8_t b_add(void *b, uint8_t *s) { int i = b_empty(b); if (i < 0) return 0; mem_copy(g_slot[i], s, 0x98); LOG("add %d x%d;", item_no(s), s[0x22]); return 1; }
static void *p_sup(uint8_t *me) { return me == g_me ? g_sup : (void *)0; }
static void *p_tx(uint8_t *me) { return me + 0xAB0; }
static int32_t f_badread(const void *p, uint64_t n) { (void)n; return p == (void *)0x10; }
static void f_icon(void **ui, void *ci, uint8_t *s, float x, float y, float scale, int layer) {
    if (g_open || ui[2] != g_screen || ci != g_ci || layer != 90 || item_no(s) < 0) g_bad++;
    inside(x, y, "icon"); inside(x + 16 * scale, y + 16 * scale, "icon"); g_icons++;
    if (g_rec) printf("I %.2f %.2f %.2f %d %d\n", x, y, scale, item_no(s), s[0xBC]); }
static void *f_module(void *n) { (void)n; return g_game; }
static uint8_t f_canuse(void) { return 0; }
static void game(uint32_t rva, void *to) { VirtualAlloc(g_game + (rva & ~0xFFFu), 0x2000, 0x1000, 0x40); stub(g_game + rva, to); }
static void frame(void) { render_items_tab(100, 40, 370, 240, 0.86f, 1.0f); dr_layer_break(); g_ui.click_l = g_ui.click_r = 0; g_ui.wheel_delta = 0; }
static void click(float x, float y, int right) { g_ui.mx = x; g_ui.my = y; if (right) g_ui.click_r = 1; else g_ui.click_l = 1; frame(); g_ui.mx = g_ui.my = -99; }
static void say(const char *what) { g_log[g_ln] = 0; printf("R\t%s\t%s\t%s\tpick=%d count=%d level=%d on=%d live=%d bad=%d\n", what, g_log, g_ui.save_toast, g_items.pick, g_items.count, g_items.level, im_chosen(), g_live, g_bad); g_ln = 0; g_log[0] = 0; g_ui.save_toast[0] = 0; }
static void bag_clear(int full) { mem_zero(g_slot, sizeof(g_slot)); for (int i = 0; i < full; i++) { mem_copy(g_slot[i], g_list[7], 0x80); g_slot[i][0x22] = 5; } }
static void search(const char *s) { str_copy(g_ui.search, MAX_SEARCH, s); g_ui.search_len = (int)str_len(s); frame(); }
#ifndef SEED_PAGE
static BuildFacts server_; static int server_got, server_rows;
void *bots_build(int what, const void *more) { if (what == BD_ENCHANT) { server_got++; server_rows = ((const Enchants *)more)->n; } return &server_; }
#endif
int main(int argc, char **argv) {
    SetConsoleOutputCP(65001);
    g_base = VirtualAlloc(0, 0x600000, 0x3000, 0x40); g_game = VirtualAlloc(0, 0xF000000, 0x2000, 0x40);
    stub(g_base + 0x100, f_module); *(void **)(g_base + RVA_IAT_GETMODHANDLEW) = f_module; *(void **)(g_base + RVA_IAT_BADREADPTR) = f_badread;
    struct { uint32_t at; void *to; } own[] = { { RVA_GET_TESSELLATOR, f_screen }, { RVA_GET_SCREEN_CTX, f_screen }, { RVA_GET_UI_MATERIAL, f_screen }, { RVA_DRAW_SET_COLOR, f_none }, { RVA_DRAW_FLUSH, f_none },
        { RVA_TESS_BEGIN, f_begin }, { RVA_TESS_COLOR, f_color }, { RVA_TESS_VERTEX, f_vtx }, { RVA_RENDER_MESH, f_mesh }, { RVA_DRAW_TEXT, f_text }, { RVA_DRAW_GET_WIDTH, f_w }, { RVA_DRAW_GET_HEIGHT, f_h },
        { RVA_STACK_CTOR, s_ctor }, { RVA_STACK_ASSIGN, s_set }, { RVA_STACK_DTOR, s_dtor }, { RVA_ACTION_CTOR, a_ctor }, { RVA_ACTION_ADD, a_add }, { RVA_ACTION_DTOR, f_none }, { RVA_GET_SUPPLIES, p_sup },
        { RVA_GET_TRANSACTIONS, p_tx }, { RVA_OPERATOR_DELETE, f_none }, { RVA_CLOCK_NOW_MS, f_screen }, { RVA_TEXTURE_LIST, f_screen } };
    for (unsigned i = 0; i < sizeof(own) / sizeof(own[0]); i++) stub(g_base + own[i].at, own[i].to);
    game(IM_MC_ICON, f_icon); game(IM_MC_NAME, s_name); game(IM_MC_SAVE_ENCHANTS, s_save); game(IM_MC_MAX_STACK, s_most);
    for (int i = 0; i < N; i++) { char id[48]; snprintf(id, 48, i == 1234 ? "netherite_sword" : "thing_%d", i); static char ids[N][48]; str_copy(ids[i], 48, id);
        make_std_str((MsvcStdString *)(g_items_[i] + 0xD8), ids[i]); g_held[i] = g_items_[i]; *(void **)(g_list[i] + 8) = &g_held[i]; g_list[i][0x22] = 1; }
    *(void **)(g_base + RVA_CLIENT_INSTANCE) = g_ci; *(void **)g_ci = g_civt; g_civt[OFF_CI_GET_LP_VT / 8] = v_player; *(void **)(g_base + RVA_MINECRAFT_GAME) = g_mg;
    *(void **)(g_sup + 0xB8) = &g_bag; *(int *)(g_sup + 0x10) = 3; g_bagvt[0x38 / 8] = b_get; g_bagvt[0xE0 / 8] = b_empty; g_bagvt[0x58 / 8] = b_add;
    g_ui.base = g_base; cfg_init_defaults(); g_cfg.animations = 0; g_ui.active_tab = TAB_ITEMS; g_ui.mx = g_ui.my = -99; g_ui.px = 0.33f; g_ui.dt = 0.016f;
    compute_theme_colors();
    if (argc > 1) {                                     /* a picture */
        g_cfg.panel_look = (uint8_t)atoi(argv[1]); g_cfg.language = (uint8_t)atoi(argv[2]);
        cfg_set_look(g_cfg.panel_look); compute_theme_colors();
        *(void **)(g_me + 0x640) = g_list; *(void **)(g_me + 0x648) = g_list + N; g_lp = g_me; *(void **)(g_mg + 0x16B8) = g_mg;
        frame(); g_items.pick = 24; im_name(g_list[24], g_items.name, 64); for (int i = 0; i < 8; i += 2) g_items.on[i] = g_enchants[i].best; g_ui.mx = 150; g_ui.my = 90;
        color4 c = g_ui.c_bg; printf("B %.3f %.3f %.3f\n", c.r, c.g, c.b); g_rec = 1; frame(); return 0;
    }
    frame(); say("no player");
    g_lp = g_me; frame(); g_items.wanted = IM_GIVE; cgui_items_tick(0, 0); say("someone else's world");
    *(void **)(g_mg + 0x16B8) = g_mg; frame(); printf("D\t%d\n", g_items.total); say("empty list");
    *(void **)(g_me + 0x640) = (void *)0x10; *(void **)(g_me + 0x648) = (void *)0x1010; frame(); printf("D\t%d\n", g_items.total); say("unreadable list");
    *(void **)(g_me + 0x640) = g_list; *(void **)(g_me + 0x648) = g_list[N - 1] + 0x81; frame(); printf("D\t%d\n", g_items.total); say("odd list");
    *(void **)(g_me + 0x648) = g_list + N; g_box_[0] = 100; g_box_[1] = 40; g_box_[2] = 470; g_box_[3] = 280;
    g_icons = 0; frame(); printf("D\t%d\t%d\t%d\n", g_items.total, g_items.shown, g_icons); say("the list");
    g_items.wanted = IM_GIVE; cgui_items_tick(0, 0); say("give nothing");
    /* pick the first and the next cell */
    click(115, 55, 0); say("click"); click(140, 55, 0); say("click 2");
    g_items.count = 10; bag_clear(0); g_items.wanted = IM_GIVE; cgui_items_tick(0, 0); say("give 10"); cgui_items_tick(0, 0); say("once only");
    g_items.pick = 3; g_items.count = 3; bag_clear(34); g_items.wanted = IM_GIVE; cgui_items_tick(0, 0); say("give 3 swords, 2 slots");
    g_items.wanted = IM_GIVE; cgui_items_tick(0, 0); say("full"); bag_clear(0);
    click(115, 55, 1); cgui_items_tick(0, 0); say("right click");
    search("netherite sword"); printf("D\t%d\t%d\n", g_items.shown, g_items.place[0]); search("no. 77 of"); printf("D\t%d\t%d\n", g_items.shown, g_items.place[0]); search("zzz"); printf("D\t%d\n", g_items.shown); search(""); printf("D\t%d\n", g_items.shown);
    /* levels */
    g_items.typing = 1; g_items.typed[0] = 0; im_key('2'); im_key('5'); im_key(0x65); im_key(0x0D); say("typed 255");
    g_items.typing = 1; g_items.typed[0] = 0; for (int i = 0; i < 7; i++) im_key('9'); im_key(0x0D); say("typed 99999"); printf("D\t%d\n", im_key('5'));
    /* enchantments by clicking the first row of the list, then the same with another level */
    float px = 470 - f_clamp(370 * 0.46f, 138, 200) + 20, ey = 40 + 53 + 31 + 4; g_items.level = 32767;
    click(px, ey, 0); printf("D\t%d\n", g_items.on[0]); g_items.level = 7; click(px, ey, 0); printf("D\t%d\n", g_items.on[0]); click(px, ey, 0); printf("D\t%d\n", g_items.on[0]);
    float by = 280 - 4 - 32 + 6;
    click(px, by, 0); say("ultimate"); g_items.pick = 4; g_items.count = 1; click(px, by + 16, 0); cgui_items_tick(0, 0); say("give ultimate");
    click(px + 90, by + 16, 0); bag_clear(5); cgui_items_tick(0, 0); say("enchant held"); bag_clear(2); g_items.wanted = IM_ENCHANT_HELD; cgui_items_tick(0, 0); say("empty hand");
    bag_clear(5); server_.enchant = EN_DONE; server_got = 0; g_items.wanted = IM_ENCHANT_HELD; cgui_items_tick(0, 0); say("server does it"); printf("D\t%d\t%d\n", server_got, server_rows); server_.enchant = EN_BUSY; g_items.wanted = IM_ENCHANT_HELD; cgui_items_tick(0, 0); int again_ = g_items.wanted == IM_ENCHANT_HELD; server_.enchant = EN_EMPTY; cgui_items_tick(0, 0); say("server empty"); printf("D\t%d\t%d\n", again_, g_items.wanted); server_.enchant = EN_NO_WAY;
    click(px + 90, by, 0); say("clear");
    /* the list changes between the click and the tick */
    g_items.wanted = IM_GIVE; *(void **)(g_me + 0x640) = g_list + 1; cgui_items_tick(0, 0); say("list replaced"); frame(); say("new list"); *(void **)(g_me + 0x640) = g_list;
    /* scrolling to the end, all looks, all languages, many sizes: nothing may leave its place */
    frame(); g_ui.mx = 150; g_ui.my = 100; g_ui.wheel_delta = 9999; g_icons = 0; frame(); printf("D\t%d\t%d\n", g_icons > 30, (int)(g_items.scroll / 20));
    g_ui.mx = 400; g_ui.my = 180; g_ui.wheel_delta = 999; frame(); printf("D\t%d\n", g_items.below > 100); g_items.pick = 9; im_name(g_list[9], g_items.name, 64);
    for (int l = 0; l < 3; l++) for (int k = 0; k < 8; k++) for (int w = 206; w < 560; w += 29) for (int h = 170; h < 340; h += 23) {
        cfg_set_look((uint8_t)l); g_cfg.language = (uint8_t)k; compute_theme_colors(); g_box_[2] = 100 + w; g_box_[3] = 40 + h; g_ui.mx = 100 + w * 0.3f; g_ui.my = 90; g_items.scroll_to = (float)(w * 3); g_items.on[k] = 32767;
        render_items_tab(100, 40, w, h, 0.86f, 1.0f); dr_layer_break(); }
    say("every size");
    return 0;
}
'''


def build(tmp):
    exe = tmp / "items.exe"; (tmp / "h.c").write_text(HARNESS, encoding="utf-8")
    subprocess.run(["gcc", "-O1", "-w", "-I", str(ROOT), "-o", str(exe), str(tmp / "h.c"), "-Wl,--allow-multiple-definition"], check=True)
    return exe


def picture(exe, look, lang, out, more=()):
    from PIL import Image, ImageDraw, ImageFont
    k = 4; W, H = 390, 260; at = lambda x, y: ((x - 90) * k, (y - 30) * k)
    lines = subprocess.run([str(exe), str(look), str(lang), *more], capture_output=True).stdout.decode("utf-8").splitlines()
    img = None
    fonts = {}
    for l in lines:
        kind, _, rest = l.partition(" "); p = rest.split(" ")
        if kind == "B": img = Image.new("RGBA", (W * k, H * k), tuple(int(float(c) * 255) for c in p) + (255,))
        elif kind == "V":
            v = [float(c) for c in p]; pts = [at(v[i], v[i + 1]) for i in (0, 6, 12)]; c = [sum(v[i + j] for i in (2, 8, 14)) / 3 for j in range(4)]
            x0, y0 = int(min(q[0] for q in pts)), int(min(q[1] for q in pts)); x1, y1 = int(max(q[0] for q in pts)) + 2, int(max(q[1] for q in pts)) + 2
            lay = Image.new("RGBA", (x1 - x0, y1 - y0)); ImageDraw.Draw(lay).polygon([(a - x0, b - y0) for a, b in pts], fill=tuple(int(max(0, min(1, q)) * 255) for q in c))
            img.alpha_composite(lay, (max(x0, 0), max(y0, 0)))
        elif kind == "T":
            q = rest.split(" ", 7); sz = float(q[2]); f = fonts.setdefault(sz, ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf" if lang < 6 else "C:/Windows/Fonts/msyh.ttc", int(9 * sz * k * 0.98)))
            ImageDraw.Draw(img).text(at(float(q[0]), float(q[1]) - 1), q[7], font=f, fill=tuple(int(float(c) * 255) for c in q[3:7]))
        elif kind == "I":
            x, y, s, n, shine = float(p[0]), float(p[1]), float(p[2]), int(p[3]), int(p[4]); a, b = at(x + 2, y + 2), at(x + 16 * s - 2, y + 16 * s - 2)
            ImageDraw.Draw(img).rectangle([a, b], fill=((n * 67) % 200 + 40, (n * 131) % 200 + 40, (n * 29) % 200 + 40, 255), outline=(180, 90, 255, 255) if shine else None, width=4)
    img.convert("RGB").save(out)


def enchantments():
    """Lets the game's own code save the list and read it back."""
    import pefile, mmap
    from unicorn import Uc, UC_ARCH_X86, UC_MODE_64, UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED
    from unicorn.x86_const import UC_X86_REG_RAX, UC_X86_REG_R8, UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_RIP, UC_X86_REG_RSP
    GAME, G = Path(r"C:\XboxGames\Minecraft for Windows\Content\Minecraft.Windows.exe"), 0x140000000
    with open(GAME, "rb") as f: mm = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    pe = pefile.PE(str(GAME), fast_load=True); secs = [(s.VirtualAddress, s.SizeOfRawData, s.PointerToRawData) for s in pe.sections]
    mu = Uc(UC_ARCH_X86, UC_MODE_64); HEAP = 0x10000000; top = [HEAP + 0x1000]
    for a, n in ((HEAP, 0x400000), (0x200000, 0x100000), (0x7FF00000, 0x1000), (0, 0x1000)): mu.mem_map(a, n)
    q = lambda a, v: mu.mem_write(a, struct.pack("<Q", v)); u = lambda a: struct.unpack("<Q", bytes(mu.mem_read(a, 8)))[0]
    def alloc(n): at = top[0]; top[0] += (n + 31) & ~15; return at
    def library():                                                                       # memcmp and friends: the file holds their names there
        at = mu.reg_read(UC_X86_REG_RIP); v, rs, raw = next(x for x in secs if x[0] <= at < x[0] + x[1]); o = raw + at - v + 2
        name = mm[o:o + 40].split(b"\0")[0].decode(); a, b, n = (mu.reg_read(r) for r in (UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_R8))
        for at in {p for x in (a, b) for p in (x & ~0xFFF, (x + n) & ~0xFFF)}:
            if not any(lo <= at <= hi for lo, hi, _ in mu.mem_regions()): page(mu, 0, at, 1, 0, None)
        if name == "memcmp":
            x, y = bytes(mu.mem_read(a, n)), bytes(mu.mem_read(b, n)); ret((x > y) - (x < y) & 0xFFFFFFFF)
        elif name in ("memcpy", "memmove"): mu.mem_write(a, bytes(mu.mem_read(b, n))); ret(a)
        elif name == "memset": mu.mem_write(a, bytes([b & 255]) * n); ret(a)
        else: raise SystemExit(f"the game calls {name}")
    def page(mu_, kind, at, size, value, _):
        p = at & ~0xFFF
        if not G <= p < G + 0x20000000: return False
        mu_.mem_map(p, 0x2000 if (at + max(size, 1) - 1) & ~0xFFF != p else 0x1000)
        for v, rs, raw in secs:
            for x in range(0, 0x2000 if (at + max(size, 1) - 1) & ~0xFFF != p else 0x1000, 0x1000):
                if v <= p + x - G < v + rs: mu_.mem_write(p + x, mm[raw + p + x - G - v:raw + min(p + x - G - v + 0x1000, rs)])
        return True
    mu.hook_add(UC_HOOK_MEM_UNMAPPED, page)
    mu.mem_map(0x10800000, 0x800000); mu.mem_write(0x10800000, b"\xc3" * 0x800000); mu.mem_write(0x7FF00000, b"\xc3" * 0x100); mu.hook_add(UC_HOOK_CODE, lambda *a: library(), begin=0x10800000, end=0x10FFFFFF)
    S = 0x7FF00000; table, owner = alloc(64), alloc(16); q(table + 8, S + 0x10), q(table + 16, S + 0x20), q(owner, table)
    mu.mem_write(S + 0x100, b"\xff\xe0")                                                 # jmp rax, for the checked calls
    def ret(value): mu.reg_write(UC_X86_REG_RAX, value)                                  # the "ret" itself is in memory
    mu.hook_add(UC_HOOK_CODE, lambda *a: ret(alloc(mu.reg_read(UC_X86_REG_RDX))), begin=S + 0x10, end=S + 0x10)
    mu.hook_add(UC_HOOK_CODE, lambda *a: ret(0), begin=S + 0x20, end=S + 0x20)
    mu.hook_add(UC_HOOK_CODE, lambda *a: ret(0x200), begin=S + 0x30, end=S + 0x30)       # the item's enchantment slot
    def put(at, data):
        p = at & ~0xFFF
        page(mu, 0, at, 8, 0, None); mu.mem_write(at, data)
    put(0x15390BBF8, struct.pack("<Q", owner))
    # every checked call goes through one pointer: find it in the function itself
    from capstone import Cs, CS_ARCH_X86, CS_MODE_64
    code = next(mm[raw + 0x32789F0 - v:raw + 0x32789F0 - v + 398] for v, rs, raw in secs if v <= 0x32789F0 < v + rs)
    for i in Cs(CS_ARCH_X86, CS_MODE_64).disasm(code, G + 0x32789F0):
        if i.mnemonic == "call" and "rip" in i.op_str: guard = i.address + i.size + int(re.search(r"\+ (0x\w+)", i.op_str).group(1), 16)
    if (guard & ~0xFFF) == (0x15390BBF8 & ~0xFFF): mu.mem_write(guard, struct.pack("<Q", S + 0x100))
    else: put(guard, struct.pack("<Q", S + 0x100))
    # an item that says "any slot", and a stack holding it
    item, itable, held, stack = alloc(0x300), alloc(0x800), alloc(16), alloc(0x100)
    for i in range(0, 0x800, 8): q(itable + i, S + 0x30)
    q(item, itable), q(held, item), q(stack + 8, held)
    src = (ROOT / "itemmenu_26_71.h").read_text(encoding="utf-8")
    rows = [(int(a), int(b)) for a, b in re.findall(r'\{ (\d+), "[^"]+", (\d+) \}', src)]
    assert sorted(a for a, _ in rows) == list(range(42)), "an enchantment is missing or listed twice"
    want = {a: 32767 if a % 5 else b or 1 for a, b in rows}
    lst = alloc(8 * 42); mu.mem_write(lst, b"".join(struct.pack("<II", a, l) for a, l in want.items()))
    every = alloc(0x60); q(every + 8, lst), q(every + 16, lst + 8 * 42), q(every + 24, lst + 8 * 42)
    def call(rva, *args):
        sp = 0x2F0000 - 0x108; q(sp, 0x2FF000); mu.reg_write(UC_X86_REG_RSP, sp)
        for r, v in zip((UC_X86_REG_RCX, UC_X86_REG_RDX), args): mu.reg_write(r, v)
        try: mu.emu_start(G + rva, 0x2FF000, count=3_000_000)
        except Exception as e: raise SystemExit(f"{e}: at {mu.reg_read(UC_X86_REG_RIP):#x}, called from {u(mu.reg_read(UC_X86_REG_RSP)):#x}")
        assert mu.reg_read(UC_X86_REG_RIP) == 0x2FF000, hex(mu.reg_read(UC_X86_REG_RIP))
    call(0x32789F0, stack, every)
    back = alloc(0x80); call(0x3278890, stack, back)
    got = {}
    for part in range(3):
        a, b = u(back + 8 + 24 * part), u(back + 16 + 24 * part)
        for at in range(a, b, 8): k, l = struct.unpack("<Bxxxi", bytes(mu.mem_read(at, 8))); got[k] = l
    return want, got


def main():
    bad = []
    def check(what, ok, detail=""):
        print(("ok    " if ok else "WRONG ") + what + ("" if ok else f"  {detail}")); bad.append(what) if not ok else None
    with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor() as pool:
        game = pool.submit(enchantments); exe = build(Path(t)); run = subprocess.run([str(exe)], capture_output=True)
        out = run.stdout.decode("utf-8", "replace"); lines = out.splitlines()
        check("runs to the end", run.returncode == 0, (hex(run.returncode & 0xFFFFFFFF), lines[-3:]))
        R = {l.split("\t")[1]: l.split("\t")[2:] for l in lines if l.startswith("R\t")}; D = [tuple(int(x) for x in l.split("\t")[1:]) for l in lines if l.startswith("D\t")]
        log = lambda k: R.get(k, ["?", "?", "?"])[0]; toast = lambda k: R.get(k, ["?", "?", "?"])[1]; state = lambda k: R.get(k, ["?", "?", "?"])[2]
        check("does nothing without a world", log("no player") == "" and log("someone else's world") == "" and toast("someone else's world") == "Only in your own worlds", R.get("someone else's world"))
        check("empty, unreadable and odd lists show nothing", D[:3] == [(0,)] * 3, D[:3])
        check("shows the whole list", D[3][:2] == (1900, 1900) and D[3][2] > 50, D[3])
        check("nothing picked: nothing given", log("give nothing") == "" and toast("give nothing") == "Pick an item first", R["give nothing"])
        check("a click picks", "pick=0 " in state("click") and "pick=1 " in state("click 2"), (state("click"), state("click 2")))
        check("gives 10 in one stack, reported once", log("give 10") == "act(99999,255,0) slot0 1>-1 x10;add 1 x10;" and toast("give 10") == "Given!", R["give 10"])
        check("one click gives once", log("once only") == "", R["once only"])
        check("items that do not stack come one by one, until the bag is full", log("give 3 swords, 2 slots") == "act(99999,255,0) slot0 3>-1 x1;add 3 x1;" * 2 and toast("give 3 swords, 2 slots") == "Inventory full", R["give 3 swords, 2 slots"])
        check("a full bag gives nothing", log("full") == "" and toast("full") == "Inventory full", R["full"])
        check("a right click gives", "add 0 x1;" in log("right click"), R["right click"])
        check("search by id, by name, no match, cleared", D[4:8] == [(1, 1234), (1, 77), (0,), (1900,)], D[4:8])
        check("typed levels, at most 32767", "level=255 " in state("typed 255") and "level=32767 " in state("typed 99999") and D[8] == (0,), (state("typed 255"), state("typed 99999"), D[8]))
        check("a click on an enchantment: on, other level, off", D[9:12] == [(32767,), (7,), (0,)], D[9:12])
        check("Ultimate sets 40, not the two curses", "on=40 " in state("ultimate"), state("ultimate"))
        e = log("give ultimate"); check("they are on the item before it is reported", e.startswith("ench4: 9=32767") and e.index("ench4") < e.index("act(") and " 27=" not in e and "add 4 x1;" in e, e)
        h = log("enchant held"); check("held item: out, changed, back in", re.sub(r"ench7:[^;]*;", "E;", h) == "act(0,0,0) slot3 7>-1 x5;act(99999,255,0) slot0 -1>7 x5;E;act(99999,255,0) slot0 7>-1 x5;act(0,0,0) slot3 -1>7 x5;" and toast("enchant held") == "Enchanted!", h)
        check("an empty hand is left alone", log("empty hand") == "" and toast("empty hand") == "Hold an item first", R["empty hand"])
        check("Clear", "on=0 " in state("clear"), state("clear"))
        check("a replaced list cancels the click", log("list replaced") == "" and "pick=-1 " in state("new list"), (R["list replaced"], state("new list")))
        check("scrolls both lists to the end", D[14][0] == 1 and D[14][1] > 150 and D[15] == (1,), D[14:])
        check("in a world of your own the server enchants what you hold: nothing is changed on your side alone; while it is busy it is asked again", log("server does it") == "" and toast("server does it") == "Enchanted!" and D[12] == (1, 40) and D[13] == (1, 0) and toast("server empty") == "Hold an item first", (R["server does it"], D[12:14]))
        check("every stack made is freed, icons only between shapes, nothing outside its place", state("every size").endswith("live=0 bad=0") and "OUT" not in out, (state("every size"), [l for l in lines if l.startswith("OUT")][:5]))
        want, got = game.result(); check("the game's own code reads back all 42 enchantments", got == want, {k: (want.get(k), got.get(k)) for k in want if want.get(k) != got.get(k)})
        if len(sys.argv) > 1:
            Path(sys.argv[1]).mkdir(exist_ok=True)
            for f in [pool.submit(picture, exe, look, lang, Path(sys.argv[1]) / f"items_{look}_{lang}.png") for look, lang in ((2, 0), (1, 0), (0, 0), (2, 4))]: f.result()
    print("all good" if not bad else f"{len(bad)} WRONG"); return 1 if bad else 0


if __name__ == "__main__": sys.exit(main())
