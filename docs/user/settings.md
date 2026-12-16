---
group: Hardware and screens
order: 230
type: reference
audience: user
---
# Settings

Every setting you can change in Paddy is in one of three places: the **Menu** on a screen (the web app or the Tab5), the options you give the server when it starts, or the file `/etc/paddy.env`. This page lists all of them. <span class="tag untested">Untested</span> We wrote it from the code. We have not walked through each screen on a real device.

Open the Menu with the gear in the top bar of the front page.

## Two kinds of setting

- **Saved on the screen.** Theme, sounds, the screen saver and the other display choices belong to the one screen you set them on. Changing them on your phone does not change the Tab5. The web app keeps them in the browser, and the Tab5 keeps them in its own memory.
- **Saved on the server.** Costs, the timelapse switch, the light timer, the time zone, the model sites, Print tips, Wake when someone is near, and the Tab5's Auto brightness and dark hours are the same on every screen. Change one anywhere and every screen follows.

## Display

Menu, **Display**.

| Setting | Where | Choices and default | What it does |
|---|---|---|---|
| Appearance | Web and Tab5 | Dark, Light, Auto. Default: Dark. | Picks the brightness of the colors. Auto follows the device's own light or dark setting on the web. On the Tab5 it follows the room's brightness, seen through the front camera, and goes by the clock when no camera works. See [Auto appearance](#auto-appearance). |
| Theme | Tab5 only | Pro, Playful, Detailed. Default: Pro. | Picks the layout and style. See [Choose a theme and appearance](tab5-themes.md). |
| Dim side columns while active | Tab5 only | On or off. Default: on. | Calms the left rail and the right column after 15 quiet seconds of a print. See [Dim the side columns](tab5-dimming.md). |
| Start the clock screen after | Web and Tab5 | 1, 2, 5, 10, 15 or 30 minutes, or Never. Default: 5 minutes. | Starts a dim clock after this long without a touch. While a print runs it waits at least 10 minutes. It never starts over the camera, a message, help or an alert. The first touch wakes it and presses nothing. |
| Screen off after | Web and Tab5 | Never, 10, 30 or 60 minutes. Default: 30 minutes. | Turns the screen dark this long after the saver starts. During a print the saver stays dim and the screen does not go dark. |
| Saver brightness | Web and Tab5 | Low, Medium, High. Default: Medium. | How bright the saver clock is. On the Tab5 these are 5, 12 and 25 percent of full brightness. |
| Glow by status | Web and Tab5 | On or off. Default: off. | Tints the screen with the status color. See [Status colors, sounds and poses](status-colors-sounds-and-poses.md). |
| Animations | Web and Tab5 | On or off. Default: on. | Turns the motion on screen on or off. |
| Use my learned finish times | Web and Tab5 | On or off. Default: off. | Corrects **Ready by** using how long your last 10 finished prints (20 minutes or more) took compared with the printer's estimate. It needs 5 prints and never changes the last 20 minutes. Off shows the printer's own estimate. |
| Show camera on home | Tab5 only | On or off. Default: off. | Opens the Tab5 front page on the camera instead of the plate picture. The camera is one tap away either way. |

## Wake when someone is near {#wake-near}

Web: Menu, **Display**. Tab5: Settings, then More, **Wake when near**. <span class="tag untested">Untested</span> The server keeps these two, in `settings.json`, and the Tab5 follows the server. The camera is on the Tab5 and stays there. See [Camera and wake when someone is near](tab5-camera.md#wake-near) and [Privacy](privacy.md#front-camera).

| Setting | Where | Choices and default | What it does |
|---|---|---|---|
| Wake when someone is near | Web and Tab5 | On or off. Default: off. | The Tab5 looks through its front camera while its screen is off, dim or on the idle screen. A little motion lifts a dark screen to a dim glow. A touch, or a lot of motion, lights it fully. It reads: "Uses the Tab5's front camera on the Tab5 only. Pictures are never saved or sent." The web app shows this note too, and says it applies to the Tab5. |
| Sensitivity | Web and Tab5 | Low, Medium, High. Default: Medium. | How much of the view has to change. Low needs a big change, High notices a wave of the hand. |
| Test it | Tab5 only | A screen, not a setting. | Shows a live bar of how much the camera sees change. It shows no picture. |

## Auto appearance {#auto-appearance}

Web: Menu, **Display**. Tab5: Settings, **Display**, choose **Auto** in the Appearance row, then **Auto settings**. <span class="tag untested">Untested</span> The server keeps these two settings, in `settings.json`, and the Tab5 follows the server. The camera is on the Tab5 and stays there. See [Choose a theme and appearance](tab5-themes.md) and [Privacy](privacy.md#front-camera).

| Setting | Where | Choices and default | What it does |
|---|---|---|---|
| Auto brightness | Web and Tab5 | On or off. Default: on. | With Appearance on Auto, the Tab5's backlight follows the room's brightness, never below 25 percent. The saver's own levels still apply. It reads: "Uses the Tab5's front camera on the Tab5 only. Pictures are never saved or sent." The web app shows this note too, and says it applies to the Tab5. |
| Dark hours (From, To) | Web and Tab5 | Two different hours. Default: 19:00 to 07:00. | The hours the Tab5 is dark when its Appearance is Auto and its front camera cannot be used. The window can cross midnight. It uses your server's time zone. |

With Wake when someone is near off, Auto takes one short look about every 45 seconds, and only while Theme is Auto. The Theme choice itself is not saved on the server.

## Sounds and units

Menu, **Sounds & units**.

| Setting | Where | Choices and default | What it does |
|---|---|---|---|
| Sounds | Web and Tab5 | Off, Alerts, All taps. Default: Alerts. | Off is mute. Alerts plays a tone for each printer event. All taps adds a tick on every button. |
| Volume | Web and Tab5 | Low, Mid, High. Default: Mid. | Changing it plays a sample. On the Tab5, Low is 35 percent, Mid 65 and High 100. |
| Quiet hours | Web and Tab5 | On or off, with a From and a To hour. Default: off, 22:00 to 07:00. | Only error tones play inside this window. |
| Temperature | Web and Tab5 | Auto, °C or °F. Default: Auto. | The unit shown for the nozzle, bed and chamber. Auto follows the server's Region and units setting. A Tab5 always follows the server. |
| Clock | Web and Tab5 | Auto, 12 h or 24 h. Default: Auto. | How times show on screen, such as "Ready by". Auto follows the server's region. |

The server's own region, temperature unit, clock, date order and weight setting are under Menu, **Display**. See [Region and units](region-and-units.md).

## Costs, light, timelapse and time zone {#server-side}

Web: Menu, **Costs & timelapse**. Tab5: Menu, **Costs**. These are saved on the server, so every screen shows the same values. The server keeps them in `settings.json` in its data folder.

| Setting | Where | Choices and default | What it does |
|---|---|---|---|
| Filament per kg | Web and Tab5 | 0 to 10000. Default: 0 (off). | The price of a kilogram of filament. At 0 Paddy shows no filament cost. |
| Power per kWh | Web and Tab5 | 0 to 100. Default: 0 (off). | The price of electricity. At 0 Paddy shows no power cost. |
| Printer watts | Web and Tab5 | 0 to 5000, in steps of 10. Default: 100 W. | The average power the printer uses while it prints. |
| Currency | Web and Tab5 | $, € or £. Default: $. | The symbol next to the costs. |
| Timelapse | Web and Tab5 | On or off. Default: off. | Keeps the camera on during prints and records a timelapse. See [Library and timelapse](library-and-timelapse.md). |
| Turn the light off after | Web and Tab5 | 1, 5, 10, 15 or 30 minutes, or Never. Default: 5 minutes. | The server turns the chamber light off once the printer has stopped printing, heating and moving the toolhead for this long. It waits while someone has the camera open. |
| Time zone | Web (Costs & timelapse) and Tab5 (Sounds & units) | A zone name such as `America/New_York`. Default: automatic. | Sets the clock, "Ready by" and quiet hours on every screen. Automatic uses the zone the first signed-in browser reported, then the server's own zone. On the Tab5 you step through the zones and it shows "Set on the server". |

If a number is out of range, the screen says "Those numbers are out of range." Enter a value inside the range above and save again. If a time zone is not known, it says "That time zone is not known." Pick one from the list.

## AI Watch {#ai-watch}

Menu, **AI Watch**. These are saved on the server. The full guide is [Set up AI Watch](ai-watch.md).

| Setting | Choices and default | What it does |
|---|---|---|
| Watch my prints | On or off. Default: off. | Turns AI Watch on. |
| Vision model | MaiPai Home, Any OpenAI-compatible server, or Anthropic. | Where Paddy sends the camera picture. |
| URL, Model, Key | Text. | The address, the model's name and the key. The key stays on the server and is never shown again. |
| Look every | 1, 3, 5, 10 or 15 minutes. Default: 3. | How often it looks during a print. |
| Alert me on | A warning, or Only failing. Default: A warning. | Whether warnings alert you, or only errors. |
| Pause my prints | On or off. Default: off. | Lets AI Watch send one Pause when an error is confirmed. You must type `pause my prints` to turn it on. |
| Token for AI programs | Show, or make a new one. | The password for [MCP](ai-watch.md#let-an-ai-agent-watch-too-through-mcp). |

## Pictures of prints {#pictures}

The picture of a print comes from the first of three places, in this order. First, the picture the slicer saved inside the file, unless it is blank. Second, for a file from MakerWorld that has no usable picture, the model's cover on MakerWorld, if **Look up pictures on MakerWorld** is on. Third, a picture Paddy draws itself from the file: its model, or for a sliced file the printer's toolpath, in the filament's color. While a print runs, the front page shows the plate picture the printer reports, never the MakerWorld cover, because that cover is not the plate on the bed. The web app and the Tab5 use the same picture. If the file has none of these, there is no picture and the screens show none.

Web: Menu, **Display**, **Look up pictures on MakerWorld**. It is on by default and saved on the server. When it is on, Paddy asks Bambu's public design service for the cover once per model, with no account and no cookie, and keeps the answer in the data folder. Turn it off and Paddy never contacts it. The Tab5 follows the server's choice and has no switch of its own. <span class="tag untested">Untested</span> The cover lookup was tried against the real service once, by hand. The Tab5 has not shown a drawn picture or a cover yet.

## Print tips {#print-tips}

![Web app: the Print tips page with a switch to show print tips and a row to show hidden start cards again](../img/web-screen-tips-light.png)

*Print tips can be turned off.*

Web: Menu, **Print tips**. Tab5: Menu, **Print tips**. Both are saved on the server, so every screen follows. <span class="tag untested">Untested</span> The screens ran in tests and the simulator, and we have not seen them on a real Tab5.

| Setting | Where | Choices and default | What it does |
|---|---|---|---|
| Show print tips | Web and Tab5 | On or off. Default: on. | Shows advice for the material you print: a card on the start sheet, a small chip on the print screen and a **Print tips** button under each spool. Off hides all of it. |
| Start cards hidden | Web and Tab5 | A list of materials. Default: none. | On the start card, **Don't show again for this material** hides that card for that material. The chip and the Print tips buttons stay. **Show them again** clears the list. |

The tips come from [the Materials guide](materials.md). A tip shows only for a material Paddy knows. An older server that does not keep the setting shows no tips.

## Printer videos {#videos}

Web only: Menu, **Timelapse**, then **Settings**. <span class="tag untested">Untested</span> The printer's own timelapse videos (the P1S writes MP4 files to its SD card) can be copied to the server.

| Setting | Where | Choices and default | What it does |
|---|---|---|---|
| Download printer videos | Web only | On or off. Default: off. | Copies the printer's videos to the server when a print ends and when the server starts. |
| Delete the printer's copy | Web only | On or off. Default: off. | Removes the printer's copy after a good download. |
| Keep videos for | Web only | 7 days, 30 days, 90 days, Forever. Default: 30 days. | Removes copies older than this. Forever keeps them. |
| Size limit | Web only | 2 GB, 10 GB, 50 GB, None. Default: 2 GB. | Caps the total size of the copies. |

## Model sites

Web only: Menu, **Model sites**. This is the list on the Find page and the only places Paddy downloads model files from. You can have up to twelve sites. Each needs a name of up to 24 characters and a link that starts with `https` and uses the site's name, not a number address. If a link is not accepted, the screen says why. Fix the link and tap **Add** again. **Back to the standard list** removes your changes. The Tab5 shows the same list but does not edit it. See [Privacy](privacy.md) for what a download sends.

## Network, printer and people

| Setting | Where | Choices and default | What it does |
|---|---|---|---|
| Wi-Fi name and password | Tab5 only | Typed on the Tab5. | How the Tab5 joins your network. Open it with the Wi-Fi icon in the top bar. The web app uses your phone's own Wi-Fi. |
| Server address | Tab5 only | An address such as `192.0.2.10:8080`. Default: found by name on the network. | Where the Tab5 finds the server. If the server moves, the Tab5 switches to the one it finds. See [Set up the server](server.md). |
| Alert people | Web and Tab5 | A list of people, each with ways to reach them. | Who gets a message when a print finishes or fails. See [Alerts](alerts.md). |
| Signed-in screens | Web and Tab5 | Approve, deny, remove, full control or view only. | Who can use Paddy. See [Security and sign-in](security.md). |
| Tab5 software update | Web and Tab5 (Printer & server) | Check and install. | Installs a Tab5 build from your own server only. See [Install Paddy on the M5Stack Tab5](tab5-install.md). |

## Server options {#server-options}

Set these as flags when you start the server, or as variables in `/etc/paddy.env`. A flag wins over a variable. The example file is `deploy/paddy.env.example`.

| Option | Variable | Default | What it does |
|---|---|---|---|
| `-printer` | `PADDY_PRINTER_IP` | none | The printer's address on your network. |
| `-serial` | `PADDY_SERIAL` | none | The printer's serial number. |
| `-code` | `PADDY_ACCESS_CODE` | none | The printer's LAN access code. |
| `-model` | `PADDY_MODEL` | P1S | The printer model. An unknown model stops the server and lists the ones it knows. |
| `-name` | `PADDY_NAME` | the model | What to call the printer on screen. |
| `-listen` | `PADDY_LISTEN` | `:8080` | The address and port the screens connect to. |
| `-data` | `PADDY_DATA` | `paddy-data` | The folder for the PIN, signed-in screens, settings and files. See [Privacy](privacy.md). |
| `-pin` | `PADDY_PIN` | made for you | Your own sign-in PIN, 6 to 12 digits. |
| `-view-pin` | `PADDY_VIEW_PIN` | none | A second PIN that can look but not control. |
| `-no-auth` | none | off | Turns sign-in off. Anyone who can reach the address can control the printer. Leave it off. |
| `-https` | none | off | Serves https with a certificate the server makes in the data folder. |
| `-cert`, `-key` | `PADDY_CERT`, `PADDY_KEY` | none | Your own https certificate and key. |
| `-no-mdns` | none | off | Stops the server announcing itself on the network. The Tab5 finds the server that way, so with this on you type the address on the Tab5. |
| `-mdns-name` | `PADDY_MDNS_NAME` | Paddy | The name the server announces. |
| `-ntfy` | `PADDY_NTFY_URL` | none | Sends every alert to this ntfy topic. |
| `-webhook` | `PADDY_WEBHOOK_URL` | none | Sends the same alerts as JSON to this address. |
| `-ntfy-server` | `PADDY_NTFY_SERVER` | `https://ntfy.sh` | The ntfy server used when a person picks the ntfy way. Run your own to keep alerts on your network. |
| `-ha-broker` | `PADDY_HA_BROKER` | none | Your Home Assistant MQTT broker (host or host:port). Paddy then shows up in Home Assistant by itself. |
| `-ha-user` | `PADDY_HA_USER` | none | The broker user name. |
| none | `PADDY_HA_PASSWORD` | none | The broker password. Read from this variable only, never from a flag. |
| `-ha-tls` | none | off | Connects to the broker with TLS. |
| `-web-dir` | `PADDY_WEB_DIR` | built-in copy | Serves the web app from a folder. For people who change Paddy's code. |
| `-demo` | none | off | Runs with a simulated printer. No hardware needed. |
| `-version` | none | none | Prints the version and exits. |

After you change `/etc/paddy.env`, restart the server. On systemd that is `sudo systemctl restart paddy`.

## Settings on only one screen

This list comes from `parity.json` and `PARITY.md` in the code. A setting missing on one screen is missing on purpose.

- **Web only:** Printer videos, Model sites, and uploading a file to the library. The Tab5 has no files of its own, so upload from a browser or Bambu Studio and the file then shows on the Tab5. Pasting a link works the same way: the Tab5 shows a QR code that opens a page on your phone.
- **Tab5 only:** Wi-Fi name and password, server address, and Show camera on home.
- **Web only, by design:** Browser push alerts. The Tab5 plays its own tones and shows prompts instead.
- **Planned for the Tab5:** scheduling a queued print for a time, and playing or saving a timelapse video.

Every other setting on this page is on both screens.

## Still need help?

If a setting does not do what this page says, [open an issue](https://github.com/JesseWebDotCom/paddy/issues) and tell us which screen, which setting and what you saw.
