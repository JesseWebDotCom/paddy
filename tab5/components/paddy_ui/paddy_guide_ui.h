/* The guidance built into the Tab5 screens: the front page's next step and checks, the step bar,
 * "show me how" rows and tips. The rules are paddy_guide.c; the words are help/lessons.json.
 * Call everything with the LVGL lock held. */
#pragma once
#include "lvgl.h"
#include "paddy_guide.h"
#include "paddy_help.h"
#include "paddy_core.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { PADDY_GUIDE_GO = 1, PADDY_GUIDE_LESSON = 2 };

typedef struct {
    const lv_font_t *(*font)(int px);
    paddy_help_pal_t pal;
    bool animate;
    int tips_retired;                    /* from the settings: bit i is tip i */
    int tips_seen;                       /* two bits per tip: how many times it was shown */
    /* a button was pressed: GO with target "filaments" or "notices", LESSON with a lesson id and a card */
    void (*act)(int what, const char *target, int card, void *user);
    void (*save)(const char *key, int value, void *user);
    void (*sound)(void *user);
    void *user;
} paddy_guide_env_t;

void paddy_guide_ui_init(paddy_guide_env_t *env); /* env must stay valid; call after the layers it sits on exist */

/* The idle front page below the top bar and the printer picture: the headline, what to do next and the
 * checks. midy is where the picture starts. Returns the y of the line under the headline text, where the caller
 * puts its live "what is Ready" label. filament is "PLA, slot 1" or "". */
int paddy_guide_ui_idle(lv_obj_t *r, const paddy_guide_facts_t *f, int midy, const char *filament, const char *find_url); /* find_url: a QR code to the web app's find page, shown when the printer is ready and nothing needs fixing */

/* The print-flow step bar at y, 84 px high. Returns false (and draws nothing) when no step applies. */
bool paddy_guide_ui_bar(lv_obj_t *r, int y, const paddy_guide_facts_t *f);

/* One line of what to do now and why, inside a sheet or a screen that has room (the plate question, the file check). */
bool paddy_guide_ui_hint(lv_obj_t *p, int x, int y, int w, const paddy_guide_facts_t *f);

/* The print library with no files: four ways to add one, each opening a short card, and a QR code for the phone page
 * (send_url). y is where it starts. */
void paddy_guide_ui_empty(lv_obj_t *r, int y, const char *send_url);

/* A QR code for text, drawn as one image that fits in a box of box pixels. Returns it (NULL when the text is too long). */
lv_obj_t *paddy_guide_ui_qr(lv_obj_t *p, int x, int y, int box, const char *text);

/* The Find something to print screen below the top bar: a QR code and a name for each model site, and a last code that
 * opens the phone page where a file or a link is sent to Paddy. */
void paddy_guide_ui_find(lv_obj_t *r, const paddy_site_t *sites, int n, const char *send_url);

/* A Show me how button for what is wrong (runout, low filament, printer offline). false when nothing is wrong. */
bool paddy_guide_ui_how(lv_obj_t *p, int x, int y, int w, int h, const paddy_guide_facts_t *f);
const char *paddy_guide_ui_how_text(const paddy_guide_facts_t *f); /* the one line that goes with it, or NULL */

/* Called as state arrives and now and then: shows or hides the tip, and notes a print starting or finishing. */
void paddy_guide_ui_tick(const paddy_guide_facts_t *f, bool quiet);

#ifdef __cplusplus
}
#endif
