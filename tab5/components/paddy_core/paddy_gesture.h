/* One place for the touch rules: what is a tap, a swipe, a scroll and a hold.
 * The web app has the same rules (web/gesture.js) and both run the same table, tests/gesture_table.json.
 * Pure C: feed it (time, x, y, down) samples and it says what happened. */
#ifndef PADDY_GESTURE_H
#define PADDY_GESTURE_H
#include <stdbool.h>
#include <stdint.h>

/* The tuned constants. Change them here only. Distances are px at 1280 wide; times are ms. */
#define PADDY_G_TAP_MOVE 10      /* a tap moves less than this in total */
#define PADDY_G_TAP_MS 450       /* and is over within this time */
#define PADDY_G_SWIPE_START 12   /* movement beyond this is a swipe or a scroll, never a tap */
#define PADDY_G_PAGE_PCT 25      /* travel past this share of the width turns the page */
#define PADDY_G_FLING_X10 8      /* or a fling this fast turns it (0.8 px per ms, in tenths) */
#define PADDY_G_FLING_MIN 40     /* a fling must still travel this far */
#define PADDY_G_FAST_X10 15      /* a start this fast (1.5 px per ms) counts as a swipe before 12 px */
#define PADDY_G_IGNORE_MS 150    /* touches this soon after a wake, the saver or a page snap are ignored */
#define PADDY_G_DEBOUNCE_MS 250  /* a second click on the same control inside this is dropped */
#define PADDY_G_HOLD_MS 1200     /* Hold to stop */
#define PADDY_G_HOLD_MOVE 8      /* any movement beyond this cancels the hold */
#define PADDY_G_MIN_TARGET_H 56  /* tap targets are at least this tall at 1280x720 */
#define PADDY_G_MIN_GAP 12       /* and keep this gap between neighbours */

enum {
    PADDY_GE_PRESS = 1,      /* a finger went down on something: show the pressed look */
    PADDY_GE_UNPRESS = 2,    /* it turned into a swipe or scroll: remove the pressed look, no click will come */
    PADDY_GE_TAP = 4,        /* a clean tap, on release: fire the click now */
    PADDY_GE_PAGE_LEFT = 8,  /* swipe done, turn to the next page */
    PADDY_GE_PAGE_RIGHT = 16,/* swipe done, turn to the page before */
    PADDY_GE_SNAP_BACK = 32, /* swipe too short: the view springs back */
    PADDY_GE_SCROLL = 64,    /* mostly vertical: the list under the finger scrolls, the pager keeps out */
    PADDY_GE_IGNORED = 128   /* a touch inside the wake window: used up, nothing happens */
};

typedef struct {
    int width;
    int st; /* 0 idle, 1 pressed, 2 swiping, 3 scrolling, 4 spoiled (moved or too slow), 5 ignored */
    int x0, y0, x, y, maxd;
    uint32_t t0, ignore_until, last_click_t;
    int last_click_id;
    int taps, swipes, pages, scrolls, ignored, spoiled, debounced;
} paddy_gest_t;

void paddy_gest_init(paddy_gest_t *g, int width);
/* The screen woke, the saver closed, or a page snap finished: ignore touches for PADDY_G_IGNORE_MS. */
void paddy_gest_quiet(paddy_gest_t *g, uint32_t t);
/* One touch sample; returns the PADDY_GE_* events it caused (0 for most samples). */
int paddy_gest_feed(paddy_gest_t *g, uint32_t t, int x, int y, bool down);
/* After a TAP: may the control `id` click now? False for a second click on the same control inside 250 ms. */
bool paddy_gest_click_ok(paddy_gest_t *g, uint32_t t, int id);
/* "taps=3 swipes=2 pages=1 scrolls=1 ignored=1 spoiled=2 debounced=1" for the boot and debug report. */
void paddy_gest_report(const paddy_gest_t *g, char *out, int n);

/* Hold to stop: a press-and-hold with a fill. Movement past 8 px or letting go cancels; a swipe or a tap never completes it. */
typedef struct { bool on, dead, fired; int x0, y0; uint32_t t0; } paddy_hold_t;
void paddy_hold_init(paddy_hold_t *h);
/* Returns the fill in permille (0..1000); *fired is set once when it reaches 1000. */
int paddy_hold_feed(paddy_hold_t *h, uint32_t t, int x, int y, bool down, bool *fired);
#endif
