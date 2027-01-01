#!/usr/bin/env python3
"""The list of tabs on the menu's left side: every tab can be reached in every window size, with the mouse wheel.

Usage: py test_sidebar_26_71.py [folder for pictures]
"""
import sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import test_tab_26_71 as tab
MORE = r'''        else if (!strcmp(cmd, "size")) { g_cfg.win_w = 420; g_cfg.win_h = (float)v; g_cfg.win_x = g_cfg.win_y = 20; g_cfg.sidebar_width = 0; g_cfg.hide_mascot = 1; float *r = (float *)(g_gd + OFF_GD_WIN_SIZE_REAL); r[0] = 640; r[1] = 470; }
        else if (!strcmp(cmd, "mousex")) *(float *)(g_ci + OFF_CI_CURSOR_POS) = (float)v; else if (!strcmp(cmd, "mousey")) *(float *)(g_ci + OFF_CI_CURSOR_POS + 4) = (float)v;
        else if (!strcmp(cmd, "wheel")) g_ui.wheel_delta = v; else if (!strcmp(cmd, "press")) g_ui.click_l = 1; else if (!strcmp(cmd, "openpage")) g_ui.active_tab = (uint8_t)v;
        else if (!strcmp(cmd, "side")) { g_ui.dt = 0.05f; g_ui.time_sec += 0.05f; g_open = 0; cfg_set_look((uint8_t)v); if (g_ui.open_anim < 1) g_ui.open_anim = 1; render_sidebar_ui(g_base); g_ui.click_l = 0; printf("P %d %d %.2f %.2f %d %.1f %.1f\n", g_ui.active_tab, g_bad, g_ui.side_cur, g_ui.side_target, g_ui.wheel_delta, g_cfg.win_h, g_ui.scroll_target); }
        else if (!strcmp(cmd, "rec")) g_rec = v;
        else if (!strcmp(cmd, "shot"))'''
TABS = "Combat Visual Movement Player World Misc Client Enabled Favorites Items Seed Build Customize".split()


def main():
    bad = []; OUT = []
    def check(what, ok, detail=""):
        print(("ok    " if ok else "WRONG ") + what + ("" if ok else f"  {str(detail)[:600]}"), flush=True); bad.append(what) if not ok else None
    assert tab.HARNESS.count('        else if (!strcmp(cmd, "shot"))') == 1
    tab.HARNESS = tab.HARNESS.replace('        else if (!strcmp(cmd, "shot"))', MORE)
    with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(6) as pool:
        exe = tab.build(Path(t))
        def look(high, look_, moves):
            """moves: things to do before the last picture. What comes back: the page's state, and every text with its place."""
            code, out = tab.run(exe, f"wide 640;high 470;size {high};side {look_};side {look_};{moves};rec 1;side {look_};rec 0")
            i = max((k for k, l in enumerate(out) if l.startswith("P ")), default=-1); j = max((k for k, l in enumerate(out[:i]) if l.startswith("P ")), default=-1)
            words = [(l.split(" ", 8)[8], float(l.split(" ")[1]), float(l.split(" ")[2]), float(l.split(" ")[7])) for l in out[j + 1:i] if l.startswith("T ")]
            OUT.extend(l for l in out if l.startswith('OUT'))
            return code, out[i].split(" ")[1:] if i >= 0 else [], [w for w in words if w[1] < 20 + 100 and 48 < w[2] < 20 + high]
            results = {}
        results = {}
        for look_ in range(3):
            for high in (215, 240, 300, 395):
                calm = f"side {look_};" * 30; results[look_, high] = [pool.submit(look, high, look_, m) for m in (calm, f"mousex 40;mousey 100;wheel 1;side {look_};{calm}", f"mousex 40;mousey 100;wheel 99;side {look_};{calm}", f"mousex 40;mousey 100;wheel 99;side {look_};{calm}wheel -99;side {look_};{calm}", f"mousex 300;mousey 100;wheel 3;side {look_};{calm}", f"openpage 8;{calm}")]
        for (look_, high), f in results.items():
            top, one, low, back, other, chosen = [x.result() for x in f]; end = 20 + high
            def tabs(r): return {w[0]: w[2] for w in r[2] if w[3] > .9 and w[0] in TABS}
            seen = set(tabs(top)) | set(tabs(low)); fits = lambda r: all(y > 46 and y + 7 < end for y in tabs(r).values()) and len({round(y, 1) for y in tabs(r).values()}) == len(tabs(r))
            gaps = sorted(tabs(top).values()); rows = min(b - a for a, b in zip(gaps, gaps[1:]))
            check(f"look {look_}, {high} high: all 13 tabs can be reached, none lies over another or outside", all(r[0] == 0 for r in (top, one, low, back, other, chosen)) and seen == set(TABS) and fits(top) and fits(low) and rows > 15, (len(seen), sorted(seen), rows, tabs(top), tabs(low)))
            moved = float(low[1][2]) > 1; check(f"look {look_}, {high} high: the wheel moves the tabs{'' if moved else ' (all fit: nothing to move)'}, and only over them", (not moved and high >= 300 or moved and float(one[1][2]) > 1) and abs(float(back[1][2])) < .2 and abs(float(other[1][2])) < .2 and low[1][4] == "0", (low[1], one[1], back[1], other[1]))
            last = [n for n in tabs(low) if n in tabs(top)]; pinned = max(tabs(top).items(), key=lambda k: k[1]); check(f"look {look_}, {high} high: the last one stays at the bottom", abs(tabs(low).get(pinned[0], -9) - pinned[1]) < .2 and pinned[1] > end - 30, pinned)
            check(f"look {look_}, {high} high: a tab that was chosen comes into view", chosen[1][0] == "8" and "Favorites" in tabs(chosen), tabs(chosen))
        check("nothing is drawn outside or left open", all(x.result()[1][1] == "0" for f in results.values() for x in f), [x.result()[1] for f in results.values() for x in f if x.result()[1][1] != "0"][:3])
        first = results[2, 240][2].result(); y = {w[0]: w[2] for w in first[2]}.get("Favorites", 0)
        calm = "side 2;" * 30; r = look(240, 2, f"mousex 40;mousey 100;wheel 99;side 2;{calm}mousey {int(y) + 3};press 1;side 2;{calm}"); check("a click after scrolling opens the tab under the mouse", r[1][0] == "8", (r[1], y))
        if len(sys.argv) > 1:
            Path(sys.argv[1]).mkdir(exist_ok=True)
            for n, m in (("top", ""), ("low", "mousex 40;mousey 100;wheel 99;side 2;")):
                src = tab.run; tab.run = lambda e, s, m=m: (lambda o: (o[0], ["B 640.0 470.0"] + o[1][max(k for k, l in enumerate(o[1][:-1]) if l.startswith("P ")) + 1:]))(src(e, f"wide 640;high 470;size 240;side 2;{calm}{m}{calm}rec 1;side 2;rec 0"))
                try: tab.picture(exe, "", Path(sys.argv[1]) / f"side_{n}.png")
                finally: tab.run = src
    for l in OUT[:8]: print("   ", l)
    print("all good" if not bad else f"{len(bad)} WRONG"); return 1 if bad else 0


if __name__ == "__main__": sys.exit(main())
