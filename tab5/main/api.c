/* Requests for the screens added after the first firmware: printer and server, costs, queue, print library and
 * start, skip objects, timelapse, signed-in screens, testing and removing people. paddy_core says which request is
 * which (paddy_api_route) and the screens read the answers (paddy_ui_on_http). This file only makes the HTTP calls,
 * on a task of its own so a slow answer never stops the screen or the live event stream. It uses the server address
 * and token net.c keeps (net_snapshot), the same way camera.c does. */
#include <stdlib.h>
#include <string.h>

#include "bsp/m5stack_tab5.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"
#include "paddy_app.h"
#include "paddy_ui.h"

static const char *TAG = "api";

#define RESP_CAP (24 * 1024) /* the library list is the biggest answer */
#define BODY_MAX 640

typedef struct { int what; char body[BODY_MAX]; } api_req_t;

static QueueHandle_t q;
static char *resp; /* in PSRAM */

typedef struct { size_t len; } sink_t;

static esp_err_t on_data(esp_http_client_event_t *e) {
    if (e->event_id == HTTP_EVENT_ON_DATA && e->user_data) {
        sink_t *s = e->user_data;
        size_t room = RESP_CAP - 1 - s->len;
        size_t k = (size_t)e->data_len < room ? (size_t)e->data_len : room;
        memcpy(resp + s->len, e->data, k);
        s->len += k;
        resp[s->len] = 0;
    }
    return ESP_OK;
}

static void answer(int what, int status, size_t len) {
    bsp_display_lock(0);
    paddy_ui_on_http(what, status, resp, len);
    bsp_display_unlock();
}

static void api_task(void *arg) {
    (void)arg;
    api_req_t r;
    for (;;) {
        if (xQueueReceive(q, &r, portMAX_DELAY) != pdTRUE) continue;
        const char *method;
        char path[200], url[300], auth[100], token[80];
        paddy_addr_t a;
        resp[0] = 0;
        /* a screen to remove travels in the address, everything else in the body */
        if (!paddy_api_route(r.what, r.what == PADDY_API_DEVDEL ? r.body : NULL, &method, path, sizeof path)) continue;
        if (!net_snapshot(&a, token, sizeof token)) { answer(r.what, -1, 0); continue; }
        paddy_addr_url(&a, path, url, sizeof url);
        sink_t sink = {0};
        esp_http_client_method_t m = !strcmp(method, "POST") ? HTTP_METHOD_POST : !strcmp(method, "DELETE") ? HTTP_METHOD_DELETE : HTTP_METHOD_GET;
        esp_http_client_config_t cfg = {.url = url, .method = m, .timeout_ms = 8000, .event_handler = on_data, .user_data = &sink,
                                        .buffer_size = 2048, .disable_auto_redirect = true};
        esp_http_client_handle_t c = esp_http_client_init(&cfg);
        if (!c) { answer(r.what, -1, 0); continue; }
        if (token[0]) {
            snprintf(auth, sizeof auth, "Bearer %s", token);
            esp_http_client_set_header(c, "Authorization", auth);
        }
        if (m != HTTP_METHOD_GET) esp_http_client_set_header(c, "X-Paddy", "1");
        if (m == HTTP_METHOD_POST) {
            esp_http_client_set_header(c, "Content-Type", "application/json");
            esp_http_client_set_post_field(c, r.body, (int)strlen(r.body));
        }
        int status = -1;
        if (esp_http_client_perform(c) == ESP_OK) status = esp_http_client_get_status_code(c);
        esp_http_client_cleanup(c);
        if (status < 0) ESP_LOGW(TAG, "request %d (%s %s) did not get an answer", r.what, method, path);
        answer(r.what, status, sink.len);
    }
}

void api_start(void) {
    if (q) return;
    resp = heap_caps_malloc(RESP_CAP, MALLOC_CAP_SPIRAM);
    q = xQueueCreate(6, sizeof(api_req_t));
    if (!resp || !q || xTaskCreateWithCaps(api_task, "paddy_api", 24576, NULL, 4, NULL, MALLOC_CAP_SPIRAM) != pdPASS) {
        ESP_LOGW(TAG, "Could not start the request task; the Print, Queue and Settings screens will not load.");
        q = NULL;
    }
}

void api_request(int what, const char *body) {
    if (!q) return;
    api_req_t r = {.what = what};
    snprintf(r.body, sizeof r.body, "%s", body ? body : "");
    xQueueSend(q, &r, 0); /* a full queue drops the request: the screens ask again */
}
