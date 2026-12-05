#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "paddy_core.h"

static int checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)
static int failed;

/* ---- SSE ---- */
static char got[8][PADDY_SSE_MAX];
static int ngot;
static void on_event(const char *d, size_t n, void *u) {
    (void)u;
    if (ngot < 8) { memcpy(got[ngot], d, n + 1); }
    ngot++;
}

static void test_sse(void) {
    static paddy_sse_t p;
    paddy_sse_init(&p);
    ngot = 0;
    const char *s = ": keep\n\ndata: {\"a\":1}\n\ndata: one\ndata: two\n\n";
    paddy_sse_feed(&p, s, strlen(s), on_event, NULL);
    CHECK(ngot == 2);
    CHECK(!strcmp(got[0], "{\"a\":1}"));
    CHECK(!strcmp(got[1], "one\ntwo"));

    /* the same stream cut into single bytes, with CRLF */
    paddy_sse_init(&p);
    ngot = 0;
    const char *crlf = "data: x\r\n\r\n: ping\r\n\r\ndata:y\r\n\r\nevent: z\r\n\r\n";
    for (size_t i = 0; crlf[i]; i++) paddy_sse_feed(&p, crlf + i, 1, on_event, NULL);
    CHECK(ngot == 2);
    CHECK(!strcmp(got[0], "x"));
    CHECK(!strcmp(got[1], "y"));

    /* a field that only starts with "data" is not data; a lone CR ends a line */
    paddy_sse_init(&p);
    ngot = 0;
    const char *odd = "database: no\n\ndata: ok\r\r";
    paddy_sse_feed(&p, odd, strlen(odd), on_event, NULL);
    CHECK(ngot == 1 && !strcmp(got[0], "ok"));

    /* an event longer than the limit is dropped, and the next one still works */
    paddy_sse_init(&p);
    ngot = 0;
    static char big[PADDY_SSE_MAX + 100];
    memset(big, 'a', sizeof big);
    paddy_sse_feed(&p, "data: ", 6, on_event, NULL);
    paddy_sse_feed(&p, big, sizeof big, on_event, NULL);
    paddy_sse_feed(&p, "\n\ndata: next\n\n", 14, on_event, NULL);
    CHECK(ngot == 1 && !strcmp(got[0], "next"));
}

/* ---- state ---- */
static const char *PRINTING =
    "{\"online\":true,\"model\":\"P1S\",\"name\":\"Bench \\\"P1S\\\"\",\"phase\":\"printing\",\"job\":\"Benchy \\u00e9\","
    "\"percent\":42,\"layer\":120,\"layers\":300,\"minutes\":95,"
    "\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60},\"chamber\":{\"now\":31.2,\"target\":0},"
    "\"fanPart\":70,\"fanAux\":0,\"fanExhaust\":10,\"speed\":2,\"light\":true,"
    "\"trays\":[{\"unit\":0,\"slot\":0,\"type\":\"PLA\",\"color\":\"#ff8800\",\"remain\":80,\"active\":true},"
    "{\"unit\":0,\"slot\":1,\"type\":\"PETG\",\"color\":\"#00aa00\",\"remain\":-1,\"active\":false}],"
    "\"firmware\":\"01.08\",\"wifi\":\"-50dBm\",\"lastSeen\":1700000000,\"extra\":{\"x\":[1,2,{\"y\":null}]}}";

static void test_state(void) {
    static paddy_state_t s;
    CHECK(paddy_state_parse(PRINTING, strlen(PRINTING), &s));
    CHECK(s.online && !strcmp(s.model, "P1S"));
    CHECK(!strcmp(s.name, "Bench \"P1S\""));
    CHECK(!strcmp(s.job, "Benchy \xc3\xa9"));
    CHECK(s.percent == 42 && s.layer == 120 && s.layers == 300 && s.minutes == 95);
    CHECK(s.nozzle_now > 214.5 && s.nozzle_now < 214.7 && s.nozzle_target == 215);
    CHECK(s.bed_now == 60 && s.chamber_now > 31.1);
    CHECK(s.fan_part == 70 && s.fan_exhaust == 10 && s.speed == 2 && s.light);
    CHECK(s.tray_count == 2 && s.trays[0].active && !strcmp(s.trays[1].type, "PETG") && s.trays[1].remain == -1);
    CHECK(!strcmp(s.trays[0].color, "#ff8800"));
    CHECK(s.last_seen == 1700000000);

    CHECK(!paddy_state_parse("[1,2]", 5, &s));
    CHECK(!paddy_state_parse("{\"online\":tru", 13, &s));
    CHECK(!paddy_state_parse("", 0, &s));
    CHECK(paddy_state_parse("{}", 2, &s) && !s.online && s.tray_count == 0);
    /* a truncated string must not overrun: long job name is cut, still terminated */
    char longjob[400];
    snprintf(longjob, sizeof longjob, "{\"job\":\"%0200d\"}", 7);
    CHECK(paddy_state_parse(longjob, strlen(longjob), &s) && strlen(s.job) == sizeof s.job - 1);
}

static void test_view(void) {
    static paddy_state_t s;
    paddy_view_t v;
    paddy_state_parse(PRINTING, strlen(PRINTING), &s);
    paddy_view_derive(&s, false, &v);
    CHECK(v.mode == PADDY_MODE_PRINTING && v.nozzle_now == 215 && v.stage == 3);
    s.trays[0].remain = 12;
    paddy_view_derive(&s, false, &v);
    CHECK(v.mode == PADDY_MODE_LOWFIL && v.sel_tray == 0);
    paddy_view_derive(&s, true, &v);
    CHECK(v.mode == PADDY_MODE_PRINTING);
    strcpy(s.phase, "paused");
    paddy_view_derive(&s, false, &v);
    CHECK(v.mode == PADDY_MODE_PAUSED);
    strcpy(s.error, "Filament ran out");
    paddy_view_derive(&s, false, &v);
    CHECK(v.mode == PADDY_MODE_RUNOUT && v.sel_tray == 0);
    strcpy(s.phase, "prepare");
    s.error[0] = 0;
    s.bed_now = 40;
    paddy_view_derive(&s, false, &v);
    CHECK(v.mode == PADDY_MODE_HEATING && v.stage == 0);
    s.bed_now = 58;
    s.nozzle_now = 100;
    paddy_view_derive(&s, false, &v);
    CHECK(v.stage == 2);
    strcpy(s.phase, "failed");
    paddy_view_derive(&s, false, &v);
    CHECK(v.mode == PADDY_MODE_IDLE);
    strcpy(s.phase, "done");
    paddy_view_derive(&s, false, &v);
    CHECK(v.mode == PADDY_MODE_DONE);
}

/* ---- offline screens ---- */
static void test_offline(void) {
    paddy_state_t s;
    memset(&s, 0, sizeof s);
    char h[64], b[96];
    CHECK(paddy_select_show(PADDY_LINK_DOWN, NULL) == PADDY_SHOW_SERVER_OFFLINE);
    CHECK(paddy_select_show(PADDY_LINK_DOWN, &s) == PADDY_SHOW_SERVER_OFFLINE);
    CHECK(paddy_select_show(PADDY_LINK_401, NULL) == PADDY_SHOW_ENTER_PIN);
    CHECK(paddy_select_show(PADDY_LINK_LIVE, NULL) == PADDY_SHOW_SERVER_OFFLINE);
    s.online = false;
    strcpy(s.problem, "code");
    CHECK(paddy_select_show(PADDY_LINK_LIVE, &s) == PADDY_SHOW_WRONG_CODE);
    strcpy(s.problem, "network");
    CHECK(paddy_select_show(PADDY_LINK_LIVE, &s) == PADDY_SHOW_PRINTER_OFFLINE);
    s.online = true;
    CHECK(paddy_select_show(PADDY_LINK_LIVE, &s) == PADDY_SHOW_NORMAL);

    CHECK(paddy_offline_text(PADDY_SHOW_SERVER_OFFLINE, NULL, 0, h, sizeof h, b, sizeof b));
    CHECK(!strcmp(h, "Paddy is offline") && !strcmp(b, "Reconnecting..."));
    CHECK(paddy_offline_text(PADDY_SHOW_WRONG_CODE, &s, 0, h, sizeof h, b, sizeof b));
    CHECK(!strcmp(h, "Wrong access code") && !strcmp(b, "Update it on the Paddy server."));
    s.last_seen = 1000;
    paddy_offline_text(PADDY_SHOW_PRINTER_OFFLINE, &s, 1000 + 7 * 60, h, sizeof h, b, sizeof b);
    CHECK(!strcmp(h, "Printer offline") && !strcmp(b, "Last seen 7 min ago"));
    s.last_seen = 0;
    paddy_offline_text(PADDY_SHOW_PRINTER_OFFLINE, &s, 5000, h, sizeof h, b, sizeof b);
    CHECK(!strcmp(b, "Waiting for it to answer"));
    CHECK(paddy_offline_text(PADDY_SHOW_ENTER_PIN, &s, 0, h, sizeof h, b, sizeof b) && !strcmp(h, "Enter your PIN"));
    CHECK(!paddy_offline_text(PADDY_SHOW_NORMAL, &s, 0, h, sizeof h, b, sizeof b));

    paddy_ago(b, sizeof b, 100, 100);
    CHECK(!strcmp(b, "just now"));
    paddy_ago(b, sizeof b, 0, 59 * 60);
    CHECK(!strcmp(b, "59 min ago"));
    paddy_ago(b, sizeof b, 0, 3 * 3600);
    CHECK(!strcmp(b, "3 h ago"));
    paddy_ago(b, sizeof b, 0, 2 * 86400);
    CHECK(!strcmp(b, "2 days ago"));
}

static void test_backoff(void) {
    uint32_t b = 0, want[] = {1000, 2000, 4000, 8000, 16000, 30000, 30000};
    for (int i = 0; i < 7; i++) { b = paddy_backoff_next(b); CHECK(b == want[i]); }
}

static void test_date(void) {
    CHECK(paddy_http_date("Tue, 14 Nov 2023 22:13:20 GMT") == 1700000000);
    CHECK(paddy_http_date("Sat, 29 Feb 2020 12:00:00 GMT") == 1582977600);
    CHECK(paddy_http_date("Tue, 19 Jan 2038 03:14:08 GMT") == 2147483648LL);
    CHECK(paddy_http_date("garbage") == 0);
    CHECK(paddy_http_date("Mon, 40 Jan 2020 00:00:00 GMT") == 0);
    CHECK(paddy_http_date("Mon, 01 Foo 2020 00:00:00 GMT") == 0);
}

static void test_addr(void) {
    paddy_addr_t a;
    char url[96];
    CHECK(paddy_addr_parse("192.0.2.10", &a) && a.port == 8080 && !a.https);
    CHECK(paddy_addr_parse("192.0.2.10:9000", &a) && a.port == 9000);
    CHECK(paddy_addr_parse("http://paddy.local:8080/", &a) && !strcmp(a.host, "paddy.local"));
    CHECK(paddy_addr_parse("https://printer.example.com", &a) && a.https && a.port == 443);
    paddy_addr_url(&a, "/api/events", url, sizeof url);
    CHECK(!strcmp(url, "https://printer.example.com/api/events"));
    paddy_addr_parse("192.0.2.10", &a);
    paddy_addr_url(&a, "/api/cmd", url, sizeof url);
    CHECK(!strcmp(url, "http://192.0.2.10:8080/api/cmd"));
    CHECK(!paddy_addr_parse("", &a));
    CHECK(!paddy_addr_parse("host:0", &a));
    CHECK(!paddy_addr_parse("host:99999", &a));
    CHECK(!paddy_addr_parse("host:", &a));
    CHECK(!paddy_addr_parse("bad host", &a));
    CHECK(!paddy_addr_parse("a/b/c", &a));
}

static void test_bodies(void) {
    char b[160];
    paddy_body_login(b, sizeof b, "123456", "Tab5 \"wall\"");
    CHECK(!strcmp(b, "{\"pin\":\"123456\",\"name\":\"Tab5 \\\"wall\\\"\"}"));
    paddy_body_cmd(b, sizeof b, "pause", NULL, 0, 0);
    CHECK(!strcmp(b, "{\"action\":\"pause\"}"));
    paddy_body_cmd(b, sizeof b, "light", NULL, 0, 1);
    CHECK(!strcmp(b, "{\"action\":\"light\",\"on\":true}"));
    paddy_body_cmd(b, sizeof b, "heat", "nozzle", 215, 0);
    CHECK(!strcmp(b, "{\"action\":\"heat\",\"kind\":\"nozzle\",\"value\":215}"));
    paddy_body_cmd(b, sizeof b, "speed", NULL, 3, 0);
    CHECK(!strcmp(b, "{\"action\":\"speed\",\"value\":3}"));
    char small[8];
    CHECK(paddy_json_escape("abcdefghijkl", small, sizeof small) == 7);
}

static int jpegs;
static size_t lens[8];
static void on_jpeg(const uint8_t *j, size_t n, void *u) {
    (void)u;
    CHECK(j[0] == 0xFF && j[1] == 0xD8);
    if (jpegs < 8) lens[jpegs] = n;
    jpegs++;
}

static void test_mjpeg(void) {
    uint8_t fa[20] = {0xFF, 0xD8}, fb[50] = {0xFF, 0xD8};
    memset(fa + 2, 7, 18);
    memset(fb + 2, 9, 48);
    uint8_t stream[400];
    size_t n = 0;
    n += (size_t)snprintf((char *)stream + n, sizeof stream - n, "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %d\r\n\r\n", 20);
    memcpy(stream + n, fa, 20); n += 20;
    n += (size_t)snprintf((char *)stream + n, sizeof stream - n, "\r\n--frame\r\nContent-Type: image/jpeg\r\ncontent-length: %d\r\n\r\n", 50);
    memcpy(stream + n, fb, 50); n += 50;
    n += (size_t)snprintf((char *)stream + n, sizeof stream - n, "\r\n");

    static uint8_t buf[64];
    paddy_mjpeg_t m;
    paddy_mjpeg_init(&m, buf, sizeof buf);
    jpegs = 0;
    paddy_mjpeg_feed(&m, stream, n, on_jpeg, NULL);
    CHECK(jpegs == 2 && lens[0] == 20 && lens[1] == 50 && m.frames == 2);

    /* byte at a time gives the same frames */
    paddy_mjpeg_init(&m, buf, sizeof buf);
    jpegs = 0;
    for (size_t i = 0; i < n; i++) paddy_mjpeg_feed(&m, stream + i, 1, on_jpeg, NULL);
    CHECK(jpegs == 2 && lens[1] == 50);

    /* a frame bigger than the buffer is dropped and the next one is fine */
    static uint8_t tiny[32];
    paddy_mjpeg_init(&m, tiny, sizeof tiny);
    jpegs = 0;
    paddy_mjpeg_feed(&m, stream, n, on_jpeg, NULL);
    CHECK(jpegs == 1 && lens[0] == 20 && m.dropped == 1);
}

/* ---- pairing ---- */
static const char *REQ_OK = "{\"id\":\"0123456789abcdef0123456789abcdef\",\"code\":\"4729\"}\n";
static const char *TOKEN = "f0e1d2c3b4a5968778695a4b3c2d1e0ff0e1d2c3b4a5968778695a4b3c2d1e0f";

static paddy_pair_t waiting_pair(uint32_t now) {
    paddy_pair_t p;
    paddy_pair_start(&p);
    CHECK(paddy_pair_step(&p, now) == PADDY_PAIR_ACT_REQUEST);
    paddy_pair_on_request(&p, now, 200, REQ_OK, strlen(REQ_OK));
    return p;
}

static void test_pair(void) {
    paddy_pair_t p;
    paddy_pair_init(&p);
    CHECK(p.state == PADDY_PAIR_IDLE);
    CHECK(paddy_pair_step(&p, 0) == PADDY_PAIR_ACT_NONE);

    /* start asks once, then waits for the answer */
    paddy_pair_start(&p);
    CHECK(p.state == PADDY_PAIR_ASKING);
    CHECK(paddy_pair_step(&p, 100) == PADDY_PAIR_ACT_REQUEST);
    CHECK(paddy_pair_step(&p, 200) == PADDY_PAIR_ACT_NONE);
    paddy_pair_on_request(&p, 300, 200, REQ_OK, strlen(REQ_OK));
    CHECK(p.state == PADDY_PAIR_WAITING);
    CHECK(!strcmp(p.code, "4729"));
    CHECK(!strcmp(p.id, "0123456789abcdef0123456789abcdef"));
    char path[96];
    paddy_pair_poll_path(&p, path, sizeof path);
    CHECK(!strcmp(path, "/api/pair/poll?id=0123456789abcdef0123456789abcdef"));

    /* polls come every 2 seconds, not before */
    CHECK(paddy_pair_step(&p, 1000) == PADDY_PAIR_ACT_NONE);
    CHECK(paddy_pair_step(&p, 2299) == PADDY_PAIR_ACT_NONE);
    CHECK(paddy_pair_step(&p, 2300) == PADDY_PAIR_ACT_POLL);
    CHECK(paddy_pair_step(&p, 2550) == PADDY_PAIR_ACT_NONE);
    CHECK(paddy_pair_step(&p, 4300) == PADDY_PAIR_ACT_POLL);

    /* pending keeps waiting, and clears the failure count */
    const char *pend = "{\"status\":\"pending\"}\n";
    paddy_pair_on_poll(&p, 200, pend, strlen(pend));
    CHECK(p.state == PADDY_PAIR_WAITING && p.fails == 0);

    /* approved hands over the token once */
    char ok[160];
    snprintf(ok, sizeof ok, "{\"status\":\"approved\",\"token\":\"%s\"}", TOKEN);
    paddy_pair_on_poll(&p, 200, ok, strlen(ok));
    CHECK(p.state == PADDY_PAIR_APPROVED);
    CHECK(!strcmp(p.token, TOKEN));
    CHECK(paddy_pair_step(&p, 99999) == PADDY_PAIR_ACT_NONE);

    /* denied and expired */
    p = waiting_pair(0);
    const char *den = "{\"status\":\"denied\"}";
    paddy_pair_on_poll(&p, 200, den, strlen(den));
    CHECK(p.state == PADDY_PAIR_DENIED && !p.token[0]);
    p = waiting_pair(0);
    const char *exp_ = "{\"status\":\"expired\"}";
    paddy_pair_on_poll(&p, 200, exp_, strlen(exp_));
    CHECK(p.state == PADDY_PAIR_EXPIRED);

    /* a new start from any ended state asks again and forgets the old code and token */
    paddy_pair_start(&p);
    CHECK(p.state == PADDY_PAIR_ASKING && !p.code[0] && !p.id[0] && !p.token[0]);

    /* approved without a token is an error, never a half sign-in */
    p = waiting_pair(0);
    const char *notok = "{\"status\":\"approved\"}";
    paddy_pair_on_poll(&p, 200, notok, strlen(notok));
    CHECK(p.state == PADDY_PAIR_ERROR && p.message[0]);
    p = waiting_pair(0);
    const char *badtok = "{\"status\":\"approved\",\"token\":\"a b\"}";
    paddy_pair_on_poll(&p, 200, badtok, strlen(badtok));
    CHECK(p.state == PADDY_PAIR_ERROR);

    /* a token too long for the stored copy is refused, not cut short */
    char big[400];
    snprintf(big, sizeof big, "{\"status\":\"approved\",\"token\":\"%0100d\"}", 7);
    p = waiting_pair(0);
    paddy_pair_on_poll(&p, 200, big, strlen(big));
    CHECK(p.state == PADDY_PAIR_ERROR && !p.token[0]);

    /* poll trouble: four bad answers in a row are tolerated, the fifth is an error; a good one resets */
    p = waiting_pair(0);
    for (int i = 0; i < 4; i++) paddy_pair_on_poll(&p, -1, NULL, 0);
    CHECK(p.state == PADDY_PAIR_WAITING && p.fails == 4);
    paddy_pair_on_poll(&p, 200, pend, strlen(pend));
    CHECK(p.fails == 0);
    for (int i = 0; i < 4; i++) paddy_pair_on_poll(&p, 500, "oops", 4);
    CHECK(p.state == PADDY_PAIR_WAITING);
    paddy_pair_on_poll(&p, 200, "not json", 8);
    CHECK(p.state == PADDY_PAIR_ERROR);

    /* request trouble: unreachable, too many waiting (the server's words), garbage, a bad id or code */
    paddy_pair_start(&p);
    paddy_pair_step(&p, 0);
    paddy_pair_on_request(&p, 0, -1, NULL, 0);
    CHECK(p.state == PADDY_PAIR_ERROR && strstr(p.message, "Can't reach Paddy"));
    paddy_pair_start(&p);
    paddy_pair_step(&p, 0);
    const char *many = "Too many screens are waiting. Try again in a few minutes.\n";
    paddy_pair_on_request(&p, 0, 429, many, strlen(many));
    CHECK(p.state == PADDY_PAIR_ERROR && !strcmp(p.message, "Too many screens are waiting. Try again in a few minutes."));
    paddy_pair_start(&p);
    paddy_pair_on_request(&p, 0, 500, "", 0);
    CHECK(p.state == PADDY_PAIR_ERROR && strstr(p.message, "500"));
    paddy_pair_start(&p);
    paddy_pair_on_request(&p, 0, 200, "<html>", 6);
    CHECK(p.state == PADDY_PAIR_ERROR);
    const char *badid = "{\"id\":\"../../x\",\"code\":\"1234\"}";
    paddy_pair_start(&p);
    paddy_pair_on_request(&p, 0, 200, badid, strlen(badid));
    CHECK(p.state == PADDY_PAIR_ERROR);
    const char *badcode = "{\"id\":\"abcd\",\"code\":\"12a4\"}";
    paddy_pair_start(&p);
    paddy_pair_on_request(&p, 0, 200, badcode, strlen(badcode));
    CHECK(p.state == PADDY_PAIR_ERROR);
    const char *nocode = "{\"id\":\"abcd\"}";
    paddy_pair_start(&p);
    paddy_pair_on_request(&p, 0, 200, nocode, strlen(nocode));
    CHECK(p.state == PADDY_PAIR_ERROR);

    /* answers that arrive in the wrong state are ignored */
    paddy_pair_init(&p);
    paddy_pair_on_poll(&p, 200, ok, strlen(ok));
    CHECK(p.state == PADDY_PAIR_IDLE && !p.token[0]);
    paddy_pair_on_request(&p, 0, 200, REQ_OK, strlen(REQ_OK));
    CHECK(p.state == PADDY_PAIR_IDLE);

    /* the server forgets a request after 5 minutes; the screen gives up by itself 30 s later */
    p = waiting_pair(1000);
    CHECK(paddy_pair_step(&p, 1000 + PADDY_PAIR_GIVE_UP_MS - 1) == PADDY_PAIR_ACT_POLL);
    CHECK(p.state == PADDY_PAIR_WAITING);
    paddy_pair_step(&p, 1000 + PADDY_PAIR_GIVE_UP_MS);
    CHECK(p.state == PADDY_PAIR_EXPIRED);
    /* the clock wrapping around does not expire a fresh request */
    p = waiting_pair(0xFFFFFF00u);
    CHECK(paddy_pair_step(&p, 0x200u) != PADDY_PAIR_ACT_NONE || p.state == PADDY_PAIR_WAITING);
    CHECK(p.state == PADDY_PAIR_WAITING);

    /* words for every state */
    char h[64], s[160];
    p = waiting_pair(0);
    paddy_pair_text(&p, h, sizeof h, s, sizeof s);
    CHECK(!strcmp(s, "Approve it on a signed-in screen. Settings, Signed-in screens."));
    for (int st = PADDY_PAIR_IDLE; st <= PADDY_PAIR_ERROR; st++) {
        p.state = (paddy_pair_state_t)st;
        snprintf(p.message, sizeof p.message, "why");
        paddy_pair_text(&p, h, sizeof h, s, sizeof s);
        CHECK(h[0] != 0);
        CHECK(s[0] != 0);
        CHECK(!strstr(h, "\xe2\x80\x94") && !strstr(s, "\xe2\x80\x94")); /* no em dash */
    }
    p.state = PADDY_PAIR_ERROR;
    paddy_pair_text(&p, h, sizeof h, s, sizeof s);
    CHECK(!strcmp(s, "why"));

    char body[64];
    paddy_body_pair(body, sizeof body, "Tab5");
    CHECK(!strcmp(body, "{\"name\":\"Tab5\"}"));
    paddy_body_pair(body, sizeof body, "a\"b");
    CHECK(!strcmp(body, "{\"name\":\"a\\\"b\"}"));
}

/* ---- sounds ---- */
static void test_sound(void) {
    CHECK(paddy_sound_mode_clamp(0) == PADDY_SOUND_OFF && paddy_sound_mode_clamp(1) == PADDY_SOUND_ALERTS &&
          paddy_sound_mode_clamp(2) == PADDY_SOUND_ALL);
    CHECK(paddy_sound_mode_clamp(-1) == PADDY_SOUND_ALERTS && paddy_sound_mode_clamp(7) == PADDY_SOUND_ALERTS);

    /* Off plays nothing; Alerts plays Success, Warning, Error; All taps adds Tap */
    for (paddy_tone_t t = PADDY_TONE_SUCCESS; t <= PADDY_TONE_TAP; t++) {
        CHECK(!paddy_sound_allowed(PADDY_SOUND_OFF, t));
        CHECK(paddy_sound_allowed(PADDY_SOUND_ALERTS, t) == (t != PADDY_TONE_TAP));
        CHECK(paddy_sound_allowed(PADDY_SOUND_ALL, t));
    }
    CHECK(!paddy_sound_allowed(PADDY_SOUND_ALL, PADDY_TONE_NONE));
    CHECK(paddy_sound_allowed(99, PADDY_TONE_ERROR)); /* a damaged setting falls back to Alerts */
    CHECK(!paddy_sound_allowed(99, PADDY_TONE_TAP));

    /* the table in TAB5.md */
    const paddy_note_t *n;
    CHECK(paddy_tone_notes(PADDY_TONE_SUCCESS, &n) == 2);
    CHECK(n[0].hz == 659 && n[0].start_ms == 0 && n[0].len_ms == 160);
    CHECK(n[1].hz == 880 && n[1].start_ms == 140 && n[1].len_ms == 300);
    CHECK(paddy_tone_notes(PADDY_TONE_WARNING, &n) == 2);
    CHECK(n[0].hz == 587 && n[0].start_ms == 0 && n[0].len_ms == 140);
    CHECK(n[1].hz == 587 && n[1].start_ms == 220 && n[1].len_ms == 140);
    CHECK(paddy_tone_notes(PADDY_TONE_ERROR, &n) == 2);
    CHECK(n[0].hz == 330 && n[0].start_ms == 0 && n[0].len_ms == 220);
    CHECK(n[1].hz == 247 && n[1].start_ms == 200 && n[1].len_ms == 400);
    CHECK(paddy_tone_notes(PADDY_TONE_TAP, &n) == 1);
    CHECK(n[0].hz == 1200 && n[0].start_ms == 0 && n[0].len_ms == 40);
    CHECK(paddy_tone_notes(PADDY_TONE_NONE, &n) == 0);
    CHECK(paddy_tone_ms(PADDY_TONE_SUCCESS) == 440 && paddy_tone_ms(PADDY_TONE_WARNING) == 360 &&
          paddy_tone_ms(PADDY_TONE_ERROR) == 600 && paddy_tone_ms(PADDY_TONE_TAP) == 40);

    /* rendering: right length, never past the buffer, silent at both ends, quiet taps, no clicks */
    static int16_t buf[16000];
    for (paddy_tone_t t = PADDY_TONE_SUCCESS; t <= PADDY_TONE_TAP; t++) {
        size_t got = paddy_tone_render(t, 16000, buf, sizeof buf / sizeof buf[0], 12000);
        CHECK(got == (size_t)paddy_tone_ms(t) * 16);
        int peak = 0, max_step = 0;
        for (size_t i = 0; i < got; i++) {
            int a = buf[i] < 0 ? -buf[i] : buf[i];
            if (a > peak) peak = a;
            if (i) {
                int d = buf[i] - buf[i - 1];
                if (d < 0) d = -d;
                if (d > max_step) max_step = d;
            }
        }
        CHECK(peak <= 12000 && peak > (t == PADDY_TONE_TAP ? 1500 : 6000));
        CHECK(buf[0] == 0);
        int tail = 0;
        for (size_t i = got - 16; i < got; i++) tail += buf[i] < 0 ? -buf[i] : buf[i];
        CHECK(tail < 16 * 8); /* faded out */
        CHECK(max_step < 12000 * 2 * 3.14159f * 1200 / 16000 * 1.1f); /* no jumps beyond what a sine of that pitch makes */
        if (t == PADDY_TONE_TAP) CHECK(peak <= 4000);
    }
    /* the first note starts with a fade in, so the first 10 ms stay below the full level */
    paddy_tone_render(PADDY_TONE_SUCCESS, 16000, buf, 16000, 12000);
    int early = 0;
    for (int i = 0; i < 40; i++) early = buf[i] > early ? buf[i] : early;
    CHECK(early < 3000);
    /* a small buffer is filled only as far as it goes, and nothing breaks without one */
    static int16_t small[10];
    CHECK(paddy_tone_render(PADDY_TONE_ERROR, 16000, small, 10, 12000) == 10);
    CHECK(paddy_tone_render(PADDY_TONE_NONE, 16000, buf, 100, 12000) == 0);
    CHECK(paddy_tone_render(PADDY_TONE_ERROR, 16000, NULL, 100, 12000) == 0);
    CHECK(paddy_tone_render(PADDY_TONE_ERROR, 0, buf, 100, 12000) == 0);
    /* the pitch is right: count zero crossings of the Error tone's first note (330 Hz over about 0.2 s) */
    paddy_tone_render(PADDY_TONE_ERROR, 16000, buf, 16000, 12000);
    int cross = 0;
    for (int i = 1; i < 16 * 190; i++)
        if ((buf[i - 1] < 0) != (buf[i] < 0)) cross++;
    CHECK(cross >= 2 * 330 * 190 / 1000 - 3 && cross <= 2 * 330 * 190 / 1000 + 3);
}

/* ---- alerts ---- */
static paddy_state_t mk(const char *phase, int remain, const char *err, bool online) {
    paddy_state_t s;
    memset(&s, 0, sizeof s);
    s.online = online;
    snprintf(s.phase, sizeof s.phase, "%s", phase);
    snprintf(s.error, sizeof s.error, "%s", err);
    s.tray_count = 1;
    s.trays[0].active = true;
    s.trays[0].remain = remain;
    return s;
}

static void test_alerts(void) {
    paddy_alerts_t a;
    paddy_alerts_init(&a);
    paddy_state_t pr = mk("printing", 80, "", true);
    /* the first state of a stream has nothing to compare with */
    paddy_state_t done = mk("done", 80, "", true);
    CHECK(paddy_alerts_state(&a, &done) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_state(&a, &pr) == PADDY_TONE_NONE); /* a new print starting is quiet */
    CHECK(paddy_alerts_state(&a, &pr) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_state(&a, &done) == PADDY_TONE_SUCCESS);
    CHECK(paddy_alerts_state(&a, &done) == PADDY_TONE_NONE); /* once only */

    /* a stream that restarts on a finished print does not chime again */
    paddy_alerts_new_stream(&a);
    CHECK(paddy_alerts_state(&a, &done) == PADDY_TONE_NONE);

    /* low filament warns once; runout is an error */
    paddy_state_t low = mk("printing", 9, "", true);
    paddy_alerts_state(&a, &pr);
    CHECK(paddy_alerts_state(&a, &low) == PADDY_TONE_WARNING);
    CHECK(paddy_alerts_state(&a, &low) == PADDY_TONE_NONE);
    paddy_state_t out = mk("paused", 0, "Filament ran out in slot 1.", true);
    CHECK(paddy_alerts_state(&a, &out) == PADDY_TONE_ERROR);
    CHECK(paddy_alerts_state(&a, &out) == PADDY_TONE_NONE);

    /* print failed */
    paddy_state_t fail = mk("failed", 80, "", true);
    paddy_alerts_state(&a, &pr);
    CHECK(paddy_alerts_state(&a, &fail) == PADDY_TONE_ERROR);
    CHECK(paddy_alerts_state(&a, &fail) == PADDY_TONE_NONE);

    /* the printer goes offline: a warning, once */
    paddy_state_t off = mk("offline", 80, "", false);
    paddy_alerts_state(&a, &pr);
    CHECK(paddy_alerts_state(&a, &off) == PADDY_TONE_WARNING);
    CHECK(paddy_alerts_state(&a, &off) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_state(&a, &pr) == PADDY_TONE_NONE); /* back online is not one of the alert cases */

    /* pausing by hand is quiet */
    paddy_state_t paused = mk("paused", 80, "", true);
    CHECK(paddy_alerts_state(&a, &paused) == PADDY_TONE_NONE);

    /* link: Success when events flow again after an outage, never at the first connect or after a sign-in */
    paddy_alerts_t l;
    paddy_alerts_init(&l);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_DOWN) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_LIVE) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_LIVE) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_DOWN) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_DOWN) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_LIVE) == PADDY_TONE_SUCCESS);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_LIVE) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_401) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_LIVE) == PADDY_TONE_NONE);
    /* an outage that ends in a sign-in screen is still not announced as a recovery */
    paddy_alerts_link(&l, PADDY_LINK_DOWN);
    paddy_alerts_link(&l, PADDY_LINK_401);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_LIVE) == PADDY_TONE_NONE);
}

int main(void) {
    test_sse();
    test_state();
    test_view();
    test_offline();
    test_backoff();
    test_date();
    test_addr();
    test_bodies();
    test_mjpeg();
    test_pair();
    test_sound();
    test_alerts();
    printf("%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
