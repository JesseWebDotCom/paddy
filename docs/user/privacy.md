---
group: Privacy and safety
order: 310
type: explanation
audience: user
---
# Privacy

Paddy keeps your printer, your photos, your print history and your PIN on your home network. By default it sends nothing to us or anyone else. Three optional features, alerts, model downloads and Home Assistant, can reach outside your network or other machines, and this page lists each one so you can turn it off. For sign-in, see [Security and sign-in](security.md). <span class="tag untested">Untested</span> We read this from the code. We have not watched the network traffic of a running install.

## What stays on your network

- The server talks to your printer over your home network: MQTT for status and commands, FTPS for the printer's files, and a TLS connection for the camera. Nothing goes through Bambu's cloud.
- Screens (the web app and the Tab5) talk to the server only. The Tab5 gets its software update from your server, never from the internet, and it takes its clock from the server's state, not from a time server.
- The web app loads no fonts, scripts, images or maps from other sites. Everything it shows comes from your server.
- The server announces itself on your local network as `_paddy._tcp` so the Tab5 can find it. Only your local network sees that. Turn it off with `-no-mdns`.

## Calls that can leave your network

The server makes none of these until you set the feature up, except the first one, which is on by default and has a switch.

| Call | When | Where it goes | What is sent | How to turn it off |
|---|---|---|---|---|
| MakerWorld cover picture | A print file from MakerWorld has no usable picture of its own, and its author linked the model's page in the description. Once per model; the answer is kept in the data folder, and a miss is not asked again for a day. On by default. | Bambu's public design service (`api.bambulab.com`), then MakerWorld's picture host (`makerworld.bblmw.com`), both over https. | The model's number in the web address, and the usual request details (your server's address and Paddy's name). No account, no cookie, no printer details. | Web: Menu, **Display**, **Look up pictures on MakerWorld**, off. Paddy then draws a picture from the file instead. |
| AI Watch | You turned it on and pointed it at a vision model. Every few minutes during a print, and once when it ends. Off by default. | The address you typed. MaiPai Home or a server on your network keeps the picture at home. A remote service such as OpenAI or Anthropic gets it only if you choose that. | One camera picture, the print's name, layer and percent, the filament, and the print file's picture of the plate. Your key, if you set one, goes as a header to that address only. | Menu, **AI Watch**, switch off. |
| ntfy alert (all-alerts topic) | A print finishes, fails, runs out of filament and so on, only if `-ntfy` or `PADDY_NTFY_URL` is set. | The topic address you gave, such as one on `https://ntfy.sh`. | A short message such as "Cube is finished.", the printer's name in the title, and a priority. The job name is in the message. | Remove `-ntfy` or `PADDY_NTFY_URL` and restart. Or run your own ntfy server. |
| ntfy alert (a person's phone) | The same events, only for a person who chose the ntfy way in **Alert people**. | The ntfy server in `-ntfy-server` (default `https://ntfy.sh`), on a topic with a random name that Paddy makes. | The same short message. Anyone who knows the topic can read it, so keep it private. | Remove that way from the person, or set `-ntfy-server` to a server you run. |
| Webhook | The same events, only if `-webhook` or `PADDY_WEBHOOK_URL` is set, or a person added a webhook. | The address you gave. | JSON with the event type, printer name, job name, message and time. | Remove `-webhook` or `PADDY_WEBHOOK_URL`, or the person's webhook, and restart. |
| Browser push | The same events, only for a person who turned on push in a browser. | The browser's own push service, at the address the browser gave Paddy (it is the browser maker's service, not ours). | An encrypted title and message, plus a signed header (VAPID) that names our project address as the contact. The server's push key is in `vapid.pem`. | Remove the person's push way, or turn off notifications for the site in the browser. |
| Model download | You paste a link on the web app, or on your phone's send page. | The model site's own host, only if it is in your Model sites list. | A normal web request for that file, with the user agent "Paddy (a touch screen for Bambu Lab printers)". The site sees your server's address and the link. Paddy refuses private addresses and checks every redirect, up to five. | Do not paste links. Edit **Model sites** to shorten the list. |
| Home Assistant | The server starts and stays connected, only if `-ha-broker` or `PADDY_HA_BROKER` is set. | Your MQTT broker (host or host:port). Over TLS only with `-ha-tls`. | Printer status for Home Assistant, such as phase, percent and minutes left. The broker user name and the password from `PADDY_HA_PASSWORD`. | Remove `PADDY_HA_BROKER` and restart. |

Nothing else in the code reaches an address that is not yours. We checked:

- We searched `internal/` and `main.go` for `http.Get`, `http.Post`, `http.NewRequest`, `http.Client`, `net.Dial`, `DialTimeout` and `tls.Dial`. Every hit is one of the calls in the table, or a connection to your printer.
- We searched the Go code, `web/` and the Tab5 firmware for `github.com`, `api.github`, `ntp`, `sntp`, `weather`, `telemetry` and `analytics`. The only hit was our project address, which browser push sends as the contact line of its signed header (see the Browser push row). Paddy does not contact it.
- We searched `web/` for web addresses. The only ones are the links to model sites on the Find page (MakerWorld, Printables, Thingiverse, Thangs and a search page). Your browser opens them only when you tap one.

So there is no usage reporting, no crash reporting, no update check and no account. <span class="tag untested">Untested</span> We have not captured real traffic to prove this, and we did not check where the server's log output goes.

## The Tab5's front camera {#front-camera}

<span class="tag untested">Untested</span> **Wake when someone is near** is off until you turn it on in **Menu, Wake when near** on the Tab5 or on the web app's **Display** screen. When it is on, the Tab5 uses its own front camera as a motion sensor. We read this from the code. We have not run it on a real Tab5 or watched its memory.

What it does:

- It looks only while the screen is off, dim or on the idle screen, and stops when the screen is on. The **Test it** screen is the one other time it looks.
- It reads about 2 pictures a second. Each is shrunk to 80 by 60 gray values in memory and compared with the last few. Then the picture is overwritten by the next one.
- The only thing it remembers is a running average of those gray values, in memory. It is gone when the Tab5 restarts.

What it does not do:

- It does not save a picture to the Tab5's flash or anywhere else.
- It does not send a picture to the server or any other address. The camera has no connection to the network code.
- It does not show a picture. The **Test it** screen shows a bar. The screen mirror on the server draws the Tab5's screen, which never holds a camera picture.
- It does not know who anyone is, count people or listen. It only notices that something moved.

The server keeps two things for this feature: whether it is on, and its sensitivity. They are in `settings.json`. To turn it off, flip the switch on either screen. The camera stops looking at once.

### Auto appearance uses the same camera

<span class="tag untested">Untested</span> When **Theme** is **Auto** on the Tab5, the front camera also works as a light sensor, so the Tab5 can go dark in a dark room. This is the same camera with the same rules, and it is off when Theme is Light or Dark.

- It reads one number from a picture: the average brightness of the 80 by 60 gray values. The picture is overwritten by the next one. Only the last five numbers are kept, in memory, and they are gone when the Tab5 restarts.
- With Wake when someone is near on, it reuses the pictures that are already looked at while the screen is dim. With it off, the Tab5 takes one short look, about a second, every 45 seconds, only while Theme is Auto and the screen is on or dim. With the screen off it does not look for Auto.
- The camera is prepared at start-up when Theme is Auto, even if Wake when someone is near is off.
- Nothing is saved, shown or sent. The server keeps two things for this: Auto brightness (on or off) and the dark hours, in `settings.json`. The choice of Light, Dark or Auto stays on the Tab5.
- To stop it, pick Light or Dark in **Display**. The camera stops looking for Auto at once.

## Calls on your own network

These stay inside your home network and are listed so nothing surprises you.

| Call | When | Where it goes | What is sent | How to turn it off |
|---|---|---|---|---|
| Printer link | While the server runs. | Your printer: MQTT, FTPS (port 990) and the camera. | Your access code to sign in, then printer commands. | Stop the server. |
| Web app and API | When a screen is open. | Your server. | Your PIN once, then a long random key. Commands you tap. | Close the screen, or remove it in **Signed-in screens**. |
| Tab5 update | After the Tab5 connects, and when you tap Check. | Your server's `/api/firmware`. | The Tab5's software version and its key. | Not installing is the same as off. The Tab5 asks only your server. |
| Tab5 boot report | When the Tab5 restarts. | Your server. | Why it restarted and a short history. | None. It is kept on your server only. |
| Network announcement | While the server runs. | Your local network, by mDNS. | The server's name and port. | `-no-mdns` |

## What Paddy stores

On the server, everything is in the data folder (`-data`, default `paddy-data`; `/var/lib/paddy` with the Linux installer). The settings file is readable by the server only. <span class="tag untested">Untested</span> We did not check the permissions of every file.

| What | File or folder | Written by |
|---|---|---|
| The sign-in PIN | `pin` | the server |
| Signed-in screens and their keys | `devices.json` | `internal/auth` |
| Settings: costs, light timer, time zone, model sites, whether Wake when someone is near is on, and the Tab5's Auto brightness and dark hours | `settings.json` | `internal/settings` |
| Print history | `history.jsonl` | `internal/history` |
| Maintenance dates | `maintenance.json` | `internal/history` |
| Who did what (pause, stop, sign-in) | `audit.jsonl` | `internal/audit` |
| People and their alert ways, including ntfy topics, webhook addresses and push subscriptions | `people.json` | `internal/people` |
| The push key | `vapid.pem` | `internal/webpush` |
| Your queue | `queue.json` | `internal/queue` |
| Uploaded and downloaded model files | `library/` | `internal/library` |
| Photos taken when a print ends | `snapshots/` | `internal/snap` |
| Timelapse frames and videos | `timelapse/` | `internal/timelapse` |
| https certificate, if you use `-https` | `cert.pem`, `key.pem` | `internal/tlsgen` |
| Tab5 builds you publish, and its boot reports | `firmware/`, `tab5-boots.json` | the server |

The audit log and the history include print and file names, so treat the data folder as private. Do not post it in an issue.

On each screen:

- **Web app:** your theme, sound and display choices, in the browser's local storage under names that start with `paddy.`, and a copy of the app files so it opens quickly.
- **Tab5:** your Wi-Fi name and password, the server address, its sign-in key, the display choices (including Light, Dark or Auto) and a copy of the Wake when someone is near switch, Auto brightness and the dark hours, in the Tab5's own memory. No camera picture is kept there. A software update does not erase them. <span class="tag untested">Untested</span> We have not confirmed what a factory reset removes.

## Remove your data

To remove everything, stop the server and delete the data folder and `/etc/paddy.env`. To remove one screen's access, use **Signed-in screens**. To remove one person's alert ways, use **Alert people**. See [Settings](settings.md) for where each lives.

## Still need help?

If you see Paddy contact something not on this page, or you want a call turned off that has no switch, [open an issue](https://github.com/JesseWebDotCom/paddy/issues) and say which address you saw and when.
