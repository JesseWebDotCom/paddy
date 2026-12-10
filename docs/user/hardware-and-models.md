---
group: Hardware and screens
order: 190
type: reference
audience: user
---
# Hardware and models

Paddy works with Bambu Lab printers and runs on the M5Stack Tab5 and in a web browser. The two pages below hold the tables. This page says what to check before you buy or set up anything.

## What you need

- A Bambu Lab printer on your home network. The printer's own model decides what Paddy can show. See [Printers](printers.md) for each model, its camera and its sensors.
- A machine that stays on for the Paddy server, such as a Raspberry Pi, a spare computer, a NAS or a container. The program is about 12 MB. See [Which setup is right for you](which-setup.md).
- A screen: any modern browser, or an M5Stack Tab5. See [Screens](screens.md) for the browsers and Tab5 boards we have run.

## What we have run

Paddy was built on a Bambu Lab P1S and an M5Stack Tab5 V2, and those are the two things we have run. Everything else is Untested: it may work, partly work or not at all. We keep the full list, with the reason for each row, on the [Printers](printers.md) and [Screens](screens.md) pages, and we change a row to Tested only after we run it.

## Quick answers

| You have | What to read |
|---|---|
| A P1S | [Connect your printer](connect-printer.md), then [Set up the server](server.md). This is the model we run. |
| Another Bambu Lab printer | [Printers](printers.md) first. It lists what Paddy expects from your model. |
| A different brand | Not supported. |
| Bambu firmware that blocks temperature or fan changes | Some firmware from 2025 on refuses those commands unless the printer allows third-party control. Everything else works. See [If the printer did not accept a change](troubleshooting.md#not-accepted). |
| An M5Stack Tab5 | [Tab5 guide](tab5-guide.md). V2 is the board we run. V1 is Untested. |
| An iPad, Android tablet or old phone as a wall screen | [Web app](web-app.md) and [Screens](screens.md). Those devices are Untested. |

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say your printer model and firmware version and which screen you want to use.
