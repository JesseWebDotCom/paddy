---
group: Privacy and safety
order: 300
---
# Security and sign-in

Paddy can pause, stop and heat a real machine, so every screen must sign in with a PIN before it can see or control anything.

## How sign-in works

1. The first time the server starts, it makes an 8-digit PIN and prints it once in its log. It also saves it in the data folder (the file is named `pin`, readable only by the server).
2. Each screen types the PIN once. The server gives that screen its own long random key and remembers it. You don't type the PIN again on that screen.
3. Strangers who open the address see only a PIN pad. They get nothing else: no status, no camera, no controls.

## Join without typing the PIN

A new screen can ask a screen that is already signed in to let it join, the way a TV app signs in:

1. On the new screen, tap **Ask a signed-in screen**. It shows a 4-digit code.
2. On a screen that is already signed in, you hear a tone and see a message. Open **Menu, Signed-in screens**.
3. Check that the code matches, then tap **Approve**. The new screen signs in by itself.

This is the easiest way to set up a Tab5, which has no keyboard. A request expires after 5 minutes, and a stranger can't approve their own request. Only signed-in screens can approve.

## A view-only PIN

Set a second PIN with `PADDY_VIEW_PIN` (6 to 12 digits, different from the main one). A screen that signs in with it can see everything but cannot pause, stop, move or change anything. A small "View only" tag shows in the top bar. Hand this PIN to guests or put it on a screen in a shared space. You can also change any screen from full control to view only in **Menu, Signed-in screens**, and approve a new screen as **View only** instead of **Approve**.

## Find your PIN

| How you run it | Where to look |
|---|---|
| In a terminal | It is printed when Paddy starts, and saved in `paddy-data/pin`. |
| systemd | `sudo cat /var/lib/paddy/pin` |
| Mac installer | `~/Library/Application Support/paddy/pin` |
| Docker | `docker compose logs paddy` on the first start, or the `pin` file in the data volume. |

To choose your own PIN, set `PADDY_PIN` to 6 to 12 digits. To get a new PIN, stop Paddy, delete the `pin` file and `devices.json`, and start it again. Every screen then has to sign in again.

## See and remove signed-in screens

Open **Menu, Signed-in screens**. You see each screen, when it was last used, and a **Remove** button. Remove a lost phone or tablet there. That screen is locked out at once. **Sign out** signs out the screen you are holding.

## What stops guessing

- After 5 wrong PINs from one address, the server makes that address wait 30 seconds, then longer each time, up to 15 minutes.
- Each wrong try also takes a moment, so guessing is slow.
- Screen keys are stored as one-way hashes, so a copy of the data folder does not give anyone a working key.

## What stops other websites from controlling it

The key lives in a cookie that is private to the page and is not sent from other sites. Commands also have to come from Paddy's own page. A web page you visit by accident can't press Stop for you.

## Use https

On plain `http`, the PIN crosses your network without encryption. On a home network that is a small risk. Still, turn on https when you can:

- **Easiest:** start Paddy with `--https`. It makes its own certificate in the data folder. Each browser shows a one-time warning, because nobody official signed the certificate. Accept it once on each screen.
- **No warnings:** use [Tailscale](remote-access.md), which gives a real certificate.
- **Your own certificate:** `--cert` and `--key`.

## What leaves your home {#privacy}

Nothing, unless you turn it on. Paddy has no cloud account, no analytics and no update check, and the web app loads no fonts or scripts from other sites. It talks to your printer on your network, and to the screens you open it on. It announces itself on your local network so a Tab5 can find it. The only outside calls are these, and each one is your choice:

| When | Where it goes | What it carries |
|---|---|---|
| Someone picks the **ntfy app** for alerts | The ntfy server (`ntfy.sh` unless you run your own) | The alert text and the topic name. |
| Someone picks **This device** for alerts | The browser maker's push service | An alert. The service sees that a message was sent, not what it says. |
| You set a web address for alerts | That address | The alert as JSON. |
| You paste a model link | The site on your list of model sites | A download request. Paddy fetches only https links to listed sites. |
| You set a Home Assistant broker | That broker | The printer's state and commands. |

## What this does not protect

- Anyone who has the PIN, or who picks up a signed-in screen, can control the printer. Remove lost screens.
- Your printer's own access code lives in the server's settings. Keep that file private (`chmod 600`), and keep the server machine up to date.
- Don't put Paddy on the open internet. Use a private network.
- Turning sign-in off with `--no-auth` lets anyone on your network control the printer. Only use it on a network you fully trust.

## Still need help?

To report a security problem, don't open a public issue. Use the private report described in [SECURITY.md](https://github.com/JesseWebDotCom/paddy/blob/main/SECURITY.md). For anything else, open an [issue](https://github.com/JesseWebDotCom/paddy/issues).
