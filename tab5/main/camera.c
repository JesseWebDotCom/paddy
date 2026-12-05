/* Camera: reads the server's MJPEG stream and decodes each frame with the ESP32-P4 hardware JPEG decoder
 * into an RGB565 buffer in PSRAM that the screens show. Not yet measured on a real Tab5. */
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
        esp_http_client_config_t cfg = {.url = url, .timeout_ms = 3000, .buffer_size = 4096, .disable_auto_redirect = true};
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
                static uint8_t chunk[8192];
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
        hide();
        /* 501 means this printer model has no supported camera: wait for the next request instead of hammering */
        backoff = status == 501 ? 30000 : paddy_backoff_next(backoff);
        vTaskDelay(pdMS_TO_TICKS(backoff));
    }
}

void camera_start(void) {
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
    xTaskCreate(cam_task, "paddy_cam", 8192, NULL, 4, NULL);
}
