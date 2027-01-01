/*
 * The Locker: emotes on a wheel, other ways to move, and things to wear: wings, hats, tails, pets, little pictures around you.
 * Only you see them. Part of the bots block.
 *
 * What there is comes from locker_26_71.py, packed into locker_data_26_71.h; the launcher shows the very same data on its Locker page
 * and writes what you picked to %LOCALAPPDATA%\Yorune\locker.txt, which is read again every second.
 *
 * Emotes: the game keeps a list of bones for everybody it draws, each with a place and three turns. It asks for that list right after its own
 * animations are done and right before the bones become a picture (MC_BONES). That is where yours are changed: the real body moves, in your
 * skin, and armour and things in the hand follow by themselves, because the game pins them to those bones.
 * Things to wear: small flat rectangles, put on the finished bones and drawn like the Build page's preview, hidden behind walls and behind you.
 */
#include "locker_data_26_71.h"

#define BONE              0xF0u      /* one bone: name 0x10 (length 0x20, room 0x28), what came out of it 0x40, where it is now ... */
#define BONE_MATRIX       0x40u
#define BONE_PLACE        0x80u
#define BONE_TURN         0x8Cu      /* degrees */
#define BONE_START        0xA4u      /* where it stands when nobody moves it: the place, and the turns at 0xB0 */
#define BONE_ONE          0xBCu      /* its size then: always 1, 1, 1. Tells that this is a list of bones at all */
#define BONE_JOINT        0xE0u      /* its joint, in pixels from the feet */
#define BONE_PINNED       0xEEu      /* hangs on a bone of somebody else: armour */
#define BODY_CONTEXT      0x88u      /* what a body is drawn with */
#define BODY_ACTOR        0xC0u      /* whose body */
#define BODY_BETWEEN      0x190u     /* how far this picture is between the tick before and this one, 0 to 1 */
#define BODY_LISTS        0x330u     /* its bones, a list for each shape: {next, before, shape, first, end} in a ring */
#define RVA_THE_GAME      0x3BA1C8u  /* MinecraftGame. The mouse is its business; keys_usable() means: it has the mouse */
#define RVA_CATCH_MOUSE   0x037EB0u  /* (MinecraftGame) */
#define RVA_FREE_MOUSE    0x037EC0u  /* the cursor shows, and the view stands still */

enum { LB_BODY, LB_HEAD, LB_RARM, LB_LARM, LB_RLEG, LB_LLEG, LB_WAIST, LB_ROOT, LB_COUNT };
enum { LK_WORN = 9 };                                       /* wings, head, back, tail, aura, pet, face, hands, feet */
enum { ON_PET = 6, ON_AURA = 7 };
enum { LK_AURA = 4, LK_PET = 5 };
enum { M_STILL, M_SWAY, M_FLAP, M_SPIN, M_BOB, M_DRAG };
enum { CLIP_LOOP = 1 };
#define WHEEL_SLOTS 16       /* two pages */
#define WHEEL_PAGE  8
#define LK_QUADS    4200
#define LK_STEPS    1024

typedef struct __attribute__((packed)) { char name[22]; uint16_t tip; uint8_t kind, bone, twice, parts; uint16_t first; uint8_t colours, pad; uint16_t colour; uint8_t how, count; uint16_t life; uint8_t radius, rise, flat, pad2; } LModel;
typedef struct __attribute__((packed)) { int8_t parent; uint8_t moves, glow, px; int16_t at[3], rot[3], amp[3], origin[3]; uint16_t speed; int16_t phase; uint16_t quads; uint32_t quad; } LPart;
typedef struct __attribute__((packed)) { uint16_t keys, first, length; uint8_t flags, effect, lead, best; uint16_t tip; } LClip;
typedef struct __attribute__((packed)) { char name[22]; LClip clip; } LEmote;
typedef struct __attribute__((packed)) { char name[22]; uint16_t tip; LClip clip[4]; } LWalk;
typedef struct __attribute__((packed)) { uint16_t time; int16_t v[24]; } LKey;
#define LK_COUNT(i)  (*(const uint16_t *)(g_locker_data + 6 + 2 * (i)))           /* models, emotes, walks */
#define LK_LIST(i)   (g_locker_data + *(const uint32_t *)(g_locker_data + 12 + 4 * (i)))
#define LK_MODEL(i)  ((const LModel *)LK_LIST(0) + (i))
#define LK_PART(i)   ((const LPart *)LK_LIST(1) + (i))
#define LK_EMOTE(i)  ((const LEmote *)LK_LIST(4) + (i))
#define LK_WALK(i)   ((const LWalk *)LK_LIST(5) + (i))
#define LK_KEY(i)    ((const LKey *)LK_LIST(6) + (i))

typedef struct { float r[9], t[3]; } Mat;                 /* places are columns: out = r * p + t */
typedef struct { float p[4][3], c[4]; uint16_t far; } LQ;
typedef struct { LQ q[LK_QUADS]; uint16_t order[LK_QUADS]; int from[LK_STEPS + 2]; } LRoom;

/* Somebody who wears things: you, or another player with Yorune. */
typedef struct {
    int8_t worn[LK_WORN];                                  /* a model, -1: nothing */
    int8_t walk;
    float weight, walk_weight;                             /* how much of the emote and of the way to move shows */
    float beat;                                            /* goes faster in the air, for wings */
    uint8_t arms;                                          /* 1 the right one is busy, 2 both */
    float busy;
    int clip;
    float phase, pace, from[24], fade;                     /* which way of moving is on, and what it came from */
    float pose[24], other[24];                             /* of the emote, of the way to move */
    float flight, air_ticks;
    uint8_t *who, *body;                                   /* whose bones, and the thing that holds them */
    uint8_t *bones; int count; int at_bone[LB_COUNT];
    float wrote[LB_COUNT][6], made[LB_COUNT][6];           /* what was written there; what the game had made of it */
    uint8_t did[LB_COUNT];
    Mat world; uint8_t seen;
    uint32_t posed;                                        /* in which picture the bones were changed last */
    uint8_t *posed_bones;
    uint8_t drawn;                                         /* the body went by with everybody else's: seen from outside */
    float off;                                             /* how far that place is from where they stand */
    float light; int64_t next_light;
    float pet[3], pet_was[3]; uint8_t pet_on;
} LPerson;
static LPerson g_you = {.worn = {-1, -1, -1, -1, -1, -1, -1, -1, -1}, .walk = -1, .light = 1.0f};
static LPerson *g_lk_p;                                       /* who it is about just now. Nobody: you */
#define WHO (g_lk_p ? g_lk_p : &g_you)
static struct {
    /* what was picked */
    int8_t slot[WHEEL_SLOTS];
    uint8_t key, camera, read;                             /* camera: 0 leave it, 1 front, 2 behind */
    int64_t next_read;
    /* now */
    int64_t now, last;
    float clock, dt;
    int emote, latest;
    float at;                                              /* the emote: how far it is */
    uint8_t ending;
    int view_was, view_set;
    uint32_t frame;                                        /* counts the pictures */
    /* what it says about itself: on the screen for a moment, and in locker_status.txt */
    int64_t hint_until, next_status;
    uint32_t picks, asked, found;
    char status[96];
    /* the wheel */
    uint8_t open, was_down, freed;
    int64_t opened;
    int pointed, page;                                     /* page: the first place shown, 0 or 8 */
    uint8_t was_right, was_left, stays, scrolled;          /* stays: opened with a tap; scrolled: picked with the scroll wheel, until the mouse moves */
    volatile int scroll;                                   /* notches since the last picture, down is more */
    float from_x, from_y;                                  /* where the cursor was when it last did not count */
    int frees;
    float grow;
    uint8_t on_button, in_room, flat;                                 /* the Locker itself is open; quads are for the screen, not for the world */
    /* what happened, for whoever looks for a mistake */
    char log[1500]; int logged, lines; uint8_t log_on; int last_view;
    uint8_t *skin; uint32_t skin_w, skin_h; uint8_t slim;
    LRoom *room; int quads; float near;                    /* near: what is drawn begins about so far away */
    uint8_t *white_of; float white[2];                     /* the white dot, and on which sheet */
} g_lk = {.emote = -1, .latest = -1, .key = 'G', .camera = 1, .view_was = -1, .view_set = -1, .pointed = -1};

/* the Locker inside the game: locker_room_26_71.h */
enum { ROOM_EMOTES, ROOM_SKINS, ROOM_WORN, ROOM_MOVES = ROOM_WORN + LK_WORN, ROOM_PARTS };
static const struct { char name[8]; uint8_t part; } ROOM[ROOM_PARTS] = {{"Emotes", ROOM_EMOTES}, {"Skins", ROOM_SKINS}, {"Moves", ROOM_MOVES}, {"Wings", ROOM_WORN}, {"Head", ROOM_WORN + 1}, {"Face", ROOM_WORN + 6},
    {"Back", ROOM_WORN + 2}, {"Tail", ROOM_WORN + 3}, {"Hands", ROOM_WORN + 7}, {"Feet", ROOM_WORN + 8}, {"Pet", ROOM_WORN + LK_PET}, {"Aura", ROOM_WORN + LK_AURA}};
#define SKINS_MOST  64
#define SKIN_SIDE   64
typedef struct { char name[64]; uint8_t slim, pad[7]; uint8_t px[SKIN_SIDE * SKIN_SIDE * 4]; } RoomSkin;
typedef struct { char magic[8]; uint32_t count, pad; RoomSkin skin[SKINS_MOST]; } RoomSkins;

static struct {
    uint8_t part, asking, was_left, was_right;
    int top, slot;                                          /* the first row shown; the place on the wheel the next emote goes to */
    int over, shown;                                       /* what the mouse is on; what the big picture plays */
    float since;
    RoomSkins *skins; int64_t skins_next; int skins_n;
    /* the skin you wear */
    char skin[64];                                         /* its name, empty: the game's own */
    char given[64];                                        /* the one that is on */
    uint8_t *given_to, *given_ref; uint8_t *own; uint32_t own_size; int given_wait, given_turn;
    char first[64]; int again;                             /* the name of the one the game gave you; how often the server put that one on again */
    char mark[8];                                          /* how the name of the one we put on ends */
    uint8_t share, to_share; int64_t given_at, shared_at;  /* do the others see it? Is there something to tell them? */
} g_lr = {.over = -1, .shown = -1, .share = 1};

static void room_skin_tick(uint8_t *lp);

/* ---- sums ---------------------------------------------------------------------------------------------------------- */

static float lk_sine(float x) { float t = x * 0.159154943f; return sine((t - (float)down(t)) * 6.28318531f); }      /* the clock runs for an hour */
static float cosine(float x) { return lk_sine(x + 1.57079633f); }
static void lk_turn(float *r, float x, float y, float z) {           /* R = Rz Ry Rx, degrees */
    float sx = lk_sine(x * RADIANS), cx = cosine(x * RADIANS), sy = lk_sine(y * RADIANS), cy = cosine(y * RADIANS), sz = lk_sine(z * RADIANS), cz = cosine(z * RADIANS);
    r[0] = cz * cy; r[1] = cz * sy * sx - sz * cx; r[2] = cz * sy * cx + sz * sx;
    r[3] = sz * cy; r[4] = sz * sy * sx + cz * cx; r[5] = sz * sy * cx - cz * sx;
    r[6] = -sy; r[7] = cy * sx; r[8] = cy * cx;
}
static void lk_put(const Mat *m, const float *p, float *out) {
    float x = p[0], y = p[1], z = p[2];
    for (int i = 0; i < 3; i++) out[i] = m->r[3 * i] * x + m->r[3 * i + 1] * y + m->r[3 * i + 2] * z + m->t[i];
}
static void lk_mul(const Mat *a, const Mat *b, Mat *out) {
    Mat m;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) m.r[3 * i + j] = a->r[3 * i] * b->r[j] + a->r[3 * i + 1] * b->r[3 + j] + a->r[3 * i + 2] * b->r[6 + j];
    lk_put(a, b->t, m.t);
    *out = m;
}
static float lk_wrap(float a) { return wrapped(a); }
static float lk_ease(float x) { x = between(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
/* How much is left of a distance after dt, when it is closed at this speed. */
static float lk_left(float speed) { float k = 1.0f - g_lk.dt * speed * 0.25f; k = between(k, 0.0f, 1.0f); k *= k; return k * k; }

/* The pose between two keys: a smooth line through all of them, never beyond a turning point. The same as at_time() in locker_sheet_26_71.py. */
static void lk_pose(const LClip *c, float t, float *out) {
    const LKey *k = LK_KEY(c->first);
    int n = c->keys, loop = c->flags & CLIP_LOOP, i = 0;
    float length = (float)c->length * 0.01f;
    if (loop) { t -= (float)down(t / length) * length; } else t = between(t, 0.0f, (float)k[n - 1].time * 0.01f);
    while (i + 1 < n && (float)k[i + 1].time * 0.01f <= t + 1e-6f) i++;
    const LKey *q[4];
    float at[4];
    for (int j = 0; j < 4; j++) {
        int w = i + j - 1, round = 0;
        if (loop) { if (w < 0) { w += n; round = -1; } while (w >= n) { w -= n; round++; } } else w = w < 0 ? 0 : w > n - 1 ? n - 1 : w;
        q[j] = &k[w];
        at[j] = (float)k[w].time * 0.01f + (float)round * length;
    }
    float step = at[2] - at[1];
    if (n == 1 || step <= 1e-5f) { for (int v = 0; v < 24; v++) out[v] = (float)q[1]->v[v] * 0.1f; return; }
    float u = (t - at[1]) / step, u2 = u * u, u3 = u2 * u;
    for (int v = 0; v < 24; v++) {
        float a = (float)q[0]->v[v] * 0.1f, b = (float)q[1]->v[v] * 0.1f, d = (float)q[2]->v[v] * 0.1f, e = (float)q[3]->v[v] * 0.1f;
        if (loop && i + 1 >= n && size_of(d - b) > 300.0f) { float turn = b > d ? 360.0f : -360.0f; while (size_of(d - b) > 180.0f) { d += turn; e += turn; } }      /* a full turn: the next round begins where this one ends */
        if (loop && i == 0) while (size_of(a - b) > 300.0f) a += a > b ? -360.0f : 360.0f;
        float m0 = (d - a) * step / (at[2] - at[0] > 1e-5f ? at[2] - at[0] : 1e-5f), m1 = (e - b) * step / (at[3] - at[1] > 1e-5f ? at[3] - at[1] : 1e-5f);
        if ((d - b) * (a - b) >= 0.0f) m0 = 0.0f;
        if ((b - d) * (e - d) >= 0.0f) m1 = 0.0f;
        out[v] = (2.0f * u3 - 3.0f * u2 + 1.0f) * b + (u3 - 2.0f * u2 + u) * m0 + (3.0f * u2 - 2.0f * u3) * d + (u3 - u2) * m1;
    }
}

/* ---- what was picked ---------------------------------------------------------------------------------------------------- */

static int lk_same(const char *a, const char *b, int n) {
    for (int i = 0; i < n; i++) if (a[i] != b[i]) return 0;
    return b[n] == 0;
}
static int lk_model(const char *name, int n, int kind) {
    for (int i = 0; i < LK_COUNT(0); i++) if (LK_MODEL(i)->kind == kind && lk_same(name, LK_MODEL(i)->name, n)) return i;
    return -1;
}
static int lk_emote(const char *name, int n) {
    for (int i = 0; i < LK_COUNT(1); i++) if (lk_same(name, LK_EMOTE(i)->name, n)) return i;
    return -1;
}
static void lk_read(void) {
    static char text[2048];
    static const char kinds[] = "wings\0head\0back\0tail\0aura\0pet\0face\0hands\0feet\0";
    if (g_lk.now < g_lk.next_read) return;
    g_lk.next_read = g_lk.now + 1000;
    int n = file_get("\\Yorune\\locker.txt", text, sizeof text - 1);
    if (n <= 0) {
        if (!g_lk.read) { g_lk.read = 1; for (int i = 0; i < WHEEL_SLOTS; i++) g_lk.slot[i] = (int8_t)(i < WHEEL_PAGE ? i : -1); }
        return;
    }
    text[n] = 0;
    g_lk.read = 1;
    for (int i = 0; i < WHEEL_SLOTS; i++) g_lk.slot[i] = -1;
    for (int i = 0; i < LK_WORN; i++) WHO->worn[i] = -1;
    WHO->walk = -1;
    g_lr.skin[0] = 0;
    uint8_t share = g_lr.share;
    g_lr.share = 1;
    for (char *s = text; *s;) {
        char *end = s, *word = s;
        while (*end && *end != '\n' && *end != '\r') end++;
        while (word < end && *word != ' ') word++;
        int k = (int)(word - s);
        char *v = word < end ? word + 1 : word;
        int len = (int)(end - v), number = 0;
        for (int i = 0; i < len && v[i] >= '0' && v[i] <= '9' && i < 4; i++) number = number * 10 + v[i] - '0';
        if (lk_same(s, "key", k) && number > 0 && number < 256) g_lk.key = (uint8_t)number;
        else if (lk_same(s, "share", k)) g_lr.share = number != 0;
        else if (lk_same(s, "camera", k)) g_lk.camera = (uint8_t)(number < 3 ? number : 1);
        else if (lk_same(s, "walk", k)) { for (int i = 0; i < LK_COUNT(2); i++) if (lk_same(v, LK_WALK(i)->name, len)) WHO->walk = (int8_t)i; }
        else if (lk_same(s, "skin", k)) { int i = 0; for (; i < len && i < 63; i++) g_lr.skin[i] = v[i]; g_lr.skin[i] = 0; }
        else if ((k == 6 || k == 7) && s[0] == 'e' && s[1] == 'm' && s[2] == 'o' && s[3] == 't' && s[4] == 'e') {
            int at = s[5] - '0';
            if (k == 7) at = at * 10 + s[6] - '0';
            if (at >= 1 && at <= WHEEL_SLOTS) g_lk.slot[at - 1] = (int8_t)lk_emote(v, len);
        }
        else { const char *w = kinds; for (int i = 0; i < LK_WORN; i++, w += length(w) + 1) if (lk_same(s, w, k)) WHO->worn[i] = (int8_t)lk_model(v, len, i); }
        s = end;
        while (*s == '\n' || *s == '\r') s++;
    }
    if (g_lr.share && !share && g_lr.given[0]) g_lr.to_share = 1;
}

/* ---- the bones ------------------------------------------------------------------------------------------------------------ */

static int lk_bone_is(const uint8_t *b, const char *lower) {
    uint64_t n = U64(b, 0x20);
    if (U64(b, 0x28) != 15 || n > 15) return 0;
    for (uint64_t i = 0; i < n; i++) { char c = (char)b[0x10 + i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != lower[i]) return 0; }
    return lower[n] == 0;
}
/* Is this the list of a whole body, and not of a helmet? Where are its parts? */
static int lk_body_of(uint8_t *list, int n) {
    static const char names[] = "body\0head\0rightarm\0leftarm\0rightleg\0leftleg\0waist\0root\0";
    int got = 0, at[LB_COUNT];
    for (int i = 0; i < LB_COUNT; i++) at[i] = -1;
    for (int b = 0; b < n; b++) {
        uint8_t *e = list + (uint32_t)b * BONE;
        const char *s = names;
        for (int i = 0; i < LB_COUNT; i++, s += length(s) + 1) if (at[i] < 0 && lk_bone_is(e, s)) {
            if (U8(e, BONE_PINNED) || F32(e, BONE_ONE) != 1.0f) return 0;
            at[i] = b; got++; break;
        }
    }
    if (got < 6 || at[LB_LLEG] < 0 || at[LB_RLEG] < 0 || at[LB_HEAD] < 0 || at[LB_BODY] < 0) return 0;
    for (int i = 0; i < LB_COUNT; i++) WHO->at_bone[i] = at[i];      /* only now: a cape's list must not spoil what is known of the body */
    return 1;
}
static int lk_untouched(void) {                            /* every bone still has what was written there */
    int any = 0;
    for (int i = 0; i < LB_COUNT; i++) {
        uint8_t *b = WHO->at_bone[i] < 0 || !WHO->did[i] ? 0 : WHO->bones + (uint32_t)WHO->at_bone[i] * BONE;
        if (b) { any = 1; for (int k = 0; k < 6; k++) if (F32(b, BONE_PLACE + 4 * (uint32_t)k) != WHO->wrote[i][k]) return 0; }
    }
    return any;
}

/* One bone: from what the game made of it to what the pose says, `w` of the way. */
static void lk_bend(int i, const float *place, const float *turn, float w) {
    uint8_t *b = WHO->at_bone[i] < 0 ? 0 : WHO->bones + (uint32_t)WHO->at_bone[i] * BONE;
    if (!b) return;
    float *now = &F32(b, BONE_PLACE), *start = &F32(b, BONE_START);
    if (w > 0.0f) for (int k = 0; k < 3; k++) {
        if (place) now[k] += (start[k] + place[k] - now[k]) * w;
        now[3 + k] += lk_wrap(start[3 + k] + turn[k] - now[3 + k]) * w;
    }
}
static void lk_apply(const float *p, float w, float arm_r, float arm_l, int keep_head) {
    static const uint8_t at[LB_COUNT] = {0, 9, 12, 15, 18, 21, 6, 3};      /* the body itself stays straight: the waist leans */
    const float none[3] = {0, 0, 0}, whole_[3] = {p[0], p[1], -p[2]};      /* the game's z goes the other way */
    int waist = WHO->at_bone[LB_WAIST] >= 0, root_ = WHO->at_bone[LB_ROOT] >= 0;
    lk_bend(LB_ROOT, whole_, p + 3, w);
    lk_bend(LB_WAIST, none, p + 6, w);
    lk_bend(LB_BODY, waist ? none : root_ ? none : whole_, waist ? none : p + 6, w);      /* a skin with fewer joints: as good as it goes */
    for (int i = LB_HEAD; i <= LB_LLEG; i++) {
        if (i == LB_HEAD && keep_head) {                      /* you look where you look: what the back leans is taken off again */
            uint8_t *h = WHO->bones + (uint32_t)WHO->at_bone[i] * BONE;
            lk_bend(i, none, none, 0.0f);
            F32(h, BONE_TURN) -= (p[6] + p[3]) * 0.85f * w;
            continue;
        }
        lk_bend(i, root_ ? none : whole_, p + at[i], i == LB_RARM ? w * arm_r : i == LB_LARM ? w * arm_l : w);
    }
}
/* Before anything is added: the game's own. In a picture where it did not work a bone out again, what was added last time is still there, and adding
 * to that again and again is what made the head shake. */
static void lk_fresh(void) {
    for (int i = 0; i < LB_COUNT; i++) {
        uint8_t *b = WHO->at_bone[i] < 0 ? 0 : WHO->bones + (uint32_t)WHO->at_bone[i] * BONE;
        if (!b) continue;
        float *now = &F32(b, BONE_PLACE);
        int same = WHO->did[i];
        for (int k = 0; k < 6; k++) if (now[k] != WHO->wrote[i][k]) same = 0;
        for (int k = 0; k < 6; k++) if (same) now[k] = WHO->made[i][k]; else WHO->made[i][k] = now[k];
    }
}
static void lk_remember(void) {
    for (int i = 0; i < LB_COUNT; i++) {
        uint8_t *b = WHO->at_bone[i] < 0 ? 0 : WHO->bones + (uint32_t)WHO->at_bone[i] * BONE;
        WHO->did[i] = b != 0;
        if (b) for (int k = 0; k < 6; k++) WHO->wrote[i][k] = F32(b, BONE_PLACE + 4 * (uint32_t)k);
    }
}

typedef uint8_t **(*lk_bones_fn)(uint8_t *, uint8_t *);
typedef void (*lk_place_fn)(void *, void *, uint8_t **, void *, void *, void *);
static lk_bones_fn g_lk_bones;
static lk_place_fn g_lk_place;
static int lk_view(int set);
static int lk_eyes(uint8_t *lp);
/* Is this place, in the way the game counts just now, where you stand? It counts from your eye, or from the middle of the world: 1, 2.
 * `off`: how far from it, and how far from upright. */
static int lk_here(const Mat *world, uint8_t *lp, Mat *feet, float *off) {
    const float *eye = (const float *)(dll_base() + RVA_CAMERA_AT), *box = (const float *)PTR(lp, OFF_BOX);
    const Mat flip = {{1, 0, 0, 0, -1, 0, 0, 0, -1}, {0, 24.0f, 0}};
    if (!readable(box, 24)) return 0;
    lk_mul(world, &flip, feet);
    float middle[3] = {(box[0] + box[3]) * 0.5f, box[1], (box[2] + box[5]) * 0.5f}, a = 0, b = 0;
    for (int k = 0; k < 3; k++) { a += size_of(feet->t[k] + eye[k] - middle[k]); b += size_of(feet->t[k] - middle[k]); }
    if (!(a < 4.0f) && !(b < 4.0f)) return 0;                 /* somewhere else: a picture of you in a menu */
    float tall = root(feet->r[1] * feet->r[1] + feet->r[4] * feet->r[4] + feet->r[7] * feet->r[7]);
    *off = (b < a ? b : a) + (tall > 0.0f ? 1.0f - feet->r[4] / tall : 2.0f);
    return b < a ? 2 : 1;
}
/* The bones in WHO->bones: what the game made of them, and your pose over it. Once in each picture. */
static void lk_pose_body(uint8_t *lp, uint8_t *list) {
    int on = WHO->weight > 0.0f || WHO->walk_weight > 0.0f, before = 0;
    for (int i = 0; i < LB_COUNT; i++) before |= WHO->did[i];
    if (on && !g_lk_p && lk_eyes(lp)) on = 0;                       /* your own eyes: that arm in front of you is this body's too, and stays the game's */
    if (on && WHO->posed == g_lk.frame && WHO->posed_bones == list && lk_untouched()) before = on = 0;      /* asked again: already done */
    if (on || before) {
        lk_fresh();
        float busy = 1.0f - WHO->busy, both = WHO->arms > 1 ? busy : 1.0f;
        lk_apply(WHO->other, on ? WHO->walk_weight : 0.0f, busy, both, 1);
        if (on && WHO->weight > 0.0f) lk_apply(WHO->pose, lk_ease(WHO->weight), 1.0f, 1.0f, 0);
        if (on) { lk_remember(); WHO->posed = g_lk.frame; WHO->posed_bones = list; } else for (int i = 0; i < LB_COUNT; i++) WHO->did[i] = 0;
    }
}
/* Seen from outside, your body is drawn together with everybody else's, by another part of the game: all of their bones become places here,
 * and only then, if you hold something, somebody asks for your bones. */
static int others_place(uint8_t *list, uint64_t n);
static void lk_place(void *ups, void *numbers, uint8_t **bones, void *d, void *e, void *f) {
    uint8_t *lp = PTR(dll_base(), RVA_LOCAL_PLAYER);
    if (lp && WHO->who == lp && WHO->bones && bones[0] == WHO->bones && (uint64_t)bones[1] == (uint64_t)WHO->count && lk_body_of(bones[0], WHO->count)) {
        g_lk.asked++;
        lk_pose_body(lp, bones[0]);
        if (!lk_eyes(lp)) WHO->drawn = 1;
    } else if (lp && g_you.who == lp) others_place(bones[0], (uint64_t)bones[1]);
    g_lk_place(ups, numbers, bones, d, e, f);
}
/* Which bones are yours? With empty hands nobody asks for them. */
static void lk_find(uint8_t *lp) {
    typedef uint8_t *(*body_fn)(void *);
    uint32_t at = ROOMY(VT_BODY);
    if (!g_lk_place || !at || !readable(lp, 8) || !readable(*(void **)lp, at + 8)) return;
    uint8_t *holder = (*(body_fn *)(*(uint8_t **)lp + at))(lp);
    if (!readable(holder, 8) || !readable(*(void **)holder, 16)) return;
    uint8_t *body = (*(body_fn *)(*(uint8_t **)holder + 8))(holder);
    if (!readable(body, 0x340) || PTR(body, BODY_ACTOR) != lp) return;
    uint8_t *ring = PTR(body, BODY_LISTS), *node = readable(ring, 0x28) ? PTR(ring, 0) : 0;
    for (int i = 0; i < 16 && node != ring && readable(node, 0x28); i++, node = PTR(node, 0)) {
        uint8_t *first = PTR(node, 0x18);
        uint64_t size = (uint64_t)(PTR(node, 0x20) - first);
        if (size < 6 * BONE || size > 400 * BONE || size % BONE || !readable(first, size) || !lk_body_of(first, (int)(size / BONE))) continue;
        if (first != WHO->bones) for (int k = 0; k < LB_COUNT; k++) WHO->did[k] = 0;
        WHO->bones = first; WHO->count = (int)(size / BONE); WHO->body = body;
        return;
    }
}
/* Where that body stands in this picture: between where you were a tick ago and where you are, turned like your body. */
static int lk_stands(uint8_t *lp, Mat *world) {
    const float *s = (const float *)PTR(lp, OFF_STATE), *box = (const float *)PTR(lp, OFF_BOX);
    const float *turn = (const float *)element(pool(PTR(lp, OFF_REGISTRY), HASH_BODY_TURN), U32(lp, OFF_ENTITY), 8);      /* now, a tick ago */
    if (!readable(s, 24) || !readable(box, 24) || !turn || !readable(WHO->body, 0x200)) return 0;
    float k = F32(WHO->body, BODY_BETWEEN), u = 0.05859375f;
    k = k >= 0.0f && k <= 1.0f ? k : 1.0f;
    float yaw = (turn[1] + lk_wrap(turn[0] - turn[1]) * k) * RADIANS, sy = lk_sine(yaw), cy = cosine(yaw);
    *world = (Mat){{cy * u, 0, sy * u, 0, -u, 0, sy * u, 0, -cy * u}, {0, 0, 0}};
    for (int i = 0; i < 3; i++) world->t[i] = s[3 + i] + (s[i] - s[3 + i]) * k;
    world->t[1] += box[1] - s[1] + 24.0f * u;
    return 1;
}
/* The game asks for the bones of a body: (what holds them, which shape) -> {first, end}. Several times in one picture: for the body
 * itself, and once more for each thing in its hands, when the top of the pile is the place of a hand. */
static uint8_t **lk_bones(uint8_t *body, uint8_t *shape) {
    uint8_t **list = g_lk_bones(body, shape), *lp = PTR(dll_base(), RVA_LOCAL_PLAYER);
    if (!lp || !list || PTR(body, BODY_ACTOR) != lp || WHO->who != lp) return list;
    if (WHO->body && body != WHO->body) return list;          /* the little figure in the inventory has a body of its own */
    uint64_t size = (uint64_t)(list[1] - list[0]);
    if (size < 6 * BONE || size > 400 * BONE || size % BONE || !lk_body_of(list[0], (int)(size / BONE))) return list;
    WHO->bones = list[0]; WHO->count = (int)(size / BONE); WHO->body = body;
    g_lk.asked++;
    lk_pose_body(lp, list[0]);
    /* where all of it stands: on top of the pile of places the game draws with */
    uint8_t *with = PTR(body, BODY_CONTEXT), *screen = readable(with, 0x30) ? PTR(with, 0x28) : 0, *pile = readable(screen, 0x20) ? PTR(screen, 0x18) : 0;
    if (!readable(pile, 0x68)) return list;
    uint64_t room = U64(pile, 0x50), top = U64(pile, 0x58) + U64(pile, 0x60) - 1;
    float **all = (float **)PTR(pile, 0x48);
    if (!room || room & (room - 1) || !readable(all + (top & (room - 1)), 8)) return list;
    float *m = all[top & (room - 1)];
    if (!readable(m, 64)) return list;
    float wide = m[0] * m[0] + m[1] * m[1] + m[2] * m[2];
    if (!(wide > 0.0009f && wide < 0.0144f)) return list;     /* the little figure in the inventory is drawn far bigger */
    Mat world, feet;
    for (int i = 0; i < 3; i++) { for (int k = 0; k < 3; k++) world.r[3 * i + k] = m[4 * k + i]; world.t[i] = m[12 + i]; }
    float off;
    if (!lk_here(&world, lp, &feet, &off) || (WHO->seen && off >= WHO->off)) return list;      /* the nearest is the body, the others its hands */
    WHO->world = world; WHO->off = off;
    WHO->seen = 1; g_lk.found++;
    return list;
}

/* ---- what happens: every frame ------------------------------------------------------------------------------------------------ */

static int lk_view(int set) {                                 /* 0 your own eyes, 1 from behind, 2 from the front. set < 0: only ask */
    typedef uint8_t *(*options_fn)(void *);
    typedef int (*get_fn)(void *);
    typedef void (*set_fn)(void *, int);
    uint8_t *ci = PTR(dll_base(), RVA_CLIENT_INSTANCE);
    if (!readable(ci, 8) || !readable(*(void **)ci, ROOMY(VT_CI_OPTIONS) + 8)) return 0;
    uint8_t *o = (*(options_fn *)(*(uint8_t **)ci + ROOMY(VT_CI_OPTIONS)))(ci);
    if (!readable(o, 8) || !readable(*(void **)o, ROOMY(VT_VIEW_GET) + 8)) return 0;
    if (set >= 0) (*(set_fn *)(*(uint8_t **)o + ROOMY(VT_VIEW_SET)))(o, set);
    return (*(get_fn *)(*(uint8_t **)o + ROOMY(VT_VIEW_GET)))(o);
}
/* Do you look out of your own eyes? Asked of the game's setting, and of where the camera is: one of them may be wrong. */
static int lk_eyes(uint8_t *lp) {
    if (lk_view(-1) != 0) return 0;
    const float *eye = (const float *)(dll_base() + RVA_CAMERA_AT), *box = (const float *)PTR(lp, OFF_BOX), *s = (const float *)PTR(lp, OFF_STATE);
    if (!readable(box, 24) || !readable(s, 24)) return 1;
    float x = eye[0] - (box[0] + box[3]) * 0.5f, y = eye[1] - box[1] - 1.45f, z = eye[2] - (box[2] + box[5]) * 0.5f;
    float away = root(x * x + y * y + z * z), step = size_of(s[0] - s[3]) + size_of(s[1] - s[4]) + size_of(s[2] - s[5]);
    return !(away > 1.6f + step && away < 24.0f);
}
/* locker.txt in Logs: a line for each thing that happens, at most 400 in one game. */
static void lk_log(const char *what, int a, const char *and, int b) {
    if (g_lk.logged > (int)sizeof g_lk.log - 120 || g_lk.lines > 400) return;
    int at = g_lk.logged, cap = sizeof g_lk.log;
    g_lk.lines++;
    at = append_int(g_lk.log, at, cap, (int)(g_lk.now / 1000 % 86400)); at = append(g_lk.log, at, cap, " ");
    at = append(g_lk.log, at, cap, what); at = append_int(g_lk.log, at, cap, a);
    if (and) { at = append(g_lk.log, at, cap, and); at = append_int(g_lk.log, at, cap, b); }
    g_lk.logged = append(g_lk.log, at, cap, "\n");
}
static void lk_log_write(void) {
    if (!g_lk.logged) return;
    file_put("\\Yorune\\Logs\\locker.txt", g_lk.log, g_lk.logged, g_lk.log_on);
    g_lk.log_on = 1; g_lk.logged = 0; g_lk.log[0] = 0;
}
static void lk_view_back(void) {
    if (g_lk.view_was >= 0 && lk_view(-1) == g_lk.view_set) lk_view(g_lk.view_was);      /* unless you changed it yourself */
    g_lk.view_was = -1;
}
static void lk_play(int i) {
    if (i < 0 || i >= LK_COUNT(1)) return;
    g_lk.emote = g_lk.latest = i;
    g_lk.at = 0.0f; g_lk.ending = 0;
    if (g_lk.camera && g_lk.view_was < 0) {
        g_lk.view_was = lk_view(-1);
        g_lk.view_set = g_lk.camera == 1 ? 2 : 1;
        if (g_lk.view_was == g_lk.view_set) g_lk.view_was = -1; else lk_view(g_lk.view_set);
    }
    lk_log("plays ", i, ", view ", lk_view(-1));
}
static void lk_stop(void) {
    if (g_lk.emote < 0 || g_lk.ending) return;
    g_lk.ending = 1;
    lk_log("stops after hundredths ", (int)(g_lk.at * 100.0f), ", key or click ", left_down() | (right_held() << 1));
    lk_view_back();
}

static void others_tick(uint8_t *lp);
static void others_world(uint8_t *lp);
static void tell_tick(uint8_t *lp);
/* Once a tick: what the player does. Of the others nobody says whether they touch the ground. */
static void lk_step_tick(uint8_t *lp, int you) {
    float *s = (float *)PTR(lp, OFF_STATE), *box = (float *)PTR(lp, OFF_BOX);
    if (!readable(s, 36) || !readable(box, 32)) return;
    float x = s[0] - s[3], z = s[2] - s[5], fast = root(x * x + z * z), up = s[1] - s[4];
    if (!(fast < 8.0f)) fast = 0.0f;
    WHO->pace += (fast - WHO->pace) * 0.45f;
    int ground = you ? has(lp, MC_ON_GROUND) : size_of(up) < 0.02f, water = has(lp, MC_IN_WATER), tall = box[4] - box[1] > 1.7f;
    WHO->air_ticks = ground || water ? 0.0f : WHO->air_ticks + 1.0f;
    int clip = WHO->air_ticks > 3.0f ? 3 : WHO->pace < 0.02f ? 0 : WHO->pace < 0.25f ? 1 : 2;
    if (!tall || water) clip = -1;                            /* sneaking, swimming, gliding: as the game does it */
    if (clip != WHO->clip) {
        for (int i = 0; i < 24; i++) WHO->from[i] = WHO->other[i];
        WHO->fade = 0.0f;
        if (clip == 3 || clip == 0) WHO->phase = 0.0f;
        WHO->clip = clip;
    }
    if (!you) return;
    if (g_lk.emote >= 0 && !g_lk.ending && (g_lk.at > 0.25f && (fast > 0.06f || size_of(up) > 0.25f))) lk_stop();
    if (g_lk.emote >= 0 && (!tall || I32(lp, OFF_HURT) > 0)) lk_stop();
}
static void locker_tick(uint8_t *lp) {
    if (!g_lk_bones) return;                                  /* not in this game: then there is no Locker */
    room_skin_tick(lp);
    lk_step_tick(lp, 1);
    others_tick(lp);
    tell_tick(lp);
}

static void lk_wheel(float w, float h);
static void lk_button(float w, float h, float *b);
#ifndef tr
#define tr(s) (s)
#endif
/* Once a frame, for who it is about. */
static void lk_moving(void) {
    WHO->beat += g_lk.dt * (1.0f + WHO->flight * 1.6f);
    if (WHO->beat > 3600.0f) WHO->beat -= 3600.0f;
    /* the way to move */
    if (WHO->walk >= 0) {
        const LWalk *k = LK_WALK(WHO->walk);
        if (WHO->clip >= 0) {
            const LClip *c = &k->clip[WHO->clip];
            float to[24];
            WHO->phase += WHO->clip == 1 || WHO->clip == 2 ? WHO->pace * 20.0f * g_lk.dt : g_lk.dt;
            lk_pose(c, WHO->phase, to);
            WHO->fade = between(WHO->fade + g_lk.dt / 0.18f, 0.0f, 1.0f);
            float f = lk_ease(WHO->fade);
            for (int i = 0; i < 24; i++) WHO->other[i] = WHO->from[i] + (to[i] - WHO->from[i]) * f;
        }
    }
    WHO->walk_weight = between(WHO->walk_weight + (WHO->walk >= 0 && WHO->clip >= 0 ? g_lk.dt : -g_lk.dt) / 0.2f, 0.0f, 1.0f);
    float air = WHO->air_ticks > 3.0f ? 1.0f : 0.0f;
    WHO->flight += (air - WHO->flight) * between(g_lk.dt * 6.0f, 0.0f, 1.0f);
}
/* Once a frame, before anything is drawn. */
static void lk_frame(uint8_t *lp) {
    int64_t now = now_ms();
    g_lk.frame++;
    if (lp != WHO->who) {                                     /* another world */
        g_lk.picks = 0;
        WHO->who = lp; g_lk.emote = -1; WHO->weight = WHO->walk_weight = 0.0f; g_lk.view_was = -1; WHO->pet_on = WHO->seen = WHO->drawn = 0; WHO->clip = 0; WHO->bones = WHO->body = 0; WHO->count = 0; g_lk.skin = 0;
        for (int i = 0; i < LB_COUNT; i++) WHO->did[i] = 0;
    }
    g_lk.dt = g_lk.last ? between((float)(now - g_lk.last) * 0.001f, 0.0f, 0.1f) : 0.0f;
    g_lk.last = g_lk.now = now;
    g_lk.clock += g_lk.dt;
    if (g_lk.clock > 3600.0f) g_lk.clock -= 3600.0f;
    lk_read();
    uint32_t picks = (uint32_t)(WHO->walk + 2);               /* something new to look at */
    for (int i = 0; i < LK_WORN; i++) picks = picks * 131u + (uint32_t)(WHO->worn[i] + 2);
    if (picks != g_lk.picks) { g_lk.picks = picks; g_lk.hint_until = now + 15000; }
    int usable = keys_usable();
    uint8_t *keys = dll_base() + RVA_KEYS_DOWN;
    /* hands that hit, build, eat or shoot belong to the game */
    int left = usable && left_down() && !g_lk.open, right = usable && right_held() && !g_lk.open;
    if (left || right) WHO->arms = right ? 2 : 1;
    WHO->busy = left || right ? between(WHO->busy + g_lk.dt * 12.0f, 0.0f, 1.0f) : between(WHO->busy - g_lk.dt * 4.0f, 0.0f, 1.0f);
    if (g_lk.emote >= 0 && !g_lk.ending && g_lk.at > 0.25f && (left || right || (usable && (keys['W'] || keys['A'] || keys['S'] || keys['D'] || keys[' '])))) lk_stop();
    /* the emote */
    if (g_lk.emote >= 0) {
        const LClip *c = &LK_EMOTE(g_lk.emote)->clip;
        float lead = between((float)c->lead * 0.01f, 0.05f, 1.0f);
        g_lk.at += g_lk.dt;
        if (!(c->flags & CLIP_LOOP) && g_lk.at > (float)c->length * 0.01f - 0.18f) lk_stop();
        WHO->weight = between(WHO->weight + (g_lk.ending ? -g_lk.dt / 0.2f : g_lk.dt / lead), 0.0f, 1.0f);
        if (g_lk.ending && WHO->weight <= 0.0f) g_lk.emote = -1;
        else lk_pose(c, g_lk.at, WHO->pose);
    }
    lk_moving();
}

/* ---- things to wear --------------------------------------------------------------------------------------------------------------- */

static void lk_part_at(const LPart *p, Mat *out) {
    float s = lk_sine(6.28318531f * ((p->moves == M_FLAP ? WHO->beat : g_lk.clock) * (float)p->speed * 0.01f + (float)p->phase * 0.01f)), r[3], t[3];
    float drag = between(WHO->pace * 3.2f, 0.0f, 1.0f);
    for (int i = 0; i < 3; i++) {
        float a = (float)p->amp[i] * 0.1f;
        r[i] = (float)p->rot[i] * 0.1f; t[i] = (float)p->at[i] * 0.0625f;
        if (p->moves == M_SWAY) r[i] += a * s;
        else if (p->moves == M_FLAP) r[i] += a * s * (1.0f + WHO->flight * 1.4f);
        else if (p->moves == M_SPIN) r[i] = lk_wrap(r[i] + a * (g_lk.clock * (float)p->speed * 0.01f - (float)down(g_lk.clock * (float)p->speed * 0.01f)));
        else if (p->moves == M_BOB) t[i] += a * s;
        else if (p->moves == M_DRAG) r[i] += a * (0.15f * s + drag);
    }
    lk_turn(out->r, r[0], r[1], r[2]);
    for (int i = 0; i < 3; i++) out->t[i] = t[i];
}

/* One flat piece, if it faces you. Places are from your eye. */
static void lk_quad(float q[4][3], const float *outwards, const uint8_t *c, int glow, float alpha) {
    float m[3];
    for (int k = 0; k < 3; k++) m[k] = (q[0][k] + q[1][k] + q[2][k] + q[3][k]) * 0.25f;
    if (g_lk.flat) {                                          /* straight from the front, z comes towards you */
        float l = root(outwards[0] * outwards[0] + outwards[1] * outwards[1] + outwards[2] * outwards[2]);
        if (outwards[2] <= 0.0f || l <= 0.0f || g_lk.quads >= LK_QUADS) return;
        LQ *o = &g_lk.room->q[g_lk.quads++];
        float lit = (glow ? 1.0f : 0.72f + 0.28f * between((0.75f * outwards[2] + 0.55f * outwards[1]) / l, 0.0f, 1.0f)) * 0.00392157f;
        for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) o->p[i][k] = q[i][k];
        for (int k = 0; k < 3; k++) o->c[k] = (float)c[k] * lit;
        o->c[3] = (float)c[3] * 0.00392157f * alpha;
        o->far = (uint16_t)between((m[2] + 51.0f) * 10.0f, 0.0f, LK_STEPS - 1);
        return;
    }
    if (m[0] * outwards[0] + m[1] * outwards[1] + m[2] * outwards[2] >= 0.0f || g_lk.quads >= LK_QUADS) return;
    float n = root(outwards[0] * outwards[0] + outwards[1] * outwards[1] + outwards[2] * outwards[2]);
    if (n <= 0.0f) return;
    LQ *o = &g_lk.room->q[g_lk.quads++];
    float sun = (outwards[1] * 0.78f + outwards[0] * 0.35f + outwards[2] * 0.52f) / n, lit = glow ? 1.0f : between(0.66f + 0.38f * (sun > 0.0f ? sun : sun * 0.4f), 0.0f, 1.0f) * WHO->light;
    for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) o->p[i][k] = q[i][k];
    for (int k = 0; k < 3; k++) o->c[k] = (float)c[k] * 0.00392157f * lit;
    o->c[3] = (float)c[3] * 0.00392157f * alpha;
    float far = (root(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]) - g_lk.near) * 96.0f;
    o->far = (uint16_t)(LK_STEPS - 1 - (int)between(far, 0.0f, LK_STEPS - 1));
}

/* All of a part: `to` leads from its own pixels to the world, `mirror` -1 for the other one of a pair. */
static void lk_part_show(const LModel *m, const LPart *p, const Mat *at, const Mat *to, float mirror) {
    const uint8_t *q = LK_LIST(2) + p->quad * 5, *colours = LK_LIST(3) + m->colour * 4u;
    float px = (float)p->px * 0.0625f, lo[3];
    Mat all;
    lk_mul(to, at, &all);
    if (mirror < 0.0f) { Mat a = *at; for (int k = 0; k < 3; k++) a.r[k] = -a.r[k]; a.t[0] = -a.t[0]; lk_mul(to, &a, &all); }
    for (int k = 0; k < 3; k++) lo[k] = (float)p->origin[k] * 0.0625f;
    for (int i = 0; i < p->quads; i++, q += 5) {
        int side = q[0] & 7, c = q[0] >> 3;
        for (int face = side == 6 ? 4 : side; face <= (side == 6 ? 5 : side); face++) {
            int ax = face >> 1, a = ax == 0 ? 1 : 0, b = ax == 2 ? 1 : 2;
            float v[4][3], out[3];
            for (int n = 0; n < 4; n++) {
                float l[3];
                l[ax] = lo[ax] + (float)(q[1] + (side == 6 && face == 5)) * px;
                l[a] = lo[a] + (float)(q[2] + (n == 1 || n == 2 ? (q[4] & 15) + 1 : 0)) * px;
                l[b] = lo[b] + (float)(q[3] + (n > 1 ? (q[4] >> 4) + 1 : 0)) * px;
                lk_put(&all, l, v[n]);
            }
            for (int k = 0; k < 3; k++) out[k] = face & 1 ? all.r[3 * k + ax] : -all.r[3 * k + ax];
            lk_quad(v, out, colours + 4 * c, p->glow, 1.0f);
        }
    }
}
/* `other`: where the second one of a pair hangs. */
static void lk_model_show(const LModel *m, const Mat *to, const Mat *other) {
    Mat at[8];
    for (int i = 0; i < m->parts && i < 8; i++) {
        const LPart *p = LK_PART(m->first + i);
        lk_part_at(p, &at[i]);
        if (p->parent >= 0) lk_mul(&at[p->parent], &at[i], &at[i]);
        lk_part_show(m, p, &at[i], to, 1.0f);
        if (m->twice) lk_part_show(m, p, &at[i], other, -1.0f);
    }
}

static float lk_dice(int i, int round, int what) {            /* always the same for the same three, 0 to 1 */
    uint32_t h = (uint32_t)i * 374761393u + (uint32_t)round * 668265263u + (uint32_t)what * 2246822519u;
    h = (h ^ h >> 13) * 1274126177u;
    return (float)((h ^ h >> 16) & 0xFFFF) / 65536.0f;
}
enum { FLY_RISE, FLY_ORBIT, FLY_FALL, FLY_BURST, FLY_ABOVE };
/* Where a little picture is: pixels from the feet, and how big. The launcher does the same sums. */
static float lk_fly(const LModel *m, int i, float t, float *p) {
    float life = (float)m->life * 0.01f, run = t / life + (float)i / (float)m->count, radius = (float)m->radius, rise = (float)m->rise;
    int round = down(run);
    float f = run - (float)round, a = lk_dice(i, round, 1), b = lk_dice(i, round, 2), c = lk_dice(i, round, 3), turn = 6.28318531f * a;
    if (m->how == FLY_RISE) {
        float r = radius * (0.45f + 0.55f * b);
        p[0] = r * cosine(turn) + lk_sine(f * 7.0f + turn) * 0.8f; p[1] = 2.0f + c * 6.0f + rise * f; p[2] = r * lk_sine(turn);
        return between(f * 6.0f, 0.0f, 1.0f) * between((1.0f - f) * 3.0f, 0.0f, 1.0f);
    }
    if (m->how == FLY_ORBIT) {
        float g = 6.28318531f * ((float)i / (float)m->count) + t / life * 6.28318531f;
        while (g > 6.28318531f) g -= 6.28318531f;
        p[0] = radius * cosine(g); p[2] = radius * lk_sine(g);
        p[1] = m->flat ? 4.0f + lk_sine(g * 2.0f + t) : 16.0f + 9.0f * lk_sine(g * 2.0f + (float)i * 1.7f);
        return m->flat ? 1.0f : 0.75f + 0.25f * lk_sine(t * 6.0f + (float)i * 2.0f);
    }
    if (m->how == FLY_FALL) {
        float r = radius * root(b);
        p[0] = r * cosine(turn) + lk_sine(f * 6.0f + turn) * 1.5f; p[1] = rise * (1.0f - f); p[2] = r * lk_sine(turn);
        return between(f * 8.0f, 0.0f, 1.0f) * between((1.0f - f) * 8.0f, 0.0f, 1.0f);
    }
    if (m->how == FLY_BURST) {
        float s = i & 1 ? 1.0f : -1.0f;
        p[0] = s * (2.0f + radius * f); p[1] = 27.0f + 8.0f * f - rise * 2.6f * f * f; p[2] = 4.5f + 2.0f * b * f;
        return between((1.0f - f) * 4.0f, 0.0f, 1.0f);
    }
    p[0] = (b - 0.5f) * 2.0f * radius * (0.4f + f); p[1] = 35.0f + rise * f; p[2] = 0.0f;
    return between(f * 5.0f, 0.0f, 1.0f) * between((1.0f - f) * 3.0f, 0.0f, 1.0f) * (0.7f + 0.5f * f);
}
static void lk_aura_show(const LModel *m, const Mat *feet, float t) {
    float size = root(feet->r[0] * feet->r[0] + feet->r[3] * feet->r[3] + feet->r[6] * feet->r[6]);      /* a pixel, in blocks */
    for (int i = 0; i < m->count; i++) {
        float p[3], w[3], big = lk_fly(m, i, t, p);
        if (big <= 0.02f) continue;
        lk_put(feet, p, w);
        float flat = root(w[0] * w[0] + w[2] * w[2]);
        if (flat < 0.3f) continue;
        Mat to;                                              /* it always faces you */
        float side[3] = {-w[2] / flat, 0.0f, w[0] / flat}, back[3] = {-w[0] / flat, 0.0f, -w[2] / flat};
        for (int k = 0; k < 3; k++) { to.r[3 * k] = -side[k] * size * big; to.r[3 * k + 1] = (k == 1 ? 1.0f : 0.0f) * size * big; to.r[3 * k + 2] = back[k] * size * big; to.t[k] = w[k]; }
        const LPart *q = LK_PART(m->first + i % m->parts);
        Mat own;
        lk_turn(own.r, 0.0f, 0.0f, m->how == FLY_FALL ? lk_sine(t * 2.0f + (float)i) * 40.0f : m->how == FLY_RISE ? lk_sine(t * 2.5f + (float)i * 1.3f) * 12.0f : 0.0f);
        own.t[0] = own.t[1] = own.t[2] = 0.0f;
        lk_part_show(m, q, &own, &to, 1.0f);
    }
}

/* From places on the straight body (x to its left, y up from the feet, z to its front) to the world, by one of its bones. */
static int lk_on_bone(int i, const Mat *world, Mat *out) {
    uint8_t *b = WHO->at_bone[i] < 0 ? 0 : WHO->bones + (uint32_t)WHO->at_bone[i] * BONE;
    if (!b) return 0;
    const float *m = &F32(b, BONE_MATRIX), *j = &F32(b, BONE_JOINT);
    Mat own, flip = {{1, 0, 0, 0, -1, 0, 0, 0, -1}, {-j[0], j[1], -j[2]}};
    for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) own.r[3 * r + c] = m[4 * c + r]; own.t[r] = m[12 + r]; }
    lk_mul(&own, &flip, &own);
    lk_mul(world, &own, out);
    return 1;
}

static float lk_daylight(uint8_t *lp, uint8_t *who) {
    typedef uint16_t *(*light_fn)(void *, uint16_t *, const int32_t *, uint8_t);
    typedef int (*time_fn)(void *);
    uint32_t ask = ROOMY(MC_LIGHT);
    uint8_t *source = ask ? block_source(lp) : 0, *level = PTR(lp, OFF_LEVEL);
    float *s = (float *)PTR(who, OFF_STATE);
    if (!source || !readable(s, 12)) return 1.0f;
    int32_t at[3] = {down(s[0]), down(s[1]), down(s[2])};
    uint16_t both[2] = {0, 0};
    ((light_fn)(game_base() + ask))(source, both, at, 0);
    float sky = (float)(both[0] & 15), lamp = (float)(both[0] >> 8 & 15), day = 1.0f;
    if (readable(level, 8) && readable(*(void **)level, ROOMY(VT_LEVEL_TIME) + 8)) {
        int t = (*(time_fn *)(*(uint8_t **)level + ROOMY(VT_LEVEL_TIME)))(level) % 24000;
        if (t < 0) t += 24000;
        day = t < 11800 ? 1.0f : t < 13800 ? 1.0f - (float)(t - 11800) / 2000.0f : t < 22200 ? 0.0f : (float)(t - 22200) / 1800.0f;
        day = between(day, 0.0f, 1.0f);
    }
    sky *= 0.28f + 0.72f * day;
    float best = (sky > lamp ? sky : lamp) / 15.0f;
    return 0.24f + 0.76f * best * (0.55f + 0.45f * best);
}

/* One line for whoever looks for a mistake: what it knows and draws, every two seconds and only when it has changed. */
static void lk_status(int view, int worn) {
    if (g_lk.now < g_lk.next_status) return;
    g_lk.next_status = g_lk.now + 2000;
    char line[96];
    int at = append(line, 0, sizeof line, "view "), same = 1;
    at = append_int(line, at, sizeof line, view);
    at = append(line, at, sizeof line, " worn "); at = append_int(line, at, sizeof line, worn);
    at = append(line, at, sizeof line, " bones "); at = append_int(line, at, sizeof line, g_lk.asked ? WHO->count : 0);
    at = append(line, at, sizeof line, " place "); at = append_int(line, at, sizeof line, g_lk.found ? 1 : 0);
    at = append(line, at, sizeof line, " pieces "); at = append_int(line, at, sizeof line, view && worn && g_lk.found ? (g_lk.quads + 99) / 100 * 100 : 0);
    at = append(line, at, sizeof line, " emote "); at = append_int(line, at, sizeof line, g_lk.emote);
    at = append(line, at, sizeof line, "\n");
    g_lk.asked = g_lk.found = 0;
    for (int i = 0; i <= at; i++) { if (g_lk.status[i] != line[i]) same = 0; g_lk.status[i] = line[i]; }
    if (!same) {
        file_put("\\Yorune\\locker_status.txt", line, at, 0);
        line[at - 1] = 0;
        int k = g_lk.logged;
        if (k < (int)sizeof g_lk.log - 200 && g_lk.lines++ < 400) { k = append(g_lk.log, k, sizeof g_lk.log, line); g_lk.logged = append(g_lk.log, k, sizeof g_lk.log, "\n"); }
    }
    lk_log_write();
}

/* The plain colours go through the sheet with the pictures of all blocks, as a white dot on it: that way of drawing knows what is in front
 * of what. The one for plain colours (RVA_MAT_WORLD) paints over everything, and a teddy on your back was seen through your chest. */
static int lk_white(uint8_t *lp) {
    if (!sheet_there()) return 0;
    if (g_lk.white_of == g_sheet.sheet.at) return g_lk.white[0] >= 0.0f;
    g_lk.white_of = g_sheet.sheet.at; g_lk.white[0] = -1.0f;
    uint8_t *level = PTR(lp, OFF_LEVEL), *all, **a, **e, *type = 0;
    if (!readable(level, ROOMY(OFF_LEVEL_BLOCKS) + 8) || !readable(all = PTR(level, ROOMY(OFF_LEVEL_BLOCKS)), ROOMY(OFF_BLOCKS_LIST) + 16)) return 0;
    a = (uint8_t **)PTR(all, ROOMY(OFF_BLOCKS_LIST)); e = (uint8_t **)PTR(all, ROOMY(OFF_BLOCKS_LIST) + 8);
    if (e <= a || e - a > 400000 || !readable(a, 8) || !readable(e - 1, 8)) return 0;
    for (; a < e; a++) {
        uint8_t *b = *a;
        if (!b || !readable(b, 0x130) || PTR(b, 0x68) == type) continue;
        uint64_t n;
        type = PTR(b, 0x68);
        const char *name = readable(type, 0x200) ? block_name(b, &n) : 0;
        if (!name || !ends(name, n, "white_concrete")) continue;
        static Look white;
        BKind is;
        memset(&white, 0, sizeof white);
        kind_new(&is, name, n);
        look_make(&white, &is, b);
        if (white.ok) for (int i = 0; i < 2; i++) g_lk.white[i] = (white.q[0].t[0][i] + white.q[0].t[2][i]) * 0.5f;
        return white.ok != 0;
    }
    return 0;
}
/* What is far away comes first. */
static void lk_sort(LRoom *r) {
    memset(r->from, 0, sizeof r->from);
    for (int i = 0; i < g_lk.quads; i++) r->from[r->q[i].far + 1]++;
    for (int i = 0; i < LK_STEPS; i++) r->from[i + 1] += r->from[i];
    for (int i = 0; i < g_lk.quads; i++) r->order[r->from[r->q[i].far]++] = (uint16_t)i;
}
static void lk_paint(LRoom *r) {
    typedef void (*begin_fn)(void *, uint8_t, int, uint8_t);
    typedef void (*vertex_fn)(void *, float, float, float);
    typedef void (*color_fn)(void *, float, float, float, float);
    typedef void (*mesh_fn)(void *, void *, void *, void *);
    uint8_t *lp = local_player(), *t = PTR(dll_base(), RVA_TESS), *with = PTR(dll_base(), RVA_DRAW_CTX);
    if (!t || !with || !lp || !g_lk.quads) return;
    const Color white = {1, 1, 1, 1};
    int pictures = lk_white(lp), open = 0;
    color_fn paint = CALL(color_fn, RVA_TESS_COLOR);
    if (pictures) {
        spot_fn put = CALL(spot_fn, RVA_TESS_SPOT);
        ink(1.0f, 1.0f, 1.0f, 1.0f);
        for (int i = 0; i < g_lk.quads; i++) {
            const LQ *q = &r->q[r->order[i]];
            if (!open) CALL(begin_fn, RVA_TESS_BEGIN)(t, 1, 0, 0);
            paint(t, q->c[0], q->c[1], q->c[2], q->c[3]);
            for (int j = 0; j < 4; j++) put(t, q->p[j][0], q->p[j][1], q->p[j][2], g_lk.white[0], g_lk.white[1]);
            if (++open == 3000 || i + 1 == g_lk.quads) { CALL(mesh_fn, RVA_MESH_PICTURE)(with, t, g_sheet.material, &g_sheet.sheet); open = 0; }
        }
        return;
    }
    t = 0;                                                    /* no sheet yet, in the first second: better in front of you than not at all */
    for (int i = 0; i < g_lk.quads; i++) {
        const LQ *q = &r->q[r->order[i]];
        if (!t && !(t = mesh_begin(white, 1))) return;
        paint(t, q->c[0], q->c[1], q->c[2], q->c[3]);
        for (int j = 0; j < 8; j++) { const float *p = q->p[j < 4 ? j : 7 - j]; CALL(vertex_fn, RVA_TESS_VERTEX)(t, p[0], p[1], p[2]); }      /* from both sides */
        if (i % 1500 == 1499) { mesh_end(t); t = 0; }
    }
    if (t) mesh_end(t);
}
/* Everything that who it is about has on. `lp`: you, `drawn`: seen from outside, `effect`: what comes with an emote. */
static void lk_show(uint8_t *who, uint8_t *lp, int drawn, int effect) {
    if (!readable(WHO->bones, (uint64_t)WHO->count * BONE) || !lk_body_of(WHO->bones, WHO->count)) return;
    if (!g_lk.room) { typedef void *(*new_fn)(uint64_t); g_lk.room = CALL(new_fn, RVA_OPERATOR_NEW)(sizeof(LRoom)); if (!g_lk.room) return; }
    /* does the game count from your eye or from the middle of the world? */
    const float *eye = (const float *)(dll_base() + RVA_CAMERA_AT);
    Mat world = WHO->world, feet;
    if (drawn && lk_stands(who, &WHO->world)) world = WHO->world;
    float off;
    int from = lk_here(&world, who, &feet, &off);
    if (!from) return;
    if (from == 2) for (int k = 0; k < 3; k++) { world.t[k] -= eye[k]; feet.t[k] -= eye[k]; }
    if (g_lk.now >= WHO->next_light) { WHO->next_light = g_lk.now + 250; float to = lk_daylight(lp, who); WHO->light += (to - WHO->light) * (WHO->light == 1.0f ? 1.0f : 0.5f); }
    float dist = root(feet.t[0] * feet.t[0] + feet.t[1] * feet.t[1] + feet.t[2] * feet.t[2]);
    if (dist > 64.0f) return;
    g_lk.near = dist > 6.0f ? dist - 6.0f : 0.0f;
    g_lk.quads = 0;
    for (int i = 0; i < LK_WORN; i++) {
        if (WHO->worn[i] < 0) continue;
        const LModel *m = LK_MODEL(WHO->worn[i]);
        Mat to;
        if (m->bone == ON_AURA) {
            lk_aura_show(m, &feet, g_lk.clock);
            continue;
        }
        if (m->bone == ON_PET) {                              /* follows a little behind */
            static const float place[3] = {13.0f, 25.0f, -1.0f};
            float at[3], moved = 0;
            lk_put(&feet, place, at);
            for (int k = 0; k < 3; k++) { float now = at[k] + eye[k], step = now - WHO->pet_was[k]; WHO->pet_was[k] = now; WHO->pet[k] -= step; moved += size_of(step); }
            float left = lk_left(5.0f);
            if (!WHO->pet_on || moved > 6.0f) left = 0.0f;
            WHO->pet_on = 1;
            to = feet;
            for (int k = 0; k < 3; k++) { WHO->pet[k] = between(WHO->pet[k] * left, -3.0f, 3.0f); to.t[k] = at[k] + WHO->pet[k]; }
            lk_model_show(m, &to, &to);
            continue;
        }
        if (!lk_on_bone(m->bone, &world, &to)) continue;
        if (m->bone == LB_HEAD) { const float neck[3] = {0, 24.0f, 0}; lk_put(&to, neck, to.t); }
        Mat other = to;
        if (m->twice && m->bone >= LB_RARM && m->bone <= LB_LLEG && !lk_on_bone(m->bone ^ 1, &world, &other)) continue;      /* arms and legs: right is 2 and 4, left 3 and 5 */
        lk_model_show(m, &to, &other);
    }
    if (effect > 0 && effect <= LK_COUNT(0)) lk_aura_show(LK_MODEL(effect - 1), &feet, g_lk.at);
    LRoom *r = g_lk.room;
    lk_sort(r);
    lk_paint(r);
}
static void locker_yours(uint8_t *lp) {
    int any = 0, effect = g_lk.emote >= 0 && !g_lk.ending ? LK_EMOTE(g_lk.emote)->clip.effect : 0;
    for (int i = 0; i < LK_WORN; i++) any += WHO->worn[i] >= 0;
    int seen = WHO->seen, view = lk_view(-1), eyes = lk_eyes(lp);
    WHO->seen = 0;
    int drawn = WHO->drawn;
    WHO->drawn = 0;
    if (drawn) { seen = 1; g_lk.found++; }
    lk_find(lp);
    if (view * 2 + eyes != g_lk.last_view) { g_lk.last_view = view * 2 + eyes; lk_log("view ", view, ", own eyes ", eyes); }
    lk_status(view, any);
    if (eyes) return;                                         /* out of your own eyes none of it is in the way */
    if (seen && (any || effect)) lk_show(lp, lp, drawn, effect);
}
/* After the world has been drawn. */
static void locker_world(uint8_t *lp) {
    if (!g_lk_bones) return;
    lk_frame(lp);
    locker_yours(lp);
    others_world(lp);
}

/* ---- the wheel ------------------------------------------------------------------------------------------------------------------- */

static void tri(float x0, float y0, float x1, float y1, float x2, float y2, Color c) {
    typedef void (*color_fn)(void *, float, float, float, float);
    typedef void (*vertex_fn)(void *, float, float, float);
    if (!g_tess) return;
    CALL(color_fn, RVA_TESS_COLOR)(g_tess, c.r, c.g, c.b, c.a);
    vertex_fn v = CALL(vertex_fn, RVA_TESS_VERTEX);
    float turn = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);      /* the way round that rect() goes */
    v(g_tess, x0, y0, 0.0f);
    if (turn < 0.0f) { v(g_tess, x1, y1, 0.0f); v(g_tess, x2, y2, 0.0f); } else { v(g_tess, x2, y2, 0.0f); v(g_tess, x1, y1, 0.0f); }
}
/* A piece of a ring. Turns: 0 is up, a whole one is 1, clockwise. */
static void arc(float x, float y, float inner, float outer, float a0, float a1, Color c) {
    int n = (int)((a1 - a0) * 64.0f) + 1;
    for (int i = 0; i < n; i++) {
        float p = (a0 + (a1 - a0) * (float)i / (float)n) * 6.28318531f, q = (a0 + (a1 - a0) * (float)(i + 1) / (float)n) * 6.28318531f;
        float ps = lk_sine(p), pc = -cosine(p), qs = lk_sine(q), qc = -cosine(q);
        tri(x + ps * inner, y + pc * inner, x + ps * outer, y + pc * outer, x + qs * outer, y + qc * outer, c);
        tri(x + ps * inner, y + pc * inner, x + qs * outer, y + qc * outer, x + qs * inner, y + qc * inner, c);
    }
}

/* The colours of the skin, a small square of its picture at a time. */
static Color lk_skin(int u, int v, int w, int h, int ou, int ov, Color plain) {
    if (!g_lk.skin) return plain;
    int k = (int)g_lk.skin_w / 64, n = 0;
    float sum[3] = {0, 0, 0};
    for (int y = 0; y < h * k; y++) for (int x = 0; x < w * k; x++) {
        const uint8_t *c = 0;
        if (ou >= 0) { c = g_lk.skin + 4 * ((uint32_t)(ov * k + y) * g_lk.skin_w + (uint32_t)(ou * k + x)); if (c[3] < 128) c = 0; }
        if (!c) c = g_lk.skin + 4 * ((uint32_t)(v * k + y) * g_lk.skin_w + (uint32_t)(u * k + x));
        for (int i = 0; i < 3; i++) sum[i] += (float)c[i];
        n++;
    }
    float m = 1.0f / (255.0f * (float)n);
    return (Color){sum[0] * m, sum[1] * m, sum[2] * m, 1.0f};
}
static void lk_skin_find(uint8_t *lp) {
    g_lk.skin = 0;                                            /* each time anew: the game moves the picture when it makes a skin ready */
    uint64_t n;
    uint8_t *ref = PTR(lp, OFF_PLAYER_SKIN), *skin = readable(ref, 8) ? PTR(ref, 0) : 0;
    if (!readable(skin, SKIN_BYTES + 8)) return;
    uint32_t w = U32(skin, SKIN_WIDTH), h = U32(skin, SKIN_HEIGHT);
    uint8_t *px = PTR(skin, SKIN_PIXELS);
    if (U32(skin, SKIN_FORMAT) != 4 || w != h || (w != 64 && w != 128) || U64(skin, SKIN_BYTES) != (uint64_t)w * h * 4 || !readable(px, w * h * 4)) return;
    const char *shape = str_at(skin + SKIN_SHAPE, 128, &n);
    g_lk.slim = shape && contains(shape, n, "slim", 4);
    uint32_t k = w / 64;                                     /* a face that is not there: a look made of parts, drawn plainly */
    for (uint32_t y = 8; y < 16; y++) for (uint32_t x = 8; x < 16; x++) if (px[4 * (y * k * w + x * k) + 3] < 200) return;
    g_lk.skin = px; g_lk.skin_w = w; g_lk.skin_h = h;
}

static void lk_belly(const float *p, float *out) {
    Mat whole_;
    const float belly[3] = {0, 16.0f, 0};
    lk_turn(whole_.r, p[3], -p[4], -p[5]);
    for (int k = 0; k < 3; k++) whole_.t[k] = p[k];
    lk_put(&whole_, belly, out);
}
/* Where the six parts of a body are in this pose: body, head, right and left arm, right and left leg. From places on the straight body, in pixels. */
static void lk_bones_of(const Mat *view, const float *p, Mat *bone) {
    static const int8_t joints[6][3] = {{0, 24, 0}, {0, 24, 0}, {-5, 22, 0}, {5, 22, 0}, {-2, 12, 0}, {2, 12, 0}};
    static const uint8_t at[6] = {0, 9, 12, 15, 18, 21};
    Mat whole_, waist;
    lk_turn(whole_.r, p[3], -p[4], -p[5]);
    for (int k = 0; k < 3; k++) whole_.t[k] = p[k];
    lk_turn(waist.r, p[6], -p[7], -p[8]);
    for (int k = 0; k < 3; k++) waist.t[k] = (k == 1 ? 12.0f : 0.0f) - waist.r[3 * k + 1] * 12.0f;
    lk_mul(view, &whole_, &whole_);
    lk_mul(&whole_, &waist, &waist);
    for (int i = 0; i < 6; i++) {
        Mat m;
        float j[3] = {joints[i][0], joints[i][1], joints[i][2]}, back[3];
        if (i) lk_turn(m.r, p[at[i]], -p[at[i] + 1], -p[at[i] + 2]); else lk_turn(m.r, 0, 0, 0);
        m.t[0] = m.t[1] = m.t[2] = 0.0f;
        lk_put(&m, j, back);
        for (int k = 0; k < 3; k++) m.t[k] = j[k] - back[k];
        lk_mul(i < 4 ? &waist : &whole_, &m, &bone[i]);
    }
}
/* A little figure in this pose, its feet at x, y. */
static void lk_figure(float x, float y, float unit, float yaw, const float *p, float a) {
    static const int8_t boxes[6][6] = {{-4, 12, -2, 4, 24, 2}, {-4, 24, -4, 4, 32, 4}, {-8, 12, -2, -4, 24, 2}, {4, 12, -2, 8, 24, 2}, {-4, 0, -2, 0, 12, 2}, {0, 0, -2, 4, 12, 2}};
    static const uint8_t uv[6][4] = {{16, 16, 16, 32}, {0, 0, 32, 0}, {40, 16, 40, 32}, {32, 48, 48, 48}, {0, 16, 0, 32}, {16, 48, 0, 48}};
    static const float greys[6] = {0.42f, 0.78f, 0.62f, 0.62f, 0.26f, 0.26f};
    Mat view, bone[6];
    float order[6];
    lk_turn(view.r, 10.0f, yaw, 0.0f);
    view.t[0] = view.t[1] = view.t[2] = 0.0f;
    float mid_[3];                                            /* who jumps or lies down stays in the middle of the picture */
    lk_bones_of(&view, p, bone);
    lk_belly(p, mid_);
    y += (mid_[1] - 16.0f) * unit * 0.85f; x -= mid_[0] * unit * 0.85f;
    for (int i = 0; i < 6; i++) {
        float mid[3], c[3];
        for (int k = 0; k < 3; k++) mid[k] = (float)(boxes[i][k] + boxes[i][k + 3]) * 0.5f;
        lk_put(&bone[i], mid, c);
        order[i] = c[2];
    }
    for (int turn = 0; turn < 6; turn++) {
        int i = 0;
        for (int k = 1; k < 6; k++) if (order[k] < order[i]) i = k;
        order[i] = 1e9f;
        const int8_t *o = boxes[i];
        int w = o[3] - o[0], h = o[4] - o[1], d = o[5] - o[2];
        for (int face = 0; face < 6; face++) {
            int ax = face >> 1, u = ax == 0 ? 2 : 0, v = ax == 1 ? 2 : 1;
            float front = face & 1 ? bone[i].r[6 + ax] : -bone[i].r[6 + ax];
            if (front <= 0.01f) continue;
            float up = face & 1 ? bone[i].r[3 + ax] : -bone[i].r[3 + ax], lit = 0.74f + 0.26f * between(0.7f * front + 0.5f * up, 0.0f, 1.0f);
            int fine = i == 1 && face == 5 ? 8 : ax == 1 ? 1 : 4, across = i == 1 && face == 5 ? 8 : ax == 1 ? 1 : 2;      /* the face in full, the rest coarsely */
            int lu = o[u + 3] - o[u], lv = o[v + 3] - o[v];
            /* where that side is in the picture: top and bottom over it, then its right, its front, its left, its back */
            int su = face == 3 ? d : face == 2 ? d + w : face == 0 ? 0 : face == 5 ? d : face == 1 ? d + w : 2 * d + w, sv = ax == 1 ? 0 : d;
            for (int r = 0; r < fine; r++) for (int s = 0; s < across; s++) {
                float q[4][3];
                for (int n = 0; n < 4; n++) {
                    float l[3];
                    l[ax] = o[ax + (face & 1 ? 3 : 0)];
                    l[u] = (float)o[u] + (float)lu * (float)(s + (n == 1 || n == 2)) / (float)across;
                    l[v] = (float)o[v] + (float)lv * (float)(r + (n > 1)) / (float)fine;
                    lk_put(&bone[i], l, q[n]);
                }
                int pw = lu / across, ph = lv / fine, flip = face == 1 || face == 4;      /* seen from there, left and right are swapped */
                int pu = su + (flip ? lu - (s + 1) * pw : s * pw), pv = sv + (ax == 1 ? r * ph : lv - (r + 1) * ph);
                float g = greys[i];
                Color c = lk_skin(uv[i][0] + pu, uv[i][1] + pv, pw ? pw : 1, ph ? ph : 1, uv[i][2] + pu, uv[i][3] + pv, i == 1 && face == 5 && r == 4 && (s & 3) > 0 && (s & 3) < 3 ? INK : (Color){g, g * 0.97f, g * 0.94f, 1.0f});
                c.r *= lit; c.g *= lit; c.b *= lit; c.a = a;
                for (int n = 0; n < 4; n++) { q[n][0] = x + q[n][0] * unit; q[n][1] = y - q[n][1] * unit; }
                tri(q[0][0], q[0][1], q[1][0], q[1][1], q[2][0], q[2][1], c);
                tri(q[0][0], q[0][1], q[2][0], q[2][1], q[3][0], q[3][1], c);
            }
        }
        (void)h;
    }
}

/* The game catches the mouse, as long as no screen of its own is open: 20 times a second, and the cursor jumps to the middle each time. The client's
 * own hook there asks locker_mouse(), by way of cgui_should_block_mouse (see patch_yorune_26_71.py). */
static void lk_mouse(int catch) {
    typedef void (*mouse_fn)(void *);
    uint8_t *game = PTR(dll_base(), RVA_THE_GAME);
    if (readable(game, 8)) CALL(mouse_fn, catch ? RVA_CATCH_MOUSE : RVA_FREE_MOUSE)(game);
}
static void lk_shut(int pick) {
    lk_log(pick ? "wheel: picks " : "wheel: shut, was at ", g_lk.pointed, ", times the cursor was freed ", g_lk.frees);
    g_lk.open = g_lk.in_room = 0;
    if (g_lk.freed) { g_lk.freed = 0; lk_mouse(1); }
    if (pick && g_lk.pointed >= 0) lk_play(g_lk.slot[g_lk.pointed]);
}
static int lk_more(void) { for (int i = WHEEL_PAGE; i < WHEEL_SLOTS; i++) if (g_lk.slot[i] >= 0) return 1; return 0; }
/* asked by the menu's mouse filter: clicks are not for the game while the wheel is open */
static int locker_mouse(void) { return g_lk.open; }
/* a notch of the scroll wheel. 1: it was for the emotes */
static int locker_scroll(int up) { if (!g_lk.open) return 0; g_lk.scroll += up ? -1 : 1; return 1; }
/* The next emote on the wheel, over both pages. */
static void lk_step(int by) {
    int at = g_lk.pointed >= 0 ? g_lk.pointed : by > 0 ? WHEEL_SLOTS - 1 : 0;
    for (int i = 0; i < WHEEL_SLOTS; i++) { at = (at + by + WHEEL_SLOTS) % WHEEL_SLOTS; if (g_lk.slot[at] >= 0) break; }
    if (g_lk.slot[at] < 0) return;
    g_lk.pointed = at;
    if (g_lk.page != (at & WHEEL_PAGE)) { g_lk.page = at & WHEEL_PAGE; g_lk.grow = 0.35f; }
}
static void lk_open(uint8_t *lp) {
    g_lk.open = 1; g_lk.in_room = 0; g_lk.opened = g_lk.now; g_lk.stays = 0; g_lk.scroll = 0; g_lk.frees = 0; g_lk.was_right = g_lk.was_left = 1; g_lk.scrolled = 2; g_lk.grow = 0.0f;
    g_lk.page = 0; g_lk.pointed = -1;                         /* something is always picked: the last one, or the first there is */
    for (int i = 0; i < WHEEL_SLOTS && g_lk.latest >= 0 && g_lk.pointed < 0; i++) if (g_lk.slot[i] == g_lk.latest) { g_lk.pointed = i; g_lk.page = i & WHEEL_PAGE; }
    if (g_lk.pointed < 0) lk_step(1);
    lk_skin_find(lp);
    lk_log("wheel: open at ", g_lk.pointed, ", view ", lk_view(-1));
}

/* You look out of your own eyes, where none of it can be seen: say so for a moment. */
static void lk_hint(void) {
    float w, h;
    int any = WHO->walk >= 0;
    for (int i = 0; i < LK_WORN; i++) any |= WHO->worn[i] >= 0;
    if (!any || g_lk.open || g_lk.now > g_lk.hint_until || lk_view(-1) != 0 || !can_draw(&w, &h)) return;
    char second[40];
    int at = append(second, 0, sizeof second, "Press "), letter = (g_lk.key >= 'A' && g_lk.key <= 'Z') || (g_lk.key >= '0' && g_lk.key <= '9');
    if (letter) { second[at++] = (char)g_lk.key; second[at] = 0; } else at = append(second, at, sizeof second, "your emote key");
    append(second, at, sizeof second, " for emotes");
    const char *first = "Press F5 to see yourself";
    float a = text_width(first, 0.95f), b = text_width(second, 0.75f), wide = (a > b ? a : b) + 16.0f, tall = text_height(0.95f) + text_height(0.75f) + 10.0f, x = (w - wide) * 0.5f, y = h * 0.16f;
    draw_begin(); card(x, y, x + wide, y + tall); draw_end();
    text(x + 8.0f, y + 3.0f, first, 0.95f, INK);
    text(x + 8.0f, y + 5.0f + text_height(0.95f), second, 0.75f, GREY);
    flush();
}

#include "locker_others_26_71.h"
#include "locker_room_26_71.h"

/* Over the game's own screen, once a frame. */
static void locker_screen(uint8_t *lp) {
    /* as soon as the cursor is free, the game does not count as being played any more: from then on only the key itself says what to do */
    int usable = keys_usable(), is_down = U8(dll_base(), RVA_KEYS_DOWN + g_lk.key) != 0;
    if (!g_lk_bones || WHO->who != lp || !g_lk.read) return;
    int pictures = g_tell.n > 0;
    for (int i = 0; i < LK_WORN; i++) pictures |= WHO->worn[i] >= 0;
    if (pictures) sheet_fetch();
    lk_hint();
    int64_t held = g_lk.now - g_lk.opened;
    if (g_lk.open) {
        const uint8_t *keys = dll_base() + RVA_KEYS_DOWN;
        if (!g_lr.asking && (keys[27] || keys['E'] || keys['T'] || keys[13])) { g_lk.freed = 0; lk_shut(0); }      /* another screen of the game comes: the mouse is its business */
        else if ( (!g_lk.freed && !usable && held > 60)) { g_lk.freed = 0; lk_shut(0); }
        else if (held > 600000) lk_shut(0);                   /* forgotten */
    }
    if (is_down && !g_lk.was_down) {
        if (g_lk.open) { lk_shut(!g_lk.in_room); g_lk.was_down = 1; return; }      /* the second press takes what is picked */
        if (usable) { lk_open(lp); held = 0; }
    }
    if (!is_down && g_lk.open && !g_lk.stays) {
        if (held >= 260) lk_shut(1);                          /* held, and let go: that one */
        else if (g_lk.emote >= 0 && !g_lk.ending) { lk_shut(0); lk_stop(); }      /* a tap while one plays ends it */
        else g_lk.stays = 1;                                  /* a tap: it stays open, and a click picks */
    }
    g_lk.was_down = (uint8_t)is_down;
    uint8_t *ci = PTR(dll_base(), RVA_CLIENT_INSTANCE), *gui = readable(ci, 0x680) ? PTR(ci, OFF_CI_GUI) : 0;
    if (!g_lk.open || !readable(gui, 0x58)) return;
    float w = F32(gui, 0x50), h = F32(gui, 0x54);
    if (!(w > 50.0f && h > 50.0f)) return;
    if (usable && (g_lk.stays || held > 120)) { g_lk.freed = 1; g_lk.frees++; lk_mouse(0); }      /* once: the client keeps the game from taking it back */
    float rw = F32(gui, 0x40), rh = F32(gui, 0x44), mx = F32(ci, OFF_CI_CURSOR_POS) * (rw > 1.0f ? w / rw : 1.0f), my = F32(ci, OFF_CI_CURSOR_POS + 4) * (rh > 1.0f ? h / rh : 1.0f);
    if (g_lk.in_room) {
        int answer = room_draw(lp, w, h, mx, my);
        if (answer == 1) lk_shut(0);
        if (answer == 2) { g_lk.in_room = 0; g_lk.grow = 0.35f; g_lk.scrolled = 2; g_lk.was_left = g_lk.was_right = 1; }
        return;
    }
    lk_skin_find(lp);
    for (; g_lk.scroll; ) { int by = g_lk.scroll > 0 ? 1 : -1; g_lk.scroll -= by; lk_step(by); g_lk.scrolled = 2; }
    int click = left_down(), clicked = click && !g_lk.was_left;
    g_lk.was_left = (uint8_t)click;
    if (g_lk.freed && held > 200) {
        float size = between((w < h ? w : h) * 0.37f, 60.0f, 170.0f), x = mx - w * 0.5f, y = my - h * 0.5f, far = root(x * x + y * y);
        int turn = right_held();
        if (turn && !g_lk.was_right && lk_more()) {
            int there = g_lk.page ^ WHEEL_PAGE;
            g_lk.pointed = there ? WHEEL_PAGE - 1 : WHEEL_SLOTS - 1; lk_step(1);      /* the first one over there */
            g_lk.page = there; g_lk.grow = 0.35f; g_lk.scrolled = 2;
        }
        g_lk.was_right = (uint8_t)turn;
        if (g_lk.scrolled == 2) { g_lk.scrolled = 1; g_lk.from_x = x; g_lk.from_y = y; }
        if (g_lk.scrolled && size_of(x - g_lk.from_x) + size_of(y - g_lk.from_y) > 5.0f) g_lk.scrolled = 0;      /* the mouse moves: now it points */
        if (!g_lk.scrolled) g_lk.pointed = -1;
        if (!g_lk.scrolled && far > size * 0.30f) {
            float best = -2.0f;
            for (int i = 0; i < WHEEL_PAGE; i++) {
                float t = 6.28318531f * (float)i / WHEEL_PAGE, dot = (x * lk_sine(t) - y * cosine(t)) / far;
                if (dot > best) { best = dot; g_lk.pointed = g_lk.page + i; }
            }
            if (g_lk.slot[g_lk.pointed] < 0) g_lk.pointed = -1;
        }
    }
    float b[4];
    lk_button(w, h, b);
    g_lk.on_button = (uint8_t)(g_lk.freed && held > 200 && room_in(mx, my, b[0], b[1], b[2], b[3]));
    if (clicked && g_lk.on_button) { room_open(); return; }
    if (clicked && g_lk.pointed >= 0) { lk_shut(1); return; }
    lk_wheel(w, h);
}
/* The way to the Locker: a card on the left of the wheel. */
static void lk_button(float w, float h, float *b) {
    float size = between((w < h ? w : h) * 0.37f, 60.0f, 170.0f), wide = between(size * 0.62f, 44.0f, 90.0f), tall = wide * 1.15f, x = w * 0.5f - size * 1.48f - wide;
    if (x < 6.0f) x = 6.0f;
    b[0] = x; b[1] = (h - tall) * 0.5f; b[2] = x + wide; b[3] = b[1] + tall;
}
static void lk_wheel(float w, float h) {
    float b[4];
    lk_button(w, h, b);
    g_lk.grow = between(g_lk.grow + g_lk.dt * 9.0f, 0.0f, 1.0f);
    float e = lk_ease(g_lk.grow), x = w * 0.5f, y = h * 0.5f, size = between((w < h ? w : h) * 0.37f, 60.0f, 170.0f) * (0.86f + 0.14f * e), inner = size * 0.34f;
    Color ink = INK, paper = PAPER, red = RED, dim = INK;
    ink.a = e; paper.a = 0.93f * e; red.a = e; dim.a = 0.34f * e;
    draw_begin();
    rect(0, 0, w, h, dim);
    arc(x, y, 0.0f, size + 1.6f, 0.0f, 1.0f, ink);
    for (int i = 0; i < WHEEL_PAGE; i++) {
        float mid = (float)i / WHEEL_PAGE, half = 0.5f / WHEEL_PAGE - 0.0035f;
        int on = g_lk.page + i == g_lk.pointed;
        arc(x, y, inner, size + (on ? 4.0f : 0.0f), mid - half, mid + half, on ? red : paper);
    }
    arc(x, y, 0.0f, inner - 3.6f, 0.0f, 1.0f, paper);
    for (int i = 0; i < WHEEL_PAGE; i++) {
        if (g_lk.slot[g_lk.page + i] < 0) continue;
        const LClip *c = &LK_EMOTE(g_lk.slot[g_lk.page + i])->clip;
        float a = 6.28318531f * (float)i / WHEEL_PAGE, r = (inner + size) * 0.5f, pose[24], still = (float)c->length * (float)c->best * 0.0001f;
        int on = g_lk.page + i == g_lk.pointed;
        lk_pose(c, on ? g_lk.clock : still, pose);
        lk_figure(x + lk_sine(a) * r, y - cosine(a) * r + size * 0.145f, size * (on ? 0.0112f : 0.0098f), 22.0f, pose, e);
    }
    room_button(b[0], b[1], b[2], b[3], g_lk.on_button, 0);
    draw_end();
    if (lk_room()) { draw_begin(); room_mirror(b[0] + 3.0f, b[1] + 2.0f, b[2] - 3.0f, b[3] - text_height(0.85f) - 4.0f, e); draw_end(); }
    const char *name = g_lk.pointed >= 0 ? LK_EMOTE(g_lk.slot[g_lk.pointed])->name : 0;
    float s = size / 150.0f;
    for (int i = 0; i < WHEEL_PAGE; i++) {                   /* the names stand around the wheel */
        if (g_lk.slot[g_lk.page + i] < 0) continue;
        const char *word = tr(LK_EMOTE(g_lk.slot[g_lk.page + i])->name);
        float a = 6.28318531f * (float)i / WHEEL_PAGE, wide = text_width(word, 0.92f * s), tall = text_height(0.92f * s), tx = x + lk_sine(a) * (size + 9.0f * s), ty = y - cosine(a) * (size + 11.0f * s) - tall * 0.5f;
        float side = lk_sine(a);
        Color c = g_lk.page + i == g_lk.pointed ? RED : PAPER;
        c.a = e;
        text(side > 0.3f ? tx : side < -0.3f ? tx - wide : tx - wide * 0.5f, ty, word, 0.92f * s, c);
    }
    room_word((b[0] + b[2]) * 0.5f, b[3] - text_height(0.85f) - 2.5f, b[2] - b[0] - 6.0f, "Locker", 0.85f, g_lk.on_button ? PAPER : ink, 1);
    const char *in = tr(name ? name : "Emotes");
    float most = (inner - 8.0f) * 2.0f, big = 1.1f * s, wide = text_width(in, big);
    if (wide > most) { big *= most / wide; wide = most; }
    text(x - wide * 0.5f, y - text_height(big) * 0.5f, in, big, ink);
    {                                                         /* how it works, and which page */
        const char *how = "Scroll or point, then click", *page = g_lk.page ? "Page 2 of 2  -  right click for the other one" : "Page 1 of 2  -  right click for more";
        Color c = PAPER;
        c.a = e;
        float under = y + size + 24.0f * s;
        text(x - text_width(how, 0.85f * s) * 0.5f, under, how, 0.85f * s, c);
        if (lk_more()) text(x - text_width(page, 0.75f * s) * 0.5f, under + text_height(0.85f * s) + 1.0f, page, 0.75f * s, c);
    }
    flush();
}

/* Runs while the client sets itself up. */
static void locker_start(void) {
    g_lk.last_view = -1;
    typedef int (*hook_fn)(void *, void *, void **);
    uint32_t bones = ROOMY(MC_BONES);
    if (!bones || g_lk_bones) return;                         /* a zero: the updater did not find it in this game */
    if (CALL(hook_fn, RVA_HOOK_CREATE)(game_base() + bones, (void *)lk_bones, (void **)&g_lk_bones)) g_lk_bones = 0;
    uint32_t place = ROOMY(MC_PLACE_BONES);
    if (!place || !g_lk_bones || g_lk_place) return;
    if (CALL(hook_fn, RVA_HOOK_CREATE)(game_base() + place, (void *)lk_place, (void **)&g_lk_place)) g_lk_place = 0;
}
