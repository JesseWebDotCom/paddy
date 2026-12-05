/* One-shot update of the Tab5's ESP32-C6 Wi-Fi firmware over ESP-Hosted (see LESSONS.md, "C6 firmware"). */
#include <stdint.h>
#include <string.h>
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "eh_host_cp_ota.h"

extern const uint8_t c6_fw_start[] asm("_binary_network_adapter_esp32c6_bin_start");
extern const uint8_t c6_fw_end[] asm("_binary_network_adapter_esp32c6_bin_end");
static const char *TAG = "c6ota";

void c6_ota_run(void) {
    size_t total = (size_t)(c6_fw_end - c6_fw_start), off = 0;
    ESP_LOGW(TAG, "updating the C6 Wi-Fi firmware (%u bytes)", (unsigned)total);
    esp_err_t e = eh_host_cp_ota_begin();
    if (e != ESP_OK) { ESP_LOGE(TAG, "begin: %s", esp_err_to_name(e)); return; }
    while (off < total) {
        size_t n = total - off;
        if (n > 1400) n = 1400;
        e = eh_host_cp_ota_write(c6_fw_start + off, (uint32_t)n);
        if (e != ESP_OK) { ESP_LOGE(TAG, "write at %u: %s", (unsigned)off, esp_err_to_name(e)); return; }
        off += n;
        if ((off / 1400) % 100 == 0) ESP_LOGI(TAG, "%u of %u", (unsigned)off, (unsigned)total);
    }
    e = eh_host_cp_ota_end();
    if (e != ESP_OK) { ESP_LOGE(TAG, "end: %s", esp_err_to_name(e)); return; }
    e = eh_host_cp_ota_activate();
    ESP_LOGW(TAG, "activate: %s; restarting", esp_err_to_name(e));
    vTaskDelay(pdMS_TO_TICKS(1500));
    esp_restart();
}
