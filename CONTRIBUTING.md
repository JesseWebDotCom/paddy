# Contributing

Thanks for looking. Paddy is pre-1.0 and built by one person with help from AI, so a few plain rules keep it simple to look after.

## The best help right now

- **Tell us what works.** Does your printer model work? Open an issue with the model, the firmware version and what you saw.
- **Report a bug.** Say what happened, what you expected, the steps, and the version (shown on the Printer and server screen).
- **Fix a sentence in the docs.** Small docs fixes are welcome as pull requests.

## Code changes

Open an issue first and say what you want to change. Code changes need an agreement that the project owner keeps the copyright (a short assignment, signed once). We can't merge code without it, however small. If a fix is small, we may write it ourselves from your description and credit you.

## Run the tests

You need Go. For the Tab5 tests you also need a C compiler and Node.

```
make test
```

That runs the Go tests, the web and Tab5 parity check, the Tab5 unit tests and the docs checks. It must pass before any change is merged. To look at the Tab5 screens without a device, see the Develop page in `docs/dev/develop.md`.

## Writing style

Docs use plain words, short sentences and no em dashes. Say what happened, then what to do. The rules are in `docs/STYLE.md`.

The docs are Markdown. Edit a page in `docs/user` (for people who use Paddy) or `docs/dev` (for people who change it), then run:

```
make docs
```

That rewrites the README pitch and checks the Markdown links, pictures and wording, and tells you what to fix. To read the site, build it in `docs/site` (see its README). Never edit the built pages. To add a page, follow "Add a page" in `docs/STYLE.md`.

To see the README and every other Markdown file the way GitHub shows them, next to the built docs site, run:

```
make preview
```

It prints a web address for this machine and, when Tailscale is on, one for your tailnet. It is read-only and shows edits when you refresh. `make preview-stop` stops it.
