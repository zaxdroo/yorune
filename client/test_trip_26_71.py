#!/usr/bin/env python3
"""Trips from the Seed page: the shelter at the end, what the way needs, and what it says when it cannot go on.

The world is made up; monsters, blocks and tools follow the game's rules as far as they are known.
Usage: py test_trip_26_71.py [--show]
"""
import re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import test_bots_26_71 as bots
ROOT = Path(__file__).resolve().parent
BASE = bots.HARNESS; BASE = BASE[:BASE.index('    if (!strcmp(t, "stutter"))')]
a = "static float dry_speed(void *b) { int slot = *(int *)(sup + 0x10),"
assert BASE.count(a) == 1
BASE = BASE.replace(a, "static int nopick, iron_, used_ = 61; static float dry_speed(void *b) { int slot = nopick && *(int *)(sup + 0x10) == 1 ? 4 : *(int *)(sup + 0x10),").replace("if (k == B_OBSIDIAN) return slot == 1 ?", "if (k == B_OBSIDIAN) return slot == 1 && !iron_ ?")
assert "&& !iron_" in BASE
MORE = r'''
    /* trip <what> <seed> */
    game(MC_GAME_TYPE, trip_type); stub(g_dll + RVA_STACK_MAX_DAMAGE, trip_most); stub(g_dll + RVA_STACK_DAMAGE, trip_used); const char *what = argv[1]; seed = 777u * (uint32_t)atoi(argv[2]) + 1; real_ = use_inv = 1; int has_blocks = strcmp(what, "dig") && strcmp(what, "gap") && strcmp(what, "bare") && strcmp(what, "bagged");
    make_str((Str *)(item[1] + 0xD8), "minecraft:diamond_pickaxe"); fill(-79, -64, -79, 79, -1, 79, B_STONE); fill(-79, -64, -79, 79, -64, 79, B_BEDROCK); cobs = has_blocks ? 64 : 0; items[5][0x22] = cobs; inv_kind[7] = 7; inv_have[7] = 12; place(-20.5f, 0, .5f); on_ = 0; spin = 0; *(float *)(g_dll + RVA_DELTA_TIME) = .05f;
    SeedTrip g = {20, 70, 0, 1, 0, 0, "Village", 1, 0};
    if (!strcmp(what, "bare")) { fill(-79, -1, -79, 79, -1, 79, B_BEDROCK); }
    if (!strcmp(what, "lake")) fill(8, -4, -12, 32, -1, 12, B_WATER);
    if (!strcmp(what, "gap")) { fill(-6, -60, -79, 12, 20, 79, B_AIR); fill(-6, -63, -79, 12, -58, 79, B_LAVA); }
    if (!strcmp(what, "wall") || !strcmp(what, "wallgood")) { fill(-2, -63, -79, 2, 60, 79, B_OBSIDIAN); iron_ = !strcmp(what, "wall"); g.x = 60; }
    if (!strcmp(what, "pick")) { g.y = -40; g.flat = 0; g.x = 50; } if (!strcmp(what, "far")) { g.x = 900; g.y = -45; g.flat = 0; } if (!strcmp(what, "worn")) { g.y = -40; g.flat = 0; used_ = 1541; } if (!strcmp(what, "none") || !strcmp(what, "bagged")) { g.y = -40; g.flat = 0; nopick = 1; items[1][0x22] = 0; if (*what == 'b') { inv_kind[20] = 1; inv_have[20] = 1; } }
    for (int i = 0; i < 20; i++) step_(); bots_seed(4, &g); for (int i = 0; i < 40; i++) { step_(); bots_seed(4, &g); } SeedNeeds n = ((SeedNews *)bots_seed(0, 0))->needs; printf("ready=%d sure=%d dig=%d picks=%d bag=%d uses=%d hunger=%d food=%d hungry=%d minutes=%d short=%d ", n.ready, n.sure, n.dig, n.picks, n.in_bag, n.uses, n.hunger, n.food, n.hungry, n.minutes, n.short_of);
    if (!strcmp(what, "none") || !strcmp(what, "bagged") || !strcmp(what, "far") || !strcmp(what, "worn")) { printf("\n"); return 0; }
    static char all[4000]; int said_n = 0; char last[200] = ""; bots_seed(1, &g); int broke_at = 0, held = 0, there = 0, shut_at = 0; float low = 20; int open_ = 0;
    for (int i = 0; i < 12000 && !dead; i++) {
        step_(); if (i % 10 == 0) { bot_world(mod); hudn = 0; bot_draw(mod, 0); } if (strcmp(last, last_popup)) { snprintf(last, 200, "%s", last_popup); if (said_n < 3600) said_n += snprintf(all + said_n, 300, "%s / ", last); }
        if (!strcmp(what, "pick") && !broke_at && g_bot.me.y < -8) { broke_at = i + 1; nopick = 1; items[1][0x22] = 0; }
        if (broke_at && g_site.stay == 2 && g_site.shut && !held) held = i; if (held && i == held + 300) { nopick = 0; items[1][0x22] = 1; }
        if (g_site.stay == 1 && g_site.shut) { shut_at = i; break; } if (i > 50 && !g_site.on) break;
    }
    there = whole(g_bot.me.x - g.x) + whole(g_bot.me.z - g.z); int arrived = tick_, need = blocks_to_close(), depth = g_bot.me.y;
    int before = hurt_by; hp = 20; for (int i = 0; i < 7; i++) mob(g_bot.me.x + .5f + (i % 3 - 1) * 5.f + (i == 6 ? 7 : 0), (float)top_from(g_bot.me.x + (i % 3 - 1) * 5, g_bot.me.z + (i / 3 - 1) * 5, 30, -60) + 1, g_bot.me.z + .5f + (i / 3 - 1) * 5.f, i % 3 == 2 ? 0x117B : i % 3 ? 0xB20 : 0xB23, 20);
    if (shut_at) for (int i = 0; i < 3000 && !dead; i++) { step_(); if (hp < low) low = hp; open_ += blocks_to_close() > 0; if (i == 1200) { Cell c = {g_bot.me.x + 1, g_bot.me.y + 1, g_bot.me.z}; set_(c.x, c.y, c.z, B_AIR); } }      /* somebody takes a block out of the wall */
    int closed = blocks_to_close(), on = g_site.on; you[0] = 1; for (int i = 0; i < 30; i++) step_(); you[0] = 0; if (strcmp(last, last_popup)) snprintf(all + said_n, 300, "%s", last_popup);
    printf("open=%d held=%d there=%d high=%d ticks=%d shut=%d need=%d closed=%d on=%d low=%.0f hits=%d after=%d dead=%d lava=%d bad=%d says=%s\n", open_, held > 0, there, depth, arrived, shut_at > 0, need, closed, on, low, hurt_by - before, g_site.on, dead, in_lava, bad_dig, all); if (argc > 3) { Brain *b = g_brain; if (b) printf("%.*s\n", b->logged > 3000 ? 3000 : b->logged, b->log); } return 0;
}
int pid(void *p) { (void)p; return 0x90; }
'''
DECL = "static int trip_type(void *p) { (void)p; return 0; } static int16_t trip_most(uint8_t *s) { (void)s; return s == items[1] ? 1561 : 0; } static int16_t trip_used(uint8_t *s) { (void)s; return (int16_t)used_; }\n"


def main():
    show = "--show" in sys.argv; bad = []
    def check(what, ok, detail=""):
        print(("ok    " if ok else "WRONG ") + what + ("" if ok and not show else f"  {str(detail)[:1200]}"), flush=True); bad.append(what) if not ok else None
    with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(6) as pool:
        exe = Path(t) / "trip.exe"; at = BASE.index("int main(int argc, char **argv) {"); (Path(t) / "h.c").write_text(BASE[:at] + DECL + BASE[at:] + MORE, encoding="utf-8")
        subprocess.run(["gcc", "-O2", "-w", "-fno-builtin", "-I", str(ROOT), "-o", str(exe), str(Path(t) / "h.c"), "-Wl,--allow-multiple-definition"], check=True)
        def play(what, n):
            try: r = subprocess.run([str(exe), what, str(n), *(["log"] if show else [])], capture_output=True, text=True, timeout=80); return r.stdout + ("" if r.returncode == 0 else f"\nCRASH {r.returncode & 0xFFFFFFFF:#x}")
            except subprocess.TimeoutExpired: return "TOO LONG"
        num = lambda o, k: (lambda m: int(m.group(1)) if m else -999)(re.search(rf"\b{k}=(-?\d+)", o))
        runs = {n: [pool.submit(play, n, i) for i in range(1, k + 1)] for n, k in dict(box=6, dig=6, lake=4, pick=4, gap=2, wall=2, wallgood=2, bare=2, none=1, bagged=1, far=1, worn=1).items()}
        out = {n: [f.result() for f in r] for n, r in runs.items()}
        safe = lambda o: num(o, "shut") == 1 and num(o, "need") == 0 and num(o, "closed") == 0 and num(o, "on") == 1 and num(o, "low") >= 8 and num(o, "dead") == 0 and num(o, "after") == 0 and "Walled in" in o and "Your turn again" in o and "CRASH" not in o
        for n, what in (("box", "arrives with blocks: walls itself in, lives among seven monsters, closes a hole, and lets go when you walk"), ("dig", "arrives without a single block: digs itself in, uses what it dug for the roof"), ("lake", "arrives at a lake: finds dry ground first")):
            check(what, all(map(safe, out[n])) and all(num(o, "there") <= 30 for o in out[n]), "\n".join(out[n]))
        check("its pickaxe is gone half way: says how much is left to dig, walls itself in, and goes on when there is a new one", all(safe(o) and num(o, "held") == 1 and re.search(r"No pickaxe left: about \d+ blocks", o) and "A pickaxe: on it goes" in o and num(o, "high") < -30 for o in out["pick"]), "\n".join(out["pick"]))
        check("a chasm and no blocks: says about how many it needs", all((lambda m: m and 10 <= int(m.group(1)) <= 40)(re.search(r"Needs about (\d+) blocks to get across", o)) and num(o, "dead") == 0 and num(o, "lava") == 0 for o in out["gap"]), "\n".join(out["gap"]))
        check("obsidian and an iron pickaxe: names the block and the pickaxe", all("Obsidian is in the way: needs a diamond pickaxe" in o for o in out["wall"]), "\n".join(out["wall"]))
        check("with a diamond pickaxe it simply goes through", all(num(o, "shut") == 1 and num(o, "dead") == 0 and "needs a" not in o and num(o, "there") <= 14 for o in out["wallgood"]), "\n".join(out["wallgood"]))
        check("nothing to dig and no blocks: says so instead of standing there silently", all(re.search(r"put \d+ dirt or cobblestone on the hotbar", o) and num(o, "shut") == 0 for o in out["bare"]), "\n".join(out["bare"]))
        o = out["none"][0]; check("before it goes: no pickaxe, and how many blocks need one", num(o, "short") == 1 and 60 <= num(o, "dig") <= 140 and num(o, "sure") == 1, o)
        o = out["bagged"][0]; check("before it goes: the pickaxe is in the bag, not on the hotbar", num(o, "short") == 2 and num(o, "bag") == 1, o)
        o = out["worn"][0]; check("before it goes: a pickaxe with 20 uses left is not enough", num(o, "short") == 3 and num(o, "uses") == 20, o)
        o = out["far"][0]; check("far beyond what is loaded: about as much, and it says that it is not sure", num(o, "sure") == 0 and 1300 <= num(o, "dig") <= 2200 and num(o, "hungry") >= 20, o)
        o = out["box"][0]; check("on the ground nothing is missing", num(o, "short") == 0 and num(o, "dig") == 0 and num(o, "ready") == 1, o)
    print("all good" if not bad else f"{len(bad)} WRONG"); return 1 if bad else 0


if __name__ == "__main__": sys.exit(main())
