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
    printf("%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
