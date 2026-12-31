A Seed tab that finds structures and walks you there, a much better XrayBot, and Fly that works again.

## New

- **Seed tab** in the menu. It finds the world's seed by itself and lists the nearest structures with icons, distance and coordinates: villages, monuments, strongholds, ancient cities, trial chambers, fortresses and more, 22 kinds in all.
- **Take me there** walks you to the structure you picked. It goes around caves, climbs ladders and opens doors, and with "Take loot" on it empties the chests when it arrives.
- **AimAssist** helps you aim with a sword. It is softer than Aimbot and lets go when you pull the mouse away.
- **Hitbox** and **Fly** have a "ServerSide" switch that makes them count in worlds running on your own computer. It does nothing on other people's servers.

## XrayBot

- It fights back, eats, and covers itself when it's losing. It also knows piglins, brutes and hoglins now.
- Set how many stacks of each ore you want, where it should end up, and a chest it fills.
- It gets out of lava, and builds over water or closes it off.
- It no longer leaves ancient debris half mined or forgets drops when you have a fast pickaxe.
- It doesn't walk in circles on grass, flowers and slabs any more, and decides on the next ore much faster.

## Fixed

- Fly did nothing on 26.71.
- Aimbot, BowAimbot, AntiAFK and SwordBot can turn the camera again.
- LowHealth, AutoTotem, SwordBot and TargetHUD read health and hunger correctly.
- The launcher notices Minecraft Preview and makes a client for it. A few modules are off there, and it's still experimental.

## Good to know

- Climbing ladders, opening doors and emptying chests passed my scripted tests, but haven't been tried in the real game yet. If the bot gets stuck, send me `%LOCALAPPDATA%\Yorune\Logs\xraybot.txt`.
- Structures with a "?" may not be there. Heights are estimates.
- Some servers send a wrong seed or none, so the list can be wrong or empty there.

## Install

If your launcher has an Updates tab, get it there. Otherwise:

1. Download the `Yorune` zip below and unzip it. Keep the two files together.
2. Open `YoruneLauncher.exe` and press **Launch**.
3. In a world, press **Insert** to open the menu.

Many modules are cheats and can get you banned on public servers. The launcher isn't signed, so Windows may warn you the first time. The client is made for Minecraft 26.71.

Credits and licence (CC BY-NC 4.0) are in [CREDITS.md](https://github.com/zaxdroo/yorune/blob/main/CREDITS.md). Not affiliated with Mojang or Microsoft.
