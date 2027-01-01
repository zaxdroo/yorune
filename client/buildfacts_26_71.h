/* What the Build page of the menu (buildmenu_26_71.h) and the part that builds (build_26_71.h) tell each other. */
#ifndef BUILDFACTS_H
#define BUILDFACTS_H
#include <stdint.h>
#define BF_BUILDS 72
#define BF_ITEMS  96
typedef struct { char name[34]; int need, have, all, stored; } BuildItem;     /* need: still to be put down; all: in the whole build; stored: so many of `have` lie in chests */
typedef struct {
    int builds, ready, loaded, w, h, d, total, done, blocked, placed, placing, going, turn, x, y, z, items, layers, keep, in_world, chests, picking, makes, stocking, enchant;      /* stocking: the bot gets all of it into your bag or into chests; chests: picked ones; picking: you are at it; makes: Creative in a world of your own, everything comes by itself; ready: so many come with the client; keep: leaves what is in the way */
    char build[BF_BUILDS][40], note[80], status[64], unused[48]; int unused_why;      /* a file in the folder that is no use: 1 packed, 2 too old a format, 3 a whole world, 4 something else */
    BuildItem item[BF_ITEMS];
} BuildFacts;
/* what to do: bots_build(this, more) */
enum { BD_NEWS, BD_LOAD, BD_PLACE, BD_START, BD_STOP, BD_TURN, BD_MOVE, BD_REMOVE, BD_FILES, BD_FOLDER, BD_LAYERS, BD_KEEP, BD_CHESTS, BD_FORGET, BD_STOCK, BD_ENCHANT };
/* BD_ENCHANT: what goes on the thing you hold. The answer is in BuildFacts.enchant. */
typedef struct { int n; uint32_t row[48][2]; } Enchants;                      /* which, how high */
enum { EN_NO_WAY, EN_DONE, EN_EMPTY, EN_BUSY };
#endif
