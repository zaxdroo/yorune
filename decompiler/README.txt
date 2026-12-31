yorune-decompile - finds the functions in Minecraft.Windows.exe and writes them out as C
=====================================================================================

No Ghidra, Java or project files needed, and nothing is analysed in advance: it is one program.
(Inside it is Ghidra's decompiler engine, which is C++, compiled straight in. See engine/.)

QUICK START
  Double-click run.bat, or in this folder:
      .\yorune-decompile.exe                    write every list and decompile about 530 useful functions (4 minutes)
      .\yorune-decompile.exe packet Text        everything about one network packet, and what runs when it arrives
      .\yorune-decompile.exe uses LocalPlayer::swing    everything that calls or mentions a function
      .\yorune-decompile.exe field Player 0x5F8         the class's functions that read or write that field
      .\yorune-decompile.exe search "Actor"     decompile the functions that use a text containing this
      .\yorune-decompile.exe at 0x141bdcdc0     decompile one address (or a name from functions.txt)
      .\yorune-decompile.exe live               show the local player and nearby players in the running game (read-only)
      .\yorune-decompile.exe class LocalPlayer  decompile every virtual function of a class
      .\yorune-decompile.exe list               only the lists below, without decompiling
      .\yorune-decompile.exe all                decompile every function in the game (long, many GB-sized job)
      .\yorune-decompile.exe --help

  Another version, such as Minecraft Preview (in PowerShell, on one line; give it its own output folder):
      .\yorune-decompile.exe --game "C:\XboxGames\Minecraft Preview for Windows\Content\Minecraft.Windows.exe" --out output_preview

WHAT COMES OUT (output\)
  important.txt          the local player and friends: classes, key functions, field offsets
  sdk.hpp                the same as C++ constants, with helpers: localPlayer(), stateVector(), aabb(),
                         forEachActor(), isPlayer() and attack()
  classes\               one list per class (LocalPlayer, Player, Mob, Actor, Level, GameMode, BlockSource, MinecraftGame,
                         Inventory, the two packet handlers and more): every virtual function, and what the one-line ones read or write
  packets.txt            242 of the 243 network packets by name: what makes, writes and reads each one, and the functions that
                         run when it arrives on the client and on the server
  buttons.txt            what the game runs for each button (attack, inventory, chat ...)
  components.txt         the registry components the game uses, with their keys
  functions.txt          every function: address, size, name, how it was found
  signatures_found.txt   which lines of signatures.txt still match this version of the game
  named\                 the C code, one file per function, sorted into:
                           packets_on_client\  packets_on_server\  buttons\  game_mode\  important\  functions\
  picked\ packet\ uses\ class\ search\ all\   results of the other commands

HOW IT FINDS FUNCTIONS
  * the unwind table Windows requires (exact starts and sizes)
  * addresses stored in tables, and direct calls, for the small functions that table leaves out
  * signatures.txt: byte patterns for functions worth finding again after an update
  * fingerprints: yorune-names.exe (the client's updater) recognises some 290 functions, tables and offsets by what their
    code does, not by its exact bytes. That still works when a game update changed the code. It reads the client
    (Yorune_26_71.dll) next to this folder and writes known.txt, once for each version of the game. Without it
    everything still runs, on the byte patterns alone.
  * names from import tables, compiler helpers, and texts like "Class::method" used by one function

THE IMPORTANT THINGS
  important.txt (in this folder) holds the rules. Offsets are read out of the code on every run, so most
  updates need no change. When a line stops matching, the fingerprint fills in; what neither finds is listed
  under MISSING. Where the two disagree the fingerprint's answer is used, and NOTES says so. The "slot" lines
  read a field through a function's position in a table: those can point elsewhere after an update, so NOTES
  lists the ones nothing else confirms. `live` is the quick check that the player ones still hold.

ATTACKING AND OTHER PLAYERS
  Attack is function 15 of the game mode's table; 14 is interact (older source has attack at 14).
  attack() swings and then attacks, the way the client's Killaura does; call it from a game hook.
  forEachActor() walks the game's component registry; a player is an actor of type 319.

READING THE C
  (**(code **)(*param_1 + 0x368 /* LocalPlayer::swing */))(...)   a virtual call: slot 0x368 / 8 of the object's class
  param_1[0x40] /* level */                                      a known field (0x40 * 8 = +0x200)
  0x85b93800 /* ActorOwnerComponent */                           a registry component's key
  Notes are added only where the object's class is certain: `this` in a class's own functions, and the client in buttons.

LEFT OUT OF A NORMAL RUN
  Bundled libraries (voice chat, web, login services) and the editor, listed in libraries.txt, and functions so large
  that each takes minutes. `at <name>` still does any of them. components.txt next to the program holds the component
  names to look for; add a line to look for another.

AFTER A GAME UPDATE
  Just run it. The first line that starts "names by fingerprint" should say 0 or few not recognised. Then read NOTES and
  MISSING at the end of important.txt, and signatures_found.txt. For a line that is still MISSING, find the function again
  (search for a text it uses), then  .\yorune-decompile.exe makesig <address>  prints the new line.

HOW FAR TO TRUST THE C
  Calls, branches, offsets, strings and constants come from the machine code and are dependable.
  The game has no type information left in it, so there are no class or field names: a field reads
  as *(float *)(param_1 + 0x250), and parameter counts and types are the engine's best reading.
  A comment starting "WARNING:" in a file marks where it was unsure.

BUILDING
  build.bat (or: bash build.sh). Needs MinGW-w64 g++ on PATH. First build takes about a minute.
  With Rust installed it also builds yorune-names.exe from the updater's source next to this folder.

LICENCE
  engine\ is Ghidra's decompiler (Apache 2.0, see the LICENSE and NOTICE files there); zlib\ is zlib.
