# Live test on a real printer (P1S) and the Tab5

Read-only steps come first. Do not send a command (light, pause, resume, stop, temperature, fan, speed, print) until every
read-only step has passed. Steps marked SAFE are fine while the printer is calibrating. Steps marked WAIT change the printer:
do them only when it is idle or printing something you can stop.

## What the server needs

| Item | Where to find it | Passed as |
|---|---|---|
| Printer IP | printer screen, Settings, WLAN | `PADDY_PRINTER_IP` or `-printer` |
| Serial number | printer screen, Settings, Device, or the label | `PADDY_SERIAL` or `-serial` |
| Access code | printer screen, Settings, WLAN (8 characters) | `PADDY_ACCESS_CODE` or `-code` (use the variable; a flag shows in `ps`) |
| Model | P1S | `PADDY_MODEL` (default P1S) |

Find the printer's address, serial number and access code on its own screen (see the Connect your printer page in the docs). Do not pass `-demo`: that flag swaps in the simulator.
The real path is MQTT over TLS to `<ip>:8883` (user `bblp`), files over FTPS to `<ip>:990`, and the camera on `<ip>:6000`.

Start the server (on the machine that will keep running it):

```
PADDY_PRINTER_IP=<ip> PADDY_SERIAL=<serial> PADDY_ACCESS_CODE=<code> PADDY_DATA=<folder> ./paddy -listen :8090
```

The first start prints the PIN. Each screen types it once.

## The Tab5

The Tab5 holds the Wi-Fi name, Wi-Fi password and server address (`host:port`) in its own storage, set on its setup screen
(first boot) or by the build defaults. It finds the server by the `_paddy._tcp` name when mDNS is on. The server address is the
machine running Paddy, never the printer.

## Read-only part (SAFE during calibration)

1. SAFE. Server log shows an MQTT connection to the printer and no "refused" or "auth" error. `GET /api/session` answers.
2. SAFE. `GET /api/state` (or the web app) shows the printer name, state (calibrating or idle), temperatures, light state, AMS slots.
   Values match the printer's own screen.
3. SAFE. Unplug nothing: confirm the screen reads "online". Wrong access code shows the offline-code card, a wrong IP shows offline.
4. SAFE. Tab5 boots, joins Wi-Fi, pairs with the PIN, shows the same state as step 2 within 10 s, and the stream stays up 5 minutes.
5. SAFE. Screen saver: leave the Tab5 untouched for the saver delay. It dims (about 12%), shows the moving clock, and one touch
   wakes it to full brightness. Shorten the delay to 2 minutes in Settings, Display, restore it afterwards.
6. SAFE. Camera: open the camera view; frames arrive (port 6000 allows one viewer; the printer's own screen may blank its camera).
7. SAFE. Alerts: the "Want alerts?" prompt closes itself at 60 s with the "Closes in N s" strip.
8. SAFE. Tones: open and close a sheet, press a button; no tone repeats, a wrong PIN plays only the sign-in tone.

Stop here if anything fails. Fix it before going on.

## Commands (WAIT until the read-only part passes and the printer is not calibrating)

9. Light: toggle the chamber light on, then off. The printer's light follows within 2 s and the Tab5 icon follows.
10. Temperatures, fan, speed: set a small safe change (fan to 50%), see it on the printer, set it back. No heat above the current value on an idle printer.
11. Pause and resume: only during a short real print. Pause, confirm the printer pauses, resume, confirm it continues.
12. Stop: hold-to-confirm only on a throwaway print. Never during calibration.
13. Done and failed alerts: finish one small print; the done card appears and the alert reaches ntfy or the webhook if set.

## Record

Write the date, the Paddy commit, the Tab5 firmware commit and which steps passed or failed in `data-scratch` or the issue
tracker, not in this file.
