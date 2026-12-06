idf_component_register(
    SRCS "main.c" "net.c" "api.c" "camera.c" "pose.c" "sound.c" "c6_ota.c" "ota.c" "mirror.c" "boot.c" "presence.c"
    INCLUDE_DIRS "."
    EMBED_FILES "c6/network_adapter_esp32c6.bin"
    REQUIRES paddy_core paddy_ui
    PRIV_REQUIRES nvs_flash app_update mbedtls esp_wifi esp_netif esp_event esp_http_client esp_timer esp_driver_jpeg esp_lcd
                  espressif__m5stack_tab5 espressif__mdns espressif__esp_hosted espressif__esp_wifi_remote
                  espressif__esp_codec_dev espressif__esp_video lvgl__lvgl
)

# Save the crash address, task and stack words in RTC memory before ESP-IDF prints the panic (main/boot.c).
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_panic_handler")
