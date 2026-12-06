---
group: About
order: 500
---
# Release notes

Paddy is pre-1.0. It is built and tested on one printer (a Bambu Lab P1S) and one Tab5, so expect rough edges. No version has been tagged yet. When we tag one, it gets its own section here with its date, and the notes below move into it.

## Unreleased (pre-1.0)

Work so far, from 4 December 2026 to 6 December 2026. See [Updates](updates.md) for how to get a new build, and [Printers](printers.md) and [Screens](screens.md) for what we have run.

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
- Screens were redrawn many times: a calmer front page with a progress ring, a big time left and the plate picture, a Wi-Fi icon that shows signal and health, and a Reconnecting screen that waits 30 seconds before it replaces the last picture.
- Fixes for a camera that restarted itself, and for two crashes found on the device. A boot report tells us why a Tab5 restarted.
- The Tab5 screen is mirrored to a page on the server, and its real screens can be viewed in a browser.
- Auto appearance: with Theme on Auto, the Tab5 goes dark in a dark room and light in a bright one, and Auto brightness turns the backlight down in a dim room. It uses the front camera as a light sensor, fades between light and dark, and goes by the clock (dark 19:00 to 07:00 by default) when no camera works. The camera never saves or sends a picture. Auto brightness and the dark hours are saved on the server and shown on the web app's Display screen. <span class="tag untested">Untested</span> The rules and the screens ran in tests and the simulator on made-up brightness numbers. It has not run on a real Tab5, and the levels where the screen turns dark are guesses. See [the Tab5 guide](tab5-guide.md#auto-appearance).
- Wake when someone is near: the Tab5 can light its screen when someone walks up, using its front camera as a motion sensor. Off by default, with a Low, Medium or High sensitivity and a Test it screen. The camera never saves or sends a picture. <span class="tag untested">Untested</span> The motion rules and the screens ran in tests and the simulator. The camera driver is built and has not run on a real Tab5. See [the Tab5 guide](tab5-guide.md#wake-near).

### Web app

- One layout for phones, tablets and wall screens, light and dark themes, and installing it as an app. See [The web app](web-app.md).
- The same front page as the Tab5, with the same names, colors and sounds. A checker keeps the two in step.
- A **?** button on every screen opens a short lesson about it.
- The Display screen has the Wake when someone is near switch and its sensitivity. They are saved on the server and apply to the Tab5.
- The Display screen also has the Tab5's Auto brightness switch and dark hours, and Auto follows your device's own light or dark setting.

### Install

- Installers for Linux and Raspberry Pi (a service that starts at boot), Mac, Docker and Proxmox. They ask for your printer's details even when you pipe them in, and check the download's checksum. See [Set up the server](server.md).
- A release script builds programs for Linux (arm64, armv7, amd64) and macOS (arm64, amd64). No release is published yet.

### Docs

- A docs site written for people: set up, connect your printer, the Tab5 guide, troubleshooting by symptom, a glossary and this page.
- One style guide and a check that fails on broken links, missing picture text and text that asks you to change the printer's LAN Only setting.
- Screenshots come from the demo, never a real printer.

### Not done yet

- Other printer models are in the table, and are Untested. The X1 and H2 cameras aren't supported yet.
- The Tab5 can't play timelapse videos or schedule a print yet, and it talks plain http only.
- No Windows download. The code compiles for Windows, and we haven't run it there.

## Still need help?

If something here doesn't match what you see, open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and say what you ran.
