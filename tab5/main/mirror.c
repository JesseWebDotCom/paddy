/* Screen mirror: shows the Tab5's own screen on the web (Paddy's /tab5.html) so nobody has to walk to the printer.
 *
 * While a browser has the page open the server answers GET /api/tab5/want with 1. Then, about every 2 s, this task copies the
 * panel's frame buffer down to 640x360 (2x2 average), compresses it with the hardware JPEG encoder and POSTs it to
 * /api/tab5/screen. Nothing runs when nobody is watching, nothing is kept on the Tab5 beyond two PSRAM buffers, and the LVGL
 * task is never involved: the frame buffer is read from this task (the panel is scanned out from it, so a picture can show a
 * line of a half-drawn frame, which does not matter here). Every big buffer is PSRAM; internal RAM is the scarce resource. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bsp/m5stack_tab5.h"
#include "driver/jpeg_encode.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_log.h"
#include "lvgl.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "paddy_app.h"

static const char *TAG = "mirror";

#define SRC_W BSP_LCD_H_RES /* the panel is portrait, 720 wide and 1280 tall; the app is rotated to landscape */
#define SRC_H BSP_LCD_V_RES
#define OUT_W 640           /* half of the 1280x720 landscape screen */
#define OUT_H 360
#define ENC_H 368           /* the encoder wants multiples of 16: eight black rows go under the picture */
#define JPEG_CAP (160 * 1024)
#define SEND_MS 2000
#define IDLE_MS 3000

static jpeg_encoder_handle_t s_enc;
static uint16_t *s_in;    /* OUT_W x ENC_H RGB565, from the encoder's own allocator (aligned, DMA-capable) */
static uint8_t *s_jpg;    /* the compressed picture */
static size_t s_in_size, s_jpg_cap;

static bool ready(void) {
    if (s_enc && s_in && s_jpg) return true;
    if (!s_enc) {
        /* ESP-IDF's jpeg_new_encoder_engine dereferences a null handle on its out-of-memory path (a panic in jpeg_release_codec_handle,
         * seen on the Tab5 as a restart), so never call it when the small DMA allocations it starts with could fail, and give up
         * after two failures instead of trying every 2 s. */
        static int s_tries;
        if (s_tries >= 2) return false;
        if (heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL) < 4096 ||
            heap_caps_get_free_size(MALLOC_CAP_INTERNAL) < 16384) {
            ESP_LOGW(TAG, "not enough DMA memory for the JPEG encoder; the screen picture is off until the next restart");
            s_tries++;
            return false;
        }
        jpeg_encode_engine_cfg_t ec = {.timeout_ms = 5000};
        if (jpeg_new_encoder_engine(&ec, &s_enc) != ESP_OK) { ESP_LOGW(TAG, "no JPEG encoder"); s_tries++; return false; }
    }
    if (!s_in) {
        jpeg_encode_memory_alloc_cfg_t mc = {.buffer_direction = JPEG_ENC_ALLOC_INPUT_BUFFER};
        s_in = jpeg_alloc_encoder_mem(OUT_W * ENC_H * 2, &mc, &s_in_size);
        if (s_in) memset(s_in, 0, s_in_size);
    }
    if (!s_jpg) {
        jpeg_encode_memory_alloc_cfg_t mc = {.buffer_direction = JPEG_ENC_ALLOC_OUTPUT_BUFFER};
        s_jpg = jpeg_alloc_encoder_mem(JPEG_CAP, &mc, &s_jpg_cap);
    }
    if (!s_in || !s_jpg) ESP_LOGW(TAG, "no memory for the screen picture");
    return s_in && s_jpg;
}

/* Average of four RGB565 pixels. */
static inline uint16_t avg4(uint16_t a, uint16_t b, uint16_t c, uint16_t d) {
    uint32_t r = ((a >> 11) & 31) + ((b >> 11) & 31) + ((c >> 11) & 31) + ((d >> 11) & 31);
    uint32_t g = ((a >> 5) & 63) + ((b >> 5) & 63) + ((c >> 5) & 63) + ((d >> 5) & 63);
    uint32_t bl = (a & 31) + (b & 31) + (c & 31) + (d & 31);
    return (uint16_t)(((r >> 2) << 11) | ((g >> 2) << 5) | (bl >> 2));
}

/* The picture comes out turned 180 degrees if landscape pixel (x, y) is read at panel row x, column SRC_W-1-y (seen on the real
 * panel, 2026-12-06), so it is read from the opposite corner: row OUT_W-1-xo, column 2*yo+1. */
static bool grab(void) {
    void *fbv = NULL;
    esp_lcd_panel_handle_t p = bsp_display_panel();
    if (!p || esp_lcd_dpi_panel_get_frame_buffer(p, 1, &fbv) != ESP_OK || !fbv) return false;
    const uint16_t *fb = fbv;
    for (int xo = 0; xo < OUT_W; xo++) {
        const uint16_t *r0 = fb + (size_t)(2 * (OUT_W - 1 - xo)) * SRC_W, *r1 = r0 + SRC_W;
        uint16_t *dst = s_in + xo;
        for (int yo = 0; yo < OUT_H; yo++) {
            int c = 2 * yo + 1; /* the columns 2*yo and 2*yo+1 feed this output row */
            *dst = avg4(r0[c], r0[c - 1], r1[c], r1[c - 1]);
            dst += OUT_W;
        }
    }
    return true;
}

static esp_http_client_handle_t open_client(const char *path, int timeout_ms, bool post) {
    paddy_addr_t a;
    char token[80], url[260], auth[100];
    if (!net_snapshot(&a, token, sizeof token)) return NULL;
    paddy_addr_url(&a, path, url, sizeof url);
    esp_http_client_config_t cfg = {.url = url, .timeout_ms = timeout_ms, .buffer_size = 1024, .buffer_size_tx = 1024,
                                    .method = post ? HTTP_METHOD_POST : HTTP_METHOD_GET, .disable_auto_redirect = true};
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return NULL;
    if (token[0]) {
        snprintf(auth, sizeof auth, "Bearer %s", token);
        esp_http_client_set_header(c, "Authorization", auth);
    }
    if (post) {
        esp_http_client_set_header(c, "X-Paddy", "1");
        esp_http_client_set_header(c, "Content-Type", "image/jpeg");
    }
    return c;
}

#if CONFIG_PADDY_TEST_HOOKS
extern void ota_install(void);
extern bool ota_check(void);
extern void paddy_ui_goto_live(const char *name);
#endif /* the browser view's own jump: show a screen and load what it shows */

#if CONFIG_PADDY_TEST_HOOKS
static void nav_cb(void *p) {
    paddy_ui_goto_live((const char *)p);
    free(p);
}

/* The same Check then Install a tap on the Settings button runs (ota.c). */
static void install_task(void *arg) {
    (void)arg;
    if (ota_check()) ota_install();
    vTaskDelete(NULL);
}
#endif

/* The answer is "0", "1", or "1|<seq>|<screen>" when a signed-in test asked for a screen (POST /api/tab5/nav): show it once per seq. */
static bool wanted(void) {
#if CONFIG_PADDY_TEST_HOOKS
    static int last_seq;
#endif
    esp_http_client_handle_t c = open_client("/api/tab5/want", 4000, false);
    if (!c) return false;
    bool yes = false;
    if (esp_http_client_open(c, 0) == ESP_OK) {
        esp_http_client_fetch_headers(c);
        char b[48] = {0};
        int n = 0;
        if (esp_http_client_get_status_code(c) == 200) {
            for (int k; n < (int)sizeof b - 1 && (k = esp_http_client_read(c, b + n, (int)sizeof b - 1 - n)) > 0;) n += k;
            b[n] = 0;
            yes = n > 0 && b[0] == '1';
        }
#if CONFIG_PADDY_TEST_HOOKS
        int seq = 0;
        char name[24] = "";
        if (yes && sscanf(b, "1|%d|%23s", &seq, name) == 2 && seq != last_seq) {
            last_seq = seq;
            if (!strcmp(name, "install")) {
                ESP_LOGW(TAG, "test hook: install the published update (the server checked the printer is idle)");
                xTaskCreate(install_task, "ota_cmd", 6144, NULL, 3, NULL);
            } else {
                /* Build the screen in the LVGL task, not here: the mirror task has a 6 KB stack and a screen with QR codes needs more
                 * (a stack fault, seen on the unit with "find"). */
                char *copy = strdup(name);
                if (copy) {
                    bsp_display_lock(0);
                    lv_async_call(nav_cb, copy);
                    bsp_display_unlock();
                }
                ESP_LOGI(TAG, "test hook: show \"%s\"", name);
            }
        }
#endif
    }
    esp_http_client_cleanup(c);
    return yes;
}

static void send_picture(void) {
    if (!ready() || !grab()) return;
    jpeg_encode_cfg_t ec = {.height = ENC_H, .width = OUT_W, .src_type = JPEG_ENCODE_IN_FORMAT_RGB565,
                            .sub_sample = JPEG_DOWN_SAMPLING_YUV420, .image_quality = 60};
    uint32_t n = 0;
    if (jpeg_encoder_process(s_enc, &ec, (const uint8_t *)s_in, (uint32_t)(OUT_W * ENC_H * 2), s_jpg, (uint32_t)s_jpg_cap, &n) != ESP_OK || n < 4) {
        ESP_LOGW(TAG, "the JPEG encoder failed");
        return;
    }
    esp_http_client_handle_t c = open_client("/api/tab5/screen", 8000, true);
    if (!c) return;
    esp_http_client_set_post_field(c, (const char *)s_jpg, (int)n);
    esp_err_t e = esp_http_client_perform(c);
    int st = e == ESP_OK ? esp_http_client_get_status_code(c) : -1;
    esp_http_client_cleanup(c);
    if (st != 204) ESP_LOGW(TAG, "the server did not take the picture (%d)", st);
}

static void mirror_task(void *arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(20000)); /* let Wi-Fi and the sign-in settle first */
    for (;;) {
        boot_tick();
        bool yes = wanted();
        if (yes) send_picture();
        vTaskDelay(pdMS_TO_TICKS(yes ? SEND_MS : IDLE_MS)); /* boot_tick wants a call about every 3 s */
    }
}

/* Called first thing in app_main, while the internal heap is still whole: the encoder's small DMA allocations fail later. */
void mirror_prepare(void) { ready(); }

void mirror_start(void) { xTaskCreate(mirror_task, "mirror", 6144, NULL, 2, NULL); }
