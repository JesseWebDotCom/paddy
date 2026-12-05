/* A small QR code encoder: byte mode, error correction level M, versions 1 to 10 (up to 213 bytes). It is a port of
 * web/qr.js and gives the same picture (tab5/tests/qr_check.c compares them). No LVGL in here. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PADDY_QR_MAX_SIZE 57 /* version 10 is 57 modules square */

/* Encodes text. modules must hold PADDY_QR_MAX_SIZE * PADDY_QR_MAX_SIZE bytes; row y, column x is modules[y * size + x]
 * (1 is dark). Returns the size in modules, or 0 when the text is too long (more than 213 bytes) or empty. */
int paddy_qr_encode(const char *text, uint8_t *modules);

#ifdef __cplusplus
}
#endif
