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

## Built in batch 3 (2026-12-05)

Tested with unit tests and the demo printer, not a real printer.

- **Milestone alerts.** First layer done and nearly done, opt-in per person. **Plate cooled**: an alert and an on-screen estimate of when it is safe to take off.
- **View-only screens.** A second PIN, a per-screen switch, and approving a new screen as view only. The server refuses control calls from them.
- **Activity log.** Who paused, stopped or changed what, by screen name.
- **Photos.** A camera photo when a print finishes, fails or runs out, saved on the server (the last 60).
- **Learned finish times.** "Done at" is corrected by how long your own prints really take compared with the printer's estimate, after 3 prints.
- **Stale-data note, clean-screen mode, API page.**

## Built in batch 4 (2026-12-05)

Built and tested with unit tests and pretend printers (a fake printer file server, a fake broker, a fake camera). **None of this has run against a real printer, a real Home Assistant, a real phone or a real push service.**

- **Print library, start a print, printer storage.** Upload a sliced `.gcode.3mf`, see its preview, time and filament, pick AMS slots, check, and start. Files go to the printer over FTPS, and the print starts with the printer's `project_file` command. Based on the public OpenBambuAPI notes. The AMS mapping rules are described unclearly there, so multi-color prints are the least certain part.
- **Queue and schedule.** Never starts a queued print by itself; asks if the plate is clear. A scheduled start needs the person to confirm the plate is clear, and can be set to finish by a time.
- **Skip objects** with a plate picture, and **filament and power cost** estimates.
- **Timelapse**, played back as Motion JPEG in the browser.
- **Web push alerts** and a **QR code** for the ntfy topic.
- **Home Assistant discovery** over MQTT.
- **Tab5:** see TAB5.md for what has been ported.

## Built in batch 5 (2026-12-05)

- **Guided help** on the web app and the Tab5: a `?` button on every main screen, 10 lessons (53 cards) with moving pictures, a skippable first-run tour, and a Help list in settings. One source (`help/lessons.json`) for both clients. Checked in the browser and the Tab5 simulator, not on a real Tab5 or a real family yet.

## Not built, and why

- **Live 3D progress view.** Needs a G-code toolpath renderer.
- **Spoolman and a filament inventory.** Needs a decision about building one or connecting to Spoolman.
- **Multiple printers.** The server, state and screens assume one printer. A real change, best done on its own.
- **Downloading a timelapse as a video file.** Playback works; making an mp4 needs an encoder.
- **Reading files that are only on the printer.** Needs downloading and parsing them first.
- **AI failure detection.** Heavy, and a privacy decision to make first.
- **Voice assistant, NFC badges.** Out of scope.

## Still to port to the Tab5

Everything built since firmware 0.2.0. See `TAB5.md`.

## Next (needs a little more)

- **Web push alerts.** Phone alerts with no extra app, using the PWA. Needs https, a push key, and testing on a real phone. The alert prompt, people and PINs already exist; this adds a third way to reach someone. A QR code for the ntfy topic would help too.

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
