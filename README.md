<p align="center"><a href="https://zaxdroo.github.io/yorune/"><img src="docs/assets/social.png" width="820" alt="Yorune, a sleepy cat girl lying under the Yorune logo"></a></p>

Yorune is a free client for Minecraft Bedrock 26.71 on Windows, with its own launcher and in-game menu.

**[Website and download](https://zaxdroo.github.io/yorune/)**

## Use it

1. Download the zip from the website and unzip it. Keep the two files together.
2. Open `YoruneLauncher.exe` and press **Launch**.
3. In a world, press **Insert** to open the menu. You can also change your modules on the launcher's Modules page, even while you play.
4. The menu's Seed tab lists the structures near you. Pick one and press **Take me there**.
5. The Build tab puts up ready builds or your own files (`.mcstructure`, `.schem`, `.litematic`, `.nbt`). Place the preview, then press **Build it**.
6. Press **G** for the emote wheel. The button left of it opens the Locker: wings, hats, pets, ways to move, and your own skins. The launcher has a Locker page too.
7. The Tab UI at the top left works with the arrow keys: up and down to choose, right to open or switch, hold right for a module's settings, left to go back.

Many modules are cheats and can get you banned on public servers. Use them in your own worlds, or where the server allows them.

## What's in here

| Folder | What it is |
| --- | --- |
| `client/` | Python and C that turn the original client into Yorune: the port to 26.71, the menu, the added modules, and the tests |
| `launcher/` | The launcher, in Rust |
| `porter/` | Moves the client to another version of Minecraft: finds the new addresses and offsets, and fills them in |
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
bash build_hbext.sh && bash build_fix.sh && bash build_extras.sh && bash build_bots.sh && bash build_own.sh && bash build_menu.sh
python patch_yorune_26_71.py

# what lets the launcher update the client (needs Minecraft 26.71 installed)
cd ../porter
bash build.sh

# the launcher
cd ../launcher
cargo build --release

# the decompiler
cd ../decompiler
bash build.sh
```

## How the updater works

Every Minecraft update moves the code and data the client uses. `client/Yorune_26_71.dll` carries a list of the 312 values it needs, with fingerprints of the game functions around them. The launcher looks for those functions in the installed game and reads the new numbers out of them. Several clues have to agree. What it can't find is switched off, and if something the whole client needs is missing, it makes nothing.

On scrambled copies of 26.71 it gave no wrong values. Between two real versions of Mojang's server program (1.26.71 and the 1.27 preview), 3 of 6,000 answers were wrong with the most helpful clue, text, switched off. It hasn't been tried in a real newer game yet. `bash porter/test.sh` repeats that test.

## Test it

These run without starting the game:

```bash
cd client
python test_extras_26_71.py      # AutoTool, Criticals, TargetHUD and the other added modules
python test_bots_26_71.py        # XrayBot, BaseFinder and the trips to structures, played in small made-up worlds
python test_seed_26_71.py        # the Seed tab: where structures are, the list, every click
python test_build_26_71.py       # the Build tab's bot: ready builds, redstone, chests, Creative, trees in the way
python test_buildpage_26_71.py   # the Build tab itself, every click
python test_buildlook_26_71.py   # the preview and its block textures
python test_trip_26_71.py        # what a trip to a structure takes, and the shelter at its end
python test_locker_26_71.py      # the Locker: emotes, things to wear, skins, and what other players get
python test_sidebar_26_71.py     # the menu's list of tabs
python test_crystal_26_71.py     # AutoCrystal and CrystalAura
python test_lag_26_71.py         # LagSwitch and Blink
python test_own_26_71.py         # the modules you write yourself
python test_items_26_71.py       # the item menu
python test_tab_26_71.py         # the Tab UI: arrow keys, settings, every look and language
python test_camera_26_71.py      # CameraNoClip, also with the game's own camera code (needs Minecraft installed)
python test_menu_keys_26_71.py   # XrayBot's keys in a menu, in the game's own movement step (needs Minecraft installed)
python test_aim_26_71.py         # AimAssist, with a camera like the game's
python test_fly_26_71.py         # Fly on the server's side (needs Minecraft installed)
python test_serverhit_26_71.py   # Hitbox on the server's side
python test_attributes_26_71.py  # reading health and hunger
python test_moved_26_71.py       # the client loaded at another address
python test_edits_26_71.py       # changing modules from the launcher
python test_fix_26_71.py         # hitboxes and walls
python test_swordbot_26_71.py
python test_lang_26_71.py        # menu translations
python test_modules_26_71.py     # looks for crashes (needs Minecraft installed)
python deep_checks_26_71.py      # looks for outdated addresses (needs Minecraft installed)
```

## Licence

[CC BY-NC 4.0](LICENSE): share it and change it with credit, but don't sell it. `decompiler/engine` is Ghidra's and uses Apache 2.0; `decompiler/zlib` uses the zlib licence. Credits are in [CREDITS.md](CREDITS.md).

The launcher's news come from the public feed of Mojang's own launcher when it runs. None of it is stored here.

The number of people playing comes from [Abacus](https://abacus.jsn.cam), a free public counter. While you play, the launcher tells it "one more" every five minutes, without a name or an account. The switch is under Settings, News and updates; the code is `launcher/src/live.rs`.

Not affiliated with Mojang or Microsoft.
