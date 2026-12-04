# Paddy

A touch screen for Bambu Lab printers. One small program (about 10 MB, no
dependencies) that talks to your printer over your home network and serves a
big, simple touch interface to any screen: a phone, an old iPad, a wall
tablet, or an M5Stack Tab5.

Unofficial. Not affiliated with or endorsed by Bambu Lab.

## Try it with no printer

```
go build -o paddy .
./paddy --demo
```

Open http://localhost:8080.

## Connect your printer

On the printer, turn on LAN Only Mode and Developer Mode (Settings, WLAN).
This keeps Paddy working after firmware updates and nothing goes through the
cloud. Then:

```
PADDY_PRINTER_IP=192.0.2.40 PADDY_SERIAL=01P00A000000000 \
PADDY_ACCESS_CODE=12345678 ./paddy
```

Docker: `docker build -t paddy .` then run it with the same three variables
and `--network host`.

## What works

- Live status: progress, time left, layer, nozzle, bed, chamber, fans, speed, light, AMS filament.
- Controls: pause, resume, stop (hold to confirm), light, temperatures, fan, speed.
- Camera for P1 and A1 printers, shared so the printer only sees one viewer.
- Dark, light and auto themes; status colors; big targets with confirmations.

## Status

Built and tested against a simulated printer and a fake MQTT broker. Real
hardware testing starts on the P1S. Other models are listed but untested.
Starting prints and file browsing are not built yet.

## License

MIT.
