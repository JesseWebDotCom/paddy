/* Shared declarations for the Tab5 app (everything that touches hardware or the network). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "paddy_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Settings kept in flash (NVS namespace "paddy"). */
typedef struct {
    char ssid[33];
    char pass[65];
    char server[64];
    char token[80];
    int theme, anim, tint;
    int auto_last;   /* the last palette Auto showed: 0 none, 1 dark, 2 light (so the first frame after a restart is not a flash) */
    int style;       /* Settings > Theme: 0 Pro (default), 1 Playful; theme above is the Appearance */
    int dim_cols;    /* "Dim side columns while active": 1 (default) */
    int cam_home;    /* "Show camera on home": 0 (default) shows the plate picture */
    int sound; /* paddy_sound_mode_t: Off, Alerts (default), All taps */
    int units;       /* PADDY_UNITS_C or PADDY_UNITS_F */
    int clock24;     /* 0: 12 hour clock, 1: 24 hour clock */
    int quiet_on, quiet_from, quiet_to; /* quiet hours: only error tones inside the window */
    int idle_min;    /* idle screen after this many minutes untouched: 0, 2, 5 or 10 */
    int tz_min;      /* minutes east of UTC; the server's clock is UTC and the Tab5 has no time zone of its own */
    int volume;      /* 1 Low, 2 Medium, 3 High */
    int off_min;     /* minutes after the screen saver starts before the screen turns off: 0 never, 10, 30, 60 */
    int dim;         /* screen saver brightness: 1 Low, 2 Medium, 3 High */
    int help;        /* the welcome tour: 100 once finished, otherwise how many times it was skipped */
    int tips, tipn;  /* guidance tips: retired bits, and how often each was shown (two bits each) */
    int presence;    /* "Wake when someone is near": 0 off (default), 1 on. The server's setting is the source; this is the copy the Tab5 keeps */
    int pres_level;  /* its sensitivity: 1 Low, 2 Medium (default), 3 High */
    int auto_bright; /* "Auto brightness" (with Theme: Auto): 1 on (default), 0 off. The server's setting is the source; this is the copy the Tab5 keeps */
    int dark_from, dark_to; /* the dark window Auto uses when no camera works: hours 0..23, default 19 and 7. The server's setting is the source */
} paddy_cfg_t;

void cfg_load(paddy_cfg_t *c);
void cfg_save_str(const char *key, const char *val);
void paddy_flash_stack_check(const char *who); /* call before any flash write: aborts when the task's stack is in PSRAM */
void cfg_save_int(const char *key, int val);

/* net.c */
void net_start(const paddy_cfg_t *cfg);
void net_request_login(const char *pin);
void net_request_cmd(const char *json);
void net_request_signout(void);
void net_apply_setup(const char *ssid, const char *pass, const char *server);
void net_camera_want(bool want);
void net_pair_command(int cmd); /* a PADDY_PAIRCMD_* from the pairing screen */
void net_fetch(int what);                        /* a PADDY_NET_HISTORY, _AUDIT or _PEOPLE; the answer goes to paddy_ui_on_http */
void net_post(int what, const char *json_body);  /* a PADDY_NET_MAINT, _SUBSCRIBE, _CREATE, _METHOD or _DISMISS */
int64_t net_server_now(void);
/* Current server and token for camera.c, copied under a lock. false when not ready. */
bool net_snapshot(paddy_addr_t *addr, char *token, size_t token_n);
bool net_link_live(void);

/* ota.c: update the Tab5's software from the server (Settings > Printer & server). ota_check and ota_install run on the request
 * task and report through ota_report (net.c); ota_boot confirms a new image once it has run for a while. */
void ota_boot(void);
bool ota_check(void); /* true when a different build is published */
void ota_install(void);

/* boot.c: why the Tab5 restarted. boot_early first thing in app_main; boot_stage marks what an update is doing (1 download, 2 verify,
 * 3 select, 4 restart asked for) so the next boot can say whether a restart was expected; boot_tick runs from the mirror task. */
void boot_early(void);
int boot_abnormal_streak(void); /* restarts in a row, this boot first, that were a crash, a watchdog or a brownout */
void boot_stage(int stage);
void boot_tick(void);
void boot_history_text(char *out, size_t n);

/* mirror.c: while a browser watches /tab5.html, posts a small picture of this screen to the server about every 2 s */
void mirror_start(void);

/* api.c: the requests for the screens added after the first firmware (paddy_core's PADDY_API_* numbers) */
void api_start(void);
void api_request(int what, const char *body);

/* camera.c */
void camera_prepare(void);
void camera_start(void);
/* Fetches one saved photo (GET /api/snapshots/get?name=), decodes it with the hardware JPEG decoder and hands it to the
 * photo viewer. Runs on the caller's task (the request task) and blocks until it is shown or has failed. */
void camera_fetch_still(const char *name);
void camera_fetch_thumb(const char *body); /* "slot\nplate\nname": the plate picture of a library file, into that slot */
void camera_set_want(bool want);

/* presence.c: the front camera as a motion sensor for "Wake when someone is near" (see the top of presence.c). Everything stays on
 * the device: no picture is stored or sent. presence_boot runs in app_main before the display and starts the camera only when the
 * setting is on; presence_start makes the task once the screens exist; the screens call presence_mode (PADDY_PMODE_*) to say when
 * the camera may run and presence_configure when the setting or its sensitivity changes. */
enum { PRESENCE_UNTRIED, PRESENCE_READY, PRESENCE_NEEDS_RESTART, PRESENCE_UNAVAILABLE };
void presence_boot(bool setting_on, bool ambient, int level); /* ambient: Theme is Auto, so the camera is prepared even when the presence setting is off */
void presence_start(void);
void presence_configure(bool on, int level);
void presence_mode(int mode);
void presence_ambient(bool want); /* the screens want (or no longer want) the room's brightness for Theme: Auto; see paddy_ambient.h */
int presence_ui_state(void); /* a PADDY_PSTATE_* for paddy_ui_set_presence_state */

/* pose.c: a mascot pose picture from the server (GET /api/mascot/<state>), kept in PSRAM; the answer goes to paddy_ui_set_pose. */
void pose_fetch(const char *state);

/* sound.c: plays on its own task; the Sounds setting decides what is heard */
void sound_start(int mode);
void sound_set_mode(int mode);
void sound_set_volume(int level); /* 1 Low, 2 Medium, 3 High */
void sound_play(int tone); /* a paddy_tone_t */
void sound_set_quiet(bool on, int from_hour, int to_hour, int tz_min); /* in the window only the Error tone plays */

#ifdef __cplusplus
}
#endif
