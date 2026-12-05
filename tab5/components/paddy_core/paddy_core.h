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

/* ---------- pairing (POST /api/pair/request, GET /api/pair/poll) ---------- */

/* A new screen joins without typing the PIN. It asks for a code, shows it, and polls until a
 * signed-in screen approves. This is only the logic: no sockets and no clock of its own. The
 * caller does the HTTP calls it is told to, and feeds the results back in. */
typedef enum {
    PADDY_PAIR_IDLE,     /* not started */
    PADDY_PAIR_ASKING,   /* about to send, or sending, the request */
    PADDY_PAIR_WAITING,  /* code is showing, polling every 2 s */
    PADDY_PAIR_APPROVED, /* token received */
    PADDY_PAIR_DENIED,   /* a signed-in screen said no */
    PADDY_PAIR_EXPIRED,  /* the server forgot the request (5 minutes) */
    PADDY_PAIR_ERROR     /* could not ask, or lost contact; message says why */
} paddy_pair_state_t;

typedef enum { PADDY_PAIR_ACT_NONE, PADDY_PAIR_ACT_REQUEST, PADDY_PAIR_ACT_POLL } paddy_pair_act_t;

#define PADDY_PAIR_POLL_MS 2000u
#define PADDY_PAIR_GIVE_UP_MS 330000u /* the server drops a request after 5 minutes; stop 30 s later at the latest */
#define PADDY_PAIR_MAX_FAILS 5        /* polls in a row that got no usable answer */
#define PADDY_PAIR_TOKEN_MAX 80

typedef struct {
    paddy_pair_state_t state;
    char id[48];                    /* the long secret id from the server */
    char code[8];                   /* the 4 digits to show */
    char token[PADDY_PAIR_TOKEN_MAX]; /* set when APPROVED */
    char message[120];              /* the reason, when ERROR */
    uint32_t asked_ms, last_poll_ms;
    int fails;
    bool request_sent;
} paddy_pair_t;

void paddy_pair_init(paddy_pair_t *p);
/* Begin (or begin again from any state): goes to ASKING. */
void paddy_pair_start(paddy_pair_t *p);
/* Call often (every 250 ms is plenty) with a millisecond clock. Says what HTTP call to make now. */
paddy_pair_act_t paddy_pair_step(paddy_pair_t *p, uint32_t now_ms);
/* Result of POST /api/pair/request. http_status is -1 when the server could not be reached. */
void paddy_pair_on_request(paddy_pair_t *p, uint32_t now_ms, int http_status, const char *body, size_t len);
/* Result of GET /api/pair/poll?id=... */
void paddy_pair_on_poll(paddy_pair_t *p, int http_status, const char *body, size_t len);
/* "/api/pair/poll?id=<id>" for the poll call. */
void paddy_pair_poll_path(const paddy_pair_t *p, char *out, size_t n);
/* Headline and one line for the screen, for every state. */
void paddy_pair_text(const paddy_pair_t *p, char *head, size_t hn, char *sub, size_t sn);
/* {"name":"Tab5"} */
void paddy_body_pair(char *out, size_t n, const char *name);

/* ---------- sounds (TAB5.md, Sounds) ---------- */

typedef enum { PADDY_TONE_NONE, PADDY_TONE_SUCCESS, PADDY_TONE_WARNING, PADDY_TONE_ERROR, PADDY_TONE_TAP } paddy_tone_t;
typedef enum { PADDY_SOUND_OFF, PADDY_SOUND_ALERTS, PADDY_SOUND_ALL } paddy_sound_mode_t;

/* Any stored value that is not 0, 1 or 2 becomes ALERTS (the default). */
int paddy_sound_mode_clamp(int v);
/* Off plays nothing; Alerts plays Success, Warning and Error; All taps adds Tap. */
bool paddy_sound_allowed(int mode, paddy_tone_t t);

typedef struct { int hz, start_ms, len_ms; } paddy_note_t;
/* The notes of a tone (the table in TAB5.md). Returns the count, 0 for NONE. */
int paddy_tone_notes(paddy_tone_t t, const paddy_note_t **notes);
/* Length of the whole tone in ms. */
int paddy_tone_ms(paddy_tone_t t);
/* Synthesizes mono 16-bit samples: sine notes, 10 ms fade in, then an exponential fade to silence
 * over the rest of each note (as the web app). peak is the loudest sample of a normal tone (Tap is
 * a third of it). Returns samples written, never more than cap. */
size_t paddy_tone_render(paddy_tone_t t, int rate, int16_t *out, size_t cap, int peak);

/* Which tone, if any, a change in the printer or the link calls for (the table in TAB5.md). */
typedef struct {
    bool have_prev, was_live, outage;
    paddy_state_t prev;
} paddy_alerts_t;

void paddy_alerts_init(paddy_alerts_t *a);
/* A new event stream starts: the first state after it has nothing to compare with. */
void paddy_alerts_new_stream(paddy_alerts_t *a);
/* Link changes. Success when events flow again after an outage (not after a sign-in). */
paddy_tone_t paddy_alerts_link(paddy_alerts_t *a, paddy_link_t link);
/* One state event. Success: print finished. Error: filament runout, print failed.
 * Warning: low filament, printer went offline. */
paddy_tone_t paddy_alerts_state(paddy_alerts_t *a, const paddy_state_t *cur);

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
