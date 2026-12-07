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

- **Find something to print, send a link, will this work.** A Find screen shows QR codes for MakerWorld, Printables, Thingiverse and Thangs (the owner can change the list in Settings). Paste a direct file link (https, .3mf, .stl or .gcode) or send it from a phone at `/send`. Paddy downloads it with strict rules (no private addresses, size limit, file type checked) and never starts a print. Before Start, a check compares the file with this printer and filament; a blocker needs the owner to confirm. An STL is stored but cannot print until sliced. The Tab5 shows the QR codes and the check text; pasting a link is done on a phone. Notes: `docs/design/find-and-fetch.md`.
- **Print library, start a print, printer storage.** Upload a sliced `.gcode.3mf`, see its preview, time and filament, pick AMS slots, check, and start. Files go to the printer over FTPS, and the print starts with the printer's `project_file` command. Based on the public OpenBambuAPI notes. The AMS mapping rules are described unclearly there, so multi-color prints are the least certain part.
- **Queue and schedule.** Never starts a queued print by itself; asks if the plate is clear. A scheduled start needs the person to confirm the plate is clear, and can be set to finish by a time.
- **Skip objects** with a plate picture, and **filament and power cost** estimates.
- **Timelapse**, played back as Motion JPEG in the browser.
- **Web push alerts** and a **QR code** for the ntfy topic.
- **Home Assistant discovery** over MQTT.
- **Tab5:** see TAB5.md for what has been ported.

## Built in batch 5 (2026-12-05)

- **Guided help** on the web app and the Tab5: next-step guidance built into the front page (checks, step bar, Show me how, tips) and a **?** button on every screen and sheet, in the same top right spot, that opens a 3 to 6 card animated lesson about that screen (52 lessons, 202 cards, one source `help/lessons.json`). A screen with no lesson fails `go test ./help/` and `tools/parity.py`. 22 mocked guidance states and the ? on 34 Tab5 screens, sheets and states are tested. Checked in the browser (desktop and phone) and the Tab5 simulator, not on a real Tab5.

## Built in batch 5 (2026-12-05)

Checked against the mock printer (18 scenarios), browser runs at desktop, tablet and phone sizes, the Tab5 simulator and host tests. Nothing here has met a real printer or a real Tab5.

- **Every state has a screen.** Failed prints, door open, firmware update, runout with the printer's words, low filament naming the slot, the filament in use, offline. Done and Dismiss stay dismissed.
- **A tone for every event** (19, generated), a volume setting, and quiet hours that keep only the error tones.
- **Screen saver that cares about the screen:** a clock that roams, a dim level, then screen off after a delay, never while a print runs.
- **A chamber light button on the front page** of both screens.
- **The Tab5 caught up:** print library and start sheet with its check, queue and the plate-clear question, skip objects, timelapse list, costs, server info, signed-in screens, testing and removing people.
- **Recent use:** prints and hours in the last 7 and 30 days, on History.
- **Tests that look for trouble:** damaged input for every parser (plus fuzzers), a proof that Paddy never starts a print on its own, and a touch-size check (80 pixels) in the Tab5 simulator.

## Built in batch 6 (2026-12-06 and 2026-12-07)

Run against the demo printer, the Tab5 simulator and the author's printer and Tab5. Not run on other printers or other Tab5 units.

- **A new front page** on the Tab5 and the web app: four swipe pages (status, printer, print, camera) with page dots, one state word (PRINTING, WARMING UP, READY, DONE, FAILED, PAUSED, CHECK PRINT, PRINT FAILING), the time left with the printer's own Ready by, Pause, Hold to stop and More, a temperature sheet with material presets, and dark, light and auto themes. One shared style table and one shared touch-rules table (tap, swipe, hold) keep the two in step.
- **Instruction slots:** the door tip by filament, a ventilation tip for ABS, ASA, PC and PA, Do not touch inside, Wait for plate to cool, and the reach-in lines, with three bands (cool under 40 C, warm 40 to 45 C, hot over 45 C; a missing reading is hot).
- **Filament and stage from the printer:** the tip follows the active tray (then the job's file, then the job's temperatures), the printer's own print stage shows while it prepares, and a heat command is confirmed by the printer's echo.
- **Spool identity:** a short private id and a local record for each tagged spool, a New badge, and a "Spool changed" notice.
- **Region and units:** detected from the server's time zone, with Fahrenheit or Celsius, a 12 or 24 hour clock, date order and currency, and each can be overridden.
- **The clock screen** moves its block of text, starts after 1 to 30 minutes or never, and waits during a print.
- **AI Watch** (was Print watch): needs two agreeing looks for a warning and three for an error, sorts looks into print, safety, camera, light and unclear, ignores the toolhead's blur, and manages the chamber light. Any MaiPai Home or OpenAI-compatible server works, a server on another computer reaches MaiPai Home through a restricted tunnel, and an MCP server lets an AI agent look too.
- **Safety watch and Health:** a heat watchdog, a stalled-print check, printer fault codes in plain words, and a Health page of everyday checks.
- **Finish times** show the printer's own estimate; the learned correction is opt-in.
- **The plate picture ladder:** the file's picture, then the MakerWorld cover (a setting), then a drawing Paddy makes; a running print shows the printer's own plate picture.
- **Docs pictures from one command:** `make screenshots`.

## Not built, and why

- **Live 3D progress view.** Needs a G-code toolpath renderer.
- **Spoolman and a filament inventory.** Needs a decision about building one or connecting to Spoolman.
- **Multiple printers.** The server, state and screens assume one printer. A real change, best done on its own.
- **Downloading a timelapse as a video file.** Playback works; making an mp4 needs an encoder.
- **Reading files that are only on the printer.** Needs downloading and parsing them first.
- **Voice assistant, NFC badges.** Out of scope.

## Still to port to the Tab5

Plate preview pictures (PNG decoding), scheduling a queued print (a time picker), and timelapse playback (a Motion JPEG stream). See `parity.json` and `TAB5.md`.

## Next (needs a little more)

Web push is built (batch 4). What is left in this list needs a real phone and https to prove it.

- **Web push alerts.** Phone alerts with no extra app, using the PWA. Needs https, a push key, and testing on a real phone. The alert prompt, people and PINs already exist; this adds a third way to reach someone. A QR code for the ntfy topic would help too.

## Later (needs file transfer, a big build, or both)

- **Print library, queue, scheduling, start print, AMS mapping, plate thumbnails.** Needs FTPS file transfer and reading `.3mf` files.
- **Skip objects with a plate view,** and a layer-by-layer 3D progress view. Needs 3MF and G-code parsing.
- **Cost, filament grams and electricity estimates.** Needs file parsing and a smart plug.
- **Timelapse** and video recording. Needs an encoder.
- **Server-side slicing, MakerWorld.**
- **Self-learning finish times, finish-by scheduling.**

## Probably not

- **Voice assistant.** Belongs to MaiPai, not to a standalone printer screen.
- **NFC badge sign-in.** Needs hardware most screens do not have.
- **Wi-Fi setup of the printer.** The printer does that itself.
- **PIN at the printer.** The printer's own controls cannot be gated by Paddy.

## Limits to remember (P1S)

- Some printer firmware versions may limit third-party control. Which ones is not verified here; if Paddy can't connect, see the troubleshooting page.
- The factory P1S camera has a low frame rate.
- No chamber sensor and no door sensor. AI Watch is the only failure detection, and it uses the camera.
- The standard AMS does not dry filament.

## Ideas from the printer-screen lists, and what was left out

Built or already there: time-lapse, skip objects, AMS filament view and low-filament warning, maintenance reminders, queue, notifications (ntfy, web push, Home Assistant), usage totals (now with the last 7 and 30 days), cost, camera photos at the end of a print.

Left out, with the reason:

- **Multiple printers.** The server, the state and every screen assume one printer. A real change that deserves its own plan and its own tests.
- **Filament drying timers and per-spool usage tracking.** Paddy does not know which spool is in which slot over time, and the AMS only estimates what is left. A drying timer is a local clock with no printer behind it, so it adds nothing a phone timer does not.
- **Calibration and bed-level shortcuts.** The commands are not documented well enough to send without a printer to try them on.
- **Power-loss and recovery information.** The printer reports it in fields that were not captured.
- **Remote start from outside the home.** Possible through Tailscale (see Away from home); building anything more would put a print job on the open internet.
- **3D progress view, server-side slicing.** Heavy, and not testable without a real printer and files.

## Design backlog (2026-12-07), in order

1. **A friendly line on the idle page.** The mascot says one short line under READY, such as the printer's hours or a small milestone ("100 hours together"). Never longer than one line, never in the way of a warning.
2. **A printer picture with the temperatures on it.** Built (batch 6): page 2 shows the printer drawn with nozzle and bed chips marked cool, warm or hot, the light, and the speed.
3. **Print history and statistics on the Tab5.** The server already keeps history, totals and success rate (batch 1). The Tab5 gets a page with prints, success rate and print time for the last 7 and 30 days and for all time.
4. **Install from the browser.** A page on the project site that flashes the Tab5 from Chrome or Edge, using the same installer image as the release.
5. **A mount for the Tab5, last.** Paddy is tested with the community Tab5 wall mount on MakerWorld (<https://makerworld.com/en/models/2401222-m5stack-tab5-wall-mount>). The docs link to it with credit. A Paddy-specific printable mount comes after everything above.
