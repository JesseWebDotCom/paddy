/* Motion sensing for "Wake when someone is near" (the Tab5's front camera used as a motion sensor).
 *
 * Pure C with no hardware: the device code (tab5/main/presence.c) hands this module small gray pictures and acts on the answer,
 * and tab5/tests/test_motion.c feeds it made-up pictures. Nothing here keeps a picture. The only memory of the scene is a
 * running background of 80 x 60 brightness values, and it never leaves the module.
 *
 * How a frame is judged:
 *   1. The camera frame is reduced to PADDY_MOTION_W x PADDY_MOTION_H brightness values (paddy_motion_downscale).
 *   2. Each value is compared with the running background. The middle (median) change over the whole picture is taken off
 *      first, so a light switched on, a cloud, or the sensor changing its exposure moves every value alike and counts as nothing.
 *   3. A value counts as changed when it differs by more than the pixel threshold. A frame is a "hit" when the changed area is
 *      at least the minimum area.
 *   4. Motion is reported only after two hits in a row (2-frame persistence), which drops one-frame flicker.
 *   5. Persisted motion is SMALL, or STRONG when the changed area is large or the hits go on for PADDY_MOTION_SUSTAIN_FRAMES.
 *   6. The background follows the picture (a quarter of the way each frame), so slow light changes and a person who stops
 *      moving fade into it.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PADDY_MOTION_W 80
#define PADDY_MOTION_H 60
#define PADDY_MOTION_PIXELS (PADDY_MOTION_W * PADDY_MOTION_H)
#define PADDY_MOTION_FPS 2             /* frames a second the device judges */
#define PADDY_MOTION_SUSTAIN_FRAMES 8  /* hits in a row that count as sustained motion: 4 s at 2 frames a second */

/* Sensitivity, as in Settings: 1 Low, 2 Medium (default), 3 High. Anything else becomes Medium. */
int paddy_motion_level_clamp(int level);

/* What each sensitivity asks for. Values are gray levels (0..255) and parts per thousand of the picture. */
typedef struct {
    int pixel_thresh; /* a value must differ from the background by more than this to count as changed */
    int min_pm;       /* changed area that makes a frame a hit */
    int strong_pm;    /* changed area that makes persisted motion strong */
} paddy_motion_params_t;
paddy_motion_params_t paddy_motion_params(int level);

/* The pictures the downscaler reads. RGB565 is little endian, as the camera driver returns it. GRAY8 also takes raw Bayer
 * (every sample is some color, which is fine for brightness). */
typedef enum { PADDY_PIX_GRAY8 = 0, PADDY_PIX_RGB565 = 1 } paddy_pix_t;

/* Reduce a sw x sh picture (stride bytes per row) to dw x dh brightness values by averaging up to 4 x 4 samples in each block.
 * Returns false when a size is not positive or the picture is smaller than the output. */
bool paddy_motion_downscale(const uint8_t *src, int sw, int sh, int stride, paddy_pix_t fmt, uint8_t *dst, int dw, int dh);

typedef enum { PADDY_MOTION_NONE = 0, PADDY_MOTION_SMALL = 1, PADDY_MOTION_STRONG = 2 } paddy_motion_class_t;

typedef struct {
    int cls;       /* paddy_motion_class_t, after persistence */
    int area_pm;   /* changed area of this frame, parts per thousand */
    int bar;       /* 0..100 for the Test screen: area_pm against the strong threshold */
    int tick;      /* where the small threshold sits on that bar, 0..100 */
    int hit_run;   /* hits in a row, this frame included */
} paddy_motion_info_t;

typedef struct {
    uint16_t bg[PADDY_MOTION_PIXELS]; /* running background, brightness times 16 */
    uint16_t hist[512];               /* scratch for the median */
    int level;
    int hit_run;
    bool seeded;
} paddy_motion_t;

/* Start empty. The first frame only seeds the background. */
void paddy_motion_init(paddy_motion_t *m, int level);
void paddy_motion_set_level(paddy_motion_t *m, int level);
/* Forget the scene (the camera was off for a while). */
void paddy_motion_reset(paddy_motion_t *m);
/* Judge one PADDY_MOTION_W x PADDY_MOTION_H brightness picture. info may be NULL. Returns info->cls. */
int paddy_motion_step(paddy_motion_t *m, const uint8_t *frame, paddy_motion_info_t *info);

/* ---------- what the screen does with it ----------
 * Strong motion wakes the screen to full brightness, as a touch does. Small motion lifts a screen that is off to a dim
 * glow, and keeps a screen that is already dim from going off. The screen goes off again once there has been no motion for
 * the hold time (the "Screen saver after" delay, 5 minutes when that is Off). */
#define PADDY_PRESENCE_DIM_PCT 15 /* the glow small motion gives a screen that was off */

typedef enum { PADDY_PRES_NONE = 0, PADDY_PRES_GLOW, PADDY_PRES_WAKE } paddy_pres_act_t;
/* What to do about a motion class when the saver stage is stage (paddy_screen_t as an int: 0 full, 1 dim, 2 off). */
paddy_pres_act_t paddy_presence_act(int motion_cls, int stage);
/* How long the screen stays lit after the last motion before it may go off again, in ms. idle_min is the saver delay. */
uint32_t paddy_presence_hold_ms(int idle_min);
/* The stage to show: base is the stage the touch timers give; a screen that would be off stays dim while motion is newer than
 * the hold. motion_age_ms is the time since the last small or strong motion, UINT32_MAX when there has been none. */
int paddy_presence_stage(int base, uint32_t motion_age_ms, int idle_min);

#ifdef __cplusplus
}
#endif
