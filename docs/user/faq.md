---
group: Fix a problem
order: 410
type: reference
audience: user
---
# FAQ

## Does Paddy send my data anywhere?

No, unless you turn something on. Paddy talks to your printer and to the screens you open it on. It has no cloud account, no analytics and no update check, and the web app loads nothing from other sites. The calls that do leave your home are phone alerts, an alert web address, a model link you paste and a Home Assistant broker you name. Each is your choice. The table is on the [Security page](security.md#privacy).

## Do I have to change anything on my printer?

We don't ask you to change any mode or setting on the printer. Paddy uses your printer's IP address, serial number and access code, and the Bambu app and Bambu Studio keep working beside it. If Paddy says **Wrong access code** and the code is right, tell us your model and firmware version in an [issue](https://github.com/JesseWebDotCom/paddy/issues), because we haven't checked what every firmware version allows.

## Will a printer firmware update break it?

We can't promise it won't. Paddy uses the printer's connection on your own network, not the cloud, so changes on Bambu's servers don't reach it. A firmware update can still change what the printer reports or allows, and that could need a fix in Paddy. If something looks wrong after an update, [tell us](troubleshooting.md#firmware).

## Which printers work?

The P1S is tested. The P1P, A1, A1 mini, X1 Carbon, X1E and H2D are in Paddy's table but untested. See [Printers](printers.md).

## Can it start a print?

Yes. Paddy keeps your sliced files in a library, checks them against your printer and filament, and starts them from any screen. It can also queue prints, schedule one, and skip a failed object. This is the newest part, so watch the first layer. See [Print](printing.md).

## Does it record timelapses?

Yes, two kinds: pictures Paddy takes at each layer, and the videos the printer saves to its own SD card. See [Library and timelapse](library-and-timelapse.md#timelapse).

## Does it work on a phone?

Yes. Open the server's address in the phone's browser, or add it to the home screen. See [Web app](web-app.md).

## Does it work with the M5Stack Tab5?

Yes. The Tab5 runs its own Paddy app, installed over USB and updated over your Wi-Fi from the server. It runs on the author's Tab5, and we haven't tried other units. See the [Tab5 guide](tab5-guide.md).

## Does it work on Windows?

Run it with Docker Desktop, or build the program with Go. We don't publish a Windows download and haven't run it on Windows. See [Set up the server](server.md#other).

## Is it safe to leave on my network?

Every screen signs in with a PIN before it can see or control anything, and you can remove a lost screen. Keep Paddy on your home network or a private network like Tailscale, and don't put it on the open internet. Details are on the [Security](security.md) page.

## Can I use it away from home?

Yes, through a private network such as Tailscale. See [Away from home](remote-access.md).

## What does it cost?

Nothing. It is free and open source under the MIT license, for personal use by you and your household.

## Who makes it?

Paddy is an independent project, built by one person with help from AI. All code is tested before a release. It is unofficial and not endorsed by Bambu Lab. "Bambu Lab" is a trademark of its owner, and Paddy uses no Bambu Lab logos.

## Still need help?

Can't find your question? Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and ask. If it's a question others will have, we'll add it here.
