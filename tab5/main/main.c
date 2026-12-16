/* Paddy for the M5Stack Tab5: starts the display, the screens and the network task. */
#include <string.h>

#include "bsp/m5stack_tab5.h"
#include "esp_heap_caps.h"
#include "esp_memory_utils.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "paddy_app.h"
#include "paddy_motion.h"
#include "paddy_v7.h"
#include "paddy_ui.h"

static const char *TAG = "paddy";
static paddy_cfg_t cfg;

void cfg_load(paddy_cfg_t *c) {
    memset(c, 0, sizeof *c);
    c->theme = 0; /* Pro dark by default (the v7 look); Settings > Display can pick Pro light, Auto or Playful */
    c->anim = 1;
    c->tint = 0;
    c->sound = PADDY_SOUND_ALERTS;
    c->units = PADDY_UNITS_C;
    c->quiet_from = 22;
    c->quiet_to = 7;
    c->idle_min = 5;
    c->volume = 2;
    c->off_min = 30;
    c->dim = 2;
    c->pres_level = 2;
    c->auto_bright = 1;
    c->dim_cols = 1;
    c->dark_from = 19;
    c->dark_to = 7;
    nvs_handle_t h;
    if (nvs_open("paddy", NVS_READONLY, &h) == ESP_OK) {
        size_t n;
        n = sizeof c->ssid; nvs_get_str(h, "ssid", c->ssid, &n);
        n = sizeof c->pass; nvs_get_str(h, "pass", c->pass, &n);
        n = sizeof c->server; nvs_get_str(h, "server", c->server, &n);
        n = sizeof c->token; nvs_get_str(h, "token", c->token, &n);
        int32_t v;
        {   /* the old single Theme (0 dark, 1 light, 2 auto, 3 playful) becomes Theme + Appearance once: a unit keeps its look */
            int32_t st;
            bool has_style = nvs_get_i32(h, "style", &st) == ESP_OK;
            if (nvs_get_i32(h, "theme", &v) == ESP_OK) {
                int sty, app;
                paddy_theme_migrate(v, &sty, &app);
                c->theme = app;
                c->style = has_style ? paddy_style_clamp(st) : sty;
            } else if (has_style) c->style = paddy_style_clamp(st);
        }
        if (nvs_get_i32(h, "auto_last", &v) == ESP_OK && v >= 0 && v <= 2) c->auto_last = v;
        if (nvs_get_i32(h, "anim", &v) == ESP_OK) c->anim = v;
        if (nvs_get_i32(h, "tint", &v) == ESP_OK) c->tint = v;
        if (nvs_get_i32(h, "camhome", &v) == ESP_OK) c->cam_home = v != 0;
        if (nvs_get_i32(h, "dimcols", &v) == ESP_OK) c->dim_cols = v != 0;
        if (nvs_get_i32(h, "sound", &v) == ESP_OK) c->sound = paddy_sound_mode_clamp(v);
        if (nvs_get_i32(h, "units", &v) == ESP_OK) c->units = v == PADDY_UNITS_F ? PADDY_UNITS_F : PADDY_UNITS_C;
        if (nvs_get_i32(h, "clock24", &v) == ESP_OK) c->clock24 = v != 0;
        if (nvs_get_i32(h, "quiet_on", &v) == ESP_OK) c->quiet_on = v != 0;
        if (nvs_get_i32(h, "quiet_from", &v) == ESP_OK && v >= 0 && v <= 23) c->quiet_from = v;
        if (nvs_get_i32(h, "quiet_to", &v) == ESP_OK && v >= 0 && v <= 23) c->quiet_to = v;
        if (nvs_get_i32(h, "idle", &v) == ESP_OK) c->idle_min = paddy_idle_clamp(v);
        if (nvs_get_i32(h, "tz", &v) == ESP_OK && v >= -720 && v <= 840) c->tz_min = v;
        if (nvs_get_i32(h, "volume", &v) == ESP_OK) c->volume = paddy_volume_clamp(v);
        if (nvs_get_i32(h, "saver_off", &v) == ESP_OK) c->off_min = paddy_off_clamp(v);
        if (nvs_get_i32(h, "dim", &v) == ESP_OK) c->dim = paddy_dim_clamp(v);
        if (nvs_get_i32(h, "presence", &v) == ESP_OK) c->presence = v != 0;
        if (nvs_get_i32(h, "pres_lvl", &v) == ESP_OK) c->pres_level = paddy_motion_level_clamp(v);
        if (nvs_get_i32(h, "auto_br", &v) == ESP_OK) c->auto_bright = v != 0;
        if (nvs_get_i32(h, "dark_from", &v) == ESP_OK && v >= 0 && v <= 23) c->dark_from = v;
        if (nvs_get_i32(h, "dark_to", &v) == ESP_OK && v >= 0 && v <= 23) c->dark_to = v;
        if (nvs_get_i32(h, "help", &v) == ESP_OK && v >= 0 && v <= 100) c->help = v;
        if (nvs_get_i32(h, "tips", &v) == ESP_OK) c->tips = v;
        if (nvs_get_i32(h, "tipn", &v) == ESP_OK) c->tipn = v;
        nvs_close(h);
    }
    /* Compile-time defaults fill what the person has not set on screen yet. */
    if (!c->ssid[0]) strlcpy(c->ssid, CONFIG_PADDY_DEFAULT_SSID, sizeof c->ssid);
    if (!c->pass[0] && c->ssid[0]) strlcpy(c->pass, CONFIG_PADDY_DEFAULT_WIFI_PASS, sizeof c->pass);
    if (!c->server[0]) strlcpy(c->server, CONFIG_PADDY_DEFAULT_SERVER, sizeof c->server);
}

/* Flash writes switch the cache off, which starves the display's refresh DMA and turns the panel blue for the length of the write
 * (esp_lcd_panel_dpi.c, found in the 2026-12-06 review). So every write happens with the backlight off, and only on a task whose
 * stack is in internal RAM (a task with its stack in PSRAM aborts on a flash write: paddy_api has one). */
static volatile int s_bl_pct = 100;
static volatile bool s_display_up;
void flash_dark(bool dark) {
    static int depth;
    if (!s_display_up) return;
    if (dark) {
        if (depth++ == 0) bsp_display_brightness_set(0);
    } else if (depth > 0 && --depth == 0) {
        bsp_display_brightness_set(s_bl_pct);
    }
}

/* Every flash write calls this first: a task with its stack in PSRAM aborts on a flash write (the cache is off), so a write from one is a bug and is caught at
 * once, in the first run, not on a rare path. tools/check_flash_writes.py keeps the list of files that may write at all. */
/* paddy_panic_amp_off (boot.c, in the panic handler): the I2S transmitter is stopped with one register write before the crash text prints; the amplifier itself is switched off at the start of the next boot. */
void paddy_flash_stack_check(const char *who) {
    int here;
    if (!esp_ptr_internal(&here)) {
        ESP_LOGE("flash", "%s: a flash write on a task whose stack is in PSRAM", who);
        abort();
    }
}

typedef struct { char key[16]; char val[120]; int ival; bool is_int; } cfgw_t;
static QueueHandle_t s_cfgq;

static void cfg_write_now(const cfgw_t *w) {
    paddy_flash_stack_check("cfg_write");
#ifdef CONFIG_PADDY_MEM_SOAK
    { int here; ESP_LOGI("memsoak", "cfg write %s: stack %p internal=%d", w->key, (void *)&here, (int)esp_ptr_internal(&here)); }
#endif
    nvs_handle_t h;
    if (nvs_open("paddy", NVS_READWRITE, &h) != ESP_OK) return;
    bool erase = !w->is_int && !w->val[0];
    if (erase && nvs_find_key(h, w->key, NULL) != ESP_OK) { nvs_close(h); return; } /* nothing to erase: no flash write, no blink */
    flash_dark(true);
    if (w->is_int) nvs_set_i32(h, w->key, w->ival);
    else if (erase) nvs_erase_key(h, w->key);
    else nvs_set_str(h, w->key, w->val);
    nvs_commit(h);
    nvs_close(h);
    vTaskDelay(pdMS_TO_TICKS(60)); /* let the last refresh settle before the light comes back */
    flash_dark(false);
}

static void cfg_task(void *arg) {
    (void)arg;
    cfgw_t w;
    for (;;)
        if (xQueueReceive(s_cfgq, &w, portMAX_DELAY) == pdTRUE) cfg_write_now(&w);
}

void cfg_writer_start(void) {
    if (s_cfgq) return;
    s_cfgq = xQueueCreate(8, sizeof(cfgw_t));
    if (!s_cfgq || xTaskCreate(cfg_task, "cfg_write", 4096, NULL, 2, NULL) != pdPASS) s_cfgq = NULL;
}

void cfg_save_str(const char *key, const char *val) {
    cfgw_t w = {0};
    strlcpy(w.key, key, sizeof w.key);
    if (val) strlcpy(w.val, val, sizeof w.val);
    if (s_cfgq && xQueueSend(s_cfgq, &w, pdMS_TO_TICKS(200)) == pdTRUE) return;
    cfg_write_now(&w);
}

void cfg_save_int(const char *key, int val) {
    cfgw_t w = {0};
    strlcpy(w.key, key, sizeof w.key);
    w.is_int = true;
    w.ival = val;
    if (s_cfgq && xQueueSend(s_cfgq, &w, pdMS_TO_TICKS(200)) == pdTRUE) return;
    cfg_write_now(&w);
}

/* ---- callbacks from the screens (they run inside the LVGL task, so they only queue work) ---- */

extern void mirror_prepare(void);

static void ui_cmd(const char *body, void *u) { (void)u; net_request_cmd(body); }
static void ui_login(const char *pin, void *u) { (void)u; net_request_login(pin); }
static void ui_camera(bool want, void *u) { (void)u; net_camera_want(want); camera_set_want(want); }
static void ui_pref(const char *k, int v, void *u) {
    (void)u;
    if (!strcmp(k, "sound")) sound_set_mode(v);
    else if (!strcmp(k, "volume")) sound_set_volume(v);
    else if (!strcmp(k, "quiet_on")) cfg.quiet_on = v;
    else if (!strcmp(k, "quiet_from")) cfg.quiet_from = v;
    else if (!strcmp(k, "quiet_to")) cfg.quiet_to = v;
    else if (!strcmp(k, "tz")) cfg.tz_min = v;
    else if (!strcmp(k, "presence")) { cfg.presence = v != 0; presence_configure(cfg.presence != 0, cfg.pres_level); }
    else if (!strcmp(k, "pres_lvl")) { cfg.pres_level = paddy_motion_level_clamp(v); presence_configure(cfg.presence != 0, cfg.pres_level); }
    if (!strncmp(k, "quiet", 5) || !strcmp(k, "tz")) sound_set_quiet(cfg.quiet_on != 0, cfg.quiet_from, cfg.quiet_to, cfg.tz_min);
    cfg_save_int(k, v);
}
static void ui_setup(const char *ssid, const char *pass, const char *server, void *u) { (void)u; net_apply_setup(ssid, pass, server); }
static void ui_signout(void *u) { (void)u; net_request_signout(); }
static int64_t ui_now(void *u) { (void)u; return net_server_now(); }
static void ui_sound(int tone, void *u) { (void)u; sound_play(tone); }
static void ui_pair(int cmd, void *u) { (void)u; net_pair_command(cmd); }
static void ui_fetch(int what, void *u) {
    (void)u;
    if (what >= PADDY_API_SERVER && what < PADDY_API_LAST) api_request(what, "");
    else net_fetch(what);
}
static void ui_post(int what, const char *body, void *u) {
    (void)u;
    if (what >= PADDY_API_SERVER && what < PADDY_API_LAST) api_request(what, body);
    else net_post(what, body);
}
static void ui_backlight(int pct, void *u) { (void)u; s_bl_pct = pct; bsp_display_brightness_set(pct); } /* the idle screen dims it, a touch restores it */
static void ui_presence(int mode, void *u) { (void)u; presence_mode(mode); } /* the idle screen says when the front camera may look for someone */
static void ui_ambient(bool want, void *u) { (void)u; presence_ambient(want); } /* Theme: Auto wants the room's brightness from the front camera */

#ifdef CONFIG_PADDY_MEM_SOAK
/* Memory test (Kconfig PADDY_MEM_SOAK): free internal RAM on every screen, then 50 theme and screen cycles to look for a leak. */
static void soak_log(const char *what) {
    ESP_LOGI("memsoak", "%-12s internal %u largest %u psram %u", what, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}
static void soak_go(const char *s) {
    bsp_display_lock(0);
    paddy_ui_goto(s);
    bsp_display_unlock();
    vTaskDelay(pdMS_TO_TICKS(1500));
}
static void soak_task(void *arg) {
    static const char *const scr[] = {"home", "details", "camera", "controls", "filaments", "settings", "display", "network", "move", "history", "maint",
        "notices", "activity", "sounds", "photos", "library", "queue", "objects", "timelapse", "costs", "devices", "people", "find", "wifi", "printers",
        "printer", "presence", "prestest", "tips", "auto", "health", "about", "speed"};
    { /* safe-mode proof: the first soak boot crashes on purpose once (a null write, a real panic reset); the boot after it must say "safe mode" and show Pro */
        nvs_handle_t h;
        int32_t done = 0;
        if (nvs_open("paddy", NVS_READONLY, &h) == ESP_OK) { nvs_get_i32(h, "crashtest", &done); nvs_close(h); }
        if (!done) {
            cfg_save_int("crashtest", 1);
            vTaskDelay(pdMS_TO_TICKS(20000));
            ESP_LOGW("memsoak", "crash test: writing to address 0 now");
            *(volatile int *)0 = 1;
        } else {
            cfg_save_int("crashtest", 0);
            ESP_LOGW("memsoak", "crash test: this boot follows the deliberate crash (abnormal streak %d)", boot_abnormal_streak());
        }
    }
    vTaskDelay(pdMS_TO_TICKS(3000));
    soak_log("boot+3s");
    vTaskDelay(pdMS_TO_TICKS(37000));
    soak_log("boot+40s");
    for (unsigned i = 0; i < sizeof scr / sizeof scr[0]; i++) { soak_go(scr[i]); soak_log(scr[i]); }
    soak_go("home");
    soak_log("home again");
    /* every theme in both appearances, plus Auto, on Home (each theme's own Home layout is built), then a pref change in the middle (Units) */
    for (int t = 0; t < 7; t++) {
        bsp_display_lock(0);
        paddy_ui_set_style_pref(t < 2 ? 0 : t < 4 ? 1 : 2);
        paddy_ui_set_appearance_pref(t == 6 ? 2 : t % 2);
        bsp_display_unlock();
        soak_go("home");
        vTaskDelay(pdMS_TO_TICKS(2500));
        char w[24];
        snprintf(w, sizeof w, "theme %d", t);
        soak_log(w);
    }
    for (int n = 1; n <= 150; n++) {
        bsp_display_lock(0);
        paddy_ui_set_style_pref(n % 3);
        paddy_ui_set_appearance_pref(n % 3);
        bsp_display_unlock();
        soak_go("home");
        vTaskDelay(pdMS_TO_TICKS(500));
        soak_go(scr[(n * 7) % (sizeof scr / sizeof scr[0])]);
        soak_go("settings");
        if (n == 75) { bsp_display_lock(0); paddy_ui_set_units_pref(n & 1); bsp_display_unlock(); soak_log("pref change (units)"); }
        if (n % 25 == 0) { char w[24]; snprintf(w, sizeof w, "cycle %d", n); soak_log(w); }
    }
    soak_go("home");
    soak_log("after 150");
    vTaskDelete(NULL);
}
#endif

#ifdef CONFIG_PADDY_MEM_SOAK
#define IF_SOAK_ON || 1
#else
#define IF_SOAK_ON
#endif
void app_main(void) {
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }
    bsp_feature_enable(BSP_FEATURE_SPEAKER, false); /* the amplifier off at the very start of every boot: a restart after a crash must not leave it driving a dead I2S stream (a buzz or beep) */
    boot_early();
    cfg_load(&cfg);
    const int bad_streak = boot_abnormal_streak();
    int held_style = 0;
    const bool safe_mode = paddy_boot_safe_mode(bad_streak); /* the last restart was a crash, a watchdog or a brownout: Pro for this boot, the saved theme untouched */
    if (safe_mode) {
        ESP_LOGW(TAG, "safe mode: %d abnormal restart(s) in a row; theme style %d is kept in memory only for this boot, Pro is shown", bad_streak, cfg.style);
        if (paddy_boot_reset_theme(bad_streak) && cfg.style != 0) { cfg_save_int("style", 0); ESP_LOGW(TAG, "3 failed starts in a row: the saved theme is back to Pro"); }
        held_style = cfg.style;
        cfg.style = 0;
    }
    camera_prepare(); /* before the display: it needs internal DMA memory */
    mirror_prepare(); /* the JPEG encoder for the screen picture, built before Wi-Fi, the camera and the screens use up the internal heap */
    presence_boot(cfg.presence != 0 IF_SOAK_ON, cfg.theme == 2, cfg.pres_level); /* the front camera, only when "Wake when someone is near" is on or Theme is Auto; after the two JPEG users above, before the display (LESSONS.md) */

    /* LVGL's draw and rotation buffers go in PSRAM. The board package's default puts them in internal DMA memory,
     * which the JPEG decoder and Wi-Fi also need; with all three there was not enough ("Not enough memory for LVGL
     * buffer (rotation buffer)") and the unit boot-looped. */
    bsp_display_cfg_t dcfg = {
        .lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG(),
        .buffer_size = BSP_LCD_H_RES * 120,
        .double_buffer = 1,
        .flags = {.buff_dma = false, .buff_spiram = true, .sw_rotate = true},
    };
    dcfg.lvgl_port_cfg.task_stack = 12288; /* the default 7168 overflowed when the first design's Home was built (Detailed): the restart loop of 2026-12-15 */
    lv_display_t *disp = bsp_display_start_with_config(&dcfg);
    if (!disp) {
        ESP_LOGE(TAG, "The display did not start. Check the Tab5 is the 5 inch model and power-cycle it.");
        return;
    }
    /* The panel is portrait (720x1280); Paddy is a landscape app. */
    bsp_display_rotate(disp, LV_DISPLAY_ROTATION_90);

    paddy_ui_cbs_t cb = {ui_cmd, ui_login, ui_camera, ui_pref, ui_setup, ui_signout, ui_now, ui_sound, ui_pair,
                         ui_fetch, ui_post, ui_backlight, ui_presence, ui_ambient, NULL};
    /* by field name: a positional list with fields missing is an error with the compiler that ESP-IDF 6.1 ships (-Wmissing-field-initializers) */
    paddy_ui_prefs_t pf = {.theme = cfg.theme, .style = cfg.style, .auto_last = cfg.auto_last, .anim = cfg.anim != 0, .tint = cfg.tint != 0, .sound = cfg.sound, .units = cfg.units,
                           .clock24 = cfg.clock24 != 0, .quiet_on = cfg.quiet_on != 0, .quiet_from = cfg.quiet_from, .quiet_to = cfg.quiet_to,
                           .idle_min = cfg.idle_min, .tz_min = cfg.tz_min, .volume = cfg.volume, .off_min = cfg.off_min, .dim = cfg.dim};
    pf.cam_home = cfg.cam_home != 0;
    pf.dim_cols = cfg.dim_cols != 0;
    pf.help = cfg.help;
    pf.tips = cfg.tips;
    pf.tipn = cfg.tipn;
    pf.presence = cfg.presence != 0;
    pf.pres_level = cfg.pres_level;
    pf.auto_bright = cfg.auto_bright != 0;
    pf.dark_from = cfg.dark_from;
    pf.dark_to = cfg.dark_to;
    bsp_display_lock(0);
    paddy_ui_init(&cb, &pf);
    if (safe_mode) {
        paddy_ui_set_safe_style(held_style);
        paddy_ui_notice(held_style ? "Started in safe mode after restarts. Settings > Display can try your theme again" : "Started in safe mode after restarts", false);
    }
    paddy_ui_set_presence_state(presence_ui_state()); /* hides the setting when the camera did not start */
    lv_refr_now(NULL); /* the first page is drawn before the light comes on: no grey flash of LVGL's default screen */
    bsp_display_unlock();
    bsp_display_backlight_on();
#ifdef CONFIG_PADDY_MEM_SOAK
    xTaskCreate(soak_task, "memsoak", 12288, NULL, 3, NULL);
#endif
   
    s_display_up = true;
    cfg_writer_start();
    presence_start(); /* the task; it stays idle until the setting is on and the idle screen is up */

    sound_start(cfg.sound);
    sound_set_volume(cfg.volume);
    sound_set_quiet(cfg.quiet_on != 0, cfg.quiet_from, cfg.quiet_to, cfg.tz_min);
    camera_start();
    api_start();
    net_start(&cfg);
    ota_boot();
    mirror_start();
    ESP_LOGI(TAG, "Paddy started, free heap %u, free PSRAM %u", (unsigned)esp_get_free_heap_size(),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}
