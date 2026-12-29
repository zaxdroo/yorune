/*
 * Extra modules: AutoTool, Refill, ToolSaver, BlockInfo, PlayerAlert, LowHealth, and for PvP Criticals, WTap,
 * JumpReset, TargetStrafe, CrystalAura, TargetHUD, AutoWeapon, KeepRange, Juke, HitTimer; and for moving Speed, LongJump,
 * AirStrafe, FastFall, Parkour, FastSwim; and CameraNoClip.
 *
 * Built by build_extras.sh into a flat blob that patch_yorune_26_71.py places at .cgui + 0x34000.
 * They are registered like the client's own modules, so the menu, module list, keybinds and saved
 * settings treat them the same. No imports and no relocations: everything is reached from the DLL base.
 * Setting names and tooltips stay within 15 letters: the client may free longer ones.
 */
#include <stdint.h>

#define EXTRAS_RVA           0x45C000u
#define MY_RVA               EXTRAS_RVA
#define MY_ENTRY             "extras_entry_table"

void extras_register(void *manager);

__attribute__((naked, section(".text.entry")))
void extras_entry_table(void) {
    __asm__(".p2align 3\n jmp extras_register\n"
            /* +0x08: called at the start of the client's hook on "hide what can't be seen", each frame (rcx: renderer, edx: how to hide).
             * Does the two instructions it stands in for. edx stays as it is: each change makes the game build all of that anew. */
            ".p2align 3\n movl %edx, %esi\n movq %rcx, %rdi\n subq $0x28, %rsp\n call camera_render\n addq $0x28, %rsp\n ret\n");
}

#include "yorune_shared_26_71.h"

/* ---- AutoTool ---------------------------------------------------------------------------------------- */

#define AT_SWAP_BACK  0x60u
#define AT_SAVE       0x61u
#define AT_KEEP       0x64u

/* -1 = none. `ours` is the slot AutoTool chose, `before` the one to go back to. */
__attribute__((section(".data"))) static struct { int ours, before, idle; } g_tool = {-1, -1, 0};

static void autotool_stop(void *self) {
    (void)self;
    g_tool.ours = g_tool.before = -1;
    g_tool.idle = 0;
}

static void autotool_tick(void *self, void *gm) {
    uint8_t *lp = local_player(), *hit;
    Hotbar h;
    if (!lp || PTR(gm, 8) != lp || !hotbar(lp, &h)) return;
    int slot = I32(h.supplies, 0x10);
    if (g_tool.ours >= 0 && slot != g_tool.ours) autotool_stop(self);        /* the player picked another slot */

    int breaking = keys_usable() && left_down() && looking_at(lp, &hit) == 0;
    if (!breaking) {
        if (g_tool.ours >= 0 && ++g_tool.idle >= 6) {
            if (U8(self, AT_SWAP_BACK) && g_tool.before >= 0) select_slot(&h, g_tool.before);
            autotool_stop(self);
        }
        return;
    }
    g_tool.idle = 0;
    typedef int (*type_fn)(void *);
    if (((type_fn)(game_base() + MC_GAME_TYPE))(lp + 8) == 1) return;          /* creative breaks at once */
    int32_t pos[3] = {I32(hit, 0x20), I32(hit, 0x24), I32(hit, 0x28)};
    uint8_t *block = block_at(lp, pos);
    if (!block) return;

    int keep = (int)F32(self, AT_KEEP), best = slot;
    float now = 0.0f, most = 0.0f;
    for (int i = 0; i < 9; i++) {
        int s = i == 0 ? slot : i <= slot ? i - 1 : i;                       /* the held one first */
        uint8_t *stack = stack_in(&h, s);
        int worn = 0;
        if (U8(self, AT_SAVE) && item_of(stack)) {
            int left = uses_left(stack);
            worn = left >= 0 && left <= keep;
        }
        I32(h.supplies, 0x10) = s;                                           /* the game looks at what is held */
        float speed = worn ? 0.0f : break_speed(lp, block);
        if (!(speed >= 0.0f && speed < 1e6f)) speed = 0.0f;
        if (s == slot) now = most = speed;
        else if (speed > most * 1.02f + 1e-7f) { most = speed; best = s; }
    }
    I32(h.supplies, 0x10) = slot;
    if (best == slot || most <= now * 1.05f) return;
    if (g_tool.before < 0) g_tool.before = slot;
    select_slot(&h, best);
    g_tool.ours = best;
}

/* ---- Refill ------------------------------------------------------------------------------------------ */

static struct { uint8_t *item, *block; int slot; } g_refill;

static void refill_stop(void *self) {
    (void)self;
    g_refill.item = 0;
}

static void refill_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    Hotbar h;
    if (!lp || PTR(gm, 8) != lp || !hotbar(lp, &h)) return;
    if (!keys_usable()) { refill_stop(self); return; }                        /* moving things in an inventory */
    int slot = I32(h.supplies, 0x10);
    uint8_t *stack = stack_in(&h, slot), *item = item_of(stack);
    if (item) {
        g_refill.item = item;
        g_refill.block = PTR(stack, 0x18);
        g_refill.slot = slot;
        return;
    }
    if (!g_refill.item || g_refill.slot != slot) { refill_stop(self); return; }
    for (int s = 0; s < 9; s++) {
        uint8_t *other = s == slot ? 0 : stack_in(&h, s);
        if (item_of(other) == g_refill.item && PTR(other, 0x18) == g_refill.block) { select_slot(&h, s); break; }
    }
    refill_stop(self);
}

/* ---- ToolSaver ---------------------------------------------------------------------------------------- */

#define TS_SWAP       0x60u
#define TS_WARN       0x64u
#define TS_KEEP       0x68u

static struct { uint8_t *item; int slot, last, warned; } g_saver;

static void saver_stop(void *self) {
    (void)self;
    g_saver.item = 0;
}

static void saver_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    Hotbar h;
    if (!lp || PTR(gm, 8) != lp || !hotbar(lp, &h)) return;
    int slot = I32(h.supplies, 0x10);
    uint8_t *stack = stack_in(&h, slot), *item = item_of(stack);
    int left = item ? uses_left(stack) : -1;
    if (left < 0) { saver_stop(self); return; }
    if (item != g_saver.item || slot != g_saver.slot || left > g_saver.last) g_saver.warned = 0;
    g_saver.item = item;
    g_saver.slot = slot;
    g_saver.last = left;

    char name[40] = "Tool", message[80];
    uint64_t n;
    const char *raw = item_name(item, &n);
    if (raw) pretty(name, sizeof name, raw, n);
    if (U8(self, TS_SWAP) && left <= (int)F32(self, TS_KEEP)) {
        for (int pass = 0; pass < 2; pass++)                                  /* something that cannot break, else anything */
            for (int s = 0; s < 9; s++) {
                uint8_t *other = stack_in(&h, s);
                int uses = s == slot ? 0 : item_of(other) ? uses_left(other) : -1;
                if (uses >= 0 && (pass == 0 || uses <= (int)F32(self, TS_KEEP))) continue;
                select_slot(&h, s);
                int at = append(message, 0, sizeof message, name);
                at = append(message, at, sizeof message, " put away: ");
                at = append_int(message, at, sizeof message, left);
                append(message, at, sizeof message, " uses left");
                popup("ToolSaver", message);
                saver_stop(self);
                return;
            }
    }
    if (left <= (int)F32(self, TS_WARN) && !g_saver.warned) {
        g_saver.warned = 1;
        int at = append(message, 0, sizeof message, name);
        at = append(message, at, sizeof message, ": ");
        at = append_int(message, at, sizeof message, left);
        append(message, at, sizeof message, " uses left");
        popup("ToolSaver", message);
    }
}

/* ---- BlockInfo ---------------------------------------------------------------------------------------- */

#define BI_ID         0x60u
#define BI_PROGRESS   0x61u
#define BI_ENTITIES   0x62u

static struct { char name[48], detail[80]; float progress; int show; } g_info;

static void info_stop(void *self) {
    (void)self;
    g_info.show = 0;
}

static void info_tick(void *self, void *gm) {
    uint8_t *lp = local_player(), *hit;
    g_info.show = 0;
    if (!lp || PTR(gm, 8) != lp) return;
    int kind = looking_at(lp, &hit);
    g_info.progress = 0.0f;
    g_info.detail[0] = 0;
    if (kind == 0) {
        int32_t pos[3] = {I32(hit, 0x20), I32(hit, 0x24), I32(hit, 0x28)};
        uint8_t *block = block_at(lp, pos);
        uint64_t n;
        const char *raw = block ? block_name(block, &n) : 0;
        if (!raw || ends(raw, n, ":air")) return;
        pretty(g_info.name, sizeof g_info.name, raw, n);
        if (U8(self, BI_ID)) copy_n(g_info.detail, sizeof g_info.detail, raw, n);
        float done = F32(gm, 0x24);
        if (U8(self, BI_PROGRESS) && left_down() && done > 0.0f && done <= 1.0f) g_info.progress = done;
        g_info.show = 1;
    } else if (kind == 1 && U8(self, BI_ENTITIES)) {
        typedef uint8_t *(*fn)(void *);
        uint8_t *actor = CALL(fn, 0x03C520u)(PTR(lp, OFF_LEVEL));
        if (!readable(actor, 0x2A0) || U8(actor, OFF_REMOVED)) return;
        uint8_t is = U8(actor, OFF_CATEGORIES);
        if (!(is & 3)) return;
        if (!name_tag(actor, g_info.name, sizeof g_info.name)) append(g_info.name, 0, sizeof g_info.name, is & 1 ? "Player" : "Mob");
        float hp = health(actor);
        int at = 0;
        if (hp >= 0.0f && hp < 100000.0f) {
            at = append_int(g_info.detail, at, sizeof g_info.detail, (int)(hp + 0.99f));
            at = append(g_info.detail, at, sizeof g_info.detail, " health, ");
        }
        at = append_int(g_info.detail, at, sizeof g_info.detail, (int)(distance(lp, actor) + 0.5f));
        append(g_info.detail, at, sizeof g_info.detail, " blocks away");
        g_info.show = 1;
    }
}

static void info_draw(void *self, void *ctx) {
    (void)self, (void)ctx;
    float w, h;
    if (!g_info.show || !can_draw(&w, &h)) return;
    float big = 1.0f, small = 0.72f, a = text_width(g_info.name, big), b = text_width(g_info.detail, small);
    if (!g_info.detail[0]) b = 0.0f;
    float wide = (a > b ? a : b) + 16.0f, x = (w - wide) * 0.5f, y = 8.0f;
    float line = text_height(big), under = b > 0.0f ? text_height(small) + 1.0f : 0.0f, tall = line + under + 7.0f;
    draw_begin();
    card(x, y, x + wide, y + tall);
    if (g_info.progress > 0.0f) rect(x, y + tall - 2.2f, x + wide * g_info.progress, y + tall, RED);
    draw_end();
    text((w - a) * 0.5f, y + 3.0f, g_info.name, big, INK);
    if (b > 0.0f) text((w - b) * 0.5f, y + 3.5f + line, g_info.detail, small, GREY);
    flush();
}

/* ---- PlayerAlert ---------------------------------------------------------------------------------------- */

#define PA_LIST       0x60u
#define PA_POPUP      0x61u
#define PA_RANGE      0x64u

#define MOST_SHOWN    6
#define MOST_KNOWN    48

typedef struct { char name[32]; float away; } Near;
typedef struct { uint8_t *actor; int seen; } Known;       /* only compared, never read through */
static struct { Near near[MOST_SHOWN]; int count; Known known[MOST_KNOWN]; int tick; uint8_t *me; } g_alert;

typedef struct { void **vt; void *ctx; uint64_t pad[5]; void *self_ptr; } Function;   /* MSVC std::function */
typedef struct { uint8_t *lp; float range; int pops; char first[32]; float away; } Search;

static void alert_actor(void *fn, uint8_t **actor_ptr, uint8_t *regular) {
    (void)regular;
    Search *s = ((Function *)fn)->ctx;
    uint8_t *actor = *actor_ptr;
    if (!actor || actor == s->lp || !readable(actor, 0x2A0) || !(U8(actor, OFF_CATEGORIES) & 1) || U8(actor, OFF_REMOVED)) return;
    float away = distance(s->lp, actor);
    Known *mine = 0, *oldest = &g_alert.known[0];
    for (int i = 0; i < MOST_KNOWN; i++) {
        Known *k = &g_alert.known[i];
        if (k->actor == actor) { mine = k; break; }
        if (k->seen < oldest->seen) oldest = k;
    }
    if (away > s->range * (mine ? 1.2f : 1.0f)) {            /* a little slack, so the edge does not flicker */
        if (mine) mine->actor = 0;
        return;
    }
    Near now;
    now.away = away;
    if (!name_tag(actor, now.name, sizeof now.name)) append(now.name, 0, sizeof now.name, "Player");
    if (!mine) {
        mine = oldest;
        mine->actor = actor;
        if (!s->pops++) {
            for (int i = 0; i < 32; i++) s->first[i] = now.name[i];
            s->away = away;
        }
    }
    mine->seen = g_alert.tick;
    int at = g_alert.count < MOST_SHOWN ? g_alert.count++ : MOST_SHOWN;   /* keep the nearest few, in order */
    while (at > 0 && g_alert.near[at - 1].away > away) {
        if (at < MOST_SHOWN) g_alert.near[at] = g_alert.near[at - 1];
        at--;
    }
    if (at < MOST_SHOWN) g_alert.near[at] = now;
}

static void alert_stop(void *self) {
    (void)self;
    g_alert.count = 0;
    g_alert.tick = 0;
    for (int i = 0; i < MOST_KNOWN; i++) g_alert.known[i].actor = 0, g_alert.known[i].seen = 0;
}

static void alert_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    if (lp != g_alert.me) { alert_stop(self); g_alert.me = lp; }              /* another world */
    if (++g_alert.tick % 4) return;                                          /* five times a second is plenty */
    g_alert.count = 0;
    Search s;
    s.lp = lp;
    s.range = F32(self, PA_RANGE);
    s.pops = 0;
    void *vt[3] = {0, 0, (void *)&alert_actor};
    Function fn = {vt, &s, {0, 0, 0, 0, 0}, 0};
    fn.self_ptr = &fn;
    typedef void (*each_fn)(void *, void *);
    CALL(each_fn, RVA_FOREACH_ENTITY)(dll_base() + RVA_GAME_DATA, &fn);
    for (int i = 0; i < MOST_KNOWN; i++)                                      /* gone: tell again if they return */
        if (g_alert.known[i].actor && g_alert.tick - g_alert.known[i].seen > 60) g_alert.known[i].actor = 0;
    if (!s.pops || !U8(self, PA_POPUP)) return;
    char message[96];
    int at = append(message, 0, sizeof message, s.first);
    at = append(message, at, sizeof message, " is ");
    at = append_int(message, at, sizeof message, (int)(s.away + 0.5f));
    at = append(message, at, sizeof message, " blocks away");
    if (s.pops > 1) {
        at = append(message, at, sizeof message, " (+");
        at = append_int(message, at, sizeof message, s.pops - 1);
        append(message, at, sizeof message, " more)");
    }
    popup("PlayerAlert", message);
}

static void alert_draw(void *self, void *ctx) {
    (void)ctx;
    float w, h;
    if (!U8(self, PA_LIST) || !g_alert.count || !can_draw(&w, &h)) return;
    float size = 0.85f, line = text_height(size) + 2.0f, wide = 0.0f;
    char away[MOST_SHOWN][12];
    for (int i = 0; i < g_alert.count; i++) {
        append(away[i], append_int(away[i], 0, 12, (int)(g_alert.near[i].away + 0.5f)), 12, "m");
        float t = text_width(g_alert.near[i].name, size) + text_width(away[i], size) + 10.0f;
        if (t > wide) wide = t;
    }
    float x = 6.0f, tall = line * (float)g_alert.count + 6.0f, y = (h - tall) * 0.5f;
    draw_begin();
    card(x, y, x + wide + 12.0f, y + tall);
    rect(x, y, x + 2.4f, y + tall, RED);
    draw_end();
    for (int i = 0; i < g_alert.count; i++) {
        float row = y + 3.0f + line * (float)i;
        text(x + 7.0f, row, g_alert.near[i].name, size, INK);
        text(x + wide + 7.0f - text_width(away[i], size), row, away[i], size, GREY);
    }
    flush();
}

/* ---- LowHealth -------------------------------------------------------------------------------------------- */

#define LH_BORDER     0x60u
#define LH_POPUP      0x61u
#define LH_BELOW      0x64u

static struct { float hp; int low; } g_low;

static void low_stop(void *self) {
    (void)self;
    g_low.low = 0;
}

static void low_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    float hp = health(lp), below = F32(self, LH_BELOW);
    int was = g_low.low;
    g_low.hp = hp;
    g_low.low = hp > 0.0f && hp <= (was ? below + 1.0f : below);              /* one point of slack */
    if (!g_low.low || was || !U8(self, LH_POPUP)) return;
    char message[40];
    int at = append_int(message, 0, sizeof message, (int)(hp + 0.99f));
    append(message, at, sizeof message, " health left");
    popup("LowHealth", message);
}

static void low_draw(void *self, void *ctx) {
    (void)ctx;
    float w, h;
    if (!g_low.low || !can_draw(&w, &h)) return;
    float beat = (float)(now_ms() % 900) / 900.0f;
    beat = beat < 0.5f ? beat * 2.0f : 2.0f - beat * 2.0f;                     /* 0 .. 1 .. 0 */
    char label[24];
    append(label, append_int(label, append(label, 0, sizeof label, "Low health: "), sizeof label, (int)(g_low.hp + 0.99f)), sizeof label, "");
    float size = 1.05f, wide = text_width(label, size), tall = text_height(size), x = (w - wide) * 0.5f, y = h * 0.66f;
    draw_begin();
    if (U8(self, LH_BORDER)) {
        float t = 3.0f + 3.0f * beat;
        Color c = RED;
        c.a = 0.35f + 0.45f * beat;
        rect(0.0f, 0.0f, w, t, c);
        rect(0.0f, h - t, w, h, c);
        rect(0.0f, t, t, h - t, c);
        rect(w - t, t, w, h - t, c);
    }
    card(x - 7.0f, y - 3.0f, x + wide + 7.0f, y + tall + 3.0f);
    draw_end();
    text(x, y, label, size, RED);
    flush();
}

/* ---- fighting: shared by the PvP modules --------------------------------------------------------------------- */

/* What every PvP module wants to know. The first one to run in a tick brings it up to date. */
static struct {
    uint8_t *me, *target;
    int stamp;               /* the player's tick it was updated in */
    int since_attack;        /* ticks since the last click on the target */
    int since_hit;           /* ticks since the last one that could hurt */
    int combo;               /* those in a row without being hurt back */
    int my_hurt;             /* hurt timer last tick */
    int just_hurt;           /* hurt this very tick */
} g_fight;

static void fight_tick(uint8_t *lp) {
    int now = I32(lp, OFF_TICKS);
    if (g_fight.me == lp && g_fight.stamp == now) return;
    if (g_fight.me != lp) { g_fight.target = 0; g_fight.me = lp; g_fight.my_hurt = 0; g_fight.combo = 0; }
    g_fight.stamp = now;
    if (g_fight.since_attack < 10000) g_fight.since_attack++;
    if (g_fight.since_hit < 10000) g_fight.since_hit++;
    int hurt = I32(lp, OFF_HURT);
    g_fight.just_hurt = hurt > g_fight.my_hurt && hurt >= 8;
    g_fight.my_hurt = hurt;
    if (g_fight.just_hurt) g_fight.combo = 0;
    if (!g_fight.target) return;
    int n = everyone(lp, g_all, 512), found = 0;             /* is the target still there? its memory may be gone */
    for (int i = 0; i < n; i++) found |= g_all[i].actor == g_fight.target;
    if (!found || g_fight.since_attack > 100) { g_fight.target = 0; g_fight.combo = 0; }
}

/* Called for each click on something. Says whether it can hurt, by the time since the last that did. */
static int fight_attack(uint8_t *actor) {
    uint8_t *lp = local_player();
    if (!lp || !readable(actor, 0x2A0) || !(U8(actor, OFF_CATEGORIES) & 3)) return 0;
    fight_tick(lp);
    if (actor != g_fight.target) { g_fight.target = actor; g_fight.combo = 0; g_fight.since_hit = IMMUNE_TICKS; }
    else if (!g_fight.since_attack) return !g_fight.since_hit;    /* another module already counted this one */
    g_fight.since_attack = 0;
    if (g_fight.since_hit < IMMUNE_TICKS) return 0;
    g_fight.since_hit = 0;
    g_fight.combo++;
    return 1;
}

static void sprint(uint8_t *lp, uint8_t on) {
    typedef void (*fn)(void *, uint8_t);
    (*(fn **)lp)[VT_SPRINT / 8](lp, on);
}

/* ---- Criticals ------------------------------------------------------------------------------------------------- */

/* The game makes a hit critical when the attacker is falling: off the ground with some fall distance, not in water, not
 * riding. The server works that out from your movement, so the only way is to really be falling when a hit counts. */
#define CR_MINI       0x60u

static struct { int jump; } g_crit;

static void crit_stop(void *self) { (void)self; g_crit.jump = 0; }

static void crit_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    fight_tick(lp);
    if (g_crit.jump) g_crit.jump--;
    float x, z;
    if (!g_fight.target || g_fight.since_attack > 12 || !keys_usable() || flat_distance(lp, g_fight.target, &x, &z) > 6.0f) return;
    if (!has(lp, MC_ON_GROUND) || has(lp, MC_IN_WATER)) return;
    /* A jump of 0.42 starts to fall 7 ticks later, a hop of 0.2 after 4: leave so that this is when the target can be hurt. */
    if (U8(self, CR_MINI)) {
        float *state = (float *)PTR(lp, OFF_STATE);
        if (g_fight.since_hit >= IMMUNE_TICKS - 4 && readable(state, 36)) state[7] = 0.2f;
    } else if (g_fight.since_hit == IMMUNE_TICKS - 7 || g_fight.since_hit == IMMUNE_TICKS - 6 || g_fight.since_hit > IMMUNE_TICKS) {
        g_crit.jump = 2;                              /* any later and the next hit would land on the way up */
    }
}

static void crit_attack(void *self, uint8_t *actor) { (void)self; fight_attack(actor); }

static void crit_move(void *self, uint8_t *keys) {
    (void)self;
    if (g_crit.jump && keys_usable()) MOVE_JUMP(keys);
}

/* ---- WTap --------------------------------------------------------------------------------------------------------- */

#define WT_TICKS      0x60u

static struct { int left, again; } g_wtap;

static void wtap_stop(void *self) { (void)self; g_wtap.left = g_wtap.again = 0; }

static void wtap_attack(void *self, uint8_t *actor) {
    uint8_t *lp = local_player();
    if (!fight_attack(actor) || !lp || g_wtap.left) return;
    float *state = (float *)PTR(lp, OFF_STATE);
    if (!readable(state, 36) || state[6] * state[6] + state[8] * state[8] < 0.01f) return;    /* standing still */
    g_wtap.left = (int)F32(self, WT_TICKS);
    g_wtap.again = 0;
}

static void wtap_tick(void *self, void *gm) {
    (void)self;
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    fight_tick(lp);
    if (g_wtap.left > 0) {
        sprint(lp, 0);
        if (!--g_wtap.left) g_wtap.again = 1;
    } else if (g_wtap.again) {
        g_wtap.again = 0;
        sprint(lp, 1);
    }
}

static void wtap_move(void *self, uint8_t *keys) {
    (void)self;
    if (!g_wtap.left) return;
    keys[0x11] &= (uint8_t)~(MOVE_FORWARD | 0x01u);
    if (F32(keys, 0x28) > 0.0f) F32(keys, 0x28) = 0.0f;
}

/* ---- JumpReset ----------------------------------------------------------------------------------------------------- */

#define JR_CHANCE     0x60u

static int g_reset_jump;

static void reset_stop(void *self) { (void)self; g_reset_jump = 0; }

static void reset_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    fight_tick(lp);
    if (g_reset_jump) g_reset_jump--;
    if (g_fight.just_hurt && keys_usable() && has(lp, MC_ON_GROUND) && (float)(dice() % 100u) < F32(self, JR_CHANCE)) g_reset_jump = 2;
}

static void reset_move(void *self, uint8_t *keys) {
    (void)self;
    if (g_reset_jump && keys_usable()) MOVE_JUMP(keys);
}

/* ---- TargetStrafe --------------------------------------------------------------------------------------------------- */

#define TS2_JUMP      0x60u
#define TS2_KEEP      0x64u      /* distance to circle at */

__attribute__((section(".data"))) static struct { float side; int flip, slow; } g_strafe = {1.0f, 40, 0};

static void strafe_stop(void *self) { (void)self; g_strafe.flip = 40; g_strafe.slow = 0; }

static void strafe_attack(void *self, uint8_t *actor) { (void)self; fight_attack(actor); }

static void strafe_tick(void *self, void *gm) {
    (void)self;
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp) return;
    fight_tick(lp);
    if (g_strafe.flip) g_strafe.flip--;
}

static void strafe_move(void *self, uint8_t *keys) {
    uint8_t *lp = local_player();
    if (!lp || !g_fight.target || !keys_usable() || !(keys[0x11] & MOVE_FORWARD)) return;      /* only while W is held */
    float x, z, far = flat_distance(lp, g_fight.target, &x, &z);
    float *state = (float *)PTR(lp, OFF_STATE), *turn = (float *)PTR(lp, OFF_ROTATION), *box = (float *)PTR(lp, OFF_BOX);
    if (far > 8.0f || far < 0.05f || !readable(turn, 8) || !readable(box, 24)) return;
    x /= far, z /= far;
    float in = (far - F32(self, TS2_KEEP)) * 1.2f;                        /* closer or further, while going round */
    in = in > 1.0f ? 1.0f : in < -1.0f ? -1.0f : in;

    /* turn round now and then, and when something is in the way */
    g_strafe.slow = state[6] * state[6] + state[8] * state[8] < 0.0036f ? g_strafe.slow + 1 : 0;
    if (!g_strafe.flip || g_strafe.slow > 5) {
        g_strafe.side = -g_strafe.side;
        g_strafe.flip = 30 + (int)(dice() % 40u);
        g_strafe.slow = 0;
    }
    typedef uint8_t (*ground_fn)(void *, float, float, float);
    float wx = 0.0f, wz = 0.0f;
    for (int attempt = 0; attempt < 2; attempt++) {
        wx = x * in - z * g_strafe.side;
        wz = z * in + x * g_strafe.side;
        float n = root(wx * wx + wz * wz);
        wx /= n, wz /= n;
        if (!has(lp, MC_ON_GROUND) || CALL(ground_fn, RVA_GROUND_AHEAD)(lp, state[0] + wx * 0.9f, box[1], state[2] + wz * 0.9f)) break;
        g_strafe.side = -g_strafe.side;                                    /* a drop or lava that way */
        if (attempt) return;                                              /* both ways: your own keys decide */
    }

    /* the keys that go that way from where the player looks */
    float yaw = turn[1] * 0.01745329f, s = sine(yaw), c = sine(yaw + 1.57079633f);
    float forward = -s * wx + c * wz, left = c * wx + s * wz;
    int f = forward > 0.25f ? 1 : forward < -0.25f ? -1 : 0, l = left > 0.25f ? 1 : left < -0.25f ? -1 : 0;
    keys[0x11] &= 0x1Fu;
    keys[0x12] &= 0xFEu;
    if (f > 0) keys[0x11] |= 0x20u;
    if (f < 0) keys[0x11] |= 0x40u;
    if (l > 0) keys[0x11] |= 0x80u;
    if (l < 0) keys[0x12] |= 0x01u;
    float k = f && l ? 0.70710678f : 1.0f;
    F32(keys, 0x24) = (float)l * k;
    F32(keys, 0x28) = (float)f * k;
    if (U8(self, TS2_JUMP) && has(lp, MC_ON_GROUND)) MOVE_JUMP(keys);
}

/* ---- CrystalAura --------------------------------------------------------------------------------------------------- */

#define CA_PLACE      0x60u
#define CA_BREAK      0x61u
#define CA_SWITCH     0x62u
#define CA_MIN        0x64u      /* least damage worth it */
#define CA_MAX_SELF   0x68u
#define CA_DELAY      0x6Cu
#define CA_REACH      4.5f

static int g_crystal_wait;

static void crystal_stop(void *self) { (void)self; g_crystal_wait = 0; }

/* How much of a hit gets through armour: 4% less for each point. Enchantments are not counted, so real damage is lower. */
static float through_armor(uint8_t *player) {
    typedef int (*fn)(void *);
    uint8_t *table = readable(player, 8) ? *(uint8_t **)player : 0;
    if (!readable(table, 0x4E0)) return 1.0f;
    int points = (*(fn **)player)[VT_ARMOR / 8](player);                      /* getArmorValue */
    points = points < 0 ? 0 : points > 20 ? 20 : points;
    return 1.0f - 0.04f * (float)points;
}

/* Damage an end crystal exploding at a point does to a player. */
static float blast(Blocks *b, uint8_t *actor, float x, float y, float z) {
    float *box = (float *)PTR(actor, OFF_BOX);
    if (!readable(box, 24)) return 0.0f;
    float tx = (box[0] + box[3]) * 0.5f, ty = box[1], tz = (box[2] + box[5]) * 0.5f;
    float dx = tx - x, dy = ty - y, dz = tz - z, far = root(dx * dx + dy * dy + dz * dz);
    if (far >= 12.0f) return 0.0f;
    int seen = 0;
    for (int part = 0; part < 3; part++) {                                 /* feet, middle and head: is there a wall between? */
        float py = box[1] + (box[4] - box[1]) * (0.1f + 0.4f * (float)part);
        int open = 1, steps = (int)(far * 2.0f) + 1;
        for (int i = 1; i < steps && open; i++) {
            float t = (float)i / (float)steps;
            int bx = down(x + (tx - x) * t), by = down(y + 0.4f + (py - y - 0.4f) * t), bz = down(z + (tz - z) * t);
            open = empty_at(b, bx, by, bz);
        }
        seen += open;
    }
    float hit = (1.0f - far / 12.0f) * (float)seen / 3.0f;
    return hit > 0.0f ? ((hit * hit + hit) * 0.5f * 7.0f * 12.0f + 1.0f) * through_armor(actor) : 0.0f;
}

static float eye_distance(float *box, float x, float y, float z) {
    float dx = (box[0] + box[3]) * 0.5f - x, dy = box[1] + 1.62f - y, dz = (box[2] + box[5]) * 0.5f - z;
    return root(dx * dx + dy * dy + dz * dz);
}

static int in_the_way(Someone *all, int n, int x, int y, int z) {
    for (int i = 0; i < n; i++) {
        float *box = (float *)PTR(all[i].actor, OFF_BOX);
        if (readable(box, 24) && box[3] > (float)x && box[0] < (float)x + 1.0f && box[4] > (float)y && box[1] < (float)y + 2.0f &&
            box[5] > (float)z && box[2] < (float)z + 1.0f) return 1;
    }
    return 0;
}

static void crystal_tick(void *self, void *gm) {
    uint8_t *lp = local_player();
    if (!lp || PTR(gm, 8) != lp || !keys_usable()) return;
    if (g_crystal_wait > 0) { g_crystal_wait--; return; }
    Someone *all = g_all;
    Blocks b;
    float *me = (float *)PTR(lp, OFF_BOX), mine = health(lp);
    int n = everyone(lp, all, 512);
    if (!n || mine <= 0.0f || !readable(me, 24) || !blocks_open(lp, &b)) return;

    uint8_t *targets[4];
    int count = 0;
    for (int i = 0; i < n && count < 4; i++)
        if (all[i].type == TYPE_PLAYER && all[i].actor != lp && distance(lp, all[i].actor) < 10.0f && health(all[i].actor) > 0.0f)
            targets[count++] = all[i].actor;
    if (!count) return;
    float least = F32(self, CA_MIN), most_self = F32(self, CA_MAX_SELF);
    if (most_self > mine - 1.0f) most_self = mine - 1.0f;                     /* never enough to kill you */

    if (U8(self, CA_BREAK)) {
        uint8_t *best = 0;
        float score = 0.0f;
        for (int i = 0; i < n; i++) {
            if (all[i].type != TYPE_CRYSTAL) continue;
            float *at = (float *)PTR(all[i].actor, OFF_STATE), *box = (float *)PTR(all[i].actor, OFF_BOX);
            if (!readable(at, 12) || !readable(box, 24)) continue;
            float x = (box[0] + box[3]) * 0.5f, y = box[1], z = (box[2] + box[5]) * 0.5f;
            if (eye_distance(me, x, y + 0.8f, z) > CA_REACH) continue;
            float self_hurt = blast(&b, lp, x, y, z), hurt = 0.0f;
            for (int t = 0; t < count; t++) { float d = blast(&b, targets[t], x, y, z); if (d > hurt) hurt = d; }
            if (hurt >= least && self_hurt <= most_self && hurt - 0.5f * self_hurt > score) { score = hurt - 0.5f * self_hurt; best = all[i].actor; }
        }
        if (best) {
            typedef void (*swing_fn)(void *, uint8_t, int);
            typedef uint8_t (*attack_fn)(void *, void *, float *);
            (*(swing_fn **)lp)[VT_SWING / 8](lp, 4, 0);
            (*(attack_fn *)(*(uint8_t **)gm + ROOMY(VT_ATTACK)))(gm, best, (float *)PTR(best, OFF_STATE));
            g_crystal_wait = (int)F32(self, CA_DELAY);
            return;
        }
    }
    if (!U8(self, CA_PLACE)) return;

    Hotbar h;
    if (!hotbar(lp, &h)) return;
    int slot = I32(h.supplies, 0x10), crystals = -1;
    for (int i = 0; i < 9; i++) {
        int s = i == 0 ? slot : i <= slot ? i - 1 : i;
        uint8_t *item = item_of(stack_in(&h, s));
        uint64_t len;
        const char *s_name = item ? item_name(item, &len) : 0;
        if (s_name && ends(s_name, len, "end_crystal")) { crystals = s; break; }
        if (!U8(self, CA_SWITCH)) break;
    }
    if (crystals < 0) return;

    int32_t spot[3] = {0, 0, 0};
    float score = 0.0f;
    for (int t = 0; t < count; t++) {
        float *box = (float *)PTR(targets[t], OFF_BOX);
        if (!readable(box, 24)) continue;
        int cx = down((box[0] + box[3]) * 0.5f), cy = down(box[1] + 0.01f), cz = down((box[2] + box[5]) * 0.5f);
        for (int y = cy - 3; y <= cy + 1; y++)
            for (int x = cx - 4; x <= cx + 4; x++)
                for (int z = cz - 4; z <= cz + 4; z++) {
                    float mx = (float)x + 0.5f, my = (float)y + 1.0f, mz = (float)z + 0.5f;
                    if (eye_distance(me, mx, my, mz) > CA_REACH) continue;
                    uint8_t *legacy = legacy_at(&b, x, y, z);
                    if (!legacy) continue;
                    int id = *(uint16_t *)(legacy + 0x17E);
                    if ((id != 49 && id != 7) || !empty_at(&b, x, y + 1, z) || !empty_at(&b, x, y + 2, z)) continue;   /* obsidian, bedrock */
                    if (in_the_way(all, n, x, y + 1, z)) continue;
                    float hurt = blast(&b, targets[t], mx, my, mz), self_hurt = blast(&b, lp, mx, my, mz), s = hurt - 0.5f * self_hurt;
                    if (hurt < least || self_hurt > most_self || s <= score) continue;
                    score = s;
                    spot[0] = x, spot[1] = y, spot[2] = z;
                }
    }
    if (score <= 0.0f) return;
    typedef uint64_t (*build_fn)(void *, const int32_t *, uint8_t, uint32_t, uint8_t);
    if (crystals != slot) select_slot(&h, crystals);
    (*(build_fn *)(*(uint8_t **)gm + ROOMY(VT_BUILD)))(gm, spot, 1, 0, 0);                           /* on top of it */
    if (crystals != slot) select_slot(&h, slot);
    g_crystal_wait = (int)F32(self, CA_DELAY);
}

/* ---- TargetHUD ------------------------------------------------------------------------------------------------------- */

static struct { char name[32], detail[48]; float hp, full, shown; int show; } g_target;

static void target_stop(void *self) { (void)self; g_target.show = 0; g_target.full = 20.0f; }

static void target_attack(void *self, uint8_t *actor) {
    (void)self;
    if (actor != g_fight.target) g_target.full = 20.0f, g_target.shown = -1.0f;
    fight_attack(actor);
}

static void target_tick(void *self, void *gm) {
    (void)self;
    uint8_t *lp = local_player(), *t;
    g_target.show = 0;
    if (!lp || PTR(gm, 8) != lp) return;
    fight_tick(lp);
    if (!(t = g_fight.target)) return;
    if (!name_tag(t, g_target.name, sizeof g_target.name))
        append(g_target.name, 0, sizeof g_target.name, U8(t, OFF_CATEGORIES) & 1 ? "Player" : "Mob");
    float hp = health(t), me = health(lp);
    if (!(hp >= 0.0f && hp < 100000.0f)) hp = 0.0f;
    g_target.hp = hp;
    if (hp > g_target.full) g_target.full = hp;
    int at = append_int(g_target.detail, 0, sizeof g_target.detail, (int)(hp + 0.99f));
    at = append(g_target.detail, at, sizeof g_target.detail, " hp   ");
    at = append_int(g_target.detail, at, sizeof g_target.detail, (int)(distance(lp, t) + 0.5f));
    at = append(g_target.detail, at, sizeof g_target.detail, "m   ");
    if (g_fight.combo > 1) {
        at = append(g_target.detail, at, sizeof g_target.detail, "combo ");
        append_int(g_target.detail, at, sizeof g_target.detail, g_fight.combo);
    } else {
        append(g_target.detail, at, sizeof g_target.detail, me >= hp ? "you lead" : "behind");
    }
    g_target.show = 1;
}

static void target_draw(void *self, void *ctx) {
    (void)self, (void)ctx;
    float w, h;
    if (!g_target.show || !can_draw(&w, &h)) return;
    float big = 0.95f, small = 0.72f, a = text_width(g_target.name, big), b = text_width(g_target.detail, small);
    float wide = (a > b ? a : b) + 16.0f, line = text_height(big), under = text_height(small), x = w * 0.5f + 26.0f, y = h * 0.5f + 16.0f;
    if (wide < 86.0f) wide = 86.0f;
    float tall = line + under + 12.0f;
    if (g_target.shown < 0.0f) g_target.shown = g_target.hp;
    g_target.shown += (g_target.hp - g_target.shown) * 0.2f;                    /* the bar slides */
    float share = g_target.shown / g_target.full;
    share = share < 0.0f ? 0.0f : share > 1.0f ? 1.0f : share;
    draw_begin();
    card(x, y, x + wide, y + tall);
    rect(x + 6.0f, y + tall - 6.0f, x + wide - 6.0f, y + tall - 3.0f, (Color){0.80f, 0.78f, 0.74f, 1.0f});
    rect(x + 6.0f, y + tall - 6.0f, x + 6.0f + (wide - 12.0f) * share, y + tall - 3.0f, RED);
    draw_end();
    text(x + 7.0f, y + 2.5f, g_target.name, big, INK);
    text(x + 7.0f, y + 3.0f + line, g_target.detail, small, GREY);
    flush();
}

/* ---- moving: shared by the movement modules --------------------------------------------------------------------------- */

/* Where the keys want to go, in the world, as of the last time the game read them. */
static struct { float x, z; int stamp, jump; } g_wish;

static void wish_move(void *self, uint8_t *keys) {
    (void)self;
    uint8_t *lp = local_player();
    g_wish.x = g_wish.z = 0.0f;
    g_wish.jump = 0;
    if (!lp || !keys_usable()) return;
    float *turn = (float *)PTR(lp, OFF_ROTATION);
    if (!readable(turn, 8)) return;
    float left = F32(keys, 0x24), ahead = F32(keys, 0x28), n = root(left * left + ahead * ahead);
    g_wish.stamp = I32(lp, OFF_TICKS);
    g_wish.jump = (keys[0x10] & 0x80u) != 0;
    if (!(n > 0.1f)) return;
    float yaw = turn[1] * 0.01745329f, s = sine(yaw), c = sine(yaw + 1.57079633f);
    g_wish.x = (c * left - s * ahead) / n;
    g_wish.z = (s * left + c * ahead) / n;
}

static int wishing(uint8_t *lp) {
    int age = I32(lp, OFF_TICKS) - g_wish.stamp;
    return age >= 0 && age <= 2 && (g_wish.x != 0.0f || g_wish.z != 0.0f);
}

static void wish_stop(void *self) { (void)self; g_wish.x = g_wish.z = 0.0f; g_wish.jump = 0; }

/* The player's {position, position before, velocity}, in this module's own tick; 0 when there is none. */
static float *my_state(void *gm, uint8_t **lp) {
    *lp = local_player();
    if (!*lp || PTR(gm, 8) != *lp) return 0;
    float *state = (float *)PTR(*lp, OFF_STATE);
    return readable(state, 36) ? state : 0;
}

/* ---- Speed ---------------------------------------------------------------------------------------------------------------- */

#define SP_AIR        0x60u
#define SP_SPEED      0x64u      /* blocks per second */

static void speed_tick(void *self, void *gm) {
    uint8_t *lp;
    float *state = my_state(gm, &lp);
    if (!state || !wishing(lp) || has(lp, MC_IN_WATER)) return;
    int ground = has(lp, MC_ON_GROUND);
    if (!ground && !U8(self, SP_AIR)) return;
    float v = F32(self, SP_SPEED) * 0.05f - (ground ? 0.1f : 0.02f);         /* the game adds this much for the keys */
    if (v <= root(state[6] * state[6] + state[8] * state[8])) return;        /* never slower than you already are */
    state[6] = g_wish.x * v;
    state[8] = g_wish.z * v;
}

/* ---- LongJump ------------------------------------------------------------------------------------------------------------- */

#define LJ_POWER      0x60u      /* blocks per tick */

static struct { int ground; } g_long;

static void longjump_stop(void *self) { wish_stop(self); g_long.ground = 0; }

static void longjump_tick(void *self, void *gm) {
    uint8_t *lp;
    float *state = my_state(gm, &lp);
    if (!state) return;
    int ground = has(lp, MC_ON_GROUND), left_now = g_long.ground && !ground;
    g_long.ground = ground;
    if (!left_now || state[7] < 0.2f || !wishing(lp) || has(lp, MC_IN_WATER)) return;      /* a jump, not a fall */
    state[6] = g_wish.x * F32(self, LJ_POWER);
    state[8] = g_wish.z * F32(self, LJ_POWER);
}

/* ---- AirStrafe ------------------------------------------------------------------------------------------------------------ */

#define AS_CONTROL    0x60u      /* percent */

static void airstrafe_tick(void *self, void *gm) {
    uint8_t *lp;
    float *state = my_state(gm, &lp);
    if (!state || !wishing(lp) || has(lp, MC_ON_GROUND) || has(lp, MC_IN_WATER)) return;
    float v = root(state[6] * state[6] + state[8] * state[8]), k = F32(self, AS_CONTROL) * 0.01f;
    state[6] += (g_wish.x * v - state[6]) * k;                                /* the same speed, another way */
    state[8] += (g_wish.z * v - state[8]) * k;
}

/* ---- FastFall ------------------------------------------------------------------------------------------------------------- */

#define FF_JUMPS      0x60u
#define FF_SPEED      0x64u      /* blocks per tick */
#define FF_DROP       0x68u      /* only when the ground is this near */

static struct { int jumped; } g_fall;

static void fastfall_stop(void *self) { (void)self; g_fall.jumped = 1; }

static void fastfall_tick(void *self, void *gm) {
    uint8_t *lp;
    float *state = my_state(gm, &lp), *box;
    Blocks b;
    if (!state) return;
    if (has(lp, MC_ON_GROUND)) { g_fall.jumped = 0; return; }
    if (state[7] > 0.0f) g_fall.jumped = 1;
    if ((g_fall.jumped && !U8(self, FF_JUMPS)) || state[7] >= 0.0f || state[7] < -F32(self, FF_SPEED) || has(lp, MC_IN_WATER)) return;
    box = (float *)PTR(lp, OFF_BOX);
    if (!readable(box, 24) || !blocks_open(lp, &b)) return;
    int x = down((box[0] + box[3]) * 0.5f), y = down(box[1] + 0.01f), z = down((box[2] + box[5]) * 0.5f);
    if (!empty_at(&b, x, y, z)) return;                                       /* on a ladder, in a web */
    for (int i = 1; i <= (int)F32(self, FF_DROP); i++)
        if (!empty_at(&b, x, y - i, z)) { state[7] = -F32(self, FF_SPEED); return; }
}

/* ---- Parkour -------------------------------------------------------------------------------------------------------------- */

static void parkour_tick(void *self, void *gm) { (void)self, (void)gm; }

/* Jumps in the last tick there is still ground below: the next step would be over the edge. */
static void parkour_move(void *self, uint8_t *keys) {
    wish_move(self, keys);
    uint8_t *lp = local_player();
    Blocks b;
    if (!lp || !wishing(lp) || !has(lp, MC_ON_GROUND) || has(lp, MC_IN_WATER)) return;
    float *state = (float *)PTR(lp, OFF_STATE), *box = (float *)PTR(lp, OFF_BOX);
    if (!readable(state, 36) || !readable(box, 24)) return;
    if (state[6] * state[6] + state[8] * state[8] < 0.0081f || !blocks_open(lp, &b)) return;     /* sneaking or stopping */
    float dx = state[6] + g_wish.x * 0.13f, dz = state[8] + g_wish.z * 0.13f;
    int y = down(box[1] - 0.5f);
    for (int i = 0; i < 4; i++) {
        int x = down(box[i & 1 ? 3 : 0] + dx + (i & 1 ? -0.001f : 0.001f)), z = down(box[i & 2 ? 5 : 2] + dz + (i & 2 ? -0.001f : 0.001f));
        if (!empty_at(&b, x, y, z) || !empty_at(&b, x, y - 1, z)) return;     /* ground, or only a step down */
    }
    MOVE_JUMP(keys);
}

/* ---- FastSwim ------------------------------------------------------------------------------------------------------------- */

#define FS_SPEED      0x60u      /* blocks per second */

static void fastswim_tick(void *self, void *gm) {
    uint8_t *lp;
    float *state = my_state(gm, &lp);
    if (!state || !has(lp, MC_IN_WATER)) return;
    float v = F32(self, FS_SPEED) * 0.05f - 0.02f;
    if (wishing(lp) && v > root(state[6] * state[6] + state[8] * state[8])) {
        state[6] = g_wish.x * v;
        state[8] = g_wish.z * v;
    }
    int age = I32(lp, OFF_TICKS) - g_wish.stamp;
    if (g_wish.jump && age >= 0 && age <= 2 && state[7] < v * 0.7f) state[7] = v * 0.7f;
}

/* ---- AutoWeapon ----------------------------------------------------------------------------------------------------------- */

#define AW_BACK       0x60u
#define AW_AIM        0x61u

__attribute__((section(".data"))) static struct { int ours, before; } g_weapon = {-1, -1};

static void weapon_stop(void *self) { (void)self; g_weapon.ours = g_weapon.before = -1; }

static void weapon_attack(void *self, uint8_t *actor) { (void)self; fight_attack(actor); }

static void weapon_tick(void *self, void *gm) {
    uint8_t *lp = local_player(), *hit;
    Hotbar h;
    if (!lp || PTR(gm, 8) != lp || !hotbar(lp, &h)) return;
    fight_tick(lp);
    int slot = I32(h.supplies, 0x10);
    if (g_weapon.ours >= 0 && slot != g_weapon.ours) weapon_stop(self);       /* you picked another slot */
    int fight = g_fight.target && g_fight.since_attack <= 1;
    if (!fight && U8(self, AW_AIM) && looking_at(lp, &hit) == 1) {
        typedef uint8_t *(*fn)(void *);
        uint8_t *actor = CALL(fn, RVA_AIMED_AT)(PTR(lp, OFF_LEVEL));
        fight = readable(actor, 0x2A0) && !U8(actor, OFF_REMOVED) && (U8(actor, OFF_CATEGORIES) & 3) && distance(lp, actor) < 6.0f;
    }
    if (!keys_usable()) return;
    if (!fight) {
        if (g_weapon.ours >= 0 && (!g_fight.target || g_fight.since_attack > 40)) {
            if (U8(self, AW_BACK) && g_weapon.before >= 0) select_slot(&h, g_weapon.before);
            weapon_stop(self);
        }
        return;
    }
    int best = slot, most = weapon_score(stack_in(&h, slot));
    for (int s = 0; s < 9; s++) {
        int score = s == slot ? 0 : weapon_score(stack_in(&h, s));
        if (score > most) { most = score; best = s; }
    }
    if (best == slot) return;
    if (g_weapon.before < 0) g_weapon.before = slot;
    select_slot(&h, best);
    g_weapon.ours = best;
}

/* ---- KeepRange ------------------------------------------------------------------------------------------------------------ */

#define KR_BACK       0x60u
#define KR_RANGE      0x64u

static void fight_only(void *self, void *gm) {
    (void)self;
    uint8_t *lp = local_player();
    if (lp && PTR(gm, 8) == lp) fight_tick(lp);
}

static void keeprange_attack(void *self, uint8_t *actor) { (void)self; fight_attack(actor); }
static void keeprange_stop(void *self) { (void)self; }

/* While W is held in a fight: lets go of it when close enough, and steps back when too close. */
static void keeprange_move(void *self, uint8_t *keys) {
    uint8_t *lp = local_player();
    float x, z;
    if (!lp || !g_fight.target || g_fight.since_attack > 40 || !keys_usable() || !(keys[0x11] & MOVE_FORWARD)) return;
    float far = flat_distance(lp, g_fight.target, &x, &z), keep = F32(self, KR_RANGE);
    if (far >= keep || far < 0.05f) return;
    keys[0x11] &= (uint8_t)~(MOVE_FORWARD | 0x01u);
    F32(keys, 0x28) = 0.0f;
    float *state = (float *)PTR(lp, OFF_STATE), *box = (float *)PTR(lp, OFF_BOX);
    if (!U8(self, KR_BACK) || far >= keep - 0.6f || !readable(box, 24)) return;
    typedef uint8_t (*ground_fn)(void *, float, float, float);
    if (has(lp, MC_ON_GROUND) && !CALL(ground_fn, RVA_GROUND_AHEAD)(lp, state[0] - x / far * 0.9f, box[1], state[2] - z / far * 0.9f)) return;
    keys[0x11] |= 0x40u;
    F32(keys, 0x28) = -1.0f;
}

/* ---- Juke ----------------------------------------------------------------------------------------------------------------- */

__attribute__((section(".data"))) static struct { float side; int left; } g_juke = {1.0f, 0};

static void juke_attack(void *self, uint8_t *actor) { (void)self; fight_attack(actor); }
static void juke_stop(void *self) { (void)self; g_juke.left = 0; }

static void juke_tick(void *self, void *gm) {
    fight_only(self, gm);
    if (g_juke.left > 0) { g_juke.left--; return; }
    g_juke.side = -g_juke.side;
    g_juke.left = 5 + (int)(dice() % 10u);                                    /* never the same rhythm */
}

static void juke_move(void *self, uint8_t *keys) {
    (void)self;
    uint8_t *lp = local_player();
    float x, z;
    if (!lp || !g_fight.target || g_fight.since_attack > 40 || !keys_usable() || !(keys[0x11] & MOVE_FORWARD)) return;
    if ((keys[0x11] & 0x80u) || (keys[0x12] & 0x01u) || flat_distance(lp, g_fight.target, &x, &z) > 6.0f) return;      /* you steer */
    float *state = (float *)PTR(lp, OFF_STATE), *turn = (float *)PTR(lp, OFF_ROTATION), *box = (float *)PTR(lp, OFF_BOX);
    if (!readable(turn, 8) || !readable(box, 24)) return;
    float yaw = turn[1] * 0.01745329f, s = sine(yaw), c = sine(yaw + 1.57079633f);
    typedef uint8_t (*ground_fn)(void *, float, float, float);
    if (has(lp, MC_ON_GROUND) && !CALL(ground_fn, RVA_GROUND_AHEAD)(lp, state[0] + c * g_juke.side * 0.9f, box[1], state[2] + s * g_juke.side * 0.9f)) {
        g_juke.side = -g_juke.side;                                           /* a drop on that side */
        return;
    }
    if (g_juke.side > 0.0f) keys[0x11] |= 0x80u;
    else keys[0x12] |= 0x01u;
    F32(keys, 0x24) = g_juke.side * 0.70710678f;
    F32(keys, 0x28) = 0.70710678f;
}

/* ---- HitTimer ------------------------------------------------------------------------------------------------------------- */

static struct { float ready; int show; } g_timer;

static void hittimer_stop(void *self) { (void)self; g_timer.show = 0; }
static void hittimer_attack(void *self, uint8_t *actor) { (void)self; fight_attack(actor); }

static void hittimer_tick(void *self, void *gm) {
    fight_only(self, gm);
    g_timer.show = local_player() && g_fight.target && g_fight.since_attack <= 60;
    if (!g_timer.show) return;
    int left = IMMUNE_TICKS - g_fight.since_hit, hurt = I32(g_fight.target, OFF_HURT);
    if (hurt > left && hurt <= IMMUNE_TICKS) left = hurt;                     /* someone else hit them */
    g_timer.ready = left <= 0 ? 1.0f : 1.0f - (float)left / (float)IMMUNE_TICKS;
}

static void hittimer_draw(void *self, void *ctx) {
    (void)self, (void)ctx;
    float w, h;
    if (!g_timer.show || !can_draw(&w, &h)) return;
    float x = w * 0.5f - 18.0f, y = h * 0.5f + 9.0f;
    draw_begin();
    card(x, y, x + 36.0f, y + 3.0f);
    rect(x, y, x + 36.0f * g_timer.ready, y + 3.0f, g_timer.ready >= 1.0f ? (Color){0.20f, 0.66f, 0.36f, 1.0f} : RED);
    draw_end();
}

/* ---- adding them to the client ------------------------------------------------------------------------------ */

NAME(autotool_name, "AutoTool")
NAME(refill_name, "Refill")
NAME(saver_name, "ToolSaver")
NAME(info_name, "BlockInfo")
NAME(alert_name, "PlayerAlert")
NAME(low_name, "LowHealth")
NAME(crit_name, "Criticals")
NAME(wtap_name, "WTap")
NAME(reset_name, "JumpReset")
NAME(strafe_name, "TargetStrafe")
NAME(crystal_name, "CrystalAura")
NAME(target_name, "TargetHUD")
NAME(weapon_name, "AutoWeapon")
NAME(keeprange_name, "KeepRange")
NAME(juke_name, "Juke")
NAME(hittimer_name, "HitTimer")
NAME(speed_name, "Speed")
NAME(longjump_name, "LongJump")
NAME(airstrafe_name, "AirStrafe")
NAME(fastfall_name, "FastFall")
NAME(parkour_name, "Parkour")
NAME(fastswim_name, "FastSwim")
NAME(camera_name, "CameraNoClip")

/* ---- CameraNoClip ------------------------------------------------------------------------------------
 * The game pulls the third-person camera in front of whatever is between it and your head, but never closer than a
 * smallest distance kept with each camera (0.25). With that set to the camera's own distance it stays where it is. */

#define CN_SHOW              0x60u
#define OFF_CI_MINECRAFT     0x1E0u
#define OFF_MC_REGISTRY      0x130u      /* the registry the cameras live in, + 0x30 */
#define MC_CAMERA_AVOID      0x4D1D154Du /* MinecraftCamera::CameraAvoidanceComponent, 0x40 bytes: +0x34 smallest distance */
#define MC_CAMERA_ORBIT      0x2F0FC33Fu /* MinecraftCamera::CameraOrbitComponent, 0x4C bytes: +0x30 its distance now */
#define MC_CAMERA_RENDER     0x119E772Bu /* the camera that is on the screen */
#define MC_CAMERA            0x4F6047C7u /* MinecraftCamera::CameraComponent, 0x128 bytes: +0x48 where it is */
#define CAMERA_NORMAL        0.25f

/* What can be seen is found by a search that begins where the camera is and spreads through open space; the game starts one
 * when you have moved 16 blocks or a block has changed. Inside a wall it would end at once, so then it begins at your head. */
#define OFF_LRP_ORIGIN       0x654u      /* LevelRendererPlayer: where the camera is */
#define OFF_SEARCH_FROM      0x1CCu      /* the search: the place it is about to begin at */
#define SEARCH_COPY          24
static struct { void **object, **before; void *table[SEARCH_COPY + 1]; uint32_t at; } g_search;
static float g_camera_head[3];
static volatile uint8_t g_camera_on, g_camera_blocked;        /* read on the game's drawing threads */
static int64_t g_camera_looked;
static struct { uint32_t id; float before, set; } g_cameras[16];
static int g_camera_count;
static uint8_t *g_camera_reg;
static int64_t g_camera_until;

static uint8_t *camera_registry(void) {
    uint8_t *ci = PTR(dll_base(), RVA_CLIENT_INSTANCE);
    uint8_t *mc = readable(ci, 0x680) ? PTR(ci, OFF_CI_MINECRAFT) : 0;
    uint8_t *owner = readable(mc, 0x140) ? PTR(mc, OFF_MC_REGISTRY) : 0;
    return readable(owner, 0xB0) ? owner + 0x30 : 0;
}

/* A camera's avoidance settings, if they look the way they should. */
static uint8_t *camera_avoid(uint8_t *reg, uint32_t id) {
    uint8_t *a = element(pool(reg, MC_CAMERA_AVOID), id, 0x40);
    if (!a || U64(a, 0x00) > U64(a, 0x08) || U64(a, 0x18) > U64(a, 0x20)) return 0;
    float smooth = F32(a, 0x30), low = F32(a, 0x34);
    return smooth >= 0.0f && smooth < 10000.0f && low >= 0.0f && low < 200.0f ? a : 0;
}

/* Stands in for the search's "begin": lets it, then moves the place. */
static uint64_t search_begin(uint8_t *self, uint64_t b, uint64_t c, uint64_t d) {
    typedef uint64_t (*begin_fn)(uint8_t *, uint64_t, uint64_t, uint64_t);
    uint64_t r = ((begin_fn)g_search.before[1])(self, b, c, d);
    if (!g_camera_on || !g_camera_blocked || !readable(self, OFF_SEARCH_FROM + 12)) return r;
    uint8_t *owner = PTR(self, 8);
    if (!readable(owner, OFF_LRP_ORIGIN + 12)) return r;
    for (uint32_t i = 0; i < 12; i += 4) if (U32(self, OFF_SEARCH_FROM + i) != U32(owner, OFF_LRP_ORIGIN + i)) return r;      /* not where it is kept */
    for (uint32_t i = 0; i < 3; i++) F32(self, OFF_SEARCH_FROM + 4 * i) = g_camera_head[i];
    return r;
}

static void search_leave(void) {
    if (g_search.object && readable(g_search.object, 8) && *g_search.object == (void *)(g_search.table + 1)) *g_search.object = g_search.before;
    g_search.object = 0;
}

/* Each frame, before the game decides about a search. The search belongs to the renderer and points back at it. */
__attribute__((used)) void camera_render(uint8_t *renderer) {
    if (!g_camera_on || !g_camera_blocked || !readable(renderer, 0xB00)) return;
    uint8_t *search = g_search.at ? PTR(renderer, g_search.at) : 0;
    if (!readable(search, 0x10) || PTR(search, 8) != renderer) {
        g_search.at = 0;
        for (uint32_t at = 0x900; at < 0xB00 && !g_search.at; at += 8) {
            search = PTR(renderer, at);
            if (readable(search, OFF_SEARCH_FROM + 12) && PTR(search, 8) == renderer) g_search.at = at;
        }
        if (!g_search.at) return;
    }
    void **object = (void **)search, **table = *object;
    if (table == g_search.table + 1) return;
    uint8_t *game = game_base();
    uint32_t image = U32(game, U32(game, 0x3C) + 0x50);
    if (!readable(table - 1, (SEARCH_COPY + 1) * 8) || (uint64_t)((uint8_t *)table - game) >= image || (uint64_t)((uint8_t *)table[1] - game) >= image) return;
    search_leave();
    g_search.before = table;
    for (int i = 0; i <= SEARCH_COPY; i++) g_search.table[i] = table[i - 1];
    g_search.table[2] = (void *)search_begin;
    g_search.object = object;
    *object = g_search.table + 1;
}

static void camera_stop(void *self) {                         /* everything back, as far as it is still ours */
    (void)self;
    g_camera_on = 0;
    search_leave();
    uint8_t *reg = g_camera_count ? camera_registry() : 0;
    for (int i = 0; reg && reg == g_camera_reg && i < g_camera_count; i++) {
        uint8_t *a = camera_avoid(reg, g_cameras[i].id);
        if (a && F32(a, 0x34) == g_cameras[i].set) F32(a, 0x34) = g_cameras[i].before;
    }
    g_camera_count = 0;
    g_camera_reg = 0;
    g_camera_until = 0;
    g_camera_blocked = 0;
}

static void camera_keep(uint8_t *reg) {
    uint8_t *avoid = pool(reg, MC_CAMERA_AVOID), *orbit = pool(reg, MC_CAMERA_ORBIT);
    if (!avoid || !orbit) return;
    uint32_t *id = (uint32_t *)PTR(avoid, 0x20), *end = (uint32_t *)PTR(avoid, 0x28);
    if (end <= id || end - id > 64 || !readable(id, (uint64_t)(end - id) * 4)) return;
    if (reg != g_camera_reg) { g_camera_reg = reg; g_camera_count = 0; }
    for (; id < end; id++) {
        if (*id >= 0xFFFC0000u) continue;                     /* a freed place */
        uint8_t *a = camera_avoid(reg, *id), *o = element(orbit, *id, 0x4C);
        float away = o ? F32(o, 0x30) : 0.0f;
        if (!a || !(away > 0.3f && away < 100.0f)) continue;
        int i = 0;
        while (i < g_camera_count && g_cameras[i].id != *id) i++;
        if (i == 16) continue;
        float low = F32(a, 0x34);
        if (i == g_camera_count) {
            g_cameras[g_camera_count++].id = *id;
            g_cameras[i].before = low < away * 0.9f ? low : CAMERA_NORMAL;       /* not what this client left there before */
        } else if (low != g_cameras[i].set) {
            g_cameras[i].before = low < away * 0.9f ? low : CAMERA_NORMAL;       /* the game set it afresh */
        }
        F32(a, 0x34) = g_cameras[i].set = away;               /* exactly: more would push the camera further out */
    }
}

/* Is there a block between your head and the camera, or around the camera? */
static int camera_behind(uint8_t *lp, uint8_t *reg) {
    uint8_t *shown = pool(reg, MC_CAMERA_RENDER);
    uint32_t *id = shown ? (uint32_t *)PTR(shown, 0x20) : 0, *end = shown ? (uint32_t *)PTR(shown, 0x28) : 0;
    if (end <= id || end - id > 64 || !readable(end - 1, 4)) return 0;
    uint8_t *camera = element(pool(reg, MC_CAMERA), end[-1], 0x128);
    float *head = (float *)PTR(lp, OFF_STATE);
    Blocks b;
    if (!camera || !readable(head, 12) || !blocks_open(lp, &b)) return 0;
    float *eye = (float *)(camera + 0x48), d[3] = {eye[0] - head[0], eye[1] - head[1], eye[2] - head[2]};
    float far = root(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(far > 0.8f && far < 100.0f)) return 0;              /* first person */
    int steps = (int)(far * 3.0f) + 1, last[3] = {0, 0, 0};
    if (steps > 48) steps = 48;
    for (int i = 1; i <= steps; i++) {
        float t = (float)i / (float)steps;
        int at[3] = {down(head[0] + d[0] * t), down(head[1] + d[1] * t), down(head[2] + d[2] * t)};
        if (i > 1 && at[0] == last[0] && at[1] == last[1] && at[2] == last[2]) continue;
        last[0] = at[0]; last[1] = at[1]; last[2] = at[2];
        if (!empty_at(&b, at[0], at[1], at[2])) return 1;
    }
    return 0;
}

static void camera_draw(void *self, void *ctx) {              /* every frame, and also every tick */
    (void)ctx;
    uint8_t *lp = local_player(), *reg = lp ? camera_registry() : 0;
    if (!reg) { g_camera_blocked = 0; return; }
    camera_keep(reg);
    int64_t now = now_ms();
    float *head = (float *)PTR(lp, OFF_STATE);
    if (now - g_camera_looked >= 50 || now < g_camera_looked) {              /* twenty times a second is plenty */
        g_camera_looked = now;
        if (U8(self, CN_SHOW) && camera_behind(lp, reg)) g_camera_until = now + 300;
    }
    if (readable(head, 12)) for (int i = 0; i < 3; i++) g_camera_head[i] = head[i];
    g_camera_blocked = U8(self, CN_SHOW) && now < g_camera_until;
    g_camera_on = 1;
}

enum { AUTOTOOL, REFILL, SAVER, INFO, ALERT, LOW, CRIT, WTAP, RESET, STRAFE, CRYSTAL, TARGET,
       WEAPON, KEEPRANGE, JUKE, HITTIMER, SPEED, LONGJUMP, AIRSTRAFE, FASTFALL, PARKOUR, FASTSWIM, CAMERA, COUNT };
static uint8_t g_added;
#include "yorune_adding_26_71.h"


void extras_register(void *manager) {
    typedef void (*others_fn)(void *);
    CALL(others_fn, RVA_REGISTER_OTHERS)(manager);
    if (!manager || g_added) return;
    g_added = 1;
    autotool_stop(0);
    uint8_t *m;
    if ((m = add_module(manager, AUTOTOOL, 3, "AutoTool", "Best tool", autotool_name, (void *)autotool_tick, (void *)autotool_stop, 0))) {
        add_bool(m, AT_SWAP_BACK, "SwapBack", "Restore slot", 1);
        add_bool(m, AT_SAVE, "SaveTools", "Skip worn tools", 1);
        add_float(m, AT_KEEP, "KeepUses", "Uses to keep", 3.0f, 1.0f, 50.0f);
    }
    add_module(manager, REFILL, 3, "Refill", "Next same stack", refill_name, (void *)refill_tick, (void *)refill_stop, 0);
    if ((m = add_module(manager, SAVER, 3, "ToolSaver", "Stops breaking", saver_name, (void *)saver_tick, (void *)saver_stop, 0))) {
        add_bool(m, TS_SWAP, "PutAway", "Swap at the end", 1);
        add_float(m, TS_WARN, "WarnAt", "Uses left", 20.0f, 1.0f, 200.0f);
        add_float(m, TS_KEEP, "KeepUses", "Uses to keep", 2.0f, 1.0f, 20.0f);
    }
    if ((m = add_module(manager, INFO, 1, "BlockInfo", "Name what I see", info_name, (void *)info_tick, (void *)info_stop, (void *)info_draw))) {
        add_bool(m, BI_ID, "ShowId", "minecraft: name", 1);
        add_bool(m, BI_PROGRESS, "Progress", "Breaking bar", 1);
        add_bool(m, BI_ENTITIES, "Entities", "Players, mobs", 1);
    }
    if ((m = add_module(manager, ALERT, 5, "PlayerAlert", "Players nearby", alert_name, (void *)alert_tick, (void *)alert_stop, (void *)alert_draw))) {
        add_bool(m, PA_LIST, "List", "Show who", 1);
        add_bool(m, PA_POPUP, "Popup", "Tell me once", 1);
        add_float(m, PA_RANGE, "Range", "Blocks", 32.0f, 5.0f, 100.0f);
    }
    if ((m = add_module(manager, LOW, 1, "LowHealth", "Health warning", low_name, (void *)low_tick, (void *)low_stop, (void *)low_draw))) {
        add_bool(m, LH_BORDER, "Border", "Red edges", 1);
        add_bool(m, LH_POPUP, "Popup", "Tell me once", 1);
        add_float(m, LH_BELOW, "Below", "Health points", 6.0f, 1.0f, 19.0f);
    }
    if ((m = add_module(manager, CRIT, 0, "Criticals", "Falling hits", crit_name, (void *)crit_tick, (void *)crit_stop, 0))) {
        listen(CRIT, (void *)crit_attack, (void *)crit_move);
        add_bool(m, CR_MINI, "MiniHop", "Tiny hops", 0);
    }
    if ((m = add_module(manager, WTAP, 0, "WTap", "More knockback", wtap_name, (void *)wtap_tick, (void *)wtap_stop, 0))) {
        listen(WTAP, (void *)wtap_attack, (void *)wtap_move);
        add_float(m, WT_TICKS, "Ticks", "How long", 2.0f, 1.0f, 5.0f);
    }
    if ((m = add_module(manager, RESET, 0, "JumpReset", "Jump when hit", reset_name, (void *)reset_tick, (void *)reset_stop, 0))) {
        listen(RESET, 0, (void *)reset_move);
        add_float(m, JR_CHANCE, "Chance", "Percent", 100.0f, 1.0f, 100.0f);
    }
    if ((m = add_module(manager, STRAFE, 0, "TargetStrafe", "Circle target", strafe_name, (void *)strafe_tick, (void *)strafe_stop, 0))) {
        listen(STRAFE, (void *)strafe_attack, (void *)strafe_move);
        add_bool(m, TS2_JUMP, "Jump", "Hop around", 0);
        add_float(m, TS2_KEEP, "Distance", "Blocks", 2.6f, 1.0f, 5.0f);
    }
    if ((m = add_module(manager, CRYSTAL, 0, "CrystalAura", "End crystals", crystal_name, (void *)crystal_tick, (void *)crystal_stop, 0))) {
        add_bool(m, CA_PLACE, "Place", "Place crystals", 1);
        add_bool(m, CA_BREAK, "Break", "Blow them up", 1);
        add_bool(m, CA_SWITCH, "Switch", "From hotbar", 1);
        add_float(m, CA_MIN, "MinDamage", "To them", 6.0f, 1.0f, 36.0f);
        add_float(m, CA_MAX_SELF, "MaxSelf", "To you", 10.0f, 0.0f, 36.0f);
        add_float(m, CA_DELAY, "Delay", "Ticks between", 2.0f, 0.0f, 20.0f);
    }
    if ((m = add_module(manager, TARGET, 1, "TargetHUD", "Target's health", target_name, (void *)target_tick, (void *)target_stop, (void *)target_draw)))
        listen(TARGET, (void *)target_attack, 0);
    if ((m = add_module(manager, WEAPON, 0, "AutoWeapon", "Best weapon", weapon_name, (void *)weapon_tick, (void *)weapon_stop, 0))) {
        listen(WEAPON, (void *)weapon_attack, 0);
        add_bool(m, AW_BACK, "SwapBack", "Restore slot", 1);
        add_bool(m, AW_AIM, "OnAim", "Before you hit", 0);
    }
    if ((m = add_module(manager, KEEPRANGE, 0, "KeepRange", "Not too close", keeprange_name, (void *)fight_only, (void *)keeprange_stop, 0))) {
        listen(KEEPRANGE, (void *)keeprange_attack, (void *)keeprange_move);
        add_bool(m, KR_BACK, "StepBack", "When too close", 1);
        add_float(m, KR_RANGE, "Distance", "Blocks", 2.6f, 1.0f, 5.0f);
    }
    if ((m = add_module(manager, JUKE, 0, "Juke", "Hard to hit", juke_name, (void *)juke_tick, (void *)juke_stop, 0)))
        listen(JUKE, (void *)juke_attack, (void *)juke_move);
    if ((m = add_module(manager, HITTIMER, 1, "HitTimer", "When to hit", hittimer_name, (void *)hittimer_tick, (void *)hittimer_stop, (void *)hittimer_draw)))
        listen(HITTIMER, (void *)hittimer_attack, 0);
    if ((m = add_module(manager, SPEED, 2, "Speed", "Run faster", speed_name, (void *)speed_tick, (void *)wish_stop, 0))) {
        listen(SPEED, 0, (void *)wish_move);
        add_bool(m, SP_AIR, "InAir", "While jumping", 1);
        add_float(m, SP_SPEED, "Speed", "Blocks a second", 8.0f, 5.0f, 30.0f);
    }
    if ((m = add_module(manager, LONGJUMP, 2, "LongJump", "Jump further", longjump_name, (void *)longjump_tick, (void *)longjump_stop, 0))) {
        listen(LONGJUMP, 0, (void *)wish_move);
        add_float(m, LJ_POWER, "Power", "Push", 0.8f, 0.3f, 3.0f);
    }
    if ((m = add_module(manager, AIRSTRAFE, 2, "AirStrafe", "Steer in air", airstrafe_name, (void *)airstrafe_tick, (void *)wish_stop, 0))) {
        listen(AIRSTRAFE, 0, (void *)wish_move);
        add_float(m, AS_CONTROL, "Control", "Percent", 100.0f, 5.0f, 100.0f);
    }
    if ((m = add_module(manager, FASTFALL, 2, "FastFall", "Drop quickly", fastfall_name, (void *)fastfall_tick, (void *)fastfall_stop, 0))) {
        add_bool(m, FF_JUMPS, "Jumps", "After jumps too", 0);
        add_float(m, FF_SPEED, "Speed", "Blocks a tick", 1.0f, 0.2f, 3.0f);
        add_float(m, FF_DROP, "MaxDrop", "Blocks", 4.0f, 1.0f, 30.0f);
    }
    if ((m = add_module(manager, PARKOUR, 2, "Parkour", "Jump at edges", parkour_name, (void *)parkour_tick, (void *)wish_stop, 0)))
        listen(PARKOUR, 0, (void *)parkour_move);
    if ((m = add_module(manager, FASTSWIM, 2, "FastSwim", "Swim faster", fastswim_name, (void *)fastswim_tick, (void *)wish_stop, 0))) {
        listen(FASTSWIM, 0, (void *)wish_move);
        add_float(m, FS_SPEED, "Speed", "Blocks a second", 7.0f, 2.0f, 20.0f);
    }
    if ((m = add_module(manager, CAMERA, 1, "CameraNoClip", "Through walls", camera_name, (void *)camera_draw, (void *)camera_stop, (void *)camera_draw)))
        add_bool(m, CN_SHOW, "ShowBehind", "No missing bits", 1);
}
