/*
 * What a seed says about the world: which biome lies where, and where structures start. No game needed: it is only arithmetic,
 * checked against saved worlds and read from the game's own code where the rules are Bedrock's own.
 * No text lists with pointers in here (the client's added code may not hold absolute addresses).
 */
#ifndef SEEDMATH_H
#define SEEDMATH_H
#include <stdint.h>

typedef struct { uint64_t lo, hi; } Xoro;
typedef struct { uint8_t d[257], used; double a, b, c, amp, freq; } Perlin;
typedef struct { int n; double amp; Perlin p[18]; } Noise;                      /* two sets of octaves */
enum { N_TEMP, N_HUMID, N_CONT, N_EROSION, N_RIDGE, N_SHIFT, N_COUNT };
enum { P_T, P_H, P_C, P_E, P_D, P_W };
typedef struct { int16_t lo[6], hi[6]; int16_t biome; } Climate;
#define CLIMATES 9000
typedef struct { int32_t x, z; } Spot;                                          /* in chunks */
typedef struct { uint64_t seed; int ready, climates, holds; Noise n[N_COUNT]; Spot hold[3]; Climate c[CLIMATES]; } World;   /* hold: the strongholds under the first villages */

static const uint64_t md5_noise[N_COUNT][2] = {
    {0x5c7e6b29735f0d7full, 0xf7d86f1bbc734988ull},   /* minecraft:temperature */
    {0x81bb4d22e8dc168eull, 0xf1c8b4bea16303cdull},   /* minecraft:vegetation */
    {0x83886c9d0ae3a662ull, 0xafa638a61b42e8adull},   /* minecraft:continentalness */
    {0xd02491e6058f6fd8ull, 0x4792512c94c17a80ull},   /* minecraft:erosion */
    {0xefc8ef4d36102b34ull, 0x1beeeb324a0f24eaull},   /* minecraft:ridge */
    {0x080518cf6af25384ull, 0x3f3dfb40a54febd5ull},   /* minecraft:offset */
};
static const uint64_t md5_octave[13][2] = {
    {0xb198de63a8012672ull, 0x7b84cad43ef7b5a8ull},   /* octave_-12 */
    {0x0fd787bfbc403ec3ull, 0x74a4a31ca21b48b8ull},   /* octave_-11 */
    {0x36d326eed40efeb2ull, 0x5be9ce18223c636aull},   /* octave_-10 */
    {0x082fe255f8be6631ull, 0x4e96119e22dedc81ull},   /* octave_-9 */
    {0x0ef68ec68504005eull, 0x48b6bf93a2789640ull},   /* octave_-8 */
    {0xf11268128982754full, 0x257a1d670430b0aaull},   /* octave_-7 */
    {0xe51c98ce7d1de664ull, 0x5f9478a733040c45ull},   /* octave_-6 */
    {0x6d7b49e7e429850aull, 0x2e3063c622a24777ull},   /* octave_-5 */
    {0xbd90d5377ba1b762ull, 0xc07317d419a7548dull},   /* octave_-4 */
    {0x53d39c6752dac858ull, 0xbcd1c5a80ab65b3eull},   /* octave_-3 */
    {0xb4a24d7a84e7677bull, 0x023ff9668e89b5c4ull},   /* octave_-2 */
    {0xdffa22b534c5f608ull, 0xb9b67517d3665ca9ull},   /* octave_-1 */
    {0xd50708086cef4d7cull, 0x6e1651ecc7f43309ull},   /* octave_0 */
};

/* ---- random numbers and noise --------------------------------------------------------------------------------------- */

static inline uint64_t sm_rotl(uint64_t v, int k) { return v << k | v >> (64 - k); }
static uint64_t sm_mix(uint64_t v) { v = (v ^ v >> 30) * 0xbf58476d1ce4e5b9ull; v = (v ^ v >> 27) * 0x94d049bb133111ebull; return v ^ v >> 31; }
static uint64_t xo_next(Xoro *x) {
    uint64_t l = x->lo, h = x->hi, r = sm_rotl(l + h, 17) + l;
    h ^= l;
    x->lo = sm_rotl(l, 49) ^ h ^ h << 21;
    x->hi = sm_rotl(h, 28);
    return r;
}
static int xo_int(Xoro *x, uint32_t n) {
    uint64_t r = (xo_next(x) & 0xFFFFFFFFu) * n;
    if ((uint32_t)r < n) while ((uint32_t)r < (~n + 1u) % n) r = (xo_next(x) & 0xFFFFFFFFu) * n;
    return (int)(r >> 32);
}
static double xo_double(Xoro *x) { return (double)(xo_next(x) >> 11) * 1.1102230246251565e-16; }

static int64_t sm_floor(double v) { int64_t i = (int64_t)v; return v < (double)i ? i - 1 : i; }
static double sm_grad(int h, double x, double y, double z) {
    double u, v;
    h &= 15;
    u = h < 8 ? x : y;
    v = h < 4 ? y : h == 12 || h == 14 ? x : z;
    return (h & 1 ? -u : u) + (h & 2 ? -v : v);
}
static double sm_fade(double t) { return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); }
static double sm_lerp(double k, double a, double b) { return a + k * (b - a); }
static double perlin(const Perlin *p, double x, double y, double z) {
    x += p->a; y += p->b; z += p->c;
    int64_t i = sm_floor(x), j = sm_floor(y), k = sm_floor(z);
    x -= (double)i; y -= (double)j; z -= (double)k;
    const uint8_t *d = p->d;
    int X = (int)(i & 255), Y = (int)(j & 255), Z = (int)(k & 255);
    double u = sm_fade(x), v = sm_fade(y), w = sm_fade(z);
    int A = (d[X] + Y) & 255, B = (d[X + 1] + Y) & 255;
    int AA = (d[A] + Z) & 255, BA = (d[B] + Z) & 255, AB = (d[A + 1] + Z) & 255, BB = (d[B + 1] + Z) & 255;
    double l1 = sm_lerp(u, sm_grad(d[AA], x, y, z), sm_grad(d[BA], x - 1, y, z)), l3 = sm_lerp(u, sm_grad(d[AB], x, y - 1, z), sm_grad(d[BB], x - 1, y - 1, z));
    double l5 = sm_lerp(u, sm_grad(d[AA + 1], x, y, z - 1), sm_grad(d[BA + 1], x - 1, y, z - 1)), l7 = sm_lerp(u, sm_grad(d[AB + 1], x, y - 1, z - 1), sm_grad(d[BB + 1], x - 1, y - 1, z - 1));
    return sm_lerp(w, sm_lerp(v, l1, l3), sm_lerp(v, l5, l7));
}
static void noise_make(Noise *n, Xoro x, const double *amps, int first, int count) {
    static const double lead[10] = {0, 1.0, 2.0 / 3.0, 4.0 / 7.0, 8.0 / 15.0, 16.0 / 31.0, 32.0 / 63.0, 64.0 / 127.0, 128.0 / 255.0, 256.0 / 511.0};
    int from = count, to = -1;
    n->n = 0;
    for (int i = 0; i < count; i++) if (amps[i] != 0.0) { if (i < from) from = i; if (i > to) to = i; }
    for (int set = 0; set < 2; set++) {
        uint64_t lo = xo_next(&x), hi = xo_next(&x);
        double freq = 1.0, amp = lead[count];
        for (int i = first; i < 0; i++) freq *= 0.5;
        for (int i = 0; i < count; i++, freq *= 2.0, amp *= 0.5) {
            if (amps[i] == 0.0) continue;
            Perlin *p = &n->p[n->n++];
            Xoro r = {lo ^ md5_octave[12 + first + i][0], hi ^ md5_octave[12 + first + i][1]};
            p->a = xo_double(&r) * 256.0; p->b = xo_double(&r) * 256.0; p->c = xo_double(&r) * 256.0;
            for (int k = 0; k < 256; k++) p->d[k] = (uint8_t)k;
            for (int k = 0; k < 256; k++) { int j = xo_int(&r, (uint32_t)(256 - k)) + k; uint8_t t = p->d[k]; p->d[k] = p->d[j]; p->d[j] = t; }
            p->d[256] = p->d[0];
            p->amp = amps[i] * amp; p->freq = freq * (set ? 337.0 / 331.0 : 1.0);
        }
    }
    n->amp = 5.0 / 3.0 * (double)(to - from + 1) / (double)(to - from + 2);
}
static double noise_at(const Noise *n, double x, double y, double z) {
    double sum = 0.0;
    for (int i = 0; i < n->n; i++) { const Perlin *p = &n->p[i]; sum += p->amp * perlin(p, x * p->freq, y * p->freq, z * p->freq); }
    return sum * n->amp;
}

typedef struct { uint64_t s; } Lcg;
static void lcg_set(Lcg *r, uint64_t seed) { r->s = (seed ^ 0x5DEECE66Dull) & 0xFFFFFFFFFFFFull; }
static int32_t lcg_bits(Lcg *r, int n) { r->s = (r->s * 0x5DEECE66Dull + 0xB) & 0xFFFFFFFFFFFFull; return (int32_t)((int64_t)(r->s << 16) >> (64 - n)); }
static int lcg_int(Lcg *r, int n) {
    if ((n & -n) == n) return (int)((int64_t)n * (lcg_bits(r, 32) >> 1 & 0x7FFFFFFF) >> 31);
    for (;;) { int32_t b = lcg_bits(r, 32) >> 1 & 0x7FFFFFFF, v = b % n; if ((int64_t)b - v + n - 1 <= INT32_MAX) return v; }
}

/* ---- which climate is which biome: the game's own table, built the way it builds it ---------------------------------- */

enum { B_ocean, B_plains, B_desert, B_windswept_hills, B_forest, B_taiga, B_swamp, B_river, B_frozen_river = 11, B_snowy_plains = 12, B_mushroom = 14, B_beach = 16,
       B_jungle = 21, B_sparse_jungle = 23, B_deep_ocean = 24, B_stony_shore = 25, B_snowy_beach = 26, B_birch_forest = 27, B_dark_forest = 29, B_snowy_taiga = 30,
       B_old_pine = 32, B_windswept_forest = 34, B_savanna = 35, B_savanna_plateau = 36, B_badlands = 37, B_wooded_badlands = 38, B_warm_ocean = 40, B_lukewarm = 42,
       B_deep_lukewarm = 43, B_cold_ocean = 44, B_deep_cold = 45, B_frozen_ocean = 46, B_deep_frozen = 47, B_bamboo = 48, B_sunflower = 129, B_gravelly = 131, B_flower_forest = 132,
       B_ice_spikes = 140, B_old_birch = 155, B_old_spruce = 160, B_windswept_savanna = 163, B_eroded = 165, B_jagged = 182, B_frozen_peaks = 183, B_snowy_slopes = 184,
       B_grove = 185, B_meadow = 186, B_lush = 187, B_dripstone = 188, B_stony_peaks = 189, B_deep_dark = 190, B_mangrove = 191, B_cherry = 192, B_pale = 193, B_none = -1 };

typedef struct { int16_t lo, hi; } Span;
static const Span g_temp[5] = {{-10000, -4500}, {-4500, -1500}, {-1500, 2000}, {2000, 5500}, {5500, 10000}};
static const Span g_humid[5] = {{-10000, -3500}, {-3500, -1000}, {-1000, 1000}, {1000, 3000}, {3000, 10000}};
static const Span g_erode[7] = {{-10000, -7799}, {-7799, -3750}, {-3750, -2225}, {-2225, 500}, {500, 4500}, {4500, 5500}, {5500, 10000}};
#define FULL ((Span){-10000, 10000})
enum { COAST, NEAR, MID, FAR };
static const Span g_cont[4] = {{-1900, -1100}, {-1100, 300}, {300, 3000}, {3000, 10000}};
static Span sp(Span a, Span b) { Span r = {a.lo < b.lo ? a.lo : b.lo, a.hi > b.hi ? a.hi : b.hi}; return r; }

static const int16_t g_middle[5][5] = {{B_snowy_plains, B_snowy_plains, B_snowy_plains, B_snowy_taiga, B_taiga}, {B_plains, B_plains, B_forest, B_taiga, B_old_spruce},
    {B_flower_forest, B_plains, B_forest, B_birch_forest, B_dark_forest}, {B_savanna, B_savanna, B_forest, B_jungle, B_jungle}, {B_desert, B_desert, B_desert, B_desert, B_desert}};
static const int16_t g_middle2[5][5] = {{B_ice_spikes, -1, B_snowy_taiga, -1, -1}, {-1, -1, -1, -1, B_old_pine}, {B_sunflower, -1, -1, B_old_birch, -1}, {-1, -1, B_plains, B_sparse_jungle, B_bamboo}, {-1, -1, -1, -1, -1}};
static const int16_t g_plateau[5][5] = {{B_snowy_plains, B_snowy_plains, B_snowy_plains, B_snowy_taiga, B_snowy_taiga}, {B_meadow, B_meadow, B_forest, B_taiga, B_old_spruce},
    {B_meadow, B_meadow, B_meadow, B_meadow, B_pale}, {B_savanna_plateau, B_savanna_plateau, B_forest, B_forest, B_jungle}, {B_badlands, B_badlands, B_badlands, B_wooded_badlands, B_wooded_badlands}};
static const int16_t g_plateau2[5][5] = {{B_ice_spikes, -1, -1, -1, -1}, {B_cherry, -1, B_meadow, B_meadow, B_old_pine}, {B_cherry, B_cherry, B_forest, B_birch_forest, -1}, {-1, -1, -1, -1, -1}, {B_eroded, B_eroded, -1, -1, -1}};
static const int16_t g_shattered[5][5] = {{B_gravelly, B_gravelly, B_windswept_hills, B_windswept_forest, B_windswept_forest}, {B_gravelly, B_gravelly, B_windswept_hills, B_windswept_forest, B_windswept_forest},
    {B_windswept_hills, B_windswept_hills, B_windswept_hills, B_windswept_forest, B_windswept_forest}, {-1, -1, -1, -1, -1}, {-1, -1, -1, -1, -1}};

static void put_climate(World *w, Span t, Span h, Span c, Span e, Span d, Span r, int biome) {
    if (w->climates >= CLIMATES) return;
    Climate *k = &w->c[w->climates++];
    Span all[6] = {t, h, c, e, d, r};
    for (int i = 0; i < 6; i++) { k->lo[i] = all[i].lo; k->hi[i] = all[i].hi; }
    k->biome = (int16_t)biome;
}
static void surface(World *w, Span t, Span h, Span c, Span e, Span r, int biome) {
    put_climate(w, t, h, c, e, (Span){0, 0}, r, biome);
    put_climate(w, t, h, c, e, (Span){10000, 10000}, r, biome);
}
static int middle(int t, int h, Span r) { int v = g_middle2[t][h]; return r.hi < 0 || v < 0 ? g_middle[t][h] : v; }
static int badlands(int h, Span r) { return h < 2 ? (r.hi < 0 ? B_badlands : B_eroded) : h < 3 ? B_badlands : B_wooded_badlands; }
static int middle_or_bad(int t, int h, Span r) { return t == 4 ? badlands(h, r) : middle(t, h, r); }
static int plateau(int t, int h, Span r) { int v = g_plateau2[t][h]; return r.hi >= 0 && v >= 0 ? v : g_plateau[t][h]; }
static int slope(int t, int h, Span r) { return t >= 3 ? plateau(t, h, r) : h <= 1 ? B_snowy_slopes : B_grove; }
static int middle_bad_slope(int t, int h, Span r) { return t == 0 ? slope(t, h, r) : middle_or_bad(t, h, r); }
static int savanna_or(int t, int h, Span r, int b) { return t > 1 && h < 4 && r.hi >= 0 ? B_windswept_savanna : b; }
static int beach(int t) { return t == 0 ? B_snowy_beach : t == 4 ? B_desert : B_beach; }
static int shattered(int t, int h, Span r) { int v = g_shattered[t][h]; return v < 0 ? middle(t, h, r) : v; }
static int shattered_coast(int t, int h, Span r) { return savanna_or(t, h, r, r.hi >= 0 ? middle(t, h, r) : beach(t)); }
static int peak(int t, int h, Span r) { return t <= 2 ? (r.hi < 0 ? B_jagged : B_frozen_peaks) : t == 3 ? B_stony_peaks : badlands(h, r); }

#define T g_temp[t]
#define H g_humid[h]
#define E(i) g_erode[i]
#define EE(i, j) sp(g_erode[i], g_erode[j])
#define C(i) g_cont[i]
#define CC(i, j) sp(g_cont[i], g_cont[j])
#define EACH for (int t = 0; t < 5; t++) for (int h = 0; h < 5; h++)
static void add_peaks(World *w, Span r) {
    EACH {
        surface(w, T, H, CC(COAST, FAR), E(0), r, peak(t, h, r));
        surface(w, T, H, CC(COAST, NEAR), E(1), r, middle_bad_slope(t, h, r));
        surface(w, T, H, CC(MID, FAR), E(1), r, peak(t, h, r));
        surface(w, T, H, CC(COAST, NEAR), EE(2, 3), r, middle(t, h, r));
        surface(w, T, H, CC(MID, FAR), E(2), r, plateau(t, h, r));
        surface(w, T, H, C(MID), E(3), r, middle_or_bad(t, h, r));
        surface(w, T, H, C(FAR), E(3), r, plateau(t, h, r));
        surface(w, T, H, CC(COAST, FAR), E(4), r, middle(t, h, r));
        surface(w, T, H, CC(COAST, NEAR), E(5), r, savanna_or(t, h, r, shattered(t, h, r)));
        surface(w, T, H, CC(MID, FAR), E(5), r, shattered(t, h, r));
        surface(w, T, H, CC(COAST, FAR), E(6), r, middle(t, h, r));
    }
}
static void add_high(World *w, Span r) {
    EACH {
        surface(w, T, H, C(COAST), EE(0, 1), r, middle(t, h, r));
        surface(w, T, H, C(NEAR), E(0), r, slope(t, h, r));
        surface(w, T, H, CC(MID, FAR), E(0), r, peak(t, h, r));
        surface(w, T, H, C(NEAR), E(1), r, middle_bad_slope(t, h, r));
        surface(w, T, H, CC(MID, FAR), E(1), r, slope(t, h, r));
        surface(w, T, H, CC(COAST, NEAR), EE(2, 3), r, middle(t, h, r));
        surface(w, T, H, CC(MID, FAR), E(2), r, plateau(t, h, r));
        surface(w, T, H, C(MID), E(3), r, middle_or_bad(t, h, r));
        surface(w, T, H, C(FAR), E(3), r, plateau(t, h, r));
        surface(w, T, H, CC(COAST, FAR), E(4), r, middle(t, h, r));
        surface(w, T, H, CC(COAST, NEAR), E(5), r, savanna_or(t, h, r, middle(t, h, r)));
        surface(w, T, H, CC(MID, FAR), E(5), r, shattered(t, h, r));
        surface(w, T, H, CC(COAST, FAR), E(6), r, middle(t, h, r));
    }
}
static void add_swamps(World *w, Span c, Span r) {
    surface(w, sp(g_temp[1], g_temp[2]), FULL, c, E(6), r, B_swamp);
    surface(w, sp(g_temp[3], g_temp[4]), FULL, c, E(6), r, B_mangrove);
}
static void add_mid(World *w, Span r) {
    surface(w, FULL, FULL, C(COAST), EE(0, 2), r, B_stony_shore);
    add_swamps(w, CC(NEAR, FAR), r);
    EACH {
        int mid = middle(t, h, r), bad = middle_or_bad(t, h, r), cold = middle_bad_slope(t, h, r), shat = shattered(t, h, r), plat = plateau(t, h, r), slo = slope(t, h, r);
        surface(w, T, H, CC(NEAR, FAR), E(0), r, slo);
        surface(w, T, H, CC(NEAR, MID), E(1), r, cold);
        surface(w, T, H, C(FAR), E(1), r, t == 0 ? slo : plat);
        surface(w, T, H, C(NEAR), E(2), r, mid);
        surface(w, T, H, C(MID), E(2), r, bad);
        surface(w, T, H, C(FAR), E(2), r, plat);
        surface(w, T, H, CC(COAST, NEAR), E(3), r, mid);
        surface(w, T, H, CC(MID, FAR), E(3), r, bad);
        if (r.hi < 0) { surface(w, T, H, C(COAST), E(4), r, beach(t)); surface(w, T, H, CC(NEAR, FAR), E(4), r, mid); }
        else surface(w, T, H, CC(COAST, FAR), E(4), r, mid);
        surface(w, T, H, C(COAST), E(5), r, shattered_coast(t, h, r));
        surface(w, T, H, C(NEAR), E(5), r, savanna_or(t, h, r, mid));
        surface(w, T, H, CC(MID, FAR), E(5), r, shat);
        surface(w, T, H, C(COAST), E(6), r, r.hi < 0 ? beach(t) : mid);
        if (t == 0) surface(w, T, H, CC(NEAR, FAR), E(6), r, mid);
    }
}
static void add_low(World *w, Span r) {
    surface(w, FULL, FULL, C(COAST), EE(0, 2), r, B_stony_shore);
    add_swamps(w, CC(NEAR, FAR), r);
    EACH {
        int mid = middle(t, h, r), bad = middle_or_bad(t, h, r);
        surface(w, T, H, C(NEAR), EE(0, 1), r, bad);
        surface(w, T, H, CC(MID, FAR), EE(0, 1), r, middle_bad_slope(t, h, r));
        surface(w, T, H, C(NEAR), EE(2, 3), r, mid);
        surface(w, T, H, CC(MID, FAR), EE(2, 3), r, bad);
        surface(w, T, H, C(COAST), EE(3, 4), r, beach(t));
        surface(w, T, H, CC(NEAR, FAR), E(4), r, mid);
        surface(w, T, H, C(COAST), E(5), r, shattered_coast(t, h, r));
        surface(w, T, H, C(NEAR), E(5), r, savanna_or(t, h, r, mid));
        surface(w, T, H, CC(MID, FAR), E(5), r, mid);
        surface(w, T, H, C(COAST), E(6), r, beach(t));
        if (t == 0) surface(w, T, H, CC(NEAR, FAR), E(6), r, mid);
    }
}
static void add_valleys(World *w, Span r) {
    Span cold = g_temp[0], warm = sp(g_temp[1], g_temp[4]), inland = {-1100, 5500};
    surface(w, cold, FULL, C(COAST), EE(0, 1), r, r.hi < 0 ? B_stony_shore : B_frozen_river);
    surface(w, warm, FULL, C(COAST), EE(0, 1), r, r.hi < 0 ? B_stony_shore : B_river);
    surface(w, cold, FULL, C(NEAR), EE(0, 1), r, B_frozen_river);
    surface(w, warm, FULL, C(NEAR), EE(0, 1), r, B_river);
    surface(w, cold, FULL, CC(COAST, FAR), EE(2, 5), r, B_frozen_river);
    surface(w, warm, FULL, CC(COAST, FAR), EE(2, 5), r, B_river);
    surface(w, cold, FULL, C(COAST), E(6), r, B_frozen_river);
    surface(w, warm, FULL, C(COAST), E(6), r, B_river);
    add_swamps(w, sp(inland, C(FAR)), r);
    surface(w, cold, FULL, sp(inland, C(FAR)), E(6), r, B_frozen_river);
    EACH surface(w, T, H, CC(MID, FAR), EE(0, 1), r, middle_or_bad(t, h, r));
}
#undef T
#undef H
#undef C
static void climates_make(World *w) {
    static const int16_t sea[2][5] = {{B_deep_frozen, B_deep_cold, B_deep_ocean, B_deep_lukewarm, B_warm_ocean}, {B_frozen_ocean, B_cold_ocean, B_ocean, B_lukewarm, B_warm_ocean}};
    static const int16_t cut[14] = {-10000, -9333, -7666, -5666, -4000, -2666, -500, 500, 2666, 4000, 5666, 7666, 9333, 10000};
    static const uint8_t kind[13] = {0, 1, 2, 1, 0, 3, 4, 3, 0, 1, 2, 1, 0};
    w->climates = 0;
    surface(w, FULL, FULL, (Span){-12000, -10500}, FULL, FULL, B_mushroom);
    for (int t = 0; t < 5; t++) {
        surface(w, g_temp[t], FULL, (Span){-10500, -4550}, FULL, FULL, sea[0][t]);
        surface(w, g_temp[t], FULL, (Span){-4550, -1900}, FULL, FULL, sea[1][t]);
    }
    for (int i = 0; i < 13; i++) {
        Span r = {cut[i], cut[i + 1]};
        if (kind[i] == 0) add_mid(w, r); else if (kind[i] == 1) add_high(w, r); else if (kind[i] == 2) add_peaks(w, r); else if (kind[i] == 3) add_low(w, r); else add_valleys(w, r);
    }
    put_climate(w, FULL, FULL, (Span){8000, 10000}, FULL, (Span){2000, 9000}, FULL, B_dripstone);
    put_climate(w, FULL, (Span){7000, 10000}, FULL, FULL, (Span){2000, 9000}, FULL, B_lush);
    put_climate(w, FULL, FULL, FULL, EE(0, 1), (Span){11000, 11000}, FULL, B_deep_dark);
}

static void world_make(World *w, uint64_t seed) {
    static const double amps[N_COUNT][9] = {{1.5, 0, 1, 0, 0, 0}, {1, 1, 0, 0, 0, 0}, {1, 1, 2, 2, 2, 1, 1, 1, 1}, {1, 1, 0, 1, 1}, {1, 2, 1, 0, 0, 0}, {1, 1, 1, 0}};
    static const int8_t first[N_COUNT] = {-10, -8, -9, -9, -7, -3}, count[N_COUNT] = {6, 6, 9, 5, 6, 4};
    Xoro x;
    x.lo = seed ^ 0x6a09e667f3bcc909ull;
    x.hi = x.lo + 0x9e3779b97f4a7c15ull;
    x.lo = sm_mix(x.lo); x.hi = sm_mix(x.hi);
    uint64_t lo = xo_next(&x), hi = xo_next(&x);
    for (int i = 0; i < N_COUNT; i++) {
        Xoro r = {lo ^ md5_noise[i][0], hi ^ md5_noise[i][1]};
        noise_make(&w->n[i], r, amps[i], first[i], count[i]);
    }
    w->holds = 0;
    if (!w->climates) climates_make(w);
    w->seed = seed;
    w->ready = 1;
}

/* ---- how high the ground is (without details): how deep below it a place lies ----------------------------------------- */

typedef struct { int n; float at[10], v[10], s[10]; } Curve;
static float curve(const Curve *c, float x) {
    int i = 0;
    while (i < c->n && c->at[i] < x) i++;
    if (i == 0) return c->v[0] + c->s[0] * (x - c->at[0]);
    if (i == c->n) return c->v[i - 1] + c->s[i - 1] * (x - c->at[i - 1]);
    float g = c->at[i - 1], h = c->at[i], k = (x - g) / (h - g), n = c->v[i - 1], o = c->v[i], p = c->s[i - 1] * (h - g) - (o - n), q = -c->s[i] * (h - g) + (o - n);
    return n + k * (o - n) + k * (1.0f - k) * (p + k * (q - p));
}
static void knot(Curve *c, float at, float v, float s) { c->at[c->n] = at; c->v[c->n] = v; c->s[c->n++] = s; }
static float hill(float ridge, float f) {
    float a = 1.0f - (1.0f - f) * 0.5f, b = 0.5f * (1.0f - f), off = (ridge + 1.17f) * 0.46082947f * a - b;
    if (ridge < -0.7f) return off > -0.2222f ? off : -0.2222f;
    return off > 0.0f ? off : 0.0f;
}
static float mountain(float r, float f, int bl) {
    Curve c; c.n = 0;
    float i = hill(-1.0f, f), k = hill(1.0f, f), l = 0.5f * (1.0f - f) / (0.46082947f * (1.0f - (1.0f - f) * 0.5f)) - 1.17f;
    if (-0.65f < l && l < 1.0f) {
        float u = hill(-0.65f, f), p = hill(-0.75f, f), v = hill(l, f), s = (k - v) / (1.0f - l);
        knot(&c, -1.0f, i, (p - i) * 4.0f); knot(&c, -0.75f, p, 0); knot(&c, -0.65f, u, 0); knot(&c, l - 0.01f, v, 0); knot(&c, l, v, s); knot(&c, 1.0f, k, s);
    } else {
        float u = (k - i) * 0.5f;
        if (bl) { knot(&c, -1.0f, i > 0.2f ? i : 0.2f, 0); knot(&c, 0.0f, (i + k) * 0.5f, u); } else knot(&c, -1.0f, i, u);
        knot(&c, 1.0f, k, u);
    }
    return curve(&c, r);
}
static float flat_(float r, float f, float g, float h, float i, float j, float k) {
    Curve c; c.n = 0;
    float l = 0.5f * (g - f), m = 5.0f * (h - g);
    if (l < k) l = k;
    knot(&c, -1.0f, f, l); knot(&c, -0.4f, g, l < m ? l : m); knot(&c, 0.0f, h, m); knot(&c, 0.4f, i, 2.0f * (i - h)); knot(&c, 1.0f, j, 0.7f * (j - i));
    return curve(&c, r);
}
static float land(float e, float r, float f, float g, float h, float i, float j, float k, int bl) {
    Curve c; c.n = 0;
    float ih = 0.5f * i, six = flat_(r, f, j, j, g, h, 0.5f);
    knot(&c, -0.85f, mountain(r, 0.6f + i * 0.9f, bl), 0); knot(&c, -0.7f, mountain(r, 0.6f + i * 0.4f, bl), 0); knot(&c, -0.4f, mountain(r, i, bl), 0);
    knot(&c, -0.35f, flat_(r, f - 0.15f, ih, ih, ih, i * 0.6f, 0.5f), 0); knot(&c, -0.1f, flat_(r, f, j * i, g * i, ih, i * 0.6f, 0.5f), 0); knot(&c, 0.2f, six, 0);
    if (bl) {
        Curve d; d.n = 0;
        knot(&d, -1.0f, f, 0); knot(&d, -0.4f, six, 0); knot(&d, 0.0f, h + 0.07f, 0);
        float eight = curve(&d, r);
        knot(&c, 0.4f, six, 0); knot(&c, 0.45f, eight, 0); knot(&c, 0.55f, eight, 0); knot(&c, 0.58f, six, 0);
    }
    float nine = flat_(r, -0.02f, k, k, g, h, 0.0f);
    if (c.n < 10) knot(&c, 0.7f, nine, 0);
    else if (e >= 0.7f) return nine;
    else if (e > 0.58f) { float t = (e - 0.58f) / 0.12f; return six + t * (nine - six) + t * (1.0f - t) * (six - nine + t * 2.0f * (nine - six)); }
    return curve(&c, e);
}
/* 0 = at sea level minus a little; the ground lies near y = 128 * (0.48 + this) */
static float ground_offset(float c, float e, float w) {
    Curve k; k.n = 0;
    float a = w < 0 ? -w : w, r = a - 0.6666667f;
    r = -3.0f * ((r < 0 ? -r : r) - 0.33333334f);
    knot(&k, -1.10f, 0.044f, 0); knot(&k, -1.02f, -0.2222f, 0); knot(&k, -0.51f, -0.2222f, 0); knot(&k, -0.44f, -0.12f, 0); knot(&k, -0.18f, -0.12f, 0);
    float one = c > -0.18f ? land(e, r, -0.15f, 0.00f, 0.0f, 0.1f, 0.00f, -0.03f, 0) : 0.0f;
    knot(&k, -0.16f, one, 0); knot(&k, -0.15f, one, 0);
    knot(&k, -0.10f, c > -0.15f ? land(e, r, -0.10f, 0.03f, 0.1f, 0.1f, 0.01f, -0.03f, 0) : 0.0f, 0);
    knot(&k, 0.25f, c > -0.10f ? land(e, r, -0.10f, 0.03f, 0.1f, 0.7f, 0.01f, -0.03f, 1) : 0.0f, 0);
    knot(&k, 1.00f, c > 0.25f ? land(e, r, -0.05f, 0.03f, 0.1f, 1.0f, 0.01f, 0.01f, 1) : 0.0f, 0);
    return curve(&k, c) + 0.015f;
}

/* ---- the biome at a place -------------------------------------------------------------------------------------------- */

#define AT_SURFACE 10000
/* x and z in quarters of a chunk (4 blocks); y in blocks, or AT_SURFACE. `high`: about how high the ground is there. */
static int biome_at(const World *w, int x, int y, int z, int *high) {
    double px = (double)x + noise_at(&w->n[N_SHIFT], x, 0, z) * 4.0, pz = (double)z + noise_at(&w->n[N_SHIFT], z, x, 0) * 4.0;
    double v[6];
    v[P_T] = noise_at(&w->n[N_TEMP], px, 0, pz); v[P_H] = noise_at(&w->n[N_HUMID], px, 0, pz); v[P_C] = noise_at(&w->n[N_CONT], px, 0, pz);
    v[P_E] = noise_at(&w->n[N_EROSION], px, 0, pz); v[P_W] = noise_at(&w->n[N_RIDGE], px, 0, pz); v[P_D] = 0.0;
    if (y != AT_SURFACE || high) {
        float off = ground_offset((float)v[P_C], (float)v[P_E], (float)v[P_W]);
        if (high) *high = (int)sm_floor(128.0 * (1.0 - 83.0 / 160.0 + (double)off));
        if (y != AT_SURFACE) v[P_D] = 1.0 - (double)y / 128.0 - 83.0 / 160.0 + (double)off;
    }
    int32_t p[6];
    for (int i = 0; i < 6; i++) p[i] = (int32_t)(float)(10000.0f * (float)v[i]);
    int64_t least = INT64_MAX;
    int best = B_none;
    for (int i = 0; i < w->climates; i++) {
        const Climate *c = &w->c[i];
        int64_t sum = 0;
        for (int k = 0; k < 6; k++) {
            int32_t d = p[k] > c->hi[k] ? p[k] - c->hi[k] : p[k] < c->lo[k] ? c->lo[k] - p[k] : 0;
            sum += (int64_t)d * d;
            if (sum >= least) break;
        }
        if (sum < least) { least = sum; best = c->biome; if (!sum) break; }
    }
    return best;
}

/* ---- Java's older random numbers: trial chambers, trail ruins and camps use them --------------------------------------- */

/* ---- structures ------------------------------------------------------------------------------------------------------ */

typedef struct { uint32_t m[410]; int i; } Mt;                                 /* only the first few numbers are ever asked for */
static void mt_set(Mt *r, uint32_t seed) { r->m[0] = seed; for (uint32_t k = 1; k < 410; k++) r->m[k] = 0x6c078965u * (r->m[k - 1] ^ r->m[k - 1] >> 30) + k; r->i = 0; }
static uint32_t mt_next(Mt *r) {
    int i = r->i++;
    uint32_t y = (r->m[i] & 0x80000000u) | (r->m[i + 1] & 0x7fffffffu);
    y = r->m[i + 397] ^ y >> 1 ^ (y & 1 ? 0x9908b0dfu : 0);
    y ^= y >> 11; y ^= y << 7 & 0x9d2c5680u; y ^= y << 15 & 0xefc60000u;
    return y ^ y >> 18;
}
static int mt_int(Mt *r, int n) { return (int)(mt_next(r) % (uint32_t)n); }
static float mt_float(Mt *r) { return (float)((double)mt_next(r) * 2.3283064365386963e-10); }

enum { S_VILLAGE, S_OUTPOST, S_PYRAMID, S_JUNGLE, S_HUT, S_IGLOO, S_MONUMENT, S_MANSION, S_SHIPWRECK, S_RUIN, S_TREASURE, S_PORTAL, S_MINESHAFT, S_STRONGHOLD,
       S_CITY, S_TRIAL, S_TRAIL, S_CAMP, S_FORTRESS, S_BASTION, S_HELLPORTAL, S_ENDCITY, S_KINDS };
typedef struct { uint8_t spacing, apart, how, dim; uint32_t salt; } Rule;       /* how: 0 = even, 1 = towards the middle, 2 = even with the other random numbers, 3 = its own way */
static const Rule g_rule[S_KINDS] = {
    {34, 8, 1, 0, 10387312}, {80, 24, 1, 0, 165745296}, {32, 8, 0, 0, 14357617}, {32, 8, 0, 0, 14357617}, {32, 8, 0, 0, 14357617}, {32, 8, 0, 0, 14357617},
    {32, 5, 1, 0, 10387313}, {80, 20, 1, 0, 10387319}, {24, 4, 0, 0, 165745295}, {20, 8, 0, 0, 14357621}, {4, 2, 1, 0, 16842397}, {40, 15, 0, 0, 40552231},
    {1, 0, 3, 0, 0}, {200, 0, 3, 0, 97858791}, {24, 8, 1, 0, 20083232}, {34, 12, 2, 0, 94251327}, {34, 8, 2, 0, 83469867}, {37, 8, 2, 0, 91231127},
    {30, 4, 0, 1, 30084232}, {30, 4, 0, 1, 30084232}, {25, 10, 0, 1, 40552231}, {20, 11, 1, 2, 10387313}};

static int in_list(const uint8_t *l, int n, int b) { while (n--) if (l[n] == b) return 1; return 0; }
/* Nothing but these biomes, up to r blocks away. */
static int only(const World *w, int x, int y, int z, int r, const uint8_t *l, int n) {
    for (int a = (x - r) >> 2; a <= (x + r) >> 2; a++) for (int b = (z - r) >> 2; b <= (z + r) >> 2; b++) if (!in_list(l, n, biome_at(w, a, y, b, 0))) return 0;
    return 1;
}
static int only_edges(const World *w, int x, int z, int r, const uint8_t *l, int n) {          /* the corners first: most places fail there already */
    for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) if (!in_list(l, n, biome_at(w, (x + a * r) >> 2, AT_SURFACE, (z + b * r) >> 2, 0))) return 0;
    return only(w, x, AT_SURFACE, z, r, l, n);
}

/* Where the one of this kind stands in its square of the grid, in chunks. */
static Spot spot_of(uint64_t seed, int kind, int gx, int gz, int *roll) {
    const Rule *u = &g_rule[kind];
    int s = u->spacing, n = s - u->apart;
    Spot c;
    if (u->how == 2) {
        Lcg r;
        lcg_set(&r, (uint64_t)((int64_t)gx * 341873128712ll + (int64_t)gz * 132897987541ll) + seed + u->salt);
        c.x = gx * s + lcg_int(&r, n);
        c.z = gz * s + lcg_int(&r, n);
        return c;
    }
    Mt r;
    mt_set(&r, (uint32_t)((int64_t)gx * 341873128712ll + (int64_t)gz * 132897987541ll) + (uint32_t)seed + u->salt);
    if (u->how) {
        int a = mt_int(&r, n), b = mt_int(&r, n);
        c.x = gx * s + (a + b) / 2;
        a = mt_int(&r, n); b = mt_int(&r, n);
        c.z = gz * s + (a + b) / 2;
    } else { c.x = gx * s + mt_int(&r, n); c.z = gz * s + mt_int(&r, n); }
    if (roll) *roll = mt_int(&r, 6);
    return c;
}
static int grid_of(int v, int s) { return v >= 0 ? v / s : -((-v + s - 1) / s); }

static const uint8_t l_village[] = {1, 129, 2, 35, 12, 5, 19, 30, 31, 186};
static const uint8_t l_outpost[] = {1, 129, 35, 12, 5, 19, 30, 31, 2, 186, 183, 182, 189, 184, 192, 185};
static const uint8_t l_deep[] = {24, 45, 43, 41, 47}, l_wet[] = {0, 24, 44, 45, 46, 47, 42, 43, 40, 41, 11, 7}, l_sea[] = {0, 24, 40, 41, 42, 43, 44, 45, 46, 47};
static const uint8_t l_ships[] = {16, 26, 15, 0, 24, 44, 45, 42, 43, 46, 47, 40}, l_dark[] = {29, 157, 193}, l_sand[] = {16, 26, 25, 15};
static const uint8_t l_trail[] = {155, 30, 21, 32, 160, 5}, l_camp[] = {48, 27, 155, 30, 34, 132, 4, 23, 32, 38, 160, 35, 6, 5, 186, 192, 193};

/* Does one stand in this chunk? 0 = no, 1 = yes, 2 = there is a place for one, but the ground there decides. */
static int stands(const World *w, int kind, Spot c, int roll) {
    int x = c.x * 16 + 8, z = c.z * 16 + 8, b;
    switch (kind) {
    case S_VILLAGE: return only(w, x, AT_SURFACE, z, 2, l_village, sizeof l_village);
    case S_OUTPOST: return only(w, x, AT_SURFACE, z, 0, l_outpost, sizeof l_outpost);
    case S_PYRAMID: b = biome_at(w, x >> 2, AT_SURFACE, z >> 2, 0); return b == 2 || b == 17;
    case S_JUNGLE: b = biome_at(w, x >> 2, AT_SURFACE, z >> 2, 0); return b == 21 || b == 22;
    case S_HUT: b = biome_at(w, x >> 2, AT_SURFACE, z >> 2, 0); return b == 6 || b == 134;
    case S_IGLOO: b = biome_at(w, x >> 2, AT_SURFACE, z >> 2, 0); return b == 12 || b == 30 || b == 184;
    case S_MONUMENT: return only_edges(w, x, z, 16, l_deep, sizeof l_deep) && only_edges(w, x, z, 29, l_wet, sizeof l_wet);
    case S_MANSION: return only_edges(w, x, z, 32, l_dark, sizeof l_dark);
    case S_SHIPWRECK: {
        uint8_t same;
        b = biome_at(w, x >> 2, AT_SURFACE, z >> 2, 0);
        same = (uint8_t)b;
        return in_list(l_ships, sizeof l_ships, b) && only_edges(w, x, z, b == 15 || b == 16 || b == 26 ? 10 : 20, &same, 1);
    }
    case S_RUIN: return only(w, x, AT_SURFACE, z, 0, l_sea, sizeof l_sea);
    case S_TREASURE: return only(w, x, AT_SURFACE, z, 3, l_sand, sizeof l_sand);
    case S_CITY: return biome_at(w, (x - 8) >> 2, -27, (z - 8) >> 2, 0) == B_deep_dark;
    case S_TRIAL: return biome_at(w, x >> 2, -30, z >> 2, 0) != B_deep_dark;
    case S_TRAIL: return in_list(l_trail, sizeof l_trail, biome_at(w, x >> 2, AT_SURFACE, z >> 2, 0));
    case S_CAMP: return in_list(l_camp, sizeof l_camp, biome_at(w, x >> 2, AT_SURFACE, z >> 2, 0));
    case S_FORTRESS: return roll < 2;
    case S_BASTION: return roll >= 2 ? 2 : 0;       /* not in Basalt Deltas, which cannot be told from here */
    case S_ENDCITY: return (int64_t)c.x * c.x + (int64_t)c.z * c.z > 4096 ? 2 : 0;
    }
    return 1;
}

static int mineshaft_in(uint32_t seed, int x, int z) {
    Mt r;
    mt_set(&r, seed);
    uint32_t a = mt_next(&r) >> 1, b = mt_next(&r) >> 1;
    mt_set(&r, a * (uint32_t)x ^ b * (uint32_t)z ^ seed);
    mt_next(&r);
    if (mt_float(&r) >= 0.004f) return 0;
    if (x < 0) x = -x;
    if (z < 0) z = -z;
    return mt_int(&r, 80) < (x > z ? x : z);
}

static float sm_sin(float a) {                                                 /* good to a millionth: only full chunks count */
    double x = (double)a, t, s = 0.0;
    x -= 6.283185307179586 * (double)sm_floor(x / 6.283185307179586 + 0.5);
    t = x;
    for (int i = 1; i < 14; i++) { s += t; t *= -x * x / (double)(2 * i * (2 * i + 1)); }
    return (float)s;
}
/* The first three strongholds lie under villages, in a ring around the middle of the world. A step at a time: 1 = done. */
typedef struct { Mt r; float turn; int far, tries, on; } Holds;
static int holds_some(World *w, Holds *h, int steps) {
    if (!h->on) { mt_set(&h->r, (uint32_t)w->seed); h->turn = mt_float(&h->r) * 6.2831855f; h->far = mt_int(&h->r, 16) + 40; h->tries = 0; h->on = 1; w->holds = 0; }
    while (steps-- > 0 && w->holds < 3 && h->tries < 1000) {
        int cx = (int)sm_floor((double)(sm_sin(h->turn + 1.5707964f) * (float)h->far)), cz = (int)sm_floor((double)(sm_sin(h->turn) * (float)h->far)), found = 0;
        for (int x = cx - 8; x < cx + 8 && !found; x++) for (int z = cz - 8; z < cz + 8 && !found; z++) {
            Spot v = spot_of(w->seed, S_VILLAGE, grid_of(x, 34), grid_of(z, 34), 0);
            if (v.x == x && v.z == z && stands(w, S_VILLAGE, v, 0)) { w->hold[w->holds++] = v; found = 1; }
        }
        h->far += found ? 8 : 4;
        h->turn += found ? 1.8849558f : 0.7853982f;
        h->tries++;
    }
    return w->holds >= 3 || h->tries >= 1000;
}
/* The others: at most one in each square of 200 chunks. */
static int hold_in(const World *w, int gx, int gz, Spot *c) {
    int x = gx * 200 + 100, z = gz * 200 + 100;
    Mt r;
    for (int i = 0; i < w->holds; i++) if (grid_of(w->hold[i].x, 200) == gx && grid_of(w->hold[i].z, 200) == gz) return 0;
    mt_set(&r, (uint32_t)z * (uint32_t)-0x41975147 + (uint32_t)x * (uint32_t)-0x645414af + (uint32_t)w->seed + 97858791u);
    c->x = gx * 200 + mt_int(&r, 100) + 50;
    c->z = gz * 200 + mt_int(&r, 100) + 50;
    return mt_float(&r) < 0.25f;
}

/* Is there one in this square of its grid, and where? For mineshafts a square is a chunk. */
static int site_in(const World *w, int kind, int gx, int gz, Spot *c) {
    int roll = 0;
    if (kind == S_MINESHAFT) { c->x = gx; c->z = gz; return mineshaft_in((uint32_t)w->seed, gx, gz); }
    if (kind == S_STRONGHOLD) return hold_in(w, gx, gz, c);
    *c = spot_of(w->seed, kind, gx, gz, &roll);
    return stands(w, kind, *c, roll);
}
#endif
