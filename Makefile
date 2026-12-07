.PHONY: build test demo dist icons plates release parity sim docs screenshots preview preview-stop
build:
	CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o paddy .
test:
	go vet ./... && go test ./... && python3 tools/parity.py && python3 tools/genjobnames.py --check && node tools/names_check.js && python3 tools/genmaterials.py --check && python3 tools/genregion.py --check && node tools/tips_check.js && node tools/web_check.js && node tools/safe_touch_check.js && node tools/units_check.js && python3 tools/gengesture.py --check && python3 tools/genstyle.py --check && python3 tools/style_mirror_check.py && node tools/gesture_test.js && bash tools/layout_check.sh && $(MAKE) -C tab5/tests test && python3 scripts/build-pitch.py --check && python3 scripts/docs-check.py && python3 scripts/test_build_pitch.py && python3 scripts/docs-site/test_docs_site.py && python3 scripts/docs-site/test_docs_check.py && python3 tools/test_check_installer.py && python3 tools/check_installer.py --advisory && python3 tools/deploy_check.py && python3 tools/materials_check.py && python3 tools/test_check_screenshots.py && python3 tools/check_screenshots.py
demo: build
	./paddy --demo
icons:
	go run ./tools/mkicons
# Redraws the demo's plate pictures (internal/demo/plates) from the small models in tools/mkdemoplates.
plates:
	go run ./tools/mkdemoplates
# Static binaries for a Pi, an LXC container, a NAS or a Mac.
dist:
	mkdir -p dist
	GOOS=linux GOARCH=arm64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o dist/paddy-linux-arm64 .
	GOOS=linux GOARCH=arm GOARM=7 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o dist/paddy-linux-armv7 .
	GOOS=linux GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o dist/paddy-linux-amd64 .
	GOOS=darwin GOARCH=arm64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o dist/paddy-darwin-arm64 .
	GOOS=darwin GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o dist/paddy-darwin-amd64 .

release:
	scripts/release.sh $(V)

# Draws every Tab5 screen with the firmware's own screen code, presses its buttons and checks what is sent.
# PNGs land in tab5/sim/shots. Needs the LVGL copy that the ESP-IDF component manager fetched.
sim:
	$(MAKE) -C tab5/sim

# Fails when the web app, the Tab5 app and the server drift apart (see parity.json).
parity:
	python3 tools/parity.py

# Builds the documentation site into docs-site/out from docs/user and docs/dev (edit the Markdown, never the output), then checks it.
docs:
	python3 scripts/build-pitch.py && bash scripts/build-site.sh && python3 scripts/build-pitch.py --check --site docs-site/out && python3 scripts/docs-check.py

# Regenerates every picture of a screen in docs/img (demo server in headless Chrome, the Tab5 simulator, the device frames) and docs/img/sources.json.
# Needs Go, Node 22+, Google Chrome, a C compiler and sips. Re-run it whenever a screen changes, then check each picture.
screenshots:
	bash tools/screenshots.sh

# Shows README.md, every other Markdown file (as GitHub renders them) and the generated docs site in a browser. Read-only; prints the URLs.
preview:
	bash tools/preview.sh

preview-stop:
	bash tools/preview-stop.sh
