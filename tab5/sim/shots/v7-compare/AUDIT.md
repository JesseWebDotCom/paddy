# v7 audit: Tab5 firmware against design/mockups/redesign-pro-v7.html

Status at the commit that follows this file. Pictures are the simulator (dark theme) in this folder. Captured mockup pictures (headless Chrome of the mockup file, dark look): home ready and printing, camera, keypad, standby, Wi-Fi, settings, No build plate (mock-*.png); others compare by reading the mockup (`mockup-home.png`); the other rows were judged against the mockup page by eye, not by pixel comparison.

| Screen | Result | Picture |
|---|---|---|
| Home (printing, ready, prepare, problem, paused, done) | MATCHES (part grows, strip is the fill, "i" opens the details sheet) | sim-home-ready.png |
| Controls (six whole-tile fills) | MATCHES | controls-dark.png |
| Speed | MATCHES | (v7/speed-dark) |
| Fans (spinning icon) | MATCHES | fans-dark.png |
| Move & extrude | MATCHES | move-dark.png |
| Filament (spool bars, detail, humidity %) | MATCHES | sim-filament.png |
| Settings, Firmware | MATCHES | (v7/settings-dark) |
| Wi-Fi | STILL DIFFERS: no list of nearby networks (needs a scan result from the unit); Rescan and Add open the setup screen | wifi-v7.png |
| Messages, What happened | MATCHES | (v7/notices-dark, v7/what-dark) |
| Details sheet behind "i" | MATCHES (job rows while printing, INFO text otherwise, 672 px max, 24 px margin) | info-printing.png, info-problem.png |
| Temperature keypad | MATCHES in content (Quick set, Turn heater off, typed value with unit, 1-9 / 0 / back, Confirm; Fahrenheit typed in F). STILL DIFFERS: a centered sheet with a close X, not a full page with a back arrow; keys are 88 px, the mockup's are about 82 | mock-keypad.png, sim-keypad.png |
| Camera (Live view) | MATCHES (feed with LIVE badge, Snapshot, Timelapse, yellow Light, Full screen / Exit). STILL DIFFERS: Snapshot is view-only (the server has no snapshot call) | mock-camera.png, sim-camera.png |
| Standby (saver) | MATCHES in layout (big clock above a card, status, percent, bar, time left, temps, Tap to wake; drifts up to 150 px sideways and 40 px up or down, 40 px margin, once a minute). STILL DIFFERS: the clock is regular weight not thin, no job name line or status dot | mock-standby.png, standby-printing-dark.png |
| Details, Network, History, Maintenance, Activity, Sounds, Photos, Library, Queue, Objects, Timelapse, Costs, Devices, People, Find, Printers, Printer, Presence, Tips, Auto, Health, About | STILL DIFFERS: the older full-width layout without the rail and status column | feat-<name>.png |
| "No build plate" state | MATCHES in the classifier and the help text (AI Watch problem word noplate, No build plate card with Details and Dismiss; host test). STILL DIFFERS: no "Check again" button (the server has no call for it), and it has not been seen with a real hub yet | mock-noplate.png |
| Model thumbnail ghost on Home | STILL DIFFERS: not built | |
| Load / Unload, printer firmware install | View only on purpose (no server command) | |

Every dialog and sheet checked by the simulator (`sheet_margin`): the details sheet in 7 states, Celsius and Fahrenheit, the Stop confirm, the temperature keypad: 0 outside the 24 px margin. Not yet covered: help lessons, Wi-Fi password, What happened.
