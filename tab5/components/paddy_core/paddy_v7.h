/* The v7 redesign's plain-C logic: the three looks (themes) and the state the Home screen names.
 * No LVGL, no hardware: tests/test_v7.c runs it on the host. */
#ifndef PADDY_V7_H
#define PADDY_V7_H
#include "paddy_core.h"

/* ---------- looks ---------- */
/* The theme preference (saved as "theme"): 0 Pro dark, 1 Pro light, 2 Auto (dark or light by the room or the clock), 3 Playful.
 * 0 to 2 mean what they always meant, so a saved choice from an older build still works. */
enum { PADDY_TH_DARK, PADDY_TH_LIGHT, PADDY_TH_AUTO, PADDY_TH_PLAYFUL, PADDY_TH_COUNT };
/* The look drawn: Auto resolved to dark or light. */
/* The four palettes: a theme (Pro, Playful) in an appearance (Dark, Light). PLAYFUL is Playful light; PLAYFUL_DARK is the dark plum one. */
enum { PADDY_LOOK_DARK, PADDY_LOOK_LIGHT, PADDY_LOOK_PLAYFUL, PADDY_LOOK_PLAYFUL_DARK, PADDY_LOOK_DETAILED_DARK, PADDY_LOOK_DETAILED_LIGHT, PADDY_LOOK_COUNT };
/* Theme (style) and Appearance are two settings. The saved appearance keeps the old numbers; 3 (the old Playful) is read once and migrated. */
enum { PADDY_STYLE_PRO, PADDY_STYLE_PLAYFUL, PADDY_STYLE_DETAILED, PADDY_STYLE_COUNT }; /* a third theme is one palette plus one row in the table in paddy_v7.c */
int paddy_theme_clamp(int pref);                 /* any saved number to 0..3; junk gives 0 (Pro dark, the default) */
int paddy_theme_look(int pref, bool auto_light); /* the look to draw; auto_light is Auto's answer (true: light) */
bool paddy_theme_is_auto(int pref);
const char *paddy_theme_name(int pref);
int paddy_style_clamp(int style);                /* 0..PADDY_STYLE_COUNT-1; junk gives Pro */
int paddy_appearance_clamp(int appearance);      /* 0 dark, 1 light, 2 auto; junk gives dark */
const char *paddy_style_name(int style);          /* "Pro", "Playful" */
const char *paddy_appearance_name(int appearance);/* "Dark", "Light", "Auto" */
/* The palette to draw: auto_light is Auto's answer (true: light). */
int paddy_look_for(int style, int appearance, bool auto_light);
bool paddy_look_is_dark(int look);
bool paddy_look_is_playful(int look);
bool paddy_look_is_detailed(int look); /* the old navy palette with the status glow */
/* Pro is neutral: true black or white and grays with no color tint. idx 0 bg, 1 card, 2 card2, 3 line, 4 rail, 5 text, 6 dim (0x00RRGGBB), for PADDY_LOOK_DARK or PADDY_LOOK_LIGHT. */
uint32_t paddy_pro_neutral(int look, int idx);
/* Appearance Auto: the camera's verdict (1 light, 0 dark, -1 none) counts only while the camera works; with no camera or no reading it is Dark. Returns true for light. */
bool paddy_auto_light(bool camera_ok, int verdict);
/* The old single Theme value (0 dark, 1 light, 2 auto, 3 playful) to the two settings: dark = Pro + Dark, light = Pro + Light, auto = Pro + Auto, playful = Playful + Light. */
void paddy_theme_migrate(int old_theme, int *style, int *appearance);

/* ---------- states ---------- */
typedef enum {
    V7_READY, V7_OFFLINE, V7_CONNECTING, V7_BADCODE, V7_UPDATING, V7_LOADINFO,
    V7_HEATBED, V7_LEVEL, V7_SCAN, V7_CLEAN, V7_HEATNOZ, V7_HOMING, V7_HEATCHAM, V7_MOTORS, V7_CALIB, V7_PLATE,
    V7_PRINTING, V7_FIRSTLAYER, V7_PAUSED, V7_PAUSEFILE, V7_PAUSESKIP, V7_COOLING, V7_COMPLETE, V7_FINISHING, V7_CANCELLED,
    V7_FILCHANGE, V7_FILLOAD, V7_FILUNLOAD, V7_RUNOUT,
    V7_FAILED, V7_COVER, V7_NOZHEAT, V7_BEDHEAT, V7_CHAMHEAT, V7_HBFAN, V7_COVERED, V7_FIRSTBAD, V7_CUTTER, V7_AMSLOST,
    V7_AISPAG, V7_AICOLOR, V7_NOPLATE,
    V7_COUNT /* 42 states; Standby (over ready, printing or a problem) is an overlay, so the mockup's 45 entries = 41 + 3 standby variants + the plain Standby pick */
} paddy_v7_id_t;

typedef enum { V7_TONE_OK, V7_TONE_HOT, V7_TONE_BLUE, V7_TONE_WARN, V7_TONE_ERR, V7_TONE_DIM } paddy_v7_tone_t;
/* What the strip under the picture shows. */
typedef enum { V7_STRIP_NONE, V7_STRIP_PROGRESS, V7_STRIP_STEPS, V7_STRIP_COOL, V7_STRIP_DONE, V7_STRIP_TRY, V7_STRIP_LAST, V7_STRIP_LOADING } paddy_v7_strip_t;
/* Which buttons the right of the card shows. */
typedef enum { V7_ACT_NONE, V7_ACT_PRINT, V7_ACT_CANCEL, V7_ACT_PAUSE_STOP, V7_ACT_RESUME_STOP, V7_ACT_CLEAR, V7_ACT_DETAILS_DISMISS, V7_ACT_DETAILS_FIX,
               V7_ACT_STOP_ONLY } paddy_v7_act_t;

typedef struct {
    paddy_v7_id_t id;
    const char *title, *sub; /* sub is the printer's own words or the job name when the table has none: never NULL */
    paddy_v7_tone_t tone;
    paddy_v7_strip_t strip;
    paddy_v7_act_t acts;
    int step;      /* the prepare step 1..5 (Bed, Level, Clean, Nozzle, Print); 0 when the state is not one */
    bool problem;  /* shows the error detail ("What happened") */
    bool pulse;    /* the dot next to the title pulses */
} paddy_v7_info_t;

/* The inputs the mapping needs beyond the printer state. show: paddy_select_show; connecting: the first reply has not come yet. */
void paddy_v7_classify(const paddy_state_t *s, const paddy_view_t *v, paddy_show_t show, bool connecting, bool updating, paddy_v7_info_t *out);

/* The "What happened" text for a problem state: the code (the printer's own when it sent one), the plain explanation and three steps. false when the state has none. */
typedef struct { const char *title, *why, *steps[3], *first; } paddy_v7_help_t;
bool paddy_v7_help(paddy_v7_id_t id, paddy_v7_help_t *out);

/* States the printer's report has no signal for yet (the screens exist, nothing sends the state): see paddy_v7_has_signal. */
bool paddy_v7_has_signal(paddy_v7_id_t id);

/* Auto-dim of the left rail and the right status column. They drop to a calm level only while the printer is busy with a job step and nothing needs
 * a person: pref_on is Settings > Display "Dim side columns while active"; attention is any open message, warning, alert or unread badge;
 * setup is the set-up or offline pictures; idle_ms is the time since the last touch (a wake from standby counts as one); motion_age_ms is the time
 * since the camera last saw someone (UINT32_MAX for never). Dim after PADDY_COLS_DIM_MS without either. */
#define PADDY_COLS_DIM_MS 15000
bool paddy_v7_active_state(paddy_v7_id_t id);
/* What keeps the columns bright besides the state: an open printer alert (HMS) or a watchdog issue, i.e. a Messages badge for a problem or warning.
 * A pending firmware update, a Health row that is not ok and humidity are information: they never keep the columns bright. */
bool paddy_v7_cols_attention(const paddy_state_t *s);
/* How much of a color stays when the columns are dimmed: 0..255 of the color over the column's own background (dim(color, bg, amount) = mix). Each look has
 * its own amount, the least dimming that still keeps the main text at WCAG 3:1 on the column and on the page (a light page cannot go as dim as a dark one:
 * its text is already close to the page color). paddy_v7_contrast is the WCAG ratio of two 0xRRGGBB colors. */
int paddy_v7_dim_amount(int look);
double paddy_v7_contrast(uint32_t a, uint32_t b);
bool paddy_v7_cols_dim(const paddy_v7_info_t *info, bool pref_on, bool main_page, bool attention, bool setup, uint32_t idle_ms, uint32_t motion_age_ms);
/* Restart safety. streak = how many restarts in a row were abnormal (a crash, a watchdog or a brownout), counting this boot.
 * paddy_boot_safe_mode: start in Pro for this boot (the saved theme is left alone). paddy_boot_reset_theme: after 3 in a row the saved theme goes back to Pro.
 * paddy_boot_sound_ok: after an abnormal restart nothing beeps for 120 s of uptime, and no tone plays twice in that boot (a loop must not replay the chime). */
bool paddy_boot_safe_mode(int streak);
/* The restarts that count toward safe mode. Each past restart (newest first) is 0 = normal (power on, USB or external reset, our own software restart, update),
 * 1 = a real failure (panic, task or interrupt watchdog, RTC watchdog) or 2 = a low-power reset (brownout). A normal restart ends the run. A run that starts with
 * a failure counts all its failures and low-power resets; a run that starts with a low-power reset counts only when there are 3 of them in a row (a weak supply
 * or an unplugged cable gives one now and then). */
int paddy_boot_streak(const int *kinds, int n);

/* The heat color of the nozzle tip and the bed in the Home picture. Level 0 is cold (under 40 C, safe to touch); 1..8 climb toward the heater's target (or, while it
 * cools with no target, toward cool_ref, the usual working temperature, so the fade follows the real temperature down). paddy_heat_rgb gives the color of a level: a
 * cool blue-gray at 0, mixing to the hot orange of the Nozzle and Heatbed cells (0xff9a63) at 8. */
int paddy_heat_level(int now, int target, int cool_ref);
uint32_t paddy_heat_rgb(int level);
bool paddy_boot_reset_theme(int streak);
bool paddy_boot_sound_ok(int streak, uint32_t uptime_ms, uint32_t played_mask, int tone);
#endif
