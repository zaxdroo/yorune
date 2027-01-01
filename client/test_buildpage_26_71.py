#!/usr/bin/env python3
"""The Build tab of the menu: runs the menu's own code with a stand-in for the game, and clicks through it.
Usage: py -B test_buildpage_26_71.py [folder for preview pictures]
"""
import re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import test_items_26_71 as items, test_seed_26_71 as seed
ROOT = Path(__file__).resolve().parent
setup = seed.MAIN[seed.MAIN.index("    SetConsoleOutputCP"):seed.MAIN.index("    g_facts.seed = ")].replace("TAB_SEED", "TAB_BUILD")
MAIN = r'''
static BuildFacts g_f; static int asked[32], last_what, last_v[3], icons_, gifts_[8][2]; static int64_t g_ms;
void *bots_seed(int what, const void *more) { (void)what; (void)more; return 0; }
void *bots_build(int what, const void *more) { if (what) { asked[what]++; last_what = what; last_v[0] = *(const int *)more; if (what == BD_MOVE) { last_v[1] = ((const int *)more)[1]; last_v[2] = ((const int *)more)[2]; } if (what == BD_LOAD) g_f.loaded = last_v[0]; if (what == BD_START) g_f.going = 1; if (what == BD_STOP) g_f.going = 0; if (what == BD_PLACE) { g_f.placing = 1; } if (what == BD_LAYERS) g_f.layers ^= 1; } return &g_f; }
static int64_t f_ms(void) { return g_ms; }
static float W_ = 370, H_ = 240; static uint8_t can_give;
static void page(void) { SeedUi u; mem_zero(&u, sizeof u); u.mx = g_ui.mx; u.my = g_ui.my; u.dt = 1; u.wheel = g_ui.wheel_delta; u.click = g_ui.click_l; u.mc = g_ui.is_mc; u.ink = g_ui.is_ink; u.text = sd_of(g_ui.c_text); u.dim = sd_of(g_ui.c_text_dim); u.muted = sd_of(g_ui.c_text_muted); u.accent = sd_of(g_ui.c_accent); u.line = sd_of(g_ui.c_divider);
    u.rect = sd_rect; u.box = sd_box; u.say = sd_say; u.wide = sd_wide; u.high = sd_high; u.button = sd_button; u.bar = im_scrollbar; u.tr = tr; u.tip = sd_tip; u.toast = toast_set; u.now = sd_now; if (can_give) { void t_item(const char *, float, float, float); void t_give(const char *, int); u.item = t_item; u.give = t_give; } build_page(&u, 100, 40, W_, H_, 0.86f, 1.0f); if (!u.click) g_ui.click_l = 0; }
void t_item(const char *n, float x, float y, float a) { icons_++; if (g_rec) { uint32_t h = 0; for (; *n; n++) h = h * 31 + (uint8_t)*n; printf("I %.2f %.2f 0.95 %d 0\n", x, y, (int)(h % 97)); } }
static int gift_n; void t_give(const char *n, int c) { if (gift_n < 8) { gifts_[gift_n][0] = n[0]; gifts_[gift_n++][1] = c; } }
static void show(void) { g_ms += 16; page(); dr_layer_break(); g_ui.click_l = 0; g_ui.wheel_delta = 0; }
static void press(float x, float y) { g_ui.mx = x; g_ui.my = y; g_ui.click_l = 1; show(); g_ui.mx = g_ui.my = -99; }
static void fill_(int k) { static const char *n[] = {"Wheat Farm", "Sugar Cane Farm", "Stone Generator", "Starter House", "Nether Portal", "Enchanting Room", "Animal Pen", "my castle (final).schem", "iron_farm.mcstructure"}; mem_zero(&g_f, sizeof g_f); g_f.builds = 9; g_f.ready = 7; for (int i = 0; i < 9; i++) str_copy(g_f.build[i], 40, n[i]); g_f.loaded = -1; g_f.in_world = 1; if (k == 4) { str_copy(g_f.unused, 48, "medieval_castle_final.schematic"); g_f.unused_why = 2; return; } if (!k) return;
    g_f.loaded = 3; g_f.w = 7; g_f.h = 8; g_f.d = 7; g_f.total = 198; static const char *it[] = {"oak_planks", "glass", "oak_log", "oak_stairs", "oak_slab", "wooden_door", "crafting_table", "furnace", "chest", "torch", "*_hoe"}; static const int all[] = {119, 11, 12, 42, 7, 1, 1, 1, 2, 2, 1}, have[] = {64, 11, 40, 0, 9, 1, 1, 0, 9999, 2, 0}; g_f.items = 11; for (int i = 0; i < 11; i++) { str_copy(g_f.item[i].name, 34, it[i]); g_f.item[i].all = g_f.item[i].need = all[i]; g_f.item[i].have = have[i]; } if (k > 1) { g_f.placed = 1; g_f.done = 57; } if (k > 2) { g_f.going = 1; str_copy(g_f.status, 64, "Building"); }  if (k > 4) { g_f.chests = k == 5 ? 2 : 0; g_f.picking = k == 6; g_f.makes = k >= 7; if (k == 8) { g_f.chests = 2; g_f.going = 0; for (int i = 0; i < 11; i += 2) g_f.item[i].stored = 30; } for (int i = 0; i < 11 && k == 5; i += 2) { g_f.item[i].stored = 30; g_f.item[i].have += 30; } for (int i = 0; i < 11 && k >= 7; i++) g_f.item[i].have = 9999; } }
int main(int argc, char **argv) {
''' + setup + r'''
    if (argc > 1) { cfg_set_look((uint8_t)atoi(argv[1])); g_cfg.language = (uint8_t)atoi(argv[2]); compute_theme_colors(); fill_(atoi(argv[3])); can_give = argc > 4; g_ui.mx = 130; g_ui.my = 60; color4 c = g_ui.c_bg; printf("B %.3f %.3f %.3f\n", c.r, c.g, c.b); show(); g_rec = 1; show(); return 0; }
    g_box_[0] = 100; g_box_[1] = 40; g_box_[2] = 470; g_box_[3] = 280; fill_(0); show();
    press(130, 40 + 5 + 17 * 1 + 6); printf("D\tpicked\t%d %d\n", last_what, last_v[0]); fill_(1); press(110 + 80, 280 - 37 - 14 + 6); printf("D\trefresh\t%d\n", asked[BD_FILES]); press(110, 280 - 37 - 14 + 6); printf("D\tfolder\t%d\n", asked[BD_FOLDER]); { int t0 = g_verts; show(); int list_ = g_verts - t0; press(240, 280 - 37 - 14 + 6); t0 = g_verts; show(); printf("D\thelp\t%d\n", g_page.help && g_verts - t0 != list_); press(240, 280 - 37 - 14 + 6); }
    float one = (370 - 12 - 9) / 4.f, gx = 106, gy = 280 - 37 + 6; press(gx + 20, gy + 6); printf("D\tplace\t%d\n", asked[BD_PLACE]); press(gx + one * 3 + 30, gy + 14); printf("D\tnotyet\t%d\n", asked[BD_START]); fill_(2);
    press(gx + one + 20, gy + 6); press(gx + one * 2 + 20, gy + 6); printf("D\tturn\t%d %d\n", asked[BD_TURN], asked[BD_REMOVE]); float sw = (one * 2 + 3 - 10) / 6; int sum[6][3]; for (int i = 0; i < 6; i++) { press(gx + (sw + 2) * i + 4, gy + 21); for (int k = 0; k < 3; k++) sum[i][k] = last_v[k]; } printf("D\tmove\t"); for (int i = 0; i < 6; i++) printf("%d%d%d ", sum[i][0], sum[i][1], sum[i][2]); printf("\n");
    press(gx + (one + 3) * 2 + 5, gy + 21); press(gx + (one + 3) * 2 + (one - 2) / 2 + 7, gy + 21); printf("D\toptions\t%d %d\n", asked[BD_LAYERS], asked[BD_KEEP]); can_give = 1; press(470 - 6 - 57 + 20, 40 + 5 + 5); printf("D\tgifts\t"); for (int i = 0; i < gift_n; i++) printf("%c%d ", gifts_[i][0], gifts_[i][1]); printf("\n");
    { float cy = 280 - 37 - 14 + 6, right = 470 - 6 - 7; press(right - 20, cy); press(right - 62 - 20, cy); int none = asked[BD_FORGET]; g_f.chests = 2; press(right - 62 - 20, cy); printf("D\tchests\t%d %d %d\n", asked[BD_CHESTS], none, asked[BD_FORGET]); }
    { float cy = 280 - 37 - 14 + 6, right = 470 - 6 - 7; int was = g_f.placed; g_f.makes = 1; g_f.placed = 0; press(right - 20, cy); int early = asked[BD_STOCK]; g_f.placed = 1; press(right - 20, cy); int forget = asked[BD_FORGET]; press(right - 62 - 20, cy); printf("D\tstock\t%d %d %d %d\n", early, asked[BD_STOCK], asked[BD_CHESTS], asked[BD_FORGET] - forget); g_f.makes = 0; g_f.placed = was; }
    press(gx + (one + 3) * 3 + 20, gy + 14); printf("D\tstart\t%d\n", asked[BD_START]); show(); press(gx + (one + 3) * 3 + 20, gy + 12); printf("D\tstop\t%d\n", asked[BD_STOP]); printf("D\ticons\t%d\n", icons_ > 0);
    for (int l = 0; l < 3; l++) for (int k = 0; k < 8; k++) for (int w = 240; w < 560; w += 53) for (int h = 165; h < 340; h += 43) for (int s = 0; s < 10; s++) { cfg_set_look((uint8_t)l); g_cfg.language = (uint8_t)k; compute_theme_colors(); W_ = w; H_ = h; g_box_[2] = 100 + w; g_box_[3] = 40 + h; fill_(s); if (s == 9) { fill_(8); g_f.going = g_f.stocking = 1; str_copy(g_f.status, 64, "Putting things into the chest"); } if (s == 1) g_f.in_world = 0; if (s == 2 && k & 1) g_f.placing = 1; show(); g_ui.mx = 100 + w * .8f; g_ui.my = 100; g_ui.wheel_delta = 3; show(); g_ui.mx = g_ui.my = -99; }
    printf("D\tshapes\t%d\n", g_bad); return 0;
}
'''
HARNESS = "#define SEED_PAGE\n" + items.HARNESS.split("int main(int argc, char **argv) {")[0] + MAIN


def main():
    bad = []
    def check(what, ok, detail=""):
        print(("ok    " if ok else "WRONG ") + what + ("" if ok else f"  {detail}")); bad.append(what) if not ok else None
    with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor() as pool:
        exe = Path(t) / "page.exe"; (Path(t) / "h.c").write_text(HARNESS, encoding="utf-8")
        subprocess.run(["gcc", "-O1", "-w", "-I", str(ROOT), "-o", str(exe), str(Path(t) / "h.c"), "-Wl,--allow-multiple-definition"], check=True)
        r = subprocess.run([str(exe)], capture_output=True, timeout=100); out = r.stdout.decode("utf-8", "replace"); lines = out.splitlines(); d = {l.split("\t")[1]: l.split("\t")[2].strip() for l in lines if l.startswith("D\t")}
        check("runs to the end", r.returncode == 0, (hex(r.returncode & 0xFFFFFFFF), lines[-3:]))
        check("a click on a build picks it; Refresh and Open folder", (d.get("picked"), d.get("refresh"), d.get("folder")) == ("1 1", "1", "1"), d)
        check("the ? shows how to add your own builds, and again the list", d.get("help") == "1", d)
        check("Place it first, then Build it", d.get("place") == "1" and d.get("notyet") == "0" and d.get("start") == "1" and d.get("stop") == "1", d)
        check("Turn, Remove, up and down and the four ways, Layer, Dig", d.get("turn") == "1 1" and d.get("move") == "010 0-10 00-1 001 -100 100" and d.get("options") == "1 1", d)
        check("Use chests, and Forget once there are any", d.get("chests") == "1 0 1", d)
        check("Get it all: in Creative instead of Use chests, only once the build is placed", d.get("stock") == "0 1 1 1", d)
        check("Get them: exactly what is missing", d.get("gifts") == "o55 o42 f1 s1", d)
        check("every size, look and language: nothing leaves its place", "OUT" not in out and d.get("shapes") == "0", [l for l in lines if l.startswith("OUT")][:6])
        if len(sys.argv) > 1:
            Path(sys.argv[1]).mkdir(exist_ok=True)
            for f in [pool.submit(items.picture, exe, int(a[0]), int(a[1]), Path(sys.argv[1]) / f"build_{chr(95).join(a)}.png", a[2:]) for a in (("2", "0", "4"), ("0", "4", "4"), ("2", "0", "0"), ("2", "0", "2", "give"), ("0", "0", "1", "give"), ("1", "4", "3", "give"), ("2", "0", "5", "give"), ("0", "3", "6", "give"), ("2", "0", "7"), ("2", "0", "8", "give"), ("2", "4", "8", "give"), ("2", "4", "5", "give"))]: f.result()
    print("all good" if not bad else f"{len(bad)} WRONG"); return 1 if bad else 0


if __name__ == "__main__": sys.exit(main())
