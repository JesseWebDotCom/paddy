# Paddy

### Add a touchscreen to your Bambu Lab printer.

Use an M5Stack Tab5, an old phone or tablet, or a browser on any screen.

Unofficial. Not endorsed by Bambu Lab.

## Links

- [Documentation](site:)
- [Install the server](docs:server)
- [Releases](https://github.com/JesseWebDotCom/paddy/releases)

## Screens

- [M5Stack Tab5](docs:tab5-guide): a screen for the wall or your desk. Start with the build guide.
- [Old phone or tablet](docs:clients): open the web app and set it to full screen.
- [iPhone or iPad](docs:web-app): open the web app in Safari, or add it to the Home Screen.
- [Any browser](docs:screens): a computer, a TV browser or a wall display.

## Server

A small server on your network does the work. [Set it up in about 5 minutes](docs:server).

## Watches your print for you

Every few minutes during a print, Paddy sends one camera picture to an AI you choose: MaiPai Home, or any OpenAI-compatible server such as Ollama, LM Studio or OpenAI. If the print looks like it is failing, you get an alert before a failed print wastes the spool. Any AI agent can join in through MCP.

It only alerts by default. Pausing a print is optional and off until you turn it on. Vision models make mistakes, so treat an alert as a reason to look. Pictures stay on your network unless you pick a remote service.

[How Print watch works](docs:print-watch) · [Connect an AI agent through MCP](docs:print-watch#use-it-from-claude-or-another-ai-program) · [Compare the ways to run it](docs:which-setup)

## What you can do

- **Watch a print:** progress, time left, temperatures, the camera and the filament in each AMS slot.
- **Control it:** pause, resume, stop (press and hold), the light, temperatures, fan and speed.
- **Start prints:** keep your sliced files in a library, check each one against your printer and filament, and print from a queue.
- **Watch for failures:** an AI looks at the camera and warns you early. See Print watch above.
- **Get alerts:** a message on your phone when a print finishes, fails or runs out of filament.
- **Your units:** temperatures, the clock and dates follow the country your server is in, and you can change each one.
