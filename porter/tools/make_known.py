"""Writes src/known.json: values read by hand in newer games, next to those the updater finds there by itself.

Usage: py make_known.py <game.exe> <client.dll>     (reads CHECKED below; run it again when the clues change, then build)
"""
import json, re, struct, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parents[1]
# Minecraft Preview 1.27.22, compared instruction by instruction with 26.71
CHECKED = {"sig.55": 0x38E2F7E, "sig.80": 0x10E04610, "sig.87": 0x115E1A0, "sig.102": 0x1E0CFB5, "sig.109": 0x3935C39,
           "MinecraftGame.f.760": 0x788, "ServerInstance.f.c0": 0xC0, "Level.f.2b0": 0x2C8, "Level.f.90": 0x90, "PacketSender.v.20": 0x20}
LOST = ["sig.49", "WorldGenerator.v.188"]        # takes other input now; its place could not be confirmed
game, client = sys.argv[1:3]
head = open(game, "rb").read(0x400); pe = struct.unpack_from("<I", head, 0x3C)[0]
stamp = [struct.unpack_from("<I", head, pe + o)[0] for o in (8, 80)]
(HERE / "src/known.json").write_text("[]\n")
subprocess.run(["cargo", "build", "--offline", "--release", "--quiet"], cwd=HERE, check=True)
out = subprocess.run([HERE / "target/release/porter.exe", "find", game, client], capture_output=True, text=True, check=True).stdout
found = {m[1]: int(m[3], 16) for m in re.finditer(r"^(\S+\.[fv]\.\w+)\s+(0x\w+) -> (0x\w+)(?!.*neighbours)", out, re.M)}
found = {k: v for k, v in found.items() if k not in CHECKED}
(HERE / "src/known.json").write_text(json.dumps([dict(stamp=stamp, checked=CHECKED, lost=LOST, found=found)]).replace('"found"', '\n "found"') + "\n")
print(len(CHECKED), "checked,", len(found), "found")
