/*
 * Builds out of files: .mcstructure (Bedrock's own), .schem (WorldEdit), .litematic (Litematica) and .nbt (Java's structure block).
 * They lie in %LOCALAPPDATA%\Yorune\Blueprints. The last three are packed, and name blocks the way Java does: they are unpacked and
 * renamed here. Nothing in a file is trusted: every read is checked against its end.
 */

/* ---- unpacking (deflate) ----------------------------------------------------------------------------------------------- */

typedef struct { const uint8_t *in; uint32_t n, at, bits, left; uint8_t *out; uint32_t room, made; int bad; } Zip;
typedef struct { uint16_t count[16], symbol[288]; } Code;
static uint32_t zip_bits(Zip *z, uint32_t want) {
    uint32_t v = z->bits;
    while (z->left < want) {
        if (z->at >= z->n) { z->bad = 1; return 0; }
        v |= (uint32_t)z->in[z->at++] << z->left;
        z->left += 8;
    }
    z->bits = want < 32 ? v >> want : 0;
    z->left -= want;
    return v & ((1u << want) - 1u);
}
static int zip_symbol(Zip *z, const Code *c) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
        code |= (int)zip_bits(z, 1);
        int count = c->count[len];
        if (code - count < first) return c->symbol[index + (code - first)];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
        if (z->bad) break;
    }
    z->bad = 1;
    return 0;
}
static void zip_code(Code *c, const uint8_t *length_, int n) {
    uint16_t at[16];
    for (int i = 0; i < 16; i++) c->count[i] = 0;
    for (int i = 0; i < n; i++) c->count[length_[i]]++;
    c->count[0] = 0;
    at[1] = 0;
    for (int i = 1; i < 15; i++) at[i + 1] = (uint16_t)(at[i] + c->count[i]);
    for (int i = 0; i < n; i++) if (length_[i]) c->symbol[at[length_[i]]++] = (uint16_t)i;
}
static void zip_block(Zip *z, const Code *lit, const Code *far) {
    static const uint16_t size[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const uint8_t more[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t back[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    while (!z->bad) {
        int s = zip_symbol(z, lit);
        if (z->bad || s == 256) return;
        if (s < 256) { if (z->made >= z->room) { z->bad = 2; return; } z->out[z->made++] = (uint8_t)s; continue; }
        if ((s -= 257) >= 29) { z->bad = 1; return; }
        uint32_t len = size[s] + zip_bits(z, more[s]);
        int d = zip_symbol(z, far);
        if (z->bad || d >= 30) { z->bad = 1; return; }
        uint32_t dist = back[d] + zip_bits(z, d < 4 ? 0u : (uint32_t)(d / 2 - 1));
        if (dist > z->made) { z->bad = 1; return; }
        if (len > z->room - z->made) { z->bad = 2; return; }
        for (; len; len--, z->made++) z->out[z->made] = z->out[z->made - dist];
    }
}
/* A .gz file, whole. Gives how many bytes came out, or 0. */
static uint32_t unpack(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t room) {
    static Code lit, far;
    static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    Zip z = {in, n, 10, 0, 0, out, room, 0, 0};
    uint8_t len[320];
    if (n < 18 || in[0] != 0x1F || in[1] != 0x8B || in[2] != 8) return 0;
    if (in[3] & 4) z.at += 2u + in[10] + ((uint32_t)in[11] << 8);
    for (int k = 8; k <= 16; k <<= 1) if (in[3] & k) { while (z.at < n && in[z.at]) z.at++; z.at++; }
    if (in[3] & 2) z.at += 2;
    for (int last = 0; !last && !z.bad;) {
        last = (int)zip_bits(&z, 1);
        int kind = (int)zip_bits(&z, 2);
        if (kind == 0) {
            z.bits = z.left = 0;
            if (z.at + 4 > n) return 0;
            uint32_t k = in[z.at] | (uint32_t)in[z.at + 1] << 8;
            z.at += 4;
            if (k > n - z.at || k > room - z.made) return 0;
            for (uint32_t i = 0; i < k; i++) out[z.made++] = in[z.at++];
        } else if (kind == 1) {
            int i = 0;
            for (; i < 144; i++) len[i] = 8;
            for (; i < 256; i++) len[i] = 9;
            for (; i < 280; i++) len[i] = 7;
            for (; i < 288; i++) len[i] = 8;
            zip_code(&lit, len, 288);
            for (i = 0; i < 30; i++) len[i] = 5;
            zip_code(&far, len, 30);
            zip_block(&z, &lit, &far);
        } else if (kind == 2) {
            int lits = (int)zip_bits(&z, 5) + 257, fars = (int)zip_bits(&z, 5) + 1, codes = (int)zip_bits(&z, 4) + 4, i = 0;
            if (lits > 286 || fars > 30) return 0;
            for (; i < codes; i++) len[order[i]] = (uint8_t)zip_bits(&z, 3);
            for (; i < 19; i++) len[order[i]] = 0;
            zip_code(&lit, len, 19);
            for (i = 0; i < lits + fars && !z.bad;) {
                int s = zip_symbol(&z, &lit), v = 0, times;
                if (s < 16) { len[i++] = (uint8_t)s; continue; }
                if (s == 16) { if (!i) return 0; v = len[i - 1]; times = 3 + (int)zip_bits(&z, 2); }
                else times = s == 17 ? 3 + (int)zip_bits(&z, 3) : 11 + (int)zip_bits(&z, 7);
                if (i + times > lits + fars) return 0;
                while (times--) len[i++] = (uint8_t)v;
            }
            if (z.bad) return 0;
            zip_code(&far, len + lits, fars);
            zip_code(&lit, len, lits);
            zip_block(&z, &lit, &far);
        } else return 0;
    }
    return z.bad ? 0 : z.made;
}

/* ---- reading NBT: a tree of named things. An offset of 0 means: not there ------------------------------------------------ */

typedef struct { const uint8_t *d; uint32_t n; int big; } Nbt;                /* big: the high byte first, as Java writes it */
static uint32_t nbt_num(const Nbt *f, uint32_t at, int bytes) {
    uint32_t v = 0;
    if (at > f->n || f->n - at < (uint32_t)bytes) return 0;
    for (int i = 0; i < bytes; i++) v |= (uint32_t)f->d[at + (uint32_t)i] << 8 * (f->big ? bytes - 1 - i : i);
    return v;
}
/* Behind this one; 0 = broken. */
static uint32_t nbt_skip(const Nbt *f, int kind, uint32_t at, int deep) {
    static const uint8_t size[7] = {0, 1, 2, 4, 8, 4, 8};
    if (deep > 40 || at > f->n) return 0;
    if (kind >= 1 && kind <= 6) return f->n - at < size[kind] ? 0 : at + size[kind];
    if (kind == 7 || kind == 11 || kind == 12) {
        uint32_t n = nbt_num(f, at, 4), one = kind == 7 ? 1 : kind == 11 ? 4 : 8;
        return f->n - at < 4 || n > (f->n - at - 4) / one ? 0 : at + 4 + n * one;
    }
    if (kind == 8) { uint32_t n = nbt_num(f, at, 2); return f->n - at < 2 + n ? 0 : at + 2 + n; }
    if (kind == 9) {
        int of = (int)nbt_num(f, at, 1);
        uint32_t n = nbt_num(f, at + 1, 4);
        if (f->n - at < 5) return 0;
        at += 5;
        if (of >= 1 && of <= 6) return n > (f->n - at) / size[of] ? 0 : at + n * size[of];
        while (n-- && at) at = nbt_skip(f, of, at, deep + 1);
        return at;
    }
    if (kind != 10) return 0;
    while (at < f->n) {
        int k = f->d[at++];
        if (!k) return at;
        at += 2 + nbt_num(f, at, 2);
        if (!(at = nbt_skip(f, k, at, deep + 1))) return 0;
    }
    return 0;
}
/* The entry with that name in a compound, or its i-th one. */
static uint32_t nbt_in(const Nbt *f, uint32_t at, const char *name, int i, int *kind, const char **key, uint32_t *kn) {
    while (at && at < f->n) {
        int k = f->d[at++];
        if (!k) return 0;
        uint32_t n = nbt_num(f, at, 2);
        if (f->n - at < 2 + n) return 0;
        const char *s = (const char *)f->d + at + 2;
        at += 2 + n;
        if (name ? is_word(s, n, name) : !i--) { *kind = k; if (key) { *key = s; *kn = n; } return at; }
        at = nbt_skip(f, k, at, 0);
    }
    return 0;
}
static uint32_t nbt_get(const Nbt *f, uint32_t at, const char *name, int want) { int k = 0; at = at ? nbt_in(f, at, name, 0, &k, 0, 0) : 0; return at && k == want ? at : 0; }
static int nbt_int(const Nbt *f, uint32_t at, const char *name) {
    int k = 0;
    at = at ? nbt_in(f, at, name, 0, &k, 0, 0) : 0;
    return !at ? 0 : k == 1 ? (int8_t)nbt_num(f, at, 1) : k == 2 ? (int16_t)nbt_num(f, at, 2) : k == 3 ? (int)nbt_num(f, at, 4) : 0;
}
/* A list: where its first thing is, what kind, how many. */
static uint32_t nbt_list(const Nbt *f, uint32_t at, int *of, uint32_t *n) {
    if (!at || f->n - at < 5) return 0;
    *of = f->d[at];
    *n = nbt_num(f, at + 1, 4);
    return at + 5;
}
static uint32_t nbt_root(const Nbt *f) { return f->n > 3 && f->d[0] == 10 ? 3 + nbt_num(f, 1, 2) : 0; }

/* ---- Java's names for things ------------------------------------------------------------------------------------------------ */

static const char JAVA_NAMES[] = "cobblestone_stairs=stone_stairs stone_stairs=normal_stone_stairs stone_slab=normal_stone_slab terracotta=hardened_clay light_gray_glazed_terracotta=silver_glazed_terracotta "
    "dirt_path=grass_path end_stone_bricks=end_bricks end_stone_brick_stairs=end_brick_stairs nether_bricks=nether_brick red_nether_bricks=red_nether_brick jack_o_lantern=lit_pumpkin melon=melon_block "
    "cobweb=web dead_bush=deadbush lily_pad=waterlily sugar_cane=reeds nether_quartz_ore=quartz_ore magma_block=magma slime_block=slime spawner=mob_spawner snow_block=snow snow=snow_layer "
    "repeater=unpowered_repeater comparator=unpowered_comparator wall_torch=torch soul_wall_torch=soul_torch redstone_wall_torch=redstone_torch copper_wall_torch=copper_torch oak_fence_gate=fence_gate "
    "oak_trapdoor=trapdoor oak_door=wooden_door oak_button=wooden_button oak_pressure_plate=wooden_pressure_plate oak_sign=standing_sign oak_wall_sign=wall_sign bricks=brick_block note_block=noteblock "
    "powered_rail=golden_rail tripwire=trip_wire beetroots=beetroot stonecutter=stonecutter_block rooted_dirt=dirt_with_roots chain=iron_chain shulker_box=undyed_shulker_box waxed_copper_block=waxed_copper "
    "prismarine_brick_stairs=prismarine_bricks_stairs kelp_plant=kelp bamboo_block=bamboo_block small_dripleaf=small_dripleaf_block cave_vines_plant=cave_vines weeping_vines_plant=weeping_vines "
    "twisting_vines_plant=twisting_vines attached_melon_stem=melon_stem attached_pumpkin_stem=pumpkin_stem dark_oak_sign=darkoak_standing_sign dark_oak_wall_sign=darkoak_wall_sign piston_head=air moving_piston=air "
    "tall_seagrass=seagrass water_cauldron=cauldron lava_cauldron=cauldron powder_snow_cauldron=cauldron waxed_exposed_copper=waxed_exposed_copper soul_campfire=soul_campfire flowering_azalea=flowering_azalea";
static void java_name(BKind *k, const char *s, uint64_t n) {
    char t[42];
    for (uint64_t i = 0; i < n; i++) if (s[i] == ':') { s += i + 1; n -= i + 1; break; }
    if (swapped(JAVA_NAMES, s, n, t, sizeof t)) { kind_new(k, t, length(t)); return; }
    if (begins(s, "potted_")) { kind_new(k, "flower_pot", 10); return; }
    if (n > 4 && ends(s, n, "_bed")) { kind_new(k, "bed", 3); return; }
    if (ends(s, n, "_wall_banner")) { kind_new(k, "wall_banner", 11); return; }
    if (ends(s, n, "_banner")) { kind_new(k, "standing_banner", 15); return; }
    if (ends(s, n, "_sign") && !ends(s, n, "wall_sign") && !ends(s, n, "hanging_sign")) {
        int at = 0;
        for (uint64_t i = 0; i < n - 5 && at < 24; i++) t[at++] = s[i];
        append(t, at, sizeof t, "_standing_sign");
        kind_new(k, t, length(t));
        return;
    }
    kind_new(k, s, n);
}
static void java_state(BKind *k, const char *key, uint64_t n, const char *v, uint64_t vn, int on_wall) {
    static const int8_t across[6] = {1, 0, 3, 2, 5, 4};
    const char *s = k->name;
    uint64_t sn = length(s);
    if (is_word(key, n, "facing")) {
        int f = compass(v, vn);
        if (on_wall || ((is_word(s, sn, "piston") || is_word(s, sn, "sticky_piston")) && f > 1)) f = f < 0 ? f : across[f];      /* a torch is named after the wall it hangs on; pistons are kept the wrong way round */
        else if (ends(s, sn, "_door") && !ends(s, sn, "trapdoor")) f = turned(f);
        if (k->face < 0) k->face = (int8_t)f;
    } else if (is_word(key, n, "half")) {
        if (is_word(v, vn, "upper")) k->upper = 1;
        else if (is_word(v, vn, "lower")) {}
        else k->top = is_word(v, vn, "top");
    } else if (is_word(key, n, "type") && ends(s, sn, "_slab")) {
        if (is_word(v, vn, "double")) {
            char t[42];
            int at = 0;
            if (contains(s, sn, "cut_copper", 10)) at = append(t, 0, sizeof t, "double_"), append(t, at, sizeof t, s);
            else { while (at < (int)sn - 5 && at < 30) t[at] = s[at], at++; append(t, at, sizeof t, "_double_slab"); }
            kind_new(k, t, length(t));
        } else k->top = is_word(v, vn, "top");
    } else if (is_word(key, n, "axis") && vn == 1) k->axis = (int8_t)(v[0] - 'x');
    else if (is_word(key, n, "face")) { if (is_word(v, vn, "floor")) k->face = 1; else if (is_word(v, vn, "ceiling")) k->face = 0; }
    else if (is_word(key, n, "delay") || is_word(key, n, "candles") || is_word(key, n, "pickles") || is_word(key, n, "eggs") || is_word(key, n, "layers") || is_word(key, n, "flower_amount") || is_word(key, n, "segment_amount")) k->set = vn == 1 && v[0] > '0' && v[0] < '9' ? (int8_t)(v[0] - '1') : -1;
    else if (is_word(key, n, "mode") && is_word(s, sn, "unpowered_comparator")) k->set = is_word(v, vn, "subtract");
    else if (is_word(key, n, "open") || is_word(key, n, "inverted") || (is_word(key, n, "powered") && is_word(s, sn, "lever"))) k->set = is_word(v, vn, "true");
    else if (is_word(key, n, "shape") && contains(s, sn, "rail", 4)) k->lies = is_word(v, vn, "east_west") || is_word(v, vn, "ascending_east") || is_word(v, vn, "ascending_west") ? 0 : is_word(v, vn, "north_south") || is_word(v, vn, "ascending_north") || is_word(v, vn, "ascending_south") ? 2 : -1;
    else if (is_word(key, n, "part")) k->upper = is_word(v, vn, "head");
    else if (is_word(key, n, "hanging")) k->top = is_word(v, vn, "true");
    else if (is_word(key, n, "level") && (is_word(s, sn, "water") || is_word(s, sn, "lava"))) k->upper = !is_word(v, vn, "0");
}
static int is_wall_torch(const char *s, uint64_t n) { return ends(s, n, "wall_torch"); }

/* {Name: "minecraft:oak_stairs", Properties: {facing: "east"}} */
static int java_entry(const Nbt *f, uint32_t at) {
    BKind k;
    uint32_t name = nbt_get(f, at, "Name", 8), more = nbt_get(f, at, "Properties", 10);
    if (!name) return -1;
    uint32_t n = nbt_num(f, name, 2);
    const char *s = (const char *)f->d + name + 2;
    java_name(&k, s, n);
    int wall = is_wall_torch(s, n);
    if (!wall && ends(k.name, length(k.name), "torch")) k.face = 1;
    for (int i = 0; more && i < 24; i++) {
        int kind = 0;
        const char *key;
        uint32_t kn, v = nbt_in(f, more, 0, i, &kind, &key, &kn);
        if (!v) break;
        if (kind == 8) java_state(&k, key, kn, (const char *)f->d + v + 2, nbt_num(f, v, 2), wall);
    }
    return kind_add(&k);
}
/* minecraft:oak_stairs[facing=east,half=bottom] */
static int java_words(const char *s, uint32_t n) {
    BKind k;
    uint32_t e = 0;
    while (e < n && s[e] != '[') e++;
    java_name(&k, s, e);
    int wall = is_wall_torch(s, e);
    if (!wall && ends(k.name, length(k.name), "torch")) k.face = 1;
    for (uint32_t i = e + 1; i < n;) {
        uint32_t a = i, b, c;
        while (i < n && s[i] != '=') i++;
        b = i++;
        c = i;
        while (i < n && s[i] != ',' && s[i] != ']') i++;
        if (i > n || b >= n) break;
        java_state(&k, s + a, b - a, s + c, i - c, wall);
        i++;
    }
    return kind_add(&k);
}

/* ---- the four kinds of file --------------------------------------------------------------------------------------------------- */

static uint16_t g_kinds_of[8192];                                             /* the file's numbers for the blocks -> ours */

static const char *read_mcstructure(const Nbt *f) {
    uint32_t root = nbt_root(f), s = nbt_get(f, root, "structure", 10), n, m, size = nbt_list(f, nbt_get(f, root, "size", 9), &(int){0}, &n);
    int of = 0, w, h, d;
    if (!size || n != 3 || !s) return "This is no structure file";
    w = (int)nbt_num(f, size, 4); h = (int)nbt_num(f, size + 4, 4); d = (int)nbt_num(f, size + 8, 4);
    if (!plan_new(w, h, d)) return "That build is too big";
    uint32_t pal = nbt_list(f, nbt_get(f, nbt_get(f, nbt_get(f, s, "palette", 10), "default", 10), "block_palette", 9), &of, &n);
    uint32_t layers = nbt_list(f, nbt_get(f, s, "block_indices", 9), &of, &m);
    if (!pal || !layers || m < 1 || of != 9) return "This file has no blocks";
    for (uint32_t i = 0; i < n && i < 8192 && pal; i++) {
        BKind k;
        uint32_t name = nbt_get(f, pal, "name", 8), more = nbt_get(f, pal, "states", 10);
        if (!name) return "This file is damaged";
        kind_new(&k, (const char *)f->d + name + 2, nbt_num(f, name, 2));
        for (int j = 0; more && j < 24; j++) {
            int kind = 0;
            const char *key;
            uint32_t kn, v = nbt_in(f, more, 0, j, &kind, &key, &kn);
            if (!v) break;
            kind_state(&k, key, kn, kind == 8 ? (const char *)f->d + v + 2 : 0, kind == 8 ? nbt_num(f, v, 2) : 0, kind == 1 ? (int)nbt_num(f, v, 1) : kind == 3 ? (int)nbt_num(f, v, 4) : 0);
        }
        int is = kind_add(&k);
        if (is < 0) return "Too many kinds of blocks";
        g_kinds_of[i] = (uint16_t)is;
        pal = nbt_skip(f, 10, pal, 0);
    }
    for (uint32_t l = 0; l < m && l < 2 && layers; l++) {                     /* the second one: water in the same place */
        uint32_t k, at = nbt_list(f, layers, &of, &k);
        if (!at || of != 3 || k != (uint32_t)(w * h * d) || (f->n - at) / 4 < k) { if (l) break; return "This file is damaged"; }
        for (int x = 0, i = 0; x < w; x++) for (int y = 0; y < h; y++) for (int z = 0; z < d; z++, i++) {
            uint32_t v = nbt_num(f, at + 4u * (uint32_t)i, 4);
            if (v < n && v < 8192 && !l) plan_set(x, y, z, g_kinds_of[v]);
        }
        layers = nbt_skip(f, 9, layers, 0);
    }
    return 0;
}

static const char *read_schem(const Nbt *f) {
    uint32_t root = nbt_root(f), in = nbt_get(f, root, "Schematic", 10), where = 0;
    if (in) root = in;
    int w = nbt_int(f, root, "Width") & 0xFFFF, h = nbt_int(f, root, "Height") & 0xFFFF, d = nbt_int(f, root, "Length") & 0xFFFF;
    uint32_t box = nbt_get(f, root, "Blocks", 10), pal = nbt_get(f, box ? box : root, "Palette", 10), data = box ? nbt_get(f, box, "Data", 7) : nbt_get(f, root, "BlockData", 7);
    if (!pal || !data) return "This schematic is too old or damaged";
    if (!plan_new(w, h, d)) return "That build is too big";
    for (int i = 0; i < 8192; i++) g_kinds_of[i] = 0xFFFF;
    for (uint32_t at = pal; at < f->n && f->d[at];) {                         /* {"minecraft:stone": 0, ...} */
        int k = f->d[at++];
        uint32_t n = nbt_num(f, at, 2), name = at + 2, v = name + n;
        if (v > f->n || !(at = nbt_skip(f, k, v, 0))) return "This file is damaged";
        uint32_t id = k == 3 ? nbt_num(f, v, 4) : k == 2 ? nbt_num(f, v, 2) : 0xFFFFFFFFu;
        int is = java_words((const char *)f->d + name, n);
        if (is < 0) return "Too many kinds of blocks";
        if (id < 8192) g_kinds_of[id] = (uint16_t)is;
    }
    uint32_t n = nbt_num(f, data, 4), at = data + 4, end = at + n;
    if (end > f->n || end < at) return "This file is damaged";
    for (; at < end && where < (uint32_t)(w * h * d); where++) {
        uint32_t v = 0;
        for (int shift = 0; at < end; shift += 7) { uint8_t b = f->d[at++]; if (shift < 28) v |= (uint32_t)(b & 127) << shift; if (!(b & 128)) break; }
        if (v < 8192 && g_kinds_of[v] != 0xFFFF) plan_set((int)(where % (uint32_t)w), (int)(where / (uint32_t)(w * d)), (int)(where / (uint32_t)w % (uint32_t)d), g_kinds_of[v]);
    }
    return 0;
}

static const char *read_litematic(const Nbt *f) {
    int kind = 0, of = 0, bits = 2;
    uint32_t n, all = nbt_get(f, nbt_root(f), "Regions", 10), r = all ? nbt_in(f, all, 0, 0, &kind, 0, 0) : 0, size = kind == 10 ? nbt_get(f, r, "Size", 10) : 0;
    if (!size) return "This is no Litematica file";
    int w = nbt_int(f, size, "x"), h = nbt_int(f, size, "y"), d = nbt_int(f, size, "z");
    w = whole(w); h = whole(h); d = whole(d);
    if (!plan_new(w, h, d)) return "That build is too big";
    uint32_t pal = nbt_list(f, nbt_get(f, r, "BlockStatePalette", 9), &of, &n), data = nbt_get(f, r, "BlockStates", 12);
    if (!pal || of != 10 || !data) return "This file has no blocks";
    while (bits < 16 && (1u << bits) < n) bits++;
    for (uint32_t i = 0; i < n && i < 8192 && pal; i++) {
        int is = java_entry(f, pal);
        if (is < 0) return "Too many kinds of blocks";
        g_kinds_of[i] = (uint16_t)is;
        pal = nbt_skip(f, 10, pal, 0);
    }
    uint32_t longs = nbt_num(f, data, 4), cells = (uint32_t)(w * h * d);
    if (longs > (f->n - data - 4) / 8 || (uint64_t)cells * (uint32_t)bits > (uint64_t)longs * 64) return "This file is damaged";
    for (uint32_t i = 0; i < cells; i++) {                                    /* packed tightly: one may lie across two longs */
        uint32_t v = 0;
        for (int b = 0; b < bits; b++) {
            uint64_t bit = (uint64_t)i * (uint32_t)bits + (uint32_t)b;
            uint32_t byte = data + 4 + (uint32_t)(bit / 64) * 8 + 7 - (uint32_t)(bit % 64 / 8);      /* the high byte of each long first */
            v |= (uint32_t)(f->d[byte] >> (bit & 7) & 1) << b;
        }
        if (v < n && v < 8192) plan_set((int)(i % (uint32_t)w), (int)(i / (uint32_t)(w * d)), (int)(i / (uint32_t)w % (uint32_t)d), g_kinds_of[v]);
    }
    return 0;
}

static const char *read_nbt(const Nbt *f) {
    int of = 0;
    uint32_t root = nbt_root(f), n, m, size = nbt_list(f, nbt_get(f, root, "size", 9), &of, &n);
    if (!size || n != 3 || of != 3) return "This is no structure file";
    if (!plan_new((int)nbt_num(f, size, 4), (int)nbt_num(f, size + 4, 4), (int)nbt_num(f, size + 8, 4))) return "That build is too big";
    uint32_t pal = nbt_list(f, nbt_get(f, root, "palette", 9), &of, &n), b = nbt_list(f, nbt_get(f, root, "blocks", 9), &of, &m);
    if (!pal || !b || of != 10) return "This file has no blocks";
    for (uint32_t i = 0; i < n && i < 8192 && pal; i++) {
        int is = java_entry(f, pal);
        if (is < 0) return "Too many kinds of blocks";
        g_kinds_of[i] = (uint16_t)is;
        pal = nbt_skip(f, 10, pal, 0);
    }
    for (uint32_t i = 0; i < m && b; i++) {
        uint32_t k, at = nbt_list(f, nbt_get(f, b, "pos", 9), &of, &k), v = (uint32_t)nbt_int(f, b, "state");
        if (at && k == 3 && of == 3 && v < n && v < 8192) plan_set((int)nbt_num(f, at, 4), (int)nbt_num(f, at + 4, 4), (int)nbt_num(f, at + 8, 4), g_kinds_of[v]);
        b = nbt_skip(f, 10, b, 0);
    }
    return 0;
}

static int file_kind(const char *name) {
    uint64_t n = length(name);
    return ends(name, n, ".mcstructure") ? 1 : ends(name, n, ".schem") ? 2 : ends(name, n, ".litematic") ? 3 : ends(name, n, ".nbt") ? 4 : 0;
}
#define FILE_IN  0x1000000u                                                   /* 16 MB, and unpacked 48 */
#define FILE_OUT 0x3000000u
static const char *plan_read(int kind, uint8_t *in, uint32_t n, uint8_t *out, uint32_t room) {
    Nbt f = {in, n, 0};
    if (!plan_memory()) return "Not enough memory";
    if (kind != 1) {
        f.big = 1;
        if (n > 2 && in[0] == 0x1F && in[1] == 0x8B) { f.n = unpack(in, n, out, room); f.d = out; if (!f.n) return "This file is damaged or too big"; }
    }
    return kind == 1 ? read_mcstructure(&f) : kind == 2 ? read_schem(&f) : kind == 3 ? read_litematic(&f) : read_nbt(&f);
}

/* ---- Windows ------------------------------------------------------------------------------------------------------------------- */

static void *windows(const char *what, int shell) {
    typedef void *(*module_fn)(const uint16_t *);
    typedef void *(*proc_fn)(void *, const char *);
    typedef void *(*load_fn)(const uint16_t *);
    static const uint16_t kernel[] = {'k', 'e', 'r', 'n', 'e', 'l', '3', '2', '.', 'd', 'l', 'l', 0}, shell32[] = {'s', 'h', 'e', 'l', 'l', '3', '2', '.', 'd', 'l', 'l', 0};
#if defined OWN_BASES && !defined REAL_FILES
    (void)kernel; (void)shell32; (void)what; (void)shell;
    return 0;                                                                 /* a test */
#else
    uint8_t *base = dll_base();
    void *lib = (*(module_fn *)(base + RVA_IAT_GETMODULE))(kernel);
    proc_fn proc = *(proc_fn *)(base + RVA_IAT_GETPROC);
    if (!lib || !proc) return 0;
    if (shell) { load_fn load = (load_fn)proc(lib, "LoadLibraryW"); lib = load ? load(shell32) : 0; }
    return lib ? proc(lib, what) : 0;
#endif
}
static uint32_t blueprint_path(uint16_t *out, const uint16_t *name) {         /* %LOCALAPPDATA%\Yorune\Blueprints\name; the folder is made */
    typedef uint32_t (*env_fn)(const uint16_t *, uint16_t *, uint32_t);
    typedef int32_t (*make_fn)(const uint16_t *, void *);
    static const uint16_t where[] = {'L', 'O', 'C', 'A', 'L', 'A', 'P', 'P', 'D', 'A', 'T', 'A', 0};
    static const char part[2][13] = {"\\Yorune", "\\Blueprints"};
    env_fn env = (env_fn)windows("GetEnvironmentVariableW", 0);
    make_fn make = (make_fn)windows("CreateDirectoryW", 0);
    uint32_t n = env ? env(where, out, 260) : 0;
    if (!n || n >= 260 || !make) return 0;
    for (int i = 0; i < 2; i++) {
        for (const char *s = part[i]; *s; s++) out[n++] = (uint8_t)*s;
        out[n] = 0;
        make(out, 0);
    }
    if (name) { out[n++] = '\\'; while (*name && n < 398) out[n++] = *name++; out[n] = 0; }
    return n;
}

/* What can go into the folder and where to get it, for whoever looks into it. Only written when it is not there. */
static const char READ_ME[] =
    "YORUNE - YOUR OWN BUILDS\r\n"
    "========================\r\n\r\n"
    "Put build files into this folder. Then open the menu in the game, go to Build and press Refresh.\r\n"
    "The build shows up in the list on the left. Click it, press \"Place it\", close the menu, and right-click where it goes.\r\n"
    "Left-click turns it. \"Build it\" lets the bot build it.\r\n\r\n"
    "WHICH FILES WORK\r\n"
    "  .litematic     made with Litematica (Java)\r\n"
    "  .schem         made with WorldEdit (Java)\r\n"
    "  .nbt           made with a structure block (Java)\r\n"
    "  .mcstructure   made with a structure block (Bedrock)\r\n\r\n"
    "WHERE TO GET THEM\r\n"
    "  * Search the web for what you want and \"litematic\" or \"schem\", like: iron farm litematic, medieval house schem.\r\n"
    "    Planet Minecraft (planetminecraft.com) has many. Look at the file's ending before you download it.\r\n"
    "  * Many builds on YouTube have a download link to such a file below the video.\r\n"
    "  * From your own world in Bedrock: allow cheats, type /give @s structure_block, put the block down next to the build,\r\n"
    "    choose Save, set the size, then press Export. Save the file here.\r\n"
    "  * From Java: Litematica saves into .minecraft\\schematics, WorldEdit (//copy, then //schem save name) into\r\n"
    "    config\\worldedit\\schematics.\r\n\r\n"
    "WHAT DOES NOT WORK\r\n"
    "  .schematic     the old format from before Minecraft 1.13. Load it with WorldEdit or Litematica in Java and save it again.\r\n"
    "  .zip .rar      unpack it first and put the file from inside here.\r\n"
    "  .mcworld       a whole world. Open it in Minecraft and export the build with a structure block.\r\n"
    "  Pictures, programs (.exe) and anything else. Never open an .exe that claims to be a build.\r\n\r\n"
    "GOOD TO KNOW\r\n"
    "  * Farms made for Java do not always work in Bedrock: redstone and mobs behave differently there. Look for \"Bedrock\".\r\n"
    "  * The box around the build may hold up to 600,000 blocks, air counts too. A file may have up to 16 MB.\r\n"
    "  * In the list, red means that block is still missing. In your own worlds \"Get them\" puts what is missing in your bag.\r\n";
static void read_me(void) {
    typedef void *(*open_fn)(const uint16_t *, uint32_t, uint32_t, void *, uint32_t, uint32_t, void *);
    typedef int32_t (*work_fn)(void *, const void *, uint32_t, uint32_t *, void *);
    typedef int32_t (*close_fn)(void *);
    static const char called[] = "READ ME - how to add builds.txt";
    uint16_t name[40], path[400];
    uint32_t did = 0;
    for (int i = 0; i < (int)sizeof called; i++) name[i] = (uint8_t)called[i];
    open_fn open = (open_fn)windows("CreateFileW", 0);
    work_fn work = (work_fn)windows("WriteFile", 0);
    close_fn shut = (close_fn)windows("CloseHandle", 0);
    if (!open || !work || !shut || !blueprint_path(path, name)) return;
    void *h = open(path, 0x40000000u, 1, 0, 1, 0x80, 0);                      /* only new: 1 */
    if (h == (void *)(intptr_t)-1) return;
    work(h, READ_ME, sizeof READ_ME - 1, &did, 0);
    shut(h);
}
/* Why a file in there is no use. 0: nothing to say about it. */
static int file_no_use(const char *s) {
    uint64_t n = length(s);
    char low[64];
    for (uint64_t i = 0; i <= n && i < 64; i++) low[i] = s[i] >= 'A' && s[i] <= 'Z' ? (char)(s[i] + 32) : s[i];
    if (begins(low, "read me") || is_word(low, n, "desktop.ini")) return 0;
    return ends(low, n, ".zip") || ends(low, n, ".rar") || ends(low, n, ".7z") ? 1 : ends(low, n, ".schematic") ? 2 : ends(low, n, ".mcworld") || ends(low, n, ".mctemplate") ? 3 : 4;
}

static void files_look(void) {
    typedef void *(*first_fn)(const uint16_t *, void *);
    typedef int32_t (*next_fn)(void *, void *);
    typedef int32_t (*close_fn)(void *);
    static const uint16_t every[] = {'*', 0};
    static struct { uint32_t what, rest[10]; uint16_t name[260], other[14]; } found;
    uint16_t path[400];
    BuildFacts *f = &g_bp.f;
    f->ready = f->builds = READY;
    f->unused[0] = 0; f->unused_why = 0;
    read_me();
    for (int i = 0; i < READY; i++) append(f->build[i], 0, sizeof f->build[i], g_ready[i]);
    first_fn first = (first_fn)windows("FindFirstFileW", 0);
    next_fn next = (next_fn)windows("FindNextFileW", 0);
    close_fn shut = (close_fn)windows("FindClose", 0);
    if (!first || !next || !shut || !blueprint_path(path, every)) return;
    void *h = first(path, &found);
    if (h == (void *)(intptr_t)-1) return;
    do {
        char s[64];
        int n = 0, i = f->builds;
        while (n < 63 && found.name[n]) { s[n] = found.name[n] < 127 && found.name[n] > 31 ? (char)found.name[n] : '?'; n++; }
        s[n] = 0;
        if (!(found.what & 16) && n < 63 && !file_kind(s) && !f->unused_why && (f->unused_why = file_no_use(s))) append(f->unused, 0, sizeof f->unused, s);
        if (n > 62 || (found.what & 16) || !file_kind(s)) continue;
        for (int k = 0; k <= n; k++) g_bp.file[i][k] = found.name[k];
        append(f->build[i], 0, sizeof f->build[i], s);
        f->builds++;
    } while (f->builds < BF_BUILDS && next(h, &found));
    shut(h);
}
static void folder_open(void) {
    typedef void *(*open_fn)(void *, const uint16_t *, const uint16_t *, const uint16_t *, const uint16_t *, int);
    uint16_t path[400];
    open_fn open = (open_fn)windows("ShellExecuteW", 1);
    if (open && blueprint_path(path, 0)) open(0, 0, path, 0, 0, 1);
}

static const char *file_load(int i) {
    typedef void *(*open_fn)(const uint16_t *, uint32_t, uint32_t, void *, uint32_t, uint32_t, void *);
    typedef int32_t (*work_fn)(void *, void *, uint32_t, uint32_t *, void *);
    typedef int32_t (*close_fn)(void *);
    typedef void *(*new_fn)(void *, uint64_t, uint32_t, uint32_t);
    typedef int32_t (*free_fn)(void *, uint64_t, uint32_t);
    char s[64];
    int n = 0;
    uint16_t path[400];
    uint32_t did = 0;
    open_fn open = (open_fn)windows("CreateFileW", 0);
    work_fn work = (work_fn)windows("ReadFile", 0);
    close_fn shut = (close_fn)windows("CloseHandle", 0);
    new_fn get = (new_fn)windows("VirtualAlloc", 0);
    free_fn give = (free_fn)windows("VirtualFree", 0);
    while (n < 63 && g_bp.file[i][n]) { s[n] = (char)g_bp.file[i][n]; n++; }
    s[n] = 0;
    if (!open || !work || !shut || !get || !give || !blueprint_path(path, g_bp.file[i])) return "Windows does not open it";
    void *h = open(path, 0x80000000u, 7, 0, 3, 0x80, 0);
    if (h == (void *)(intptr_t)-1) return "The file is gone";
    uint8_t *room = get(0, FILE_IN + FILE_OUT, 0x3000, 4);
    const char *said = "Not enough memory";
    if (room) {
        work(h, room, FILE_IN, &did, 0);
        said = did >= FILE_IN ? "That file is too big" : plan_read(file_kind(s), room, did, room + FILE_IN, FILE_OUT);
        give(room, 0, 0x8000);
    }
    shut(h);
    return said;
}
