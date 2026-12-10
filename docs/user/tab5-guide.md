---
group: Set up
order: 60
type: tutorial
audience: user
---
# Paddy on the M5Stack Tab5

The Tab5 is a 5 inch touch computer that makes a good wall screen for your printer. It has no web browser, so it runs its own Paddy app. You put the app on it once over USB. After that it opens Paddy every time it powers on.

> [!WARNING]
> **Know before you start.** The Tab5 app runs on the author's own Tab5. We haven't tried other Tab5 units, so expect rough edges and tell us what you find. The app is built for the Tab5 sold in 2025 (an ESP32-P4 chip, revision 1.x). A unit with a newer chip revision refuses this image and needs a separate build.

## What you need

- An M5Stack Tab5, the 5 inch 1280 by 720 model.
- A USB-C cable that carries data, not only power.
- A computer. For the browser installer it needs **Chrome** or **Edge**. Safari and Firefox can't talk to USB devices.
- The [Paddy server](server.md) running on your network.
- 2.4 GHz Wi-Fi. The Tab5 doesn't use the 5 GHz band.

![Tab5: dark theme, PRINTING in blue, 42 percent, time left and Ready by, a grid of four instruction cells, and Pause, Hold to stop and More buttons](../img/tab5-printing-dark.png)

*The front page during a print, in the dark theme, which is the default.*

## Put the app on the Tab5

There are three ways. Pick one.

### From your browser

1. Plug the Tab5 into your computer.
2. Put the Tab5 in download mode. M5Stack says to hold the power button until the green light blinks, then let go.
3. Open the [Tab5 installer](tab5-install.md) in Chrome or Edge and press **Install**. Pick the new USB serial port in the list.
4. Wait until it says it is done. Unplug the cable and power the Tab5 on.

### From a terminal

This needs [esptool](https://github.com/espressif/esptool) (`pip install esptool`). With the Tab5 in download mode:

```
bash tools/flash-tab5.sh
```

The script downloads the newest `paddy-tab5.bin` from the GitHub release, checks it against the release's checksum list, finds the Tab5 by asking each USB port for its chip, and writes only to a device that says it is an ESP32-P4. Use `--file paddy-tab5.bin` for a file you already have, or `--port` when it can't find the Tab5 by itself.

### Build it yourself

You need ESP-IDF 5.5.4 (the version the published image is built with) installed for the ESP32-P4, and an internet connection for the first build.

```
git clone https://github.com/JesseWebDotCom/paddy
cd paddy
IDF_PATH=$HOME/esp/esp-idf bash tab5/build.sh
```

This writes `docs/firmware/paddy-tab5.bin` and the installer's manifest. Then flash it with either method above.

You'll know it worked when the Tab5 restarts and shows the first-start page.

## First start

1. Type your Wi-Fi name and password.
2. If the Paddy server is on the same network, the Tab5 finds it and offers **Use found server**. If not, type the address, for example `192.0.2.10:8080`. The Tab5 talks plain http, so don't use a server started with `--https`.
3. Press **Save and connect**.
4. The Tab5 shows a 4-digit code. On a screen that is already signed in, open **Settings, Signed-in screens**, check that the code matches and tap **Approve**. Or tap **Use PIN instead** on the Tab5 and type the server's PIN on the number pad.

You'll know it worked when the Tab5 shows your printer's front page. It keeps the Wi-Fi and the sign-in in its flash. To change them later, open **Menu, Printer & server**.

## Updates over Wi-Fi

The Tab5 gets updates from your Paddy server, not from the internet. A minute after it connects, and every 6 hours after that, it asks the server whether a newer build is ready. When one is, the front page shows **Update ready, tap to install** and the **Printer & server** row in the Menu gets a dot. Tap it. The download resumes if the connection drops.

The server hands out whatever is in the `firmware` folder inside its data folder. To fill it, build the app image with `bash tab5/dev-flash.sh build` (it uses ESP-IDF 5.5.4) and run `tools/publish-firmware.sh`. The released `paddy-tab5.bin` is the USB install image, so don't copy it there. We don't have a one-step way for a release to reach your server yet.

## A tour of the screens

The front page has four pages. Swipe sideways, or tap a dot at the top, to move between them: status, printer, print and camera. **Pause**, **Hold to stop** and **More** stay at the bottom. [The front page](home-screen.md) explains every state, the instruction slots and the touch rules.

![Tab5: the printer page with a printer drawing, nozzle 215 C and bed 60 C marked hot, Light off, and speed, part fan and layer rows](../img/tab5-page-printer.png)

*Page 2 shows the printer, the live temperatures, the light and the speed.*

![Tab5: the print page with the plate picture of the model, its name, plate, filament, layers, parts and when it will be done](../img/tab5-page-print.png)

*Page 3 shows what is printing and when it will be done.*

The card at the top names the state in a big word and matches its color: blue for printing, amber for warming up or a warning, red for a failure, green for done.

![Tab5: dark theme, WARMING UP in amber with the nozzle at 215 C, the printer's own step Leveling the bed, four instruction cells, and Cancel and More](../img/tab5-warming.png)

*Warming up: the page shows the heater that is climbing and the printer's own step.*

![Tab5: READY with the plate at 42 C in amber, Cooling down, a Wait for the plate to cool cell, a Pick a file to print cell, and Library, Filaments and More](../img/tab5-ready-warm.png)

*Warm, 40 to 45 C (104 to 113 F): only the amber wait line shows, and no line tells you to reach in.*

![Tab5: READY with the nozzle at 80 C in red, Ready for your next print, and Wait for the plate to cool and Do not touch inside cells](../img/tab5-ready-hot.png)

*Hot, over 45 C (113 F): the page names the hotter part and asks you to wait.*

![Tab5: PAUSED in amber at 42 percent with time left, a grid of four instruction cells, and Resume, Hold to stop and More buttons](../img/tab5-paused.png)

*A paused print: Resume is the main button.*

![Tab5: DONE in green at 100 percent, a Remove the part row and a Clear the plate row, and Print again, Library and More buttons](../img/tab5-finished.png)

*A finished print on a cool plate: Paddy asks you to remove the part.*

![Tab5: DONE in green at 100 percent, Do not touch inside and Wait for the plate to cool rows, and Print again, Library and More buttons](../img/tab5-finished-hot.png)

*A finished print on a hot plate: Paddy asks you to wait and does not say to reach in.*

![Tab5: dark theme, FAILED in red at 42 percent with The nozzle is clogged, a Wait for the plate to cool row, and Print again, Library and More buttons](../img/tab5-error.png)

*A print that failed, with the printer's own message.*

When AI Watch has a doubt, the top card says **CHECK PRINT** or **PRINT FAILING**, and the small eye at the top right shows its state. Tap the eye to see the last look. See [AI Watch](ai-watch.md).

![Paddy on an M5Stack Tab5: CHECK PRINT in amber, with Possible spaghetti from AI Watch and a Pause and check row](../img/frame-tab5-warning.svg)

*An AI Watch warning on the Tab5, drawn by the Tab5 simulator.*

![Tab5: PRINT FAILING in red with Spaghetti detected, a Stop the print row, an AI sees a failure row, and a red Hold to stop button](../img/tab5-ai-error.png)

*AI Watch error: three agreeing looks say the print is failing.*

![Tab5: the AI Watch sheet saying Can't reach the AI, with the last look, how long ago, how often, which model, and a Close button](../img/tab5-ai-sheet-down.png)

*When the AI does not answer, the AI Watch sheet says so and shows the last look it got.*

![Tab5: the Health page with rows for filament left, AMS humidity, the camera and the light, each with a colored dot and one line of what to do](../img/tab5-health.png)

*Health lists what Paddy can check before and during a print.*

![Tab5: the Filaments page with four AMS slots drawn as spools, with the type, percent left and grams, and In use and Low badges](../img/tab5-filaments.png)

*The Filaments page: color, type, how much is left and which spool is in use.*

![Tab5: the Find something to print page with QR codes for MakerWorld, Printables, Thingiverse, Thangs, a web search and Send it to Paddy](../img/tab5-find-qr.png)

*Scan a code with your phone to find a model, then scan the last one to send the file.*

![Tab5: the Menu, a grid of buttons for Find models, Library, Queue, History, Photos, Timelapse, Maintenance, Filaments, Health and more](../img/tab5-settings.png)

*The Menu opens every other page.*

The Tab5 can also show a dark theme. Dark is the default.

![Tab5: dark theme, PRINTING in blue, 42 percent, time left and Ready by, a grid of four instruction cells, and Pause, Hold to stop and More buttons](../img/tab5-printing-dark.png)

*The front page during a print, in the dark theme, which is the default.*

![Tab5: dark theme, CHECK PRINT in amber with Possible spaghetti, a Pause and check row, an AI Watch saw a problem row, and an orange Pause button](../img/tab5-warning-dark.png)

*The same warning in the dark theme.*

![Tab5: dark theme, PRINT FAILING in red with Spaghetti detected, Stop the print and Do not touch inside rows, and a red Hold to stop button](../img/tab5-error-dark.png)

*An AI Watch error in the dark theme.*

![Tab5: dark theme, PRINTING at 42 percent with Ready by shown on a 24 hour clock and the nozzle at 419 F](../img/tab5-units-f-24h.png)

*Units follow the server's region: this one is set to Fahrenheit and a 24 hour clock.*

Units follow your server's country: the temperature unit, the 12 or 24 hour clock and the date order. See [Region and units](region-and-units.md).

The Tab5 does most of what the web app does. It can't upload a file, paste a link or set up browser push alerts, because it has no files or browser to work from. It shows a QR code so you can do those on a phone. It can't play a timelapse or schedule a queued print yet. See the [library page](library-and-timelapse.md) for what each part does.

## Sound

Open **Menu, Sounds & units**. **Sounds** has **Off**, **Alerts** (the default) and **All taps**. **Volume** is Low, Mid or High. **Quiet hours** let only the important tones through: failed, filament runout, the door and a refused command. The same page sets Celsius or Fahrenheit, a 12 or 24 hour clock and the **Time zone** the screens show. With none chosen, Paddy uses the zone of the first browser that signed in, then the server machine's.

## The clock screen

![Tab5: the clock screen, mostly black, with the time, COOLING DOWN in blue, the nozzle temperature and the words Tap to wake in the top left](../img/tab5-saver.png)

*The clock screen keeps the screen quiet and shows the state.*

![Tab5: the same clock screen with its block of text moved toward the middle of the screen, still showing the time and COOLING DOWN](../img/tab5-saver-moved.png)

*The block moves a little every minute so no pixel stays lit.*

Open **Menu, Display**. **Start the clock screen after** is 1, 2, 5 (the default), 10, 15 or 30 minutes, or Never, and a running print waits at least 10 minutes. The block of text moves to a new spot every 30 to 60 seconds. **Saver brightness** is Low, Medium or High. **Screen off after**, counted from when the clock screen starts, is Never, 10, 30 (the default) or 60 minutes. A touch wakes the screen and does nothing else. The clock screen shows the state, and during a print the percent done and time left. A warning tints it amber and says what to look at.

![Tab5: the clock screen during a print with the time, PRINTING, 42 percent, time left, a progress bar and a Do not touch inside line](../img/tab5-saver-printing.png)

*During a print the clock screen shows progress.*

![Tab5: the clock screen on an amber background with CHECK PRINT, 42 percent, time left and the line Possible spaghetti, tap to look](../img/tab5-saver-warning.png)

*A warning tints the clock screen and says what to look at.*

The clock screen is there for a reason. The Tab5's screen can't burn in for good, but it can keep a faint ghost of a picture that stays lit for hours.

## Wake when someone is near {#wake-near}

<span class="tag untested">Untested</span> The Tab5 can light its screen when someone walks up, using its own front camera. It is off until you turn it on. We have not run it on a real Tab5 yet. The motion rules ran in our tests on made-up pictures, and the screens ran in the simulator.

Open **Menu, Wake when near**. The page says what the switch does: "Uses the Tab5's front camera on the Tab5 only. Pictures are never saved or sent." Turn on **Wake when someone is near**.

![Tab5: the Wake when near page with the switch on, Low, Medium and High, and a Test it button](../img/tab5-wake-near.png)

*Wake when near uses the Tab5's front camera and never saves a picture.*

Once it is on:

- While the screen is off or on the dim saver, the Tab5 looks through the front camera about twice a second. It works out how much of the view changed, and nothing else.
- A little motion, such as someone passing by, lifts a dark screen to a dim glow, about 15 percent of full brightness.
- A touch lights the screen fully. So does a lot of motion at once, or motion that keeps going for about 4 seconds.
- With no motion for the **Start the clock screen after** time (5 minutes if that is Never), a glowing screen goes dark again.
- A finished print, a failure, a runout, an open door and the plate question still wake the screen, as before.
- When the screen is on, the camera is off. The **Test it** screen is the one time it looks while the screen is on.

**Sensitivity** is Low, Medium (the default) or High. Low needs a big change in front of the Tab5. High notices a wave of the hand. Pick Low if a TV or a pet keeps waking the screen.

**Test it** opens a screen with a live bar. Walk in front of the Tab5 and watch it move. The line on the bar is where the screen starts to glow, and a full bar wakes it. The screen shows no picture, and none is kept.

The setting is saved on your server, so it is the same on every screen. The web app's **Display** screen has the same switch and sensitivity. Change either one and the other follows. If your server is older and does not know this setting, the Tab5 keeps it for itself.

If the Tab5 says **Restart the Tab5 to start the camera**, power it off and on. The camera needs memory that is only free at start-up, so the first time you turn the setting on it may ask for this. If the camera cannot start at all, the **Wake when near** row is hidden. The Tab5 notes why in its log, and it tries again after a software update. See [Privacy](privacy.md#front-camera) for exactly what the camera does and does not do.

## Light and dark by the room (Auto appearance) {#auto-appearance}

<span class="tag untested">Untested</span> With **Theme** set to **Auto**, the Tab5 goes dark in a dark room and light in a bright one, and it turns its backlight down in a dim room. The Tab5 has no light sensor, so it uses its front camera as one. We have not run this on a real Tab5. The rules ran in tests on made-up brightness numbers and the screens ran in the simulator. The brightness levels where the screen turns dark are guesses that need tuning on a real unit.

To set it up, open **Menu, Display**, choose **Auto** in the Theme row, then tap **Auto settings**. The page says: "Uses the Tab5's front camera on the Tab5 only. Pictures are never saved or sent."

How Auto decides:

- The camera gives one number: how bright its picture is on average. Nothing else is read from the picture, and no picture is kept.
- If **Wake when someone is near** is on and the screen is dim, the number comes from the pictures the camera already looks at, about every 10 seconds. Otherwise the Tab5 takes one short look about every 45 seconds, only while Theme is Auto. With the screen off it does not look for Auto at all.
- The last five numbers are averaged, dropping the highest and the lowest, so a shadow or a flickering lamp does not change anything.
- The screen turns dark below a low level and light again above a higher one. Between the two levels nothing changes. It never switches twice within 2 minutes. The change fades over about half a second.
- **Auto brightness** (on by default) lets the backlight follow the room too, in small steps, and never below 25 percent. The saver's own levels still apply while the saver is up.
- If the camera cannot be used, or no number has come for 10 minutes, Auto goes by the clock instead: dark from 19:00 to 07:00 on your server's time zone. Change the two hours under **Dark hours** on the same page.

The Tab5 starts its camera at start-up when Theme is Auto, even if Wake when someone is near is off. If the page says **Restart the Tab5 to start the camera**, power it off and on.

Auto brightness and the dark hours are saved on your server, so they are the same on every screen, and the web app's **Display** screen shows them too. The choice of Light, Dark or Auto stays on each screen. On the web app, Auto follows your device's own light or dark setting. See [Privacy](privacy.md#front-camera) for what the camera does and does not do.

## If something goes wrong

See [If the Tab5 keeps losing its connection](troubleshooting.md#tab5-connection) and [If the PIN doesn't work](troubleshooting.md#pin). The Tab5 shows one big message that says what is wrong, and it reconnects by itself.

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say what the Tab5 shows and which version is in **Menu, Printer & server**.
