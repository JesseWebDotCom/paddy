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
- Printer error text. `print_error` shows as a hex code. HMS messages are not read or translated.
- Push notifications (finished, error) when no screen is open. Needs HTTPS and a push key.
- Reading the printer's own name. Today it is a setting (`PADDY_NAME`).
- **Server installer.** There is only a build-it-yourself `make dist` and a hand-copied systemd unit. Missing: tagged release binaries and a one-line install script that sets up the service and prints the PIN.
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

- **Shared lockout behind a proxy.** With `tailscale serve` or any reverse proxy, every client reaches Paddy from `127.0.0.1`, so five wrong PINs from anyone lock out everyone. Fix: read the client address from the proxy header when the request comes from a local proxy.
- **PIN only, 8 digits.** Fine for a home network. No two-factor, no per-screen role (view only versus control).
- **No audit log** of who paused or stopped a print.
- **Self-signed https** makes each browser show a warning once. No automatic trusted certificate.
- No Content-Security-Policy header. The app loads nothing from other sites, so the risk is low, but the header is cheap.

## 5. Quality and operations

- **No automated test for the browser app** (`web/app.js`). I check screens by hand with a script. Add a headless test that signs in and visits each screen at three sizes.
- **No fuzz test** for the MQTT and JSON parsing.
- **No health endpoint** (`/healthz`), no `--version`, no structured log.
- **No release.** No tagged binaries, no CHANGELOG, no CI. (This project has not been pushed to GitHub yet.)
- **No limit** on how many camera viewers or event streams one signed-in screen can open.
- **Accessibility.** No labels for screen readers on the icon buttons, no keyboard focus styles. It is built for touch.
- **Docs.** Screenshots come from the demo, not a real printer. No SECURITY.md, CONTRIBUTING or issue templates.

## 6. Fixed during this audit

- Pairing: a new screen can join by showing a code that a signed-in screen approves (no PIN typing).

- The Chamber tile showed a meaningless 0 degrees on the P1S. The server now sends what each model can show, and screens hide what it lacks.

## Suggested order

1. Get a real P1S session: record reports, check every command, fix the parser. Everything else depends on this.
2. Flash the Tab5 and fix what breaks.
3. Proxy-aware lockout, `/healthz`, `--version`, a first tagged release.
4. Printer error text from HMS, then push notifications.
5. File list and start print.
