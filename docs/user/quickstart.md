---
group: Try it
order: 10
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

## Watch your prints with AI

Once your own printer is connected, [Print watch](print-watch.md) can send a camera picture every few minutes to an AI you choose (MaiPai Home or any OpenAI-compatible server) and alert you if a print looks like it is failing. It alerts only; pausing is optional and off. It takes about 5 minutes. AI agents can join in through [MCP](print-watch.md#use-it-from-claude-or-another-ai-program).

## Next

Ready for your own printer? Go to [Connect your printer](connect-printer.md).

## Still need help?

If the demo doesn't start, open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with the last lines the terminal printed.
