/* Host tests for paddy_motion (the front camera as a motion sensor). Every picture is made up here: a still scene, a slow
 * lighting change, flicker, a person-sized blob that moves, and noise. No camera picture is stored anywhere in the repository. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "paddy_motion.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

#define W PADDY_MOTION_W
#define H PADDY_MOTION_H
#define N PADDY_MOTION_PIXELS

/* A small deterministic noise source, so a failure repeats. */
static uint32_t rng = 12345;
static int noise(int amp) {
    rng = rng * 1664525u + 1013904223u;
    return (int)((rng >> 16) % (unsigned)(2 * amp + 1)) - amp;
}

static int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

/* The empty room: a gentle gradient with a few furniture-like patches, so the picture is not flat. */
static void room(uint8_t *f) {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int v = 90 + x / 2 + y / 3;
            if (x > 10 && x < 30 && y > 30 && y < 50) v += 40; /* a cabinet */
            if (x > 55 && x < 70 && y > 5 && y < 20) v -= 35;  /* a dark picture frame */
            f[y * W + x] = (uint8_t)v;
        }
}

static void add_noise(uint8_t *f, int amp) {
    for (int i = 0; i < N; i++) f[i] = (uint8_t)clamp8(f[i] + noise(amp));
}

static void add_all(uint8_t *f, int d) {
    for (int i = 0; i < N; i++) f[i] = (uint8_t)clamp8(f[i] + d);
}

/* A person: a dark or bright rectangle. */
static void blob(uint8_t *f, int x0, int y0, int bw, int bh, int level) {
    for (int y = y0; y < y0 + bh; y++)
        for (int x = x0; x < x0 + bw; x++)
            if (x >= 0 && x < W && y >= 0 && y < H) f[y * W + x] = (uint8_t)level;
}

/* Run frames through a detector; returns the worst class seen and counts how many frames were not NONE. */
typedef struct { int worst, nonzero, strong; } run_t;
static void feed(paddy_motion_t *m, const uint8_t *f, run_t *r) {
    int c = paddy_motion_step(m, f, NULL);
    if (c > r->worst) r->worst = c;
    if (c != PADDY_MOTION_NONE) r->nonzero++;
    if (c == PADDY_MOTION_STRONG) r->strong++;
}

static void test_levels(void) {
    CHECK(paddy_motion_level_clamp(1) == 1 && paddy_motion_level_clamp(2) == 2 && paddy_motion_level_clamp(3) == 3);
    CHECK(paddy_motion_level_clamp(0) == 2 && paddy_motion_level_clamp(9) == 2 && paddy_motion_level_clamp(-1) == 2);
    paddy_motion_params_t lo = paddy_motion_params(1), md = paddy_motion_params(2), hi = paddy_motion_params(3);
    CHECK(lo.pixel_thresh > md.pixel_thresh && md.pixel_thresh > hi.pixel_thresh);
    CHECK(lo.min_pm > md.min_pm && md.min_pm > hi.min_pm);
    CHECK(lo.strong_pm > md.strong_pm && md.strong_pm > hi.strong_pm);
    CHECK(hi.min_pm < hi.strong_pm && md.min_pm < md.strong_pm && lo.min_pm < lo.strong_pm);
    CHECK(paddy_motion_params(0).pixel_thresh == md.pixel_thresh); /* a bad level is Medium */
    /* The detector keeps one number per value and no picture: it must stay small. */
    CHECK(sizeof(paddy_motion_t) < 12 * 1024);
}

static void test_still_scene(void) {
    for (int level = 1; level <= 3; level++) {
        paddy_motion_t m;
        paddy_motion_init(&m, level);
        run_t r = {0};
        uint8_t f[N];
        for (int k = 0; k < 120; k++) {
            room(f);
            add_noise(f, 5); /* sensor noise */
            feed(&m, f, &r);
        }
        CHECK(r.worst == PADDY_MOTION_NONE);
    }
    /* The first frame only seeds the background, whatever it holds. */
    paddy_motion_t m;
    paddy_motion_init(&m, 3);
    uint8_t f[N];
    memset(f, 200, sizeof f);
    CHECK(paddy_motion_step(&m, f, NULL) == PADDY_MOTION_NONE);
}

static void test_slow_light(void) {
    for (int level = 1; level <= 3; level++) {
        paddy_motion_t m;
        paddy_motion_init(&m, level);
        run_t r = {0};
        uint8_t f[N];
        /* The whole room brightens by one level a frame, then dims again (morning, then a cloud). */
        for (int k = 0; k < 100; k++) {
            room(f);
            add_all(f, k < 50 ? k : 100 - k);
            add_noise(f, 3);
            feed(&m, f, &r);
        }
        CHECK(r.worst == PADDY_MOTION_NONE);
    }
    /* A light that warms one side of the room faster than the other. */
    paddy_motion_t m;
    paddy_motion_init(&m, 3);
    run_t r = {0};
    uint8_t f[N];
    for (int k = 0; k < 60; k++) {
        room(f);
        for (int y = 0; y < H; y++)
            for (int x = W / 2; x < W; x++) f[y * W + x] = (uint8_t)clamp8(f[y * W + x] + 2 * (k < 30 ? k : 60 - k) / 3);
        add_noise(f, 3);
        feed(&m, f, &r);
    }
    CHECK(r.worst == PADDY_MOTION_NONE);
}

static void test_flicker(void) {
    for (int level = 1; level <= 3; level++) {
        paddy_motion_t m;
        paddy_motion_init(&m, level);
        run_t r = {0};
        uint8_t f[N];
        /* Mains flicker or the sensor hunting for exposure: the whole picture is brighter, then darker, every frame. */
        for (int k = 0; k < 80; k++) {
            room(f);
            add_all(f, (k & 1) ? 35 : -25);
            add_noise(f, 4);
            feed(&m, f, &r);
        }
        CHECK(r.worst == PADDY_MOTION_NONE);
        /* A light switched on and off: one big uniform step each time. */
        for (int k = 0; k < 40; k++) {
            room(f);
            add_all(f, (k / 10) & 1 ? 60 : 0);
            add_noise(f, 3);
            feed(&m, f, &r);
        }
        CHECK(r.worst == PADDY_MOTION_NONE);
    }
    /* Faint bands of light rolling down the picture (rolling shutter against a lamp): 8 levels at most. */
    paddy_motion_t m;
    paddy_motion_init(&m, 2);
    run_t r = {0};
    uint8_t f[N];
    for (int k = 0; k < 60; k++) {
        room(f);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) f[y * W + x] = (uint8_t)clamp8(f[y * W + x] + (((y + k * 7) / 6) & 1 ? 8 : -8));
        add_noise(f, 3);
        feed(&m, f, &r);
    }
    CHECK(r.worst == PADDY_MOTION_NONE);
}

static void test_one_frame_flash(void) {
    /* Something bright in one frame only (a reflection, a camera glitch): a single hit is not motion. */
    paddy_motion_t m;
    paddy_motion_init(&m, 3);
    run_t r = {0};
    uint8_t f[N];
    for (int k = 0; k < 20; k++) {
        room(f);
        add_noise(f, 3);
        if (k == 10) blob(f, 20, 10, 30, 30, 250);
        feed(&m, f, &r);
        if (k == 10) CHECK(m.hit_run == 1);
    }
    /* The flash leaves a hit on its way in and a hit on its way out, so it can be two in a row only at the edge: the
     * point is that one lonely frame never reports. Check the frame itself. */
    paddy_motion_init(&m, 3);
    room(f);
    paddy_motion_step(&m, f, NULL);
    blob(f, 20, 10, 30, 30, 250);
    paddy_motion_info_t info;
    CHECK(paddy_motion_step(&m, f, &info) == PADDY_MOTION_NONE && info.area_pm > 100 && info.hit_run == 1);
}

static void test_person_walks_in(void) {
    paddy_motion_t m;
    paddy_motion_init(&m, 2);
    uint8_t f[N];
    /* Empty room first. */
    for (int k = 0; k < 10; k++) {
        room(f);
        add_noise(f, 4);
        CHECK(paddy_motion_step(&m, f, NULL) == PADDY_MOTION_NONE);
    }
    /* A person-sized shape (14 x 30, about 9 percent of the picture) walks across: 6 columns a frame. */
    int cls[12];
    paddy_motion_info_t info[12];
    for (int k = 0; k < 12; k++) {
        room(f);
        blob(f, 5 + 6 * k, 15, 14, 30, 40);
        add_noise(f, 4);
        cls[k] = paddy_motion_step(&m, f, &info[k]);
    }
    CHECK(cls[0] == PADDY_MOTION_NONE); /* one hit is not enough: 2-frame persistence */
    CHECK(info[0].hit_run == 1 && info[1].hit_run == 2);
    CHECK(cls[1] != PADDY_MOTION_NONE);
    CHECK(cls[2] != PADDY_MOTION_NONE && cls[5] != PADDY_MOTION_NONE);
    /* About 9 percent and moving fast: strong at Medium (needs 100 per thousand) only by being sustained. */
    CHECK(info[2].area_pm > 40 && info[2].area_pm < 400);
    CHECK(cls[PADDY_MOTION_SUSTAIN_FRAMES - 1] == PADDY_MOTION_STRONG);
    /* Then the person leaves and the room is still again: back to nothing within a few frames. */
    int quiet_at = -1;
    for (int k = 0; k < 14; k++) {
        room(f);
        add_noise(f, 4);
        if (paddy_motion_step(&m, f, NULL) == PADDY_MOTION_NONE && quiet_at < 0) quiet_at = k;
    }
    CHECK(quiet_at >= 0 && quiet_at <= 4);
}

static void test_small_versus_strong(void) {
    uint8_t f[N];
    /* A hand wave: 5 x 8 values that jump between two places, so a frame shows about 17 per thousand changed (new place and old
     * place). Low and Medium ignore it, High sees it. */
    int saw[4] = {0};
    for (int level = 1; level <= 3; level++) {
        paddy_motion_t m;
        paddy_motion_init(&m, level);
        run_t r = {0};
        for (int k = 0; k < 6; k++) {
            room(f);
            if (k > 0) blob(f, 20 + (k & 1) * 12, 20, 5, 8, 230);
            add_noise(f, 3);
            feed(&m, f, &r);
        }
        saw[level] = r.worst;
    }
    CHECK(saw[1] == PADDY_MOTION_NONE && saw[2] == PADDY_MOTION_NONE && saw[3] == PADDY_MOTION_SMALL);

    /* Someone moving at arm's length: a 12 x 16 shape that changes place every frame shows about 80 per thousand (new place and
     * old place): small at Medium, not yet strong. */
    paddy_motion_t m;
    paddy_motion_init(&m, 2);
    run_t r = {0};
    for (int k = 0; k < 6; k++) {
        room(f);
        blob(f, 10 + (k & 1) * 30, 20, 12, 16, 20);
        add_noise(f, 3);
        feed(&m, f, &r);
    }
    CHECK(r.worst == PADDY_MOTION_SMALL && r.strong == 0);

    /* A person close to the camera: a quarter of the picture is strong at once on the second hit. */
    paddy_motion_init(&m, 2);
    room(f);
    paddy_motion_step(&m, f, NULL);
    paddy_motion_info_t info;
    for (int k = 1; k <= 2; k++) {
        room(f);
        blob(f, k * 8, 5, 40, 40, 30);
        paddy_motion_step(&m, f, &info);
    }
    CHECK(info.cls == PADDY_MOTION_STRONG && info.bar == 100);
}

static void test_sustained_small(void) {
    /* Small motion that does not stop becomes strong after PADDY_MOTION_SUSTAIN_FRAMES hits (4 seconds at 2 frames a second). */
    paddy_motion_t m;
    paddy_motion_init(&m, 3);
    uint8_t f[N];
    int first_strong = -1, first_small = -1;
    for (int k = 0; k < 20; k++) {
        room(f);
        blob(f, 10 + (k & 1) * 40, 20, 10, 14, 240);
        add_noise(f, 3);
        int c = paddy_motion_step(&m, f, NULL);
        if (c == PADDY_MOTION_SMALL && first_small < 0) first_small = k;
        if (c == PADDY_MOTION_STRONG && first_strong < 0) first_strong = k;
    }
    CHECK(first_small == 2); /* frame 0 seeds, 1 is the first hit, 2 the second */
    CHECK(first_strong >= 0 && first_strong <= PADDY_MOTION_SUSTAIN_FRAMES + 1);
}

static void test_still_person_fades(void) {
    /* A person who sits down and stops moving fades into the background, so the screen can go dim again. */
    paddy_motion_t m;
    paddy_motion_init(&m, 2);
    uint8_t f[N];
    for (int k = 0; k < 6; k++) {
        room(f);
        add_noise(f, 3);
        paddy_motion_step(&m, f, NULL);
    }
    int last_hit = -1;
    for (int k = 0; k < 30; k++) {
        room(f);
        blob(f, 30, 15, 16, 36, 60);
        add_noise(f, 3);
        if (paddy_motion_step(&m, f, NULL) != PADDY_MOTION_NONE) last_hit = k;
    }
    CHECK(last_hit >= 1 && last_hit <= 10);
}

static void test_noise(void) {
    /* Heavy noise at every level: no frame is motion. */
    for (int level = 1; level <= 3; level++) {
        paddy_motion_t m;
        paddy_motion_init(&m, level);
        run_t r = {0};
        uint8_t f[N];
        for (int k = 0; k < 200; k++) {
            room(f);
            add_noise(f, 5);
            feed(&m, f, &r);
        }
        CHECK(r.worst == PADDY_MOTION_NONE);
    }
}

static void test_downscale(void) {
    uint8_t dst[N];
    /* A flat 128 picture stays 128 at any size. */
    uint8_t big[320 * 240];
    memset(big, 128, sizeof big);
    CHECK(paddy_motion_downscale(big, 320, 240, 320, PADDY_PIX_GRAY8, dst, W, H));
    int ok = 1;
    for (int i = 0; i < N; i++) ok &= dst[i] == 128;
    CHECK(ok);
    /* A white 16 x 16 square at (160,120) lands on the values 40..43 by 30..33 (4 pixels per value each way). */
    memset(big, 0, sizeof big);
    for (int y = 120; y < 136; y++)
        for (int x = 160; x < 176; x++) big[y * 320 + x] = 255;
    CHECK(paddy_motion_downscale(big, 320, 240, 320, PADDY_PIX_GRAY8, dst, W, H));
    CHECK(dst[30 * W + 40] == 255 && dst[33 * W + 43] == 255 && dst[29 * W + 40] == 0 && dst[30 * W + 44] == 0 && dst[0] == 0);
    /* The camera's own size: 1280 x 720 reduces to 80 x 60 blocks of 16 x 12, and a stride wider than the row is honored. */
    static uint8_t cam[(1280 * 2 + 16) * 720];
    int stride = 1280 * 2 + 16;
    memset(cam, 0, sizeof cam);
    for (int y = 0; y < 720; y++)
        for (int x = 0; x < 1280; x++) {
            uint16_t px = x < 640 ? 0xFFFF : 0x0000; /* white left half in RGB565 */
            cam[(size_t)y * (size_t)stride + (size_t)x * 2] = (uint8_t)(px & 0xff);
            cam[(size_t)y * (size_t)stride + (size_t)x * 2 + 1] = (uint8_t)(px >> 8);
        }
    CHECK(paddy_motion_downscale(cam, 1280, 720, stride, PADDY_PIX_RGB565, dst, W, H));
    CHECK(dst[10 * W + 5] >= 250 && dst[10 * W + 39] >= 250 && dst[10 * W + 40] == 0 && dst[59 * W + 79] == 0);
    /* RGB565 brightness: pure green is brighter than pure blue, red in between. */
    uint16_t red = 0xF800, green = 0x07E0, blue = 0x001F;
    uint8_t px[6] = {(uint8_t)(red & 0xff), (uint8_t)(red >> 8), (uint8_t)(green & 0xff), (uint8_t)(green >> 8), (uint8_t)(blue & 0xff), (uint8_t)(blue >> 8)};
    uint8_t one[3];
    CHECK(paddy_motion_downscale(px, 3, 1, 6, PADDY_PIX_RGB565, one, 3, 1));
    CHECK(one[1] > one[0] && one[0] > one[2]);
    /* Bad calls are refused instead of reading outside the picture. */
    CHECK(!paddy_motion_downscale(big, 40, 30, 40, PADDY_PIX_GRAY8, dst, W, H));       /* picture smaller than the output */
    CHECK(!paddy_motion_downscale(big, 320, 240, 100, PADDY_PIX_GRAY8, dst, W, H));    /* stride shorter than a row */
    CHECK(!paddy_motion_downscale(NULL, 320, 240, 320, PADDY_PIX_GRAY8, dst, W, H));
    CHECK(!paddy_motion_downscale(big, 0, 240, 320, PADDY_PIX_GRAY8, dst, W, H));
}

/* From a camera-sized picture to a verdict: the same path the device takes. */
static void test_end_to_end(void) {
    static uint8_t cam[640 * 480 * 2];
    uint8_t small[N];
    paddy_motion_t m;
    paddy_motion_init(&m, 2);
    int worst = 0, quiet_worst = 0;
    for (int k = 0; k < 24; k++) {
        for (int y = 0; y < 480; y++)
            for (int x = 0; x < 640; x++) {
                int v = 70 + x / 8 + y / 12 + noise(4);
                if (k >= 12) { /* a person-sized rectangle walking across */
                    int bx = 40 + (k - 12) * 40;
                    if (x >= bx && x < bx + 110 && y >= 120 && y < 400) v = 25;
                }
                int r5 = clamp8(v) >> 3, g6 = clamp8(v) >> 2, b5 = clamp8(v) >> 3;
                uint16_t p = (uint16_t)((r5 << 11) | (g6 << 5) | b5);
                cam[((size_t)y * 640 + (size_t)x) * 2] = (uint8_t)(p & 0xff);
                cam[((size_t)y * 640 + (size_t)x) * 2 + 1] = (uint8_t)(p >> 8);
            }
        CHECK(paddy_motion_downscale(cam, 640, 480, 640 * 2, PADDY_PIX_RGB565, small, W, H));
        int c = paddy_motion_step(&m, small, NULL);
        if (k < 12 && c > quiet_worst) quiet_worst = c;
        if (k >= 12 && c > worst) worst = c;
    }
    CHECK(quiet_worst == PADDY_MOTION_NONE);
    CHECK(worst == PADDY_MOTION_STRONG);
}

static void test_reset_and_level_change(void) {
    paddy_motion_t m;
    paddy_motion_init(&m, 2);
    uint8_t f[N];
    room(f);
    paddy_motion_step(&m, f, NULL);
    CHECK(m.seeded);
    paddy_motion_reset(&m);
    CHECK(!m.seeded);
    /* After a reset the next frame seeds again, even when the scene changed completely while the camera was off. */
    memset(f, 30, sizeof f);
    CHECK(paddy_motion_step(&m, f, NULL) == PADDY_MOTION_NONE && m.seeded);
    paddy_motion_set_level(&m, 99);
    CHECK(m.level == 2);
    paddy_motion_set_level(&m, 3);
    CHECK(m.level == 3);
    CHECK(paddy_motion_step(NULL, f, NULL) == PADDY_MOTION_NONE && paddy_motion_step(&m, NULL, NULL) == PADDY_MOTION_NONE);
}

static void test_screen_rules(void) {
    /* Strong motion wakes a screen that is dim or off, and does nothing to one that is already full. */
    CHECK(paddy_presence_act(PADDY_MOTION_STRONG, 1) == PADDY_PRES_WAKE);
    CHECK(paddy_presence_act(PADDY_MOTION_STRONG, 2) == PADDY_PRES_WAKE);
    CHECK(paddy_presence_act(PADDY_MOTION_STRONG, 0) == PADDY_PRES_NONE);
    /* Small motion lifts an off screen to a glow and leaves a dim one alone. */
    CHECK(paddy_presence_act(PADDY_MOTION_SMALL, 2) == PADDY_PRES_GLOW);
    CHECK(paddy_presence_act(PADDY_MOTION_SMALL, 1) == PADDY_PRES_NONE);
    CHECK(paddy_presence_act(PADDY_MOTION_SMALL, 0) == PADDY_PRES_NONE);
    CHECK(paddy_presence_act(PADDY_MOTION_NONE, 2) == PADDY_PRES_NONE);
    CHECK(PADDY_PRESENCE_DIM_PCT == 15);
    /* The hold time is the saver delay, 5 minutes when the saver is Off. */
    CHECK(paddy_presence_hold_ms(2) == 120000u && paddy_presence_hold_ms(5) == 300000u && paddy_presence_hold_ms(10) == 600000u);
    CHECK(paddy_presence_hold_ms(0) == 300000u);
    /* A screen that would be off stays dim for the hold after motion, then goes off. Full and dim stages are untouched. */
    CHECK(paddy_presence_stage(2, 1000, 5) == 1);
    CHECK(paddy_presence_stage(2, 299999, 5) == 1);
    CHECK(paddy_presence_stage(2, 300000, 5) == 2);
    CHECK(paddy_presence_stage(2, UINT32_MAX, 5) == 2); /* no motion ever */
    CHECK(paddy_presence_stage(1, 1000, 5) == 1 && paddy_presence_stage(0, 1000, 5) == 0);
}

int main(void) {
    test_levels();
    test_still_scene();
    test_slow_light();
    test_flicker();
    test_one_frame_flash();
    test_person_walks_in();
    test_small_versus_strong();
    test_sustained_small();
    test_still_person_fades();
    test_noise();
    test_downscale();
    test_end_to_end();
    test_reset_and_level_change();
    test_screen_rules();
    printf("%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
