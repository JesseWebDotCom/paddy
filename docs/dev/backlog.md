---
group: Build
order: 30
type: explanation
audience: developer
---
# Backlog

Features that the Bambu Handy app has and Paddy does not, found in the review of 6 December 2026. This page is for people who change the code and for the owner, who picks what to build next. Each one is a short issue draft in `.github/issues/`. Nothing here is built, and nothing has been posted as a GitHub issue yet.

Paddy has, today: skip objects, plate choice, speed modes, temperature and fan controls, jog and home, printer error text, alerts (ntfy, web address, web push), history with print again, the chamber light and a queue. Paddy has no cloud relay for use away from home, on purpose; [Remote access](../user/remote-access.md) shows the private-network way.

## Missing

| Feature | What someone wants | Draft |
|---|---|---|
| More than one printer | One Paddy for all their printers | [multiple-printers](https://github.com/JesseWebDotCom/paddy/blob/main/.github/issues/multiple-printers.md) |
| Edit a filament slot | Set the material and color from the screen | [edit-ams-slot](https://github.com/JesseWebDotCom/paddy/blob/main/.github/issues/edit-ams-slot.md) |
| Load and unload filament | Swap spools without going to the printer | [load-unload-filament](https://github.com/JesseWebDotCom/paddy/blob/main/.github/issues/load-unload-filament.md) |
| Calibration | Start bed leveling, flow and vibration routines | [calibration](https://github.com/JesseWebDotCom/paddy/blob/main/.github/issues/calibration.md) |
| Printer firmware update | Install a new printer firmware from Paddy | [printer-firmware-update](https://github.com/JesseWebDotCom/paddy/blob/main/.github/issues/printer-firmware-update.md) |
| Camera recording | Save a video from the camera | [camera-recording](https://github.com/JesseWebDotCom/paddy/blob/main/.github/issues/camera-recording.md) |
| MakerWorld sign-in | Print from their saved models | [makerworld-account](https://github.com/JesseWebDotCom/paddy/blob/main/.github/issues/makerworld-account.md) |

## Partly there

| Feature | What is missing | Draft |
|---|---|---|
| AMS humidity | The web app shows it only when very damp | [ams-humidity-web](https://github.com/JesseWebDotCom/paddy/blob/main/.github/issues/ams-humidity-web.md) |
| Timelapse | A viewer for pictures, but no video file | [timelapse-mp4](https://github.com/JesseWebDotCom/paddy/blob/main/.github/issues/timelapse-mp4.md) |

None of these has been tried on a real printer, because none is built. Printing from a pasted link or a QR code already works; the gap is the MakerWorld library behind it.
