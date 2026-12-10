# Repository settings to paste into GitHub

Nothing here is set automatically. Paste each item into the repository settings at https://github.com/JesseWebDotCom/paddy.

## About box (the gear next to "About" on the front page)

- **Description:** Add a touchscreen to your Bambu Lab printer, with an AI that watches the camera for failed prints. An M5Stack Tab5, an old phone or tablet, or any browser. Works with MaiPai Home or any OpenAI-compatible server, and with AI agents through MCP.
- **Website:** https://jessewebdotcom.github.io/paddy/
- **Topics:** bambu-lab, 3d-printing, p1s, esp32-p4, m5stack-tab5, mqtt, self-hosted, pwa, lvgl, proxmox, ai, mcp, print-failure-detection, spaghetti-detection

The tagline, used in the README, the docs home page and the web app manifest, is: A touch screen for your Bambu Lab printer.

## Pages (Settings, Pages)

- **Source:** the `gh-pages` branch, root. There is no workflow: the site is built locally in `docs/site` and pushed to `gh-pages` (see `docs/site/README.md`).
- Keep `docs/firmware` in the repository: the Tab5 installer page serves its files from there, and the site build copies them into the site.
- The site stays at https://jessewebdotcom.github.io/paddy/ and the old page addresses (for example `server.html`) redirect to the new pages.

## Security (Settings, Code security)

- **Private vulnerability reporting:** on. `SECURITY.md` tells people to use it instead of a public issue.
