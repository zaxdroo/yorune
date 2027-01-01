/*
 * LagSwitch: for a moment nothing you do reaches the server, then all of it arrives at once and in the right order. Others see
 * you standing still, then somewhere else. What the server sends to you comes in as always.
 * Everything the game sends goes through one function as finished bytes, together with the connection it is for. Yours are kept
 * there and let go there, right before the next thing you send: so it is always the game's own thread, and a connection that is
 * open at that moment. Nothing from an earlier world is ever touched. The server of a world on this computer uses the same
 * function: what it sends goes straight through.
 * Blink uses this too, without a time limit. Its own way copied the first 128 bytes of each movement packet, which are longer now.
 */
#define MC_SEND_BYTES        0x2B96420u  /* (network, whom to, packet, its bytes as a text) */
#define RVA_BLINK            0x3BABD8u   /* where the client keeps Blink, from the first packet on */
#define LS_SECONDS           0x60u
#define LS_PAUSE             0x64u
#define LS_REPEAT            0x68u
#define LS_GHOST             0x69u
#define LS_INFO              0x6Au
#define LAG_ROOM             0x80000u    /* 512 KB: minutes of walking */
#define LAG_ID               0xB0u
#define PACKET_LOGIN         0x01
#define PACKET_DISCONNECT    0x05
#define PACKET_SETTINGS      0xC1        /* the very first one to a new server */

typedef struct { uint32_t size, room; uint8_t packet[0x40]; } Waiting;       /* and then the bytes */
typedef void (*send_bytes_fn)(void *, void *, void *, const Str *);
static struct {
    uint8_t *module;
    send_bytes_fn send;
    uint8_t *mine;                                            /* the packet of yours that is on its way right now */
    uint64_t thread;
    uint8_t *buf;
    uint32_t used, count, sent;
    void *net;                                                /* your connection */
    uint8_t to[LAG_ID];
    int64_t since, next, told;
    uint8_t holding, over, blinking, ghost;
    float box[6];
} g_lag;

static uint64_t this_thread(void) {
    uint64_t id;
    __asm__ volatile("movq %%gs:0x48, %0" : "=r"(id));
    return id;
}

static int lag_is_on(uint8_t *m) {
    typedef uint8_t (*fn)(void *);
    return readable(m, 8) && (*(fn **)m)[0xC8 / 8](m);
}

static int lag_same(const uint8_t *to) {                   /* your connection */
    for (uint32_t i = 0; i < LAG_ID; i++) if (to[i] != g_lag.to[i]) return 0;
    return 1;
}

static int lag_packet_id(uint8_t *packet) {
    typedef int (*id_fn)(void *);
    return (*(id_fn **)packet)[1](packet);
}

static void lag_reset(void *self) { (void)self; g_lag.holding = g_lag.over = 0; g_lag.next = g_lag.told = 0; }      /* what waits goes out with the next packet */

/* Where the others see you. */
static void lag_mark(void) {
    uint8_t *lp = local_player();
    float *box = lp ? (float *)PTR(lp, OFF_BOX) : 0;
    g_lag.ghost = readable(box, 24) != 0;
    for (int i = 0; g_lag.ghost && i < 6; i++) g_lag.box[i] = box[i];
}

static void lag_end(int64_t now) {
    if (!g_lag.holding) return;
    g_lag.holding = 0;
    g_lag.told = now;
    g_lag.sent = g_lag.count;
    g_lag.next = now + (int64_t)(F32(g_lag.module, LS_PAUSE) * 1000.0f);
    if (!g_lag.blinking && !U8(g_lag.module, LS_REPEAT)) g_lag.over = 1;     /* once is enough: it switches itself off */
}

/* May this one wait? */
static int lag_holds(int id, int64_t now) {
    int blink = lag_is_on(PTR(dll_base(), RVA_BLINK)), on = blink || lag_is_on(g_lag.module);
    if (!on || !local_player()) { g_lag.holding = g_lag.over = 0; return 0; }
    if (id == PACKET_DISCONNECT || id == PACKET_LOGIN || id == PACKET_SETTINGS) { lag_end(now); return 0; }      /* leaving, or coming in */
    if (g_lag.holding && (blink != g_lag.blinking || now < g_lag.since)) g_lag.since = now;
    g_lag.blinking = blink != 0;
    if (!g_lag.holding) {
        if (!blink && (g_lag.over || now < g_lag.next)) return 0;
        g_lag.holding = 1;
        g_lag.since = now;
        lag_mark();
    }
    if (!blink && (float)(now - g_lag.since) >= F32(g_lag.module, LS_SECONDS) * 1000.0f) { lag_end(now); return 0; }
    return 1;
}

static int lag_keep(uint8_t *packet, const Str *data) {
    typedef void *(*new_fn)(uint64_t);
    if (!g_lag.buf && !(g_lag.buf = CALL(new_fn, RVA_OPERATOR_NEW)(LAG_ROOM))) return 0;
    if (data->size > LAG_ROOM) return 0;
    uint32_t room = (uint32_t)(sizeof(Waiting) + data->size + 1 + 15) & ~15u;
    if (room > LAG_ROOM - g_lag.used) return 0;
    Waiting *w = (Waiting *)(g_lag.buf + g_lag.used);
    const char *from = data->cap > 15 ? data->u.ptr : data->u.buf;
    memset(w, 0, sizeof *w);
    w->size = (uint32_t)data->size;
    w->room = room;
    memcpy(w->packet, packet, 0x30);                          /* how it is to be sent: that is all the game still asks it for */
    memcpy(w + 1, from, data->size);
    ((char *)(w + 1))[data->size] = 0;
    g_lag.used += room;
    g_lag.count++;
    return 1;
}

static void lag_let_go(void) {
    for (uint32_t at = 0; at < g_lag.used;) {
        Waiting *w = (Waiting *)(g_lag.buf + at);
        Str data;
        data.u.ptr = (const char *)(w + 1);
        data.size = w->size;
        data.cap = w->size | 15 | 16;                         /* more than 15: it is behind a pointer */
        g_lag.send(g_lag.net, g_lag.to, w->packet, &data);
        at += w->room;
    }
    g_lag.used = g_lag.count = 0;
}

/* In place of the game's function. */
static void lag_out(void *net, uint8_t *to, uint8_t *packet, const Str *data) {
    /* yours: the packet the client has just asked about, and what else goes the same way (some modules send one several times) */
    if (packet && this_thread() == g_lag.thread && (packet == g_lag.mine || (net == g_lag.net && lag_same(to)))) {
        g_lag.mine = 0;
        int id = lag_packet_id(packet);
        if (id == PACKET_LOGIN || id == PACKET_SETTINGS || net != g_lag.net || !lag_same(to)) {
            g_lag.used = g_lag.count = g_lag.holding = 0;     /* another connection: what waits was for the old one */
            g_lag.net = net;
            memcpy(g_lag.to, to, LAG_ID);
        }
        int64_t now = now_ms();
        if (lag_holds(id, now)) {
            if (lag_keep(packet, data)) return;
            lag_end(now);                                     /* no more room */
        }
        lag_let_go();
    }
    g_lag.send(net, to, packet, data);
}

/* The client asks its modules about every packet you send, right before the game makes the bytes. */
static void lag_send(void *self, uint8_t *packet) {
    (void)self;
    g_lag.mine = packet;
    g_lag.thread = this_thread();
}
static uint8_t lag_awake(void *self) { (void)self; return 1; }               /* asked while it is off: something may still wait */

static void lag_tick(void *self, void *gm) {
    typedef void (*set_fn)(void *, uint8_t);
    if (!g_lag.over || !lag_is_on(self) || PTR(gm, 8) != local_player()) return;
    g_lag.over = 0;
    (*(set_fn **)self)[0xB8 / 8](self, 0);
}

static void lag_world(void *self) {
    uint8_t *lp = local_player();
    float *box = lp ? (float *)PTR(lp, OFF_BOX) : 0, far = 0.0f;
    if (!g_lag.holding || !g_lag.ghost || !lag_is_on(self) || !U8(self, LS_GHOST) || !readable(box, 24)) return;
    for (int i = 0; i < 3; i++) far += (box[i] - g_lag.box[i]) * (box[i] - g_lag.box[i]);
    if (far < 1.0f) return;                                   /* you still stand in it */
    typedef void (*lines_fn)(const float *, const float *, float, uint8_t);
    ink(1.0f, 0.42f, 0.33f, 1.0f);
    CALL(lines_fn, RVA_BOX_LINES)(g_lag.box, g_lag.box + 3, 1.0f, 1);
}

static void lag_draw(void *self, void *ctx) {
    (void)ctx;
    float w, h;
    int64_t now = now_ms();
    if (!U8(self, LS_INFO) || !lag_is_on(self) || !can_draw(&w, &h) || (!g_lag.holding && !g_lag.told)) return;
    char line[48];
    int at;
    float full = F32(self, g_lag.holding ? LS_SECONDS : LS_PAUSE) * 1000.0f, left = full - (float)(now - (g_lag.holding ? g_lag.since : g_lag.told));
    left = left < 0.0f ? 0.0f : left > full ? full : left;
    if (g_lag.holding) {
        int tenths = (int)(left * 0.01f + 0.99f);
        at = append(line, 0, sizeof line, "Holding ");
        at = append_int(line, at, sizeof line, tenths / 10);
        at = append(line, at, sizeof line, ".");
        at = append_int(line, at, sizeof line, tenths % 10);
        at = append(line, at, sizeof line, "s, ");
        at = append_int(line, at, sizeof line, (int)g_lag.count);
        append(line, at, sizeof line, " waiting");
    } else {
        at = append(line, 0, sizeof line, "Sent ");
        append_int(line, at, sizeof line, (int)g_lag.sent);
    }
    float size = 0.8f, wide = 110.0f, tall = text_height(size) + 9.0f, x = (w - wide) * 0.5f, y = h * 0.70f, share = full > 0.0f ? left / full : 0.0f;
    draw_begin();
    card(x, y, x + wide, y + tall);
    rect(x + 4.0f, y + tall - 4.5f, x + 4.0f + (wide - 8.0f) * share, y + tall - 2.5f, g_lag.holding ? RED : (Color){0.20f, 0.66f, 0.36f, 1.0f});
    draw_end();
    text(x + (wide - text_width(line, size)) * 0.5f, y + 2.0f, line, size, INK);
    flush();
}

/* Runs while the client sets itself up, like server_hits_start. */
static int lag_start(void) {
    uint32_t bytes = ROOMY(MC_SEND_BYTES);
    if (!bytes || g_lag.send) return 0;                       /* a zero: the updater did not find it in this game */
    typedef int (*hook_fn)(void *, void *, void **);
    return !CALL(hook_fn, RVA_HOOK_CREATE)(game_base() + bytes, (void *)lag_out, (void **)&g_lag.send) && g_lag.send;
}
