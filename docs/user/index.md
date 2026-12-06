# A touch screen for your Bambu Lab printer

Paddy shows your printer's progress and controls on a phone, a tablet, a wall screen or an M5Stack Tab5. It talks to the printer over your home network. Unofficial. Not endorsed by Bambu Lab.

<figure class="shot">
<picture>
<source media="(prefers-color-scheme: dark)" srcset="../img/web-printing-dark.png">
<img class="shot" src="../img/web-printing-light.png" alt="Paddy's front page during a print: progress ring, time left, the plate picture, temperatures and the Pause, Stop and Details buttons">
</picture>
<figcaption>The front page during a print, in the web app.</figcaption>
</figure>

Paddy is one small program with nothing else to install. You run it on a Raspberry Pi, a spare computer, a NAS or a container, then open its address in a browser on any screen.

## Get started in about 5 minutes

Pick where the Paddy server will run. It needs a machine that stays on and sits on the same network as your printer.

| Where | Good for | Steps |
|---|---|---|
| Linux or Raspberry Pi | One command. Paddy starts at boot. | [Linux install](server.md#linux) |
| Proxmox | One script makes a small container for Paddy. | [Proxmox script](server.md#proxmox) |
| Docker | You already run containers. | [Docker steps](server.md#docker) |
| Mac | One command. Paddy starts when you log in. | [Mac install](server.md#mac) |
| Windows or anything else | Run the program yourself. | [Other systems](server.md#other) |

You need three things from your printer: its IP address, serial number and access code. [Connect your printer](connect-printer.md) shows where to find them. Want to look around first? [Try the demo](quickstart.md). It pretends to be a printer.

## What you can do

- See progress, time left, layer, temperatures and filament at a glance.
- Pause, resume and stop a print. Stop needs a press and hold.
- Change the light, temperatures, fan and speed, and move or extrude when the printer is idle.
- Keep sliced files in a library, check them against your filament, and start them from any screen.
- Queue prints, schedule one for a time, and skip a failed object.
- Record timelapses, and keep the printer's own videos.
- Watch the camera on the printers that Paddy supports (see [Printers](printers.md)).
- Get phone alerts when a print finishes, fails or runs out of filament.

## Where to go next

| You want to | Go to |
|---|---|
| Find your printer's address, serial number and access code | [Connect your printer](connect-printer.md) |
| Use Paddy on a phone or tablet | [Web app](web-app.md) |
| Put Paddy on an M5Stack Tab5 | [Tab5 guide](tab5-guide.md) |
| Start a print or use the library | [Print](printing.md) and [Library and timelapse](library-and-timelapse.md) |
| Fix something that is not working | [Troubleshooting](troubleshooting.md) |
| Change the code | [Develop](../dev/develop.md) |

> [!NOTE]
> **Status:** pre-1.0. Paddy runs the author's printer every day, so it works, but expect a few rough edges. Starting prints is the newest part: watch the first layer of your first few prints. Tell us what you find in an [issue](https://github.com/JesseWebDotCom/paddy/issues).

## Still need help?

Open an [issue on GitHub](https://github.com/JesseWebDotCom/paddy/issues) and tell us what you tried.
