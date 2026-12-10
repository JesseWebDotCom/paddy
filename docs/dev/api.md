---
group: Build
order: 20
type: reference
audience: developer
---
# API

Everything the screens do goes through a small web API on the same port as the web app. You can use it from a script, Home Assistant or your own app.

The list of routes is checked against the code by `tools/parity.py` (see [Develop](develop.md#parity)), so a route that exists is listed in `parity.json`. We haven't tested the examples against Home Assistant or any other tool outside this project. They show the shape of each call.

## Sign in

```
curl -s -XPOST http://192.0.2.10:8080/api/login \
  -H 'X-Paddy: 1' -d '{"pin":"12345678","name":"My script"}'
```

The answer holds a `token`. Send it on every call as `Authorization: Bearer <token>`. A token lasts a year and can be removed in **Menu, Signed-in screens**. Every call that changes something also needs the header `X-Paddy: 1`. Use the view-only PIN (see [Security](../user/security.md)) to get a token that can read but not control.

### Pairing, for a client with no keyboard

`POST /api/pair/request` with `{"name":"Tab5"}` and the header `X-Paddy: 1` returns an `id` and a 4-digit `code`. Show the code, then poll `GET /api/pair/poll?id=...` every 2 seconds until it returns `approved` with a `token` (once only), `denied` or `expired`. A request expires after 5 minutes. A signed-in screen approves it with `POST /api/pair/approve` or refuses it with `/api/pair/deny`.

### Finding the server

The server announces itself with multicast DNS as `_paddy._tcp`, with the web port in the SRV record, so a client on the same network can find it without an address. `--no-mdns` turns that off. `GET /healthz` needs no sign-in and answers `{"ok":"true","version":"...","printer":"online"}`.

## Read

| Call | What it returns |
|---|---|
| `GET /api/state` | The printer's status: phase, job, percent, minutes left, layers, temperatures, fans, speed, light, AMS trays, error text and code, notices, and what the model can do. |
| `GET /api/events` | The same state as a live stream (server-sent events), one message per change. The screens use this instead of polling. |
| `GET /api/camera` | The camera as an MJPEG stream, on the printers whose camera Paddy supports. |
| `GET /api/history`, `/api/audit` | Recent prints with totals and maintenance counters; who changed what, newest first. |
| `GET /api/snapshots` | Photos taken when prints ended, newest first. Fetch one with `/api/snapshots/get?name=...`. |
| `GET /api/library`, `/api/library/thumb` | The print library with plates, time and filament, and each file's plate picture. |
| `GET /api/queue`, `/api/printer-files`, `/api/print/objects`, `/api/print/info` | The queue; files on the printer; the objects on the current plate; what the current print is (title, designer, filaments, and `makerworld`, the model's page when the file came from MakerWorld). |
| `GET /api/timelapse`, `/api/timelapse/play`, `/api/timelapse/thumb`, `/api/timelapse/videos`, `/api/timelapse/video` | Picture recordings and how to play them; the printer's own videos and one video to play or save. |
| `GET /api/settings`, `/api/sites` | The cost, timelapse and light settings; the list of model sites. |
| `GET /api/server`, `/api/printers`, `/api/session` | Version, uptime, addresses and signed-in screens; the printer's details; this token's role. |
| `GET /api/people`, `/api/push/key`, `/api/devices`, `/api/pair/pending` | People who get alerts; the key for browser push; signed-in screens; screens waiting to be approved. |
| `GET /api/firmware`, `/api/firmware/image` | The Tab5 build this server offers (404 when none is published) and the image itself. |

## Control

`POST /api/cmd` with a JSON body:

| Action | Body |
|---|---|
| Pause, resume, stop | `{"action":"pause"}`, `"resume"`, `"stop"` |
| Light | `{"action":"light","on":true}` |
| Speed | `{"action":"speed","value":3}` (1 Silent to 4 Ludicrous) |
| Fan | `{"action":"fan","kind":"part","value":50}` (`part`, `aux`, `exhaust`) |
| Temperature | `{"action":"heat","kind":"nozzle","value":220}` (`nozzle` 0 to 300, `bed` 0 to 110) |
| Move, home, extrude | `{"action":"move","kind":"X","value":10}`, `{"action":"home"}`, `{"action":"extrude","value":10}`. Only when the printer is idle, and extrude needs a nozzle of at least 170 degrees. |

Printing: `POST /api/library/upload` (a multipart file), `POST /api/library/fetch` with `{"url":"https://..."}` (adds a file, never prints), `POST /api/print/check` and `/api/print/start` with `{"source":"library","name":"Cubes.gcode.3mf","plate":1,"useAms":true,"ams":[0],"options":{"bedLeveling":true}}`, `/api/queue/add`, `/schedule` and `/start`, and `POST /api/print/skip` with `{"ids":[207]}`. A refused call answers with a plain message you can show a person.

## Home Assistant, built in

Point Paddy at the MQTT broker Home Assistant uses and the printer shows up by itself, with sensors for state, progress, time left, temperatures, job and layer, a connection sensor, a light switch, and Pause, Resume and Stop buttons:

```
PADDY_HA_BROKER=homeassistant.local PADDY_HA_USER=paddy PADDY_HA_PASSWORD=secret ./paddy
```

Add `--ha-tls` if the broker uses TLS. The password is only read from `PADDY_HA_PASSWORD`, never from an option, so it does not show in the process list. This was tested against a pretend broker, not a real Home Assistant.

## Home Assistant with the API instead

A sensor for progress (replace the token and address):

```
rest:
  - resource: http://paddy.local:8080/api/state
    headers:
      Authorization: "Bearer YOUR_TOKEN"
    scan_interval: 30
    sensor:
      - name: "Printer progress"
        value_template: "{{ value_json.percent }}"
        unit_of_measurement: "%"
      - name: "Printer state"
        value_template: "{{ value_json.phase }}"
```

To react to events instead of polling, set a webhook in the [Alerts](../user/alerts.md) page and use it as an automation trigger.

## Region and units

`GET /api/region` answers the region the server detected from its time zone and the units that go with it. The state stream carries `tempUnit`, `clock24` and `dateOrder` so every screen formats the same way. All limits are kept in degrees Celsius and converted only to show them. See [Region and units](../user/region-and-units.md).

## AI Watch and MCP

Paddy can ask a vision model whether a print looks right, and speaks MCP at `/mcp` for AI programs. Routes, the verdict format and the tool list are on [AI Watch and MCP](print-watch.md).

## Other changes

All of these are `POST` and need `X-Paddy: 1`: `/api/logout`, `/api/maintenance/done`, `/api/alerts/dismiss`, `/api/devices/role`, `/api/library/delete`, `/api/queue/remove`, `/api/queue/dismiss`, `/api/timelapse/delete`, `/api/timelapse/sync`, `/api/timelapse/video/delete`, `/api/settings`, and the people routes `/api/people/create`, `method`, `subscribe`, `push`, `test` and `remove`. The Tab5 also uses `/api/tab5/want`, `/api/tab5/screen`, `/api/tab5/boot`, `/api/tab5/boots` and `/api/tab5/sound` for its screen mirror, restart report and speaker report.

## Still need help?

Open an [issue](https://github.com/JesseWebDotCom/paddy/issues) with the call you made and the answer you got. Leave out your token.
