/* Runs every mocked printer state in help/states.json (as guide_fixtures.h) against paddy_guide.c. */
#include <stdio.h>
#include <string.h>

#include "paddy_guide.h"
#include "guide_fixtures.h"

static int fails, checks;
#define EXPECT(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s: ", F->name); printf(__VA_ARGS__); printf("\n"); } } while (0)

static bool same(const char *a, const char *b) { return (!a && !b) || (a && b && !strcmp(a, b)); }

int main(void) {
    for (int k = 0; k < GUIDE_FIXTURE_N; k++) {
        const guide_fixture_t *F = &GUIDE_FIXTURES[k];
        paddy_guide_facts_t f = {F->screen, F->sheet, F->mode, F->online, F->door, F->doorcap, F->notices, F->files, F->filament, F->layer, F->cool, F->library};
        paddy_guide_ready_t r = paddy_guide_ready(&f);
        EXPECT(same(r.button, F->button), "button %s, want %s", r.button, F->button);
        EXPECT(same(r.go, F->go), "go %s, want %s", r.go ? r.go : "none", F->go ? F->go : "none");
        EXPECT(same(r.fix, F->fix), "fix %s, want %s", r.fix ? r.fix : "none", F->fix ? F->fix : "none");
        static const char *const names[] = {"hide", "ok", "bad"};
        EXPECT(paddy_guide_check_count() == 4, "check count");
        for (int i = 0; i < 4 && i < paddy_guide_check_count(); i++) {
            paddy_guide_check_t c = paddy_guide_check(i, &f);
            EXPECT(!strcmp(names[c.state], F->chk[i]), "check %s is %s, want %s", c.id, names[c.state], F->chk[i]);
        }
        const char *todo = 0, *why = 0;
        int st = paddy_guide_step(&f, &todo, &why);
        EXPECT(same(st < 0 ? 0 : paddy_guide_step_id(st), F->step), "step %s, want %s", st < 0 ? "none" : paddy_guide_step_id(st), F->step ? F->step : "none");
        uint32_t retired = 0;
        char buf[160];
        snprintf(buf, sizeof buf, "%s", F->retired);
        for (char *p = strtok(buf, ","); p; p = strtok(0, ",")) {
            int ti = paddy_guide_tip_index(p);
            EXPECT(ti >= 0, "unknown retired tip %s", p);
            if (ti >= 0) retired |= 1u << ti;
        }
        int t = paddy_guide_tip(&f, retired);
        const char *tid = 0;
        if (t >= 0) paddy_guide_tip_info(t, &tid, 0, 0, 0, 0);
        EXPECT(same(tid, F->tip), "tip %s, want %s", tid ? tid : "none", F->tip ? F->tip : "none");
        const char *text = 0, *lesson = 0;
        int card = 0;
        char sk[64] = {0};
        if (paddy_guide_stuck(&f, &text, &lesson, &card)) snprintf(sk, sizeof sk, "%s:%d", lesson, card);
        EXPECT(same(sk[0] ? sk : 0, F->stuck), "stuck %s, want %s", sk, F->stuck ? F->stuck : "none");
    }
    char out[64];
    paddy_guide_check_text(1, true, "PLA, slot 1", 0, out, sizeof out);
    checks++;
    if (strcmp(out, "PLA, slot 1")) { fails++; printf("FAIL filament text %s\n", out); }
    paddy_guide_check_text(3, false, 0, 2, out, sizeof out);
    checks++;
    if (strcmp(out, "2 waiting")) { fails++; printf("FAIL notices text %s\n", out); }
    printf("guide: %d states, %d checks, %d failed\n", GUIDE_FIXTURE_N, checks, fails);
    return fails ? 1 : 0;
}
