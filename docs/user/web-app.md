---
group: Set up
order: 50
---
# The web app

Open the server's address in any browser and you have Paddy. On a phone you can add it to the home screen so it opens like an app. Everything on this page works the same on a tablet, a computer or a wall screen.

## What you need

- The [Paddy server](server.md) running, and its PIN.
- A phone, tablet or computer on the same network.

## Open it on your phone

1. Open your phone's browser and type the address the server printed when it started, for example `http://192.0.2.10:8080`.
2. Type the PIN. Or tap **Ask a signed-in screen** and approve the phone from a screen that is already signed in (**Settings, Signed-in screens**).

You'll know it worked when the front page shows your printer's name. If it can't find Paddy, see [If my phone can't find Paddy](troubleshooting.md#phone-cant-find).

<figure class="shot">
<picture>
<source media="(prefers-color-scheme: dark)" srcset="../img/web-printing-phone-dark.png">
<img class="shot phone" src="../img/web-printing-phone-light.png" alt="Web app: front page on a phone held upright during a print, with the progress ring, time left, a picture of the plate and the Pause and Stop buttons">
</picture>
<figcaption>A phone held upright shows a tall layout. A wide screen shows a wide one.</figcaption>
</figure>

## Install it as an app {#install}

Installing gives Paddy its own icon and a full screen with no browser bars.

| Device | Steps |
|---|---|
| iPhone or iPad (Safari) | Tap Share, then **Add to Home Screen**. This works on a plain `http` address. |
| Android (Chrome) | Open the menu, then **Install app** or **Add to Home screen**. Chrome offers the full install only over https. |
| Computer (Chrome or Edge) | Click the install icon in the address bar. This needs https. |

For https, see [Set up a screen](clients.md) or [Away from home](remote-access.md). Phone alerts and keeping the screen awake also need https.

## The screens

The gear at the top right of the front page opens the **Menu**. Every screen has a **?** button in the top right corner that opens a short lesson about that screen.

![Web app: front page when the printer is idle, with Ready, a Find something to print button, status tiles and Filaments, Controls and Move buttons](../img/web-idle-light.png)

*The front page when nothing is printing. It names the next step.*

![Web app: the Menu screen, a grid of buttons including Print, Queue, Timelapse, Filaments, Alert people and Display](../img/web-settings-light.png)

*The Menu. Everything else in Paddy starts here.*

![Web app: the Filaments screen with each AMS slot as a spool in its real color, with the type and percent left; slot 3 is low](../img/web-filaments-light.png)

*Filaments shows each slot as a spool, with how much is left.*

| Menu item | What it does |
|---|---|
| Print, Queue, Find something to print, Model sites | Your library, files on the printer, the waiting list and where to find models. See [Print](printing.md). |
| Timelapse, Photos | Recordings, and pictures taken when a print ends. See [Library and timelapse](library-and-timelapse.md). |
| Device control, Move & extrude, Filaments | Temperatures, fans, speed, moving the head, and the spools. |
| History, Maintenance, Activity | Past prints and totals, upkeep reminders, and who changed what. |
| Alert people | Who gets phone alerts. See [Alerts](alerts.md). |
| Costs & timelapse, Display, Sounds & units | Prices, the theme and screen saver, tones and units. See [Using Paddy](using-paddy.md). |
| Printer & server, Signed-in screens | Versions and addresses, and the list of screens that can sign in. See [Security](security.md). |
| Clean screen, Help | Touch off for 30 seconds so you can wipe the display, and every lesson in one list. |

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say which device and browser you use.
