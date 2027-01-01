#!/usr/bin/env python3
"""Languages: runs the in-game menu's own code natively, with stand-ins for the game's drawing calls.

The menu source is compiled into a test program; each game function it calls is replaced by a jump to a
stand-in that records the text being drawn. It cannot show how the game's fonts look.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

import lang_26_71 as words

ROOT = Path(__file__).resolve().parent

HARNESS = r'''
#include "clickgui_sidebar_26_71.c"
void *bots_build(int what, const void *more) { (void)what; (void)more; return 0; }
#include <stddef.h>
int printf(const char *, ...);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned long long, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned int);

__asm__(".globl dll_client_instance, dll_watermark_done, dll_watermark_resume, dll_set_ctx\n"
        ".globl dll_orig_render_screen, dll_nineslice_hook, dll_popups_done, dll_popups_resume\n"
        "dll_client_instance:\ndll_watermark_done:\ndll_watermark_resume:\ndll_set_ctx:\n"
        "dll_orig_render_screen:\ndll_nineslice_hook:\ndll_popups_done:\ndll_popups_resume:\n .quad 0\n");

static int g_recording;
static char g_dummy[4096];

static float letters(const MsvcStdString *s, float sz) {
    float w = 0.0f;
    for (const unsigned char *p = (const unsigned char *)std_str_cstr(s); *p; p++) {
        if ((*p & 0xC0) == 0x80) continue;
        w += (*p >= 0xE3 ? 9.0f : 5.2f) * sz;   /* Chinese and Japanese letters are about square */
    }
    return w;
}
static float fake_width(const MsvcStdString *s, float sz, int fid) { (void)fid; return letters(s, sz); }
static float fake_height(float sz, int fid) { (void)fid; return 9.0f * sz; }
static void fake_text(const float *pos, const MsvcStdString *s, const float *col, float sz, float a, int fid, unsigned char sh) {
    (void)col; (void)a; (void)sh;
#ifdef OLD
    int lang = 0;
#else
    int lang = g_cfg.language;
#endif
    if (g_recording) printf("T\t%d\t%.2f\t%.2f\t%.2f\t%d\t%s\n", lang, pos[0], pos[1], letters(s, sz), fid, std_str_cstr(s));
}
static void *fake_other(void) { return g_dummy; }

static void stub(unsigned char *at, void *to) {
    at[0] = 0x48; at[1] = 0xB8;
    *(void **)(at + 2) = to;
    at[10] = 0xFF; at[11] = 0xE0;
}

static void show(void) {
    g_ui.scroll_cur = g_ui.scroll_target = 0.0f;
    render_customize_tab(0.0f, 0.0f, 380.0f, 3000.0f, 0.84f, 1.0f);
}

int main(void) {
    SetConsoleOutputCP(65001);
    unsigned char *base = VirtualAlloc(0, 0x600000, 0x3000, 0x40);
    static const unsigned int calls[] = { RVA_CLOCK_NOW_MS, RVA_OPERATOR_DELETE, RVA_GET_TESSELLATOR, RVA_GET_SCREEN_CTX,
        RVA_GET_UI_MATERIAL, RVA_DRAW_SET_COLOR, RVA_DRAW_FLUSH, RVA_TESS_BEGIN, RVA_TESS_COLOR, RVA_TESS_VERTEX, RVA_RENDER_MESH,
        RVA_TEXTURE_LIST };
    for (unsigned i = 0; i < sizeof(calls) / sizeof(calls[0]); i++) stub(base + calls[i], (void *)fake_other);
    stub(base + RVA_DRAW_TEXT, (void *)fake_text);
    stub(base + RVA_DRAW_GET_WIDTH, (void *)fake_width);
    stub(base + RVA_DRAW_GET_HEIGHT, (void *)fake_height);
    g_ui.base = base;
    cfg_init_defaults();
    g_ui.mx = g_ui.my = -100.0f;

#ifndef OLD
    printf("L\t%d\t%d\t%d\n", (int)sizeof(UiConfig), (int)offsetof(UiConfig, language), (int)offsetof(UiConfig, panel_opacity));
#endif
    g_recording = 1;
#ifdef OLD
    compute_theme_colors();
    printf("T\t0\t0\t0\t0\t0\t-\n");
    show();
#else
    for (int lang = 0; lang < 8; lang++) {
        g_cfg.language = (uint8_t)lang;
        compute_theme_colors();
        printf("F\t%d\t%d\n", lang, (int)g_ui.font_id == FONT_MC_DEFAULT);
        show();
    }
#endif

#ifndef OLD
    /* every phrase in every language */
    for (unsigned off = 0; off + 1 < sizeof(g_tr_blob);) {
        const char *english = g_tr_blob + off;
        for (int lang = 0; lang < 8; lang++) {
            g_cfg.language = (uint8_t)lang;
            printf("P\t%d\t%s\t%s\n", lang, english, tr(english));
            off += (unsigned)str_len(g_tr_blob + off) + 1;
        }
    }
    g_cfg.language = 6;
    printf("U\t%s\n", tr("Killaura"));

    /* long text squeezed into every width must never end in half a letter */
    for (int w = 8; w < 200; w++) {
        g_cfg.language = 7;
        dr_text_clipped(0.0f, 0.0f, (float)w, tr("Press any key to bind (ESC cancel, BS/DEL clear)"), c_ink(1.0f), 0.8f);
    }

    /* clicking a language button picks it */
    g_recording = 0;
    g_cfg.language = 0;
    g_ui.need_save = 0;
    float bw4 = (380.0f - 14.0f - 5.0f - 14.0f - 9.0f) * 0.25f;
    g_ui.mx = 14.0f + bw4 + 3.0f + bw4 * 0.5f;              /* second column */
    g_ui.my = 6.0f + 17.0f + 16.5f + 6.0f;                  /* second row: Russian */
    g_ui.click_l = 1;
    show();
    printf("C\t%d\t%d\n", g_cfg.language, g_ui.need_save);
    g_cfg.language = 200;
    cfg_sanitize(base);
    printf("S\t%d\n", g_cfg.language);
#endif
    return 0;
}
'''


def run(source_dir, defines=()):
    with tempfile.TemporaryDirectory() as tmp:
        c = Path(tmp) / "harness.c"
        text = HARNESS.replace('"clickgui_sidebar_26_71.c"', '"%s"' % (source_dir / "clickgui_sidebar_26_71.c").as_posix())
        c.write_text(text, encoding="utf-8")
        exe = Path(tmp) / "harness.exe"
        subprocess.run(["gcc", "-O1", "-fno-jump-tables", "-I", str(ROOT), *defines, str(c), "-o", str(exe)], check=True)
        out = subprocess.run([str(exe)], capture_output=True, timeout=60)
        assert out.returncode == 0, f"test program crashed ({out.returncode:#x})"
        # decoding strictly: a letter cut in half fails here
        return [line.split("\t") for line in out.stdout.decode("utf-8").replace("\r", "").split("\n") if line]


def main():
    failed = []

    def check(name, ok, detail=""):
        print(("  ok    " if ok else "  FAIL  ") + name + (f"   {detail}" if detail and not ok else ""))
        if not ok:
            failed.append(name)

    lines = run(ROOT)
    kind = lambda k: [l[1:] for l in lines if l[0] == k]
    rows = words.rows(words.MENU)
    phrases = {r[0]: r for r in rows}

    size, off_lang, off_float = map(int, kind("L")[0])
    check("settings file keeps its size and layout", (size, off_lang, off_float) == (332, 34, 36), (size, off_lang, off_float))

    wrong = [(l, e, got) for l, e, got in kind("P") if phrases[e][int(l)] != got]
    check(f"all {len(rows)} menu phrases come out right in 8 languages", len(kind("P")) == 8 * len(rows) and not wrong, wrong[:3])
    check("a module name is left alone", kind("U")[0][0] == "Killaura")

    fonts = {int(l): int(mc) for l, mc in kind("F")}
    check("Russian, Chinese and Japanese switch to the Minecraft font", fonts == {0: 0, 1: 0, 2: 0, 3: 0, 4: 0, 5: 1, 6: 1, 7: 1}, fonts)

    drawn = {l: [] for l in range(8)}
    for lang, x, y, w, fid, *text in kind("T"):
        drawn[int(lang)].append((float(x), float(y), float(w), text[0] if text else ""))
    english = [t for *_, t in drawn[0]]
    check("Customize tab draws its labels", len(english) > 40, len(english))
    for lang in range(1, 8):
        shown = [t for *_, t in drawn[lang]]
        # a label still in English although this language has another word for it
        left = sorted({t for t in shown if t in phrases and phrases[t][lang] != t
                       and t not in [r[lang] for r in rows]})
        outside = [(t, round(x), round(w)) for x, y, w, t in drawn[lang] if x < -1 or x + w > 381]
        title = phrases["OPTIONS & ACTIONS"][lang]
        check(f"language {lang}: translated, nothing left in English, nothing off the panel",
              title in shown and not left and not outside, (left[:6], outside[:4]))

    click, saved = map(int, kind("C")[0])
    check("clicking a language button selects it and marks the settings to save", (click, saved) == (5, 1), (click, saved))
    check("a nonsense value in the file falls back to English", kind("S")[0][0] == "0")

    old_dir = ROOT / "test_baseline" / "menu"
    if (old_dir / "clickgui_sidebar_26_71.c").exists():
        old = [l[1:] for l in run(old_dir, ["-DOLD"]) if l[0] == "T" and l[1] == "0" and l[-1] != "-"]
        # English must look as before, only moved down by the new language card (54 + 7)
        before = [(float(x), round(float(y) + 61, 1), t[0]) for _, x, y, _, _, *t in old]
        after = [(x, round(y, 1), t) for x, y, _, t in drawn[0]]
        missing = [b for b in before if b not in after]
        check("English menu is unchanged apart from moving down", not missing, missing[:4])

    print("\nall language checks passed" if not failed else f"\n{len(failed)} check(s) failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
