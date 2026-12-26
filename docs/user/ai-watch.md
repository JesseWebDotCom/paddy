---
group: Use Paddy
order: 135
type: how-to
audience: user
---
# Set up AI Watch

AI Watch looks at your printer's camera during a print and tells you when something looks wrong, such as a tangle of loose filament. This page takes you from nothing to a working setup in about 10 minutes, and tells you what to do when it does not work.

| Step | What you do | Time |
|---|---|---|
| 1 | [Know what it does and does not do](#what-it-does-and-does-not-do) | 2 minutes |
| 2 | [Choose where the AI runs](#choose-where-the-ai-runs) | 3 minutes |
| 3 | [Turn it on in Settings](#turn-it-on-in-settings) | 3 minutes |
| 4 | [Test it](#test-it) | 2 minutes |
| 5 | [Use MaiPai Home from a server on another computer](#use-maipai-home-from-a-server-on-another-computer) (only if the AI is on a different computer than Paddy) | 10 minutes |
| 6 | [Let an AI agent watch too, through MCP](#let-an-ai-agent-watch-too-through-mcp) (optional) | 5 minutes |
| 7 | [Fix a problem](#fix-a-problem) (only if something is wrong) | as needed |

![Web app: CHECK PRINT in amber with Possible spaghetti, a Pause and check row, and an amber AI Watch icon at the top right](../img/web-home-ai-warning-light.png)

*AI Watch warning on the web.*

## What it does and does not do

**1. Read this first. About 2 minutes.**

AI Watch takes one camera picture every few minutes while a print runs, sends it to a vision model you choose, and shows what the model said. It alerts you when two looks in a row agree that something is wrong. It is off until you turn it on, and it only alerts you: it does not pause or stop anything unless you switch that on yourself and type a phrase to confirm.

The honest limits:

- **A vision model can be wrong.** A shadow, steam or a moving toolhead can fool it. Treat an alert as a reason to look, not as proof, and a quiet Paddy as no promise at all.
- **It needs a clear camera and a lit chamber.** In the dark it cannot judge, so Paddy turns the chamber light on during a print when a picture is too dark (see [the light note](#the-light-note)).
- **One picture never alerts.** A warning needs two agreeing looks, an error needs three, and smoke or flame needs two within 30 seconds. An alert also needs two looks the AI was at least 85 percent sure of; smoke, flame and a missing plate are exempt. Less certain findings show on screen only. See [what each look means](#what-each-icon-color-means).
- **It is not a safety device.** A picture every few minutes is far too slow for a fire. Read [Safety](safety.md) first.
- **Pausing by itself is optional.** It is off, and it needs you to type a phrase. It can only pause. It never stops a print.
- **One pause needs no phrase: a missing build plate at the start.** While the printer heats or prints the first five layers, if two looks within 90 seconds see the bare heated bed with no plate on it, Paddy pauses the print, because the nozzle would print onto the bed. It looks every minute during those layers. Later in a print it only alerts. To turn it off, set `noPlateGuard` to `true` in `watch.json` in the data folder.
- **Flagged looks keep their picture.** Every look that found something, and the looks before the print, in the first layers and at the end, are saved with the AI's answer in `watch-frames` in the data folder (the newest 400), so a failed print leaves labeled pictures to learn from.

## Choose where the AI runs

**2. Pick one place. About 3 minutes.** AI Watch sends one picture and a short question to a vision model: a program that can look at a picture and answer in words. You choose which one.

| Where it runs | What to type in URL | Model | Key | Good for |
|---|---|---|---|---|
| **MaiPai Home** (the preset) | Already filled in: `http://127.0.0.1:8770` | Already filled in | A key made on MaiPai Home's admin page, with the **vision** scope | You run MaiPai Home. If it is on a different computer than Paddy, do [step 5](#use-maipai-home-from-a-server-on-another-computer) too. |
| **Any OpenAI-compatible server**, on your own network: Ollama, LM Studio, llama.cpp or vLLM running a model that can see pictures | The server's address with its port, for example `http://192.0.2.20:11434` for Ollama | The model's name exactly as the server lists it, for example a vision model you pulled | Usually none for a local server | Keeping every picture in your house. |
| **Any OpenAI-compatible server**, hosted by a company | The address the service gives you, for example `https://api.example.com` | The name of one of its vision models | The key from your account | A small server with no graphics card. The picture leaves your house. |
| **Anthropic** | Already filled in | Already filled in with a Claude model; change it if you like | Your Anthropic key | The same trade as a hosted service. |

> [!WARNING]
> **A camera picture is sent to whichever server you choose.** A server on your own network keeps it in your house. A hosted service receives it and handles it under its own rules. With each picture Paddy also sends the print's name, the layer, the percent done, the filament and the file's own picture of the finished plate. Paddy does not send your printer's access code or your PIN.

The key is stored on the Paddy server only. Paddy never shows it again and never writes it in a log.

## Turn it on in Settings

**3. About 3 minutes.**

1. Open the menu (the gear) and tap **AI Watch**.
2. Under **Vision model** pick a place from step 2, then fill in **URL**, **Model** and **Key** as the table says. Tap **Save**.
3. Pick **Look every**: 1, 3, 5, 10 or 15 minutes. The default is 3. A shorter time finds trouble sooner and uses more of the AI.
4. Pick **Alert me on**: **A warning** (alerts on warnings and errors) or **Only failing** (skips warnings).
5. Switch on **Watch my prints**.

**About MaiPai Home.** [MaiPai Home](https://github.com/getmaipai/home) is your own AI, running at home: chat, voice, pictures, video and music, private on your own computer. It is free and open source, and it runs on the [MaiPai Stack](https://github.com/getmaipai/stack), which installs and manages the AI on your computer. The **MaiPai Home** preset expects the Stack on the same computer as Paddy. Make the key on the Stack's admin page: **Connections**, then **App keys**, with the **vision** scope. If the Stack is on another computer, [step 5](#use-maipai-home-from-a-server-on-another-computer) sets up the SSH forward: the Stack accepts app keys only on its own computer's loopback address, so a key made for Paddy cannot be used from anywhere else in the house.

![Web app: the AI Watch page with Watch my prints on, the last look, a choice of MaiPai Home, OpenAI-compatible server or Anthropic, and URL, model and key](../img/web-screen-ai-watch-light.png)

*The AI Watch page, with a pretend server from the demo.*

Scroll down for **Look every**, **Alert me on**, the pause switch, the MCP address with **Show the token**, and **Recent looks**.

![Web app: the AI Watch page scrolled down to Look every, Alert me on, Pause a print it is sure is failing, the MCP address, Show the token and Recent looks](../img/web-screen-ai-watch-options-light.png)

*Further down the page: how often to look, when to alert, pausing, MCP and the recent looks.*

### What each icon color means

A small icon sits at the top right of the front page. It is shared with [Health](health.md). Tap it to see the last look, how sure the AI was, how often it looks and which model it is.

| Icon | Meaning | What the page does |
|---|---|---|
| Green eye | Watching, and the last look was fine. | Nothing. |
| Eye with a quiet **Checking again** | One look doubted the print. Paddy takes a fresh picture about 12 seconds later and sends the older and the newer one together. | Nothing turns orange, nothing beeps, nothing is sent to your phone. |
| Orange with a mark | **Warning:** two looks in a row agree on the same kind of problem. | The top card says **CHECK PRINT** and the Pause button turns orange. |
| Red triangle | **Error:** three agreeing looks within 10 minutes, or two that were each at least 90 percent sure. | The top card says **PRINT FAILING** and Hold to stop turns red. |
| Red, **Smoke seen** or **Flame seen** | Two agreeing looks within 30 seconds. Paddy then looks every 30 seconds for 5 minutes. | The same as an error. |
| Gray with a slash | The AI did not answer. | Nothing else changes. See [Fix a problem](#fix-a-problem). |
| Amber, no AI state | AI Watch is fine, but a [Health](health.md) row needs a look, such as a low spool or a dark camera picture. | Tap the icon, then **Open Health**. |

If the next look says all is well, the doubt is dropped and the count starts over. Each kind of trouble alerts once, then stays quiet until the print looks fine again or gets worse. Quiet hours silence the tone but not the message.

![Web app: PRINT FAILING in red with Spaghetti detected and Seen twice, a Stop the print row, and a red AI Watch triangle at the top right](../img/web-home-ai-error-light.png)

*AI Watch error on the web.*

### What the AI looks for, and what it ignores

Each look gets one of five classes:

- **Print:** loose strands, a part that came off or fell over, a plate out of place, a toolhead that hangs loose or hit the part.
- **Safety:** smoke or flame.
- **Camera:** no picture, a black or frozen picture, a blocked lens, a picture blurred all over, or steam over the part. Three looks in a row make an amber row on the [Health](health.md) page. It never raises a print alert.
- **Light:** the picture is too dark to judge. Three looks in a row make an amber Health row, **Light looks off**.
- **Unclear:** the part is in view but one picture cannot be judged. It raises nothing.

The toolhead, the gantry and the nozzle are blurred while they move. That is normal and never a finding. A picture that is dark or smeared all over is taken again up to three times before it counts. If the AI says "warning" while its own words say the part looks fine, Paddy ignores that look.

### The light note

AI Watch manages the chamber light so it can see.

- When a picture is too dark to judge during a print, Paddy turns the light on. It never does this when the printer is idle, and it never touches a light that was already on. The activity log says "AI Watch turned the light on", and the light button shows a small **auto** mark.
- When the printer stops, the usual light timeout turns the light off again, including a light AI Watch turned on. Set it in Settings under **Turn the light off after**: 1, 5, 10, 15 or 30 minutes, or Never.
- If you turn the light off during a print, Paddy leaves it off for the rest of that print. Health shows an amber row, **Light is off**, with the line "AI Watch cannot see; turn it on".

### Pause by itself (off)

You can let AI Watch send one command, **Pause**, when an error is confirmed by three looks. Type `pause my prints` in the box on the AI Watch page and switch it on. It cannot stop a print, and you resume from the printer or any Paddy screen. Use it only if you would rather lose a good print than a failed one.

## Test it

**4. About 2 minutes.** Tap **Look once now**. Paddy takes a picture right now, asks the model, and shows the answer. It works at any time, even when no print is running.

**A good answer** is a short sentence about the camera picture, such as "Looks fine. The print looks fine.", with how sure the AI was. You'll know it worked when the answer describes what the camera sees.

A problem shows as a red line with what to do. The common ones are in [Fix a problem](#fix-a-problem). Then switch on **Watch my prints** if you have not, and start a print. The first look comes within the time you chose.

![Web app: the Possible problem sheet with the AI's reason, how sure it was, when it looked, how often, the model, an Open Health button and Close](../img/web-sheet-ai-light.png)

*Tap the AI Watch icon to see the last look and how sure the AI was.*

## Use MaiPai Home from a server on another computer

**5. About 10 minutes. Only if MaiPai Home runs on a different computer than Paddy.** You need to be able to sign in to both computers, and SSH must be on in the one that runs MaiPai Home.

MaiPai Home accepts app keys only on its own computer's loopback address (`127.0.0.1`, port 8770). It never accepts them from your home network, so nothing else in the house can use a key it hands out. The safe way across is an SSH tunnel: Paddy's computer opens one locked-down connection to MaiPai Home's computer, and AI Watch talks to `http://127.0.0.1:8770` on its own side.

1. On MaiPai Home, open the admin page and make an app key for Paddy with the **vision** scope. Paste it in AI Watch's **Key** box and tap **Save**.
2. On Paddy's computer, make a key for this tunnel alone: `ssh-keygen -t ed25519 -N "" -f /etc/paddy/watch-tunnel/id_ed25519`. Only the account Paddy runs as can read it.
3. On MaiPai Home's computer, add this one line to `~/.ssh/authorized_keys`, with the public key from step 2 in place of `KEY` (back the file up first):

   ```text
   restrict,port-forwarding,permitopen="127.0.0.1:8770",command="/usr/bin/false" ssh-ed25519 KEY paddy ai watch tunnel
   ```

4. On Paddy's computer, save MaiPai Home's host key so Paddy only ever talks to the real computer. Run `ssh-keyscan -t ed25519 192.0.2.10`, compare the fingerprint with `ssh-keygen -lf /etc/ssh/ssh_host_ed25519_key.pub` run on MaiPai Home's computer, and add the line to the tunnel's `known_hosts` only if they match.
5. Make a service named `paddy-watch-tunnel` that keeps this running and restarts it if it stops (`192.0.2.10` is MaiPai Home's computer and `you` is its account):

   ```text
   ssh -N -L 127.0.0.1:8770:127.0.0.1:8770 -o ExitOnForwardFailure=yes -o ServerAliveInterval=15 -o ServerAliveCountMax=3 -o StrictHostKeyChecking=yes -i /etc/paddy/watch-tunnel/id_ed25519 you@192.0.2.10
   ```

6. In AI Watch, pick **MaiPai Home** (its address `http://127.0.0.1:8770` is already filled in) and tap **Look once now**. You'll know it worked when Paddy shows what the model said about the camera.

**What the line in `authorized_keys` does.** It lets that one key open one port on MaiPai Home's computer and nothing else. `restrict` turns off everything else, `permitopen` allows only port 8770 on that computer itself, and `command="/usr/bin/false"` means the key can never start a shell. A copy of the key on another machine can do no more.

**If the tunnel drops.** AI Watch shows a gray eye and **Can't reach the AI**, and Health says to check that MaiPai Home is running. Nothing is paused or stopped. When the tunnel comes back, the next look works and the eye turns green by itself, within a few minutes.

**To remove it.** Any one of these cuts access; the first is enough:

1. On MaiPai Home's computer, delete the line that ends in `paddy ai watch tunnel` from `~/.ssh/authorized_keys`.
2. On Paddy's computer, stop and turn off the service: `systemctl disable --now paddy-watch-tunnel`.
3. On MaiPai Home's admin page, revoke Paddy's app key.

## Let an AI agent watch too, through MCP

**6. Optional. About 5 minutes.** Paddy speaks MCP, so an AI program such as Claude Desktop or Claude Code can look at your printer and camera, and post its own verdict. A verdict from a program counts as one look, the same as Paddy's own.

1. Open **AI Watch**, tap **Show the token** and copy it. It works like a password: anyone who has it can read your status and camera picture, so keep it private. **Make a new token** replaces it.
2. Add Paddy to your program. In the examples, `192.0.2.10:8080` is your Paddy server and `YOUR_TOKEN` is the token.

**Claude Code**, in a terminal. The address is `http://192.0.2.10:8080/mcp`:

```text
claude mcp add --transport http paddy http://192.0.2.10:8080/mcp --header "Authorization: Bearer YOUR_TOKEN"
```

**Claude Desktop**: open Settings, Developer, Edit config, and add this. `/path/to/paddy` is the Paddy program on a computer that can reach your server (on the server it is `/usr/local/bin/paddy`).

```json
{
  "mcpServers": {
    "paddy": {
      "command": "/path/to/paddy",
      "args": ["mcp", "--url", "http://192.0.2.10:8080"],
      "env": { "PADDY_MCP_TOKEN": "YOUR_TOKEN" }
    }
  }
}
```

Restart Claude Desktop. You'll know it worked when Claude lists the Paddy tools. Then ask: "Look at my printer's camera. Does the print look right?"

| Tool | What it does |
|---|---|
| `get_status` | The printer's state, job, temperatures and AI Watch's last answer. |
| `get_camera_frame` | One camera picture. |
| `get_model_picture` | The picture of what the print should look like. |
| `get_print_watch_history` | The last answers from AI Watch. |
| `report_verdict` | The program tells Paddy what it thinks: `status`, `problem`, `confidence` and `reason`. |
| `pause_print` | Only there if you turned on pausing by itself. |

## Fix a problem

**7. Find your symptom.** Each row says what happened, then what to do.

| What you see | What happened | What to do |
|---|---|---|
| **Can't reach the AI**, the icon is gray with a slash | Paddy could not get an answer from the address you typed, or the server is off. | Check the address and port, and that the server is on and on your network. Tap **Look once now**. If Paddy and MaiPai Home are on different computers, check that the `paddy-watch-tunnel` service is active. |
| The server refused the key | The key is missing, wrong, or has no vision scope. | Paste the key again in the **Key** box and tap **Save**. For MaiPai Home, make a key with the **vision** scope. |
| The server does not know that address or model (404) | The model name does not match what the server lists. | Copy the model name exactly as the server shows it. |
| The model did not answer in the form Paddy asked for | The model is too small, cannot see pictures, or talks too much. | Pick a larger model that can look at pictures. |
| Always **Unclear**, or the answer says it cannot judge | The picture is dark, blurred, or the toolhead hides the part. | Open the camera page. Clean the lens, turn the light on, and move the camera if the view is blocked. Five unclear looks in a row become an amber Health row about the camera. |
| Health says **Light looks off** or **Light is off** | The pictures were too dark, or the light was turned off during the print. | Turn the chamber light on. AI Watch turns it on by itself during a print unless you turned it off. |
| It never alerts | A single doubt never alerts. | Tap **Look once now** and read the answer. A warning needs two agreeing looks and an error needs three. Check that **Watch my prints** is on and a print is running. |
| False alarms | The model reads steam, glare or a shadow as trouble. | Treat each alert as a reason to look. Pick **Only failing** under **Alert me on**, try a larger model, and check the light and lens. The toolhead's blur is already ignored. |

Next: [Health](health.md) shows what the AI saw before a print starts and in its first layers, [Safety](safety.md) says what Paddy cannot do, [Alerts](alerts.md) shows how to choose who hears about a print, and [Privacy](privacy.md) lists everything Paddy sends out of your house.

## Still need help?

If AI Watch still does not work, open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say which place you chose and what **Look once now** said. Never paste your key or token.
