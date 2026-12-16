# Host unit tests for the portable core. No hardware, no ESP-IDF: `make -C tab5/tests`.
CC ?= cc
CFLAGS = -std=c99 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -I../components/paddy_core

test: test_core test_motion test_gesture test_ambient test_v7 guide_check qr_check qr_stack tips_check
	./test_core
	./test_motion
	./test_gesture
	./test_ambient
	./test_v7
	./guide_check
	./qr_check
	./qr_stack
	./tips_check

test_core: test_core.c ../components/paddy_core/paddy_core.c ../components/paddy_core/paddy_core.h
	$(CC) $(CFLAGS) -o $@ test_core.c ../components/paddy_core/paddy_core.c -lm

clean:
	rm -f live_check guide_check qr_check qr_stack tips_check
	rm -f test_v7 test_gesture test_core test_motion test_ambient
	rm -rf test_core.dSYM

# The motion sensor behind "Wake when someone is near" (every picture is made up in the test).
test_motion: test_motion.c ../components/paddy_core/paddy_motion.c ../components/paddy_core/paddy_motion.h
	$(CC) $(CFLAGS) -o $@ test_motion.c ../components/paddy_core/paddy_motion.c

# Automatic light/dark and brightness from the room's brightness (every number is made up in the test).
test_ambient: test_ambient.c ../components/paddy_core/paddy_ambient.c ../components/paddy_core/paddy_ambient.h
	$(CC) $(CFLAGS) $(AMBFLAGS) -o $@ test_ambient.c ../components/paddy_core/paddy_ambient.c

test_v7: test_v7.c ../components/paddy_core/paddy_v7.c ../components/paddy_core/paddy_v7.h ../components/paddy_core/paddy_core.c
	$(CC) $(CFLAGS) -o $@ test_v7.c ../components/paddy_core/paddy_v7.c ../components/paddy_core/paddy_core.c -lm

# The guidance rules (paddy_guide.c) against every mocked printer state (help/states.json, through guide_fixtures.h).
guide_check: guide_check.c guide_fixtures.h ../components/paddy_ui/paddy_guide.c ../components/paddy_ui/paddy_guide.h ../components/paddy_ui/paddy_guide_data.h
	$(CC) $(CFLAGS) -I../components/paddy_ui -I. -o guide_check guide_check.c ../components/paddy_ui/paddy_guide.c

# The Tab5's QR encoder against web/qr.js (qr_fixtures.h comes from tools/genqr.py).
qr_stack: qr_stack.c ../components/paddy_ui/paddy_qr.c ../components/paddy_ui/paddy_qr.h
	$(CC) -std=c99 -Wall -Wextra -O0 -I../components/paddy_ui -o qr_stack qr_stack.c ../components/paddy_ui/paddy_qr.c

qr_check: qr_check.c qr_fixtures.h ../components/paddy_ui/paddy_qr.c ../components/paddy_ui/paddy_qr.h
	$(CC) $(CFLAGS) -I../components/paddy_ui -I. -o qr_check qr_check.c ../components/paddy_ui/paddy_qr.c

# Print tips: the C resolver against tab5/tests/materials.txt and materials_all.txt (tools/genmaterials.py makes the tables and the second file).
tips_check: tips_check.c ../components/paddy_core/paddy_core.c ../components/paddy_core/paddy_core.h ../components/paddy_core/paddy_materials.h
	$(CC) $(CFLAGS) -o $@ tips_check.c ../components/paddy_core/paddy_core.c -lm

# Needs a real Paddy server: `bash live.sh` starts one in demo mode and runs this.
live_check: live_check.c ../components/paddy_core/paddy_core.c ../components/paddy_core/paddy_core.h
	$(CC) -std=gnu99 -Wall -Wextra -O1 -g -fsanitize=address,undefined -I../components/paddy_core -o $@ live_check.c ../components/paddy_core/paddy_core.c

# Tap, swipe, scroll and hold rules, against the table shared with the web app.
test_gesture: test_gesture.c gesture_table.h ../components/paddy_core/paddy_gesture.c ../components/paddy_core/paddy_gesture.h
	$(CC) $(CFLAGS) -o $@ test_gesture.c ../components/paddy_core/paddy_gesture.c
