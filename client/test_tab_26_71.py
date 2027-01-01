#!/usr/bin/env python3
"""The Tab UI: runs the menu's own code with stand-in modules, presses arrow keys and looks at what happens and what is drawn.

How it looks over the running game can only be seen in the game.
Usage: py test_tab_26_71.py [folder for preview pictures]
"""
import json, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
ROOT = Path(__file__).resolve().parent
LAUNCHER = next(p for p in (ROOT / "yorune-launcher", ROOT.parent / "launcher") if p.is_dir())
MODULES = json.loads((LAUNCHER / "assets/modules.json").read_text(encoding="utf-8"))
LEFT, UP, RIGHT, DOWN, HELD = 0x25, 0x26, 0x27, 0x28, 320
HARNESS = r'''
#define TEST_BASE g_base
#include "clickgui_sidebar_26_71.c"
void *bots_build(int what, const void *more) { (void)what; (void)more; return 0; }
int printf(const char *, ...); int scanf(const char *, ...); int strcmp(const char *, const char *); void *calloc(unsigned long long, unsigned long long);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned long long, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned int);
__asm__(".globl dll_client_instance, dll_watermark_done, dll_watermark_resume, dll_set_ctx\n"
        ".globl dll_orig_render_screen, dll_nineslice_hook, dll_popups_done, dll_popups_resume\n"
        "dll_client_instance:\ndll_watermark_done:\ndll_watermark_resume:\ndll_set_ctx:\n"
        "dll_orig_render_screen:\ndll_nineslice_hook:\ndll_popups_done:\ndll_popups_resume:\n .quad 0\n");
typedef struct { const char *name, *tip; int cat, first, count, key; } M; typedef struct { const char *name, *tip; int kind; double value, low, high; const char *choices; } S;
#include "data.h"
typedef struct { void **vt; uint8_t rest[0x100]; int on, no; } Mod;
static uint8_t g_screen[64], g_ci[0x1000], g_gd[0x100]; static Mod *g_mod; static int64_t g_now = 1000000; static int g_play = 1, g_rec, g_open, g_bad, g_shapes, g_freed;
static float g_col[4], g_tri[3][6]; static int g_tn; static float g_low, g_right; static void *g_vt[40];
static void stub(uint8_t *at, void *to) { at[0] = 0x48; at[1] = 0xB8; *(void **)(at + 2) = to; at[10] = 0xFF; at[11] = 0xE0; }
static float letters(const MsvcStdString *s, float sz) { float w = 0; for (const uint8_t *p = (const uint8_t *)std_str_cstr(s); *p; p++) if ((*p & 0xC0) != 0x80) w += (*p >= 0xE3 ? 9.0f : (*p == 'i' || *p == 'l' || *p == ' ' || *p == 't' ? 3.0f : 5.4f)) * sz; return w; }
static float f_w(const MsvcStdString *s, float sz, int f) { (void)f; return letters(s, sz); }
static float f_h(float sz, int f) { (void)f; return 9.0f * sz; }
static void inside(float x, float y, const char *what) { if (!(x > -6.0f && y > -1.5f && x < g_ui.win_sw + 1.5f && y < g_ui.win_sh + 1.5f)) { if (g_bad++ < 5) printf("OUT %s %.1f %.1f\n", what, x, y); } if (y > g_low) g_low = y; if (x > g_right) g_right = x; }
static void f_text(const float *p, const MsvcStdString *s, const float *c, float sz, float a, int f, uint8_t sh) { (void)f; (void)sh; if (g_open) g_bad += 0;
    inside(p[0], p[1], std_str_cstr(s)); inside(p[0] + letters(s, sz), p[1] + 9.0f * sz, std_str_cstr(s));
    if (g_rec) printf("T %.2f %.2f %.3f %.3f %.3f %.3f %.3f %s\n", p[0], p[1], sz, c[0], c[1], c[2], a, std_str_cstr(s)); }
static void *f_screen(void) { return g_screen; }
static void f_begin(void *t, uint8_t a, int b, uint8_t c) { (void)t; (void)a; (void)b; (void)c; if (g_open) g_bad++; g_open = 1; g_tn = 0; }
static void f_mesh(void *a, void *b, void *c) { (void)a; (void)b; (void)c; g_open = 0; if (g_rec) printf("M\n"); }
static void f_color(void *t, float r, float g, float b, float a) { (void)t; g_col[0] = r; g_col[1] = g; g_col[2] = b; g_col[3] = a; if (!(a >= -0.001f && a <= 1.001f)) { if (g_bad++ < 5) printf("OUT alpha %.3f\n", a); } }
static void f_vtx(void *t, float x, float y, float z) { (void)t; (void)z; inside(x, y, "shape"); g_shapes++; float *v = g_tri[g_tn++]; v[0] = x; v[1] = y; for (int i = 0; i < 4; i++) v[2 + i] = g_col[i];
    if (g_tn < 3) return; g_tn = 0;
    float cr = (g_tri[1][0] - g_tri[0][0]) * (g_tri[2][1] - g_tri[0][1]) - (g_tri[1][1] - g_tri[0][1]) * (g_tri[2][0] - g_tri[0][0]); if (cr > 0.02f && g_tri[0][5] + g_tri[1][5] + g_tri[2][5] > 2.9f) { if (g_bad++ < 5) printf("OUT the game would not show this triangle %.1f %.1f (%.3f)\n", x, y, cr); }
    if (g_rec) { printf("V"); for (int i = 0; i < 3; i++) for (int k = 0; k < 6; k++) printf(" %.3f", g_tri[i][k]); printf("\n"); } }
static void f_none(void) {}
static int64_t f_now(void) { return g_now; }
static uint8_t f_play(void) { return (uint8_t)g_play; }
static uint8_t f_yes(void *e) { (void)e; return 1; }
static MsvcStdString *m_name(Mod *m, MsvcStdString *o) { make_std_str(o, g_m[m->no].name); return o; }
static void f_free(void *p, uint64_t n) { (void)p; (void)n; g_freed++; }
static MsvcStdString *m_tip(Mod *m) { static MsvcStdString s; make_std_str(&s, g_m[m->no].tip); return &s; }
static int m_key(Mod *m) { return g_m[m->no].key; }
static uint8_t m_is(Mod *m) { return (uint8_t)m->on; }
static void m_toggle(Mod *m) { m->on ^= 1; printf("E toggle %s %d\n", g_m[m->no].name, m->on); }
static void frame(void) { g_open = 0; g_low = 0; g_right = 0; cgui_tab_render(); if (g_open) g_bad++; }
static void say(void) { uint8_t *all[TU_MOST_SETTINGS]; int n = g_tu.mod ? tu_settings(g_base, g_tu.mod, all) : 0; char v[40] = "-"; uint8_t *e = n && g_tu.setting < n ? all[g_tu.setting] : 0;
    if (e) { if (*(uint32_t *)(e + 0x40) == VT_BOOL) { v[0] = (char)('0' + **(uint8_t **)(e + 0x48)); v[1] = 0; } else tu_value(e, v, 40); }
    static int m[MAX_MODS]; int on, k = tu_modules(g_tu.cat, m, &on);
    printf("S %d %d %d %d %d %d|%s|%s|%s|%.2f|%.2f|%.2f\n", g_tu.level, g_tu.cat, g_tu.module[g_tu.cat], g_tu.setting, g_tu.edit, g_bad, k ? g_ui.mods[m[g_tu.module[g_tu.cat]]].name : "", e ? std_str_cstr((void *)e) : "", v, *(float *)(g_base + CGUI_SECTION_RVA + TU_HUD_ROWS), g_low, g_right); }
int main(void) {
    SetConsoleOutputCP(65001); g_base = VirtualAlloc(0, 0x600000, 0x3000, 0x40);
    struct { uint32_t at; void *to; } own[] = { { RVA_GET_TESSELLATOR, f_screen }, { RVA_GET_SCREEN_CTX, f_screen }, { RVA_GET_UI_MATERIAL, f_screen }, { RVA_DRAW_SET_COLOR, f_none }, { RVA_DRAW_FLUSH, f_none },
        { RVA_TESS_BEGIN, f_begin }, { RVA_TESS_COLOR, f_color }, { RVA_TESS_VERTEX, f_vtx }, { RVA_RENDER_MESH, f_mesh }, { RVA_DRAW_TEXT, f_text }, { RVA_DRAW_GET_WIDTH, f_w }, { RVA_DRAW_GET_HEIGHT, f_h },
        { RVA_CLOCK_NOW_MS, f_now }, { RVA_CAN_USE_MOVE_KEYS, f_play }, { RVA_SETTING_SHOULD_SHOW, f_yes }, { RVA_ENUM_SHOULD_SHOW, f_yes }, { RVA_OPERATOR_DELETE, f_free } };
    for (unsigned i = 0; i < sizeof(own) / sizeof(own[0]); i++) stub(g_base + own[i].at, own[i].to);
    g_vt[1] = m_name; g_vt[4] = m_key; g_vt[0xC0 / 8] = m_toggle; g_vt[0xC8 / 8] = m_is; g_vt[0xF0 / 8] = m_tip;
    int n = sizeof(g_m) / sizeof(g_m[0]); g_mod = calloc(n, sizeof(Mod)); uint8_t *head = calloc(1, 0x40), *prev = head; head[0x19] = 1; *(void **)head = head; *(void **)(head + 0x10) = head;
    for (int i = 0; i < n; i++) {
        Mod *m = g_mod + i; m->vt = g_vt; m->no = i; m->on = i % 7 == 1; *(int *)((uint8_t *)m + 0x1C) = g_m[i].cat;
        uint8_t **list = calloc(g_m[i].count + 1, 8); *(void **)((uint8_t *)m + 0x48) = list; *(void **)((uint8_t *)m + 0x50) = list + g_m[i].count;
        for (int k = 0; k < g_m[i].count; k++) { S *s = &g_s[g_m[i].first + k]; uint8_t *e = calloc(1, 0xB8); list[k] = e; make_std_str((void *)e, s->name); make_std_str((void *)(e + 0x20), s->tip); *(int *)(e + 0x40) = s->kind;
            uint8_t *v = calloc(4, 8); *(void **)(e + 0x48) = v;
            if (s->kind == VT_BOOL) *v = s->value != 0; else if (s->kind == VT_FLOAT) { *(float *)v = s->value; *(float *)(v + 8) = s->low; *(float *)(v + 16) = s->high; } else { *(int *)v = s->value; *(int *)(v + 8) = s->low; *(int *)(v + 16) = s->high; }
            *(void **)(e + 0x58) = v + 8; *(void **)(e + 0x60) = v + 16;
            if (s->kind == VT_ENUM) { uint8_t *d = calloc(1, 0x20), *t = calloc(16, 0x70); int c = 0; for (const char *p = s->choices; *p; p += str_len(p) + 1) make_std_str((void *)(t + 0x70 * c++), p); *(void **)(d + 8) = t; *(void **)(d + 0x10) = t + 0x70 * c; *(void **)(e + 0x68) = d; } }
        uint8_t *node = calloc(1, 0x40); *(void **)node = head; *(void **)(node + 0x10) = head; *(void **)(node + 8) = prev; *(void **)(node + 0x20) = m; if (prev == head) *(void **)head = node; else *(void **)(prev + 0x10) = node; prev = node; }
    *(void **)(g_base + RVA_MODMGR_MAP_HEAD) = head; *(void **)(g_base + RVA_CLIENT_INSTANCE) = g_ci; *(void **)(g_ci + OFF_CI_GUI_DATA) = g_gd;
    uint8_t *hud = calloc(1, 0x100); *(void **)(g_base + RVA_HUD_MODULE) = hud; *(float *)(hud + OFF_HUD_SCALE) = 1.0f;
    float *g = (float *)(g_gd + OFF_GD_WIN_SIZE); g[0] = 480; g[1] = 270; g = (float *)(g_gd + OFF_GD_WIN_SIZE_REAL); g[0] = 1920; g[1] = 1080;
    g_ui.base = g_base; cfg_init_defaults(); g_ui.cfg_loaded = 1; g_cfg_poll_ms = 1ll << 60; g_edits_ms = g_live_ms = 1ll << 60;
    char cmd[16]; double v;
    while (scanf("%15s %lf", cmd, &v) == 2) {
        if (!strcmp(cmd, "down")) cgui_tab_key((int)v, 1); else if (!strcmp(cmd, "up")) cgui_tab_key((int)v, 0);
        else if (!strcmp(cmd, "wait")) { int64_t end = g_now + (int64_t)v; while (g_now < end) { g_now += 16; frame(); } }
        else if (!strcmp(cmd, "skip")) g_now += (int64_t)v; else if (!strcmp(cmd, "start")) *(uint8_t *)(g_base + RVA_MODMGR_INIT) = (uint8_t)v;
        else if (!strcmp(cmd, "say")) say(); else if (!strcmp(cmd, "play")) g_play = (int)v; else if (!strcmp(cmd, "look")) { cfg_set_look((uint8_t)v); }
        else if (!strcmp(cmd, "lang")) g_cfg.language = (uint8_t)v; else if (!strcmp(cmd, "mascot")) g_cfg.hide_mascot = v == 0; else if (!strcmp(cmd, "scale")) *(float *)(hud + OFF_HUD_SCALE) = (float)v; else if (!strcmp(cmd, "still")) g_cfg.animations = v == 0;
        else if (!strcmp(cmd, "wide")) *(float *)(g_gd + OFF_GD_WIN_SIZE) = (float)v; else if (!strcmp(cmd, "high")) *(float *)(g_gd + OFF_GD_WIN_SIZE + 4) = (float)v;
        else if (!strcmp(cmd, "title")) g_title_screen_on = v != 0; else if (!strcmp(cmd, "all")) { for (int i = 0; i < n; i++) g_mod[i].on = v != 0; } else if (!strcmp(cmd, "drawn")) { g_shapes = 0; frame(); printf("D %d\n", g_shapes); }
        else if (!strcmp(cmd, "shot")) { printf("B %.1f %.1f\n", *(float *)(g_gd + OFF_GD_WIN_SIZE), *(float *)(g_gd + OFF_GD_WIN_SIZE + 4)); g_rec = 1; frame(); g_rec = 0; printf("END\n"); }
        else { printf("? %s\n", cmd); return 1; }
    }
    return 0;
}
'''


def text(s): return json.dumps(s, ensure_ascii=False)


def build(tmp):
    kinds = {"bool": "VT_BOOL", "float": "VT_FLOAT", "int": "VT_INT", "choice": "VT_ENUM"}
    mods, sets = [], []
    for i, m in enumerate(MODULES):
        first = len(sets)
        for s in m.get("settings", []):
            if s["kind"] not in kinds: continue
            choices = "".join(json.dumps(c)[:-1] + '\\0"' for c in s.get("choices", [])) or '""'
            sets.append(f'{{ {text(s["name"])}, {text(s.get("tip", ""))}, {kinds[s["kind"]]}, {float(s["default"])}, {float(s.get("min", 0))}, {float(s.get("max", 0))}, {choices} }}')
        mods.append(f'{{ {text(m["name"])}, {text(m["tip"])}, {m["category"]}, {first}, {len(sets) - first}, {ord("RVXBNG"[i % 6]) if i % 5 == 2 else 0} }}')
    (tmp / "data.h").write_text("static M g_m[] = {\n" + ",\n".join(mods) + "\n};\nstatic S g_s[] = {\n" + ",\n".join(sets) + "\n};\n", encoding="utf-8")
    (tmp / "h.c").write_text(HARNESS, encoding="utf-8"); exe = tmp / "tab.exe"
    subprocess.run(["gcc", "-O1", "-w", "-I", str(ROOT), "-I", str(tmp), "-o", str(exe), str(tmp / "h.c"), "-Wl,--allow-multiple-definition"], check=True)
    return exe


def run(exe, script):
    r = subprocess.run([str(exe)], input=re.sub(r"[;\n]+", "\n", script).encode(), capture_output=True)
    return r.returncode, r.stdout.decode("utf-8", "replace").splitlines()


def tap(key, ms=60): return f"down {key};wait {ms};up {key};wait 60;"


def picture(exe, script, out, k=4):
    from PIL import Image, ImageDraw, ImageFont
    code, lines = run(exe, script + "shot 0;"); at = next(i for i, l in enumerate(lines) if l.startswith("B ")); W, H = (int(float(v)) for v in lines[at][2:].split())
    img = Image.new("RGBA", (W * k, H * k), (122, 168, 214, 255)); d = ImageDraw.Draw(img)
    d.rectangle([0, H * k * .55, W * k, H * k], fill=(96, 150, 72, 255)); d.rectangle([0, H * k * .8, W * k, H * k], fill=(118, 86, 58, 255)); texts, fonts = [], {}
    big = Image.new("RGBA", img.size)
    def words():
        for q in texts:
            sz = float(q[2]); east = "msyh.ttc" if re.search(r"[\u3000-\u9fff]", q[7]) else "segoeuib.ttf"; f = fonts.setdefault((sz, east), ImageFont.truetype("C:/Windows/Fonts/" + east, max(5, int(8.0 * sz * k))))
            lay = Image.new("RGBA", img.size); ImageDraw.Draw(lay).text((float(q[0]) * k, float(q[1]) * k - 1), q[7], font=f, fill=tuple(int(max(0, min(1, float(c))) * 255) for c in q[3:7])); img.alpha_composite(lay)
        texts.clear()
    for l in lines[at + 1:]:
        if l[0] == "V":
            v = [float(c) for c in l.split()[1:]]; pts = [(v[i] * k, v[i + 1] * k) for i in (0, 6, 12)]; c = [sum(v[i + j] for i in (2, 8, 14)) / 3 for j in range(4)]
            x0, y0 = int(min(p[0] for p in pts)), int(min(p[1] for p in pts)); x1, y1 = int(max(p[0] for p in pts)) + 2, int(max(p[1] for p in pts)) + 2
            lay = Image.new("RGBA", (x1 - x0, y1 - y0)); ImageDraw.Draw(lay).polygon([(a - x0, b - y0) for a, b in pts], fill=tuple(int(max(0, min(1, q)) * 255) for q in c))
            if x0 >= 0 and y0 >= 0: img.alpha_composite(lay, (x0, y0))
            else: img.alpha_composite(lay.crop((max(0, -x0), max(0, -y0), lay.width, lay.height)), (max(x0, 0), max(y0, 0)))
        elif l[0] == "T": texts.append(l[2:].split(" ", 7))
        elif l == "END": break
    words(); img.convert("RGB").save(out)


def main():
    bad = []
    def check(what, ok, detail=""):
        print(("ok    " if ok else "WRONG ") + what + ("" if ok else f"  {detail}")); bad.append(what) if not ok else None
    by_cat = lambda c: sorted((m for m in MODULES if m["category"] == c), key=lambda m: m["name"].lower())
    combat, first = by_cat(0), by_cat(0)[0]
    with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor() as pool:
        exe = build(Path(t)); go = "start 1;wait 100;"
        def states(script):
            code, lines = run(exe, script); out = []
            for l in lines:
                if l.startswith("S "): p = l[2:].split("|"); n = [int(v) for v in p[0].split()]; out.append(dict(zip(("level", "cat", "module", "setting", "edit", "bad"), n), name=p[1], option=p[2], value=p[3], rows=float(p[4]), low=float(p[5]), right=float(p[6])))
            return code, out, [l[2:] for l in lines if l.startswith("E ")], [l for l in lines if l.startswith(("OUT", "?"))], [int(l[2:]) for l in lines if l.startswith("D ")]

        code, s, e, o, d = states("drawn 0;start 1;drawn 0;title 1;drawn 0;title 0;drawn 0;")
        check("draws once the modules exist, not on the title screen", code == 0 and d[0] == 0 and d[1] > 500 and d[2] == 0 and d[3] > 500, (code, d, o))
        code, s, e, o, d = states(go + "say 0;" + tap(DOWN) + "say 0;" + tap(DOWN) + "say 0;" + tap(UP) * 2 + "say 0;" + tap(LEFT) + "say 0;" + tap(LEFT) + "say 0;")
        check("an arrow wakes it, up and down go round, left leaves", [(x["level"], x["cat"]) for x in s] == [(-1, 0), (0, 0), (0, 1), (0, 6), (-1, 6), (-1, 6)] and not e, s)
        code, s, e, o, d = states(go + tap(RIGHT) + "say 0;" + tap(RIGHT) + "say 0;" + tap(DOWN) * 2 + tap(UP) * 3 + "say 0;" + tap(DOWN) + "say 0;")
        check("right opens a category without switching anything; the list goes round", [(x["level"], x["name"]) for x in s] == [(0, first["name"]), (1, first["name"]), (1, combat[-1]["name"]), (1, first["name"])] and not e, (s, e))
        code, s, e, o, d = states(go + tap(RIGHT) * 2 + tap(RIGHT) + "say 0;" + tap(RIGHT) + tap(DOWN) + tap(RIGHT, 250) + "say 0;")
        check("a tap switches a module, once each", [x.split()[1] for x in e] == [first["name"], first["name"], combat[1]["name"]] and s[-1]["level"] == 1, (s, e))
        code, s, e, o, d = states(go + tap(RIGHT) * 2 + tap(RIGHT, HELD + 60) + "say 0;" + tap(RIGHT) + "say 0;" + tap(LEFT) + "say 0;" + tap(LEFT) + "say 0;")
        check("holding opens the settings and switches nothing; the first row is the module's switch", [x["level"] for x in s] == [2, 2, 1, 0] and len(e) == 1 and e[0].split()[1] == first["name"], (s, e))

        aim = next(i for i, m in enumerate(combat) if m["name"] == "Aimbot"); opened = go + tap(RIGHT) * 2 + tap(DOWN) * aim + tap(RIGHT, HELD + 60)
        shown = [x for x in combat[aim]["settings"] if x["kind"] in ("bool", "float", "int", "choice")]
        code, s, e, o, d = states(opened + "".join(tap(DOWN) + "say 0;" for _ in shown) + tap(DOWN) + "say 0;")
        check("every setting is there, in order", [x["option"] for x in s] == [x["name"] for x in shown] + [""], (s, shown))
        code, s, e, o, d = states(opened + tap(DOWN) + "say 0;" + tap(RIGHT) + "say 0;" + tap(DOWN) + tap(RIGHT) + "say 0;" + tap(RIGHT) + "say 0;" + tap(LEFT) * 2 + "say 0;" + tap(DOWN) + "say 0;" + tap(RIGHT) + "say 0;" + tap(RIGHT) * 2 + "say 0;")
        check("switches", s[0]["value"] == "1" and s[1]["value"] == "0", s[:2])
        check("numbers: right starts, left and right change, down ends", s[2]["edit"] == 1 and s[2]["value"] == "4.00" and float(s[3]["value"]) == 5 and float(s[4]["value"]) == 3 and s[5]["edit"] == 0 and s[5]["option"] == "Target position", s[2:6])
        check("choices go round", [x["value"] for x in s[5:8]] == ["Body", "Head", "Body"], s[5:8])
        code, s, e, o, d = states(opened + tap(DOWN) * 2 + tap(RIGHT) + tap(RIGHT, 5000) + "say 0;" + tap(LEFT, 5000) + "say 0;")
        check("a held key runs a number to its end and stops there", s[0]["value"] == "50.00" and s[1]["value"] == "1.00", s)
        code, s, e, o, d = states(go + tap(RIGHT) + "down 40;wait 12000;say 0;wait 2000;say 0;up 40;wait 50;" + tap(UP) + "say 0;")
        check("a key whose release never came stops by itself", s[0]["cat"] == s[1]["cat"] and s[0]["level"] == 0, s)
        code, s, e, o, d = states(go + tap(RIGHT) * 2 + "play 0;wait 50;say 0;" + tap(RIGHT) + "say 0;play 1;wait 50;say 0;")
        check("a screen or the chat puts it away, keys do nothing then", [x["level"] for x in s] == [-1, -1, -1] and not e, (s, e))
        code, s, e, o, d = states(go + "skip 5000;down 39;up 39;down 39;up 39;wait 60;say 0;")
        check("keys pressed while it is not drawn are not kept", s[0]["level"] == -1 and not e, (s, e))
        code, s, e, o, d = states(go + "down 40;up 40;down 39;up 39;down 40;up 40;down 39;up 39;wait 200;say 0;")
        check("quick presses all count", s[0]["level"] == 1 and s[0]["module"] == 1 and [x.split()[1] for x in e] == [combat[1]["name"]], (s, e))
        code, s, e, o, d = states(go + "say 0;mascot 0;wait 50;say 0;scale 0.5;wait 50;say 0;scale 1.5;wait 50;say 0;")
        check("the FPS and coordinates boxes start below it, at every size", all(x["rows"] * 10 * k + 5 * k >= x["low"] - 0.5 and x["rows"] * 10 * k + 5 * k < x["low"] + 9 for x, k in zip(s, (1, 1, .5, 1.5))), s)

        def everywhere(look):                                             # all looks, languages and sizes: nothing outside the screen, no wrong triangles
            script = go + f"look {look};still 1;all 1;"
            for lang in range(8):
                for w, h, k in ((480, 270, 1), (320, 180, .7), (640, 360, 1.5), (426, 240, .5), (300, 400, 1)):
                    script += f"lang {lang};wide {w};high {h};scale {k};" + "".join(tap(DOWN, 20) + tap(RIGHT, 20) * 2 + tap(DOWN, 20) * (3 + lang) + tap(RIGHT, HELD + 40) + tap(DOWN, 20) * 4 + tap(LEFT, 20) * 4 + "wait 30;" for _ in range(3)) + "say 0;"
            code, s, e, o, d = states(script); return code == 0 and len(s) == 40 and s[-1]["bad"] == 0 and not o, (code, len(s), o[:5])
        for look, r in enumerate(pool.map(everywhere, range(3))): check(f"look {look}: every language and screen size stays on the screen", *r)

        if len(sys.argv) > 1:
            out = Path(sys.argv[1]); out.mkdir(exist_ok=True); kill = next((i for i, m in enumerate(combat) if m["name"] == "Killaura"), 3)
            inside = go + tap(RIGHT) * 2 + tap(DOWN) * kill; opened = inside + tap(RIGHT, HELD + 60) + tap(DOWN) * 2 + tap(RIGHT)
            jobs = {"idle": go, "asleep": go + "wait 27500;", "category": go + tap(RIGHT) + tap(DOWN) * 2, "module": inside + "wait 300;", "settings": opened + "wait 400;", "modern": "look 1;" + opened + "wait 400;", "minecraft": "look 0;" + opened + "wait 400;",
                    "russian": "lang 5;" + inside + "wait 300;", "chinese": "lang 6;" + opened + "wait 300;", "small": "wide 320;high 180;" + opened + "wait 300;"}
            for f in [pool.submit(picture, exe, script, out / f"tab_{name}.png") for name, script in jobs.items()]: f.result()
    print("all good" if not bad else f"{len(bad)} WRONG"); return 1 if bad else 0


if __name__ == "__main__": sys.exit(main())
