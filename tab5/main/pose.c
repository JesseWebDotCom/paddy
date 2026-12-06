/* Mascot poses: the server sends them (GET /api/mascot/<state>, see internal/server/mascot.go) as raw LVGL RGB565A8 data, so the
 * firmware carries none and its update slot stays free. Each is fetched once when a screen asks, kept in PSRAM until the next
 * restart and handed to the screens as an lv_image_dsc_t. Runs on the network request task; the screens never wait for it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bsp/m5stack_tab5.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "paddy_app.h"
#include "paddy_ui.h"

static const char *TAG = "pose";

#define POSE_HDR 8 /* "PDYP", width and height as 16 bit little endian numbers */
#define POSE_BYTES ((size_t)3 * PADDY_POSE_PX * PADDY_POSE_PX) /* RGB565 plane, then the A8 plane */
#define POSE_SLOTS 16

static struct {
    char name[20];
    uint8_t *data; /* PSRAM, 64 byte aligned so LVGL can read the 16 bit colors directly */
    lv_image_dsc_t dsc;
} s_pose[POSE_SLOTS];

/* Reads exactly n bytes into out (within 15 s of t0). Returns false when the stream stops early. */
static bool read_all(esp_http_client_handle_t c, uint8_t *out, size_t n, int64_t t0) {
    size_t got = 0;
    while (got < n) {
        if (esp_timer_get_time() - t0 > 15 * 1000000LL) return false;
        int r = esp_http_client_read(c, (char *)out + got, (int)(n - got));
        if (r > 0) { got += (size_t)r; continue; }
        if (r == 0 && esp_http_client_is_complete_data_received(c)) return false; /* ended before the whole picture came */
        if (r < 0 && r != -ESP_ERR_HTTP_EAGAIN) return false;
    }
    return true;
}

/* state is the pose name ("ready", "offline", ...). The answer goes to paddy_ui_set_pose: the picture, or NULL with the HTTP
 * status (404 when the server has no pose for that name, -1 when it could not be reached). */
void pose_fetch(const char *state) {
    int slot = -1, free_slot = -1;
    for (int i = 0; i < POSE_SLOTS; i++) {
        if (s_pose[i].name[0] && !strcmp(s_pose[i].name, state)) slot = i;
        if (!s_pose[i].name[0] && free_slot < 0) free_slot = i;
    }
    if (slot >= 0 && s_pose[slot].data) { /* already held: tell the screen again */
        bsp_display_lock(0);
        paddy_ui_set_pose(state, &s_pose[slot].dsc, 200);
        bsp_display_unlock();
        return;
    }
    int status = -1;
    uint8_t *buf = NULL;
    bool ok = false;
    paddy_addr_t a;
    char token[80], path[64], url[260], auth[100];
    if (strlen(state) < sizeof s_pose[0].name && free_slot >= 0 && net_snapshot(&a, token, sizeof token)) {
        snprintf(path, sizeof path, "/api/mascot/%s", state);
        paddy_addr_url(&a, path, url, sizeof url);
        esp_http_client_config_t cfg = {.url = url, .timeout_ms = 6000, .buffer_size = 4096, .disable_auto_redirect = true};
        esp_http_client_handle_t c = esp_http_client_init(&cfg);
        if (c) {
            if (token[0]) {
                snprintf(auth, sizeof auth, "Bearer %s", token);
                esp_http_client_set_header(c, "Authorization", auth);
            }
            int64_t t0 = esp_timer_get_time();
            if (esp_http_client_open(c, 0) == ESP_OK) {
                esp_http_client_fetch_headers(c);
                status = esp_http_client_get_status_code(c);
                uint8_t hdr[POSE_HDR];
                if (status == 200 && read_all(c, hdr, POSE_HDR, t0) && !memcmp(hdr, "PDYP", 4) &&
                    (hdr[4] | hdr[5] << 8) == PADDY_POSE_PX && (hdr[6] | hdr[7] << 8) == PADDY_POSE_PX) {
                    buf = heap_caps_aligned_alloc(64, POSE_BYTES, MALLOC_CAP_SPIRAM);
                    ok = buf && read_all(c, buf, POSE_BYTES, t0);
                }
                if (status == 200 && !ok) status = -1; /* a short or odd answer counts as not reached: try again later */
            }
            esp_http_client_cleanup(c);
        }
    }
    if (ok) {
        strlcpy(s_pose[free_slot].name, state, sizeof s_pose[free_slot].name);
        s_pose[free_slot].data = buf;
        lv_image_dsc_t *d = &s_pose[free_slot].dsc;
        memset(d, 0, sizeof *d);
        d->header.magic = LV_IMAGE_HEADER_MAGIC;
        d->header.cf = LV_COLOR_FORMAT_RGB565A8;
        d->header.w = PADDY_POSE_PX;
        d->header.h = PADDY_POSE_PX;
        d->header.stride = PADDY_POSE_PX * 2;
        d->data = buf;
        d->data_size = POSE_BYTES;
    } else {
        free(buf);
        ESP_LOGW(TAG, "pose %s: HTTP %d", state, status);
    }
    bsp_display_lock(0);
    paddy_ui_set_pose(state, ok ? &s_pose[free_slot].dsc : NULL, status);
    bsp_display_unlock();
}
