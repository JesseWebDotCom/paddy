# Tab5 lessons

Facts about the M5Stack Tab5 that cost time before. Most come from an earlier
project that ran on the same unit (it used ESPHome on ESP-IDF 5.5.4), and the
first flash of Paddy confirmed the rest. Read this before changing the display,
touch, Wi-Fi or audio code.

## This unit

- The chip is an ESP32-P4 **revision 1.3** (before 3.0). Builds for revision 3 crash at boot. Keep `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=y` and `CONFIG_ESP32P4_REV_MIN_1=y`. The CPU runs at 360 MHz, not 400.
- The board is a **V2 Tab5**: the display and the touch controller are one ST7123 part. The board package reports it as "board version 2 (LCD ST7123, Touch ST7123)". A V1 init sequence leaves the panel lit but blank.
- Touch is at I2C address 0x55, not the GT911. The touch-enable line (IO expander 0x43, pin 5) must be pulsed low for 20 ms and then high, with a 50 ms wait. Without that the chip answers on I2C and reports no touches.
- Flash is 16 MB. PSRAM is 32 MB in hex mode at 200 MHz.

## ESP-IDF version (found on the first flash, 2026-12-05)

- With **ESP-IDF 6.1.1** the firmware crashes in a loop right after the board package prints "Discovered board version 2". The fault is a store access fault inside `ledc_set_duty_with_hpoint` (`ledc_hal_clear_left_off_fade_param`), reached from the board package's backlight setup (`bsp_display_brightness_init`). That register write faults on revision 1.3 silicon.
- **ESP-IDF 5.5.4 crashes the same way.** The cause is not the ESP-IDF version. Every `ledc_set_duty()` on this chip clears LEDC "gamma curve" registers that do not exist on revision 1.x, and the store faults. The earlier project (ESPHome) did not hit it because it never called that path.
- **Fix:** `tab5/bsp_override/m5stack_tab5` is a copy of the board package whose backlight uses MCPWM instead of LEDC (see `bsp_override/PATCH.md`). With it the unit boots on both ESP-IDF 5.5.4 and 6.1.1: the display, touch controller (720x1280, 10 touches) and backlight come up and Paddy starts. Verified on the real Tab5 on 2026-12-05.
- The camera's clock also uses LEDC. Paddy does not use the camera, so it is untouched. If you add it, use another timer.

## Display and LVGL

- LVGL needs `byte_order: little_endian` style RGB565 output on this panel. Colors come out swapped otherwise.
- Do not change the screen rotation at run time. It corrupted the background. Start already rotated.
- Gradients band badly on the 16 bit path. The earlier project used small pre-dithered strips tiled at run time. Paddy uses a flat status color on the Tab5 for this reason and for speed.
- Bake only the glyphs you need into fonts. It keeps them small.
- Use `lv_anim` for motion, not per-frame callbacks. Many moving objects drop the frame rate, because everything under a moving object is redrawn. Layering gives depth without motion. No frame rate was ever measured on this unit. Measure before claiming one.
- LVGL's built-in swipe detection wanted a very long flick. The earlier project wrote its own: more than 55 px of sideways movement cancels a tap, and a swipe needs at least 120 px with the sideways distance at least twice the vertical.

## Memory and tasks

- A boot loop came from the `esp_timer` task stack landing in the 8 KB TCM. Raising `CONFIG_ESP_TIMER_TASK_STACK_SIZE` and `CONFIG_ESP_MAIN_TASK_STACK_SIZE` to 12288 fixed it (ESP-IDF issue 15996).
- A second TCP client scrambled the display when memory was tight. Keep large buffers in PSRAM and watch the heap.

## Internal memory is the scarce part (found on the real unit)

- Three things all want internal DMA-capable memory: LVGL's draw and rotation buffers (the board package puts them there by default), the hardware JPEG decoder, and Wi-Fi. With all three the unit boot-looped ("Not enough memory for LVGL buffer (rotation buffer)", or "no memory for jpeg decode rxlink").
- Fix, verified on the unit: LVGL's buffers go in PSRAM (`bsp_display_start_with_config` with `buff_spiram`, in `main/main.c`), and the JPEG decoder and its buffers are claimed first thing in `app_main` (`camera_prepare`), before the display. Do not raise `CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL`: it made this worse.

## Taps and swipes

- Without an LVGL input group a text box is never focused by touch, so the on-screen keyboard stays on the first box and no cursor shows. Paddy tells the keyboard which box was tapped and sets the focused state itself, with a blinking bar cursor (`focus_ta` in `paddy_ui.c`).
- The old project handled swipes itself because LVGL's gesture detection wanted a very long flick: more than 55 px of movement cancels a tap, and a swipe needs at least 120 px, mostly sideways, and must start on the background, not on a control. Widget press events worked; a raw touch hook stopped firing once LVGL took the touch.

## Wi-Fi through the ESP32-C6

- The Tab5's Wi-Fi is the C6 over SDIO (ESP-Hosted). The IO expander pin that powers the C6 must be on. Set Wi-Fi power save to none.
- **Inbound TCP can stall on the ESP-Hosted SDIO bridge** (espressif/esp-hosted-mcu issue 184). The earlier project moved its camera frames to UDP and used short HTTP timeouts for pictures. Paddy reads a live event stream and the camera over TCP, so expect this problem and test long streams on the device.

## C6 Wi-Fi bring-up (solved 2026-12-05, verified on the real unit)

- **Cause:** this unit's ESP32-C6 shipped with old ESP-Hosted slave firmware (the host logged "coprocessor=0.0.0", "major version mismatch", and a version query said 1.4.1). Host 3.1.0 could not talk RPC to it, so `esp_wifi_init` timed out with ESP_FAIL. Later, with the link up, the old slave sent 2560 byte SDIO reads against a 1536 byte staging buffer ("exceeds staging target") and TCP stalled.
- **Fix:** `main/c6_ota.c` embeds the v3.1.0 image (`main/c6/`, from `esphome/esp-hosted-firmware`, sha256 in its README) and, when the C6 reports a major version below 3, sends it with `eh_host_cp_ota_begin/write/end/activate`, then restarts the host (the host resets the C6 at every boot, which applies the image). It takes about 15 s once. After it the log says `host=3.1.0 coprocessor=3.1.0 (match)` and "SDIO SW_AGGR negotiated". The `activate` call times out (the C6 reboots mid-reply); that is expected.
- Call `esp_hosted_connect_to_slave()` yourself after `esp_hosted_init()` and check it returns 0 before `esp_wifi_init`. `esp_hosted_get_coprocessor_fwversion()` works after that.
- **Kconfig trap:** the SDIO clock symbol is `CONFIG_ESP_HOSTED_HOST_SDIO_CLK_KHZ`. An unknown name in `sdkconfig.defaults` is ignored without a warning, and an existing `sdkconfig` keeps old values over new defaults: the earlier "20 MHz" experiments never ran at 20 MHz. Check the boot line `SDIO 4-bit <n> kHz`. 20 MHz is what was verified; 40 MHz is untested with the matching firmware.
- The 2.12.x host asserts on its SDIO buffer pool here, and 3.1.0 is what ESPHome pins too, so stay on 3.1.0.
- Verified: joined Wi-Fi, got an address, `/api/session` authed after pairing, `/api/events` status 200, stream held with no SDIO errors for 90 s, server shows the connection from the Tab5.

## Soak test of the full app (2026-12-05, real unit, demo server cycling 16 scenarios)

- **Internal memory is down to about 17 KB free** (largest block 15 KB) once the app, Wi-Fi and the C6 link are up. It is stable over minutes, but any new static buffer in internal RAM can break boot. Measure with the `net: heap:` log line (once a minute).
- A 33 KB tone buffer in `sound.c` was a static array in internal RAM. With it the C6 link asserted at boot (`sdio_tx_aggregate_iter ... sdio_tx_aggr_buf`, then "SDIO RX staging alloc failed (15872 bytes)") and the unit boot-looped. It is now allocated from PSRAM, and `CONFIG_EH_HOST_PORT_DMA_PREFER_SPIRAM=y` puts the SDIO transport buffers in PSRAM too (ESPHome does the same). Check `riscv32-esp-elf-nm -S --size-sort` for large `b` symbols before adding buffers.
- Once, about 12 s after boot, the task watchdog fired because the LVGL task held CPU 0 for over 5 s inside `lv_draw_sw_blend_image` (ARGB8888 premultiplied image blend, the mascot art). It did not repeat on the next boot. Big ARGB8888 images blended in software are slow here; prefer RGB565 with a separate alpha plane or smaller art.
- With the help buttons and mascot (HEAD e0cd16b) internal free memory read 12.5 KB (largest block 11 KB), down from 17 KB, and the app is 3.98 MB of 6 MB. Boot, Wi-Fi and a 5 minute soak with 16 scenarios were clean; PSRAM drifted down 230 KB in 5 minutes with the rate falling (130, 33, 36, 29 KB per minute). Touching `?`, swiping help cards and opening lessons could not be driven from serial, so that path is untested on the unit. Keep an eye on internal memory: below about 10 KB the C6 link can fail to allocate at boot.
- At 7b379d4 (QR, send-a-link, library) internal free fell to 7 KB. Big statics can go to PSRAM with `EXT_RAM_BSS_ATTR` (`CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY=y`): the feature state `FT` (23 KB), the event parser `sse` and the camera `chunk` are there now, and internal free is 25.7 KB (largest 24.6 KB). 3 minute soak with 5 scenarios was clean (no resets, no watchdog, PSRAM steady near 23.1 MB). App is 4.0 MB of 6 MB.
- `i2s_channel_disable ... has not been enabled yet` is logged at each tone close. Harmless noise so far.

## Software updates over Wi-Fi (2026-12-06, proven on the real unit)

- Flash has two 6 MB app slots (`ota_0`, `ota_1`) and an `otadata` partition; the app is about 4 MB. Changing the table needs one cable flash. NVS stays at the same place, so the Wi-Fi settings and the pairing survive it.
- Settings, Printer & server, "Tab5 software": Check for update, then Install. `main/ota.c` asks the server for `/api/firmware` (version, size, sha256), streams `/api/firmware/image` into the other slot while hashing, refuses a size or sha256 mismatch, then reboots into it. Only the paired server is contacted. The C6 update (`c6_ota.c`) is untouched.
- Rollback: `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`. A new image is "pending verify" and confirms itself after 30 s of running; any reset before that puts the old image back. Proven with a build that aborts 10 s after boot: it came back up on the old slot every time.
- The bootloader had 624 bytes to spare and rollback code needs more, so the bootloader log level is WARN (13% free now).
- The version is `PROJECT_VER`, the short git commit set by `dev-flash.sh` (`PADDY_FW_VERSION` overrides). `tools/publish-firmware.sh [data] [build]` copies the build and a manifest read from the image itself into `<data>/firmware/`; the server needs no restart for a new build, but a server built before this change has no `/api/firmware` route and answers 404.
- Update time: about 20 s to download 4 MB over the C6 link, 50 s from boot-check to restart.
- Test switches in Kconfig (all off): `PADDY_OTA_TEST_SERVER` (fetch from another host:port), `PADDY_OTA_TEST_AUTOUPDATE` (check and install 25 s after boot), `PADDY_OTA_TEST_CRASH`. Also: an existing `sdkconfig` keeps old values, so set the same symbols in it; esptool reset while a serial reader holds the port is flaky, so reset with an RTS toggle from the reader's own port.

## Front camera (Wake when someone is near, 2026-12-06, written from the sources, never run on a device)

- The Tab5's front camera is a MIPI-CSI sensor behind the board package's `bsp_camera_start` (SC2356 in M5Stack's words, listed as SC202CS by the package; the driver is `CONFIG_CAMERA_SC202CS`, off in an old `sdkconfig`). `main/presence.c` reads it through V4L2 on `/dev/video0`. Read the top of that file and the section in `TAB5.md` before changing it.
- The camera takes no JPEG engine: `esp_video` is built without its JPEG devices, and the frames are RGB565 from the ISP. The hardware JPEG decoder (`camera_prepare`) and encoder (`mirror_prepare`) are still created first in `app_main`. `presence_boot` goes after them and before the display, and only when the setting is on, so a Tab5 that never turns it on spends nothing.
- The camera needs internal memory that is only plentiful at start-up. `presence.c` measures it before and after and gives up (hides the setting) rather than starve Wi-Fi: `PADDY_PRESENCE_MIN_FREE_KB` and `PADDY_PRESENCE_MAX_USE_KB` are guesses. Check the `presence:` log lines on the first run and set them from real numbers.
- The board package's calls abort on error (`CONFIG_BSP_ERROR_CHECK=y`). Everything else in `presence.c` checks its own allocations and return codes, and a flash marker (`pres_try`, `pres_bad`) stops a camera that crashed once from crashing every boot.
- The compiler that ESP-IDF 6.1 ships rejects a positional struct initializer that leaves fields out (`-Werror=missing-field-initializers`). `main.c` fills `paddy_ui_prefs_t` by field name for that reason. A separate trap in the same checkout: `main/ota.c` includes `mbedtls/sha256.h`, which the mbedtls 4 in that IDF no longer ships publicly, so the whole firmware does not link there until `ota.c` uses the PSA hash calls or an older mbedtls.

- **Auto appearance reuses the camera (2026-12-06, also never run on a device).** `presence_boot(setting_on, ambient, level)` prepares the camera at boot when Theme is Auto even if "Wake when someone is near" is off, so a unit with Auto and presence off still spends the camera's internal memory. If boot memory gets tight, check that first. The thresholds are in `components/paddy_core/paddy_ambient.h`; read the `ambient: luma N` log lines. See `TAB5.md`, "Auto appearance".

## Audio

- The microphone and speaker share one I2S bus. Set the DAC output to LINE1 at boot and keep the speaker-enable line on.
- Use a deep speaker buffer (the earlier project used 2 seconds at 16 kHz). A small one underran and cut sound off.

## Pictures

- The P4 has a hardware JPEG decoder. Ask for RGB565 with BGR element order to match LVGL on this panel. A full-size frame can decode straight into the display buffer. A smaller frame needs a slow CPU upscale, so ask the server for the size you will show.

## Reusable from the old project (read-only copy at ~/Developer/github.com/loki-doki/firmware, mirrored on Gitea as github-mirrors/loki-doki)

That project was an ESPHome voice satellite with a clock dashboard, so it is not code to copy wholesale. These parts are plain LVGL or C++ and are worth porting:

- `tab5/weather_fx.h` (926 lines): animated background effects built only on `lv_anim`, with no per-frame callbacks. Rain, snow, lightning, drifting clouds, fog, twinkling stars, shooting stars, and small characters that cross the screen (balloon, kite, gulls, a banking airplane, a satellite, a UFO that abducts a cow, a comet, a blimp, a helicopter). Sprite art is in `tab5/spr/`. This is the best starting point for a cute idle screen.
- `tab5/tab5.yaml`: a native analog clock (a circular track and three hand lines), a stream-deck style button grid built from a descriptor the server sends, and swipe between "decks" (dashboard, controller, analog clock). Paddy's quick-action deck (light, pause, speed) could use the same idea.
- `components/st7123` (touch driver at I2C 0x55 with the enable-line pulse) and `components/hw_jpeg` (hardware JPEG decode into the display buffer, two output buffers, decode on core 0).
- Its weather data came from the old server. Paddy must not call an outside service for this, so a Paddy idle screen would show the clock and the characters without live weather.

## Internal RAM, measured and fixed (2026-12-15, real unit)

- **Cause:** `CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL` was 16384, so every `malloc` up to 16 KB (all LVGL objects, labels, font caches) took internal RAM. After the v7 screens the unit had **6.5 KB free** (largest block 4.6 KB) with the camera running, under the 20 KB floor and far under what Wake when someone is near and Auto theme need. Per-screen differences were small (about 1 to 3 KB), so the screens were never the problem: the baseline was.
- **Fix:** `CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=512` in `sdkconfig.defaults` (an existing `sdkconfig` keeps the old value: change it there too). Task stacks, Wi-Fi, DMA and the C6 link ask for internal memory by caps, so they keep it.
- **After:** **29.9 to 35 KB free** at boot plus 40 s on Home, 30.1 KB on every one of the 33 screens (lowest reading 29,899 bytes), largest block 25.6 to 28.7 KB. 50 cycles of theme switches plus screen visits ended within 0.2 KB of where they started (30,127 at cycle 10, 30,123 at cycle 50): no leak. PSRAM is flat after the first visit to each screen (Auto theme takes about 4 MB for the ambient frames, once).
- **Camera:** `presence: front camera ready` and `ambient: luma 36 (dark below 35, light above 60)` read every 13 s on the unit with Theme on Auto.
- **A real crash this exposed:** the presence task keeps its stack in PSRAM, and its crash-marker writes to NVS asserted (`spi_flash_disable_interrupts_caches_and_other_cpu ... stack_is_sane_cache_disabled`) the moment Auto was chosen while the app ran. The writes now run on a short internal-stack task (`nvs_write_internal` in `presence.c`). Any flash or NVS write from a task made with `xTaskCreateWithCaps(..., MALLOC_CAP_SPIRAM)` will do the same.
- **How to measure again:** set `CONFIG_PADDY_MEM_SOAK=y` (Kconfig, off by default) in the build's sdkconfig. After boot it logs `memsoak:` lines for every screen, then 50 theme and screen cycles, and forces the camera on. Capture the serial port and run `python3 tools/check_memory_config.py capture.txt` (fails under 25 KB on any screen or on a drift over 1 KB). `make test` runs the config half (the malloc threshold) because the sim cannot measure the real heap.
- Screens were already rebuilt from nothing on every visit (`rebuild_root` cleans the root), and there is one palette and one set of theme assets at a time, so the "keep only what the screen needs" swap was already how it works; the numbers above show no growth from it.
- **The front camera works; the crash was an NVS read on a PSRAM stack (2026-12-18).** Turning on "Wake when someone is near" rebooted the unit about 2 minutes later (a107805 on 12-15, a1c756a on 12-17). Serial log: `assert failed: spi_flash_disable_interrupts_caches_and_other_cpu ... esp_task_stack_is_sane_cache_disabled()` from `nvs_get_i32` in `guard_try`, called by the `paddy_pres` task (stack in PSRAM). NVS **reads** assert too, not only writes: every NVS call from that task now goes through a short internal-stack task (`nvs_read_marks`, `nvs_write_internal`). Checked on the unit: after a restart the camera starts (`front camera ready: 1280x720 RGB565`), streams and stops with the screen, no reboot in 200 s. Turning the setting on while the app runs still asks for a restart (not enough internal memory then, by design). `CONFIG_PADDY_PRESENCE_CAMERA` (default on) switches the camera off; `CONFIG_PADDY_PRESENCE_DIAG` ignores the crash marker for serial debugging.
