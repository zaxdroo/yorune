/*
 * The Locker inside the game: a button left of the emote wheel opens it. The same things as on the launcher's Locker page, and your skins.
 * What you pick is put into locker.txt at once, which the launcher reads as well. Part of locker_26_71.h.
 *
 * Skins: the launcher puts the pictures of your skins into locker_skins.bin. Yours is changed the way the game does it itself when you enter a
 * world (MC_SKIN_*): its picture is taken out, painted over and made anew. Then, if you like, the server is told with the same packet as when you
 * change your skin in the Dressing Room while you play: it hands it to everybody in the game, with Yorune or without.
 */
/* ---- little pictures in 3D, flat on the screen ----------------------------------------------------------------------------------- */

static int lk_room(void) {
    typedef void *(*new_fn)(uint64_t);
    if (!g_lk.room) g_lk.room = CALL(new_fn, RVA_OPERATOR_NEW)(sizeof(LRoom));
    return g_lk.room != 0;
}
static void flat_from(float pitch, float yaw, Mat *view) { lk_turn(view->r, pitch, yaw, 0.0f); view->t[0] = view->t[1] = view->t[2] = 0.0f; }
/* Everything collected goes to the screen: x, y is where the place 0, 0 is. */
static void flat_draw(float x, float y, float unit, float a) {
    LRoom *r = g_lk.room;
    lk_sort(r);
    for (int i = 0; i < g_lk.quads; i++) {
        const LQ *q = &r->q[r->order[i]];
        Color c = {q->c[0], q->c[1], q->c[2], q->c[3] * a};
        float p[4][2];
        for (int j = 0; j < 4; j++) { p[j][0] = x + q->p[j][0] * unit; p[j][1] = y - q->p[j][1] * unit; }
        tri(p[0][0], p[0][1], p[1][0], p[1][1], p[2][0], p[2][1], c);
        tri(p[0][0], p[0][1], p[2][0], p[2][1], p[3][0], p[3][1], c);
    }
    g_lk.quads = 0;
}
/* The same, as big as fits between these edges. */
static void flat_fit(float x0, float y0, float x1, float y1, float a) {
    float low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f};
    for (int i = 0; i < g_lk.quads; i++) for (int j = 0; j < 4; j++) for (int k = 0; k < 2; k++) {
        float v = g_lk.room->q[i].p[j][k];
        if (v < low[k]) low[k] = v;
        if (v > high[k]) high[k] = v;
    }
    if (!g_lk.quads) return;
    float w = high[0] - low[0], h = high[1] - low[1], u = (x1 - x0) / (w > 1.0f ? w : 1.0f), v = (y1 - y0) / (h > 1.0f ? h : 1.0f);
    if (v < u) u = v;
    if (u > 5.0f) u = 5.0f;                                   /* a small thing stays small */
    flat_draw((x0 + x1) * 0.5f - (low[0] + high[0]) * 0.5f * u, (y0 + y1) * 0.5f + (low[1] + high[1]) * 0.5f * u, u, a);
}
/* A body, dot by dot of its skin. `fine`: how many dots of the skin one piece is wide, 1 or 2. */
static void flat_body(const Mat *bone, int fine) {
    static const int8_t boxes[6][6] = {{-4, 12, -2, 4, 24, 2}, {-4, 24, -4, 4, 32, 4}, {-8, 12, -2, -4, 24, 2}, {4, 12, -2, 8, 24, 2}, {-4, 0, -2, 0, 12, 2}, {0, 0, -2, 4, 12, 2}};
    static const uint8_t uv[6][4] = {{16, 16, 16, 32}, {0, 0, 32, 0}, {40, 16, 40, 32}, {32, 48, 48, 48}, {0, 16, 0, 32}, {16, 48, 0, 48}};
    static const float greys[6] = {0.42f, 0.78f, 0.62f, 0.62f, 0.26f, 0.26f};
    for (int i = 0; i < 6; i++) {
        const int8_t *o = boxes[i];
        int thin = g_lk.slim && (i == 2 || i == 3), w = o[3] - o[0] - thin, h = o[4] - o[1], d = o[5] - o[2];
        float x0 = (float)o[0] + (thin && i == 2 ? 1.0f : 0.0f);
        for (int face = 0; face < 6; face++) {
            int ax = face >> 1, u = ax == 0 ? 2 : 0, v = ax == 1 ? 2 : 1;
            float out[3];
            for (int k = 0; k < 3; k++) out[k] = face & 1 ? bone[i].r[3 * k + ax] : -bone[i].r[3 * k + ax];
            if (out[2] <= 0.01f) continue;
            int lu = u == 0 ? w : d, lv = v == 1 ? h : d, flip = face == 1 || face == 4;
            int su = face == 3 ? d : face == 2 ? d + w : face == 0 ? 0 : face == 5 ? d : face == 1 ? d + w : 2 * d + w, sv = ax == 1 ? 0 : d;
            for (int r = 0; r < lv; r += fine) for (int s = 0; s < lu; s += fine) {
                float q[4][3];
                int pw = s + fine > lu ? lu - s : fine, ph = r + fine > lv ? lv - r : fine;
                for (int n = 0; n < 4; n++) {
                    float l[3];
                    l[ax] = ax == 0 ? x0 + (face & 1 ? (float)w : 0.0f) : (float)o[ax + (face & 1 ? 3 : 0)];
                    l[u] = (u == 0 ? x0 : (float)o[2]) + (float)(s + (n == 1 || n == 2 ? pw : 0));
                    l[v] = (float)o[v] + (float)(r + (n > 1 ? ph : 0));
                    lk_put(&bone[i], l, q[n]);
                }
                int pu = su + (flip ? lu - s - pw : s), pv = sv + (ax == 1 ? r : lv - r - ph);
                float g = greys[i];
                Color c = lk_skin(uv[i][0] + pu, uv[i][1] + pv, pw, ph, uv[i][2] + pu, uv[i][3] + pv, (Color){g, g * 0.97f, g * 0.94f, 1.0f});
                uint8_t of[4] = {(uint8_t)(c.r * 255.0f), (uint8_t)(c.g * 255.0f), (uint8_t)(c.b * 255.0f), 255};
                lk_quad(q, out, of, 0, 1.0f);
            }
        }
    }
}
/* One thing where it is worn, on such a body. */
static void flat_worn(const LModel *m, const Mat *view, const Mat *bone, float t) {
    if (m->bone == ON_AURA) {
        for (int i = 0; i < m->count && i < 24; i++) {
            float p[3];
            float big = lk_fly(m, i, t, p);
            if (big <= 0.02f) continue;
            Mat to = {{big, 0, 0, 0, big, 0, 0, 0, big}, {0, 0, 0}}, own = {{1, 0, 0, 0, 1, 0, 0, 0, 1}, {0, 0, 0}};
            lk_put(view, p, to.t);
            lk_part_show(m, LK_PART(m->first + i % m->parts), &own, &to, 1.0f);
        }
        return;
    }
    Mat to = *view;
    if (m->bone == ON_PET) { const float place[3] = {13.0f, 25.0f, -1.0f}; lk_put(view, place, to.t); lk_model_show(m, &to, &to); return; }
    /* of the six in flat_body: body, head, arms, legs, as in LB_... */
    to = bone[m->bone <= LB_LLEG ? m->bone : 0];
    if (m->bone == LB_HEAD) { const float neck[3] = {0, 24.0f, 0}; lk_put(&bone[1], neck, to.t); }
    Mat other = m->twice && m->bone >= LB_RARM && m->bone <= LB_LLEG ? bone[m->bone ^ 1] : to;
    lk_model_show(m, &to, &other);
}
static void flat_start(void) { g_lk.flat = 1; g_lk.quads = 0; }

/* ---- skins ------------------------------------------------------------------------------------------------------------------------- */

static void room_skins_read(void) {
    typedef void *(*new_fn)(uint64_t);
    if (g_lk.now < g_lr.skins_next) return;
    g_lr.skins_next = g_lk.now + 3000;
    if (!g_lr.skins && !(g_lr.skins = CALL(new_fn, RVA_OPERATOR_NEW)(sizeof(RoomSkins)))) return;
    int n = file_get("\\Yorune\\locker_skins.bin", (char *)g_lr.skins, sizeof(RoomSkins));
    g_lr.skins_n = 0;
    if (n < 16 || !lk_same(g_lr.skins->magic, "YSKINS1", 7) || g_lr.skins->count > SKINS_MOST || 16 + (int64_t)g_lr.skins->count * (int64_t)sizeof(RoomSkin) > n) return;
    g_lr.skins_n = (int)g_lr.skins->count;
    for (int i = 0; i < g_lr.skins_n; i++) g_lr.skins->skin[i].name[63] = 0;
}
static const RoomSkin *room_skin(const char *name) {
    for (int i = 0; i < g_lr.skins_n; i++) if (text_is(g_lr.skins->skin[i].name, name)) return &g_lr.skins->skin[i];
    return 0;
}
/* Where a dot of a thin arm is on a wide one, and the other way round: `x` counts from the left edge of the arm's 16 dots. */
static int room_arm(int x, int y, int from_slim) {
    static const uint8_t wide_of[14] = {0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13, 15}, thin_of[16] = {0, 1, 2, 3, 4, 5, 5, 6, 7, 8, 9, 10, 11, 12, 12, 13};
    static const uint8_t wide_end[10] = {0, 0, 0, 0, 4, 5, 7, 8, 9, 11}, thin_end[12] = {0, 0, 0, 0, 4, 5, 5, 6, 7, 8, 8, 9};      /* the ends of it, in the first four rows */
    if (from_slim) return y < 4 ? (x < 12 ? thin_end[x] : x) : thin_of[x];
    return y < 4 ? (x < 10 ? wide_end[x] : x) : x < 14 ? wide_of[x] : x;
}
static void room_paint(uint8_t *to, uint32_t side, int slim, const RoomSkin *s) {
    static const uint8_t arms[4][2] = {{40, 16}, {40, 32}, {32, 48}, {48, 48}};
    int k = (int)side / SKIN_SIDE;
    for (int y = 0; y < (int)side; y++) for (int x = 0; x < (int)side; x++) {
        int u = x / k, v = y / k;
        if (slim != (s->slim != 0)) for (int i = 0; i < 4; i++) if (u >= arms[i][0] && u < arms[i][0] + 16 && v >= arms[i][1] && v < arms[i][1] + 16) { u = arms[i][0] + room_arm(u - arms[i][0], v - arms[i][1], s->slim != 0); break; }
        const uint8_t *c = s->px + 4 * (v * SKIN_SIDE + u);
        for (int i = 0; i < 4; i++) to[4 * ((uint32_t)y * side + (uint32_t)x) + (uint32_t)i] = c[i];
    }
}
/* The skin you wear, if it is one the game draws from a single picture: 64 x 64, or 128 x 128. */
static uint8_t *room_mine(uint8_t *lp, uint32_t *side) {
    uint8_t *ref = PTR(lp, OFF_PLAYER_SKIN), *skin = readable(ref, 16) ? PTR(ref, 0) : 0;
    if (!readable(skin, 0x1F0)) return 0;
    uint32_t w = U32(skin, SKIN_WIDTH), h = U32(skin, SKIN_HEIGHT);
    if (U32(skin, SKIN_FORMAT) != 4 || w != h || (w != 64 && w != 128) || U64(skin, SKIN_BYTES) != (uint64_t)w * h * 4 || !readable(PTR(skin, SKIN_PIXELS), w * h * 4) || U8(skin, SKIN_MADE_OF_PARTS)) return 0;
    *side = w;
    return skin;
}
/* What a skin looks like in the game has a name: "minecraft:player.0." and that of the skin. It exists only a moment after the skin is made ready; you
 * put on what does not exist yet, and would be drawn purple for good if nobody told you when it is there. The game asks for it in the same way. */
typedef struct { const char *at; uint64_t none, size, cap; uint8_t kind, pad[7]; } LookText;
typedef struct { uint64_t number; LookText text; uint64_t last; } LookName;
static int room_look(void *ci, const char *id, uint64_t n, char *out, int cap) {
    typedef uint8_t (*number_fn)(void *);
    uint32_t number = ROOMY(VT_CI_NUMBER);
    if (n + 40 > (uint64_t)cap || !readable(*(void **)ci, number + 8)) return 0;
    int at = append(out, 0, cap, "minecraft:player.");
    at = append_int(out, at, cap, (*(number_fn *)(*(uint8_t **)ci + number))(ci));
    at = append(out, at, cap, ".");
    for (uint64_t i = 0; i < n; i++) out[at++] = id[i];
    out[at] = 0;
    return at;
}
static void room_tell(uint8_t *lp, const char *look, int n, uint32_t copy, uint32_t tell) {
    typedef void (*copy_fn)(void *, const void *);
    typedef void (*tell_fn)(void *, void *);
    LookText from = {look, 0, (uint64_t)n, (uint64_t)n, 0, {0}};
    LookName name;
    memset(&name, 0, sizeof name);
    name.number = 0xCBF29CE484222325ull;
    for (int i = 0; i < n; i++) name.number = name.number * 0x100000001B3ull ^ (uint8_t)look[i];
    ((copy_fn)(game_base() + copy))(&name.text, &from);
    ((tell_fn)(game_base() + tell))(&name, lp);
}
/* What is ready to be drawn is found by the name of its skin, and keeps hold of the skin itself. Painting and renaming that skin would hand the
 * new name to the old one, whose picture is there already: the new picture is never sent to the graphics card, and you are purple. So the old one
 * gets an empty skin that has the old name. The game then makes a new one for you, and throws the old one away by itself.
 * Gives the name the game is to let go of, or 0 when that is not possible. */
static uint8_t *room_part(uint8_t *ci, uint8_t *skin, const char *id, uint64_t n, uint32_t copy) {
    typedef void *(*create_fn)(Shared *, int);
    typedef void (*copy_fn)(void *, const void *);
    uint8_t *mc = PTR(ci, OFF_CI_MINECRAFT), *reg = readable(mc, OFF_MC_REGISTRY + 8) ? PTR(mc, OFF_MC_REGISTRY) : 0, *list = reg ? pool(reg + 0x30, MC_CLIENT_SKIN) : 0;
    if (!list) return 0;
    uint32_t *ids = (uint32_t *)PTR(list, 0x20);
    uint8_t **pages = (uint8_t **)PTR(list, 0x50), *empty = 0;
    int count = (int)(((uint32_t *)PTR(list, 0x28)) - ids);
    Shared packet = {0, 0};
    for (int i = 0; i < count && i < 4096; i++) {
        uint8_t *e = ids[i] > 0xFFFBFFFFu ? 0 : pages[i >> 7] + (uint32_t)(i & 127) * CLIENT_SKIN_SIZE;
        if (!e || PTR(e, 0x50) != skin) continue;
        if (!packet.ptr) {
            LookText from = {id, 0, n, n < 16 ? 16 : n, 0, {0}};
            ((create_fn)(game_base() + MC_CREATE_PACKET))(&packet, PACKET_SKIN);      /* it comes with an empty skin */
            empty = readable(packet.ptr, 0x98) ? PTR(packet.ptr, 0x40) : 0;
            if (!readable(empty, 0x1F0) || !readable(PTR(packet.ptr, 0x48), 16) || U64(empty, 0x30) || U64(empty, 0x38) != 15 || U64(empty, 0x58) != 15) { give_back(packet.ctrl); return 0; }
            ((copy_fn)(game_base() + copy))(empty + 0x20, &from);
        }
        uint8_t *owner = PTR(packet.ptr, 0x48), *old = PTR(e, 0x58);
        __atomic_add_fetch((int32_t *)(owner + 8), 1, __ATOMIC_ACQ_REL);
        PTR(e, 0x50) = empty; PTR(e, 0x58) = owner;
        give_back(old);
    }
    give_back(packet.ctrl);
    return (empty ? empty : skin) + 0x20;
}
/* Once a tick: is the one on that should be? */
static void room_skin_tick(uint8_t *lp) {
    typedef uint8_t *(*holder_fn)(void *);
    typedef void (*one_fn)(void *);
    typedef void (*drop_fn)(void *, void *);
    typedef void (*make_fn)(void *, void *, void *, void *, void *, uint8_t, void *);
    typedef void (*wear_fn)(void *, void *, void *);
    typedef void *(*new_fn)(uint64_t);
    uint32_t drop = ROOMY(MC_SKIN_DROP), make = ROOMY(MC_SKIN_MAKE), wear = ROOMY(MC_SKIN_WEAR), copy = ROOMY(MC_NAME_COPY), tell = ROOMY(MC_LOOK_TELL), side, body = ROOMY(VT_BODY);
    uint8_t *ref = PTR(lp, OFF_PLAYER_SKIN), *skin = drop && make && wear && copy && tell && body ? room_mine(lp, &side) : 0, *ci = PTR(dll_base(), RVA_CLIENT_INSTANCE);
    if (g_lr.given_to != lp) { g_lr.given_to = lp; g_lr.given[0] = 0; g_lr.given_wait = 60; g_lr.given_ref = 0; g_lr.mark[0] = g_lr.to_share = 0; g_lr.again = 0; g_me_other = 0; }      /* another world: the game gave you your own again */
    if (g_lr.given_wait > 0) { g_lr.given_wait--; return; }
    if (!skin || !readable(ci, 8)) return;
    uint64_t n, full;
    char *id = tag_text(skin + 0x20, &n), *whole = tag_text(skin, &full);
    int reset = 0;
    if (text_is(g_lr.skin, g_lr.given)) {
        /* servers put the one on again that you came with, when they send you elsewhere. Another one you chose yourself in the Dressing Room: it stays */
        if (!g_lr.skin[0] || !id || room_ours(skin) || n != length(g_lr.first) || !text_is(id, g_lr.first)) return;
        reset = 1;
    }
    g_lr.given_wait = 10;
    room_skins_read();
    const RoomSkin *s = g_lr.skin[0] ? room_skin(g_lr.skin) : 0;
    uint32_t size = side * side * 4;
    if (!id || (g_lr.skin[0] && !s)) { for (int i = 0; i < 64; i++) g_lr.given[i] = g_lr.skin[i]; return; }      /* not there any more: leave it */
    if (!room_ours(skin)) {         /* the one the game gave you, or you chose in the Dressing Room: kept */
        if (g_lr.own_size < size) { g_lr.own = CALL(new_fn, RVA_OPERATOR_NEW)(size); g_lr.own_size = g_lr.own ? size : 0; }
        if (!g_lr.own) return;
        memcpy(g_lr.own, PTR(skin, SKIN_PIXELS), size);
        g_lr.first[0] = 0;
        if (n < sizeof g_lr.first) { for (uint64_t i = 0; i < n; i++) g_lr.first[i] = id[i]; g_lr.first[n] = 0; }
    }
    uint8_t *holder = (*(holder_fn *)(*(uint8_t **)lp + body))(lp), *cape = PTR(lp, OFF_PLAYER_CAPE);
    char look[256];
    if (!readable(holder, 8) || !room_look(ci, id, n, look, sizeof look)) return;
    uint8_t *old = room_part(ci, skin, id, n, copy);
    if (!old) { for (int i = 0; i < 64; i++) g_lr.given[i] = g_lr.skin[i]; lk_log("skin: what is drawn of yours was not found", 0, 0, 0); return; }      /* better the old one than purple */
    g_lr.given_ref = skin;
    ((drop_fn)(game_base() + drop))(ci, old);
    const char *shape = str_at(skin + SKIN_SHAPE, 128, &full);
    int slim = shape && contains(shape, full, "slim", 4);
    if (s) room_paint(PTR(skin, SKIN_PIXELS), side, slim, s); else memcpy(PTR(skin, SKIN_PIXELS), g_lr.own, size);
    uint32_t turn = (uint32_t)(g_lk.now / 50) * 31u + (uint32_t)++g_lr.given_turn;      /* another name: or the game, yours and everybody else's, finds the old picture again */
    int letters = n > 12 ? 6 : 1;
    for (int i = 0; i < letters; i++, turn /= 26) g_lr.mark[i] = (char)('a' + turn % 26);
    g_lr.mark[letters] = 0;
    for (int i = 0; i < letters; i++) id[n - (uint64_t)(letters - i)] = g_lr.mark[i];
    if (whole && tag_text(skin, &full) && full >= (uint64_t)letters) for (int i = 0; i < letters; i++) whole[full - (uint64_t)(letters - i)] = g_lr.mark[i];
    if (readable(cape, 8) && readable(*(void **)cape, 0x30)) (*(one_fn *)(*(uint8_t **)cape + 0x28))(cape);
    WHO->bones = WHO->body = 0; WHO->count = 0;              /* its bones are made anew as well */
    for (int i = 0; i < LB_COUNT; i++) WHO->did[i] = 0;
    void *nothing[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    room_tell(lp, look, room_look(ci, id, n, look, sizeof look), copy, tell);      /* by its new name, and before it is made */
    ((make_fn)(game_base() + make))(ci, holder, ref, skin + SKIN_FORMAT, U64(skin, SKIN_BYTES + 0x30) ? skin + SKIN_FORMAT + 0x30 : 0, 0, nothing);
    ((wear_fn)(game_base() + wear))(ci, lp, ref);
    for (int i = 0; i < 64; i++) g_lr.given[i] = g_lr.skin[i];
    g_me_other = g_lr.skin[0] != 0;
    g_lr.given_at = g_lk.now;
    g_lr.to_share = !reset || (g_lk.now - g_lr.shared_at > 10000 && g_lr.again < 3);      /* a server that answers in this way each time is not asked for ever */
    if (reset) g_lr.again++;
    g_lk.skin = 0;
    lk_log("skin: another one is on, number ", g_lr.given_turn, 0, 0);
}

/* ---- what you picked, to the file --------------------------------------------------------------------------------------------------- */

static int room_line(char *out, int at, int cap, const char *what, int number, const char *value) {
    at = append(out, at, cap, what);
    if (number >= 0) at = append_int(out, at, cap, number);
    at = append(out, at, cap, " "); at = append(out, at, cap, value);
    return append(out, at, cap, "\n");
}
static void room_save(void) {
    static char out[2048];
    static const char kinds[] = "wings\0head\0back\0tail\0aura\0pet\0face\0hands\0feet\0";
    int at = append(out, 0, sizeof out, "YORUNE LOCKER 1\nkey ");
    at = append_int(out, at, sizeof out, g_lk.key); at = append(out, at, sizeof out, "\ncamera "); at = append_int(out, at, sizeof out, g_lk.camera); at = append(out, at, sizeof out, "\n");
    for (int i = 0; i < WHEEL_SLOTS; i++) if (g_lk.slot[i] >= 0) at = room_line(out, at, sizeof out, "emote", i + 1, LK_EMOTE(g_lk.slot[i])->name);
    const char *w = kinds;
    for (int i = 0; i < LK_WORN; i++, w += length(w) + 1) if (WHO->worn[i] >= 0) at = room_line(out, at, sizeof out, w, -1, LK_MODEL(WHO->worn[i])->name);
    if (WHO->walk >= 0) at = room_line(out, at, sizeof out, "walk", -1, LK_WALK(WHO->walk)->name);
    if (g_lr.skin[0]) at = room_line(out, at, sizeof out, "skin", -1, g_lr.skin);
    if (!g_lr.share) at = append(out, at, sizeof out, "share 0\n");
    file_put("\\Yorune\\locker.txt", out, at, 0);
    g_lk.next_read = g_lk.now + 1500;
}

/* ---- the page ------------------------------------------------------------------------------------------------------------------------- */

static int room_in(float x, float y, float x0, float y0, float x1, float y1) { return x >= x0 && x < x1 && y >= y0 && y < y1; }
static void room_word(float x, float y, float most, const char *s, float size, Color c, int middle) {
    float w = text_width(s, size);
    if (w > most && w > 0.0f) { size *= most / w; w = most; }
    text(middle ? x - w * 0.5f : x, y, s, size, c);
}
static int room_count(int part) {
    if (part == ROOM_EMOTES) return LK_COUNT(1);
    if (part == ROOM_SKINS) return g_lr.skins_n + 1;
    if (part == ROOM_MOVES) return LK_COUNT(2);
    int n = 0;
    for (int i = 0; i < LK_COUNT(0); i++) n += LK_MODEL(i)->kind == part - ROOM_WORN;
    return n;
}
static int room_model(int part, int nth) {
    for (int i = 0; i < LK_COUNT(0); i++) if (LK_MODEL(i)->kind == part - ROOM_WORN && nth-- == 0) return i;
    return -1;
}
static const char *room_name(int part, int i) {
    if (part == ROOM_EMOTES) return LK_EMOTE(i)->name;
    if (part == ROOM_SKINS) return i ? g_lr.skins->skin[i - 1].name : "From the game";
    if (part == ROOM_MOVES) return LK_WALK(i)->name;
    int m = room_model(part, i);
    return m < 0 ? "" : LK_MODEL(m)->name;
}
static int room_slot_of(int emote) { for (int i = 0; i < WHEEL_SLOTS; i++) if (g_lk.slot[i] == emote) return i; return -1; }
static int room_is_on(int part, int i) {
    if (part == ROOM_EMOTES) return room_slot_of(i) >= 0;
    if (part == ROOM_SKINS) return i ? text_is(g_lr.skin, g_lr.skins->skin[i - 1].name) : !g_lr.skin[0];
    if (part == ROOM_MOVES) return WHO->walk == i;
    return WHO->worn[part - ROOM_WORN] >= 0 && WHO->worn[part - ROOM_WORN] == room_model(part, i);
}
static void room_pick(int part, int i) {
    if (part == ROOM_EMOTES) {
        int old = room_slot_of(i);
        int8_t here = g_lk.slot[g_lr.slot];
        if (old == g_lr.slot) g_lk.slot[old] = -1;            /* once more: off the wheel */
        else {
            g_lk.slot[g_lr.slot] = (int8_t)i;
            if (old >= 0) g_lk.slot[old] = here;
            g_lr.slot = (g_lr.slot + 1) % WHEEL_SLOTS;
        }
        g_lr.shown = i; g_lr.since = g_lk.clock;
    } else if (part == ROOM_SKINS) {
        const char *name = i ? g_lr.skins->skin[i - 1].name : "";
        int at = 0;
        for (; at < 63 && name[at]; at++) g_lr.skin[at] = name[at];
        g_lr.skin[at] = 0;
        if (g_lr.given_wait > 2) g_lr.given_wait = 2;
    } else if (part == ROOM_MOVES) WHO->walk = (int8_t)(WHO->walk == i ? -1 : i);
    else { int m = room_model(part, i); WHO->worn[part - ROOM_WORN] = (int8_t)(WHO->worn[part - ROOM_WORN] == m ? -1 : m); }
    room_save();
}
static void room_stand(float *pose) { for (int i = 0; i < 24; i++) pose[i] = 0.0f; pose[14] = 5.0f; pose[17] = 5.0f; }

/* What a tile shows. The mouse over it: then it moves. */
static void room_tile(int part, int i, float x0, float y0, float x1, float y1, int over, float a) {
    float pose[24], x = (x0 + x1) * 0.5f, t = over ? g_lk.clock : 0.3f;
    Mat view, bone[6];
    room_stand(pose);
    if (part == ROOM_EMOTES || part == ROOM_MOVES) {
        const LClip *c = part == ROOM_EMOTES ? &LK_EMOTE(i)->clip : &LK_WALK(i)->clip[1];
        lk_pose(c, over ? g_lk.clock : (float)c->length * (float)c->best * 0.0001f, pose);
        lk_figure(x, y1 - (y1 - y0) * 0.06f, (y1 - y0) / 36.0f, part == ROOM_EMOTES ? 22.0f : 40.0f, pose, a);
        return;
    }
    flat_start();
    if (part == ROOM_SKINS) {
        uint8_t *skin = g_lk.skin, slim = g_lk.slim; uint32_t w = g_lk.skin_w, h = g_lk.skin_h;
        if (i) { g_lk.skin = g_lr.skins->skin[i - 1].px; g_lk.skin_w = g_lk.skin_h = SKIN_SIDE; g_lk.slim = g_lr.skins->skin[i - 1].slim != 0; }
        else if (g_lr.given[0] && g_lr.own) g_lk.skin = g_lr.own;
        flat_from(8.0f, over ? 24.0f + 22.0f * lk_sine(g_lk.clock * 2.0f) : 24.0f, &view);
        lk_bones_of(&view, pose, bone);
        flat_body(bone, 2);
        g_lk.skin = skin; g_lk.slim = slim; g_lk.skin_w = w; g_lk.skin_h = h;
        flat_draw(x, y1 - (y1 - y0) * 0.05f, (y1 - y0) / 35.0f, a);
        g_lk.flat = 0;
        return;
    }
    const LModel *m = LK_MODEL(room_model(part, i));
    int behind = part == ROOM_WORN || part == ROOM_WORN + 2 || part == ROOM_WORN + 3;
    flat_from(10.0f, (behind ? 158.0f : 28.0f) + (over ? 20.0f * lk_sine(g_lk.clock * 2.0f) : 0.0f), &view);
    lk_bones_of(&view, pose, bone);
    flat_worn(m, &view, bone, t);
    flat_fit(x0, y0, x1, y1, a);
    g_lk.flat = 0;
}
/* You, with everything on. */
static void room_mirror(float x0, float y0, float x1, float y1, float a) {
    float pose[24], t = g_lk.clock - g_lr.since, yaw = 22.0f + 16.0f * lk_sine(g_lk.clock * 0.7f);
    int part = g_lr.part, over = g_lr.over, emote = part == ROOM_EMOTES ? over >= 0 ? over : g_lr.shown : -1, walk = part == ROOM_MOVES && over >= 0 ? over : WHO->walk;
    Mat view, bone[6];
    room_stand(pose);
    if (emote >= 0) lk_pose(&LK_EMOTE(emote)->clip, over >= 0 ? g_lk.clock : t, pose);
    else if (walk >= 0) lk_pose(&LK_WALK(walk)->clip[part == ROOM_MOVES], g_lk.clock, pose);
    if (part == ROOM_WORN || part == ROOM_WORN + 2 || part == ROOM_WORN + 3) yaw += 136.0f;
    uint8_t *skin = g_lk.skin, slim = g_lk.slim; uint32_t w = g_lk.skin_w, h = g_lk.skin_h;
    if (part == ROOM_SKINS && over > 0) { g_lk.skin = g_lr.skins->skin[over - 1].px; g_lk.skin_w = g_lk.skin_h = SKIN_SIDE; g_lk.slim = g_lr.skins->skin[over - 1].slim != 0; }
    flat_start();
    flat_from(8.0f, yaw, &view);
    lk_bones_of(&view, pose, bone);
    flat_body(bone, 1);
    g_lk.skin = skin; g_lk.slim = slim; g_lk.skin_w = w; g_lk.skin_h = h;
    for (int i = 0; i < LK_WORN; i++) {
        int m = part == ROOM_WORN + i && over >= 0 ? room_model(part, over) : WHO->worn[i];
        if (m >= 0) flat_worn(LK_MODEL(m), &view, bone, g_lk.clock);
    }
    /* so far to each side things reach, in pixels of the skin */
    static const uint8_t reach[LK_WORN] = {31, 0, 20, 20, 21, 25, 0, 0, 0};
    float side = 17.0f;
    for (int i = 0; i < LK_WORN; i++) if ((WHO->worn[i] >= 0 || (part == ROOM_WORN + i && over >= 0)) && (float)reach[i] > side) side = (float)reach[i];
    float unit = (y1 - y0) / 46.0f, wide = (x1 - x0) * 0.5f / side;
    if (wide < unit) unit = wide;
    flat_draw((x0 + x1) * 0.5f, (y0 + y1) * 0.5f + 17.5f * unit, unit, a);
    g_lk.flat = 0;
}

static int room_key(void) {                                  /* a key that was pressed while asking for one */
    const uint8_t *keys = dll_base() + RVA_KEYS_DOWN;
    static const uint8_t no[] = {27, 'W', 'A', 'S', 'D', 'E', 'T', 32, 13, 16, 17};
    for (int k = 8; k < 224; k++) {
        if (!keys[k]) continue;
        for (unsigned i = 0; i < sizeof no; i++) if (no[i] == k) return 0;
        return k;
    }
    return 0;
}
static void room_button(float x0, float y0, float x1, float y1, int on, int over) {
    rect(x0 - 1.0f, y0 - 1.0f, x1 + 1.0f, y1 + 1.0f, INK);
    rect(x0, y0, x1, y1, on ? RED : over ? (Color){1.0f, 0.985f, 0.95f, 1.0f} : (Color){0.90f, 0.87f, 0.81f, 1.0f});
}
static const char *room_key_name(char *out) {
    int at = append(out, 0, 24, "Key: "), k = g_lk.key;
    if (g_lr.asking) return "Press a key";
    if ((k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9')) { out[at] = (char)k; out[at + 1] = 0; }
    else if (k >= 0x70 && k <= 0x87) { at = append(out, at, 24, "F"); append_int(out, at, 24, k - 0x6F); }
    else { at = append(out, at, 24, "#"); append_int(out, at, 24, k); }
    return out;
}

/* The whole page. `mx`, `my`: the cursor. Gives 1 when it is to be shut, 2 for back to the wheel. */
static int room_draw(uint8_t *lp, float w, float h, float mx, float my) {
    if (!lk_room()) return 1;
    lk_skin_find(lp);
    room_skins_read();
    int click = left_down(), clicked = click && !g_lr.was_left, turn = right_held(), turned = turn && !g_lr.was_right, answer = 0;
    g_lr.was_left = (uint8_t)click; g_lr.was_right = (uint8_t)turn;
    g_lk.grow = between(g_lk.grow + g_lk.dt * 8.0f, 0.0f, 1.0f);
    float e = lk_ease(g_lk.grow), W = between(w - 14.0f, 120.0f, 620.0f), H = between(h - 12.0f, 90.0f, 340.0f), x0 = (w - W) * 0.5f, y0 = (h - H) * 0.5f + (1.0f - e) * 8.0f, x1 = x0 + W, y1 = y0 + H;
    float line = text_height(0.8f), head = text_height(1.15f) + 7.0f, left = between(W * 0.15f, 46.0f, 78.0f), right = between(W * 0.27f, 70.0f, 165.0f);
    int part = g_lr.part, n = room_count(part), emotes = part == ROOM_EMOTES, skins = part == ROOM_SKINS;
    /* the tiles */
    float gx0 = x0 + left + 10.0f, gx1 = x1 - right - 10.0f, strip = emotes ? between(H * 0.20f, 34.0f, 62.0f) : skins ? line + 10.0f : 0.0f, gy0 = y0 + head + 5.0f + strip, gy1 = y1 - 8.0f, gap = 4.0f;
    int across = (int)((gx1 - gx0 + gap) / 62.0f);
    if (across < 2) across = 2;
    float tw = (gx1 - gx0 - gap * (float)(across - 1)) / (float)across, name_h = text_height(0.62f) + 2.0f, th = tw * 0.86f + name_h;
    int rows = (int)((gy1 - gy0 + gap) / (th + gap)), all = (n + across - 1) / across;
    if (rows < 1) rows = 1;
    th = (gy1 - gy0 - gap * (float)(rows - 1)) / (float)rows;
    for (; g_lk.scroll; ) { int by = g_lk.scroll > 0 ? 1 : -1; g_lk.scroll -= by; g_lr.top += by; }
    if (g_lr.top > all - rows) g_lr.top = all - rows;
    if (g_lr.top < 0) g_lr.top = 0;
    int over = -1;
    if (room_in(mx, my, gx0, gy0, gx1, gy1)) {
        int c = (int)((mx - gx0) / (tw + gap)), r = (int)((my - gy0) / (th + gap)), i = (g_lr.top + r) * across + c;
        if (c < across && r < rows && i < n && mx < gx0 + (float)c * (tw + gap) + tw && my < gy0 + (float)r * (th + gap) + th) over = i;
    }
    g_lr.over = over;
    Color ink_ = INK, dim = INK, paper = PAPER;
    dim.a = 0.45f * e; ink_.a = e; paper.a = e;
    draw_begin();
    rect(0, 0, w, h, dim);
    rect(x0 - 2.0f, y0 - 2.0f, x1 + 2.0f, y1 + 2.0f, ink_);
    rect(x0, y0, x1, y1, paper);
    rect(x0, y0 + head, x1, y0 + head + 1.0f, ink_);
    /* the way out, and back to the wheel */
    float bx1 = x1 - 5.0f, bx0 = bx1 - head + 9.0f, by0 = y0 + 4.5f, by1 = y0 + head - 4.5f, ww = text_width("Emote wheel", 0.72f) + 12.0f, wx1 = bx0 - 6.0f, wx0 = wx1 - ww;
    int on_x = room_in(mx, my, bx0, by0, bx1, by1), on_w = room_in(mx, my, wx0, by0, wx1, by1);
    room_button(bx0, by0, bx1, by1, on_x, on_x); room_button(wx0, by0, wx1, by1, 0, on_w);
    float cx = (bx0 + bx1) * 0.5f, cy = (by0 + by1) * 0.5f, half = (by1 - by0) * 0.25f;
    for (int i = 0; i < 2; i++) { float s = i ? 1.0f : -1.0f; tri(cx - half - 0.7f, cy - s * half, cx - half + 0.7f, cy - s * half - s * 0.7f, cx + half + 0.7f, cy + s * half, on_x ? PAPER : INK); tri(cx - half - 0.7f, cy - s * half, cx + half + 0.7f, cy + s * half, cx + half - 0.7f, cy + s * half + s * 0.7f, on_x ? PAPER : INK); }
    if (clicked && on_x) answer = 1;
    if (clicked && on_w) answer = 2;
    /* the parts */
    float ph = (y1 - y0 - head - 10.0f) / (float)ROOM_PARTS;
    if (ph > 22.0f) ph = 22.0f;
    for (int i = 0; i < ROOM_PARTS; i++) {
        float py = y0 + head + 6.0f + (float)i * ph;
        int hot = room_in(mx, my, x0 + 5.0f, py, x0 + 5.0f + left, py + ph - 2.0f);
        room_button(x0 + 6.0f, py, x0 + 4.0f + left, py + ph - 3.0f, ROOM[i].part == part, hot);
        if (hot && clicked && ROOM[i].part != part) { g_lr.part = ROOM[i].part; g_lr.top = 0; g_lr.over = -1; g_lr.shown = -1; g_lr.asking = 0; }
    }
    /* the places on the wheel, its key and its camera */
    float sw = (gx1 - gx0 - gap * 7.0f) / 8.0f, sh = (strip - 8.0f - line - 3.0f) * 0.5f, oy = y0 + head + 5.0f, ky = oy + strip - line - 6.0f;
    if (emotes) {
        for (int i = 0; i < WHEEL_SLOTS; i++) {
            float sx = gx0 + (float)(i % 8) * (sw + gap), sy = oy + (float)(i / 8) * (sh + 3.0f);
            int hot = room_in(mx, my, sx, sy, sx + sw, sy + sh);
            room_button(sx, sy, sx + sw, sy + sh, i == g_lr.slot, hot);
            if (hot && clicked) { g_lr.slot = i; if (g_lk.slot[i] >= 0) { g_lr.shown = g_lk.slot[i]; g_lr.since = g_lk.clock; } }
            if (hot && turned && g_lk.slot[i] >= 0) { g_lk.slot[i] = -1; room_save(); }
        }
        float mid = (gx0 + gx1) * 0.5f;
        int a = room_in(mx, my, gx0, ky, mid - 2.0f, ky + line + 3.0f), b = room_in(mx, my, mid + 2.0f, ky, gx1, ky + line + 3.0f);
        room_button(gx0, ky, mid - 2.0f, ky + line + 3.0f, g_lr.asking, a); room_button(mid + 2.0f, ky, gx1, ky + line + 3.0f, 0, b);
        if (a && clicked) g_lr.asking = !g_lr.asking;
        if (b && clicked) { g_lk.camera = (uint8_t)((g_lk.camera + 1) % 3); room_save(); }
        if (g_lr.asking) { int k = room_key(); if (k && k != g_lk.key) { g_lk.key = (uint8_t)k; g_lk.was_down = 1; g_lr.asking = 0; room_save(); } }
    }
    if (skins) {
        int a = room_in(mx, my, gx0, oy, gx1, oy + line + 4.0f);
        room_button(gx0, oy, gx1, oy + line + 4.0f, 0, a);
        if (a && clicked) { g_lr.share = !g_lr.share; if (g_lr.share && g_lr.given[0]) g_lr.to_share = 1; room_save(); }
    }
    /* the big picture */
    float vx0 = x1 - right - 1.0f, vx1 = x1 - 6.0f, vy0 = y0 + head + 6.0f, vy1 = y1 - 7.0f, foot = line * 2.0f + 8.0f;
    room_button(vx0, vy0, vx1, vy1, 0, 0);
    rect(vx0, vy1 - foot, vx1, vy1 - foot + 1.0f, ink_);
    /* how far down the list is */
    if (all > rows) { float tall = (gy1 - gy0) * (float)rows / (float)all, at = gy0 + (gy1 - gy0 - tall) * (float)g_lr.top / (float)(all - rows); rect(gx1 + 2.5f, gy0, gx1 + 4.5f, gy1, (Color){0.1f, 0.09f, 0.1f, 0.18f}); rect(gx1 + 2.5f, at, gx1 + 4.5f, at + tall, ink_); }
    for (int i = g_lr.top * across; i < n && i < (g_lr.top + rows) * across; i++) {
        float tx = gx0 + (float)(i % across) * (tw + gap), ty = gy0 + (float)(i / across - g_lr.top) * (th + gap);
        room_button(tx + 1.0f, ty + 1.0f, tx + tw - 1.0f, ty + th - 1.0f, room_is_on(part, i), i == over);
    }
    draw_end();
    for (int i = g_lr.top * across; i < n && i < (g_lr.top + rows) * across; i++) {
        float tx = gx0 + (float)(i % across) * (tw + gap), ty = gy0 + (float)(i / across - g_lr.top) * (th + gap);
        draw_begin();
        room_tile(part, i, tx + 4.0f, ty + 3.0f, tx + tw - 4.0f, ty + th - name_h - 2.0f, i == over, e);
        draw_end();
    }
    draw_begin();
    room_mirror(vx0 + 3.0f, vy0 + 3.0f, vx1 - 3.0f, vy1 - foot - 1.0f, e);
    draw_end();
    /* the words come last: they lie on top */
    text(x0 + 9.0f, y0 + 3.5f, "Locker", 1.15f, INK);
    room_word((wx0 + wx1) * 0.5f, (by0 + by1) * 0.5f - text_height(0.72f) * 0.5f, ww, "Emote wheel", 0.72f, INK, 1);
    for (int i = 0; i < ROOM_PARTS; i++) room_word(x0 + 5.0f + left * 0.5f, y0 + head + 6.0f + (float)i * ph + (ph - 3.0f - text_height(0.78f)) * 0.5f, left - 8.0f, ROOM[i].name, 0.78f, ROOM[i].part == part ? PAPER : INK, 1);
    for (int i = g_lr.top * across; i < n && i < (g_lr.top + rows) * across; i++) {
        float tx = gx0 + (float)(i % across) * (tw + gap), ty = gy0 + (float)(i / across - g_lr.top) * (th + gap);
        room_word(tx + tw * 0.5f, ty + th - name_h - 0.5f, tw - 8.0f, room_name(part, i), 0.62f, room_is_on(part, i) ? PAPER : INK, 1);
    }
    if (emotes) {
        char key[24];
        for (int i = 0; i < WHEEL_SLOTS; i++) {
            float sx = gx0 + (float)(i % 8) * (sw + gap), sy = oy + (float)(i / 8) * (sh + 3.0f);
            room_word(sx + sw * 0.5f, sy + (sh - text_height(0.52f)) * 0.5f, sw - 4.0f, g_lk.slot[i] >= 0 ? LK_EMOTE(g_lk.slot[i])->name : "-", 0.52f, i == g_lr.slot ? PAPER : INK, 1);
        }
        static const char cams[3][24] = {"Camera: as it is", "Camera: from the front", "Camera: from behind"};
        room_word((gx0 * 3.0f + gx1) * 0.25f, ky + 1.5f, (gx1 - gx0) * 0.5f - 8.0f, room_key_name(key), 0.72f, g_lr.asking ? PAPER : INK, 1);
        room_word((gx0 + gx1 * 3.0f) * 0.25f, ky + 1.5f, (gx1 - gx0) * 0.5f - 8.0f, cams[g_lk.camera % 3], 0.72f, INK, 1);
    }
    if (skins) room_word((gx0 + gx1) * 0.5f, oy + 2.0f, gx1 - gx0 - 10.0f, g_lr.share ? "Who sees it: everybody in the game" : "Who sees it: only you, from your next skin on", 0.72f, INK, 1);
    uint32_t side;
    const char *about, *what;
    if (over >= 0) { about = room_name(part, over); what = emotes ? "Click: put it on the wheel" : room_is_on(part, over) && part != ROOM_SKINS ? "Click: take it off" : "Click: put it on"; }
    else if (part == ROOM_SKINS) { about = "Your skins"; what = !room_mine(lp, &side) ? "Yours is made of parts: cannot change" : g_lr.skins_n ? g_lr.share ? "Everybody here sees it" : "Only you see it" : "Add some in the launcher"; }
    else if (emotes) { about = g_lr.shown >= 0 ? LK_EMOTE(g_lr.shown)->name : "Your wheel"; what = "Pick a place, then an emote"; }
    else { about = "You"; what = g_lr.share ? "Players with Yorune see it too" : "Only you see all this"; }
    room_word((vx0 + vx1) * 0.5f, vy1 - foot + 3.0f, vx1 - vx0 - 8.0f, about, 0.9f, INK, 1);
    room_word((vx0 + vx1) * 0.5f, vy1 - foot + 5.0f + line, vx1 - vx0 - 8.0f, what, 0.62f, GREY, 1);
    flush();
    if (clicked && over >= 0) room_pick(part, over);
    return answer;
}
static void room_open(void) {
    g_lk.in_room = 1; g_lk.stays = 1; g_lk.grow = 0.0f; g_lk.scroll = 0;
    g_lr.was_left = g_lr.was_right = 1; g_lr.over = g_lr.shown = -1; g_lr.asking = 0; g_lr.skins_next = 0;
    lk_log("locker: open", 0, 0, 0);
}
