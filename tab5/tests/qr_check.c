/* The Tab5's QR encoder (paddy_qr.c) must give exactly the picture the web app's encoder (web/qr.js) gives. */
#include <stdio.h>
#include <string.h>

#include "paddy_qr.h"
#include "qr_fixtures.h"

int main(void) {
    int fails = 0;
    static uint8_t m[PADDY_QR_MAX_SIZE * PADDY_QR_MAX_SIZE];
    for (int k = 0; k < QR_FIXTURE_N; k++) {
        int size = paddy_qr_encode(QR_FIXTURES[k].text, m);
        if (size != QR_FIXTURES[k].size) {
            printf("FAIL %d: size %d, want %d\n", k, size, QR_FIXTURES[k].size);
            fails++;
            continue;
        }
        int bad = 0;
        for (int i = 0; i < size * size; i++)
            if ((m[i] ? '1' : '0') != QR_FIXTURES[k].rows[i]) bad++;
        if (bad) {
            printf("FAIL %d: %d modules differ for \"%.40s\"\n", k, bad, QR_FIXTURES[k].text);
            fails++;
        }
    }
    char big[300];
    memset(big, 'a', sizeof big - 1);
    big[sizeof big - 1] = 0;
    if (paddy_qr_encode(big, m) != 0 || paddy_qr_encode("", m) != 0 || paddy_qr_encode(NULL, m) != 0) {
        printf("FAIL: too long or empty text was accepted\n");
        fails++;
    }
    printf("qr: %d codes, %d failed\n", QR_FIXTURE_N, fails);
    return fails ? 1 : 0;
}
