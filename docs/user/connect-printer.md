---
group: Set up
order: 20
type: how-to
audience: user
---
# Connect your printer

Paddy needs three things from your printer: its IP address, its serial number and its access code. All three are on the printer's own screen. It takes about 10 minutes.

> [!NOTE]
> **The Bambu app keeps working.** Paddy talks to the printer over your home network, next to Bambu Studio and the Bambu app. We don't ask you to change any mode on the printer. Paddy sends commands to the printer, so don't start two things at once, such as two prints.

## What you need

- The printer, turned on and joined to your home Wi-Fi.
- The machine that will run the Paddy server, on the same network. See [Set up the server](server.md).

## Find the three details

1. On the printer's screen, open the network settings (**WLAN**). Write down the **IP address**.
2. On the same screen, find the **Access Code**. It has 8 characters.
3. Find the **serial number** in the device information, or on the sticker on the printer.

Menu names change a little between printer models and firmware versions. If you can't find one, search [Bambu Lab's wiki](https://wiki.bambulab.com/) for your model.

You'll know you have them when you hold an address like `192.0.2.40`, a serial number like `01P00A000000000` and an 8-character code.

## Keep the address from changing

Give the printer a fixed address in your router, so its IP address never changes. If it changes, Paddy shows "Printer offline" until you update the address.

## Give them to Paddy

The install scripts ask for the three details and save them for you. To start Paddy by hand instead:

```
PADDY_PRINTER_IP=192.0.2.40 \
PADDY_SERIAL=01P00A000000000 \
PADDY_ACCESS_CODE=12345678 \
./paddy
```

Use your own values. The access code is never taken as a command-line option, so it doesn't show in the process list. Set your model with `PADDY_MODEL` if it isn't a P1S (see [Printers](printers.md)).

The first start prints a PIN. Open `http://localhost:8080` (or the address of the machine running Paddy) and type it. You'll know it worked when the top left says **Online**.

Check the time zone once. Paddy uses the zone of the first browser that signs in, so the clock and "Ready by" are usually right at once. If they are not, choose your zone in **Settings**, **Costs**, **Time zone** (on the Tab5, **Sounds & units**).

## If it doesn't connect

See [If Paddy says it can't connect](troubleshooting.md#cant-connect). Paddy also writes a plain message in its log that says what to check.

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say your printer model and firmware version, and leave out your access code.
