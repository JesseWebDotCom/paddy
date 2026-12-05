<p align="center"><img src="docs/img/mascot.png" width="220" alt="Paddy, a smiling touch screen with raised arms"></p>

# Paddy

A touch screen for your Bambu Lab printer. It runs on any phone, tablet or
wall screen, and it keeps working after printer firmware updates.

<p align="center"><img src="docs/img/home.jpg" width="520" alt="Paddy's home screen during a print: progress ring, time left, camera, temperatures and Pause and Stop buttons"> <img src="docs/img/phone.jpg" width="150" alt="The same screen on a phone held upright"></p>

Paddy for Bambu Lab printers is one small program (about 7 MB, no
dependencies). It talks to your printer over your home network and serves a
big, simple touch interface to any browser. The screen fits itself to the
device and turns with it. You can install it as an app from the browser.

Unofficial. Not affiliated with or endorsed by Bambu Lab.

## Two parts

- **Server:** one small program on a machine that stays on. It talks to the printer. Set it up once.
- **Screens (clients):** a phone, tablet or computer just opens the server's address in a web browser. The M5Stack Tab5 has no browser, so it runs its own app, installed from your browser over USB (see [Tab5 install](https://jessewebdotcom.github.io/paddy/tab5-install.html)). That app is a test build that has never run on a real Tab5.

## Try it in one minute

You don't need a printer. The demo pretends to be one.

```
git clone https://github.com/JesseWebDotCom/paddy
cd paddy
go run . --demo
```

Open http://localhost:8080.

## Look at every screen without a printer

`paddy --demo` runs a fake printer. While it runs, pick a state with one request:

```
curl -X POST 'http://localhost:8080/demo/scenario?name=runout'
```

Find and send: the demo serves a fake model site (`models.demo`) so the link downloader and the check can be tried offline. See `docs/design/find-and-fetch.md`.

Scenarios: idle, preparing, printing, paused, finished, failed, unknown-error, long-error, runout, lowfilament, ams-many, no-ams, door-open, plate-clear, queue-running, firmware-update, offline, offline-code. `--web-dir web` serves the web app from your folder so edits show on reload. The demo also fills the library, queue, photos, timelapses and history with examples. The Tab5 screens render the same way with `make -C tab5/sim` (PNGs land in `tab5/sim/shots`).

## Set up the server and connect your printer

1. On the printer, turn on **LAN Only Mode** and **Developer Mode**.
2. Find the printer's IP address, serial number and access code.
3. Start Paddy:

```
PADDY_PRINTER_IP=192.0.2.40 PADDY_SERIAL=01P00A000000000 \
PADDY_ACCESS_CODE=12345678 go run .
```

The first start prints a PIN. Each screen types it once to sign in.

Then open the server's address on any screen. The full steps for the server
(Raspberry Pi, Docker, systemd) and for each kind of screen are in the
[documentation](https://jessewebdotcom.github.io/paddy/).

## What it does

- Live status: progress, time left, layer, temperatures, fans, speed, light and AMS filament.
- Controls: pause, resume, stop (hold to confirm), light, temperatures, fan and speed.
- Camera on P1 and A1 printers, shared so the printer sees one viewer.
- Sign-in: a PIN, one key per screen, lockout after wrong tries, and a list where you remove a lost screen. Use `--https` or Tailscale. See [Security](https://jessewebdotcom.github.io/paddy/security.html).
- Guidance for people who have never used a 3D printer: the front page names the next step and checks the printer, filament, door and notices; a step bar walks a print from Pick to Clear; tips show only when something is new or wrong. Every screen and sheet has a **?** button in the same top right spot. It opens a short animated lesson about that screen: what it is, how to read each number or color, and what to do and when. 52 lessons, the same on the web app and the Tab5 (`help/lessons.json`). See [the design note](docs/design/guided-help.md).
- Dark, light and auto themes. Big buttons with spacing and confirmations to prevent misclicks.
- A real app: install it from the browser. Over https it also keeps the screen on.

## Status

Pre-1.0. The server is tested against a simulated printer and a fake MQTT broker, not yet against real hardware.
The Tab5 app builds, and its logic is tested on a computer against the real server, but it has never run on a real
Tab5 (nobody has flashed it). The server also announces itself on the network as `_paddy._tcp` so a Tab5 can find it.
The P1S is the first target. Other models are in the table but untested. 

## Build

```
make test    # vet and tests
make build   # one static binary
make dist    # Linux arm64, armv7, amd64 and macOS
make release # the same, with a version, checksums and the install script
```

The Tab5 app lives in `tab5/` (ESP-IDF 6.1, LVGL). `make -C tab5/tests` runs its unit tests, `bash tab5/tests/live.sh`
checks them against the real server, `make -C tab5/sim` draws every screen on the Mac, and
`IDF_PATH=... bash tab5/build.sh` builds the firmware and the browser installer files in `docs/firmware`.

## License

MIT. See [LICENSE](LICENSE).
