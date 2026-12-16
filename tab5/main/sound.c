/* The four tones (TAB5.md, Sounds) through the speaker. Synthesized, no audio files.
 * One task owns the speaker and a short queue feeds it, so a tap or an alert never blocks a screen
 * or the network task. The notes and the synthesis live in paddy_core, where the host tests cover them. */
#include "esp_heap_caps.h"
#include <stdlib.h>
#include <string.h>

#include "bsp/m5stack_tab5.h"
#include "esp_codec_dev.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "paddy_app.h"
#include "paddy_v7.h"

static const char *TAG = "sound";

#define RATE 16000
#define PEAK 20000                                        /* loudest sample of a normal tone; Tap is a third of it */
#define MAX_SAMPLES (RATE * 1000 / 1000)                  /* the longest tone (runout) is 900 ms */
#define TAIL_SAMPLES (RATE * 40 / 1000)                   /* silence after a tone so the last samples are played out */
#define IDLE_CLOSE_MS 3000                                /* close the speaker after this long without a tone */

static QueueHandle_t q;
static volatile int s_mode = PADDY_SOUND_ALERTS;
static int16_t *buf; /* 33 KB, in PSRAM: as a static array it took internal memory the SDIO link to the C6 needs (it asserted at boot) */
static volatile bool s_quiet_on;
static volatile int s_quiet_from = 22, s_quiet_to = 7, s_tz_min;

static volatile int s_volume = 2;
void sound_set_mode(int mode) { s_mode = paddy_sound_mode_clamp(mode); }
void sound_set_volume(int level) { s_volume = paddy_volume_clamp(level); }

void sound_set_quiet(bool on, int from_hour, int to_hour, int tz_min) {
    s_quiet_from = from_hour;
    s_quiet_to = to_hour;
    s_tz_min = tz_min;
    s_quiet_on = on;
}

/* Is the clock inside the quiet window? Unknown clock (no server answer yet) counts as not quiet. */
static bool quiet_now(void) {
    paddy_quiet_t qh = {s_quiet_on, s_quiet_from, s_quiet_to};
    return paddy_quiet_active(&qh, net_server_now(), s_tz_min);
}

void sound_play(int tone) {
    { /* after a crash, a watchdog or a brownout: no sound for 120 s, and no tone twice in this boot, so a restart loop cannot beep */
        static uint32_t played;
        const int streak = boot_abnormal_streak();
        if (!paddy_boot_sound_ok(streak, (uint32_t)(esp_timer_get_time() / 1000), played, tone)) return;
        if (streak >= 1 && tone >= 0 && tone < 32) played |= 1u << tone;
    }
    if (!q || !paddy_sound_allowed_quiet(s_mode, (paddy_tone_t)tone, quiet_now())) return;
    /* a tap that arrives while another tone is waiting is dropped, so a drumming finger cannot build a backlog */
    if (tone == PADDY_TONE_TAP && uxQueueMessagesWaiting(q) > 0) return;
    xQueueSend(q, &tone, 0);
}

static esp_codec_dev_handle_t spk; /* the codec device, created once */
static int s_open_err, s_write_err; /* the last result codes, sent to the server so a silent speaker can be read from there */
static bool s_reported;

/* Tells the server how the speaker started (once per boot, and again when it fails): GET /api/tab5/sound shows it. */
static void report(bool ok) {
    paddy_addr_t a;
    char token[80], url[260], auth[100], body[160];
    if (!net_snapshot(&a, token, sizeof token)) return;
    paddy_addr_url(&a, "/api/tab5/sound", url, sizeof url);
    snprintf(body, sizeof body, "{\"ok\":%s,\"open\":%d,\"write\":%d,\"vol\":%d,\"mode\":%d}", ok ? "true" : "false", s_open_err, s_write_err,
             55 + 15 * s_volume, s_mode);
    esp_http_client_config_t cfg = {.url = url, .timeout_ms = 4000, .buffer_size = 512, .buffer_size_tx = 512, .method = HTTP_METHOD_POST,
                                    .disable_auto_redirect = true};
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return;
    if (token[0]) {
        snprintf(auth, sizeof auth, "Bearer %s", token);
        esp_http_client_set_header(c, "Authorization", auth);
    }
    esp_http_client_set_header(c, "Content-Type", "application/json");
    esp_http_client_set_post_field(c, body, (int)strlen(body));
    esp_http_client_perform(c);
    esp_http_client_cleanup(c);
}

/* Opens the speaker for playing. false when it will not start. */
static bool speaker_open(void) {
    bsp_feature_enable(BSP_FEATURE_SPEAKER, true); /* the amplifier: every time, so a power-down in between cannot leave it off */
    if (!spk) spk = bsp_audio_codec_speaker_init();
    if (!spk) {
        ESP_LOGW(TAG, "The speaker did not start; no sound.");
        s_open_err = -1;
        if (!s_reported) { s_reported = true; report(false); }
        return false;
    }
    esp_codec_dev_sample_info_t fs = {.bits_per_sample = 16, .channel = 1, .sample_rate = RATE};
    s_open_err = esp_codec_dev_open(spk, &fs);
    if (s_open_err != ESP_CODEC_DEV_OK) {
        ESP_LOGW(TAG, "Could not open the speaker: %d.", s_open_err);
        if (!s_reported) { s_reported = true; report(false); }
        return false;
    }
    esp_codec_dev_set_out_mute(spk, false); /* some codecs open muted */
    int ov = 55 + 15 * s_volume; /* the codec's own output level: 70, 85 or 100, on top of the tone's loudness (the old fixed 50 was very quiet) */
    esp_codec_dev_set_out_vol(spk, ov);
    ESP_LOGI(TAG, "Speaker open, output volume %d.", ov);
    return true;
}

static void sound_task(void *arg) {
    (void)arg;
    bool is_open = false;
    for (;;) {
        int tone;
        if (xQueueReceive(q, &tone, is_open ? pdMS_TO_TICKS(IDLE_CLOSE_MS) : portMAX_DELAY) != pdTRUE) {
            esp_codec_dev_close(spk); /* idle: let the speaker rest */
            is_open = false;
            continue;
        }
        if (!paddy_sound_allowed(s_mode, (paddy_tone_t)tone)) continue; /* the setting changed while it waited */
        if (!is_open) {
            is_open = speaker_open();
            if (!is_open) {
                vTaskDelay(pdMS_TO_TICKS(2000)); /* do not retry a broken speaker on every tap */
                xQueueReset(q);
                continue;
            }
        }
        if (!buf) buf = heap_caps_malloc((MAX_SAMPLES + TAIL_SAMPLES) * sizeof buf[0], MALLOC_CAP_SPIRAM);
        if (!buf) continue;
        size_t n = paddy_tone_render((paddy_tone_t)tone, RATE, buf, MAX_SAMPLES, PEAK * paddy_volume_pct(s_volume) / 100);
        if (!n) continue;
        memset(buf + n, 0, TAIL_SAMPLES * sizeof buf[0]);
        s_write_err = esp_codec_dev_write(spk, buf, (int)((n + TAIL_SAMPLES) * sizeof buf[0]));
        if (s_write_err != ESP_CODEC_DEV_OK) ESP_LOGW(TAG, "The speaker write failed: %d.", s_write_err);
        if (!s_reported) { s_reported = true; report(s_write_err == ESP_CODEC_DEV_OK); } /* the first tone: how it went */
    }
}

void sound_start(int mode) {
    sound_set_mode(mode);
    if (q) return;
    q = xQueueCreate(4, sizeof(int));
    if (!q || xTaskCreate(sound_task, "paddy_sound", 4096, NULL, 3, NULL) != pdPASS) {
        ESP_LOGW(TAG, "Could not start the sound task; no sound.");
        q = NULL;
    }
}
