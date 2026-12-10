---
group: Set up
order: 50
type: how-to
audience: user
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

![Paddy's web app on an iPhone held sideways: READY with the plate still hot, in red](../img/frame-iphone-ready-hot.svg)

*A hot plate on an iPhone held sideways, drawn from the demo.*

The page is drawn for a wide screen, so hold a phone sideways. On a tablet or a computer it fills the window.

![Web app: an iPhone held sideways, dark theme, PRINTING at 41 percent with time left, four instruction cells and Pause, Hold to stop and More buttons](../img/web-phone-printing-dark.png)

*The same page in the dark theme.*

## Install it as an app {#install}

Installing gives Paddy its own icon and a full screen with no browser bars.

| Device | Steps |
|---|---|
| iPhone or iPad (Safari) | Tap Share, then **Add to Home Screen**. This works on a plain `http` address. |
| Android (Chrome) | Open the menu, then **Install app** or **Add to Home screen**. Chrome offers the full install only over https. |
| Computer (Chrome or Edge) | Click the install icon in the address bar. This needs https. |

For https, see [Set up a screen](clients.md) or [Away from home](remote-access.md). Phone alerts and keeping the screen awake also need https.

## The front page

The front page has four pages: status, printer, print and camera. Swipe sideways, tap a dot, tap an edge arrow, or press the arrow keys. **Pause**, **Hold to stop** and **More** stay at the bottom. The web app and the Tab5 show the same states, words and instruction slots. See [The front page](home-screen.md).

![Web app: light theme, PRINTING at 41 percent with time left and Ready by, a grid of four instruction cells, and Pause, Hold to stop and More](../img/web-home-printing-light.png)

*The same page in the light theme.*

![Web app: READY with the plate at 77 F, Ready to print, a Pick a print row, a Safe to touch row, and Library, Filaments and Controls](../img/web-home-ready-light.png)

*Ready and cool: the page says it is safe to touch.*

![Web app: CHECK PRINT in amber with Possible spaghetti, a Pause and check row, and an amber AI Watch icon at the top right](../img/web-home-ai-warning-light.png)

*AI Watch warning on the web.*

![Web app: page 4, the camera, a live picture of the model on the plate, with arrows to the other pages and Pause, Hold to stop and More](../img/web-page-camera-light.png)

*Page 4 on the web is the camera.*

The icon at the top right is AI Watch. Tap it for the last look. See [AI Watch](ai-watch.md).

The other pages and states look like this. The same words and colors are on the Tab5.

![Web app: page 2, the printer, with the plate drawing, Nozzle and Bed marked hot, Light on, and speed, part fan and Wi-Fi rows](../img/web-page-printer-light.png)

*Page 2 on the web.*

![Web app: page 3, the print, with a picture of the model, its name, filament, layers, nozzle size and start time](../img/web-page-print-light.png)

*Page 3 on the web.*

![Web app: PAUSED in amber at 52 percent with time left, a grid of four instruction cells, and Resume, Hold to stop and More](../img/web-home-paused-light.png)

*A paused print on the web.*

![Web app: DONE in green with 200 layers printed, a Remove the part row, a Clear the plate row, and Print again and Library](../img/web-home-finished-cool-light.png)

*A finished print on a cool plate.*

![Web app: DONE in green with 200 layers printed, a Do not touch inside row, a Wait for plate to cool row, and Print again and Library](../img/web-home-finished-hot-light.png)

*A finished print on a hot plate.*

![Web app: READY with the plate temperature in red, Ready for your next print, Cooling down, and Pick a print and Do not touch inside cells](../img/web-home-ready-hot-light.png)

*Hot, over 45 C (113 F): the red reading shows and nothing tells you to reach in.*

![Web app: FAILED in red at 63 percent with Print failed and Stopped at 63%, a Check plate and nozzle row, and Print again and Library](../img/web-home-error-light.png)

*A failed print on the web.*

AI Watch and the safety checks use the same card:

![Web app: PRINTING at 42 percent with an AI Watch is on cell that says the last check was a moment ago](../img/web-home-ai-watching-light.png)

*AI Watch is on and the last look was fine.*

![Web app: dark theme, CHECK PRINT in amber with Possible spaghetti, a Pause and check row, and a white Pause button](../img/web-home-ai-warning-dark.png)

*The same warning in the dark theme.*

![Web app: PRINTING at 41 percent with a Can't reach the AI cell that says AI Watch is not looking, and an amber icon at the top right](../img/web-home-ai-down-light.png)

*When the AI does not answer, a cell says so and nothing else changes.*

![Web app: CHECK PRINTER in red with Nozzle 545 F is 117 F above target, a Go look at the printer row, and Pause and Hold to stop](../img/web-home-safety-heat-light.png)

*The heat watchdog: no AI is involved, only the printer's own numbers.*

Tap **More** for the less common buttons, and a temperature for its sheet:

![Web app: the More sheet open over the print page with Skip part, Details, Controls and Filaments](../img/web-sheet-more-light.png)

*The More sheet holds the less common buttons.*

![Web app: the Nozzle temperature sheet with Off, PLA, PETG, ABS, ASA and TPU presets in F, a stepper at 428 F, and Cancel and Set](../img/web-sheet-temperature-light.png)

*The temperature sheet on the web.*

After a few minutes untouched, the clock screen takes over:

![Web app: the clock screen on a dark background with the time, PRINTING, 41 percent, time left, a progress bar and a Do not touch inside line](../img/web-saver-clock-dark.png)

*The clock screen on the web.*



## The Menu

The gear at the top right of the front page opens the **Menu**. Every screen has a **?** button in the top right corner that opens a short lesson about that screen.

![Web app: the Menu, a grid of buttons including Print, Queue, Timelapse, Filaments, AI Watch, Health, Display and Sounds and units](../img/web-screen-menu-light.png)

*The Menu.*

![Web app: the Display page with Theme, Start the clock screen after, Screen off after, Saver brightness, Region and Temperature unit rows](../img/web-screen-display-light.png)

*Display holds the theme, the clock screen and the region.*

| Menu item | What it does |
|---|---|
| Print, Queue, Find something to print, Model sites | Your library, files on the printer, the waiting list and where to find models. See [Print](printing.md). |
| Timelapse, Photos | Recordings, and pictures taken when a print ends. See [Library and timelapse](library-and-timelapse.md). |
| Device control, Move & extrude, Filaments | Temperatures, fans, speed, moving the head, and the spools. |
| History, Maintenance, Activity | Past prints, print hours and success rate, upkeep reminders, and who changed what. |
| Alert people | Who gets phone alerts. See [Alerts](alerts.md). |
| Costs & timelapse, Display, Sounds & units | Prices, the theme, the clock screen, the region, tones and units. See [Using Paddy](using-paddy.md). |
| AI Watch, Health | Set up the AI that watches the camera, and see what Paddy checked before and during a print. See [AI Watch](ai-watch.md) and [Health](health.md). |
| Printer & server, Signed-in screens | Versions and addresses, and the list of screens that can sign in. See [Security](security.md). |
| Clean screen, Help | Touch off for 30 seconds so you can wipe the display, and every lesson in one list. |

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say which device and browser you use.
