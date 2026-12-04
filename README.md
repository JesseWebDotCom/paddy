# Paddy

A touch screen for your Bambu Lab printer. It runs on any phone, tablet or
wall screen, and it keeps working after printer firmware updates.

<p align="center"><img src="docs/img/home.jpg" width="520" alt="Paddy's home screen during a print: progress ring, time left, camera, temperatures and Pause and Stop buttons"> <img src="docs/img/phone.jpg" width="150" alt="The same screen on a phone held upright"></p>

Paddy for Bambu Lab printers is one small program (about 7 MB, no
dependencies). It talks to your printer over your home network and serves a
big, simple touch interface to any browser. The screen fits itself to the
device and turns with it. You can install it as an app from the browser.

Unofficial. Not affiliated with or endorsed by Bambu Lab.

## Try it in one minute

You don't need a printer. The demo pretends to be one.

```
git clone https://github.com/JesseWebDotCom/paddy
cd paddy
go run . --demo
```

Open http://localhost:8080.

## Connect your printer

1. On the printer, turn on **LAN Only Mode** and **Developer Mode**.
2. Find the printer's IP address, serial number and access code.
3. Start Paddy:

```
PADDY_PRINTER_IP=192.0.2.40 PADDY_SERIAL=01P00A000000000 \
PADDY_ACCESS_CODE=12345678 go run .
```

The full steps, with a Raspberry Pi, Docker and systemd setup, are in the
[documentation](https://jessewebdotcom.github.io/paddy/).

## What it does

- Live status: progress, time left, layer, temperatures, fans, speed, light and AMS filament.
- Controls: pause, resume, stop (hold to confirm), light, temperatures, fan and speed.
- Camera on P1 and A1 printers, shared so the printer sees one viewer.
- Dark, light and auto themes. Big buttons with spacing and confirmations to prevent misclicks.
- A real app: install it from the browser. Over https it also keeps the screen on.

## Status

Pre-1.0. It is tested against a simulated printer and a fake MQTT broker, not
yet against real hardware. The P1S is the first target. Other models are in the
table but untested. Starting prints and browsing files are not built yet.

## Build

```
make test    # vet and tests
make build   # one static binary
make dist    # Linux arm64, armv7, amd64 and macOS
```

## License

MIT. See [LICENSE](LICENSE).
