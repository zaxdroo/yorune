<p align="center"><a href="https://zaxslikesu456-ship-it.github.io/yorune/"><img src="docs/assets/social.png" width="820" alt="Yorune, a sleepy cat girl lying under the Yorune logo"></a></p>

Yorune is a free client for Minecraft Bedrock 26.71 on Windows, with its own launcher and in-game menu.

**[Website and download](https://zaxslikesu456-ship-it.github.io/yorune/)**

## Use it

1. Download the zip from the website and unzip it. Keep the two files together.
2. Open `YoruneLauncher.exe` and press **Launch**.
3. In a world, press **Insert** to open the menu.

Many modules are cheats and can get you banned on public servers. Use them in your own worlds, or where the server allows them.

## What's in here

| Folder | What it is |
| --- | --- |
| `client/` | Python and C that turn the original client into Yorune: the port to 26.71, the menu, the added modules, and the tests |
| `launcher/` | The launcher, in Rust |
| `decompiler/` | A command-line tool that finds functions in the game's exe and writes them out as C. Built on Ghidra's decompiler |
| `docs/` | The website |
| `website_src/` | The mascot drawings and the scripts that make the website's pictures and download |

Yorune is not written from scratch. `client/patch_yorune_26_71.py` takes `client/original_client.dll`, changes it, and writes `Yorune_26_71.dll`. The parts that are new have their source here. The original client's own source isn't in this repository.

## Build it

You need Windows, Python 3.13, MinGW-w64 (`gcc`, `ld` and `objcopy` on PATH), Git Bash, and Rust for the launcher.

```bash
pip install capstone unicorn pefile

# the client
cd client
bash build_hbext.sh && bash build_fix.sh && bash build_extras.sh && bash build_menu.sh
python patch_yorune_26_71.py

# the launcher
cd ../launcher
cargo build --release

# the decompiler
cd ../decompiler
bash build.sh
```

## Test it

These run without starting the game:

```bash
cd client
python test_extras_26_71.py      # AutoTool, Criticals, TargetHUD and the other added modules
python test_fix_26_71.py         # hitboxes and walls
python test_swordbot_26_71.py
python test_lang_26_71.py        # menu translations
python test_modules_26_71.py     # looks for crashes (needs Minecraft installed)
python deep_checks_26_71.py      # looks for outdated addresses (needs Minecraft installed)
```

## Licence

[CC BY-NC 4.0](LICENSE): share it and change it with credit, but don't sell it. `decompiler/engine` is Ghidra's and uses Apache 2.0; `decompiler/zlib` uses the zlib licence. Credits are in [CREDITS.md](CREDITS.md).

Not affiliated with Mojang or Microsoft.
