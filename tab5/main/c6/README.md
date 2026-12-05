# C6 Wi-Fi firmware

`network_adapter_esp32c6.bin` is the ESP-Hosted slave image for the Tab5's ESP32-C6, release v3.1.0 of
`esphome/esp-hosted-firmware` (Apache-2.0). SHA-256: `4ac31b47eb3bf7e239e657173dcb317433a2cc7799a4ec518aeda9856d06d614`.
`c6_ota.c` sends it to the C6 on first boot when the C6 reports a major version below 3. Keep it in step with the
`esp_hosted` version pinned in `main/idf_component.yml`.
