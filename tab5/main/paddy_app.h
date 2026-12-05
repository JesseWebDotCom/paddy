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
    int sound; /* paddy_sound_mode_t: Off, Alerts (default), All taps */
} paddy_cfg_t;

void cfg_load(paddy_cfg_t *c);
void cfg_save_str(const char *key, const char *val);
void cfg_save_int(const char *key, int val);

/* net.c */
void net_start(const paddy_cfg_t *cfg);
void net_request_login(const char *pin);
void net_request_cmd(const char *json);
void net_request_signout(void);
void net_apply_setup(const char *ssid, const char *pass, const char *server);
void net_camera_want(bool want);
void net_pair_command(int cmd); /* a PADDY_PAIRCMD_* from the pairing screen */
int64_t net_server_now(void);
/* Current server and token for camera.c, copied under a lock. false when not ready. */
bool net_snapshot(paddy_addr_t *addr, char *token, size_t token_n);
bool net_link_live(void);

/* camera.c */
void camera_start(void);
void camera_set_want(bool want);

/* sound.c: plays on its own task; the Sounds setting decides what is heard */
void sound_start(int mode);
void sound_set_mode(int mode);
void sound_play(int tone); /* a paddy_tone_t */

#ifdef __cplusplus
}
#endif
