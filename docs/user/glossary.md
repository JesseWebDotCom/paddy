---
group: Fix a problem
order: 420
type: reference
audience: user
---
# Glossary

These are the words Paddy uses, in plain terms, in alphabetical order. Each one links to the page that explains it in full.

## Access code

The 8-character code on your printer's own screen. Paddy needs it, with the printer's address and serial number, to talk to the printer. See [Connect your printer](connect-printer.md). It is not the same as the PIN or a pairing code.

## AI Watch

A feature that sends a camera picture to a vision model you choose, every few minutes during a print, and alerts you when two looks in a row agree that something is wrong. It only alerts unless you turn on pausing. See [Set up AI Watch](ai-watch.md).

## AMS

Bambu Lab's automatic filament system. It holds several spools and feeds the printer. The Filaments screen draws each slot as a spool, with its type and how much is left. See [Using Paddy](using-paddy.md).

## Camera

The live picture from the printer's own camera, relayed by the server. It works on the P1S, P1P, A1 and A1 mini. The X1 and H2 cameras use a method Paddy doesn't support yet. See [Printers](printers.md).

## Data folder

The folder where the server keeps everything it saves: the PIN, the signed-in screens, the file library, the queue, photos, the https certificate and Tab5 software to hand out. Set it with `PADDY_DATA` (default `paddy-data`). See [Set up the server](server.md#settings-reference).

## Demo

A run of Paddy with a pretend printer, started with `--demo`. It fills the library, queue, photos and history so every screen has something to show. See [Quickstart](quickstart.md).

## File library

The sliced `.gcode.3mf` files you uploaded or fetched, kept in the data folder. Adding a file never starts a print. See [Library, queue and timelapse](library-and-timelapse.md#the-library).

## Filament

The plastic the printer melts. Paddy shows each spool's type, color and about how much is left, and warns you before a print that needs more than a spool has. See [Library, queue and timelapse](library-and-timelapse.md#check).

## Firmware

The software inside a device. Your printer has its own firmware, which Bambu Lab updates and Paddy only reports. The Tab5 has its own software too, which comes from your Paddy server. See [Updates](updates.md).

## HMS

The printer's own error and notice system. When the printer reports one, Paddy shows Bambu Lab's message in plain English with the code underneath, so you can search for it. See [Using Paddy](using-paddy.md).

## LAN Only mode

A printer setting that cuts the printer off from Bambu's cloud. Paddy works with it off, and we don't ask you to change it. See [Connect your printer](connect-printer.md).

## MCP

A standard way for an AI program, such as Claude Desktop or Claude Code, to use a tool. Paddy speaks it, so a program can read the printer's status and camera picture. See [Set up AI Watch](ai-watch.md#let-an-ai-agent-watch-too-through-mcp).

## mDNS

Multicast DNS, a way for devices on one network to find each other by name. The server announces itself as `Paddy` so a Tab5 can offer **Use found server**. Turn it off with `--no-mdns`. See [Set up the server](server.md#settings-reference).

## MQTT

The messaging protocol the printer uses. Paddy connects to the printer with it to read its state and send commands. Paddy can also publish to a Home Assistant MQTT broker, if you set one. See [Set up the server](server.md#settings-reference).

## ntfy

A free notification service and phone app. Pick the **ntfy app** when you add yourself to alerts. Paddy sends to the public ntfy.sh unless you set your own ntfy server. See [Alerts](alerts.md).

## Pairing code

A 4-digit code a new screen shows when you tap **Ask a signed-in screen**. You check it matches on a screen that is already signed in and tap **Approve**. It expires after 5 minutes. See [Security](security.md#join-without-typing-the-pin).

## Parity

Our rule that the web app, the Tab5 app and the server do the same things. A checker compares them on every test run, and the result is in [PARITY.md](https://github.com/JesseWebDotCom/paddy/blob/main/PARITY.md). See [Screens](screens.md).

## Per-screen key

The long random key the server gives a screen after it signs in, by PIN or by pairing code. The screen keeps it, so you don't type the PIN again. You can remove one screen's key in **Menu, Signed-in screens**. See [Security](security.md#how-sign-in-works).

## PIN

The 8-digit number every screen types once to sign in. The server makes it the first time it starts, or you choose 6 to 12 digits with `PADDY_PIN`. It is not the printer's access code, and not the 4 to 8 digit PIN a person sets for their alerts. See [Security](security.md#find-your-pin).

## Plate picture

The picture of the plate, with the model in its filament colors. It comes from the file, then the model's MakerWorld cover if you allow it, then a drawing Paddy makes. The server keeps a small copy of each, and the front page shows the printer's own plate picture during a print. See [Library, queue and timelapse](library-and-timelapse.md#plate-pictures).

## Print tips {#print-tips}

Short advice for the material you are printing, such as "PLA: crack the door open". It shows on the start card, as a chip on the print screen and under each spool. It is a summary of Bambu Lab's own guidance, and you can turn it off in Settings. See [the Materials guide](materials.md) and [Settings](settings.md#print-tips).

## Printer serial number

The number on the printer's sticker or in its device information. Paddy needs it to talk to the right printer. See [Connect your printer](connect-printer.md).

## Queue

The list of files waiting to print. When a print ends, Paddy asks **Is the plate clear?** and starts the next file only after you tap. See [Library, queue and timelapse](library-and-timelapse.md#queue).

## Scenario

A situation you can pick while the demo runs, such as the printer running out of filament. See [Quickstart](quickstart.md) and [Develop](../dev/develop.md#demo).

## Schedule

A start time, or a finish time, set on a queued print. It starts only if the printer is idle and you confirmed the plate is clear. Scheduling is on the web app. See [Library, queue and timelapse](library-and-timelapse.md#schedule).

## Screen saver

Also called the clock screen. A dim screen with a clock and the state, in a block of text that moves to a new spot every so often, so a picture doesn't sit on the screen for hours. It starts after a delay you set and wakes for anything that needs you. See [Using Paddy](using-paddy.md).

## Server

The one program that talks to your printer. Screens connect to it. Run it on a machine that stays on, on the same network as the printer. See [Set up the server](server.md).

## Tab5

The M5Stack Tab5, a 5 inch touch computer that runs Paddy's own app as a wall screen. See [Paddy on the M5Stack Tab5](tab5-guide.md).

## Tailscale

A private network service. With it you can reach your Paddy server from outside your home without opening it to the internet. See [Away from home](remote-access.md).

## Timelapse

A video of a print. Paddy makes one from pictures it takes at each layer, and can also download the printer's own videos from its SD card. See [Library, queue and timelapse](library-and-timelapse.md#timelapse).

## View-only PIN

A second PIN, set with `PADDY_VIEW_PIN`. A screen that signs in with it can see everything but can't pause, stop, move or change anything. See [Security](security.md#a-view-only-pin).

## Wake when near

A Tab5 setting that lights the screen when someone walks up, using the Tab5's front camera as a motion sensor. It is off until you turn it on, and the camera never saves or sends a picture. The server keeps the switch so every screen agrees. See [Camera and wake when someone is near](tab5-camera.md#wake-near).

## Auto appearance

The Tab5's Theme setting on Auto. The Tab5 goes dark in a dark room and light in a bright one, using its front camera as a light sensor, and Auto brightness can turn the backlight down in a dim room. With no working camera it goes by the clock. The camera never saves or sends a picture. See [Choose a theme and appearance](tab5-themes.md).

## Web app

Paddy's page in a browser, served by the server. Open the server's address on a phone, tablet or computer. See [The web app](web-app.md).

## Web push

Alerts that pop up in your browser even when Paddy is closed. Pick **This device** when you add yourself. It needs https, and we have not tried it on a real phone. See [Alerts](alerts.md).

## Still need help?

If a word is missing or unclear, open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and tell us which one.
