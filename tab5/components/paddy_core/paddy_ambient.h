/* Automatic light/dark and automatic brightness from the room's brightness (Display, Theme: Auto).
 *
 * The Tab5 has no ambient light sensor, so the front camera stands in for one: the device code (tab5/main/presence.c) takes the
 * mean brightness of a small downscaled picture every few seconds and hands one number (0..255, "luma") to this module. Nothing
 * here sees a picture or keeps one: only the last few of those numbers.
 *
 * Pure C with no hardware, like paddy_motion: tab5/tests/test_ambient.c feeds it made-up number sequences.
 *
 * What it decides:
 *   - Smoothing: the last PADDY_AMB_WINDOW numbers, drop the highest and the lowest, average the rest. A passing shadow (a
 *     couple of low numbers) and flicker (numbers alternating around a value) do not move it; a lamp that stays off does.
 *   - Light or dark, with hysteresis: switch to dark when the smoothed value is below PADDY_AMB_DARK_BELOW, back to light when it
 *     is above PADDY_AMB_LIGHT_ABOVE (the gap between them is a band where nothing changes), never twice within
 *     PADDY_AMB_FLIP_MIN_MS, and after a switch the window starts empty so the screen's own light on the room cannot flip it back
 *     at once.
 *   - Backlight brightness: the smoothed value mapped in a straight line to PADDY_AMB_BR_MIN_PCT..100 percent in steps of
 *     PADDY_AMB_BR_STEP, changed only when the target moved by PADDY_AMB_BR_HYST or reached either end and stayed there for
 *     PADDY_AMB_BR_HOLD_MS (so a shadow does not dim the screen), and not more often than every PADDY_AMB_BR_MIN_MS.
 *   - No camera (none works, or no number for PADDY_AMB_STALE_MS): the answer falls back to the time of day on the server's
 *     clock, dark from one hour to another (default 19:00 to 07:00, the window may cross midnight).
 *
 * THE NUMBERS BELOW ARE GUESSES. They were chosen without ever seeing a number from the real sensor, which has a fixed exposure in
 * this build (no auto exposure), so what "dark" reads depends on the sensor. Tune them here, after reading the `ambient:` log
 * lines of a real unit (each sample is logged with its luma). Each can be overridden with -D for a test build. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef PADDY_AMB_WINDOW
#define PADDY_AMB_WINDOW 5 /* numbers kept; at most 8 */
#endif
#ifndef PADDY_AMB_MIN_SAMPLES
#define PADDY_AMB_MIN_SAMPLES 3 /* numbers needed before the first verdict */
#endif
#ifndef PADDY_AMB_DARK_BELOW
#define PADDY_AMB_DARK_BELOW 35 /* smoothed luma under this: dark (guess) */
#endif
#ifndef PADDY_AMB_LIGHT_ABOVE
#define PADDY_AMB_LIGHT_ABOVE 60 /* smoothed luma over this: light (guess) */
#endif
#ifndef PADDY_AMB_FLIP_MIN_MS
#define PADDY_AMB_FLIP_MIN_MS 120000u /* least time between two switches: 2 minutes */
#endif
#ifndef PADDY_AMB_STALE_MS
#define PADDY_AMB_STALE_MS 600000u /* no number for this long: the camera answer is not trusted */
#endif
#ifndef PADDY_AMB_SAMPLE_MS
#define PADDY_AMB_SAMPLE_MS 10000u /* while the camera already runs for "Wake when someone is near": one number about this often */
#endif
#ifndef PADDY_AMB_SLOW_MS
#define PADDY_AMB_SLOW_MS 45000u /* otherwise: one short look this often, only while Appearance is Auto (30 to 60 seconds) */
#endif
#ifndef PADDY_AMB_BR_MIN_PCT
#define PADDY_AMB_BR_MIN_PCT 25 /* the readable minimum of the backlight */
#endif
#ifndef PADDY_AMB_BR_LUMA_LO
#define PADDY_AMB_BR_LUMA_LO 15 /* at or below: the minimum (guess) */
#endif
#ifndef PADDY_AMB_BR_LUMA_HI
#define PADDY_AMB_BR_LUMA_HI 110 /* at or above: 100 percent (guess) */
#endif
#ifndef PADDY_AMB_BR_STEP
#define PADDY_AMB_BR_STEP 5
#endif
#ifndef PADDY_AMB_BR_HYST
#define PADDY_AMB_BR_HYST 10 /* the target must move this far (percentage points) before the backlight follows */
#endif
#ifndef PADDY_AMB_BR_HOLD_MS
#define PADDY_AMB_BR_HOLD_MS 90000u /* a new target must hold this long before the backlight follows (a shadow passes) */
#endif
#ifndef PADDY_AMB_BR_MIN_MS
#define PADDY_AMB_BR_MIN_MS 30000u /* least time between two brightness changes */
#endif
#ifndef PADDY_AMB_NIGHT_PCT
#define PADDY_AMB_NIGHT_PCT 40 /* the backlight in the dark window when there is no camera */
#endif

#define PADDY_AMB_DARK_FROM 19 /* the dark window when nothing else was chosen: 19:00 ... */
#define PADDY_AMB_DARK_TO 7    /* ... to 07:00 */

typedef struct {
    uint8_t ring[8];
    int count;          /* numbers in the window, 0..PADDY_AMB_WINDOW */
    int head;           /* where the next number goes */
    bool any;           /* a number has ever been given */
    uint32_t sample_ms; /* when the last one came (a wrapping millisecond clock) */
    int theme;          /* -1 no verdict yet, 0 dark, 1 light */
    uint32_t flip_ms;   /* when the verdict was last set or changed */
    int flips;          /* changes since init (the first verdict is not one) */
    int pct;            /* the brightness verdict, 0 when none */
    uint32_t pct_ms;    /* when it was last set or changed */
    int pct_changes;    /* changes since init (the first verdict is not one) */
    bool cand;          /* a brightness target far from pct has been seen since cand_ms */
    uint32_t cand_ms;
} paddy_amb_t;

void paddy_amb_init(paddy_amb_t *a);
/* Forget everything (Auto was turned off, or the camera was away for long). */
void paddy_amb_reset(paddy_amb_t *a);
/* One number: the mean luma 0..255 of a camera picture, taken at now_ms (a millisecond clock that may wrap). */
/* After PADDY_AMB_STALE_MS without a number the module starts over: old numbers say nothing about the room now. */
void paddy_amb_sample(paddy_amb_t *a, int luma, uint32_t now_ms);
/* The smoothed luma, or -1 when fewer than PADDY_AMB_MIN_SAMPLES numbers are in the window. */
int paddy_amb_smooth(const paddy_amb_t *a);
/* Whether the camera gives a verdict now: a number came within PADDY_AMB_STALE_MS and a verdict was reached. */
bool paddy_amb_live(const paddy_amb_t *a, uint32_t now_ms);
/* 1 light or 0 dark: the camera's verdict, or fallback when there is none (live is false). */
int paddy_amb_theme(const paddy_amb_t *a, uint32_t now_ms, int fallback);
/* The backlight percent PADDY_AMB_BR_MIN_PCT..100: the camera's verdict, or fallback_pct when there is none. */
int paddy_amb_brightness(const paddy_amb_t *a, uint32_t now_ms, int fallback_pct);

/* The straight-line map from a smoothed luma to a backlight percent, in steps (no hysteresis). */
int paddy_amb_map_pct(int smooth_luma);
/* The mean of n brightness values (the downscaled picture); 0 when n <= 0. */
int paddy_amb_mean(const uint8_t *px, int n);

/* ---- time of day, the fallback when no camera works ---- */
/* An hour 0..23; anything else becomes fallback. */
int paddy_amb_hour_clamp(int h, int fallback);
/* The dark window from..to (hours 0..23): from 19 to 7 is 19:00 up to 06:59 and may cross midnight. from == to is an empty window
 * (never dark). */
bool paddy_amb_in_dark_window(int hour, int from, int to);
/* now_s is unix seconds on the server's clock, tz_min minutes east of UTC. 1 light, 0 dark; light while the clock is unknown (now_s <= 0). */
int paddy_amb_tod_theme(int64_t now_s, int tz_min, int from, int to);
/* PADDY_AMB_NIGHT_PCT inside the dark window, 100 outside it and while the clock is unknown. */
int paddy_amb_tod_pct(int64_t now_s, int tz_min, int from, int to);

#ifdef __cplusplus
}
#endif
