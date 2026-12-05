# Paddy brand

The Paddy mascot: a smiling touch screen with raised arms and a stack of coral layers with a green check on its screen. Navy outline, mint screen, cream sticker edge, transparent background.

| File | What it is |
|---|---|
| `Paddy-Touchscreen-Mascot-1024.png` | The source. Every other picture is made from it. |
| `Paddy-Touchscreen-Mascot-32.png`, `-16.png` | Small versions for tiny spots. |
| `paddy-og-1280x640.png` | Social share image (flat navy background). |

These files are cleaned-alpha versions of the first drawing: the body is fully opaque, a stray speck is gone and the edge colors are de-fringed so there is no dark halo on light backgrounds. A redrawn mascot may replace them later. Do not redraw or recolor it by hand. Put the new PNG here and run the generators.

## Where it is used

- README header, docs site logo and favicon (`docs/img/`, built by `tools/mkdocs.py`).
- Web app: favicon, PWA and home-screen icons, sign-in screens, empty lists, the help welcome (`web/icons/`).
- Tab5: start-up screen, offline screens, setup header, screen saver, print-complete screen (`tab5/components/paddy_ui/paddy_mascot.c`).

## Regenerate

```
go run ./tools/mkicons --src brand/Paddy-Touchscreen-Mascot-1024.png
python3 tools/mkmascot.py --src brand/Paddy-Touchscreen-Mascot-1024.png
python3 tools/mkdocs.py
```

`tools/mkmascot.py` needs Pillow (`pip install pillow`). `go test ./brand` checks that the generated files exist and still match the source picture.
