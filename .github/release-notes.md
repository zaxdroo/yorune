Your own character in the launcher, a Build tab that puts up whole builds for you, and two new modules.

## Launcher

- **Your character** stands on the Play page in 3D, with your name above it. Drag to turn it, click to say hello. The client reads your skin and name while you play, so there is nothing to type in.
- **Skins page.** Import skin pictures with a button or by dropping them onto the launcher. **Use in Minecraft** hands one to the game as a skin pack, and you pick it there in the Dressing Room.
- **Play time.** See how long you played on any day, week by week or in a calendar. Days from before this version are filled in from the launcher's own log.
- **Live players.** The top of the window shows how many people are playing with Yorune right now.
- Pages are better balanced, and the cat girl no longer hides behind the cards.

## Build tab

- Pick one of seven ready builds (farms, a stone generator, a house, a nether portal and more) or import your own: `.mcstructure`, `.schem`, `.litematic` or `.nbt`.
- The preview shows it in the world with the real block textures: green for what you have, red for what is missing.
- **The bot builds it.** It climbs, plants, sets redstone, hangs banners, clears trees that are in the way, and takes its own pillars down at the end.
- **Use chests** counts materials that lie in chests, and the bot fetches them.
- In Creative in your own worlds the blocks come by themselves. **Get it all** puts everything for a build in your bag, or in chests beside it if it doesn't fit.
- It remembers where a build stands, also after a restart.

## New modules

- **AutoCrystal** places and pops end crystals where you aim while you hold right click.
- **LagSwitch** holds back what you send for a moment and then lets it all go at once.

## Fixed

- Items from the Items tab, "Get them" and `.dupe` jumped back when you moved them. They now work like normal items.
- Enchanting the item in your hand now counts for everybody in your world, not only on your screen.
- After switching worlds, Fly, Hitbox's server side and item changes could mistake a friend for you.
- **Blink** and **CrystalAura** are repaired for 26.71.
- The bot that walks to a structure walls itself in when it arrives, and counts what the trip really needs.

## Good to know

- The Build tab's bot was mostly tested in made-up worlds and only for a short while in the real game. If it gets stuck, send me `%LOCALAPPDATA%\Yorune\Logs\xraybot.txt`.
- "Use in Minecraft", LagSwitch, AutoCrystal and the repaired Blink and CrystalAura haven't been tried in the real game yet.
- Looks from the Character Creator with extra parts can't be shown in the launcher. You can import a skin picture instead.
- Spawning items, "Get it all" and blocks that come by themselves work only in worlds you host.
- The live counter uses a free public service (Abacus). While you play, the launcher tells it "one more", without a name or an account. Like any website it sees your internet address. Turn it off under Settings, News and updates.

## Install

If your launcher has an Updates tab, get it there. Otherwise:

1. Download the `Yorune` zip below and unzip it. Keep the two files together.
2. Open `YoruneLauncher.exe` and press **Launch**.
3. In a world, press **Insert** to open the menu.

Many modules are cheats and can get you banned on public servers. The launcher isn't signed, so Windows may warn you the first time. The client is made for Minecraft 26.71.

Credits and licence (CC BY-NC 4.0) are in [CREDITS.md](https://github.com/zaxdroo/yorune/blob/main/CREDITS.md). Not affiliated with Mojang or Microsoft.
