#include "paddy_guide.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "paddy_guide_data.h"

/* A condition is "fact=value" (value may be a|b), "fact<number" or "fact>number". All must hold. */

static void fact_text(const paddy_guide_facts_t *f, const char *key, size_t kn, char *out, size_t n, bool *numeric, long *num) {
    const char *s = "";
    long v = 0;
    bool isnum = false;
    char tmp[16];
#define K(name) (kn == strlen(name) && !strncmp(key, name, kn))
    if (K("screen")) s = f->screen ? f->screen : "";
    else if (K("sheet")) s = f->sheet ? f->sheet : "";
    else if (K("mode")) s = f->mode ? f->mode : "";
    else {
        if (K("online")) v = f->online;
        else if (K("door")) v = f->door;
        else if (K("doorcap")) v = f->doorcap;
        else if (K("notices")) v = f->notices;
        else if (K("layer")) v = f->layer;
        else if (K("cool")) v = f->cool;
        else if (K("library")) v = f->library;
        else if (K("files")) v = f->files;
        else if (K("filament")) v = f->filament;
        isnum = true;
        if ((K("files") || K("filament")) && v < 0) { /* unknown: written ? in the rules */
            snprintf(tmp, sizeof tmp, "?");
            isnum = false;
        } else {
            snprintf(tmp, sizeof tmp, "%ld", v);
        }
        s = tmp;
    }
#undef K
    snprintf(out, n, "%s", s);
    *numeric = isnum;
    *num = v;
}

static bool one(const char *c, const paddy_guide_facts_t *f) {
    const char *op = c;
    while (*op && *op != '=' && *op != '<' && *op != '>') op++;
    if (!*op) return false;
    char have[40];
    bool numeric;
    long num;
    fact_text(f, c, (size_t)(op - c), have, sizeof have, &numeric, &num);
    const char *want = op + 1;
    if (*op == '=') { /* a|b|c */
        while (1) {
            const char *bar = strchr(want, '|');
            size_t len = bar ? (size_t)(bar - want) : strlen(want);
            if (strlen(have) == len && !strncmp(have, want, len)) return true;
            if (!bar) return false;
            want = bar + 1;
        }
    }
    if (!numeric) return false;
    long b = strtol(want, NULL, 10);
    return *op == '<' ? num < b : num > b;
}

bool paddy_guide_match(const char *const *cond, const paddy_guide_facts_t *f) {
    for (; *cond; cond++)
        if (!one(*cond, f)) return false;
    return true;
}

/* hide and bad lists: an empty list never applies */
static bool any_all(const char *const *cond, const paddy_guide_facts_t *f) { return cond[0] && paddy_guide_match(cond, f); }

paddy_guide_ready_t paddy_guide_ready(const paddy_guide_facts_t *f) {
    for (int i = 0; i < GUIDE_READY_N; i++)
        if (paddy_guide_match(GUIDE_READY[i].cond, f)) {
            const guide_ready_t *r = &GUIDE_READY[i];
            return (paddy_guide_ready_t){r->say, r->button, r->go, r->fix};
        }
    return (paddy_guide_ready_t){"", "", 0, 0};
}

const char *paddy_guide_what(void) { return GUIDE_WHAT; }

int paddy_guide_check_count(void) { return GUIDE_CHECK_N; }

paddy_guide_check_t paddy_guide_check(int i, const paddy_guide_facts_t *f) {
    const guide_check_t *c = &GUIDE_CHECKS[i];
    paddy_guide_check_t o = {c->id, c->name, c->fix, c->go, PADDY_CHECK_OK};
    if (any_all(c->hide, f)) o.state = PADDY_CHECK_HIDE;
    else if (any_all(c->bad, f)) o.state = PADDY_CHECK_BAD;
    return o;
}

void paddy_guide_check_text(int i, bool ok, const char *filament, int notices, char *out, int n) {
    const char *t = ok ? GUIDE_CHECKS[i].ok : GUIDE_CHECKS[i].no;
    size_t w = 0;
    while (*t && w + 1 < (size_t)n) {
        if (!strncmp(t, "{filament}", 10)) {
            w += (size_t)snprintf(out + w, (size_t)n - w, "%s", filament ? filament : "");
            t += 10;
        } else if (!strncmp(t, "{notices}", 9)) {
            w += (size_t)snprintf(out + w, (size_t)n - w, "%d", notices);
            t += 9;
        } else {
            out[w++] = *t++;
        }
        if (w >= (size_t)n) w = (size_t)n - 1;
    }
    out[w < (size_t)n ? w : (size_t)n - 1] = 0;
}

int paddy_guide_step_count(void) { return GUIDE_STEP_N; }
const char *paddy_guide_step_id(int i) { return GUIDE_STEPS[i].id; }
const char *paddy_guide_step_label(int i) { return GUIDE_STEPS[i].label; }

int paddy_guide_step(const paddy_guide_facts_t *f, const char **todo, const char **why) {
    for (int i = 0; i < GUIDE_FLOW_N; i++)
        if (paddy_guide_match(GUIDE_FLOW[i].cond, f)) {
            for (int k = 0; k < GUIDE_STEP_N; k++)
                if (!strcmp(GUIDE_STEPS[k].id, GUIDE_FLOW[i].step)) {
                    if (todo) *todo = GUIDE_FLOW[i].todo;
                    if (why) *why = GUIDE_FLOW[i].why;
                    return k;
                }
        }
    return -1;
}

bool paddy_guide_stuck(const paddy_guide_facts_t *f, const char **text, const char **lesson, int *card) {
    for (int i = 0; i < GUIDE_STUCK_N; i++)
        if (paddy_guide_match(GUIDE_STUCK[i].cond, f)) {
            if (text) *text = GUIDE_STUCK[i].text;
            if (lesson) *lesson = GUIDE_STUCK[i].lesson;
            if (card) *card = GUIDE_STUCK[i].card;
            return true;
        }
    return false;
}

int paddy_guide_tip_count(void) { return GUIDE_TIP_N; }

int paddy_guide_tip_index(const char *id) {
    for (int i = 0; i < GUIDE_TIP_N; i++)
        if (!strcmp(GUIDE_TIPS[i].id, id)) return i;
    return -1;
}

int paddy_guide_tip(const paddy_guide_facts_t *f, uint32_t retired) {
    for (int i = 0; i < GUIDE_TIP_N; i++)
        if (!(retired & (1u << i)) && paddy_guide_match(GUIDE_TIPS[i].cond, f)) return i;
    return -1;
}

void paddy_guide_tip_info(int i, const char **id, const char **text, const char **lesson, int *card, const char **retire_on) {
    if (id) *id = GUIDE_TIPS[i].id;
    if (text) *text = GUIDE_TIPS[i].text;
    if (lesson) *lesson = GUIDE_TIPS[i].lesson;
    if (card) *card = GUIDE_TIPS[i].card;
    if (retire_on) *retire_on = GUIDE_TIPS[i].retire;
}

uint32_t paddy_guide_tips_retiring_on(const char *event) {
    uint32_t m = 0;
    for (int i = 0; i < GUIDE_TIP_N; i++)
        if (GUIDE_TIPS[i].retire && !strcmp(GUIDE_TIPS[i].retire, event)) m |= 1u << i;
    return m;
}
