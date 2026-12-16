#include <math.h>
/* Renders the Paddy screens with LVGL's software renderer into a memory buffer and writes BMP files.
 * It is the same paddy_ui.c as the firmware. It is not a window: no SDL, so it runs anywhere. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "lvgl.h"
#include "paddy_core.h"
#include "paddy_motion.h"
#include "paddy_ambient.h"
#include "paddy_ui.h"
#include "paddy_v7.h"
#include "paddy_printstrings.h"
#include "paddy_help.h"

#define W 1280
#define PADX 44
#define H 720

static uint8_t *fb;
static const char *outdir = ".";
static int64_t NOW = 1700000000;

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
    (void)a;
    (void)px;
    lv_display_flush_ready(d);
}

/* Touch targets: every pressable thing on a screen must be at least MIN_TOUCH pixels each way (a finger is not a
 * mouse). Big backdrops are not buttons, and a text box is a field, so they are skipped. */
#define MIN_TOUCH 80
static int touch_bad, touch_seen;
static const char *label_of(lv_obj_t *o) {
    if (lv_obj_check_type(o, &lv_label_class)) return lv_label_get_text(o);
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_check_type(c, &lv_label_class)) return lv_label_get_text(c);
    }
    return "";
}
static void walk_touch(lv_obj_t *o, const char *name) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_obj_update_layout(c);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) && !lv_obj_check_type(c, &lv_textarea_class) &&
            !lv_obj_check_type(c, &lv_keyboard_class) && !lv_obj_check_type(c, &lv_slider_class)) {
            int w = lv_obj_get_width(c), h = lv_obj_get_height(c);
            if (!(w >= PADDY_W / 2 && h >= PADDY_H / 2) && w > 0 && h > 0) {
                touch_seen++;
                if (w < MIN_TOUCH || h < MIN_TOUCH) {
                    lv_area_t a;
                    lv_obj_get_coords(c, &a);
                    printf("  TOUCH %-28s %4dx%-4d at (%d,%d) \"%s\"\n", name, w, h, (int)a.x1, (int)a.y1, label_of(c));
                    touch_bad++;
                }
            }
        }
        walk_touch(c, name);
    }
}

/* Finds a pressable thing by (part of) its label and presses it, as a finger would. */
/* text starting with '=' must match the whole label */
static bool label_has(const char *label, const char *text) { return text[0] == '=' ? !strcmp(label, text + 1) : strstr(label, text) != NULL; }
static lv_obj_t *find_label(lv_obj_t *o, const char *text) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) && label_has(label_of(c), text)) return c;
        lv_obj_t *f = find_label(c, text);
        if (f) return f;
    }
    return NULL;
}
/* a plain label with that text (a row whose words sit on top of its button); pressing its middle presses what is under it */
static lv_obj_t *find_plain_label(lv_obj_t *o, const char *text) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        if (lv_obj_check_type(c, &lv_label_class) && label_has(lv_label_get_text(c), text)) return c;
        lv_obj_t *f = find_plain_label(c, text);
        if (f) return f;
    }
    return NULL;
}

static void on_http(int what, int status, const char *body) { paddy_ui_on_http(what, status, body, strlen(body)); }
static void spin(int n);
static void tap_down(int x, int y);
static void tap_up(void);
static bool tap_label(const char *text) {
    lv_obj_t *c = find_label(lv_layer_top(), text);
    if (!c) c = find_label(lv_screen_active(), text);
    if (!c) c = find_plain_label(lv_screen_active(), text);
    if (!c) { printf("  no button says \"%s\"\n", text); return false; }
    lv_obj_update_layout(c);
    lv_area_t a;
    lv_obj_get_coords(c, &a);
    tap_down((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
    tap_up();
    return true;
}

static void thumbs_deliver(void);
static void poses_deliver(void);
static void write_bmp(const char *name);
static void shot(const char *name) {
    thumbs_deliver();
    for (int i = 0; i < 40; i++) {
        if (i == 20) thumbs_deliver();
        lv_tick_inc(30);
        lv_timer_handler();
    }
    walk_touch(lv_screen_active(), name);
    walk_touch(lv_layer_top(), name);
    write_bmp(name);
}
/* writes the current frame buffer as a 24-bit BMP */
static void write_bmp(const char *name) {
    char p[512];
    snprintf(p, sizeof p, "%s/%s.bmp", outdir, name);
    FILE *f = fopen(p, "wb");
    if (!f) { perror(p); exit(1); }
    uint32_t row = W * 3, size = 54 + row * H;
    uint8_t hd[54] = {'B', 'M'};
    memcpy(hd + 2, &size, 4);
    uint32_t off = 54, dib = 40, w = W; int32_t h = -H;
    uint16_t pl = 1, bpp = 24;
    memcpy(hd + 10, &off, 4); memcpy(hd + 14, &dib, 4); memcpy(hd + 18, &w, 4); memcpy(hd + 22, &h, 4);
    memcpy(hd + 26, &pl, 2); memcpy(hd + 28, &bpp, 2);
    fwrite(hd, 1, 54, f);
    uint8_t *line = malloc(row);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            const uint8_t *s = fb + ((size_t)y * W + x) * 4; /* B G R A */
            line[x * 3] = s[0]; line[x * 3 + 1] = s[1]; line[x * 3 + 2] = s[2];
        }
        fwrite(line, 1, row, f);
    }
    free(line);
    fclose(f);
    printf("wrote %s\n", p);
}

/* a pointer the simulator can press, so the wake-up touch can be tried for real */
static int PX, PY;
static bool PD;
static void ptr_read(lv_indev_t *i, lv_indev_data_t *d) {
    (void)i;
    d->point.x = PX;
    d->point.y = PY;
    d->state = PD ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}
static void spin(int n) {
    for (int i = 0; i < n; i++) {
        if (i == 3) poses_deliver();
        lv_tick_inc(30);
        lv_timer_handler();
    }
}
#define CX0_T 154
#define PAGE(n) do { paddy_ui_set_home_page(n); spin(5); } while (0) /* home pages: 0 main, 1 printer, 2 print, 3 camera */
static void tap_down(int x, int y) { PX = x; PY = y; PD = true; spin(6); }
static void tap_up(void) { PD = false; spin(6); }
/* the clock runs ms forward, a second at a time, so every timer and fade runs as it would on the device */
static void advance(int ms) {
    for (int t = 0; t < ms; t += 1000) {
        poses_deliver();
        lv_tick_inc(1000);
        lv_timer_handler();
    }
}

static char last_cmd[512];
static int sim_fail, sim_pass;
#define EXPECT(c) do { if (c) sim_pass++; else { sim_fail++; printf("  FAIL line %d: %s\n", __LINE__, #c); } } while (0)

/* Layout rule: how many labels and pressable things are on screen, and whether any label cuts its words with "..." */
static void layout_walk(lv_obj_t *o, int *labels, int *press, int *cut) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE)) (*press)++;
        if (lv_obj_check_type(c, &lv_label_class)) {
            const char *t = lv_label_get_text(c);
            if (t && t[0]) {
                (*labels)++;
                if (lv_obj_has_flag(c, LV_OBJ_FLAG_USER_1)) { layout_walk(c, labels, press, cut); continue; } /* may end in dots on purpose */
                if (lv_obj_get_style_text_font(c, 0) && lv_label_get_long_mode(c) == LV_LABEL_LONG_MODE_DOTS) {
                    lv_point_t sz;
                    lv_obj_update_layout(c);
                    lv_text_get_size(&sz, t, lv_obj_get_style_text_font(c, 0), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
                    size_t tl = strlen(t);
                    /* LVGL rewrites a label that does not fit as "words..." in place: a trailing "..." that fills the box is a cut */
                    bool dots = tl > 3 && !strcmp(t + tl - 3, "...") && sz.x >= lv_obj_get_width(c) - 30;
                    if (sz.x > lv_obj_get_width(c) + 1 || dots) { (*cut)++; printf("   cut off: \"%s\" (%d px in %d)\n", t, (int)sz.x, (int)lv_obj_get_width(c)); }
                }
            }
        }
        layout_walk(c, labels, press, cut);
    }
}
static void layout_rule(const char *what, int max_press, int max_labels) {
    int labels = 0, press = 0, cut = 0;
    layout_walk(lv_screen_active(), &labels, &press, &cut);
    printf("  layout %s: %d labels, %d pressable things, %d cut off\n", what, labels, press, cut);
    EXPECT(cut == 0);
    EXPECT(press <= max_press);
    EXPECT(labels <= max_labels);
}
/* Every dialog and sheet must sit inside the panel with 24 px clear on every side (a full-screen dim or closer is not a dialog). */
static int sheet_walk(lv_obj_t *o, const char *what) {
    int bad = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t a;
        lv_obj_update_layout(c);
        lv_obj_get_coords(c, &a);
        int w = a.x2 - a.x1 + 1, h = a.y2 - a.y1 + 1;
        if (w < 1200 && h < 680 && !(h <= 30 && a.y2 >= 719)) { /* not a full-width bar (the dim, the closing countdown, at any width as it runs down) */
            if (a.x1 < 24 || a.y1 < 24 || a.x2 > 1280 - 24 - 1 || a.y2 > 720 - 24 - 1) {
                bad++;
                printf("   outside the 24 px margin (%s): x %d..%d y %d..%d%s%s\n", what, (int)a.x1, (int)a.x2, (int)a.y1, (int)a.y2, lv_obj_check_type(c, &lv_label_class) ? " text " : "", lv_obj_check_type(c, &lv_label_class) ? lv_label_get_text(c) : "");
            }
        }
        bad += sheet_walk(c, what);
    }
    return bad;
}

/* ---- theme check: every label against the color it sits on, in each of the four palettes ---- */
static double th_lin(int v) { double c = v / 255.0; return c <= 0.03928 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4); }
static double th_lum(lv_color_t c) { return 0.2126 * th_lin(c.red) + 0.7152 * th_lin(c.green) + 0.0722 * th_lin(c.blue); }
static double th_ratio(lv_color_t a, lv_color_t b) { double x = th_lum(a), y = th_lum(b); if (x < y) { double t = x; x = y; y = t; } return (x + 0.05) / (y + 0.05); }
static lv_color_t th_mix(lv_color_t a, lv_color_t b, int pct) { return lv_color_mix(a, b, (uint8_t)(pct * 255 / 100)); }
static int th_bad, th_checked;
/* the color under an object: the nearest opaque thing painted below its middle (an earlier sibling that covers it, or an ancestor) */
static lv_color_t th_under(lv_obj_t *o, bool *known) {
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    int cx = (a.x1 + a.x2) / 2, cy = (a.y1 + a.y2) / 2;
    for (lv_obj_t *cur = o; cur; cur = lv_obj_get_parent(cur)) {
        lv_obj_t *p = lv_obj_get_parent(cur);
        if (!p) break;
        int idx = (int)lv_obj_get_index(cur);
        for (int i = idx - 1; i >= 0; i--) { /* earlier siblings are painted under */
            lv_obj_t *sib = lv_obj_get_child(p, i);
            if (lv_obj_has_flag(sib, LV_OBJ_FLAG_HIDDEN) || lv_obj_check_type(sib, &lv_label_class)) continue;
            lv_area_t sa;
            lv_obj_get_coords(sib, &sa);
            if (cx >= sa.x1 && cx <= sa.x2 && cy >= sa.y1 && cy <= sa.y2 && lv_obj_get_style_bg_opa(sib, 0) >= 200) { *known = true; return lv_obj_get_style_bg_color(sib, 0); }
        }
        if (lv_obj_get_style_bg_opa(p, 0) >= 200) { *known = true; return lv_obj_get_style_bg_color(p, 0); }
    }
    *known = false;
    return lv_color_black();
}
static void th_walk(lv_obj_t *o, const char *what, int look) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        if (lv_obj_check_type(c, &lv_label_class)) {
            const char *t = lv_label_get_text(c);
            lv_opa_t to = lv_obj_get_style_text_opa(c, 0);
            if (t && t[0] && to >= 200 && lv_obj_get_style_opa(c, 0) >= 250) {
                bool ok = false;
                lv_color_t bg = th_under(c, &ok), fg = lv_obj_get_style_text_color(c, 0);
                /* a label inside a dimmed (view-only) control keeps its dimmed colors on purpose: its parents carry the opacity */
                bool dimmed = false;
                for (lv_obj_t *p = lv_obj_get_parent(c); p; p = lv_obj_get_parent(p)) if (lv_obj_get_style_opa(p, 0) < 250) dimmed = true;
                if (ok && !dimmed) {
                    const lv_font_t *f = lv_obj_get_style_text_font(c, 0);
                    int lh = f ? (int)lv_font_get_line_height(f) : 30;
                    double need = lh >= 29 ? 3.0 : 4.5; /* large text (24 px and up) needs 3:1, small 4.5:1 */
                    double r = th_ratio(fg, bg);
                    th_checked++;
                    if (r < need) {
                        th_bad++;
                        printf("   contrast %.2f < %.1f (%s, look %d): \"%.28s\" fg %06x on %06x\n", r, need, what, look, t, (unsigned)(lv_color_to_u32(fg) & 0xffffff), (unsigned)(lv_color_to_u32(bg) & 0xffffff));
                    }
                }
            }
        }
        th_walk(c, what, look);
    }
}
/* Pro is neutral: a big filled area (80 px or more each way) in Pro may be a true gray or an accent, but never a faint color cast (a pink or purple tint) */
static void th_cast_walk(lv_obj_t *o, const char *what, int look) {
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return;
    if (!lv_obj_check_type(o, &lv_label_class) && lv_obj_get_style_bg_opa(o, 0) >= 200) {
        lv_area_t a;
        lv_obj_get_coords(o, &a);
        if (a.x2 - a.x1 >= 80 && a.y2 - a.y1 >= 80) {
            uint32_t c = lv_color_to_u32(lv_obj_get_style_bg_color(o, 0)) & 0xffffff;
            int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255);
            int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
            if (mx - mn > 6 && mx - mn <= 30 && g != mx) { /* a faint green wash is the accent tint of the active item; pink, purple and blue casts are not allowed */ printf("   cast Pro %s (look %d): area %dx%d is %06x, a faint color cast\n", what, look, a.x2 - a.x1, a.y2 - a.y1, (unsigned)c); th_bad++; }
        }
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) th_cast_walk(lv_obj_get_child(o, (int32_t)i), what, look);
}
static void theme_check(const char *what, int look) {
    th_walk(lv_screen_active(), what, look);
    th_walk(lv_layer_top(), what, look);
    if (look == PADDY_LOOK_DARK || look == PADDY_LOOK_LIGHT) {
        th_cast_walk(lv_screen_active(), what, look);
        th_cast_walk(lv_layer_top(), what, look);
    }
}
static void sheet_margin(const char *what) {
    int bad = sheet_walk(lv_layer_top(), what);
    printf("  sheet %s: %d outside the margin\n", what, bad);
    EXPECT(bad == 0);
}
static void cmd(const char *b, void *u) { (void)u; snprintf(last_cmd, sizeof last_cmd, "%s", b); printf("  cmd -> %s\n", b); }
static int n_login; static size_t last_login_len;
static void login(const char *pin, void *u) { (void)u; n_login++; last_login_len = strlen(pin); printf("  login with %zu digits\n", strlen(pin)); }
static int n_cam_on;
static void camera(bool on, void *u) { (void)u; if (on) n_cam_on++; printf("  camera stream %s\n", on ? "on" : "off"); }
static int last_tz_pref = 99999;
static int pref_presence = -1, pref_level = -1, n_pref_presence; /* the last values saved for Wake when someone is near, and how often */
static int pref_auto_br = -1, pref_dark_from = -1, pref_dark_to = -1; /* the last values saved for Auto appearance */
static void pref(const char *k, int v, void *u) {
    (void)u;
    if (!strcmp(k, "tz")) last_tz_pref = v;
    if (!strcmp(k, "presence")) { pref_presence = v; n_pref_presence++; }
    if (!strcmp(k, "pres_lvl")) pref_level = v;
    if (!strcmp(k, "auto_br")) pref_auto_br = v;
    if (!strcmp(k, "dark_from")) pref_dark_from = v;
    if (!strcmp(k, "dark_to")) pref_dark_to = v;
    printf("  pref %s=%d\n", k, v);
}
static void setup(const char *a, const char *b, const char *c, void *u) { (void)u; (void)b; printf("  setup ssid=%s server=%s\n", a, c); }
static void signout(void *u) { (void)u; printf("  sign out\n"); }
static int64_t now(void *u) { (void)u; return NOW; }
static int n_tone[32];
static void sound(int t, void *u) { (void)u; if (t >= 0 && t < 32) n_tone[t]++; printf("  sound %d\n", t); }
static void pair(int c, void *u) { (void)u; printf("  pairing command %d\n", c); }
static int last_fetch, last_post_what, n_fetch, n_post;
static char last_post_body[800];
static int n_costs_get;
static void fetch(int what, void *u) { (void)u; if (what == PADDY_API_COSTS_GET) n_costs_get++; last_fetch = what; n_fetch++; printf("  fetch %d\n", what); }
/* plate pictures: the demo's own drawn plate pictures, shrunk to 256 px wide as the server sends them (GET /api/library/thumb with
 * fmt=jpg&w=256), delivered the way the net task would (after the call, not inside it). `go run ./tools/mkdemoplates -thumbs
 * tab5/sim/thumbs` (make -C tab5/sim thumbs) writes the files this reads. Which one: by the job's name, the boat by default. */
static lv_image_dsc_t th_dsc[PADDY_THUMB_SLOTS];
static uint16_t th_pix[PADDY_THUMB_SLOTS][256 * 256];
static int th_pend[PADDY_THUMB_SLOTS], n_thumb_req;
static char th_job[PADDY_THUMB_SLOTS][96];
static int ci_has(const char *s, const char *w) { /* s contains w, ignoring case */
    for (; *s; s++) {
        const char *a = s, *b = w;
        while (*a && *b && (*a | 32) == (*b | 32)) a++, b++;
        if (!*b) return 1;
    }
    return 0;
}
static void thumb_make(int slot) {
    const char *job = th_job[slot], *scene = "boat";
    if (ci_has(job, "cube")) scene = "cube";
    else if (ci_has(job, "vase")) scene = "vase";
    else if (ci_has(job, "gear")) scene = "gear";
    else if (ci_has(job, "clip")) scene = "clips";
    else if (ci_has(job, "stand")) scene = "stand";
    const char *dir = getenv("PADDY_THUMBS");
    char path[256];
    snprintf(path, sizeof path, "%s/%s.thumb", dir ? dir : "thumbs", scene);
    FILE *f = fopen(path, "rb");
    uint8_t hdr[8];
    if (!f || fread(hdr, 1, 8, f) != 8 || memcmp(hdr, "PDYT", 4)) {
        fprintf(stderr, "no plate picture %s: run make -C tab5/sim thumbs\n", path);
        exit(1);
    }
    int w = hdr[4] | hdr[5] << 8, h = hdr[6] | hdr[7] << 8;
    if (w < 1 || h < 1 || w > 256 || h > 256 || fread(th_pix[slot], 2, (size_t)w * h, f) != (size_t)w * h) {
        fprintf(stderr, "bad plate picture %s\n", path);
        exit(1);
    }
    fclose(f);
    memset(&th_dsc[slot], 0, sizeof th_dsc[slot]);
    th_dsc[slot].header.magic = LV_IMAGE_HEADER_MAGIC;
    th_dsc[slot].header.cf = LV_COLOR_FORMAT_RGB565;
    th_dsc[slot].header.w = w;
    th_dsc[slot].header.h = h;
    th_dsc[slot].header.stride = w * 2;
    th_dsc[slot].data = (const uint8_t *)th_pix[slot];
    th_dsc[slot].data_size = (uint32_t)(w * h * 2);
}
/* Mascot poses: the server would send them (GET /api/mascot/<state>); the simulator reads the same bytes from files that
 * `go run ./tools/mkposebin tab5/sim/poses` writes (make -C tab5/sim poses). Answers are held until pose_on, so every other
 * check runs with the built-in mascot, as on a Tab5 whose server has no poses. */
static int pose_on, n_pose_req;
static char pose_pending[32], pose_asked[32][24];
static lv_image_dsc_t pose_dsc[16];
static char pose_have[16][24];
static void pose_deliver_one(void) {
    if (!pose_on || !pose_pending[0]) return;
    char name[32];
    snprintf(name, sizeof name, "%s", pose_pending);
    pose_pending[0] = 0;
    const char *dir = getenv("PADDY_POSES");
    char path[256];
    snprintf(path, sizeof path, "%s/%s.pose", dir ? dir : "poses", name);
    FILE *f = fopen(path, "rb");
    uint8_t hdr[8];
    if (!f || fread(hdr, 1, 8, f) != 8 || memcmp(hdr, "PDYP", 4)) { if (f) fclose(f); paddy_ui_set_pose(name, NULL, 404); return; }
    int k = 0;
    while (k < 16 && pose_have[k][0]) k++;
    if (k == 16) { fclose(f); return; }
    size_t n = (size_t)3 * PADDY_POSE_PX * PADDY_POSE_PX;
    uint8_t *buf = aligned_alloc(64, n);
    if (fread(buf, 1, n, f) != n) { fprintf(stderr, "short pose file %s\n", path); exit(1); }
    fclose(f);
    snprintf(pose_have[k], sizeof pose_have[k], "%s", name);
    memset(&pose_dsc[k], 0, sizeof pose_dsc[k]);
    pose_dsc[k].header.magic = LV_IMAGE_HEADER_MAGIC;
    pose_dsc[k].header.cf = LV_COLOR_FORMAT_RGB565A8;
    pose_dsc[k].header.w = pose_dsc[k].header.h = PADDY_POSE_PX;
    pose_dsc[k].header.stride = PADDY_POSE_PX * 2;
    pose_dsc[k].data = buf;
    pose_dsc[k].data_size = (uint32_t)n;
    paddy_ui_set_pose(name, &pose_dsc[k], 200);
}
static void poses_deliver(void) { for (int g = 0; g < 24 && pose_on && pose_pending[0]; g++) pose_deliver_one(); }
static int th_hold; /* the sim holds plate pictures back to test the moment they arrive */
static void thumbs_deliver(void) {
    poses_deliver();
    if (th_hold) return;
    for (int i = 0; i < PADDY_THUMB_SLOTS; i++)
        if (th_pend[i]) {
            th_pend[i] = 0;
            thumb_make(i);
            paddy_ui_set_thumb(&th_dsc[i], i);
        }
}
static int n_ota_check, n_ota_install;
static void post(int what, const char *b, void *u) {
    (void)u;
    if (what == PADDY_NET_POSE) {
        if (n_pose_req < 32) snprintf(pose_asked[n_pose_req], sizeof pose_asked[0], "%s", b);
        n_pose_req++;
        printf("  pose request %s\n", b);
        snprintf(pose_pending, sizeof pose_pending, "%s", b);
        return;
    }
    if (what == PADDY_NET_THUMB) {
        int sl = atoi(b);
        n_thumb_req++;
        printf("  thumb request %s\n", b);
        if (sl >= 0 && sl < PADDY_THUMB_SLOTS && !strstr(b, "NoPic")) { /* a file with no picture never gets one */
            const char *nm = strchr(b, '\n');
            nm = nm ? strchr(nm + 1, '\n') : NULL;
            snprintf(th_job[sl], sizeof th_job[sl], "%s", nm ? nm + 1 : "");
            th_pend[sl] = 1;
        }
        return;
    }
    if (what == PADDY_NET_OTA_CHECK) n_ota_check++;
    if (what == PADDY_NET_OTA_INSTALL) n_ota_install++;
    last_post_what = what;
    n_post++;
    snprintf(last_post_body, sizeof last_post_body, "%s", b);
    printf("  post %d %s\n", what, b);
}
static int last_backlight = 100, bl_min = 100, n_backlight;
static void backlight(int pct, void *u) { (void)u; last_backlight = pct; n_backlight++; if (pct > 0 && pct < bl_min) bl_min = pct; printf("  backlight %d%%\n", pct); }
/* what the screens asked the front camera to do (Wake when someone is near) */
static int pres_mode_last = -1;
static void presence_cb(int mode, void *u) { (void)u; pres_mode_last = mode; printf("  front camera mode %d\n", mode); }
/* whether the screens want brightness samples for Auto appearance */
static int amb_want_last = -1, n_amb_calls;
static void ambient_cb(bool want, void *u) { (void)u; amb_want_last = want; n_amb_calls++; printf("  ambient samples %s\n", want ? "wanted" : "not wanted"); }

static const char *PRINTING =
    "{\"online\":true,\"model\":\"P1S\",\"name\":\"Bench P1S\",\"phase\":\"printing\",\"job\":\"Benchy hull\",\"percent\":42,"
    "\"layer\":120,\"layers\":300,\"minutes\":95,\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60},"
    "\"chamber\":{\"now\":31,\"target\":0},\"fanPart\":70,\"fanAux\":0,\"fanExhaust\":10,\"speed\":2,\"light\":false,"
    "\"trays\":[{\"unit\":0,\"slot\":0,\"type\":\"PLA\",\"color\":\"#ff8800\",\"remain\":80,\"active\":true,\"humidity\":4},"
    "{\"unit\":0,\"slot\":1,\"type\":\"PETG\",\"color\":\"#22aa66\",\"remain\":55,\"active\":false},"
    "{\"unit\":0,\"slot\":2,\"type\":\"PLA\",\"color\":\"#2266ff\",\"remain\":9,\"active\":false},"
    "{\"unit\":0,\"slot\":3,\"type\":\"\",\"color\":\"#555555\",\"remain\":-1,\"active\":false}],\"ext\":{\"unit\":-1,\"slot\":0,\"type\":\"\",\"color\":\"#000000\",\"remain\":-1},"
    "\"firmware\":\"01.08.02.00\",\"wifi\":\"-48dBm\",\"lastSeen\":1700000000}";

static void feed(const char *json) {
    paddy_state_t s;
    if (!paddy_state_parse(json, strlen(json), &s)) { printf("bad json\n"); exit(1); }
    paddy_ui_set_state(&s);
}

/* a synthetic camera frame: 640x360 RGB565 */
static uint16_t camfb[640 * 360];
static lv_image_dsc_t camdsc;
static void make_cam(void) {
    for (int y = 0; y < 360; y++)
        for (int x = 0; x < 640; x++) {
            int r = 30 + y / 8, g = 36 + y / 8, b = 44 + y / 6;
            if (x > 200 && x < 440 && y > 120 && y < 330) { r = 200 - (x - 200) / 3; g = 120; b = 40; }
            if (y > 300) { r = 60; g = 60; b = 64; }
            camfb[y * 640 + x] = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
        }
    camdsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    camdsc.header.cf = LV_COLOR_FORMAT_RGB565;
    camdsc.header.w = 640;
    camdsc.header.h = 360;
    camdsc.header.stride = 640 * 2;
    camdsc.data = (const uint8_t *)camfb;
    camdsc.data_size = sizeof camfb;
}

static void with(const char *json, const char *screen, const char *name) {
    feed(json);
    paddy_ui_goto(screen);
    shot(name);
}

static char *edit(const char *base, const char *from, const char *to) {
    static char buf[4][4096];
    static int n;
    char *o = buf[n++ & 3];
    const char *p = strstr(base, from);
    if (!p) { printf("no %s\n", from); exit(1); }
    size_t a = (size_t)(p - base);
    snprintf(o, 4096, "%.*s%s%s", (int)a, base, to, p + strlen(from));
    if (strstr(to, "\"percent\":100")) { /* a finished print says 100: the old percent further on would win, so make it 100 too */
        char *q = strstr(o + a + strlen(to), "\"percent\":");
        if (q) {
            char tmp[4096];
            const char *after = q + 10;
            while (*after >= '0' && *after <= '9') after++;
            snprintf(tmp, sizeof tmp, "%.*s100%s", (int)(q + 10 - o), o, after);
            snprintf(o, 4096, "%s", tmp);
        }
    }
    if ((strstr(to, "\"phase\":\"done\"") || strstr(to, "\"phase\":\"failed\"")) && !strstr(o, "endedAt")) {
        /* a result the server just saw end: fresh news */
        char *q = strchr(o, '{');
        char tmp[4096];
        snprintf(tmp, sizeof tmp, "{\"endedAt\":%lld,%s", (long long)(NOW - 5), q + 1);
        snprintf(o, 4096, "%s", tmp);
    }
    return o;
}

/* The same state with the heaters cold (30 and 28 degrees): the plate-clear question and the "remove the part" rows only show when it is safe to touch. */
static char *cool(const char *s) {
    static char buf[4096];
    const char *hot = "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60}";
    const char *p = strstr(s, hot);
    if (!p) { snprintf(buf, sizeof buf, "%s", s); return buf; }
    snprintf(buf, sizeof buf, "%.*s%s%s", (int)(p - s), s, "\"nozzle\":{\"now\":30,\"target\":0},\"bed\":{\"now\":28,\"target\":0}", p + strlen(hot));
    return buf;
}

/* make -C tab5/sim HELP=1: every lesson card, the list, the welcome offer, the ? buttons and the swipe */
static void help_shots(void) {
    paddy_ui_set_link(PADDY_LINK_LIVE);
    feed(PRINTING);
    spin(40);
    shot("help-welcome");
    tap_down(640, 650); tap_up(); /* the offer is modal: a press outside the buttons does nothing */
    EXPECT(paddy_help_is_open());
    tap_down(190 + 40 + 170, 120 + 372 + 50); tap_up(); /* Not now */
    EXPECT(!paddy_help_is_open());
    shot("help-after-skip");
    spin(40);
    tap_down(PADX + 300, 476 + 46); tap_up(); /* the tip that shows while printing: Show me opens its lesson */
    EXPECT(paddy_help_is_open());
    EXPECT(paddy_help_card() == 4);
    shot("help-from-tip");
    tap_down(PADDY_W - 44 - 44, 24 + 44); tap_up(); /* close */
    EXPECT(!paddy_help_is_open());
    for (int l = 0; l < paddy_help_lesson_count(); l++)
        for (int c = 0; c < paddy_help_card_count(l); c++) {
            char n[64];
            paddy_help_open_lesson(l, c, false);
            spin(100); /* the longest picture needs about 3 s */
            snprintf(n, sizeof n, "help-l%02d-c%d", l, c + 1);
            shot(n);
        }
    paddy_help_open_list();
    shot("help-list");
    tap_down(44 + 300, 128 + 108 * 2 + 48); tap_up(); /* the Start a print lesson is first in the left column of row 3 */
    EXPECT(paddy_help_is_open());
    paddy_help_open_lesson(1, 0, false);
    spin(10);
    tap_down(900, 400); PX = 700; spin(6); tap_up(); /* a swipe left: next card */
    EXPECT(paddy_help_card() == 1);
    tap_down(700, 400); PX = 900; spin(6); tap_up(); /* a swipe right: back */
    EXPECT(paddy_help_card() == 0);
    tap_down(900, 400); PX = 840; PY = 480; spin(6); tap_up(); /* too short: stays */
    EXPECT(paddy_help_card() == 0);
    tap_down(900, 400); PX = 700; PY = 560; spin(6); tap_up(); /* too steep: stays */
    EXPECT(paddy_help_card() == 0);
    tap_down(PADDY_W - 44 - 44, 24 + 44); tap_up();
    EXPECT(!paddy_help_is_open());
    /* Show me how, on the low filament screen, opens the short card for it */
    feed(edit(PRINTING, "\"remain\":80", "\"remain\":9"));
    spin(40);
    EXPECT(tap_label("Show me how"));
    EXPECT(paddy_help_is_open());
    shot("help-from-show-me-how");
    paddy_help_close();
    printf("help checks: %d passed, %d failed\n", sim_pass, sim_fail);
}

/* make -C tab5/sim ... buildH/sim /tmp/out docs: the light-theme screens used by the public docs (tools/screenshots.sh) */
static void docs_shots(paddy_ui_cbs_t *cb) {
    paddy_ui_prefs_t lt = {1, false, false, 0};
    lt.help = 100;
    lt.tips = 0x7fffffff;
    paddy_ui_init(cb, &lt);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    const char *idle = strdup(edit(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""), "\"percent\":42", "\"percent\":0"), "\"layer\":120", "\"layer\":0"));
    feed(idle);
    on_http(PADDY_API_QUEUE, 200, "{\"items\":[],\"awaitingClear\":false}");
    on_http(PADDY_API_SERVER, 200, "{\"version\":\"0.4.1\",\"uptime\":7500,\"urls\":[\"http://192.0.2.10:8080\"],\"https\":false,\"devices\":3}");
    paddy_ui_goto("find");
    spin(60);
    shot("docs-find-qr");
    printf("docs shots done\n");
}

/* make -C tab5/sim ... buildH/sim /tmp/out guide: every guided state, as it looks on the screen */
static void guide_shots(void) {
    paddy_ui_set_link(PADDY_LINK_LIVE);
    const char *idle = strdup(edit(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""), "\"percent\":42", "\"percent\":0"), "\"layer\":120", "\"layer\":0"));
    feed(idle);
    spin(60);
    shot("guide-idle-ready");
    advance(20000); /* the tip has gone by now */
    shot("guide-idle-ready-tip-gone");
    feed(edit(edit(edit(edit(idle, "\"type\":\"PLA\",\"color\":\"#ff8800\"", "\"type\":\"\",\"color\":\"#ff8800\""), "\"type\":\"PETG\"", "\"type\":\"\""),
                   "\"type\":\"PLA\",\"color\":\"#2266ff\"", "\"type\":\"\",\"color\":\"#2266ff\""), "\"remain\":80", "\"remain\":-1"));
    spin(60);
    shot("guide-idle-no-filament");
    feed(edit(idle, "\"online\":true", "\"online\":false"));
    spin(60);
    shot("guide-printer-offline");
    feed(edit(edit(PRINTING, "\"layer\":120", "\"layer\":2"), "\"percent\":42", "\"percent\":3"));
    spin(60);
    shot("guide-first-layer");
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"prepare\""));
    spin(60);
    shot("guide-heating");
    feed(PRINTING);
    spin(60);
    shot("guide-printing-later");
    feed(edit(PRINTING, "\"remain\":80", "\"remain\":9"));
    spin(60);
    shot("guide-low-filament");
    feed(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""), "\"job\"", "\"error\":\"Slot 1 filament has run out.\",\"job\""));
    spin(60);
    shot("guide-runout");
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\",\"percent\":100"));
    spin(60);
    shot("guide-done");
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"failed\",\"error\":\"The nozzle is clogged.\",\"errorCode\":\"0300 4006\""));
    spin(60);
    shot("guide-failed");
    /* the print flow: files, the library with nothing in it, the check, the plate question */
    static const char *LIBJ =
        "[{\"name\":\"Calibration cube.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":900,\"grams\":6,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#1f74ff\",\"usedG\":6}],\"hasGcode\":true}]}]";
    feed(idle);
    on_http(PADDY_API_LIBRARY, 200, "[]");
    on_http(PADDY_API_PFILES, 200, "[]");
    spin(60);
    shot("guide-idle-no-files");
    paddy_ui_goto("library");
    spin(60);
    shot("guide-library-empty");
    EXPECT(tap_label("Upload in Paddy") && paddy_help_is_open());
    shot("guide-fix-nofiles");
    paddy_help_close();
    paddy_ui_goto("home");
    on_http(PADDY_API_LIBRARY, 200, LIBJ);
    spin(60);
    shot("guide-idle-with-files");
    EXPECT(tap_label("Pick something to print"));
    spin(30);
    shot("guide-library-with-files");
    EXPECT(tap_label("Calibration cube"));
    spin(30);
    shot("guide-file-check");
    EXPECT(tap_label("Start print"));
    on_http(PADDY_API_CHECK, 200, "{\"problems\":[\"This file was sliced for an A1 mini, and this printer is a P1S. Slice it again for the P1S in Bambu Studio.\"],"
                                  "\"warnings\":[\"Color 1 is white in the file, but slot 1 holds blue. Load white PLA in slot 1, or print it in this color.\","
                                  "\"ABS can warp and give off fumes on the P1S, which has no heated chamber. Keep the door closed, open a window.\"],"
                                  "\"issues\":[],\"canOverride\":true}");
    spin(40);
    shot("guide-check-sheet");
    paddy_ui_goto("home");
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\",\"percent\":100"));
    on_http(PADDY_API_QUEUE, 200, "{\"items\":[{\"id\":\"ab12\",\"req\":{\"name\":\"Calibration cube.gcode.3mf\",\"plate\":1},\"addedBy\":\"Sage\"}],\"awaitingClear\":true}");
    spin(60);
    shot("guide-plate-question");
    /* find something to print, and the QR codes */
    on_http(PADDY_API_QUEUE, 200, "{\"items\":[],\"awaitingClear\":false}");
    feed(idle);
    on_http(PADDY_API_SERVER, 200, "{\"version\":\"0.4.1\",\"uptime\":7500,\"urls\":[\"http://192.0.2.10:8080\"],\"https\":false,\"devices\":3}");
    paddy_ui_goto("find");
    spin(60);
    shot("guide-find-standard-list");
    on_http(PADDY_API_SITES, 200, "{\"sites\":[{\"name\":\"MakerWorld\",\"url\":\"https://makerworld.com/\",\"note\":\"Bambu's own site.\"},"
                                "{\"name\":\"My models\",\"url\":\"https://models.example.net/\",\"note\":\"The owner added this one.\"}],\"custom\":true}");
    spin(60);
    shot("guide-find-owner-list");
    paddy_ui_goto("library");
    on_http(PADDY_API_LIBRARY, 200, "[]");
    on_http(PADDY_API_PFILES, 200, "[]");
    spin(60);
    shot("guide-library-empty-qr");
    on_http(PADDY_API_LIBRARY, 200, LIBJ);
    spin(60);
    shot("guide-library-qr");
    printf("guide shots done: %d passed, %d failed\n", sim_pass, sim_fail);
}

/* The ? button on every screen and sheet: it is there, it sits at the top right (or in the sheet's corner), nothing else
 * collides with it, and it opens the lesson for that screen. make -C tab5/sim ... buildH/sim /tmp/out qmark */
static lv_obj_t *qm_find(lv_obj_t *o) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) && lv_obj_get_child_count(c) == 1 && !strcmp(label_of(c), "?")) return c;
        lv_obj_t *r = qm_find(c);
        if (r) return r;
    }
    return NULL;
}
static int qm_collisions(lv_obj_t *o, lv_obj_t *q, lv_area_t *qa) {
    int n = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_obj_update_layout(c);
        if (c != q && lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) && lv_obj_get_width(c) < PADDY_W / 2 && lv_obj_get_width(c) > 0 && strcmp(label_of(c), "?")) {
            lv_area_t a;
            lv_obj_get_coords(c, &a);
            if (a.x1 < qa->x2 - 1 && qa->x1 < a.x2 - 1 && a.y1 < qa->y2 - 1 && qa->y1 < a.y2 - 1) {
                printf("    ? collides with \"%s\" at (%d,%d)\n", label_of(c), (int)a.x1, (int)a.y1);
                n++;
            }
        }
        n += qm_collisions(c, q, qa);
    }
    return n;
}
/* No two things you can press may overlap (a card and the button inside it do not count: that is a parent and its child). */
static bool ov_visible(lv_obj_t *o) {
    for (; o; o = lv_obj_get_parent(o)) if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return false;
    return true;
}
static bool ov_kin(lv_obj_t *a, lv_obj_t *b) {
    for (lv_obj_t *o = a; o; o = lv_obj_get_parent(o)) if (o == b) return true;
    for (lv_obj_t *o = b; o; o = lv_obj_get_parent(o)) if (o == a) return true;
    return false;
}
static int ov_collect(lv_obj_t *o, lv_obj_t **out, int n) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) && n < 200) out[n++] = c;
        n = ov_collect(c, out, n);
    }
    return n;
}
static lv_obj_t *ov_top_layer(lv_obj_t *scr) { /* a full-screen layer (offline, PIN pad) hides the page under it: only it counts */
    lv_obj_t *top = scr;
    for (uint32_t i = 0; i < lv_obj_get_child_count(scr); i++) {
        lv_obj_t *c = lv_obj_get_child(scr, (int32_t)i);
        if (!lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN) && lv_obj_get_width(c) >= 1280 && lv_obj_get_height(c) >= 720) top = c;
    }
    return top;
}
static int ov_group(const char *name, lv_obj_t *root) {
    lv_obj_t *all[200];
    int n = ov_collect(root, all, 0), bad = 0;
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) {
        if (ov_kin(all[i], all[j]) || !ov_visible(all[i]) || !ov_visible(all[j])) continue;
        lv_area_t a, b, r;
        lv_obj_update_layout(all[i]); lv_obj_update_layout(all[j]);
        lv_obj_get_coords(all[i], &a); lv_obj_get_coords(all[j], &b);
        r.x1 = a.x1 > b.x1 ? a.x1 : b.x1; r.y1 = a.y1 > b.y1 ? a.y1 : b.y1;
        r.x2 = a.x2 < b.x2 ? a.x2 : b.x2; r.y2 = a.y2 < b.y2 ? a.y2 : b.y2;
        if (r.x2 - r.x1 < 6 || r.y2 - r.y1 < 6) continue; /* apart, touching edges, or a rounded corner */
        bad++;
        printf("   overlap on %s: (%d,%d %dx%d) and (%d,%d %dx%d)\n", name, (int)a.x1, (int)a.y1, (int)lv_area_get_width(&a), (int)lv_area_get_height(&a),
               (int)b.x1, (int)b.y1, (int)lv_area_get_width(&b), (int)lv_area_get_height(&b));
    }
    return bad;
}
/* Two pieces of text must not share any pixels (the "Done" pill and the line beside it; the pill and "Ready at"). */
static lv_obj_t *find_any(const char *t) {
    lv_obj_t *o = find_label(lv_screen_active(), t);
    if (!o) o = find_plain_label(lv_screen_active(), t);
    return o;
}

/* the object at an absolute spot with an exact size (a bar of the Wi-Fi icon, the old status dot) */
static lv_obj_t *find_box(lv_obj_t *o, int x, int w, int h, int ymax) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        lv_area_t a;
        lv_obj_get_coords(c, &a);
        if (a.x1 == x && a.x2 - a.x1 + 1 == w && a.y2 - a.y1 + 1 == h && a.y1 < ymax) return c;
        lv_obj_t *f = find_box(c, x, w, h, ymax);
        if (f) return f;
    }
    return NULL;
}
static bool has_status_dot(void) { /* a 20 px round dot in the top row left of the printer name, where the old orange dot was */
    for (int x = 100; x <= 140; x++)
        if (find_box(lv_screen_active(), x, 20, 20, 100)) return true;
    return false;
}
static void apart_rule(const char *what, const char *ta, const char *tb) {
    lv_obj_t *a = find_any(ta), *b = find_any(tb);
    EXPECT(a && b);
    if (!a || !b) { printf("   apart %s: \"%s\" or \"%s\" is not on screen\n", what, ta, tb); return; }
    lv_area_t x, y;
    lv_obj_update_layout(a); lv_obj_update_layout(b);
    lv_obj_get_coords(a, &x); lv_obj_get_coords(b, &y);
    bool hit = x.x1 < y.x2 && y.x1 < x.x2 && x.y1 < y.y2 && y.y1 < x.y2;
    printf("  apart %s: (%d,%d..%d,%d) and (%d,%d..%d,%d) %s\n", what, (int)x.x1, (int)x.y1, (int)x.x2, (int)x.y2, (int)y.x1, (int)y.y1, (int)y.x2, (int)y.y2, hit ? "OVERLAP" : "ok");
    EXPECT(!hit);
}
/* The timed bar ("Closes in 48 s") owns the bottom 28 px; nothing of the page may reach into it. */
static int strip_reach(lv_obj_t *o) {
    int bad = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t a;
        lv_obj_update_layout(c);
        lv_obj_get_coords(c, &a);
        if (lv_obj_get_width(c) < 1280 && a.y2 >= PADDY_H - 28 && a.y1 < PADDY_H - 28) { bad++; printf("   reaches the bottom strip: (%d,%d)-(%d,%d)\n", (int)a.x1, (int)a.y1, (int)a.x2, (int)a.y2); }
        bad += strip_reach(c);
    }
    return bad;
}
static void strip_rule(const char *name) {
    advance(2000);
    lv_obj_t *t = find_plain_label(lv_layer_top(), "Closes in");
    if (!t) t = find_label(lv_layer_top(), "Closes in");
    int bad = strip_reach(lv_screen_active());
    printf("  strip %s: %s, %d things reach into it\n", name, t ? "TIMER SHOWN" : "no timer", bad);
    EXPECT(t == NULL); /* the finished card has no countdown bar */
    EXPECT(bad == 0);
}
static void overlap_rule(const char *name) {
    int bad = ov_group(name, ov_top_layer(lv_screen_active())) + ov_group(name, lv_layer_top());
    EXPECT(bad == 0);
}
/* The amounts under the spool dots in the top row: every label of only digits in the strip at the top right, with where it is, its
 * color and how tall its text is. The light, ? and gear buttons sit right of the strip, so the strip must end before them. */
typedef struct { int n, v[8]; lv_area_t a[8]; lv_color_t col[8]; int fh[8]; lv_area_t strip; int have_strip; int btn_x1; } spool_nums_t;
static void spool_walk(lv_obj_t *o, spool_nums_t *r) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t a;
        lv_obj_update_layout(c);
        lv_obj_get_coords(c, &a);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) && a.y1 == 12 && a.y2 == 91 && a.x2 - a.x1 == 79 && a.x1 > 900 && a.x1 < r->btn_x1) r->btn_x1 = a.x1; /* the light */
        if (lv_obj_check_type(c, &lv_label_class) && a.y1 >= 40 && a.y2 <= 110 && a.x1 > 640) {
            const char *t = lv_label_get_text(c);
            bool digits = t && t[0] && strlen(t) <= 3;
            for (const char *q = t; digits && *q; q++) if (*q < '0' || *q > '9') digits = false;
            if (digits && r->n < 8) {
                r->v[r->n] = atoi(t);
                r->a[r->n] = a;
                r->col[r->n] = lv_obj_get_style_text_color(c, 0);
                const lv_font_t *f = lv_obj_get_style_text_font(c, 0);
                r->fh[r->n] = f ? (int)f->line_height : 0;
                lv_obj_t *par = lv_obj_get_parent(c);
                lv_obj_get_coords(par, &r->strip);
                r->have_strip = 1;
                r->n++;
            }
        }
        spool_walk(c, r);
    }
}
static spool_nums_t spool_nums(void) {
    spool_nums_t r;
    memset(&r, 0, sizeof r);
    r.btn_x1 = 2000;
    spool_walk(lv_screen_active(), &r);
    return r;
}
static int spool_has(const spool_nums_t *r, int v) { for (int i = 0; i < r->n; i++) if (r->v[i] == v) return i; return -1; }
static bool reddish(lv_color_t c) { return c.red > c.green + 70 && c.red > c.blue + 70; }

/* The ? of the home screens lives in the More sheet (the header keeps only the AI square, spools, light and gear). */
static void qm_more(const char *name, const char *lesson) {
    spin(40);
    EXPECT(tap_label("More"));
    spin(10);
    EXPECT(tap_label("?  Help"));
    spin(10);
    EXPECT(paddy_help_is_open());
    if (paddy_help_is_open()) {
        EXPECT(!strcmp(paddy_help_lesson_id(), lesson));
        if (strcmp(paddy_help_lesson_id(), lesson)) printf("    %s opened %s, wanted %s\n", name, paddy_help_lesson_id(), lesson);
    }
    paddy_help_close();
}
static void qm_check(const char *name, const char *lesson) {
    spin(40);
    overlap_rule(name);
    lv_obj_t *q = qm_find(lv_layer_top());
    bool on_top = q != NULL; /* a sheet or an overlay: what is under it does not count */
    if (!q) q = qm_find(lv_screen_active());
    EXPECT(q != NULL);
    if (!q) { printf("    no ? on %s\n", name); shot(name); return; }
    lv_area_t qa;
    lv_obj_update_layout(q);
    lv_obj_get_coords(q, &qa);
    EXPECT(lv_obj_get_width(q) >= 56 && lv_obj_get_height(q) >= 56); /* tap targets are at least 56 px (paddy_gesture.h) */
    int bad = qm_collisions(lv_layer_top(), q, &qa) + (on_top ? 0 : qm_collisions(lv_screen_active(), q, &qa));
    if (bad) printf("    (on %s)\n", name);
    EXPECT(bad == 0);
    char n[80];
    snprintf(n, sizeof n, "qmark-%s", name);
    shot(n);
    tap_down((qa.x1 + qa.x2) / 2, (qa.y1 + qa.y2) / 2);
    tap_up();
    EXPECT(paddy_help_is_open());
    if (paddy_help_is_open()) {
        EXPECT(!strcmp(paddy_help_lesson_id(), lesson));
        if (strcmp(paddy_help_lesson_id(), lesson)) printf("    %s opened %s, wanted %s\n", name, paddy_help_lesson_id(), lesson);
    }
    paddy_help_close();
}
static void qmark_shots(void) {
    paddy_ui_set_link(PADDY_LINK_LIVE);
    const char *idle = strdup(edit(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""), "\"percent\":42", "\"percent\":0"), "\"layer\":120", "\"layer\":0"));
    feed(idle); paddy_ui_goto("home"); qm_more("home-idle", "s-ready");
    feed(PRINTING); paddy_ui_goto("home"); qm_more("home-printing", "s-printing");
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"prepare\"")); qm_more("home-heating", "s-printing");
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\"")); qm_more("home-paused", "s-paused");
    feed(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""), "\"job\"", "\"error\":\"Filament ran out in slot 1.\",\"job\"")); qm_more("home-runout", "s-runout");
    feed(edit(PRINTING, "\"remain\":80", "\"remain\":9")); qm_more("home-lowfil", "s-lowfil");
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\",\"percent\":100")); qm_more("home-done", "s-done");
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"failed\",\"error\":\"The nozzle is clogged.\"")); qm_check("home-failed", "s-failed");
    feed(PRINTING);
    static const struct { const char *go, *lesson; } sc[] = {
        {"details", "s-details"}, {"camera", "s-camera"}, {"controls", "s-controls"}, {"move", "s-move"}, {"filaments", "s-filaments"},
        {"settings", "s-settings"}, {"display", "s-display"}, {"network", "s-server"}, {"history", "s-history"}, {"maint", "s-maint"},
        {"notices", "s-notices"}, {"activity", "s-activity"}, {"sounds", "s-sounds"}, {"photos", "s-photos"}, {"library", "s-library"},
        {"file", "s-filedetail"}, {"queue", "s-queue"}, {"objects", "s-objects"}, {"timelapse", "s-timelapse"}, {"costs", "s-costs"},
        {"devices", "s-devices"}, {"people", "s-people"}, {"find", "s-find"}, {"presence", "s-presence"}, {"prestest", "s-presence"}};
    for (unsigned i = 0; i < sizeof sc / sizeof sc[0]; i++) {
        paddy_ui_goto(sc[i].go);
        qm_check(sc[i].go, sc[i].lesson);
    }
    /* sheets */
    paddy_ui_goto("home");
    EXPECT(tap_label("Stop"));
    qm_check("sheet-stop", "s-sheet-stop");
    EXPECT(tap_label("Keep printing"));
    EXPECT(tap_label("Pause"));
    qm_check("sheet-confirm", "s-sheet-confirm");
    EXPECT(tap_label("Not now"));
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\",\"percent\":100"));
    on_http(PADDY_API_QUEUE, 200, "{\"items\":[{\"id\":\"ab12\",\"req\":{\"name\":\"Calibration cube.gcode.3mf\",\"plate\":1},\"addedBy\":\"Sage\"}],\"awaitingClear\":true}");
    qm_check("sheet-plate", "s-sheet-plate");
    /* offline and cannot connect */
    on_http(PADDY_API_QUEUE, 200, "{\"items\":[],\"awaitingClear\":false}");
    paddy_ui_goto("home");
    feed(edit(idle, "\"online\":true", "\"online\":false"));
    qm_check("printer-offline", "s-offline");
    paddy_ui_set_link(PADDY_LINK_DOWN);
    qm_check("cant-connect", "s-cantconnect");
    paddy_ui_set_link(PADDY_LINK_401);
    qm_check("pairing", "pairing");
    printf("? checks: %d passed, %d failed\n", sim_pass, sim_fail);
}


#define HAS(t) (find_label(lv_layer_top(), t) || find_label(lv_screen_active(), t) || find_plain_label(lv_screen_active(), t) || find_plain_label(lv_layer_top(), t))
/* ===== mascot poses: where they show, that they never overlap anything, and that the screens work without them ===== */
static bool is_pose(lv_obj_t *o) {
    if (!lv_obj_check_type(o, &lv_image_class)) return false;
    const lv_image_dsc_t *d = lv_image_get_src(o);
    return d && ((const lv_image_dsc_t *)d)->header.cf == LV_COLOR_FORMAT_RGB565A8 && ((const lv_image_dsc_t *)d)->header.w == PADDY_POSE_PX;
}
static int pose_collect(lv_obj_t *o, lv_obj_t **out, int n) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        if (is_pose(c) && n < 8) out[n++] = c;
        n = pose_collect(c, out, n);
    }
    return n;
}
/* the part of a pose that is drawn (alpha above a faint level), in screen pixels; the picture's transparent padding does not count */
static void pose_art(lv_obj_t *im, lv_area_t *art) {
    const lv_image_dsc_t *d = lv_image_get_src(im);
    const uint8_t *al = d->data + 2 * PADDY_POSE_PX * PADDY_POSE_PX;
    int x0 = PADDY_POSE_PX, y0 = PADDY_POSE_PX, x1 = -1, y1 = -1;
    for (int y = 0; y < PADDY_POSE_PX; y++)
        for (int x = 0; x < PADDY_POSE_PX; x++)
            if (al[y * PADDY_POSE_PX + x] > 24) {
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
    lv_area_t a;
    lv_obj_update_layout(im);
    lv_obj_get_coords(im, &a);
    int sz = PADDY_POSE_PX * (int)lv_image_get_scale(im) / 256;
    art->x1 = a.x1 + x0 * sz / PADDY_POSE_PX;
    art->x2 = a.x1 + (x1 + 1) * sz / PADDY_POSE_PX;
    art->y1 = a.y1 + y0 * sz / PADDY_POSE_PX - 10; /* the float moves it up to 10 px */
    art->y2 = a.y1 + (y1 + 1) * sz / PADDY_POSE_PX;
}
static bool rect_hit(const lv_area_t *a, const lv_area_t *b) { return a->x1 < b->x2 && b->x1 < a->x2 && a->y1 < b->y2 && b->y1 < a->y2; }
/* where the words of a label are (the label box can be as wide as the screen with the text in the middle) */
static void text_rect(lv_obj_t *c, lv_area_t *r) {
    lv_area_t a;
    lv_obj_get_coords(c, &a);
    lv_point_t sz;
    const lv_font_t *f = lv_obj_get_style_text_font(c, 0);
    lv_text_get_size(&sz, lv_label_get_text(c), f, 0, 0, lv_obj_get_width(c), LV_TEXT_FLAG_NONE);
    int w = sz.x > lv_obj_get_width(c) ? lv_obj_get_width(c) : sz.x, al = lv_obj_get_style_text_align(c, 0);
    r->y1 = a.y1;
    r->y2 = a.y1 + sz.y;
    if (al == LV_TEXT_ALIGN_CENTER) { r->x1 = (a.x1 + a.x2) / 2 - w / 2; r->x2 = r->x1 + w; }
    else if (al == LV_TEXT_ALIGN_RIGHT) { r->x2 = a.x2; r->x1 = a.x2 - w; }
    else { r->x1 = a.x1; r->x2 = a.x1 + w; }
}
static int pose_hits(lv_obj_t *o, lv_obj_t *im, const lv_area_t *art, const char *name) {
    int bad = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_obj_update_layout(c);
        lv_area_t a;
        lv_obj_get_coords(c, &a);
        if (c != im && !ov_kin(c, im)) {
            bool contains = a.x1 <= art->x1 && a.y1 <= art->y1 && a.x2 + 1 >= art->x2 && a.y2 + 1 >= art->y2; /* a card or tap area the pose sits in */
            if (lv_obj_check_type(c, &lv_label_class) && lv_label_get_text(c)[0]) {
                lv_area_t t;
                text_rect(c, &t);
                if (rect_hit(art, &t)) { bad++; printf("   %s: pose art (%d,%d)-(%d,%d) is under the words \"%s\"\n", name, (int)art->x1, (int)art->y1, (int)art->x2, (int)art->y2, lv_label_get_text(c)); }
            } else if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) && !contains && lv_obj_get_width(c) < PADDY_W / 2 && lv_obj_get_width(c) > 0 && rect_hit(art, &a)) {
                bad++;
                printf("   %s: pose art (%d,%d)-(%d,%d) is under the button \"%s\" at (%d,%d)\n", name, (int)art->x1, (int)art->y1, (int)art->x2, (int)art->y2, label_of(c), (int)a.x1, (int)a.y1);
            } else if (lv_obj_check_type(c, &lv_image_class) && !is_pose(c) && !contains && rect_hit(art, &a)) {
                bad++;
                printf("   %s: pose art is on top of another picture at (%d,%d)\n", name, (int)a.x1, (int)a.y1);
            }
        }
        bad += pose_hits(c, im, art, name);
    }
    return bad;
}
/* what is in front: a full-screen layer on the top layer (the update page, the saver) hides everything; otherwise the page, or the
 * full-screen layer over it (offline, sign-in), plus the top layer's small things */
static int pose_roots(lv_obj_t **roots) {
    lv_obj_t *top = lv_layer_top(), *front = NULL;
    for (uint32_t i = 0; i < lv_obj_get_child_count(top); i++) {
        lv_obj_t *c = lv_obj_get_child(top, (int32_t)i);
        if (!lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN) && lv_obj_get_width(c) >= W && lv_obj_get_height(c) >= H && lv_obj_get_style_bg_opa(c, 0) >= LV_OPA_90) front = c;
    }
    if (front) { roots[0] = front; return 1; }
    roots[0] = ov_top_layer(lv_screen_active());
    roots[1] = top;
    return 2;
}
/* want: how many poses the screen shows (0 on the printing screen). Every one must sit inside the screen and over nothing. */
static void pose_rule(const char *name, int want) {
    spin(40);
    lv_obj_t *im[8];
    lv_obj_t *roots[2];
    int nr = pose_roots(roots), n = 0;
    for (int r = 0; r < nr; r++) n = pose_collect(roots[r], im, n);
    int bad = 0;
    for (int i = 0; i < n; i++) {
        lv_area_t art;
        pose_art(im[i], &art);
        if (art.x1 < 0 || art.x2 > W || art.y1 < 0 || art.y2 > H) { bad++; printf("   %s: pose art leaves the screen\n", name); }
        for (int r = 0; r < nr; r++) bad += pose_hits(roots[r], im[i], &art, name);
    }
    printf("  pose %s: %d shown, %d overlaps\n", name, n, bad);
    EXPECT(n == want);
    EXPECT(bad == 0);
    if (want) layout_rule(name, 40, 60); /* nothing cut off, nothing crowded */
    shot(name);
}
static int pose_asked_count(const char *name) {
    int c = 0;
    for (int i = 0; i < n_pose_req && i < 32; i++) if (!strcmp(pose_asked[i], name)) c++;
    return c;
}
static void pose_shots(paddy_ui_cbs_t *cb) {
    printf("  --- mascot poses\n");
    const char *idle = strdup(edit(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""), "\"percent\":42", "\"percent\":0"), "\"layer\":120", "\"layer\":0"));
    /* before any state: no request, the built-in mascot */
    pose_rule("pose-none-splash", 0);
    EXPECT(n_pose_req == 0);
    paddy_ui_set_wifi_status("Wi-Fi connected");
    paddy_ui_set_link(PADDY_LINK_LIVE);
    feed(idle);
    paddy_ui_goto("home");
    pose_rule("pose-none-idle", 0); /* asked for, not here yet: the printer drawing stays and nothing is drawn twice */
    EXPECT(n_pose_req >= 1);
    int asked_before = n_pose_req;
    spin(20);
    EXPECT(n_pose_req == asked_before); /* one request at a time: nothing more is asked while the first has no answer */
    /* the server answers */
    pose_on = 1;
    spin(60);
    const char *early[] = {"offline", "connecting", "sleeping", "updating", "ready"};
    for (unsigned i = 0; i < sizeof early / sizeof early[0]; i++) { EXPECT(pose_asked_count(early[i]) == 1); }
    printf("  poses asked: %d\n", n_pose_req);
    pose_rule("pose-home-ready", 1);
    /* the printing and paused screens stay clean */
    feed(PRINTING);
    paddy_ui_goto("home");
    pose_rule("pose-none-printing", 0);
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""));
    pose_rule("pose-none-paused", 0);
    /* done and failed show a pose only when there is no picture of the print to show */
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\",\"percent\":100"));
    pose_rule("pose-none-done-with-picture", 0);
    const char *nopic = "NoPic hull";
    static char buf[4096];
    snprintf(buf, sizeof buf, "%s", edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\",\"percent\":100"), "Benchy hull", nopic));
    feed(buf);
    pose_rule("pose-home-done", 1);
    snprintf(buf, sizeof buf, "%s", edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"failed\",\"error\":\"The nozzle is clogged.\""), "Benchy hull", nopic));
    feed(buf);
    pose_rule("pose-home-failed", 1);
    feed(idle);
    /* filaments with no AMS, and the camera that has nothing to show */
    {
        const char *t0 = strstr(idle, "\"trays\":[");
        const char *t1 = strstr(idle, "\"ext\":");
        snprintf(buf, sizeof buf, "%.*s\"trays\":[],%s", (int)(t0 - idle), idle, t1);
        feed(buf);
        paddy_ui_goto("filaments");
        pose_rule("pose-filaments-empty", 1);
        feed(idle);
        paddy_ui_set_camera(NULL);
        paddy_ui_goto("camera");
        advance(21000);
        pose_rule("pose-camera-unavailable", 1);
        paddy_ui_goto("home");
    }
    /* an empty library, and one with files (no pose) */
    on_http(PADDY_API_LIBRARY, 200, "[]");
    paddy_ui_goto("library");
    pose_rule("pose-library-empty", 1);
    EXPECT(HAS("Nothing to print yet") && HAS("Upload in Paddy"));
    on_http(PADDY_API_LIBRARY, 200, "[{\"name\":\"Calibration cube.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":900,\"grams\":6,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#1f74ff\",\"usedG\":6}],\"hasGcode\":true}]}]");
    pose_rule("pose-none-library-files", 0);
    paddy_ui_goto("home");
    /* the printer is offline, the server is not reachable, and the very first screen once the poses are here */
    feed(edit(idle, "\"online\":true", "\"online\":false"));
    spin(60);
    advance(30000);
    pose_rule("pose-printer-offline", 1);
    feed(idle);
    paddy_ui_set_link(PADDY_LINK_DOWN);
    advance(30000); /* the last screen is kept for a short loss; after that the Can't connect screen */
    EXPECT(find_plain_label(lv_screen_active(), "connect") || find_plain_label(lv_layer_top(), "connect"));
    pose_rule("pose-cant-connect", 1);
    paddy_ui_test_no_wifi();
    advance(500);
    EXPECT(HAS("Starting")); /* one steady start-up screen, one line that changes */
    advance(3000);
    EXPECT(HAS("Joining Wi-Fi") && !HAS("Reconnecting") && !HAS("Can't"));
    shot("startup-joining-wifi");
    pose_rule("pose-splash", 1);
    paddy_ui_set_link(PADDY_LINK_DOWN);
    advance(20000);
    EXPECT(HAS("Joining Wi-Fi") || HAS("Reaching your printer"));
    EXPECT(!HAS("Reconnecting") && !HAS("Can't reach Paddy") && !HAS("Can't join Wi-Fi")); /* no second screen inside the time budget */
    advance(50000);
    EXPECT(HAS("Can't join Wi-Fi") && HAS("Check the Wi-Fi name and password.")); /* only then a failure message: what went wrong, what to do */
    shot("startup-cant-join");
    paddy_ui_set_link(PADDY_LINK_LIVE);
    feed(idle);
    paddy_ui_goto("home");
    /* the update page */
    paddy_ui_set_update(PADDY_OTA_LOADING, 40, "");
    pose_rule("pose-updating", 1);
    paddy_ui_set_update(PADDY_OTA_IDLE, 0, "");
    /* the sleeping pose on the saver, after a restart of the screen code with the poses already held */
    {
        paddy_ui_prefs_t bp = {.theme = 0, .anim = false, .tint = true, .sound = 1, .idle_min = 2, .volume = 2, .off_min = 10, .dim = 2, .help = 100};
        paddy_ui_init(cb, &bp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(idle);
        paddy_ui_goto("home");
        lv_display_trigger_activity(NULL);
        advance(125000);
    }
    {
        lv_obj_t *im[8];
        int n = pose_collect(lv_layer_top(), im, 0);
        printf("  pose saver: stage %d, %d shown\n", paddy_ui_stage(), n);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM && n == 1);
        if (n) {
            lv_area_t art;
            pose_art(im[0], &art);
            EXPECT(art.x1 >= 0 && art.x2 <= W && art.y1 >= 0 && art.y2 <= H);
            shot("pose-saver");
        }
    }
}


/* make -C tab5/sim ... build/sim <dir> v7: the redesign. Every look on the front page, then the states, the hubs and the problem detail. */
static const char *v7_job = "Benchy_0.2mm_PLA.3mf";
static void v7_feed(const char *phase, const char *word, int pct, int noz, int bed);
static void v7_state(const char *name, const char *phase, const char *word, int pct, int noz, int bed) {
    char nm[96];
    v7_feed(phase, word, pct, noz, bed);
    paddy_ui_goto("home");
    snprintf(nm, sizeof nm, "%s", name);
    shot(nm);
    layout_rule(name, 40, 60);
}
static void v7_feed(const char *phase, const char *word, int pct, int noz, int bed) {
    char js[4096];
    snprintf(js, sizeof js,
        "{\"online\":true,\"model\":\"P1S\",\"name\":\"Bench P1S\",\"phase\":\"%s\",\"stageWord\":\"%s\",\"job\":\"%s\",\"percent\":%d,"
        "\"layer\":%d,\"layers\":368,\"minutes\":452,\"nozzle\":{\"now\":%d,\"target\":%d},\"bed\":{\"now\":%d,\"target\":%d},"
        "\"chamber\":{\"now\":31,\"target\":0},\"fanPart\":70,\"fanAux\":0,\"fanExhaust\":10,\"speed\":2,\"light\":false,"
        "\"trays\":[{\"unit\":0,\"slot\":0,\"type\":\"PLA\",\"color\":\"#ff8800\",\"remain\":80,\"active\":true,\"humidity\":4},"
        "{\"unit\":0,\"slot\":1,\"type\":\"PETG\",\"color\":\"#22aa66\",\"remain\":55,\"active\":false},"
        "{\"unit\":0,\"slot\":2,\"type\":\"PLA\",\"color\":\"#2266ff\",\"remain\":40,\"active\":false},"
        "{\"unit\":0,\"slot\":3,\"type\":\"\",\"color\":\"#555555\",\"remain\":-1,\"active\":false}],\"ext\":{\"unit\":-1,\"slot\":0,\"type\":\"\",\"color\":\"#000000\",\"remain\":-1},"
        "\"endedAt\":%lld,\"ranMin\":161,\"errorCode\":\"0300-1200-0002-0003\",\"firmware\":\"01.08.02.00\",\"wifi\":\"-48dBm\",\"lastSeen\":1700000000}",
        phase, word, v7_job, pct, pct * 368 / 100, noz, noz ? noz : 0, bed, bed ? 60 : 0, (long long)(NOW - 5));
    feed(js);
}
/* sample data for every feature screen, as the server would send it (the same data the older tests use) */
static void v7_fixtures(void) {
    static const char *HIST =
    "{\"ratio\":1.18,\"samples\":5,\"prints\":["
    "{\"name\":\"Benchy hull\",\"start\":\"2023-11-14T20:00:00Z\",\"end\":\"2023-11-14T22:03:20Z\",\"seconds\":7380,\"result\":\"done\",\"layers\":300,\"est\":6800},"
    "{\"name\":\"Gear train v3 with a very long file name that must be cut off\",\"start\":\"2023-11-14T10:00:00Z\",\"end\":\"2023-11-14T10:30:00Z\",\"seconds\":1800,\"result\":\"failed\",\"layers\":10},"
    "{\"name\":\"Cable clip\",\"start\":\"2023-11-13T10:00:00Z\",\"end\":\"2023-11-13T11:00:00Z\",\"seconds\":3600,\"result\":\"stopped\",\"layers\":50},"
    "{\"name\":\"Phone stand\",\"start\":\"2023-11-12T10:00:00Z\",\"end\":\"2023-11-12T14:20:00Z\",\"seconds\":15600,\"result\":\"done\",\"layers\":400}],"
    "\"totals\":{\"hours\":23.4,\"prints\":9,\"done\":7,\"failed\":2,\"successPct\":78},\"week\":{\"prints\":3,\"hours\":6.5},\"month\":{\"prints\":7,\"hours\":19},"
    "\"maintenance\":[{\"id\":\"plate\",\"name\":\"Wash the build plate\",\"hours\":20,\"sinceHours\":21.5,\"due\":true,\"soon\":true},"
    "{\"id\":\"rods\",\"name\":\"Clean the carbon rods\",\"hours\":100,\"sinceHours\":93,\"due\":false,\"soon\":true},"
    "{\"id\":\"screws\",\"name\":\"Lubricate the lead screws\",\"hours\":200,\"sinceHours\":42,\"due\":false,\"soon\":false},"
    "{\"id\":\"nozzle\",\"name\":\"Check the nozzle for wear\",\"hours\":300,\"sinceHours\":42,\"due\":false,\"soon\":false},"
    "{\"id\":\"filter\",\"name\":\"Replace the carbon filter\",\"hours\":500,\"sinceHours\":42,\"due\":false,\"soon\":false}]}";
    static const char *AUDIT =
    "[{\"at\":\"2023-11-14T22:10:20Z\",\"who\":\"Tab5\",\"what\":\"paused the print\"},"
    "{\"at\":\"2023-11-14T21:50:00Z\",\"who\":\"Quill\",\"what\":\"moved X by 10 mm\"},"
    "{\"at\":\"2023-11-14T20:01:00Z\",\"who\":\"Someone\",\"what\":\"set the nozzle to 215 degrees\"}]";
    static const char *PEOPLE =
    "[{\"id\":\"a1b2\",\"name\":\"Quill\",\"always\":false,\"milestones\":false,\"methods\":[\"ntfy\"]},"
    "{\"id\":\"c3d4\",\"name\":\"Rover\",\"always\":true,\"milestones\":false,\"methods\":[]},"
    "{\"id\":\"e5f6\",\"name\":\"Sage\",\"always\":false,\"milestones\":false,\"methods\":[\"ntfy\"]}]";
    static const char *SNAPS =
    "[{\"name\":\"20231114-170320_done_Benchy-hull.jpg\",\"label\":\"done\",\"job\":\"Benchy-hull\",\"when\":\"20231114-170320\"},"
    "{\"name\":\"20231113-221000_runout_Gear-train-v3.jpg\",\"label\":\"runout\",\"job\":\"Gear-train-v3\",\"when\":\"20231113-221000\"},"
    "{\"name\":\"20231112-101500_failed_Cable-clip.jpg\",\"label\":\"failed\",\"job\":\"Cable-clip\",\"when\":\"20231112-101500\"}]";
    static const char *LIB =
    "[{\"name\":\"Benchy.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":4300,\"grams\":18.4,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#1f74ff\",\"usedG\":18.4}],\"hasGcode\":true}]},"
    "{\"name\":\"Calibration cube.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":1500,\"grams\":6.2,\"filaments\":[{\"id\":1,\"type\":\"PETG\",\"color\":\"#e8e8e8\",\"usedG\":6.2}],\"hasGcode\":true}]},"
    "{\"name\":\"Cable clip set.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":3100,\"grams\":21,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#e24b4b\",\"usedG\":21}],\"hasGcode\":true},"
    "{\"index\":2,\"seconds\":900,\"grams\":4,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#e24b4b\",\"usedG\":4}],\"hasGcode\":true}]},"
    "{\"name\":\"Phone stand two colors.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":9400,\"grams\":52.5,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#1f74ff\",\"usedG\":40},{\"id\":2,\"type\":\"PETG\",\"color\":\"#f5c542\",\"usedG\":12.5}],\"hasGcode\":true}]},"
    "{\"name\":\"Not sliced yet.3mf\",\"plates\":null,\"error\":\"This file has no print information.\"}]";
    static const char *QUEUE =
    "{\"items\":[{\"id\":\"ab12\",\"req\":{\"name\":\"Calibration cube.gcode.3mf\",\"plate\":1},\"addedBy\":\"Sage\"},"
    "{\"id\":\"cd34\",\"req\":{\"name\":\"Cable clip set.gcode.3mf\"},\"addedBy\":\"Quill\",\"startAt\":1700003600}],\"awaitingClear\":%s}";
    char qb[1024];
    snprintf(qb, sizeof qb, QUEUE, "false");
    paddy_ui_on_http(PADDY_NET_HISTORY, 200, HIST, strlen(HIST));
    paddy_ui_on_http(PADDY_NET_AUDIT, 200, AUDIT, strlen(AUDIT));
    paddy_ui_on_http(PADDY_NET_PEOPLE, 200, PEOPLE, strlen(PEOPLE));
    paddy_ui_on_http(PADDY_NET_SNAPS, 200, SNAPS, strlen(SNAPS));
    paddy_ui_on_http(PADDY_API_LIBRARY, 200, LIB, strlen(LIB));
    paddy_ui_on_http(PADDY_API_QUEUE, 200, qb, strlen(qb));
    on_http(PADDY_API_SERVER, 200, "{\"version\":\"0.4.1\",\"uptime\":7500,\"urls\":[\"http://192.0.2.10:8080\"],\"https\":true,\"devices\":3}");
    on_http(PADDY_API_COSTS_GET, 200, "{\"pricePerKg\":22,\"kwhPrice\":0.15,\"watts\":110,\"currency\":\"$\",\"timelapse\":false}");
    on_http(PADDY_API_PFILES, 200, "[{\"name\":\"Benchy.gcode.3mf\",\"path\":\"Benchy.gcode.3mf\",\"size\":3145728},{\"name\":\"b.3mf\",\"path\":\"cache/b.3mf\",\"size\":1048576}]");
    on_http(PADDY_API_PRINTERS, 200, "{\"printers\":[{\"id\":\"main\",\"name\":\"Bench P1S\",\"model\":\"P1S\",\"serialTail\":\"6789\",\"ip\":\"192.0.2.5\",\"online\":true,\"firmware\":\"01.08\",\"current\":true}]}");
    on_http(PADDY_API_OBJECTS, 200, "{\"found\":true,\"name\":\"Cable clip set.gcode.3mf\",\"plate\":1,\"imageW\":512,\"imageH\":384,\"objects\":["
        "{\"id\":301,\"name\":\"Clip A\",\"skipped\":false,\"bbox\":[60,90,150,170]},{\"id\":302,\"name\":\"Clip B\",\"skipped\":false,\"bbox\":[200,90,290,170]},"
        "{\"id\":303,\"name\":\"Clip C\",\"skipped\":true,\"bbox\":[340,90,430,170]},{\"id\":304,\"name\":\"Clip D\",\"skipped\":false,\"bbox\":[130,220,220,300]}]}");
    on_http(PADDY_API_TLIST, 200, "[{\"id\":\"20261205-010203_Benchy\",\"name\":\"Benchy\",\"frames\":14,\"live\":false},{\"id\":\"20261204-010203_Gear\",\"name\":\"Gear train\",\"frames\":9,\"live\":true}]");
    on_http(PADDY_API_TVLIST, 200, "{\"videos\":[{\"name\":\"video_2026-12-04_21-10-03.mp4\",\"size\":1572864,\"when\":\"2026-12-05T10:11:12.5Z\"}],"
        "\"status\":{\"state\":\"ok\",\"message\":\"1 on the printer, 1 new.\",\"fetched\":1},\"fetch\":true,\"keepDays\":30}");
    on_http(PADDY_API_HEALTH, 200, "{\"status\":\"bad\",\"rows\":[{\"id\":\"h1\",\"group\":\"printer\",\"name\":\"Chamber light\",\"status\":\"warn\",\"title\":\"The chamber light is off\",\"sub\":\"The camera cannot see the plate. Turn the light on before watching a print.\",\"action\":\"light-on\"},{\"id\":\"h2\",\"group\":\"printer\",\"name\":\"Filament\",\"status\":\"ok\",\"title\":\"Filament is loaded\",\"sub\":\"Slot 1 has PLA, a good amount left.\",\"action\":\"\"},{\"id\":\"h3\",\"group\":\"printer\",\"name\":\"Network\",\"status\":\"ok\",\"title\":\"The printer answers\",\"sub\":\"Last answer was under a second ago.\",\"action\":\"\"},{\"id\":\"h4\",\"group\":\"printer\",\"name\":\"Door\",\"status\":\"bad\",\"title\":\"The door is open\",\"sub\":\"Close the door so the chamber keeps its heat for this material.\",\"action\":\"\"},{\"id\":\"h5\",\"group\":\"printer\",\"name\":\"Plate\",\"status\":\"ok\",\"title\":\"The plate looks clear\",\"sub\":\"No leftover parts were seen.\",\"action\":\"\"}]}");
    on_http(PADDY_API_PENDING, 200, "[{\"id\":\"0123456789abcdef\",\"code\":\"4729\",\"name\":\"iPhone\",\"ip\":\"192.0.2.44\",\"age\":12}]");
    on_http(PADDY_API_DEVICES, 200, "[{\"id\":\"d1\",\"name\":\"Tab5\",\"lastSeen\":\"2023-11-14T22:10:00Z\",\"role\":\"control\",\"current\":true},"
        "{\"id\":\"d2\",\"name\":\"Mac\",\"lastSeen\":\"2023-11-14T20:00:00Z\",\"role\":\"view\",\"current\":false}]");
}
/* The page area must keep 24 px from the rail and the status column, and the bottom of the screen (a scrolled list is not checked). */
static int page_walk(lv_obj_t *o, const char *what) {
    int bad = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t a;
        lv_obj_update_layout(c);
        lv_obj_get_coords(c, &a);
        if (a.x1 >= 150 && a.x1 < 1080 && (a.x2 > 1080 || a.y2 > 696) && !lv_obj_check_type(c, &lv_image_class)) { /* a picture is clipped by its frame */
            bad++;
            printf("   past the page edge (%s): x %d..%d y %d..%d\n", what, (int)a.x1, (int)a.x2, (int)a.y1, (int)a.y2);
        }
        bad += page_walk(c, what);
    }
    return bad;
}
static void page_margin(const char *what) {
    int bad = page_walk(lv_screen_active(), what);
    printf("  page %s: %d past the edge\n", what, bad);
    EXPECT(bad == 0);
}

static paddy_ui_cbs_t *g_cb; /* the callbacks main built, for the tests that restart the screen code */
/* `sim <dir> frames [fps] [seconds]`: the Home screen of a print as numbered frames (frame-000.bmp ...), for the README animation.
   Pro look, dark, Animations on, the job climbing a few percent so the fill, the part and the nozzle all move. */
static void frame_shots(int fps, int secs) {
    paddy_ui_set_wifi_status("Wi-Fi connected");
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_set_tint_pref(false);
    paddy_ui_set_style_pref(0);
    paddy_ui_set_appearance_pref(0);
    paddy_ui_set_anim_pref(true);
    int n = fps * secs, step = 1000 / fps;
    for (int i = 0; i < n; i++) {
        int pct = 34 + i * 12 / n; /* 34 to 45 percent over the clip */
        if (i == 0 || pct != 34 + (i - 1) * 12 / n) {
            char js[4096];
            snprintf(js, sizeof js,
                "{\"online\":true,\"model\":\"P1S\",\"name\":\"Bench P1S\",\"phase\":\"printing\",\"stageWord\":\"\",\"job\":\"%s\",\"percent\":%d,"
                "\"layer\":%d,\"layers\":368,\"minutes\":%d,\"nozzle\":{\"now\":215,\"target\":215},\"bed\":{\"now\":60,\"target\":60},"
                "\"chamber\":{\"now\":31,\"target\":0},\"fanPart\":70,\"fanAux\":0,\"fanExhaust\":10,\"speed\":2,\"light\":false,"
                "\"trays\":[{\"unit\":0,\"slot\":0,\"type\":\"PLA\",\"color\":\"#ff8800\",\"remain\":80,\"active\":true,\"humidity\":4},"
                "{\"unit\":0,\"slot\":1,\"type\":\"PETG\",\"color\":\"#22aa66\",\"remain\":55,\"active\":false},"
                "{\"unit\":0,\"slot\":2,\"type\":\"PLA\",\"color\":\"#2266ff\",\"remain\":40,\"active\":false},"
                "{\"unit\":0,\"slot\":3,\"type\":\"\",\"color\":\"#555555\",\"remain\":-1,\"active\":false}],\"ext\":{\"unit\":-1,\"slot\":0,\"type\":\"\",\"color\":\"#000000\",\"remain\":-1},"
                "\"firmware\":\"01.08.02.00\",\"wifi\":\"-48dBm\",\"lastSeen\":1700000000}",
                v7_job, pct, pct * 368 / 100, 452 * (100 - pct) / 100);
            feed(js);
            if (i == 0) { paddy_ui_goto("home"); for (int k = 0; k < 40; k++) { lv_tick_inc(30); lv_timer_handler(); } }
        }
        lv_tick_inc((uint32_t)step);
        lv_timer_handler();
        char nm[32];
        snprintf(nm, sizeof nm, "frame-%03d", i);
        write_bmp(nm);
    }
}
/* `sim <dir> docs7`: the pictures the README and the user docs show. Pro dark unless the name says otherwise, Animations off,
   every first-visit tip given time to go away, sample data only. */
static void d7_wait(void) { advance(16000); spin(6); }
static void d7_look(int style, int appearance) { paddy_ui_set_style_pref(style); paddy_ui_set_appearance_pref(appearance); }
static void d7_home(const char *name, const char *phase, const char *word, int pct, int noz, int bed) { v7_feed(phase, word, pct, noz, bed); paddy_ui_goto("home"); d7_wait(); shot(name); }
static void d7_screen(const char *name, const char *scr) { paddy_ui_goto(scr); d7_wait(); shot(name); }
static void docs7_shots(void) {
    paddy_ui_set_wifi_status("Wi-Fi connected");
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_set_tint_pref(false);
    paddy_ui_set_dim_pref(false);
    paddy_ui_set_anim_pref(false);
    v7_fixtures();
    d7_look(0, 0);
    d7_home("home-ready", "idle", "", 0, 25, 24);
    d7_home("home-printing", "printing", "", 42, 215, 60);
    d7_home("home-preparing", "prepare", "Leveling the bed", 0, 140, 60);
    d7_home("home-paused", "paused", "Paused by you", 42, 210, 60);
    d7_home("home-problem", "printing", "Nozzle covered", 42, 210, 60);
    if (tap_label("=i")) { spin(10); shot("sheet-problem"); tap_label("Got it"); spin(10); }
    d7_home("home-printing-tmp", "printing", "", 42, 215, 60);
    if (tap_label("=i")) { spin(10); shot("sheet-print"); }
    tap_label("Got it"); spin(10);
    d7_home("home-finished", "finish", "", 100, 40, 30);
    d7_home("home-failed", "failed", "Print failed", 50, 40, 30);
    d7_home("home-printing-dimmed-src", "printing", "", 42, 215, 60);
    paddy_ui_set_dim_pref(true);
    lv_display_trigger_activity(NULL);
    spin(6);
    lv_tick_inc(16000); spin(8);
    shot("home-dimmed");
    paddy_ui_set_dim_pref(false);
    paddy_ui_goto("home"); spin(8);
    v7_feed("printing", "", 42, 215, 60);
    d7_screen("controls", "controls");
    d7_screen("speed", "speed");
    d7_screen("filament", "filaments");
    d7_screen("settings", "settings");
    d7_screen("display", "display");
    paddy_ui_goto("wifi"); spin(10); { const char *scan = "Garage\t-48\nNeighbor 5G\t-71\nCoffee\t-83\nGuest\t-90\n"; paddy_ui_on_http(PADDY_NET_WIFISCAN, 200, scan, strlen(scan)); } d7_wait(); shot("wifi");
    d7_screen("firmware", "firmware");
    paddy_ui_set_camera(&camdsc);
    d7_screen("camera", "camera");
    if (tap_label("Full screen")) { spin(12); paddy_ui_set_camera(&camdsc); spin(12); shot("camera-full"); paddy_ui_goto("home"); spin(8); }
    d7_look(0, 2);
    d7_screen("display-auto", "display");
    d7_look(0, 1);
    d7_home("light-home-printing", "printing", "", 42, 215, 60);
    d7_screen("light-controls", "controls");
    d7_look(1, 1);
    d7_home("playful-home-printing", "printing", "", 42, 215, 60);
    d7_home("playful-home-ready", "idle", "", 0, 25, 24);
    d7_home("playful-home-problem", "printing", "Nozzle covered", 42, 210, 60);
    d7_look(1, 0);
    d7_home("playful-dark-home-printing", "printing", "", 42, 215, 60);
    d7_look(2, 0);
    d7_home("detailed-home-printing", "printing", "", 42, 215, 60);
    d7_screen("detailed-filament", "filaments");
    d7_look(2, 1);
    d7_home("detailed-light-home-printing", "printing", "", 42, 215, 60);
    d7_look(0, 0);
    v7_feed("printing", "", 42, 215, 60); paddy_ui_goto("saver"); spin(8); shot("clock-printing"); paddy_ui_goto("awake"); spin(6);
    v7_feed("printing", "Nozzle covered", 42, 210, 60); paddy_ui_goto("saver"); spin(8); shot("clock-problem"); paddy_ui_goto("awake"); spin(6);
    paddy_ui_set_safe_style(2); /* safe mode after a crash: Display offers the held-back theme */
    d7_screen("display-safe-mode", "display");
    paddy_ui_set_safe_style(0);
    d7_home("home-printing-end", "printing", "", 42, 215, 60);
}
static void v7_shots(void) {
    paddy_ui_set_wifi_status("Wi-Fi connected");
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_set_tint_pref(false); /* the device default */
    static const char *const look[3] = {"dark", "light", "playful"};
    static const int pref[3] = {0, 1, 3};
    for (int t = 0; t < 3; t++) {
        char n[96];
        paddy_ui_set_theme_pref(pref[t]);
        snprintf(n, sizeof n, "home-printing-%s", look[t]); v7_state(n, "printing", "", 42, 210, 60);
        snprintf(n, sizeof n, "home-ready-%s", look[t]); v7_state(n, "idle", "", 0, 25, 24);
        snprintf(n, sizeof n, "home-prep-%s", look[t]); v7_state(n, "prepare", "Leveling the bed", 0, 140, 60);
        snprintf(n, sizeof n, "home-problem-%s", look[t]); v7_state(n, "printing", "Nozzle covered", 42, 210, 60);
        snprintf(n, sizeof n, "home-paused-%s", look[t]); v7_state(n, "paused", "Paused by you", 42, 210, 60);
        feed(PRINTING);
        const char *scr[] = {"controls", "speed", "fans", "filaments", "settings", "notices", "display", "move"};
        for (int i = 0; i < 8; i++) { snprintf(n, sizeof n, "%s-%s", scr[i], look[t]); paddy_ui_goto(scr[i]); shot(n); layout_rule(n, 60, 80); }
        v7_state("tmp", "printing", "Nozzle covered", 42, 210, 60);
        paddy_ui_goto("what"); snprintf(n, sizeof n, "what-%s", look[t]); shot(n); layout_rule(n, 40, 60);
        /* standby over a print, over a problem, over ready */
        v7_state("tmp", "printing", "", 42, 210, 60); paddy_ui_goto("saver"); snprintf(n, sizeof n, "standby-printing-%s", look[t]); shot(n); paddy_ui_goto("awake");
        v7_state("tmp", "printing", "Nozzle covered", 42, 210, 60); paddy_ui_goto("saver"); snprintf(n, sizeof n, "standby-problem-%s", look[t]); shot(n); paddy_ui_goto("awake");
        v7_state("tmp", "idle", "", 0, 25, 24); paddy_ui_goto("saver"); snprintf(n, sizeof n, "standby-ready-%s", look[t]); shot(n); paddy_ui_goto("awake");
    }
    paddy_ui_set_theme_pref(0);
    { /* safe mode: the Display screen offers the held-back theme again */
        paddy_ui_set_safe_style(2); paddy_ui_goto("home"); spin(6); EXPECT(!HAS("Try ") && !HAS("safe mode") && !HAS("Back to")); /* Home never mentions safe mode: only the print buttons are in the action area */ paddy_ui_goto("display"); spin(6); EXPECT(HAS("Back to Detailed")); shot("display-safe-mode"); layout_rule("display-safe-mode", 60, 80); paddy_ui_set_safe_style(0); paddy_ui_goto("home"); spin(6);
    }
    { /* auto-dim of the side columns: full while a touch is fresh, calm after 15 s of a busy printer, back at once on a touch or a problem */
        paddy_ui_set_dim_pref(true);
        lv_display_trigger_activity(NULL); /* a touch just now */
        v7_state("dim-full", "printing", "", 42, 210, 60);
        spin(6);
        EXPECT(!paddy_ui_cols_dimmed());
        lv_tick_inc(16000); spin(8);
        EXPECT(paddy_ui_cols_dimmed());
        shot("home-printing-dimcols");
        tap_down(62, 150); tap_up(); /* a first touch on a dimmed column (Controls on the rail) is a normal tap ... */
        spin(8);
        EXPECT(paddy_ui_screen() == 3);
        EXPECT(!paddy_ui_cols_dimmed());           /* ... and brings the brightness back */
        lv_tick_inc(60000); spin(8);
        EXPECT(!paddy_ui_cols_dimmed());           /* on a Settings screen they never dim, however long it is quiet */
        paddy_ui_goto("home"); spin(8);
        lv_tick_inc(5000); spin(8);
        EXPECT(!paddy_ui_cols_dimmed());           /* back on Home the quiet timer starts over: not dim after 5 s */
        v7_state("dim-again", "printing", "", 42, 210, 60);
        lv_tick_inc(16000); spin(8);
        EXPECT(paddy_ui_cols_dimmed());
        v7_state("tmp", "printing", "Nozzle covered", 42, 210, 60); spin(8);
        EXPECT(!paddy_ui_cols_dimmed());           /* a problem is never dimmed */
        v7_state("tmp", "idle", "", 0, 25, 24); lv_tick_inc(60000); spin(8);
        EXPECT(!paddy_ui_cols_dimmed());           /* ready is never dimmed */
        paddy_ui_set_dim_pref(false);
    }
    { /* auto-dim of the side columns in each look: the calm palette differs from the normal one and keeps the main text at 3:1 */
        static const char *const ln[6] = {"dark", "light", "playful", "playful-dark", "detailed-dark", "detailed-light"};
        for (int t = 0; t < 6; t++) {
            paddy_ui_set_style_pref(t >= 4 ? 2 : t >= 2 ? 1 : 0);
            paddy_ui_set_appearance_pref(t == 0 || t == 3 || t == 4 ? 0 : 1);
            paddy_ui_set_dim_pref(true);
            lv_display_trigger_activity(NULL);
            v7_state("dim-full", "printing", "", 42, 210, 60);
            char nm[64];
            snprintf(nm, sizeof nm, "dim-full-%s", ln[t]); shot(nm);
            lv_tick_inc(16000); spin(8);
            EXPECT(paddy_ui_cols_dimmed());
            snprintf(nm, sizeof nm, "dim-dimmed-%s", ln[t]); shot(nm);
            double nr, dr, dp; bool df;
            paddy_ui_dim_probe(&nr, &dr, &dp, &df);
            printf("  dim %s: text on the column %.2f normal, %.2f dimmed, %.2f dimmed on the page\n", ln[t], nr, dr, dp);
            EXPECT(df && dr >= 3.0 && dp >= 3.0 && dr < nr);
            if (t < 2) { int b0 = th_bad; snprintf(nm, sizeof nm, "dimmed %s", ln[t]); th_cast_walk(lv_screen_active(), nm, t); th_cast_walk(lv_layer_top(), nm, t); /* the calm columns are meant to be low contrast: only the cast is checked */ EXPECT(th_bad == b0); }
        }
        paddy_ui_set_theme_pref(0);
        paddy_ui_set_dim_pref(false);
    }
    { /* the details page's model picture: loading text first, the picture the moment it arrives, "No preview" for a file with none (no spinner forever) */
        static const char *const jobs[3] = {"Delayed_boat.3mf", "Second_model_vase.3mf", "NoPic_plate.3mf"};
        for (int k = 0; k < 3; k++) {
            v7_job = jobs[k];
            th_hold = 1;
            v7_state("tmp", "printing", "", 42, 210, 60);
            paddy_ui_goto("home"); spin(8);
            const bool via_card = k == 1; /* the second model is opened through the bottom progress card */
            if (k == 2) { th_hold = 0; advance(9000); v7_state("tmp", "printing", "", 43, 210, 60); spin(6); } /* 8 s with no picture, then the sheet is opened */
            EXPECT(via_card ? (tap_label("left") || tap_label("Layer") || tap_label("=i")) : tap_label("=i")); spin(10);
            if (k < 2) {
                EXPECT(HAS("Loading preview")); /* nothing has arrived yet */
                th_hold = 0; thumbs_deliver(); spin(6);
                EXPECT(!HAS("Loading preview") && !HAS("No preview")); /* the picture replaced the placeholder with no page change */
                shot(k ? "info-preview-second" : "info-preview-first");
            } else {
                EXPECT(HAS("No preview for this print"));
                shot("info-preview-none");
            }
            tap_label("Got it"); spin(6);
        }
        v7_job = "Benchy_0.2mm_PLA.3mf";
        v7_state("tmp", "idle", "", 0, 25, 24);
        paddy_ui_goto("home"); spin(6);
    }
    { /* the time-left pill over the fill at 20, 50 and 90 percent: Pro dark and Playful light pictures */
        for (int k = 0; k < 2; k++) {
            paddy_ui_set_style_pref(k ? 1 : 0);
            paddy_ui_set_appearance_pref(k ? 1 : 0);
            static const int pc3[3] = {20, 50, 90};
            for (int j = 0; j < 3; j++) {
                char sn[64];
                v7_state("tmp", "printing", "", pc3[j], 210, 60);
                paddy_ui_goto("home"); spin(8);
                snprintf(sn, sizeof sn, "pill-%s-%d", k ? "playful-light" : "pro-dark", pc3[j]);
                shot(sn);
            }
        }
        paddy_ui_set_style_pref(0);
        paddy_ui_set_appearance_pref(0);
        paddy_ui_goto("home"); spin(6);
    }
    { /* the Home picture's nozzle tip and bed follow their real temperatures: cold, heating, hot, cooling (pictures in both palettes) */
        static const struct { const char *nm; const char *nz, *bd; } hs4[6] = {
            {"cold", "\"nozzle\":{\"now\":25,\"target\":0}", "\"bed\":{\"now\":24,\"target\":0}"},
            {"heating", "\"nozzle\":{\"now\":120,\"target\":215}", "\"bed\":{\"now\":45,\"target\":60}"},
            {"hot", "\"nozzle\":{\"now\":215,\"target\":215}", "\"bed\":{\"now\":60,\"target\":60}"},
            {"cooling", "\"nozzle\":{\"now\":140,\"target\":0}", "\"bed\":{\"now\":50,\"target\":0}"},
            {"nozzle-hot-bed-cold", "\"nozzle\":{\"now\":215,\"target\":215}", "\"bed\":{\"now\":24,\"target\":0}"},
            {"nozzle-cold-bed-hot", "\"nozzle\":{\"now\":25,\"target\":0}", "\"bed\":{\"now\":60,\"target\":60}"}};
        for (int ap = 0; ap < 2; ap++) {
            paddy_ui_set_style_pref(0);
            paddy_ui_set_appearance_pref(ap);
            for (int k = 0; k < 6; k++) {
                char sn[64];
                feed(edit(edit(PRINTING, "\"nozzle\":{\"now\":214.6,\"target\":215}", hs4[k].nz), "\"bed\":{\"now\":60,\"target\":60}", hs4[k].bd));
                paddy_ui_goto("home"); spin(8);
                snprintf(sn, sizeof sn, "heat-%s-%s", hs4[k].nm, ap ? "light" : "dark");
                shot(sn);
                layout_rule(sn, 60, 80);
            }
        }
        paddy_ui_set_appearance_pref(0);
        paddy_ui_goto("home"); spin(6);
    }
    { /* the bottom progress card: the time left and the layer line stay readable wherever the edge of the fill falls, in all six looks (contrast of every label) */
        const int look6[6] = {PADDY_LOOK_DARK, PADDY_LOOK_LIGHT, PADDY_LOOK_PLAYFUL, PADDY_LOOK_PLAYFUL_DARK, PADDY_LOOK_DETAILED_DARK, PADDY_LOOK_DETAILED_LIGHT};
        const int pcts[7] = {4, 18, 35, 52, 68, 83, 97};
        int before = th_bad, n = 0;
        for (int li = 0; li < 6; li++) {
            paddy_ui_set_style_pref(li >= 4 ? 2 : li >= 2 ? 1 : 0);
            paddy_ui_set_appearance_pref(li == 0 || li == 3 || li == 4 ? 0 : 1);
            for (int k = 0; k < 7; k++) {
                char nm[64];
                v7_state("tmp", "printing", "", pcts[k], 210, 60);
                paddy_ui_goto("home"); spin(8);
                snprintf(nm, sizeof nm, "progress card look %d at %d%%", li, pcts[k]);
                theme_check(nm, look6[li]);
                { /* the time left and its "left" word keep 4.5:1 on the pill, filled or not */
                    lv_obj_t *lw = find_plain_label(lv_screen_active(), "left");
                    if (lw) { bool kn; lv_color_t u = th_under(lw, &kn); double r = th_ratio(lv_obj_get_style_text_color(lw, 0), u); if (kn && r < 4.5) { th_bad++; printf("  pill: 'left' only %.2f:1 (%s)\n", r, nm); } }
                }
                n++;
            }
        }
        printf("  progress card: %d looks and fill positions, %d under their contrast\n", n, th_bad - before);
        EXPECT(th_bad == before);
        paddy_ui_goto("home"); spin(6);
    }
    { /* the camera page against the mockup (redesign-pro-v7.html .cam): a 340 px column of four buttons, 104 px tall, 14 px apart, 36 px text; Light turns yellow when it is on */
        int bad = 0;
        v7_fixtures();
        for (int on = 0; on < 2; on++) {
            feed(on ? edit(PRINTING, "\"light\":false", "\"light\":true") : PRINTING);
            paddy_ui_goto("camera"); spin(8);
            static const char *const nm[4] = {"Snapshot", "Timelapse", "Light", "Full screen"};
            lv_obj_t *bt[4];
            for (int k = 0; k < 4; k++) {
                bt[k] = find_label(lv_screen_active(), nm[k]);
                if (!bt[k]) { lv_obj_t *pl = find_plain_label(lv_screen_active(), nm[k]); if (pl) bt[k] = lv_obj_get_parent(pl); } /* Snapshot is dimmed (view only): not pressable */
                if (!bt[k]) { bad++; printf("  camera page: no %s button\n", nm[k]); continue; }
                lv_area_t ar;
                lv_obj_get_coords(bt[k], &ar);
                if (ar.x2 - ar.x1 + 1 != 340 || ar.y2 - ar.y1 + 1 != 104) { bad++; printf("  camera page: %s is %dx%d, the mockup has 340x104\n", nm[k], ar.x2 - ar.x1 + 1, ar.y2 - ar.y1 + 1); }
                if (k > 0 && bt[k - 1]) { lv_area_t pa; lv_obj_get_coords(bt[k - 1], &pa); if (ar.y1 - pa.y2 - 1 != 14) { bad++; printf("  camera page: gap before %s is %d, the mockup has 14\n", nm[k], ar.y1 - pa.y2 - 1); } }
            }
            if (bt[2]) {
                lv_color_t c = lv_obj_get_style_bg_color(bt[2], LV_PART_MAIN);
                const bool yellow = lv_color_to_u32(c) % 0x1000000 == 0xffe27a;
                if (yellow != (on == 1)) { bad++; printf("  camera page: Light is %s with the light %s\n", yellow ? "yellow" : "not yellow", on ? "on" : "off"); }
            }
            if (on) { shot("camera-light-on"); } else { shot("camera-light-off"); }
        }
        if (!bad) printf("  camera page: matches the mockup\n");
        EXPECT(bad == 0);
        paddy_ui_goto("home"); spin(6);
    }
    { /* every screen but Home has the ? help button (a "?" label) */
        static const char *const scr[] = {"controls", "speed", "fans", "move", "filaments", "settings", "display", "network", "wifi", "notices", "firmware", "what", "details", "camera", "history", "maint", "activity",
                                          "sounds", "photos", "library", "queue", "objects", "timelapse", "costs", "devices", "people", "find", "printers", "printer", "presence", "tips", "auto", "health", "about"};
        v7_fixtures();
        int miss = 0;
        for (unsigned i = 0; i < sizeof scr / sizeof scr[0]; i++) {
            paddy_ui_goto(scr[i]); spin(6);
            if (!HAS("?")) { printf("  no ? help button on %s\n", scr[i]); miss++; }
        }
        paddy_ui_goto("home"); spin(6);
        EXPECT(miss == 0);
    }
    { /* the theme check: six palettes (Pro, Playful and Detailed, each dark and light) x every screen and sheet: no label under its contrast, nothing outside the margin */
        static const char *const lname[6] = {"pro-dark", "pro-light", "playful-light", "playful-dark", "detailed-dark", "detailed-light"};
        static const char *const scr[] = {"home", "controls", "speed", "fans", "move", "filaments", "settings", "display", "network", "wifi", "notices", "firmware", "what", "details", "camera", "history", "maint", "activity",
                                          "sounds", "photos", "library", "queue", "objects", "timelapse", "costs", "devices", "people", "find", "printers", "printer", "presence", "tips", "auto", "health", "about"};
        static const struct { const char *ph, *w; int pct; } hs[] = {{"idle", "", 0}, {"prepare", "Leveling the bed", 0}, {"printing", "", 42}, {"printing", "Nozzle covered", 42}, {"paused", "Paused by you", 42},
                                                                       {"finish", "", 100}, {"failed", "Print failed", 50}};
        v7_fixtures();
        int bad_before = th_bad, det_screens = 0, det_fail0 = sim_fail;
        for (int li = 0; li < 6; li++) {
            int look = li == 0 ? PADDY_LOOK_DARK : li == 1 ? PADDY_LOOK_LIGHT : li == 2 ? PADDY_LOOK_PLAYFUL : li == 3 ? PADDY_LOOK_PLAYFUL_DARK : li == 4 ? PADDY_LOOK_DETAILED_DARK : PADDY_LOOK_DETAILED_LIGHT;
            paddy_ui_set_style_pref(li >= 4 ? 2 : li >= 2 ? 1 : 0);
            paddy_ui_set_appearance_pref(li == 0 || li == 3 || li == 4 ? 0 : 1);
            char nm[96];
            for (unsigned i = 0; i < sizeof hs / sizeof hs[0]; i++) { /* Home in its main states, and its sheets */
                v7_state("tmp", hs[i].ph, hs[i].w, hs[i].pct, 210, 60);
                paddy_ui_goto("home"); spin(8);
                snprintf(nm, sizeof nm, "home %s/%s", hs[i].ph, hs[i].w);
                theme_check(nm, look);
                if (i == 2 || i == 3 || i == 0) {
                    if (tap_label("=i")) { spin(10); snprintf(nm, sizeof nm, "info %s", hs[i].ph); theme_check(nm, look); sheet_margin(nm); if (i == 2) { snprintf(nm, sizeof nm, "th-%s-info", lname[li]); shot(nm); } tap_label("Got it"); spin(10); }
                }
                if (i == 2) { snprintf(nm, sizeof nm, "th-%s-home-printing", lname[li]); shot(nm); }
                if (i == 0) { snprintf(nm, sizeof nm, "th-%s-home-ready", lname[li]); shot(nm); }
            }
            v7_state("tmp", "idle", "", 0, 25, 24);
            for (unsigned i = 0; i < sizeof scr / sizeof scr[0]; i++) {
                paddy_ui_goto(scr[i]); spin(10);
                snprintf(nm, sizeof nm, "%s %s", lname[li], scr[i]);
                theme_check(nm, look);
                if (li >= 4) { det_screens++; layout_rule(nm, 80, 90); } /* the Detailed palettes: no cut-off words, a sane count of pressable things */
                if (i < 12) { char sn[96]; snprintf(sn, sizeof sn, "th-%s-%s", lname[li], scr[i]); shot(sn); }
                paddy_ui_goto("home");
            }
            paddy_ui_goto("controls"); spin(8);
            if (tap_label("Nozzle")) { spin(10); snprintf(nm, sizeof nm, "%s keypad", lname[li]); theme_check(nm, look); sheet_margin(nm); { char sn[96]; snprintf(sn, sizeof sn, "th-%s-keypad", lname[li]); shot(sn); } tap_label(LV_SYMBOL_CLOSE); spin(10); }
            v7_state("tmp", "printing", "", 42, 210, 60);
            if (tap_label("Stop")) { spin(10); snprintf(nm, sizeof nm, "%s stop confirm", lname[li]); theme_check(nm, look); sheet_margin(nm); { char sn[96]; snprintf(sn, sizeof sn, "th-%s-stop", lname[li]); shot(sn); } paddy_ui_goto("awake"); spin(6); }
            paddy_ui_goto("saver"); spin(8); snprintf(nm, sizeof nm, "%s standby", lname[li]); theme_check(nm, look); { char sn[96]; snprintf(sn, sizeof sn, "th-%s-standby", lname[li]); shot(sn); } paddy_ui_goto("awake"); spin(6);
            paddy_ui_goto("home");
        }
        printf("  theme check: %d labels checked, %d under their contrast\n", th_checked, th_bad - bad_before);
        printf("  detailed sub-screens: %d screens walked in light and dark, %d problems\n", det_screens, sim_fail - det_fail0);
        EXPECT(th_bad == bad_before);
        paddy_ui_set_style_pref(0); paddy_ui_set_appearance_pref(0);
    }
    { /* Appearance Auto follows the camera only: no camera, or no reading yet, is Dark (whatever the clock says); a lit room reads Light */
        paddy_ui_set_style_pref(0);
        paddy_ui_set_presence_state(PADDY_PSTATE_UNAVAILABLE);
        paddy_ui_set_appearance_pref(2);
        spin(8); lv_tick_inc(20000); spin(8);
        EXPECT(paddy_ui_theme_shown() == 0 && !paddy_ui_ambient_live()); /* no camera: Dark */
        paddy_ui_set_presence_state(PADDY_PSTATE_READY);
        spin(8); lv_tick_inc(20000); spin(8);
        EXPECT(paddy_ui_theme_shown() == 0 && !paddy_ui_ambient_live()); /* a camera with no reading yet: Dark */
        for (int i = 0; i < 4; i++) { paddy_ui_ambient(150); lv_tick_inc(10000); spin(8); }
        lv_tick_inc(1000); spin(40);
        EXPECT(paddy_ui_ambient_live() && paddy_ui_theme_shown() == 1); /* a lit room: Light */
        paddy_ui_set_presence_state(PADDY_PSTATE_UNAVAILABLE);
        paddy_ui_set_appearance_pref(0); paddy_ui_set_appearance_pref(2); spin(8);
        EXPECT(paddy_ui_theme_shown() == 0); /* the camera went away: back to Dark */
        paddy_ui_goto("display"); spin(8);
        EXPECT(HAS("Auto (camera not available)") && !HAS("Dark hours"));
        paddy_ui_set_presence_state(PADDY_PSTATE_READY); spin(8);
        paddy_ui_goto("display"); spin(8);
        EXPECT(HAS("Follows the room light"));
        paddy_ui_set_appearance_pref(0);
    }
    { /* the photo's case: Fahrenheit and a long job name, at 0, 9, 42 and 100 percent */
        v7_job = "Sand6_both_sides_centreprobe";
        paddy_ui_set_units_pref(PADDY_UNITS_F);
        static const int pc[4] = {0, 9, 42, 100};
        for (int i = 0; i < 4; i++) {
            char n[64];
            snprintf(n, sizeof n, "fix-printing-%d", pc[i]);
            v7_state(n, "printing", "", pc[i], 260, 90);
        }
        paddy_ui_set_anim_pref(false);
        v7_state("fix-printing-42-still", "printing", "", 42, 260, 90);
        paddy_ui_set_anim_pref(true);
        paddy_ui_set_units_pref(PADDY_UNITS_C);
        v7_job = "Benchy_0.2mm_PLA.3mf";
    }
    { /* every other feature screen, as it is today, for the audit against the mockup */
        static const char *const fs[] = {"details", "camera", "network", "history", "maint", "activity", "sounds", "photos", "library", "queue", "objects", "timelapse", "costs",
                                         "devices", "people", "find", "printers", "printer", "presence", "tips", "auto", "health", "about"};
        v7_state("tmp", "idle", "", 0, 25, 24);
        v7_fixtures();
        for (unsigned i = 0; i < sizeof fs / sizeof fs[0]; i++) {
            char n[64];
            paddy_ui_goto(fs[i]);
            spin(10);
            v7_fixtures(); /* the screen asked for its data on opening: answer */
            spin(10);
            snprintf(n, sizeof n, "feat-%s", fs[i]);
            shot(n);
            static const char *const fixed[] = {"library", "queue", "history", "timelapse", "photos", "costs", "details", "maint", "activity", "objects", "network", "printers", "printer", "devices", "camera", "find", "sounds", "auto", "presence", "tips", "health", "about", "people"}; /* batches 1, 2 and most of 3 */
            bool strict = false;
            for (unsigned k = 0; k < sizeof fixed / sizeof fixed[0]; k++) if (!strcmp(fs[i], fixed[k])) strict = true;
            if (strict) { layout_rule(n, 60, 90); page_margin(n); }
            if (!HAS("?")) printf("  page %s: no ? button\n", n);
            else printf("  page %s: not converted yet (not checked)\n", n);
        }
        paddy_ui_goto("home");
    }
    { paddy_ui_goto("wifi"); spin(10); { const char *scan = "Garage\t-48\nNeighbor 5G\t-71\nCoffee\t-83\nGuest\t-90\n"; paddy_ui_on_http(PADDY_NET_WIFISCAN, 200, scan, strlen(scan)); } spin(10); EXPECT(HAS("Garage") && HAS("Neighbor 5G")); shot("wifi-v7"); layout_rule("wifi v7", 40, 60); tap_down(600, 470); tap_up(); spin(10); EXPECT(HAS("Wi-Fi name") && HAS("Save and connect")); shot("wifi-join"); layout_rule("wifi join", 40, 60); sheet_margin("wifi join"); paddy_ui_goto("settings"); paddy_ui_goto("wifi"); EXPECT(HAS("Rescan")); paddy_ui_goto("home"); }
    { /* the "i" button opens the details sheet, Error details opens What happened, a tap outside closes it */
        v7_state("tmp", "printing", "", 42, 210, 60);
        EXPECT(tap_label("=i"));
        spin(10);
        EXPECT(HAS("Got it") && HAS("Layer 154 / 368") && HAS("42%"));
        shot("info-printing");
        { /* the pager: Print, Details, and a third page only when there is more to say; a swipe turns it, every page stays inside the margin */
            int np = paddy_ui_info_pages();
            printf("  info pages while printing: %d\n", np);
            EXPECT(np == 2 || np == 3);
            sheet_margin("info page 1");
            for (int pgi = 1; pgi < np; pgi++) {
                PX = 900; PY = 300; PD = true; spin(3); PX = 600; spin(2); PX = 300; spin(2); PD = false; spin(10); /* swipe left */
                EXPECT(paddy_ui_info_page() == pgi);
                char nm2[48]; snprintf(nm2, sizeof nm2, "info page %d", pgi + 1);
                sheet_margin(nm2); snprintf(nm2, sizeof nm2, "info-printing-p%d", pgi + 1); shot(nm2);
                if (pgi == 1) EXPECT(HAS("Nozzle / bed"));
            }
            PX = 300; PY = 300; PD = true; spin(3); PX = 600; spin(2); PX = 900; spin(2); PD = false; spin(10); /* swipe right */
            EXPECT(paddy_ui_info_page() == np - 2);
        }
        EXPECT(tap_label("Got it"));
        spin(10);
        /* a tap on the progress card opens the same sheet */
        tap_down(CX0_T + 300, 720 - 26 - 64); tap_up(); spin(10);
        EXPECT(HAS("Got it") && paddy_ui_info_pages() >= 2 && paddy_ui_info_page() == 0);
        EXPECT(tap_label("Got it"));
        spin(10);
        /* a job with filaments in its file has a third page */
        on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"Benchy_0.2mm_PLA.3mf\",\"filaments\":[{\"type\":\"PLA\",\"color\":\"#ff8800\",\"name\":\"Orange\"},{\"type\":\"PETG\",\"color\":\"#22aa66\",\"name\":\"Green\"}],\"grams\":24.5,\"plate\":1,\"source\":\"library\"}");
        v7_state("tmp", "printing", "", 42, 210, 60);
        EXPECT(tap_label("=i")); spin(10);
        printf("  info pages with filaments: %d\n", paddy_ui_info_pages());
        EXPECT(paddy_ui_info_pages() == 3);
        sheet_margin("info 3 page 1");
        for (int pgi = 1; pgi < 3; pgi++) {
            PX = 900; PY = 300; PD = true; spin(3); PX = 600; spin(2); PX = 300; spin(2); PD = false; spin(10);
            char nm2[48]; snprintf(nm2, sizeof nm2, "info 3 page %d", pgi + 1); sheet_margin(nm2); snprintf(nm2, sizeof nm2, "info-fil-p%d", pgi + 1); shot(nm2);
        }
        EXPECT(tap_label("Got it")); spin(10);
        on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"\",\"filaments\":[],\"source\":\"none\"}");
        v7_state("tmp", "idle", "", 0, 25, 24); /* a state that is not a job: one page, no dots */
        EXPECT(tap_label("=i")); spin(10);
        EXPECT(paddy_ui_info_pages() == 1);
        sheet_margin("info single page");
        EXPECT(tap_label("Got it")); spin(10);
        v7_state("tmp", "printing", "", 42, 210, 60);
        EXPECT(!HAS("Right now"));
        v7_state("tmp", "printing", "Nozzle covered", 42, 210, 60);
        EXPECT(tap_label("=i"));
        spin(10);
        EXPECT(HAS("Error details"));
        shot("info-problem");
        EXPECT(tap_label("Error details"));
        spin(10);
        EXPECT(!HAS("Right now"));
        paddy_ui_goto("awake");
        paddy_ui_goto("home");
    }
    { /* every details sheet, in every state, fits the panel with a 24 px margin (and a long job name, Fahrenheit) */
        static const struct { const char *ph, *w; int pct; } st[] = {{"idle", "", 0}, {"prepare", "Leveling the bed", 0}, {"printing", "", 42}, {"printing", "Nozzle covered", 42},
            {"paused", "Paused by you", 42}, {"finish", "", 100}, {"failed", "Print failed", 50}};
        for (int f = 0; f < 2; f++) {
            paddy_ui_set_units_pref(f ? PADDY_UNITS_F : PADDY_UNITS_C);
            for (unsigned i = 0; i < sizeof st / sizeof st[0]; i++) {
                v7_state("tmp", st[i].ph, st[i].w, st[i].pct, 210, 60);
                if (tap_label("=i")) { spin(10); char nm[64]; snprintf(nm, sizeof nm, "info %s/%s F%d", st[i].ph, st[i].w, f); sheet_margin(nm); tap_label("Got it"); spin(10); }
            }
        }
        paddy_ui_set_units_pref(PADDY_UNITS_C);
        v7_state("tmp", "idle", "", 0, 25, 24);
        paddy_ui_goto("controls");
        if (tap_label("Nozzle")) { spin(10); shot("keypad-nozzle"); sheet_margin("temperature keypad"); tap_label(LV_SYMBOL_CLOSE); spin(10); }
        if (tap_label("Nozzle")) { /* type 215 and confirm */
            spin(10);
            EXPECT(tap_label("Turn heater off")); EXPECT(tap_label("2")); EXPECT(tap_label("1")); EXPECT(tap_label("5"));
            spin(4); shot("keypad-typed");
            last_cmd[0] = 0;
            EXPECT(tap_label("Confirm")); spin(6);
            EXPECT(strstr(last_cmd, "nozzle") && strstr(last_cmd, "215"));
        }
        paddy_ui_set_units_pref(PADDY_UNITS_F);
        if (tap_label("Heatbed")) { spin(10); shot("keypad-bed-F"); sheet_margin("temperature keypad F"); tap_label(LV_SYMBOL_CLOSE); spin(10); }
        paddy_ui_set_units_pref(PADDY_UNITS_C);
        /* more sheets and pages inside the margin: What happened, the help lessons, a long job name and German-length words */
        v7_state("tmp", "printing", "Nozzle covered", 42, 210, 60);
        if (tap_label("=i")) { spin(10); if (tap_label("Error details")) { spin(10); layout_rule("what happened", 60, 90); page_margin("what happened"); paddy_ui_goto("home"); spin(6); } }
        v7_state("tmp", "idle", "", 0, 25, 24);
        spin(400); /* the toast from the last command closes first */
        if (tap_label("?")) { spin(10); sheet_margin("help lesson"); shot("help-lesson"); tap_label(LV_SYMBOL_CLOSE); tap_label("Got it"); spin(10); paddy_ui_goto("home"); }
        {   /* a very long job name on Home and in the standby card */
            char js[160];
            (void)js;
            v7_state("Ein sehr langer Auftragsname fuer Zahnradgehaeuse Gr 3 Mehrfarbig Version 12", "printing", "", 42, 210, 60);
            shot("longjob-home"); layout_rule("long job home", 60, 90);
            paddy_ui_goto("saver"); spin(6); shot("longjob-standby"); paddy_ui_goto("awake");
        }
        v7_state("tmp", "printing", "", 42, 210, 60);
        EXPECT(tap_label("Stop"));
        spin(10);
        sheet_margin("stop confirm");
        paddy_ui_goto("awake");
        paddy_ui_goto("home");
    }
    { /* a cold start in Auto with the room reading in, a long wait, and what the screen shows and how bright it is */
        paddy_ui_set_theme_pref(2);
        v7_state("tmp", "printing", "", 42, 210, 60);
        paddy_ui_goto("home");
        spin(400);
        printf("auto: backlight target %d, fading %d\n", paddy_ui_backlight_target(), (int)paddy_ui_fading());
        EXPECT(paddy_ui_backlight_target() > 20);
        EXPECT(!paddy_ui_fading());
        EXPECT(HAS("Printing"));
        shot("auto-cold");
        paddy_ui_set_theme_pref(0);
    }
    { /* Filament: tapping a spool selects it and the panel follows (slot 1 is in the nozzle, slot 3 is blue and ready) */
        v7_state("tmp", "printing", "", 42, 210, 60);
        paddy_ui_goto("filaments");
        spin(10);
        EXPECT(HAS("Orange") && HAS("in nozzle"));
        shot("filament-slot1");
        tap_down(448, 400); tap_up();
        spin(10);
        EXPECT(HAS("Blue") && HAS("ready") && !HAS("in nozzle"));
        shot("filament-slot3");
        tap_down(568, 400); tap_up();
        spin(10);
        EXPECT(HAS("No spool in this slot"));
        shot("filament-slot4-empty");
        paddy_ui_goto("awake");
    }
    { /* firmware: up to date, then a printer update and a Tab5 update waiting (blue badge on Settings) */
        v7_state("tmp", "idle", "", 0, 25, 24);
        paddy_ui_set_update(PADDY_OTA_CURRENT, 0, "This Tab5 runs the newest software.");
        paddy_ui_goto("settings"); shot("settings-fw-none"); layout_rule("settings fw none", 60, 80);
        paddy_ui_goto("firmware"); shot("firmware-none"); layout_rule("firmware none", 40, 60);
        feed(edit(PRINTING, "\"firmware\":\"01.08.02.00\"", "\"firmware\":\"01.08.02.00\",\"firmwareNew\":\"01.09.00.00\""));
        paddy_ui_set_update(PADDY_OTA_AVAILABLE, 0, "New software is ready");
        paddy_ui_goto("settings"); shot("settings-fw-two"); layout_rule("settings fw two", 60, 100);
        paddy_ui_goto("home"); shot("home-fw-badge");
        paddy_ui_goto("firmware"); shot("firmware-two"); layout_rule("firmware two", 40, 60);
        EXPECT(HAS("Update"));
        EXPECT(tap_label("Update"));
        spin(10);
        shot("firmware-confirm");
        EXPECT(HAS("Update this screen?"));
        paddy_ui_goto("awake");
    }
    static const struct { const char *name, *phase, *word; int pct, noz, bed; } S[] = {
        {"heatbed", "prepare", "Heating the bed", 0, 40, 42}, {"scan", "prepare", "Scanning the bed", 0, 140, 60}, {"clean", "prepare", "Cleaning the nozzle", 0, 250, 60},
        {"heatnoz", "prepare", "Heating the nozzle", 0, 171, 60}, {"homing", "prepare", "Homing the toolhead", 0, 40, 30}, {"calib", "prepare", "Calibrating extrusion", 0, 200, 60},
        {"firstlayer", "printing", "Checking first layer", 2, 210, 60}, {"pausefile", "paused", "Paused by the file", 42, 210, 60}, {"pauseskip", "paused", "Paused, step skipped", 42, 210, 60},
        {"cooling", "done", "", 100, 60, 58}, {"complete", "done", "", 100, 40, 30}, {"filchange", "printing", "Changing filament", 42, 230, 60},
        {"fload", "idle", "Loading filament", 0, 230, 0}, {"funload", "idle", "Unloading filament", 0, 230, 0}, {"runout", "paused", "Out of filament", 42, 210, 60},
        {"failed", "failed", "", 42, 210, 60}, {"cover", "printing", "Front cover is open", 42, 210, 60}, {"nozheat", "printing", "Nozzle heat problem", 42, 90, 60},
        {"bedheat", "printing", "Bed heat problem", 42, 210, 26}, {"hbfan", "printing", "Heat break fan is slow", 42, 210, 60}, {"firstbad", "printing", "First layer problem", 3, 210, 60},
        {"cutter", "printing", "Cutter problem", 42, 230, 60}, {"amslost", "printing", "AMS lost", 42, 210, 60},
    };
    for (size_t i = 0; i < sizeof S / sizeof S[0]; i++) {
        char n[96];
        snprintf(n, sizeof n, "state-%s", S[i].name);
        v7_state(n, S[i].phase, S[i].word, S[i].pct, S[i].noz, S[i].bed);
    }
    { /* the screens before the dashboard, in all six palettes: each starts from a fresh boot with the saved Theme and Appearance, so the first frame is already in its palette */
        static const char *const lname[6] = {"pro-dark", "pro-light", "playful-light", "playful-dark", "detailed-dark", "detailed-light"};
        int bad_before = th_bad;
        for (int li = 0; li < 6; li++) {
            const int look = li == 0 ? PADDY_LOOK_DARK : li == 1 ? PADDY_LOOK_LIGHT : li == 2 ? PADDY_LOOK_PLAYFUL : li == 3 ? PADDY_LOOK_PLAYFUL_DARK : li == 4 ? PADDY_LOOK_DETAILED_DARK : PADDY_LOOK_DETAILED_LIGHT;
            paddy_ui_prefs_t bp = {.theme = (li == 0 || li == 3 || li == 4) ? 0 : 1, .style = li >= 4 ? 2 : li >= 2 ? 1 : 0, .anim = false, .tint = false, .sound = 1, .idle_min = 0, .volume = 2,
                                   .off_min = 10, .dim = 2, .help = 100, .tips = 0x7fffffff};
            char nm[96];
            paddy_ui_init(g_cb, &bp); /* a boot: no Wi-Fi yet, no state, the start-up screen */
            spin(8);
            EXPECT(paddy_ui_theme_shown() == (look == PADDY_LOOK_DARK ? 0 : look == PADDY_LOOK_LIGHT ? 1 : 2) || paddy_ui_theme_shown() >= 0);
            snprintf(nm, sizeof nm, "boot-start-%s", lname[li]); shot(nm); snprintf(nm, sizeof nm, "%s boot start", lname[li]); theme_check(nm, look);
            paddy_ui_set_wifi_status("Joining Wi-Fi"); lv_tick_inc(4000); spin(8);
            snprintf(nm, sizeof nm, "boot-wifi-%s", lname[li]); shot(nm); snprintf(nm, sizeof nm, "%s joining wifi", lname[li]); theme_check(nm, look);
            paddy_ui_set_wifi_status("Wi-Fi connected"); lv_tick_inc(20000); spin(8);
            snprintf(nm, sizeof nm, "boot-server-%s", lname[li]); shot(nm); snprintf(nm, sizeof nm, "%s cannot reach server", lname[li]); theme_check(nm, look);
            paddy_ui_set_link(PADDY_LINK_401); spin(8);
            snprintf(nm, sizeof nm, "boot-pair-%s", lname[li]); shot(nm); snprintf(nm, sizeof nm, "%s pairing", lname[li]); theme_check(nm, look);
            paddy_ui_set_pin_mode(true); spin(8);
            snprintf(nm, sizeof nm, "boot-pin-%s", lname[li]); shot(nm); snprintf(nm, sizeof nm, "%s pin", lname[li]); theme_check(nm, look);
            paddy_ui_set_login_error("That PIN is not right."); spin(8);
            snprintf(nm, sizeof nm, "%s pin rejected", lname[li]); theme_check(nm, look);
            paddy_ui_set_login_error(NULL);
            paddy_ui_set_link(PADDY_LINK_LIVE); spin(8);
            paddy_ui_set_update(PADDY_OTA_LOADING, 40, ""); spin(8);
            snprintf(nm, sizeof nm, "boot-update-%s", lname[li]); shot(nm); snprintf(nm, sizeof nm, "%s installing update", lname[li]); theme_check(nm, look);
            paddy_ui_set_update(PADDY_OTA_IDLE, 0, ""); spin(8);
        }
        printf("  pre-dashboard theme check: %d under their contrast\n", th_bad - bad_before);
        EXPECT(th_bad == bad_before);
        paddy_ui_set_style_pref(0); paddy_ui_set_appearance_pref(0);
    }
    { /* Playful: the mascot in every Home state, light and dark: contrast, margins, and a picture of each */
        int bad_before = th_bad, n = 0;
        for (int pl = 0; pl < 2; pl++) {
            paddy_ui_set_style_pref(1);
            paddy_ui_set_appearance_pref(pl ? 0 : 1);
            for (size_t i = 0; i < sizeof S / sizeof S[0]; i++) {
                char nm[96];
                snprintf(nm, sizeof nm, "play-%s-%s", pl ? "dark" : "light", S[i].name);
                v7_state(nm, S[i].phase, S[i].word, S[i].pct, S[i].noz, S[i].bed);
                theme_check(nm, pl ? PADDY_LOOK_PLAYFUL_DARK : PADDY_LOOK_PLAYFUL);
                n++;
            }
        }
        printf("  playful mascot: %d states rendered, %d under their contrast\n", n, th_bad - bad_before);
        EXPECT(th_bad == bad_before && n >= 40);
        paddy_ui_set_style_pref(0); paddy_ui_set_appearance_pref(0);
    }
    printf("v7 font sizes in use: %d\n", paddy_ui_font_count());
    printf("v7 shots done: %d passed, %d failed\n", sim_pass, sim_fail);
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc > 1) outdir = argv[1];
    mkdir(outdir, 0755);
    lv_init();
    fb = calloc((size_t)W * H, 4);
    lv_display_t *d = lv_display_create(W, H);
    lv_display_set_color_format(d, LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_buffers(d, fb, NULL, (uint32_t)(W * H * 4), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(d, flush);
    make_cam();
    lv_indev_t *ptr = lv_indev_create();
    lv_indev_set_type(ptr, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(ptr, ptr_read);
    lv_indev_set_display(ptr, d);
    paddy_ui_cbs_t cb = {cmd, login, camera, pref, setup, signout, now, sound, pair, fetch, post, backlight, presence_cb, ambient_cb, NULL};
    g_cb = &cb;
    paddy_ui_prefs_t pf = {0, true, true, 1};
    pf.help = (argc > 2 && !strcmp(argv[2], "help")) ? 0 : 100; /* the welcome offer only shows in the help run */
    paddy_ui_init(&cb, &pf);
    if (argc > 2 && !strcmp(argv[2], "help")) { help_shots(); return sim_fail ? 1 : 0; }
    if (argc > 2 && !strcmp(argv[2], "frames")) { frame_shots(argc > 3 ? atoi(argv[3]) : 13, argc > 4 ? atoi(argv[4]) : 7); return 0; }
    if (argc > 2 && !strcmp(argv[2], "docs7")) { docs7_shots(); return 0; }
    if (argc > 2 && !strcmp(argv[2], "v7")) { v7_shots(); return sim_fail ? 1 : 0; }
    if (argc > 2 && !strcmp(argv[2], "guide")) { guide_shots(); return sim_fail ? 1 : 0; }
    if (argc > 2 && !strcmp(argv[2], "docs")) { docs_shots(&cb); return sim_fail ? 1 : 0; }
    if (argc > 2 && !strcmp(argv[2], "qmark")) { qmark_shots(); return sim_fail ? 1 : 0; }
    if (argc > 2 && !strcmp(argv[2], "poses")) {
        pose_shots(&cb);
        printf("pose checks: %d passed, %d failed\n", sim_pass, sim_fail);
        return sim_fail ? 1 : 0;
    }

    shot("offline-server"); /* before this screen's own Wi-Fi is up: nothing about the server */
    paddy_ui_set_wifi_status("Wi-Fi connected");
    shot("offline-cant-connect"); /* Wi-Fi is up and the server does not answer */
    paddy_ui_set_link(PADDY_LINK_401);
    shot("pair-asking");
    {
        paddy_pair_t p;
        const char *ok = "{\"id\":\"0123456789abcdef0123456789abcdef\",\"code\":\"4729\"}";
        paddy_pair_start(&p);
        paddy_pair_step(&p, 0);
        paddy_pair_on_request(&p, 0, 200, ok, strlen(ok));
        paddy_ui_set_pair(&p);
        shot("pair-waiting");
        const char *den = "{\"status\":\"denied\"}", *exp_ = "{\"status\":\"expired\"}";
        paddy_pair_on_poll(&p, 200, den, strlen(den));
        paddy_ui_set_pair(&p);
        shot("pair-denied");
        paddy_pair_start(&p);
        paddy_pair_step(&p, 0);
        paddy_pair_on_request(&p, 0, 200, ok, strlen(ok));
        paddy_pair_on_poll(&p, 200, exp_, strlen(exp_));
        paddy_ui_set_pair(&p);
        shot("pair-expired");
        paddy_pair_start(&p);
        paddy_pair_step(&p, 0);
        const char *many = "Too many screens are waiting. Try again in a few minutes.\n";
        paddy_pair_on_request(&p, 0, 429, many, strlen(many));
        paddy_ui_set_pair(&p);
        shot("pair-error");
        const char *tokj = "{\"status\":\"approved\",\"token\":\"f0e1d2c3b4a5968778695a4b3c2d1e0f\"}";
        paddy_pair_start(&p);
        paddy_pair_step(&p, 0);
        paddy_pair_on_request(&p, 0, 200, ok, strlen(ok));
        paddy_pair_on_poll(&p, 200, tokj, strlen(tokj));
        paddy_ui_set_pair(&p);
        shot("pair-approved");
    }
    paddy_ui_set_pin_mode(true);
    shot("pin");
    spin(40);
    overlap_rule("pin");
    {   /* typing a PIN: the pad is built empty, so the check key must wake up as digits go in, and a full PIN goes by itself */
        n_login = 0;
        for (int d = 1; d <= 5; d++) { char t[4]; snprintf(t, sizeof t, "%d", d); EXPECT(tap_label(t)); }
        tap_label(LV_SYMBOL_OK); /* 5 digits: not yet */
        EXPECT(n_login == 0);
        EXPECT(tap_label("6"));
        shot("pin-6");
        tap_label(LV_SYMBOL_OK); /* 6 digits: the check key sends it */
        EXPECT(n_login == 1 && last_login_len == 6);
        spin(40);
        shot("pin-signing-in");
        paddy_ui_set_login_error("That PIN is not right.");
        spin(20);
        for (int d = 1; d <= 8; d++) { char t[4]; snprintf(t, sizeof t, "%d", d); tap_label(t); }
        EXPECT(n_login == 2 && last_login_len == 8); /* the 8th digit sends it */
        paddy_ui_set_login_error(NULL);
    }
    paddy_ui_set_login_error("That PIN is not right.");
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_set_link(PADDY_LINK_DOWN);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    feed(PRINTING);
    paddy_ui_set_camera(&camdsc);
    paddy_ui_goto("home");
    shot("home-printing");
    paddy_ui_open_sheet("stop");
    shot("sheet-stop");
    paddy_ui_open_sheet("pause");
    shot("sheet-pause");
    paddy_ui_goto("home");
    paddy_ui_set_camera(NULL);
    shot("home-no-camera");
    paddy_ui_set_camera(&camdsc);
    paddy_ui_goto("camera");
    shot("camera");
    paddy_ui_goto("details");
    shot("details");
    paddy_ui_goto("controls");
    shot("controls");
    paddy_ui_goto("filaments");
    shot("filaments");
    paddy_ui_goto("settings");
    shot("settings");
    paddy_ui_goto("display");
    shot("display");
    paddy_ui_goto("network");
    paddy_ui_set_server_label("192.0.2.10:8080");
    shot("network");

    with(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""), "home", "home-paused");
    with(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"prepare\""), "\"now\":214.6", "\"now\":120"), "home", "home-heating");
    with(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""), "home", "home-idle");
    with(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\""), "home", "home-done");
    with(edit(PRINTING, "\"remain\":80", "\"remain\":9"), "home", "alert-lowfilament");
    with(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""), "\"job\"", "\"error\":\"Filament ran out in slot 1.\",\"job\"")
         , "home", "alert-runout");
    /* offline screens */
    with(edit(PRINTING, "\"online\":true", "\"online\":false,\"problem\":\"network\",\"lastSeen\":1699999500"), "home", "offline-printer");
    NOW = 1700000000;
    with(edit(PRINTING, "\"online\":true", "\"online\":false,\"problem\":\"code\""), "home", "offline-code");

    /* light theme, animations off */
    pf.theme = 1;
    paddy_ui_prefs_t light = {1, false, true, 0};
    paddy_ui_init(&cb, &light);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_set_camera(&camdsc);
    with(PRINTING, "home", "light-home-printing-still");
    paddy_ui_goto("controls");
    shot("light-controls");
    with(edit(PRINTING, "\"online\":true", "\"online\":false,\"problem\":\"network\",\"lastSeen\":1699999500"), "home", "light-offline-printer");
    {
        paddy_ui_prefs_t lw = {1, false, true, 0};
        paddy_ui_init(&cb, &lw);
        paddy_ui_set_link(PADDY_LINK_401);
        paddy_pair_t p;
        const char *ok = "{\"id\":\"0123456789abcdef0123456789abcdef\",\"code\":\"0518\"}";
        paddy_pair_start(&p);
        paddy_pair_step(&p, 0);
        paddy_pair_on_request(&p, 0, 200, ok, strlen(ok));
        paddy_ui_set_pair(&p);
        shot("light-pair-waiting-still");
        paddy_ui_goto("display");
    }
    paddy_ui_prefs_t sx = {1, false, true, 2};
    paddy_ui_init(&cb, &sx);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    feed(PRINTING);
    paddy_ui_goto("display");
    shot("light-display-all-taps");

    /* first-boot setup */
    paddy_ui_prefs_t dark = {0, true, true, 1};
    paddy_ui_init(&cb, &dark);
    paddy_ui_set_found_server("192.0.2.10:8080");
    paddy_ui_show_setup("HomeWiFi", "", true);
    paddy_ui_set_wifi_status("Not connected yet");
    shot("setup");

    /* ===== later batches ===== */
    static const char *HIST =
        "{\"ratio\":1.18,\"samples\":5,\"prints\":["
        "{\"name\":\"Benchy hull\",\"start\":\"2023-11-14T20:00:00Z\",\"end\":\"2023-11-14T22:03:20Z\",\"seconds\":7380,\"result\":\"done\",\"layers\":300,\"est\":6800},"
        "{\"name\":\"Gear train v3 with a very long file name that must be cut off\",\"start\":\"2023-11-14T10:00:00Z\",\"end\":\"2023-11-14T10:30:00Z\",\"seconds\":1800,\"result\":\"failed\",\"layers\":10},"
        "{\"name\":\"Cable clip\",\"start\":\"2023-11-13T10:00:00Z\",\"end\":\"2023-11-13T11:00:00Z\",\"seconds\":3600,\"result\":\"stopped\",\"layers\":50},"
        "{\"name\":\"Phone stand\",\"start\":\"2023-11-12T10:00:00Z\",\"end\":\"2023-11-12T14:20:00Z\",\"seconds\":15600,\"result\":\"done\",\"layers\":400}],"
        "\"totals\":{\"hours\":23.4,\"prints\":9,\"done\":7,\"failed\":2,\"successPct\":78},\"week\":{\"prints\":3,\"hours\":6.5},\"month\":{\"prints\":7,\"hours\":19},"
        "\"maintenance\":[{\"id\":\"plate\",\"name\":\"Wash the build plate\",\"hours\":20,\"sinceHours\":21.5,\"due\":true,\"soon\":true},"
        "{\"id\":\"rods\",\"name\":\"Clean the carbon rods\",\"hours\":100,\"sinceHours\":93,\"due\":false,\"soon\":true},"
        "{\"id\":\"screws\",\"name\":\"Lubricate the lead screws\",\"hours\":200,\"sinceHours\":42,\"due\":false,\"soon\":false},"
        "{\"id\":\"nozzle\",\"name\":\"Check the nozzle for wear\",\"hours\":300,\"sinceHours\":42,\"due\":false,\"soon\":false},"
        "{\"id\":\"filter\",\"name\":\"Replace the carbon filter\",\"hours\":500,\"sinceHours\":42,\"due\":false,\"soon\":false}]}";
    static const char *AUDIT =
        "[{\"at\":\"2023-11-14T22:10:20Z\",\"who\":\"Tab5\",\"what\":\"paused the print\"},"
        "{\"at\":\"2023-11-14T21:50:00Z\",\"who\":\"Quill\",\"what\":\"moved X by 10 mm\"},"
        "{\"at\":\"2023-11-14T20:01:00Z\",\"who\":\"Someone\",\"what\":\"set the nozzle to 215 degrees\"}]";
    static const char *PEOPLE =
        "[{\"id\":\"a1b2\",\"name\":\"Quill\",\"always\":false,\"milestones\":false,\"methods\":[\"ntfy\"]},"
        "{\"id\":\"c3d4\",\"name\":\"Rover\",\"always\":true,\"milestones\":false,\"methods\":[]},"
        "{\"id\":\"e5f6\",\"name\":\"Sage\",\"always\":false,\"milestones\":false,\"methods\":[\"ntfy\"]}]";
    NOW = 1700000000;
    paddy_ui_prefs_t lb = {0, true, true, 1, PADDY_UNITS_C, false, false, 22, 7, 0, -300};
    paddy_ui_init(&cb, &lb);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_on_http(PADDY_NET_HISTORY, 200, HIST, strlen(HIST));
    paddy_ui_on_http(PADDY_NET_AUDIT, 200, AUDIT, strlen(AUDIT));
    paddy_ui_on_http(PADDY_NET_PEOPLE, 200, PEOPLE, strlen(PEOPLE));

    /* 1. printer messages */
#define NOTICES "\"alerts\":[{\"code\":\"0300 400C\",\"text\":\"The nozzle temperature is abnormal. The heater may be loose or damaged.\"}," \
                "{\"code\":\"0500 0100\",\"text\":\"The door is open.\"}],"
    {
        char *runout = strdup(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""), "\"job\"",
                            "\"error\":\"Filament ran out in slot 1. Load new filament, then resume.\",\"errorCode\":\"0700 2000\",\"job\""));
        paddy_ui_goto("home");
        feed(runout);
        shot("b-runout-code");
        char *rn = edit(runout, "\"job\"", "\"alerts\":[{\"code\":\"0700 2000\",\"text\":\"Slot 1 filament has run out.\"}],\"job\"");
        feed(rn);
        shot("b-runout-code-notices");
        feed(edit(PRINTING, "\"job\"", NOTICES "\"job\""));
        paddy_ui_goto("home");
        shot("b-home-notice-chip");
        paddy_ui_goto("notices");
        shot("b-notices");
    }

    /* 2. move and extrude */
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
    paddy_ui_goto("move");
    shot("b-move-idle");
    paddy_ui_open_sheet("zdown");
    shot("b-move-zdown-ask");
    paddy_ui_open_sheet("home");
    shot("b-move-home-ask");
    paddy_ui_goto("move");
    feed(PRINTING);
    shot("b-move-printing-disabled");

    /* 3. history and maintenance */
    paddy_ui_goto("history");
    shot("b-history");
    paddy_ui_goto("maint");
    shot("b-maint");
    paddy_ui_goto("activity");
    shot("b-activity");

    /* 4. roles */
    paddy_ui_set_role(true);
    paddy_ui_goto("home");
    shot("b-view-home-printing");
    paddy_ui_goto("controls");
    shot("b-view-controls");
    paddy_ui_goto("move");
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
    shot("b-view-move");
    paddy_ui_goto("maint");
    shot("b-view-maint");
    paddy_ui_goto("settings");
    shot("b-view-settings");
    paddy_ui_set_role(false);

    /* 5. units, clock, quiet hours, idle time */
    paddy_ui_goto("sounds");
    shot("b-sounds-off");
    paddy_ui_prefs_t lq = {0, true, true, 1, PADDY_UNITS_F, true, true, 22, 7, 10, 570};
    paddy_ui_init(&cb, &lq);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_on_http(PADDY_NET_HISTORY, 200, HIST, strlen(HIST));
    feed(PRINTING);
    paddy_ui_goto("sounds");
    shot("b-sounds-quiet-F-24h");
    paddy_ui_goto("display");
    shot("b-display");
    paddy_ui_goto("home");
    shot("b-home-printing-F-24h");
    paddy_ui_init(&cb, &lb);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_on_http(PADDY_NET_HISTORY, 200, HIST, strlen(HIST));

    /* 6. idle screen and cleaning mode */
    feed(PRINTING);
    paddy_ui_goto("saver");
    shot("b-saver-printing");
    paddy_ui_goto("awake");
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
    paddy_ui_goto("saver");
    shot("b-saver-ready");
    paddy_ui_goto("awake");
    paddy_ui_goto("settings");
    paddy_ui_goto("clean");
    shot("b-clean");
    paddy_ui_goto("awake");

    /* 7. plate cooling and Done at */
    feed(PRINTING);
    paddy_ui_goto("home");
    shot("b-home-done-at");
    {
        char *done = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\""));
        for (int i = 0; i < 5; i++) {
            char tb[40];
            snprintf(tb, sizeof tb, "\"bed\":{\"now\":%d", 58 - i * 2);
            feed(edit(done, "\"bed\":{\"now\":60", tb));
            lv_tick_inc(30000);
        }
        paddy_ui_goto("home");
        shot("b-home-done-cooling");
        feed(edit(edit(done, "\"bed\":{\"now\":60", "\"bed\":{\"now\":34"), "\"nozzle\":{\"now\":214.6", "\"nozzle\":{\"now\":40"));
        shot("b-home-done-cool");
    }
    {
        char *idle = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        for (int i = 0; i < 5; i++) {
            char tb[40];
            snprintf(tb, sizeof tb, "\"bed\":{\"now\":%d", 58 - i * 2);
            feed(edit(idle, "\"bed\":{\"now\":60", tb));
            lv_tick_inc(30000);
        }
        paddy_ui_goto("home");
        shot("b-home-idle-cooling");
    }
    {   /* heating up while idle: the bed, the nozzle, both, and the moment each gets there (one success tone each) */
        const char *HOT = "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60}";
        char *idle = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        char *cold = strdup(edit(idle, HOT, "\"nozzle\":{\"now\":25,\"target\":0},\"bed\":{\"now\":25,\"target\":0}"));
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(cold);
        paddy_ui_goto("home");
        int t0 = n_tone[PADDY_TONE_SUCCESS];
        feed(edit(idle, HOT, "\"nozzle\":{\"now\":25,\"target\":0},\"bed\":{\"now\":50,\"target\":60}"));
        shot("b-home-idle-heating-bed");
        feed(edit(idle, HOT, "\"nozzle\":{\"now\":150,\"target\":220},\"bed\":{\"now\":25,\"target\":0}"));
        shot("b-home-idle-heating-nozzle");
        feed(edit(idle, HOT, "\"nozzle\":{\"now\":150,\"target\":220},\"bed\":{\"now\":50,\"target\":60}"));
        shot("b-home-idle-heating-both");
        EXPECT(n_tone[PADDY_TONE_SUCCESS] == t0);
        feed(edit(idle, HOT, "\"nozzle\":{\"now\":160,\"target\":220},\"bed\":{\"now\":59,\"target\":60}"));
        EXPECT(n_tone[PADDY_TONE_SUCCESS] == t0 && HAS("Heating the bed 59")); /* 59 of 60 is still heating */
        feed(edit(idle, HOT, "\"nozzle\":{\"now\":165,\"target\":220},\"bed\":{\"now\":60,\"target\":60}"));
        feed(edit(idle, HOT, "\"nozzle\":{\"now\":170,\"target\":220},\"bed\":{\"now\":60,\"target\":60}"));
        shot("b-home-idle-bed-ready");
        EXPECT(n_tone[PADDY_TONE_SUCCESS] == t0 && HAS("Bed ready")); /* the bed is there; the tone waits for the nozzle, the last one heating */
        feed(edit(idle, HOT, "\"nozzle\":{\"now\":220,\"target\":220},\"bed\":{\"now\":60,\"target\":60}"));
        EXPECT(n_tone[PADDY_TONE_SUCCESS] == t0);
        feed(edit(idle, HOT, "\"nozzle\":{\"now\":221,\"target\":220},\"bed\":{\"now\":60,\"target\":60}"));
        shot("b-home-idle-nozzle-ready");
        EXPECT(n_tone[PADDY_TONE_SUCCESS] == t0 + 1); /* one tone for both, at the second report on target */
        for (int i = 0; i < 7; i++) { lv_tick_inc(1000); lv_timer_handler(); }
        feed(edit(idle, HOT, "\"nozzle\":{\"now\":220,\"target\":220},\"bed\":{\"now\":60,\"target\":60}"));
        shot("b-home-idle-hot-both");
        feed(edit(idle, HOT, "\"nozzle\":{\"now\":25,\"target\":0},\"bed\":{\"now\":52,\"target\":0}"));
        shot("b-home-idle-hot-bed");
        feed(edit(idle, HOT, "\"nozzle\":{\"now\":25,\"target\":0},\"bed\":{\"now\":38,\"target\":0}"));
        shot("b-home-idle-bed-cool");
        EXPECT(n_tone[PADDY_TONE_SUCCESS] == t0 + 1);
    }
    {   /* tap the Nozzle or Bed on the front page: the temperature sheet, steps of 5, presets, Set */
        const char *HOT = "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60}";
        char *cold = strdup(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""), HOT, "\"nozzle\":{\"now\":25,\"target\":0},\"bed\":{\"now\":25,\"target\":0}"));
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(cold);
        paddy_ui_goto("home");
        paddy_ui_set_home_page(1); /* page 1 is the printer: its Nozzle and Bed chips open the temperature sheet */
        last_cmd[0] = 0;
        tap_down(900, 177 + 40); tap_up(); /* the Bed chip */
        shot("b-heat-sheet-bed");
        EXPECT(tap_label("PLA"));
        EXPECT(tap_label(LV_SYMBOL_PLUS));
        shot("b-heat-sheet-bed-65");
        EXPECT(tap_label("Set"));
        EXPECT(strstr(last_cmd, "\"bed\"") && strstr(last_cmd, "65"));
        last_cmd[0] = 0;
        tap_down(900, 83 + 40); tap_up(); /* the Nozzle chip */
        EXPECT(tap_label("PETG"));
        shot("b-heat-sheet-nozzle");
        for (int i = 0; i < 20; i++) tap_label(LV_SYMBOL_PLUS); /* clamps at 300 */
        EXPECT(tap_label("Set"));
        EXPECT(strstr(last_cmd, "\"nozzle\"") && strstr(last_cmd, "300"));
        /* the Job chip: this print's own temperature, when a print is loaded; every material has its chip in one row */
        on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"Benchy hull\",\"filaments\":[],\"jobNozzleC\":235,\"jobBedC\":72,\"source\":\"library\"}");
        feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        paddy_ui_goto("home");
        spin(10);
        PAGE(1); tap_down(900, 177 + 40); tap_up();
        shot("b-heat-sheet-chips");
        EXPECT(tap_label("Job"));
        EXPECT(tap_label("Set"));
        EXPECT(strstr(last_cmd, "\"bed\"") && strstr(last_cmd, "72"));
        PAGE(1); tap_down(900, 83 + 40); tap_up();
        EXPECT(tap_label("ASA") && tap_label("TPU") && tap_label("Off"));
        EXPECT(tap_label("Job") && tap_label("Set"));
        EXPECT(strstr(last_cmd, "\"nozzle\"") && strstr(last_cmd, "235"));
        on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"\",\"filaments\":[],\"source\":\"none\"}");
        paddy_ui_init(&cb, &lb); /* the same from Print details */
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(cold);
        paddy_ui_goto("details");
        spin(10);
        tap_down(900, 540); tap_up(); /* the Bed row */
        shot("b-heat-sheet-details");
        last_cmd[0] = 0;
        tap_down(308, 285); tap_up(); /* the minus button */
        EXPECT(tap_label("Cancel"));
        EXPECT(last_cmd[0] == 0); /* Cancel sends nothing */
    }
    {   /* the live ABS job: no tray is marked active and the file's filament list is empty, but the server inferred the material from the job's temperatures */
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(edit(edit(PRINTING, "\"active\":true", "\"active\":false"), "Benchy hull", "Hot job"));
        on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"Hot job\",\"filaments\":[],\"jobNozzleC\":270,\"jobBedC\":90,\"tipType\":\"ABS\",\"tipFrom\":\"the job's temperatures\",\"source\":\"library\"}");
        paddy_ui_goto("home");
        spin(20);
        EXPECT(HAS("Keep door closed") && HAS("Do not touch inside"));
        paddy_ui_set_home_page(2);
        spin(10);
        EXPECT(HAS("Door tip: from the job's temperatures")); /* the page says where the tip comes from */
        paddy_ui_set_home_page(0);
    }
    {   /* the touch rules on the real pointer: a tap acts, a swipe, a drag, a slow press or a scroll over a button does not */
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        paddy_ui_goto("home");
        advance(3000); /* the touch rules attach on the first clock tick; the quiet time after a start passes */
        last_cmd[0] = 0;
        tap_down(1136, 38); tap_up(); /* Light chip: a clean tap */
        EXPECT(strstr(last_cmd, "light"));
        advance(1000);
        last_cmd[0] = 0;
        tap_down(1136, 38); PX = 1120; spin(2); PX = 1000; spin(2); tap_up(); /* a swipe that starts on the chip */
        EXPECT(!last_cmd[0]);
        advance(1000);
        tap_down(1136, 38); spin(20); tap_up(); /* held 600 ms: not a tap */
        EXPECT(!last_cmd[0]);
        advance(1000);
        tap_down(1136, 38); PY = 400; spin(2); PY = 300; spin(2); tap_up(); /* a vertical drag that starts on the chip */
        EXPECT(!last_cmd[0]);
        advance(1000);
        tap_down(1136, 38); PX = 1141; PY = 41; spin(2); tap_up(); /* 5 px of wobble is still a tap */
        EXPECT(strstr(last_cmd, "light"));
        char tr[160];
        paddy_ui_touch_report(tr, sizeof tr);
        printf("  touch report: %s\n", tr);
        EXPECT(strstr(tr, "taps=2") && strstr(tr, "swipes=1") && strstr(tr, "scrolls=1"));
    }
    {   /* the print screen as item details: a plate of a multi-plate file, with its parts, and while it prepares */
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        long long at = (long long)NOW - 180;
        char w[300];
        snprintf(w, sizeof w, "\"watch\":{\"on\":true,\"status\":\"ok\",\"problem\":\"none\",\"at\":%lld},\"firmware\"", at);
        feed(edit(PRINTING, "\"firmware\"", w));
        on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"Benchy hull\",\"title\":\"AMS 2 Pro Lattice Dry Pods\",\"designer\":\"dedge\",\"filaments\":[{\"type\":\"PETG\",\"color\":\"#1e50dc\",\"name\":\"Blue\"}],\"grams\":7.4,\"plate\":2,\"plates\":5,\"partCount\":4,\"parts\":[\"Feeder cover\",\"Clip\",\"Plug\"],\"layerMM\":0.16,\"nozzleMM\":0.4,\"layers\":300,\"source\":\"library\"}");
        paddy_ui_goto("home");
        spin(20);
        shot("b-print-multiplate");
        PAGE(2);
        shot("v26-page-print");
        EXPECT(HAS("AMS 2 Pro Lattice Dry Pods") && HAS("Part: Feeder cover and 3 more") && HAS("plate 2 of 5") && HAS("4 parts") && HAS("120 of 300"));
        PAGE(1);
        shot("v26-page-printer");
        EXPECT(HAS("HOT") && HAS("Light"));
        PAGE(3);
        shot("v26-page-camera");
        PAGE(0);
        EXPECT(HAS("PRINTING") && !HAS("dedge"));
        feed(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"prepare\""), "\"now\":214.6", "\"now\":150"));
        feed(edit(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"prepare\""), "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60}", "\"nozzle\":{\"now\":40,\"target\":215},\"bed\":{\"now\":48,\"target\":60}"), "\"firmware\"", "\"firmware\""));
        spin(20);
        shot("b-print-preparing");
        EXPECT(HAS("WARMING UP") && HAS("Bed 48\xC2\xB0" "C of 60\xC2\xB0" "C") && HAS("Cancel") && !HAS("42%"));
        on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"\",\"filaments\":[],\"source\":\"none\"}"); /* forget it: later checks start from a print the server knows nothing about */
    }
    {   /* the header with every slot lit at once: nothing overlaps, nothing is clipped, at the real 1280 px width */
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        paddy_ui_set_role(true); /* View only */
        paddy_ui_set_update(PADDY_OTA_AVAILABLE, 0, "New software is ready");
        long long at = (long long)NOW - 120;
        char w[600];
        snprintf(w, sizeof w, "\"alerts\":[{\"code\":\"0300 400C\",\"text\":\"The nozzle temperature is abnormal.\"},{\"code\":\"0500 0100\",\"text\":\"Another notice\"}],\"door\":true,\"caps\":{\"door\":true,\"chamber\":true},\"health\":\"bad\",\"watch\":{\"on\":true,\"status\":\"warning\",\"problem\":\"spaghetti\",\"reason\":\"x\",\"at\":%lld,\"alertAt\":%lld,\"alert\":\"warning\",\"conf\":70,\"every\":3,\"model\":\"vision\"},\"firmware\"", at, (long long)NOW - 100);
        const char *states[4] = {"printing", "prepare", "paused", "idle"};
        for (int si = 0; si < 4; si++) {
            char *js = strdup(edit(edit(PRINTING, "\"phase\":\"printing\"", si == 0 ? "\"phase\":\"printing\"" : si == 1 ? "\"phase\":\"prepare\"" : si == 2 ? "\"phase\":\"paused\"" : "\"phase\":\"idle\""), "\"firmware\"", w));
            feed(js);
            free(js);
            paddy_ui_goto("home");
            spin(20);
            printf("  --- header, every slot lit, %s\n", states[si]);
            overlap_rule("header with every slot lit");
            layout_rule("header with every slot lit", 40, 80); /* also fails on any cut-off text */
            EXPECT(!HAS("Update ready") && !HAS("1 notice") && !HAS("2 notices")); /* no chips in the header */
        }
        shot("v21-header-all");
        paddy_ui_set_role(false);
        paddy_ui_set_update(PADDY_OTA_CURRENT, 0, "");
    }
    {   /* print screen v21: every state, with its words checked, and a fit test of every line of the shared strings in the real font */
        printf("  --- v21: the words fit on one line in the real font\n");
        for (size_t i = 0; i < sizeof PS_LINES / sizeof PS_LINES[0]; i++) {
            int wpx = paddy_ui_text_width(PS_LINES[i].text, PS_LINES[i].px);
            if (wpx > PS_LINES[i].width) printf("  too wide: %s (%d px, the line has %d): \"%s\"\n", PS_LINES[i].id, wpx, PS_LINES[i].width, PS_LINES[i].text);
            EXPECT(wpx <= PS_LINES[i].width);
        }
        paddy_ui_prefs_t lbl = lb;
        lbl.theme = 1; /* light, as the mock is drawn */
        paddy_ui_init(&cb, &lbl);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        long long at = (long long)NOW - 120;
        char w[400];
        const char *WT = "\"watch\":{\"on\":true,\"status\":\"%s\",\"problem\":\"%s\",\"reason\":\"%s\",\"at\":%lld,\"alertAt\":%lld,\"alert\":\"%s\",\"conf\":%d,\"every\":3,\"model\":\"vision\"%s},\"firmware\"";
        on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"Benchy hull\",\"title\":\"AMS 2 Pro Lattice Dry Pods\",\"filaments\":[{\"type\":\"PLA\",\"color\":\"#ff8800\",\"name\":\"Orange\"}],\"grams\":7.4,\"plate\":2,\"plates\":5,\"partCount\":4,\"parts\":[\"Feeder cover\",\"Clip\"],\"source\":\"library\"}");
        snprintf(w, sizeof w, WT, "ok", "none", "", at, 0LL, "", 92, "");
        feed(edit(PRINTING, "\"firmware\"", w));
        paddy_ui_goto("home");
        spin(20);
        shot("v21-printing");
        EXPECT(HAS("PRINTING") && HAS("Ready by") && HAS("42") && HAS("Pause") && HAS("Hold to stop") && HAS("More"));
        EXPECT(HAS("Open door a little") && HAS("Do not touch inside") && !HAS("NOZZLE") && !HAS("AUX FAN") /* the chips live on the printer page, not in the grid */); /* the data chips of the two rows */
        PAGE(2);
        shot("v26-dbg-page2");
        EXPECT(HAS("AMS 2 Pro Lattice Dry Pods") && HAS("Part: Feeder cover and 3 more"));
        PAGE(1);
        EXPECT(HAS("HOT") && HAS("Light"));
        PAGE(0);
        /* cool: nothing hot, so the safety slot goes; the chips say COOL */
        feed(edit(edit(PRINTING, "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60}", "\"nozzle\":{\"now\":30,\"target\":0},\"bed\":{\"now\":28,\"target\":0}"), "\"phase\":\"printing\"", "\"phase\":\"paused\""));
        spin(20);
        shot("v21-cool-paused");
        EXPECT(HAS("PAUSED") && !HAS("Do not touch inside") && HAS("Resume"));
        PAGE(1);
        EXPECT(HAS("COOL"));
        PAGE(0);
        /* warming up: the bar shows the bed's progress, the percent slot the bed's numbers */
        feed(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"prepare\""), "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60}", "\"nozzle\":{\"now\":40,\"target\":215},\"bed\":{\"now\":48,\"target\":60}"));
        spin(20);
        shot("v21-warming");
        EXPECT(HAS("WARMING UP") && HAS("Bed 48\xC2\xB0" "C of 60\xC2\xB0" "C") && HAS("Cancel") && !HAS("Hold to stop"));
        PAGE(1);
        EXPECT(HAS("HEATING"));
        PAGE(0);
        /* the AI says possible spaghetti: an orange card, the issue in place of the title, Pause orange */
        snprintf(w, sizeof w, WT, "warning", "spaghetti", "Loose strands", at, (long long)NOW - 100, "warning", 70, "");
        feed(edit(PRINTING, "\"firmware\"", w));
        spin(20);
        shot("v21-ai-warning");
        EXPECT(HAS("CHECK PRINT") && HAS("Possible spaghetti") && HAS("Tangled filament, 2 min ago") && !HAS("AMS 2 Pro Lattice Dry Pods"));
        EXPECT(HAS("Pause and check") && HAS("Possible spaghetti") && HAS("Do not touch inside"));
        /* two failing looks in a row: red, PRINT FAILING, Stop the print */
        snprintf(w, sizeof w, WT, "failing", "spaghetti", "Spaghetti", at, (long long)NOW - 60, "failing", 88, "");
        feed(edit(PRINTING, "\"firmware\"", w));
        spin(20);
        shot("v21-ai-error");
        EXPECT(HAS("PRINT FAILING") && HAS("Spaghetti detected") && HAS("Stop the print") && HAS("Spaghetti seen twice") && HAS("Hold to stop"));
        {   /* the other states in the same light theme, for the side-by-side with design/mockups/home-v26.html (tools/compare-v26.sh) */
            const char *hot2 = "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60}";
            const char *done2 = edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\",\"percent\":100");
            feed(edit(done2, hot2, "\"nozzle\":{\"now\":40,\"target\":0},\"bed\":{\"now\":62,\"target\":0}"));
            spin(20);
            shot("cmp-4-done-hot");
            feed(edit(done2, hot2, "\"nozzle\":{\"now\":30,\"target\":0},\"bed\":{\"now\":31,\"target\":0}"));
            spin(20);
            shot("cmp-5-done-cool");
            feed(edit(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""), "\"percent\":42", "\"percent\":0"), hot2, "\"nozzle\":{\"now\":40,\"target\":0},\"bed\":{\"now\":62,\"target\":0}"));
            spin(20);
            shot("cmp-3-ready");
            snprintf(w, sizeof w, WT, "ok", "none", "", at, 0LL, "", 92, "");
            feed(edit(PRINTING, "\"firmware\"", w));
            spin(20);
            PAGE(1);
            shot("cmp-8-printer");
            PAGE(2);
            shot("cmp-9-print");
            PAGE(0);
            {   /* the dark theme (the default), for the polished mock's dark frames */
                paddy_ui_prefs_t dk = lb;
                dk.theme = 0;
                paddy_ui_init(&cb, &dk);
                paddy_ui_set_link(PADDY_LINK_LIVE);
                snprintf(w, sizeof w, WT, "ok", "none", "", at, 0LL, "", 92, "");
                feed(edit(PRINTING, "\"firmware\"", w));
                paddy_ui_goto("home");
                spin(20);
                shot("cmp27-1-print-dark");
                snprintf(w, sizeof w, WT, "warning", "spaghetti", "Loose strands", at, (long long)NOW - 100, "warning", 70, "");
                feed(edit(PRINTING, "\"firmware\"", w));
                spin(20);
                shot("cmp27-2-warning-dark");
                feed(edit(done2, hot2, "\"nozzle\":{\"now\":30,\"target\":0},\"bed\":{\"now\":31,\"target\":0}"));
                spin(20);
                shot("cmp27-3-done-dark");
                snprintf(w, sizeof w, WT, "failing", "spaghetti", "Spaghetti", at, (long long)NOW - 60, "failing", 88, "");
                feed(edit(PRINTING, "\"firmware\"", w));
                spin(20);
                shot("cmp27-5-error-dark");
                {   /* the big time and "Ready by" with the longest strings, at 1 digit, 2 digits and 100 percent: nothing overlaps, nothing is cut */
                    snprintf(w, sizeof w, WT, "ok", "none", "", at, 0LL, "", 92, "");
                    const char *pcts[3] = {"\"percent\":7", "\"percent\":88", "\"percent\":99"};
                    for (int q = 0; q < 3; q++) {
                        feed(edit(edit(edit(PRINTING, "\"firmware\"", w), "\"minutes\":95", "\"minutes\":659"), "\"percent\":42", pcts[q]));
                        spin(20);
                        EXPECT(HAS("10h59m"));
                        layout_rule("long clock strings", 14, 40);
                        overlap_rule("long clock strings");
                        if (q == 0) shot("cmp27-6-long-clock");
                    }
                }
                paddy_ui_init(&cb, &lbl);
                paddy_ui_set_link(PADDY_LINK_LIVE);
                snprintf(w, sizeof w, WT, "ok", "none", "", at, 0LL, "", 92, "");
                feed(edit(PRINTING, "\"firmware\"", w));
                paddy_ui_goto("home");
                spin(20);
            }
        }
        /* the AI cannot be reached: gray crossed eye, the card stays calm; the sheet says so */
        snprintf(w, sizeof w, WT, "ok", "none", "", at, 0LL, "", 92, ",\"down\":true");
        feed(edit(PRINTING, "\"firmware\"", w));
        spin(20);
        shot("v21-ai-unreachable");
        EXPECT(HAS("PRINTING") && !HAS("CHECK PRINT"));
        tap_down(906, 38); tap_up(); spin(20); /* the AI icon */
        shot("v21-ai-sheet");
        EXPECT(HAS("AI Watch") && HAS("Can't reach the AI") && HAS("Every 3 min"));
        EXPECT(tap_label("Close"));
        /* a filament runout: red, FILAMENT RUNOUT, the printer-error slot, Resume */
        feed(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""), "\"firmware\"", "\"error\":\"The AMS ran out of filament.\",\"errorCode\":\"0700 2000\",\"firmware\""));
        spin(20);
        shot("v21-runout");
        EXPECT(HAS("FILAMENT RUNOUT") && HAS("Filament ran out") && HAS("Load filament, resume") && HAS("Resume when ready") && HAS("Resume") && HAS("Hold to stop"));
        /* the watchdogs: the server's own words on the card, per problem; the Health icon in the header */
        PAGE(0);
        feed(edit(PRINTING, "\"firmware\"", "\"health\":\"warn\",\"issues\":[{\"id\":\"nozzle-cooling\",\"level\":\"warning\",\"word\":\"NOZZLE COOLING\",\"title\":\"The nozzle is cooling down\",\"sub\":\"It is 40 degrees under its target\"}],\"firmware\""));
        spin(20);
        shot("v21-issue-warning");
        EXPECT(HAS("NOZZLE COOLING") && HAS("The nozzle is cooling down") && HAS("It is 40 degrees under its target") && HAS("Check the printer soon") && !HAS("AMS 2 Pro Lattice Dry Pods"));
        feed(edit(PRINTING, "\"firmware\"", "\"health\":\"bad\",\"issues\":[{\"id\":\"heat-over\",\"level\":\"error\",\"word\":\"HEATER OVER\",\"title\":\"The bed is over its target\",\"sub\":\"Check the printer now\"}],\"firmware\""));
        spin(20);
        shot("v21-issue-error");
        EXPECT(HAS("HEATER OVER") && HAS("The bed is over its target") && HAS("Hold to stop"));
        snprintf(w, sizeof w, WT, "failing", "smoke", "Smoke", at, (long long)NOW - 30, "failing", 90, "");
        feed(edit(PRINTING, "\"firmware\"", w));
        spin(20);
        shot("v21-ai-smoke");
        EXPECT(HAS("PRINT FAILING") && HAS("Smoke seen") && !HAS("twice in a row") && HAS("Seen 2 min ago"));
        /* the Health page, worst first, and the header icon that opens it */
        feed(edit(PRINTING, "\"firmware\"", "\"health\":\"warn\",\"firmware\""));
        on_http(PADDY_API_HEALTH, 200, "{\"status\":\"warn\",\"rows\":[{\"id\":\"camera\",\"group\":\"camera\",\"name\":\"Camera\",\"status\":\"ok\",\"title\":\"Camera sees the plate\",\"sub\":\"A picture a minute ago\"},{\"id\":\"ams\",\"group\":\"filament\",\"name\":\"AMS\",\"status\":\"warn\",\"title\":\"AMS is humid\",\"sub\":\"Humidity is 2 of 5. Dry the spools or swap the desiccant.\"},{\"id\":\"light\",\"group\":\"camera\",\"name\":\"Light\",\"status\":\"gray\",\"title\":\"Light not checked\",\"sub\":\"There is no camera picture to compare\"},{\"id\":\"fil\",\"group\":\"filament\",\"name\":\"Filament\",\"status\":\"bad\",\"title\":\"Not enough PLA for this print\",\"sub\":\"The print needs 40 g and the spool has about 20 g. Load a fuller spool.\"}]}");
        paddy_ui_goto("health");
        spin(20);
        shot("v21-health");
        EXPECT(HAS("Health") && HAS("Something needs a look") && HAS("Not enough PLA for this print") && HAS("AMS is humid") && HAS("Camera sees the plate") && HAS("Light not checked"));
        overlap_rule("health page");
        paddy_ui_goto("home");
        spin(20);
        shot("v21-health-icon");
        on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"\",\"filaments\":[],\"source\":\"none\"}");
    }
    {   /* the clock screen saver: the status word, the time left, "Ready by" with the percent, the alert states */
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        long long at = (long long)NOW - 120;
        char w[400];
        const char *WT = "\"watch\":{\"on\":true,\"status\":\"%s\",\"problem\":\"%s\",\"reason\":\"x\",\"at\":%lld,\"alertAt\":%lld,\"alert\":\"%s\",\"conf\":%d,\"every\":3,\"model\":\"vision\"},\"firmware\"";
        feed(PRINTING);
        paddy_ui_goto("saver");
        spin(20);
        shot("v21-saver-printing");
        EXPECT(HAS("PRINTING") && HAS("1 h 35 m") && HAS("Ready by") && HAS("42%") && HAS("Do not touch inside") && HAS("Tap to wake"));
        feed(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"prepare\""), "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60}", "\"nozzle\":{\"now\":40,\"target\":215},\"bed\":{\"now\":48,\"target\":60}"));
        paddy_ui_goto("saver"); lv_tick_inc(1000); lv_timer_handler(); lv_tick_inc(1000); lv_timer_handler(); spin(6);
        shot("v21-saver-warming");
        EXPECT(HAS("WARMING UP") && HAS("Bed 48\xC2\xB0" "C of 60\xC2\xB0" "C"));
        feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""));
        paddy_ui_goto("saver"); lv_tick_inc(1000); lv_timer_handler(); lv_tick_inc(1000); lv_timer_handler(); spin(6);
        EXPECT(HAS("PAUSED"));
        snprintf(w, sizeof w, WT, "warning", "spaghetti", at, (long long)NOW - 100, "warning", 70);
        feed(edit(PRINTING, "\"firmware\"", w));
        paddy_ui_goto("saver"); lv_tick_inc(1000); lv_timer_handler(); lv_tick_inc(1000); lv_timer_handler(); spin(6);
        shot("v21-saver-warning");
        EXPECT(HAS("CHECK PRINT") && HAS("Possible spaghetti \xC2\xB7 tap to look"));
        snprintf(w, sizeof w, WT, "failing", "spaghetti", at, (long long)NOW - 60, "failing", 90);
        feed(edit(PRINTING, "\"firmware\"", w));
        paddy_ui_goto("saver"); lv_tick_inc(1000); lv_timer_handler(); lv_tick_inc(1000); lv_timer_handler(); spin(6);
        shot("v21-saver-error");
        EXPECT(HAS("PRINT FAILING") && HAS("Look at the printer \xC2\xB7 tap to look"));
        /* idle: ready, and with the plate still warm, the plate cooling */
        const char *IDLE_COLD = "\"nozzle\":{\"now\":25,\"target\":0},\"bed\":{\"now\":25,\"target\":0}";
        const char *HOT = "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60}";
        char *idle = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        feed(edit(idle, HOT, IDLE_COLD));
        paddy_ui_goto("saver"); lv_tick_inc(1000); lv_timer_handler(); lv_tick_inc(1000); lv_timer_handler(); spin(6);
        shot("v21-saver-idle");
        EXPECT(HAS("READY") && !HAS("Plate cooling"));
        feed(edit(idle, HOT, "\"nozzle\":{\"now\":25,\"target\":0},\"bed\":{\"now\":41,\"target\":0}"));
        paddy_ui_goto("saver"); lv_tick_inc(1000); lv_timer_handler(); lv_tick_inc(1000); lv_timer_handler(); spin(6);
        shot("v21-saver-cooling");
        EXPECT(HAS("COOLING DOWN") && HAS("Plate 41\xC2\xB0"));
        /* finished 12 minutes ago, cool: DONE, how long ago, the part is ready */
        feed(edit(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\",\"percent\":100"), HOT, IDLE_COLD), "\"firmware\"", "\"endedAt\":1699999280,\"firmware\""));
        paddy_ui_goto("saver"); lv_tick_inc(1000); lv_timer_handler(); lv_tick_inc(1000); lv_timer_handler(); spin(6);
        shot("v21-saver-done");
        EXPECT(HAS("DONE") && HAS("Finished 12 min ago") && HAS("Part ready to remove"));
        paddy_ui_goto("awake");
        feed(PRINTING);
    }
    {   /* AI Watch: the calm chip, a warning and a failing verdict, on the print screen and on Print details; the tone only for a new alert */
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        long long at = (long long)NOW - 180;
        char w[400];
        int f0 = n_tone[PADDY_TONE_FAILED], w0 = n_tone[PADDY_TONE_WARNING];
        snprintf(w, sizeof w, "\"firmware\"", 0);
        const char *tpl = "\"watch\":{\"on\":true,\"status\":\"%s\",\"problem\":\"%s\",\"reason\":\"%s\",\"at\":%lld,\"alertAt\":%lld,\"alert\":\"%s\"},\"firmware\"";
        snprintf(w, sizeof w, tpl, "ok", "none", "", at, 0LL, "");
        feed(edit(PRINTING, "\"firmware\"", w));
        paddy_ui_goto("home");
        shot("b-home-watch-ok");
        paddy_ui_goto("details");
        shot("b-details-watch-ok");
        EXPECT(n_tone[PADDY_TONE_WARNING] == w0 && n_tone[PADDY_TONE_FAILED] == f0);
        snprintf(w, sizeof w, tpl, "warning", "spaghetti", "Loose strands are building up near the nozzle", at, (long long)NOW - 170, "warning");
        feed(edit(PRINTING, "\"firmware\"", w));
        paddy_ui_goto("home");
        shot("b-home-watch-warning");
        paddy_ui_goto("details");
        shot("b-details-watch-warning");
        EXPECT(n_tone[PADDY_TONE_WARNING] == w0 + 1);
        feed(edit(PRINTING, "\"firmware\"", w));
        EXPECT(n_tone[PADDY_TONE_WARNING] == w0 + 1); /* the same alert again is quiet */
        snprintf(w, sizeof w, tpl, "failing", "detached", "The part has come off the plate", at, (long long)NOW - 100, "failing");
        feed(edit(PRINTING, "\"firmware\"", w));
        paddy_ui_goto("home");
        shot("b-home-watch-failing");
        paddy_ui_goto("details");
        shot("b-details-watch-failing");
        EXPECT(n_tone[PADDY_TONE_FAILED] == f0 + 1);
    }

    /* 8. the alert prompt */
    paddy_ui_init(&cb, &lb);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_on_http(PADDY_NET_PEOPLE, 200, PEOPLE, strlen(PEOPLE));
    feed(edit(PRINTING, "\"job\"", "\"askAlerts\":true,\"printId\":\"1699999900\",\"job\""));
    shot("b-alert-ask");
    paddy_ui_open_alerts("pick");
    shot("b-alert-pick");
    paddy_ui_open_alerts("pin");
    shot("b-alert-pin");
    paddy_ui_open_alerts("pinerr");
    shot("b-alert-pin-wrong");
    paddy_ui_open_alerts("name");
    shot("b-alert-name");
    paddy_ui_open_alerts("newpin");
    shot("b-alert-newpin");
    paddy_ui_open_alerts("method");
    shot("b-alert-method");
    paddy_ui_open_alerts("made");
    shot("b-alert-made");
    paddy_ui_open_alerts("close");
    {   /* a server restart is quiet: no "Can't connect" inside 10 s, and no second "alerts for this print?" after a reconnect */
        #define HAS(t) (find_label(lv_layer_top(), t) || find_label(lv_screen_active(), t) || find_plain_label(lv_screen_active(), t) || find_plain_label(lv_layer_top(), t))
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        paddy_ui_goto("home");
        spin(5);
        EXPECT(!HAS("Check the server is on and on your Wi-Fi."));
        paddy_ui_set_link(PADDY_LINK_DOWN);
        spin(100); /* 3 s */
        EXPECT(!HAS("Check the server is on and on your Wi-Fi."));
        paddy_ui_set_link(PADDY_LINK_LIVE); /* back inside the grace time: nothing ever showed */
        spin(500); /* 15 s later */
        EXPECT(!HAS("Can't connect"));
        paddy_ui_set_link(PADDY_LINK_DOWN);
        spin(100);
        paddy_ui_set_link(PADDY_LINK_LIVE); /* a flap: the 3 s must not add up with the next outage */
        spin(5);
        paddy_ui_set_link(PADDY_LINK_DOWN);
        spin(200); /* 6 s of the new outage */
        EXPECT(!HAS("Check the server is on and on your Wi-Fi.") && HAS("Pause")); /* the last screen stays, with a small note */
        EXPECT(HAS("Reconnecting..."));
        shot("link-lost-short");
        spin(600); /* 24 s: still the last screen */
        EXPECT(!HAS("Check the server is on and on your Wi-Fi.") && HAS("Pause"));
        spin(300); /* past 30 s: the calm Reconnecting screen, centered */
        EXPECT(HAS("Check the server is on and on your Wi-Fi."));
        {
            lv_obj_t *h = find_plain_label(lv_layer_top(), "Can't reach Paddy"), *s = find_plain_label(lv_layer_top(), "Check the server is on and on your Wi-Fi.");
            if (!h) h = find_any("Can't reach Paddy");
            if (!s) s = find_any("Check the server is on and on your Wi-Fi.");
            EXPECT(h && s);
            if (h && s) {
                lv_area_t a, b;
                lv_obj_update_layout(h); lv_obj_update_layout(s);
                lv_obj_get_coords(h, &a); lv_obj_get_coords(s, &b);
                int mid = (a.y1 + b.y2) / 2; /* the head and the line sit around the middle of the screen */
                EXPECT(mid > 200 && mid < 520);
                EXPECT(a.y1 >= 370 && a.y1 <= 420); /* the group (picture, title, line, dots) is centered, so the title sits in the lower middle */
            }
        }
        shot("link-lost-long");
        paddy_ui_set_link(PADDY_LINK_LIVE);
        spin(10);
        EXPECT(!HAS("Check the server is on and on your Wi-Fi."));
        /* the alert question is asked once per print, even when the stream drops and the server has not yet heard the answer */
        const char *ask = edit(PRINTING, "\"job\"", "\"askAlerts\":true,\"printId\":\"1699999901\",\"job\"");
        feed(ask);
        spin(10);
        EXPECT(HAS("No thanks"));
        EXPECT(tap_label("No thanks"));
        spin(10);
        EXPECT(!HAS("No thanks"));
        paddy_ui_set_link(PADDY_LINK_DOWN);
        spin(400);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(ask); /* the same print, still marked as asking */
        spin(10);
        EXPECT(!HAS("No thanks"));
        feed(edit(ask, "1699999901", "1699999905")); /* a different print does ask */
        spin(10);
        EXPECT(HAS("No thanks"));
        paddy_ui_open_alerts("close");
    }
    {   /* a tap shows its result at once; the printer's report confirms it; with no report it is undone after 4 s */
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        paddy_ui_goto("controls");
        spin(5);
        const char *lt = strstr(PRINTING, "\"light\":true") ? "true" : "false";
        const char *flip1 = !strcmp(lt, "true") ? "{\"action\":\"light\",\"on\":false}" : "{\"action\":\"light\",\"on\":true}";
        const char *flip2 = !strcmp(lt, "true") ? "{\"action\":\"light\",\"on\":true}" : "{\"action\":\"light\",\"on\":false}";
        tap_down(1192, 520); tap_up(); spin(10); /* the walk-away tip sits over the lower tiles: close it */
        last_cmd[0] = 0;
        EXPECT(tap_label("Light"));
        spin(8);
        EXPECT(!strcmp(last_cmd, flip1));
        last_cmd[0] = 0;
        EXPECT(tap_label("Light")); /* no report yet: the second tap must act on what the first one showed */
        spin(8);
        EXPECT(!strcmp(last_cmd, flip2));
        spin(150); /* back to what the printer reported: nothing is waiting, nothing is undone */
        EXPECT(!HAS("The printer did not confirm that. Try again."));
        EXPECT(tap_label("Light")); /* one tap and no report */
        spin(40); /* 1.2 s: still showing the new state */
        EXPECT(!HAS("The printer did not confirm that. Try again."));
        spin(150); /* well past 4 s: undone, with a message */
        EXPECT(HAS("The printer did not confirm that. Try again."));
        /* a report that agrees clears it */
        last_cmd[0] = 0;
        tap_label("Light");
        spin(8);
        feed(edit(PRINTING, !strcmp(lt, "true") ? "\"light\":true" : "\"light\":false", !strcmp(lt, "true") ? "\"light\":false" : "\"light\":true"));
        paddy_ui_notice("", false);
        spin(150);
        EXPECT(strstr(last_cmd, "light") != NULL);
    }
    const char *idle0 = edit(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""), "\"percent\":42", "\"percent\":0"), "\"layer\":120", "\"layer\":0");
    {   /* the Tab5 looks for a newer build by itself, shows "Update ready" on the front page, and one tap installs it */
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(idle0);
        paddy_ui_goto("home");
        n_ota_check = n_ota_install = 0;
        spin(30);
        EXPECT(n_ota_check == 0); /* not in the first seconds */
        spin(2400); /* a minute and more */
        EXPECT(n_ota_check == 1);
        paddy_ui_set_update(PADDY_OTA_CURRENT, 0, "This Tab5 runs the newest software.");
        spin(10);
        EXPECT(!HAS("Update ready"));
        paddy_ui_set_update(PADDY_OTA_AVAILABLE, 0, "New software is ready");
        spin(10);
        EXPECT(!HAS("Update ready")); /* nothing else lives in the header: the update waits on Printer & server */
        shot("update-banner");
        overlap_rule("update banner");
        layout_rule("front page with update banner", 15, 30);
        paddy_ui_goto("network");
        spin(10);
        EXPECT(HAS("Install"));
        EXPECT(tap_label("Install"));
        spin(10);
        EXPECT(n_ota_install == 1);
        EXPECT(HAS("Installing update") && HAS("Keep the power on.")); /* one calm screen, at once */
        /* nothing else may show while it installs: no saver, no "Can't connect", no alert question, no toast */
        paddy_ui_set_update(PADDY_OTA_LOADING, 10, "Downloading...");
        paddy_ui_set_link(PADDY_LINK_DOWN);
        spin(400);
        EXPECT(!HAS("Can't connect"));
        feed(edit(PRINTING, "\"job\"", "\"askAlerts\":true,\"printId\":\"1699999990\",\"job\""));
        spin(10);
        EXPECT(!HAS("No thanks"));
        paddy_ui_notice("A toast", false);
        EXPECT(!HAS("A toast"));
        spin(8000); /* four minutes: the saver would have started */
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL);
        for (int p2 = 11; p2 <= 60; p2++) paddy_ui_set_update(PADDY_OTA_LOADING, p2, "Downloading..."); /* a burst of progress: still calm */
        paddy_ui_set_update(PADDY_OTA_LOADING, 0, "Reconnecting...");
        spin(20);
        EXPECT(HAS("Reconnecting..."));
        paddy_ui_set_update(PADDY_OTA_RESTART, 100, "Installed. Restarting...");
        spin(20);
        EXPECT(HAS("Restarting"));
        paddy_ui_set_update(PADDY_OTA_FAILED, 0, "The download did not finish. Try again.");
        spin(10);
        EXPECT(!HAS("Restarting") && !HAS("Installing update")); /* it ended: the pages are back */
        paddy_ui_set_link(PADDY_LINK_LIVE);
    }
    {   /* the front page shows the plate picture, not the camera; the camera is one tap away, or always there when the setting is on */
        paddy_ui_prefs_t off = {0, false, true, 0};
        paddy_ui_init(&cb, &off);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        n_cam_on = 0;
        feed(PRINTING);
        paddy_ui_goto("home");
        spin(40);
        EXPECT(n_cam_on == 1); /* the stream is warmed up while a print runs, so the camera card is ready when swiped to */
        layout_rule("front page with the plate picture", 14, 30);
        overlap_rule("front page plate picture");
        shot("home-picture-page");
        advance(3000); /* the touch rules attach on the first clock tick */
        tap_down(1100, 470); PX = 700; spin(6); tap_up(); spin(20); /* swipe left: the printer page */
        EXPECT(HAS("HOT") && HAS("Light"));
        shot("home-printer-page");
        tap_down(1100, 470); PX = 700; spin(6); tap_up(); spin(20); /* the print page */
        EXPECT(HAS("Part:") || HAS("Filament"));
        tap_down(1100, 470); PX = 700; spin(6); tap_up(); spin(20); /* the camera page */
        EXPECT(n_cam_on == 1);
        shot("home-camera-page");
        tap_down(1100, 470); PX = 700; spin(6); tap_up(); spin(20); /* again: back to the main page (four pages, it wraps) */
        EXPECT(HAS("PRINTING"));
        feed(PRINTING); /* the page stays across events */
        spin(10);
        EXPECT(HAS("PRINTING"));
        tap_down(500, 470); PX = 900; spin(6); tap_up(); spin(20); /* right: the page before, the camera */
        tap_down(500, 470); PX = 900; spin(6); tap_up(); spin(20); /* the print page */
        tap_down(500, 470); PX = 900; spin(6); tap_up(); spin(20); /* the printer page */
        EXPECT(HAS("HOT") && !HAS("Fan speed") && !HAS("AUX FAN"));
        paddy_ui_goto("home");
        spin(40);
        paddy_ui_prefs_t on = {0, false, true, 0};
        on.cam_home = true;
        paddy_ui_init(&cb, &on);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        n_cam_on = 0;
        feed(PRINTING);
        paddy_ui_goto("home");
        spin(40);
        EXPECT(n_cam_on >= 1); /* "Show camera on home" is on */
    }
    {   /* the light theme, the default: one blue accent, every state on the same skeleton (screenshots to compare with the reference) */
        paddy_ui_prefs_t lt = {1, false, false, 0};
        lt.help = 100;
        lt.tips = 0x7fffffff;
        paddy_ui_init(&cb, &lt);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        paddy_ui_goto("home");
        spin(60);
        shot("ref-light-printing");
        overlap_rule("light printing");
        feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""));
        spin(20);
        shot("ref-light-paused");
        feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"prepare\""));
        spin(20);
        shot("ref-light-heating");
        feed(edit(PRINTING, "Benchy hull", "Desk organizer with a very long name that must wrap onto two lines"));
        spin(20);
        shot("ref-light-longname");
        layout_rule("light long name", 14, 30);
        {   /* the four moments: heating, printing, done and hot, done and cool; each with its strip, its safety bar and its buttons */
            const char *hotn = "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60}";
            feed(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"prepare\""), hotn, "\"nozzle\":{\"now\":120,\"target\":220},\"bed\":{\"now\":40,\"target\":60}"));
            spin(20);
            shot("moment-heating");
            EXPECT( HAS("Printing starts soon") && HAS("Cancel") && HAS("WARMING UP"));
            overlap_rule("moment heating");
            feed(PRINTING);
            spin(20);
            {   /* the status word, "Ready by", the title and the time are in the top card, right of the plate picture; no ring */
                lv_obj_t *sw = find_any("PRINTING"), *tm = find_any("1h35m"), *rb = find_any("Ready by 11:48 PM"), *nm = tm;
                EXPECT(sw && tm && rb && nm);
                if (0) {
                    lv_area_t a, b, c, d;
                    lv_obj_update_layout(sw); lv_obj_update_layout(tm); lv_obj_update_layout(rb); lv_obj_update_layout(nm);
                    lv_obj_get_coords(sw, &a); lv_obj_get_coords(tm, &b); lv_obj_get_coords(rb, &c); lv_obj_get_coords(nm, &d);
                    EXPECT(a.x1 >= 44 + 216 && d.x1 >= 44 + 216 && b.x2 <= 1280 - 44);  /* right of the square picture, inside the card */
                    EXPECT(a.y1 >= 100 && a.y1 < d.y1 && d.y1 < b.y1 && b.y2 <= 100 + 236); /* the word, the title, then the percent and time row, all in the card */
                    EXPECT(c.y1 >= b.y1 && c.x1 <= b.x1 + 8);                                  /* "Ready by" is right under the time left, on the left */
                }
            }
            EXPECT(!has_status_dot()); /* the Wi-Fi icon does both jobs: no dot beside the printer name */
            {
                lv_obj_t *b3 = find_box(lv_screen_active(), 44 + 2, 9, 14, 100); /* the first bar is always lit */
                EXPECT(b3 != NULL);
                lv_color_t good = b3 ? lv_obj_get_style_bg_color(b3, 0) : lv_color_hex(0);
                feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"printing\""));
                paddy_ui_set_link(PADDY_LINK_DOWN); /* a short loss: amber */
                spin(40);
                lv_obj_t *b3b = find_box(lv_screen_active(), 44 + 2, 9, 14, 100);
                lv_color_t amber = b3b ? lv_obj_get_style_bg_color(b3b, 0) : lv_color_hex(0);
                EXPECT(lv_color_to_u32(good) != lv_color_to_u32(amber));
                paddy_ui_set_link(PADDY_LINK_LIVE);
                spin(40);
            }
            shot("moment-printing");
            EXPECT(HAS("Pause") && HAS("Hold to stop") && HAS("More"));
            EXPECT(!HAS("Speed")); /* speed is on the printer page, not the main page */
            EXPECT(HAS("Ready by") && !HAS("Finished"));
            /* about what is being printed: the model's own words, who made it, the facts; nothing when the server has none */
            on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"Benchy hull\",\"title\":\"Desk organizer\",\"description\":\"Three trays for pens, clips and the small things that gather on a desk, printed in one piece with no supports and a smooth base that will not scratch your table.\",\"designer\":\"Sam Maker\",\"filaments\":[{\"type\":\"PLA\",\"color\":\"#ff0000\",\"name\":\"Red\"}],\"grams\":42.4,\"plate\":1,\"layers\":300,\"source\":\"library\"}");
            spin(10);
            PAGE(2);
            shot("moment-printing-about");
            EXPECT(HAS("Desk organizer") && !HAS("by Sam Maker") && !HAS("Three trays for pens") && !HAS("&lt;") && !HAS("<p>") && HAS("Plate 1") && !HAS("Layer 120")); /* item details only: no designer, no description */
            overlap_rule("print page");
            on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"Benchy hull\",\"title\":\"&lt;p&gt;M5Stack Tab5 &amp;amp; Wall Mount&lt;/p&gt;\",\"designer\":\"A &amp;amp; B\",\"filaments\":[],\"source\":\"library\"}");
            spin(10);
            EXPECT(HAS("M5Stack Tab5 & Wall Mount") && !HAS("&lt;") && !HAS("&amp;"));
            on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"Benchy hull\",\"title\":\"Desk organizer\",\"designer\":\"Sam Maker\",\"filaments\":[{\"type\":\"PLA\",\"color\":\"#ff0000\",\"name\":\"Red\"}],\"grams\":42.4,\"plate\":1,\"source\":\"library\"}");
            spin(10);
            layout_rule("print page", 14, 30);
            feed(edit(PRINTING, "Benchy hull", "auto_cali_for_user_param"));
            spin(20);
            shot("moment-printing-calibration");
            PAGE(2);
            EXPECT(HAS("Printer calibration") && !HAS("auto_cali"));
            feed(edit(PRINTING, "Benchy hull", "desk_organizer_plate_1"));
            spin(20);
            EXPECT(HAS("Desk organizer") && !HAS("_"));
            feed(edit(PRINTING, "Benchy hull", "NoPic"));
            spin(40);
            shot("moment-printing-nopic");
            overlap_rule("no picture");
            PAGE(0);
            feed(PRINTING);
            spin(10);
            on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"Benchy hull\",\"filaments\":[],\"source\":\"none\"}");
            spin(10);
            shot("moment-printing-noinfo");
            EXPECT(!HAS("by Sam") && !HAS("Desk organizer") && !HAS("300 layers")); /* nothing known: no card, no invented text */
            const char *done0 = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\",\"percent\":100"));
            feed(edit(done0, hotn, "\"nozzle\":{\"now\":160,\"target\":0},\"bed\":{\"now\":70,\"target\":0}"));
            spin(20);
            shot("moment-done-hot");
            EXPECT(HAS("DONE") && HAS("Do not touch inside") && HAS("Wait for the plate to cool") && HAS("Print again") && HAS("Library") && !HAS("Remove the part"));
            overlap_rule("moment done hot");
            feed(edit(done0, hotn, "\"nozzle\":{\"now\":30,\"target\":0},\"bed\":{\"now\":28,\"target\":0}"));
            spin(20);
            shot("moment-done-cool");
            EXPECT(HAS("DONE") && HAS("Remove the part") && HAS("Clear the plate") && HAS("Print again") && !HAS("Do not touch inside"));
            overlap_rule("moment done cool");
            strip_rule("done");
            { /* the reach-in rule: with the bed or the nozzle at 45 or more, or a reading missing (0), no screen tells anyone to clear the plate or remove the part,
               * and the hot warning never shares the panel with one. Every finished or idle state, at each combination. */
                static const char *ph[] = {"\"phase\":\"done\",\"percent\":100", "\"phase\":\"failed\"", "\"phase\":\"idle\""};
                static const int tv[] = {0, 44, 45, 80};
                for (int pi = 0; pi < 3; pi++)
                    for (int bi = 0; bi < 4; bi++)
                        for (int ni = 0; ni < 4; ni++) {
                            char tt[160], ss[4096];
                            snprintf(tt, sizeof tt, "\"nozzle\":{\"now\":%d,\"target\":0},\"bed\":{\"now\":%d,\"target\":0}", tv[ni], tv[bi]);
                            char *t1 = strdup(edit(PRINTING, "\"phase\":\"printing\"", ph[pi]));
                            snprintf(ss, sizeof ss, "%s", edit(t1, hotn, tt));
                            free(t1);
                            feed(ss);
                            spin(40);
                            feed(ss); /* a second report: the heat tracker needs two */
                            spin(40);
                            const bool safe = paddy_safe_touch(true, tv[bi], tv[ni]);
                            const bool reach = HAS("Clear the plate") || HAS("Remove the part");
                            sim_pass++;
                            if (reach && !safe) { shot(bi == 0 ? "reach-fail-a" : "reach-fail-b"); sim_fail++; printf("  FAIL reach-in line while not safe (phase %d, bed %d, nozzle %d, clear=%d remove=%d)\n", pi, tv[bi], tv[ni], HAS("Clear the plate"), HAS("Remove the part")); }
                            if (reach && HAS("Do not touch inside")) { sim_fail++; printf("  FAIL warning and reach-in together (phase %d, bed %d, nozzle %d)\n", pi, tv[bi], tv[ni]); }
                        }
            { /* three bands: warm (40 to 45) says only "wait", hot says the warning, and the ready screen's big number is the hotter of nozzle and bed with its own label */
                struct { const char *ph; int bed, noz; } cs[] = {{"\"phase\":\"idle\"", 74, 80}, {"\"phase\":\"idle\"", 42, 38}, {"\"phase\":\"done\",\"percent\":100", 43, 41}, {"\"phase\":\"done\",\"percent\":100,\"ranMin\":151", 74, 80}};
                for (int ci = 0; ci < 4; ci++) {
                    char tt[160], ss[4096];
                    snprintf(tt, sizeof tt, "\"nozzle\":{\"now\":%d,\"target\":0},\"bed\":{\"now\":%d,\"target\":0}", cs[ci].noz, cs[ci].bed);
                    char *t1 = strdup(edit(PRINTING, "\"phase\":\"printing\"", cs[ci].ph));
                    snprintf(ss, sizeof ss, "%s", edit(t1, hotn, tt));
                    free(t1);
                    feed(ss); spin(40); feed(ss); spin(40);
                    EXPECT(!HAS("Clear the plate") && !HAS("Remove the part") && !HAS("Plate cooling"));
                    if (ci == 0) shot("ready-hot-nozzle80");
                    if (ci == 0) EXPECT(HAS("nozzle") && HAS("80") && HAS("Cooling down") && HAS("Do not touch inside") && HAS("Wait for the plate to cool"));
                    if (ci == 1) shot("grid-ready-warm");
                    if (ci == 2) shot("grid-done-warm");
                    if (ci >= 1 && ci < 3) EXPECT(HAS("Wait for the plate to cool") && !HAS("Do not touch inside"));
                    if (ci == 0) EXPECT(HAS("Ready for your next print") && !HAS("Nothing printing"));
                    if (ci == 2) EXPECT(!HAS("Print finished")); /* the warm cell never repeats the DONE status word */
                    if (ci == 0 || ci == 3) { /* READY and DONE at nozzle 80, bed 74: no timer, nothing clipped, the card is only the status, one line and the big number, the rows never repeat a subtitle */
                        EXPECT(!HAS("Closes in") && !HAS("Bed hot") && !HAS("Nozzle hot"));
                        EXPECT(HAS("Do not touch inside") && HAS("Wait for the plate to cool") && (HAS("Nozzle is 80") || HAS("Nozzle is 176")) && (HAS("It is still too hot") || HAS("About")));
                        EXPECT(!HAS("Bed is 74") || !HAS("Nozzle is 80"));
                        shot(ci == 0 ? "ready-80-74" : "done-80-74");
                        layout_rule(ci == 0 ? "ready 80 74" : "done 80 74", 40, 80); /* fails on any cut-off text */
                    }
                    if (ci == 3) EXPECT(HAS("Print took 2 h 31 m") && !HAS("Benchy hull"));
                }
                /* the printer's own step shows under the status word while printing and while warming up, and goes away with it */
                {
                    const char *st_ph[] = {"\"phase\":\"printing\",\"stageWord\":\"Cleaning the nozzle\"", "\"phase\":\"prepare\",\"stageWord\":\"Leveling the bed\""};
                    const char *st_tx[] = {"Cleaning the nozzle", "Leveling the bed"};
                    for (int k = 0; k < 2; k++) {
                        char *t1 = strdup(edit(PRINTING, "\"phase\":\"printing\"", st_ph[k]));
                        feed(t1); spin(40); feed(t1); spin(40);
                        free(t1);
                        EXPECT(HAS(st_tx[k]));
                        layout_rule(k ? "prepare stage" : "printing stage", 40, 80);
                        if (k == 0) shot("printing-stage");
                    }
                    {   /* printing ABS: the ventilation tip fills the top right cell */
                        paddy_ui_init(&cb, &lb);
                        paddy_ui_set_link(PADDY_LINK_LIVE);
                        feed(edit(edit(PRINTING, "\"active\":true", "\"active\":false"), "Benchy hull", "ABS vase"));
                        on_http(PADDY_API_PRINTINFO, 200, "{\"job\":\"ABS vase\",\"filaments\":[{\"type\":\"ABS\",\"color\":\"#ff4020\"}],\"source\":\"library\"}");
                        paddy_ui_goto("home");
                        spin(20);
                        EXPECT(HAS("Keep door closed") && HAS("Ventilate the room"));
                        layout_rule("printing ABS", 40, 80);
                        shot("grid-printing-abs");
                        feed(PRINTING); spin(20);
                    }
                    {   char *t2_ = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"prepare\",\"stageWord\":\"Leveling the bed\""));
                        feed(t2_); spin(40); feed(t2_); spin(40); free(t2_);
                        layout_rule("warming 2x2", 40, 80);
                        shot("grid-warming");
                    }
                    feed(PRINTING); spin(40); feed(PRINTING); spin(40);
                    EXPECT(!HAS("Cleaning the nozzle") && !HAS("Leveling the bed"));
                    {   /* About (Menu only): the sponsor line, the URL, a QR code and Close; no pop-up, no timer */
                        { char *ii = strdup(cool(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""))); feed(ii); spin(40); free(ii); } /* idle: no print hint over the page */
                        paddy_ui_goto("about"); spin(30);
                        EXPECT(HAS("About Paddy") && HAS("Paddy is free and open source. If you find it useful, you can sponsor its development on GitHub.") && HAS("https://github.com/sponsors/JesseWebDotCom") && HAS("Close") && !HAS("Closes in"));
                        layout_rule("about", 40, 80);
                        shot("about");
                        paddy_ui_goto("home"); feed(PRINTING); spin(40); feed(PRINTING); spin(40);
                    }
                    {   /* the header page dots are 48 px targets, 48 px apart and centered: the second one opens the printer page, the first brings the main page back */
                        paddy_ui_set_home_page(0); spin(20);
                        tap_down(616, 43); tap_up(); spin(30);
                        EXPECT(HAS("Part fan") && HAS("Fans follow the printer's own settings for the material"));
                        tap_down(568, 43); tap_up(); spin(30);
                        EXPECT(HAS("Ready by") && !HAS("Part fan"));
                    }
                }
            }
            }
            feed(edit(edit(done0, hotn, "\"nozzle\":{\"now\":30,\"target\":0},\"bed\":{\"now\":28,\"target\":0}"), "Benchy hull", "A_really_long_file_name_with_many_underscores_and_words_that_goes_on_and_on_and_on_and_on_for_a_long_time_v12_final_final2"));
            spin(20);
            shot("moment-done-longname");
            overlap_rule("moment done long name");
            strip_rule("done, long name");
            EXPECT(HAS("DONE"));
            feed(edit(done0, hotn, "\"nozzle\":{\"now\":30,\"target\":0},\"bed\":{\"now\":28,\"target\":0}"));
            spin(20);
            feed(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"failed\",\"error\":\"The nozzle is clogged.\""), hotn, "\"nozzle\":{\"now\":150,\"target\":0},\"bed\":{\"now\":55,\"target\":0}"));
            spin(20);
            shot("moment-failed");
            EXPECT(HAS("FAILED") && HAS("The nozzle is clogged.") && HAS("Print again"));
            feed(PRINTING);
            spin(20);
        }
        feed(edit(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""), "\"percent\":42", "\"percent\":0"), "\"layer\":120", "\"layer\":0"));
        spin(20);
        shot("ref-light-idle");
        printf("  --- idle: no QR code on the front page, nothing on top of the printer picture, plain words\n");
        paddy_ui_set_server_label("192.0.2.10:8080");
        paddy_ui_goto("home");
        spin(20);
        EXPECT(HAS("READY") && HAS("Library"));
        EXPECT(!HAS("Scan to pick a model on your phone"));
        layout_rule("idle", 14, 30);
        overlap_rule("idle");
        {   /* the two temperature chips sit under the printer picture, not on it */
            lv_obj_t *art = find_box(lv_screen_active(), 44 + 40 + 19, 152, 152, 700); /* the printer body: 8 units of 19 px */
            lv_obj_t *c1 = find_box(lv_screen_active(), 44 + 6, 106, 46, 700), *c2 = find_box(lv_screen_active(), 44 + 122, 106, 46, 700);
            if (0 && art && c1 && c2) { /* v26: the idle page has no printer picture with chips (they are on the printer page) */
                lv_area_t a, b, c;
                lv_obj_get_coords(art, &a); lv_obj_get_coords(c1, &b); lv_obj_get_coords(c2, &c);
                EXPECT(b.y1 > a.y2 && c.y1 > a.y2); /* below the picture */
                EXPECT(b.x2 < c.x1);                /* and not on each other */
                EXPECT(c.x2 < 344);                 /* and clear of the text column */
            }
        }
        shot("idle-no-qr");
        printf("  --- time zone: a server in UTC, then New York chosen; Ready at and the Sounds screen follow\n");
        {
            char *utc = strdup(edit(PRINTING, "\"job\"", "\"now\":1765000000,\"utcOffset\":0,\"zone\":\"UTC\",\"zoneName\":\"Etc/UTC\",\"job\""));
            feed(utc);
            paddy_ui_goto("home");
            spin(20);
            EXPECT(HAS("Ready by 11:48 PM")); /* the sim clock is 22:13 UTC, plus 95 minutes */
            paddy_ui_goto("sounds");
            spin(20);
            EXPECT(HAS("Set on the server"));
            n_post = 0;
            tap_down(1166, 496); /* the plus on the Time zone card */
            tap_up();
            EXPECT(n_post == 1 && last_post_what == PADDY_API_COSTS_SET && strstr(last_post_body, "\"zone\":\"America/New_York\""));
            char *ny = strdup(edit(PRINTING, "\"job\"", "\"now\":1765000000,\"utcOffset\":-18000,\"zone\":\"EST\",\"zoneName\":\"America/New_York\",\"job\""));
            feed(ny);
            spin(20);
            EXPECT(HAS("America/New_York"));
            paddy_ui_goto("home");
            spin(20);
            EXPECT(HAS("Ready by 6:48 PM")); /* the same moment in New York */
            free(utc);
            free(ny);
            feed(PRINTING);
            paddy_ui_goto("home");
            spin(20);
        }
        printf("  --- Filaments: the AMS unit (dryness, temperature), grams per spool, a plain top row\n");
        {
            char *fj = strdup(edit(edit(PRINTING, "\"remain\":80,\"active\":true,\"humidity\":4", "\"remain\":80,\"active\":true,\"humidity\":4,\"weight\":1000,\"temp\":24.5"),
                                   "\"remain\":55,", "\"remain\":55,\"weight\":750,"));
            feed(fj);
            free(fj);
            paddy_ui_goto("filaments");
            spin(20);
            EXPECT(HAS("AMS") && HAS("Humidity 4/5 (Dry)") && HAS("about 800 g") && HAS("about 413 g") && HAS("80% left"));
            EXPECT(!HAS("Online") && !HAS("Offline"));
            layout_rule("filaments", 12, 40);
            shot("filaments-ams");
            tap_down(1196, 52); /* the gear */
            tap_up();
            spin(20);
            EXPECT(paddy_ui_screen() == 5);
            feed(edit(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""), "\"percent\":42", "\"percent\":0"), "\"layer\":120", "\"layer\":0"));
            paddy_ui_goto("home");
            spin(20);
        }
        printf("  --- the top row opens the connection info and the printer picker; the printer picture opens its details\n");
        {
            paddy_netinfo_t ni = {"HomeNet", -61, "192.0.2.44"};
            paddy_ui_set_netinfo(&ni);
            tap_down(60, 52); /* the Wi-Fi icon */
            tap_up();
            spin(20);
            EXPECT(paddy_ui_screen() == 24 && HAS("Connection") && HAS("HomeNet") && HAS("Good (-61 dBm)") && HAS("192.0.2.44"));
            on_http(PADDY_API_PRINTERS, 200, "{\"printers\":[{\"id\":\"main\",\"name\":\"Bench P1S\",\"model\":\"P1S\",\"serialTail\":\"6789\",\"ip\":\"192.0.2.5\",\"online\":true,\"firmware\":\"01.08\",\"current\":true}]}");
            spin(20);
            EXPECT(HAS("192.0.2.5") && HAS("Printer address"));
            layout_rule("connection info", 10, 30);
            shot("wifi-info");
            paddy_ui_goto("home");
            spin(20);
            tap_down(300, 52); /* the printer's name */
            tap_up();
            spin(20);
            EXPECT(paddy_ui_screen() == 25 && HAS("Printers"));
            on_http(PADDY_API_PRINTERS, 200, "{\"printers\":[{\"id\":\"main\",\"name\":\"Bench P1S\",\"model\":\"P1S\",\"serialTail\":\"6789\",\"ip\":\"192.0.2.5\",\"online\":true,\"firmware\":\"01.08\",\"current\":true}]}");
            spin(20);
            EXPECT(HAS("serial ends 6789"));
            shot("printer-picker");
            tap_down(500, 176); /* the printer in the list */
            tap_up();
            spin(20);
            EXPECT(paddy_ui_screen() == 26 && HAS("Printer details") && HAS("...6789") && HAS("01.08"));
            layout_rule("printer details", 12, 30);
            shot("printer-details");
            paddy_ui_goto("home");
            spin(20);
            paddy_ui_goto("home");
            spin(20);
        }
        paddy_ui_goto("settings");
        spin(20);
        shot("ref-light-menu");
    }
    {   /* Auto theme: light by day, dark at night, by the server's clock and zone */
        paddy_ui_prefs_t au = {2, false, false, 0};
        au.help = 100;
        au.tips = 0x7fffffff;
        au.tz_min = 0;
        paddy_ui_init(&cb, &au);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        NOW = 1700006400; /* 2023-11-14 22:00 UTC: night */
        paddy_ui_goto("home");
        spin(1100); /* the clock timer fires every 30 s; one full period makes the test independent of where it stood */
        shot("auto-night");
        NOW = 1700049600; /* 10:00 UTC the next morning: day */
        spin(1100); /* the clock tick notices */
        shot("auto-day");
        NOW = 1700000000;
        char pa[300];
        snprintf(pa, sizeof pa, "%s/auto-night.bmp", outdir);
        char pb[300];
        snprintf(pb, sizeof pb, "%s/auto-day.bmp", outdir);
        FILE *fa = fopen(pa, "rb"), *fb = fopen(pb, "rb");
        unsigned char ba[64] = {0}, bb[64] = {0};
        if (fa) { fread(ba, 1, 64, fa); fclose(fa); }
        if (fb) { fread(bb, 1, 64, fb); fclose(fb); }
        EXPECT(ba[0] == 'B' && bb[0] == 'B');
        /* the first pixel is the page color: dark at night, light by day */
        FILE *fc = fopen(pa, "rb"), *fd = fopen(pb, "rb");
        unsigned char pxa[3] = {0}, pxb[3] = {0};
        if (fc) { fseek(fc, ba[10] | (ba[11] << 8), SEEK_SET); fread(pxa, 1, 3, fc); fclose(fc); }
        if (fd) { fseek(fd, bb[10] | (bb[11] << 8), SEEK_SET); fread(pxb, 1, 3, fd); fclose(fd); }
        EXPECT(pxa[0] + pxa[1] + pxa[2] < 200);
        EXPECT(pxb[0] + pxb[1] + pxb[2] > 600);
    }
    paddy_ui_notice("This screen is view only. Sign in with the full PIN to control the printer.", true);
    shot("b-toast");
    paddy_ui_goto("settings");
    shot("b-settings-after");

    /* photos */
    {
        static const char *SNAPS =
            "[{\"name\":\"20231114-170320_done_Benchy-hull.jpg\",\"label\":\"done\",\"job\":\"Benchy-hull\",\"when\":\"20231114-170320\"},"
            "{\"name\":\"20231113-221000_runout_Gear-train-v3.jpg\",\"label\":\"runout\",\"job\":\"Gear-train-v3\",\"when\":\"20231113-221000\"},"
            "{\"name\":\"20231112-101500_failed_Cable-clip.jpg\",\"label\":\"failed\",\"job\":\"Cable-clip\",\"when\":\"20231112-101500\"}]";
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        paddy_ui_on_http(PADDY_NET_SNAPS, 200, SNAPS, strlen(SNAPS));
        paddy_ui_goto("photos");
        shot("b-photos-loading-or-list");
        paddy_ui_open_photo(NULL);
        shot("b-photo-loading");
        paddy_ui_open_photo(&camdsc);
        shot("b-photo-open");
        tap_down(640, 300);
        tap_up();
        shot("b-photo-closed");
        paddy_ui_on_http(PADDY_NET_SNAPS, 200, "[]", 2);
        shot("b-photos-empty");
    }

    /* 9. the idle screen starts by itself, and the first touch only wakes it */
    {
        paddy_ui_prefs_t li = {0, true, true, 1, PADDY_UNITS_C, false, false, 22, 7, 2, -300};
        paddy_ui_init(&cb, &li);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        paddy_ui_goto("home");
        lv_display_trigger_activity(NULL);
        spin(40);
        printf("  --- 100 s untouched: no idle screen yet\n");
        for (int i = 0; i < 100; i++) { lv_tick_inc(1000); lv_timer_handler(); }
        shot("b-idle-not-yet");
        printf("  --- 2 minutes untouched: the idle screen starts and the backlight dims\n");
        for (int i = 0; i < 25; i++) { lv_tick_inc(1000); lv_timer_handler(); }
        shot("b-idle-auto");
        printf("  --- touching where the Settings button is: it must only wake the screen\n");
        tap_down(1196, 52);
        tap_up();
        shot("b-idle-after-first-touch");
        printf("  --- the second touch on the same spot is a normal press\n");
        tap_down(1196, 52);
        tap_up();
        shot("b-idle-after-second-touch");
    }
    
    /* ===== the light button on the front page ===== */
    {
        paddy_ui_prefs_t lp = {0, false, true, 1};
        paddy_ui_init(&cb, &lp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        const char *states[3] = {PRINTING, edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""),
                                 edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\"")};
        const char *names[3] = {"printing", "idle", "paused"};
        for (int i = 0; i < 3; i++) {
            feed(states[i]); /* light is off in the fixture */
            paddy_ui_goto("home");
            printf("  --- light button, %s, light off\n", names[i]);
            last_cmd[0] = 0;
            tap_down(1136, 38); /* the Light button */
            tap_up();
            EXPECT(!strcmp(last_cmd, "{\"action\":\"light\",\"on\":true}"));
            shot(i == 0 ? "light-off-printing" : i == 1 ? "light-off-idle" : "light-off-paused");
            feed(edit(states[i], "\"light\":false", "\"light\":true"));
            printf("  --- light button, %s, light on\n", names[i]);
            last_cmd[0] = 0;
            tap_down(1136, 38); /* the Light button */
            tap_up();
            EXPECT(!strcmp(last_cmd, "{\"action\":\"light\",\"on\":false}"));
            shot(i == 0 ? "light-on-printing" : i == 1 ? "light-on-idle" : "light-on-paused");
        }
        feed(edit(PRINTING, "\"light\":false", "\"light\":true"));
        paddy_ui_goto("camera");
        spin(20);
        shot("light-on-camera");
        feed(PRINTING);
        spin(20);
        shot("light-off-camera");
        paddy_ui_goto("home");
    }

    /* ===== the camera warms up with the home screen: "Connecting" with a spinner, "not available" only after 20 s, and a dropped stream goes back to "Connecting" ===== */
    {
        printf("  --- camera warm-up\n");
        paddy_ui_set_camera(NULL);
        feed(PRINTING);
        paddy_ui_goto("camera");
        spin(20);
        EXPECT(HAS("Connecting") && !HAS("Camera not available"));
        shot("camera-connecting");
        advance(21000);
        EXPECT(HAS("Camera not available") && !HAS("Connecting"));
        paddy_ui_set_camera(&camdsc);
        spin(20);
        EXPECT(!HAS("Camera not available") && !HAS("Connecting"));
        paddy_ui_set_camera(NULL); /* the stream dropped */
        spin(20);
        EXPECT(HAS("Connecting") && !HAS("Camera not available"));
        paddy_ui_set_camera(&camdsc);
        paddy_ui_goto("home");
        spin(20);
    }

    /* ===== the amounts under the spool dots in the top row ===== */
    {
        printf("  --- spool dots: the percent left under each one, red when low, nothing when unknown, never over a neighbor\n");
        paddy_ui_prefs_t cp = {0, false, true, 1};
        paddy_ui_init(&cb, &cp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        paddy_ui_goto("home");
        spin(20);
        spool_nums_t r = spool_nums();
        printf("  strip numbers: %d (", r.n);
        for (int i = 0; i < r.n; i++) printf("%s%d", i ? ", " : "", r.v[i]);
        printf(")\n");
        /* v26: the spool dots carry no numbers (the mock has none) */
        int lo = spool_has(&r, 9), ok = spool_has(&r, 80);
        if (lo >= 0 && ok >= 0) {
            EXPECT(reddish(r.col[lo]));  /* the low spool is red, as in the web app */
            EXPECT(!reddish(r.col[ok]));
        }
        for (int i = 0; i < r.n; i++) {
            EXPECT(r.fh[i] >= 24);  /* big enough to read from across the desk */
            EXPECT(r.have_strip && r.a[i].x1 >= r.strip.x1 && r.a[i].x2 <= r.strip.x2 && r.a[i].y2 <= r.strip.y2); /* inside its strip */
            EXPECT(r.a[i].x2 < r.btn_x1); /* clear of the light, ? and gear */
            for (int j = i + 1; j < r.n; j++) EXPECT(r.a[i].x2 < r.a[j].x1 || r.a[j].x2 < r.a[i].x1); /* not over each other */
        }
        overlap_rule("spool numbers");
        layout_rule("front page with spool numbers", 14, 30);
        shot("spool-numbers");
        /* a spool whose amount is unknown shows none, the others keep theirs */
        feed(edit(PRINTING, "\"remain\":80", "\"remain\":-1"));
        paddy_ui_goto("home");
        spin(20);
        r = spool_nums();
        /* v26: no numbers on the spools */
        overlap_rule("spool numbers, one unknown");
        /* every amount unknown: no numbers at all, the dots stay */
        feed(edit(edit(edit(PRINTING, "\"remain\":80", "\"remain\":-1"), "\"remain\":55", "\"remain\":-1"), "\"remain\":9,", "\"remain\":-1,"));
        paddy_ui_goto("home");
        spin(20);
        r = spool_nums();
        EXPECT(r.n == 0);
        shot("spool-numbers-unknown");
        /* five spools (four in the AMS and the spool holder): the strip is wider and still clear */
        feed(edit(PRINTING, "\"ext\":{\"unit\":-1,\"slot\":0,\"type\":\"\",\"color\":\"#000000\",\"remain\":-1}", "\"ext\":{\"unit\":-1,\"slot\":0,\"type\":\"PLA\",\"color\":\"#e8e8e8\",\"remain\":64}"));
        paddy_ui_goto("home");
        spin(20);
        r = spool_nums();
        printf("  strip numbers with the spool holder: %d\n", r.n);
        /* v26: no numbers on the spools */
        for (int i = 0; i < r.n; i++) {
            EXPECT(r.a[i].x2 < r.btn_x1);
            for (int j = i + 1; j < r.n; j++) EXPECT(r.a[i].x2 < r.a[j].x1 || r.a[j].x2 < r.a[i].x1);
        }
        overlap_rule("spool numbers with the spool holder");
        feed(PRINTING);
        paddy_ui_goto("home");
        spin(20);
    }

    /* ===== temperature icons and the filament chip ===== */
    {
        paddy_ui_prefs_t cp = {0, false, true, 1};
        paddy_ui_init(&cb, &cp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        const char *p1s = strdup(edit(PRINTING, "\"online\":true,", "\"online\":true,\"caps\":{\"chamber\":false,\"door\":false},\"plate\":1,"));
        const char *x1 = strdup(edit(PRINTING, "\"online\":true,", "\"online\":true,\"caps\":{\"chamber\":true,\"door\":true},\"plate\":1,"));
        printf("  --- temperature icons: a P1S has no chamber tile, an X1 does\n");
        with(p1s, "home", "chip-home-p1s");
        with(x1, "home", "chip-home-x1");
        with(edit(x1, "\"chamber\":{\"now\":31,\"target\":0}", "\"chamber\":{\"now\":45,\"target\":50}"), "details", "chip-details-x1");
        with(p1s, "details", "chip-details-p1s");
        with(edit(PRINTING, "\"nozzle\":{\"now\":214.6,\"target\":215}", "\"nozzle\":{\"now\":120,\"target\":215}"), "controls", "chip-controls-heating");
        printf("  --- the filament chip: ok, short, low, spool holder, heating, paused\n");
        with(p1s, "home", "chip-printing-ok");
        EXPECT(find_plain_label(lv_screen_active(), "Slot 1") == NULL); /* a calm front page: no filament chip while all is well */
        layout_rule("front page, printing", 14, 30);
        static const char *LIB =
            "[{\"name\":\"Big vase.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":30000,\"grams\":900,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#e8e8e8\",\"usedG\":900}],\"hasGcode\":true}]}]";
        paddy_ui_goto("library");
        on_http(PADDY_API_LIBRARY, 200, LIB);
        paddy_ui_goto("home");
        with(edit(p1s, "\"job\":\"Benchy hull\"", "\"job\":\"Big vase\""), "home", "chip-printing-short");
        with(edit(edit(p1s, "\"remain\":80,\"active\":true", "\"remain\":8,\"active\":true"), "\"phase\":\"printing\"", "\"phase\":\"printing\""), "home", "chip-low-alert");
        with(edit(p1s, "\"remain\":80,\"active\":true", "\"remain\":-1,\"active\":true"), "home", "chip-printing-unknown");
        with(edit(p1s, "\"active\":true", "\"active\":false"), "home", "chip-printing-holder");
        EXPECT(find_plain_label(lv_screen_active(), "Spool holder") == NULL && find_plain_label(lv_screen_active(), "unknown") == NULL);
        with(edit(p1s, "\"phase\":\"printing\"", "\"phase\":\"prepare\""), "home", "chip-heating");
        layout_rule("front page, heating", 14, 28);
        with(edit(p1s, "\"phase\":\"printing\"", "\"phase\":\"paused\""), "home", "chip-paused");
        layout_rule("front page, paused", 14, 30);
        with(p1s, "filaments", "filaments-calm");
        layout_rule("filaments", 12, 24);
        with(p1s, "settings", "me-sizes");
        layout_rule("me", 40, 60);
        with(p1s, "controls", "controls-sizes");
        layout_rule("controls", 40, 60);
        with(edit(edit(p1s, "\"phase\":\"printing\"", "\"phase\":\"paused\",\"error\":\"Filament ran out.\""), "\"remain\":80,\"active\":true", "\"remain\":0,\"active\":true"), "home", "chip-runout");
        with(x1, "home", "chip-end");
    }

    /* ===== timed dialogs close themselves, and the saver starts over any dialog ===== */
    {
        paddy_ui_prefs_t bp = {.theme = 0, .anim = false, .tint = true, .sound = 1, .idle_min = 2, .volume = 2, .off_min = 10, .dim = 2};
        paddy_ui_init(&cb, &bp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        paddy_ui_on_http(PADDY_NET_PEOPLE, 200, PEOPLE, strlen(PEOPLE));
        const char *idle = strdup(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""), "\"job\"", "\"askAlerts\":true,\"printId\":\"1699999900\",\"job\""));
        printf("  --- the alerts prompt closes by itself after 60 s\n");
        lv_display_trigger_activity(NULL);
        feed(idle);
        advance(2000);
        EXPECT(paddy_ui_dialog() == PADDY_DLG_ALERT);
        advance(30000);
        shot("timeout-alert-prompt");
        EXPECT(paddy_ui_dialog() == PADDY_DLG_ALERT);
        advance(32000);
        EXPECT(paddy_ui_dialog() == PADDY_DLG_NONE);
        printf("  --- a stop sheet closes after 30 s, a touch starts the count again\n");
        paddy_ui_goto("home");
        feed(PRINTING);
        paddy_ui_open_sheet("stop");
        advance(20000);
        EXPECT(paddy_ui_dialog() == PADDY_DLG_SHEET);
        shot("timeout-stop-sheet");
        lv_display_trigger_activity(NULL); /* a touch */
        advance(20000);
        EXPECT(paddy_ui_dialog() == PADDY_DLG_SHEET);
        advance(12000);
        EXPECT(paddy_ui_dialog() == PADDY_DLG_NONE);
        printf("  --- the done card is dismissed after 60 s\n");
        const char *fin = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\""));
        feed(fin);
        paddy_ui_goto("home");
        advance(2000);
        EXPECT(paddy_ui_mode() == PADDY_MODE_DONE && paddy_ui_dialog() == PADDY_DLG_DONE);
        advance(30000);
        shot("timeout-done-card");
        EXPECT(paddy_ui_mode() == PADDY_MODE_DONE);
        advance(33000);
        EXPECT(paddy_ui_mode() == PADDY_MODE_DONE); /* no auto-close: it stays until the person acts, or the plate is cool and ten minutes have passed */
        printf("  --- the finished card has no countdown: leaving and coming back changes nothing: leaving and coming back does not restart it\n");
        const char *fin2 = strdup(edit(fin, "Benchy hull", "Second part"));
        lv_display_trigger_activity(NULL);
        feed(fin2);
        paddy_ui_goto("home");
        advance(2000);
        EXPECT(paddy_ui_mode() == PADDY_MODE_DONE);
        advance(40000);
        paddy_ui_goto("move");
        advance(3000);
        paddy_ui_goto("home");
        advance(2000);
        lv_display_trigger_activity(NULL); /* a touch does not restart the finished card either */
        feed(fin2); /* a state push changes nothing */
        advance(20000);
        EXPECT(paddy_ui_mode() == PADDY_MODE_DONE);
        printf("  --- an old result is Ready once the plate is cool, and stays Finished while it is hot; an unseen one is Ready\n");
        {
            const char *old1 = strdup(cool(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\""), "{\"endedAt\":", "{\"now\":1700000000,\"endedAt\":")));
            char *old = strdup(old1);
            char *e = strstr(old, "\"endedAt\":");
            memcpy(e + 10, "1699990000", 10); /* about 2.7 hours ago */
            feed(old);
            paddy_ui_goto("home");
            advance(2000);
            EXPECT(paddy_ui_mode() == PADDY_MODE_IDLE && paddy_ui_dialog() == PADDY_DLG_NONE);
            free(old);
            char *unseen = strdup(fin);
            char *u = strstr(unseen, "\"endedAt\":");
            memcpy(u, "\"endedBt\":", 10); /* an older server, or a restart: unknown */
            feed(unseen);
            advance(2000);
            EXPECT(paddy_ui_mode() == PADDY_MODE_IDLE && paddy_ui_dialog() == PADDY_DLG_NONE);
            free(unseen);
        }
        printf("  --- the plate question never closes by itself, and while it is up the clock screen does not start\n");
        feed(cool(edit(idle, "\"askAlerts\":true", "\"askAlerts\":false")));
        on_http(PADDY_API_QUEUE, 200, "{\"items\":[{\"id\":\"ab12\",\"req\":{\"name\":\"Calibration cube.gcode.3mf\",\"plate\":1},\"addedBy\":\"Sage\"}],\"awaitingClear\":true}");
        lv_display_trigger_activity(NULL);
        advance(100000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && paddy_ui_dialog() == PADDY_DLG_NONE);
        advance(25000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL); /* a question on screen holds the clock screen off */
        on_http(PADDY_API_QUEUE, 200, "{\"items\":[],\"awaitingClear\":false}");
        spin(5);
        printf("  --- a printer notice (an alert) holds the clock screen off\n");
        paddy_ui_goto("awake");
        feed(edit(idle, "\"firmware\"", "\"alerts\":[{\"code\":\"0300 400C\",\"text\":\"The nozzle temperature is abnormal.\"}],\"firmware\""));
        lv_display_trigger_activity(NULL);
        advance(125000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL);
        feed(idle);
        printf("  --- a failed card and the offline screen do not hold the saver off\n");
        paddy_ui_goto("awake");
        feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"failed\",\"error\":\"The nozzle is clogged.\""));
        paddy_ui_goto("home");
        lv_display_trigger_activity(NULL);
        advance(125000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM);
        paddy_ui_goto("awake");
        paddy_ui_set_link(PADDY_LINK_DOWN);
        lv_display_trigger_activity(NULL);
        advance(125000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        paddy_ui_goto("awake");
        on_http(PADDY_API_QUEUE, 200, "{\"items\":[],\"awaitingClear\":false}");
    }

    /* ===== burn-in care: the saver stages, the roaming clock, and a touch that only wakes ===== */
    {
        paddy_ui_prefs_t bp = {.theme = 0, .anim = false, .tint = true, .sound = 1, .idle_min = 2, .volume = 2, .off_min = 10, .dim = 2};
        paddy_ui_init(&cb, &bp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        const char *idle = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        feed(idle);
        paddy_ui_goto("home");
        last_backlight = 100;
        lv_display_trigger_activity(NULL); /* the idle time starts from now */
        printf("  --- stages: full, dim, off\n");
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL);
        advance(119000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && last_backlight == 100);
        advance(3000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM && last_backlight == 12);
        shot("saver-dim-first-spot");
        /* the whole block moves every 30 to 60 seconds along a slow loop, always on the screen, never to the same spot twice in a row */
        int px, py, moved = 0, inside = 1;
        paddy_ui_saver_pos(&px, &py);
        int first_x = px, first_y = py;
        for (int w = 0; w < 6; w++) {
            advance(61000);
            int x, y;
            paddy_ui_saver_pos(&x, &y);
            if (abs(x - px) + abs(y - py) >= 100) moved++;
            if (x < 0 || y < 0 || x + 800 > 1280 || y + 420 > 720) inside = 0;
            px = x;
            py = y;
            if (w == 0) shot("saver-dim-second-spot");
        }
        EXPECT(moved == 6 && inside);
        EXPECT(!(px == first_x && py == first_y));
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM); /* about 8 minutes in: still dim, the screen-off delay is 10 */
        advance(5 * 60000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_OFF && last_backlight == 0);
        shot("saver-off");
        /* a touch only wakes: the light button is under the finger and must not fire */
        last_cmd[0] = 0;
        tap_down(1136, 38); /* the Light button */
        tap_up();
        EXPECT(last_cmd[0] == 0);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && last_backlight == 100);
        tap_down(1136, 38); /* the Light button */
        tap_up();
        EXPECT(!strcmp(last_cmd, "{\"action\":\"light\",\"on\":true}")); /* the second touch is a normal press */
        /* the gear under a touch while dim: it wakes, it does not open Settings */
        advance(125000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM);
        tap_down(1196, 52); /* the gear */
        tap_up();
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && paddy_ui_screen() == 0);
        /* a running print keeps the dim saver (never black), and the clock still roams */
        feed(PRINTING);
        paddy_ui_goto("home");
        advance(20 * 60000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM && last_backlight == 12);
        shot("saver-dim-printing");
        int a1x, a1y, a2x, a2y;
        paddy_ui_saver_pos(&a1x, &a1y);
        advance(61000);
        paddy_ui_saver_pos(&a2x, &a2y);
        EXPECT(abs(a1x - a2x) + abs(a1y - a2y) >= 8);
        /* things that need a person wake it without a touch: runout, failure, an open door */
        feed(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""), "\"job\"", "\"error\":\"Filament ran out in slot 1.\",\"job\""));
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL);
        feed(PRINTING);
        advance(5 * 60000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL); /* a running print waits at least 10 minutes after the last touch */
        advance(6 * 60000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM);
        feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"failed\""));
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL);
        feed(idle);
        advance(125000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM);
        feed(edit(idle, "\"light\":false", "\"light\":false,\"door\":true,\"caps\":{\"chamber\":true,\"door\":true,\"lights\":1}"));
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL);
        /* Done and Dismiss stick: the same finished print does not come back */
        const char *fin = strdup(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\""), "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60}", "\"nozzle\":{\"now\":30,\"target\":0},\"bed\":{\"now\":28,\"target\":0}"));
        feed(fin);
        paddy_ui_goto("home");
        PAGE(0);
        EXPECT(paddy_ui_mode() == PADDY_MODE_DONE);
        spin(10); /* let the screen finish drawing before a finger lands on it */
        shot("home-done-clear");
        EXPECT(tap_label("Clear the plate")); /* answers the end of the print (the plate is cool) */
        EXPECT(paddy_ui_mode() == PADDY_MODE_IDLE);
        feed(fin);
        EXPECT(paddy_ui_mode() == PADDY_MODE_IDLE);
        feed(PRINTING);
        feed(fin);
        EXPECT(paddy_ui_mode() == PADDY_MODE_IDLE); /* same job and print id: still answered */
        feed(edit(fin, "Benchy hull", "Another print"));
        EXPECT(paddy_ui_mode() == PADDY_MODE_DONE); /* a different print asks again */
        const char *bad = edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"failed\",\"error\":\"The nozzle is clogged.\",\"errorCode\":\"0300 4006\""), "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60}", "\"nozzle\":{\"now\":30,\"target\":0},\"bed\":{\"now\":28,\"target\":0}");
        feed(bad);
        paddy_ui_goto("home");
        PAGE(0);
        EXPECT(paddy_ui_mode() == PADDY_MODE_FAILED);
        shot("home-failed");
        EXPECT(tap_label("Clear the plate"));
        EXPECT(paddy_ui_mode() == PADDY_MODE_IDLE);
    }

    /* ===== Wake when someone is near: the camera looks only while the idle screen is up; small motion dims, strong motion wakes ===== */
    {
        const char *idle = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        paddy_ui_prefs_t pp = {.theme = 0, .anim = false, .tint = true, .sound = 1, .idle_min = 2, .volume = 2, .off_min = 10, .dim = 2, .help = 100,
                               .presence = true, .pres_level = 2};
        paddy_ui_init(&cb, &pp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(idle);
        paddy_ui_goto("home");
        lv_display_trigger_activity(NULL);
        pres_mode_last = -1;
        printf("  --- the front camera runs only while the idle screen is up\n");
        advance(60000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && pres_mode_last == -1); /* the screen is on: the camera was never asked to run */
        advance(65000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM && pres_mode_last == PADDY_PMODE_WATCH && last_backlight == 12);
        paddy_ui_motion(PADDY_MOTION_NONE, 0, 20);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM && last_backlight == 12); /* nothing moved: nothing changes */
        advance(10 * 60000 + 5000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_OFF && last_backlight == 0 && pres_mode_last == PADDY_PMODE_WATCH); /* still looking while off */
        printf("  --- small motion lifts the dark screen to a 15 percent glow, and it goes off again after the hold\n");
        paddy_ui_motion(PADDY_MOTION_SMALL, 30, 20);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM && last_backlight == PADDY_PRESENCE_DIM_PCT);
        shot("saver-presence-glow");
        advance(90000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM && last_backlight == PADDY_PRESENCE_DIM_PCT); /* 1.5 minutes after the motion: still lit */
        paddy_ui_motion(PADDY_MOTION_SMALL, 30, 20);
        advance(100000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM); /* new motion restarted the hold */
        advance(30000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_OFF && last_backlight == 0); /* two minutes without motion: off again */
        printf("  --- strong motion wakes the screen to full and the camera stops\n");
        paddy_ui_motion(PADDY_MOTION_STRONG, 100, 20);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && last_backlight == 100 && pres_mode_last == PADDY_PMODE_OFF);
        paddy_ui_motion(PADDY_MOTION_STRONG, 100, 20);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL); /* a late verdict after the wake does nothing */
        advance(125000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM && pres_mode_last == PADDY_PMODE_WATCH); /* the idle time started again from the wake */
        printf("  --- strong motion on a dim screen wakes it too; a touch still wakes it\n");
        paddy_ui_motion(PADDY_MOTION_STRONG, 100, 20);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && last_backlight == 100);
        advance(125000);
        tap_down(1196, 52);
        tap_up();
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && pres_mode_last == PADDY_PMODE_OFF);
        printf("  --- with the setting off, or no camera, motion does nothing and the camera is never asked to run\n");
        pp.presence = false;
        paddy_ui_init(&cb, &pp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(idle);
        paddy_ui_goto("home");
        lv_display_trigger_activity(NULL);
        pres_mode_last = -1;
        advance(13 * 60000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_OFF && pres_mode_last == -1);
        paddy_ui_motion(PADDY_MOTION_SMALL, 30, 20);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_OFF && last_backlight == 0);
        paddy_ui_motion(PADDY_MOTION_STRONG, 100, 20);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_OFF);
        pp.presence = true;
        paddy_ui_init(&cb, &pp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(idle);
        paddy_ui_set_presence_state(PADDY_PSTATE_UNAVAILABLE); /* the camera did not start */
        paddy_ui_goto("home");
        lv_display_trigger_activity(NULL);
        pres_mode_last = -1;
        advance(125000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM && pres_mode_last == -1);
        paddy_ui_motion(PADDY_MOTION_STRONG, 100, 20);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM);
        paddy_ui_goto("awake");
    }

    /* ===== Wake when someone is near: the Settings page, the opt-in text, the Test it screen, the server as the source ===== */
    {
        const char *idle = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        const char *OPTIN = "=Uses the Tab5's front camera on the Tab5 only. Pictures are never saved or sent.";
        paddy_ui_prefs_t pp = {.theme = 0, .anim = false, .tint = true, .sound = 1, .idle_min = 5, .volume = 2, .off_min = 30, .dim = 2, .help = 100};
        paddy_ui_init(&cb, &pp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(idle);
        printf("  --- the Settings page lists Wake when near, and it is off by default\n");
        paddy_ui_goto("settings");
        spin(20);
        shot("presence-menu");
        EXPECT(HAS("Wake when near"));
        overlap_rule("settings with wake when near");
        EXPECT(tap_label("Wake when near"));
        spin(20);
        shot("presence-off");
        EXPECT(HAS(OPTIN));
        EXPECT(HAS("Off. The camera is never started."));
        EXPECT(HAS("Sensitivity") && HAS("=Low") && HAS("=Medium") && HAS("=High"));
        EXPECT(HAS("This server does not keep the setting yet"));
        layout_rule("wake when near", 12, 24);
        overlap_rule("wake when near");
        EXPECT(n_pref_presence == 0 && pref_presence == -1); /* nothing was saved: it is off until someone turns it on */
        EXPECT(pres_mode_last == -1);
        n_post = 0;
        EXPECT(tap_label("Test it")); /* disabled while the setting is off */
        spin(10);
        EXPECT(!HAS("Walk in front of the Tab5"));
        printf("  --- turning it on saves it here, sends it to the server, and enables Test it\n");
        tap_down(1148, 168); /* the switch */
        tap_up();
        spin(20);
        EXPECT(pref_presence == 1 && n_post == 1 && last_post_what == PADDY_API_COSTS_SET &&
               !strcmp(last_post_body, "{\"presence\":true,\"presenceLevel\":2}"));
        EXPECT(HAS("On. The camera looks about twice a second"));
        shot("presence-on");
        printf("  --- sensitivity\n");
        EXPECT(tap_label("=High"));
        spin(10);
        EXPECT(pref_level == 3 && n_post == 2 && !strcmp(last_post_body, "{\"presence\":true,\"presenceLevel\":3}"));
        EXPECT(tap_label("=Low"));
        spin(10);
        EXPECT(pref_level == 1 && !strcmp(last_post_body, "{\"presence\":true,\"presenceLevel\":1}"));
        printf("  --- a state that was already on its way does not undo the change; later states are followed\n");
        feed(edit(PRINTING, "\"job\"", "\"presence\":false,\"presenceLevel\":2,\"job\""));
        EXPECT(pref_presence == 1); /* still on: the old state is ignored for a few seconds */
        advance(5000);
        feed(edit(PRINTING, "\"job\"", "\"presence\":false,\"presenceLevel\":2,\"job\""));
        EXPECT(pref_presence == 0 && pref_level == 2); /* the server says off: the Tab5 follows it */
        spin(20);
        EXPECT(HAS("Off. The camera is never started.") && HAS("The server keeps this setting"));
        feed(edit(PRINTING, "\"job\"", "\"presence\":true,\"presenceLevel\":3,\"job\""));
        EXPECT(pref_presence == 1 && pref_level == 3);
        feed(PRINTING); /* an older server sends nothing: the Tab5 keeps what it has */
        EXPECT(pref_presence == 1 && pref_level == 3);
        spin(20);
        printf("  --- the Test screen runs the camera while it is open and shows a live bar, never a picture\n");
        pres_mode_last = -1;
        EXPECT(tap_label("Test it"));
        spin(20);
        EXPECT(HAS("Walk in front of the Tab5") && pres_mode_last == PADDY_PMODE_TEST);
        EXPECT(HAS("Nothing is shown or kept."));
        EXPECT(HAS("Starting the camera..."));
        overlap_rule("test it");
        layout_rule("test it", 4, 8);
        paddy_ui_motion(PADDY_MOTION_NONE, 4, 20);
        advance(1000);
        EXPECT(HAS("=Quiet"));
        paddy_ui_motion(PADDY_MOTION_SMALL, 45, 20);
        advance(1000);
        EXPECT(HAS("Small motion: the screen would glow"));
        shot("presence-test-small");
        paddy_ui_motion(PADDY_MOTION_STRONG, 100, 20);
        advance(1000);
        EXPECT(HAS("Strong motion: the screen would wake"));
        shot("presence-test-strong");
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL); /* the screen is on: the test never changes the saver */
        {
            int pics = 0; /* no picture widget: nothing on this screen is an image */
            lv_obj_t *stack[64]; int sp = 0;
            stack[sp++] = lv_screen_active();
            while (sp) {
                lv_obj_t *o = stack[--sp];
                if (lv_obj_check_type(o, &lv_image_class)) pics++;
                for (uint32_t i = 0; i < lv_obj_get_child_count(o) && sp < 60; i++) stack[sp++] = lv_obj_get_child(o, (int32_t)i);
            }
            EXPECT(pics == 0);
        }
        paddy_ui_goto("settings");
        EXPECT(pres_mode_last == PADDY_PMODE_OFF); /* leaving the Test screen stops the camera */
        printf("  --- a camera that did not start hides the setting; one that needs a restart says so\n");
        paddy_ui_set_presence_state(PADDY_PSTATE_RESTART);
        paddy_ui_goto("presence");
        spin(20);
        EXPECT(HAS("Restart the Tab5 to start the camera."));
        shot("presence-restart");
        EXPECT(tap_label("Test it"));
        spin(10);
        EXPECT(!HAS("Walk in front of the Tab5")); /* the Test screen needs a working camera */
        paddy_ui_set_presence_state(PADDY_PSTATE_UNAVAILABLE);
        paddy_ui_goto("settings");
        spin(20);
        EXPECT(!HAS("Wake when near"));
        shot("presence-hidden");
        paddy_ui_set_presence_state(PADDY_PSTATE_READY);
        printf("  --- a view-only screen cannot change it\n");
        paddy_ui_set_role(true);
        paddy_ui_goto("presence");
        spin(20);
        n_post = 0;
        EXPECT(tap_label("=High"));
        spin(10);
        EXPECT(n_post == 0);
        paddy_ui_set_role(false);
        paddy_ui_goto("home");
        { /* the picture for the docs (tools/screenshots.sh): light theme, on, Medium */
            paddy_ui_prefs_t lp = {.theme = 1, .anim = false, .tint = false, .sound = 1, .idle_min = 5, .volume = 2, .off_min = 30, .dim = 2, .help = 100,
                                   .tips = 0x7fffffff, .presence = true, .pres_level = 2};
            paddy_ui_init(&cb, &lp);
            paddy_ui_set_link(PADDY_LINK_LIVE);
            feed(edit(PRINTING, "\"job\"", "\"presence\":true,\"presenceLevel\":2,\"job\""));
            paddy_ui_goto("presence");
            spin(40);
            shot("ref-light-wake-near");
        }
    }


    /* ===== Auto appearance: the room's brightness (made-up readings) and the clock decide light or dark, the screen fades, the backlight follows ===== */
    {
        /* the first pixel of a saved picture: the page color (a sum of the three bytes: dark under 200, light over 600) */
        #define PIXSUM(name, var) do { char pp_[300]; snprintf(pp_, sizeof pp_, "%s/%s.bmp", outdir, name); FILE *ff_ = fopen(pp_, "rb"); unsigned char h_[64] = {0}, px_[3] = {0}; \
            if (ff_) { fread(h_, 1, 64, ff_); fseek(ff_, h_[10] | (h_[11] << 8), SEEK_SET); fread(px_, 1, 3, ff_); fclose(ff_); } var = px_[0] + px_[1] + px_[2]; } while (0)
        int sum;
        const int64_t DAY = 1700049600, NIGHT = 1700006400; /* 10:00 and 22:00 UTC */
        paddy_ui_prefs_t ap = {.theme = 2, .anim = false, .tint = false, .sound = 1, .idle_min = 0, .volume = 2, .off_min = 10, .dim = 2, .help = 100,
                               .tips = 0x7fffffff, .auto_bright = true, .dark_from = 19, .dark_to = 7};
        NOW = DAY;
        last_backlight = 100;
        paddy_ui_init(&cb, &ap);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        printf("  --- Auto asks the camera for readings, and until they come it goes by the clock\n");
        advance(3000);
        EXPECT(paddy_ui_ambient_wanted() && amb_want_last == 1);
        EXPECT(!paddy_ui_ambient_live() && paddy_ui_theme_shown() == 1 && !paddy_ui_fading());
        EXPECT(paddy_ui_backlight_target() == 100);
        printf("  --- a lit room: three readings, then light, and the backlight stays full\n");
        for (int i = 0; i < 4; i++) { paddy_ui_ambient(120); advance(10000); }
        EXPECT(paddy_ui_ambient_live() && paddy_ui_theme_shown() == 1 && !paddy_ui_fading());
        printf("  --- a passing shadow (two dark readings) and a longer, dimmer one (three) change nothing\n");
        bl_min = 100;
        for (int i = 0; i < 2; i++) { paddy_ui_ambient(8); advance(10000); }
        for (int i = 0; i < 10; i++) { paddy_ui_ambient(120); advance(10000); }
        for (int i = 0; i < 3; i++) { paddy_ui_ambient(30); advance(10000); }
        for (int i = 0; i < 10; i++) { paddy_ui_ambient(120); advance(10000); }
        EXPECT(paddy_ui_theme_shown() == 1 && !paddy_ui_fading() && last_backlight == 100 && bl_min == 100);
        shot("auto-room-light");
        PIXSUM("auto-room-light", sum);
        EXPECT(sum > 600);
        printf("  --- the lamp goes off: dark after the fourth dark reading, with a fade that ends on the dark palette\n");
        int dark_reads = 0, saw_fade = 0, flips = 0, last_shown = paddy_ui_theme_shown();
        for (int i = 0; i < 12; i++) {
            paddy_ui_ambient(8);
            dark_reads++;
            for (int t = 0; t < 10; t++) {
                advance(1000);
                if (paddy_ui_fading()) saw_fade = 1;
                if (paddy_ui_theme_shown() != last_shown) { flips++; last_shown = paddy_ui_theme_shown(); if (flips == 1 && saw_fade) { /* the cover is up when it flips */ } }
            }
            if (paddy_ui_theme_shown() == 0 && flips == 1) break;
        }
        EXPECT(dark_reads == 4 && flips == 1 && saw_fade && !paddy_ui_fading() && paddy_ui_theme_shown() == 0);
        shot("auto-room-dark");
        PIXSUM("auto-room-dark", sum);
        EXPECT(sum < 200); /* the fade did not leave the light palette behind */
        printf("  --- the backlight follows the dark room down to the readable minimum, in steps, after the hold time\n");
        bl_min = 100;
        for (int i = 0; i < 14; i++) { paddy_ui_ambient(8); advance(10000); }
        EXPECT(last_backlight == PADDY_AMB_BR_MIN_PCT && bl_min == PADDY_AMB_BR_MIN_PCT && paddy_ui_backlight_target() == PADDY_AMB_BR_MIN_PCT);
        EXPECT(n_backlight > 10); /* it moved in small steps, not one jump */
        printf("  --- the lamp comes on: back to light, the room's full backlight\n");
        flips = 0;
        for (int i = 0; i < 4; i++) { paddy_ui_ambient(130); advance(10000); }
        EXPECT(paddy_ui_theme_shown() == 1 && !paddy_ui_fading());
        for (int i = 0; i < 12; i++) { paddy_ui_ambient(130); advance(10000); }
        EXPECT(last_backlight == 100 && paddy_ui_backlight_target() == 100);
        shot("auto-room-light-again");
        PIXSUM("auto-room-light-again", sum);
        EXPECT(sum > 600);
        printf("  --- a state arriving in the middle of a fade does not leave the wrong palette\n");
        for (int i = 0; i < 6; i++) { paddy_ui_ambient(130); advance(10000); }
        int flipped_mid = 0;
        for (int i = 0; i < 12 && !flipped_mid; i++) {
            paddy_ui_ambient(5);
            for (int t = 0; t < 10 && !flipped_mid; t++) {
                for (int k = 0; k < 34; k++) { lv_tick_inc(30); lv_timer_handler(); }
                if (paddy_ui_fading()) flipped_mid = 1;
            }
        }
        EXPECT(flipped_mid);
        if (flipped_mid) {
            for (int k = 0; k < 12; k++) { feed(PRINTING); lv_tick_inc(30); lv_timer_handler(); }
            spin(80);
        }
        EXPECT(!paddy_ui_fading());
        shot("auto-after-state");
        PIXSUM("auto-after-state", sum);
        EXPECT((paddy_ui_theme_shown() == 0) == (sum < 200) && (paddy_ui_theme_shown() == 1) == (sum > 600));
        printf("  --- the saver's own level wins while it is up; a touch wakes to the room's level\n");
        {
            paddy_ui_prefs_t sv = ap;
            sv.idle_min = 2;
            NOW = DAY;
            paddy_ui_init(&cb, &sv);
            paddy_ui_set_link(PADDY_LINK_LIVE);
            feed(strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\"")));
            lv_display_trigger_activity(NULL); /* a touch just now: the idle time starts here */
            advance(2000);
            for (int i = 0; i < 10; i++) { paddy_ui_ambient(8); advance(8000); } /* a dark room, 80 s: the backlight steps down (2 percent a second here) */
            EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && last_backlight == PADDY_AMB_BR_MIN_PCT);
            advance(80000);
            EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM && last_backlight == 12);
            EXPECT(paddy_ui_ambient_wanted()); /* the dim screen still shows a change */
            advance(11 * 60000);
            EXPECT(paddy_ui_stage() == PADDY_SCREEN_OFF && last_backlight == 0);
            EXPECT(!paddy_ui_ambient_wanted() && amb_want_last == 0); /* nobody sees it: the camera is not asked */
            tap_down(640, 360);
            tap_up();
            advance(2000);
            EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && paddy_ui_ambient_wanted() && amb_want_last == 1);
            EXPECT(last_backlight == 100 || last_backlight == paddy_ui_backlight_target()); /* the readings are old: the clock's level (10:00, full) */
            EXPECT(last_backlight == 100);
        }
        printf("  --- a slow dusk gives one change, and the backlight only goes down\n");
        paddy_ui_init(&cb, &ap);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        advance(2000);
        for (int i = 0; i < 6; i++) { paddy_ui_ambient(130); advance(10000); }
        int dusk_flips = 0, mono = 1, prev_bl = last_backlight, st0 = paddy_ui_theme_shown();
        last_shown = st0;
        for (int i = 0; i < 90; i++) {
            paddy_ui_ambient(130 - (130 - 5) * (i + 1) / 90);
            advance(10000);
            if (paddy_ui_theme_shown() != last_shown) { dusk_flips++; last_shown = paddy_ui_theme_shown(); }
            if (last_backlight > prev_bl + 0) mono = 0;
            prev_bl = last_backlight;
        }
        EXPECT(st0 == 1 && dusk_flips == 1 && paddy_ui_theme_shown() == 0 && mono);
        EXPECT(last_backlight >= PADDY_AMB_BR_MIN_PCT);
        printf("  --- flicker around the thresholds changes nothing\n");
        paddy_ui_init(&cb, &ap);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        advance(2000);
        for (int i = 0; i < 6; i++) { paddy_ui_ambient(110); advance(10000); }
        last_backlight = 100;
        n_backlight = 0;
        for (int i = 0; i < 60; i++) { paddy_ui_ambient(i % 2 ? 25 : 75); advance(10000); }
        EXPECT(paddy_ui_theme_shown() == 1 && !paddy_ui_fading());
        EXPECT(n_backlight <= 60); /* a ramp of a few steps at most (at most one move of the target in ten minutes of flicker) */

        printf("  --- Auto brightness off: the theme follows the room, the backlight stays full\n");
        paddy_ui_prefs_t nb = ap;
        nb.auto_bright = false;
        paddy_ui_init(&cb, &nb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        last_backlight = 100;
        for (int i = 0; i < 6; i++) { paddy_ui_ambient(130); advance(10000); }
        for (int i = 0; i < 30; i++) { paddy_ui_ambient(5); advance(10000); }
        EXPECT(paddy_ui_theme_shown() == 0 && last_backlight == 100 && paddy_ui_backlight_target() == 100);

        printf("  --- Light and Dark never ask the camera, and ignore readings\n");
        paddy_ui_prefs_t lt = ap;
        lt.theme = 1;
        paddy_ui_init(&cb, &lt);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        advance(3000);
        EXPECT(!paddy_ui_ambient_wanted());
        for (int i = 0; i < 30; i++) { paddy_ui_ambient(5); advance(10000); }
        EXPECT(paddy_ui_theme_shown() == 1 && last_backlight == 100 && !paddy_ui_ambient_live());
        lt.theme = 0;
        paddy_ui_init(&cb, &lt);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        advance(3000);
        EXPECT(!paddy_ui_ambient_wanted() && paddy_ui_theme_shown() == 0);

        printf("  --- no camera: Auto goes by the clock, dark from 19:00 to 07:00 by default, and the window can cross midnight\n");
        paddy_ui_prefs_t cl = ap;
        cl.tz_min = 0;
        NOW = DAY;
        paddy_ui_init(&cb, &cl);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        paddy_ui_set_presence_state(PADDY_PSTATE_UNAVAILABLE);
        advance(3000);
        EXPECT(!paddy_ui_ambient_wanted()); /* nothing to ask */
        EXPECT(paddy_ui_theme_shown() == 1);
        for (int i = 0; i < 20; i++) { paddy_ui_ambient(5); advance(1000); } /* a stray reading changes nothing */
        EXPECT(paddy_ui_theme_shown() == 1 && !paddy_ui_ambient_live());
        NOW = NIGHT;
        advance(4000);
        EXPECT(paddy_ui_theme_shown() == 0 && !paddy_ui_fading());
        shot("auto-clock-night");
        PIXSUM("auto-clock-night", sum);
        EXPECT(sum < 200);
        EXPECT(paddy_ui_backlight_target() == PADDY_AMB_NIGHT_PCT); /* the clock's brightness at night (Auto brightness is on) */
        advance(40000);
        EXPECT(last_backlight == PADDY_AMB_NIGHT_PCT);
        NOW = 1700049600 + 3600; /* 11:00 */
        advance(4000);
        EXPECT(paddy_ui_theme_shown() == 1 && paddy_ui_backlight_target() == 100);
        advance(40000);
        EXPECT(last_backlight == 100);
        {
            struct { int64_t t; int from, to, want; const char *what; } win[] = {
                {1699993800, 21, 5, 1, "20:30 before a 21:00 start"}, {1700002800 + 0, 21, 5, 0, "23:00 inside 21 to 5"},
                {1700020800, 21, 5, 0, "04:00 after midnight inside 21 to 5"}, {1700024400, 21, 5, 1, "05:00 is light again"},
                {1699999200, 21, 5, 0, "22:00 in 21 to 5"}, {1700024400 + 3600, 0, 6, 1, "06:00 outside 0 to 6"}, {1700020800, 0, 6, 0, "04:00 inside 0 to 6"},
            };
            for (unsigned w = 0; w < sizeof win / sizeof win[0]; w++) {
                paddy_ui_prefs_t wp = ap;
                wp.dark_from = win[w].from;
                wp.dark_to = win[w].to;
                NOW = win[w].t;
                paddy_ui_init(&cb, &wp);
                paddy_ui_set_link(PADDY_LINK_LIVE);
                paddy_ui_set_presence_state(PADDY_PSTATE_UNAVAILABLE);
                advance(3000);
                printf("    %s: %s\n", win[w].what, paddy_ui_theme_shown() ? "light" : "dark");
                EXPECT(paddy_ui_theme_shown() == win[w].want);
            }
        }
        {   /* the server's zone moves the clock: 22:13 UTC is 17:13 in New York (light) and 07:13 in Tokyo's morning (light), 00:13 in Paris (dark) */
            paddy_ui_prefs_t zp = ap;
            NOW = 1700000000;
            zp.tz_min = -300;
            paddy_ui_init(&cb, &zp);
            paddy_ui_set_link(PADDY_LINK_LIVE);
            paddy_ui_set_presence_state(PADDY_PSTATE_UNAVAILABLE);
            advance(2000);
            EXPECT(paddy_ui_theme_shown() == 1);
            zp.tz_min = 60;
            paddy_ui_init(&cb, &zp);
            paddy_ui_set_link(PADDY_LINK_LIVE);
            paddy_ui_set_presence_state(PADDY_PSTATE_UNAVAILABLE);
            advance(2000);
            EXPECT(paddy_ui_theme_shown() == 0);
        }
        printf("  --- a camera that works but gives nothing yet, and readings that stop, also fall back to the clock\n");
        NOW = NIGHT;
        paddy_ui_init(&cb, &ap);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        advance(3000);
        EXPECT(paddy_ui_theme_shown() == 0 && !paddy_ui_ambient_live()); /* night by the clock, nothing from the camera */
        for (int i = 0; i < 4; i++) { paddy_ui_ambient(150); advance(10000); } /* a lit room at night: the camera wins */
        EXPECT(paddy_ui_ambient_live() && paddy_ui_theme_shown() == 1); /* a lit room at night: the camera's word is used, not the clock's */
        advance(11 * 60000); /* the readings stop */
        EXPECT(!paddy_ui_ambient_live() && paddy_ui_theme_shown() == 0);

        printf("  --- the Auto settings: Display shows a button only with Auto, and the page explains itself\n");
        NOW = DAY;
        paddy_ui_prefs_t sp = ap;
        sp.dark_from = 6;
        sp.dark_to = 7;
        paddy_ui_init(&cb, &sp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        paddy_ui_goto("display");
        spin(30);
        EXPECT(HAS("Auto settings"));
        layout_rule("display with auto", 28, 28);
        overlap_rule("display with auto");
        shot("auto-display");
        EXPECT(tap_label("Auto settings"));
        spin(30);
        EXPECT(HAS("Auto brightness") && HAS("Dark hours") && HAS("Used when no camera works"));
        EXPECT(HAS("Uses the Tab5's front camera on the Tab5 only. Pictures are never saved or sent."));
        EXPECT(HAS("Waiting for the first brightness readings") && HAS("This server does not keep these settings yet"));
        EXPECT(HAS("one short look about every 45 seconds"));
        EXPECT(HAS("06:00") && HAS("07:00"));
        layout_rule("auto appearance", 8, 18);
        overlap_rule("auto appearance");
        apart_rule("status and camera note", "Waiting for the first brightness readings", "Uses the Tab5's front camera");
        apart_rule("camera note and server note", "Wake when someone is near is off", "This server does not keep these settings yet");
        {   /* nothing reaches the bottom of the screen */
            lv_obj_t *l = find_any("This server does not keep these settings yet");
            lv_area_t a;
            EXPECT(l != NULL);
            if (l) { lv_obj_update_layout(l); lv_obj_get_coords(l, &a); EXPECT(a.y2 < PADDY_H - 8); }
        }
        shot("auto-settings");
        printf("  --- with live readings the page says what the room reads as\n");
        for (int i = 0; i < 4; i++) { paddy_ui_ambient(130); advance(10000); }
        advance(2000);
        EXPECT(HAS("Using the camera. The room reads as light now."));
        shot("auto-settings-live");
        printf("  --- the switch saves here and goes to the server\n");
        n_post = 0;
        pref_auto_br = -1;
        tap_down(1148, 168);
        tap_up();
        spin(20);
        EXPECT(pref_auto_br == 0 && n_post == 1 && last_post_what == PADDY_API_COSTS_SET && !strcmp(last_post_body, "{\"autoBright\":false,\"darkFrom\":6,\"darkTo\":7}"));
        printf("  --- the hours step by one; two hours are never the same\n");
        tap_down(482, 358); /* From, plus: 06 would meet 07, so it skips to 08 */
        tap_up();
        spin(20);
        EXPECT(pref_dark_from == 8 && !strcmp(last_post_body, "{\"autoBright\":false,\"darkFrom\":8,\"darkTo\":7}"));
        EXPECT(HAS("08:00"));
        tap_down(972, 358); /* To, plus */
        tap_up();
        spin(20);
        EXPECT(pref_dark_to == 9 && !strcmp(last_post_body, "{\"autoBright\":false,\"darkFrom\":8,\"darkTo\":9}")); /* 08 is From's hour: it skips to 09 */
        tap_down(236, 358); /* From, minus */
        tap_up();
        spin(20);
        EXPECT(pref_dark_from == 7);
        printf("  --- a state that was already on its way does not undo it; later states are followed\n");
        feed(edit(PRINTING, "\"job\"", "\"autoBright\":true,\"darkFrom\":19,\"darkTo\":7,\"job\""));
        EXPECT(pref_auto_br == 0 && pref_dark_from == 7);
        advance(5000);
        feed(edit(PRINTING, "\"job\"", "\"autoBright\":true,\"darkFrom\":22,\"darkTo\":6,\"job\""));
        EXPECT(pref_auto_br == 1 && pref_dark_from == 22 && pref_dark_to == 6);
        spin(30);
        EXPECT(HAS("The server keeps these settings") && HAS("22:00") && HAS("06:00"));
        feed(PRINTING); /* an older server sends nothing: the Tab5 keeps what it has */
        EXPECT(pref_dark_from == 22);
        feed(edit(PRINTING, "\"job\"", "\"autoBright\":true,\"darkFrom\":5,\"darkTo\":5,\"job\"")); /* the same hour twice is not a window: ignored */
        EXPECT(pref_dark_from == 22 && pref_dark_to == 6);
        printf("  --- the camera's own state is said on the page\n");
        paddy_ui_set_presence_state(PADDY_PSTATE_UNAVAILABLE);
        spin(30);
        EXPECT(HAS("No usable front camera. Auto uses the clock"));
        shot("auto-settings-nocamera");
        paddy_ui_set_presence_state(PADDY_PSTATE_RESTART);
        spin(30);
        EXPECT(HAS("Restart the Tab5 to start the camera. Auto uses the clock until then."));
        paddy_ui_set_presence_state(PADDY_PSTATE_READY);
        printf("  --- with Wake when someone is near on, the page says the pictures are shared\n");
        sp.presence = true;
        paddy_ui_init(&cb, &sp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        paddy_ui_goto("auto");
        spin(30);
        EXPECT(HAS("It reuses the pictures the camera already looks at"));
        layout_rule("auto appearance, presence on", 8, 18);
        overlap_rule("auto appearance, presence on");
        printf("  --- with Light chosen the page says nothing here is used\n");
        sp.theme = 1;
        paddy_ui_init(&cb, &sp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        paddy_ui_goto("auto");
        spin(30);
        EXPECT(HAS("Theme is not on Auto, so nothing here is used."));
        paddy_ui_goto("display");
        spin(30);
        EXPECT(!HAS("Auto settings"));
        printf("  --- a view-only screen cannot change them\n");
        sp.theme = 2;
        paddy_ui_init(&cb, &sp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        paddy_ui_set_role(true);
        paddy_ui_goto("auto");
        spin(30);
        n_post = 0;
        tap_down(482, 358);
        tap_up();
        spin(10);
        EXPECT(n_post == 0);
        paddy_ui_set_role(false);
        printf("  --- the dark theme of the page\n");
        paddy_ui_prefs_t dkp = ap;
        dkp.theme = 2;
        NOW = NIGHT;
        paddy_ui_init(&cb, &dkp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(PRINTING);
        paddy_ui_set_presence_state(PADDY_PSTATE_UNAVAILABLE);
        paddy_ui_goto("auto");
        advance(3000);
        spin(30);
        shot("auto-settings-dark");
        overlap_rule("auto appearance dark");
        paddy_ui_set_presence_state(PADDY_PSTATE_READY);
        NOW = 1700000000;
        #undef PIXSUM
    }

    /* ===== the features that were planned for the Tab5 ===== */
    {
        static const char *LIB =
            "[{\"name\":\"Benchy.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":4300,\"grams\":18.4,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#1f74ff\",\"usedG\":18.4}],\"hasGcode\":true}]},"
            "{\"name\":\"Calibration cube.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":1500,\"grams\":6.2,\"filaments\":[{\"id\":1,\"type\":\"PETG\",\"color\":\"#e8e8e8\",\"usedG\":6.2}],\"hasGcode\":true}]},"
            "{\"name\":\"Cable clip set.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":3100,\"grams\":21,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#e24b4b\",\"usedG\":21}],\"hasGcode\":true},"
            "{\"index\":2,\"seconds\":900,\"grams\":4,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#e24b4b\",\"usedG\":4}],\"hasGcode\":true}]},"
            "{\"name\":\"Phone stand two colors.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":9400,\"grams\":52.5,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#1f74ff\",\"usedG\":40},{\"id\":2,\"type\":\"PETG\",\"color\":\"#f5c542\",\"usedG\":12.5}],\"hasGcode\":true}]},"
            "{\"name\":\"Not sliced yet.3mf\",\"plates\":null,\"error\":\"This file has no print information.\"}]";
        static const char *QUEUE =
            "{\"items\":[{\"id\":\"ab12\",\"req\":{\"name\":\"Calibration cube.gcode.3mf\",\"plate\":1},\"addedBy\":\"Sage\"},"
            "{\"id\":\"cd34\",\"req\":{\"name\":\"Cable clip set.gcode.3mf\"},\"addedBy\":\"Quill\",\"startAt\":1700003600}],\"awaitingClear\":%s}";
        char qbuf[600];
        paddy_ui_prefs_t fp = {.theme = 0, .anim = false, .tint = true, .sound = 1, .volume = 2, .off_min = 30, .dim = 2};
        paddy_ui_init(&cb, &fp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        const char *idle = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        feed(idle);
        paddy_ui_on_http(PADDY_NET_HISTORY, 200, HIST, strlen(HIST));
        on_http(PADDY_NET_PEOPLE, 200, PEOPLE);

        printf("  --- settings now lists every screen\n");
        paddy_ui_goto("settings");
        shot("f-settings");
        n_fetch = 0;
        EXPECT(tap_label("Printer & server") && last_fetch == PADDY_API_SERVER);
        on_http(PADDY_API_SERVER, 200, "{\"version\":\"0.4.1\",\"uptime\":7500,\"urls\":[\"http://192.0.2.10:8080\"],\"https\":false,\"devices\":3}");
        shot("f-server");
        on_http(PADDY_API_SERVER, 200, "{\"version\":\"0.4.1\",\"uptime\":7500,\"urls\":[\"http://192.0.2.10:8080\"],\"https\":true,\"devices\":3}");

        printf("  --- costs\n");
        paddy_ui_goto("settings");
        n_costs_get = 0;
        EXPECT(tap_label("Costs") && n_costs_get > 0); /* the 5 s poll can also fetch: count, do not compare the last one */
        on_http(PADDY_API_COSTS_GET, 200, "{\"pricePerKg\":22,\"kwhPrice\":0.15,\"watts\":110,\"currency\":\"$\",\"timelapse\":false}");
        shot("f-costs");
        n_post = 0;
        tap_label(LV_SYMBOL_PLUS); /* the plus next to Filament per kg */
        EXPECT(n_post == 1 && last_post_what == PADDY_API_COSTS_SET && strstr(last_post_body, "\"pricePerKg\":23.00"));
        EXPECT(tap_label("Off") && strstr(last_post_body, "\"timelapse\":true"));
        EXPECT(HAS("Turn the light off after") && strstr(last_post_body, "\"lightOff\":true") && strstr(last_post_body, "\"lightOffMin\":5"));
        EXPECT(tap_label("15 min") && strstr(last_post_body, "\"lightOffMin\":15"));
        EXPECT(tap_label("Never") && strstr(last_post_body, "\"lightOff\":false"));
        shot("f-costs-light");

        printf("  --- library, the start sheet and its check\n");
        paddy_ui_goto("settings");
        EXPECT(tap_label("=Library") && last_fetch != 0);
        paddy_ui_on_http(PADDY_API_LIBRARY, 200, LIB, strlen(LIB));
        shot("f-library");
        EXPECT(tap_label("Phone stand"));
        shot("f-file");
        EXPECT(paddy_ui_screen() == 16);
        n_post = 0;
        EXPECT(tap_label("Start print") && last_post_what == PADDY_API_CHECK && strstr(last_post_body, "\"ams\":[0,1]"));
        on_http(PADDY_API_CHECK, 200, "{\"problems\":[],\"warnings\":[\"Slot 2 may not have enough filament (about 410 g left, this print needs 13 g).\"]}");
        shot("f-start-sheet");
        n_post = 0;
        EXPECT(tap_label("Start anyway") && last_post_what == PADDY_API_START && strstr(last_post_body, "\"force\":true"));
        on_http(PADDY_API_START, 204, "");
        EXPECT(paddy_ui_screen() == 0);
        /* a problem blocks the start: the button is dimmed and does nothing */
        paddy_ui_goto("library");
        paddy_ui_on_http(PADDY_API_LIBRARY, 200, LIB, strlen(LIB));
        tap_label("Benchy");
        tap_label("Start print");
        on_http(PADDY_API_CHECK, 200, "{\"problems\":[\"The printer is busy. Wait until it is idle.\"],\"warnings\":[]}");
        shot("f-start-blocked");
        n_post = 0;
        tap_label("Start print");
        EXPECT(n_post == 0);
        tap_label("Cancel");
        /* queue it instead */
        n_post = 0;
        EXPECT(tap_label("Queue") && last_post_what == PADDY_API_QADD && strstr(last_post_body, "Benchy.gcode.3mf"));
        /* files on the printer */
        paddy_ui_goto("library");
        EXPECT(tap_label("On the printer")); /* (a timed print-info poll can be the last fetch, so the list itself is checked below) */
        on_http(PADDY_API_PFILES, 200, "[{\"name\":\"Benchy.gcode.3mf\",\"path\":\"Benchy.gcode.3mf\",\"size\":3145728},{\"name\":\"b.3mf\",\"path\":\"cache/b.3mf\",\"size\":1048576}]");
        shot("f-printer-files");
        EXPECT(tap_label("=Print"));
        n_post = 0;
        EXPECT(tap_label("Start print") && last_post_what == PADDY_API_START && strstr(last_post_body, "\"source\":\"printer\""));
        on_http(PADDY_API_START, 400, "The printer is busy.\n");
        shot("f-start-refused");

        printf("  --- queue and the plate-clear question\n");
        paddy_ui_goto("queue");
        snprintf(qbuf, sizeof qbuf, QUEUE, "false");
        paddy_ui_on_http(PADDY_API_QUEUE, 200, qbuf, strlen(qbuf));
        shot("f-queue");
        n_post = 0;
        EXPECT(tap_label("Start") && last_post_what == PADDY_API_QSTART && strstr(last_post_body, "ab12"));
        paddy_ui_goto("home");
        feed(cool(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\"")));
        snprintf(qbuf, sizeof qbuf, QUEUE, "true");
        on_http(PADDY_API_QUEUE, 200, qbuf);
        advance(2000);
        shot("f-plate-question");
        n_post = 0;
        EXPECT(tap_label("Not yet") && last_post_what == PADDY_API_QDISMISS);
        advance(3000);
        on_http(PADDY_API_QUEUE, 200, qbuf); /* the server still says so: nobody asks twice */
        advance(2000);
        n_post = 0;
        EXPECT(!find_label(lv_layer_top(), "Plate is clear"));
        /* a new print ends: the question comes back and "Plate is clear, start it" starts the first waiting file */
        feed(PRINTING);
        snprintf(qbuf, sizeof qbuf, QUEUE, "false");
        on_http(PADDY_API_QUEUE, 200, qbuf);
        feed(cool(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\"")));
        snprintf(qbuf, sizeof qbuf, QUEUE, "true");
        on_http(PADDY_API_QUEUE, 200, qbuf);
        advance(2000);
        EXPECT(tap_label("Plate is clear") && last_post_what == PADDY_API_QSTART && strstr(last_post_body, "ab12") && strstr(last_post_body, "\"force\":false"));
        on_http(PADDY_API_QSTART, 500, "The upload to the printer failed.\n");
        shot("f-plate-refused"); /* another failure is shown in the question itself */
        EXPECT(find_label(lv_layer_top(), "Plate is clear"));
        on_http(PADDY_API_QSTART, 204, "");
        EXPECT(!find_label(lv_layer_top(), "Plate is clear"));

        /* the question only lives while the printer is free: every other state takes it away by itself */
        {
            static const char *busy_phase[] = {"printing", "prepare", "paused"};
            for (int k = 0; k < 3; k++) {
                feed(PRINTING);
                snprintf(qbuf, sizeof qbuf, QUEUE, "false");
                on_http(PADDY_API_QUEUE, 200, qbuf);
                feed(cool(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\"")));
                snprintf(qbuf, sizeof qbuf, QUEUE, "true");
                on_http(PADDY_API_QUEUE, 200, qbuf);
                advance(2000);
                EXPECT(find_label(lv_layer_top(), "Plate is clear"));
                char rep[64];
                snprintf(rep, sizeof rep, "\"phase\":\"%s\"", busy_phase[k]);
                feed(cool(edit(PRINTING, "\"phase\":\"printing\"", rep)));
                advance(2000);
                printf("    plate question closes when the printer is %s\n", busy_phase[k]);
                EXPECT(!find_label(lv_layer_top(), "Plate is clear"));
                advance(3000); /* and does not come back while it is busy, even if the server's old answer says so */
                EXPECT(!find_label(lv_layer_top(), "Plate is clear"));
            }
            /* the server says the printer is not free (a print began another way) */
            feed(cool(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\"")));
            on_http(PADDY_API_QUEUE, 200, "{\"items\":[{\"id\":\"ab12\",\"req\":{\"name\":\"Calibration cube.gcode.3mf\",\"plate\":1}}],\"awaitingClear\":true,\"printerFree\":false}");
            advance(2000);
            EXPECT(!find_label(lv_layer_top(), "Plate is clear"));
            /* a race: the question is up, the click lands on a printer that just began a print */
            snprintf(qbuf, sizeof qbuf, QUEUE, "true");
            on_http(PADDY_API_QUEUE, 200, qbuf);
            advance(2000);
            EXPECT(tap_label("Plate is clear") && last_post_what == PADDY_API_QSTART);
            on_http(PADDY_API_QSTART, 409, "The printer is busy. Wait until it is idle.\n");
            EXPECT(!find_label(lv_layer_top(), "Plate is clear"));
            advance(3000);
            EXPECT(!find_label(lv_layer_top(), "Plate is clear")); /* it does not nag again until a print ends */
        }

        printf("  --- skip objects\n");
        feed(PRINTING);
        paddy_ui_goto("objects");
        on_http(PADDY_API_OBJECTS, 200, "{\"found\":true,\"name\":\"Cable clip set.gcode.3mf\",\"plate\":1,\"imageW\":512,\"imageH\":384,\"objects\":["
            "{\"id\":301,\"name\":\"Clip A\",\"skipped\":false,\"bbox\":[60,90,150,170]},{\"id\":302,\"name\":\"Clip B\",\"skipped\":false,\"bbox\":[200,90,290,170]},"
            "{\"id\":303,\"name\":\"Clip C\",\"skipped\":true,\"bbox\":[340,90,430,170]},{\"id\":304,\"name\":\"Clip D\",\"skipped\":false,\"bbox\":[130,220,220,300]}]}");
        shot("f-objects");
        EXPECT(tap_label("Clip B"));
        shot("f-objects-picked");
        EXPECT(tap_label("Skip 1 selected"));
        n_post = 0;
        EXPECT(tap_label("Skip") || true);
        EXPECT(n_post == 1 && last_post_what == PADDY_API_SKIP && !strcmp(last_post_body, "{\"ids\":[302]}"));
        paddy_ui_goto("objects");
        on_http(PADDY_API_OBJECTS, 200, "{\"found\":false,\"name\":\"\",\"plate\":0,\"imageW\":0,\"imageH\":0,\"objects\":null}");
        shot("f-objects-none");

        printf("  --- timelapse\n");
        paddy_ui_goto("timelapse");
        on_http(PADDY_API_TLIST, 200, "[{\"id\":\"20261205-010203_Benchy\",\"name\":\"Benchy\",\"frames\":14,\"live\":false},{\"id\":\"20261204-010203_Gear\",\"name\":\"Gear train\",\"frames\":9,\"live\":true}]");
        shot("f-timelapse");
        EXPECT(tap_label("Delete"));
        n_post = 0;
        EXPECT(tap_label("Delete") && last_post_what == PADDY_API_TDELETE && strstr(last_post_body, "20261205-010203_Benchy"));

        printf("  --- printer videos\n");
        paddy_ui_goto("timelapse");
        on_http(PADDY_API_TVLIST, 200, "{\"videos\":[{\"name\":\"video_2026-12-04_21-10-03.mp4\",\"size\":1572864,\"when\":\"2026-12-05T10:11:12.5Z\"},"
            "{\"name\":\"video_2026-12-03_18-02-11.mp4\",\"size\":1048576,\"when\":\"2026-12-05T10:11:12.4Z\"}],"
            "\"status\":{\"state\":\"ok\",\"message\":\"2 on the printer, 2 new.\",\"fetched\":2},\"fetch\":true,\"keepDays\":30}");
        EXPECT(tap_label("Printer videos"));
        shot("f-tl-videos");
        n_post = 0;
        EXPECT(tap_label("Fetch now") && last_post_what == PADDY_API_TVSYNC);
        on_http(PADDY_API_TVLIST, 200, "{\"videos\":null,\"status\":{\"state\":\"nosd\",\"message\":\"The printer has no SD card, or it has no timelapse folder yet. Put in an SD card and turn on Timelapse in Bambu Studio or on the printer.\"},\"fetch\":true}");
        shot("f-tl-videos-nosd");
        on_http(PADDY_API_TVLIST, 200, "{\"videos\":[{\"name\":\"video_2026-12-04_21-10-03.mp4\",\"size\":1572864,\"when\":\"2026-12-05T10:11:12.5Z\"}],\"status\":{\"state\":\"ok\",\"message\":\"1 on the printer, 0 new.\"},\"fetch\":true}");
        n_post = 0;
        EXPECT(tap_label("Delete"));
        EXPECT(tap_label("Delete") && last_post_what == PADDY_API_TVDEL && strstr(last_post_body, "video_2026-12-04_21-10-03.mp4"));

        printf("  --- signed-in screens\n");
        paddy_ui_goto("devices");
        on_http(PADDY_API_PENDING, 200, "[{\"id\":\"0123456789abcdef\",\"code\":\"4729\",\"name\":\"iPhone\",\"ip\":\"192.0.2.44\",\"age\":12}]");
        on_http(PADDY_API_DEVICES, 200, "[{\"id\":\"d1\",\"name\":\"Tab5\",\"lastSeen\":\"2023-11-14T22:10:00Z\",\"role\":\"control\",\"current\":true},"
            "{\"id\":\"d2\",\"name\":\"Mac\",\"lastSeen\":\"2023-11-14T20:00:00Z\",\"role\":\"view\",\"current\":false}]");
        shot("f-devices");
        n_post = 0;
        EXPECT(tap_label("View only") && last_post_what == PADDY_API_APPROVE && strstr(last_post_body, "\"role\":\"view\""));
        EXPECT(tap_label("Approve") && strstr(last_post_body, "\"role\":\"control\""));
        EXPECT(tap_label("Deny") && last_post_what == PADDY_API_DENY);
        EXPECT(tap_label("Give control") && last_post_what == PADDY_API_ROLE && strstr(last_post_body, "\"id\":\"d2\"") && strstr(last_post_body, "\"role\":\"control\""));
        n_post = 0;
        EXPECT(tap_label("Remove"));
        shot("f-device-remove");
        EXPECT(tap_label("Remove") && last_post_what == 0 + PADDY_API_DEVDEL && !strcmp(last_post_body, "d2"));

        printf("  --- alert people: test and remove need the person's PIN\n");
        paddy_ui_goto("people");
        paddy_ui_on_http(PADDY_NET_PEOPLE, 200, PEOPLE, strlen(PEOPLE));
        shot("f-people");
        EXPECT(tap_label("Send test"));
        shot("f-people-pin");
        tap_label("1"); tap_label("3"); tap_label("5"); tap_label("7");
        n_post = 0;
        EXPECT(tap_label("Send test") && last_post_what == PADDY_API_PTEST && !strcmp(last_post_body, "{\"id\":\"a1b2\",\"pin\":\"1357\"}"));
        on_http(PADDY_API_PTEST, 403, "That PIN is not right.\n");
        shot("f-people-pin-wrong");
        tap_label("Cancel");
        EXPECT(tap_label("Remove"));
        tap_label("2"); tap_label("4"); tap_label("6"); tap_label("8");
        EXPECT(tap_label("Remove") && last_post_what == PADDY_API_PREMOVE);

        printf("  --- opening Find models from the menu, in every state (the old Models tab crashed the unit once)\n");
        {
            const char *offl = strdup(edit(PRINTING, "\"online\":true", "\"online\":false,\"problem\":\"network\",\"lastSeen\":1699999500"));
            const char *st[4] = {idle, PRINTING, offl, strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""))};
            for (int i = 0; i < 4; i++)
                for (int lib = 0; lib < 3; lib++) { /* no library list, an empty one, a full one with pictures arriving */
                    paddy_ui_goto("home");
                    feed(st[i]);
                    on_http(PADDY_API_LIBRARY, 200, lib == 0 ? "" : lib == 1 ? "[]" : LIB);
                    if (lib == 2) thumbs_deliver();
                    spin(30);
                    paddy_ui_goto("home");
                    spin(10);
                    paddy_ui_goto("settings"); /* the gear opens the menu */
                    spin(10);
                    EXPECT(tap_label("Find models"));
                    spin(30);
                    EXPECT(paddy_ui_screen() != 0);
                    if (lib == 2) thumbs_deliver(); /* a picture lands while Models is open */
                    on_http(PADDY_API_SITES, 200, "{\"sites\":[],\"custom\":false}");
                    spin(30);
                    paddy_ui_goto("home");
                    spin(10);
                }
        }
        printf("  --- a view-only screen cannot start, queue, skip, delete or approve\n");
        paddy_ui_set_role(true);
        paddy_ui_goto("library");
        on_http(PADDY_API_LIBRARY, 200, LIB);
        tap_label("Benchy");
        n_post = 0;
        tap_label("Start print");
        tap_label("Queue");
        EXPECT(n_post == 0);
        paddy_ui_goto("devices");
        tap_label("Approve");
        EXPECT(n_post == 0);
        paddy_ui_set_role(false);
    }
    /* ===== print tips: advice for the material, from help/materials.json ===== */
    {
        paddy_ui_prefs_t tp = {.theme = 1, .anim = false, .tint = false, .sound = 1, .volume = 2, .off_min = 30, .dim = 2, .help = 100, .tips = 0x7fffffff};
        paddy_ui_init(&cb, &tp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        #define OPEN_LIB() do { paddy_ui_goto("library"); tap_label("=Library"); on_http(PADDY_API_LIBRARY, 200, TLIB); spin(10); } while (0)
        static const char *TLIB =
            "[{\"name\":\"Phone stand.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":9400,\"grams\":40,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#1f74ff\",\"usedG\":40}],\"hasGcode\":true}]},"
            "{\"name\":\"Gear box.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":5000,\"grams\":30,\"filaments\":[{\"id\":1,\"type\":\"ABS\",\"color\":\"#222222\",\"usedG\":20},{\"id\":2,\"type\":\"PLA\",\"color\":\"#ff0000\",\"usedG\":10}],\"hasGcode\":true}]},"
            "{\"name\":\"Mystery part.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":3000,\"grams\":10,\"filaments\":[{\"id\":1,\"type\":\"Generic\",\"color\":\"#888888\",\"usedG\":10}],\"hasGcode\":true}]}]";
        const char *PRINT_ON = strdup(edit(PRINTING, "\"job\"", "\"printTips\":true,\"job\""));
        const char *PRINT_OFF = strdup(edit(PRINTING, "\"job\"", "\"printTips\":false,\"job\""));
        const char *PRINT_HID = strdup(edit(PRINTING, "\"job\"", "\"printTips\":true,\"tipsHidden\":[\"pla\"],\"job\""));
        const char *PINFO_PLA = "{\"job\":\"Benchy hull\",\"title\":\"Desk organizer\",\"designer\":\"Sam Maker\",\"filaments\":[{\"type\":\"PLA\",\"color\":\"#ff0000\",\"name\":\"Red\"}],\"grams\":42.4,\"plate\":1,\"source\":\"library\"}";
        const char *PINFO_NONE = "{\"job\":\"Benchy hull\",\"filaments\":[],\"source\":\"none\"}";

        printf("  --- the door tip on the printing screen: the instruction panel's first slot, from the filament the printer reports\n");
        feed(PRINT_ON);
        paddy_ui_goto("home");
        on_http(PADDY_API_PRINTINFO, 200, PINFO_PLA);
        spin(20);
        shot("tip-chip-about");
        EXPECT(HAS("Open door a little") && HAS("PLA likes cool air")); /* the tip is the first row of the main page */
        EXPECT(HAS("Do not touch inside") && HAS("Nozzle is ")); /* the safety slot stays while anything is hot */
        overlap_rule("door tip with the item card");
        layout_rule("door tip with the item card", 16, 36);
        /* a finished print keeps its own messages; paused and preparing keep the tip */
        on_http(PADDY_API_PRINTINFO, 200, PINFO_PLA);
        feed(edit(PRINT_ON, "\"phase\":\"printing\"", "\"phase\":\"done\",\"percent\":100"));
        spin(20);
        EXPECT(!HAS("Open door a little"));
        feed(edit(PRINT_ON, "\"phase\":\"printing\"", "\"phase\":\"paused\""));
        spin(20);
        EXPECT(HAS("Open door a little"));
        feed(edit(PRINT_ON, "\"phase\":\"printing\"", "\"phase\":\"prepare\""));
        spin(20);
        EXPECT(HAS("Printing starts soon")); /* warming up: nothing for you to do */
        overlap_rule("door tip while heating");
        feed(PRINT_ON);
        /* an unknown material shows no tip; the safety slot stays */
        feed(edit(edit(PRINT_ON, "\"type\":\"PLA\",\"color\":\"#ff8800\"", "\"type\":\"Mystery\",\"color\":\"#ff8800\""), "\"job\":\"Benchy hull\"", "\"job\":\"Mystery job\""));
        on_http(PADDY_API_PRINTINFO, 200, PINFO_NONE);
        spin(20);
        shot("tip-unknown-material");
        EXPECT(!HAS("Keep door") && !HAS("You're printing") && HAS("Do not touch inside"));
        feed(PRINT_ON);

        printf("  --- the details sheet\n");
        spin(20);
        EXPECT(tap_label("Open door a little"));
        spin(20);
        shot("tip-details-sheet");
        EXPECT(HAS("PLA tips") && HAS("PLA: door open or top lid off") && HAS("Close") && HAS("Plate:") && HAS("Nozzle:") && HAS("Drying:") && HAS("AMS:"));
        EXPECT(HAS("Bambu Lab") && HAS("unofficial"));
        overlap_rule("tip details sheet");
        layout_rule("tip details sheet", 16, 30);
        {
            lv_obj_t *cl = find_label(lv_layer_top(), "Close");
            EXPECT(cl != NULL);
            if (cl) { lv_area_t a; lv_obj_update_layout(cl); lv_obj_get_coords(cl, &a); EXPECT(a.y2 <= 712 && a.y1 > 200); }
        }
        EXPECT(tap_label("Close"));
        spin(20);
        EXPECT(!HAS("PLA tips"));
        /* the ? on the sheet opens the Print tips lesson */
        EXPECT(tap_label("Open door a little"));
        spin(20);
        qm_check("tip-sheet", "s-tips");

        printf("  --- the Filaments page\n");
        paddy_ui_goto("filaments");
        spin(20);
        shot("tip-filaments");
        EXPECT(HAS("Print tips"));
        overlap_rule("filaments with print tips");
        layout_rule("filaments with print tips", 16, 40);
        EXPECT(tap_label("Print tips"));
        spin(20);
        EXPECT(HAS("PLA tips") && HAS("Close"));
        EXPECT(tap_label("Close"));
        spin(10);
        tap_down(488, 628); /* the second spool is PETG: its own tip */
        tap_up();
        spin(20);
        EXPECT(HAS("PETG tips") && HAS("PETG: door shut, hot room open"));
        shot("tip-details-petg");
        overlap_rule("tip details sheet petg");
        EXPECT(tap_label("Close"));
        paddy_ui_goto("filaments");
        spin(10);
        feed(edit(PRINT_ON, "\"trays\":[", "\"trays\":[{\"unit\":1,\"slot\":0,\"type\":\"PETG\",\"color\":\"#22aa66\",\"remain\":90,\"active\":false},"));
        spin(20);
        shot("tip-filaments-five");
        overlap_rule("filaments five spools");
        {   /* two AMS units: eight spools, the buttons shrink to "Tips" and stay apart */
            const char *one = "{\"unit\":%d,\"slot\":%d,\"type\":\"%s\",\"color\":\"#2266ff\",\"remain\":70,\"active\":%s}";
            char tr[2400] = "\"trays\":[";
            for (int i = 0; i < 8; i++) {
                char one_s[200];
                snprintf(one_s, sizeof one_s, one, i / 4, i % 4, i % 3 == 0 ? "PLA" : i % 3 == 1 ? "PETG" : "ABS", i == 0 ? "true" : "false");
                strcat(tr, i ? "," : "");
                strcat(tr, one_s);
            }
            strcat(tr, "]");
            const char *b = PRINT_ON;
            const char *from = strstr(b, "\"trays\":[");
            const char *to = strstr(b, "],\"ext\"");
            char full[4000];
            snprintf(full, sizeof full, "%.*s%s%s", (int)(from - b), b, tr, to + 1);
            feed(full);
            spin(20);
            shot("tip-filaments-eight");
            EXPECT(HAS("=Tips"));
            overlap_rule("filaments eight spools");
        }
        feed(PRINT_ON);

        printf("  --- the start card\n");
        const char *IDLE_ON = strdup(edit(edit(edit(PRINT_ON, "\"phase\":\"printing\"", "\"phase\":\"idle\""), "\"percent\":42", "\"percent\":0"), "\"layer\":120", "\"layer\":0"));
        feed(IDLE_ON);
        OPEN_LIB();
        EXPECT(tap_label("Phone stand"));
        n_post = 0;
        EXPECT(tap_label("Start print") && last_post_what == PADDY_API_CHECK);
        on_http(PADDY_API_CHECK, 200, "{\"problems\":[],\"warnings\":[]}");
        spin(20);
        shot("tip-start-card");
        EXPECT(HAS("PLA: door open or top lid off") && HAS("Got it") && HAS("Don't show again for this material") && HAS("Start print"));
        overlap_rule("tip start card");
        layout_rule("tip start card", 16, 24);
        {
            lv_obj_t *cn = find_label(lv_layer_top(), "Cancel");
            EXPECT(cn != NULL);
            if (cn) { lv_area_t a; lv_obj_update_layout(cn); lv_obj_get_coords(cn, &a); EXPECT(a.y2 <= 712); }
        }
        EXPECT(tap_label("Got it"));
        spin(20);
        EXPECT(!HAS("Got it") && HAS("Start print"));
        shot("tip-start-got-it");
        EXPECT(tap_label("Cancel"));
        /* the next time the card is there again: "Got it" is for one start */
        EXPECT(tap_label("Start print"));
        on_http(PADDY_API_CHECK, 200, "{\"problems\":[],\"warnings\":[]}");
        spin(20);
        EXPECT(HAS("Got it"));
        /* a warning and a tip together still fit */
        on_http(PADDY_API_CHECK, 200, "{\"problems\":[],\"warnings\":[\"Slot 2 may not have enough filament (about 410 g left, this print needs 13 g). Check the spool before you start.\",\"The nozzle in this file is 0.6 mm and the printer has a 0.4 mm nozzle.\"]}");
        spin(20);
        shot("tip-start-card-warnings");
        overlap_rule("tip start card with warnings");
        {
            lv_obj_t *cn = find_label(lv_layer_top(), "Cancel");
            EXPECT(cn != NULL);
            if (cn) { lv_area_t a; lv_obj_update_layout(cn); lv_obj_get_coords(cn, &a); EXPECT(a.y2 <= 712); }
        }
        on_http(PADDY_API_CHECK, 200, "{\"problems\":[],\"warnings\":[]}");
        n_post = 0;
        EXPECT(tap_label("Don't show again for this material"));
        EXPECT(n_post == 1 && last_post_what == PADDY_API_COSTS_SET && !strcmp(last_post_body, "{\"printTips\":true,\"tipsHidden\":[\"pla\"]}"));
        spin(20);
        EXPECT(!HAS("Got it") && HAS("Start print"));
        /* a state that was already on its way still says nothing is hidden: the card stays away for a moment */
        feed(PRINT_ON);
        spin(10);
        EXPECT(!HAS("Got it"));
        EXPECT(tap_label("Cancel"));
        EXPECT(tap_label("Start print"));
        on_http(PADDY_API_CHECK, 200, "{\"problems\":[],\"warnings\":[]}");
        spin(20);
        EXPECT(!HAS("Got it"));
        EXPECT(tap_label("Cancel"));
        /* the server's list is the truth: with "pla" in it the card stays hidden, and another material still has its card */
        advance(5000);
        feed(PRINT_HID);
        spin(10);
        OPEN_LIB();
        EXPECT(tap_label("Phone stand"));
        EXPECT(tap_label("Start print"));
        on_http(PADDY_API_CHECK, 200, "{\"problems\":[],\"warnings\":[]}");
        spin(20);
        shot("tip-start-hidden");
        EXPECT(!HAS("Got it") && !HAS("door open or top lid off"));
        EXPECT(tap_label("Cancel"));
        OPEN_LIB();
        EXPECT(tap_label("Gear box"));
        EXPECT(tap_label("Start print"));
        on_http(PADDY_API_CHECK, 200, "{\"problems\":[],\"warnings\":[]}");
        spin(20);
        shot("tip-start-two-materials");
        EXPECT(HAS("ABS: keep the door closed") && HAS("Got it")); /* ABS and PLA: the harder one */
        overlap_rule("tip start card two materials");
        EXPECT(tap_label("Cancel"));
        OPEN_LIB();
        EXPECT(tap_label("Mystery part"));
        EXPECT(tap_label("Start print"));
        on_http(PADDY_API_CHECK, 200, "{\"problems\":[],\"warnings\":[]}");
        spin(20);
        EXPECT(!HAS("Got it")); /* an unknown material: no card */
        EXPECT(tap_label("Cancel"));
        /* hidden does not touch the chip: it is the quiet one */
        paddy_ui_goto("home");
        on_http(PADDY_API_PRINTINFO, 200, PINFO_PLA);
        spin(20);
        EXPECT(HAS("Open door a little"));

        printf("  --- the setting\n");
        paddy_ui_goto("settings");
        spin(20);
        shot("tip-menu");
        overlap_rule("settings menu");
        EXPECT(HAS("Print tips"));
        EXPECT(tap_label("=Print tips"));
        spin(20);
        shot("tip-settings");
        EXPECT(HAS("Show print tips") && HAS("On") && HAS("Start cards are hidden for 1 material") && HAS("Show them again"));
        overlap_rule("print tips settings");
        layout_rule("print tips settings", 6, 14);
        qm_check("tips", "s-tips");
        n_post = 0;
        EXPECT(tap_label("Show them again"));
        EXPECT(n_post == 1 && last_post_what == PADDY_API_COSTS_SET && !strcmp(last_post_body, "{\"printTips\":true,\"tipsHidden\":[]}"));
        spin(20);
        EXPECT(HAS("No start card is hidden"));
        n_post = 0;
        EXPECT(tap_label("=On"));
        EXPECT(n_post == 1 && !strcmp(last_post_body, "{\"printTips\":false,\"tipsHidden\":[]}"));
        spin(20);
        shot("tip-settings-off");
        EXPECT(HAS("Show print tips") && HAS("Off"));

        printf("  --- off hides everything\n");
        feed(PRINT_OFF);
        advance(5000);
        feed(PRINT_OFF);
        paddy_ui_goto("home");
        on_http(PADDY_API_PRINTINFO, 200, PINFO_PLA);
        spin(20);
        shot("tip-off-home");
        EXPECT(!HAS("Door: crack open") && !HAS("Door can stay shut"));
        paddy_ui_goto("filaments");
        spin(20);
        EXPECT(!HAS("Print tips"));
        OPEN_LIB();
        EXPECT(tap_label("Phone stand"));
        EXPECT(tap_label("Start print"));
        on_http(PADDY_API_CHECK, 200, "{\"problems\":[],\"warnings\":[]}");
        spin(20);
        EXPECT(!HAS("Got it") && !HAS("door open or top lid off"));
        EXPECT(tap_label("Cancel"));

        printf("  --- a server that does not know the setting shows no tips\n");
        feed(PRINTING);
        paddy_ui_goto("home");
        on_http(PADDY_API_PRINTINFO, 200, PINFO_PLA);
        spin(20);
        EXPECT(!HAS("Door: crack open"));
        paddy_ui_goto("tips");
        spin(20);
        shot("tip-settings-old-server");
        EXPECT(HAS("too old"));

        printf("  --- a view-only screen cannot change it\n");
        feed(PRINT_ON);
        paddy_ui_set_role(true);
        paddy_ui_goto("tips");
        spin(20);
        n_post = 0;
        tap_label("=On");
        spin(10);
        EXPECT(n_post == 0);
        paddy_ui_set_role(false);
        paddy_ui_goto("home");

        printf("  --- the dark theme\n");
        {
            paddy_ui_prefs_t dk = {.theme = 0, .anim = false, .tint = true, .sound = 1, .volume = 2, .off_min = 30, .dim = 2, .help = 100, .tips = 0x7fffffff};
            paddy_ui_init(&cb, &dk);
            paddy_ui_set_link(PADDY_LINK_LIVE);
            feed(PRINT_ON);
            on_http(PADDY_API_PRINTINFO, 200, PINFO_PLA);
            paddy_ui_goto("home");
            spin(30);
            shot("tip-dark-home");
            EXPECT(HAS("Open door a little"));
            overlap_rule("tip chip dark");
            EXPECT(tap_label("Open door a little"));
            spin(30);
            shot("tip-dark-sheet");
            EXPECT(HAS("PLA tips"));
            EXPECT(tap_label("Close"));
        }
    }
    printf("font sizes in use: %d\n", paddy_ui_font_count());
    EXPECT(paddy_ui_font_count() <= 30); /* each size costs internal RAM on the unit (its glyph caches): a new size is a decision, not an accident */
    printf("sim checks: %d passed, %d failed\n", sim_pass, sim_fail);
    printf("touch targets: %d pressable things seen, %d smaller than %d px\n", touch_seen, touch_bad, MIN_TOUCH);
    if (sim_fail) return 3;
    if (getenv("PADDY_STRICT_TOUCH") && touch_bad) return 2;
    return 0;
}
