# Roadmap

Feature ideas from Jesse, a second list from ChatGPT, and common features of
printer touchscreens, sorted by what Paddy can do with what it has: a local
MQTT connection to the printer and a server that can store files.
Nothing in "Next" or later is verified on a real printer yet.

## Already built

Live status, progress, time left, layers, temperatures, fans, speed, light,
AMS spools and remaining filament, pause, resume, stop (hold), temperatures and
fan and speed controls, camera (P1 and A1), PIN sign-in and pairing, device
list, offline and error screens, sounds, themes, printer name, model-based
feature detection, install script, health check, branded server.

## Built in batch 1 (2026-12-05)

These needed only the MQTT connection and storage on the server. They pass tests and were run against the demo printer, not a real one.

1. **Print history and statistics.** Each print with name, time and result, plus lifetime hours, counts and success rate.
2. **Maintenance by usage.** Reminders based on print hours since each task was last done (carbon rods, lead screws, nozzle, build plate, carbon filter). The intervals are my starting guesses, not Bambu's numbers. Check them against Bambu's maintenance guide.
3. **Move and extruder controls.** Home, jog X, Y and Z, extrude and retract. Only when the printer is idle, and extrude only when the nozzle is hot.
4. **Alerts to your phone.** Send done, failed, runout, low filament and offline to an ntfy topic or any webhook. This is opt-in. A public ntfy server means the message leaves your home; run your own to keep it private.
5. **Idle screen and screen niceties.** Big clock and progress after a few minutes idle, Celsius or Fahrenheit, 12 or 24 hour time, quiet hours that mute non-critical tones.

## Built in batch 2 (2026-12-05)

- **Plain-language printer errors.** Bambu Lab's public English error text (2,400 messages) is built in, so a runout or stop shows a sentence and its code, and smaller notices show on a notice button. The table comes from `tools/mkhms.py`; nothing is downloaded at run time.
- **Alert prompt and people.** After a print starts, every screen asks "Want alerts?". People have a name and their own PIN, and reach you by ntfy or a web address. Settings, Alert people has Test, Add way and Remove.
- **Small animations.** Confetti burst on a finished print, a wobbling selected spool, a shaking error icon, a beating low-filament badge, a spinner on the current preparing step, and buttons that press in.

## Next (needs a little more)

- **Web push alerts.** Phone alerts with no extra app, using the PWA. Needs https, a push key, and testing on a real phone. The alert prompt, people and PINs already exist; this adds a third way to reach someone. A QR code for the ntfy topic would help too.
- **Milestone alerts.** First layer done, nearly done, a chosen layer.
- **Ready-to-remove countdown.** Estimate bed cool-down from live bed temperature.
- **View-only screens and idle re-lock** (a second, read-only role).
- **Command audit log.** Who paused or stopped, and when.
- **Stale-data indicator** and cached last status.
- **Screen cleaning mode** (touch off for 30 seconds).
- **Home Assistant** (MQTT discovery) and a documented REST API.
- **Snapshot on finish or failure,** saved on the server.
- **Spoolman and filament inventory** with low-filament warnings.
- **Multiple printers** on one server.

## Later (needs file transfer, a big build, or both)

- **Print library, queue, scheduling, start print, AMS mapping, plate thumbnails.** Needs FTPS file transfer and reading `.3mf` files.
- **Skip objects with a plate view,** and a layer-by-layer 3D progress view. Needs 3MF and G-code parsing.
- **Cost, filament grams and electricity estimates.** Needs file parsing and a smart plug.
- **Timelapse** and video recording. Needs an encoder.
- **Server-side slicing, MakerWorld.**
- **AI failure detection** from the camera. Heavy, and an ethical and privacy choice to make first.
- **Self-learning finish times, finish-by scheduling.**

## Probably not

- **Voice assistant.** Belongs to MaiPai, not to a standalone printer screen.
- **NFC badge sign-in.** Needs hardware most screens do not have.
- **Wi-Fi setup of the printer.** The printer does that itself.
- **PIN at the printer.** The printer's own controls cannot be gated by Paddy.

## Limits to remember (P1S)

- Recent firmware needs LAN Only and Developer Mode for third-party control.
- The factory P1S camera has a low frame rate.
- No native AI failure detection, no chamber sensor, no door sensor.
- The standard AMS does not dry filament.
