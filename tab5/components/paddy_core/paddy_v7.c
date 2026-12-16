#include "paddy_v7.h"
#include <math.h>
#include <string.h>
#include <strings.h>

/* ---------- looks ---------- */
int paddy_theme_clamp(int pref) { return pref >= 0 && pref < PADDY_TH_COUNT ? pref : PADDY_TH_DARK; }
bool paddy_theme_is_auto(int pref) { return pref == PADDY_TH_AUTO; }
int paddy_theme_look(int pref, bool auto_light) {
    switch (paddy_theme_clamp(pref)) {
    case PADDY_TH_LIGHT: return PADDY_LOOK_LIGHT;
    case PADDY_TH_AUTO: return auto_light ? PADDY_LOOK_LIGHT : PADDY_LOOK_DARK;
    case PADDY_TH_PLAYFUL: return PADDY_LOOK_PLAYFUL;
    default: return PADDY_LOOK_DARK;
    }
}
/* The theme table: each theme has a name and its light and dark palette. A new theme is one row here and one palette in paddy_ui.c (load_pal). */
static const struct { const char *name; int dark, light; } STYLES[PADDY_STYLE_COUNT] = {
    {"Pro", PADDY_LOOK_DARK, PADDY_LOOK_LIGHT},
    {"Playful", PADDY_LOOK_PLAYFUL_DARK, PADDY_LOOK_PLAYFUL},
    {"Detailed", PADDY_LOOK_DETAILED_DARK, PADDY_LOOK_DETAILED_LIGHT},
};
int paddy_style_clamp(int s) { return s >= 0 && s < PADDY_STYLE_COUNT ? s : PADDY_STYLE_PRO; }
int paddy_appearance_clamp(int a) { return a >= PADDY_TH_DARK && a <= PADDY_TH_AUTO ? a : PADDY_TH_DARK; }
const char *paddy_style_name(int s) { return STYLES[paddy_style_clamp(s)].name; }
const char *paddy_appearance_name(int a) { return paddy_appearance_clamp(a) == PADDY_TH_LIGHT ? "Light" : paddy_appearance_clamp(a) == PADDY_TH_AUTO ? "Auto" : "Dark"; }
int paddy_look_for(int style, int appearance, bool auto_light) {
    int a = paddy_appearance_clamp(appearance);
    bool light = a == PADDY_TH_LIGHT || (a == PADDY_TH_AUTO && auto_light);
    return light ? STYLES[paddy_style_clamp(style)].light : STYLES[paddy_style_clamp(style)].dark;
}
bool paddy_look_is_dark(int look) { return look == PADDY_LOOK_DARK || look == PADDY_LOOK_PLAYFUL_DARK || look == PADDY_LOOK_DETAILED_DARK; }
bool paddy_look_is_detailed(int look) { return look == PADDY_LOOK_DETAILED_DARK || look == PADDY_LOOK_DETAILED_LIGHT; }
uint32_t paddy_pro_neutral(int look, int idx) {
    static const uint32_t D[7] = {0x0c0c0d, 0x222224, 0x2c2c2f, 0x38383a, 0x171718, 0xf4f4f5, 0x9d9da0};
    static const uint32_t L[7] = {0xf2f2f4, 0xffffff, 0xe8e8ea, 0xd9d9dc, 0xffffff, 0x18181a, 0x646466};
    if (idx < 0 || idx > 6) return 0;
    return look == PADDY_LOOK_LIGHT ? L[idx] : D[idx];
}
bool paddy_auto_light(bool camera_ok, int verdict) { return camera_ok && verdict == 1; }
bool paddy_look_is_playful(int look) { return look == PADDY_LOOK_PLAYFUL || look == PADDY_LOOK_PLAYFUL_DARK; }
void paddy_theme_migrate(int old, int *style, int *appearance) {
    int o = paddy_theme_clamp(old);
    *style = o == PADDY_TH_PLAYFUL ? PADDY_STYLE_PLAYFUL : PADDY_STYLE_PRO;
    *appearance = o == PADDY_TH_PLAYFUL ? PADDY_TH_LIGHT : o;
}
const char *paddy_theme_name(int pref) {
    switch (paddy_theme_clamp(pref)) {
    case PADDY_TH_LIGHT: return "Pro light";
    case PADDY_TH_AUTO: return "Auto";
    case PADDY_TH_PLAYFUL: return "Playful";
    default: return "Pro dark";
    }
}

/* ---------- states ---------- */
typedef struct { const char *title, *sub; paddy_v7_tone_t tone; paddy_v7_strip_t strip; paddy_v7_act_t acts; int step; bool problem; } row_t;

/* The words and looks are the approved mockup's (design/mockups/redesign-pro-v7.html). sub NULL: the screen shows the job name or the printer's own words. */
static const row_t T[V7_COUNT] = {
    [V7_READY] = {"Ready", "Choose a file to start printing", V7_TONE_OK, V7_STRIP_LAST, V7_ACT_PRINT, 0, false},
    [V7_OFFLINE] = {"Offline", "Reconnecting to the printer", V7_TONE_DIM, V7_STRIP_NONE, V7_ACT_DETAILS_FIX, 0, true},
    [V7_CONNECTING] = {"Connecting", "Finding the printer on your Wi-Fi", V7_TONE_BLUE, V7_STRIP_NONE, V7_ACT_NONE, 0, false},
    [V7_BADCODE] = {"Access code rejected", "The printer did not accept the code", V7_TONE_ERR, V7_STRIP_TRY, V7_ACT_DETAILS_FIX, 0, true},
    [V7_UPDATING] = {"Updating", "Installing a new version", V7_TONE_BLUE, V7_STRIP_PROGRESS, V7_ACT_NONE, 0, false},
    [V7_LOADINFO] = {"Loading print info", "Reading the file", V7_TONE_BLUE, V7_STRIP_LOADING, V7_ACT_NONE, 0, false},
    [V7_HEATBED] = {"Heating bed", "Getting the plate to temperature", V7_TONE_HOT, V7_STRIP_STEPS, V7_ACT_CANCEL, 1, false},
    [V7_LEVEL] = {"Leveling bed", "Measuring the plate", V7_TONE_OK, V7_STRIP_STEPS, V7_ACT_CANCEL, 2, false},
    [V7_SCAN] = {"Scanning bed", "Checking the plate and first layer", V7_TONE_BLUE, V7_STRIP_STEPS, V7_ACT_CANCEL, 2, false},
    [V7_CLEAN] = {"Cleaning nozzle", "Wiping the tip", V7_TONE_OK, V7_STRIP_STEPS, V7_ACT_CANCEL, 3, false},
    [V7_HEATNOZ] = {"Heating nozzle", "Almost ready to print", V7_TONE_HOT, V7_STRIP_STEPS, V7_ACT_CANCEL, 4, false},
    [V7_HOMING] = {"Homing", "Finding the start position", V7_TONE_OK, V7_STRIP_STEPS, V7_ACT_CANCEL, 1, false},
    [V7_HEATCHAM] = {"Heating chamber", "Warming the air inside", V7_TONE_HOT, V7_STRIP_STEPS, V7_ACT_CANCEL, 1, false},
    [V7_MOTORS] = {"Testing motors", "Checking rods and motor noise", V7_TONE_OK, V7_STRIP_STEPS, V7_ACT_CANCEL, 1, false},
    [V7_CALIB] = {"Calibrating", "Extrusion and flow", V7_TONE_BLUE, V7_STRIP_STEPS, V7_ACT_CANCEL, 3, false},
    [V7_PLATE] = {"Identifying plate", "Reading the build plate", V7_TONE_BLUE, V7_STRIP_STEPS, V7_ACT_CANCEL, 2, false},
    [V7_PRINTING] = {"Printing", NULL, V7_TONE_OK, V7_STRIP_PROGRESS, V7_ACT_PAUSE_STOP, 0, false},
    [V7_FIRSTLAYER] = {"Checking first layer", NULL, V7_TONE_BLUE, V7_STRIP_PROGRESS, V7_ACT_PAUSE_STOP, 0, false},
    [V7_PAUSED] = {"Paused", "Paused by you", V7_TONE_WARN, V7_STRIP_PROGRESS, V7_ACT_RESUME_STOP, 0, false},
    [V7_PAUSEFILE] = {"Paused by file", "The print file asked for a pause", V7_TONE_WARN, V7_STRIP_PROGRESS, V7_ACT_RESUME_STOP, 0, false},
    [V7_PAUSESKIP] = {"Step skipped", "Paused to recover a lost step", V7_TONE_WARN, V7_STRIP_PROGRESS, V7_ACT_RESUME_STOP, 0, false},
    [V7_COOLING] = {"Cooling down", "Safe to touch soon", V7_TONE_BLUE, V7_STRIP_COOL, V7_ACT_NONE, 0, false},
    [V7_COMPLETE] = {"Print complete", NULL, V7_TONE_OK, V7_STRIP_DONE, V7_ACT_CLEAR, 0, false},
    [V7_FINISHING] = {"Finishing", "Parking the toolhead and cooling", V7_TONE_BLUE, V7_STRIP_TRY, V7_ACT_NONE, 0, false},
    [V7_CANCELLED] = {"Print cancelled", "Stopped by you", V7_TONE_DIM, V7_STRIP_TRY, V7_ACT_CLEAR, 0, false},
    [V7_FILCHANGE] = {"Changing filament", "Switching spools", V7_TONE_BLUE, V7_STRIP_PROGRESS, V7_ACT_PAUSE_STOP, 0, false},
    [V7_FILLOAD] = {"Loading filament", "Pushing filament in", V7_TONE_BLUE, V7_STRIP_TRY, V7_ACT_STOP_ONLY, 0, false},
    [V7_FILUNLOAD] = {"Unloading filament", "Pulling the filament back", V7_TONE_BLUE, V7_STRIP_TRY, V7_ACT_STOP_ONLY, 0, false},
    [V7_RUNOUT] = {"Out of filament", "The active spool is empty", V7_TONE_WARN, V7_STRIP_TRY, V7_ACT_DETAILS_FIX, 0, true},
    [V7_FAILED] = {"Print failed", "The print stopped", V7_TONE_ERR, V7_STRIP_TRY, V7_ACT_DETAILS_DISMISS, 0, true},
    [V7_COVER] = {"Front cover open", "Close the door to continue", V7_TONE_WARN, V7_STRIP_TRY, V7_ACT_DETAILS_DISMISS, 0, true},
    [V7_NOZHEAT] = {"Nozzle heat problem", "The nozzle is not heating", V7_TONE_ERR, V7_STRIP_TRY, V7_ACT_DETAILS_DISMISS, 0, true},
    [V7_BEDHEAT] = {"Bed heat problem", "The bed is not heating", V7_TONE_ERR, V7_STRIP_TRY, V7_ACT_DETAILS_DISMISS, 0, true},
    [V7_CHAMHEAT] = {"Chamber heat problem", "The chamber is not heating", V7_TONE_ERR, V7_STRIP_TRY, V7_ACT_DETAILS_DISMISS, 0, true},
    [V7_HBFAN] = {"Heat break fan slow", "Printing can continue for now", V7_TONE_WARN, V7_STRIP_TRY, V7_ACT_DETAILS_DISMISS, 0, true},
    [V7_COVERED] = {"Nozzle covered", "Filament is wrapped around the tip", V7_TONE_WARN, V7_STRIP_TRY, V7_ACT_DETAILS_DISMISS, 0, true},
    [V7_FIRSTBAD] = {"First layer problem", "The first layer looks wrong", V7_TONE_ERR, V7_STRIP_TRY, V7_ACT_DETAILS_DISMISS, 0, true},
    [V7_CUTTER] = {"Cutter problem", "The filament cutter is stuck", V7_TONE_WARN, V7_STRIP_TRY, V7_ACT_DETAILS_DISMISS, 0, true},
    [V7_AMSLOST] = {"AMS lost", "The filament system disconnected", V7_TONE_ERR, V7_STRIP_TRY, V7_ACT_DETAILS_DISMISS, 0, true},
    [V7_AISPAG] = {"Possible spaghetti", "AI Watch paused the print", V7_TONE_WARN, V7_STRIP_TRY, V7_ACT_DETAILS_FIX, 0, true},
    [V7_AICOLOR] = {"Wrong color", "AI Watch: a slot does not match the file", V7_TONE_WARN, V7_STRIP_TRY, V7_ACT_DETAILS_FIX, 0, true},
    [V7_NOPLATE] = {"No build plate", "AI Watch sees the bare heated bed", V7_TONE_WARN, V7_STRIP_TRY, V7_ACT_DETAILS_DISMISS, 0, true},
};

typedef struct { const char *word; paddy_v7_id_t id; } word_t;
/* The server's stage words (internal/bambu/stages.go) to a state. */
static const word_t W[] = {
    {"Leveling the bed", V7_LEVEL}, {"Heating the bed", V7_HEATBED}, {"Checking the rods", V7_MOTORS}, {"Changing filament", V7_FILCHANGE},
    {"Paused (M400)", V7_PAUSEFILE}, {"Out of filament", V7_RUNOUT}, {"Heating the nozzle", V7_HEATNOZ}, {"Calibrating extrusion", V7_CALIB},
    {"Scanning the bed", V7_SCAN}, {"Checking first layer", V7_FIRSTLAYER}, {"Identifying the plate", V7_PLATE}, {"Calibrating the lidar", V7_CALIB},
    {"Homing the toolhead", V7_HOMING}, {"Cleaning the nozzle", V7_CLEAN}, {"Checking nozzle heat", V7_HEATNOZ}, {"Paused by you", V7_PAUSED},
    {"Front cover is open", V7_COVER}, {"Calibrating flow", V7_CALIB}, {"Nozzle heat problem", V7_NOZHEAT}, {"Bed heat problem", V7_BEDHEAT},
    {"Unloading filament", V7_FILUNLOAD}, {"Paused, step skipped", V7_PAUSESKIP}, {"Loading filament", V7_FILLOAD}, {"Calibrating motors", V7_MOTORS},
    {"AMS lost", V7_AMSLOST}, {"Heat break fan is slow", V7_HBFAN}, {"Chamber heat problem", V7_CHAMHEAT}, {"Paused by the file", V7_PAUSEFILE},
    {"Motor noise test", V7_MOTORS}, {"Nozzle covered", V7_COVERED}, {"Cutter problem", V7_CUTTER}, {"First layer problem", V7_FIRSTBAD},
};

static bool lookup(const char *word, paddy_v7_id_t *id) {
    if (!word || !word[0]) return false;
    for (size_t i = 0; i < sizeof W / sizeof W[0]; i++)
        if (!strcmp(W[i].word, word)) { *id = W[i].id; return true; }
    return false;
}

static void fill(paddy_v7_info_t *o, paddy_v7_id_t id, const paddy_state_t *s) {
    const row_t *r = &T[id];
    o->id = id;
    o->title = r->title;
    o->sub = r->sub ? r->sub : (s && s->job[0] ? s->job : "");
    o->tone = r->tone;
    o->strip = r->strip;
    o->acts = r->acts;
    o->step = r->step;
    o->problem = r->problem;
    o->pulse = id != V7_READY && id != V7_OFFLINE && r->tone != V7_TONE_DIM;
}

void paddy_v7_classify(const paddy_state_t *s, const paddy_view_t *v, paddy_show_t show, bool connecting, bool updating, paddy_v7_info_t *out) {
    memset(out, 0, sizeof *out);
    paddy_v7_id_t id = V7_READY;
    if (updating) { fill(out, V7_UPDATING, s); return; }
    if (connecting || !s) { fill(out, V7_CONNECTING, s); return; }
    if (show == PADDY_SHOW_WRONG_CODE) { fill(out, V7_BADCODE, s); return; }
    if (show != PADDY_SHOW_NORMAL || !s->online) { fill(out, V7_OFFLINE, s); return; }

    paddy_v7_id_t w = V7_READY;
    bool by_word = lookup(s->stage_word, &w);
    bool active = v->mode == PADDY_MODE_PRINTING || v->mode == PADDY_MODE_HEATING || v->mode == PADDY_MODE_PAUSED || v->mode == PADDY_MODE_LOWFIL || v->mode == PADDY_MODE_RUNOUT;
    /* AI Watch looked before the print and the heated bed is bare: the print must not start (the server's problem word is noplate) */
    if (s->watch_alert[0] && s->watch_alert_at > 0 && (!strcmp(s->watch_problem, "noplate") || !strcmp(s->watch_problem, "no-plate") || !strcmp(s->watch_problem, "no_plate"))) { fill(out, V7_NOPLATE, s); return; }
    switch (v->mode) {
    case PADDY_MODE_HEATING:
        if (by_word) id = w;
        else if (s->caps_chamber && s->chamber_target > 0 && s->chamber_now < s->chamber_target - 3) id = V7_HEATCHAM;
        else if (s->bed_target > 0 && s->bed_now < s->bed_target - 3) id = V7_HEATBED;
        else if (s->nozzle_target > 0 && s->nozzle_now < s->nozzle_target - 3) id = V7_HEATNOZ;
        else id = V7_LOADINFO; /* preparing with nothing to name yet: the file is being read */
        break;
    case PADDY_MODE_PRINTING:
    case PADDY_MODE_LOWFIL:
        if (by_word) id = w;
        else if (s->watch_alert[0] && !strcmp(s->watch_problem, "spaghetti") && s->watch_alert_at > 0 && !strcmp(s->watch_status, s->watch_alert)) id = V7_AISPAG;
        else id = V7_PRINTING;
        break;
    case PADDY_MODE_PAUSED:
        id = by_word ? w : V7_PAUSED;
        if (id == V7_PRINTING || id == V7_FIRSTLAYER) id = V7_PAUSED;
        break;
    case PADDY_MODE_RUNOUT: id = V7_RUNOUT; break;
    case PADDY_MODE_FAILED:
        id = by_word && T[w].problem ? w : V7_FAILED;
        break;
    case PADDY_MODE_DONE:
        id = paddy_safe_touch(true, s->bed_now, s->nozzle_now) ? V7_COMPLETE : V7_COOLING;
        break;
    default: /* idle */
        if (by_word) id = w;
        else if (s->ended_at > 0 && !paddy_safe_touch(true, s->bed_now, s->nozzle_now)) id = V7_COOLING;
        else id = V7_READY;
        break;
    }
    /* a problem or filament step the printer names wins over the base state while a job runs */
    if (active && by_word && (T[w].problem || w == V7_FILCHANGE || w == V7_FILLOAD || w == V7_FILUNLOAD)) id = w;
    /* a printer that has its door open and says nothing else */
    if (id == V7_READY && s->caps_door && s->door) id = V7_COVER;
    fill(out, id, s);
}

bool paddy_v7_has_signal(paddy_v7_id_t id) {
    switch (id) {
    case V7_UPDATING:   /* only the Tab5's own update, not the printer's: the printer's firmware install is not in the report */
    case V7_FINISHING:  /* no report of "parking and cooling" */
    case V7_CANCELLED:  /* the server reports failed for both a cancel and a failure */
    case V7_AICOLOR:    /* AI Watch has no wrong-color finding */
        return false;
    default: return true;
    }
}

static const paddy_v7_help_t H[V7_COUNT] = {
    [V7_OFFLINE] = {"Cannot reach the printer", "Paddy has not heard from the printer for a while.", {"Check the printer is on", "Check it is on the same Wi-Fi", "Check the access code in Settings"}, "Check the printer is on"},
    [V7_BADCODE] = {"Access code rejected", "The printer did not accept the access code, so Paddy cannot connect.", {"On the printer: Settings, Network", "Read the access code", "Type it into Paddy Settings"}, "Read the code on the printer"},
    [V7_RUNOUT] = {"The spool ran out", "The active spool is empty and no matching spool is available to switch to.", {"Insert a new spool in a slot", "Tap Load on the Filament screen", "Resume the print"}, "Load a new spool"},
    [V7_FAILED] = {"The print stopped", "The printer stopped the print to protect itself. A clogged nozzle is the usual cause.", {"Unload the filament", "Clear the nozzle tip", "Load the filament and retry"}, "Clear the nozzle tip"},
    [V7_COVER] = {"The front cover is open", "The printer will not start or continue with the door open.", {"Close the front door", "Check that nothing blocks it", "The print continues by itself"}, "Close the front door"},
    [V7_NOZHEAT] = {"The nozzle is not heating", "The nozzle did not reach its temperature in time, so the print stopped.", {"Turn the printer off and on", "Check the nozzle cable is seated", "Contact support if it repeats"}, "Turn the printer off and on"},
    [V7_BEDHEAT] = {"The bed is not heating", "The heatbed did not reach its temperature in time.", {"Turn the printer off and on", "Check the bed cable under the plate", "Contact support if it repeats"}, "Turn the printer off and on"},
    [V7_CHAMHEAT] = {"The chamber is not heating", "The chamber heater did not reach its temperature.", {"Close the front door and top lid", "Lower the chamber temperature", "Restart the printer"}, "Close the door and top lid"},
    [V7_HBFAN] = {"The heat break fan is slow", "The fan that cools the top of the nozzle is turning slower than normal.", {"Printing can continue for now", "Check the fan is not blocked", "Replace it if it stays slow"}, "Check the fan is not blocked"},
    [V7_COVERED] = {"The nozzle is covered", "Filament has wrapped around the nozzle.", {"Pause and open the front door", "Clean the filament off the nozzle", "Restart the print"}, "Clean the nozzle"},
    [V7_FIRSTBAD] = {"The first layer looks wrong", "The first layer did not stick or came out uneven.", {"Clean the build plate", "Check the bed is level", "Try printing again"}, "Clean the build plate"},
    [V7_CUTTER] = {"The filament cutter is stuck", "The cutter did not finish its cut, so filament could not be swapped.", {"Open the front door", "Free the cutter handle", "Retry the filament change"}, "Free the cutter handle"},
    [V7_AMSLOST] = {"The AMS was disconnected", "The printer lost contact with the filament system.", {"Check the AMS cable at both ends", "Power the AMS off and on", "Retry"}, "Check the AMS cable"},
    [V7_AISPAG] = {"Possible spaghetti", "AI Watch thinks the print has come loose and is making a tangle, so it paused the print.", {"Look at the camera view", "If it is a tangle, stop the print", "If it looks fine, resume"}, "Look at the camera"},
    [V7_NOPLATE] = {"There is no build plate on the bed", "AI Watch looked before the print started and the heated bed is bare. Printing now would put filament straight on the bed.", {"Put the build plate on the bed", "Press it down flat until it sits", "Start the print again"}, "Put the build plate on"},
    [V7_AICOLOR] = {"Filament color does not match", "The camera sees a different color than the file asks for in this slot.", {"Check which spool is in the slot", "Fix the color on the Filament screen", "Resume the print"}, "Check the spool"},
};

bool paddy_v7_help(paddy_v7_id_t id, paddy_v7_help_t *out) {
    if ((unsigned)id >= V7_COUNT || !H[id].title) return false;
    *out = H[id];
    return true;
}

bool paddy_v7_active_state(paddy_v7_id_t id) {
    switch (id) {
    case V7_HEATBED: case V7_LEVEL: case V7_SCAN: case V7_CLEAN: case V7_HEATNOZ: case V7_HOMING: case V7_HEATCHAM: case V7_MOTORS: case V7_CALIB:
    case V7_PRINTING: case V7_FIRSTLAYER: case V7_FILCHANGE: case V7_FILLOAD: case V7_FILUNLOAD:
        return true; /* paused by the person, cooling, finished, runout and every problem state are not here: those keep the columns bright */
    default:
        return false;
    }
}

bool paddy_v7_cols_dim(const paddy_v7_info_t *info, bool pref_on, bool main_page, bool attention, bool setup, uint32_t idle_ms, uint32_t motion_age_ms) {
    if (!pref_on || !main_page || !info || attention || setup || info->problem) return false;
    if (info->tone == V7_TONE_WARN || info->tone == V7_TONE_ERR) return false;
    if (!paddy_v7_active_state(info->id)) return false;
    return idle_ms >= PADDY_COLS_DIM_MS && motion_age_ms >= PADDY_COLS_DIM_MS;
}

bool paddy_v7_cols_attention(const paddy_state_t *s) {
    return s && (s->alert_count > 0 || s->issue_count > 0);
}

int paddy_v7_dim_amount(int look) { return look == PADDY_LOOK_DARK || look == PADDY_LOOK_DETAILED_DARK ? 94 : look == PADDY_LOOK_LIGHT || look == PADDY_LOOK_DETAILED_LIGHT ? 135 : look == PADDY_LOOK_PLAYFUL_DARK ? 100 : 145; }

static double lin_c(int v8) {
    double c = v8 / 255.0;
    return c <= 0.03928 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}
static double lum_c(uint32_t h) { return 0.2126 * lin_c((int)(h >> 16 & 255)) + 0.7152 * lin_c((int)(h >> 8 & 255)) + 0.0722 * lin_c((int)(h & 255)); }
double paddy_v7_contrast(uint32_t a, uint32_t b) {
    double x = lum_c(a), y = lum_c(b);
    if (x < y) { double t = x; x = y; y = t; }
    return (x + 0.05) / (y + 0.05);
}

bool paddy_boot_safe_mode(int streak) { return streak >= 1; }
int paddy_heat_level(int now, int target, int cool_ref) {
    if (now < 40) return 0;
    int ref = target > 0 ? target : cool_ref;
    if (ref <= 40) ref = 41;
    if (now >= ref - 3) return 8; /* at or near target */
    int l = 1 + (now - 40) * 7 / (ref - 43);
    return l < 1 ? 1 : l > 7 ? 7 : l;
}
uint32_t paddy_heat_rgb(int level) {
    if (level < 0) level = 0;
    if (level > 8) level = 8;
    const int c0[3] = {0x7c, 0x8a, 0xa0}, c1[3] = {0xff, 0x9a, 0x63};
    uint32_t out = 0;
    for (int i = 0; i < 3; i++) out = (out << 8) | (uint32_t)(c0[i] + (c1[i] - c0[i]) * level / 8);
    return out;
}
int paddy_boot_streak(const int *kinds, int n) {
    int run = 0;
    while (run < n && (kinds[run] == 1 || kinds[run] == 2)) run++;
    if (run == 0) return 0;
    if (kinds[0] == 2 && run < 3) return 0;
    return run;
}
bool paddy_boot_reset_theme(int streak) { return streak >= 3; }
bool paddy_boot_sound_ok(int streak, uint32_t uptime_ms, uint32_t played_mask, int tone) {
    if (streak < 1) return true;
    if (uptime_ms < 120000) return false;
    return tone < 0 || tone > 31 || !(played_mask & (1u << tone));
}
