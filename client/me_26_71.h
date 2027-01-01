/*
 * What you look like, for the launcher: your name and the picture your character is drawn with, as the game holds it for you.
 * Written to %LOCALAPPDATA%\Yorune\me.bin when it changes, and only read by the launcher on this computer. Part of the bots block.
 */
#define SKIN_SHAPE    0x60        /* text: which body it is for, "...customslim" has thin arms */
#define SKIN_FORMAT   0x80        /* 4 = red, green, blue, see-through */
#define SKIN_WIDTH    0x84
#define SKIN_HEIGHT   0x88
#define SKIN_PIXELS   0xA0
#define SKIN_BYTES    0xA8

static uint32_t me_sum(const uint8_t *p, uint64_t n) { uint32_t v = 2166136261u; for (uint64_t i = 0; i < n; i++) v = (v ^ p[i]) * 16777619u; return v; }
static uint8_t g_me_other;                                     /* the Locker put another skin on: what is there now is not yours */
static void me_write(uint8_t *lp) {
    if (g_me_other) return;
    static uint32_t told;
    static int ticks, tries;
    if (ticks++ % 60 != 20 || tries > 20) return;
    char head[160];
    uint64_t n, k;
    uint8_t *ref = PTR(lp, OFF_PLAYER_SKIN), *skin = readable(ref, 8) ? PTR(ref, 0) : 0;
    const char *name = str_at(lp + OFF_PLAYER_NAME, 48, &n);
    if (!name || !n || !readable(skin, SKIN_BYTES + 8)) return;
    uint32_t w = U32(skin, SKIN_WIDTH), h = U32(skin, SKIN_HEIGHT);
    uint8_t *pixels = PTR(skin, SKIN_PIXELS);
    const char *shape = str_at(skin + SKIN_SHAPE, 128, &k);
    if (U32(skin, SKIN_FORMAT) != 4 || (w != 64 && w != 128 && w != 256) || (h != w && h * 2 != w) || *(uint64_t *)(skin + SKIN_BYTES) != (uint64_t)w * h * 4 || !readable(pixels, w * h * 4)) return;
    uint32_t now = me_sum(pixels, w * h * 4) ^ me_sum((const uint8_t *)name, n) * 31;
    if (now == told) return;
    int at = append(head, 0, sizeof head, "YORUNE ME 1\nname ");
    for (uint64_t i = 0; i < n && at < 80; i++) if ((uint8_t)name[i] >= ' ') head[at++] = name[i];
    head[at] = 0;
    at = append(head, at, sizeof head, shape && contains(shape, k, "slim", 4) ? "\nslim 1\nsize " : "\nslim 0\nsize ");
    at = append_int(head, at, sizeof head, (int)w); at = append(head, at, sizeof head, " ");
    at = append_int(head, at, sizeof head, (int)h); at = append(head, at, sizeof head, "\n\n");
    tries++;
    if (file_put("\\Yorune\\me.bin", head, at, 0) == at && file_put("\\Yorune\\me.bin", (char *)pixels, (int)(w * h * 4), 1) > 0) { told = now; tries = 0; }
}
