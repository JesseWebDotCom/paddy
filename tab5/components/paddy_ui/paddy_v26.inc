/* The v26 home (design/mockups/home-v26.html). That file draws every frame on a 680 x 382 canvas; this one draws it at the real 1280 x 720
 * (x1.88, SC()). Pages: 0 main (printing, warming, ready, done, warning, error), 1 printer, 2 print, 3 camera; swipe turns them and the dots
 * in the header say where you are. The screen is tinted by state; a warning is all orange and an error all red, both pulsing.
 * Included by paddy_ui.c, after build_print_top. */

#define SC(v) (((v) * 188 + 50) / 100)

enum { VS_PRINT, VS_WARM, VS_PAUSED, VS_WARN, VS_ERR, VS_DONE, VS_FAILED, VS_READY };
enum { V_PRINTER, V_FLAME, V_CLOCK, V_DOOR, V_HAND, V_PAUSE, V_STOP, V_CHECK, V_TRI, V_OCT, V_READY, V_ERASER };
enum { VP_MAIN, VP_PRINTER, VP_PRINT, VP_CAM };

typedef struct { uint32_t bg, hc, sc, sub, pct, bar; bool white; } v_pal_t;
/* the colors that change with the theme: text, the dim text, and the white rows (a dark theme keeps the state's tint, only darker) */
static lv_color_t v_txt, v_dimc, v_rowc;
static lv_opa_t v_rowo;
static bool v_dark;

static v_pal_t v_pal(int vs) {
    switch (vs) {
    case VS_WARM: case VS_PAUSED: return (v_pal_t){0xffe9c7, 0xb35c00, 0xa85a00, 0x6a4a1a, 0xa85a00, 0xd97706, false};
    case VS_WARN: return (v_pal_t){0xe8890c, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, true};
    case VS_ERR: return (v_pal_t){0xd3322a, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, true};
    case VS_DONE: return (v_pal_t){0xd9f3df, 0x16692f, 0x14692f, 0x2c5a3a, 0x14692f, 0x14692f, false};
    case VS_FAILED: return (v_pal_t){0xfde2df, 0xc0261b, 0xc0261b, 0x7a2a24, 0xc0261b, 0xc0261b, false};
    case VS_READY: return (v_pal_t){0xe9ecf2, 0x44506a, 0x44506a, 0x44506a, 0x44506a, 0x44506a, false};
    default: return (v_pal_t){0xdbe8ff, 0x0a6cff, 0x0a54d4, 0x33405a, 0x0a54d4, 0x0a54d4, false};
    }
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
    case V_FLAME: box(h, s * 22 / 100, s * 6 / 100, s * 56 / 100, s * 88 / 100, c, s * 28 / 100); break;
    case V_CLOCK:
        v_ring(h, 0, 0, s, s, c, 5, LV_RADIUS_CIRCLE);
        box(h, s / 2 - 2, s * 20 / 100, 5, s * 32 / 100, c, 2);
        box(h, s / 2 - 2, s / 2 - 2, s * 26 / 100, 5, c, 2);
        break;
    case V_DOOR:
        v_ring(h, s * 18 / 100, s * 6 / 100, s * 64 / 100, s * 88 / 100, c, 5, 6);
        dot(h, s * 60 / 100, s * 48 / 100, 8, c);
        break;
    case V_HAND: lab(h, LV_SYMBOL_WARNING, s * 9 / 10, c, 0, s / 12, s, LV_TEXT_ALIGN_CENTER); break;
    case V_PAUSE: lab(h, LV_SYMBOL_PAUSE, s * 8 / 10, c, 0, s / 8, s, LV_TEXT_ALIGN_CENTER); break;
    case V_STOP: box(h, s * 18 / 100, s * 18 / 100, s * 64 / 100, s * 64 / 100, c, 9); break;
    case V_CHECK:
        v_ring(h, 0, 0, s, s, c, 5, LV_RADIUS_CIRCLE);
        lab(h, LV_SYMBOL_OK, s * 5 / 10, c, 0, s * 24 / 100, s, LV_TEXT_ALIGN_CENTER);
        break;
    case V_TRI: lab(h, LV_SYMBOL_WARNING, s, c, 0, -s / 6, s, LV_TEXT_ALIGN_CENTER); break;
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
static int v_pcx, v_pcy, v_pcw;
static lv_obj_t *v_pcsign;
static int v_pct_px(int digits) { return digits <= 1 ? 240 : digits == 2 ? 200 : 170; }
static void v_pct_place(lv_obj_t *dg, int digits) {
    char t[8];
    snprintf(t, sizeof t, "%s", lv_label_get_text(dg));
    digits = (int)strlen(t);
    const int px = v_pct_px(digits), spx = 86;
    lv_obj_set_style_text_font(dg, F(px), 0);
    lv_point_t a, s;
    lv_text_get_size(&a, t, F(px), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_text_get_size(&s, "%", F(spx), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int gw = a.x + 4 + s.x, gx = v_pcx + (v_pcw - gw) / 2;
    lv_obj_set_width(dg, a.x + 6);
    lv_obj_set_pos(dg, gx, v_pcy);
    if (v_pcsign) {
        const lv_font_t *fb = F(px), *fs = F(spx);
        int by = (fb->line_height - fb->base_line) - (fs->line_height - fs->base_line);
        lv_obj_set_pos(v_pcsign, gx + a.x + 4, v_pcy + by);
    }
}

/* The header in the mock's colors: light buttons (a dark tint of the screen) with dark icons; the light button keeps its yellow. */
static void v_header_style(lv_obj_t *r, uint32_t from, const v_pal_t *pal) {
    uint32_t n = lv_obj_get_child_count(r);
    for (uint32_t i = from; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(r, (int32_t)i);
        if (!lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) || lv_obj_get_y(c) > 12 || lv_obj_get_height(c) > 70) continue;
        if (G.st.light && lv_obj_get_x(c) == 1280 - 44 - 80 * 3 - 24) continue; /* the light button, yellow while it is on */
        lv_obj_set_style_bg_color(c, pal->white ? lv_color_mix(hx(0xffffff), hx(pal->bg), 60) : v_dark ? P.card : lv_color_mix(hx(0x000000), hx(pal->bg), 22), 0);
        uint32_t m = lv_obj_get_child_count(c);
        for (uint32_t k = 0; k < m; k++) {
            lv_obj_t *ch = lv_obj_get_child(c, (int32_t)k);
            if (lv_obj_check_type(ch, &lv_label_class)) lv_obj_set_style_text_color(ch, pal->white ? hx(0xffffff) : v_txt, 0);
        }
    }
}

/* Header page dots, in the middle: the one you are on is a short bar. */
static void v_dots(lv_obj_t *r, int pages, int page, lv_color_t c, int cx) {
    const int d = 13, gap = 11, on = 38;
    int w = (pages - 1) * (d + gap) + on, x = cx - w / 2;
    for (int i = 0; i < pages; i++) {
        lv_obj_t *o = box(r, x, 34, i == page ? on : d, d, i == page ? c : lv_color_mix(c, hx(0xffffff), 60), d / 2);
        if (i != page) lv_obj_set_style_bg_opa(o, LV_OPA_50, 0);
        x += (i == page ? on : d) + gap;
    }
}

static lv_obj_t *v_row(lv_obj_t *r, int y, int kind, lv_color_t ic, bool pulse, const char *t, const char *s, bool tinted) {
    lv_obj_t *o = box(r, SC(14), y, 1280 - 2 * SC(14), SC(46), v_rowc, SC(12));
    lv_obj_set_style_bg_opa(o, tinted ? LV_OPA_80 : v_rowo, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    v_icon(o, kind, SC(12) + 4, (SC(46) - 56) / 2, 56, ic, pulse);
    lv_obj_t *a = lab(o, t, 42, v_txt, SC(12) + SC(34) + SC(12), 6, 1000, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *b = lab(o, s, 26, v_dimc, SC(12) + SC(34) + SC(12), 6 + 46, 1000, LV_TEXT_ALIGN_LEFT);
    (void)a; (void)b;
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

/* A button in the mock's colors: a tint of the screen, or solid. */
static lv_obj_t *v_bs(lv_obj_t *o, lv_color_t bg, lv_color_t fg) {
    lv_obj_set_style_bg_color(o, bg, 0);
    lv_obj_set_style_bg_color(o, lv_color_mix(hx(0x000000), bg, 40), LV_STATE_PRESSED);
    if (lv_obj_get_child_count(o) > 0) lv_obj_set_style_text_color(lv_obj_get_child(o, 0), fg, 0);
    return o;
}

/* Bottom buttons, at the mock's x and widths. */
static void v_buttons(lv_obj_t *r, int vs, const paddy_pcard_t *pc, const v_pal_t *pal) {
    const int by = 613, bh = 76;
    const lv_color_t nbg = v_dark && !pal->white ? P.card2 : lv_color_mix(hx(0x000000), hx(pal->bg), 26), nfg = pal->white ? hx(0x10131a) : v_txt, /* the mock draws these in dark text, also on the orange and red screens */ blue = hx(0x0a6cff), wht = hx(0xffffff);
    const bool heat = G.v.mode == PADDY_MODE_HEATING, paused = G.v.mode == PADDY_MODE_PAUSED;
    const int gap = SC(8);
    const int X0 = SC(14);
    if (vs == VS_READY) {
        v_bs(cbtn(r, X0, by, SC(322), bh, "Library", 34, K_PRI, A_GO, S_LIBRARY, 0), blue, wht);
        v_bs(btn(r, X0 + SC(322) + gap, by, SC(156), bh, "Filaments", 28, K_NORM, A_GO, S_FILAMENTS, 0), nbg, nfg);
        v_bs(btn(r, X0 + SC(322) + gap + SC(156) + gap, by, 1280 - X0 - (X0 + SC(322) + 2 * gap + SC(156)), bh, "Controls", 28, K_NORM, A_GO, S_CONTROLS, 0), nbg, nfg);
        return;
    }
    if (vs == VS_DONE || vs == VS_FAILED) {
        v_bs(cbtn(r, X0, by, SC(322), bh, "Print again", 34, K_PRI, A_F, F_AGAIN, 0), blue, wht);
        v_bs(btn(r, X0 + SC(322) + gap, by, 1280 - 2 * X0 - SC(322) - gap, bh, "Library", 32, K_NORM, A_GO, S_LIBRARY, 0), nbg, nfg);
        return;
    }
    if (heat) {
        lv_obj_t *st = v_bs(btn(r, X0, by, SC(322), bh, "Cancel", 32, K_NORM, A_STOPASK, 0, 0), nbg, nfg);
        if (G.view) disable(st);
        v_bs(btn(r, X0 + SC(322) + gap, by, 1280 - 2 * X0 - SC(322) - gap, bh, "Details", 32, K_NORM, A_GO, S_DETAILS, 0), nbg, nfg);
        return;
    }
    const bool sk = skip_offered();
    int x = X0;
    if (sk) { v_bs(btn(r, x, by, SC(150), bh, "Skip part", 28, K_NORM, A_GO, S_OBJECTS, 0), nbg, nfg); x += SC(150) + gap; }
    lv_obj_t *pb;
    const int pw = sk ? SC(150) : SC(150) + 60;
    if (paused || G.v.mode == PADDY_MODE_RUNOUT) pb = cbtn(r, x, by, pw, bh, LV_SYMBOL_PLAY "  Resume", 30, K_PRI, A_RESUME, 0, 0);
    else if (G.v.mode == PADDY_MODE_LOWFIL) pb = cbtn(r, x, by, pw, bh, "Continue", 30, K_PRI, A_DISMISS, 0, 0);
    else pb = cbtn(r, x, by, pw, bh, LV_SYMBOL_PAUSE "  Pause", 30, K_PRI, A_ASK, C_PAUSE, 0);
    if (vs == VS_WARN) v_bs(pb, wht, hx(0xa85a00));
    else if (vs == VS_ERR) v_bs(pb, nbg, nfg);
    else v_bs(pb, blue, wht);
    x += pw + gap;
    const int hw = SC(170);
    lv_obj_t *hb = btn(r, x, by, hw, bh, NULL, 0, K_NORM, 99, 0, 0); /* hold to stop: it fills while it is held and stops the print when full */
    lv_obj_set_style_clip_corner(hb, true, 0);
    v_bs(hb, vs == VS_ERR ? wht : nbg, nfg);
    lv_obj_t *hbar = box(hb, 0, 0, 0, bh, lv_color_mix(P.err, P.dngbg, 120), 0);
    lv_obj_remove_flag(hbar, LV_OBJ_FLAG_CLICKABLE);
    lab(hb, vs == VS_ERR ? LV_SYMBOL_STOP "  Hold to stop" : "Hold to stop", 28, vs == VS_ERR ? hx(0xc0261b) : nfg, 0, (bh - 34) / 2, hw, LV_TEXT_ALIGN_CENTER);
    G.hold_bar = hbar;
    G.hold_w = hw;
    lv_obj_add_event_cb(hb, hold_cb, LV_EVENT_ALL, NULL);
    if (G.view) disable(hb);
    x += hw + gap;
    v_bs(btn(r, x, by, 1280 - X0 - x, bh, "Details", 28, K_NORM, A_GO, S_DETAILS, 0), nbg, nfg);
    (void)pc;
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
        lab(ch, k ? "Bed" : "Nozzle", 38, chip_fg[k], 26, (chh - 46) / 2 - 2, 0, LV_TEXT_ALIGN_LEFT);
        lv_point_t nm;
        lv_text_get_size(&nm, k ? "Bed" : "Nozzle", F(38), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        bound(lab(ch, "", 38, chip_fg[k], 26 + nm.x + 16, (chh - 46) / 2 - 2, 260, LV_TEXT_ALIGN_LEFT), k ? B_TILE_B : B_TILE_N, 0);
        lab(ch, heating[k] ? "HEATING" : isHot[k] ? "HOT" : "COOL", 22, chip_fg[k], cw - 26 - 160, (chh - 26) / 2 + 1, 160, LV_TEXT_ALIGN_RIGHT);
        if (isHot[k]) anim_loop(ch, pc_opa_exec, 150, 255, 2000, k ? 350 : 0);
    }
    lv_obj_t *lc = btn(r, cx, py + 2 * SC(50), cw, chh, NULL, 0, K_ICON, A_LIGHT, 0, 0);
    lv_obj_set_style_bg_color(lc, G.st.light ? hx(0xffd84d) : hx(0x3a3d45), 0);
    lv_obj_set_style_bg_opa(lc, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(lc, SC(12), 0);
    lab(lc, "Light", 38, G.st.light ? hx(0x2a2200) : hx(0xb4b8c2), 26, (chh - 46) / 2 - 2, cw - 52, LV_TEXT_ALIGN_LEFT);
    lab(lc, G.st.light ? "ON" : "OFF", 22, G.st.light ? hx(0x2a2200) : hx(0xb4b8c2), cw - 26 - 160, (chh - 26) / 2 + 1, 160, LV_TEXT_ALIGN_RIGHT);
    lv_obj_t *card_ = box(r, cx, SC(196), cw, 3 * 62 + 16, v_rowc, SC(12));
    lv_obj_set_style_bg_opa(card_, v_rowo, 0);
    lv_obj_remove_flag(card_, LV_OBJ_FLAG_CLICKABLE);
    static const struct { const char *name; int arg; } rows[3] = {{"Speed", 6}, {"Part fan", 7}, {"Layer", 2}};
    for (int i = 0; i < 3; i++) {
        lab(card_, rows[i].name, 32, v_txt, 26, 8 + i * 62 + 10, 360, LV_TEXT_ALIGN_LEFT);
        bound(lab(card_, "-", 32, v_txt, 300, 8 + i * 62 + 10, cw - 326, LV_TEXT_ALIGN_RIGHT), B_CELL, rows[i].arg);
        if (i < 2) box(card_, 26, 8 + (i + 1) * 62 - 1, cw - 52, 2, v_txt, 0);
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
    lv_obj_t *card_ = box(r, cx, SC(112), cw, 4 * 62 + 16, v_rowc, SC(12));
    lv_obj_set_style_bg_opa(card_, v_rowo, 0);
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
        if (i < 3) box(card_, 26, 8 + (i + 1) * 62 - 1, cw - 52, 2, v_txt, 0);
    }
}

static void v_page_camera(lv_obj_t *r) {
    lv_obj_t *c = cam_box(r, SC(14), SC(44), 1280 - 2 * SC(14), SC(326) - 6 - SC(44) - 14, 24, &G.cam_prev);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *ex = btn(c, lv_obj_get_width(c) - 12 - 150, 12, 150, 60, "Full screen", 22, K_ICON, A_GO, S_CAMERA, 0);
    lv_obj_set_style_bg_opa(ex, LV_OPA_60, 0);
}

/* ---- page 0: the main page of every state ---- */
static void v_main(lv_obj_t *r, int vs, const paddy_pcard_t *pc, const v_pal_t *pal) {
    const lv_color_t sc = hx(pal->sc), subc = hx(pal->sub), pcc = hx(pal->pct), barc = hx(pal->bar);
    const bool heat = vs == VS_WARM, issue = vs == VS_WARN || vs == VS_ERR;
    const int lx = SC(14), top = SC(42);
    /* status: icon and the word in capitals */
    const char *stw = vs == VS_DONE ? "DONE" : vs == VS_FAILED ? "FAILED" : vs == VS_READY ? "READY" : pc->status;
    int ik = vs == VS_WARM ? V_FLAME : vs == VS_DONE ? V_CHECK : vs == VS_READY ? V_READY : vs == VS_WARN ? V_TRI : vs == VS_ERR || vs == VS_FAILED ? V_OCT : V_PRINTER;
    v_icon(r, ik, lx, top + 2, 82, sc, issue);
    lab(r, stw, 72, sc, lx + 82 + 19, top - 2, 760, LV_TEXT_ALIGN_LEFT);
    /* big line and the sub line under it */
    const int by0 = top + SC(46) + SC(6);
    if (issue) {
        int bpx = 72; /* the issue at the largest size that fits beside the percentage */
        while (bpx > 46) {
            lv_point_t bz;
            lv_text_get_size(&bz, pc->line1, F(bpx), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            if (bz.x <= 740) break;
            bpx = bpx > 60 ? 60 : bpx > 52 ? 52 : 46;
        }
        lv_obj_t *b = lab(r, pc->line1, bpx, hx(0xffffff), lx, by0 + 4 + (72 - bpx) / 3, 740, LV_TEXT_ALIGN_LEFT);
        lv_obj_add_flag(b, LV_OBJ_FLAG_USER_1);
        lab(r, pc->line2, 42, subc, lx, by0 + 112, 780, LV_TEXT_ALIGN_LEFT);
    } else if (vs == VS_DONE || vs == VS_FAILED) {
        bound(lab(r, "", 100, pal->white ? hx(0xffffff) : v_txt, lx, by0 - 12, 780, LV_TEXT_ALIGN_LEFT), B_AGO, 0);
        const char *sb = vs == VS_FAILED && G.st.error[0] ? G.st.error : G.st.job[0] ? jname() : "Print";
        lv_obj_t *sl = lab(r, sb, 42, subc, lx, by0 + 108, 780, LV_TEXT_ALIGN_LEFT);
        lv_obj_add_flag(sl, LV_OBJ_FLAG_USER_1);
    } else if (vs == VS_READY) {
        char fin[40];
        if (G.st.ended_at > 0) { char ag[24]; paddy_ago(ag, sizeof ag, G.st.ended_at, now_s()); snprintf(fin, sizeof fin, "Finished %s", ag); }
        else snprintf(fin, sizeof fin, "Nothing printing");
        lab(r, fin, 72, v_txt, lx, by0 + 4, 780, LV_TEXT_ALIGN_LEFT);
        int hn = 0, hw[PADDY_HEAT_N];
        for (int i = 0; i < PADDY_HEAT_N; i++) if (paddy_heat_state(&G.heat, i) != PADDY_HEAT_NONE) hw[hn++] = i;
        if (hn) { /* a heater is heating, just got there, is hot, or just cooled: its line takes the sub line (the colors say hot or ready) */
            for (int k = 0; k < hn && k < 2; k++) {
                paddy_heat_state_t hs = paddy_heat_state(&G.heat, hw[k]);
                lv_color_t tone = hs == PADDY_HEAT_HOT ? hx(0xc0261b) : hs == PADDY_HEAT_READY ? hx(0x14692f) : hs == PADDY_HEAT_COOLED ? hx(0x0a54d4) : subc;
                bound(lab(r, "", 42, tone, lx, by0 + 100 + k * 50, 780, LV_TEXT_ALIGN_LEFT), B_HEAT, hw[k]);
            }
        } else lab(r, G.v.bed_now > PADDY_HEAT_HOT_C ? "Plate cooling" : "Pick something to print", 42, subc, lx, by0 + 112, 780, LV_TEXT_ALIGN_LEFT);
    } else {
        bound(lab(r, "0 min", 100, v_txt, lx, by0 - 12, 780, LV_TEXT_ALIGN_LEFT), B_REMAIN, 0);
        bound(lab(r, "", 42, subc, lx, by0 + 108, 780, LV_TEXT_ALIGN_LEFT), B_LAYERLINE, 4); /* Ready by 11:06 PM */
    }
    /* the percentage (or the temperature) at the right, top-aligned, centered over its caption */
    v_pcw = SC(250);
    v_pcx = 1280 - SC(14) - v_pcw;
    v_pcy = SC(40) - 6;
    v_pcsign = NULL;
    if (heat) {
        bound(lab(r, "", 200, pcc, v_pcx, v_pcy, v_pcw, LV_TEXT_ALIGN_CENTER), B_PTEMP, 0);
        char cap[40], b[16];
        paddy_prep_t pr;
        paddy_prep(&G.v, &pr);
        paddy_temp_text(b, sizeof b, pr.target, G.pf.units);
        snprintf(cap, sizeof cap, "%s, target %s", pr.nozzle ? "nozzle" : "bed", b);
        lab(r, cap, 30, pcc, v_pcx, v_pcy + 218, v_pcw, LV_TEXT_ALIGN_CENTER);
    } else if (vs == VS_READY) {
        char a[16];
        paddy_temp_text(a, sizeof a, G.v.bed_now, G.pf.units);
        lab(r, a, 200, G.v.bed_now > PADDY_HEAT_HOT_C ? hx(0xc0261b) : pcc, v_pcx, v_pcy, v_pcw, LV_TEXT_ALIGN_CENTER);
        lab(r, "plate", 30, pcc, v_pcx, v_pcy + 218, v_pcw, LV_TEXT_ALIGN_CENTER);
    } else {
        v_pcsign = lab(r, "%", 86, pcc, v_pcx, v_pcy, 0, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *dg = lab(r, "0", 240, pcc, v_pcx, v_pcy, 0, LV_TEXT_ALIGN_LEFT);
        bound(dg, B_PCTD, 0);
        { char t0[8]; snprintf(t0, sizeof t0, "%d", G.v.mode == PADDY_MODE_DONE ? 100 : G.st.percent < 0 ? 0 : G.st.percent > 100 ? 100 : G.st.percent); lv_label_set_text(dg, t0); v_pct_place(dg, 0); }
    }
    /* the bar */
    {
        lv_obj_t *trk = box(r, lx, SC(206), 1280 - 2 * lx, SC(14), pal->white ? lv_color_mix(hx(0xffffff), hx(pal->bg), 90) : lv_color_mix(hx(0x000000), hx(pal->bg), 30), SC(7));
        lv_obj_set_style_clip_corner(trk, true, 0);
        lv_obj_t *fill = box(trk, 0, 0, vs == VS_DONE ? 1280 - 2 * lx : 0, SC(14), barc, SC(7));
        if (vs == VS_DONE) lv_obj_set_width(fill, 1280 - 2 * lx);
        else if (vs != VS_READY) bound(fill, heat ? B_PBAR : B_BAR, 0);
        if (!heat && vs != VS_READY && vs != VS_DONE && vs != VS_FAILED && G.v.mode == PADDY_MODE_PRINTING && G.pf.anim && G.st.percent > 0 && G.st.percent < 100) {
            lv_obj_t *sh = box(fill, 0, 0, 94, SC(14), hx(0xffffff), SC(7));
            lv_obj_set_style_bg_opa(sh, LV_OPA_50, 0);
            lv_obj_remove_flag(sh, LV_OBJ_FLAG_CLICKABLE);
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, sh);
            lv_anim_set_exec_cb(&a, shimmer_exec);
            lv_anim_set_values(&a, 0, 1000);
            lv_anim_set_duration(&a, 1600);
            lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
            lv_anim_start(&a);
        }
    }
    /* two rows: what to do, and the safety line */
    const int y1 = SC(226), y2 = SC(276);
    paddy_safety_info_t sf;
    paddy_safety(&G.st, G.v.mode, &G.cool, &sf);
    char t1[64], s1[100], t2[64], s2[64];
    int k1 = V_DOOR, k2 = V_ERASER;
    lv_color_t c1 = hx(0xb35c00), c2 = hx(0x0a54d4);
    bool hot = G.v.nozzle_now > PADDY_HEAT_HOT_C || G.v.bed_now > PADDY_HEAT_HOT_C;
    t1[0] = s1[0] = t2[0] = s2[0] = 0;
    if (vs == VS_DONE || vs == VS_FAILED || vs == VS_READY) {
        char dg[24];
        paddy_temp_text(dg, sizeof dg, G.v.bed_now, G.pf.units);
        if (hot) {
            k1 = V_HAND; c1 = hx(0xc0261b);
            snprintf(t1, sizeof t1, "Do not touch inside");
            snprintf(s1, sizeof s1, "Bed is %s", dg);
            if (vs == VS_READY) { snprintf(t2, sizeof t2, "Clear the plate"); snprintf(s2, sizeof s2, "Before the next print"); }
            else { k2 = V_CLOCK; snprintf(t2, sizeof t2, "Wait for the plate to cool"); snprintf(s2, sizeof s2, "Bed is %s", dg); }
        } else {
            if (vs == VS_READY) { k1 = V_CHECK; c1 = hx(0x14692f); snprintf(t1, sizeof t1, "Printer is ready"); snprintf(s1, sizeof s1, "Plate is %s", dg); }
            else { k1 = V_CHECK; c1 = hx(0x14692f); snprintf(t1, sizeof t1, "Remove the part"); snprintf(s1, sizeof s1, "Plate is %s", dg); }
            if (vs == VS_READY) { k2 = V_READY; snprintf(t2, sizeof t2, "Pick a file to print"); snprintf(s2, sizeof s2, "Open the Library"); }
            else { snprintf(t2, sizeof t2, "Clear the plate"); snprintf(s2, sizeof s2, "Before the next print"); }
        }
    } else {
        snprintf(t1, sizeof t1, "%s", pc->s1t);
        snprintf(s1, sizeof s1, "%s", pc->s1s);
        snprintf(t2, sizeof t2, "%s", pc->s2t);
        snprintf(s2, sizeof s2, "%s", pc->s2s);
        k2 = V_HAND;
        c2 = hx(0xc0261b);
        if (vs == VS_WARM) { k1 = V_CLOCK; c1 = hx(0x0a54d4); }
        else if (vs == VS_WARN) { k1 = V_PAUSE; c1 = hx(0xb35c00); }
        else if (vs == VS_ERR) { k1 = V_STOP; c1 = hx(0xc0261b); }
        else if (!strstr(t1, "door") && !strstr(t1, "Door") && t1[0]) { k1 = V_TRI; c1 = hx(0xb35c00); }
    }
    if (t1[0]) v_row(r, y1, k1, c1, false, t1, s1, false);
    if (t2[0]) v_row(r, y2, k2, k2 == V_HAND ? hx(0xc0261b) : c2, k2 == V_HAND, t2, s2, false);
    if ((vs == VS_DONE || vs == VS_FAILED) && !hot && t2[0]) { /* the plate is cool: this row clears the finished print */
        lv_obj_t *cl = btn(r, SC(14), y2, 1280 - 2 * SC(14), SC(46), NULL, 0, K_ICON, A_F, F_CLEAR, 0);
        lv_obj_set_style_bg_opa(cl, LV_OPA_TRANSP, 0);
    }
    paddy_tip_t tpt;
    if (vs == VS_PRINT && t1[0] && tip_chip_model(&tpt)) { /* the door tip opens the print tips for this material */
        lv_obj_t *tb = btn(r, SC(14), y1, 1280 - 2 * SC(14), SC(46), NULL, 0, K_ICON, A_F, f_tip_open_id(), 0);
        lv_obj_set_style_bg_opa(tb, LV_OPA_TRANSP, 0);
    }
    (void)sf;
}

/* The whole home screen for every state except the cold idle one. */
static void build_v26(lv_obj_t *r) {
    paddy_pcard_t pc;
    paddy_printcard_u(&G.st, &G.v, now_s(), G.pf.units, &pc);
    const int vs = v_state(&pc);
    v_pal_t pal = v_pal(vs);
    v_dark = eff_theme() == 0;
    v_txt = v_dark ? P.text : hx(0x10131a);
    v_dimc = v_dark ? P.dim : hx(0x3a4150);
    v_rowc = v_dark ? P.card : hx(0xffffff);
    v_rowo = v_dark ? LV_OPA_COVER : (lv_opa_t)184;
    if (v_dark && !pal.white) { /* the same tints, dark: the screen keeps its state's hue and the accents lighten */
        pal.bg = lv_color_to_u32(lv_color_mix(hx(pal.bg), P.bg, 34)) & 0xffffff;
        pal.hc = lv_color_to_u32(lv_color_mix(hx(pal.hc), hx(0xffffff), 150)) & 0xffffff;
        pal.sc = lv_color_to_u32(lv_color_mix(hx(pal.sc), hx(0xffffff), 150)) & 0xffffff;
        pal.pct = lv_color_to_u32(lv_color_mix(hx(pal.pct), hx(0xffffff), 150)) & 0xffffff;
        pal.bar = lv_color_to_u32(lv_color_mix(hx(pal.bar), hx(0xffffff), 190)) & 0xffffff;
        pal.sub = lv_color_to_u32(P.dim) & 0xffffff;
    }
    const int page = v_page();
    lv_obj_t *bg = box(r, 0, 0, 1280, 720, hx(pal.bg), 0);
    lv_obj_remove_flag(bg, LV_OBJ_FLAG_CLICKABLE);
    if (vs == VS_WARN || vs == VS_ERR) {
        pc_base = hx(pal.bg);
        pc_hi = vs == VS_WARN ? hx(0xffa93d) : hx(0xff5b5b);
        if (G.pf.anim) anim_loop(bg, pc_fill_exec, 0, 255, vs == VS_WARN ? 1600 : 900, 0);
    }
    uint32_t hfrom = lv_obj_get_child_count(r);
    top_home(r);
    v_header_style(r, hfrom, &pal);
    v_dots(r, home_pages(), G.home_page % home_pages(), hx(pal.hc), hdr_dots_cx());
    G.pic_x = 0; G.pic_y = 76; G.pic_w = 1280; G.pic_h = 644; /* a swipe anywhere below the header turns the page */
    switch (page) {
    case VP_PRINTER: v_page_printer(r, &pal); break;
    case VP_PRINT: v_page_print(r); break;
    case VP_CAM: v_page_camera(r); break;
    default: v_main(r, vs, &pc, &pal); break;
    }
    v_buttons(r, vs, &pc, &pal);
    lv_obj_t *tap = btn(r, 0, SC(42), 1280, SC(160), NULL, 0, K_ICON, A_CARD, 0, 0);
    lv_obj_set_style_bg_opa(tap, LV_OPA_TRANSP, 0);
    if (page != VP_MAIN) lv_obj_add_flag(tap, LV_OBJ_FLAG_HIDDEN);
}
