---
group: Hardware and screens
order: 250
type: how-to
audience: user
---
# Updates

Paddy has two parts you can update: the server and the Tab5 app. Neither updates by itself from the internet, so you start each one. Paddy has no update check. See [Security](security.md#privacy).

| Which part | How | Takes about |
|---|---|---|
| The server | Run the installer again, or pull the new Docker image | A few minutes |
| The Tab5, over Wi-Fi | Tap **Update ready** on the Tab5 | A few minutes |
| The Tab5, over USB | The [installer page](tab5-install.md) or `tools/flash-tab5.sh` | A few minutes |

We timed none of these, so "a few minutes" is a guess.

## See the version you have

- **Server:** open **Menu, Printer & server** in the web app. The Server card shows **Version**, and the footer repeats it. In a terminal, run `paddy --version`.
- **Tab5:** open **Menu, Printer & server** on the Tab5. It shows the Tab5's own version. A Tab5 built from the code uses the git commit as its version.

Paddy has no tagged release yet, so a server you built shows a short commit, or `dev`. See [Release notes](release-notes.md).

## Update the server

Your settings, your PIN and the screens you signed in all stay. They live in the [data folder](glossary.md#data-folder) and the settings file, and none of the install ways below touches them.

### Linux or Raspberry Pi

1. Run the installer again: 
   ```
   curl -fsSL https://github.com/JesseWebDotCom/paddy/releases/latest/download/install.sh | sudo bash
   ```
2. Restart the service so it runs the new program: 
   ```
   sudo systemctl restart paddy
   ```

The installer checks the download against the release's checksum list, replaces the program, and keeps `/etc/paddy.env` and your PIN. From reading the script, it starts the service with `enable --now`, which doesn't restart one that is already running, so the restart step is on you. <span class="tag untested">Untested</span> We haven't run an upgrade over an older release: v0.2.0 is the first release.

You'll know it worked when **Version** on the Printer & server screen shows the new number.

### Docker

1. Pull the newest image: 
   ```
   docker compose pull
   ```
2. Start it again: 
   ```
   docker compose up -d
   ```

The PIN and signed-in screens live in the `paddy-data` volume, so they stay. <span class="tag untested">Untested</span> The compose file names the image `ghcr.io/jessewebdotcom/paddy:latest`. We haven't pulled it: the image is published with v0.2.0 and has not been run end to end yet.

### Mac

Run the Mac installer again. It stops the background program and starts the new one for you. Your settings stay in `~/.config/paddy/paddy.env`. <span class="tag untested">Untested</span>

### Proxmox, or a program you run by hand

We have no update script for the Proxmox container. Run the Linux installer inside the container. <span class="tag untested">Untested</span> For a program you run by hand, download the new file for your machine from the release, stop Paddy, replace the file and start it again with the same settings.

### Go back

Run the installer again with `--url` and the address of an older release's program, and `--sha256` with its checksum, or give it a file with `--binary`. With Docker, name an older image tag in `docker-compose.yml`. Your data folder stays the same in both. <span class="tag untested">Untested</span> We haven't tried going back, and an older server may not read a data folder a newer one changed.

## Update the Tab5 over Wi-Fi

The Tab5 gets updates from your Paddy server, never from the internet. About a minute after it connects, and every 6 hours after that, it asks the server if a newer build is ready. If a check fails, it tries again in 5 minutes.

1. Put the new Tab5 build on the server. Build it with `bash tab5/dev-flash.sh build`, then run `tools/publish-firmware.sh`. It copies the image into the `firmware` folder in the data folder and writes `manifest.json` with the version, size and checksum. The server needs no restart.
2. On the Tab5, when a build is ready the front page shows **Update ready, tap to install**, and **Printer & server** in the Menu gets a dot. You can also check from that screen by hand.
3. Tap it. The Tab5 downloads the image into its spare slot, checks the size and checksum against the manifest, then restarts into it. The download resumes if the connection drops.

You'll know it worked when the Tab5 restarts and shows a short **Updated to** message.

The Tab5 has two app slots. The new build is on trial for about 30 seconds after it starts. If it crashes or restarts in that time, the Tab5 goes back to the old build by itself. That is how you go back from a bad update. To go back to an older build on purpose, publish that build the same way.

The Wi-Fi settings and sign-in stay in the Tab5's flash. The server only shows an update when the manifest and image match, and `tools/publish-firmware.sh` won't replace the image within 2 minutes of a download.

What we couldn't confirm: there is no one-step way for a release to reach your server. The released `paddy-tab5.bin` is the USB image, so don't copy it into the `firmware` folder. Updates over Wi-Fi are Tested on the author's own Tab5 only. See [Screens](screens.md).

## Reflash the Tab5 over USB

Use this the first time, or when an update over Wi-Fi isn't possible. It is the same as the first install, on a Tab5 that already has Paddy.

1. Plug the Tab5 into your computer and put it in download mode: hold the power button until the green light blinks.
2. Open the [Tab5 installer](tab5-install.md) in Chrome or Edge and press **Install**. Or, in a terminal with esptool: 
   ```
   bash tools/flash-tab5.sh
   ```
3. Wait until it says it is done, unplug the cable and power the Tab5 on.

The script downloads the newest `paddy-tab5.bin`, checks it against the release's checksum list, and writes only to a device that says it is an ESP32-P4. Leave the installer's **erase** box off to keep your Wi-Fi and sign-in. With it on, the Tab5 starts from the first-start page.

To go back to an older build, give the script the older file: `bash tools/flash-tab5.sh --file paddy-tab5.bin`.

## Back up your data

Everything Paddy saves is in the [data folder](glossary.md#data-folder), and your printer settings are in the settings file (`/etc/paddy.env` on Linux, `~/.config/paddy/paddy.env` on a Mac, the `.env` file with Docker). Copy both to a safe place to back them up. <span class="tag untested">Untested</span> We haven't tried restoring from a copy, and we have no backup script.

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and say which part you updated, the version before and after, and the message you saw. Leave out your access code.
