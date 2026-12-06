/* Print tips: the C resolver (paddy_core.c) against the shared examples in materials.txt (written by hand) and
 * materials_all.txt (every material, variant and model, made by tools/genmaterials.py). The Go test and tools/tips_check.js read
 * the same files. Also: the tables stay small, because the firmware's flash is nearly full. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "paddy_core.h"
#include "paddy_materials.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

static FILE *open_fixture(const char *name) {
    char p[80];
    FILE *f = fopen(name, "r");
    if (!f) { snprintf(p, sizeof p, "tab5/tests/%s", name); f = fopen(p, "r"); }
    return f;
}

/* split a line at '|' in place; returns the number of columns */
static int cols(char *ln, char **c, int max) {
    int n = 0;
    c[n++] = ln;
    for (char *p = ln; *p && n < max; p++)
        if (*p == '|') { *p = 0; c[n++] = p + 1; }
    return n;
}

static void examples(void) {
    FILE *f = open_fixture("materials.txt");
    CHECK(f != NULL);
    char ln[1000];
    int n = 0;
    while (f && fgets(ln, sizeof ln, f)) {
        if (ln[0] == '#' || ln[0] == '\n') continue;
        ln[strcspn(ln, "\n")] = 0;
        char *c[8] = {0};
        int nc = cols(ln, c, 8);
        for (int i = nc; i < 8; i++) c[i] = (char *)"";
        char types[8][40];
        const char *tp[8];
        int nt = 0;
        for (char *s = c[0]; nt < 8;) {
            char *e = strchr(s, ';');
            size_t l = e ? (size_t)(e - s) : strlen(s);
            snprintf(types[nt], sizeof types[nt], "%.*s", (int)l, s);
            tp[nt] = types[nt];
            nt++;
            if (!e) break;
            s = e + 1;
        }
        paddy_tip_t t;
        bool ok = paddy_tip_pick(tp, nt, c[1], &t);
        const char *key = ok ? t.key : "", *head = ok ? t.headline : "";
        n++;
        if (strcmp(key, c[2]) || strcmp(head, c[3])) printf("  \"%s\" on \"%s\": got \"%s\" \"%s\", wanted \"%s\" \"%s\"\n", c[0], c[1], key, head, c[2], c[3]);
        CHECK(!strcmp(key, c[2]) && !strcmp(head, c[3]));
        if (ok && c[4][0]) {
            double bed = atof(c[4]);
            static const char *const DN[] = {"unspecified", "open", "crack", "closed", "off", "shut_ok"};
            const char *door = DN[paddy_tip_door_at(&t, bed)];
            char chip[48];
            paddy_tip_chip_text(&t, bed, chip, sizeof chip);
            if (c[5][0] && strcmp(door, c[5])) printf("  \"%s\" on \"%s\" at %s C: door \"%s\", wanted \"%s\"\n", c[0], c[1], c[4], door, c[5]);
            if (c[6][0] && strcmp(chip, c[6])) printf("  \"%s\" on \"%s\" at %s C: chip \"%s\", wanted \"%s\"\n", c[0], c[1], c[4], chip, c[6]);
            CHECK(!c[5][0] || !strcmp(door, c[5]));
            CHECK(!c[6][0] || !strcmp(chip, c[6]));
        }
    }
    if (f) fclose(f);
    CHECK(n > 40);
}

static void everything(void) {
    FILE *f = open_fixture("materials_all.txt");
    CHECK(f != NULL);
    char ln[2000];
    int n = 0;
    while (f && fgets(ln, sizeof ln, f)) {
        if (ln[0] == '#' || ln[0] == '\n') continue;
        ln[strcspn(ln, "\n")] = 0;
        char *c[14] = {0};
        int nc = cols(ln, c, 14);
        CHECK(nc == 13);
        if (nc != 13) continue;
        paddy_tip_t t;
        bool ok = paddy_tip_resolve(c[0], c[1], &t);
        CHECK(ok);
        if (!ok) { printf("  \"%s\" on \"%s\": no material\n", c[0], c[1]); continue; }
        n++;
        static const char *const DN[] = {"unspecified", "open", "crack", "closed", "off", "shut_ok"};
        char chip[48], det[400];
        paddy_tip_chip_text(&t, 0, chip, sizeof chip);
        snprintf(det, sizeof det, "%s", t.details[0]);
        for (int i = 1; i < 3 && t.details[i][0]; i++) { strncat(det, "~", sizeof det - strlen(det) - 1); strncat(det, t.details[i], sizeof det - strlen(det) - 1); }
        const char *got[11] = {t.key, t.headline, "0", DN[paddy_tip_door_at(&t, 0)], chip, det, t.plate, t.nozzle, t.dry, t.ams, t.vent ? "1" : "0"};
        for (int i = 0; i < 11; i++) {
            if (strcmp(got[i], c[i + 2])) printf("  \"%s\" on \"%s\": column %d is \"%s\", wanted \"%s\"\n", c[0], c[1], i + 3, got[i], c[i + 2]);
            CHECK(!strcmp(got[i], c[i + 2]));
        }
    }
    if (f) fclose(f);
    CHECK(n > 100);
}

static void rules(void) {
    paddy_tip_t t;
    CHECK(!paddy_tip_resolve("", "P1S", &t));
    CHECK(!paddy_tip_resolve(NULL, "P1S", &t));
    CHECK(!paddy_tip_resolve("Generic", "P1S", &t));
    CHECK(paddy_tip_resolve("pla", NULL, &t) && !strcmp(t.key, "pla"));
    CHECK(paddy_tip_resolve("A really long name PLA with many words one two three four five six seven eight", "P1S", &t) || 1); /* must not crash */
    const char *none[] = {"Generic", NULL, ""};
    CHECK(!paddy_tip_pick(none, 3, "P1S", &t));
    CHECK(!paddy_tip_pick(none, 0, "P1S", &t));
    const char *lines[8];
    CHECK(paddy_tip_resolve("PLA", "P1S", &t));
    int n = paddy_tip_lines(&t, lines, 8);
    CHECK(n >= 4 && n <= 7);
    CHECK(paddy_tip_lines(&t, lines, 2) == 2);
    /* the setting rides on the state: printTips and tipsHidden */
    paddy_state_t st;
    const char *sj = "{\"printTips\":true,\"tipsHidden\":[\"abs\",\"pla\",\"gone\"]}";
    CHECK(paddy_state_parse(sj, strlen(sj), &st) && st.has_tips && st.tips_on);
    int ia = paddy_tip_key_index("abs"), ip = paddy_tip_key_index("pla");
    CHECK(ia >= 0 && ip >= 0 && ia != ip && paddy_tip_key_index("gone") < 0 && paddy_tip_key_index(NULL) < 0);
    CHECK(st.tips_hidden == (uint16_t)((1u << ia) | (1u << ip)));
    sj = "{\"printTips\":false}";
    CHECK(paddy_state_parse(sj, strlen(sj), &st) && st.has_tips && !st.tips_on && st.tips_hidden == 0);
    sj = "{\"online\":true}";
    CHECK(paddy_state_parse(sj, strlen(sj), &st) && !st.has_tips && !st.tips_on); /* an older server: no tips */
    sj = "{\"printTips\":true,\"tipsHidden\":[]}";
    CHECK(paddy_state_parse(sj, strlen(sj), &st) && st.tips_hidden == 0);
    sj = "{\"printTips\":true,\"tipsHidden\":[\"abs\"";
    CHECK(!paddy_state_parse(sj, strlen(sj), &st));
    char body[120];
    paddy_body_print_tips(body, sizeof body, false);
    CHECK(!strcmp(body, "{\"printTips\":false}"));
    paddy_body_tips_hidden(body, sizeof body, 0);
    CHECK(!strcmp(body, "{\"tipsHidden\":[]}"));
    paddy_body_tips_hidden(body, sizeof body, (uint16_t)((1u << ia) | (1u << ip)));
    CHECK(!strcmp(body, "{\"tipsHidden\":[\"pla\",\"abs\"]}") || !strcmp(body, "{\"tipsHidden\":[\"abs\",\"pla\"]}"));
    paddy_body_tips_hidden(body, 12, 0xffff);
    CHECK(strlen(body) < 12); /* never past the buffer */
    /* the tables stay small: flash is nearly full */
    CHECK(sizeof TIP_TXT + sizeof TIP_REC + sizeof TIP_IDX + sizeof TIP_MAT < 12 * 1024);
}

int main(void) {
    examples();
    everything();
    rules();
    printf("tips: %d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
