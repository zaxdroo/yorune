"""Packs launcher + client into docs/download/ and writes the size and checksum the page shows."""
import hashlib, json, re, zipfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]; SITE = ROOT / "docs"
LAUNCHER = ROOT / "launcher"
VERSION = (LAUNCHER / "version.txt").read_text().strip()          # raise it for every release
README = """YORUNE for Minecraft Bedrock 26.71 (Windows)

1. Unzip this folder anywhere. Keep both files together.
2. Open YoruneLauncher.exe.
3. Press Launch. It opens Minecraft and loads Yorune.
   After a Minecraft update the button says "Update for ...": press it, and the
   launcher makes a client for the new version by itself. That works for many
   updates, not all, and nobody has tested such a build.
4. In a world, press Insert to open the menu.

Some modules will get you banned on public servers. Use them in your own
worlds, or where the server allows them.

CREDITS
Yorune is a modified build of a client by Intop, marioCST, NRGJobro, White and
HackerHansen, which is based on Horion (https://github.com/horionclient/Horion).
Licensed under Creative Commons Attribution-NonCommercial 4.0:
https://creativecommons.org/licenses/by-nc/4.0/
Changes: ported to Minecraft 26.71, new menu, new launcher, extra modules.
You may share it with this credit. You may not sell it. No warranty.

Not affiliated with Mojang or Microsoft.
"""
files = {"YoruneLauncher.exe": LAUNCHER / "target/release/yorune-launcher.exe",
         "Yorune_26_71.dll": ROOT / "client/Yorune_26_71.dll"}
out = SITE / "download" / f"Yorune-{VERSION}.zip"; out.parent.mkdir(exist_ok=True)
if f"yorune-launcher-version:{VERSION}\n".encode() not in files["YoruneLauncher.exe"].read_bytes(): raise SystemExit(f"The launcher was not built as {VERSION}. Build target/portable again first.")
if not files["Yorune_26_71.dll"].read_bytes().endswith(b"YORUPORT"): raise SystemExit("The client has no clue file. Run yorune-porter/build.sh first.")
for old in out.parent.glob("Yorune-*.zip"):
    if old != out: old.unlink()
want = {f"Yorune/{n}": p.read_bytes() for n, p in files.items()} | {"Yorune/README.txt": README.replace("\n", "\r\n").encode()}
have = {}
if out.exists():
    with zipfile.ZipFile(out) as z: have = {n: z.read(n) for n in z.namelist()}
if have != want:                       # same files: keep the zip, so its checksum stays the same
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for n, data in want.items(): z.writestr(n, data)
b = out.read_bytes()
info = dict(file=f"download/{out.name}", version=VERSION, mb=f"{len(b) / 1e6:.1f} MB", sha256=hashlib.sha256(b).hexdigest())
html = SITE / "index.html"
if html.exists():
    s = html.read_text(encoding="utf-8")
    s = re.sub(r'(data-size>)[^<]*', rf'\g<1>{info["mb"]}', s); s = re.sub(r'(data-sha>)[^<]*', rf'\g<1>{info["sha256"]}', s)
    s = re.sub(r'download/Yorune-[\d.]+\.zip', info["file"], s); s = re.sub(r'(data-version>)[^<]*', rf'\g<1>{VERSION}', s)
    html.write_text(s, encoding="utf-8")
print(json.dumps(info))
