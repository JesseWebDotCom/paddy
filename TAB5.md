# Tab5 client requirements

The M5Stack Tab5 has no web browser, so it needs its own app. It is not built
yet. This file is the contract for whoever builds it.

## What it talks to

Only the Paddy server: `GET /api/events` (server-sent events, JSON state),
`POST /api/cmd`, `GET /api/camera` (MJPEG), and `POST /api/login` once, with
the PIN. Keep the returned token in flash and send it as
`Authorization: Bearer <token>` with the header `X-Paddy: 1` on POSTs.
See docs/security.html.

## Offline screens (required)

The Tab5 is a wall screen that nobody is watching. It must never show a blank
or frozen screen. Show one full-screen message, in this order of priority, and
retry by itself with a short backoff (1 s, doubling to 30 s):

| When | Headline | Second line |
|---|---|---|
| The server cannot be reached (no events, connect fails) | Paddy is offline | Reconnecting... |
| The server answers with `problem: "code"` | Wrong access code | Update it on the Paddy server. |
| The server answers `online: false` | Printer offline | Last seen N min ago (from `lastSeen`) |
| The server answers 401 | Enter your PIN | (PIN pad, then sign in again) |

Text rules: the headline is at least 64 px and the second line at least 40 px
on the 1280x720 panel. One headline and one line. No paragraphs: the longer
checklist lives in the docs.

While offline, drop the camera stream. When the connection returns, remove
the message without a reboot.

## Other requirements

- Same screens, spacing (88 px targets) and hold-to-stop as `web/app.js`.
- First boot: ask for Wi-Fi and the server address once, then start Paddy by itself.
- Decode camera frames with the P4 hardware JPEG decoder.
- A chime on print finished through the speaker (not built in the server or web app yet).
