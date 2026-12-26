---
group: Use Paddy
order: 130
type: how-to
audience: user
---
# Alerts

If you set one shared alert address (see [One alert for the whole house](#one-alert-for-the-whole-house)), Paddy sends every alert there and never asks. Otherwise, when a print starts, Paddy asks if you want alerts. Say yes, pick your name, type your PIN, and you'll hear about it when it finishes, fails, runs out of filament or the printer goes offline.

## How it works for the people in your house

1. A print starts. Every open screen shows **Want alerts about this print?**
2. Tap **Yes, alert me**. Pick your name, or tap **Someone new**.
3. Type your own PIN (4 to 8 digits). This is not the Paddy sign-in PIN. It only stops someone else from changing your alerts.
4. Done. You get alerts for this print. Tap **Alert me for every print** if you want them every time.

The Alert me screen also has **Also first layer and almost done**. That adds two extra alerts: the first layer is finished (a good moment to check it), and the print is nearly complete. Everyone who is alerted also hears when the plate is cool.

The first person to answer closes the question on every screen. Tap **No thanks** to stop being asked about that print.

## Add yourself the first time

Tap **Someone new**, type a name and a PIN, and choose how to be reached:

| Choice | What happens | Good for |
|---|---|---|
| **This device** | Your browser asks to show notifications, and alerts then pop up on this phone or computer even when Paddy is closed. No other app. Needs https, and on an iPhone you must add Paddy to the Home Screen first. The alert goes through your browser maker's push service (Apple, Google or Mozilla), which sees that a message was sent but not what it says. | Phones, once https is set up. We have not tried it on a real phone. |
| **ntfy app** | Paddy makes a private topic name and shows a QR code for it. Scan it with your phone, or install the free [ntfy](https://ntfy.sh) app, tap +, and type the topic. Alerts then pop up like any notification. | Phones. The easiest way today. |
| **Web address** | Paddy sends a JSON message to an address you give it. | Home Assistant, a smart plug, your own script. |
| **Later** | No phone alerts yet. Screens still play tones. | Trying it out. |

Use **Menu, Alert people** to test, add a way to reach someone, or remove them. **Test** sends a sample alert so you know it works before a print needs it.

## What you get

| When | Message |
|---|---|
| A print finishes | "Benchy is finished." |
| A print fails | "Benchy failed." |
| Filament runs out | "Filament ran out. Benchy is paused." and the printer's message |
| The printer pauses on another error | "Benchy is paused." and the printer's message and code |
| Filament is low (once per print) | "Filament is running low." |
| The printer stays offline for 2 minutes | "The printer is offline." |

A short Wi-Fi blip does not send anything.

> [!WARNING]
> **What leaves your home.** Alerts are the one place Paddy talks to the internet, and only after someone picks a phone method. By default, ntfy topics live on the public ntfy.sh server. That server sees the message text and the topic name, so the message leaves your home, and anyone who learns the topic can read it. Run your own ntfy server and start Paddy with `PADDY_NTFY_SERVER=https://ntfy.example.com` (or `--ntfy-server`) to keep alerts on your network. A web address you give Paddy gets the message too, so only use addresses you trust.

## One alert for the whole house

If you want one shared destination that always gets every alert, no questions asked, set `PADDY_NTFY_URL` to a topic address, `PADDY_WEBHOOK_URL` to a web address, or `PADDY_BARK_URL` to a Bark router. With any of these set, Paddy stops asking "Want alerts about this print?", and **Menu, Alert people** becomes **Menu, Alerts**: it names where every alert goes and has a **Send a test alert** button (on the Tab5 it is a plain page, with the button in the web app). The JSON looks like this:

```
{"event":"failed","printer":"Garage printer","job":"Benchy","message":"Benchy failed.","time":"2026-12-05T05:11:21Z"}
```

The event is one of `done`, `failed`, `runout`, `lowfil` or `offline`.

## If nothing arrives

1. Open **Menu, Alert people** and tap **Test** next to your name. It says if the address can't be reached.
2. Check that you subscribed to the right topic in the ntfy app.
3. Check that the machine running Paddy can reach the internet (or your own ntfy server).
4. Look at Paddy's log for "Alert not sent" and the reason.

## Still need help?

If alerts still don't arrive, open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say which method you chose and what **Test** said.
