#!/usr/bin/env python3
"""The bot of one folder against another in the same made-up worlds. Usage: py -B compare_bots.py OLD NEW "clutter 1-12" "raid 1-24 armour" ..."""
import os, re, subprocess, sys, tempfile
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from test_bots_26_71 import HARNESS, ROOT
KEYS = "dead mined picked dropped plans ticks walls sprinted took hits lava bad".split()
with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(12) as pool:
    exes = []
    (Path(t) / "h.c").write_text(HARNESS, encoding="utf-8")
    def make(i): e = Path(t) / f"b{i}.exe"; subprocess.run(["gcc", "-O2", "-w", "-fno-builtin", "-I", str(Path(sys.argv[1 + i]).resolve()), "-I", str(ROOT), "-o", str(e), str(Path(t) / "h.c"), "-Wl,--allow-multiple-definition"], check=True); return e
    exes = list(pool.map(make, range(2)))
    def run(e, j):
        try: return subprocess.run([str(e), *j], capture_output=True, text=True, timeout=60).stdout
        except subprocess.TimeoutExpired: return "TIMEOUT"
    jobs = {}
    for a in sys.argv[3:]:
        w = a.split(); lo, _, hi = w[1].partition("-"); jobs[a] = [[pool.submit(run, e, [w[0], str(n), *w[2:]]) for n in range(int(lo), int(hi or lo) + 1)] for e in exes]
    for a, two in jobs.items():
        for name, fs in zip(("old", "new"), two):
            s = defaultdict(float); outs = [f.result() for f in fs]
            for o in outs:
                for k in KEYS:
                    if m := re.search(rf"\b{k}=(-?[\d.]+)", o): s[k] += float(m[1])
            print(f"{a:18} {name}", " ".join(f"{k}={s[k]:.0f}" for k in KEYS if k in s), f"timeouts={outs.count('TIMEOUT')}" if "TIMEOUT" in outs else "", flush=True)
