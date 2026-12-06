/* The Tab5 screens in a browser: the same paddy_ui.c, paddy_core.c, fonts and 1280x720 layout as the firmware, compiled to
 * WebAssembly. The page (web/tab5-view.html and web/tab5-view.js) draws the frame buffer on a canvas, turns clicks into touches
 * and does the Tab5's network calls with fetch(), the way main/net.c and main/api.c do on the unit.
 *
 *   bash tools/build-tab5-view.sh        builds web/tab5-view/tab5.js and tab5.wasm with Emscripten
 */
#include <emscripten.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"
#include "paddy_core.h"
#include "paddy_ui.h"

#define W 1280
#define H 720

static uint8_t *fb;
static int dirty = 1;
static lv_display_t *disp;
static int px, py, pdown;
static lv_image_dsc_t cam_dsc, photo_dsc, th_dsc[PADDY_THUMB_SLOTS];
static uint16_t cam_px[640 * 360];
static uint16_t *photo_px; /* up to 1280 x 720 */
static uint16_t *th_px[PADDY_THUMB_SLOTS];

/* ---- calls out to the page (web/tab5-view.js, object window.tv) ---- */
EM_JS(void, js_call, (const char *what, const char *a, const char *b, int n), {
    if (window.tv && window.tv.call) window.tv.call(UTF8ToString(what), a ? UTF8ToString(a) : "", b ? UTF8ToString(b) : "", n);
});
EM_JS(double, js_now, (void), { return Date.now() / 1000; });

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *p) {
    (void)a;
    (void)p;
    dirty = 1;
    lv_display_flush_ready(d);
}
static void ptr_read(lv_indev_t *i, lv_indev_data_t *data) {
    (void)i;
    data->point.x = px;
    data->point.y = py;
    data->state = pdown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

/* ---- the screens' callbacks ---- */
static void cb_cmd(const char *b, void *u) { (void)u; js_call("cmd", b, "", 0); }
static void cb_login(const char *pin, void *u) { (void)u; js_call("login", pin, "", 0); }
static void cb_camera(bool on, void *u) { (void)u; js_call("camera", "", "", on); }
static void cb_pref(const char *k, int v, void *u) { (void)u; js_call("pref", k, "", v); }
static void cb_setup(const char *a, const char *b, const char *c, void *u) { (void)u; (void)a; (void)b; (void)c; }
static void cb_signout(void *u) { (void)u; js_call("signout", "", "", 0); }
static int64_t cb_now(void *u) { (void)u; return (int64_t)js_now(); }
static void cb_sound(int t, void *u) { (void)u; js_call("sound", "", "", t); }
static void cb_pair(int c, void *u) { (void)u; js_call("pair", "", "", c); }
static void cb_backlight(int pct, void *u) { (void)u; js_call("backlight", "", "", pct); }

/* The same table the firmware keeps in main/net.c, for the calls that are not in paddy_api_route. */
static void request(int what, const char *body) {
    static const struct { int what; const char *m, *path; } routes[] = {
        {PADDY_NET_HISTORY, "GET", "/api/history"},          {PADDY_NET_AUDIT, "GET", "/api/audit"},
        {PADDY_NET_PEOPLE, "GET", "/api/people"},            {PADDY_NET_SNAPS, "GET", "/api/snapshots"},
        {PADDY_NET_MAINT, "POST", "/api/maintenance/done"},  {PADDY_NET_SUBSCRIBE, "POST", "/api/people/subscribe"},
        {PADDY_NET_CREATE, "POST", "/api/people/create"},    {PADDY_NET_METHOD, "POST", "/api/people/method"},
        {PADDY_NET_DISMISS, "POST", "/api/alerts/dismiss"},
    };
    if (what == PADDY_NET_THUMB) { js_call("thumb", body, "", 0); return; }  /* the page decodes the picture into a slot */
    if (what == PADDY_NET_POSE) return; /* the browser view keeps the built-in mascot */
    if (what == PADDY_NET_PHOTO) { js_call("photo", body, "", 0); return; }
    if (what == PADDY_NET_OTA_CHECK || what == PADDY_NET_OTA_INSTALL) { /* the Tab5's own software: not in a browser */
        paddy_ui_set_update(PADDY_OTA_FAILED, 0, "Software updates are for the real Tab5, not this browser view.");
        return;
    }
    const char *method = NULL;
    char path[240];
    if (what >= PADDY_API_SERVER && what < PADDY_API_LAST) {
        if (!paddy_api_route(what, what == PADDY_API_DEVDEL ? body : NULL, &method, path, sizeof path)) return;
    } else {
        for (size_t i = 0; i < sizeof routes / sizeof routes[0]; i++)
            if (routes[i].what == what) { method = routes[i].m; snprintf(path, sizeof path, "%s", routes[i].path); }
        if (!method) return;
    }
    js_call(method, path, !strcmp(method, "POST") ? body : "", what);
}
static void cb_fetch(int what, void *u) { (void)u; request(what, ""); }
static void cb_post(int what, const char *b, void *u) { (void)u; request(what, b); }

/* ---- what the page calls ---- */
EMSCRIPTEN_KEEPALIVE void tv_init(int theme, int anim, int tint, int sound, int units, int clock24, int tz_min, int volume) {
    lv_init();
    fb = calloc((size_t)W * H, 4);
    disp = lv_display_create(W, H);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_ARGB8888);
    lv_display_set_buffers(disp, fb, NULL, (uint32_t)(W * H * 4), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(disp, flush);
    lv_indev_t *ptr = lv_indev_create();
    lv_indev_set_type(ptr, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(ptr, ptr_read);
    lv_indev_set_display(ptr, disp);
    cam_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    cam_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    cam_dsc.header.w = 640;
    cam_dsc.header.h = 360;
    cam_dsc.header.stride = 640 * 2;
    cam_dsc.data = (const uint8_t *)cam_px;
    cam_dsc.data_size = sizeof cam_px;
    paddy_ui_cbs_t cb = {cb_cmd, cb_login, cb_camera, cb_pref, cb_setup, cb_signout, cb_now, cb_sound, cb_pair, cb_fetch, cb_post, cb_backlight, NULL};
    paddy_ui_prefs_t pf = {0};
    pf.theme = theme;
    pf.anim = anim != 0;
    pf.tint = tint != 0;
    pf.sound = sound;
    pf.units = units;
    pf.clock24 = clock24 != 0;
    pf.tz_min = tz_min;
    pf.volume = volume;
    pf.help = 100; /* no welcome tour in the review view */
    paddy_ui_init(&cb, &pf);
}
EMSCRIPTEN_KEEPALIVE uint8_t *tv_fb(void) { return fb; }
/* Runs the screens' timers; returns 1 when the picture changed. */
EMSCRIPTEN_KEEPALIVE int tv_frame(int ms) {
    lv_tick_inc((uint32_t)ms);
    lv_timer_handler();
    int d = dirty;
    dirty = 0;
    return d;
}
EMSCRIPTEN_KEEPALIVE void tv_pointer(int x, int y, int down) { px = x; py = y; pdown = down; }
EMSCRIPTEN_KEEPALIVE void tv_link(int l) { paddy_ui_set_link(l == 0 ? PADDY_LINK_LIVE : l == 1 ? PADDY_LINK_DOWN : PADDY_LINK_401); } /* 0 live, 1 down, 2 signed out */
EMSCRIPTEN_KEEPALIVE void tv_pin_mode(int on) { paddy_ui_set_pin_mode(on != 0); }
EMSCRIPTEN_KEEPALIVE void tv_login_error(const char *m) { paddy_ui_set_login_error(m && m[0] ? m : NULL); }
EMSCRIPTEN_KEEPALIVE void tv_notice(const char *m, int bad) { paddy_ui_notice(m, bad != 0); }
EMSCRIPTEN_KEEPALIVE void tv_role(int view_only) { paddy_ui_set_role(view_only != 0); }
EMSCRIPTEN_KEEPALIVE void tv_wifi(const char *m) { paddy_ui_set_wifi_status(m); }
EMSCRIPTEN_KEEPALIVE void tv_server_label(const char *m) { paddy_ui_set_server_label(m); }
/* One /api/events message; returns 1 when it was understood. */
EMSCRIPTEN_KEEPALIVE int tv_state(const char *json) {
    static paddy_state_t st;
    if (!paddy_state_parse(json, strlen(json), &st)) return 0;
    paddy_ui_set_state(&st);
    return 1;
}
EMSCRIPTEN_KEEPALIVE void tv_http(int what, int status, const char *body) { paddy_ui_on_http(what, status, body, body ? strlen(body) : 0); }
EMSCRIPTEN_KEEPALIVE void tv_goto(const char *name) { paddy_ui_goto_live(name); }
EMSCRIPTEN_KEEPALIVE void tv_sheet(const char *name) { paddy_ui_open_sheet(name); }
EMSCRIPTEN_KEEPALIVE void tv_alerts(const char *step) { paddy_ui_open_alerts(step); }
EMSCRIPTEN_KEEPALIVE int tv_screen(void) { return paddy_ui_screen(); }

/* The camera: the page writes 640x360 RGB565 here, then calls tv_camera_frame(). */
EMSCRIPTEN_KEEPALIVE uint16_t *tv_cam_buf(void) { return cam_px; }
EMSCRIPTEN_KEEPALIVE void tv_camera_frame(int have) {
    paddy_ui_set_camera(have ? &cam_dsc : NULL);
    if (have) paddy_ui_camera_updated();
}
/* A plate picture: tv_thumb_buf(slot) holds up to 256x256 RGB565. */
EMSCRIPTEN_KEEPALIVE uint16_t *tv_thumb_buf(int slot) {
    if (slot < 0 || slot >= PADDY_THUMB_SLOTS) return NULL;
    if (!th_px[slot]) th_px[slot] = malloc(256 * 256 * 2);
    return th_px[slot];
}
EMSCRIPTEN_KEEPALIVE void tv_thumb_done(int slot, int w, int h) {
    if (slot < 0 || slot >= PADDY_THUMB_SLOTS) return;
    if (w <= 0 || h <= 0 || !th_px[slot]) { paddy_ui_set_thumb(NULL, slot); return; }
    lv_image_dsc_t *d = &th_dsc[slot];
    memset(d, 0, sizeof *d);
    d->header.magic = LV_IMAGE_HEADER_MAGIC;
    d->header.cf = LV_COLOR_FORMAT_RGB565;
    d->header.w = (uint32_t)w;
    d->header.h = (uint32_t)h;
    d->header.stride = (uint32_t)w * 2;
    d->data = (const uint8_t *)th_px[slot];
    d->data_size = (uint32_t)(w * h * 2);
    paddy_ui_set_thumb(d, slot);
}
/* A photo for the photo viewer: up to 1280x720 RGB565. */
EMSCRIPTEN_KEEPALIVE uint16_t *tv_photo_buf(void) {
    if (!photo_px) photo_px = malloc(1280 * 720 * 2);
    return photo_px;
}
EMSCRIPTEN_KEEPALIVE void tv_photo_done(int w, int h) {
    if (w <= 0 || h <= 0 || !photo_px) { paddy_ui_set_photo(NULL); return; }
    memset(&photo_dsc, 0, sizeof photo_dsc);
    photo_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    photo_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    photo_dsc.header.w = (uint32_t)w;
    photo_dsc.header.h = (uint32_t)h;
    photo_dsc.header.stride = (uint32_t)w * 2;
    photo_dsc.data = (const uint8_t *)photo_px;
    photo_dsc.data_size = (uint32_t)(w * h * 2);
    paddy_ui_set_photo(&photo_dsc);
}

/* ---- the ruler: every visible thing on screen, as JSON, so the page can draw its bounds and text heights ----
 * [[kind, x, y, w, h, text, lineHeight], ...]  kind: 0 box, 1 pressable, 2 label */
static char *dump_buf;
static size_t dump_n, dump_cap;
static void put(const char *s) {
    size_t l = strlen(s);
    if (dump_n + l + 1 > dump_cap) {
        dump_cap = (dump_n + l + 1) * 2 + 4096;
        dump_buf = realloc(dump_buf, dump_cap);
    }
    memcpy(dump_buf + dump_n, s, l + 1);
    dump_n += l;
}
static void put_text(const char *t) {
    put("\"");
    char c[3] = {0, 0, 0};
    for (; t && *t; t++) {
        if (*t == '"' || *t == '\\') { c[0] = '\\'; c[1] = *t; put(c); c[1] = 0; }
        else if ((unsigned char)*t < 32) put(" ");
        else { c[0] = *t; put(c); }
    }
    put("\"");
}
static void walk(lv_obj_t *o, int *first) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t a;
        lv_obj_get_coords(c, &a);
        int w = a.x2 - a.x1 + 1, h = a.y2 - a.y1 + 1;
        bool label = lv_obj_check_type(c, &lv_label_class);
        bool press = lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE);
        if (w > 0 && h > 0 && (label || press) && !(w >= W - 2 && h >= H - 2)) {
            char b[96];
            snprintf(b, sizeof b, "%s[%d,%d,%d,%d,%d,", *first ? "" : ",", label ? 2 : 1, (int)a.x1, (int)a.y1, w, h);
            put(b);
            *first = 0;
            put_text(label ? lv_label_get_text(c) : "");
            const lv_font_t *f = label ? lv_obj_get_style_text_font(c, 0) : NULL;
            snprintf(b, sizeof b, ",%d]", f ? (int)lv_font_get_line_height(f) : 0);
            put(b);
        }
        walk(c, first);
    }
}
EMSCRIPTEN_KEEPALIVE const char *tv_dump(void) {
    dump_n = 0;
    put("[");
    int first = 1;
    walk(lv_screen_active(), &first);
    walk(lv_layer_top(), &first);
    put("]");
    return dump_buf;
}

const unsigned char *paddy_font_data(size_t *len);
int main(void) { return 0; }
