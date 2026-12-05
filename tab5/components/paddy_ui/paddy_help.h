/* Guided help for the Tab5: animated lessons for people who have never used a 3D printer.
 * The text and the pictures come from help/lessons.json (through paddy_lessons.h), the same
 * source the web app uses. Call everything with the LVGL lock held. */
#pragma once
#include <stdbool.h>

#include "lvgl.h"
#include "paddy_core.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    lv_color_t bg, card, card2, line, text, dim, acc, ok, warn, err, warnbg, errbg, dngbg;
} paddy_help_pal_t;

typedef struct {
    const lv_font_t *(*font)(int px);
    paddy_help_pal_t pal;   /* the owner refreshes it when the theme changes */
    bool animate;           /* false: show every picture in its last position */
    /* the person left the help: how is 0 (just closed), 1 (finished the first tour) or 2 (said Not now to the welcome) */
    void (*closed)(int how, void *user);
    void (*sound)(int what, void *user); /* 1 tap */
    void *user;
} paddy_help_env_t;

void paddy_help_init(paddy_help_env_t *env);   /* env must stay valid */
void paddy_help_open_for(const char *key);     /* the lesson that matches a screen or a printer state (see "context") */
void paddy_help_open_lesson(int lesson, int card, bool tour);
void paddy_help_open_id(const char *id, int card); /* a lesson by its id (the fix cards) */
void paddy_help_open_list(void);               /* every lesson, as a list */
void paddy_help_welcome(void);                 /* the first-run offer */
void paddy_help_close(void);
bool paddy_help_is_open(void);
const char *paddy_help_lesson_id(void); /* the lesson on show (for tests) */
int paddy_help_card(void);   /* the card on show (for tests) */
/* The standard list of model sites from help/lessons.json: how many were copied into out. */
int paddy_help_default_sites(paddy_site_t *out, int max);
int paddy_help_lesson_count(void);
int paddy_help_card_count(int lesson);

#ifdef __cplusplus
}
#endif
