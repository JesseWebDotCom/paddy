# Paddy for the M5Stack Tab5

The Tab5 app puts Paddy on an M5Stack Tab5, a 5 inch touch computer, so it can sit on the wall next to your printer. It has no browser, so it runs its own app. It talks only to your Paddy server, never to the printer.

The guide for people is [docs/user/tab5-guide.md](../docs/user/tab5-guide.md). This page is the signpost for the code.

## Install it

Pick one. The Tab5 needs to be in download mode (hold the power button until the green light blinks) for the first two.

1. **Browser installer.** Open the Tab5 installer page of the docs site in Chrome or Edge and press **Install**. The page and its files are in [docs/user/tab5-install.md](../docs/user/tab5-install.md) and [docs/firmware](../docs/firmware).
2. **Command line.** `bash tools/flash-tab5.sh` downloads the newest `paddy-tab5.bin` from the release, checks its checksum and writes it to a connected Tab5. It needs `esptool` (`pip install esptool`).
3. **Build from source.** With ESP-IDF 6.1 installed for the ESP32-P4 (tested with v6.1.1):

   ```
   IDF_PATH=$HOME/esp/esp-idf-6.1.1 bash tab5/build.sh
   ```

   This writes `docs/firmware/paddy-tab5.bin` and the installer manifest. Flash it with either method above.

## First start

The Tab5 asks for your Wi-Fi (2.4 GHz) and the server's address, or offers the server it found on your network. Then it shows a 4-digit code to approve on a signed-in Paddy screen, or you can type the server's PIN. After that it opens Paddy every time it powers on. The Tab5 uses plain http, so don't use a server started with `--https`.

## Updates

The Tab5 asks your Paddy server for a newer build a minute after it connects and every 6 hours after that. The server hands out what is in the `firmware` folder of its data folder. Fill that folder with `tools/publish-firmware.sh` from a build made by `tab5/dev-flash.sh build`. The released `paddy-tab5.bin` is the USB install image, not the update image.

## Where the code lives

| Path | What it holds |
|---|---|
| `tab5/components/paddy_core` | Plain C with no hardware: event parsing, state mapping, offline screens, pairing, tones. |
| `tab5/components/paddy_ui` | Every screen, drawn with LVGL 9.6. |
| `tab5/main` | Wi-Fi, sign-in, the event stream, the camera, sound, updates and settings in flash. |
| `tab5/tests` | Host unit tests (`make -C tab5/tests`) and a run against a real server (`bash tab5/tests/live.sh`). |
| `tab5/sim` | A simulator that draws every screen on your computer (`make -C tab5/sim`). |

`make test` at the repository root runs the Tab5 tests with the rest. [TAB5.md](../TAB5.md) is the longer contract and design notes, and [PARITY.md](../PARITY.md) says which features the web app and the Tab5 each have.
