/* Automatic light/dark and brightness from the room's brightness. See paddy_ambient.h for the rules and for which numbers are guesses. */
#include "paddy_ambient.h"

#include <string.h>

void paddy_amb_reset(paddy_amb_t *a) {
    memset(a, 0, sizeof *a);
    a->theme = -1;
}

void paddy_amb_init(paddy_amb_t *a) { paddy_amb_reset(a); }

int paddy_amb_smooth(const paddy_amb_t *a) {
    if (a->count < PADDY_AMB_MIN_SAMPLES) return -1;
    int v[8] = {0}, n = a->count;
    for (int i = 0; i < n; i++) v[i] = a->ring[i];
    for (int i = 1; i < n; i++) { /* insertion sort: at most 8 numbers */
        int x = v[i], j = i - 1;
        while (j >= 0 && v[j] > x) { v[j + 1] = v[j]; j--; }
        v[j + 1] = x;
    }
    int sum = 0;
    for (int i = 1; i < n - 1; i++) sum += v[i]; /* drop the lowest and the highest */
    return sum / (n - 2);
}

int paddy_amb_map_pct(int luma) {
    if (luma <= PADDY_AMB_BR_LUMA_LO) return PADDY_AMB_BR_MIN_PCT;
    if (luma >= PADDY_AMB_BR_LUMA_HI) return 100;
    int span = PADDY_AMB_BR_LUMA_HI - PADDY_AMB_BR_LUMA_LO;
    int p = PADDY_AMB_BR_MIN_PCT + (100 - PADDY_AMB_BR_MIN_PCT) * (luma - PADDY_AMB_BR_LUMA_LO) / span;
    p = (p + PADDY_AMB_BR_STEP / 2) / PADDY_AMB_BR_STEP * PADDY_AMB_BR_STEP;
    if (p < PADDY_AMB_BR_MIN_PCT) p = PADDY_AMB_BR_MIN_PCT;
    if (p > 100) p = 100;
    return p;
}

void paddy_amb_sample(paddy_amb_t *a, int luma, uint32_t now_ms) {
    if (luma < 0) luma = 0;
    if (luma > 255) luma = 255;
    if (a->any && (uint32_t)(now_ms - a->sample_ms) >= PADDY_AMB_STALE_MS) paddy_amb_reset(a); /* the screen was off, or the camera away, for long */
    a->ring[a->head] = (uint8_t)luma;
    a->head = (a->head + 1) % PADDY_AMB_WINDOW;
    if (a->count < PADDY_AMB_WINDOW) a->count++;
    a->any = true;
    a->sample_ms = now_ms;
    int s = paddy_amb_smooth(a);
    if (s < 0) return;
    /* light or dark */
    if (a->theme < 0) {
        a->theme = s < (PADDY_AMB_DARK_BELOW + PADDY_AMB_LIGHT_ABOVE) / 2 ? 0 : 1; /* the first verdict needs no waiting */
        a->flip_ms = now_ms;
    } else if ((uint32_t)(now_ms - a->flip_ms) >= PADDY_AMB_FLIP_MIN_MS) {
        int want = a->theme;
        if (a->theme == 1 && s < PADDY_AMB_DARK_BELOW) want = 0;
        else if (a->theme == 0 && s > PADDY_AMB_LIGHT_ABOVE) want = 1;
        if (want != a->theme) {
            a->theme = want;
            a->flip_ms = now_ms;
            a->flips++;
            a->count = 0; /* the room as the screen now lights it is a different room: start the window again */
            a->head = 0;
            return;
        }
    }
    /* backlight: follow a target that has stayed away from the current value for PADDY_AMB_BR_HOLD_MS, so a shadow does not dim the screen */
    int t = paddy_amb_map_pct(s);
    if (a->pct == 0) {
        a->pct = t;
        a->pct_ms = now_ms;
        return;
    }
    int d = t > a->pct ? t - a->pct : a->pct - t;
    bool far = d >= PADDY_AMB_BR_HYST || (t != a->pct && (t == 100 || t == PADDY_AMB_BR_MIN_PCT));
    if (!far) {
        a->cand = false;
        return;
    }
    if (!a->cand) {
        a->cand = true;
        a->cand_ms = now_ms;
    }
    if ((uint32_t)(now_ms - a->cand_ms) >= PADDY_AMB_BR_HOLD_MS && (uint32_t)(now_ms - a->pct_ms) >= PADDY_AMB_BR_MIN_MS) {
        a->pct = t;
        a->pct_ms = now_ms;
        a->pct_changes++;
        a->cand = false;
    }
}

bool paddy_amb_live(const paddy_amb_t *a, uint32_t now_ms) {
    return a->any && a->theme >= 0 && (uint32_t)(now_ms - a->sample_ms) < PADDY_AMB_STALE_MS;
}

int paddy_amb_theme(const paddy_amb_t *a, uint32_t now_ms, int fallback) {
    return paddy_amb_live(a, now_ms) ? a->theme : fallback;
}

int paddy_amb_brightness(const paddy_amb_t *a, uint32_t now_ms, int fallback_pct) {
    return paddy_amb_live(a, now_ms) && a->pct > 0 ? a->pct : fallback_pct;
}

int paddy_amb_mean(const uint8_t *px, int n) {
    if (!px || n <= 0) return 0;
    uint32_t sum = 0;
    for (int i = 0; i < n; i++) sum += px[i];
    return (int)((sum + (uint32_t)n / 2) / (uint32_t)n);
}

int paddy_amb_hour_clamp(int h, int fallback) { return h >= 0 && h <= 23 ? h : fallback; }

bool paddy_amb_in_dark_window(int hour, int from, int to) {
    if (from == to) return false;
    if (from < to) return hour >= from && hour < to;
    return hour >= from || hour < to; /* crosses midnight */
}

static int hour_of(int64_t now_s, int tz_min) {
    int64_t local = now_s + (int64_t)tz_min * 60;
    int64_t sec = local % 86400; /* the day's seconds, counted forward even before the epoch */
    if (sec < 0) sec += 86400;
    return (int)(sec / 3600);
}

int paddy_amb_tod_theme(int64_t now_s, int tz_min, int from, int to) {
    if (now_s <= 0) return 1;
    return paddy_amb_in_dark_window(hour_of(now_s, tz_min), from, to) ? 0 : 1;
}

int paddy_amb_tod_pct(int64_t now_s, int tz_min, int from, int to) {
    return paddy_amb_tod_theme(now_s, tz_min, from, to) ? 100 : PADDY_AMB_NIGHT_PCT;
}
