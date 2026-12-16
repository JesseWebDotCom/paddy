/* Camera: reads the server's MJPEG stream and decodes each frame with the ESP32-P4 hardware JPEG decoder
 * into an RGB565 buffer in PSRAM that the screens show. Not yet measured on a real Tab5. */
#include <stdlib.h>
#include <string.h>

#include "bsp/m5stack_tab5.h"
#include "driver/jpeg_decode.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "paddy_app.h"
#include "paddy_ui.h"

static const char *TAG = "camera";

#define MAX_W 1280
#define MAX_H 720
#define ALIGN16(x) (((x) + 15) & ~15)
#define IN_CAP (512 * 1024)

static volatile bool s_want;
static jpeg_decoder_handle_t s_dec;
static uint8_t *s_in, *s_out;
static size_t s_out_cap;
static lv_image_dsc_t s_dsc;
static bool s_shown;
static uint32_t s_ok, s_bad;
static volatile int64_t s_last_frame_us; /* when the newest frame arrived: a dropped stream keeps the last picture for a while */
#define CAM_KEEP_US (8 * 1000000LL)

/* Saved photos: their own buffers, so a photo never collides with the live stream. The server's cameras give 1280x720
 * or 1920x1080 stills; the decoded picture is scaled by LVGL when it is shown. */
#define STILL_MAX_W 1920
#define STILL_MAX_H 1088
#define STILL_IN_CAP (1024 * 1024)
static uint8_t *s_still_in, *s_still_out;
static size_t s_still_out_cap;
static lv_image_dsc_t s_still_dsc;

void camera_set_want(bool want) { s_want = want; }

static void on_jpeg(const uint8_t *jpg, size_t len, void *user) {
    (void)user;
    jpeg_decode_picture_info_t info;
    if (jpeg_decoder_get_info(jpg, (uint32_t)len, &info) != ESP_OK) { s_bad++; return; }
    if (info.width > MAX_W || info.height > MAX_H || info.width == 0 || info.height == 0) { s_bad++; return; }
    uint32_t aw = ALIGN16(info.width), ah = ALIGN16(info.height);
    jpeg_decode_cfg_t cfg = {
        .output_format = JPEG_DECODE_OUT_FORMAT_RGB565,
        .rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR, /* if red and blue look swapped on the device, switch to _RGB */
        .conv_std = JPEG_YUV_RGB_CONV_STD_BT601,
    };
    uint32_t out_size = 0;
    int64_t t0 = esp_timer_get_time();
    esp_err_t e = jpeg_decoder_process(s_dec, &cfg, jpg, (uint32_t)len, s_out, (uint32_t)s_out_cap, &out_size);
    if (e != ESP_OK) {
        s_bad++;
        if ((s_bad & 15) == 1) ESP_LOGW(TAG, "decode failed: %s (%ux%u)", esp_err_to_name(e), (unsigned)info.width, (unsigned)info.height);
        return;
    }
    s_ok++;
    s_last_frame_us = esp_timer_get_time();
    if ((s_ok % 100) == 1) ESP_LOGI(TAG, "frame %u: %ux%u decoded in %d us", (unsigned)s_ok, (unsigned)info.width, (unsigned)info.height,
                                    (int)(esp_timer_get_time() - t0));
    s_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    s_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    s_dsc.header.w = info.width;
    s_dsc.header.h = info.height;
    s_dsc.header.stride = aw * 2;
    s_dsc.data = s_out;
    s_dsc.data_size = aw * ah * 2;
    bsp_display_lock(0);
    if (!s_shown) {
        paddy_ui_set_camera(&s_dsc);
        s_shown = true;
    }
    paddy_ui_camera_updated();
    bsp_display_unlock();
}

static void still_fail(const char *msg) {
    bsp_display_lock(0);
    paddy_ui_notice(msg, true);
    paddy_ui_set_photo(NULL);
    bsp_display_unlock();
}

/* Downloads one path into s_still_in. Returns the byte count, or 0 on any failure. */
static size_t download_still(const char *path, int *status_out) {
    paddy_addr_t a;
    char token[80], url[260], auth[100];
    *status_out = -1;
    if (!net_snapshot(&a, token, sizeof token)) return 0;
    paddy_addr_url(&a, path, url, sizeof url);
    esp_http_client_config_t cfg = {.url = url, .timeout_ms = 6000, .buffer_size = 4096, .disable_auto_redirect = true};
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return 0;
    if (token[0]) {
        snprintf(auth, sizeof auth, "Bearer %s", token);
        esp_http_client_set_header(c, "Authorization", auth);
    }
    size_t got = 0;
    int status = -1;
    int64_t t0 = esp_timer_get_time();
    if (esp_http_client_open(c, 0) == ESP_OK) {
        esp_http_client_fetch_headers(c);
        status = esp_http_client_get_status_code(c);
        while (status == 200) {
            if (esp_timer_get_time() - t0 > 15 * 1000000LL) { status = -1; break; }
            int n = esp_http_client_read(c, (char *)s_still_in + got, (int)(STILL_IN_CAP - got));
            if (n > 0) { got += (size_t)n; continue; }
            if (n == 0 && esp_http_client_is_complete_data_received(c)) break;
            if (n < 0 && n != -ESP_ERR_HTTP_EAGAIN) { status = -1; break; }
            if (got >= STILL_IN_CAP) { status = -1; break; }
        }
    }
    esp_http_client_cleanup(c);
    *status_out = status;
    return status == 200 ? got : 0;
}

/* Plate pictures: the server converts the slicer's PNG to a JPEG of at most THUMB_PX, which the hardware decoder reads. They
 * have their own output buffer, so a photo never overwrites the picture on the print card. The body is "name\nplate". */
#define THUMB_PX PADDY_THUMB_PX
static uint8_t *s_thumb_out[PADDY_THUMB_SLOTS];
static size_t s_thumb_cap[PADDY_THUMB_SLOTS];
static lv_image_dsc_t s_thumb_dsc[PADDY_THUMB_SLOTS];

void camera_fetch_thumb(const char *body) {
    char name[120], enc[200], path[320];
    int slot = atoi(body), plate = 1;
    const char *l2 = strchr(body, '\n');
    const char *l3 = l2 ? strchr(l2 + 1, '\n') : NULL;
    if (!l3 || slot < 0 || slot >= PADDY_THUMB_SLOTS) return;
    plate = atoi(l2 + 1);
    if (plate < 1) plate = 1;
    snprintf(name, sizeof name, "%s", l3 + 1);
    if (!s_dec || !s_still_in || !s_thumb_out[slot]) {
        bsp_display_lock(0);
        paddy_ui_set_thumb(NULL, slot);
        bsp_display_unlock();
        return;
    }
    size_t o = 0;
    for (const char *p = name; *p && o + 4 < sizeof enc; p++) {
        unsigned char ch = (unsigned char)*p;
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '_' || ch == '-') enc[o++] = (char)ch;
        else o += (size_t)snprintf(enc + o, 4, "%%%02X", ch);
    }
    enc[o] = 0;
    snprintf(path, sizeof path, "/api/library/thumb?name=%s&plate=%d&fmt=jpg&w=%d", enc, plate, THUMB_PX);
    int status;
    size_t got = download_still(path, &status);
    jpeg_decode_picture_info_t info = {0};
    bool ok = got > 4 && jpeg_decoder_get_info(s_still_in, (uint32_t)got, &info) == ESP_OK && info.width && info.height &&
              info.width <= THUMB_PX && info.height <= THUMB_PX;
    if (ok) {
        jpeg_decode_cfg_t dc = {
            .output_format = JPEG_DECODE_OUT_FORMAT_RGB565,
            .rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR,
            .conv_std = JPEG_YUV_RGB_CONV_STD_BT601,
        };
        uint32_t out_size = 0;
        ok = jpeg_decoder_process(s_dec, &dc, s_still_in, (uint32_t)got, s_thumb_out[slot], (uint32_t)s_thumb_cap[slot], &out_size) == ESP_OK;
    }
    if (!ok) ESP_LOGW(TAG, "plate picture %s: HTTP %d, %u bytes", name, status, (unsigned)got);
    bsp_display_lock(0);
    if (ok) {
        uint32_t aw = ALIGN16(info.width), ah = ALIGN16(info.height);
        lv_image_dsc_t *d = &s_thumb_dsc[slot];
        d->header.magic = LV_IMAGE_HEADER_MAGIC;
        d->header.cf = LV_COLOR_FORMAT_RGB565;
        d->header.w = info.width;
        d->header.h = info.height;
        d->header.stride = aw * 2;
        d->data = s_thumb_out[slot];
        d->data_size = aw * ah * 2;
        paddy_ui_set_thumb(d, slot);
    } else {
        paddy_ui_set_thumb(NULL, slot); /* no picture for this one: the card keeps its fallback */
    }
    bsp_display_unlock();
}

void camera_fetch_still(const char *name) {
    paddy_addr_t a;
    char token[80], path[200], url[260], auth[100];
    if (!s_dec || !s_still_in || !s_still_out) { still_fail("Photos are not available on this screen."); return; }
    if (!net_snapshot(&a, token, sizeof token)) { still_fail("Can't reach Paddy. Check the server is running."); return; }
    paddy_snap_path(name, path, sizeof path);
    paddy_addr_url(&a, path, url, sizeof url);
    esp_http_client_config_t cfg = {.url = url, .timeout_ms = 6000, .buffer_size = 4096, .disable_auto_redirect = true};
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) { still_fail("Could not load that photo. Try again."); return; }
    if (token[0]) {
        snprintf(auth, sizeof auth, "Bearer %s", token);
        esp_http_client_set_header(c, "Authorization", auth);
    }
    size_t got = 0;
    int status = -1;
    bool tooBig = false;
    int64_t t0 = esp_timer_get_time();
    if (esp_http_client_open(c, 0) == ESP_OK) {
        esp_http_client_fetch_headers(c);
        status = esp_http_client_get_status_code(c);
        while (status == 200) {
            if (esp_timer_get_time() - t0 > 15 * 1000000LL) { status = -1; break; } /* a stalled download gives up */
            int n = esp_http_client_read(c, (char *)s_still_in + got, (int)(STILL_IN_CAP - got));
            if (n > 0) { got += (size_t)n; continue; }
            if (n == 0 && esp_http_client_is_complete_data_received(c)) break;
            if (n < 0 && n != -ESP_ERR_HTTP_EAGAIN) { status = -1; break; }
            if (got >= STILL_IN_CAP) { tooBig = true; break; }
        }
    }
    esp_http_client_cleanup(c);
    if (status != 200 || got < 4 || tooBig) {
        ESP_LOGW(TAG, "photo %s: HTTP %d, %u bytes%s", name, status, (unsigned)got, tooBig ? ", too large" : "");
        still_fail(status == 404 ? "That photo is gone. Open Photos again." : "Could not load that photo. Try again.");
        return;
    }
    jpeg_decode_picture_info_t info;
    if (jpeg_decoder_get_info(s_still_in, (uint32_t)got, &info) != ESP_OK || info.width == 0 || info.height == 0 ||
        info.width > STILL_MAX_W || info.height > STILL_MAX_H) {
        still_fail("That photo could not be read.");
        return;
    }
    jpeg_decode_cfg_t dc = {
        .output_format = JPEG_DECODE_OUT_FORMAT_RGB565,
        .rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR, /* same order as the live camera: switch both if red and blue look swapped */
        .conv_std = JPEG_YUV_RGB_CONV_STD_BT601,
    };
    uint32_t out_size = 0;
    esp_err_t e = jpeg_decoder_process(s_dec, &dc, s_still_in, (uint32_t)got, s_still_out, (uint32_t)s_still_out_cap, &out_size);
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "photo decode failed: %s (%ux%u)", esp_err_to_name(e), (unsigned)info.width, (unsigned)info.height);
        still_fail("That photo could not be read.");
        return;
    }
    uint32_t aw = ALIGN16(info.width), ah = ALIGN16(info.height);
    s_still_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    s_still_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    s_still_dsc.header.w = info.width;
    s_still_dsc.header.h = info.height;
    s_still_dsc.header.stride = aw * 2;
    s_still_dsc.data = s_still_out;
    s_still_dsc.data_size = aw * ah * 2;
    bsp_display_lock(0);
    paddy_ui_set_photo(&s_still_dsc);
    bsp_display_unlock();
}

static void hide(void) {
    if (!s_shown) return;
    bsp_display_lock(0);
    paddy_ui_set_camera(NULL);
    bsp_display_unlock();
    s_shown = false;
}

static void cam_task(void *arg) {
    (void)arg;
    uint32_t backoff = 0;
    for (;;) {
        paddy_addr_t a;
        char token[80];
        if (!s_want || !net_snapshot(&a, token, sizeof token)) {
            hide();
            vTaskDelay(pdMS_TO_TICKS(300));
            continue;
        }
        char url[160], auth[100];
        paddy_addr_url(&a, "/api/camera", url, sizeof url);
        esp_http_client_config_t cfg = {.url = url, .timeout_ms = 12000, .buffer_size = 4096, .disable_auto_redirect = true}; /* the first picture can take a few seconds */
        esp_http_client_handle_t c = esp_http_client_init(&cfg);
        if (!c) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
        if (token[0]) {
            snprintf(auth, sizeof auth, "Bearer %s", token);
            esp_http_client_set_header(c, "Authorization", auth);
        }
        int status = -1;
        if (esp_http_client_open(c, 0) == ESP_OK) {
            esp_http_client_fetch_headers(c);
            status = esp_http_client_get_status_code(c);
            if (status == 200) {
                static paddy_mjpeg_t m;
                static uint8_t chunk[8192] EXT_RAM_BSS_ATTR;
                paddy_mjpeg_init(&m, s_in, IN_CAP);
                backoff = 0;
                while (s_want && net_link_live()) {
                    int n = esp_http_client_read(c, (char *)chunk, sizeof chunk);
                    if (n > 0) paddy_mjpeg_feed(&m, chunk, (size_t)n, on_jpeg, NULL);
                    else if (n == 0 && esp_http_client_is_complete_data_received(c)) break;
                    else if (n < 0 && n != -ESP_ERR_HTTP_EAGAIN) break;
                }
            }
        }
        esp_http_client_cleanup(c);
        /* the stream dropped: reconnect quietly and keep the last picture for a few seconds; the screen says "Connecting" after that */
        if (esp_timer_get_time() - s_last_frame_us > CAM_KEEP_US) hide();
        /* 501 means this printer model has no supported camera: wait for the next request instead of hammering */
        backoff = status == 501 ? 30000 : (backoff ? 1000 : 500); /* a dropped stream comes back within a second or two */
        vTaskDelay(pdMS_TO_TICKS(backoff));
    }
}

/* Claims the JPEG decoder and its buffers. Call this FIRST in app_main, before the display and Wi-Fi take internal
 * memory: the decoder needs internal DMA-capable memory and none is left afterwards. */
void camera_prepare(void) {
    jpeg_decode_engine_cfg_t ec = {.timeout_ms = 100};
    if (jpeg_new_decoder_engine(&ec, &s_dec) != ESP_OK) {
        ESP_LOGE(TAG, "The hardware JPEG decoder did not start; the camera is off.");
        return;
    }
    jpeg_decode_memory_alloc_cfg_t in_cfg = {.buffer_direction = JPEG_DEC_ALLOC_INPUT_BUFFER};
    jpeg_decode_memory_alloc_cfg_t out_cfg = {.buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER};
    size_t got = 0;
    s_in = jpeg_alloc_decoder_mem(IN_CAP, &in_cfg, &got);
    s_out = jpeg_alloc_decoder_mem((size_t)ALIGN16(MAX_W) * ALIGN16(MAX_H) * 2, &out_cfg, &s_out_cap);
    if (!s_in || !s_out) {
        ESP_LOGE(TAG, "Not enough memory for camera buffers; the camera is off.");
        return;
    }
    s_still_in = jpeg_alloc_decoder_mem(STILL_IN_CAP, &in_cfg, &got);
    s_still_out = jpeg_alloc_decoder_mem((size_t)ALIGN16(STILL_MAX_W) * ALIGN16(STILL_MAX_H) * 2, &out_cfg, &s_still_out_cap);
    if (!s_still_in || !s_still_out) ESP_LOGW(TAG, "Not enough memory for photo buffers; Photos will not open.");
    for (int i = 0; i < PADDY_THUMB_SLOTS; i++) {
        s_thumb_out[i] = jpeg_alloc_decoder_mem((size_t)ALIGN16(THUMB_PX) * ALIGN16(THUMB_PX) * 2, &out_cfg, &s_thumb_cap[i]);
        if (!s_thumb_out[i]) ESP_LOGW(TAG, "Not enough memory for plate picture %d; the card keeps its fallback.", i);
    }
}

/* Starts the camera task. camera_prepare() must have run, and the display must be up. */
void camera_start(void) {
    if (!s_dec || !s_in || !s_out) return;
    xTaskCreateWithCaps(cam_task, "paddy_cam", 16384, NULL, 4, NULL, MALLOC_CAP_SPIRAM); /* it can build a screen (the first design's Home is deep); it never writes flash */
}
