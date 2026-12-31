/*
 * Turning the camera. In this game the camera has a direction of its own, and the player is turned after it: whoever turns the
 * player only is turned back at once. The mouse goes into every camera there is, seen or not, so that they agree when you
 * change the view. This does the same as game + 0xF1DB8F0 (first person) and game + 0x7CE0ED0 (third person).
 * The client's own way, LocalPlayer::applyTurnDelta (+0x7A9F0), is gone from the game: that function leads here now, for
 * Aimbot, BowAimbot and AntiAFK.
 */
#define MC_CAMERA_LOOK       0xCEB578F1u /* MinecraftCamera::CameraDirectLookComponent */
#define CAMERA_LOOK_SIZE     0x14u       /* {turn, up, turn still to be added, least up, most up}, in radians; turn = 180 - yaw */
#define MC_CAMERA_ORBIT      0x2F0FC33Fu /* MinecraftCamera::CameraOrbitComponent */
#define CAMERA_ORBIT_SIZE    0x4Cu       /* +0xC least and most up, +0x14 least and most turn, +0x20 and +0x21 the other way round?, +0x34 turn, +0x38 up */
#define MC_CAMERA_ACTIVE     0x113040A1u /* MinecraftCamera::ActiveCameraComponent */
#define RADIANS              0.01745329252f

static uint8_t *camera_registry(void) {
    uint8_t *ci = PTR(dll_base(), RVA_CLIENT_INSTANCE);
    uint8_t *mc = readable(ci, 0x680) ? PTR(ci, OFF_CI_MINECRAFT) : 0;
    uint8_t *owner = readable(mc, 0x140) ? PTR(mc, OFF_MC_REGISTRY) : 0;
    return readable(owner, 0xA8) ? owner + 0x30 : 0;
}

static int cameras(uint8_t *storage, uint32_t **id) {
    uint32_t *end = storage ? (uint32_t *)PTR(storage, 0x28) : 0;
    *id = storage ? (uint32_t *)PTR(storage, 0x20) : 0;
    return end > *id && end - *id <= 64 && readable(*id, (uint64_t)(end - *id) * 4) ? (int)(end - *id) : 0;
}

static float half_turn(float a) {
    while (a > 3.14159265f) a -= 6.28318531f;
    while (a < -3.14159265f) a += 6.28318531f;
    return a;
}

/* Turns the view by {up, right}, in degrees. */
void turn_camera(uint8_t *lp, const float *by) {
    float up = by[0], right = by[1];
    if (!(up > -360.0f && up < 360.0f && right > -360.0f && right < 360.0f)) return;
    uint8_t *reg = camera_registry(), *looks = pool(reg, MC_CAMERA_LOOK), *orbits = pool(reg, MC_CAMERA_ORBIT);
    uint32_t *id;
    int done = 0, n = cameras(looks, &id);
    for (int i = 0; i < n; i++) {
        float *c = id[i] < 0xFFFC0000u ? (float *)element(looks, id[i], CAMERA_LOOK_SIZE) : 0;
        if (!c) continue;
        c[2] -= right * RADIANS;                              /* the camera adds this itself, once */
        c[1] = between(c[1] + up * RADIANS, c[3], c[4]);
        done++;
    }
    n = cameras(orbits, &id);
    for (int i = 0; i < n; i++) {
        uint8_t *c = id[i] < 0xFFFC0000u ? element(orbits, id[i], CAMERA_ORBIT_SIZE) : 0;
        if (!c) continue;
        F32(c, 0x34) = between(half_turn(F32(c, 0x34) + (U8(c, 0x21) ? -right : right) * RADIANS), F32(c, 0x14), F32(c, 0x18));
        F32(c, 0x38) = between(F32(c, 0x38) + (U8(c, 0x20) ? -up : up) * RADIANS, F32(c, 0xC), F32(c, 0x10));
        done++;
    }
    float *turn = done || !readable(lp, 0x2A0) ? 0 : (float *)PTR(lp, OFF_ROTATION);
    if (!readable(turn, 8)) return;
    turn[0] = between(turn[0] - up, -89.0f, 89.0f);           /* no cameras like these: the way it was before */
    turn[1] = wrapped(turn[1] + right);
}

/* Where you look right now, {pitch, yaw} in degrees. The player is behind by up to a tick, so this asks the camera. */
int camera_angles(uint8_t *lp, float *out) {
    float *turn = readable(lp, 0x2A0) ? (float *)PTR(lp, OFF_ROTATION) : 0, best = 45.0f;
    if (!readable(turn, 8)) return 0;
    float pitch = turn[0], yaw = turn[1];
    out[0] = pitch;
    out[1] = yaw;
    uint8_t *reg = camera_registry(), *looks = pool(reg, MC_CAMERA_LOOK), *active = pool(reg, MC_CAMERA_ACTIVE);
    uint32_t *id;
    int n = cameras(looks, &id);
    for (int i = 0; i < n; i++) {
        float *c = id[i] < 0xFFFC0000u ? (float *)element(looks, id[i], CAMERA_LOOK_SIZE) : 0;
        if (!c) continue;
        float p = -c[1] / RADIANS, y = wrapped(180.0f - (c[0] + c[2]) / RADIANS), off = size_of(p - pitch) + size_of(wrapped(y - yaw));
        if (place_in(active, id[i]) >= 0) off -= 45.0f;       /* the one on the screen, if it is like this at all */
        if (!(off < best)) continue;
        best = off;
        out[0] = p;
        out[1] = y;
    }
    return 1;
}
