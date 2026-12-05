/* A short two-note chime through the speaker when a print finishes. Synthesized, no audio file. */
#include <math.h>
#include <stdlib.h>

#include "bsp/m5stack_tab5.h"
#include "esp_codec_dev.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "paddy_app.h"

static const char *TAG = "chime";
#define RATE 16000

static void chime_task(void *arg) {
    (void)arg;
    static esp_codec_dev_handle_t spk;
    if (!spk) {
        bsp_feature_enable(BSP_FEATURE_SPEAKER, true);
        spk = bsp_audio_codec_speaker_init();
    }
    if (!spk) {
        ESP_LOGW(TAG, "The speaker did not start; no chime.");
        vTaskDelete(NULL);
        return;
    }
    esp_codec_dev_sample_info_t fs = {.bits_per_sample = 16, .channel = 1, .sample_rate = RATE};
    if (esp_codec_dev_open(spk, &fs) != ESP_CODEC_DEV_OK) {
        ESP_LOGW(TAG, "Could not open the speaker.");
        vTaskDelete(NULL);
        return;
    }
    esp_codec_dev_set_out_vol(spk, CONFIG_PADDY_CHIME_VOLUME);
    const int note = RATE * 22 / 100; /* 0.22 s */
    int16_t *buf = malloc((size_t)note * 2 * sizeof(int16_t));
    if (buf) {
        const float f[2] = {880.0f, 1320.0f};
        for (int k = 0; k < 2; k++) {
            for (int i = 0; i < note; i++) {
                float env = 1.0f - (float)i / (float)note; /* simple decay, no click at the start */
                if (i < 80) env *= (float)i / 80.0f;
                buf[k * note + i] = (int16_t)(sinf(2.0f * 3.14159265f * f[k] * (float)i / RATE) * 12000.0f * env);
            }
        }
        esp_codec_dev_write(spk, buf, note * 2 * (int)sizeof(int16_t));
        free(buf);
    }
    vTaskDelay(pdMS_TO_TICKS(100));
    esp_codec_dev_close(spk);
    vTaskDelete(NULL);
}

void chime_play(void) { xTaskCreate(chime_task, "paddy_chime", 4096, NULL, 3, NULL); }
