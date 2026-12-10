---
group: Set up
order: 10
type: explanation
audience: user
---
# Which setup is right for you

About 2 minutes to choose. You make two choices: where the Paddy server runs, and which screen you look at. They are separate. Pick one of each, then follow the one link in its row.

## Where the server runs

The server is one small program. It needs a machine that stays on and sits on the same network as your printer.

| Where it runs | Pick this if | Takes about | Steps |
|---|---|---|---|
| Linux or Raspberry Pi | You have a small always-on computer. This is the usual choice. | 5 minutes | [Linux install](server.md#linux) |
| Proxmox | You run Proxmox and want a small container made for you. | 5 minutes | [Proxmox script](server.md#proxmox) |
| Docker | You already run containers. | 5 minutes | [Docker steps](server.md#docker) |
| Mac | You have a spare Mac or a desk setup. | 5 minutes | [Mac install](server.md#mac) |
| The program by hand (binary) | You use Windows or another system, or you want to place the file yourself. | 10 minutes | [Other systems](server.md#other) |
| The demo | You want to look around first, with no printer. | 5 minutes | [Quickstart](quickstart.md) |

Not sure? Pick Linux or Raspberry Pi. The installer asks for your printer's address, serial number and access code, so have them ready: [Connect your printer](connect-printer.md) shows where to find them.

## Which screen you look at

| Screen | Pick this if | Takes about | Steps |
|---|---|---|---|
| A browser on a phone, tablet or computer | You want to start now. Nothing to buy or install. | 2 minutes | [Web app](web-app.md) |
| An M5Stack Tab5 wall screen | You want a screen that stays on near the printer. | 15 minutes | [Tab5 guide](tab5-guide.md) |

You can use both at once. Every screen talks to the same server. Which screens we have run, and which we have not, is on [Screens](screens.md).

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) and say what you have at home: the machine you want to run Paddy on and the screen you want to use.
