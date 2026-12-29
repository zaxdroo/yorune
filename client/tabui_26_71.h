/*
 * The Tab UI: a small menu at the top left of the screen, used with the arrow keys while you play.
 * Categories -> modules -> settings, with key names, switches, sliders, descriptions and hints.
 *
 * Included by clickgui_sidebar_26_71.c, whose drawing it shares. It stands in for the client's old one and is
 * switched on and off with the HUD module's "TabGui" setting, as before.
 * Keys come from the keyboard hook and only wait in a list: everything happens while drawing.
 */
#define TU_CATS          7
#define TU_HOLD_MS       320      /* right arrow: shorter = on/off, longer = settings */
#define TU_REPEAT_MS     340
#define TU_LONGEST_MS    6000     /* a key whose release never arrived (the window lost the focus) */
#define TU_SLEEP_MS      25000    /* not used for this long: she falls asleep */
#define TU_MOST_SETTINGS 40
#define TU_HUD_ROWS      0xA8u    /* the number in cgui_entry_table that says how far down the FPS box starts */
enum { TU_LEFT, TU_UP, TU_RIGHT, TU_DOWN };

static volatile uint8_t  g_tu_keys[16];
static volatile uint32_t g_tu_put, g_tu_got;
static volatile int64_t  g_tu_seen;       /* when it was last on the screen */

static struct {
    int8_t   level;                       /* -1 not in use, 0 categories, 1 modules, 2 settings */
    uint8_t  edit, held, spent;           /* edit: left and right change the number; held: key + 1; spent: that press is dealt with */
    int      cat, module[TU_CATS], setting;
    int64_t  held_at, repeat_at, used_at, ms;
    void    *mod;                         /* whose settings are shown */
    float    bar[3], open[3], scroll[3], goal[3];   /* goal: where scroll is going; always the start of a row */
    float    flash;                       /* right after switching something */
} g_tu = { .level = -1 };

/* ---- keys ------------------------------------------------------------------------------------------ */

/* Replaces the old Tab GUI's key function; runs in the keyboard hook. */
void cgui_tab_key(int vk, uint8_t is_down) {
    uint8_t *base = get_dll_base();
    if (vk < 0x25 || vk > 0x28) return;
    int64_t now = get_now_ms(base);
    if (g_tu_seen == 0 || now - g_tu_seen > 400) return;                 /* not on the screen */
    uint32_t put = g_tu_put;
    if (put - g_tu_got >= sizeof(g_tu_keys)) return;
    g_tu_keys[put % sizeof(g_tu_keys)] = (uint8_t)((vk - 0x25) | (is_down ? 0x80 : 0));
    __atomic_store_n(&g_tu_put, put + 1u, __ATOMIC_RELEASE);
}

/* ---- modules and settings --------------------------------------------------------------------------- */

static int tu_modules(int cat, int *out, int *on) {
    int n = 0;
    *on = 0;
    for (int i = 0; i < g_ui.mod_count; i++) {
        if (g_ui.mods[i].cat != cat) continue;
        if (mod_is_enabled(g_ui.mods[i].mod)) (*on)++;
        out[n++] = i;
    }
    return n;
}

/* The settings that can be shown. Row 0 is the module's own switch and has no entry. */
static int tu_settings(uint8_t *base, void *mod, uint8_t **out) {
    int n = 0;
    out[n++] = (uint8_t *)0;
    uint8_t **beg = *(uint8_t ***)((uint8_t *)mod + 0x48u), **end = *(uint8_t ***)((uint8_t *)mod + 0x50u);
    if (!beg || end <= beg) return n;
    for (uint8_t **at = beg; at < end && at < beg + 64 && n < TU_MOST_SETTINGS; at++) {
        uint8_t *e = *at;
        if (!e) continue;
        const char *name = std_str_cstr((const MsvcStdString *)e);
        if (str_eq_ci(name, "enabled") || str_eq_ci(name, "keybind") || !setting_should_show(base, e)) continue;
        uint32_t kind = *(uint32_t *)(e + 0x40u);
        void *value = *(void **)(e + 0x48u);
        if (!value) continue;
        if (kind == VT_FLOAT || kind == VT_INT) {
            if (!*(void **)(e + 0x58u) || !*(void **)(e + 0x60u)) continue;
        } else if (kind == VT_ENUM) {
            if (!*(void **)(e + 0x68u)) continue;
        } else if (kind != VT_BOOL) continue;
        out[n++] = e;
    }
    return n;
}

static int tu_is_number(uint8_t *e) {
    uint32_t kind = e ? *(uint32_t *)(e + 0x40u) : VT_BOOL;
    return kind == VT_FLOAT || kind == VT_INT;
}

static uint8_t *tu_choice(uint8_t *e, int i, int *count) {
    uint8_t *list = *(uint8_t **)(e + 0x68u), *beg = *(uint8_t **)(list + 0x08u), *end = *(uint8_t **)(list + 0x10u);
    *count = beg && end > beg ? i_clamp((int)((end - beg) / 0x70), 0, 64) : 0;
    return i >= 0 && i < *count ? beg + (uint64_t)i * 0x70u : (uint8_t *)0;
}

static void tu_change(uint8_t *base, void *mod, uint8_t *e, int dir) {
    if (!e) { mod_toggle(mod); return; }
    uint32_t kind = *(uint32_t *)(e + 0x40u);
    if (kind == VT_BOOL) {
        uint8_t *v = *(uint8_t **)(e + 0x48u);
        *v = *v ? 0u : 1u;
    } else if (kind == VT_ENUM) {
        int32_t *v = *(int32_t **)(e + 0x48u);
        int count, at = *v;
        tu_choice(e, 0, &count);
        for (int k = 0; k < count; k++) {                                 /* the next one that is offered */
            at = (at + dir + count) % count;
            uint8_t *c = tu_choice(e, at, &count);
            if (c && enum_entry_should_show(base, c)) { *v = at; break; }
        }
    } else if (kind == VT_INT) {
        int32_t *v = *(int32_t **)(e + 0x48u), low = **(int32_t **)(e + 0x58u), high = **(int32_t **)(e + 0x60u);
        if (high <= low) return;
        int64_t step = ((int64_t)high - low) / 60;
        int64_t to = (int64_t)*v + dir * (step > 1 ? step : 1);
        *v = (int32_t)(to < low ? low : (to > high ? high : to));
    } else {
        float *v = *(float **)(e + 0x48u), low = **(float **)(e + 0x58u), high = **(float **)(e + 0x60u);
        static const float steps[] = { 0.01f, 0.05f, 0.1f, 0.25f, 0.5f, 1.0f, 5.0f, 10.0f, 50.0f, 100.0f };
        if (!(high > low)) return;
        float step = (high - low) / 60.0f;
        for (int i = 0; i < 10; i++)
            if (steps[i] * 60.0f >= high - low) { step = steps[i]; break; }
        float at = f_clamp(*v, low, high) / step;
        if (at < 1.0e6f && at > -1.0e6f) at = (float)i_round(at);         /* onto the round numbers */
        *v = f_clamp((at + (float)dir) * step, low, high);
    }
}

/* ---- what the keys do ------------------------------------------------------------------------------- */

static int tu_wrap(int i, int n) { return n <= 0 ? 0 : (i < 0 ? n - 1 : (i >= n ? 0 : i)); }

static void tu_enter(int level) {                                         /* the new list starts at its top, the bar right there */
    g_tu.level = (int8_t)level;
    g_tu.edit = 0;
    if (level == 2) { g_tu.setting = 0; g_tu.bar[2] = 0.0f; g_tu.scroll[2] = g_tu.goal[2] = 0.0f; g_tu.open[2] = 0.0f; }
}

static void tu_press(uint8_t *base, int key, int repeat, const int *mods, int nmods) {
    int step = key == TU_UP ? -1 : 1;
    uint8_t updown = key == TU_UP || key == TU_DOWN;
    if (g_tu.level < 0) {
        if (!repeat && key != TU_LEFT) { g_tu.level = 0; g_tu.spent = 1; }
    } else if (g_tu.level == 0) {
        if (updown) g_tu.cat = tu_wrap(g_tu.cat + step, TU_CATS);
        else if (repeat) return;
        else if (key == TU_LEFT) g_tu.level = -1;
        else if (nmods) { tu_enter(1); g_tu.spent = 1; }
    } else if (g_tu.level == 1) {
        int *at = &g_tu.module[g_tu.cat];
        if (updown) *at = tu_wrap(*at + step, nmods);
        else if (key == TU_LEFT && !repeat) g_tu.level = 0;               /* right is decided when it is let go, or after a while */
    } else {
        uint8_t *all[TU_MOST_SETTINGS];
        int n = tu_settings(base, g_tu.mod, all);
        g_tu.setting = i_clamp(g_tu.setting, 0, n - 1);
        uint8_t *e = all[g_tu.setting];
        if (updown) { g_tu.edit = 0; g_tu.setting = tu_wrap(g_tu.setting + step, n); }
        else if (g_tu.edit) tu_change(base, g_tu.mod, e, key == TU_LEFT ? -1 : 1);
        else if (repeat) return;
        else if (key == TU_LEFT) g_tu.level = 1;
        else if (tu_is_number(e)) { g_tu.edit = 1; g_tu.spent = 1; }
        else { tu_change(base, g_tu.mod, e, 1); g_tu.flash = 1.0f; }
    }
    (void)mods;
}

static void tu_keys(uint8_t *base, int64_t now, uint8_t usable, const int *mods, int nmods) {
    void *chosen = nmods ? g_ui.mods[mods[i_clamp(g_tu.module[g_tu.cat], 0, nmods - 1)]].mod : (void *)0;
    uint32_t put = __atomic_load_n(&g_tu_put, __ATOMIC_ACQUIRE);
    if (!usable) { g_tu_got = put; g_tu.level = -1; g_tu.edit = 0; g_tu.held = 0; return; }
    if (g_tu_got != put) {                                                /* one a frame, so each sees the list it was meant for */
        uint8_t k = g_tu_keys[g_tu_got % sizeof(g_tu_keys)];
        g_tu_got = g_tu_got + 1u;
        int key = k & 3;
        g_tu.used_at = now;
        if (k & 0x80) {
            g_tu.held = (uint8_t)(key + 1); g_tu.held_at = now; g_tu.repeat_at = now + TU_REPEAT_MS; g_tu.spent = 0;
            tu_press(base, key, 0, mods, nmods);
        } else if (g_tu.held == key + 1) {
            if (key == TU_RIGHT && g_tu.level == 1 && !g_tu.spent && chosen) { mod_toggle(chosen); g_tu.flash = 1.0f; }
            g_tu.held = 0;
        }
        return;
    }
    if (!g_tu.held) return;
    if (now - g_tu.held_at > TU_LONGEST_MS) { g_tu.held = 0; return; }
    if (g_tu.level == 1 && g_tu.held == TU_RIGHT + 1) {
        if (!g_tu.spent && chosen && now - g_tu.held_at >= TU_HOLD_MS) { g_tu.mod = chosen; tu_enter(2); g_tu.spent = 1; }
        return;
    }
    if (now >= g_tu.repeat_at && !(g_tu.spent && g_tu.held == TU_RIGHT + 1 && !g_tu.edit)) {
        int quick = g_tu.edit && now - g_tu.held_at > 1500;
        g_tu.repeat_at = now + (g_tu.edit ? (quick ? 22 : 55) : 85);
        g_tu.used_at = now;
        tu_press(base, g_tu.held - 1, 1, mods, nmods);
    }
}

/* ---- drawing ---------------------------------------------------------------------------------------- */

static float tu_near(float now, float to, float speed) {
    if (!g_cfg.animations) return to;
    now = f_lerp(now, to, f_min(1.0f, g_ui.dt * speed));
    return (now - to < 0.004f && to - now < 0.004f) ? to : now;
}

static void tu_box(float x0, float y0, float x1, float y1, float s, float a) {
    if (g_ui.is_ink) dr_round_rect(x0 + 1.2f * s, y0 + 1.8f * s, x1 + 1.2f * s, y1 + 1.8f * s, 4.5f * s, c_ink(0.85f * a));
    dr_panel(x0, y0, x1, y1, f_min(g_ui.corner_r, 4.5f * s), g_ui.c_bg, g_ui.is_ink, 0, a);
}

/* The chosen row. front: the keys act on this list; otherwise it only shows where you came from. */
static void tu_bar(float x0, float y0, float x1, float y1, float s, uint8_t front, float a) {
    if (a <= 0.01f) return;
    float r = f_min(g_ui.card_r, 3.0f * s);
    if (g_ui.is_ink) dr_ink_box(x0, y0, x1, y1, r, 0.8f, front ? g_ui.c_accent : g_ui.c_card_hover, c_ink(front ? 1.0f : 0.45f), a);
    else {
        dr_panel(x0, y0, x1, y1, r, front ? c_lerp(g_ui.c_card, g_ui.c_accent, 0.42f) : g_ui.c_card_hover, front, 0, a);
        if (front) dr_rect(x0 + 1.0f, y0 + 1.6f * s, x0 + 2.4f, y1 - 1.6f * s, c_alpha(g_ui.c_accent, a));
    }
}

static void tu_text(float x, float mid, const char *s, color4 c, float sz, float a) {
    dr_text(x, mid - dr_font_h(sz) * 0.5f, s, c_alpha(c, c.a * a), sz, 0);
}

/* A small rounded tag; right edge at x1. Returns its left edge. */
static float tu_tag(float x1, float mid, const char *s, float sz, float scale, color4 fill, color4 word, float a) {
    float w = f_max(dr_text_w(s, sz) + 5.0f * scale, 8.0f * scale), h = 3.7f * scale;
    dr_round_rect(x1 - w, mid - h, x1, mid + h, g_ui.is_mc ? 0.0f : 2.4f * scale, c_alpha(fill, fill.a * a));
    tu_text(x1 - w + (w - dr_text_w(s, sz)) * 0.5f, mid, s, word, sz, a);
    return x1 - w;
}

static void tu_scrollbar(float x, float y0, float y1, float seen, float all, float at, float s, float a) {
    if (all <= seen + 0.5f) return;
    float h = f_max(8.0f * s, (y1 - y0) * seen / all), y = y0 + (y1 - y0 - h) * f_clamp(at / (all - seen), 0.0f, 1.0f);
    dr_rect(x, y0, x + 1.2f * s, y1, c_alpha(g_ui.c_divider, g_ui.c_divider.a * a));
    dr_rect(x, y, x + 1.2f * s, y + h, c_alpha(g_ui.is_ink ? c_ink(1.0f) : g_ui.c_accent, a));
}

/* Hints: keys to press, drawn as little keys, and what they do. Breaks into lines; measures only when a < 0. */
typedef struct { const char *keys, *word; } Hint;                          /* keys: L U R D, H = hold */

static void tu_arrow(float cx, float cy, float r, char way, color4 c) {
    float x = way == 'L' ? -1.0f : (way == 'R' ? 1.0f : 0.0f), y = way == 'U' ? -1.0f : (way == 'D' ? 1.0f : 0.0f);
    float tx = cx + x * r, ty = cy + y * r, bx = cx - x * r * 0.7f, by = cy - y * r * 0.7f;
    float ax = bx - y * r, ay = by + x * r, dx = bx + y * r, dy = by - x * r;
    if ((ax - tx) * (dy - ty) - (ay - ty) * (dx - tx) < 0.0f) dr_tri(tx, ty, ax, ay, dx, dy, c);
    else dr_tri(tx, ty, dx, dy, ax, ay, c);
}

static float tu_hints(const Hint *h, int n, float x0, float y, float x1, float s, float a) {
    float x = x0, sz = 0.62f * s, k = 7.0f * s, line = 9.4f * s;
    for (int i = 0; i < n; i++) {
        const char *word = tr(h[i].word), *hold = tr("Hold");
        float w = 0.0f;
        for (const char *c = h[i].keys; *c; c++) w += *c == 'H' ? dr_text_w(hold, sz) + 2.0f * s : k + 1.0f * s;
        w += 1.6f * s + dr_text_w(word, sz) + 6.0f * s;
        if (x > x0 && x + w - 6.0f * s > x1) { x = x0; y += line; }
        if (a >= 0.0f) {
            float at = x, mid = y + line * 0.5f;
            for (const char *c = h[i].keys; *c; c++) {
                if (*c == 'H') { tu_text(at, mid, hold, g_ui.c_text_muted, sz, a); at += dr_text_w(hold, sz) + 2.0f * s; continue; }
                color4 key = g_ui.is_ink ? c_ink(1.0f) : g_ui.c_surface, sign = g_ui.is_ink ? c_paper(1.0f) : g_ui.c_text;
                dr_round_rect(at, mid - k * 0.5f, at + k, mid + k * 0.5f, g_ui.is_mc ? 0.0f : 1.8f * s, c_alpha(key, a));
                tu_arrow(at + k * 0.5f, mid, 1.9f * s, *c, c_alpha(sign, a));
                at += k + 1.0f * s;
            }
            tu_text(at + 1.6f * s, mid, word, g_ui.c_text_dim, sz, a);
        }
        x += w;
    }
    return y + line;
}

/* The card under a list: what the chosen thing does, then the keys. */
static void tu_card(float x, float y, float w, const char *about, const Hint *h, int n, float s, float a) {
    float pad = 4.0f * s, sz = 0.68f * s, line = 7.6f * s, x1 = x + w, end = y + pad - 1.0f * s;
    char words[3][96];
    int lines = 0;
    for (const char *p = about; p && *p && lines < 3; lines++) p = hud_wrap(p, words[lines], sizeof(words[0]), w - pad * 2.0f, sz);
    end += (float)lines * line + (lines ? 2.4f * s : 0.0f);
    float bottom = tu_hints(h, n, x + pad, end, x1 - pad, s, -1.0f) + 2.6f * s;
    if (bottom > g_ui.win_sh - 3.0f) return;                               /* no room for it on this screen */
    tu_box(x, y, x1, bottom, s, a);
    for (int i = 0; i < lines; i++) tu_text(x + pad, y + pad - 1.0f * s + ((float)i + 0.5f) * line, words[i], g_ui.c_text_dim, sz, a);
    if (lines) dr_rect(x + pad, end - 1.4f * s, x1 - pad, end - 0.7f * s, c_alpha(g_ui.c_divider, g_ui.c_divider.a * a));
    tu_hints(h, n, x + pad, end, x1 - pad, s, a);
}

/* She lies on top of the panel, and sleeps when nobody uses it. */
static void tu_girl(float x, float bottom, float w, int64_t now, float s) {
    uint8_t asleep = g_tu.level < 0 && now - g_tu.used_at > TU_SLEEP_MS;
    if (!asleep) {
        float k = w / ART_LOUNGE_W;
        DR_ART(lounge, ART_LOUNGE_SHAPES, x, bottom - ART_LOUNGE_H * k, k, 1.0f);
        return;
    }
    float k = w / ART_NAP_W, top = bottom - ART_NAP_H * k;
    DR_ART(nap, ART_NAP_SHAPES, x, top, k, 1.0f);
    for (int i = 0; i < 3; i++) {                                          /* z z z */
        float t = g_cfg.animations ? (float)((now + i * 1000) % 3000) / 3000.0f : 0.25f + 0.25f * (float)i;
        float a = f_min(1.0f, f_min(t * 5.0f, (1.0f - t) * 2.5f)), sz = (0.55f + 0.40f * t) * s;
        float zx = x + w * 0.50f + t * 13.0f * s + f_sin(t * 9.0f) * 1.4f * s, zy = f_max(1.0f, top + 7.0f * s - t * 9.0f * s);
        dr_text(zx + 0.5f, zy + 0.6f, "z", c_ink(0.8f * a), sz, 0);
        dr_text(zx, zy, "z", c_paper(a), sz, 0);
    }
}

/* Which part of a list to show: the chosen row and, when there is one, the row before and after it.
 * start: where each row begins, and where the last one ends. */
static void tu_view(int level, const float *start, int n, int chosen, float seen) {
    float *to = &g_tu.goal[level], first = start[chosen > 0 ? chosen - 1 : 0], last = start[chosen + 2 <= n ? chosen + 2 : n];
    if (*to > first) *to = first;
    if (*to + seen < last - 0.1f) *to = last - seen;
    if (*to > start[n] - seen) *to = start[n] - seen;
    if (*to < 0.1f) *to = 0.0f;
    for (int i = 0; i < n; i++)
        if (start[i] >= *to - 0.1f) { *to = start[i]; break; }
    if (*to > start[chosen]) *to = start[chosen];
    g_tu.scroll[level] = tu_near(g_tu.scroll[level], *to, 16.0f);
}

static void tu_switch(float x, float mid, float s, uint8_t is_on, float grow, float a) {
    float w = 12.0f * s + grow * 2.0f, h = 6.4f * s + grow;
    x -= grow;
    if (!g_ui.is_mc) { draw_switch_widget(x, mid - h * 0.5f, w, h, is_on, 0, a); return; }
    dr_rect(x, mid - h * 0.5f, x + w, mid + h * 0.5f, c_rgba(0.0f, 0.0f, 0.0f, 0.9f * a));       /* its bevels are too much at this size */
    dr_rect(x + 0.8f * s, mid - h * 0.5f + 0.8f * s, x + w - 0.8f * s, mid + h * 0.5f - 0.8f * s, is_on ? c_alpha(g_ui.c_accent, 0.85f * a) : c_rgba(0.24f, 0.24f, 0.27f, a));
    float k = is_on ? x + w - 5.6f * s : x + 0.8f * s;
    dr_rect(k, mid - h * 0.5f + 0.8f * s, k + 4.8f * s, mid + h * 0.5f - 0.8f * s, is_on ? c_rgba(1.0f, 1.0f, 1.0f, a) : c_rgba(0.62f, 0.64f, 0.68f, a));
}

static float tu_title(float x, float y, float w, int icon, const char *name, const char *right, float s, float a) {
    float h = 11.5f * s, mid = y + h * 0.5f, at = x + 4.0f * s, tsz = 0.62f * s;
    if (icon >= 0) { dr_tab_icon(icon, at + 3.4f * s, mid, 3.6f * s, c_alpha(g_ui.c_accent2, a)); at += 10.0f * s; }
    float rw = right[0] ? dr_text_w(right, tsz) + 5.0f * s : 0.0f;
    if (rw > 0.0f) tu_tag(x + w - 3.0f * s, mid, right, tsz, s, g_ui.is_ink ? c_ink(1.0f) : g_ui.c_surface, g_ui.is_ink ? c_paper(1.0f) : g_ui.c_text, a);
    float room = x + w - 6.0f * s - rw - at, sz = fit_sz(name, room, 0.78f * s);
    dr_text_clipped(at, mid - dr_font_h(sz) * 0.5f, room, name, c_alpha(g_ui.c_text, a), sz);
    dr_rect(x + 2.0f * s, y + h - 0.6f * s, x + w - 2.0f * s, y + h, c_alpha(g_ui.is_ink ? c_ink(0.55f) : g_ui.c_divider, a * (g_ui.is_ink ? 0.55f : g_ui.c_divider.a)));
    return y + h + 1.6f * s;
}

static void tu_value(uint8_t *e, char *out, int cap) {
    uint32_t kind = *(uint32_t *)(e + 0x40u);
    out[0] = '\0';
    if (kind == VT_FLOAT) fmt_float2(out, 0, (uint64_t)cap, **(float **)(e + 0x48u));
    else if (kind == VT_INT) fmt_int(out, 0, (uint64_t)cap, **(int32_t **)(e + 0x48u));
    else if (kind == VT_ENUM) {
        int count;
        uint8_t *c = tu_choice(e, **(int32_t **)(e + 0x48u), &count);
        str_copy(out, (uint64_t)cap, c ? std_str_cstr((const MsvcStdString *)c) : "?");
        if (out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 32);
    }
}

#define TU_EASE(t) ((t) * (2.0f - (t)))

/* Replaces the old Tab GUI's drawing. Called while playing, when the HUD's TabGui setting is on. */
void cgui_tab_render(void) {
    uint8_t *base = get_dll_base();
    int64_t now = get_now_ms(base);
    if (*(uint8_t *)(base + RVA_MODMGR_INIT) != 1u || !hud_begin_ex(base, now, 0) || g_title_on || g_title_screen_on) return;
    typedef uint8_t (*flag_fn)(void);
    uint8_t usable = ((flag_fn)(base + RVA_CAN_USE_MOVE_KEYS))();
    if (g_tu_seen == 0 || now - g_tu_seen > 400) { g_tu_got = g_tu_put; g_tu.held = 0; g_tu.level = -1; }
    if (g_tu.used_at == 0) g_tu.used_at = now;
    g_tu_seen = now;
    float old_dt = g_ui.dt;
    g_ui.dt = hud_dt(&g_tu.ms, now);
    collect_all_modules(base);

    uint8_t *hud = *(uint8_t **)(base + RVA_HUD_MODULE);
    float hud_scale = hud ? f_clamp(*(float *)(hud + OFF_HUD_SCALE), 0.4f, 2.0f) : 1.0f;
    float s = f_clamp(hud_scale, 0.6f, 1.5f), sw = g_ui.win_sw, sh = g_ui.win_sh;
    static int mods[MAX_MODS];
    int on, nmods = tu_modules(g_tu.cat, mods, &on);
    tu_keys(base, now, usable, mods, nmods);
    nmods = tu_modules(g_tu.cat, mods, &on);                              /* the keys may have picked another category */
    int *module = &g_tu.module[g_tu.cat];
    *module = i_clamp(*module, 0, nmods > 0 ? nmods - 1 : 0);
    if (g_tu.level == 2) {                                                /* still there? */
        int found = 0;
        for (int i = 0; i < nmods; i++) found |= g_ui.mods[mods[i]].mod == g_tu.mod;
        if (!found) g_tu.level = 1;
    }
    for (int i = 0; i < 3; i++) g_tu.open[i] = tu_near(g_tu.open[i], (i == 0 ? g_tu.level >= 0 : g_tu.level >= (i == 1 ? 0 : 2)) ? 1.0f : 0.0f, 13.0f);
    g_tu.flash = tu_near(g_tu.flash, 0.0f, 7.0f);

    /* ---- the categories: always there ---- */
    float rh = 10.4f * s, sz = 0.80f * s, x = 4.0f, w = 58.0f * s, gap = 3.6f * s;
    int counts[TU_CATS];
    for (int c = 0; c < TU_CATS; c++) counts[c] = 0;
    for (int i = 0; i < g_ui.mod_count; i++) counts[g_ui.mods[i].cat] += mod_is_enabled(g_ui.mods[i].mod);
    for (int c = 0; c < TU_CATS; c++) w = f_max(w, dr_text_w(tr(g_tab_names[c]), sz) + 38.0f * s);
    w = f_min(w, 110.0f * s);
    uint8_t girl = g_ui.is_ink && !g_cfg.hide_mascot;
    float y = girl ? 34.0f * s : 4.0f, bottom = y + rh * (float)TU_CATS + 4.6f * s;
    if (girl) tu_girl(x + (w - 60.0f * s) * 0.5f, y + 1.0f, 60.0f * s, now, s);
    tu_box(x, y, x + w, bottom, s, 1.0f);
    g_tu.bar[0] = tu_near(g_tu.bar[0], (float)g_tu.cat, 18.0f);
    float top = y + 2.3f * s, by = top + g_tu.bar[0] * rh;
    tu_bar(x + 2.0f * s, by, x + w - 2.0f * s, by + rh, s, g_tu.level == 0, g_tu.open[0]);
    for (int c = 0; c < TU_CATS; c++) {
        float mid = top + ((float)c + 0.5f) * rh, right = x + w - 4.4f * s;
        uint8_t here = c == g_tu.cat && g_tu.level >= 0;
        color4 word = here ? g_ui.c_text : g_ui.c_text_dim;
        dr_tab_icon(c, x + 8.6f * s, mid, 3.5f * s, here && !g_ui.is_ink ? g_ui.c_accent : word);
        const char *name = tr(g_tab_names[c]);
        float nsz = fit_sz(name, w - 36.0f * s, sz);
        dr_text_clipped(x + 15.0f * s, mid - dr_font_h(nsz) * 0.5f, w - 34.0f * s, name, word, nsz);
        if (here) dr_chevron(right - 2.0f * s, mid, 1.9f * s, 0, word);
        if (counts[c]) {
            char num[12];
            fmt_uint(num, 0, sizeof(num), (uint32_t)counts[c]);
            tu_tag(right - 5.6f * s, mid, num, 0.60f * s, s, g_ui.is_ink ? c_ink(1.0f) : g_ui.c_surface, g_ui.is_ink ? c_paper(1.0f) : g_ui.c_text, 1.0f);
        }
    }
    /* the FPS, coordinates ... boxes go below it: the client multiplies this by ten and its own scale, then adds five */
    *(float *)(base + CGUI_SECTION_RVA + TU_HUD_ROWS) = f_max(0.0f, (bottom + 4.5f * s) / (10.0f * hud_scale) - 0.5f);

    /* ---- the modules of that category ---- */
    float a = TU_EASE(g_tu.open[1]);
    static int shown_cat = -1;
    if (shown_cat != g_tu.cat) { shown_cat = g_tu.cat; g_tu.bar[1] = (float)*module; g_tu.scroll[1] = g_tu.goal[1] = 0.0f; }
    if (a > 0.02f && nmods) {
        float x2 = x + w + gap - (1.0f - a) * 9.0f * s, w2 = 88.0f * s, ksz = 0.58f * s;
        for (int i = 0; i < nmods; i++) {
            int vk = mod_get_keybind(g_ui.mods[mods[i]].mod);
            char kb[16];
            float need = dr_text_w(g_ui.mods[mods[i]].name, sz) + 29.0f * s;
            if (vk > 0) { vk_to_name(vk, kb, sizeof(kb)); need += dr_text_w(kb, ksz) + 9.0f * s; }
            w2 = f_max(w2, need);
        }
        w2 = f_min(w2, 150.0f * s);
        int rows = i_clamp((int)((sh - y - 66.0f * s) / rh), 3, 12);
        if (rows > nmods) rows = nmods;
        float seen = rh * (float)rows, all = rh * (float)nmods, head = 13.1f * s, end = y + head + seen + 2.3f * s;
        static float start[MAX_MODS + 1];
        for (int i = 0; i <= nmods; i++) start[i] = (float)i * rh;
        tu_view(1, start, nmods, *module, seen);
        g_tu.bar[1] = tu_near(g_tu.bar[1], (float)*module, 18.0f);
        char share[24];
        uint64_t p = fmt_uint(share, 0, sizeof(share), (uint32_t)on);
        p = str_append(share, p, sizeof(share), "/");
        fmt_uint(share, p, sizeof(share), (uint32_t)nmods);
        tu_box(x2, y, x2 + w2, end, s, a);
        float ly = tu_title(x2, y, w2, g_tu.cat, tr(g_tab_names[g_tu.cat]), share, s, a);
        float lx0 = x2 + 2.0f * s, lx1 = x2 + w2 - (nmods > rows ? 4.4f : 2.0f) * s;
        float bar = f_clamp(ly + g_tu.bar[1] * rh - g_tu.scroll[1], ly, ly + seen - rh);
        if (g_tu.level >= 1) {
            tu_bar(lx0, bar, lx1, bar + rh, s, g_tu.level == 1, a);
            float hold = g_tu.level == 1 && g_tu.held == TU_RIGHT + 1 && !g_tu.spent ? (float)(now - g_tu.held_at - 90) / (float)(TU_HOLD_MS - 90) : 0.0f;
            if (hold > 0.0f) dr_rect(lx0 + 1.0f, bar + rh - 2.2f * s, lx0 + 1.0f + (lx1 - lx0 - 2.0f) * f_min(hold, 1.0f), bar + rh - 1.0f * s, c_alpha(g_ui.is_ink ? c_ink(1.0f) : g_ui.c_text, a));
        }
        for (int i = 0; i < nmods; i++) {
            float ry = ly + (float)i * rh - g_tu.scroll[1], mid = ry + rh * 0.5f;
            if (!rect_in_clip(ry, ry + rh, ly, ly + seen)) continue;
            ModItem *m = &g_ui.mods[mods[i]];
            uint8_t is_on = mod_is_enabled(m->mod), here = g_tu.level >= 1 && i == *module;
            float right = lx1 - 2.4f * s, grow = here ? g_tu.flash * 0.9f * s : 0.0f;
            tu_switch(right - 12.0f * s, mid, s, is_on, grow, a);
            right -= 14.6f * s;
            int vk = mod_get_keybind(m->mod);
            if (vk > 0) {
                char kb[16];
                vk_to_name(vk, kb, sizeof(kb));
                right = tu_tag(right, mid, kb, ksz, s, g_ui.is_ink ? c_ink(1.0f) : g_ui.c_surface, g_ui.is_ink ? c_paper(1.0f) : g_ui.c_text_dim, a) - 1.6f * s;
            }
            if (is_on && !here) dr_rect(lx0 + 0.6f * s, ry + 2.4f * s, lx0 + 2.0f * s, ry + rh - 2.4f * s, c_alpha(g_ui.c_accent, a));
            dr_text_clipped(lx0 + 4.2f * s, mid - dr_font_h(sz) * 0.5f, right - lx0 - 4.2f * s, m->name, c_alpha(is_on || here ? g_ui.c_text : g_ui.c_text_muted, a), sz);
        }
        tu_scrollbar(x2 + w2 - 3.4f * s, ly, ly + seen, seen, all, g_tu.scroll[1], s, a);

        /* ---- the settings of a module ---- */
        float b = TU_EASE(g_tu.open[2]);
        uint8_t show = b > 0.02f && g_tu.mod;
        for (int i = 0, found = 0; show && i < nmods; i++) { found |= g_ui.mods[mods[i]].mod == g_tu.mod; if (i == nmods - 1) show = (uint8_t)found; }
        if (show) {
            uint8_t *all_[TU_MOST_SETTINGS];
            int n = tu_settings(base, g_tu.mod, all_);
            g_tu.setting = i_clamp(g_tu.setting, 0, n - 1);
            float w3 = 104.0f * s, tall = 15.6f * s, height = 0.0f, y0 = 0.0f, y1 = 0.0f, begin[TU_MOST_SETTINGS + 1];
            for (int i = 0; i < n; i++) {
                float rowh = tu_is_number(all_[i]) ? tall : rh;
                if (i == g_tu.setting) { y0 = height; y1 = height + rowh; }
                begin[i] = height;
                height += rowh;
                begin[i + 1] = height;
                if (!all_[i]) continue;
                char v[28];
                tu_value(all_[i], v, sizeof(v));
                w3 = f_max(w3, dr_text_w(std_str_cstr((const MsvcStdString *)all_[i]), sz) + (v[0] ? dr_text_w(v, 0.68f * s) + 20.0f * s : 28.0f * s));
            }
            w3 = f_min(w3, f_min(160.0f * s, sw - 12.0f));
            float x3 = f_max(4.0f, f_min(x2 + w2 + gap, sw - 5.0f - w3)) - (1.0f - b) * 9.0f * s;   /* a narrow screen: over the modules */
            float most = f_max(40.0f * s, sh - y - 66.0f * s), view = f_min(height, most);
            tu_view(2, begin, n, g_tu.setting, view);
            g_tu.bar[2] = g_tu.bar[2] == 0.0f && g_tu.setting == 0 ? 0.0f : tu_near(g_tu.bar[2], y0, 18.0f);
            ModItem *m = (ModItem *)0;
            for (int i = 0; i < nmods; i++) if (g_ui.mods[mods[i]].mod == g_tu.mod) m = &g_ui.mods[mods[i]];
            char kb[16];
            int vk = mod_get_keybind(g_tu.mod);
            kb[0] = '\0';
            if (vk > 0) vk_to_name(vk, kb, sizeof(kb));
            dr_layer_break();
            tu_box(x3, y, x3 + w3, y + head + view + 2.3f * s, s, b);
            float sy = tu_title(x3, y, w3, TAB_CUSTOMIZE, m ? m->name : "", kb, s, b);
            float sx0 = x3 + 2.0f * s, sx1 = x3 + w3 - (height > view + 0.5f ? 4.4f : 2.0f) * s;
            float by2 = f_clamp(sy + g_tu.bar[2] - g_tu.scroll[2], sy, f_max(sy, sy + view - (y1 - y0)));
            tu_bar(sx0, by2, sx1, by2 + (y1 - y0), s, 1, b);
            float at = sy - g_tu.scroll[2];
            for (int i = 0; i < n; i++) {
                uint8_t *e = all_[i], number = (uint8_t)tu_is_number(e), here = i == g_tu.setting;
                float ry = at, rowh = number ? tall : rh, mid = ry + rh * 0.5f, right = sx1 - 2.4f * s;
                at += rowh;
                if (!rect_in_clip(ry, ry + rowh, sy, sy + view)) continue;
                char name[40], v[28];
                str_copy(name, sizeof(name), e ? std_str_cstr((const MsvcStdString *)e) : tr("On"));
                if (name[0] >= 'a' && name[0] <= 'z') name[0] = (char)(name[0] - 32);
                v[0] = '\0';
                if (!e || *(uint32_t *)(e + 0x40u) == VT_BOOL) {
                    tu_switch(right - 12.0f * s, mid, s, e ? **(uint8_t **)(e + 0x48u) != 0 : mod_is_enabled(g_tu.mod), here ? g_tu.flash * 0.9f * s : 0.0f, b);
                    right -= 15.0f * s;
                } else {
                    tu_value(e, v, sizeof(v));
                    uint8_t arrows = here && (g_tu.edit || !number);
                    float vsz = 0.68f * s, vw = f_min(dr_text_w(v, vsz), w3 * 0.5f);
                    color4 sign = c_alpha(g_ui.c_text, b);
                    if (arrows) { tu_arrow(right - 1.4f * s, mid, 1.8f * s, 'R', sign); right -= 4.6f * s; }
                    dr_text_clipped(right - vw, mid - dr_font_h(vsz) * 0.5f, vw + 0.5f, v, c_alpha(here || number ? g_ui.c_text : g_ui.c_accent2, b), vsz);
                    right -= vw + 2.0f * s;
                    if (arrows && number) { tu_arrow(right - 0.6f * s, mid, 1.8f * s, 'L', sign); right -= 4.0f * s; }
                }
                dr_text_clipped(sx0 + 4.0f * s, mid - dr_font_h(sz) * 0.5f, right - sx0 - 4.0f * s, name, c_alpha(here ? g_ui.c_text : g_ui.c_text_dim, b), sz);
                if (number) {
                    float low, high, value;
                    if (*(uint32_t *)(e + 0x40u) == VT_FLOAT) { value = **(float **)(e + 0x48u); low = **(float **)(e + 0x58u); high = **(float **)(e + 0x60u); }
                    else { value = (float)**(int32_t **)(e + 0x48u); low = (float)**(int32_t **)(e + 0x58u); high = (float)**(int32_t **)(e + 0x60u); }
                    float part = high > low ? f_clamp((value - low) / (high - low), 0.0f, 1.0f) : 0.0f;
                    float bx0 = sx0 + 4.4f * s, bx1 = sx1 - 4.4f * s, ty = ry + 11.0f * s, th = 2.0f * s;
                    dr_round_rect(bx0, ty, bx1, ty + th, th * 0.5f, g_ui.is_ink ? c_ink((here ? 0.35f : 0.20f) * b) : c_rgba(1.0f, 1.0f, 1.0f, 0.16f * b));
                    dr_round_rect(bx0, ty, f_max(bx0 + th, bx0 + (bx1 - bx0) * part), ty + th, th * 0.5f, c_alpha(g_ui.is_ink && here ? c_ink(1.0f) : g_ui.c_accent, b));
                    float r = (here && g_tu.edit ? 2.9f : 2.2f) * s, kx = bx0 + (bx1 - bx0) * part, ky = ty + th * 0.5f;
                    dr_circle(kx, ky, r, c_ink(b), 14);
                    dr_circle(kx, ky, r - 0.8f * s, c_paper(b), 14);
                }
            }
            tu_scrollbar(x3 + w3 - 3.4f * s, sy, sy + view, view, height, g_tu.scroll[2], s, b);
            uint8_t *e = all_[g_tu.setting];
            Hint look[2] = { { g_tu.edit ? "LR" : "R", "Change" }, { g_tu.edit ? "UD" : "L", g_tu.edit ? "Done" : "Back" } };
            const char *about = std_str_cstr((const MsvcStdString *)(e ? e + 0x20u : (uint8_t *)0));
            tu_card(x3, y + head + view + 2.3f * s + gap, w3, e ? tr(about) : tr(mod_get_tooltip(g_tu.mod)), look, 2, s, b);
        }
        if (g_tu.level < 2) {
            Hint pick[3] = { { "UD", "Choose" }, { "R", "Open" }, { "L", "Close" } }, use[3] = { { "R", "On/off" }, { "HR", "Settings" }, { "L", "Back" } };
            void *mod = g_ui.mods[mods[*module]].mod;
            tu_card(x2, end + gap, w2, g_tu.level == 1 ? tr(mod_get_tooltip(mod)) : "", g_tu.level == 1 ? use : pick, 3, s, a);
        }
    }
    dr_layer_break();
    g_ui.dt = old_dt;
}
