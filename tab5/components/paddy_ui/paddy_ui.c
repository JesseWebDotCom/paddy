/* Paddy Tab5 screens. Layout numbers follow web/app.css (1280x720, 88 px targets).
 * Motion follows TAB5.md: a flat status tint, small-area motion only, an Animations switch. */
#include "paddy_ui.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants from TAB5.md ---------- */

#define OFFLINE_HEAD_PX 72 /* headline, at least 64 */
#define OFFLINE_SUB_PX 44  /* second line, at least 40 */
_Static_assert(OFFLINE_HEAD_PX >= 64, "offline headline must be at least 64 px");
_Static_assert(OFFLINE_SUB_PX >= 40, "offline second line must be at least 40 px");
#define PAIR_CODE_PX 144 /* the pairing code, at least 96 */
_Static_assert(PAIR_CODE_PX >= 96, "pairing code must be at least 96 px");
#define HOLD_MS 900 /* hold to stop, as web/app.js */
#define PADX 44

/* ---------- palette (web/app.css tokens) ---------- */

typedef struct {
    lv_color_t bg, card, card2, line, text, dim, acc, ok, warn, err, warnbg, errbg, dngbg, dngtx;
} pal_t;

static pal_t P;

static lv_color_t hx(uint32_t v) { return lv_color_hex(v); }

static void load_pal(int light) {
    if (!light) {
        P = (pal_t){hx(0x101114), hx(0x1c1e23), hx(0x282b31), hx(0x33363e), hx(0xf5f6f8), hx(0xa6adb8), hx(0x1f74ff),
                    hx(0x2fd27a), hx(0xf6b73c), hx(0xff5d52), hx(0x3a2a08), hx(0x3a1314), hx(0x46201f), hx(0xffb3ad)};
    } else {
        P = (pal_t){hx(0xf4f6f9), hx(0xe8ecf1), hx(0xdce1e8), hx(0xcfd5de), hx(0x0f1218), hx(0x566070), hx(0x1a6dff),
                    hx(0x17a65a), hx(0xc47f00), hx(0xd92d20), hx(0xfff0cf), hx(0xffe0dd), hx(0xffd9d6), hx(0xa3180f)};
    }
}

/* ---------- fonts: one embedded TTF at any pixel size, symbols from LVGL's built-in font ---------- */

static const lv_font_t *symfont(int px) {
    if (px <= 30) return &lv_font_montserrat_28;
    if (px <= 36) return &lv_font_montserrat_34;
    if (px <= 46) return &lv_font_montserrat_40;
    return &lv_font_montserrat_48;
}

static const lv_font_t *F(int px) {
    static lv_font_t *cache[24];
    static int cpx[24];
    static int n;
    for (int i = 0; i < n; i++)
        if (cpx[i] == px) return cache[i];
    size_t len = 0;
    const unsigned char *d = paddy_font_data(&len);
    lv_font_t *f = lv_tiny_ttf_create_data(d, len, px);
    if (!f) return symfont(px);
    f->fallback = symfont(px);
    if (n < 24) {
        cache[n] = f;
        cpx[n] = px;
        n++;
    }
    return f;
}

/* ---------- state ---------- */

enum { S_HOME, S_DETAILS, S_CAMERA, S_CONTROLS, S_FILAMENTS, S_SETTINGS, S_DISPLAY, S_NETWORK, S_COUNT };
enum { SH_NONE, SH_STOP, SH_CONFIRM };
enum { C_PAUSE, C_CANCEL, C_COOL, C_SIGNOUT };

enum { A_GO, A_BACK, A_LIGHT, A_ASK, A_OKCONF, A_CLOSE, A_STOPASK, A_RESUME, A_DISMISS, A_DONE, A_SLOT, A_STEP, A_PRE, A_SPD,
       A_APPLY, A_THEME, A_PIN, A_PINX, A_PINGO, A_OVT, A_SETUP, A_SETUPSAVE, A_SETUPCANCEL, A_USEFOUND, A_SOUND, A_PAIRRETRY, A_USEPIN, A_USECODE };

typedef struct { int a, v, k; } ab_t;

/* live bindings: values that change every second are updated in place, no rebuild */
enum { B_PCT, B_REMAIN, B_LAYERLINE, B_JOB_PCT, B_TILE_N, B_TILE_B, B_TILE_C, B_ARC, B_BAR, B_CELL, B_CUR_N, B_CUR_B,
       B_UNUSED };
typedef struct { lv_obj_t *o; int kind, arg; char cache[128]; int num; } bind_t;

static struct {
    paddy_ui_cbs_t cb;
    paddy_ui_prefs_t pf;
    paddy_state_t st;
    bool have_state;
    paddy_view_t v;
    paddy_link_t link;
    paddy_show_t show;
    bool dismissed;
    int screen, stack[8], sp;
    int sheet, conf;
    struct { int n, b, f, s; bool touched; } d;
    char pin[16], pin_err[96];
    paddy_pair_t pair;
    bool use_pin; /* the PIN pad instead of the pairing screen */
    const lv_image_dsc_t *cam;
    bool want_cam;
    bool overlays;
    /* setup */
    bool setup, first_boot;
    char setup_ssid[40], setup_server[64], found[64], wifi_status[64], server_label[80];
    /* layers */
    lv_obj_t *root, *sheet_l, *full_l;
    uint32_t key_root, key_sheet, key_full;
    bool built_root, built_sheet, built_full;
    /* live widgets */
    bind_t bind[48];
    int nbind;
    lv_obj_t *cam_prev, *cam_full;
    lv_obj_t *pin_dots[12];
    int pin_dot_n;
    lv_obj_t *pin_err_l, *found_btn, *status_l;
    lv_obj_t *ta_ssid, *ta_pass, *ta_srv;
    lv_obj_t *hold_bar;
    uint32_t hold_t0;
    lv_timer_t *hold_timer, *clock_timer;
    lv_obj_t *sub_l, *off_sub;
} G;

static ab_t pool[320];
static int pool_n;

static int64_t now_s(void) { return G.cb.now ? G.cb.now(G.cb.user) : 0; }
static void play(paddy_tone_t t) {
    if (G.cb.sound) G.cb.sound((int)t, G.cb.user);
}
static bool busy(void) {
    paddy_mode_t m = G.v.mode;
    return m == PADDY_MODE_PRINTING || m == PADDY_MODE_HEATING || m == PADDY_MODE_PAUSED || m == PADDY_MODE_LOWFIL ||
           m == PADDY_MODE_RUNOUT;
}

static void render(bool force);
static void rebuild_root(void);

/* ---------- widgets ---------- */

static lv_obj_t *holder(lv_obj_t *p, int x, int y, int w, int h) {
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

static lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h, lv_color_t bg, int r) {
    lv_obj_t *o = holder(p, x, y, w, h);
    lv_obj_set_style_bg_color(o, bg, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, r, 0);
    return o;
}

static lv_obj_t *lab(lv_obj_t *p, const char *t, int px, lv_color_t c, int x, int y, int w, lv_text_align_t al) {
    lv_obj_t *l = lv_label_create(p);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, F(px), 0);
    lv_obj_set_style_text_color(l, c, 0);
    lv_obj_set_style_text_align(l, al, 0);
    if (w > 0) {
        lv_obj_set_width(l, w);
        lv_obj_set_height(l, lv_font_get_line_height(F(px)));
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    }
    lv_obj_set_pos(l, x, y);
    return l;
}

/* A paragraph: wraps inside w. */
static lv_obj_t *labw(lv_obj_t *p, const char *t, int px, lv_color_t c, int x, int y, int w) {
    lv_obj_t *l = lab(p, t, px, c, x, y, 0, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    return l;
}

static void on_click(lv_event_t *e);
static void act(int a, int v, int k);

enum { K_NORM, K_PRI, K_DNG, K_OUT, K_ICON, K_SEL };

static lv_obj_t *btn(lv_obj_t *p, int x, int y, int w, int h, const char *text, int px, int kind, int a, int v, int k) {
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_color_t bg = P.card2, fg = P.text;
    switch (kind) {
    case K_PRI: case K_SEL: bg = P.acc; fg = hx(0xffffff); break;
    case K_DNG: bg = P.dngbg; fg = P.dngtx; break;
    case K_ICON: bg = P.card; break;
    default: break;
    }
    lv_obj_set_style_radius(o, 26, 0);
    if (kind == K_OUT) {
        lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(o, 3, 0);
        lv_obj_set_style_border_color(o, P.line, 0);
    } else {
        lv_obj_set_style_bg_color(o, bg, 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(o, lv_color_mix(hx(0x000000), bg, 40), LV_STATE_PRESSED);
    }
    if (text && text[0]) {
        lv_obj_t *l = lv_label_create(o);
        lv_label_set_text(l, text);
        lv_obj_set_style_text_font(l, F(px), 0);
        lv_obj_set_style_text_color(l, fg, 0);
        lv_obj_center(l);
        lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    }
    if (pool_n < (int)(sizeof pool / sizeof pool[0])) {
        pool[pool_n] = (ab_t){a, v, k};
        lv_obj_add_event_cb(o, on_click, LV_EVENT_CLICKED, &pool[pool_n]);
        pool_n++;
    }
    return o;
}

static void disable(lv_obj_t *o) {
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_opa(o, LV_OPA_40, 0);
}

static lv_obj_t *dot(lv_obj_t *p, int x, int y, int d, lv_color_t c) {
    return box(p, x, y, d, d, c, LV_RADIUS_CIRCLE);
}

static lv_obj_t *bound(lv_obj_t *o, int kind, int arg) {
    if (G.nbind < (int)(sizeof G.bind / sizeof G.bind[0])) {
        bind_t *b = &G.bind[G.nbind++];
        memset(b, 0, sizeof *b);
        b->o = o;
        b->kind = kind;
        b->arg = arg;
        b->num = -1;
    }
    return o;
}

/* ---------- text for live values ---------- */

static void fmt_min(char *out, size_t n, int m) {
    if (m >= 60) snprintf(out, n, "%d h %d m", m / 60, m % 60);
    else snprintf(out, n, "%d min", m);
}

static int elapsed_min(void) {
    int pct = G.st.percent;
    return (pct > 0 && pct < 100) ? (G.st.minutes * pct) / (100 - pct) : 0;
}

static void live_text(const bind_t *b, char *out, size_t n) {
    const paddy_state_t *s = &G.st;
    const paddy_view_t *v = &G.v;
    switch (b->kind) {
    case B_PCT: snprintf(out, n, "%d%%", s->percent); break;
    case B_REMAIN: fmt_min(out, n, s->minutes); break;
    case B_LAYERLINE: snprintf(out, n, "remaining  |  layer %d of %d", s->layer, s->layers); break;
    case B_JOB_PCT: snprintf(out, n, "%s  |  %d%%", s->job[0] ? s->job : "Print", s->percent); break;
    case B_TILE_N: snprintf(out, n, "%d\xC2\xB0", v->nozzle_now); break;
    case B_TILE_B: snprintf(out, n, "%d\xC2\xB0", v->bed_now); break;
    case B_TILE_C: snprintf(out, n, "%d\xC2\xB0", v->chamber_now); break;
    case B_CUR_N: snprintf(out, n, "%d\xC2\xB0", v->nozzle_now); break;
    case B_CUR_B: snprintf(out, n, "%d\xC2\xB0", v->bed_now); break;
    case B_CELL:
        switch (b->arg) {
        case 0: if (elapsed_min()) fmt_min(out, n, elapsed_min()); else snprintf(out, n, "-"); break;
        case 1: snprintf(out, n, "%d%%", s->percent); break;
        case 2: snprintf(out, n, "%d / %d", s->layer, s->layers); break;
        case 3: snprintf(out, n, "%d\xC2\xB0", v->chamber_now); break;
        case 4: snprintf(out, n, "%d\xC2\xB0", v->nozzle_now); break;
        default: snprintf(out, n, "%d\xC2\xB0", v->bed_now); break;
        }
        break;
    default: out[0] = 0; break;
    }
}

static void arc_exec(void *o, int32_t v) { lv_arc_set_value((lv_obj_t *)o, v); }

static void refresh_live(void) {
    for (int i = 0; i < G.nbind; i++) {
        bind_t *b = &G.bind[i];
        if (b->kind == B_ARC || b->kind == B_BAR) {
            int pct = G.st.percent < 0 ? 0 : G.st.percent > 100 ? 100 : G.st.percent;
            if (b->num == pct) continue;
            if (b->kind == B_ARC) {
                if (G.pf.anim && b->num >= 0) {
                    lv_anim_t a;
                    lv_anim_init(&a);
                    lv_anim_set_var(&a, b->o);
                    lv_anim_set_exec_cb(&a, arc_exec);
                    lv_anim_set_values(&a, lv_arc_get_value(b->o), pct);
                    lv_anim_set_duration(&a, 600);
                    lv_anim_start(&a);
                } else {
                    lv_arc_set_value(b->o, pct);
                }
            } else {
                lv_obj_set_width(b->o, lv_obj_get_style_width(lv_obj_get_parent(b->o), LV_PART_MAIN) * pct / 100);
            }
            b->num = pct;
            continue;
        }
        char t[128];
        live_text(b, t, sizeof t);
        if (strcmp(t, b->cache) != 0) {
            snprintf(b->cache, sizeof b->cache, "%s", t);
            lv_label_set_text(b->o, t);
        }
    }
}

/* ---------- small helpers for screens ---------- */

static lv_color_t glow_for_mode(void) {
    switch (G.v.mode) {
    case PADDY_MODE_PAUSED: case PADDY_MODE_LOWFIL: return P.warn;
    case PADDY_MODE_RUNOUT: return P.err;
    case PADDY_MODE_DONE: return P.ok;
    default: return P.acc;
    }
}

static lv_color_t tint_color(void) {
    bool live = G.pf.tint && G.show == PADDY_SHOW_NORMAL;
    if (!live) return P.bg;
    bool light = G.pf.theme == 1;
    int mix = G.v.mode == PADDY_MODE_IDLE ? (light ? 9 : 12) : (light ? 16 : 24);
    return lv_color_mix(glow_for_mode(), P.bg, (uint8_t)(mix * 255 / 100));
}

static bool online_ok(void) { return G.show == PADDY_SHOW_NORMAL; }

static void status_dot(lv_obj_t *p, int x, int y, int fs) {
    dot(p, x, y + (fs > 30 ? 8 : 6), 18, online_ok() ? P.ok : P.err);
    lab(p, online_ok() ? "Online" : "Offline", fs, P.text, x + 32, y, 0, LV_TEXT_ALIGN_LEFT);
}

static void top_home(lv_obj_t *p) {
    status_dot(p, PADX, 24 + 22, 32);
    if (G.st.name[0]) lab(p, G.st.name, 30, P.dim, PADX + 176, 24 + 24, 420, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *l = btn(p, 1148 - 24 - 88, 24, 88, 88, LV_SYMBOL_EYE_OPEN, 34, G.st.light ? K_SEL : K_ICON, A_LIGHT, 0, 0);
    (void)l;
    btn(p, 1148, 24, 88, 88, LV_SYMBOL_SETTINGS, 34, K_ICON, A_GO, S_SETTINGS, 0);
}

static void top_sub(lv_obj_t *p, const char *title, bool show_online) {
    btn(p, PADX, 24, 88, 88, LV_SYMBOL_LEFT, 34, K_ICON, A_BACK, 0, 0);
    lab(p, title, 46, P.text, PADX + 88 + 24, 24 + 20, 700, LV_TEXT_ALIGN_LEFT);
    if (show_online) status_dot(p, 1236 - 150, 24 + 28, 30);
}

static lv_obj_t *card(lv_obj_t *p, int x, int y, int w, int h) { return box(p, x, y, w, h, P.card, 28); }

/* The printer drawing used on the idle, done and offline screens. */
static void printer_art(lv_obj_t *p, int x, int y, int s) {
    lv_obj_t *a = holder(p, x, y, s, s);
    int u = s / 10;
    lv_obj_t *body = box(a, u, u, 8 * u, 8 * u, P.card2, u);
    lv_obj_set_style_border_width(body, 3, 0);
    lv_obj_set_style_border_color(body, P.line, 0);
    box(a, 2 * u, 2 * u, 6 * u, 5 * u, hx(0x15171a), u / 2);
    box(a, 3 * u, 3 * u, 4 * u, u / 3 + 2, hx(0x43474e), 3);
    box(a, 4 * u + u / 2, 3 * u + u / 3, u, u, hx(0x575b63), 4);
    box(a, 2 * u, 7 * u - u / 4, 6 * u, u / 4, hx(0x8b9097), 2);
    lv_obj_t *tray = box(a, 3 * u, 0, 4 * u, u, P.card, u / 3);
    lv_obj_set_style_border_width(tray, 2, 0);
    lv_obj_set_style_border_color(tray, P.line, 0);
}

/* ---------- camera pictures ---------- */

static void place_cam(lv_obj_t *img, int bw, int bh, bool cover) {
    if (!G.cam) return;
    int w = (int)G.cam->header.w, h = (int)G.cam->header.h;
    if (w <= 0 || h <= 0) return;
    int sx = bw * 256 / w, sy = bh * 256 / h;
    int sc = cover ? (sx > sy ? sx : sy) : (sx < sy ? sx : sy);
    lv_image_set_src(img, G.cam);
    lv_image_set_pivot(img, 0, 0);
    lv_image_set_scale(img, sc);
    lv_image_set_antialias(img, false);
    lv_obj_set_pos(img, (bw - w * sc / 256) / 2, (bh - h * sc / 256) / 2);
}

static lv_obj_t *cam_box(lv_obj_t *p, int x, int y, int w, int h, int radius, lv_obj_t **slot) {
    lv_obj_t *c = box(p, x, y, w, h, hx(0x15171a), radius);
    lv_obj_set_style_clip_corner(c, true, 0);
    if (G.cam) {
        lv_obj_t *img = lv_image_create(c);
        lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
        place_cam(img, w, h, true);
        *slot = img;
    } else {
        lab(c, "Camera not available", 28, hx(0x8d939c), 0, h / 2 - 20, w, LV_TEXT_ALIGN_CENTER);
        *slot = NULL;
    }
    return c;
}

/* ---------- screens ---------- */

static void tile(lv_obj_t *p, int x, int y, int w, const char *name, int kind) {
    btn(p, x, y, w, 120, NULL, 0, K_ICON, A_GO, S_CONTROLS, 0);
    lab(p, name, 28, P.dim, x + 28, y + 14, w - 56, LV_TEXT_ALIGN_LEFT);
    bound(lab(p, "0", 56, P.text, x + 28, y + 44, w - 56, LV_TEXT_ALIGN_LEFT), kind, 0);
}

static void tiles(lv_obj_t *p, int y) {
    int w = (1192 - 40) / 3;
    tile(p, PADX, y, w, "Nozzle", B_TILE_N);
    tile(p, PADX + w + 20, y, w, "Bed", B_TILE_B);
    tile(p, PADX + 2 * (w + 20), y, w, "Chamber", B_TILE_C);
}

static void pulse_exec(void *o, int32_t v) {
    lv_obj_t *ob = (lv_obj_t *)o;
    lv_obj_set_style_transform_pivot_x(ob, lv_obj_get_width(ob) / 2, 0);
    lv_obj_set_style_transform_pivot_y(ob, lv_obj_get_height(ob) / 2, 0);
    lv_obj_set_style_transform_scale(ob, 256 + v * 3 / 5, 0);
    lv_obj_set_style_border_opa((lv_obj_t *)o, (lv_opa_t)(150 - v * 150 / 100), 0);
}

static void ring(lv_obj_t *p, int x, int y, lv_color_t c) {
    if (G.pf.anim && (G.v.mode == PADDY_MODE_PRINTING || G.v.mode == PADDY_MODE_HEATING)) {
        lv_obj_t *r = holder(p, x, y, 280, 280);
        lv_obj_set_style_radius(r, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(r, 6, 0);
        lv_obj_set_style_border_color(r, c, 0);
        lv_obj_set_style_border_opa(r, 0, 0);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, r);
        lv_anim_set_exec_cb(&a, pulse_exec);
        lv_anim_set_values(&a, 0, 100);
        lv_anim_set_duration(&a, 2200);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);
    }
    lv_obj_t *arc = lv_arc_create(p);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(arc, 280, 280);
    lv_obj_set_pos(arc, x, y);
    lv_arc_set_rotation(arc, 270);
    lv_arc_set_bg_angles(arc, 0, 360);
    lv_arc_set_range(arc, 0, 100);
    lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
    lv_obj_set_style_arc_width(arc, 26, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 26, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, P.card2, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, c, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(arc, 0, 0);
    lv_arc_set_value(arc, G.st.percent);
    bound(arc, B_ARC, 0);
    G.bind[G.nbind - 1].num = G.st.percent;
    bound(lab(p, "0%", 84, P.text, x, y + 92, 280, LV_TEXT_ALIGN_CENTER), B_PCT, 0);
}

static void spinner_step(lv_obj_t *p, int x, int y, int state) {
    /* state: 0 todo, 1 now, 2 done */
    lv_obj_t *c = holder(p, x, y, 42, 42);
    lv_obj_set_style_radius(c, LV_RADIUS_CIRCLE, 0);
    if (state == 2) {
        lv_obj_set_style_bg_color(c, P.ok, 0);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lab(c, LV_SYMBOL_OK, 28, hx(0x04230f), 7, 6, 0, LV_TEXT_ALIGN_LEFT);
    } else {
        lv_obj_set_style_border_width(c, 4, 0);
        lv_obj_set_style_border_color(c, state == 1 ? P.acc : P.line, 0);
        if (state == 1 && G.pf.anim) {
            lv_obj_t *sp = lv_spinner_create(c);
            lv_obj_remove_flag(sp, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_size(sp, 42, 42);
            lv_obj_set_pos(sp, -4, -4);
            lv_spinner_set_anim_params(sp, 1000, 90);
            lv_obj_set_style_arc_width(sp, 4, LV_PART_MAIN);
            lv_obj_set_style_arc_width(sp, 4, LV_PART_INDICATOR);
            lv_obj_set_style_arc_color(sp, P.line, LV_PART_MAIN);
            lv_obj_set_style_arc_color(sp, P.acc, LV_PART_INDICATOR);
        }
    }
}

static void build_home(lv_obj_t *r) {
    top_home(r);
    int midy = 24 + 88 + 20;
    if (G.v.mode == PADDY_MODE_IDLE) {
        printer_art(r, PADX + 10, midy, 280);
        lab(r, "Ready", 96, P.text, 364, midy + 60, 800, LV_TEXT_ALIGN_LEFT);
        lab(r, "Start a print from your slicer", 34, P.dim, 368, midy + 180, 800, LV_TEXT_ALIGN_LEFT);
        tiles(r, midy + 280 + 20);
        int y = 720 - 32 - 100, w = (1192 - 28) / 2;
        lv_obj_t *b = btn(r, PADX, y, w, 100, LV_SYMBOL_LIST "  Filaments", 34, K_PRI, A_GO, S_FILAMENTS, 0);
        (void)b;
        btn(r, PADX + w + 28, y, w, 100, LV_SYMBOL_SETTINGS "  Controls", 34, K_NORM, A_GO, S_CONTROLS, 0);
        return;
    }
    bool heat = G.v.mode == PADDY_MODE_HEATING, paused = G.v.mode == PADDY_MODE_PAUSED;
    if (heat) {
        static const char *steps[4] = {"Warming the build plate", "Checking the bed is level", "Cleaning the nozzle",
                                       "Warming the nozzle"};
        ring(r, PADX, midy, P.acc);
        for (int i = 0; i < 4; i++) {
            int st = i < G.v.stage ? 2 : i == G.v.stage ? 1 : 0;
            spinner_step(r, 364, midy + 18 + i * 62, st);
            lab(r, steps[i], 30, st ? P.text : P.dim, 364 + 42 + 18, midy + 18 + i * 62 + 5, 416, LV_TEXT_ALIGN_LEFT);
        }
    } else {
        ring(r, PADX, midy, paused ? P.warn : P.acc);
        lab(r, G.st.job[0] ? G.st.job : "Print", 56, P.text, 364, midy - 4, 470, LV_TEXT_ALIGN_LEFT);
        bound(lab(r, "0 min", 88, P.text, 364, midy + 54, 470, LV_TEXT_ALIGN_LEFT), B_REMAIN, 0);
        bound(lab(r, "", 30, P.dim, 368, midy + 156, 470, LV_TEXT_ALIGN_LEFT), B_LAYERLINE, 0);
        lv_obj_t *pill = box(r, 364, midy + 206, paused ? 150 : 170, 50, paused ? P.warn : P.acc, LV_RADIUS_CIRCLE);
        lab(pill, paused ? "Paused" : "Printing", 30, paused ? hx(0x241800) : hx(0xffffff), 0, 6, paused ? 150 : 170, LV_TEXT_ALIGN_CENTER);
    }
    lv_obj_t *prev = cam_box(r, 1280 - PADX - 380, midy, 380, 280, 28, &G.cam_prev);
    lv_obj_add_flag(prev, LV_OBJ_FLAG_CLICKABLE);
    pool[pool_n] = (ab_t){A_GO, S_CAMERA, 0};
    lv_obj_add_event_cb(prev, on_click, LV_EVENT_CLICKED, &pool[pool_n++]);
    lv_obj_t *cm = box(prev, 380 - 14 - 64, 280 - 14 - 64, 64, 64, hx(0x000000), LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_opa(cm, LV_OPA_60, 0);
    lab(cm, LV_SYMBOL_VIDEO, 34, hx(0xffffff), 12, 14, 0, LV_TEXT_ALIGN_LEFT);
    tiles(r, midy + 280 + 20);
    int y = 720 - 32 - 100;
    int total = 1192 - 28 * 3;
    int wp = total * 13 / 33, ws = total * 10 / 33;
    if (!heat) {
        if (paused) btn(r, PADX, y, wp, 100, LV_SYMBOL_PLAY "  Resume", 34, K_PRI, A_RESUME, 0, 0);
        else btn(r, PADX, y, wp, 100, LV_SYMBOL_PAUSE "  Pause", 34, K_PRI, A_ASK, C_PAUSE, 0);
    }
    btn(r, PADX + wp + 28, y, ws, 100, LV_SYMBOL_STOP "  Stop", 34, K_NORM, A_STOPASK, 0, 0);
    btn(r, PADX + wp + ws + 28 * 3, y, ws, 100, "Details  " LV_SYMBOL_RIGHT, 34, K_OUT, A_GO, S_DETAILS, 0);
}

static void build_alert(lv_obj_t *r) {
    bool low = G.v.mode == PADDY_MODE_LOWFIL;
    lv_color_t c = low ? P.warn : P.err;
    lv_obj_t *a = box(r, PADX, 24, 1192, 664, low ? P.warnbg : P.errbg, 32);
    lv_obj_set_style_clip_corner(a, true, 0);
    box(a, 0, 0, 16, 664, c, 0);
    lab(a, low ? LV_SYMBOL_WARNING "  Filament is running low" : LV_SYMBOL_WARNING "  Print paused", 64, c, 56, 34, 1100, LV_TEXT_ALIGN_LEFT);
    char t[160];
    if (low) {
        int rem = G.v.sel_tray >= 0 ? G.st.trays[G.v.sel_tray].remain : -1;
        if (rem >= 0) snprintf(t, sizeof t, "%d%% left on this spool.", rem);
        else snprintf(t, sizeof t, "Check the spool.");
        lab(a, t, 38, P.text, 56, 140, 1100, LV_TEXT_ALIGN_LEFT);
    } else {
        labw(a, G.st.error[0] ? G.st.error : "The printer needs attention.", 38, P.text, 56, 140, 1100);
        lab(a, "The print is paused safely. Fix the problem, then resume.", 32, P.text, 56, 250, 1100, LV_TEXT_ALIGN_LEFT);
    }
    lv_obj_t *jr = box(a, 40, 340, 1112, 144, lv_color_mix(hx(0x808080), low ? P.warnbg : P.errbg, 36), 24);
    lv_obj_t *th = box(jr, 22, 17, 110, 110, hx(0x15171a), 18);
    printer_art(th, 8, 8, 94);
    bound(lab(jr, "", 38, P.text, 156, 24, 900, LV_TEXT_ALIGN_LEFT), B_JOB_PCT, 0);
    lv_obj_t *bar = box(jr, 156, 90, 900, 22, lv_color_mix(hx(0x808080), P.card, 90), 11);
    lv_obj_t *fill = box(bar, 0, 0, 0, 22, P.acc, 11);
    bound(fill, B_BAR, 0);
    if (low) {
        btn(a, 40, 664 - 40 - 100, 540, 100, "Continue", 34, K_PRI, A_DISMISS, 0, 0);
        btn(a, 40 + 540 + 28, 664 - 40 - 100, 540, 100, "Filaments", 34, K_NORM, A_GO, S_FILAMENTS, 0);
    } else {
        btn(a, 40, 664 - 40 - 100, 540, 100, "Resume print", 34, K_PRI, A_RESUME, 0, 0);
        btn(a, 40 + 540 + 28, 664 - 40 - 100, 540, 100, "Cancel print", 34, K_NORM, A_ASK, C_CANCEL, 0);
    }
}

static void build_done(lv_obj_t *r) {
    lv_obj_t *chk = lab(r, LV_SYMBOL_OK, 48, P.ok, 400, 30, 0, LV_TEXT_ALIGN_LEFT);
    (void)chk;
    lab(r, "Print complete", 64, P.text, 470, 24, 700, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *art = box(r, 420, 130, 440, 380, hx(0x1a1c1f), 28);
    printer_art(art, 60, 40, 320);
    lab(r, G.st.job[0] ? G.st.job : "Print", 38, P.dim, PADX, 524, 1192, LV_TEXT_ALIGN_CENTER);
    int y = 720 - 32 - 100, w = (1192 - 28) / 2;
    btn(r, PADX, y, w, 100, "Done", 34, K_PRI, A_DONE, 0, 0);
    btn(r, PADX + w + 28, y, w, 100, "View details  " LV_SYMBOL_RIGHT, 34, K_OUT, A_GO, S_DETAILS, 0);
}

static void build_details(lv_obj_t *r) {
    top_sub(r, "Print details", true);
    bool done = G.v.mode == PADDY_MODE_DONE;
    lv_obj_t *c = card(r, PADX, 132, 1192, 166);
    lv_obj_t *th = box(c, 22, 18, 130, 130, hx(0x15171a), 20);
    printer_art(th, 12, 12, 106);
    lab(c, G.st.job[0] ? G.st.job : "Print", 46, P.text, 178, 22, 960, LV_TEXT_ALIGN_LEFT);
    const char *ptxt = done ? "Complete" : G.v.mode == PADDY_MODE_PAUSED ? "Paused" : busy() ? "Printing" : "Idle";
    lv_color_t pc = done ? P.ok : G.v.mode == PADDY_MODE_PAUSED ? P.warn : P.acc;
    lv_obj_t *pill = box(c, 178, 92, 170, 48, pc, LV_RADIUS_CIRCLE);
    lab(pill, ptxt, 28, done ? hx(0x04230f) : G.v.mode == PADDY_MODE_PAUSED ? hx(0x241800) : hx(0xffffff), 0, 6, 170, LV_TEXT_ALIGN_CENTER);
    if (busy() && !done) bound(lab(c, "", 34, P.dim, 372, 98, 700, LV_TEXT_ALIGN_LEFT), B_REMAIN, 0);
    static const char *names[6] = {"Elapsed", "Progress", "Layers", "Chamber", "Nozzle", "Bed"};
    lv_obj_t *g = card(r, PADX, 318, 1192, 88 * 3 + 12);
    for (int i = 0; i < 6; i++) {
        int col = i % 2, row = i / 2;
        int x = 28 + col * (576 + 44), y = 6 + row * 88;
        lab(g, names[i], 30, P.dim, x, y + 26, 300, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *v = lab(g, "", 40, P.text, x + 250, y + 20, 300, LV_TEXT_ALIGN_RIGHT);
        bound(v, B_CELL, i);
        if (row < 2) box(g, x, y + 87, 576, 1, P.line, 0);
    }
    btn(r, PADX, 720 - 32 - 96, 1192, 96, LV_SYMBOL_VIDEO "  View camera", 34, K_OUT, A_GO, S_CAMERA, 0);
}

static lv_obj_t *glass(lv_obj_t *p, int x, int y, int w, int h) {
    lv_obj_t *g = box(p, x, y, w, h, hx(0x1e2024), 26);
    lv_obj_set_style_bg_opa(g, LV_OPA_80, 0);
    return g;
}

static void build_camera(lv_obj_t *r) {
    box(r, 0, 0, 1280, 720, hx(0x07080a), 0);
    if (G.cam) {
        lv_obj_t *img = lv_image_create(r);
        lv_obj_add_flag(img, LV_OBJ_FLAG_CLICKABLE);
        pool[pool_n] = (ab_t){A_OVT, 0, 0};
        lv_obj_add_event_cb(img, on_click, LV_EVENT_CLICKED, &pool[pool_n++]);
        place_cam(img, 1280, 720, false);
        G.cam_full = img;
    } else {
        lv_obj_t *t = holder(r, 0, 0, 1280, 720);
        lv_obj_add_flag(t, LV_OBJ_FLAG_CLICKABLE);
        pool[pool_n] = (ab_t){A_OVT, 0, 0};
        lv_obj_add_event_cb(t, on_click, LV_EVENT_CLICKED, &pool[pool_n++]);
        lab(t, "Camera not available", 32, hx(0x8d939c), 0, 330, 1280, LV_TEXT_ALIGN_CENTER);
    }
    if (!G.overlays) return;
    lv_obj_t *g = glass(r, PADX, 24, 1192 - 112, 96);
    btn(g, 6, 4, 88, 88, LV_SYMBOL_LEFT, 34, K_NORM, A_BACK, 0, 0);
    lab(g, "Live camera", 40, hx(0xffffff), 112, 22, 500, LV_TEXT_ALIGN_LEFT);
    status_dot(g, 1192 - 112 - 190, 30, 30);
    btn(r, 1280 - PADX - 88, 24, 88, 88, LV_SYMBOL_EYE_OPEN, 34, G.st.light ? K_SEL : K_NORM, A_LIGHT, 0, 0);
    bool run = G.v.mode == PADDY_MODE_PAUSED || G.v.mode == PADDY_MODE_RUNOUT;
    lv_obj_t *b = glass(r, PADX, 720 - 24 - 112, 1192, 112);
    if (busy()) {
        bound(lab(b, "", 34, hx(0xffffff), 36, 12, 800, LV_TEXT_ALIGN_LEFT), B_JOB_PCT, 0);
        lv_obj_t *bar = box(b, 36, 66, 800, 22, lv_color_mix(hx(0x808080), hx(0x1e2024), 90), 11);
        bound(box(bar, 0, 0, 0, 22, P.acc, 11), B_BAR, 0);
        btn(b, 1192 - 20 - 88 * 2 - 16, 12, 88, 88, run ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE, 34, K_NORM, run ? A_RESUME : A_ASK, C_PAUSE, 0);
    } else {
        lab(b, "Idle", 34, hx(0xffffff), 36, 36, 800, LV_TEXT_ALIGN_LEFT);
    }
    btn(b, 1192 - 20 - 88, 12, 88, 88, LV_SYMBOL_EYE_CLOSE, 34, K_NORM, A_OVT, 0, 0);
}

static void spool(lv_obj_t *p, int x, int y, lv_color_t c) {
    box(p, x, y + 26, 120, 58, c, 6);
    box(p, x, y + 4, 120, 28, hx(0x1b1c20), 14);
    box(p, x + 44, y + 12, 32, 10, hx(0x08080a), 5);
    box(p, x, y + 70, 120, 18, c, 9);
}

static lv_color_t parse_color(const char *s) {
    if (s[0] == '#' && strlen(s) >= 7) {
        uint32_t v = 0;
        for (int i = 1; i < 7; i++) {
            char c = s[i];
            int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 5;
            v = v * 16 + (uint32_t)d;
        }
        return hx(v);
    }
    return hx(0x555555);
}

static void build_filaments(lv_obj_t *r) {
    top_sub(r, "Filaments", true);
    int n = G.st.tray_count;
    if (n == 0) {
        lab(r, "No AMS found.", 32, P.dim, 0, 300, 1280, LV_TEXT_ALIGN_CENTER);
        lab(r, "Filament shows here when the printer reports one.", 32, P.dim, 0, 350, 1280, LV_TEXT_ALIGN_CENTER);
        return;
    }
    if (n > 8) n = 8;
    int w = (1192 - 24 * (n - 1)) / n;
    for (int i = 0; i < n; i++) {
        const paddy_tray_t *t = &G.st.trays[i];
        int x = PADX + i * (w + 24);
        bool low = t->remain >= 0 && t->remain <= 12;
        lv_obj_t *c = btn(r, x, 132, w, 556, NULL, 0, K_ICON, A_SLOT, i, 0);
        if (G.v.sel_tray == i || (G.v.sel_tray < 0 && i == 0 && false)) {
            lv_obj_set_style_border_width(c, 4, 0);
            lv_obj_set_style_border_color(c, P.acc, 0);
        }
        lv_obj_t *in = holder(c, 0, 0, w, 556);
        lv_color_t col = parse_color(t->color);
        spool(in, w / 2 - 60, 60, col);
        char s[40];
        snprintf(s, sizeof s, "Slot %d", i + 1);
        lab(in, s, 28, P.dim, 20, 240, w - 40, LV_TEXT_ALIGN_LEFT);
        lab(in, t->type[0] ? t->type : "Empty", 36, P.text, 20, 280, w - 40, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *bar = box(in, 20, 340, w - 40, 14, lv_color_mix(hx(0x808080), P.card, 90), 7);
        box(bar, 0, 0, (w - 40) * (t->remain < 0 ? 0 : t->remain) / 100, 14, low ? P.err : P.acc, 7);
        if (t->remain >= 0) snprintf(s, sizeof s, "%d%% left", t->remain);
        else snprintf(s, sizeof s, "Unknown");
        lab(in, s, 28, P.dim, 20, 366, w - 40, LV_TEXT_ALIGN_LEFT);
        if (low) {
            lv_obj_t *bd = box(in, w - 14 - 70, 14, 70, 44, P.err, 12);
            lab(bd, "Low", 28, hx(0xffffff), 0, 5, 70, LV_TEXT_ALIGN_CENTER);
        }
    }
}

static void build_controls(lv_obj_t *r) {
    top_sub(r, "Printer controls", true);
    static const char *names[2] = {"Nozzle", "Bed"};
    for (int i = 0; i < 2; i++) {
        int x = PADX + i * (584 + 24);
        lv_obj_t *c = card(r, x, 130, 584, 300);
        lab(c, names[i], 36, P.text, 28, 16, 500, LV_TEXT_ALIGN_LEFT);
        lab(c, "Current", 28, P.dim, 28, 70, 250, LV_TEXT_ALIGN_LEFT);
        bound(lab(c, "", 68, P.text, 28, 98, 250, LV_TEXT_ALIGN_LEFT), i ? B_CUR_B : B_CUR_N, 0);
        box(c, 292, 74, 2, 90, P.line, 0);
        lab(c, "Target", 28, P.dim, 322, 70, 250, LV_TEXT_ALIGN_LEFT);
        char t[16];
        snprintf(t, sizeof t, "%d\xC2\xB0", i ? G.d.b : G.d.n);
        lab(c, t, 68, P.text, 322, 98, 250, LV_TEXT_ALIGN_LEFT);
        btn(c, 28, 188, 250, 90, LV_SYMBOL_MINUS, 40, K_NORM, A_STEP, -5, i);
        btn(c, 306, 188, 250, 90, LV_SYMBOL_PLUS, 40, K_PRI, A_STEP, 5, i);
    }
    int y = 448;
    bool pla = G.d.n == 215 && G.d.b == 60, petg = G.d.n == 250 && G.d.b == 70;
    btn(r, PADX, y, 150, 92, "PLA", 32, pla ? K_SEL : K_NORM, A_PRE, 0, 0);
    btn(r, PADX + 170, y, 170, 92, "PETG", 32, petg ? K_SEL : K_NORM, A_PRE, 1, 0);
    btn(r, PADX + 360, y, 240, 92, "Cooldown", 32, K_NORM, A_PRE, 2, 0);
    lv_obj_t *fc = card(r, PADX + 620, y, 1192 - 620, 92);
    char t[24];
    snprintf(t, sizeof t, "Fan %d%%", G.d.f);
    G.sub_l = lab(fc, t, 32, P.text, 24, 26, 200, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *sl = lv_slider_create(fc);
    lv_obj_set_size(sl, 300, 18);
    lv_obj_set_pos(sl, 240, 37);
    lv_slider_set_range(sl, 0, 100);
    lv_slider_set_value(sl, G.d.f, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(sl, P.line, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sl, P.acc, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(sl, hx(0xffffff), LV_PART_KNOB);
    lv_obj_set_style_pad_all(sl, 12, LV_PART_KNOB);
    lv_obj_add_event_cb(sl, on_click, LV_EVENT_VALUE_CHANGED, &pool[pool_n]);
    pool[pool_n++] = (ab_t){A_SPD, -1, 0}; /* fan slider */
    static const char *spd[4] = {"Silent", "Standard", "Sport", "Ludicrous"};
    int y2 = 568;
    for (int i = 0; i < 4; i++) btn(r, PADX + i * 206, y2, 190, 92, spd[i], 32, G.d.s == i + 1 ? K_SEL : K_NORM, A_SPD, i + 1, 0);
    lv_obj_t *ap = btn(r, 1280 - PADX - 300, y2, 300, 92, "Apply update", 32, K_PRI, A_APPLY, 0, 0);
    bool chg = G.d.n != G.v.nozzle_target || G.d.b != G.v.bed_target || G.d.f != G.st.fan_part || G.d.s != G.st.speed;
    if (!chg) disable(ap);
}

static void build_settings(lv_obj_t *r) {
    btn(r, PADX, 24, 88, 88, LV_SYMBOL_LEFT, 34, K_ICON, A_BACK, 0, 0);
    lab(r, "Settings", 46, P.text, 0, 44, 1280, LV_TEXT_ALIGN_CENTER);
    static const struct { const char *sym, *name; int s; } rows[4] = {
        {LV_SYMBOL_SETTINGS, "Printer controls", S_CONTROLS}, {LV_SYMBOL_LIST, "Filaments", S_FILAMENTS},
        {LV_SYMBOL_IMAGE, "Display", S_DISPLAY}, {LV_SYMBOL_WIFI, "Printer & network", S_NETWORK}};
    for (int i = 0; i < 4; i++) {
        int y = 140 + i * 116;
        btn(r, PADX, y, 1192, 100, NULL, 0, K_ICON, A_GO, rows[i].s, 0);
        lab(r, rows[i].sym, 40, P.dim, PADX + 32, y + 28, 60, LV_TEXT_ALIGN_LEFT);
        lab(r, rows[i].name, 40, P.text, PADX + 110, y + 26, 800, LV_TEXT_ALIGN_LEFT);
        lab(r, LV_SYMBOL_RIGHT, 34, P.dim, PADX + 1192 - 70, y + 30, 40, LV_TEXT_ALIGN_LEFT);
    }
}

static void sw_cb(lv_event_t *e);

static void toggle_row(lv_obj_t *r, int y, const char *name, bool on, int which) {
    lv_obj_t *c = card(r, PADX, y, 1192, 88);
    lab(c, name, 34, P.text, 28, 24, 800, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *sw = lv_switch_create(c);
    lv_obj_set_size(sw, 110, 56);
    lv_obj_set_pos(sw, 1192 - 28 - 110, 16);
    if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, P.line, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, P.acc, (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, hx(0xffffff), LV_PART_KNOB);
    lv_obj_add_event_cb(sw, sw_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)which);
}

static void build_display(lv_obj_t *r) {
    top_sub(r, "Display", false);
    lv_obj_t *c = card(r, PADX, 132, 1192, 100);
    lab(c, "Theme", 34, P.text, 28, 28, 300, LV_TEXT_ALIGN_LEFT);
    btn(c, 1192 - 28 - 2 * 200 - 16, 4, 200, 92, "Dark", 32, G.pf.theme == 0 ? K_SEL : K_NORM, A_THEME, 0, 0);
    btn(c, 1192 - 28 - 200, 4, 200, 92, "Light", 32, G.pf.theme == 1 ? K_SEL : K_NORM, A_THEME, 1, 0);
    toggle_row(r, 252, "Glow the screen by status", G.pf.tint, 1);
    toggle_row(r, 360, "Animations", G.pf.anim, 2);
    lv_obj_t *s = card(r, PADX, 468, 1192, 100);
    lab(s, "Sounds", 34, P.text, 28, 28, 300, LV_TEXT_ALIGN_LEFT);
    static const char *snd[3] = {"Off", "Alerts", "All taps"};
    for (int i = 0; i < 3; i++)
        btn(s, 1192 - 28 - (3 - i) * 200 - (2 - i) * 16, 4, 200, 92, snd[i], 32, G.pf.sound == i ? K_SEL : K_NORM, A_SOUND, i, 0);
    lab(r, "Animations off keeps every screen still. Nothing else changes.", 28, P.dim, PADX + 8, 590, 1100, LV_TEXT_ALIGN_LEFT);
    lab(r, "Alerts: print finished, low filament, errors. All taps: a tick on every button.", 28, P.dim, PADX + 8, 632, 1100, LV_TEXT_ALIGN_LEFT);
}

static void kv(lv_obj_t *c, int i, const char *k, const char *v, lv_color_t vc) {
    lab(c, k, 32, P.dim, 28, 18 + i * 66, 400, LV_TEXT_ALIGN_LEFT);
    lab(c, v, 32, vc, 428, 18 + i * 66, 740, LV_TEXT_ALIGN_RIGHT);
}

static void build_network(lv_obj_t *r) {
    top_sub(r, "Printer & network", false);
    lv_obj_t *c = card(r, PADX, 132, 1192, 5 * 66 + 30);
    char nm[96];
    if (G.st.name[0] && strcmp(G.st.name, G.st.model) != 0) snprintf(nm, sizeof nm, "%s (%s)", G.st.name, G.st.model);
    else snprintf(nm, sizeof nm, "%s", G.st.name[0] ? G.st.name : "-");
    kv(c, 0, "Printer", nm, P.text);
    kv(c, 1, "Status", online_ok() ? "Connected" : "Not connected", online_ok() ? P.ok : P.err);
    kv(c, 2, "Firmware", G.st.firmware[0] ? G.st.firmware : "-", P.text);
    kv(c, 3, "Printer Wi-Fi signal", G.st.wifi[0] ? G.st.wifi : "-", P.text);
    kv(c, 4, "This server", G.server_label[0] ? G.server_label : "-", P.text);
    int y = 132 + 5 * 66 + 30 + 28;
    btn(r, PADX, y, 580, 96, "Change Wi-Fi or server", 32, K_NORM, A_SETUP, 0, 0);
    btn(r, PADX + 580 + 32, y, 580, 96, "Sign out this screen", 32, K_DNG, A_ASK, C_SIGNOUT, 0);
}

static void build_page(void) {
    lv_obj_t *r = G.root;
    switch (G.screen) {
    case S_HOME:
        if (G.v.mode == PADDY_MODE_LOWFIL || G.v.mode == PADDY_MODE_RUNOUT) build_alert(r);
        else if (G.v.mode == PADDY_MODE_DONE) build_done(r);
        else build_home(r);
        break;
    case S_DETAILS: build_details(r); break;
    case S_CAMERA: build_camera(r); break;
    case S_CONTROLS: build_controls(r); break;
    case S_FILAMENTS: build_filaments(r); break;
    case S_SETTINGS: build_settings(r); break;
    case S_DISPLAY: build_display(r); break;
    case S_NETWORK: build_network(r); break;
    default: build_home(r); break;
    }
}

/* ---------- overlays: confirm sheets ---------- */

static const struct { const char *t, *b, *ok; bool dng; } CONF[4] = {
    {"Pause the print?", "The toolhead parks and the heaters stay on. You can resume any time.", "Pause", false},
    {"Cancel this print?", "The print stops for good and cannot be resumed.", "Cancel print", true},
    {"Turn the heaters off?", "The print will fail if the nozzle or bed cools down.", "Turn off", true},
    {"Sign out this screen?", "You will need the PIN to use Paddy here again.", "Sign out", true}};

static void hold_tick(lv_timer_t *t) {
    (void)t;
    uint32_t el = lv_tick_elaps(G.hold_t0);
    if (G.hold_bar) lv_obj_set_width(G.hold_bar, 420 * (int)(el > HOLD_MS ? HOLD_MS : el) / HOLD_MS);
    if (el >= HOLD_MS) {
        lv_timer_pause(G.hold_timer);
        G.sheet = SH_NONE;
        char b[64];
        paddy_body_cmd(b, sizeof b, "stop", NULL, 0, 0);
        if (G.cb.cmd) G.cb.cmd(b, G.cb.user);
        play(PADDY_TONE_WARNING); /* Stop was held */
        render(true);
    }
}

static void hold_cb(lv_event_t *e) {
    lv_event_code_t c = lv_event_get_code(e);
    if (c == LV_EVENT_PRESSED) {
        G.hold_t0 = lv_tick_get();
        if (!G.hold_timer) G.hold_timer = lv_timer_create(hold_tick, 30, NULL);
        lv_timer_resume(G.hold_timer);
    } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
        if (G.hold_timer) lv_timer_pause(G.hold_timer);
        if (G.hold_bar) lv_obj_set_width(G.hold_bar, 0);
    }
}

static void build_sheet(void) {
    lv_obj_t *l = G.sheet_l;
    lv_obj_clean(l);
    G.hold_bar = NULL;
    if (G.sheet == SH_NONE) {
        lv_obj_add_flag(l, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(l, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *card_ = box(l, 160, 150, 960, 420, P.card, 32);
    const char *t, *b;
    char buf[240];
    if (G.sheet == SH_STOP) {
        t = "Stop this print?";
        snprintf(buf, sizeof buf, "%s will stop at layer %d. This cannot be undone. Hold Stop to confirm.", G.st.job[0] ? G.st.job : "The print", G.st.layer);
        b = buf;
    } else {
        t = CONF[G.conf].t;
        b = CONF[G.conf].b;
    }
    lab(card_, t, 54, P.text, 48, 36, 860, LV_TEXT_ALIGN_LEFT);
    labw(card_, b, 34, P.dim, 48, 120, 860);
    if (G.sheet == SH_STOP) {
        btn(card_, 48, 290, 420, 100, "Keep printing", 34, K_PRI, A_CLOSE, 0, 0);
        lv_obj_t *h = btn(card_, 492, 290, 420, 100, "Hold to stop", 34, K_DNG, 99, 0, 0);
        lv_obj_set_style_clip_corner(h, true, 0);
        lv_obj_t *bar = box(h, 0, 0, 0, 100, lv_color_mix(P.err, P.dngbg, 120), 0);
        lv_obj_move_to_index(bar, 0);
        G.hold_bar = bar;
        lv_obj_add_event_cb(h, hold_cb, LV_EVENT_ALL, NULL);
    } else {
        btn(card_, 48, 290, 420, 100, "Not now", 34, K_NORM, A_CLOSE, 0, 0);
        btn(card_, 492, 290, 420, 100, CONF[G.conf].ok, 34, CONF[G.conf].dng ? K_DNG : K_PRI, A_OKCONF, 0, 0);
    }
}

/* ---------- full-screen layer: offline, PIN pad, setup ---------- */

static void dots_blink_exec(void *o, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)o, (lv_opa_t)v, 0); }

/* A ring with a symbol in it. The ring pulses only when pulse is true (Animations on). */
static void halo_art(lv_obj_t *l, const char *sym, lv_color_t tone, bool pulse) {
    lv_obj_t *halo = holder(l, 640 - 100, 70, 200, 200);
    lv_obj_set_style_radius(halo, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(halo, tone, 0);
    lv_obj_set_style_bg_opa(halo, LV_OPA_20, 0);
    lv_obj_set_style_border_width(halo, 4, 0);
    lv_obj_set_style_border_color(halo, tone, 0);
    lab(halo, sym, 48, tone, 0, 74, 192, LV_TEXT_ALIGN_CENTER);
    if (pulse) {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, halo);
        lv_anim_set_exec_cb(&a, pulse_exec);
        lv_anim_set_values(&a, 0, 100);
        lv_anim_set_duration(&a, 2200);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);
    }
}

/* Three dots at y that blink while Animations are on and sit still when they are off. */
static void blink_dots(lv_obj_t *l, int y) {
    for (int i = 0; i < 3; i++) {
        lv_obj_t *d = dot(l, 640 - 50 + i * 40, y, 20, P.dim);
        if (G.pf.anim) {
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, d);
            lv_anim_set_exec_cb(&a, dots_blink_exec);
            lv_anim_set_values(&a, 50, 255);
            lv_anim_set_duration(&a, 600);
            lv_anim_set_reverse_duration(&a, 600);
            lv_anim_set_delay(&a, (uint32_t)i * 200);
            lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
            lv_anim_start(&a);
        }
    }
}

static void build_offline(lv_obj_t *l) {
    char head[64], sub[96];
    paddy_offline_text(G.show, G.have_state ? &G.st : NULL, now_s(), head, sizeof head, sub, sizeof sub);
    bool warn = G.show == PADDY_SHOW_WRONG_CODE;
    lv_color_t tone = warn ? P.warn : P.err;
    lv_obj_set_style_bg_color(l, lv_color_mix(tone, P.bg, 40), 0);
    const char *sym = G.show == PADDY_SHOW_SERVER_OFFLINE ? LV_SYMBOL_WIFI : warn ? LV_SYMBOL_WARNING : LV_SYMBOL_CLOSE;
    halo_art(l, sym, tone, G.pf.anim && !warn);
    lab(l, head, OFFLINE_HEAD_PX, P.text, 0, 310, 1280, LV_TEXT_ALIGN_CENTER);
    G.off_sub = lab(l, sub, OFFLINE_SUB_PX, P.dim, 0, 420, 1280, LV_TEXT_ALIGN_CENTER);
    if (G.show != PADDY_SHOW_WRONG_CODE) blink_dots(l, 540);
}

/* The pairing screen: a code to match on a signed-in screen, or why pairing stopped. */
static void build_pair(lv_obj_t *l) {
    const paddy_pair_t *p = &G.pair;
    char head[64], sub[160];
    paddy_pair_text(p, head, sizeof head, sub, sizeof sub);
    lv_obj_set_style_bg_color(l, P.bg, 0);
    if (p->state == PADDY_PAIR_WAITING) {
        lab(l, head, 64, P.text, 0, 36, 1280, LV_TEXT_ALIGN_CENTER);
        int w = 200, gap = 28, x0 = (1280 - (4 * w + 3 * gap)) / 2;
        for (int i = 0; i < 4; i++) {
            lv_obj_t *c = box(l, x0 + i * (w + gap), 140, w, 260, P.card2, 32);
            char d[2] = {p->code[i] ? p->code[i] : ' ', 0};
            lab(c, d, PAIR_CODE_PX, P.text, 0, (260 - PAIR_CODE_PX) / 2 - 22, w, LV_TEXT_ALIGN_CENTER);
        }
        lv_obj_t *s = labw(l, sub, 40, P.dim, 240, 432, 800); /* breaks after the first sentence */
        lv_obj_set_style_text_align(s, LV_TEXT_ALIGN_CENTER, 0);
        blink_dots(l, 552);
        btn(l, 440, 600, 400, 88, "Use PIN instead", 34, K_OUT, A_USEPIN, 0, 0);
        return;
    }
    bool good = p->state == PADDY_PAIR_APPROVED;
    bool busy_ = p->state == PADDY_PAIR_IDLE || p->state == PADDY_PAIR_ASKING || good;
    lv_color_t tone = good ? P.ok : p->state == PADDY_PAIR_EXPIRED ? P.warn : busy_ ? P.acc : P.err;
    lv_obj_set_style_bg_color(l, lv_color_mix(tone, P.bg, 30), 0);
    const char *sym = good ? LV_SYMBOL_OK : busy_ ? LV_SYMBOL_REFRESH : p->state == PADDY_PAIR_DENIED ? LV_SYMBOL_CLOSE : LV_SYMBOL_WARNING;
    halo_art(l, sym, tone, G.pf.anim && busy_ && !good);
    lab(l, head, OFFLINE_HEAD_PX, P.text, 0, 300, 1280, LV_TEXT_ALIGN_CENTER);
    lv_obj_t *s = labw(l, sub, OFFLINE_SUB_PX, P.dim, 140, 410, 1000);
    lv_obj_set_style_text_align(s, LV_TEXT_ALIGN_CENTER, 0);
    if (busy_) blink_dots(l, 560);
    if (good) return;
    if (busy_) {
        btn(l, 440, 600, 400, 88, "Use PIN instead", 34, K_OUT, A_USEPIN, 0, 0);
    } else {
        btn(l, 260, 600, 360, 88, "Try again", 34, K_PRI, A_PAIRRETRY, 0, 0);
        btn(l, 660, 600, 360, 88, "Use PIN instead", 34, K_OUT, A_USEPIN, 0, 0);
    }
}

static void pin_refresh(void) {
    int n = (int)strlen(G.pin);
    for (int i = 0; i < G.pin_dot_n; i++) {
        lv_obj_set_style_bg_color(G.pin_dots[i], i < n ? P.text : P.card2, 0);
    }
    if (G.pin_err_l) lv_label_set_text(G.pin_err_l, G.pin_err);
}

static void build_pin(lv_obj_t *l) {
    char head[64], sub[96];
    (void)sub;
    paddy_offline_text(PADDY_SHOW_ENTER_PIN, NULL, 0, head, sizeof head, sub, sizeof sub);
    lv_obj_set_style_bg_color(l, P.bg, 0);
    lab(l, head, 72, P.text, 64, 150, 600, LV_TEXT_ALIGN_LEFT);
    labw(l, "The PIN shown when Paddy first started.", 40, P.dim, 64, 250, 600);
    G.pin_dot_n = 8;
    for (int i = 0; i < 8; i++) G.pin_dots[i] = dot(l, 64 + i * 56, 400, 34, P.card2);
    G.pin_err_l = labw(l, "", 32, P.err, 64, 470, 600);
    btn(l, 64, 600, 560, 88, "Pair with a code instead", 32, K_OUT, A_USECODE, 0, 0);
    for (int i = 0; i < 12; i++) {
        int col = i % 3, row = i / 3;
        int x = 700 + col * 186, y = 70 + row * 142;
        char t[8];
        if (i < 9) {
            snprintf(t, sizeof t, "%d", i + 1);
            btn(l, x, y, 170, 128, t, 56, K_NORM, A_PIN, i + 1, 0);
        } else if (i == 9) {
            btn(l, x, y, 170, 128, LV_SYMBOL_BACKSPACE, 40, K_NORM, A_PINX, 0, 0);
        } else if (i == 10) {
            btn(l, x, y, 170, 128, "0", 56, K_NORM, A_PIN, 0, 0);
        } else {
            lv_obj_t *go = btn(l, x, y, 170, 128, LV_SYMBOL_OK, 40, K_PRI, A_PINGO, 0, 0);
            if (strlen(G.pin) < 6) disable(go);
        }
    }
    pin_refresh();
}

static void ta_focus_cb(lv_event_t *e) {
    lv_obj_t *ta = lv_event_get_target_obj(e);
    lv_obj_t *kb = lv_event_get_user_data(e);
    lv_keyboard_set_textarea(kb, ta);
}

static lv_obj_t *field(lv_obj_t *l, const char *name, int y, const char *init, bool pw, lv_obj_t *kb) {
    lab(l, name, 26, P.dim, PADX, y, 800, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *ta = lv_textarea_create(l);
    lv_obj_set_pos(ta, PADX, y + 32);
    lv_obj_set_size(ta, 800, 60);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_password_mode(ta, pw);
    lv_textarea_set_text(ta, init);
    lv_obj_set_style_text_font(ta, F(32), 0);
    lv_obj_set_style_text_color(ta, P.text, 0);
    lv_obj_set_style_bg_color(ta, P.card, 0);
    lv_obj_set_style_border_color(ta, P.line, 0);
    lv_obj_set_style_radius(ta, 16, 0);
    lv_obj_add_event_cb(ta, ta_focus_cb, LV_EVENT_FOCUSED, kb);
    return ta;
}

static void build_setup(lv_obj_t *l) {
    lv_obj_set_style_bg_color(l, P.bg, 0);
    lab(l, G.first_boot ? "Set up Paddy" : "Wi-Fi and server", 48, P.text, PADX, 10, 900, LV_TEXT_ALIGN_LEFT);
    lab(l, "Paddy talks only to the Paddy server in your home.", 26, P.dim, PADX, 70, 900, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *kb = lv_keyboard_create(l);
    lv_obj_set_size(kb, 1280, 300);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_text_font(kb, F(30), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, P.card, 0);
    lv_obj_set_style_bg_color(kb, P.card2, LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, P.text, LV_PART_ITEMS);
    G.ta_ssid = field(l, "Wi-Fi name", 108, G.setup_ssid, false, kb);
    G.ta_pass = field(l, "Wi-Fi password", 204, "", true, kb);
    G.ta_srv = field(l, "Server address (for example 192.0.2.10:8080)", 300, G.setup_server, false, kb);
    lv_keyboard_set_textarea(kb, G.ta_ssid);
    btn(l, 920, 150, 316, 92, "Save and connect", 32, K_PRI, A_SETUPSAVE, 0, 0);
    G.found_btn = btn(l, 920, 256, 316, 92, "Use found server", 30, K_NORM, A_USEFOUND, 0, 0);
    if (!G.found[0]) lv_obj_add_flag(G.found_btn, LV_OBJ_FLAG_HIDDEN);
    if (!G.first_boot) btn(l, 920, 362, 316, 56, "Cancel", 30, K_OUT, A_SETUPCANCEL, 0, 0);
    G.status_l = lab(l, G.wifi_status, 26, P.dim, 920, 112, 316, LV_TEXT_ALIGN_LEFT);
}

/* ---------- render ---------- */

static uint32_t h32(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

static uint32_t root_key(void) {
    uint32_t h = 2166136261u;
    h = h32(h, (uint32_t)G.screen);
    h = h32(h, (uint32_t)G.v.mode);
    h = h32(h, (uint32_t)G.v.stage);
    h = h32(h, (uint32_t)(G.v.sel_tray + 1));
    h = h32(h, (uint32_t)G.overlays);
    h = h32(h, (uint32_t)G.pf.theme);
    h = h32(h, (uint32_t)G.pf.tint);
    h = h32(h, (uint32_t)G.pf.anim);
    h = h32(h, (uint32_t)G.pf.sound);
    h = h32(h, (uint32_t)G.show);
    h = h32(h, (uint32_t)(G.cam != NULL));
    h = h32(h, (uint32_t)G.st.light);
    h = h32(h, G.st.job[0] ? (uint32_t)(unsigned char)G.st.job[0] : 0);
    h = h32(h, (uint32_t)(G.st.name[0] ? (unsigned char)G.st.name[0] : 0));
    if (G.screen == S_FILAMENTS || G.screen == S_NETWORK || G.screen == S_HOME) {
        h = h32(h, (uint32_t)G.st.tray_count);
        for (int i = 0; i < G.st.tray_count && G.screen == S_FILAMENTS; i++) {
            const paddy_tray_t *t = &G.st.trays[i];
            h = h32(h, (uint32_t)t->remain);
            h = h32(h, (uint32_t)t->active);
            for (const char *c = t->color; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
            for (const char *c = t->type; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
        }
    }
    if (G.screen == S_CONTROLS) {
        h = h32(h, (uint32_t)G.d.n); h = h32(h, (uint32_t)G.d.b); h = h32(h, (uint32_t)G.d.f); h = h32(h, (uint32_t)G.d.s);
        h = h32(h, (uint32_t)(G.v.nozzle_target * 7 + G.v.bed_target + G.st.fan_part * 13 + G.st.speed));
    }
    if (G.screen == S_NETWORK) {
        for (const char *c = G.st.firmware; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
        for (const char *c = G.st.wifi; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
        for (const char *c = G.server_label; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
    }
    if (G.v.mode == PADDY_MODE_LOWFIL || G.v.mode == PADDY_MODE_RUNOUT) {
        for (const char *c = G.st.error; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
    }
    return h;
}

static uint32_t full_key(void) {
    uint32_t h = 2166136261u;
    h = h32(h, (uint32_t)G.show);
    h = h32(h, (uint32_t)G.setup);
    h = h32(h, (uint32_t)G.first_boot);
    h = h32(h, (uint32_t)G.pf.theme);
    h = h32(h, (uint32_t)G.pf.anim);
    h = h32(h, (uint32_t)(G.have_state ? G.st.name[0] : 0));
    h = h32(h, (uint32_t)G.use_pin);
    h = h32(h, (uint32_t)G.pair.state);
    for (const char *s = G.pair.code; *s; s++) h = h32(h, (uint32_t)(unsigned char)*s);
    for (const char *s = G.pair.message; *s; s++) h = h32(h, (uint32_t)(unsigned char)*s);
    return h;
}

static void sync_camera(void) {
    bool want = G.show == PADDY_SHOW_NORMAL && !G.setup &&
                ((G.screen == S_HOME && busy() && G.v.mode != PADDY_MODE_LOWFIL && G.v.mode != PADDY_MODE_RUNOUT) || G.screen == S_CAMERA);
    if (want != G.want_cam) {
        G.want_cam = want;
        if (G.cb.camera) G.cb.camera(want, G.cb.user);
    }
}

static void rebuild_root(void) {
    pool_n = 0;
    G.nbind = 0;
    G.cam_prev = G.cam_full = NULL;
    lv_obj_clean(G.root);
    load_pal(G.pf.theme);
    lv_obj_set_style_bg_color(G.root, tint_color(), 0);
    build_page();
    G.built_root = true;
    refresh_live();
}

static void render(bool force) {
    if (!G.root) return;
    paddy_show_t sh = paddy_select_show(G.link, G.have_state ? &G.st : NULL);
    if (sh != G.show) {
        G.show = sh;
    }
    if (G.have_state) paddy_view_derive(&G.st, G.dismissed, &G.v);
    if (G.have_state && !G.d.touched) {
        G.d.n = G.v.nozzle_target; G.d.b = G.v.bed_target; G.d.f = G.st.fan_part; G.d.s = G.st.speed;
    }
    load_pal(G.pf.theme);
    uint32_t fk = full_key();
    bool full_changed = force || !G.built_full || fk != G.key_full;
    uint32_t rk = root_key();
    uint32_t sk = (uint32_t)(G.sheet * 17 + G.conf + 1 + (G.sheet == SH_STOP ? G.st.layer : 0));
    if (force || !G.built_root || rk != G.key_root) {
        G.key_root = rk;
        rebuild_root();
    } else {
        refresh_live();
    }
    if (force || !G.built_sheet || sk != G.key_sheet) {
        G.key_sheet = sk;
        build_sheet();
        G.built_sheet = true;
    }
    if (full_changed) {
        G.key_full = fk;
        lv_obj_clean(G.full_l);
        G.off_sub = NULL;
        G.pin_dot_n = 0;
        G.pin_err_l = G.found_btn = G.status_l = NULL;
        G.ta_ssid = G.ta_pass = G.ta_srv = NULL;
        if (!G.setup && G.show != PADDY_SHOW_SERVER_OFFLINE && G.show != PADDY_SHOW_WRONG_CODE &&
            G.show != PADDY_SHOW_PRINTER_OFFLINE && G.show != PADDY_SHOW_ENTER_PIN) {
            lv_obj_add_flag(G.full_l, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(G.full_l, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_opa(G.full_l, LV_OPA_COVER, 0);
            if (G.setup) build_setup(G.full_l);
            else if (G.show == PADDY_SHOW_ENTER_PIN) { if (G.use_pin) build_pin(G.full_l); else build_pair(G.full_l); }
            else build_offline(G.full_l);
        }
        G.built_full = true;
    }
    sync_camera();
}

/* ---------- actions ---------- */

static void post(const char *action, const char *kind, int value, int on) {
    char b[96];
    paddy_body_cmd(b, sizeof b, action, kind, value, on);
    if (G.cb.cmd) G.cb.cmd(b, G.cb.user);
}

static void go(int s) {
    if (G.sp < 8) G.stack[G.sp++] = G.screen;
    G.screen = s;
    G.d.touched = false;
    if (s == S_CAMERA) G.overlays = true;
}

static void act(int a, int v, int k) {
    switch (a) {
    case A_GO: go(v); break;
    case A_BACK: G.screen = G.sp ? G.stack[--G.sp] : S_HOME; G.sheet = SH_NONE; break;
    case A_LIGHT: post("light", NULL, 0, !G.st.light); return;
    case A_ASK: G.conf = v; G.sheet = SH_CONFIRM; break;
    case A_OKCONF:
        G.sheet = SH_NONE;
        if (G.conf == C_PAUSE) post("pause", NULL, 0, 0);
        else if (G.conf == C_CANCEL) post("stop", NULL, 0, 0);
        else if (G.conf == C_COOL) { post("heat", "nozzle", 0, 0); post("heat", "bed", 0, 0); G.d.n = G.d.b = 0; }
        else if (G.conf == C_SIGNOUT) {
            G.screen = S_HOME; G.sp = 0;
            if (G.cb.sign_out) G.cb.sign_out(G.cb.user);
        }
        break;
    case A_CLOSE: G.sheet = SH_NONE; break;
    case A_STOPASK: G.sheet = SH_STOP; break;
    case A_RESUME: post("resume", NULL, 0, 0); return;
    case A_DISMISS: G.dismissed = true; break;
    case A_DONE: G.screen = S_HOME; G.sp = 0; G.dismissed = false; break;
    case A_SLOT: G.v.sel_tray = v; break;
    case A_STEP: {
        G.d.touched = true;
        int *t = k ? &G.d.b : &G.d.n;
        int mx = k ? 110 : 300;
        *t += v;
        if (*t < 0) *t = 0;
        if (*t > mx) *t = mx;
        break;
    }
    case A_PRE:
        G.d.touched = true;
        if (v == 0) { G.d.n = 215; G.d.b = 60; }
        else if (v == 1) { G.d.n = 250; G.d.b = 70; }
        else if (busy()) { G.conf = C_COOL; G.sheet = SH_CONFIRM; }
        else { G.d.n = 0; G.d.b = 0; }
        break;
    case A_SPD:
        G.d.touched = true;
        if (v > 0) G.d.s = v;
        break;
    case A_APPLY:
        if (G.d.n != G.v.nozzle_target) post("heat", "nozzle", G.d.n, 0);
        if (G.d.b != G.v.bed_target) post("heat", "bed", G.d.b, 0);
        if (G.d.f != G.st.fan_part) post("fan", "part", G.d.f, 0);
        if (G.d.s != G.st.speed) post("speed", NULL, G.d.s, 0);
        G.d.touched = false;
        break;
    case A_THEME:
        G.pf.theme = v;
        if (G.cb.save_pref) G.cb.save_pref("theme", v, G.cb.user);
        break;
    case A_SOUND:
        G.pf.sound = v;
        if (G.cb.save_pref) G.cb.save_pref("sound", v, G.cb.user);
        play(PADDY_TONE_SUCCESS); /* a sample, as the web app does; silent when Off */
        break;
    case A_PAIRRETRY:
        paddy_pair_start(&G.pair);
        if (G.cb.pair) G.cb.pair(PADDY_PAIRCMD_RETRY, G.cb.user);
        break;
    case A_USEPIN:
        G.use_pin = true;
        G.pin[0] = 0;
        if (G.cb.pair) G.cb.pair(PADDY_PAIRCMD_PIN, G.cb.user);
        break;
    case A_USECODE:
        G.use_pin = false;
        paddy_pair_start(&G.pair);
        if (G.cb.pair) G.cb.pair(PADDY_PAIRCMD_CODE, G.cb.user);
        break;
    case A_PIN:
        if (strlen(G.pin) < 12) {
            size_t n = strlen(G.pin);
            G.pin[n] = (char)('0' + v);
            G.pin[n + 1] = 0;
            G.pin_err[0] = 0;
        }
        break;
    case A_PINX:
        if (G.pin[0]) G.pin[strlen(G.pin) - 1] = 0;
        break;
    case A_PINGO:
        if (G.cb.login) G.cb.login(G.pin, G.cb.user);
        G.pin[0] = 0;
        break;
    case A_OVT: G.overlays = !G.overlays; break;
    case A_SETUP: G.setup = true; G.first_boot = false; break;
    case A_SETUPCANCEL: G.setup = false; break;
    case A_USEFOUND:
        if (G.ta_srv) lv_textarea_set_text(G.ta_srv, G.found);
        return;
    case A_SETUPSAVE:
        if (G.cb.save_setup && G.ta_ssid && G.ta_pass && G.ta_srv)
            G.cb.save_setup(lv_textarea_get_text(G.ta_ssid), lv_textarea_get_text(G.ta_pass), lv_textarea_get_text(G.ta_srv), G.cb.user);
        G.setup = false;
        break;
    default: break;
    }
    if (a == A_PIN || a == A_PINX || a == A_PINGO) {
        pin_refresh();
        if (a == A_PINGO) render(false);
        return;
    }
    render(true);
}

static void on_click(lv_event_t *e) {
    ab_t *a = lv_event_get_user_data(e);
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        /* the fan slider */
        lv_obj_t *s = lv_event_get_target_obj(e);
        G.d.touched = true;
        G.d.f = (int)lv_slider_get_value(s);
        if (G.sub_l) {
            char t[24];
            snprintf(t, sizeof t, "Fan %d%%", G.d.f);
            lv_label_set_text(G.sub_l, t);
        }
        return;
    }
    if (a) {
        play(PADDY_TONE_TAP);
        act(a->a, a->v, a->k);
    }
}

static void sw_cb(lv_event_t *e) {
    int which = (int)(intptr_t)lv_event_get_user_data(e);
    bool on = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
    play(PADDY_TONE_TAP);
    if (which == 1) {
        G.pf.tint = on;
        if (G.cb.save_pref) G.cb.save_pref("tint", on, G.cb.user);
    } else {
        G.pf.anim = on;
        if (G.cb.save_pref) G.cb.save_pref("anim", on, G.cb.user);
    }
    render(true);
}

static void clock_tick(lv_timer_t *t) {
    (void)t;
    if (G.show == PADDY_SHOW_PRINTER_OFFLINE && G.off_sub) { /* "Last seen N min ago" */
        char h[64], t[96];
        paddy_offline_text(G.show, G.have_state ? &G.st : NULL, now_s(), h, sizeof h, t, sizeof t);
        if (strcmp(t, lv_label_get_text(G.off_sub)) != 0) lv_label_set_text(G.off_sub, t);
    }
}

/* ---------- public API ---------- */

void paddy_ui_init(const paddy_ui_cbs_t *cbs, const paddy_ui_prefs_t *prefs) {
    memset(&G, 0, sizeof G);
    G.cb = *cbs;
    G.pf = *prefs;
    G.link = PADDY_LINK_DOWN;
    G.show = PADDY_SHOW_SERVER_OFFLINE;
    G.overlays = true;
    load_pal(G.pf.theme);
    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(lv_layer_top()); /* a second init (the simulator does this) starts from a clean screen */
    lv_obj_clean(scr);
    lv_obj_remove_style_all(scr);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(scr, hx(0x000000), 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    G.root = holder(scr, 0, 0, PADDY_W, PADDY_H);
    lv_obj_set_style_bg_opa(G.root, LV_OPA_COVER, 0);
    G.sheet_l = holder(lv_layer_top(), 0, 0, PADDY_W, PADDY_H);
    lv_obj_add_flag(G.sheet_l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(G.sheet_l, hx(0x000000), 0);
    lv_obj_set_style_bg_opa(G.sheet_l, LV_OPA_60, 0);
    lv_obj_add_flag(G.sheet_l, LV_OBJ_FLAG_HIDDEN);
    G.full_l = holder(lv_layer_top(), 0, 0, PADDY_W, PADDY_H);
    lv_obj_add_flag(G.full_l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(G.full_l, LV_OBJ_FLAG_HIDDEN);
    /* the confirm sheet sits above the full-screen layer's own content only for the page; keep it under offline/PIN */
    lv_obj_move_background(G.sheet_l);
    G.clock_timer = lv_timer_create(clock_tick, 30000, NULL);
    render(true);
}

void paddy_ui_set_link(paddy_link_t link) {
    if (link == G.link) return;
    if (link == PADDY_LINK_401) {
        G.use_pin = false; /* a screen that must sign in starts with pairing */
        G.pin[0] = 0;
        paddy_pair_init(&G.pair);
    }
    G.link = link;
    render(false);
}

void paddy_ui_set_state(const paddy_state_t *s) {
    G.st = *s;
    G.have_state = true;
    if (G.v.mode != PADDY_MODE_PRINTING) G.dismissed = G.dismissed && G.v.mode == PADDY_MODE_LOWFIL;
    render(false);
}

void paddy_ui_set_login_error(const char *msg) {
    snprintf(G.pin_err, sizeof G.pin_err, "%s", msg ? msg : "");
    pin_refresh();
}

void paddy_ui_set_pair(const paddy_pair_t *p) {
    G.pair = *p;
    render(false);
}

void paddy_ui_set_pin_mode(bool pin) {
    G.use_pin = pin;
    render(true);
}

void paddy_ui_set_camera(const lv_image_dsc_t *img) {
    bool had = G.cam != NULL;
    G.cam = img;
    if ((img != NULL) != had) render(true);
}

void paddy_ui_camera_updated(void) {
    if (G.cam_prev) lv_obj_invalidate(G.cam_prev);
    if (G.cam_full) lv_obj_invalidate(G.cam_full);
}

void paddy_ui_show_setup(const char *ssid, const char *server, bool first_boot) {
    snprintf(G.setup_ssid, sizeof G.setup_ssid, "%s", ssid ? ssid : "");
    snprintf(G.setup_server, sizeof G.setup_server, "%s", server ? server : "");
    G.setup = true;
    G.first_boot = first_boot;
    render(true);
}

void paddy_ui_set_found_server(const char *hp) {
    snprintf(G.found, sizeof G.found, "%s", hp ? hp : "");
    if (G.found_btn) {
        if (G.found[0]) lv_obj_remove_flag(G.found_btn, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(G.found_btn, LV_OBJ_FLAG_HIDDEN);
    }
}

void paddy_ui_set_wifi_status(const char *text) {
    snprintf(G.wifi_status, sizeof G.wifi_status, "%s", text ? text : "");
    if (G.status_l) lv_label_set_text(G.status_l, G.wifi_status);
}

void paddy_ui_set_server_label(const char *text) {
    snprintf(G.server_label, sizeof G.server_label, "%s", text ? text : "");
}

void paddy_ui_goto(const char *name) {
    static const char *names[S_COUNT] = {"home", "details", "camera", "controls", "filaments", "settings", "display", "network"};
    for (int i = 0; i < S_COUNT; i++) {
        if (!strcmp(name, names[i])) {
            G.sp = 0;
            G.screen = i;
            G.sheet = SH_NONE;
            G.setup = false;
            if (i == S_CAMERA) G.overlays = true;
            render(true);
            return;
        }
    }
}

void paddy_ui_open_sheet(const char *which) {
    if (!strcmp(which, "stop")) G.sheet = SH_STOP;
    else if (!strcmp(which, "pause")) { G.sheet = SH_CONFIRM; G.conf = C_PAUSE; }
    else if (!strcmp(which, "cancel")) { G.sheet = SH_CONFIRM; G.conf = C_CANCEL; }
    render(true);
}
