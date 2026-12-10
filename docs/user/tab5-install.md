---
group: Set up
order: 70
type: how-to
audience: user
---
# Install Paddy on the M5Stack Tab5

Plug the Tab5 into your computer with USB, press **Install** in Chrome or Edge, and wait a few minutes. Then give it your Wi-Fi and sign it in. The [Tab5 guide](tab5-guide.md) has the whole story, including the other ways to install.

## What you need

- An M5Stack Tab5, the 5 inch 1280 by 720 model, with an ESP32-P4 chip of revision 1.x (the units sold in 2025).
- A USB-C cable that carries data, not only power.
- A computer with **Chrome** or **Edge**. Safari and Firefox can't talk to USB devices.
- The [Paddy server](server.md) running on your network.

## Install

1. Plug the Tab5 into your computer.
2. Put the Tab5 in download mode. M5Stack says to hold the power button until the green light blinks, then let go.
3. Press the button below. Pick the new USB serial port in the list. Press **Install** and wait until it says it is done.
4. Unplug the cable and power the Tab5 on.

<esp-web-install-button manifest="../firmware/manifest.json">
<button slot="activate" class="btn">Install Paddy on the Tab5</button>
<span slot="unsupported">This browser can't install over USB. Open this page in Chrome or Edge on a computer.</span>
<span slot="not-allowed">USB install needs a secure page. Open this page over https.</span>
</esp-web-install-button>

<script type="module" src="../firmware/ewt/install-button.js"></script>

You'll know it worked when the Tab5 restarts and shows the first-start page.

The installer files are part of this site, so the page loads nothing from other sites. The firmware is one file, [paddy-tab5.bin](../firmware/paddy-tab5.bin). Its SHA-256 is in [paddy-tab5.sha256](../firmware/paddy-tab5.sha256). The installer's **erase** box wipes the Tab5's flash, including M5Stack's demo app and any saved Wi-Fi. Leave it off to keep your settings when you reinstall. To put M5Stack's own software back, use M5Stack's tools.

## First start

1. Type your Wi-Fi name and password.
2. Pick **Use found server**, or type the server's address, for example `192.0.2.10:8080`.
3. Press **Save and connect**, then approve the Tab5 on a signed-in screen, or use the PIN.

The steps in full are in the [Tab5 guide](tab5-guide.md#first-start).

## What to know

- The Tab5 joins 2.4 GHz Wi-Fi.
- It talks to the server over plain http. An `https` server address isn't supported on the Tab5 yet.
- The theme is Light, Dark or Auto. Auto is light from 07:00 to 19:00 on the server's clock.
- Animations are small and can be switched off in **Menu, Display**.
- Nobody has measured the animation frame rate on a Tab5, so treat the animations as unproven.

## Still need help?

If the install stops, open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with the message the installer showed and your browser.
