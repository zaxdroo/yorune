/*
 * AimAssist: helps you aim while you fight with a sword. It turns the camera towards whoever is nearest to your crosshair,
 * a little every frame, and only as far as their body begins: once you are on them it leaves you alone, and when you pull
 * the mouse the other way it does not hold on. It never clicks for you. Who may be aimed at (friends, teams, dead ones) is
 * decided by the client, as for Killaura.
 */
#define RVA_IS_VALID_TARGET  0x001260u   /* (actor, with mobs) */
#define AA_SWORD             0x60u
#define AA_CLICK             0x61u
#define AA_MOBS              0x62u
#define AA_VERTICAL          0x63u
#define AA_STRENGTH          0x64u
#define AA_RANGE             0x68u
#define AA_ANGLE             0x6Cu

static struct {
    uint8_t *lp, *who;
    uint32_t id;
    float pitch, yaw;                                         /* where the camera was left */
    uint8_t left;                                             /* are those two set? */
    float at, runs;                                           /* the direction they are in, and how fast it changes, in degrees a second */
    uint32_t of;                                              /* ... of whom */
} g_aim;

static void aim_stop(void *self) { (void)self; g_aim.lp = g_aim.who = 0; g_aim.left = 0; }

static int aim_holds_sword(uint8_t *lp) {
    Hotbar h;
    uint64_t n;
    if (!hotbar(lp, &h)) return 0;
    uint8_t *item = item_of(stack_in(&h, I32(h.supplies, 0x10)));
    const char *s = item ? item_name(item, &n) : 0;
    return s && ends(s, n, "sword");
}

/* Is that one still there? Between two ticks someone may have left. */
static float *aim_box(uint8_t *lp, uint8_t *who, uint32_t id) {
    uint8_t *owner = element(pool(PTR(lp, OFF_REGISTRY), MC_ACTOR_OWNERS), id, 8);
    if (!who || !owner || *(uint8_t **)owner != who || U8(who, OFF_REMOVED)) return 0;
    float *box = (float *)PTR(who, OFF_BOX);
    return readable(box, 24) ? box : 0;
}

static int aim_eyes(uint8_t *lp, float *eye) {
    float *box = (float *)PTR(lp, OFF_BOX);
    if (!readable(box, 24)) return 0;
    eye[0] = (box[0] + box[3]) * 0.5f;
    eye[1] = box[4] - 0.18f;
    eye[2] = (box[2] + box[5]) * 0.5f;
    return 1;
}

/* How far the camera has to turn until it looks at the body: {up or down, sideways}. The distance to the box, or -1. */
static float aim_off(const float *eye, const float *box, const float *turn, float *off) {
    float dx = (box[0] + box[3]) * 0.5f - eye[0], dz = (box[2] + box[5]) * 0.5f - eye[2], flat = root(dx * dx + dz * dz), d = 0.0f;
    if (!(flat > 0.05f && flat < 100.0f)) return -1.0f;       /* right above or below: no direction to turn to */
    float half = turn_of((box[3] - box[0]) * 0.5f * 0.6f, flat), tall = box[4] - box[1];
    off[1] = wrapped(turn_of(dz, dx) - 90.0f - turn[1]);
    off[1] = off[1] > half ? off[1] - half : off[1] < -half ? off[1] + half : 0.0f;
    float high = -turn_of(box[1] + tall * 0.85f - eye[1], flat), low = -turn_of(box[1] + tall * 0.35f - eye[1], flat);
    off[0] = turn[0] < high ? high - turn[0] : turn[0] > low ? low - turn[0] : 0.0f;
    for (int k = 0; k < 3; k++) {
        float out = eye[k] < box[k] ? box[k] - eye[k] : eye[k] > box[k + 3] ? eye[k] - box[k + 3] : 0.0f;
        d += out * out;
    }
    return root(d);
}

static void aim_tick(void *self, void *gm) {
    typedef uint8_t (*valid_fn)(void *, uint8_t);
    uint8_t *lp = local_player(), *was = g_aim.who;
    float eye[3], turn[2], best = 1e9f;
    if (!lp || PTR(gm, 8) != lp) return;
    if (g_aim.lp != lp) { aim_stop(self); was = 0; }
    g_aim.lp = lp;
    g_aim.who = 0;
    if (!keys_usable() || !camera_angles(lp, turn) || !aim_eyes(lp, eye) || (U8(self, AA_SWORD) && !aim_holds_sword(lp)) || (U8(self, AA_CLICK) && !left_down())) return;
    float range = F32(self, AA_RANGE), widest = F32(self, AA_ANGLE) * 0.5f;
    int n = everyone(lp, g_all, 512);
    for (int i = 0; i < n; i++) {
        uint8_t *a = g_all[i].actor;
        float off[2], *box = a != lp ? (float *)PTR(a, OFF_BOX) : 0;
        if (!readable(box, 24)) continue;
        float far = aim_off(eye, box, turn, off);
        if (far < 0.0f || far > range) continue;
        float angle = root(off[0] * off[0] + off[1] * off[1]);
        if (angle > widest) continue;
        if (a == was) angle *= 0.6f;                          /* no jumping to and fro between two */
        angle += far;                                         /* of two in one direction, the nearer */
        if (angle >= best || !CALL(valid_fn, RVA_IS_VALID_TARGET)(a, U8(self, AA_MOBS)) || !server_sees(lp, eye, box)) continue;
        best = angle;
        g_aim.who = a;
        g_aim.id = U32(a, OFF_ENTITY);
    }
    float *box = g_aim.who ? (float *)PTR(g_aim.who, OFF_BOX) : 0;
    if (!box) { g_aim.of = 0; return; }
    float at = turn_of((box[2] + box[5]) * 0.5f - eye[2], (box[0] + box[3]) * 0.5f - eye[0]);
    if (g_aim.of != g_aim.id) g_aim.runs = 0.0f;
    else g_aim.runs += (between(wrapped(at - g_aim.at) * 20.0f, -300.0f, 300.0f) - g_aim.runs) * 0.4f;
    g_aim.of = g_aim.id;
    g_aim.at = at;
}

static float aim_follow(float off, float strength) { return off * g_aim.runs > 0.0f ? g_aim.runs * between(strength * 0.15f, 0.0f, 0.95f) : 0.0f; }

static void aim_world(void *self) {                           /* every frame */
    uint8_t *lp = local_player();
    float eye[3], off[2], turn[2], *box;
    if (!lp || lp != g_aim.lp || !camera_angles(lp, turn) || !g_aim.who || !keys_usable() || !(box = aim_box(lp, g_aim.who, g_aim.id)) || !aim_eyes(lp, eye) || aim_off(eye, box, turn, off) < 0.0f) {
        g_aim.left = 0;
        return;
    }
    float time = between(F32(dll_base(), RVA_DELTA_TIME), 0.001f, 0.05f), strength = F32(self, AA_STRENGTH);
    float share = between(strength * 1.3f * time, 0.0f, 0.5f), most = strength * 40.0f * time;
    float own[2] = {turn[0] - g_aim.pitch, wrapped(turn[1] - g_aim.yaw)};       /* what your mouse did since */
    float after = aim_follow(off[1], strength) * time;             /* someone running away from the crosshair: keep up with them */
    if (!U8(self, AA_VERTICAL)) off[0] = 0.0f;
    for (int k = 0; k < 2; k++) {
        float add = between(off[k] * share + (k ? after : 0.0f), -most, most);
        if (size_of(add) > size_of(off[k])) add = off[k];
        if (g_aim.left && own[k] * off[k] < 0.0f && size_of(own[k]) > 40.0f * time) add = 0.0f;       /* you want to go elsewhere */
        off[k] = add;
    }
    off[0] = between(turn[0] + off[0], -89.0f, 89.0f) - turn[0];
    float by[2] = {-off[0], off[1]};
    if (by[0] != 0.0f || by[1] != 0.0f) turn_camera(lp, by);
    g_aim.pitch = turn[0] + off[0];
    g_aim.yaw = wrapped(turn[1] + off[1]);
    g_aim.left = 1;
}
