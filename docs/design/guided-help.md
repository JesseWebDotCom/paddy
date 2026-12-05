# Guided help: design note

Decision: the screens teach. Paddy shows the next step on the front page, checks what it can sense and says it in plain words, shows where you are in a print, and offers a tiny tip when something is new or wrong. There is no tour you must sit through. (Jesse then decided a `?` button belongs on every screen, in the same spot, as a complement to the guidance: see the end of this note.) A quiet Help list stays in Settings, and a short welcome stays, because it can be skipped.

## What the research says

- **Empty states teach.** A blank or idle screen should say what is going on, give a cue at the moment the person arrives, and give a button for the next step. A message that says what to do but gives no button leaves people stuck. [NN/g, empty states](https://www.nngroup.com/articles/empty-state-interface-design/)
- **Tips beat tutorials.** In a test with 70 people on four apps, people who read the tutorial and people who skipped it succeeded about equally (91% and 94%, not a significant gap). Skippers found the tasks easier. NN/g says to make the interface easy and use help in context. [NN/g, mobile tutorials](https://www.nngroup.com/articles/mobile-tutorials/)
- **Apple's rules for tips.** One or two sentences, near the control, shown only if the person has not used the feature, and dismissible. Postpone setup that is not needed yet. [HIG: offering help](https://developer.apple.com/design/human-interface-guidelines/offering-help.md), [HIG: onboarding](https://developer.apple.com/design/human-interface-guidelines/onboarding.md)
- **Recognition over recall, plain errors, help in context.** Say what happened, say what to do, and put a shortcut next to it. [NN/g, ten heuristics](https://www.nngroup.com/articles/ten-usability-heuristics/)
- **Sonos starts with what you need and what the app shows next.** Setup lists prerequisites first and treats an event on the screen as the cue to act. [Sonos setup](https://www.sonos.com/en-us/guides/setup)
- **What beginners get wrong with Bambu printers.** A factory plate is not clean and finger oils spoil adhesion ([forum](https://forum.bambulab.com/t/help-me-through-my-beginner-confusion-p1s/116132)). Downloaded files can carry another printer's settings ([forum](https://forum.bambulab.com/t/tips-for-newbie/138020)). People send a job onto a plate that still has a part, and ask for a "clear the bed" prompt ([forum](https://forum.bambulab.com/t/firmware-should-prompt-to-clear-bed-after-print/6763)). Prusa Connect keeps finished jobs in the queue ([forum](https://forum.prusa3d.com/forum/bugs-errors/job-printed-but-remains-in-the-queue?language=de)).
- **Targets and words.** WCAG 2.2 asks for at least 24 px and notes hand tremor ([WCAG 2.5.8](https://www.w3.org/WAI/WCAG22/Understanding/target-size-minimum)). Paddy keeps 80 px or more. Grade 6 reading level is a common rule of thumb for plain language.

Gaps: I could not fetch Material Design, Apple Home, Matter, Nest, Roomba, Peloton, Tesla, OctoPrint or Mainsail pages, so nothing here claims to come from them.

## Where a newcomer gets stuck, and the lightest fix

| Stuck point | Fix (integrated) |
|---|---|
| Front page says "Ready" and nothing else | One line says what Ready means. One big button names the next step from the real state: Pick something to print, Add a file to print, Load filament, Close the door, or What to check |
| No idea where files come from | Empty library says what to do and gives three ways: Upload in Paddy, send from Bambu Studio or Orca, copy to the SD card. A short animated fix card shows each |
| Is it connected? Is filament in? | A row of check cards replaces the temperature row on the idle page: Printer, Filament (type and slot), Door, Notices. A card that is not fine says so and opens a one or two card fix |
| How do I start? | A step bar on the print screens: Pick, Check, Start, Watch, Done, Remove, Clear. Each step has one sentence that says what to do and why |
| What is that color or sound? | A tip on the first idle visit says what green, blue, orange and red mean. The Colors and tones lesson is one tap away |
| Can I walk away? | Tip while printing after the first layers: you can leave, Paddy tells you |
| It ended or failed | Done and failed screens carry the step bar and a hint line (wait for cool, remove, answer the plate question). Runout, low filament and offline show a tip with Show me |

What Paddy cannot sense: whether the plate is in, whether the nozzle is clean, and free storage on the printer. The printer does not report them. They are not shown as checks, because a check that cannot be true is worse than none. The Check step asks the person to look instead.

## Rules for tips

One tip at a time. A tip says one or two sentences and may have Show me. It has a large dismiss button. A tip is retired for that person when they dismiss it or finish the thing it teaches (start a print, finish a print). It is stored on the device (web: browser storage, Tab5: a bit mask in settings).

## Rejected

- **A help icon on every screen.** It asks the newcomer to know they need help and to guess what to ask. It stays out of the top bars. The lessons are reached from Settings, from Show me links and from fix cards.
- **A forced tour.** Tours get skipped and tested no better than skipping. The welcome stays as a short offer.
- **A manual or a FAQ page in the app.** Nobody reads it at the printer.
- **A "plate is in" or "nozzle is clean" check.** Not sensed, see above.
- **A pop-up for every event.** It nags. Tips are limited to one and retire.

## Shared source

`help/lessons.json` holds the lessons, the pictures, the rules for the next step, the check cards, the step bar and the tips. `tools/genhelp.py` makes the web and Tab5 tables. Both clients read the same facts (connected, files, filament, door, notices, mode, layer) and run the same rules, and `go test ./help/` runs every guided state against both rule tables.

## What was built

- The front page names the next step (`guide.ready` in `help/lessons.json`), with a row of checks (`guide.checks`). Web: `web/guide.js`. Tab5: `paddy_guide.c` and `paddy_guide_ui.c`.
- A step bar (`guide.steps`, `guide.flow`) on the print library, the file screen, the first layers, the done and failed screens and the plate question.
- A Show me how button (`guide.stuck`) on runout, low filament and printer offline.
- The empty library page with three ways to add a file.
- Two tips (`guide.tips`): the colors on the idle page, and "you can walk away" while printing. Each shows for 15 seconds, can be dismissed, and retires after the print it teaches or after three showings.
- The `?` button is gone from every screen except sign-in and pairing, where nothing else fits. Settings, Help lists all 16 lessons.
- Tests: `help/states.json` has 22 mocked states (idle with and without files, not connected, no filament, door open, first layer, printing, low filament, runout, done hot and cool, plate question, failed and more). `go test ./help/` runs them against the real `web/guide.js` under node, and `make -C tab5/tests` runs them against `paddy_guide.c`.

## Limits, said plainly

- The tips and the step bar share a screen with other things, so tips are timed and the bar replaces the temperatures only while the print starts.
- The Tab5 library list has no room for the Pick step bar; the file screen and the plate question carry a hint line instead.
- Not sensed, so not shown: plate in, nozzle clean, storage space.
- The Tab5 shots come from the simulator and the web shots from the mock printer. Nothing was tried on a real Tab5 or with a real family.

## Before and after

The before pictures are the first help build (a `?` button on each screen) or, for the idle page, the original. Files are in `docs/design/img`.

| Stuck point | Before | After |
|---|---|---|
| Ready, no next step (web) | `before-web-idle.jpg` | `after-web-idle.jpg` |
| Ready, no next step (Tab5) | `before-tab5-idle.png` | `after-tab5-idle.png` |
| No filament | none (nothing said it) | `after-tab5-idle-no-filament.png` |
| Where do files come from (web) | `before-web-library-empty.jpg` | `after-web-library-empty.jpg` |
| Where do files come from (Tab5) | the line "No files yet" | `after-tab5-library-empty.png`, `after-tab5-fix-nofiles.png` |
| Nothing to print yet | none | `after-tab5-idle-no-files.png` |
| Check before Start | none | `after-tab5-file-check.png` |
| The plate question | none | `after-tab5-plate-question.png` |
| First layer | `before-tab5-printing.png` | `after-tab5-first-layer.png` |
| Print done (web) | `before-web-done.jpg` | `after-web-done.jpg` |
| Print done (Tab5) | `before-tab5-done.png` | `after-tab5-done.png` |
| Failed (Tab5) | `before-tab5-failed.png` | `after-tab5-failed.png` |
| Runout (web) | `before-web-runout.jpg` | `after-web-runout.jpg` |
| Runout (Tab5) | `before-tab5-runout.png` | `after-tab5-runout.png` |
| Low filament | none | `after-tab5-low-filament.png` |
| Printer offline (web) | `before-web-offline.jpg` | `after-web-offline.jpg` |
| Printer offline (Tab5) | `before-tab5-offline.png` | `after-tab5-offline.png` |

## Update: a ? on every screen

Decision from Jesse: every screen and sheet has a `?` button in the same place, quiet and large (88 px), the last button at the top right, so a person can always ask "what is this screen". It opens a 3 to 6 card animated lesson about that screen (`s-...` lessons in `help/lessons.json`: front page, printing, paused, runout, low filament, done, failed, controls, move, filaments, library, check and start, queue, history, maintenance, activity, photos, timelapse, camera, details, notices, alert people, settings, printer and server, display, sounds, costs, skip objects, signed-in screens, offline, can't connect, and the stop, confirm, plate and alert sheets). The guidance stays; the `?` complements it.

- Where: top right of every screen; in the top right corner of a sheet; the corner of a full-screen overlay. Buttons that used to sit there moved left by one button.
- A screen with no lesson fails `go test ./help/` and `tools/parity.py` (`screens` and `context` in `help/lessons.json` are checked against the web screen map and the Tab5 `SCREEN_NAMES`).
- Checked: every web screen at desktop and phone width and every Tab5 screen, sheet and state (34) for a `?` that exists, is at least 80 px, collides with nothing and opens the right lesson.
- Pictures: `docs/design/img/qmark-web-*.jpg` (web) and `qmark-tab5-sheet-1.png` to `-3.png` (every Tab5 screen, sheet and state in the simulator).
