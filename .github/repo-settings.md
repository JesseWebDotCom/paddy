# Repository settings to paste into GitHub

Nothing here is set automatically. Paste each item into the repository settings at https://github.com/JesseWebDotCom/paddy.

## About box (the gear next to "About" on the front page)

- **Description:** Open source touch screen and web app for Bambu Lab printers. Runs on your own network. Nothing leaves home.
- **Website:** https://jessewebdotcom.github.io/paddy/
- **Topics:** bambu-lab, 3d-printing, p1s, esp32-p4, m5stack-tab5, mqtt, self-hosted, pwa, lvgl, proxmox

The tagline, used in the README, the docs home page and the web app manifest, is: A touch screen for your Bambu Lab printer.

## Pages (Settings, Pages)

- **Source:** GitHub Actions. The workflow `.github/workflows/pages.yml` builds the site and deploys it on every push to `main`. Until the source is switched, the site does not publish from this change, because the old hand-built pages in `docs/` are gone.
- Keep `docs/firmware` in the repository: the Tab5 installer page serves its files from there, and the workflow copies them into the site.
- The site stays at https://jessewebdotcom.github.io/paddy/ and the old page addresses (for example `server.html`) redirect to the new pages.

## Security (Settings, Code security)

- **Private vulnerability reporting:** on. `SECURITY.md` tells people to use it instead of a public issue.
