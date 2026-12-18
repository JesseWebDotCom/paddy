---
group: Set up
order: 30
type: how-to
audience: user
---
# Set up the server

The server is the part that talks to your printer. It is one program. Run it once, on a machine that stays on and sits on the same network as your printer. Screens then connect to it. It takes about 5 minutes.

## What you need

- Your printer's IP address, serial number and access code. See [Connect your printer](connect-printer.md).
- A machine that stays on: a Raspberry Pi, a spare computer, a NAS, a Proxmox host or a Mac.

| Where | Good for |
|---|---|
| [Linux or Raspberry Pi](#linux) | The usual choice. The program is about 12 MB. |
| [Proxmox](#proxmox) | A small container made for you. |
| [Docker](#docker) | If you already run containers. |
| [Mac](#mac) | A desk setup or a spare Mac. |
| [Windows or anything else](#other) | Run the program yourself. |

> [!WARNING]
> **Release v0.2.0 is published.** The install commands below download the newest release from GitHub. They ship with v0.2.0 and have not been run end to end yet. If one fails, build the program from the code (see [Other systems](#other)) and give the installer the file with `--binary`.

## Linux or Raspberry Pi {#linux}

This installs Paddy as a service that starts at boot. It works on any Linux with systemd, on arm64 (Raspberry Pi 4 and 5 with a 64-bit system), armv7 and amd64.

1. Run the installer. It asks for the three printer details: 
   ```
   curl -fsSL https://github.com/JesseWebDotCom/paddy/releases/latest/download/install.sh | sudo bash
   ```
2. Read the end of the output. It lists the addresses to open and your PIN.

The installer checks the download against the release's checksum list before it installs anything. You'll know it worked when it prints **Paddy is running** and `curl http://localhost:8080/healthz` answers.

Prefer to read it first? Download it with `-o install.sh`, read it, then run `sudo bash install.sh`. It asks its questions the same way. To skip the questions, set `PADDY_PRINTER_IP`, `PADDY_SERIAL` and `PADDY_ACCESS_CODE` first.

Run the installer again any time: it keeps your settings and your PIN. Add `--dry-run` to see what it would do. To remove Paddy, run `sudo bash install.sh --uninstall`. That keeps `/etc/paddy.env` (your printer settings) and `/var/lib/paddy` (your PIN and signed-in screens), so delete those too if you want everything gone.

### By hand

1. Copy the example settings and fill them in: 
   ```
   sudo cp deploy/paddy.env.example /etc/paddy.env
   sudo nano /etc/paddy.env
   sudo chmod 600 /etc/paddy.env
   ```
2. Install the program and start the service: 
   ```
   sudo cp paddy-linux-arm64 /usr/local/bin/paddy
   sudo cp deploy/paddy.service /etc/systemd/system/
   sudo systemctl enable --now paddy
   ```

Use the file that matches your machine in place of `paddy-linux-arm64`. Read the PIN with `sudo cat /var/lib/paddy/pin`. Check the service with `systemctl status paddy`.

## Proxmox

Run this in the Proxmox shell (your node, then **Shell**), as root:

```
bash -c "$(curl -fsSL https://github.com/JesseWebDotCom/paddy/releases/latest/download/paddy-lxc.sh)"
```

It asks for the three printer details, makes a small Debian 12 container (1 core, 256 MB of memory, 2 GB of disk, started at boot), installs Paddy in it, and prints the address and PIN. Nothing changes until you answer the questions. You can change the defaults, such as `CTID`, `BRIDGE` and `STORAGE`, by setting them first. The top of the script lists them all.

Give the container a fixed address in Proxmox or on your router so the address doesn't change. The container takes the Proxmox host's time zone. If you add a separate data volume, mount it at `/var/lib/private/paddy` and delete the `lost+found` folder an ext4 volume starts with, or the service stops with status 238. To remove it later: `pct stop CTID` then `pct destroy CTID`, with your container's number.

## Docker

1. Copy `deploy/paddy.env.example` to `.env` next to `docker-compose.yml` and fill in your printer's address, serial number and access code.
2. Start it: 
   ```
   docker compose up -d
   ```
3. Read the PIN: 
   ```
   docker compose logs paddy
   ```

Open `http://<this machine's address>:8080`. The compose file uses the image `ghcr.io/jessewebdotcom/paddy:latest`, which the release process publishes for amd64, arm64 and armv7. To build it yourself, use `docker build -t paddy .`. The program runs as an ordinary user (65532), not as root, and the compose file gives it a read-only root and no extra permissions; we did not run the container image here, so tell us if it fails to start. Your PIN and signed-in screens live in the `paddy-data` volume. If you mount a folder from the machine instead of the volume, make it writable by that user: `chown 65532:65532 <folder>`. The port is open to every machine that can reach this computer, and it is plain http. To keep it to this computer only, write `127.0.0.1:8080:8080` in the compose file and put Tailscale or an https proxy in front (see [Security](security.md)). You can choose your own PIN by setting `PADDY_PIN` in `.env`. The compose file also passes `TZ` (default UTC) as the fallback time zone for the screens. You can choose the zone in the app too.

**Tab5 note:** a Tab5 finds the server by multicast DNS, and that does not cross Docker's own network. On Linux, uncomment `network_mode: host` in `docker-compose.yml` and delete the `ports` lines. Otherwise type the server's address into the Tab5. A phone or browser works either way.

## Mac

This installs Paddy as a background program that starts when you log in. It needs no sudo.

```
curl -fsSL https://github.com/JesseWebDotCom/paddy/releases/latest/download/install-macos.sh -o install-macos.sh
bash install-macos.sh
```

It asks for the three printer details, then prints the address and PIN. Your settings are in `~/.config/paddy/paddy.env`, and the PIN and log are in `~/Library/Application Support/paddy`. Remove it with `bash install-macos.sh --uninstall`.

## Windows or anything else {#other}

The releases hold programs for Linux (arm64, armv7, amd64) and macOS (arm64, amd64). There is no Windows download. Two ways to run Paddy on Windows:

- Use the Docker steps above with Docker Desktop.
- Build the program with Go 1.26 or newer: `GOOS=windows GOARCH=amd64 go build -o paddy.exe .`. It compiles. We haven't run it on Windows, so tell us how it goes.

On any system you can build from the code with `make dist` (it writes programs to `dist/`) and run the program by hand with the three settings set. It stops when you close the terminal.

## Settings reference

Each setting is an environment variable or a command-line option.

| Setting | Option | Meaning |
|---|---|---|
| `PADDY_PRINTER_IP` | `--printer` | The printer's address. |
| `PADDY_SERIAL` | `--serial` | The printer's serial number. |
| `PADDY_ACCESS_CODE` | `--code` | The printer's access code. Use the variable: an option shows in the process list. |
| `PADDY_MODEL` | `--model` | P1S, P1P, A1, A1M, X1C, X1E or H2D. Default P1S. |
| `PADDY_NAME` | `--name` | What to call the printer on screen, for example `Workshop`. Default: the model. |
| `PADDY_LISTEN` | `--listen` | Where Paddy serves. Default `:8080`. |
| `PADDY_DATA` | `--data` | Folder for the PIN, signed-in screens, library, queue and certificate. Default `paddy-data`. |
| `PADDY_PIN` | `--pin` | The sign-in PIN, 6 to 12 digits. Made for you the first time if empty. See [Security](security.md). |
| `PADDY_VIEW_PIN` | `--view-pin` | A second PIN for view-only screens. |
|  | `--https` | Serve https with a certificate Paddy makes itself. |
| `PADDY_CERT`, `PADDY_KEY` | `--cert`, `--key` | Serve https with your own certificate. |
|  | `--no-auth` | Turns sign-in off. Not recommended. Paddy then answers only to addresses, `localhost`, names without dots and names ending in `.local`, `.lan` or `.ts.net`. |
| `PADDY_ALLOW_HOST` | `--allow-host` | With `--no-auth`: more names to answer to, separated by commas, for example a name behind your own proxy. |
| `PADDY_NTFY_URL` | `--ntfy` | One shared [ntfy](https://ntfy.sh) topic that gets every alert. See [Alerts](alerts.md). |
| `PADDY_NTFY_SERVER` | `--ntfy-server` | The ntfy server new people get a topic on. Default `https://ntfy.sh`. |
| `PADDY_WEBHOOK_URL` | `--webhook` | Send the same alerts as JSON to this address. |
| `PADDY_BARK_URL` | `--bark` | Send failures, filament runouts, AI Watch alerts and safety alerts to a [Bark](https://bark.day.app) push router, as JSON with a title, body, level and group. A finished print sends nothing. |
| `PADDY_BARK_LINK` | `--bark-link` | With `PADDY_BARK_URL`: the web address a tapped push opens. |
| `PADDY_HA_BROKER`, `PADDY_HA_USER`, `PADDY_HA_PASSWORD` | `--ha-broker`, `--ha-user`, `--ha-tls` | Show Paddy in Home Assistant through its MQTT broker. See [API](../dev/api.md). |
| `PADDY_MDNS_NAME` | `--mdns-name` | The name the server announces on your network so a Tab5 can find it. Default `Paddy`. |
|  | `--no-mdns` | Don't announce the server. A Tab5 then needs the address typed in. |
|  | `--demo` | Run with a pretend printer. See [Quickstart](quickstart.md). |
|  | `--version` | Print the version and stop. |

Check that the server is running with `curl http://localhost:8080/healthz`.

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with your system, what you ran and what it printed. Leave out your access code.
