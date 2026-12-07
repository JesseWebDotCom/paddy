/* Feeds the shared touch table (help/gesture-table.json) through paddy_gesture.c. */
#include <stdio.h>
#include <string.h>
#include "../components/paddy_core/paddy_gesture.h"
#include "gesture_table.h"

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void add(char *buf, size_t n, const char *w) { if (buf[0]) strncat(buf, " ", n - strlen(buf) - 1); strncat(buf, w, n - strlen(buf) - 1); }

int main(void) {
    for (unsigned i = 0; i < sizeof GCASES / sizeof GCASES[0]; i++) {
        const gcase_t *c = &GCASES[i];
        char got[160] = "";
        int nclk = 0, clk[8] = {0}, okc = 1;
        if (c->hold) {
            paddy_hold_t h;
            paddy_hold_init(&h);
            int fired = 0;
            for (int k = 0; k < c->n; k++) {
                bool f;
                paddy_hold_feed(&h, (uint32_t)c->path[k][0], c->path[k][1], c->path[k][2], c->path[k][3], &f);
                if (f) fired = 1;
            }
            okc = fired == c->fired;
        } else {
            paddy_gest_t g;
            paddy_gest_init(&g, 1280);
            if (c->quiet >= 0) paddy_gest_quiet(&g, (uint32_t)c->quiet);
            for (int k = 0; k < c->n; k++) {
                uint32_t t = (uint32_t)c->path[k][0];
                int ev = paddy_gest_feed(&g, t, c->path[k][1], c->path[k][2], c->path[k][3]);
                if (ev & PADDY_GE_UNPRESS) add(got, sizeof got, "unpress");
                if (ev & PADDY_GE_TAP) { add(got, sizeof got, "tap"); if (nclk < 8) clk[nclk++] = paddy_gest_click_ok(&g, t, 7); }
                if (ev & PADDY_GE_PAGE_LEFT) add(got, sizeof got, "page_left");
                if (ev & PADDY_GE_PAGE_RIGHT) add(got, sizeof got, "page_right");
                if (ev & PADDY_GE_SNAP_BACK) add(got, sizeof got, "snap_back");
                if (ev & PADDY_GE_SCROLL) add(got, sizeof got, "scroll");
                if (ev & PADDY_GE_IGNORED) add(got, sizeof got, "ignored");
            }
            okc = !strcmp(got, c->expect) && nclk == c->nclicks;
            for (int k = 0; k < c->nclicks && k < nclk; k++) if (clk[k] != c->clicks[k]) okc = 0;
        }
        checks++;
        if (!okc) { fails++; printf("FAIL %s: got \"%s\" expected \"%s\"\n", c->name, got, c->expect); }
    }
    char r[160];
    paddy_gest_t g; paddy_gest_init(&g, 1280); paddy_gest_report(&g, r, sizeof r);
    CHECK(!strcmp(r, "taps=0 swipes=0 pages=0 scrolls=0 ignored=0 spoiled=0 debounced=0"));
    printf("gesture: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
