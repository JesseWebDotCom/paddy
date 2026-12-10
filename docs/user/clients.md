---
group: Set up
order: 40
type: how-to
audience: user
---
# Set up a screen

A screen shows Paddy and sends your taps to the server. Any device with a web browser works. The M5Stack Tab5 has no browser, so it runs its own app.

## What you need

- The [Paddy server](server.md) running, and its PIN.
- The screen on the same network as the server.

| Screen | What you do |
|---|---|
| Phone, tablet, old iPad or computer | Open the server's address in a web browser. No install needed. See [Web app](web-app.md). |
| M5Stack Tab5 | Put the Paddy app on it over USB. See the [Tab5 guide](tab5-guide.md). |

## Sign in

Open the address of the machine running Paddy, for example `http://192.0.2.10:8080`. Type the PIN once. Or tap **Ask a signed-in screen** and approve it from a screen that is already signed in. The device remembers the sign-in. See [Security](security.md) to find the PIN or remove a screen.

You'll know it worked when the front page shows your printer's name and **Online**.

## Use https

Browsers allow some features, such as the full app install, the offline copy and keeping the screen awake, only on https. Three ways to get it:

- Use [Tailscale](remote-access.md). It gives you an https address with one command.
- Start Paddy with `--https`. It makes its own certificate, and each browser warns once. Accept the warning.
- Give Paddy a certificate: `./paddy --cert cert.pem --key key.pem`.

## A screen on the wall

1. Install Paddy as an app on an old tablet (see [Web app](web-app.md#install)).
2. In the tablet's settings, set the screen to never sleep. Over https, Paddy asks the device to stay awake by itself.
3. Plug the tablet into power.

Paddy has its own screen saver that dims the screen and moves a clock around, so the picture doesn't sit still for hours. See [Using Paddy](using-paddy.md).

Which devices and browsers we have tested is on the [Screens](screens.md) page.

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and say which device and browser you used.
