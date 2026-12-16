/* The Paddy Tab5 screens. Pure LVGL: the same file runs on the Tab5 and in the
 * simulator on the Mac. Everything below must be called with the LVGL lock held. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "paddy_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PADDY_W 1280
#define PADDY_H 720

typedef struct {
    void (*cmd)(const char *json_body, void *user);   /* POST /api/cmd */
    void (*login)(const char *pin, void *user);       /* POST /api/login */
    void (*camera)(bool want, void *user);            /* start or stop the MJPEG stream */
    void (*save_pref)(const char *key, int value, void *user); /* "theme", "anim", "tint", "sound" */
    void (*save_setup)(const char *ssid, const char *pass, const char *server, void *user);
    void (*sign_out)(void *user);                     /* forget the token, show the PIN pad */
    int64_t (*now)(void *user);                       /* unix seconds on the server's clock */
    void (*sound)(int tone, void *user);              /* play a paddy_tone_t; the sound module applies the Sounds setting */
    void (*pair)(int cmd, void *user);                /* a PADDY_PAIRCMD_* from the pairing screen */
    void (*fetch)(int what, void *user);              /* GET: a PADDY_NET_HISTORY, _AUDIT or _PEOPLE; the answer comes to paddy_ui_on_http */
    void (*post)(int what, const char *body, void *user); /* POST: a PADDY_NET_MAINT, _SUBSCRIBE, _CREATE, _METHOD or _DISMISS */
    void (*backlight)(int percent, void *user);       /* the idle screen dims it (PADDY_IDLE_DIM_PCT) and wakes it (100) */
    void (*presence)(int mode, void *user);           /* the front camera may run (PADDY_PMODE_WATCH, TEST) or must stop (OFF); see "Wake when someone is near" */
    void (*ambient)(bool want, void *user);           /* Appearance is Auto and the room's brightness is wanted: the camera code takes samples (true) or stops (false) */
    void *user;
} paddy_ui_cbs_t;

/* The calls above that go to the server, and how the answer is told apart. */
enum {
    PADDY_NET_HISTORY = 1, PADDY_NET_AUDIT, PADDY_NET_PEOPLE,
    PADDY_NET_MAINT, PADDY_NET_SUBSCRIBE, PADDY_NET_CREATE, PADDY_NET_METHOD, PADDY_NET_DISMISS, PADDY_NET_WIFISCAN, /* asks the unit to scan for nearby networks; the answer is "ssid<TAB>rssi" lines through paddy_ui_on_http */
    PADDY_NET_WATCHNOW, /* POST /api/watch/test: AI Watch looks at the bed again now */
    PADDY_NET_SNAPS,  /* GET: the photo list */
    PADDY_NET_THUMB,  /* POST: body is "slot\nplate\nname"; the plate picture comes back through paddy_ui_set_thumb */
    PADDY_NET_OTA_CHECK,   /* POST: ask the server for the newest Tab5 software; the answer comes through paddy_ui_set_update */
    PADDY_NET_OTA_INSTALL, /* POST: download it, check it, install it and restart */
    PADDY_NET_PHOTO,  /* POST: body is the photo name; the picture comes back through paddy_ui_set_photo, not paddy_ui_on_http */
    PADDY_NET_POSE    /* POST: body is a pose name (ready, offline, ...); the picture comes back through paddy_ui_set_pose */
};

typedef struct {
    int theme;  /* the Appearance: 0 Dark, 1 Light, 2 Auto (an old saved 3 is migrated by the caller with paddy_theme_migrate) */
    int auto_last; /* Auto's last shown palette: 0 none, 1 dark, 2 light; the first frame of a boot uses it until the camera has a reading */
    int style;  /* the Theme: 0 Pro, 1 Playful (paddy_v7.h) */
    bool anim;  /* Animations switch */
    bool tint;  /* flat status tint */
    int sound;  /* paddy_sound_mode_t: Off, Alerts (default), All taps */
    int units;  /* PADDY_UNITS_C or PADDY_UNITS_F */
    bool clock24;
    bool quiet_on;
    int quiet_from, quiet_to; /* hours 0..23 */
    int idle_min;             /* 0 (off), 2, 5 or 10 */
    int tz_min;               /* minutes east of UTC; the server clock is UTC */
    int volume;               /* 1 Low, 2 Medium, 3 High; 0 means the default (Medium) */
    int off_min;              /* minutes after the saver starts before the screen turns off: 0 never, 10, 30, 60 */
    int dim;                  /* saver brightness: 1 Low, 2 Medium, 3 High; 0 means Medium */
    int help;                 /* the welcome tour: 100 once finished, otherwise how many times it was skipped */
    bool dim_cols;            /* "Dim side columns while active" (default on) */
    bool cam_home;            /* "Show camera on home": default off on the Tab5; the front page shows the plate picture instead */
    int tips, tipn;           /* tips: bit i set once tip i is retired; tipn: two bits per tip, how many times it was shown */
    bool presence;            /* "Wake when someone is near": off by default. The server's setting is the source, this is the Tab5's copy */
    int pres_level;           /* its sensitivity: 1 Low, 2 Medium, 3 High; 0 means Medium */
    bool auto_bright;         /* "Auto brightness": with Appearance on Auto, the backlight follows the room. The server's setting is the source */
    int dark_from, dark_to;   /* the dark window hours (0..23) Auto uses when no camera works; 0 and 0 mean 19 and 7. The server's setting is the source */
} paddy_ui_prefs_t;

/* "Wake when someone is near". The screens tell the camera code (cbs.presence) what it may do: OFF stops it, WATCH runs it while the
 * idle screen is up, TEST runs it while the Test screen is open (the live motion bar). The camera code answers with
 * paddy_ui_motion, and says whether the camera works (paddy_ui_set_presence_state). */
enum { PADDY_PMODE_OFF = 0, PADDY_PMODE_WATCH = 1, PADDY_PMODE_TEST = 2 };
enum { PADDY_PSTATE_READY = 0, PADDY_PSTATE_RESTART = 1, PADDY_PSTATE_UNAVAILABLE = 2 }; /* RESTART: turn on takes effect after a restart; UNAVAILABLE: no usable camera, the setting is hidden */
/* A motion verdict (paddy_motion_class_t: 0 none, 1 small, 2 strong) for the frame just judged. bar and tick draw the Test screen's
 * motion bar (0..100). Call it with the screen lock held. */
void paddy_ui_motion(int cls, int bar, int tick);
void paddy_ui_set_presence_state(int state);
/* "Theme: Auto" by the room's brightness. The camera code gives one number (0..255, the mean brightness of a downscaled picture) every
 * 10 to 45 seconds while cbs.ambient said it was wanted; paddy_ambient.c turns them into light or dark and a backlight level. Call it
 * with the screen lock held. */
void paddy_ui_ambient(int luma);

/* What the pairing screen asks the network task to do. */
enum {
    PADDY_PAIRCMD_RETRY = 1, /* ask for a new code */
    PADDY_PAIRCMD_PIN = 2,   /* the person chose the PIN pad: stop polling */
    PADDY_PAIRCMD_CODE = 3   /* the person chose pairing again: ask for a code */
};

void paddy_ui_init(const paddy_ui_cbs_t *cbs, const paddy_ui_prefs_t *prefs);

void paddy_ui_set_link(paddy_link_t link);          /* events flowing, down, or 401 */
void paddy_ui_set_state(const paddy_state_t *s);    /* one SSE event */
void paddy_ui_set_login_error(const char *msg);     /* shown under the PIN dots; NULL clears */
void paddy_ui_set_pair(const paddy_pair_t *p);      /* pairing progress: shows the code, or why it stopped */
/* What the Tab5 knows about its own Wi-Fi: filled by the network code every few seconds, shown on the connection screen. */
typedef struct { char ssid[36]; int rssi; char ip[20]; } paddy_netinfo_t;
void paddy_ui_set_netinfo(const paddy_netinfo_t *n);
void paddy_ui_set_camera(const lv_image_dsc_t *img);/* newest frame, or NULL when there is none */
void paddy_ui_camera_updated(void);                 /* redraw the picture after writing into img */
#define PADDY_THUMB_SLOTS 8 /* plate pictures held at once */
#define PADDY_THUMB_PX 256  /* each at most this many pixels on a side */
void paddy_ui_set_thumb(const lv_image_dsc_t *img, int slot); /* a plate picture decoded into a slot; NULL when there is none */
/* Mascot poses come from the server (GET /api/mascot/<state>), never from flash: PADDY_POSE_PX square RGB565A8 pictures, the pose
 * centered with transparent padding. state is the pose name; img is NULL when none arrived, with the HTTP status (404: the server
 * has none, so do not ask again; anything else, including -1: ask again later). Until one arrives the screens show the built-in mascot. */
#define PADDY_POSE_PX 256
void paddy_ui_set_pose(const char *state, const lv_image_dsc_t *img, int status);
/* How the Tab5's own software update is going (Printer & server screen). */
enum { PADDY_OTA_IDLE, PADDY_OTA_CHECKING, PADDY_OTA_CURRENT, PADDY_OTA_AVAILABLE, PADDY_OTA_LOADING, PADDY_OTA_RESTART, PADDY_OTA_FAILED };
void paddy_ui_set_update(int state, int pct, const char *text);
void paddy_ui_set_photo(const lv_image_dsc_t *img); /* a photo the person asked for, decoded; NULL when it could not be loaded */
void paddy_ui_show_setup(const char *ssid, const char *server, bool first_boot);
void paddy_ui_set_found_server(const char *host_port); /* offered by mDNS, shown as a button */
void paddy_ui_set_wifi_status(const char *text);       /* "Connecting...", "Connected", an error */
void paddy_ui_set_server_label(const char *text);      /* shown on the network page */
void paddy_ui_set_role(bool view_only);                /* from GET /api/session: a view-only screen cannot control the printer */
void paddy_ui_set_safe_style(int style); /* safe mode: the saved style held back for this boot (0 = none); Settings > Display offers "Try <style> again" */
void paddy_ui_notice(const char *msg, bool bad);       /* a short message at the bottom for a few seconds (the server's own words) */
/* The answer to a call the screens asked for (fetch or post). status is -1 when the server could not be reached. */
void paddy_ui_on_http(int what, int status, const char *body, size_t len);

/* Test hooks for the simulator. screen: home details camera controls filaments settings display network move
 * history maint notices activity sounds photos clean saver (the last two are overlays) */
void paddy_ui_open_photo(const lv_image_dsc_t *img); /* opens the photo viewer on a picture (for the simulator) */
void paddy_ui_goto(const char *screen);
void paddy_ui_goto_live(const char *screen); /* the same, and it asks the server for what the screen shows (the browser view) */
int paddy_ui_font_count(void);                   /* how many font sizes exist (each costs internal RAM; the sim fails past a limit) */
int paddy_ui_text_width(const char *text, int px); /* the width of one line in the real font, for the fit test */
int paddy_ui_dialog(void);                /* the timed dialog that is up: paddy_dlg_t, PADDY_DLG_NONE for none */
int paddy_ui_stage(void);                 /* the saver's stage: paddy_screen_t FULL, DIM or OFF */
void paddy_ui_set_tint_pref(bool on);
void paddy_ui_set_style_pref(int style);    /* tests and the simulator: Settings > Theme (Pro or Playful) */
void paddy_ui_set_appearance_pref(int a);   /* Settings > Appearance (0 Dark, 1 Light, 2 Auto) */
void paddy_ui_set_theme_pref(int pref);    /* tests and the simulator: choose a theme as Settings does */
void paddy_ui_set_units_pref(int units); /* the simulator and tests: PADDY_UNITS_C or _F */
void paddy_ui_set_anim_pref(bool on);  /* the simulator and tests */
void paddy_ui_set_dim_pref(bool on);   /* the simulator and tests: "Dim side columns while active" */
bool paddy_ui_cols_dimmed(void);
int paddy_ui_info_pages(void); /* tests: pages of the open details sheet, 0 when it is closed */
int paddy_ui_info_page(void);
void paddy_ui_dim_probe(double *normal_rail, double *dimmed_rail, double *dimmed_page, bool *differs); /* tests: WCAG ratios of the main text */       /* the rail and the status column are in their calm level now */
int paddy_ui_theme_shown(void);           /* the look on screen: 0 Pro dark, 1 Pro light, 2 Playful (Auto included) */
bool paddy_ui_fading(void);               /* the cross fade between the two palettes is running */
int paddy_ui_backlight_target(void);      /* the percent the backlight is heading for (the saver's own levels win while it is up) */
bool paddy_ui_ambient_wanted(void);       /* the screens asked the camera code for ambient samples */
bool paddy_ui_ambient_live(void);         /* the camera's verdict is in use (and not the time of day) */
void paddy_ui_saver_pos(int *x, int *y);  /* where the roaming clock block is now */
int paddy_ui_screen(void);                /* which screen is open (S_HOME is 0) */
int paddy_ui_mode(void); /* the paddy_mode_t the home screen is showing (a dismissed done or failed print counts as idle) */
void paddy_ui_open_sheet(const char *which); /* stop pause cancel home zdown (the confirm sheets) */
void paddy_ui_open_alerts(const char *step);  /* ask pick pin name newpin method made: the alert prompt */
void paddy_ui_test_no_wifi(void);            /* back to the "Connecting to Wi-Fi" start-up picture (as if this screen's own Wi-Fi had dropped) */
void paddy_ui_set_pin_mode(bool pin);        /* choose the PIN pad (true) or the pairing screen (false) */

/* Provided by font_idf.c (firmware) or the simulator: the embedded TTF. */
const unsigned char *paddy_font_data(size_t *len);
/* The bold weight of the same family (Montserrat Bold), for the home screen headings and numbers. */
const unsigned char *paddy_font_bold_data(size_t *len);
/* What the touch rules decided since start ("taps=3 swipes=2 ..."), for the boot and debug report. */
void paddy_ui_touch_report(char *out, int n);
/* The home screen page: 0 main, 1 printer, 2 print, 3 camera (the simulator uses it). */
void paddy_ui_set_home_page(int page);

#ifdef __cplusplus
}
#endif
