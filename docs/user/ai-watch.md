---
group: Use Paddy
order: 135
---
# AI Watch

AI Watch looks at your camera while a print runs and tells you when something looks wrong, such as a tangle of loose filament. It is not a safety device: read [Safety](safety.md) first. It is off until you turn it on, and it only alerts you. It does not stop or pause anything unless you switch that on yourself.

**About 5 minutes to set up.** You need a vision model: a program that can look at a picture and answer in words. MaiPai Home has one. So do Ollama, LM Studio and many others.

**Your pictures stay on your network unless you point AI Watch at a remote service such as OpenAI or Anthropic.**

## Turn it on

1. Open the menu and tap **AI Watch**.
2. Pick **MaiPai Home** (its address and model are filled in), or **Any OpenAI-compatible server** and type the server's address and the model's name, or **Anthropic** and paste your key.
3. If the server wants a key, paste it in the **Key** box and tap **Save**. The key stays on the server. Paddy never shows it again and never writes it in a log.
4. Tap **Look once now**. You'll know it worked when Paddy shows what the model said about the camera right now.
5. Switch on **Watch my prints**.

If Paddy runs on a different computer than MaiPai Home, see [Use MaiPai Home from a server on another computer](#use-maipai-home-from-a-server-on-another-computer).

## Paddy needs the AI to agree before it warns you

One odd picture is never enough. A shadow, a reflection or a moving toolhead can fool a model for a single frame, so Paddy waits for the AI to agree with itself:

- **First doubt:** the eye shows a quiet **Checking again** state. Nothing turns orange, nothing beeps, nothing is sent to your phone. About 12 seconds later Paddy takes a fresh picture and sends the model the older and the newer one together, so it can see whether the trouble is still there.
- **Warning (orange):** two looks in a row about the same kind of problem.
- **Error (red):** three agreeing failing looks within 10 minutes, or two failing looks that were both at least 90 percent sure.
- **Smoke or flame:** the fastest path. Two agreeing looks within 30 seconds, with a new look every 10 seconds.
- **If the next look says all is well,** the doubt is dropped and the count starts over.

A program that reports a verdict through MCP counts as one look, the same as Paddy's own. Automatic pausing, if you turned it on, waits for an error confirmed this way. Open the eye to see how many looks agreed, and when.

## What AI Watch looks for, and what it ignores

Each look gets one of five classes, and each class has its own rule:

- **Print:** loose strands, a part that came off or was knocked over, a plate out of place, a toolhead that hangs loose or hit the part. Two agreeing looks make a warning, three an error.
- **Safety:** smoke or flame. Two agreeing looks within 30 seconds, with a new look every 10 seconds.
- **Camera:** no picture or a black picture, a frozen picture, a blocked lens, a picture blurred all over, or steam or glare over the part. Three looks in a row make an amber Health row, **Can't see the part**. It never raises a print alert and it is never ignored.
- **Light:** the picture is too dark to judge. Three looks in a row make an amber Health row, **Light looks off**.
- **Unclear:** the part is in view but one picture cannot be judged, for example when the toolhead hides part of it. It raises nothing. Five in a row count as a camera problem.

The toolhead, the gantry and the nozzle are normally blurred while they move. That is normal and never a finding, and Paddy checks sharpness only on the lower two thirds of the picture, where the plate and the part are. A picture that is dark or smeared all over is taken again up to three times, a few seconds apart, before it counts. If the AI says "warning" while its own words say the part looks fine ("mostly intact", "no sign of"), Paddy ignores that look.

## The chamber light

AI Watch also manages the chamber light. When the picture is too dark to judge during a print, Paddy turns the light on. It never does this when the printer is idle. The activity log says "AI Watch turned the light on", and the light button shows a small **auto** mark while Paddy owns the light.

When the printer stops, the usual light timeout applies to every light, including one AI Watch turned on. In **Settings**, **Turn the light off after** takes 1, 5, 10, 15 or 30 minutes, or Never (5 by default). Paddy cannot see motion inside the printer, so it counts the time since the printer stopped printing, heating or moving the toolhead. The light stays on while someone has the camera open and while AI Watch takes its last look at a finished print. If you turn the light on yourself while the printer is idle, you get the full delay again. While the timer counts down, the light button shows "Light off in 4 min".

If you turn the light off during a print, Paddy leaves it off for the rest of that print and Health shows an amber row, **Light is off**, with the line "AI Watch cannot see; turn it on". There is no separate switch: switching AI Watch off ends all of this.

## What it does

- While a print runs, Paddy takes one camera picture every few minutes (3 by default; you can pick 1 to 15) and asks the model whether the print looks right. It also looks once more when the print ends.
- With each picture it sends the print's name, the layer, the percent done, the filament and the print file's own picture of the finished plate, so the model knows what the part should look like.
- The answer is one of **ok**, **warning** or **failing**, with a short reason and the kind of problem: tangled filament, a part that came off, a lump on the nozzle, shifted layers, nothing coming out, smoke, a flame, the toolhead hanging loose or having hit the print, the build plate out of place, a print knocked loose, or something else.
- A small eye sits at the top right of the print screen. Green is watching and all is well. Orange with a mark is a possible problem. A red triangle is a failing print. Gray with a slash means the AI did not answer. Tap it to see the last look, how sure the AI was, how often it looks and which AI it is.
- When two looks in a row agree on a possible problem the top card turns orange and says **CHECK PRINT**. When three failing looks agree it turns red and says **PRINT FAILING**. The Pause button turns orange, or Hold to stop turns red. Nothing is paused or stopped for you unless you switched that on.

## When it alerts you

Nothing alerts you from one picture. A warning needs two agreeing looks, an error needs three (see above). Smoke or a flame is the fastest path: two agreeing looks within 30 seconds, and Paddy then keeps looking every 30 seconds for 5 minutes. Each kind of trouble alerts once, then stays quiet until the print looks fine again or gets worse.

An alert reaches the same places as your other alerts: your phone, ntfy or a webhook, and the screens play their warning tone. The alert says why, and the camera picture is on the AI Watch page. Under **Alert me on** you can choose **Only failing** to skip warnings. Quiet hours still silence the tone but not the message.

A model can be wrong, especially in a dark or blurry picture. Treat an alert as a reason to look, not as proof.

## Pause by itself (off)

You can let AI Watch send one command, **Pause**, when it is sure a print is failing (an error confirmed by three looks). To turn it on, type `pause my prints` in the box on the AI Watch page and switch it on. It cannot stop a print, and you resume from the printer or any Paddy screen. It is off unless you do this.

## Use it from Claude or another AI program

Paddy also speaks MCP, so an AI program such as Claude Desktop or Claude Code can look at your printer and camera, and post its own verdict. Open **AI Watch**, tap **Show the token**, and copy the token. It works like a password: anyone who has it can read your status and camera picture, so keep it private. **Make a new token** replaces it.

What the program can do:

| Tool | What it does |
|---|---|
| `get_status` | The printer's state, job, temperatures and AI Watch's last answer. |
| `get_camera_frame` | One camera picture. |
| `get_model_picture` | The picture of what the print should look like. |
| `get_print_watch_history` | The last answers from AI Watch. |
| `report_verdict` | The program tells Paddy what it thinks. A failing verdict from a program alerts at once. |
| `pause_print` | Only there if you turned on pausing by itself. |

**Claude Code**, in a terminal (use your Paddy's address and token):

```
claude mcp add --transport http paddy http://paddy.local:8080/mcp --header "Authorization: Bearer YOUR_TOKEN"
```

**Claude Desktop**: open Settings, Developer, Edit config, and add this. `paddy` is the path to the Paddy program on a machine that can reach your Paddy server.

```
{
  "mcpServers": {
    "paddy": {
      "command": "/path/to/paddy",
      "args": ["mcp", "--url", "http://paddy.local:8080"],
      "env": { "PADDY_MCP_TOKEN": "YOUR_TOKEN" }
    }
  }
}
```

Restart Claude Desktop. You'll know it worked when Claude lists the Paddy tools. Then ask: "Look at my printer's camera. Does the print look right?"

## Use MaiPai Home from a server on another computer

If Paddy runs on one computer and MaiPai Home on another, Paddy cannot talk to MaiPai Home's vision model straight away. MaiPai Home accepts app keys only on its own computer's loopback address (`127.0.0.1`, port 8770). It never accepts them from your home network, so nothing else in the house can use a key it hands out. The safe way across is an SSH tunnel: Paddy's computer opens one locked-down connection to MaiPai Home's computer, and AI Watch talks to `http://127.0.0.1:8770` on its own side.

**About 10 minutes.** You need to be able to sign in to both computers, and SSH must be on in the one that runs MaiPai Home.

1. On MaiPai Home, open the admin page and make an app key for Paddy with the **vision** scope. Paste it in AI Watch's **Key** box and tap **Save**.
2. On Paddy's computer, make a key for this tunnel alone: `ssh-keygen -t ed25519 -N "" -f /etc/paddy/watch-tunnel/id_ed25519`. Only the account Paddy runs as can read it.
3. On MaiPai Home's computer, add this one line to `~/.ssh/authorized_keys`, with the public key from step 2 in place of `KEY` (back the file up first):

   ```text
   restrict,port-forwarding,permitopen="127.0.0.1:8770",command="/usr/bin/false" ssh-ed25519 KEY paddy print watch tunnel
   ```

4. On Paddy's computer, save MaiPai Home's host key so Paddy only ever talks to the real computer: run `ssh-keyscan -t ed25519 192.0.2.10`, compare the fingerprint with `ssh-keygen -lf /etc/ssh/ssh_host_ed25519_key.pub` run on MaiPai Home's computer, and add the line to the tunnel's `known_hosts` only if they match.
5. Make a service named `paddy-watch-tunnel` that keeps this running and restarts it if it stops: `ssh -N -L 127.0.0.1:8770:127.0.0.1:8770 -o ExitOnForwardFailure=yes -o ServerAliveInterval=15 -o ServerAliveCountMax=3 -o StrictHostKeyChecking=yes -i /etc/paddy/watch-tunnel/id_ed25519 you@192.0.2.10`.
6. In AI Watch, pick **MaiPai Home** (its address `http://127.0.0.1:8770` is already filled in) and tap **Look once now**. You'll know it worked when Paddy shows what the model said about the camera.

**What the tunnel key can do.** It can open that one port on MaiPai Home's computer and nothing else. The `restrict` option turns off everything else, `permitopen` allows only port 8770 on that computer itself, and `command="/usr/bin/false"` means it can never start a shell.

**If the tunnel drops.** AI Watch shows a gray eye and the line **Can't reach the AI**, and Health says to check that MaiPai Home is running. Nothing is paused or stopped. When the tunnel comes back, the next look works and the eye turns green by itself, within a few minutes.

**To remove it.** Do any of these; the first one is enough to cut access:

1. On MaiPai Home's computer, delete the line that ends in `paddy print watch tunnel` from `~/.ssh/authorized_keys`.
2. On Paddy's computer, stop and turn off the service: `systemctl disable --now paddy-watch-tunnel`.
3. On MaiPai Home's admin page, revoke Paddy's app key.

## If it doesn't work

| What you see | What to do |
|---|---|
| The vision server refused the key | Paste the key again in the Key box and tap Save. |
| Could not reach the vision server | Check the address, and that the server is on and on your network. |
| The model did not answer in the form Paddy asked for | The model is too small or too chatty. Pick a bigger vision model. |
| The vision server does not know that address or model (404) | Check the model's name exactly as the server lists it. |
| AI Watch shows **Can't reach the AI** and Paddy runs on another computer | Check that MaiPai Home is running and that the `paddy-watch-tunnel` service is active on Paddy's computer. It reconnects by itself. |
| It never alerts | Look once now, and read the answer. AI Watch alerts when two looks agree on a warning, or three on a failing print. |

Next: [Health](health.md) shows what the AI saw before a print starts and in its first layers, [Safety](safety.md) says what Paddy cannot do, [Alerts](alerts.md) shows how to choose who hears about a print, and [Privacy](privacy.md) lists everything Paddy sends out of your house.

## Still need help?

If AI Watch still does not work, open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say which provider you chose and what **Look once now** said. Never paste your key or token.
