/* Renders the Paddy screens with LVGL's software renderer into a memory buffer and writes BMP files.
 * It is the same paddy_ui.c as the firmware. It is not a window: no SDL, so it runs anywhere. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "lvgl.h"
#include "paddy_core.h"
#include "paddy_ui.h"
#include "paddy_help.h"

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

/* Touch targets: every pressable thing on a screen must be at least MIN_TOUCH pixels each way (a finger is not a
 * mouse). Big backdrops are not buttons, and a text box is a field, so they are skipped. */
#define MIN_TOUCH 80
static int touch_bad, touch_seen;
static const char *label_of(lv_obj_t *o) {
    if (lv_obj_check_type(o, &lv_label_class)) return lv_label_get_text(o);
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_check_type(c, &lv_label_class)) return lv_label_get_text(c);
    }
    return "";
}
static void walk_touch(lv_obj_t *o, const char *name) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_obj_update_layout(c);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) && !lv_obj_check_type(c, &lv_textarea_class) &&
            !lv_obj_check_type(c, &lv_keyboard_class) && !lv_obj_check_type(c, &lv_slider_class)) {
            int w = lv_obj_get_width(c), h = lv_obj_get_height(c);
            if (!(w >= PADDY_W / 2 && h >= PADDY_H / 2) && w > 0 && h > 0) {
                touch_seen++;
                if (w < MIN_TOUCH || h < MIN_TOUCH) {
                    lv_area_t a;
                    lv_obj_get_coords(c, &a);
                    printf("  TOUCH %-28s %4dx%-4d at (%d,%d) \"%s\"\n", name, w, h, (int)a.x1, (int)a.y1, label_of(c));
                    touch_bad++;
                }
            }
        }
        walk_touch(c, name);
    }
}

static void shot(const char *name) {
    for (int i = 0; i < 40; i++) {
        lv_tick_inc(30);
        lv_timer_handler();
    }
    walk_touch(lv_screen_active(), name);
    walk_touch(lv_layer_top(), name);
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

/* a pointer the simulator can press, so the wake-up touch can be tried for real */
static int PX, PY;
static bool PD;
static void ptr_read(lv_indev_t *i, lv_indev_data_t *d) {
    (void)i;
    d->point.x = PX;
    d->point.y = PY;
    d->state = PD ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}
static void spin(int n) {
    for (int i = 0; i < n; i++) {
        lv_tick_inc(30);
        lv_timer_handler();
    }
}
static void tap_down(int x, int y) { PX = x; PY = y; PD = true; spin(6); }
static void tap_up(void) { PD = false; spin(6); }
/* the clock runs ms forward, a second at a time, so every timer and fade runs as it would on the device */
static void advance(int ms) {
    for (int t = 0; t < ms; t += 1000) {
        lv_tick_inc(1000);
        lv_timer_handler();
    }
}

static char last_cmd[512];
static int sim_fail, sim_pass;
#define EXPECT(c) do { if (c) sim_pass++; else { sim_fail++; printf("  FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static void cmd(const char *b, void *u) { (void)u; snprintf(last_cmd, sizeof last_cmd, "%s", b); printf("  cmd -> %s\n", b); }
static void login(const char *pin, void *u) { (void)u; printf("  login with %zu digits\n", strlen(pin)); }
static void camera(bool on, void *u) { (void)u; printf("  camera stream %s\n", on ? "on" : "off"); }
static void pref(const char *k, int v, void *u) { (void)u; printf("  pref %s=%d\n", k, v); }
static void setup(const char *a, const char *b, const char *c, void *u) { (void)u; (void)b; printf("  setup ssid=%s server=%s\n", a, c); }
static void signout(void *u) { (void)u; printf("  sign out\n"); }
static int64_t now(void *u) { (void)u; return NOW; }
static void sound(int t, void *u) { (void)u; printf("  sound %d\n", t); }
static void pair(int c, void *u) { (void)u; printf("  pairing command %d\n", c); }
static void fetch(int what, void *u) { (void)u; printf("  fetch %d\n", what); }
static void post(int what, const char *b, void *u) { (void)u; printf("  post %d %s\n", what, b); }
static int last_backlight = 100;
static void backlight(int pct, void *u) { (void)u; last_backlight = pct; printf("  backlight %d%%\n", pct); }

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

/* make -C tab5/sim HELP=1: every lesson card, the list, the welcome offer, the ? buttons and the swipe */
static void help_shots(void) {
    paddy_ui_set_link(PADDY_LINK_LIVE);
    feed(PRINTING);
    spin(40);
    shot("help-welcome");
    tap_down(640, 650); tap_up(); /* the offer is modal: a press outside the buttons does nothing */
    EXPECT(paddy_help_is_open());
    tap_down(190 + 40 + 170, 120 + 372 + 50); tap_up(); /* Not now */
    EXPECT(!paddy_help_is_open());
    shot("help-after-skip");
    tap_down(862 + 44, 24 + 44); tap_up(); /* the ? on the front page while printing */
    EXPECT(paddy_help_is_open());
    shot("help-from-printing");
    tap_down(PADDY_W - 44 - 44, 24 + 44); tap_up(); /* close */
    EXPECT(!paddy_help_is_open());
    for (int l = 0; l < paddy_help_lesson_count(); l++)
        for (int c = 0; c < paddy_help_card_count(l); c++) {
            char n[64];
            paddy_help_open_lesson(l, c, false);
            spin(100); /* the longest picture needs about 3 s */
            snprintf(n, sizeof n, "help-l%02d-c%d", l, c + 1);
            shot(n);
        }
    paddy_help_open_list();
    shot("help-list");
    tap_down(44 + 300, 128 + 108 * 2 + 48); tap_up(); /* the Start a print lesson is first in the left column of row 3 */
    EXPECT(paddy_help_is_open());
    paddy_help_open_lesson(1, 0, false);
    spin(10);
    tap_down(900, 400); PX = 700; spin(6); tap_up(); /* a swipe left: next card */
    EXPECT(paddy_help_card() == 1);
    tap_down(700, 400); PX = 900; spin(6); tap_up(); /* a swipe right: back */
    EXPECT(paddy_help_card() == 0);
    tap_down(900, 400); PX = 840; PY = 480; spin(6); tap_up(); /* too short: stays */
    EXPECT(paddy_help_card() == 0);
    tap_down(900, 400); PX = 700; PY = 560; spin(6); tap_up(); /* too steep: stays */
    EXPECT(paddy_help_card() == 0);
    tap_down(PADDY_W - 44 - 44, 24 + 44); tap_up();
    EXPECT(!paddy_help_is_open());
    /* the ? on other screens opens the lesson for that screen */
    paddy_ui_goto("filaments");
    spin(10);
    tap_down(1148 + 44, 24 + 44); tap_up();
    EXPECT(paddy_help_is_open());
    shot("help-from-filaments");
    paddy_help_close();
    printf("help checks: %d passed, %d failed\n", sim_pass, sim_fail);
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc > 1) outdir = argv[1];
    mkdir(outdir, 0755);
    lv_init();
    fb = calloc((size_t)W * H, 4);
    lv_display_t *d = lv_display_create(W, H);
    lv_display_set_color_format(d, LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_buffers(d, fb, NULL, (uint32_t)(W * H * 4), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(d, flush);
    make_cam();
    lv_indev_t *ptr = lv_indev_create();
    lv_indev_set_type(ptr, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(ptr, ptr_read);
    lv_indev_set_display(ptr, d);
    paddy_ui_cbs_t cb = {cmd, login, camera, pref, setup, signout, now, sound, pair, fetch, post, backlight, NULL};
    paddy_ui_prefs_t pf = {0, true, true, 1};
    pf.help = (argc > 2 && !strcmp(argv[2], "help")) ? 0 : 100; /* the welcome offer only shows in the help run */
    paddy_ui_init(&cb, &pf);
    if (argc > 2 && !strcmp(argv[2], "help")) { help_shots(); return sim_fail ? 1 : 0; }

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

    /* ===== later batches ===== */
    static const char *HIST =
        "{\"ratio\":1.18,\"samples\":5,\"prints\":["
        "{\"name\":\"Benchy hull\",\"start\":\"2023-11-14T20:00:00Z\",\"end\":\"2023-11-14T22:03:20Z\",\"seconds\":7380,\"result\":\"done\",\"layers\":300,\"est\":6800},"
        "{\"name\":\"Gear train v3 with a very long file name that must be cut off\",\"start\":\"2023-11-14T10:00:00Z\",\"end\":\"2023-11-14T10:30:00Z\",\"seconds\":1800,\"result\":\"failed\",\"layers\":10},"
        "{\"name\":\"Cable clip\",\"start\":\"2023-11-13T10:00:00Z\",\"end\":\"2023-11-13T11:00:00Z\",\"seconds\":3600,\"result\":\"stopped\",\"layers\":50},"
        "{\"name\":\"Phone stand\",\"start\":\"2023-11-12T10:00:00Z\",\"end\":\"2023-11-12T14:20:00Z\",\"seconds\":15600,\"result\":\"done\",\"layers\":400}],"
        "\"totals\":{\"hours\":23.4,\"prints\":9,\"done\":7,\"failed\":2,\"successPct\":78},"
        "\"maintenance\":[{\"id\":\"plate\",\"name\":\"Wash the build plate\",\"hours\":20,\"sinceHours\":21.5,\"due\":true,\"soon\":true},"
        "{\"id\":\"rods\",\"name\":\"Clean the carbon rods\",\"hours\":100,\"sinceHours\":93,\"due\":false,\"soon\":true},"
        "{\"id\":\"screws\",\"name\":\"Lubricate the lead screws\",\"hours\":200,\"sinceHours\":42,\"due\":false,\"soon\":false},"
        "{\"id\":\"nozzle\",\"name\":\"Check the nozzle for wear\",\"hours\":300,\"sinceHours\":42,\"due\":false,\"soon\":false},"
        "{\"id\":\"filter\",\"name\":\"Replace the carbon filter\",\"hours\":500,\"sinceHours\":42,\"due\":false,\"soon\":false}]}";
    static const char *AUDIT =
        "[{\"at\":\"2023-11-14T22:10:20Z\",\"who\":\"Tab5\",\"what\":\"paused the print\"},"
        "{\"at\":\"2023-11-14T21:50:00Z\",\"who\":\"Quill\",\"what\":\"moved X by 10 mm\"},"
        "{\"at\":\"2023-11-14T20:01:00Z\",\"who\":\"Someone\",\"what\":\"set the nozzle to 215 degrees\"}]";
    static const char *PEOPLE =
        "[{\"id\":\"a1b2\",\"name\":\"Quill\",\"always\":false,\"milestones\":false,\"methods\":[\"ntfy\"]},"
        "{\"id\":\"c3d4\",\"name\":\"Rover\",\"always\":true,\"milestones\":false,\"methods\":[]},"
        "{\"id\":\"e5f6\",\"name\":\"Sage\",\"always\":false,\"milestones\":false,\"methods\":[\"ntfy\"]}]";
    NOW = 1700000000;
    paddy_ui_prefs_t lb = {0, true, true, 1, PADDY_UNITS_C, false, false, 22, 7, 0, -300};
    paddy_ui_init(&cb, &lb);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_on_http(PADDY_NET_HISTORY, 200, HIST, strlen(HIST));
    paddy_ui_on_http(PADDY_NET_AUDIT, 200, AUDIT, strlen(AUDIT));
    paddy_ui_on_http(PADDY_NET_PEOPLE, 200, PEOPLE, strlen(PEOPLE));

    /* 1. printer messages */
#define NOTICES "\"alerts\":[{\"code\":\"0300 400C\",\"text\":\"The nozzle temperature is abnormal. The heater may be loose or damaged.\"}," \
                "{\"code\":\"0500 0100\",\"text\":\"The door is open.\"}],"
    {
        char *runout = strdup(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""), "\"job\"",
                            "\"error\":\"Filament ran out in slot 1. Load new filament, then resume.\",\"errorCode\":\"0700 2000\",\"job\""));
        paddy_ui_goto("home");
        feed(runout);
        shot("b-runout-code");
        char *rn = edit(runout, "\"job\"", "\"alerts\":[{\"code\":\"0700 2000\",\"text\":\"Slot 1 filament has run out.\"}],\"job\"");
        feed(rn);
        shot("b-runout-code-notices");
        feed(edit(PRINTING, "\"job\"", NOTICES "\"job\""));
        paddy_ui_goto("home");
        shot("b-home-notice-chip");
        paddy_ui_goto("notices");
        shot("b-notices");
    }

    /* 2. move and extrude */
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
    paddy_ui_goto("move");
    shot("b-move-idle");
    paddy_ui_open_sheet("zdown");
    shot("b-move-zdown-ask");
    paddy_ui_open_sheet("home");
    shot("b-move-home-ask");
    paddy_ui_goto("move");
    feed(PRINTING);
    shot("b-move-printing-disabled");

    /* 3. history and maintenance */
    paddy_ui_goto("history");
    shot("b-history");
    paddy_ui_goto("maint");
    shot("b-maint");
    paddy_ui_goto("activity");
    shot("b-activity");

    /* 4. roles */
    paddy_ui_set_role(true);
    paddy_ui_goto("home");
    shot("b-view-home-printing");
    paddy_ui_goto("controls");
    shot("b-view-controls");
    paddy_ui_goto("move");
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
    shot("b-view-move");
    paddy_ui_goto("maint");
    shot("b-view-maint");
    paddy_ui_goto("settings");
    shot("b-view-settings");
    paddy_ui_set_role(false);

    /* 5. units, clock, quiet hours, idle time */
    paddy_ui_goto("sounds");
    shot("b-sounds-off");
    paddy_ui_prefs_t lq = {0, true, true, 1, PADDY_UNITS_F, true, true, 22, 7, 10, 570};
    paddy_ui_init(&cb, &lq);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_on_http(PADDY_NET_HISTORY, 200, HIST, strlen(HIST));
    feed(PRINTING);
    paddy_ui_goto("sounds");
    shot("b-sounds-quiet-F-24h");
    paddy_ui_goto("display");
    shot("b-display");
    paddy_ui_goto("home");
    shot("b-home-printing-F-24h");
    paddy_ui_init(&cb, &lb);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_on_http(PADDY_NET_HISTORY, 200, HIST, strlen(HIST));

    /* 6. idle screen and cleaning mode */
    feed(PRINTING);
    paddy_ui_goto("saver");
    shot("b-saver-printing");
    paddy_ui_goto("awake");
    feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
    paddy_ui_goto("saver");
    shot("b-saver-ready");
    paddy_ui_goto("awake");
    paddy_ui_goto("settings");
    paddy_ui_goto("clean");
    shot("b-clean");
    paddy_ui_goto("awake");

    /* 7. plate cooling and Done at */
    feed(PRINTING);
    paddy_ui_goto("home");
    shot("b-home-done-at");
    {
        char *done = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\""));
        for (int i = 0; i < 5; i++) {
            char tb[40];
            snprintf(tb, sizeof tb, "\"bed\":{\"now\":%d", 58 - i * 2);
            feed(edit(done, "\"bed\":{\"now\":60", tb));
            lv_tick_inc(30000);
        }
        paddy_ui_goto("home");
        shot("b-home-done-cooling");
        feed(edit(edit(done, "\"bed\":{\"now\":60", "\"bed\":{\"now\":34"), "\"nozzle\":{\"now\":214.6", "\"nozzle\":{\"now\":40"));
        shot("b-home-done-cool");
    }
    {
        char *idle = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        for (int i = 0; i < 5; i++) {
            char tb[40];
            snprintf(tb, sizeof tb, "\"bed\":{\"now\":%d", 58 - i * 2);
            feed(edit(idle, "\"bed\":{\"now\":60", tb));
            lv_tick_inc(30000);
        }
        paddy_ui_goto("home");
        shot("b-home-idle-cooling");
    }

    /* 8. the alert prompt */
    paddy_ui_init(&cb, &lb);
    paddy_ui_set_link(PADDY_LINK_LIVE);
    paddy_ui_on_http(PADDY_NET_PEOPLE, 200, PEOPLE, strlen(PEOPLE));
    feed(edit(PRINTING, "\"job\"", "\"askAlerts\":true,\"printId\":\"1699999900\",\"job\""));
    shot("b-alert-ask");
    paddy_ui_open_alerts("pick");
    shot("b-alert-pick");
    paddy_ui_open_alerts("pin");
    shot("b-alert-pin");
    paddy_ui_open_alerts("pinerr");
    shot("b-alert-pin-wrong");
    paddy_ui_open_alerts("name");
    shot("b-alert-name");
    paddy_ui_open_alerts("newpin");
    shot("b-alert-newpin");
    paddy_ui_open_alerts("method");
    shot("b-alert-method");
    paddy_ui_open_alerts("made");
    shot("b-alert-made");
    paddy_ui_open_alerts("close");
    paddy_ui_notice("This screen is view only. Sign in with the full PIN to control the printer.", true);
    shot("b-toast");
    paddy_ui_goto("settings");
    shot("b-settings-after");

    /* photos */
    {
        static const char *SNAPS =
            "[{\"name\":\"20231114-170320_done_Benchy-hull.jpg\",\"label\":\"done\",\"job\":\"Benchy-hull\",\"when\":\"20231114-170320\"},"
            "{\"name\":\"20231113-221000_runout_Gear-train-v3.jpg\",\"label\":\"runout\",\"job\":\"Gear-train-v3\",\"when\":\"20231113-221000\"},"
            "{\"name\":\"20231112-101500_failed_Cable-clip.jpg\",\"label\":\"failed\",\"job\":\"Cable-clip\",\"when\":\"20231112-101500\"}]";
        paddy_ui_init(&cb, &lb);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        paddy_ui_on_http(PADDY_NET_SNAPS, 200, SNAPS, strlen(SNAPS));
        paddy_ui_goto("photos");
        shot("b-photos-loading-or-list");
        paddy_ui_open_photo(NULL);
        shot("b-photo-loading");
        paddy_ui_open_photo(&camdsc);
        shot("b-photo-open");
        tap_down(640, 300);
        tap_up();
        shot("b-photo-closed");
        paddy_ui_on_http(PADDY_NET_SNAPS, 200, "[]", 2);
        shot("b-photos-empty");
    }

    /* 9. the idle screen starts by itself, and the first touch only wakes it */
    {
        paddy_ui_prefs_t li = {0, true, true, 1, PADDY_UNITS_C, false, false, 22, 7, 2, -300};
        paddy_ui_init(&cb, &li);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        paddy_ui_goto("home");
        lv_display_trigger_activity(NULL);
        spin(40);
        printf("  --- 100 s untouched: no idle screen yet\n");
        for (int i = 0; i < 100; i++) { lv_tick_inc(1000); lv_timer_handler(); }
        shot("b-idle-not-yet");
        printf("  --- 2 minutes untouched: the idle screen starts and the backlight dims\n");
        for (int i = 0; i < 25; i++) { lv_tick_inc(1000); lv_timer_handler(); }
        shot("b-idle-auto");
        printf("  --- touching where the Settings button is: it must only wake the screen\n");
        tap_down(1192, 68);
        tap_up();
        shot("b-idle-after-first-touch");
        printf("  --- the second touch on the same spot is a normal press\n");
        tap_down(1192, 68);
        tap_up();
        shot("b-idle-after-second-touch");
    }
    
    /* ===== the light button on the front page ===== */
    {
        paddy_ui_prefs_t lp = {0, false, true, 1};
        paddy_ui_init(&cb, &lp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        const char *states[3] = {PRINTING, edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""),
                                 edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\"")};
        const char *names[3] = {"printing", "idle", "paused"};
        for (int i = 0; i < 3; i++) {
            feed(states[i]); /* light is off in the fixture */
            paddy_ui_goto("home");
            printf("  --- light button, %s, light off\n", names[i]);
            last_cmd[0] = 0;
            tap_down(1049, 68);
            tap_up();
            EXPECT(!strcmp(last_cmd, "{\"action\":\"light\",\"on\":true}"));
            shot(i == 0 ? "light-off-printing" : i == 1 ? "light-off-idle" : "light-off-paused");
            feed(edit(states[i], "\"light\":false", "\"light\":true"));
            printf("  --- light button, %s, light on\n", names[i]);
            last_cmd[0] = 0;
            tap_down(1049, 68);
            tap_up();
            EXPECT(!strcmp(last_cmd, "{\"action\":\"light\",\"on\":false}"));
            shot(i == 0 ? "light-on-printing" : i == 1 ? "light-on-idle" : "light-on-paused");
        }
    }

    /* ===== burn-in care: the saver stages, the roaming clock, and a touch that only wakes ===== */
    {
        paddy_ui_prefs_t bp = {.theme = 0, .anim = false, .tint = true, .sound = 1, .idle_min = 2, .volume = 2, .off_min = 10, .dim = 2};
        paddy_ui_init(&cb, &bp);
        paddy_ui_set_link(PADDY_LINK_LIVE);
        const char *idle = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"idle\""));
        feed(idle);
        paddy_ui_goto("home");
        last_backlight = 100;
        lv_display_trigger_activity(NULL); /* the idle time starts from now */
        printf("  --- stages: full, dim, off\n");
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL);
        advance(119000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && last_backlight == 100);
        advance(3000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM && last_backlight == 12);
        shot("saver-dim-first-spot");
        /* the clock hops every 30 to 60 seconds, always inside the screen, always somewhere new */
        int px, py, moved = 0, inside = 1;
        paddy_ui_saver_pos(&px, &py);
        int first_x = px, first_y = py;
        for (int w = 0; w < 6; w++) {
            advance(61000);
            int x, y;
            paddy_ui_saver_pos(&x, &y);
            if (abs(x - px) + abs(y - py) >= 100) moved++;
            if (x < 0 || y < 0 || x + 680 > PADDY_W || y + 400 > PADDY_H) inside = 0;
            px = x;
            py = y;
            if (w == 0) shot("saver-dim-second-spot");
        }
        EXPECT(moved == 6 && inside);
        EXPECT(!(px == first_x && py == first_y));
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM); /* about 8 minutes in: still dim, the screen-off delay is 10 */
        advance(5 * 60000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_OFF && last_backlight == 0);
        shot("saver-off");
        /* a touch only wakes: the light button is under the finger and must not fire */
        last_cmd[0] = 0;
        tap_down(1049, 68);
        tap_up();
        EXPECT(last_cmd[0] == 0);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && last_backlight == 100);
        tap_down(1049, 68);
        tap_up();
        EXPECT(!strcmp(last_cmd, "{\"action\":\"light\",\"on\":true}")); /* the second touch is a normal press */
        /* the gear under a touch while dim: it wakes, it does not open Settings */
        advance(125000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM);
        tap_down(1192, 68);
        tap_up();
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL && paddy_ui_screen() == 0);
        /* a running print keeps the dim saver (never black), and the clock still roams */
        feed(PRINTING);
        paddy_ui_goto("home");
        advance(20 * 60000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM && last_backlight == 12);
        shot("saver-dim-printing");
        int a1x, a1y, a2x, a2y;
        paddy_ui_saver_pos(&a1x, &a1y);
        advance(61000);
        paddy_ui_saver_pos(&a2x, &a2y);
        EXPECT(abs(a1x - a2x) + abs(a1y - a2y) >= 100);
        /* things that need a person wake it without a touch: runout, failure, an open door */
        feed(edit(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"paused\""), "\"job\"", "\"error\":\"Filament ran out in slot 1.\",\"job\""));
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL);
        feed(PRINTING);
        advance(5 * 60000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM);
        feed(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"failed\""));
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL);
        feed(idle);
        advance(125000);
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_DIM);
        feed(edit(idle, "\"light\":false", "\"light\":false,\"door\":true,\"caps\":{\"chamber\":true,\"door\":true,\"lights\":1}"));
        EXPECT(paddy_ui_stage() == PADDY_SCREEN_FULL);
        /* Done and Dismiss stick: the same finished print does not come back */
        const char *fin = strdup(edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"done\""));
        feed(fin);
        paddy_ui_goto("home");
        EXPECT(paddy_ui_mode() == PADDY_MODE_DONE);
        spin(10); /* let the screen finish drawing before a finger lands on it */
        tap_down(300, 620); /* the Done button */
        tap_up();
        EXPECT(paddy_ui_mode() == PADDY_MODE_IDLE);
        feed(fin);
        EXPECT(paddy_ui_mode() == PADDY_MODE_IDLE);
        feed(PRINTING);
        feed(fin);
        EXPECT(paddy_ui_mode() == PADDY_MODE_IDLE); /* same job and print id: still answered */
        feed(edit(fin, "Benchy hull", "Another print"));
        EXPECT(paddy_ui_mode() == PADDY_MODE_DONE); /* a different print asks again */
        const char *bad = edit(PRINTING, "\"phase\":\"printing\"", "\"phase\":\"failed\",\"error\":\"The nozzle is clogged.\",\"errorCode\":\"0300 4006\"");
        feed(bad);
        paddy_ui_goto("home");
        EXPECT(paddy_ui_mode() == PADDY_MODE_FAILED);
        shot("home-failed");
        tap_down(300, 620);
        tap_up();
        EXPECT(paddy_ui_mode() == PADDY_MODE_IDLE);
    }
    printf("sim checks: %d passed, %d failed\n", sim_pass, sim_fail);
    printf("touch targets: %d pressable things seen, %d smaller than %d px\n", touch_seen, touch_bad, MIN_TOUCH);
    if (sim_fail) return 3;
    if (getenv("PADDY_STRICT_TOUCH") && touch_bad) return 2;
    return 0;
}
