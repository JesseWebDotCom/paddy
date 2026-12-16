---
group: Fix a problem
order: 400
type: how-to
audience: user
---
# Troubleshooting

Find the sentence that sounds like what you see, then follow the steps. Each one ends with how to tell it worked.

- [If Paddy says it can't connect](#cant-connect)
- [If it says my printer is offline](#printer-offline)
- [If it says wrong access code](#wrong-code)
- [If the camera says Connecting](#camera)
- [If the Tab5 keeps losing its connection](#tab5-connection)
- [If my phone can't find Paddy](#phone-cant-find)
- [If the PIN doesn't work](#pin)
- [If a print won't start](#print-wont-start)
- [If there is no Install button on my phone](#install)
- [If the screen goes to sleep](#sleep)
- [If numbers look wrong after a printer update](#firmware)
- [If the printer did not accept a change](#not-accepted)

## If Paddy says it can't connect {#cant-connect}

This screen can't reach the Paddy server. The printer may be fine. The screen keeps trying and comes back by itself.

1. Open the same address on a computer on your network. If it loads there, the problem is this screen. Check that it is on the same Wi-Fi as the server.
2. If it doesn't load on the computer either, check that the server is running. On the machine that runs Paddy, run `curl http://localhost:8080/healthz`. On Linux, `systemctl status paddy` says whether the service is up. With Docker, run `docker compose ps`.
3. If the server is down, start it again: `sudo systemctl restart paddy` on Linux, `docker compose up -d` with Docker, or on a Mac `launchctl kickstart -k gui/$(id -u)/com.paddy.server`.
4. If the server moved to a new address, open the new one. Give the server a fixed address in your router so it stays put.

You'll know it worked when the screen shows the front page with your printer's name.

## If it says my printer is offline {#printer-offline}

The Paddy server is fine but can't talk to the printer. The screen shows when it last heard from it and keeps trying, so it comes back as soon as the printer does.

1. Check that the printer is on and shows as connected to your Wi-Fi.
2. Check the printer's IP address on its own screen. Routers sometimes give the printer a new one. If it changed, update `PADDY_PRINTER_IP` and restart Paddy.
3. Check that the machine running Paddy is on the same network as the printer, not a guest network.
4. Look at Paddy's log for a line that starts `Printer connection`. On Linux, `journalctl -u paddy -n 30` shows it.

You'll know it worked when the top left says **Online**. To stop this coming back, give the printer a fixed address in your router.

## If it says wrong access code {#wrong-code}

The printer refused the access code Paddy sent. The screen and the server log both say so.

1. Read the access code again on the printer's own screen. It can change on the printer, so don't trust an old note.
2. Put the new code in `PADDY_ACCESS_CODE`: in `/etc/paddy.env` on Linux, in `.env` with Docker, or in `~/.config/paddy/paddy.env` on a Mac.
3. Restart Paddy (see the steps above).

You'll know it worked when the warning goes away and the top left says **Online**. If the code is right and it is still refused, tell us your printer model and firmware version in an [issue](https://github.com/JesseWebDotCom/paddy/issues). We haven't checked what every firmware version allows.

## If the camera says Connecting {#camera}

The printer's camera takes several seconds to wake up. Paddy waits up to about 20 seconds before it says **Camera not available**.

1. Wait 20 seconds.
2. Close the camera view in Bambu Studio and in any other app that shows it. The printer allows only a few viewers. Paddy itself uses one stream however many screens are open.
3. Check your model on the [Printers](printers.md) page. The X1 and H2 cameras aren't supported yet, and those screens say so.
4. Reload the page, then swipe to the camera again.

You'll know it worked when a moving picture replaces the word Connecting.

## If the Tab5 keeps losing its connection {#tab5-connection}

A short loss, under 30 seconds, keeps the last screen dimmed with a small note. A longer one shows a calm **Reconnecting** screen, and the Tab5 tries again by itself.

1. Tap the Wi-Fi icon at the top left. It shows the Tab5's network, signal, address, and the server and printer links. Four bars and green mean all is well. If the signal is weak, move the Tab5 closer to the router. It joins 2.4 GHz Wi-Fi only.
2. Check that the server is up by opening its address on a computer (see "If Paddy says it can't connect").
3. Open **Menu, Printer & server** and check the server address. If it changed, use **Wi-Fi and server** there to type the new one. The Tab5 uses plain http, so an `https` address won't work.
4. If the server runs in Docker, the Tab5 can't find it by name. On Linux, use `network_mode: host` in the compose file (see [Set up the server](server.md#docker)), or type the address in.

You'll know it worked when the Tab5 shows the front page again by itself and the Wi-Fi icon is green.

## If my phone can't find Paddy {#phone-cant-find}

This usually means the phone is on a different Wi-Fi than the server, often a guest network.

1. Open your phone's Wi-Fi settings and switch to the home network the server is on.
2. Type the address the server printed when it started, with `http://` in front and `:8080` on the end, for example `http://192.0.2.10:8080`.
3. Check that your router doesn't block devices from talking to each other (some call this client isolation or AP isolation).

You'll know it worked when the phone shows the PIN pad.

## If the PIN doesn't work {#pin}

1. Find the PIN again. It is printed when Paddy first starts and saved in a file named `pin` in the data folder. On Linux, run `sudo cat /var/lib/paddy/pin`. With Docker, run `docker compose logs paddy`. See [Security](security.md) for each way of running it.
2. If it says **Too many wrong PINs**, wait for the time it names. After 5 wrong tries Paddy makes that address wait 30 seconds, then longer each time, up to 15 minutes.
3. If you set a second PIN for view-only screens, a screen that used it can look but not control. Use the main PIN for full control.
4. The PIN for alerts is a different PIN. It is the one you chose when you set up your alerts.
5. To start over, stop Paddy, delete the `pin` file and `devices.json` in the data folder, and start it again. Every screen then has to sign in again. Or set `PADDY_PIN` to 6 to 12 digits.

You'll know it worked when the front page opens. On the Tab5, you can also tap **Pair with a code instead** and approve it from a signed-in screen.

## If a print won't start {#print-wont-start}

1. Read the message under the file. The [start check](library-and-timelapse.md#check) says what is wrong and what to do, for example that the file was sliced for another printer model, or that a slot is empty.
2. Check that the printer is idle and the plate is clear.
3. Check that the file is a sliced `.gcode.3mf`. A file shown as **Not sliced** has to be exported again from Bambu Studio.
4. Check the printer's SD card. Big files need free space there.

You'll know it worked when the front page shows the print warming up. If it still fails, open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with the message and your printer model.

## If there is no Install button on my phone {#install}

1. On an iPhone or iPad, use Share, then **Add to Home Screen**. That works on a plain http address.
2. On Android, Chrome offers the full install only over https. Use [Tailscale](remote-access.md), or start Paddy with `--https` and accept the one-time warning.

You'll know it worked when Paddy has its own icon and opens with no browser bars.

## If the screen goes to sleep {#sleep}

1. Over https, Paddy asks the device to stay awake by itself. Use https if you can.
2. Otherwise set the device to never sleep in its own settings and keep it plugged in.

You'll know it worked when the screen stays lit overnight. Paddy's own screen saver still dims it and moves a clock around, on purpose.

## If numbers look wrong after a printer update {#firmware}

Printers sometimes change how they report data. Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with your model, the firmware version before and after, and which number looks wrong. That is the kind of change Paddy needs a fix for.

## If the printer did not accept a change {#not-accepted}

Temperature, fan and speed changes only work while the printer accepts commands from Paddy. Some Bambu Lab firmware only accepts them in Developer Mode, and we have not verified which of these controls work on a stock P1S with the current firmware. Status, the camera, the light and the AI do not depend on this.

You change a temperature, a fan or the speed, and the printer keeps its old setting. Paddy shows a notice with the printer's code, **0500 0500 0001 0007**. The printer's own wording is "MQTT Command verification failed". It means the printer rejected a command. There are two causes, and Paddy's notice says which one it is.

**The printer is busy starting a print.** While a job is being sent and prepared, the printer holds its temperatures. Paddy shows "busy starting a print". Wait until the print has started and try again.

**The printer's authorization check blocked it.** Bambu Lab firmware from 2025 refuses control commands that don't carry Bambu's own signature. Paddy's notice says "authorization check". It is not a wrong access code, and it is not something Paddy can fix. What still works: status, the camera, the light, pause, resume and stop, and your files and prints. What the printer may refuse: temperature, fan and speed commands sent as G-code.

Bambu Lab's documented way around the check is **Developer Mode**. It lives in the printer's WLAN settings and it is tied to the printer's LAN Only setting, which also cuts the printer off from Bambu Cloud. That means the Bambu Handy app can't reach the printer from outside your home while it is on. Paddy never asks you to change this, and it works fine with it left alone. Whether the trade is worth it is your call. The steps and the current wording are on Bambu Lab's page, [Enable Developer Mode](https://wiki.bambulab.com/en/knowledge-sharing/enable-developer-mode).

You'll know it worked when a temperature you set shows as the target a few seconds later and the notice is gone.

## If AI Watch does not work {#ai-watch}

The icon at the top right is gray with a slash, or Health says **Can't reach the AI**. Paddy could not get an answer from the address you typed. Open **Menu, AI Watch**, check the address, model and key, and tap **Look once now**. If Paddy and MaiPai Home run on different computers, check the tunnel. Every symptom, such as a refused key, an answer that is always **Unclear**, no light, or false alarms, has its own row in [Set up AI Watch](ai-watch.md#fix-a-problem).

## If the numbers are in the wrong unit or the clock is wrong {#units}

Paddy picks the unit and the clock from the country of the server's time zone. If the server sits in another country, or has no time zone set, the guess is wrong. Open **Menu, Display**, pick your country under **Region** and change **Temperature unit** or **Clock** by hand. You'll know it worked when the numbers change at once on every screen. See [Region and units](region-and-units.md).

## If the front page keeps saying wait or do not touch {#wait-cool}

The front page takes the hotter of the bed and the nozzle. Over 45°C (113°F) it says **Do not touch inside**. From 40 to 45°C (104 to 113°F) it says **Wait for plate to cool**. If the printer does not report a temperature, or is offline, Paddy acts as if it were hot, because it cannot tell. Check that the printer is online. The lines that tell you to reach in, such as **Remove the part**, appear when both readings are under 40°C (104°F).

## If there is no door tip {#door-tip}

Paddy picks the door tip from the filament the printer says is in use. A spool with no AMS tag, or a printer that does not say which slot is active, can leave Paddy without a material. It then falls back to the print file's filament list and the job's temperatures. If all of these are missing, no tip shows. Turn on **Print tips** in **Menu, Print tips** if they are off, and see [Materials](materials.md).

## If the Tab5 started in plain Pro {#tab5-safe-mode}

The Tab5 stopped working and restarted on its own, so it started in [safe mode](tab5-safe-mode.md). Your saved theme is still there. Open **Settings, Display** and tap the **Back to** button to return to it. If it happens again, check its power cable and try another USB-C cable.

## If the side columns look faded {#tab5-dim}

The Tab5 dims the left rail and the right column after 15 quiet seconds of a print, and a touch brings them back. To stop it, turn off **Dim side columns while active** in **Settings, Display**. See [Dim the side columns](tab5-dimming.md).

## If the Tab5 does not wake or does not follow the room {#tab5-camera-features}

Wake when near and Auto appearance both use the Tab5's front camera. If the page says **Restart the Tab5 to start the camera**, power it off and on. If the **Wake when near** row is missing, the camera could not start. Both are untested on a real Tab5. See [Camera and wake when someone is near](tab5-camera.md#wake-near) and [Choose a theme and appearance](tab5-themes.md).

## Still need help?

Open an [issue on GitHub](https://github.com/JesseWebDotCom/paddy/issues). Say your printer model, firmware version and what you saw. Leave out your access code.
