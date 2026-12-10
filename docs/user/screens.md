---
group: Hardware and screens
order: 210
type: reference
audience: user
---
# Screens

Paddy runs on the M5Stack Tab5 and in a web browser. We list only what we have run. Everything else is marked Untested, which means it may work, partly work or not at all.

## M5Stack Tab5

| Hardware | Status | What we ran on it |
|---|---|---|
| Tab5 V2 (ESP32-P4 chip revision 1.3, ST7123 display) | Tested | The author's own unit: installing over USB, joining Wi-Fi, finding the server and signing in, the home, filaments, camera, settings and Find screens, the light, sounds, the screen saver, and updating over Wi-Fi from the server. |
| Tab5 V1 (older board) | Untested | Paddy was never run on it. The display and touch parts differ, so it may not start. |
| Other ESP32-P4 boards and other touch screens | Not supported | The firmware is written for the Tab5's own screen, touch, speaker and Wi-Fi hardware. You can build it from source for another board at your own risk. See [the Tab5 guide](tab5-guide.md). |

Some Tab5 parts have been tried only briefly or not on the device yet. The [Tab5 guide](tab5-guide.md) says which.

## Web browsers

| Browser or device | Status | What we ran |
|---|---|---|
| Safari on iPhone | Tested | The author uses the web app on an iPhone. |
| Safari on a Mac | Tested | The author uses the web app on a Mac. |
| Chrome (headless) | Tested | Used to take the screenshots in these docs, at desktop and phone width, in light and dark. |
| Chrome and Edge on a computer, Firefox | Untested | Expected to work, because the web app uses standard browser features, but we haven't tried them. |
| Chrome on Android, Safari on iPad | Untested | Not tried. |

## Install as an app, and wall tablets

| Setup | Status | Notes |
|---|---|---|
| Install on a phone or tablet (Add to Home Screen, or Install app) | Untested | The steps are on the [web app page](web-app.md). We haven't confirmed them on a device. |
| A wall tablet with a browser in kiosk mode | Untested | Any tablet with a modern browser should show the page. The [screens page](clients.md) has setup tips, which we haven't tried on a real wall tablet. |

## Tell us it works

Did Paddy work on a screen that isn't marked Tested? Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with the device, the browser or board version and what you saw, so we can move it out of Untested. Please leave out your printer's address and access code.

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and say which device and browser you used.
