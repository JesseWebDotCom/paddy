---
group: Build
order: 10
type: how-to
audience: developer
---
# Develop

How Paddy is put together, how to run its tests, and how a change gets from your editor to a release. This page is for people who want to change the code.

## What you need

- Go 1.26 or newer, Python 3 and Node 20 for `make test`.
- A C compiler for the Tab5 logic tests and the simulator.
- ESP-IDF 5.5.4 only if you build the Tab5 firmware.

## Architecture

Paddy is one Go program plus two kinds of screen. No other software is needed to run it.

<figure class="shot"><svg viewbox="0 0 720 210" role="img" aria-label="Diagram: the printer talks to the Paddy server over MQTT, FTPS and a camera port; the server sends state and takes commands from the web app and the Tab5 app" width="100%" style="max-width:720px;height:auto;background:none;border:0">
<g font-family="system-ui,sans-serif" font-size="15" fill="currentColor">
<rect x="10" y="70" width="150" height="70" rx="14" fill="none" stroke="currentColor"><text x="85" y="100" text-anchor="middle">Bambu Lab</text><text x="85" y="122" text-anchor="middle">printer</text>
<rect x="285" y="60" width="150" height="90" rx="14" fill="none" stroke="currentColor"><text x="360" y="95" text-anchor="middle">Paddy server</text><text x="360" y="118" text-anchor="middle">(Go, one port)</text>
<rect x="560" y="15" width="150" height="70" rx="14" fill="none" stroke="currentColor"><text x="635" y="45" text-anchor="middle">Web app</text><text x="635" y="66" text-anchor="middle">(browser)</text>
<rect x="560" y="125" width="150" height="70" rx="14" fill="none" stroke="currentColor"><text x="635" y="155" text-anchor="middle">Tab5 app</text><text x="635" y="176" text-anchor="middle">(ESP32-P4)</text>
<path d="M160 105 H285" stroke="currentColor" stroke-width="2" fill="none"><text x="222" y="95" text-anchor="middle" font-size="12">MQTT, FTPS, camera</text>
<path d="M435 90 L560 55" stroke="currentColor" stroke-width="2" fill="none"><path d="M435 120 L560 155" stroke="currentColor" stroke-width="2" fill="none"><text x="500" y="112" text-anchor="middle" font-size="12">http, SSE</text>
</g></svg><figcaption>Screens never talk to the printer. They talk to the server, which holds the one connection.</figcaption></figure>

Data flows one way for state and the other for commands:

1. The server connects to the printer over MQTT with TLS on port 8883 (user `bblp`, the access code as the password). `internal/mqtt` is a small MQTT 3.1.1 client and `internal/bambu` turns the printer's reports into a single state.
2. The server streams that state to every screen as server-sent events on `/api/events`.
3. A tap becomes a `POST /api/cmd` (or a call to a library, queue or print route). The server checks it and publishes the printer command.
4. Files go to the printer over FTPS on port 990 (`internal/ftps`). The camera comes from port 6000 on P1 and A1 models and is shared, so the printer sees one viewer.

`main.go` wires everything together and holds the flags. The packages under `internal/`:

| Package | What it does |
|---|---|
| `server` | Serves the web app and the JSON API over one port. |
| `bambu`, `mqtt`, `ftps`, `hms` | Talk to the printer, parse its reports, and turn its error numbers into plain sentences. |
| `auth`, `tlsgen` | PIN sign-in, per-screen keys, pairing, and the self-made https certificate. |
| `library`, `threemf`, `printjob`, `queue` | Store sliced files, read a `.gcode.3mf`, build and check the start command, and hold queued and scheduled prints. |
| `timelapse`, `snap`, `history`, `audit`, `settings` | Recordings, photos, finished prints and maintenance counters, the activity log, and the few options an owner changes. |
| `events`, `notify`, `people`, `webpush`, `hamqtt` | Turn states into events, then alerts through ntfy, a web address, browser push or Home Assistant. |
| `fetch` | Downloads one model file from an allowed site, safely. |
| `mdns` | Announces the server as `_paddy._tcp` so a Tab5 can find it. |
| `demo` | A fake printer with named situations. |

The web app is plain JavaScript in `web/`. The server embeds it in the program, so there is nothing to install on a screen. Start the server with `--web-dir web` to serve it from your folder so edits show on reload. The beginner lessons shown by the **?** buttons live in `help/lessons.json` and are read by both the web app and the Tab5.

The Tab5 app is in `tab5/`: ESP-IDF 5.5.4, LVGL 9.6 and Espressif's board package. `paddy_core` is plain C with no hardware in it (event parsing, state mapping, the offline-screen choice, pairing, tones). `paddy_ui` draws every screen. `tab5/main` holds Wi-Fi, sign-in, the event stream, the camera and flash settings. See [tab5/README.md](https://github.com/JesseWebDotCom/paddy/blob/main/tab5/README.md) and `TAB5.md`.

## Run the tests {#test}

```
make test
```

It runs, in order: `go vet`, `go test ./...`, `tools/parity.py`, `tools/genjobnames.py --check`, `tools/names_check.js`, `tools/genmaterials.py --check` (the print tips tables and the Materials guide are made from `help/materials.json`) and `tools/tips_check.js` (the web resolver against `tab5/tests/materials.txt` and `materials_all.txt`; Go and the Tab5 read the same files), `tools/web_check.js` (printer text and colors reach the page escaped, no inline handlers, zoom, focus and button names), the Tab5 unit tests in `tab5/tests` (built with address and undefined-behavior checks), then the docs check (`scripts/docs-check.py`) and the docs check tests (`scripts/test_docs_check.py`), the installer image checks (`tools/test_check_installer.py`, and `tools/check_installer.py --advisory`, which only prints what is wrong) and `tools/deploy_check.py` (pinned actions, a non-root image, a hardened service unit). The races are not checked by `make test`; CI also runs `go test -race . ./internal/server ./internal/auth`. It must pass before a change is merged, and the CI workflow runs it on every push.

You'll know it worked when the command ends without an error. `bash tab5/tests/live.sh` goes further: it runs the Tab5 logic against a real server in demo mode.

### The docs {#docs}

The docs are Markdown. People who use Paddy read `docs/user/*.md`; people who change it read `docs/dev/*.md`. `docs/STYLE.md` is the style guide: voice, page shape, screenshots, tags and how to add a page. Each page starts with a small front matter block (`type`, `audience`, and `group` and `order` for the order in the left list) that places it on the site.

1. Edit the Markdown. Never edit the built pages: the folder `docs/site/out` is made by the builder and is not committed.
2. Run `make docs`. It rewrites the README pitch and runs the hygiene check `scripts/docs-check.py`.
3. Build the site with `cd docs/site && bun install && bun run build`, then `bun run serve`, and read your page once as a reader would.

`scripts/docs-check.py` reads the Markdown, `README.md`, `SECURITY.md` and `CONTRIBUTING.md`. It fails on an em dash, a banned word, a British spelling, a broken local link or heading, an image with no alt text, a LAN address that isn't a documentation address, any line that asks people to change the printer's LAN Only setting, a page without `type` and `audience` front matter, and a user page that doesn't end with "Still need help?". `scripts/test_docs_check.py` proves it by injecting each fault into a copy and expecting a failure. The org docs gate (`docs/.docs-gate-baseline.json` lists the debt it still allows) runs inside the site build.

Screenshots come from the demo and the Tab5 simulator: `make screenshots` (which runs `tools/screenshots.sh`) deletes and redraws every `web-*` and `tab5-*` picture and the device frames in `docs/img`, and writes `docs/img/sources.json`. The web pictures are `tools/docs_shots.mjs` driving headless Chrome against `paddy --demo` with the clock frozen at 2:00 PM on 15 June; the Tab5 pictures are the simulator's own shots, picked by name in `tools/screenshots.sh`; the frames are `tools/mkframes.py`. Re-run it whenever a screen changes, then open every picture and update the alt text in `docs/img/alt.json` and the captions in `docs/img/captions.json`. The picture check (`tools/check_screenshots.py`) fails when a picture has no alt text, caption or source entry.

The site is built from `docs/site` (the shared `@maipai/docs-kit`) and published by a local build and a push to the `gh-pages` branch: `docs/site/README.md` has the steps. The old page addresses such as `server.html` are small redirect pages the build writes.

## Keep the web app, the Tab5 and the server in step {#parity}

`parity.json` lists every server route and every printer state field, with a decision for the Tab5: `built`, `planned` or `never` (with a reason). `python3 tools/parity.py` reads the real code and fails when:

- the server has a route that `parity.json` doesn't mention;
- the web app uses a route or state field that it doesn't mention;
- `parity.json` says the Tab5 has something built that the Tab5 code doesn't use, or the other way round.

So adding a feature in one place forces a decision about the others. `python3 tools/parity.py --write` rewrites `PARITY.md`, a readable table, and `--check` fails when it is out of date. Words shared by both screens, such as print names and the printer's job names, come from one table (`help/jobnames.txt`), and `make test` fails if either screen shows a raw job name.

## The Tab5 simulator {#sim}

You can see every Tab5 screen without a Tab5. `make sim` (or `make -C tab5/sim`) builds the real `paddy_ui.c` for your computer, draws each screen, presses its buttons and writes PNGs to `tab5/sim/shots`. It uses the LVGL copy that the ESP-IDF component manager fetched, so run `idf.py reconfigure` in `tab5` once first. A WebAssembly build of the same screens (`tools/build-tab5-view.sh`, needs Emscripten) powers the browser view at `/tab5-view.html`.

## The demo server and its scenarios {#demo}

`paddy --demo` (or `go run . --demo`) runs a fake printer with a filled library, queue, photos and history. Pick a situation while it runs:

```
curl -X POST 'http://localhost:8080/demo/scenario?name=runout'
```

`GET /demo/scenario` lists them. The route exists only in demo mode. A scenario never starts a print by itself: a running one only counts up and finishes. The demo also serves a fake model site (`models.demo`) so the link downloader and the start check can be tried offline.

| Scenario | What it shows |
|---|---|
| `idle` | Nothing printing, everything cool. |
| `preparing` | Heating the plate and the nozzle before the first layer. |
| `printing` | A print at 37 percent. |
| `warming` | A print is starting: the plate is at 64 of 75 degrees and the nozzle is heating after it. |
| `ready-hot` | Idle, nothing heating, and the plate is hot (62 degrees) after a print. |
| `warm-plate` | Idle, and the plate is cooling from 70 degrees, so it passes the warm band (40 to 45 degrees) about 8 seconds in. |
| `finished-cool`, `finished-hot` | A print finished a moment ago, with the plate cool (31 degrees) or hot (62 degrees). |
| `heating-bed`, `heating-both`, `heated`, `hot-bed`, `hot-both` | Idle with a heater climbing, a little under its target, or cooling. |
| `printing-abs` | A print in ABS (nozzle 260 C, bed 100 C): the home screen adds the closed-door and ventilation tips. |
| `ai-watching`, `ai-warning`, `ai-error`, `ai-down` | A print with AI Watch fine, with a warning, with an error, and with an AI that does not answer. |
| `safety-heat`, `safety-warning` | A print where the heat or the stall watchdog fires, on made-up readings. |
| `paused` | Paused by a person, no error. |
| `finished` | A print finished a moment ago and the plate is still warm. |
| `failed` | A print failed with a clogged nozzle. |
| `unknown-error` | A failure whose code is not in the built-in list. |
| `long-error` | Paused with a long printer message. |
| `runout` | Filament ran out in the active slot. |
| `lowfilament` | Printing, and the active spool is almost empty. |
| `ams-many` | Two AMS units, eight slots, one empty and one unknown. |
| `short-spool` | Printing a big file; the active spool has less filament than the print needs. |
| `external-spool` | Printing from the spool holder: the printer does not say what is on it. |
| `no-ams` | A printer with no AMS: no slots at all. |
| `door-open` | The door was opened during a print (X1 and H2 models). |
| `plate-clear` | A print is about to finish with files in the queue: Paddy then asks whether the plate is clear. |
| `queue-running` | A print that came from the queue, with more waiting. |
| `firmware-update` | Idle, and a newer printer firmware is available. |
| `offline` | The printer does not answer on the network. |
| `offline-code` | The printer refuses the access code. |

## Release process {#release}

1. Make sure `make test` passes on `main`.
2. Run `make release V=0.4.0` (or `scripts/release.sh 0.4.0`) to try it. It stops at once if the Tab5 installer image in `docs/firmware` is stale (see below). It writes `dist/`: a static program for Linux (arm64, armv7, amd64) and macOS (arm64, amd64), the install scripts, the Proxmox script, the Tab5 image from `docs/firmware`, and `SHA256SUMS`.
3. Push a tag that starts with `v`, for example `v0.4.0`. The release workflow (`.github/workflows/release.yml`) then runs `make test`, runs `release.sh`, creates the GitHub release with every file in `dist/`, and publishes a multi-architecture Docker image to `ghcr.io/jessewebdotcom/paddy`.

The install scripts download the newest release and check it against `SHA256SUMS` before they install anything. The Tab5 image in a release comes from `tab5/build.sh`, run beforehand and committed to `docs/firmware`. `tools/check_installer.py --source` refuses an image whose checksum or manifest does not match, that has no update slots in its partition table, that was built from a dirty tree or from older firmware source than the repository has. The release workflow runs it before it builds anything, and the workflow's release job is the only one that can write. Release files and the Docker image get a signed build provenance record that you can check with `gh attestation verify`.

## How to contribute

Open an issue first and say what you want to change. Code changes need a short agreement that the project owner keeps the copyright, so we can't merge code without it. Small docs fixes are welcome as pull requests. The full rules are in [CONTRIBUTING.md](https://github.com/JesseWebDotCom/paddy/blob/main/CONTRIBUTING.md). Report security problems privately, as [SECURITY.md](https://github.com/JesseWebDotCom/paddy/blob/main/SECURITY.md) says.

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and say what you tried to change.

## Copy rule for tips, instructions and alerts

A line on the print screen may say one of three things: what is needed ("Keep door closed", "Ventilate the room", "Do not touch inside"), a general fact about the material or the job ("PLA likes cool air", "ABS gives off fumes", "Job uses ABS"), or a live value the printer reports (temperatures, fan percent, layer). It must never claim something the printer cannot observe: smell, fumes being present, the room's air, a door open or closed on a printer with no door sensor, a chamber temperature without a sensor, or "looks fine" about what Paddy cannot see. The words live in `help/printscreen.json`; `help/printscreen_copy_test.go` scans it for banned claims and fails the build.
