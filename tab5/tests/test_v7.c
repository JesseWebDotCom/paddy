/* The v7 redesign's logic: the theme choice and the state the Home screen names. */
#include "paddy_v7.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static paddy_v7_info_t run(paddy_state_t *s) {
    paddy_view_t v;
    paddy_v7_info_t o;
    paddy_view_derive(s, false, &v);
    paddy_v7_classify(s, &v, s->online ? PADDY_SHOW_NORMAL : PADDY_SHOW_PRINTER_OFFLINE, false, false, &o);
    return o;
}
static paddy_state_t st(const char *phase, const char *word) {
    paddy_state_t s;
    memset(&s, 0, sizeof s);
    s.online = true;
    snprintf(s.phase, sizeof s.phase, "%s", phase);
    snprintf(s.stage_word, sizeof s.stage_word, "%s", word);
    snprintf(s.job, sizeof s.job, "Benchy.3mf");
    s.bed_now = 24; s.nozzle_now = 25;
    return s;
}

int main(void) {
    CHECK(paddy_theme_clamp(0) == 0 && paddy_theme_clamp(3) == 3);
    CHECK(paddy_theme_clamp(-1) == 0 && paddy_theme_clamp(4) == 0 && paddy_theme_clamp(99) == 0);
    CHECK(paddy_theme_look(PADDY_TH_DARK, true) == PADDY_LOOK_DARK);
    CHECK(paddy_theme_look(PADDY_TH_LIGHT, false) == PADDY_LOOK_LIGHT);
    CHECK(paddy_theme_look(PADDY_TH_PLAYFUL, true) == PADDY_LOOK_PLAYFUL);
    CHECK(paddy_theme_look(PADDY_TH_AUTO, true) == PADDY_LOOK_LIGHT);
    CHECK(paddy_theme_look(PADDY_TH_AUTO, false) == PADDY_LOOK_DARK);
    CHECK(paddy_theme_look(77, true) == PADDY_LOOK_DARK);
    CHECK(paddy_theme_is_auto(2) && !paddy_theme_is_auto(3));
    CHECK(!strcmp(paddy_theme_name(3), "Playful") && !strcmp(paddy_theme_name(-5), "Pro dark"));

    paddy_state_t s = st("idle", "");
    CHECK(run(&s).id == V7_READY);
    s = st("printing", "");
    paddy_v7_info_t o = run(&s);
    CHECK(o.id == V7_PRINTING && o.strip == V7_STRIP_PROGRESS && !strcmp(o.sub, "Benchy.3mf") && o.acts == V7_ACT_PAUSE_STOP);
    s = st("printing", "Checking first layer"); CHECK(run(&s).id == V7_FIRSTLAYER);
    s = st("prepare", "Leveling the bed"); o = run(&s); CHECK(o.id == V7_LEVEL && o.step == 2 && o.strip == V7_STRIP_STEPS);
    s = st("prepare", "Heating the bed"); CHECK(run(&s).id == V7_HEATBED);
    s = st("prepare", "Homing the toolhead"); CHECK(run(&s).id == V7_HOMING);
    s = st("prepare", "Cleaning the nozzle"); CHECK(run(&s).id == V7_CLEAN);
    s = st("prepare", "Scanning the bed"); CHECK(run(&s).id == V7_SCAN);
    s = st("prepare", "Identifying the plate"); CHECK(run(&s).id == V7_PLATE);
    s = st("prepare", "Calibrating flow"); CHECK(run(&s).id == V7_CALIB);
    s = st("prepare", "Motor noise test"); CHECK(run(&s).id == V7_MOTORS);
    s = st("prepare", ""); s.bed_target = 60; s.bed_now = 30; CHECK(run(&s).id == V7_HEATBED);
    s = st("prepare", ""); s.bed_target = 60; s.bed_now = 60; s.nozzle_target = 220; s.nozzle_now = 100; CHECK(run(&s).id == V7_HEATNOZ);
    s = st("prepare", ""); s.caps_chamber = true; s.chamber_target = 45; s.chamber_now = 25; CHECK(run(&s).id == V7_HEATCHAM);
    s = st("prepare", ""); CHECK(run(&s).id == V7_LOADINFO);
    s = st("paused", ""); CHECK(run(&s).id == V7_PAUSED);
    s = st("paused", "Paused by the file"); CHECK(run(&s).id == V7_PAUSEFILE);
    s = st("paused", "Paused, step skipped"); CHECK(run(&s).id == V7_PAUSESKIP);
    s = st("paused", "Paused by you"); o = run(&s); CHECK(o.id == V7_PAUSED && o.acts == V7_ACT_RESUME_STOP);
    s = st("printing", "Changing filament"); CHECK(run(&s).id == V7_FILCHANGE);
    s = st("printing", "Loading filament"); CHECK(run(&s).id == V7_FILLOAD);
    s = st("idle", "Unloading filament"); CHECK(run(&s).id == V7_FILUNLOAD);
    s = st("printing", "Nozzle covered"); o = run(&s); CHECK(o.id == V7_COVERED && o.problem && o.tone == V7_TONE_WARN);
    s = st("printing", "Nozzle heat problem"); CHECK(run(&s).id == V7_NOZHEAT);
    s = st("printing", "Cutter problem"); CHECK(run(&s).id == V7_CUTTER);
    s = st("printing", "AMS lost"); CHECK(run(&s).id == V7_AMSLOST);
    s = st("printing", "Heat break fan is slow"); CHECK(run(&s).id == V7_HBFAN);
    s = st("printing", "Front cover is open"); CHECK(run(&s).id == V7_COVER);
    s = st("printing", "Bed heat problem"); CHECK(run(&s).id == V7_BEDHEAT);
    s = st("printing", "Chamber heat problem"); CHECK(run(&s).id == V7_CHAMHEAT);
    s = st("printing", "First layer problem"); CHECK(run(&s).id == V7_FIRSTBAD);
    s = st("failed", ""); s.ended_at = 1000; s.server_now = 1100; o = run(&s); CHECK(o.id == V7_FAILED && o.problem);
    s = st("done", ""); s.ended_at = 1000; s.server_now = 1100; s.bed_now = 24; s.nozzle_now = 30; o = run(&s);
    CHECK(o.id == V7_COMPLETE && o.strip == V7_STRIP_DONE && o.acts == V7_ACT_CLEAR);
    s = st("done", ""); s.ended_at = 1000; s.server_now = 1100; s.bed_now = 60; s.nozzle_now = 150; CHECK(run(&s).id == V7_COOLING);
    s = st("paused", ""); snprintf(s.error, sizeof s.error, "ran out"); CHECK(run(&s).id == V7_RUNOUT);
    s = st("printing", ""); snprintf(s.watch_alert, sizeof s.watch_alert, "warning"); snprintf(s.watch_status, sizeof s.watch_status, "warning");
    snprintf(s.watch_problem, sizeof s.watch_problem, "spaghetti"); s.watch_alert_at = 5; CHECK(run(&s).id == V7_AISPAG);
    { /* AI Watch sees the bare bed before a print: No build plate, a problem state with Details and Dismiss */
        paddy_state_t q = st("idle", "");
        snprintf(q.watch_problem, sizeof q.watch_problem, "noplate"); snprintf(q.watch_alert, sizeof q.watch_alert, "warning"); q.watch_alert_at = 9;
        paddy_v7_info_t o = run(&q);
        CHECK(o.id == V7_NOPLATE && o.problem && o.tone == V7_TONE_WARN && !strcmp(o.title, "No build plate"));
    }
    s = st("idle", ""); s.caps_door = true; s.door = true; CHECK(run(&s).id == V7_COVER);

    paddy_view_t v; paddy_v7_info_t i2;
    s = st("idle", ""); s.online = false; paddy_view_derive(&s, false, &v);
    paddy_v7_classify(&s, &v, PADDY_SHOW_PRINTER_OFFLINE, false, false, &i2); CHECK(i2.id == V7_OFFLINE && i2.problem);
    paddy_v7_classify(&s, &v, PADDY_SHOW_WRONG_CODE, false, false, &i2); CHECK(i2.id == V7_BADCODE);
    paddy_v7_classify(NULL, &v, PADDY_SHOW_NORMAL, false, false, &i2); CHECK(i2.id == V7_CONNECTING);
    paddy_v7_classify(&s, &v, PADDY_SHOW_NORMAL, false, true, &i2); CHECK(i2.id == V7_UPDATING);

    int with_help = 0;
    for (int k = 0; k < V7_COUNT; k++) {
        paddy_v7_help_t h;
        if (paddy_v7_help((paddy_v7_id_t)k, &h)) { with_help++; CHECK(h.title && h.why && h.steps[0] && h.steps[1] && h.steps[2] && h.first); }
    }
    CHECK(with_help >= 14);
    CHECK(!paddy_v7_has_signal(V7_CANCELLED) && paddy_v7_has_signal(V7_PRINTING));
    /* the dim amounts: one per look, and the WCAG ratio itself */
    CHECK(paddy_v7_contrast(0x000000, 0xffffff) > 20.9 && paddy_v7_contrast(0xffffff, 0x000000) < 21.1 && paddy_v7_contrast(0x777777, 0x777777) < 1.01);
    for (int lk = 0; lk < PADDY_LOOK_COUNT; lk++) CHECK(paddy_v7_dim_amount(lk) > 60 && paddy_v7_dim_amount(lk) < 200);
    { /* Theme and Appearance are two settings: four palettes, and the old single value migrates so a unit keeps its look */
        int sty, app;
        paddy_theme_migrate(PADDY_TH_DARK, &sty, &app);    CHECK(sty == PADDY_STYLE_PRO && app == PADDY_TH_DARK);
        paddy_theme_migrate(PADDY_TH_LIGHT, &sty, &app);   CHECK(sty == PADDY_STYLE_PRO && app == PADDY_TH_LIGHT);
        paddy_theme_migrate(PADDY_TH_AUTO, &sty, &app);    CHECK(sty == PADDY_STYLE_PRO && app == PADDY_TH_AUTO);
        paddy_theme_migrate(PADDY_TH_PLAYFUL, &sty, &app); CHECK(sty == PADDY_STYLE_PLAYFUL && app == PADDY_TH_LIGHT);
        paddy_theme_migrate(77, &sty, &app);               CHECK(sty == PADDY_STYLE_PRO && app == PADDY_TH_DARK); /* junk: the default */
        /* the same look comes out of the old value and the migrated pair */
        for (int o = 0; o < PADDY_TH_COUNT; o++) {
            paddy_theme_migrate(o, &sty, &app);
            CHECK(paddy_look_for(sty, app, true) == paddy_theme_look(o, true) && paddy_look_for(sty, app, false) == paddy_theme_look(o, false));
        }
        CHECK(paddy_look_for(PADDY_STYLE_PRO, PADDY_TH_DARK, false) == PADDY_LOOK_DARK);
        CHECK(paddy_look_for(PADDY_STYLE_PRO, PADDY_TH_LIGHT, false) == PADDY_LOOK_LIGHT);
        CHECK(paddy_look_for(PADDY_STYLE_PLAYFUL, PADDY_TH_LIGHT, false) == PADDY_LOOK_PLAYFUL);
        CHECK(paddy_look_for(PADDY_STYLE_PLAYFUL, PADDY_TH_DARK, false) == PADDY_LOOK_PLAYFUL_DARK);
        CHECK(paddy_look_for(PADDY_STYLE_PLAYFUL, PADDY_TH_AUTO, true) == PADDY_LOOK_PLAYFUL && paddy_look_for(PADDY_STYLE_PLAYFUL, PADDY_TH_AUTO, false) == PADDY_LOOK_PLAYFUL_DARK);
        CHECK(paddy_look_is_dark(PADDY_LOOK_DARK) && paddy_look_is_dark(PADDY_LOOK_PLAYFUL_DARK) && !paddy_look_is_dark(PADDY_LOOK_LIGHT) && !paddy_look_is_dark(PADDY_LOOK_PLAYFUL));
        CHECK(!paddy_look_is_playful(PADDY_LOOK_DARK) && paddy_look_is_playful(PADDY_LOOK_PLAYFUL) && paddy_look_is_playful(PADDY_LOOK_PLAYFUL_DARK));
        CHECK(!strcmp(paddy_style_name(0), "Pro") && !strcmp(paddy_style_name(1), "Playful") && !strcmp(paddy_appearance_name(2), "Auto"));
        CHECK(paddy_look_for(PADDY_STYLE_DETAILED, PADDY_TH_DARK, false) == PADDY_LOOK_DETAILED_DARK && paddy_look_for(PADDY_STYLE_DETAILED, PADDY_TH_LIGHT, false) == PADDY_LOOK_DETAILED_LIGHT);
        CHECK(paddy_look_for(PADDY_STYLE_DETAILED, PADDY_TH_AUTO, true) == PADDY_LOOK_DETAILED_LIGHT && paddy_look_is_detailed(PADDY_LOOK_DETAILED_DARK) && !paddy_look_is_detailed(PADDY_LOOK_DARK));
        CHECK(paddy_look_is_dark(PADDY_LOOK_DETAILED_DARK) && !paddy_look_is_dark(PADDY_LOOK_DETAILED_LIGHT));
        CHECK(!strcmp(paddy_style_name(PADDY_STYLE_DETAILED), "Detailed") && paddy_style_clamp(PADDY_STYLE_COUNT) == PADDY_STYLE_PRO);
        /* Pro is neutral: every background, card, line, rail, text and dim color has red, green and blue within 6 of each other (no purple or blue tint) */
        for (int lk = PADDY_LOOK_DARK; lk <= PADDY_LOOK_LIGHT; lk++)
            for (int i = 0; i < 7; i++) {
                uint32_t c = paddy_pro_neutral(lk, i);
                int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255);
                int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
                CHECK(mx - mn <= 6);
            }
        CHECK(paddy_pro_neutral(PADDY_LOOK_DARK, 0) <= 0x0c0c0d && paddy_pro_neutral(PADDY_LOOK_LIGHT, 1) == 0xffffff);
        /* the text and dim colors keep their contrast on the page and on a card */
        for (int lk = PADDY_LOOK_DARK; lk <= PADDY_LOOK_LIGHT; lk++) {
            CHECK(paddy_v7_contrast(paddy_pro_neutral(lk, 5), paddy_pro_neutral(lk, 0)) >= 7.0);
            CHECK(paddy_v7_contrast(paddy_pro_neutral(lk, 6), paddy_pro_neutral(lk, 1)) >= 4.5);
        }
        /* no pink or purple cast anywhere in Pro: the neutrals above are within 6 and none leans red or blue */
        for (int lk = PADDY_LOOK_DARK; lk <= PADDY_LOOK_LIGHT; lk++)
            for (int i = 0; i < 7; i++) {
                uint32_t c = paddy_pro_neutral(lk, i);
                int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255);
                CHECK(r - g <= 4 && b - g <= 4 && r - b <= 4);
            }
        /* Auto follows the camera only: no camera, or no reading, is Dark */
        CHECK(paddy_auto_light(true, 1) && !paddy_auto_light(true, 0) && !paddy_auto_light(true, -1));
        CHECK(!paddy_auto_light(false, 1) && !paddy_auto_light(false, 0) && !paddy_auto_light(false, -1));
        CHECK(paddy_style_clamp(9) == PADDY_STYLE_PRO && paddy_appearance_clamp(3) == PADDY_TH_DARK); /* Playful as an appearance is not valid any more */
    }
    CHECK(paddy_v7_dim_amount(PADDY_LOOK_LIGHT) > paddy_v7_dim_amount(PADDY_LOOK_DARK)); /* a light page cannot dim as far as a dark one */
    /* auto-dim of the side columns */
    {
        paddy_v7_info_t d = {0};
        d.id = V7_PRINTING; d.tone = V7_TONE_OK;
        CHECK(paddy_v7_cols_dim(&d, true, true, false, false, 15000, UINT32_MAX));          /* printing, 15 s quiet: dim */
        CHECK(!paddy_v7_cols_dim(&d, true, false, false, false, 60000, UINT32_MAX));        /* a Settings screen (not a main page): full brightness, however long it is quiet */
        CHECK(!paddy_v7_cols_dim(&d, true, false, false, false, 15000, UINT32_MAX) && paddy_v7_cols_dim(&d, true, true, false, false, 15000, UINT32_MAX)); /* back on Home it dims again, after its own 15 s */
        CHECK(!paddy_v7_cols_dim(&d, true, true, false, false, 14999, UINT32_MAX));          /* just under: full */
        CHECK(!paddy_v7_cols_dim(&d, true, true, false, false, 60000, 3000));               /* someone was seen 3 s ago: full */
        CHECK(paddy_v7_cols_dim(&d, true, true, false, false, 60000, 15000));
        CHECK(!paddy_v7_cols_dim(&d, false, true, false, false, 60000, UINT32_MAX));        /* the switch is off */
        CHECK(!paddy_v7_cols_dim(&d, true, true, true, false, 60000, UINT32_MAX));          /* a message, warning or unread badge */
        CHECK(!paddy_v7_cols_dim(&d, true, true, false, true, 60000, UINT32_MAX));          /* set-up or offline */
        d.problem = true; CHECK(!paddy_v7_cols_dim(&d, true, true, false, false, 60000, UINT32_MAX)); d.problem = false;
        d.tone = V7_TONE_WARN; CHECK(!paddy_v7_cols_dim(&d, true, true, false, false, 60000, UINT32_MAX)); d.tone = V7_TONE_OK;
        static const paddy_v7_id_t act[] = {V7_HEATBED, V7_LEVEL, V7_SCAN, V7_CLEAN, V7_HEATNOZ, V7_HOMING, V7_FIRSTLAYER, V7_FILLOAD, V7_FILUNLOAD, V7_CALIB};
        for (unsigned k = 0; k < sizeof act / sizeof act[0]; k++) { d.id = act[k]; CHECK(paddy_v7_cols_dim(&d, true, true, false, false, 20000, 20000)); }
        { /* what counts as attention: information never keeps the columns bright, an open alert always does */
            paddy_state_t q = st("printing", "");
            snprintf(q.firmware_new, sizeof q.firmware_new, "0.5.0");
            CHECK(!paddy_v7_cols_attention(&q));                               /* a firmware update is pending: still dims */
            snprintf(q.health, sizeof q.health, "warn");
            CHECK(!paddy_v7_cols_attention(&q));                               /* a Health row is not ok: still dims */
            q.alert_count = 1;
            CHECK(paddy_v7_cols_attention(&q));                                /* a printer alert (HMS): stays full */
            q.alert_count = 0; q.issue_count = 1;
            CHECK(paddy_v7_cols_attention(&q));                                /* a watchdog warning: stays full */
            CHECK(!paddy_v7_cols_attention(NULL) && paddy_v7_cols_dim(&d, true, true, paddy_v7_cols_attention(&q), false, 99999, UINT32_MAX) == false);
        }
        static const paddy_v7_id_t calm[] = {V7_READY, V7_PAUSED, V7_COMPLETE, V7_CANCELLED, V7_COOLING, V7_RUNOUT, V7_FAILED, V7_OFFLINE, V7_UPDATING};
        for (unsigned k = 0; k < sizeof calm / sizeof calm[0]; k++) { d.id = calm[k]; CHECK(!paddy_v7_cols_dim(&d, true, true, false, false, 99999, UINT32_MAX)); }
    }
    { /* restart safety */
        { /* the heat color: cold under 40, climbing to the orange of the Nozzle and Heatbed cells at target, fading back down while it cools */
            CHECK(paddy_heat_level(25, 210, 250) == 0 && paddy_heat_level(39, 0, 250) == 0);
            CHECK(paddy_heat_level(40, 210, 250) == 1);
            CHECK(paddy_heat_level(208, 210, 250) == 8 && paddy_heat_level(210, 210, 250) == 8 && paddy_heat_level(230, 210, 250) == 8);
            int prev = 0, up = 1;
            for (int t = 25; t <= 210; t += 5) { int l = paddy_heat_level(t, 210, 250); if (l < prev) up = 0; prev = l; }
            CHECK(up); /* warming never goes backwards */
            prev = 9; int down = 1;
            for (int t = 250; t >= 25; t -= 5) { int l = paddy_heat_level(t, 0, 250); if (l > prev) down = 0; prev = l; }
            CHECK(down && paddy_heat_level(250, 0, 250) == 8 && paddy_heat_level(60, 0, 250) >= 1 && paddy_heat_level(38, 0, 250) == 0); /* cooling: by the real temperature, cold again under 40 */
            CHECK(paddy_heat_rgb(0) == 0x7c8aa0 && paddy_heat_rgb(8) == 0xff9a63);
            CHECK(paddy_heat_rgb(4) != paddy_heat_rgb(0) && paddy_heat_rgb(4) != paddy_heat_rgb(8));
        }
        { /* the reset-reason table: only real failures start safe mode */
            const int clean5[5] = {0, 0, 0, 0, 0}, panic1[3] = {1, 0, 0}, panic_clean[3] = {0, 1, 0}, p3[5] = {1, 1, 1, 0, 0};
            const int bo1[3] = {2, 0, 0}, bo2[3] = {2, 2, 0}, bo3[4] = {2, 2, 2, 0}, bo_after_panic[3] = {2, 1, 0}, panic_bo[3] = {1, 2, 0}, wd2[3] = {1, 1, 0};
            CHECK(paddy_boot_streak(clean5, 5) == 0);          /* five clean reboots in a row: normal every time */
            CHECK(paddy_boot_streak(panic1, 3) == 1);          /* a panic: safe mode once */
            CHECK(paddy_boot_streak(panic_clean, 3) == 0);     /* then the next clean boot is normal again */
            CHECK(paddy_boot_streak(p3, 5) == 3 && paddy_boot_reset_theme(paddy_boot_streak(p3, 5))); /* three panics in a row: the theme goes back to Pro */
            CHECK(paddy_boot_streak(bo1, 3) == 0 && paddy_boot_streak(bo2, 3) == 0); /* one or two brownouts (cable, weak supply) are not a crash */
            CHECK(paddy_boot_streak(bo3, 4) == 3);             /* three in a row are */
            CHECK(paddy_boot_streak(bo_after_panic, 3) == 0);  /* a brownout right after a panic does not extend it */
            CHECK(paddy_boot_streak(panic_bo, 3) == 2 && paddy_boot_streak(wd2, 3) == 2);
        }
        CHECK(!paddy_boot_safe_mode(0) && paddy_boot_safe_mode(1) && paddy_boot_safe_mode(2));
        CHECK(!paddy_boot_reset_theme(2) && paddy_boot_reset_theme(3));
        CHECK(paddy_boot_sound_ok(0, 0, 0, 3));                      /* a normal start plays its tones */
        CHECK(!paddy_boot_sound_ok(1, 5000, 0, 3));                  /* after a crash: silent at first */
        CHECK(!paddy_boot_sound_ok(2, 119999, 0, 7));
        CHECK(paddy_boot_sound_ok(1, 120000, 0, 7));                 /* later one tone is allowed ... */
        CHECK(!paddy_boot_sound_ok(1, 130000, 1u << 7, 7));          /* ... but not the same one twice in a boot */
    }
    printf(fails ? "v7: %d FAILED\n" : "v7: all passed\n", fails);
    return fails != 0;
}
