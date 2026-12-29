/*
 * Hitbox Bow & Crossbow Extension + Singleplayer Fly Sync for the client, 26.71
 *
 * Hooks Hitbox::onSendPacket (Hitbox::vtable + 0xd8 = 0x1803187a8).
 * Compiled as a standalone position-independent blob mounted at RVA 0x41C000
 * (.hbext RWX section). All references into the client are computed relative to the
 * runtime DLL base (ASLR-safe, zero new PE relocations required).
 *
 * Behavior:
 *   When Hitbox is enabled and the local player holds a bow (drawing or
 *   within 4 ticks of release) or crossbow, tests the player's crosshair ray
 *   AND predicted ballistic arrow arc against every valid target's expanded
 *   Hitbox AABB (using Hitbox->mWidth, Hitbox->mHeight, Hitbox->mMobs) out to
 *   80 blocks. If a target's expanded hitbox is intersected, silently adjusts
 *   the outgoing PlayerAuthInputPacket (0x90) / MovePlayerPacket (0x13)
 *   rotation to the exact drag-compensated ballistic angle that hits the
 *   target's real hitbox center (with light velocity lead for moving targets).
 */

#include <stdint.h>

#define HBEXT_ENTRY_RVA     0x41C000u

/* Verified addresses in the client */
#define RVA_CLIENT_INSTANCE 0x3BA1D0u   /* ClientInstance** */
#define RVA_MINECRAFT_GAME  0x3BA1C8u   /* MinecraftGame** */
#define RVA_GAME_DATA       0x3BA1C0u   /* GameData* (forEachEntity this) */
#define RVA_FOREACH_ENTITY  0x09D160u   /* GameData::forEachEntity(GameData*, std::function*) */
#define RVA_CAN_USE_KEYS    0x09CDE0u   /* GameData::canUseMoveKeys() */
#define RVA_IS_RCLICK_DOWN  0x09CE40u   /* GameData::isRightClickDown() */
#define RVA_IS_VALID_TARGET 0x001260u   /* Target::isValidTarget(Actor*, bool includeMobs) */
#define RVA_FLY_ON_TICK     0x1723C0u   /* original Fly::onTick(Fly*, GameMode*) */
#define RVA_FLY_ON_ENABLE   0x1721B0u   /* original Fly::onEnable(Fly*) */
#define RVA_FLY_ON_DISABLE  0x173360u   /* original Fly::onDisable(Fly*) */

/* MC 26.71 struct offsets */
#define OFF_CI_GET_LP_VT    0x68u       /* ClientInstance::getLocalPlayer */
#define OFF_MG_SERVER_INST  0x16B8u     /* MinecraftGame::mServerInstance (NULL on multiplayer) */
#define OFF_SI_MINECRAFT    0xC0u       /* ServerInstance::mMinecraft */
#define OFF_MC_GAME_SESSION 0xE0u       /* Minecraft::mGameSession */
#define OFF_LEVEL_FETCH_VT  0x1F0u      /* Level::fetchEntity(ActorUniqueID, bool) */
#define OFF_ACTOR_SV        0x248u      /* StateVectorComponent* {pos[3], prevPos[3], vel[3]} */
#define OFF_ACTOR_AABB      0x250u      /* AABBShapeComponent* {min[3], max[3], width, height} */
#define OFF_PLAYER_SUPPLIES 0x5F8u      /* PlayerInventory* */
/* A game number that must have room to grow: always stored in four bytes, so the updater can change it. */
#define ROOMY(n) ({ uint32_t v_; __asm__("movl %1, %0" : "=r"(v_) : "i"(n)); v_; })
#define OFF_CI_MINECRAFT    0x1E0u
#define OFF_CI_SENDER       0x200u
#define OFF_MC_REGISTRY     0x130u
#define OFF_ACTOR_ROT       0x258u
#define VT_SWING            0x368u
#define VT_SPRINT           0x470u
#define VT_ATTACK           0x78u
#define VT_RELEASE          0x80u
#define OFF_SUPPLIES_SLOT   0x10u       /* int32_t mSelectedSlot */
#define OFF_SUPPLIES_INV    0xB8u       /* Inventory* (Container*) */
#define OFF_CONT_GET_ITEM   0x38u       /* Container::getItem(int) */
#define OFF_STACK_ITEM_WEAK 0x08u       /* WeakPtr<Item> -> Item** */
#define OFF_ITEM_RAWNAME    0xD8u       /* std::string mRawNameId.mStr (size +0xE8, cap +0xF0) */

/* EnTT component type hashes */
#define ENTT_SERVER_LEVEL   0x5649B5F8u /* stride 8 (ServerLevel*) */
#define ENTT_ACTOR_UID      0x18F957AFu /* stride 8 (int64_t ActorUniqueID) */
#define ENTT_ABILITIES      0x68B75D48u /* stride 0x5B8 (AbilitiesComponent) */

#define OFF_FLY_SPEED       0x6Cu       /* float Fly::speed */
#define OFF_FLY_MODE        0xC0u       /* int32_t Fly::mode (0=Creative) */

#define OFF_HB_MOBS         0x60u       /* uint8_t */
#define OFF_HB_HEIGHT       0x64u       /* float */
#define OFF_HB_WIDTH        0x68u       /* float */

#define PI_F        3.14159265358979323846f
#define HALF_PI_F   1.57079632679489661923f
#define TWO_PI_F    6.28318530717958647692f
#define DEG2RAD_F   0.01745329251994329577f
#define RAD2DEG_F   57.2957795130823208768f

typedef struct {
    uint8_t has_target;
    uint8_t pad0;
    uint8_t pad1;
    uint8_t pad2;
    float   aim_pitch;
    float   aim_yaw;
    int32_t bow_draw_ticks;
    int32_t last_bow_ticks;
    int32_t release_grace;
} GlobalState;

typedef struct {
    void   *saved_sp;
    uint8_t saved;
    uint8_t flying_type;
    uint8_t flying_val;
    uint8_t mayfly_type;
    uint8_t mayfly_val;
    uint8_t speed_type;
    uint8_t pad0;
    uint8_t pad1;
    float   speed_val;
} FlySpState;

static GlobalState g_state;
static FlySpState  g_fly_sp;

/* Forward declarations for fixed-offset .text.entry jump trampoline table */
void hitbox_on_send_packet(void *self, void *pkt);
void fly_sp_on_tick(void *self, void *gm);
void fly_sp_on_enable(void *self);
void fly_sp_on_disable(void *self);
void kb_on_mouse_click(int button, uint8_t is_down);
void kb_post_render_flush(void);
void kb_mod_row_tramp(void);
void kb_settings_row_tramp(void);
uint8_t kb_keyhook_keydown(int vk, uint8_t *cancel);
void *freecam_get_camera_comp(void *ci);
void freecam_update_dt_and_level_render(void *modmgr);
void freecam_on_enable(void *self);
void freecam_on_tick(void *self, void *gm);
void freecam_on_move(void *self, uint8_t *mic);
uint8_t freecam_hook48_should_uncull(void);
void freecam_on_level_render(void *self);
void automace_register(void *modmgr);
void hitbox_expand_smart(void *hitbox_mod);

__attribute__((naked, section(".text.entry")))
void hbext_entry_table(void) {
    __asm__(
        ".p2align 3\n"
        "jmp hitbox_on_send_packet\n"   /* +0x00: Hitbox::vtable + 0xd8 */
        ".p2align 3\n"
        "jmp fly_sp_on_tick\n"          /* +0x08: Fly::vtable + 0x40 */
        ".p2align 3\n"
        "jmp fly_sp_on_enable\n"        /* +0x10: Fly::vtable + 0x58 */
        ".p2align 3\n"
        "jmp fly_sp_on_disable\n"       /* +0x18: Fly::vtable + 0x60 */
        ".p2align 3\n"
        "jmp kb_on_mouse_click\n"       /* +0x20: ClickGUI::onMouseClickUpdate (0x180013720) */
        ".p2align 3\n"
        "jmp kb_post_render_flush\n"    /* +0x28: ClickGUI::render flush (0x1801f1e47) */
        ".p2align 3\n"
        "jmp kb_mod_row_tramp\n"        /* +0x30: ClickGUI::renderCategory mod row (0x1801ed54b) */
        ".p2align 3\n"
        "jmp kb_settings_row_tramp\n"   /* +0x38: ClickGUI::renderCategory settings end (0x1801ef2bc) */
        ".p2align 3\n"
        "jmp kb_keyhook_keydown\n"      /* +0x40: KeyHook keydown capture (0x1800afa78) */
        ".p2align 3\n"
        "jmp freecam_get_camera_comp\n" /* +0x48: CameraHelper replacement (0x18004d250) */
        ".p2align 3\n"
        "jmp freecam_update_dt_and_level_render\n" /* +0x50: Hook [1] deltaTime + onLevelRender (0x1800a7fe0) */
        ".p2align 3\n"
        "jmp freecam_on_enable\n"       /* +0x58: Freecam::vtable + 0x58 (onEnable) */
        ".p2align 3\n"
        "jmp freecam_on_tick\n"         /* +0x60: Freecam::vtable + 0x40 (onTick) */
        ".p2align 3\n"
        "jmp freecam_on_move\n"         /* +0x68: Freecam::vtable + 0x88 (onMove) */
        ".p2align 3\n"
        "jmp freecam_hook48_should_uncull\n" /* +0x70: Hook [48] visibility bypass (Xray || Freecam) */
        ".p2align 3\n"
        "jmp freecam_on_level_render\n" /* +0x78: Freecam::vtable + 0x80 (clean yaw + keyMap controls) */
        ".p2align 3\n"
        "jmp automace_register\n"       /* +0x80: ModuleManager::initModules tail (0x1801ec773) */
        ".p2align 3\n"
        "jmp hitbox_expand_smart\n"     /* +0x88: Hook [56] Hitbox::expandAll wrapper (0x1800a17a0) */
    );
}

static inline uint8_t *get_dll_base(void) {
    uint8_t *p;
    __asm__("leaq hbext_entry_table(%%rip), %0" : "=r"(p));
    return p - HBEXT_ENTRY_RVA;
}

static inline float my_fabsf(float x) {
    return x < 0.0f ? -x : x;
}

static inline float my_sqrtf(float x) {
    if (x <= 0.0f) return 0.0f;
    float r;
    __asm__("sqrtss %1, %0" : "=x"(r) : "x"(x));
    return r;
}

static float my_sinf(float x) {
    /* Range reduce to [-pi, pi] */
    int k = (int)(x * (1.0f / TWO_PI_F) + (x >= 0.0f ? 0.5f : -0.5f));
    x -= (float)k * TWO_PI_F;
    if (x > HALF_PI_F) x = PI_F - x;
    else if (x < -HALF_PI_F) x = -PI_F - x;
    float x2 = x * x;
    return x * (1.0f + x2 * (-0.16666667f + x2 * (0.0083333310f + x2 * (-0.00019840874f + x2 * 2.7525562e-6f))));
}

static float my_cosf(float x) {
    return my_sinf(x + HALF_PI_F);
}

static float my_atanf(float z) {
    /* Accurate minimax polynomial on [0, 1] with reciprocal reduction */
    float az = my_fabsf(z);
    int recip = 0;
    if (az > 1.0f) {
        az = 1.0f / az;
        recip = 1;
    }
    float t2 = az * az;
    float r = az * (0.99999933f + t2 * (-0.33329856f + t2 * (0.19946536f + t2 * (-0.13908534f + t2 * (0.096420044f + t2 * (-0.055909886f + t2 * (0.021861229f - 0.0040540580f * t2)))))));
    if (recip) r = HALF_PI_F - r;
    return z < 0.0f ? -r : r;
}

static float my_atan2f(float y, float x) {
    if (x > 0.0f) return my_atanf(y / x);
    if (x < 0.0f) return (y >= 0.0f) ? (my_atanf(y / x) + PI_F) : (my_atanf(y / x) - PI_F);
    if (y > 0.0f) return HALF_PI_F;
    if (y < 0.0f) return -HALF_PI_F;
    return 0.0f;
}

/* Ray / segment slab intersection against AABB [bmin, bmax] for t in [t_lo, t_hi].
 * Returns 1 if hit (and writes entry t to *out_t), 0 otherwise. */
static int ray_aabb_hit(
    float ox, float oy, float oz,
    float dx, float dy, float dz,
    float minx, float miny, float minz,
    float maxx, float maxy, float maxz,
    float t_lo, float t_hi, float *out_t
) {
    float tmin = t_lo;
    float tmax = t_hi;
    float o[3] = { ox, oy, oz };
    float d[3] = { dx, dy, dz };
    float b0[3] = { minx, miny, minz };
    float b1[3] = { maxx, maxy, maxz };

    for (int i = 0; i < 3; i++) {
        if (my_fabsf(d[i]) < 1e-6f) {
            if (o[i] < b0[i] || o[i] > b1[i]) return 0;
        } else {
            float inv = 1.0f / d[i];
            float t1 = (b0[i] - o[i]) * inv;
            float t2 = (b1[i] - o[i]) * inv;
            if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
            if (t1 > tmin) tmin = t1;
            if (t2 < tmax) tmax = t2;
            if (tmin > tmax) return 0;
        }
    }
    *out_t = tmin;
    return 1;
}

/* Ballistic arrow arc intersection test (Minecraft Bedrock drag=0.99, g=0.05) */
static int arc_aabb_hit(
    float ox, float oy, float oz,
    float vx, float vy, float vz,
    float minx, float miny, float minz,
    float maxx, float maxy, float maxz,
    float *out_ticks
) {
    float px = ox, py = oy, pz = oz;
    for (int tick = 0; tick < 55; tick++) {
        float t_seg = 0.0f;
        if (ray_aabb_hit(px, py, pz, vx, vy, vz, minx, miny, minz, maxx, maxy, maxz, 0.0f, 1.0f, &t_seg)) {
            *out_ticks = (float)tick + t_seg;
            return 1;
        }
        px += vx;
        py += vy;
        pz += vz;
        vx *= 0.99f;
        vy = vy * 0.99f - 0.05f;
        vz *= 0.99f;
        if (py < miny - 12.0f && vy < 0.0f) break;
    }
    return 0;
}

typedef struct {
    uint8_t *dll_base;
    void    *lp;
    float    eye_x, eye_y, eye_z;
    float    spawn_y;
    float    dir_x, dir_y, dir_z;
    float    speed;
    float    hb_width;
    float    hb_height;
    uint8_t  mobs;
    uint8_t  best_found;
    void    *best_ent;
    float    best_cx, best_cy, best_cz;
    float    best_score;
} SearchCtx;

/* MSVC std::function SBO-compatible layout (64 bytes, _Impl ptr at +0x38, _Do_call at vt+0x10) */
typedef struct {
    void     **vt;
    SearchCtx *ctx;
    uint64_t   pad[5];
    void      *self_ptr;
} FakeStdFunc;

static void hitbox_bow_entity_cb(void *fn_obj, void **actor_ptr, uint8_t *is_regular) {
    (void)is_regular;
    FakeStdFunc *fn = (FakeStdFunc *)fn_obj;
    SearchCtx *ctx = fn->ctx;
    void *ent = *actor_ptr;
    if (!ent || ent == ctx->lp) return;

    typedef uint8_t (*is_valid_fn)(void *, uint8_t);
    is_valid_fn is_valid = (is_valid_fn)(ctx->dll_base + RVA_IS_VALID_TARGET);
    if (!is_valid(ent, ctx->mobs)) return;

    float *box = *(float **)((uint8_t *)ent + OFF_ACTOR_AABB);
    if (!box) return;

    float cx = 0.5f * (box[0] + box[3]);
    float cy = 0.5f * (box[1] + box[4]);
    float cz = 0.5f * (box[2] + box[5]);

    float rx = cx - ctx->eye_x;
    float ry = cy - ctx->eye_y;
    float rz = cz - ctx->eye_z;
    float dist_sq = rx * rx + ry * ry + rz * rz;
    if (dist_sq < 0.25f || dist_sq > 6400.0f) return;

    /* Build expanded Hitbox AABB centered on entity's true center */
    float w = ctx->hb_width > box[6] ? ctx->hb_width : box[6];
    float h = ctx->hb_height > box[7] ? ctx->hb_height : box[7];
    if (w < 0.6f) w = 0.6f;
    if (h < 1.8f) h = 1.8f;
    float hw = 0.5f * w;
    float hh = 0.5f * h;

    float minx = cx - hw, maxx = cx + hw;
    float miny = cy - hh, maxy = cy + hh;
    float minz = cz - hw, maxz = cz + hw;

    int hit = 0;
    float t_hit = 0.0f;

    /* 1. Direct crosshair ray against expanded hitbox */
    if (ray_aabb_hit(ctx->eye_x, ctx->eye_y, ctx->eye_z,
                     ctx->dir_x, ctx->dir_y, ctx->dir_z,
                     minx, miny, minz, maxx, maxy, maxz,
                     0.0f, 80.0f, &t_hit)) {
        hit = 1;
    }

    /* 2. Ballistic arrow arc against expanded hitbox (handles aiming high at long range) */
    if (!hit) {
        float t_arc = 0.0f;
        if (arc_aabb_hit(ctx->eye_x, ctx->spawn_y, ctx->eye_z,
                         ctx->dir_x * ctx->speed, ctx->dir_y * ctx->speed, ctx->dir_z * ctx->speed,
                         minx, miny, minz, maxx, maxy, maxz, &t_arc)) {
            hit = 1;
        }
    }

    if (!hit) return;

    /* Score: perpendicular distance from entity center to crosshair ray (prefer most centered target) */
    float proj = rx * ctx->dir_x + ry * ctx->dir_y + rz * ctx->dir_z;
    if (proj < 0.0f) proj = 0.0f;
    float px = rx - proj * ctx->dir_x;
    float py = ry - proj * ctx->dir_y;
    float pz = rz - proj * ctx->dir_z;
    float score = (px * px + py * py + pz * pz) + 0.002f * dist_sq;

    if (!ctx->best_found || score < ctx->best_score) {
        ctx->best_found = 1;
        ctx->best_score = score;
        ctx->best_ent = ent;
        ctx->best_cx = cx;
        ctx->best_cy = cy;
        ctx->best_cz = cz;
    }
}

/* Solve drag-compensated ballistic elevation angle theta (radians, +up) for Bedrock arrow */
static int solve_ballistic_pitch(float horiz, float dy, float v, float *out_pitch_deg) {
    if (horiz < 0.05f) {
        *out_pitch_deg = dy >= 0.0f ? -89.0f : 89.0f;
        return 1;
    }
    const float g = 0.05f;
    float v2 = v * v;
    float v4 = v2 * v2;
    float disc = v4 - g * (g * horiz * horiz + 2.0f * dy * v2);
    if (disc < 0.0f) return 0;

    float theta = my_atan2f(v2 - my_sqrtf(disc), g * horiz);

    /* 4 iterations of exact tick-by-tick drag=0.99, g=0.05 refinement */
    for (int iter = 0; iter < 4; iter++) {
        float vr = v * my_cosf(theta);
        float vy = v * my_sinf(theta);
        if (vr < 0.02f) break;
        float r = 0.0f, y = 0.0f;
        int reached = 0;
        for (int t = 0; t < 100; t++) {
            float nr = r + vr;
            float ny = y + vy;
            if (nr >= horiz) {
                float frac = (horiz - r) / vr;
                y = y + vy * frac;
                reached = 1;
                break;
            }
            r = nr;
            y = ny;
            vr *= 0.99f;
            vy = vy * 0.99f - g;
        }
        if (!reached) break;
        float err = dy - y;
        if (my_fabsf(err) < 0.01f) break;
        theta += err / (horiz + 1.0f);
        if (theta > 1.52f) theta = 1.52f;
        if (theta < -1.52f) theta = -1.52f;
    }

    float pitch = -theta * RAD2DEG_F;
    if (pitch > 89.5f) pitch = 89.5f;
    if (pitch < -89.5f) pitch = -89.5f;
    *out_pitch_deg = pitch;
    return 1;
}

void hitbox_on_send_packet(void *self, void *pkt) {
    if (!self || !pkt) return;

    /* Packet::getId() is vtable[1] (+0x08) */
    typedef int32_t (*get_id_fn)(void *);
    int32_t pkt_id = ((get_id_fn)(*(void ***)pkt)[1])(pkt);

    if (pkt_id == 0x13) {
        /* MovePlayerPacket */
        if (g_state.has_target) {
            *(float *)((uint8_t *)pkt + 0x44) = g_state.aim_pitch;
            *(float *)((uint8_t *)pkt + 0x48) = g_state.aim_yaw;
            *(float *)((uint8_t *)pkt + 0x4C) = g_state.aim_yaw;
        }
        return;
    }

    if (pkt_id != 0x90) return; /* PlayerAuthInputPacket */

    g_state.has_target = 0;
    uint8_t *dll_base = get_dll_base();

    typedef uint8_t (*bool_fn)(void);
    if (!((bool_fn)(dll_base + RVA_CAN_USE_KEYS))()) {
        g_state.bow_draw_ticks = 0;
        g_state.last_bow_ticks = 0;
        g_state.release_grace = 0;
        return;
    }

    void *ci = *(void **)(dll_base + RVA_CLIENT_INSTANCE);
    if (!ci) return;

    typedef void *(*get_lp_fn)(void *);
    void *lp = ((get_lp_fn)(*(void ***)ci)[OFF_CI_GET_LP_VT / 8])(ci);
    if (!lp) return;

    /* Check main-hand held item raw name ("bow" or "crossbow") */
    void *supplies = *(void **)((uint8_t *)lp + OFF_PLAYER_SUPPLIES);
    if (!supplies) return;
    void *inv = *(void **)((uint8_t *)supplies + OFF_SUPPLIES_INV);
    if (!inv) return;
    int32_t slot = *(int32_t *)((uint8_t *)supplies + OFF_SUPPLIES_SLOT);

    typedef void *(*get_item_fn)(void *, int32_t);
    void *stack = ((get_item_fn)(*(void ***)inv)[OFF_CONT_GET_ITEM / 8])(inv, slot);
    if (!stack) {
        g_state.bow_draw_ticks = 0;
        g_state.release_grace = 0;
        return;
    }
    void **item_weak = *(void ***)((uint8_t *)stack + OFF_STACK_ITEM_WEAK);
    if (!item_weak || !*item_weak) {
        g_state.bow_draw_ticks = 0;
        g_state.release_grace = 0;
        return;
    }
    uint8_t *item = (uint8_t *)(*item_weak);
    uint64_t name_len = *(uint64_t *)(item + OFF_ITEM_RAWNAME + 0x10);
    uint64_t name_cap = *(uint64_t *)(item + OFF_ITEM_RAWNAME + 0x18);
    const char *name_ptr = (name_cap >= 16)
        ? *(const char **)(item + OFF_ITEM_RAWNAME)
        : (const char *)(item + OFF_ITEM_RAWNAME);
    if (!name_ptr) return;

    int is_bow = (name_len == 3 &&
                  name_ptr[0] == 'b' && name_ptr[1] == 'o' && name_ptr[2] == 'w');
    int is_xbow = (name_len == 8 &&
                   name_ptr[0] == 'c' && name_ptr[1] == 'r' && name_ptr[2] == 'o' && name_ptr[3] == 's' &&
                   name_ptr[4] == 's' && name_ptr[5] == 'b' && name_ptr[6] == 'o' && name_ptr[7] == 'w');

    if (!is_bow && !is_xbow) {
        g_state.bow_draw_ticks = 0;
        g_state.last_bow_ticks = 0;
        g_state.release_grace = 0;
        return;
    }

    float proj_speed = 3.15f;
    if (is_bow) {
        uint8_t rclick = ((bool_fn)(dll_base + RVA_IS_RCLICK_DOWN))();
        if (rclick) {
            if (g_state.bow_draw_ticks < 20) g_state.bow_draw_ticks++;
            g_state.last_bow_ticks = g_state.bow_draw_ticks;
            g_state.release_grace = 4;
        } else if (g_state.release_grace > 0) {
            g_state.release_grace--;
        } else {
            g_state.bow_draw_ticks = 0;
            g_state.last_bow_ticks = 0;
            return;
        }
        int32_t ticks = g_state.bow_draw_ticks > 0 ? g_state.bow_draw_ticks
                      : (g_state.last_bow_ticks > 0 ? g_state.last_bow_ticks : 20);
        float c = (float)ticks * 0.05f;
        float f = (c * c + c * 2.0f) * (1.0f / 3.0f);
        if (f > 1.0f) f = 1.0f;
        if (f < 0.25f) f = 0.25f;
        proj_speed = 3.0f * f;
    } else {
        g_state.bow_draw_ticks = 0;
        g_state.last_bow_ticks = 0;
        g_state.release_grace = 0;
        proj_speed = 3.15f;
    }

    float *lp_box = *(float **)((uint8_t *)lp + OFF_ACTOR_AABB);
    if (!lp_box) return;

    float eye_x = 0.5f * (lp_box[0] + lp_box[3]);
    float eye_y = lp_box[4] - 0.18f;
    float eye_z = 0.5f * (lp_box[2] + lp_box[5]);
    float spawn_y = eye_y - 0.10f;

    float cur_pitch = *(float *)((uint8_t *)pkt + 0x30);
    float cur_yaw   = *(float *)((uint8_t *)pkt + 0x34);
    float pr = cur_pitch * DEG2RAD_F;
    float yr = cur_yaw   * DEG2RAD_F;
    float cp = my_cosf(pr);

    SearchCtx ctx;
    ctx.dll_base   = dll_base;
    ctx.lp         = lp;
    ctx.eye_x      = eye_x;
    ctx.eye_y      = eye_y;
    ctx.eye_z      = eye_z;
    ctx.spawn_y    = spawn_y;
    ctx.dir_x      = -my_sinf(yr) * cp;
    ctx.dir_y      = -my_sinf(pr);
    ctx.dir_z      =  my_cosf(yr) * cp;
    ctx.speed      = proj_speed;
    ctx.hb_height  = *(float *)((uint8_t *)self + OFF_HB_HEIGHT);
    ctx.hb_width   = *(float *)((uint8_t *)self + OFF_HB_WIDTH);
    ctx.mobs       = *(uint8_t *)((uint8_t *)self + OFF_HB_MOBS);
    ctx.best_found = 0;
    ctx.best_ent   = 0;
    ctx.best_cx    = 0.0f;
    ctx.best_cy    = 0.0f;
    ctx.best_cz    = 0.0f;
    ctx.best_score = 1e9f;

    /* Construct stack-local MSVC std::function SBO wrapper (ASLR-safe, zero relocs) */
    void *fn_vt[3];
    fn_vt[0] = 0;
    fn_vt[1] = 0;
    fn_vt[2] = (void *)&hitbox_bow_entity_cb;

    FakeStdFunc fn_obj;
    fn_obj.vt       = fn_vt;
    fn_obj.ctx      = &ctx;
    fn_obj.pad[0]   = 0;
    fn_obj.pad[1]   = 0;
    fn_obj.pad[2]   = 0;
    fn_obj.pad[3]   = 0;
    fn_obj.pad[4]   = 0;
    fn_obj.self_ptr = &fn_obj;

    typedef void (*foreach_fn)(void *, void *);
    ((foreach_fn)(dll_base + RVA_FOREACH_ENTITY))(dll_base + RVA_GAME_DATA, &fn_obj);

    if (!ctx.best_found || !ctx.best_ent) return;

    float tx = ctx.best_cx;
    float ty = ctx.best_cy;
    float tz = ctx.best_cz;

    /* Light velocity lead for moving targets (clamped to ignore teleports) */
    float *sv = *(float **)((uint8_t *)ctx.best_ent + OFF_ACTOR_SV);
    if (sv) {
        float vx = sv[0] - sv[3];
        float vy = sv[1] - sv[4];
        float vz = sv[2] - sv[5];
        float v2 = vx * vx + vy * vy + vz * vz;
        if (v2 > 1e-6f && v2 < 2.25f) {
            float dx0 = tx - eye_x;
            float dy0 = ty - spawn_y;
            float dz0 = tz - eye_z;
            float dist0 = my_sqrtf(dx0 * dx0 + dy0 * dy0 + dz0 * dz0);
            float t_flight = dist0 / proj_speed;
            tx += vx * t_flight * 0.85f;
            ty += vy * t_flight * 0.50f;
            tz += vz * t_flight * 0.85f;
        }
    }

    float dx = tx - eye_x;
    float dy = ty - spawn_y;
    float dz = tz - eye_z;
    float horiz = my_sqrtf(dx * dx + dz * dz);

    float aim_pitch = 0.0f;
    if (!solve_ballistic_pitch(horiz, dy, proj_speed, &aim_pitch)) return;
    float aim_yaw = my_atan2f(dz, dx) * RAD2DEG_F - 90.0f;

    /* Unit aim direction for mCameraOrientation (+0x74..+0x7c) */
    float apr = aim_pitch * DEG2RAD_F;
    float ayr = aim_yaw   * DEG2RAD_F;
    float acp = my_cosf(apr);
    float adx = -my_sinf(ayr) * acp;
    float ady = -my_sinf(apr);
    float adz =  my_cosf(ayr) * acp;

    /* Strafe-correct movement vectors so silent yaw never deflects WASD movement */
    float dyaw = (aim_yaw - cur_yaw) * DEG2RAD_F;
    float cd = my_cosf(dyaw);
    float sd = my_sinf(dyaw);
    uint8_t *pb = (uint8_t *)pkt;
    const uint32_t move_offs[3] = { 0x5Cu, 0x64u, 0x80u }; /* mAnalogMoveVector, mMove, mRawMoveVector */
    for (int i = 0; i < 3; i++) {
        float *mv = (float *)(pb + move_offs[i]);
        float sx = mv[0];
        float sy = mv[1];
        if (sx != 0.0f || sy != 0.0f) {
            mv[0] =  sx * cd + sy * sd;
            mv[1] = -sx * sd + sy * cd;
        }
    }

    /* PlayerAuthInputPacket rotation fields (NEVER touch +0x44 mPosDelta!) */
    *(float *)(pb + 0x30) = aim_pitch; /* mRot.x */
    *(float *)(pb + 0x34) = aim_yaw;   /* mRot.y */
    *(float *)(pb + 0x50) = aim_yaw;   /* mYHeadRot (+0x44 is mPosDelta.x!) */
    *(float *)(pb + 0x6C) = aim_pitch; /* mInteractRotation.x */
    *(float *)(pb + 0x70) = aim_yaw;   /* mInteractRotation.y */
    *(float *)(pb + 0x74) = adx;       /* mCameraOrientation.x */
    *(float *)(pb + 0x78) = ady;       /* mCameraOrientation.y */
    *(float *)(pb + 0x7C) = adz;       /* mCameraOrientation.z */

    g_state.has_target = 1;
    g_state.aim_pitch  = aim_pitch;
    g_state.aim_yaw    = aim_yaw;
}

/* ============================================================================
 * Singleplayer Server-Authoritative Fly Sync
 *
 * MC Bedrock 1.21.80+ enforces Server-Authoritative Movement even in
 * singleplayer via the integrated ServerInstance. the client's Fly only updates
 * LocalPlayer's AbilitiesComponent / StateVectorComponent, causing the local
 * ServerPlayer to disagree and send CorrectPlayerMovePredictionPacket back.
 *
 * When hosting a local world (MinecraftGame::mServerInstance != NULL), sync
 * ServerPlayer's AbilitiesComponent (and StateVectorComponent for non-Creative
 * modes) while Fly is active, and restore original abilities on disable.
 * On multiplayer servers mServerInstance is NULL, so this is a clean no-op.
 * ============================================================================ */

static void *entt_try_get(uint8_t *reg, uint32_t entity, uint32_t type_hash, uint32_t stride) {
    if (!reg) return (void *)0;
    uint64_t *buckets_begin = *(uint64_t **)(reg + 0x48);
    uint64_t *buckets_end   = *(uint64_t **)(reg + 0x50);
    uint8_t  *nodes_begin   = *(uint8_t  **)(reg + 0x68);
    uint8_t  *nodes_end     = *(uint8_t  **)(reg + 0x70);
    if (!buckets_begin || !nodes_begin || buckets_end <= buckets_begin || nodes_end <= nodes_begin)
        return (void *)0;

    uint32_t nbuckets = (uint32_t)(buckets_end - buckets_begin);
    if (nbuckets == 0) return (void *)0;

    uint64_t idx = buckets_begin[type_hash & (nbuckets - 1u)];
    uint8_t *storage = (uint8_t *)0;
    for (int steps = 0; steps < 64; steps++) {
        if (idx == ~(uint64_t)0) return (void *)0;
        uint8_t *node = nodes_begin + (idx << 5);
        if (node < nodes_begin || node + 0x18 > nodes_end) return (void *)0;
        if (*(uint32_t *)(node + 8) == type_hash) {
            storage = *(uint8_t **)(node + 0x10);
            break;
        }
        idx = *(uint64_t *)node;
    }
    if (!storage) return (void *)0;

    uint32_t ent_idx = entity & 0x3FFFFu;
    uint32_t sp_page = ent_idx >> 11;
    uint8_t **sp_begin = *(uint8_t ***)(storage + 0x08);
    uint8_t **sp_end   = *(uint8_t ***)(storage + 0x10);
    if (!sp_begin || sp_end <= sp_begin || sp_page >= (uint32_t)(sp_end - sp_begin))
        return (void *)0;

    uint32_t *page = (uint32_t *)sp_begin[sp_page];
    if (!page) return (void *)0;

    uint32_t dense = page[ent_idx & 0x7FFu];
    if (((entity & 0xFFFC0000u) ^ dense) > 0x3FFFEu) return (void *)0;

    uint8_t **dp_begin = *(uint8_t ***)(storage + 0x50);
    if (!dp_begin) return (void *)0;

    uint32_t dp_page = (dense & 0x3FF80u) >> 7;
    uint8_t *dpage = dp_begin[dp_page];
    if (!dpage) return (void *)0;

    return (void *)(dpage + (uint64_t)(dense & 0x7Fu) * (uint64_t)stride);
}

static void *get_local_server_player(uint8_t *dll_base, void **out_lp) {
    void *ci = *(void **)(dll_base + RVA_CLIENT_INSTANCE);
    if (!ci) return (void *)0;

    typedef void *(*get_lp_fn)(void *);
    void *lp = ((get_lp_fn)(*(void ***)ci)[OFF_CI_GET_LP_VT / 8])(ci);
    if (!lp) return (void *)0;
    if (out_lp) *out_lp = lp;

    uint8_t *mg = *(uint8_t **)(dll_base + RVA_MINECRAFT_GAME);
    if (!mg) return (void *)0;

    uint8_t *si = *(uint8_t **)(mg + OFF_MG_SERVER_INST);
    if (!si) return (void *)0; /* Multiplayer server -> safe no-op */

    uint8_t *mc = *(uint8_t **)(si + OFF_SI_MINECRAFT);
    if (!mc) return (void *)0;

    uint8_t *gs = *(uint8_t **)(mc + OFF_MC_GAME_SESSION);
    if (!gs) return (void *)0;

    void **sl_slot = (void **)entt_try_get(
        *(uint8_t **)(gs + 0x18), *(uint32_t *)(gs + 0x20), ENTT_SERVER_LEVEL, 8u
    );
    if (!sl_slot || !*sl_slot) return (void *)0;
    void *server_level = *sl_slot;

    int64_t *uid_slot = (int64_t *)entt_try_get(
        *(uint8_t **)((uint8_t *)lp + 0x10), *(uint32_t *)((uint8_t *)lp + 0x18), ENTT_ACTOR_UID, 8u
    );
    if (!uid_slot) return (void *)0;
    int64_t uid = *uid_slot;

    typedef void *(*fetch_entity_fn)(void *, int64_t, uint8_t);
    void *sp = ((fetch_entity_fn)(*(void ***)server_level)[OFF_LEVEL_FETCH_VT / 8])(server_level, uid, 0);
    if (!sp || sp == lp) return (void *)0;
    return sp;
}

static void fly_sp_save_if_needed(void *sp, uint8_t *sp_ab) {
    if (g_fly_sp.saved && g_fly_sp.saved_sp == sp) return;
    g_fly_sp.saved_sp    = sp;
    g_fly_sp.saved       = 1;
    g_fly_sp.flying_type = sp_ab[0x174];
    g_fly_sp.flying_val  = sp_ab[0x178];
    g_fly_sp.mayfly_type = sp_ab[0x180];
    g_fly_sp.mayfly_val  = sp_ab[0x184];
    g_fly_sp.speed_type  = sp_ab[0x1A4];
    g_fly_sp.speed_val   = *(float *)(sp_ab + 0x1A8);
}

void fly_sp_on_enable(void *self) {
    uint8_t *dll_base = get_dll_base();
    typedef void (*fly_enable_fn)(void *);
    ((fly_enable_fn)(dll_base + RVA_FLY_ON_ENABLE))(self);

    if (!self) return;
    void *lp = (void *)0;
    void *sp = get_local_server_player(dll_base, &lp);
    if (!sp) return;

    uint8_t *sp_ab = (uint8_t *)entt_try_get(
        *(uint8_t **)((uint8_t *)sp + 0x10), *(uint32_t *)((uint8_t *)sp + 0x18), ENTT_ABILITIES, 0x5B8u
    );
    if (!sp_ab) return;

    fly_sp_save_if_needed(sp, sp_ab);
    float speed = *(float *)((uint8_t *)self + OFF_FLY_SPEED);
    sp_ab[0x174] = 2; /* Ability::Type::Bool */
    sp_ab[0x178] = 1; /* flying = true */
    sp_ab[0x180] = 2;
    sp_ab[0x184] = 1; /* mayfly = true */
    sp_ab[0x1A4] = 3; /* Ability::Type::Float */
    *(float *)(sp_ab + 0x1A8) = speed;
}

void fly_sp_on_tick(void *self, void *gm) {
    uint8_t *dll_base = get_dll_base();
    typedef void (*fly_tick_fn)(void *, void *);
    ((fly_tick_fn)(dll_base + RVA_FLY_ON_TICK))(self, gm);

    if (!self) return;
    void *lp = (void *)0;
    void *sp = get_local_server_player(dll_base, &lp);
    if (!sp || !lp) return;

    uint8_t *sp_ab = (uint8_t *)entt_try_get(
        *(uint8_t **)((uint8_t *)sp + 0x10), *(uint32_t *)((uint8_t *)sp + 0x18), ENTT_ABILITIES, 0x5B8u
    );
    if (!sp_ab) return;

    fly_sp_save_if_needed(sp, sp_ab);

    int32_t mode = *(int32_t *)((uint8_t *)self + OFF_FLY_MODE);
    float speed  = *(float *)((uint8_t *)self + OFF_FLY_SPEED);

    sp_ab[0x180] = 2;
    sp_ab[0x184] = 1; /* mayfly = true */
    sp_ab[0x1A4] = 3;
    *(float *)(sp_ab + 0x1A8) = speed;

    if (mode == 0) {
        /* Creative Fly: mirror LocalPlayer's current flying bit so double-tap & landing match */
        uint8_t *lp_ab = (uint8_t *)entt_try_get(
            *(uint8_t **)((uint8_t *)lp + 0x10), *(uint32_t *)((uint8_t *)lp + 0x18), ENTT_ABILITIES, 0x5B8u
        );
        sp_ab[0x174] = 2;
        sp_ab[0x178] = lp_ab ? lp_ab[0x178] : 1;
    } else {
        /* Non-Creative Fly modes: keep ServerPlayer flying & sync StateVectorComponent pos/vel */
        sp_ab[0x174] = 2;
        sp_ab[0x178] = 1;
        float *lp_sv = *(float **)((uint8_t *)lp + OFF_ACTOR_SV);
        float *sp_sv = *(float **)((uint8_t *)sp + OFF_ACTOR_SV);
        if (lp_sv && sp_sv) {
            for (int i = 0; i < 9; i++) {
                sp_sv[i] = lp_sv[i];
            }
        }
    }
}

void fly_sp_on_disable(void *self) {
    uint8_t *dll_base = get_dll_base();
    typedef void (*fly_disable_fn)(void *);
    ((fly_disable_fn)(dll_base + RVA_FLY_ON_DISABLE))(self);

    if (!g_fly_sp.saved) return;
    void *lp = (void *)0;
    void *sp = get_local_server_player(dll_base, &lp);
    if (sp && sp == g_fly_sp.saved_sp) {
        uint8_t *sp_ab = (uint8_t *)entt_try_get(
            *(uint8_t **)((uint8_t *)sp + 0x10), *(uint32_t *)((uint8_t *)sp + 0x18), ENTT_ABILITIES, 0x5B8u
        );
        if (sp_ab) {
            sp_ab[0x174] = g_fly_sp.flying_type;
            sp_ab[0x178] = g_fly_sp.flying_val;
            sp_ab[0x180] = g_fly_sp.mayfly_type;
            sp_ab[0x184] = g_fly_sp.mayfly_val;
            sp_ab[0x1A4] = g_fly_sp.speed_type;
            *(float *)(sp_ab + 0x1A8) = g_fly_sp.speed_val;
        }
    }
    g_fly_sp.saved = 0;
    g_fly_sp.saved_sp = (void *)0;
}

/* ============================================================================
 * ClickGUI In-Menu Keybind System (26.71)
 *
 * Features:
 *   - Every module is expandable via right-click and shows a "Keybind: <KEY>"
 *     row at the bottom of its expanded settings:
 *       * Left-click row  -> start listening for a key ("Keybind: ...")
 *       * Right-click row -> clear/unbind keybind immediately
 *   - Middle-clicking any module row directly starts/cancels keybind listening
 *     even without expanding its settings.
 *   - Bound modules display a subtle "[KEY]" badge (or gold "[...]" while
 *     listening) on the right side of the module row.
 *   - While listening, KeyHook captures the next keydown BEFORE module toggle
 *     dispatch and BEFORE ClickGUI::onKeyUpdate:
 *       * ESC             -> cancel listening (keeps menu open & old bind)
 *       * Backspace / Del -> unbind module (setKeybind(0))
 *       * Any other key   -> bind module to that VK code
 * ============================================================================ */

#define RVA_LOCAL_PLAYER    0x3BA1D8u   /* LocalPlayer** */
#define RVA_LCLICK_DOWN     0x3A7668u   /* bool isLeftClickDown */
#define RVA_RCLICK_DOWN     0x3A7669u   /* bool isRightClickDown */
#define RVA_SHOULD_LCLICK   0x3A766Au   /* bool shouldToggleLeftClick */
#define RVA_SHOULD_RCLICK   0x3A766Bu   /* bool shouldToggleRightClick */
#define RVA_IS_DRAGGING     0x3D8D78u   /* bool isDragging */
#define RVA_CURRENT_Y       0x3D8E20u   /* float currentYOffset */
#define RVA_CURRENT_X       0x3D8E24u   /* float currentXOffset */
#define RVA_COLOR_MOD       0x3A7390u   /* MC_Color moduleColor */
#define RVA_COLOR_SEL_MOD   0x3A73A0u   /* MC_Color selectedModuleColor */
#define RVA_CLICKGUI_PTR1   0x3BAA98u   /* cached ClickGuiMod* (onMouseClick) */
#define RVA_CLICKGUI_PTR2   0x3D8EA8u   /* cached ClickGuiMod* (ClickGUI::onKeyUpdate) */
#define RVA_CLICKGUI_PTR3   0x3D8E30u   /* cached ClickGuiMod* (ClickGUI::renderCategory) */
#define RVA_MODMGR_INST     0x3D8C90u   /* ModuleManager instance */
#define RVA_MODMGR_ON_KEY   0x20BF10u   /* ModuleManager::onKeyUpdate(void*, int, uint8_t) */
#define RVA_DRAW_GET_WIDTH  0x00B2A0u   /* DrawUtils::getTextWidth(std::string*, float, int) */
#define RVA_DRAW_FLUSH      0x00BF10u   /* DrawUtils::flush() */
#define RVA_DRAW_TEXT       0x00C1B0u   /* DrawUtils::drawText(...) */
#define RVA_DRAW_FILL_RECT  0x0122B0u   /* DrawUtils::fillRectangle(vec4*, MC_Color*, float) */
#define RVA_RENDER_TOOLTIP  0x1ECA80u   /* ClickGUI::renderTooltip(std::string*) */

#define KB_TEXT_SIZE        0.9f
#define KB_ROW_HEIGHT       10.1f

typedef struct {
    union {
        char        buf[16];
        const char *ptr;
    } u;
    uint64_t size;
    uint64_t cap;
} MsvcStdString;

typedef struct {
    void   *binding_mod;
    uint8_t mid_down;
    uint8_t should_mid_click;
    uint8_t pad[6];
} KeybindUiState;

static KeybindUiState g_kb;
static void          *g_freecam_mod;

static inline int kb_mod_get_keybind(void *mod) {
    if (!mod) return 0;
    void **vt = *(void ***)mod;
    typedef int (*fn_t)(void *);
    return ((fn_t)vt[0x20 / 8])(mod);
}

static inline void kb_mod_set_keybind(void *mod, int vk) {
    if (!mod) return;
    void **vt = *(void ***)mod;
    typedef void (*fn_t)(void *, int);
    ((fn_t)vt[0x28 / 8])(mod, vk);
}

static inline uint8_t kb_mod_is_enabled(void *mod) {
    if (!mod) return 0;
    void **vt = *(void ***)mod;
    typedef uint8_t (*fn_t)(void *);
    return ((fn_t)vt[0xC8 / 8])(mod);
}

static inline void *kb_get_clickgui_mod(uint8_t *base) {
    void *cg = *(void **)(base + RVA_CLICKGUI_PTR1);
    if (!cg) cg = *(void **)(base + RVA_CLICKGUI_PTR2);
    if (!cg) cg = *(void **)(base + RVA_CLICKGUI_PTR3);
    return cg;
}

static inline uint8_t kb_is_clickgui_open(uint8_t *base) {
    void *cg = kb_get_clickgui_mod(base);
    if (!cg) return 0;
    return kb_mod_is_enabled(cg);
}

static uint64_t kb_cstr_len(const char *s) {
    uint64_t n = 0;
    while (s[n]) n++;
    return n;
}

static uint64_t kb_append(char *dst, uint64_t pos, uint64_t cap, const char *src) {
    while (*src && pos + 1 < cap) {
        dst[pos++] = *src++;
    }
    dst[pos] = '\0';
    return pos;
}

static void kb_make_std_string(MsvcStdString *out, const char *cstr) {
    uint64_t len = kb_cstr_len(cstr);
    out->size = len;
    if (len < 16u) {
        for (uint64_t i = 0; i <= len; i++) out->u.buf[i] = cstr[i];
        out->cap = 15u;
    } else {
        out->u.ptr = cstr;
        out->cap = len | 15u;
    }
}

static void kb_vk_to_name(int vk, char *out) {
    if (vk <= 0 || vk >= 0xFF) {
        kb_append(out, 0, 16, "None");
        return;
    }
    if (vk >= 'A' && vk <= 'Z') {
        out[0] = (char)vk;
        out[1] = '\0';
        return;
    }
    if (vk >= '0' && vk <= '9') {
        out[0] = (char)vk;
        out[1] = '\0';
        return;
    }
    if (vk >= 0x70 && vk <= 0x7B) {
        /* F1..F12 */
        int n = vk - 0x70 + 1;
        out[0] = 'F';
        if (n >= 10) {
            out[1] = '1';
            out[2] = (char)('0' + (n - 10));
            out[3] = '\0';
        } else {
            out[1] = (char)('0' + n);
            out[2] = '\0';
        }
        return;
    }
    if (vk >= 0x60 && vk <= 0x69) {
        /* NUM0..NUM9 */
        out[0] = 'N';
        out[1] = 'U';
        out[2] = 'M';
        out[3] = (char)('0' + (vk - 0x60));
        out[4] = '\0';
        return;
    }

    const char *name = (const char *)0;
    if      (vk == 0x05) name = "MB4";
    else if (vk == 0x06) name = "MB5";
    else if (vk == 0x08) name = "BACK";
    else if (vk == 0x09) name = "TAB";
    else if (vk == 0x0D) name = "ENTER";
    else if (vk == 0x10) name = "SHIFT";
    else if (vk == 0x11) name = "CTRL";
    else if (vk == 0x12) name = "ALT";
    else if (vk == 0x13) name = "PAUSE";
    else if (vk == 0x14) name = "CAPS";
    else if (vk == 0x1B) name = "ESC";
    else if (vk == 0x20) name = "SPACE";
    else if (vk == 0x21) name = "PGUP";
    else if (vk == 0x22) name = "PGDN";
    else if (vk == 0x23) name = "END";
    else if (vk == 0x24) name = "HOME";
    else if (vk == 0x25) name = "LEFT";
    else if (vk == 0x26) name = "UP";
    else if (vk == 0x27) name = "RIGHT";
    else if (vk == 0x28) name = "DOWN";
    else if (vk == 0x2D) name = "INS";
    else if (vk == 0x2E) name = "DEL";
    else if (vk == 0x6A) name = "NUM*";
    else if (vk == 0x6B) name = "NUM+";
    else if (vk == 0x6D) name = "NUM-";
    else if (vk == 0x6E) name = "NUM.";
    else if (vk == 0x6F) name = "NUM/";
    else if (vk == 0x90) name = "NUMLK";
    else if (vk == 0x91) name = "SCRLK";
    else if (vk == 0xA0) name = "LSHIFT";
    else if (vk == 0xA1) name = "RSHIFT";
    else if (vk == 0xA2) name = "LCTRL";
    else if (vk == 0xA3) name = "RCTRL";
    else if (vk == 0xA4) name = "LALT";
    else if (vk == 0xA5) name = "RALT";
    else if (vk == 0xBA) name = ";";
    else if (vk == 0xBB) name = "=";
    else if (vk == 0xBC) name = ",";
    else if (vk == 0xBD) name = "-";
    else if (vk == 0xBE) name = ".";
    else if (vk == 0xBF) name = "/";
    else if (vk == 0xC0) name = "`";
    else if (vk == 0xDB) name = "[";
    else if (vk == 0xDC) name = "\\";
    else if (vk == 0xDD) name = "]";
    else if (vk == 0xDE) name = "'";

    if (name) {
        kb_append(out, 0, 16, name);
        return;
    }
    /* Hex fallback: K<XX> */
    static const char hex_digits[] = "0123456789ABCDEF";
    out[0] = 'K';
    out[1] = hex_digits[(vk >> 4) & 0xF];
    out[2] = hex_digits[vk & 0xF];
    out[3] = '\0';
}

static inline float kb_get_text_width(uint8_t *base, const MsvcStdString *s) {
    typedef float (*fn_t)(const MsvcStdString *, float, int);
    return ((fn_t)(base + RVA_DRAW_GET_WIDTH))(s, KB_TEXT_SIZE, 3);
}

static inline void kb_fill_rect(uint8_t *base, const float rect[4], const float col[4], float alpha) {
    typedef void (*fn_t)(const float *, const float *, float);
    ((fn_t)(base + RVA_DRAW_FILL_RECT))(rect, col, alpha);
}

static inline void kb_draw_text(uint8_t *base, const float pos[2], const MsvcStdString *s, const float col[4]) {
    typedef void (*fn_t)(const float *, const MsvcStdString *, const float *, float, float, int, uint8_t);
    ((fn_t)(base + RVA_DRAW_TEXT))(pos, s, col, KB_TEXT_SIZE, 1.0f, 3, 0);
}

static inline void kb_render_tooltip(uint8_t *base, const char *msg) {
    uint8_t *cg = (uint8_t *)kb_get_clickgui_mod(base);
    if (!cg || cg[0x61] != 1) return;
    MsvcStdString s;
    kb_make_std_string(&s, msg);
    typedef void (*fn_t)(const MsvcStdString *);
    ((fn_t)(base + RVA_RENDER_TOOLTIP))(&s);
}

static void automace_on_left_click(uint8_t *base);

/* +0x20: Replaces ClickGUI::onMouseClickUpdate (0x180013720) to track middle-click & AutoMace manual swap */
void kb_on_mouse_click(int button, uint8_t is_down) {
    uint8_t *base = get_dll_base();
    if (*(void **)(base + RVA_LOCAL_PLAYER) == (void *)0) return;

    if (button == 1) {
        *(uint8_t *)(base + RVA_LCLICK_DOWN) = is_down;
        if (is_down) {
            *(uint8_t *)(base + RVA_SHOULD_LCLICK) = 1;
            automace_on_left_click(base);
        }
    } else if (button == 2) {
        *(uint8_t *)(base + RVA_RCLICK_DOWN) = is_down;
        if (is_down) *(uint8_t *)(base + RVA_SHOULD_RCLICK) = 1;
    } else if (button == 3) {
        g_kb.mid_down = is_down;
        if (is_down) g_kb.should_mid_click = 1;
    }
}

/* +0x28: Replaces call DrawUtils::flush at end of ClickGUI::render (0x1801f1e47) */
void kb_post_render_flush(void) {
    uint8_t *base = get_dll_base();
    typedef void (*flush_fn)(void);
    ((flush_fn)(base + RVA_DRAW_FLUSH))();
    g_kb.should_mid_click = 0;
    if (g_kb.binding_mod && !kb_is_clickgui_open(base)) {
        g_kb.binding_mod = (void *)0;
    }
}

/* Called from kb_mod_row_tramp right after drawing each module's name text */
void kb_on_mod_row_rendered(void *mod, uint8_t *frame_rbp, float mouse_x, float mouse_y) {
    uint8_t *base = get_dll_base();
    if (!mod || !frame_rbp) return;

    uint8_t *win = *(uint8_t **)(frame_rbp + 0x290);
    if (!win) return;

    const float *rect = (const float *)(frame_rbp + 0x168);
    float x_end = *(const float *)(frame_rbp + 0x23C);
    uint8_t is_anim = win[0x11];
    uint8_t is_drag = *(uint8_t *)(base + RVA_IS_DRAGGING);

    /* Middle-click on any module row toggles keybind listening for that module */
    if (!is_anim && !is_drag &&
        rect[0] < mouse_x && mouse_x < rect[2] &&
        rect[1] < mouse_y && mouse_y < rect[3]) {
        if (g_kb.should_mid_click) {
            g_kb.should_mid_click = 0;
            g_kb.binding_mod = (g_kb.binding_mod == mod) ? (void *)0 : mod;
        }
    }

    /* Render [KEY] or [...] badge on the right side of the module row */
    uint8_t is_listening = (g_kb.binding_mod == mod);
    int vk = is_listening ? 0 : kb_mod_get_keybind(mod);
    if (!is_listening && (vk <= 0 || vk >= 0xFF)) return;

    char badge_buf[24];
    uint64_t pos = 0;
    pos = kb_append(badge_buf, pos, sizeof(badge_buf), "[");
    if (is_listening) {
        pos = kb_append(badge_buf, pos, sizeof(badge_buf), "...");
    } else {
        char kname[16];
        kb_vk_to_name(vk, kname);
        pos = kb_append(badge_buf, pos, sizeof(badge_buf), kname);
    }
    kb_append(badge_buf, pos, sizeof(badge_buf), "]");

    MsvcStdString badge_s;
    kb_make_std_string(&badge_s, badge_buf);

    const MsvcStdString *mod_name_s = (const MsvcStdString *)(frame_rbp + 0xF0);
    float name_w  = kb_get_text_width(base, mod_name_s);
    float badge_w = kb_get_text_width(base, &badge_s);

    /* Ensure window widens smoothly so the badge never collides with module name */
    float req_w = name_w + badge_w + 8.0f;
    float *win_w = (float *)(win + 8);
    if (req_w > *win_w) *win_w = req_w;

    float badge_x = x_end - 8.5f - badge_w;
    if (badge_x >= rect[0] + 2.0f + name_w + 2.0f) {
        float text_pos[2] = { badge_x, rect[1] + 1.0f };
        float col_listen[4] = { 1.0f, 0.88f, 0.25f, 1.0f };
        float col_bound[4]  = { 0.70f, 0.80f, 0.92f, 1.0f };
        kb_draw_text(base, text_pos, &badge_s, is_listening ? col_listen : col_bound);
    }
}

/* +0x30: Replaces call DrawUtils::drawText at 0x1801ed54b in ClickGUI::renderCategory */
__attribute__((naked))
void kb_mod_row_tramp(void) {
    __asm__(
        "subq $0x48, %%rsp\n"
        "movl $0x3f800000, 0x20(%%rsp)\n"
        "movl $3, 0x28(%%rsp)\n"
        "movb $0, 0x30(%%rsp)\n"
        "leaq hbext_entry_table(%%rip), %%rax\n"
        "subq $0x40FE50, %%rax\n"   /* 0x41C000 - 0x00C1B0 = 0x40FE50 */
        "callq *%%rax\n"
        "movq (%%rbx), %%rcx\n"
        "movq %%rbp, %%rdx\n"
        "movaps %%xmm13, %%xmm2\n"
        "movaps %%xmm14, %%xmm3\n"
        "callq kb_on_mod_row_rendered\n"
        "addq $0x48, %%rsp\n"
        "retq\n"
        :::
    );
}

/* Called from kb_settings_row_tramp at end of expanded module settings (0x1801ef2bc) */
float kb_render_keybind_setting(uint8_t *frame_rbp, float mouse_x, float mouse_y, float header_y) {
    uint8_t *base = get_dll_base();
    float *cur_y_ptr = (float *)(base + RVA_CURRENT_Y);
    float cur_y = *cur_y_ptr;
    if (!frame_rbp) return cur_y;

    void **mod_sp = *(void ***)(frame_rbp + 0x138);
    void *mod = mod_sp ? *mod_sp : (void *)0;
    uint8_t *win = *(uint8_t **)(frame_rbp + 0x290);
    if (!mod || !win) return cur_y;

    float cur_x = *(float *)(base + RVA_CURRENT_X);
    float x_end = *(const float *)(frame_rbp + 0x23C);
    float cutoff = *(const float *)(frame_rbp + 0x22C);
    int32_t *overflowing = (int32_t *)(frame_rbp + 0x2A4);

    if ((cur_y - *(const float *)(win + 4)) > cutoff) {
        *overflowing = 1;
        return cur_y;
    }

    if (cur_y >= header_y) {
        uint8_t is_listening = (g_kb.binding_mod == mod);
        char label_buf[32];
        uint64_t pos = kb_append(label_buf, 0, sizeof(label_buf), "Keybind: ");
        if (is_listening) {
            kb_append(label_buf, pos, sizeof(label_buf), "...");
        } else {
            char kname[16];
            kb_vk_to_name(kb_mod_get_keybind(mod), kname);
            kb_append(label_buf, pos, sizeof(label_buf), kname);
        }

        MsvcStdString label_s;
        kb_make_std_string(&label_s, label_buf);

        float req_w = kb_get_text_width(base, &label_s) + 7.0f;
        float *win_w = (float *)(win + 8);
        if (req_w > *win_w) *win_w = req_w;

        float rect[4] = { cur_x, cur_y, x_end, cur_y + KB_ROW_HEIGHT };
        uint8_t is_anim = win[0x11];
        uint8_t is_drag = *(uint8_t *)(base + RVA_IS_DRAGGING);
        uint8_t hovered = (!is_anim && !is_drag &&
                           rect[0] < mouse_x && mouse_x < rect[2] &&
                           rect[1] < mouse_y && mouse_y < rect[3]);

        const float *bg_col;
        float listen_bg[4] = { 0.25f, 0.21f, 0.07f, 1.0f };
        if (is_listening) {
            bg_col = listen_bg;
        } else if (hovered) {
            bg_col = (const float *)(base + RVA_COLOR_SEL_MOD);
        } else {
            bg_col = (const float *)(base + RVA_COLOR_MOD);
        }
        kb_fill_rect(base, rect, bg_col, 1.0f);

        float text_pos[2] = { cur_x + 7.0f, cur_y + 1.0f };
        float col_listen[4] = { 1.0f, 0.88f, 0.30f, 1.0f };
        float col_hover[4]  = { 1.0f, 1.0f, 1.0f, 1.0f };
        float col_norm[4]   = { 0.85f, 0.85f, 0.85f, 1.0f };
        const float *txt_col = is_listening ? col_listen : (hovered ? col_hover : col_norm);
        kb_draw_text(base, text_pos, &label_s, txt_col);

        if (hovered) {
            if (is_listening) {
                kb_render_tooltip(base, "Press any key to bind (ESC cancel, Backspace/Del unbind)");
            } else {
                kb_render_tooltip(base, "Left-click: bind key | Right-click: unbind");
            }
            if (*(uint8_t *)(base + RVA_SHOULD_LCLICK)) {
                *(uint8_t *)(base + RVA_SHOULD_LCLICK) = 0;
                g_kb.binding_mod = is_listening ? (void *)0 : mod;
            } else if (*(uint8_t *)(base + RVA_SHOULD_RCLICK)) {
                *(uint8_t *)(base + RVA_SHOULD_RCLICK) = 0;
                kb_mod_set_keybind(mod, 0);
                if (is_listening) g_kb.binding_mod = (void *)0;
            }
        }
    }

    cur_y += KB_ROW_HEIGHT;
    *cur_y_ptr = cur_y;
    return cur_y;
}

/* +0x38: Replaces movss xmm0, [currentYOffset] at 0x1801ef2bc */
__attribute__((naked))
void kb_settings_row_tramp(void) {
    __asm__(
        "subq $0x28, %%rsp\n"
        "movq %%rbp, %%rcx\n"
        "movaps %%xmm13, %%xmm1\n"
        "movaps %%xmm14, %%xmm2\n"
        "movaps %%xmm15, %%xmm3\n"
        "callq kb_render_keybind_setting\n"
        "addq $0x28, %%rsp\n"
        "retq\n"
        :::
    );
}

/* +0x40: Replaces KeyHook keydown dispatch at 0x1800afa78..0x1800afa9f */
uint8_t kb_keyhook_keydown(int vk, uint8_t *cancel) {
    uint8_t *base = get_dll_base();

    if (g_kb.binding_mod != (void *)0) {
        if (kb_is_clickgui_open(base)) {
            if (vk == 0x1B) {
                /* ESC: cancel binding without closing ClickGUI or modifying bind */
                g_kb.binding_mod = (void *)0;
            } else if (vk == 0x08 || vk == 0x2E) {
                /* Backspace or Delete: unbind */
                kb_mod_set_keybind(g_kb.binding_mod, 0);
                g_kb.binding_mod = (void *)0;
            } else if (vk > 0 && vk < 0xFF) {
                kb_mod_set_keybind(g_kb.binding_mod, vk);
                g_kb.binding_mod = (void *)0;
            }
            if (cancel) *cancel = 1;
            return 1;
        } else {
            g_kb.binding_mod = (void *)0;
        }
    }

    /* Normal path: original ModuleManager::onKeyUpdate dispatch */
    uint8_t *mg = *(uint8_t **)(base + RVA_MINECRAFT_GAME);
    uint8_t can_use = mg ? mg[0x200] : 0;

    /* When Freecam (Camera mode) is active in-game, cancel movement keys so
     * Minecraft doesn't walk the player while the client's keyMap still moves the camera. */
    if (can_use && g_freecam_mod && !kb_is_clickgui_open(base)) {
        if (kb_mod_is_enabled(g_freecam_mod) && *(int32_t *)((uint8_t *)g_freecam_mod + 0xB8) == 0) {
            if (vk == 'W' || vk == 'A' || vk == 'S' || vk == 'D' ||
                vk == 0x20 || vk == 0x10 || vk == 0xA0 || vk == 0xA1 ||
                vk == 0x11 || vk == 0xA2 || vk == 0xA3) {
                if (cancel) *cancel = 1;
            }
        }
    }

    typedef void (*modmgr_key_fn)(void *, int, uint8_t);
    ((modmgr_key_fn)(base + RVA_MODMGR_ON_KEY))(base + RVA_MODMGR_INST, vk, can_use);
    return 0;
}

/* ============================================================================
 * Freecam CameraRenderComponent Lookup, DeltaTime, & Player Movement Freeze
 * ============================================================================ */

#define RVA_CLOCK_NOW_MS        0x0026A0u   /* int64_t steady_clock_ms() */
#define RVA_MODMGR_LEVEL_RENDER 0x20CA30u   /* ModuleManager::onLevelRender(void*) */
#define RVA_DELTA_TIME          0x3BA31Cu   /* float GameData::deltaTime */
#define RVA_FRAME_COUNT         0x3BA320u   /* uint32_t GameData::frameCount */
#define RVA_FREECAM_ON_ENABLE   0x19BD70u   /* original Freecam::onEnable(void*) */
#define ENTT_MOVE_INPUT         0x018B1887u /* MoveInputComponent (stride 0x64) */

static float    g_freecam_dummy[24];
static int64_t  g_dt_prev_ms;

static void freecam_clear_move_input(uint8_t *mic) {
    if (!mic) return;
    *(uint32_t *)(mic + 0x00) = 0u; /* mInputState flags */
    *(uint64_t *)(mic + 0x04) = 0u; /* mInputState.mAnalogMoveVector */
    *(uint32_t *)(mic + 0x10) = 0u; /* mRawInputState flags */
    *(uint64_t *)(mic + 0x14) = 0u; /* mRawInputState.mAnalogMoveVector */
    *(uint64_t *)(mic + 0x24) = 0u; /* mMoveVector (side, forward) */
}

static uint8_t *entt_find_storage(uint8_t *reg, uint32_t type_hash) {
    if (!reg) return (uint8_t *)0;
    uint64_t *buckets_begin = *(uint64_t **)(reg + 0x48);
    uint64_t *buckets_end   = *(uint64_t **)(reg + 0x50);
    uint8_t  *nodes_begin   = *(uint8_t  **)(reg + 0x68);
    uint8_t  *nodes_end     = *(uint8_t  **)(reg + 0x70);
    if (!buckets_begin || !nodes_begin || buckets_end <= buckets_begin || nodes_end <= nodes_begin)
        return (uint8_t *)0;

    uint32_t nbuckets = (uint32_t)(buckets_end - buckets_begin);
    if (nbuckets == 0) return (uint8_t *)0;

    uint64_t idx = buckets_begin[type_hash & (nbuckets - 1u)];
    for (int steps = 0; steps < 64; steps++) {
        if (idx == ~(uint64_t)0) return (uint8_t *)0;
        uint8_t *node = nodes_begin + (idx << 5);
        if (node < nodes_begin || node + 0x18 > nodes_end) return (uint8_t *)0;
        if (*(uint32_t *)(node + 8) == type_hash) {
            return *(uint8_t **)(node + 0x10);
        }
        idx = *(uint64_t *)node;
    }
    return (uint8_t *)0;
}

/* +0x48: Replaces CameraHelper (0x18004d250) */
void *freecam_get_camera_comp(void *ci) {
    if (!ci) return (void *)g_freecam_dummy;
    uint8_t *mc = *(uint8_t **)((uint8_t *)ci + OFF_CI_MINECRAFT);
    if (!mc) return (void *)g_freecam_dummy;
    uint8_t *er = *(uint8_t **)(mc + OFF_MC_REGISTRY);
    if (!er) return (void *)g_freecam_dummy;
    uint8_t *reg = er + 0x30;

    uint8_t *cam_storage = entt_find_storage(reg, 0x119E772Bu);
    if (!cam_storage) return (void *)g_freecam_dummy;
    uint32_t *ent_begin = *(uint32_t **)(cam_storage + 0x20);
    uint32_t *ent_end   = *(uint32_t **)(cam_storage + 0x28);
    if (!ent_begin || !ent_end || ent_end <= ent_begin) return (void *)g_freecam_dummy;

    uint32_t cam_ent = *(ent_end - 1);
    uint8_t *comp = (uint8_t *)entt_try_get(reg, cam_ent, 0x4F6047C7u, 0x128u);
    if (!comp) return (void *)g_freecam_dummy;

    return (void *)(comp + 8);
}

/* +0x50: Replaces call ModuleManager::onLevelRender at 0x1800a7fe0 to keep GameData::deltaTime alive */
void freecam_update_dt_and_level_render(void *modmgr) {
    uint8_t *base = get_dll_base();
    typedef int64_t (*clock_fn)(void);
    int64_t now_ms = ((clock_fn)(base + RVA_CLOCK_NOW_MS))();
    float dt = 0.016667f;
    if (g_dt_prev_ms != 0) {
        int64_t diff = now_ms - g_dt_prev_ms;
        if (diff > 0) {
            dt = (float)diff / 1000.0f;
            if (dt < 0.0005f) dt = 0.0005f;
            if (dt > 0.1f)    dt = 0.1f;
        } else {
            dt = 0.0005f;
        }
    }
    g_dt_prev_ms = now_ms;
    *(float *)(base + RVA_DELTA_TIME) = dt;
    *(uint32_t *)(base + RVA_FRAME_COUNT) += 1u;

    typedef void (*lr_fn)(void *);
    ((lr_fn)(base + RVA_MODMGR_LEVEL_RENDER))(modmgr);
}

/* +0x58: Wraps Freecam::onEnable to record Freecam* for KeyHook movement suppression */
void freecam_on_enable(void *self) {
    g_freecam_mod = self;
    uint8_t *base = get_dll_base();
    typedef void (*en_fn)(void *);
    ((en_fn)(base + RVA_FREECAM_ON_ENABLE))(self);
}

/* +0x60: Freecam::onTick — clears MoveInputComponent in Camera mode on every tick */
void freecam_on_tick(void *self, void *gm) {
    if (!self) return;
    g_freecam_mod = self;
    if (*(int32_t *)((uint8_t *)self + 0xB8) != 0) return;

    uint8_t *base = get_dll_base();
    uint8_t *lp = *(uint8_t **)(base + RVA_LOCAL_PLAYER);
    if (!lp) return;
    uint8_t *reg = *(uint8_t **)(lp + 0x10);
    uint32_t ent = *(uint32_t *)(lp + 0x18);
    uint8_t *mic = (uint8_t *)entt_try_get(reg, ent, ENTT_MOVE_INPUT, 0x64u);
    freecam_clear_move_input(mic);
}

/* +0x68: Replaces Freecam::onMove — zeroes all MoveInputComponent movement state in Camera mode */
void freecam_on_move(void *self, uint8_t *mic) {
    if (!self) return;
    g_freecam_mod = self;
    if (*(int32_t *)((uint8_t *)self + 0xB8) != 0) return;
    freecam_clear_move_input(mic);
}

/* +0x70: Replaces Xray-only check in Hook [48] (0x1800ad763) so Freecam (with Show Caves)
 *        also marks all rebuilt subchunk visibility nodes as fully open (0xFF * 6). */
uint8_t freecam_hook48_should_uncull(void) {
    uint8_t *base = get_dll_base();
    void *xray = *(void **)(base + 0x3BAFB8u);
    if (xray && kb_mod_is_enabled(xray)) return 1;
    if (g_freecam_mod && kb_mod_is_enabled(g_freecam_mod)) {
        uint8_t *fc = (uint8_t *)g_freecam_mod;
        if (*(int32_t *)(fc + 0xB8) == 0 && fc[0xC0] != 0) return 1;
    }
    return 0;
}

/* +0x78: Replaces Freecam::onLevelRender (0x18019c9a0) with lock-free keyMap WASD/Space/Shift/Ctrl
 *        and exact LocalPlayer yaw basis vectors (fixes broken InputHandler & ClientInstance matrix offsets). */
void freecam_on_level_render(void *self) {
    if (!self) return;
    g_freecam_mod = self;
    if (*(int32_t *)((uint8_t *)self + 0xB8) != 0) return;

    uint8_t *base = get_dll_base();
    typedef uint8_t (*can_use_fn)(void);
    if (!((can_use_fn)(base + RVA_CAN_USE_KEYS))()) return;

    void *ci = *(void **)(base + RVA_CLIENT_INSTANCE);
    uint8_t *lp = *(uint8_t **)(base + RVA_LOCAL_PLAYER);
    if (!ci || !lp) return;

    float *rot = *(float **)(lp + OFF_ACTOR_ROT); /* ActorRotationComponent: [0]=pitch, [1]=yaw (deg) */
    if (!rot) return;

    uint8_t *cam = (uint8_t *)freecam_get_camera_comp(ci);
    if (!cam || cam == (uint8_t *)g_freecam_dummy) return;
    float *cam_pos = (float *)(cam + 0x40u); /* hits real CameraRenderComponent +0x48/+0x4C/+0x50 */

    const uint8_t *km = (const uint8_t *)(base + 0x3BA338u);
    float fwd_in   = (km['W'] ? 1.0f : 0.0f) - (km['S'] ? 1.0f : 0.0f);
    float right_in = (km['D'] ? 1.0f : 0.0f) - (km['A'] ? 1.0f : 0.0f);
    float up_in    = (km[0x20] ? 1.0f : 0.0f) - ((km[0x10] || km[0xA0] || km[0xA1]) ? 1.0f : 0.0f);
    if (fwd_in == 0.0f && right_in == 0.0f && up_in == 0.0f) return;

    float dt = *(float *)(base + RVA_DELTA_TIME);
    if (dt < 0.0005f) dt = 0.0005f;
    if (dt > 0.1f)    dt = 0.1f;

    float h_speed = *(float *)((uint8_t *)self + 0x64u);
    float v_speed = *(float *)((uint8_t *)self + 0x68u);
    if (h_speed <= 0.01f) h_speed = 5.0f;
    if (v_speed <= 0.01f) v_speed = 5.0f;

    float boost = (km[0x11] || km[0xA2] || km[0xA3]) ? 2.0f : 1.0f;
    float h_step = dt * 3.0f * h_speed * boost;
    float v_step = dt * 3.0f * v_speed * boost;

    if (fwd_in != 0.0f || right_in != 0.0f) {
        float rad = rot[1] * DEG2RAD_F;
        float sy = my_sinf(rad);
        float cy = my_cosf(rad);
        /* MC Bedrock horizontal basis: yaw=0 -> +Z (South), yaw=90 -> -X (West) */
        float fwd_x   = -sy;
        float fwd_z   =  cy;
        float right_x = -cy;
        float right_z = -sy;

        float dx = fwd_in * fwd_x + right_in * right_x;
        float dz = fwd_in * fwd_z + right_in * right_z;
        float len2 = dx * dx + dz * dz;
        if (len2 > 1.01f) {
            /* Normalize diagonal movement (1 / sqrt(2) = 0.70710678f) */
            dx *= 0.70710678f;
            dz *= 0.70710678f;
        }
        cam_pos[0] += dx * h_step;
        cam_pos[2] += dz * h_step;
    }

    if (up_in != 0.0f) {
        cam_pos[1] += up_in * v_step;
    }
}

/* ============================================================================
 * Native AutoMace Module (Category::COMBAT)
 *
 * Registered into the client's ModuleManager at the tail of initModules (0x1801ec773).
 * Appears natively in ClickGUI -> Combat, Arraylist, Config, and In-Menu Keybinds.
 *
 * Settings:
 *   - AutoAttack (bool,  default ON)  : Automatically smashes nearest target when falling
 *   - SwapBack   (bool,  default ON)  : Restores previous hotbar slot after smash
 *   - SilentAim  (bool,  default ON)  : Silently rotates outgoing packets onto target on hit
 *   - Mobs       (bool,  default ON)  : Include hostile/passive mobs in addition to players
 *   - Range      (float, default 4.2, 2.5..7.0) : Attack reach distance (blocks)
 *   - MinFall    (float, default 1.5, 0.5..10.0): Minimum fall distance to trigger smash
 *
 * Manual-click swap also works when falling (even with AutoAttack OFF): pressing
 * left-click while fallDist >= MinFall immediately swaps to Mace before GameMode::attack
 * executes and swaps back on the next tick when SwapBack is enabled.
 * ============================================================================ */

#define RVA_OPERATOR_NEW       0x2BE4F0u /* the client's operator new(size_t) */
#define RVA_IMODULE_CTOR       0x181B10u /* IModule::IModule(self, keybind, category, tooltip*) */
#define RVA_REG_BOOL_SETTING   0x183920u /* IModule::registerBoolSetting */
#define RVA_REG_FLOAT_SETTING  0x18D320u /* IModule::registerFloatSetting */
#define RVA_DEFAULT_COND_FN    0x3D5A18u /* static always-true std::function<bool()> _Impl* */
#define RVA_HITBOX_VTABLE      0x3186D0u /* Hitbox::vtable (36 slots, base IModule defaults) */
#define RVA_LAST_BUILTIN_REG   0x20B2A0u /* original last registerModule call at 0x1801ec773 */
#define RVA_RBTREE_INSERT      0x03D7C0u /* std::map<uint32, shared_ptr<IModule>>::_Insert_node */
#define RVA_MODMGR_MAP2_INSERT 0x221790u /* secondary map insert at modmgr + 0x20 */
#define RVA_IAT_GETMODHANDLEW  0x339FD8u /* IAT GetModuleHandleW */
#define RVA_MC_CREATE_PACKET   0x2B8A550u /* MC 26.71 MinecraftPackets::createPacket(sp*, id) */
#define RVA_GAME_MODE          0x3BA1E0u /* GameMode** */

#define OFF_AM_AUTO_ATTACK     0x60u     /* uint8_t */
#define OFF_AM_SWAP_BACK       0x61u     /* uint8_t */
#define OFF_AM_SILENT_AIM      0x62u     /* uint8_t */
#define OFF_AM_MOBS            0x63u     /* uint8_t */
#define OFF_AM_RANGE           0x64u     /* float */
#define OFF_AM_MIN_FALL        0x68u     /* float */

#define AUTOMACE_HASH          0x4D414345u /* 'MACE' */
#define ENTT_MOB_BODY_ROT      0xD7F64BBAu /* MobBodyRotationComponent (stride 8) */

typedef struct {
    void    *lp;
    float    last_y;
    float    peak_y;
    float    fall_dist;
    int32_t  ground_ticks;
    int32_t  cooldown_ticks;
    int32_t  prev_slot;
    int32_t  swap_back_ticks;
    int32_t  aim_ticks;
    float    aim_yaw;
    float    aim_pitch;
    uint8_t  tracking_init;
    uint8_t  pad[3];
} AutoMaceState;

typedef struct {
    uint8_t *dll_base;
    void    *lp;
    float    eye_x, eye_y, eye_z;
    float    range_sq;
    uint8_t  mobs;
    uint8_t  found;
    uint8_t  pad[2];
    void    *best_ent;
    float   *best_sv_pos;
    float    best_cx, best_cy, best_cz;
    float    best_dist_sq;
} AutoMaceSearchCtx;

typedef struct {
    void              **vt;
    AutoMaceSearchCtx  *ctx;
    uint64_t            pad[5];
    void               *self_ptr;
} AutoMaceStdFunc;

typedef struct {
    void *ptr;
    void *ctrl;
} McSharedPtr;

static void         *g_automace_mod;
static void         *g_automace_vtbl[40];
static void         *g_automace_ref_vtbl[2];
static AutoMaceState g_automace;

static void automace_ref_noop(void *self) {
    (void)self;
}

static MsvcStdString *automace_get_raw_name(void *self, MsvcStdString *sret) {
    (void)self;
    kb_make_std_string(sret, "AutoMace");
    return sret;
}

static void automace_reset_state(void) {
    g_automace.lp = (void *)0;
    g_automace.last_y = 0.0f;
    g_automace.peak_y = 0.0f;
    g_automace.fall_dist = 0.0f;
    g_automace.ground_ticks = 0;
    g_automace.cooldown_ticks = 0;
    g_automace.prev_slot = -1;
    g_automace.swap_back_ticks = 0;
    g_automace.aim_ticks = 0;
    g_automace.tracking_init = 0;
}

static void automace_on_enable(void *self) {
    g_automace_mod = self;
    automace_reset_state();
}

static void automace_on_disable(void *self) {
    (void)self;
    automace_reset_state();
}

static int automace_name_is_mace(const char *s, uint64_t len) {
    if (!s || len < 4u || len > 64u) return 0;
    for (uint64_t i = 0; i + 4u <= len; i++) {
        char c0 = s[i];
        char c1 = s[i + 1u];
        char c2 = s[i + 2u];
        char c3 = s[i + 3u];
        if (c0 >= 'A' && c0 <= 'Z') c0 = (char)(c0 + 32);
        if (c1 >= 'A' && c1 <= 'Z') c1 = (char)(c1 + 32);
        if (c2 >= 'A' && c2 <= 'Z') c2 = (char)(c2 + 32);
        if (c3 >= 'A' && c3 <= 'Z') c3 = (char)(c3 + 32);
        if (c0 == 'm' && c1 == 'a' && c2 == 'c' && c3 == 'e') return 1;
    }
    return 0;
}

/* Returns hotbar slot (0..8) containing a Mace, or -1 if none found. */
static int32_t automace_find_slot(void *lp) {
    if (!lp) return -1;
    uint8_t *supplies = *(uint8_t **)((uint8_t *)lp + OFF_PLAYER_SUPPLIES);
    if (!supplies) return -1;
    void *container = *(void **)(supplies + OFF_SUPPLIES_INV);
    if (!container) return -1;
    void **cvt = *(void ***)container;
    if (!cvt) return -1;

    typedef void *(*get_item_fn)(void *, int32_t);
    get_item_fn get_item = (get_item_fn)cvt[OFF_CONT_GET_ITEM / 8];

    /* Prefer currently selected slot if it is already a Mace */
    int32_t cur = *(int32_t *)(supplies + OFF_SUPPLIES_SLOT);
    for (int32_t pass = 0; pass < 2; pass++) {
        for (int32_t slot = 0; slot < 9; slot++) {
            if (pass == 0 && slot != cur) continue;
            if (pass == 1 && slot == cur) continue;
            uint8_t *stack = (uint8_t *)get_item(container, slot);
            if (!stack) continue;
            void **weak = *(void ***)(stack + OFF_STACK_ITEM_WEAK);
            if (!weak) continue;
            uint8_t *item = (uint8_t *)(*weak);
            if (!item) continue;
            uint64_t sz = *(uint64_t *)(item + OFF_ITEM_RAWNAME + 0x10u);
            uint64_t cap = *(uint64_t *)(item + OFF_ITEM_RAWNAME + 0x18u);
            const char *name = (cap >= 16u)
                ? *(const char **)(item + OFF_ITEM_RAWNAME)
                : (const char *)(item + OFF_ITEM_RAWNAME);
            if (automace_name_is_mace(name, sz)) return slot;
        }
    }
    return -1;
}

/* Switches hotbar slot locally AND sends PlayerHotbarPacket (0x30) to sync server. */
static void automace_select_slot(uint8_t *base, void *lp, int32_t slot) {
    if (!base || !lp || slot < 0 || slot > 8) return;
    uint8_t *supplies = *(uint8_t **)((uint8_t *)lp + OFF_PLAYER_SUPPLIES);
    if (!supplies) return;
    *(int32_t *)(supplies + OFF_SUPPLIES_SLOT) = slot;

    void *ci = *(void **)(base + RVA_CLIENT_INSTANCE);
    if (!ci) return;
    void *sender = *(void **)((uint8_t *)ci + OFF_CI_SENDER); /* ClientInstance::mLoopbackPacketSender */
    if (!sender) return;

    typedef uint8_t *(*gmhw_fn)(const uint16_t *);
    gmhw_fn gmhw = *(gmhw_fn *)(base + RVA_IAT_GETMODHANDLEW);
    if (!gmhw) return;
    uint8_t *mc_base = gmhw((const uint16_t *)0);
    if (!mc_base) return;

    typedef McSharedPtr *(*create_pkt_fn)(McSharedPtr *, int32_t);
    create_pkt_fn create_pkt = (create_pkt_fn)(mc_base + RVA_MC_CREATE_PACKET);

    McSharedPtr sp;
    sp.ptr = (void *)0;
    sp.ctrl = (void *)0;
    create_pkt(&sp, 0x30); /* PlayerHotbarPacket */

    if (sp.ptr) {
        uint8_t *pkt = (uint8_t *)sp.ptr;
        *(int32_t *)(pkt + 0x30u) = slot;   /* mSelectedSlot */
        *(uint16_t *)(pkt + 0x34u) = 0x0001u; /* +0x34 mShouldSelectSlot=1, +0x35 mContainerId=0 */
        void **svt = *(void ***)sender;
        if (svt && svt[0x20 / 8]) {
            typedef void (*send_fn)(void *, void *);
            ((send_fn)svt[0x20 / 8])(sender, sp.ptr);
        }
    }

    if (sp.ctrl) {
        uint8_t *ctrl = (uint8_t *)sp.ctrl;
        if (__atomic_sub_fetch((int32_t *)(ctrl + 0x08u), 1, __ATOMIC_ACQ_REL) == 0) {
            void **cvt = *(void ***)ctrl;
            typedef void (*dtor_fn)(void *);
            ((dtor_fn)cvt[0])(ctrl);
            if (__atomic_sub_fetch((int32_t *)(ctrl + 0x0Cu), 1, __ATOMIC_ACQ_REL) == 0) {
                ((dtor_fn)cvt[1])(ctrl);
            }
        }
    }
}

/* Manual-click hook: if player clicks while falling >= MinFall with AutoMace ON,
 * immediately swap to Mace BEFORE GameMode::attack executes and schedule SwapBack. */
static void automace_on_left_click(uint8_t *base) {
    if (!g_automace_mod || !kb_mod_is_enabled(g_automace_mod)) return;
    if (kb_is_clickgui_open(base)) return;

    typedef uint8_t (*can_use_fn)(void);
    if (!((can_use_fn)(base + RVA_CAN_USE_KEYS))()) return;

    uint8_t *mod = (uint8_t *)g_automace_mod;
    float min_fall = *(float *)(mod + OFF_AM_MIN_FALL);
    if (g_automace.fall_dist < min_fall) return;

    void *lp = *(void **)(base + RVA_LOCAL_PLAYER);
    if (!lp) return;

    int32_t mace_slot = automace_find_slot(lp);
    if (mace_slot < 0) return;

    uint8_t *supplies = *(uint8_t **)((uint8_t *)lp + OFF_PLAYER_SUPPLIES);
    if (!supplies) return;
    int32_t cur_slot = *(int32_t *)(supplies + OFF_SUPPLIES_SLOT);
    if (cur_slot != mace_slot) {
        if (g_automace.swap_back_ticks <= 0) {
            g_automace.prev_slot = cur_slot;
        }
        automace_select_slot(base, lp, mace_slot);
        if (mod[OFF_AM_SWAP_BACK]) {
            g_automace.swap_back_ticks = 2;
        }
    }
}

static void automace_entity_cb(void *fn_obj, void **actor_ptr, uint8_t *is_regular) {
    (void)is_regular;
    AutoMaceStdFunc *fn = (AutoMaceStdFunc *)fn_obj;
    AutoMaceSearchCtx *ctx = fn->ctx;
    void *ent = *actor_ptr;
    if (!ent || ent == ctx->lp) return;

    typedef uint8_t (*is_valid_fn)(void *, uint8_t);
    if (!((is_valid_fn)(ctx->dll_base + RVA_IS_VALID_TARGET))(ent, ctx->mobs)) return;

    float *sv_pos = *(float **)((uint8_t *)ent + OFF_ACTOR_SV);
    if (!sv_pos) return;
    float *box = *(float **)((uint8_t *)ent + OFF_ACTOR_AABB);

    float cx, cy, cz;
    float dist_sq;
    if (box) {
        cx = 0.5f * (box[0] + box[3]);
        cy = 0.5f * (box[1] + box[4]);
        cz = 0.5f * (box[2] + box[5]);

        /* Closest point on target AABB to player eye (accurate Bedrock melee reach) */
        float qx = ctx->eye_x;
        if (qx < box[0]) qx = box[0]; else if (qx > box[3]) qx = box[3];
        float qy = ctx->eye_y;
        if (qy < box[1]) qy = box[1]; else if (qy > box[4]) qy = box[4];
        float qz = ctx->eye_z;
        if (qz < box[2]) qz = box[2]; else if (qz > box[5]) qz = box[5];

        float dx = qx - ctx->eye_x;
        float dy = qy - ctx->eye_y;
        float dz = qz - ctx->eye_z;
        dist_sq = dx * dx + dy * dy + dz * dz;
    } else {
        cx = sv_pos[0];
        cy = sv_pos[1] + 0.9f;
        cz = sv_pos[2];
        float dx = cx - ctx->eye_x;
        float dy = cy - ctx->eye_y;
        float dz = cz - ctx->eye_z;
        dist_sq = dx * dx + dy * dy + dz * dz;
    }

    if (dist_sq > ctx->range_sq) return;

    if (!ctx->found || dist_sq < ctx->best_dist_sq) {
        ctx->found = 1;
        ctx->best_dist_sq = dist_sq;
        ctx->best_ent = ent;
        ctx->best_sv_pos = sv_pos;
        ctx->best_cx = cx;
        ctx->best_cy = cy;
        ctx->best_cz = cz;
    }
}

static void automace_compute_aim(float eye_x, float eye_y, float eye_z, float tx, float ty, float tz, float *out_yaw, float *out_pitch) {
    float dx = tx - eye_x;
    float dy = ty - eye_y;
    float dz = tz - eye_z;
    float horiz = my_sqrtf(dx * dx + dz * dz);
    float yaw = my_atan2f(dz, dx) * RAD2DEG_F - 90.0f;
    while (yaw > 180.0f) yaw -= 360.0f;
    while (yaw < -180.0f) yaw += 360.0f;
    float pitch = -my_atan2f(dy, horiz) * RAD2DEG_F;
    if (pitch > 89.5f) pitch = 89.5f;
    if (pitch < -89.5f) pitch = -89.5f;
    *out_yaw = yaw;
    *out_pitch = pitch;
}

static void automace_on_tick(void *self, void *gm) {
    if (!self) return;
    g_automace_mod = self;
    uint8_t *mod = (uint8_t *)self;
    uint8_t *base = get_dll_base();

    void *lp = *(void **)(base + RVA_LOCAL_PLAYER);
    if (!lp) {
        automace_reset_state();
        return;
    }

    /* Handle pending SwapBack after a Mace smash */
    if (g_automace.swap_back_ticks > 0) {
        g_automace.swap_back_ticks--;
        if (g_automace.swap_back_ticks == 0 && g_automace.prev_slot >= 0 && g_automace.prev_slot <= 8) {
            if (mod[OFF_AM_SWAP_BACK]) {
                automace_select_slot(base, lp, g_automace.prev_slot);
            }
            g_automace.prev_slot = -1;
        }
    }

    if (g_automace.cooldown_ticks > 0) g_automace.cooldown_ticks--;
    if (g_automace.aim_ticks > 0) g_automace.aim_ticks--;

    float *sv = *(float **)((uint8_t *)lp + OFF_ACTOR_SV);
    if (!sv) return;
    float cur_x = sv[0];
    float cur_y = sv[1];
    float cur_z = sv[2];

    /* Accurate tick-to-tick fall height tracking (immune to Bedrock's standing -0.0784 vel_y) */
    if (!g_automace.tracking_init || g_automace.lp != lp || my_fabsf(cur_y - g_automace.last_y) > 20.0f) {
        g_automace.lp = lp;
        g_automace.last_y = cur_y;
        g_automace.peak_y = cur_y;
        g_automace.fall_dist = 0.0f;
        g_automace.ground_ticks = 0;
        g_automace.tracking_init = 1;
    } else {
        float step_dy = cur_y - g_automace.last_y;
        if (step_dy > 0.005f) {
            /* Moving upward (jump, wind charge, elytra climb) */
            g_automace.peak_y = cur_y;
            g_automace.fall_dist = 0.0f;
            g_automace.ground_ticks = 0;
        } else if (step_dy < -0.005f) {
            /* Falling downward */
            if (g_automace.last_y > g_automace.peak_y) {
                g_automace.peak_y = g_automace.last_y;
            }
            g_automace.fall_dist = g_automace.peak_y - cur_y;
            g_automace.ground_ticks = 0;
        } else {
            /* Vertically stationary (ground / water / ladder / top of jump apex) */
            g_automace.ground_ticks++;
            if (g_automace.ground_ticks >= 2) {
                g_automace.peak_y = cur_y;
                g_automace.fall_dist = 0.0f;
            }
        }
        g_automace.last_y = cur_y;
    }

    float min_fall = *(float *)(mod + OFF_AM_MIN_FALL);
    if (min_fall < 0.2f) min_fall = 0.2f;

    /* Pre-aim & scan whenever falling >= 0.35 blocks (or >= min_fall) with a Mace in hotbar */
    float pre_fall = (min_fall < 0.35f) ? min_fall : 0.35f;
    if (g_automace.fall_dist < pre_fall) return;

    int32_t mace_slot = automace_find_slot(lp);
    if (mace_slot < 0) return;

    float range = *(float *)(mod + OFF_AM_RANGE);
    if (range < 1.5f) range = 1.5f;
    if (range > 10.0f) range = 10.0f;
    float scan_range = range + 3.5f;

    float *lp_box = *(float **)((uint8_t *)lp + OFF_ACTOR_AABB);
    float eye_x = cur_x;
    float eye_y = lp_box ? (lp_box[1] + 1.62f) : cur_y;
    float eye_z = cur_z;

    AutoMaceSearchCtx ctx;
    ctx.dll_base = base;
    ctx.lp = lp;
    ctx.eye_x = eye_x;
    ctx.eye_y = eye_y;
    ctx.eye_z = eye_z;
    ctx.range_sq = scan_range * scan_range;
    ctx.mobs = mod[OFF_AM_MOBS];
    ctx.found = 0;
    ctx.best_ent = (void *)0;
    ctx.best_sv_pos = (float *)0;
    ctx.best_cx = 0.0f;
    ctx.best_cy = 0.0f;
    ctx.best_cz = 0.0f;
    ctx.best_dist_sq = 1e9f;

    void *cb_vt[6];
    for (int i = 0; i < 6; i++) cb_vt[i] = (void *)0;
    void * volatile cb_ptr = (void *)automace_entity_cb;
    cb_vt[2] = cb_ptr;
    AutoMaceStdFunc fn;
    fn.vt = cb_vt;
    fn.ctx = &ctx;
    fn.pad[0] = 0; fn.pad[1] = 0; fn.pad[2] = 0; fn.pad[3] = 0; fn.pad[4] = 0;
    fn.self_ptr = &fn;

    typedef void (*foreach_fn)(void *, void *);
    ((foreach_fn)(base + RVA_FOREACH_ENTITY))(base + RVA_GAME_DATA, &fn);

    if (!ctx.found || !ctx.best_ent || !ctx.best_sv_pos) return;

    /* Continuously track target with silent head/body rotation while diving toward it */
    if (mod[OFF_AM_SILENT_AIM]) {
        automace_compute_aim(eye_x, eye_y, eye_z, ctx.best_cx, ctx.best_cy, ctx.best_cz,
                             &g_automace.aim_yaw, &g_automace.aim_pitch);
        g_automace.aim_ticks = 4;
    }

    /* Attack only when AutoAttack is ON, cooldown clear, fallDist >= MinFall, and within attack Range */
    if (!mod[OFF_AM_AUTO_ATTACK]) return;
    if (g_automace.cooldown_ticks > 0) return;
    if (g_automace.fall_dist < min_fall) return;
    if (ctx.best_dist_sq > (range * range)) return;

    if (!gm) gm = *(void **)(base + RVA_GAME_MODE);
    if (!gm) return;

    /* 1. Swap to Mace slot (server-synced) and record prev_slot for SwapBack */
    uint8_t *supplies = *(uint8_t **)((uint8_t *)lp + OFF_PLAYER_SUPPLIES);
    if (supplies) {
        int32_t cur_slot = *(int32_t *)(supplies + OFF_SUPPLIES_SLOT);
        if (cur_slot != mace_slot) {
            if (g_automace.swap_back_ticks <= 0) {
                g_automace.prev_slot = cur_slot;
            }
            automace_select_slot(base, lp, mace_slot);
            if (mod[OFF_AM_SWAP_BACK]) {
                g_automace.swap_back_ticks = 2;
            }
        }
    }

    /* 2. Hold silent head/body aim through the smash follow-through */
    if (mod[OFF_AM_SILENT_AIM]) {
        g_automace.aim_ticks = 6;
    }

    /* 3. Swing arm (LocalPlayer::vt+0x368) */
    void **lp_vt = *(void ***)lp;
    if (lp_vt && lp_vt[VT_SWING / 8]) {
        typedef void (*swing_fn)(void *, uint8_t, int32_t);
        ((swing_fn)lp_vt[VT_SWING / 8])(lp, 4, 0);
    }

    /* 4. Attack target (GameMode::attack @ gm->vt+0x78) */
    void **gm_vt = *(void ***)gm;
    if (gm_vt && *(void **)((uint8_t *)gm_vt + ROOMY(VT_ATTACK))) {
        typedef uint8_t (*attack_fn)(void *, void *, float *);
        (*(attack_fn *)((uint8_t *)gm_vt + ROOMY(VT_ATTACK)))(gm, ctx.best_ent, ctx.best_sv_pos);
    }

    /* 5. Reset fall tracker & set short cooldown (Minecraft resets fall distance on smash) */
    g_automace.peak_y = cur_y;
    g_automace.fall_dist = 0.0f;
    g_automace.cooldown_ticks = 4;
}

static void automace_on_send_packet(void *self, void *pkt) {
    if (!self || !pkt) return;
    uint8_t *mod = (uint8_t *)self;
    if (!mod[OFF_AM_SILENT_AIM] || g_automace.aim_ticks <= 0) return;

    void **pvt = *(void ***)pkt;
    if (!pvt || !pvt[1]) return;
    typedef int32_t (*get_id_fn)(void *);
    int32_t id = ((get_id_fn)pvt[1])(pkt);

    uint8_t *p = (uint8_t *)pkt;
    if (id == 0x90) {
        /* PlayerAuthInputPacket: pitch +0x30, yaw +0x34, head_yaw +0x50 */
        *(float *)(p + 0x30u) = g_automace.aim_pitch;
        *(float *)(p + 0x34u) = g_automace.aim_yaw;
        *(float *)(p + 0x50u) = g_automace.aim_yaw;
    } else if (id == 0x13) {
        /* MovePlayerPacket: pitch +0x44, yaw +0x48, head_yaw +0x4C (matches Killaura 0x1801C8792) */
        *(float *)(p + 0x44u) = g_automace.aim_pitch;
        *(float *)(p + 0x48u) = g_automace.aim_yaw;
        *(float *)(p + 0x4Cu) = g_automace.aim_yaw;
    }
}

/* IModule::vt+0x120 (slot 36): third-person silent head & pitch visual rotation hook */
static void automace_on_visual_head_rot(void *self, float *rot_out, float *head_yaw_out, uint8_t *active_out) {
    if (!self || !rot_out || !head_yaw_out || !active_out) return;
    uint8_t *mod = (uint8_t *)self;
    if (!mod[OFF_AM_SILENT_AIM] || g_automace.aim_ticks <= 0) return;
    *active_out = 1;
    rot_out[0] = g_automace.aim_pitch;
    rot_out[1] = g_automace.aim_yaw;
    *head_yaw_out = g_automace.aim_yaw;
}

/* IModule::vt+0x128 (slot 37): third-person silent body rotation hook (MobBodyRotationComponent) */
static void automace_on_visual_body_rot(void *self, uint8_t *active_out) {
    if (!self || !active_out) return;
    uint8_t *mod = (uint8_t *)self;
    if (!mod[OFF_AM_SILENT_AIM] || g_automace.aim_ticks <= 0) return;
    *active_out = 1;
    uint8_t *base = get_dll_base();
    uint8_t *lp = *(uint8_t **)(base + RVA_LOCAL_PLAYER);
    if (!lp) return;
    uint8_t *reg = *(uint8_t **)(lp + 0x10u);
    uint32_t ent = *(uint32_t *)(lp + 0x18u);
    float *body_rot = (float *)entt_try_get(reg, ent, ENTT_MOB_BODY_ROT, 8u);
    if (body_rot) {
        body_rot[0] = g_automace.aim_yaw;
    }
}

static void automace_clone_default_cond(uint8_t *base, uint64_t cond[8]) {
    for (int i = 0; i < 8; i++) cond[i] = 0;
    void *src_fn = *(void **)(base + RVA_DEFAULT_COND_FN);
    if (src_fn) {
        void **vt = *(void ***)src_fn;
        typedef void *(*copy_fn)(void *, void *);
        cond[7] = (uint64_t)((copy_fn)vt[0])(src_fn, cond);
    }
}

static void automace_destroy_cond(uint64_t cond[8]) {
    void *impl = (void *)cond[7];
    if (impl) {
        void **vt = *(void ***)impl;
        typedef void (*del_fn)(void *, uint8_t);
        ((del_fn)vt[4])(impl, (impl != (void *)cond) ? 1 : 0);
        cond[7] = 0;
    }
}

static void automace_add_bool(uint8_t *base, void *mod, const char *name, const char *tip, uint8_t *ptr, uint8_t def) {
    MsvcStdString s_name, s_tip;
    kb_make_std_string(&s_name, name);
    kb_make_std_string(&s_tip, tip);
    *ptr = def;
    uint64_t cond[8];
    automace_clone_default_cond(base, cond);
    typedef void (*reg_bool_fn)(void *, MsvcStdString *, MsvcStdString *, uint8_t *, uint8_t, void *);
    ((reg_bool_fn)(base + RVA_REG_BOOL_SETTING))(mod, &s_name, &s_tip, ptr, def, cond);
    automace_destroy_cond(cond);
}

static void automace_add_float(uint8_t *base, void *mod, const char *name, const char *tip, float *ptr, float def, float mn, float mx) {
    MsvcStdString s_name, s_tip;
    kb_make_std_string(&s_name, name);
    kb_make_std_string(&s_tip, tip);
    *ptr = def;
    uint64_t cond[8];
    automace_clone_default_cond(base, cond);
    typedef void (*reg_flt_fn)(void *, MsvcStdString *, MsvcStdString *, float *, float, float, float, void *);
    ((reg_flt_fn)(base + RVA_REG_FLOAT_SETTING))(mod, &s_name, &s_tip, ptr, def, mn, mx, cond);
    automace_destroy_cond(cond);
}

static void swordbot_register_internal(uint8_t *base, void *modmgr);

/* +0x80: Hooked at 0x1801ec773 (last call in ModuleManager::initModules).
 *        Runs original last built-in registration, then natively constructs and
 *        registers AutoMace and SwordBot in Category::COMBAT (0). */
void automace_register(void *modmgr) {
    uint8_t *base = get_dll_base();

    /* 1. Run original last built-in module registration */
    typedef void (*orig_reg_fn)(void *);
    ((orig_reg_fn)(base + RVA_LAST_BUILTIN_REG))(modmgr);

    if (!modmgr || g_automace_mod) return;

    /* 2. Allocate shared_ptr control block + AutoMaceModule (0x10 + 0x90 = 0xA0 bytes) */
    typedef void *(*op_new_fn)(uint64_t);
    op_new_fn op_new = (op_new_fn)(base + RVA_OPERATOR_NEW);
    uint8_t *block = (uint8_t *)op_new(0xA0u);
    if (!block) return;
    for (uint64_t i = 0; i < 0xA0u; i++) block[i] = 0;

    void * volatile *rvt = g_automace_ref_vtbl;
    rvt[0] = (void *)automace_ref_noop;
    rvt[1] = (void *)automace_ref_noop;
    *(void **)(block + 0x00u) = g_automace_ref_vtbl;
    *(uint64_t *)(block + 0x08u) = 0x0000006400000064ULL; /* strong=100, weak=100 */

    uint8_t *mod = block + 0x10u;

    /* 3. Construct base IModule (keybind=0, category=0 COMBAT, tooltip="Auto mace smash") */
    MsvcStdString tooltip;
    kb_make_std_string(&tooltip, "Auto mace smash");
    typedef void (*imod_ctor_fn)(void *, int32_t, int32_t, MsvcStdString *);
    ((imod_ctor_fn)(base + RVA_IMODULE_CTOR))(mod, 0, 0, &tooltip);

    /* 4. Build ASLR-safe runtime vtable from Hitbox::vtable base defaults (40 slots: +0x000..+0x138) */
    void **hb_vt = (void **)(base + RVA_HITBOX_VTABLE);
    void * volatile *avt = g_automace_vtbl;
    for (int i = 0; i < 40; i++) avt[i] = hb_vt[i];
    avt[0x08 / 8] = (void *)automace_get_raw_name;
    avt[0x40 / 8] = (void *)automace_on_tick;
    avt[0x58 / 8] = (void *)automace_on_enable;
    avt[0x60 / 8] = (void *)automace_on_disable;
    avt[0xD8 / 8] = (void *)automace_on_send_packet;
    avt[0x120 / 8] = (void *)automace_on_visual_head_rot;
    avt[0x128 / 8] = (void *)automace_on_visual_body_rot;
    *(void **)mod = g_automace_vtbl;

    g_automace_mod = mod;
    automace_reset_state();

    /* 5. Register ClickGUI settings (all names & tooltips <= 15 chars for SSO safety) */
    automace_add_bool(base, mod, "AutoAttack", "Auto smash",    mod + OFF_AM_AUTO_ATTACK, 1);
    automace_add_bool(base, mod, "SwapBack",   "Restore slot",  mod + OFF_AM_SWAP_BACK,   1);
    automace_add_bool(base, mod, "SilentAim",  "Rotate on hit", mod + OFF_AM_SILENT_AIM,  1);
    automace_add_bool(base, mod, "Mobs",       "Include mobs",  mod + OFF_AM_MOBS,        1);
    automace_add_float(base, mod, "Range",     "Smash range",   (float *)(mod + OFF_AM_RANGE),    4.2f, 2.5f, 7.0f);
    automace_add_float(base, mod, "MinFall",   "Min fall dist", (float *)(mod + OFF_AM_MIN_FALL), 1.5f, 0.5f, 10.0f);

    /* 6. Insert into ModuleManager's primary std::map<uint32_t, shared_ptr<IModule>> @ +0x00 */
    uint32_t hash = AUTOMACE_HASH;
    uint8_t *head = *(uint8_t **)modmgr;
    uint8_t *cur = *(uint8_t **)(head + 0x08u);
    uint8_t *parent = head;
    uint8_t *lb = head;
    uint32_t insert_left = 0;

    if (cur[0x19u] == 0) {
        uint32_t last_key = 0;
        while (cur[0x19u] == 0) {
            parent = cur;
            last_key = *(uint32_t *)(cur + 0x20u);
            if (last_key < hash) {
                cur = *(uint8_t **)(cur + 0x10u);
            } else {
                lb = cur;
                cur = *(uint8_t **)(cur + 0x00u);
            }
        }
        insert_left = (last_key >= hash) ? 1u : 0u;
    }

    if (lb[0x19u] != 0 || hash < *(uint32_t *)(lb + 0x20u)) {
        uint8_t *node = (uint8_t *)op_new(0x38u);
        if (node) {
            *(uint8_t **)(node + 0x00u) = head;
            *(uint8_t **)(node + 0x08u) = head;
            *(uint8_t **)(node + 0x10u) = head;
            *(uint16_t *)(node + 0x18u) = 0;
            *(uint32_t *)(node + 0x20u) = hash;
            *(void **)(node + 0x28u) = mod;
            *(void **)(node + 0x30u) = block;

            struct {
                uint8_t *parent;
                uint32_t left;
                uint32_t pad;
            } loc;
            loc.parent = parent;
            loc.left = insert_left;
            loc.pad = 0;

            typedef void *(*rb_ins_fn)(void *, void *, void *);
            ((rb_ins_fn)(base + RVA_RBTREE_INSERT))(modmgr, &loc, node);
        }
    }

    /* 7. Insert into ModuleManager's secondary map @ +0x20 */
    McSharedPtr sp;
    sp.ptr = mod;
    sp.ctrl = block;
    typedef void (*map2_ins_fn)(void *, uint32_t *, McSharedPtr *);
    ((map2_ins_fn)(base + RVA_MODMGR_MAP2_INSERT))((uint8_t *)modmgr + 0x20u, &hash, &sp);

    /* 8. Register native SwordBot PvP module in Category::COMBAT (0) */
    swordbot_register_internal(base, modmgr);
}

/* ============================================================================
 * Build-Safe Hitbox Wrapper (.hbext + 0x88, hooked at 0x1800a17a0)
 *
 * When Hitbox is enabled and the player holds any placeable block
 * (ItemStackBase::mBlock @ +0x18 != NULL) or non-block placeable item
 * (buckets, flint & steel, crystals, doors, boats, etc.) while NOT left-clicking:
 *   - Temporarily restores all nearby entities to their exact vanilla AABBs
 *     via Hitbox::onDisable (0x1801C49A0) so crosshair block-picking AND
 *     block-entity overlap placement checks work right next to mobs/players.
 *   - Immediately re-expands hitboxes the moment you switch back to a weapon,
 *     tool, bow, fist, etc. (or press left-click).
 * ============================================================================ */

#define RVA_HITBOX_RESTORE   0x1C49A0u /* Hitbox::onDisable (restores vanilla AABBs cleanly) */
#define RVA_HITBOX_EXPAND    0x1C4AC0u /* Hitbox::expandAll (expands entity AABBs) */

static uint8_t g_hb_paused_for_build;

static int hb_substr_ci(const char *s, uint64_t len, const char *needle) {
    uint64_t nlen = kb_cstr_len(needle);
    if (!s || nlen == 0 || len < nlen || len > 96u) return 0;
    for (uint64_t i = 0; i + nlen <= len; i++) {
        uint64_t j = 0;
        for (; j < nlen; j++) {
            char c = s[i + j];
            if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
            if (c != needle[j]) break;
        }
        if (j == nlen) return 1;
    }
    return 0;
}

static uint8_t hitbox_is_holding_build_item(void *lp) {
    if (!lp) return 0;
    uint8_t *supplies = *(uint8_t **)((uint8_t *)lp + OFF_PLAYER_SUPPLIES);
    if (!supplies) return 0;
    void *container = *(void **)(supplies + OFF_SUPPLIES_INV);
    if (!container) return 0;
    void **cvt = *(void ***)container;
    if (!cvt || !cvt[OFF_CONT_GET_ITEM / 8]) return 0;

    int32_t slot = *(int32_t *)(supplies + OFF_SUPPLIES_SLOT);
    if (slot < 0 || slot > 8) return 0;

    typedef void *(*get_item_fn)(void *, int32_t);
    uint8_t *stack = (uint8_t *)((get_item_fn)cvt[OFF_CONT_GET_ITEM / 8])(container, slot);
    if (!stack) return 0;

    /* Empty slot check (ItemStackBase::mCount @ +0x22) */
    if (stack[0x22u] == 0) return 0;

    /* Primary check: ItemStackBase::mBlock @ +0x18 (see ItemStackBase::copy_ctor) */
    if (*(void **)(stack + 0x18u) != (void *)0) return 1;

    /* Secondary check: non-block placeable utility items (buckets, flint & steel, crystals, etc.) */
    void **weak = *(void ***)(stack + OFF_STACK_ITEM_WEAK);
    if (!weak) return 0;
    uint8_t *item = (uint8_t *)(*weak);
    if (!item) return 0;

    uint64_t sz = *(uint64_t *)(item + OFF_ITEM_RAWNAME + 0x10u);
    uint64_t cap = *(uint64_t *)(item + OFF_ITEM_RAWNAME + 0x18u);
    const char *name = (cap >= 16u)
        ? *(const char **)(item + OFF_ITEM_RAWNAME)
        : (const char *)(item + OFF_ITEM_RAWNAME);
    if (!name || sz == 0 || sz > 96u) return 0;

    if (hb_substr_ci(name, sz, "bucket"))        return 1;
    if (hb_substr_ci(name, sz, "flint_and_steel")) return 1;
    if (hb_substr_ci(name, sz, "crystal"))       return 1;
    if (hb_substr_ci(name, sz, "boat"))          return 1;
    if (hb_substr_ci(name, sz, "minecart"))      return 1;
    if (hb_substr_ci(name, sz, "armor_stand"))   return 1;
    if (hb_substr_ci(name, sz, "door"))          return 1;
    if (hb_substr_ci(name, sz, "bed"))           return 1;
    if (hb_substr_ci(name, sz, "sign"))          return 1;
    if (hb_substr_ci(name, sz, "banner"))        return 1;
    if (hb_substr_ci(name, sz, "frame"))         return 1;
    if (hb_substr_ci(name, sz, "painting"))      return 1;
    if (hb_substr_ci(name, sz, "campfire"))      return 1;
    if (hb_substr_ci(name, sz, "repeater"))      return 1;
    if (hb_substr_ci(name, sz, "comparator"))    return 1;
    if (hb_substr_ci(name, sz, "redstone"))      return 1;
    if (hb_substr_ci(name, sz, "lantern"))       return 1;
    if (hb_substr_ci(name, sz, "chain"))         return 1;
    if (hb_substr_ci(name, sz, "flower_pot"))    return 1;
    if (hb_substr_ci(name, sz, "cake"))          return 1;
    if (hb_substr_ci(name, sz, "brewing_stand")) return 1;
    if (hb_substr_ci(name, sz, "cauldron"))      return 1;
    if (hb_substr_ci(name, sz, "hopper"))        return 1;
    if (hb_substr_ci(name, sz, "string"))        return 1;
    if (hb_substr_ci(name, sz, "seed"))          return 1;
    if (hb_substr_ci(name, sz, "spawn_egg"))     return 1;
    if (hb_substr_ci(name, sz, "bone_meal"))     return 1;
    if (hb_substr_ci(name, sz, "fire_charge"))   return 1;
    return 0;
}

/* +0x88: Replaces call to Hitbox::expandAll (0x1801C4AC0) inside Hook [56] (0x1800A17A0) */
void hitbox_expand_smart(void *hitbox_mod) {
    uint8_t *base = get_dll_base();
    typedef void (*hb_fn)(void *);

    void *lp = *(void **)(base + RVA_LOCAL_PLAYER);
    if (!lp) {
        g_hb_paused_for_build = 0;
        ((hb_fn)(base + RVA_HITBOX_EXPAND))(hitbox_mod);
        return;
    }

    uint8_t lclick = *(uint8_t *)(base + RVA_LCLICK_DOWN);
    if (!lclick && hitbox_is_holding_build_item(lp)) {
        if (!g_hb_paused_for_build) {
            ((hb_fn)(base + RVA_HITBOX_RESTORE))(hitbox_mod);
            g_hb_paused_for_build = 1;
        }
        return;
    }

    g_hb_paused_for_build = 0;
    ((hb_fn)(base + RVA_HITBOX_EXPAND))(hitbox_mod);
}

/* ============================================================================
 * Native SwordBot PvP Module (Category::COMBAT, MC 26.71)
 *
 * Full autonomous Bedrock Sword PvP bot registered natively in ClickGUI -> Combat.
 *
 * Features:
 *   - AutoSword   : Picks best sword in hotbar (netherite > diamond > iron > stone
 *                   > gold > wood > axe fallback), server-synced via PlayerHotbarPacket
 *   - AutoMove    : Chases target, holds optimal combo spacing (2.1..2.9 blocks),
 *                   auto-sprints, jumps over 1-block obstacles when stuck
 *   - Strafe      : Circle-strafes around opponents with randomized direction flips
 *   - WTap        : Sprint-reset pause for 2 ticks after hits for full knockback
 *   - JumpCrits   : Optional jump-critting during close combat trades
 *   - Silent      : OFF = silky 60+ FPS visible smooth tracking; ON = free camera
 *                   with silent packets + third-person head/body rot & camera-relative move
 *   - Mobs        : Toggle targeting mobs in addition to players
 *   - Range       : Attack reach (2.5..6.0, default 3.6)
 *   - SearchRange : Lock-on & chase radius (6.0..40.0, default 18.0)
 *   - CPS         : Clicks per second with subtle human-like jitter (4.0..20.0, default 12.0)
 * ============================================================================ */

#define SWORDBOT_HASH          0x53575244u /* 'SWRD' */
#define ENTT_ACTOR_HEAD_ROT    0xBABE7211u /* ActorHeadRotationComponent (stride 8) */
#define RVA_ACTOR_GET_ATTR     0x07A140u   /* AttributeInstance* Actor::getAttribute(Actor*, int id) */
#define RVA_ACTOR_IS_PLAYER    0x0025C0u   /* uint8_t Actor::isPlayer(Actor*) (EnTT 0xC67426F3) */
#define RVA_ACTOR_GET_FLAG     0x0024B0u   /* uint8_t Actor::getStatusFlag(Actor*, int flag) (5=INVISIBLE) */
#define OFF_PLAYER_USE_COUNT   0x792u      /* Player::mItemInUse.mCount (0x770 + 0x22; >0 while eating) */

#define OFF_SB_AUTO_MOVE       0x60u       /* uint8_t */
#define OFF_SB_AUTO_SWORD      0x61u       /* uint8_t */
#define OFF_SB_STRAFE          0x62u       /* uint8_t */
#define OFF_SB_WTAP            0x63u       /* uint8_t */
#define OFF_SB_JUMP_CRITS      0x64u       /* uint8_t */
#define OFF_SB_SILENT          0x65u       /* uint8_t */
#define OFF_SB_MOBS            0x66u       /* uint8_t */
#define OFF_SB_AUTO_EAT        0x67u       /* uint8_t */
#define OFF_SB_RANGE           0x68u       /* float */
#define OFF_SB_SEARCH_RANGE    0x6Cu       /* float */
#define OFF_SB_CPS             0x70u       /* float */
#define OFF_SB_GAP_HP          0x74u       /* float */
#define OFF_SB_INVIS           0x78u       /* uint8_t (0=ignore invisible, 1=hit invisible) */
#define OFF_SB_LOWEST_HP       0x79u       /* uint8_t (0=nearest target, 1=lowest health target) */
#define OFF_SB_SMART           0x7Au       /* uint8_t (hit timing, crosshair-aware strafe, jump reset) */
#define OFF_SB_EDGE            0x7Bu       /* uint8_t (do not walk off drops or into lava) */
#define OFF_ACTOR_ROTATION     0x258u      /* ActorRotationComponent* {pitch, yaw} */
#define RVA_FIX_GROUND_AHEAD   0x426D20u   /* yorune_fix: uint8_t ground_ahead(lp, x, feet_y, z) */

#define SB_HIT_WINDOW_MS       500         /* Bedrock damage immunity: 10 ticks */
#define SB_STEP_IN_MS          380         /* after a hit: when to start closing for the next one */
#define SB_FOLLOW_MS           220         /* after a hit: follow the knockback until then */
#define SB_FOLLOW_DIST         2.0f
#define SB_STANDOFF_DIST       3.1f        /* wait here while the target cannot be hurt */
#define SB_CLOSEST             2.8f        /* when stepping in, do not crowd nearer than this */

typedef struct {
    void    *lp;
    void    *target;
    uint8_t  has_target;
    uint8_t  drive_move;
    uint8_t  was_driving;
    uint8_t  want_sprint;
    uint8_t  in_fwd;
    uint8_t  in_back;
    uint8_t  in_left;
    uint8_t  in_right;
    uint8_t  in_jump;
    uint8_t  eating;
    uint8_t  eat_is_gap;
    uint8_t  eat_saw_use;
    float    vec_side;
    float    vec_fwd;
    float    aim_yaw;
    float    aim_pitch;
    int32_t  aim_ticks;
    int32_t  wtap_ticks;
    int32_t  jump_ticks;
    int32_t  strafe_dir;
    int32_t  strafe_timer;
    int32_t  stuck_ticks;
    int32_t  chase_hop_cd;
    int32_t  eat_slot;
    int32_t  eat_prev_slot;
    int32_t  eat_start_count;
    int32_t  eat_ticks;
    int32_t  eat_cd_ticks;
    int32_t  kite_ticks;
    float    eat_heal_val;
    float    last_x;
    float    last_y;
    float    last_z;
    uint8_t  pos_init;
    uint8_t  pad1[3];
    uint32_t rng;
    int64_t  next_attack_ms;
    int64_t  last_hit_ms;      /* when the current damage-immunity window started */
    int32_t  strafe_lock;      /* ticks before the strafe side may change again */
} SwordBotState;

typedef struct {
    uint8_t *dll_base;
    void    *lp;
    void    *prev_target;
    float    eye_x, eye_y, eye_z;
    float    search_sq;
    uint8_t  mobs;
    uint8_t  allow_invis;
    uint8_t  lowest_hp;
    uint8_t  found;
    uint8_t  smart;
    void    *best_ent;
    float   *best_sv;
    float    best_tx, best_ty, best_tz;
    float    best_dist_sq;
    float    best_score;
} SwordBotSearchCtx;

typedef struct {
    void              **vt;
    SwordBotSearchCtx  *ctx;
    uint64_t            pad[5];
    void               *self_ptr;
} SwordBotStdFunc;

static void         *g_swordbot_mod;
static void         *g_swordbot_vtbl[40];
static void         *g_swordbot_ref_vtbl[2];
static SwordBotState g_sb;

static uint32_t sb_next_rng(void) {
    uint32_t x = g_sb.rng;
    if (x == 0u) x = 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_sb.rng = x;
    return x;
}

static float sb_wrap_deg(float a) {
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}

static MsvcStdString *swordbot_get_raw_name(void *self, MsvcStdString *sret) {
    (void)self;
    kb_make_std_string(sret, "SwordBot");
    return sret;
}

static void swordbot_release_move(uint8_t *base, void *lp) {
    if (!g_sb.was_driving) return;
    g_sb.was_driving = 0;
    g_sb.drive_move = 0;
    g_sb.in_fwd = 0;
    g_sb.in_back = 0;
    g_sb.in_left = 0;
    g_sb.in_right = 0;
    g_sb.in_jump = 0;
    g_sb.want_sprint = 0;
    g_sb.vec_side = 0.0f;
    g_sb.vec_fwd = 0.0f;

    if (!lp) lp = *(void **)(base + RVA_LOCAL_PLAYER);
    if (!lp) return;

    uint8_t *reg = *(uint8_t **)((uint8_t *)lp + 0x10u);
    uint32_t ent = *(uint32_t *)((uint8_t *)lp + 0x18u);
    uint8_t *mic = (uint8_t *)entt_try_get(reg, ent, ENTT_MOVE_INPUT, 0x64u);
    if (mic) {
        mic[0x10] &= 0x7Fu;
        mic[0x11] &= 0x1Eu;
        mic[0x12] &= 0xFEu;
        *(float *)(mic + 0x24) = 0.0f;
        *(float *)(mic + 0x28) = 0.0f;
    }

    void **lp_vt = *(void ***)lp;
    if (lp_vt && lp_vt[VT_SPRINT / 8]) {
        typedef void (*sprint_fn)(void *, uint8_t);
        ((sprint_fn)lp_vt[VT_SPRINT / 8])(lp, 0);
    }
}

static int32_t swordbot_find_best_sword(void *lp);

static void swordbot_stop_eating(uint8_t *base, void *lp, void *gm, uint8_t abort_use) {
    if (!g_sb.eating) return;
    g_sb.eating = 0;
    g_sb.eat_saw_use = 0;
    g_sb.eat_ticks = 0;
    g_sb.eat_cd_ticks = abort_use ? 10 : 16;

    if (!lp) lp = *(void **)(base + RVA_LOCAL_PLAYER);
    if (!gm) gm = *(void **)(base + RVA_GAME_MODE);

    if (abort_use && gm) {
        void **gm_vt = *(void ***)gm;
        if (gm_vt && gm_vt[VT_RELEASE / 8]) {
            typedef void (*rel_fn)(void *);
            ((rel_fn)gm_vt[VT_RELEASE / 8])(gm);
        }
    }

    if (lp && g_sb.eat_prev_slot >= 0 && g_sb.eat_prev_slot <= 8) {
        int32_t sword_slot = swordbot_find_best_sword(lp);
        int32_t restore = (sword_slot >= 0) ? sword_slot : g_sb.eat_prev_slot;
        automace_select_slot(base, lp, restore);
    }
    g_sb.eat_slot = -1;
    g_sb.eat_prev_slot = -1;
}

static void swordbot_reset_state(void) {
    uint32_t old_rng = g_sb.rng ? g_sb.rng : 0xA511E9B3u;
    g_sb.lp = (void *)0;
    g_sb.target = (void *)0;
    g_sb.has_target = 0;
    g_sb.drive_move = 0;
    g_sb.was_driving = 0;
    g_sb.want_sprint = 0;
    g_sb.in_fwd = 0;
    g_sb.in_back = 0;
    g_sb.in_left = 0;
    g_sb.in_right = 0;
    g_sb.in_jump = 0;
    g_sb.eating = 0;
    g_sb.eat_is_gap = 0;
    g_sb.eat_saw_use = 0;
    g_sb.vec_side = 0.0f;
    g_sb.vec_fwd = 0.0f;
    g_sb.aim_ticks = 0;
    g_sb.wtap_ticks = 0;
    g_sb.jump_ticks = 0;
    g_sb.strafe_dir = 1;
    g_sb.strafe_timer = 20;
    g_sb.stuck_ticks = 0;
    g_sb.chase_hop_cd = 0;
    g_sb.eat_slot = -1;
    g_sb.eat_prev_slot = -1;
    g_sb.eat_start_count = 0;
    g_sb.eat_ticks = 0;
    g_sb.eat_cd_ticks = 0;
    g_sb.kite_ticks = 0;
    g_sb.eat_heal_val = 0.0f;
    g_sb.pos_init = 0;
    g_sb.rng = old_rng;
    g_sb.next_attack_ms = 0;
    g_sb.last_hit_ms = 0;
    g_sb.strafe_lock = 0;
}

static void swordbot_on_enable(void *self) {
    g_swordbot_mod = self;
    swordbot_reset_state();
}

static void swordbot_on_disable(void *self) {
    (void)self;
    uint8_t *base = get_dll_base();
    swordbot_stop_eating(base, (void *)0, (void *)0, 1);
    swordbot_release_move(base, (void *)0);
    swordbot_reset_state();
}

static float sb_get_attr(uint8_t *base, void *actor, int32_t id, float fallback) {
    if (!actor) return fallback;
    typedef uint8_t *(*get_attr_fn)(void *, int32_t);
    uint8_t *attr = ((get_attr_fn)(base + RVA_ACTOR_GET_ATTR))(actor, id);
    if (!attr) return fallback;
    return *(float *)(attr + 0x7Cu);
}

/* Estimates armored PvP damage per hit from opponent's held weapon (HP/hit). */
static float swordbot_estimate_opp_hit_dmg(uint8_t *base, void *target) {
    if (!target) return 3.0f;
    typedef uint8_t (*is_player_fn)(void *);
    if (!((is_player_fn)(base + RVA_ACTOR_IS_PLAYER))(target)) {
        return 3.0f; /* average mob melee hit */
    }
    uint8_t *supplies = *(uint8_t **)((uint8_t *)target + OFF_PLAYER_SUPPLIES);
    if (!supplies) return 3.5f;
    void *container = *(void **)(supplies + OFF_SUPPLIES_INV);
    if (!container) return 3.5f;
    void **cvt = *(void ***)container;
    if (!cvt || !cvt[OFF_CONT_GET_ITEM / 8]) return 3.5f;
    int32_t slot = *(int32_t *)(supplies + OFF_SUPPLIES_SLOT);
    if (slot < 0 || slot > 8) return 3.5f;

    typedef void *(*get_item_fn)(void *, int32_t);
    uint8_t *stack = (uint8_t *)((get_item_fn)cvt[OFF_CONT_GET_ITEM / 8])(container, slot);
    if (!stack || stack[0x22u] == 0) return 1.5f;
    void **weak = *(void ***)(stack + OFF_STACK_ITEM_WEAK);
    if (!weak) return 1.5f;
    uint8_t *item = (uint8_t *)(*weak);
    if (!item) return 1.5f;

    uint64_t sz = *(uint64_t *)(item + OFF_ITEM_RAWNAME + 0x10u);
    uint64_t cap = *(uint64_t *)(item + OFF_ITEM_RAWNAME + 0x18u);
    const char *name = (cap >= 16u)
        ? *(const char **)(item + OFF_ITEM_RAWNAME)
        : (const char *)(item + OFF_ITEM_RAWNAME);
    if (!name || sz < 3u || sz > 96u) return 1.5f;

    if (hb_substr_ci(name, sz, "mace")) return 5.0f;
    if (hb_substr_ci(name, sz, "sword") || (hb_substr_ci(name, sz, "axe") && !hb_substr_ci(name, sz, "pickaxe"))) {
        if (hb_substr_ci(name, sz, "netherite")) return 4.5f;
        if (hb_substr_ci(name, sz, "diamond"))   return 4.0f;
        if (hb_substr_ci(name, sz, "iron"))      return 3.2f;
        if (hb_substr_ci(name, sz, "stone"))     return 2.6f;
        return 2.2f;
    }
    if (hb_substr_ci(name, sz, "trident")) return 4.0f;
    return 1.5f;
}

/* Scores a hotbar consumable.
 * mode = 1: gaps only (golden_apple / enchanted_golden_apple)
 * mode = 0: normal safe food only (steak, porkchop, golden_carrot, bread, etc.) */
static int32_t swordbot_food_score(const char *name, uint64_t sz, int mode, float *out_heal_val) {
    if (!name || sz < 3u || sz > 96u) return 0;

    /* Reject bad / poisonous / raw foods */
    if (hb_substr_ci(name, sz, "rotten") || hb_substr_ci(name, sz, "spider_eye") ||
        hb_substr_ci(name, sz, "pufferfish") || hb_substr_ci(name, sz, "poisonous") ||
        hb_substr_ci(name, sz, "suspicious") || hb_substr_ci(name, sz, "raw_") ||
        hb_substr_ci(name, sz, "chorus")) {
        return 0;
    }

    int is_ench_gap = hb_substr_ci(name, sz, "enchanted_golden_apple") ||
                      hb_substr_ci(name, sz, "appleenchanted");
    int is_gap = is_ench_gap || hb_substr_ci(name, sz, "golden_apple");

    if (mode == 1) {
        if (is_ench_gap) { *out_heal_val = 24.0f; return 200; }
        if (is_gap)      { *out_heal_val = 12.0f; return 150; }
        return 0;
    }

    if (is_gap) return 0;
    if (hb_substr_ci(name, sz, "golden_carrot"))  { *out_heal_val = 7.0f; return 95; }
    if (hb_substr_ci(name, sz, "cooked_beef") || hb_substr_ci(name, sz, "steak") ||
        hb_substr_ci(name, sz, "cooked_pork"))    { *out_heal_val = 7.0f; return 92; }
    if (hb_substr_ci(name, sz, "cooked_mutton") || hb_substr_ci(name, sz, "cooked_salmon")) {
        *out_heal_val = 6.0f; return 82;
    }
    if (hb_substr_ci(name, sz, "cooked_chicken") || hb_substr_ci(name, sz, "cooked_rabbit") ||
        hb_substr_ci(name, sz, "cooked_cod") || hb_substr_ci(name, sz, "baked_potato") ||
        hb_substr_ci(name, sz, "pumpkin_pie") || hb_substr_ci(name, sz, "bread")) {
        *out_heal_val = 5.0f; return 72;
    }
    if (hb_substr_ci(name, sz, "apple") || hb_substr_ci(name, sz, "carrot") ||
        hb_substr_ci(name, sz, "melon_slice") || hb_substr_ci(name, sz, "berries") ||
        hb_substr_ci(name, sz, "cookie") || hb_substr_ci(name, sz, "dried_kelp") ||
        (hb_substr_ci(name, sz, "beetroot") && !hb_substr_ci(name, sz, "seed"))) {
        *out_heal_val = 4.0f; return 55;
    }
    return 0;
}

static int32_t swordbot_find_best_consumable(void *lp, int mode, float *out_heal_val, int32_t *out_count) {
    if (!lp) return -1;
    uint8_t *supplies = *(uint8_t **)((uint8_t *)lp + OFF_PLAYER_SUPPLIES);
    if (!supplies) return -1;
    void *container = *(void **)(supplies + OFF_SUPPLIES_INV);
    if (!container) return -1;
    void **cvt = *(void ***)container;
    if (!cvt || !cvt[OFF_CONT_GET_ITEM / 8]) return -1;

    typedef void *(*get_item_fn)(void *, int32_t);
    get_item_fn get_item = (get_item_fn)cvt[OFF_CONT_GET_ITEM / 8];

    int32_t best_slot = -1;
    int32_t best_score = 0;
    float best_heal = 0.0f;
    int32_t best_cnt = 0;

    for (int32_t slot = 0; slot < 9; slot++) {
        uint8_t *stack = (uint8_t *)get_item(container, slot);
        if (!stack || stack[0x22u] == 0) continue;
        void **weak = *(void ***)(stack + OFF_STACK_ITEM_WEAK);
        if (!weak) continue;
        uint8_t *item = (uint8_t *)(*weak);
        if (!item) continue;
        uint64_t sz = *(uint64_t *)(item + OFF_ITEM_RAWNAME + 0x10u);
        uint64_t cap = *(uint64_t *)(item + OFF_ITEM_RAWNAME + 0x18u);
        const char *name = (cap >= 16u)
            ? *(const char **)(item + OFF_ITEM_RAWNAME)
            : (const char *)(item + OFF_ITEM_RAWNAME);
        float hv = 0.0f;
        int32_t sc = swordbot_food_score(name, sz, mode, &hv);
        if (sc > best_score) {
            best_score = sc;
            best_slot = slot;
            best_heal = hv;
            best_cnt = (int32_t)stack[0x22u];
        }
    }
    if (out_heal_val) *out_heal_val = best_heal;
    if (out_count) *out_count = best_cnt;
    return best_slot;
}

/* Computes estimated time (seconds) until opponent reaches melee hit range,
 * and expected incoming damage during t_need_sec seconds of eating. */
static float swordbot_calc_eat_risk(
    uint8_t *base, void *target,
    float my_x, float my_z,
    float opp_x, float opp_z, float opp_vx, float opp_vz,
    float t_need_sec,
    float *out_t_reach
) {
    if (!target) {
        if (out_t_reach) *out_t_reach = 99.0f;
        return 0.0f;
    }
    float dx = my_x - opp_x;
    float dz = my_z - opp_z;
    float hdist = my_sqrtf(dx * dx + dz * dz);
    float gap_dist = hdist - 3.3f;
    if (gap_dist < 0.0f) gap_dist = 0.0f;

    /* Opponent closing speed toward bot (blocks/sec), assuming at least sprint 5.6 b/s
     * minus our ~1.3 b/s slow backpedal/strafe while eating */
    float v_toward = 0.0f;
    if (hdist > 0.05f) {
        v_toward = ((dx * opp_vx + dz * opp_vz) / hdist) * 20.0f;
    }
    float opp_speed = (v_toward > 5.6f) ? v_toward : 5.6f;
    float net_close = opp_speed - 1.3f;
    if (net_close < 3.8f) net_close = 3.8f;

    float t_reach = gap_dist / net_close;
    if (out_t_reach) *out_t_reach = t_reach;

    if (t_reach >= t_need_sec) return 0.0f;

    float t_exposed = t_need_sec - t_reach;
    int32_t hits = 1 + (int32_t)(t_exposed / 0.50f); /* 0.5s Bedrock hurt invuln */
    if (hits > 4) hits = 4;

    float hit_dmg = swordbot_estimate_opp_hit_dmg(base, target);
    return (float)hits * hit_dmg;
}

/* Calls GameMode::useItem (gm->vt+0x58, MC 26.71 InteractionResult* (gm, sret, stack, 0)) */
static void swordbot_trigger_use_item(void *gm, void *stack) {
    if (!gm || !stack) return;
    void **gm_vt = *(void ***)gm;
    if (!gm_vt || !gm_vt[0x58 / 8]) return;
    struct { uint32_t res; uint32_t pad; } out_res;
    out_res.res = 0; out_res.pad = 0;
    typedef void *(*use_item_fn)(void *, void *, void *, uint8_t);
    ((use_item_fn)gm_vt[0x58 / 8])(gm, &out_res, stack, 0);
}

/* Scores a hotbar weapon: swords highest by tier, axes as fallback. */
static int32_t swordbot_weapon_score(const char *name, uint64_t sz) {
    if (!name || sz < 3u || sz > 96u) return 0;
    if (hb_substr_ci(name, sz, "sword")) {
        if (hb_substr_ci(name, sz, "netherite")) return 100;
        if (hb_substr_ci(name, sz, "diamond"))   return 90;
        if (hb_substr_ci(name, sz, "iron"))      return 80;
        if (hb_substr_ci(name, sz, "stone"))     return 70;
        if (hb_substr_ci(name, sz, "golden") || hb_substr_ci(name, sz, "gold")) return 60;
        if (hb_substr_ci(name, sz, "wooden") || hb_substr_ci(name, sz, "wood")) return 50;
        return 45;
    }
    if (hb_substr_ci(name, sz, "axe") && !hb_substr_ci(name, sz, "pickaxe")) {
        if (hb_substr_ci(name, sz, "netherite")) return 35;
        if (hb_substr_ci(name, sz, "diamond"))   return 30;
        if (hb_substr_ci(name, sz, "iron"))      return 25;
        if (hb_substr_ci(name, sz, "stone"))     return 20;
        return 15;
    }
    return 0;
}

static int32_t swordbot_find_best_sword(void *lp) {
    if (!lp) return -1;
    uint8_t *supplies = *(uint8_t **)((uint8_t *)lp + OFF_PLAYER_SUPPLIES);
    if (!supplies) return -1;
    void *container = *(void **)(supplies + OFF_SUPPLIES_INV);
    if (!container) return -1;
    void **cvt = *(void ***)container;
    if (!cvt || !cvt[OFF_CONT_GET_ITEM / 8]) return -1;

    typedef void *(*get_item_fn)(void *, int32_t);
    get_item_fn get_item = (get_item_fn)cvt[OFF_CONT_GET_ITEM / 8];

    int32_t cur_slot = *(int32_t *)(supplies + OFF_SUPPLIES_SLOT);
    int32_t best_slot = -1;
    int32_t best_score = 0;

    for (int32_t slot = 0; slot < 9; slot++) {
        uint8_t *stack = (uint8_t *)get_item(container, slot);
        if (!stack || stack[0x22u] == 0) continue;
        void **weak = *(void ***)(stack + OFF_STACK_ITEM_WEAK);
        if (!weak) continue;
        uint8_t *item = (uint8_t *)(*weak);
        if (!item) continue;
        uint64_t sz = *(uint64_t *)(item + OFF_ITEM_RAWNAME + 0x10u);
        uint64_t cap = *(uint64_t *)(item + OFF_ITEM_RAWNAME + 0x18u);
        const char *name = (cap >= 16u)
            ? *(const char **)(item + OFF_ITEM_RAWNAME)
            : (const char *)(item + OFF_ITEM_RAWNAME);
        int32_t sc = swordbot_weapon_score(name, sz);
        if (sc > best_score || (sc > 0 && sc == best_score && slot == cur_slot)) {
            best_score = sc;
            best_slot = slot;
        }
    }
    return best_slot;
}

static void swordbot_apply_move_input(uint8_t *mic) {
    if (!mic || !g_sb.drive_move) return;
    /* Clear previous movement/jump bits before writing bot state */
    mic[0x10] &= 0x7Fu;
    mic[0x11] &= 0x1Eu;
    mic[0x12] &= 0xFEu;

    if (g_sb.in_jump)     mic[0x10] |= 0x80u;
    if (g_sb.want_sprint) mic[0x11] |= 0x01u;
    if (g_sb.in_fwd)      mic[0x11] |= 0x20u;
    if (g_sb.in_back)     mic[0x11] |= 0x40u;
    if (g_sb.in_left)     mic[0x11] |= 0x80u;
    if (g_sb.in_right)    mic[0x12] |= 0x01u;

    *(float *)(mic + 0x24) = g_sb.vec_side;
    *(float *)(mic + 0x28) = g_sb.vec_fwd;
}

static void swordbot_entity_cb(void *fn_obj, void **actor_ptr, uint8_t *is_regular) {
    (void)is_regular;
    SwordBotStdFunc *fn = (SwordBotStdFunc *)fn_obj;
    SwordBotSearchCtx *ctx = fn->ctx;
    void *ent = *actor_ptr;
    if (!ent || ent == ctx->lp) return;

    typedef uint8_t (*is_valid_fn)(void *, uint8_t);
    if (!((is_valid_fn)(ctx->dll_base + RVA_IS_VALID_TARGET))(ent, ctx->mobs)) return;

    /* Skip invisible targets (ActorFlags::INVISIBLE = 5, verified MC 26.71 LP vt+0x0F8) unless Invis is ON */
    if (!ctx->allow_invis) {
        typedef uint8_t (*get_flag_fn)(void *, int32_t);
        if (((get_flag_fn)(ctx->dll_base + RVA_ACTOR_GET_FLAG))(ent, 5)) return;
    }

    float *sv = *(float **)((uint8_t *)ent + OFF_ACTOR_SV);
    if (!sv) return;
    float *box = *(float **)((uint8_t *)ent + OFF_ACTOR_AABB);

    float tx, ty, tz, dist_sq;
    if (box) {
        tx = 0.5f * (box[0] + box[3]);
        ty = box[1] + 0.65f * (box[4] - box[1]); /* upper chest aim */
        tz = 0.5f * (box[2] + box[5]);

        /* Velocity lead for strafing targets; SmartFight leads a little over one tick */
        float lead = ctx->smart ? 1.2f : 0.35f;
        tx += sv[6] * lead;
        tz += sv[8] * lead;
        if (ctx->smart) {
            ty = ctx->eye_y;
            if (ty > box[4] - 0.15f) ty = box[4] - 0.15f;
            if (ty < box[1] + 0.5f) ty = box[1] + 0.5f;
        }

        float qx = ctx->eye_x;
        if (qx < box[0]) qx = box[0]; else if (qx > box[3]) qx = box[3];
        float qy = ctx->eye_y;
        if (qy < box[1]) qy = box[1]; else if (qy > box[4]) qy = box[4];
        float qz = ctx->eye_z;
        if (qz < box[2]) qz = box[2]; else if (qz > box[5]) qz = box[5];

        float dx = qx - ctx->eye_x;
        float dy = qy - ctx->eye_y;
        float dz = qz - ctx->eye_z;
        dist_sq = dx * dx + dy * dy + dz * dz;
    } else {
        tx = sv[0];
        ty = sv[1] + 1.15f;
        tz = sv[2];
        float dx = tx - ctx->eye_x;
        float dy = ty - ctx->eye_y;
        float dz = tz - ctx->eye_z;
        dist_sq = dx * dx + dy * dy + dz * dz;
    }

    if (dist_sq > ctx->search_sq) return;

    /* Target priority: LowestHP (effective HP, tie-break by distance) OR strict Nearest */
    float dist = my_sqrtf(dist_sq);
    float score;
    if (ctx->lowest_hp) {
        float eff_hp = sb_get_attr(ctx->dll_base, ent, 7, 20.0f) +
                       sb_get_attr(ctx->dll_base, ent, 14, 0.0f);
        if (eff_hp < 0.0f) eff_hp = 0.0f;
        score = eff_hp * 100.0f + dist;
    } else {
        score = dist;
    }

    if (ctx->smart && ent == ctx->prev_target) score = ctx->lowest_hp ? score - 150.0f : score * 0.75f;

    if (!ctx->found || score < ctx->best_score) {
        ctx->found = 1;
        ctx->best_score = score;
        ctx->best_dist_sq = dist_sq;
        ctx->best_ent = ent;
        ctx->best_sv = sv;
        ctx->best_tx = tx;
        ctx->best_ty = ty;
        ctx->best_tz = tz;
    }
}

static void swordbot_on_tick(void *self, void *gm) {
    if (!self) return;
    g_swordbot_mod = self;
    uint8_t *mod = (uint8_t *)self;
    uint8_t *base = get_dll_base();

    void *lp = *(void **)(base + RVA_LOCAL_PLAYER);
    if (!lp) {
        swordbot_reset_state();
        return;
    }

    /* Pause cleanly while ClickGUI / chat / inventory screen is open */
    typedef uint8_t (*can_use_fn)(void);
    if (kb_is_clickgui_open(base) || !((can_use_fn)(base + RVA_CAN_USE_KEYS))()) {
        g_sb.has_target = 0;
        g_sb.aim_ticks = 0;
        if (g_sb.eating) swordbot_stop_eating(base, lp, gm, 1);
        swordbot_release_move(base, lp);
        return;
    }

    float *sv = *(float **)((uint8_t *)lp + OFF_ACTOR_SV);
    float *rot = *(float **)((uint8_t *)lp + 0x258u);
    if (!sv || !rot) return;

    float cur_x = sv[0], cur_y = sv[1], cur_z = sv[2];
    float moved_h = 0.0f;
    float step_dy = 0.0f;
    if (!g_sb.pos_init || g_sb.lp != lp) {
        g_sb.lp = lp;
        g_sb.last_x = cur_x;
        g_sb.last_y = cur_y;
        g_sb.last_z = cur_z;
        g_sb.pos_init = 1;
    } else {
        float mdx = cur_x - g_sb.last_x;
        float mdz = cur_z - g_sb.last_z;
        moved_h = my_sqrtf(mdx * mdx + mdz * mdz);
        step_dy = cur_y - g_sb.last_y;
        g_sb.last_x = cur_x;
        g_sb.last_y = cur_y;
        g_sb.last_z = cur_z;
    }

    if (g_sb.wtap_ticks > 0)   g_sb.wtap_ticks--;
    if (g_sb.jump_ticks > 0)   g_sb.jump_ticks--;
    if (g_sb.chase_hop_cd > 0) g_sb.chase_hop_cd--;
    if (g_sb.aim_ticks > 0)    g_sb.aim_ticks--;
    if (g_sb.eat_cd_ticks > 0) g_sb.eat_cd_ticks--;
    if (g_sb.kite_ticks > 0)   g_sb.kite_ticks--;
    if (g_sb.strafe_lock > 0)  g_sb.strafe_lock--;

    if (!gm) gm = *(void **)(base + RVA_GAME_MODE);

    float range = *(float *)(mod + OFF_SB_RANGE);
    if (range < 2.0f) range = 2.0f;
    if (range > 6.5f) range = 6.5f;

    float search_range = *(float *)(mod + OFF_SB_SEARCH_RANGE);
    if (search_range < range) search_range = range;
    if (search_range > 48.0f) search_range = 48.0f;

    float *lp_box = *(float **)((uint8_t *)lp + OFF_ACTOR_AABB);
    float eye_x = cur_x;
    float eye_y = lp_box ? (lp_box[1] + 1.62f) : cur_y;
    float eye_z = cur_z;

    SwordBotSearchCtx ctx;
    ctx.dll_base = base;
    ctx.lp = lp;
    ctx.prev_target = g_sb.target;
    ctx.eye_x = eye_x;
    ctx.eye_y = eye_y;
    ctx.eye_z = eye_z;
    ctx.search_sq = search_range * search_range;
    ctx.mobs = mod[OFF_SB_MOBS];
    ctx.allow_invis = mod[OFF_SB_INVIS];
    ctx.lowest_hp = mod[OFF_SB_LOWEST_HP];
    ctx.found = 0;
    ctx.smart = mod[OFF_SB_SMART];
    ctx.best_ent = (void *)0;
    ctx.best_sv = (float *)0;
    ctx.best_tx = 0.0f; ctx.best_ty = 0.0f; ctx.best_tz = 0.0f;
    ctx.best_dist_sq = 1e9f;
    ctx.best_score = 1e9f;

    void *cb_vt[6];
    for (int i = 0; i < 6; i++) cb_vt[i] = (void *)0;
    void * volatile cb_ptr = (void *)swordbot_entity_cb;
    cb_vt[2] = cb_ptr;
    SwordBotStdFunc fn;
    fn.vt = cb_vt;
    fn.ctx = &ctx;
    fn.pad[0] = 0; fn.pad[1] = 0; fn.pad[2] = 0; fn.pad[3] = 0; fn.pad[4] = 0;
    fn.self_ptr = &fn;

    typedef void (*foreach_fn)(void *, void *);
    ((foreach_fn)(base + RVA_FOREACH_ENTITY))(base + RVA_GAME_DATA, &fn);

    /* Read bot's current HP, Absorption, Hunger & opponent's HP */
    float my_hp     = sb_get_attr(base, lp, 7, 20.0f);
    float my_abs    = sb_get_attr(base, lp, 14, 0.0f);
    float my_eff_hp = my_hp + my_abs;
    float my_hunger = sb_get_attr(base, lp, 1, 20.0f);
    float opp_hp    = ctx.found ? (sb_get_attr(base, ctx.best_ent, 7, 20.0f) + sb_get_attr(base, ctx.best_ent, 14, 0.0f)) : 20.0f;
    float gap_hp    = *(float *)(mod + OFF_SB_GAP_HP);
    if (gap_hp < 4.0f) gap_hp = 4.0f;
    if (gap_hp > 19.5f) gap_hp = 19.5f;

    /* 0. Tactical AutoEat / AutoGap state machine */
    uint8_t want_kite_for_gap = 0;
    if (mod[OFF_SB_AUTO_EAT]) {
        uint8_t *supplies = *(uint8_t **)((uint8_t *)lp + OFF_PLAYER_SUPPLIES);
        void *container = supplies ? *(void **)(supplies + OFF_SUPPLIES_INV) : (void *)0;

        if (g_sb.eating) {
            g_sb.eat_ticks++;
            uint8_t in_use_cnt = *((uint8_t *)lp + OFF_PLAYER_USE_COUNT);
            if (in_use_cnt > 0) g_sb.eat_saw_use = 1;

            /* Inspect current stack count in eat_slot */
            int32_t cur_cnt = 0;
            void *eat_stack = (void *)0;
            if (container && g_sb.eat_slot >= 0 && g_sb.eat_slot <= 8) {
                void **cvt = *(void ***)container;
                if (cvt && cvt[OFF_CONT_GET_ITEM / 8]) {
                    typedef void *(*get_item_fn)(void *, int32_t);
                    eat_stack = ((get_item_fn)cvt[OFF_CONT_GET_ITEM / 8])(container, g_sb.eat_slot);
                    if (eat_stack) cur_cnt = (int32_t)((uint8_t *)eat_stack)[0x22u];
                }
            }

            /* Check completion: consumed 1 item, or use animation finished, or timeout */
            uint8_t finished = 0;
            uint8_t abort_eat = 0;
            if (cur_cnt < g_sb.eat_start_count || cur_cnt <= 0) {
                finished = 1;
            } else if (g_sb.eat_saw_use && in_use_cnt == 0 && g_sb.eat_ticks >= 6) {
                finished = 1;
            } else if (!g_sb.eat_saw_use && g_sb.eat_ticks >= 8) {
                abort_eat = 1;
            } else if (g_sb.eat_ticks >= 40) {
                finished = 1;
            }

            /* Emergency mid-eat abort if opponent rushes in and remaining damage is lethal/excessive */
            if (!finished && !abort_eat && ctx.found && ctx.best_sv && g_sb.eat_ticks < 24) {
                float t_rem = (float)(33 - g_sb.eat_ticks) / 20.0f;
                if (t_rem < 0.1f) t_rem = 0.1f;
                float t_reach = 99.0f;
                float rem_dmg = swordbot_calc_eat_risk(
                    base, ctx.best_ent, cur_x, cur_z,
                    ctx.best_sv[0], ctx.best_sv[2], ctx.best_sv[6], ctx.best_sv[8],
                    t_rem, &t_reach
                );
                if (rem_dmg > 0.0f && (my_eff_hp - rem_dmg <= 3.5f || rem_dmg >= my_eff_hp * 0.55f)) {
                    abort_eat = 1;
                }
            }

            if (finished || abort_eat) {
                swordbot_stop_eating(base, lp, gm, abort_eat);
            } else {
                /* Keep eat_slot selected & trigger useItem if not started yet */
                if (supplies && *(int32_t *)(supplies + OFF_SUPPLIES_SLOT) != g_sb.eat_slot) {
                    automace_select_slot(base, lp, g_sb.eat_slot);
                }
                if (in_use_cnt == 0 && eat_stack && gm && (g_sb.eat_ticks == 1 || g_sb.eat_ticks == 4)) {
                    swordbot_trigger_use_item(gm, eat_stack);
                }
            }
        } else if (g_sb.eat_cd_ticks <= 0 && g_automace.swap_back_ticks <= 0 && supplies && container && gm) {
            /* Decide whether we want to gap or eat normal food */
            uint8_t kill_confirm = (ctx.found && opp_hp > 0.5f && opp_hp <= 5.0f &&
                                    my_eff_hp >= opp_hp + 3.0f && my_eff_hp >= 7.0f) ? 1 : 0;

            int32_t pick_slot = -1;
            int32_t pick_cnt = 0;
            float pick_heal = 0.0f;
            uint8_t pick_is_gap = 0;

            if (!kill_confirm) {
                /* Priority 1: Golden Apple / Enchanted Golden Apple when HP is low or losing trade */
                uint8_t need_gap = (my_abs < 4.0f) && (
                    my_hp <= gap_hp ||
                    (ctx.found && my_eff_hp < opp_hp - 3.0f && my_hp <= gap_hp + 2.0f)
                );
                if (need_gap) {
                    pick_slot = swordbot_find_best_consumable(lp, 1, &pick_heal, &pick_cnt);
                    if (pick_slot >= 0) pick_is_gap = 1;
                }

                /* Priority 2: Normal food when hunger is down (or between fights to heal up) */
                if (pick_slot < 0 && my_hunger < 19.5f) {
                    uint8_t need_food = (my_hunger <= 14.0f) ||
                                        (my_hp <= 16.0f && my_hunger <= 17.5f) ||
                                        (!ctx.found && my_hunger <= 17.0f);
                    if (need_food) {
                        pick_slot = swordbot_find_best_consumable(lp, 0, &pick_heal, &pick_cnt);
                        pick_is_gap = 0;
                    }
                }
            }

            if (pick_slot >= 0 && pick_cnt > 0) {
                /* Evaluate time-to-reach vs expected incoming damage relative to our HP & opponent HP */
                float t_eat = 1.65f; /* 33 ticks = 1.65s */
                float t_reach = 99.0f;
                float exp_dmg = 0.0f;
                if (ctx.found && ctx.best_sv) {
                    exp_dmg = swordbot_calc_eat_risk(
                        base, ctx.best_ent, cur_x, cur_z,
                        ctx.best_sv[0], ctx.best_sv[2], ctx.best_sv[6], ctx.best_sv[8],
                        t_eat, &t_reach
                    );
                }

                uint8_t safe_to_eat = 0;
                if (!ctx.found || t_reach >= t_eat) {
                    /* Plenty of time before opponent reaches bot: 0 incoming hits */
                    safe_to_eat = 1;
                } else {
                    /* Check damage is small compared to our health & the heal value, and leaves us strong vs opponent */
                    uint8_t survives    = (my_eff_hp - exp_dmg >= 4.5f) ? 1 : 0;
                    uint8_t low_vs_hp   = (exp_dmg <= my_eff_hp * 0.38f) ? 1 : 0;
                    uint8_t worth_trade = pick_is_gap
                        ? ((exp_dmg <= pick_heal * 0.50f) ? 1 : 0)
                        : ((t_reach >= t_eat - 0.35f && exp_dmg <= 3.5f) ? 1 : 0);
                    uint8_t good_vs_opp = (exp_dmg <= 0.01f || (my_eff_hp + pick_heal - exp_dmg) >= opp_hp * 0.65f) ? 1 : 0;
                    if (survives && low_vs_hp && worth_trade && good_vs_opp) {
                        safe_to_eat = 1;
                    } else if (pick_is_gap && my_hp <= 10.5f && g_sb.kite_ticks <= 0) {
                        /* Low HP with a gap ready, not enough space yet: briefly kite to open enough time */
                        want_kite_for_gap = 1;
                    }
                }

                if (safe_to_eat) {
                    int32_t cur_slot = *(int32_t *)(supplies + OFF_SUPPLIES_SLOT);
                    g_sb.eat_prev_slot = cur_slot;
                    g_sb.eat_slot = pick_slot;
                    g_sb.eat_start_count = pick_cnt;
                    g_sb.eat_is_gap = pick_is_gap;
                    g_sb.eat_heal_val = pick_heal;
                    g_sb.eat_ticks = 0;
                    g_sb.eat_saw_use = 0;
                    g_sb.eating = 1;
                    g_sb.kite_ticks = 0;

                    if (cur_slot != pick_slot) {
                        automace_select_slot(base, lp, pick_slot);
                    }
                    void **cvt = *(void ***)container;
                    if (cvt && cvt[OFF_CONT_GET_ITEM / 8]) {
                        typedef void *(*get_item_fn)(void *, int32_t);
                        void *st = ((get_item_fn)cvt[OFF_CONT_GET_ITEM / 8])(container, pick_slot);
                        if (st) swordbot_trigger_use_item(gm, st);
                    }
                }
            }
        }
    } else if (g_sb.eating) {
        swordbot_stop_eating(base, lp, gm, 1);
    }

    if (!ctx.found || !ctx.best_ent || !ctx.best_sv) {
        g_sb.target = (void *)0;
        g_sb.has_target = 0;
        g_sb.stuck_ticks = 0;
        swordbot_release_move(base, lp);
        return;
    }

    g_sb.target = ctx.best_ent;
    g_sb.has_target = 1;

    /* 1. Compute exact aim angles toward target */
    automace_compute_aim(eye_x, eye_y, eye_z, ctx.best_tx, ctx.best_ty, ctx.best_tz,
                         &g_sb.aim_yaw, &g_sb.aim_pitch);
    g_sb.aim_ticks = 4;

    /* 2. AutoSword: switch to highest-tier sword (yield if eating/gapping or AutoMace is mid-smash swap) */
    if (!g_sb.eating && mod[OFF_SB_AUTO_SWORD] && g_automace.swap_back_ticks <= 0) {
        int32_t sword_slot = swordbot_find_best_sword(lp);
        if (sword_slot >= 0) {
            uint8_t *supplies = *(uint8_t **)((uint8_t *)lp + OFF_PLAYER_SUPPLIES);
            if (supplies && *(int32_t *)(supplies + OFF_SUPPLIES_SLOT) != sword_slot) {
                automace_select_slot(base, lp, sword_slot);
            }
        }
    }

    /* 3. Combat Movement AI (chase, spacing, circle-strafe, W-tap, eat-retreat, obstacle/crit jump) */
    if (mod[OFF_SB_AUTO_MOVE]) {
        float hdx = ctx.best_tx - cur_x;
        float hdz = ctx.best_tz - cur_z;
        float hdist = my_sqrtf(hdx * hdx + hdz * hdz);
        float to_x = (hdist > 0.05f) ? (hdx / hdist) : 0.0f;
        float to_z = (hdist > 0.05f) ? (hdz / hdist) : 0.0f;

        /* Strafe direction timer & random flip */
        if (g_sb.strafe_dir != 1 && g_sb.strafe_dir != -1) g_sb.strafe_dir = 1;
        g_sb.strafe_timer--;
        if (g_sb.strafe_timer <= 0) {
            g_sb.strafe_dir = -g_sb.strafe_dir;
            g_sb.strafe_timer = 18 + (int32_t)(sb_next_rng() % 20u);
        }

        uint8_t smart = mod[OFF_SB_SMART];
        uint8_t grounded = (my_fabsf(step_dy) < 0.008f) ? 1 : 0;
        float perp_x = -to_z;
        float perp_z =  to_x;

        int32_t since_hit = 10000;
        if (g_sb.last_hit_ms) {
            typedef int64_t (*clock_fn)(void);
            int64_t age = ((clock_fn)(base + RVA_CLOCK_NOW_MS))() - g_sb.last_hit_ms;
            since_hit = (age > 10000) ? 10000 : (int32_t)age;
        }

        if (smart) {
            float *orot = *(float **)((uint8_t *)ctx.best_ent + OFF_ACTOR_ROTATION);
            if (orot) {
                float oy = orot[1] * DEG2RAD_F;
                float fx = -my_sinf(oy), fz = my_cosf(oy);
                float along = -to_x * fx - to_z * fz;          /* us, seen along their view */
                float off_x = -to_x - fx * along, off_z = -to_z - fz * along;
                float side = off_x * perp_x + off_z * perp_z;  /* which side of their aim we are on */
                if (my_fabsf(side) > 0.12f && g_sb.strafe_lock <= 0 && along > 0.0f) {
                    int32_t want = (side > 0.0f) ? 1 : -1;
                    if (want != g_sb.strafe_dir) {
                        g_sb.strafe_dir = want;
                        g_sb.strafe_lock = 6;
                    }
                    g_sb.strafe_timer = 8 + (int32_t)(sb_next_rng() % 13u);
                }
            }
        }

        /* Forward / combo spacing + W-tap sprint reset / eat-kite retreat */
        float fwd_w = 0.0f;
        uint8_t sprint = 0;
        if (g_sb.eating) {
            /* Backpedal + strafe away while eating to maximize time before opponent reaches us */
            fwd_w = -1.0f;
            sprint = 0;
        } else if (want_kite_for_gap) {
            /* Briefly back-strafe to open enough space for a safe gap */
            fwd_w = -1.0f;
            sprint = 0;
            g_sb.kite_ticks = 6;
        } else if (g_sb.wtap_ticks > 0) {
            /* Brief forward+sprint release for clean KB reset */
            fwd_w = 0.0f;
            sprint = 0;
        } else if (smart && hdist < 6.0f) {
            /* Fight around the target's immunity window: follow the knockback, stand off
             * while they cannot be hurt, then sprint back in as they can be again. */
            uint8_t losing = (my_eff_hp <= 8.0f && opp_hp > my_eff_hp + 3.0f) ? 1 : 0;
            if (since_hit >= SB_STEP_IN_MS) {
                fwd_w = (hdist > (losing ? 2.4f : SB_CLOSEST)) ? 1.0f : -0.55f;
            } else {
                float ideal = (since_hit < SB_FOLLOW_MS) ? SB_FOLLOW_DIST : (losing ? 3.5f : SB_STANDOFF_DIST);
                fwd_w = (hdist > ideal + 0.15f) ? 1.0f : ((hdist < ideal - 0.35f) ? -0.7f : 0.0f);
            }
            sprint = (fwd_w > 0.5f) ? 1 : 0;
        } else if (hdist > 2.85f) {
            fwd_w = 1.0f;
            sprint = 1;
        } else if (hdist > 2.05f) {
            fwd_w = 0.55f;
            sprint = 1;
        } else {
            /* Too close (clipping): ease back slightly while strafing */
            fwd_w = -0.55f;
            sprint = 0;
        }

        /* Circle-strafe when within engagement radius */
        float strafe_w = 0.0f;
        if (mod[OFF_SB_STRAFE] && (hdist < 6.5f || g_sb.eating || want_kite_for_gap)) {
            float perp_scale = (g_sb.eating || want_kite_for_gap) ? 0.75f : ((hdist < 4.5f) ? 0.95f : 0.55f);
            strafe_w = (float)g_sb.strafe_dir * perp_scale;
            /* go straight in for the next hit; weaving here cost more than it dodged */
            if (smart && since_hit >= SB_STEP_IN_MS && hdist < 6.0f) strafe_w = 0.0f;
        }

        /* Stuck / obstacle jump detection */
        if (!g_sb.eating && fwd_w > 0.4f && hdist > 2.3f && moved_h < 0.045f) {
            g_sb.stuck_ticks++;
            if (g_sb.stuck_ticks >= 3) {
                g_sb.jump_ticks = 3;
                g_sb.stuck_ticks = 0;
                /* Flip strafe direction if blocked sideways */
                g_sb.strafe_dir = -g_sb.strafe_dir;
                g_sb.strafe_timer = 18;
            }
        } else {
            g_sb.stuck_ticks = 0;
        }

        /* JumpCrits or sprint-hop when chasing across open ground (skip while eating) */
        if (!g_sb.eating && grounded && g_sb.jump_ticks <= 0) {
            if (mod[OFF_SB_JUMP_CRITS] && hdist <= (range + 1.0f)) {
                g_sb.jump_ticks = 2;
            } else if (hdist > 7.0f && g_sb.chase_hop_cd <= 0 && fwd_w > 0.8f) {
                g_sb.jump_ticks = 2;
                g_sb.chase_hop_cd = 12;
            }
        }

        /* Desired world-space horizontal vector */
        float wx = to_x * fwd_w + perp_x * strafe_w;
        float wz = to_z * fwd_w + perp_z * strafe_w;

        if (mod[OFF_SB_EDGE] && grounded && lp_box) {
            typedef uint8_t (*ground_fn)(void *, float, float, float);
            ground_fn ground = (ground_fn)(base + RVA_FIX_GROUND_AHEAD);
            float len = my_sqrtf(wx * wx + wz * wz);
            if (len > 0.1f && !ground(lp, cur_x + wx / len * 0.9f, lp_box[1], cur_z + wz / len * 0.9f)) {
                /* try the other way round, then straight, then stand still */
                float ax = to_x * fwd_w - perp_x * strafe_w, az = to_z * fwd_w - perp_z * strafe_w;
                float alen = my_sqrtf(ax * ax + az * az);
                if (alen > 0.1f && ground(lp, cur_x + ax / alen * 0.9f, lp_box[1], cur_z + az / alen * 0.9f)) {
                    wx = ax;
                    wz = az;
                    g_sb.strafe_dir = -g_sb.strafe_dir;
                    g_sb.strafe_lock = 12;
                } else if (fwd_w > 0.0f && ground(lp, cur_x + to_x * 0.9f, lp_box[1], cur_z + to_z * 0.9f)) {
                    wx = to_x * fwd_w;
                    wz = to_z * fwd_w;
                } else {
                    wx = wz = 0.0f;
                    sprint = 0;
                    g_sb.jump_ticks = 0;
                }
            }
        }

        /* Project onto LocalPlayer's actual yaw so movement works in BOTH Visible and Silent modes */
        float yaw_rad = rot[1] * DEG2RAD_F;
        float sy = my_sinf(yaw_rad);
        float cy = my_cosf(yaw_rad);
        float cam_fwd_x   = -sy;
        float cam_fwd_z   =  cy;
        float cam_right_x = -cy;
        float cam_right_z = -sy;

        float lf = wx * cam_fwd_x   + wz * cam_fwd_z;
        float lr = wx * cam_right_x + wz * cam_right_z;

        g_sb.in_fwd   = (lf >  0.25f) ? 1 : 0;
        g_sb.in_back  = (lf < -0.25f) ? 1 : 0;
        g_sb.in_right = (lr >  0.25f) ? 1 : 0;
        g_sb.in_left  = (lr < -0.25f) ? 1 : 0;
        g_sb.in_jump  = (g_sb.jump_ticks > 0) ? 1 : 0;
        g_sb.want_sprint = (sprint && g_sb.in_fwd) ? 1 : 0;

        float vs = (g_sb.in_left ? 1.0f : 0.0f) - (g_sb.in_right ? 1.0f : 0.0f);
        float vf = (g_sb.in_fwd  ? 1.0f : 0.0f) - (g_sb.in_back  ? 1.0f : 0.0f);
        if (vs != 0.0f && vf != 0.0f) {
            vs *= 0.70710678f;
            vf *= 0.70710678f;
        }
        g_sb.vec_side = vs;
        g_sb.vec_fwd  = vf;
        g_sb.drive_move = 1;
        g_sb.was_driving = 1;

        /* Apply sprint state via LocalPlayer::setSprinting (vt+0x470) */
        void **lp_vt = *(void ***)lp;
        if (lp_vt && lp_vt[VT_SPRINT / 8]) {
            typedef void (*sprint_fn)(void *, uint8_t);
            ((sprint_fn)lp_vt[VT_SPRINT / 8])(lp, g_sb.want_sprint);
        }

        uint8_t *reg = *(uint8_t **)((uint8_t *)lp + 0x10u);
        uint32_t ent = *(uint32_t *)((uint8_t *)lp + 0x18u);
        uint8_t *mic = (uint8_t *)entt_try_get(reg, ent, ENTT_MOVE_INPUT, 0x64u);
        swordbot_apply_move_input(mic);
    } else {
        swordbot_release_move(base, lp);
    }

    /* 4. Attack within Range at configured CPS (paused while actively eating/gapping) */
    if (!g_sb.eating && ctx.best_dist_sq <= (range * range)) {
        typedef int64_t (*clock_fn)(void);
        int64_t now_ms = ((clock_fn)(base + RVA_CLOCK_NOW_MS))();
        uint8_t due = now_ms >= g_sb.next_attack_ms;
        if (mod[OFF_SB_SMART] && g_sb.last_hit_ms &&
            now_ms - g_sb.last_hit_ms >= SB_HIT_WINDOW_MS - 20 && now_ms - g_sb.last_hit_ms < SB_HIT_WINDOW_MS + 200)
            due = 1;
        if (due) {
            float cps = *(float *)(mod + OFF_SB_CPS);
            if (cps < 1.0f) cps = 1.0f;
            if (cps > 20.0f) cps = 20.0f;
            int64_t base_delay = (int64_t)(1000.0f / cps);
            int64_t jitter = (int64_t)(sb_next_rng() % 21u) - 10; /* -10..+10 ms */
            int64_t delay = base_delay + jitter;
            if (delay < 45) delay = 45;
            g_sb.next_attack_ms = now_ms + delay;

            if (gm) {
                /* Swing arm (LocalPlayer::vt+0x368) */
                void **lp_vt = *(void ***)lp;
                if (lp_vt && lp_vt[VT_SWING / 8]) {
                    typedef void (*swing_fn)(void *, uint8_t, int32_t);
                    ((swing_fn)lp_vt[VT_SWING / 8])(lp, 4, 0);
                }

                /* Attack target (GameMode::attack @ gm->vt+0x78) */
                void **gm_vt = *(void ***)gm;
                if (gm_vt && *(void **)((uint8_t *)gm_vt + ROOMY(VT_ATTACK))) {
                    typedef uint8_t (*attack_fn)(void *, void *, float *);
                    (*(attack_fn *)((uint8_t *)gm_vt + ROOMY(VT_ATTACK)))(gm, ctx.best_ent, ctx.best_sv);
                }

                /* Trigger W-Tap sprint reset right after a hit when sprinting forward.
                 * SmartFight does it only for the click that opens an immunity window; the
                 * others cannot hurt, and resetting on every click meant hardly sprinting. */
                uint8_t counts = 1;
                if (mod[OFF_SB_SMART]) {
                    counts = (now_ms - g_sb.last_hit_ms >= SB_HIT_WINDOW_MS - 20) ? 1 : 0;
                    if (counts) g_sb.last_hit_ms = now_ms;
                }
                if (counts && mod[OFF_SB_WTAP] && g_sb.want_sprint && g_sb.wtap_ticks <= 0) {
                    g_sb.wtap_ticks = 2;
                }
            }
        }
    }
}

/* IModule::vt+0x80 (onLevelRender): Smooth 60+ FPS visible camera tracking when Silent is OFF */
static void swordbot_on_level_render(void *self) {
    if (!self) return;
    uint8_t *mod = (uint8_t *)self;
    if (mod[OFF_SB_SILENT]) return; /* Silent mode keeps camera completely free */
    if (!g_sb.has_target || g_sb.aim_ticks <= 0) return;

    uint8_t *base = get_dll_base();
    typedef uint8_t (*can_use_fn)(void);
    if (kb_is_clickgui_open(base) || !((can_use_fn)(base + RVA_CAN_USE_KEYS))()) return;

    uint8_t *lp = *(uint8_t **)(base + RVA_LOCAL_PLAYER);
    if (!lp) return;
    float *rot = *(float **)(lp + OFF_ACTOR_ROT);
    if (!rot) return;

    float dt = *(float *)(base + RVA_DELTA_TIME);
    if (dt < 0.001f) dt = 0.001f;
    if (dt > 0.05f)  dt = 0.05f;

    float alpha = dt * 16.0f;
    if (alpha > 0.65f) alpha = 0.65f;

    float dyaw = sb_wrap_deg(g_sb.aim_yaw - rot[1]);
    float dpitch = g_sb.aim_pitch - rot[0];

    float new_yaw = sb_wrap_deg(rot[1] + dyaw * alpha);
    float new_pitch = rot[0] + dpitch * alpha;
    if (new_pitch > 89.5f) new_pitch = 89.5f;
    if (new_pitch < -89.5f) new_pitch = -89.5f;

    rot[0] = new_pitch;
    rot[1] = new_yaw;

    uint8_t *reg = *(uint8_t **)(lp + 0x10u);
    uint32_t ent = *(uint32_t *)(lp + 0x18u);
    float *head_rot = (float *)entt_try_get(reg, ent, ENTT_ACTOR_HEAD_ROT, 8u);
    if (head_rot) {
        head_rot[0] = new_yaw;
    }
}

/* IModule::vt+0x88 (onMove): Apply bot movement flags inside Hook [6] MoveInput pipeline */
static void swordbot_on_move(void *self, uint8_t *mic) {
    if (!self || !mic) return;
    uint8_t *mod = (uint8_t *)self;
    if (!mod[OFF_SB_AUTO_MOVE] || !g_sb.drive_move) return;
    swordbot_apply_move_input(mic);
}

/* IModule::vt+0xD8 (onSendPacket): Silent packet rotation when Silent is ON */
static void swordbot_on_send_packet(void *self, void *pkt) {
    if (!self || !pkt) return;
    uint8_t *mod = (uint8_t *)self;
    if (!mod[OFF_SB_SILENT] || g_sb.aim_ticks <= 0) return;

    void **pvt = *(void ***)pkt;
    if (!pvt || !pvt[1]) return;
    typedef int32_t (*get_id_fn)(void *);
    int32_t id = ((get_id_fn)pvt[1])(pkt);

    uint8_t *p = (uint8_t *)pkt;
    if (id == 0x90) {
        *(float *)(p + 0x30u) = g_sb.aim_pitch;
        *(float *)(p + 0x34u) = g_sb.aim_yaw;
        *(float *)(p + 0x50u) = g_sb.aim_yaw;
    } else if (id == 0x13) {
        *(float *)(p + 0x44u) = g_sb.aim_pitch;
        *(float *)(p + 0x48u) = g_sb.aim_yaw;
        *(float *)(p + 0x4Cu) = g_sb.aim_yaw;
    }
}

/* IModule::vt+0x120 (slot 36): Silent third-person visual head rotation when Silent is ON */
static void swordbot_on_visual_head_rot(void *self, float *rot_out, float *head_yaw_out, uint8_t *active_out) {
    if (!self || !rot_out || !head_yaw_out || !active_out) return;
    uint8_t *mod = (uint8_t *)self;
    if (!mod[OFF_SB_SILENT] || g_sb.aim_ticks <= 0) return;
    *active_out = 1;
    rot_out[0] = g_sb.aim_pitch;
    rot_out[1] = g_sb.aim_yaw;
    *head_yaw_out = g_sb.aim_yaw;
}

/* IModule::vt+0x128 (slot 37): Silent third-person visual body rotation when Silent is ON */
static void swordbot_on_visual_body_rot(void *self, uint8_t *active_out) {
    if (!self || !active_out) return;
    uint8_t *mod = (uint8_t *)self;
    if (!mod[OFF_SB_SILENT] || g_sb.aim_ticks <= 0) return;
    *active_out = 1;
    uint8_t *base = get_dll_base();
    uint8_t *lp = *(uint8_t **)(base + RVA_LOCAL_PLAYER);
    if (!lp) return;
    uint8_t *reg = *(uint8_t **)(lp + 0x10u);
    uint32_t ent = *(uint32_t *)(lp + 0x18u);
    float *body_rot = (float *)entt_try_get(reg, ent, ENTT_MOB_BODY_ROT, 8u);
    if (body_rot) {
        body_rot[0] = g_sb.aim_yaw;
    }
}

static void swordbot_register_internal(uint8_t *base, void *modmgr) {
    if (!modmgr || g_swordbot_mod) return;

    typedef void *(*op_new_fn)(uint64_t);
    op_new_fn op_new = (op_new_fn)(base + RVA_OPERATOR_NEW);
    uint8_t *block = (uint8_t *)op_new(0xA0u);
    if (!block) return;
    for (uint64_t i = 0; i < 0xA0u; i++) block[i] = 0;

    void * volatile *rvt = g_swordbot_ref_vtbl;
    rvt[0] = (void *)automace_ref_noop;
    rvt[1] = (void *)automace_ref_noop;
    *(void **)(block + 0x00u) = g_swordbot_ref_vtbl;
    *(uint64_t *)(block + 0x08u) = 0x0000006400000064ULL;

    uint8_t *mod = block + 0x10u;

    /* Construct base IModule (keybind=0, category=0 COMBAT, tooltip="Sword PvP bot") */
    MsvcStdString tooltip;
    kb_make_std_string(&tooltip, "Sword PvP bot");
    typedef void (*imod_ctor_fn)(void *, int32_t, int32_t, MsvcStdString *);
    ((imod_ctor_fn)(base + RVA_IMODULE_CTOR))(mod, 0, 0, &tooltip);

    /* Build ASLR-safe 40-slot vtable from Hitbox::vtable base defaults */
    void **hb_vt = (void **)(base + RVA_HITBOX_VTABLE);
    void * volatile *svt = g_swordbot_vtbl;
    for (int i = 0; i < 40; i++) svt[i] = hb_vt[i];
    svt[0x08  / 8] = (void *)swordbot_get_raw_name;
    svt[0x40  / 8] = (void *)swordbot_on_tick;
    svt[0x58  / 8] = (void *)swordbot_on_enable;
    svt[0x60  / 8] = (void *)swordbot_on_disable;
    svt[0x80  / 8] = (void *)swordbot_on_level_render;
    svt[0x88  / 8] = (void *)swordbot_on_move;
    svt[0xD8  / 8] = (void *)swordbot_on_send_packet;
    svt[0x120 / 8] = (void *)swordbot_on_visual_head_rot;
    svt[0x128 / 8] = (void *)swordbot_on_visual_body_rot;
    *(void **)mod = g_swordbot_vtbl;

    g_swordbot_mod = mod;
    swordbot_reset_state();

    /* Register ClickGUI settings (all names & tooltips <= 15 chars for SSO safety) */
    automace_add_bool(base, mod, "AutoMove",     "Chase & strafe", mod + OFF_SB_AUTO_MOVE,  1);
    automace_add_bool(base, mod, "SmartFight",   "Hit timing", mod + OFF_SB_SMART,     1);
    automace_add_bool(base, mod, "EdgeSafe",     "Avoid drops",    mod + OFF_SB_EDGE,       1);
    automace_add_bool(base, mod, "AutoSword",    "Best sword",     mod + OFF_SB_AUTO_SWORD, 1);
    automace_add_bool(base, mod, "AutoEat",      "Smart gap/eat",  mod + OFF_SB_AUTO_EAT,   1);
    automace_add_bool(base, mod, "Strafe",       "Circle strafe",  mod + OFF_SB_STRAFE,     1);
    automace_add_bool(base, mod, "WTap",         "Sprint reset",   mod + OFF_SB_WTAP,       1);
    automace_add_bool(base, mod, "JumpCrits",    "Jump for crits", mod + OFF_SB_JUMP_CRITS, 0);
    automace_add_bool(base, mod, "Silent",       "Silent aim",     mod + OFF_SB_SILENT,     0);
    automace_add_bool(base, mod, "Invis",        "Hit invisible",  mod + OFF_SB_INVIS,      0);
    automace_add_bool(base, mod, "LowestHP",     "Lowest health",  mod + OFF_SB_LOWEST_HP,  0);
    automace_add_bool(base, mod, "Mobs",         "Target mobs",    mod + OFF_SB_MOBS,       0);
    automace_add_float(base, mod, "Range",       "Attack range",   (float *)(mod + OFF_SB_RANGE),        3.6f, 2.5f,  6.0f);
    automace_add_float(base, mod, "SearchRange", "Chase range",    (float *)(mod + OFF_SB_SEARCH_RANGE), 18.0f, 6.0f, 40.0f);
    automace_add_float(base, mod, "CPS",         "Clicks per sec", (float *)(mod + OFF_SB_CPS),          12.0f, 4.0f, 20.0f);
    automace_add_float(base, mod, "GapHP",       "Gap below HP",   (float *)(mod + OFF_SB_GAP_HP),       13.0f, 4.0f, 19.0f);

    /* Insert into ModuleManager's primary std::map @ +0x00 */
    uint32_t hash = SWORDBOT_HASH;
    uint8_t *head = *(uint8_t **)modmgr;
    uint8_t *cur = *(uint8_t **)(head + 0x08u);
    uint8_t *parent = head;
    uint8_t *lb = head;
    uint32_t insert_left = 0;

    if (cur[0x19u] == 0) {
        uint32_t last_key = 0;
        while (cur[0x19u] == 0) {
            parent = cur;
            last_key = *(uint32_t *)(cur + 0x20u);
            if (last_key < hash) {
                cur = *(uint8_t **)(cur + 0x10u);
            } else {
                lb = cur;
                cur = *(uint8_t **)(cur + 0x00u);
            }
        }
        insert_left = (last_key >= hash) ? 1u : 0u;
    }

    if (lb[0x19u] != 0 || hash < *(uint32_t *)(lb + 0x20u)) {
        uint8_t *node = (uint8_t *)op_new(0x38u);
        if (node) {
            *(uint8_t **)(node + 0x00u) = head;
            *(uint8_t **)(node + 0x08u) = head;
            *(uint8_t **)(node + 0x10u) = head;
            *(uint16_t *)(node + 0x18u) = 0;
            *(uint32_t *)(node + 0x20u) = hash;
            *(void **)(node + 0x28u) = mod;
            *(void **)(node + 0x30u) = block;

            struct {
                uint8_t *parent;
                uint32_t left;
                uint32_t pad;
            } loc;
            loc.parent = parent;
            loc.left = insert_left;
            loc.pad = 0;

            typedef void *(*rb_ins_fn)(void *, void *, void *);
            ((rb_ins_fn)(base + RVA_RBTREE_INSERT))(modmgr, &loc, node);
        }
    }

    /* Insert into ModuleManager's secondary map @ +0x20 */
    McSharedPtr sp;
    sp.ptr = mod;
    sp.ctrl = block;
    typedef void (*map2_ins_fn)(void *, uint32_t *, McSharedPtr *);
    ((map2_ins_fn)(base + RVA_MODMGR_MAP2_INSERT))((uint8_t *)modmgr + 0x20u, &hash, &sp);
}
