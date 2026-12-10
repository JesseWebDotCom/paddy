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

- **See the print:** four swipe pages: status, printer, print and camera. The state is one big word, with the time left.
- **Know what to do next:** short slots tell you the door tip for the filament in use, when not to touch, and when the plate is cool.
- **Control it:** pause, resume, hold to stop, the light, temperature presets, fan and speed. Temperature, fan and speed need a printer that accepts commands: see [Troubleshooting](docs:troubleshooting#not-accepted).
- **Start prints:** keep sliced files in a library with plate pictures, check each one against your printer and filament, and print from a queue.
- **Get warned early:** AI Watch looks at the camera, and checks that need no AI watch the heaters, a stalled print and printer faults. It works with [MaiPai Home](https://github.com/getmaipai/home) or any OpenAI-compatible AI.
- **Get alerts:** a message on your phone when a print finishes, fails or runs out of filament.
- **Your units:** temperatures, the clock and dates follow the country your server is in, and you can change each one.
