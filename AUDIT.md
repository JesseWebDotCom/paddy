# Audit, 2026-12-04

What is missing or risky, most important first. "Verified" means exercised for
real. Nothing here has run against a real printer or a real Tab5.

## 1. Unproven against real hardware (biggest risk)

- **Printer reports.** The parser is tested only on reports I wrote by hand. Record real P1S reports (`pushall`, a print, a pause, a runout, an error) and add them as test fixtures. Two field names are guesses: `nozzle_temp_packed` and `bed_temp_packed` (the P1S uses `nozzle_temper` and `bed_temper`; the packed form may only exist on newer models). Remove or confirm them.
- **Commands.** `ledctrl`, `print_speed`, pause, resume, stop and the fan and heater G-code are built from public descriptions and are not checked on a printer.
- **Camera.** The P1 and A1 camera login on port 6000 is written from memory and untested.
- **Tab5.** Never flashed. Wi-Fi, display, touch, JPEG decode, sound and frame rate are all unknown.
- **PWA.** The service worker would not register in the test browser. Install, offline shell and keep-awake are unverified.
- **systemd and Docker.** The unit file, `/var/lib/paddy` path and the Docker volume are written but not run.

## 2. Features not built

- Start a print, browse files (needs FTPS on port 990), skip objects.
- AMS load, unload and edit a spool.
- Push notifications (finished, error) when no screen is open. Needs HTTPS and a push key.
- Reading the printer's own name. Today it is a setting (`PADDY_NAME`).
- **Tab5 pairing in firmware.** The server supports pairing (added after the audit); the Tab5 app still uses the PIN pad.
- A setup screen. All settings are environment variables or flags.
- Change the PIN from a screen. Today: delete the `pin` file.
- Print history and diagnostics.
- Fahrenheit. Temperatures are Celsius only.
- Two lights (H2D), dual nozzle, door sensor display, chamber heater control.

## 3. Sound

- **Web: added today.** Success (rising two notes), warning (two short beeps), error (falling two notes), and an optional soft tick on every button. Setting: Off, Alerts (default) or All taps. Browsers only allow sound after one tap on the page, so a wall display that reloads and is never touched stays silent until someone taps it.
- **Tab5: only the finished chime exists.** Warning, error and tap tones are specified in `TAB5.md` and not built.
- No quiet hours. A print that finishes at night will chime.

## 4. Security

- **PIN only, 8 digits.** Fine for a home network. No two-factor, no per-screen role (view only versus control).
- **No audit log** of who paused or stopped a print.
- **Self-signed https** makes each browser show a warning once. No automatic trusted certificate.

## 5. Quality and operations

- **No automated test for the browser app** (`web/app.js`). I check screens by hand with a script. Add a headless test that signs in and visits each screen at three sizes.
- **No fuzz test** for the MQTT and JSON parsing.
- **No structured log.**
- **No published release.** `make release` builds the files and checksums, but nothing is tagged or uploaded (this project has not been pushed to GitHub), and there is no CHANGELOG or CI.
- **Accessibility.** No labels for screen readers on the icon buttons, no keyboard focus styles. It is built for touch.
- **Docs.** Screenshots come from the demo, not a real printer. No SECURITY.md, CONTRIBUTING or issue templates.

## 6. Fixed during this audit

- Batch 4: print library, start print over FTPS, queue and schedule, skip objects, costs, timelapse, web push, QR code, Home Assistant discovery. All of it is untested on real hardware or real services. The largest risks are the print-start message and AMS mapping (printjob), and the FTPS data connection (ftps).
- Batch 3: milestone alerts, plate-cooled alert and estimate, view-only role and PIN, activity log, photo snapshots, learned finish times, clean-screen mode, stale-data note, API page. See ROADMAP.md for what is still not built and why.
- Batch 2: plain-language printer errors and notices (Bambu's own text), the alert prompt with people, PINs and ntfy or web-address alerts, a test button, and small animations. Tested with unit tests and the demo printer. The ntfy delivery to a real phone was not tried; one test message went to a random topic on the public ntfy.sh server.
- Batch 1 of the roadmap: print history and stats, usage-based maintenance, move and extrude controls, ntfy and webhook alerts, idle screen, Celsius or Fahrenheit, 12 or 24 hour clock, quiet hours. Tested with the demo printer only.
- Lockout is per person behind a local proxy (Tailscale), and a remote caller can't fake the header.
- `/healthz`, `--version`, a Content-Security-Policy and other security headers, and caps on open event streams (64) and camera viewers (8).
- `deploy/install.sh` (Linux, systemd) and `scripts/release.sh` (`make release`). Tested by installing into a staging folder, not on a real systemd machine.
- A branded server: start-up banner, a Printer and server screen, the logo on the sign-in screen, and the docs site styled like the app.

- Pairing: a new screen can join by showing a code that a signed-in screen approves (no PIN typing).

- The Chamber tile showed a meaningless 0 degrees on the P1S. The server now sends what each model can show, and screens hide what it lacks.

## Suggested order

1. Get a real P1S session: record reports, check every command, fix the parser. Everything else depends on this.
2. Flash the Tab5 and fix what breaks.
3. Proxy-aware lockout, `/healthz`, `--version`, a first tagged release.
4. Printer error text from HMS, then push notifications.
5. File list and start print.

## Overnight review, 2026-12-05

Run with a mock printer (the demo printer has 18 named states) and no real hardware. Mocked: the printer, its files, the camera, the Tab5 (the simulator draws it and presses its buttons), the phone push and Home Assistant. **Still unproven:** a real printer's reports and commands (door and firmware field names are from public notes), starting a print from Paddy, the Tab5 on its own Wi-Fi, speaker loudness and clicks, the backlight steps, a phone receiving a push, and Home Assistant.

Found and fixed this pass:

- Tab5: the keyboard cursor timer read freed memory after a redraw (found with AddressSanitizer).
- Tab5: **Done** never cleared the finished screen. Web: **Done** came back after the next report. Both now stay dismissed until the next print.
- Both screens showed "Ready" after a failed print, with no word on why. A Failed screen shows the printer's message and code.
- Web: the library grid and file sheet ran past the bottom of the screen; lists with more than a few items had no way to reach the rest (pagers added); phone and tablet fixes for tap size and the objects list.
- Tab5: the print details grid clipped the right column; several controls were under 80 pixels.
- `events.go` ran the first-layer, nearly-done and cooled checks twice (harmless, now once).

Open items for other sessions:

- `tab5/main/net.c`: play `PADDY_TONE_SIGNIN` instead of `PADDY_TONE_ERROR` for a wrong PIN.
- `tools/genhelp.py` writes C names with a hyphen for lesson ids such as `fix-nofiles` (`HL_fix-nofiles`), which does not compile in the firmware build.
- Firmware compile of `paddy_ui.c`, `api.c`, `camera.c` and `net.c` passed with ESP-IDF 5.5.4 before the help generator change; `main.c` was fixed but not recompiled after it.
