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

![Tab5: Pro dark Home saying Printing in green, the part growing in the printer picture, Pause and Stop buttons, and a 42 percent progress card.](../img/tab5-v7-home-printing.png)

*Home during a print: the progress bar fills the bottom card, with the layer, the finish time and the time left.*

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

You'll know it worked when the Tab5 shows your printer's front page. It keeps the Wi-Fi and the sign-in in its flash. To change them later, open **Settings, Printer & server**.

## Updates over Wi-Fi

The Tab5 gets updates from your Paddy server, not from the internet. A minute after it connects, and every 6 hours after that, it asks the server whether a newer build is ready. When one is, the **Firmware** row in Settings gets a badge. Open it and tap **Update**. See [Update the Tab5 firmware](tab5-firmware.md). The download resumes if the connection drops.

The server hands out whatever is in the `firmware` folder inside its data folder. To fill it, build the app image with `bash tab5/dev-flash.sh build` (it uses ESP-IDF 5.5.4) and run `tools/publish-firmware.sh`. The released `paddy-tab5.bin` is the USB install image, so don't copy it there. We don't have a one-step way for a release to reach your server yet.

## Use the Tab5

Home is the screen you will use most. The left rail takes you to Controls, Filament, Settings and Messages, and the right column shows the heaters, the humidity, Wi-Fi and the status at all times. Each part has its own page:

- [Read the Tab5 Home screen](tab5-home.md): the states, the details sheet and the buttons.
- [Use Controls on the Tab5](tab5-controls.md): temperatures, speed, fans, light and motion.
- [Check filament and humidity](tab5-filament.md): spool levels and the AMS humidity.
- [Choose a theme and appearance](tab5-themes.md): Pro, Playful and Detailed, and Dark, Light and Auto.
- [Dim the side columns](tab5-dimming.md): a calm Home during a long print.
- [Camera and wake when someone is near](tab5-camera.md): the live picture and the front camera.
- [Update the Tab5 firmware](tab5-firmware.md) and [Settings map](tab5-settings.md).
- [Safe mode](tab5-safe-mode.md): what happens after a crash.

Units follow your server's country: the temperature unit, the 12 or 24 hour clock and the date order. See [Region and units](region-and-units.md).

The Tab5 does most of what the web app does. It can't upload a file, paste a link or set up browser push alerts, because it has no files or browser to work from. It shows a QR code so you can do those on a phone.

## Sound

Open **Settings, Sounds & units**. **Sounds** has **Off**, **Alerts** (the default) and **All taps**. **Volume** is Low, Mid or High. **Quiet hours** let only the important tones through: failed, filament runout, the door and a refused command. The same page sets Celsius or Fahrenheit, a 12 or 24 hour clock and the **Time zone** the screens show. With none chosen, Paddy uses the zone of the first browser that signed in, then the server machine's.

## The clock screen

After a quiet while the Tab5 shows a clock screen instead of Home. It keeps the screen calm and shows the state.

![Tab5: the clock screen during a print, black, with the time 10:13 PM, Printing in green, 42 percent, a progress bar, the time left and Tap to wake.](../img/tab5-v7-clock-printing.png)

*During a print the clock screen shows progress.*

Open **Settings, Display**. **Start the clock screen after** is 1, 2, 5, 10, 15 or 30 minutes, or Never, and a running print waits at least 10 minutes. **Screen off after** turns the screen off after the time you pick (Never, 10, 30 or 60 minutes). **Saver brightness** is Low, Medium or High. The block of text moves a little every minute so no pixel stays lit. Tap the screen to wake it.

![Tab5: the clock screen with a problem: the time, then Nozzle covered and the progress bar in amber, 42 percent, the time left and Tap to wake.](../img/tab5-v7-clock-problem.png)

*A problem turns the title and the bar amber and says what is wrong.*

The Tab5's screen can't burn in for good, but it can keep a faint ghost of a picture that stays lit for hours. The clock screen is there to prevent that.

## Wake when near and Auto appearance

Both use the Tab5's front camera and are off until you turn them on. See [Camera and wake when someone is near](tab5-camera.md#wake-near) and [Choose a theme and appearance](tab5-themes.md).

## If something goes wrong

See [If the Tab5 keeps losing its connection](troubleshooting.md#tab5-connection) and [If the PIN doesn't work](troubleshooting.md#pin). The Tab5 shows one big message that says what is wrong, and it reconnects by itself.

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say what the Tab5 shows and which version is in **Settings, Printer & server**.
