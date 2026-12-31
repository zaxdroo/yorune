#!/usr/bin/env python3
"""Plays chosen made-up worlds with the bot from any folder. Usage: py -B try_bots.py FOLDER "lavapit 1 blocks" "pigs 1-8" ..."""
import re, subprocess, sys, tempfile, os
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from test_bots_26_71 import HARNESS, ROOT
src = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(10) as pool:
    exe = Path(t) / "b.exe"; (Path(t) / "h.c").write_text(HARNESS, encoding="utf-8")
    subprocess.run(["gcc", "-O2", "-w", "-fno-builtin", "-I", str(src), "-I", str(ROOT), "-o", str(exe), str(Path(t) / "h.c"), "-Wl,--allow-multiple-definition"], check=True)
    jobs = []
    for a in sys.argv[2:]:
        w = a.split(); m = re.fullmatch(r"(\d+)-(\d+)", w[1]) if len(w) > 1 else None
        for n in range(int(m[1]), int(m[2]) + 1) if m else [w[1] if len(w) > 1 else "1"]: jobs.append([w[0], str(n), *w[2:]])
    def run(j):
        try: r = subprocess.run([str(exe), *j], capture_output=True, text=True, timeout=100); return r.stdout + (f"CRASH {r.returncode & 0xFFFFFFFF:#x}" if r.returncode else "")
        except subprocess.TimeoutExpired: return "TIMEOUT"
    keep = os.environ.get("KEEP", "burnt first back took alive hurtby missed hits hp dead picked mined placed ticks bad status").split()
    for j, o in zip(jobs, pool.map(run, jobs)):
        got = [f"{k}={m[1]}" for k in keep if (m := re.search(rf"\b{k}=(\S+(?: \w+)*?)(?= \w+=|\n|$)", o))]
        print(" ".join(j).ljust(20), " ".join(got) if got else o)
