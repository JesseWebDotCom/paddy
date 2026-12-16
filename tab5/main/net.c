/* Wi-Fi, server discovery, sign-in, the live event stream and commands.
 * One task owns the connection; a second sends login, command and sign-out requests. */
#include <stdio.h>
#include <string.h>

#include "bsp/m5stack_tab5.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_hosted.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "mdns.h"
#include "mbedtls/sha256.h"
#include "mbedtls/md.h"
#include "esp_random.h"
#include "nvs.h"
#include "paddy_app.h"
#include "paddy_ui.h"

static const char *TAG = "net";

enum { EV_GOT_IP = BIT0, EV_RESTART = BIT1, EV_TOKEN = BIT2, EV_SETUP = BIT3, EV_PAIRCTL = BIT4 };
static EventGroupHandle_t ev;
static SemaphoreHandle_t mu;
static paddy_cfg_t C;
static volatile bool s_live;
static volatile bool s_cam_want;
static volatile bool s_clock_ok;
static volatile int64_t s_clock_off;
static QueueHandle_t reqq;
static paddy_alerts_t AL; /* which tone a change calls for; touched under mu */
static volatile int s_pair_cmd;

typedef struct { enum { R_LOGIN, R_CMD, R_LOGOUT, R_NET } kind; int what; char body[200]; } req_t;
#define BIG_BUF 32768 /* /api/history can run to about 12 KB; it lives in PSRAM and only the request task touches it */
static char *s_big;

#define UI_LOCK() bsp_display_lock(0)
#define UI_UNLOCK() bsp_display_unlock()

/* Link changes go to the screens, and to the alert rules (Success when events flow again after an outage). */
static void ui_link(paddy_link_t l) {
    xSemaphoreTake(mu, portMAX_DELAY);
    paddy_tone_t t = paddy_alerts_link(&AL, l);
    xSemaphoreGive(mu);
    UI_LOCK();
    paddy_ui_set_link(l);
    UI_UNLOCK();
    if (t != PADDY_TONE_NONE) sound_play(t);
}
static void ui_status(const char *t) { UI_LOCK(); paddy_ui_set_wifi_status(t); UI_UNLOCK(); }
static void ui_pair(const paddy_pair_t *p) { UI_LOCK(); paddy_ui_set_pair(p); UI_UNLOCK(); }

int64_t net_server_now(void) {
    if (!s_clock_ok) return 0;
    return esp_timer_get_time() / 1000000 + s_clock_off;
}

bool net_link_live(void) { return s_live; }

bool net_snapshot(paddy_addr_t *addr, char *token, size_t n) {
    bool ok;
    xSemaphoreTake(mu, portMAX_DELAY);
    ok = paddy_addr_parse(C.server, addr);
    snprintf(token, n, "%s", C.token);
    xSemaphoreGive(mu);
    return ok && s_live;
}

void net_camera_want(bool want) { s_cam_want = want; }

void net_pair_command(int cmd) {
    s_pair_cmd = cmd;
    xEventGroupSetBits(ev, EV_PAIRCTL);
}

/* ---------- Wi-Fi (the radio is the ESP32-C6, reached through ESP-Hosted over SDIO) ---------- */

static void on_wifi(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *d = data;
        ESP_LOGW(TAG, "Wi-Fi disconnected, reason %d", d ? d->reason : -1);
        xEventGroupClearBits(ev, EV_GOT_IP);
        s_live = false;
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI(TAG, "Wi-Fi got an address");
        xEventGroupSetBits(ev, EV_GOT_IP);
    }
}

void c6_ota_run(void);
static bool wifi_ready;
static esp_netif_t *s_sta;

/* The Tab5's own Wi-Fi (network name, signal, address) for the connection screen, every few seconds. */
static void info_task(void *arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(6000));
        paddy_netinfo_t n;
        memset(&n, 0, sizeof n);
        wifi_ap_record_t ap;
        if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
            snprintf(n.ssid, sizeof n.ssid, "%s", (const char *)ap.ssid);
            n.rssi = ap.rssi;
        }
        esp_netif_ip_info_t ip;
        if (s_sta && esp_netif_get_ip_info(s_sta, &ip) == ESP_OK && ip.ip.addr) snprintf(n.ip, sizeof n.ip, IPSTR, IP2STR(&ip.ip));
        UI_LOCK();
        paddy_ui_set_netinfo(&n);
        UI_UNLOCK();
    }
}

static bool wifi_init_once(void) {
    if (wifi_ready) return true;
    bsp_feature_enable(BSP_FEATURE_WIFI, true); /* power the C6 */
    vTaskDelay(pdMS_TO_TICKS(200));
    static bool hosted_up;
    if (!hosted_up) {
        int r = esp_hosted_init();
        ESP_LOGI(TAG, "esp_hosted_init -> %d", r);
        r = esp_hosted_connect_to_slave();
        ESP_LOGI(TAG, "esp_hosted_connect_to_slave -> %d", r);
        if (r == 0) {
            esp_hosted_coprocessor_fwver_t v;
            memset(&v, 0, sizeof v);
            int q = esp_hosted_get_coprocessor_fwversion(&v);
            ESP_LOGI(TAG, "C6 firmware version query -> %d: %u.%u.%u", q, (unsigned)v.major1, (unsigned)v.minor1, (unsigned)v.patch1);
            if (v.major1 < 3) c6_ota_run(); /* old C6 firmware: update once, then the host restarts */
            hosted_up = true;
        }
    }
    /* These run once. A retry after a failed esp_wifi_init must not create the interface again (that asserted and rebooted the unit). */
    static bool base_done;
    if (!base_done) {
        ESP_ERROR_CHECK(esp_netif_init());
        ESP_ERROR_CHECK(esp_event_loop_create_default());
        s_sta = esp_netif_create_default_wifi_sta();
        base_done = true;
    }
    wifi_init_config_t wc = WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t e = esp_wifi_init(&wc);
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_init failed: %s", esp_err_to_name(e));
        return false;
    }
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi, NULL);
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_start();
    wifi_ready = true;
    return true;
}

static bool wifi_join(const char *ssid, const char *pass) {
    wifi_config_t wc;
    memset(&wc, 0, sizeof wc);
    strlcpy((char *)wc.sta.ssid, ssid, sizeof wc.sta.ssid);
    strlcpy((char *)wc.sta.password, pass, sizeof wc.sta.password);
    wc.sta.threshold.authmode = pass[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    esp_wifi_disconnect();
    xEventGroupClearBits(ev, EV_GOT_IP);
    esp_wifi_set_config(WIFI_IF_STA, &wc);
    esp_wifi_connect();
    EventBits_t b = xEventGroupWaitBits(ev, EV_GOT_IP | EV_RESTART, pdFALSE, pdFALSE, pdMS_TO_TICKS(20000));
    return (b & EV_GOT_IP) != 0;
}

/* ---------- mDNS: find _paddy._tcp ---------- */

static bool discover(char *out, size_t n) {
    static bool inited;
    if (!inited) {
        if (mdns_init() != ESP_OK) return false;
        inited = true;
    }
    mdns_result_t *r = NULL;
    if (mdns_query_ptr("_paddy", "_tcp", 3000, 4, &r) != ESP_OK || !r) return false;
    bool ok = false;
    for (mdns_result_t *p = r; p && !ok; p = p->next) {
        for (mdns_ip_addr_t *a = p->addr; a; a = a->next) {
            if (a->addr.type == ESP_IPADDR_TYPE_V4) {
                snprintf(out, n, IPSTR ":%u", IP2STR(&a->addr.u_addr.ip4), p->port);
                ok = true;
                break;
            }
        }
    }
    mdns_query_results_free(r);
    return ok;
}

/* ---------- HTTP ---------- */

typedef struct { char *buf; size_t cap, len; } sink_t;

static esp_err_t http_evt(esp_http_client_event_t *e) {
    if (e->event_id == HTTP_EVENT_ON_HEADER && e->header_key && !strcasecmp(e->header_key, "Date")) {
        int64_t t = paddy_http_date(e->header_value);
        if (t > 0) {
            s_clock_off = t - esp_timer_get_time() / 1000000;
            s_clock_ok = true;
        }
    } else if (e->event_id == HTTP_EVENT_ON_DATA && e->user_data) {
        sink_t *s = e->user_data;
        size_t room = s->cap - 1 - s->len;
        size_t k = (size_t)e->data_len < room ? (size_t)e->data_len : room;
        memcpy(s->buf + s->len, e->data, k);
        s->len += k;
        s->buf[s->len] = 0;
    }
    return ESP_OK;
}

static void bearer(char *out, size_t n) {
    xSemaphoreTake(mu, portMAX_DELAY);
    if (C.token[0]) snprintf(out, n, "Bearer %s", C.token);
    else out[0] = 0;
    xSemaphoreGive(mu);
}

static bool server_url(const char *path, char *url, size_t n) {
    paddy_addr_t a;
    xSemaphoreTake(mu, portMAX_DELAY);
    bool ok = paddy_addr_parse(C.server, &a);
    xSemaphoreGive(mu);
    if (ok) paddy_addr_url(&a, path, url, n);
    return ok;
}

/* One small request. Returns the HTTP status, or -1 when the server could not be reached. */
static int http_small(esp_http_client_method_t m, const char *path, const char *body, char *resp, size_t resp_n) {
    char url[160];
    if (!server_url(path, url, sizeof url)) return -1;
    sink_t sink = {resp, resp_n, 0};
    if (resp && resp_n) resp[0] = 0;
    esp_http_client_config_t cfg = {.url = url, .method = m, .timeout_ms = 6000, .event_handler = http_evt,
                                    .user_data = resp ? &sink : NULL, .disable_auto_redirect = true};
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return -1;
    char auth[100];
    bearer(auth, sizeof auth);
    if (auth[0]) esp_http_client_set_header(c, "Authorization", auth);
    if (m == HTTP_METHOD_POST) {
        esp_http_client_set_header(c, "X-Paddy", "1");
        esp_http_client_set_header(c, "Content-Type", "application/json");
        esp_http_client_set_post_field(c, body ? body : "", body ? (int)strlen(body) : 0);
    }
    int status = -1;
    if (esp_http_client_perform(c) == ESP_OK) status = esp_http_client_get_status_code(c);
    esp_http_client_cleanup(c);
    return status;
}

/* ota.c tells the Settings screen how the update is going. */
void ota_report(int state, int pct, const char *text) {
    UI_LOCK();
    paddy_ui_set_update(state, pct, text);
    UI_UNLOCK();
}

void ota_notice(const char *text) {
    UI_LOCK();
    paddy_ui_notice(text, false);
    UI_UNLOCK();
}

static void clear_token(void) {
    xSemaphoreTake(mu, portMAX_DELAY);
    C.token[0] = 0;
    xSemaphoreGive(mu);
    cfg_save_str("token", "");
}

/* ---------- requests from the screens ---------- */

static void enqueue(int kind, const char *body) {
    req_t r = {.kind = kind};
    snprintf(r.body, sizeof r.body, "%s", body ? body : "");
    xQueueSend(reqq, &r, 0);
}

void net_request_login(const char *pin) {
    char b[140];
    paddy_body_login(b, sizeof b, pin, "Tab5");
    enqueue(R_LOGIN, b);
}
void net_request_cmd(const char *json) { enqueue(R_CMD, json); }

void net_fetch(int what) {
    req_t r = {.kind = R_NET, .what = what};
    xQueueSend(reqq, &r, 0);
}

void net_post(int what, const char *json_body) {
    req_t r = {.kind = R_NET, .what = what};
    snprintf(r.body, sizeof r.body, "%s", json_body ? json_body : "");
    xQueueSend(reqq, &r, 0);
}
void net_request_signout(void) { enqueue(R_LOGOUT, NULL); }

void net_apply_setup(const char *ssid, const char *pass, const char *server) {
    paddy_addr_t a;
    if (server && server[0] && !paddy_addr_parse(server, &a)) {
        UI_LOCK();
        paddy_ui_show_setup(ssid, server, false);
        paddy_ui_set_wifi_status("That server address does not look right. Use an address like 192.0.2.10:8080.");
        UI_UNLOCK();
        return;
    }
    xSemaphoreTake(mu, portMAX_DELAY);
    strlcpy(C.ssid, ssid, sizeof C.ssid);
    if (pass[0] || strcmp(ssid, C.ssid) != 0) strlcpy(C.pass, pass, sizeof C.pass);
    strlcpy(C.server, server, sizeof C.server);
    xSemaphoreGive(mu);
    cfg_save_str("ssid", ssid);
    cfg_save_str("pass", pass);
    cfg_save_str("server", server);
    xEventGroupSetBits(ev, EV_SETUP | EV_RESTART);
}

/* ota_install writes flash, which aborts on a PSRAM stack, and this task's stack is in PSRAM: run it on a short task with an internal stack and wait. */
static void ota_inst_task(void *arg) {
    ota_install();
    xTaskNotifyGive((TaskHandle_t)arg);
    vTaskDelete(NULL);
}
static void ota_install_internal_stack(void) {
    if (xTaskCreate(ota_inst_task, "ota_inst", 8192, xTaskGetCurrentTaskHandle(), 5, NULL) == pdPASS) ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
}

static void req_task(void *arg) {
    (void)arg;
    req_t r;
    char resp[256];
    for (;;) {
        if (xQueueReceive(reqq, &r, portMAX_DELAY) != pdTRUE) continue;
        if (r.kind == R_CMD) {
            int s = http_small(HTTP_METHOD_POST, "/api/cmd", r.body, resp, sizeof resp);
            if (s == 401) {
                clear_token();
                ui_link(PADDY_LINK_401);
                xEventGroupSetBits(ev, EV_RESTART);
            } else if (s != 204 && s != 200) {
                ESP_LOGW(TAG, "command failed: %d %s", s, resp);
                sound_play(PADDY_TONE_ERROR); /* a command was refused or never arrived */
                /* the server's own words (it says why: not idle, nozzle too cold, view only) */
                char msg[160];
                if (s < 0) snprintf(msg, sizeof msg, "Can't reach Paddy. Check the server is running.");
                else paddy_trim_text(resp, msg, sizeof msg);
                if (!msg[0]) snprintf(msg, sizeof msg, "That did not work. Try again.");
                UI_LOCK();
                if (s == 403 && strstr(resp, "view only")) paddy_ui_set_role(true);
                paddy_ui_notice(msg, true);
                UI_UNLOCK();
            }
        } else if (r.kind == R_LOGOUT) {
            http_small(HTTP_METHOD_POST, "/api/logout", "", resp, sizeof resp);
            clear_token();
            xEventGroupSetBits(ev, EV_RESTART);
        } else if (r.kind == R_NET) {
            static const struct { int what; esp_http_client_method_t m; const char *path; } routes[] = {
                {PADDY_NET_HISTORY, HTTP_METHOD_GET, "/api/history"},
                {PADDY_NET_AUDIT, HTTP_METHOD_GET, "/api/audit"},
                {PADDY_NET_PEOPLE, HTTP_METHOD_GET, "/api/people"},
                {PADDY_NET_SNAPS, HTTP_METHOD_GET, "/api/snapshots"},
                {PADDY_NET_MAINT, HTTP_METHOD_POST, "/api/maintenance/done"},
                {PADDY_NET_SUBSCRIBE, HTTP_METHOD_POST, "/api/people/subscribe"},
                {PADDY_NET_CREATE, HTTP_METHOD_POST, "/api/people/create"},
                {PADDY_NET_METHOD, HTTP_METHOD_POST, "/api/people/method"},
                {PADDY_NET_DISMISS, HTTP_METHOD_POST, "/api/alerts/dismiss"},
                {PADDY_NET_WATCHNOW, HTTP_METHOD_POST, "/api/watch/test"},
            };
            if (r.what == PADDY_NET_OTA_CHECK) { ota_check(); continue; } /* the Tab5's own software, see ota.c */
            if (r.what == PADDY_NET_OTA_INSTALL) { ota_install_internal_stack(); continue; } /* a flash write: never on this task's PSRAM stack */
            if (r.what == PADDY_NET_THUMB) { /* the plate picture: also a JPEG, not JSON */
                camera_fetch_thumb(r.body);
                continue;
            }
            if (r.what == PADDY_NET_POSE) { /* a mascot pose: raw picture data, not JSON */
                pose_fetch(r.body);
                continue;
            }
            if (r.what == PADDY_NET_WIFISCAN) { /* the unit's own scan (the C6 does it): up to 8 networks, strongest first, "ssid<TAB>rssi" per line */
                char *out = s_big;
                size_t o = 0;
                out[0] = 0;
                wifi_scan_config_t sc = {.show_hidden = false};
                if (out && esp_wifi_scan_start(&sc, true) == ESP_OK) {
                    uint16_t n = 12;
                    wifi_ap_record_t ap[12];
                    if (esp_wifi_scan_get_ap_records(&n, ap) == ESP_OK) {
                        for (int i = 0; i < n && o < 700; i++) { /* sorted by signal already; skip hidden names and repeats */
                            if (!ap[i].ssid[0]) continue;
                            bool dup = false;
                            for (int j = 0; j < i; j++) if (!strcmp((char *)ap[i].ssid, (char *)ap[j].ssid)) dup = true;
                            if (!dup) o += (size_t)snprintf(out + o, BIG_BUF - o, "%s\t%d\n", (char *)ap[i].ssid, (int)ap[i].rssi);
                        }
                    }
                }
                UI_LOCK();
                paddy_ui_on_http(PADDY_NET_WIFISCAN, 200, out ? out : "", o);
                UI_UNLOCK();
                continue;
            }
            if (r.what == PADDY_NET_PHOTO) { /* a picture, not JSON: the camera module fetches and decodes it */
                camera_fetch_still(r.body);
                continue;
            }
            const char *path = NULL;
            esp_http_client_method_t m = HTTP_METHOD_GET;
            for (size_t i = 0; i < sizeof routes / sizeof routes[0]; i++)
                if (routes[i].what == r.what) { path = routes[i].path; m = routes[i].m; }
            if (!path || !s_big) continue;
            int s = http_small(m, path, r.body, s_big, BIG_BUF);
            if (s == 401) { /* the sign-in was lost: same as a command */
                clear_token();
                ui_link(PADDY_LINK_401);
                xEventGroupSetBits(ev, EV_RESTART);
                continue;
            }
            UI_LOCK();
            paddy_ui_on_http(r.what, s, s_big, strlen(s_big));
            UI_UNLOCK();
        } else {
            int s = http_small(HTTP_METHOD_POST, "/api/login", r.body, resp, sizeof resp);
            const char *k = strstr(resp, "\"token\":\"");
            if (s == 200 && k) {
                k += 9;
                const char *e = strchr(k, '"');
                if (e && e - k < (int)sizeof C.token) {
                    xSemaphoreTake(mu, portMAX_DELAY);
                    memcpy(C.token, k, (size_t)(e - k));
                    C.token[e - k] = 0;
                    xSemaphoreGive(mu);
                    cfg_save_str("token", C.token);
                    UI_LOCK();
                    paddy_ui_set_login_error(NULL);
                    UI_UNLOCK();
                    xEventGroupSetBits(ev, EV_TOKEN);
                    continue;
                }
            }
            UI_LOCK();
            if (s < 0) paddy_ui_set_login_error("Can't reach Paddy. Check the server is running.");
            else if (resp[0]) paddy_ui_set_login_error(resp); /* the server's own words, for example the lockout wait */
            else paddy_ui_set_login_error("That PIN is not right.");
            UI_UNLOCK();
        }
    }
}

/* ---------- the live stream ---------- */

static void on_event(const char *data, size_t len, void *user) {
    (void)user;
    static paddy_state_t st;
    if (!paddy_state_parse(data, len, &st)) return;
    {   /* the server's "test the speaker" button: a new number plays the chime (the first state after boot only learns the number) */
        static int64_t last_test = -1;
        if (last_test >= 0 && st.sound_test != last_test && st.sound_test > 0) sound_play(PADDY_TONE_SUCCESS);
        last_test = st.sound_test;
    }
    if (st.has_utc && st.server_now > 1600000000) { /* the server's own clock, every few seconds: no internet time needed */
        s_clock_off = st.server_now - esp_timer_get_time() / 1000000;
        s_clock_ok = true;
    }
    paddy_tone_t link_tone = PADDY_TONE_NONE;
    UI_LOCK();
    if (!s_live) {
        s_live = true;
        xSemaphoreTake(mu, portMAX_DELAY);
        link_tone = paddy_alerts_link(&AL, PADDY_LINK_LIVE);
        xSemaphoreGive(mu);
        paddy_ui_set_link(PADDY_LINK_LIVE);
    }
    paddy_ui_set_state(&st);
    UI_UNLOCK();
    xSemaphoreTake(mu, portMAX_DELAY);
    paddy_tone_t t = paddy_alerts_state(&AL, &st);
    xSemaphoreGive(mu);
    if (link_tone != PADDY_TONE_NONE) sound_play(link_tone);
    else if (t != PADDY_TONE_NONE) sound_play(t); /* print finished, low filament, runout, failed, printer offline */
}

static int session_authed(void);

/* Reads /api/events until it ends. Returns the HTTP status, or -1 on a connection problem. */
static int stream_events(void) {
    char url[160], auth[100];
    if (!server_url("/api/events", url, sizeof url)) return -1;
    esp_http_client_config_t cfg = {.url = url, .timeout_ms = 10000, .event_handler = http_evt, .buffer_size = 2048,
                                    .disable_auto_redirect = true};
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return -1;
    bearer(auth, sizeof auth);
    if (auth[0]) esp_http_client_set_header(c, "Authorization", auth);
    esp_http_client_set_header(c, "Accept", "text/event-stream");
    int status = -1;
    if (esp_http_client_open(c, 0) == ESP_OK) {
        esp_http_client_fetch_headers(c);
        status = esp_http_client_get_status_code(c);
        ESP_LOGI(TAG, "event stream status %d", status);
        if (status == 200) {
            static paddy_sse_t sse EXT_RAM_BSS_ATTR;
            static bool first_logged;
            first_logged = false;
            static char buf[1024];
            paddy_sse_init(&sse);
            xSemaphoreTake(mu, portMAX_DELAY);
            paddy_alerts_new_stream(&AL); /* the first state of a new stream has nothing to compare with */
            xSemaphoreGive(mu);
            int64_t last = esp_timer_get_time(), last_role = last;
            for (;;) {
                if (xEventGroupGetBits(ev) & EV_RESTART) break;
                /* a person can change this screen's role on the server at any time: ask again once a minute */
                if (esp_timer_get_time() - last_role > 60 * 1000000LL) {
                    last_role = esp_timer_get_time();
                    ESP_LOGI(TAG, "heap: internal %u (largest %u), PSRAM %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
                    session_authed();
                }
                int n = esp_http_client_read(c, buf, sizeof buf);
                if (n > 0) {
                    last = esp_timer_get_time();
                    if (!first_logged) { first_logged = true; ESP_LOGI(TAG, "first event bytes: %d", n); }
                    paddy_sse_feed(&sse, buf, (size_t)n, on_event, NULL);
                } else if (n == 0 && esp_http_client_is_complete_data_received(c)) {
                    break; /* the server closed the stream */
                } else if (n < 0 && n != -ESP_ERR_HTTP_EAGAIN) {
                    break;
                }
                /* the server sends a keep-alive every 20 s; 45 s of silence means the link is dead */
                if (esp_timer_get_time() - last > 45 * 1000000LL) break;
            }
        }
    }
    esp_http_client_cleanup(c);
    return status;
}

/* Is this device signed in? Asks /api/session, which never needs a token. It also says whether this screen
 * is view only, so the screens can hide the control buttons. */
/* ---------- the server moved: it tells a screen that reached it under a stale address where it really is ---------- */

static bool probe_server(const char *hostport) {
    paddy_addr_t a;
    char url[160];
    if (!paddy_addr_parse(hostport, &a)) return false;
    paddy_addr_url(&a, "/healthz", url, sizeof url);
    esp_http_client_config_t cfg = {.url = url, .timeout_ms = 3000, .disable_auto_redirect = true};
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return false;
    bool ok = esp_http_client_perform(c) == ESP_OK && esp_http_client_get_status_code(c) == 200;
    esp_http_client_cleanup(c);
    return ok;
}

/* Proof that a host is the server this screen is signed in to, before the token goes anywhere near it. The server keeps only
 * sha256(token); /api/proof answers HMAC-SHA256(key = hex of that hash, message = our random nonce) for a device id (the first 8
 * hex digits of the hash). Only the real server can compute it. Without a token there is nothing to protect, so it is a plain
 * reachability check. */
static bool verify_server(const char *hostport) {
    char token[80];
    xSemaphoreTake(mu, portMAX_DELAY);
    strlcpy(token, C.token, sizeof token);
    xSemaphoreGive(mu);
    if (!token[0]) return probe_server(hostport);
    paddy_addr_t a;
    if (!paddy_addr_parse(hostport, &a)) return false;
    unsigned char h[32], nonce[16], mac[32];
    char hex[65], nhex[33], path[120], url[200], resp[160] = "", want[65];
    mbedtls_sha256((const unsigned char *)token, strlen(token), h, 0);
    for (int k = 0; k < 32; k++) sprintf(hex + 2 * k, "%02x", h[k]);
    esp_fill_random(nonce, sizeof nonce);
    for (int k = 0; k < 16; k++) sprintf(nhex + 2 * k, "%02x", nonce[k]);
    snprintf(path, sizeof path, "/api/proof?id=%.8s&nonce=%s", hex, nhex);
    paddy_addr_url(&a, path, url, sizeof url);
    sink_t sink = {resp, sizeof resp, 0};
    esp_http_client_config_t cfg = {.url = url, .timeout_ms = 3000, .event_handler = http_evt, .user_data = &sink, .disable_auto_redirect = true};
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return false;
    bool got = esp_http_client_perform(c) == ESP_OK && esp_http_client_get_status_code(c) == 200;
    esp_http_client_cleanup(c);
    if (!got) return false;
    if (mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), (const unsigned char *)hex, 64, (const unsigned char *)nhex, 32, mac) != 0) return false;
    for (int k = 0; k < 32; k++) sprintf(want + 2 * k, "%02x", mac[k]);
    const char *m = strstr(resp, "\"mac\":\"");
    if (!m) return false;
    m += 7;
    unsigned diff = 0;
    for (int k = 0; k < 64; k++) diff |= (unsigned)(m[k] ^ want[k]); /* constant time; a short answer ends in a NUL and differs */
    return diff == 0;
}

/* After a good sign-in: /api/server carries "home" when this screen came in through another address (a forwarder, an old IP).
 * Switch to it if it answers, keeping the old address so the screen can go back after 3 failed tries. Returns true if it switched. */
static bool follow_moved_server(void) {
    char resp[420], home[64];
    if (http_small(HTTP_METHOD_GET, "/api/server", NULL, resp, sizeof resp) != 200) return false;
    const char *k = strstr(resp, "\"home\":\"");
    if (!k) return false;
    k += 8;
    size_t i = 0;
    while (k[i] && k[i] != '"' && i + 1 < sizeof home) { home[i] = k[i]; i++; }
    home[i] = 0;
    paddy_addr_t na, ca;
    xSemaphoreTake(mu, portMAX_DELAY);
    bool have_cur = paddy_addr_parse(C.server, &ca);
    char old[64];
    strlcpy(old, C.server, sizeof old);
    xSemaphoreGive(mu);
    if (!have_cur || !paddy_addr_parse(home, &na)) return false;
    if (!strcmp(na.host, ca.host) && na.port == ca.port) return false;
    if (!verify_server(home)) { ESP_LOGW(TAG, "server says it lives at %s but that host could not prove it is our server; staying on %s", home, old); return false; }
    ESP_LOGW(TAG, "server moved: %s -> %s", old, home);
    cfg_save_str("server_prev", old);
    cfg_save_str("server", home);
    xSemaphoreTake(mu, portMAX_DELAY);
    strlcpy(C.server, home, sizeof C.server);
    xSemaphoreGive(mu);
    return true;
}

/* Back to the address before a move when the new one fails three times in a row. */
static bool revert_moved_server(void) {
    nvs_handle_t h;
    char prev[64] = "";
    size_t n = sizeof prev;
    if (nvs_open("paddy", NVS_READONLY, &h) != ESP_OK) return false;
    bool ok = nvs_get_str(h, "server_prev", prev, &n) == ESP_OK && prev[0];
    nvs_close(h);
    if (!ok) return false;
    ESP_LOGW(TAG, "the moved server did not answer 3 times; going back to %s", prev);
    cfg_save_str("server", prev);
    cfg_save_str("server_prev", "");
    xSemaphoreTake(mu, portMAX_DELAY);
    strlcpy(C.server, prev, sizeof C.server);
    xSemaphoreGive(mu);
    return true;
}

static int session_authed(void) {
    char resp[128];
    int s = http_small(HTTP_METHOD_GET, "/api/session", NULL, resp, sizeof resp);
    if (s != 200) return -1;
    paddy_session_t se;
    if (!paddy_session_parse(resp, strlen(resp), &se)) return strstr(resp, "\"authed\":true") != NULL;
    if (se.authed) {
        UI_LOCK();
        paddy_ui_set_role(se.view);
        UI_UNLOCK();
    }
    return se.authed;
}

/* ---------- signing in: pairing by code, or the PIN pad ---------- */

static uint32_t ms_now(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

/* Runs while this screen has no sign-in. The pairing screen is the first choice: ask for a code,
 * show it, poll every 2 s until a signed-in screen approves (paddy_core decides every step).
 * "Use PIN instead" parks this loop; the PIN login arrives as EV_TOKEN from req_task.
 * Returns when a token is stored (either way) or the connection must restart. */
static void sign_in_wait(void) {
    paddy_pair_t p;
    char resp[256], body[64], path[96];
    bool pin_mode = false;
    xEventGroupClearBits(ev, EV_PAIRCTL);
    paddy_pair_start(&p);
    ui_pair(&p);
    for (;;) {
        EventBits_t b = xEventGroupGetBits(ev);
        if (b & EV_RESTART) return;
        if (b & EV_TOKEN) {
            xEventGroupClearBits(ev, EV_TOKEN);
            return;
        }
        if (b & EV_PAIRCTL) {
            xEventGroupClearBits(ev, EV_PAIRCTL);
            if (s_pair_cmd == PADDY_PAIRCMD_PIN) {
                pin_mode = true;
                paddy_pair_init(&p);
            } else { /* retry, or back from the PIN pad */
                pin_mode = false;
                paddy_pair_start(&p);
                ui_pair(&p);
            }
        }
        if (!pin_mode) {
            paddy_pair_state_t before = p.state;
            switch (paddy_pair_step(&p, ms_now())) {
            case PADDY_PAIR_ACT_REQUEST: {
                paddy_body_pair(body, sizeof body, "Tab5");
                int st = http_small(HTTP_METHOD_POST, "/api/pair/request", body, resp, sizeof resp);
                paddy_pair_on_request(&p, ms_now(), st, resp, strlen(resp));
                break;
            }
            case PADDY_PAIR_ACT_POLL: {
                paddy_pair_poll_path(&p, path, sizeof path);
                int st = http_small(HTTP_METHOD_GET, path, NULL, resp, sizeof resp);
                paddy_pair_on_poll(&p, st, resp, strlen(resp));
                break;
            }
            default: break;
            }
            if (p.state != before) ui_pair(&p);
            if (p.state == PADDY_PAIR_APPROVED) {
                xSemaphoreTake(mu, portMAX_DELAY);
                strlcpy(C.token, p.token, sizeof C.token);
                xSemaphoreGive(mu);
                cfg_save_str("token", p.token);
                ESP_LOGI(TAG, "Paired: the server approved this screen.");
                return;
            }
        }
        /* 250 ms steps keep the 2 s poll on time; parked (PIN pad, or a stopped pairing) it sleeps until something happens */
        bool idle = pin_mode || p.state == PADDY_PAIR_DENIED || p.state == PADDY_PAIR_EXPIRED || p.state == PADDY_PAIR_ERROR;
        xEventGroupWaitBits(ev, EV_TOKEN | EV_RESTART | EV_PAIRCTL, pdFALSE, pdFALSE, idle ? portMAX_DELAY : pdMS_TO_TICKS(250));
    }
}

/* ---------- the connection task ---------- */

static void net_task(void *arg) {
    (void)arg;
    uint32_t backoff = 0;
    int fails = 0;
    for (;;) {
        xEventGroupClearBits(ev, EV_RESTART | EV_SETUP);
        s_live = false;
        xSemaphoreTake(mu, portMAX_DELAY);
        paddy_cfg_t c = C;
        xSemaphoreGive(mu);

        if (!c.ssid[0]) {
            UI_LOCK();
            paddy_ui_show_setup("", c.server, true);
            UI_UNLOCK();
            xEventGroupWaitBits(ev, EV_SETUP, pdFALSE, pdFALSE, portMAX_DELAY);
            continue;
        }
        if (!wifi_init_once()) {
            ui_status("The Wi-Fi radio did not start. Power-cycle the Tab5.");
            ui_link(PADDY_LINK_DOWN);
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }
        ESP_LOGI(TAG, "Joining Wi-Fi \"%s\", server \"%s\"", c.ssid, c.server);
        ui_status("Joining Wi-Fi...");
        if (!wifi_join(c.ssid, c.pass)) {
            if (xEventGroupGetBits(ev) & EV_RESTART) continue;
            ui_link(PADDY_LINK_DOWN);
            ui_status("Could not join Wi-Fi. Check the name and password.");
            backoff = paddy_backoff_next(backoff);
            xEventGroupWaitBits(ev, EV_RESTART, pdFALSE, pdFALSE, pdMS_TO_TICKS(backoff));
            continue;
        }
        ui_status("Wi-Fi connected");

        char found[64] = "";
        bool have_found = discover(found, sizeof found);
        if (have_found) {
            UI_LOCK();
            paddy_ui_set_found_server(found);
            UI_UNLOCK();
        }
        if (!c.server[0]) {
            if (!have_found) {
                UI_LOCK();
                paddy_ui_show_setup(c.ssid, "", true);
                paddy_ui_set_wifi_status("Wi-Fi connected, but no Paddy server was found. Type its address.");
                UI_UNLOCK();
                xEventGroupWaitBits(ev, EV_SETUP, pdFALSE, pdFALSE, pdMS_TO_TICKS(15000));
                continue;
            }
            xSemaphoreTake(mu, portMAX_DELAY);
            strlcpy(C.server, found, sizeof C.server);
            xSemaphoreGive(mu);
            cfg_save_str("server", found);
        }
        {
            char label[80];
            xSemaphoreTake(mu, portMAX_DELAY);
            snprintf(label, sizeof label, "%s", C.server);
            xSemaphoreGive(mu);
            UI_LOCK();
            paddy_ui_set_server_label(label);
            UI_UNLOCK();
        }

        /* sign in, then stream until something breaks */
        for (;;) {
            if (xEventGroupGetBits(ev) & EV_RESTART) break;
            int authed = session_authed();
            ESP_LOGI(TAG, "session check on %s: %d", C.server, authed);
            if (authed < 0) {
                ui_link(PADDY_LINK_DOWN);
                fails++;
                backoff = paddy_backoff_next(backoff);
                if (fails >= 3 && revert_moved_server()) { fails = 0; xEventGroupSetBits(ev, EV_RESTART); continue; }
                if (fails % 3 == 0 && have_found) { /* the server may have moved: switch to what mDNS sees */
                    xSemaphoreTake(mu, portMAX_DELAY);
                    bool differs = strcmp(C.server, found) != 0;
                    xSemaphoreGive(mu);
                    if (differs && verify_server(found)) { /* never hand the token to a host that has not proved it is our server */
                        xSemaphoreTake(mu, portMAX_DELAY);
                        strlcpy(C.server, found, sizeof C.server);
                        xSemaphoreGive(mu);
                        cfg_save_str("server", found);
                    }
                }
                xEventGroupWaitBits(ev, EV_RESTART, pdFALSE, pdFALSE, pdMS_TO_TICKS(backoff));
                continue;
            }
            if (!authed) {
                ui_link(PADDY_LINK_401);
                sign_in_wait();
                continue;
            }
            fails = 0;
            if (follow_moved_server()) { xEventGroupSetBits(ev, EV_RESTART); continue; }
            cfg_save_str("server_prev", ""); /* a good connection settles a move */
            int st = stream_events();
            s_live = false;
            if (st == 401) {
                clear_token();
                ui_link(PADDY_LINK_401);
                continue;
            }
            ui_link(PADDY_LINK_DOWN);
            backoff = st == 200 ? paddy_backoff_next(0) : paddy_backoff_next(backoff);
            if (st == 200) backoff = PADDY_BACKOFF_MIN_MS; /* it was working: retry quickly */
            xEventGroupWaitBits(ev, EV_RESTART, pdFALSE, pdFALSE, pdMS_TO_TICKS(backoff));
        }
        backoff = 0;
    }
}

void net_start(const paddy_cfg_t *cfg) {
    C = *cfg;
    mu = xSemaphoreCreateMutex();
    ev = xEventGroupCreate();
    reqq = xQueueCreate(8, sizeof(req_t));
    s_big = heap_caps_malloc(BIG_BUF, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_big) ESP_LOGW(TAG, "No memory for the history buffer; History, Maintenance and Activity will not load.");
    xTaskCreateWithCaps(req_task, "paddy_req", 20480, NULL, 5, NULL, MALLOC_CAP_SPIRAM); /* it builds screens when an answer arrives */
    xTaskCreateWithCaps(net_task, "paddy_net", 20480, NULL, 5, NULL, MALLOC_CAP_SPIRAM); /* these two build screens: the first design's Home needs a deep stack, and a stack in PSRAM costs no internal memory */
    xTaskCreate(info_task, "paddy_info", 3072, NULL, 3, NULL);
}
