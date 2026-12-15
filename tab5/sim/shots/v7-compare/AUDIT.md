# v7 audit: Tab5 firmware against design/mockups/redesign-pro-v7.html

Status at the commit that follows this file. Pictures are the simulator (dark theme) in this folder. Only Home and Filament also have a captured mockup picture (`mockup-home.png`); the other rows were judged against the mockup page by eye, not by pixel comparison.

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
| Temperature keypad | STILL DIFFERS: old layout, theme colors, fits the margin | |
| Camera | STILL DIFFERS: old layout; Light button is yellow; full screen = hide overlays | feat-camera.png |
| Standby (saver) | STILL DIFFERS: roams along a loop, not measured against the ±150/±40 px spec | |
| Details, Network, History, Maintenance, Activity, Sounds, Photos, Library, Queue, Objects, Timelapse, Costs, Devices, People, Find, Printers, Printer, Presence, Tips, Auto, Health, About | STILL DIFFERS: the older full-width layout without the rail and status column | feat-<name>.png |
| "No build plate" state | STILL DIFFERS: not built (the classifier has no state for it) | |
| Model thumbnail ghost on Home | STILL DIFFERS: not built | |
| Load / Unload, printer firmware install | View only on purpose (no server command) | |

Every dialog and sheet checked by the simulator (`sheet_margin`): the details sheet in 7 states, Celsius and Fahrenheit, the Stop confirm, the temperature keypad: 0 outside the 24 px margin. Not yet covered: help lessons, Wi-Fi password, What happened.
