/* Motion sensing for "Wake when someone is near". See paddy_motion.h for how a frame is judged. Pure C, no hardware. */
#include "paddy_motion.h"

#include <string.h>

int paddy_motion_level_clamp(int level) { return level >= 1 && level <= 3 ? level : 2; }

paddy_motion_params_t paddy_motion_params(int level) {
    switch (paddy_motion_level_clamp(level)) {
    case 1: return (paddy_motion_params_t){30, 40, 160}; /* Low: only a big, clear change counts */
    case 3: return (paddy_motion_params_t){12, 8, 60};   /* High: a hand wave counts */
    default: return (paddy_motion_params_t){20, 20, 100};
    }
}

static int luma565(const uint8_t *p) {
    unsigned v = (unsigned)p[0] | ((unsigned)p[1] << 8);
    unsigned r = (v >> 11) & 31u, g = (v >> 5) & 63u, b = v & 31u;
    return (int)(((r << 3) * 77u + (g << 2) * 150u + (b << 3) * 29u) >> 8);
}

bool paddy_motion_downscale(const uint8_t *src, int sw, int sh, int stride, paddy_pix_t fmt, uint8_t *dst, int dw, int dh) {
    if (!src || !dst || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0 || sw < dw || sh < dh) return false;
    int bpp = fmt == PADDY_PIX_RGB565 ? 2 : 1;
    if (stride < sw * bpp) return false;
    for (int dy = 0; dy < dh; dy++) {
        int y0 = dy * sh / dh, y1 = (dy + 1) * sh / dh, bh = y1 - y0;
        int ny = bh < 4 ? bh : 4;
        for (int dx = 0; dx < dw; dx++) {
            int x0 = dx * sw / dw, x1 = (dx + 1) * sw / dw, bw = x1 - x0;
            int nx = bw < 4 ? bw : 4;
            unsigned sum = 0;
            for (int j = 0; j < ny; j++) {
                int y = y0 + ((2 * j + 1) * bh) / (2 * ny);
                const uint8_t *row = src + (size_t)y * (size_t)stride;
                for (int i = 0; i < nx; i++) {
                    int x = x0 + ((2 * i + 1) * bw) / (2 * nx);
                    sum += fmt == PADDY_PIX_RGB565 ? (unsigned)luma565(row + (size_t)x * 2) : row[x];
                }
            }
            dst[dy * dw + dx] = (uint8_t)(sum / (unsigned)(nx * ny));
        }
    }
    return true;
}

void paddy_motion_reset(paddy_motion_t *m) {
    m->seeded = false;
    m->hit_run = 0;
}

void paddy_motion_init(paddy_motion_t *m, int level) {
    memset(m, 0, sizeof *m);
    m->level = paddy_motion_level_clamp(level);
}

void paddy_motion_set_level(paddy_motion_t *m, int level) { m->level = paddy_motion_level_clamp(level); }

int paddy_motion_step(paddy_motion_t *m, const uint8_t *frame, paddy_motion_info_t *info) {
    paddy_motion_info_t none = {0};
    if (info) *info = none;
    if (!m || !frame) return PADDY_MOTION_NONE;
    if (!m->seeded) {
        for (int i = 0; i < PADDY_MOTION_PIXELS; i++) m->bg[i] = (uint16_t)(frame[i] << 4);
        m->seeded = true;
        m->hit_run = 0;
        return PADDY_MOTION_NONE;
    }
    paddy_motion_params_t p = paddy_motion_params(m->level);

    /* The middle change over the whole picture: a uniform brightness change (lights, exposure, flicker) shows up here and
     * is taken off, while a person covering less than half the picture does not move the middle. */
    memset(m->hist, 0, sizeof m->hist);
    for (int i = 0; i < PADDY_MOTION_PIXELS; i++) {
        int d16 = (int)(frame[i] << 4) - (int)m->bg[i]; /* -4080 .. 4080 */
        m->hist[(d16 + 4096) >> 4]++;
    }
    int acc = 0, mid = 256;
    for (int b = 0; b < 512; b++) {
        acc += m->hist[b];
        if (acc * 2 >= PADDY_MOTION_PIXELS) { mid = b; break; }
    }
    int shift16 = (mid - 256) * 16 + 8;
    int thr16 = p.pixel_thresh * 16;

    int area = 0;
    for (int i = 0; i < PADDY_MOTION_PIXELS; i++) {
        int cur16 = (int)(frame[i] << 4);
        int a = cur16 - (int)m->bg[i] - shift16;
        if (a > thr16 || a < -thr16) area++;
        m->bg[i] = (uint16_t)((int)m->bg[i] + (cur16 - (int)m->bg[i]) / 4);
    }
    int area_pm = area * 1000 / PADDY_MOTION_PIXELS;
    bool hit = area_pm >= p.min_pm;
    m->hit_run = hit ? (m->hit_run < 1000 ? m->hit_run + 1 : m->hit_run) : 0;

    int cls = PADDY_MOTION_NONE;
    if (m->hit_run >= 2) cls = (area_pm >= p.strong_pm || m->hit_run >= PADDY_MOTION_SUSTAIN_FRAMES) ? PADDY_MOTION_STRONG : PADDY_MOTION_SMALL;
    if (info) {
        int bar = area_pm * 100 / p.strong_pm, tick = p.min_pm * 100 / p.strong_pm;
        info->cls = cls;
        info->area_pm = area_pm;
        info->bar = bar > 100 ? 100 : bar;
        info->tick = tick > 100 ? 100 : tick;
        info->hit_run = m->hit_run;
    }
    return cls;
}

/* ---------- what the screen does with it ---------- */

paddy_pres_act_t paddy_presence_act(int motion_cls, int stage) {
    if (motion_cls == PADDY_MOTION_STRONG) return stage == 0 ? PADDY_PRES_NONE : PADDY_PRES_WAKE; /* the screen is already full */
    if (motion_cls == PADDY_MOTION_SMALL && stage == 2) return PADDY_PRES_GLOW;
    return PADDY_PRES_NONE;
}

uint32_t paddy_presence_hold_ms(int idle_min) { return (uint32_t)(idle_min > 0 ? idle_min : 5) * 60000u; }

int paddy_presence_stage(int base, uint32_t motion_age_ms, int idle_min) {
    if (base == 2 && motion_age_ms < paddy_presence_hold_ms(idle_min)) return 1;
    return base;
}
