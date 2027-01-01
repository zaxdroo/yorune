/*
 * What the others have on, and telling them what you have on. Part of locker_26_71.h.
 *
 * Every skin has a name that no one ever sees. The game sends it along with the skin, the server keeps it and hands it to everybody, also to who
 * comes later. The last 27 letters of it say what is worn: "yrn", 16 letters (80 bits: nine things of 8 bits, the way to move, 3 bits that say how
 * it is written), 3 letters to check them, 5 that are always different. Who has no Yorune just sees the skin.
 */
#define TAG_LETTERS 27
#define TAG_KIND    1                                         /* how it is written */
#define MORE_MOST   16

typedef struct { LPerson p; uint32_t id; uint8_t there; } Other;
static Other g_more[MORE_MOST];
static struct { int64_t next_look, changed_at, since; uint32_t told, now; uint8_t *who, *skin; int n, again; } g_tell;

static int tag_letter(int v) { v &= 31; return v < 26 ? 'a' + v : '2' + v - 26; }
static int tag_value(char c) { return c >= 'a' && c <= 'z' ? c - 'a' : c >= '2' && c <= '7' ? c - '2' + 26 : -1; }
static uint32_t tag_check(const char *t) { uint32_t h = 0x9E3779B1u; for (int i = 0; i < 16; i++) h = (h ^ (uint8_t)t[i]) * 0x01000193u; return h ^ h >> 15; }
static void tag_write(char *t, const int8_t *worn, int walk, uint32_t turn) {
    uint8_t b[10];
    for (int i = 0; i < LK_WORN; i++) b[i] = (uint8_t)(worn[i] + 1);
    b[9] = (uint8_t)((walk + 1) | TAG_KIND << 5);
    t[0] = 'y'; t[1] = 'r'; t[2] = 'n';
    for (int i = 0; i < 16; i++) {
        int at = i * 5, v = b[at >> 3] >> (at & 7);
        if ((at & 7) > 3) v |= b[(at >> 3) + 1] << (8 - (at & 7));
        t[3 + i] = (char)tag_letter(v);
    }
    uint32_t h = tag_check(t + 3);
    for (int i = 0; i < 3; i++, h >>= 5) t[19 + i] = (char)tag_letter((int)h);
    for (int i = 0; i < 5; i++, turn >>= 5) t[22 + i] = (char)tag_letter((int)turn);
}
/* Anybody may write anything there: only what is surely ours counts, and only things there are. */
static int tag_read(const char *t, int8_t *worn, int8_t *walk) {
    uint8_t b[11];
    memset(b, 0, sizeof b);
    if (t[0] != 'y' || t[1] != 'r' || t[2] != 'n') return 0;
    for (int i = 0; i < 16; i++) {
        int v = tag_value(t[3 + i]), at = i * 5;
        if (v < 0) return 0;
        b[at >> 3] |= (uint8_t)(v << (at & 7));
        if ((at & 7) > 3) b[(at >> 3) + 1] |= (uint8_t)(v >> (8 - (at & 7)));
    }
    uint32_t h = tag_check(t + 3);
    for (int i = 0; i < 3; i++, h >>= 5) if (tag_value(t[19 + i]) != (int)(h & 31)) return 0;
    if (b[9] >> 5 != TAG_KIND) return 0;
    for (int i = 0; i < LK_WORN; i++) { int m = (int)b[i] - 1; worn[i] = (int8_t)(m >= 0 && m < LK_COUNT(0) && m < 127 && LK_MODEL(m)->kind == i ? m : -1); }
    int w = (b[9] & 31) - 1;
    *walk = (int8_t)(w < LK_COUNT(2) ? w : -1);
    return 1;
}
/* A text in the game: where it is and how long. */
static char *tag_text(uint8_t *s, uint64_t *n) {
    *n = U64(s, 0x10);
    uint64_t cap = U64(s, 0x18);
    char *t = cap > 15 ? (char *)PTR(s, 0) : (char *)s;
    return *n && *n <= cap && cap < 4096 && readable(t, *n + 1) ? t : 0;
}
static uint8_t *tag_skin(uint8_t *player) {
    uint8_t *ref = PTR(player, OFF_PLAYER_SKIN), *skin = readable(ref, 16) ? PTR(ref, 0) : 0;
    return readable(skin, 0x1F0) ? skin : 0;
}

/* Is that player still there? Its place in the game's list says so, without touching what may be gone. */
static int other_there(uint8_t *lp, const Other *o) {
    uint8_t **at = (uint8_t **)element(pool(PTR(lp, OFF_REGISTRY), MC_ACTOR_OWNERS), o->id, 8);
    return at && *at == o->p.who && !U8(o->p.who, OFF_REMOVED);
}
/* Once a second: who is here, and what do they have on? */
static void others_look(uint8_t *lp) {
    if (g_lk.now < g_tell.next_look) return;
    g_tell.next_look = g_lk.now + 1000;
    for (int i = 0; i < MORE_MOST; i++) g_more[i].there = 0;
    int n = everyone(lp, g_all, 512), shown = 0;
    for (int i = 0; i < n; i++) {
        uint8_t *who = g_all[i].actor, *skin;
        uint64_t len;
        int8_t worn[LK_WORN], walk;
        if (g_all[i].type != TYPE_PLAYER || who == lp || !readable(who, 0xB10) || !(skin = tag_skin(who))) continue;
        const char *id = tag_text(skin + 0x20, &len);
        if (!id || len < TAG_LETTERS || !tag_read(id + len - TAG_LETTERS, worn, &walk)) continue;
        Other *o = 0;
        for (int k = 0; k < MORE_MOST; k++) if (g_more[k].p.who == who && g_more[k].id == U32(who, OFF_ENTITY)) o = &g_more[k];
        for (int k = 0; k < MORE_MOST && !o; k++) if (!g_more[k].p.who) {
            o = &g_more[k];
            memset(o, 0, sizeof *o);
            o->p.who = who; o->p.light = 1.0f; o->id = U32(who, OFF_ENTITY);
        }
        if (!o) break;                                        /* sixteen are enough */
        for (int k = 0; k < LK_WORN; k++) o->p.worn[k] = worn[k];
        o->p.walk = walk; o->there = 1; shown++;
    }
    for (int i = 0; i < MORE_MOST; i++) if (!g_more[i].there) g_more[i].p.who = 0;
    if (shown != g_tell.n) { g_tell.n = shown; lk_log("others with an outfit: ", shown, 0, 0); }
}
/* Once a tick, like for yourself. */
static void others_tick(uint8_t *lp) {
    for (int i = 0; i < MORE_MOST; i++) if (g_more[i].p.who && other_there(lp, &g_more[i])) { g_lk_p = &g_more[i].p; lk_step_tick(g_lk_p->who, 0); }
    g_lk_p = 0;
}
/* The game turns somebody's bones into places. Is it one of them? */
static int others_place(uint8_t *list, uint64_t n) {
    for (int i = 0; i < MORE_MOST; i++) {
        LPerson *p = &g_more[i].p;
        if (!p->who || !p->bones || p->bones != list || (uint64_t)p->count != n) continue;
        g_lk_p = p;
        if (lk_body_of(list, p->count)) { lk_pose_body(p->who, list); p->drawn = 1; }
        g_lk_p = 0;
        return 1;
    }
    return 0;
}
/* After the world: what they have on. */
static void others_world(uint8_t *lp) {
    others_look(lp);
    for (int i = 0; i < MORE_MOST; i++) {
        Other *o = &g_more[i];
        if (!o->p.who) continue;
        if (!other_there(lp, o)) { o->p.who = 0; continue; }
        g_lk_p = &o->p;
        lk_moving();
        int drawn = o->p.drawn;
        o->p.drawn = 0;
        lk_find(o->p.who);
        if (drawn) lk_show(o->p.who, lp, 1, 0);
    }
    g_lk_p = 0;
}

/* Is this the one we put on? The server may send it back to us: then it is another copy of it. */
static int room_ours(uint8_t *skin) {
    uint64_t n, k = length(g_lr.mark);
    const char *id = tag_text(skin + 0x20, &n);
    int8_t worn[LK_WORN], walk;
    return id && ((k && ends(id, n, g_lr.mark)) || (n >= TAG_LETTERS && g_lr.given_ref && tag_read(id + n - TAG_LETTERS, worn, &walk)));
}
/* ---- telling them ------------------------------------------------------------------------------------------------------------------------- */

/* Sends your skin as it is, its name saying what you have on. Everybody with Yorune draws it. */
static int tell_send(uint8_t *lp, int outfit) {
    typedef void *(*create_fn)(Shared *, int);
    typedef void (*send_fn)(void *, void *);
    static const int8_t nothing[LK_WORN] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};
    uint8_t *ci = PTR(dll_base(), RVA_CLIENT_INSTANCE), *sender = readable(ci, 0x208) ? PTR(ci, OFF_CI_SENDER) : 0, *ref = PTR(lp, OFF_PLAYER_SKIN), *owner = readable(ref, 16) ? PTR(ref, 8) : 0, *skin = tag_skin(lp);
    uint8_t *me = element(pool(PTR(lp, OFF_REGISTRY), MC_USER_ID), U32(lp, OFF_ENTITY), USER_ID_SIZE);
    if (!readable(sender, 8) || !skin || !readable(owner, 16) || !me || (!U64(me, 0xB8) && !U64(me, 0xC0))) return 0;
    Shared packet = {0, 0};
    ((create_fn)(game_base() + MC_CREATE_PACKET))(&packet, PACKET_SKIN);
    int did = 0;
    if (readable(packet.ptr, 0x98)) {
        uint8_t *empty = PTR(packet.ptr, 0x48);               /* it comes with an empty skin */
        U64(packet.ptr, 0x30) = U64(me, 0xB8); U64(packet.ptr, 0x38) = U64(me, 0xC0);
        __atomic_add_fetch((int32_t *)(owner + 8), 1, __ATOMIC_ACQ_REL);
        PTR(packet.ptr, 0x40) = skin; PTR(packet.ptr, 0x48) = owner;
        give_back(empty);
        /* the names, only while it is being sent: the game finds the picture of yours by them */
        char was[2][TAG_LETTERS], *name[2];
        uint64_t n[2];
        static uint32_t turn;
        turn += 1 + (uint32_t)(g_lk.now / 50);
        for (int i = 0; i < 2; i++) {
            name[i] = tag_text(skin + 0x20 * i, &n[i]);
            if (!name[i] || n[i] < TAG_LETTERS + 1) { name[i] = 0; continue; }
            char *t = name[i] + n[i] - TAG_LETTERS;
            for (int k = 0; k < TAG_LETTERS; k++) was[i][k] = t[k];
            tag_write(t, outfit ? g_you.worn : nothing, outfit ? g_you.walk : -1, turn);
        }
        (*(send_fn **)sender)[0x20 / 8](sender, packet.ptr);
        for (int i = 0; i < 2; i++) if (name[i]) { char *t = name[i] + n[i] - TAG_LETTERS; for (int k = 0; k < TAG_LETTERS; k++) t[k] = was[i][k]; }
        did = 1;
        lk_log("told everybody in the game, outfit: ", name[1] ? outfit : -1, 0, 0);
    }
    give_back(packet.ctrl);
    return did;
}
/* Once a tick. They hear of it when you have left it alone for three seconds, and not more often than every ten: the game may write into the chat
 * that you changed your skin. */
static void tell_tick(uint8_t *lp) {
    if (g_tell.who != lp) { g_tell.who = lp; g_tell.skin = 0; g_tell.again = 0; g_tell.told = g_tell.now = 0; g_tell.changed_at = g_tell.since = g_lk.now; g_lr.shared_at = 0; }
    uint32_t outfit = (uint32_t)(g_you.walk + 1);
    for (int i = 0; i < LK_WORN; i++) outfit = outfit * 257u + (uint32_t)(g_you.worn[i] + 1);
    if (!g_lr.share) outfit = 0;                              /* kept to yourself: as if nothing were on */
    if (outfit != g_tell.now) { g_tell.now = outfit; g_tell.changed_at = g_lk.now; }
    int skin = g_lr.to_share && g_lr.share;
    uint8_t *on = tag_skin(lp);
    if (on != g_tell.skin) {                                  /* the server put your first one on again: nobody knows any more what you wear */
        if (g_tell.skin && on && g_tell.told && !room_ours(on) && g_lk.now - g_lr.shared_at > 10000 && g_tell.again < 3) { g_tell.again++; g_tell.told = 0; g_tell.changed_at = g_lk.now; }
        g_tell.skin = on;
    }
    if (!text_is(g_lr.skin, g_lr.given) && g_lk.now - g_tell.since < 9000) return;      /* your skin is about to be put on: both in one */
    if ((outfit == g_tell.told && !skin) || g_lk.in_room || g_lr.given_wait > 10 || g_lk.now - g_tell.changed_at < 3000 || (skin && g_lk.now - g_lr.given_at < 3000) || (g_lr.shared_at && g_lk.now - g_lr.shared_at < 10000)) return;
    g_lr.shared_at = g_lk.now; g_lr.to_share = 0;
    if (tell_send(lp, outfit != 0)) g_tell.told = outfit;
}
