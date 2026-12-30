/* Paddy Tab5 screens. Layout numbers follow web/app.css (1280x720, 88 px targets).
 * Motion follows TAB5.md: a flat status tint, small-area motion only, an Animations switch. */
#include "paddy_ui.h"
#ifdef ESP_PLATFORM
#include "esp_log.h"
#endif
#include "paddy_printstrings.h"
#include "paddy_help.h"
#include "paddy_ambient.h"
#include "paddy_guide_ui.h"
#include "paddy_mascot.h"
#include "paddy_motion.h"
#include "paddy_gesture.h"
#include "paddy_v7.h"

#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants from TAB5.md ---------- */

#define OFFLINE_HEAD_PX 72 /* headline, at least 64 */
#define OFFLINE_SUB_PX 44  /* second line, at least 40 */
_Static_assert(OFFLINE_HEAD_PX >= 64, "offline headline must be at least 64 px");
_Static_assert(OFFLINE_SUB_PX >= 40, "offline second line must be at least 40 px");
#define PAIR_CODE_PX 144 /* the pairing code, at least 96 */
_Static_assert(PAIR_CODE_PX >= 96, "pairing code must be at least 96 px");
#define HOLD_MS PADDY_G_HOLD_MS /* hold to stop (1.2 s, paddy_gesture.h) */
static int s_padx = 44, s_pw = 1192; /* the page's left edge and width: 44 and 1192 on a full-width screen, the shell's page area inside the rail and status column */
#define PADX s_padx
#define PW s_pw
#define HW ((s_pw - 24) / 2)              /* half a page, for two columns with a 24 px gap */
#define PGX (s_padx + s_pw - 88 - 28 - 286)  /* the "< 1 / 2 >" pager, left of the ? */

/* ---------- palette (web/app.css tokens) ---------- */

typedef struct {
    lv_color_t bg, card, card2, line, text, dim, acc, ok, warn, err, warnbg, errbg, dngbg, dngtx, heat, cool;
    lv_color_t rail, onacc; /* v7: the side rails, and the text on an accent button */
} pal_t;
static int s_look; /* the look on screen: PADDY_LOOK_DARK, _LIGHT or _PLAYFUL (paddy_v7.h) */

static pal_t P;

static bool s_hxdim; /* the side columns are being painted in their calm level: every literal color is pulled toward the column's own background */
static int s_dimmix = 94; /* how much of a color stays when dimmed (paddy_v7_dim_amount for the look, set in load_pal) */
#define COLS_DIM_MIX s_dimmix
static lv_color_t hx(uint32_t v) { lv_color_t c = lv_color_hex(v); return s_hxdim ? lv_color_mix(c, P.rail, COLS_DIM_MIX) : c; }

/* The theme the screen shows: 0 dark, 1 light, 2 auto. Auto is worked out by auto_target (see "Auto appearance" below): the room's brightness
 * from the front camera, or the time of day on the server's clock when no camera works. */
static int64_t now_s(void);
/* the accent as text on the page: Playful light's pink is too pale to read as text, so its text version is a deeper pink of the same hue */
static lv_color_t acct(void);
static void load_pal(int look) {
    s_look = look;
    s_dimmix = paddy_v7_dim_amount(look);
    if (look == PADDY_LOOK_DARK || look == PADDY_LOOK_LIGHT) { /* Pro: neutral, true black or white and grays; only the accents carry color (paddy_pro_neutral) */
        lv_color_t bg = hx(paddy_pro_neutral(look, 0)), card = hx(paddy_pro_neutral(look, 1)), card2 = hx(paddy_pro_neutral(look, 2)), line = hx(paddy_pro_neutral(look, 3)),
                   rail = hx(paddy_pro_neutral(look, 4)), text = hx(paddy_pro_neutral(look, 5)), dim = hx(paddy_pro_neutral(look, 6));
        if (look == PADDY_LOOK_DARK)
            P = (pal_t){bg, card, card2, line, text, dim, hx(0x35d07f), hx(0x35d07f), hx(0xffb020), hx(0xff5b4d), hx(0x3a2a08), hx(0x3a1314), hx(0x46201f), hx(0xff8a80), hx(0xff7a45), hx(0x4aa3ff), rail, hx(0x07140d)};
        else
            P = (pal_t){bg, card, card2, line, text, dim, hx(0x0d8040), hx(0x0d7a3c), hx(0xb06f00), hx(0xcc3326), hx(0xfff0cf), hx(0xffe0dd), hx(0xffd9d6), hx(0xa3180f), hx(0xc9541a), hx(0x1f6fc9), rail, hx(0xffffff)};
    } else if (look == PADDY_LOOK_DETAILED_DARK) { /* Detailed: the palette of the first Tab5 design (navy-gray cards), with the status glow */
        P = (pal_t){hx(0x101114), hx(0x1c1e23), hx(0x282b31), hx(0x33363e), hx(0xf5f6f8), hx(0xa6adb8), hx(0x4a8dff),
                    hx(0x2fd27a), hx(0xf6b73c), hx(0xff5d52), hx(0x3a2a08), hx(0x3a1314), hx(0x46201f), hx(0xffb3ad), hx(0xff8a1f), hx(0x4aa8ff),
                    hx(0x0b0c0f), hx(0x07101f)};
    } else if (look == PADDY_LOOK_DETAILED_LIGHT) {
        P = (pal_t){hx(0xf5f6f9), hx(0xeceef2), hx(0xe3e6eb), hx(0xd3d8e0), hx(0x0f1218), hx(0x555e6b), hx(0x0a66d8),
                    hx(0x0d7a3c), hx(0xb06f00), hx(0xcc2a1e), hx(0xfff0cf), hx(0xffe0dd), hx(0xffd9d6), hx(0xa3180f), hx(0xc9541a), hx(0x1a66c0),
                    hx(0xffffff), hx(0xffffff)};
    } else if (look == PADDY_LOOK_PLAYFUL_DARK) { /* Playful dark: plum and pink, the same pastel hues, text at 4.5:1 or better */
        P = (pal_t){hx(0x241630), hx(0x33213f), hx(0x3f2a4d), hx(0x573b68), hx(0xfff0e8), hx(0xc9b0d4), hx(0xff7fb4),
                    hx(0x4fd89a), hx(0xffc24d), hx(0xff7b8f), hx(0x4a3412), hx(0x4d1a2c), hx(0x5a2030), hx(0xffa0b0), hx(0xff9a5e), hx(0x6fb2ff),
                    hx(0x1c1026), hx(0x2a1033)};
    } else { /* Playful: cream and pink */
        P = (pal_t){hx(0xffd9c7), hx(0xffffff), hx(0xffeedb), hx(0xf3cfa5), hx(0x2a2350), hx(0x765586), hx(0xff6fa5),
                    hx(0x0d7f4f), hx(0xa86400), hx(0xe0364f), hx(0xffe9bd), hx(0xffd9e0), hx(0xffd0d8), hx(0xb81d3a), hx(0xc8501a), hx(0x1f6fc9),
                    hx(0xffe2bf), hx(0x41294f)};
    }
}

/* the text color that reads on a fill: white or near-black, whichever has more WCAG contrast with it */
static lv_color_t on_fill(lv_color_t f) {
    uint32_t h = lv_color_to_u32(f);
    double ch[3] = {(double)(h >> 16 & 255) / 255.0, (double)(h >> 8 & 255) / 255.0, (double)(h & 255) / 255.0};
    for (int i = 0; i < 3; i++) ch[i] = ch[i] <= 0.03928 ? ch[i] / 12.92 : pow((ch[i] + 0.055) / 1.055, 2.4);
    double l = 0.2126 * ch[0] + 0.7152 * ch[1] + 0.0722 * ch[2];
    return (1.05 / (l + 0.05)) >= ((l + 0.05) / 0.06) ? hx(0xffffff) : hx(0x1c1020);
}
static lv_color_t acct(void) { return s_look == PADDY_LOOK_PLAYFUL ? hx(0xc2255c) : P.acc; }

/* ---------- fonts: one embedded TTF at any pixel size, symbols from LVGL's built-in font ---------- */

static const lv_font_t *symfont(int px) {
    if (px <= 30) return &lv_font_montserrat_28;
    if (px <= 36) return &lv_font_montserrat_34;
    if (px <= 46) return &lv_font_montserrat_40;
    return &lv_font_montserrat_48;
}

static int s_nfonts; /* how many font sizes exist: each one costs internal RAM (its glyph cache), see paddy_ui_font_count */
int paddy_ui_font_count(void) { return s_nfonts; }
/* Every size asked for lands on one of these: each size is a font with its own glyph caches, and each costs internal RAM on the unit. */
static int ladder_px(int px) {
    static const int L[] = {14, 16, 18, 22, 26, 30, 34, 38, 42, 46, 52, 60, 72, 86, 100, 112, 130, 170, 240};
    int best = L[0];
    for (size_t i = 0; i < sizeof L / sizeof L[0]; i++) if (abs(L[i] - px) <= abs(best - px)) best = L[i];
    return best;
}
static const lv_font_t *F(int px);
/* The bold weight: the same sizes, from Montserrat Bold. Each size is one more font (its own glyph caches), so only the home screen's headings and numbers use it. */
static const lv_font_t *FB(int px) {
    px = ladder_px(px);
    static lv_font_t *cache[24];
    static int cpx[24];
    static int n;
    for (int i = 0; i < n; i++)
        if (cpx[i] == px) return cache[i];
    size_t len = 0;
    const unsigned char *d = paddy_font_bold_data(&len);
    lv_font_t *f = lv_tiny_ttf_create_data(d, len, px);
    if (!f) return F(px);
    f->fallback = symfont(px);
    if (n < 24) { cache[n] = f; cpx[n] = px; n++; s_nfonts++; }
    return f;
}
static const lv_font_t *F(int px) {
    px = ladder_px(px);
    static lv_font_t *cache[40];
    static int cpx[40];
    static int n;
    for (int i = 0; i < n; i++)
        if (cpx[i] == px) return cache[i];
    size_t len = 0;
    const unsigned char *d = paddy_font_data(&len);
    lv_font_t *f = lv_tiny_ttf_create_data(d, len, px);
    if (!f) return symfont(px);
    f->fallback = symfont(px);
    if (n < 40) {
        cache[n] = f;
        cpx[n] = px;
        n++;
        s_nfonts = n;
#ifdef PADDY_FONT_LOG
        fprintf(stderr, "FONT %d\n", px);
#endif
    }
    return f;
}

/* ---------- state ---------- */

#define PADDY_DOWN_GRACE_MS 30000 /* a lost server or printer link shorter than this keeps the last screen (dimmed, with a note) */
enum { S_HOME, S_DETAILS, S_CAMERA, S_CONTROLS, S_FILAMENTS, S_SETTINGS, S_DISPLAY, S_NETWORK, S_MOVE, S_HISTORY, S_MAINT,
       S_NOTICES, S_ACTIVITY, S_SOUNDS, S_PHOTOS,
       S_LIBRARY, S_FILE, S_QUEUE, S_OBJECTS, S_TIMELAPSE, S_COSTS, S_DEVICES, S_PEOPLE, S_FIND, S_WIFI, S_PRINTERS, S_PRINTER,
       S_PRESENCE, S_PRESTEST, S_TIPS, S_AUTO, S_HEALTH, S_ABOUT, S_SPEED, S_FANS, S_WHAT, S_FIRMWARE, S_COUNT };
enum { SH_NONE, SH_STOP, SH_CONFIRM, SH_MORE, SH_HEAT, SH_AI, SH_INFO };
enum { C_PAUSE, C_CANCEL, C_COOL, C_SIGNOUT, C_JOGZ, C_HOME, C_FWTAB };

enum { A_GO, A_HPG, A_BACK, A_LIGHT, A_ASK, A_OKCONF, A_CLOSE, A_STOPASK, A_RESUME, A_DISMISS, A_DONE, A_SLOT, A_STEP, A_PRE, A_SPD,
       A_APPLY, A_WATCHAGAIN, A_WIFISCAN, A_WIFIPICK, A_THEME, A_PIN, A_PINX, A_PINGO, A_OVT, A_CAMFS, A_HUD, A_SETUP, A_SETUPSAVE, A_SHOWPW, A_SETUPCANCEL, A_USEFOUND, A_SOUND, A_PAIRRETRY, A_USEPIN, A_USECODE,
       A_JOG, A_EXT, A_JOGSTEP, A_MDONE, A_QUIET, A_QHOUR, A_UNITS, A_CLOCK, A_IDLE, A_TZ, A_SZONE, A_CLEAN, A_AL, A_PHOTO, A_PHOTOX, A_VOLUME, A_OFFMIN, A_DIM, A_F, A_HELP, A_HELPLIST, A_TAB, A_OTA, A_MORE, A_PLEVEL, A_ADARK, A_HEAT, A_HSTEP, A_HPRE, A_HSET, A_HKEY, A_STYLE, A_AI, A_CARD, A_HLTH, A_V7SPD, A_V7FAN, A_V7INFO, A_V7ERR };
/* what the alert prompt's buttons do (A_AL, v) */
enum { AL_YES, AL_NO, AL_WHO, AL_NEW, AL_BACK, AL_DIGIT, AL_DEL, AL_GO, AL_ALWAYS, AL_MILE, AL_LATER, AL_NAME, AL_DONE, AL_SKIP };

typedef struct { int a, v, k; } ab_t;

/* live bindings: values that change every second are updated in place, no rebuild */
enum { B_PCT, B_REMAIN, B_LAYERLINE, B_JOB_PCT, B_TILE_N, B_TILE_B, B_TILE_C, B_ARC, B_BAR, B_CELL, B_CUR_N, B_CUR_B,
       B_COOL, B_HEAT, B_HBAR, B_WATCH, B_PARC, B_PTEMP, B_TI, B_PBAR, B_PCTD, B_AGO, B_REMAINC, B_UNUSED };
typedef struct { lv_obj_t *o; int kind, arg; char cache[128]; int num; } bind_t;

static struct {
    paddy_ui_cbs_t cb;
    paddy_ui_prefs_t pf;
    paddy_state_t st;
    bool have_state;
    paddy_view_t v;
    paddy_link_t link;
    paddy_show_t show;
    bool dismissed;
    uint32_t done_key; /* end_key() of the print whose finished card has started its countdown */
    uint32_t end_ack; /* end_key() of the finished or failed print the person has dismissed, 0 for none */
    int screen, stack[8], sp;
    int sheet, conf;
    struct { int n, b, f, s; bool touched; } d;
    char pin[16], pin_err[96];
    paddy_pair_t pair;
    bool use_pin; /* the PIN pad instead of the pairing screen */
    const lv_image_dsc_t *cam;
    paddy_netinfo_t net;   /* the Tab5's own Wi-Fi: network name, signal, address */
    int64_t link_up_at;    /* server time when the link to Paddy last came up (the connection screen's last reconnect) */
    int printer_sel;       /* which printer of the picker is selected */
    bool want_cam;
    bool cam_gaveup;   /* the stream had CAM_WARM_MS and sent nothing: say so instead of "Connecting" */
    uint32_t cam_t0;   /* lv_tick_get() when the stream was last wanted and had no frame */
    bool overlays;
    bool hud_off; /* the camera's side panel is folded to a chip */
    /* setup */
    bool setup, first_boot;
    bool wifi_up;
    char setup_ssid[40], setup_server[64], found[64], wifi_status[64], server_label[80];
    /* layers */
    lv_obj_t *root, *sheet_l, *full_l;
    lv_obj_t *rail_h, *side_h; /* the two side columns of the v7 shell, redrawn alone when they dim or come back */
    bool cols_dim;
    bool cam_fs; /* the live view is full screen (Full screen / Exit) */
    int shell_active;
    uint32_t key_root, key_sheet, key_full;
    bool built_root, built_sheet, built_full;
    /* live widgets */
    bind_t bind[48];
    int nbind;
    lv_obj_t *cam_prev, *cam_full;
    lv_obj_t *pin_dots[12];
    int pin_dot_n;
    lv_obj_t *pin_err_l, *found_btn, *status_l, *pin_go, *pin_spin;
    paddy_state_t raw; /* the last state the printer reported, without the taps still waiting for an answer */
    uint32_t boot_ms;                    /* lv_tick_get() when the UI started: the start-up screen's time budget counts from here */
    bool pr_pending; uint32_t pr_at;     /* the printer stopped answering: its screen waits PADDY_DOWN_GRACE_MS too */
    lv_obj_t *lost_l, *lost_txt;         /* dims the last screen and says so while a short loss is being waited out */
    bool down_pending; uint32_t down_at; /* the stream dropped: "Can't connect" waits PADDY_DOWN_GRACE_MS so a server restart is quiet */
    bool pin_busy; /* a PIN was sent and the answer has not come back */
    lv_obj_t *ta_ssid, *ta_pass, *ta_srv, *save_btn, *show_btn;
    lv_obj_t *hold_bar;
    uint32_t hold_t0;
    paddy_gest_t gest; paddy_hold_t hold; bool gest_att, no_click; int pic_x, pic_y, pic_w, pic_h; /* touch rules: paddy_gesture.c */
    lv_timer_t *hold_timer, *clock_timer;
    lv_obj_t *sub_l, *off_sub;
    /* later batches */
    bool view;                      /* this screen is view only (GET /api/session role) */
    int jog;                        /* Move step: 1, 10 or 50 mm */
    struct { char axis; int mm; } pend_jog;
    paddy_hist_t hist;
    paddy_tipmem_t tipmem; /* the steady door and air tips of this print (paddy_tipmem_update) */
    int hist_state;                 /* 0 not asked, 1 loading, 2 loaded, 3 failed */
    paddy_audit_t audit[PADDY_AUDIT_MAX];
    int audit_n, audit_state;
    paddy_person_t people[PADDY_PEOPLE_MAX];
    int people_n, people_state;
    paddy_snap_t snaps[PADDY_SNAP_MAX];
    int snap_n, snap_state;
    const lv_image_dsc_t *photo;
    bool photo_open;                /* the viewer is showing (or waiting for) a photo */
    char photo_title[96];
    lv_obj_t *photo_l;
    paddy_cool_t cool;
    int hold_w; /* the width of the hold-to-stop bar */
    int info_page; /* the details sheet is a pager: which page is showing (0 Print, 1 Details, 2 Filament and AI Watch) */
    int hd; /* what the keypad shows, in the unit on screen */
    int hk, hv; /* the temperature sheet: which heater (0 nozzle, 1 bed) and the value being chosen */
    int64_t watch_last; /* the AI Watch alert time already seen */
    bool watch_primed;
    paddy_heat_t heat; /* the bed and nozzle heating up on the idle screen */
    paddy_touch_t touch; /* cool, warm or hot to touch (the worse of the bed and the nozzle, 1 degree of hysteresis): see paddy_touch_band */
    paddy_al_t al;
    paddy_idle_t idle;
    lv_obj_t *ota_l, *ota_title, *ota_sub, *ota_stat, *ota_bar, *ota_fill, *ota_pct, *ota_pose; /* the one calm screen shown while the update installs */
    uint32_t ota_drawn_ms;
    int ota_drawn_state;
    int home_page; /* the picture area of the front page: 0 the print, 1 the camera, 2 the details; it stays across events */
    int fil_sel; /* the spool picked on the Filament page, -1 until one is tapped (then the one in the nozzle) */
    int ota_next_s; /* seconds until the next quiet check for a newer Tab5 build */
    struct { int state, pct; char text[96]; } ota; /* the Tab5's own software update (Printer & server screen) */
    paddy_mode_t last_mode;
    char pinfo_job[96]; /* the print whose model information was asked for */
    char objs_job[96]; /* the print whose skippable objects were asked for */
    uint32_t rev;                   /* bumped when data a screen shows arrives, so the page rebuilds */
    lv_obj_t *al_l, *saver_l, *clean_l, *toast_l, *toast_txt, *al_kb, *al_ta;
    lv_obj_t *saver_dot, *saver_job; /* standby: the status dot in the card's corner and the job line under the card */
    lv_obj_t *saver_pm; /* Playful: the sleeping character, drawn from shapes */
    lv_obj_t *saver_clock, *saver_ap, *saver_line, *saver_bar, *saver_fill, *clean_count, *saver_blk, *saver_card, *saver_hint, *saver_pose, *saver_mi; /* saver_pose: the sleeping pose, once it has arrived */
    lv_obj_t *saver_temps, *saver_status, *saver_time, *saver_l1, *saver_l2, *saver_alert, *saver_icon, *saver_pct; /* the clock screen saver's lines */
    int saver_lvl;           /* the alert level the icon is pulsing for (paddy_pc_level_t), -1 for none yet */
    int saver_stage;          /* paddy_screen_t: FULL, DIM or OFF */
    uint32_t saver_hop;       /* which hop of the roaming clock, counted from the start of this saver */
    uint32_t saver_hop_at;    /* lv_tick_get() when the next hop is due */
    bool prev_door;
    lv_timer_t *tick_timer, *toast_timer;
    uint32_t clean_until;           /* lv_tick_get() value when cleaning mode ends, 0 when off */
    bool saver_waking;
    bool saver_on;
    /* Wake when someone is near */
    int pres_mode;            /* PADDY_PMODE_*: what the front camera was last told */
    int pres_state;           /* PADDY_PSTATE_*: whether the camera works (0 until the camera code says otherwise) */
    bool saver_pdim;          /* the saver is dim because small motion lifted a screen that was off (15 percent) */
    bool have_motion;         /* motion was seen since this saver began */
    uint32_t motion_at;       /* lv_tick_get() of the newest small or strong motion */
    int motion_bar, motion_tick; /* the Test screen's live bar, 0..100, and where the small threshold sits on it */
    bool pt_seen;             /* a picture was judged since the Test screen opened */
    lv_obj_t *pt_fill, *pt_word, *pt_tick;
    lv_timer_t *pt_timer;
    bool amb_hold;            /* Auto brightness or the dark hours were changed here and are on their way to the server */
    uint32_t amb_hold_at;
    bool pres_hold;           /* a change made here is on its way to the server: do not let an older state undo it */
    uint32_t pres_hold_at;
    /* Auto appearance: the theme and the backlight follow the room's brightness (paddy_ambient.c), or the clock when no camera works */
    paddy_amb_t amb;          /* the last few brightness numbers from the front camera, and the verdicts */
    bool auto_resolved;       /* the camera has answered (or cannot): Auto no longer holds the last palette */
    char wifi_ssid[8][33];    /* nearby networks from the unit's last scan, strongest first */
    int8_t wifi_rssi[8];
    int wifi_n;
    int wifi_scan;            /* 0 not asked, 1 scanning, 2 done */
    int safe_style;           /* safe mode after a crash: the saved theme style that was held back (0 none), offered as "Try again" under Display */
    int auto_shown;           /* the palette Auto has on screen (1 light, 0 dark); -1 when not worked out yet. It changes only inside the fade */
    bool amb_want;            /* the camera code was asked for ambient samples */
    bool fading;              /* the cross fade is running */
    int fade_to;              /* the palette the fade is heading for */
    lv_obj_t *fade_l;         /* the cover that fades in over the old palette and out over the new one */
    int bl_cur, bl_tgt;       /* the backlight percent last set, and the one the ramp is heading for */
    lv_timer_t *bl_timer;
    lv_obj_t *to_l, *to_fill, *to_txt; /* the timeout indicator: a thin shrinking bar and "Closes in 20 s" */
    paddy_dlg_t dlg_kind;          /* which timed dialog the indicator is for */
    uint32_t dlg_since;            /* lv_tick_get() when that dialog opened */
    uint32_t toast_since;
} G;

/* While the update downloads and installs the screen stays still: one static page, nothing rebuilt, no prompts, no saver. */
static bool ota_busy(void) { return G.ota.state == PADDY_OTA_LOADING || G.ota.state == PADDY_OTA_RESTART; }
static int eff_theme(void);
#define EFF_THEME() eff_theme()
static void ota_overlay_init(void);
static void ota_overlay_update(void);
/* One serial line at boot and on every change of look: the saved Theme and Appearance and the palette drawn (s_look), so a wrong look can be read off the unit. */
static void look_log(void) {
#ifdef ESP_PLATFORM
    static int last = -1;
    if (last == s_look) return;
    last = s_look;
    ESP_LOGI("look", "theme=%s appearance=%s auto_shown=%d auto_last=%d -> look=%d (%s%s)", paddy_style_name(G.pf.style), paddy_appearance_name(G.pf.theme), G.auto_shown, G.pf.auto_last,
             s_look, paddy_look_is_playful(s_look) ? "Playful " : paddy_look_is_detailed(s_look) ? "Detailed " : "Pro ", paddy_look_is_dark(s_look) ? "dark" : "light");
#endif
}

/* ---------- Auto appearance: the theme and the backlight follow the room ----------
 * With Theme on Auto the front camera stands in for a light sensor (paddy_ambient.c; the camera code gives one brightness number every
 * 10 to 45 seconds). The numbers become light or dark with hysteresis, and a backlight level. With no usable camera, or no number yet,
 * Auto is Dark. A change of palette fades (see theme_follow);
 * G.auto_shown is the palette on screen and changes only inside that fade. */
static bool amb_camera_ok(void) { return G.pres_state == PADDY_PSTATE_READY; }
/* Auto follows the camera only (no time of day): a dark room is Dark, a bright one Light. With no camera, or no reading yet, it is Dark. */
static int auto_target(void) {
    const bool live = amb_camera_ok() && paddy_amb_live(&G.amb, lv_tick_get());
    int verdict = live ? paddy_amb_theme(&G.amb, lv_tick_get(), 0) : -1;
    if (live || G.pres_state == PADDY_PSTATE_UNAVAILABLE || lv_tick_get() - G.boot_ms > 180000u) G.auto_resolved = true;
    /* the first minutes of a boot: no reading yet, so keep the palette Auto showed last time (no flash); the camera's first reading re-resolves it */
    if (!G.auto_resolved && G.pf.auto_last > 0) return G.pf.auto_last == 2 ? 1 : 0;
    return paddy_auto_light(amb_camera_ok(), verdict) ? 1 : 0;
}
static void auto_note(int shown) { /* remember what Auto showed, for the first frame of the next boot */
    const int v = shown == 1 ? 2 : 1;
    if (G.pf.auto_last == v) return;
    G.pf.auto_last = v;
    if (G.cb.save_pref) G.cb.save_pref("auto_last", v, G.cb.user);
}
static int eff_theme(void) {
    if (G.pf.theme != PADDY_TH_AUTO) return paddy_look_for(G.pf.style, G.pf.theme, false);
    if (G.auto_shown < 0) G.auto_shown = auto_target();
    return paddy_look_for(G.pf.style, PADDY_TH_AUTO, G.auto_shown == 1);
}
/* The backlight a lit screen uses: full, or the room's level when Theme is Auto and Auto brightness is on. The saver's own levels
 * (Saver brightness, the 15 percent glow) never go through here, so they win. */
static int full_pct(void) {
    if (G.pf.theme != 2 || !G.pf.auto_bright) return 100;
    return amb_camera_ok() ? paddy_amb_brightness(&G.amb, lv_tick_get(), 100) : 100; /* no camera: full brightness */
}
/* Set the backlight now (the saver and a wake use this; it ends any ramp). */
static void bl_set(int pct) {
    if (G.bl_timer) { lv_timer_delete(G.bl_timer); G.bl_timer = NULL; }
    G.bl_cur = G.bl_tgt = pct;
    if (G.cb.backlight) G.cb.backlight(pct, G.cb.user);
}
/* A change of the room's level moves the backlight in small steps (2 percent every 50 ms), not in one jump. */
static void bl_ramp_cb(lv_timer_t *t) {
    int d = G.bl_tgt - G.bl_cur;
    if (d == 0) { lv_timer_delete(t); G.bl_timer = NULL; return; }
    G.bl_cur += d > 0 ? (d > 2 ? 2 : d) : (d < -2 ? -2 : d);
    if (G.cb.backlight) G.cb.backlight(G.bl_cur, G.cb.user);
}
static void bl_head_to(int pct) {
    G.bl_tgt = pct;
    if (G.bl_cur != pct && !G.bl_timer) G.bl_timer = lv_timer_create(bl_ramp_cb, 50, NULL);
}

/* Each layer keeps its own button table, so rebuilding the page never overwrites what a sheet's buttons point to. */
enum { POOL_ROOT, POOL_SHEET, POOL_FULL, POOL_ALERT, POOL_PHOTO };
static ab_t pool_root[220], pool_sheet[64], pool_full[96], pool_alert[96], pool_photo[8];
static int n_root, n_sheet, n_full, n_alert, n_photo;
static ab_t *cur_pool = pool_root;
static int *cur_n = &n_root;
static int cur_max = (int)(sizeof pool_root / sizeof pool_root[0]);

static void use_pool(int w) {
    switch (w) {
    case POOL_SHEET: cur_pool = pool_sheet; cur_n = &n_sheet; cur_max = (int)(sizeof pool_sheet / sizeof pool_sheet[0]); break;
    case POOL_FULL: cur_pool = pool_full; cur_n = &n_full; cur_max = (int)(sizeof pool_full / sizeof pool_full[0]); break;
    case POOL_ALERT: cur_pool = pool_alert; cur_n = &n_alert; cur_max = (int)(sizeof pool_alert / sizeof pool_alert[0]); break;
    case POOL_PHOTO: cur_pool = pool_photo; cur_n = &n_photo; cur_max = (int)(sizeof pool_photo / sizeof pool_photo[0]); break;
    default: cur_pool = pool_root; cur_n = &n_root; cur_max = (int)(sizeof pool_root / sizeof pool_root[0]); break;
    }
    *cur_n = 0;
}

static ab_t *ab_new(int a, int v, int k) {
    if (*cur_n >= cur_max) return NULL;
    ab_t *p = &cur_pool[(*cur_n)++];
    *p = (ab_t){a, v, k};
    return p;
}

/* "Done" and "Dismiss" stick until the next print: the printer keeps saying done, so the end that was answered is remembered
 * (as in the web app). */
static uint32_t end_key(void) {
    uint32_t h = 2166136261u;
    for (const char *c = G.st.phase; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
    for (const char *c = G.st.job; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
    h = (h ^ (uint32_t)G.st.print_id) * 16777619u;
    return h | 1u;
}
static void derive_view(void) {
    paddy_view_derive(&G.st, G.dismissed, &G.v);
    if ((G.v.mode == PADDY_MODE_DONE || G.v.mode == PADDY_MODE_FAILED) && G.end_ack == end_key()) G.v.mode = PADDY_MODE_IDLE;
}
int paddy_ui_mode(void) { return (int)G.v.mode; }
/* the width in pixels of one line of text at a size, in the real font (the fit test of the print screen's words) */
int paddy_ui_text_width(const char *text, int px) {
    lv_point_t sz;
    lv_text_get_size(&sz, text, F(px), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return sz.x;
}

static int64_t now_s(void) { return G.cb.now ? G.cb.now(G.cb.user) : 0; }
static void play(paddy_tone_t t) {
    if (G.cb.sound) G.cb.sound((int)t, G.cb.user);
}
static bool busy(void) {
    paddy_mode_t m = G.v.mode;
    return m == PADDY_MODE_PRINTING || m == PADDY_MODE_HEATING || m == PADDY_MODE_PAUSED || m == PADDY_MODE_LOWFIL ||
           m == PADDY_MODE_RUNOUT;
}

static void render(bool force);
static void v_pct_place(lv_obj_t *dg, int digits);
static void hold_cb(lv_event_t *e);
static void help_maybe_welcome(void);
static void guide_facts(paddy_guide_facts_t *f);
static void guide_filament(char *out, size_t n);
static void guide_tick(void);
static void build_find(lv_obj_t *r);
static void find_send_url(char *out, size_t n);
static void help_sync(void);
static paddy_guide_env_t GE; /* what paddy_guide_ui.c needs from this file */
static void rebuild_root(void);

/* ---------- widgets ---------- */

static lv_obj_t *holder(lv_obj_t *p, int x, int y, int w, int h) {
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

/* Playful's thick outline on cards, buttons and pills: navy on the light page, a light plum on the dark one (3 px, big rounded corners) */
static void play_skin(lv_obj_t *o) {
    if (!paddy_look_is_playful(s_look)) return;
    lv_obj_set_style_border_width(o, 3, 0);
    lv_obj_set_style_border_color(o, paddy_look_is_dark(s_look) ? hx(0x8a62a8) : hx(0x2a2350), 0);
    lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
}
static lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h, lv_color_t bg, int r) {
    lv_obj_t *o = holder(p, x, y, w, h);
    lv_obj_set_style_bg_color(o, bg, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, r, 0);
    return o;
}

static lv_obj_t *lab(lv_obj_t *p, const char *t, int px, lv_color_t c, int x, int y, int w, lv_text_align_t al) {
    lv_obj_t *l = lv_label_create(p);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_label_set_text(l, t);
#ifdef PADDY_TEXT_AUDIT /* host audit: every label under 26 px, with the screen it was drawn on (make EXTRA=-DPADDY_TEXT_AUDIT) */
    if (px < 26 && t && t[0]) fprintf(stderr, "TEXT %d|scr %d sheet %d al %d|%s\n", px, G.screen, G.sheet, G.al.step, t);
#endif
    lv_obj_set_style_text_font(l, F(px), 0);
    lv_obj_set_style_text_color(l, c, 0);
    lv_obj_set_style_text_align(l, al, 0);
    if (w > 0) {
        lv_obj_set_width(l, w);
        lv_obj_set_height(l, lv_font_get_line_height(F(px)));
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    }
    lv_obj_set_pos(l, x, y);
    return l;
}

/* A paragraph: wraps inside w. */
static lv_obj_t *labw(lv_obj_t *p, const char *t, int px, lv_color_t c, int x, int y, int w) {
    lv_obj_t *l = lab(p, t, px, c, x, y, 0, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    return l;
}

static void on_click(lv_event_t *e);
static void act(int a, int v, int k);

enum { K_NORM, K_PRI, K_DNG, K_OUT, K_ICON, K_SEL };

static lv_obj_t *btn(lv_obj_t *p, int x, int y, int w, int h, const char *text, int px, int kind, int a, int v, int k) {
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_color_t bg = P.card2, fg = P.text;
    switch (kind) {
    case K_PRI: case K_SEL: bg = P.acc; fg = P.onacc; break;
    case K_DNG: bg = P.dngbg; fg = P.dngtx; break;
    case K_ICON: bg = P.card; break;
    default: break;
    }
    lv_obj_set_style_radius(o, paddy_look_is_playful(s_look) ? 38 : 26, 0);
    if (kind != K_ICON && kind != K_OUT) play_skin(o);
    if (kind == K_OUT) {
        lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(o, 3, 0);
        lv_obj_set_style_border_color(o, P.line, 0);
    } else {
        lv_obj_set_style_bg_color(o, bg, 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(o, lv_color_mix(hx(0x000000), bg, 40), LV_STATE_PRESSED);
    }
    lv_obj_set_style_transform_pivot_x(o, w / 2, 0); /* pressed: a little darker and a little smaller, the same everywhere */
    lv_obj_set_style_transform_pivot_y(o, h / 2, 0);
    lv_obj_set_style_transform_scale(o, 244, LV_STATE_PRESSED);
    /* a disabled button is greyed out and cannot be pressed */
    lv_obj_set_style_opa(o, LV_OPA_30, LV_STATE_DISABLED);
    if (text && text[0]) {
        lv_obj_t *l = lv_label_create(o);
        lv_label_set_text(l, text);
#ifdef PADDY_TEXT_AUDIT
        if (px < 26 && text && text[0]) fprintf(stderr, "TEXT %d|btn|%s\n", px, text);
#endif
        lv_obj_set_style_text_font(l, F(px), 0);
        lv_obj_set_style_text_color(l, fg, 0);
        lv_obj_center(l);
        lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    }
    ab_t *ab = ab_new(a, v, k);
    if (ab) lv_obj_add_event_cb(o, on_click, LV_EVENT_CLICKED, ab);
    return o;
}

static void disable(lv_obj_t *o);

/* The chamber light as a bulb icon: filled with a warm glow when on, an outline when off. No text; the shape and the
 * glow say it. Drawn from shapes so it needs no icon font. */
static void bulb_icon(lv_obj_t *btn_o, int w, int h, bool on) {
    lv_color_t warm = hx(0x241706), edge = hx(0x241706); /* dark on the yellow button */
    int cx = w / 2, top = h / 2 - 34;
    lv_obj_t *g = box(btn_o, cx - 22, top, 44, 44, on ? warm : P.card, LV_RADIUS_CIRCLE);
    lv_obj_set_style_border_width(g, on ? 3 : 4, 0);
    lv_obj_set_style_border_color(g, on ? edge : P.dim, 0);
    if (!on) lv_obj_set_style_bg_opa(g, LV_OPA_TRANSP, 0);
    lv_obj_t *neck = box(btn_o, cx - 14, top + 38, 28, 14, on ? warm : P.card, 6);
    lv_obj_set_style_border_width(neck, on ? 3 : 4, 0);
    lv_obj_set_style_border_color(neck, on ? edge : P.dim, 0);
    if (!on) lv_obj_set_style_bg_opa(neck, LV_OPA_TRANSP, 0);
    box(btn_o, cx - 12, top + 58, 24, 5, on ? edge : P.dim, 3);
    if (on) { /* a few rays */
        box(btn_o, cx - 2, top - 14, 4, 10, warm, 2);
        box(btn_o, cx - 40, top + 18, 10, 4, warm, 2);
        box(btn_o, cx + 30, top + 18, 10, 4, warm, 2);
    }
}

static lv_obj_t *light_btn(lv_obj_t *p, int x, int y, int w, int h) {
    bool on = G.st.light;
    lv_obj_t *o = btn(p, x, y, w, h, "", 28, K_ICON, A_LIGHT, 0, 0);
    if (on) {
        lv_obj_set_style_bg_color(o, hx(0xffe27a), 0); /* the light is on: a yellow button */
        lv_obj_set_style_border_width(o, 0, 0);
    }
    bulb_icon(o, w, h, on);
    if (G.view) disable(o);
    return o;
}

/* A dimmed, dead control. Each part gets its own opacity: object-wide opacity would need an LVGL layer buffer, and layers are what blanked the screen. */
static void dim_parts(lv_obj_t *o) {
    lv_obj_set_style_text_opa(o, LV_OPA_40, 0);
    lv_obj_set_style_line_opa(o, LV_OPA_40, 0);
    lv_obj_set_style_image_opa(o, LV_OPA_40, 0);
    lv_obj_set_style_border_opa(o, LV_OPA_40, 0);
    lv_obj_set_style_shadow_opa(o, LV_OPA_40, 0);
    if (lv_obj_get_style_bg_opa(o, 0) > LV_OPA_40) lv_obj_set_style_bg_opa(o, LV_OPA_40, 0);
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) dim_parts(lv_obj_get_child(o, (int32_t)i));
}
static void disable(lv_obj_t *o) {
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    dim_parts(o);
}

/* A button that controls the printer: a view-only screen shows it dimmed and it does nothing. */
static lv_obj_t *cbtn(lv_obj_t *p, int x, int y, int w, int h, const char *text, int px, int kind, int a, int v, int k) {
    lv_obj_t *o = btn(p, x, y, w, h, text, px, kind, a, v, k);
    if (G.view) disable(o);
    return o;
}

static lv_obj_t *dot(lv_obj_t *p, int x, int y, int d, lv_color_t c) {
    return box(p, x, y, d, d, c, LV_RADIUS_CIRCLE);
}

static lv_obj_t *bound(lv_obj_t *o, int kind, int arg) {
    if (G.nbind < (int)(sizeof G.bind / sizeof G.bind[0])) {
        bind_t *b = &G.bind[G.nbind++];
        memset(b, 0, sizeof *b);
        b->o = o;
        b->kind = kind;
        b->arg = arg;
        b->num = -1;
    }
    return o;
}

/* ---------- text for live values ---------- */

static void fmt_min(char *out, size_t n, int m) { paddy_dur_text(out, n, m); }

/* Minutes left, scaled by the learned ratio only when the server has 3 or more samples. */
static int rem_min(void) { return paddy_minutes_left(G.st.minutes, G.hist.ratio, G.hist.loaded ? G.hist.samples : 0); }

static void degs(char *out, size_t n, double celsius) { paddy_temp_text(out, n, celsius, G.pf.units); }

static int elapsed_min(void) {
    int pct = G.st.percent;
    return (pct > 0 && pct < 100) ? (G.st.minutes * pct) / (100 - pct) : 0;
}

static void live_text(const bind_t *b, char *out, size_t n) {
    const paddy_state_t *s = &G.st;
    const paddy_view_t *v = &G.v;
    switch (b->kind) {
    case B_PCT: snprintf(out, n, "%d%%", s->percent); break;
    case B_PCTD: snprintf(out, n, "%d", v->mode == PADDY_MODE_DONE ? 100 : s->percent < 0 ? 0 : s->percent > 100 ? 100 : s->percent); break;
    case B_AGO: if (s->ended_at > 0) paddy_ago(out, n, s->ended_at, now_s()); else snprintf(out, n, "just now"); break;
    case B_REMAIN: fmt_min(out, n, rem_min()); break;
    case B_REMAINC: { fmt_min(out, n, rem_min()); size_t k2 = 0; for (size_t i = 0; out[i]; i++) { if (out[i] == ' ' && (out[i + 1] == 'h' || out[i + 1] == 'm' || out[i + 1] == 'd')) continue; out[k2++] = out[i]; } out[k2] = 0; break; } /* "1h 24m": the unit hugs its number */
    case B_LAYERLINE: {
        if (b->arg == 4) { /* "Ready at 2:40 PM" */
            char fa[40];
            paddy_done_at(fa, sizeof fa, now_s(), rem_min(), G.pf.tz_min, G.pf.clock24);
            if (!strncmp(fa, "Done at ", 8)) snprintf(out, n, "Ready by %s", fa + 8); else out[0] = 0;
            break;
        }
        if (b->arg == 5) { /* the current layer, for the item card */
            if (s->layers > 0) snprintf(out, n, "Layer %d of %d", s->layer, s->layers); else out[0] = 0;
            break;
        }
        if (b->arg >= 2) { /* "Ready at 2:40 PM  ·  42%", or "Paused  ·  42%" */
            char fa[40];
            paddy_done_at(fa, sizeof fa, now_s(), rem_min(), G.pf.tz_min, G.pf.clock24);
            if (b->arg == 2 && !strncmp(fa, "Done at ", 8)) snprintf(out, n, "Ready at %s  \xC2\xB7  %d%%", fa + 8, s->percent);
            else snprintf(out, n, "%s  \xC2\xB7  %d%%", b->arg == 3 ? "Paused" : "Printing", s->percent);
            break;
        }
        char at[32];
        paddy_done_at(at, sizeof at, now_s(), rem_min(), G.pf.tz_min, G.pf.clock24);
        if (s->layers > 0) snprintf(out, n, "left  |  Layer %d/%d", s->layer, s->layers);
        else snprintf(out, n, "left  |  %s", at);
        break;
    }
    case B_COOL:
        paddy_cool_text(&G.cool, v->mode, s->bed_now, G.pf.units, out, n);
        if (!out[0] && b->arg == 1) snprintf(out, n, "%s", paddy_guide_what()); /* the idle screen's own line */
        break;
    case B_HEAT: {
        int w = b->arg;
        paddy_heat_text(&G.heat, w, w ? s->nozzle_now : s->bed_now, w ? s->nozzle_target : s->bed_target, G.pf.units, out, n);
        break;
    }
    case B_TI: { /* a temperature indicator chip: "270/270°" (arg 0 the nozzle, 1 the bed) */
        int now = b->arg ? v->bed_now : v->nozzle_now, tg = b->arg ? v->bed_target : v->nozzle_target;
        char a[16], t2[16];
        paddy_temp_text(a, sizeof a, now, G.pf.units);
        paddy_temp_text(t2, sizeof t2, tg, G.pf.units);
        if (tg > 0) { a[strlen(a) - 3] = 0; snprintf(out, n, "%s/%s", a, t2); } /* the degree sign is in the second number only */
        else snprintf(out, n, "%s", a);
        break;
    }
    case B_PTEMP: { /* Preparing: the heater being waited for */
        paddy_prep_t pr;
        paddy_prep(v, &pr);
        char a[16], t2[16];
        paddy_temp_text(a, sizeof a, pr.now, G.pf.units);
        paddy_temp_text(t2, sizeof t2, pr.target, G.pf.units);
        if (b->arg == 0) snprintf(out, n, "%s", a);
        else if (b->arg == 6) { a[strlen(a) - 1] = 0; snprintf(out, n, "%s", a); } /* the number and its degree sign: the unit letter is drawn smaller beside it */
        else if (b->arg == 3) { /* the percent slot while warming: "Bed 64° of 75°" */
            if (pr.target > 0) snprintf(out, n, "%s %s of %s", pr.nozzle ? "Nozzle" : "Heatbed", a, t2);
            else snprintf(out, n, "%s %s", pr.nozzle ? "Nozzle" : "Heatbed", a);
        }
        else if (b->arg == 4) { if (pr.minutes >= 1) snprintf(out, n, "Starts in about %d min", pr.minutes); else snprintf(out, n, "Starting now"); }
        else if (b->arg == 1) { if (pr.target > 0) snprintf(out, n, "%s of %s", a, t2); else snprintf(out, n, "%s", a); }
        else if (pr.minutes >= 1) snprintf(out, n, "Starts in about %d min", pr.minutes);
        else snprintf(out, n, "Starting now");
        break;
    }
    case B_WATCH: {
        paddy_watch_chip_t wc;
        paddy_watch_chip(s, v->mode, now_s(), &wc);
        if (wc.level == PADDY_WATCH_CALM) snprintf(out, n, "%.40s  \xC2\xB7  %.60s", wc.text, wc.sub);
        else snprintf(out, n, "%.40s: %.70s", wc.text, wc.sub);
        break;
    }
    case B_JOB_PCT: snprintf(out, n, "%s  |  %d%%", s->job[0] ? s->job : "Print", s->percent); break;
    case B_TILE_N: case B_CUR_N: degs(out, n, v->nozzle_now); break;
    case B_TILE_B: case B_CUR_B: degs(out, n, v->bed_now); break;
    case B_TILE_C: degs(out, n, v->chamber_now); break;
    case B_CELL:
        switch (b->arg) {
        case 0: if (elapsed_min()) fmt_min(out, n, elapsed_min()); else snprintf(out, n, "-"); break;
        case 1: snprintf(out, n, "%d%%", s->percent); break;
        case 2: snprintf(out, n, "%d / %d", s->layer, s->layers); break;
        case 3:
            if (s->caps_chamber) { degs(out, n, v->chamber_now); break; }
            out[0] = 0; /* no chamber sensor: the materials loaded instead, as on the web */
            for (int i = 0; i < s->tray_count; i++) {
                if (strlen(out) + strlen(s->trays[i].type) + 2 >= n) break;
                strcat(out, out[0] ? " " : "");
                strcat(out, s->trays[i].type[0] ? s->trays[i].type : "Empty");
            }
            if (!out[0]) snprintf(out, n, "-");
            break;
        case 4: degs(out, n, v->nozzle_now); break;
        case 6: { static const char *sn[4] = {"Silent", "Standard", "Sport", "Ludicrous"}; snprintf(out, n, "%s", s->speed >= 1 && s->speed <= 4 ? sn[s->speed - 1] : "-"); break; }
        case 7: snprintf(out, n, "%d%%", s->fan_part); break;
        case 8: {
            const paddy_tray_t *t = NULL;
            for (int i = 0; i < s->tray_count; i++) if (s->trays[i].active) t = &s->trays[i];
            if (!t && s->has_ext && s->ext.active) t = &s->ext;
            snprintf(out, n, "%s", t && t->type[0] && strcmp(t->type, "Empty") ? t->type : "-");
            break;
        }
        case 9: case 10: {
            char a1[16], a2[16];
            degs(a1, sizeof a1, b->arg == 9 ? v->nozzle_now : v->bed_now);
            degs(a2, sizeof a2, b->arg == 9 ? v->nozzle_target : v->bed_target);
            snprintf(out, n, "%s/%s", a1, a2);
            break;
        }
        case 11: degs(out, n, v->chamber_now); break;
        case 12: if (s->layers > 0) snprintf(out, n, "Layer %d of %d", s->layer, s->layers); else out[0] = 0; break;
        case 13: snprintf(out, n, "%d%%", s->percent); break;
        case 15: { /* the filament in use: its type and what is left */
            const paddy_tray_t *t = NULL;
            for (int i = 0; i < s->tray_count; i++) if (s->trays[i].active) t = &s->trays[i];
            if (!t && s->has_ext && s->ext.active) t = &s->ext;
            if (!t || !t->type[0] || !strcmp(t->type, "Empty")) snprintf(out, n, "-");
            else if (t->remain >= 0) snprintf(out, n, "%s  %d%%", t->type, t->remain);
            else snprintf(out, n, "%s", t->type);
            break;
        }
        case 14: { /* the one quiet line: heat, speed, layer */
            char a1[16], a2[16];
            static const char *sn[4] = {"Silent", "Standard", "Sport", "Ludicrous"};
            degs(a1, sizeof a1, v->nozzle_now);
            degs(a2, sizeof a2, v->bed_now);
            if (s->layers > 0) snprintf(out, n, "%s  \xC2\xB7  %s  \xC2\xB7  %s  \xC2\xB7  Layer %d/%d", a1, a2, s->speed >= 1 && s->speed <= 4 ? sn[s->speed - 1] : "-", s->layer, s->layers);
            else snprintf(out, n, "%s  \xC2\xB7  %s  \xC2\xB7  %s", a1, a2, s->speed >= 1 && s->speed <= 4 ? sn[s->speed - 1] : "-");
            break;
        }
        default: degs(out, n, v->bed_now); break;
        }
        break;
    default: out[0] = 0; break;
    }
}

static void arc_exec(void *o, int32_t v) { lv_arc_set_value((lv_obj_t *)o, v); }

static void refresh_live(void) {
    for (int i = 0; i < G.nbind; i++) {
        bind_t *b = &G.bind[i];
        if (b->kind == B_PBAR) {
            paddy_prep_t pr;
            paddy_prep(&G.v, &pr);
            if (b->num == pr.pct) continue;
            lv_obj_set_width(b->o, lv_obj_get_style_width(lv_obj_get_parent(b->o), LV_PART_MAIN) * pr.pct / 100);
            b->num = pr.pct;
            continue;
        }
        if (b->kind == B_PARC) {
            paddy_prep_t pr;
            paddy_prep(&G.v, &pr);
            if (b->num == pr.pct) continue;
            lv_arc_set_value(b->o, pr.pct);
            b->num = pr.pct;
            continue;
        }
        if (b->kind == B_HBAR) {
            int w = b->arg;
            int pct = paddy_heat_state(&G.heat, w) == PADDY_HEAT_READY ? 100
                    : paddy_heat_pct(w ? G.st.nozzle_now : G.st.bed_now, w ? G.st.nozzle_target : G.st.bed_target);
            if (b->num == pct) continue;
            lv_obj_set_width(b->o, lv_obj_get_style_width(lv_obj_get_parent(b->o), LV_PART_MAIN) * pct / 100);
            b->num = pct;
            continue;
        }
        if (b->kind == B_ARC || b->kind == B_BAR) {
            int pct = G.st.percent < 0 ? 0 : G.st.percent > 100 ? 100 : G.st.percent;
            if (b->num == pct) continue;
            if (b->kind == B_ARC) {
                if (G.pf.anim && b->num >= 0) {
                    lv_anim_t a;
                    lv_anim_init(&a);
                    lv_anim_set_var(&a, b->o);
                    lv_anim_set_exec_cb(&a, arc_exec);
                    lv_anim_set_values(&a, lv_arc_get_value(b->o), pct);
                    lv_anim_set_duration(&a, 600);
                    lv_anim_start(&a);
                } else {
                    lv_arc_set_value(b->o, pct);
                }
            } else {
                lv_obj_set_width(b->o, lv_obj_get_style_width(lv_obj_get_parent(b->o), LV_PART_MAIN) * pct / 100);
            }
            b->num = pct;
            continue;
        }
        char t[128];
        live_text(b, t, sizeof t);
        if (b->kind == B_PCTD && strcmp(t, b->cache) != 0) { snprintf(b->cache, sizeof b->cache, "%s", t); lv_label_set_text(b->o, t); v_pct_place(b->o, (int)strlen(t)); continue; }
        if (strcmp(t, b->cache) != 0) {
            snprintf(b->cache, sizeof b->cache, "%s", t);
            lv_label_set_text(b->o, t);
        }
    }
}

/* ---------- small helpers for screens ---------- */

static lv_color_t glow_for_mode(void) {
    switch (G.v.mode) {
    case PADDY_MODE_PAUSED: case PADDY_MODE_LOWFIL: return P.warn;
    case PADDY_MODE_RUNOUT: case PADDY_MODE_FAILED: return P.err;
    case PADDY_MODE_DONE: return P.ok;
    default: return P.acc;
    }
}

/* Pro and Playful: no status wash behind the screens (the state color is the title and the dot only; an old saved "Glow by status" is ignored). Detailed keeps the wash. */
/* a full-page wash of a state color (offline, pairing): only the Detailed theme has one; Pro and Playful keep their page color so Pro stays neutral */
static lv_color_t page_wash(lv_color_t tone, int amt) { return paddy_look_is_detailed(s_look) ? lv_color_mix(tone, P.bg, (uint8_t)amt) : P.bg; }
static lv_color_t tint_color(void) {
    if (!paddy_look_is_detailed(s_look) || !G.pf.tint) return P.bg; /* Pro and Playful never have the wash; Detailed does when Glow by status is on */
    return lv_color_mix(glow_for_mode(), P.bg, paddy_look_is_dark(s_look) ? 26 : 22);
}

static bool online_ok(void) { return G.show == PADDY_SHOW_NORMAL; }

static void status_dot(lv_obj_t *p, int x, int y, int fs) {
    dot(p, x, y + (fs > 30 ? 8 : 6), 18, online_ok() ? P.ok : P.err);
    lab(p, online_ok() ? "Online" : "Offline", fs, P.text, x + 32, y, 0, LV_TEXT_ALIGN_LEFT);
}

static void view_tag(lv_obj_t *p, int x, int y, int w) {
    lv_obj_t *t = box(p, x, y, w, 46, P.warnbg, LV_RADIUS_CIRCLE);
    lab(t, "View only", 26, P.warn, 0, 8, w, LV_TEXT_ALIGN_CENTER);
}

/* The ? button: opens the help lesson for the screen in front (paddy_help.c). */
static void help_btn(lv_obj_t *p, int x, int y) {
    lv_obj_t *b = btn(p, x, y, 88, 88, "?", 46, K_ICON, A_HELP, 0, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(b, 0), acct(), 0);
}

/* The printer's own state in a colored dot: Ready green, Busy orange, Paused amber, Failed or Offline red. */
/* Overall health in one number: 0 all good (Wi-Fi, server and printer link), 1 something is degraded or reconnecting, 2 no Wi-Fi or no server. */
static int net_health(void) {
    if (G.show == PADDY_SHOW_NO_WIFI || G.show == PADDY_SHOW_SERVER_OFFLINE || !G.wifi_up) return 2;
    if (G.down_pending || G.pr_pending || G.link != PADDY_LINK_LIVE || !G.have_state || !G.st.online) return 1;
    if (G.show != PADDY_SHOW_NORMAL) return 1;
    return 0;
}
static const char *net_health_words(void) {
    switch (net_health()) {
    case 0: return "Everything is connected";
    case 1: return G.down_pending ? "Reconnecting to the server" : G.link == PADDY_LINK_401 ? "This screen needs to sign in" : "The printer is not answering";
    default: return G.show == PADDY_SHOW_NO_WIFI || !G.wifi_up ? "No Wi-Fi" : "Cannot reach the server";
    }
}
/* The Wi-Fi icon: four bars for the signal, in the color of the overall health (green, amber or red). */
static int wifi_bars(void) {
    if (!G.net.ssid[0]) return 3; /* this screen has not measured it yet */
    return G.net.rssi >= -55 ? 4 : G.net.rssi >= -67 ? 3 : G.net.rssi >= -78 ? 2 : 1;
}
static void wifi_icon(lv_obj_t *p, int x, int y) {
    int h = net_health(), bars = wifi_bars();
    lv_color_t on = h == 0 ? P.ok : h == 1 ? P.warn : P.err, off = lv_color_mix(P.dim, P.bg, 80);
    for (int i = 0; i < 4; i++) box(p, x + i * 14, y + 40 - (14 + i * 8), 9, 14 + i * 8, i < bars ? on : off, 3); /* about 40 px tall */
}

static lv_color_t parse_color(const char *s);
static bool ext_shown(void); /* paddy_features.inc */
#define FS_COL 32 /* one spool: its dot (18 px) and the 14 px gap */

/* A small row of round spools in their real colors (the AMS slots, and the external one when it holds something), the one in use
 * ringed in the accent color, an empty or nearly empty one dim with a red mark, the amount under it when it is known.
 * It sits left of the light, ends at right_x, and one tap opens Filaments. */
static int fil_strip_count(void) {
    int n = G.st.tray_count < 4 ? G.st.tray_count : 4;
    return n + (ext_shown() ? 1 : 0);
}
static const paddy_pinfo_t *pinfo_get(void); /* paddy_features.inc */
static void fil_strip(lv_obj_t *p, int right_x, int y, int h) {
    int n = fil_strip_count();
    if (n <= 0 || !G.have_state) return;
    int w = n * FS_COL + 14, x = right_x - w;
    bool used[4] = {false, false, false, false}, used_known = false;
    if (G.v.mode == PADDY_MODE_PRINTING || G.v.mode == PADDY_MODE_PAUSED || G.v.mode == PADDY_MODE_HEATING) { /* which spools this print uses, from the plate's filament list */
        static const paddy_pinfo_t none;
        const paddy_pinfo_t *pq = pinfo_get();
        if (!pq->job[0] || strcmp(pq->job, G.st.job)) pq = &none;
        paddy_fil_used(pq, &G.st, used, &used_known);
    }
    lv_obj_t *b = btn(p, x, y, w, h, NULL, 0, K_ICON, A_GO, S_FILAMENTS, 0);
    for (int i = 0; i < n; i++) {
        const paddy_tray_t *t = i < G.st.tray_count && i < 4 ? &G.st.trays[i] : &G.st.ext;
        bool empty = !t->type[0] || !strcmp(t->type, "Empty");
        bool low = !empty && t->remain >= 0 && t->remain <= 12;
        int cx = 7 + i * FS_COL + 9 + 7; /* 14 px padding at the ends, 18 px dots, 14 px gaps */
        lv_obj_t *d = box(b, cx - 9, (h - 18) / 2, 18, 18, empty ? P.card2 : parse_color(t->color), LV_RADIUS_CIRCLE);
        lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_border_width(d, t->active ? 2 : 1, 0);
        lv_obj_set_style_border_color(d, t->active ? P.acc : P.line, 0);
        if (empty || low) lv_obj_set_style_bg_opa(d, LV_OPA_40, 0);
        (void)used_known; (void)used; /* the polished header shows every spool the same: no ring, no dimming */
        if (low) {
            lv_obj_t *m = box(b, cx + 6, 8, 10, 10, P.err, LV_RADIUS_CIRCLE);
            lv_obj_remove_flag(m, LV_OBJ_FLAG_CLICKABLE);
        }
    }
}

/* ---------- print screen v21: pulses, the AI icon ---------- */

static lv_color_t pc_base, pc_hi; /* the alert card's two colors the fill pulses between */
static void pc_fill_exec(void *o, int32_t v) {
    lv_color_t c = lv_color_mix(pc_hi, pc_base, (uint8_t)v);
    lv_obj_set_style_bg_color((lv_obj_t *)o, c, 0);
    lv_obj_set_style_border_color((lv_obj_t *)o, lv_color_mix(pc_hi, pc_base, (uint8_t)(v > 120 ? 255 : v * 2)), 0);
}
static void pc_opa_exec(void *o, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)o, (lv_opa_t)v, 0); }
/* a slow back and forth between two values, for as long as the object lives; nothing when Animations is off */
static void anim_loop(lv_obj_t *o, lv_anim_exec_xcb_t cb, int from, int to, int ms, int delay) {
    if (!G.pf.anim) return;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_exec_cb(&a, cb);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, ms / 2);
    lv_anim_set_reverse_duration(&a, ms / 2);
    lv_anim_set_delay(&a, delay);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

/* The AI Watch status as a round icon before the spools: a green eye while it watches (pulsing while it looks), an orange eye with a mark
 * pulsing slowly for a possible problem, a red triangle pulsing faster for a failing print, a gray crossed eye when the AI cannot be reached.
 * Nothing at all while AI Watch is off. A tap opens what it last saw. */
static void ai_icon(lv_obj_t *p, int x, int y, int d, paddy_ai_t st) {
    if (st == PADDY_AI_HIDDEN) return;
    lv_obj_t *b = btn(p, x, y, d, d, NULL, 0, K_ICON, A_AI, 0, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_color_t tone = st == PADDY_AI_POSSIBLE ? P.warn : st == PADDY_AI_FAILING ? P.err : st == PADDY_AI_UNREACHABLE ? P.dim : P.ok;
    if (st == PADDY_AI_WATCHING || st == PADDY_AI_CHECKING) { /* calm: a green ring dot in a dark green square */
        lv_obj_set_style_bg_color(b, lv_color_mix(tone, P.card, 40), 0);
        lv_obj_set_style_border_width(b, 2, 0);
        lv_obj_set_style_border_color(b, lv_color_mix(tone, P.card, 120), 0);
        lv_obj_t *rg = box(b, (d - 26) / 2 - 2, (d - 26) / 2 - 2, 26, 26, tone, LV_RADIUS_CIRCLE);
        lv_obj_set_style_bg_opa(rg, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(rg, 3, 0);
        lv_obj_set_style_border_color(rg, tone, 0);
        lv_obj_remove_flag(rg, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *dt = dot(b, (d - 12) / 2 - 2, (d - 12) / 2 - 2, 12, tone);
        lv_obj_remove_flag(dt, LV_OBJ_FLAG_CLICKABLE);
        if (st == PADDY_AI_CHECKING) anim_loop(dt, pc_opa_exec, 90, 255, 1200, 0);
        return;
    }
    const char *sym = st == PADDY_AI_FAILING ? LV_SYMBOL_WARNING : st == PADDY_AI_UNREACHABLE ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN;
    lv_obj_t *g = lab(b, sym, 22, tone, 0, (d - 26) / 2 - 2, d, LV_TEXT_ALIGN_CENTER);
    if (st == PADDY_AI_POSSIBLE) { /* the eye with an exclamation mark */
        lv_obj_t *m = box(b, d - 26, 8, 20, 20, P.warn, LV_RADIUS_CIRCLE);
        lab(m, "!", 18, hx(0x241800), 0, -1, 20, LV_TEXT_ALIGN_CENTER);
    }
    if (st == PADDY_AI_CHECKING) anim_loop(g, pc_opa_exec, 90, 255, 1200, 0);
    else if (st == PADDY_AI_POSSIBLE) anim_loop(g, pc_opa_exec, 90, 255, 2400, 0);
    else if (st == PADDY_AI_FAILING) anim_loop(g, pc_opa_exec, 70, 255, 900, 0);
}

/* Where the small chips left of the icons (View only, Door open, Update ready, notices) start: just after the printer's name, so the AI and Health
 * icons (which sit before the spools) never run into them. */

/* where the page dots go: the middle of the header, or just left of the AI eye when the spools push it past the middle */

static void sun_btn(lv_obj_t *p, int x, int y, int d) {
    /* the light button: a sun (a ring and eight rays); amber with an amber outline while the light is on */
    bool on = G.st.light;
    const bool dk = paddy_look_is_dark(s_look);
    lv_obj_t *o = btn(p, x, y, d, d, NULL, 0, K_ICON, A_LIGHT, 0, 0);
    lv_obj_set_style_radius(o, 10, 0);
    lv_obj_set_style_bg_color(o, on ? (dk ? hx(0x2c2514) : hx(0xfff1cc)) : dk ? hx(0x1b2430) : hx(0xf2f5fa), 0);
    lv_obj_set_style_border_width(o, 2, 0);
    lv_obj_set_style_border_color(o, on ? (dk ? hx(0x80601d) : hx(0xe0a92a)) : dk ? hx(0x394353) : hx(0xd5dce9), 0);
    const lv_color_t c = on ? (dk ? hx(0xffd061) : hx(0xb36b00)) : dk ? hx(0xcfd8e5) : hx(0x33405a);
    lv_obj_t *rg = box(o, d / 2 - 8 - 2, d / 2 - 8 - 2, 16, 16, c, LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_opa(rg, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(rg, 2, 0);
    lv_obj_set_style_border_color(rg, c, 0);
    lv_obj_remove_flag(rg, LV_OBJ_FLAG_CLICKABLE);
    for (int k = 0; k < 8; k++) {
        lv_obj_t *h = holder(o, d / 2 - 14 - 2, d / 2 - 14 - 2, 28, 28);
        lv_obj_remove_flag(h, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_transform_pivot_x(h, 14, 0);
        lv_obj_set_style_transform_pivot_y(h, 14, 0);
        lv_obj_set_style_transform_rotation(h, k * 450, 0);
        lv_obj_t *r_ = box(h, 13, 0, 2, 5, c, 1);
        lv_obj_remove_flag(r_, LV_OBJ_FLAG_CLICKABLE);
    }
    if (G.view) disable(o);
}

static void top_home(lv_obj_t *p) {
    /* A fixed row. Left: the Wi-Fi icon (about 40 px tall) and the printer's name (30 px semibold). Right: the AI square, the spools, the light and the gear, each
     * a 60 x 60 touch target with a 10 px radius and 14 px gaps (Jesse's call: bigger than the HTML target). The dots of the spool pill are 18 px. */
    paddy_pcard_t pc;
    paddy_printcard(&G.st, &G.v, now_s(), &pc);
    const int BTN = 60, GAP = 14, TOP = 8;
    const int gx = 1240 - BTN;                       /* the gear */
    const int sx = gx - GAP - BTN;                   /* the light */
    const int nfs = G.have_state ? fil_strip_count() : 0;
    const int strip_w = nfs > 0 ? nfs * FS_COL + 14 : 0;
    const int strip_r = sx - GAP;                    /* the spools end here */
    const int ax = (nfs > 0 ? strip_r - strip_w - GAP : strip_r) - BTN; /* the AI square sits left of them */
    const int name_x = PADX + 62;
    int name_w = 420;
    lv_obj_t *wt = btn(p, PADX - 12, TOP, 76, 60, NULL, 0, K_ICON, A_GO, S_WIFI, 0); /* the Wi-Fi icon: the connection screen */
    lv_obj_set_style_bg_opa(wt, LV_OPA_TRANSP, 0);
    if (G.st.name[0]) {
        lv_obj_t *nt = btn(p, name_x, TOP, name_w, 60, NULL, 0, K_ICON, A_GO, S_PRINTERS, 0); /* the printer's name: the printer picker */
        lv_obj_set_style_bg_opa(nt, LV_OPA_TRANSP, 0);
    }
    wifi_icon(p, PADX + 2, 17); /* bars: the signal; color: Wi-Fi, server and printer link together */
    if (G.st.name[0]) {
        lv_obj_t *nl = lab(p, G.st.name, 30, P.text, name_x + 8, 20, name_w - 8, LV_TEXT_ALIGN_LEFT);
        lv_obj_set_style_text_font(nl, FB(30), 0);
        lv_label_set_long_mode(nl, LV_LABEL_LONG_MODE_DOTS);
    }
    if (G.view) { /* a signed-in view-only screen says so, after the name when there is room */
        lv_point_t nz = {0, 0};
        if (G.st.name[0]) lv_text_get_size(&nz, G.st.name, FB(30), 0, 0, 460, LV_TEXT_FLAG_NONE);
        if (name_x + 8 + nz.x + 16 + 140 <= ax - 8) view_tag(p, name_x + 8 + nz.x + 16, 22, 140);
    }
    lv_obj_t *gear = btn(p, gx, TOP, BTN, BTN, LV_SYMBOL_SETTINGS, 30, K_ICON, A_GO, S_SETTINGS, 0);
    lv_obj_set_style_radius(gear, 10, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(gear, 0), paddy_look_is_dark(s_look) ? hx(0xcfd8e5) : hx(0x33405a), 0);
    sun_btn(p, sx, TOP, BTN);
    {   /* the one square: AI Watch and Health together; amber when a Health row needs a look, red when one needs fixing */
        bool hbad = G.st.health[0] && strcmp(G.st.health, "ok");
        paddy_ai_t st = pc.ai;
        if (hbad && (st == PADDY_AI_HIDDEN || st == PADDY_AI_WATCHING || st == PADDY_AI_CHECKING)) st = !strcmp(G.st.health, "bad") ? PADDY_AI_FAILING : PADDY_AI_POSSIBLE;
        ai_icon(p, ax, TOP, BTN, st);
    }
    fil_strip(p, strip_r, TOP, BTN);
}

static int s_tag_x; /* a screen with its own button at the right moves the View only tag over (0: the usual place) */

static void v7_page_head_fwd(lv_obj_t *p, const char *title);
static void top_sub(lv_obj_t *p, const char *title, bool show_online) {
    if (s_pw != 1192) { v7_page_head_fwd(p, title); return; } /* inside the v7 shell: the round back button, the title and the ? */
    btn(p, PADX, 24, 88, 88, LV_SYMBOL_LEFT, 34, K_ICON, A_BACK, 0, 0);
    lab(p, title, 46, P.text, PADX + 88 + 24, 24 + 20, 700, LV_TEXT_ALIGN_LEFT);
    help_btn(p, 1148, 24);
    if (G.view) view_tag(p, s_tag_x ? s_tag_x : show_online ? 1236 - 150 - 190 - 112 : 1236 - 170 - 112, 24 + 21, 170);
    if (show_online) status_dot(p, 1236 - 150 - 112, 24 + 28, 30);
}


static lv_obj_t *card(lv_obj_t *p, int x, int y, int w, int h) { lv_obj_t *c = box(p, x, y, w, h, P.card, paddy_look_is_playful(s_look) ? 32 : 28); play_skin(c); return c; }



/* The mascot, drawn from its const picture in flash (no decoding, no RAM copy). cx is the middle of the picture.
 * hop: a small hello bounce once every few seconds. It is one lv_anim with a long pause, so nothing runs between hops. */
static void hop_exec(void *o, int32_t v) { lv_obj_set_style_translate_y((lv_obj_t *)o, -v, 0); }

static lv_obj_t *mascot_img(lv_obj_t *p, const lv_image_dsc_t *d, int cx, int y, bool hop) {
    lv_obj_t *im = lv_image_create(p);
    lv_image_set_src(im, d);
    lv_obj_remove_flag(im, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(im, cx - (int)d->header.w / 2, y);
    if (hop && G.pf.anim) {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, im);
        lv_anim_set_exec_cb(&a, hop_exec);
        lv_anim_set_values(&a, 0, 22);
        lv_anim_set_duration(&a, 280);
        lv_anim_set_reverse_duration(&a, 360);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_set_repeat_delay(&a, 2400);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);
    }
    return im;
}

/* The printer drawing used on the idle, done and offline screens. */
static void printer_art(lv_obj_t *p, int x, int y, int s) {
    lv_obj_t *a = holder(p, x, y, s, s);
    int u = s / 10;
    lv_obj_t *body = box(a, u, u, 8 * u, 8 * u, P.card2, u);
    lv_obj_set_style_border_width(body, 3, 0);
    lv_obj_set_style_border_color(body, P.line, 0);
    box(a, 2 * u, 2 * u, 6 * u, 5 * u, hx(0x15171a), u / 2);
    box(a, 3 * u, 3 * u, 4 * u, u / 3 + 2, hx(0x43474e), 3);
    box(a, 4 * u + u / 2, 3 * u + u / 3, u, u, hx(0x575b63), 4);
    box(a, 2 * u, 7 * u - u / 4, 6 * u, u / 4, hx(0x8b9097), 2);
    lv_obj_t *tray = box(a, 3 * u, 0, 4 * u, u, P.card, u / 3);
    lv_obj_set_style_border_width(tray, 2, 0);
    lv_obj_set_style_border_color(tray, P.line, 0);
}

/* ---------- mascot poses ---------- */

/* Pose pictures (brand/poses) are not in the firmware: the server sends each as PADDY_POSE_PX square RGB565A8 data
 * (GET /api/mascot/<state>, see TAB5.md) and pose.c keeps it in PSRAM for the session. A screen asks with pose_get, which
 * answers NULL until the picture is there (or when the server has none), and draws the built-in mascot meanwhile. One request
 * is in flight at a time; the ones every screen may need (offline, connecting, sleeping, updating) are fetched in the
 * background once the server answers, so they are already here when the server is not. */
enum { POSE_READY, POSE_FINISHED, POSE_FAILED, POSE_OFFLINE, POSE_CONNECTING, POSE_UPDATING, POSE_CAMERA, POSE_FILAMENTS, POSE_SLEEPING, POSE_EMPTY, POSE_N };
static const char *const POSE_NAME[POSE_N] = {"ready", "finished", "failed", "offline", "connecting", "updating", "camera", "filaments", "sleeping", "empty-library"};
static const int POSE_EARLY[] = {POSE_OFFLINE, POSE_CONNECTING, POSE_SLEEPING, POSE_UPDATING};
#define POSE_RETRY_MS 30000
static struct { const lv_image_dsc_t *dsc; bool want, gone; uint32_t retry; } PO[POSE_N];
static int pose_busy = -1;
static uint32_t pose_busy_ms;

static bool pose_due(int i) { return !PO[i].dsc && !PO[i].gone && (int32_t)(lv_tick_get() - PO[i].retry) >= 0; }

static void pose_pump(void) {
    if (!G.cb.post || !G.have_state) return; /* the server has not answered yet: nothing to ask */
    uint32_t now = lv_tick_get();
    if (pose_busy >= 0) {
        if ((uint32_t)(now - pose_busy_ms) < 30000) return;
        pose_busy = -1; /* the network task never answered: ask again */
    }
    int pick = -1;
    for (int i = 0; i < POSE_N && pick < 0; i++)
        if (PO[i].want && pose_due(i)) pick = i;
    for (unsigned k = 0; k < sizeof POSE_EARLY / sizeof POSE_EARLY[0] && pick < 0; k++)
        if (pose_due(POSE_EARLY[k])) pick = POSE_EARLY[k];
    if (pick < 0) return;
    pose_busy = pick;
    pose_busy_ms = now;
    G.cb.post(PADDY_NET_POSE, POSE_NAME[pick], G.cb.user);
}

static const lv_image_dsc_t *pose_get(int i) {
    PO[i].want = true;
    if (!PO[i].dsc) pose_pump();
    return PO[i].dsc;
}

static void pose_apply_extra(int i); /* the saver and the update page take a pose that arrives while they exist */

static uint32_t pose_bits(void) {
    uint32_t b = 0;
    for (int i = 0; i < POSE_N; i++) b |= (uint32_t)(PO[i].dsc != NULL) << i;
    return b;
}

static void bob_exec(void *o, int32_t v) { lv_obj_set_style_translate_y((lv_obj_t *)o, -v, 0); }

/* A pose at (x, y), sz pixels square (the picture is PADDY_POSE_PX; smaller is scaled). bob: a slow float up and down while
 * Animations are on; it is one long animation, so the screen stays still when they are off. */
static lv_obj_t *pose_img(lv_obj_t *p, const lv_image_dsc_t *d, int x, int y, int sz, bool bob) {
    lv_obj_t *im = lv_image_create(p);
    lv_image_set_src(im, d);
    lv_obj_remove_flag(im, LV_OBJ_FLAG_CLICKABLE);
    if (sz != PADDY_POSE_PX) {
        lv_image_set_pivot(im, 0, 0);
        lv_image_set_scale(im, (uint32_t)(sz * 256 / PADDY_POSE_PX));
    }
    lv_obj_set_pos(im, x, y);
    if (bob && G.pf.anim) {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, im);
        lv_anim_set_exec_cb(&a, bob_exec);
        lv_anim_set_values(&a, 0, 10);
        lv_anim_set_duration(&a, 1800);
        lv_anim_set_reverse_duration(&a, 1800);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);
    }
    return im;
}

void paddy_ui_set_pose(const char *state, const lv_image_dsc_t *img, int status) {
    int i = -1;
    for (int k = 0; k < POSE_N; k++)
        if (state && !strcmp(state, POSE_NAME[k])) i = k;
    if (i >= 0 && pose_busy == i) pose_busy = -1;
    if (i < 0) { pose_pump(); return; }
    if (img) {
        PO[i].dsc = img;
        pose_apply_extra(i);
        G.rev++;
        render(false);
    } else if (status == 404) {
        PO[i].gone = true; /* this server has none: the built-in mascot stays */
    } else {
        PO[i].retry = lv_tick_get() + POSE_RETRY_MS;
    }
    pose_pump();
}

/* ---------- plate pictures ---------- */

/* The slicer's picture of what is on the plate (the model in its filament colors). The server converts it to a small JPEG;
 * the net task decodes it into a slot. Asking again for the same file and plate answers from the slot. */
static struct { char name[96]; int plate; const lv_image_dsc_t *dsc; bool failed; uint32_t asked; } TH[PADDY_THUMB_SLOTS]; /* failed: the fetch ended with no picture; asked: when it was requested */
static int th_next;

/* 0 = no job or not asked yet, 1 = loading, 2 = ready, 3 = none (the fetch ended without a picture, or 8 s passed) */
static int thumb_state(const char *name, int plate) {
    if (!name || !name[0]) return 0;
    if (plate < 1) plate = 1;
    for (int i = 0; i < PADDY_THUMB_SLOTS; i++)
        if (TH[i].name[0] && TH[i].plate == plate && !strcmp(TH[i].name, name)) {
            if (TH[i].dsc) return 2;
            if (TH[i].failed || lv_tick_elaps(TH[i].asked) > 8000) return 3;
            return 1;
        }
    return 0;
}
static const lv_image_dsc_t *thumb_get(const char *name, int plate) {
    if (!name || !name[0]) return NULL;
    if (plate < 1) plate = 1;
    for (int i = 0; i < PADDY_THUMB_SLOTS; i++)
        if (TH[i].name[0] && TH[i].plate == plate && !strcmp(TH[i].name, name)) return TH[i].dsc; /* NULL while it loads or if there is none */
    if (!G.cb.post) return NULL;
    int s = th_next++ % PADDY_THUMB_SLOTS;
    snprintf(TH[s].name, sizeof TH[s].name, "%s", name);
    TH[s].plate = plate;
    TH[s].dsc = NULL;
    TH[s].failed = false;
    TH[s].asked = lv_tick_get();
    char b[200];
    snprintf(b, sizeof b, "%d\n%d\n%s", s, plate, name);
    G.cb.post(PADDY_NET_THUMB, b, G.cb.user);
    return NULL;
}

/* ---------- camera pictures ---------- */

static void place_img(lv_obj_t *img, const lv_image_dsc_t *dsc, int bw, int bh, bool cover) {
    if (!dsc) return;
    int w = (int)dsc->header.w, h = (int)dsc->header.h;
    if (w <= 0 || h <= 0) return;
    int sx = bw * 256 / w, sy = bh * 256 / h;
    int sc = cover ? (sx > sy ? sx : sy) : (sx < sy ? sx : sy);
    lv_image_set_src(img, dsc);
    lv_image_set_pivot(img, 0, 0);
    lv_image_set_scale(img, sc);
    lv_image_set_antialias(img, false);
    lv_obj_set_pos(img, (bw - w * sc / 256) / 2, (bh - h * sc / 256) / 2);
}

static void place_cam(lv_obj_t *img, int bw, int bh, bool cover) { place_img(img, G.cam, bw, bh, cover); }

/* No frame yet: a spinner and "Connecting" while the stream warms up or comes back; "Camera not available" only after it
 * has had CAM_WARM_MS and still nothing arrived. */
#define CAM_WARM_MS 20000
static bool cam_warming(void) { return G.want_cam && !G.cam_gaveup; }
static void cam_wait(lv_obj_t *c, int w, int h, int fs) {
    if (cam_warming()) {
        int sz = fs > 30 ? 72 : 52;
        lv_obj_t *sp = lv_spinner_create(c);
        lv_obj_remove_flag(sp, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(sp, sz, sz);
        lv_obj_set_pos(sp, (w - sz) / 2, h / 2 - sz - 6);
        lv_spinner_set_anim_params(sp, 1000, 90);
        lv_obj_set_style_arc_width(sp, 6, LV_PART_MAIN);
        lv_obj_set_style_arc_width(sp, 6, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(sp, P.line, LV_PART_MAIN);
        lv_obj_set_style_arc_color(sp, P.acc, LV_PART_INDICATOR);
        lab(c, "Connecting", fs, hx(0x8d939c), 0, h / 2 + 12, w, LV_TEXT_ALIGN_CENTER);
    } else {
        const lv_image_dsc_t *cp = h >= 700 ? pose_get(POSE_CAMERA) : NULL; /* only on the full camera screen, where there is room */
        if (cp) pose_img(c, cp, w / 2 - 112, h / 2 - 20 - 224 - 12, 224, true);
        lab(c, "Camera not available", fs, P.dim, 0, h / 2 - 20, w, LV_TEXT_ALIGN_CENTER);
    }
}

static lv_obj_t *cam_box(lv_obj_t *p, int x, int y, int w, int h, int radius, lv_obj_t **slot) {
    lv_obj_t *c = box(p, x, y, w, h, hx(0x15171a), radius);
    lv_obj_set_style_clip_corner(c, true, 0);
    if (G.cam) {
        lv_obj_t *img = lv_image_create(c);
        lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
        place_cam(img, w, h, true);
        *slot = img;
    } else {
        cam_wait(c, w, h, 28);
        *slot = NULL;
    }
    return c;
}

/* ---------- screens ---------- */

/* Temperature icons, drawn from shapes in a 48 px square: a nozzle, a heated bed and a chamber box. The tint says cold,
 * heating or at target (the same tokens as the web app). */
/* The heat ramp, defined once: cold is neutral gray; heating toward the target is orange; at the target it stays orange (a check dot says it is ready);
 * cooling down from hot is blue until it is safe to touch, then neutral. Arrows and words repeat what the color says. */
static lv_color_t temp_color(int now, int target) {
    switch (paddy_temp_state(now, target)) {
    case PADDY_TEMP_HEATING: return P.heat;
    case PADDY_TEMP_AT: return P.heat;
    case PADDY_TEMP_HOT: return P.cool;
    default: return P.dim;
    }
}

/* the up or down arrow beside a temperature while it heats or cools */
static void temp_arrow(lv_obj_t *p, int x, int y, int now, int target) {
    int a = paddy_temp_arrow(now, target);
    if (a) lab(p, a > 0 ? LV_SYMBOL_UP : LV_SYMBOL_DOWN, 34, temp_color(now, target), x, y, 0, LV_TEXT_ALIGN_LEFT);
}

static void temp_icon(lv_obj_t *p, int x, int y, int kind, int now, int target) {
    lv_color_t c = temp_color(now, target);
    if (kind == 0) { /* nozzle: a stepped funnel with a tip */
        box(p, x + 6, y + 4, 36, 12, c, 4);
        box(p, x + 12, y + 16, 24, 10, c, 3);
        box(p, x + 18, y + 26, 12, 10, c, 3);
        box(p, x + 22, y + 36, 4, 9, c, 2);
    } else if (kind == 1) { /* heated bed: heat rising off a plate */
        box(p, x + 2, y + 36, 44, 8, c, 4);
        box(p, x + 9, y + 6, 6, 24, c, 3);
        box(p, x + 21, y + 10, 6, 20, c, 3);
        box(p, x + 33, y + 6, 6, 24, c, 3);
    } else { /* chamber: a box with heat inside */
        lv_obj_t *b = box(p, x + 3, y + 3, 42, 42, c, 10);
        lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(b, 4, 0);
        lv_obj_set_style_border_color(b, c, 0);
        box(p, x + 13, y + 14, 5, 20, c, 3);
        box(p, x + 22, y + 18, 5, 16, c, 3);
        box(p, x + 31, y + 14, 5, 20, c, 3);
    }
    /* at target: a green dot on the picture. Heating: a red glow on the nozzle tip (the heat on the bed's plate). */
    paddy_temp_state_t ts = paddy_temp_state(now, target);
    if (ts == PADDY_TEMP_AT) {
        dot(p, x + 34, y - 4, 16, P.ok);
    } else if (ts == PADDY_TEMP_HEATING) {
        int gx = kind == 0 ? x + 18 : kind == 1 ? x + 14 : x + 16, gy = kind == 0 ? y + 38 : y + 34;
        lv_obj_t *g = dot(p, gx, gy, 14, P.err);
        lv_obj_set_style_shadow_width(g, 22, 0);
        lv_obj_set_style_shadow_spread(g, 4, 0);
        lv_obj_set_style_shadow_color(g, P.err, 0);
        lv_obj_set_style_shadow_opa(g, LV_OPA_70, 0);
    }
}

/* one tile: the icon and the number. The name is not drawn; it is only for people who use a screen reader on the web. */

/* a small pill on the printer picture: the live number in its heat color, with the arrow while it heats or cools */
static void art_pill(lv_obj_t *p, int x, int y, int bkind, int now, int target) {
    lv_obj_t *b = box(p, x, y, 138, 46, P.card, LV_RADIUS_CIRCLE); /* room for "215" degree sign "C" and the arrow */
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, P.line, 0);
    bound(lab(b, "0", 28, temp_color(now, target), 12, 7, 96, LV_TEXT_ALIGN_LEFT), bkind, 0);
    int a = paddy_temp_arrow(now, target);
    if (a) lab(b, a > 0 ? LV_SYMBOL_UP : LV_SYMBOL_DOWN, 28, temp_color(now, target), 108, 7, 0, LV_TEXT_ALIGN_LEFT);
}

static void pulse_exec(void *o, int32_t v) {
    lv_obj_t *ob = (lv_obj_t *)o;
    lv_obj_set_style_transform_pivot_x(ob, lv_obj_get_width(ob) / 2, 0);
    lv_obj_set_style_transform_pivot_y(ob, lv_obj_get_height(ob) / 2, 0);
    lv_obj_set_style_transform_scale(ob, 256 + v * 3 / 5, 0);
    lv_obj_set_style_border_opa((lv_obj_t *)o, (lv_opa_t)(150 - v * 150 / 100), 0);
}

#define F_AGAIN 200 /* sub-actions of A_F used by the front page; paddy_features.inc handles them */
#define F_CLEAR 201
static bool g_ring_prep; /* the ring shows the preparation step's progress and temperature, not the percent printed */
static void ring_sized(lv_obj_t *p, int x, int y, int d, lv_color_t c) { /* a thick arc on a light track, the percent huge inside */
    lv_obj_t *arc = lv_arc_create(p);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(arc, d, d);
    lv_obj_set_pos(arc, x, y);
    lv_arc_set_rotation(arc, 270);
    lv_arc_set_bg_angles(arc, 0, 360);
    lv_arc_set_range(arc, 0, 100);
    lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
    lv_obj_set_style_arc_width(arc, 30, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 30, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, P.card2, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, c, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(arc, 0, 0);
    if (g_ring_prep) {
        paddy_prep_t pr;
        paddy_prep(&G.v, &pr);
        lv_arc_set_value(arc, pr.pct);
        bound(arc, B_PARC, 0);
        G.bind[G.nbind - 1].num = pr.pct;
        bound(lab(p, "0", 64, P.text, x, y + (d - 76) / 2, d, LV_TEXT_ALIGN_CENTER), B_PTEMP, 0);
        return;
    }
    lv_arc_set_value(arc, G.st.percent);
    bound(arc, B_ARC, 0);
    G.bind[G.nbind - 1].num = G.st.percent;
    /* "100%" is wider than the hole in the ring at the usual size: a finished print shows it smaller so it stays inside */
    int fs = G.st.percent >= 100 ? 44 : 76, fh = G.st.percent >= 100 ? 54 : 90;
    bound(lab(p, "0%", fs, P.text, x, y + (d - fh) / 2, d, LV_TEXT_ALIGN_CENTER), B_PCT, 0);
}

void paddy_ui_set_thumb(const lv_image_dsc_t *img, int slot) {
    if (slot < 0 || slot >= PADDY_THUMB_SLOTS) return;
    TH[slot].dsc = img;
    TH[slot].failed = img == NULL; /* the fetch is over: a picture, or none for this file */
    G.built_sheet = false; /* an open details sheet shows the picture the moment it arrives (its key did not change, so it is rebuilt here) */
    G.rev++;
    render(false);
}


static void fil_chip(lv_obj_t *p, int x, int y, int h, int maxw); /* paddy_features.inc */
static bool fil_alarm(void);   /* the filament is low or will not last the print */
static bool skip_offered(void);
static bool ext_shown(void);  /* the external spool has something loaded or is in use */ /* the file has at least two objects still printing */

static const paddy_pinfo_t *pinfo_get(void); /* paddy_features.inc */
static bool tip_chip_model(paddy_tip_t *t);  /* print tips, paddy_features.inc */
static int tip_chip_draw(lv_obj_t *p, const paddy_tip_t *t, int x, int y, int h, int maxw, bool right);
static void fil_tip_buttons(lv_obj_t *r, int n, int cols, int w, int gap, int y);
/* The name to show for the print: the 3MF's own title, else the file name made readable (paddy_print_name). */
static const char *jname(void) {
    static char b[160];
    const paddy_pinfo_t *pi = pinfo_get();
    paddy_print_name(G.st.job, pi && pi->job[0] && !strcmp(pi->job, G.st.job) ? pi->title : NULL, b, sizeof b);
    return b;
}

/* Cuts a text to whole words so it fits max_lines at this size and width, and says "..." after a word, never in the middle of one. */

/* ---------- touch rules: one module (paddy_gesture.c) decides tap, swipe, scroll and hold ---------- */
static int home_pages(void);
static int v7_info_pages(void); /* paddy_v7ui.inc */
static void v_pct_place(lv_obj_t *dg, int digits);
static int home_pages(void);
static void render_async_cb(void *u) { (void)u; G.rev++; render(true); }
/* Every control asks this before it acts: a swipe, a scroll, a slow press or a second click inside 250 ms never fires one. */
static bool tap_ok(int id) {
    paddy_gest_t *g = &G.gest;
    if (G.gest_att) {
        uint32_t t = lv_tick_get();
        if (G.no_click) return false;
        if (g->st == 1 && (g->maxd >= PADDY_G_TAP_MOVE || t - g->t0 >= PADDY_G_TAP_MS)) { g->spoiled++; return false; }
        if (!paddy_gest_click_ok(g, t, id)) return false;
    }
    return true;
}
static void gest_sample(lv_indev_t *in, bool down) {
    lv_point_t p;
    lv_indev_get_point(in, &p);
    int ev = paddy_gest_feed(&G.gest, lv_tick_get(), p.x, p.y, down);
    if (ev & PADDY_GE_PRESS) G.no_click = false;
    if (ev & (PADDY_GE_UNPRESS | PADDY_GE_IGNORED | PADDY_GE_SCROLL)) {
        G.no_click = true;
        if (ev & PADDY_GE_UNPRESS) lv_indev_reset(in, NULL); /* the button under the finger lets go: no click will come */
    }
    if ((ev & (PADDY_GE_PAGE_LEFT | PADDY_GE_PAGE_RIGHT)) && G.sheet == SH_INFO) { /* the details sheet: swipe left for the next page, right for the one before (no wrap) */
        int n = v7_info_pages(), np = G.info_page + ((ev & PADDY_GE_PAGE_LEFT) ? 1 : -1);
        if (np >= 0 && np < n) { G.info_page = np; lv_async_call(render_async_cb, NULL); }
    } else if (ev & (PADDY_GE_PAGE_LEFT | PADDY_GE_PAGE_RIGHT)) {
        int x0 = G.gest.x0, y0 = G.gest.y0;
        if (G.pic_w && x0 >= G.pic_x && x0 < G.pic_x + G.pic_w && y0 >= G.pic_y && y0 < G.pic_y + G.pic_h) {
            int n = home_pages();
            G.home_page = (G.home_page % n + ((ev & PADDY_GE_PAGE_LEFT) ? 1 : n - 1)) % n; /* left: the next page, right: the one before; it wraps */
            lv_async_call(render_async_cb, NULL);
        }
    }
}
/* LVGL tells an indev about presses and releases but not about the samples in between, so a 20 ms timer reads those. */
static void gest_cb(lv_event_t *e) {
    lv_event_code_t c = lv_event_get_code(e);
    if (c == LV_EVENT_PRESSED) { gest_sample(lv_event_get_target(e), true); }
    else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) gest_sample(lv_event_get_target(e), false);
}
static void gest_poll(lv_timer_t *t) {
    lv_indev_t *in = lv_timer_get_user_data(t);
    if (!in) return;
    if (lv_indev_get_state(in) == LV_INDEV_STATE_PRESSED) gest_sample(in, true);
    else if (G.gest.st != 0) gest_sample(in, false); /* the release was lost (the pressed screen was rebuilt): let go now */
}
static void gest_attach(void) {
    static lv_indev_t *attached; /* the callback and timer are added once per input device; a second paddy_ui_init (the simulator) only resets the rules */
    if (G.gest_att) return;
    lv_indev_t *in = lv_indev_get_next(NULL);
    if (!in) return;
    paddy_gest_init(&G.gest, PADDY_W);
    paddy_hold_init(&G.hold);
    if (attached != in) {
        lv_indev_set_scroll_limit(in, PADDY_G_SWIPE_START);
        lv_indev_add_event_cb(in, gest_cb, LV_EVENT_ALL, NULL);
        lv_timer_create(gest_poll, 20, in);
        attached = in;
    }
    G.gest_att = true;
}
void paddy_ui_set_home_page(int page) { G.home_page = page; G.rev++; render(true); }
/* The log line for the boot and debug report: what the touch rules decided since start. */
void paddy_ui_touch_report(char *out, int n) { if (G.gest_att) paddy_gest_report(&G.gest, out, n); else snprintf(out, (size_t)n, "touch rules not attached"); }

/* The picture area of the front page: the print (the slicer's picture in the filament color; with none, the file name big on the color),
 * the camera, or the details. Swipe sideways to change; the dots show where you are; a tap opens the bigger view. */
/* The picture area has three pages on the finished and failed screens (the print, the camera, the details) and two while a print is on (the
 * temperature indicators, then the camera): the plate picture lives in the item card then. */
static int home_pages(void);
static void home_pic_cb(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && tap_ok(7777)) { /* a tap turns the page too: print, camera, details, print... */
        G.home_page = (G.home_page % home_pages() + 1) % home_pages();
        G.rev++;
        render(true);
    }
}

static void home_picture(lv_obj_t *r, int x, int y, int w, int h) {
    lv_obj_t *c;
    const bool two = home_pages() == 2;
    const int page = two && G.home_page > 1 ? 0 : G.home_page;
    if (page == 1) {
        c = cam_box(r, x, y, w, h, 28, &G.cam_prev);
    } else {
        c = box(r, x, y, w, h, P.card, 28);
        lv_obj_set_style_clip_corner(c, true, 0);
        if (two) { /* the printer box: the drawing on the left and a column of chips (Nozzle, Bed, Light) on the right; swipe for the camera */
            lv_obj_set_style_bg_color(c, hx(0x1d1f24), 0);
            lv_obj_set_style_radius(c, 24, 0);
            const int cwid = w * 44 / 100 - 8, cx0 = w - cwid - 12, chh = PADDY_G_MIN_TARGET_H;
            const int top = 14, bot = h - 36, gap = (bot - top - 3 * chh) / 2;
            bool heating[2], isHot[2];
            lv_color_t chip_bg[2], chip_fg[2], draw_col[2];
            for (int k = 0; k < 2; k++) {
                int now = k ? G.v.bed_now : G.v.nozzle_now, tg = k ? G.v.bed_target : G.v.nozzle_target;
                heating[k] = tg > 0 && now < tg - PADDY_HEAT_START;
                isHot[k] = !heating[k] && now > PADDY_HEAT_HOT_C;
                chip_bg[k] = heating[k] ? hx(0x4a3411) : isHot[k] ? hx(0x4a1f1d) : hx(0x173250);   /* pale text on a dark tint of its own color */
                chip_fg[k] = heating[k] ? hx(0xffc062) : isHot[k] ? hx(0xff8a80) : hx(0x7db8ff);
                draw_col[k] = heating[k] ? hx(0xf0a020) : isHot[k] ? hx(0xff5a4d) : hx(0x5aa9ff);
            }
            for (int k = 0; k < 2; k++) {
                int y0 = top + k * (chh + gap);
                lv_obj_t *ch = btn(c, cx0, y0, cwid, chh, NULL, 0, K_ICON, A_HEAT, 0, k);
                lv_obj_set_style_bg_color(ch, chip_bg[k], 0);
                lv_obj_set_style_radius(ch, 18, 0);
                bound(lab(ch, "", 30, chip_fg[k], 14, 10, cwid - 28, LV_TEXT_ALIGN_LEFT), k ? B_TILE_B : B_TILE_N, 0);
                lab(ch, heating[k] ? "HEATING" : isHot[k] ? "HOT" : "COOL", 17, chip_fg[k], cwid - 12 - 120, 22, 120, LV_TEXT_ALIGN_RIGHT);
                if (isHot[k]) anim_loop(ch, pc_opa_exec, 150, 255, 2000, k ? 350 : 0); /* hot chips breathe, the bed a little behind the nozzle */
            }
            {   /* Light: solid yellow when on, gray when off */
                int y0 = top + 2 * (chh + gap);
                lv_obj_t *lc = btn(c, cx0, y0, cwid, chh, NULL, 0, K_ICON, A_LIGHT, 0, 0);
                lv_obj_set_style_bg_color(lc, G.st.light ? hx(0xffd84d) : hx(0x3a3d45), 0);
                lv_obj_set_style_radius(lc, 18, 0);
                lab(lc, "Light", 30, G.st.light ? hx(0x2a2200) : hx(0xb4b8c2), 14, 10, cwid - 28, LV_TEXT_ALIGN_LEFT);
                lab(lc, G.st.light ? "ON" : "OFF", 17, G.st.light ? hx(0x2a2200) : hx(0xb4b8c2), cwid - 12 - 120, 22, 120, LV_TEXT_ALIGN_RIGHT);
            }
            {   /* the drawing, large: the chamber glows when the light is on; the nozzle and the bed take the colors of their chips */
                const int dw = cx0 - 22, dx = 12, dy = 10, dh = h - 40;
                lv_obj_t *body = box(c, dx, dy, dw, dh, hx(0x33363d), 16);
                lv_obj_set_style_border_width(body, 3, 0);
                lv_obj_set_style_border_color(body, hx(0x5a5e68), 0);
                lv_obj_t *win = box(c, dx + dw * 15 / 100, dy + dh * 20 / 100, dw * 70 / 100, dh * 68 / 100, G.st.light ? hx(0x939cac) : hx(0x15161a), 8);
                lv_obj_remove_flag(win, LV_OBJ_FLAG_CLICKABLE);
                box(c, dx + dw * 22 / 100, dy + dh * 78 / 100, dw * 56 / 100, dh * 6 / 100 + 2, draw_col[1], 3);              /* the bed */
                box(c, dx + dw * 44 / 100, dy + dh * 38 / 100, dw * 13 / 100 + 4, dh * 11 / 100 + 4, draw_col[0], 5);          /* the nozzle block */
            }
        } else if (G.home_page == 0) {
            const lv_image_dsc_t *pic = thumb_get(G.st.job, G.st.plate);
            if (pic) {
                lv_obj_t *hld = holder(c, 16, 16, w - 32, h - 56);
                lv_obj_t *img = lv_image_create(hld);
                lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
                place_img(img, pic, w - 32, h - 56, false);
            } else if ((G.v.mode == PADDY_MODE_DONE || G.v.mode == PADDY_MODE_FAILED) &&
                       pose_get(G.v.mode == PADDY_MODE_DONE ? POSE_FINISHED : POSE_FAILED)) { /* nothing to show of the print: the mascot says how it went */
                int sz = h - 56 < w - 32 ? h - 56 : w - 32;
                pose_img(c, pose_get(G.v.mode == PADDY_MODE_DONE ? POSE_FINISHED : POSE_FAILED), (w - sz) / 2, 12, sz, true);
            } else { /* no picture (yet) for this file: a quiet drawing of a model on a plate, never the file name (that is beside the ring) */
                int pw2 = 190, ph = 22, bx0 = (w - pw2) / 2, by0 = (h - 28) / 2 + 36;
                box(c, bx0, by0, pw2, ph, P.line, 11);                               /* the plate */
                box(c, bx0 + 36, by0 - 74, 118, 80, P.card2, 14);                      /* the model on it */
                box(c, bx0 + 62, by0 - 100, 66, 40, P.line, 12);
            }
        } else { /* the details: what the printer is doing right now */
            static const struct { const char *name; int arg; } rows[5] = {{"Nozzle", 9}, {"Bed", 10}, {"Speed", 6}, {"Fan", 7}, {"Layer", 2}};
            for (int i = 0; i < 5; i++) {
                lab(c, rows[i].name, 24, P.dim, 24, 18 + i * 50, 140, LV_TEXT_ALIGN_LEFT);
                bound(lab(c, "-", 28, P.text, 170, 16 + i * 50, w - 194, LV_TEXT_ALIGN_RIGHT), B_CELL, rows[i].arg);
            }
        }
    }
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    G.pic_x = x; G.pic_y = y; G.pic_w = w; G.pic_h = h;
    lv_obj_add_event_cb(c, home_pic_cb, LV_EVENT_CLICKED, NULL);
    if (page == 1) { /* the camera page: a corner button opens it full screen */
        lv_obj_t *ex = btn(c, w - 12 - 96, 12, 96, 56, "Full", 26, K_ICON, A_GO, S_CAMERA, 0);
        lv_obj_set_style_bg_opa(ex, LV_OPA_60, 0);
    }
    for (int i = 0; i < home_pages(); i++) { /* page dots */
        lv_obj_t *d = dot(c, w / 2 - 15 * home_pages() + i * 30 + 8, h - 24, 12, i == page ? P.acc : lv_color_mix(P.dim, P.card, 110));
        lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
    }
}

/* A button with a colored icon and a dark label, centered as one group (Stop: a red square), or a label with a chevron at the end (Details). */
static lv_obj_t *btn_icon_text(lv_obj_t *p, int x, int y, int w, int h, bool square, bool chevron, const char *text, int a, int v, int k) {
    lv_obj_t *o = btn(p, x, y, w, h, NULL, 0, K_NORM, a, v, k);
    lv_point_t sz;
    lv_text_get_size(&sz, text, F(36), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    int gw = (square ? 28 + 20 : 0) + sz.x, gx = (w - gw) / 2;
    if (square) box(o, gx, (h - 28) / 2, 28, 28, P.err, 6);
    lv_obj_t *l = lab(o, text, 36, P.text, gx + (square ? 48 : 0), (h - 42) / 2, 0, LV_TEXT_ALIGN_LEFT);
    (void)l;
    if (chevron) lab(o, LV_SYMBOL_RIGHT, 30, P.text, w - 64, (h - 36) / 2, 0, LV_TEXT_ALIGN_LEFT);
    return o;
}


/* The AI Watch chip: calm "Watching, looks fine" with the time of the last look, amber for "Check the print", red for "Looks like it is
 * failing", each with its one-line reason. Nothing when AI Watch is off or the printer is not printing. */
static void watch_chip_draw(lv_obj_t *p, int x, int y, int w, int h) {
    paddy_watch_chip_t wc;
    paddy_watch_chip(&G.st, G.v.mode, now_s(), &wc);
    if (!wc.shown) return;
    lv_color_t tone = wc.level == PADDY_WATCH_FAIL ? P.err : wc.level == PADDY_WATCH_WARN ? P.warn : P.ok;
    lv_obj_t *chip = box(p, x, y, w, h, lv_color_mix(tone, P.bg, wc.level == PADDY_WATCH_CALM ? 14 : 34), h / 2);
    lv_obj_set_style_border_width(chip, 2, 0);
    lv_obj_set_style_border_color(chip, wc.level == PADDY_WATCH_CALM ? P.line : tone, 0);
    if (wc.level == PADDY_WATCH_CALM) dot(chip, 14, (h - 14) / 2 - 2, 14, tone);
    else lab(chip, LV_SYMBOL_WARNING, 24, tone, 10, (h - 30) / 2 - 2, 34, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *l = bound(lab(chip, "", 24, P.text, 50, (h - 30) / 2 - 2, w - 62, LV_TEXT_ALIGN_LEFT), B_WATCH, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_add_flag(l, LV_OBJ_FLAG_USER_1); /* a long reason may end in dots on purpose */
}

static void shimmer_exec(void *o, int32_t v);
static int f_tip_open_id(void); /* paddy_features.inc */
/* The print screen (design/mockups/home-v21.html, drawn at 680 px and shown here at the real 1280 px, so every size is about x1.9): the top card
 * with the plate picture, the status word, the title and part, the time left with "Ready by" under it and the percent huge on the right, and a
 * progress bar; under it the instruction panel (two slots) and the printer box; then the buttons. A warning turns the card orange and an error
 * red, both pulsing, and the issue takes the place of the title and the part. */
static lv_color_t pc_text_on(paddy_pc_level_t lv) { return lv == PADDY_PC_OK ? P.text : hx(0xffffff); }
#define MX 38 /* the mock's 3 percent side margin */
static void build_print_top(lv_obj_t *r) {
    const bool heat = G.v.mode == PADDY_MODE_HEATING;
    paddy_pcard_t pc;
    paddy_printcard_u(&G.st, &G.v, now_s(), G.pf.units, &pc);
    static const paddy_pinfo_t none;
    const paddy_pinfo_t *pi = pinfo_get();
    if (!pi->job[0] || strcmp(pi->job, G.st.job)) pi = &none; /* what the server said about another print is not this print's */
    char ti[96], part[140], facts[120], mat[60];
    paddy_pinfo_card(pi, G.st.job[0] ? jname() : "Print", ti, sizeof ti, part, sizeof part, facts, sizeof facts, mat, sizeof mat);
    /* ---- the top card ---- */
    const int cy = 100, ch = 236, cw = 1280 - 2 * MX;
    lv_color_t base = pc.level == PADDY_PC_OK ? P.card : pc.level == PADDY_PC_WARN ? hx(0xe8830c) : hx(0xd62f2f);
    lv_obj_t *card_ = box(r, MX, cy, cw, ch, base, 24);
    lv_obj_set_style_clip_corner(card_, true, 0);
    lv_obj_set_style_border_width(card_, 3, 0);
    lv_obj_set_style_border_color(card_, pc.level == PADDY_PC_OK ? P.line : base, 0);
    if (pc.level != PADDY_PC_OK) {
        pc_base = base;
        pc_hi = pc.level == PADDY_PC_WARN ? hx(0xffa93d) : hx(0xff5b5b);
        anim_loop(card_, pc_fill_exec, 0, 255, pc.level == PADDY_PC_WARN ? 1600 : 900, 0);
    }
    const lv_color_t fg = pc_text_on(pc.level), sub = pc.level == PADDY_PC_OK ? P.dim : hx(0xffe9d6);
    const lv_color_t accent = pc.level != PADDY_PC_OK ? hx(0xffffff) : heat ? hx(0xe8890c) : P.acc;
    const lv_image_dsc_t *pic = thumb_get(G.st.job, G.st.plate);
    const int ps = ch - 24; /* the plate picture: square, the card's height less its padding */
    lv_obj_t *pbox = box(card_, 10, 10, ps, ps, P.card2, 14);
    lv_obj_set_style_clip_corner(pbox, true, 0);
    lv_obj_remove_flag(pbox, LV_OBJ_FLAG_CLICKABLE);
    if (pic) {
        lv_obj_t *hld = holder(pbox, 4, 4, ps - 8, ps - 8);
        lv_obj_t *img = lv_image_create(hld);
        lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
        place_img(img, pic, ps - 8, ps - 8, false);
    } else { /* no picture for this file yet: a quiet drawing of a model on a plate */
        box(pbox, (ps - 130) / 2, ps / 2 + 30, 130, 14, P.line, 7);
        box(pbox, (ps - 84) / 2, ps / 2 - 40, 84, 62, P.card, 12);
    }
    const int tx = 10 + ps + 24, tw = cw - tx - 20;
    lab(card_, pc.status, 46, pc.level == PADDY_PC_OK ? accent : fg, tx, 2, 640, LV_TEXT_ALIGN_LEFT); /* the status word, all capitals, large */
    if (pc.level != PADDY_PC_OK) {
        lv_point_t sw0;
        lv_text_get_size(&sw0, pc.status, F(46), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        lv_obj_t *ic = lab(card_, LV_SYMBOL_WARNING, 40, hx(0xffffff), tx + sw0.x + 18, 8, 50, LV_TEXT_ALIGN_LEFT);
        anim_loop(ic, pc_opa_exec, 90, 255, pc.level == PADDY_PC_WARN ? 1600 : 900, 0);
    }
    lv_obj_t *l1 = lab(card_, pc.issue ? pc.line1 : ti, 30, fg, tx, 56, tw, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(l1, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_add_flag(l1, LV_OBJ_FLAG_USER_1);
    const char *l2s = pc.issue ? pc.line2 : part;
    if (l2s[0]) {
        lv_obj_t *l2 = lab(card_, l2s, 22, sub, tx, 94, tw, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(l2, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(l2, LV_OBJ_FLAG_USER_1);
    }
    /* the row: the time left with "Ready by" under it on the left, the percent (or while warming the bed's temperature) huge on the right */
    bound(lab(card_, "0 min", 60, fg, tx, 100, tw / 2, LV_TEXT_ALIGN_LEFT), B_REMAIN, 0);
    bound(lab(card_, "", 26, pc.level == PADDY_PC_OK ? P.text : sub, tx + 2, 160, tw / 2, LV_TEXT_ALIGN_LEFT), B_LAYERLINE, 4); /* Ready by 11:06 PM */
    if (heat) {
        paddy_prep_t pr;
        paddy_prep(&G.v, &pr);
        char deg[16], cap[48], a[16];
        paddy_temp_text(a, sizeof a, pr.now, G.pf.units);
        snprintf(deg, sizeof deg, "%s", a);
        snprintf(cap, sizeof cap, "%s", "");
        char b[16];
        paddy_temp_text(b, sizeof b, pr.target, G.pf.units);
        snprintf(cap, sizeof cap, "%s, target %s", pr.nozzle ? "nozzle" : "bed", b);
        bound(lab(card_, "", 104, accent, tx + tw - 420, 66, 420, LV_TEXT_ALIGN_RIGHT), B_PTEMP, 0);
        lab(card_, cap, 24, pc.level == PADDY_PC_OK ? hx(0xa35f00) : sub, tx + tw - 420, 174, 420, LV_TEXT_ALIGN_RIGHT);
    } else {
        bound(lab(card_, "0%", 112, accent, tx + tw - 480, 78, 480, LV_TEXT_ALIGN_RIGHT), B_PCT, 0);
    }
    {   /* the progress bar, the full width of the right column: the print's percent, or while warming the heater's progress in amber */
        lv_obj_t *trk = box(card_, tx, ch - 32, tw, 14, pc.level == PADDY_PC_OK ? P.line : lv_color_mix(hx(0xffffff), base, 70), 7);
        lv_obj_set_style_clip_corner(trk, true, 0);
        lv_obj_t *fill = box(trk, 0, 0, 0, 14, heat ? hx(0xe8890c) : pc.level == PADDY_PC_OK ? P.acc : hx(0xffffff), 7);
        bound(fill, heat ? B_PBAR : B_BAR, 0);
        if (!heat && G.v.mode == PADDY_MODE_PRINTING && G.pf.anim && G.st.percent > 0 && G.st.percent < 100) { /* a soft light sweeps over the filled part while it prints */
            lv_obj_t *sh = box(fill, 0, 0, 70, 14, hx(0xffffff), 7);
            lv_obj_set_style_bg_opa(sh, LV_OPA_30, 0);
            lv_obj_remove_flag(sh, LV_OBJ_FLAG_CLICKABLE);
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, sh);
            lv_anim_set_exec_cb(&a, shimmer_exec);
            lv_anim_set_values(&a, 0, 1000);
            lv_anim_set_duration(&a, 1800);
            lv_anim_set_delay(&a, 600);
            lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
            lv_anim_set_repeat_delay(&a, 900);
            lv_anim_start(&a);
        }
    }
    lv_obj_t *tap = btn(r, MX, cy, cw, ch - 40, NULL, 0, K_ICON, A_CARD, 0, 0); /* a tap on the card opens the issue, or Print details */
    lv_obj_set_style_bg_opa(tap, LV_OPA_TRANSP, 0);
    /* ---- the instruction panel (left) and the printer box (right) ---- */
    const int by0 = cy + ch + 12, bh = 598 - by0, pw = 755, bw = 435;
    lv_color_t ptint = pc.level == PADDY_PC_OK ? P.card : lv_color_mix(pc.level == PADDY_PC_WARN ? hx(0xe8830c) : hx(0xd62f2f), P.card, 60);
    lv_obj_t *panel = box(r, MX, by0, pw, bh, ptint, 24);
    lv_obj_set_style_border_width(panel, pc.level != PADDY_PC_OK ? 3 : 1, 0);
    lv_obj_set_style_border_color(panel, pc.level == PADDY_PC_WARN ? hx(0xe8830c) : pc.level == PADDY_PC_ERROR ? hx(0xd62f2f) : P.line, 0);
    {   /* two slots: a one-line title and a one-line subtitle each, never wrapped, never cut */
        const bool warming = heat && pc.level == PADDY_PC_OK;
        struct { const char *t, *s; lv_color_t ic; const char *sym; } sl[2] = {
            {pc.s1t, pc.s1s, pc.level == PADDY_PC_ERROR ? P.err : pc.level == PADDY_PC_WARN ? P.warn : warming ? hx(0x0a4fc2) : hx(0xb35c00),
             warming ? LV_SYMBOL_REFRESH : pc.level == PADDY_PC_OK ? LV_SYMBOL_BELL : LV_SYMBOL_WARNING},
            {pc.s2t, pc.s2s, P.err, LV_SYMBOL_WARNING}};
        const int slot_h = 41 + 36, gap = 26, n = (pc.s1t[0] ? 1 : 0) + (pc.s2t[0] ? 1 : 0);
        int y = (bh - (n * slot_h + (n > 1 ? gap : 0))) / 2;
        for (int i = 0; i < 2; i++) {
            if (!sl[i].t[0]) continue;
            lab(panel, sl[i].sym, 48, sl[i].ic, 26, y + 12, 60, LV_TEXT_ALIGN_LEFT);
            lab(panel, sl[i].t, 41, P.text, 100, y - 4, pw - 120, LV_TEXT_ALIGN_LEFT);
            lab(panel, sl[i].s, 26, P.dim, 100, y + 44, pw - 120, LV_TEXT_ALIGN_LEFT);
            y += slot_h + gap;
        }
        paddy_tip_t tpt;
        if (pc.level == PADDY_PC_OK && !heat && pc.s1t[0] && tip_chip_model(&tpt)) { /* the door tip opens the print tips for this material */
            lv_obj_t *tb = btn(panel, 0, 0, pw, bh / 2, NULL, 0, K_ICON, A_F, f_tip_open_id(), 0);
            lv_obj_set_style_bg_opa(tb, LV_OPA_TRANSP, 0);
        }
    }
    home_picture(r, 1280 - MX - bw, by0, bw, bh); /* the printer box: the drawing and its chips; swipe for the camera */
}

static void shimmer_exec(void *o, int32_t v) {
    lv_obj_t *sh = (lv_obj_t *)o;
    int pw = lv_obj_get_width(lv_obj_get_parent(sh));
    lv_obj_set_x(sh, (v * (pw + 70)) / 1000 - 70);
}

#include "paddy_v26.inc"

static void hold_cb(lv_event_t *e);
static bool idle_has_problem(void) {
    paddy_guide_facts_t g0;
    guide_facts(&g0);
    for (int i = 0; i < paddy_guide_check_count() && i < 8; i++) if (paddy_guide_check(i, &g0).state == PADDY_CHECK_BAD) return true;
    return false;
}

__attribute__((unused, noinline)) static void build_home(lv_obj_t *r) {
    if (G.v.mode != PADDY_MODE_IDLE || !idle_has_problem()) { build_v26(r); return; } /* home-v26: every state, and the idle one when nothing needs fixing */
    top_home(r);
    int midy = 24 + 88 + 20;
    if (G.v.mode == PADDY_MODE_IDLE) {
        {   /* nothing to fix: the picture and the words sit in the middle of the free space, not at the top of it */
            paddy_guide_facts_t g0;
            guide_facts(&g0);
            int bad = 0;
            for (int i = 0; i < paddy_guide_check_count() && i < 8; i++) if (paddy_guide_check(i, &g0).state == PADDY_CHECK_BAD) bad++;
            if (!bad) midy = 100 + (596 - 100 - 292) / 2 + 6;
        }
        /* the next step, from the real state: the headline, one big button, and the checks (paddy_guide_ui.c) */
        paddy_guide_facts_t gf;
        char fil[40];
        guide_facts(&gf);
        guide_filament(fil, sizeof fil);
        help_sync();
        /* the printer picture, then its two temperatures under it: nothing sits on top of the picture */
        const lv_image_dsc_t *rp = pose_get(POSE_READY);
        if (rp) pose_img(r, rp, PADX + 40, midy - 14, 190, true);
        else printer_art(r, PADX + 40, midy - 14, 190);
        lv_obj_t *pt = btn(r, PADX + 40, midy - 14, 190, 190, NULL, 0, K_ICON, A_GO, S_PRINTER, 0); /* a tap on the printer picture opens its details */
        lv_obj_set_style_bg_opa(pt, LV_OPA_TRANSP, 0);
        lab(r, "Nozzle", 22, P.dim, PADX + 6, midy + 184, 106, LV_TEXT_ALIGN_CENTER);
        lab(r, "Bed", 22, P.dim, PADX + 122, midy + 184, 106, LV_TEXT_ALIGN_CENTER);
        art_pill(r, PADX + 6, midy + 210, B_TILE_N, G.v.nozzle_now, G.v.nozzle_target);
        art_pill(r, PADX + 122, midy + 210, B_TILE_B, G.v.bed_now, G.v.bed_target);
        for (int hk = 0; hk < 2; hk++) { /* a tap on the Nozzle or Bed pill opens its temperature sheet */
            lv_obj_t *ht = btn(r, PADX + 6 + hk * 116, midy + 180, 112, 80, NULL, 0, K_ICON, A_HEAT, 0, hk);
            lv_obj_set_style_bg_opa(ht, LV_OPA_TRANSP, 0);
        }
        int wy = paddy_guide_ui_idle(r, &gf, midy, fil);
        bool notready = !gf.online || (gf.doorcap && gf.door) || gf.filament == 0;
        int hn = 0, hw[PADDY_HEAT_N];
        for (int i = 0; i < PADDY_HEAT_N; i++) if (paddy_heat_state(&G.heat, i) != PADDY_HEAT_NONE) hw[hn++] = i;
        if (hn) { /* a heater is heating, just got there, is hot, or just cooled: the line (and a bar, or a chip) takes the place of the plate line */
            int cw = hn == 2 ? 430 : 880;
            for (int k = 0; k < hn; k++) {
                paddy_heat_state_t hs = paddy_heat_state(&G.heat, hw[k]);
                int cx = 348 + k * (cw + 20);
                if (hs == PADDY_HEAT_HOT || hs == PADDY_HEAT_COOLED) { /* a chip with an icon: warning color while hot, calm when cool */
                    bool hot = hs == PADDY_HEAT_HOT;
                    lv_color_t tone = hot ? P.warn : P.cool;
                    lv_obj_t *chip = box(r, cx, wy - 6, cw, 44, lv_color_mix(tone, P.bg, 30), 22);
                    lv_obj_set_style_border_width(chip, 2, 0);
                    lv_obj_set_style_border_color(chip, tone, 0);
                    lab(chip, hot ? LV_SYMBOL_WARNING : LV_SYMBOL_OK, 26, tone, 16, 6, 36, LV_TEXT_ALIGN_LEFT);
                    bound(lab(chip, "", 26, P.text, 58, 6, cw - 70, LV_TEXT_ALIGN_LEFT), B_HEAT, hw[k]);
                    continue;
                }
                bool rdy = hs == PADDY_HEAT_READY;
                bound(lab(r, "", 26, rdy ? P.ok : P.text, cx, wy - 4, cw, LV_TEXT_ALIGN_LEFT), B_HEAT, hw[k]);
                lv_obj_t *tr = box(r, cx, wy + 32, cw, 10, lv_color_mix(hx(0x808080), P.card, 90), 5);
                bound(box(tr, 0, 0, 0, 10, rdy ? P.ok : P.acc, 5), B_HBAR, hw[k]);
            }
        } else {
            bound(lab(r, "", 26, P.dim, 348, wy, 880, LV_TEXT_ALIGN_LEFT), B_COOL, notready ? 2 : 1);
            G.bind[G.nbind - 1].cache[0] = 0;
        }
        int y = 604, w = (1192 - 28 * 2) / 3;
        btn(r, PADX, y, w, 76, LV_SYMBOL_LIST "  Filaments", 32, K_NORM, A_GO, S_FILAMENTS, 0);
        btn(r, PADX + w + 28, y, w, 76, LV_SYMBOL_SETTINGS "  Controls", 32, K_NORM, A_GO, S_CONTROLS, 0);
        btn(r, PADX + 2 * (w + 28), y, w, 76, LV_SYMBOL_SHUFFLE "  Move", 32, K_NORM, A_GO, S_MOVE, 0);
        return;
    }
    bool heat = G.v.mode == PADDY_MODE_HEATING, paused = G.v.mode == PADDY_MODE_PAUSED;
    /* One skeleton for every state, as in the reference: the ring and the name, time and state in the middle, the print on the right;
     * a safety bar; a strip that says what matters in this moment; the buttons. Light and calm, one accent. */
    bool done = G.v.mode == PADDY_MODE_DONE, failed = G.v.mode == PADDY_MODE_FAILED;
    if (heat || G.v.mode == PADDY_MODE_PRINTING || paused || G.v.mode == PADDY_MODE_RUNOUT || G.v.mode == PADDY_MODE_LOWFIL) { build_print_top(r); goto buttons; }
    const int RG = 200, ringx = 60, ringy = 112, cx = 300, cw = 526, picx = 850, picw = 1280 - PADX - 850, pich = 256;
    ring_sized(r, ringx, ringy, RG, done ? P.ok : failed ? P.err : paused ? P.warn : P.acc);
    paddy_safety_info_t sf;
    paddy_safety(&G.st, G.v.mode, &G.cool, &sf);
    const char *nm = G.st.job[0] ? jname() : "Print";
    lv_point_t sz;
    lv_text_get_size(&sz, nm, F(54), 0, 0, cw, LV_TEXT_FLAG_NONE);
    bool two = sz.y > 70;
    int nfs = two ? 44 : 54, ny = ringy + 4, nh = two ? 2 * lv_font_get_line_height(F(44)) + 2 : 64;
    lv_obj_t *nl = labw(r, nm, nfs, P.text, cx, ny, cw);
    lv_label_set_long_mode(nl, LV_LABEL_LONG_MODE_DOTS); /* two lines at most, then three dots */
    lv_obj_add_flag(nl, LV_OBJ_FLAG_USER_1); /* a long name may end in dots on purpose (the sim's cut-off rule skips these) */
    lv_obj_set_height(nl, nh);
    const char *pt = heat ? "Preparing" : paused ? "Paused" : done ? "Done" : failed ? "Failed" : "Printing";
    lv_point_t ps0;
    lv_text_get_size(&ps0, pt, F(30), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int pill_w = ps0.x + 56, pill_x = ringx + RG / 2 - pill_w / 2, pill_y = ringy + RG + 6; /* the status pill sits under the ring, centered on it */
    int ty = ny + nh + 4;
    if (heat) {
        static const char *steps[4] = {"Warming the build plate", "Checking the bed", "Cleaning the nozzle", "Warming the nozzle"};
        labw(r, steps[G.v.stage >= 0 && G.v.stage < 4 ? G.v.stage : 0], 32, P.text, cx, ty + 6, cw);
        /* about when it starts: the slower of the nozzle (about 3 degrees a second) and the bed (about a third of a degree) */
        double gn = G.v.nozzle_target - G.v.nozzle_now, gb = G.v.bed_target - G.v.bed_now;
        int mn = (int)(((gn > 0 ? gn / 3.0 : 0) > (gb > 0 ? gb / 0.35 : 0) ? (gn > 0 ? gn / 3.0 : 0) : (gb > 0 ? gb / 0.35 : 0)) / 60.0 + 0.99);
        char st[40];
        if (mn >= 1) snprintf(st, sizeof st, "Starts in about %d min", mn); else snprintf(st, sizeof st, "Starting now");
        lab(r, st, 24, P.dim, cx + 2, ty + 54, cw, LV_TEXT_ALIGN_LEFT);
    } else if (done || failed) {
        lab(r, done ? "Finished" : "Failed", 84, done ? P.ok : P.err, cx - 2, ty - 6, cw, LV_TEXT_ALIGN_LEFT);
        if (failed && G.st.error[0]) {
            lv_obj_t *el = labw(r, G.st.error, 24, P.dim, cx, ty + 92, cw);
            lv_label_set_long_mode(el, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_set_height(el, 58);
            lv_obj_add_flag(el, LV_OBJ_FLAG_USER_1);
        } else if (done && sf.level == PADDY_SAFE_OK) {
            lab(r, "Take your print off", 24, P.dim, cx + 2, ty + 92, cw, LV_TEXT_ALIGN_LEFT);
        }
    } else {
        bound(lab(r, "0 min", 84, P.text, cx - 2, ty - 6, cw, LV_TEXT_ALIGN_LEFT), B_REMAIN, 0); /* the time left */
        if (!fil_alarm()) bound(lab(r, "", 24, P.dim, cx + 2, ty + 90, cw, LV_TEXT_ALIGN_LEFT), B_LAYERLINE, 4);   /* Ready at 2:40 PM, under the time */
    }
    {   /* the state in one word */
        const char *t = pt;
        lv_color_t pc = done ? P.ok : failed ? P.err : paused ? P.warn : P.acc;
        int pw = pill_w;
        lv_obj_t *pl = box(r, pill_x, pill_y, pw, 48, pc, LV_RADIUS_CIRCLE);
        lab(pl, t, 30, paused ? hx(0x241800) : hx(0xffffff), 0, 5, pw, LV_TEXT_ALIGN_CENTER);
    }
    home_picture(r, picx, ringy - 4, picw, pich);
    watch_chip_draw(r, cx, 332, cw, 36);
    if (fil_alarm() && !done && !failed) fil_chip(r, cx, ty + 88, 52, cw); /* only when the filament is low or short */
    /* the safety bar: can you touch it, can you open the door? Always there while the printer is not idle and cold. */
    bool about_on;
    paddy_tip_t tp;
    const bool tip_row = tip_chip_model(&tp); /* a print tip for this material (Show print tips is on, the material is known) */
    {   /* is there anything to say about the model, or a tip? then the About row takes the space under the bar */
        const paddy_pinfo_t *pq = pinfo_get();
        char fq[160];
        paddy_pinfo_facts(pq, fq, sizeof fq);
        about_on = (pq->title[0] && strcasecmp(pq->title, jname()) != 0) || pq->designer[0] || fq[0] || tip_row;
    }
    if (sf.level != PADDY_SAFE_NONE) {
        lv_color_t fg = sf.level == PADDY_SAFE_OK ? P.ok : sf.level == PADDY_SAFE_WARM ? P.warn : P.err;
        if (about_on) { /* a slim bar: the icon, the headline, the advice */
            lv_obj_t *bar = box(r, PADX, 372, 1192, 64, lv_color_mix(fg, P.card, 46), 28);
            lab(bar, sf.level == PADDY_SAFE_OK ? LV_SYMBOL_OK : LV_SYMBOL_WARNING, 34, fg, 28, 16, 0, LV_TEXT_ALIGN_LEFT);
            lv_point_t hs;
            lv_text_get_size(&hs, sf.head, F(34), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            lab(bar, sf.head, 34, fg, 84, 13, 0, LV_TEXT_ALIGN_LEFT);
            lab(bar, sf.line, 28, P.dim, 84 + hs.x + 28, 17, 1192 - 84 - hs.x - 28 - 24, LV_TEXT_ALIGN_LEFT);
        } else { /* nothing else to say: the safety message gets the whole space, big enough to read from across the room */
            lv_obj_t *bar = box(r, PADX, 372, 1192, 216, lv_color_mix(fg, P.card, 46), 28);
            lab(bar, sf.level == PADDY_SAFE_OK ? LV_SYMBOL_OK : LV_SYMBOL_WARNING, 84, fg, 56, 62, 0, LV_TEXT_ALIGN_LEFT);
            lab(bar, sf.head, 60, fg, 190, 40, 960, LV_TEXT_ALIGN_LEFT);
            lab(bar, sf.line, 36, P.dim, 192, 122, 960, LV_TEXT_ALIGN_LEFT);
        }
    }
    {   /* About what is being printed: the model's name, a short description, who made it, and the facts. Temperatures stay on Details. */
        const paddy_pinfo_t *pi = pinfo_get();
        bool own_title = pi->title[0] && strcasecmp(pi->title, jname()) != 0;
        bool rich = own_title || pi->designer[0];
        char fx[160];
        paddy_pinfo_facts(pi, fx, sizeof fx);
        if (rich || fx[0] || tip_row) { /* nothing known about this print: no card at all, never a box of filler */
        const int ah = rich ? 152 : 76, ay = rich ? 444 : 444 + (152 - 76) / 2; /* with no story to tell, only the facts: a slim row, never an empty box */
        card(r, PADX, ay, 1192, ah);
        int y = ay + 10;
        if (own_title) {
            lab(r, pi->title, 32, P.text, PADX + 28, y, 760, LV_TEXT_ALIGN_LEFT);
            if (pi->designer[0]) {
                char by[64];
                snprintf(by, sizeof by, "by %s", pi->designer);
                lab(r, by, 24, P.dim, PADX + 28 + 800, y + 8, 340, LV_TEXT_ALIGN_RIGHT);
            }
            y += 44;
        } else if (pi->designer[0]) {
            char by[64];
            snprintf(by, sizeof by, "by %s", pi->designer);
            lab(r, by, 24, P.dim, PADX + 28, y + 4, 900, LV_TEXT_ALIGN_LEFT);
            y += 36;
        }
        /* the facts: color swatches, then "Red PLA  ·  42 g  ·  Plate 1" */
        int fy = rich ? ay + ah - 38 : ay + (ah - 30) / 2, fxp = PADX + 28;
        for (int i = 0; i < pi->nfil && i < PADDY_PINFO_FIL; i++) {
            if (pi->fil[i].color[0] != '#') continue;
            lv_obj_t *d = dot(r, fxp, fy + 4, 24, parse_color(pi->fil[i].color));
            lv_obj_set_style_border_width(d, 2, 0);
            lv_obj_set_style_border_color(d, P.line, 0);
            fxp += 32;
        }
        /* the tip chip sits at the right end of the facts row (alone in the row it sits at the left); the card's own tap stops short of it */
        int chipw = 0;
        if (tip_row) {
            const int chh = 40, chy = rich ? ay + ah - 46 : ay + (ah - chh) / 2;
            chipw = tip_chip_draw(r, &tp, PADX + 16, chy, chh, 1192 - 32, fx[0] || rich);
        }
        if (fx[0]) {
            int lx = fxp + (fxp > PADX + 28 ? 8 : 0), lw = 1136 - (fxp - PADX) - (chipw ? chipw + 16 : 0);
            lv_obj_t *fl = lab(r, fx, 24, P.text, lx, fy, lw, LV_TEXT_ALIGN_LEFT);
            lv_label_set_long_mode(fl, LV_LABEL_LONG_MODE_DOTS); /* one line: a long list of filaments ends in dots, never under the chip */
            lv_obj_add_flag(fl, LV_OBJ_FLAG_USER_1);
        }
        if (rich || fx[0]) {
            lv_obj_t *tap = btn(r, PADX, ay, 1192 - (chipw ? chipw + 32 : 0), ah, NULL, 0, K_ICON, A_GO, S_DETAILS, 0); /* a tap on it opens the details, where the temperatures are */
            lv_obj_set_style_bg_opa(tap, LV_OPA_TRANSP, 0);
        }
        }
    }
buttons:
    {   /* buttons: Pause, Stop, Details; Cancel while it heats; Print again, Clear plate, Details when it has ended */
        const int by = 612, bh = 72, gap = 24; /* ends at 684; the timeout strip owns 692 and below */
        int bx = MX;
        bool sk = !heat && !done && !failed && skip_offered();
        if (done || failed) {
            cbtn(r, bx, by, 380, bh, LV_SYMBOL_REFRESH "  Print again", 34, K_PRI, A_F, F_AGAIN, 0);
            bx += 380 + gap;
            btn_icon_text(r, bx, by, 380, bh, false, false, "Clear plate", A_F, F_CLEAR, 0);
            bx += 380 + gap;
        } else if (heat) { /* preparing: Cancel and Details */
            lv_obj_t *st = btn_icon_text(r, bx, by, 589, bh, true, false, "Cancel", A_STOPASK, 0, 0);
            if (G.view) disable(st);
            bx += 589 + 26;
        } else {   /* Skip part (when it can), Pause or Resume, Hold to stop, Details; Pause turns orange on a warning and the stop button red on an error */
            paddy_pcard_t bc;
            paddy_printcard(&G.st, &G.v, now_s(), &bc);
            /* the mock: Skip part 22 percent, Pause 22, Hold to stop 20, Details 20 of the width */
            int skw = sk ? 282 : 0, pw = sk ? 282 : 340, stw = sk ? 256 : 340;
            if (sk) { btn(r, bx, by, skw, bh, "Skip part", 28, K_NORM, A_GO, S_OBJECTS, 0); bx += skw + 30; }
            lv_obj_t *pb;
            if (paused || G.v.mode == PADDY_MODE_RUNOUT) pb = cbtn(r, bx, by, pw, bh, LV_SYMBOL_PLAY "  Resume", 30, K_PRI, A_RESUME, 0, 0);
            else if (G.v.mode == PADDY_MODE_LOWFIL) pb = cbtn(r, bx, by, pw, bh, "Continue", 30, K_PRI, A_DISMISS, 0, 0);
            else pb = cbtn(r, bx, by, pw, bh, "Pause", 30, K_PRI, A_ASK, C_PAUSE, 0);
            if (bc.level == PADDY_PC_WARN && !paused && G.v.mode == PADDY_MODE_PRINTING) lv_obj_set_style_bg_color(pb, hx(0xe8830c), 0);
            bx += pw + (sk ? 48 : 40);
            lv_obj_t *hb = btn(r, bx, by, stw, bh, NULL, 0, K_NORM, 99, 0, 0); /* hold to stop: the bar fills while it is held, and the print stops when it is full */
            lv_obj_set_style_clip_corner(hb, true, 0);
            if (bc.level == PADDY_PC_ERROR) lv_obj_set_style_bg_color(hb, hx(0xd62f2f), 0);
            lv_obj_t *hbar = box(hb, 0, 0, 0, bh, lv_color_mix(P.err, P.dngbg, 120), 0);
            lv_obj_remove_flag(hbar, LV_OBJ_FLAG_CLICKABLE);
            lab(hb, "Hold to stop", 28, bc.level == PADDY_PC_ERROR ? hx(0xffffff) : P.text, 0, (bh - 34) / 2, stw, LV_TEXT_ALIGN_CENTER);
            G.hold_bar = hbar;
            G.hold_w = stw;
            lv_obj_add_event_cb(hb, hold_cb, LV_EVENT_ALL, NULL);
            if (G.view) disable(hb);
            bx += stw + 30;
        }
        btn_icon_text(r, bx, by, 1280 - MX - bx, bh, false, true, "Details", A_GO, S_DETAILS, 0);
    }
}



static void build_details(lv_obj_t *r) {
    top_sub(r, "Print details", true);
    bool done = G.v.mode == PADDY_MODE_DONE, failed = G.v.mode == PADDY_MODE_FAILED;
    lv_obj_t *c = card(r, PADX, 132, PW, 166);
    lv_obj_t *th = box(c, 22, 18, 130, 130, hx(0x15171a), 20);
    printer_art(th, 12, 12, 106);
    { lv_obj_t *jl = lab(c, G.st.job[0] ? jname() : "Print", 46, P.text, 178, 22, PW - 178 - 24, LV_TEXT_ALIGN_LEFT); lv_label_set_long_mode(jl, LV_LABEL_LONG_MODE_DOTS); lv_obj_add_flag(jl, LV_OBJ_FLAG_USER_1); }
    const char *ptxt = done ? "Complete" : failed ? "Failed" : G.v.mode == PADDY_MODE_PAUSED ? "Paused" : busy() ? "Printing" : "Idle";
    lv_color_t pc = done ? P.ok : failed ? P.err : G.v.mode == PADDY_MODE_PAUSED ? P.warn : P.acc;
    lv_obj_t *pill = box(c, 178, 92, 170, 48, pc, LV_RADIUS_CIRCLE);
    lab(pill, ptxt, 28, done ? hx(0x04230f) : G.v.mode == PADDY_MODE_PAUSED ? hx(0x241800) : P.onacc, 0, 6, 170, LV_TEXT_ALIGN_CENTER);
    if (busy() && !done) bound(lab(c, "", 34, P.dim, 372, 98, 250, LV_TEXT_ALIGN_LEFT), B_REMAIN, 0);
    watch_chip_draw(c, 560, 100, PW - 560 - 24, 36);
    static const char *names[6] = {"Elapsed", "Progress", "Layers", "Chamber", "Nozzle", "Bed"};
    lv_obj_t *g = card(r, PADX, 318, PW, 80 * 3 + 12);
    const int colw = (PW - 56 - 28) / 2;
    for (int i = 0; i < 6; i++) {
        int col = i % 2, row = i / 2;
        int x = 28 + col * (colw + 28), y = 6 + row * 80;
        if (i == 3 && !G.st.caps_chamber) lab(g, "Filament", 30, P.dim, x, y + 22, 200, LV_TEXT_ALIGN_LEFT);
        else if (i >= 3) {
            static const int kind[3] = {2, 0, 1};
            int now = i == 3 ? G.v.chamber_now : i == 4 ? G.v.nozzle_now : G.v.bed_now;
            int tgt = i == 3 ? (int)(G.st.chamber_target + 0.5) : i == 4 ? G.v.nozzle_target : G.v.bed_target;
            temp_icon(g, x, y + 16, kind[i - 3], now, tgt);
        } else lab(g, names[i], 30, P.dim, x, y + 22, 200, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *v = lab(g, "", 40, P.text, x + colw - 240, y + 16, 240, LV_TEXT_ALIGN_RIGHT);
        bound(v, B_CELL, i);
        if (i == 4 || i == 5) { /* a tap on the nozzle or bed row opens its temperature sheet */
            lv_obj_t *ht = btn(g, x, y + 2, colw, 76, NULL, 0, K_ICON, A_HEAT, 0, i - 4);
            lv_obj_set_style_bg_opa(ht, LV_OPA_TRANSP, 0);
        }
        if (row < 2) box(g, x, y + 79, colw, 1, P.line, 0);
    }
    btn(r, PADX, 720 - 24 - 88, PW, 88, LV_SYMBOL_VIDEO "  View camera", 34, K_OUT, A_GO, S_CAMERA, 0);
}

static lv_obj_t *glass(lv_obj_t *p, int x, int y, int w, int h) {
    lv_obj_t *g = box(p, x, y, w, h, hx(0x1e2024), 26);
    lv_obj_set_style_bg_opa(g, LV_OPA_80, 0);
    return g;
}

/* The camera's side panel: the percent ring, the nozzle and the bed, in the same heat colors. The arrow folds it to a chip. */
static void cam_hud(lv_obj_t *r) {
    if (G.hud_off) {
        lv_obj_t *g = glass(r, 1280 - PADX - 170, 136, 170, 88);
        bound(lab(g, "0%", 40, hx(0xffffff), 20, 20, 90, LV_TEXT_ALIGN_LEFT), B_PCT, 0);
        btn(g, 170 - 72, 12, 64, 64, LV_SYMBOL_LEFT, 30, K_NORM, A_HUD, 0, 0);
        return;
    }
    int w = 270, h = 420;
    lv_obj_t *g = glass(r, 1280 - PADX - w, 136, w, h);
    btn(g, w - 72, 8, 64, 64, LV_SYMBOL_RIGHT, 30, K_NORM, A_HUD, 0, 0);
    lv_obj_t *arc = lv_arc_create(g);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(arc, 170, 170);
    lv_obj_set_pos(arc, 50, 64);
    lv_arc_set_rotation(arc, 270);
    lv_arc_set_bg_angles(arc, 0, 360);
    lv_arc_set_range(arc, 0, 100);
    lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
    lv_obj_set_style_arc_width(arc, 18, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 18, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, P.card2, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, G.v.mode == PADDY_MODE_PAUSED ? P.warn : P.acc, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(arc, 0, 0);
    lv_arc_set_value(arc, G.st.percent);
    bound(arc, B_ARC, 0);
    G.bind[G.nbind - 1].num = G.st.percent;
    bound(lab(g, "0%", 48, hx(0xffffff), 50, 64 + 56, 170, LV_TEXT_ALIGN_CENTER), B_PCT, 0);
    temp_icon(g, 24, 262, 0, G.v.nozzle_now, G.v.nozzle_target);
    bound(lab(g, "0", 44, temp_color(G.v.nozzle_now, G.v.nozzle_target), 92, 256, 130, LV_TEXT_ALIGN_LEFT), B_TILE_N, 0);
    temp_arrow(g, 224, 262, G.v.nozzle_now, G.v.nozzle_target);
    temp_icon(g, 24, 336, 1, G.v.bed_now, G.v.bed_target);
    bound(lab(g, "0", 44, temp_color(G.v.bed_now, G.v.bed_target), 92, 330, 130, LV_TEXT_ALIGN_LEFT), B_TILE_B, 0);
    temp_arrow(g, 224, 336, G.v.bed_now, G.v.bed_target);
}

static void cam_exit_icon(lv_obj_t *o); /* paddy_v7ui.inc: the shrink icon */
static void build_camera_full(lv_obj_t *r) {
    box(r, 0, 0, 1280, 720, hx(0x07080a), 0);
    if (G.cam) {
        lv_obj_t *img = lv_image_create(r);
        lv_obj_add_flag(img, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(img, on_click, LV_EVENT_CLICKED, ab_new(A_OVT, 0, 0));
        place_cam(img, 1280, 720, false);
        G.cam_full = img;
    } else {
        lv_obj_t *t = holder(r, 0, 0, 1280, 720);
        lv_obj_add_flag(t, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(t, on_click, LV_EVENT_CLICKED, ab_new(A_OVT, 0, 0));
        cam_wait(t, 1280, 720, 32);
    }
    if (!G.overlays) return;
    lv_obj_t *g = glass(r, PADX, 24, 1192 - 112 - 112, 96);
    { lv_obj_t *ex = btn(g, 6, 4, 88, 88, NULL, 0, K_NORM, A_CAMFS, 0, 0); cam_exit_icon(ex); }
    lab(g, "Live camera", 40, hx(0xffffff), 112, 22, 500, LV_TEXT_ALIGN_LEFT);
    status_dot(g, 1192 - 112 - 112 - 190, 30, 30);
    light_btn(r, 1280 - PADX - 88 - 24 - 88, 24, 88, 88);
    help_btn(r, 1148, 24);
    cam_hud(r);
    bool run = G.v.mode == PADDY_MODE_PAUSED || G.v.mode == PADDY_MODE_RUNOUT;
    lv_obj_t *b = glass(r, PADX, 720 - 24 - 112, 1192, 112);
    if (busy()) {
        bound(lab(b, "", 34, hx(0xffffff), 36, 12, 800, LV_TEXT_ALIGN_LEFT), B_JOB_PCT, 0);
        lv_obj_t *bar = box(b, 36, 66, 800, 22, lv_color_mix(hx(0x808080), hx(0x1e2024), 90), 11);
        bound(box(bar, 0, 0, 0, 22, P.acc, 11), B_BAR, 0);
        cbtn(b, 1192 - 20 - 88 * 2 - 16, 12, 88, 88, run ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE, 34, K_NORM, run ? A_RESUME : A_ASK, C_PAUSE, 0);
    } else {
        lab(b, "Idle", 34, hx(0xffffff), 36, 36, 800, LV_TEXT_ALIGN_LEFT);
    }
    btn(b, 1192 - 20 - 88, 12, 88, 88, LV_SYMBOL_EYE_CLOSE, 34, K_NORM, A_OVT, 0, 0);
}

/* A spool seen from the front: the flange, the wound filament in its real color, the hub and the hole. Empty: just the outline. */
static void spool(lv_obj_t *p, int x, int y, lv_color_t c, bool empty) {
    lv_obj_t *fl = dot(p, x, y, 150, hx(0x2a2c31));
    (void)fl;
    if (empty) {
        lv_obj_t *o = dot(p, x + 14, y + 14, 122, hx(0x2a2c31));
        lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(o, 4, 0);
        lv_obj_set_style_border_color(o, P.line, 0);
    } else {
        dot(p, x + 14, y + 14, 122, c);
        dot(p, x + 32, y + 32, 86, lv_color_mix(hx(0x000000), c, 40)); /* a darker inner wind */
    }
    dot(p, x + 50, y + 50, 50, hx(0x15171a));
    dot(p, x + 63, y + 63, 24, P.card);
}

static lv_color_t parse_color(const char *s) {
    if (s[0] == '#' && strlen(s) >= 7) {
        uint32_t v = 0;
        for (int i = 1; i < 7; i++) {
            char c = s[i];
            int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 5;
            v = v * 16 + (uint32_t)d;
        }
        return hx(v);
    }
    return hx(0x555555);
}

static void fil_card(lv_obj_t *r, int x, int y, int w, int h, const paddy_tray_t *t, const char *slot, int idx) {
    bool empty = !t->type[0] || !strcmp(t->type, "Empty");
    bool low = !empty && t->remain >= 0 && t->remain <= 12;
    lv_obj_t *c = idx >= 0 ? btn(r, x, y, w, h, NULL, 0, K_ICON, A_SLOT, idx, 0) : box(r, x, y, w, h, P.card, 28);
    if (idx >= 0 && G.v.sel_tray == idx) {
        lv_obj_set_style_border_width(c, 4, 0);
        lv_obj_set_style_border_color(c, P.acc, 0);
    }
    lv_obj_t *in = idx >= 0 ? holder(c, 0, 0, w, h) : c;
    spool(in, w / 2 - 75, 22, parse_color(t->color), empty);
    lab(in, slot, 30, P.dim, 20, 186, w - 40, LV_TEXT_ALIGN_LEFT);
    lab(in, empty ? "Empty" : t->type, 36, empty ? P.dim : P.text, 20, 224, w - 40, LV_TEXT_ALIGN_LEFT);
    if (!empty) {
        if (t->remain >= 0) { /* no bar when the spool has no tag and the amount is not known */
            lv_obj_t *bar = box(in, 20, 282, w - 40, 14, lv_color_mix(hx(0x808080), P.card, 90), 7);
            box(bar, 0, 0, (w - 40) * t->remain / 100, 14, low ? P.err : P.acc, 7);
        }
        char s[40];
        if (t->remain >= 0) {
            snprintf(s, sizeof s, "%d%% left", t->remain);
            lab(in, s, 28, low ? P.err : P.text, 20, 308, w - 40, LV_TEXT_ALIGN_LEFT);
            int g = paddy_tray_grams(t);
            if (g >= 0) {
                snprintf(s, sizeof s, "about %d g", g);
                lab(in, s, 26, P.dim, 20, 346, w - 40, LV_TEXT_ALIGN_LEFT);
            }
        }
    }
    if (t->active && !empty) {
        lv_obj_t *bd = box(in, w - 14 - 96, 14, 96, 40, P.acc, 12);
        lab(bd, "In use", 26, hx(0xffffff), 0, 5, 96, LV_TEXT_ALIGN_CENTER);
    } else if (low) {
        lv_obj_t *bd = box(in, w - 14 - 70, 14, 70, 40, P.err, 12);
        lab(bd, "Low", 26, hx(0xffffff), 0, 5, 70, LV_TEXT_ALIGN_CENTER);
    }
}

/* The Filaments page's top row: the back arrow alone on the left, then ? and the gear on the right, as on the home page (no status words). */
static void top_fil(lv_obj_t *p) {
    btn(p, PADX, 24, 88, 88, LV_SYMBOL_LEFT, 34, K_ICON, A_BACK, 0, 0);
    lab(p, "Filaments", 46, P.text, PADX + 88 + 24, 24 + 20, 700, LV_TEXT_ALIGN_LEFT);
    if (G.view) view_tag(p, 1280 - PADX - 80 * 2 - 12 - 24 - 170, 24 + 21, 170);
    lv_obj_t *hp = btn(p, 1280 - PADX - 80 * 2 - 12, 12, 80, 80, "?", 40, K_ICON, A_HELP, 0, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(hp, 0), P.dim, 0);
    lv_obj_t *gear = btn(p, 1280 - PADX - 80, 12, 80, 80, LV_SYMBOL_SETTINGS, 36, K_ICON, A_GO, S_SETTINGS, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(gear, 0), P.dim, 0);
}

/* "AMS 1  |  Humidity 4/5 (Dry)  |  24 C": what the unit itself says. Humidity is the printer's 1 to 5 scale, 5 is driest. */
static void ams_head_text(char *out, size_t n, const paddy_tray_t *t, int units) {
    char hum[40] = "", tmp[24] = "";
    if (t->humidity > 0) snprintf(hum, sizeof hum, "  |  Humidity %d/5 (%s)", t->humidity, t->humidity >= 4 ? "Dry" : t->humidity == 3 ? "OK" : "Humid");
    if (t->temp > 0) {
        char d[16];
        paddy_temp_text(d, sizeof d, t->temp, G.pf.units);
        snprintf(tmp, sizeof tmp, "  |  %s", d);
    }
    if (units > 1) snprintf(out, n, "AMS %d%s%s", t->unit + 1, hum, tmp);
    else snprintf(out, n, "AMS%s%s", hum, tmp);
}

__attribute__((unused)) static void build_filaments(lv_obj_t *r) {
    top_fil(r);
    int n = G.st.tray_count;
    if (n > 8) n = 8;
    if (n == 0 && !ext_shown()) {
        const lv_image_dsc_t *fp = pose_get(POSE_FILAMENTS);
        int ty = fp ? 336 : 300;
        if (fp) pose_img(r, fp, 640 - 112, 104, 224, true);
        lab(r, "No AMS found.", 32, P.dim, 0, ty, 1280, LV_TEXT_ALIGN_CENTER);
        lab(r, "Filament shows here when the printer reports one.", 32, P.dim, 0, ty + 50, 1280, LV_TEXT_ALIGN_CENTER);
        return;
    }
    bool ext = ext_shown();
    int cols = n + (ext ? 1 : 0);
    int gap = 20, w = (1192 - gap * (cols - 1)) / cols, h = 400, y = 176;
    int units = 0;
    for (int i = 0; i < n; i++)
        if (i == 0 || G.st.trays[i].unit != G.st.trays[i - 1].unit) units++;
    /* one header over each AMS unit: its name, how dry it is and how warm */
    for (int i = 0; i < n;) {
        int k = i;
        while (k + 1 < n && G.st.trays[k + 1].unit == G.st.trays[i].unit) k++;
        int x0 = PADX + i * (w + gap), x1 = PADX + k * (w + gap) + w;
        const paddy_tray_t *t = &G.st.trays[i];
        bool humid = t->humidity > 0 && t->humidity <= 2;
        lv_obj_t *hd = box(r, x0, 116, x1 - x0, 52, humid ? P.warnbg : P.card, LV_RADIUS_CIRCLE);
        char ht[96];
        ams_head_text(ht, sizeof ht, t, units);
        lv_obj_t *hl = lab(hd, ht, 24, humid ? P.warn : P.dim, 0, 12, x1 - x0, LV_TEXT_ALIGN_CENTER);
        lv_label_set_long_mode(hl, LV_LABEL_LONG_CLIP);
        i = k + 1;
    }
    if (ext) {
        lv_obj_t *hd = box(r, PADX + n * (w + gap), 116, w, 52, P.card, LV_RADIUS_CIRCLE);
        lab(hd, "Outside", 24, P.dim, 0, 12, w, LV_TEXT_ALIGN_CENTER);
    }
    for (int i = 0; i < n; i++) {
        char s[24];
        snprintf(s, sizeof s, "Slot %d", G.st.trays[i].slot + 1);
        fil_card(r, PADX + i * (w + gap), y, w, h, &G.st.trays[i], s, i);
    }
    if (ext) fil_card(r, PADX + n * (w + gap), y, w, h, &G.st.ext, "External", -1);
    fil_tip_buttons(r, n, cols, w, gap, y + h + 12);
}

/* One temperature tile on the control page: the picture, the live number with its arrow, the target, and - / + for the target. */
static void ctl_temp(lv_obj_t *r, int x, int y, int w, int h, int i) {
    static const char *names[2] = {"Nozzle", "Heatbed"};
    int now = i ? G.v.bed_now : G.v.nozzle_now, tgt = i ? G.v.bed_target : G.v.nozzle_target;
    lv_obj_t *c = card(r, x, y, w, h);
    temp_icon(c, 24, 20, i ? 1 : 0, now, tgt);
    lab(c, names[i], 32, P.dim, 24 + 48 + 16, 24, 200, LV_TEXT_ALIGN_LEFT);
    bound(lab(c, "", 64, P.text, 24, 74, w - 120, LV_TEXT_ALIGN_LEFT), i ? B_CUR_B : B_CUR_N, 0);
    temp_arrow(c, w - 70, 92, now, tgt);
    char t[24];
    degs(t, sizeof t, i ? G.d.b : G.d.n);
    char line[40];
    snprintf(line, sizeof line, "Target %s", t);
    lab(c, line, 28, P.dim, 24, 152, w - 48, LV_TEXT_ALIGN_LEFT);
    int bw = (w - 24 * 2 - 16) / 2;
    cbtn(c, 24, h - 24 - 76, bw, 76, LV_SYMBOL_MINUS, 36, K_NORM, A_STEP, -5, i);
    cbtn(c, 24 + bw + 16, h - 24 - 76, bw, 76, LV_SYMBOL_PLUS, 36, K_NORM, A_STEP, 5, i);
}

__attribute__((unused)) static void build_controls(lv_obj_t *r) {
    top_sub(r, "Device control", false);
    btn(r, 1280 - PADX - 230 - 112, 24, 230, 88, "Menu  " LV_SYMBOL_RIGHT, 34, K_NORM, A_GO, S_SETTINGS, 0);
    int gap = 20, w = (1192 - 2 * gap) / 3, y1 = 124, h1 = 300, y2 = y1 + h1 + gap, h2 = 112;
    ctl_temp(r, PADX, y1, w, h1, 0);
    ctl_temp(r, PADX + w + gap, y1, w, h1, 1);
    /* fan: the percent and a slider */
    lv_obj_t *fc = card(r, PADX + 2 * (w + gap), y1, w, h1);
    lv_obj_t *fi = box(fc, 24, 20, 48, 48, P.dim, LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_opa(fi, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(fi, 4, 0);
    lv_obj_set_style_border_color(fi, P.dim, 0);
    box(fc, 24 + 20, 20 + 20, 8, 8, P.dim, 4);
    lab(fc, "Fan", 32, P.dim, 24 + 48 + 16, 24, 200, LV_TEXT_ALIGN_LEFT);
    char t[24];
    snprintf(t, sizeof t, "%d%%", G.d.f);
    G.sub_l = lab(fc, t, 64, P.text, 24, 74, w - 48, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *sl = lv_slider_create(fc);
    lv_obj_set_size(sl, w - 48 - 24, 20);
    lv_obj_set_pos(sl, 36, h1 - 24 - 50);
    lv_slider_set_range(sl, 0, 100);
    lv_slider_set_value(sl, G.d.f, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(sl, P.line, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sl, P.acc, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(sl, hx(0xffffff), LV_PART_KNOB);
    lv_obj_set_style_pad_all(sl, 14, LV_PART_KNOB);
    lv_obj_add_event_cb(sl, on_click, LV_EVENT_VALUE_CHANGED, ab_new(A_SPD, -1, 0)); /* fan slider */
    if (G.view) lv_obj_add_state(sl, LV_STATE_DISABLED);
    /* speed: the mode name with a step each way */
    static const char *spd[4] = {"Silent", "Standard", "Sport", "Ludicrous"};
    lv_obj_t *sc = card(r, PADX, y2, w, h2);
    lab(sc, "Speed", 30, P.dim, 24, 10, 200, LV_TEXT_ALIGN_LEFT);
    int sp = G.d.s >= 1 && G.d.s <= 4 ? G.d.s : 2;
    cbtn(sc, 12, 44, 72, 60, LV_SYMBOL_LEFT, 30, K_NORM, A_SPD, sp > 1 ? sp - 1 : 1, 0);
    lab(sc, spd[sp - 1], 32, P.text, 90, 56, w - 180, LV_TEXT_ALIGN_CENTER);
    cbtn(sc, w - 12 - 72, 44, 72, 60, LV_SYMBOL_RIGHT, 30, K_NORM, A_SPD, sp < 4 ? sp + 1 : 4, 0);
    /* light: a real switch */
    lv_obj_t *lc = btn(r, PADX + w + gap, y2, w, h2, NULL, 0, K_ICON, A_LIGHT, 0, 0);
    lab(lc, "Light", 30, P.dim, 24, 10, 200, LV_TEXT_ALIGN_LEFT);
    lab(lc, G.st.light ? "On" : "Off", 40, P.text, 24, 54, 120, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *sw = lv_switch_create(lc);
    lv_obj_set_size(sw, 120, 64);
    lv_obj_set_pos(sw, w - 24 - 120, 40);
    if (G.st.light) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, P.line, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, P.acc, (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, hx(0xffffff), LV_PART_KNOB);
    lv_obj_remove_flag(sw, LV_OBJ_FLAG_CLICKABLE); /* the whole tile is the button */
    /* motion: opens move and extrude */
    lv_obj_t *mc = btn(r, PADX + 2 * (w + gap), y2, w, h2, NULL, 0, K_ICON, A_GO, S_MOVE, 0);
    lab(mc, "Motion", 26, P.dim, 24, 10, 200, LV_TEXT_ALIGN_LEFT);
    lab(mc, LV_SYMBOL_SHUFFLE "  Move & extrude", 30, P.text, 24, 54, w - 70, LV_TEXT_ALIGN_LEFT);
    lab(mc, LV_SYMBOL_RIGHT, 34, P.dim, w - 60, 52, 0, LV_TEXT_ALIGN_LEFT);
    /* presets and the apply button */
    int y = y2 + h2 + gap, ph = 84;
    bool pla = G.d.n == 215 && G.d.b == 60, petg = G.d.n == 250 && G.d.b == 70;
    cbtn(r, PADX, y, 150, ph, "PLA", 32, pla ? K_SEL : K_NORM, A_PRE, 0, 0);
    cbtn(r, PADX + 170, y, 170, ph, "PETG", 32, petg ? K_SEL : K_NORM, A_PRE, 1, 0);
    cbtn(r, PADX + 360, y, 240, ph, "Cooldown", 32, K_NORM, A_PRE, 2, 0);
    lv_obj_t *ap = cbtn(r, 1280 - PADX - 340, y, 340, ph, "Apply changes", 32, K_PRI, A_APPLY, 0, 0);
    bool chg = G.d.n != G.v.nozzle_target || G.d.b != G.v.bed_target || G.d.f != G.st.fan_part || G.d.s != G.st.speed;
    if (!chg) disable(ap);
}

static void saver_wake_for_event(void);
static void timeout_init(void);
static void lost_init(void);
static void lost_update(void);
static void go(int s);
static void build_alert(void);
#include "paddy_features.inc"
#include "paddy_v7ui.inc"

__attribute__((unused)) static void build_settings(lv_obj_t *r) {
    top_sub(r, "Menu", false);
    /* three columns; S_COUNT as the screen means an action instead of a page (Clean screen) */
    static const struct { const char *sym, *name; int s; } rows[24] = {
        {LV_SYMBOL_DIRECTORY, "Find models", S_FIND}, {LV_SYMBOL_LIST, "Library", S_LIBRARY},
        {LV_SYMBOL_LIST, "Queue", S_QUEUE},
        {LV_SYMBOL_FILE, "History", S_HISTORY},               {LV_SYMBOL_IMAGE, "Photos", S_PHOTOS},
        {LV_SYMBOL_VIDEO, "Timelapse", S_TIMELAPSE},
        {LV_SYMBOL_EYE_OPEN, "Details", S_DETAILS},           {LV_SYMBOL_EDIT, "Maintenance", S_MAINT},
        {LV_SYMBOL_SETTINGS, "Device control", S_CONTROLS},
        {LV_SYMBOL_SHUFFLE, "Move & extrude", S_MOVE},        {LV_SYMBOL_LIST, "Filaments", S_FILAMENTS},
        {LV_SYMBOL_BELL, "Alert people", S_PEOPLE},
        {LV_SYMBOL_BELL, "Activity", S_ACTIVITY},             {LV_SYMBOL_DOWNLOAD, "Costs", S_COSTS},
        {LV_SYMBOL_EYE_OPEN, "Display", S_DISPLAY},
        {LV_SYMBOL_VOLUME_MAX, "Sounds & units", S_SOUNDS},   {LV_SYMBOL_WIFI, "Printer & server", S_NETWORK},
        {LV_SYMBOL_OK, "Signed-in screens", S_DEVICES},
        {LV_SYMBOL_TINT, "Clean screen", S_COUNT},            {"?", "Help", S_COUNT + 1},
        {LV_SYMBOL_EYE_CLOSE, "Wake when near", S_PRESENCE}, {"i", "Print tips", S_TIPS}, {LV_SYMBOL_CHARGE, "Health", S_HEALTH}, {"i", "About", S_ABOUT}};
    int w = (1192 - 2 * 16) / 3;
    for (int i = 0; i < 24; i++) {
        if (!rows[i].name) continue;
        if (rows[i].s == S_PRESENCE && G.pres_state == PADDY_PSTATE_UNAVAILABLE) continue; /* no usable front camera: the setting is hidden */
        int x = PADX + (i % 3) * (w + 16), y = 120 + (i / 3) * 72; /* eight rows of 66 px, 6 px apart: they end at 690 */
        if (rows[i].s == S_COUNT + 1) btn(r, x, y, w, 66, NULL, 0, K_ICON, A_HELPLIST, 0, 0);
        else if (rows[i].s == S_COUNT) btn(r, x, y, w, 66, NULL, 0, K_ICON, A_CLEAN, 0, 0);
        else btn(r, x, y, w, 66, NULL, 0, K_ICON, A_GO, rows[i].s, 0);
        lab(r, rows[i].sym, 32, P.dim, x + 20, y + 17, 50, LV_TEXT_ALIGN_LEFT);
        lab(r, rows[i].s == S_PEOPLE && G.st.alerts_to[0] ? "Alerts" : rows[i].name, 32, P.text, x + 66, y + 16, w - 78, LV_TEXT_ALIGN_LEFT);
        if (rows[i].s == S_NETWORK && G.ota.state == PADDY_OTA_AVAILABLE && !G.view) {
            lv_obj_t *dd = dot(r, x + w - 40, y + 14, 18, P.warn);
            (void)dd;
        } else if (rows[i].s == S_NETWORK && G.st.firmware_new[0]) { /* a newer printer firmware is waiting */
            lv_obj_t *dd = dot(r, x + w - 40, y + 14, 18, P.warn);
            (void)dd;
        }
        if (rows[i].s == S_DEVICES && FT.pend_n > 0) {
            lv_obj_t *dd = dot(r, x + w - 40, y + 14, 18, P.warn);
            (void)dd;
        }
    }
}

static void sw_cb(lv_event_t *e);

static void half_toggle(lv_obj_t *r, int x, int y, const char *name, bool on, int which) {
    lv_obj_t *c = card(r, x, y, HW, 96);
    lab(c, name, 28, P.text, 24, 32, HW - 24 - 110 - 20, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *sw = lv_switch_create(c);
    lv_obj_set_size(sw, 110, 64);
    lv_obj_set_pos(sw, HW - 24 - 110, 16);
    if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, P.line, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, P.acc, (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, hx(0xffffff), LV_PART_KNOB);
    lv_obj_add_event_cb(sw, sw_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)which);
}

/* A page that is longer than the screen: the rows sit in a holder that scrolls up and down (the title and the rail stay). */
static lv_obj_t *scroll_page(lv_obj_t *r, int top) {
    lv_obj_t *sc = box(r, PADX, top, PW, 696 - top, P.bg, 0);
    lv_obj_set_style_bg_opa(sc, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sc, 0, 0);
    lv_obj_add_flag(sc, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(sc, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(sc, LV_SCROLLBAR_MODE_AUTO);
    return sc;
}


/* the page color and accent of a look without switching to it (for the Theme row's small pictures) */
static pal_t look_pal(int look) {
    const pal_t keep = P;
    const int kl = s_look, kd = s_dimmix;
    load_pal(look);
    pal_t r = P;
    P = keep; s_look = kl; s_dimmix = kd;
    return r;
}
/* A 76 x 56 picture of a theme in the chosen appearance: Pro is plain gray cards, Playful is peach with a navy outline and a face, Detailed is the navy
 * blue page with a wide top card and a progress bar. Six small shapes each; nothing is decoded. */
static void theme_thumb(lv_obj_t *b, int style) {
    const bool light = G.pf.theme == PADDY_TH_LIGHT || (G.pf.theme == PADDY_TH_AUTO && !paddy_look_is_dark(EFF_THEME()));
    const pal_t t = look_pal(paddy_look_for(style, light ? PADDY_TH_LIGHT : PADDY_TH_DARK, false));
    const int W = 68, H = 50;
    lv_obj_t *th = box(b, 10, 19, W, H, t.bg, style == PADDY_STYLE_PLAYFUL ? 14 : 8);
    lv_obj_set_style_border_width(th, 2, 0);
    lv_obj_set_style_border_color(th, style == PADDY_STYLE_PLAYFUL ? (light ? hx(0x2a2350) : hx(0x8a62a8)) : t.line, 0);
    lv_obj_remove_flag(th, LV_OBJ_FLAG_CLICKABLE);
    if (style == PADDY_STYLE_DETAILED) {
        box(th, 3, 3, W - 10, 18, t.card, 3); /* the wide job card */
        box(th, 3, 3, 3, 18, t.acc, 1);
        box(th, 3, 25, W - 10, 4, t.acc, 2); /* the progress bar */
        box(th, 3, 33, (W - 14) / 2, 9, t.card, 3);
        box(th, 3 + (W - 14) / 2 + 4, 33, (W - 14) / 2, 9, t.card, 3);
    } else if (style == PADDY_STYLE_PLAYFUL) {
        lv_obj_t *face = box(th, 15, 4, 30, 26, hx(0x9ff0dc), 9); /* the little character */
        v7_ring(face, 9, 11, 2, hx(0x2a2350), 0, true);
        v7_ring(face, 21, 11, 2, hx(0x2a2350), 0, true);
        box(face, 10, 18, 10, 2, hx(0x2a2350), 1);
        box(th, 3, 34, W - 10, 8, t.acc, 4);
    } else {
        box(th, 3, 3, 10, H - 10, t.rail, 3); /* the rail */
        box(th, 17, 3, W - 40, 22, t.card, 4);
        box(th, 17, 29, W - 40, 13, t.acc, 4);
        box(th, W - 20, 3, 14, H - 10, t.card2, 3); /* the status column */
    }
}

static void build_display(lv_obj_t *r) {
    top_sub(r, "Display", false);
    lv_obj_t *sc = scroll_page(r, 100);
    int y = 8;
    const int RH = 96, GAP = 18;
    lv_obj_t *c = card(sc, 0, y, PW, RH + 34); /* the line under Auto says what it follows, or that the camera is not there */
    lab(c, "Appearance", 28, P.text, 24, 30, 210, LV_TEXT_ALIGN_LEFT);
    {
        const bool cam = amb_camera_ok();
        lab(c, G.pf.theme == PADDY_TH_AUTO && !cam ? "Auto (camera not available)" : "Follows the room light", 22,
            G.pf.theme == PADDY_TH_AUTO && !cam ? P.warn : P.dim, 240, 94, PW - 240 - 24, LV_TEXT_ALIGN_RIGHT);
    }
    { /* Settings > Appearance: Dark, Light, or Auto (the room's brightness or the clock) */
        const int x0 = 240, tw = (PW - 24 - x0 - 2 * 28) / 3;
        for (int i = 0; i < 3; i++)
            btn(c, x0 + i * (tw + 28), 4, tw, 88, paddy_appearance_name(i), 30, G.pf.theme == i ? K_SEL : K_NORM, A_THEME, i, 0);
    }
    y += RH + 34 + GAP;
    c = card(sc, 0, y, PW, RH);
    lab(c, "Theme", 28, P.text, 24, 30, 210, LV_TEXT_ALIGN_LEFT);
    { /* Settings > Theme: Pro or Playful; each has a dark and a light palette */
        const int x0 = 240, tw = (PW - 24 - x0 - (PADDY_STYLE_COUNT - 1) * 28) / PADDY_STYLE_COUNT;
        for (int i = 0; i < PADDY_STYLE_COUNT; i++) {
            lv_obj_t *tb = btn(c, x0 + i * (tw + 28), 4, tw, 88, paddy_style_name(i), 30, G.pf.style == i ? K_SEL : K_NORM, A_STYLE, i, 0);
            theme_thumb(tb, i); /* a small picture of the theme, in the appearance now chosen, so the difference is plain */
            lv_obj_align(lv_obj_get_child(tb, 0), LV_ALIGN_RIGHT_MID, -8, 0);
            lv_obj_set_style_text_font(lv_obj_get_child(tb, 0), F(22), 0);
            lv_obj_set_width(lv_obj_get_child(tb, 0), tw - 88 - 8);
            lv_obj_set_style_text_align(lv_obj_get_child(tb, 0), LV_TEXT_ALIGN_CENTER, 0);
        }
    }
    y += RH + GAP;
    if (G.safe_style > 0) { /* started in safe mode after restarts: the saved theme was held back for this boot */
        char tt[48];
        snprintf(tt, sizeof tt, "Back to %s", paddy_style_name(G.safe_style)); /* only while in safe mode; Home never mentions it */
        btn(sc, 0, y, PW, 88, tt, 30, K_NORM, A_STYLE, G.safe_style, 0);
        y += 88 + GAP;
    }
    if (G.pf.theme == PADDY_TH_AUTO) { /* how Auto decides, Auto brightness and the dark hours */
        btn(sc, 0, y, PW, 88, "Auto settings", 30, K_NORM, A_GO, S_AUTO, 0);
        y += 88 + GAP;
    }
    /* Screen saver: after this long untouched, a dim clock that moves around. */
    lv_obj_t *i = card(sc, 0, y, PW, 150);
    lab(i, "Start the clock screen after", 28, P.text, 24, 6, PW - 48, LV_TEXT_ALIGN_LEFT);
    static const int mins[7] = {1, 2, 5, 10, 15, 30, 0};
    static const char *nm[7] = {"1 min", "2 min", "5 min", "10 min", "15 min", "30 min", "Never"};
    const int iw = (PW - 48 - 6 * 28) / 7;
    for (int k = 0; k < 7; k++)
        btn(i, 24 + k * (iw + 28), 42, iw, 88, nm[k], 22, G.pf.idle_min == mins[k] ? K_SEL : K_NORM, A_IDLE, mins[k], 0);
    y += 150 + GAP;
    /* Screen off: this long after the saver starts the backlight goes out (never while a print runs or an alert waits). */
    lv_obj_t *o = card(sc, 0, y, PW, RH);
    lab(o, "Screen off after", 28, P.text, 24, 32, 260, LV_TEXT_ALIGN_LEFT);
    static const int offs[4] = {0, 10, 30, 60};
    static const char *on_[4] = {"Never", "10 min", "30 min", "60 min"};
    const int ow = (PW - 24 - 290 - 24 - 3 * 28) / 4;
    for (int k = 0; k < 4; k++)
        btn(o, 290 + k * (ow + 28), 4, ow, 88, on_[k], 26, G.pf.off_min == offs[k] ? K_SEL : K_NORM, A_OFFMIN, offs[k], 0);
    y += RH + GAP;
    lv_obj_t *d = card(sc, 0, y, PW, RH);
    lab(d, "Saver brightness", 28, P.text, 24, 32, 260, LV_TEXT_ALIGN_LEFT);
    static const char *dn[3] = {"Low", "Medium", "High"};
    const int dw = (PW - 24 - 290 - 24 - 2 * 28) / 3;
    for (int k = 0; k < 3; k++)
        btn(d, 290 + k * (dw + 28), 4, dw, 88, dn[k], 28, paddy_dim_clamp(G.pf.dim) == k + 1 ? K_SEL : K_NORM, A_DIM, k + 1, 0);
    y += RH + GAP;
    if (paddy_look_is_detailed(s_look)) half_toggle(sc, 0, y, "Glow by status", G.pf.tint, 1); /* only the Detailed theme has the wash */
    half_toggle(sc, paddy_look_is_detailed(s_look) ? HW + 24 : 0, y, "Animations", G.pf.anim, 2);
    y += RH + GAP;
    lv_obj_t *cc = card(sc, 0, y, PW, RH); /* the front page shows the plate picture; the camera is one tap away, or always here */
    lab(cc, "Show camera on home", 28, P.text, 24, 32, 600, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *csw = lv_switch_create(cc);
    lv_obj_set_size(csw, 110, 64);
    lv_obj_set_pos(csw, PW - 24 - 110, 16);
    if (G.pf.cam_home) lv_obj_add_state(csw, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(csw, P.line, LV_PART_MAIN);
    lv_obj_set_style_bg_color(csw, P.acc, (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(csw, hx(0xffffff), LV_PART_KNOB);
    lv_obj_add_event_cb(csw, sw_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)4);
    y += RH + GAP;
    lv_obj_t *dc = card(sc, 0, y, PW, RH); /* the rail and the status column go calm after 15 s of a busy printer with no touch */
    lab(dc, "Dim side columns while active", 28, P.text, 24, 32, PW - 24 - 110 - 40, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *dsw = lv_switch_create(dc);
    lv_obj_set_size(dsw, 110, 64);
    lv_obj_set_pos(dsw, PW - 24 - 110, 14);
    if (G.pf.dim_cols) lv_obj_add_state(dsw, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(dsw, P.line, LV_PART_MAIN);
    lv_obj_set_style_bg_color(dsw, P.acc, (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(dsw, hx(0xffffff), LV_PART_KNOB);
    lv_obj_add_event_cb(dsw, sw_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)7);
}

/* ---------- Wake when someone is near (Settings, Wake when near; the front camera code is main/presence.c) ---------- */

#define PRESENCE_OPTIN "Uses the Tab5's front camera on the Tab5 only. Pictures are never saved or sent."

/* The server keeps this setting; every change made here is sent to it, and its answer comes back with the next state. */
static void presence_post(void) {
    char b[80];
    paddy_body_presence(b, sizeof b, G.pf.presence, G.pf.pres_level);
    G.pres_hold = true; /* a state already on its way carries the old value: keep ours for a few seconds */
    G.pres_hold_at = lv_tick_get();
    if (G.cb.post) G.cb.post(PADDY_API_COSTS_SET, b, G.cb.user);
}

static void stepper(lv_obj_t *p, int x, int y, int w, const char *val, int a, int step, int k);

/* Auto brightness and the dark hours go to the server the same way. */
static void ambient_post(void) {
    char b[96];
    paddy_body_ambient(b, sizeof b, G.pf.auto_bright, G.pf.dark_from, G.pf.dark_to);
    G.amb_hold = true;
    G.amb_hold_at = lv_tick_get();
    if (G.cb.post) G.cb.post(PADDY_API_COSTS_SET, b, G.cb.user);
}

/* Appearance > Auto settings: how Auto decides (the camera only) and Auto brightness. */
static void build_auto(lv_obj_t *r) {
    top_sub(r, "Auto appearance", false);
    bool is_auto = G.pf.theme == 2;
    lv_obj_t *c = card(r, PADX, 120, PW, 96);
    lab(c, "Auto brightness", 34, P.text, 28, 26, 600, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *sw = lv_switch_create(c);
    lv_obj_set_size(sw, 110, 64);
    lv_obj_set_pos(sw, PW - 28 - 110, 16);
    if (G.pf.auto_bright) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, P.line, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, P.acc, (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, hx(0xffffff), LV_PART_KNOB);
    lv_obj_add_event_cb(sw, sw_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)6);

    char st[160];
    lv_color_t sc = P.dim;
    if (!is_auto) snprintf(st, sizeof st, "Theme is not on Auto, so nothing here is used. Choose Auto on the Display screen.");
    else if (G.pres_state == PADDY_PSTATE_UNAVAILABLE) { snprintf(st, sizeof st, "No usable front camera. Auto stays Dark until the camera works."); sc = P.warn; }
    else if (G.pres_state == PADDY_PSTATE_RESTART) { snprintf(st, sizeof st, "Restart the Tab5 to start the camera. Auto stays Dark until then."); sc = P.warn; }
    else if (paddy_ui_ambient_live()) { snprintf(st, sizeof st, "Using the camera. The room reads as %s now.", paddy_look_is_dark(EFF_THEME()) ? "dark" : "light"); sc = P.text; }
    else snprintf(st, sizeof st, "Waiting for the first brightness readings. Auto stays Dark until then.");
    labw(r, st, 26, sc, PADX + 8, 236, PW - 16);
    char note[320];
    snprintf(note, sizeof note, "%s %s", PRESENCE_OPTIN,
             G.pf.presence ? "It reuses the pictures the camera already looks at for Wake when someone is near."
                           : "Wake when someone is near is off, so it takes one short look about every 45 seconds, only while Appearance is Auto.");
    labw(r, note, 24, P.dim, PADX + 8, 308, PW - 16);
    labw(r, G.st.has_ambient ? "The server keeps these settings. The web app shows the same ones."
                             : "This server does not keep these settings yet, so they are saved on this Tab5 only.",
         24, P.dim, PADX + 8, 436, PW - 16);
}

/* The Test screen needs the setting on and a camera that works. */
static bool presence_test_ok(void) { return G.pf.presence && G.pres_state == PADDY_PSTATE_READY; }

static void build_presence(lv_obj_t *r) {
    top_sub(r, "Wake when near", false);
    lv_obj_t *c = card(r, PADX, 120, PW, 176);
    lab(c, "Wake when someone is near", 32, P.text, 28, 26, PW - 28 - 110 - 40, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *sw = lv_switch_create(c);
    lv_obj_set_size(sw, 110, 64);
    lv_obj_set_pos(sw, PW - 28 - 110, 16);
    if (G.pf.presence) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, P.line, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, P.acc, (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, hx(0xffffff), LV_PART_KNOB);
    lv_obj_add_event_cb(sw, sw_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)5);
    labw(c, PRESENCE_OPTIN, 24, P.dim, 28, 100, PW - 56);

    lv_obj_t *l = card(r, PADX, 314, PW, 96);
    lab(l, "Sensitivity", 28, P.text, 24, 32, 260, LV_TEXT_ALIGN_LEFT);
    static const char *nm[3] = {"Low", "Medium", "High"};
    for (int k = 0; k < 3; k++)
        btn(l, 290 + k * ((PW - 290 - 24 - 56) / 3 + 28), 4, (PW - 290 - 24 - 56) / 3, 88, nm[k], 28, G.pf.pres_level == k + 1 ? K_SEL : K_NORM, A_PLEVEL, k + 1, 0);

    lv_obj_t *t = card(r, PADX, 428, PW, 96);
    lab(t, "Try it with a live motion bar", 28, P.text, 24, 32, PW - 24 - 240 - 40, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *tb = btn(t, PW - 24 - 240, 4, 240, 88, "Test it", 30, K_NORM, A_GO, S_PRESTEST, 0);
    if (!presence_test_ok()) disable(tb);

    const char *a = !G.pf.presence ? "Off. The camera is never started."
                    : G.pres_state == PADDY_PSTATE_RESTART ? "Restart the Tab5 to start the camera."
                    : "On. The camera looks about twice a second, only while the screen is off, dim or on the idle screen. It stops when the screen is on.";
    labw(r, a, 24, G.pf.presence && G.pres_state == PADDY_PSTATE_RESTART ? P.warn : P.dim, PADX + 8, 542, PW - 16);
    labw(r, G.st.has_presence ? "The server keeps this setting. The web app shows the same switch."
                              : "This server does not keep the setting yet, so it is saved on this Tab5 only.",
         24, P.dim, PADX + 8, 632, PW - 16);
}

/* The live bar: how much of what the camera sees has changed. It shows no picture and keeps none. */
static void ptest_update(void) {
    if (!G.pt_fill) return;
    int bar = G.motion_bar < 0 ? 0 : G.motion_bar > 100 ? 100 : G.motion_bar;
    const char *w;
    if (!presence_test_ok()) { w = "Turn on Wake when someone is near first."; bar = 0; }
    else if (!G.pt_seen) { w = "Starting the camera..."; bar = 0; }
    else if (bar >= 100) w = "Strong motion: the screen would wake";
    else if (bar >= G.motion_tick) w = "Small motion: the screen would glow";
    else w = "Quiet";
    lv_obj_set_width(G.pt_fill, bar * PW / 100 < 8 ? (bar ? 8 : 0) : bar * PW / 100);
    if (strcmp(lv_label_get_text(G.pt_word), w) != 0) lv_label_set_text(G.pt_word, w);
}

static void ptest_tick(lv_timer_t *t) {
    if (G.screen != S_PRESTEST) {
        lv_timer_delete(t);
        G.pt_timer = NULL;
        return;
    }
    ptest_update();
}

static void build_prestest(lv_obj_t *r) {
    top_sub(r, "Test it", false);
    labw(r, "Walk in front of the Tab5, or wave a hand.", 36, P.text, PADX + 8, 128, PW - 16);
    lv_obj_t *track = box(r, PADX, 200, PW, 96, P.card2, 28);
    G.pt_fill = box(track, 0, 0, 0, 96, P.acc, 28); /* no clip layer: the fill has the track's corners */
    int tx = (G.motion_tick > 0 ? G.motion_tick : 20) * PW / 100;
    G.pt_tick = box(track, tx - 3, 0, 6, 96, P.text, 0); /* where the screen starts to glow */
    G.pt_word = lab(r, "", 40, P.text, PADX + 8, 318, PW - 16, LV_TEXT_ALIGN_LEFT);
    labw(r, "Nothing is shown or kept. The bar shows how much of what the camera sees has changed. The line is where the screen starts to glow. A full bar wakes it.",
         24, P.dim, PADX + 8, 392, PW - 16);
    if (!G.pt_timer) G.pt_timer = lv_timer_create(ptest_tick, 200, NULL);
    ptest_update();
}

/* [-] value [+] */
static void stepper(lv_obj_t *p, int x, int y, int w, const char *val, int a, int step, int k) {
    btn(p, x, y, 88, 88, LV_SYMBOL_MINUS, 34, K_NORM, a, -step, k);
    lab(p, val, 32, P.text, x + 88, y + 24, w - 176, LV_TEXT_ALIGN_CENTER);
    btn(p, x + w - 88, y, 88, 88, LV_SYMBOL_PLUS, 34, K_NORM, a, step, k);
}

static void tz_text(char *out, size_t n, int tz_min) {
    int a = tz_min < 0 ? -tz_min : tz_min;
    if (tz_min == 0) snprintf(out, n, "UTC");
    else snprintf(out, n, "UTC%c%d:%02d", tz_min < 0 ? '-' : '+', a / 60, a % 60);
}

static void build_sounds(lv_obj_t *r) {
    top_sub(r, "Sounds & units", false);
    const int RH = 92, GAP = 12;
    int y = 124;
    lv_obj_t *s = card(r, PADX, y, PW, RH);
    lab(s, "Sounds", 30, P.text, 24, 32, 150, LV_TEXT_ALIGN_LEFT);
    static const char *snd[3] = {"Off", "Alerts", "All taps"};
    const int b3 = (PW - 24 - 180 - 24 - 2 * 28) / 3;
    for (int i = 0; i < 3; i++) /* Off is mute */
        btn(s, 180 + i * (b3 + 28), 4, b3, 88, snd[i], 30, G.pf.sound == i ? K_SEL : K_NORM, A_SOUND, i, 0);
    y += RH + GAP;
    lv_obj_t *vol = card(r, PADX, y, PW, RH);
    lab(vol, "Volume", 30, P.text, 24, 32, 150, LV_TEXT_ALIGN_LEFT);
    static const char *vn[3] = {"Low", "Mid", "High"};
    for (int i = 0; i < 3; i++)
        btn(vol, 180 + i * (b3 + 28), 4, b3, 88, vn[i], 30, paddy_volume_clamp(G.pf.volume) == i + 1 ? K_SEL : K_NORM, A_VOLUME, i + 1, 0);
    y += RH + GAP;
    bool qon = G.pf.quiet_on;
    lv_obj_t *q = card(r, PADX, y, PW, RH);
    lab(q, "Quiet hours", 28, P.text, 24, 32, 180, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *sw = lv_switch_create(q);
    lv_obj_set_size(sw, 110, 64);
    lv_obj_set_pos(sw, PW - 24 - 110, 16);
    if (qon) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, P.line, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, P.acc, (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, hx(0xffffff), LV_PART_KNOB);
    lv_obj_add_event_cb(sw, sw_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)3);
    if (qon) { /* from and to, between the name and the switch */
        char t[16];
        const int sx = 24 + 150, sw2 = (PW - sx - 110 - 24 - 28 - 28) / 2;
        snprintf(t, sizeof t, "%02d:00", G.pf.quiet_from);
        stepper(q, sx, 4, sw2, t, A_QHOUR, 1, 0);
        snprintf(t, sizeof t, "%02d:00", G.pf.quiet_to);
        stepper(q, sx + sw2 + 28, 4, sw2, t, A_QHOUR, 1, 1);
    }
    y += RH + GAP;
    lv_obj_t *u = card(r, PADX, y, HW, RH);
    lab(u, "Temperature", 26, P.text, 20, 32, 200, LV_TEXT_ALIGN_LEFT);
    if (G.have_state && G.st.temp_unit[0]) { /* the server decides (Settings, Display, Region and units); this screen follows it */
        lab(u, G.st.temp_unit[0] == 'F' ? "\xC2\xB0""F  server" : "\xC2\xB0""C  server", 26, P.dim, 220, 34, HW - 220 - 24, LV_TEXT_ALIGN_RIGHT);
    } else {
        btn(u, HW - 20 - 2 * 88 - 16, 2, 88, 88, "\xC2\xB0""C", 32, G.pf.units == PADDY_UNITS_C ? K_SEL : K_NORM, A_UNITS, PADDY_UNITS_C, 0);
        btn(u, HW - 20 - 88, 2, 88, 88, "\xC2\xB0""F", 32, G.pf.units == PADDY_UNITS_F ? K_SEL : K_NORM, A_UNITS, PADDY_UNITS_F, 0);
    }
    lv_obj_t *k = card(r, PADX + HW + 24, y, HW, RH);
    lab(k, "Clock", 28, P.text, 24, 32, 120, LV_TEXT_ALIGN_LEFT);
    if (G.have_state && G.st.has_clock24) {
        lab(k, G.st.clock24 ? "24 h  server" : "12 h  server", 26, P.dim, 150, 34, HW - 150 - 24, LV_TEXT_ALIGN_RIGHT);
    } else {
        btn(k, HW - 20 - 2 * 88 - 16, 2, 88, 88, "12 h", 28, !G.pf.clock24 ? K_SEL : K_NORM, A_CLOCK, 0, 0);
        btn(k, HW - 20 - 88, 2, 88, 88, "24 h", 28, G.pf.clock24 ? K_SEL : K_NORM, A_CLOCK, 1, 0);
    }
    y += RH + GAP;
    lv_obj_t *z = card(r, PADX, y, PW, RH);
    lab(z, "Time zone", 28, P.text, 24, 32, 180, LV_TEXT_ALIGN_LEFT);
    char tz[48];
    if (G.have_state && G.st.has_utc) { /* the server decides the zone: the clock, Ready at and quiet hours follow it */
        snprintf(tz, sizeof tz, "%s", G.st.zone_name[0] ? G.st.zone_name : G.st.zone);
        stepper(z, 24 + 180, 4, PW - 24 - 180 - 24, tz, A_SZONE, 1, 0);
    } else {
        tz_text(tz, sizeof tz, G.pf.tz_min);
        stepper(z, 24 + 180, 4, PW - 24 - 180 - 24, tz, A_TZ, 30, 0);
    }
    lab(r, "Alerts = printer events. All taps = every button. Quiet hours = errors only.", 22, P.dim, PADX + 8, y + RH + 8, PW - 16, LV_TEXT_ALIGN_LEFT);
}

/* ---------- Move and extrude ---------- */

static void build_move(lv_obj_t *r) {
    build_shell_v7(r, S_CONTROLS);
    bool ok = paddy_move_allowed(online_ok(), G.v.mode) && !G.view;
    const char *hint = paddy_move_hint(online_ok(), G.v.mode);
    v7_page_head(r, "Move & extrude", hint[0] ? hint : "Jog the toolhead and the bed", true);
    const int bw = 150, bh = 110, gap = 28, x0 = CX0, y0 = 140, st = G.jog;
    struct { const char *t; int c, row, mm; char ax; } d[] = {
        {"Y+", 1, 0, st, 'Y'}, {"X-", 0, 1, -st, 'X'}, {"X+", 2, 1, st, 'X'}, {"Y-", 1, 2, -st, 'Y'}};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = btn(r, x0 + d[i].c * (bw + gap), y0 + d[i].row * (bh + gap), bw, bh, d[i].t, 42, K_NORM, A_JOG, d[i].mm, d[i].ax);
        lv_obj_set_style_radius(b, rr(22), 0);
        if (!ok) disable(b);
    }
    lv_obj_t *hm = btn(r, x0 + (bw + gap), y0 + (bh + gap), bw, bh, LV_SYMBOL_HOME, 42, K_NORM, A_ASK, C_HOME, 0);
    lv_obj_set_style_radius(hm, rr(22), 0);
    if (!ok) disable(hm);
    const int colx = x0 + 3 * bw + 2 * gap + gap, colw = (CX0 + CW - colx - gap) / 2, gh = (3 * bh + 2 * gap - gap) / 2;
    lv_obj_t *zu = btn(r, colx, y0, colw, gh, "Z+", 42, K_NORM, A_JOG, st, 'Z');
    lv_obj_t *zd = btn(r, colx, y0 + gh + gap, colw, gh, "Z-", 42, K_NORM, A_JOG, -st, 'Z');
    lv_obj_t *eu = btn(r, colx + colw + gap, y0, colw, gh, "Extrude", 34, K_NORM, A_EXT, paddy_extrude_mm(st), 0);
    lv_obj_t *er = btn(r, colx + colw + gap, y0 + gh + gap, colw, gh, "Retract", 34, K_NORM, A_EXT, -paddy_extrude_mm(st), 0);
    lv_obj_set_style_radius(zu, rr(22), 0); lv_obj_set_style_radius(zd, rr(22), 0); lv_obj_set_style_radius(eu, rr(22), 0); lv_obj_set_style_radius(er, rr(22), 0);
    if (!ok) { disable(zu); disable(zd); disable(eu); disable(er); }
    const int sy = y0 + 3 * bh + 2 * gap + gap;
    lab(r, "Step", 30, P.dim, CX0 + 8, sy + 28, 100, LV_TEXT_ALIGN_LEFT);
    static const int steps[3] = {1, 10, 50};
    for (int i = 0; i < 3; i++) {
        char t[16];
        snprintf(t, sizeof t, "%d mm", steps[i]);
        lv_obj_t *sb = btn(r, CX0 + 130 + i * (184 + gap), sy, 184, 88, t, 34, G.jog == steps[i] ? K_SEL : K_NORM, A_JOGSTEP, steps[i], 0);
        lv_obj_set_style_radius(sb, rr(22), 0);
    }
    char hot[16], note[80];
    degs(hot, sizeof hot, 170);
    snprintf(note, sizeof note, "Extrude needs the nozzle at %s or hotter.", hot);
    lab(r, note, 24, P.dim, CX0 + 8, sy + 88 + 14, CW - 16, LV_TEXT_ALIGN_LEFT);
}

/* ---------- History and Maintenance ---------- */

static void loading_text(lv_obj_t *r, int state, const char *what) {
    char t[80];
    if (state == 3) snprintf(t, sizeof t, "Could not load %s. Check the server, then try again.", what);
    else snprintf(t, sizeof t, "Loading...");
    lab(r, t, 32, P.dim, PADX, 320, PW, LV_TEXT_ALIGN_CENTER);
}

static void stat_card(lv_obj_t *p, int x, int w, const char *label, const char *value) {
    lv_obj_t *c = card(p, x, 128, w, 128);
    lab(c, label, 28, P.dim, 0, 14, w, LV_TEXT_ALIGN_CENTER);
    lab(c, value, 56, P.text, 0, 50, w, LV_TEXT_ALIGN_CENTER);
}

static void build_history(lv_obj_t *r) {
    top_sub(r, "History", false);
    if (G.hist_state != 2) { loading_text(r, G.hist_state, "history"); return; }
    const paddy_hist_t *h = &G.hist;
    char t[32];
    int w = (PW - 2 * 28) / 3;
    snprintf(t, sizeof t, "%d", h->total_prints);
    stat_card(r, PADX, w, "Prints", t);
    paddy_hours_text(t, sizeof t, h->total_hours);
    stat_card(r, PADX + w + 28, w, "Print time", t);
    if (h->total_prints) snprintf(t, sizeof t, "%d%%", h->success_pct);
    else snprintf(t, sizeof t, "-");
    stat_card(r, PADX + 2 * (w + 28), w, "Succeeded", t);
    char wk[24], mo[24], line[120];
    paddy_hours_text(wk, sizeof wk, h->week_hours);
    paddy_hours_text(mo, sizeof mo, h->month_hours);
    snprintf(line, sizeof line, "Last 7 days: %d %s, %s   |   Last 30 days: %d %s, %s", h->week_prints, h->week_prints == 1 ? "print" : "prints", wk,
             h->month_prints, h->month_prints == 1 ? "print" : "prints", mo);
    labw(r, line, 24, P.dim, PADX + 8, 262, PW - 16);
    if (h->print_count == 0) {
        lab(r, "No prints yet. Finished prints show up here.", 32, P.dim, PADX + 8, 320, PW - 16, LV_TEXT_ALIGN_LEFT);
        return;
    }
    int n = h->print_count > 4 ? 4 : h->print_count;
    for (int i = 0; i < n; i++) {
        const paddy_print_t *p = &h->prints[i];
        int y = 304 + i * 94;
        lv_obj_t *c = card(r, PADX, y, PW, 76);
        lv_obj_t *pn = lab(c, p->name, 30, P.text, 26, 4, PW - 26 - 150 - 28 - 26, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(pn, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(pn, LV_OBJ_FLAG_USER_1);
        char ago[32], dur[24], sub[80];
        if (p->end > 0 && now_s() > 0) paddy_ago(ago, sizeof ago, p->end, now_s());
        else ago[0] = 0;
        paddy_dur_text(dur, sizeof dur, (p->seconds + 30) / 60);
        snprintf(sub, sizeof sub, "%s%s%s", ago, ago[0] ? "  |  " : "", dur);
        lab(c, sub, 24, P.dim, 26, 40, PW - 26 - 150 - 28 - 26, LV_TEXT_ALIGN_LEFT);
        bool done = !strcmp(p->result, "done");
        lv_obj_t *pill = box(c, PW - 26 - 150, 14, 150, 48, done ? P.ok : P.warn, LV_RADIUS_CIRCLE);
        lab(pill, done ? "Done" : !strcmp(p->result, "failed") ? "Failed" : "Stopped", 26, done ? hx(0x04230f) : hx(0x241800), 0, 8, 150, LV_TEXT_ALIGN_CENTER);
    }
}

static void build_maint(lv_obj_t *r) {
    top_sub(r, "Maintenance", false);
    if (G.hist_state != 2) { loading_text(r, G.hist_state, "maintenance"); return; }
    for (int i = 0; i < G.hist.maint_count; i++) {
        const paddy_maint_t *m = &G.hist.maint[i];
        int y = 124 + i * 108;
        lv_obj_t *c = card(r, PADX, y, PW, 90);
        lv_obj_t *mn = lab(c, m->name, 32, P.text, 26, 6, PW - 26 - 170 - 28 - 26, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(mn, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(mn, LV_OBJ_FLAG_USER_1);
        lv_color_t col = m->due ? P.err : m->soon ? P.warn : P.acc;
        lv_obj_t *bar = box(c, 26, 52, 380, 12, lv_color_mix(hx(0x808080), P.card, 90), 6);
        box(bar, 0, 0, 380 * paddy_maint_pct(m) / 100, 12, col, 6);
        char t[48];
        paddy_maint_line(m, t, sizeof t);
        lab(c, t, 24, m->due ? P.err : P.dim, 426, 42, PW - 426 - 170 - 28 - 26, LV_TEXT_ALIGN_LEFT);
        cbtn(c, PW - 26 - 170, 1, 170, 88, "Done", 32, m->due ? K_PRI : K_NORM, A_MDONE, i, 0);
    }
    labw(r, "Based on print hours. Intervals are suggestions; see Bambu's guide.", 22, P.dim, PADX + 8, 124 + G.hist.maint_count * 108 + 2, PW - 16);
}

/* ---------- Printer notices and Activity ---------- */

/* Settings > Health: one card per check, the worst first, a colored dot (green fine, amber needs a look, red needs fixing, gray nothing to check),
 * a one-line title and the cause and fix under it. The server does the checking (internal/health). */
/* About, in the Menu only: what Paddy is and one plain line about sponsoring it, with a QR code of the Sponsors page. A page you open, never a pop-up: nothing on the
 * status screens, the alerts or AI Watch, no timer, no counter. The Tab5 does not fetch the link: the QR is drawn here and a phone opens it. */
static void build_about(lv_obj_t *r) {
    top_sub(r, PS_ABOUT_TITLE, false);
    lv_obj_t *c = card(r, PADX, 128, PW, 450);
    lv_obj_t *t = labw(c, PS_ABOUT_LINE, 36, P.text, 36, 36, PW - 36 - 300 - 36 - 28);
    (void)t;
    lab(c, PS_ABOUT_URL, 24, P.dim, 36, 232, PW - 72, LV_TEXT_ALIGN_LEFT);
    labw(c, PS_ABOUT_SCAN, 24, P.dim, 36, 282, PW - 36 - 300 - 36 - 28);
    lab(c, PS_ABOUT_MAIPAI, 24, P.dim, 36, 362, PW - 72, LV_TEXT_ALIGN_LEFT); /* text only: AI Watch works with MaiPai Home */
    lab(c, PS_ABOUT_MAIPAI_URL, 24, P.dim, 36, 396, PW - 72, LV_TEXT_ALIGN_LEFT);
    paddy_guide_ui_qr(c, PW - 36 - 300, 40, 300, PS_ABOUT_URL);
    btn(r, PADX, 720 - 24 - 88, 420, 88, PS_ABOUT_CLOSE, 34, K_PRI, A_BACK, 0, 0);
}

static void build_health(lv_obj_t *r) {
    top_sub(r, "Health", false);
    const paddy_health_t *h = &FT.health;
    if (!h->loaded || h->count < 0) { loading_text(r, h->count < 0 ? 3 : 1, "Health"); return; }
    const char *head = !strcmp(h->status, "bad") ? "Something needs fixing before the next print" : !strcmp(h->status, "warn") ? "Something needs a look" : "All checks look good";
    lv_color_t hc = !strcmp(h->status, "bad") ? P.err : !strcmp(h->status, "warn") ? P.warn : P.ok;
    lv_obj_t *hl = lab(r, head, 30, hc, PADX + 8, 118, PW - 16, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(hl, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_add_flag(hl, LV_OBJ_FLAG_USER_1);
    int ord[PADDY_HEALTH_MAX];
    paddy_health_order(h, ord);
    for (int k = 0; k < 10 && ord[k] >= 0; k++) {
        const paddy_hrow_t *row = &h->rows[ord[k]];
        int x = PADX + (k % 2) * (HW + 24), y = 168 + (k / 2) * 106;
        lv_color_t dc = !strcmp(row->status, "bad") ? P.err : !strcmp(row->status, "warn") ? P.warn : !strcmp(row->status, "ok") ? P.ok : P.dim;
        lv_obj_t *c = card(r, x, y, HW, 88);
        dot(c, 22, 26, 22, dc);
        const int rtw = !strcmp(row->action, "light-on") && !G.view ? HW - 62 - 16 - 150 - 20 : HW - 62 - 16; /* a row with a button keeps its words left of it */
        lv_obj_t *t = lab(c, row->title, 26, P.text, 62, 8, rtw, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_t *sb = labw(c, row->sub, 22, P.dim, 62, 38, rtw);
        lv_obj_set_height(sb, 44);
        lv_label_set_long_mode(sb, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(t, LV_OBJ_FLAG_USER_1);
        lv_obj_add_flag(sb, LV_OBJ_FLAG_USER_1);
        if (!strcmp(row->action, "light-on") && !G.view) btn(c, HW - 16 - 150, 0, 150, 88, "Turn on", 26, K_PRI, A_LIGHT, 0, 0); /* one tap turns the chamber light on */
    }
}

__attribute__((unused)) static void build_notices(lv_obj_t *r) {
    top_sub(r, "Printer notices", false);
    if (G.st.alert_count == 0) {
        lab(r, "No notices.", 32, P.dim, PADX + 8, 140, 800, LV_TEXT_ALIGN_LEFT);
        return;
    }
    int n = G.st.alert_count > 4 ? 4 : G.st.alert_count;
    for (int i = 0; i < n; i++) {
        const paddy_notice_t *a = &G.st.alerts[i];
        int y = 128 + i * 142;
        lv_obj_t *c = card(r, PADX, y, PW, 130);
        lab(c, LV_SYMBOL_WARNING, 40, P.warn, 26, 22, 56, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *t = labw(c, a->text, 30, P.text, 100, 12, 1060);
        lv_obj_set_height(t, 80);
        lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
        char code[32];
        snprintf(code, sizeof code, "Code %s", a->code);
        lab(c, code, 26, P.dim, 100, 94, 900, LV_TEXT_ALIGN_LEFT);
    }
    if (G.st.alert_count > n) {
        char t[48];
        snprintf(t, sizeof t, "and %d more", G.st.alert_count - n);
        lab(r, t, 28, P.dim, PADX + 8, 128 + n * 142, 600, LV_TEXT_ALIGN_LEFT);
    }
}

static void build_photos(lv_obj_t *r) {
    top_sub(r, "Photos", false);
    if (G.snap_state != 2) { loading_text(r, G.snap_state, "photos"); return; }
    if (G.snap_n == 0) {
        labw(r, "No photos yet. Paddy takes one when a print finishes or fails.", 32, P.dim, PADX + 8, 140, PW - 16);
        return;
    }
    int n = G.snap_n > 6 ? 6 : G.snap_n;
    for (int i = 0; i < n; i++) {
        const paddy_snap_t *s = &G.snaps[i];
        const int pw2 = (PW - 28) / 2;
        int x = PADX + (i % 2) * (pw2 + 28), y = 128 + (i / 2) * 188;
        btn(r, x, y, pw2, 160, NULL, 0, K_ICON, A_PHOTO, i, 0);
        lab(r, LV_SYMBOL_IMAGE, 54, P.dim, x + 28, y + 52, 70, LV_TEXT_ALIGN_LEFT);
        char t[96], ago[32];
        paddy_snap_title(s, t, sizeof t);
        lv_obj_t *l = labw(r, t, 30, P.text, x + 116, y + 22, pw2 - 116 - 20);
        lv_obj_set_height(l, 76);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(l, LV_OBJ_FLAG_USER_1);
        int64_t at = paddy_snap_unix(s->when, G.pf.tz_min);
        if (at > 0 && now_s() > 0) paddy_ago(ago, sizeof ago, at, now_s());
        else ago[0] = 0;
        lab(r, ago, 26, P.dim, x + 116, y + 108, pw2 - 116 - 20, LV_TEXT_ALIGN_LEFT);
    }
}

static void build_activity(lv_obj_t *r) {
    top_sub(r, "Activity", false);
    if (G.audit_state != 2) { loading_text(r, G.audit_state, "activity"); return; }
    if (G.audit_n == 0) {
        labw(r, "Nothing yet. Pauses, stops and other changes show up here.", 32, P.dim, PADX + 8, 140, PW - 16);
        return;
    }
    int n = G.audit_n > 5 ? 5 : G.audit_n;
    for (int i = 0; i < n; i++) {
        const paddy_audit_t *e = &G.audit[i];
        int y = 128 + i * 110;
        lv_obj_t *c = card(r, PADX, y, PW, 92);
        char t[128], ago[32];
        snprintf(t, sizeof t, "%s %s", e->who, e->what);
        lv_obj_t *al = lab(c, t, 32, P.text, 26, 8, PW - 52, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(al, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(al, LV_OBJ_FLAG_USER_1);
        if (e->at > 0 && now_s() > 0) paddy_ago(ago, sizeof ago, e->at, now_s());
        else ago[0] = 0;
        lab(c, ago, 26, P.dim, 26, 52, 600, LV_TEXT_ALIGN_LEFT);
    }
}

/* The older feature screens inside the v7 shell: the rail and the status column are drawn, and the old content is laid out in the page area
 * (PADX and PW say where it starts and how wide it is). */
static bool shell_screen(int sc) {
    switch (sc) {
    case S_DETAILS: case S_DISPLAY: case S_PRESENCE: case S_PRESTEST: case S_AUTO: case S_HEALTH: case S_ABOUT: case S_TIPS: case S_NETWORK:
    case S_HISTORY: case S_MAINT: case S_ACTIVITY: case S_SOUNDS: case S_PHOTOS: case S_LIBRARY: case S_FIND: case S_PRINTERS: case S_PRINTER:
    case S_FILE: case S_QUEUE: case S_OBJECTS: case S_TIMELAPSE: case S_COSTS: case S_DEVICES: case S_PEOPLE: return true;
    default: return false;
    }
}
static void build_page_inner(lv_obj_t *r);
static void build_page(void) {
    lv_obj_t *r = G.root;
    if (shell_screen(G.screen)) {
        build_shell_v7(r, S_SETTINGS);
        s_padx = CX0;
        s_pw = CW;
        build_page_inner(r);
        s_padx = 44;
        s_pw = 1192;
        return;
    }
    build_page_inner(r);
}
static void build_page_inner(lv_obj_t *r) {
    G.pt_fill = G.pt_word = G.pt_tick = NULL; /* the Test screen's live bar, set again when it is built */
    switch (G.screen) {
    case S_HOME: if (G.st.view_only) build_home_cloud(r); else if (paddy_look_is_detailed(s_look)) build_home(r); else build_home_v7(r); break; /* Detailed is the first design's Home: one layout is built at a time, chosen here */
    case S_DETAILS: build_details(r); break;
    case S_CAMERA: build_camera(r); break;
    case S_CONTROLS: build_controls_v7(r); break;
    case S_FILAMENTS: build_filaments_v7(r); break;
    case S_SETTINGS: build_settings_v7(r); break;
    case S_SPEED: build_speed_v7(r); break;
    case S_FANS: build_fans_v7(r); break;
    case S_WHAT: build_help_v7(r); break;
    case S_FIRMWARE: build_firmware_v7(r); break;
    case S_DISPLAY: build_display(r); break;
    case S_PRESENCE: build_presence(r); break;
    case S_PRESTEST: build_prestest(r); break;
    case S_AUTO: build_auto(r); break;
    case S_HEALTH: build_health(r); break;
    case S_ABOUT: build_about(r); break;
    case S_TIPS: feat_build_tips(r); break;
    case S_NETWORK: feat_build_network(r); break;
    case S_MOVE: build_move(r); break;
    case S_HISTORY: build_history(r); break;
    case S_MAINT: build_maint(r); break;
    case S_NOTICES: build_messages_v7(r); break;
    case S_ACTIVITY: build_activity(r); break;
    case S_SOUNDS: build_sounds(r); break;
    case S_PHOTOS: build_photos(r); break;
    case S_LIBRARY: feat_build_library(r); break;
    case S_FIND: build_find(r); break;
    case S_WIFI: build_wifi_v7(r); break;
    case S_PRINTERS: feat_build_printers(r); break;
    case S_PRINTER: feat_build_printer(r); break;
    case S_FILE: feat_build_file(r); break;
    case S_QUEUE: feat_build_queue(r); break;
    case S_OBJECTS: feat_build_objects(r); break;
    case S_TIMELAPSE: feat_build_timelapse(r); break;
    case S_COSTS: feat_build_costs(r); break;
    case S_DEVICES: feat_build_devices(r); break;
    case S_PEOPLE: feat_build_people(r); break;
    default: build_home(r); break;
    }
}

/* ---------- overlays: confirm sheets ---------- */

static const struct { const char *t, *b, *ok; bool dng; } CONF[7] = {
    {"Pause the print?", "The toolhead parks and the heaters stay on. You can resume any time.", "Pause", false},
    {"Cancel this print?", "The print stops for good and cannot be resumed.", "Cancel print", true},
    {"Turn the heaters off?", "The print will fail if the nozzle or bed cools down.", "Turn off", true},
    {"Sign out this screen?", "You will need the PIN to use Paddy here again.", "Sign out", true},
    {"Move toward the bed?", "Make sure the plate is clear. The nozzle can hit the plate.", "Move", true},
    {"Home all axes?", "The toolhead and bed move to their start positions. Clear the plate first.", "Home", true},
    {"Update this screen?", "This screen restarts, back in about a minute. Keep the power on.", "Update", false}};

static void hold_tick(lv_timer_t *t) {
    (void)t;
    uint32_t el = lv_tick_elaps(G.hold_t0);
    if (G.hold.dead) { lv_timer_pause(t); return; }
    if (G.hold_bar) lv_obj_set_width(G.hold_bar, (G.hold_w ? G.hold_w : 420) * (int)(el > HOLD_MS ? HOLD_MS : el) / HOLD_MS);
    if (el >= HOLD_MS) {
        lv_timer_pause(G.hold_timer);
        G.sheet = SH_NONE;
        char b[64];
        paddy_body_cmd(b, sizeof b, "stop", NULL, 0, 0);
        if (G.cb.cmd) G.cb.cmd(b, G.cb.user);
        play(PADDY_TONE_WARNING); /* Stop was held */
        render(true);
    }
}

static void hold_cb(lv_event_t *e) {
    lv_event_code_t c = lv_event_get_code(e);
    if (c == LV_EVENT_PRESSING && G.hold_timer) {
        lv_indev_t *in = lv_indev_active();
        lv_point_t p;
        if (in) { lv_indev_get_point(in, &p); paddy_hold_feed(&G.hold, lv_tick_get(), p.x, p.y, true, NULL); }
        if (G.hold.dead) { lv_timer_pause(G.hold_timer); if (G.hold_bar) lv_obj_set_width(G.hold_bar, 0); } /* moved: the hold is cancelled */
    }
    if (c == LV_EVENT_PRESSED) {
        lv_indev_t *in = lv_indev_active();
        lv_point_t p = {0, 0};
        if (in) lv_indev_get_point(in, &p);
        paddy_hold_init(&G.hold);
        paddy_hold_feed(&G.hold, lv_tick_get(), p.x, p.y, true, NULL);
        G.hold_t0 = lv_tick_get();
        if (!G.hold_timer) G.hold_timer = lv_timer_create(hold_tick, 30, NULL);
        lv_timer_resume(G.hold_timer);
    } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
        paddy_hold_feed(&G.hold, lv_tick_get(), 0, 0, false, NULL);
        if (G.hold_timer) lv_timer_pause(G.hold_timer);
        if (G.hold_bar) lv_obj_set_width(G.hold_bar, 0);
    }
}

static void v7_info_sheet(lv_obj_t *l);
/* the keypad types in the unit on screen; the printer is always told degrees C (0 stays 0: heater off) */
static int hd_from_c(int c) { return c <= 0 ? 0 : G.pf.units == PADDY_UNITS_F ? (c * 9 + 2) / 5 + 32 : c; }
static int hd_to_c(int d) { return d <= 0 ? 0 : G.pf.units == PADDY_UNITS_F ? (d <= 32 ? 0 : ((d - 32) * 5 + 4) / 9) : d; }

__attribute__((noinline)) static void build_sheet(void) {
    lv_obj_t *l = G.sheet_l;
    use_pool(POOL_SHEET);
    lv_obj_clean(l);
    G.hold_bar = NULL;
    if (G.sheet == SH_NONE) {
        lv_obj_add_flag(l, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(l, LV_OBJ_FLAG_HIDDEN);
    if (G.sheet == SH_FEAT) { feat_build_sheet(l); return; }
    if (G.sheet == SH_MORE) { /* the rest of the controls: nothing is hidden, it is one tap further */
        lv_obj_t *mc = box(l, 160, 150, 960, 420, P.card, 32);
        lab(mc, "More", 54, P.text, 48, 36, 600, LV_TEXT_ALIGN_LEFT);
        btn(mc, 960 - 88 - 28, 24, 88, 88, LV_SYMBOL_CLOSE, 34, K_ICON, A_CLOSE, 0, 0);
        const struct { const char *t; int a, v; bool on; } it[6] = {
            {LV_SYMBOL_LOOP "  Speed", A_GO, S_CONTROLS, true}, {"?  Help", A_HELP, 0, true},
            {LV_SYMBOL_NEXT "  Skip part", A_GO, S_OBJECTS, skip_offered()}, {LV_SYMBOL_LIST "  Details", A_GO, S_DETAILS, true},
            {G.st.light ? LV_SYMBOL_POWER "  Light off" : LV_SYMBOL_POWER "  Light on", A_LIGHT, 0, true}, {LV_SYMBOL_LIST "  Filaments", A_GO, S_FILAMENTS, true}};
        for (int i = 0; i < 6; i++) {
            lv_obj_t *b2 = btn(mc, 48 + (i % 3) * 306, 140 + (i / 3) * 124, 290, 100, it[i].t, 32, K_NORM, it[i].a, it[i].v, 0);
            if (!it[i].on || (G.view && it[i].a == A_LIGHT)) disable(b2);
        }
        return;
    }
    if (G.sheet == SH_INFO) { v7_info_sheet(l); return; }
    if (G.sheet == SH_AI) { /* what AI Watch last saw: the verdict, how sure, when, how often, which AI */
        lv_obj_t *ac = box(l, 160, 100, 960, 520, P.card, 32);
        lab(ac, "AI Watch", 54, P.text, 48, 30, 700, LV_TEXT_ALIGN_LEFT);
        btn(ac, 960 - 88 - 28, 24, 88, 88, LV_SYMBOL_CLOSE, 34, K_ICON, A_CLOSE, 0, 0);
        /* the lines scroll when they do not fit: the verdict, how sure, when, how often, which AI, then the evidence in plain words and the AI's own sentence */
        lv_obj_t *sc = box(ac, 40, 112, 880, 296, P.card, 0);
        lv_obj_set_style_border_width(sc, 0, 0);
        lv_obj_add_flag(sc, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(sc, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(sc, LV_SCROLLBAR_MODE_AUTO);
        char ln[5][100], ev[4][100];
        paddy_ai_lines(&G.st, now_s(), ln);
        paddy_ai_evidence(&G.st, ev);
        int yy = 0;
        for (int i = 0; i < 5; i++) {
            if (!ln[i][0]) continue;
            lab(sc, ln[i], i == 0 ? 40 : 28, i == 0 ? P.text : P.dim, 8, yy, 840, LV_TEXT_ALIGN_LEFT);
            yy += i == 0 ? 62 : 44;
        }
        for (int i = 0; i < 4; i++) {
            if (!ev[i][0]) continue;
            lab(sc, ev[i], 28, P.dim, 8, yy, 840, LV_TEXT_ALIGN_LEFT);
            yy += 44;
        }
        if (G.st.watch_reason[0]) {
            lv_obj_t *rr = labw(sc, G.st.watch_reason, 28, P.text, 8, yy + 10, 840);
            lv_obj_update_layout(rr);
            yy += 10 + lv_obj_get_height(rr);
        }
        (void)yy;
        if (G.st.health[0]) btn(ac, 48, 424, 420, 80, "Health", 34, K_NORM, A_HLTH, 0, 0);
        btn(ac, G.st.health[0] ? 492 : 48, 424, G.st.health[0] ? 420 : 864, 80, "Close", 34, K_PRI, A_CLOSE, 0, 0);
        return;
    }
    if (G.sheet == SH_HEAT) { /* the mockup's temperature page as a centered sheet: Quick set and Off on the left, the typed value and a keypad on the right, Confirm at the top */
        bool bed = G.hk == 1;
        const int SW = 1280, SHH = 720, sx0 = 0, sy0 = 0; /* a full page, as in the mockup: nothing else is visible while it is open */
        lv_obj_t *hc = box(l, sx0, sy0, SW, SHH, P.bg, 0);
        lv_obj_t *tt = lab(hc, bed ? "Heatbed temperature" : "Nozzle temperature", 44, P.text, 40, 36, SW - 40 - 88 - 28 - 220 - 40, LV_TEXT_ALIGN_LEFT);
        lv_obj_set_style_text_font(tt, FB(42), 0);
        btn(hc, SW - 28 - 220 - 20 - 88, 24, 88, 88, LV_SYMBOL_CLOSE, 34, K_ICON, A_CLOSE, 0, 0);
        btn(hc, SW - 28 - 220, 24, 220, 88, "Confirm", 34, K_PRI, A_HSET, 0, 0);
        const int py = 124, ph = 556, lw = SW - 40 - 40 - 430 - 24; /* the left panel, then the keypad panel 430 wide */
        lv_obj_t *lp = box(hc, 40, py, lw, ph, P.card, 24);
        lab(lp, "Quick set", 26, P.dim, 24, 16, 300, LV_TEXT_ALIGN_LEFT);
        {   /* the materials (and Job when a print is loaded); the one that matches the value is highlighted */
            const ps_preset_t *pr = bed ? PS_PRESETS_BED : PS_PRESETS_NOZZLE;
            int np = bed ? (int)(sizeof PS_PRESETS_BED / sizeof PS_PRESETS_BED[0]) : (int)(sizeof PS_PRESETS_NOZZLE / sizeof PS_PRESETS_NOZZLE[0]);
            static const paddy_pinfo_t none;
            const paddy_pinfo_t *pi = pinfo_get();
            if (!pi->job[0] || strcmp(pi->job, G.st.job)) pi = &none;
            int jt = bed ? pi->job_bed_c : pi->job_nozzle_c;
            int shown = 0;
            const int bw = (lw - 48 - 14) / 2, bh = 80;
            for (int i = 1; i <= np; i++) { /* index 0 is Off: it has its own button below */
                bool job = i == np;
                if (job && jt <= 0) break;
                int t = job ? jt : pr[i].t;
                int x = 24 + (shown % 2) * (bw + 14), y = 56 + (shown / 2) * (bh + 12);
                bool sel = G.hv == t;
                lv_obj_t *cb = btn(lp, x, y, bw, bh, NULL, 0, sel ? K_SEL : K_NORM, A_HPRE, t, 0);
                lv_color_t fg = sel ? P.onacc : P.text;
                lab(cb, job ? PS_PRESET_JOB : pr[i].name, 28, fg, 18, (bh - 34) / 2, bw / 2, LV_TEXT_ALIGN_LEFT);
                char tv[16];
                paddy_temp_text(tv, sizeof tv, t, G.pf.units);
                lv_obj_t *tl = lab(cb, tv, 26, sel ? P.onacc : P.dim, bw / 2 - 6, (bh - 32) / 2, bw / 2 - 12, LV_TEXT_ALIGN_RIGHT);
                (void)tl;
                shown++;
            }
            lab(lp, "Off", 26, P.dim, 24, 56 + ((shown + 1) / 2) * (bh + 12) + 6, 300, LV_TEXT_ALIGN_LEFT);
            btn(lp, 24, 56 + ((shown + 1) / 2) * (bh + 12) + 44, lw - 48, 88, "Turn heater off", 30, G.hv == 0 ? K_SEL : K_NORM, A_HPRE, 0, 0);
        }
        lv_obj_t *kp = box(hc, SW - 40 - 430, py, 430, ph, P.card, 24);
        lv_obj_t *dsp = box(kp, 18, 18, 394, 100, P.card2, 18);
        char hvb[24];
        snprintf(hvb, sizeof hvb, "%d", G.hd);
        lv_obj_t *dl = lab(dsp, hvb, 64, P.text, 0, 12, 394 - 110, LV_TEXT_ALIGN_RIGHT);
        lv_obj_set_style_text_font(dl, FB(60), 0);
        lab(dsp, G.pf.units == PADDY_UNITS_F ? "\xC2\xB0""F" : "\xC2\xB0""C", 40, P.dim, 394 - 100, 26, 90, LV_TEXT_ALIGN_LEFT);
        for (int k = 0; k < 12; k++) {
            int col = k % 3, row = k / 3, x = 18 + col * (124 + 11), y = 18 + 100 + 12 + row * (88 + 10);
            if (k == 9) continue; /* the empty corner, as in the mockup */
            if (k == 11) { lv_obj_t *d = btn(kp, x, y, 124, 88, NULL, 0, K_NORM, A_HKEY, -1, 0); v7_icon(d, I_BACK, 40, 22, 44, P.text); continue; }
            int dg = k == 10 ? 0 : k + 1;
            char dn[2] = {(char)('0' + dg), 0};
            btn(kp, x, y, 124, 88, dn, 44, K_NORM, A_HKEY, dg, 0);
        }
        return;
    }
    lv_obj_t *card_ = box(l, 160, 150, 960, 420, P.card, 32);
    const char *t, *b;
    char buf[240];
    if (G.sheet == SH_STOP) {
        t = "Stop this print?";
        snprintf(buf, sizeof buf, "%.80s will stop at layer %d. This cannot be undone. Hold Stop to confirm.", G.st.job[0] ? jname() : "The print", G.st.layer);
        b = buf;
    } else {
        t = CONF[G.conf].t;
        b = CONF[G.conf].b;
    }
    lab(card_, t, 54, P.text, 48, 36, 780, LV_TEXT_ALIGN_LEFT);
    help_btn(card_, 960 - 88 - 28, 24);
    labw(card_, b, 34, P.dim, 48, 120, 860);
    if (G.sheet == SH_STOP) {
        btn(card_, 48, 290, 420, 100, "Keep printing", 34, K_PRI, A_CLOSE, 0, 0);
        lv_obj_t *h = btn(card_, 492, 290, 420, 100, "Hold to stop", 34, K_DNG, 99, 0, 0);
        lv_obj_t *bar = box(h, 0, 0, 0, 100, lv_color_mix(P.err, P.dngbg, 120), lv_obj_get_style_radius(h, 0)); /* no clip layer: the bar has the button's corners */
        lv_obj_move_to_index(bar, 0);
        G.hold_bar = bar;
        lv_obj_add_event_cb(h, hold_cb, LV_EVENT_ALL, NULL);
    } else {
        btn(card_, 48, 290, 420, 100, "Not now", 34, K_NORM, A_CLOSE, 0, 0);
        btn(card_, 492, 290, 420, 100, CONF[G.conf].ok, 34, CONF[G.conf].dng ? K_DNG : K_PRI, A_OKCONF, 0, 0);
    }
}

/* ---------- full-screen layer: offline, PIN pad, setup ---------- */

static void dots_blink_exec(void *o, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)o, (lv_opa_t)v, 0); }

/* The start-up picture: Wi-Fi is still connecting, or the link is up and the first state has not arrived yet.
 * A server that does not answer at all (link down after Wi-Fi was up) is the "Can't connect" screen instead. */
static bool splash_now(void) { /* the one steady start-up screen: for the start-up time budget, whatever the link does in between */
    uint32_t up = lv_tick_get() - G.boot_ms;
    return (G.show == PADDY_SHOW_NO_WIFI && up < PADDY_START_NO_WIFI_MS) || (G.show == PADDY_SHOW_SERVER_OFFLINE && !G.have_state && up < PADDY_START_SERVER_MS);
}

/* The mascot in a tinted ring with a small symbol badge saying what is wrong (or what is happening). The art is
 * never redrawn: the tone comes from the ring behind it. The ring pulses only when pulse is true (Animations on). */
static void halo_art(lv_obj_t *l, const char *sym, lv_color_t tone, bool pulse, int pose) {
    lv_obj_t *halo = holder(l, 640 - 120, 30, 240, 240);
    lv_obj_set_style_radius(halo, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(halo, tone, 0);
    lv_obj_set_style_bg_opa(halo, LV_OPA_20, 0);
    lv_obj_set_style_border_width(halo, 4, 0);
    lv_obj_set_style_border_color(halo, tone, 0);
    const lv_image_dsc_t *pd = pose >= 0 ? pose_get(pose) : NULL;
    if (paddy_look_is_playful(s_look)) { /* Playful: the drawn character says it, sad on a problem */
        v7_mascot(l, 640, 30 + 120, 200, pose == POSE_CONNECTING ? MOOD_THINK : MOOD_SAD);
    } else if (pd) { /* the pose says what is wrong by itself: no badge on it */
        pose_img(l, pd, 640 - 112, 30 + 120 - 112, 224, true);
    } else {
        mascot_img(l, &paddy_mascot_big, 640, 30 + (240 - (int)paddy_mascot_big.header.h) / 2, false);
        lv_obj_t *badge = box(l, 640 + 70, 30 + 240 - 84, 84, 84, tone, LV_RADIUS_CIRCLE);
        lab(badge, sym, 40, on_fill(tone), 0, 22, 84, LV_TEXT_ALIGN_CENTER);
    }
    if (pulse) {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, halo);
        lv_anim_set_exec_cb(&a, pulse_exec);
        lv_anim_set_values(&a, 0, 100);
        lv_anim_set_duration(&a, 2200);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);
    }
}

/* Three dots at y that blink while Animations are on and sit still when they are off. */
static void blink_dots(lv_obj_t *l, int y) {
    for (int i = 0; i < 3; i++) {
        lv_obj_t *d = dot(l, 640 - 50 + i * 40, y, 20, P.dim);
        if (G.pf.anim) {
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, d);
            lv_anim_set_exec_cb(&a, dots_blink_exec);
            lv_anim_set_values(&a, 50, 255);
            lv_anim_set_duration(&a, 600);
            lv_anim_set_reverse_duration(&a, 600);
            lv_anim_set_delay(&a, (uint32_t)i * 200);
            lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
            lv_anim_start(&a);
        }
    }
}

/* Centers what was built inside g as one group on the screen (top and bottom margins equal). */
static void center_group(lv_obj_t *g) {
    lv_obj_update_layout(g);
    int ymin = 100000, ymax = -100000;
    for (uint32_t i = 0; i < lv_obj_get_child_count(g); i++) {
        lv_obj_t *c = lv_obj_get_child(g, (int32_t)i);
        lv_area_t a;
        lv_obj_get_coords(c, &a);
        if (a.y1 < ymin) ymin = a.y1;
        if (a.y2 > ymax) ymax = a.y2;
    }
    if (ymax < ymin) return;
    int top = (PADDY_H - (ymax - ymin)) / 2;
    lv_obj_set_y(g, top - ymin);
}

static void build_offline(lv_obj_t *l) {
    char head[64], sub[96];
    paddy_offline_text(G.show, G.have_state ? &G.st : NULL, now_s(), head, sizeof head, sub, sizeof sub);
    lv_obj_t *g = holder(l, 0, 0, PADDY_W, PADDY_H); /* the icon, the title, the line and the button: one group, centered */
    if (splash_now()) { /* start-up: the mascot says hello while Wi-Fi connects and the first state arrives */
        lv_obj_set_style_bg_color(l, P.bg, 0);
        const lv_image_dsc_t *pd = pose_get(POSE_CONNECTING);
        if (paddy_look_is_playful(s_look)) v7_mascot(g, 640, 130, 220, MOOD_THINK);
        else if (pd) pose_img(g, pd, 640 - PADDY_POSE_PX / 2, 0, PADDY_POSE_PX, true);
        else mascot_img(g, &paddy_mascot_big, 640, 60, true);
        lab(g, "Paddy", 76, P.text, 0, 258, 1280, LV_TEXT_ALIGN_CENTER);
        /* one line that changes, on the same screen: Starting, then Joining Wi-Fi, then Reaching your printer */
        snprintf(head, sizeof head, "%s", G.show == PADDY_SHOW_NO_WIFI ? (lv_tick_get() - G.boot_ms < 1500 && !G.wifi_up ? "Starting" : "Joining Wi-Fi") : "Reaching your printer");
        snprintf(sub, sizeof sub, "Just a moment");
        lab(g, head, OFFLINE_HEAD_PX, P.dim, 0, 350, 1280, LV_TEXT_ALIGN_CENTER);
        G.off_sub = lab(g, sub, OFFLINE_SUB_PX, P.dim, 0, 462, 1280, LV_TEXT_ALIGN_CENTER);
        blink_dots(g, 580);
        center_group(g);
        return;
    }
    help_btn(l, 1148, 24);
    bool warn = G.show == PADDY_SHOW_WRONG_CODE;
    lv_color_t tone = warn ? P.warn : P.err;
    lv_obj_set_style_bg_color(l, page_wash(tone, 40), 0);
    const char *sym = (G.show == PADDY_SHOW_SERVER_OFFLINE || G.show == PADDY_SHOW_NO_WIFI) ? LV_SYMBOL_WIFI : warn ? LV_SYMBOL_WARNING : LV_SYMBOL_CLOSE;
    halo_art(g, sym, tone, G.pf.anim && !warn, warn ? POSE_FAILED : G.show == PADDY_SHOW_PRINTER_OFFLINE ? POSE_CONNECTING : POSE_OFFLINE);
    lab(g, head, OFFLINE_HEAD_PX, P.text, 0, 310, 1280, LV_TEXT_ALIGN_CENTER);
    G.off_sub = lab(g, sub, OFFLINE_SUB_PX, P.dim, 0, 420, 1280, LV_TEXT_ALIGN_CENTER);
    if (G.show != PADDY_SHOW_WRONG_CODE) blink_dots(g, 540);
    if (G.show == PADDY_SHOW_PRINTER_OFFLINE) {
        paddy_guide_facts_t gf;
        guide_facts(&gf);
        help_sync();
        paddy_guide_ui_how(g, 440, 588, 400, 90, &gf);
    }
    center_group(g);
}

/* The pairing screen: a code to match on a signed-in screen, or why pairing stopped. */
static void build_pair(lv_obj_t *l) {
    const paddy_pair_t *p = &G.pair;
    char head[64], sub[160];
    paddy_pair_text(p, head, sizeof head, sub, sizeof sub);
    lv_obj_set_style_bg_color(l, P.bg, 0);
    help_btn(l, 1148, 24);
    if (p->state == PADDY_PAIR_WAITING) {
        lab(l, head, 64, P.text, 0, 36, 1280, LV_TEXT_ALIGN_CENTER);
        int w = 200, gap = 28, x0 = (1280 - (4 * w + 3 * gap)) / 2;
        for (int i = 0; i < 4; i++) {
            lv_obj_t *c = box(l, x0 + i * (w + gap), 140, w, 260, P.card2, 32);
            char d[2] = {p->code[i] ? p->code[i] : ' ', 0};
            lab(c, d, PAIR_CODE_PX, P.text, 0, (260 - PAIR_CODE_PX) / 2 - 22, w, LV_TEXT_ALIGN_CENTER);
        }
        lv_obj_t *s = labw(l, sub, 40, P.dim, 240, 432, 800); /* breaks after the first sentence */
        lv_obj_set_style_text_align(s, LV_TEXT_ALIGN_CENTER, 0);
        blink_dots(l, 552);
        btn(l, 440, 600, 400, 88, "Use PIN instead", 34, K_OUT, A_USEPIN, 0, 0);
        return;
    }
    bool good = p->state == PADDY_PAIR_APPROVED;
    bool busy_ = p->state == PADDY_PAIR_IDLE || p->state == PADDY_PAIR_ASKING || good;
    lv_color_t tone = good ? P.ok : p->state == PADDY_PAIR_EXPIRED ? P.warn : busy_ ? P.acc : P.err;
    lv_obj_set_style_bg_color(l, page_wash(tone, 30), 0);
    const char *sym = good ? LV_SYMBOL_OK : busy_ ? LV_SYMBOL_REFRESH : p->state == PADDY_PAIR_DENIED ? LV_SYMBOL_CLOSE : LV_SYMBOL_WARNING;
    halo_art(l, sym, tone, G.pf.anim && busy_ && !good, -1);
    lab(l, head, OFFLINE_HEAD_PX, P.text, 0, 300, 1280, LV_TEXT_ALIGN_CENTER);
    lv_obj_t *s = labw(l, sub, OFFLINE_SUB_PX, P.dim, 140, 410, 1000);
    lv_obj_set_style_text_align(s, LV_TEXT_ALIGN_CENTER, 0);
    if (busy_) blink_dots(l, 560);
    if (good) return;
    if (busy_) {
        btn(l, 440, 600, 400, 88, "Use PIN instead", 34, K_OUT, A_USEPIN, 0, 0);
    } else {
        btn(l, 260, 600, 360, 88, "Try again", 34, K_PRI, A_PAIRRETRY, 0, 0);
        btn(l, 660, 600, 360, 88, "Use PIN instead", 34, K_OUT, A_USEPIN, 0, 0);
    }
}

static void pin_refresh(void) {
    int n = (int)strlen(G.pin);
    for (int i = 0; i < G.pin_dot_n; i++) {
        lv_obj_set_style_bg_color(G.pin_dots[i], i < n ? P.text : P.card2, 0);
    }
    if (G.pin_err_l) lv_label_set_text(G.pin_err_l, G.pin_busy ? "Signing in..." : G.pin_err);
    if (G.pin_err_l) lv_obj_set_style_text_color(G.pin_err_l, G.pin_busy ? P.dim : P.err, 0);
    if (G.pin_err_l) lv_obj_set_x(G.pin_err_l, G.pin_busy ? 116 : 64);
    if (G.pin_spin) {
        if (G.pin_busy) lv_obj_remove_flag(G.pin_spin, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(G.pin_spin, LV_OBJ_FLAG_HIDDEN);
    }
    if (G.pin_go) { /* the check key works once 6 digits are in and nothing is being sent */
        bool on = n >= 6 && !G.pin_busy;
        if (on) lv_obj_add_flag(G.pin_go, LV_OBJ_FLAG_CLICKABLE);
        else lv_obj_remove_flag(G.pin_go, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_opa(G.pin_go, on ? LV_OPA_COVER : LV_OPA_40, 0);
    }
}

static void build_pin(lv_obj_t *l) {
    char head[64], sub[96];
    (void)sub;
    paddy_offline_text(PADDY_SHOW_ENTER_PIN, NULL, 0, head, sizeof head, sub, sizeof sub);
    lv_obj_set_style_bg_color(l, P.bg, 0);
    help_btn(l, 1148, 24);
    lab(l, head, 72, P.text, 64, 150, 600, LV_TEXT_ALIGN_LEFT);
    labw(l, "The PIN shown when Paddy first started.", 40, P.dim, 64, 250, 600);
    G.pin_dot_n = 8;
    for (int i = 0; i < 8; i++) G.pin_dots[i] = dot(l, 64 + i * 56, 400, 34, P.card2);
    G.pin_err_l = labw(l, "", 32, P.err, 64, 470, 600);
    G.pin_spin = lv_spinner_create(l);
    lv_obj_remove_flag(G.pin_spin, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(G.pin_spin, 40, 40);
    lv_obj_set_pos(G.pin_spin, 64, 470);
    lv_spinner_set_anim_params(G.pin_spin, 1000, 90);
    lv_obj_set_style_arc_width(G.pin_spin, 5, LV_PART_MAIN);
    lv_obj_set_style_arc_width(G.pin_spin, 5, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(G.pin_spin, P.line, LV_PART_MAIN);
    lv_obj_set_style_arc_color(G.pin_spin, P.acc, LV_PART_INDICATOR);
    lv_obj_add_flag(G.pin_spin, LV_OBJ_FLAG_HIDDEN);
    btn(l, 64, 600, 560, 88, "Pair with a code instead", 32, K_OUT, A_USECODE, 0, 0);
    for (int i = 0; i < 12; i++) {
        int col = i % 3, row = i / 3;
        int x = 700 + col * 186, y = 124 + row * 142; /* below the ? button, which sits at the top right */
        char t[8];
        if (i < 9) {
            snprintf(t, sizeof t, "%d", i + 1);
            btn(l, x, y, 170, 128, t, 56, K_NORM, A_PIN, i + 1, 0);
        } else if (i == 9) {
            btn(l, x, y, 170, 128, LV_SYMBOL_BACKSPACE, 40, K_NORM, A_PINX, 0, 0);
        } else if (i == 10) {
            btn(l, x, y, 170, 128, "0", 56, K_NORM, A_PIN, 0, 0);
        } else {
            G.pin_go = btn(l, x, y, 170, 128, LV_SYMBOL_OK, 40, K_PRI, A_PINGO, 0, 0);
        }
    }
    pin_refresh();
}

/* Only the box that has the keyboard shows a cursor, and it blinks. LVGL starts its own blink only on a real focus
 * event, which never comes without an input group, so the cursor is drawn by style: it is invisible in every state
 * except FOCUSED + USER_1, and a timer toggles USER_1 on the focused box. Typing turns it solid for a moment. */
static lv_obj_t *s_focus_ta;
static lv_timer_t *s_blink;

static void blink_cb(lv_timer_t *t) {
    (void)t;
    if (!s_focus_ta) return;
    if (lv_obj_has_state(s_focus_ta, LV_STATE_USER_1)) lv_obj_remove_state(s_focus_ta, LV_STATE_USER_1);
    else lv_obj_add_state(s_focus_ta, LV_STATE_USER_1);
}

/* A screen redraw deletes the box. Forget it then, so the blink timer never touches freed memory. */
static void ta_delete_cb(lv_event_t *e) {
    if (lv_event_get_target(e) == (void *)s_focus_ta) s_focus_ta = NULL;
}

static void ta_typed_cb(lv_event_t *e) {
    lv_obj_t *ta = lv_event_get_target_obj(e);
    lv_obj_add_state(ta, LV_STATE_USER_1); /* solid while typing */
    if (s_blink) lv_timer_reset(s_blink);
}

static void style_cursor(lv_obj_t *ta) {
    /* hidden by default, in every state */
    lv_obj_set_style_border_width(ta, 0, LV_PART_CURSOR);
    lv_obj_set_style_bg_opa(ta, LV_OPA_TRANSP, LV_PART_CURSOR);
    lv_obj_set_style_anim_duration(ta, 0, LV_PART_CURSOR);
    /* a bar when focused and in the "on" half of the blink */
    lv_obj_set_style_border_width(ta, 4, LV_PART_CURSOR | LV_STATE_FOCUSED | LV_STATE_USER_1);
    lv_obj_set_style_border_side(ta, LV_BORDER_SIDE_LEFT, LV_PART_CURSOR | LV_STATE_FOCUSED | LV_STATE_USER_1);
    lv_obj_set_style_border_color(ta, P.acc, LV_PART_CURSOR | LV_STATE_FOCUSED | LV_STATE_USER_1);
    lv_obj_set_style_border_color(ta, P.acc, LV_STATE_FOCUSED);
    lv_obj_add_event_cb(ta, ta_typed_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(ta, ta_delete_cb, LV_EVENT_DELETE, NULL);
    if (!s_blink) s_blink = lv_timer_create(blink_cb, 530, NULL);
}

static void focus_ta(lv_obj_t *kb, lv_obj_t *ta) {
    if (s_focus_ta && s_focus_ta != ta) {
        lv_obj_remove_state(s_focus_ta, LV_STATE_FOCUSED | LV_STATE_USER_1);
    }
    lv_keyboard_set_textarea(kb, ta);
    lv_obj_add_state(ta, LV_STATE_FOCUSED | LV_STATE_USER_1);
    lv_textarea_set_cursor_pos(ta, LV_TEXTAREA_CURSOR_LAST);
    s_focus_ta = ta;
    if (s_blink) lv_timer_reset(s_blink);
}

static void ta_focus_cb(lv_event_t *e) {
    focus_ta(lv_event_get_user_data(e), lv_event_get_target_obj(e));
}

static lv_obj_t *field(lv_obj_t *l, const char *name, int y, const char *init, bool pw, lv_obj_t *kb) {
    lab(l, name, 26, P.dim, PADX, y, 800, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *ta = lv_textarea_create(l);
    lv_obj_set_pos(ta, PADX, y + 32);
    lv_obj_set_size(ta, 800, 60);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_password_mode(ta, pw);
    lv_textarea_set_text(ta, init);
    lv_obj_set_style_text_font(ta, F(32), 0);
    lv_obj_set_style_text_color(ta, P.text, 0);
    lv_obj_set_style_bg_color(ta, P.card, 0);
    lv_obj_set_style_border_color(ta, P.line, 0);
    lv_obj_set_style_radius(ta, 16, 0);
    style_cursor(ta);
    lv_obj_add_event_cb(ta, ta_focus_cb, LV_EVENT_CLICKED, kb);
    lv_obj_add_event_cb(ta, ta_focus_cb, LV_EVENT_FOCUSED, kb);
    return ta;
}

/* On-screen keyboard: letters with one Shift key (tap = next letter capital, tap twice = stays capital, tap again = off)
 * and one "?123" / "a-z" key that swaps letters and symbols. No hide key and no check mark: each screen has its own button. */
enum { KB_LOWER = LV_KEYBOARD_MODE_USER_1, KB_UPPER = LV_KEYBOARD_MODE_USER_2, KB_SYMS = LV_KEYBOARD_MODE_USER_3, KB_CAPS = LV_KEYBOARD_MODE_USER_4, KB_MORE = LV_KEYBOARD_MODE_SPECIAL };
#define KB_BS LV_SYMBOL_BACKSPACE
static const char *const kb_m_lower[] = {"q","w","e","r","t","y","u","i","o","p","\n","a","s","d","f","g","h","j","k","l","\n",
    "Shift","z","x","c","v","b","n","m",KB_BS,"\n","?123","@",":"," ",".","-","_",""};
static const char *const kb_m_upper[] = {"Q","W","E","R","T","Y","U","I","O","P","\n","A","S","D","F","G","H","J","K","L","\n",
    "SHIFT","Z","X","C","V","B","N","M",KB_BS,"\n","?123","@",":"," ",".","-","_",""};
static const char *const kb_m_caps[] = {"Q","W","E","R","T","Y","U","I","O","P","\n","A","S","D","F","G","H","J","K","L","\n",
    "CAPS","Z","X","C","V","B","N","M",KB_BS,"\n","?123","@",":"," ",".","-","_",""};
/* Page 2 holds numbers and the punctuation people type most; page 3 holds the rest (the layout phones use). */
static const char *const kb_m_syms[] = {"1","2","3","4","5","6","7","8","9","0","\n",
    "-","/",":",";","(",")","$","&","@","\"","\n","#+=",".",",","?","!","'",KB_BS,"\n","a-z"," ",".",""};
static const char *const kb_m_more[] = {"[","]","{","}","#","%","^","*","+","=","\n",
    "_","\\","|","~","<",">","`","\n","?123",".",",","?","!","'",KB_BS,"\n","a-z"," ",".",""};
static lv_buttonmatrix_ctrl_t kb_c[5][64];
static int s_shift; /* 0 off, 1 next letter, 2 stays on */
static uint32_t s_shift_t;

static void kb_build_ctrl(int slot, const char *const *m, bool lit) {
    int n = 0;
    for (int i = 0; m[i][0]; i++) {
        if (m[i][0] == '\n') continue;
        int w = 4;
        if (!strcmp(m[i], " ")) w = 12;
        else if (!strcmp(m[i], "?123") || !strcmp(m[i], "#+=") || !strcmp(m[i], "a-z") || !strcmp(m[i], KB_BS) || (m[i][0] == 'S' && m[i][1] == 'h') ||
                 !strcmp(m[i], "SHIFT") || !strcmp(m[i], "CAPS")) w = 6;
        kb_c[slot][n++] = (lv_buttonmatrix_ctrl_t)(w | ((lit && (!strcmp(m[i], "SHIFT") || !strcmp(m[i], "CAPS"))) ? LV_BUTTONMATRIX_CTRL_CHECKED : 0));
    }
}

static void kb_set_shift(lv_obj_t *kb, int st) {
    s_shift = st;
    lv_keyboard_set_mode(kb, st == 0 ? KB_LOWER : st == 1 ? KB_UPPER : KB_CAPS);
}

static void kb_press_cb(lv_event_t *e) {
    lv_obj_t *kb = lv_event_get_current_target_obj(e);
    uint32_t id = lv_buttonmatrix_get_selected_button(kb);
    if (id == LV_BUTTONMATRIX_BUTTON_NONE) return;
    const char *t = lv_buttonmatrix_get_button_text(kb, id);
    lv_obj_t *ta = lv_keyboard_get_textarea(kb);
    if (!t) return;
    if (!strcmp(t, "Shift") || !strcmp(t, "SHIFT") || !strcmp(t, "CAPS")) {
        uint32_t now = lv_tick_get();
        if (s_shift == 0) { kb_set_shift(kb, 1); s_shift_t = now; }
        else if (s_shift == 1 && now - s_shift_t < 500) kb_set_shift(kb, 2);
        else kb_set_shift(kb, 0);
        return;
    }
    if (!strcmp(t, "?123")) { lv_keyboard_set_mode(kb, KB_SYMS); return; }
    if (!strcmp(t, "#+=")) { lv_keyboard_set_mode(kb, KB_MORE); return; }
    if (!strcmp(t, "a-z")) { kb_set_shift(kb, s_shift); return; }
    if (!ta) return;
    if (!strcmp(t, KB_BS)) lv_textarea_delete_char(ta);
    else lv_textarea_add_text(ta, t);
    if (s_shift == 1 && (int)lv_keyboard_get_mode(kb) == (int)KB_UPPER) kb_set_shift(kb, 0);
}

static lv_obj_t *kb_create(lv_obj_t *l, int h) {
    static bool ready;
    lv_obj_t *kb = lv_keyboard_create(l);
    if (!ready) {
        kb_build_ctrl(0, kb_m_lower, false); kb_build_ctrl(1, kb_m_upper, true);
        kb_build_ctrl(2, kb_m_syms, false);  kb_build_ctrl(3, kb_m_caps, true);
        kb_build_ctrl(4, kb_m_more, false);
        ready = true;
    }
    lv_keyboard_set_map(kb, KB_LOWER, kb_m_lower, kb_c[0]);
    lv_keyboard_set_map(kb, KB_UPPER, kb_m_upper, kb_c[1]);
    lv_keyboard_set_map(kb, KB_SYMS, kb_m_syms, kb_c[2]);
    lv_keyboard_set_map(kb, KB_CAPS, kb_m_caps, kb_c[3]);
    lv_keyboard_set_map(kb, KB_MORE, kb_m_more, kb_c[4]);
    lv_obj_remove_event_cb(kb, lv_keyboard_def_event_cb);
    lv_obj_add_event_cb(kb, kb_press_cb, LV_EVENT_VALUE_CHANGED, NULL);
    s_shift = 0;
    lv_keyboard_set_mode(kb, KB_LOWER);
    lv_obj_set_size(kb, 1280, h);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_text_font(kb, F(30), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, P.card, 0);
    lv_obj_set_style_bg_color(kb, P.card2, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, P.acc, LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(kb, P.text, LV_PART_ITEMS);
    return kb;
}

static bool ta_filled(lv_obj_t *ta) {
    const char *t = ta ? lv_textarea_get_text(ta) : "";
    while (*t == ' ') t++;
    return *t != 0;
}

/* "Save and connect" stays greyed out until all three boxes have something in them. */
static void setup_check(void) {
    if (!G.save_btn || !G.ta_ssid || !G.ta_pass || !G.ta_srv) return;
    if (ta_filled(G.ta_ssid) && ta_filled(G.ta_pass) && ta_filled(G.ta_srv)) lv_obj_remove_state(G.save_btn, LV_STATE_DISABLED);
    else lv_obj_add_state(G.save_btn, LV_STATE_DISABLED);
}

static void setup_changed_cb(lv_event_t *e) {
    (void)e;
    setup_check();
}

static void build_setup(lv_obj_t *l) {
    lv_obj_set_style_bg_color(l, P.bg, 0);
    lv_obj_t *tt = lab(l, G.first_boot ? "Set up Paddy" : "Wi-Fi and server", 44, P.text, PADX, 24, 900, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_font(tt, FB(40), 0);
    lab(l, "Paddy talks only to the Paddy server in your home.", 24, P.dim, PADX, 70, 900, LV_TEXT_ALIGN_LEFT);
    mascot_img(l, &paddy_mascot_small, 1280 - PADX - 64, 24, false);
    lv_obj_t *kb = kb_create(l, 280);
    G.ta_ssid = field(l, "Wi-Fi name", 108, G.setup_ssid, false, kb);
    G.ta_pass = field(l, "Wi-Fi password", 204, "", true, kb);
    G.show_btn = btn(l, PADX + 668, 240, 128, 52, "Show", 26, K_NORM, A_SHOWPW, 0, 0);
    G.ta_srv = field(l, "Server address (for example 192.0.2.10:8080)", 300, G.setup_server, false, kb);
    focus_ta(kb, G.ta_ssid);
    G.save_btn = btn(l, 920, 156, 316, 88, "Save and connect", 32, K_PRI, A_SETUPSAVE, 0, 0);
    lv_obj_add_event_cb(G.ta_ssid, setup_changed_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(G.ta_pass, setup_changed_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(G.ta_srv, setup_changed_cb, LV_EVENT_VALUE_CHANGED, NULL);
    setup_check();
    G.found_btn = btn(l, 920, 254, 316, 88, "Use found server", 30, K_NORM, A_USEFOUND, 0, 0);
    if (!G.found[0]) lv_obj_add_flag(G.found_btn, LV_OBJ_FLAG_HIDDEN);
    if (!G.first_boot) btn(l, 920, 352, 316, 88, "Cancel", 30, K_OUT, A_SETUPCANCEL, 0, 0);
    G.status_l = lab(l, G.wifi_status, 24, P.dim, 920, 122, 316, LV_TEXT_ALIGN_LEFT);
}

/* ---------- render ---------- */

static uint32_t h32(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

static uint32_t root_key(void) {
    uint32_t h = 2166136261u;
    h = h32(h, (uint32_t)G.screen);
    h = h32(h, (uint32_t)G.v.mode);
    { paddy_v7_info_t v7; paddy_v7_classify(G.have_state ? &G.st : NULL, &G.v, G.show, !G.have_state, false, &v7); h = h32(h, (uint32_t)(v7.id + 1)); }
    h = h32(h, (uint32_t)(G.v.stage + G.home_page * 8));
    h = h32(h, (uint32_t)(G.v.sel_tray + 1));
    h = h32(h, (uint32_t)(G.fil_sel + 2));
    h = h32(h, (uint32_t)(G.overlays + G.hud_off * 2));
    h = h32(h, (uint32_t)EFF_THEME());
    h = h32(h, (uint32_t)G.pf.tint);
    h = h32(h, (uint32_t)G.pf.anim);
    h = h32(h, (uint32_t)G.pf.sound);
    h = h32(h, (uint32_t)G.show);
    h = h32(h, (uint32_t)(G.cam != NULL));
    h = h32(h, pose_bits());
    h = h32(h, (uint32_t)G.st.light);
    {
        paddy_chip_t cc; /* the filament chip redraws when what it says changes */
        chip_model(&cc);
        h = h32(h, (uint32_t)(cc.shown + cc.external * 2 + cc.known * 4 + cc.low * 8 + cc.short_ * 16 + (cc.slot + 1) * 32 + cc.remain * 512 + cc.need_g * 65536));
    }
    {   /* a new step redraws the stage line */
        uint32_t sh = 0;
        for (const char *sp = G.st.stage_word; *sp; sp++) sh = sh * 31u + (unsigned char)*sp;
        h = h32(h, sh);
    }
    h = h32(h, (uint32_t)G.touch + 1u + (G.v.nozzle_now > G.v.bed_now ? 8u : 0u)); /* and which of the two is the hotter: the ready card names it */ /* the reach-in rule changes the instruction rows */
    h = h32(h, (uint32_t)(paddy_temp_state(G.v.nozzle_now, G.v.nozzle_target) * 4 + paddy_temp_state(G.v.bed_now, G.v.bed_target) * 16 +
                          paddy_temp_state(G.v.chamber_now, (int)(G.st.chamber_target + 0.5)) * 64 + G.st.caps_chamber * 256));
    h = h32(h, (uint32_t)(paddy_heat_level(G.v.nozzle_now, G.v.nozzle_target, 250) * 9 + paddy_heat_level(G.v.bed_now, G.v.bed_target, 100) + 1000)); /* the picture's nozzle and bed colors */
    { int pc = G.st.percent < 0 ? 0 : G.st.percent > 100 ? 100 : G.st.percent, fxq = CW * pc / 100; h = h32(h, (uint32_t)(fxq <= CW - 296 + 24 ? 0 : fxq >= CW - 20 - 24 ? 1 : 2 + fxq / 8)); } /* the progress card's pill: redrawn when the fill edge enters, crosses or leaves it */
    h = h32(h, (uint32_t)thumb_state(G.st.job, G.st.plate)); /* the plate picture arriving redraws the cards that show it */
    h = h32(h, (uint32_t)(skip_offered() ? 1 : 0));
    {   /* the AI Watch chip redraws when its color or presence changes (its words follow live) */
        paddy_watch_chip_t wq;
        paddy_watch_chip(&G.st, G.v.mode, now_s(), &wq);
        h = h32(h, (uint32_t)(wq.shown * 3 + wq.level * 5));
    }
    {   /* the print card: its level, status and issue words, the instruction slots, the AI icon */
        paddy_pcard_t pk;
        paddy_printcard(&G.st, &G.v, 0, &pk);
        h = h32(h, (uint32_t)(pk.level * 7 + pk.ai * 13));
        for (const char *c = pk.status; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
        for (const char *c = pk.s1t; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
        for (const char *c = pk.s2t; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
        for (const char *c = pk.line1; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
        h = h32(h, (uint32_t)(G.st.light * 3 + G.sheet * 17));
        for (const char *c = G.st.health; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
    }
    {   /* the temperature indicators' labels and colors, and which spools the print uses */
        h = h32(h, (uint32_t)(paddy_temp_label(G.v.nozzle_now, G.v.nozzle_target) * 4 + paddy_temp_label(G.v.bed_now, G.v.bed_target) * 16));
        static const paddy_pinfo_t none;
        const paddy_pinfo_t *pq = pinfo_get();
        if (!pq->job[0] || strcmp(pq->job, G.st.job)) pq = &none;
        bool used[4], uk;
        paddy_fil_used(pq, &G.st, used, &uk);
        h = h32(h, (uint32_t)(uk * 32 + used[0] + used[1] * 2 + used[2] * 4 + used[3] * 8));
    }
    h = h32(h, (uint32_t)(G.heat.st[0] * 3 + G.heat.st[1] * 9)); /* which heater line is on the idle screen */
    {   /* print tips: the setting, and on the front page the words of the chip (they follow the bed target) */
        paddy_tip_t tq;
        h = h32(h, (uint32_t)(G.st.has_tips * 3 + G.st.tips_on * 5 + G.st.tips_hidden * 7));
        if (G.screen == S_HOME && tip_chip_model(&tq)) {
            char cs[48];
            paddy_tip_chip_text(&tq, G.st.bed_target, cs, sizeof cs);
            for (const char *c = cs; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
        }
    }
    h = h32(h, G.rev);
    h = h32(h, (uint32_t)(G.view + G.st.view_only * 2));
    h = h32(h, (uint32_t)G.jog);
    h = h32(h, (uint32_t)(G.pf.auto_bright * 3 + G.pf.dark_from * 5 + G.pf.dark_to * 7 + (G.screen == S_AUTO ? paddy_ui_ambient_live() * 11 + G.amb_want * 13 : 0)));
    h = h32(h, (uint32_t)(G.pf.units * 3 + G.pf.clock24 + G.pf.tz_min * 7 + G.pf.idle_min * 11 + G.pf.off_min * 5 + G.pf.dim * 17));
    h = h32(h, (uint32_t)(G.pf.quiet_on * 5 + G.pf.quiet_from * 31 + G.pf.quiet_to));
    h = h32(h, (uint32_t)(G.pf.presence * 3 + G.pf.pres_level * 5 + G.pres_state * 7 + G.st.has_presence * 11 + G.view * 13));
    h = h32(h, (uint32_t)G.st.alert_count);
    {
        paddy_guide_facts_t gf; /* what the guidance reads, so it redraws when any of it changes */
        guide_facts(&gf);
        h = h32(h, (uint32_t)(gf.online + gf.door * 2 + (gf.filament + 1) * 4 + (gf.layer < 4) * 16 + gf.cool * 32 + gf.doorcap * 64 + (gf.files + 2) * 128));
    }
    h = h32(h, G.st.job[0] ? (uint32_t)(unsigned char)G.st.job[0] : 0);
    h = h32(h, (uint32_t)(G.st.name[0] ? (unsigned char)G.st.name[0] : 0));
    if (G.screen == S_FILAMENTS || G.screen == S_NETWORK || G.screen == S_HOME) {
        h = h32(h, (uint32_t)G.st.tray_count);
        for (int i = 0; i < G.st.tray_count && G.screen == S_FILAMENTS; i++) {
            const paddy_tray_t *t = &G.st.trays[i];
            h = h32(h, (uint32_t)t->remain);
            h = h32(h, (uint32_t)t->active);
            for (const char *c = t->color; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
            for (const char *c = t->type; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
            h = h32(h, (uint32_t)t->humidity);
        }
        if (G.screen == S_FILAMENTS) h = h32(h, (uint32_t)(G.st.has_ext * 2 + ext_shown()));
    }
    if (G.screen == S_CONTROLS) {
        h = h32(h, (uint32_t)G.d.n); h = h32(h, (uint32_t)G.d.b); h = h32(h, (uint32_t)G.d.f); h = h32(h, (uint32_t)G.d.s);
        h = h32(h, (uint32_t)(G.v.nozzle_target * 7 + G.v.bed_target + G.st.fan_part * 13 + G.st.speed));
    }
    if (G.screen == S_NETWORK) {
        for (const char *c = G.st.firmware; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
        for (const char *c = G.st.wifi; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
        for (const char *c = G.server_label; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
        h = h32(h, (uint32_t)(G.ota.state * 101 + G.ota.pct));
        for (const char *c = G.ota.text; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
    }
    if (G.v.mode == PADDY_MODE_LOWFIL || G.v.mode == PADDY_MODE_RUNOUT) {
        for (const char *c = G.st.error; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
        for (const char *c = G.st.error_code; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
    }
    if (G.screen == S_NOTICES) {
        for (int i = 0; i < G.st.alert_count; i++)
            for (const char *c = G.st.alerts[i].text; *c; c++) h = h32(h, (uint32_t)(unsigned char)*c);
    }
    if (G.screen == S_MOVE || G.screen == S_HOME) h = h32(h, (uint32_t)(G.v.mode == PADDY_MODE_DONE || G.v.mode == PADDY_MODE_IDLE));
    return h;
}

static uint32_t full_key(void) {
    uint32_t h = 2166136261u;
    h = h32(h, (uint32_t)G.show);
    h = h32(h, (uint32_t)splash_now());
    h = h32(h, (uint32_t)G.setup);
    h = h32(h, (uint32_t)G.first_boot);
    h = h32(h, (uint32_t)EFF_THEME());
    h = h32(h, (uint32_t)G.pf.anim);
    h = h32(h, (uint32_t)(G.have_state ? G.st.name[0] : 0));
    h = h32(h, pose_bits());
    h = h32(h, (uint32_t)G.use_pin);
    h = h32(h, (uint32_t)G.pair.state);
    for (const char *s = G.pair.code; *s; s++) h = h32(h, (uint32_t)(unsigned char)*s);
    for (const char *s = G.pair.message; *s; s++) h = h32(h, (uint32_t)(unsigned char)*s);
    return h;
}

static void sync_camera(void) {
    bool want = G.show == PADDY_SHOW_NORMAL && !G.setup && !G.idle.saver &&
                ((G.screen == S_HOME && busy() && G.v.mode != PADDY_MODE_LOWFIL && G.v.mode != PADDY_MODE_RUNOUT) || G.screen == S_CAMERA);
    /* the stream is warmed up as soon as the home screen shows a running print, and kept for as long as the camera card is in the row */
    if (want != G.want_cam) {
        G.want_cam = want;
        G.cam_gaveup = false;
        G.cam_t0 = lv_tick_get();
        if (G.cb.camera) G.cb.camera(want, G.cb.user);
    }
}

static void rebuild_root(void) {
    use_pool(POOL_ROOT);
    G.nbind = 0;
    G.cam_prev = G.cam_full = NULL;
    G.rail_h = G.side_h = NULL;
    lv_obj_clean(G.root);
    load_pal(EFF_THEME());
    look_log();
    lv_obj_set_style_bg_color(G.root, tint_color(), 0);
    build_page();
    G.built_root = true;
    refresh_live();
}

static void render(bool force) {
    if (!G.root || ota_busy()) return;
    paddy_show_t sh = paddy_select_show(G.link, G.have_state ? &G.st : NULL);
    /* a printer that stops answering for a moment keeps the last screen (dimmed, with a small note) for PADDY_DOWN_GRACE_MS */
    if (sh == PADDY_SHOW_PRINTER_OFFLINE && (G.show == PADDY_SHOW_NORMAL || G.pr_pending)) {
        if (!G.pr_pending) { G.pr_pending = true; G.pr_at = lv_tick_get(); }
        if ((uint32_t)(lv_tick_get() - G.pr_at) < PADDY_DOWN_GRACE_MS) sh = PADDY_SHOW_NORMAL;
    } else if (sh != PADDY_SHOW_PRINTER_OFFLINE) {
        G.pr_pending = false;
    }
    if (G.link != PADDY_LINK_DOWN) G.wifi_up = true;
    if (sh == PADDY_SHOW_SERVER_OFFLINE && !G.wifi_up) sh = PADDY_SHOW_NO_WIFI; /* say nothing about the server until this screen's own Wi-Fi is up */
    if (sh != G.show) {
        G.show = sh;
    }
    if (G.have_state) derive_view();
    if (G.have_state && G.st.job[0] && G.v.mode != PADDY_MODE_IDLE) { /* prefetch the plate picture while a job runs, so the details page has it on first open; a miss that ended 30 s ago is asked for again */
        if (thumb_state(G.st.job, G.st.plate) == 3)
            for (int i = 0; i < PADDY_THUMB_SLOTS; i++)
                if (TH[i].name[0] && !TH[i].dsc && TH[i].plate == (G.st.plate < 1 ? 1 : G.st.plate) && !strcmp(TH[i].name, G.st.job) && lv_tick_elaps(TH[i].asked) > 30000) TH[i].name[0] = 0;
        (void)thumb_get(G.st.job, G.st.plate);
    }
    if (G.have_state && !G.d.touched) {
        G.d.n = G.v.nozzle_target; G.d.b = G.v.bed_target; G.d.f = G.st.fan_part; G.d.s = G.st.speed;
    }
    load_pal(EFF_THEME());
    look_log();
    uint32_t fk = full_key();
    bool full_changed = force || !G.built_full || fk != G.key_full;
    uint32_t rk = root_key();
    uint32_t sk = (uint32_t)(G.sheet * 17 + G.conf + 1 + (G.sheet == SH_STOP ? G.st.layer : 0) + (G.sheet == SH_HEAT ? G.hd * 7 + G.hv * 5 + G.hk * 3 : 0) + (G.sheet == SH_INFO ? G.info_page * 13 + thumb_state(G.st.job, G.st.plate) * 41 : 0) + (G.sheet == SH_MORE ? G.st.light + 2 * skip_offered() : 0) + FT.sheet_rev * 131);
    if (force || !G.built_root || rk != G.key_root) {
        G.key_root = rk;
        rebuild_root();
    } else {
        refresh_live();
    }
    if (force || !G.built_sheet || sk != G.key_sheet) {
        G.key_sheet = sk;
        build_sheet();
        G.built_sheet = true;
    }
    if (full_changed) {
        G.key_full = fk;
        lv_obj_clean(G.full_l);
        G.off_sub = NULL;
        G.pin_dot_n = 0;
        G.pin_err_l = G.found_btn = G.status_l = G.pin_go = G.pin_spin = NULL;
        G.ta_ssid = G.ta_pass = G.ta_srv = G.save_btn = G.show_btn = NULL;
        use_pool(POOL_FULL);
        if (!G.setup && G.show != PADDY_SHOW_NO_WIFI && G.show != PADDY_SHOW_SERVER_OFFLINE && G.show != PADDY_SHOW_WRONG_CODE &&
            G.show != PADDY_SHOW_PRINTER_OFFLINE && G.show != PADDY_SHOW_ENTER_PIN) {
            lv_obj_add_flag(G.full_l, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(G.full_l, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_opa(G.full_l, LV_OPA_COVER, 0);
            if (G.setup) build_setup(G.full_l);
            else if (G.show == PADDY_SHOW_ENTER_PIN) { if (G.use_pin) build_pin(G.full_l); else build_pair(G.full_l); }
            else build_offline(G.full_l);
        }
        G.built_full = true;
    }
    sync_camera();
    help_maybe_welcome();
    guide_tick();
}


/* ---------- the toast: the server's own words, for a few seconds ---------- */

static void toast_hide(lv_timer_t *t) {
    (void)t;
    if (G.toast_l) lv_obj_add_flag(G.toast_l, LV_OBJ_FLAG_HIDDEN);
    if (G.toast_timer) lv_timer_pause(G.toast_timer);
}

static void toast_init(void) {
    G.toast_l = box(lv_layer_top(), 90, 720 - 24 - 104, 1100, 104, hx(0x2a2a2c), 28);
    lv_obj_remove_flag(G.toast_l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(G.toast_l, LV_OBJ_FLAG_HIDDEN);
    G.toast_txt = lab(G.toast_l, "", 30, hx(0xffffff), 32, 14, 1036, LV_TEXT_ALIGN_LEFT);
    lv_obj_set_height(G.toast_txt, 76);
    lv_label_set_long_mode(G.toast_txt, LV_LABEL_LONG_MODE_WRAP);
    G.toast_timer = lv_timer_create(toast_hide, paddy_dialog_timeout_s(PADDY_DLG_TOAST) * 1000, NULL);
    lv_timer_pause(G.toast_timer);
}

/* ---------- cleaning mode: touch is off for 30 seconds ---------- */

#define CLEAN_MS 30000u

static void clean_set_text(void) {
    int32_t left = (int32_t)(G.clean_until - lv_tick_get());
    char t[8];
    snprintf(t, sizeof t, "%d", left <= 0 ? 0 : (int)((left + 999) / 1000));
    lv_label_set_text(G.clean_count, t);
}

static void clean_start(void) {
    G.clean_until = lv_tick_get() + CLEAN_MS;
    if (!G.clean_until) G.clean_until = 1;
    clean_set_text();
    lv_obj_remove_flag(G.clean_l, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(G.clean_l);
}

static void clean_init(void) {
    G.clean_l = holder(lv_layer_top(), 0, 0, PADDY_W, PADDY_H);
    lv_obj_add_flag(G.clean_l, LV_OBJ_FLAG_CLICKABLE); /* with no handler: it takes every touch */
    lv_obj_set_style_bg_color(G.clean_l, hx(0x0c0d10), 0);
    lv_obj_set_style_bg_opa(G.clean_l, LV_OPA_COVER, 0);
    lab(G.clean_l, "Cleaning mode", 72, hx(0xf5f6f8), 0, 110, PADDY_W, LV_TEXT_ALIGN_CENTER);
    G.clean_count = lab(G.clean_l, "30", 240, hx(0xf5f6f8), 0, 220, PADDY_W, LV_TEXT_ALIGN_CENTER);
    lab(G.clean_l, "Touch is off. Wipe the screen.", 40, hx(0xa6adb8), 0, 560, PADDY_W, LV_TEXT_ALIGN_CENTER);
    lv_obj_add_flag(G.clean_l, LV_OBJ_FLAG_HIDDEN);
}

/* ---------- the screen saver: a clock that roams, a dim backlight, then the screen off ---------- */
/* The Tab5 panel is an IPS LCD, so the risk is image retention (a faint ghost of what was lit for hours), not true OLED
 * burn-in. Same cure: never leave one picture lit. Stage 2 dims the backlight and shows a clock that hops to a new spot
 * every 30 to 60 seconds (paddy_saver_spot, with a short fade), a line saying "Tap to wake", and, while a print runs, its
 * one-line status. Stage 3 turns the backlight off. A touch wakes it and is used up by waking. */

#define SAVER_W 1000 /* wide enough for the far view while a print runs (the idle card is 820 wide, centered in it by SV_PAD); */
#define SV_CARD_W 820 /* the block (the clock above a card: status, time left, percent, bar, safety line) moves as one piece along a slow loop, once a minute */
#define SAVER_H 600
#define SV_DRIFT_X 100 /* the block roams up to this far sideways, and SV_DRIFT_Y up or down, hopping every minute or so */
#define SV_DRIFT_Y 40
#define SV_PAD 130           /* the idle card's text starts here: the card is centered in the wider block (90 + its 40 inner margin) */
#define SV_IW (SV_CARD_W - 80)
#define SV_CARD_Y 190

static void sync_camera(void);

/* The clock screen's sizes, for the real 1280x720 panel, readable from across a room: the time 170 px, the status word 100 px (80 only when a long
 * word needs it), the time left 130 px, the lines 48 px. Set each time (the fonts exist only after the saver first shows). */
static void saver_fonts(void) {
    lv_obj_set_style_text_font(G.saver_clock, F(150), 0);
    lv_obj_set_style_text_font(G.saver_ap, F(40), 0);
    lv_obj_set_style_text_font(G.saver_status, F(58), 0);
    lv_obj_set_style_text_font(G.saver_icon, F(58), 0);
    lv_obj_set_style_text_font(G.saver_time, F(56), 0);
    lv_obj_set_style_text_font(G.saver_pct, F(56), 0);
    lv_obj_set_style_text_font(G.saver_l1, F(36), 0);
    lv_obj_set_style_text_font(G.saver_l2, F(30), 0);
    lv_obj_set_style_text_font(G.saver_alert, F(30), 0);
    lv_obj_set_style_text_font(G.saver_hint, F(26), 0);
    lv_obj_set_style_text_font(G.saver_temps, F(30), 0);
    lv_obj_t *ls[] = {G.saver_temps, G.saver_status, G.saver_icon, G.saver_time, G.saver_pct, G.saver_l1, G.saver_l2, G.saver_alert, G.saver_hint};
    for (size_t i = 0; i < sizeof ls / sizeof ls[0]; i++) lv_obj_set_height(ls[i], LV_SIZE_CONTENT); /* made for 26 px: they grow to the new sizes */
}

/* The far view, while a print runs or warms up: no card, the whole block used. The status word with a dot, then "43% - 2h 22m left", then "Done at 10:32 PM",
 * every line large, and a full-width bar. The time of day is small in the corner. The block still roams (saver_place), so nothing stays lit in one spot. */
static void saver_layout_busy(const paddy_saver_t *sv, lv_color_t sc, bool dkl, bool alert) {
    lv_obj_add_flag(G.saver_card, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(G.saver_l1, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(G.saver_hint, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_font(G.saver_clock, F(38), 0);
    lv_obj_set_style_text_font(G.saver_ap, F(26), 0);
    lv_obj_set_style_text_font(G.saver_pct, F(86), 0);
    lv_obj_set_style_text_font(G.saver_time, F(86), 0);
    lv_obj_set_style_text_font(G.saver_l2, F(86), 0);
    lv_obj_set_style_text_font(G.saver_alert, F(38), 0);
    lv_obj_set_style_text_font(G.saver_status, F(130), 0);
    { /* the status in capitals, as on the web screen: PRINTING (plain ASCII; other letters stay as they are) */
        char u[64];
        snprintf(u, sizeof u, "%s", lv_label_get_text(G.saver_status));
        for (char *c = u; *c; c++) if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 'a' + 'A');
        lv_label_set_text(G.saver_status, u);
    }
    lv_obj_update_layout(G.saver_clock);
    lv_obj_update_layout(G.saver_ap);
    const int cw = lv_obj_get_width(G.saver_clock), aw = lv_obj_get_width(G.saver_ap);
    lv_obj_set_pos(G.saver_clock, SAVER_W - cw - aw - 12, 0);
    lv_obj_set_pos(G.saver_ap, SAVER_W - aw, 12);
    const int sx = 92, avail = SAVER_W - sx - (cw + aw + 24);
    lv_obj_update_layout(G.saver_status);
    if (lv_obj_get_width(G.saver_status) > avail) { lv_obj_set_style_text_font(G.saver_status, F(100), 0); lv_obj_update_layout(G.saver_status); }
    if (lv_obj_get_width(G.saver_status) > avail) { lv_obj_set_style_text_font(G.saver_status, F(72), 0); lv_obj_update_layout(G.saver_status); }
    if (lv_obj_get_width(G.saver_status) > avail) { lv_obj_set_style_text_font(G.saver_status, F(60), 0); lv_obj_update_layout(G.saver_status); }
    if (lv_obj_get_width(G.saver_status) > avail) { lv_obj_set_style_text_font(G.saver_status, F(52), 0); lv_obj_update_layout(G.saver_status); }
    lv_obj_set_pos(G.saver_status, sx, 0);
    if (alert) { /* a pulsing icon in the dot's place */
        lv_obj_set_style_text_font(G.saver_icon, F(86), 0);
        lv_obj_set_pos(G.saver_icon, 0, 14);
        lv_obj_add_flag(G.saver_dot, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(G.saver_dot, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(G.saver_dot, 52, 52);
        lv_obj_set_style_radius(G.saver_dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_pos(G.saver_dot, 0, 44);
    }
    /* "43%" in the state's color, then "- 2h 22m left" */
    int m = rem_min();
    char tl[40];
    if (sv->kind == PADDY_SV_WARMING) snprintf(tl, sizeof tl, "- warming up");
    else if (m <= 0) snprintf(tl, sizeof tl, "- time left unknown");
    else if (m >= 60) snprintf(tl, sizeof tl, "- %dh %02dm left", m / 60, m % 60);
    else snprintf(tl, sizeof tl, "- %dm left", m);
    lv_label_set_text(G.saver_time, tl);
    lv_obj_set_style_text_color(G.saver_time, dkl ? hx(0xf2f4f7) : P.text, 0);
    lv_obj_remove_flag(G.saver_time, LV_OBJ_FLAG_HIDDEN);
    lv_obj_update_layout(G.saver_pct);
    lv_obj_set_pos(G.saver_pct, 0, 180);
    lv_obj_set_pos(G.saver_time, lv_obj_get_width(G.saver_pct) + 30, 180);
    lv_obj_set_width(G.saver_time, SAVER_W - lv_obj_get_width(G.saver_pct) - 30);
    /* "Done at 10:32 PM" (warming: the step, or "Ready by") */
    char fa[64];
    paddy_done_at(fa, sizeof fa, now_s(), m, G.pf.tz_min, G.pf.clock24);
    char l3[100];
    if (sv->kind == PADDY_SV_WARMING) { const char *by = strstr(sv->line2, "Ready by"); snprintf(l3, sizeof l3, "%s", by ? sv->line2 : sv->line1); char *d = strstr(l3, " \xC2\xB7"); if (d) *d = 0; }
    else snprintf(l3, sizeof l3, "%s", m > 0 ? fa : "");
    lv_label_set_text(G.saver_l2, l3);
    lv_obj_set_style_text_color(G.saver_l2, dkl ? hx(0xd0d4db) : P.dim, 0);
    lv_obj_set_style_text_align(G.saver_l2, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_pos(G.saver_l2, 0, 300);
    lv_obj_set_width(G.saver_l2, SAVER_W);
    /* the bar across the whole block */
    lv_obj_set_size(G.saver_bar, SAVER_W, 34);
    lv_obj_set_style_radius(G.saver_bar, 17, 0);
    lv_obj_set_pos(G.saver_bar, 0, 440);
    lv_obj_set_height(G.saver_fill, 34);
    lv_obj_set_style_radius(G.saver_fill, 17, 0);
    lv_obj_set_width(G.saver_fill, SAVER_W * (sv->pct < 0 ? 0 : sv->pct > 100 ? 100 : sv->pct) / 100);
    lv_obj_set_pos(G.saver_alert, 0, 488);
    lv_obj_set_width(G.saver_alert, SAVER_W);
    lv_obj_set_pos(G.saver_temps, 0, 534);
    lv_obj_set_pos(G.saver_job, 0, 568);
    lv_obj_set_width(G.saver_job, SAVER_W);
    lv_obj_set_style_text_align(G.saver_job, LV_TEXT_ALIGN_LEFT, 0);
}

/* The idle card's pieces go back to their own sizes after a far view. */
static void saver_layout_idle(void) {
    lv_obj_remove_flag(G.saver_card, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(G.saver_l1, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(G.saver_hint, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(G.saver_dot, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(G.saver_dot, 22, 22);
    lv_obj_set_style_radius(G.saver_dot, 11, 0);
    lv_obj_set_size(G.saver_bar, SV_IW, 26);
    lv_obj_set_style_radius(G.saver_bar, 13, 0);
    lv_obj_set_height(G.saver_fill, 26);
    lv_obj_set_style_radius(G.saver_fill, 13, 0);
    lv_obj_set_width(G.saver_time, SAVER_W);
    lv_obj_set_width(G.saver_alert, SAVER_W);
    lv_obj_set_pos(G.saver_job, SV_PAD, SV_CARD_Y + 334);
    lv_obj_set_width(G.saver_job, SV_IW);
    lv_obj_set_style_text_align(G.saver_job, LV_TEXT_ALIGN_CENTER, 0);
}

static void saver_refresh(void) {
    char t[24], ap[3];
    saver_fonts();
    paddy_clock_big(t, sizeof t, ap, now_s(), G.pf.tz_min, G.pf.clock24);
    lv_label_set_text(G.saver_clock, t);
    lv_label_set_text(G.saver_ap, ap);
    lv_obj_update_layout(G.saver_clock);
    lv_obj_update_layout(G.saver_ap);
    int cw = lv_obj_get_width(G.saver_clock), aw = lv_obj_get_width(G.saver_ap), cx0 = (SAVER_W - cw - aw - 14) / 2; /* the clock sits in the middle of the block */
    lv_obj_set_pos(G.saver_clock, cx0, 0);
    lv_obj_set_pos(G.saver_ap, cx0 + cw + 14, 78);
    /* the status word, the time left, the lines, the bar: from the one place (paddy_saver_card) */
    paddy_pcard_t pc;
    paddy_saver_t sv;
    paddy_printcard_u(&G.st, &G.v, now_s(), G.pf.units, &pc);
    paddy_saver_card(&G.st, &G.v, &pc, now_s(), rem_min(), G.pf.tz_min, G.pf.clock24, G.pf.units, &sv);
    bool offline = G.show != PADDY_SHOW_NORMAL;
    if (offline) { memset(&sv, 0, sizeof sv); snprintf(sv.line1, sizeof sv.line1, "%s", PS_SAVER_OFFLINE); }
    static const uint32_t col[] = {0xb4bac4, 0x5aa0ff, 0xffb347, 0x7fc4ee, 0xffb347, 0x5fdc94, 0xff6b6b}; /* brighter than the old greys: legible from 3 meters */
    lv_color_t sc = sv.level == PADDY_PC_OK ? hx(col[sv.kind]) : hx(0xfff1e0);
    const bool dkl = s_look == PADDY_LOOK_DARK; /* the clock screen keeps its own near-black greys in Pro dark only; the other three follow their palette */
    paddy_v7_info_t v7i;
    v7_info(&v7i);
    if (!offline) sc = v7_tone(v7i.tone); /* the same words and color as the front page */
    lv_label_set_text(G.saver_status, offline ? "" : v7i.title);
    lv_obj_set_style_text_color(G.saver_status, sc, 0);
    lv_obj_set_style_text_color(G.saver_clock, dkl ? hx(0xf2f4f7) : P.text, 0); /* Pro light and Playful keep their own page color: the clock and the card follow it */
    lv_obj_set_style_text_color(G.saver_ap, dkl ? hx(0xb4bac4) : P.dim, 0);
    lv_obj_set_style_text_color(G.saver_time, dkl ? hx(0xe8eaf0) : P.text, 0);
    lv_obj_set_style_text_color(G.saver_l2, dkl ? hx(0xaeb3c0) : P.dim, 0);
    lv_obj_set_style_text_color(G.saver_hint, dkl ? hx(0x7c828c) : P.dim, 0);
    lv_obj_set_style_bg_color(G.saver_bar, dkl ? hx(0x2c2c2f) : P.card2, 0);
    lv_obj_set_style_bg_color(G.saver_card, dkl ? hx(0x141416) : P.card, 0);
    {   /* the temperatures and the link, one line */
        char a1[16], a2[16], tl[80];
        degs(a1, sizeof a1, G.v.nozzle_now);
        degs(a2, sizeof a2, G.v.bed_now);
        snprintf(tl, sizeof tl, "Nozzle %s    Bed %s    Wi-Fi %s", a1, a2, offline ? "off" : "ok");
        lv_label_set_text(G.saver_temps, tl);
        lv_obj_set_style_text_color(G.saver_temps, dkl ? hx(0x9aa0aa) : P.dim, 0);
        lv_obj_set_pos(G.saver_temps, SV_PAD, SV_CARD_Y + 268);
    }
    lv_obj_set_style_text_font(G.saver_status, F(58), 0);
    lv_obj_update_layout(G.saver_status);
    if (lv_obj_get_width(G.saver_status) > SV_IW - 100) { /* a long word from the server: shrink only as far as it needs */
        lv_obj_set_style_text_font(G.saver_status, F(44), 0);
        lv_obj_update_layout(G.saver_status);
    }
    if (sv.time && !offline && lv_obj_get_width(G.saver_status) > SV_IW - 200 - 24) { /* the percentage sits at the right: a long word steps down so they never meet */
        lv_obj_set_style_text_font(G.saver_status, F(44), 0);
        lv_obj_update_layout(G.saver_status);
    }
    const int sy = SV_CARD_Y + 26;
    int iw = (sv.level != PADDY_PC_OK && !offline) ? 72 : 0;
    lv_obj_set_pos(G.saver_status, SV_PAD + iw, sy);
    if (iw) { /* an alert: a pulsing icon beside the word, and the screen tinted */
        lv_obj_remove_flag(G.saver_icon, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(G.saver_icon, SV_PAD, sy);
        lv_obj_set_style_text_color(G.saver_icon, sv.level == PADDY_PC_ERROR ? hx(0xff8a8a) : hx(0xffb35c), 0);
        if (G.saver_lvl != (int)sv.level) {
            lv_anim_delete(G.saver_icon, pc_opa_exec);
            lv_obj_set_style_opa(G.saver_icon, 255, 0);
            anim_loop(G.saver_icon, pc_opa_exec, 70, 255, sv.level == PADDY_PC_ERROR ? 900 : 1600, 0); /* nothing moves when Animations is off */
        }
    } else {
        lv_obj_add_flag(G.saver_icon, LV_OBJ_FLAG_HIDDEN);
        lv_anim_delete(G.saver_icon, pc_opa_exec);
    }
    G.saver_lvl = offline ? 0 : (int)sv.level;
    lv_obj_set_style_bg_color(G.saver_l, !dkl ? (sv.level == PADDY_PC_ERROR && !offline ? P.errbg : sv.level == PADDY_PC_WARN && !offline ? P.warnbg : P.bg)
                              : sv.level == PADDY_PC_ERROR && !offline ? hx(0x2b0b0b) : sv.level == PADDY_PC_WARN && !offline ? hx(0x2a1800) : hx(0x0b0c0f), 0);
    const bool busy_ = sv.time && !offline;
    if (busy_) {
        char d[24];
        fmt_min(d, sizeof d, rem_min());
        lv_label_set_text(G.saver_time, d);
        lv_obj_remove_flag(G.saver_time, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(G.saver_time, SV_PAD, SV_CARD_Y + 132);
        char pt[8];
        snprintf(pt, sizeof pt, "%d%%", sv.pct < 0 ? 0 : sv.pct > 100 ? 100 : sv.pct);
        lv_label_set_text(G.saver_pct, pt);
        lv_obj_set_style_text_color(G.saver_pct, sc, 0);
        lv_obj_update_layout(G.saver_pct);
        lv_obj_set_pos(G.saver_pct, SAVER_W - SV_PAD - lv_obj_get_width(G.saver_pct), SV_CARD_Y + 20);
        lv_obj_remove_flag(G.saver_pct, LV_OBJ_FLAG_HIDDEN);
    } else { lv_obj_add_flag(G.saver_time, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(G.saver_pct, LV_OBJ_FLAG_HIDDEN); }
    if (busy_ && sv.kind == PADDY_SV_WARMING) { /* warming: the bed's numbers share the "Ready by" row, at the right */
        lv_label_set_text(G.saver_l1, sv.line1);
        lv_obj_set_style_text_font(G.saver_l1, F(34), 0);
        lv_obj_set_style_text_align(G.saver_l1, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_style_text_color(G.saver_l1, hx(0xaeb3c0), 0);
    } else {
        lv_label_set_text(G.saver_l1, busy_ ? "" : sv.line1);
        lv_obj_set_style_text_font(G.saver_l1, F(42), 0);
        lv_obj_set_style_text_align(G.saver_l1, LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_set_style_text_color(G.saver_l1, hx(0xd0d4db), 0);
    }
    char l2[100];
    snprintf(l2, sizeof l2, "%s", sv.line2);
    if (busy_ && sv.kind != PADDY_SV_WARMING && !strncmp(l2, "Ready by", 8)) { char *dot_ = strstr(l2, " \xC2\xB7"); if (dot_) *dot_ = 0; } /* the percent is big on its own: "Ready by 11:06 PM" only */
    lv_label_set_text(G.saver_l2, l2);
    lv_obj_set_pos(G.saver_l1, SV_PAD, busy_ ? SV_CARD_Y + 150 : SV_CARD_Y + 100);
    lv_obj_set_pos(G.saver_l2, SV_PAD, busy_ ? SV_CARD_Y + 160 : SV_CARD_Y + 160);
    lv_obj_set_width(G.saver_l2, SV_IW);
    lv_obj_set_style_text_align(G.saver_l2, busy_ ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0); /* beside the time left, as the mockup's meta row */
    lv_obj_set_pos(G.saver_bar, SV_PAD, SV_CARD_Y + 104);
    const bool hot_ = G.touch == PADDY_TOUCH_HOT;
    lv_label_set_text(G.saver_alert, offline ? "" : sv.alert[0] ? sv.alert : (hot_ && G.v.mode != PADDY_MODE_IDLE) ? LV_SYMBOL_WARNING "  Do not touch inside" : ""); /* the safety line stays while it is hot */
    lv_obj_set_pos(G.saver_alert, SV_PAD, SV_CARD_Y + 214);
    lv_obj_set_style_text_color(G.saver_alert, !dkl ? P.dngtx : sv.level == PADDY_PC_OK ? hx(0xff9a90) : sv.level == PADDY_PC_ERROR ? hx(0xff9a9a) : hx(0xffb35c), 0);
    lv_obj_set_pos(G.saver_hint, SV_PAD, SAVER_H - 32);
    lv_obj_set_style_text_align(G.saver_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(G.saver_hint, SV_IW);
    bool bar = sv.bar && !offline;
    if (bar) lv_obj_remove_flag(G.saver_bar, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(G.saver_bar, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(G.saver_fill, sc, 0);
    lv_obj_set_style_bg_color(G.saver_dot, offline ? hx(0x7c828c) : sc, 0);
    lv_obj_update_layout(G.saver_pct);
    lv_obj_set_pos(G.saver_dot, lv_label_get_text(G.saver_pct)[0] ? SAVER_W - SV_PAD - lv_obj_get_width(G.saver_pct) - 38 : SAVER_W - SV_PAD - 22, SV_CARD_Y + 38);
    lv_label_set_text(G.saver_job, busy_ && G.st.job[0] && !offline ? G.st.job : "");
    lv_obj_set_style_text_color(G.saver_job, dkl ? hx(0x9aa0aa) : P.dim, 0);
    lv_obj_set_width(G.saver_fill, SV_IW * (sv.pct < 0 ? 0 : sv.pct > 100 ? 100 : sv.pct) / 100);
    /* the sleeping mascot only keeps company when there is nothing else to say */
    bool quiet = sv.kind == PADDY_SV_READY && sv.level == PADDY_PC_OK && !sv.line2[0] && !sv.line1[0];
    if (paddy_look_is_playful(s_look) && !G.saver_pm && G.saver_blk) { /* Playful: the sleeping character (closed eyes, a floating z), made the first time it is needed, dimmed like the rest */
        v7_mascot(G.saver_blk, SAVER_W / 2, SV_CARD_Y + 188, 90, MOOD_SLEEP);
        G.saver_pm = lv_obj_get_child(G.saver_blk, (int32_t)lv_obj_get_child_count(G.saver_blk) - 1);
        lv_obj_set_style_opa(G.saver_pm, LV_OPA_50, 0);
        lv_obj_remove_flag(G.saver_pm, LV_OBJ_FLAG_CLICKABLE);
    }
    const bool play = paddy_look_is_playful(s_look) && G.saver_pm;
    if (G.saver_pm) { if (quiet && play) lv_obj_remove_flag(G.saver_pm, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(G.saver_pm, LV_OBJ_FLAG_HIDDEN); }
    if (play) { if (G.saver_pose) lv_obj_add_flag(G.saver_pose, LV_OBJ_FLAG_HIDDEN); if (G.saver_mi) lv_obj_add_flag(G.saver_mi, LV_OBJ_FLAG_HIDDEN); }
    else if (G.saver_pose) { if (quiet) lv_obj_remove_flag(G.saver_pose, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(G.saver_pose, LV_OBJ_FLAG_HIDDEN); }
    else if (G.saver_mi) { if (quiet) lv_obj_remove_flag(G.saver_mi, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(G.saver_mi, LV_OBJ_FLAG_HIDDEN); }
    if (busy_) saver_layout_busy(&sv, sc, dkl, sv.level != PADDY_PC_OK);
    else saver_layout_idle();
}

static void saver_place(void) {
    /* the whole block drifts once a minute around the middle of the screen, as the mockup's 90 s loop does: up to 100 px sideways (left, right, middle, in turn: any two hops that follow each other, or skip one, are 100 px or more apart) and 40 px up or down,
     * never closer than 40 px to an edge (the block is tall, so the vertical room is what the margin leaves) */
    static const int dx[6] = {-SV_DRIFT_X, SV_DRIFT_X, 0, -SV_DRIFT_X, SV_DRIFT_X, 0}, dy[6] = {-SV_DRIFT_Y * 3 / 4, -SV_DRIFT_Y, SV_DRIFT_Y * 3 / 4, SV_DRIFT_Y, -SV_DRIFT_Y / 4, SV_DRIFT_Y / 2};
    int hop = (int)(G.saver_hop % 6);
    int x = (PADDY_W - SAVER_W) / 2 + dx[hop], y = (PADDY_H - SAVER_H) / 2 + dy[hop];
    if (x < 40) x = 40;
    if (x > PADDY_W - SAVER_W - 40) x = PADDY_W - SAVER_W - 40;
    if (y < 40) y = 40;
    if (y > PADDY_H - SAVER_H - 40) y = PADDY_H - SAVER_H - 40;
    lv_obj_set_pos(G.saver_blk, x, y);
}

static void fade_exec(void *o, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)o, (lv_opa_t)v, 0); }

/* Hop to the next spot: fade out, move, fade in. */
static void saver_hop(void) { /* a few pixels, at once: a fade would flash the whole screen */
    G.saver_hop++;
    G.saver_hop_at = lv_tick_get() + paddy_saver_hop_ms(G.saver_hop);
    saver_place();
}

/* The saver's backlight: the Saver brightness setting, or 15 percent when small motion lifted a screen that was off. */
static int saver_dim_pct(void) { return G.saver_pdim ? PADDY_PRESENCE_DIM_PCT : paddy_dim_pct(G.pf.dim); }

static void presence_sync(void);

static void saver_set_stage(int stage) {
    G.saver_stage = stage;
    G.idle.stage = (paddy_screen_t)stage;
    if (stage == PADDY_SCREEN_OFF) {
        lv_obj_add_flag(G.saver_blk, LV_OBJ_FLAG_HIDDEN); /* nothing is lit: black, and the backlight off */
        bl_set(0);
    } else if (stage == PADDY_SCREEN_DIM) {
        lv_obj_remove_flag(G.saver_blk, LV_OBJ_FLAG_HIDDEN);
        bl_set(saver_dim_pct());
    }
}

static void saver_show(void) {
    G.idle.saver = true;
    G.have_motion = false; /* motion from before this saver says nothing about who is near now */
    G.saver_pdim = false;
    G.saver_hop = 0; /* every saver starts at the same first spot and then roams */
    G.saver_hop_at = lv_tick_get() + paddy_saver_hop_ms(0);
    lv_anim_delete(G.saver_blk, fade_exec);
    lv_obj_set_style_opa(G.saver_blk, 255, 0);
    saver_place();
    saver_refresh();
    lv_obj_add_flag(G.root, LV_OBJ_FLAG_HIDDEN); /* nothing under it needs drawing, so its animations cost nothing */
    lv_obj_remove_flag(G.saver_l, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(G.saver_l);
    saver_set_stage(PADDY_SCREEN_DIM);
    sync_camera(); /* nobody is watching the picture: stop the stream */
    presence_sync(); /* the front camera may start looking for someone */
}

static void saver_hide(void) {
    G.idle.saver = false;
    G.idle.stage = PADDY_SCREEN_FULL;
    G.saver_stage = PADDY_SCREEN_FULL;
    G.saver_waking = false;
    paddy_gest_quiet(&G.gest, lv_tick_get());
    G.saver_pdim = false;
    lv_anim_delete(G.saver_blk, fade_exec);
    lv_obj_add_flag(G.saver_l, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(G.root, LV_OBJ_FLAG_HIDDEN);
    bl_set(full_pct());
    sync_camera();
    presence_sync(); /* the screen is on: the front camera stops */
}

/* The first touch wakes the screen and is used up by it: the saver layer takes the press, so no button under it
 * sees the touch, and the layer goes away only when the finger lifts. */
static void saver_touch(lv_event_t *e) {
    lv_event_code_t c = lv_event_get_code(e);
    if (c == LV_EVENT_PRESSED) {
        bl_set(full_pct());
        G.saver_waking = true;
    } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
        if (G.saver_waking) {
            paddy_idle_touch(&G.idle);
            saver_hide();
        }
    }
}

static void saver_init(void) {
    G.saver_l = holder(lv_layer_top(), 0, 0, PADDY_W, PADDY_H);
    lv_obj_add_flag(G.saver_l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(G.saver_l, hx(0x000000), 0);
    lv_obj_set_style_bg_opa(G.saver_l, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(G.saver_l, saver_touch, LV_EVENT_ALL, NULL);
    G.saver_blk = holder(G.saver_l, 0, 0, SAVER_W, SAVER_H);
    lv_obj_set_pos(G.saver_blk, (PADDY_W - SAVER_W) / 2, 62);
    G.saver_card = box(G.saver_blk, (SAVER_W - SV_CARD_W) / 2, SV_CARD_Y, SV_CARD_W, 330, hx(0x141416), 28);
    /* soft greys: nothing bright, so a ghost cannot build up */
    /* the labels are made in one small size that already exists; saver_fonts() gives them their big ones the first time the saver shows, so the
     * boot does not pay (in internal RAM) for fonts nobody has seen yet */
    G.saver_clock = lab(G.saver_blk, "", 26, hx(0xf2f4f7), 0, 0, 0, LV_TEXT_ALIGN_LEFT);
    G.saver_ap = lab(G.saver_blk, "", 26, hx(0xb4bac4), 0, 0, 0, LV_TEXT_ALIGN_LEFT);
    G.saver_status = lab(G.saver_blk, "", 26, hx(0xb4bac4), 0, 0, 0, LV_TEXT_ALIGN_LEFT);
    G.saver_icon = lab(G.saver_blk, LV_SYMBOL_WARNING, 26, hx(0xffb35c), 0, 0, 120, LV_TEXT_ALIGN_LEFT);
    G.saver_time = lab(G.saver_blk, "", 26, hx(0xe8eaf0), 0, 0, SAVER_W, LV_TEXT_ALIGN_LEFT);
    G.saver_pct = lab(G.saver_blk, "", 26, hx(0x5aa0ff), 0, 0, 0, LV_TEXT_ALIGN_RIGHT);
    G.saver_l1 = lab(G.saver_blk, "", 26, hx(0xd0d4db), 0, 0, SAVER_W, LV_TEXT_ALIGN_LEFT);
    G.saver_l2 = lab(G.saver_blk, "", 26, hx(0xaeb3c0), 0, 0, SAVER_W, LV_TEXT_ALIGN_LEFT);
    G.saver_bar = box(G.saver_blk, 0, 0, SV_IW, 26, hx(0x2c2c2f), 13); /* thin, and dim: nothing bright stays lit */
    G.saver_fill = box(G.saver_bar, 0, 0, 0, 26, hx(0x5aa0ff), 13);
    G.saver_alert = lab(G.saver_blk, "", 26, hx(0xffb35c), 0, 0, SAVER_W, LV_TEXT_ALIGN_LEFT);
    G.saver_hint = lab(G.saver_blk, PS_SAVER_WAKE, 26, hx(0x7c828c), 0, 0, SAVER_W, LV_TEXT_ALIGN_LEFT);
    G.saver_temps = lab(G.saver_blk, "", 26, hx(0x9aa0aa), 0, 0, SAVER_W, LV_TEXT_ALIGN_LEFT);
    G.saver_dot = box(G.saver_blk, SAVER_W - SV_PAD - 22, SV_CARD_Y + 22, 22, 22, hx(0x2fbf71), 11); /* the status dot, the color of the state */
    G.saver_job = lab(G.saver_blk, "", 26, hx(0x9aa0aa), SV_PAD, SV_CARD_Y + 334, SV_IW, LV_TEXT_ALIGN_CENTER); /* the job's name under the card while one runs */
    lv_label_set_long_mode(G.saver_job, LV_LABEL_LONG_MODE_DOTS);
    G.saver_lvl = -1;
    /* the small mascot roams with the clock, dimmed like everything else on this screen (nothing bright stays lit) */
    G.saver_mi = mascot_img(G.saver_blk, &paddy_mascot_small, SAVER_W / 2, SV_CARD_Y + 120, false);
    lv_obj_set_style_image_opa(G.saver_mi, LV_OPA_40, 0);
    pose_apply_extra(POSE_SLEEPING);
    lv_obj_add_flag(G.saver_l, LV_OBJ_FLAG_HIDDEN);
}

/* Screens that stay on the dim saver instead of going dark: a print is running or something needs attention. */
static bool saver_keep_dim(void) {
    paddy_mode_t m = G.v.mode;
    paddy_pcard_t pk;
    paddy_printcard(&G.st, &G.v, 0, &pk);
    return busy() || G.st.alert_count > 0 || m == PADDY_MODE_FAILED || m == PADDY_MODE_RUNOUT || m == PADDY_MODE_LOWFIL || pk.level != PADDY_PC_OK; /* an AI or watchdog alarm keeps the dim clock up */
}

/* Wake when someone is near: the front camera runs only while the idle screen is up (and the setting is on), and stops the moment
 * the screen wakes. A person on the Test screen also runs it, while the screen is on. */
/* The camera code takes brightness samples only while Theme is Auto, the camera works, and a lit or dim screen can show the result.
 * (With the screen off nobody sees a change; the first sample after a wake comes at once.) */
static void ambient_sync(void) {
    bool want = G.pf.theme == 2 && amb_camera_ok() && !G.setup && !ota_busy() && G.saver_stage != PADDY_SCREEN_OFF;
    if (want == G.amb_want) return;
    G.amb_want = want;
    if (G.cb.ambient) G.cb.ambient(want, G.cb.user);
}

static void presence_sync(void) {
    ambient_sync();
    int mode = PADDY_PMODE_OFF;
    if (G.pres_state == PADDY_PSTATE_READY && !G.setup && !ota_busy()) {
        if (G.idle.saver && G.pf.presence) mode = PADDY_PMODE_WATCH;
        else if (!G.idle.saver && G.screen == S_PRESTEST && G.pf.presence) mode = PADDY_PMODE_TEST;
    }
    if (mode == PADDY_PMODE_TEST && G.pres_mode != PADDY_PMODE_TEST) { /* a new test: the bar starts empty */
        G.pt_seen = false;
        G.motion_bar = 0;
    }
    if (mode != G.pres_mode) {
        G.pres_mode = mode;
        if (G.cb.presence) G.cb.presence(mode, G.cb.user);
    }
}

/* While the saver is up: the stage the touch timers give, except that a screen that would be off stays dim (15 percent) for as long as
 * there has been motion within the hold time. Strong motion wakes the screen in paddy_ui_motion, not here. */
static void saver_follow(void) {
    int stage = (int)paddy_idle_stage(paddy_saver_delay_min(G.pf.idle_min, busy()), G.pf.off_min, lv_display_get_inactive_time(NULL), false, saver_keep_dim());
    if (stage == PADDY_SCREEN_FULL) stage = PADDY_SCREEN_DIM; /* only a touch ends the saver */
    bool pdim = false;
    if (G.pf.presence && G.pres_mode == PADDY_PMODE_WATCH) {
        uint32_t age = G.have_motion ? (uint32_t)(lv_tick_get() - G.motion_at) : UINT32_MAX;
        int ps = paddy_presence_stage(stage, age, G.pf.idle_min);
        pdim = ps != stage;
        stage = ps;
    }
    if (stage != G.saver_stage || pdim != G.saver_pdim) {
        G.saver_pdim = pdim;
        saver_set_stage(stage);
    }
}

static void alert_action(int v, int k);
static void act(int a, int v, int k);

/* Which timed dialog is up, if any (the plate question, a failed card and a runout need a person: never timed). */
static paddy_dlg_t dialog_now(void) {
    if (G.toast_l && !lv_obj_has_flag(G.toast_l, LV_OBJ_FLAG_HIDDEN)) return PADDY_DLG_TOAST;
    if (G.al.step != PADDY_AL_CLOSED && G.al.pending == PADDY_AL_OP_NONE) return PADDY_DLG_ALERT;
    if (G.sheet == SH_STOP || G.sheet == SH_CONFIRM || G.sheet == SH_MORE || G.sheet == SH_INFO) return PADDY_DLG_SHEET;
    if (G.show == PADDY_SHOW_NORMAL && G.screen == S_HOME && G.v.mode == PADDY_MODE_DONE && G.sheet == SH_NONE) return PADDY_DLG_DONE;
    return PADDY_DLG_NONE;
}

/* The last screen stays while a short loss is waited out: a faint dim over it and a small note in the top row. */
static void lost_init(void) {
    G.lost_l = holder(lv_layer_top(), 0, 0, PADDY_W, PADDY_H);
    lv_obj_remove_flag(G.lost_l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *dim = box(G.lost_l, 0, 0, PADDY_W, PADDY_H, hx(0x000000), 0);
    lv_obj_set_style_bg_opa(dim, LV_OPA_20, 0);
    lv_obj_remove_flag(dim, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *pill = box(G.lost_l, 474, 26, 244, 52, hx(0x3a3d44), LV_RADIUS_CIRCLE);
    G.lost_txt = lab(pill, "Reconnecting...", 26, hx(0xffffff), 0, 10, 244, LV_TEXT_ALIGN_CENTER);
    lv_obj_add_flag(G.lost_l, LV_OBJ_FLAG_HIDDEN);
}

static void lost_update(void) {
    if (!G.lost_l) return;
    bool pr = G.pr_pending && G.show == PADDY_SHOW_NORMAL;
    bool on = G.down_pending || pr;
    if (on) {
        lv_label_set_text(G.lost_txt, G.down_pending ? "Reconnecting..." : "Printer not answering");
        lv_obj_remove_flag(G.lost_l, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(G.lost_l);
    } else {
        lv_obj_add_flag(G.lost_l, LV_OBJ_FLAG_HIDDEN);
    }
}

static void timeout_init(void) {
    G.to_l = holder(lv_layer_top(), 0, 0, PADDY_W, PADDY_H);
    lv_obj_remove_flag(G.to_l, LV_OBJ_FLAG_CLICKABLE);
    /* a strip along the bottom edge: the fill shrinks, the words say how many seconds are left */
    lv_obj_t *track = box(G.to_l, 0, PADDY_H - 28, PADDY_W, 28, hx(0x1a1c20), 0);
    G.to_fill = box(track, 0, 0, PADDY_W, 28, hx(0x8a6314), 0);
    G.to_txt = lab(track, "", 22, hx(0xffffff), 0, 1, PADDY_W, LV_TEXT_ALIGN_CENTER);
    lv_obj_add_flag(G.to_l, LV_OBJ_FLAG_HIDDEN);
}

/* Once a second: close the timed dialog that has been quiet too long, and draw how long it has left. */
static void timeout_tick(void) {
    paddy_dlg_t k = G.idle.saver ? PADDY_DLG_NONE : dialog_now();
    if (k != G.dlg_kind) {
        G.dlg_kind = k;
        /* the finished card counts down once per print: opening a sheet and coming back, or a state push, never starts it again */
        if (k != PADDY_DLG_NONE && !(k == PADDY_DLG_DONE && G.done_key == end_key())) G.dlg_since = lv_tick_get();
        if (k == PADDY_DLG_DONE) G.done_key = end_key();
    }
    if (k == PADDY_DLG_NONE || paddy_dialog_timeout_s(k) <= 0) {
        if (G.to_l) lv_obj_add_flag(G.to_l, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    uint32_t since = lv_tick_get() - (k == PADDY_DLG_TOAST ? G.toast_since : G.dlg_since);
    uint32_t quiet = (k == PADDY_DLG_TOAST || k == PADDY_DLG_DONE) ? since : (since < lv_display_get_inactive_time(NULL) ? since : lv_display_get_inactive_time(NULL));
    if (k == PADDY_DLG_DONE && G.st.ended_at > 0 && now_s() > G.st.ended_at) {
        /* the time already spent since the print ended counts too: after a reboot or a late wake an old result closes at once */
        uint32_t age = (uint32_t)(now_s() - G.st.ended_at) * 1000u;
        if (age > quiet) quiet = age;
    }
    int left = paddy_dialog_left_s(k, quiet);
    if (left <= 0) {
        if (G.to_l) lv_obj_add_flag(G.to_l, LV_OBJ_FLAG_HIDDEN);
        G.dlg_kind = PADDY_DLG_NONE;
        if (k == PADDY_DLG_ALERT) alert_action(AL_NO, 0);
        else if (k == PADDY_DLG_SHEET) act(A_CLOSE, 0, 0);
        else if (k == PADDY_DLG_DONE) act(A_DONE, 0, 0);
        return; /* a toast hides itself on its own timer */
    }
    if (!G.to_l) return;
    char t[40];
    snprintf(t, sizeof t, "Closes in %d s", left);
    lv_label_set_text(G.to_txt, t);
    lv_obj_set_width(G.to_fill, PADDY_W * paddy_dialog_pct(k, quiet) / 100);
    lv_obj_remove_flag(G.to_l, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(G.to_l);
}

/* One second: the cleaning countdown, the roaming clock, and the saver stages. */
static void opt_tick(void);
static void theme_follow(void);
static void bl_follow(void);
static void ota_quiet_check(void) {
    /* a quiet look for a newer Tab5 build: a minute after the link comes up, then every 6 hours; a failed look is tried again in 5 minutes */
    if (G.view || G.link != PADDY_LINK_LIVE || !G.have_state || G.show != PADDY_SHOW_NORMAL) return;
    if (G.ota.state != PADDY_OTA_IDLE && G.ota.state != PADDY_OTA_CURRENT && G.ota.state != PADDY_OTA_FAILED) return;
    if (G.ota_next_s > 0) { G.ota_next_s--; return; }
    G.ota_next_s = 6 * 3600;
    G.ota.state = PADDY_OTA_CHECKING;
    G.ota.pct = 0;
    snprintf(G.ota.text, sizeof G.ota.text, "Checking...");
    if (G.cb.post) G.cb.post(PADDY_NET_OTA_CHECK, "", G.cb.user);
}
static void cols_timer_cb(lv_timer_t *t) { (void)t; cols_tick(); }

static void tick_cb(lv_timer_t *t) {
    gest_attach();
    (void)t;
    ota_quiet_check();
    if (ota_busy()) { paddy_idle_touch(&G.idle); return; } /* no saver, no tips, no prompts while it installs */
    if (G.down_pending && (uint32_t)(lv_tick_get() - G.down_at) >= PADDY_DOWN_GRACE_MS) {
        G.down_pending = false;
        G.link = PADDY_LINK_DOWN;
        render(false);
    }
    if (G.want_cam && !G.cam && !G.cam_gaveup && (uint32_t)(lv_tick_get() - G.cam_t0) >= CAM_WARM_MS) {
        G.cam_gaveup = true;
        render(true);
    }
    if (G.pr_pending && G.show == PADDY_SHOW_NORMAL && (uint32_t)(lv_tick_get() - G.pr_at) >= PADDY_DOWN_GRACE_MS) render(true);
    {   static bool was_splash;
        bool sp = splash_now();
        if (was_splash && !sp) render(true); /* the start-up time ran out: the failure message takes the screen's place */
        was_splash = sp;
    }
    lost_update();
    guide_tick(); /* a tip waits until the help, a sheet or the idle screen is out of the way */
    if (G.clean_until) {
        if ((int32_t)(G.clean_until - lv_tick_get()) <= 0) {
            G.clean_until = 0;
            lv_obj_add_flag(G.clean_l, LV_OBJ_FLAG_HIDDEN);
        } else {
            clean_set_text();
        }
        return;
    }
    opt_tick();
    feat_tick();
    timeout_tick();
    presence_sync();
    theme_follow();
    bl_follow();
    if (G.screen == S_AUTO) render(false); /* the page says whether the camera's readings are in use */
    paddy_pcard_t hk;
    paddy_printcard(&G.st, &G.v, 0, &hk);
    /* the clock screen never starts over the camera, a sheet, a dialog or the keyboard, help, or any active alert; and while a print runs or warms up
     * it waits at least 10 minutes after the last touch */
    bool blocked = paddy_saver_held(G.screen == S_CAMERA, busy(), G.sheet != SH_NONE || G.al_kb != NULL,
                                    paddy_help_is_open(), hk.level != PADDY_PC_OK || G.st.alert_count > 0 || (G.st.health[0] && strcmp(G.st.health, "ok")));
    int stage = (int)paddy_idle_stage(paddy_saver_delay_min(G.pf.idle_min, busy()), G.pf.off_min, lv_display_get_inactive_time(NULL), blocked && !G.idle.saver, saver_keep_dim());
    if (G.idle.saver) {
        saver_follow();
        if (G.saver_stage == PADDY_SCREEN_DIM) {
            saver_refresh();
            if ((int32_t)(lv_tick_get() - G.saver_hop_at) >= 0) saver_hop();
        }
        return;
    }
    if (stage != PADDY_SCREEN_FULL) {
        saver_show();
        if (stage == PADDY_SCREEN_OFF) saver_set_stage(PADDY_SCREEN_OFF);
    }
}

/* Something that needs a person woke the screen: the saver goes away without a touch. */
static void saver_wake_for_event(void) {
    if (!G.idle.saver) return;
    paddy_idle_touch(&G.idle);
    saver_hide();
    lv_display_trigger_activity(NULL); /* the idle time starts again from now */
}

/* The front camera judged a picture (see presence.c). Strong motion wakes a screen that is dim or off, as a touch would; small motion
 * lifts a screen that is off to a dim glow and keeps a dim one from going off. Called with the screen lock held. */
void paddy_ui_motion(int cls, int bar, int tick) {
    G.motion_bar = bar;
    G.motion_tick = tick;
    if (cls != PADDY_MOTION_NONE) {
        G.motion_at = lv_tick_get();
        G.have_motion = true;
    }
    if (G.pres_mode == PADDY_PMODE_TEST) { G.pt_seen = true; return; } /* the Test screen only draws the bar */
    if (!G.idle.saver || G.pres_mode != PADDY_PMODE_WATCH || !G.pf.presence) return;
    switch (paddy_presence_act(cls, G.saver_stage)) {
    case PADDY_PRES_WAKE: saver_wake_for_event(); break;
    case PADDY_PRES_GLOW: saver_follow(); break;
    default: break;
    }
}

/* Whether the front camera works. Unavailable hides the setting; restart means turning it on takes effect after a restart. */
void paddy_ui_set_presence_state(int state) {
    if (state == G.pres_state) return;
    G.pres_state = state;
    presence_sync();
    if (G.root) render(true);
}

int paddy_ui_dialog(void) { return (int)dialog_now(); }
int paddy_ui_stage(void) { return G.saver_stage; }
int paddy_ui_screen(void) { return G.screen; }
int paddy_ui_info_pages(void) { return G.sheet == SH_INFO ? v7_info_pages() : 0; }
int paddy_ui_info_page(void) { return G.info_page; }
void paddy_ui_saver_pos(int *x, int *y) {
    *x = lv_obj_get_x(G.saver_blk);
    *y = lv_obj_get_y(G.saver_blk);
}

/* ---------- the alert prompt ("Want alerts about this print?") ---------- */

static void al_post(paddy_al_op_t op) {
    char b[220];
    paddy_al_body(&G.al, b, sizeof b);
    int what = op == PADDY_AL_OP_CREATE ? PADDY_NET_CREATE : op == PADDY_AL_OP_METHOD ? PADDY_NET_METHOD : PADDY_NET_SUBSCRIBE;
    if (G.cb.post) G.cb.post(what, b, G.cb.user);
}

static void build_alert(void);

static void pin_dots_row(lv_obj_t *p, int x, int y) {
    int n = G.al.pin_len < 4 ? 4 : G.al.pin_len;
    for (int i = 0; i < n; i++) dot(p, x + i * 56, y, 34, i < G.al.pin_len ? P.text : P.card2);
}

static void alert_pad(lv_obj_t *p, int x, int y) {
    for (int i = 0; i < 12; i++) {
        int col = i % 3, row = i / 3, bx = x + col * 194, by = y + row * 134;
        char t[8];
        if (i < 9) {
            snprintf(t, sizeof t, "%d", i + 1);
            btn(p, bx, by, 180, 120, t, 52, K_NORM, A_AL, AL_DIGIT, i + 1);
        } else if (i == 10) {
            btn(p, bx, by, 180, 120, "0", 52, K_NORM, A_AL, AL_DIGIT, 0);
        } else if (i == 9) {
            btn(p, bx, by, 180, 120, LV_SYMBOL_BACKSPACE, 38, K_NORM, A_AL, AL_DEL, 0);
        }
    }
}

static void build_alert(void) {
    use_pool(POOL_ALERT);
    lv_obj_t *l = G.al_l;
    lv_obj_clean(l);
    G.al_kb = G.al_ta = NULL;
    const paddy_al_t *a = &G.al;
    if (a->step == PADDY_AL_CLOSED) {
        lv_obj_add_flag(l, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(l, LV_OBJ_FLAG_HIDDEN);
    help_btn(l, 1148, 24);
    char t[160];
    switch (a->step) {
    case PADDY_AL_ASK: {
        lv_obj_t *c = box(l, 160, 150, 960, 420, P.card, 32);
        snprintf(t, sizeof t, LV_SYMBOL_BELL "  %.80s started", G.st.job[0] ? jname() : "A print");
        lab(c, t, 50, P.text, 48, 36, 860, LV_TEXT_ALIGN_LEFT);
        labw(c, "Want alerts about this print? You will hear when it finishes or has a problem.", 34, P.dim, 48, 130, 860);
        btn(c, 48, 290, 420, 100, "No thanks", 34, K_NORM, A_AL, AL_NO, 0);
        btn(c, 492, 290, 420, 100, "Yes, alert me", 34, K_PRI, A_AL, AL_YES, 0);
        break;
    }
    case PADDY_AL_PICK: {
        lv_obj_t *c = box(l, 100, 90, 1080, 540, P.card, 32);
        lab(c, "Who should get alerts?", 50, P.text, 48, 32, 960, LV_TEXT_ALIGN_LEFT);
        if (G.people_state != 2) {
            lab(c, G.people_state == 3 ? "Could not load the list. Check the server, then try again." : "Loading...", 34, P.dim, 48, 160, 960, LV_TEXT_ALIGN_LEFT);
        } else {
            int n = G.people_n > 8 ? 8 : G.people_n;
            for (int i = 0; i < n; i++)
                btn(c, 48 + (i % 3) * 336, 130 + (i / 3) * 104, 320, 92, G.people[i].name, 34, K_NORM, A_AL, AL_WHO, i);
            int ni = n;
            btn(c, 48 + (ni % 3) * 336, 130 + (ni / 3) * 104, 320, 92, LV_SYMBOL_PLUS "  Someone new", 32, K_OUT, A_AL, AL_NEW, 0);
        }
        btn(c, 48, 540 - 36 - 92, 280, 92, "No thanks", 34, K_NORM, A_AL, AL_NO, 0);
        break;
    }
    case PADDY_AL_PIN: case PADDY_AL_NEWPIN: {
        bool nw = a->step == PADDY_AL_NEWPIN;
        lv_obj_t *c = box(l, 40, 24, 1200, 672, P.card, 32);
        if (nw) snprintf(t, sizeof t, "Choose a PIN, %s", a->name);
        else snprintf(t, sizeof t, "%s, enter your PIN", a->who);
        lv_obj_t *h = labw(c, t, 44, P.text, 40, 30, 520);
        (void)h;
        labw(c, nw ? "4 to 8 digits. You type it to get alerts or change them." : "The PIN you chose for alerts.", 28, P.dim, 40, 140, 520);
        pin_dots_row(c, 40, 230);
        if (a->pending != PADDY_AL_OP_NONE) lab(c, "Sending...", 30, P.dim, 40, 290, 520, LV_TEXT_ALIGN_LEFT);
        else if (a->err[0]) labw(c, a->err, 30, P.err, 40, 286, 520);
        if (nw) {
            lab(c, "Phone alerts", 28, P.dim, 40, 360, 300, LV_TEXT_ALIGN_LEFT);
            btn(c, 40, 396, 250, 80, "ntfy app", 30, a->later ? K_NORM : K_SEL, A_AL, AL_LATER, 0);
            btn(c, 304, 396, 250, 80, "Later", 30, a->later ? K_SEL : K_NORM, A_AL, AL_LATER, 1);
        } else {
            btn(c, 40, 380, 250, 80, "Every print", 30, a->always ? K_SEL : K_NORM, A_AL, AL_ALWAYS, 0);
            btn(c, 304, 380, 250, 80, "Early alerts", 30, a->milestones ? K_SEL : K_NORM, A_AL, AL_MILE, 0);
            lab(c, "Early alerts: first layer and almost done.", 26, P.dim, 40, 470, 1100, LV_TEXT_ALIGN_LEFT);
        }
        btn(c, 40, 672 - 36 - 92, 200, 92, "Back", 34, K_NORM, A_AL, AL_BACK, 0);
        lv_obj_t *go = btn(c, 262, 672 - 36 - 92, 300, 92, nw ? "Create" : "Alert me", 34, K_PRI, A_AL, AL_GO, 0);
        if (!paddy_al_pin_ok(a) || a->pending != PADDY_AL_OP_NONE) disable(go);
        alert_pad(c, 1200 - 40 - 568, 75);
        break;
    }
    case PADDY_AL_NAME: {
        lv_obj_t *c = box(l, 40, 16, 1200, 300, P.card, 32);
        lab(c, "Someone new", 46, P.text, 40, 22, 700, LV_TEXT_ALIGN_LEFT);
        lab(c, "Type your name, 1 to 24 characters.", 28, P.dim, 40, 84, 800, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *kb = kb_create(l, 340);
        lv_obj_t *ta = lv_textarea_create(c);
        lv_obj_set_pos(ta, 40, 124);
        lv_obj_set_size(ta, 760, 76);
        lv_textarea_set_one_line(ta, true);
        lv_textarea_set_max_length(ta, 24);
        lv_textarea_set_text(ta, a->name);
        lv_obj_set_style_text_font(ta, F(38), 0);
        lv_obj_set_style_text_color(ta, P.text, 0);
        lv_obj_set_style_bg_color(ta, P.card2, 0);
        lv_obj_set_style_border_color(ta, P.line, 0);
        lv_obj_set_style_radius(ta, 16, 0);
        style_cursor(ta);
        focus_ta(kb, ta);
        G.al_kb = kb;
        G.al_ta = ta;
        if (a->err[0]) labw(c, a->err, 28, P.err, 40, 214, 760);
        btn(c, 860, 112, 300, 92, "Next", 34, K_PRI, A_AL, AL_NAME, 0);
        btn(c, 860, 208, 300, 80, "Back", 30, K_NORM, A_AL, AL_BACK, 0);
        break;
    }
    case PADDY_AL_METHOD: {
        lv_obj_t *c = box(l, 160, 130, 960, 460, P.card, 32);
        snprintf(t, sizeof t, "%s, how should we reach you?", a->who);
        labw(c, t, 44, P.text, 48, 32, 860);
        labw(c, "Install the free ntfy app on your phone. Paddy makes a private topic for you to subscribe to.", 32, P.dim, 48, 170, 860);
        if (a->err[0]) labw(c, a->err, 28, P.err, 48, 280, 860);
        btn(c, 48, 460 - 36 - 100, 420, 100, "Skip", 34, K_NORM, A_AL, AL_SKIP, 0);
        lv_obj_t *go = btn(c, 492, 460 - 36 - 100, 420, 100, "Add ntfy app", 34, K_PRI, A_AL, AL_GO, 0);
        if (a->pending != PADDY_AL_OP_NONE) disable(go);
        break;
    }
    case PADDY_AL_MADE: {
        lv_obj_t *c = box(l, 160, 90, 960, 540, P.card, 32);
        snprintf(t, sizeof t, LV_SYMBOL_OK "  %s is set up", a->who);
        lab(c, t, 48, P.ok, 48, 32, 860, LV_TEXT_ALIGN_LEFT);
        if (a->topic[0]) {
            labw(c, "Install the free ntfy app and subscribe to this topic:", 32, P.dim, 48, 120, 860);
            lv_obj_t *tb = box(c, 48, 200, 864, 86, P.card2, 20);
            lab(tb, a->topic, 40, P.text, 24, 20, 816, LV_TEXT_ALIGN_LEFT);
            snprintf(t, sizeof t, "Server: %s. Open ntfy, tap +, type the topic. Keep it private.", a->topic_host);
            labw(c, t, 26, P.dim, 48, 300, 860);
        } else {
            labw(c, "You will hear tones on screens. Add phone alerts any time in the web app.", 34, P.dim, 48, 120, 860);
        }
        btn(c, 48, 540 - 36 - 100, 864, 100, "Done", 34, K_PRI, A_AL, AL_DONE, 0);
        break;
    }
    default: break;
    }
}

static void al_close_now(void) {
    G.al.step = PADDY_AL_CLOSED;
    build_alert();
}

static void alert_action(int v, int k) {
    paddy_al_t *a = &G.al;
    paddy_al_op_t op;
    switch (v) {
    case AL_YES:
        paddy_al_yes(a);
        G.people_state = 1;
        if (G.cb.fetch) G.cb.fetch(PADDY_NET_PEOPLE, G.cb.user);
        break;
    case AL_NO:
        paddy_al_no(a);
        if (G.cb.post) G.cb.post(PADDY_NET_DISMISS, "", G.cb.user);
        break;
    case AL_WHO:
        if (k >= 0 && k < G.people_n) paddy_al_choose(a, k, G.people[k].name, G.people[k].id);
        break;
    case AL_NEW: paddy_al_someone_new(a); break;
    case AL_BACK: paddy_al_back(a); break;
    case AL_DIGIT: paddy_al_digit(a, k); break;
    case AL_DEL: paddy_al_delete(a); break;
    case AL_GO:
        op = paddy_al_go(a);
        if (op != PADDY_AL_OP_NONE) al_post(op);
        break;
    case AL_ALWAYS: a->always = !a->always; break;
    case AL_MILE: a->milestones = !a->milestones; break;
    case AL_LATER: a->later = k != 0; break;
    case AL_NAME: {
        const char *name = G.al_ta ? lv_textarea_get_text(G.al_ta) : a->name;
        paddy_al_name_set(a, name);
        break;
    }
    case AL_DONE: case AL_SKIP: a->step = PADDY_AL_CLOSED; break;
    default: break;
    }
    build_alert();
}

static void alert_init(void) {
    G.al_l = holder(lv_layer_top(), 0, 0, PADDY_W, PADDY_H);
    lv_obj_add_flag(G.al_l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(G.al_l, hx(0x000000), 0);
    lv_obj_set_style_bg_opa(G.al_l, LV_OPA_60, 0);
    lv_obj_add_flag(G.al_l, LV_OBJ_FLAG_HIDDEN);
    paddy_al_init(&G.al);
}

/* ---------- the photo viewer: one picture, a tap closes it ---------- */

static void build_photo(void) {
    use_pool(POOL_PHOTO);
    lv_obj_t *l = G.photo_l;
    lv_obj_clean(l);
    if (!G.photo_open) {
        lv_obj_add_flag(l, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(l, LV_OBJ_FLAG_HIDDEN);
    if (G.photo) {
        lv_obj_t *img = lv_image_create(l);
        lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
        place_img(img, G.photo, PADDY_W, PADDY_H, false);
        lv_obj_t *cap = box(l, PADX, 720 - 24 - 84, 1192, 84, hx(0x1e2024), 26);
        lv_obj_set_style_bg_opa(cap, LV_OPA_80, 0);
        lab(cap, G.photo_title, 34, hx(0xffffff), 28, 20, 1130, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *x = btn(l, PADX, 24, 88, 88, LV_SYMBOL_LEFT, 34, K_NORM, A_PHOTOX, 0, 0);
        lv_obj_set_style_bg_opa(x, LV_OPA_80, 0);
        help_btn(l, 1148, 24);
    } else {
        lab(l, "Loading photo...", 40, hx(0xa6adb8), 0, 320, PADDY_W, LV_TEXT_ALIGN_CENTER);
        btn(l, PADX, 24, 88, 88, LV_SYMBOL_LEFT, 34, K_NORM, A_PHOTOX, 0, 0);
        help_btn(l, 1148, 24);
    }
    /* a tap anywhere else closes it too */
    lv_obj_add_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(l, on_click, LV_EVENT_CLICKED, ab_new(A_PHOTOX, 0, 0));
}

static void photo_init(void) {
    G.photo_l = holder(lv_layer_top(), 0, 0, PADDY_W, PADDY_H);
    lv_obj_set_style_bg_color(G.photo_l, hx(0x000000), 0);
    lv_obj_set_style_bg_opa(G.photo_l, LV_OPA_COVER, 0);
    lv_obj_add_flag(G.photo_l, LV_OBJ_FLAG_HIDDEN);
}

/* ---------- actions ---------- */

/* ---------- controls feel instant: a tap shows its result at once, the printer's report confirms it ---------- */
#define OPT_N 6
#define OPT_WAIT_MS 4000
enum { OPT_LIGHT = 1, OPT_SPEED, OPT_FAN, OPT_HEAT, OPT_PHASE };
static struct { int kind, sub, val; uint32_t t0; } OPT[OPT_N];

static void opt_put(int kind, int sub, int val) {
    int free_i = -1;
    for (int i = 0; i < OPT_N; i++) {
        if (OPT[i].kind == kind && OPT[i].sub == sub) { free_i = i; break; }
        if (!OPT[i].kind && free_i < 0) free_i = i;
    }
    if (free_i < 0) free_i = 0;
    OPT[free_i].kind = kind; OPT[free_i].sub = sub; OPT[free_i].val = val; OPT[free_i].t0 = lv_tick_get();
}
static double *opt_temp(paddy_state_t *st, int sub) { return sub == 0 ? &st->nozzle_target : sub == 1 ? &st->bed_target : &st->chamber_target; }
static bool opt_match(const paddy_state_t *st, int i) {
    paddy_state_t *w = (paddy_state_t *)st;
    switch (OPT[i].kind) {
    case OPT_LIGHT: return st->light == (OPT[i].val != 0);
    case OPT_SPEED: return st->speed == OPT[i].val;
    case OPT_FAN: return (OPT[i].sub == 0 ? st->fan_part : OPT[i].sub == 1 ? st->fan_aux : st->fan_exhaust) == OPT[i].val;
    case OPT_HEAT: { double t = *opt_temp(w, OPT[i].sub); return t > OPT[i].val - 1.5 && t < OPT[i].val + 1.5; }
    case OPT_PHASE: return !strcmp(st->phase, OPT[i].val ? "printing" : "paused");
    }
    return true;
}
static void opt_apply_one(paddy_state_t *st, int i) {
    switch (OPT[i].kind) {
    case OPT_LIGHT: st->light = OPT[i].val != 0; break;
    case OPT_SPEED: st->speed = OPT[i].val; break;
    case OPT_FAN: if (OPT[i].sub == 0) st->fan_part = OPT[i].val; else if (OPT[i].sub == 1) st->fan_aux = OPT[i].val; else st->fan_exhaust = OPT[i].val; break;
    case OPT_HEAT: *opt_temp(st, OPT[i].sub) = OPT[i].val; break;
    case OPT_PHASE: snprintf(st->phase, sizeof st->phase, "%s", OPT[i].val ? "printing" : "paused"); break;
    }
}
/* A report arrives: drop the taps it confirms, keep showing the others until they are 4 s old. */
static void opt_overlay(paddy_state_t *st) {
    for (int i = 0; i < OPT_N; i++) {
        if (!OPT[i].kind) continue;
        if (opt_match(st, i) || (uint32_t)(lv_tick_get() - OPT[i].t0) >= OPT_WAIT_MS) OPT[i].kind = 0;
        else opt_apply_one(st, i);
    }
    tips_apply_hold(st); /* a print-tips setting changed on this screen is kept for a few seconds too */
}
static void opt_note(const char *action, const char *kind, int value, int on) {
    if (!G.have_state || !G.st.online) return;
    if (!strcmp(action, "light")) opt_put(OPT_LIGHT, 0, on ? 1 : 0);
    else if (!strcmp(action, "speed")) opt_put(OPT_SPEED, 0, value);
    else if (!strcmp(action, "fan") && kind) opt_put(OPT_FAN, !strcmp(kind, "part") ? 0 : !strcmp(kind, "aux") ? 1 : 2, value);
    else if (!strcmp(action, "heat") && kind) opt_put(OPT_HEAT, !strcmp(kind, "nozzle") ? 0 : !strcmp(kind, "bed") ? 1 : 2, value);
    else if (!strcmp(action, "pause")) opt_put(OPT_PHASE, 0, 0);
    else if (!strcmp(action, "resume")) opt_put(OPT_PHASE, 0, 1);
    else return;
    G.st = G.raw;
    opt_overlay(&G.st);
    derive_view();
    render(false);
}
/* once a second: a tap the printer never confirmed is undone, with a short message */
static void opt_tick(void) {
    bool lost = false;
    for (int i = 0; i < OPT_N; i++) {
        if (OPT[i].kind && (uint32_t)(lv_tick_get() - OPT[i].t0) >= OPT_WAIT_MS) { OPT[i].kind = 0; lost = true; }
    }
    if (!lost) return;
    G.st = G.raw;
    opt_overlay(&G.st);
    derive_view();
    render(false);
    paddy_ui_notice("The printer did not confirm that. Try again.", true);
    play(PADDY_TONE_ERROR);
}

static void post(const char *action, const char *kind, int value, int on) {
    char b[96];
    paddy_body_cmd(b, sizeof b, action, kind, value, on);
    if (G.cb.cmd) G.cb.cmd(b, G.cb.user);
    opt_note(action, kind, value, on);
}

/* what a screen asks the server for when it opens */
static void enter_fetch(int s) {
    if (s == S_WIFI && G.cb.fetch) { G.wifi_scan = 1; G.cb.fetch(PADDY_NET_WIFISCAN, G.cb.user); } /* the list of nearby networks */
    if (s == S_HISTORY || s == S_MAINT) { /* these two read the same answer; ask again each time they open */
        G.hist_state = 1;
        if (G.cb.fetch) G.cb.fetch(PADDY_NET_HISTORY, G.cb.user);
    }
    if (s == S_ACTIVITY) {
        G.audit_state = 1;
        if (G.cb.fetch) G.cb.fetch(PADDY_NET_AUDIT, G.cb.user);
    }
    if (s >= S_LIBRARY || s == S_NETWORK) f_refresh_lists(s);
    if (s == S_PHOTOS) {
        G.snap_state = 1;
        if (G.cb.fetch) G.cb.fetch(PADDY_NET_SNAPS, G.cb.user);
    }
}

static void go(int s) {
    if (G.sp < 8) G.stack[G.sp++] = G.screen;
    G.screen = s;
    G.d.touched = false;
    if (s == S_CAMERA) { G.overlays = true; G.cam_fs = false; }
    enter_fetch(s);
}

/* What a view-only screen may not do: anything that moves, heats or stops the printer. */
static bool is_control(int a, int v) {
    switch (a) {
    case A_LIGHT: case A_V7SPD: case A_V7FAN: case A_RESUME: case A_STOPASK: case A_STEP: case A_PRE: case A_SPD: case A_APPLY: case A_JOG: case A_EXT:
    case A_MDONE: case A_PLEVEL: case A_HEAT: case A_HSTEP: case A_HPRE: case A_HSET: case A_HKEY:
        return true;
    case A_ASK: return v != C_SIGNOUT;
    case A_OKCONF: return G.conf != C_SIGNOUT;
    default: return false;
    }
}

/* ---------- guided help (paddy_help.c; the lessons are help/lessons.json) ---------- */

static paddy_help_env_t HE;

static void help_closed(int how, void *u) {
    (void)u;
    if (how == 1) G.pf.help = 100;
    else if (how == 2 && G.pf.help < 100) G.pf.help++;
    else return;
    if (G.cb.save_pref) G.cb.save_pref("help", G.pf.help, G.cb.user);
}

static void help_sound(int what, void *u) { (void)what; (void)u; play(PADDY_TONE_TAP); }

static void help_sync(void) {
    HE.pal = (paddy_help_pal_t){P.bg, P.card, P.card2, P.line, P.text, P.dim, P.acc, P.ok, P.warn, P.err, P.warnbg, P.errbg, P.dngbg};
    HE.animate = G.pf.anim;
    GE.pal = HE.pal;
    GE.animate = G.pf.anim;
}

/* the screen names the lessons use (help/lessons.json, "context" and the guide's conditions) */
static const char *const SCREEN_NAMES[S_COUNT] = {"home", "details", "camera", "controls", "filaments", "settings", "display", "network", "move",
                                                  "history", "maint", "notices", "activity", "sounds", "photos", "library", "filedetail", "queue",
                                                  "objects", "timelapse", "costs", "devices", "people", "find", "wifi", "printers", "printer", "presence", "prestest", "tips", "auto", "health", "about", "speed", "fans", "what", "firmware"};

/* ---------- guidance built into the screens (paddy_guide.c, paddy_guide_ui.c) ---------- */

static void guide_facts(paddy_guide_facts_t *f) {
    static const char *const modes[] = {"idle", "heating", "printing", "paused", "done", "lowfil", "runout", "failed"};
    memset(f, 0, sizeof *f);
    f->screen = G.screen >= 0 && G.screen < S_COUNT ? SCREEN_NAMES[G.screen] : "home";
    f->sheet = FT.queue.awaiting_clear && !FT.plate_dismissed ? "plate" : ""; /* the plate-clear question is up */
    f->mode = modes[G.v.mode];
    f->online = G.have_state && G.st.online && G.show == PADDY_SHOW_NORMAL;
    f->door = G.st.door;
    f->doorcap = G.st.caps_door;
    f->notices = G.st.alert_count;
    f->library = 1;
    f->files = -1; /* not known until the library and the printer's files have been asked for */
    if (FT.lib.loaded) {
        int n = 0;
        for (int i = 0; i < FT.lib.count; i++)
            if (FT.lib.files[i].plate_count > 0) n++;
        if (FT.pf_n > 0) n += FT.pf_n;
        if (n > 0 || FT.pf_n >= 0) f->files = n;
    }
    f->filament = -1;
    if (G.st.tray_count > 0) {
        f->filament = 0;
        for (int i = 0; i < G.st.tray_count; i++)
            if (G.st.trays[i].type[0]) f->filament = 1;
    }
    f->layer = G.st.layer;
    f->cool = G.st.bed_now <= 35;
}

/* "PLA, slot 1 (+2 more)": the spool in use, or the first one that has filament */
static void guide_filament(char *out, size_t n) {
    out[0] = 0;
    int use = -1, have = 0;
    for (int i = 0; i < G.st.tray_count; i++)
        if (G.st.trays[i].type[0]) {
            have++;
            if (use < 0 || G.st.trays[i].active) use = i;
        }
    if (use < 0) return;
    if (have > 1) snprintf(out, n, "%s, slot %d (+%d more)", G.st.trays[use].type, use + 1, have - 1);
    else snprintf(out, n, "%s, slot %d", G.st.trays[use].type, use + 1);
}

static void guide_act(int what, const char *target, int card, void *u) {
    (void)u;
    if (what == PADDY_GUIDE_GO) {
        if (!strcmp(target, "filaments")) go(S_FILAMENTS);
        else if (!strcmp(target, "library")) { FT.tab = 0; go(S_LIBRARY); }
        else if (!strcmp(target, "find")) go(S_FIND);
        else if (!strcmp(target, "notices")) go(S_NOTICES);
        render(false);
        return;
    }
    help_sync();
    paddy_help_open_id(target, card);
}

static void guide_save(const char *key, int v, void *u) {
    (void)u;
    if (!strcmp(key, "tips")) G.pf.tips = v;
    else if (!strcmp(key, "tipn")) G.pf.tipn = v;
    if (G.cb.save_pref) G.cb.save_pref(key, v, G.cb.user);
}

static void guide_sound(void *u) { (void)u; play(PADDY_TONE_TAP); }

/* The address a phone opens to send a file or a link to Paddy: this server's /send page. */
static void find_send_url(char *out, size_t n) {
    if (FT.server.loaded && FT.server.url[0]) snprintf(out, n, "%s/send", FT.server.url);
    else if (G.server_label[0]) snprintf(out, n, "%s://%s/send", FT.server.https ? "https" : "http", G.server_label);
    else out[0] = 0;
}

/* Find something to print: a QR code and a name for each model site (the server's list, or the standard one). */
static void build_find(lv_obj_t *r) {
    top_sub(r, "Find something to print", false);
    paddy_site_t std[PADDY_SITE_MAX];
    const paddy_site_t *list = FT.sites;
    int n = FT.sites_n;
    if (n <= 0) { /* the server has not answered yet: show the standard list */
        n = paddy_help_default_sites(std, PADDY_SITE_MAX);
        list = std;
    }
    if (n > 5) n = 5; /* six codes fit across; the owner's longer list is on the web app */
    char url[120];
    find_send_url(url, sizeof url);
    help_sync();
    paddy_guide_ui_find(r, PADX, PW, list, n, url);
}

static void guide_tick(void) {
    if (!GE.act) return;
    static bool asked; /* the front page needs to know whether there is anything to print */
    if (!asked && G.show == PADDY_SHOW_NORMAL && !FT.lib.loaded) {
        asked = true;
        f_refresh_lists(S_LIBRARY);
    }
    paddy_guide_facts_t gf;
    guide_facts(&gf);
    help_sync();
    /* no tip on top of a notice, a sheet, a full-screen layer, the help or the idle screen */
    bool quiet = paddy_help_is_open() || G.show != PADDY_SHOW_NORMAL || G.sheet != SH_NONE || G.photo_open || G.idle.saver ||
                 (G.screen == S_HOME && busy()) || /* the page of a running print stays clean: the ? and the one dim line teach there */
                 (!strcmp(gf.mode, "idle") && G.st.alert_count > 0);
    paddy_guide_ui_tick(&gf, quiet);
}

static void help_init(void) {
    HE.font = F;
    HE.closed = help_closed;
    HE.sound = help_sound;
    help_sync();
    paddy_help_init(&HE);
    GE.font = F;
    GE.act = guide_act;
    GE.save = guide_save;
    GE.sound = guide_sound;
    GE.tips_retired = G.pf.tips;
    GE.tips_seen = G.pf.tipn;
    help_sync();
    paddy_guide_ui_init(&GE);
}

/* The lesson for the screen in front: the printer state on the front page, the screen name elsewhere. */
static void help_open_here(void) {
    static const char *const modes[] = {"idle", "heating", "printing", "paused", "done", "lowfil", "runout", "failed"};
    const char *key = "default";
    if (G.show == PADDY_SHOW_ENTER_PIN) key = G.use_pin ? "pin" : "pair";
    else if (G.show == PADDY_SHOW_PRINTER_OFFLINE) key = "offline";
    else if (G.show == PADDY_SHOW_NO_WIFI || G.show == PADDY_SHOW_SERVER_OFFLINE || G.show == PADDY_SHOW_WRONG_CODE) key = "cantconnect";
    else if (G.photo_open) key = "sheet:photo";
    else if (G.al.step != PADDY_AL_CLOSED) key = "sheet:alerts";
    else if (G.sheet == SH_STOP) key = "sheet:stop";
    else if (G.sheet == SH_CONFIRM) key = "sheet:confirm";
    else if (G.sheet == SH_MORE) key = "sheet:more";
    else if (G.sheet == SH_FEAT && FT.sheet == F_SHEET_PLATE) key = "sheet:plate";
    else if (G.sheet == SH_FEAT && FT.sheet == F_SHEET_START) key = "sheet:startconfirm";
    else if (G.sheet == SH_FEAT && FT.sheet == F_SHEET_TIP) key = "sheet:tip";
    else if (G.sheet == SH_FEAT && FT.sheet == F_SHEET_CONFIRM) key = "sheet:confirm";
    else if (G.screen == S_HOME) key = modes[G.v.mode];
    else if (G.screen >= 0 && G.screen < S_COUNT) key = SCREEN_NAMES[G.screen];
    help_sync();
    paddy_help_open_for(key);
}

/* The first-run offer: once, on the front page, when the screen is signed in and the printer answers. */
static void help_maybe_welcome(void) {
    static bool asked;
    if (asked || G.pf.help >= 100 || G.pf.help >= 3) return;
    if (G.screen != S_HOME || G.show != PADDY_SHOW_NORMAL || G.sheet != SH_NONE || G.photo_open || paddy_help_is_open()) return;
    asked = true;
    help_sync();
    paddy_help_welcome();
}

static int wrap24(int h) { return ((h % 24) + 24) % 24; }

static void act(int a, int v, int k) {
    if (G.st.view_only && a != A_LIGHT && is_control(a, v)) { /* the light is the one control cloud mode takes */
        paddy_ui_notice("The printer is in cloud mode. Paddy can only watch it and switch the light.", true);
        return;
    }
    if (G.view && is_control(a, v)) {
        paddy_ui_notice("This screen is view only. Sign in with the full PIN to control the printer.", true);
        return;
    }
    switch (a) {
    case A_GO: if (G.sheet == SH_MORE) G.sheet = SH_NONE; go(v); break;
    case A_HPG: G.home_page = v; G.rev++; render(true); break; /* a header page dot: its 48 px target jumps to that page */
    case A_TAB: if (v != G.screen) { go(v); G.sp = 0; } G.sheet = SH_NONE; break;
    case A_BACK: G.screen = G.sp ? G.stack[--G.sp] : S_HOME; G.sheet = SH_NONE; break;
    case A_LIGHT: post("light", NULL, 0, !G.st.light); return;
    case A_ASK: G.conf = v; G.sheet = SH_CONFIRM; break;
    case A_OKCONF:
        G.sheet = SH_NONE;
        if (G.conf == C_PAUSE) post("pause", NULL, 0, 0);
        else if (G.conf == C_CANCEL) post("stop", NULL, 0, 0);
        else if (G.conf == C_COOL) { post("heat", "nozzle", 0, 0); post("heat", "bed", 0, 0); G.d.n = G.d.b = 0; }
        else if (G.conf == C_JOGZ) { char ax[2] = {G.pend_jog.axis, 0}; post("move", ax, G.pend_jog.mm, 0); }
        else if (G.conf == C_HOME) post("home", NULL, 0, 0);
        else if (G.conf == C_FWTAB) act(A_OTA, 1, 0);
        else if (G.conf == C_SIGNOUT) {
            G.screen = S_HOME; G.sp = 0;
            if (G.cb.sign_out) G.cb.sign_out(G.cb.user);
        }
        break;
    case A_HEAT: { /* the sheet starts at what the heater is set to now */
        G.hk = k ? 1 : 0;
        G.hv = k ? G.v.bed_target : G.v.nozzle_target;
        G.hd = hd_from_c(G.hv);
        G.sheet = SH_HEAT;
        break;
    }
    case A_HSTEP: {
        int mx = G.hk == 1 ? 110 : 300;
        G.hv += v;
        if (G.hv < 0) G.hv = 0;
        if (G.hv > mx) G.hv = mx;
        break;
    }
    case A_HPRE: G.hv = v; G.hd = hd_from_c(v); break;
    case A_HKEY: /* a digit types into the value (three at most), the back key removes one */
        if (v < 0) G.hd /= 10;
        else if (G.hd < 100) G.hd = G.hd * 10 + v;
        G.hv = hd_to_c(G.hd);
        break;
    case A_HSET: {
        int mx = G.hk == 1 ? 110 : 300;
        G.hv = hd_to_c(G.hd);
        if (G.hv < 0) G.hv = 0;
        if (G.hv > mx) G.hv = mx;
        if (G.hv == 0 && busy()) { /* a heater switched off mid-print fails the print */
            paddy_ui_notice("The print would fail with the heater off. Stop the print first to turn it off.", true);
            return;
        }
        post("heat", G.hk == 1 ? "bed" : "nozzle", G.hv, 0);
        G.sheet = SH_NONE;
        break;
    }
    case A_AI: if (G.st.has_watch && G.st.watch_on) G.sheet = SH_AI; else go(S_HEALTH); break; /* the eye: what the AI saw, or when AI Watch is off, the Health page */
    case A_HLTH: G.sheet = SH_NONE; go(S_HEALTH); break;
    case A_CARD: { /* the card: a warning or an error opens what the AI saw, otherwise Print details */
        paddy_pcard_t cc;
        paddy_printcard(&G.st, &G.v, now_s(), &cc);
        if (cc.level != PADDY_PC_OK && G.st.has_watch && G.st.watch_on) G.sheet = SH_AI; else go(S_DETAILS);
        break;
    }
    case A_CLOSE: G.sheet = SH_NONE; break;
    case A_V7INFO: G.sheet = SH_INFO; G.info_page = 0; break; /* the "i" and the progress card both come here */
    case A_V7ERR: G.sheet = SH_NONE; go(S_WHAT); break;
    case A_STOPASK: G.sheet = SH_STOP; break;
    case A_MORE: G.sheet = SH_MORE; break;
    case A_RESUME: post("resume", NULL, 0, 0); return;
    case A_DISMISS: G.dismissed = true; break;
    case A_WIFISCAN:
        G.wifi_scan = 1;
        if (G.cb.fetch) G.cb.fetch(PADDY_NET_WIFISCAN, G.cb.user);
        render(false);
        break;
    case A_WATCHAGAIN: /* No build plate: AI Watch looks at the bed again now */
        if (G.cb.post) G.cb.post(PADDY_NET_WATCHNOW, "", G.cb.user);
        paddy_ui_notice("Checking the bed again", false);
        break;
    case A_F: feat_act(v, k); break;
    case A_DONE: G.screen = S_HOME; G.sp = 0; G.dismissed = false; G.end_ack = end_key(); derive_view(); break;
    case A_SLOT: G.v.sel_tray = v; G.fil_sel = v; break;
    case A_STEP: {
        G.d.touched = true;
        int *t = k ? &G.d.b : &G.d.n;
        int mx = k ? 110 : 300;
        *t += v;
        if (*t < 0) *t = 0;
        if (*t > mx) *t = mx;
        break;
    }
    case A_PRE:
        G.d.touched = true;
        if (v == 0) { G.d.n = 215; G.d.b = 60; }
        else if (v == 1) { G.d.n = 250; G.d.b = 70; }
        else if (busy()) { G.conf = C_COOL; G.sheet = SH_CONFIRM; }
        else { G.d.n = 0; G.d.b = 0; }
        break;
    case A_V7SPD: post("speed", NULL, v, 0); return;
    case A_V7FAN: post("fan", "part", v, 0); return;
    case A_SPD:
        G.d.touched = true;
        if (v > 0) G.d.s = v;
        break;
    case A_APPLY:
        if (G.d.n != G.v.nozzle_target) post("heat", "nozzle", G.d.n, 0);
        if (G.d.b != G.v.bed_target) post("heat", "bed", G.d.b, 0);
        if (G.d.f != G.st.fan_part) post("fan", "part", G.d.f, 0);
        if (G.d.s != G.st.speed) post("speed", NULL, G.d.s, 0);
        G.d.touched = false;
        break;
    case A_JOG: {
        if (!paddy_move_allowed(online_ok(), G.v.mode)) return;
        char ax[2] = {(char)k, 0};
        if (paddy_jog_needs_confirm((char)k, v)) {
            G.pend_jog.axis = (char)k;
            G.pend_jog.mm = v;
            G.conf = C_JOGZ;
            G.sheet = SH_CONFIRM;
            break;
        }
        post("move", ax, v, 0);
        return;
    }
    case A_EXT:
        if (!paddy_move_allowed(online_ok(), G.v.mode)) return;
        post("extrude", NULL, v, 0);
        return;
    case A_JOGSTEP: G.jog = paddy_step_clamp(v); break;
    case A_MDONE:
        if (v >= 0 && v < G.hist.maint_count && G.cb.post) {
            char b[64];
            paddy_body_maint(b, sizeof b, G.hist.maint[v].id);
            G.cb.post(PADDY_NET_MAINT, b, G.cb.user);
        }
        return;
    case A_QHOUR:
        if (k) { G.pf.quiet_to = wrap24(G.pf.quiet_to + v); if (G.cb.save_pref) G.cb.save_pref("quiet_to", G.pf.quiet_to, G.cb.user); }
        else { G.pf.quiet_from = wrap24(G.pf.quiet_from + v); if (G.cb.save_pref) G.cb.save_pref("quiet_from", G.pf.quiet_from, G.cb.user); }
        break;
    case A_ADARK: { /* the dark hours: the two hours are never the same */
        if (G.view) {
            paddy_ui_notice("This screen is view only. Sign in with the full PIN to change this.", true);
            return;
        }
        int *me = k ? &G.pf.dark_to : &G.pf.dark_from, *other = k ? &G.pf.dark_from : &G.pf.dark_to;
        int hh = wrap24(*me + v);
        if (hh == *other) hh = wrap24(hh + v);
        *me = hh;
        if (G.cb.save_pref) G.cb.save_pref(k ? "dark_to" : "dark_from", hh, G.cb.user);
        ambient_post();
        break;
    }
    case A_UNITS:
        G.pf.units = v;
        if (G.cb.save_pref) G.cb.save_pref("units", v, G.cb.user);
        break;
    case A_CLOCK:
        G.pf.clock24 = v != 0;
        if (G.cb.save_pref) G.cb.save_pref("clock24", v, G.cb.user);
        break;
    case A_OFFMIN:
        G.pf.off_min = paddy_off_clamp(v);
        if (G.cb.save_pref) G.cb.save_pref("saver_off", G.pf.off_min, G.cb.user);
        break;
    case A_DIM:
        G.pf.dim = paddy_dim_clamp(v);
        if (G.cb.save_pref) G.cb.save_pref("dim", G.pf.dim, G.cb.user);
        if (G.idle.saver && G.saver_stage == PADDY_SCREEN_DIM) bl_set(saver_dim_pct());
        break;
    case A_PLEVEL:
        G.pf.pres_level = paddy_motion_level_clamp(v);
        if (G.cb.save_pref) G.cb.save_pref("pres_lvl", G.pf.pres_level, G.cb.user);
        presence_post();
        break;
    case A_IDLE:
        G.pf.idle_min = paddy_idle_clamp(v);
        if (G.cb.save_pref) G.cb.save_pref("idle", G.pf.idle_min, G.cb.user);
        break;
    case A_TZ:
        G.pf.tz_min += v;
        if (G.pf.tz_min < -720) G.pf.tz_min = -720;
        if (G.pf.tz_min > 840) G.pf.tz_min = 840;
        if (G.cb.save_pref) G.cb.save_pref("tz", G.pf.tz_min, G.cb.user);
        break;
    case A_SZONE: { /* step through the common zones; "" is automatic. The server stores it and every screen follows. */
        static const char *const ZL[] = {"", "America/New_York", "America/Chicago", "America/Denver", "America/Los_Angeles", "America/Anchorage",
                                         "Pacific/Honolulu", "America/Toronto", "America/Sao_Paulo", "Europe/London", "Europe/Paris",
                                         "Europe/Berlin", "Europe/Moscow", "Asia/Dubai", "Asia/Kolkata", "Asia/Shanghai", "Asia/Tokyo",
                                         "Australia/Sydney", "Pacific/Auckland", "UTC"};
        const int zn = (int)(sizeof ZL / sizeof ZL[0]);
        int cur = 0;
        for (int i = 1; i < zn; i++)
            if (!strcmp(G.st.zone_name, ZL[i])) cur = i;
        cur = ((cur + (v > 0 ? 1 : -1)) % zn + zn) % zn;
        char zb[100];
        paddy_body_zone(zb, sizeof zb, ZL[cur]);
        if (G.cb.post) G.cb.post(PADDY_API_COSTS_SET, zb, G.cb.user);
        break;
    }
    case A_CLEAN: clean_start(); return;
    case A_PHOTO:
        if (v >= 0 && v < G.snap_n && G.cb.post) {
            paddy_snap_title(&G.snaps[v], G.photo_title, sizeof G.photo_title);
            G.photo = NULL;
            G.photo_open = true;
            build_photo();
            G.cb.post(PADDY_NET_PHOTO, G.snaps[v].name, G.cb.user);
        }
        return;
    case A_HELP: help_open_here(); return;
    case A_HELPLIST: help_sync(); paddy_help_open_list(); return;
    case A_PHOTOX:
        G.photo_open = false;
        G.photo = NULL;
        build_photo();
        return;
    case A_AL: alert_action(v, k); return;
    case A_STYLE: /* Settings > Theme: Pro or Playful, whatever the appearance */
        G.pf.style = paddy_style_clamp(v);
        G.safe_style = 0;
        G.auto_shown = -1;
        if (G.cb.save_pref) G.cb.save_pref("style", G.pf.style, G.cb.user);
        if (G.cb.save_pref) G.cb.save_pref("theme", G.pf.theme, G.cb.user); /* the old single value is replaced for good */
        break;
    case A_THEME: /* Settings > Appearance: Dark, Light or Auto */
        G.pf.theme = paddy_appearance_clamp(v);
        v = G.pf.theme;
        if (G.cb.save_pref) G.cb.save_pref("style", G.pf.style, G.cb.user);
        G.auto_resolved = true; /* a choice made now is not a boot: no held palette */
        G.auto_shown = -1; /* Auto works its answer out again; a tap on a button changes the palette at once, without the fade */
        if (v == 2) paddy_amb_reset(&G.amb); /* numbers from an earlier time say nothing about the room now */
        if (G.cb.save_pref) G.cb.save_pref("theme", v, G.cb.user);
        ambient_sync();
        break;
    case A_VOLUME:
        G.pf.volume = paddy_volume_clamp(v);
        if (G.cb.save_pref) G.cb.save_pref("volume", G.pf.volume, G.cb.user);
        play(PADDY_TONE_SUCCESS); /* a sample at the new loudness */
        break;
    case A_SOUND:
        G.pf.sound = v;
        if (G.cb.save_pref) G.cb.save_pref("sound", v, G.cb.user);
        play(PADDY_TONE_SUCCESS); /* a sample, as the web app does; silent when Off */
        break;
    case A_PAIRRETRY:
        paddy_pair_start(&G.pair);
        if (G.cb.pair) G.cb.pair(PADDY_PAIRCMD_RETRY, G.cb.user);
        break;
    case A_USEPIN:
        G.use_pin = true;
        G.pin[0] = 0;
        if (G.cb.pair) G.cb.pair(PADDY_PAIRCMD_PIN, G.cb.user);
        break;
    case A_USECODE:
        G.use_pin = false;
        paddy_pair_start(&G.pair);
        if (G.cb.pair) G.cb.pair(PADDY_PAIRCMD_CODE, G.cb.user);
        break;
    case A_PIN:
        if (strlen(G.pin) < 12) {
            size_t n = strlen(G.pin);
            G.pin[n] = (char)('0' + v);
            G.pin[n + 1] = 0;
            G.pin_err[0] = 0;
            if (n + 1 == 8 && G.cb.login && !G.pin_busy) { /* the pad has 8 dots: a full PIN goes in by itself */
                G.pin_busy = true;
                G.cb.login(G.pin, G.cb.user);
                G.pin[0] = 0;
            }
        }
        break;
    case A_PINX:
        if (G.pin[0]) G.pin[strlen(G.pin) - 1] = 0;
        break;
    case A_PINGO:
        if (G.cb.login && !G.pin_busy && strlen(G.pin) >= 6) {
            G.pin_busy = true;
            G.cb.login(G.pin, G.cb.user);
        }
        G.pin[0] = 0;
        break;
    case A_OVT: G.overlays = !G.overlays; break;
    case A_CAMFS: G.cam_fs = v != 0; G.overlays = true; break; /* the live view's Full screen, and Exit from it */
    case A_HUD: G.hud_off = !G.hud_off; break;
    case A_OTA: /* v 0: check for a newer Tab5 build; v 1: install it */
        if (G.view || G.ota.state == PADDY_OTA_CHECKING || G.ota.state == PADDY_OTA_LOADING || G.ota.state == PADDY_OTA_RESTART) break;
        G.ota.state = v ? PADDY_OTA_LOADING : PADDY_OTA_CHECKING;
        G.ota.pct = 0;
        snprintf(G.ota.text, sizeof G.ota.text, "%s", v ? "Starting the download..." : "Checking...");
        if (G.cb.post) G.cb.post(v ? PADDY_NET_OTA_INSTALL : PADDY_NET_OTA_CHECK, "", G.cb.user);
        if (v) ota_overlay_update(); /* the one calm screen, at once */
        G.rev++;
        break;
    case A_WIFIPICK: /* a nearby network from the list: the join page opens with its name filled in, only the password is left to type */
        if (v >= 0 && v < G.wifi_n) snprintf(G.setup_ssid, sizeof G.setup_ssid, "%s", G.wifi_ssid[v]);
        G.setup = true;
        G.first_boot = false;
        break;
    case A_SETUP: G.setup = true; G.first_boot = false; break;
    case A_SETUPCANCEL: G.setup = false; break;
    case A_SHOWPW:
        if (G.ta_pass && G.show_btn) {
            bool hide = !lv_textarea_get_password_mode(G.ta_pass);
            lv_textarea_set_password_mode(G.ta_pass, hide);
            lv_label_set_text(lv_obj_get_child(G.show_btn, 0), hide ? "Show" : "Hide");
        }
        return;
    case A_USEFOUND:
        if (G.ta_srv) {
            lv_textarea_set_text(G.ta_srv, G.found);
            setup_check();
        }
        return;
    case A_SETUPSAVE:
        if (G.cb.save_setup && G.ta_ssid && G.ta_pass && G.ta_srv)
            G.cb.save_setup(lv_textarea_get_text(G.ta_ssid), lv_textarea_get_text(G.ta_pass), lv_textarea_get_text(G.ta_srv), G.cb.user);
        G.setup = false;
        break;
    default: break;
    }
    if (a == A_PIN || a == A_PINX || a == A_PINGO) {
        pin_refresh();
        if (a == A_PINGO) render(false);
        return;
    }
    presence_sync(); /* the Test screen runs the front camera while it is open */
    render(true);
}

static void on_click(lv_event_t *e) {
    if (lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_DISABLED)) return;
    ab_t *a = lv_event_get_user_data(e);
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && !tap_ok(a ? (a->a * 100003) ^ (a->v * 131) ^ a->k : 1)) return; /* the control is told apart by what it does: screens are rebuilt, so an address would repeat */
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        /* the fan slider */
        lv_obj_t *s = lv_event_get_target_obj(e);
        G.d.touched = true;
        G.d.f = (int)lv_slider_get_value(s);
        if (G.sub_l) {
            char t[24];
            snprintf(t, sizeof t, "Fan %d%%", G.d.f);
            lv_label_set_text(G.sub_l, t);
        }
        return;
    }
    if (a) {
        play(PADDY_TONE_TAP);
        act(a->a, a->v, a->k);
    }
}

static void sw_cb(lv_event_t *e) {
    int which = (int)(intptr_t)lv_event_get_user_data(e);
    bool on = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
    play(PADDY_TONE_TAP);
    if (which == 5) { /* Wake when someone is near */
        if (G.view) {
            paddy_ui_notice("This screen is view only. Sign in with the full PIN to change this.", true);
            render(true);
            return;
        }
        G.pf.presence = on;
        if (G.cb.save_pref) G.cb.save_pref("presence", on, G.cb.user);
        presence_post();
        presence_sync();
        render(true);
        return;
    }
    if (which == 6) { /* Auto brightness */
        if (G.view) {
            paddy_ui_notice("This screen is view only. Sign in with the full PIN to change this.", true);
            render(true);
            return;
        }
        G.pf.auto_bright = on;
        if (G.cb.save_pref) G.cb.save_pref("auto_br", on, G.cb.user);
        ambient_post();
        render(true);
        return;
    }
    if (which == 3) {
        G.pf.quiet_on = on;
        if (G.cb.save_pref) G.cb.save_pref("quiet_on", on, G.cb.user);
    } else if (which == 4) {
        G.pf.cam_home = on;
        G.home_page = on ? 1 : 0;
        if (G.cb.save_pref) G.cb.save_pref("camhome", on, G.cb.user);
    } else if (which == 7) {
        G.pf.dim_cols = on;
        if (G.cb.save_pref) G.cb.save_pref("dimcols", on, G.cb.user);
    } else if (which == 1) {
        G.pf.tint = on;
        if (G.cb.save_pref) G.cb.save_pref("tint", on, G.cb.user);
    } else {
        G.pf.anim = on;
        if (G.cb.save_pref) G.cb.save_pref("anim", on, G.cb.user);
    }
    render(true);
}

/* ---------- Auto appearance: the fade between the two palettes, and the backlight following the room ---------- */
/* A change of palette never redraws in one hard step. A cover in the new page color fades in over the old screen (260 ms), the screens
 * are rebuilt under it in the new palette, and the cover fades out (380 ms). While the saver or the update page is up nobody sees the
 * change, so it is made at once. */
static void cover_exec(void *o, int32_t v) { lv_obj_set_style_bg_opa((lv_obj_t *)o, (lv_opa_t)v, 0); }
static void theme_fade_done(lv_anim_t *a) {
    (void)a;
    G.fading = false;
    lv_obj_add_flag(G.fade_l, LV_OBJ_FLAG_HIDDEN);
}
static void theme_fade_mid(lv_anim_t *a) {
    (void)a;
    G.auto_shown = G.fade_to; /* the cover hides everything: swap the palette now */
    auto_note(G.auto_shown);
    G.rev++;
    render(true);
    lv_obj_move_foreground(G.fade_l);
    lv_anim_t out;
    lv_anim_init(&out);
    lv_anim_set_var(&out, G.fade_l);
    lv_anim_set_exec_cb(&out, cover_exec);
    lv_anim_set_values(&out, 255, 0);
    lv_anim_set_duration(&out, 380);
    lv_anim_set_completed_cb(&out, theme_fade_done);
    lv_anim_start(&out);
}
/* the page color of a look, without switching to it */
static lv_color_t look_bg(int look) {
    const pal_t keep = P;
    const int kl = s_look, kd = s_dimmix;
    load_pal(look);
    lv_color_t bg = P.bg;
    P = keep; s_look = kl; s_dimmix = kd;
    return bg;
}
static void theme_fade_start(int to) {
    G.fading = true;
    G.fade_to = to;
    lv_obj_set_style_bg_color(G.fade_l, look_bg(paddy_look_for(G.pf.style, PADDY_TH_AUTO, to == 1)), 0); /* the new page color */
    lv_obj_set_style_bg_opa(G.fade_l, 0, 0);
    lv_obj_remove_flag(G.fade_l, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(G.fade_l);
    lv_anim_t in;
    lv_anim_init(&in);
    lv_anim_set_var(&in, G.fade_l);
    lv_anim_set_exec_cb(&in, cover_exec);
    lv_anim_set_values(&in, 0, 255);
    lv_anim_set_duration(&in, 260);
    lv_anim_set_completed_cb(&in, theme_fade_mid);
    lv_anim_start(&in);
}

/* Once a second: Auto's answer changed (the room, or the clock): fade to it. */
static void theme_follow(void) {
    if (G.pf.theme != 2 || G.fading || !G.root || !G.fade_l) return;
    int want = auto_target();
    if (G.auto_shown < 0) { G.auto_shown = want; auto_note(want); return; }
    if (want == G.auto_shown) return;
    if (G.idle.saver || ota_busy()) {
        G.auto_shown = want;
        auto_note(want);
        G.rev++;
        render(true);
        return;
    }
    theme_fade_start(want);
}

/* Once a second: a lit screen heads for the room's backlight level (not while the saver, a wake or the update owns the light). */
static void bl_follow(void) {
    if (G.idle.saver || G.saver_waking || ota_busy()) return;
    int t = full_pct();
    if (t != G.bl_tgt) bl_head_to(t);
}

void paddy_ui_ambient(int luma) { paddy_amb_sample(&G.amb, luma, lv_tick_get()); }
int paddy_ui_theme_shown(void) { return eff_theme(); }
void paddy_ui_set_tint_pref(bool on) { G.pf.tint = on; G.rev++; }
void paddy_ui_set_style_pref(int style) { G.pf.style = paddy_style_clamp(style); G.auto_shown = -1; G.rev++; render(true); }
void paddy_ui_set_appearance_pref(int a) { G.pf.theme = paddy_appearance_clamp(a); G.auto_resolved = true; G.auto_shown = -1; G.rev++; render(true); }
void paddy_ui_set_theme_pref(int pref) { int sty, app; paddy_theme_migrate(pref, &sty, &app); G.pf.style = sty; G.pf.theme = app; G.auto_shown = -1; G.rev++; render(true); } /* the simulator and tests */
void paddy_ui_set_units_pref(int u) { G.pf.units = u; G.rev++; render(true); }
void paddy_ui_set_anim_pref(bool on) { G.pf.anim = on; G.rev++; render(true); }
/* tests: the main text of the look on screen, normal and dimmed, against the column background and the page: WCAG ratios */
void paddy_ui_dim_probe(double *normal_rail, double *dimmed_rail, double *dimmed_page, bool *differs) {
    uint32_t t = lv_color_to_u32(P.text) & 0xffffff, r = lv_color_to_u32(P.rail) & 0xffffff, bgp = lv_color_to_u32(P.bg) & 0xffffff;
    uint32_t d = lv_color_to_u32(lv_color_mix(P.text, P.rail, (uint8_t)s_dimmix)) & 0xffffff;
    *normal_rail = paddy_v7_contrast(t, r);
    *dimmed_rail = paddy_v7_contrast(d, r);
    *dimmed_page = paddy_v7_contrast(d, bgp);
    *differs = d != t;
}
void paddy_ui_set_dim_pref(bool on) { G.pf.dim_cols = on; G.rev++; render(true); }
bool paddy_ui_cols_dimmed(void) { return G.cols_dim; }
bool paddy_ui_fading(void) { return G.fading; }
int paddy_ui_backlight_target(void) { return G.idle.saver ? G.bl_cur : G.bl_tgt; }
bool paddy_ui_ambient_wanted(void) { return G.amb_want; }
bool paddy_ui_ambient_live(void) { return G.pf.theme == 2 && amb_camera_ok() && paddy_amb_live(&G.amb, lv_tick_get()); }

static void clock_tick(lv_timer_t *t) {
    (void)t;
    if (G.show == PADDY_SHOW_NO_WIFI && G.off_sub) {
        const char *w = G.wifi_status;
        const char *want = (!strncmp(w, "Could not", 9) || !strncmp(w, "The Wi-Fi radio", 15)) ? w : "Just a moment";
        if (strcmp(want, lv_label_get_text(G.off_sub)) != 0) lv_label_set_text(G.off_sub, want);
    }
    if (G.show == PADDY_SHOW_PRINTER_OFFLINE && G.off_sub) { /* "Last seen N min ago" */
        char h[64], t[96];
        paddy_offline_text(G.show, G.have_state ? &G.st : NULL, now_s(), h, sizeof h, t, sizeof t);
        if (strcmp(t, lv_label_get_text(G.off_sub)) != 0) lv_label_set_text(G.off_sub, t);
    }
}

/* ---------- public API ---------- */

void paddy_ui_init(const paddy_ui_cbs_t *cbs, const paddy_ui_prefs_t *prefs) {
    /* a second init (the simulator does this) drops the old timers; they point into the old screens */
    if (G.clock_timer) lv_timer_delete(G.clock_timer);
    if (G.tick_timer) lv_timer_delete(G.tick_timer);
    if (G.toast_timer) lv_timer_delete(G.toast_timer);
    if (G.hold_timer) lv_timer_delete(G.hold_timer);
    if (G.bl_timer) lv_timer_delete(G.bl_timer);
    memset(&G, 0, sizeof G);
    G.boot_ms = lv_tick_get();
    G.cb = *cbs;
    G.pf = *prefs;
    G.auto_shown = -1;
    G.bl_cur = G.bl_tgt = 100; /* main.c turns the light on at full */
    paddy_amb_init(&G.amb);
    G.pf.dark_from = paddy_amb_hour_clamp(G.pf.dark_from, PADDY_AMB_DARK_FROM);
    G.pf.dark_to = paddy_amb_hour_clamp(G.pf.dark_to, PADDY_AMB_DARK_TO);
    if (G.pf.dark_from == G.pf.dark_to) { G.pf.dark_from = PADDY_AMB_DARK_FROM; G.pf.dark_to = PADDY_AMB_DARK_TO; } /* an empty window (also 0 and 0 from an old caller): the usual one */
    G.link = PADDY_LINK_DOWN;
    G.show = PADDY_SHOW_NO_WIFI;
    G.overlays = true;
    G.jog = PADDY_STEP_10;
    G.pf.idle_min = paddy_idle_clamp(G.pf.idle_min);
    G.pf.off_min = paddy_off_clamp(G.pf.off_min);
    G.pf.dim = paddy_dim_clamp(G.pf.dim);
    G.pf.pres_level = paddy_motion_level_clamp(G.pf.pres_level);
    if (G.pf.quiet_from < 0 || G.pf.quiet_from > 23) G.pf.quiet_from = 22;
    if (G.pf.quiet_to < 0 || G.pf.quiet_to > 23) G.pf.quiet_to = 7;
    paddy_cool_init(&G.cool);
    paddy_heat_init(&G.heat);
    paddy_al_init(&G.al);
    load_pal(EFF_THEME());
    look_log();
    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(lv_layer_top()); /* a second init (the simulator does this) starts from a clean screen */
    lv_obj_clean(scr);
    lv_obj_remove_style_all(scr);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(scr, hx(0x000000), 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    G.root = holder(scr, 0, 0, PADDY_W, PADDY_H);
    lv_obj_set_style_bg_opa(G.root, LV_OPA_COVER, 0);
    G.sheet_l = holder(lv_layer_top(), 0, 0, PADDY_W, PADDY_H);
    lv_obj_add_flag(G.sheet_l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(G.sheet_l, hx(0x000000), 0);
    lv_obj_set_style_bg_opa(G.sheet_l, LV_OPA_60, 0);
    lv_obj_add_flag(G.sheet_l, LV_OBJ_FLAG_HIDDEN);
    alert_init();
    photo_init();
    toast_init();
    ota_overlay_init();
    timeout_init();
    lost_init();
    G.full_l = holder(lv_layer_top(), 0, 0, PADDY_W, PADDY_H);
    lv_obj_add_flag(G.full_l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(G.full_l, LV_OBJ_FLAG_HIDDEN);
    help_init(); /* the lessons sit above the pages and the sign-in screens, under the idle screen */
    saver_init(); /* the idle screen and cleaning mode sit above everything */
    clean_init();
    G.fade_l = holder(lv_layer_top(), 0, 0, PADDY_W, PADDY_H); /* the Auto appearance cross fade; it never takes a touch */
    lv_obj_remove_flag(G.fade_l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(G.fade_l, 0, 0);
    lv_obj_add_flag(G.fade_l, LV_OBJ_FLAG_HIDDEN);
    /* the confirm sheet sits above the full-screen layer's own content only for the page; keep it under offline/PIN */
    lv_obj_move_background(G.sheet_l);
    G.clock_timer = lv_timer_create(clock_tick, 30000, NULL);
    G.ota_next_s = 60;
    G.fil_sel = -1;
    G.home_page = G.pf.cam_home ? 1 : 0;
    G.tick_timer = lv_timer_create(tick_cb, 1000, NULL);
    lv_timer_create(cols_timer_cb, 150, NULL);
    render(true);
}

void paddy_ui_set_link(paddy_link_t link) {
    if (link != PADDY_LINK_DOWN && G.down_pending) { /* it came back (or needs a sign-in) inside the grace time: nothing was ever shown */
        G.down_pending = false;
        render(true); /* the Wi-Fi icon goes back to green */
    }
    if (link == PADDY_LINK_DOWN && G.link == PADDY_LINK_LIVE && G.have_state) {
        if (!G.down_pending) { G.down_pending = true; G.down_at = lv_tick_get(); render(true); } /* the icon turns amber */
        return;
    }
    if (link == G.link) return;
    if (link == PADDY_LINK_401) {
        G.use_pin = false; /* a screen that must sign in starts with pairing */
        G.pin[0] = 0;
        paddy_pair_init(&G.pair);
    }
    G.link = link;
    if (link == PADDY_LINK_LIVE) G.link_up_at = now_s();
    if (link == PADDY_LINK_401 && G.idle.saver) { /* a sign-in is needed: wake the screen */
        paddy_idle_touch(&G.idle);
        saver_hide();
    }
    if (link == PADDY_LINK_LIVE && G.cb.fetch) G.cb.fetch(PADDY_NET_HISTORY, G.cb.user); /* the learned finish-time ratio */
    render(false);
}

/* A clock that does not wrap at 49 days, for the plate-cooling samples. */
static int64_t mono_ms(void) {
    static uint32_t last;
    static int64_t total;
    uint32_t t = lv_tick_get();
    total += (uint32_t)(t - last);
    last = t;
    return total;
}

void paddy_ui_set_state(const paddy_state_t *s) {
    if (s->has_utc) { /* the server knows the zone and the daylight saving shift: the Tab5 follows it */
        int m = s->utc_offset / 60;
        if (m >= -720 && m <= 840 && m != G.pf.tz_min) {
            G.pf.tz_min = m;
            if (G.cb.save_pref) G.cb.save_pref("tz", m, G.cb.user);
        }
    }
    if (s->has_presence) { /* the server keeps "Wake when someone is near"; the Tab5 follows it (not for a moment after a change made here) */
        if (G.pres_hold && (uint32_t)(lv_tick_get() - G.pres_hold_at) >= 4000) G.pres_hold = false;
        if (!G.pres_hold) {
            int lv = paddy_motion_level_clamp(s->presence_level);
            if (s->presence != G.pf.presence) {
                G.pf.presence = s->presence;
                if (G.cb.save_pref) G.cb.save_pref("presence", s->presence, G.cb.user);
            }
            if (lv != G.pf.pres_level) {
                G.pf.pres_level = lv;
                if (G.cb.save_pref) G.cb.save_pref("pres_lvl", lv, G.cb.user);
            }
        }
    }
    if (s->has_ambient) { /* the server keeps Auto brightness and the dark hours; the Tab5 follows (not for a moment after a change made here) */
        if (G.amb_hold && (uint32_t)(lv_tick_get() - G.amb_hold_at) >= 4000) G.amb_hold = false;
        if (!G.amb_hold) {
            int f = paddy_amb_hour_clamp(s->dark_from, G.pf.dark_from), t = paddy_amb_hour_clamp(s->dark_to, G.pf.dark_to);
            if (f == t) { f = G.pf.dark_from; t = G.pf.dark_to; }
            if (s->auto_bright != G.pf.auto_bright) {
                G.pf.auto_bright = s->auto_bright;
                if (G.cb.save_pref) G.cb.save_pref("auto_br", s->auto_bright, G.cb.user);
            }
            if (f != G.pf.dark_from) {
                G.pf.dark_from = f;
                if (G.cb.save_pref) G.cb.save_pref("dark_from", f, G.cb.user);
            }
            if (t != G.pf.dark_to) {
                G.pf.dark_to = t;
                if (G.cb.save_pref) G.cb.save_pref("dark_to", t, G.cb.user);
            }
        }
    }
    G.raw = *s;
    G.st = *s;
    opt_overlay(&G.st);
    G.have_state = true;
    pose_pump(); /* the server answers: fetch the poses the screens may need when it does not */
    if (G.v.mode != PADDY_MODE_PRINTING) G.dismissed = G.dismissed && G.v.mode == PADDY_MODE_LOWFIL;
    derive_view();
    paddy_mode_t m = G.v.mode;
    if (G.st.temp_unit[0]) G.pf.units = G.st.temp_unit[0] == 'F' ? PADDY_UNITS_F : PADDY_UNITS_C; /* the Tab5 always uses the server's Region and units */
    if (G.st.has_clock24) G.pf.clock24 = G.st.clock24;
    G.touch = paddy_touch_band(G.touch, G.st.online, G.st.bed_now, G.st.nozzle_now);
    paddy_cool_feed(&G.cool, m, G.st.bed_now, mono_ms());
    {   /* AI Watch raised an alert: the usual warning (or failed) tone once, and the screen wakes so it is seen */
        int wt = paddy_watch_tone(&G.st, &G.watch_last, &G.watch_primed);
        if (wt != PADDY_TONE_NONE) { play((paddy_tone_t)wt); saver_wake_for_event(); }
    }
    if (paddy_heat_feed(&G.heat, m, G.st.bed_now, G.st.bed_target, G.st.nozzle_now, G.st.nozzle_target, mono_ms())) play(PADDY_TONE_SUCCESS);
    if (G.cb.fetch && G.st.job[0] && strcmp(G.pinfo_job, G.st.job) && m != PADDY_MODE_IDLE) { /* the front page tells about the model: ask once per print */
        snprintf(G.pinfo_job, sizeof G.pinfo_job, "%s", G.st.job);
        FT.pinfo.loaded = false;
        f_get(PADDY_API_PRINTINFO);
    }
    if ((m == PADDY_MODE_PRINTING || m == PADDY_MODE_PAUSED) && G.cb.fetch && strcmp(G.objs_job, G.st.job)) {
        snprintf(G.objs_job, sizeof G.objs_job, "%s", G.st.job); /* ask once per print whether it has objects to skip */
        FT.obj.loaded = false;
        f_get(PADDY_API_OBJECTS);
    }
    if (m != G.last_mode) {
        /* a print started or ended: the finish-time ratio may have changed */
        if ((m == PADDY_MODE_DONE || m == PADDY_MODE_PRINTING) && G.cb.fetch) G.cb.fetch(PADDY_NET_HISTORY, G.cb.user);
        /* a screen that is dimmed must not hide a problem */
        if (m == PADDY_MODE_RUNOUT || m == PADDY_MODE_LOWFIL || m == PADDY_MODE_FAILED) saver_wake_for_event();
        G.last_mode = m;
    }
    {   /* a new alarm (the AI or a watchdog going from fine to a warning, or from a warning to an error) is not left hidden on a dark screen */
        static int last_lvl;
        paddy_pcard_t pk;
        paddy_printcard(&G.st, &G.v, 0, &pk);
        if ((int)pk.level > last_lvl) saver_wake_for_event();
        last_lvl = (int)pk.level;
    }
    bool door_open = G.st.door && G.st.caps_door;
    if (door_open && !G.prev_door) saver_wake_for_event(); /* the door was opened */
    G.prev_door = door_open;
    render(false); /* settles G.show before the prompt decides */
    /* "Want alerts about this print?" for a print that just started */
    if (paddy_al_should_close(&G.al, &G.st)) {
        al_close_now();
    } else if (!ota_busy() && G.show == PADDY_SHOW_NORMAL && paddy_al_should_open(&G.al, &G.st, now_s()) && G.sheet == SH_NONE && !G.setup &&
               G.link == PADDY_LINK_LIVE) {
        paddy_al_open(&G.al, &G.st);
        G.people_state = 0;
        build_alert();
    }
}

void paddy_ui_set_photo(const lv_image_dsc_t *img) {
    if (!img) { /* it could not be loaded: close the viewer (the caller says why with paddy_ui_notice) */
        G.photo_open = false;
        G.photo = NULL;
    } else if (G.photo_open) { /* a late answer after the person closed the viewer is dropped */
        G.photo = img;
    }
    build_photo();
}

static void ota_overlay_init(void) {
    G.ota_l = box(lv_layer_top(), 0, 0, PADDY_W, PADDY_H, hx(0x0b0c0e), 0);
    G.ota_title = lab(G.ota_l, "Installing update", 64, hx(0xffffff), 0, 230, PADDY_W, LV_TEXT_ALIGN_CENTER);
    G.ota_sub = lab(G.ota_l, "Keep the power on.", 34, hx(0xa6adb8), 0, 320, PADDY_W, LV_TEXT_ALIGN_CENTER);
    G.ota_bar = box(G.ota_l, 340, 410, 600, 16, hx(0x33363e), 8);
    G.ota_fill = box(G.ota_bar, 0, 0, 0, 16, hx(0x00ae42), 8);
    G.ota_pct = lab(G.ota_l, "", 30, hx(0xa6adb8), 0, 446, PADDY_W, LV_TEXT_ALIGN_CENTER);
    G.ota_stat = lab(G.ota_l, "", 28, hx(0xa6adb8), 0, 500, PADDY_W, LV_TEXT_ALIGN_CENTER);
    lv_obj_add_flag(G.ota_l, LV_OBJ_FLAG_HIDDEN);
}
/* Redrawn at most twice a second, and only the bar and two small texts: never the page under it. */
static void ota_overlay_update(void) {
    if (!G.ota_l) return;
    bool first = lv_obj_has_flag(G.ota_l, LV_OBJ_FLAG_HIDDEN);
    uint32_t now = lv_tick_get();
    static char last_txt[96];
    bool same_txt = !strcmp(last_txt, G.ota.text);
    if (!first && same_txt && G.ota.state == G.ota_drawn_state && (uint32_t)(now - G.ota_drawn_ms) < 500) return;
    snprintf(last_txt, sizeof last_txt, "%s", G.ota.text);
    G.ota_drawn_ms = now;
    G.ota_drawn_state = G.ota.state;
    if (first) {
        lv_obj_remove_flag(G.ota_l, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(G.ota_l);
    }
    if (first) { /* the update page follows the chosen look, like every other full screen */
        lv_obj_set_style_bg_color(G.ota_l, P.bg, 0);
        lv_obj_set_style_text_color(G.ota_title, P.text, 0);
        lv_obj_set_style_text_color(G.ota_sub, P.dim, 0);
        lv_obj_set_style_text_color(G.ota_pct, P.dim, 0);
        lv_obj_set_style_text_color(G.ota_stat, P.dim, 0);
        lv_obj_set_style_bg_color(G.ota_bar, P.card2, 0);
        lv_obj_set_style_bg_color(G.ota_fill, P.acc, 0);
    }
    bool restart = G.ota.state == PADDY_OTA_RESTART;
    lv_label_set_text(G.ota_title, restart ? "Restarting" : "Installing update");
    lv_label_set_text(G.ota_sub, restart ? "The Tab5 starts again by itself." : "Keep the power on.");
    int pct = restart ? 100 : G.ota.pct < 0 ? 0 : G.ota.pct > 100 ? 100 : G.ota.pct;
    lv_obj_set_width(G.ota_fill, 600 * pct / 100);
    char t[16];
    snprintf(t, sizeof t, "%d%%", pct);
    lv_label_set_text(G.ota_pct, t);
    bool plain = !G.ota.text[0] || !strcmp(G.ota.text, "Downloading...") || restart;
    lv_label_set_text(G.ota_stat, plain ? "" : G.ota.text); /* Waiting for Paddy... or Reconnecting... */
}

/* A pose that matters to something that is built once (the saver block, the update page) is added when it arrives. Both stay still:
 * the saver already moves about and the update page is one calm picture. */
static void pose_apply_extra(int i) {
    if (!PO[i].dsc) return;
    if (i == POSE_SLEEPING && G.saver_blk && !G.saver_pose) {
        G.saver_pose = pose_img(G.saver_blk, PO[i].dsc, SAVER_W / 2 - 55, SV_CARD_Y + 200, 110, false);
        lv_obj_set_style_image_opa(G.saver_pose, LV_OPA_40, 0);
        if (G.saver_mi) lv_obj_add_flag(G.saver_mi, LV_OBJ_FLAG_HIDDEN);
    }
    if (i == POSE_UPDATING && G.ota_l && !G.ota_pose) G.ota_pose = pose_img(G.ota_l, PO[i].dsc, 640 - 90, 40, 180, false);
}

void paddy_ui_set_update(int state, int pct, const char *text) {
    if (state == PADDY_OTA_FAILED && G.ota.state != PADDY_OTA_LOADING) G.ota_next_s = 300; /* a look that failed: try again in 5 minutes */
    bool was_busy = ota_busy();
    bool badge = (state == PADDY_OTA_AVAILABLE) != (G.ota.state == PADDY_OTA_AVAILABLE) || (state == PADDY_OTA_LOADING && G.ota.state == PADDY_OTA_AVAILABLE);
    G.ota.state = state;
    G.ota.pct = pct;
    snprintf(G.ota.text, sizeof G.ota.text, "%s", text ? text : "");
    if (ota_busy()) { ota_overlay_update(); return; }
    if (was_busy) { /* it ended: give the pages back */
        if (G.ota_l) lv_obj_add_flag(G.ota_l, LV_OBJ_FLAG_HIDDEN);
        G.rev++;
        render(true);
        if (state == PADDY_OTA_FAILED) paddy_ui_notice(G.ota.text[0] ? G.ota.text : "The update did not install.", true);
        return;
    }
    if (G.screen == S_NETWORK || badge) {
        G.rev++;
        render(true);
    }
}

void paddy_ui_test_no_wifi(void) {
    G.wifi_up = false;
    G.boot_ms = lv_tick_get(); /* a fresh start: the start-up screen's time begins now */
    G.rev++;
    render(true);
}

void paddy_ui_set_role(bool view_only) {
    if (G.view == view_only) return;
    G.view = view_only;
    G.rev++;
    render(true);
}

void paddy_ui_set_safe_style(int style) { G.safe_style = paddy_style_clamp(style); }
void paddy_ui_notice(const char *msg, bool bad) {
    if (!G.toast_l || !msg || !msg[0] || ota_busy()) return;
    char t[200];
    paddy_trim_text(msg, t, sizeof t);
    lv_label_set_text(G.toast_txt, t);
    lv_obj_set_style_bg_color(G.toast_l, bad ? hx(0x7a2420) : hx(0x2a2a2c), 0);
    lv_obj_remove_flag(G.toast_l, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(G.toast_l);
    lv_timer_reset(G.toast_timer);
    lv_timer_resume(G.toast_timer);
    G.toast_since = lv_tick_get();
}

void paddy_ui_on_http(int what, int status, const char *body, size_t len) {
    char toast[100];
    if (what >= PADDY_API_SERVER && what < PADDY_API_LAST) { feat_http(what, status, body, len); return; }
    switch (what) {
    case PADDY_NET_WIFISCAN: {
        G.wifi_n = 0;
        const char *p = body;
        const char *end = body + len;
        while (p < end && G.wifi_n < 8) {
            const char *tab = memchr(p, '\t', (size_t)(end - p));
            const char *nl = memchr(p, '\n', (size_t)(end - p));
            if (!tab || !nl || tab > nl) break;
            size_t sl = (size_t)(tab - p);
            if (sl > 32) sl = 32;
            memcpy(G.wifi_ssid[G.wifi_n], p, sl);
            G.wifi_ssid[G.wifi_n][sl] = 0;
            G.wifi_rssi[G.wifi_n] = (int8_t)atoi(tab + 1);
            G.wifi_n++;
            p = nl + 1;
        }
        G.wifi_scan = 2;
        G.rev++;
        render(false);
        break;
    }
    case PADDY_NET_HISTORY:
        if (status == 200 && paddy_hist_parse(body, len, &G.hist)) G.hist_state = 2;
        else if (G.hist_state == 1) G.hist_state = 3;
        G.rev++;
        render(false);
        break;
    case PADDY_NET_AUDIT:
        if (status == 200) {
            int n = paddy_audit_parse(body, len, G.audit, PADDY_AUDIT_MAX);
            if (n >= 0) { G.audit_n = n; G.audit_state = 2; }
            else G.audit_state = 3;
        } else {
            G.audit_state = 3;
        }
        G.rev++;
        render(false);
        break;
    case PADDY_NET_PEOPLE: {
        int n = status == 200 ? paddy_people_parse(body, len, G.people, PADDY_PEOPLE_MAX) : -1;
        G.people_n = n < 0 ? 0 : n;
        G.people_state = n < 0 ? 3 : 2;
        if (n >= 0) paddy_al_people_loaded(&G.al, n);
        build_alert();
        break;
    }
    case PADDY_NET_SNAPS: {
        int n = status == 200 ? paddy_snaps_parse(body, len, G.snaps, PADDY_SNAP_MAX) : -1;
        G.snap_n = n < 0 ? 0 : n;
        G.snap_state = n < 0 ? 3 : 2;
        G.rev++;
        render(false);
        break;
    }
    case PADDY_NET_MAINT:
        if (status == 204 || status == 200) {
            if (G.cb.fetch) G.cb.fetch(PADDY_NET_HISTORY, G.cb.user); /* the bars start again from zero */
        } else {
            char t[120];
            paddy_al_status_text(status, body, t, sizeof t);
            paddy_ui_notice(t, true);
            play(PADDY_TONE_ERROR);
        }
        break;
    case PADDY_NET_SUBSCRIBE: case PADDY_NET_CREATE: case PADDY_NET_METHOD: {
        paddy_al_op_t follow = paddy_al_result(&G.al, status, body, len, toast, sizeof toast);
        if (toast[0]) paddy_ui_notice(toast, false);
        if (follow != PADDY_AL_OP_NONE) al_post(follow);
        if (status != 200 && G.al.step != PADDY_AL_MADE) play(PADDY_TONE_ERROR); /* a wrong PIN sounds like one */
        build_alert();
        break;
    }
    default: break;
    }
}

void paddy_ui_set_login_error(const char *msg) {
    if (msg && msg[0] && strcmp(G.pin_err, msg) != 0) play(PADDY_TONE_SIGNIN); /* a wrong PIN has its own tone */
    snprintf(G.pin_err, sizeof G.pin_err, "%s", msg ? msg : "");
    G.pin_busy = false;
    pin_refresh();
}

void paddy_ui_set_pair(const paddy_pair_t *p) {
    paddy_pair_state_t was = G.pair.state;
    G.pair = *p;
    if (was != p->state) { /* one tone when the answer arrives: approved, or refused or timed out */
        if (p->state == PADDY_PAIR_APPROVED) play(PADDY_TONE_PAIROK);
        else if (p->state == PADDY_PAIR_DENIED || p->state == PADDY_PAIR_EXPIRED) play(PADDY_TONE_PAIRNO);
    }
    render(false);
}

void paddy_ui_set_pin_mode(bool pin) {
    G.use_pin = pin;
    render(true);
}

void paddy_ui_set_netinfo(const paddy_netinfo_t *n) {
    bool changed = !n || memcmp(&G.net, n, sizeof G.net) != 0;
    if (n) G.net = *n;
    if (changed && G.screen == S_WIFI) render(true);
}

void paddy_ui_set_camera(const lv_image_dsc_t *img) {
    bool had = G.cam != NULL;
    G.cam = img;
    if (img) G.cam_gaveup = false;
    else { G.cam_t0 = lv_tick_get(); G.cam_gaveup = false; } /* dropped: "Connecting" again, not "not available" */
    if ((img != NULL) != had) render(true);
}

void paddy_ui_camera_updated(void) {
    if (G.cam_prev) lv_obj_invalidate(G.cam_prev);
    if (G.cam_full) lv_obj_invalidate(G.cam_full);
}

void paddy_ui_show_setup(const char *ssid, const char *server, bool first_boot) {
    snprintf(G.setup_ssid, sizeof G.setup_ssid, "%s", ssid ? ssid : "");
    snprintf(G.setup_server, sizeof G.setup_server, "%s", server ? server : "");
    G.setup = true;
    G.first_boot = first_boot;
    if (G.idle.saver) {
        paddy_idle_touch(&G.idle);
        saver_hide();
    }
    render(true);
}

void paddy_ui_set_found_server(const char *hp) {
    snprintf(G.found, sizeof G.found, "%s", hp ? hp : "");
    if (G.found_btn) {
        if (G.found[0]) lv_obj_remove_flag(G.found_btn, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(G.found_btn, LV_OBJ_FLAG_HIDDEN);
    }
}

void paddy_ui_set_wifi_status(const char *text) {
    snprintf(G.wifi_status, sizeof G.wifi_status, "%s", text ? text : "");
    bool was = G.wifi_up;
    if (!strncmp(G.wifi_status, "Wi-Fi connected", 15)) G.wifi_up = true;
    else if (!strncmp(G.wifi_status, "Joining", 7) || !strncmp(G.wifi_status, "Could not", 9) || !strncmp(G.wifi_status, "The Wi-Fi radio", 15)) G.wifi_up = false;
    if (was != G.wifi_up && G.root) render(false);
    if (G.status_l) lv_label_set_text(G.status_l, G.wifi_status);
}

void paddy_ui_set_server_label(const char *text) {
    snprintf(G.server_label, sizeof G.server_label, "%s", text ? text : "");
}

void paddy_ui_goto(const char *name) {
    static const char *names[S_COUNT] = {"home", "details", "camera", "controls", "filaments", "settings", "display", "network",
                                         "move", "history", "maint", "notices", "activity", "sounds", "photos", "library", "file", "queue",
                                         "objects", "timelapse", "costs", "devices", "people", "find", "wifi", "printers", "printer", "presence", "prestest", "tips", "auto", "health", "about", "speed", "fans", "what", "firmware"};
    if (!strcmp(name, "clean")) { clean_start(); return; }
    if (!strcmp(name, "saver")) { saver_show(); return; }
    if (!strcmp(name, "awake")) {
        if (G.idle.saver) saver_hide();
        if (G.clean_until) { G.clean_until = 0; lv_obj_add_flag(G.clean_l, LV_OBJ_FLAG_HIDDEN); }
        return;
    }
    for (int i = 0; i < S_COUNT; i++) {
        if (!strcmp(name, names[i])) {
            G.sp = 0;
            G.screen = i;
            G.sheet = SH_NONE;
            G.setup = false;
            if (i == S_CAMERA) { G.overlays = true; G.cam_fs = false; }
            presence_sync();
            render(true);
            return;
        }
    }
}

/* The browser view of the Tab5: jump to a screen and load what it shows, as opening it by touch would. */
void paddy_ui_goto_live(const char *name) {
    paddy_ui_goto(name);
    if (G.screen != S_HOME) enter_fetch(G.screen);
}

void paddy_ui_open_sheet(const char *which) {
    if (!strcmp(which, "stop")) G.sheet = SH_STOP;
    else if (!strcmp(which, "pause")) { G.sheet = SH_CONFIRM; G.conf = C_PAUSE; }
    else if (!strcmp(which, "cancel")) { G.sheet = SH_CONFIRM; G.conf = C_CANCEL; }
    else if (!strcmp(which, "home")) { G.sheet = SH_CONFIRM; G.conf = C_HOME; }
    else if (!strcmp(which, "zdown")) { G.sheet = SH_CONFIRM; G.conf = C_JOGZ; G.pend_jog.axis = 'Z'; G.pend_jog.mm = -10; }
    render(true);
}

void paddy_ui_open_photo(const lv_image_dsc_t *img) {
    snprintf(G.photo_title, sizeof G.photo_title, "Benchy hull finished");
    G.photo_open = true;
    G.photo = NULL;
    build_photo();
    if (img) paddy_ui_set_photo(img);
}

void paddy_ui_open_alerts(const char *step) {
    paddy_al_t *a = &G.al;
    if (!strcmp(step, "close")) { al_close_now(); return; }
    paddy_al_open(a, &G.st);
    if (strcmp(step, "ask") != 0) {
        paddy_al_yes(a);
        G.people_state = G.people_n ? 2 : 1;
        if (!strcmp(step, "pin") || !strcmp(step, "pinerr")) {
            paddy_al_choose(a, 0, G.people_n ? G.people[0].name : "Quill", G.people_n ? G.people[0].id : "a1b2");
            paddy_al_digit(a, 4);
            paddy_al_digit(a, 2);
            if (!strcmp(step, "pinerr")) {
                paddy_al_digit(a, 1);
                paddy_al_digit(a, 1);
                paddy_al_go(a);
                paddy_al_result(a, 403, "That PIN is not right.\n", 23, NULL, 0);
            }
        } else if (!strcmp(step, "name") || !strcmp(step, "newpin") || !strcmp(step, "made")) {
            paddy_al_someone_new(a);
            if (strcmp(step, "name") != 0) {
                paddy_al_name_set(a, "Nova");
                paddy_al_digit(a, 3);
                paddy_al_digit(a, 1);
                paddy_al_digit(a, 4);
            }
            if (!strcmp(step, "made")) {
                const char *cr = "{\"person\":{\"id\":\"zz99\",\"name\":\"Nova\",\"methods\":[\"ntfy\"]},"
                                 "\"method\":{\"type\":\"ntfy\",\"target\":\"https://ntfy.example.com/paddy-0a1b2c3d4e5f\"}}";
                paddy_al_digit(a, 5);
                paddy_al_go(a);
                paddy_al_result(a, 200, cr, strlen(cr), NULL, 0);
            }
        } else if (!strcmp(step, "method")) {
            paddy_al_choose(a, 1, "Rover", "c3d4");
            a->step = PADDY_AL_METHOD;
        }
    }
    build_alert();
}
