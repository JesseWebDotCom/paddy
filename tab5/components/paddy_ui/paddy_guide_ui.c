/* See paddy_guide_ui.h. One-shot timers and lv_anim only, no per-frame callbacks (tab5/LESSONS.md). */
#include "paddy_guide_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 1280
#define PADX 44
#define TIP_MS 15000

/* the text color that reads on a filled card: white or near-black, whichever has more contrast with the fill (WCAG luminance) */
static double gu_lin(int v) { double c = v / 255.0; return c <= 0.03928 ? c / 12.92 : __builtin_pow((c + 0.055) / 1.055, 2.4); }
static lv_color_t on_fill(lv_color_t f) {
    double l = 0.2126 * gu_lin(f.red) + 0.7152 * gu_lin(f.green) + 0.0722 * gu_lin(f.blue);
    return (1.05 / (l + 0.05)) >= ((l + 0.05) / 0.06) ? lv_color_hex(0xffffff) : lv_color_hex(0x1c1020);
}

static struct {
    paddy_guide_env_t *env;
    lv_obj_t *tip;
    lv_timer_t *timer;
    char key[48];
    int shown_tip;
    char last_mode[12];
} G;

static void on_btn(lv_event_t *e);
enum { GB_TIPGO = 10, GB_TIPX = 11 }; /* the tip's own buttons; PADDY_GUIDE_GO and _LESSON are the others */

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

static lv_obj_t *label(lv_obj_t *p, const char *t, int px, lv_color_t c, int x, int y, int w, bool wrap) {
    lv_obj_t *l = lv_label_create(p);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_label_set_text(l, t);
#ifdef PADDY_TEXT_AUDIT
    if (px < 26 && t && t[0]) fprintf(stderr, "TEXT %d|guide|%s\n", px, t);
#endif
    lv_obj_set_style_text_font(l, G.env->font(px), 0);
    lv_obj_set_style_text_color(l, c, 0);
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, wrap ? LV_LABEL_LONG_MODE_WRAP : LV_LABEL_LONG_MODE_DOTS);
    if (!wrap) lv_obj_set_height(l, G.env->font(px)->line_height);
    lv_obj_set_pos(l, x, y);
    return l;
}

/* a pressable box; what and arg travel in the event */
typedef struct { int what; char target[24]; int card; } gb_t;
static gb_t gb_pool[64], tip_pool[2];
static int gb_n, tip_n;
static bool tip_mode; /* the tip's buttons keep their data while pages rebuild, so they have a pool of their own */

static gb_t *newgb(void) {
    if (tip_mode) return &tip_pool[tip_n++ & 1];
    if (gb_n >= (int)(sizeof gb_pool / sizeof gb_pool[0])) gb_n = 0;
    return &gb_pool[gb_n++];
}

static lv_obj_t *press(lv_obj_t *p, int x, int y, int w, int h, int what, const char *target, int card) {
    lv_obj_t *o = holder(p, x, y, w, h);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    gb_t *b = newgb();
    b->what = what;
    snprintf(b->target, sizeof b->target, "%s", target ? target : "");
    b->card = card;
    lv_obj_add_event_cb(o, on_btn, LV_EVENT_CLICKED, b);
    return o;
}

/* kind 0 plain, 1 primary, 2 outline */
static lv_obj_t *button(lv_obj_t *p, int x, int y, int w, int h, const char *text, int px, int kind, int what, const char *target, int card) {
    const paddy_help_pal_t *c = &G.env->pal;
    lv_obj_t *o = press(p, x, y, w, h, what, target, card);
    lv_obj_set_style_radius(o, 26, 0);
    if (kind == 2) {
        lv_obj_set_style_border_width(o, 3, 0);
        lv_obj_set_style_border_color(o, c->line, 0);
    } else {
        lv_color_t bg = kind == 1 ? c->acc : c->card2;
        lv_obj_set_style_bg_color(o, bg, 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(o, lv_color_mix(lv_color_hex(0), bg, 40), LV_STATE_PRESSED);
    }
    lv_obj_t *l = lv_label_create(o);
    lv_label_set_text(l, text);
#ifdef PADDY_TEXT_AUDIT
    if (px < 26 && text && text[0]) fprintf(stderr, "TEXT %d|guide-btn|%s\n", px, text);
#endif
    lv_obj_set_style_text_font(l, G.env->font(px), 0);
    lv_obj_set_style_text_color(l, kind == 1 ? lv_color_hex(0xffffff) : c->text, 0);
    lv_obj_center(l);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

/* ---------- the front page ---------- */

int paddy_guide_ui_idle(lv_obj_t *r, const paddy_guide_facts_t *f, int midy, const char *filament) {
    const paddy_help_pal_t *p = &G.env->pal;
    paddy_guide_ready_t rd = paddy_guide_ready(f);
    bool notready = !f->online || (f->doorcap && f->door) || f->filament == 0;
    int x = 344, w = W - PADX - x;
    label(r, notready ? "Not ready yet" : "Ready", 80, p->text, x, midy - 6, w, false);
    label(r, rd.say, 32, p->text, x + 4, midy + 94, w, false);
    int whaty = midy + 140;
    int by = midy + 186;
    if (rd.go && !rd.fix) { /* ready: find something to print, or open the library on the screen */
        int pw = w * 3 / 5;
        button(r, x, by, pw, 100, "Find something to print", 36, 1, PADDY_GUIDE_GO, "find", 0);
        button(r, x + pw + 20, by, w - pw - 20, 100, "Library", 34, 2, PADDY_GUIDE_GO, "library", 0);
    } else if (rd.go && rd.fix) {
        int pw = w * 2 / 3;
        button(r, x, by, pw, 100, rd.button, 36, 1, PADDY_GUIDE_GO, rd.go, 0);
        button(r, x + pw + 20, by, w - pw - 20, 100, "How?", 34, 2, PADDY_GUIDE_LESSON, rd.fix, 0);
    } else {
        button(r, x, by, w, 100, rd.button, 36, 1, PADDY_GUIDE_LESSON, rd.fix, 0);
    }
    /* the checks */
    int n = 0, idx[8];
    paddy_guide_check_t ck[8];
    for (int i = 0; i < paddy_guide_check_count() && i < 8; i++) {
        ck[i] = paddy_guide_check(i, f);
        if (ck[i].state == PADDY_CHECK_BAD) idx[n++] = i; /* only what needs doing: a quiet page says Ready and nothing else */
    }
    int cy = midy + 306, gap = 16, cw = n ? (W - 2 * PADX - gap * (n - 1)) / n : 0;
    for (int k = 0; k < n; k++) {
        int i = idx[k], cx = PADX + k * (cw + gap);
        bool bad = ck[i].state == PADDY_CHECK_BAD;
        lv_obj_t *card = bad ? press(r, cx, cy, cw, 104, ck[i].go && ck[i].go[0] ? PADDY_GUIDE_GO : PADDY_GUIDE_LESSON,
                                     ck[i].go && ck[i].go[0] ? ck[i].go : ck[i].fix, 0)
                             : holder(r, cx, cy, cw, 104);
        lv_obj_set_style_bg_color(card, bad ? p->warnbg : p->card, 0);
        lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(card, 28, 0);
        if (bad) {
            lv_obj_set_style_border_width(card, 3, 0);
            lv_obj_set_style_border_color(card, p->warn, 0);
        }
        label(card, bad ? LV_SYMBOL_WARNING : LV_SYMBOL_OK, 34, bad ? p->warn : p->ok, 18, bad ? 30 : 30, 44, false);
        char txt[48];
        paddy_guide_check_text(i, !bad, filament, f->notices, txt, sizeof txt);
        if (!bad) label(card, ck[i].name, 26, p->dim, 70, 10, cw - 84, false);
        label(card, txt, 28, p->text, 70, bad ? 10 : 46, cw - 84, false);
        if (bad) label(card, "Show me how", 26, p->warn, 70, 56, cw - 84, false);
    }
    return whaty;
}

/* ---------- the step bar ---------- */

bool paddy_guide_ui_bar(lv_obj_t *r, int y, const paddy_guide_facts_t *f) {
    const char *todo = 0, *why = 0;
    int cur = paddy_guide_step(f, &todo, &why);
    if (cur < 0) return false;
    const paddy_help_pal_t *p = &G.env->pal;
    lv_obj_t *bar = box(r, PADX, y, W - 2 * PADX, 84, p->card, 28);
    int n = paddy_guide_step_count(), sw = 62, x = 22;
    for (int i = 0; i < n; i++) {
        box(bar, x + i * (sw + 8), 18, sw, 10, i == cur ? p->acc : i < cur ? p->dim : p->line, 5);
        if (i == cur) { /* only the step you are on is named: the others are just a count */
            lv_obj_t *l = label(bar, paddy_guide_step_label(i), 26, p->text, x + i * (sw + 8) - 30, 34, sw + 60, false);
            lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        }
    }
    int tx = x + n * (sw + 8) + 20;
    label(bar, todo, 28, p->text, tx, 4, W - 2 * PADX - tx - 16, false);
    label(bar, why, 24, p->dim, tx, 46, W - 2 * PADX - tx - 16, false);
    return true;
}

/* ---------- a hint line inside a sheet or screen ---------- */

bool paddy_guide_ui_hint(lv_obj_t *p, int x, int y, int w, const paddy_guide_facts_t *f) {
    const char *todo = 0, *why = 0;
    if (paddy_guide_step(f, &todo, &why) < 0) return false;
    const paddy_help_pal_t *c = &G.env->pal;
    lv_obj_t *t = label(p, todo, 28, c->text, x, y, w, true);
    lv_obj_update_layout(t);
    label(p, why, 26, c->dim, x, y + lv_obj_get_height(t) + 4, w, true);
    return true;
}

/* ---------- QR codes ---------- */

#include "paddy_qr.h"

typedef struct { lv_image_dsc_t dsc; uint8_t *buf; } qr_img_t;

static void qr_free(lv_event_t *e) {
    qr_img_t *q = lv_event_get_user_data(e);
    lv_free(q->buf);
    lv_free(q);
}

lv_obj_t *paddy_guide_ui_qr(lv_obj_t *p, int x, int y, int box, const char *text) {
    static uint8_t modules[PADDY_QR_MAX_SIZE * PADDY_QR_MAX_SIZE];
    int size = paddy_qr_encode(text, modules);
    if (!size) return NULL;
    int dim = size + 8, scale = box / dim; /* four light modules all around, the quiet zone a scanner needs */
    if (scale < 2) scale = 2;
    int px = dim * scale, stride = (px + 7) / 8;
    qr_img_t *q = lv_malloc(sizeof *q);
    q->buf = lv_malloc(8 + (size_t)stride * px);
    if (!q->buf) { lv_free(q); return NULL; }
    memset(q->buf, 0, 8 + (size_t)stride * px);
    /* a two color palette (white, black), then one bit per pixel */
    memset(q->buf, 0xFF, 4);
    q->buf[4] = q->buf[5] = q->buf[6] = 0x00;
    q->buf[7] = 0xFF;
    uint8_t *bits = q->buf + 8;
    for (int my = 0; my < size; my++)
        for (int mx = 0; mx < size; mx++) {
            if (!modules[my * size + mx]) continue;
            for (int dy = 0; dy < scale; dy++) {
                int yy = (my + 4) * scale + dy;
                for (int dx = 0; dx < scale; dx++) {
                    int xx = (mx + 4) * scale + dx;
                    bits[yy * stride + xx / 8] |= (uint8_t)(0x80 >> (xx % 8));
                }
            }
        }
    memset(&q->dsc, 0, sizeof q->dsc);
    q->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    q->dsc.header.cf = LV_COLOR_FORMAT_I1;
    q->dsc.header.w = (uint32_t)px;
    q->dsc.header.h = (uint32_t)px;
    q->dsc.header.stride = (uint32_t)stride;
    q->dsc.data = q->buf;
    q->dsc.data_size = (uint32_t)(8 + (size_t)stride * px);
    lv_obj_t *img = lv_image_create(p);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
    lv_image_set_src(img, &q->dsc);
    lv_obj_set_pos(img, x + (box - px) / 2, y + (box - px) / 2);
    lv_obj_add_event_cb(img, qr_free, LV_EVENT_DELETE, q);
    return img;
}

/* ---------- Find something to print ---------- */

void paddy_guide_ui_find(lv_obj_t *r, int x0, int pw, const paddy_site_t *sites, int n, const char *send_url) {
    const paddy_help_pal_t *c = &G.env->pal;
    lv_obj_t *intro = label(r, "Scan to pick a model on your phone. Download the file, then scan the last code to send it here.", 24, c->dim,
                            x0 + 8, 100, pw - 16, true);
    (void)intro;
    /* three codes across and two down: each card keeps a code big enough for a phone to read and its name under it */
    int cards = n + 1, cols = 3, gap = 18, cw = (pw - gap * (cols - 1)) / cols, ch = 236, y0 = 168;
    for (int i = 0; i < cards; i++) {
        bool send = i == n;
        int x = x0 + (i % cols) * (cw + gap), y = y0 + (i / cols) * (ch + gap), q = 150;
        lv_obj_t *card = box(r, x, y, cw, ch, send ? c->acc : c->card, 28);
        const char *text = send ? send_url : sites[i].url;
        int qx = (cw - q) / 2;
        box(card, qx - 6, 6, q + 12, q + 12, lv_color_hex(0xffffff), 14);
        if (!text || !paddy_guide_ui_qr(card, qx, 12, q, text)) {
            lv_obj_t *l = label(card, "Too long for a QR code", 22, lv_color_hex(0x333333), qx + 6, q / 2 - 6, q - 12, true);
            lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        }
        /* the Send card is filled with the accent: its text is the color that reads on it (dark on a light accent, white on a deep one) */
        lv_color_t on = on_fill(c->acc);
        lv_color_t fg = send ? on : c->text, dim = send ? on : c->dim;
        lv_obj_t *nm = label(card, send ? "Send it to Paddy" : sites[i].name, 26, fg, 8, q + 22, cw - 16, true);
        lv_obj_set_style_text_align(nm, LV_TEXT_ALIGN_CENTER, 0);
        if (send) { /* a site's long note lives in the web app and the ? help: the cards keep one short line */
            lv_obj_t *nt = label(card, "Scan this one last", 22, dim, 8, q + 22 + 30, cw - 16, true);
            lv_obj_set_style_text_align(nt, LV_TEXT_ALIGN_CENTER, 0);
        }
    }
}

/* ---------- the library with nothing in it ---------- */

void paddy_guide_ui_empty(lv_obj_t *r, int y, const char *send_url, int indent) {
    const paddy_help_pal_t *c = &G.env->pal;
    label(r, "Nothing to print yet", 52, c->text, PADX + 4 + indent, y, 800, false);
    label(r, "There are four ways to add a file. Tap one to see how.", 30, c->dim, PADX + 6 + indent, y + 70, indent ? 820 : 860, false);
    static const struct { const char *sym, *title, *sub; } way[4] = {
        {LV_SYMBOL_UPLOAD, "Upload in Paddy", "On the web app"}, {LV_SYMBOL_DIRECTORY, "Bambu Studio", "Or Orca"},
        {LV_SYMBOL_SD_CARD, "Copy to the SD card", "Into the printer"}, {LV_SYMBOL_EYE_OPEN, "Find a model", "Scan a code"}};
    int gap = 16, w = (W - 2 * PADX - 3 * gap) / 4, cy = y + 210;
    if (send_url && send_url[0]) {
        paddy_guide_ui_qr(r, W - PADX - 190, y - 14, 190, send_url);
        lv_obj_t *cap = label(r, "Scan to send", 26, c->dim, W - PADX - 190, y + 176, 190, false);
        lv_obj_set_style_text_align(cap, LV_TEXT_ALIGN_CENTER, 0);
    }
    for (int i = 0; i < 4; i++) {
        int x = PADX + i * (w + gap);
        lv_obj_t *b = i < 3 ? press(r, x, cy, w, 200, PADDY_GUIDE_LESSON, "fix-nofiles", i) : press(r, x, cy, w, 200, PADDY_GUIDE_GO, "find", 0);
        lv_obj_set_style_bg_color(b, c->card, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(b, 28, 0);
        lv_obj_set_style_bg_color(b, lv_color_mix(lv_color_hex(0), c->card, 40), LV_STATE_PRESSED);
        lv_obj_t *ic = label(b, way[i].sym, 48, c->acc, 0, 24, w, false);
        lv_obj_set_style_text_align(ic, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_t *t = label(b, way[i].title, 28, c->text, 0, 104, w, false);
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_t *sb = label(b, way[i].sub, 26, c->dim, 0, 148, w, false);
        lv_obj_set_style_text_align(sb, LV_TEXT_ALIGN_CENTER, 0);
    }
}

/* ---------- show me how ---------- */

bool paddy_guide_ui_how(lv_obj_t *p, int x, int y, int w, int h, const paddy_guide_facts_t *f) {
    const char *text, *lesson;
    int card;
    if (!paddy_guide_stuck(f, &text, &lesson, &card)) return false;
    button(p, x, y, w, h, "Show me how", 32, 2, PADDY_GUIDE_LESSON, lesson, card);
    return true;
}

/* what to do about it, in one line, for the screens that have room */
const char *paddy_guide_ui_how_text(const paddy_guide_facts_t *f) {
    const char *text;
    return paddy_guide_stuck(f, &text, NULL, NULL) ? text : NULL;
}

/* ---------- tips ---------- */

static void tip_hide(void) {
    if (G.timer) { lv_timer_delete(G.timer); G.timer = NULL; }
    if (G.tip) lv_obj_add_flag(G.tip, LV_OBJ_FLAG_HIDDEN);
    G.shown_tip = -1;
}

static void tip_timeout(lv_timer_t *t) { (void)t; G.timer = NULL; tip_hide(); }

static void fade_exec(void *o, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)o, (lv_opa_t)v, 0); }

static void retire(int tip) {
    G.env->tips_retired |= 1 << tip;
    if (G.env->save) G.env->save("tips", G.env->tips_retired, G.env->user);
}

static void tip_show(int tip, bool top) {
    const paddy_help_pal_t *p = &G.env->pal;
    const char *id, *text, *lesson;
    int card;
    paddy_guide_tip_info(tip, &id, &text, &lesson, &card, NULL);
    lv_obj_clean(G.tip);
    tip_mode = true;
    tip_n = 0;
    int x = top ? 388 : PADX, y = top ? 24 : 476, w = top ? 458 : W - 2 * PADX, h = top ? 88 : 92;
    lv_obj_set_pos(G.tip, 0, 0);
    lv_obj_t *body = box(G.tip, x, y, w - 100, h, p->card2, 28);
    lv_obj_set_style_border_width(body, 3, 0);
    lv_obj_set_style_border_color(body, p->acc, 0);
    lv_obj_add_flag(body, LV_OBJ_FLAG_CLICKABLE);
    gb_t *b = newgb();
    b->what = GB_TIPGO;
    snprintf(b->target, sizeof b->target, "%d", tip);
    b->card = 0;
    lv_obj_add_event_cb(body, on_btn, LV_EVENT_CLICKED, b);
    lv_obj_t *i = box(body, 16, (h - 44) / 2 - 3, 44, 44, p->acc, LV_RADIUS_CIRCLE);
    label(i, "i", 28, lv_color_hex(0xffffff), 0, 3, 44, false);
    lv_obj_set_style_text_align(lv_obj_get_child(i, 0), LV_TEXT_ALIGN_CENTER, 0);
    int fs = top ? 20 : 28, tw = w - 100 - 16 - 60 - 20 - (top ? 16 : 190);
    lv_obj_t *t = label(body, text, fs, p->text, 76, top ? 10 : 12, tw, true);
    lv_obj_set_height(t, h - 20);
    if (!top) label(body, "Show me", 26, p->acc, w - 100 - 170, 26, 160, false);
    lv_obj_t *x_ = press(G.tip, x + w - 88, y, 88, h, GB_TIPX, "", tip);
    lv_obj_set_style_bg_color(x_, p->card2, 0);
    lv_obj_set_style_bg_opa(x_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(x_, 28, 0);
    lv_obj_set_style_border_width(x_, 3, 0);
    lv_obj_set_style_border_color(x_, p->line, 0);
    lv_obj_t *xl = lv_label_create(x_);
    lv_label_set_text(xl, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_font(xl, G.env->font(34), 0);
    lv_obj_set_style_text_color(xl, p->text, 0);
    lv_obj_center(xl);
    lv_obj_remove_flag(xl, LV_OBJ_FLAG_CLICKABLE);
    tip_mode = false;
    lv_obj_remove_flag(G.tip, LV_OBJ_FLAG_HIDDEN);
    if (G.env->animate) {
        lv_obj_set_style_opa(G.tip, LV_OPA_TRANSP, 0);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, G.tip);
        lv_anim_set_exec_cb(&a, fade_exec);
        lv_anim_set_values(&a, 0, 255);
        lv_anim_set_duration(&a, 400);
        lv_anim_start(&a);
    } else {
        lv_obj_set_style_opa(G.tip, LV_OPA_COVER, 0);
    }
    if (G.timer) lv_timer_delete(G.timer);
    G.timer = lv_timer_create(tip_timeout, TIP_MS, NULL);
    lv_timer_set_repeat_count(G.timer, 1);
    G.shown_tip = tip;
}

void paddy_guide_ui_tick(const paddy_guide_facts_t *f, bool quiet) {
    if (!G.env) return;
    /* a print starting or finishing retires the tips that teach it */
    const char *m = f->mode ? f->mode : "";
    if (strncmp(m, G.last_mode, sizeof G.last_mode - 1)) {
        bool was_busy = !strcmp(G.last_mode, "printing") || !strcmp(G.last_mode, "heating") || !strcmp(G.last_mode, "paused");
        uint32_t mask = 0;
        if ((!strcmp(m, "printing") || !strcmp(m, "heating")) && !was_busy && G.last_mode[0]) mask |= paddy_guide_tips_retiring_on("started");
        if (!strcmp(m, "done") && G.last_mode[0]) mask |= paddy_guide_tips_retiring_on("finished");
        if (mask) {
            G.env->tips_retired |= (int)mask;
            if (G.env->save) G.env->save("tips", G.env->tips_retired, G.env->user);
        }
        snprintf(G.last_mode, sizeof G.last_mode, "%s", m);
    }
    if (quiet) { tip_hide(); return; }
    int t = paddy_guide_tip(f, (uint32_t)G.env->tips_retired);
    if (t < 0) { tip_hide(); G.key[0] = 0; return; }
    const char *id;
    paddy_guide_tip_info(t, &id, NULL, NULL, NULL, NULL);
    char key[48];
    snprintf(key, sizeof key, "%s|%s|%s", id, f->screen, m);
    if (!strcmp(key, G.key)) return; /* the same place: it stays up for its 15 seconds, then is gone */
    snprintf(G.key, sizeof G.key, "%s", key);
    int seen = (G.env->tips_seen >> (2 * t)) & 3;
    if (seen >= 3) { retire(t); tip_hide(); return; }
    G.env->tips_seen = (G.env->tips_seen & ~(3 << (2 * t))) | ((seen + 1) << (2 * t));
    if (G.env->save) G.env->save("tipn", G.env->tips_seen, G.env->user);
    tip_show(t, false); /* the same wide slot everywhere: the narrow top one could only hold 20 px text */
}

static void on_btn(lv_event_t *e) {
    gb_t *b = (gb_t *)lv_event_get_user_data(e);
    if (G.env->sound) G.env->sound(G.env->user);
    switch (b->what) {
    case PADDY_GUIDE_GO:
        if (G.env->act) G.env->act(PADDY_GUIDE_GO, b->target, 0, G.env->user);
        break;
    case PADDY_GUIDE_LESSON:
        if (G.env->act) G.env->act(PADDY_GUIDE_LESSON, b->target, b->card, G.env->user);
        break;
    case GB_TIPGO: {
        int t = atoi(b->target);
        const char *lesson;
        int card;
        paddy_guide_tip_info(t, NULL, NULL, &lesson, &card, NULL);
        tip_hide();
        if (G.env->act) G.env->act(PADDY_GUIDE_LESSON, lesson, card, G.env->user);
        break;
    }
    case GB_TIPX:
        retire(b->card);
        tip_hide();
        break;
    }
}

void paddy_guide_ui_init(paddy_guide_env_t *env) {
    memset(&G, 0, sizeof G);
    G.env = env;
    G.shown_tip = -1;
    gb_n = tip_n = 0;
    G.tip = holder(lv_layer_top(), 0, 0, W, 720);
    lv_obj_add_flag(G.tip, LV_OBJ_FLAG_HIDDEN);
}
