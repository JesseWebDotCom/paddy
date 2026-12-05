# Find a model, fetch it, check it: design note

Three features: a **Find something to print** screen (QR codes to model sites), **paste or scan a link** so Paddy fetches a file into the library, and a **Will this work?** check of a file against this printer and filament.

## What the research found (checked 2026-12-05)

- **MakerWorld's Print button needs Bambu's cloud.** The one-step print goes through Bambu Studio or Bambu Handy to a printer bound to the person's Bambu account ([Bambu blog](https://blog.bambulab.com/makerworld-one-step-printing), [Bambu wiki](https://wiki.bambulab.com/en/makerworld/faq)). Bambu Handy does not work in LAN-only mode ([Bambu wiki: LAN mode](https://wiki.bambulab.com/en/knowledge-sharing/enable-lan-mode)). Paddy talks to the printer on the local network, so it cannot use the Print button.
- **What works without the cloud:** download the `.3mf` in a browser, then give it to Paddy (upload, or a direct link). Studio's *Send* also puts a sliced file on the printer's SD card without printing ([forum](https://forum.bambulab.com/t/how-to-send-file-to-printer/103250)); it then shows under *On the printer*.
- **A model file is not always a sliced file.** MakerWorld offers a sliced 3MF (a print profile) and often an STL. Paddy needs the sliced `.gcode.3mf`; an STL has to be sliced in Bambu Studio or Orca first ([forum](https://forum.bambulab.com/t/downloaded-3mf-files/146369), [forum](https://forum.bambulab.com/t/please-provide-stl-in-additon-to-3mf/261352)). A 3MF made for a different printer model can fail or crash on yours ([forum](https://forum.bambulab.com/t/print-profile-3mf-make-my-sign-crashes-on-p1s-x1c-not-supported/47227)).
- **A server cannot read the model pages.** A plain request to MakerWorld, Printables, Thingiverse and Thangs (and the Thingiverse API) all answered 403 from this machine, as a script would see it (bot protection). Printables' GraphQL address answered. Thingiverse's API needs a token ([overview](https://make.wordpress.org/openverse/handbook/openverse-catalog/provider-api-thingiverse/)). I found nothing that says Thangs or MakerWorld hand out a file without a login, so I did not claim it.

## Decisions

- **No site-specific resolvers.** Paddy fetches a **direct file link** only. A link to a model page on a known site gets a plain answer: that site needs a person to download in a browser, then use Paddy's *Choose a file* (phone) or *Upload*. A resolver that breaks when a site changes, or that fakes a login, is worse than saying so.
- **Phone first.** The QR on the Find screen opens the site on the phone. The person downloads there, then opens Paddy's `/send` page (also a QR) and chooses the downloaded file or pastes a direct link.
- **Safety for the fetch** (the one place Paddy fetches from the internet): https only; only allowed hosts (the sites list plus the file hosts they use); no private, loopback, link-local or LAN address, checked on the address Paddy actually connects to (so DNS tricks fail) and again after every redirect; at most 5 redirects; size cap 200 MB; 60 s timeout; content must look like what the name says (zip magic for `.3mf`, a real STL, text for `.gcode`) and a zip must not be a bomb; signed-in owner only (not view-only), written to the activity log; it never starts a print.
- **What lands in the library:** only a sliced `.gcode.3mf` (the library's own check). An STL, a plain `.gcode` or an unsliced `.3mf` is checked, reported, and not kept, with the next step in words.
- **The check** returns issues with a severity: *blocker* (cannot or should not start), *warning*, *tip*, each with one sentence and a next step. A blocker disables Start; blockers that are a judgment call (wrong printer model, wrong nozzle, not enough filament) can be overridden by the owner on the web with an explicit confirm; hard stops (printer offline or busy, empty slot, no print instructions) cannot.
- **Not checked, and said so:** free space on the printer's SD card (the printer does not report it; big files get a tip), exact filament left (the AMS reports a percent, Paddy assumes a 1 kg spool and says it is a guess; an external spool is unknown).

## Rejected

- Scraping model pages or driving a headless browser: breaks, may break a site's terms, and bot protection blocks it.
- Using a MakerWorld login or Bambu cloud token inside Paddy: Paddy never holds cloud credentials.
- Slicing STL in Paddy: out of scope; pretending would waste a print.
