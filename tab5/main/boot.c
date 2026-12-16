/* Boot report: why did the Tab5 restart? Nobody watches the serial port, so each boot records its own reason.
 *
 *  - boot_early() runs first thing in app_main: reads the reset reason, keeps the last 5 in NVS (namespace "boot") and a boot
 *    counter, and works out whether the restart was one this firmware asked for (an update) or a surprise.
 *  - A small RTC_NOINIT block survives a software reset or a crash (not a power cut): the last run's uptime and the "stage" the
 *    update was in. A boot after a crash in the middle of a download says "reset=panic stage=download".
 *  - boot_tick() (called from the mirror task, no extra stack) updates the uptime and, once the server is reachable, POSTs the
 *    report to /api/tab5/boot. The server logs one line and keeps a history at /api/tab5/boots.
 *  - boot_history_text() gives "Last restarts: Update, Power on" for Printer & server > Tab5 software. */
#include <stdio.h>
#include <string.h>
#include "paddy_ui.h"

#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "esp_private/panic_internal.h"
#include "hal/i2s_ll.h"
#include "soc/i2s_struct.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "riscv/rvruntime-frames.h"
#include "nvs.h"
#include "paddy_app.h"
#include "paddy_v7.h"

static const char *TAG = "boot";

#define MAGIC 0x50414431u
#define KEEP 5

static RTC_NOINIT_ATTR struct { uint32_t magic, uptime_s, stage; } s_rtc;

/* The crash itself, written by the panic hook below into RTC memory (survives the panic restart) and sent in the next boot report. */
#define BT_MAX 14
static RTC_NOINIT_ATTR struct {
    uint32_t magic, pc, ra, sp, cause, tval, nbt, bt[BT_MAX];
    char task[16];
} s_pan;
#define PAN_MAGIC 0x50414e31u

/* Linked in with -Wl,--wrap=esp_panic_handler (main/CMakeLists.txt): runs first on every panic, then hands over to ESP-IDF. */
extern void __real_esp_panic_handler(panic_info_t *info);
/* The speaker amplifier's enable line sits behind an I2C port expander, which cannot be driven safely inside a panic. What can: the I2S transmitter, whose DMA
 * would otherwise keep looping the last buffer (a held tone) for the whole backtrace print. One register write stops it; no driver call. */
static inline void IRAM_ATTR paddy_panic_amp_off(void) { i2s_ll_tx_stop(I2S_LL_GET_HW(CONFIG_BSP_I2S_NUM)); }

void IRAM_ATTR __wrap_esp_panic_handler(panic_info_t *info) {
    paddy_panic_amp_off();
    esp_rom_printf("panic: speaker stream stopped\n"); /* seen in the capture before the crash text */
    const RvExcFrame *f = (const RvExcFrame *)info->frame;
    s_pan.magic = 0;
    s_pan.pc = (uint32_t)(uintptr_t)info->addr;
    if (f) {
        s_pan.ra = (uint32_t)f->ra;
        s_pan.sp = (uint32_t)f->sp;
        s_pan.cause = (uint32_t)f->mcause;
        s_pan.tval = (uint32_t)f->mtval;
        s_pan.nbt = 0;
        const uint32_t *w = (const uint32_t *)(uintptr_t)(f->sp & ~3u);
        /* No frame pointers in this build, so list the words on the stack that look like code addresses; addr2line sorts them out. */
        for (int i = 0; i < 400 && s_pan.nbt < BT_MAX; i++) {
            uint32_t v = w[i];
            if (v >= 0x40000000u && v < 0x4ff00000u && (v & 1) == 0) s_pan.bt[s_pan.nbt++] = v;
        }
    }
    const char *tn = pcTaskGetName(NULL);
    for (int i = 0; i < 15; i++) s_pan.task[i] = (tn && tn[i] >= 0x20 && tn[i] < 0x7f && tn[i] != '"' && tn[i] != '\\') ? tn[i] : 0;
    s_pan.task[15] = 0;
    s_pan.magic = PAN_MAGIC;
    __real_esp_panic_handler(info);
}

typedef struct {
    uint32_t n;                     /* boots counted since the first flash */
    uint8_t why[KEEP], up_min[KEEP]; /* newest first: label index, minutes the run before it lasted (capped at 255) */
} hist_t;

enum { L_POWER, L_UPDATE, L_RESTART, L_CRASH, L_WATCHDOG, L_LOWPOWER, L_OTHER, L_NONE };
static const char *const LABEL[] = {"Power on", "Update", "Restart", "Crash", "Watchdog", "Low power", "Other"};

static hist_t s_h;
static int s_reset, s_rom, s_prev_up, s_prev_stage;
static bool s_expected, s_sent, s_panic;
static char s_sig[12] = "none"; /* the last install's signature check: ok, bad, missing, nokey; "none" if never recorded */
static uint32_t s_p_pc, s_p_ra, s_p_sp, s_p_cause, s_p_tval, s_p_nbt, s_p_bt[BT_MAX];
static char s_p_task[16];
static int s_tries;

static const char *reset_name(int r) {
    switch (r) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_EXT: return "external reset";
    case ESP_RST_SW: return "software restart";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT: return "other watchdog";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_USB: return "USB";
    case ESP_RST_JTAG: return "JTAG";
    case ESP_RST_EFUSE: return "efuse";
    case ESP_RST_PWR_GLITCH: return "power glitch";
    case ESP_RST_CPU_LOCKUP: return "cpu lockup";
    default: return "unknown";
    }
}

static const char *stage_name(int s) {
    switch (s) {
    case 1: return "download";
    case 2: return "verify";
    case 3: return "select";
    case 4: return "restart";
    default: return "none";
    }
}

static int label_for(int r, bool expected) {
    switch (r) {
    case ESP_RST_POWERON: case ESP_RST_EXT: return L_POWER;
    case ESP_RST_SW: return expected ? L_UPDATE : L_RESTART;
    case ESP_RST_PANIC: case ESP_RST_CPU_LOCKUP: return L_CRASH;
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return L_WATCHDOG;
    case ESP_RST_BROWNOUT: case ESP_RST_PWR_GLITCH: return L_LOWPOWER;
    default: return L_OTHER;
    }
}

void boot_stage(int stage) { s_rtc.magic = MAGIC; s_rtc.stage = (uint32_t)stage; }

extern void paddy_flash_stack_check(const char *who);
void boot_early(void) {
    paddy_flash_stack_check("boot_early");
    s_reset = (int)esp_reset_reason();
    s_rom = (int)esp_rom_get_reset_reason(0); /* the chip's own cause code: tells a power glitch from an RTC or super watchdog */
    bool rtc_ok = s_rtc.magic == MAGIC && s_reset != ESP_RST_POWERON;
    s_prev_up = rtc_ok ? (int)s_rtc.uptime_s : -1;
    s_prev_stage = rtc_ok ? (int)s_rtc.stage : 0;
    s_expected = rtc_ok && s_reset == ESP_RST_SW && s_prev_stage == 4;
    s_panic = s_pan.magic == PAN_MAGIC && (s_reset == ESP_RST_PANIC || s_reset == ESP_RST_INT_WDT || s_reset == ESP_RST_TASK_WDT);
    if (s_panic) {
        s_p_pc = s_pan.pc; s_p_ra = s_pan.ra; s_p_sp = s_pan.sp; s_p_cause = s_pan.cause; s_p_tval = s_pan.tval;
        s_p_nbt = s_pan.nbt > BT_MAX ? BT_MAX : s_pan.nbt;
        memcpy(s_p_bt, s_pan.bt, sizeof s_p_bt);
        memcpy(s_p_task, s_pan.task, sizeof s_p_task);
        s_p_task[15] = 0;
    }
    s_pan.magic = 0;
    s_rtc.magic = MAGIC;
    s_rtc.uptime_s = 0;
    s_rtc.stage = 0;

    nvs_handle_t h;
    size_t len = sizeof s_h;
    memset(&s_h, 0, sizeof s_h);
    if (nvs_open("boot", NVS_READWRITE, &h) == ESP_OK) {
        if (nvs_get_blob(h, "log", &s_h, &len) != ESP_OK || len != sizeof s_h) memset(&s_h, 0, sizeof s_h);
        memmove(s_h.why + 1, s_h.why, KEEP - 1);
        memmove(s_h.up_min + 1, s_h.up_min, KEEP - 1);
        s_h.why[0] = (uint8_t)label_for(s_reset, s_expected);
        s_h.up_min[0] = (uint8_t)(s_prev_up < 0 ? 0 : (s_prev_up / 60 > 255 ? 255 : s_prev_up / 60));
        s_h.n++;
        nvs_set_blob(h, "log", &s_h, sizeof s_h);
        nvs_commit(h);
        nvs_close(h);
    }
    {
        nvs_handle_t ph;
        size_t sl = sizeof s_sig;
        if (nvs_open("paddy", NVS_READONLY, &ph) == ESP_OK) {
            if (nvs_get_str(ph, "lastsig", s_sig, &sl) != ESP_OK) strcpy(s_sig, "none");
            nvs_close(ph);
        }
    }
    ESP_LOGW(TAG, "boot %u: reset=%s expected=%d stage=%s previous run %d s", (unsigned)s_h.n, reset_name(s_reset), s_expected,
             stage_name(s_prev_stage), s_prev_up);
}

/* How many restarts in a row (this boot first) were a crash, a watchdog or a brownout. */
int boot_abnormal_streak(void) {
    int k[KEEP], n = 0;
    for (int i = 0; i < KEEP && i < (int)s_h.n; i++) {
        const int w = s_h.why[i];
        k[n++] = (w == L_CRASH || w == L_WATCHDOG) ? 1 : w == L_LOWPOWER ? 2 : 0; /* power on, USB, external, software restart and update are all normal */
    }
    return paddy_boot_streak(k, n);
}

void boot_history_text(char *out, size_t n) {
    size_t o = 0;
    out[0] = 0;
    for (int i = 0; i < KEEP && i < (int)s_h.n && s_h.why[i] < L_NONE; i++) {
        int w = snprintf(out + o, n - o, "%s%s", i ? ", " : "", LABEL[s_h.why[i]]);
        if (w < 0 || (size_t)w >= n - o) break;
        o += (size_t)w;
    }
}

static esp_http_client_handle_t open_post(void) {
    paddy_addr_t a;
    char token[80], url[260], auth[100];
    if (!net_snapshot(&a, token, sizeof token)) return NULL;
    paddy_addr_url(&a, "/api/tab5/boot", url, sizeof url);
    esp_http_client_config_t cfg = {.url = url, .timeout_ms = 5000, .buffer_size = 512, .buffer_size_tx = 1024,
                                    .method = HTTP_METHOD_POST, .disable_auto_redirect = true};
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return NULL;
    if (token[0]) {
        snprintf(auth, sizeof auth, "Bearer %s", token);
        esp_http_client_set_header(c, "Authorization", auth);
    }
    esp_http_client_set_header(c, "X-Paddy", "1");
    esp_http_client_set_header(c, "Content-Type", "application/json");
    return c;
}

static void post_report(void) {
    esp_http_client_handle_t c = open_post();
    if (!c) return;
    const esp_partition_t *run = esp_ota_get_running_partition();
    const esp_partition_t *bad = esp_ota_get_last_invalid_partition();
    esp_ota_img_states_t st = ESP_OTA_IMG_UNDEFINED;
    if (run) esp_ota_get_state_partition(run, &st);
    const char *sn = st == ESP_OTA_IMG_NEW ? "new" : st == ESP_OTA_IMG_PENDING_VERIFY ? "pending verify" : st == ESP_OTA_IMG_VALID ? "valid"
                   : st == ESP_OTA_IMG_INVALID ? "invalid" : st == ESP_OTA_IMG_ABORTED ? "aborted" : "undefined";
    char inv[40] = "";
    esp_app_desc_t d;
    if (bad && esp_ota_get_partition_description(bad, &d) == ESP_OK) snprintf(inv, sizeof inv, "%s", d.version);
    char body[900];
    int n = snprintf(body, sizeof body,
                     "{\"version\":\"%s\",\"reset\":\"%s\",\"reset_code\":%d,\"rom_reset\":%d,\"flash_mode\":\"%s\",\"update_sig\":\"%s\",\"expected\":%s,\"stage\":\"%s\",\"slot\":\"%s\","
                     "\"ota_state\":\"%s\",\"rolled_back_from\":\"%s\",\"free_internal\":%u,\"free_psram\":%u,"
                     "\"prev_uptime_s\":%d,\"boots\":%u,\"uptime_s\":%d}",
                     esp_app_get_description()->version, reset_name(s_reset), s_reset, s_rom,
#ifdef CONFIG_SPIRAM_XIP_FROM_PSRAM
                     "xip+backlight-off",
#else
                     "backlight-off",
#endif
                     s_sig,
                     s_expected ? "true" : "false",
                     stage_name(s_prev_stage), run ? run->label : "?", sn, inv,
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                     s_prev_up, (unsigned)s_h.n, (int)(esp_timer_get_time() / 1000000));
    if (s_panic && n > 1 && n < (int)sizeof body - 300) {
        n--; /* drop the closing brace and add the crash */
        n += snprintf(body + n, sizeof body - (size_t)n,
                      ",\"panic_pc\":\"0x%08x\",\"panic_ra\":\"0x%08x\",\"panic_sp\":\"0x%08x\",\"panic_cause\":%u,"
                      "\"panic_tval\":\"0x%08x\",\"panic_task\":\"%s\",\"panic_bt\":\"",
                      (unsigned)s_p_pc, (unsigned)s_p_ra, (unsigned)s_p_sp, (unsigned)s_p_cause, (unsigned)s_p_tval, s_p_task);
        for (uint32_t i = 0; i < s_p_nbt && n < (int)sizeof body - 24; i++)
            n += snprintf(body + n, sizeof body - (size_t)n, "%s0x%08x", i ? " " : "", (unsigned)s_p_bt[i]);
        n += snprintf(body + n, sizeof body - (size_t)n, "\"}");
    }
    if (n > 0 && n < (int)sizeof body) {
        esp_http_client_set_post_field(c, body, n);
        if (esp_http_client_perform(c) == ESP_OK && esp_http_client_get_status_code(c) == 204) s_sent = true;
    }
    esp_http_client_cleanup(c);
}

/* What the touch rules decided (taps, swipes, pages, scrolls, ignored, spoiled, debounced), sent when it changed, at most once a minute,
 * so a false press while swiping shows up in the server log ("tab5 touch: ...") without a cable. */
static void post_touch(void) {
    static char last[120];
    static int64_t at;
    int64_t now = esp_timer_get_time() / 1000000;
    if (now - at < 60) return;
    char t[120];
    paddy_ui_touch_report(t, sizeof t);
    if (!strcmp(t, last) || !strncmp(t, "touch rules not", 15)) return;
    at = now;
    esp_http_client_handle_t c = open_post();
    if (!c) return;
    char body[240];
    int n = snprintf(body, sizeof body, "{\"kind\":\"touch\",\"version\":\"%s\",\"touch\":\"%s\"}", esp_app_get_description()->version, t);
    esp_http_client_set_post_field(c, body, n);
    if (esp_http_client_perform(c) == ESP_OK && esp_http_client_get_status_code(c) == 204) snprintf(last, sizeof last, "%s", t);
    esp_http_client_cleanup(c);
}

void boot_tick(void) {
    s_rtc.uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
    if (s_rtc.uptime_s >= 40) { /* once: how close the screen-building tasks came to the end of their stacks (bytes never used) */
        static bool logged;
        if (!logged) {
            logged = true;
            static const char *const T[] = {"taskLVGL", "paddy_net", "paddy_req", "paddy_cam", "mirror"};
            for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) {
                TaskHandle_t h = xTaskGetHandle(T[i]);
                if (h) ESP_LOGI(TAG, "stack never used: %s %u bytes", T[i], (unsigned)uxTaskGetStackHighWaterMark(h));
            }
            ESP_LOGI(TAG, "free internal %u KB, largest block %u KB", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024), (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024));
        }
    }
    if (s_sent) post_touch();
    if (!s_sent && s_tries < 40) {
        s_tries++;
        post_report();
        if (s_sent) ESP_LOGI(TAG, "boot report sent");
    }
}
