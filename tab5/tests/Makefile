# Host unit tests for the portable core. No hardware, no ESP-IDF: `make -C tab5/tests`.
CC ?= cc
CFLAGS = -std=c99 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -I../components/paddy_core

test: test_core
	./test_core

test_core: test_core.c ../components/paddy_core/paddy_core.c ../components/paddy_core/paddy_core.h
	$(CC) $(CFLAGS) -o $@ test_core.c ../components/paddy_core/paddy_core.c

clean:
	rm -f test_core
	rm -rf test_core.dSYM
