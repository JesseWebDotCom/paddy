# Overnight loop report, 2026-12-05

One unattended build, test and fix pass over the web app, the Tab5 app and the server, using a mock printer. No real printer, no real Tab5 Wi-Fi, no phone and no Home Assistant were available. Nothing was pushed and nothing was flashed. Commits are local.

## What works (checked)

| Area | How it was checked | Result |
|---|---|---|
| Server | `go vet ./...` and `go test ./...` (184 test cases), plus 25 s of fuzzing on each of 7 parsers (about 60 million inputs) | Pass, no panic |
| Tab5 logic | `make -C tab5/tests test`: 25,018 checks under AddressSanitizer and UBSan | Pass |
| Tab5 screens | `make -C tab5/sim`: draws every screen with the firmware's own `paddy_ui.c`, presses real buttons, 71 checks on what is sent and shown, plus a touch-size audit (1,088 pressable things, all 80 px or more except the Wi-Fi password Show button, which belongs to the Wi-Fi session) | Pass |
| Web screens | `tools/browser-checks.js` in the built-in browser: 22 screens in 15 mock states at 1280x720, then tablet and phone sizes | Layout problems found and fixed (below). Final desktop pass: 22 screens in 15 mock states, one collapsed button found and fixed (below); the only items left belong to the help and mascot work (see below). |
| Parity | `python3 tools/parity.py`: 25 features, 20 built on the Tab5, 3 planned, 2 never | In sync |
| Never starts a print | `internal/server/neverstart_test.go` | A finished print only raises the plate-clear question. A scheduler tick starts nothing unscheduled or late. |

`make test` passes (Go, parity, Tab5 host tests).

## Built

- **Mock printer.** 18 named states (idle, preparing, printing, paused, finished, failed, unknown-error, long-error, runout, lowfilament, ams-many, no-ams, door-open, plate-clear, queue-running, firmware-update, offline, offline-code), picked with `POST /demo/scenario?name=X` while `--demo` runs. The demo also seeds a library (with a multi-plate file, a two-color file and an unsliced file), a queue, photos, timelapses, activity, people and history. `--web-dir web` serves the web app from disk. State gained `door` and `firmwareNew`.
- **Screens that were missing or wrong.** A failed-print screen on both clients. **Done** and **Dismiss** stay dismissed until the next print (web reverted after the next report; the Tab5 never cleared it). Door-open chip, firmware row, the filament in use, the slot named on the low-filament screen, notices on the paused screen, pagers on every list (the library, queue, photos and others used to cut off the rest).
- **Light button** on the front page of both clients, in every home state, with state shown.
- **Tones.** 19 generated tones, one per event, same notes on both clients (compared note for note by a test), volume setting, mute, quiet hours keep only the error tones. Mock states run through the real mapping in Go (via Node), C and the browser.
- **Screen saver and burn-in care.** A clock that hops around the screen every 30 to 60 seconds with a fade, "Tap to wake", dim level (Low, Medium, High), then screen off after Never, 10, 30 or 60 minutes (default 30), never while a print runs or an alert waits. Wakes on runout, failure, door and the plate-clear question. A touch wakes without pressing anything. The Tab5 is an LCD, so the risk is image retention, not burn-in; the docs say so.
- **Offline wording.** "Can't connect" and "Trying the Paddy server again"; nothing about the server before the browser or the Tab5 has a connection of its own ("Connecting to Wi-Fi").
- **Tab5 caught up** on all eight planned features: print library with the start sheet and its check, queue and the plate-clear question (asked first), skip objects, timelapse list, costs and timelapse settings, printer and server info, approve and manage signed-in screens, send a test or remove a person. Requests run through a new `tab5/main/api.c` (net.c untouched).
- **Recent use** on History (last 7 and 30 days), on the server, web and Tab5.
- **Tests that look for trouble.** Damaged-input tests and fuzzers for 3MF, HMS codes, printer reports, MQTT packets, FTP listings, mDNS packets and the print check, plus damaged queue and library files.

## Real bugs found and fixed

1. Tab5: the keyboard cursor timer read freed memory after a redraw (AddressSanitizer on the simulator).
2. Tab5: Done never cleared the finished screen. Web: Done came back after the next printer report.
3. Both: a failed print showed "Ready" with no word on why.
4. Web: library grid and file sheet ran past the bottom; lists had no way to reach more than the first few items; phone and tablet fixes (tap size, the objects list vanished in portrait).
5. Tab5: details grid clipped its right column; several controls were under 80 px; the simulator crashed after the Wi-Fi setup shot.
6. Server: the demo printer cooled toward 0 degrees instead of room temperature; stale AMS slots lingered after a scenario change.
7. Events: milestone checks ran twice (harmless).
8. Web: the "N printer notices" button on the paused screen collapsed to 6 px tall and then pushed Resume and Cancel off the card (found by the last layout pass); fixed.

## Mocked

The printer and its reports, the printer's file store, the camera, the FTP upload, the AMS, the Tab5 (simulator), the speaker (tones are rendered and compared as numbers, never heard), the backlight (a callback is recorded), phone push and Home Assistant (existing fakes).

## Still unproven

- A real printer: the door field (`home_flag` bit 23) and the firmware fields (`upgrade_state.new_version_state`, `ota_new_version_number`) come from public notes. Starting a print, the check, the AMS mapping, skip objects and timelapse were never tried on a printer.
- A real Tab5: Wi-Fi, speaker loudness and clicks, backlight steps (0, 5, 12, 25, 100 percent), touch feel, frame rate, and the memory cost of the new screens (about 40 KB of static buffers in internal RAM; `LESSONS.md` says internal memory is scarce, so measure it).
- A phone receiving push, and Home Assistant.
- Firmware: `bash tab5/dev-flash.sh build` (ESP-IDF 5.5.4, build only, nothing flashed) now builds clean from the working tree. The app is 0x3c3d80 bytes (3.9 MB) in a 6 MB partition, 37 percent free. It grew from about 2.1 MB: the lessons, the mascot pictures and the new screens all count, and the split was not measured.

## For other sessions

- `tab5/main/net.c`: play `PADDY_TONE_SIGNIN` instead of `PADDY_TONE_ERROR` on a wrong PIN (about line 373). Until then a wrong PIN plays both.
- Fixed here: `tools/genhelp.py` wrote hyphenated C names (`HL_fix-nofiles`); it now writes valid ones, and the help test and `parity.py` expect them. `make -C tab5/sim` builds from the working tree.
- Help and mascot work, not mine: on the paused screen the guide line says "Put in a new spool, then tap Resume" even for an open door; the idle home "Ready" and a "Paddy" label are clipped by a few pixels; on the Tab5 PIN screen the **?** button sits under the keypad's top row.
- Uncommitted work by another session was left alone: `help/`, `docs/design/`, `brand/`, and their hunks in `web/app.js`, `paddy_ui.c`, `tools/genhelp.py`. I committed only my own hunks of the shared files.

## Left planned, with the reason

Plate preview pictures on the Tab5 (PNG decoding), scheduling a queued print on the Tab5 (a time picker), timelapse playback on the Tab5 (a Motion JPEG stream). Ideas not built (multiple printers, drying timers, calibration shortcuts and the rest) are explained in `ROADMAP.md`.

## Screenshots

Tab5 simulator, 112 PNGs in `tab5/sim/shots/` (git-ignored, regenerate with `make sim`). Reviewed by eye:

- States: `home-printing`, `home-paused`, `home-heating`, `home-idle`, `home-done`, `home-failed`, `alert-lowfilament`, `alert-runout`, `offline-server`, `offline-cant-connect`, `offline-code`, `offline-printer`, `light-off-printing`, `light-on-printing`, `light-on-idle`.
- Screens: `f-settings`, `f-server`, `f-costs`, `f-library`, `f-file`, `f-start-sheet`, `f-start-blocked`, `f-start-refused`, `f-printer-files`, `f-queue`, `f-plate-question`, `f-plate-refused`, `f-objects`, `f-objects-picked`, `f-objects-none`, `f-timelapse`, `f-devices`, `f-device-remove`, `f-people`, `f-people-pin`, `f-people-pin-wrong`, `details`, `controls`, `filaments`, `display`, `b-history`, `b-maint`, `b-notices`, `b-sounds-quiet-F-24h`.
- Saver: `saver-dim-first-spot`, `saver-dim-second-spot`, `saver-dim-printing`, `saver-off`.

Web, reviewed live in the built-in browser at 1280x720, 768x1024 and 375x812 (not saved as files except as listed below): every screen in the mock states. Saved copies are in `review/web/`: `idle-ready.jpg`, `failed-print.jpg`, `paused-door-with-notices.jpg`, `saver-dim.jpg`, `library.jpg`, `file-detail.jpg`, `settings.jpg`, `phone-filaments-8-slots.jpg`.

## How to repeat it

```
go build -o /tmp/paddy-auto . && /tmp/paddy-auto -demo -listen :8091 -data /tmp/paddy-auto-data -pin 123456 -web-dir web
make test          # Go, parity, Tab5 host tests
make sim           # Tab5 screens and button tests, PNGs in tab5/sim/shots
```

Then paste `tools/browser-checks.js` into the browser console and run `await Checks.layout()`, `Checks.saver()`, `Checks.light()` and `Checks.wording()`.
