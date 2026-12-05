/* Portable logic for the Paddy Tab5 app: no hardware, no LVGL, no allocation.
 * It builds on the Mac for unit tests (see tab5/tests) and inside the firmware. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------- server-sent events ---------- */

#define PADDY_SSE_MAX 6144 /* longest event data kept; longer events are dropped */

typedef struct {
    char data[PADDY_SSE_MAX]; /* data lines of the event being built, joined by \n */
    size_t len;
    char line[PADDY_SSE_MAX]; /* the line being read */
    size_t line_len;
    bool has_data;
    bool overflow;
    bool skip_lf; /* last byte was \r, so a following \n is part of it */
} paddy_sse_t;

typedef void (*paddy_sse_cb)(const char *data, size_t len, void *user);

void paddy_sse_init(paddy_sse_t *p);
/* Feed any chunk of the stream. cb runs once per complete event that has data. */
void paddy_sse_feed(paddy_sse_t *p, const char *chunk, size_t n, paddy_sse_cb cb, void *user);

/* ---------- printer state (the JSON from /api/events) ---------- */

#define PADDY_MAX_TRAYS 16

typedef struct {
    int unit, slot;
    char type[16];
    char color[10]; /* #rrggbb */
    int remain;     /* percent, -1 unknown */
    bool active;
} paddy_tray_t;

typedef struct {
    bool online;
    char model[24];
    char name[48];
    char phase[16]; /* idle, prepare, printing, paused, done, failed, offline */
    char job[96];
    int percent, layer, layers, minutes;
    double nozzle_now, nozzle_target, bed_now, bed_target, chamber_now, chamber_target;
    int fan_part, fan_aux, fan_exhaust, speed;
    bool light;
    paddy_tray_t trays[PADDY_MAX_TRAYS];
    int tray_count;
    char error[160];
    char firmware[24];
    char wifi[16];
    int64_t last_seen; /* unix seconds, 0 if never */
    char problem[12];  /* "", "network" or "code" */
} paddy_state_t;

/* Parse one state object. Unknown keys are ignored, missing keys keep zero.
 * Returns false when the text is not a JSON object. */
bool paddy_state_parse(const char *json, size_t len, paddy_state_t *out);

/* ---------- what the screens show ---------- */

typedef enum { PADDY_MODE_IDLE, PADDY_MODE_HEATING, PADDY_MODE_PRINTING, PADDY_MODE_PAUSED,
               PADDY_MODE_DONE, PADDY_MODE_LOWFIL, PADDY_MODE_RUNOUT } paddy_mode_t;

typedef struct {
    paddy_mode_t mode;
    int stage;     /* heating step 0..3, as in the web app */
    int sel_tray;  /* tray an alert is about, or -1 */
    int nozzle_now, nozzle_target, bed_now, bed_target, chamber_now;
} paddy_view_t;

/* Same mapping as sync() in web/app.js. dismissed hides the low-filament alert. */
void paddy_view_derive(const paddy_state_t *s, bool dismissed, paddy_view_t *v);

/* ---------- offline screens (TAB5.md) ---------- */

typedef enum {
    PADDY_LINK_DOWN,   /* connect failed, or no event yet */
    PADDY_LINK_401,    /* the server answered 401 */
    PADDY_LINK_LIVE    /* events are flowing */
} paddy_link_t;

typedef enum {
    PADDY_SHOW_NORMAL,
    PADDY_SHOW_SERVER_OFFLINE, /* Paddy is offline */
    PADDY_SHOW_WRONG_CODE,     /* Wrong access code */
    PADDY_SHOW_PRINTER_OFFLINE,/* Printer offline */
    PADDY_SHOW_ENTER_PIN       /* Enter your PIN */
} paddy_show_t;

/* Priority: 401 first (the server answered, so nothing else is known), then
 * server unreachable, then wrong access code, then printer offline. */
paddy_show_t paddy_select_show(paddy_link_t link, const paddy_state_t *st);

/* Headline and second line for an offline screen. Returns false for NORMAL. */
bool paddy_offline_text(paddy_show_t show, const paddy_state_t *st, int64_t now_unix,
                        char *head, size_t head_n, char *sub, size_t sub_n);

/* "just now", "5 min ago", "3 h ago", "2 days ago". */
void paddy_ago(char *out, size_t n, int64_t then_unix, int64_t now_unix);

/* ---------- the server's clock ---------- */

/* Parse an HTTP Date header ("Thu, 04 Dec 2026 20:33:28 GMT") to unix seconds. 0 if it does not parse.
 * The Tab5 uses it to learn the server's clock, so "last seen N min ago" needs no internet time. */
int64_t paddy_http_date(const char *s);

/* ---------- reconnect backoff ---------- */

#define PADDY_BACKOFF_MIN_MS 1000u
#define PADDY_BACKOFF_MAX_MS 30000u
/* 0 -> 1000, then doubles, never above 30000. Reset to 0 after a good connect. */
uint32_t paddy_backoff_next(uint32_t current_ms);

/* ---------- server address ---------- */

typedef struct { char host[64]; int port; bool https; } paddy_addr_t;
/* "192.0.2.10", "192.0.2.10:8080", "http://paddy.local:8080/" or "https://host". Default port 8080 (443 for https). */
bool paddy_addr_parse(const char *text, paddy_addr_t *out);
void paddy_addr_url(const paddy_addr_t *a, const char *path, char *out, size_t n);

/* ---------- request bodies ---------- */

size_t paddy_json_escape(const char *in, char *out, size_t n); /* returns bytes written, always terminated */
void paddy_body_login(char *out, size_t n, const char *pin, const char *name);
/* action: pause resume stop light speed fan heat. kind and value as the API takes them. */
void paddy_body_cmd(char *out, size_t n, const char *action, const char *kind, int value, int on);

/* ---------- MJPEG from /api/camera ---------- */

typedef struct {
    uint8_t *buf;     /* caller-owned frame buffer */
    size_t cap;
    size_t have;      /* bytes of the current frame */
    size_t want;      /* Content-Length of the current frame, 0 while reading headers */
    bool skipping;    /* frame larger than cap: drop its bytes */
    char head[160];
    size_t head_len;
    uint32_t frames, dropped;
} paddy_mjpeg_t;

typedef void (*paddy_mjpeg_cb)(const uint8_t *jpeg, size_t len, void *user);
void paddy_mjpeg_init(paddy_mjpeg_t *m, uint8_t *buf, size_t cap);
void paddy_mjpeg_feed(paddy_mjpeg_t *m, const uint8_t *chunk, size_t n, paddy_mjpeg_cb cb, void *user);

#ifdef __cplusplus
}
#endif
