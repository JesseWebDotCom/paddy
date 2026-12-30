/* The v7 redesign (design/mockups/redesign-pro-v7.html): the shell (left rail, right status column), the new Home, and the hub screens
 * Controls, Speed, Fans, Settings, Messages and "What happened". Included by paddy_ui.c, so it shares its helpers (box, lab, btn, P, G).
 * One layout, three looks (Pro dark, Pro light, Playful); the look only changes the palette (load_pal), the rounding and the mascot.
 * The icons are original line icons drawn here from a few points each: no icon font, no brand art. */

#define RAIL_W 124
#define SIDE_W 176
#define CX0 (RAIL_W + 30)                        /* where the page content starts */
#define CW (PADDY_W - RAIL_W - SIDE_W - 60)      /* and how wide it is: 920 */
#define V7_ISPLAY() paddy_look_is_playful(s_look)
static int rr(int n) { return V7_ISPLAY() ? n * 3 / 2 : n; } /* Playful rounds everything a little more */

/* ---------- icons ---------- */
/* Each icon is a stream on a 24 x 24 grid: IC_L n x y x y ... is a line through n points, IC_R cx cy r a ring, IC_D cx cy r a filled dot, IC_END the end. */
enum { IC_END = 127, IC_L = -1, IC_R = -2, IC_D = -3 };
enum { I_HOME, I_CTRL, I_FIL, I_GEAR, I_BELL, I_BULB, I_CAM, I_WIFI, I_PAUSE, I_PLAY, I_STOP, I_X, I_CHECK, I_INFO, I_WARN, I_RETRY, I_FOLDER, I_PRINT,
       I_FAN, I_SPEED, I_MOVE, I_THERMO, I_BACK, I_CHEV, I_DOWN, I_UP, I_FILM, I_FULL, I_SHRINK, I_N };
static const int8_t IC[I_N][64] = {
    [I_HOME] = {IC_L, 3, 3, 11, 12, 3, 21, 11, IC_L, 4, 5, 10, 5, 21, 19, 21, 19, 10, IC_L, 4, 10, 21, 10, 14, 14, 14, 14, 21, IC_END},
    [I_CTRL] = {IC_L, 2, 6, 3, 6, 21, IC_L, 2, 12, 3, 12, 21, IC_L, 2, 18, 3, 18, 21, IC_L, 2, 3, 15, 9, 15, IC_L, 2, 9, 8, 15, 8, IC_L, 2, 15, 13, 21, 13, IC_END},
    [I_FIL] = {IC_R, 12, 12, 9, IC_R, 12, 12, 3, IC_L, 2, 12, 3, 12, 1, IC_END},
    [I_GEAR] = {IC_R, 12, 12, 4, IC_R, 12, 12, 9, IC_L, 2, 12, 1, 12, 3, IC_L, 2, 12, 21, 12, 23, IC_L, 2, 1, 12, 3, 12, IC_L, 2, 21, 12, 23, 12,
                IC_L, 2, 5, 5, 6, 6, IC_L, 2, 18, 18, 19, 19, IC_L, 2, 19, 5, 18, 6, IC_L, 2, 5, 19, 6, 18, IC_END},
    [I_BELL] = {IC_L, 10, 5, 18, 7, 16, 7, 11, 9, 6, 12, 5, 15, 6, 17, 11, 17, 16, 19, 18, 5, 18, IC_L, 2, 10, 21, 14, 21, IC_END},
    [I_FILM] = {IC_L, 5, 3, 4, 21, 4, 21, 20, 3, 20, 3, 4, IC_L, 2, 8, 4, 8, 20, IC_L, 2, 16, 4, 16, 20, IC_END},
    [I_FULL] = {IC_L, 3, 3, 9, 3, 3, 9, 3, IC_L, 3, 15, 3, 21, 3, 21, 9, IC_L, 3, 21, 15, 21, 21, 15, 21, IC_L, 3, 9, 21, 3, 21, 3, 15, IC_END},
    [I_SHRINK] = {IC_L, 3, 9, 3, 9, 9, 3, 9, IC_L, 3, 15, 3, 15, 9, 21, 9, IC_L, 3, 21, 15, 15, 15, 15, 21, IC_L, 3, 3, 15, 9, 15, 9, 21, IC_END},
    [I_BULB] = {IC_R, 12, 9, 6, IC_L, 4, 9, 15, 9, 18, 15, 18, 15, 15, IC_L, 2, 10, 21, 14, 21, IC_END},
    [I_CAM] = {IC_L, 5, 3, 7, 17, 7, 17, 17, 3, 17, 3, 7, IC_L, 4, 17, 11, 22, 7, 22, 17, 17, 13, IC_END},
    [I_WIFI] = {IC_L, 5, 3, 10, 7, 7, 12, 6, 17, 7, 21, 10, IC_L, 5, 6, 14, 9, 12, 12, 11, 15, 12, 18, 14, IC_L, 3, 9, 18, 12, 16, 15, 18, IC_D, 12, 21, 1, IC_END},
    [I_PAUSE] = {IC_L, 2, 8, 5, 8, 19, IC_L, 2, 16, 5, 16, 19, IC_END},
    [I_PLAY] = {IC_L, 4, 7, 4, 19, 12, 7, 20, 7, 4, IC_END},
    [I_STOP] = {IC_L, 5, 6, 6, 18, 6, 18, 18, 6, 18, 6, 6, IC_END},
    [I_X] = {IC_L, 2, 5, 5, 19, 19, IC_L, 2, 19, 5, 5, 19, IC_END},
    [I_CHECK] = {IC_L, 3, 4, 12, 10, 18, 20, 6, IC_END},
    [I_INFO] = {IC_R, 12, 12, 10, IC_L, 2, 12, 11, 12, 17, IC_D, 12, 7, 1, IC_END},
    [I_WARN] = {IC_L, 4, 12, 3, 22, 20, 2, 20, 12, 3, IC_L, 2, 12, 9, 12, 14, IC_D, 12, 17, 1, IC_END},
    [I_RETRY] = {IC_L, 11, 20, 12, 19, 16, 16, 19, 12, 20, 8, 19, 5, 16, 4, 12, 5, 8, 8, 5, 12, 4, IC_L, 3, 12, 1, 12, 4, 15, 4, IC_END},
    [I_FOLDER] = {IC_L, 7, 3, 6, 9, 6, 11, 8, 21, 8, 21, 19, 3, 19, 3, 6, IC_END},
    [I_PRINT] = {IC_L, 4, 6, 9, 6, 3, 18, 3, 18, 9, IC_L, 5, 4, 9, 20, 9, 20, 17, 4, 17, 4, 9, IC_L, 5, 7, 14, 17, 14, 17, 21, 7, 21, 7, 14, IC_END},
    [I_FAN] = {IC_R, 12, 12, 2, IC_L, 2, 12, 10, 12, 3, IC_L, 2, 14, 12, 21, 12, IC_L, 2, 12, 14, 12, 21, IC_L, 2, 10, 12, 3, 12, IC_END},
    [I_SPEED] = {IC_L, 7, 3, 18, 4, 12, 8, 7, 12, 5, 16, 7, 20, 12, 21, 18, IC_L, 2, 12, 18, 17, 10, IC_END},
    [I_MOVE] = {IC_L, 2, 12, 2, 12, 22, IC_L, 2, 2, 12, 22, 12, IC_L, 3, 9, 5, 12, 2, 15, 5, IC_L, 3, 9, 19, 12, 22, 15, 19, IC_L, 3, 5, 9, 2, 12, 5, 15,
                IC_L, 3, 19, 9, 22, 12, 19, 15, IC_END},
    [I_THERMO] = {IC_L, 4, 10, 13, 10, 4, 14, 4, 14, 13, IC_R, 12, 17, 5, IC_END},
    [I_DOWN] = {IC_L, 2, 12, 4, 12, 19, IC_L, 3, 6, 13, 12, 19, 18, 13, IC_END},
    [I_UP] = {IC_L, 2, 12, 20, 12, 5, IC_L, 3, 6, 11, 12, 5, 18, 11, IC_END},
    [I_BACK] = {IC_L, 3, 15, 4, 7, 12, 15, 20, IC_END},
    [I_CHEV] = {IC_L, 3, 9, 4, 17, 12, 9, 20, IC_END},
};
static lv_point_precise_t s_pts[2400]; /* every line's points live as long as the screen: reset when the screen is rebuilt */
static int s_npts;
static int s_ncap = 1800; /* the page's icons stop here; the last 600 points are for the two side columns, which are redrawn alone */

static lv_obj_t *v7_ring(lv_obj_t *p, int cx, int cy, int r, lv_color_t c, int lw, bool fill) {
    lv_obj_t *o = box(p, cx - r, cy - r, 2 * r, 2 * r, c, LV_RADIUS_CIRCLE);
    if (fill) return o;
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(o, lw, 0);
    lv_obj_set_style_border_color(o, c, 0);
    return o;
}

/* An icon of side sz at x, y in color c. Strokes are about sz/12 thick. */
static void v7_icon(lv_obj_t *p, int ic, int x, int y, int sz, lv_color_t c) {
    if (ic < 0 || ic >= I_N) return;
    const int8_t *d = IC[ic];
    int lw = sz / 11 < 2 ? 2 : sz / 11;
    for (int i = 0; d[i] != IC_END;) {
        if (d[i] == IC_L) {
            int n = d[i + 1];
            if (s_npts + n > s_ncap) return;
            lv_point_precise_t *pt = &s_pts[s_npts];
            for (int k = 0; k < n; k++) { pt[k].x = d[i + 2 + 2 * k] * sz / 24; pt[k].y = d[i + 3 + 2 * k] * sz / 24; }
            s_npts += n;
            lv_obj_t *l = lv_line_create(p);
            lv_line_set_points(l, pt, (uint32_t)n);
            lv_obj_set_pos(l, x, y);
            lv_obj_set_style_line_width(l, lw, 0);
            lv_obj_set_style_line_color(l, c, 0);
            lv_obj_set_style_line_rounded(l, true, 0);
            lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
            i += 2 + 2 * n;
        } else if (d[i] == IC_R) {
            v7_ring(p, x + d[i + 1] * sz / 24, y + d[i + 2] * sz / 24, d[i + 3] * sz / 24, c, lw, false);
            i += 4;
        } else if (d[i] == IC_D) {
            int r = d[i + 3] * sz / 24;
            v7_ring(p, x + d[i + 1] * sz / 24, y + d[i + 2] * sz / 24, r < lw ? lw : r, c, 0, true);
            i += 4;
        } else break;
    }
}

/* ---------- small pieces ---------- */

static lv_color_t v7_tone(paddy_v7_tone_t t) {
    switch (t) {
    case V7_TONE_HOT: return P.heat;
    case V7_TONE_BLUE: return P.cool;
    case V7_TONE_WARN: return P.warn;
    case V7_TONE_ERR: return P.err;
    case V7_TONE_DIM: return P.dim;
    default: return P.ok;
    }
}

static void v7_pulse_exec(void *o, int32_t v) {
    lv_obj_set_style_shadow_spread((lv_obj_t *)o, v, 0);
    lv_obj_set_style_shadow_opa((lv_obj_t *)o, (lv_opa_t)(150 - v * 10), 0);
}
/* The dot next to the title: a small ping every 1.8 s (a 26 px area), only while Animations is on. */
static void v7_dot(lv_obj_t *p, int x, int y, int d, lv_color_t c, bool pulse) {
    lv_obj_t *o = v7_ring(p, x + d / 2, y + d / 2, d / 2, c, 0, true);
    if (!pulse || !G.pf.anim) return;
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_set_style_shadow_color(o, c, 0);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_exec_cb(&a, v7_pulse_exec);
    lv_anim_set_values(&a, 0, 12);
    lv_anim_set_duration(&a, 1800);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);
}

/* A button of the rail and the page: a rounded fill, an icon and a label in a row (the label may be empty). */
static lv_obj_t *v7_btn(lv_obj_t *p, int x, int y, int w, int h, int ic, const char *text, int px, int kind, int a, int v, int k) {
    lv_obj_t *o = btn(p, x, y, w, h, NULL, 0, kind, a, v, k);
    lv_obj_set_style_radius(o, rr(24), 0);
    lv_color_t fg = kind == K_PRI ? P.onacc : kind == K_DNG ? P.dngtx : P.text;
    int isz = px >= 36 ? 46 : px >= 28 ? 38 : 30;
    lv_point_t sz = {0, 0};
    if (text && text[0]) lv_text_get_size(&sz, text, F(px), 0, 0, w, LV_TEXT_FLAG_NONE);
    int gap = ic >= 0 && sz.x > 0 ? 16 : 0, tw = (ic >= 0 ? isz : 0) + gap + sz.x;
    int x0 = (w - tw) / 2;
    if (ic >= 0) { v7_icon(o, ic, x0, (h - isz) / 2, isz, fg); x0 += isz + gap; }
    if (sz.x > 0) {
        lv_obj_t *l = lab(o, text, px, fg, x0, (h - lv_font_get_line_height(F(px))) / 2, sz.x + 4, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_CLIP);
    }
    return o;
}

/* The mascot face beside the title in Playful: a round face with two eyes and a smile, drawn from shapes. */
static void v7_face(lv_obj_t *p, int x, int y, int d, lv_color_t c) {
    v7_ring(p, x + d / 2, y + d / 2, d / 2, c, 0, true);
    int e = d / 9;
    v7_ring(p, x + d * 3 / 10 + e / 2, y + d * 4 / 10, e, P.text, 0, true);
    v7_ring(p, x + d * 7 / 10 - e / 2, y + d * 4 / 10, e, P.text, 0, true);
    lv_obj_t *m = lv_arc_create(p); /* the smile: the lower half of a ring */
    lv_obj_remove_style(m, NULL, LV_PART_KNOB);
    lv_obj_remove_flag(m, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(m, d * 5 / 10, d * 5 / 10);
    lv_obj_set_pos(m, x + d / 4, y + d * 3 / 10);
    lv_arc_set_bg_angles(m, 20, 160);
    lv_obj_set_style_arc_width(m, d / 12 < 3 ? 3 : d / 12, LV_PART_MAIN);
    lv_obj_set_style_arc_color(m, P.text, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(m, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(m, true, LV_PART_MAIN);
}

/* ---------- the Playful mascot: a small friendly square character drawn from a few rounded shapes (no pictures, nothing decoded) ----------
 * The face follows the printer: happy when ready or done, thinking while it prepares, focused while it prints, hot (sweating, with a
 * thermometer) while it heats, sad with a wrench on a problem, asleep on standby. Motion only with Animations on: a blink every few
 * seconds and a tiny bob, both in the character's own small area. */
typedef enum { MOOD_HAPPY, MOOD_THINK, MOOD_FOCUS, MOOD_HOT, MOOD_SAD, MOOD_SLEEP } v7_mood_t;
#define PLAY_NAVY 0x2a2350
static v7_mood_t v7_mood_for(int id, bool problem) {
    if (problem) return MOOD_SAD;
    switch (id) {
    case V7_READY: case V7_COMPLETE: case V7_FINISHING: case V7_COOLING: return MOOD_HAPPY;
    case V7_HEATBED: case V7_HEATNOZ: case V7_HEATCHAM: return MOOD_HOT;
    case V7_PRINTING: case V7_FIRSTLAYER: case V7_FILLOAD: case V7_FILUNLOAD: return MOOD_FOCUS;
    default: return MOOD_THINK;
    }
}
static void play_blink_exec(void *o, int32_t v) { lv_obj_set_style_transform_scale_y((lv_obj_t *)o, (int16_t)v, 0); } /* 256 is open, a small number is shut */
static void play_bob_exec(void *o, int32_t v) { lv_obj_set_style_translate_y((lv_obj_t *)o, -v, 0); }
static lv_obj_t *play_arc(lv_obj_t *p, int x, int y, int d, int a0, int a1, int w, lv_color_t c) { /* a smile (20..160) or a frown (200..340) */
    lv_obj_t *m = lv_arc_create(p);
    lv_obj_remove_style(m, NULL, LV_PART_KNOB);
    lv_obj_remove_flag(m, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(m, d, d);
    lv_obj_set_pos(m, x, y);
    lv_arc_set_bg_angles(m, (uint16_t)a0, (uint16_t)a1);
    lv_obj_set_style_arc_width(m, w, LV_PART_MAIN);
    lv_obj_set_style_arc_color(m, c, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(m, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(m, true, LV_PART_MAIN);
    return m;
}
/* cx, cy: the middle of the character; s: its width (the body is s wide and 0.9 s tall) */
static void v7_mascot(lv_obj_t *p, int cx, int cy, int s, v7_mood_t mood) {
    const lv_color_t navy = hx(PLAY_NAVY), mint = hx(0x9ff0dc), pink = hx(0xff9db8);
    const lv_color_t edge = paddy_look_is_dark(s_look) ? hx(0xfff0e8) : navy; /* the outline and feet: cream on the dark page so they show */
    const int bh = s * 9 / 10, lw = s > 160 ? 5 : 3;
    lv_obj_t *g = holder(p, cx - s, cy - s, 2 * s, 2 * s); /* the whole character, so one bob moves it */
    const int ox = s, oy = s; /* its middle inside g */
    /* feet */
    box(g, ox - s * 28 / 100, oy + bh / 2 - 4, s / 5, s / 8, edge, s / 16);
    box(g, ox + s * 8 / 100, oy + bh / 2 - 4, s / 5, s / 8, edge, s / 16);
    lv_obj_t *body = box(g, ox - s / 2, oy - bh / 2, s, bh, mint, s / 4);
    lv_obj_set_style_border_width(body, lw, 0);
    lv_obj_set_style_border_color(body, edge, 0);
    /* cheeks */
    v7_ring(g, ox - s * 30 / 100, oy + bh * 6 / 100, s / 14, pink, 0, true);
    v7_ring(g, ox + s * 30 / 100, oy + bh * 6 / 100, s / 14, pink, 0, true);
    /* eyes */
    const int ew = s / 9, eh = mood == MOOD_SLEEP ? lw : s / 6, ey = oy - bh * 20 / 100;
    for (int k = 0; k < 2; k++) {
        const int ex = ox + (k ? 1 : -1) * s * 20 / 100 - ew / 2;
        lv_obj_t *e = box(g, ex, ey + (mood == MOOD_THINK ? -s / 40 : 0), ew, eh, navy, ew / 2);
        if (mood == MOOD_FOCUS) { lv_obj_set_height(e, s / 9); }
        if (G.pf.anim && mood != MOOD_SLEEP) { /* a blink every few seconds */
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, e);
            lv_anim_set_exec_cb(&a, play_blink_exec);
            lv_obj_set_style_transform_pivot_x(e, ew / 2, 0);
            lv_obj_set_style_transform_pivot_y(e, lv_obj_get_height(e) / 2, 0);
            lv_anim_set_values(&a, 256, 90); /* a squint, never fully shut: the eyes always show */
            lv_anim_set_duration(&a, 90);
            lv_anim_set_reverse_duration(&a, 110);
            lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
            lv_anim_set_delay(&a, 2200); /* the first blink comes after a pause, so a new screen shows open eyes */
            lv_anim_set_repeat_delay(&a, 3200);
            lv_anim_start(&a);
        }
    }
    if (mood == MOOD_FOCUS) { /* eyebrows pulled in: it is concentrating */
        for (int k = 0; k < 2; k++) {
            lv_obj_t *b = box(g, ox + (k ? 1 : -1) * s * 20 / 100 - s / 12, ey - s / 11, s / 6, lw + 1, navy, lw);
            lv_obj_set_style_transform_pivot_x(b, s / 12, 0);
            lv_obj_set_style_transform_pivot_y(b, 0, 0);
            lv_obj_set_style_transform_rotation(b, k ? -120 : 120, 0);
        }
    }
    /* mouth */
    const int my = oy + bh * 2 / 100;
    switch (mood) {
    case MOOD_HAPPY: play_arc(g, ox - s / 5, my - s * 14 / 100, s * 2 / 5, 20, 160, lw + 1, navy); break;
    case MOOD_SAD: play_arc(g, ox - s / 6, my + s * 6 / 100, s / 3, 200, 340, lw + 1, navy); break;
    case MOOD_FOCUS: play_arc(g, ox - s / 10, my - s * 2 / 100, s / 5, 20, 160, lw, navy); break; /* a small determined smile */
    case MOOD_THINK: v7_ring(g, ox + s / 14, my + s / 10, s / 20, navy, 0, true); break;
    case MOOD_HOT: box(g, ox - s / 14, my + s / 14, s / 7, s / 9, navy, s / 20); break;
    case MOOD_SLEEP: play_arc(g, ox - s / 12, my, s / 6, 20, 160, lw, navy); break;
    }
    /* props: a thermometer when it heats, a wrench on a problem, sweat when it is hot, a z when it sleeps */
    if (mood == MOOD_HOT) {
        lv_obj_t *th = box(g, ox + s / 2 + s / 14, oy - s / 4, s / 11, s / 2, hx(0xffffff), s / 22);
        lv_obj_set_style_border_width(th, lw - 1, 0);
        lv_obj_set_style_border_color(th, navy, 0);
        box(th, 0, s / 4, s / 11 - 2 * (lw - 1), s / 4 - (lw - 1), hx(0xff5b4d), 0);
        v7_ring(g, ox + s / 2 + s / 14 + s / 22, oy + s / 4 + s / 20, s / 13, hx(0xff5b4d), 0, true);
        box(g, ox - s * 42 / 100, oy - bh * 34 / 100, s / 14, s / 9, hx(0x6fb2ff), s / 28); /* a drop of sweat at the temple */
    }
    if (mood == MOOD_SAD) {
        lv_obj_t *w = box(g, ox - s / 2 - s / 3, oy - s / 12, s * 55 / 100, s / 12, hx(0xb4bac4), s / 24); /* the wrench handle, turned */
        lv_obj_set_style_border_width(w, lw - 1, 0);
        lv_obj_set_style_border_color(w, navy, 0);
        lv_obj_set_style_transform_pivot_x(w, s * 55 / 200, 0);
        lv_obj_set_style_transform_pivot_y(w, s / 24, 0);
        lv_obj_set_style_transform_rotation(w, -450, 0);
        lv_obj_t *wh = v7_ring(g, ox - s / 2 - s / 3 + s / 12, oy - s / 12 - s / 8 + s / 24, s / 11, hx(0xb4bac4), lw - 1, true);
        lv_obj_set_style_border_width(wh, lw - 1, 0);
        lv_obj_set_style_border_color(wh, navy, 0);
    }
    if (mood == MOOD_SLEEP) {
        lab(g, "z", s / 5, navy, ox + s * 42 / 100, oy - bh / 2 - s / 12, s / 4, LV_TEXT_ALIGN_LEFT);
        lab(g, "z", s / 7, navy, ox + s * 58 / 100, oy - bh / 2 - s / 5, s / 4, LV_TEXT_ALIGN_LEFT);
    }
    if (G.pf.anim && mood != MOOD_SLEEP) { /* a tiny bob */
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, g);
        lv_anim_set_exec_cb(&a, play_bob_exec);
        lv_anim_set_values(&a, 0, s / 30 + 2);
        lv_anim_set_duration(&a, 900);
        lv_anim_set_reverse_duration(&a, 900);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
        lv_anim_start(&a);
    }
}

/* ---------- the shell: the rail at the left, the status column at the right ---------- */

static bool v7_has_problem(void) {
    paddy_v7_info_t i;
    paddy_v7_classify(&G.st, &G.v, G.show, false, false, &i);
    return i.problem && i.id != V7_OFFLINE;
}

static void v7_rail(lv_obj_t *r, int active) {
    box(r, 0, 0, RAIL_W, PADDY_H, P.rail, 0);
    static const struct { int ic, scr; } R5[5] = {{I_HOME, S_HOME}, {I_CTRL, S_CONTROLS}, {I_FIL, S_FILAMENTS}, {I_GEAR, S_SETTINGS}, {I_BELL, S_NOTICES}};
    for (int i = 0; i < 5; i++) {
        int y = 18 + i * 90;
        bool on = R5[i].scr == active;
        lv_obj_t *b = btn(r, 12, y, 100, 84, NULL, 0, K_ICON, A_TAB, R5[i].scr, 0);
        lv_obj_set_style_radius(b, rr(24), 0);
        lv_obj_set_style_bg_color(b, on ? lv_color_mix(P.acc, P.rail, 56) : P.rail, 0);
        int nfw = (G.st.firmware_new[0] ? 1 : 0) + (G.ota.state == PADDY_OTA_AVAILABLE && !G.view ? 1 : 0);
        bool blue = R5[i].scr == S_SETTINGS && nfw > 0;
        v7_icon(b, R5[i].ic, 28, 18, 44, blue ? P.cool : on ? P.acc : P.dim);
        if (blue) { /* firmware updates waiting: blue icon and a count */
            v7_ring(b, 76, 16, 15, P.rail, 0, true);
            v7_ring(b, 76, 16, 12, P.cool, 0, true);
            char cn[4]; snprintf(cn, sizeof cn, "%d", nfw);
            lab(b, cn, 18, hx(0xffffff), 64, 5, 24, LV_TEXT_ALIGN_CENTER);
        }
        if (R5[i].scr == S_NOTICES) { /* red (amber for a warning) icon and a count of the open messages */
            int bad = 0, cnt = G.st.alert_count + G.st.issue_count + (v7_has_problem() && !G.st.alert_count ? 1 : 0);
            for (int k = 0; k < G.st.issue_count; k++) if (!strcmp(G.st.issues[k].level, "bad")) bad++;
            bool red = v7_has_problem() || G.st.alert_count > 0 || bad > 0;
            if (cnt > 0) {
                lv_color_t bc = red ? P.err : P.warn;
                v7_icon(b, I_BELL, 28, 18, 44, bc);
                v7_ring(b, 76, 20, 20, P.rail, 0, true);
                v7_ring(b, 76, 20, 17, bc, 0, true);
                char cn[6]; snprintf(cn, sizeof cn, "%d", cnt > 9 ? 9 : cnt);
                lab(b, cn, 26, red ? (paddy_look_is_dark(s_look) ? hx(0x2b0a07) : hx(0xffffff)) : hx(0x241706), 66, 4, 20, LV_TEXT_ALIGN_CENTER);
            }
        }
    }
    box(r, 32, 18 + 5 * 90 + 6, 60, 2, P.line, 1);
    /* the two at the bottom: the light and the camera */
    bool lit = G.st.light;
    lv_obj_t *lb = btn(r, 12, PADDY_H - 22 - 84 * 2 - 6, 100, 84, NULL, 0, K_ICON, A_LIGHT, 0, 0);
    lv_obj_set_style_radius(lb, rr(24), 0);
    lv_obj_set_style_bg_color(lb, lit ? hx(0xffe27a) : P.rail, 0);
    v7_icon(lb, I_BULB, 28, 18, 44, lit ? hx(0x161616) : P.dim);
    lv_obj_t *cb = btn(r, 12, PADDY_H - 22 - 84, 100, 84, NULL, 0, K_ICON, A_TAB, S_CAMERA, 0);
    lv_obj_set_style_radius(cb, rr(24), 0);
    lv_obj_set_style_bg_color(cb, P.rail, 0);
    v7_icon(cb, I_CAM, 28, 18, 44, active == S_CAMERA ? P.acc : P.dim);
}

/* The AMS reports dryness as a level 1..5 (5 is driest), not a percent. Shown as a percent (about): 5 = 15, 4 = 30, 3 = 50, 2 = 70, 1 = 85.
 * Words: Dry (40 or less), Good (41 to 60), Humid (61 to 75, amber), Too humid (over 75, red). 0 is unknown. */
static int v7_hum_pct(int lvl) { static const int p[6] = {0, 85, 70, 50, 30, 15}; return lvl >= 1 && lvl <= 5 ? p[lvl] : 0; }
static int v7_hum_word(int lvl) { int p = v7_hum_pct(lvl); return !p ? 0 : p <= 40 ? 1 : p <= 60 ? 2 : p <= 75 ? 3 : 4; }
static const char *v7_hum_text(int w) { static const char *const t[5] = {"", "Dry", "Good", "Humid", "Too humid"}; return t[w >= 0 && w < 5 ? w : 0]; }
/* the slot shown: the picked spool on the Filament page, else the wettest one */
static int v7_hum_level(void) {
    int n = G.st.tray_count > 8 ? 8 : G.st.tray_count;
    if (G.fil_sel >= 0 && G.fil_sel < n && G.st.trays[G.fil_sel].humidity > 0) return G.st.trays[G.fil_sel].humidity;
    int best = 0;
    for (int i = 0; i < n; i++) { int h = G.st.trays[i].humidity; if (h > 0 && (best == 0 || h < best)) best = h; }
    return best;
}

static void v7_side(lv_obj_t *r) {
    int x = PADDY_W - SIDE_W;
    box(r, x, 0, SIDE_W, PADDY_H, P.rail, 0);
    const int cellh = (PADDY_H - 16) / 5;
    for (int i = 0; i < 5; i++) {
        int y = 8 + i * cellh;
        int a = A_GO, v = S_HEALTH, k = 0;
        if (i == 0 || i == 1) { a = A_HEAT; v = 0; k = i; }
        else if (i == 2) { a = A_TAB; v = S_FILAMENTS; }
        else if (i == 3) { a = A_GO; v = S_WIFI; }
        lv_obj_t *c = btn(r, x + 8, y + 3, SIDE_W - 16, cellh - 6, NULL, 0, K_ICON, a, v, k);
        const int cw8 = SIDE_W - 16; /* a cell is inset 8 px from the column's edge: fills never touch the screen edge */
        /* A whole cell fills when it needs you: heater on (orange), problem (red), warning (amber), no link (red). */
        lv_color_t fill = P.rail, tx = P.text, dm = P.dim;
        bool filled = false;
        int now = 0, tg = 0;
        if (i == 0 || i == 1) {
            now = i ? G.v.bed_now : G.v.nozzle_now; tg = i ? G.v.bed_target : G.v.nozzle_target;
            if (tg > 0) { fill = hx(0xff9a63); tx = hx(0x241006); dm = hx(0x5a3416); filled = true; }
        } else if (i == 2) {
            int w2 = v7_hum_word(v7_hum_level());
            if (w2 == 4) { fill = hx(0xff5b4d); tx = hx(0x2b0a07); dm = hx(0x4a130d); filled = true; }
            else if (w2 == 3) { fill = hx(0xffb020); tx = hx(0x241706); dm = hx(0x5a3d06); filled = true; }
        } else if (i == 3) {
            if (!(online_ok() && G.link == PADDY_LINK_LIVE)) { fill = hx(0xff5b4d); tx = hx(0x2b0a07); dm = hx(0x4a130d); filled = true; }
        } else if (i == 4) {
            bool bad4 = G.st.health[0] && strcmp(G.st.health, "ok");
            bool pr4 = v7_has_problem();
            if (pr4 || (bad4 && !strcmp(G.st.health, "bad"))) { fill = hx(0xff5b4d); tx = hx(0x2b0a07); dm = hx(0x4a130d); filled = true; }
            else if (bad4) { fill = hx(0xffb020); tx = hx(0x241706); dm = hx(0x5a3d06); filled = true; }
        }
        lv_obj_set_style_radius(c, rr(18), 0);
        lv_obj_set_style_bg_color(c, filled ? fill : P.rail, 0);
        lv_obj_set_style_bg_opa(c, filled ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        if (!filled) {
            lv_obj_set_style_bg_color(c, P.card2, LV_STATE_PRESSED);
            lv_obj_set_style_bg_opa(c, LV_OPA_COVER, LV_STATE_PRESSED);
        }
        if (i < 4 && !filled) box(r, x + 18, y + cellh - 1, SIDE_W - 36, 1, P.line, 0);
        if (i == 0 || i == 1) {
            lab(c, i ? "Heatbed" : "Nozzle", 24, dm, 0, 8, cw8, LV_TEXT_ALIGN_CENTER);
            lv_color_t vc = filled ? tx : now > (i ? 45 : 150) ? P.heat : P.text;
            lv_obj_t *vl = lab(c, "", 46, vc, 0, 40, cw8, LV_TEXT_ALIGN_CENTER);
            lv_obj_set_style_text_font(vl, FB(42), 0);
            bound(vl, i ? B_CUR_B : B_CUR_N, 0);
            char t[24], u[40];
            degs(t, sizeof t, tg);
            if (tg > 0) snprintf(u, sizeof u, "Target %s", t); else snprintf(u, sizeof u, "Heater off");
            lab(c, u, 22, dm, 0, 98, cw8, LV_TEXT_ALIGN_CENTER);
        } else if (i == 2) {
            int lv = v7_hum_level(), w2 = v7_hum_word(lv);
            /* four filament dots (the slot colors; an empty slot is a ring; the picked or loaded one has an outline) */
            int n4 = G.st.tray_count > 4 ? 4 : G.st.tray_count, dw = 16, dg = 10, dx0 = (cw8 - (n4 * dw + (n4 > 0 ? (n4 - 1) * dg : 0))) / 2;
            int selk = G.fil_sel;
            for (int k2 = 0; k2 < n4; k2++) {
                const paddy_tray_t *t = &G.st.trays[k2];
                bool has = t->type[0] && strlen(t->color) >= 7 && t->color[0] == '#';
                uint32_t rgb = has ? (uint32_t)strtoul(t->color + 1, NULL, 16) : 0x2b2b2e;
                lv_obj_t *d = box(c, dx0 + k2 * (dw + dg), 8, dw, dw, hx(rgb), dw / 2);
                if (!has) { lv_obj_set_style_bg_opa(d, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(d, 2, 0); lv_obj_set_style_border_color(d, dm, 0); }
                if (selk >= 0 ? k2 == selk : t->active) { lv_obj_set_style_border_width(d, 3, 0); lv_obj_set_style_border_color(d, filled ? tx : P.text, 0); }
            }
            lab(c, "Humidity", 24, dm, 0, 26, cw8, LV_TEXT_ALIGN_CENTER);
            char hv[16];
            if (lv > 0) snprintf(hv, sizeof hv, "~%d%%", v7_hum_pct(lv)); else snprintf(hv, sizeof hv, "-");
            lv_obj_t *vl = lab(c, hv, 46, filled ? tx : P.text, 0, 48, cw8, LV_TEXT_ALIGN_CENTER);
            lv_obj_set_style_text_font(vl, FB(42), 0);
            lab(c, w2 ? v7_hum_text(w2) : G.st.tray_count ? "Not reported" : "No AMS", 24, filled ? tx : w2 == 1 ? P.ok : P.dim, 0, 104, cw8, LV_TEXT_ALIGN_CENTER);
        } else if (i == 3) {
            bool ok = !filled;
            lab(c, "Wi-Fi", 24, dm, 0, 8, cw8, LV_TEXT_ALIGN_CENTER);
            v7_icon(c, I_WIFI, (cw8 - 50) / 2, 42, 50, ok ? P.ok : tx);
            lab(c, ok ? "Connected" : "No link", 24, ok ? P.ok : tx, 0, 100, cw8, LV_TEXT_ALIGN_CENTER);
        } else {
            bool bad = G.st.health[0] && strcmp(G.st.health, "ok");
            bool pr = v7_has_problem();
            lv_color_t sc = filled ? tx : P.ok;
            lab(c, "Status", 24, dm, 0, 8, cw8, LV_TEXT_ALIGN_CENTER);
            v7_icon(c, pr || bad ? I_WARN : I_CHECK, (cw8 - 50) / 2, 42, 50, sc);
            lab(c, pr ? "Problem" : bad ? "Check" : "All good", 24, sc, 0, 100, cw8, LV_TEXT_ALIGN_CENTER);
        }
    }
}

/* Auto-dim: should the two columns be calm right now? The decision itself is paddy_v7_cols_dim (host-tested); this gathers its inputs. */
static bool cols_want_dim(void) {
    if (!G.pf.dim_cols || G.setup || G.show != PADDY_SHOW_NORMAL || G.link != PADDY_LINK_LIVE || !G.have_state || G.idle.saver) return false;
    paddy_v7_info_t i;
    paddy_v7_classify(&G.st, &G.v, G.show, false, false, &i);
    bool attention = paddy_v7_cols_attention(&G.st) || G.sheet != SH_NONE;
    uint32_t idle = lv_display_get_inactive_time(NULL);
    uint32_t motion = G.have_motion ? (uint32_t)(lv_tick_get() - G.motion_at) : UINT32_MAX;
    /* the columns dim only on a main page (Home): never on Settings or any sub-screen, and coming back to Home starts the quiet timer over */
    static bool was_main = false;
    static uint32_t main_at = 0;
    const bool main_page = G.screen == S_HOME && !G.photo_open && !paddy_help_is_open();
    if (main_page && !was_main) main_at = lv_tick_get();
    was_main = main_page;
    if (main_page) {
        const uint32_t since = (uint32_t)(lv_tick_get() - main_at);
        if (since < idle) idle = since;
        if (since < motion) motion = since;
    }
    bool d = paddy_v7_cols_dim(&i, true, main_page, attention, false, idle, motion);
#ifdef ESP_PLATFORM
    { /* on the unit: one line whenever the answer changes, and one every 5 s while the state is active, so a log shows why the columns did or did not dim */
        static bool last = false;
        static uint32_t at = 0;
        if (d != last || (paddy_v7_active_state(i.id) && (uint32_t)(lv_tick_get() - at) >= 5000)) {
            at = lv_tick_get();
            last = d;
            ESP_LOGI("dimcols", "state=%d active=%d tone=%d problem=%d attention=%d setting=%d idle_ms=%u motion_ms=%d -> %s", (int)i.id, paddy_v7_active_state(i.id), (int)i.tone,
                     i.problem, attention, G.pf.dim_cols, (unsigned)idle, motion == UINT32_MAX ? -1 : (int)motion, d ? "DIM" : "full");
        }
    }
#endif
    return d;
}

/* Draw the rail and the status column into their holders, in the calm palette when dim. Only these two are touched: no opacity, no clip layer. */
static void bind_drop_in(lv_obj_t *anc) {
    int w = 0;
    for (int k = 0; k < G.nbind; k++) {
        bool in = false;
        for (lv_obj_t *o = G.bind[k].o; o; o = lv_obj_get_parent(o)) if (o == anc) { in = true; break; }
        if (!in) G.bind[w++] = G.bind[k];
    }
    G.nbind = w;
}
static void v7_cols_paint(bool dim) {
    pal_t keep = P;
    if (dim) {
        lv_color_t *c[] = {&P.text, &P.dim, &P.acc, &P.ok, &P.warn, &P.err, &P.heat, &P.cool, &P.line, &P.card2, &P.onacc, &P.card};
        for (unsigned k = 0; k < sizeof c / sizeof c[0]; k++) *c[k] = lv_color_mix(*c[k], P.rail, COLS_DIM_MIX);
    }
    s_hxdim = dim;
    int keep_n = s_npts, keep_cap = s_ncap;
    s_npts = 1800; s_ncap = 2400;
    if (G.rail_h) { lv_obj_clean(G.rail_h); v7_rail(G.rail_h, G.shell_active); }
    if (G.side_h) { bind_drop_in(G.side_h); lv_obj_clean(G.side_h); v7_side(G.side_h); }
    s_npts = keep_n; s_ncap = keep_cap;
    s_hxdim = false;
    P = keep;
    G.cols_dim = dim;
    if (G.built_root) refresh_live(); /* the live numbers of the column just drawn */
}

/* Called every 150 ms and after every state change. A finger that is down is never disturbed (its button would be deleted under it): the
 * change waits for the release, and a first touch on a dimmed column acts as a normal tap and brings the brightness back. */
static void cols_tick(void) {
    if (!G.rail_h || !G.root || lv_obj_has_flag(G.root, LV_OBJ_FLAG_HIDDEN)) return;
    bool want = cols_want_dim();
    if (want == G.cols_dim) return;
    lv_indev_t *in = lv_indev_get_next(NULL);
    if (in && lv_indev_get_state(in) == LV_INDEV_STATE_PRESSED) return;
    v7_cols_paint(want); /* instant: Animations on or off, there is no fade (a fade needs an opacity layer) */
}

static void build_shell_v7(lv_obj_t *r, int active) {
    s_npts = 0;
    s_ncap = 1800;
    G.shell_active = active;
    G.rail_h = holder(r, 0, 0, PADDY_W, PADDY_H); /* full size so that the buttons inside stay reachable; it takes no touch itself */
    G.side_h = holder(r, 0, 0, PADDY_W, PADDY_H);
    v7_cols_paint(cols_want_dim());
    /* the round "?" on every page: top right of the page area, 76 px visible, 88 px to touch; it opens the guided Help for this screen */
    lv_obj_t *hb = btn(r, CX0 + CW - 88, 6, 88, 88, "?", 40, K_ICON, A_HELP, 0, 0);
    lv_obj_set_style_radius(hb, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(hb, P.card2, 0);
    lv_obj_set_style_bg_opa(hb, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(hb, 0), acct(), 0);
}

/* A page title and a way back, in the content area: "Controls" with a smaller line beside it. */
static void v7_page_head(lv_obj_t *r, const char *title, const char *sub, bool back) {
    int x = CX0;
    if (back) {
        lv_obj_t *b = btn(r, x - 8, 24, 80, 80, NULL, 0, K_ICON, A_BACK, 0, 0);
        lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
        v7_icon(b, I_BACK, 22, 22, 36, P.text);
        x += 88;
    }
    lv_obj_t *t = lab(r, title, 46, P.text, x, 40, 600, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_font(t, FB(42), 0);
    if (sub && sub[0]) lab(r, sub, 24, P.dim, x, 94, 700, LV_TEXT_ALIGN_LEFT);
}

/* ---------- the printer picture ---------- */

static void nz_exec(void *o, int32_t v) { lv_obj_set_x((lv_obj_t *)o, v); }
static void hy_exec(void *o, int32_t v) { lv_obj_set_y((lv_obj_t *)o, v); }

static void v7_printer(lv_obj_t *card_, int cw, int ch, const paddy_v7_info_t *in) {
    lv_color_t tone = v7_tone(in->tone);
    if (V7_ISPLAY()) { /* Playful: the character stands in the picture; while it prints, the part it is making grows beside it, layer by layer */
        const v7_mood_t mood = v7_mood_for((int)in->id, in->problem);
        const bool making = mood == MOOD_FOCUS && in->id != V7_FILLOAD && in->id != V7_FILUNLOAD;
        v7_mascot(card_, making ? cw / 2 - 50 : cw / 2, ch / 2 - 4, 250, mood);
        if (making) {
            int share = G.st.layers > 0 && G.st.layer > 0 ? G.st.layer * 100 / G.st.layers : G.st.percent;
            if (share < 0) share = 0;
            if (share > 100) share = 100;
            const int n = 1 + share * 5 / 100; /* 1 to 6 layers */
            const int base = ch / 2 - 4 + 250 * 9 / 20 + 4; /* the feet's level */
            lv_color_t part = v7_tone(in->tone);
            for (int i = 0; i < n; i++) {
                lv_obj_t *b = box(card_, cw / 2 + 100, base - 18 - i * 22, 92, 18, part, 6);
                lv_obj_set_style_border_width(b, 3, 0);
                lv_obj_set_style_border_color(b, paddy_look_is_dark(s_look) ? hx(0xfff0e8) : hx(PLAY_NAVY), 0);
            }
        }
        return;
    }
    int fw = 300, fh = ch - 56, fx = (cw - fw) / 2, fy = 26;
    lv_obj_t *fr = box(card_, fx, fy, fw, fh, P.card2, rr(28));
    lv_obj_set_style_border_width(fr, 4, 0);
    lv_obj_set_style_border_color(fr, in->problem ? tone : P.line, 0);
    box(card_, fx + 22, fy + 22, fw - 44, fh - 70, P.bg, rr(16)); /* the window */
    /* The gantry holds the nozzle at one height. The part grows from the bed and the bed lowers by the part's height, so the tip
     * always touches the top of the part: height is the layer share (or the percent) of the full model height. */
    const int tip_y = fy + 80, hmax = fh - 60 - 80; /* the tip's lowest edge, and the tallest the part can be inside the window */
    int share = 0; /* 0..100 */
    bool part = true;
    switch (in->id) {
    case V7_PRINTING: case V7_FIRSTLAYER: case V7_PAUSED: case V7_PAUSEFILE: case V7_PAUSESKIP: case V7_FILCHANGE:
    case V7_FAILED: case V7_FIRSTBAD: case V7_CANCELLED:
        share = G.st.layers > 0 && G.st.layer > 0 ? G.st.layer * 100 / G.st.layers : G.st.percent;
        break;
    case V7_COOLING: case V7_COMPLETE: case V7_FINISHING: share = 100; break;
    default: part = in->problem; share = 0; break;
    }
    if (share < 0) share = 0;
    if (share > 100) share = 100;
    int ph = part ? 6 + (hmax - 6) * share / 100 : 0;
    int bedtop = part ? tip_y + ph : tip_y + 40; /* no part: the bed waits a little way below the nozzle */
    const int pw = 130;
    lv_color_t shade = lv_color_mix(tone, P.bg, 200);
    if (part) {
        box(card_, fx + fw / 2 - pw / 2, tip_y, pw, ph, tone, rr(5));
        for (int yy = tip_y + 12; yy < tip_y + ph - 4; yy += 12) box(card_, fx + fw / 2 - pw / 2, yy, pw, 4, shade, 0); /* the layer lines */
    }
    const int nlv = paddy_heat_level(G.v.nozzle_now, G.v.nozzle_target, 250), blv = paddy_heat_level(G.v.bed_now, G.v.bed_target, 100);
    const lv_color_t ncol = hx(paddy_heat_rgb(nlv)), bcol = hx(paddy_heat_rgb(blv));
    box(card_, fx + 44, bedtop, fw - 88, 12, blv ? bcol : P.dim, 5); /* the bed: its color follows its real temperature */
    if (blv >= 3) { /* a faint warm band under the bed, and (Animations on) three small heat lines rising beside the part: plain objects moved by lv_anim, no opacity layers */
        lv_obj_t *gl = box(card_, fx + 52, bedtop + 12, fw - 104, 6, bcol, 3);
        lv_obj_set_style_bg_opa(gl, LV_OPA_40, 0);
        if (G.pf.anim && (G.v.bed_target > 0)) {
            const int hx0[3] = {fx + 56, fx + 74, fx + fw - 66};
            for (int k = 0; k < 3; k++) {
                lv_obj_t *hl = box(card_, hx0[k], bedtop - 8, 4, 16, bcol, 2);
                lv_obj_set_style_bg_opa(hl, LV_OPA_60, 0);
                lv_anim_t ha;
                lv_anim_init(&ha);
                lv_anim_set_var(&ha, hl);
                lv_anim_set_exec_cb(&ha, hy_exec);
                lv_anim_set_values(&ha, bedtop - 4, bedtop - 36);
                lv_anim_set_duration(&ha, 1400 + k * 260);
                lv_anim_set_delay(&ha, k * 380);
                lv_anim_set_repeat_count(&ha, LV_ANIM_REPEAT_INFINITE);
                lv_anim_start(&ha);
            }
        }
    }
    /* the toolhead on its beam */
    int beamy = fy + 40;
    box(card_, fx + 22, beamy, fw - 44, 10, P.dim, 5);
    int nx = fx + fw / 2 - 20;
    lv_obj_t *nz = box(card_, nx, beamy + 4, 40, 36, P.text, rr(8));
    if (nlv >= 2) { /* the glow around the hot tip grows with its temperature (it travels with the toolhead) */
        const int gw = 14 + nlv * 2, gh = 8 + nlv * 3 / 2;
        lv_obj_t *ng = box(nz, 20 - gw / 2, 36 - gh, gw, gh, ncol, gh / 2);
        lv_obj_set_style_bg_opa(ng, nlv >= 8 ? LV_OPA_50 : LV_OPA_30, 0);
    }
    if (nlv >= 4 && G.pf.anim && G.v.nozzle_target > 0) { /* two tiny heat lines rising beside the tip: plain objects moved by lv_anim, no opacity layers */
        for (int k = 0; k < 2; k++) {
            lv_obj_t *hl = box(nz, k ? 31 : 5, 26, 4, 10, ncol, 2);
            lv_obj_set_style_bg_opa(hl, LV_OPA_60, 0);
            lv_anim_t ha;
            lv_anim_init(&ha);
            lv_anim_set_var(&ha, hl);
            lv_anim_set_exec_cb(&ha, hy_exec);
            lv_anim_set_values(&ha, 24, 4);
            lv_anim_set_duration(&ha, 1100 + k * 300);
            lv_anim_set_delay(&ha, k * 450);
            lv_anim_set_repeat_count(&ha, LV_ANIM_REPEAT_INFINITE);
            lv_anim_start(&ha);
        }
    }
    if (nlv >= 5 && part && (in->id == V7_PRINTING || in->id == V7_FIRSTLAYER)) { /* a faint warm halo on the top of the part right under the tip */
        lv_obj_t *hh = box(card_, fx + fw / 2 - pw / 2, tip_y - 3, pw, 7, ncol, 3);
        lv_obj_set_style_bg_opa(hh, LV_OPA_40, 0);
    }
    box(nz, 14, 30, 12, 14, nlv ? ncol : P.dim, 3); /* the tip: cold blue-gray, warming to orange with its real temperature */
    bool moving = in->id == V7_PRINTING || in->id == V7_FIRSTLAYER || in->id == V7_FILCHANGE || in->id == V7_HOMING || in->id == V7_CLEAN;
    if (moving && G.pf.anim) { /* slides along the top edge of the part: 40 px of the 300 px picture redraws */
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, nz);
        lv_anim_set_exec_cb(&a, nz_exec);
        int half = (part ? pw : 100) / 2 - 12;
        lv_anim_set_values(&a, fx + fw / 2 - 20 - half, fx + fw / 2 - 20 + half);
        lv_anim_set_duration(&a, 2400);
        lv_anim_set_playback_duration(&a, 2400);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
        lv_anim_start(&a);
    }
    (void)ch;
}

/* ---------- the bottom strip ---------- */

static void v7_strip(lv_obj_t *r, const paddy_v7_info_t *in) {
    const int sy = PADDY_H - 26 - 128;
    if (in->strip == V7_STRIP_NONE) return;
    lv_obj_t *s = box(r, CX0, sy, CW, 128, P.card, rr(22));
    lv_color_t tone = v7_tone(in->tone);
    if (in->strip == V7_STRIP_PROGRESS && in->id != V7_UPDATING) { /* a tap on the progress card opens the same details sheet as the "i" */
        lv_obj_t *tp = btn(s, 0, 0, CW, 128, NULL, 0, K_ICON, A_V7INFO, 0, 0);
        lv_obj_set_style_bg_opa(tp, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(tp, LV_OPA_TRANSP, LV_STATE_PRESSED);
    }
    switch (in->strip) {
    case V7_STRIP_PROGRESS: {
        /* the whole card is the progress bar: filled from the left with the state color, a solid 6 px leading edge */
        if (in->id != V7_FAILED && in->id != V7_UPDATING) {
            lv_obj_t *fill = box(s, 0, 0, 0, 128, lv_color_mix(tone, P.card, 120), rr(22)); /* rounded itself: no clip layer (a layer buffer on the unit can fail and hang the draw task) */
            lv_obj_set_width(fill, CW * (G.st.percent < 0 ? 0 : G.st.percent > 100 ? 100 : G.st.percent) / 100);
            if (G.st.percent < 100) { /* the filled part ends in a straight edge (the card goes on to the right of it): square off its right corners */
                lv_obj_t *sq = box(fill, 0, 0, 40, 128, lv_color_mix(tone, P.card, 120), 0);
                lv_obj_align(sq, LV_ALIGN_TOP_RIGHT, 0, 0);
            }
            bound(fill, B_BAR, 0);
        }
        lv_obj_t *pc = lab(s, "", 100, P.text, 28, 2, 280, LV_TEXT_ALIGN_LEFT);
        lv_obj_set_style_text_font(pc, G.st.percent >= 100 ? FB(60) : FB(100), 0);
        if (in->id == V7_UPDATING) lv_label_set_text(pc, "");
        else bound(pc, B_PCT, 0);
        lv_obj_t *ll = lab(s, "", 34, P.text, 330, 26, 330, LV_TEXT_ALIGN_LEFT);
        lv_obj_set_style_text_font(ll, FB(30), 0);
        bound(ll, B_LAYERLINE, 5);
        bound(lab(s, "", 28, lv_color_mix(P.text, P.dim, 170), 330, 72, 330, LV_TEXT_ALIGN_LEFT), B_LAYERLINE, 4); /* brighter than dim: it can sit on the fill */
        { /* the time left sits on its own pill, a little see-through (about 72 percent opaque): pre-blended, no opacity layer. Over the filled part the pill is the card color
           * mixed with the fill color; over the unfilled part it is the card color; across the edge it is two halves split at the edge, so the edge never runs through the text */
            const int px0 = CW - 296, px1 = CW - 20;
            const int fx_ = in->id != V7_FAILED && in->id != V7_UPDATING ? CW * (G.st.percent < 0 ? 0 : G.st.percent > 100 ? 100 : G.st.percent) / 100 : 0;
            const lv_color_t fillc = lv_color_mix(tone, P.card, 120), pf = lv_color_mix(P.card, fillc, 184);
            if (fx_ <= px0 + 24) box(s, px0, 10, px1 - px0, 108, P.card, rr(20));
            else if (fx_ >= px1 - 24) box(s, px0, 10, px1 - px0, 108, pf, rr(20));
            else {
                box(s, px0, 10, fx_ - px0, 108, pf, rr(20));
                box(s, fx_ - 20, 10, 20, 108, pf, 0); /* square the cut edge of the left half */
                box(s, fx_, 10, px1 - fx_, 108, P.card, rr(20));
                box(s, fx_, 10, 20, 108, P.card, 0);
            }
        }
        lv_obj_t *tl = lab(s, "", 60, P.text, CW - 260 - 28, 14, 260, LV_TEXT_ALIGN_RIGHT);
        lv_obj_set_style_text_font(tl, FB(60), 0);
        bound(tl, B_REMAINC, 0);
        lab(s, "left", 28, P.dim, CW - 260 - 28, 78, 260, LV_TEXT_ALIGN_RIGHT);
        break;
    }
    case V7_STRIP_STEPS: {
        static const char *const N5[5] = {"Heatbed", "Level", "Clean", "Nozzle", "Print"};
        int gw = (CW - 60 - 4 * 10) / 5;
        for (int i = 0; i < 5; i++) {
            bool done = i + 1 < in->step, now = i + 1 == in->step;
            int x = 30 + i * (gw + 10);
            lv_color_t bc = done ? lv_color_mix(tone, P.card, 140) : now ? tone : P.card2;
            box(s, x, 38, gw, 18, bc, 9);
            lab(s, N5[i], 28, now ? P.text : P.dim, x, 74, gw, LV_TEXT_ALIGN_LEFT);
        }
        break;
    }
    case V7_STRIP_COOL: {
        lv_obj_t *l = labw(s, "", 34, P.text, 30, 26, CW - 380); /* "Plate cooling: about 12 min until it is safe to take off" wraps to two lines */
        lv_obj_set_style_text_font(l, FB(30), 0);
        bound(l, B_COOL, 0);
        lab(s, "Bed", 26, P.dim, CW - 330, 24, 300, LV_TEXT_ALIGN_RIGHT);
        lv_obj_t *bl = lab(s, "", 60, P.cool, CW - 330, 54, 300, LV_TEXT_ALIGN_RIGHT);
        lv_obj_set_style_text_font(bl, FB(60), 0);
        bound(bl, B_TILE_B, 0);
        break;
    }
    case V7_STRIP_DONE: {
        v7_icon(s, I_CHECK, 34, 32, 86, tone);
        lv_obj_t *h = lab(s, "Finished", 46, P.text, 150, 26, 500, LV_TEXT_ALIGN_LEFT);
        lv_obj_set_style_text_font(h, FB(42), 0);
        char t[160], d[32];
        if (G.st.ran_min > 0) { paddy_dur_text(d, sizeof d, G.st.ran_min); snprintf(t, sizeof t, "Took %s", d); } else snprintf(t, sizeof t, "%s", G.st.job);
        lab(s, t, 28, P.dim, 150, 86, 560, LV_TEXT_ALIGN_LEFT);
        lab(s, "Safe to touch", 28, P.ok, CW - 330, 86, 300, LV_TEXT_ALIGN_RIGHT);
        break;
    }
    case V7_STRIP_TRY: {
        paddy_v7_help_t h;
        bool have = paddy_v7_help(in->id, &h);
        v7_icon(s, in->problem ? I_WARN : I_INFO, 34, 32, 86, in->problem ? tone : P.cool);
        lab(s, have ? "Try this first" : in->sub, have ? 26 : 38, have ? P.dim : P.text, 150, have ? 24 : 54, CW - 180, LV_TEXT_ALIGN_LEFT);
        if (have) {
            lv_obj_t *l = lab(s, h.first, 46, P.text, 150, 62, CW - 180, LV_TEXT_ALIGN_LEFT);
            lv_obj_set_style_text_font(l, FB(42), 0);
        }
        break;
    }
    case V7_STRIP_LAST: {
        if (!G.st.job[0]) { lv_obj_add_flag(s, LV_OBJ_FLAG_HIDDEN); break; }
        v7_icon(s, I_PRINT, 34, 34, 80, P.dim);
        lab(s, "Last print", 26, P.dim, 150, 28, 500, LV_TEXT_ALIGN_LEFT);
        char t[160], d[32];
        if (G.st.ran_min > 0) { paddy_dur_text(d, sizeof d, G.st.ran_min); snprintf(t, sizeof t, "%s, %s", G.st.job, d); } else snprintf(t, sizeof t, "%s", G.st.job);
        lv_obj_t *l = lab(s, t, 34, P.text, 150, 66, CW - 180, LV_TEXT_ALIGN_LEFT);
        lv_obj_set_style_text_font(l, FB(30), 0);
        break;
    }
    case V7_STRIP_LOADING: {
        lv_obj_t *track = box(s, 30, 40, CW - 60, 38, P.card2, 19);
        lv_obj_t *fill = box(track, 0, 0, (CW - 60) / 3, 38, tone, 19);
        if (G.pf.anim) {
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, fill);
            lv_anim_set_exec_cb(&a, nz_exec);
            lv_anim_set_values(&a, 0, (CW - 60) * 2 / 3);
            lv_anim_set_duration(&a, 1400);
            lv_anim_set_playback_duration(&a, 1400);
            lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
            lv_anim_start(&a);
        }
        lab(s, "Reading the file", 28, P.dim, 30, 96, 500, LV_TEXT_ALIGN_LEFT);
        break;
    }
    default: break;
    }
}

/* ---------- Home ---------- */

/* The one derived state of the front page. Updating: the Tab5's own update page owns the screen (ota_busy), so it is never "updating" here. */
static void v7_info(paddy_v7_info_t *in) {
    paddy_v7_classify(G.have_state ? &G.st : NULL, &G.v, G.show, !G.have_state, false, in);
}

static void v7_actions(lv_obj_t *r, const paddy_v7_info_t *in) {
    const int ax = CX0 + 500 + 26, aw = CW - 500 - 26, top = 130, area = 416;
    typedef struct { int ic; const char *t; int kind, a, v; } ab7_t;
    ab7_t b[3];
    int n = 0;
    bool low = G.v.mode == PADDY_MODE_LOWFIL;
    bool ended = G.v.mode == PADDY_MODE_DONE || G.v.mode == PADDY_MODE_FAILED;
    switch (in->acts) {
    case V7_ACT_PRINT: b[n++] = (ab7_t){I_FOLDER, "Print Files", K_PRI, A_GO, S_LIBRARY}; b[n++] = (ab7_t){I_CAM, "Live view", K_NORM, A_TAB, S_CAMERA}; break;
    case V7_ACT_CANCEL: case V7_ACT_STOP_ONLY: b[n++] = (ab7_t){I_X, "Cancel", K_DNG, A_STOPASK, 0}; break;
    case V7_ACT_PAUSE_STOP:
        b[n++] = low ? (ab7_t){I_PLAY, "Continue", K_PRI, A_DISMISS, 0} : (ab7_t){I_PAUSE, "Pause", K_PRI, A_ASK, C_PAUSE};
        b[n++] = (ab7_t){I_STOP, "Stop", K_DNG, A_STOPASK, 0};
        break;
    case V7_ACT_RESUME_STOP: b[n++] = (ab7_t){I_PLAY, "Resume", K_PRI, A_RESUME, 0}; b[n++] = (ab7_t){I_STOP, "Stop", K_DNG, A_STOPASK, 0}; break;
    case V7_ACT_CLEAR: b[n++] = (ab7_t){I_CHECK, "Clear plate", K_PRI, A_DONE, 0}; b[n++] = (ab7_t){I_FOLDER, "Print Files", K_NORM, A_GO, S_LIBRARY}; break;
    case V7_ACT_DETAILS_DISMISS:
        b[n++] = (ab7_t){I_INFO, "Details", K_PRI, A_GO, S_WHAT};
        b[n++] = in->id == V7_NOPLATE ? (ab7_t){I_RETRY, "Check again", K_NORM, A_WATCHAGAIN, 0} : ended ? (ab7_t){I_X, "Dismiss", K_NORM, A_DONE, 0} : (ab7_t){I_CAM, "Live view", K_NORM, A_TAB, S_CAMERA};
        break;
    case V7_ACT_DETAILS_FIX:
        b[n++] = (ab7_t){I_INFO, "Details", K_PRI, A_GO, S_WHAT};
        if (in->id == V7_AISPAG) b[n++] = (ab7_t){I_CAM, "See camera", K_NORM, A_TAB, S_CAMERA};
        else if (in->id == V7_RUNOUT || in->id == V7_AICOLOR) b[n++] = (ab7_t){I_FIL, "Filament", K_NORM, A_TAB, S_FILAMENTS};
        else b[n++] = (ab7_t){I_GEAR, "Settings", K_NORM, A_TAB, S_SETTINGS};
        break;
    default: break;
    }
    if (n == 0) { /* nothing to press: say what is going on, large */
        if (in->sub && in->sub[0]) {
            v7_icon(r, in->problem ? I_WARN : I_INFO, ax, top + 120, 64, v7_tone(in->tone));
            lv_obj_t *t = labw(r, in->sub, 38, P.text, ax, top + 200, aw);
            lv_obj_set_height(t, 130);
            lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
        }
        return;
    }
    const int bh = 88, gap = 32;
    int total = n * bh + (n - 1) * gap, y = top + (area - total) / 2;
    for (int i = 0; i < n; i++) {
        lv_obj_t *o = v7_btn(r, ax, y, aw, bh, b[i].ic, b[i].t, 40, b[i].kind, b[i].a, b[i].v, 0);
        (void)o;
        y += bh + gap;
    }
}

/* The "i" details: what is going on and what comes next, in plain words, for every state (right now, what next). */
static const char *const V7_INFO[V7_NOPLATE + 1][2] = {
    [V7_READY] = {"The printer is on, empty and waiting.", "Pick a file to start a print."},
    [V7_OFFLINE] = {"Paddy cannot reach the printer.", "It keeps retrying by itself. Check the printer is on and on Wi-Fi."},
    [V7_CONNECTING] = {"Paddy is looking for the printer on your network.", "It connects by itself, usually in a few seconds."},
    [V7_BADCODE] = {"The printer refused the access code, so Paddy cannot connect.", "Read the code on the printer screen and type it into Settings."},
    [V7_UPDATING] = {"New software is being installed.", "The printer restarts when it is done. Do not turn it off."},
    [V7_LOADINFO] = {"The printer is reading the print file.", "Heating starts as soon as it has read it."},
    [V7_HEATBED] = {"The heated bed is warming to the print temperature.", "Next: leveling, cleaning the nozzle, then heating the nozzle."},
    [V7_LEVEL] = {"The printer is measuring the bed so the first layer is even.", "Next: cleaning the nozzle."},
    [V7_SCAN] = {"The printer is scanning the build plate surface.", "Next: cleaning the nozzle."},
    [V7_CLEAN] = {"The nozzle is being wiped clean before printing.", "Next: heating the nozzle to print temperature."},
    [V7_HEATNOZ] = {"The nozzle is reaching print temperature.", "The print starts in a moment."},
    [V7_HOMING] = {"The toolhead is finding its start position.", "Next: heating, then the rest of the checks."},
    [V7_HEATCHAM] = {"The air inside the printer is warming up.", "Printing starts when the chamber is ready."},
    [V7_MOTORS] = {"The printer is checking its motors and rods.", "Next: calibration and heating."},
    [V7_CALIB] = {"The printer is calibrating filament flow and extrusion.", "The print starts when this is done."},
    [V7_PLATE] = {"The printer is reading which build plate is installed.", "Next: leveling and heating."},
    [V7_PRINTING] = {"The print is running normally.", "Paddy will play a sound and take a photo when it finishes."},
    [V7_FIRSTLAYER] = {"The camera is checking that the first layer sticks and looks even.", "If it looks wrong the print pauses so you can fix it early."},
    [V7_PAUSED] = {"You paused the print. The nozzle stays hot for a while.", "Tap Resume to continue, or Stop to end it."},
    [V7_PAUSEFILE] = {"The sliced file contains a pause (for example to change filament or add a magnet).", "Do what the file needs, then tap Resume."},
    [V7_PAUSESKIP] = {"The printer lost a step, paused and recovered.", "Tap Resume. If it repeats, check the toolhead moves freely."},
    [V7_COOLING] = {"The bed and part are cooling down.", "The screen says when it is safe to touch."},
    [V7_COMPLETE] = {"The print finished.", "Take the part off and tap Clear plate."},
    [V7_FINISHING] = {"The print is done. The nozzle is cooling and the toolhead is parking.", "Then the finished summary appears."},
    [V7_CANCELLED] = {"The print was stopped.", "Remove the part, then tap Clear plate before the next print."},
    [V7_FILCHANGE] = {"Filament is being swapped.", "The print continues by itself when the new filament is loaded."},
    [V7_FILLOAD] = {"Filament is being pushed to the nozzle.", "It finishes by itself once the filament is in."},
    [V7_FILUNLOAD] = {"Filament is being pulled back out of the nozzle.", "It finishes by itself. The nozzle is hot: do not touch it."},
    [V7_RUNOUT] = {"The spool in use is empty and no matching spool is available.", "Load a new spool, then resume."},
    [V7_FAILED] = {"The print stopped because of a problem.", "Tap Details to see what to do."},
    [V7_COVER] = {"The front door or lid is open.", "Close it and the print continues."},
    [V7_NOZHEAT] = {"The nozzle did not reach its temperature.", "Turn the printer off and on, then check the nozzle cable."},
    [V7_BEDHEAT] = {"The bed did not reach its temperature.", "Turn the printer off and on, then check the bed cable."},
    [V7_CHAMHEAT] = {"The chamber did not reach its temperature.", "Close the door and lid, then restart the printer."},
    [V7_HBFAN] = {"The fan that cools the top of the nozzle is slow.", "Printing can continue for now. Check the fan is not blocked."},
    [V7_COVERED] = {"Filament has wrapped around the nozzle.", "Pause, open the door and clean the nozzle."},
    [V7_FIRSTBAD] = {"The first layer did not stick or came out uneven.", "Clean the plate, check the bed, and try again."},
    [V7_CUTTER] = {"The filament cutter did not finish its cut.", "Free the cutter handle and retry."},
    [V7_AMSLOST] = {"The printer lost contact with the filament system.", "Check the AMS cable and power it off and on."},
    [V7_AISPAG] = {"AI Watch thinks the print came loose and is making a tangle.", "Look at the camera, then stop the print or resume."},
    [V7_NOPLATE] = {"AI Watch sees the bare heated bed: there is no build plate on it.", "Put the plate on the bed, then start the print again."},
    [V7_AICOLOR] = {"The camera sees a different color than the file asks for.", "Check the spool in that slot, then resume."}};

static void v7_color_name(uint32_t rgb, char *out, size_t n);
/* One row of the details sheet: the label on the left, the value (wrapped, at most 2 lines) on the right. Returns the row's height. */
static int v7_irow(lv_obj_t *bx, int y, const char *k, const char *v) {
    lab(bx, k, 26, P.dim, 40, y + 2, 240, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *vl = labw(bx, v, 29, P.text, 290, y, 590);
    lv_obj_update_layout(vl);
    int h = (int)lv_obj_get_height(vl);
    if (h > 74) { h = 74; lv_obj_set_height(vl, 74); lv_label_set_long_mode(vl, LV_LABEL_LONG_MODE_DOTS); lv_obj_add_flag(vl, LV_OBJ_FLAG_USER_1); }
    return (h > 40 ? h : 40) + 14;
}

/* The details sheet behind the "i" button: a centered sheet over the page, at most 672 px tall and 24 px clear of every edge (the title and
 * the buttons stay put; at most 6 rows). While a job runs the rows are about the job; otherwise Right now and What next. */
static bool v7_info_job(const paddy_v7_info_t *in) {
    return in->id == V7_PRINTING || in->id == V7_FIRSTLAYER || in->id == V7_PAUSED || in->id == V7_PAUSEFILE || in->id == V7_PAUSESKIP || in->id == V7_FINISHING;
}
/* Is there a third page: the filaments this job uses, or an AI Watch verdict. */
static bool v7_info_more(void) {
    const paddy_pinfo_t *pi = pinfo_get();
    bool fil = pi->loaded && pi->nfil > 0 && !strcmp(pi->job, G.st.job);
    paddy_watch_chip_t wc;
    paddy_watch_chip(&G.st, G.v.mode, now_s(), &wc);
    return fil || wc.shown;
}
/* How many pages the details sheet has: one for a state that is not a job, otherwise Print and Details, and a third only when there is more to say. */
static int v7_info_pages(void) {
    paddy_v7_info_t in;
    v7_info(&in);
    return v7_info_job(&in) ? (v7_info_more() ? 3 : 2) : 1;
}

/* The details sheet, behind the "i" and the progress card: a centered sheet over the page, at most 672 px tall and 24 px clear of every edge. The title
 * and the buttons stay put. A job gives a pager (swipe sideways, two or three dots): the Print page (the picture, the numbers), the Details rows,
 * and when there is more, the filaments and the AI Watch verdict. Any other state is one page: Right now and What next. */
static void v7_info_sheet(lv_obj_t *l) {
    paddy_v7_info_t in;
    v7_info(&in);
    lv_obj_t *closer = btn(l, 0, 0, PADDY_W, PADDY_H, NULL, 0, K_ICON, A_CLOSE, 0, 0); /* a tap outside closes it */
    lv_obj_set_style_bg_opa(closer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(closer, LV_OPA_TRANSP, LV_STATE_PRESSED);
    const int SH = 672, SW = 920, SX = (PADDY_W - SW) / 2, SY = 24;
    lv_obj_t *bx = box(l, SX, SY, SW, SH, P.card, rr(32));
    lv_obj_add_flag(bx, LV_OBJ_FLAG_CLICKABLE); /* taps on the box do not fall through to the closer */
    lv_color_t tone = v7_tone(in.tone);
    lv_obj_t *t = lab(bx, in.title, 60, tone, 40, 20, SW - 160, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_font(t, FB(60), 0);
    int dd = 44;
    box(bx, SW - 40 - dd, 34, dd, dd, lv_color_mix(tone, P.card, 50), dd / 2);
    lab(bx, "i", 30, paddy_look_is_dark(s_look) ? tone : P.text, SW - 40 - dd, 34 + 3, dd, LV_TEXT_ALIGN_CENTER);
    lv_obj_t *sb = lab(bx, in.sub, 28, P.dim, 40, 100, SW - 80, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(sb, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_add_flag(sb, LV_OBJ_FLAG_USER_1);
    int y = 156, rows = 0;
    const bool job = v7_info_job(&in);
    const int np = v7_info_pages();
    int pg = G.info_page < 0 ? 0 : G.info_page >= np ? np - 1 : G.info_page;
    char a[96], b2[48], tn[24], tb[24];
    degs(tn, sizeof tn, G.v.nozzle_now);
    degs(tb, sizeof tb, G.v.bed_now);
    if (job && pg == 0) { /* Print: the model picture on the left, the numbers on the right */
        const int px = 40, py = 150, ps = 360;
        lv_obj_t *ph = box(bx, px, py, ps, ps, P.card2, rr(24));
        const lv_image_dsc_t *pic = thumb_get(G.st.job, G.st.plate); /* the file's own picture through the same fetch and hardware decode as the library; it arrives a moment after the sheet opens */
        if (pic) {
            lv_obj_t *img = lv_image_create(ph);
            lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
            place_img(img, pic, ps, ps, false);
        } else { /* not here yet: the job name and "Loading preview..."; none at all (or 8 s): "No preview for this print" */
            const int ts = thumb_state(G.st.job, G.st.plate);
            lv_obj_t *pn = labw(ph, G.st.job[0] ? G.st.job : in.title, 32, P.dim, 20, ps / 2 - 80, ps - 40);
            lv_obj_set_style_text_align(pn, LV_TEXT_ALIGN_CENTER, 0);
            lv_label_set_long_mode(pn, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_set_height(pn, 120);
            lv_obj_add_flag(pn, LV_OBJ_FLAG_USER_1);
            lv_obj_t *ps_ = labw(ph, ts == 3 ? "No preview for this print" : "Loading preview...", 28, P.dim, 20, ps / 2 + 50, ps - 40); /* wraps rather than cutting its words */
            lv_obj_set_style_text_align(ps_, LV_TEXT_ALIGN_CENTER, 0);
        }
        const int rx = px + ps + 40, rw = SW - rx - 40;
        snprintf(a, sizeof a, "%d%%", G.st.percent < 0 ? 0 : G.st.percent > 100 ? 100 : G.st.percent);
        lv_obj_t *pc = lab(bx, a, 120, tone, rx, 146, rw, LV_TEXT_ALIGN_LEFT);
        lv_obj_set_style_text_font(pc, FB(120), 0);
        if (G.st.layers > 0) { snprintf(a, sizeof a, "Layer %d / %d", G.st.layer, G.st.layers); lab(bx, a, 36, P.text, rx, 290, rw, LV_TEXT_ALIGN_LEFT); }
        paddy_done_at(b2, sizeof b2, now_s(), rem_min(), G.pf.tz_min, G.pf.clock24);
        if (rem_min() > 0) {
            snprintf(a, sizeof a, "Done at %s", !strncmp(b2, "Done at ", 8) ? b2 + 8 : b2);
            lab(bx, a, 32, P.dim, rx, 346, rw, LV_TEXT_ALIGN_LEFT);
            char tl[32];
            fmt_min(tl, sizeof tl, rem_min());
            lv_obj_t *tt = lab(bx, tl, 56, P.text, rx, 404, rw, LV_TEXT_ALIGN_LEFT);
            lv_obj_set_style_text_font(tt, FB(56), 0);
            lab(bx, "left", 28, P.dim, rx, 468, rw, LV_TEXT_ALIGN_LEFT);
        }
    } else if (job && pg == 1) { /* Details: nozzle and bed, the filament in use, speed, fans, plate */
        snprintf(a, sizeof a, "%s / %s", tn, tb);
        y += v7_irow(bx, y, "Nozzle / bed", a); rows++;
        int n = G.st.tray_count > 8 ? 8 : G.st.tray_count, ai = -1;
        for (int i = 0; i < n; i++) if (G.st.trays[i].active) { ai = i; break; }
        if (ai >= 0) {
            const paddy_tray_t *tr = &G.st.trays[ai];
            char cn[24] = "";
            if (tr->color[0] == '#' && strlen(tr->color) >= 7) v7_color_name((uint32_t)strtoul(tr->color + 1, NULL, 16), cn, sizeof cn);
            int hl = tr->humidity;
            if (hl > 0) snprintf(a, sizeof a, "%s %s \xC2\xB7 Slot %d \xC2\xB7 ~%d%%", tr->type, cn, ai + 1, v7_hum_pct(hl));
            else snprintf(a, sizeof a, "%s %s \xC2\xB7 Slot %d", tr->type, cn, ai + 1);
            y += v7_irow(bx, y, "Filament", a); rows++;
        }
        static const char *const sn[4] = {"Silent", "Standard", "Sport", "Ludicrous"};
        static const int sp[4] = {50, 100, 124, 166};
        if (G.st.speed >= 1 && G.st.speed <= 4) { snprintf(a, sizeof a, "%s \xC2\xB7 %d%%", sn[G.st.speed - 1], sp[G.st.speed - 1]); y += v7_irow(bx, y, "Speed", a); rows++; }
        if (G.st.fan_part > 0 || G.st.fan_aux > 0 || G.st.fan_exhaust > 0) { snprintf(a, sizeof a, "Part %d%% \xC2\xB7 Aux %d%% \xC2\xB7 Chamber %d%%", G.st.fan_part, G.st.fan_aux, G.st.fan_exhaust); y += v7_irow(bx, y, "Fans", a); rows++; }
        if (G.st.plate > 0) { snprintf(a, sizeof a, "Plate %d", G.st.plate); y += v7_irow(bx, y, "File", a); rows++; }
    } else if (job && pg == 2) { /* the filaments of this job, then the AI Watch verdict */
        const paddy_pinfo_t *pi = pinfo_get();
        if (pi->loaded && pi->nfil > 0 && !strcmp(pi->job, G.st.job)) {
            lab(bx, pi->grams > 0 ? "Filaments used" : "Filaments", 28, P.dim, 40, y, 400, LV_TEXT_ALIGN_LEFT);
            if (pi->grams > 0) { snprintf(a, sizeof a, "%.0f g in all", pi->grams); lab(bx, a, 28, P.dim, SW - 40 - 300, y, 300, LV_TEXT_ALIGN_RIGHT); }
            y += 44;
            for (int i = 0; i < pi->nfil && i < PADDY_PINFO_FIL; i++) {
                const paddy_pfil_t *f = &pi->fil[i];
                uint32_t c = f->color[0] == '#' && strlen(f->color) >= 7 ? (uint32_t)strtoul(f->color + 1, NULL, 16) : 0x888888;
                box(bx, 40, y + 12, 32, 32, hx(c), 16);
                snprintf(a, sizeof a, "%s%s%s", f->type, f->name[0] ? " \xC2\xB7 " : "", f->name);
                lab(bx, a, 32, P.text, 92, y + 6, SW - 92 - 40, LV_TEXT_ALIGN_LEFT);
                y += 62;
            }
            y += 14;
        }
        paddy_watch_chip_t wc;
        paddy_watch_chip(&G.st, G.v.mode, now_s(), &wc);
        if (wc.shown) {
            lab(bx, "AI Watch", 28, P.dim, 40, y, 400, LV_TEXT_ALIGN_LEFT);
            y += 44;
            lv_obj_t *wt = lab(bx, wc.text, 36, wc.level == PADDY_WATCH_FAIL ? P.err : wc.level == PADDY_WATCH_WARN ? P.warn : P.ok, 40, y, SW - 80, LV_TEXT_ALIGN_LEFT);
            lv_label_set_long_mode(wt, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_add_flag(wt, LV_OBJ_FLAG_USER_1);
            y += 56;
            lv_obj_t *ws = lab(bx, wc.sub, 28, P.dim, 40, y, SW - 80, LV_TEXT_ALIGN_LEFT);
            lv_label_set_long_mode(ws, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_add_flag(ws, LV_OBJ_FLAG_USER_1);
        }
    } else {
        const char *now = V7_INFO[in.id][0] ? V7_INFO[in.id][0] : in.sub, *next = V7_INFO[in.id][1] ? V7_INFO[in.id][1] : "";
        if (in.problem && G.st.alert_count > 0 && G.st.alerts[0].text[0]) now = G.st.alerts[0].text; /* the printer's own message */
        y += v7_irow(bx, y, "Right now", now);
        y += v7_irow(bx, y, "What next", next);
        snprintf(a, sizeof a, "%s / %s", tn, tb);
        y += v7_irow(bx, y, "Nozzle / bed", a);
    }
    const int by = SH - 24 - 96, bw3 = in.problem ? 400 : SW - 80;
    if (np > 1) { /* the page dots, just above the buttons */
        const int dw = 14, gap = 14, tw = np * dw + (np - 1) * gap;
        for (int i = 0; i < np; i++) box(bx, (SW - tw) / 2 + i * (dw + gap), by - 30, dw, dw, i == pg ? tone : P.line, dw / 2);
    }
    btn(bx, 40, by, bw3, 96, "Got it", 36, K_PRI, A_CLOSE, 0, 0);
    if (in.problem) btn(bx, 40 + bw3 + 40, by, SW - 80 - bw3 - 40, 96, "Error details", 36, K_NORM, A_V7ERR, 0, 0);
    (void)y; (void)rows;
}

__attribute__((noinline)) static void build_home_v7(lv_obj_t *r) {
    build_shell_v7(r, S_HOME);
    paddy_v7_info_t in;
    v7_info(&in);
    lv_color_t tone = v7_tone(in.tone);
    /* the title in the state's color, a pulsing dot to its right, the subtitle under it */
    int tx = CX0;
    if (V7_ISPLAY()) { v7_face(r, CX0, 28, 68, tone); tx += 84; }
    lv_obj_t *t = lab(r, in.title, 58, tone, tx, 16, 700, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_font(t, FB(60), 0);
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_CLIP);
    lv_point_t tw = {0, 0};
    lv_text_get_size(&tw, in.title, FB(60), 0, 0, 700, LV_TEXT_FLAG_NONE);
    /* the pulsing dot is the "i" button: tap for the details of this state (54 px circle, 88 px touch area) */
    int dd = V7_ISPLAY() ? 60 : 54;
    int ix = tx + tw.x + 20, iy = 22 + 36 - dd / 2 + 4;
    lv_obj_t *ib = btn(r, ix + dd / 2 - 44, iy + dd / 2 - 44, 88, 88, NULL, 0, K_ICON, A_V7INFO, 0, 0);
    lv_obj_set_style_bg_opa(ib, LV_OPA_TRANSP, 0);
    v7_dot(r, ix, iy, dd, tone, in.pulse);
    lab(r, "i", 34, on_fill(tone), ix, iy + (dd - 42) / 2, dd, LV_TEXT_ALIGN_CENTER);
    lv_obj_t *sb = lab(r, in.sub, 26, P.dim, tx, 100, CW - (tx - CX0), LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(sb, LV_LABEL_LONG_MODE_DOTS);
    if (G.view) view_tag(r, CX0 + CW - 270, 40, 170);
    /* the picture card */
    lv_obj_t *card_ = box(r, CX0, 130, 500, 416, s_look == PADDY_LOOK_PLAYFUL ? hx(0xfff8ef) : P.card, rr(22));
    lv_obj_set_style_border_width(card_, V7_ISPLAY() ? 4 : 1, 0);
    lv_obj_set_style_border_color(card_, V7_ISPLAY() ? (paddy_look_is_dark(s_look) ? hx(0x8a62a8) : hx(PLAY_NAVY)) : P.line, 0);
    v7_printer(card_, 500, 416, &in);
    lv_obj_t *tap = btn(r, CX0, 130, 500, 416, NULL, 0, K_ICON, A_GO, S_PRINTER, 0); /* a tap on the picture opens the printer's details */
    lv_obj_set_style_bg_opa(tap, LV_OPA_TRANSP, 0);
    v7_actions(r, &in);
    v7_strip(r, &in);
}

/* Cloud mode Home: watch only, so no controls, and the things you read from across the room are large. */
__attribute__((noinline)) static void build_home_cloud(lv_obj_t *r) {
    build_shell_v7(r, S_HOME);
    paddy_v7_info_t in;
    v7_info(&in);
    lv_color_t tone = v7_tone(in.tone);
    lv_obj_t *t = lab(r, in.title, 72, tone, CX0, 14, 640, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_font(t, FB(72), 0);
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_t *chip = box(r, CX0 + CW - 260, 36, 260, 46, P.card2, LV_RADIUS_CIRCLE);
    lab(chip, "Cloud mode", 26, P.dim, 0, 8, 260, LV_TEXT_ALIGN_CENTER);
    lv_obj_t *job = lab(r, G.st.job, 30, P.dim, CX0, 104, CW, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(job, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_t *c = box(r, CX0, 150, CW, 396, P.card, rr(22));
    bool timed = !in.problem && G.v.mode != PADDY_MODE_PAUSED && (in.strip == V7_STRIP_PROGRESS || in.strip == V7_STRIP_STEPS);
    if (timed) {
        lv_obj_t *tl = lab(c, "", 170, P.text, 30, 40, CW - 60, LV_TEXT_ALIGN_LEFT);
        lv_obj_set_style_text_font(tl, FB(170), 0);
        bound(tl, B_REMAINC, 0);
        lab(c, "left", 38, P.dim, 36, 240, 120, LV_TEXT_ALIGN_LEFT);
        bound(lab(c, "", 38, P.dim, 36, 300, CW / 2, LV_TEXT_ALIGN_LEFT), B_LAYERLINE, 4);
        lv_obj_t *pc = lab(c, "", 130, tone, CW - 390, 230, 360, LV_TEXT_ALIGN_RIGHT);
        lv_obj_set_style_text_font(pc, FB(130), 0);
        bound(pc, B_PCT, 0);
    } else { /* paused, a problem, or nothing printing: the printer's own words, large */
        lv_obj_t *m = labw(c, in.sub ? in.sub : "", 46, P.text, 30, 40, CW - 60);
        lv_obj_set_style_text_font(m, FB(46), 0);
        if (G.v.mode == PADDY_MODE_PAUSED || in.problem) lab(c, "Fix or resume it on the printer or in Bambu Handy.", 30, P.dim, 30, 330, CW - 60, LV_TEXT_ALIGN_LEFT);
    }
    const int by = 566;
    lv_obj_t *track = box(r, CX0, by, CW, 18, P.card2, 9);
    int pct = G.st.percent < 0 ? 0 : G.st.percent > 100 ? 100 : G.st.percent;
    if (pct > 0) box(track, 0, 0, CW * pct / 100 < 18 ? 18 : CW * pct / 100, 18, tone, 9);
    lv_obj_t *a = box(r, CX0, by + 36, CW / 2 - 8, 92, P.card, rr(18));
    bound(lab(a, "", 38, P.text, 24, 24, CW / 2 - 56, LV_TEXT_ALIGN_LEFT), B_LAYERLINE, 5);
    lv_obj_t *b = btn(r, CX0 + CW / 2 + 8, by + 36, CW / 2 - 8, 92, NULL, 0, K_ICON, A_LIGHT, 0, 0);
    lv_obj_set_style_radius(b, rr(18), 0);
    if (G.st.light) { lv_obj_set_style_bg_color(b, hx(0xffe27a), 0); lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0); }
    lab(b, G.st.light ? "Light on" : "Light off", 38, G.st.light ? hx(0x241a00) : P.text, 24, 24, CW / 2 - 56, LV_TEXT_ALIGN_LEFT);
}

/* ---------- Controls ---------- */

/* on: 0 plain, 1 heater (orange), 2 fans (accent), 3 light (yellow). A tile that is on is filled whole, dark text. */
static void v7_tile(lv_obj_t *r, int x, int y, int w, int h, int ic, const char *name, const char *val, int a, int v, int k, int on) {
    lv_obj_t *c = btn(r, x, y, w, h, NULL, 0, K_ICON, a, v, k);
    lv_obj_set_style_radius(c, rr(22), 0);
    lv_color_t tx = P.text, dm = P.dim, ibg = P.card2;
    if (on) {
        lv_color_t f = on == 1 ? hx(0xff9a63) : on == 3 ? hx(0xffe27a) : (paddy_look_is_playful(s_look) ? hx(0xff8fbb) : P.acc);
        tx = on == 1 ? hx(0x241006) : on == 3 ? hx(0x241a00) : (paddy_look_is_playful(s_look) ? hx(0x3a1030) : P.onacc);
        dm = lv_color_mix(tx, f, 180); ibg = lv_color_mix(hx(0x000000), f, 26);
        lv_obj_set_style_bg_color(c, f, 0);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    }
    lv_obj_t *ib = box(c, 18, 16, 100, 100, ibg, rr(26));
    v7_icon(ib, ic, 16, 16, 68, tx);
    lab(c, name, 34, dm, 20, 122, w - 36, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *vl = lab(c, val, 60, tx, 20, 168, w - 36, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_font(vl, strlen(val) > 6 ? FB(42) : FB(60), 0);
    lv_label_set_long_mode(vl, LV_LABEL_LONG_MODE_DOTS);
}

static const char *v7_speed_name(int s) {
    static const char *sn[4] = {"Silent", "Standard", "Sport", "Ludicrous"};
    return s >= 1 && s <= 4 ? sn[s - 1] : "Standard";
}

static void build_controls_v7(lv_obj_t *r) {
    build_shell_v7(r, S_CONTROLS);
    v7_page_head(r, "Controls", G.st.name, false);
    const int gap = 28, w = (CW - 2 * gap) / 3, h = 240, y0 = 140;
    char t[40], u[24];
    degs(u, sizeof u, G.v.nozzle_now);
    v7_tile(r, CX0, y0, w, h, I_THERMO, "Nozzle", u, A_HEAT, 0, 0, G.v.nozzle_target > 0 ? 1 : 0);
    degs(u, sizeof u, G.v.bed_now);
    v7_tile(r, CX0 + w + gap, y0, w, h, I_THERMO, "Heatbed", u, A_HEAT, 0, 1, G.v.bed_target > 0 ? 1 : 0);
    v7_tile(r, CX0 + 2 * (w + gap), y0, w, h, I_SPEED, "Speed", v7_speed_name(G.st.speed), A_GO, S_SPEED, 0, 0);
    v7_tile(r, CX0, y0 + h + gap, w, h, I_MOVE, "Motion", "XYZ", A_GO, S_MOVE, 0, 0);
    snprintf(t, sizeof t, "%d%%", G.st.fan_part);
    v7_tile(r, CX0 + w + gap, y0 + h + gap, w, h, I_FAN, "Fans", t, A_GO, S_FANS, 0, G.st.fan_part > 0 || G.st.fan_aux > 0 || G.st.fan_exhaust > 0 ? 2 : 0);
    v7_tile(r, CX0 + 2 * (w + gap), y0 + h + gap, w, h, I_BULB, "Light", G.st.light ? "On" : "Off", A_LIGHT, 0, 0, G.st.light ? 3 : 0);
}

/* A list of big options, one chosen: Speed. */
static void build_speed_v7(lv_obj_t *r) {
    build_shell_v7(r, S_CONTROLS);
    v7_page_head(r, "Speed", "How fast the printer works", true);
    static const char *sub[4] = {"Quietest", "The usual", "Faster", "Fastest, loudest"};
    int cur = G.st.speed >= 1 && G.st.speed <= 4 ? G.st.speed : 2;
    for (int i = 0; i < 4; i++) {
        lv_obj_t *o = btn(r, CX0, 130 + i * 116, CW, 98, NULL, 0, i + 1 == cur ? K_SEL : K_NORM, A_V7SPD, i + 1, 0);
        lv_obj_set_style_radius(o, rr(18), 0);
        lv_color_t fg = i + 1 == cur ? P.onacc : P.text;
        lab(o, v7_speed_name(i + 1), 38, fg, 32, 26, 400, LV_TEXT_ALIGN_LEFT);
        lab(o, sub[i], 28, i + 1 == cur ? P.onacc : P.dim, CW - 432, 32, 400, LV_TEXT_ALIGN_RIGHT);
    }
}

/* The fan icon: eight blades round a hub. With Animations on and the fan running, three lit blades travel round (no rotated layers: only the colors change). */
static void v7_fan_exec(void *var, int32_t v) {
    lv_obj_t *o = (lv_obj_t *)var;
    for (int i = 0; i < 8; i++) {
        lv_obj_t *d = lv_obj_get_child(o, i);
        if (!d) continue;
        int k = ((i - (int)v) % 8 + 8) % 8;
        lv_obj_set_style_bg_color(d, k < 3 ? P.acc : P.line, 0);
    }
}
static void v7_fan_icon(lv_obj_t *p, int x, int y, int sz, bool run) {
    lv_obj_t *c = holder(p, x, y, sz, sz);
    int cx = sz / 2, rad = sz / 2 - 12;
    static const int8_t dx[8] = {0, 71, 100, 71, 0, -71, -100, -71}, dy[8] = {-100, -71, 0, 71, 100, 71, 0, -71};
    for (int i = 0; i < 8; i++) box(c, cx + dx[i] * rad / 100 - 10, cx + dy[i] * rad / 100 - 10, 20, 20, i < 3 && run ? P.acc : P.line, 10);
    box(c, cx - 12, cx - 12, 24, 24, run ? P.text : P.dim, 12);
    if (run && G.pf.anim) {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, c);
        lv_anim_set_exec_cb(&a, v7_fan_exec);
        lv_anim_set_values(&a, 0, 8);
        lv_anim_set_duration(&a, 900);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);
    }
}
static void build_fans_v7(lv_obj_t *r) {
    build_shell_v7(r, S_CONTROLS);
    v7_page_head(r, "Fans", "Part cooling fan", true);
    char t[24];
    snprintf(t, sizeof t, "%d%%", G.st.fan_part);
    lv_obj_t *c = box(r, CX0, 130, CW, 150, P.card, rr(22));
    lab(c, "Part fan", 28, P.dim, 32, 22, 300, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *v = lab(c, t, 80, P.text, 32, 52, 400, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_font(v, FB(100), 0);
    v7_fan_icon(c, CW - 32 - 110, 20, 110, G.st.fan_part > 0);
    static const int pcts[5] = {0, 25, 50, 75, 100};
    int bw = (CW - 4 * 28) / 5;
    for (int i = 0; i < 5; i++) {
        char b[8];
        snprintf(b, sizeof b, i == 0 ? "Off" : "%d%%", pcts[i]);
        lv_obj_t *o = btn(r, CX0 + i * (bw + 28), 308, bw, 116, b, 38, G.st.fan_part == pcts[i] ? K_SEL : K_NORM, A_V7FAN, pcts[i], 0);
        lv_obj_set_style_radius(o, rr(22), 0);
        if (G.st.fan_part == pcts[i]) lv_obj_set_style_text_color(lv_obj_get_child(o, 0), P.onacc, 0);
    }
    lab(r, "The aux and exhaust fans are set by the printer.", 26, P.dim, CX0, 450, CW, LV_TEXT_ALIGN_LEFT);
}

/* ---------- Filament ---------- */

/* A plain color word for a spool color (the server sends only the hex). */
static void v7_color_name(uint32_t rgb, char *out, size_t n) {
    int r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b), d = mx - mn;
    const char *w;
    if (mx < 50) w = "Black";
    else if (d < 28) w = mx > 205 ? "White" : "Gray";
    else {
        int h; /* degrees */
        if (mx == r) h = 60 * (g - b) / d; else if (mx == g) h = 120 + 60 * (b - r) / d; else h = 240 + 60 * (r - g) / d;
        if (h < 0) h += 360;
        w = h < 15 || h >= 345 ? "Red" : h < 40 ? "Orange" : h < 70 ? "Yellow" : h < 165 ? "Green" : h < 200 ? "Teal" : h < 260 ? "Blue" : h < 300 ? "Purple" : "Pink";
    }
    snprintf(n ? out : out, n, "%s", w);
}

static void build_filaments_v7(lv_obj_t *r) {
    build_shell_v7(r, S_FILAMENTS);
    int n = G.st.tray_count > 4 ? 4 : G.st.tray_count;
    bool ext = ext_shown();
    int cols = n + (ext ? 1 : 0);
    int act = -1;
    for (int i = 0; i < n; i++) if (G.st.trays[i].active) act = i;
    int sel = G.fil_sel;
    if (sel < 0 || sel >= cols) sel = act >= 0 ? act : 0; /* until a spool is tapped: the one in the nozzle */
    const paddy_tray_t *cur = cols == 0 ? NULL : (sel < n ? &G.st.trays[sel] : &G.st.ext);
    char sub[48];
    if (cols == 0) snprintf(sub, sizeof sub, "No AMS found"); else if (act >= 0) snprintf(sub, sizeof sub, "Slot %d is in the nozzle", G.st.trays[act].slot + 1); else snprintf(sub, sizeof sub, "Nozzle is empty");
    v7_page_head(r, "Filament", sub, false);
    if (cols == 0) {
        lab(r, "Filament shows here when the printer reports one.", 28, P.dim, CX0, 300, CW, LV_TEXT_ALIGN_CENTER);
        return;
    }
    const int y0 = 130, h = 540, gap = 12, sw = (470 - gap * (cols - 1)) / cols;
    for (int i = 0; i < cols; i++) {
        const paddy_tray_t *t = i < n ? &G.st.trays[i] : &G.st.ext;
        bool has = t->type[0] && strlen(t->color) >= 7 && t->color[0] == '#';
        lv_obj_t *c = btn(r, CX0 + i * (sw + gap), y0, sw, h, NULL, 0, K_ICON, A_SLOT, i, 0);
        lv_obj_set_style_radius(c, rr(22), 0);
        lv_obj_set_style_bg_color(c, P.card, 0);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(c, 3, 0);
        lv_obj_set_style_border_color(c, i == sel ? P.acc : P.card, 0);
        uint32_t rgb = has ? (uint32_t)strtoul(t->color + 1, NULL, 16) : 0x2b2b2e;
        lv_obj_t *sp = box(c, (sw - 6 - 56) / 2, 22, 56, h - 22 - 112, hx(rgb), 28);
        if (!has) { lv_obj_set_style_border_width(sp, 2, 0); lv_obj_set_style_border_color(sp, P.dim, 0); }
        else box(sp, 0, 0, 56, (h - 22 - 112) / 2, lv_color_mix(hx(0xffffff), hx(rgb), 40), 28); /* the sheen */
        lv_obj_t *m = lab(c, has ? t->type : "-", 26, P.text, 0, h - 94, sw - 6, LV_TEXT_ALIGN_CENTER);
        lv_obj_set_style_text_font(m, strlen(t->type) > 3 ? F(22) : FB(30), 0);
        char rm[16];
        if (has && t->remain >= 0) snprintf(rm, sizeof rm, "%d%%", t->remain); else snprintf(rm, sizeof rm, i < n ? "Slot %d" : "Ext", i < n ? t->slot + 1 : 0);
        lab(c, rm, 22, P.dim, 0, h - 54, sw - 6, LV_TEXT_ALIGN_CENTER);
    }
    /* the detail panel */
    int px = CX0 + 470 + 26, pw = CW - 470 - 26;
    lv_obj_t *pn = box(r, px, y0, pw, h, P.card, rr(22));
    bool has = cur->type[0] && strlen(cur->color) >= 7 && cur->color[0] == '#';
    uint32_t rgb = has ? (uint32_t)strtoul(cur->color + 1, NULL, 16) : 0x2b2b2e;
    box(pn, 26, 26, 64, 64, hx(rgb), 32);
    lv_obj_t *nm = lab(pn, has ? cur->type : "Empty slot", 42, P.text, 110, 20, pw - 130, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_font(nm, FB(42), 0);
    char d[96];
    bool innoz = cur->active;
    if (!has) snprintf(d, sizeof d, "No spool in this slot");
    else {
        char cn[24];
        v7_color_name(rgb, cn, sizeof cn);
        char rm[16] = "";
        if (cur->remain >= 0) snprintf(rm, sizeof rm, "%d%%", cur->remain);
        (void)rm;
        snprintf(d, sizeof d, "%s · %s", cn, innoz ? "in nozzle" : "ready");
    }
    labw(pn, d, 24, P.dim, 110, 68, pw - 130); /* wraps to a second line when it is long */
    if (has && cur->humidity > 0) { /* the big humidity block: a percent in blue, the word, a meter colored by level */
        int w2 = v7_hum_word(cur->humidity), pc = v7_hum_pct(cur->humidity);
        lv_color_t lc = w2 == 4 ? hx(0xff5b4d) : w2 == 3 ? hx(0xffb020) : P.cool;
        char hn[12];
        snprintf(hn, sizeof hn, "~%d%%", pc);
        lv_obj_t *nl = lab(pn, hn, 100, P.cool, 26, 112, pw - 52, LV_TEXT_ALIGN_LEFT);
        lv_obj_set_style_text_font(nl, FB(100), 0);
        lv_obj_t *wl = lab(pn, v7_hum_text(w2), 42, lc, 26, 226, pw - 52, LV_TEXT_ALIGN_LEFT);
        lv_obj_set_style_text_font(wl, FB(42), 0);
        lv_obj_t *meter = box(pn, 26, 284, pw - 52, 14, P.card2, 7);
        box(meter, 0, 0, (pw - 52) * (pc > 100 ? 100 : pc) / 100, 14, lc, 7);
        char hm[96], tt[24];
        degs(tt, sizeof tt, (int)(cur->temp + 0.5));
        if (cur->temp > 0) snprintf(hm, sizeof hm, "Humidity inside the AMS · %s", tt); else snprintf(hm, sizeof hm, "Humidity inside the AMS");
        lab(pn, hm, 22, P.dim, 26, 308, pw - 52, LV_TEXT_ALIGN_LEFT);
    }
    /* Load and Unload: the server has no command for them yet, so they are drawn but dimmed */
    int bw2 = (pw - 52 - 28) / 2;
    lv_obj_t *lb = v7_btn(pn, 26, h - 26 - 116, bw2, 116, I_DOWN, "Load", 30, K_PRI, A_CLOSE, 0, 0);
    lv_obj_t *ub = v7_btn(pn, 26 + bw2 + 28, h - 26 - 116, bw2, 116, I_UP, "Unload", 30, K_NORM, A_CLOSE, 0, 0);
    lv_obj_t *dim = box(pn, 26, h - 26 - 116, bw2 * 2 + 28, 116, P.card, rr(24)); /* dims both buttons without an opacity layer */
    lv_obj_set_style_bg_opa(dim, LV_OPA_60, 0);
    lv_obj_remove_flag(dim, LV_OBJ_FLAG_CLICKABLE);
    lab(pn, "Not on the printer yet", 22, P.dim, 26, h - 26 - 116 - 36, pw - 52, LV_TEXT_ALIGN_LEFT);
}

/* ---------- Settings (the menu) ---------- */

/* ---------- Wi-Fi ---------- */

static void build_wifi_v7(lv_obj_t *r) {
    build_shell_v7(r, S_SETTINGS);
    v7_page_head(r, "Wi-Fi", NULL, true);
    bool joined = G.wifi_up;
    bool linkok = online_ok() && G.link == PADDY_LINK_LIVE;
    lv_color_t c1 = joined ? P.ok : P.err;
    lv_obj_t *c = box(r, CX0, 120, CW, 150, P.card, rr(22));
    lv_obj_t *ib = box(c, 28, 28, 94, 94, joined ? lv_color_mix(P.ok, P.card, 60) : lv_color_mix(P.err, P.card, 60), rr(24));
    v7_icon(ib, I_WIFI, 15, 15, 64, c1);
    lv_obj_t *nm = lab(c, joined ? (G.net.ssid[0] ? G.net.ssid : "Connected") : "Not connected", 38, joined ? P.text : P.err, 146, 28, CW - 176, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_font(nm, FB(30), 0);
    lv_label_set_long_mode(nm, LV_LABEL_LONG_MODE_DOTS);
    char sg[96];
    if (joined) snprintf(sg, sizeof sg, "%s%s%s", G.net.ssid[0] ? "Signal " : "", G.net.ssid[0] ? f_signal_word(G.net.rssi) : "Paddy is online", G.net.ip[0] ? " · " : ""), strncat(sg, G.net.ip, sizeof sg - strlen(sg) - 1); else snprintf(sg, sizeof sg, "Paddy cannot reach your Wi-Fi");
    lab(c, sg, 28, P.dim, 146, 84, CW - 176, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *p = box(r, CX0, 288, CW, 96, P.card, rr(22));
    v7_icon(p, linkok ? I_CHECK : I_WARN, 36, 24, 48, linkok ? P.ok : P.err);
    lv_obj_t *pl = lab(p, "Printer link", 34, P.text, 110, 28, 400, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_font(pl, FB(30), 0);
    lab(p, linkok ? "Connected" : "No link", 32, linkok ? P.ok : P.err, CW - 28 - 300, 28, 300, LV_TEXT_ALIGN_RIGHT);
    lab(r, G.wifi_scan == 1 ? "Networks (looking...)" : "Networks", 26, P.dim, CX0 + 8, 404, 600, LV_TEXT_ALIGN_LEFT);
    { /* the joined network first (outlined), then the networks the unit found, strongest first; the list scrolls */
        lv_obj_t *lst = holder(r, CX0, 438, CW, 138);
        lv_obj_add_flag(lst, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(lst, LV_DIR_VER);
        int ry = 0;
        for (int i = -1; i < G.wifi_n; i++) {
            const char *nm2 = i < 0 ? G.net.ssid : G.wifi_ssid[i];
            if (!nm2[0] || (i >= 0 && !strcmp(nm2, G.net.ssid))) continue;
            lv_obj_t *row = btn(lst, 0, ry, CW, 64, NULL, 0, K_NORM, i < 0 ? A_SETUP : A_WIFIPICK, i, 0); /* a tap opens the join page with this name filled in */
            lv_obj_set_style_radius(row, rr(18), 0);
            if (i < 0) { lv_obj_set_style_border_width(row, 3, 0); lv_obj_set_style_border_color(row, P.acc, 0); }
            v7_icon(row, I_WIFI, 20, 12, 40, i < 0 ? P.acc : P.dim);
            lv_obj_t *rn = lab(row, nm2, 30, P.text, 76, 14, CW - 300, LV_TEXT_ALIGN_LEFT);
            lv_label_set_long_mode(rn, LV_LABEL_LONG_MODE_DOTS);
            if (i < 0) lab(row, "Joined", 26, P.dim, CW - 28 - 200, 18, 200, LV_TEXT_ALIGN_RIGHT);
            else lab(row, f_signal_word(G.wifi_rssi[i]), 26, P.dim, CW - 28 - 200, 18, 200, LV_TEXT_ALIGN_RIGHT);
            ry += 72;
        }
    }
    const int bw = (CW - 28) / 2, by = PADDY_H - 26 - 104;
    v7_btn(r, CX0, by, bw, 104, I_RETRY, "Rescan", 36, K_PRI, A_WIFISCAN, 0, 0);
    btn(r, CX0 + bw + 28, by, bw, 104, "Add network", 36, K_NORM, A_SETUP, 0, 0);
}

/* Firmware updates waiting: the printer's (the server reports it) and this screen's own. */
static int v7_fw_count(void) { return (G.st.firmware_new[0] ? 1 : 0) + (G.ota.state == PADDY_OTA_AVAILABLE && !G.view ? 1 : 0); }

static void v7_fw_card(lv_obj_t *r, int x, int w, const char *title, const char *cur, const char *nw, bool tab5) {
    const lv_color_t blue = P.cool;
    lv_obj_t *c = box(r, x, 140, w, 440, P.card, rr(22));
    lab(c, title, 34, P.text, 24, 22, w - 48, LV_TEXT_ALIGN_LEFT);
    lab(c, "Installed", 22, P.dim, 24, 90, w - 48, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *cl = lab(c, cur[0] ? cur : "-", 30, P.text, 24, 118, w - 48, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(cl, LV_LABEL_LONG_MODE_DOTS);
    if (nw[0]) {
        lab(c, "New version", 22, P.dim, 24, 170, w - 48, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *nl = lab(c, nw, 30, blue, 24, 198, w - 48, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(nl, LV_LABEL_LONG_MODE_DOTS);
    } else lab(c, "Up to date", 30, P.ok, 24, 170, w - 48, LV_TEXT_ALIGN_LEFT);
    if (tab5) {
        bool loading = G.ota.state == PADDY_OTA_LOADING || G.ota.state == PADDY_OTA_RESTART;
        if (loading) { /* the blue bar (the calm full screen covers it while the update installs) */
            lv_obj_t *bar = box(c, 24, 280, w - 48, 18, P.card2, 9);
            box(bar, 0, 0, (w - 48) * (G.ota.pct < 0 ? 0 : G.ota.pct > 100 ? 100 : G.ota.pct) / 100, 18, blue, 9);
        }
        if (G.ota.state == PADDY_OTA_AVAILABLE && !G.view) {
            lv_obj_t *u = btn(c, 24, 316, w - 48, 104, "Update", 38, K_PRI, A_ASK, C_FWTAB, 0);
            lv_obj_set_style_bg_color(u, blue, 0);
        } else if (!G.view && !loading) btn(c, 24, 316, w - 48, 104, "Check for update", 34, K_NORM, A_OTA, 0, 0);
    } else { /* Paddy has no command to install printer firmware: view only */
        lv_obj_t *n = labw(c, nw[0] ? "A new version is ready. Install it on the printer or in Bambu Studio." : "Nothing to do here.", 26, P.dim, 24, 260, w - 48);
        (void)n;
        if (nw[0]) lab(c, busy() ? "Not while a print runs." : "Paddy cannot install it yet.", 24, P.dim, 24, 380, w - 48, LV_TEXT_ALIGN_LEFT);
    }
}

static void build_firmware_v7(lv_obj_t *r) {
    build_shell_v7(r, S_SETTINGS);
    v7_page_head(r, "Firmware", "Updates for the printer and this screen", true);
    const int w = (CW - 28) / 2;
    v7_fw_card(r, CX0, w, "Printer", G.st.firmware, G.st.firmware_new, false);
    v7_fw_card(r, CX0 + w + 28, w, "This screen", G.ota.state == PADDY_OTA_CURRENT ? "Newest software" : "This Tab5", G.ota.state == PADDY_OTA_AVAILABLE && !G.view ? (G.ota.text[0] ? G.ota.text : "New software") : "", true);
}

/* One row of the Settings list: a 52 px icon box, the label, a value on the right and a chevron (92 px tall). */
static lv_obj_t *v7_row(lv_obj_t *p, int y, const char *sym, const char *name, const char *val, int a, int v, bool pill, int count) {
    lv_obj_t *b = btn(p, 0, y, CW, 92, NULL, 0, K_ICON, a, v, 0);
    lv_obj_set_style_radius(b, rr(18), 0);
    lv_obj_set_style_bg_color(b, P.card, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_t *ib = box(b, 28, 20, 52, 52, P.card2, rr(14));
    lab(ib, sym, 30, P.dim, 0, 10, 52, LV_TEXT_ALIGN_CENTER);
    lab(b, name, 32, P.text, 104, 26, CW - 420, LV_TEXT_ALIGN_LEFT);
    int rx = CW - 28 - 30;
    v7_icon(b, I_CHEV, rx, 31, 30, P.dim);
    if (pill && count > 0) {
        lv_obj_t *pl = box(b, rx - 16 - 50, 22, 50, 48, P.cool, 24);
        char cn[4]; snprintf(cn, sizeof cn, "%d", count);
        lab(pl, cn, 30, hx(0xffffff), 0, 6, 50, LV_TEXT_ALIGN_CENTER);
    } else if (val && val[0]) {
        lv_obj_t *vl = lab(b, val, 26, P.dim, CW - 28 - 30 - 16 - 300, 32, 300, LV_TEXT_ALIGN_RIGHT);
        lv_label_set_long_mode(vl, LV_LABEL_LONG_MODE_DOTS);
    }
    return b;
}

static void build_settings_v7(lv_obj_t *r) {
    build_shell_v7(r, S_SETTINGS);
    v7_page_head(r, "Settings", NULL, false);
    lv_obj_t *list = holder(r, CX0, 112, CW, PADDY_H - 112); /* scrolls */
    lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_style_pad_bottom(list, 20, 0);
    const int step = 110;
    int y = 4;
    int nfw = v7_fw_count();
    char fv[24];
    snprintf(fv, sizeof fv, "%s", nfw ? "" : "Up to date");
    bool wok = online_ok() && G.link == PADDY_LINK_LIVE;
    v7_row(list, y, LV_SYMBOL_WIFI, "Wi-Fi", wok ? "Connected" : "No link", A_GO, S_WIFI, false, 0); y += step;
    v7_row(list, y, LV_SYMBOL_EYE_OPEN, "Display", "Brightness, saver", A_GO, S_DISPLAY, false, 0); y += step;
    v7_row(list, y, LV_SYMBOL_VOLUME_MAX, "Sounds & units", G.pf.units == PADDY_UNITS_F ? "Fahrenheit" : "Celsius", A_GO, S_SOUNDS, false, 0); y += step;
    { char tv[40]; snprintf(tv, sizeof tv, "%s \xC2\xB7 %s", paddy_style_name(G.pf.style), paddy_appearance_name(G.pf.theme)); v7_row(list, y, LV_SYMBOL_TINT, "Theme", tv, A_GO, S_DISPLAY, false, 0); y += step; }
    v7_row(list, y, LV_SYMBOL_SETTINGS, "Calibration", "View only", A_CLOSE, 0, false, 0); y += step;
    v7_row(list, y, LV_SYMBOL_DOWNLOAD, "Firmware", fv, A_GO, S_FIRMWARE, true, nfw); y += step;
    v7_row(list, y, LV_SYMBOL_KEYBOARD, "Language", "English", A_CLOSE, 0, false, 0); y += step;
    lab(list, "More", 34, P.dim, 8, y + 14, 400, LV_TEXT_ALIGN_LEFT);
    y += 64;
    static const struct { const char *sym, *name; int s; } more[] = {
        {LV_SYMBOL_WIFI, "Printer & server", S_NETWORK}, {LV_SYMBOL_LIST, "Queue", S_QUEUE}, {LV_SYMBOL_LIST, "Library", S_LIBRARY},
        {LV_SYMBOL_DIRECTORY, "Find models", S_FIND}, {LV_SYMBOL_VIDEO, "Timelapse", S_TIMELAPSE}, {LV_SYMBOL_FILE, "History", S_HISTORY},
        {LV_SYMBOL_IMAGE, "Photos", S_PHOTOS}, {LV_SYMBOL_DOWNLOAD, "Costs", S_COSTS}, {LV_SYMBOL_EDIT, "Maintenance", S_MAINT},
        {LV_SYMBOL_BELL, "Activity", S_ACTIVITY}, {LV_SYMBOL_SHUFFLE, "Move & extrude", S_MOVE}, {LV_SYMBOL_EYE_OPEN, "Details", S_DETAILS},
        {LV_SYMBOL_OK, "Sign-ins", S_DEVICES}, {LV_SYMBOL_BELL, "Alert people", S_PEOPLE}, {LV_SYMBOL_EYE_CLOSE, "Wake when near", S_PRESENCE},
        {LV_SYMBOL_CHARGE, "Health", S_HEALTH}, {LV_SYMBOL_LIST, "Printers", S_PRINTERS}, {LV_SYMBOL_NEXT, "Skip objects", S_OBJECTS},
        {"i", "Print tips", S_TIPS}, {"i", "About", S_ABOUT}};
    for (size_t i = 0; i < sizeof more / sizeof more[0]; i++) {
        if (more[i].s == S_PRESENCE && G.pres_state == PADDY_PSTATE_UNAVAILABLE) continue;
        lv_obj_t *b = v7_row(list, y, more[i].sym, more[i].s == S_PEOPLE && G.st.alerts_to[0] ? "Alerts" : more[i].name, "", A_GO, more[i].s, false, 0);
        bool news = (more[i].s == S_NETWORK && ((G.ota.state == PADDY_OTA_AVAILABLE && !G.view) || G.st.firmware_new[0])) || (more[i].s == S_DEVICES && FT.pend_n > 0);
        if (news) dot(b, CW - 28 - 30 - 40, 38, 16, P.warn);
        y += step;
    }
    lab(list, "Clean screen and Help are in the Help button on each page.", 22, P.dim, 8, y + 4, CW - 16, LV_TEXT_ALIGN_LEFT);
    btn(list, 0, y + 40, CW, 92, "Clean screen", 32, K_NORM, A_CLEAN, 0, 0);
    btn(list, 0, y + 40 + step, CW, 92, "Help", 32, K_NORM, A_HELPLIST, 0, 0);
}

/* ---------- Messages ---------- */

static void build_messages_v7(lv_obj_t *r) {
    build_shell_v7(r, S_NOTICES);
    v7_page_head(r, "Messages", NULL, false);
    int y = 130, rows = 0;
    paddy_v7_info_t in;
    v7_info(&in);
    if (in.problem && in.id != V7_OFFLINE) { /* what the front page is saying, with a way to the detail */
        lv_obj_t *c = btn(r, CX0, y, CW, 112, NULL, 0, K_ICON, A_GO, S_WHAT, 0);
        lv_obj_set_style_radius(c, rr(22), 0);
        v7_icon(c, I_WARN, 28, 30, 52, v7_tone(in.tone));
        lv_obj_t *t = lab(c, in.title, 34, P.text, 110, 18, CW - 150, LV_TEXT_ALIGN_LEFT);
        lv_obj_set_style_text_font(t, FB(30), 0);
        lab(c, in.sub, 26, P.dim, 110, 64, CW - 150, LV_TEXT_ALIGN_LEFT);
        y += 124; rows++;
    }
    for (int i = 0; i < G.st.alert_count && rows < 4; i++, rows++) {
        const paddy_notice_t *a = &G.st.alerts[i];
        lv_obj_t *c = box(r, CX0, y, CW, 112, P.card, rr(22));
        v7_icon(c, I_BELL, 28, 30, 52, P.warn);
        lv_obj_t *t = lab(c, a->text, 28, P.text, 110, 16, CW - 150, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
        char code[32];
        snprintf(code, sizeof code, "Code %s", a->code);
        lab(c, code, 24, P.dim, 110, 64, CW - 150, LV_TEXT_ALIGN_LEFT);
        y += 124;
    }
    for (int i = 0; i < G.st.issue_count && i < 3 && rows < 4; i++, rows++) {
        lv_obj_t *c = box(r, CX0, y, CW, 112, P.card, rr(22));
        bool bad = !strcmp(G.st.issues[i].level, "bad");
        v7_icon(c, I_WARN, 28, 30, 52, bad ? P.err : P.warn);
        lv_obj_t *t = lab(c, G.st.issues[i].title, 28, P.text, 110, 16, CW - 150, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
        lab(c, G.st.issues[i].sub, 24, P.dim, 110, 64, CW - 150, LV_TEXT_ALIGN_LEFT);
        y += 124;
    }
    if (rows == 0) {
        v7_icon(r, I_CHECK, CX0 + CW / 2 - 40, 240, 80, P.ok);
        lab(r, "No messages", 40, P.text, CX0, 340, CW, LV_TEXT_ALIGN_CENTER);
        lab(r, "Problems and notices from the printer show here.", 26, P.dim, CX0, 396, CW, LV_TEXT_ALIGN_CENTER);
    }
}

/* ---------- What happened ---------- */

static void build_help_v7(lv_obj_t *r) {
    build_shell_v7(r, S_NOTICES);
    paddy_v7_info_t in;
    v7_info(&in);
    int id = (int)in.id;
    paddy_v7_help_t h;
    if (!paddy_v7_help((paddy_v7_id_t)id, &h)) { v7_page_head(r, "What happened", "Nothing to report", true); return; }
    v7_page_head(r, "What happened", NULL, true);
    lv_color_t tone = v7_tone(in.tone);
    lv_obj_t *c = box(r, CX0, 124, CW, 150, P.card, rr(22));
    v7_icon(c, I_WARN, 28, 34, 66, tone);
    lv_obj_t *t = lab(c, h.title, 40, P.text, 120, 20, CW - 150, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_font(t, FB(42), 0);
    lv_obj_t *w = labw(c, h.why, 26, P.dim, 120, 72, CW - 150);
    lv_obj_set_height(w, 70);
    lv_label_set_long_mode(w, LV_LABEL_LONG_MODE_DOTS);
    char code[40];
    if (G.st.error_code[0]) snprintf(code, sizeof code, "Code %s", G.st.error_code); else code[0] = 0;
    if (code[0]) lab(r, code, 24, P.dim, CX0, 284, CW, LV_TEXT_ALIGN_LEFT);
    for (int i = 0; i < 3; i++) {
        int y = 322 + i * 110;
        lv_obj_t *s = box(r, CX0, y, CW, 98, P.card, rr(18));
        lv_obj_t *nb = box(s, 22, 21, 56, 56, P.card2, LV_RADIUS_CIRCLE);
        char nn[4] = {(char)('1' + i), 0};
        lab(nb, nn, 32, tone, 0, 10, 56, LV_TEXT_ALIGN_CENTER);
        lv_obj_t *l = lab(s, h.steps[i], 32, P.text, 106, 30, CW - 140, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    }
}

static void v7_page_head_fwd(lv_obj_t *p, const char *title) { v7_page_head(p, title, NULL, true); }

/* ---------- the live view inside the shell (the mockup's Live view page); Full screen opens build_camera_full ---------- */
static void build_camera(lv_obj_t *r) {
    if (G.cam_fs) { build_camera_full(r); return; }
    build_shell_v7(r, S_CAMERA);
    v7_page_head(r, "Live view", NULL, true);
    const int fy = 116, fh = 560, sw = 340, gap = 26, fw = CW - sw - gap;
    lv_obj_t *feed = box(r, CX0, fy, fw, fh, P.card, rr(22));
    if (G.cam) {
        lv_obj_t *img = lv_image_create(feed);
        place_cam(img, fw, fh, false);
        G.cam_prev = img;
    } else {
        cam_wait(feed, fw, fh, 28);
    }
    lv_obj_t *live = box(feed, 22, 20, 104, 40, hx(0xc62828), rr(10));
    dot(live, 12, 15, 10, hx(0xffffff));
    lab(live, "LIVE", 22, hx(0xffffff), 30, 6, 70, LV_TEXT_ALIGN_LEFT);
    const int bh = 104, sx = CX0 + fw + gap; /* the mockup: 104 px buttons, 14 px apart, 340 px wide, at the top of the 560 px column */
    lv_obj_t *b = v7_btn(r, sx, fy, sw, bh, I_CAM, "Snapshot", 36, K_PRI, A_CLOSE, 0, 0);
    disable(b); /* the server has no call for a picture from this screen yet: view only */
    v7_btn(r, sx, fy + (bh + 14), sw, bh, I_FILM, "Timelapse", 36, K_NORM, A_GO, S_TIMELAPSE, 0); /* the recordings */
    bool on = G.st.light;
    lv_obj_t *lb = v7_btn(r, sx, fy + 2 * (bh + 14), sw, bh, I_BULB, "Light", 36, K_NORM, A_LIGHT, 0, 0);
    if (on) { lv_obj_set_style_bg_color(lb, hx(0xffe27a), 0); lv_obj_set_style_bg_opa(lb, LV_OPA_COVER, 0); lv_obj_set_style_border_width(lb, 0, 0); }
    if (on) for (uint32_t i = 0; i < lv_obj_get_child_count(lb); i++) { lv_obj_t *c = lv_obj_get_child(lb, (int32_t)i); lv_obj_set_style_text_color(c, hx(0x241706), 0); lv_obj_set_style_line_color(c, hx(0x241706), 0); }
    if (G.view) disable(lb);
    v7_btn(r, sx, fy + 3 * (bh + 14), sw, bh, I_FULL, "Full screen", 36, K_NORM, A_CAMFS, 1, 0);
}
static void cam_exit_icon(lv_obj_t *o) { v7_icon(o, I_SHRINK, 22, 22, 44, P.text); }
