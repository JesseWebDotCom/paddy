# Paddy

### Add a touchscreen to your Bambu Lab printer.

Use an M5Stack Tab5, an old phone or tablet, or a browser on any screen.

Unofficial. Not endorsed by Bambu Lab.

## Links

- [Documentation](site:)
- [Install the server](docs:server)
- [Releases](https://github.com/JesseWebDotCom/paddy/releases)
- [Sponsor](https://github.com/sponsors/JesseWebDotCom)

## Screens

- [M5Stack Tab5](docs:tab5-guide): a screen for the wall or your desk. Start with the build guide.
- [Old phone or tablet](docs:clients): open the web app and set it to full screen.
- [iPhone or iPad](docs:web-app): open the web app in Safari, or add it to the Home Screen.
- [Any browser](docs:screens): a computer, a TV browser or a wall display.

## Server

A small server on your network does the work. [Set it up in about 5 minutes](docs:server).

## Watches your print for you

While a print runs, Paddy sends a camera picture every few minutes to an AI you choose: MaiPai Home, or any OpenAI-compatible server such as Ollama, LM Studio, llama.cpp, vLLM or a hosted service. It warns you only when two looks in a row agree, so one odd picture never raises an alarm. Any AI agent can join in through MCP.

It only alerts by default. Pausing a print is optional and off until you turn it on and type a phrase. Vision models make mistakes, so treat an alert as a reason to look.

[Set up AI Watch](docs:ai-watch) · [Connect an AI agent through MCP](docs:ai-watch#let-an-ai-agent-watch-too-through-mcp) · [Compare the ways to run it](docs:which-setup)

## What you can do

- **See the print at a glance:** one big colored word names the state, a picture of the printer shows the part growing and the nozzle and bed glowing as they heat, and the progress bar is the card at the bottom.
- **Know what to do next:** a pulsing **i** opens a sheet that says what is happening and what to do about it.
- **Control it:** big tiles for the nozzle, the bed, speed, fans, the light and motion, and Pause, Resume and a hold-to-stop button. Temperature, fan and speed need a printer that accepts commands: see [Troubleshooting](docs:troubleshooting#not-accepted).
- **Check your filament:** spool bars show how much is left, and the AMS humidity shows as a percent with a word: Dry, Good, Humid or Too humid.
- **Pick your look:** three themes (Pro, Playful and Detailed) in Dark, Light or Auto. Auto follows the room's light through the Tab5's front camera, and the screen can wake when someone walks up. Both are untested on a real Tab5. See [themes](docs:tab5-themes).
- **Start prints:** keep sliced files in a library with plate pictures, check each one against your printer and filament, and print from a queue.
- **Get warned early:** AI Watch looks at the camera, and checks that need no AI watch the heaters, a stalled print and printer faults. It works with [MaiPai Home](https://github.com/getmaipai/home) or any OpenAI-compatible AI.
- **Get alerts and your units:** a message on your phone when a print finishes, fails or runs out of filament. Temperatures, the clock and dates follow your country.
