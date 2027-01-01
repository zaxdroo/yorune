#!/usr/bin/env python3
"""The pictures on the preview of the Build page: runs the client's code with a stand-in for the game and looks at every side it draws.
Also: the bag is counted before a build is put anywhere, and what you look at is found.

Usage: py test_buildlook_26_71.py [folder for pictures]      (pictures need the game's own textures and a private list of its blocks)
"""
import json, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import test_build_26_71 as tb
ROOT = Path(__file__).resolve().parent
MAIN = r'''
    if (!strcmp(t, "look")) {                                                 /* look <which> <list of blocks> <camera x y z> <share of the blocks in the bag> <turns> <what: 0 all, 1 no sheet> */
        int which = atoi(argv[2]); land(0); place((float)atof(argv[4]), ground_y + 1, (float)atof(argv[6])); lk_read(argv[3]); lk_ready();
        ask_(BD_NEWS, 0); step_(); ask_(BD_LOAD, which); if (ends(argv[2], length(argv[2]), ".mcstructure")) { ask_(BD_LOAD, 0); static uint8_t in[0x400000]; void *f = fopen(argv[2], "rb"); unsigned long long n = fread(in, 1, sizeof in, f); fclose(f); plan_read(1, in, (uint32_t)n, VirtualAlloc(0, FILE_OUT, 0x3000, 4), FILE_OUT); plan_ready(); } int none = 0, some = 0; for (int i = 0; i < 3; i++) step_(); for (int i = 0; i < g_bp.f.items; i++) none += g_bp.f.item[i].have; give_all(atoi(argv[7])); for (int i = 0; i < 3; i++) step_(); for (int i = 0; i < g_bp.f.items; i++) some += g_bp.f.item[i].have > 0; printf("D bag %d %d %d placed %d\n", none, some, g_bp.f.items, g_bp.f.placed);
        g_bp.f.placed = 1; g_bp.at.x = 2; g_bp.at.z = 1; g_bp.at.y = ground_y + 1 - g_bp.p->sink; for (int i = 0; i < atoi(argv[8]); i++) ask_(BD_TURN, 0); float *cam = (float *)(g_dll + RVA_CAMERA_AT); for (int i = 0; i < 3; i++) cam[i] = (float)atof(argv[4 + i]);
        if (atoi(argv[9]) == 1) *(void **)(g_dll + RVA_UI_NOW) = 0; for (int i = 0; i < 40; i++) step_(); bot_draw(mod, 0); step_(); bot_draw(mod, 0); int kinds = 0, seen = 0; for (int i = 0; i < g_bp.p->kinds; i++) if (g_bp.p->kind[i].how != BY_SKIP) { kinds++; if (g_bp.p->look[i].ok) seen++; else printf("D nolook %s\n", g_bp.p->kind[i].name); }
        if (argc > 10) for (int i = 0; i < g_bp.f.items; i++) printf("D item %s need %d have %d passes %d\n", g_bp.f.item[i].name, g_bp.f.item[i].need, g_bp.f.item[i].have, g_bp.passes); lk_on = 1; bot_world(mod); lk_on = 0; printf("D looks %d of %d quads %d fetched %d wrong %d refs %d open %d icons %d\n", seen, kinds, g_bp.p->quads, lk_fetched, lk_wrong, *(int *)(lk_owner + 8), lk_begun, lk_icons);
        spin = 0; place(.5f, ground_y + 1, -.5f); float a = 0; int hits = 0, right = 0; const char *said_ = ""; for (int p = 10; p < 60; p += 10) for (int y = 0; y < 360; y += 10) { rot[0] = p; rot[1] = y; step_(); if (g_bp.aimed >= 0) { hits++; const float *e = st; float up = p * .01745329f, yy = y * .01745329f, d[3] = {-sine(yy) * sine(up + 1.5707963f), -sine(up), sine(yy + 1.5707963f) * sine(up + 1.5707963f)}; Cell c = plan_cell(g_bp.aimed); float m[3] = {c.x + .5f - e[0], c.y + .5f - e[1], c.z + .5f - e[2]}, along = m[0] * d[0] + m[1] * d[1] + m[2] * d[2], off = m[0] * m[0] + m[1] * m[1] + m[2] * m[2] - along * along; right += off < .78f && along > 0; } } (void)a; (void)said_; printf("D aimed %d %d\n", hits, right);
        lk_sheet += 8; for (int i = 0; i < 90; i++) { step_(); if (i % 30 == 29) bot_draw(mod, 0); } printf("D again %d refs %d looked %d\n", lk_fetched, *(int *)(lk_owner + 8), g_bp.looked); *(int *)(level + 0) = 0; return 0;
    }
    return 9;
}
int pid('''
DECL = r'''
double atof(const char *); int sscanf(const char *, const char *, ...);
/* ---- what blocks look like ---- */
static struct { uint8_t look[0x80], side[6][0xD0], list[6][24 * 16], spot[6][0x60], off[0x60]; int variant; uint8_t to[6]; float box[6]; } lk[256]; static int lk_on, lk_wrong, lk_fetched, lk_begun, lk_icons, lk_has[256]; static uint64_t lk_sheet = 0x1000; static void *lk_all[600]; static uint8_t lk_pal[0x100], lk_ui[8], lk_owner[0x20]; static void *lk_uivt[0x200 / 8]; static float lk_col[4], lk_ink[4]; static int lk_kind;
static int lk_no(void *b) { return (int)(((uint8_t *)b - blk[0]) / 0x140); }
static uint8_t *lk_look(void *b) { int i = lk_no(b); if (i < 0 || i > 255 || !lk_has[i]) { lk_wrong++; return 0; } return lk[i].look; }
static int lk_variant(void *type, void *b) { if (*(void **)((uint8_t *)b + 0x68) != type) lk_wrong++; return lk[lk_no(b)].variant; }
static uint8_t lk_side(void *type, uint8_t s, void *b) { (void)type; return lk[lk_no(b)].to[s]; }
static const float *lk_box(void *type, void *b, float *room) { (void)type; for (int i = 0; i < 6; i++) room[i] = lk[lk_no(b)].box[i]; return room; }
/* lines: name|states|shape|variant|six sides|six numbers of the box|six pictures: u0,v0,u1,v1 */
static void lk_read(const char *path) {
    void *f = fopen(path, "r"); char line[900]; int n = 0; while (fgets(line, 900, f)) { char *part[8]; int k = 0; part[k++] = line; for (char *c = line; *c; c++) { if (*c == '|' && k < 8) { *c = 0; part[k++] = c + 1; } if (*c == '\n') *c = 0; } if (k < 7) continue; int i = K(part[0], part[1]); lk_has[i] = 1; lk_all[n++] = blk[i]; *(int *)(lk[i].look + 0x10) = atoi(part[2]); lk[i].variant = atoi(part[3]); sscanf(part[5], "%f,%f,%f,%f,%f,%f", lk[i].box, lk[i].box + 1, lk[i].box + 2, lk[i].box + 3, lk[i].box + 4, lk[i].box + 5); int to[6]; sscanf(part[4], "%d,%d,%d,%d,%d,%d", to, to + 1, to + 2, to + 3, to + 4, to + 5); char *c = part[6];
        *(void **)(lk[i].look + 0x60) = lk[i].side[0]; *(void **)(lk[i].look + 0x68) = lk[i].side[0] + sizeof lk[i].side; float none[5] = {1, .97f, .97f, .99f, .99f}; for (int j = 0; j < 5; j++) ((float *)lk[i].off)[j] = none[j]; int v = lk[i].variant < 15 && lk[i].variant >= 0 ? lk[i].variant : 0;
        for (int s = 0; s < 6; s++) { lk[i].to[s] = (uint8_t)to[s]; int d = to[s]; float *p = (float *)lk[i].spot[d]; p[0] = 1; for (int j = 1; j < 5; j++) { p[j] = (float)atof(c); while (*c && *c != ',') c++; if (*c) c++; } }
        for (int d = 0; d < 6; d++) { *(void **)(lk[i].side[d] + 0x68) = lk[i].list[d]; *(void **)(lk[i].side[d] + 0x70) = lk[i].list[d] + 24 * (v + 1); for (int j = 0; j <= v; j++) { uint8_t *p = j == v ? lk[i].spot[d] : lk[i].off; *(void **)(lk[i].list[d] + 24 * j) = p; *(void **)(lk[i].list[d] + 24 * j + 8) = p + 0x60; } }
    } fclose(f); *(void **)(level + OFF_LEVEL_BLOCKS) = lk_pal; *(void **)(lk_pal + OFF_BLOCKS_LIST) = lk_all; *(void **)(lk_pal + OFF_BLOCKS_LIST + 8) = lk_all + n;
}
static void *lk_name(uint64_t *out, const char *s) { if (strcmp(s, "particles_blend")) lk_wrong++; out[0] = 7; return out; }
static uint8_t **lk_material(uint64_t *n) { static uint8_t info[0x60]; static void *m[2]; if (n[0] != 7) lk_wrong++; *(void **)(info + 0x48) = info; m[0] = info; return (uint8_t **)m; }
static void lk_gone(void *o) { (void)o; lk_wrong++; }
static void *lk_get(void *ui, void **out, uint8_t *from, uint8_t again) { static void *vt[2] = {lk_gone, lk_gone}; if (ui != lk_ui || again || *(int *)from || strcmp((char *)from + 8, "atlas.terrain") || *(uint64_t *)(from + 0x18) != 13 || *(uint64_t *)(from + 0x20) != 15 || *(uint64_t *)(from + 0x28) != 0x4d7796e4790a9c6bull || *(uint64_t *)(from + 0x30) != 0xe2142ba8ff0b2bb4ull) lk_wrong++; if (!*(void **)lk_owner) { *(void **)lk_owner = vt; *(int *)(lk_owner + 8) = 10; *(int *)(lk_owner + 12) = 10; } *(int *)(lk_owner + 8) += 2; out[0] = (void *)lk_sheet; out[1] = lk_owner; out[2] = (void *)lk_sheet; out[3] = lk_owner; lk_fetched++; return out; }
static void lk_begin(void *t, uint8_t kind, int a, uint8_t b) { (void)t; (void)a; (void)b; if (lk_begun) lk_wrong++; lk_begun = 1; lk_kind = kind; lk_col[3] = -1; }
static void lk_color(void *t, float r, float g, float b, float a) { (void)t; lk_col[0] = r; lk_col[1] = g; lk_col[2] = b; lk_col[3] = a; }
static void lk_setink(float r, float g, float b, float a) { lk_ink[0] = r; lk_ink[1] = g; lk_ink[2] = b; lk_ink[3] = a; }
static int lk_n; static float lk_v[8][5];
static void lk_put(void *t, float x, float y, float z, float u, float v) { (void)t; if (!lk_begun || lk_kind != 1 || lk_col[3] < 0) lk_wrong++; if (!lk_on) return; float *p = lk_v[lk_n++]; p[0] = x; p[1] = y; p[2] = z; p[3] = u; p[4] = v; if (lk_n == 4) { lk_n = 0; printf("Q"); for (int i = 0; i < 4; i++) for (int k = 0; k < 5; k++) printf(" %.4f", lk_v[i][k]); printf(" %.3f %.3f %.3f %.3f\n", lk_col[0], lk_col[1], lk_col[2], lk_col[3]); } }
static void lk_plain(void *t, float x, float y, float z) { (void)t; if (!lk_begun) lk_wrong++; if (!lk_on) return; float *p = lk_v[lk_n++]; p[0] = x; p[1] = y; p[2] = z; if (lk_n == (lk_kind == 1 ? 8 : 2)) { int m = lk_kind == 1 ? 4 : 2; lk_n = 0; printf(lk_kind == 1 ? "P" : "L"); for (int i = 0; i < m; i++) for (int k = 0; k < 3; k++) printf(" %.4f", lk_v[i][k]); printf(" %.3f %.3f %.3f %.3f\n", lk_ink[0], lk_ink[1], lk_ink[2], lk_ink[3]); } }
static void lk_mesh(void *a, void *t, void *m) { if (!a || !t || !m || !lk_begun || lk_n) lk_wrong++; lk_begun = 0; }
static void lk_meshp(void *a, void *t, void **m, void **p) { if (!a || !t || !m || !*m || p[0] != (void *)lk_sheet || !lk_begun || lk_n) lk_wrong++; lk_begun = 0; }
static void lk_icon(void *ui, void *c, uint8_t *stack, float x, float y, float k, int layer) { (void)ui; if (c != ci || layer != 90 || !(x > 0 && y > 0 && k > .5f)) lk_wrong++; if (stack[0x20] != 77) lk_wrong++; lk_icons++; }
static void lk_new(uint8_t *s) { s[0x20] = 1; } static void lk_copy(uint8_t *s, const uint8_t *from) { if (s[0x20] != 1 || !*(void **)(from + 8)) lk_wrong++; s[0x20] = 77; } static void lk_end(uint8_t *s) { if (s[0x20] != 77) lk_wrong++; s[0x20] = 0; }
static void lk_ready(void) {
    game(MC_BLOCK_LOOK, lk_look); game(MC_ITEM_ICON, lk_icon); typevt[VT_BLOCK_VARIANT / 8] = lk_variant; typevt[VT_BLOCK_SIDE / 8] = lk_side; typevt[VT_BLOCK_BOX / 8] = lk_box; lk_uivt[VT_UI_PICTURE / 8] = lk_get; *(void **)lk_ui = lk_uivt; *(void **)(g_dll + RVA_UI_NOW) = lk_ui; stub(g_dll + RVA_NAME_CTOR, lk_name); stub(g_dll + RVA_MATERIAL, lk_material); stub(g_dll + RVA_MESH_PICTURE, lk_meshp); stub(g_dll + RVA_RENDER_MESH, lk_mesh); stub(g_dll + RVA_TESS_SPOT, lk_put); stub(g_dll + RVA_TESS_VERTEX, lk_plain); stub(g_dll + RVA_TESS_BEGIN, lk_begin); stub(g_dll + RVA_TESS_COLOR, lk_color); stub(g_dll + RVA_DRAW_SET_COLOR, lk_setink); stub(g_dll + RVA_STACK_CTOR, lk_new); stub(g_dll + RVA_STACK_ASSIGN, lk_copy); stub(g_dll + RVA_STACK_DTOR, lk_end);
    static uint8_t shop[64][0x80]; static const char *const all[] = {"oak_planks", "bookshelf", "enchanting_table", "torch", "stone_hoe", "water_bucket", "obsidian", "furnace", "hopper", "wooden_door"}; for (int i = 0; i < 10; i++) *(void **)(shop[i] + 8) = &weak_[good(all[i])]; *(void **)(lp + OFF_PLAYER_CREATIVE) = shop; *(void **)(lp + OFF_PLAYER_CREATIVE + 8) = shop + 10;
}
'''
EYE = (-3.5, 54.5, -4.5)
CELL, ROOM = 16, 32                                                             # the made-up sheet: 32 by 32 pictures


def spot(names, pic):
    """Where the made-up sheet has this picture."""
    i = names.setdefault(pic, len(names)); x, y = i % ROOM, i // ROOM
    return x / ROOM, y / ROOM, (x + 1) / ROOM, (y + 1) / ROOM


def line(names, name, states, shape, variant, faces, box, tex):
    st = ";".join(f"{k}={v}" for k, v in states.items())
    return "|".join([name, st, str(shape), str(variant), ",".join(map(str, faces)), ",".join(f"{b:.4f}" for b in box), ",".join(f"{v:.6f}" for t in tex for v in spot(names, t))])


CUBE, SAME = (0, 0, 0, 1, 1, 1), (0, 1, 2, 3, 4, 5)
SIDES = ["south", "west", "north", "east"]                                      # the order the game counts them in


def made_up(names):
    """A few blocks as the game describes them, so that this runs without the game."""
    out = []; add = lambda *a: out.append(line(names, *a)); one = lambda n, t=None, **s: add(n, s, 0, 0, SAME, CUBE, [t or n] * 6)
    for n in ("dirt", "oak_planks", "cobblestone", "glass", "obsidian", "crafting_table", "sand", "stone", "white_concrete"): one(n)
    add("grass_block", {}, 0, 0, SAME, CUBE, ["dirt", "grass_top"] + ["grass_side"] * 4)
    add("bookshelf", {}, 0, 0, SAME, CUBE, ["oak_planks"] * 2 + ["bookshelf"] * 4)
    add("enchanting_table", {}, 67, 0, SAME, (0, 0, 0, 1, .75, 1), ["enchant_down", "enchant_top"] + ["enchant_side"] * 4)
    add("farmland", {"moisturized_amount": 0}, 0, 1, SAME, (0, 0, 0, 1, .9375, 1), ["dirt", "farmland"] + ["dirt"] * 4)
    for i, a in enumerate("yxz"):
        ends = {"y": (0, 1), "x": (4, 5), "z": (2, 3)}[a]; add("oak_log", {"pillar_axis": a}, 31, i, [f if a == "y" else 1 if f in ends else 5 for f in range(6)], CUBE, ["log_top" if f in ends else "log" for f in range(6)])
    for i, w in enumerate(SIDES):
        front = (3, 4, 2, 5)[i]; add("furnace", {"minecraft:cardinal_direction": w}, 0, i, [f if f < 2 else 3 if f == front else 2 for f in range(6)], CUBE, ["furnace_top"] * 2 + ["furnace_front" if f == front else "furnace_side" for f in range(2, 6)])
        add("chest", {"minecraft:cardinal_direction": w}, 22, i, [1, 1] + [3 if f == front else 5 for f in range(2, 6)], (.025, 0, .025, .975, .95, .975), ["chest_top"] * 2 + ["chest_front" if f == front else "chest_side" for f in range(2, 6)])
        add("fence_gate", {"in_wall_bit": "#0", "minecraft:cardinal_direction": w, "open_bit": "#0"}, 21, i, SAME, CUBE, ["oak_planks"] * 6)
        add("wooden_door", {"minecraft:cardinal_direction": w, "upper_block_bit": "#0"}, 7, 0, SAME, CUBE, ["door_lower"] * 2 + ["door_upper"] * 4)
        add("oak_stairs", {"upside_down_bit": "#0", "weirdo_direction": i}, 10, 0, SAME, CUBE, ["oak_planks"] * 6)
    for i, h in enumerate(("bottom", "top")): add("oak_slab", {"minecraft:vertical_half": h}, 67, i, SAME, (0, .5 * i, 0, 1, .5 + .5 * i, 1), ["oak_planks"] * 6)
    for i, (w, b) in enumerate({"unknown": (.4, 0, .4, .6, .6, .6), "west": (0, .2, .35, .3, .8, .65), "east": (.7, .2, .35, 1, .8, .65), "north": (.35, .2, 0, .65, .8, .3), "south": (.35, .2, .7, .65, .8, 1), "top": (.4, 0, .4, .6, .6, .6)}.items()): add("torch", {"torch_facing_direction": w}, 2, i, SAME, b, ["torch"] * 6)
    add("oak_fence", {}, 11, 0, SAME, CUBE, ["oak_planks"] * 6); add("wheat", {"growth": 0}, 92, 0, SAME, (0, 0, 0, 1, .25, 1), ["wheat"] * 6); add("reeds", {"age": 0}, 155, 0, SAME, (.125, 0, .125, .875, 1, .875), ["reeds"] * 6)
    add("water", {"liquid_depth": 0}, 4, 0, SAME, CUBE, ["water_still"] * 2 + ["water_flow"] * 4); add("lava", {"liquid_depth": 0}, 4, 0, SAME, CUBE, ["lava_still"] * 2 + ["lava_flow"] * 4)
    for f in range(6): add("hopper", {"facing_direction": f}, 74, f, SAME, CUBE, ["hopper_inside", "hopper_top"] + ["hopper_outside"] * 4); add("piston", {"facing_direction": f}, 76, 0, SAME, CUBE, ["piston"] * 6); add("observer", {"minecraft:facing_direction": ["down", "up", "north", "south", "west", "east"][f]}, 84, 0, SAME, CUBE, ["observer"] * 6)
    add("redstone_wire", {"redstone_signal": 0}, 5, 0, SAME, (0, 0, 0, 1, .0625, 1), ["wire"] * 6)
    return out


def real(names, wanted):
    """The same from the private list of the real game's blocks."""
    out, count = [], 0
    for b in json.loads((ROOT / "tools_live/build/looks.json").read_text(encoding="utf-8")):
        n = b["name"][10:]
        if n not in wanted | {'white_concrete'} or "tex" not in b: continue
        bits = {k for k in b["states"] if k.endswith("_bit")}; states = {k: f"#{v}" if k in bits else v for k, v in b["states"].items()}
        if len(states) > 8 or any(len(str(k)) > 31 for k in states): continue
        out.append(line(names, n, states, b["shape"], b["variant"], b["faces"], b["box"], b["tex"])); count += 1
    return out


def program(folder):
    src = tb.HARNESS.replace("    return 9;\n}\nint pid(", MAIN); at = src.index("static void ask_(int what, int v)"); src = src[:at] + DECL + src[at:]
    assert "lk_ready();" in src
    exe = folder / "look.exe"; (folder / "l.c").write_text(src, encoding="utf-8")
    subprocess.run(["gcc", "-O2", "-w", "-fno-builtin", "-I", str(ROOT), "-o", str(exe), str(folder / "l.c"), "-Wl,--allow-multiple-definition"], check=True); return exe


def picture(out, names, camera, where, textures):
    """Draws what the game was given, as seen from the camera."""
    import math, numpy as np
    from PIL import Image
    sheet = np.zeros((ROOM * CELL, ROOM * CELL, 4), np.float32)
    for n, i in names.items():
        p = next((q for e in ("png", "tga") for q in [textures / f"{n}.{e}"] if q.exists()), None)
        if not p and n.split('_')[0] != 'unknown': sheet[i // ROOM * CELL:(i // ROOM + 1) * CELL, i % ROOM * CELL:(i % ROOM + 1) * CELL] = (.5, .5, .55, 1); print('no picture of', n)
        if p: im = Image.open(p).convert("RGBA").crop((0, 0, 16, 16)); sheet[i // ROOM * CELL:(i // ROOM + 1) * CELL, i % ROOM * CELL:(i % ROOM + 1) * CELL] = np.asarray(im, np.float32) / 255
    Wd, Ht = 1000, 640; img = np.zeros((Ht, Wd, 3), np.float32); img[:] = (.55, .73, .95); look = [a - b for a, b in zip(where, camera)]; flat = math.hypot(look[0], look[2]); f = np.array(look) / math.hypot(flat, look[1]); r = np.array([-f[2], 0, f[0]]); r /= np.linalg.norm(r); u = np.cross(r, f); zoom = 1.25 * Ht / 2
    def quad(p, uv, col):
        p = np.array(p, np.float64); z = p @ f
        if (z < .1).any(): return
        x, y = Wd / 2 + p @ r / z * zoom, Ht / 2 - p @ u / z * zoom
        for a, b, c in ((0, 1, 2), (0, 2, 3)):
            x0, x1, y0, y1 = int(max(0, min(x[[a, b, c]]))), int(min(Wd - 1, max(x[[a, b, c]]) + 1)), int(max(0, min(y[[a, b, c]]))), int(min(Ht - 1, max(y[[a, b, c]]) + 1))
            if x1 <= x0 or y1 <= y0: continue
            gx, gy = np.meshgrid(np.arange(x0, x1) + .5, np.arange(y0, y1) + .5); d = (y[b] - y[c]) * (x[a] - x[c]) + (x[c] - x[b]) * (y[a] - y[c])
            if abs(d) < 1e-9: continue
            wa = ((y[b] - y[c]) * (gx - x[c]) + (x[c] - x[b]) * (gy - y[c])) / d; wb = ((y[c] - y[a]) * (gx - x[c]) + (x[a] - x[c]) * (gy - y[c])) / d; wc = 1 - wa - wb; m = (wa >= 0) & (wb >= 0) & (wc >= 0); part = img[y0:y1, x0:x1]
            if uv is None: rgba = np.broadcast_to(np.array(col, np.float32), gx.shape + (4,))
            else:
                i = wa / z[a] + wb / z[b] + wc / z[c]; tu = (wa * uv[a][0] / z[a] + wb * uv[b][0] / z[b] + wc * uv[c][0] / z[c]) / i; tv = (wa * uv[a][1] / z[a] + wb * uv[b][1] / z[b] + wc * uv[c][1] / z[c]) / i
                rgba = sheet[np.clip((tv * ROOM * CELL).astype(int), 0, ROOM * CELL - 1), np.clip((tu * ROOM * CELL).astype(int), 0, ROOM * CELL - 1)] * np.array(col, np.float32)
            al = (rgba[..., 3] * m)[..., None]; part[:] = part * (1 - al) + rgba[..., :3] * al
    gy = 51 - camera[1]
    for gx in range(-14, 24):
        for gz in range(-14, 24): quad([(gx + a - camera[0], gy, gz + b - camera[2]) for a, b in ((0, 0), (1, 0), (1, 1), (0, 1))], None, (.40, .58, .27, 1) if (gx + gz) & 1 else (.43, .62, .29, 1))
    for l in out.splitlines():
        v = l.split(" ")
        if v[0] == "Q": n = list(map(float, v[1:])); quad([n[5 * i:5 * i + 3] for i in range(4)], [n[5 * i + 3:5 * i + 5] for i in range(4)], n[20:24])
        elif v[0] == "P": n = list(map(float, v[1:])); quad([n[3 * i:3 * i + 3] for i in range(4)], None, n[12:16])
        elif v[0] == "L":
            n = list(map(float, v[1:])); a, b = np.array(n[:3]), np.array(n[3:6])
            for k in np.linspace(0, 1, 160):
                p = a + (b - a) * k; z = p @ f
                if z < .1: continue
                x, y = int(Wd / 2 + p @ r / z * zoom), int(Ht / 2 - p @ u / z * zoom)
                if 0 <= x < Wd and 0 <= y < Ht: img[y, x] = img[y, x] * (1 - n[9]) + np.array(n[6:9]) * n[9]
    return Image.fromarray((np.clip(img, 0, 1) * 255).astype("uint8"))


def out_of_order(sides, lines=4000):
    """How many lines of sight from the eye meet two cells in the wrong order of drawing. Slabs next to blocks were drawn by distance once, and overlapped."""
    import numpy as np
    if not sides: return 0
    p = np.array([[c[:3] for c in v] for v in sides]); nor = np.cross(p[:, 1] - p[:, 0], p[:, 3] - p[:, 0]); nor /= np.linalg.norm(nor, axis=1)[:, None]; off = (nor * p[:, 0]).sum(1); mid = p.mean(1) + EYE
    rng = np.random.default_rng(5); which = rng.integers(0, len(p), lines); a, b = rng.random((2, lines, 1)); aim = p[which, 0] + (p[which, 1] - p[which, 0]) * a + (p[which, 3] - p[which, 0]) * b; bad = 0
    e1, e2 = p[:, 1] - p[:, 0], p[:, 3] - p[:, 0]; l1, l2 = (e1 * e1).sum(1), (e2 * e2).sum(1)
    for d in aim / np.linalg.norm(aim, axis=1)[:, None]:
        n = nor @ d; ok = np.abs(n) > 1e-6; t = np.where(ok, off / np.where(ok, n, 1), -1); h = t[:, None] * d - p[:, 0]; u, v = (h * e1).sum(1) / l1, (h * e2).sum(1) / l2
        hit = np.nonzero(ok & (t > .05) & (u > 1e-3) & (u < .999) & (v > 1e-3) & (v < .999))[0]                      # in the order of drawing
        cell = np.floor(mid[hit] + d * .02); last = None
        for k, c in zip(t[hit], cell):
            if last is not None and k > last[0] + 1e-3 and (c != last[1]).any(): bad += 1; break
            last = (k, c)
    return bad


def main():
    bad = []
    def check(what, ok, detail=""):
        print(("ok    " if ok else "WRONG ") + what + ("" if ok else f"  {str(detail)[:700]}"), flush=True); bad.append(what) if not ok else None
    with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(6) as pool:
        t = Path(t); exe = program(t); names = {}; (t / "made.txt").write_text("\n".join(made_up(names)) + "\n")
        def look(which, listed, cam, share=100, turns=0, what=0):
            r = subprocess.run([str(exe), "look", *map(str, (which, listed, *cam, share, turns, what))], capture_output=True, text=True, timeout=80); return r.stdout + ("" if r.returncode == 0 else f"\nCRASH {r.returncode & 0xFFFFFFFF:#x}")
        cam = EYE; runs = {(b, turn): pool.submit(look, b, t / "made.txt", cam, 100, turn) for b in range(7) for turn in range(4)}; few = pool.submit(look, 5, t / "made.txt", cam, 40); plain = pool.submit(look, 5, t / "made.txt", cam, 100, 0, 1)
        out = {k: f.result() for k, f in runs.items()}; D = lambda o, w: next((list(map(int, re.findall(r"-?\d+", l))) for l in o.splitlines() if l.startswith("D " + w + " ")), [-1] * 9)
        check("runs to the end", all("CRASH" not in o for o in out.values()), [k for k, o in out.items() if "CRASH" in o])
        check("the bag is counted before the build is put anywhere", all(D(o, "bag")[0] == 0 and D(o, "bag")[1] == D(o, "bag")[2] and D(o, "bag")[3] == 0 for o in out.values()), [D(o, "bag") for o in out.values()])
        check("every block of all seven builds has its pictures", all(D(o, "looks")[0] == D(o, "looks")[1] > 0 for o in out.values()), sorted({l for o in out.values() for l in o.splitlines() if "nolook" in l}))
        check("asks the game properly, gives back what it borrows, leaves no drawing open", all(D(o, "looks")[4] == 0 and D(o, "looks")[5] == 12 and D(o, "looks")[6] == 0 and D(o, "again")[1] == 12 for o in out.values()), [(D(o, "looks"), D(o, "again")) for o in out.values()][:4])
        check("another texture pack: it looks again", all(D(o, "again")[0] > D(o, "looks")[3] and D(o, "again")[2] == 1 for o in out.values()))
        check("what you look at is found, along the view", all(D(o, "aimed")[0] == D(o, "aimed")[1] for o in out.values()) and sum(D(o, "aimed")[0] for o in out.values()) > 200, [D(o, "aimed") for o in out.values()])
        wrong = []; far_wrong = 0; count = colours = 0; dots = set()
        back = {i: n for n, i in names.items()}
        def quads(o):
            for l in o.splitlines():
                if l.startswith("Q "): n = list(map(float, l.split(" ")[1:])); yield [n[5 * i:5 * i + 5] for i in range(4)], n[20:24]
        for key, o in out.items():
            far_wrong += out_of_order([v for v, c in quads(o) if c[3] > .85])
            for v, col in quads(o):
                if v[0][3:] == v[2][3:]: colours += 1; dots.add(tuple(v[0][3:])); continue
                count += 1; u = [p[3] for p in v]; w = [p[4] for p in v]; mid = [sum(p[k] for p in v) / 4 for k in range(3)]; far = sum(x * x for x in mid) ** .5
                cell = {(int(a * ROOM), int(b * ROOM)) for a, b in ((min(u) + 2e-4, min(w) + 2e-4), (max(u) - 2e-4, max(w) - 2e-4))}
                if len(cell) != 1 or next(iter(cell))[0] + ROOM * next(iter(cell))[1] not in back or max(u) - min(u) <= 0 or max(w) - min(w) <= 0: wrong.append((key, v))
        check(f"{count} sides drawn: each shows exactly one picture", not wrong and count > 2000, wrong[:2])
        check(f"{colours} plain ones, all from the white block", len(dots) == 1 and colours > 2000 and back[int(next(iter(dots))[0] * ROOM) + ROOM * int(next(iter(dots))[1] * ROOM)] == "white_concrete", dots)
        check("along 4000 lines of sight: what is nearer is drawn later, so nothing shines through what is in front of it", far_wrong == 0, far_wrong)
        pic = lambda v: back[int(sum(p[3] for p in v) / 4 * ROOM) + ROOM * int(sum(p[4] for p in v) / 4 * ROOM)]
        fronts = {}                                                             # the furnace of the house: its front turns with the house
        for turn in range(4):
            for v, _ in quads(look(3, t / "made.txt", (5.5, 56.5, 4.5), 100, turn)):
                if v[0][3:] != v[2][3:] and pic(v) in ("furnace_front", "chest_front"): a = [abs(v[0][k] - v[2][k]) < .03 for k in (0, 2)]; fronts.setdefault(pic(v), {}).setdefault(turn, set()).add("x" if a[0] else "z")
        check("a furnace shows its front on another side after each quarter", all(len(s) == 1 for s in fronts.get("furnace_front", {0: ()}).values()) and len({tuple(s) for s in fronts.get("furnace_front", {}).values()}) == 2, fronts)
        o = few.result(); cols = {(round(c[0], 2) < round(c[1], 2)) for v, c in quads(o) if v[0][3:] != v[2][3:]}; check("green where you have it, red where not", cols == {True, False} and D(o, "looks")[7] > 0, (cols, D(o, "looks")))
        o = plain.result(); check("without the sheet of pictures: coloured cubes, as before", "\nQ " not in o and o.count("\nP ") > 20 and D(o, "looks")[4] == 0, D(o, "looks"))
        game = ROOT / "_private_game_icons/blocks"
        if len(sys.argv) > 1 and game.is_dir() and (ROOT / "tools_live/build/looks.json").exists():
            Path(sys.argv[1]).mkdir(exist_ok=True); kinds = set(re.findall(r"\|([a-z_]+) -?\d+ -?\d+ -?\d+ [1-9]", subprocess.run([str(exe), "ready"], capture_output=True, text=True).stdout)); names2 = {}; (t / "real.txt").write_text("\n".join(real(names2, kinds)) + "\n"); print(sorted(kinds))
            for b, c, at, share in ((0, (-3, 58, -5), (6, 51, 6), 100), (3, (-4, 56.5, -7), (5.5, 53, 4.5), 60), (5, (-2.5, 55, -3.5), (5, 51.8, 4), 50), (6, (-3, 56.5, -5), (6, 51, 6), 100), (2, (-2, 55, -4), (5, 51.5, 4), 100), (4, (-2, 54, -4), (4, 53, 2), 60), (1, (-3, 56, -5), (6, 51.5, 5), 100)):
                o = look(b, t / "real.txt", c, share); print(b, D(o, "looks"), sorted({l for l in o.splitlines() if "nolook" in l})[:6]); picture(o, names2, c, at, game).save(Path(sys.argv[1]) / f"look_{b}.png")
    print("all good" if not bad else f"{len(bad)} WRONG"); return 1 if bad else 0


if __name__ == "__main__": sys.exit(main())
