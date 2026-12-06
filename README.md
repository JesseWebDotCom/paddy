<p align="center"><img src="web/img/poses/ready@2x.png" width="200" alt="Paddy, a smiling touch screen with raised arms"></p>

<h3 align="center">A touch screen for your Bambu Lab printer.</h3>

<p align="center">Open source touch screen and web app for Bambu Lab printers. Runs on your own network. Nothing leaves home.</p>

<p align="center"><a href="https://jessewebdotcom.github.io/paddy/">Documentation</a> · <a href="https://jessewebdotcom.github.io/paddy/server.html">Install</a> · <a href="https://github.com/JesseWebDotCom/paddy/releases">Releases</a></p>

Unofficial. Not endorsed by Bambu Lab.

Paddy shows your printer's progress and controls on a phone, a tablet, a wall screen or an M5Stack Tab5. It is one small program that talks to your printer over your home network. Nothing leaves your network unless you turn on phone alerts, an alert web address or a Home Assistant broker, or paste a model link yourself.

<p align="center"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/img/web-printing-dark.png"><img src="docs/img/web-printing-light.png" width="720" alt="Paddy's front page during a print: progress ring, time left, plate picture, temperatures and Pause, Stop and Details buttons"></picture></p>

## Features

- **Live status:** progress, time left, layer, temperatures, fans, speed, light and AMS filament.
- **Controls:** pause, resume, stop (press and hold), light, temperatures, fan, speed, move and extrude.
- **Library:** keep sliced files, with the slicer's plate picture, print time and filament.
- **Start check:** each file is checked against your printer, nozzle and loaded filament before it starts.
- **Queue and schedule:** line up prints, ask "is the plate clear?" between them, or start one at a time you pick.
- **Skip objects:** drop one failed object and keep the rest of the plate printing.
- **Timelapse:** pictures at each layer, plus the videos the printer saves to its own SD card.
- **Camera:** live view on the printers that Paddy supports, shared so the printer sees one viewer.
- **Alerts:** done, failed, filament runout, low filament and offline, by ntfy, browser push or a web address.
- **Sign-in:** a PIN, one key per screen, a view-only PIN, and a list where you remove a lost screen.
- **Web app:** installs from the browser, fits phones, tablets and wall screens, light and dark.
- **Tab5 app:** a wall screen with most of the web app's features, updated over your Wi-Fi from your server.
- **Help built in:** the front page names the next step, and every screen has a **?** lesson.
- **Home Assistant:** the printer shows up through MQTT discovery.
- **Demo:** a fake printer with 20 named situations, so you can try every screen.

## Getting started

Linux or Raspberry Pi, about 5 minutes. The installer asks for your printer's IP address, serial number and access code:

```
curl -fsSL https://github.com/JesseWebDotCom/paddy/releases/latest/download/install.sh | sudo bash
```

Docker, after you copy `deploy/paddy.env.example` to `.env` and fill it in:

```
docker compose up -d
```

No printer yet? Run the demo and open http://localhost:8080:

```
go run . --demo
```

Proxmox, macOS, Windows and the Tab5 are in the [install docs](https://jessewebdotcom.github.io/paddy/server.html). The [connect your printer](https://jessewebdotcom.github.io/paddy/connect-printer.html) page shows where to find the three printer details.

## How it fits together

- **The server** runs on a machine that stays on, such as a Raspberry Pi, a NAS or a Proxmox container. It holds the one connection to your printer.
- **The screens** are a phone, tablet or computer browser, or the Tab5 app. They talk to the server, never to the printer.
- **Your data** (PIN, signed-in screens, library, queue, photos) stays in the server's data folder.

## Supported printers

The P1S is tested. The P1P, A1, A1 mini, X1 Carbon, X1E and H2D are in Paddy's table but untested, and the X1 and H2 cameras aren't supported yet. Tell us what works in an [issue](https://github.com/JesseWebDotCom/paddy/issues). See [Printers](https://jessewebdotcom.github.io/paddy/printers.html).

## Supported screens

The M5Stack Tab5 V2 is tested. Safari on iPhone and Mac is tested, and headless Chrome made the screenshots. The Tab5 V1, other ESP32-P4 boards, other browsers, installing as an app and wall tablets are untested, and other touch screens aren't supported. Tell us what works in an [issue](https://github.com/JesseWebDotCom/paddy/issues). See [Screens](https://jessewebdotcom.github.io/paddy/screens.html).

## Privacy

Paddy has no cloud account, no analytics and no update check. The web app loads nothing from other sites. The only calls that leave your home are the ones you turn on, and the [Security page](https://jessewebdotcom.github.io/paddy/security.html#privacy) lists each one.

## Status

Paddy is pre-1.0. It runs the author's printer every day, so it works, but expect a few rough edges. Starting prints is the newest part: watch the first layer of your first few prints. Tell us what you find.

## Documentation

- [User docs](https://jessewebdotcom.github.io/paddy/): install, connect, use and fix.
- [Develop](https://jessewebdotcom.github.io/paddy/develop.html): how it is built, `make test`, releases. See also [CONTRIBUTING.md](CONTRIBUTING.md).
- [API](https://jessewebdotcom.github.io/paddy/api.html): the web API behind every screen.
- [Issues](https://github.com/JesseWebDotCom/paddy/issues): bugs, questions and what works on your printer. Security problems go private: see [SECURITY.md](SECURITY.md).

## Build from source

```
make test     # vet, tests, the web and Tab5 parity check, the docs check
make build    # one static program
make release  # programs for Linux and macOS, install scripts and checksums
```

The Tab5 app is in [tab5/](tab5/README.md). You need Go 1.22 or newer.

## How it was built

AI helped build Paddy. All code is tested before a release.

<details>
<summary>Legal notice</summary>

Paddy is open-source software for personal, self-hosted, non-commercial use by you and your household. It is not affiliated with, endorsed by, or sponsored by Bambu Lab or any platform it can connect to. All product names and trademarks belong to their respective owners. You are responsible for complying with the terms and laws that apply to you and the services you access.

</details>

## License

MIT. See [LICENSE](LICENSE).
