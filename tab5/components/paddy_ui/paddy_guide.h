/* The rules behind the guidance built into the screens (what to do next, the checks, the step bar,
 * the stuck hints and the tips). The words and the rules are help/lessons.json, through
 * paddy_guide_data.h, the same source as web/guide.js. No LVGL in here: it is tested on the host
 * (tab5/tests/guide_check.c) against help/states.json. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *screen; /* "home", "library", "filedetail", ... */
    const char *sheet;  /* "plate" while the plate question is up, otherwise "" */
    const char *mode;   /* idle, heating, printing, paused, done, failed, lowfil, runout */
    int online, door, doorcap, notices;
    int files;    /* printable files: -1 unknown, 0 none, otherwise how many */
    int filament; /* -1 unknown, 0 none loaded, 1 loaded */
    int layer, cool, library; /* library: 1 when this screen can open the print library */
} paddy_guide_facts_t;

typedef struct { const char *say, *button, *go, *fix; } paddy_guide_ready_t;
typedef enum { PADDY_CHECK_HIDE, PADDY_CHECK_OK, PADDY_CHECK_BAD } paddy_check_state_t;
typedef struct { const char *id, *name, *fix, *go; paddy_check_state_t state; } paddy_guide_check_t;

bool paddy_guide_match(const char *const *cond, const paddy_guide_facts_t *f);

paddy_guide_ready_t paddy_guide_ready(const paddy_guide_facts_t *f);
const char *paddy_guide_what(void);

int paddy_guide_check_count(void);
paddy_guide_check_t paddy_guide_check(int i, const paddy_guide_facts_t *f);
/* the words for a check: "Connected" or "None loaded"; the filament text and the notice count fill the {} marks */
void paddy_guide_check_text(int i, bool ok, const char *filament, int notices, char *out, int n);

int paddy_guide_step_count(void);
const char *paddy_guide_step_id(int i);
const char *paddy_guide_step_label(int i);
/* which step of the print flow this is, or -1; todo and why are one short sentence each */
int paddy_guide_step(const paddy_guide_facts_t *f, const char **todo, const char **why);

bool paddy_guide_stuck(const paddy_guide_facts_t *f, const char **text, const char **lesson, int *card);

int paddy_guide_tip_count(void);
int paddy_guide_tip_index(const char *id); /* -1 when there is no such tip */
/* the first tip that fits and is not retired (bit i of retired is tip i), or -1 */
int paddy_guide_tip(const paddy_guide_facts_t *f, uint32_t retired);
void paddy_guide_tip_info(int i, const char **id, const char **text, const char **lesson, int *card, const char **retire_on);
/* bit mask of the tips that retire on an event ("started" or "finished") */
uint32_t paddy_guide_tips_retiring_on(const char *event);


#ifdef __cplusplus
}
#endif
