/* The LVGL task on the Tab5 has 7168 bytes of stack for everything. The QR encoder once kept 7 KB of arrays on it and
 * crashed the unit when the Models screen opened. Paint the stack below us, encode, and see how deep it was touched.
 * Built without the sanitizers, which move locals off the real stack. */
#include <stdio.h>
#include <string.h>

#include "paddy_qr.h"

#define PAINT 16384
#define LIMIT 2000
static uint8_t m[PADDY_QR_MAX_SIZE * PADDY_QR_MAX_SIZE];

__attribute__((noinline)) static void paint(void) {
    volatile unsigned char a[PAINT];
    for (int i = 0; i < PAINT; i++) a[i] = 0xA5;
}
__attribute__((noinline)) static int touched(void) {
    volatile unsigned char a[PAINT];
    for (int i = 0; i < PAINT; i++)
        if (a[i] != 0xA5) return PAINT - i; /* a[0] is the deepest address */
    return 0;
}

int main(void) {
    const char *t = "https://192.168.1.50:8080/send?a=b&c=dddddddddddddddddddddddddddddd";
    paint();
    int size = paddy_qr_encode(t, m);
    int used = touched();
    printf("qr stack: encoder reached about %d bytes deep (limit %d), size %d\n", used, LIMIT, size);
    return size && used <= LIMIT ? 0 : 1;
}
