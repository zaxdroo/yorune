/*
 * The Build tab of the in-game menu: pick a build, see what it takes, put it somewhere, let the bot build it. Part of the Seed tab's
 * object (seedmenu_26_71.h): it calls the menu only through SeedUi, and the game only through bots_build (build_26_71.h).
 */
#define ROW_B 17.0f
#define ROW_I 19.0f
static struct { float left, left_to, right, right_to; int help; } g_page;
static void ask(int what, int v) { bots_build(what, &v); }
static void move_by(int x, int y, int z) { int by[3] = {x, y, z}; bots_build(BD_MOVE, by); }

/* What there is: the ones that come with it, and your files. */
static void builds_list(SeedUi *u, float x, float y, float w, float h, float tsz, float alpha, const BuildFacts *f) {
    float all = (float)f->builds * ROW_B, most = all > h ? all - h : 0.0f;
    slide(u, &g_page.left, &g_page.left_to, most, over(u, x, y, w, h));
    for (int i = 0; i < f->builds; i++) {
        float ry = y + (float)i * ROW_B - g_page.left, rw = w - 7.0f;
        if (!in_view(ry, ROW_B - 1.5f, y, y + h)) continue;
        int o = over(u, x, ry, rw, ROW_B - 1.5f), on = f->loaded == i;
        u->box(x, ry, rw, ROW_B - 1.5f, on ? 2 : o, alpha);
        SeedColor c = faded(on || o ? u->text : u->dim, alpha), m = faded(on ? u->text : u->muted, alpha);
        float room = rw - 8.0f, ty = ry + (ROW_B - 1.5f - u->high(tsz * 0.88f)) * 0.5f;
        if (i >= f->ready) {
            const char *tag = u->tr("File");
            float tw = u->wide(tag, tsz * 0.70f);
            u->say(x + rw - tw - 4.0f, ry + (ROW_B - 1.5f - u->high(tsz * 0.70f)) * 0.5f, tw + 3.0f, tag, &m, tsz * 0.70f);
            room -= tw + 5.0f;
        }
        u->say(x + 5.0f, ty, room, i < f->ready ? u->tr(f->build[i]) : f->build[i], &c, tsz * 0.88f);
        if (clicked(u, o)) { g_page.right_to = 0.0f; g_page.help = 0; ask(BD_LOAD, i); }
    }
    u->bar(x + w - 4.5f, y, h, g_page.left, most, all, alpha);
}

static int needed_of(const BuildFacts *f, int i) { return f->placed && !f->placing ? f->item[i].need : f->item[i].all; }
/* What it is made of, and how much of that you carry. What is missing comes first. */
static void items_list(SeedUi *u, float x, float y, float w, float h, float tsz, float alpha, const BuildFacts *f) {
    float all = (float)f->items * ROW_I, most = all > h ? all - h : 0.0f;
    int n = 0;
    static uint8_t order[BF_ITEMS];
    for (int have = 0; have < 2; have++) for (int i = 0; i < f->items; i++) if ((f->item[i].have >= needed_of(f, i)) == have) { order[n++] = (uint8_t)i; }
    slide(u, &g_page.right, &g_page.right_to, most, over(u, x, y, w, h));
    for (int turn = 0; turn < 2; turn++) for (int row = 0; row < f->items; row++) {
        const BuildItem *it = &f->item[order[row]];
        int need = needed_of(f, order[row]), short_of = it->have < need;
        float ry = y + (float)row * ROW_I - g_page.right, rw = w - 7.0f;
        if (!in_view(ry, ROW_I - 1.5f, y, y + h)) continue;
        if (turn) { if (u->item) u->item(it->name[0] == '*' ? "stone_hoe" : it->name, x + 4.0f, ry + 0.8f, alpha); continue; }      /* the icons over everything else */
        char t[40], name[64];
        int at = put_i(t, 0, sizeof t, it->have == 9999 ? need : it->have > 999 ? 999 : it->have);      /* in Creative one is enough */
        at = put_s(t, at, sizeof t, "/");
        put_i(t, at, sizeof t, need);
        SeedColor c = faded(u->text, alpha), mark = short_of ? (SeedColor){0.86f, 0.22f, 0.22f, alpha} : (SeedColor){0.16f, 0.62f, 0.32f, alpha};
        u->box(x, ry, rw, ROW_I - 1.5f, over(u, x, ry, rw, ROW_I - 1.5f), alpha);
        u->rect(x + 1.0f, ry + 2.5f, x + 2.6f, ry + ROW_I - 4.0f, &mark);
        if (it->stored && over(u, x, ry, rw, ROW_I - 1.5f)) {      /* how much of it lies in the chests */
            static char say[64];
            int k = put_i(say, 0, sizeof say, it->stored);
            k = put_s(say, k, sizeof say, " ");
            put_s(say, k, sizeof say, u->tr("of them in your chests"));
            u->tip(say);
        }
        float tw = u->wide(t, tsz * 0.84f);
        u->say(x + rw - tw - 4.0f, ry + (ROW_I - 1.5f - u->high(tsz * 0.84f)) * 0.5f, tw + 3.0f, t, &mark, tsz * 0.84f);
        if (!u->label || !u->label(it->name[0] == '*' ? "stone_hoe" : it->name, name, sizeof name)) {      /* "oak_planks" -> "Oak planks" */
            int k = put_s(name, 0, sizeof name, it->name[0] == '*' ? "Hoe" : it->name);
            for (int j = 0; j < k; j++) if (name[j] == '_') name[j] = ' ';
            if (name[0] >= 'a' && name[0] <= 'z') name[0] = (char)(name[0] - 32);
        }
        u->say(x + 23.0f, ry + (ROW_I - 1.5f - u->high(tsz * 0.86f)) * 0.5f, rw - tw - 31.0f, name, &c, tsz * 0.86f);
    }
    u->bar(x + w - 4.5f, y, h, g_page.right, most, all, alpha);
}

/* Text over several lines: breaks at blanks, and between letters where a language has none. Says how high it was. */
static float lines(SeedUi *u, float x, float y, float w, float y1, const char *s, const SeedColor *c, float size) {
    char line[120];
    float step = u->high(size) + 1.0f, from = y;
    while (*s) {
        int n = 0, fits = 0;
        while (s[n] && n < 110) {
            int k = n;
            do k++; while ((s[k] & 0xC0) == 0x80);                            /* a whole letter */
            for (int i = n; i < k; i++) line[i] = s[i];
            line[k] = 0;
            if (u->wide(line, size) > w && fits) break;
            if (!s[k] || s[k] == ' ' || (s[n] & 0x80 && (uint8_t)s[n] >= 0xE3)) fits = k;
            n = k;
            if (!s[k]) fits = k;
        }
        if (!fits) fits = n;
        for (int i = 0; i < fits; i++) line[i] = s[i];
        line[fits] = 0;
        if (y + step > y1) return y - from;
        u->say(x, y, w + 4.0f, line, c, size);
        y += step;
        s += fits;
        while (*s == ' ') s++;
    }
    return y - from;
}
/* How to get a build of your own in here. */
static void help_page(SeedUi *u, float x, float y, float w, float h, float tsz, float alpha, const BuildFacts *f) {
    static const char say[7][72] = {"1. Open folder: your build files go in there", "2. Put a file in: .litematic, .schem, .nbt or .mcstructure", "3. Press Refresh: it shows up on the left",
        "Where from? Search the web for: iron farm litematic, house schem ...", "Or your own: structure block, Save, then Export", ".schematic, .zip and whole worlds do not work", "More in the READ ME in that folder"};
    SeedColor t = faded(u->text, alpha), m = faded(u->muted, alpha), red = {0.86f, 0.22f, 0.22f, alpha};
    float at = y, end = y + h, small = tsz * 0.76f;
    if (f->note[0] && f->loaded < 0) at += lines(u, x, at, w, end, u->tr(f->note), &red, tsz * 0.82f) + 3.0f;
    at += lines(u, x, at, w, end, u->tr("Your own builds"), &t, tsz * 0.94f) + 3.0f;
    if (f->unused_why) {                                                      /* something lies in there that is no build */
        static const char why[4][48] = {"packed: unpack it first", "an old format: save it as .schem", "a whole world, not a build", "not a build file"};
        char s[140];
        int n = put_s(s, 0, sizeof s, f->unused);
        n = put_s(s, n, sizeof s, ": ");
        put_s(s, n, sizeof s, u->tr(why[(f->unused_why - 1) & 3]));
        at += lines(u, x, at, w, end, s, &red, small) + 3.0f;
    }
    for (int i = 0; i < 7; i++) at += lines(u, x, at, w, end, u->tr(say[i]), i < 3 ? &t : &m, i < 3 ? tsz * 0.82f : small) + (i == 2 ? 4.0f : 1.5f);
}

void build_page(SeedUi *u, float x, float y, float w, float h, float tsz, float alpha) {
    const BuildFacts *f = (const BuildFacts *)bots_build(BD_NEWS, 0);
    float pad = 6.0f, top = y + 5.0f, low = y + h - 37.0f, lw = w * 0.40f, bs = tsz * 0.82f;
    if (!f) { middle_text(u, x, y + h * 0.42f, w, "Join a world first", tsz, alpha); return; }
    if (lw < 96.0f) lw = 96.0f;
    if (lw > 170.0f) lw = 170.0f;
    builds_list(u, x + pad, top, lw, low - top - 17.0f, tsz, alpha, f);
    float half = (lw - 27.0f) * 0.5f;
    if (over(u, x + pad + half * 2.0f + 6.0f, low - 14.0f, 14.0f, 13.0f)) u->tip("How to add your own builds");
    if (u->button(x + pad + half * 2.0f + 6.0f, low - 14.0f, 14.0f, 13.0f, "?", g_page.help, bs, y, y + h, alpha)) g_page.help ^= 1;
    if (over(u, x + pad, low - 14.0f, half, 13.0f)) u->tip("Put .mcstructure, .schem, .litematic or .nbt files in there");
    if (u->button(x + pad, low - 14.0f, half, 13.0f, "Open folder", 0, bs, y, y + h, alpha)) { ask(BD_FOLDER, 0); u->toast("Put build files in this folder, then press Refresh"); }
    if (u->button(x + pad + half + 3.0f, low - 14.0f, half, 13.0f, "Refresh", 0, bs, y, y + h, alpha)) { ask(BD_FILES, 0); u->toast("Looked again"); }

    float rx = x + pad + lw + 3.0f, rw = w - lw - pad * 2.0f - 3.0f;
    SeedColor c = faded(u->line, alpha), m = faded(u->muted, alpha), t0 = faded(u->text, alpha);
    u->rect(x + pad, low + 2.0f, x + w - pad, low + 3.0f, &c);
    if (f->loaded < 0) {
        help_page(u, rx + 2.0f, top + 1.0f, rw - 6.0f, low - top - 3.0f, tsz, alpha, f);
        middle_text(u, x, low + 13.0f, w, "Pick a build on the left", tsz, alpha);
        return;
    }
    if (g_page.help) {
        help_page(u, rx + 2.0f, top + 1.0f, rw - 6.0f, low - top - 3.0f, tsz, alpha, f);
        middle_text(u, x, low + 13.0f, w, "Press ? again for the block list", tsz * 0.90f, alpha);
        return;
    }
    char t[80];
    int at = put_i(t, 0, sizeof t, f->w);
    at = put_s(t, at, sizeof t, " x "); at = put_i(t, at, sizeof t, f->h); at = put_s(t, at, sizeof t, " x "); at = put_i(t, at, sizeof t, f->d);
    at = put_s(t, at, sizeof t, ",  ");
    if (f->placed && !f->placing) { at = put_i(t, at, sizeof t, f->done); at = put_s(t, at, sizeof t, " / "); }
    at = put_i(t, at, sizeof t, f->total);
    at = put_s(t, at, sizeof t, " ");
    put_s(t, at, sizeof t, u->tr("blocks"));
    u->say(rx + 2.0f, top - 1.5f, rw - 62.0f, t, &m, tsz * 0.76f);
    int missing = 0;
    for (int i = 0; i < f->items; i++) missing += f->item[i].have < needed_of(f, i);
    SeedColor bad = {0.86f, 0.22f, 0.22f, alpha}, fine = {0.16f, 0.62f, 0.32f, alpha};
    if (f->in_world) u->say(rx + 2.0f, top + 6.5f, rw - 62.0f, u->tr(missing ? "Red is still missing" : "You have all of it"), missing ? &bad : &fine, tsz * 0.76f);
    items_list(u, rx, top + 16.0f, rw, low - top - (f->in_world ? 33.0f : 18.0f), tsz, alpha, f);
    if (f->in_world) {                                                        /* where the rest lies */
        float cy = low - 14.0f, bw = 62.0f, tx = rx + 2.0f, ty = cy + (13.0f - u->high(tsz * 0.76f)) * 0.5f;
        char s[48];
        int n = put_i(s, 0, sizeof s, f->chests);
        n = put_s(s, n, sizeof s, " ");
        put_s(s, n, sizeof s, u->tr(f->chests == 1 ? "chest" : "chests"));
        float end = rx + rw - 7.0f;
        if (f->makes) {
            if (!f->going && over(u, end - bw, cy, bw, 13.0f)) u->tip("Puts everything for this build in your bag. What does not fit goes into chests the bot puts beside the build");
            if (!f->going && u->button(end - bw, cy, bw, 13.0f, "Get it all", 1, bs * 0.94f, y, y + h, alpha)) {
                if (!f->placed || f->placing) u->toast("Place the build first");
                else { ask(BD_STOCK, 0); u->toast("Close the menu to watch"); }
            }
            if (f->chests && u->button(end - bw - 39.0f, cy, 36.0f, 13.0f, "Forget", 0, bs * 0.94f, y, y + h, alpha)) ask(BD_FORGET, 0);
            u->say(tx, ty, rw - bw - (f->chests ? 50.0f : 12.0f), f->chests ? s : u->tr("Creative: blocks come by themselves"), f->chests ? &m : &fine, tsz * 0.76f);
        }
        else {
            if (over(u, end - bw, cy, bw, 13.0f)) u->tip("Open the chests your materials lie in, one after the other. The bot counts them and takes what it needs");
            if (u->button(end - bw, cy, bw, 13.0f, f->picking ? "Done" : "Use chests", f->picking, bs * 0.94f, y, y + h, alpha)) { ask(BD_CHESTS, 0); if (f->picking) u->toast("Close the menu, then open each chest once"); }
            if (f->chests && u->button(end - bw - 39.0f, cy, 36.0f, 13.0f, "Forget", 0, bs * 0.94f, y, y + h, alpha)) ask(BD_FORGET, 0);
            u->say(tx, ty, rw - bw - (f->chests ? 50.0f : 12.0f), f->chests ? s : u->tr("Materials in chests?"), &m, tsz * 0.76f);
        }
    }
    if (missing && u->give && f->in_world) {
        if (over(u, rx + rw - 57.0f, top - 1.0f, 50.0f, 13.0f)) u->tip("In your own worlds: puts what is missing in your bag");
        if (u->button(rx + rw - 57.0f, top - 1.0f, 50.0f, 13.0f, "Get them", 0, bs * 0.94f, y, y + h, alpha)) {
            for (int i = 0; i < f->items; i++) {
                int need = needed_of(f, i);
                if (f->item[i].have < need) u->give(f->item[i].name[0] == '*' ? "stone_hoe" : f->item[i].name, need - f->item[i].have);
            }
        }
    }

    /* below: where it goes, and the bot */
    float gy = low + 6.0f, gx = x + pad, rest = w - pad * 2.0f, one = (rest - 9.0f) / 4.0f;
    if (!f->in_world) { middle_text(u, x, gy + 7.0f, w, "Join a world first", tsz * 0.90f, alpha); return; }
    if (f->going) {
        at = put_s(t, 0, sizeof t, u->tr(f->stocking ? "The bot is getting everything" : "The bot is building"));
        u->say(gx + 2.0f, gy + 1.0f, rest - one - 6.0f, t, &t0, tsz * 0.90f);
        u->say(gx + 2.0f, gy + 12.0f, rest - one - 6.0f, u->tr(f->status), &m, tsz * 0.78f);
        if (u->button(x + w - pad - one, gy + 4.0f, one, 17.0f, "Stop", 0, tsz * 0.92f, y, y + h, alpha)) ask(BD_STOP, 0);
        return;
    }
    if (f->placing) {
        middle_text(u, x, gy + 7.0f, w, "Close the menu, then right-click where it goes", tsz * 0.90f, alpha);
        return;
    }
    if (u->button(gx, gy, one, 13.0f, f->placed ? "Move it" : "Place it", !f->placed, bs, y, y + h, alpha)) { ask(BD_PLACE, 0); u->toast("Close the menu, then right-click where it goes"); }
    if (!f->placed) { middle_text(u, gx + one, gy + 2.0f, rest - one, "Shows it in the world: green, or red where blocks are missing", tsz * 0.80f, alpha); return; }
    if (u->button(gx + one + 3.0f, gy, one, 13.0f, "Turn", 0, bs, y, y + h, alpha)) ask(BD_TURN, 0);
    if (u->button(gx + (one + 3.0f) * 2.0f, gy, one, 13.0f, "Remove", 0, bs, y, y + h, alpha)) ask(BD_REMOVE, 0);
    if (over(u, gx + (one + 3.0f) * 3.0f, gy, one, 28.0f)) u->tip("The bot walks there and builds it with what you carry and what lies in your chests");
    if (u->button(gx + (one + 3.0f) * 3.0f, gy, one, 28.0f, "Build it", 1, tsz * 0.96f, y, y + h, alpha)) { ask(BD_START, 0); u->toast("Close the menu to watch"); }
    static const char way_name[6][5] = {"Up", "Down", "N", "S", "W", "E"};
    static const int8_t ways[6][3] = {{0, 1, 0}, {0, -1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
    float sx = gx, sw = (one * 2.0f + 3.0f - 10.0f) / 6.0f;
    for (int i = 0; i < 6; i++, sx += sw + 2.0f) if (u->button(sx, gy + 15.0f, sw, 13.0f, way_name[i], 0, bs * 0.92f, y, y + h, alpha)) move_by(ways[i][0], ways[i][1], ways[i][2]);
    float tx = gx + (one + 3.0f) * 2.0f, tw = (one - 2.0f) * 0.5f;
    if (over(u, tx, gy + 15.0f, tw, 13.0f)) u->tip("Shows only the lowest layer that is not finished: for building by hand");
    if (u->button(tx, gy + 15.0f, tw, 13.0f, "Layer", f->layers, bs * 0.92f, y, y + h, alpha)) ask(BD_LAYERS, 0);
    if (over(u, tx + tw + 2.0f, gy + 15.0f, tw, 13.0f)) u->tip("On: digs away the ground where the build has air");
    if (u->button(tx + tw + 2.0f, gy + 15.0f, tw, 13.0f, "Dig", !f->keep, bs * 0.92f, y, y + h, alpha)) ask(BD_KEEP, 0);
}
