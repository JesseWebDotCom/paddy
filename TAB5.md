# Tab5 client requirements

The M5Stack Tab5 has no web browser, so it needs its own app. The app now exists in
`tab5/` as a test build. This file stays the contract; the "What is built" section at the
end says which parts the build meets and which are untested on a real Tab5.

## What it talks to

Only the Paddy server (found by mDNS as `_paddy._tcp`, or typed in): `GET /api/events` (server-sent events, JSON state),
`POST /api/cmd`, `GET /api/camera` (MJPEG), and `POST /api/login` once, with
the PIN. Keep the returned token in flash and send it as
`Authorization: Bearer <token>` with the header `X-Paddy: 1` on POSTs.
See docs/user/security.md.

## Redesign v7 (2026-12-15): one layout, three looks

Approved mockup: `design/mockups/redesign-pro-v7.html`. Code: `tab5/components/paddy_core/paddy_v7.c` (themes and the state the front page names, host-tested in `tab5/tests/test_v7.c`) and `tab5/components/paddy_ui/paddy_v7ui.inc` (the screens).

- **Looks.** The `theme` preference is 0 Pro dark (default), 1 Pro light, 2 Auto (chooses between Pro dark and Pro light by the room or the clock), 3 Playful (cream and pink, round shapes, a face beside the title). Picked in Settings > Theme.
- **Shell.** A 124 px left rail (Home, Controls, Filament, Settings, Messages; light and camera at the bottom) and a 176 px right status column (Nozzle, Bed, Filament, Wi-Fi, Status; each cell opens its page). Home, Controls, Speed, Fans, Filament, Settings, Messages and "What happened" use it. Every other feature screen keeps its own full-width layout, reached from Settings.
- **Front page.** State title in the state's color with a pulsing dot, the printer picture, big buttons (116 px, 40 px text), and a bottom strip with the one number that matters now. The offline, pairing and PIN screens are unchanged (the offline contract above still holds).
- **States with no signal yet.** Cancelled, Finishing, printer firmware Updating and AI Watch Wrong color have screens and words but nothing in the printer report selects them (`paddy_v7_has_signal`).
- **Motion.** The dot pings (a 26 px area), the toolhead glides on the picture and the Loading bar slides; all three stop when Animations is off.
- **Look at it.** `make -C tab5/sim` then `tab5/sim/build/sim <dir> v7` writes every look and state.

## Offline screens (required)

The Tab5 is a wall screen that nobody is watching. It must never show a blank
or frozen screen. Show one full-screen message, in this order of priority, and
retry by itself with a short backoff (1 s, doubling to 30 s):

| When | Headline | Second line |
|---|---|---|
| The server cannot be reached (no events, connect fails) | Paddy is offline | Reconnecting... |
| The server answers with `problem: "code"` | Wrong access code | Update it on the Paddy server. |
| The server answers `online: false` | Printer offline | Last seen N min ago (from `lastSeen`) |
| The server answers 401 | Pair this screen | The 4-digit code, then "Approve it on a signed-in screen. Settings, Signed-in screens." "Use PIN instead" opens the PIN pad ("Enter your PIN"). |

Text rules: the headline is at least 64 px and the second line at least 40 px
on the 1280x720 panel. One headline and one line. No paragraphs: the longer
checklist lives in the docs.

While offline, drop the camera stream. When the connection returns, remove
the message without a reboot.

## Other requirements

- Same screens, spacing (88 px targets) and hold-to-stop as `web/app.js`.
- First boot: ask for Wi-Fi and the server address once (or find the server with mDNS), then sign in by pairing: show the 4-digit code from `POST /api/pair/request`, poll `GET /api/pair/poll`, and store the token. Offer the PIN pad as a second way. No typing of the PIN is needed on the Tab5. Then start Paddy by itself.
- Decode camera frames with the P4 hardware JPEG decoder.
- Four short tones through the speaker, the same as the web app (see "Sounds").

## Motion budget (required)

The Tab5 draws a 1280x720 panel. A full redraw is about 1.8 MB, so heavy
effects can make it feel slow. The web app's look is the guide, not a recipe.
Do not copy its CSS effects one for one. Measure frame rate on a real Tab5
before keeping any animation.

- **Static is the default.** Flat status tint behind each screen (blue, amber, red, green), drawn once per state change. No animated full-screen gradient. No blur.
- **Cheap motion only, in small areas:** the pulse ring around the progress ring, the blinking "Reconnecting" dots, the progress arc moving to a new value. Redraw only the changed rectangle.
- **No full-screen slide or fade** between screens. Switch screens at once.
- **An Animations switch** in Settings, Display (as in the web app). Off means every item above is static. It must still look finished.
- Target at least 30 frames per second while an animation runs. If it can't hold that, ship that animation off.
- The Tab5 must stay fully usable and good-looking with every animation off.

## What is built (runs on a real Tab5; parts are still untested on the device)

Hardware, from M5Stack's Tab5 documentation: ESP32-P4 (dual core RISC-V, 360 MHz, 16 MB flash, 32 MB
PSRAM), a 5 inch 1280x720 IPS panel on MIPI-DSI (ILI9881C with GT911 touch, or ST7123 and ST7121 with
built-in touch on later units; the Espressif board package detects which), Wi-Fi 6 through an ESP32-C6
on SDIO, a hardware JPEG decoder (ESP-IDF `esp_driver_jpeg`), and an ES8388 codec with a speaker.

Stack: ESP-IDF 5.5.4 with Espressif's `espressif/m5stack_tab5` board package, LVGL 9.6, ESP-Hosted and
`esp_wifi_remote` for Wi-Fi, and the `mdns` component. ESP-IDF was chosen over pioarduino because the
board package, the hardware JPEG decoder and ESP-Hosted are first-class there, and the toolchain built
for the P4 here without problems, so there was no reason to fall back.

Where the code lives:

- `tab5/components/paddy_core`: plain C, no hardware. SSE parser, state JSON mapping, the offline-screen
  choice, backoff (1 s doubling to 30 s), server address parsing, request bodies, the MJPEG splitter,
  the pairing state machine (idle, asking, waiting, approved, denied, expired, error) with its JSON
  parsing, the tone table and synthesis, and the rules that pick a tone from a change in the printer or the link.
  Since 0.3.0 also: printer messages, the session role, Celsius or Fahrenheit, the 12 or 24 hour clock and "Done at",
  quiet hours, the idle screen rules, the history, maintenance, activity, people and photo parsers, the Move
  and extrude rules, plate cooling, and the alert prompt as a state machine.
  Unit tests (430 checks): `make -C tab5/tests`. Against the real server: `bash tab5/tests/live.sh`.
- `tab5/components/paddy_ui`: every screen in LVGL (home, details, camera, controls, filaments,
  settings, display with Animations and the idle screen, sounds and units, printer and network, the pairing screens, PIN pad,
  first-boot setup, the four offline screens, confirm sheets, hold-to-stop). Since 0.3.0 also: Move and extrude, History,
  Maintenance, Printer notices, Activity, Photos, the alert prompt, the idle screen and Clean screen. The same file runs in `tab5/sim`,
  which draws each screen to a PNG on the Mac and presses a simulated finger for the wake-up touch.
- `tab5/main`: Wi-Fi, mDNS discovery, sign-in, the event stream, commands, the camera task (hardware
  decode into PSRAM, and the saved photos), sign-in by pairing (`net.c`), the four tones and quiet hours (`sound.c`), and settings in flash.
- `tab5/build.sh`: builds the firmware and writes the browser installer files to `docs/firmware`.

Contract check:

| Requirement | State |
|---|---|
| Offline screens, with the specified headlines and second lines | Done in code, drawn in the simulator. Headline 72 px, second line 44 px, with a compile-time check against 64 and 40. |
| Retry with backoff 1 s to 30 s, remove the message without a reboot | Done and unit tested. |
| Drop the camera stream while offline | Done in code, untested on the device. |
| Token in flash, Bearer header, `X-Paddy` on POSTs | Done in code. Login, 401 and the event stream are checked against the real server on a computer. |
| Sign in by pairing: code from `POST /api/pair/request`, poll every 2 s, token to flash, PIN pad as the second way | State machine and JSON parsing unit tested. The same machine drives a full approve, deny and collect-once round against the real server on a computer (`tests/live.sh`). The screens (code at 144 px, asking, denied, expired, error, approved, PIN pad) are drawn in the simulator. The Wi-Fi, HTTP and screen wiring in `net.c` is written and compiled, never run on a Tab5. |
| First boot asks for Wi-Fi and the server once | Done in code, drawn in the simulator. Compile-time defaults exist (`idf.py menuconfig`, Paddy). |
| Camera frames decoded by the P4 hardware decoder | Written, untested. The red and blue order and the speed are unknown until it runs on a Tab5. |
| Four tones (Success, Warning, Error, Tap) with the table's notes, and the Sounds setting (Off, Alerts, All taps) in Settings, Sounds and units | Tone table, synthesis, the Off/Alerts/All taps rule and the trigger rules are unit tested on a computer. The speaker task (`sound.c`) is written and compiled, never heard. Loudness, clicks and tap delay are unknown until it runs on a Tab5. |
| Static by default, small-area motion only, Animations switch, no full-screen fade or slide | Done in code. The switch turns every moving item static. |
| At least 30 frames per second while an animation runs | Not measured. No frame rate is claimed. The animations may need to ship off. |
| Everything added in 0.3.0 (the table in "Features added after the first build") | Drawn in the simulator and judged there; the logic has host tests; the parsers and the alert prompt run against the real server. Never run on a Tab5. |

Known gaps against `web/app.js`:

- Pairing: if the server cannot be reached while a code is showing, the screen ends on "Could not pair" with a Try again button instead of retrying by itself. A Wi-Fi drop while waiting for approval is seen only as failed polls (five in a row end the wait).
- The Success tone is now the table's two notes (659 Hz then 880 Hz). The first test build played 880 Hz and 1320 Hz.
- The Tab5 knows the server's clock only in UTC, so "Done at", the big clock and quiet hours need the UTC offset set once (Settings, Sounds and units, Time zone). Until then they show UTC.
- Theme is Dark or Light, no Auto. Icons are LVGL symbols, not the web app's drawn icons.
- Plain http only. An `https` server address is not supported.
- The home camera preview is scaled in software and the display rotation is done in software, so both
  need measuring. If they are slow, scale with the P4 PPA engine.
- Only P4 silicon older than rev 3.0 is built for (the Tab5 sold in 2025 is v1.x). Newer revisions need a second build.

## Sounds (required, shared with the web app)

Same four tones as the web app, so every screen sounds alike. Synthesize them;
no audio files. Notes are sine waves at these frequencies, with a 10 ms fade in
and a fast fade out.

| Tone | When | Notes (Hz, start ms, length ms) |
|---|---|---|
| Success | A print finishes. Wi-Fi or server comes back after an outage. | 659 at 0 for 160, then 880 at 140 for 300 |
| Warning | Low filament. Printer goes offline. Stop was held. | 587 at 0 for 140, then 587 at 220 for 140 |
| Error | Filament runout. Print failed. A command was refused. Wrong PIN. | 330 at 0 for 220, then 247 at 200 for 400 |
| Tap | Any button press, only when the setting is All taps | 1200 for 40 at low volume |

Setting (Settings, Sounds and units): Off, Alerts (default), All taps. Alerts means
Success, Warning and Error. Quiet hours (same page) let only the Error tone through
inside the window. The finished chime in `main/chime.c` is the
Success tone. Warning, Error and Tap are built too (`main/sound.c`, with the notes and
synthesis in `paddy_core`): the tone plays on its own task, so a tap never blocks the screen. The
loudness (`PADDY_CHIME_VOLUME`, Paddy menu in `idf.py menuconfig`) is a guess until it is heard on a
Tab5. Each tone is rendered at 16 kHz with the 10 ms fade in and an exponential fade out over the
rest of the note, as the web app does; Tap is a third as loud.

## Features added to the web app after the first Tab5 build

These came in three batches. Version 0.3.0 has them, except the items listed
under "Not on the Tab5". The server routes are `GET /api/history`,
`POST /api/maintenance/done`, the `home`, `move` and `extrude` actions of
`POST /api/cmd`, `GET /api/people`, `POST /api/people/create`,
`POST /api/people/subscribe`, `POST /api/people/method`, `POST /api/alerts/dismiss`,
`GET /api/audit`, `GET /api/snapshots`, `GET /api/snapshots/get?name=` and
`GET /api/session` (which returns `role`). Moving is refused unless the printer
is idle, and extruding unless the nozzle is at least 170 degrees. The Tab5 shows
the server's message when it refuses (a short message at the bottom for 5 seconds).

| Feature | What the Tab5 does | State |
|---|---|---|
| Printer messages | The runout card shows `error` and `errorCode`; a "N notices" button on Home (and on the runout and low filament cards) opens Printer notices with each text and code. | Built, simulator |
| Move and extrude | X, Y, Z jog with 1, 10 or 50 mm, home (asks first), extrude and retract (never more than 50 mm). Disabled with "Wait until the printer is idle to move it." unless idle or done. Moving toward the bed (Z minus) asks first. | Built, simulator, rules host tested |
| History and Maintenance | Totals and the last four prints; five maintenance tasks with a bar, "Due now" or hours left, and Done (`POST /api/maintenance/done`). | Built, simulator, checked against the real server |
| Roles | `role` from `GET /api/session`, read at sign-in and once a minute, and set to view only when the server answers 403 "view only". A view-only screen shows a "View only" tag and dims every control button; alerts and sign-out still work, as on the server. | Built, simulator, checked against the real server |
| Units, clock, quiet hours | Celsius or Fahrenheit, 12 or 24 hour clock, quiet hours (only the Error tone inside the window), and a UTC offset. All kept in flash and set in Settings. | Built, host tested |
| Idle screen | After 0, 2, 5 or 10 minutes untouched (default 5, as the web app) the backlight dims to 12 percent and a big clock with progress shows. The first touch only wakes it. It never starts on the camera, a sheet, a sign-in or offline screen, and a runout or low filament alert wakes it. | Built, simulator (wake-up touch tried with a simulated finger) |
| Plate cooling and Done at | "Plate cooling: about N min until it is safe to take off" (the web app's fit), "The plate is cool. Ready to take off." and "Done at 7:05 PM", scaled by `ratio` only when `samples` is 3 or more. | Built, host tested |
| Alert prompt | When `askAlerts` is true and `printId` is under 10 minutes old: "Want alerts about this print?", pick a person, type that person's PIN on a keypad, subscribe. A wrong PIN (403) shows "That PIN is not right." "Someone new": name on the LVGL on-screen keyboard, a PIN, ntfy app or Later, then signed up for the print. A person with no phone method is offered ntfy. | Built, host tested, run end to end against the real server |
| Activity | The newest five entries of `GET /api/audit`. | Built, simulator, checked against the real server |
| Clean screen | Touch is off for 30 seconds with a countdown. | Built, simulator |
| Photos | The six newest photos of `GET /api/snapshots`; a tap fetches the JPEG, decodes it with the hardware decoder into its own PSRAM buffer and shows it full screen; a tap closes it. | List built and checked against the real server; the download and hardware decode are written and never run |

Motion budget: nothing new moves except small things. The confetti burst, the shaking
error icon and the pressed-button scale were not built. The idle screen and Clean
screen are static.

### Not on the Tab5

- Alert people (adding a way, sending a test, removing a person) and Signed-in screens (approve, deny, roles): use the web app. The prompt covers alerts for the print that just started.
- The web address (webhook) alert method: the keyboard path only offers the ntfy app or Later.
- A sound for "The plate is cool".
- The photo grid shows text rows, not thumbnails, and the first six photos only.

## Guided help (built, checked in the simulator only)

The screens teach (design note: `docs/design/guided-help.md`). `paddy_guide.c` holds the rules (pure C, tested on the host with `make -C tab5/tests`), `paddy_guide_ui.c` draws them, and `paddy_help.c` draws the animated lesson cards. The words and rules are `help/lessons.json` and the mocked states are `help/states.json`, the same files the web app reads; `python3 tools/genhelp.py` makes the C tables and `go test ./help/` and `tools/parity.py` keep both clients in step.

- **Front page (idle):** a headline (Ready or Not ready yet), one sentence, one big button chosen from the real state (Pick something to print, Add a file to print, Load filament, How to start a print, What to check), and a row of check cards (printer, filament with type and slot, door if the model has a sensor, notices). A check that is not fine says so and opens a short card or the screen that fixes it.
- **Step bar:** Pick, Check, Start, Watch, Done, Remove, Clear, with one sentence on what to do and why. It shows while the print warms up and for the first layers (in place of the temperatures), on the done and failed screens, as a hint line on the file screen and in the plate-clear question. The library list has no room for it.
- **Show me how:** runout, low filament and printer offline carry a button that opens a one or two card lesson.
- **Empty library:** says what to do and gives three ways to add a file, each a short card.
- **Tips:** at most one, for 15 seconds, dismissible with a large button, never over a notice, a sheet or the help. A tip retires when dismissed, when a print starts or finishes (the ones that teach those), or after three showings. Saved in the settings keys `tips` and `tipn`.
- **The ? button:** the last button at the top right of every screen (front page, print, controls, filaments, library, file, queue, history, maintenance, activity, photos, timelapse, camera, people, settings, server, sign-in, done, failed, paused, runout, offline, can't connect), and in the corner of every sheet (stop, confirm, plate question, start check, alert prompt, photo). It opens the lesson for that screen (`SCREEN_NAMES` in `paddy_ui.c` is the screen-to-lesson key list; `tools/parity.py` fails when a screen has no lesson). Render all of them with `tab5/sim/buildH/sim /tmp/out qmark`: it checks that each `?` exists, is at least 80 px, collides with nothing and opens the right lesson.
- **First run and Help:** a skippable welcome tour (saved in `help`), and Settings, Help lists every lesson (the list scrolls).
- Rendering: `tab5/sim/buildH/sim /tmp/out guide` draws every guided state, `... help` draws every lesson card and runs the interaction checks.

## Added in the fourth batch

Not on the Tab5. Server routes: `GET /api/library` (and `/thumb`), `POST
/api/print/start`, `/api/print/check`, `GET/POST /api/queue*`, `GET
/api/print/objects`, `POST /api/print/skip`, `GET /api/timelapse*`,
`GET/POST /api/settings`. Port first: the queue prompt ("Print finished. Is the
plate clear? Start next?") because it is a question a wall screen is placed to
answer, then Skip objects, then the library. Starting a print is new and
untested on real printers; label it as such on the screen.

## Fifth batch (2026-12-05): checked against a mock printer

Everything here is checked in the simulator (`make -C tab5/sim`, which draws every screen with the same `paddy_ui.c` the firmware uses and presses the real buttons) and in the host tests (`make -C tab5/tests test`). None of it has run on a Tab5. The Wi-Fi session owns `net.c` and the flashing; this batch did not touch them.

**Screens.** Settings is now three columns and lists everything:

| Screen | What it does | Requests |
|---|---|---|
| Print | Files in the library (6 a page) and files on the printer. A file opens a sheet with plates, filament slots (matched by material, the same as the web app), options, cost, then Start print, Queue or delete. | `/api/library`, `/api/printer-files`, `/api/print/check`, `/api/print/start`, `/api/queue/add`, `/api/library/delete` |
| Start sheet | Calls the check first. Problems block the start. Warnings change the button to "Start anyway". The refusal text from the server shows in the sheet. | `/api/print/check`, `/api/print/start` |
| Queue | Waiting prints with Start and remove. | `/api/queue`, `/api/queue/start`, `/api/queue/remove` |
| Plate-clear question | Opens by itself when a print ends with files waiting. "Not yet" asks the server to stop asking. "Plate is clear, start it" starts the first waiting file. Nothing starts without that tap. | `/api/queue/dismiss`, `/api/queue/start` |
| Skip objects | The plate drawn from the file's object boxes, a list, and a confirm sheet. The last object cannot be skipped. | `/api/print/objects`, `/api/print/skip` |
| Timelapse | List and delete. Playback is planned. | `/api/timelapse`, `/api/timelapse/delete` |
| Costs | Filament and power price, watts, currency, record timelapses. | `/api/settings` |
| Printer & server | Printer name, status, firmware (with the new version when an update is waiting), signal, and the server's version, uptime, address, https and signed-in screens. | `/api/server` |
| Signed-in screens | Approve or refuse a screen that asked to join (full or view only), give or take control, remove or sign out. A new request sounds the question tone. | `/api/pair/pending`, `/api/pair/approve`, `/api/pair/deny`, `/api/devices`, `/api/devices/role` |
| Alert people | List, Add a person, and Send test or Remove after the person's own PIN. | `/api/people`, `/api/people/test`, `/api/people/remove` |

Requests for these screens go through `tab5/main/api.c`, a task of its own that uses the server address and token `net.c` keeps. `paddy_core` says which request is which (`paddy_api_route`) and parses each answer; the parsers have tests for damaged input.

Left planned, on purpose: plate preview pictures (PNG), scheduling a queued print (needs a time picker), and timelapse playback (a Motion JPEG stream). `parity.json` lists each with its reason.

**Front page.** A labeled **Light on / Light off** button sits on the home screen in every state. One tap toggles the chamber light and the fill shows whether it is on. A failed print has its own screen (the printer's words and code, "Dismiss"), and "Done" and "Dismiss" now stay dismissed until the next print (before, the Tab5 showed the finished screen again).

**Door and firmware.** `door` and `firmwareNew` are read from the state. On models with a door sensor an open door shows a chip on the front page and wakes the screen. An available firmware update shows in Printer & server and as a dot on the Settings row.

## Tones (one per event)

Every sound is generated, never a file. The table is in `web/tones.js` and `paddy_core.c`; the host test reads the web file and compares every note, so the two cannot drift. In quiet hours only the four marked "quiet" still play. Settings, Sounds & units has Off (mute), Alerts and All taps, and a Volume of Low, Mid or High.

| Tone | When | Plays in quiet hours |
|---|---|---|
| started | A print started | no |
| success | A print finished | no |
| failed | A print failed | yes |
| paused | A print paused with no error | no |
| runout | Filament ran out, or an error paused the print | yes |
| warn | Filament is running low | no |
| firstlayer | First layer done | no |
| nearly | Nearly done | no |
| cooled | The plate is cool enough to take off | no |
| offline / online | The printer went offline / came back | no |
| door | The door was opened (models with a sensor) | yes |
| ask | A question for you: is the plate clear, or a screen wants to join | no |
| pairok / pairno | This screen was approved / refused | no |
| signin | A wrong PIN | no |
| update | A newer printer firmware is available | no |
| error | A command was refused | yes |
| tap | A button press (All taps only) | no |

Tests: `internal/demo/tones_test.go` walks the mock printer through its scenarios and feeds each state to the web logic; `test_tone_walk` does the same on the Tab5 side. Open item: `net.c` still plays the old `error` tone on a wrong PIN; it should play `PADDY_TONE_SIGNIN` (one line, in the Wi-Fi session's file). Until then a wrong PIN plays both.

## Screen saver and burn-in care

The Tab5 panel is an IPS LCD, not an OLED. It cannot burn in for good, but it can keep a faint ghost (image retention) of something lit for hours. The cure is the same: never leave one picture lit.

1. **Full.** The normal screen.
2. **Dim saver**, after the saver delay (Off, 2, 5 or 10 minutes; default 5). The backlight drops to Low (5 percent), Medium (12 percent, the default) or High (25 percent). A clock hops to a new spot every 30 to 60 seconds (the hop takes about a second and fades), always fully on screen, going round the four corners so two hops in a row are far apart. Under it a dim line says "Tap to wake", and while a print runs the one-line status and progress bar show too. The progress color is dimmed.
3. **Off**, after the screen-off delay counted from the start of the saver (Never, 10, 30 or 60 minutes; default 30): the backlight goes out.

A touch wakes the screen and is used up by waking, so nothing underneath is pressed. While a print is running or an alert is waiting the screen stays on the dim saver and never goes black, though the clock still hops. A runout, a failed print, an open door and the plate-clear question wake it without a touch. The web app does the same with a black page and a released screen wake lock. The settings are in Settings, Display. Checks: `web/saver.js` and `paddy_core` give the same stage and the same clock spots (`internal/demo/saver_test.go`, `test_saver`), and the simulator runs full, dim and off in order, checks that the clock moves and stays on screen, and that a touch on a button under the saver sends nothing.

## Print tips (advice for the material, from Bambu Lab's own wiki pages)

**Status: built, run in the host tests and the simulator, compile checked with the ESP riscv gcc, firmware not built here, never seen on a Tab5.**

One data file, `help/materials.json` (read `help/materials.schema.md`: every fact has a Bambu Lab wiki source and a fetch date; what could not be verified is in each material's `unverified` list and never reaches a screen). `tools/genmaterials.py` makes `web/materials.js`, `components/paddy_core/paddy_materials.h` (the layered advice worked out once, 73 records, about 7.9 KB of flash), `tab5/tests/materials_all.txt` and the docs page `docs/user/materials.md`. The resolver (filament type words, CF/GF win over the base material, default then variant then printer model, the most demanding filament, the door advice from the bed temperature) is written four times: `tools/genmaterials.py` (the reference), `help/materials.go`, `web/tips.js` and `paddy_core.c` (`paddy_tip_*`). All four run `tab5/tests/materials.txt` (by hand) and `materials_all.txt` (every material, variant and model): `go test ./help`, `node tools/tips_check.js`, `make -C tab5/tests` (`tips_check.c`) and `python3 tools/genmaterials.py --check`. Change the rule in all four.

The setting is on the server (`printTips`, default on, and `tipsHidden`, material keys) and rides with every state event like the presence setting; the Tab5 reads it in `paddy_state_parse` (`has_tips`, `tips_on`, a bit mask `tips_hidden`). A server that sends nothing shows no tips. A change made on the screen is held for 4 s (`tips_apply_hold`). In `paddy_ui.c` and `paddy_features.inc`: the chip (`tip_chip_draw`, in the About row), the details sheet (`F_SHEET_TIP`), the start card (`f_tip_card`), the Filaments buttons (`fil_tip_buttons`) and the Menu, Print tips screen (`S_TIPS`). The Menu now has eight rows of 66 px.

## Wake when someone is near (the front camera as a motion sensor)

**Status: built and compile checked, never run on a Tab5.** The motion math, the saver rules, the settings screens and the server setting are host tested or run in the simulator. The camera driver code (`main/presence.c`) was written against the sources in `managed_components` and compiled with the IDF 6.1.1 toolchain, and has not seen a real sensor. Treat every number below that says "guess" as something to measure.

What the owner gets: a setting "Wake when someone is near", off by default, with the text "Uses the Tab5's front camera on the Tab5 only. Pictures are never saved or sent.", a Low, Medium or High sensitivity, and a "Test it" screen with a live motion bar (no picture is shown or kept). While the screen is off, dim or on the saver the front camera looks about twice a second. Small motion lifts a dark screen to a 15 percent glow, a touch or strong or sustained motion lights it fully, and with no motion for the "Screen saver after" time (5 minutes when that is Off) a glowing screen goes dark again. Printer events (finished, failed, runout, door, plate question) wake the screen as before.

**Where things are**

| Part | File | Notes |
|---|---|---|
| Motion math | `components/paddy_core/paddy_motion.c`, `.h` | Pure C. Downscale to 80 x 60 gray values (up to 4 x 4 samples per block, RGB565 or gray), a running background (a quarter of the way to each new frame), the median change over the picture taken off first (so a light switched on, a cloud or the sensor's exposure moving counts as nothing), a pixel threshold and a minimum area by sensitivity, 2-frame persistence, then small, strong (large area, or hits for 8 frames in a row, 4 s) or none. The screen rules are here too (`paddy_presence_act`, `paddy_presence_stage`). |
| Tests | `tests/test_motion.c` | Made-up pictures only: a still room, slow and one-sided light changes, flicker, a one-frame flash, a person-sized shape walking in and out, a hand wave at each sensitivity, noise, the downscaler at the camera's size and with a wide stride, and the screen rules. A mutation check (taking out the median fix, or the persistence) makes them fail. |
| Camera | `main/presence.c` | Owns the SC2356 (the Espressif board package lists the driver as SC202CS) through `bsp_camera_start` and V4L2 on `/dev/video0` (RGB565 at the sensor's default size, 2 mmap buffers, the camera runs at its own 30 frames a second and the task keeps one frame in 15). |
| Screens | `components/paddy_ui/paddy_ui.c` | The Settings row, `build_presence`, `build_prestest`, the saver hooks (`presence_sync`, `saver_follow`, `paddy_ui_motion`, `paddy_ui_set_presence_state`). |
| Setting | `internal/settings`, `internal/server` | `presence` and `presenceLevel` in `settings.json`, sent with every state. |

**The server is the source of truth.** The setting lives in `settings.json` on the server and rides with every state event (`presence`, `presenceLevel`). The Tab5 follows it and keeps a copy in flash (`presence`, `pres_lvl`) so the camera can be prepared at the next boot. A change made on the Tab5 is posted to `/api/settings`; the Tab5 ignores states for 4 seconds after its own change so an old state cannot undo it. A server older than this change sends no `presence`, so the Tab5 keeps its own value and says so on the page.

**The camera runs only while allowed.** The screens call `presence_mode` with OFF, WATCH (the idle screen is up and the setting is on) or TEST (the Test screen is open). OFF stops the stream (STREAMOFF); the sensor stays powered but idle. Strong motion wakes the screen with the same path a runout uses, so the camera is told OFF in that same call.

**Memory and init order (read `LESSONS.md` first).**

- Internal memory is the scarce part (about 25 KB free with everything up). So nothing is started, and no memory is taken, until the setting is on. (Theme: Auto is the second reason: see "Auto appearance" below.) At boot `presence_boot` runs only when the saved setting is on. It sits after `camera_prepare` (hardware JPEG decoder) and `mirror_prepare` (JPEG encoder), which already hold the JPEG engine, and before the display. `esp_video` is used without its JPEG devices (they are off in `sdkconfig`), so it never asks for the JPEG engine again. The camera path is RGB565 from the ISP, not JPEG.
- The camera driver's frame buffers are PSRAM (`esp_video` allocates them there for MIPI-CSI). The 80 x 60 picture, the motion state (about 10 KB) and the task stack (8 KB) are PSRAM too.
- Before it starts, `presence.c` checks that `PADDY_PRESENCE_MIN_FREE_KB` (default 96, a guess) of internal memory is free. After it starts, it checks the driver kept no more than `PADDY_PRESENCE_MAX_USE_KB` (default 64, a guess) and shuts the camera down again if it did. Both numbers are Kconfig options. They log `before the camera: internal free ...` and `front camera ready: ... internal memory used ...` so they can be tuned from one boot log.
- Turning the setting on while the app is running tries the same start from the presence task. If internal memory is too low then, the page says "Restart the Tab5 to start the camera." and the next boot starts it early.
- IDF's failure paths can panic (the mirror encoder taught us that). A flash marker `pres_try` is set before the camera starts and cleared when the camera has worked (and again around the first STREAMON until the first picture arrives). If a boot finds it still set, the camera is marked bad for this build (`pres_bad` holds the build's version), the setting is hidden, and nothing is retried until a different build is installed. Every failure also hides the setting and logs why. Nothing here calls `abort`, but `CONFIG_BSP_ERROR_CHECK=y` makes the board package's own I2C and expander calls abort on error, as they do for the display.
- Both the display and the camera take LDO channel 3 at 2500 mV (the MIPI PHY supply). IDF's `esp_ldo_acquire_channel` shares a fixed channel between users at the same voltage (read from the IDF source, not tried here).
- The sensor's XCLK is not generated by the chip on the Tab5 (`BSP_CAMERA_GPIO_XCLK` is NC) and `CAMERA_XCLK_USE_LEDC` defaults to off on the P4, so the broken LEDC path from `LESSONS.md` is not touched.

**Build notes.** `CONFIG_CAMERA_SC202CS=y` is in `sdkconfig.defaults`. An existing `sdkconfig` keeps its old value (`# CONFIG_CAMERA_SC202CS is not set`), so change it there too, or `presence.c` hides the setting with the log line "This build has no sensor driver for the front camera". Linked here (with a stub for `ota.c`, so the real image is a little bigger) the app is 4.24 MB against a 6 MB slot; we did not measure the size before this change.

**Not verified on a device (a first flash should check these):** that the sensor is found by the SC202CS driver; the sensor's default format and size (the code reads them and also accepts gray); the real internal memory the camera driver keeps, against the two guesses above; that the driver's frame buffers are in PSRAM; DQBUF behavior with the 2 second timeout; the picture the sensor gives with its fixed exposure (there is no auto exposure in this build: the ISP pipeline controller is off, so a dark or bright room may need a different sensitivity); how much PSRAM bandwidth and power the 30 frames a second cost while only 2 are used; the sensitivity numbers against a real person at a real distance; that the screen glow and wake read well in a dark room.

## Auto appearance (light and dark by the room, and the backlight)

**Status: built, run in the host tests and the simulator, compile checked with the ESP riscv gcc, firmware not built here, never run on a Tab5.** Every brightness threshold below is a guess made without ever reading a number from the real sensor.

What the owner gets: Display, Theme, Auto. On the Tab5 Auto now follows the room's brightness (the front camera as a light sensor), not only the clock. A button "Auto settings" appears in the Theme row when Auto is chosen and opens "Auto appearance": the **Auto brightness** switch (default on), the **Dark hours** (From, To; default 19:00 and 07:00; used when no camera works), a line saying whether the camera's readings are in use, and the privacy line "Uses the Tab5's front camera on the Tab5 only. Pictures are never saved or sent." The web app's Auto follows `prefers-color-scheme` (already so; the text now says it) and its Display screen shows the two Tab5 settings next to the presence cards.

| Part | File | Notes |
|---|---|---|
| Rules | `components/paddy_core/paddy_ambient.c`, `.h` | Pure C. Smoothing (the last 5 numbers, lowest and highest dropped), dark below `PADDY_AMB_DARK_BELOW` (35), light above `PADDY_AMB_LIGHT_ABOVE` (60), no second switch within 2 minutes, an empty window after each switch, the backlight map `PADDY_AMB_BR_MIN_PCT` (25) to 100 between luma `PADDY_AMB_BR_LUMA_LO` (15) and `_HI` (110) in steps of 5 with a 10 point hysteresis, a 90 s hold and 30 s between changes, the 10 minute stale rule (the module starts over), and the time-of-day fallback. **All the tunable numbers are `#define`s at the top of `paddy_ambient.h`**; each can be overridden with `-D` for a test build. |
| Tests | `tests/test_ambient.c` | Made-up sequences: lamp off and on, shadows, slow dusk and dawn, flicker, slow samples, camera missing, wrapping clock, the dark window (across midnight, edges, zones). Taking out the minimum interval, shrinking the window or lowering the readable minimum makes them fail. |
| Camera | `main/presence.c` | Every frame already judged for presence also gives the mean of its 80 x 60 values; about every `PADDY_AMB_SAMPLE_MS` (10 s) the mean of those goes to `paddy_ui_ambient`. With the camera not streaming (screen lit, or presence off) `ambient_slow_sample` takes one look every `PADDY_AMB_SLOW_MS` (45 s): start the stream, skip 3 pictures, average 2, stop. Only while `presence_ambient(true)` (Theme is Auto, the camera works, the screen is not off). Each number is logged as `ambient: luma N`: read those lines to tune the thresholds. |
| Screens | `components/paddy_ui/paddy_ui.c` | `auto_target`, `eff_theme` (the palette Auto has on screen, `G.auto_shown`), `full_pct`, `bl_set`, `bl_head_to` (a ramp of 2 percent every 50 ms), `ambient_sync`, `theme_follow` and `theme_fade_*` (a cover in the new page color fades in over 260 ms, the screens are rebuilt under it, it fades out over 380 ms; no fade while the saver or the update page is up), `bl_follow`, `paddy_ui_ambient`, `build_auto`. |
| Settings | `internal/settings`, `internal/server`, `web/app.js` | `autoBright` (default true), `darkFrom` (19), `darkTo` (7) in `settings.json`, sent with every state event (pointers, so false and an hour of 0 are sent). Hours outside 0..23, or the same hour twice, become 19 and 7. |

**What is kept where (the pattern, and why).** The presence setting is global on the server and every Tab5 follows it; the Theme choice (Light, Dark, Auto) has always been per screen (Tab5 flash `theme`, browser storage). Auto brightness and the dark hours follow the presence pattern: the server keeps them (`settings.json`), every state event carries them, the Tab5 follows them (not for 4 s after a change made on the Tab5, `amb_hold`) and keeps a copy in flash (`auto_br`, `dark_from`, `dark_to`) so a boot has them before the first state. The Theme choice stays per screen. A server older than this change sends none of the three: the Tab5 keeps its own and the page says so. There is no per-screen table on the server today, so none was added.

**The camera now has a second reason to run.** When Theme is Auto at boot, `presence_boot(setting_on, ambient, level)` prepares the camera even if "Wake when someone is near" is off (the camera needs internal memory that is only plentiful at start-up; same guards, same crash marker, same init order). Turning Auto on later asks for a prepare from the task (which may say "Restart the Tab5 to start the camera."). With the camera unavailable Auto uses the clock, and the Auto page says so. With presence on and the screen dim, the presence stream also gives the numbers. With Light or Dark the camera is never used for this.

**Feedback risk (not verified).** A bright screen lights the room the camera sees, so a flip to light could raise the reading. After each switch the window is emptied (three new numbers needed) and 2 minutes must pass, and the thresholds leave a band between them. Whether that is enough in a dark room with a white screen needs a night test on a unit.

**Not verified on a device:** every threshold and the luma scale of the sensor (it has a fixed exposure in this build: no auto exposure, so a dark room may read near zero and a lit one may clip); that the first 3 pictures after STREAMON are enough to skip; the 45 s look's power and the log noise (one `ambient:` line per sample); the fade on the real panel (a flat cover over 1280 x 720, no frame rate measured); the backlight ramp through the MCPWM backlight (`bsp_display_brightness_set` at 2 percent steps); that the camera prepared at boot for Auto fits the memory guards; the web app's behavior on a phone with a changing OS theme.

## Sizes against the Bambu Handy app

Measured on Jesse's Bambu Handy screenshots (1320 x 2868 px, 460 ppi). The Tab5 is 5 inch, 1280 x 720, 294 ppi, so the same physical size is 0.64 of a Bambu pixel. A wall screen is read from farther away, so aim at or above the equal-size column. The same table is in the browser view (Sizes vs Bambu).

| Text | Bambu cap px | Bambu font px | Same size on Tab5 | Ours before | Ours now |
|---|---|---|---|---|---|
| Screen title | 41 | 58 | 37 | 46 | 46 |
| Printer name | 46 | 65 | 42 | 30 | 38 |
| Big number (224°) | 63 | 89 | 57 | 64 | 64 |
| Card value (Standard) | 43 | 61 | 39 | 36 | 36 |
| Card label (Speed, Slot 1) | 38 | 54 | 34 | 26 to 30 | 30 to 32 |
| Row title (Filament Library) | 39 | 55 | 35 | 30 | 32 |
| Button label (Pause) | 36 | 51 | 33 | 34 | 34 |
| Second line (About 26min left) | 31 | 44 | 28 | 30 | 30 |
| Caption (Empty) | 25 | 35 | 23 | 26 | 26 |
| Tab label (Models) | 26 | 37 | 24 | 30 | 30 |

| Shape | Bambu px | Same size on Tab5 | Ours |
|---|---|---|---|
| Side margin | 48 | 31 | 44 |
| Gap between tiles | 37 | 24 | 14 to 28 |
| Tile height (Speed) | 210 | 134 | 120 to 140 |
| Corner radius | 45 | 29 | 28 |
| Tile inner padding | 38 | 24 | 24 |
| Skip / Pause / Stop height | 119 | 76 | 96 |
| Smallest tap target (44 pt) | 132 | 84 | 80 (sim rule) |
| Skip / Pause / Stop height | 119 | 76 | 96 |
| Smallest top bar button | 132 | 84 | 80 |

The tab bar is gone; the gear opens the Menu.

## Quiet restarts, instant controls, updates by themselves

- A dropped server stream shows "Can't connect" only after 10 s; a restart inside that time changes nothing on screen.
- The "alerts for this print?" question is asked once per print: not again after a reconnect, and the server no longer re-asks after its own restart for a print that is already under way.
- A tap on the light, speed, fan, a temperature target, Pause or Resume shows its result at once; the printer's report confirms it, and with no report in 4 s it is undone with a short message. The server asks the printer for a full report right after such a command.
- The server log prints `timing:` lines per control tap: published, printer report applied, pushed to a screen.
- The OTA download resumes from the last byte if the connection drops (up to about 80 s of retries) instead of failing.
- The Tab5 looks for a newer build a minute after it connects, then every 6 hours. When one is ready the front page shows "Update ready, tap to install" (when no door or notice chip is in that spot) and Me gets an orange dot.

## Front page: the plate picture, camera one tap away

While a print runs or heats, the front page shows the slicer's picture of the plate (the model in its filament colors) big on the right, with percent and layer over it. A file with no picture shows the printer with its heat pills. The round camera button on the picture opens the live camera. Display has "Show camera on home" (default off): when on, the front page shows the live camera there as before. With it off the Tab5 opens no camera stream while it sits on the front page.

## Visual rules (the reference look, light by default)

The home screen follows the reference picture Jesse chose (saved in data-scratch/reports/home-restore/reference.png).

- **Theme:** Light is the default (page #f5f6f9, cards #eceef2, one blue accent #0a7aff). Dark keeps the old dark palette with the green accent. Display, Theme: Light, Dark or Auto (Auto is light from 07:00 to 19:00 on the server's clock). All colors are tokens in `load_pal()`; never write a color into a screen.
- **Skeleton, the same for every state:** top bar (Wi-Fi icon, hairline, a dot and Online, the printer name small; at the right the spool dots, light, ? and gear, 80 px squares, quiet), then a thick ring with the percent (320 px), the print name (54 px, 44 when it takes two lines, wraps, never cut with dots), the time left (84 px), "Ready at 2:40 PM" (24 px), a pill with the state (Printing blue, Preparing blue, Paused amber), and the picture card on the right (the print; swipe sideways for the camera and the details; dots show the page). Then one rounded strip with three cells split by hairlines: nozzle, bed, chamber (the speed when the printer has no chamber sensor), a 22 px label over a 56 px number. Then three buttons, 96 px high, 24 px apart: Pause (accent, filled), Stop (quiet, a red square), Details (quiet, a chevron); Skip joins as a fourth only when the file has objects. No tab bar: the gear opens the Menu.
- **Text:** nothing under 24 px except the 22 px labels in the strip; sizes used on the home page: 22, 24, 28, 30, 36, 44, 54, 56, 84, 100.
- **Shapes:** cards 28 px radius, buttons 26, pills fully round, 12 px gaps inside a group, 24 px between groups.
- **Buttons:** one style function, `btn()` in paddy_ui.c (kinds primary, secondary, outlined, danger, icon); `btn_icon_text()` for an icon in its own color beside a dark label. A pressed button darkens and shrinks slightly.
- **Rule for new elements:** does it help someone waiting for the print? If not, put it on the Details page or leave it out. No tip bars float over a running print.

### Safety bar, heat colors and the strip

- **Safety bar** (full width under the picture row, an icon, a line in the state's color and a short explanation; never color alone): red "Hot inside / Keep door closed" while it prints, heats or is paused; red "Too hot to touch / Wait about N min" after a print ends (or a stop or failure) while the nozzle is 50 C or more or the bed 45 C or more (N from the observed cooling rate, rounded to 5, "about"); amber "Warm" when only the chamber is 40 C or more; green "Safe to touch / Door can be opened" when all are below. The limits are constants in `paddy_core.h` (`PADDY_SAFE_*`) with tests. The P1S has no door sensor, so "Door" is advice, worded "Door can be opened".
- **Heat colors** (`temp_color()`, tokens `heat` orange and `cool` blue): cold is neutral gray, heating is orange with an up arrow, at the target orange with a green check dot, cooling from hot is blue with a down arrow until it is safe to touch, then neutral.
- **About row** (replaces the old nozzle, bed and layer strip): the model's own name (when it differs from the print name), who made it, a one or two line description clamped at a whole word, and one line of facts with color swatches ("Red PLA  ·  42 g  ·  Plate 1  ·  300 layers"). It comes from the print's 3MF (`/api/print/info`: the library file, or once from the printer's storage). With no file or no description it is a slim row of facts only: the spool in use and the layers, never made-up text. Heat, speed and fans stay on the Details page (the nozzle and bed show there with their heat colors).
- **The middle** is ring, print name, one big line (the time left; "Finished" or "Failed" when it ended; the step while it heats) and one status pill. "Ready at" shows only while printing; "Take your print off" only when it is safe.
- **Buttons:** Pause (Resume), Stop, Details while it prints; Cancel and Details while it heats; Print again, Clear plate and Details when it has ended. Clear plate answers the end of the print and the plate question.

## Finished screen and Ready screen rules (from the first photos on the real unit)

- The pill ("Done", "Failed", "Printing") has its own row; the short line that goes with it ("Take your print off", the error, "Ready at" for a two-line name) sits beside it in the same row, never under it.
- A file name takes two lines at most and then ends in three dots.
- The picture card never shows the file name: with no picture it draws a quiet model-on-a-plate; the page dots are dim gray, the current one blue.
- The buttons end at y 680. The bottom 28 px belong to the "Closes in N s" bar; the sim fails if anything reaches into it.
- Ready: with nothing to fix, the printer drawing (bigger) and the words sit in the middle of the free space; the three buttons share one row at y 604.

## Print names
One rule (paddy_print_name in paddy_core.c, printName in web/app.js, examples in tab5/tests/names.txt, both tested): the 3MF title if there is one; else the file name without .gcode/.3mf and plate suffix, underscores and dashes as spaces, lower case capitalized. Printer jobs: auto_cali_for_user_param is Printer calibration; other calibration, leveling and vibration jobs are Calibration. Two lines at most, then dots.

One table of the printer's own jobs: help/jobnames.txt (server log, web and Tab5 read it; python3 tools/genjobnames.py makes web/jobnames.js and paddy_jobnames.h). A new internal-looking name that is not in it is logged once as 'unknown printer job name'; add it. make test fails if the web app or the Tab5 draws a raw job name.

## Round after the first real-unit install (2e4d24e)

- **Finished card is news for 10 minutes.** The server stamps `endedAt` when it sees a print end; a result older than 10 minutes, or one already there when the server started, shows Ready (Tab5 and web). The finished card's countdown starts once per print and is not restarted by leaving the screen, touching it or a state push.
- **Camera.** The stream warms up as soon as the home screen shows a running print. No frame yet: a spinner and "Connecting"; "Camera not available" only after 20 s. A dropped stream reconnects quietly and keeps the last picture for 8 s.
- **Light off by itself.** Server setting (Costs screen on Tab5, web Costs): Never, 1, 5 (default) or 15 minutes of the printer not printing. A person who turns the light on while idle gets the whole delay again.
- **Idle screen.** A QR code to the web app's find page (`/#find`), "Scan to pick a model on your phone", buttons "Find something to print" and "Library".
- **Top row.** Wi-Fi icon: connection info (Tab5 network, signal, address, server, printer link and address, last reconnect). Printer name: printer picker (`/api/printers`). Tap the printer picture on the idle screen: printer details.
- **Filaments page.** A header over each AMS unit (humidity, temperature when the unit reports one), percent and about how many grams are left per spool (server sends the tag's weight), back arrow left and ? and gear right.
- **Sounds.** Louder tones and codec level, unmute and amplifier enable on every open, and the first tone reports how the speaker started to `POST /api/tab5/sound` (read with `GET`). `POST /api/tab5/sound?test=1` makes every Tab5 screen play its success chime. Tap clicks play only in "All taps" mode (Settings, Sounds & units); the default "Alerts" keeps taps silent.

## Round three (photos of 8e4cf88)

- **Print screen.** The status pill sits under the ring, centered on it. The title (two lines, ellipsis), the big time and "Ready at" fill the column to the right of the ring.
- **Camera root cause.** The server only answered `/api/camera` after the first picture; the printer's camera takes several seconds to wake, the Tab5 gave up after 3 s, hung up and started the wait over for ever. The server now answers at once, keeps the stream warm 12 s after the last viewer, and the Tab5 waits up to 12 s.
- **Short link loss.** A lost server or printer link under 30 s keeps the last screen (dimmed, small note in the top row). After 30 s the calm "Reconnecting" screen.
- **Wi-Fi icon.** Four bars for the signal, color for the overall health (green all good, amber server or printer degraded, red no Wi-Fi or no server). No status dot. Tap: connection info.
- **Centered.** The offline, connecting and reconnecting screens are one group centered on the screen.

## Round four (photos of 41dc525)

- **Demo data in the real data dir.** The data folder had been seeded with `--demo` data (queue entries Calibration cube and Cable clip set, five demo library files, demo people, history and snapshots). Queue and library were backed up to `~/Library/Application Support/paddy-backup-demo-20261206` and emptied. People, history, snapshots and timelapse are still demo and were left alone. "Next in the queue" only ever names a real queued item.
- **Ready screen.** The two temperatures sit under the printer picture; nothing is on top of it. No QR code on the front page: the QR codes live on "Find something to print" ("Scan to pick a model on your phone").
- **Plate pictures.** The server converts each 3MF picture to JPEG once and keeps it.
- **No description.** The finished and printing cards show the title and "by <author>" only. Model names, authors and job names are cleaned of HTML entities and tags (`threemf.CleanText` on the server, `paddy_html_text` on the Tab5).
- **Title placement.** The ring starts at y 112 and the title starts at the ring's top, clear of the top row.

## Time zone

The screens show the zone chosen in Settings (Costs page on the web app, Time zone card on the Tab5's Sounds & units screen), stored as an IANA name in the data folder's settings. With none chosen, Paddy uses the zone of the first browser that signs in, then the zone of the machine it runs on. The event stream sends the offset (`utcOffset`), the abbreviation (`zone`) and the name (`zoneName`), so a server in UTC (any container) no longer shows the wrong "Ready at". The zone database is built into the program, so zone names work in a bare container; Docker also takes `TZ`.

## Mascot poses (served by the server, not built into the firmware)

Twelve poses of the mascot (`brand/poses`, see its README) show on the screens that have room: the idle front page (ready), the done and failed pages when there is no plate picture to show (finished, failed), the offline, can't connect and printer offline screens (offline, connecting), the start-up picture (connecting), the update page (updating), the full camera page when there is no picture (camera), Filaments with no AMS (filaments), the library with nothing in it (empty-library) and the screen saver (sleeping). The printing and paused pages have none: they are busy enough. A pose floats slowly up and down while Animations is on (the saver and the update page stay still).

**Why from the server:** the app is about 4.07 MB and the update slot is nearly full, so no pose is in the firmware. The built-in mascot (`paddy_mascot_big` and `_small`, in flash) is what every screen shows until a pose arrives, and the only thing it shows if the server has none (HTTP 404) or cannot be reached. Nothing waits for a pose and nothing flickers: the screen is drawn with the built-in mascot first, and the page is redrawn once when the picture lands.

**How it works:**

- `GET /api/mascot/<state>` (same sign-in as the other routes) returns one pose as raw LVGL data, 196616 bytes. Header, 8 bytes: the letters `PDYP`, the width and the height as 16 bit little endian numbers (both 256). Then the RGB565 color plane (2 bytes per pixel, little endian, rows of 256 pixels), then the A8 plane (1 byte per pixel). That is `LV_COLOR_FORMAT_RGB565A8`: stride 512, color not premultiplied. The pose keeps its proportions and sits in the middle of the 256 by 256 square; the rest is transparent. `internal/server/mascot.go` documents the format and turns the PNGs built into the binary (`internal/server/poses`, filled by `python3 tools/mkmascot.py`, about 110 KB in all) into this, once per state, and keeps the result in memory.
- `main/pose.c` fetches one on the request task (`PADDY_NET_POSE`, body is the state name), checks the header, reads the planes straight into a 64 byte aligned PSRAM buffer and hands an `lv_image_dsc_t` to `paddy_ui_set_pose`. It keeps each for the rest of the session (at most 196 KB each; about 2.3 MB if all twelve are used). The screens ask with `pose_get()` in `paddy_ui.c`; one request is in flight at a time. Once the server answers, the poses the screens may need when it does not (offline, connecting, sleeping, updating) are fetched in the background. A 404 is remembered (not asked again); any other failure is tried again after 30 seconds.
- The pose pictures have a thin white edge (a sticker look) so the navy outline of the artwork stays visible on the dark theme.

**Checked in the simulator:** `make -C tab5/sim BUILD=buildH poses buildH/sim` writes the same bytes the server sends (`go run ./tools/mkposebin`), and `cd tab5/sim && ./buildH/sim <fresh dir> poses` runs the pose checks: nothing is asked before the server answers, one request at a time, no pose on the printing or paused pages, a pose on each of the screens above, and for every pose that the part of the picture that is drawn stays inside the screen and covers no words, button or other picture (with the float's 10 px allowance), with no text cut off. `internal/server/mascot_test.go` checks the data format, the size budget and the route. **Not yet run on a Tab5:** the download, the PSRAM buffer, the alignment and the look on the real panel are untested; `pose.c` has been syntax checked against stand-in headers only.

## Release image

The browser installer on the docs site flashes `docs/firmware/paddy-tab5.bin`. That file is a merged image of the whole flash, built by `tab5/build.sh`, and it must be rebuilt from the commit you release. `tools/check_installer.py` refuses an image that is not fit to publish, and `scripts/release.sh` runs it first (strict, with `--source`), so a release stops until the image is right. `make test` runs the same check in advisory mode: it prints what is wrong and does not fail the other tests.

What the check proves: `paddy-tab5.sha256` (and `size` and `sha256` in the manifest, if present) match the file; the manifest lists one part, `paddy-tab5.bin` at offset 0; the partition table inside the image has `otadata`, `ota_0` and `ota_1`, no `factory`, and equals `tab5/partitions.csv`; the app at `ota_0` has a version that is a git commit without `-dirty`; the manifest version equals the version inside the image; and no file under `tab5/main`, `tab5/components`, `tab5/bsp_override`, `tab5/partitions.csv`, `tab5/sdkconfig.defaults` or `tab5/CMakeLists.txt` has changed since that commit.

**Open as of 2026-12-06 (for the firmware session):** the committed image is the old one. It reports version `47471ae-dirty`, its partition table is `nvs, phy_init, factory` (no update slots, so a person who installs from the docs site can never update over Wi-Fi), and the manifest says `0.3.1`, which matches nothing. The firmware cannot be built where this was written (no ESP-IDF), so the image was not rebuilt. Before any release:

1. Commit all firmware changes (`build.sh` refuses to build from uncommitted firmware source).
2. Run `IDF_PATH=$HOME/esp/esp-idf bash tab5/build.sh`. It builds with the config kept beside the build folder (not a leftover `tab5/sdkconfig`), takes the version from the git commit, writes `docs/firmware/paddy-tab5.bin`, `paddy-tab5.sha256` and `manifest.json`, and runs the check at the end.
3. Commit those three files in a commit of their own, with no firmware source change after it.
4. Run `python3 tools/check_installer.py --source`. It must print `installer image OK`.
5. Flash the browser installer image once on a unit that has the old layout (the partition table changed, so this needs the full erase the installer offers) and check that it joins Wi-Fi and shows an update when the server publishes a newer build.

## Update signing key

Tab5 updates are signed so that only the owner's Mac can publish an update the Tab5 will install (the update travels over plain HTTP on the home network).

- **What is signed:** `paddy-tab5|<version>|<size>|<sha256>` with ECDSA P-256 and SHA-256; the signature (hex DER) is the manifest's `sig` field. `tools/publish-firmware.sh` signs; the Tab5 (`tab5/main/ota.c`, `check_signing`) verifies it against the public key in `tab5/main/update_pubkey.h`. `update_sig` in the boot report shows the result of the last install (`ok`, `bad`, `missing`, `nokey`, `none`).
- **Where the private key lives:** only in the Mac login keychain, item `paddy-tab5-signing-key` (account `paddy-ota`), as base64 of the 32 byte private scalar (the keychain prompt caps a password at 128 characters, so a full PEM does not fit). It is not in the repository and is never printed. The login keychain is part of the Mac's normal backups; there is no other copy. `PADDY_SIGN_KEY=<pem file>` overrides it for a one-off; `PADDY_NO_KEYCHAIN=1` turns the keychain off (the tests use it).
- **Modes:** `ENFORCE_UPDATE_SIGNATURE` in `ota.c` is `0` (log and report only) or `1` (a bad or missing signature refuses the install). Switch it to 1 only after `update_sig` showed `ok` on a real install.
- **Rotate the key:** create a new keychain item the same way, put the new public key in `update_pubkey.h`, and publish a build signed with the OLD key that carries the new public key; once the Tab5 runs it, sign with the new key. Never swap the key in one step: a Tab5 that holds the old public key rejects updates signed with the new one.
- **Recovery if the key is lost or a Tab5 rejects every update:** flash the Tab5 over USB (`bash tab5/dev-flash.sh build` then the flash step, or the browser installer); a cable flash does not check signatures. Then publish builds signed with the key whose public half the new firmware carries.
- **Test:** `bash tools/check_signing.sh` signs a fake image with a throwaway key and checks the signature the way the Tab5 does.
