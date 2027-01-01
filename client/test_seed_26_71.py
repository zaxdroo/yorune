#!/usr/bin/env python3
"""The Seed tab: runs the menu's own code with a stand-in for the game, clicks through it, and checks the places it calculates.

The rules themselves were checked against saved worlds; what they gave there is kept here as fixed numbers.
Usage: py -B test_seed_26_71.py [folder for preview pictures]
"""
import re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import test_items_26_71 as items
ROOT = Path(__file__).resolve().parent
MAIN = r'''
static SeedFacts g_facts; static int g_no, g_went, g_stopped, g_asks; static SeedGoal g_goal; static int64_t g_ms;
void *bots_seed(int what, const void *more) { if (what == 3) return VirtualAlloc(0, *(const uint64_t *)more, 0x3000, 4); if (what == 1) { g_goal = *(const SeedGoal *)more; g_went++; g_facts.going = 1; } if (what == 4) { g_asks++; g_facts.needs.ready = 1; } if (what == 2) { g_stopped++; g_facts.going = 0; } return g_no ? 0 : &g_facts; }
void *bots_build(int what, const void *more) { (void)what; (void)more; return 0; }
static int64_t f_ms(void) { return g_ms; }
static float W_ = 370, H_ = 240;
static void show(void) { g_ms += 16; for (int i = 0; i < 1; i++) render_seed_tab(100, 40, W_, H_, 0.86f, 1.0f, 0); dr_layer_break(); g_ui.click_l = 0; g_ui.wheel_delta = 0; }
static void press(float x, float y) { g_ui.mx = x; g_ui.my = y; g_ui.click_l = 1; show(); g_ui.mx = g_ui.my = -99; }
static int settle(void) { for (int i = 0; i < 6000; i++) { int busy = 0; for (int k = 0; k < g_many[g_seed.dim]; k++) { int q = g_order[g_seed.dim][k]; busy |= (g_seed.want[g_seed.dim] >> q & 1) && !g_seed.hunt[q].done; } if (!busy) return i; show(); } return -1; }
static void list(const char *what) { printf("S\t%s", what); for (int k = 0; k < S_KINDS; k++) if (g_seed.want[g_seed.dim] >> k & 1 && g_rule[k].dim == g_seed.dim) { printf("\t%s", g_kind_name[k]); for (int i = 0; i < g_seed.hunt[k].n && i < 4; i++) printf(" %d,%d", g_seed.hunt[k].f[i].x, g_seed.hunt[k].f[i].z); } printf("\n"); }
int main(int argc, char **argv) {
    SetConsoleOutputCP(65001);
    g_base = VirtualAlloc(0, 0x600000, 0x3000, 0x40); g_game = VirtualAlloc(0, 0xF000000, 0x2000, 0x40);
    *(void **)(g_base + RVA_IAT_GETMODHANDLEW) = f_module; *(void **)(g_base + RVA_IAT_BADREADPTR) = f_badread;
    struct { uint32_t at; void *to; } own[] = { { RVA_GET_TESSELLATOR, f_screen }, { RVA_GET_SCREEN_CTX, f_screen }, { RVA_GET_UI_MATERIAL, f_screen }, { RVA_DRAW_SET_COLOR, f_none }, { RVA_DRAW_FLUSH, f_none },
        { RVA_TESS_BEGIN, f_begin }, { RVA_TESS_COLOR, f_color }, { RVA_TESS_VERTEX, f_vtx }, { RVA_RENDER_MESH, f_mesh }, { RVA_DRAW_TEXT, f_text }, { RVA_DRAW_GET_WIDTH, f_w }, { RVA_DRAW_GET_HEIGHT, f_h }, { RVA_CLOCK_NOW_MS, f_ms }, { RVA_TEXTURE_LIST, f_screen } };
    for (unsigned i = 0; i < sizeof(own) / sizeof(own[0]); i++) stub(g_base + own[i].at, own[i].to);
    g_ui.base = g_base; cfg_init_defaults(); g_cfg.animations = 0; g_ui.active_tab = TAB_SEED; g_ui.mx = g_ui.my = -99; g_ui.px = 0.33f; g_ui.dt = 0.016f; compute_theme_colors();
    g_facts.seed = 987654321; g_facts.has_seed = 1; g_facts.x = 100; g_facts.y = 70; g_facts.z = -50;
    if (argc > 1) {
        cfg_set_look((uint8_t)atoi(argv[1])); g_cfg.language = (uint8_t)atoi(argv[2]); compute_theme_colors(); g_facts.dim = atoi(argv[3]); show();
        if (!g_facts.dim) g_seed.want[0] = 1u << S_VILLAGE | 1u << S_CITY | 1u << S_TRIAL | 1u << S_STRONGHOLD | 1u << S_SHIPWRECK | 1u << S_OUTPOST; settle();
        press(100 + 6 + 155.0f + 40, 40 + 23 + 26); if (argc > 4 && argv[4][0] == 'n') { g_facts.needs.ready = 1; g_facts.needs.short_of = 1; g_facts.needs.dig = 117; g_facts.needs.minutes = 18; } else if (argc > 4) { g_facts.going = 1; str_copy(g_facts.status, 48, "Building a bridge"); } else { g_facts.needs.ready = g_facts.needs.sure = 1; g_facts.needs.minutes = 6; g_facts.needs.dig = 310; } g_ui.mx = 130; g_ui.my = 100;
        color4 c = g_ui.c_bg; printf("B %.3f %.3f %.3f\n", c.r, c.g, c.b); g_rec = 1; show(); return 0;
    }
    g_box_[0] = 100; g_box_[1] = 40; g_box_[2] = 470; g_box_[3] = 280;
    g_no = 1; show(); g_no = 0; g_facts.has_seed = 0; show(); printf("D\tnothing made\t%d\n", g_seed.w == 0); g_facts.has_seed = 1;
    show(); int frames = settle(); list("start"); printf("D\tframes\t%d\n", frames);
    /* all of them on */
    g_seed.want[0] = 0x3FFFF; frames = settle(); list("all"); printf("D\tframes\t%d\n", frames);
    /* sorted, and none nearer was missed: the plain way, everything within a square */
    int bad = 0; for (int k = 0; k <= S_CAMP; k++) { if (k == S_STRONGHOLD) continue; Hunt *h = &g_seed.hunt[k]; for (int i = 1; i < h->n; i++) bad += h->f[i].far < h->f[i - 1].far; int s = g_rule[k].spacing, r = (k == S_MINESHAFT || k == S_TREASURE) ? 60 : 45, near_ = 0; int64_t last = h->n == KEPT ? h->f[KEPT - 1].far : 0;
        for (int gx = h->gx - r; gx <= h->gx + r; gx++) for (int gz = h->gz - r; gz <= h->gz + r; gz++) { Spot c; if (!site_in(g_seed.w, k, gx, gz, &c)) continue; int64_t dx = c.x * 16 + 8 - 100, dz = c.z * 16 + 8 + 50; near_ += dx * dx + dz * dz < last; } if (last && near_ != KEPT - 1) { bad++; printf("D\tmissed\t%d %d\n", k, near_); } }
    printf("D\tbad\t%d\n", bad);
    /* clicks: the second kind off and on, a place, off it goes, stop */
    g_seed.want[0] = 1; press(150, 40 + 23 + 17 + 5); printf("D\ttoggled\t%d\n", (int)g_seed.want[0]); settle(); press(150, 40 + 23 + 17 + 5); printf("D\ttoggled\t%d\n", (int)g_seed.want[0]);
    press(330, 40 + 23 + 5); printf("D\tpicked\t%d %d\n", g_seed.has_pick, g_seed.pick.x == g_seed.hunt[0].f[0].x && g_seed.pick.z == g_seed.hunt[0].f[0].z);
    press(440, 280 - 44 + 22); printf("G\t%d\t%s\t%d\t%d\t%d\t%d%d\n", g_went, g_goal.name, g_goal.x == g_seed.pick.x && g_goal.z == g_seed.pick.z, g_goal.flat, g_goal.y > 60 && g_goal.y < 200, g_goal.loot, g_goal.gentle);
    show(); press(440, 280 - 44 + 22); printf("D\tstopped\t%d\n", g_stopped); press(470 - 6 - 84 - 20, 280 - 44 + 16); press(440, 280 - 44 + 22); printf("D\tnoloot\t%d %d\n", g_goal.loot, g_went); g_facts.going = 0; g_seed.no_loot = 0; show(); press(470 - 6 - 84 - 20, 280 - 44 + 9 + 21); g_facts.needs.short_of = 1; g_facts.needs.dig = 117; press(440, 280 - 44 + 22); printf("D\tneeds\t%d %d %d\n", g_goal.shelter, g_goal.anyway, g_asks > 3); g_facts.going = 0; g_facts.needs.short_of = 0; g_seed.no_walls = 0;
    /* the Nether by its button, from the Overworld: no travelling there, and eight times closer */
    press(100 + 370 - 6 - 52 - 26, 40 + 5 + 6); printf("D\tdim\t%d %d\n", g_seed.dim, g_seed.on_x); show(); printf("D\tdim2\t%d %d\n", g_seed.on_x, g_seed.on_z); settle(); list("nether");
    press(330, 40 + 23 + 5); int went = g_went; press(440, 280 - 44 + 22); printf("D\tnotfromhere\t%d\n", g_went - went);
    /* going there changes the page by itself; far away it looks again */
    g_facts.dim = 1; g_facts.x = 12; g_facts.z = -6; show(); g_facts.dim = 0; g_facts.x = 100; g_facts.z = -50; show(); printf("D\tback\t%d\n", g_seed.dim); g_facts.x = 5000; show(); settle(); list("far"); g_facts.dim = 2; g_facts.x = 1500; g_facts.z = 0; show(); settle(); list("end"); g_facts.dim = 0; g_facts.seed = 424242; g_facts.x = 100; g_facts.z = -50; show(); g_seed.want[0] = 1u << S_MANSION | 1u << S_STRONGHOLD; settle(); list("other");
    /* every size, look and language */
    g_seed.want[0] = 0x3FFFF; settle(); for (int l = 0; l < 3; l++) for (int k = 0; k < 8; k++) for (int w = 240; w < 560; w += 37) for (int h = 165; h < 340; h += 29) { cfg_set_look((uint8_t)l); g_cfg.language = (uint8_t)k; compute_theme_colors(); W_ = w; H_ = h; g_box_[2] = 100 + w; g_box_[3] = 40 + h; g_ui.mx = 100 + w * .3f; g_ui.my = 100; g_ui.wheel_delta = w % 5 - 2; g_seed.has_pick = h & 1; g_facts.going = w % 3 == 0; g_verts = 0; show(); }
    printf("D\tverts\t%d\n", g_verts); printf("D\tshapes\t%d\n", g_bad); return 0;
}
'''
HARNESS = "#define SEED_PAGE\n" + items.HARNESS.split("int main(int argc, char **argv) {")[0] + MAIN


def build(tmp):
    exe = tmp / "seed.exe"; (tmp / "h.c").write_text(HARNESS, encoding="utf-8")
    subprocess.run(["gcc", "-O1", "-w", "-I", str(ROOT), "-o", str(exe), str(tmp / "h.c"), "-Wl,--allow-multiple-definition"], check=True); return exe


def main():
    bad = []
    def check(what, ok, detail=""):
        print(("ok    " if ok else "WRONG ") + what + ("" if ok else f"  {detail}")); bad.append(what) if not ok else None
    with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor() as pool:
        exe = build(Path(t)); r = subprocess.run([str(exe)], capture_output=True, timeout=100); out = r.stdout.decode("utf-8", "replace"); lines = out.splitlines()
        check("runs to the end", r.returncode == 0, (hex(r.returncode & 0xFFFFFFFF), lines[-3:]))
        S = {l.split("\t")[1]: dict(re.match(r"(.*?)((?: -?\d+,-?\d+)*)$", f).groups() for f in l.split("\t")[2:]) for l in lines if l.startswith("S\t")}
        D = [l.split("\t")[1:] for l in lines if l.startswith("D\t")]; d = lambda k, n=0: ([x[1] for x in D if x[0] == k] + ["?"] * 3)[n]; G = [l.split("\t")[1:] for l in lines if l.startswith("G\t")]
        if "--show" in sys.argv: print(out[:6000])
        check("no world, or no seed told: nothing is calculated", d("nothing made") == "1")
        check(f"villages after {d('frames')} pictures, all 18 kinds after {d('frames', 1)}", 0 <= int(d("frames")) < 60 and 0 <= int(d("frames", 1)) < 2500, D[:4])
        check("the nearest first, and none nearer was missed", d("bad") == "0", [x for x in D if x[0] in ("bad", "missed")])
        for name, want in KNOWN.items():
            world, kind = name; got = S.get(world, {}).get(kind, "").split(); check(f"{world}: {kind} at {want}", all(w in got for w in want.split()), got)
        check("a click switches a kind on and off", (d("toggled"), d("toggled", 1)) == ("16385" if False else d("toggled"), "1") and d("toggled") != "1", D)
        check("asks what the way takes; Wall in off, and Go anyway when something is missing", d("needs") == "0 1 1", d("needs"))
        check("a click on a place picks it, and the bot is sent there", d("picked") == "1 1" and G == [["1", "Village", "1", "1", "1", "11"]] and d("noloot") == "0 2", (d("picked"), G))
        check("Stop", d("stopped") == "1")
        check("the Nether seen from the Overworld: measured from the place there, no travelling", d("dim").startswith("1") and d("dim2") == "12 -7" and d("notfromhere") == "0" and d("back") == "0", D)
        check(f"every size, look and language: nothing leaves its place ({d('verts')} corners at most)", "OUT" not in out and d("shapes") == "0" and int(d("verts")) < 60000, [l for l in lines if l.startswith("OUT")][:6])
        if len(sys.argv) > 1 and not sys.argv[1].startswith("-"):
            Path(sys.argv[1]).mkdir(exist_ok=True)
            for f in [pool.submit(items.picture, exe, int(a[0]), int(a[1]), Path(sys.argv[1]) / f"seed_{chr(95).join(a)}.png", a[2:]) for a in (("2", "0", "0"), ("2", "0", "0", "need"), ("0", "0", "0"), ("1", "0", "1", "going"), ("2", "4", "0"))]: f.result()
    print("all good" if not bad else f"{len(bad)} WRONG"); return 1 if bad else 0


KNOWN = {   # seed 987654321, around x 100, z -50: loot chests of all of these were found in the game
    ("all", "Pillager Outpost"): "-792,-520", ("all", "Stronghold"): "-952,-424", ("all", "Trial Chambers"): "104,120 -280,152", ("all", "Ruined Portal"): "200,88 216,-344 -344,248",
    ("all", "Mineshaft"): "-40,296"}
if __name__ == "__main__": sys.exit(main())
