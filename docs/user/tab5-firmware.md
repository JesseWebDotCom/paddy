---
group: Use the Tab5
order: 156
type: how-to
audience: user
---
# Update the Tab5 firmware

The Firmware page shows two things: the printer's firmware version and the Tab5's own app version. You can install a Tab5 update here. The printer card is view only. Install printer updates on the printer or in Bambu Studio.

![Tab5: the Firmware page with two cards, Printer and This screen, each showing the installed version, and a Check for update button for the Tab5.](../img/tab5-v7-firmware.png)

*Firmware: the printer card is view only, and the Tab5 card can check for and install an update.*

## Check for a Tab5 update

1. Tap **Settings**, then **Firmware**.
2. Look at the **This screen** card. It says Up to date, or it names a new version.
3. Tap **Check for update** to ask again.
4. When a new version is ready, tap **Update**.

You'll know it worked when the Tab5 restarts and the card shows the new version. The Tab5 gets its update from your Paddy server, never from the internet. It asks the server a minute after it connects and then every 6 hours. The download picks up where it stopped if Wi-Fi drops. For how the server gets the file, see [Paddy on the M5Stack Tab5](tab5-guide.md#updates-over-wi-fi).

A badge on the Firmware row in Settings means an update is ready.

## The printer card

The **Printer** card shows the installed version. When Bambu has a newer one, it says "A new version is ready. Install it on the printer or in Bambu Studio." and "Not while a print runs." Paddy does not install printer firmware.

## Restart safety

If the Tab5 stops working and restarts by itself, it starts in [safe mode](tab5-safe-mode.md) and shows the Pro theme.

## See also

- [Settings map](tab5-settings.md)
- [Updates](updates.md)

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with the version on the card and what the Tab5 showed.
