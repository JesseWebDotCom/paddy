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
    void *user;
} paddy_ui_cbs_t;

typedef struct {
    int theme;  /* 0 dark, 1 light */
    bool anim;  /* Animations switch */
    bool tint;  /* flat status tint */
    int sound;  /* paddy_sound_mode_t: Off, Alerts (default), All taps */
} paddy_ui_prefs_t;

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
void paddy_ui_set_camera(const lv_image_dsc_t *img);/* newest frame, or NULL when there is none */
void paddy_ui_camera_updated(void);                 /* redraw the picture after writing into img */
void paddy_ui_show_setup(const char *ssid, const char *server, bool first_boot);
void paddy_ui_set_found_server(const char *host_port); /* offered by mDNS, shown as a button */
void paddy_ui_set_wifi_status(const char *text);       /* "Connecting...", "Connected", an error */
void paddy_ui_set_server_label(const char *text);      /* shown on the network page */

/* Test hooks for the simulator. screen: home details camera controls filaments settings display network */
void paddy_ui_goto(const char *screen);
void paddy_ui_open_sheet(const char *which); /* stop pause cancel */
void paddy_ui_set_pin_mode(bool pin);        /* choose the PIN pad (true) or the pairing screen (false) */

/* Provided by font_idf.c (firmware) or the simulator: the embedded TTF. */
const unsigned char *paddy_font_data(size_t *len);

#ifdef __cplusplus
}
#endif
