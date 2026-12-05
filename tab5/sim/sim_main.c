/* Renders the Paddy screens with LVGL's software renderer into a memory buffer and writes BMP files.
 * It is the same paddy_ui.c as the firmware. It is not a window: no SDL, so it runs anywhere. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "lvgl.h"
#include "paddy_core.h"
#include "paddy_ui.h"

#define W 1280
#define H 720

static uint8_t *fb;
static const char *outdir = ".";
static int64_t NOW = 1700000000;

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
    (void)a;
    (void)px;
    lv_display_flush_ready(d);
}

static void shot(const char *name) {
    for (int i = 0; i < 40; i++) {
        lv_tick_inc(30);
        lv_timer_handler();
    }
    char p[512];
    snprintf(p, sizeof p, "%s/%s.bmp", outdir, name);
    FILE *f = fopen(p, "wb");
    if (!f) { perror(p); exit(1); }
    uint32_t row = W * 3, size = 54 + row * H;
    uint8_t hd[54] = {'B', 'M'};
    memcpy(hd + 2, &size, 4);
    uint32_t off = 54, dib = 40, w = W; int32_t h = -H;
    uint16_t pl = 1, bpp = 24;
    memcpy(hd + 10, &off, 4); memcpy(hd + 14, &dib, 4); memcpy(hd + 18, &w, 4); memcpy(hd + 22, &h, 4);
    memcpy(hd + 26, &pl, 2); memcpy(hd + 28, &bpp, 2);
    fwrite(hd, 1, 54, f);
    uint8_t *line = malloc(row);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            const uint8_t *s = fb + ((size_t)y * W + x) * 4; /* B G R A */
            line[x * 3] = s[0]; line[x * 3 + 1] = s[1]; line[x * 3 + 2] = s[2];
        }
        fwrite(line, 1, row, f);
    }
    free(line);
    fclose(f);
    printf("wrote %s\n", p);
}

static void cmd(const char *b, void *u) { (void)u; printf("  cmd -> %s\n", b); }
static void login(const char *pin, void *u) { (void)u; printf("  login with %zu digits\n", strlen(pin)); }
static void camera(bool on, void *u) { (void)u; printf("  camera stream %s\n", on ? "on" : "off"); }
static void pref(const char *k, int v, void *u) { (void)u; printf("  pref %s=%d\n", k, v); }
static void setup(const char *a, const char *b, const char *c, void *u) { (void)u; (void)b; printf("  setup ssid=%s server=%s\n", a, c); }
static void signout(void *u) { (void)u; printf("  sign out\n"); }
static int64_t now(void *u) { (void)u; return NOW; }
static void sound(int t, void *u) { (void)u; printf("  sound %d\n", t); }
static void pair(int c, void *u) { (void)u; printf("  pairing command %d\n", c); }

static const char *PRINTING =
    "{\"online\":true,\"model\":\"P1S\",\"name\":\"Bench P1S\",\"phase\":\"printing\",\"job\":\"Benchy hull\",\"percent\":42,"
    "\"layer\":120,\"layers\":300,\"minutes\":95,\"nozzle\":{\"now\":214.6,\"target\":215},\"bed\":{\"now\":60,\"target\":60},"
    "\"chamber\":{\"now\":31,\"target\":0},\"fanPart\":70,\"fanAux\":0,\"fanExhaust\":10,\"speed\":2,\"light\":false,"
    "\"trays\":[{\"unit\":0,\"slot\":0,\"type\":\"PLA\",\"color\":\"#ff8800\",\"remain\":80,\"active\":true},"
    "{\"unit\":0,\"slot\":1,\"type\":\"PETG\",\"color\":\"#22aa66\",\"remain\":55,\"active\":false},"
    "{\"unit\":0,\"slot\":2,\"type\":\"PLA\",\"color\":\"#2266ff\",\"remain\":9,\"active\":false},"
    "{\"unit\":0,\"slot\":3,\"type\":\"\",\"color\":\"#555555\",\"remain\":-1,\"active\":false}],"
    "\"firmware\":\"01.08.02.00\",\"wifi\":\"-48dBm\",\"lastSeen\":1700000000}";

static void feed(const char *json) {
    paddy_state_t s;
    if (!paddy_state_parse(json, strlen(json), &s)) { printf("bad json\n"); exit(1); }
    paddy_ui_set_state(&s);
}

/* a synthetic camera frame: 640x360 RGB565 */
static uint16_t camfb[640 * 360];
static lv_image_dsc_t camdsc;
static void make_cam(void) {
    for (int y = 0; y < 360; y++)
        for (int x = 0; x < 640; x++) {
            int r = 30 + y / 8, g = 36 + y / 8, b = 44 + y / 6;
            if (x > 200 && x < 440 && y > 120 && y < 330) { r = 200 - (x - 200) / 3; g = 120; b = 40; }
            if (y > 300) { r = 60; g = 60; b = 64; }
            camfb[y * 640 + x] = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
        }
    camdsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    camdsc.header.cf = LV_COLOR_FORMAT_RGB565;
    camdsc.header.w = 640;
    camdsc.header.h = 360;
    camdsc.header.stride = 640 * 2;
    camdsc.data = (const uint8_t *)camfb;
    camdsc.data_size = sizeof camfb;
}

static void with(const char *json, const char *screen, const char *name) {
    feed(json);
    paddy_ui_goto(screen);
    shot(name);
}

static char *edit(const char *base, const char *from, const char *to) {
    static char buf[4][4096];
    static int n;
    char *o = buf[n++ & 3];
    const char *p = strstr(base, from);
    if (!p) { printf("no %s\n", from); exit(1); }
    size_t a = (size_t)(p - base);
    snprintf(o, 4096, "%.*s%s%s", (int)a, base, to, p + strlen(from));
    return o;
}

int main(int argc, char **argv) {
    if (argc > 1) outdir = argv[1];
    mkdir(outdir, 0755);
    lv_init();
    fb = calloc((size_t)W * H, 4);
    lv_display_t *d = lv_display_create(W, H);
    lv_display_set_color_format(d, LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_buffers(d, fb, NULL, (uint32_t)(W * H * 4), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(d, flush);
    make_cam();
    paddy_ui_cbs_t cb = {cmd, login, camera, pref, setup, signout, now, sound, pair, NULL};
    paddy_ui_prefs_t pf = {0, true, true, 1};
    paddy_ui_init(&cb, &pf);

    shot("offline-server");
    paddy_ui_set_link(PADDY_LINK_401);
    shot("pair-asking");
    {
        paddy_pair_t p;
        const char *ok = "{\"id\":\"0123456789abcdef0123456789abcdef\",\"code\":\"4729\"}";
        paddy_pair_start(&p);
        paddy_pair_step(&p, 0);
        paddy_pair_on_request(&p, 0, 200, ok, strlen(ok));
        paddy_ui_set_pair(&p);
        shot("pair-waiting");
        const char *den = "{\"status\":\"denied\"}", *exp_ = "{\"status\":\"expired\"}";
        paddy_pair_on_poll(&p, 200, den, strlen(den));
        paddy_ui_set_pair(&p);
        shot("pair-denied");
        paddy_pair_start(&p);
        paddy_pair_step(&p, 0);
        paddy_pair_on_request(&p, 0, 200, ok, strlen(ok));
        paddy_pair_on_poll(&p, 200, exp_, strlen(exp_));
        paddy_ui_set_pair(&p);
        shot("pair-expired");
        paddy_pair_start(&p);
        paddy_pair_step(&p, 0);
        const char *many = "Too many screens are waiting. Try again in a few minutes.\n";
        paddy_pair_on_request(&p, 0, 429, many, strlen(many));
        paddy_ui_set_pair(&p);
        shot("pair-error");
        const char *tokj = "{\"status\":\"approved\",\"token\":\"f0e1d2c3b4a5968778695a4b3c2d1e0f\"}";
        paddy_pair_start(&p);
        paddy_pair_step(&p, 0);
        paddy_pair_on_request(&p, 0, 200, ok, strlen(ok));
        paddy_pair_on_poll(&p, 200, tokj, strlen(tokj));
        paddy_ui_set_pair(&p);
        shot("pair-approved");
    }
    paddy_ui_set_pin_mode(true);
    shot("pin");
    paddy_ui_set_login_error("That PIN is not right.");
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_set_link(PADDY_LINK_DOWN);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    feed(PRINTING);
    paddy_ui_set_camera(&camdsc);
    paddy_ui_goto("home");
    shot("home-printing");
    paddy_ui_open_sheet("stop");
    shot("sheet-stop");
    paddy_ui_open_sheet("pause");
    shot("sheet-pause");
    paddy_ui_goto("home");
    paddy_ui_set_camera(NULL);
    shot("home-no-camera");
    paddy_ui_set_camera(&camdsc);
    paddy_ui_goto("camera");
    shot("camera");
    paddy_ui_goto("details");
    shot("details");
    paddy_ui_goto("controls");
    shot("controls");
    paddy_ui_goto("filaments");
    shot("filaments");
    paddy_ui_goto("settings");
    shot("settings");
    paddy_ui_goto("display");
    shot("display");
    paddy_ui_goto("network");
    paddy_ui_set_server_label("192.0.2.10:8080");
    shot("network");

    with(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""), "home", "home-paused");
    with(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"prepare\""), "\"now\":214.6", "\"now\":120"), "home", "home-heating");
    with(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""), "home", "home-idle");
    with(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\""), "home", "home-done");
    with(edit(PRINTING, "\"remain\":80", "\"remain\":9"), "home", "alert-lowfilament");
    with(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""), "\"job\"", "\"error\":\"Filament ran out in slot 1.\",\"job\"")
         , "home", "alert-runout");
    /* offline screens */
    with(edit(PRINTING, "\"online\":true", "\"online\":false,\"problem\":\"network\",\"lastSeen\":1699999500"), "home", "offline-printer");
    NOW = 1700000000;
    with(edit(PRINTING, "\"online\":true", "\"online\":false,\"problem\":\"code\""), "home", "offline-code");

    /* light theme, animations off */
    pf.theme = 1;
    paddy_ui_prefs_t light = {1, false, true, 0};
    paddy_ui_init(&cb, &light);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_set_camera(&camdsc);
    with(PRINTING, "home", "light-home-printing-still");
    paddy_ui_goto("controls");
    shot("light-controls");
    with(edit(PRINTING, "\"online\":true", "\"online\":false,\"problem\":\"network\",\"lastSeen\":1699999500"), "home", "light-offline-printer");
    {
        paddy_ui_prefs_t lw = {1, false, true, 0};
        paddy_ui_init(&cb, &lw);
        paddy_ui_set_link(PADDY_LINK_401);
        paddy_pair_t p;
        const char *ok = "{\"id\":\"0123456789abcdef0123456789abcdef\",\"code\":\"0518\"}";
        paddy_pair_start(&p);
        paddy_pair_step(&p, 0);
        paddy_pair_on_request(&p, 0, 200, ok, strlen(ok));
        paddy_ui_set_pair(&p);
        shot("light-pair-waiting-still");
        paddy_ui_goto("display");
    }
    paddy_ui_prefs_t sx = {1, false, true, 2};
    paddy_ui_init(&cb, &sx);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    feed(PRINTING);
    paddy_ui_goto("display");
    shot("light-display-all-taps");

    /* first-boot setup */
    paddy_ui_prefs_t dark = {0, true, true, 1};
    paddy_ui_init(&cb, &dark);
    paddy_ui_set_found_server("192.0.2.10:8080");
    paddy_ui_show_setup("HomeWiFi", "", true);
    paddy_ui_set_wifi_status("Not connected yet");
    shot("setup");
    return 0;
}
