# Renders every Paddy screen on the Mac with the same paddy_ui.c as the firmware.
#   make -C tab5/sim            builds and writes PNGs to $(OUT)
# LVGL comes from the copy the ESP-IDF component manager fetched (run `idf.py reconfigure`
# once), so the simulator and the firmware always use the same LVGL version.
LVGL ?= ../managed_components/lvgl__lvgl
OUT  ?= $(CURDIR)/shots
BUILD = build
UI = ../components/paddy_ui
CORE = ../components/paddy_core

CFLAGS = -std=gnu11 -O1 -g -w -I. -I$(LVGL) -I$(LVGL)/include -I$(LVGL)/include/lvgl -I$(UI) -I$(CORE) -DLV_CONF_INCLUDE_SIMPLE $(EXTRA)
LVSRC = $(shell find $(LVGL)/src -name '*.c' -not -path '*/arm2d/*' -not -path '*/nxp/*' -not -path '*/renesas/*' -not -path '*/stm32/*' -not -path '*/opengles/*' -not -path '*/dave2d/*' -not -path '*/sdl/*' -not -path '*/draw/vg_lite/*' -not -path '*/draw/eve/*' -not -path '*/draw/opengles/*' -not -path '*/drivers/*' -not -path '*/libs/*' -not -path '*/draw/nema_gfx/*' -not -path '*/draw/espressif/*' -not -path '*/draw/sw/blend/neon/*' -not -path '*/draw/sw/blend/helium/*' -not -path '*/draw/nanovg/*' -not -path '*/draw/dma2d/*' -not -path '*/draw/pxp/*' -not -path '*/draw/g2d/*' -not -path '*/draw/ppa/*' -not -path '*/draw/vglite/*' -not -path '*/draw/sw/blend/riscv_v/*' -not -path '*/draw/renesas/*')
OBJS = $(patsubst %.c,$(BUILD)/%.o,$(subst $(LVGL)/,lvgl/,$(LVSRC))) $(BUILD)/ui.o $(BUILD)/help.o $(BUILD)/guide.o $(BUILD)/guideui.o $(BUILD)/qr.o $(BUILD)/mascot.o $(BUILD)/core.o $(BUILD)/motion.o $(BUILD)/gesture.o $(BUILD)/ambient.o $(BUILD)/v7.o $(BUILD)/main.o $(BUILD)/font.o

all: $(BUILD)/sim
	mkdir -p $(OUT)
	$(BUILD)/sim $(OUT)
	for f in $(OUT)/*.bmp; do sips -s format png $$f --out $${f%.bmp}.png >/dev/null && rm $$f; done
	@echo PNGs are in $(OUT)

$(BUILD)/sim: $(OBJS) thumbs/boat.thumb
	$(CC) -o $@ $(OBJS) -lm

$(BUILD)/lvgl/%.o: $(LVGL)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/ui.o: $(UI)/paddy_ui.c $(UI)/paddy_ui.h $(UI)/paddy_features.inc $(UI)/paddy_v26.inc $(UI)/paddy_v7ui.inc $(CORE)/paddy_v7.h $(UI)/paddy_mascot.h $(UI)/paddy_help.h $(UI)/paddy_guide_ui.h $(CORE)/paddy_core.h $(CORE)/paddy_motion.h $(CORE)/paddy_gesture.h $(CORE)/paddy_ambient.h $(CORE)/paddy_printstrings.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -Wall -Wextra -Wno-unused-parameter -c $< -o $@

$(BUILD)/guide.o: $(UI)/paddy_guide.c $(UI)/paddy_guide.h $(UI)/paddy_guide_data.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -Wall -Wextra -Wno-unused-parameter -c $< -o $@

$(BUILD)/qr.o: $(UI)/paddy_qr.c $(UI)/paddy_qr.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -Wall -Wextra -Wno-unused-parameter -c $< -o $@

$(BUILD)/guideui.o: $(UI)/paddy_guide_ui.c $(UI)/paddy_guide_ui.h $(UI)/paddy_guide.h $(UI)/paddy_help.h $(UI)/paddy_qr.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -Wall -Wextra -Wno-unused-parameter -c $< -o $@

$(BUILD)/help.o: $(UI)/paddy_help.c $(UI)/paddy_help.h $(UI)/paddy_lessons.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -Wall -Wextra -Wno-unused-parameter -c $< -o $@

$(BUILD)/mascot.o: $(UI)/paddy_mascot.c $(UI)/paddy_mascot.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/core.o: $(CORE)/paddy_core.c $(CORE)/paddy_core.h $(CORE)/paddy_printstrings.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/motion.o: $(CORE)/paddy_motion.c $(CORE)/paddy_motion.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/ambient.o: $(CORE)/paddy_ambient.c $(CORE)/paddy_ambient.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/main.o: sim_main.c $(UI)/paddy_ui.h $(CORE)/paddy_core.h $(CORE)/paddy_printstrings.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/font.o: $(BUILD)/font_data.c
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/font_data.c: $(UI)/fonts/Montserrat-Medium.ttf $(UI)/fonts/Montserrat-Bold.ttf
	@mkdir -p $(BUILD)
	{ echo '#include <stddef.h>'; echo 'static const unsigned char d[] = {'; xxd -i < $(UI)/fonts/Montserrat-Medium.ttf; echo '};'; \
	  echo 'static const unsigned char db[] = {'; xxd -i < $(UI)/fonts/Montserrat-Bold.ttf; echo '};'; \
	  echo 'const unsigned char *paddy_font_data(size_t *n) { *n = sizeof d; return d; }'; \
	  echo 'const unsigned char *paddy_font_bold_data(size_t *n) { *n = sizeof db; return db; }'; } > $@

# The pose pictures exactly as the server sends them (GET /api/mascot/<state>), for `sim <dir> poses`.
.PHONY: poses
poses:
	cd ../.. && go run ./tools/mkposebin tab5/sim/poses

# The plate pictures as the Tab5 gets them (the demo's drawn pictures, 256 px wide), for the picture card.
.PHONY: thumbs
thumbs: thumbs/boat.thumb
thumbs/boat.thumb: $(wildcard ../../internal/demo/plates/*.png) ../../tools/mkdemoplates/thumbs.go
	cd ../.. && go run ./tools/mkdemoplates -thumbs tab5/sim/thumbs

clean:
	rm -rf $(BUILD)

$(BUILD)/gesture.o: $(CORE)/paddy_gesture.c $(CORE)/paddy_gesture.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/v7.o: $(CORE)/paddy_v7.c $(CORE)/paddy_v7.h $(CORE)/paddy_core.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
