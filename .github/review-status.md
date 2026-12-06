# Review status

What happened to each finding in the code review of 6 December 2026 (read at commit `bd8e982`). One row per finding id. Each row says which commit fixed it, or why it was deferred, disputed or left to the firmware session (called c6 here). Every fix has a test. I saw the test fail before the fix for SEC-7, SEC-11, BUG-17, BUG-19 (camera, library, schedule zone), SEC-16 (log lines), BUG-20, BUG-21, ACC-2, MSG-1 and BUG-7 (the check script rejects the committed image). The tests for SEC-4, SEC-5, BUG-18 and BUG-16 could not compile until the code existed. For SEC-6, SEC-8, SEC-9, SEC-10, SEC-14, SEC-15, SEC-16 (host and service worker), INF-5, INF-6 and the print info and audit parts of BUG-19 the test was written together with the fix and I did not run it against the old code. `make test` passes after the last commit of this round; `go test -race` passes for the server, sign-in, library and printer packages.

Words used:

- **fixed**: done and tested, hash given.
- **partly**: some of it done (hash), the rest named.
- **deferred**: not done, with the reason.
- **disputed**: the report was wrong or already covered, with the reason.
- **c6**: firmware under `tab5/main` or `tab5/components`, belongs to the firmware session.

## Blue flash

| Id | Status | Detail |
|---|---|---|
| BF-1 | c6 | Display refresh while flash writes (`sdkconfig`). |
| BF-2 | c6 | Backlight order at start. |
| BF-3 | c6 | Second restart after an update. |

## Security

| Id | Status | Detail |
|---|---|---|
| SEC-1 | c6 | Token sent to unproven hosts. The server side (`/api/proof`) is already in the tree; the running server must be replaced by a build that has it. |
| SEC-2 | c6 | Update signing. The server and firmware parts are c6's; the public key and the signing step are the owner's. |
| SEC-3 | c6 | Tab5 talks plain http to the server. |
| SEC-4 | fixed `846ace7` | Alert addresses typed by a person are refused when they point at the server itself, `localhost` or the link-local range, both when typed and when the connection is made (new `internal/netguard`). Home addresses stay allowed on purpose, because a self-hosted ntfy or Home Assistant lives there. The push sender refuses every address that is not on the open internet. The test button answers with one fixed sentence. Webhook addresses no longer appear in the log. View-only screens keep the right to create a person and test an alert (by design, so guests can ask for alerts); a test now pins that list (`dc29999`). |
| SEC-5 | fixed `210ffd1` | Header timeout 10 s, idle timeout 120 s, no write timeout (the camera and event stream stay open). |
| SEC-6 | fixed `e449b69` | The printer's certificate is saved the first time (`printer-certs.json`) and a different one is refused for MQTT, files and camera, before the access code is sent. Decision for the owner: a printer firmware update or factory reset may change the certificate; the message tells the person to delete the file. |
| SEC-7 | fixed `67bc7ce` | At most 64 plates; plate pictures over 4096 pixels are refused before decoding. |
| SEC-8 | fixed `91191fe` | The start-up log warns that commands from the broker are trusted, names the topics that need a broker rule, and asks for `--ha-tls`. Documented in Security. Whether Home Assistant should be able to send Stop at all is left as it was (by design). |
| SEC-9 | partly `d3f1436` | Actions pinned to full commits, a read-only test job apart from the release job, signed build provenance for release files and the Docker image, Dependabot. Deferred: `install.sh` still takes its checksum list from the same release; it does not run `gh attestation verify` (the tool may not be on the machine). The pinned versions were looked up with `gh api` today; the new workflow has not run on GitHub. |
| SEC-10 | partly `d3f1436` | Docker runs as user 65532 with a read-only root and no capabilities; builds with Go 1.26 (`go.mod` raised from 1.22). Disputed: the port stays open to the network, because phones and the Tab5 need it; it is documented, with the line to change. Not run: there is no Docker on this machine. |
| SEC-11 | fixed `deead2d` | Names escaped in the page; colors pass `safeColor`; the server keeps a tray color only when it is six hex digits and cuts long names. |
| SEC-12 | c6 | Test hook in the firmware. The server route `/api/tab5/nav` stays until the firmware hook is removed. |
| SEC-13 | c6 | Wi-Fi password and token in plain NVS. |
| SEC-14 | partly `ff491ef` | Disputed in part: each address already had its own limit of two open requests, and the approving screen already shows the address. Done: the limit in all raised from 5 to 12, so a few screens cannot block everyone. |
| SEC-15 | partly `ff491ef` | Pairing works while the PIN is locked, so one wrong-PIN loop behind a shared address (Docker on a Mac) can no longer keep new screens out; old counters are forgotten. Not changed: the PIN lockout itself is still per address. |
| SEC-16 | fixed `23cc7e5`, `7ef47fd`, `fb3d362`, `d3f1436` | Boot report values are quoted on one log line; with sign-in off the server answers only to its own kinds of names (new `--allow-host`); the service worker caches only good answers; the systemd unit has `PrivateTmp`, address-family and system-call limits (not run: no systemd here). |
| SEC-17 | c6 | Update test switch sends the real token. |

## Bugs

| Id | Status | Detail |
|---|---|---|
| BUG-1 to BUG-6 | c6 | Tab5 firmware. |
| BUG-7 | partly `78bc9df` | The release flow now refuses a stale installer image (`tools/check_installer.py`, run by `release.sh`, `release.yml` and, in advisory mode, by `make test` and the docs workflow). Deferred to c6: the image itself must be rebuilt (see TAB5.md, "Release image"). The committed image is still the old one and `scripts/release.sh` stops on it. |
| BUG-8 to BUG-14 | c6 | Tab5 firmware. |
| BUG-15 | fixed `78bc9df` | `tab5/build.sh` takes the version from git, uses its own config and refuses a dirty tree. Not run: no ESP-IDF here, `bash -n` only. |
| BUG-16 | fixed `d188d2e` | The printer connection starts after the server and bridge are built; they are published with atomic pointers. |
| BUG-17 | fixed `dc359cc` | One lock for the four fields. The race test fails before the fix. |
| BUG-18 | fixed `210ffd1` | SIGTERM stops the program cleanly. |
| BUG-19 | partly | Fixed: camera goroutine leak `e002bf4`; print info cache (misses retried after a minute, one lookup at a time, 64 entries) `1bfc223`; library panic on a deleted file `13670bb`; audit log rotation at 128 KB `0675e02`; schedule time in the chosen zone `371968d`; short-hash panic in sign-in `ff491ef`; picture sums `67bc7ce`. Disputed: "Notify twice per change" is on purpose, the second call runs after the events changed the print marks and history. Deferred: a restart during a print shows a normal Started. The proper fix touches history rows and the timelapse and needs a real print to check; the effect is unconfirmed (the report says so too). |
| BUG-20 | fixed `92a8574` | One capture-phase error listener replaces the inline `onerror` attributes the policy blocked. |
| BUG-21 | fixed `40aa795` | Polling timers pause while the page is hidden. |

## Inefficiencies

| Id | Status | Detail |
|---|---|---|
| INF-1 to INF-4 | c6 | Tab5 firmware. |
| INF-5 | fixed `ff491ef` | `devices.json` is written every ten minutes, not every minute for every screen. |
| INF-6 | partly | Fixed: zone parsed once per name `685bc4e`; polling paused while hidden `40aa795`. Disputed: `history.jsonl` is read once at start; each view loops over the list in memory (a few thousand rows at most), so there is nothing to cache. |

## Accessibility and messages

| Id | Status | Detail |
|---|---|---|
| ACC-1 | c6 | Tab5 text sizes. |
| ACC-2 | fixed `40aa795` | Zoom no longer locked, `:focus-visible` ring, icon-only buttons and switches get names. Not checked with a screen reader. |
| MSG-1 | partly `40aa795` | The phone page shows a sentence, not the raw answer. `ota.c:137` is c6. |

## Test gaps

| Id | Status | Detail |
|---|---|---|
| TG-1, TG-2 | c6 | Tab5 update path and stack depth tests. |
| TG-3 | deferred | CI cannot build the firmware without an ESP-IDF runner. The installer image check in CI (`release.yml`, `pages.yml`) is the stand-in. |
| TG-4 | fixed | Tests added for the view-only write list `dc29999`, alert address checks `846ace7`, print info caching `1bfc223`, the camera goroutine lifecycle `e002bf4` and the start-up wiring `d188d2e`. |
| TG-5 | partly `d3f1436` | Added: race run, `govulncheck`, shellcheck (both marked advisory until they have run once on GitHub; neither was run here), Dependabot, web checks in `make test`. Deferred: CI on a second operating system. |
| TG-6 | fixed `78bc9df` | The installer check and its tests. |

## Release housekeeping

| Id | Status | Detail |
|---|---|---|
| REL-1 | partly `72a7e26` | Added `NOTICE`; `data-scratch-mockups/` is ignored. Deferred, owner's call: whether to delete or keep `AUDIT.md`, `AUTOLOOP-REPORT.md`, `review/web/*.jpg`, `docs/live-test.md` and `docs/design/img/*` in the public repository, a contact address for `SECURITY.md`, and whether Bambu Lab's error text in `internal/hms` may be shipped (the `NOTICE` says whose words they are). |

## Named in the brief, not findings in the report

| Item | Status | Detail |
|---|---|---|
| Default or weak PIN | disputed | The default is 8 random digits; a chosen PIN must be 6 to 12 digits, with a wait after 5 wrong tries. |
| Path traversal | disputed | Library, timelapse, snapshots and mascot routes all reduce names with `filepath.Base` and refuse a leading dot (read in the code). |
| Upload limits | disputed | Every body read has a limit; uploads are cut at the library limit. |
| Cross-origin requests | disputed | Every non-GET needs `X-Paddy`, the `Origin` is compared, the cookie is `SameSite=Strict`, there is no CORS. |
| Secrets in logs | fixed `846ace7` | Sound except one case: a failed alert send logged the webhook address (a secret). It is removed. |

## Missing features (no ids in the report)

Not built. Each is a short issue draft in `.github/issues/` and is listed on the Backlog page (`docs/dev/backlog.md`), commit `876a95c`. Nothing was posted to GitHub.

| Draft | Status |
|---|---|
| multiple-printers | drafted |
| edit-ams-slot | drafted |
| load-unload-filament | drafted |
| calibration | drafted |
| printer-firmware-update | drafted |
| camera-recording | drafted |
| makerworld-account | drafted |
| ams-humidity-web | drafted |
| timelapse-mp4 | drafted |

## Count

57 findings: 17 fixed, 10 partly fixed, 1 deferred, 0 disputed as a whole, 29 for c6. Parts of partly-fixed rows were disputed (SEC-10 port, SEC-14, BUG-19 notify, INF-6 history). Brief items: 4 disputed, 1 fixed. Missing features: 9 drafted, 0 built.
