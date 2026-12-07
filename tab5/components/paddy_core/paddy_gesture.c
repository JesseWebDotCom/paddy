#include "paddy_gesture.h"
#include <stdio.h>

static int iabs(int v) { return v < 0 ? -v : v; }

void paddy_gest_init(paddy_gest_t *g, int width) {
    *g = (paddy_gest_t){0};
    g->width = width > 0 ? width : 1280;
    g->last_click_id = -1;
}

void paddy_gest_quiet(paddy_gest_t *g, uint32_t t) { g->ignore_until = t + PADDY_G_IGNORE_MS; }

int paddy_gest_feed(paddy_gest_t *g, uint32_t t, int x, int y, bool down) {
    int ev = 0;
    if (down && g->st == 0) {
        if (t < g->ignore_until) { g->st = 5; g->ignored++; return PADDY_GE_IGNORED; }
        g->st = 1; g->x0 = g->x = x; g->y0 = g->y = y; g->t0 = t; g->maxd = 0;
        return PADDY_GE_PRESS;
    }
    if (down) {
        if (g->st == 5) return 0;
        g->x = x; g->y = y;
        int dx = x - g->x0, dy = y - g->y0, ax = iabs(dx), ay = iabs(dy);
        int d = ax > ay ? ax : ay;
        if (d > g->maxd) g->maxd = d;
        if (g->st == 1) {
            uint32_t dt = t - g->t0;
            bool fast = dt >= 16 && ax >= 6 && ax * 10 >= PADDY_G_FAST_X10 * (int)dt && ax > ay;
            if (d > PADDY_G_SWIPE_START || fast) {
                if (ay > ax) { g->st = 3; g->scrolls++; ev |= PADDY_GE_SCROLL | PADDY_GE_UNPRESS; } /* the scroll owns it */
                else { g->st = 2; g->swipes++; ev |= PADDY_GE_UNPRESS; }                          /* the pager owns it */
            } else if ((t - g->t0) >= PADDY_G_TAP_MS) {
                g->st = 4; ev |= PADDY_GE_UNPRESS; /* held too long to be a tap */
                g->spoiled++;
            }
        }
        return ev;
    }
    /* finger up */
    int st = g->st;
    g->st = 0;
    if (st == 0) return 0;
    if (st == 5) return 0;
    uint32_t dt = t - g->t0;
    int dx = g->x - g->x0, ax = iabs(dx);
    if (st == 1) {
        if (g->maxd < PADDY_G_TAP_MOVE && dt < PADDY_G_TAP_MS) { g->taps++; return PADDY_GE_TAP; }
        g->spoiled++; /* 10 to 12 px of wobble, or too slow: no click, nothing else */
        return PADDY_GE_UNPRESS;
    }
    if (st == 2) {
        bool far = ax * 100 >= g->width * PADDY_G_PAGE_PCT;
        bool fling = ax >= PADDY_G_FLING_MIN && dt > 0 && ax * 10 >= PADDY_G_FLING_X10 * (int)dt;
        paddy_gest_quiet(g, t);
        if (far || fling) { g->pages++; return dx < 0 ? PADDY_GE_PAGE_LEFT : PADDY_GE_PAGE_RIGHT; }
        return PADDY_GE_SNAP_BACK;
    }
    return 0; /* scrolling (3) or spoiled (4): the release does nothing */
}

bool paddy_gest_click_ok(paddy_gest_t *g, uint32_t t, int id) {
    if (g->last_click_id == id && g->last_click_t && t - g->last_click_t < PADDY_G_DEBOUNCE_MS) { g->debounced++; return false; }
    g->last_click_id = id;
    g->last_click_t = t ? t : 1;
    return true;
}

void paddy_gest_report(const paddy_gest_t *g, char *out, int n) {
    snprintf(out, (size_t)n, "taps=%d swipes=%d pages=%d scrolls=%d ignored=%d spoiled=%d debounced=%d", g->taps, g->swipes, g->pages, g->scrolls, g->ignored, g->spoiled, g->debounced);
}

void paddy_hold_init(paddy_hold_t *h) { *h = (paddy_hold_t){0}; }

int paddy_hold_feed(paddy_hold_t *h, uint32_t t, int x, int y, bool down, bool *fired) {
    if (fired) *fired = false;
    if (!down) { h->on = false; h->dead = false; h->fired = false; return 0; }
    if (h->dead) return 0;
    if (!h->on) { h->on = true; h->fired = false; h->x0 = x; h->y0 = y; h->t0 = t; return 0; }
    if (h->fired) return 1000;
    if (iabs(x - h->x0) > PADDY_G_HOLD_MOVE || iabs(y - h->y0) > PADDY_G_HOLD_MOVE) { h->on = false; h->dead = true; return 0; } /* moved: cancelled until the finger lifts */
    uint32_t el = t - h->t0;
    if (el >= PADDY_G_HOLD_MS) { h->fired = true; if (fired) *fired = true; return 1000; }
    return (int)(el * 1000 / PADDY_G_HOLD_MS);
}
