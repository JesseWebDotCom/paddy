# Writing style

The one style guide for Paddy's docs, the README and the site. Docs change in the same commit as the behavior they describe.

## Two tiers

- **User tier, `docs/user/`.** For a person who has a Bambu Lab printer and a phone. They may not know what a server is. Write at about grade 6: short sentences, plain words, real numbers and real button names.
- **Developer tier, `docs/dev/`.** For people who change the code. Precise beats friendly. Define a technical term once, then use it.

Notes that are not published stay out of both folders (`docs/design/`, `docs/live-test.md`). The site builds only `docs/user/` and `docs/dev/`.

## Voice

1. Say "we" for the project, "you" for the reader. Answer first: the first sentence is the answer or the step.
2. Plain words, contractions are fine, American spelling (color, gray, center, license, canceled).
3. Every error says what happened, then what to do, in words the person sees on the screen.
4. No em dashes (U+2014). Use a comma, a period or a colon. No emoji. No exclamation points.
5. No filler words: delve, seamless, robust, leverage, empower, streamline. Do not write "simply", "just" or "easy" to describe a step: they shame the person who is stuck.
6. Examples use the documentation addresses `192.0.2.x`, `198.51.100.x`, `203.0.113.x`, and `example.com`. Never a real address or hostname.
7. Never ask anyone to change the printer's LAN Only setting. Say that Paddy works with it off.
8. Say what is claimed and no more. A feature we have not run on a real device is tagged Untested (see Tags).
9. The words "Bambu Lab" and printer names belong to their owners. Say "Unofficial. Not endorsed by Bambu Lab." on the front page and in the README.

## Page shape

Every user page follows this order:

1. `# Title` as a task or a thing the person wants ("Set up the server", "Connect your printer").
2. One lead paragraph: what the page gets you, with a time if it is a task ("About 5 minutes").
3. What you need, before step 1, when there is a list.
4. Numbered steps, at most about 7 per page. Name what the person sees and taps, with the label in bold. End with "You'll know it worked when ...".
5. Branches are explicit forks ("If you see A ... If you see B ...").
6. A final `## Still need help?` section: one plain next action, usually opening an issue and what to put in it.

A page that cannot be finished in one scroll is split. Troubleshooting entries are named the way the person says the problem ("The screen says offline").

Developer pages open with what the page covers and who it is for, then give the facts. They do not need the closing section.

## README

The README is a signpost: the pitch, one row of pictures, the server, the clients and where the docs are. It follows the MaiPai README skeleton, with one change that the owner chose on 6 December 2026: Paddy is a screen, so the README shows its screens.

Order: the mascot (`docs/img/paddy-ready.png`), the headline and tagline, a row of plain links (Documentation, Install, Releases), the line "Unofficial. Not endorsed by Bambu Lab.", the pitch, one hero row of screenshots, How it works (a diagram), The server, Clients (a table), Supported printers, Privacy, Status, What's next, Documentation, How it was built, the legal notice in a collapsed block (word for word), and the license line last.

Limits:

- **Length:** about 100 to 150 lines. Anything longer moves to a docs page and leaves one sentence and a link.
- **Pictures, at most three groups:** the mascot; one hero row of up to three screenshots, each labeled with where it comes from (web app or Tab5 simulator); one diagram with light and dark versions. The MaiPai skeleton allows the logo and one hero picture. We add the diagram because it replaces a paragraph, and we show the web app and the Tab5 side by side because they are the product. Galleries stay on the docs site.
- **Tab5 pictures come only from the Tab5 simulator.** Web pictures say they are the web app. A picture that does not match what the page claims is worse than none.
- **Badges:** none.
- **Status words:** Tested only for what was run (the Tab5 V2 on the author's unit, Safari on an iPhone and on a Mac, headless Chrome for screenshots, the P1S printer). Everything else says Untested.

## One source for the pitch

The headline, tagline, description sentence, "why we made it", the four things you can do, the privacy promise and the clients table each have one source, so the README and the docs front page cannot drift:

- `docs-site/pitch.md` is the pitch. `docs-site/clients.md` is the clients table.
- `python3 scripts/build-pitch.py` writes them into README.md and `docs/user/index.md`, between the `<!-- pitch:start -->` and `<!-- clients:start -->` comments. Edit the source, not the blocks. The home page hero in `docs-site/home-intro.html` fills its words from the same source when the site is built.
- `python3 scripts/build-pitch.py --check` fails when a block, the hero or the headline, tagline and description differ. `make test` runs it, and `make docs` rewrites the blocks and checks the built home page. `python3 scripts/test_build_pitch.py` proves the check fails on each kind of drift.

## Images and screenshots

- Every picture sits in a figure: an image line, then a blank line, then one italic caption line. The check fails on a picture with no caption or no alt text.
- Alt text says what matters in the picture, under 155 characters, and never starts with "image of".
- Screenshots come from the generated demo, never from a real printer: run `tools/screenshots.sh` (it builds the demo server, drives headless Chrome, and draws the Tab5 screens with the firmware's own code). Open each image before you commit it. Files live in `docs/img/`.
- A picture named `tab5-*` must come from the Tab5 simulator and one named `web-*` from the web app. Alt text starts `Tab5:` or `Web app:` to match. `tools/screenshots.sh` writes `docs/img/sources.json` (which renderer made each file, with its hash) and `tools/check_screenshots.py` (part of `make test`) fails on a mismatch, a missing picture or a missing alt text.
- The demo's pictures (plate pictures, camera frames) are drawn by `tools/mkdemoplates` from models of our own, never a flat placeholder shape or someone else's artwork.
- A picture with a dark variant uses the raw `<picture>` form (copy the one on the Home page).
- A missing screenshot is a placeholder image, never a text note.

## Tags

A tag is a small label. Write it as `<span class="tag tested">Tested</span>`, `<span class="tag untested">Untested</span>` or `<span class="tag planned">Planned</span>`, in the heading line or the first sentence that describes the feature.

- **Tested:** we ran it on real hardware or a real printer, and the page says which.
- **Untested:** we built it from the printer's documented behavior or from code, and have not run it. This is also the word for printer models and screens nobody has tried.
- **Planned:** designed but not built. Remove the tag when it runs.

Never claim a model or a screen works because it should. Say what was run.

## Standard pages

These pages exist and stay current: Home, Quickstart, Which setup, Connect your printer, Settings, Updates, Privacy, Security, Hardware and models, Status colors, sounds and poses, Glossary, FAQ, Troubleshooting, Release notes. A new feature that adds a setting, an outbound call, a color, a sound or a screen is added to the matching page in the same commit.

Define each term once, in the Glossary, and link to it. The status colors and sounds live only on the master page; a feature page says one plain sentence and links there.

## Front matter

A page can open with a small block. It is optional. The title comes from the first `# heading` and the summary from the first paragraph.

```
---
group: Set up
order: 20
---
```

`group` is the heading the page sits under in the left list. `order` sorts the whole list (lower first, then by title), so give a group's pages numbers next to each other. A page with no group goes under a heading called "More".

## Add a page

1. Create `docs/user/<name>.md` (or `docs/dev/<name>.md`). Copy the shape of a nearby page. The file name is the page address: `docs/user/server.md` becomes `docs/server.html`, and `docs/dev/api.md` becomes `dev/api.html`.
2. Link to other pages as `other-page.md` or `other-page.md#heading` (not `.html`). A heading gets its own address from its words; write `## Title {#custom-id}` to fix one.
3. Put pictures in `docs/img/` and link them as `../img/name.png`.
4. Run `make docs`. It builds the site into `docs-site/out/`, runs the hygiene check on the Markdown and on the built pages, and prints what failed.
5. Open `docs-site/out/index.html` in a browser and read the page once as the reader would.

The Markdown the builder understands: headings, paragraphs, bullet and numbered lists (nested), tables, fenced code, inline code, bold, italic, links, images with an italic caption below, `> ` quotes (`> [!NOTE]` and `> [!WARNING]` make a callout), and raw HTML blocks for the few things Markdown cannot do (a `<picture>` with a dark variant, the Tab5 install button). Keep raw HTML rare.

## Hygiene check

`python3 scripts/docs-check.py` (part of `make test`) fails on:

- an em dash, a banned word or a British spelling from the spot list;
- a broken page link, a missing heading, a missing image file;
- an image with no alt text, or with a bad alt text;
- an IPv4 address that is not a documentation address or `127.0.0.1`;
- text that asks the reader to change the LAN Only setting (the check flags the common phrasings);
- a page that is missing its title, or a user page that does not end with "Still need help?".

It reads the Markdown, the README, CONTRIBUTING and SECURITY, and the built site. Fix the Markdown, never the built HTML.
