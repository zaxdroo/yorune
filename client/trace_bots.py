#!/usr/bin/env python3
"""One world, tick by tick. Usage: py -B trace_bots.py "lavapit 3 b" [from] [to]"""
import subprocess, sys, tempfile
from pathlib import Path
from test_bots_26_71 import HARNESS, ROOT
import re
a, b = int(sys.argv[2]) if len(sys.argv) > 2 else 0, int(sys.argv[3]) if len(sys.argv) > 3 else 60
h = HARNESS.replace("    if (screen_) { screen_++; bot_screen(mod, ctrl); }\n    bot_tick(mod, gm);", "    if (screen_) { screen_++; bot_screen(mod, ctrl); }\n    bot_tick(mod, gm); if (tick_ >= %d && tick_ <= %d) printf(\"%%d at %%.2f %%.2f %%.2f vy %%.3f hot %%d walk %%.2f %%.2f j%%d side %%d dig %%d %%d,%%d,%%d %%.2f state %%d hp %%.0f %%s | me %%d step %%d/%%d a %%d,%%d,%%d n %%d,%%d,%%d in %%s under %%s next %%s/%%s\\n\", tick_, st[0], box[1], st[2], st[7], hot_(), g_walk.x, g_walk.z, g_walk.jump, g_lava.side, g_dig.on, g_dig.at.x, g_dig.at.y, g_dig.at.z, g_dig.mine, g_bot.state, hp, g_bot.status, g_bot.me.y, g_bot.step, g_brain ? g_brain->steps : 0, P_(0).x, P_(0).y, P_(0).z, P_(1).x, P_(1).y, P_(1).z, nm_(g_bot.me), nm_((Cell){g_bot.me.x, g_bot.me.y - 1, g_bot.me.z}), nm_(P_(1)), nm_((Cell){P_(1).x, P_(1).y - 1, P_(1).z}));" % (a, b))
h = h.replace("static void step_(void) {", "static Cell P_(int i) { Cell z = {0, 0, 0}; return g_brain && g_bot.step + i < g_brain->steps ? g_brain->path[g_bot.step + i] : z; }\nstatic const char *nm_(Cell c) { int b = at_(c.x, c.y, c.z); return XT(b) ? kind_[b].name : names[b]; }\nstatic void step_(void) {", 1)
with tempfile.TemporaryDirectory() as t:
    (Path(t) / "h.c").write_text(h, encoding="utf-8"); exe = Path(t) / "b.exe"
    subprocess.run(["gcc", "-O2", "-w", "-fno-builtin", "-I", str(ROOT), "-o", str(exe), str(Path(t) / "h.c"), "-Wl,--allow-multiple-definition"], check=True)
    print(subprocess.run([str(exe), *sys.argv[1].split()], capture_output=True, text=True, timeout=100).stdout)
