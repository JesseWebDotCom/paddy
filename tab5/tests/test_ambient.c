/* Host tests for paddy_ambient (automatic light/dark and brightness from the room's brightness). Every number is made up here: a lamp
 * switched off and on, a passing shadow, a slow dusk, flicker around the threshold, a camera that goes missing, and a dark window that
 * crosses midnight. No camera picture is involved: the module only ever sees one brightness number per sample. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "paddy_ambient.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

#define SEC 1000u

typedef struct {
    paddy_amb_t a;
    uint32_t t;      /* ms */
    int flips_seen;  /* how often the verdict changed, counted by the test itself */
    int last_theme;
    uint32_t first_flip_t, last_flip_t;
} rig_t;

static void rig(rig_t *r, uint32_t t0) {
    memset(r, 0, sizeof *r);
    paddy_amb_init(&r->a);
    r->t = t0;
    r->last_theme = -1;
}

/* One sample, then the clock moves on by step_ms. */
static void put(rig_t *r, int luma, uint32_t step_ms) {
    paddy_amb_sample(&r->a, luma, r->t);
    int th = r->a.theme;
    if (r->last_theme >= 0 && th != r->last_theme) {
        r->flips_seen++;
        if (!r->first_flip_t) r->first_flip_t = r->t;
        r->last_flip_t = r->t;
    }
    r->last_theme = th;
    r->t += step_ms;
}

static void many(rig_t *r, int luma, int n, uint32_t step_ms) {
    for (int i = 0; i < n; i++) put(r, luma, step_ms);
}

int main(void) {
    /* ---- the plain pieces ---- */
    {
        uint8_t px[4] = {10, 20, 30, 41};
        CHECK(paddy_amb_mean(px, 4) == 25);
        CHECK(paddy_amb_mean(px, 0) == 0);
        CHECK(paddy_amb_mean(NULL, 4) == 0);
        uint8_t all[4800];
        memset(all, 255, sizeof all);
        CHECK(paddy_amb_mean(all, 4800) == 255);
        memset(all, 0, sizeof all);
        CHECK(paddy_amb_mean(all, 4800) == 0);
        CHECK(paddy_amb_hour_clamp(5, 19) == 5 && paddy_amb_hour_clamp(24, 19) == 19 && paddy_amb_hour_clamp(-1, 7) == 7 && paddy_amb_hour_clamp(0, 7) == 0);
        /* the map is a straight line between the ends, in steps, never under the readable minimum or over 100 */
        CHECK(paddy_amb_map_pct(0) == PADDY_AMB_BR_MIN_PCT);
        CHECK(paddy_amb_map_pct(PADDY_AMB_BR_LUMA_LO) == PADDY_AMB_BR_MIN_PCT);
        CHECK(paddy_amb_map_pct(PADDY_AMB_BR_LUMA_HI) == 100);
        CHECK(paddy_amb_map_pct(255) == 100);
        int prev = 0, ok = 1;
        for (int l = 0; l <= 255; l++) {
            int p = paddy_amb_map_pct(l);
            if (p < PADDY_AMB_BR_MIN_PCT || p > 100 || p < prev || (p % PADDY_AMB_BR_STEP) != 0) ok = 0;
            prev = p;
        }
        CHECK(ok);
        CHECK(PADDY_AMB_BR_MIN_PCT >= 20); /* a screen that is readable */
        CHECK(PADDY_AMB_DARK_BELOW < PADDY_AMB_LIGHT_ABOVE); /* a band between the two */
    }

    /* ---- no verdict until there are enough numbers; the first verdict needs no waiting ---- */
    {
        rig_t r;
        rig(&r, 1000);
        CHECK(paddy_amb_smooth(&r.a) == -1);
        CHECK(paddy_amb_theme(&r.a, r.t, 1) == 1 && paddy_amb_theme(&r.a, r.t, 0) == 0); /* nothing yet: the fallback */
        put(&r, 5, 10 * SEC);
        put(&r, 5, 10 * SEC);
        CHECK(r.a.theme == -1 && paddy_amb_theme(&r.a, r.t, 1) == 1 && paddy_amb_brightness(&r.a, r.t, 77) == 77);
        put(&r, 5, 10 * SEC);
        CHECK(r.a.theme == 0 && r.flips_seen == 0); /* a dark room from the start: dark at the third number, not a "flip" */
        CHECK(paddy_amb_theme(&r.a, r.t, 1) == 0);
        CHECK(paddy_amb_brightness(&r.a, r.t, 77) == PADDY_AMB_BR_MIN_PCT);
        rig(&r, 1000);
        many(&r, 150, 3, 10 * SEC);
        CHECK(r.a.theme == 1 && paddy_amb_brightness(&r.a, r.t, 5) == 100);
        rig(&r, 1000); /* the middle of the band at the start picks the side by the midpoint */
        many(&r, 40, 3, 10 * SEC);
        CHECK(r.a.theme == 0);
        rig(&r, 1000);
        many(&r, 55, 3, 10 * SEC);
        CHECK(r.a.theme == 1);
    }

    /* ---- a lamp switched off, then on again (numbers every 10 s) ---- */
    {
        rig_t r;
        rig(&r, 5000);
        many(&r, 120, 12, 10 * SEC); /* two minutes of a lit room */
        CHECK(r.a.theme == 1 && r.flips_seen == 0);
        uint32_t off_at = r.t;
        many(&r, 10, 3, 10 * SEC); /* three dark numbers: not enough, a shadow looks like this */
        CHECK(r.a.theme == 1);
        many(&r, 10, 12, 10 * SEC);
        CHECK(r.a.theme == 0 && r.flips_seen == 1);
        CHECK(r.first_flip_t - off_at >= 30 * SEC); /* the smoothing needed several numbers */
        CHECK(r.first_flip_t - off_at <= 60 * SEC); /* ... and not many more */
        CHECK(paddy_amb_theme(&r.a, r.t, 1) == 0);
        /* the lamp comes back on: back to light, but never within 2 minutes of the last switch */
        uint32_t on_at = r.t;
        many(&r, 130, 20, 10 * SEC);
        CHECK(r.a.theme == 1 && r.flips_seen == 2);
        CHECK(r.last_flip_t - r.first_flip_t >= PADDY_AMB_FLIP_MIN_MS);
        CHECK(r.last_flip_t - on_at >= 20 * SEC && r.last_flip_t - on_at <= 60 * SEC); /* three numbers of the lit room */
    }

    /* ---- the minimum time between switches holds even when the room changes at once ---- */
    {
        rig_t r;
        rig(&r, 0);
        many(&r, 120, 4, 10 * SEC);
        many(&r, 10, 4, 10 * SEC); /* dark, and just enough numbers to flip as soon as it may */
        /* the first verdict was at 20 s; the dark window is full at 70 s but the flip may not come before 140 s */
        CHECK(r.a.theme == 1 || r.t - 10 * SEC >= 20 * SEC + PADDY_AMB_FLIP_MIN_MS);
        many(&r, 10, 12, 10 * SEC);
        CHECK(r.a.theme == 0 && r.flips_seen == 1 && r.first_flip_t >= 20 * SEC + PADDY_AMB_FLIP_MIN_MS);
        /* a bright flash and dark again quickly: the screen cannot flap */
        many(&r, 200, 3, 10 * SEC);
        many(&r, 10, 3, 10 * SEC);
        CHECK(r.flips_seen <= 2);
    }

    /* ---- a passing shadow: a few low numbers in a lit room change nothing ---- */
    {
        rig_t r;
        rig(&r, 0);
        many(&r, 110, 8, 10 * SEC);
        many(&r, 5, 1, 10 * SEC); /* one shadow */
        many(&r, 110, 10, 10 * SEC);
        many(&r, 20, 2, 10 * SEC); /* a longer, dimmer one */
        many(&r, 110, 10, 10 * SEC);
        many(&r, 20, 3, 10 * SEC); /* even three low numbers out of five */
        many(&r, 110, 20, 10 * SEC);
        CHECK(r.a.theme == 1 && r.flips_seen == 0);
        CHECK(r.a.pct_changes == 0);
        CHECK(paddy_amb_brightness(&r.a, r.t, 5) == 100);
    }

    /* ---- slow dusk: from 130 down to 5 over 30 minutes, then slow dawn back ---- */
    {
        rig_t r;
        rig(&r, 7777);
        many(&r, 130, 6, 10 * SEC);
        int last_pct = 100, mono = 1, steps_dn = 0;
        for (int i = 0; i < 180; i++) {
            int luma = 130 - (130 - 5) * (i + 1) / 180;
            put(&r, luma, 10 * SEC);
            int p = paddy_amb_brightness(&r.a, r.t, 100);
            if (p > last_pct) mono = 0;
            if (p < last_pct) steps_dn++;
            last_pct = p;
        }
        CHECK(r.a.theme == 0 && r.flips_seen == 1);
        CHECK(mono); /* the backlight only goes down while it gets darker */
        CHECK(last_pct == PADDY_AMB_BR_MIN_PCT);
        CHECK(steps_dn >= 3 && steps_dn <= 8); /* a few steps, not a flutter */
        int p_at_switch = 0;
        (void)p_at_switch;
        last_pct = PADDY_AMB_BR_MIN_PCT;
        mono = 1;
        int back_flips = r.flips_seen;
        for (int i = 0; i < 180; i++) {
            int luma = 5 + (130 - 5) * (i + 1) / 180;
            put(&r, luma, 10 * SEC);
            int p = paddy_amb_brightness(&r.a, r.t, 100);
            if (p < last_pct) mono = 0;
            last_pct = p;
        }
        CHECK(r.a.theme == 1 && r.flips_seen == back_flips + 1 && mono && last_pct == 100);
    }

    /* ---- flicker around a threshold: alternating numbers do not switch the screen or make the backlight flutter ---- */
    {
        rig_t r;
        rig(&r, 0);
        many(&r, 110, 6, 10 * SEC);
        for (int i = 0; i < 90; i++) put(&r, i % 2 ? 25 : 75, 10 * SEC); /* 15 minutes; the smoothed value swings 41..58, inside the band */
        CHECK(r.a.theme == 1 && r.flips_seen == 0);
        CHECK(r.a.pct_changes <= 2);
        /* the same in the dark: stays dark */
        rig(&r, 0);
        many(&r, 8, 6, 10 * SEC);
        for (int i = 0; i < 90; i++) put(&r, i % 2 ? 25 : 75, 10 * SEC);
        CHECK(r.a.theme == 0 && r.flips_seen == 0);
        /* noise right at the dark edge */
        rig(&r, 0);
        many(&r, 110, 6, 10 * SEC);
        for (int i = 0; i < 120; i++) put(&r, 36 + ((i * 7) % 5) - 2, 10 * SEC); /* 34..38 around the edge of 35 */
        CHECK(r.flips_seen <= 1);
    }

    /* ---- slow samples: one number every 45 s ---- */
    {
        rig_t r;
        rig(&r, 100);
        many(&r, 120, 4, 45 * SEC);
        CHECK(r.a.theme == 1);
        many(&r, 10, 8, 45 * SEC);
        CHECK(r.a.theme == 0 && r.flips_seen == 1);
    }

    /* ---- the camera goes missing: the answer is the fallback, and returns when numbers return ---- */
    {
        rig_t r;
        rig(&r, 1000);
        many(&r, 8, 5, 10 * SEC);
        CHECK(paddy_amb_live(&r.a, r.t) && paddy_amb_theme(&r.a, r.t, 1) == 0);
        uint32_t last = r.t - 10 * SEC;
        CHECK(paddy_amb_live(&r.a, last + PADDY_AMB_STALE_MS - 1));
        CHECK(!paddy_amb_live(&r.a, last + PADDY_AMB_STALE_MS + 1));
        CHECK(paddy_amb_theme(&r.a, last + PADDY_AMB_STALE_MS + 1, 1) == 1); /* the clock's answer is used */
        CHECK(paddy_amb_brightness(&r.a, last + PADDY_AMB_STALE_MS + 1, 100) == 100);
        /* numbers return after a long gap: the old room is forgotten, a new first verdict comes after three numbers */
        uint32_t back = last + PADDY_AMB_STALE_MS + 5 * SEC;
        paddy_amb_sample(&r.a, 150, back);
        CHECK(r.a.theme == -1 && !paddy_amb_live(&r.a, back));
        paddy_amb_sample(&r.a, 150, back + 10 * SEC);
        paddy_amb_sample(&r.a, 150, back + 20 * SEC);
        CHECK(r.a.theme == 1 && paddy_amb_live(&r.a, back + 20 * SEC) && r.a.flips == 0);
        paddy_amb_reset(&r.a);
        CHECK(!paddy_amb_live(&r.a, r.t) && paddy_amb_theme(&r.a, r.t, 1) == 1 && paddy_amb_smooth(&r.a) == -1);
    }

    /* ---- the millisecond clock wraps (49 days): nothing breaks ---- */
    {
        rig_t r;
        rig(&r, 0xFFFFFFFFu - 100 * SEC);
        many(&r, 120, 12, 10 * SEC);
        CHECK(r.a.theme == 1 && r.t < 100 * SEC); /* the clock wrapped during the run */
        many(&r, 10, 14, 10 * SEC);
        CHECK(r.a.theme == 0 && r.flips_seen == 1);
        CHECK(paddy_amb_live(&r.a, r.t));
    }

    /* ---- input outside 0..255 is clamped ---- */
    {
        rig_t r;
        rig(&r, 0);
        many(&r, 9999, 5, SEC);
        CHECK(r.a.theme == 1 && paddy_amb_smooth(&r.a) == 255);
        many(&r, -50, 5, SEC);
        CHECK(paddy_amb_smooth(&r.a) == 0);
    }

    /* ---- the time of day fallback ---- */
    {
        /* 2023-11-14 22:13:20 UTC is 1700000000. */
        int64_t t = 1700000000;
        CHECK(paddy_amb_tod_theme(t, 0, 19, 7) == 0);          /* 22:13 UTC: in the dark window */
        CHECK(paddy_amb_tod_theme(t, 120, 19, 7) == 0);        /* 00:13 next day: still dark (crosses midnight) */
        CHECK(paddy_amb_tod_theme(t, 8 * 60 + 60, 19, 7) == 1);/* +9 h: 07:13, light */
        CHECK(paddy_amb_tod_theme(t, -5 * 60, 19, 7) == 1);    /* 17:13 in New York: light */
        CHECK(paddy_amb_tod_theme(t, -3 * 60, 19, 7) == 0);    /* 19:13: dark */
        /* the edges: 19:00 is dark, 18:59 is light, 07:00 is light, 06:59 is dark */
        int64_t d = 1700000000 - (1700000000 % 86400); /* midnight UTC of that day */
        CHECK(paddy_amb_tod_theme(d + 19 * 3600, 0, 19, 7) == 0);
        CHECK(paddy_amb_tod_theme(d + 19 * 3600 - 1, 0, 19, 7) == 1);
        CHECK(paddy_amb_tod_theme(d + 7 * 3600, 0, 19, 7) == 1);
        CHECK(paddy_amb_tod_theme(d + 7 * 3600 - 1, 0, 19, 7) == 0);
        CHECK(paddy_amb_tod_theme(d + 0, 0, 19, 7) == 0 && paddy_amb_tod_theme(d + 12 * 3600, 0, 19, 7) == 1);
        /* a window that does not cross midnight: dark 01:00 to 05:00 */
        CHECK(paddy_amb_tod_theme(d + 3 * 3600, 0, 1, 5) == 0 && paddy_amb_tod_theme(d + 5 * 3600, 0, 1, 5) == 1 && paddy_amb_tod_theme(d + 23 * 3600, 0, 1, 5) == 1);
        /* a window from 22 to 23 (one hour), and from 0 to 6 */
        CHECK(paddy_amb_tod_theme(d + 22 * 3600 + 1800, 0, 22, 23) == 0 && paddy_amb_tod_theme(d + 23 * 3600, 0, 22, 23) == 1);
        CHECK(paddy_amb_tod_theme(d + 5 * 3600, 0, 0, 6) == 0 && paddy_amb_tod_theme(d + 6 * 3600, 0, 0, 6) == 1);
        /* from == to is an empty window: never dark */
        CHECK(paddy_amb_tod_theme(d + 3 * 3600, 0, 7, 7) == 1 && paddy_amb_tod_theme(d + 20 * 3600, 0, 7, 7) == 1);
        /* the clock is not known yet: light */
        CHECK(paddy_amb_tod_theme(0, 0, 19, 7) == 1 && paddy_amb_tod_theme(-5, 0, 19, 7) == 1);
        /* a negative local time (west of UTC just after the epoch) does not index out of range */
        CHECK(paddy_amb_tod_theme(60, -720, 19, 7) == 1); /* 12:01 on the day before the epoch: the hour is 12, not 13 */
        CHECK(paddy_amb_tod_theme(60, -300, 19, 7) == 0); /* 19:01 the day before the epoch: dark */
        /* the brightness at night without a camera */
        CHECK(paddy_amb_tod_pct(t, 0, 19, 7) == PADDY_AMB_NIGHT_PCT && paddy_amb_tod_pct(d + 12 * 3600, 0, 19, 7) == 100 && paddy_amb_tod_pct(0, 0, 19, 7) == 100);
    }

    printf("%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
