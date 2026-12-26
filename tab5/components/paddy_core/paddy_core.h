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
#define PADDY_MAX_NOTICES 6

typedef struct {
    char code[16];
    char text[160];
} paddy_notice_t;

typedef struct {
    int unit, slot;
    char type[16];
    char color[10]; /* #rrggbb */
    int remain;     /* percent, -1 unknown */
    bool active;
    int humidity;   /* the AMS unit's dryness, 1 to 5 (5 is driest), 0 unknown */
    int weight;     /* the spool's full weight in grams from its tag, 0 unknown */
    double temp;    /* the AMS unit's temperature in degrees C, 0 unknown */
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
    int ran_min;           /* minutes the print that just ended ran (done or failed); 0 when unknown */
    char temp_unit[2];     /* "C" or "F": the server's Region and units setting; empty from an older server (then the screen's own choice stands) */
    bool has_clock24, clock24; /* the server's 12 or 24 hour clock */
    char date_order[4];    /* "mdy" or "dmy" */
    char region_name[40];  /* "United States" */
    char stage_word[28]; /* the printer's own step in plain words ("Leveling the bed"), empty when it names none */
    int light_off_in; /* seconds until the light goes off by itself while the printer is idle; 0: not counting down */
    bool light;
    paddy_tray_t trays[PADDY_MAX_TRAYS];
    int tray_count;
    paddy_tray_t ext; /* the external spool, when the printer reports one */
    bool has_ext;
    char error[160];
    char firmware[24];
    char wifi[16];
    int64_t last_seen; /* unix seconds, 0 if never */
    char problem[12];  /* "", "network" or "code" */
    char error_code[24];                /* for searching, like "0300 400C" */
    bool door;                          /* the door sensor says open (X1 and H2 models) */
    bool view_only;                     /* the printer is in cloud mode: watch, never drive */
    bool caps_door;                     /* this model has a door sensor, so door means something */
    bool caps_chamber;                  /* this model has a chamber sensor (the P1S has none) */
    int plate;                          /* which plate is printing, 0 if unknown */
    char firmware_new[24];              /* a newer printer firmware is available, "" for none */
    paddy_notice_t alerts[PADDY_MAX_NOTICES]; /* printer notices (HMS entries in plain words) */
    int alert_count;
    bool has_utc;      /* the server sent its clock: server_now (unix seconds) and utc_offset (seconds east of UTC, DST included) */
    int64_t server_now;
    int utc_offset;
    char zone[12];     /* the server's zone name, like EST */
    char zone_name[40]; /* the same zone as an IANA name, like America/New_York */
    char alerts_to[24]; /* where the owner sent every alert ("Bark"); empty when people choose their own */
    bool ask_alerts;   /* a print just started and nobody has answered "want alerts?" */
    int64_t print_id;  /* unix seconds when the print started, 0 if unknown */
    double nozzle_mm;  /* the nozzle diameter the printer reports, 0 when it has not said */
    int64_t sound_test; /* the server asked for the test chime at this time (unix ms); a change means play it */
    int64_t ended_at;  /* unix seconds when the server saw this print finish or fail; 0 = not seen (old news after a restart) */
    int issue_count;     /* what the safety and mechanical watchdogs see right now (the server's own words for the top card) */
    struct { char level[10], word[28], title[256], sub[100], code[20]; } issues[3];
    char health[8];      /* the worst row of the Health page: ok, warn or bad; empty when the server does not say */
    bool has_watch;      /* the server has AI Watch (the "watch" part of the state) */
    bool watch_on;       /* AI Watch is switched on */
    char watch_status[12]; /* the last verdict: ok, warning or failing; empty before the first */
    char watch_problem[20]; /* spaghetti, detached, blob, layer-shift, no-extrusion, other, none */
    char watch_reason[120]; /* the model's one line */
    int64_t watch_at;      /* when that verdict was made (unix seconds) */
    int64_t watch_alert_at; /* when the last alert was raised (unix seconds); a change means play the tone */
    char watch_alert[12];  /* that alert's status: warning or failing */
    bool watch_checking;   /* a look is being taken right now */
    bool watch_down;       /* the last look failed: the AI could not be reached */
    int watch_votes, watch_need, watch_frames; /* the evidence behind the last look: agreeing looks, looks needed, pictures compared */
    bool watch_light_auto; /* AI Watch turned the chamber light on and will turn it off at the end of the print */
    char watch_class[12];  /* what kind of finding the last look was: print, safety, camera, light or unclear */
    int watch_conf;        /* how sure the last verdict was, percent (0 when it gave none) */
    int watch_every;       /* minutes between looks */
    char watch_model[40];  /* which AI looks */
    bool has_presence; /* the server sent its "Wake when someone is near" setting: it is the source and the Tab5 follows it. An older server sends nothing */
    bool presence;     /* the setting is on */
    int presence_level; /* its sensitivity: 1 Low, 2 Medium, 3 High; 0 when not sent */
    bool has_ambient;  /* the server sent its Auto appearance settings (Auto brightness and the dark hours): it is the source and the Tab5 follows it. An older server sends nothing */
    bool auto_bright;  /* "Auto brightness" is on */
    int dark_from, dark_to; /* the dark window Auto uses when no camera works: hours 0..23 (from 19 to 7 means 19:00 up to 06:59) */
    bool has_tips;     /* the server sent its "Show print tips" setting. An older server sends nothing: then the Tab5 shows no tips */
    bool tips_on;      /* the setting is on */
    uint16_t tips_hidden; /* bit i set: the start card was told "don't show again" for material i (the table order of paddy_tip_t.mat) */
} paddy_state_t;

/* Parse one state object. Unknown keys are ignored, missing keys keep zero.
 * Returns false when the text is not a JSON object. */
bool paddy_state_parse(const char *json, size_t len, paddy_state_t *out);

/* ---------- what the screens show ---------- */

#define PADDY_RESULT_FRESH_S 600 /* a finished or failed print is news for this long after it ended */

typedef enum { PADDY_MODE_IDLE, PADDY_MODE_HEATING, PADDY_MODE_PRINTING, PADDY_MODE_PAUSED,
               PADDY_MODE_DONE, PADDY_MODE_LOWFIL, PADDY_MODE_RUNOUT, PADDY_MODE_FAILED } paddy_mode_t;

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
    PADDY_SHOW_NO_WIFI,        /* Connecting to Wi-Fi (this screen's own Wi-Fi is not up yet) */
    PADDY_SHOW_SERVER_OFFLINE, /* Can't connect (Wi-Fi is up, the server does not answer) */
    PADDY_SHOW_WRONG_CODE,     /* Wrong access code */
    PADDY_SHOW_PRINTER_OFFLINE,/* Printer offline */
    PADDY_SHOW_ENTER_PIN       /* Enter your PIN */
} paddy_show_t;

/* Priority: 401 first (the server answered, so nothing else is known), then
 * server unreachable, then wrong access code, then printer offline. */
paddy_show_t paddy_select_show(paddy_link_t link, const paddy_state_t *st);

/* Headline and second line for an offline screen. Returns false for NORMAL. */
/* The start-up screen is one screen with one line that changes (Starting, Joining Wi-Fi, Reaching your printer) for this long; only then a failure
 * message appears (what went wrong, what to do). After the app has been up, losing the link shows a small Reconnecting banner, never a new screen. */
#define PADDY_START_NO_WIFI_MS 60000
#define PADDY_START_SERVER_MS 30000
bool paddy_offline_text(paddy_show_t show, const paddy_state_t *st, int64_t now_unix,
                        char *head, size_t head_n, char *sub, size_t sub_n);

/* ---------- AI Watch: the calm "Watching" chip and its last verdict ---------- */

typedef enum { PADDY_WATCH_CALM, PADDY_WATCH_WARN, PADDY_WATCH_FAIL } paddy_watch_level_t;
typedef struct {
    bool shown;
    paddy_watch_level_t level;
    char text[64]; /* "Watching, looks fine", "Check the print", "Looks like it is failing" */
    char sub[160]; /* the reason (or the problem in words), then how long ago; "first look soon" before the first verdict */
} paddy_watch_chip_t;

/* Two text cells of the 2 by 2 instruction grid, in the shared words (help/printscreen.json): the AI Watch line and the filament in use. */
typedef struct { char t[64], s[100]; int level; /* 0 calm, 1 amber, 2 red, 3 gray */ bool shown; } paddy_cell_t;
/* The AI Watch status line: "AI Watch looks fine / Checked 2 min ago", or the confirmed finding in amber or red words. */
void paddy_ai_cell(const paddy_state_t *s, paddy_mode_t mode, int64_t now_unix, paddy_cell_t *c);
/* An AI Watch notice for the top right cell: the AI cannot be reached, or it cannot see well (camera) or needs light. shown is false when there is none. */
void paddy_ai_notice(const paddy_state_t *s, paddy_cell_t *c);
/* The filament in use: from the active spool ("ABS in slot 4"), the external spool, else the job's own list; material is the job's (may be empty). */
void paddy_fil_cell(const paddy_state_t *s, const char *job_material, paddy_cell_t *c);
/* Same wording as the web app (watch.js wChip). Shown while a print is on or just ended, and only when AI Watch is on. */
void paddy_watch_chip(const paddy_state_t *s, paddy_mode_t mode, int64_t now_unix, paddy_watch_chip_t *c);
/* ---------- GET /api/health: the Health page, one row per check ---------- */
#define PADDY_HEALTH_MAX 14
typedef struct { char id[20], group[12], name[28], status[8], title[90], sub[130], action[12]; } paddy_hrow_t;
typedef struct { bool loaded; char status[8]; int count; paddy_hrow_t rows[PADDY_HEALTH_MAX]; } paddy_health_t;
bool paddy_health_parse(const char *json, size_t len, paddy_health_t *out);
/* The rows worst first (bad, warn, ok, gray), the order the Tab5 shows them in: the order[] indexes into rows. */
void paddy_health_order(const paddy_health_t *h, int order[PADDY_HEALTH_MAX]);

/* ---------- the print card: what the top card, the instruction panel and the AI icon say, from one place ---------- */
typedef enum { PADDY_PC_OK, PADDY_PC_WARN, PADDY_PC_ERROR } paddy_pc_level_t;
typedef enum { PADDY_AI_HIDDEN, PADDY_AI_WATCHING, PADDY_AI_CHECKING, PADDY_AI_POSSIBLE, PADDY_AI_FAILING, PADDY_AI_UNREACHABLE } paddy_ai_t;
typedef struct {
    paddy_pc_level_t level;
    paddy_ai_t ai;
    char status[28];            /* PRINTING, WARMING UP, COOLING DOWN, PAUSED, FINISHED, FAILED, CHECK PRINT, PRINT FAILING, FILAMENT RUNOUT */
    bool issue;                 /* line1 and line2 are the issue (WARN and ERROR), not the title and the part */
    char line1[100], line2[100]; /* the issue; empty when the title and the part show */
    char s1t[64], s1s[100];     /* instruction slot 1 (title, subtitle); empty when there is none */
    char s2t[48], s2s[64];      /* slot 2, the safety line, shown while the nozzle or the bed is above 45 */
    char ai_what[40];           /* what the AI saw ("spaghetti"), when the card is the AI's; empty for any other issue */
} paddy_pcard_t;

/* ---------- the clock screen saver ---------- */
typedef enum { PADDY_SV_READY, PADDY_SV_PRINTING, PADDY_SV_WARMING, PADDY_SV_COOLING, PADDY_SV_PAUSED, PADDY_SV_DONE, PADDY_SV_FAILED } paddy_sv_kind_t;
typedef struct {
    paddy_sv_kind_t kind;
    paddy_pc_level_t level;     /* an alert tints the screen and pulses an icon */
    char status[28];            /* READY, PRINTING, WARMING UP, COOLING DOWN, PAUSED, DONE, FAILED, CHECK PRINT, ... */
    bool time;                  /* the time left is shown, large */
    char line1[80], line2[80];  /* "Finished 12 min ago" / "Ready by 11:06 PM · 25%" / "Part ready to remove" / "Plate cooling 41°" */
    char alert[80];             /* "Possible spaghetti · tap to look" on a warning or an error; empty otherwise */
    bool bar;                   /* a thin progress bar: the print, or while warming the heater being waited for */
    int pct;
} paddy_saver_t;
/* rem_min: the minutes left (0 unknown). The caller shows the time left in its own large font when time is true. */
void paddy_saver_card(const paddy_state_t *s, const paddy_view_t *v, const paddy_pcard_t *pc, int64_t now_unix, int rem_min, int tz_min, bool clock24, int units, paddy_saver_t *out);
/* The lines of the AI detail sheet (what it said last, how sure, when, how often, which AI); a line is empty when it is not known. */
/* The evidence lines of the AI sheet: what kind of finding the look was, how many looks agree, how many pictures were compared, and whether AI Watch lit the chamber. */
void paddy_ai_evidence(const paddy_state_t *s, char out[4][100]);
void paddy_ai_lines(const paddy_state_t *s, int64_t now_unix, char out[5][100]);
/* now_unix: for "2 min ago". The title and the part come from paddy_pinfo_card. */
void paddy_printcard(const paddy_state_t *s, const paddy_view_t *v, int64_t now_unix, paddy_pcard_t *out);
/* The same, with the temperatures in the screen's units. */
void paddy_printcard_u(const paddy_state_t *s, const paddy_view_t *v, int64_t now_unix, int units, paddy_pcard_t *out);

/* One state event: which tone to play when AI Watch raised a new alert (PADDY_TONE_WARNING or PADDY_TONE_FAILED), else PADDY_TONE_NONE.
 * *last_alert holds the alert time already seen; the first state after a start only records it, so a reconnect is quiet. */
int paddy_watch_tone(const paddy_state_t *s, int64_t *last_alert, bool *primed);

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

/* The first four are the original tones (done, low filament, a refused command, a tap). The rest are one per printer
 * or screen event, in the same order and with the same notes as web/tones.js. */
typedef enum {
    PADDY_TONE_NONE, PADDY_TONE_SUCCESS, PADDY_TONE_WARNING, PADDY_TONE_ERROR, PADDY_TONE_TAP,
    PADDY_TONE_STARTED, PADDY_TONE_PAUSED, PADDY_TONE_FAILED, PADDY_TONE_RUNOUT, PADDY_TONE_FIRSTLAYER, PADDY_TONE_NEARLY,
    PADDY_TONE_COOLED, PADDY_TONE_OFFLINE, PADDY_TONE_ONLINE, PADDY_TONE_DOOR, PADDY_TONE_ASK, PADDY_TONE_PAIROK,
    PADDY_TONE_PAIRNO, PADDY_TONE_SIGNIN, PADDY_TONE_UPDATE,
    PADDY_TONE_COUNT
} paddy_tone_t;
/* The name the web app uses for the tone ("success", "runout", ...), or "" for NONE. */
const char *paddy_tone_name(paddy_tone_t t);
/* The tones that still play in quiet hours: a refused command, a failed print, a runout, an open door. */
bool paddy_tone_is_error(paddy_tone_t t);
/* Volume setting: 1 Low, 2 Medium (default), 3 High; anything else is Medium. Percent of the normal loudness. */
int paddy_volume_clamp(int level);
int paddy_volume_pct(int level);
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
    bool first_sent, near_sent, cool_wait; /* milestones of the current print, as in web/tones.js */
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


/* ======================================================================================================
 * Added with the web app's later batches (TAB5.md): session role, units, clock, quiet hours, idle screen,
 * history and maintenance, activity, plate cooling, move and extrude, and the alert prompt.
 * ====================================================================================================== */

/* ---------- GET /api/session ---------- */

typedef struct { bool authed, open, view; } paddy_session_t;
/* {"authed":true,"open":false,"role":"view"}. A missing role means full control, as on the server. */
bool paddy_session_parse(const char *body, size_t len, paddy_session_t *out);

/* ---------- units and the clock ---------- */

enum { PADDY_UNITS_C = 0, PADDY_UNITS_F = 1 };
/* "215" for Celsius, "419" for Fahrenheit (the caller adds the degree sign). */
int paddy_temp_value(double celsius, int units);
void paddy_temp_text(char *out, size_t n, double celsius, int units); /* always with its unit: "72" degree sign "C" or "162" degree sign "F" */

/* The Tab5 only knows the server's clock in UTC, so the person sets a UTC offset (minutes) in Settings. */
void paddy_local_hm(int64_t unix_s, int tz_min, int *hour, int *minute);
/* "7:05 PM" or "19:05". Empty when unix_s is 0 (the clock is not known yet). */
void paddy_clock_text(char *out, size_t n, int64_t unix_s, int tz_min, bool clock24);
/* The big clock: "7:05" with ampm "PM", or "19:05" with ampm "". */
void paddy_clock_big(char *out, size_t n, char ampm[3], int64_t unix_s, int tz_min, bool clock24);
/* Minutes left, scaled by the learned ratio only when /api/history has 3 or more samples. */
int paddy_minutes_left(int minutes, double ratio, int samples);
/* "Done at 7:05 PM", or empty when there is nothing left or the clock is unknown. */
void paddy_done_at(char *out, size_t n, int64_t now_unix, int minutes_left, int tz_min, bool clock24);
/* "5 min", "1 h 5 m" as the web app writes remaining time. */
void paddy_dur_text(char *out, size_t n, int minutes);
/* Parses "2026-12-05T01:02:03.456-05:00" or "...Z". 0 if it does not parse. */
int64_t paddy_rfc3339(const char *s);

/* ---------- quiet hours (only error tones in the window) ---------- */

typedef struct { bool on; int from, to; } paddy_quiet_t; /* hours 0..23 */
bool paddy_quiet_active(const paddy_quiet_t *q, int64_t now_unix, int tz_min); /* false when the clock is unknown */
/* The Sounds rule, then the quiet window: inside it only Error plays. */
bool paddy_sound_allowed_quiet(int mode, paddy_tone_t t, bool quiet_now);

/* ---------- idle screen ---------- */

#define PADDY_IDLE_DIM_PCT 12 /* the Medium dim level */
/* 0 (never), 1, 2, 5, 10, 15 or 30 minutes; anything else becomes 5, the web app's default. */
int paddy_idle_clamp(int minutes);
/* The delay the saver really waits: the setting, but while a print runs or warms up never under 10 minutes since the last touch. */
int paddy_saver_delay_min(int idle_min, bool print_busy);
typedef enum { PADDY_SCREEN_FULL, PADDY_SCREEN_DIM, PADDY_SCREEN_OFF } paddy_screen_t;
typedef struct { bool saver; paddy_screen_t stage; } paddy_idle_t;
/* Called every few seconds with the time since the last touch. blocked: the camera, a sheet, a sign-in or
 * offline screen. Returns true on the call that turns the saver on. */
bool paddy_idle_tick(paddy_idle_t *s, int idle_min, uint32_t inactive_ms, bool blocked);
/* A touch landed. Returns true when it only woke the screen, so the caller must not press a button with it. */
bool paddy_idle_touch(paddy_idle_t *s);

/* ---------- screen saver stages, the roaming clock, and burn-in care ----------
 * The Tab5 panel is an IPS LCD, so the danger is image retention (a faint ghost of something left on screen for
 * hours), not true OLED burn-in. The same cure works: never leave the same picture lit. Stage 1 is the full screen.
 * After the idle delay comes stage 2, a dim saver with a clock that hops to a new spot every 30 to 60 seconds. After
 * the screen-off delay (counted from the start of the saver) comes stage 3, the backlight off. web/saver.js has
 * the same functions, and the tests check both give the same answers. */
/* Minutes after the saver starts before the screen turns off: 0 (never), 10, 30 or 60; anything else becomes 30. */
int paddy_off_clamp(int minutes);
/* Dim level of the saver's backlight: 1 Low (5%), 2 Medium (12%, default), 3 High (25%); anything else is Medium. */
int paddy_dim_clamp(int level);
int paddy_dim_pct(int level);
/* Which stage the screen should be in. blocked (camera, a sheet, a sign-in or an offline screen) means FULL. keep_dim (a
 * print is running or an alert is waiting) means the screen never goes past DIM, though the clock still roams. */
paddy_screen_t paddy_idle_stage(int idle_min, int off_min, uint32_t inactive_ms, bool blocked, bool keep_dim);
/* The saver starts after the idle delay in every state: a dialog up, a done or failed card, the offline screen, the
 * alert prompt. Only the live camera while a print runs holds it off (a person is watching the print). */
bool paddy_saver_blocked(bool camera_open, bool print_running);
/* More that holds the saver off: a sheet, a dialog or the keyboard open, help open, or any alert (warning, error, AI, Health, a notice) active. */
bool paddy_saver_held(bool camera_open, bool print_running, bool overlay_open, bool help_open, bool alert_active);

/* ---------- timed dialogs ----------
 * A dialog that does not need an answer closes itself after a quiet spell, and shows a thin shrinking bar. The spell
 * counts from the dialog opening or the last touch, whichever is later (the caller passes that as quiet_ms).
 * Toast 6 s, the "Want alerts?" prompt 60 s, the done card 60 s, a stop or confirm sheet 30 s. The plate-clear
 * question, a failed card and a runout need an answer or a person, so they never time out (the saver may still dim
 * over them and a touch wakes it). web/saver.js has the same table. */
typedef enum { PADDY_DLG_NONE, PADDY_DLG_TOAST, PADDY_DLG_ALERT, PADDY_DLG_DONE, PADDY_DLG_SHEET } paddy_dlg_t;
int paddy_dialog_timeout_s(paddy_dlg_t kind);               /* 0 = never closes by itself */
int paddy_dialog_left_s(paddy_dlg_t kind, uint32_t quiet_ms); /* whole seconds left, rounded up; -1 if it never closes */
int paddy_dialog_pct(paddy_dlg_t kind, uint32_t quiet_ms);   /* 100 down to 0, for the bar; 0 if it never closes */
/* Where the roaming block (box_w by box_h) goes on hop number n (0, 1, 2, ...): always fully on the screen with a
 * margin, two hops in a row are in different halves of the screen, so far apart. Same numbers in web/saver.js. */
void paddy_saver_spot(uint32_t n, int box_w, int box_h, int scr_w, int scr_h, int *x, int *y);
/* How long hop n lasts, 30000 to 60000 ms. */
uint32_t paddy_saver_hop_ms(uint32_t n);

/* ---------- GET /api/history ---------- */

#define PADDY_HIST_PRINTS 8
#define PADDY_MAINT_MAX 6
typedef struct {
    char name[48];
    int seconds;
    char result[10]; /* done, failed, stopped */
    int64_t end;     /* unix seconds */
} paddy_print_t;
typedef struct {
    char id[12];
    char name[40];
    double hours, since;
    bool due, soon;
} paddy_maint_t;
typedef struct {
    bool loaded;
    double ratio; /* 1 until 3 prints are known */
    int samples;
    double total_hours;
    int total_prints, done, failed, success_pct;
    int week_prints, month_prints;   /* prints that ended in the last 7 and 30 days */
    double week_hours, month_hours;
    paddy_print_t prints[PADDY_HIST_PRINTS]; /* newest first */
    int print_count;
    paddy_maint_t maint[PADDY_MAINT_MAX];
    int maint_count;
} paddy_hist_t;
bool paddy_hist_parse(const char *json, size_t len, paddy_hist_t *out);
void paddy_hours_text(char *out, size_t n, double hours); /* "3.5 h" below 10, else "42 h" */
int paddy_maint_pct(const paddy_maint_t *m);              /* 0..100 */
void paddy_maint_line(const paddy_maint_t *m, char *out, size_t n); /* "Due now" or "58 print hours left" */

/* ---------- GET /api/audit ---------- */

#define PADDY_AUDIT_MAX 10
typedef struct { char who[28]; char what[80]; int64_t at; } paddy_audit_t;
/* Newest first, as the server sends it. Returns how many were kept, -1 when the text is not a list. */
int paddy_audit_parse(const char *json, size_t len, paddy_audit_t *out, int max);

/* ---------- people (alerts) ---------- */

#define PADDY_PEOPLE_MAX 8
typedef struct { char id[40]; char name[28]; int methods; bool always; } paddy_person_t;
int paddy_people_parse(const char *json, size_t len, paddy_person_t *out, int max); /* -1 when not a list */
bool paddy_person_parse(const char *json, size_t len, paddy_person_t *out);          /* one person object */
/* POST /api/people/create answers {"person":{...},"method":{"type":"ntfy","target":"https://..."}|null}. */
typedef struct { paddy_person_t person; bool has_method; char type[10]; char target[120]; } paddy_created_t;
bool paddy_created_parse(const char *json, size_t len, paddy_created_t *out);
/* Splits an ntfy address into host and topic for display. */
void paddy_ntfy_split(const char *url, char *host, size_t hn, char *topic, size_t tn);

/* ---------- photos (GET /api/snapshots) ---------- */

#define PADDY_SNAP_MAX 6
typedef struct { char name[72]; char label[12]; char job[48]; char when[20]; } paddy_snap_t;
/* Newest first, as the server sends it; keeps the first max. -1 when the text is not a list. */
int paddy_snaps_parse(const char *json, size_t len, paddy_snap_t *out, int max);
/* "20261205-051121" is the server's local time. With the person's UTC offset (the same zone as the server) it
 * becomes unix seconds. 0 when it does not parse. */
int64_t paddy_snap_unix(const char *when, int tz_min);
/* "Benchy hull finished", "Gear ran out of filament", "Print failed" (the web app's words). */
void paddy_snap_title(const paddy_snap_t *s, char *out, size_t n);
/* "/api/snapshots/get?name=..." for one photo. */
void paddy_snap_path(const char *name, char *out, size_t n);

/* ---------- more request bodies ---------- */

void paddy_body_maint(char *out, size_t n, const char *id);
void paddy_body_subscribe(char *out, size_t n, const char *id, const char *pin, bool always, bool milestones);
/* type: "ntfy" or "" for no phone alerts yet */
void paddy_body_create(char *out, size_t n, const char *name, const char *pin, const char *type);
void paddy_body_method(char *out, size_t n, const char *id, const char *pin, const char *type);
/* Server error text ("That PIN is not right.") without the trailing line break, truncated to fit. */
void paddy_trim_text(const char *in, char *out, size_t n);

/* ---------- Move and extrude ---------- */

enum { PADDY_STEP_1 = 1, PADDY_STEP_10 = 10, PADDY_STEP_50 = 50 };
int paddy_step_clamp(int mm); /* 1, 10 or 50; anything else becomes 10 */
/* The server moves the printer only when it is idle (or just finished). */
bool paddy_move_allowed(bool link_live, paddy_mode_t mode);
/* Moving the bed or nozzle down toward the plate asks first (as the web app: Z minus). */
bool paddy_jog_needs_confirm(char axis, int mm);
int paddy_extrude_mm(int step); /* the extrude step is never more than 50 */
const char *paddy_move_hint(bool link_live, paddy_mode_t mode); /* why it is disabled, or "" */

/* ---------- plate cooling ---------- */

#define PADDY_COOL_SAFE_C 40 /* safe to touch at or below this (web/tones.js SAFE_TOUCH_C; tools/parity.py checks) */
#define PADDY_COOL_MAX 12
typedef struct {
    int64_t t_ms[PADDY_COOL_MAX];
    double bed[PADDY_COOL_MAX];
    int n;
    bool cooled;
} paddy_cool_t;
void paddy_cool_init(paddy_cool_t *c);
/* One state event. mode from paddy_view_derive. Samples at most every 15 s while the plate is above 35 degrees. */
void paddy_cool_feed(paddy_cool_t *c, paddy_mode_t mode, double bed_now, int64_t now_ms);
/* "Plate cooling: about 12 min until it is safe to take off", "The plate is cool. Ready to take off.", or "". */
void paddy_cool_text(const paddy_cool_t *c, paddy_mode_t mode, double bed_now, int units, char *out, size_t n);

/* ---------- heating up: "Heating the bed 50° of 60°" with a bar, then "Bed ready, 60°" ---------- */

enum { PADDY_HEAT_BED, PADDY_HEAT_NOZZLE, PADDY_HEAT_N };
typedef enum { PADDY_HEAT_NONE, PADDY_HEAT_WARMING, PADDY_HEAT_READY, PADDY_HEAT_HOT, PADDY_HEAT_COOLED } paddy_heat_state_t;
/* The one rule for anything that tells a person to reach into the printer (clear the plate, remove the part, is the plate clear). Three bands by the
 * worse of the bed and the nozzle, in degrees C: Cool under 40 (reach-in instructions allowed), Warm 40 to 45 (only "wait for the plate to cool"),
 * Hot over 45 (the red "Do not touch inside"). A missing reading (0) or an offline printer counts as Hot. The band keeps 1 degree of hysteresis at
 * each edge so lines do not flicker: pass the band the screens showed last time as prev. */
typedef enum { PADDY_TOUCH_COOL, PADDY_TOUCH_WARM, PADDY_TOUCH_HOT } paddy_touch_t;
paddy_touch_t paddy_touch_band(paddy_touch_t prev, bool online, double bed, double nozzle);
bool paddy_safe_touch(bool online, double bed, double nozzle); /* the same with no history: Cool only */
#define PADDY_HEAT_HOT_C 45  /* above this and not heating: hot */
#define PADDY_HEAT_COOL_C 40 /* back under this after hot: cool ("Bed cool" for PADDY_HEAT_READY_MS) */
#define PADDY_HEAT_READY_MS 5000 /* how long "ready" stays on screen */
#define PADDY_HEAT_REPORTS 2     /* the reading must hold at or above the target for this many reports in a row (the printer overshoots and dips by a degree) */
#define PADDY_HEAT_START 3       /* below the target by more than this starts a new "heating" (keeps a wobbling heater from repeating the tone) */
typedef struct {
    paddy_heat_state_t st[PADDY_HEAT_N];
    int64_t until[PADDY_HEAT_N];
    int shown_target[PADDY_HEAT_N];
    int hold[PADDY_HEAT_N];          /* consecutive reports at or above the target */
    int seen_target[PADDY_HEAT_N];   /* the target as last seen: a change re-arms the tone */
    int toned_target[PADDY_HEAT_N];  /* the target the tone already played for */
} paddy_heat_t;
void paddy_heat_init(paddy_heat_t *h);
/* One state event. Only an idle printer shows this (a print has its own screens). Returns true once when a heater that was
 * heating just reached its target: the caller plays the success tone. "Ready" is not shown for a heater that was already hot. */
bool paddy_heat_feed(paddy_heat_t *h, paddy_mode_t mode, double bed_now, double bed_target, double nozzle_now, double nozzle_target, int64_t now_ms);
paddy_heat_state_t paddy_heat_state(const paddy_heat_t *h, int which);
/* "Heating the bed 50° of 60°", "Bed ready, 60°", "Bed hot, 50°", "Bed cool", or "" (which is PADDY_HEAT_BED or PADDY_HEAT_NOZZLE). */
void paddy_heat_text(const paddy_heat_t *h, int which, double now, double target, int units, char *out, size_t n);
/* The bar: current over target, 0..100. */
int paddy_heat_pct(double now, double target);

/* ---------- the safety bar: can you touch it, can you open the door? ---------- */

#define PADDY_SAFE_CHAMBER_C 40 /* above this (with a chamber sensor) it is only warm; the nozzle and bed use paddy_touch_band (40 and 45) */
typedef enum { PADDY_SAFE_NONE, PADDY_SAFE_HOT_INSIDE, PADDY_SAFE_TOO_HOT, PADDY_SAFE_WARM, PADDY_SAFE_OK } paddy_safety_t;
typedef struct {
    paddy_safety_t level;
    char head[24]; /* "Hot inside", "Too hot to touch", "Warm", "Safe to touch" */
    char line[64]; /* "Keep door closed", "Wait about 15 min", "Careful, still warm", "Door can be opened" */
    int wait_min;  /* the estimate, rounded to 5, or -1 when it cannot be said yet */
} paddy_safety_info_t;
/* Minutes until the plate reaches goal_c, from the cooling samples, rounded to 5; -1 when there is not enough to say. */
int paddy_cool_minutes_to(const paddy_cool_t *c, double bed_now, double goal_c);
void paddy_safety(const paddy_state_t *s, paddy_mode_t mode, const paddy_cool_t *cool, paddy_safety_info_t *o);

/* ---------- the alert prompt ("Want alerts about this print?") ---------- */

typedef enum {
    PADDY_AL_CLOSED, PADDY_AL_ASK, PADDY_AL_PICK, PADDY_AL_PIN, PADDY_AL_NAME, PADDY_AL_NEWPIN,
    PADDY_AL_METHOD, PADDY_AL_MADE
} paddy_al_step_t;
/* What the screen asks the network task to do. */
typedef enum { PADDY_AL_OP_NONE, PADDY_AL_OP_PEOPLE, PADDY_AL_OP_SUBSCRIBE, PADDY_AL_OP_CREATE, PADDY_AL_OP_METHOD,
               PADDY_AL_OP_DISMISS } paddy_al_op_t;
#define PADDY_AL_ASK_WINDOW_S 600

typedef struct {
    paddy_al_step_t step;
    paddy_al_op_t pending;     /* a request is in flight */
    int person;                /* index into the people list, -1 for none */
    char pin[10];
    int pin_len;
    bool always, milestones, later; /* later: make the person without phone alerts */
    char name[28];
    char err[120];
    char topic_host[48], topic[80]; /* shown on the last step when a new ntfy topic was made */
    char who[28];                   /* the person set up, for the last step */
    char person_id[40];
    int64_t asked_print;       /* the print id that has been asked about already */
} paddy_al_t;

void paddy_al_init(paddy_al_t *a);
/* Should the prompt open now? Needs askAlerts, a print id under 10 minutes old on the server's clock, and a print
 * that has not been asked about yet. */
bool paddy_al_should_open(const paddy_al_t *a, const paddy_state_t *st, int64_t now_unix);
void paddy_al_open(paddy_al_t *a, const paddy_state_t *st);
/* The server cleared askAlerts (another screen answered): close the prompt if it is still on its first steps. */
bool paddy_al_should_close(const paddy_al_t *a, const paddy_state_t *st);
/* Transitions. Each returns the request to send, or NONE. */
paddy_al_op_t paddy_al_yes(paddy_al_t *a); /* "Yes, alert me": PICK, and asks for the people list */
void paddy_al_people_loaded(paddy_al_t *a, int count); /* nobody exists yet: straight to the name step */
paddy_al_op_t paddy_al_no(paddy_al_t *a);                    /* "No thanks": closes, asks the server to forget */
void paddy_al_choose(paddy_al_t *a, int person_index, const char *name, const char *id);
void paddy_al_someone_new(paddy_al_t *a);
void paddy_al_back(paddy_al_t *a);
void paddy_al_digit(paddy_al_t *a, int d);  /* up to 8 digits */
void paddy_al_delete(paddy_al_t *a);
bool paddy_al_pin_ok(const paddy_al_t *a);  /* 4 to 8 digits */
bool paddy_al_name_set(paddy_al_t *a, const char *name); /* trims; 1 to 24 characters; false and err otherwise */
/* "Alert me" on the PIN step, or "Create" on the new-PIN step. Returns the request to make. */
paddy_al_op_t paddy_al_go(paddy_al_t *a);
/* The body for the pending request. */
void paddy_al_body(const paddy_al_t *a, char *out, size_t n);
/* The answer to the pending request. Returns a follow-up request (create is followed by subscribe), or NONE. */
paddy_al_op_t paddy_al_result(paddy_al_t *a, int http_status, const char *body, size_t len, char *toast, size_t toast_n);
/* The text for a wrong PIN and friends. 403 is a wrong person PIN (not a sign-in problem). */
const char *paddy_al_status_text(int http_status, const char *body, char *out, size_t n);


/* ======================================================================================================
 * The features that were planned for the Tab5 and are built now (parity.json): the printer and server screen,
 * costs and timelapse settings, the queue and its plate-clear question, the print library with a start sheet
 * and its check, skipping objects, timelapse recordings, approving other screens, and testing or removing
 * people. Each has its request, the parser for the answer, and the small rules the screens need. No sockets.
 * ====================================================================================================== */

/* ---------- which request is which (the number goes through paddy_ui's fetch and post callbacks) ---------- */
enum {
    PADDY_API_SERVER = 20, PADDY_API_COSTS_GET, PADDY_API_COSTS_SET,
    PADDY_API_QUEUE, PADDY_API_QADD, PADDY_API_QREMOVE, PADDY_API_QSTART, PADDY_API_QDISMISS,
    PADDY_API_LIBRARY, PADDY_API_LIBDELETE, PADDY_API_PFILES, PADDY_API_CHECK, PADDY_API_START,
    PADDY_API_OBJECTS, PADDY_API_SKIP, PADDY_API_TLIST, PADDY_API_TDELETE,
    PADDY_API_PENDING, PADDY_API_APPROVE, PADDY_API_DENY, PADDY_API_DEVICES, PADDY_API_ROLE, PADDY_API_DEVDEL,
    PADDY_API_PTEST, PADDY_API_PREMOVE, PADDY_API_PSTART, PADDY_API_SITES,
    PADDY_API_TVLIST, PADDY_API_TVSYNC, PADDY_API_TVDEL, PADDY_API_PRINTINFO, PADDY_API_PRINTERS, PADDY_API_HEALTH, PADDY_API_ALTEST, PADDY_API_LAST
};
/* The HTTP method ("GET", "POST" or "DELETE") and path for a request. arg is added to the path for the ones that take
 * one (a screen to remove). false for a number that is not one of the above. */
bool paddy_api_route(int what, const char *arg, const char **method, char *path, size_t path_n);

/* ---------- Print tips: material-aware advice (help/materials.json, made into paddy_materials.h by tools/genmaterials.py) ---------- */
/* The rule is the same as help/materials.go and web/tips.js; tab5/tests/materials.txt and materials_all.txt test all three. */
enum { PADDY_TIP_DOOR_UNSPEC, PADDY_TIP_DOOR_OPEN, PADDY_TIP_DOOR_CRACK, PADDY_TIP_DOOR_CLOSED, PADDY_TIP_DOOR_OFF, PADDY_TIP_DOOR_SHUT_OK };
typedef struct {
    int mat;                 /* index into the table, -1 for none */
    const char *key, *name;  /* "pla", "PLA" */
    const char *headline;    /* "PLA: crack the door open" */
    const char *details[3];  /* 2 or 3 short lines, "" for none */
    const char *plate, *nozzle, *dry, *ams; /* one sentence each, "" when Bambu Lab's pages do not say */
    int door;                /* PADDY_TIP_DOOR_*, before the bed temperature is taken into account */
    int bed_over;            /* the door advice depends on the bed: see paddy_tip_door_at. 0 when it does not */
    bool vent;               /* print with fresh air */
} paddy_tip_t;
/* The advice for one filament type string ("PLA", "PETG-CF", "TPU 95A") on a printer model key (P1S, A1M, ...; anything else gets the default). false for no match. */
bool paddy_tip_resolve(const char *type, const char *model, paddy_tip_t *out);
/* The most demanding of several types (closed door first, then fresh air, then the table order). false when none is known. */
bool paddy_tip_pick(const char *const *types, int n, const char *model, paddy_tip_t *out);

/* The door and air tips of the running print, kept steady. They come from the JOB's filament list (the plate's types), else from the filament in
 * use; every type seen during the job counts, so a multi-color job passing through "no active tray" or through ABS keeps one tip. A job that
 * mixes enclosure filaments (ABS, ASA, PC, PA, PET-CF) with open-door ones gets the enclosure tip for the whole print. A tip that is showing
 * stays at least 60 seconds, and it never goes away because the filament in use is momentarily unknown. A job with ABS, ASA, PC or PA also
 * gets the ventilation tip. up to two slots: 0 the door tip, 1 the ventilation tip. */
typedef struct {
    char job[96];
    int kind; /* 0 none, 1 door open a little (PLA, PETG), 2 door closed (ABS, ASA, PC, PA, PET-CF) */
    char mat[16];
    bool vent;
    char vmat[16];
    int64_t at; /* when the shown tip was last set */
    bool seen_warm, seen_cool, seen_vent;
    char warm_mat[16], cool_mat[16], vent_mat[16];
} paddy_tipmem_t;
void paddy_tipmem_update(paddy_tipmem_t *m, const char *job, const char *const *types, int n, const char *active, int64_t now_s);
/* Fills slot 0 and 1 (title and subtitle); returns how many slots have a tip. */
int paddy_tipmem_slots(const paddy_tipmem_t *m, char t[2][64], char s[2][100]);
/* The door advice for a bed target in C (0 or less: not known). Over bed_over a closed door opens a crack; at or under it crack and open become SHUT_OK. */
int paddy_tip_door_at(const paddy_tip_t *t, double bed_c);
/* The text of the tip chip on the printing screen: "Door: crack open", "Keep door closed, ventilate". Never empty. */
void paddy_tip_chip_text(const paddy_tip_t *t, double bed_c, char *out, size_t n);
/* The index of a material key ("pla") in the table, -1 when there is none. */
int paddy_tip_key_index(const char *key);
/* The body for POST /api/settings: {"printTips":true,"tipsHidden":["abs","pla"]} (the mask is bit i for material i). */
void paddy_body_tips(char *out, size_t n, bool on, uint16_t hidden_mask);
/* The sheet text, one thing per line: the detail lines, then plate, nozzle, drying and AMS notes, the ones that exist. Returns the number of lines. */
int paddy_tip_lines(const paddy_tip_t *t, const char **out, int max);

/* ---------- GET /api/server ---------- */
typedef struct { bool loaded; char version[24]; int uptime; char url[64]; bool https; int devices; } paddy_server_t;
bool paddy_server_parse(const char *json, size_t len, paddy_server_t *out);
/* "5 min", "3 h 20 min", "2 days" */
void paddy_uptime_text(char *out, size_t n, int seconds);

/* ---------- GET and POST /api/settings ---------- */
typedef struct { bool loaded; double price_kg, kwh, watts; char currency[6]; bool timelapse; bool light_off; int light_min; } paddy_costs_t; /* light_off: the server turns the light off after light_min idle minutes */
bool paddy_costs_parse(const char *json, size_t len, paddy_costs_t *out);
void paddy_body_costs(char *out, size_t n, const paddy_costs_t *c);
/* One step of a stepper: field 0 filament price per kg (step 1), 1 power price per kWh (0.01), 2 watts (10). Never below 0. */
void paddy_costs_step(paddy_costs_t *c, int field, int dir);
/* "$0.46", or "Off" for 0 */
void paddy_money_text(char *out, size_t n, const char *currency, double v);

/* ---------- the file name shown to people ---------- */
void paddy_print_name(const char *raw, const char *title, char *out, size_t n); /* the name to show for a print; see names.txt */
/* Text from a model's metadata made fit to show: HTML entities decoded (even twice), tags dropped, spaces collapsed. out may be in. */
void paddy_html_text(const char *in, char *out, size_t n);
void paddy_title_text(const char *file, char *out, size_t n); /* "Benchy.gcode.3mf" -> "Benchy" */

/* ---------- GET /api/queue ---------- */
#define PADDY_QUEUE_MAX 8
typedef struct { char id[16]; char name[64]; char by[24]; int64_t start_at; } paddy_qitem_t;
typedef struct { bool loaded, awaiting_clear, printer_free; paddy_qitem_t items[PADDY_QUEUE_MAX]; int count, total; } paddy_queue_t;
bool paddy_queue_parse(const char *json, size_t len, paddy_queue_t *out);
void paddy_body_id(char *out, size_t n, const char *id);                  /* {"id":"..."} */
void paddy_body_qstart(char *out, size_t n, const char *id, bool force);  /* {"id":"...","force":false} */
/* Should "Is the plate clear?" be asked now: the server says a print ended with files waiting, nobody has said "not yet" for
 * this question, the screen is not view only, and the printer is idle or done or failed. */
/* The plate question is asked only while the printer is online and free (idle, done or failed). The "holds" form
 * ignores "not yet": an open question closes itself the moment it stops holding. */
bool paddy_plate_question(const paddy_queue_t *q, bool dismissed, bool view_only, paddy_mode_t mode, bool online);
bool paddy_plate_question_holds(const paddy_queue_t *q, bool view_only, paddy_mode_t mode, bool online);
/* The first item without a schedule, or the first item; -1 when the queue is empty. */
int paddy_queue_next(const paddy_queue_t *q);

/* ---------- GET /api/library, GET /api/printer-files ---------- */
#define PADDY_LIB_MAX 12
#define PADDY_PLATES_MAX 4
#define PADDY_FIL_MAX 4
#define PADDY_PF_MAX 9
typedef struct { int id; char type[12]; char color[10]; double used_g; } paddy_fil_t;
typedef struct { int index, seconds; double grams; bool has_gcode; paddy_fil_t fil[PADDY_FIL_MAX]; int fil_count; } paddy_plate_t;
typedef struct { char name[64]; char error[72]; paddy_plate_t plates[PADDY_PLATES_MAX]; int plate_count; } paddy_file_t;
typedef struct { bool loaded; paddy_file_t files[PADDY_LIB_MAX]; int count, total; } paddy_library_t;
bool paddy_library_parse(const char *json, size_t len, paddy_library_t *out);
typedef struct { char name[64]; char path[80]; int64_t size; } paddy_pfile_t;
int paddy_pfiles_parse(const char *json, size_t len, paddy_pfile_t *out, int max); /* -1 when not a list */

/* {"presence":true,"presenceLevel":2} for POST /api/settings: "Wake when someone is near" and its sensitivity (1 Low, 2 Medium, 3 High). */
void paddy_body_presence(char *out, size_t n, bool on, int level);

/* {"autoBright":true,"darkFrom":19,"darkTo":7} for POST /api/settings: Auto brightness and the dark hours Auto uses when no camera works. An hour outside 0..23 becomes 19 (from) or 7 (to). */
void paddy_body_ambient(char *out, size_t n, bool auto_bright, int dark_from, int dark_to);

/* {"zone":"America/New_York"} for POST /api/settings: the time zone every screen shows ("" = automatic). */
void paddy_body_zone(char *out, size_t n, const char *zone);

/* About how many grams are left on a spool: remain percent of its full weight; -1 when either is unknown. */
int paddy_tray_grams(const paddy_tray_t *t);

/* GET /api/printers: the printers the server knows (today one). */
#define PADDY_PRINTERS_MAX 4
typedef struct { char id[16], name[32], model[16], tail[8], ip[24], firmware[24]; bool online, current; } paddy_printer_t;
typedef struct { bool loaded; paddy_printer_t items[PADDY_PRINTERS_MAX]; int count; } paddy_printers_t;
bool paddy_printers_parse(const char *json, size_t len, paddy_printers_t *out);

/* The model sites of GET /api/sites ({"sites":[{"name","url","note"}],"custom":bool}): the Find something to print screen. */
#define PADDY_SITE_MAX 12
typedef struct { char name[28]; char url[200]; char note[124]; } paddy_site_t;
int paddy_sites_parse(const char *json, size_t len, paddy_site_t *out, int max); /* how many, or -1 when it is not the answer */
/* "57 min · 21 g" or "2 h 54 m · 53 g · 2 plates" for a library card. ratio and samples as paddy_minutes_left. */
void paddy_file_line(const paddy_file_t *f, double ratio, int samples, char *out, size_t n);
/* "$0.46 filament, $0.02 power" for a plate, or "" when both prices are off. */
void paddy_cost_text(const paddy_costs_t *c, const paddy_plate_t *p, double ratio, int samples, char *out, size_t n);

/* ---------- starting a print: the choices, the request, and the check ---------- */
typedef struct {
    int file, plate;         /* indexes into the library; plate is the position in file->plates */
    bool use_ams;            /* false: the spool holder */
    int ams[PADDY_FIL_MAX];  /* slot (unit * 4 + slot) for each color, in slicer order */
    bool level, flow, vibration, timelapse;
} paddy_start_t;
/* Defaults for a file: bed leveling, flow and vibration calibration on, and each color matched to a slot that holds the
 * same material, else the next loaded slot (as the web app does). */
void paddy_start_init(paddy_start_t *s, int file, const paddy_library_t *lib, const paddy_state_t *st);
void paddy_start_automap(paddy_start_t *s, const paddy_library_t *lib, const paddy_state_t *st);
void paddy_body_check(char *out, size_t n, const paddy_start_t *s, const paddy_library_t *lib); /* POST /api/print/check */
void paddy_body_start(char *out, size_t n, const paddy_start_t *s, const paddy_library_t *lib, bool force); /* POST /api/print/start and /api/queue/add use the same body without force */
void paddy_body_pstart(char *out, size_t n, const char *path, bool use_ams, int slot); /* a file that is only on the printer */
typedef struct { bool ok; char problem[3][140]; int problems; char warning[3][140]; int warnings; } paddy_check_t;
bool paddy_check_parse(const char *json, size_t len, paddy_check_t *out);

/* ---------- GET /api/print/info: what the running print is ---------- */
#define PADDY_PINFO_FIL 4
typedef struct { char type[12], color[10], name[14]; } paddy_pfil_t;
typedef struct {
    bool loaded;
    char job[96], title[64], designer[40];
    paddy_pfil_t fil[PADDY_PINFO_FIL];
    int nfil, plate, layers;
    double grams;
    int plates, part_count;  /* plates in the file; parts on this plate */
    char parts[3][28];       /* names of up to three of them */
    double layer_mm, nozzle_mm;
    char tip_type[16], tip_from[40]; /* the material the door and air tips go by, and where that came from ("the job's temperatures"); empty when unknown */
    int job_nozzle_c, job_bed_c; /* the temperatures the print's own settings ask for, 0 when not known */
} paddy_pinfo_t;
bool paddy_pinfo_parse(const char *json, size_t len, paddy_pinfo_t *out);
/* The item details card of the print screen. title: the model's title (else the job name); part: "Part: Feeder cover · plate 2 of 5" (only what is known);
 * facts: "4 parts · 0.16 mm layers · 0.4 mm nozzle"; material: "PETG  ·  7 g" (the types in order, then the grams). Each may come back empty. */
void paddy_pinfo_card(const paddy_pinfo_t *p, const char *job, char *title, size_t tn, char *part, size_t pn, char *facts, size_t fn, char *material, size_t mn);

/* ---------- the nozzle and bed indicators: Heating, Hot, Cooling, Cool ---------- */
typedef enum { PADDY_TL_COOL, PADDY_TL_HEATING, PADDY_TL_HOT, PADDY_TL_COOLING } paddy_temp_label_t;
/* Heating: a target above where it is. Hot: at its target, or above 45 degrees. Cooling: no target and still above 40. Cool: under 40 with no target. */
paddy_temp_label_t paddy_temp_label(int now, int target);
const char *paddy_temp_label_text(paddy_temp_label_t l);
/* Which of the (up to four) AMS slots this print uses: the plate's filaments matched by material and color, and the spool in use. known is false
 * when the server told nothing about the print's filaments. */
void paddy_fil_used(const paddy_pinfo_t *p, const paddy_state_t *s, bool used[4], bool *known);

/* ---------- Preparing: the step the printer is on, and how far along ---------- */
typedef struct {
    const char *step; /* "Warming the build plate", "Checking the bed", "Cleaning the nozzle", "Warming the nozzle" */
    bool nozzle;      /* the nozzle is the heater being waited for */
    int now, target;  /* that heater, in degrees C (0 when there is no target) */
    int pct;          /* its progress, 0..100 */
    int minutes;      /* about how long until the print starts; 0 means now */
} paddy_prep_t;
void paddy_prep(const paddy_view_t *v, paddy_prep_t *out);

/* The one line of facts under the description: "Red PLA  ·  42 g  ·  Plate 1"; only what is known. */
void paddy_pinfo_facts(const paddy_pinfo_t *p, char *out, size_t n);

/* ---------- GET /api/print/objects, POST /api/print/skip ---------- */
#define PADDY_OBJ_MAX 24
typedef struct { int id; char name[28]; bool skipped, has_box; double box[4]; } paddy_obj_t;
typedef struct { bool loaded, found; char name[64]; int plate, image_w, image_h; paddy_obj_t objs[PADDY_OBJ_MAX]; int count; } paddy_objects_t;
bool paddy_objects_parse(const char *json, size_t len, paddy_objects_t *out);
void paddy_body_skip(char *out, size_t n, const int *ids, int count);
/* Skipping the last object that is still printing is refused by the server; the screen says so first. */
bool paddy_skip_would_stop_all(const paddy_objects_t *o, const bool *selected);

/* ---------- GET /api/timelapse ---------- */
#define PADDY_TL_MAX 6
typedef struct { char id[48]; char name[40]; char when[20]; int frames; bool live; } paddy_tl_t;
int paddy_tl_parse(const char *json, size_t len, paddy_tl_t *out, int max); /* -1 when not a list */

/* The printer's own timelapse videos, saved by the server: GET /api/timelapse/videos */
#define PADDY_TV_MAX 6
typedef struct { char name[64]; int size_kb; char when[40]; } paddy_tv_t;
typedef struct {
    int n;
    paddy_tv_t v[PADDY_TV_MAX];
    char state[12];     /* idle, ok, nosd, none, off, error, busy */
    char message[200];  /* the server's words about the last fetch */
    bool fetch;         /* automatic download is on */
} paddy_tvs_t;
bool paddy_tvs_parse(const char *json, size_t len, paddy_tvs_t *out);
void paddy_body_name(char *out, size_t n, const char *name); /* {"name":"..."} */

/* ---------- signed-in screens: GET /api/pair/pending, GET /api/devices ---------- */
#define PADDY_PEND_MAX 4
#define PADDY_DEV_MAX 8
typedef struct { char id[48]; char name[32]; char code[8]; char ip[24]; } paddy_pending_t;
typedef struct { char id[48]; char name[32]; bool view, current; int64_t last_seen; } paddy_dev_t;
int paddy_pending_parse(const char *json, size_t len, paddy_pending_t *out, int max);
int paddy_devices_parse(const char *json, size_t len, paddy_dev_t *out, int max);
void paddy_body_decide(char *out, size_t n, const char *id, bool view_only); /* approve or deny: {"id":"...","role":"control"|"view"} */
void paddy_body_role(char *out, size_t n, const char *id, bool view_only);
/* POST /api/people/test and /api/people/remove: {"id":"...","pin":"..."} */
void paddy_body_person_pin(char *out, size_t n, const char *id, const char *pin);


/* ---------- temperature icons and the filament chip (same rules as web/app.js) ---------- */

typedef enum { PADDY_TEMP_COLD, PADDY_TEMP_HEATING, PADDY_TEMP_AT, PADDY_TEMP_HOT } paddy_temp_state_t;
/* cold; heating (a target is set and not reached); at target (within 3 degrees); hot with no target (cooling down) */
paddy_temp_state_t paddy_temp_state(int now, int target);
/* the arrow beside a temperature: +1 heating (orange, up), -1 cooling down (blue, down), 0 steady (white) */
int paddy_temp_arrow(int now, int target);

/* What the print screen's filament chip shows for the spool in use. shown is false when there is nothing to say. */
typedef struct {
    bool shown, external;  /* external: no AMS, or the spool holder is in use: the printer does not report the amount */
    bool known, low, short_;
    int tray, slot, remain; /* slot is the position in the list, 0 based */
    char type[16], color[10];
    int need_g, left_g;     /* what the print needs and what is left (a 1 kg spool is assumed, as in the start check) */
    bool show_slot;         /* more than one slot, or not the first: say which */
} paddy_chip_t;
void paddy_chip(const paddy_state_t *s, double plate_g, paddy_chip_t *out);
/* Grams the printing plate needs of a material, from the library (0 if unknown). Falls back to the plate total. */
double paddy_plate_grams(const paddy_library_t *lib, const char *job, int plate, const char *type);

#ifdef __cplusplus
}
#endif
