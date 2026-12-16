/* Guided help screens. See paddy_help.h. Pure LVGL; the same file runs in the simulator.
 * Motion is lv_anim only, one animation per moving shape, no per-frame callbacks (tab5/LESSONS.md). */
#include "paddy_help.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "paddy_lessons.h"

#define W 1280
#define H 720
#define PADX 44
#define K 2 /* a picture is drawn on a 320 by 200 canvas, at twice that size */
#define ART_X PADX
#define ART_Y 136
#define ART_W 640
#define ART_H 400

enum { HB_CLOSE, HB_BACK, HB_NEXT, HB_AGAIN, HB_LESSON, HB_SKIP, HB_GO };
enum { M_CARD, M_LIST, M_WELCOME };

typedef struct { lv_obj_t *o; const help_el_t *e; int bx, by, bw, bh; } shape_t;

static struct {
    paddy_help_env_t *env;
    lv_obj_t *layer, *art;
    int mode, lesson, card;
    bool tour;
    int x0, y0;
    bool down;
    shape_t shape[48];
    int nshape;
} G;

static lv_color_t color(int c) {
    const paddy_help_pal_t *p = &G.env->pal;
    switch (c) {
    case HC_TEXT: return p->text;
    case HC_DIM: return p->dim;
    case HC_CARD: return p->card;
    case HC_CARD2: return p->card2;
    case HC_LINE: return p->line;
    case HC_ACC: return p->acc;
    case HC_OK: return p->ok;
    case HC_WARN: return p->warn;
    case HC_ERR: return p->err;
    case HC_WARNBG: return p->warnbg;
    case HC_ERRBG: return p->errbg;
    case HC_DNGBG: return p->dngbg;
    case HC_WHITE: return lv_color_hex(0xffffff);
    case HC_BODY: return lv_color_hex(0x4b5160);
    case HC_BODY2: return lv_color_hex(0x3a3f4a);
    case HC_GLASS: return lv_color_hex(0x1b1e24);
    case HC_RAIL: return lv_color_hex(0x6b7280);
    case HC_STEEL: return lv_color_hex(0xaab2bf);
    case HC_PLA: return lv_color_hex(0xff8a1f);
    default: return lv_color_hex(0xf0c8a0);
    }
}

static const lv_font_t *font(int px) { return G.env->font(px); }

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

static lv_obj_t *label(lv_obj_t *p, const char *t, int px, lv_color_t c, int x, int y, int w, lv_text_align_t al, bool wrap) {
    lv_obj_t *l = lv_label_create(p);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_label_set_text(l, t);
#ifdef PADDY_TEXT_AUDIT
    if (px < 26 && t && t[0]) fprintf(stderr, "TEXT %d|help|%s\n", px, t);
#endif
    lv_obj_set_style_text_font(l, font(px), 0);
    lv_obj_set_style_text_color(l, c, 0);
    lv_obj_set_style_text_align(l, al, 0);
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, wrap ? LV_LABEL_LONG_MODE_WRAP : LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_pos(l, x, y);
    return l;
}

static void on_btn(lv_event_t *e);

/* kind: 0 plain, 1 primary, 2 outline */
static lv_obj_t *button(lv_obj_t *p, int x, int y, int w, int h, const char *text, int px, int kind, int what, int arg, bool enabled) {
    const paddy_help_pal_t *c = &G.env->pal;
    lv_obj_t *o = holder(p, x, y, w, h);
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
    if (text && text[0]) {
        lv_obj_t *l = lv_label_create(o);
        lv_label_set_text(l, text);
#ifdef PADDY_TEXT_AUDIT
        if (px < 26 && text && text[0]) fprintf(stderr, "TEXT %d|help-btn|%s\n", px, text);
#endif
        lv_obj_set_style_text_font(l, font(px), 0);
        lv_obj_set_style_text_color(l, kind == 1 ? lv_color_hex(0xffffff) : c->text, 0);
        lv_obj_center(l);
        lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    }
    if (!enabled) {
        lv_obj_set_style_opa(o, LV_OPA_30, 0);
    } else {
        lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(o, on_btn, LV_EVENT_CLICKED, (void *)(intptr_t)(what * 1000 + arg));
    }
    return o;
}

/* ---------- pictures ---------- */

static int quant(int px) {
    static const int sz[] = {24, 28, 32, 36, 40, 48, 60, 72, 112};
    int best = sz[0];
    for (unsigned i = 0; i < sizeof sz / sizeof sz[0]; i++)
        if (px >= sz[i] - 2) best = sz[i];
    return best;
}

static void anim_exec(void *var, int32_t v) {
    lv_obj_t *o = (lv_obj_t *)var;
    shape_t *s = NULL;
    for (int i = 0; i < G.nshape; i++)
        if (G.shape[i].o == o) { s = &G.shape[i]; break; }
    if (!s) return;
    const help_el_t *e = s->e;
    switch (e->at) {
    case HA_MOVE:
        lv_obj_set_pos(o, s->bx + e->a0 * K * v / 100, s->by + e->a1 * K * v / 100);
        break;
    case HA_FADE:
        lv_obj_set_style_opa(o, (lv_opa_t)(v * 255 / 100), 0);
        break;
    case HA_SCALE: {
        int w = s->bw * v / 100, h = s->bh * v / 100;
        lv_obj_set_size(o, w, h);
        lv_obj_set_pos(o, s->bx + (s->bw - w) / 2, s->by + (s->bh - h) / 2);
        break;
    }
    case HA_GROWX:
        lv_obj_set_width(o, s->bw * v / 100);
        break;
    }
}

static void make_shape(lv_obj_t *p, const help_el_t *e) {
    lv_obj_t *o;
    int bx, by, bw, bh;
    lv_color_t c = color(e->c);
    if (e->k == HK_RECT) {
        bx = e->x * K; by = e->y * K; bw = e->w * K; bh = e->h * K;
        o = box(p, bx, by, bw, bh, c, e->rx * K);
    } else if (e->k == HK_CIRCLE) {
        bw = bh = e->w * 2 * K; bx = (e->x - e->w) * K; by = (e->y - e->w) * K;
        o = box(p, bx, by, bw, bh, c, LV_RADIUS_CIRCLE);
    } else if (e->k == HK_TEXT) {
        int px = quant(e->h * K), tw = 300 * K, cx = e->x * K, half = cx < ART_W - cx ? cx : ART_W - cx;
        if (tw / 2 > half) tw = 2 * half; /* the text box stays inside the picture (it was wider than the picture's edge for a label near it) */
        bx = cx - tw / 2; by = e->y * K; bw = tw; bh = px + 12;
        o = label(p, e->s, px, c, bx, by, tw, LV_TEXT_ALIGN_CENTER, false);
        lv_obj_set_height(o, bh);
    } else {
        return;
    }
    if (e->o != 100) lv_obj_set_style_opa(o, (lv_opa_t)(e->o * 255 / 100), 0);
    if (!e->at || G.nshape >= (int)(sizeof G.shape / sizeof G.shape[0])) return;
    shape_t *s = &G.shape[G.nshape++];
    s->o = o; s->e = e; s->bx = bx; s->by = by; s->bw = bw; s->bh = bh;

    int from = 0, to = 100;
    if (e->at == HA_FADE) { from = e->a0; to = e->a1; }
    if (e->at == HA_SCALE || e->at == HA_GROWX) to = e->a0, from = 100;
    if (!G.env->animate) { /* no motion: show the last position (a looping picture stays as it began) */
        if (!e->loop) anim_exec(o, to);
        return;
    }
    anim_exec(o, from);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_exec_cb(&a, anim_exec);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, e->ms);
    lv_anim_set_delay(&a, e->d);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    if (e->loop) {
        lv_anim_set_reverse_duration(&a, e->ms);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    }
    lv_anim_start(&a);
}

static void draw_scene(lv_obj_t *panel, int scene) {
    const help_scene_t *s = &HELP_SCENES[scene];
    for (int i = 0; i < s->n; i++) make_shape(panel, &s->el[i]);
}

/* ---------- screens ---------- */

static void build(void);

static void swipe_cb(lv_event_t *e) {
    lv_event_code_t c = lv_event_get_code(e);
    lv_indev_t *in = lv_indev_active();
    if (!in || G.mode != M_CARD) return;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    if (c == LV_EVENT_PRESSED) {
        G.x0 = p.x; G.y0 = p.y; G.down = true;
    } else if (c == LV_EVENT_RELEASED && G.down) {
        G.down = false;
        int dx = p.x - G.x0, dy = p.y - G.y0, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        if (ax >= 120 && ax >= 2 * ay) { /* 55 px of sideways movement is no tap; 120 px, mostly sideways, is a swipe */
            const help_lesson_t *l = &HELP_LESSONS[G.lesson];
            if (dx < 0 && G.card < l->n - 1) { G.card++; build(); }
            else if (dx > 0 && G.card > 0) { G.card--; build(); }
        }
    }
}

static void finish(int how) {
    lv_obj_add_flag(G.layer, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clean(G.layer);
    G.nshape = 0;
    G.mode = M_CARD;
    if (G.env->closed) G.env->closed(how, G.env->user);
}

static void top(const char *title) {
    label(G.layer, title, 46, G.env->pal.text, PADX, 24 + 20, 800, LV_TEXT_ALIGN_LEFT, false);
}

static void build_card(void) {
    const help_lesson_t *l = &HELP_LESSONS[G.lesson];
    const help_card_t *c = &l->card[G.card];
    const paddy_help_pal_t *p = &G.env->pal;
    top(l->title);
    char n[24];
    snprintf(n, sizeof n, "%d of %d", G.card + 1, l->n);
    label(G.layer, n, 32, p->dim, 900, 24 + 28, 220, LV_TEXT_ALIGN_RIGHT, false);
    button(G.layer, 1148, 24, 88, 88, LV_SYMBOL_CLOSE, 34, 0, HB_CLOSE, 0, true);

    G.art = box(G.layer, ART_X, ART_Y, ART_W, ART_H, p->card, 32);
    lv_obj_set_style_clip_corner(G.art, true, 0);
    G.nshape = 0;
    draw_scene(G.art, c->scene);

    int tx = ART_X + ART_W + 40, tw = W - PADX - tx;
    /* a long title wraps to two lines: the text starts under whatever height it took */
    lv_obj_t *tl = label(G.layer, c->title, 50, p->text, tx, ART_Y + 4, tw, LV_TEXT_ALIGN_LEFT, true);
    lv_obj_update_layout(tl);
    label(G.layer, c->text, 36, p->text, tx, ART_Y + 4 + lv_obj_get_height(tl) + 20, tw, LV_TEXT_ALIGN_LEFT, true);
    /* progress dots */
    int dx = tx;
    for (int i = 0; i < l->n; i++) {
        int w = i == G.card ? 40 : 16;
        box(G.layer, dx, ART_Y + ART_H - 24, w, 16, i == G.card ? p->acc : i < G.card ? p->dim : p->line, 8);
        dx += w + 12;
    }
    bool last = G.card == l->n - 1;
    int by = 584, bw = 380, gap = 26;
    button(G.layer, PADX, by, bw, 100, LV_SYMBOL_LEFT "  Back", 34, 0, HB_BACK, 0, G.card > 0);
    button(G.layer, PADX + bw + gap, by, bw, 100, LV_SYMBOL_REFRESH "  Show me again", 32, 2, HB_AGAIN, 0, true);
    button(G.layer, PADX + 2 * (bw + gap), by, bw, 100, last ? "Done  " LV_SYMBOL_OK : "Next  " LV_SYMBOL_RIGHT, 34, 1, HB_NEXT, 0, true);
}

static void build_list(void) {
    const paddy_help_pal_t *p = &G.env->pal;
    button(G.layer, PADX, 24, 88, 88, LV_SYMBOL_LEFT, 34, 0, HB_CLOSE, 0, true);
    label(G.layer, "Help", 46, p->text, PADX + 112, 24 + 20, 700, LV_TEXT_ALIGN_LEFT, false);
    /* more lessons than fit: the list scrolls up and down */
    int w = (W - 2 * PADX - 24) / 2;
    lv_obj_t *list = holder(G.layer, 0, 120, W, H - 120);
    lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
    for (int i = 0; i < HELP_LESSON_N; i++) {
        const help_lesson_t *l = &HELP_LESSONS[i];
        int x = PADX + (i % 2) * (w + 24), y = 8 + (i / 2) * 108;
        button(list, x, y, w, 96, NULL, 0, 0, HB_LESSON, i, true);
        lv_obj_t *q = box(list, x + 22, y + 24, 48, 48, p->acc, LV_RADIUS_CIRCLE);
        label(q, "?", 32, lv_color_hex(0xffffff), 0, 5, 48, LV_TEXT_ALIGN_CENTER, false);
        label(list, l->title, 32, p->text, x + 90, y + 10, w - 120, LV_TEXT_ALIGN_LEFT, false);
        label(list, l->blurb, 24, p->dim, x + 90, y + 54, w - 120, LV_TEXT_ALIGN_LEFT, false);
    }
    lv_obj_t *pad = holder(list, 0, 8 + ((HELP_LESSON_N + 1) / 2) * 108, 10, 24); /* room below the last row */
    (void)pad;
}

static void build_welcome(void) {
    const paddy_help_pal_t *p = &G.env->pal;
    lv_obj_t *back = box(G.layer, 0, 0, W, H, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(back, LV_OPA_60, 0);
    lv_obj_t *c = box(G.layer, 190, 120, 900, 480, p->card, 32);
    lv_obj_t *q = box(c, 390, 28, 120, 120, p->acc, LV_RADIUS_CIRCLE);
    label(q, "?", 84, lv_color_hex(0xffffff), 0, 14, 120, LV_TEXT_ALIGN_CENTER, false);
    label(c, "Welcome", 54, p->text, 0, 160, 900, LV_TEXT_ALIGN_CENTER, false);
    label(c, "Here is how this works. A short tour shows what the printer does and what each button is for. It takes about two minutes.",
          32, p->dim, 70, 232, 760, LV_TEXT_ALIGN_CENTER, true);
    button(c, 40, 372, 340, 100, "Not now", 34, 0, HB_SKIP, 0, true);
    button(c, 410, 372, 450, 100, "Show me", 34, 1, HB_GO, 0, true);
}

static void build(void) {
    lv_obj_clean(G.layer);
    G.nshape = 0;
    lv_obj_remove_flag(G.layer, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_opa(G.layer, G.mode == M_WELCOME ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(G.layer, G.env->pal.bg, 0);
    if (G.mode == M_LIST) build_list();
    else if (G.mode == M_WELCOME) build_welcome();
    else build_card();
}

static void on_btn(lv_event_t *e) {
    int v = (int)(intptr_t)lv_event_get_user_data(e), what = v / 1000, arg = v % 1000;
    if (G.env->sound) G.env->sound(1, G.env->user);
    switch (what) {
    case HB_CLOSE:
        if (G.mode == M_CARD) finish(G.tour && G.card == HELP_LESSONS[G.lesson].n - 1 ? 1 : 0);
        else finish(0);
        break;
    case HB_BACK:
        if (G.card > 0) { G.card--; build(); }
        break;
    case HB_NEXT:
        if (G.card < HELP_LESSONS[G.lesson].n - 1) { G.card++; build(); }
        else finish(G.tour ? 1 : 0);
        break;
    case HB_AGAIN:
        build();
        break;
    case HB_LESSON:
        paddy_help_open_lesson(arg, 0, false);
        break;
    case HB_SKIP:
        finish(2);
        break;
    case HB_GO:
        paddy_help_open_lesson(0, 0, true);
        break;
    }
}

/* ---------- public ---------- */

void paddy_help_init(paddy_help_env_t *env) {
    G.env = env;
    G.layer = holder(lv_layer_top(), 0, 0, W, H);
    lv_obj_add_flag(G.layer, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(G.layer, swipe_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(G.layer, swipe_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_flag(G.layer, LV_OBJ_FLAG_HIDDEN);
}

void paddy_help_open_lesson(int lesson, int card, bool tour) {
    if (!G.layer) return;
    if (lesson < 0 || lesson >= HELP_LESSON_N) lesson = 0;
    G.lesson = lesson;
    G.card = card < 0 || card >= HELP_LESSONS[lesson].n ? 0 : card;
    G.tour = tour;
    G.mode = M_CARD;
    build();
}

void paddy_help_open_id(const char *id, int card) {
    for (int i = 0; i < HELP_LESSON_N; i++)
        if (!strcmp(HELP_LESSONS[i].id, id)) { paddy_help_open_lesson(i, card, false); return; }
}

void paddy_help_open_for(const char *key) {
    int def = 0;
    for (int i = 0; i < HELP_CTX_N; i++) {
        if (!strcmp(HELP_CTX[i].key, "default")) def = i;
        if (key && !strcmp(HELP_CTX[i].key, key)) { paddy_help_open_lesson(HELP_CTX[i].lesson, HELP_CTX[i].card, false); return; }
    }
    paddy_help_open_lesson(HELP_CTX[def].lesson, HELP_CTX[def].card, false);
}

void paddy_help_open_list(void) {
    if (!G.layer) return;
    G.mode = M_LIST;
    build();
}

void paddy_help_welcome(void) {
    if (!G.layer) return;
    G.mode = M_WELCOME;
    build();
}

void paddy_help_close(void) {
    if (G.layer && paddy_help_is_open()) finish(0);
}

int paddy_help_card(void) { return G.card; }
const char *paddy_help_lesson_id(void) { return HELP_LESSONS[G.lesson].id; }
bool paddy_help_is_open(void) { return G.layer && !lv_obj_has_flag(G.layer, LV_OBJ_FLAG_HIDDEN); }
int paddy_help_default_sites(paddy_site_t *out, int max) {
    int n = 0;
    for (int i = 0; i < HELP_SITE_N && i < max; i++, n++) {
        snprintf(out[i].name, sizeof out[i].name, "%s", HELP_SITES[i].name);
        snprintf(out[i].url, sizeof out[i].url, "%s", HELP_SITES[i].url);
        snprintf(out[i].note, sizeof out[i].note, "%s", HELP_SITES[i].note);
    }
    return n;
}
int paddy_help_lesson_count(void) { return HELP_LESSON_N; }
int paddy_help_card_count(int lesson) { return lesson >= 0 && lesson < HELP_LESSON_N ? HELP_LESSONS[lesson].n : 0; }
