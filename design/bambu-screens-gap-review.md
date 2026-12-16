# Bambu screens and Handy versus Paddy: gaps, polish and better ideas

Type: design note (internal, not published). Summary: what the Bambu Lab printer touchscreens (P1, X1, A1, H2) and the Bambu Handy app offer, set against Paddy's server, web app and the redesigned Tab5, sorted into Missing, Incomplete, Needs polish and Can do better. Builds on [p1s-screen-coverage.md](p1s-screen-coverage.md).

Evidence level: the printer-screen facts come from search summaries of wiki.bambulab.com (full pages returned HTTP 402), so each is "reported by the wiki", not checked on a printer or in the live app. The Paddy column is from a code search plus the Tab5 build on the device, not a test of every flow. Items marked ? need checking before work starts.

## Missing (Paddy has nothing)

| Function | Where on Bambu | Paddy today | Command needed |
|---|---|---|---|
| Load and unload filament, with Retry | P1, X1, A1, H2 | Buttons dimmed; no server command | yes |
| Skip objects during a print | A1 screen, Handy | not found in the server (only in demo data) ? | yes |
| Auto-refill (switch to a matching spool) | X1, H2 | not found | setting |
| AMS reset and drying (set temperature and time) | P1, X1, H2 | humidity shown, drying not started | yes |
| Run calibration (bed level, flow, vibration, motor noise) | P1, X1 | states shown, never started | yes |
| Printer firmware install | P1, X1, Handy | view only | yes, test on hardware |
| Edit a spool and re-read its tag | X1, H2, Handy | not found | yes |
| Per-print options before start (timelapse, bed level, flow calibration) | X1, A1 | print check sheet exists; options not offered ? | in print command |
| Live flow rate and Z-offset tuning | printer screen (unconfirmed) | not found | yes |
| Chamber temperature set, air management | X1, H2 | read only (chamber shown) | yes, model specific |
| Nozzle type and size set | P1 | size read, never set | yes |
| Aux fan reset, laser cleaning, self-test (Toolbox) | X1, H2 | none | model specific; skip |

## Incomplete (started, not finished)

| Item | State |
|---|---|
| Firmware | Tab5 update flow works; printer card is view only |
| Filament page | selection, humidity and colors work; Load and Unload do nothing |
| AI Watch | spaghetti, first layer, plate missing are watched; sensitivity (high, medium, low) is not a setting on the Tab5 ? |
| HMS | messages listed; no "what to do" QR or link like Handy's |
| Notifications | Paddy sends them; Handy's completion snapshot and per-event choice not matched ? |
| Camera | live view and snapshot; full screen, autoplay-on-Wi-Fi-only choice and storage browse (timelapse on printer) not matched |
| Device info | model, IP, serial tail; no hours of use or AMS serials |
| Tab5 redesign | Speed, Motion, Fans, keypad, Camera, feature screens still use old layouts (group B and C running) |

## Needs polish (exists, looks or works worse than it should)

- The Tab5 screens must all follow the v7 look; today only Home, Controls, Filament, Settings, Firmware, Wi-Fi and the details sheet do.
- Every sheet and keypad must fit inside the panel with 24 px clear (sheet check exists for the info sheet and Stop only).
- Time left, humidity percent and "Target" wording were wrong or unclear on the first build; re-check the same wording on the web app (it should match).
- The "?" help button is only on the rebuilt pages.
- Fan icons should spin with speed; Controls tiles should fill when on (done in the mockup, check on the device).
- The print picture should show the real model (ghost, then fill by percent); today it is a generic growing part.

## Can do better than Bambu

1. One honest status: a colored state word plus a tappable "i" that explains it in plain words and what to do next. Bambu shows codes (HMS) and sends users to a QR.
2. Humidity as a clear percent and word on every screen, Bambu shows a 1 to 5 dot level.
3. AI Watch beyond Bambu's: wrong filament color, missing plate, stage notes, with a photo.
4. The standby clock card that drifts (no burn-in) and shows the print.
5. Three themes in one layout; a mode for kids and a dark one for a workshop.
6. Alerts to a person, not only an app (the "Alert people" feature): Handy only notifies the account holder, and only for cloud-sent plates.
7. Works without Bambu's cloud (LAN only), which Handy does not for SD-card prints.
8. A single place for the model picture, time left and cost.

## Suggested order

1. Load and Unload (per slot, heat first, Retry). It is the one button on the Tab5 that looks active and does nothing.
2. Skip objects, if the printer accepts it over the local link (check on a P1S first).
3. Per-print options on the print check sheet.
4. Printer firmware install and calibration, after testing on the real printer.
5. AMS drying and reset; auto-refill as a setting.
6. Real-model picture on Home; AI Watch sensitivity setting; HMS "what to do" text.

Each needs a server command in `internal/bambu`, a test on a real P1S, and an entry in `parity.json` so the web app and the Tab5 get it together.

Sources: [X1 screen](https://wiki.bambulab.com/en/x1/manual/screen-operation), [A1 screen](https://wiki.bambulab.com/en/A1/screen-operation), [H2 screen](https://wiki.bambulab.com/en/h2/manual/screen-operation), [P1 screen](https://wiki.bambulab.com/en/p1/manual/screen-operation), [Handy quick start](https://wiki.bambulab.com/en/studio-handy/handy/bambu-handy-quick-start), [Skip objects](https://wiki.bambulab.com/en/general/skipping-objects).
