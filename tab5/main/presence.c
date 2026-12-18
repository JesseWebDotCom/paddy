/* presence.c: the Tab5's front camera as a motion sensor, for "Wake when someone is near".
 *
 * What it does: while the screen is off, dim or on the idle screen (and the setting is on), it reads about 2 pictures a second
 * from the front camera (SC2356 on the MIPI-CSI port, driven by Espressif's esp_video), reduces each to 80 x 60 brightness values
 * and gives them to paddy_motion.c. The verdict (none, small, strong) goes to the screens (paddy_ui_motion), which dim or wake.
 * No picture is stored or sent: the camera's two frame buffers are overwritten by the next frame, the 80 x 60 values are
 * overwritten by the next picture, and the motion code keeps only a running background of brightness numbers.
 *
 * When it runs: only while the idle screen is up (mode WATCH), or while the "Test it" screen is open (mode TEST). In mode OFF the
 * camera stream is stopped (the sensor idles). It stops at once when the screen wakes.
 *
 * Memory (read tab5/LESSONS.md first): internal memory is the scarce part. So
 *   - nothing here runs, and no memory is taken, until the setting has been turned on once and the Tab5 restarted. At boot,
 *     presence_boot runs before the display (after camera_prepare and mirror_prepare, which hold the hardware JPEG decoder and
 *     encoder). esp_video is built without its JPEG devices, so it never touches the JPEG engine those two already own.
 *   - the camera driver's frame buffers are in PSRAM (esp_video allocates them there), and so are the 80 x 60 picture, the motion
 *     state and the task stack.
 *   - the internal memory is measured before and after the camera starts. Too little before, and the camera is not started
 *     (turning the setting on later asks for a restart). Too much used, and the camera is shut down again. The limits are
 *     Kconfig numbers (PADDY_PRESENCE_MIN_FREE_KB, PADDY_PRESENCE_MAX_USE_KB), set by guess, to be tuned on a unit.
 *   - IDF's failure paths can panic. A marker in flash is written before the camera starts and cleared when it has worked. If the
 *     last start never finished, this build is marked bad, the setting is hidden, and nothing is tried again until a different
 *     build is installed.
 * If the camera cannot start for any reason, the setting is hidden (paddy_ui_set_presence_state) and the reason is logged.
 *
 * Auto appearance (Theme: Auto) uses the same camera as a light sensor. Every picture this file already judges also gives one number, the
 * mean brightness of the 80 x 60 values; about every 10 seconds the mean of those goes to paddy_ui_ambient. When the camera is not
 * streaming for presence (the screen is lit, or "Wake when someone is near" is off), a short look is taken every PADDY_AMB_SLOW_MS
 * (45 s): the stream starts, 3 pictures are skipped, 2 are averaged, the stream stops. It happens only while the screens say it is wanted
 * (presence_ambient), which is only while Theme is Auto. The camera is prepared at boot when Theme is Auto even if the presence setting
 * is off (the camera needs internal memory that is only plentiful at start-up). When the camera cannot work the screens fall back to the
 * time of day (presence_ui_state tells them). No picture is kept: only the one number leaves this file.
 *
 * NOT RUN ON A DEVICE: this file was written against the esp_video and board package sources in tab5/managed_components and
 * compile checked, never run. Expect to tune it on a real Tab5. */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <unistd.h>

#include "bsp/m5stack_tab5.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_video_device.h"
#include "esp_video_init.h"
#include "esp_video_ioctl.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "linux/videodev2.h"
#include "nvs.h"
#include "paddy_ambient.h"
#include "paddy_app.h"
#include "paddy_motion.h"
#include "paddy_ui.h"
#include "sdkconfig.h"

static const char *TAG = "presence";

#ifndef CONFIG_PADDY_PRESENCE_MIN_FREE_KB
#define CONFIG_PADDY_PRESENCE_MIN_FREE_KB 96
#endif
#ifndef CONFIG_PADDY_PRESENCE_MAX_USE_KB
#define CONFIG_PADDY_PRESENCE_MAX_USE_KB 64
#endif

#define FRAME_PERIOD_US (1000000 / PADDY_MOTION_FPS)
#define BUF_COUNT 2

static volatile int s_state = PRESENCE_UNTRIED;
static volatile int s_mode = PADDY_PMODE_OFF;
static volatile bool s_on;
static volatile bool s_amb_want;     /* the screens want brightness samples (Theme is Auto) */
static volatile bool s_amb_boot;     /* Theme was Auto at boot: the camera is prepared even if the presence setting is off */
static int64_t s_amb_due_us;         /* the next short look, when the camera is not streaming for presence */
static int64_t s_amb_report_us;      /* when the last number was handed over (while streaming) */
static uint32_t s_amb_sum, s_amb_n;  /* the pictures since then */
static bool s_quiet_log;             /* the short looks do not log every start and stop */
static volatile int s_level = 2;
static volatile bool s_prep_req;
static bool s_booted_ui; /* the screens exist, so a change of state can be told to them */

static int s_fd = -1;
static void *s_buf[BUF_COUNT];
static bool s_bufs_ready, s_streaming, s_first_frame_seen;
static uint32_t s_w, s_h, s_stride;
static paddy_pix_t s_pix = PADDY_PIX_RGB565;
static paddy_motion_t *s_mo;
static uint8_t *s_small;
static TaskHandle_t s_task;

/* ---- the crash marker (nvs namespace "paddy": pres_try = 1 while the camera is starting, pres_bad = the build that failed) ---- */

/* NVS reads on a PSRAM stack assert too (esp_flash_read takes the cache offline; seen on the unit 2026-12-18, the real cause of the
 * "Wake when near" reboot). So the marker reads also run on a short internal-stack task. */
typedef struct { int32_t v; char bad[40]; TaskHandle_t who; } nvsr_t;
static void nvs_read_task(void *arg) {
    nvsr_t *r = arg;
    nvs_handle_t h;
    size_t n = sizeof r->bad;
    if (nvs_open("paddy", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_i32(h, "pres_try", &r->v);
        nvs_get_str(h, "pres_bad", r->bad, &n);
        nvs_close(h);
    }
    xTaskNotifyGive(r->who);
    vTaskDelete(NULL);
}
static void nvs_read_marks(nvsr_t *r) {
    memset(r, 0, sizeof *r);
    r->who = xTaskGetCurrentTaskHandle();
    if (xTaskCreate(nvs_read_task, "pres_nvr", 3072, r, 5, NULL) == pdPASS) ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(3000));
}

static int guard_try(void) {
    nvsr_t r;
    nvs_read_marks(&r);
    return (int)r.v;
}

/* The presence task keeps its stack in PSRAM, and a flash write (NVS) asserts when it runs on a PSRAM stack. So the writes run on a short task with an
 * internal stack and the caller waits for it (the marker must be on flash before the camera starts). */
typedef struct { int v; const char *bad; TaskHandle_t who; } nvsw_t;
extern void paddy_flash_stack_check(const char *who);
static void nvs_write_task(void *arg) {
    paddy_flash_stack_check("presence_nvs");
    nvsw_t *w = arg;
    nvs_handle_t h;
    if (nvs_open("paddy", NVS_READWRITE, &h) == ESP_OK) {
        if (w->bad) nvs_set_str(h, "pres_bad", w->bad);
        nvs_set_i32(h, "pres_try", w->v);
        nvs_commit(h);
        nvs_close(h);
    }
    xTaskNotifyGive(w->who);
    vTaskDelete(NULL);
}
static void nvs_write_internal(int v, const char *bad) {
    nvsw_t w = {v, bad, xTaskGetCurrentTaskHandle()};
    if (xTaskCreate(nvs_write_task, "pres_nvs", 3072, &w, 5, NULL) == pdPASS) ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(3000));
}

static void guard_set(int v) { nvs_write_internal(v, NULL); }

static bool bad_here(void) {
    nvsr_t r;
    nvs_read_marks(&r);
    return r.bad[0] && !strcmp(r.bad, esp_app_get_description()->version);
}

static void mark_bad(const char *why) {
    ESP_LOGE(TAG, "The front camera is off for this build: %s. Wake when someone is near is hidden. It is tried again after an update.", why);
    nvs_write_internal(0, esp_app_get_description()->version);
    s_state = PRESENCE_UNAVAILABLE;
}

int presence_ui_state(void) {
    switch (s_state) {
    case PRESENCE_NEEDS_RESTART: return PADDY_PSTATE_RESTART;
    case PRESENCE_UNAVAILABLE: return PADDY_PSTATE_UNAVAILABLE;
    default: return PADDY_PSTATE_READY; /* ready, or not tried yet: the setting shows */
    }
}

static void tell_screens(void) {
    if (!s_booted_ui) return;
    bsp_display_lock(0);
    paddy_ui_set_presence_state(presence_ui_state());
    bsp_display_unlock();
}

/* ---- starting the camera ---- */

static void free_state_memory(void) {
    if (s_mo) { heap_caps_free(s_mo); s_mo = NULL; }
    if (s_small) { heap_caps_free(s_small); s_small = NULL; }
}

static void close_camera(void) {
    if (s_fd >= 0) { close(s_fd); s_fd = -1; }
    esp_video_deinit();
    s_bufs_ready = s_streaming = false;
}

/* Brings the camera driver up and reads its picture format. at_boot: false means the app has been running, so the internal memory
 * is not what it was before Wi-Fi started and a shortage asks for a restart instead of failing for good. */
static int prepare(bool at_boot) {
    if (s_state != PRESENCE_UNTRIED) return s_state;
#if !CONFIG_CAMERA_SC202CS || !CONFIG_PADDY_PRESENCE_CAMERA
    ESP_LOGW(TAG, "The front camera is off in this build (CONFIG_PADDY_PRESENCE_CAMERA, or the sensor driver CONFIG_CAMERA_SC202CS, is off), so Wake when someone is near is hidden.");
    s_state = PRESENCE_UNAVAILABLE;
    return s_state;
#else
#if CONFIG_PADDY_PRESENCE_DIAG
    if (false) {
#else
    if (bad_here()) {
#endif
        ESP_LOGW(TAG, "The front camera failed on this build earlier; not trying again until an update.");
        s_state = PRESENCE_UNAVAILABLE;
        return s_state;
    }
#if CONFIG_PADDY_PRESENCE_DIAG
    if (guard_try() == 99) {
#else
    if (guard_try() == 1) {
#endif
        mark_bad("the last start-up of the camera never finished (a crash or a reset)");
        return s_state;
    }
    size_t before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    ESP_LOGI(TAG, "before the camera: internal free %u (largest %u), PSRAM free %u", (unsigned)before,
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    if (before < (size_t)CONFIG_PADDY_PRESENCE_MIN_FREE_KB * 1024) {
        if (at_boot) {
            ESP_LOGW(TAG, "Only %u bytes of internal memory are free (the camera wants %u). Wake when someone is near is hidden.",
                     (unsigned)before, (unsigned)CONFIG_PADDY_PRESENCE_MIN_FREE_KB * 1024);
            s_state = PRESENCE_UNAVAILABLE;
        } else {
            ESP_LOGW(TAG, "Not enough internal memory to start the camera now (%u free). It starts after the next restart.", (unsigned)before);
            s_state = PRESENCE_NEEDS_RESTART;
        }
        return s_state;
    }
    s_mo = heap_caps_calloc(1, sizeof(paddy_motion_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_small = heap_caps_malloc(PADDY_MOTION_PIXELS, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_mo || !s_small) {
        free_state_memory();
        mark_bad("no PSRAM for the motion picture");
        return s_state;
    }
    paddy_motion_init(s_mo, s_level);

    guard_set(1); /* a crash from here to the end of this function is remembered */
    esp_err_t e = bsp_camera_start(NULL);
    if (e != ESP_OK) {
        guard_set(0);
        free_state_memory();
        char why[96];
        snprintf(why, sizeof why, "the camera driver did not start (%s); no sensor found, or the sensor driver does not match it", esp_err_to_name(e));
        mark_bad(why);
        return s_state;
    }
    s_fd = open(ESP_VIDEO_MIPI_CSI_DEVICE_NAME, O_RDONLY);
    if (s_fd < 0) {
        guard_set(0);
        close_camera();
        free_state_memory();
        mark_bad("the camera device could not be opened");
        return s_state;
    }
    struct v4l2_format fmt = {.type = V4L2_BUF_TYPE_VIDEO_CAPTURE};
    bool ok = ioctl(s_fd, VIDIOC_G_FMT, &fmt) == 0;
    if (ok && fmt.fmt.pix.pixelformat != V4L2_PIX_FMT_RGB565 && fmt.fmt.pix.pixelformat != V4L2_PIX_FMT_GREY) {
        fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_RGB565; /* ask for what paddy_motion reads */
        ok = ioctl(s_fd, VIDIOC_S_FMT, &fmt) == 0;
    }
    if (ok) {
        s_w = fmt.fmt.pix.width;
        s_h = fmt.fmt.pix.height;
        s_pix = fmt.fmt.pix.pixelformat == V4L2_PIX_FMT_GREY ? PADDY_PIX_GRAY8 : PADDY_PIX_RGB565;
        s_stride = fmt.fmt.pix.bytesperline ? fmt.fmt.pix.bytesperline : s_w * (s_pix == PADDY_PIX_RGB565 ? 2 : 1);
        ok = s_w >= PADDY_MOTION_W && s_h >= PADDY_MOTION_H && s_w <= 4096 && s_h <= 4096;
    }
    if (!ok) {
        guard_set(0);
        close_camera();
        free_state_memory();
        mark_bad("the camera gave no usable picture format");
        return s_state;
    }
    size_t after = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    size_t used = before > after ? before - after : 0;
    ESP_LOGI(TAG, "front camera ready: %ux%u %s, stride %u; internal memory used %u bytes (%u free now, largest %u)", (unsigned)s_w, (unsigned)s_h,
             s_pix == PADDY_PIX_RGB565 ? "RGB565" : "gray", (unsigned)s_stride, (unsigned)used, (unsigned)after,
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
    if (used > (size_t)CONFIG_PADDY_PRESENCE_MAX_USE_KB * 1024) {
        guard_set(0);
        close_camera();
        free_state_memory();
        char why[80];
        snprintf(why, sizeof why, "the camera took %u bytes of internal memory (limit %u)", (unsigned)used, (unsigned)CONFIG_PADDY_PRESENCE_MAX_USE_KB * 1024);
        mark_bad(why);
        return s_state;
    }
    guard_set(0);
    s_state = PRESENCE_READY;
    return s_state;
#endif
}

void presence_boot(bool setting_on, bool ambient, int level) {
#if !CONFIG_PADDY_PRESENCE_CAMERA
    s_state = PRESENCE_UNAVAILABLE; /* the camera option is off in this build: never started, the setting stays hidden */
#endif
    s_on = setting_on;
    s_amb_boot = ambient;
    s_level = paddy_motion_level_clamp(level);
    if (!setting_on && !ambient) return; /* nothing is started, and no memory is used, until the presence setting is on or Theme is Auto */
    prepare(true);
}

/* ---- streaming ---- */

static bool stream_start(void) {
    const int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (!s_bufs_ready) {
        struct v4l2_requestbuffers req = {.count = BUF_COUNT, .type = type, .memory = V4L2_MEMORY_MMAP};
        if (ioctl(s_fd, VIDIOC_REQBUFS, &req) != 0) { ESP_LOGW(TAG, "REQBUFS failed (errno %d)", errno); return false; }
        for (int i = 0; i < BUF_COUNT; i++) {
            struct v4l2_buffer b = {.type = type, .memory = V4L2_MEMORY_MMAP, .index = (uint32_t)i};
            if (ioctl(s_fd, VIDIOC_QUERYBUF, &b) != 0) { ESP_LOGW(TAG, "QUERYBUF failed (errno %d)", errno); return false; }
            s_buf[i] = mmap(NULL, b.length, PROT_READ | PROT_WRITE, MAP_SHARED, s_fd, b.m.offset);
            if (!s_buf[i] || s_buf[i] == MAP_FAILED) { s_buf[i] = NULL; ESP_LOGW(TAG, "mmap of frame buffer %d failed", i); return false; }
        }
        s_bufs_ready = true;
    }
    struct timeval tv = {.tv_sec = 2, .tv_usec = 0};
    ioctl(s_fd, VIDIOC_S_DQBUF_TIMEOUT, &tv); /* a stalled sensor ends the wait instead of hanging the task */
    for (int i = 0; i < BUF_COUNT; i++) {
        struct v4l2_buffer b = {.type = type, .memory = V4L2_MEMORY_MMAP, .index = (uint32_t)i};
        if (ioctl(s_fd, VIDIOC_QBUF, &b) != 0) { ESP_LOGW(TAG, "QBUF failed (errno %d)", errno); return false; }
    }
    if (!s_first_frame_seen) guard_set(1); /* the first STREAMON on this boot: a crash here is remembered too */
    if (ioctl(s_fd, VIDIOC_STREAMON, &type) != 0) {
        if (!s_first_frame_seen) guard_set(0);
        ESP_LOGW(TAG, "STREAMON failed (errno %d)", errno);
        return false;
    }
    paddy_motion_reset(s_mo); /* the room may have changed while the camera was off */
    s_streaming = true;
    s_amb_report_us = esp_timer_get_time(); /* the first number comes after a full period of pictures */
    s_amb_sum = s_amb_n = 0;
    if (!s_quiet_log) ESP_LOGI(TAG, "front camera streaming (mode %d)", (int)s_mode);
    return true;
}

static void stream_stop(void) {
    const int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (s_streaming) ioctl(s_fd, VIDIOC_STREAMOFF, &type);
    s_streaming = false;
    if (!s_quiet_log) ESP_LOGI(TAG, "front camera stopped");
}

static void fail_streaming(const char *why) {
    stream_stop();
    s_mode = PADDY_PMODE_OFF;
    close_camera();
    free_state_memory();
    mark_bad(why);
    tell_screens();
}

/* One brightness number for the screens (Theme: Auto). The log line is how the thresholds in paddy_ambient.h get tuned on a real unit. */
static void ambient_report(int luma) {
    ESP_LOGI(TAG, "ambient: luma %d (dark below %d, light above %d)", luma, PADDY_AMB_DARK_BELOW, PADDY_AMB_LIGHT_ABOVE);
    bsp_display_lock(0);
    paddy_ui_ambient(luma);
    bsp_display_unlock();
}

/* A picture already reduced to 80 x 60 values counts toward the next number while the screens want them. */
static void ambient_feed(void) {
    if (!s_amb_want) return;
    s_amb_sum += (uint32_t)paddy_amb_mean(s_small, PADDY_MOTION_PIXELS);
    s_amb_n++;
    int64_t now = esp_timer_get_time();
    if (now - s_amb_report_us >= (int64_t)PADDY_AMB_SAMPLE_MS * 1000 && s_amb_n > 0) {
        int luma = (int)(s_amb_sum / s_amb_n);
        s_amb_sum = s_amb_n = 0;
        s_amb_report_us = now;
        ambient_report(luma);
    }
}

/* Judges one frame and tells the screens. */
static void judge(const uint8_t *frame) {
    if (!paddy_motion_downscale(frame, (int)s_w, (int)s_h, (int)s_stride, s_pix, s_small, PADDY_MOTION_W, PADDY_MOTION_H)) return;
    ambient_feed();
    paddy_motion_info_t info;
    int cls = paddy_motion_step(s_mo, s_small, &info);
    static int last_cls;
    bool test = s_mode == PADDY_PMODE_TEST;
    if (cls != PADDY_MOTION_NONE || cls != last_cls || test) {
        bsp_display_lock(0);
        paddy_ui_motion(cls, info.bar, info.tick);
        bsp_display_unlock();
    }
    last_cls = cls;
}

static void capture_loop(void) {
    const int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    int64_t last = 0;
    int errs = 0;
    while (s_mode != PADDY_PMODE_OFF && s_state == PRESENCE_READY) {
        struct v4l2_buffer b = {.type = type, .memory = V4L2_MEMORY_MMAP};
        if (ioctl(s_fd, VIDIOC_DQBUF, &b) != 0) {
            if (++errs >= 3) { fail_streaming("the camera stopped sending pictures"); return; }
            continue;
        }
        errs = 0;
        if (!s_first_frame_seen) { s_first_frame_seen = true; guard_set(0); ESP_LOGI(TAG, "first front camera picture arrived"); }
        int64_t now = esp_timer_get_time();
        if ((b.flags & V4L2_BUF_FLAG_DONE) && b.index < BUF_COUNT && s_buf[b.index] && now - last >= FRAME_PERIOD_US) {
            judge((const uint8_t *)s_buf[b.index]);
            last = now;
        }
        ioctl(s_fd, VIDIOC_QBUF, &b); /* give the buffer back at once: the next frame overwrites this one */
    }
}

/* A short look for the room's brightness while nothing else runs the camera: start the stream, skip 3 pictures (the sensor has no auto
 * exposure, but the first pictures after STREAMON can still be dark), average the next 2, stop. About a second. */
static void ambient_slow_sample(void) {
    const int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    s_quiet_log = true;
    if (!stream_start()) { s_quiet_log = false; fail_streaming("the camera would not start streaming"); return; }
    uint32_t sum = 0;
    int got = 0, seen = 0, errs = 0;
    while (got < 2 && seen < 12 && s_mode == PADDY_PMODE_OFF && s_amb_want) {
        struct v4l2_buffer b = {.type = type, .memory = V4L2_MEMORY_MMAP};
        if (ioctl(s_fd, VIDIOC_DQBUF, &b) != 0) {
            if (++errs >= 3) { s_quiet_log = false; fail_streaming("the camera stopped sending pictures"); return; }
            continue;
        }
        errs = 0;
        seen++;
        if (!s_first_frame_seen) { s_first_frame_seen = true; guard_set(0); ESP_LOGI(TAG, "first front camera picture arrived"); }
        if (seen > 3 && (b.flags & V4L2_BUF_FLAG_DONE) && b.index < BUF_COUNT && s_buf[b.index] &&
            paddy_motion_downscale((const uint8_t *)s_buf[b.index], (int)s_w, (int)s_h, (int)s_stride, s_pix, s_small, PADDY_MOTION_W, PADDY_MOTION_H)) {
            sum += (uint32_t)paddy_amb_mean(s_small, PADDY_MOTION_PIXELS);
            got++;
        }
        ioctl(s_fd, VIDIOC_QBUF, &b);
    }
    stream_stop();
    s_quiet_log = false;
    if (got > 0) ambient_report((int)(sum / (uint32_t)got));
}

static void presence_task(void *arg) {
    (void)arg;
    for (;;) {
        if (s_prep_req) {
            s_prep_req = false;
            if (s_on || s_amb_want) {
                prepare(false);
                tell_screens();
            }
        }
        if (s_mode != PADDY_PMODE_OFF && s_state == PRESENCE_READY && s_fd >= 0) {
            if (!s_streaming && !stream_start()) { fail_streaming("the camera would not start streaming"); continue; }
            capture_loop();
            if (s_streaming && s_state == PRESENCE_READY) stream_stop();
            continue;
        }
        if (s_streaming) stream_stop();
        if (s_amb_want && s_state == PRESENCE_READY && s_fd >= 0 && s_mode == PADDY_PMODE_OFF && esp_timer_get_time() >= s_amb_due_us) {
            ambient_slow_sample();
            s_amb_due_us = esp_timer_get_time() + (int64_t)PADDY_AMB_SLOW_MS * 1000;
            continue;
        }
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));
    }
}

void presence_start(void) {
    if (s_task) return;
#if !CONFIG_PADDY_PRESENCE_CAMERA
    s_state = PRESENCE_UNAVAILABLE;
    return;
#endif
    s_booted_ui = true;
    if (xTaskCreateWithCaps(presence_task, "paddy_pres", 8192, NULL, 3, &s_task, MALLOC_CAP_SPIRAM) != pdPASS) {
        ESP_LOGW(TAG, "Could not start the presence task; Wake when someone is near is hidden.");
        s_task = NULL;
        s_state = PRESENCE_UNAVAILABLE;
    }
}

void presence_configure(bool on, int level) {
    s_on = on;
    s_level = paddy_motion_level_clamp(level);
    if (s_mo) paddy_motion_set_level(s_mo, s_level);
    if (on && s_state == PRESENCE_UNTRIED && s_task) {
        s_prep_req = true; /* the task does it: the caller holds the screen lock */
        xTaskNotifyGive(s_task);
    }
}

/* The screens say whether they want the room's brightness (Theme is Auto and the screen can show a change). Turning it on takes a look at once. */
void presence_ambient(bool want) {
    bool was = s_amb_want;
    s_amb_want = want;
    if (want && !was) {
        s_amb_due_us = 0;
        if (s_state == PRESENCE_UNTRIED && s_task) s_prep_req = true; /* Auto was chosen while the app runs: try the camera now */
    }
    if (s_task) xTaskNotifyGive(s_task);
}

void presence_mode(int mode) {
    s_mode = mode;
    if (s_task) xTaskNotifyGive(s_task);
}
