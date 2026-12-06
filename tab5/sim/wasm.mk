# The Tab5 screens as WebAssembly (tools/build-tab5-view.sh runs this). Needs Emscripten (brew install emscripten).
LVGL ?= ../managed_components/lvgl__lvgl
BUILD = buildW
UI = ../components/paddy_ui
CORE = ../components/paddy_core
OUTJS ?= ../../web/tab5-view
CC = emcc
CFLAGS = -std=gnu11 -O2 -w -I. -I$(LVGL) -I$(LVGL)/include -I$(LVGL)/include/lvgl -I$(UI) -I$(CORE) -DLV_CONF_INCLUDE_SIMPLE
LVSRC = $(shell find $(LVGL)/src -name '*.c' -not -path '*/arm2d/*' -not -path '*/nxp/*' -not -path '*/renesas/*' -not -path '*/stm32/*' -not -path '*/opengles/*' -not -path '*/dave2d/*' -not -path '*/sdl/*' -not -path '*/draw/vg_lite/*' -not -path '*/draw/eve/*' -not -path '*/draw/opengles/*' -not -path '*/drivers/*' -not -path '*/libs/*' -not -path '*/draw/nema_gfx/*' -not -path '*/draw/espressif/*' -not -path '*/draw/sw/blend/neon/*' -not -path '*/draw/sw/blend/helium/*' -not -path '*/draw/nanovg/*' -not -path '*/draw/dma2d/*' -not -path '*/draw/pxp/*' -not -path '*/draw/g2d/*' -not -path '*/draw/ppa/*' -not -path '*/draw/vglite/*' -not -path '*/draw/sw/blend/riscv_v/*' -not -path '*/draw/renesas/*')
OBJS = $(patsubst %.c,$(BUILD)/%.o,$(subst $(LVGL)/,lvgl/,$(LVSRC))) $(BUILD)/ui.o $(BUILD)/help.o $(BUILD)/guide.o $(BUILD)/guideui.o $(BUILD)/qr.o $(BUILD)/mascot.o $(BUILD)/core.o $(BUILD)/motion.o $(BUILD)/ambient.o $(BUILD)/wasm.o $(BUILD)/font.o

all: $(OUTJS)/tab5.js

$(OUTJS)/tab5.js: $(OBJS)
	@mkdir -p $(OUTJS)
	$(CC) -O2 -o $@ $(OBJS) -lm -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=64MB -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,UTF8ToString,stringToUTF8,lengthBytesUTF8,HEAPU8,HEAPU16 -sEXPORTED_FUNCTIONS=_malloc,_free,_main -sENVIRONMENT=web -sMODULARIZE=1 -sEXPORT_NAME=Tab5Module -sFILESYSTEM=0 -sDYNAMIC_EXECUTION=0

$(BUILD)/lvgl/%.o: $(LVGL)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/ui.o: $(UI)/paddy_ui.c $(UI)/paddy_ui.h $(UI)/paddy_features.inc $(UI)/paddy_mascot.h $(UI)/paddy_help.h $(UI)/paddy_guide_ui.h $(CORE)/paddy_core.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/guide.o: $(UI)/paddy_guide.c $(UI)/paddy_guide.h $(UI)/paddy_guide_data.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/qr.o: $(UI)/paddy_qr.c $(UI)/paddy_qr.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/guideui.o: $(UI)/paddy_guide_ui.c $(UI)/paddy_guide_ui.h $(UI)/paddy_guide.h $(UI)/paddy_help.h $(UI)/paddy_qr.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/help.o: $(UI)/paddy_help.c $(UI)/paddy_help.h $(UI)/paddy_lessons.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/mascot.o: $(UI)/paddy_mascot.c $(UI)/paddy_mascot.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/core.o: $(CORE)/paddy_core.c $(CORE)/paddy_core.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/motion.o: $(CORE)/paddy_motion.c $(CORE)/paddy_motion.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/ambient.o: $(CORE)/paddy_ambient.c $(CORE)/paddy_ambient.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/wasm.o: wasm_main.c $(UI)/paddy_ui.h $(CORE)/paddy_core.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/font.o: $(BUILD)/font_data.c
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/font_data.c: $(UI)/fonts/Montserrat-Medium.ttf
	@mkdir -p $(BUILD)
	{ echo '#include <stddef.h>'; echo 'static const unsigned char d[] = {'; xxd -i < $<; echo '};'; \
	  echo 'const unsigned char *paddy_font_data(size_t *n) { *n = sizeof d; return d; }'; } > $@
clean:
	rm -rf $(BUILD)
