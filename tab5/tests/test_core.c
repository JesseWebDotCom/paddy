#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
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
    "\"trays\":[{\"unit\":0,\"slot\":0,\"type\":\"PLA\",\"color\":\"#ff8800\",\"remain\":80,\"active\":true,\"humidity\":4},"
    "{\"unit\":0,\"slot\":1,\"type\":\"PETG\",\"color\":\"#00aa00\",\"remain\":-1,\"active\":false}],\"ext\":{\"unit\":-1,\"slot\":0,\"type\":\"PETG\",\"color\":\"#00aaff\",\"remain\":-1},"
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
    CHECK(s.trays[0].humidity == 4 && s.trays[1].humidity == 0 && s.has_ext && !strcmp(s.ext.type, "PETG") && s.ext.remain == -1);
    CHECK(s.last_seen == 1700000000);

    CHECK(!paddy_state_parse("[1,2]", 5, &s));
    CHECK(!paddy_state_parse("{\"online\":tru", 13, &s));
    CHECK(!paddy_state_parse("", 0, &s));
    CHECK(paddy_state_parse("{}", 2, &s) && !s.online && s.tray_count == 0 && !s.has_ext);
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
    {   /* every temperature carries its unit: 72 C is "72 C" and "162 F", the server's units are parsed */
        char t[24];
        paddy_temp_text(t, sizeof t, 72, PADDY_UNITS_C);
        CHECK(!strcmp(t, "72\xC2\xB0" "C"));
        paddy_temp_text(t, sizeof t, 72, PADDY_UNITS_F);
        CHECK(!strcmp(t, "162\xC2\xB0" "F"));
        paddy_temp_text(t, sizeof t, 60, PADDY_UNITS_F);
        CHECK(!strcmp(t, "140\xC2\xB0" "F"));
        paddy_state_t su;
        const char *js = "{\"tempUnit\":\"F\",\"clock24\":false,\"dateOrder\":\"mdy\",\"regionName\":\"United States\"}";
        CHECK(paddy_state_parse(js, strlen(js), &su) && su.temp_unit[0] == 'F' && su.has_clock24 && !su.clock24 && !strcmp(su.date_order, "mdy") && !strcmp(su.region_name, "United States"));
        const char *js2 = "{\"tempUnit\":\"C\",\"clock24\":true}";
        CHECK(paddy_state_parse(js2, strlen(js2), &su) && su.temp_unit[0] == 'C' && su.has_clock24 && su.clock24);
        const char *js3 = "{\"phase\":\"idle\"}";
        CHECK(paddy_state_parse(js3, strlen(js3), &su) && su.temp_unit[0] == 0 && !su.has_clock24); /* an older server sends nothing: the screen's own choice stands */
    }
    {   /* the text cells of the 2 by 2 grid: the AI Watch line and the filament in use, in the shared words */
        paddy_state_t sw;
        paddy_cell_t c;
        memset(&sw, 0, sizeof sw);
        sw.has_watch = true; sw.watch_on = true; sw.watch_at = 880;
        strcpy(sw.watch_status, "ok");
        paddy_ai_cell(&sw, PADDY_MODE_PRINTING, 1000, &c);
        CHECK(c.shown && c.level == 0 && !strcmp(c.t, "AI Watch is on") && !strcmp(c.s, "Last checked 2 min ago"));
        strcpy(sw.watch_status, "warning"); strcpy(sw.watch_problem, "spaghetti");
        paddy_ai_cell(&sw, PADDY_MODE_PRINTING, 1000, &c);
        CHECK(c.level == 1 && !strcmp(c.t, "AI Watch saw a problem") && strstr(c.s, "tangled filament, 2 min ago"));
        strcpy(sw.watch_status, "failing");
        paddy_ai_cell(&sw, PADDY_MODE_PRINTING, 1000, &c);
        CHECK(c.level == 2 && !strcmp(c.t, "AI sees a failure"));
        sw.watch_down = true;
        paddy_ai_cell(&sw, PADDY_MODE_PRINTING, 1000, &c);
        CHECK(c.level == 3 && !strcmp(c.t, "Can't reach the AI"));
        paddy_ai_notice(&sw, &c);
        CHECK(c.shown && !strcmp(c.s, "AI Watch is not looking"));
        sw.watch_down = false; strcpy(sw.watch_class, "camera");
        paddy_ai_notice(&sw, &c);
        CHECK(c.shown && !strcmp(c.t, "AI can't see well"));
        strcpy(sw.watch_class, "light");
        paddy_ai_notice(&sw, &c);
        CHECK(c.shown && !strcmp(c.t, "AI Watch needs light"));
        strcpy(sw.watch_class, "print");
        paddy_ai_notice(&sw, &c);
        CHECK(!c.shown);
        sw.watch_on = false;
        paddy_ai_cell(&sw, PADDY_MODE_PRINTING, 1000, &c);
        CHECK(!c.shown); /* AI Watch off: no line */
        memset(&sw, 0, sizeof sw);
        sw.tray_count = 4;
        strcpy(sw.trays[3].type, "ABS"); sw.trays[3].active = true;
        paddy_fil_cell(&sw, NULL, &c);
        CHECK(c.shown && !strcmp(c.t, "ABS in slot 4") && !strcmp(c.s, "From the active spool"));
        sw.trays[3].active = false;
        paddy_fil_cell(&sw, "PLA", &c);
        CHECK(c.shown && !strcmp(c.t, "Printing with PLA") && !strcmp(c.s, "From the job's file"));
        paddy_fil_cell(&sw, NULL, &c);
        CHECK(!c.shown);
        sw.has_ext = true; sw.ext.active = true; strcpy(sw.ext.type, "PETG");
        paddy_fil_cell(&sw, NULL, &c);
        CHECK(c.shown && !strcmp(c.t, "PETG, external spool"));
    }
    {   /* the AI sheet's evidence lines, in plain words */
        paddy_state_t se;
        char ev[4][100];
        memset(&se, 0, sizeof se);
        se.has_watch = true; se.watch_on = true; se.watch_votes = 2; se.watch_need = 3; se.watch_frames = 2; se.watch_light_auto = true;
        strcpy(se.watch_class, "camera");
        paddy_ai_evidence(&se, ev);
        CHECK(!strcmp(ev[0], "Looked at: the camera picture") && !strcmp(ev[1], "2 of 3 looks agree") && !strcmp(ev[2], "Compared 2 pictures") && !strcmp(ev[3], "AI Watch turned the light on"));
        se.watch_frames = 1; se.watch_votes = 0; se.watch_light_auto = false; strcpy(se.watch_class, "print");
        paddy_ai_evidence(&se, ev);
        CHECK(!strcmp(ev[0], "Looked at: the print itself") && !ev[1][0] && !ev[2][0] && !ev[3][0]);
        const char *jw = "{\"watch\":{\"on\":true,\"class\":\"light\",\"votes\":1,\"need\":2,\"frames\":2,\"lightAuto\":true}}";
        CHECK(paddy_state_parse(jw, strlen(jw), &se) && se.watch_votes == 1 && se.watch_need == 2 && se.watch_frames == 2 && se.watch_light_auto && !strcmp(se.watch_class, "light"));
    }
    /* the reach-in rule: three bands by the worse of bed and nozzle (C), a missing reading is hot, 1 degree of hysteresis at each edge */
    CHECK(paddy_safe_touch(true, 30, 30) && paddy_safe_touch(true, 39, 20) && !paddy_safe_touch(true, 40, 30) && !paddy_safe_touch(true, 30, 44));
    CHECK(!paddy_safe_touch(true, 0, 30) && !paddy_safe_touch(true, 30, 0) && !paddy_safe_touch(false, 30, 30));
    CHECK(paddy_touch_band(PADDY_TOUCH_COOL, true, 39.9, 30) == PADDY_TOUCH_COOL && paddy_touch_band(PADDY_TOUCH_COOL, true, 40, 30) == PADDY_TOUCH_WARM);
    CHECK(paddy_touch_band(PADDY_TOUCH_COOL, true, 45, 30) == PADDY_TOUCH_WARM && paddy_touch_band(PADDY_TOUCH_COOL, true, 45.1, 30) == PADDY_TOUCH_HOT);
    CHECK(paddy_touch_band(PADDY_TOUCH_WARM, true, 39.5, 30) == PADDY_TOUCH_WARM && paddy_touch_band(PADDY_TOUCH_WARM, true, 38.9, 30) == PADDY_TOUCH_COOL);
    CHECK(paddy_touch_band(PADDY_TOUCH_HOT, true, 44.5, 30) == PADDY_TOUCH_HOT && paddy_touch_band(PADDY_TOUCH_HOT, true, 44, 30) == PADDY_TOUCH_WARM);
    CHECK(paddy_touch_band(PADDY_TOUCH_HOT, true, 30, 30) == PADDY_TOUCH_COOL && paddy_touch_band(PADDY_TOUCH_WARM, false, 30, 30) == PADDY_TOUCH_HOT);
    CHECK(v.mode == PADDY_MODE_HEATING && v.stage == 0);
    {   /* the printer's own step names the warming row; without one the row says what it always said */
        paddy_pcard_t pc;
        paddy_state_t s2 = s;
        paddy_printcard_u(&s2, &v, 1000, 0, &pc);
        CHECK(!strcmp(pc.s1t, "Printing starts soon"));
        strcpy(s2.stage_word, "Leveling the bed");
        paddy_printcard_u(&s2, &v, 1000, 0, &pc);
        CHECK(!strcmp(pc.s1t, "Leveling the bed"));
        CHECK(paddy_state_parse("{\"stageWord\":\"Cleaning the nozzle\"}", strlen("{\"stageWord\":\"Cleaning the nozzle\"}"), &s2) && !strcmp(s2.stage_word, "Cleaning the nozzle"));
    }
    
    s.bed_now = 58;
    s.nozzle_now = 100;
    paddy_view_derive(&s, false, &v);
    CHECK(v.stage == 2);
    strcpy(s.phase, "failed");
    s.ended_at = 1000; s.server_now = 1100; /* the server saw it end 100 s ago */
    paddy_view_derive(&s, false, &v);
    CHECK(v.mode == PADDY_MODE_FAILED); /* a failed print has its own screen, as on the web */
    strcpy(s.phase, "done");
    paddy_view_derive(&s, false, &v);
    CHECK(v.mode == PADDY_MODE_DONE);
    s.server_now = 1000 + PADDY_RESULT_FRESH_S + 1; /* older than ten minutes but the plate is still hot (or unreported): still Finished */
    paddy_view_derive(&s, false, &v);
    CHECK(v.mode == PADDY_MODE_DONE);
    s.bed_now = 30; s.nozzle_now = 30; /* ten minutes and cool (under 40): Ready */
    paddy_view_derive(&s, false, &v);
    CHECK(v.mode == PADDY_MODE_IDLE);
    s.ended_at = 0; s.server_now = 1100; /* never seen ending (the server just started): Ready */
    paddy_view_derive(&s, false, &v);
    CHECK(v.mode == PADDY_MODE_IDLE);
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
    CHECK(!strcmp(h, "Can't reach Paddy") && !strcmp(b, "Check the server is on and on your Wi-Fi."));
    CHECK(paddy_offline_text(PADDY_SHOW_NO_WIFI, NULL, 0, h, sizeof h, b, sizeof b) && !strcmp(h, "Can't join Wi-Fi"));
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
    paddy_ago(b, sizeof b, 1000, 1000 + 86400);
    CHECK(!strcmp(b, "1 day ago"));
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
    CHECK(paddy_tone_notes(PADDY_TONE_SUCCESS, &n) == 3);
    CHECK(n[0].hz == 659 && n[0].start_ms == 0 && n[0].len_ms == 120);
    CHECK(n[2].hz == 988 && n[2].start_ms == 220 && n[2].len_ms == 300);
    CHECK(paddy_tone_notes(PADDY_TONE_COOLED, &n) == 6 && n[5].hz == 1568); /* the jingle is not the failure tone */
    CHECK(paddy_tone_notes(PADDY_TONE_WARNING, &n) == 2);
    CHECK(n[0].hz == 587 && n[0].start_ms == 0 && n[0].len_ms == 140);
    CHECK(n[1].hz == 587 && n[1].start_ms == 220 && n[1].len_ms == 140);
    CHECK(paddy_tone_notes(PADDY_TONE_ERROR, &n) == 2);
    CHECK(n[0].hz == 330 && n[0].start_ms == 0 && n[0].len_ms == 220);
    CHECK(n[1].hz == 247 && n[1].start_ms == 200 && n[1].len_ms == 400);
    CHECK(paddy_tone_notes(PADDY_TONE_TAP, &n) == 1);
    CHECK(n[0].hz == 1200 && n[0].start_ms == 0 && n[0].len_ms == 40);
    CHECK(paddy_tone_notes(PADDY_TONE_NONE, &n) == 0);
    CHECK(paddy_tone_ms(PADDY_TONE_SUCCESS) == 520 && paddy_tone_ms(PADDY_TONE_WARNING) == 360 &&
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
    CHECK(paddy_alerts_state(&a, &pr) == PADDY_TONE_STARTED);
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
    CHECK(paddy_alerts_state(&a, &out) == PADDY_TONE_RUNOUT);
    CHECK(paddy_alerts_state(&a, &out) == PADDY_TONE_NONE);

    /* print failed */
    paddy_state_t fail = mk("failed", 80, "", true);
    paddy_alerts_state(&a, &pr);
    CHECK(paddy_alerts_state(&a, &fail) == PADDY_TONE_FAILED);
    CHECK(paddy_alerts_state(&a, &fail) == PADDY_TONE_NONE);

    /* the printer goes offline: a warning, once */
    paddy_state_t off = mk("offline", 80, "", false);
    paddy_alerts_state(&a, &pr);
    CHECK(paddy_alerts_state(&a, &off) == PADDY_TONE_OFFLINE);
    CHECK(paddy_alerts_state(&a, &off) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_state(&a, &pr) == PADDY_TONE_ONLINE);

    /* pausing by hand is quiet */
    paddy_state_t paused = mk("paused", 80, "", true);
    CHECK(paddy_alerts_state(&a, &paused) == PADDY_TONE_PAUSED);

    /* link: Success when events flow again after an outage, never at the first connect or after a sign-in */
    paddy_alerts_t l;
    paddy_alerts_init(&l);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_DOWN) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_LIVE) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_LIVE) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_DOWN) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_DOWN) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_LIVE) == PADDY_TONE_ONLINE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_LIVE) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_401) == PADDY_TONE_NONE);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_LIVE) == PADDY_TONE_NONE);
    /* an outage that ends in a sign-in screen is still not announced as a recovery */
    paddy_alerts_link(&l, PADDY_LINK_DOWN);
    paddy_alerts_link(&l, PADDY_LINK_401);
    CHECK(paddy_alerts_link(&l, PADDY_LINK_LIVE) == PADDY_TONE_NONE);
}


/* ---- one tone per printer change (the same walk as internal/demo/tones_test.go) ---- */
static paddy_state_t st_(const char *phase, int pct, int layer, double bed) {
    paddy_state_t s = mk(phase, 78, "", true);
    s.percent = pct;
    s.layer = layer;
    s.bed_now = bed;
    return s;
}

static void test_tone_walk(void) {
    paddy_alerts_t a;
    paddy_alerts_init(&a);
    paddy_state_t s;
    s = st_("idle", 0, 0, 25);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_NONE);
    s = st_("printing", 37, 74, 60);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_STARTED);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_FIRSTLAYER);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_NONE);
    s = st_("paused", 52, 104, 60);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_PAUSED);
    snprintf(s.error, sizeof s.error, "AMS filament ran out.");
    s.trays[0].remain = 0;
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_RUNOUT);
    s.door = true;
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_DOOR);
    s = st_("printing", 37, 74, 60);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_NONE);
    s.trays[0].remain = 8;
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_WARNING);
    s = st_("printing", 97, 194, 60);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_NEARLY);
    s = st_("done", 100, 200, 58);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_SUCCESS);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_NONE);
    s = st_("idle", 0, 0, 25);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_COOLED);
    s = st_("failed", 63, 126, 54);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_FAILED);
    s = st_("idle", 0, 0, 25);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_NONE); /* a failed print never plays the jingle */
    s = st_("idle", 0, 0, 25);
    s.online = false;
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_OFFLINE);
    s = st_("printing", 37, 74, 60);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_ONLINE);
    s = st_("idle", 0, 0, 25);
    snprintf(s.firmware_new, sizeof s.firmware_new, "01.09.00.00");
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_UPDATE);
    CHECK(paddy_alerts_state(&a, &s) == PADDY_TONE_NONE);
}

/* the table here is the same one web/tones.js has, name for name and note for note, and no two sound alike */
static void test_tone_table(void) {
    FILE *f = fopen("../../web/tones.js", "r");
    CHECK(f != NULL);
    char *js = calloc(1, 16384);
    CHECK(js && f && fread(js, 1, 16383, f) > 100);
    if (f) fclose(f);
    int found = 0;
    for (paddy_tone_t t = PADDY_TONE_SUCCESS; t < PADDY_TONE_COUNT; t++) {
        char key[40];
        snprintf(key, sizeof key, "\n %s:[[", paddy_tone_name(t));
        const char *p = strstr(js, key);
        CHECK(p != NULL);
        if (!p) continue;
        p += strlen(key);
        const paddy_note_t *n;
        int count = paddy_tone_notes(t, &n);
        CHECK(count > 0);
        for (int i = 0; i < count; i++) {
            double hz, st, len;
            CHECK(sscanf(p, "%lf,%lf,%lf", &hz, &st, &len) == 3);
            CHECK((int)hz == n[i].hz && (int)(st * 1000 + 0.5) == n[i].start_ms && (int)(len * 1000 + 0.5) == n[i].len_ms);
            while (*p && *p != ']') p++;
            p++;
            while (*p && *p != '[') p++;
            p++;
        }
        found++;
        for (paddy_tone_t u = PADDY_TONE_SUCCESS; u < t; u++) { /* no twins */
            const paddy_note_t *m;
            int mc = paddy_tone_notes(u, &m);
            bool same = mc == count;
            for (int i = 0; same && i < count; i++) same = m[i].hz == n[i].hz && m[i].start_ms == n[i].start_ms && m[i].len_ms == n[i].len_ms;
            CHECK(!same);
        }
        /* every tone plays in Alerts and All taps (not Tap in Alerts), never in Off; in quiet hours only error tones */
        CHECK(!paddy_sound_allowed(PADDY_SOUND_OFF, t));
        CHECK(paddy_sound_allowed(PADDY_SOUND_ALL, t));
        CHECK(paddy_sound_allowed(PADDY_SOUND_ALERTS, t) == (t != PADDY_TONE_TAP));
        CHECK(paddy_sound_allowed_quiet(PADDY_SOUND_ALERTS, t, true) == (t != PADDY_TONE_TAP && paddy_tone_is_error(t)));
        CHECK(paddy_sound_allowed_quiet(PADDY_SOUND_ALERTS, t, false) == (t != PADDY_TONE_TAP));
    }
    CHECK(found == PADDY_TONE_COUNT - 1);
    free(js);
    CHECK(paddy_tone_is_error(PADDY_TONE_FAILED) && paddy_tone_is_error(PADDY_TONE_RUNOUT) && paddy_tone_is_error(PADDY_TONE_DOOR) &&
          paddy_tone_is_error(PADDY_TONE_ERROR) && !paddy_tone_is_error(PADDY_TONE_SUCCESS) && !paddy_tone_is_error(PADDY_TONE_WARNING));
    CHECK(!strcmp(paddy_tone_name(PADDY_TONE_NONE), "") && !strcmp(paddy_tone_name(PADDY_TONE_COUNT), ""));
    /* every tone renders inside the buffer the speaker task allows (1000 ms) */
    for (paddy_tone_t t = PADDY_TONE_SUCCESS; t < PADDY_TONE_COUNT; t++) CHECK(paddy_tone_ms(t) <= 1000);
    CHECK(paddy_volume_clamp(0) == 2 && paddy_volume_clamp(9) == 2 && paddy_volume_clamp(1) == 1 && paddy_volume_clamp(3) == 3);
    CHECK(paddy_volume_pct(1) < paddy_volume_pct(2) && paddy_volume_pct(2) < paddy_volume_pct(3) && paddy_volume_pct(3) == 100);
}


/* ---- the screen saver: stages, the roaming clock, burn-in care (same vectors as internal/demo/saver_test.go) ---- */
static void test_recent_use(void) {
    paddy_hist_t h;
    const char *j = "{\"ratio\":1,\"samples\":0,\"prints\":[],\"totals\":{\"hours\":5,\"prints\":6,\"done\":5,\"failed\":1,\"successPct\":83},"
                    "\"week\":{\"prints\":2,\"hours\":3.5},\"month\":{\"prints\":4,\"hours\":12},\"maintenance\":[]}";
    CHECK(paddy_hist_parse(j, strlen(j), &h) && h.week_prints == 2 && h.week_hours == 3.5 && h.month_prints == 4 && h.month_hours == 12 && h.total_prints == 6);
    const char *old = "{\"ratio\":1,\"totals\":{\"prints\":1},\"prints\":[]}"; /* a server from before this was added */
    CHECK(paddy_hist_parse(old, strlen(old), &h) && h.week_prints == 0 && h.month_hours == 0);
}

static void test_door_and_firmware(void) {
    paddy_state_t s;
    const char *j = "{\"online\":true,\"caps\":{\"chamber\":true,\"door\":true,\"lights\":1,\"camera\":\"rtsp322\",\"tested\":false},\"door\":true,\"firmwareNew\":\"01.09.00.00\",\"phase\":\"paused\"}";
    CHECK(paddy_state_parse(j, strlen(j), &s));
    CHECK(s.door && s.caps_door && !strcmp(s.firmware_new, "01.09.00.00") && s.online);
    const char *p1s = "{\"online\":true,\"caps\":{\"chamber\":false,\"door\":false,\"lights\":1},\"door\":true,\"phase\":\"idle\"}";
    CHECK(paddy_state_parse(p1s, strlen(p1s), &s));
    CHECK(s.door && !s.caps_door && !s.firmware_new[0]); /* a model without a door sensor: the screens ignore door */
}

static void test_saver(void) {
    CHECK(paddy_off_clamp(0) == 0 && paddy_off_clamp(10) == 10 && paddy_off_clamp(30) == 30 && paddy_off_clamp(60) == 60);
    CHECK(paddy_off_clamp(7) == 30 && paddy_off_clamp(-1) == 30);
    CHECK(paddy_dim_clamp(0) == 2 && paddy_dim_clamp(4) == 2 && paddy_dim_pct(1) == 5 && paddy_dim_pct(2) == 12 && paddy_dim_pct(3) == 25);
    /* stages in order: full, dim, off (10 minute idle delay, 30 minute screen-off delay) */
    CHECK(paddy_idle_stage(10, 30, 0, false, false) == PADDY_SCREEN_FULL);
    CHECK(paddy_idle_stage(10, 30, 599999, false, false) == PADDY_SCREEN_FULL);
    CHECK(paddy_idle_stage(10, 30, 600000, false, false) == PADDY_SCREEN_DIM);
    CHECK(paddy_idle_stage(10, 30, 600000 + 1799999, false, false) == PADDY_SCREEN_DIM);
    CHECK(paddy_idle_stage(10, 30, 600000 + 1800000, false, false) == PADDY_SCREEN_OFF);
    /* never: the saver, but no screen-off */
    CHECK(paddy_idle_stage(2, 0, 4000000, false, false) == PADDY_SCREEN_DIM);
    /* saver off: always full */
    CHECK(paddy_idle_stage(0, 30, 99999999, false, false) == PADDY_SCREEN_FULL);
    /* a print running or an alert waiting keeps the dim saver and never the black screen */
    CHECK(paddy_idle_stage(2, 10, 99999999, false, true) == PADDY_SCREEN_DIM);
    /* the camera, a sheet and so on keep it full */
    CHECK(paddy_idle_stage(2, 10, 99999999, true, false) == PADDY_SCREEN_FULL);
    /* only the live camera while a print runs holds the saver off: a dialog, a done card or offline never do */
    CHECK(paddy_saver_blocked(true, true) && !paddy_saver_blocked(true, false) && !paddy_saver_blocked(false, true) && !paddy_saver_blocked(false, false));
    CHECK(paddy_idle_stage(5, 30, 300000, paddy_saver_blocked(false, false), false) == PADDY_SCREEN_DIM);
    CHECK(paddy_idle_stage(5, 30, 299999, paddy_saver_blocked(false, false), false) == PADDY_SCREEN_FULL);
    /* an unanswered alert or a running print stays dim, never off, however long */
    CHECK(paddy_idle_stage(5, 10, 300000 + 99999999, false, true) == PADDY_SCREEN_DIM);
    /* timed dialogs: toast 6 s, alert prompt 60 s, done card 60 s, sheet 30 s; the rest never */
    CHECK(paddy_dialog_timeout_s(PADDY_DLG_TOAST) == 6 && paddy_dialog_timeout_s(PADDY_DLG_ALERT) == 60);
    CHECK(paddy_dialog_timeout_s(PADDY_DLG_DONE) == 0 && paddy_dialog_timeout_s(PADDY_DLG_SHEET) == 30);
    CHECK(paddy_dialog_timeout_s(PADDY_DLG_NONE) == 0 && paddy_dialog_left_s(PADDY_DLG_NONE, 5000) == -1);
    CHECK(paddy_dialog_left_s(PADDY_DLG_ALERT, 0) == 60 && paddy_dialog_left_s(PADDY_DLG_ALERT, 1) == 60);
    CHECK(paddy_dialog_left_s(PADDY_DLG_ALERT, 40000) == 20 && paddy_dialog_left_s(PADDY_DLG_ALERT, 59001) == 1);
    CHECK(paddy_dialog_left_s(PADDY_DLG_ALERT, 60000) == 0 && paddy_dialog_left_s(PADDY_DLG_ALERT, 90000) == 0);
    CHECK(paddy_dialog_pct(PADDY_DLG_SHEET, 0) == 100 && paddy_dialog_pct(PADDY_DLG_SHEET, 15000) == 50 && paddy_dialog_pct(PADDY_DLG_SHEET, 30000) == 0);
    CHECK(paddy_dialog_pct(PADDY_DLG_NONE, 0) == 0);
    /* the roaming clock: the same spots as web/saver.js */
    static const struct { uint32_t n; int x, y; uint32_t ms; } V[] = {
        {0, 106, 94, 34317}, {1, 421, 260, 38370}, {2, 515, 69, 30548}, {3, 149, 268, 40510},
        {4, 35, 49, 31347}, {5, 436, 246, 37574}, {6, 567, 14, 45576}, {7, 174, 286, 31110}};
    for (size_t i = 0; i < sizeof V / sizeof V[0]; i++) {
        int x, y;
        paddy_saver_spot(V[i].n, 680, 400, 1280, 720, &x, &y);
        CHECK(x == V[i].x && y == V[i].y);
        CHECK(paddy_saver_hop_ms(V[i].n) == V[i].ms);
    }
    /* always on screen, hops 30 to 60 s, and two hops in a row are far apart, for several box and screen sizes */
    static const int B[][4] = {{680, 400, 1280, 720}, {820, 420, 1280, 720}, {640, 420, 720, 1280}, {680, 400, 1700, 720}};
    for (int b = 0; b < 4; b++) {
        int px = -1, py = -1, moved_min = 1 << 30;
        for (uint32_t n = 0; n < 3000; n++) {
            int x, y;
            paddy_saver_spot(n, B[b][0], B[b][1], B[b][2], B[b][3], &x, &y);
            CHECK(x >= 12 && y >= 12 && x + B[b][0] <= B[b][2] - 12 && y + B[b][1] <= B[b][3] - 12);
            uint32_t ms = paddy_saver_hop_ms(n);
            CHECK(ms >= 30000 && ms <= 60000);
            if (px >= 0) {
                int d = abs(x - px) + abs(y - py);
                if (d < moved_min) moved_min = d;
            }
            px = x;
            py = y;
        }
        CHECK(moved_min >= 100);
    }
    /* a box bigger than the screen still gives a spot inside it (no negative room) */
    int x, y;
    paddy_saver_spot(5, 2000, 2000, 1280, 720, &x, &y);
    CHECK(x == 12 && y == 12);
    /* the failed mode */
    paddy_state_t f = mk("failed", 80, "The nozzle is clogged.", true);
    f.ended_at = 5;
    paddy_view_t v;
    paddy_view_derive(&f, false, &v);
    CHECK(v.mode == PADDY_MODE_FAILED);
}

/* ---- the planned features, now built ---- */
static void test_features(void) {
    const char *m; char path[160];
    /* routes */
    for (int w = PADDY_API_SERVER; w < PADDY_API_LAST; w++) CHECK(paddy_api_route(w, "x", &m, path, sizeof path));
    CHECK(!paddy_api_route(PADDY_API_LAST, "", &m, path, sizeof path) && !paddy_api_route(5, "", &m, path, sizeof path));
    CHECK(paddy_api_route(PADDY_API_DEVDEL, "a b/1", &m, path, sizeof path) && !strcmp(m, "DELETE") && !strcmp(path, "/api/devices?id=a%20b%2F1"));
    CHECK(paddy_api_route(PADDY_API_QSTART, NULL, &m, path, sizeof path) && !strcmp(m, "POST") && !strcmp(path, "/api/queue/start"));

    /* server */
    paddy_server_t sv;
    const char *sj = "{\"version\":\"0.4.1\",\"uptime\":7500,\"urls\":[\"http://192.0.2.10:8080\",\"http://192.0.2.11:8080\"],\"https\":false,\"devices\":3,\"camera\":true,\"signin\":true}";
    CHECK(paddy_server_parse(sj, strlen(sj), &sv) && !strcmp(sv.version, "0.4.1") && sv.uptime == 7500 && !strcmp(sv.url, "192.0.2.10:8080") && !sv.https && sv.devices == 3);
    CHECK(!paddy_server_parse("[]", 2, &sv) && !paddy_server_parse("", 0, &sv) && !paddy_server_parse("{\"urls\":[", 9, &sv));
    CHECK(paddy_server_parse("{\"urls\":[]}", 11, &sv) && !sv.url[0]);
    char t[64];
    paddy_uptime_text(t, sizeof t, 300); CHECK(!strcmp(t, "5 min"));
    paddy_uptime_text(t, sizeof t, 12000); CHECK(!strcmp(t, "3 h 20 min"));
    paddy_uptime_text(t, sizeof t, 3 * 86400); CHECK(!strcmp(t, "3 days"));

    /* the server's speaker test */
    {
        paddy_state_t ss;
        const char *sj = "{\"phase\":\"idle\",\"soundTest\":1765000000123}";
        CHECK(paddy_state_parse(sj, strlen(sj), &ss) && ss.sound_test == 1765000000123LL);
        CHECK(paddy_state_parse("{\"phase\":\"idle\"}", 18, &ss) && ss.sound_test == 0);
    }
    /* the time zone */
    {
        paddy_state_t zs;
        const char *zj = "{\"phase\":\"idle\",\"zone\":\"EST\",\"zoneName\":\"America/New_York\",\"utcOffset\":-18000,\"now\":1765000000}";
        CHECK(paddy_state_parse(zj, strlen(zj), &zs) && !strcmp(zs.zone_name, "America/New_York") && zs.utc_offset == -18000);
        char zb[80];
        paddy_body_zone(zb, sizeof zb, "Europe/Paris");
        CHECK(!strcmp(zb, "{\"zone\":\"Europe/Paris\"}"));
        paddy_body_zone(zb, sizeof zb, "");
        CHECK(!strcmp(zb, "{\"zone\":\"\"}"));
    }
    /* Wake when someone is near: the server sends the setting with every state; an older server sends nothing */
    {
        paddy_state_t ps;
        const char *on = "{\"phase\":\"idle\",\"presence\":true,\"presenceLevel\":3}";
        CHECK(paddy_state_parse(on, strlen(on), &ps) && ps.has_presence && ps.presence && ps.presence_level == 3);
        const char *off = "{\"phase\":\"idle\",\"presence\":false,\"presenceLevel\":2}";
        CHECK(paddy_state_parse(off, strlen(off), &ps) && ps.has_presence && !ps.presence && ps.presence_level == 2);
        const char *none = "{\"phase\":\"idle\"}";
        CHECK(paddy_state_parse(none, strlen(none), &ps) && !ps.has_presence && !ps.presence && ps.presence_level == 0);
        char pb[80];
        paddy_body_presence(pb, sizeof pb, true, 1);
        CHECK(!strcmp(pb, "{\"presence\":true,\"presenceLevel\":1}"));
        paddy_body_presence(pb, sizeof pb, false, 9);
        CHECK(!strcmp(pb, "{\"presence\":false,\"presenceLevel\":2}"));
    }
    /* Auto appearance: Auto brightness and the dark hours ride with every state; an older server sends nothing */
    {
        paddy_state_t as;
        const char *on = "{\"phase\":\"idle\",\"autoBright\":true,\"darkFrom\":21,\"darkTo\":0}";
        CHECK(paddy_state_parse(on, strlen(on), &as) && as.has_ambient && as.auto_bright && as.dark_from == 21 && as.dark_to == 0);
        const char *off = "{\"phase\":\"idle\",\"autoBright\":false,\"darkFrom\":19,\"darkTo\":7}";
        CHECK(paddy_state_parse(off, strlen(off), &as) && as.has_ambient && !as.auto_bright && as.dark_from == 19 && as.dark_to == 7);
        const char *none = "{\"phase\":\"idle\"}";
        CHECK(paddy_state_parse(none, strlen(none), &as) && !as.has_ambient && !as.auto_bright && as.dark_from == 0 && as.dark_to == 0);
        char ab[96];
        paddy_body_ambient(ab, sizeof ab, true, 20, 6);
        CHECK(!strcmp(ab, "{\"autoBright\":true,\"darkFrom\":20,\"darkTo\":6}"));
        paddy_body_ambient(ab, sizeof ab, false, 0, 23);
        CHECK(!strcmp(ab, "{\"autoBright\":false,\"darkFrom\":0,\"darkTo\":23}"));
        paddy_body_ambient(ab, sizeof ab, true, 99, -4);
        CHECK(!strcmp(ab, "{\"autoBright\":true,\"darkFrom\":19,\"darkTo\":7}"));
    }
    /* spool grams */
    {
        paddy_tray_t tr;
        memset(&tr, 0, sizeof tr);
        tr.weight = 1000; tr.remain = 72;
        CHECK(paddy_tray_grams(&tr) == 720);
        tr.remain = -1; CHECK(paddy_tray_grams(&tr) == -1);
        tr.remain = 50; tr.weight = 0; CHECK(paddy_tray_grams(&tr) == -1);
        paddy_state_t ts;
        const char *tj = "{\"trays\":[{\"unit\":1,\"slot\":2,\"type\":\"PLA\",\"remain\":40,\"humidity\":4,\"weight\":1000,\"temp\":24.5}]}";
        CHECK(paddy_state_parse(tj, strlen(tj), &ts) && ts.trays[0].weight == 1000 && ts.trays[0].temp > 24.4 && ts.trays[0].temp < 24.6);
    }
    /* printers */
    {
        paddy_printers_t pr;
        const char *pj = "{\"printers\":[{\"id\":\"main\",\"name\":\"Bench\",\"model\":\"P1S\",\"serialTail\":\"6789\",\"ip\":\"192.0.2.5\",\"online\":true,\"firmware\":\"01.08\",\"current\":true}]}";
        CHECK(paddy_printers_parse(pj, strlen(pj), &pr) && pr.loaded && pr.count == 1 && !strcmp(pr.items[0].tail, "6789") && pr.items[0].online && pr.items[0].current);
        CHECK(!paddy_printers_parse("nope", 4, &pr));
        const char *r1; char path[40];
        CHECK(paddy_api_route(PADDY_API_PRINTERS, "", &r1, path, sizeof path) && !strcmp(path, "/api/printers"));
    }
    /* costs */
    paddy_costs_t c;
    const char *cj = "{\"pricePerKg\":22,\"kwhPrice\":0.15,\"watts\":110,\"currency\":\"\xE2\x82\xAC\",\"timelapse\":true}";
    CHECK(paddy_costs_parse(cj, strlen(cj), &c) && c.price_kg == 22 && c.kwh > 0.1499999 && c.kwh < 0.1500001 && c.watts == 110 && c.timelapse && !strcmp(c.currency, "\xE2\x82\xAC"));
    paddy_costs_step(&c, 0, -1); CHECK(c.price_kg == 21);
    paddy_costs_step(&c, 1, 1); CHECK(c.kwh > 0.159 && c.kwh < 0.161);
    paddy_costs_step(&c, 2, -1); CHECK(c.watts == 100);
    for (int i = 0; i < 30; i++) paddy_costs_step(&c, 0, -1);
    CHECK(c.price_kg == 0);
    paddy_money_text(t, sizeof t, "$", 0); CHECK(!strcmp(t, "Off"));
    paddy_money_text(t, sizeof t, "$", 21.5); CHECK(!strcmp(t, "$21.50"));
    char body[300];
    c.price_kg = 22; c.kwh = 0.15; c.watts = 110; snprintf(c.currency, sizeof c.currency, "$");
    paddy_body_costs(body, sizeof body, &c);
    CHECK(!strcmp(body, "{\"pricePerKg\":22.00,\"kwhPrice\":0.15,\"watts\":110,\"currency\":\"$\",\"timelapse\":true,\"lightOff\":true,\"lightOffMin\":5}"));
    CHECK(paddy_costs_parse("{\"lightOff\":false,\"lightOffMin\":15}", 36, &c) && !c.light_off && c.light_min == 15);
    CHECK(paddy_costs_parse("{\"watts\":5}", 12, &c) && c.light_off && c.light_min == 5); /* an older server: the default */
    CHECK(!paddy_costs_parse("nope", 4, &c));
    CHECK(paddy_costs_parse("{\"pricePerKg\":-5}", 17, &c) && c.price_kg == 0);

    /* names: the shared examples (tab5/tests/names.txt), the same file the web test reads */
    {
        FILE *nf = fopen("names.txt", "r");
        if (!nf) nf = fopen("tab5/tests/names.txt", "r");
        CHECK(nf != NULL);
        char ln[400];
        while (nf && fgets(ln, sizeof ln, nf)) {
            if (ln[0] == '#' || ln[0] == '\n') continue;
            ln[strcspn(ln, "\n")] = 0;
            char *p1 = strchr(ln, '|'), *p2 = p1 ? strchr(p1 + 1, '|') : NULL;
            if (!p2) continue;
            *p1 = *p2 = 0;
            char got[160];
            paddy_print_name(ln, p1 + 1, got, sizeof got);
            if (strcmp(got, p2 + 1)) printf("  name \"%s\" gave \"%s\", wanted \"%s\"\n", ln, got, p2 + 1);
            CHECK(!strcmp(got, p2 + 1));
        }
        if (nf) fclose(nf);
    }
    /* names */
    paddy_title_text("Benchy.gcode.3mf", t, sizeof t); CHECK(!strcmp(t, "Benchy"));
    paddy_title_text("a.3mf", t, sizeof t); CHECK(!strcmp(t, "a"));
    paddy_title_text("plain", t, sizeof t); CHECK(!strcmp(t, "plain"));
    paddy_title_text(NULL, t, sizeof t); CHECK(!t[0]);

    /* queue and the plate-clear question */
    paddy_queue_t q;
    const char *qj = "{\"items\":[{\"id\":\"ab12\",\"req\":{\"name\":\"Calibration cube.gcode.3mf\",\"plate\":1},\"addedBy\":\"Sage\"},"
                     "{\"id\":\"cd34\",\"req\":{\"name\":\"Cable clip.gcode.3mf\"},\"addedBy\":\"Quill\",\"startAt\":1700003600}],\"awaitingClear\":true}";
    CHECK(paddy_queue_parse(qj, strlen(qj), &q) && q.count == 2 && !strcmp(q.items[0].id, "ab12") && !strcmp(q.items[1].name, "Cable clip.gcode.3mf") &&
          q.items[1].start_at == 1700003600 && q.awaiting_clear && !strcmp(q.items[0].by, "Sage"));
    CHECK(paddy_queue_next(&q) == 0);
    q.items[0].start_at = 5;
    q.items[1].start_at = 0;
    CHECK(paddy_queue_next(&q) == 1); /* the one nobody scheduled comes first */
    q.items[1].start_at = 1700003600;
    CHECK(paddy_queue_next(&q) == 0);
    CHECK(paddy_plate_question(&q, false, false, PADDY_MODE_DONE, true) && paddy_plate_question(&q, false, false, PADDY_MODE_IDLE, true) &&
          paddy_plate_question(&q, false, false, PADDY_MODE_FAILED, true));
    CHECK(!paddy_plate_question(&q, true, false, PADDY_MODE_DONE, true));      /* "not yet" was said */
    CHECK(!paddy_plate_question(&q, false, true, PADDY_MODE_DONE, true));      /* a view-only screen cannot answer */
    CHECK(!paddy_plate_question(&q, false, false, PADDY_MODE_PRINTING, true)); /* a print is running */
    CHECK(!paddy_plate_question(&q, false, false, PADDY_MODE_PAUSED, true));
    CHECK(!paddy_plate_question(&q, false, false, PADDY_MODE_DONE, false));    /* offline */
    CHECK(!paddy_plate_question(&q, false, false, PADDY_MODE_HEATING, true));  /* preparing: the printer is not free */
    CHECK(!paddy_plate_question(&q, false, false, PADDY_MODE_RUNOUT, true) && !paddy_plate_question(&q, false, false, PADDY_MODE_LOWFIL, true));
    CHECK(paddy_plate_question_holds(&q, false, PADDY_MODE_DONE, true) && paddy_plate_question_holds(&q, false, PADDY_MODE_IDLE, true));
    CHECK(paddy_plate_question_holds(&q, false, PADDY_MODE_DONE, true) && !paddy_plate_question(&q, true, false, PADDY_MODE_DONE, true));
    {
        paddy_queue_t b = q; /* the server says the printer is not free (a print began another way) */
        b.printer_free = false;
        CHECK(!paddy_plate_question(&b, false, false, PADDY_MODE_IDLE, true) && !paddy_plate_question_holds(&b, false, PADDY_MODE_IDLE, true));
        const char *qb = "{\"items\":[{\"id\":\"a\",\"req\":{\"name\":\"x.gcode.3mf\"}}],\"awaitingClear\":true,\"printerFree\":false}";
        CHECK(paddy_queue_parse(qb, strlen(qb), &b) && !b.printer_free && !paddy_plate_question(&b, false, false, PADDY_MODE_DONE, true));
        const char *qo = "{\"items\":[{\"id\":\"a\",\"req\":{\"name\":\"x.gcode.3mf\"}}],\"awaitingClear\":true}";
        CHECK(paddy_queue_parse(qo, strlen(qo), &b) && b.printer_free && paddy_plate_question(&b, false, false, PADDY_MODE_DONE, true));
    }
    q.awaiting_clear = false;
    CHECK(!paddy_plate_question(&q, false, false, PADDY_MODE_DONE, true));
    const char *qe = "{\"items\":null,\"awaitingClear\":false}";
    CHECK(!paddy_queue_parse(qe, strlen(qe), &q) || (q.count == 0 && paddy_queue_next(&q) == -1));
    CHECK(paddy_queue_parse("{\"items\":[],\"awaitingClear\":false}", 34, &q) && q.count == 0 && paddy_queue_next(&q) == -1);
    CHECK(!paddy_plate_question(&q, false, false, PADDY_MODE_DONE, true));
    CHECK(!paddy_queue_parse("{\"items\":[{", 11, &q) && !paddy_queue_parse("", 0, &q));
    paddy_body_id(body, sizeof body, "ab12"); CHECK(!strcmp(body, "{\"id\":\"ab12\"}"));
    paddy_body_qstart(body, sizeof body, "ab\"12", true); CHECK(!strcmp(body, "{\"id\":\"ab\\\"12\",\"force\":true}"));

    /* library, start sheet and check */
    paddy_library_t lib;
    const char *lj = "[{\"name\":\"Cable clip set.gcode.3mf\",\"size\":9,\"plates\":[{\"index\":1,\"seconds\":3100,\"grams\":21,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#e24b4b\",\"usedM\":7,\"usedG\":21}],\"objects\":[],\"hasThumb\":true,\"hasGcode\":true},"
                     "{\"index\":2,\"seconds\":900,\"grams\":4,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"usedG\":4}],\"hasGcode\":true}]},"
                     "{\"name\":\"Two colors.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":9400,\"grams\":52.5,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"color\":\"#1f74ff\",\"usedG\":40},{\"id\":2,\"type\":\"PETG\",\"color\":\"#f5c542\",\"usedG\":12.5}],\"hasGcode\":true}]},"
                     "{\"name\":\"Not sliced yet.3mf\",\"plates\":null,\"error\":\"This file has no print information.\"}]";
    CHECK(paddy_library_parse(lj, strlen(lj), &lib) && lib.count == 3 && lib.files[0].plate_count == 2 && lib.files[1].plates[0].fil_count == 2 &&
          !strcmp(lib.files[1].plates[0].fil[1].type, "PETG") && lib.files[2].error[0] && lib.files[2].plate_count == 0 && lib.files[0].plates[0].has_gcode);
    paddy_file_line(&lib.files[0], 1.0, 0, t, sizeof t); CHECK(!strcmp(t, "52 min | 21 g | 2 plates"));
    paddy_file_line(&lib.files[1], 1.0, 0, t, sizeof t); CHECK(!strcmp(t, "2 h 37 m | 53 g"));
    paddy_file_line(&lib.files[1], 2.0, 5, t, sizeof t); CHECK(!strcmp(t, "5 h 13 m | 53 g")); /* learned ratio applies after 5 prints */
    paddy_file_line(&lib.files[2], 1.0, 0, t, sizeof t); CHECK(!strcmp(t, "Not sliced"));
    paddy_costs_t price = {true, 22, 0.15, 110, "$", false, true, 5};
    paddy_cost_text(&price, &lib.files[0].plates[0], 1.0, 0, t, sizeof t); CHECK(!strcmp(t, "$0.46 filament, $0.01 power"));
    price.kwh = 0; paddy_cost_text(&price, &lib.files[0].plates[0], 1.0, 0, t, sizeof t); CHECK(!strcmp(t, "$0.46 filament"));
    price.price_kg = 0; paddy_cost_text(&price, &lib.files[0].plates[0], 1.0, 0, t, sizeof t); CHECK(!t[0]);
    CHECK(!paddy_library_parse("{}", 2, &lib) && !paddy_library_parse("[{", 2, &lib));
    CHECK(paddy_library_parse("[]", 2, &lib) && lib.count == 0 && lib.loaded);

    paddy_state_t st;
    memset(&st, 0, sizeof st);
    st.tray_count = 4;
    const char *types[4] = {"PLA", "PETG", "", "PLA"};
    for (int i = 0; i < 4; i++) { st.trays[i].unit = 0; st.trays[i].slot = i; snprintf(st.trays[i].type, sizeof st.trays[i].type, "%s", types[i]); }
    paddy_library_parse(lj, strlen(lj), &lib);
    paddy_start_t s;
    paddy_start_init(&s, 1, &lib, &st);
    CHECK(s.use_ams && s.ams[0] == 0 && s.ams[1] == 1 && s.level && s.flow && s.vibration && !s.timelapse); /* PLA to slot 1, PETG to slot 2 */
    paddy_start_init(&s, 0, &lib, &st);
    CHECK(s.ams[0] == 0);
    paddy_body_check(body, sizeof body, &s, &lib);
    CHECK(strstr(body, "\"name\":\"Cable clip set.gcode.3mf\"") && strstr(body, "\"plate\":1") && strstr(body, "\"ams\":[0]") && strstr(body, "\"bedLeveling\":true") && !strstr(body, "force"));
    s.plate = 1;
    paddy_body_start(body, sizeof body, &s, &lib, true);
    CHECK(strstr(body, "\"plate\":2") && strstr(body, "\"force\":true"));
    s.use_ams = false;
    paddy_body_start(body, sizeof body, &s, &lib, false);
    CHECK(strstr(body, "\"useAms\":false") && strstr(body, "\"ams\":[]") && strstr(body, "\"force\":false"));
    st.tray_count = 0; /* no AMS at all: the spool holder */
    paddy_start_init(&s, 0, &lib, &st);
    CHECK(!s.use_ams);
    paddy_body_pstart(body, sizeof body, "cache/a b.3mf", true, 3);
    CHECK(strstr(body, "\"source\":\"printer\"") && strstr(body, "\"ams\":[3]") && strstr(body, "cache/a b.3mf"));
    paddy_body_pstart(body, sizeof body, "x.3mf", false, 0); CHECK(strstr(body, "\"useAms\":false") && strstr(body, "\"ams\":[]"));
    paddy_pfile_t pf[PADDY_PF_MAX];
    const char *pj = "[{\"name\":\"Benchy.gcode.3mf\",\"path\":\"Benchy.gcode.3mf\",\"size\":3145728},{\"name\":\"b.3mf\",\"path\":\"cache/b.3mf\",\"size\":10}]";
    CHECK(paddy_pfiles_parse(pj, strlen(pj), pf, PADDY_PF_MAX) == 2 && !strcmp(pf[1].path, "cache/b.3mf") && pf[0].size == 3145728);
    CHECK(paddy_pfiles_parse("[]", 2, pf, PADDY_PF_MAX) == 0 && paddy_pfiles_parse("{}", 2, pf, PADDY_PF_MAX) == -1);

    /* the model sites: the Find something to print screen */
    paddy_site_t sites[PADDY_SITE_MAX];
    const char *stj = "{\"sites\":[{\"name\":\"MakerWorld\",\"url\":\"https://makerworld.com/\",\"hosts\":[\"makerworld.com\"],\"note\":\"Bambu's site.\"},"
                      "{\"name\":\"Mine\",\"url\":\"https://models.example.net/\"},{\"name\":\"\",\"url\":\"https://x.example/\"}],\"custom\":true}";
    CHECK(paddy_sites_parse(stj, strlen(stj), sites, PADDY_SITE_MAX) == 2 && !strcmp(sites[0].name, "MakerWorld") && !strcmp(sites[0].note, "Bambu's site.") &&
          !strcmp(sites[1].url, "https://models.example.net/") && !sites[1].note[0]);
    CHECK(paddy_sites_parse("{\"sites\":[]}", 13, sites, PADDY_SITE_MAX) == 0 && paddy_sites_parse("[]", 2, sites, PADDY_SITE_MAX) == -1);
    CHECK(paddy_sites_parse(stj, strlen(stj), sites, 1) == 1);

    paddy_check_t ck;
    const char *kj = "{\"problems\":[\"Slot 2 is empty. Load PETG or pick another slot.\"],\"warnings\":[\"Color 1 needs PLA but slot 1 holds PETG.\",\"b\",\"c\",\"d\"]}";
    CHECK(paddy_check_parse(kj, strlen(kj), &ck) && !ck.ok && ck.problems == 1 && ck.warnings == 3 && !strcmp(ck.warning[1], "b"));
    CHECK(paddy_check_parse("{\"problems\":[],\"warnings\":[]}", 29, &ck) && ck.ok && !ck.problems && !ck.warnings);
    CHECK(!paddy_check_parse("[1]", 3, &ck));

    /* objects */
    paddy_objects_t ob;
    const char *oj = "{\"found\":true,\"name\":\"Cable clip set.gcode.3mf\",\"plate\":1,\"imageW\":512,\"imageH\":384,\"objects\":["
                     "{\"id\":301,\"name\":\"Clip A\",\"skipped\":false,\"bbox\":[60,90,150,170]},{\"id\":302,\"name\":\"Clip B\",\"skipped\":true,\"bbox\":[200,90,290,170]},{\"id\":303,\"name\":\"No box\",\"skipped\":false}]}";
    CHECK(paddy_objects_parse(oj, strlen(oj), &ob) && ob.found && ob.count == 3 && ob.objs[0].has_box && ob.objs[0].box[2] == 150 && ob.objs[1].skipped && !ob.objs[2].has_box && ob.image_w == 512);
    bool sel[PADDY_OBJ_MAX] = {false};
    sel[0] = true;
    CHECK(!paddy_skip_would_stop_all(&ob, sel));
    sel[2] = true;
    CHECK(paddy_skip_would_stop_all(&ob, sel));
    int ids[2] = {301, 303};
    paddy_body_skip(body, sizeof body, ids, 2); CHECK(!strcmp(body, "{\"ids\":[301,303]}"));
    paddy_body_skip(body, sizeof body, ids, 0); CHECK(!strcmp(body, "{\"ids\":[]}"));
    const char *nf = "{\"found\":false,\"name\":\"\",\"plate\":0,\"imageW\":0,\"imageH\":0,\"objects\":null}";
    CHECK(paddy_objects_parse(nf, strlen(nf), &ob) && !ob.found && ob.count == 0 && ob.image_w == 512);
    CHECK(paddy_objects_parse("{}", 2, &ob) && !ob.found);
    CHECK(!paddy_objects_parse("[", 1, &ob));

    /* timelapse */
    paddy_tl_t tl[PADDY_TL_MAX];
    const char *tj = "[{\"id\":\"20261205-010203_Benchy\",\"name\":\"Benchy\",\"when\":\"20261205-010203\",\"frames\":14,\"live\":false},{\"id\":\"x\",\"name\":\"Live one\",\"frames\":3,\"live\":true}]";
    CHECK(paddy_tl_parse(tj, strlen(tj), tl, PADDY_TL_MAX) == 2 && tl[0].frames == 14 && tl[1].live && !strcmp(tl[0].name, "Benchy"));
    {
        paddy_tvs_t tv;
        const char *vj = "{\"videos\":[{\"name\":\"a.mp4\",\"size\":3145728,\"when\":\"2026-12-05T10:11:12Z\"}],\"status\":{\"state\":\"nosd\",\"message\":\"No card\"},\"fetch\":true,\"keepDays\":30}";
        CHECK(paddy_tvs_parse(vj, strlen(vj), &tv) && tv.n == 1 && tv.v[0].size_kb == 3072 && !strcmp(tv.v[0].name, "a.mp4") &&
              !strcmp(tv.state, "nosd") && !strcmp(tv.message, "No card") && tv.fetch);
        const char *nj = "{\"videos\":null,\"status\":{\"state\":\"none\",\"message\":\"m\"}}";
        CHECK(paddy_tvs_parse(nj, strlen(nj), &tv) && tv.n == 0 && !tv.fetch && !paddy_tvs_parse("[]", 2, &tv));
        char nb[100];
        paddy_body_name(nb, sizeof nb, "a\"b.mp4");
        CHECK(!strcmp(nb, "{\"name\":\"a\\\"b.mp4\"}"));
    }
    CHECK(paddy_tl_parse("null", 4, tl, PADDY_TL_MAX) == 0 && paddy_tl_parse("[]", 2, tl, PADDY_TL_MAX) == 0 && paddy_tl_parse("{}", 2, tl, PADDY_TL_MAX) == -1);

    /* screens that want to join, and the signed-in list */
    paddy_pending_t pd[PADDY_PEND_MAX];
    const char *dj = "[{\"id\":\"0123456789abcdef\",\"code\":\"4729\",\"name\":\"iPhone\",\"ip\":\"192.0.2.44\",\"age\":12}]";
    CHECK(paddy_pending_parse(dj, strlen(dj), pd, PADDY_PEND_MAX) == 1 && !strcmp(pd[0].code, "4729") && !strcmp(pd[0].name, "iPhone") && !strcmp(pd[0].ip, "192.0.2.44"));
    CHECK(paddy_pending_parse("null", 4, pd, PADDY_PEND_MAX) == 0 && paddy_pending_parse("[]", 2, pd, PADDY_PEND_MAX) == 0 && paddy_pending_parse("x", 1, pd, PADDY_PEND_MAX) == -1);
    paddy_dev_t dv[PADDY_DEV_MAX];
    const char *vj = "[{\"id\":\"d1\",\"name\":\"Tab5\",\"created\":\"2026-12-05T01:00:00Z\",\"lastSeen\":\"2026-12-05T01:02:03Z\",\"role\":\"control\",\"current\":true},"
                     "{\"id\":\"d2\",\"name\":\"Mac\",\"lastSeen\":\"2026-12-04T01:02:03Z\",\"role\":\"view\",\"current\":false}]";
    CHECK(paddy_devices_parse(vj, strlen(vj), dv, PADDY_DEV_MAX) == 2 && dv[0].current && !dv[0].view && dv[1].view && dv[0].last_seen > dv[1].last_seen && dv[1].last_seen > 0);
    CHECK(paddy_devices_parse("null", 4, dv, PADDY_DEV_MAX) == 0 && paddy_devices_parse("{}", 2, dv, PADDY_DEV_MAX) == -1);
    paddy_body_decide(body, sizeof body, "0123", false); CHECK(!strcmp(body, "{\"id\":\"0123\",\"role\":\"control\"}"));
    paddy_body_decide(body, sizeof body, "0123", true); CHECK(!strcmp(body, "{\"id\":\"0123\",\"role\":\"view\"}"));
    paddy_body_role(body, sizeof body, "d2", true); CHECK(!strcmp(body, "{\"id\":\"d2\",\"role\":\"view\"}"));
    paddy_body_person_pin(body, sizeof body, "a1b2", "2468"); CHECK(!strcmp(body, "{\"id\":\"a1b2\",\"pin\":\"2468\"}"));

    /* damaged input never crashes any of the parsers */
    static const char *bad[] = {"", "{", "[", "{\"items\":[{\"id\":", "[{\"name\":\"x\",\"plates\":[{\"filaments\":[{", "null", "\"s\"", "[1,2,3]", "{\"a\":{\"b\":{\"c\":{\"d\":{\"e\":{\"f\":{\"g\":{\"h\":{\"i\":{\"j\":{\"k\":{\"l\":{\"m\":1}}}}}}}}}}}}}"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        size_t l = strlen(bad[i]);
        paddy_server_parse(bad[i], l, &sv); paddy_costs_parse(bad[i], l, &c); paddy_queue_parse(bad[i], l, &q);
        paddy_library_parse(bad[i], l, &lib); paddy_check_parse(bad[i], l, &ck); paddy_objects_parse(bad[i], l, &ob);
        paddy_tl_parse(bad[i], l, tl, PADDY_TL_MAX); paddy_pending_parse(bad[i], l, pd, PADDY_PEND_MAX);
        paddy_devices_parse(bad[i], l, dv, PADDY_DEV_MAX); paddy_pfiles_parse(bad[i], l, pf, PADDY_PF_MAX);
    }
}

/* ======== later batches ======== */

static void test_state_more(void) {
    static paddy_state_t s;
    const char *j =
        "{\"online\":true,\"phase\":\"paused\",\"error\":\"Filament ran out in slot 1.\",\"errorCode\":\"0700 2000\","
        "\"askAlerts\":true,\"printId\":\"1700000100\",\"alerts\":[{\"code\":\"0300 400C\",\"text\":\"The nozzle is clogged.\"},"
        "{\"code\":\"0500 0100\",\"text\":\"Door open.\"}]}";
    CHECK(paddy_state_parse(j, strlen(j), &s));
    CHECK(!strcmp(s.error_code, "0700 2000") && s.ask_alerts && s.print_id == 1700000100);
    CHECK(s.alert_count == 2 && !strcmp(s.alerts[0].code, "0300 400C") && !strcmp(s.alerts[1].text, "Door open."));
    const char *k = "{\"online\":true,\"alerts\":null,\"printId\":1700000200,\"askAlerts\":false}";
    CHECK(paddy_state_parse(k, strlen(k), &s) && s.alert_count == 0 && s.print_id == 1700000200 && !s.ask_alerts);
    /* more notices than fit are cut, not overrun */
    char many[1200] = "{\"alerts\":[";
    for (int i = 0; i < 9; i++) strcat(many, i ? ",{\"code\":\"a\",\"text\":\"b\"}" : "{\"code\":\"a\",\"text\":\"b\"}");
    strcat(many, "]}");
    CHECK(paddy_state_parse(many, strlen(many), &s) && s.alert_count == PADDY_MAX_NOTICES);
}

static void test_session(void) {
    paddy_session_t s;
    const char *a = "{\"authed\":true,\"open\":false,\"role\":\"view\"}";
    CHECK(paddy_session_parse(a, strlen(a), &s) && s.authed && !s.open && s.view);
    const char *b = "{\"authed\":true,\"open\":true,\"role\":\"control\"}";
    CHECK(paddy_session_parse(b, strlen(b), &s) && s.open && !s.view);
    const char *c = "{\"authed\":false,\"open\":false}"; /* an older server sends no role */
    CHECK(paddy_session_parse(c, strlen(c), &s) && !s.authed && !s.view);
    CHECK(!paddy_session_parse("nope", 4, &s));
}

static void test_units_clock(void) {
    char t[32], ap[3];
    CHECK(paddy_temp_value(215, PADDY_UNITS_C) == 215 && paddy_temp_value(215, PADDY_UNITS_F) == 419);
    CHECK(paddy_temp_value(60.4, PADDY_UNITS_F) == 140 && paddy_temp_value(0, PADDY_UNITS_F) == 32);
    CHECK(paddy_temp_value(-10, PADDY_UNITS_C) == -10);
    paddy_temp_text(t, sizeof t, 60, PADDY_UNITS_F);
    CHECK(!strcmp(t, "140\xC2\xB0" "F"));
    /* 1700000000 is 2023-11-14 22:13:20 UTC */
    int h, m;
    paddy_local_hm(1700000000, 0, &h, &m);
    CHECK(h == 22 && m == 13);
    paddy_local_hm(1700000000, -300, &h, &m);
    CHECK(h == 17 && m == 13);
    paddy_local_hm(1700000000, 570, &h, &m); /* UTC+9:30 crosses midnight */
    CHECK(h == 7 && m == 43);
    paddy_local_hm(-60, 0, &h, &m); /* before 1970 still wraps */
    CHECK(h == 23 && m == 59);
    paddy_clock_text(t, sizeof t, 1700000000, -300, false);
    CHECK(!strcmp(t, "5:13 PM"));
    paddy_clock_text(t, sizeof t, 1700000000, -300, true);
    CHECK(!strcmp(t, "17:13"));
    paddy_clock_text(t, sizeof t, 0, 0, false);
    CHECK(t[0] == 0);
    paddy_clock_text(t, sizeof t, 1699999980 - 22 * 3600 - 13 * 60 + 5 * 60, 0, false); /* 00:05 UTC */
    CHECK(!strcmp(t, "12:05 AM"));
    paddy_clock_big(t, sizeof t, ap, 1700000000, -300, false);
    CHECK(!strcmp(t, "5:13") && !strcmp(ap, "PM"));
    paddy_clock_big(t, sizeof t, ap, 1700000000, -300, true);
    CHECK(!strcmp(t, "17:13") && ap[0] == 0);
    paddy_clock_big(t, sizeof t, ap, 0, 0, true);
    CHECK(!strcmp(t, "--:--"));

    /* the learned ratio counts only from 3 samples */
    CHECK(paddy_minutes_left(100, 1.2, 4) == 100);  /* under 5 prints: the printer's own estimate */
    CHECK(paddy_minutes_left(100, 1.2, 5) == 120);
    CHECK(paddy_minutes_left(95, 1.1, 5) == 105);
    CHECK(paddy_minutes_left(19, 1.2, 9) == 19);   /* never in the last 20 minutes */
    CHECK(paddy_minutes_left(57, 1.0, 20) == 57);  /* ratio 1 (the default): exactly the printer's value */
    paddy_done_at(t, sizeof t, 1700000000, 120, -300, false);
    CHECK(!strcmp(t, "Done at 7:13 PM"));
    paddy_done_at(t, sizeof t, 1700000000, 0, 0, false);
    CHECK(t[0] == 0);
    paddy_done_at(t, sizeof t, 0, 50, 0, false);
    CHECK(t[0] == 0);
    paddy_dur_text(t, sizeof t, 59);
    CHECK(!strcmp(t, "59 min"));
    paddy_dur_text(t, sizeof t, 125);
    CHECK(!strcmp(t, "2 h 5 m"));
    CHECK(paddy_rfc3339("2023-11-14T22:13:20Z") == 1700000000);
    CHECK(paddy_rfc3339("2023-11-14T17:13:20.123456789-05:00") == 1700000000);
    CHECK(paddy_rfc3339("2023-11-15T07:43:20+09:30") == 1700000000);
    CHECK(paddy_rfc3339("garbage") == 0 && paddy_rfc3339("2023-13-14T22:13:20Z") == 0);
    CHECK(paddy_rfc3339("2024-02-29T00:00:00Z") == 1709164800);
}

static void test_quiet(void) {
    paddy_quiet_t q = {true, 22, 7};
    /* 1700000000 = 22:13 UTC */
    CHECK(paddy_quiet_active(&q, 1700000000, 0));        /* 22:13 is inside 22 to 7 */
    CHECK(!paddy_quiet_active(&q, 1700000000, -300));    /* 17:13 is not */
    CHECK(paddy_quiet_active(&q, 1700000000 + 8 * 3600, 0)); /* 06:13 the next morning */
    CHECK(!paddy_quiet_active(&q, 1700000000 + 9 * 3600, 0)); /* 07:13 */
    paddy_quiet_t day = {true, 9, 17};
    CHECK(paddy_quiet_active(&day, 1700000000 - 10 * 3600, 0) && !paddy_quiet_active(&day, 1700000000, 0));
    paddy_quiet_t same = {true, 5, 5};
    CHECK(!paddy_quiet_active(&same, 1700000000, 0));
    paddy_quiet_t off = {false, 22, 7};
    CHECK(!paddy_quiet_active(&off, 1700000000, 0));
    CHECK(!paddy_quiet_active(&q, 0, 0)); /* the server's clock is not known yet: do not mute */
    /* only the Error tone passes in the window; the Sounds setting still applies first */
    CHECK(paddy_sound_allowed_quiet(PADDY_SOUND_ALERTS, PADDY_TONE_ERROR, true));
    CHECK(!paddy_sound_allowed_quiet(PADDY_SOUND_ALERTS, PADDY_TONE_SUCCESS, true));
    CHECK(!paddy_sound_allowed_quiet(PADDY_SOUND_ALERTS, PADDY_TONE_WARNING, true));
    CHECK(!paddy_sound_allowed_quiet(PADDY_SOUND_ALL, PADDY_TONE_TAP, true));
    CHECK(paddy_sound_allowed_quiet(PADDY_SOUND_ALERTS, PADDY_TONE_SUCCESS, false));
    CHECK(!paddy_sound_allowed_quiet(PADDY_SOUND_OFF, PADDY_TONE_ERROR, true));
}

static void test_idle(void) {
    CHECK(paddy_idle_clamp(0) == 0 && paddy_idle_clamp(2) == 2 && paddy_idle_clamp(10) == 10 && paddy_idle_clamp(7) == 5);
    paddy_idle_t s = {false};
    CHECK(!paddy_idle_tick(&s, 5, 299999, false));
    CHECK(paddy_idle_tick(&s, 5, 300000, false) && s.saver);
    CHECK(!paddy_idle_tick(&s, 5, 400000, false)); /* already on: no second start */
    /* the first touch only wakes the screen; the next one is a normal touch */
    CHECK(paddy_idle_touch(&s) && !s.saver);
    CHECK(!paddy_idle_touch(&s));
    paddy_idle_t o = {false};
    CHECK(!paddy_idle_tick(&o, 0, 99999999, false));   /* Off */
    CHECK(!paddy_idle_tick(&o, 5, 99999999, true));    /* camera, a sheet or an offline screen blocks it */
    CHECK(paddy_idle_tick(&o, 2, 120000, false));
}

static const char *HIST =
    "{\"ratio\":1.18,\"samples\":5,\"prints\":["
    "{\"name\":\"Benchy\",\"start\":\"2023-11-14T20:00:00Z\",\"end\":\"2023-11-14T22:13:20Z\",\"seconds\":7980,\"result\":\"done\",\"layers\":300,\"est\":6800},"
    "{\"name\":\"Gear\",\"start\":\"2023-11-14T10:00:00-05:00\",\"end\":\"2023-11-14T10:30:00-05:00\",\"seconds\":1800,\"result\":\"failed\",\"layers\":10},"
    "{\"name\":\"Cube\",\"start\":\"2023-11-13T10:00:00Z\",\"end\":\"2023-11-13T11:00:00Z\",\"seconds\":3600,\"result\":\"stopped\",\"layers\":50}],"
    "\"totals\":{\"hours\":3.5,\"prints\":3,\"done\":1,\"failed\":2,\"successPct\":33},"
    "\"maintenance\":[{\"id\":\"plate\",\"name\":\"Wash the build plate\",\"hours\":20,\"sinceHours\":21.5,\"due\":true,\"soon\":true},"
    "{\"id\":\"rods\",\"name\":\"Clean the carbon rods\",\"hours\":100,\"sinceHours\":42,\"due\":false,\"soon\":false}]}";

static void test_hist(void) {
    static paddy_hist_t h;
    CHECK(paddy_hist_parse(HIST, strlen(HIST), &h));
    CHECK(h.loaded && h.ratio > 1.179 && h.ratio < 1.181 && h.samples == 5);
    CHECK(h.total_prints == 3 && h.done == 1 && h.failed == 2 && h.success_pct == 33 && h.total_hours > 3.49);
    CHECK(h.print_count == 3 && !strcmp(h.prints[0].name, "Benchy") && h.prints[0].seconds == 7980);
    CHECK(h.prints[0].end == 1700000000 && !strcmp(h.prints[1].result, "failed") && h.prints[1].end == 1699975800);
    CHECK(h.maint_count == 2 && !strcmp(h.maint[0].id, "plate") && h.maint[0].due && h.maint[1].since == 42);
    CHECK(paddy_maint_pct(&h.maint[0]) == 100 && paddy_maint_pct(&h.maint[1]) == 42);
    char t[48];
    paddy_maint_line(&h.maint[0], t, sizeof t);
    CHECK(!strcmp(t, "Due now"));
    paddy_maint_line(&h.maint[1], t, sizeof t);
    CHECK(!strcmp(t, "58 print hours left"));
    paddy_hours_text(t, sizeof t, 3.5);
    CHECK(!strcmp(t, "3.5 h"));
    paddy_hours_text(t, sizeof t, 42.4);
    CHECK(!strcmp(t, "42 h"));
    /* an empty server: no prints, ratio 1 */
    const char *e = "{\"ratio\":1,\"samples\":0,\"prints\":[],\"totals\":{\"hours\":0,\"prints\":0,\"done\":0,\"failed\":0,\"successPct\":0},\"maintenance\":[]}";
    CHECK(paddy_hist_parse(e, strlen(e), &h) && h.print_count == 0 && h.maint_count == 0 && h.ratio == 1);
    CHECK(!paddy_hist_parse("[]", 2, &h));
    CHECK(!paddy_hist_parse("{\"prints\":[{\"name\":", 19, &h));
    /* 50 prints (what the server sends): the first 8 are kept and the parse still succeeds */
    static char big[16000];
    int o = snprintf(big, sizeof big, "{\"ratio\":1,\"samples\":0,\"prints\":[");
    for (int i = 0; i < 50; i++)
        o += snprintf(big + o, sizeof big - (size_t)o, "%s{\"name\":\"P%d\",\"start\":\"2023-11-14T20:00:00Z\",\"end\":\"2023-11-14T21:00:00Z\",\"seconds\":3600,\"result\":\"done\",\"layers\":1}", i ? "," : "", i);
    snprintf(big + o, sizeof big - (size_t)o, "],\"totals\":{\"hours\":50,\"prints\":50,\"done\":50,\"failed\":0,\"successPct\":100},\"maintenance\":[]}");
    CHECK(paddy_hist_parse(big, strlen(big), &h) && h.print_count == PADDY_HIST_PRINTS && !strcmp(h.prints[7].name, "P7") && h.total_prints == 50);
}

static void test_audit_people(void) {
    paddy_audit_t a[PADDY_AUDIT_MAX];
    const char *j = "[{\"at\":\"2023-11-14T22:13:20Z\",\"who\":\"Tab5\",\"what\":\"paused the print\"},"
                    "{\"at\":\"2023-11-14T22:00:00Z\",\"who\":\"Someone\",\"what\":\"moved X by 10 mm\"}]";
    CHECK(paddy_audit_parse(j, strlen(j), a, PADDY_AUDIT_MAX) == 2);
    CHECK(!strcmp(a[0].who, "Tab5") && !strcmp(a[1].what, "moved X by 10 mm") && a[0].at == 1700000000);
    CHECK(paddy_audit_parse("[]", 2, a, PADDY_AUDIT_MAX) == 0);
    CHECK(paddy_audit_parse("{}", 2, a, PADDY_AUDIT_MAX) == -1);
    CHECK(paddy_audit_parse(j, strlen(j), a, 1) == 1);

    paddy_person_t p[PADDY_PEOPLE_MAX];
    const char *pj = "[{\"id\":\"a1b2\",\"name\":\"Quill\",\"always\":false,\"milestones\":false,\"methods\":[\"ntfy\"]},"
                     "{\"id\":\"c3d4\",\"name\":\"Rover\",\"always\":true,\"milestones\":false,\"methods\":[]}]";
    CHECK(paddy_people_parse(pj, strlen(pj), p, PADDY_PEOPLE_MAX) == 2);
    CHECK(!strcmp(p[0].name, "Quill") && p[0].methods == 1 && !p[0].always && p[1].always && p[1].methods == 0);
    CHECK(paddy_people_parse("[]", 2, p, PADDY_PEOPLE_MAX) == 0);
    CHECK(paddy_people_parse("null", 4, p, PADDY_PEOPLE_MAX) == -1);
    paddy_person_t one;
    CHECK(paddy_person_parse(pj + 1, strchr(pj, '}') - pj, &one) && !strcmp(one.id, "a1b2"));

    paddy_created_t c;
    const char *cj = "{\"person\":{\"id\":\"zz99\",\"name\":\"Nova\",\"always\":false,\"milestones\":false,\"methods\":[\"ntfy\"]},"
                     "\"method\":{\"type\":\"ntfy\",\"target\":\"https://ntfy.example.com/paddy-0a1b2c3d4e5f\"}}";
    CHECK(paddy_created_parse(cj, strlen(cj), &c) && !strcmp(c.person.name, "Nova") && c.has_method && !strcmp(c.type, "ntfy"));
    char host[48], topic[64];
    paddy_ntfy_split(c.target, host, sizeof host, topic, sizeof topic);
    CHECK(!strcmp(host, "ntfy.example.com") && !strcmp(topic, "paddy-0a1b2c3d4e5f"));
    const char *nj = "{\"person\":{\"id\":\"zz99\",\"name\":\"Nova\",\"methods\":[]},\"method\":null}";
    CHECK(paddy_created_parse(nj, strlen(nj), &c) && !c.has_method);
    CHECK(!paddy_created_parse("{}", 2, &c));
}

static void test_bodies_more(void) {
    char b[200];
    paddy_body_cmd(b, sizeof b, "move", "X", -10, 0);
    CHECK(!strcmp(b, "{\"action\":\"move\",\"kind\":\"X\",\"value\":-10}"));
    paddy_body_cmd(b, sizeof b, "extrude", NULL, -5, 0);
    CHECK(!strcmp(b, "{\"action\":\"extrude\",\"value\":-5}"));
    paddy_body_cmd(b, sizeof b, "home", NULL, 0, 0);
    CHECK(!strcmp(b, "{\"action\":\"home\"}"));
    paddy_body_maint(b, sizeof b, "rods");
    CHECK(!strcmp(b, "{\"id\":\"rods\"}"));
    paddy_body_subscribe(b, sizeof b, "a1b2", "1234", true, false);
    CHECK(!strcmp(b, "{\"id\":\"a1b2\",\"pin\":\"1234\",\"always\":true,\"milestones\":false}"));
    paddy_body_create(b, sizeof b, "Q\"x", "1234", "ntfy");
    CHECK(!strcmp(b, "{\"name\":\"Q\\\"x\",\"pin\":\"1234\",\"type\":\"ntfy\"}"));
    paddy_body_method(b, sizeof b, "a1", "1234", "ntfy");
    CHECK(!strcmp(b, "{\"id\":\"a1\",\"pin\":\"1234\",\"type\":\"ntfy\"}"));
    paddy_trim_text("Wait until the printer is idle to move it.\n", b, sizeof b);
    CHECK(!strcmp(b, "Wait until the printer is idle to move it."));
    paddy_trim_text("0123456789", b, 5);
    CHECK(!strcmp(b, "0123"));
}

static void test_move(void) {
    CHECK(paddy_step_clamp(1) == 1 && paddy_step_clamp(50) == 50 && paddy_step_clamp(7) == 10);
    CHECK(paddy_move_allowed(true, PADDY_MODE_IDLE) && paddy_move_allowed(true, PADDY_MODE_DONE));
    CHECK(!paddy_move_allowed(true, PADDY_MODE_PRINTING) && !paddy_move_allowed(true, PADDY_MODE_HEATING));
    CHECK(!paddy_move_allowed(true, PADDY_MODE_PAUSED) && !paddy_move_allowed(true, PADDY_MODE_RUNOUT));
    CHECK(!paddy_move_allowed(false, PADDY_MODE_IDLE));
    CHECK(!strcmp(paddy_move_hint(true, PADDY_MODE_PRINTING), "Wait until the printer is idle to move it."));
    CHECK(paddy_move_hint(true, PADDY_MODE_IDLE)[0] == 0);
    CHECK(paddy_jog_needs_confirm('Z', -10) && !paddy_jog_needs_confirm('Z', 10) && !paddy_jog_needs_confirm('X', -10));
    CHECK(paddy_extrude_mm(1) == 1 && paddy_extrude_mm(50) == 50 && paddy_extrude_mm(80) == 50);
}

static void test_watch(void) {
    paddy_state_t st;
    paddy_watch_chip_t c;
    char js[512];
    /* the state part parses */
    snprintf(js, sizeof js, "{\"online\":true,\"phase\":\"printing\",\"watch\":{\"on\":true,\"status\":\"warning\",\"problem\":\"spaghetti\",\"reason\":\"Loose strands near the nozzle\",\"at\":1000,\"alertAt\":990,\"alert\":\"warning\"}}");
    CHECK(paddy_state_parse(js, strlen(js), &st));
    CHECK(st.has_watch && st.watch_on && !strcmp(st.watch_status, "warning") && st.watch_at == 1000 && st.watch_alert_at == 990);
    paddy_watch_chip(&st, PADDY_MODE_PRINTING, 1180, &c);
    CHECK(c.shown && c.level == PADDY_WATCH_WARN && !strcmp(c.text, "Check the print"));
    CHECK(!strcmp(c.sub, "Loose strands near the nozzle, 3 min ago"));
    /* no reason: the problem in words, as on the web */
    st.watch_reason[0] = 0;
    paddy_watch_chip(&st, PADDY_MODE_PRINTING, 1000, &c);
    CHECK(!strcmp(c.sub, "tangled filament, just now"));
    /* calm, failing, first look, off, idle */
    snprintf(st.watch_status, sizeof st.watch_status, "ok");
    paddy_watch_chip(&st, PADDY_MODE_PAUSED, 1000, &c);
    CHECK(c.level == PADDY_WATCH_CALM && !strcmp(c.text, "Watching, looks fine") && !strcmp(c.sub, "just now"));
    snprintf(st.watch_status, sizeof st.watch_status, "failing");
    paddy_watch_chip(&st, PADDY_MODE_FAILED, 1000, &c);
    CHECK(c.level == PADDY_WATCH_FAIL && !strcmp(c.text, "Looks like it is failing"));
    st.watch_status[0] = 0; st.watch_at = 0;
    paddy_watch_chip(&st, PADDY_MODE_PRINTING, 1000, &c);
    CHECK(c.shown && c.level == PADDY_WATCH_CALM && !strcmp(c.text, "Watching") && !strcmp(c.sub, "first look soon"));
    paddy_watch_chip(&st, PADDY_MODE_IDLE, 1000, &c);
    CHECK(!c.shown);
    st.watch_on = false;
    paddy_watch_chip(&st, PADDY_MODE_PRINTING, 1000, &c);
    CHECK(!c.shown);
    memset(&st, 0, sizeof st); /* an older server sends nothing */
    paddy_watch_chip(&st, PADDY_MODE_PRINTING, 1000, &c);
    CHECK(!c.shown);
    /* the tone: quiet on the first state (a reconnect), once for each new alert, failed for a failing one */
    int64_t last = 0;
    bool primed = false;
    paddy_state_t a;
    memset(&a, 0, sizeof a);
    a.has_watch = true; a.watch_alert_at = 500; snprintf(a.watch_alert, sizeof a.watch_alert, "warning");
    CHECK(paddy_watch_tone(&a, &last, &primed) == PADDY_TONE_NONE);
    CHECK(paddy_watch_tone(&a, &last, &primed) == PADDY_TONE_NONE);
    a.watch_alert_at = 600;
    CHECK(paddy_watch_tone(&a, &last, &primed) == PADDY_TONE_WARNING);
    CHECK(paddy_watch_tone(&a, &last, &primed) == PADDY_TONE_NONE);
    a.watch_alert_at = 700; snprintf(a.watch_alert, sizeof a.watch_alert, "failing");
    CHECK(paddy_watch_tone(&a, &last, &primed) == PADDY_TONE_FAILED);
    a.has_watch = false;
    CHECK(paddy_watch_tone(&a, &last, &primed) == PADDY_TONE_NONE);
}

static void test_item_card(void) {
    paddy_pinfo_t p;
    const char *js = "{\"job\":\"Details\",\"title\":\"AMS 2 Pro Lattice Dry Pods\",\"designer\":\"dedge\",\"filaments\":[{\"type\":\"PETG\",\"color\":\"#1e1edc\",\"name\":\"Blue\"}],"
                     "\"grams\":7.4,\"plate\":2,\"plates\":5,\"partCount\":4,\"parts\":[\"Feeder cover\",\"Clip\",\"Plug\"],\"layerMM\":0.16,\"nozzleMM\":0.4,\"layers\":168,\"source\":\"library\"}";
    CHECK(paddy_pinfo_parse(js, strlen(js), &p));
    CHECK(p.plates == 5 && p.part_count == 4 && !strcmp(p.parts[2], "Plug") && p.layer_mm == 0.16 && p.nozzle_mm == 0.4);
    char t[80], part[120], facts[120], mat[60];
    paddy_pinfo_card(&p, "Job", t, sizeof t, part, sizeof part, facts, sizeof facts, mat, sizeof mat);
    CHECK(!strcmp(t, "AMS 2 Pro Lattice Dry Pods"));
    CHECK(!strcmp(part, "Part: Feeder cover and 3 more  \xC2\xB7  plate 2 of 5"));
    CHECK(!strcmp(facts, "4 parts  \xC2\xB7  0.16 mm layers  \xC2\xB7  0.4 mm nozzle"));
    CHECK(!strcmp(mat, "PETG  \xC2\xB7  7 g"));
    /* one part, no title, no plate count: only what is known */
    memset(&p, 0, sizeof p);
    snprintf(p.parts[0], sizeof p.parts[0], "Cube");
    p.part_count = 1; p.plate = 1;
    paddy_pinfo_card(&p, "Cube job", t, sizeof t, part, sizeof part, facts, sizeof facts, mat, sizeof mat);
    CHECK(!strcmp(t, "Cube job") && !strcmp(part, "Part: Cube  \xC2\xB7  Plate 1") && !strcmp(facts, "1 part") && mat[0] == 0);
    memset(&p, 0, sizeof p);
    paddy_pinfo_card(&p, "x", t, sizeof t, part, sizeof part, facts, sizeof facts, mat, sizeof mat);
    CHECK(part[0] == 0 && facts[0] == 0 && mat[0] == 0);
}

static void test_prep(void) {
    paddy_view_t v;
    paddy_prep_t pr;
    memset(&v, 0, sizeof v);
    v.bed_now = 30; v.bed_target = 60; v.nozzle_now = 25; v.nozzle_target = 220; v.stage = 0;
    paddy_prep(&v, &pr);
    CHECK(!strcmp(pr.step, "Warming the build plate") && !pr.nozzle && pr.now == 30 && pr.target == 60 && pr.pct == 50);
    CHECK(pr.minutes >= 1);
    v.stage = 2; v.bed_now = 60; v.nozzle_now = 110;
    paddy_prep(&v, &pr);
    CHECK(!strcmp(pr.step, "Cleaning the nozzle") && pr.nozzle && pr.now == 110 && pr.target == 220 && pr.pct == 50);
    v.stage = 3; v.nozzle_now = 220;
    paddy_prep(&v, &pr);
    CHECK(!strcmp(pr.step, "Warming the nozzle") && pr.pct == 100 && pr.minutes == 0);
    v.stage = 0; v.bed_target = 0;
    paddy_prep(&v, &pr);
    CHECK(pr.pct == 0 && pr.target == 0);
}

static void test_temp_label(void) {
    CHECK(paddy_temp_label(25, 0) == PADDY_TL_COOL && !strcmp(paddy_temp_label_text(PADDY_TL_COOL), "Cool"));
    CHECK(paddy_temp_label(39, 0) == PADDY_TL_COOL);
    CHECK(paddy_temp_label(42, 0) == PADDY_TL_COOLING);
    CHECK(paddy_temp_label(90, 0) == PADDY_TL_COOLING);
    CHECK(paddy_temp_label(50, 215) == PADDY_TL_HEATING && !strcmp(paddy_temp_label_text(PADDY_TL_HEATING), "Heating"));
    CHECK(paddy_temp_label(270, 270) == PADDY_TL_HOT && !strcmp(paddy_temp_label_text(PADDY_TL_HOT), "Hot"));
    CHECK(paddy_temp_label(268, 270) == PADDY_TL_HOT);
    CHECK(paddy_temp_label(90, 90) == PADDY_TL_HOT);
}

static void test_fil_used(void) {
    paddy_state_t st;
    paddy_pinfo_t p;
    bool used[4], known;
    memset(&st, 0, sizeof st);
    memset(&p, 0, sizeof p);
    st.tray_count = 4;
    snprintf(st.trays[0].type, sizeof st.trays[0].type, "PLA"); snprintf(st.trays[0].color, sizeof st.trays[0].color, "#ff8800");
    snprintf(st.trays[1].type, sizeof st.trays[1].type, "PETG"); snprintf(st.trays[1].color, sizeof st.trays[1].color, "#22aa66");
    snprintf(st.trays[2].type, sizeof st.trays[2].type, "PETG"); snprintf(st.trays[2].color, sizeof st.trays[2].color, "#1e50dc");
    snprintf(st.trays[3].type, sizeof st.trays[3].type, "PLA"); snprintf(st.trays[3].color, sizeof st.trays[3].color, "#555555");
    paddy_fil_used(&p, &st, used, &known);
    CHECK(!known);
    p.nfil = 1;
    snprintf(p.fil[0].type, sizeof p.fil[0].type, "PETG"); snprintf(p.fil[0].color, sizeof p.fil[0].color, "#1E50DC");
    paddy_fil_used(&p, &st, used, &known);
    CHECK(known && !used[0] && !used[1] && used[2] && !used[3]); /* the same material and color wins over the first PETG */
    snprintf(p.fil[0].color, sizeof p.fil[0].color, "#abcdef");
    paddy_fil_used(&p, &st, used, &known);
    CHECK(known && !used[0] && used[1] && !used[2]);              /* no color match: the first of that material */
    st.trays[3].active = true;
    paddy_fil_used(&p, &st, used, &known);
    CHECK(used[1] && used[3] && !used[0]);                        /* the spool in use counts too */
}

static void test_printcard(void) {
    paddy_state_t st;
    paddy_view_t v;
    paddy_pcard_t c;
    memset(&st, 0, sizeof st);
    memset(&v, 0, sizeof v);
    v.mode = PADDY_MODE_PRINTING; v.nozzle_now = 220; v.bed_now = 60;
    st.tray_count = 4;
    snprintf(st.trays[0].type, sizeof st.trays[0].type, "PLA"); st.trays[0].active = true;
    snprintf(st.trays[1].type, sizeof st.trays[1].type, "ABS");
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(c.level == PADDY_PC_OK && c.ai == PADDY_AI_HIDDEN && !strcmp(c.status, "PRINTING") && !c.issue);
    CHECK(!strcmp(c.s1t, "Open door a little") && !strcmp(c.s1s, "PLA likes cool air"));
    CHECK(!strcmp(c.s2t, "Do not touch inside") && !strcmp(c.s2s, "Nozzle and bed can burn you"));
    st.trays[0].active = false; st.trays[1].active = true;
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(!strcmp(c.s1t, "Keep door closed") && !strcmp(c.s1s, "ABS likes warm air"));
    snprintf(st.trays[1].type, sizeof st.trays[1].type, "TPU");
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(c.s1t[0] == 0 && c.s2t[0]); /* an unknown material: no tip, the safety line stays */
    v.nozzle_now = 30; v.bed_now = 30;
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(c.s2t[0] == 0); /* nothing hot: no safety line */
    v.nozzle_now = 220;
    /* the AI: watching, checking, unreachable, a warning, two failing looks */
    st.has_watch = true; st.watch_on = true;
    snprintf(st.watch_status, sizeof st.watch_status, "ok");
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(c.ai == PADDY_AI_WATCHING && c.level == PADDY_PC_OK);
    st.watch_checking = true;
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(c.ai == PADDY_AI_CHECKING);
    st.watch_checking = false; st.watch_down = true;
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(c.ai == PADDY_AI_UNREACHABLE && c.level == PADDY_PC_OK);
    st.watch_down = false;
    snprintf(st.watch_status, sizeof st.watch_status, "warning");
    snprintf(st.watch_problem, sizeof st.watch_problem, "spaghetti");
    st.watch_conf = 70; st.watch_at = 1880;
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(c.level == PADDY_PC_WARN && c.ai == PADDY_AI_POSSIBLE && c.issue && !strcmp(c.status, "CHECK PRINT"));
    CHECK(!strcmp(c.line1, "Possible spaghetti") && !strcmp(c.line2, "Tangled filament, 2 min ago"));
    CHECK(!strcmp(c.s1t, "Pause and check") && !strcmp(c.s1s, "Possible spaghetti"));
    snprintf(st.watch_status, sizeof st.watch_status, "failing");
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(c.level == PADDY_PC_WARN); /* one failing look is still only a warning (the server waits for a second) */
    snprintf(st.watch_alert, sizeof st.watch_alert, "failing");
    snprintf(st.watch_problem, sizeof st.watch_problem, "detached");
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(c.level == PADDY_PC_ERROR && c.ai == PADDY_AI_FAILING && !strcmp(c.status, "PRINT FAILING"));
    CHECK(!strcmp(c.line1, "Detached part detected") && !strcmp(c.s1t, "Stop the print") && !strcmp(c.s1s, "Detached part seen twice"));
    /* a runout is an error with its own words; warming up and paused keep their words */
    memset(&st, 0, sizeof st);
    v.mode = PADDY_MODE_RUNOUT;
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(c.level == PADDY_PC_ERROR && !strcmp(c.status, "FILAMENT RUNOUT") && !strcmp(c.s1t, "Load filament, resume") && !strcmp(c.s1s, "Resume when ready"));
    {   /* the AI detail sheet */
        char l[5][100];
        paddy_state_t w;
        memset(&w, 0, sizeof w);
        paddy_ai_lines(&w, 2000, l);
        CHECK(l[0][0] == 0); /* AI Watch off: nothing */
        w.has_watch = true; w.watch_on = true; w.watch_at = 1880; w.watch_conf = 70; w.watch_every = 3;
        snprintf(w.watch_status, sizeof w.watch_status, "warning");
        snprintf(w.watch_model, sizeof w.watch_model, "vision");
        paddy_ai_lines(&w, 2000, l);
        CHECK(!strcmp(l[0], "Possible problem") && !strcmp(l[1], "Last look: possible problem, 70% sure") && !strcmp(l[2], "Checked 2 min ago") && !strcmp(l[3], "Every 3 min") && !strcmp(l[4], "Checked by the vision model (vision)"));
        w.watch_down = true;
        paddy_ai_lines(&w, 2000, l);
        CHECK(!strcmp(l[0], "Can't reach the AI"));
    }
    snprintf(st.error, sizeof st.error, "The nozzle temperature is abnormal.");
    snprintf(st.error_code, sizeof st.error_code, "0300 400C");
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(c.level == PADDY_PC_ERROR && !strcmp(c.status, "PRINTER ERROR") && !strcmp(c.line1, "The nozzle temperature is abnormal.") && !strcmp(c.line2, "Code 0300 400C"));
    CHECK(!strcmp(c.s1t, "Fix it, then resume") && !strcmp(c.s1s, "The print is paused safely"));
    v.mode = PADDY_MODE_LOWFIL;
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(c.level == PADDY_PC_WARN && !strcmp(c.status, "LOW FILAMENT") && !strcmp(c.s1t, "Check the spool"));
    v.mode = PADDY_MODE_HEATING;
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(!strcmp(c.status, "WARMING UP"));
    v.bed_now = 64; v.bed_target = 75; v.nozzle_now = 100; v.nozzle_target = 215; v.stage = 0;
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(!strcmp(c.s1t, "Printing starts soon") && !strcmp(c.s1s, "Bed 64\xC2\xB0" "C of 75\xC2\xB0" "C"));
    v.mode = PADDY_MODE_PAUSED;
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(!strcmp(c.status, "PAUSED"));
    v.mode = PADDY_MODE_DONE;
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(!strcmp(c.status, "COOLING DOWN")); /* still hot */
    v.nozzle_now = 30; v.bed_now = 30;
    paddy_printcard(&st, &v, 2000, &c);
    CHECK(!strcmp(c.status, "FINISHED"));
}

static void test_issues_health(void) {
    paddy_state_t st;
    const char *js = "{\"online\":true,\"phase\":\"printing\",\"health\":\"warn\",\"issues\":["
                     "{\"id\":\"nozzle-cooling\",\"level\":\"warning\",\"word\":\"CHECK PRINT\",\"title\":\"The nozzle is cooling\",\"sub\":\"It is 40 degrees under its target\",\"since\":1},"
                     "{\"id\":\"heat-over\",\"level\":\"error\",\"word\":\"HEATER OVER\",\"title\":\"The bed is over its target\",\"sub\":\"Check the printer now\",\"code\":\"0500 0200\"},"
                     "{\"id\":\"a\",\"level\":\"warning\",\"word\":\"X\",\"title\":\"t\",\"sub\":\"s\"},{\"id\":\"b\",\"level\":\"warning\",\"word\":\"X\",\"title\":\"t\",\"sub\":\"s\"}]}";
    CHECK(paddy_state_parse(js, strlen(js), &st));
    CHECK(st.issue_count == 3 && !strcmp(st.health, "warn") && !strcmp(st.issues[1].level, "error") && !strcmp(st.issues[1].code, "0500 0200"));
    paddy_view_t v;
    memset(&v, 0, sizeof v);
    v.mode = PADDY_MODE_PRINTING; v.nozzle_now = 100; v.bed_now = 60;
    paddy_pcard_t c;
    paddy_printcard(&st, &v, 100, &c);
    CHECK(c.level == PADDY_PC_ERROR && c.issue && !strcmp(c.status, "HEATER OVER") && !strcmp(c.line1, "The bed is over its target") && !strcmp(c.line2, "Check the printer now"));
    CHECK(!strcmp(c.s1t, "Check the printer now") && c.s2t[0]);
    st.issues[1].level[0] = 0;
    snprintf(st.issues[1].level, sizeof st.issues[1].level, "warning");
    paddy_printcard(&st, &v, 100, &c);
    CHECK(c.level == PADDY_PC_WARN && !strcmp(c.status, "CHECK PRINT") && !strcmp(c.line1, "The nozzle is cooling") && !strcmp(c.s1t, "Check the printer soon"));
    v.mode = PADDY_MODE_IDLE;
    paddy_printcard(&st, &v, 100, &c);
    CHECK(!c.issue); /* the idle screen keeps its own words */
    /* smoke is seen once: the AI's lines carry no "twice in a row" */
    memset(&st, 0, sizeof st);
    v.mode = PADDY_MODE_PRINTING;
    st.has_watch = true; st.watch_on = true; st.watch_at = 90; st.watch_conf = 80;
    snprintf(st.watch_status, sizeof st.watch_status, "failing");
    snprintf(st.watch_alert, sizeof st.watch_alert, "failing");
    snprintf(st.watch_problem, sizeof st.watch_problem, "smoke");
    paddy_printcard(&st, &v, 100, &c);
    CHECK(c.level == PADDY_PC_ERROR && !strcmp(c.line1, "Smoke seen") && !strcmp(c.s1s, "Smoke seen") && strstr(c.line2, "Seen "));
    /* the Health page */
    const char *hj = "{\"status\":\"warn\",\"rows\":[{\"id\":\"camera\",\"group\":\"camera\",\"name\":\"Camera\",\"status\":\"ok\",\"title\":\"Camera sees the plate\",\"sub\":\"A picture a minute ago\"},"
                     "{\"id\":\"ams\",\"group\":\"filament\",\"name\":\"AMS\",\"status\":\"warn\",\"title\":\"AMS is humid\",\"sub\":\"Dry the spools\"},"
                     "{\"id\":\"light\",\"group\":\"camera\",\"name\":\"Light\",\"status\":\"gray\",\"title\":\"Light not checked\",\"sub\":\"No picture\"},"
                     "{\"id\":\"fil\",\"group\":\"filament\",\"name\":\"Filament\",\"status\":\"bad\",\"title\":\"Not enough PLA\",\"sub\":\"Load more\"}]}";
    paddy_health_t h;
    CHECK(paddy_health_parse(hj, strlen(hj), &h));
    CHECK(h.loaded && h.count == 4 && !strcmp(h.status, "warn") && !strcmp(h.rows[1].title, "AMS is humid"));
    int ord[PADDY_HEALTH_MAX];
    paddy_health_order(&h, ord);
    CHECK(ord[0] == 3 && ord[1] == 1 && ord[2] == 0 && ord[3] == 2 && ord[4] == -1); /* bad, warn, ok, gray */
}

static void test_saver_card(void) {
    paddy_state_t st;
    paddy_view_t v;
    paddy_pcard_t pc;
    paddy_saver_t sv;
    memset(&st, 0, sizeof st);
    memset(&v, 0, sizeof v);
    /* printing: the status word, the time shown large, "Ready by" with the percent, a bar */
    v.mode = PADDY_MODE_PRINTING; v.nozzle_now = 200; v.bed_now = 60;
    st.percent = 25;
    paddy_printcard(&st, &v, 1700000000, &pc);
    paddy_saver_card(&st, &v, &pc, 1700000000, 95, 0, false, PADDY_UNITS_C, &sv);
    CHECK(sv.kind == PADDY_SV_PRINTING && !strcmp(sv.status, "PRINTING") && sv.time && sv.bar && sv.pct == 25 && sv.level == PADDY_PC_OK && !sv.alert[0]);
    CHECK(!strncmp(sv.line2, "Ready by ", 9) && strstr(sv.line2, " \xC2\xB7 25%"));
    /* warming: the bar is the bed's progress */
    v.mode = PADDY_MODE_HEATING; v.bed_now = 48; v.bed_target = 60; v.nozzle_now = 40; v.nozzle_target = 215;
    paddy_printcard(&st, &v, 1700000000, &pc);
    paddy_saver_card(&st, &v, &pc, 1700000000, 95, 0, false, PADDY_UNITS_C, &sv);
    CHECK(sv.kind == PADDY_SV_WARMING && !strcmp(sv.status, "WARMING UP") && sv.bar && sv.pct == 80 && strstr(sv.line2, "Bed 48\xC2\xB0" "C of 60\xC2\xB0" "C"));
    /* done: green, how long ago, part ready; still hot: cooling down with the plate temperature */
    memset(&v, 0, sizeof v);
    v.mode = PADDY_MODE_DONE; v.bed_now = 30; v.nozzle_now = 30;
    st.ended_at = 1700000000 - 720;
    paddy_printcard(&st, &v, 1700000000, &pc);
    paddy_saver_card(&st, &v, &pc, 1700000000, 0, 0, false, PADDY_UNITS_C, &sv);
    CHECK(sv.kind == PADDY_SV_DONE && !strcmp(sv.status, "DONE") && !strcmp(sv.line1, "Finished 12 min ago") && !strcmp(sv.line2, "Part ready to remove") && !sv.time && !sv.bar);
    v.bed_now = 62;
    paddy_saver_card(&st, &v, &pc, 1700000000, 0, 0, false, PADDY_UNITS_C, &sv);
    CHECK(sv.kind == PADDY_SV_COOLING && !strcmp(sv.status, "COOLING DOWN") && !strcmp(sv.line2, "Plate 62\xC2\xB0" "C"));
    /* a plate heating toward a target after a finished print is warming up, never cooling */
    v.bed_target = 60; v.bed_now = 41;
    paddy_printcard(&st, &v, 1700000000, &pc);
    paddy_saver_card(&st, &v, &pc, 1700000000, 0, 0, false, PADDY_UNITS_C, &sv);
    CHECK(sv.kind == PADDY_SV_WARMING && strcmp(sv.status, "COOLING DOWN"));
    v.bed_target = 0; v.bed_now = 62;
    /* failed, and idle: ready alone, ready with the plate cooling */
    v.mode = PADDY_MODE_FAILED;
    paddy_printcard(&st, &v, 1700000000, &pc);
    paddy_saver_card(&st, &v, &pc, 1700000000, 0, 0, false, PADDY_UNITS_C, &sv);
    CHECK(sv.kind == PADDY_SV_FAILED && !strcmp(sv.status, "FAILED") && !strcmp(sv.line1, "Failed 12 min ago"));
    memset(&st, 0, sizeof st);
    memset(&v, 0, sizeof v);
    v.mode = PADDY_MODE_IDLE; v.bed_now = 25;
    paddy_printcard(&st, &v, 1700000000, &pc);
    paddy_saver_card(&st, &v, &pc, 1700000000, 0, 0, false, PADDY_UNITS_C, &sv);
    CHECK(sv.kind == PADDY_SV_READY && !strcmp(sv.status, "READY") && !sv.line2[0] && !sv.time);
    v.bed_now = 41;
    paddy_printcard(&st, &v, 1700000000, &pc);
    paddy_saver_card(&st, &v, &pc, 1700000000, 0, 0, false, PADDY_UNITS_C, &sv);
    CHECK(!strcmp(sv.line2, "Plate 41\xC2\xB0" "C")); /* above 40: the plate is still cooling */
}

static void test_saver_delay(void) {
    CHECK(paddy_idle_clamp(5) == 5 && paddy_idle_clamp(0) == 0 && paddy_idle_clamp(1) == 1 && paddy_idle_clamp(15) == 15 && paddy_idle_clamp(30) == 30);
    CHECK(paddy_idle_clamp(7) == 5 && paddy_idle_clamp(-1) == 5); /* anything else is the default, 5 minutes */
    CHECK(paddy_saver_delay_min(5, false) == 5 && paddy_saver_delay_min(1, false) == 1);
    CHECK(paddy_saver_delay_min(1, true) == 10 && paddy_saver_delay_min(5, true) == 10 && paddy_saver_delay_min(15, true) == 15 && paddy_saver_delay_min(0, true) == 0);
    /* the stages with a fake clock: default 5 minutes, then dim, a print waits 10 */
    CHECK(paddy_idle_stage(paddy_saver_delay_min(5, false), 30, 299000, false, false) == PADDY_SCREEN_FULL);
    CHECK(paddy_idle_stage(paddy_saver_delay_min(5, false), 30, 301000, false, false) == PADDY_SCREEN_DIM);
    CHECK(paddy_idle_stage(paddy_saver_delay_min(5, true), 30, 301000, false, true) == PADDY_SCREEN_FULL);
    CHECK(paddy_idle_stage(paddy_saver_delay_min(5, true), 30, 601000, false, true) == PADDY_SCREEN_DIM);
    /* held off: the camera, an open sheet or the keyboard, help, any alert */
    CHECK(!paddy_saver_held(false, false, false, false, false));
    CHECK(paddy_saver_held(true, false, false, false, false) && paddy_saver_held(false, false, true, false, false));
    CHECK(paddy_saver_held(false, false, false, true, false) && paddy_saver_held(false, true, false, false, true));
}

static void test_heat(void) {
    paddy_heat_t h;
    char t[80];
    paddy_heat_init(&h);
    /* nothing set: nothing shown */
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 25, 0, 25, 0, 0));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_NONE);
    /* the bed target goes to 60 while it is 50: heating, with the line and the bar */
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 50, 60, 25, 0, 1000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_WARMING);
    CHECK(paddy_heat_state(&h, PADDY_HEAT_NOZZLE) == PADDY_HEAT_NONE);
    paddy_heat_text(&h, PADDY_HEAT_BED, 50, 60, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, "Heating the bed 50\xC2\xB0" "C of 60\xC2\xB0" "C"));
    paddy_heat_text(&h, PADDY_HEAT_NOZZLE, 25, 0, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, ""));
    CHECK(paddy_heat_pct(50, 60) == 83);
    CHECK(paddy_heat_pct(70, 60) == 100);
    CHECK(paddy_heat_pct(5, 0) == 0);
    /* 58 and 59 are still heating; the first 60 is not enough (the printer overshoots and dips); the second 60 in a row is ready, with the tone */
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 58, 60, 25, 0, 2000));
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 59, 60, 25, 0, 2200));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_WARMING);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 60, 25, 0, 2600));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_WARMING);
    CHECK(paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 60, 25, 0, 3000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_READY);
    paddy_heat_text(&h, PADDY_HEAT_BED, 61, 60, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, "Bed ready, 60\xC2\xB0" "C"));
    paddy_heat_text(&h, PADDY_HEAT_BED, 59, 60, PADDY_UNITS_F, t, sizeof t);
    CHECK(!strcmp(t, "Bed ready, 140\xC2\xB0" "F"));
    /* no second tone while it stays; ready lasts 5 s, then nothing */
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 60, 25, 0, 6000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_READY);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 60, 25, 0, 8000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_HOT); /* then it is just hot */
    /* a heater that wobbles one degree under the target does not start again or repeat the tone */
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 58, 60, 25, 0, 9000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_HOT);
    /* a dip of more than 3 under the same target shows heating again, and the way back is quiet */
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 55, 60, 25, 0, 10000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_WARMING);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 60, 25, 0, 11000));
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 60, 25, 0, 12000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) != PADDY_HEAT_READY); /* no second announcement for the same target */
    /* a changed target re-arms it */
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 90, 25, 0, 13000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_WARMING);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 90, 90, 25, 0, 14000));
    CHECK(paddy_heat_feed(&h, PADDY_MODE_IDLE, 91, 90, 25, 0, 15000));
    /* Jesse's sequence: 96, 98, 99, 100, 100, 101 with the target 100: the message and the tone come at the second 100, not at 98 or 99 */
    paddy_heat_init(&h);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 96, 100, 25, 0, 0));
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 98, 100, 25, 0, 1000));
    paddy_heat_text(&h, PADDY_HEAT_BED, 98, 100, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, "Heating the bed 98\xC2\xB0" "C of 100\xC2\xB0" "C"));
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 99, 100, 25, 0, 2000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_WARMING);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 100, 100, 25, 0, 3000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_WARMING);
    CHECK(paddy_heat_feed(&h, PADDY_MODE_IDLE, 100, 100, 25, 0, 4000));
    paddy_heat_text(&h, PADDY_HEAT_BED, 101, 100, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, "Bed ready, 100\xC2\xB0" "C")); /* the target, not the live jitter */
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 101, 100, 25, 0, 5000));
    /* both at once: two lines, one tone when the first arrives, one more for the second */
    paddy_heat_init(&h);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 40, 60, 150, 220, 0));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_WARMING && paddy_heat_state(&h, PADDY_HEAT_NOZZLE) == PADDY_HEAT_WARMING);
    paddy_heat_text(&h, PADDY_HEAT_NOZZLE, 150, 220, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, "Heating the nozzle 150\xC2\xB0" "C of 220\xC2\xB0" "C"));
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 60, 190, 220, 1000));
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 60, 190, 220, 1200));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_READY); /* the bed is there, but the tone waits for the last heater */
    CHECK(paddy_heat_state(&h, PADDY_HEAT_NOZZLE) == PADDY_HEAT_WARMING);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 60, 220, 220, 2000));
    CHECK(paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 60, 220, 220, 2200)); /* the second report at 220: the one tone, for both */
    paddy_heat_text(&h, PADDY_HEAT_NOZZLE, 219, 220, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, "Nozzle ready, 220\xC2\xB0" "C"));
    /* already hot when seen: no "ready", no tone */
    paddy_heat_init(&h);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 60, 25, 0, 0));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_HOT);
    /* switched off while heating, or a print starts: gone, no tone */
    paddy_heat_init(&h);
    paddy_heat_feed(&h, PADDY_MODE_IDLE, 30, 60, 25, 0, 0);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 31, 0, 25, 0, 1000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_NONE); /* 31 is not hot */
    paddy_heat_feed(&h, PADDY_MODE_IDLE, 30, 60, 25, 0, 2000);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_PRINTING, 61, 60, 25, 0, 3000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_NONE);
    /* cooling toward a lower target is not heating */
    paddy_heat_init(&h);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 80, 60, 25, 0, 0));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_HOT);
    /* hot: the chip says so, with the number; between 40 and 45 it stays; under 40 it is cool for 5 s, then nothing */
    paddy_heat_init(&h);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 45, 0, 25, 0, 0));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_NONE); /* 45 is not above 45 */
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 50, 0, 120, 0, 1000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_HOT && paddy_heat_state(&h, PADDY_HEAT_NOZZLE) == PADDY_HEAT_HOT);
    paddy_heat_text(&h, PADDY_HEAT_BED, 50, 0, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, "Bed hot, 50\xC2\xB0" "C"));
    paddy_heat_text(&h, PADDY_HEAT_NOZZLE, 120, 0, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, "Nozzle hot, 120\xC2\xB0" "C"));
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 42, 0, 120, 0, 2000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_HOT);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 39, 0, 120, 0, 3000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_COOLED);
    paddy_heat_text(&h, PADDY_HEAT_BED, 39, 0, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, "Bed cool"));
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 41, 0, 120, 0, 4000)); /* a wobble back up does not bring the chip back during the 5 s */
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_COOLED);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 38, 0, 120, 0, 8500));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_NONE);
    /* heating wins over hot; a print hides it */
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_IDLE, 60, 110, 120, 0, 9000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_WARMING);
    CHECK(!paddy_heat_feed(&h, PADDY_MODE_PRINTING, 60, 60, 210, 215, 10000));
    CHECK(paddy_heat_state(&h, PADDY_HEAT_BED) == PADDY_HEAT_NONE && paddy_heat_state(&h, PADDY_HEAT_NOZZLE) == PADDY_HEAT_NONE);
}

static void test_cool(void) {
    paddy_cool_t c;
    char t[96];
    paddy_cool_init(&c);
    /* nothing sampled yet: nothing to say while idle */
    paddy_cool_text(&c, PADDY_MODE_IDLE, 60, PADDY_UNITS_C, t, sizeof t);
    CHECK(t[0] == 0);
    paddy_cool_feed(&c, PADDY_MODE_DONE, 60, 0);
    paddy_cool_text(&c, PADDY_MODE_DONE, 60, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, "Plate cooling: 60\xC2\xB0" "C"));
    paddy_cool_text(&c, PADDY_MODE_DONE, 60, PADDY_UNITS_F, t, sizeof t);
    CHECK(!strcmp(t, "Plate cooling: 140\xC2\xB0" "F"));
    paddy_cool_feed(&c, PADDY_MODE_DONE, 59, 10000); /* too soon after the last sample: skipped */
    CHECK(c.n == 1);
    /* Newton cooling toward 25 degrees: b = 25 + 35 * exp(-0.03 t) with t in minutes */
    for (int i = 1; i <= 4; i++) {
        double tm = i * 0.5; /* every 30 s */
        paddy_cool_feed(&c, PADDY_MODE_DONE, 25 + 35 * exp(-0.03 * tm), (int64_t)(tm * 60000));
    }
    CHECK(c.n == 5);
    paddy_cool_text(&c, PADDY_MODE_DONE, 25 + 35 * exp(-0.03 * 2.0), PADDY_UNITS_C, t, sizeof t);
    /* from 58 degrees: ln((58-25)/10)/0.03 = 39.8 min; the web app's formula gives the same */
    CHECK(strstr(t, "about 39 min") || strstr(t, "about 40 min"));
    paddy_cool_feed(&c, PADDY_MODE_DONE, 34, 600000);
    paddy_cool_text(&c, PADDY_MODE_DONE, 34, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, "The plate is cool. Ready to take off."));
    paddy_cool_text(&c, PADDY_MODE_IDLE, 34, PADDY_UNITS_C, t, sizeof t);
    CHECK(t[0] == 0); /* idle after a cool-down says nothing */
    paddy_cool_feed(&c, PADDY_MODE_PRINTING, 60, 700000); /* a new print resets it */
    CHECK(c.n == 0 && !c.cooled);
    paddy_cool_text(&c, PADDY_MODE_PRINTING, 60, PADDY_UNITS_C, t, sizeof t);
    CHECK(t[0] == 0);
    /* a flat plate (no cooling seen): the plain degree text, not a made-up time */
    paddy_cool_init(&c);
    for (int i = 0; i < 4; i++) paddy_cool_feed(&c, PADDY_MODE_DONE, 60, i * 30000);
    paddy_cool_text(&c, PADDY_MODE_DONE, 60, PADDY_UNITS_C, t, sizeof t);
    CHECK(!strcmp(t, "Plate cooling: 60\xC2\xB0" "C"));
    /* only 12 samples are kept */
    paddy_cool_init(&c);
    for (int i = 0; i < 20; i++) paddy_cool_feed(&c, PADDY_MODE_DONE, 70 - i, i * 20000);
    CHECK(c.n == PADDY_COOL_MAX);
}

static const paddy_al_t *AL;
static void al_setup(paddy_al_t *a, paddy_state_t *st) {
    memset(st, 0, sizeof *st);
    st->ask_alerts = true;
    st->print_id = 1700000000;
    paddy_al_init(a);
    AL = a;
}

static void test_alert_flow(void) {
    paddy_al_t a;
    paddy_state_t st;
    char toast[80], body[200];
    al_setup(&a, &st);
    /* when to ask: askAlerts, a print id under 10 minutes old, not asked about already */
    CHECK(paddy_al_should_open(&a, &st, 1700000100));
    CHECK(paddy_al_should_open(&a, &st, 1700000599));
    CHECK(!paddy_al_should_open(&a, &st, 1700000600));
    CHECK(!paddy_al_should_open(&a, &st, 0)); /* the server's clock is not known */
    st.ask_alerts = false;
    CHECK(!paddy_al_should_open(&a, &st, 1700000100));
    st.ask_alerts = true;
    st.print_id = 0;
    CHECK(!paddy_al_should_open(&a, &st, 1700000100));
    st.print_id = 1700000000;

    paddy_al_open(&a, &st);
    CHECK(a.step == PADDY_AL_ASK && !paddy_al_should_open(&a, &st, 1700000100));
    CHECK(!paddy_al_should_close(&a, &st));
    st.ask_alerts = false; /* another screen answered */
    CHECK(paddy_al_should_close(&a, &st));
    st.ask_alerts = true;

    /* No thanks: closes, tells the server, and the same print is never asked about again */
    CHECK(paddy_al_no(&a) == PADDY_AL_OP_DISMISS && a.step == PADDY_AL_CLOSED);
    CHECK(!paddy_al_should_open(&a, &st, 1700000100));
    st.print_id = 1700000300; /* the next print asks again */
    CHECK(paddy_al_should_open(&a, &st, 1700000400));

    /* Yes, then pick a person, then the PIN */
    paddy_al_open(&a, &st);
    CHECK(paddy_al_yes(&a) == PADDY_AL_OP_PEOPLE && a.step == PADDY_AL_PICK);
    paddy_al_choose(&a, 1, "Quill", "a1b2");
    CHECK(a.step == PADDY_AL_PIN && !paddy_al_pin_ok(&a) && paddy_al_go(&a) == PADDY_AL_OP_NONE);
    for (int i = 0; i < 3; i++) paddy_al_digit(&a, i + 1);
    CHECK(!paddy_al_pin_ok(&a) && paddy_al_go(&a) == PADDY_AL_OP_NONE);
    paddy_al_digit(&a, 4);
    CHECK(paddy_al_pin_ok(&a));
    paddy_al_delete(&a);
    CHECK(a.pin_len == 3);
    paddy_al_digit(&a, 4);
    for (int i = 0; i < 9; i++) paddy_al_digit(&a, 9); /* never more than 8 */
    CHECK(a.pin_len == 8);
    while (a.pin_len > 4) paddy_al_delete(&a);
    CHECK(paddy_al_go(&a) == PADDY_AL_OP_SUBSCRIBE);
    CHECK(paddy_al_go(&a) == PADDY_AL_OP_NONE); /* a second tap while sending does nothing */
    paddy_al_body(&a, body, sizeof body);
    CHECK(!strcmp(body, "{\"id\":\"a1b2\",\"pin\":\"1234\",\"always\":false,\"milestones\":false}"));

    /* a wrong person PIN is 403: "That PIN is not right.", the PIN is cleared, the step stays */
    const char *bad = "That PIN is not right.\n";
    CHECK(paddy_al_result(&a, 403, bad, strlen(bad), toast, sizeof toast) == PADDY_AL_OP_NONE);
    CHECK(a.step == PADDY_AL_PIN && !strcmp(a.err, "That PIN is not right.") && a.pin_len == 0 && toast[0] == 0);
    /* and a lockout (429) shows the server's words */
    for (int i = 0; i < 4; i++) paddy_al_digit(&a, 1);
    CHECK(paddy_al_go(&a) == PADDY_AL_OP_SUBSCRIBE);
    const char *lock = "Too many wrong PINs for this person. Wait a minute and try again.\n";
    paddy_al_result(&a, 429, lock, strlen(lock), toast, sizeof toast);
    CHECK(!strncmp(a.err, "Too many wrong PINs", 19) && a.step == PADDY_AL_PIN);
    /* no connection */
    for (int i = 0; i < 4; i++) paddy_al_digit(&a, 1);
    paddy_al_go(&a);
    paddy_al_result(&a, -1, "", 0, toast, sizeof toast);
    CHECK(!strncmp(a.err, "Can't reach Paddy", 17));
    /* a good PIN for a person who already has a phone method closes with a note */
    for (int i = 0; i < 4; i++) paddy_al_digit(&a, 1);
    paddy_al_go(&a);
    const char *okp = "{\"id\":\"a1b2\",\"name\":\"Quill\",\"always\":false,\"milestones\":false,\"methods\":[\"ntfy\"]}";
    CHECK(paddy_al_result(&a, 200, okp, strlen(okp), toast, sizeof toast) == PADDY_AL_OP_NONE);
    CHECK(a.step == PADDY_AL_CLOSED && strstr(toast, "alerts"));

    /* a person with no phone method is offered one */
    paddy_al_open(&a, &st);
    paddy_al_yes(&a);
    paddy_al_choose(&a, 0, "Rover", "c3d4");
    for (int i = 0; i < 4; i++) paddy_al_digit(&a, 5);
    paddy_al_go(&a);
    const char *nm = "{\"id\":\"c3d4\",\"name\":\"Rover\",\"always\":false,\"milestones\":false,\"methods\":[]}";
    paddy_al_result(&a, 200, nm, strlen(nm), toast, sizeof toast);
    CHECK(a.step == PADDY_AL_METHOD && a.pin_len == 4);
    CHECK(paddy_al_go(&a) == PADDY_AL_OP_METHOD);
    paddy_al_body(&a, body, sizeof body);
    CHECK(!strcmp(body, "{\"id\":\"c3d4\",\"pin\":\"5555\",\"type\":\"ntfy\"}"));
    const char *mr = "{\"method\":{\"type\":\"ntfy\",\"target\":\"https://ntfy.example.com/paddy-abc123\"}}";
    paddy_al_result(&a, 200, mr, strlen(mr), toast, sizeof toast);
    CHECK(a.step == PADDY_AL_MADE && !strcmp(a.topic, "paddy-abc123") && !strcmp(a.topic_host, "ntfy.example.com"));

    /* Someone new: name, PIN, create, then signed up for this print */
    paddy_al_open(&a, &st);
    paddy_al_yes(&a);
    paddy_al_people_loaded(&a, 2);
    CHECK(a.step == PADDY_AL_PICK);
    paddy_al_someone_new(&a);
    CHECK(a.step == PADDY_AL_NAME);
    CHECK(!paddy_al_name_set(&a, "   ") && a.step == PADDY_AL_NAME && a.err[0]);
    CHECK(!paddy_al_name_set(&a, "A name that is far too long to fit"));
    CHECK(paddy_al_name_set(&a, "  Nova  ") && a.step == PADDY_AL_NEWPIN && !strcmp(a.name, "Nova"));
    paddy_al_back(&a);
    CHECK(a.step == PADDY_AL_NAME);
    paddy_al_name_set(&a, "Nova");
    for (int i = 0; i < 6; i++) paddy_al_digit(&a, 2);
    CHECK(paddy_al_go(&a) == PADDY_AL_OP_CREATE);
    paddy_al_body(&a, body, sizeof body);
    CHECK(!strcmp(body, "{\"name\":\"Nova\",\"pin\":\"222222\",\"type\":\"ntfy\"}"));
    const char *cr = "{\"person\":{\"id\":\"zz99\",\"name\":\"Nova\",\"always\":false,\"milestones\":false,\"methods\":[\"ntfy\"]},"
                     "\"method\":{\"type\":\"ntfy\",\"target\":\"https://ntfy.example.com/paddy-0a1b2c\"}}";
    CHECK(paddy_al_result(&a, 200, cr, strlen(cr), toast, sizeof toast) == PADDY_AL_OP_SUBSCRIBE);
    CHECK(a.step == PADDY_AL_MADE && !strcmp(a.who, "Nova") && !strcmp(a.topic, "paddy-0a1b2c"));
    paddy_al_body(&a, body, sizeof body);
    CHECK(!strcmp(body, "{\"id\":\"zz99\",\"pin\":\"222222\",\"always\":false,\"milestones\":false}"));
    paddy_al_result(&a, 200, okp, strlen(okp), toast, sizeof toast);
    CHECK(a.step == PADDY_AL_MADE); /* the follow-up does not move the screen */

    /* the later option makes the person without a phone method */
    paddy_al_open(&a, &st);
    paddy_al_yes(&a);
    paddy_al_someone_new(&a);
    paddy_al_name_set(&a, "Sage");
    a.later = true;
    for (int i = 0; i < 4; i++) paddy_al_digit(&a, 3);
    paddy_al_go(&a);
    paddy_al_body(&a, body, sizeof body);
    CHECK(!strcmp(body, "{\"name\":\"Sage\",\"pin\":\"3333\",\"type\":\"\"}"));
    /* a name taken goes back to the name step with the server's words */
    const char *taken = "Someone already has that name.\n";
    paddy_al_result(&a, 400, taken, strlen(taken), toast, sizeof toast);
    CHECK(a.step == PADDY_AL_NAME && strstr(a.err, "already has that name") && a.pin_len == 0);

    /* nobody exists yet: straight to the name step */
    paddy_al_open(&a, &st);
    paddy_al_yes(&a);
    paddy_al_people_loaded(&a, 0);
    CHECK(a.step == PADDY_AL_NAME);
    CHECK(paddy_al_status_text(403, "anything", body, sizeof body) == body && !strcmp(body, "That PIN is not right."));
    (void)AL;
}

static void test_photos(void) {
    paddy_snap_t s[PADDY_SNAP_MAX];
    const char *j = "[{\"name\":\"20261205-051121_done_Benchy-hull.jpg\",\"label\":\"done\",\"job\":\"Benchy-hull\",\"when\":\"20261205-051121\"},"
                    "{\"name\":\"20261204-220000_runout_Gear.jpg\",\"label\":\"runout\",\"job\":\"Gear\",\"when\":\"20261204-220000\"},"
                    "{\"name\":\"x.jpg\",\"label\":\"failed\",\"job\":\"\",\"when\":\"\"}]";
    CHECK(paddy_snaps_parse(j, strlen(j), s, PADDY_SNAP_MAX) == 3);
    CHECK(!strcmp(s[0].name, "20261205-051121_done_Benchy-hull.jpg") && !strcmp(s[1].label, "runout"));
    CHECK(paddy_snaps_parse("[]", 2, s, PADDY_SNAP_MAX) == 0 && paddy_snaps_parse("{}", 2, s, PADDY_SNAP_MAX) == -1);
    CHECK(paddy_snaps_parse(j, strlen(j), s, 2) == 2);
    char t[96];
    paddy_snap_title(&s[0], t, sizeof t);
    CHECK(!strcmp(t, "Benchy hull finished"));
    paddy_snap_title(&s[1], t, sizeof t);
    CHECK(!strcmp(t, "Gear ran out of filament"));
    paddy_snap_title(&s[2], t, sizeof t);
    CHECK(!strcmp(t, "Print failed"));
    /* 2026-12-05 05:11:21 server time, in UTC-5, is 10:11:21 UTC */
    CHECK(paddy_snap_unix("20261205-051121", -300) == paddy_rfc3339("2026-12-05T10:11:21Z"));
    CHECK(paddy_snap_unix("20261205-051121", 0) == paddy_rfc3339("2026-12-05T05:11:21Z"));
    CHECK(paddy_snap_unix("", 0) == 0 && paddy_snap_unix("2026-12-05", 0) == 0);
    paddy_snap_path("20261205-051121_done_Benchy-hull.jpg", t, sizeof t);
    CHECK(!strcmp(t, "/api/snapshots/get?name=20261205-051121_done_Benchy-hull.jpg"));
    paddy_snap_path("a b&c.jpg", t, sizeof t);
    CHECK(!strcmp(t, "/api/snapshots/get?name=a%20b%26c.jpg"));
}

static void test_chip_and_temps(void) {
    CHECK(paddy_temp_state(25, 0) == PADDY_TEMP_COLD && paddy_temp_state(120, 0) == PADDY_TEMP_HOT);
    CHECK(paddy_temp_state(100, 220) == PADDY_TEMP_HEATING && paddy_temp_state(217, 220) == PADDY_TEMP_AT && paddy_temp_state(220, 220) == PADDY_TEMP_AT);
    CHECK(paddy_temp_state(216, 220) == PADDY_TEMP_HEATING);
    CHECK(paddy_temp_arrow(100, 220) == 1 && paddy_temp_arrow(217, 220) == 0 && paddy_temp_arrow(120, 0) == -1 && paddy_temp_arrow(25, 0) == 0);
    /* caps: the P1S has no chamber sensor; an old server that says nothing keeps it */
    paddy_state_t s;
    const char *p1s = "{\"online\":true,\"caps\":{\"chamber\":false,\"door\":false},\"phase\":\"printing\",\"plate\":2,"
                      "\"trays\":[{\"unit\":0,\"slot\":0,\"type\":\"PLA\",\"color\":\"#e8e8e8\",\"remain\":60,\"active\":true},"
                      "{\"unit\":0,\"slot\":1,\"type\":\"PETG\",\"color\":\"#1f74ff\",\"remain\":9,\"active\":false}]}";
    CHECK(paddy_state_parse(p1s, strlen(p1s), &s) && !s.caps_chamber && s.plate == 2);
    const char *old = "{\"online\":true,\"phase\":\"printing\"}";
    CHECK(paddy_state_parse(old, strlen(old), &s) && s.caps_chamber);
    const char *x1 = "{\"caps\":{\"chamber\":true,\"door\":true}}";
    CHECK(paddy_state_parse(x1, strlen(x1), &s) && s.caps_chamber && s.caps_door);
    /* the chip */
    paddy_chip_t c;
    CHECK(paddy_state_parse(p1s, strlen(p1s), &s));
    paddy_chip(&s, 0, &c);
    CHECK(c.shown && !c.external && c.known && !c.low && !c.short_ && c.slot == 0 && c.remain == 60 && !strcmp(c.type, "PLA") && c.show_slot);
    paddy_chip(&s, 900, &c); /* 900 g needed, 600 g left */
    CHECK(c.short_ && c.need_g == 900 && c.left_g == 600 && !c.low);
    paddy_chip(&s, 300, &c);
    CHECK(!c.short_);
    s.trays[0].remain = 8; /* low */
    paddy_chip(&s, 0, &c);
    CHECK(c.low && c.known);
    s.trays[0].remain = -1; /* the printer does not say */
    paddy_chip(&s, 900, &c);
    CHECK(c.shown && !c.known && !c.low && !c.short_ && !c.external);
    s.trays[0].active = false; /* the spool holder is in use */
    paddy_chip(&s, 900, &c);
    CHECK(c.shown && c.external);
    s.tray_count = 0; /* no AMS */
    paddy_chip(&s, 0, &c);
    CHECK(c.shown && c.external);
    /* plate grams from the library: same material, else the plate total, matched by the job name */
    paddy_library_t lib;
    const char *lj = "[{\"name\":\"Two colors.gcode.3mf\",\"plates\":[{\"index\":1,\"seconds\":9400,\"grams\":52.5,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"usedG\":40},{\"id\":2,\"type\":\"PETG\",\"usedG\":12.5}],\"hasGcode\":true},"
                     "{\"index\":2,\"seconds\":900,\"grams\":4,\"filaments\":[{\"id\":1,\"type\":\"PLA\",\"usedG\":4}],\"hasGcode\":true}]}]";
    CHECK(paddy_library_parse(lj, strlen(lj), &lib));
    CHECK(paddy_plate_grams(&lib, "Two colors", 1, "PLA") == 40 && paddy_plate_grams(&lib, "Two colors", 1, "PETG") == 12.5);
    CHECK(paddy_plate_grams(&lib, "Two colors", 2, "pla") == 4 && paddy_plate_grams(&lib, "Two colors", 1, "TPU") == 52.5);
    CHECK(paddy_plate_grams(&lib, "Nope", 1, "PLA") == 0 && paddy_plate_grams(NULL, "Two colors", 1, "PLA") == 0);
}

static void test_server_clock(void) {
    paddy_state_t s;
    const char *j = "{\"online\":true,\"phase\":\"idle\",\"now\":1700000000,\"utcOffset\":-18000,\"zone\":\"EST\"}";
    CHECK(paddy_state_parse(j, strlen(j), &s));
    CHECK(s.has_utc && s.utc_offset == -18000 && s.server_now == 1700000000);
    const char *k = "{\"online\":true,\"phase\":\"idle\",\"now\":1700000000,\"utcOffset\":0}";
    CHECK(paddy_state_parse(k, strlen(k), &s));
    CHECK(s.has_utc && s.utc_offset == 0); /* UTC itself is still a zone the server sent */
    const char *o = "{\"online\":true,\"phase\":\"idle\"}";
    CHECK(paddy_state_parse(o, strlen(o), &s));
    CHECK(!s.has_utc);
}

static void test_safety(void) {
    paddy_state_t s;
    memset(&s, 0, sizeof s);
    s.online = true;
    s.caps_chamber = true;
    paddy_safety_info_t o;
    s.nozzle_now = 215; s.bed_now = 60; s.chamber_now = 38;
    paddy_safety(&s, PADDY_MODE_PRINTING, NULL, &o);
    CHECK(o.level == PADDY_SAFE_HOT_INSIDE && !strcmp(o.head, "Hot inside") && !strcmp(o.line, "Keep door closed"));
    paddy_safety(&s, PADDY_MODE_HEATING, NULL, &o);
    CHECK(o.level == PADDY_SAFE_HOT_INSIDE);
    paddy_safety(&s, PADDY_MODE_DONE, NULL, &o); /* done and hot, no samples yet: it is still too hot, no number promised */
    CHECK(o.level == PADDY_SAFE_TOO_HOT && o.wait_min == -1 && strstr(o.line, "cooling"));
    s.nozzle_now = 39; s.bed_now = 38; s.chamber_now = 30; /* both under 40: cool, safe to reach in */
    paddy_safety(&s, PADDY_MODE_DONE, NULL, &o);
    CHECK(o.level == PADDY_SAFE_OK && !strcmp(o.head, "Safe to touch") && !strcmp(o.line, "Door can be opened"));
    s.nozzle_now = 40; /* 40 to 45: warm, only wait */
    paddy_safety(&s, PADDY_MODE_FAILED, NULL, &o);
    CHECK(o.level == PADDY_SAFE_WARM && !strcmp(o.line, "Wait for the plate to cool"));
    s.nozzle_now = 46; /* over 45: hot */
    paddy_safety(&s, PADDY_MODE_FAILED, NULL, &o);
    CHECK(o.level == PADDY_SAFE_TOO_HOT);
    s.nozzle_now = 30; s.bed_now = 45; /* the bed at 45 is still only warm */
    paddy_safety(&s, PADDY_MODE_DONE, NULL, &o);
    CHECK(o.level == PADDY_SAFE_WARM);
    s.bed_now = 0; /* a missing reading counts as hot */
    paddy_safety(&s, PADDY_MODE_DONE, NULL, &o);
    CHECK(o.level == PADDY_SAFE_TOO_HOT);
    s.bed_now = 30; s.chamber_now = 40; /* only the chamber is warm */
    paddy_safety(&s, PADDY_MODE_DONE, NULL, &o);
    CHECK(o.level == PADDY_SAFE_WARM && !strcmp(o.line, "Wait for the plate to cool"));
    s.caps_chamber = false; /* a printer without a chamber sensor: advice from the nozzle and bed alone */
    paddy_safety(&s, PADDY_MODE_DONE, NULL, &o);
    CHECK(o.level == PADDY_SAFE_OK);
    paddy_safety(&s, PADDY_MODE_IDLE, NULL, &o); /* idle and cold: no bar */
    CHECK(o.level == PADDY_SAFE_NONE);
    s.nozzle_now = 120; s.bed_now = 80;
    paddy_safety(&s, PADDY_MODE_IDLE, NULL, &o); /* idle but hot (just after a stop): say so */
    CHECK(o.level == PADDY_SAFE_TOO_HOT);
    s.online = false;
    paddy_safety(&s, PADDY_MODE_DONE, NULL, &o);
    CHECK(o.level == PADDY_SAFE_NONE);
    /* the estimate: the plate cools from 80 toward the room; about 5 min steps, never a promise */
    paddy_cool_t c;
    paddy_cool_init(&c);
    s.online = true;
    for (int i = 0; i < 6; i++) paddy_cool_feed(&c, PADDY_MODE_DONE, 25 + 55 * exp(-0.04 * i * 0.25 * 1.0), (int64_t)i * 20000 + 1000);
    int m = paddy_cool_minutes_to(&c, 80, 44);
    CHECK(m == -1 || m % 5 == 0); /* too little time has passed to say: -1; or a multiple of 5 */
    paddy_cool_init(&c);
    for (int i = 0; i < 8; i++) paddy_cool_feed(&c, PADDY_MODE_DONE, 25 + 55 * exp(-0.05 * i), (int64_t)i * 60000 + 1000);
    m = paddy_cool_minutes_to(&c, 25 + 55 * exp(-0.05 * 7), 44);
    CHECK(m >= 5 && m % 5 == 0);
    CHECK(paddy_cool_minutes_to(&c, 40, 44) == 0);
}

static void test_pinfo(void) {
    static paddy_pinfo_t p;
    const char *j = "{\"job\":\"Desk\",\"title\":\"Desk organizer\",\"description\":\"Trays for pens.\",\"designer\":\"Sam Maker\","
                    "\"filaments\":[{\"type\":\"PLA\",\"color\":\"#ff0000\",\"name\":\"Red\"},{\"type\":\"PETG\",\"color\":\"#2266ff\",\"name\":\"Blue\"}],"
                    "\"grams\":42.4,\"plate\":1,\"layers\":300,\"source\":\"library\"}";
    CHECK(paddy_pinfo_parse(j, strlen(j), &p));
    CHECK(p.loaded && !strcmp(p.title, "Desk organizer") && !strcmp(p.designer, "Sam Maker") && p.nfil == 2 && p.layers == 300);
    char f[200];
    paddy_pinfo_facts(&p, f, sizeof f);
    CHECK(!strcmp(f, "Red PLA, Blue PETG  \xC2\xB7  42 g  \xC2\xB7  Plate 1")); /* the layer count is not told: it is on Details */
    const char *e = "{\"job\":\"Ghost\",\"filaments\":[],\"source\":\"none\"}"; /* no file: nothing is made up */
    CHECK(paddy_pinfo_parse(e, strlen(e), &p));
    CHECK(p.title[0] == 0 && p.nfil == 0);
    paddy_pinfo_facts(&p, f, sizeof f);
    CHECK(f[0] == 0);
    const char *n = "{\"job\":\"X\",\"filaments\":null,\"grams\":0}";
    CHECK(paddy_pinfo_parse(n, strlen(n), &p) && p.nfil == 0);
    const char *u = "{\"title\":\"Caf\\u00e9 stand\",\"description\":\"" "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}";
    CHECK(paddy_pinfo_parse(u, strlen(u), &p)); /* a long description is clamped, not refused */
    char hb[96];
    paddy_html_text("&lt;p&gt;The Tab5 from M5Stack &amp;amp; more&lt;/p&gt;", hb, sizeof hb);
    CHECK(!strcmp(hb, "The Tab5 from M5Stack & more"));
    paddy_html_text("Tom &amp; Jerry", hb, sizeof hb); CHECK(!strcmp(hb, "Tom & Jerry"));
    paddy_html_text("  plain   name ", hb, sizeof hb); CHECK(!strcmp(hb, "plain name"));
    const char *he = "{\"title\":\"M5Stack &lt;b&gt;Tab5&lt;/b&gt; Mount\",\"designer\":\"A &amp;amp; B\"}";
    CHECK(paddy_pinfo_parse(he, strlen(he), &p) && !strcmp(p.title, "M5Stack Tab5 Mount") && !strcmp(p.designer, "A & B"));
}

int main(void) {
    test_chip_and_temps();
    test_server_clock();
    test_safety();
    test_pinfo();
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
    test_tone_walk();
    test_tone_table();
    test_recent_use();
    test_door_and_firmware();
    test_saver();
    test_features();
    test_state_more();
    test_session();
    test_units_clock();
    test_quiet();
    test_idle();
    test_hist();
    test_audit_people();
    test_bodies_more();
    test_move();
    test_cool();
    test_heat();
    test_watch();
    test_item_card();
    test_prep();
    test_temp_label();
    test_fil_used();
    test_printcard();
    test_issues_health();
    test_saver_card();
    test_saver_delay();
    test_alert_flow();
    test_photos();
    {   /* the door tip is steady: from the job's filament list, else the filament in use; mixed jobs get the enclosure rule; 60 s hold; vent tip */
        paddy_tipmem_t m;
        char t[2][64], u[2][100];
        memset(&m, 0, sizeof m);
        /* fallback to the active tray: PLA, none, ABS, none, PLA within 40 s gives one tip and keeps it */
        paddy_tipmem_update(&m, "job1", NULL, 0, "PLA", 0);
        CHECK(paddy_tipmem_slots(&m, t, u) == 1 && !strcmp(t[0], "Open door a little"));
        paddy_tipmem_update(&m, "job1", NULL, 0, NULL, 10);
        CHECK(paddy_tipmem_slots(&m, t, u) == 2 - 1 && !strcmp(t[0], "Open door a little")); /* no active tray: the tip stays */
        paddy_tipmem_update(&m, "job1", NULL, 0, "ABS", 20);
        paddy_tipmem_slots(&m, t, u);
        CHECK(!strcmp(t[0], "Open door a little")); /* ABS seen, but a tip that is showing stays 60 s */
        paddy_tipmem_update(&m, "job1", NULL, 0, NULL, 30);
        paddy_tipmem_update(&m, "job1", NULL, 0, "PLA", 40);
        paddy_tipmem_slots(&m, t, u);
        CHECK(!strcmp(t[0], "Open door a little"));
        paddy_tipmem_update(&m, "job1", NULL, 0, "PLA", 70); /* after 60 s the enclosure rule takes over for the rest of the print */
        CHECK(paddy_tipmem_slots(&m, t, u) == 2 && !strcmp(t[0], "Keep door closed") && !strcmp(t[1], "Ventilate the room") && !strcmp(u[1], "ABS gives off fumes"));
        paddy_tipmem_update(&m, "job1", NULL, 0, "PLA", 400);
        CHECK(paddy_tipmem_slots(&m, t, u) == 2 && !strcmp(t[0], "Keep door closed")); /* and stays */
        /* from the job's own list: PLA red, white, blue and ABS black: the enclosure tip at once, whatever the tray does */
        const char *job[4] = {"PLA", "PLA", "PLA", "ABS"};
        memset(&m, 0, sizeof m);
        paddy_tipmem_update(&m, "job2", job, 4, "PLA", 0);
        CHECK(paddy_tipmem_slots(&m, t, u) == 2 && !strcmp(t[0], "Keep door closed") && !strcmp(u[0], "ABS likes warm air"));
        paddy_tipmem_update(&m, "job2", job, 4, NULL, 5);
        paddy_tipmem_update(&m, "job2", job, 4, "PLA", 10);
        CHECK(paddy_tipmem_slots(&m, t, u) == 2 && !strcmp(t[0], "Keep door closed"));
        /* a PLA-only job has no vent tip; another job starts over */
        const char *pla[1] = {"PLA"};
        paddy_tipmem_update(&m, "job3", pla, 1, NULL, 20);
        CHECK(paddy_tipmem_slots(&m, t, u) == 1 && !strcmp(t[0], "Open door a little"));
        /* nothing known: no tip */
        memset(&m, 0, sizeof m);
        paddy_tipmem_update(&m, "job4", NULL, 0, NULL, 0);
        CHECK(paddy_tipmem_slots(&m, t, u) == 0);
    }
    printf("%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
