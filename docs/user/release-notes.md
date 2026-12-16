---
group: About
order: 500
type: reference
audience: user
---
# Release notes

Paddy is pre-1.0. It is built and tested on one printer (a Bambu Lab P1S) and one Tab5, so expect rough edges. The first public version is v0.1.0. Each later version gets its own section here with its date.

## v0.1.0 (pre-1.0, first public release)

Work from 4 December 2026 to 7 December 2026. See [Updates](updates.md) for how to get a new build, and [Printers](printers.md) and [Screens](screens.md) for what we have run.

### What you can do now

- Watch your printer live: progress, time left, temperatures, the plate picture and the camera. Pause, resume, stop, change speed, fans and the light, and move or extrude from a screen.
- Keep a library of sliced files, check each one against your printer before it starts, line files up in a queue, schedule one, and skip a failed object.
- Record a timelapse from pictures Paddy takes, or download the printer's own videos from its SD card.
- Get alerts when a print finishes, fails, runs out of filament or the printer goes offline, through the ntfy app, your browser, or a web address. Home Assistant can show the printer through MQTT.
- See the printer's own errors in plain words, with the code underneath.
- Find something to print: scan a QR code for a model site, or send a link or file to Paddy.
- Turn the light off by itself when the printer isn't printing (after 1, 5 or 15 minutes).
- Get print tips for the material you print, such as the door cracked open for PLA or kept closed for ABS. A card shows when you start a print, a chip shows on the print screen, and a button sits under each spool. Turn them off in Settings. <span class="tag untested">Untested</span> Built and run in tests and the Tab5 simulator, not seen on a real Tab5. See [the Materials guide](materials.md) and [Settings](settings.md#print-tips).
- Pick a time zone in Settings. If you don't, Paddy uses the first browser's zone, then the machine's.
- Try everything with a pretend printer (`--demo`) and its scenarios before you connect a real one.

### Front page and AI Watch (6 and 7 December)

- **A new front page** on the Tab5 and the web app, with four pages you swipe between (status, printer, print, camera), one big state word with the time left, and **Pause**, **Hold to stop** and **More** at the bottom. Dark is now the default theme, with Light and Auto. See [The front page](home-screen.md). <span class="tag untested">Untested</span> Tab5: run in the simulator and on the author's unit, not on other units.
- **Instruction slots** under the card: the door tip for the filament in use, a ventilation tip for ABS, ASA, PC and PA, **Do not touch inside**, and **Wait for plate to cool**.
- **Three touch bands.** Cool is under 40°C (104°F), warm is 40 to 45°C (104 to 113°F), hot is over 45°C (113°F). A missing reading counts as hot. Lines that tell you to reach in show only when it is cool.
- **The filament comes from the printer.** The door tip follows the spool in use, then the job's file, then the job's temperatures, and holds steady for 60 seconds. The printer's own print stage (such as Leveling the bed) shows while it prepares.
- **Spool identity.** Paddy keeps a small private record for each tagged spool, shows a **New** badge on a spool it has not printed with, and says when a slot's spool changed.
- **Region and units.** Temperature unit, 12 or 24 hour clock, date order and currency follow the server's country, and each can be changed. Every temperature shows its unit. See [Region and units](region-and-units.md).
- **Taps and swipes.** One shared set of touch rules, so a swipe never presses the button under it, and Hold to stop needs a real hold.
- **AI Watch** (renamed from Print watch). One picture never alerts: a warning needs two agreeing looks, an error three, and smoke or flame two within 30 seconds. Looks are sorted into print, safety, camera, light and unclear, the toolhead's blur is ignored, and AI Watch turns the chamber light on during a print when a picture is too dark. See [Set up AI Watch](ai-watch.md).
- **Finish times** show the printer's own estimate. The learned correction is off until you turn on **Use my learned finish times**.
- **Use MaiPai Home from a server on another computer** with a restricted SSH tunnel. See [Set up AI Watch](ai-watch.md#use-maipai-home-from-a-server-on-another-computer).
- **Docs pictures** come from one command, `make screenshots`, which redraws every screenshot and device frame from the demo and the Tab5 simulator.

### Sign-in and privacy

- Every screen signs in with a PIN once, then keeps its own key.
- A new screen can ask a signed-in screen to approve it with a 4-digit code.
- A view-only PIN for guests, a list of signed-in screens you can remove, and a wait after wrong guesses. A screen that is locked out can still ask to be approved.
- Paddy saves your printer's certificate the first time it connects and refuses a different one later, so another device can't pass as your printer and collect the access code.
- Alert addresses people type in can't point at the server itself, and the test button no longer says why a send failed.
- Filament names and colors the printer reports can no longer change how the page looks, a 3MF with more than 64 plates and a huge plate picture are refused, and slow connections are cut off.
- The Docker image runs as an ordinary user, and the service file for Linux limits what the program may do. We did not run either of these here.
- No cloud account, no analytics and no update check. See [Security](security.md#privacy).

### Tab5

- The Tab5 app runs on the author's own Tab5 (V2): Wi-Fi, finding the server, signing in, the front page, filaments, camera, the Menu, sounds and the screen saver.
- Updates over your home network from your server, with two app slots and an automatic return to the old build if a new one crashes. See [Updates](updates.md).
- A command-line flasher that checks the download and writes only to an ESP32-P4.
- Screens were redrawn many times: the front page (see above), a Wi-Fi icon that shows signal and health, and a Reconnecting screen that waits 30 seconds before it replaces the last picture.
- Fixes for a camera that restarted itself, and for two crashes found on the device. A boot report tells us why a Tab5 restarted.
- The Tab5 screen is mirrored to a page on the server, and its real screens can be viewed in a browser.
- Auto appearance: with Theme on Auto, the Tab5 goes dark in a dark room and light in a bright one, and Auto brightness turns the backlight down in a dim room. It uses the front camera as a light sensor, fades between light and dark, and goes by the clock (dark 19:00 to 07:00 by default) when no camera works. The camera never saves or sends a picture. Auto brightness and the dark hours are saved on the server and shown on the web app's Display screen. <span class="tag untested">Untested</span> The rules and the screens ran in tests and the simulator on made-up brightness numbers. It has not run on a real Tab5, and the levels where the screen turns dark are guesses. See [Choose a theme and appearance](tab5-themes.md).
- Wake when someone is near: the Tab5 can light its screen when someone walks up, using its front camera as a motion sensor. Off by default, with a Low, Medium or High sensitivity and a Test it screen. The camera never saves or sends a picture. <span class="tag untested">Untested</span> The motion rules and the screens ran in tests and the simulator. The camera driver is built and has not run on a real Tab5. See [Camera and wake when someone is near](tab5-camera.md#wake-near).

### Web app

- One layout for phones, tablets and wall screens, light and dark themes, and installing it as an app. See [The web app](web-app.md).
- The same front page as the Tab5, with the same names, colors and sounds. A checker keeps the two in step.
- A **?** button on every screen opens a short lesson about it.
- The Display screen has the Wake when someone is near switch and its sensitivity. They are saved on the server and apply to the Tab5.
- The Display screen also has the Tab5's Auto brightness switch and dark hours, and Auto follows your device's own light or dark setting.

### Install

- Installers for Linux and Raspberry Pi (a service that starts at boot), Mac, Docker and Proxmox. They ask for your printer's details even when you pipe them in, and check the download's checksum. See [Set up the server](server.md).
- A release script builds programs for Linux (arm64, armv7, amd64) and macOS (arm64, amd64). The first release, v0.2.0, is published; the installers have not been run end to end yet.

### Docs

- A docs site written for people: set up, connect your printer, the Tab5 guide, troubleshooting by symptom, a glossary and this page.
- One style guide and a check that fails on broken links, missing picture text and text that asks you to change the printer's LAN Only setting.
- Screenshots come from the demo, never a real printer.

### Not done yet

- Other printer models are in the table, and are Untested. The X1 and H2 cameras aren't supported yet.
- The Tab5 can't play timelapse videos or schedule a print yet, and it talks plain http only.
- No Windows download. The code compiles for Windows, and we haven't run it there.

Paddy is free and open source. If you find it useful, you can sponsor its development on GitHub: [Support Paddy](support.md).

## Still need help?

If something here doesn't match what you see, open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and say what you ran.
