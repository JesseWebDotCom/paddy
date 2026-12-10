---
group: Try it
order: 10
type: tutorial
audience: user
---
# Quickstart

Paddy adds a touchscreen to your Bambu Lab printer: an [M5Stack Tab5](tab5-guide.md), an old [phone or tablet](clients.md), or any browser. To see what you would get, run it with a pretend printer and look at every screen. It takes about 5 minutes and needs no printer or touchscreen.

## What you need

- [Go](https://go.dev/dl/) 1.26 or newer.
- Git.

## Steps

1. Get the code and start the demo: 
   ```
   git clone https://github.com/JesseWebDotCom/paddy
   cd paddy
   go run . --demo
   ```
2. Look at the terminal. It prints a line that starts `Your PIN`.
3. Open `http://localhost:8080` in a browser and type that PIN.

You'll know it worked when you see a print at about a third done with a moving camera picture. Tap **Pause**. A confirmation appears, and after you confirm, the status changes to Paused.

## Try other situations

While the demo runs, pick a situation with one request. This one runs the printer out of filament:

```
curl -X POST 'http://localhost:8080/demo/scenario?name=runout'
```

The names are in [Develop](../dev/develop.md#demo). The demo also fills the library, queue, photos and history so every screen has something to show.

## Look at the front page

The demo shows the real front page. Swipe sideways, or tap a dot at the top, to see the printer, print and camera pages. Pick a state to see how the page changes:

```
curl -X POST 'http://localhost:8080/demo/scenario?name=warming'
curl -X POST 'http://localhost:8080/demo/scenario?name=finished-hot'
curl -X POST 'http://localhost:8080/demo/scenario?name=ai-warning'
```

![Web app: WARMING UP in amber with the bed at 156 F of 167 F, a Printing starts soon row, and Cancel and Details buttons](../img/web-home-warming-light.png)

*Warming up on the web.*

## Watch your prints with AI

Once your own printer is connected, [AI Watch](ai-watch.md) can send a camera picture every few minutes to an AI you choose (MaiPai Home or any OpenAI-compatible server) and alert you if two looks in a row agree that a print is failing. It alerts only; pausing is optional and off. [The setup guide](ai-watch.md) takes about 10 minutes. AI agents can join in through [MCP](ai-watch.md#let-an-ai-agent-watch-too-through-mcp). To see what the warning looks like first, run the `ai-warning` scenario above.

## Next

Ready for your own printer? Go to [Connect your printer](connect-printer.md).

## Still need help?

If the demo doesn't start, open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with the last lines the terminal printed.
