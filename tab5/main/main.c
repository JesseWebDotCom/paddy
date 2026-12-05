/* Paddy for the M5Stack Tab5: starts the display, the screens and the network task. */
#include <string.h>

#include "bsp/m5stack_tab5.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "nvs_flash.h"
#include "paddy_app.h"
#include "paddy_ui.h"

static const char *TAG = "paddy";
static paddy_cfg_t cfg;

void cfg_load(paddy_cfg_t *c) {
    memset(c, 0, sizeof *c);
    c->theme = 0;
    c->anim = 1;
    c->tint = 1;
    c->sound = PADDY_SOUND_ALERTS;
    nvs_handle_t h;
    if (nvs_open("paddy", NVS_READONLY, &h) == ESP_OK) {
        size_t n;
        n = sizeof c->ssid; nvs_get_str(h, "ssid", c->ssid, &n);
        n = sizeof c->pass; nvs_get_str(h, "pass", c->pass, &n);
        n = sizeof c->server; nvs_get_str(h, "server", c->server, &n);
        n = sizeof c->token; nvs_get_str(h, "token", c->token, &n);
        int32_t v;
        if (nvs_get_i32(h, "theme", &v) == ESP_OK) c->theme = v;
        if (nvs_get_i32(h, "anim", &v) == ESP_OK) c->anim = v;
        if (nvs_get_i32(h, "tint", &v) == ESP_OK) c->tint = v;
        if (nvs_get_i32(h, "sound", &v) == ESP_OK) c->sound = paddy_sound_mode_clamp(v);
        nvs_close(h);
    }
    /* Compile-time defaults fill what the person has not set on screen yet. */
    if (!c->ssid[0]) strlcpy(c->ssid, CONFIG_PADDY_DEFAULT_SSID, sizeof c->ssid);
    if (!c->pass[0] && c->ssid[0]) strlcpy(c->pass, CONFIG_PADDY_DEFAULT_WIFI_PASS, sizeof c->pass);
    if (!c->server[0]) strlcpy(c->server, CONFIG_PADDY_DEFAULT_SERVER, sizeof c->server);
}

void cfg_save_str(const char *key, const char *val) {
    nvs_handle_t h;
    if (nvs_open("paddy", NVS_READWRITE, &h) != ESP_OK) return;
    if (val && val[0]) nvs_set_str(h, key, val);
    else nvs_erase_key(h, key);
    nvs_commit(h);
    nvs_close(h);
}

void cfg_save_int(const char *key, int val) {
    nvs_handle_t h;
    if (nvs_open("paddy", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_i32(h, key, val);
    nvs_commit(h);
    nvs_close(h);
}

/* ---- callbacks from the screens (they run inside the LVGL task, so they only queue work) ---- */

static void ui_cmd(const char *body, void *u) { (void)u; net_request_cmd(body); }
static void ui_login(const char *pin, void *u) { (void)u; net_request_login(pin); }
static void ui_camera(bool want, void *u) { (void)u; net_camera_want(want); camera_set_want(want); }
static void ui_pref(const char *k, int v, void *u) {
    (void)u;
    if (!strcmp(k, "sound")) sound_set_mode(v);
    cfg_save_int(k, v);
}
static void ui_setup(const char *ssid, const char *pass, const char *server, void *u) { (void)u; net_apply_setup(ssid, pass, server); }
static void ui_signout(void *u) { (void)u; net_request_signout(); }
static int64_t ui_now(void *u) { (void)u; return net_server_now(); }
static void ui_sound(int tone, void *u) { (void)u; sound_play(tone); }
static void ui_pair(int cmd, void *u) { (void)u; net_pair_command(cmd); }

void app_main(void) {
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }
    cfg_load(&cfg);

    lv_display_t *disp = bsp_display_start();
    if (!disp) {
        ESP_LOGE(TAG, "The display did not start. Check the Tab5 is the 5 inch model and power-cycle it.");
        return;
    }
    /* The panel is portrait (720x1280); Paddy is a landscape app. */
    bsp_display_rotate(disp, LV_DISPLAY_ROTATION_90);
    bsp_display_backlight_on();

    paddy_ui_cbs_t cb = {ui_cmd, ui_login, ui_camera, ui_pref, ui_setup, ui_signout, ui_now, ui_sound, ui_pair, NULL};
    paddy_ui_prefs_t pf = {cfg.theme, cfg.anim != 0, cfg.tint != 0, cfg.sound};
    bsp_display_lock(0);
    paddy_ui_init(&cb, &pf);
    bsp_display_unlock();

    sound_start(cfg.sound);
    camera_start();
    net_start(&cfg);
    ESP_LOGI(TAG, "Paddy started, free heap %u, free PSRAM %u", (unsigned)esp_get_free_heap_size(),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}
