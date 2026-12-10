---
group: Build
order: 25
type: explanation
audience: developer
---
# AI Watch and MCP

How the server looks at a print through its camera, and how outside AI programs reach Paddy. Users: see [AI Watch](../user/ai-watch.md).

## Parts

- `internal/watch`: the settings store, the question sent to a vision model, the answer parser and the alert rules. No HTTP server and no printer in it.
- `internal/server/printwatch.go`: the timer, the camera grab, the alert, the pause, and the `/api/watch` routes.
- `internal/server/mcp.go`: the MCP server at `/mcp`.
- `paddy mcp` (`main.go`, `internal/watch/stdio.go`): the same MCP over standard input and output, forwarding to a running server.
- `web/watch.js`: the settings page and the Watching chip.

## The loop

`EnableWatch` starts a 15 second timer. Each tick `watchTick` checks the setting (off by default), the camera, the printer being online, and the phase. While the phase is `printing` or `paused` it looks every `minutes` (1 to 60, default 3), and every 30 seconds for 5 minutes after a smoke or flame verdict (`watch.EmergencyEvery`, `EmergencySpan`). When the server sees a print end (`EndedAt` set, not one already there at start-up) it looks once more. One look at a time (`busy`).

A look grabs one frame by holding the camera like a viewer does (`acquireCam`), so the printer still sees one connection. It sends the frame, the job name, the layer and percent, the active filament types and colors, and the plate picture of the print file (read once per job, shrunk to 384 pixels) to the model.

## What is sent

`watch.Ask` sends one chat request. The fixed prompt is `watch.Prompt`; the model must answer one JSON object:

```
{"status":"ok|warning|failing","problem":"spaghetti|detached|blob|layer-shift|no-extrusion|smoke|flame|toolhead-off|plate-off|knocked-loose|toolhead-hit|first-layer|plate-not-clear|plate-type|other|none","confidence":0.0,"reason":"one sentence"}
```

(The prompt also asks for a leading `seen` sentence, which helps small models; Paddy ignores it.) The parser accepts a code fence or a reasoning block around the object, clamps confidence to 0..1, forces `problem` to `none` for `ok`, and trims the reason to 240 characters. Anything else is `ErrForm`.

| Provider | Address Paddy calls | Headers |
|---|---|---|
| `maipai` | `<url>/v1/chat/completions` (default `http://127.0.0.1:8770`, model `vision`) | `Authorization: Bearer <key>` |
| `openai` | `<url>/v1/chat/completions`, or the URL as given when it already ends in `/chat/completions` | `Authorization: Bearer <key>` when a key is set |
| `anthropic` | `<url>/v1/messages` (default `https://api.anthropic.com`) | `x-api-key`, `anthropic-version: 2023-06-01` |

Images go as `image_url` data URIs (OpenAI shape) or base64 `image` blocks (Anthropic). A 401 or 403 is `ErrAuth`, a slow server is `ErrTimeout` (120 seconds), and the key is never in an error text or a log.

MaiPai Home's Stack answers on the hub machine's port 8770 and needs an app key from its admin page (Connections, App keys); without one it answers `home_token_required`. Paste that key in the Key box.

## Alert rules

One picture never alerts. `watch.Tracker.Observe` takes each verdict with the numbers in one const block (`WarnVerdicts`, `ErrorVerdicts` and the rest in `internal/watch/watch.go`):

- A suspicious verdict is **pending**: the screens show only "checking again". Paddy looks again after `RecheckAfter` (12 s) with a fresh frame and sends the model the older and the newer picture (`RecheckEmerg`, 10 s, for smoke or flame).
- **Warning:** 2 agreeing verdicts about the same problem. **Error:** 3 within `ErrorSpan` (10 minutes), or 2 that were each at least `ErrorSure` (0.9) sure. **Smoke or flame** (`watch.Emergency`): 2 within `EmergSpan` (30 s). A verdict from MCP (`source: agent`) counts as one vote like any other.
- An `ok` verdict clears the run. Each level alerts once until an `ok` or a worse level. A new job starts clean. The `threshold` setting `failing` skips warning alerts.
- `ClassOf` sorts each verdict into print, safety, camera, light or unclear. Camera and light findings need `CameraLooks` and `LightLooks` (3) in a row, and show as amber Health rows, never as print alerts. Unclear counts toward the camera only after `UnclearToCamera` (5) in a row. A warning that contradicts its own reason is downgraded to unclear. `internal/watch/quality.go` checks the frame (dark or smeared pictures are retaken up to 3 times; sharpness is read on the lower two thirds so the toolhead's blur is ignored).
- The verdict carries `Votes` and `Need` so the AI sheet can show how many looks agreed.

The chamber light: when a look is too dark during a print, `printwatch.go` turns the light on, remembers that it did, turns it off at the end only if it turned it on, and stops for the print if a person turns it off (an amber Health row). It never touches a light that was already on.

An alert is an `events.Watch` event with `Detail` set. It goes through `notify.Handle` to the same targets as other alerts, writes an audit line, keeps the frame for `GET /api/watch/frame`, and sets `watch.alertAt` in the state stream. The web app plays `warn` (or `failed`) when `alertAt` changes (`web/tones.js`). The Tab5 has the field in `parity.json` as planned.

## The watchdogs that need no AI

Heat and mechanical checks run in `internal/safety` (see [docs/user/safety.md](../user/safety.md)). They read the printer's own numbers, never call the model, and never send the printer a command. `server/safety.go` runs them every 5 seconds, puts what they find in the state's `issues` (the top card turns orange or red) and raises one `events.Safety` alert per problem. All thresholds are in `safety.Config`; the fault codes the printer reports are mapped in `internal/safety/hms_issues.json`.

## Looks with a question of their own

Besides the regular looks, `watchTick` takes one look before each print starts (`watch.StageStart`: is the plate clear, is the expected plate in; the plate type comes from the file's `curr_bed_type`) and one in layers 3 to 5 (`StageFirstLayer`: adhesion, gaps, blobs); the final look is `StageEnd`. Each verdict carries its `stage`, and the Health page (`internal/server/health.go`) reads them. A `plate-type` doubt is held to a warning at 0.5 confidence or less and never raises an alert.

## Pausing by itself

`autoPause` is false until the owner types `pause my prints` (`watch.ConfirmAutoPause`) in the same request that turns it on. With it on, a confirmed error (3 agreeing looks) sends the one pause command through `build(cmdReq{Action:"pause"})`, only while the phase is `printing`, and writes an audit line. AI Watch never sends stop or resume.

## Files in the data folder

| File | Holds |
|---|---|
| `watch.json` | The setting. |
| `watch-key` | The vision server's key. Mode 600. Never in an API answer. |
| `mcp-token` | The token for outside programs. Mode 600. |
| `watch-history.json` | The last 50 verdicts, without pictures. |

## Routes

All behind the PIN session; the writes need the full PIN, not a view-only one.

| Route | Does |
|---|---|
| `GET /api/watch` | The setting, `hasKey`, the last verdict, the presets. |
| `POST /api/watch` | Save. Body: the setting, plus `key` (set when present, `""` removes) and `confirm`. |
| `POST /api/watch/test` | Look once now and answer the verdict, or 502 with a readable reason. |
| `GET /api/watch/history` | The last verdicts, oldest first. |
| `GET /api/watch/frame` | The camera picture of the last alert (JPEG). |
| `GET /api/watch/token`, `POST` | Read the MCP token; `POST` makes a new one. |

## MCP

`POST /mcp` takes JSON-RPC 2.0 (single or batch) and answers JSON (streamable HTTP without a server stream: `GET` is 405). Send either a signed-in session or `Authorization: Bearer <token>`. A request with a foreign `Origin` header is refused. Methods: `initialize`, `ping`, `tools/list`, `tools/call`; notifications get 202.

Tools: `get_status`, `get_camera_frame` (an `image` content block), `get_model_picture`, `get_print_watch_history`, `report_verdict` (`status`, `problem`, `confidence`, `reason`), and `pause_print`, which is neither listed nor callable unless `autoPause` is on.

`paddy mcp --url http://host:8080` with `PADDY_MCP_TOKEN` (or `--token`, or `--data <folder>` on the server's own machine) reads one JSON-RPC message per line from standard input and writes one answer per line.

## Tests

`internal/watch/watch_test.go` runs a fake vision server for ok, failing, a code fence, malformed answers, 401, 403, 500, a timeout and unreachable, plus the Anthropic shape, the alert rules and the stored files. `internal/server/printwatch_test.go` covers the routes, the two-in-a-row alert, the timer, auto-pause and every MCP tool. `TestRealFrame` asks a real model about a real picture when `PADDY_REAL_URL` and `PADDY_REAL_FRAME` are set.

## For the Tab5

The Tab5 shows the same eye, the same CHECK PRINT and PRINT FAILING cards and the same AI sheet from the `watch` part of the state stream, and plays `warn` or `failed` when `watch.alertAt` changes. Settings stay on the web page. See `parity.json`, feature `print-watch`.
