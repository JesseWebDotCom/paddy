/* The v26 home (design/mockups/home-v26.html). That file draws every frame on a 680 x 382 canvas; this one draws it at the real 1280 x 720
 * (x1.88, SC()). Pages: 0 main (printing, warming, ready, done, warning, error), 1 printer, 2 print, 3 camera; swipe turns them and the dots
 * in the header say where you are. The screen is tinted by state; a warning is all orange and an error all red, both pulsing.
 * Included by paddy_ui.c, after build_print_top. */

#define SC(v) (((v) * 188 + 50) / 100)

enum { VS_PRINT, VS_WARM, VS_PAUSED, VS_WARN, VS_ERR, VS_DONE, VS_FAILED, VS_READY };
enum { V_PRINTER, V_FLAME, V_CLOCK, V_DOOR, V_HAND, V_PAUSE, V_STOP, V_CHECK, V_TRI, V_OCT, V_READY, V_ERASER, V_SQSQ, V_CLUB, V_NOZZLE, V_BED, V_FAN };
enum { VP_MAIN, VP_PRINTER, VP_PRINT, VP_CAM };

static lv_obj_t *v_icon(lv_obj_t *p, int kind, int x, int y, int s, lv_color_t c, bool pulse);
static lv_obj_t *v_ring(lv_obj_t *p, int x, int y, int w, int h, lv_color_t c, int bw, int rad);
/* a label in the bold weight */
static lv_obj_t *labb(lv_obj_t *p, const char *t, int px, lv_color_t c, int x, int y, int w, lv_text_align_t al) {
    lv_obj_t *l = lab(p, t, px, c, x, y, w, al);
    lv_obj_set_style_text_font(l, FB(px), 0);
    return l;
}

/* ---- the style: every color, radius, border and shadow of the polished look (design/mockups/home-v27-polished.html) in one table per theme.
 * A restyle is a change to these two tables (help/style-table.json is the shared source for the web app). ---- */
typedef struct {
    uint32_t bg0, bg1;             /* the screen, top to bottom */
    uint32_t card0, card1, border; /* the top card: top and bottom of its fill, its 1 px border */
    uint32_t row0, row1, row_border; /* an instruction row */
    uint32_t text, muted, track;   /* text, quiet text, the bar's empty track */
    uint32_t btn0, btn1, btn_border;
    uint32_t acc_print, acc_warm, acc_done, acc_ready, acc_failed; /* the status color of each state */
    uint32_t warn0, warn1, err0, err1;                             /* the cards that fill orange or red */
    uint32_t c_red, c_amber, c_blue, c_green;                      /* icon colors by meaning */
    uint32_t shadow;
    uint8_t shadow_opa;
    int radius, bw, shadow_w, shadow_y;                            /* at 1280 px: 16 px radius = 30, 1 px border = 2 */
} v_style_t;
static const v_style_t V_DARK = {0x111720, 0x0c1017, 0x1b2533, 0x171d27, 0x303b4b, 0x1a222d, 0x171d26, 0x2a3441, 0xf5f7fa, 0xa4afbe, 0x283241, 0x202833, 0x202833, 0x3a414b,
    0x4b9aff, 0xffb020, 0x2fbf71, 0xaab4c8, 0xff5a4f, 0xf29a1c, 0xd97706, 0xe8483d, 0xc0261b, 0xff5a4f, 0xffb020, 0x4d9bff, 0x2fbf71, 0x000000, 90, 12, 2, 24, 12};
static const v_style_t V_LIGHT = {0xeef3fb, 0xe4ebf6, 0xffffff, 0xf8fafd, 0xd3dbe8, 0xffffff, 0xfafcff, 0xdbe2ee, 0x121722, 0x5b667a, 0xdfe5f0, 0xffffff, 0xffffff, 0xd5dce9,
    0x0a6cff, 0xc77a00, 0x14803d, 0x44506a, 0xd3322a, 0xf29a1c, 0xd97706, 0xe8483d, 0xc0261b, 0xd3322a, 0xc77a00, 0x0a6cff, 0x14803d, 0x1e325a, 40, 12, 2, 24, 12};
static const v_style_t *V = &V_DARK;

typedef struct { uint32_t acc, bg0, bg1, card0, card1, border; bool filled; } v_pal_t; /* one state: its color, and what the top card is filled with */
/* the colors that change with the theme (read all over the page code) */
static lv_color_t v_txt, v_dimc, v_rowc;
static lv_opa_t v_rowo;
static bool v_dark;

static v_pal_t v_pal(int vs) {
    v_pal_t p = {V->acc_print, V->bg0, V->bg1, V->card0, V->card1, V->border, false};
    switch (vs) {
    case VS_WARM: case VS_PAUSED: p.acc = V->acc_warm; break;
    case VS_WARN: p.acc = V->c_amber; p.card0 = lv_color_to_u32(lv_color_mix(hx(V->c_amber), hx(V->card0), 46)) & 0xffffff; p.card1 = lv_color_to_u32(lv_color_mix(hx(V->c_amber), hx(V->card1), 30)) & 0xffffff; p.border = lv_color_to_u32(lv_color_mix(hx(V->c_amber), hx(V->border), 130)) & 0xffffff; break; /* the same card, tinted, with an amber stripe */
    case VS_ERR: p.acc = V->c_red; p.card0 = lv_color_to_u32(lv_color_mix(hx(V->c_red), hx(V->card0), 46)) & 0xffffff; p.card1 = lv_color_to_u32(lv_color_mix(hx(V->c_red), hx(V->card1), 30)) & 0xffffff; p.border = lv_color_to_u32(lv_color_mix(hx(V->c_red), hx(V->border), 130)) & 0xffffff; break; /* and a red one */
    case VS_DONE: p.acc = V->acc_done; break;
    case VS_FAILED: p.acc = V->acc_failed; break;
    case VS_READY: p.acc = V->acc_ready; break;
    default: break;
    }
    return p;
}

/* A bordered card: a soft top-to-bottom fill, a 1 px border, a thin highlight along the top edge, and (only where it is worth it) a shadow. */
static lv_obj_t *v_card(lv_obj_t *p, int x, int y, int w, int h, uint32_t c0, uint32_t c1, uint32_t border, bool shadow) {
    lv_obj_t *o = box(p, x, y, w, h, hx(c0), V->radius);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_grad_color(o, hx(c1), 0);
    lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(o, V->bw, 0);
    lv_obj_set_style_border_color(o, hx(border), 0);
    if (shadow) {
        lv_obj_set_style_shadow_width(o, V->shadow_w, 0);
        lv_obj_set_style_shadow_offset_y(o, V->shadow_y, 0);
        lv_obj_set_style_shadow_color(o, hx(V->shadow), 0);
        lv_obj_set_style_shadow_opa(o, V->shadow_opa, 0);
    }
    lv_obj_t *hl = box(o, V->radius, 0, w - 2 * V->radius, 2, hx(0xffffff), 1); /* the inner top highlight */
    lv_obj_set_style_bg_opa(hl, v_dark ? LV_OPA_10 : LV_OPA_COVER, 0);
    lv_obj_remove_flag(hl, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

/* An icon in a rounded-square badge tinted in its meaning color. */
static lv_obj_t *v_badge(lv_obj_t *p, int kind, int x, int y, int s, uint32_t color, bool pulse) {
    lv_obj_t *b = box(p, x, y, s, s, lv_color_mix(hx(color), hx(V->card0), 46), s * 3 / 10 > 14 ? 14 : s * 3 / 10);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_width(b, V->bw, 0);
    lv_obj_set_style_border_color(b, lv_color_mix(hx(color), hx(V->card0), 150), 0);
    const int is = s >= 76 ? 44 : s >= 56 ? 32 : s * 56 / 100;
    v_icon(b, kind, (s - is) / 2 - V->bw, (s - is) / 2 - V->bw, is, hx(color), pulse);
    return b;
}

static void v_nz_exec(void *o, int32_t v) { lv_obj_set_style_translate_x((lv_obj_t *)o, v, 0); }
static void v_hp_exec(void *o, int32_t v) { lv_obj_set_style_transform_scale((lv_obj_t *)o, v, 0); }
static void v_anim(lv_obj_t *o, lv_anim_exec_xcb_t cb, int a, int b, int ms) {
    if (!G.pf.anim) return;
    lv_anim_t x;
    lv_anim_init(&x);
    lv_anim_set_var(&x, o);
    lv_anim_set_exec_cb(&x, cb);
    lv_anim_set_values(&x, a, b);
    lv_anim_set_duration(&x, (uint32_t)ms);
    lv_anim_set_reverse_duration(&x, (uint32_t)ms);
    lv_anim_set_repeat_count(&x, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&x, lv_anim_path_ease_in_out);
    lv_anim_start(&x);
}
static lv_obj_t *v_ring(lv_obj_t *p, int x, int y, int w, int h, lv_color_t c, int bw, int rad) {
    lv_obj_t *o = box(p, x, y, w, h, c, rad);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(o, bw, 0);
    lv_obj_set_style_border_color(o, c, 0);
    return o;
}

/* One icon, drawn from shapes (the mock uses a font of outline icons; the firmware has none). s is its square. */
static lv_obj_t *v_icon(lv_obj_t *p, int kind, int x, int y, int s, lv_color_t c, bool pulse) {
    lv_obj_t *h = holder(p, x, y, s, s);
    lv_obj_remove_flag(h, LV_OBJ_FLAG_CLICKABLE);
    switch (kind) {
    case V_PRINTER: {
        v_ring(h, s * 7 / 100, s * 9 / 100, s * 86 / 100, s * 82 / 100, c, 5, 10);
        box(h, s * 16 / 100, s * 32 / 100, s * 68 / 100, 5, c, 2);
        lv_obj_t *nz = holder(h, s * 40 / 100, s * 32 / 100, s * 20 / 100, s * 30 / 100);
        box(nz, 0, 0, s * 20 / 100, s * 17 / 100, c, 4);
        box(nz, s * 5 / 100, s * 14 / 100, s * 10 / 100, s * 14 / 100, c, 3);
        v_anim(nz, v_nz_exec, -s * 16 / 100, s * 16 / 100, 1400);
        box(h, s * 20 / 100, s * 77 / 100, s * 60 / 100, 5, c, 2);
        break;
    }
    case V_SQSQ: v_ring(h, s * 8 / 100, s * 8 / 100, s * 84 / 100, s * 84 / 100, c, 4, 8); box(h, s * 30 / 100, s * 30 / 100, s * 40 / 100, s * 40 / 100, c, 3); break;
    case V_NOZZLE: { /* a nozzle: the heater block over a cone and a drop of plastic */
        box(h, s * 22 / 100, s * 6 / 100, s * 56 / 100, s * 34 / 100, c, 3);
        lv_obj_t *cone = box(h, s * 33 / 100, s * 36 / 100, s * 34 / 100, s * 34 / 100, c, 2);
        lv_obj_set_style_transform_pivot_x(cone, s * 17 / 100, 0);
        lv_obj_set_style_transform_pivot_y(cone, s * 17 / 100, 0);
        lv_obj_set_style_transform_rotation(cone, 450, 0);
        lv_obj_remove_flag(cone, LV_OBJ_FLAG_CLICKABLE);
        dot(h, s * 43 / 100, s * 80 / 100, s * 14 / 100, c);
        break;
    }
    case V_BED: /* a heated bed: three wavy lines over a plate */
        for (int i = 0; i < 3; i++) box(h, s * (18 + i * 26) / 100, s * 6 / 100, 3, s * 52 / 100, c, 2);
        box(h, s * 8 / 100, s * 68 / 100, s * 84 / 100, s * 12 / 100, c, 3);
        break;
    case V_FAN: { /* a fan: a hub and four blades */
        for (int k = 0; k < 4; k++) {
            lv_obj_t *hd = holder(h, 0, 0, s, s);
            lv_obj_remove_flag(hd, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_transform_pivot_x(hd, s / 2, 0);
            lv_obj_set_style_transform_pivot_y(hd, s / 2, 0);
            lv_obj_set_style_transform_rotation(hd, k * 900, 0);
            lv_obj_t *bl = box(hd, s * 44 / 100, s * 6 / 100, s * 26 / 100, s * 40 / 100, c, s * 13 / 100);
            lv_obj_remove_flag(bl, LV_OBJ_FLAG_CLICKABLE);
        }
        dot(h, s * 38 / 100, s * 38 / 100, s * 24 / 100, c);
        break;
    }
    case V_FLAME: { /* a flame: a round bottom and a pointed top (a diamond turned 45 degrees behind a circle) */
        lv_obj_t *dm = box(h, s * 27 / 100, s * 6 / 100, s * 46 / 100, s * 46 / 100, c, 2);
        lv_obj_set_style_transform_pivot_x(dm, s * 23 / 100, 0);
        lv_obj_set_style_transform_pivot_y(dm, s * 23 / 100, 0);
        lv_obj_set_style_transform_rotation(dm, 450, 0);
        lv_obj_remove_flag(dm, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *cc = box(h, s * 17 / 100, s * 32 / 100, s * 66 / 100, s * 62 / 100, c, LV_RADIUS_CIRCLE);
        lv_obj_remove_flag(cc, LV_OBJ_FLAG_CLICKABLE);
        break;
    }
    case V_CLOCK:
        v_ring(h, 0, 0, s, s, c, 5, LV_RADIUS_CIRCLE);
        box(h, s / 2 - 2, s * 20 / 100, 5, s * 32 / 100, c, 2);
        box(h, s / 2 - 2, s / 2 - 2, s * 26 / 100, 5, c, 2);
        break;
    case V_DOOR: /* the HTML's ▯: a plain tall rounded outline */
        v_ring(h, s * 28 / 100, s * 10 / 100, s * 44 / 100, s * 80 / 100, c, 3, 5);
        break;
    case V_CLUB: { /* the HTML's ♧: three ring circles and a stem */
        const int r2 = s * 26 / 100;
        v_ring(h, s / 2 - r2 / 2, s * 4 / 100, r2, r2, c, 3, LV_RADIUS_CIRCLE);
        v_ring(h, s * 14 / 100, s * 34 / 100, r2, r2, c, 3, LV_RADIUS_CIRCLE);
        v_ring(h, s * 86 / 100 - r2, s * 34 / 100, r2, r2, c, 3, LV_RADIUS_CIRCLE);
        box(h, s / 2 - 2, s * 50 / 100, 4, s * 42 / 100, c, 2);
        break;
    }
    case V_HAND: lab(h, LV_SYMBOL_WARNING, s * 9 / 10, c, -30, s / 12, s + 60, LV_TEXT_ALIGN_CENTER); break;
    case V_PAUSE: lab(h, LV_SYMBOL_PAUSE, s * 8 / 10, c, -30, s / 8, s + 60, LV_TEXT_ALIGN_CENTER); break;
    case V_STOP: box(h, s * 18 / 100, s * 18 / 100, s * 64 / 100, s * 64 / 100, c, 9); break;
    case V_CHECK:
        v_ring(h, 0, 0, s, s, c, 5, LV_RADIUS_CIRCLE);
        lab(h, LV_SYMBOL_OK, s * 5 / 10, c, -30, s * 24 / 100, s + 60, LV_TEXT_ALIGN_CENTER);
        break;
    case V_TRI: lab(h, LV_SYMBOL_WARNING, s, c, -30, -s / 6, s + 60, LV_TEXT_ALIGN_CENTER); break;
    case V_OCT:
        v_ring(h, 0, 0, s, s, c, 5, s * 30 / 100);
        box(h, s / 2 - 3, s * 24 / 100, 6, s * 30 / 100, c, 3);
        dot(h, s / 2 - 4, s * 64 / 100, 8, c);
        break;
    case V_READY:
        v_ring(h, 0, 0, s, s, c, 5, LV_RADIUS_CIRCLE);
        dot(h, s * 32 / 100, s * 32 / 100, s * 36 / 100, c);
        break;
    default: /* V_ERASER */
        box(h, s * 8 / 100, s * 30 / 100, s * 84 / 100, s * 44 / 100, c, 9);
        break;
    }
    if (pulse) {
        lv_obj_set_style_transform_pivot_x(h, s / 2, 0);
        lv_obj_set_style_transform_pivot_y(h, s / 2, 0);
        v_anim(h, v_hp_exec, 256, 320, 1200);
    }
    return h;
}

/* The percentage: digits sized by how many there are, a small % beside them, the whole group centered in the box. */
static bool tips_on(void);
static int v_pcx, v_pcy, v_pcw;
static lv_obj_t *v_pcsign;
static int v_pct_px(int digits) { (void)digits; return 170; } /* the mock's 166 px at 1280 wide, for one to three digits */
static void v_pct_place(lv_obj_t *dg, int digits) {
    char t[8];
    snprintf(t, sizeof t, "%s", lv_label_get_text(dg));
    digits = (int)strlen(t);
    const int px = v_pct_px(digits), spx = 52;
    lv_obj_set_style_text_font(dg, FB(px), 0);
    lv_point_t a, s;
    lv_text_get_size(&a, t, FB(px), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_text_get_size(&s, "%", FB(spx), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int gw = a.x + 4 + s.x, gx = v_pcx + v_pcw - gw; /* right aligned */
    lv_obj_set_width(dg, a.x + 6);
    lv_obj_set_pos(dg, gx, v_pcy);
    if (v_pcsign) {
        const lv_font_t *fb = FB(px), *fs = FB(spx);
        int by = (fb->line_height - fb->base_line) - (fs->line_height - fs->base_line);
        lv_obj_set_pos(v_pcsign, gx + a.x + 4, v_pcy + by);
    }
}

/* The header buttons as bordered rounded squares (the polished style): a faint tint of the screen, a 1 px border, the icon in the text color. */
static void v_header_style(lv_obj_t *r, uint32_t from, const v_pal_t *pal) {
    uint32_t n = lv_obj_get_child_count(r);
    for (uint32_t i = from; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(r, (int32_t)i);
        if (!lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) || lv_obj_get_y(c) > 30 || lv_obj_get_height(c) > 70 || lv_obj_get_x(c) < 400) continue; /* the Wi-Fi icon and the name stay plain */
        if (lv_obj_get_x(c) == 1148) continue; /* the light button has its own look (amber outlined while it is on) */
        lv_obj_set_style_radius(c, 8, 0);
        lv_obj_set_style_border_width(c, 2, 0);
        lv_obj_set_style_bg_color(c, hx(v_dark ? 0x1b2430 : 0xf2f5fa), 0);
        lv_obj_set_style_border_color(c, hx(v_dark ? 0x394353 : 0xd5dce9), 0);
        uint32_t m = lv_obj_get_child_count(c);
        for (uint32_t k = 0; k < m; k++) {
            lv_obj_t *ch = lv_obj_get_child(c, (int32_t)k);
            if (lv_obj_check_type(ch, &lv_label_class)) lv_obj_set_style_text_color(ch, v_txt, 0);
        }
    }
    (void)pal;
}

/* Header page dots, in the middle: the one you are on is a short bar. */
static void v_dots(lv_obj_t *r, int pages, int page, lv_color_t c, int cx) {
    const int d = 12, on = 36, pitch = 48; /* each dot has a 48 px touch target, so the dot centers are 48 px apart and the targets do not overlap */
    const int c0 = cx - (pages - 1) * pitch / 2;
    for (int i = 0; i < pages; i++) {
        const int dw = i == page ? on : d, mid = c0 + i * pitch;
        lv_obj_t *o = box(r, mid - dw / 2, 37, dw, d, i == page ? c : lv_color_mix(c, hx(0xffffff), 60), d / 2);
        if (i != page) lv_obj_set_style_bg_opa(o, LV_OPA_50, 0);
        lv_obj_t *hit = btn(r, mid - 24, 43 - 24, 48, 48, NULL, 0, K_ICON, A_HPG, i, 0); /* the dot's tap target, centered on it */
        lv_obj_set_style_bg_opa(hit, LV_OPA_TRANSP, 0);
    }
}

/* A data chip: a tiny spaced-caps label over a bold value with its icon, tinted by tone: 0 blue (cool, a fan), 1 red (hot), 2 amber (warm). */
static void v_chip(lv_obj_t *p, int x, int y, int w, int h, const char *cap, const char *val, int tone, int icon) {
    const bool red = tone == 1, amber = tone == 2;
    lv_obj_t *c = box(p, x, y, w, h, red ? hx(v_dark ? 0x2b2024 : 0xfbe4e2) : amber ? hx(v_dark ? 0x2b2417 : 0xfdf0d6) : hx(v_dark ? 0x1b2a40 : 0xe3edfb), 8);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_width(c, V->bw, 0);
    lv_obj_set_style_border_color(c, red ? hx(v_dark ? 0x5c343a : 0xefb3ad) : amber ? hx(v_dark ? 0x6b5226 : 0xe8c98a) : hx(v_dark ? 0x2f4a73 : 0xb5cdee), 0);
    const uint32_t tint = red ? (v_dark ? 0xff8a82 : 0xc0261b) : amber ? (v_dark ? 0xffc266 : 0x9a5b00) : (v_dark ? 0x7db4ff : 0x0a54d4);
    v_icon(c, icon, 10, (h - 26) / 2 - V->bw, 26, hx(tint), false); /* the icon at the left, 26 px, in the chip's tint */
    lv_obj_t *l = labb(c, cap, 14, hx(v_dark ? (red ? 0xb6a5a8 : amber ? 0xb8a98a : 0x9fb4d4) : 0x5b667a), 0, 8, w - 14, LV_TEXT_ALIGN_RIGHT);
    lv_obj_set_style_text_letter_space(l, 1, 0);
    labb(c, val, 26, hx(tint), 0, 28, w - 14, LV_TEXT_ALIGN_RIGHT);
}

/* A row (.tip-row): a bordered card, its icon in a tinted square, a title (up to 24 characters) and a subtitle (up to 34), centered in the row. */
static lv_obj_t *v_row(lv_obj_t *r, int x, int y, int w, int h, int kind, lv_color_t ic, bool pulse, const char *t, const char *s, bool tinted) {
    (void)tinted;
    lv_obj_t *o = v_card(r, x, y, w, h, V->row0, V->row1, V->row_border, false);
    lv_obj_set_style_radius(o, 12, 0);
    const int bs = 60, bx = 16;
    v_badge(o, kind, bx, (h - bs) / 2 - V->bw, bs, lv_color_to_u32(ic) & 0xffffff, pulse);
    const int tx = bx + bs + 16, tw = w - tx - 12;
    labb(o, t, 34, v_txt, tx, (h - 41 - 32) / 2 - 3, tw, LV_TEXT_ALIGN_LEFT);
    lab(o, s, 26, v_dimc, tx, (h - 41 - 32) / 2 + 40, tw, LV_TEXT_ALIGN_LEFT); /* the subtitle is 26 px: one line, never cut */
    return o;
}

static int v_state(const paddy_pcard_t *pc) {
    switch (G.v.mode) {
    case PADDY_MODE_IDLE: return VS_READY;
    case PADDY_MODE_DONE: return VS_DONE;
    case PADDY_MODE_FAILED: return VS_FAILED;
    default: break;
    }
    if (pc->level == PADDY_PC_ERROR) return VS_ERR;
    if (pc->level == PADDY_PC_WARN) return VS_WARN;
    if (G.v.mode == PADDY_MODE_HEATING) return VS_WARM;
    if (G.v.mode == PADDY_MODE_PAUSED || G.v.mode == PADDY_MODE_RUNOUT || G.v.mode == PADDY_MODE_LOWFIL) return VS_PAUSED;
    return VS_PRINT;
}

static int v_page(void) {
    int n = G.v.mode == PADDY_MODE_IDLE ? 3 : 4, p = G.home_page % n;
    if (G.v.mode == PADDY_MODE_IDLE && p == 2) return VP_CAM;
    return p;
}
static int home_pages(void) { return G.v.mode == PADDY_MODE_IDLE ? 3 : 4; }

/* A button restyled: a top-to-bottom fill, a border, a label color. */
static lv_obj_t *v_bs2(lv_obj_t *o, uint32_t c0, uint32_t c1, uint32_t border, lv_color_t fg) {
    lv_obj_set_style_radius(o, 8, 0);
    lv_obj_set_style_bg_color(o, hx(c0), 0);
    lv_obj_set_style_bg_grad_color(o, hx(c1), 0);
    lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_color(o, lv_color_mix(hx(0x000000), hx(c0), 40), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(o, V->bw, 0);
    lv_obj_set_style_border_color(o, hx(border), 0);
    if (lv_obj_get_child_count(o) > 0) lv_obj_set_style_text_color(lv_obj_get_child(o, 0), fg, 0);
    return o;
}

/* A button: a small glyph, then the label, centered as one group (no round discs in the target look). */
static lv_obj_t *v_btn(lv_obj_t *r, int x, int y, int w, int h, const char *label, int kind, uint32_t c0, uint32_t c1, uint32_t border, lv_color_t fg,
                       uint32_t disc, int a, int v, int k) {
    (void)disc;
    lv_obj_t *o = btn(r, x, y, w, h, NULL, 0, K_NORM, a, v, k);
    v_bs2(o, c0, c1, border, fg);
    if (c0 == c1) lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_NONE, 0);
    const int gs = 20;
    lv_point_t sz;
    lv_text_get_size(&sz, label, FB(22), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int gw = (kind >= 0 ? (kind == V_CHECK ? 52 : gs) + 18 : 0) + sz.x, gx = (w - gw) / 2;
    int lx = gx;
    if (kind >= 0) {
        const int gy = (h - gs) / 2 - V->bw;
        if (kind == V_STOP) { v_ring(o, gx, gy, gs - 4, gs - 4, fg, 3, 4); lx = gx + gs + 18; }
        else if (kind == V_PAUSE) { box(o, gx + 3, gy, 6, gs, fg, 2); box(o, gx + 16, gy, 6, gs, fg, 2); lx = gx + gs + 18; }
        else if (kind == V_CHECK) { for (int i = 0; i < 3; i++) dot(o, gx + i * 18, h / 2 - 5 - V->bw, 8, fg); lx = gx + 52 + 18; } /* More: three dots */
        else { lab(o, LV_SYMBOL_PLAY, 24, fg, gx - 4, gy - 2, gs + 8, LV_TEXT_ALIGN_CENTER); lx = gx + gs + 18; }
    }
    labb(o, label, 22, fg, lx, (h - 27) / 2 - V->bw, 0, LV_TEXT_ALIGN_LEFT);
    return o;
}

static void v_buttons(lv_obj_t *r, int vs, const paddy_pcard_t *pc, const v_pal_t *pal) {
    const int by = 616, bh = 72, gap = 7, X0 = SC(14);
    const bool heat = G.v.mode == PADDY_MODE_HEATING, paused = G.v.mode == PADDY_MODE_PAUSED;
    const lv_color_t txt = v_txt, red = hx(V->c_red);
    const uint32_t prim = v_dark ? 0x4c9bff : V->acc_print; /* .primary: #4c9bff to #247ae5 */
    const uint32_t prim1 = v_dark ? 0x247ae5 : lv_color_to_u32(lv_color_mix(hx(0x000000), hx(V->acc_print), 38)) & 0xffffff;
    const int W1 = 495, W2 = 472, W3 = 1280 - 2 * X0 - W1 - W2 - 2 * gap;
    if (vs == VS_READY) {
        v_btn(r, X0, by, W1, bh, "Library", -1, prim, prim1, prim, hx(0xffffff), 0xffffff, A_GO, S_LIBRARY, 0);
        v_btn(r, X0 + W1 + gap, by, W2, bh, "Filaments", -1, V->btn0, V->btn1, V->btn_border, txt, 0, A_GO, S_FILAMENTS, 0);
        v_btn(r, X0 + W1 + gap + W2 + gap, by, W3, bh, "More", V_CHECK, V->btn0, V->btn1, V->btn_border, txt, 0x808a9c, A_MORE, 0, 0);
        return;
    }
    if (vs == VS_DONE || vs == VS_FAILED) {
        v_btn(r, X0, by, W1, bh, "Print again", V_PAUSE + 100, prim, prim1, prim, hx(0xffffff), 0xffffff, A_F, F_AGAIN, 0);
        v_btn(r, X0 + W1 + gap, by, W2, bh, "Library", -1, V->btn0, V->btn1, V->btn_border, txt, 0, A_GO, S_LIBRARY, 0);
        v_btn(r, X0 + W1 + gap + W2 + gap, by, W3, bh, "More", V_CHECK, V->btn0, V->btn1, V->btn_border, txt, 0x808a9c, A_MORE, 0, 0);
        return;
    }
    if (heat) {
        const int w1 = (1280 - 2 * X0 - gap) / 2;
        lv_obj_t *st = v_btn(r, X0, by, w1, bh, "Cancel", V_STOP, V->btn0, V->btn1, 0x6b2f2b, red, 0xff5a4f, A_STOPASK, 0, 0);
        if (G.view) disable(st);
        v_btn(r, X0 + w1 + gap, by, w1, bh, "More", V_CHECK, V->btn0, V->btn1, V->btn_border, txt, 0x808a9c, A_MORE, 0, 0);
        return;
    }
    const int w1 = 495, w2 = 472, w3 = 1280 - 2 * X0 - w1 - w2 - 2 * gap;
    int x = X0;
    const uint32_t p0 = vs == VS_WARN ? 0xffb33b : prim, p1 = vs == VS_WARN ? 0xe5961f : prim1;
    const lv_color_t pf = vs == VS_WARN ? hx(0x241800) : hx(0xffffff);
    lv_obj_t *pb;
    if (paused || G.v.mode == PADDY_MODE_RUNOUT) pb = cbtn(r, x, by, w1, bh, NULL, 0, K_NORM, A_RESUME, 0, 0);
    else if (G.v.mode == PADDY_MODE_LOWFIL) pb = cbtn(r, x, by, w1, bh, NULL, 0, K_NORM, A_DISMISS, 0, 0);
    else pb = cbtn(r, x, by, w1, bh, NULL, 0, K_NORM, A_ASK, C_PAUSE, 0);
    {   /* the primary button: Pause, or Resume or Continue; it fills with the accent, and turns white on a warning */
        const char *lbl = paused || G.v.mode == PADDY_MODE_RUNOUT ? "Resume" : G.v.mode == PADDY_MODE_LOWFIL ? "Continue" : "Pause";
        v_bs2(pb, p0, p1, vs == VS_WARN ? 0xffb33b : prim, pf);
        if (vs == VS_ERR) v_bs2(pb, V->btn0, V->btn1, V->btn_border, txt);
        lv_obj_set_style_shadow_width(pb, vs == VS_WARN || vs == VS_ERR ? 0 : 24, 0);
        lv_obj_set_style_shadow_color(pb, hx(prim), 0);
        lv_obj_set_style_shadow_opa(pb, LV_OPA_30, 0);
        lv_obj_set_style_shadow_offset_y(pb, 8, 0);
        const lv_color_t fg2 = vs == VS_ERR ? txt : pf;
        lv_point_t sz;
        lv_text_get_size(&sz, lbl, FB(22), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        const bool play = paused || G.v.mode == PADDY_MODE_RUNOUT || G.v.mode == PADDY_MODE_LOWFIL;
        const int gs = 20, gw = gs + 14 + sz.x, gx = (w1 - gw) / 2, gy = (bh - gs) / 2 - V->bw;
        if (play) lab(pb, LV_SYMBOL_PLAY, 24, fg2, gx - 4, gy - 2, gs + 8, LV_TEXT_ALIGN_CENTER);
        else { box(pb, gx + 3, gy, 6, gs, fg2, 2); box(pb, gx + 16, gy, 6, gs, fg2, 2); }
        labb(pb, lbl, 22, fg2, gx + gs + 14, (bh - 27) / 2 - V->bw, 0, LV_TEXT_ALIGN_LEFT);
    }
    x += w1 + gap;
    /* Hold to stop: red outline, a round disc with a square; it fills while it is held and stops the print when full */
    lv_obj_t *hb = v_btn(r, x, by, w2, bh, "Hold to stop", V_STOP, vs == VS_ERR ? V->err0 : V->btn0, vs == VS_ERR ? V->err1 : V->btn1, 0x6b2f2b, vs == VS_ERR ? hx(0xffffff) : red, 0xff5a4f, 99, 0, 0);
    lv_obj_set_style_border_width(hb, 3, 0); /* the red outline, a little thicker */
    if (vs == VS_ERR) lv_obj_set_style_border_color(hb, hx(0xff9a90), 0);
    lv_obj_set_style_clip_corner(hb, true, 0);
    lv_obj_t *hbar = box(hb, 0, 0, 0, bh, lv_color_mix(hx(0xff5a4f), hx(V->btn0), 90), 0);
    lv_obj_set_style_bg_opa(hbar, LV_OPA_50, 0);
    lv_obj_remove_flag(hbar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_move_background(hbar);
    G.hold_bar = hbar;
    G.hold_w = w2;
    lv_obj_add_event_cb(hb, hold_cb, LV_EVENT_ALL, NULL);
    if (G.view) disable(hb);
    x += w2 + gap;
    v_btn(r, x, by, w3, bh, "More", V_CHECK, V->btn0, V->btn1, V->btn_border, txt, 0x808a9c, A_MORE, 0, 0);
    (void)pc; (void)pal;
}

/* ---- page 1: the printer ---- */
static void v_page_printer(lv_obj_t *r, const v_pal_t *pal) {
    (void)pal;
    const int px = SC(14), py = SC(44), ps = SC(270);
    lv_obj_t *pic = box(r, px, py, ps, ps, hx(0x1d1f24), SC(12));
    lv_obj_set_style_clip_corner(pic, true, 0);
    lv_obj_remove_flag(pic, LV_OBJ_FLAG_CLICKABLE);
    bool heating[2], isHot[2];
    lv_color_t draw_col[2], chip_bg[2], chip_fg[2];
    for (int k = 0; k < 2; k++) {
        int now = k ? G.v.bed_now : G.v.nozzle_now, tg = k ? G.v.bed_target : G.v.nozzle_target;
        heating[k] = tg > 0 && now < tg - PADDY_HEAT_START;
        isHot[k] = !heating[k] && now > PADDY_HEAT_HOT_C;
        chip_bg[k] = heating[k] ? hx(0x4a3411) : isHot[k] ? hx(0x4a1f1d) : hx(0x173250);
        chip_fg[k] = heating[k] ? hx(0xffc062) : isHot[k] ? hx(0xff9a90) : hx(0x7db8ff);
        draw_col[k] = heating[k] ? hx(0xf0a020) : isHot[k] ? hx(0xff5a4d) : hx(0x5aa9ff);
    }
    const int dw = ps * 92 / 100, dx = (ps - dw) / 2, dy = dx;
    lv_obj_t *body = box(pic, dx + dw * 9 / 100, dy + 2, dw * 82 / 100, dw * 92 / 100, hx(0x33363d), 14);
    lv_obj_set_style_border_width(body, 3, 0);
    lv_obj_set_style_border_color(body, hx(0x5a5e68), 0);
    box(pic, dx + dw * 15 / 100, dy + dw * 20 / 100, dw * 70 / 100, dw * 70 / 100, G.st.light ? hx(0x939cac) : hx(0x15161a), 8);
    box(pic, dx + dw * 22 / 100, dy + dw * 78 / 100, dw * 56 / 100, dw * 6 / 100 + 2, draw_col[1], 3);
    box(pic, dx + dw * 44 / 100, dy + dw * 38 / 100, dw * 13 / 100 + 4, dw * 11 / 100 + 4, draw_col[0], 5);
    const int cx = SC(300), cw = 1280 - cx - SC(14), chh = SC(42);
    for (int k = 0; k < 2; k++) {
        lv_obj_t *ch = btn(r, cx, py + k * SC(50), cw, chh, NULL, 0, K_ICON, A_HEAT, 0, k);
        lv_obj_set_style_bg_color(ch, chip_bg[k], 0);
        lv_obj_set_style_bg_opa(ch, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(ch, SC(12), 0);
        v_icon(ch, k ? V_BED : V_NOZZLE, 18, (chh - 30) / 2 - 2, 30, chip_fg[k], false);
        lab(ch, k ? "Bed" : "Nozzle", 38, chip_fg[k], 62, (chh - 46) / 2 - 2, 0, LV_TEXT_ALIGN_LEFT);
        lv_point_t nm;
        lv_text_get_size(&nm, k ? "Bed" : "Nozzle", F(38), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        bound(lab(ch, "", 38, chip_fg[k], 62 + nm.x + 16, (chh - 46) / 2 - 2, 260, LV_TEXT_ALIGN_LEFT), k ? B_TILE_B : B_TILE_N, 0);
        lab(ch, heating[k] ? "HEATING" : isHot[k] ? "HOT" : "COOL", 22, chip_fg[k], cw - 26 - 160, (chh - 26) / 2 + 1, 160, LV_TEXT_ALIGN_RIGHT);
        if (isHot[k]) anim_loop(ch, pc_opa_exec, 150, 255, 2000, k ? 350 : 0);
    }
    lv_obj_t *lc = btn(r, cx, py + 2 * SC(50), cw, chh, NULL, 0, K_ICON, A_LIGHT, 0, 0);
    lv_obj_set_style_bg_color(lc, G.st.light ? hx(0xffd84d) : hx(0x3a3d45), 0);
    lv_obj_set_style_bg_opa(lc, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(lc, SC(12), 0);
    lab(lc, "Light", 38, G.st.light ? hx(0x2a2200) : hx(0xb4b8c2), 26, (chh - 46) / 2 - 2, cw - 52, LV_TEXT_ALIGN_LEFT);
    char lt[40];
    if (G.st.light && G.st.light_off_in > 0) snprintf(lt, sizeof lt, "ON, off in %d min", (G.st.light_off_in + 59) / 60); /* only while the printer is idle and the timeout is counting */
    else if (G.st.light && G.st.watch_light_auto) snprintf(lt, sizeof lt, "ON, auto"); /* AI Watch lit it and turns it off at the end of the print */
    else snprintf(lt, sizeof lt, "%s", G.st.light ? "ON" : "OFF");
    lab(lc, lt, 22, G.st.light ? hx(0x2a2200) : hx(0xb4b8c2), cw - 26 - 300, (chh - 26) / 2 + 1, 300, LV_TEXT_ALIGN_RIGHT);
    lab(r, "Fans follow the printer's own settings for the material", 22, v_dimc, cx + 6, SC(196) + 3 * 62 + 16 + 12, cw - 12, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *card_ = v_card(r, cx, SC(196), cw, 3 * 62 + 16, V->card0, V->card1, V->border, false);
    lv_obj_remove_flag(card_, LV_OBJ_FLAG_CLICKABLE);
    static const struct { const char *name; int arg; } rows[3] = {{"Speed", 6}, {"Part fan", 7}, {"Layer", 2}};
    for (int i = 0; i < 3; i++) {
        lab(card_, rows[i].name, 32, v_txt, 26, 8 + i * 62 + 10, 360, LV_TEXT_ALIGN_LEFT);
        bound(lab(card_, "-", 32, v_txt, 300, 8 + i * 62 + 10, cw - 326, LV_TEXT_ALIGN_RIGHT), B_CELL, rows[i].arg);
        if (i < 2) box(card_, 26, 8 + (i + 1) * 62 - 1, cw - 52, 2, hx(V->border), 0);
    }
}

/* ---- page 2: the print ---- */
static void v_page_print(lv_obj_t *r) {
    const int px = SC(14), py = SC(44), ps = SC(270);
    lv_obj_t *pb = box(r, px, py, ps, ps, hx(0x2a2d33), SC(12));
    lv_obj_set_style_clip_corner(pb, true, 0);
    lv_obj_remove_flag(pb, LV_OBJ_FLAG_CLICKABLE);
    const lv_image_dsc_t *pic = thumb_get(G.st.job, G.st.plate);
    if (pic) {
        lv_obj_t *hld = holder(pb, 4, 4, ps - 8, ps - 8);
        lv_obj_t *img = lv_image_create(hld);
        lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
        place_img(img, pic, ps - 8, ps - 8, false);
    } else {
        box(pb, (ps - 200) / 2, ps / 2 + 50, 200, 22, hx(0x4a4e58), 11);
        box(pb, (ps - 130) / 2, ps / 2 - 60, 130, 100, hx(0x3a3e48), 18);
    }
    static const paddy_pinfo_t none;
    const paddy_pinfo_t *pi = pinfo_get();
    if (!pi->job[0] || strcmp(pi->job, G.st.job)) pi = &none;
    char ti[96], part[140], facts[120], mat[60];
    paddy_pinfo_card(pi, G.st.job[0] ? jname() : "Print", ti, sizeof ti, part, sizeof part, facts, sizeof facts, mat, sizeof mat);
    const int cx = SC(300), cw = 1280 - cx - SC(14);
    int tpx = 52;
    for (static const int ls[4] = {52, 46, 42, 38}; ; tpx = ls[(tpx == 52 ? 1 : tpx == 46 ? 2 : 3)]) { /* the title at the largest size that fits one line */
        lv_point_t tz;
        lv_text_get_size(&tz, ti, F(tpx), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (tz.x <= cw || tpx == 38) break;
    }
    lv_obj_t *t = lab(r, ti, tpx, v_txt, cx, py - 4, cw, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_add_flag(t, LV_OBJ_FLAG_USER_1);
    lv_obj_t *p2 = lab(r, part, 30, v_dimc, cx, py + 64, cw, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(p2, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_add_flag(p2, LV_OBJ_FLAG_USER_1);
    lv_obj_t *card_ = v_card(r, cx, SC(112), cw, 4 * 62 + 16, V->card0, V->card1, V->border, false);
    lv_obj_remove_flag(card_, LV_OBJ_FLAG_CLICKABLE);
    char lay[60] = "-", ready[40] = "-";
    if (G.st.layers > 0) snprintf(lay, sizeof lay, "%d of %d", G.st.layer, G.st.layers);
    paddy_done_at(ready, sizeof ready, now_s(), rem_min(), G.pf.tz_min, G.pf.clock24);
    const char *vals[4] = {mat[0] ? mat : "-", lay, facts[0] ? facts : "-", ready};
    static const char *names[4] = {"Filament", "Layers", "Details", "Ready by"};
    for (int i = 0; i < 4; i++) {
        lab(card_, names[i], 32, v_txt, 26, 8 + i * 62 + 10, 300, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *vl = lab(card_, vals[i], 32, v_txt, 300, 8 + i * 62 + 10, cw - 326, LV_TEXT_ALIGN_RIGHT);
        lv_label_set_long_mode(vl, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(vl, LV_OBJ_FLAG_USER_1);
        if (i < 3) box(card_, 26, 8 + (i + 1) * 62 - 1, cw - 52, 2, hx(V->border), 0);
    }
    if (pi->tip_from[0] && !strcmp(pi->job, G.st.job)) { /* where the door tip comes from, so it is not a mystery */
        char tf[80];
        snprintf(tf, sizeof tf, "Door tip: from %s", pi->tip_from);
        lab(r, tf, 22, v_dimc, cx, SC(112) + 4 * 62 + 28, cw, LV_TEXT_ALIGN_LEFT);
    }
}

static void v_page_camera(lv_obj_t *r) {
    lv_obj_t *c = cam_box(r, SC(14), SC(44), 1280 - 2 * SC(14), SC(326) - 6 - SC(44) - 14, 24, &G.cam_prev);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *ex = btn(c, lv_obj_get_width(c) - 12 - 150, 12, 150, 60, "Full screen", 22, K_ICON, A_GO, S_CAMERA, 0);
    lv_obj_set_style_bg_opa(ex, LV_OPA_60, 0);
}

/* ---- page 0: the main page of every state (design/reference/target-dark-printing.png) ---- */
#define VY_CARD 87     /* the top card: the mock's .status-card at 1280 x 720 (target-clickable-mockup.html, read with getComputedStyle) */
#define VH_CARD 251
#define VY_BAR 348     /* .home-progress */
#define VH_BAR 10
#define VY_ROW1 368    /* .tip-row x2: taller rows, larger type (the owner's deliberate changes beyond the HTML) */
#define VH_ROW1 112
#define VY_ROW2 489
#define VH_ROW2 112
static void v_main(lv_obj_t *r, int vs, const paddy_pcard_t *pc, const v_pal_t *pal) {
    const lv_color_t acc = hx(pal->acc), subc = pal->filled ? hx(0xffffff) : v_dimc;
    const lv_color_t big_c = pal->filled ? hx(0xffffff) : v_txt;
    const bool heat = vs == VS_WARM, issue = vs == VS_WARN || vs == VS_ERR;
    const int cx0 = SC(14), cw = 1280 - 2 * SC(14);
    lv_obj_t *card = v_card(r, cx0, VY_CARD, cw, VH_CARD, pal->card0, pal->card1, pal->border, true);
    if (issue) { /* an alert card: the same card with a 9 px stripe and a soft glow in its color; the fill pulses (slowly for a warning, faster for an error) */
        lv_obj_set_style_clip_corner(card, true, 0);
        lv_obj_t *st = box(card, 0, 0, 9, VH_CARD, acc, 0);
        lv_obj_remove_flag(st, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_shadow_color(card, acc, 0);
        lv_obj_set_style_shadow_opa(card, LV_OPA_30, 0);
        lv_obj_set_style_shadow_width(card, 36, 0);
        if (G.pf.anim) { pc_base = hx(pal->card0); pc_hi = lv_color_mix(acc, hx(pal->card0), 70); anim_loop(card, pc_fill_exec, 0, 255, vs == VS_WARN ? 1600 : 900, 0); }
    } else { /* a 4 px accent stripe down the whole left edge, inside the border and the rounded corners (.status-card:after) */
        lv_obj_set_style_clip_corner(card, true, 0);
        lv_obj_t *st = box(card, 0, 0, 4, VH_CARD, acc, 0);
        lv_obj_set_style_bg_opa(st, LV_OPA_80, 0);
        lv_obj_remove_flag(st, LV_OBJ_FLAG_CLICKABLE);
    }
    lv_obj_set_style_radius(card, 12, 0);
    const char *stw = vs == VS_DONE ? "DONE" : vs == VS_FAILED ? "FAILED" : vs == VS_READY ? "READY" : pc->status;
    int ik = vs == VS_WARM ? V_FLAME : vs == VS_DONE ? V_CHECK : vs == VS_READY ? V_READY : vs == VS_WARN ? V_TRI : vs == VS_ERR || vs == VS_FAILED ? V_OCT : vs == VS_PAUSED ? V_PAUSE : V_PRINTER; /* printing: the printer with its sliding nozzle (still when Animations is off) */
    {   /* the status badge, then the status word */
        const int bs = 80;
        lv_obj_t *bd = v_badge(card, ik, 24, 14, bs, pal->acc, issue);
        if (pal->filled) { lv_obj_set_style_bg_color(bd, lv_color_mix(hx(0xffffff), hx(pal->card0), 70), 0); lv_obj_set_style_border_color(bd, lv_color_mix(hx(0xffffff), hx(pal->card0), 140), 0); }
        int spx = 72;
        for (;;) { /* the status word at the largest size that fits on one line, clear of the percentage (3 digits start about x 880) */
            lv_point_t sz;
            lv_text_get_size(&sz, stw, FB(spx), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            if (sz.x <= 700 || spx <= 30) break;
            spx = spx > 60 ? 60 : spx > 52 ? 52 : spx > 46 ? 46 : spx > 42 ? 42 : 30;
        }
        labb(card, stw, spx, acc, 24 + bs + 16, 14 + bs / 2 - lv_font_get_line_height(FB(spx)) / 2, 760, LV_TEXT_ALIGN_LEFT);
    }
    /* the big line (the time left, or the issue) stands alone at the left */
    if (issue) {
        int bpx = 72;
        while (bpx > 46) {
            lv_point_t bz;
            lv_text_get_size(&bz, pc->line1, F(bpx), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            if (bz.x <= 700) break;
            bpx = bpx > 60 ? 60 : bpx > 52 ? 52 : 46;
        }
        lv_obj_t *b = labb(card, pc->line1, bpx, big_c, 27, 104 + (72 - bpx) / 3, 740, LV_TEXT_ALIGN_LEFT);
        lv_obj_add_flag(b, LV_OBJ_FLAG_USER_1);
        lab(card, pc->line2, 34, subc, 27, 186, 740, LV_TEXT_ALIGN_LEFT);
    } else if (vs == VS_DONE || vs == VS_FAILED) {
        bound(labb(card, "", 72, big_c, 27, 110, 740, LV_TEXT_ALIGN_LEFT), B_AGO, 0);
        char took[48] = ""; /* the finished card says how long it took; the title lives on the print page */
        if (vs == VS_DONE && G.st.ran_min > 0) {
            if (G.st.ran_min >= 60) snprintf(took, sizeof took, "Print took %d h %02d m", G.st.ran_min / 60, G.st.ran_min % 60);
            else snprintf(took, sizeof took, "Print took %d m", G.st.ran_min);
        }
        const char *sb = vs == VS_FAILED ? (G.st.error[0] ? G.st.error : G.st.job[0] ? jname() : "Print") : took;
        lv_obj_t *sl = lab(card, sb, 34, subc, 27, 186, 600, LV_TEXT_ALIGN_LEFT);
        lv_obj_add_flag(sl, LV_OBJ_FLAG_USER_1);
    } else if (vs == VS_READY) {
        char fin[40];
        const bool recent = G.st.ended_at > 0 && now_s() >= G.st.ended_at && now_s() - G.st.ended_at < 24 * 3600; /* a print finished within a day */
        if (recent) { char ag[24]; paddy_ago(ag, sizeof ag, G.st.ended_at, now_s()); snprintf(fin, sizeof fin, "Finished %s", ag); }
        else snprintf(fin, sizeof fin, "Ready for your next print");
        labb(card, fin, recent ? 60 : 52, big_c, 27, recent ? 104 : 108, 740, LV_TEXT_ALIGN_LEFT);
        int hn = 0, hw[PADDY_HEAT_N];
        for (int i = 0; i < PADDY_HEAT_N; i++) if (paddy_heat_state(&G.heat, i) != PADDY_HEAT_NONE) hw[hn++] = i;
        const bool cooling_ = G.touch != PADDY_TOUCH_COOL && G.v.nozzle_target <= 0 && G.v.bed_target <= 0; /* nothing is heating: it is only cooling down */
        if (cooling_) lab(card, "Cooling down", 34, subc, 27, 186, 640, LV_TEXT_ALIGN_LEFT);
        else if (hn) { /* a heater is heating, just got there, is hot, or just cooled: its line takes the sub line (the colors say hot or ready) */
            for (int k = 0; k < hn && k < 2; k++) {
                paddy_heat_state_t hs = paddy_heat_state(&G.heat, hw[k]);
                lv_color_t tone = hs == PADDY_HEAT_HOT ? hx(V->c_red) : hs == PADDY_HEAT_READY ? hx(V->c_green) : hs == PADDY_HEAT_COOLED ? hx(V->c_blue) : subc;
                bound(lab(card, "", 34, tone, 27, 180 + k * 44, 640, LV_TEXT_ALIGN_LEFT), B_HEAT, hw[k]);
            }
        } else lab(card, G.touch != PADDY_TOUCH_COOL ? "Cooling down" : "Pick something to print", 34, subc, 27, 186, 640, LV_TEXT_ALIGN_LEFT);
    } else {
        const lv_font_t *f42 = FB(42), *f100 = FB(100);
        const int base_abs = 282 + f42->line_height - f42->base_line;                       /* the baseline of "Ready by" on the right */
        const int ty_ = base_abs - (f100->line_height - f100->base_line) - VY_CARD - V->bw; /* the time shares it: bottom aligned */
        if (G.st.stage_word[0] && (vs == VS_PRINT || vs == VS_PAUSED || vs == VS_WARM)) /* the printer's own step in plain words, as the Bambu app shows it: Cleaning the nozzle, Changing filament */
            lab(card, G.st.stage_word, 34, subc, 27, 108, 700, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *tm_ = labb(card, "0 min", 100, big_c, 24, ty_, 640, LV_TEXT_ALIGN_LEFT);
        lv_obj_set_style_text_letter_space(tm_, -3, 0);
        bound(tm_, B_REMAINC, 0); /* "1h24m", tight */
    }
    /* the percentage (or the temperature) at the right, right aligned, "Ready by" under it */
    v_pcw = 420;
    v_pcx = 1222 - v_pcw;
    v_pcy = VY_CARD + 4;
    v_pcsign = NULL;
    const lv_color_t pcc = pal->filled ? hx(0xffffff) : acc;
    if (heat) {
        bound(labb(r, "", 170, pcc, v_pcx, v_pcy, v_pcw - 66, LV_TEXT_ALIGN_RIGHT), B_PTEMP, 6);
        labb(r, G.pf.units == PADDY_UNITS_F ? "F" : "C", 60, pcc, v_pcx + v_pcw - 58, v_pcy + 34, 58, LV_TEXT_ALIGN_LEFT);
        char cap[40], b[16];
        paddy_prep_t pr;
        paddy_prep(&G.v, &pr);
        paddy_temp_text(b, sizeof b, pr.target, G.pf.units);
        snprintf(cap, sizeof cap, "%s, target %s", pr.nozzle ? "nozzle" : "bed", b);
        lab(r, cap, 22, subc, v_pcx, VY_CARD + 202, v_pcw, LV_TEXT_ALIGN_RIGHT);
    } else if (vs == VS_READY) {
        char a[16];
        const bool noz_big = G.v.nozzle_now > G.v.bed_now; /* the big number is the hotter of the two, with its own label */
        paddy_temp_text(a, sizeof a, noz_big ? G.v.nozzle_now : G.v.bed_now, G.pf.units);
        a[strlen(a) - 1] = 0; /* the number and the degree sign; the unit letter is drawn smaller beside it */
        const lv_color_t tc = G.touch == PADDY_TOUCH_HOT ? hx(V->c_red) : G.touch == PADDY_TOUCH_WARM ? hx(V->c_amber) : pcc;
        labb(r, a, 170, tc, v_pcx, v_pcy, v_pcw - 66, LV_TEXT_ALIGN_RIGHT);
        labb(r, G.pf.units == PADDY_UNITS_F ? "F" : "C", 60, tc, v_pcx + v_pcw - 58, v_pcy + 34, 58, LV_TEXT_ALIGN_LEFT);
        lab(r, noz_big ? "nozzle" : "plate", 22, tc, v_pcx, VY_CARD + 202, v_pcw, LV_TEXT_ALIGN_RIGHT);
    } else {
        v_pcsign = labb(r, "%", 52, pcc, v_pcx, v_pcy, 0, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *dg = labb(r, "0", 170, pcc, v_pcx, v_pcy, 0, LV_TEXT_ALIGN_LEFT);
        bound(dg, B_PCTD, 0);
        { char t0[8]; snprintf(t0, sizeof t0, "%d", G.v.mode == PADDY_MODE_DONE ? 100 : G.st.percent < 0 ? 0 : G.st.percent > 100 ? 100 : G.st.percent); lv_label_set_text(dg, t0); v_pct_place(dg, 0); }
        if (vs == VS_PRINT || vs == VS_PAUSED || issue) /* Ready by 11:06 PM: big and bold, bright, right aligned under the percentage */
            bound(labb(r, "", 42, hx(v_dark ? 0xe6edf7 : 0x121722), 1222 - 520, 282, 520, LV_TEXT_ALIGN_RIGHT), B_LAYERLINE, 4);
    }
    /* the bar: its own full-width track below the card, a gradient fill, a soft shine sweeping over it while printing */
    {
        const int bh = VH_BAR;
        lv_obj_t *trk = box(r, cx0, VY_BAR, cw, bh, hx(V->track), bh / 2);
        lv_obj_set_style_clip_corner(trk, true, 0);
        lv_obj_remove_flag(trk, LV_OBJ_FLAG_CLICKABLE);
        const uint32_t f0 = pal->filled ? 0xffffff : v_dark && vs == VS_PRINT ? 0x3589f6 : lv_color_to_u32(lv_color_mix(hx(pal->acc), hx(V->track), 170)) & 0xffffff;
        lv_obj_t *fill = box(trk, 0, 0, vs == VS_DONE ? cw : 0, bh, hx(f0), bh / 2);
        lv_obj_set_style_bg_grad_color(fill, hx(pal->acc), 0);
        lv_obj_set_style_bg_grad_dir(fill, LV_GRAD_DIR_HOR, 0);
        if (vs == VS_DONE) lv_obj_set_width(fill, cw);
        else if (vs != VS_READY) bound(fill, heat ? B_PBAR : B_BAR, 0);
        if (!heat && vs != VS_READY && vs != VS_DONE && vs != VS_FAILED && G.v.mode == PADDY_MODE_PRINTING && G.pf.anim && G.st.percent > 0 && G.st.percent < 100) {
            lv_obj_t *sh = box(fill, 0, 0, 94, bh, hx(0xffffff), bh / 2);
            lv_obj_set_style_bg_opa(sh, LV_OPA_50, 0);
            lv_obj_remove_flag(sh, LV_OBJ_FLAG_CLICKABLE);
            lv_anim_t an;
            lv_anim_init(&an);
            lv_anim_set_var(&an, sh);
            lv_anim_set_exec_cb(&an, shimmer_exec);
            lv_anim_set_values(&an, 0, 1000);
            lv_anim_set_duration(&an, 1600);
            lv_anim_set_repeat_count(&an, LV_ANIM_REPEAT_INFINITE);
            lv_anim_start(&an);
        }
    }
    /* two rows: what to do (a data chip at the right), and the safety line (the nozzle and bed temperatures at the right) */
    paddy_safety_info_t sf;
    paddy_safety(&G.st, G.v.mode, &G.cool, &sf);
    char t1[64], s1[100], t2[64], s2[100], tip2t[64] = "", tip2s[100] = "";
    int k1 = V_DOOR, k2 = V_ERASER;
    lv_color_t c1 = hx(V->c_amber), c2 = hx(V->c_blue);
    bool hot = G.touch == PADDY_TOUCH_HOT, warm_t = G.touch == PADDY_TOUCH_WARM; /* missing readings count as hot */
    t1[0] = s1[0] = t2[0] = s2[0] = 0;
    if (vs == VS_DONE || vs == VS_FAILED || vs == VS_READY) {
        char dg[24];
        const bool noz_hotter = G.v.nozzle_now > G.v.bed_now; /* the worse of the two decides, and the line names it */
        paddy_temp_text(dg, sizeof dg, noz_hotter ? G.v.nozzle_now : G.v.bed_now, G.pf.units);
        const char *hn_ = noz_hotter ? "Nozzle" : "Bed";
        if (hot) {
            k1 = V_CLUB; c1 = hx(V->c_red);
            snprintf(t1, sizeof t1, "Do not touch inside");
            snprintf(s1, sizeof s1, "Nozzle and bed can burn you");
            k2 = V_CLOCK; /* hot: never a reach-in instruction next to the warning; the two rows never repeat a subtitle */
            snprintf(t2, sizeof t2, "Wait for the plate to cool");
            if (sf.wait_min > 0) snprintf(s2, sizeof s2, "About %d min left", sf.wait_min);
            else snprintf(s2, sizeof s2, "%s is %s", hn_, dg);
        } else if (warm_t) { /* warm (40 to 45): only the wait line, amber, no warning and no reach-in line */
            k1 = V_CLOCK; c1 = hx(V->c_amber);
            snprintf(t1, sizeof t1, "Wait for the plate to cool");
            snprintf(s1, sizeof s1, "%s is %s", hn_, dg);
            if (vs == VS_READY) { k2 = V_READY; snprintf(t2, sizeof t2, "Pick a file to print"); snprintf(s2, sizeof s2, "Open the Library"); }
        } else {
            k1 = V_CHECK; c1 = hx(V->c_green);
            if (vs == VS_READY) { snprintf(t1, sizeof t1, "Printer is ready"); snprintf(s1, sizeof s1, "Plate is %s", dg); }
            else { snprintf(t1, sizeof t1, "Remove the part"); snprintf(s1, sizeof s1, "Plate is %s", dg); }
            if (vs == VS_READY) { k2 = V_READY; snprintf(t2, sizeof t2, "Pick a file to print"); snprintf(s2, sizeof s2, "Open the Library"); }
            else { snprintf(t2, sizeof t2, "Clear the plate"); snprintf(s2, sizeof s2, "Before the next print"); }
        }
    } else {
        snprintf(t1, sizeof t1, "%s", pc->s1t);
        snprintf(s1, sizeof s1, "%s", pc->s1s);
        snprintf(t2, sizeof t2, "%s", pc->s2t);
        snprintf(s2, sizeof s2, "%s", pc->s2s);
        k2 = V_CLUB;
        c2 = hx(V->c_red);
        if (vs == VS_WARM) { k1 = V_CLOCK; c1 = hx(V->c_blue); }
        else if (vs == VS_WARN) { k1 = V_PAUSE; c1 = hx(V->c_amber); }
        else if (vs == VS_ERR) { k1 = V_STOP; c1 = hx(V->c_red); }
        else if (!strstr(t1, "door") && !strstr(t1, "Door") && t1[0]) { k1 = V_TRI; c1 = hx(V->c_amber); }
    }
    paddy_tip_t tpm_unused;
    (void)tpm_unused;
    if (vs == VS_PRINT && !issue) { /* the door tip is steady: from the job's filament list, else the filament in use (paddy_tipmem_update) */
        const paddy_pinfo_t *pq = pinfo_get();
        const char *ty[PADDY_PINFO_FIL + 1];
        int nty = 0;
        if (pq->loaded && pq->job[0] && !strcmp(pq->job, G.st.job))
            for (int i = 0; i < pq->nfil && i < PADDY_PINFO_FIL; i++) if (pq->fil[i].type[0]) ty[nty++] = pq->fil[i].type;
        const char *act = NULL;
        for (int i = 0; i < G.st.tray_count && i < 4; i++) if (G.st.trays[i].active && G.st.trays[i].type[0] && strcmp(G.st.trays[i].type, "Empty")) act = G.st.trays[i].type;
        if (!act && G.st.has_ext && G.st.ext.active && G.st.ext.type[0]) act = G.st.ext.type;
        if (nty == 0 && !act && pq->job[0] && !strcmp(pq->job, G.st.job) && pq->tip_type[0]) ty[nty++] = pq->tip_type; /* the server inferred it (the job's temperatures) */
        paddy_tipmem_update(&G.tipmem, G.st.job, ty, nty, act, now_s());
        char tt[2][64], ts[2][100];
        int nsl = !G.st.has_tips || G.st.tips_on ? paddy_tipmem_slots(&G.tipmem, tt, ts) : 0; /* unknown counts as on, as before */
        t1[0] = s1[0] = 0;
        if (nsl > 0) { snprintf(t1, sizeof t1, "%s", tt[0]); snprintf(s1, sizeof s1, "%s", ts[0]); }
        if (nsl > 1) { snprintf(tip2t, sizeof tip2t, "%s", tt[1]); snprintf(tip2s, sizeof tip2s, "%s", ts[1]); }
        k1 = V_DOOR;
        c1 = hx(V->c_amber);
    }
    /* The 2 by 2 grid (design/mockups/instructions-2x2.html): four text cells (icon, title, subtitle) in a fixed layout that never reflows, never empty and never a chip
     * (the chips live on the printer page and the temperature sheet). Top left: the main action. Top right: an AI Watch notice, else the second tip, else the
     * printer's own step, else the filament in use. Bottom left: the safety line (hot) or the next useful line. Bottom right: the AI Watch line, else the filament. */
    const int CW = (1280 - 2 * SC(14) - 16) / 2, CX0 = SC(14), CX1 = SC(14) + CW + 16;
    const bool live_state = vs == VS_PRINT || vs == VS_PAUSED || vs == VS_WARM || vs == VS_WARN || vs == VS_ERR;
    {   /* the safety line names the live temperature of the hotter one; the wait line below it has minutes or "still too hot", never the same words */
        const bool nh = G.v.nozzle_now > G.v.bed_now;
        char dgs[24];
        paddy_temp_text(dgs, sizeof dgs, nh ? G.v.nozzle_now : G.v.bed_now, G.pf.units);
        if (!strcmp(t1, "Do not touch inside")) snprintf(s1, sizeof s1, "%s is %s", nh ? "Nozzle" : "Bed", dgs);
        if (!strcmp(t2, "Do not touch inside")) snprintf(s2, sizeof s2, "%s is %s", nh ? "Nozzle" : "Bed", dgs);
        if (!strcmp(t2, "Wait for the plate to cool") && hot && sf.wait_min <= 0) snprintf(s2, sizeof s2, "It is still too hot");
        if (!strcmp(t1, "Wait for the plate to cool") && hot && sf.wait_min <= 0) snprintf(s1, sizeof s1, "It is still too hot");
    }
    if (hot && (vs == VS_DONE || vs == VS_FAILED || vs == VS_READY)) { /* hot: the wait line is the action, the warning sits below it */
        char tt_[64], ss_[100];
        int kk = k1; lv_color_t cc = c1;
        snprintf(tt_, sizeof tt_, "%s", t1); snprintf(ss_, sizeof ss_, "%s", s1);
        snprintf(t1, sizeof t1, "%s", t2); snprintf(s1, sizeof s1, "%s", s2); k1 = k2; c1 = c2;
        snprintf(t2, sizeof t2, "%s", tt_); snprintf(s2, sizeof s2, "%s", ss_); k2 = kk; c2 = cc;
    }
    const lv_color_t lvl_col[4] = {hx(V->c_green), hx(V->c_amber), hx(V->c_red), hx(V->c_blue)};
    typedef struct { char t[64], s[100]; int kind; lv_color_t col; } vcell_t;
    vcell_t pool[6];
    int np = 0;
    memset(pool, 0, sizeof pool);
    paddy_cell_t nt_, ai_, fl_;
    paddy_ai_notice(&G.st, &nt_);
    paddy_ai_cell(&G.st, G.v.mode, now_s(), &ai_);
    {
        const char *jm = NULL;
        const paddy_pinfo_t *pq2 = pinfo_get();
        if (pq2->loaded && pq2->job[0] && !strcmp(pq2->job, G.st.job)) for (int i = 0; i < pq2->nfil && i < PADDY_PINFO_FIL; i++) if (pq2->fil[i].type[0]) { jm = pq2->fil[i].type; break; }
        if (!jm && G.tipmem.kind && G.tipmem.mat[0]) jm = G.tipmem.mat;
        paddy_fil_cell(&G.st, jm, &fl_);
    }
    #define PUSH(tt, ss, kd, cl) do { snprintf(pool[np].t, 64, "%s", tt); snprintf(pool[np].s, 100, "%s", ss); pool[np].kind = kd; pool[np].col = cl; np++; } while (0)
    if (live_state && nt_.shown) PUSH(nt_.t, nt_.s, nt_.level == 3 ? V_OCT : V_TRI, lvl_col[nt_.level]);
    if (tip2t[0]) PUSH(tip2t, tip2s, V_FAN, hx(V->c_amber));
    if (live_state && G.st.stage_word[0] && strcmp(G.st.stage_word, t1)) PUSH(G.st.stage_word, "The printer's own step", V_PRINTER, hx(V->c_blue));
    if (fl_.shown) PUSH(fl_.t, fl_.s, V_SQSQ, hx(V->c_blue));
    /* A: the main action; B: the first of the pool that is not already shown; D: the AI line, else the filament, else the layer */
    vcell_t A, B, D;
    memset(&A, 0, sizeof A); memset(&B, 0, sizeof B); memset(&D, 0, sizeof D);
    int used = 0;
    if (t1[0]) { snprintf(A.t, 64, "%s", t1); snprintf(A.s, 100, "%s", s1); A.kind = k1; A.col = c1; }
    else if (np > 0) { A = pool[0]; used = 1; }
    if (np > used) { B = pool[used]; used++; }
    if (ai_.shown) { snprintf(D.t, 64, "%s", ai_.t); snprintf(D.s, 100, "%s", ai_.s); D.kind = ai_.level == 2 ? V_OCT : ai_.level >= 1 ? V_TRI : V_CHECK; D.col = lvl_col[ai_.level]; }
    else if (fl_.shown && strcmp(fl_.t, B.t) && strcmp(fl_.t, A.t)) { snprintf(D.t, 64, "%s", fl_.t); snprintf(D.s, 100, "%s", fl_.s); D.kind = V_SQSQ; D.col = hx(V->c_blue); }
    else if (G.st.layers > 0) { snprintf(D.t, 64, "Layer %d of %d", G.st.layer, G.st.layers); snprintf(D.s, 100, "%s", "Printing"); D.kind = V_SQSQ; D.col = hx(V->c_blue); }
    if (!B.t[0]) { /* nothing else to say: the layer count, else the finish time */
        if (G.st.layers > 0) { snprintf(B.t, 64, "Layer %d of %d", G.st.layer, G.st.layers); snprintf(B.s, 100, "%s", "Printing"); B.kind = V_SQSQ; B.col = hx(V->c_blue); }
        else if (fl_.shown) { snprintf(B.t, 64, "%s", fl_.t); snprintf(B.s, 100, "%s", fl_.s); B.kind = V_SQSQ; B.col = hx(V->c_blue); }
        else { snprintf(B.t, 64, "%s", G.st.online ? "Printer is online" : "Printer is offline"); snprintf(B.s, 100, "%s", G.st.name[0] ? G.st.name : "Paddy"); B.kind = V_PRINTER; B.col = hx(V->c_blue); }
    }
    if (!D.t[0]) { snprintf(D.t, 64, "%s", B.t); snprintf(D.s, 100, "%s", B.s); D.kind = B.kind; D.col = B.col; }
    if (!A.t[0]) { A = B; }
    /* bottom left: the safety line or the next useful line */
    vcell_t Cc;
    memset(&Cc, 0, sizeof Cc);
    Cc.kind = k2;
    Cc.col = k2 == V_HAND || k2 == V_FLAME || k2 == V_CLUB ? hx(V->c_red) : c2;
    if (t2[0]) { snprintf(Cc.t, 64, "%s", t2); snprintf(Cc.s, 100, "%s", s2); }
    /* spare cells for any cell that would repeat another: the filament, the layer, the printer's step, the cooling line, the printer itself */
    vcell_t ex[5];
    int nex = 0;
    memset(ex, 0, sizeof ex);
    if (fl_.shown) { snprintf(ex[nex].t, 64, "%s", fl_.t); snprintf(ex[nex].s, 100, "%s", fl_.s); ex[nex].kind = V_SQSQ; ex[nex].col = hx(V->c_blue); nex++; }
    if (G.st.layers > 0 && live_state) { snprintf(ex[nex].t, 64, "Layer %d of %d", G.st.layer, G.st.layers); snprintf(ex[nex].s, 100, "%s", "Printing"); ex[nex].kind = V_SQSQ; ex[nex].col = hx(V->c_blue); nex++; }
    if (G.st.stage_word[0]) { snprintf(ex[nex].t, 64, "%s", G.st.stage_word); snprintf(ex[nex].s, 100, "%s", "The printer's own step"); ex[nex].kind = V_PRINTER; ex[nex].col = hx(V->c_blue); nex++; }
    if (vs == VS_DONE || vs == VS_FAILED) { snprintf(ex[nex].t, 64, "%s", vs == VS_FAILED ? "Check the print" : "Plate is cooling"); snprintf(ex[nex].s, 100, "%s", "Wait before you touch it"); ex[nex].kind = V_CLOCK; ex[nex].col = hx(V->c_blue); nex++; }
    { snprintf(ex[nex].t, 64, "%s", G.st.online ? "Printer is online" : "Printer is offline"); { char nm[40]; snprintf(nm, sizeof nm, "%.30s", G.st.name[0] ? G.st.name : "Paddy"); char *sp = strrchr(nm, ' '); if (strlen(G.st.name) > 30 && sp && sp - nm > 12) *sp = 0; snprintf(ex[nex].s, 100, "%s", nm); } ex[nex].kind = V_PRINTER; ex[nex].col = hx(V->c_blue); nex++; }
    if (!Cc.t[0]) Cc = D; /* nothing to say below: the same line the lower right had, then made unique below */
    vcell_t *cells[4] = {&A, &B, &Cc, &D};
    for (int ci = 1; ci < 4; ci++) { /* no two cells say the same thing, and none is empty */
        bool dup = !cells[ci]->t[0];
        for (int cj = 0; cj < ci && !dup; cj++) if (!strcmp(cells[ci]->t, cells[cj]->t)) dup = true;
        if (!dup) continue;
        for (int e = 0; e < nex; e++) {
            bool used = false;
            for (int cj = 0; cj < 4; cj++) if (cj != ci && !strcmp(ex[e].t, cells[cj]->t)) used = true;
            if (!used) { *cells[ci] = ex[e]; break; }
        }
    }
    v_row(r, CX0, VY_ROW1, CW, VH_ROW1, A.kind, A.col, false, A.t, A.s, false);
    v_row(r, CX1, VY_ROW1, CW, VH_ROW1, B.kind, B.col, false, B.t, B.s, false);
    lv_obj_t *oc = v_row(r, CX0, VY_ROW2, CW, VH_ROW2, Cc.kind, Cc.col, false, Cc.t, Cc.s, false);
    v_row(r, CX1, VY_ROW2, CW, VH_ROW2, D.kind, D.col, false, D.t, D.s, false);
    (void)oc;
    if ((vs == VS_DONE || vs == VS_FAILED) && G.touch == PADDY_TOUCH_COOL && t2[0]) { /* the plate is cool: this cell clears the finished print */
        lv_obj_t *cl = btn(r, CX0, VY_ROW2, CW, VH_ROW2, NULL, 0, K_ICON, A_F, F_CLEAR, 0);
        lv_obj_set_style_bg_opa(cl, LV_OPA_TRANSP, 0);
    }
    paddy_tip_t tpt;
    if (vs == VS_PRINT && t1[0] && tip_chip_model(&tpt)) { /* the door tip opens the print tips for this material */
        lv_obj_t *tb = btn(r, CX0, VY_ROW1, CW, VH_ROW1, NULL, 0, K_ICON, A_F, f_tip_open_id(), 0);
        lv_obj_set_style_bg_opa(tb, LV_OPA_TRANSP, 0);
    }
    (void)sf;
}

/* The whole home screen for every state except the cold idle one. */
static void build_v26(lv_obj_t *r) {
    paddy_pcard_t pc;
    paddy_printcard_u(&G.st, &G.v, now_s(), G.pf.units, &pc);
    const int vs = v_state(&pc);
    v_dark = eff_theme() == 0;
    V = v_dark ? &V_DARK : &V_LIGHT;
    v_txt = hx(V->text);
    v_dimc = hx(V->muted);
    v_rowc = hx(V->card0);
    v_rowo = LV_OPA_COVER;
    const v_pal_t pal = v_pal(vs);
    const int page = v_page();
    lv_obj_t *bg = box(r, 0, 0, 1280, 720, hx(pal.bg0), 0); /* the screen: a soft gradient, a tint of the state on a warning or an error */
    lv_obj_remove_flag(bg, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_grad_color(bg, hx(pal.bg1), 0);
    lv_obj_set_style_bg_grad_dir(bg, LV_GRAD_DIR_VER, 0);
    uint32_t hfrom = lv_obj_get_child_count(r);
    top_home(r);
    v_header_style(r, hfrom, &pal);
    {   /* a 1 px hairline under the whole header */
        lv_obj_t *hl = box(r, SC(14), 76, 1280 - 2 * SC(14), 2, hx(V->border), 0);
        lv_obj_set_style_bg_opa(hl, LV_OPA_60, 0);
        lv_obj_remove_flag(hl, LV_OBJ_FLAG_CLICKABLE);
    }
    v_dots(r, home_pages(), G.home_page % home_pages(), hx(V->acc_print), 640); /* centered on the screen */
    G.pic_x = 0; G.pic_y = 76; G.pic_w = 1280; G.pic_h = 644; /* a swipe anywhere below the header turns the page */
    switch (page) {
    case VP_PRINTER: v_page_printer(r, &pal); break;
    case VP_PRINT: v_page_print(r); break;
    case VP_CAM: v_page_camera(r); break;
    default: v_main(r, vs, &pc, &pal); break;
    }
    v_buttons(r, vs, &pc, &pal);
    lv_obj_t *tap = btn(r, 0, VY_CARD, 1280, VH_CARD, NULL, 0, K_ICON, A_CARD, 0, 0);
    lv_obj_set_style_bg_opa(tap, LV_OPA_TRANSP, 0);
    if (page != VP_MAIN) lv_obj_add_flag(tap, LV_OBJ_FLAG_HIDDEN);
}
