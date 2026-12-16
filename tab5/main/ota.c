/* Updates the Tab5's own software over the home network, from the Paddy server only.
 *
 * Flash holds two app slots (ota_0, ota_1). The server publishes a manifest (version, size, sha256) at /api/firmware and the image
 * at /api/firmware/image. "Check" compares the manifest's version with the running one; "Install" streams the image into the
 * other slot while hashing it, refuses it unless the size and sha256 match the manifest, then boots into it. The bootloader runs
 * with rollback on: the new image is "pending" until it has run for CONFIRM_AFTER_S seconds, and a crash or reset before that
 * puts the old image back. The C6 Wi-Fi chip's own update is separate (c6_ota.c) and untouched. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/sha256.h"
#include "nvs.h"
#include "paddy_app.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
#include "paddy_ui.h"
#include "update_pubkey.h"

static const char *TAG = "ota";

#define CONFIRM_AFTER_S 30 /* the new image must be running this long, and the deadline for rollback is twice this */
#define CHUNK 8192

typedef struct {
    char version[40];
    long size;
    char sha[65];
    char sig[200]; /* hex DER ECDSA signature over "paddy-tab5|version|size|sha256", or empty */
} manifest_t;

void ota_report(int state, int pct, const char *text); /* net.c: tells the Settings screen, under the display lock */
void ota_notice(const char *text);                      /* net.c: a short message at the bottom, under the display lock */

/* The manifest the last Check fetched: Install uses it when it is fresh, so the server is asked once, not twice. */
static manifest_t s_cached;
static int64_t s_cached_at;

/* Progress goes to the screen at most twice a second: every call takes the display lock and the screen only needs to look alive. */
static void report_loading(int pct, const char *text) {
    static int64_t last;
    int64_t now = esp_timer_get_time();
    if (now - last < 500000 && pct < 100) return;
    last = now;
    ota_report(PADDY_OTA_LOADING, pct, text);
}

static bool json_str(const char *j, const char *key, char *out, size_t n) {
    char pat[32];
    snprintf(pat, sizeof pat, "\"%s\":\"", key);
    const char *p = strstr(j, pat);
    if (!p) return false;
    p += strlen(pat);
    const char *q = strchr(p, '"');
    if (!q || (size_t)(q - p) >= n) return false;
    memcpy(out, p, (size_t)(q - p));
    out[q - p] = 0;
    return true;
}

static bool json_long(const char *j, const char *key, long *out) {
    char pat[32];
    snprintf(pat, sizeof pat, "\"%s\":", key);
    const char *p = strstr(j, pat);
    if (!p) return false;
    *out = strtol(p + strlen(pat), NULL, 10);
    return *out > 0;
}

static esp_http_client_handle_t open_get_from(const char *path, int timeout_ms, int *status, int64_t *len, long from) {
    paddy_addr_t a;
    char token[80], url[260], auth[100];
    if (!net_snapshot(&a, token, sizeof token)) return NULL;
#ifdef CONFIG_PADDY_OTA_TEST_SERVER
    paddy_addr_t t; /* testing only: another server holds the build (the token is still the paired server's) */
    if (CONFIG_PADDY_OTA_TEST_SERVER[0] && paddy_addr_parse(CONFIG_PADDY_OTA_TEST_SERVER, &t)) a = t;
#endif
    paddy_addr_url(&a, path, url, sizeof url);
    esp_http_client_config_t cfg = {.url = url, .timeout_ms = timeout_ms, .buffer_size = 4096, .disable_auto_redirect = true};
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return NULL;
    if (token[0]) {
        snprintf(auth, sizeof auth, "Bearer %s", token);
        esp_http_client_set_header(c, "Authorization", auth);
    }
    esp_http_client_set_header(c, "X-Tab5-Version", esp_app_get_description()->version);
    if (from > 0) {
        char rng[40];
        snprintf(rng, sizeof rng, "bytes=%ld-", from);
        esp_http_client_set_header(c, "Range", rng);
    }
    if (esp_http_client_open(c, 0) != ESP_OK) {
        esp_http_client_cleanup(c);
        return NULL;
    }
    *len = esp_http_client_fetch_headers(c);
    *status = esp_http_client_get_status_code(c);
    return c;
}

/* Asks the server what it has. 0 on success; otherwise a plain sentence in why. */
static esp_http_client_handle_t open_get(const char *path, int timeout_ms, int *status, int64_t *len) {
    return open_get_from(path, timeout_ms, status, len, 0);
}

static int get_manifest(manifest_t *m, char *why, size_t why_n) {
    int status = -1;
    int64_t len = 0;
    esp_http_client_handle_t c = open_get("/api/firmware", 6000, &status, &len);
    if (!c) {
        snprintf(why, why_n, "Can't reach Paddy. Check the server is running.");
        return -1;
    }
    char body[640];
    int got = 0;
    if (status == 200) {
        for (;;) {
            int n = esp_http_client_read(c, body + got, (int)sizeof body - 1 - got);
            if (n <= 0) break;
            got += n;
            if (got >= (int)sizeof body - 1) break;
        }
    }
    body[got] = 0;
    esp_http_client_close(c);
    esp_http_client_cleanup(c);
    if (status == 404) {
        snprintf(why, why_n, "No Tab5 update is published on this server.");
        return -1;
    }
    if (status != 200) {
        snprintf(why, why_n, "The server answered %d. Sign in again.", status);
        return -1;
    }
    memset(m, 0, sizeof *m);
    if (!json_str(body, "version", m->version, sizeof m->version) || !json_long(body, "size", &m->size) ||
        !json_str(body, "sha256", m->sha, sizeof m->sha) || strlen(m->sha) != 64) {
        snprintf(why, why_n, "The server's update details are not readable.");
        return -1;
    }
    json_str(body, "sig", m->sig, sizeof m->sig); /* optional */
    return 0;
}

extern void paddy_flash_stack_check(const char *who); /* main.c: aborts when a flash write would run on a PSRAM stack */
extern void flash_dark(bool dark); /* main.c: backlight off while flash is written, so the panel cannot show the DSI underrun */

static const char *running_version(void) { return esp_app_get_description()->version; }

bool ota_check(void) {
    char why[120], msg[120];
    manifest_t m;
    ota_report(PADDY_OTA_CHECKING, 0, "Checking...");
    if (get_manifest(&m, why, sizeof why) != 0) {
        ota_report(PADDY_OTA_FAILED, 0, why);
        return false;
    }
    s_cached = m;
    s_cached_at = esp_timer_get_time();
    if (!strcmp(m.version, running_version())) {
        snprintf(msg, sizeof msg, "Up to date (%s).", m.version);
        ota_report(PADDY_OTA_CURRENT, 0, msg);
        return false;
    } else {
        snprintf(msg, sizeof msg, "Update %s is ready (%.1f MB).", m.version, (double)m.size / 1048576.0);
        ota_report(PADDY_OTA_AVAILABLE, 0, msg);
        return true;
    }
}

static void to_hex(const unsigned char *d, char *out) {
    for (int i = 0; i < 32; i++) sprintf(out + 2 * i, "%02x", d[i]);
}

/* 0: a bad or missing signature is logged and reported only. 1: the install is refused. Switched on in its own build, after update_sig
 * showed "ok" on a real install. Recovery if a key problem ever locks updates out: flash over USB (TAB5.md, "Update signing key"). */
#define ENFORCE_UPDATE_SIGNATURE 0

/* Checks the manifest's signature against the baked-in public key. Returns "ok", "bad", "missing" or "nokey". Log-only for now. */
static const char *check_signature(const manifest_t *m) {
    if (!UPDATE_PUBKEY_PEM[0]) return "nokey";
    if (!m->sig[0]) return "missing";
    unsigned char der[128], hash[32];
    size_t dl = strlen(m->sig) / 2;
    if (strlen(m->sig) % 2 || dl == 0 || dl > sizeof der) return "bad";
    for (size_t k = 0; k < dl; k++) {
        unsigned v;
        if (sscanf(m->sig + 2 * k, "%2x", &v) != 1) return "bad";
        der[k] = (unsigned char)v;
    }
    char msg[160];
    int n = snprintf(msg, sizeof msg, "paddy-tab5|%s|%ld|%s", m->version, m->size, m->sha);
    if (n <= 0 || n >= (int)sizeof msg) return "bad";
    if (mbedtls_sha256((const unsigned char *)msg, (size_t)n, hash, 0) != 0) return "bad";
    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);
    const char *res = "bad";
    if (mbedtls_pk_parse_public_key(&pk, (const unsigned char *)UPDATE_PUBKEY_PEM, sizeof UPDATE_PUBKEY_PEM) == 0 &&
        mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hash, sizeof hash, der, dl) == 0)
        res = "ok";
    mbedtls_pk_free(&pk);
    return res;
}

void ota_install(void) {
    paddy_flash_stack_check("ota_install");
    char why[120];
    manifest_t m;
    const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
    if (!slot) {
        ota_report(PADDY_OTA_FAILED, 0, "No second app slot. Flash once with a cable.");
        return;
    }
    bool retried = false;
again:
    if (!retried && s_cached_at && esp_timer_get_time() - s_cached_at < 600 * 1000000LL) {
        m = s_cached; /* the Check a moment ago already asked */
    } else if (get_manifest(&m, why, sizeof why) != 0) {
        ota_report(PADDY_OTA_FAILED, 0, why);
        return;
    }
    if ((size_t)m.size > slot->size) {
        ota_report(PADDY_OTA_FAILED, 0, "The update does not fit the app slot.");
        return;
    }
    {
        const char *sg = check_signature(&m);
        ESP_LOGW(TAG, "update signature: %s%s", sg, ENFORCE_UPDATE_SIGNATURE ? "" : " (not enforced yet)");
        cfg_save_str("lastsig", sg); /* the boot report after the restart carries it */
        if (ENFORCE_UPDATE_SIGNATURE && strcmp(sg, "ok") != 0) {
            ota_report(PADDY_OTA_FAILED, 0, "This update is not signed by Paddy. Nothing installed.");
            return;
        }
    }
    ota_report(PADDY_OTA_LOADING, 0, "Downloading...");
    boot_stage(1);
    int status = -1;
    int64_t len = 0;
    esp_http_client_handle_t c = NULL;
    for (int t = 0; t < 30 && !c; t++) { /* a server that is restarting answers in a few seconds: wait for it instead of failing */
        c = open_get("/api/firmware/image", 15000, &status, &len);
        if (!c) { ota_report(PADDY_OTA_LOADING, 0, "Waiting for Paddy..."); vTaskDelay(pdMS_TO_TICKS(2000)); }
    }
    if (!c) {
        ota_report(PADDY_OTA_FAILED, 0, "Can't reach Paddy. Check the server is running.");
        return;
    }
    if (!retried && status == 200 && len > 0 && len != m.size) {
        /* The server published something newer since the Check. Ask again and go on with what it has now, once, without an error. */
        esp_http_client_close(c);
        esp_http_client_cleanup(c);
        retried = true;
        s_cached_at = 0;
        goto again;
    }
    uint8_t *buf = heap_caps_malloc(CHUNK, MALLOC_CAP_SPIRAM);
    esp_ota_handle_t oh = 0;
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
    bool began = false, ok = false, dark = false;
    long total = 0;
    int last_pct = -1;
    const char *err = "The download did not finish. Try again.";
    if (!buf) {
        err = "Not enough memory to update.";
    } else if (status != 200 || (len > 0 && len != m.size)) {
        err = "The update changed on the server. Check again.";
    } else if ((dark = true, flash_dark(true), esp_ota_begin(slot, (size_t)m.size, &oh)) != ESP_OK) {
        err = "The app slot could not be erased. Try again.";
    } else {
        began = true;
        int64_t last_data = esp_timer_get_time();
        int reconnects = 0;
        while (total < m.size) {
            if (!c) { /* the connection dropped (a server restart, a Wi-Fi blip): continue from the byte we have */
                if (++reconnects > 40) { err = "Lost the connection to Paddy. Try again."; break; }
                ota_report(PADDY_OTA_LOADING, (int)(total * 100 / m.size), "Reconnecting...");
                vTaskDelay(pdMS_TO_TICKS(2000));
                int st2 = -1;
                int64_t l2 = 0;
                c = open_get_from("/api/firmware/image", 15000, &st2, &l2, total);
                if (!c) continue;
                if (st2 != 206 || (l2 > 0 && l2 != m.size - total)) { /* the file changed, or the server ignores ranges */
                    esp_http_client_close(c);
                    esp_http_client_cleanup(c);
                    c = NULL;
                    err = "The update changed on the server. Check again.";
                    break;
                }
                last_data = esp_timer_get_time();
                ota_report(PADDY_OTA_LOADING, (int)(total * 100 / m.size), "Downloading...");
            }
            int n = esp_http_client_read(c, (char *)buf, CHUNK);
            if (n > 0) {
                last_data = esp_timer_get_time();
                if (total + n > m.size) break;
                if (esp_ota_write(oh, buf, (size_t)n) != ESP_OK) { err = "Writing the update failed. Try again."; break; }
                mbedtls_sha256_update(&sha, buf, (size_t)n);
                total += n;
                int pct = (int)(total * 100 / m.size);
                if (pct != last_pct) { last_pct = pct; report_loading(pct, "Downloading..."); }
            } else if ((n < 0 && n != -ESP_ERR_HTTP_EAGAIN) || esp_timer_get_time() - last_data > 20 * 1000000LL ||
                       (n == 0 && esp_http_client_is_complete_data_received(c) && total < m.size)) {
                esp_http_client_close(c); /* drop it and reconnect from where we are */
                esp_http_client_cleanup(c);
                c = NULL;
            }
        }
        ok = total == m.size;
    }
    if (c) {
        esp_http_client_close(c);
        esp_http_client_cleanup(c);
    }
    free(buf);
    unsigned char dig[32];
    char hex[65];
    mbedtls_sha256_finish(&sha, dig);
    mbedtls_sha256_free(&sha);
    to_hex(dig, hex);
    if (ok && strcmp(hex, m.sha) != 0) {
        ok = false;
        err = "The download is damaged. Nothing was installed.";
    }
    if (began) {
        boot_stage(2);
        esp_err_t e = ok ? esp_ota_end(oh) : esp_ota_abort(oh);
        if (ok && e != ESP_OK) { ok = false; err = "The update failed its own check. Nothing installed."; }
    }
    if (!ok) {
        boot_stage(0);
        if (dark) flash_dark(false);
        ESP_LOGW(TAG, "update failed: %s (got %ld of %ld)", err, total, m.size);
        ota_report(PADDY_OTA_FAILED, 0, err);
        return;
    }
    boot_stage(3);
    if (esp_ota_set_boot_partition(slot) != ESP_OK) {
        boot_stage(0);
        if (dark) flash_dark(false);
        ota_report(PADDY_OTA_FAILED, 0, "The update could not be selected. Try again.");
        return;
    }
    ESP_LOGI(TAG, "installed %s into %s, restarting", m.version, slot->label);
    ota_report(PADDY_OTA_RESTART, 100, "Installed. Restarting...");
    vTaskDelay(pdMS_TO_TICKS(2500));
    boot_stage(4);
    esp_restart();
}

/* A new image starts "pending verify". If it is still running CONFIRM_AFTER_S seconds after boot, confirm it; a crash or reset
 * before then makes the bootloader put the old image back. The first image flashed with a cable is never pending. */
static void confirm_task(void *arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(CONFIRM_AFTER_S * 1000));
    esp_ota_img_states_t st;
    const esp_partition_t *run = esp_ota_get_running_partition();
    if (esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
        flash_dark(true); /* the otadata write turns the cache off: the light is off for it */
        esp_ota_mark_app_valid_cancel_rollback();
        vTaskDelay(pdMS_TO_TICKS(80));
        flash_dark(false);
        ESP_LOGI(TAG, "new software confirmed (%s)", running_version());
    }
    vTaskDelete(NULL);
}

#ifdef CONFIG_PADDY_OTA_TEST_AUTOUPDATE
static void auto_task(void *arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(25000));
    ESP_LOGI(TAG, "test: checking for a newer build");
    if (ota_check()) ota_install();
    vTaskDelete(NULL);
}
#endif
#ifdef CONFIG_PADDY_OTA_TEST_CRASH
static void crash_task(void *arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(10000));
    ESP_LOGE(TAG, "test: crashing on purpose");
    abort();
}
#endif

static void updated_task(void *arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(7000)); /* the screens are up by then */
    char msg[80];
    snprintf(msg, sizeof msg, "Updated to %s", running_version());
    ota_notice(msg);
    vTaskDelete(NULL);
}

void ota_boot(void) {
    esp_ota_img_states_t st;
    const esp_partition_t *run = esp_ota_get_running_partition();
    ESP_LOGI(TAG, "running %s from %s", running_version(), run ? run->label : "?");
    if (esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
        ESP_LOGI(TAG, "new software is on trial: confirms in %d s, a reset before then rolls back", CONFIRM_AFTER_S);
        xTaskCreate(confirm_task, "ota_ok", 3072, NULL, 3, NULL);
    }
#ifdef CONFIG_PADDY_OTA_TEST_AUTOUPDATE
    xTaskCreate(auto_task, "ota_auto", 6144, NULL, 3, NULL);
#endif
#ifdef CONFIG_PADDY_OTA_TEST_CRASH
    xTaskCreate(crash_task, "ota_crash", 3072, NULL, 3, NULL);
#endif
    char msg[96], hist[44];
    boot_history_text(hist, sizeof hist);
    snprintf(msg, sizeof msg, "This Tab5 runs %.12s.%s%s", running_version(), hist[0] ? " Last restarts: " : "", hist);
    ota_report(PADDY_OTA_IDLE, 0, msg);
    /* the first start after an update says so once */
    nvs_handle_t h;
    if (nvs_open("paddy", NVS_READWRITE, &h) == ESP_OK) {
        char last[40] = "";
        size_t n = sizeof last;
        nvs_get_str(h, "lastver", last, &n);
        if (strcmp(last, running_version()) != 0) {
            nvs_set_str(h, "lastver", running_version());
            flash_dark(true);
            nvs_commit(h);
            vTaskDelay(pdMS_TO_TICKS(80));
            flash_dark(false);
            if (last[0]) xTaskCreate(updated_task, "ota_note", 3072, NULL, 2, NULL);
        }
        nvs_close(h);
    }
}
