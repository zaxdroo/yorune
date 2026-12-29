"""Checks a client made by the updater with the older test tools, which share no code with it.
Usage: py check_made.py <game.exe> <new client.dll>      (for a scrambled test game or a real one)"""
import json, struct, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
if (ROOT / "client").is_dir(): ROOT /= "client"
sys.path.insert(0, str(ROOT)); sys.dont_write_bytecode = True
game_file, made = Path(sys.argv[1]), Path(sys.argv[2]); del sys.argv[1:]
import check_modules_26_71 as check
check.GAME = game_file
import deep_checks_26_71 as deep
class Game(deep.Game):
    def __init__(self):
        super().__init__(); d = self.d                       # a scrambled game has a second part of some sections
        pe = struct.unpack_from("<I", d, 0x3C)[0]; count, opt = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
        for i in range(count):
            off = pe + 24 + opt + 40 * i; s = struct.unpack_from("<IIII", d, off + 8)
            if s not in self.secs.values(): self.secs[f"part {i}"] = s
        self.size = max(self.size, max(v + max(a, r) for a, v, r, _ in self.secs.values()))
dll, game = check.Dll(made), Game()
values = []
for r in json.loads(check.MANIFEST.read_text(encoding="utf-8"))["signature_resolvers"]:
    at = dll.off(int(r["body_start_va"], 16)); found = dll.d[at:at + 2] == b"\x31\xc9"
    values.append((int(r["hash_key"], 16), game.base + struct.unpack_from("<I", dll.d, at + 10)[0] if found else 0))
print(sum(1 for v in values if v[1]), "addresses in the client")
hooks, bad, stopped = deep.check_hooks(dll, game, values)
print(len(hooks), "hooks,", len(bad), "wrong targets,", "setup finished" if not stopped else stopped)
for b in bad[:12]: print("  ", b)
findings, stats = deep.check_game_use(dll, game, values)
print(stats, len(findings), "wrong uses")
for f in findings[:12]: print("  ", hex(f[0]), f[1])
sys.exit(1 if bad or findings or stopped else 0)
