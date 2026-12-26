#include "paddy_core.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "paddy_printstrings.h"

/* ---------- server-sent events ---------- */

void paddy_sse_init(paddy_sse_t *p) { memset(p, 0, sizeof *p); }

static void sse_line(paddy_sse_t *p, paddy_sse_cb cb, void *user) {
    p->line[p->line_len] = 0;
    if (p->line_len == 0) { /* blank line: dispatch */
        if (p->has_data && !p->overflow && cb) {
            p->data[p->len] = 0;
            cb(p->data, p->len, user);
        }
        p->len = 0;
        p->has_data = false;
        p->overflow = false;
        return;
    }
    if (p->line[0] == ':') return; /* comment, used as keep-alive */
    if (strncmp(p->line, "data", 4) != 0) return;
    const char *v = p->line + 4;
    if (*v == ':') {
        v++;
        if (*v == ' ') v++;
    } else if (*v != 0) {
        return; /* a field that merely starts with "data" */
    }
    size_t vl = strlen(v);
    size_t need = vl + (p->has_data ? 1 : 0);
    if (p->len + need >= sizeof p->data) {
        p->overflow = true;
        p->has_data = true;
        return;
    }
    if (p->has_data) p->data[p->len++] = '\n';
    memcpy(p->data + p->len, v, vl);
    p->len += vl;
    p->has_data = true;
}

void paddy_sse_feed(paddy_sse_t *p, const char *chunk, size_t n, paddy_sse_cb cb, void *user) {
    for (size_t i = 0; i < n; i++) {
        char c = chunk[i];
        if (p->skip_lf) {
            p->skip_lf = false;
            if (c == '\n') continue;
        }
        if (c == '\r' || c == '\n') {
            if (c == '\r') p->skip_lf = true;
            sse_line(p, cb, user);
            p->line_len = 0;
            continue;
        }
        if (p->line_len + 1 < sizeof p->line) {
            p->line[p->line_len++] = c;
        } else {
            p->overflow = true; /* a line this long is not ours: drop the event */
        }
    }
}

/* ---------- a small JSON reader, just enough for the state object ---------- */

typedef struct { const char *p, *end; int depth; } js_t;

static void ws(js_t *j) {
    while (j->p < j->end && (*j->p == ' ' || *j->p == '\t' || *j->p == '\n' || *j->p == '\r')) j->p++;
}

static int hexv(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static size_t utf8_put(unsigned cp, char *o) {
    if (cp < 0x80) { o[0] = (char)cp; return 1; }
    if (cp < 0x800) { o[0] = (char)(0xC0 | (cp >> 6)); o[1] = (char)(0x80 | (cp & 0x3F)); return 2; }
    o[0] = (char)(0xE0 | (cp >> 12)); o[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); o[2] = (char)(0x80 | (cp & 0x3F));
    return 3;
}

/* Reads a string at j->p (must be '"'). Stores into out (may be NULL), truncating whole characters. */
static bool js_string(js_t *j, char *out, size_t n) {
    if (j->p >= j->end || *j->p != '"') return false;
    j->p++;
    size_t o = 0;
    while (j->p < j->end && *j->p != '"') {
        char tmp[4];
        size_t tl = 1;
        char c = *j->p++;
        if (c == '\\') {
            if (j->p >= j->end) return false;
            char e = *j->p++;
            switch (e) {
            case 'n': tmp[0] = '\n'; break;
            case 't': tmp[0] = '\t'; break;
            case 'r': tmp[0] = '\r'; break;
            case 'b': tmp[0] = '\b'; break;
            case 'f': tmp[0] = '\f'; break;
            case 'u': {
                if (j->end - j->p < 4) return false;
                unsigned cp = 0;
                for (int k = 0; k < 4; k++) {
                    int h = hexv(j->p[k]);
                    if (h < 0) return false;
                    cp = cp * 16 + (unsigned)h;
                }
                j->p += 4;
                if (cp >= 0xD800 && cp < 0xE000) cp = '?'; /* surrogate pairs are not shown */
                tl = utf8_put(cp, tmp);
                break;
            }
            default: tmp[0] = e; break; /* \" \\ \/ */
            }
        } else {
            tmp[0] = c;
        }
        if (out && o + tl < n) {
            memcpy(out + o, tmp, tl);
            o += tl;
        }
    }
    if (j->p >= j->end) return false;
    j->p++; /* closing quote */
    if (out && n) out[o] = 0;
    return true;
}

static bool js_number(js_t *j, double *d) {
    const char *p = j->p;
    bool neg = false;
    if (p < j->end && *p == '-') { neg = true; p++; }
    if (p >= j->end || *p < '0' || *p > '9') return false;
    double v = 0;
    while (p < j->end && *p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
    if (p < j->end && *p == '.') {
        p++;
        double f = 0.1;
        while (p < j->end && *p >= '0' && *p <= '9') { v += (*p++ - '0') * f; f /= 10; }
    }
    if (p < j->end && (*p == 'e' || *p == 'E')) {
        p++;
        bool en = false;
        if (p < j->end && (*p == '+' || *p == '-')) en = (*p++ == '-');
        int ex = 0;
        while (p < j->end && *p >= '0' && *p <= '9') ex = ex * 10 + (*p++ - '0');
        while (ex-- > 0) v = en ? v / 10 : v * 10;
    }
    j->p = p;
    *d = neg ? -v : v;
    return true;
}

static bool js_lit(js_t *j, const char *lit) {
    size_t n = strlen(lit);
    if ((size_t)(j->end - j->p) < n || memcmp(j->p, lit, n) != 0) return false;
    j->p += n;
    return true;
}

static bool js_skip(js_t *j) {
    ws(j);
    if (j->p >= j->end) return false;
    char c = *j->p;
    if (c == '"') return js_string(j, NULL, 0);
    if (c == '{' || c == '[') {
        if (++j->depth > 12) return false;
        char close = c == '{' ? '}' : ']';
        j->p++;
        ws(j);
        if (j->p < j->end && *j->p == close) { j->p++; j->depth--; return true; }
        for (;;) {
            ws(j);
            if (c == '{') {
                if (!js_string(j, NULL, 0)) return false;
                ws(j);
                if (j->p >= j->end || *j->p++ != ':') return false;
            }
            if (!js_skip(j)) return false;
            ws(j);
            if (j->p >= j->end) return false;
            if (*j->p == ',') { j->p++; continue; }
            if (*j->p == close) { j->p++; j->depth--; return true; }
            return false;
        }
    }
    if (c == 't') return js_lit(j, "true");
    if (c == 'f') return js_lit(j, "false");
    if (c == 'n') return js_lit(j, "null");
    double d;
    return js_number(j, &d);
}

static bool js_bool(js_t *j, bool *b) {
    ws(j);
    if (js_lit(j, "true")) { *b = true; return true; }
    if (js_lit(j, "false")) { *b = false; return true; }
    return false;
}

/* Walks an object, calling h(key, j, ctx) with j at the start of each value.
 * h returns true if it consumed the value, false to have it skipped. */
typedef bool (*js_key_fn)(const char *key, js_t *j, void *ctx);

static bool js_object(js_t *j, js_key_fn h, void *ctx) {
    ws(j);
    if (j->p >= j->end || *j->p != '{') return false;
    if (++j->depth > 12) return false;
    j->p++;
    ws(j);
    if (j->p < j->end && *j->p == '}') { j->p++; j->depth--; return true; }
    for (;;) {
        char key[24];
        ws(j);
        if (!js_string(j, key, sizeof key)) return false;
        ws(j);
        if (j->p >= j->end || *j->p++ != ':') return false;
        ws(j);
        const char *before = j->p;
        if (!h(key, j, ctx)) {
            j->p = before;
            if (!js_skip(j)) return false;
        }
        ws(j);
        if (j->p >= j->end) return false;
        if (*j->p == ',') { j->p++; continue; }
        if (*j->p == '}') { j->p++; j->depth--; return true; }
        return false;
    }
}

static bool js_int(js_t *j, int *out) {
    double d;
    ws(j);
    if (!js_number(j, &d)) return false;
    *out = (int)(d < 0 ? d - 0.5 : d + 0.5);
    return true;
}

static bool temp_key(const char *k, js_t *j, void *ctx) {
    double *t = ctx, d;
    if (!strcmp(k, "now") || !strcmp(k, "target")) {
        ws(j);
        if (!js_number(j, &d)) return false;
        t[!strcmp(k, "target")] = d;
        return true;
    }
    return false;
}

static bool caps_key(const char *k, js_t *j, void *ctx) {
    paddy_state_t *s = ctx;
    if (!strcmp(k, "door")) return js_bool(j, &s->caps_door);
    if (!strcmp(k, "chamber")) return js_bool(j, &s->caps_chamber);
    return false;
}

static bool tray_key(const char *k, js_t *j, void *ctx) {
    paddy_tray_t *t = ctx;
    if (!strcmp(k, "unit")) return js_int(j, &t->unit);
    if (!strcmp(k, "slot")) return js_int(j, &t->slot);
    if (!strcmp(k, "remain")) return js_int(j, &t->remain);
    if (!strcmp(k, "active")) return js_bool(j, &t->active);
    if (!strcmp(k, "humidity")) return js_int(j, &t->humidity);
    if (!strcmp(k, "weight")) return js_int(j, &t->weight);
    if (!strcmp(k, "temp")) { ws(j); return js_number(j, &t->temp); }
    if (!strcmp(k, "type")) return js_string(j, t->type, sizeof t->type);
    if (!strcmp(k, "color")) return js_string(j, t->color, sizeof t->color);
    return false;
}

static bool trays_array(js_t *j, paddy_state_t *s) {
    ws(j);
    if (j->p >= j->end || *j->p != '[') return false;
    j->p++;
    s->tray_count = 0;
    ws(j);
    if (j->p < j->end && *j->p == ']') { j->p++; return true; }
    for (;;) {
        paddy_tray_t t;
        memset(&t, 0, sizeof t);
        t.remain = -1;
        if (!js_object(j, tray_key, &t)) return false;
        if (s->tray_count < PADDY_MAX_TRAYS) s->trays[s->tray_count++] = t;
        ws(j);
        if (j->p >= j->end) return false;
        if (*j->p == ',') { j->p++; continue; }
        if (*j->p == ']') { j->p++; return true; }
        return false;
    }
}

static bool notice_key(const char *k, js_t *j, void *ctx) {
    paddy_notice_t *n = ctx;
    if (!strcmp(k, "code")) return js_string(j, n->code, sizeof n->code);
    if (!strcmp(k, "text")) return js_string(j, n->text, sizeof n->text);
    return false;
}

static bool notices_array(js_t *j, paddy_state_t *s) {
    ws(j);
    if (j->p >= j->end || *j->p != '[') return false;
    j->p++;
    s->alert_count = 0;
    ws(j);
    if (j->p < j->end && *j->p == ']') { j->p++; return true; }
    for (;;) {
        paddy_notice_t n;
        memset(&n, 0, sizeof n);
        if (!js_object(j, notice_key, &n)) return false;
        if (s->alert_count < PADDY_MAX_NOTICES) s->alerts[s->alert_count++] = n;
        ws(j);
        if (j->p >= j->end) return false;
        if (*j->p == ',') { j->p++; continue; }
        if (*j->p == ']') { j->p++; return true; }
        return false;
    }
}

/* "tipsHidden":["abs","pla"]: the materials whose start card was told "don't show again", as a bit for each material in the table */
static bool tips_hidden_array(js_t *j, paddy_state_t *s) {
    ws(j);
    if (j->p >= j->end || *j->p != '[') return false;
    j->p++;
    ws(j);
    if (j->p < j->end && *j->p == ']') { j->p++; return true; }
    for (;;) {
        char key[24];
        ws(j);
        if (!js_string(j, key, sizeof key)) return false;
        int i = paddy_tip_key_index(key);
        if (i >= 0 && i < 16) s->tips_hidden |= (uint16_t)(1u << i);
        ws(j);
        if (j->p >= j->end) return false;
        if (*j->p == ',') { j->p++; continue; }
        if (*j->p == ']') { j->p++; return true; }
        return false;
    }
}

static bool watch_key(const char *k, js_t *j, void *ctx) {
    paddy_state_t *s = ctx;
    double d;
    if (!strcmp(k, "on")) return js_bool(j, &s->watch_on);
    if (!strcmp(k, "status")) return js_string(j, s->watch_status, sizeof s->watch_status);
    if (!strcmp(k, "problem")) return js_string(j, s->watch_problem, sizeof s->watch_problem);
    if (!strcmp(k, "reason")) return js_string(j, s->watch_reason, sizeof s->watch_reason);
    if (!strcmp(k, "alert")) return js_string(j, s->watch_alert, sizeof s->watch_alert);
    if (!strcmp(k, "model")) return js_string(j, s->watch_model, sizeof s->watch_model);
    if (!strcmp(k, "checking")) return js_bool(j, &s->watch_checking);
    if (!strcmp(k, "down")) return js_bool(j, &s->watch_down);
    if (!strcmp(k, "class")) return js_string(j, s->watch_class, sizeof s->watch_class);
    if (!strcmp(k, "votes")) return js_int(j, &s->watch_votes);
    if (!strcmp(k, "need")) return js_int(j, &s->watch_need);
    if (!strcmp(k, "frames")) return js_int(j, &s->watch_frames);
    if (!strcmp(k, "lightAuto")) return js_bool(j, &s->watch_light_auto);
    if (!strcmp(k, "conf")) return js_int(j, &s->watch_conf);
    if (!strcmp(k, "every")) return js_int(j, &s->watch_every);
    if (!strcmp(k, "at") || !strcmp(k, "alertAt")) {
        ws(j);
        if (!js_number(j, &d)) return false;
        if (!strcmp(k, "at")) s->watch_at = (int64_t)d; else s->watch_alert_at = (int64_t)d;
        return true;
    }
    return false;
}

typedef bool (*js_item_fn)(js_t *j, int index, void *ctx);
static bool js_array(js_t *j, js_item_fn each, void *ctx);
static bool issue_key(const char *k, js_t *j, void *ctx) {
    paddy_state_t *s = ctx;
    int i = s->issue_count;
    if (!strcmp(k, "level")) return js_string(j, s->issues[i].level, sizeof s->issues[i].level);
    if (!strcmp(k, "word")) return js_string(j, s->issues[i].word, sizeof s->issues[i].word);
    if (!strcmp(k, "title")) return js_string(j, s->issues[i].title, sizeof s->issues[i].title);
    if (!strcmp(k, "sub")) return js_string(j, s->issues[i].sub, sizeof s->issues[i].sub);
    if (!strcmp(k, "code")) return js_string(j, s->issues[i].code, sizeof s->issues[i].code);
    return false;
}
static bool issue_item(js_t *j, int i, void *ctx) {
    paddy_state_t *s = ctx;
    if (i >= 3) return js_skip(j); /* the card has room for the first few */
    s->issue_count = i;
    memset(&s->issues[i], 0, sizeof s->issues[i]);
    if (!js_object(j, issue_key, s)) return false;
    s->issue_count = i + 1;
    return true;
}

static bool state_key(const char *k, js_t *j, void *ctx) {
    paddy_state_t *s = ctx;
    double t[2];
    double d;
    if (!strcmp(k, "online")) return js_bool(j, &s->online);
    if (!strcmp(k, "light")) return js_bool(j, &s->light);
    if (!strcmp(k, "model")) return js_string(j, s->model, sizeof s->model);
    if (!strcmp(k, "name")) return js_string(j, s->name, sizeof s->name);
    if (!strcmp(k, "phase")) return js_string(j, s->phase, sizeof s->phase);
    if (!strcmp(k, "job")) return js_string(j, s->job, sizeof s->job);
    if (!strcmp(k, "error")) return js_string(j, s->error, sizeof s->error);
    if (!strcmp(k, "firmware")) return js_string(j, s->firmware, sizeof s->firmware);
    if (!strcmp(k, "wifi")) return js_string(j, s->wifi, sizeof s->wifi);
    if (!strcmp(k, "door")) return js_bool(j, &s->door);
    if (!strcmp(k, "viewOnly")) return js_bool(j, &s->view_only);
    if (!strcmp(k, "caps")) return js_object(j, caps_key, s);
    if (!strcmp(k, "watch")) { s->has_watch = true; return js_object(j, watch_key, s); }
    if (!strcmp(k, "issues")) {
        s->issue_count = 0;
        ws(j);
        if (j->p + 4 <= j->end && !strncmp(j->p, "null", 4)) { j->p += 4; return true; }
        return js_array(j, issue_item, s);
    }
    if (!strcmp(k, "health")) return js_string(j, s->health, sizeof s->health);
    if (!strcmp(k, "firmwareNew")) return js_string(j, s->firmware_new, sizeof s->firmware_new);
    if (!strcmp(k, "problem")) return js_string(j, s->problem, sizeof s->problem);
    if (!strcmp(k, "percent")) return js_int(j, &s->percent);
    if (!strcmp(k, "layer")) return js_int(j, &s->layer);
    if (!strcmp(k, "lightOffIn")) return js_int(j, &s->light_off_in);
    if (!strcmp(k, "ranMin")) return js_int(j, &s->ran_min);
    if (!strcmp(k, "tempUnit")) return js_string(j, s->temp_unit, sizeof s->temp_unit);
    if (!strcmp(k, "clock24")) { s->has_clock24 = true; return js_bool(j, &s->clock24); }
    if (!strcmp(k, "dateOrder")) return js_string(j, s->date_order, sizeof s->date_order);
    if (!strcmp(k, "regionName")) return js_string(j, s->region_name, sizeof s->region_name);
    if (!strcmp(k, "stageWord")) return js_string(j, s->stage_word, sizeof s->stage_word);
    if (!strcmp(k, "layers")) return js_int(j, &s->layers);
    if (!strcmp(k, "minutes")) return js_int(j, &s->minutes);
    if (!strcmp(k, "fanPart")) return js_int(j, &s->fan_part);
    if (!strcmp(k, "fanAux")) return js_int(j, &s->fan_aux);
    if (!strcmp(k, "fanExhaust")) return js_int(j, &s->fan_exhaust);
    if (!strcmp(k, "speed")) return js_int(j, &s->speed);
    if (!strcmp(k, "soundTest")) {
        ws(j);
        if (!js_number(j, &d)) return false;
        s->sound_test = (int64_t)d;
        return true;
    }
    if (!strcmp(k, "zoneName")) return js_string(j, s->zone_name, sizeof s->zone_name);
    if (!strcmp(k, "presence")) { s->has_presence = true; return js_bool(j, &s->presence); }
    if (!strcmp(k, "presenceLevel")) return js_int(j, &s->presence_level);
    if (!strcmp(k, "autoBright")) { s->has_ambient = true; return js_bool(j, &s->auto_bright); }
    if (!strcmp(k, "darkFrom")) return js_int(j, &s->dark_from);
    if (!strcmp(k, "darkTo")) return js_int(j, &s->dark_to);
    if (!strcmp(k, "printTips")) { s->has_tips = true; return js_bool(j, &s->tips_on); }
    if (!strcmp(k, "tipsHidden")) return tips_hidden_array(j, s);
    if (!strcmp(k, "nozzleMM")) { ws(j); return js_number(j, &s->nozzle_mm); }
    if (!strcmp(k, "endedAt")) {
        ws(j);
        if (!js_number(j, &d)) return false;
        s->ended_at = (int64_t)d;
        return true;
    }
    if (!strcmp(k, "lastSeen")) {
        ws(j);
        if (!js_number(j, &d)) return false;
        s->last_seen = (int64_t)d;
        return true;
    }
    if (!strcmp(k, "nozzle") || !strcmp(k, "bed") || !strcmp(k, "chamber")) {
        t[0] = t[1] = 0;
        if (!js_object(j, temp_key, t)) return false;
        if (k[0] == 'n') { s->nozzle_now = t[0]; s->nozzle_target = t[1]; }
        else if (k[0] == 'b') { s->bed_now = t[0]; s->bed_target = t[1]; }
        else { s->chamber_now = t[0]; s->chamber_target = t[1]; }
        return true;
    }
    if (!strcmp(k, "trays")) return trays_array(j, s);
    if (!strcmp(k, "ext")) {
        paddy_tray_t t;
        memset(&t, 0, sizeof t);
        t.remain = -1;
        if (!js_object(j, tray_key, &t)) return false;
        s->ext = t;
        s->has_ext = true;
        return true;
    }
    if (!strcmp(k, "errorCode")) return js_string(j, s->error_code, sizeof s->error_code);
    if (!strcmp(k, "alerts")) return notices_array(j, s);
    if (!strcmp(k, "now")) { int v = 0; if (!js_int(j, &v)) return false; s->server_now = v; return true; }
    if (!strcmp(k, "zone")) return js_string(j, s->zone, sizeof s->zone);
    if (!strcmp(k, "utcOffset")) { if (!js_int(j, &s->utc_offset)) return false; s->has_utc = true; return true; }
    if (!strcmp(k, "askAlerts")) return js_bool(j, &s->ask_alerts);
    if (!strcmp(k, "alertsTo")) return js_string(j, s->alerts_to, sizeof s->alerts_to);
    if (!strcmp(k, "plate")) return js_int(j, &s->plate);
    if (!strcmp(k, "printId")) { /* a string of unix seconds; a bare number is accepted too */
        char tmp[24];
        const char *before = j->p;
        if (js_string(j, tmp, sizeof tmp)) { s->print_id = (int64_t)strtoll(tmp, NULL, 10); return true; }
        j->p = before;
        if (!js_number(j, &d)) return false;
        s->print_id = (int64_t)d;
        return true;
    }
    return false;
}

bool paddy_state_parse(const char *json, size_t len, paddy_state_t *out) {
    paddy_state_t s;
    memset(&s, 0, sizeof s);
    s.caps_chamber = true; /* an older server does not say: show it, as the web app does */
    js_t j = {json, json + len, 0};
    if (!js_object(&j, state_key, &s)) return false;
    *out = s;
    return true;
}

/* ---------- screens ---------- */

static int rnd(double d) { return (int)(d < 0 ? d - 0.5 : d + 0.5); }

void paddy_view_derive(const paddy_state_t *s, bool dismissed, paddy_view_t *v) {
    memset(v, 0, sizeof *v);
    v->sel_tray = -1;
    paddy_mode_t m = PADDY_MODE_IDLE;
    if (!strcmp(s->phase, "printing")) m = PADDY_MODE_PRINTING;
    else if (!strcmp(s->phase, "prepare")) m = PADDY_MODE_HEATING;
    else if (!strcmp(s->phase, "paused")) m = PADDY_MODE_PAUSED;
    else if (!strcmp(s->phase, "done")) m = PADDY_MODE_DONE;
    else if (!strcmp(s->phase, "failed")) m = PADDY_MODE_FAILED;
    /* a result is news for ten minutes after the server saw it happen; after that (or when it was already there when the server started) it is Ready */
    if ((m == PADDY_MODE_DONE || m == PADDY_MODE_FAILED) && (s->ended_at <= 0 || (s->server_now > 0 && s->server_now - s->ended_at > PADDY_RESULT_FRESH_S && paddy_safe_touch(true, s->bed_now, s->nozzle_now)))) m = PADDY_MODE_IDLE;
    int low = -1, act = -1;
    for (int i = 0; i < s->tray_count; i++) {
        const paddy_tray_t *t = &s->trays[i];
        if (t->active && act < 0) act = i;
        if (t->active && low < 0 && t->remain >= 0 && t->remain <= 12) low = i;
    }
    if (m == PADDY_MODE_PAUSED && s->error[0]) m = PADDY_MODE_RUNOUT;
    if (m == PADDY_MODE_PRINTING && low >= 0 && !dismissed) m = PADDY_MODE_LOWFIL;
    if (m == PADDY_MODE_LOWFIL) v->sel_tray = low;
    if (m == PADDY_MODE_RUNOUT) v->sel_tray = act;
    v->mode = m;
    v->nozzle_now = rnd(s->nozzle_now); v->nozzle_target = rnd(s->nozzle_target);
    v->bed_now = rnd(s->bed_now); v->bed_target = rnd(s->bed_target);
    v->chamber_now = rnd(s->chamber_now);
    bool bed_ok = v->bed_target > 0 && v->bed_now >= v->bed_target - 3;
    bool nz_ok = v->nozzle_target > 0 && v->nozzle_now >= v->nozzle_target - 3;
    v->stage = bed_ok ? (nz_ok ? 3 : 2) : 0;
}

paddy_show_t paddy_select_show(paddy_link_t link, const paddy_state_t *st) {
    if (link == PADDY_LINK_401) return PADDY_SHOW_ENTER_PIN;
    if (link == PADDY_LINK_DOWN || !st) return PADDY_SHOW_SERVER_OFFLINE;
    if (!st->online) return strcmp(st->problem, "code") == 0 ? PADDY_SHOW_WRONG_CODE : PADDY_SHOW_PRINTER_OFFLINE;
    return PADDY_SHOW_NORMAL;
}

void paddy_ago(char *out, size_t n, int64_t then, int64_t now) {
    int64_t secs = now - then;
    if (secs < 0) secs = 0;
    int64_t m = (secs + 30) / 60;
    if (m < 1) snprintf(out, n, "just now");
    else if (m < 60) snprintf(out, n, "%d min ago", (int)m);
    else if (m < 1440) snprintf(out, n, "%d h ago", (int)((m + 30) / 60));
    else {
        int d = (int)((m + 720) / 1440);
        snprintf(out, n, d == 1 ? "1 day ago" : "%d days ago", d);
    }
}

bool paddy_offline_text(paddy_show_t show, const paddy_state_t *st, int64_t now, char *head, size_t hn,
                        char *sub, size_t sn) {
    switch (show) {
    case PADDY_SHOW_NO_WIFI:
        snprintf(head, hn, "Can't join Wi-Fi"); /* only after the start-up screen has had its time (PADDY_START_NO_WIFI_MS) */
        snprintf(sub, sn, "Check the Wi-Fi name and password.");
        return true;
    case PADDY_SHOW_SERVER_OFFLINE:
        snprintf(head, hn, "Can't reach Paddy"); /* only after the start-up screen's time, or after the small Reconnecting banner's */
        snprintf(sub, sn, "Check the server is on and on your Wi-Fi.");
        return true;
    case PADDY_SHOW_WRONG_CODE:
        snprintf(head, hn, "Wrong access code");
        snprintf(sub, sn, "Update it on the Paddy server.");
        return true;
    case PADDY_SHOW_PRINTER_OFFLINE:
        snprintf(head, hn, "Printer offline");
        if (st && st->last_seen > 0) {
            char ago[32];
            paddy_ago(ago, sizeof ago, st->last_seen, now);
            snprintf(sub, sn, "Last seen %s", ago);
        } else {
            snprintf(sub, sn, "Waiting for it to answer");
        }
        return true;
    case PADDY_SHOW_ENTER_PIN:
        snprintf(head, hn, "Enter your PIN");
        snprintf(sub, sn, "%s", "");
        return true;
    default:
        return false;
    }
}

int64_t paddy_http_date(const char *s) {
    static const char *mon[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const char *comma = strchr(s, ',');
    if (!comma) return 0;
    int d, y, hh, mm, ss;
    char m[4] = {0};
    if (sscanf(comma + 1, " %d %3s %d %d:%d:%d", &d, m, &y, &hh, &mm, &ss) != 6) return 0;
    int mi = -1;
    for (int i = 0; i < 12; i++)
        if (!strcmp(m, mon[i])) mi = i;
    if (mi < 0 || d < 1 || d > 31 || y < 1970 || hh > 23 || mm > 59 || ss > 60) return 0;
    /* days from civil, valid for the proleptic Gregorian calendar */
    int yy = y - (mi < 2);
    int era = (yy >= 0 ? yy : yy - 399) / 400;
    int yoe = yy - era * 400;
    int doy = (153 * (mi + (mi > 1 ? -2 : 10)) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t days = (int64_t)era * 146097 + doe - 719468;
    return days * 86400 + hh * 3600 + mm * 60 + ss;
}

uint32_t paddy_backoff_next(uint32_t cur) {
    if (cur < PADDY_BACKOFF_MIN_MS) return PADDY_BACKOFF_MIN_MS;
    if (cur >= PADDY_BACKOFF_MAX_MS / 2) return PADDY_BACKOFF_MAX_MS;
    return cur * 2;
}

/* ---------- server address ---------- */

bool paddy_addr_parse(const char *text, paddy_addr_t *out) {
    paddy_addr_t a = {{0}, 0, false};
    while (*text == ' ') text++;
    if (!strncmp(text, "http://", 7)) text += 7;
    else if (!strncmp(text, "https://", 8)) { text += 8; a.https = true; }
    size_t i = 0;
    while (text[i] && text[i] != ':' && text[i] != '/' && text[i] != ' ') {
        char c = text[i];
        bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-' || c == '_';
        if (!ok || i + 1 >= sizeof a.host) return false;
        a.host[i] = c;
        i++;
    }
    if (i == 0) return false;
    a.host[i] = 0;
    a.port = a.https ? 443 : 8080;
    if (text[i] == ':') {
        int p = 0, digits = 0;
        i++;
        while (text[i] >= '0' && text[i] <= '9') {
            p = p * 10 + (text[i++] - '0');
            if (++digits > 5) return false;
        }
        if (digits == 0 || p < 1 || p > 65535) return false;
        a.port = p;
    }
    while (text[i] == '/' || text[i] == ' ') i++;
    if (text[i]) return false;
    *out = a;
    return true;
}

void paddy_addr_url(const paddy_addr_t *a, const char *path, char *out, size_t n) {
    bool dflt = (a->https && a->port == 443) || (!a->https && a->port == 80);
    if (dflt) snprintf(out, n, "%s://%s%s", a->https ? "https" : "http", a->host, path);
    else snprintf(out, n, "%s://%s:%d%s", a->https ? "https" : "http", a->host, a->port, path);
}

/* ---------- request bodies ---------- */

size_t paddy_json_escape(const char *in, char *out, size_t n) {
    size_t o = 0;
    if (!n) return 0;
    for (; *in; in++) {
        unsigned char c = (unsigned char)*in;
        char tmp[8];
        size_t tl;
        if (c == '"' || c == '\\') { tmp[0] = '\\'; tmp[1] = (char)c; tl = 2; }
        else if (c == '\n') { memcpy(tmp, "\\n", 2); tl = 2; }
        else if (c == '\r') { memcpy(tmp, "\\r", 2); tl = 2; }
        else if (c == '\t') { memcpy(tmp, "\\t", 2); tl = 2; }
        else if (c < 0x20) { tl = (size_t)snprintf(tmp, sizeof tmp, "\\u%04x", c); }
        else { tmp[0] = (char)c; tl = 1; }
        if (o + tl + 1 > n) break;
        memcpy(out + o, tmp, tl);
        o += tl;
    }
    out[o] = 0;
    return o;
}

void paddy_body_login(char *out, size_t n, const char *pin, const char *name) {
    char p[64], nm[96];
    paddy_json_escape(pin, p, sizeof p);
    paddy_json_escape(name, nm, sizeof nm);
    snprintf(out, n, "{\"pin\":\"%s\",\"name\":\"%s\"}", p, nm);
}

void paddy_body_cmd(char *out, size_t n, const char *action, const char *kind, int value, int on) {
    if (!strcmp(action, "light")) {
        snprintf(out, n, "{\"action\":\"light\",\"on\":%s}", on ? "true" : "false");
    } else if (!strcmp(action, "speed") || !strcmp(action, "extrude")) {
        snprintf(out, n, "{\"action\":\"%s\",\"value\":%d}", action, value);
    } else if (!strcmp(action, "fan") || !strcmp(action, "heat") || !strcmp(action, "move")) {
        snprintf(out, n, "{\"action\":\"%s\",\"kind\":\"%s\",\"value\":%d}", action, kind ? kind : "", value);
    } else {
        snprintf(out, n, "{\"action\":\"%s\"}", action);
    }
}

/* ---------- MJPEG ---------- */

void paddy_mjpeg_init(paddy_mjpeg_t *m, uint8_t *buf, size_t cap) {
    memset(m, 0, sizeof *m);
    m->buf = buf;
    m->cap = cap;
}

static size_t content_length(const char *h, size_t n) {
    static const char key[] = "content-length:";
    for (size_t i = 0; i + sizeof key - 1 < n; i++) {
        size_t k = 0;
        while (k < sizeof key - 1) {
            char c = h[i + k];
            if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
            if (c != key[k]) break;
            k++;
        }
        if (k == sizeof key - 1) {
            size_t p = i + k, v = 0;
            while (p < n && h[p] == ' ') p++;
            while (p < n && h[p] >= '0' && h[p] <= '9') v = v * 10 + (size_t)(h[p++] - '0');
            return v;
        }
    }
    return 0;
}

void paddy_mjpeg_feed(paddy_mjpeg_t *m, const uint8_t *c, size_t n, paddy_mjpeg_cb cb, void *user) {
    size_t i = 0;
    while (i < n) {
        if (m->want == 0) {
            uint8_t b = c[i++];
            if (m->head_len == 0 && (b == '\r' || b == '\n')) continue;
            if (m->head_len + 1 >= sizeof m->head) { m->head_len = 0; continue; } /* garbage: resync */
            m->head[m->head_len++] = (char)b;
            if (m->head_len >= 4 && !memcmp(m->head + m->head_len - 4, "\r\n\r\n", 4)) {
                size_t len = content_length(m->head, m->head_len);
                m->head_len = 0;
                if (len == 0) continue;
                m->want = len;
                m->have = 0;
                m->skipping = len > m->cap;
                if (m->skipping) m->dropped++;
            }
        } else {
            size_t take = m->want - m->have;
            if (take > n - i) take = n - i;
            if (!m->skipping) memcpy(m->buf + m->have, c + i, take);
            m->have += take;
            i += take;
            if (m->have == m->want) {
                if (!m->skipping) {
                    m->frames++;
                    if (cb) cb(m->buf, m->have, user);
                }
                m->want = 0;
                m->have = 0;
                m->skipping = false;
            }
        }
    }
}

/* ---------- pairing ---------- */

typedef struct { char id[48], code[8], status[16], token[PADDY_PAIR_TOKEN_MAX]; bool bad; } pair_obj_t;

static bool pair_key(const char *k, js_t *j, void *ctx) {
    pair_obj_t *o = ctx;
    char *dst = NULL;
    size_t n = 0;
    if (!strcmp(k, "id")) { dst = o->id; n = sizeof o->id; }
    else if (!strcmp(k, "code")) { dst = o->code; n = sizeof o->code; }
    else if (!strcmp(k, "status")) { dst = o->status; n = sizeof o->status; }
    else if (!strcmp(k, "token")) { dst = o->token; n = sizeof o->token; }
    else return false;
    ws(j);
    if (!js_string(j, dst, n)) return false;
    /* js_string truncates: a value that fills the buffer was cut short, so it is not usable */
    if (strlen(dst) + 1 >= n) o->bad = true;
    return true;
}

static bool pair_parse(const char *body, size_t len, pair_obj_t *o) {
    memset(o, 0, sizeof *o);
    if (!body) return false;
    js_t j = {body, body + len, 0};
    return js_object(&j, pair_key, o);
}

static bool word_ok(const char *s, bool digits_only) {
    if (!*s) return false;
    for (; *s; s++) {
        bool d = *s >= '0' && *s <= '9';
        bool a = (*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z');
        if (!(d || (!digits_only && a))) return false;
    }
    return true;
}

static void pair_fail(paddy_pair_t *p, const char *msg) {
    p->state = PADDY_PAIR_ERROR;
    snprintf(p->message, sizeof p->message, "%s", msg);
}

void paddy_pair_init(paddy_pair_t *p) { memset(p, 0, sizeof *p); }

void paddy_pair_start(paddy_pair_t *p) {
    memset(p, 0, sizeof *p);
    p->state = PADDY_PAIR_ASKING;
}

paddy_pair_act_t paddy_pair_step(paddy_pair_t *p, uint32_t now_ms) {
    if (p->state == PADDY_PAIR_ASKING && !p->request_sent) {
        p->request_sent = true;
        return PADDY_PAIR_ACT_REQUEST;
    }
    if (p->state == PADDY_PAIR_WAITING) {
        if (now_ms - p->asked_ms >= PADDY_PAIR_GIVE_UP_MS) {
            p->state = PADDY_PAIR_EXPIRED;
            return PADDY_PAIR_ACT_NONE;
        }
        if (now_ms - p->last_poll_ms >= PADDY_PAIR_POLL_MS) {
            p->last_poll_ms = now_ms;
            return PADDY_PAIR_ACT_POLL;
        }
    }
    return PADDY_PAIR_ACT_NONE;
}

void paddy_pair_on_request(paddy_pair_t *p, uint32_t now_ms, int status, const char *body, size_t len) {
    if (p->state != PADDY_PAIR_ASKING) return;
    if (status < 0) { pair_fail(p, "Can't reach Paddy. Check the server is running."); return; }
    if (status != 200) {
        /* the server's own words (for example "Too many screens are waiting...") when it sent plain text */
        char t[sizeof p->message];
        size_t n = 0;
        if (body && len && body[0] != '{' && body[0] != '<') {
            for (size_t i = 0; i < len && n + 1 < sizeof t; i++) t[n++] = body[i] == '\n' || body[i] == '\r' ? ' ' : body[i];
            while (n && t[n - 1] == ' ') n--;
        }
        t[n] = 0;
        if (n) pair_fail(p, t);
        else {
            char m[sizeof p->message];
            snprintf(m, sizeof m, "Paddy answered with error %d. Try again.", status);
            pair_fail(p, m);
        }
        return;
    }
    pair_obj_t o;
    if (!pair_parse(body, len, &o) || o.bad || !word_ok(o.id, false) || !word_ok(o.code, true)) {
        pair_fail(p, "Paddy sent an answer this screen does not understand. Update Paddy and try again.");
        return;
    }
    snprintf(p->id, sizeof p->id, "%s", o.id);
    snprintf(p->code, sizeof p->code, "%s", o.code);
    p->asked_ms = now_ms;
    p->last_poll_ms = now_ms;
    p->fails = 0;
    p->state = PADDY_PAIR_WAITING;
}

void paddy_pair_on_poll(paddy_pair_t *p, int status, const char *body, size_t len) {
    if (p->state != PADDY_PAIR_WAITING) return;
    pair_obj_t o;
    if (status != 200 || !pair_parse(body, len, &o) || !o.status[0]) {
        if (++p->fails >= PADDY_PAIR_MAX_FAILS) pair_fail(p, "Lost contact with Paddy. Check the server is running, then try again.");
        return;
    }
    p->fails = 0;
    if (!strcmp(o.status, "approved")) {
        if (o.bad || !word_ok(o.token, false)) { /* the token is handed over once, so a bad one cannot be retried */
            pair_fail(p, "Paddy approved this screen but sent no sign-in. Try again.");
            return;
        }
        snprintf(p->token, sizeof p->token, "%s", o.token);
        p->state = PADDY_PAIR_APPROVED;
    } else if (!strcmp(o.status, "denied")) {
        p->state = PADDY_PAIR_DENIED;
    } else if (!strcmp(o.status, "expired")) {
        p->state = PADDY_PAIR_EXPIRED;
    } else if (strcmp(o.status, "pending") != 0) {
        if (++p->fails >= PADDY_PAIR_MAX_FAILS) pair_fail(p, "Paddy sent an answer this screen does not understand. Update Paddy and try again.");
    }
}

void paddy_pair_poll_path(const paddy_pair_t *p, char *out, size_t n) { snprintf(out, n, "/api/pair/poll?id=%s", p->id); }

void paddy_body_pair(char *out, size_t n, const char *name) {
    char nm[96];
    paddy_json_escape(name, nm, sizeof nm);
    snprintf(out, n, "{\"name\":\"%s\"}", nm);
}

void paddy_pair_text(const paddy_pair_t *p, char *head, size_t hn, char *sub, size_t sn) {
    switch (p->state) {
    case PADDY_PAIR_WAITING:
        snprintf(head, hn, "Pair this screen");
        snprintf(sub, sn, "Approve it on a signed-in screen. Settings, Signed-in screens.");
        break;
    case PADDY_PAIR_APPROVED:
        snprintf(head, hn, "Approved");
        snprintf(sub, sn, "Starting Paddy...");
        break;
    case PADDY_PAIR_DENIED:
        snprintf(head, hn, "Not approved");
        snprintf(sub, sn, "The signed-in screen said no.");
        break;
    case PADDY_PAIR_EXPIRED:
        snprintf(head, hn, "That code timed out");
        snprintf(sub, sn, "Nobody approved it. Ask for a new code.");
        break;
    case PADDY_PAIR_ERROR:
        snprintf(head, hn, "Could not pair");
        snprintf(sub, sn, "%s", p->message[0] ? p->message : "Try again.");
        break;
    default: /* IDLE and ASKING look the same: the code is on its way */
        snprintf(head, hn, "Pair this screen");
        snprintf(sub, sn, "Getting a code...");
        break;
    }
}

/* ---------- sounds ---------- */

static const paddy_note_t N_SUCCESS[] = {{659, 0, 120}, {784, 110, 120}, {988, 220, 300}};
static const paddy_note_t N_WARNING[] = {{587, 0, 140}, {587, 220, 140}};
static const paddy_note_t N_ERROR[] = {{330, 0, 220}, {247, 200, 400}};
static const paddy_note_t N_TAP[] = {{1200, 0, 40}};
/* The rest match web/tones.js note for note (tools/parity.py checks). */
static const paddy_note_t N_STARTED[] = {{523, 0, 110}, {659, 100, 100}, {784, 200, 220}};
static const paddy_note_t N_PAUSED[] = {{698, 0, 140}, {523, 160, 260}};
static const paddy_note_t N_FAILED[] = {{392, 0, 180}, {330, 180, 180}, {262, 360, 420}};
static const paddy_note_t N_RUNOUT[] = {{294, 0, 200}, {294, 260, 200}, {220, 520, 380}};
static const paddy_note_t N_FIRSTLAYER[] = {{784, 0, 90}, {988, 110, 110}};
static const paddy_note_t N_NEARLY[] = {{880, 0, 100}, {880, 140, 100}, {1047, 280, 220}};
static const paddy_note_t N_COOLED[] = {{784, 0, 120}, {988, 120, 120}, {1175, 240, 120}, {988, 360, 120}, {1175, 480, 140}, {1568, 620, 360}};
static const paddy_note_t N_OFFLINE[] = {{440, 0, 200}, {330, 220, 320}};
static const paddy_note_t N_ONLINE[] = {{330, 0, 160}, {440, 140, 240}};
static const paddy_note_t N_DOOR[] = {{466, 0, 150}, {466, 200, 150}, {466, 400, 150}};
static const paddy_note_t N_ASK[] = {{659, 0, 140}, {784, 180, 140}, {659, 360, 200}};
static const paddy_note_t N_PAIROK[] = {{784, 0, 120}, {988, 110, 120}, {1175, 220, 280}};
static const paddy_note_t N_PAIRNO[] = {{392, 0, 160}, {294, 170, 320}};
static const paddy_note_t N_SIGNIN[] = {{277, 0, 160}, {277, 200, 160}};
static const paddy_note_t N_UPDATE[] = {{880, 0, 80}, {1175, 100, 80}, {880, 200, 80}, {1175, 300, 80}};

static const struct { const char *name; const paddy_note_t *n; int count; } TONES[PADDY_TONE_COUNT] = {
    [PADDY_TONE_NONE] = {"", NULL, 0},
    [PADDY_TONE_SUCCESS] = {"success", N_SUCCESS, 3}, [PADDY_TONE_WARNING] = {"warn", N_WARNING, 2},
    [PADDY_TONE_ERROR] = {"error", N_ERROR, 2},       [PADDY_TONE_TAP] = {"tap", N_TAP, 1},
    [PADDY_TONE_STARTED] = {"started", N_STARTED, 3}, [PADDY_TONE_PAUSED] = {"paused", N_PAUSED, 2},
    [PADDY_TONE_FAILED] = {"failed", N_FAILED, 3},    [PADDY_TONE_RUNOUT] = {"runout", N_RUNOUT, 3},
    [PADDY_TONE_FIRSTLAYER] = {"firstlayer", N_FIRSTLAYER, 2}, [PADDY_TONE_NEARLY] = {"nearly", N_NEARLY, 3},
    [PADDY_TONE_COOLED] = {"cooled", N_COOLED, 6},    [PADDY_TONE_OFFLINE] = {"offline", N_OFFLINE, 2},
    [PADDY_TONE_ONLINE] = {"online", N_ONLINE, 2},    [PADDY_TONE_DOOR] = {"door", N_DOOR, 3},
    [PADDY_TONE_ASK] = {"ask", N_ASK, 3},             [PADDY_TONE_PAIROK] = {"pairok", N_PAIROK, 3},
    [PADDY_TONE_PAIRNO] = {"pairno", N_PAIRNO, 2},    [PADDY_TONE_SIGNIN] = {"signin", N_SIGNIN, 2},
    [PADDY_TONE_UPDATE] = {"update", N_UPDATE, 4},
};

const char *paddy_tone_name(paddy_tone_t t) { return t > PADDY_TONE_NONE && t < PADDY_TONE_COUNT ? TONES[t].name : ""; }
bool paddy_tone_is_error(paddy_tone_t t) {
    return t == PADDY_TONE_ERROR || t == PADDY_TONE_FAILED || t == PADDY_TONE_RUNOUT || t == PADDY_TONE_DOOR;
}
int paddy_volume_clamp(int level) { return level >= 1 && level <= 3 ? level : 2; }
int paddy_volume_pct(int level) { return paddy_volume_clamp(level) == 1 ? 35 : paddy_volume_clamp(level) == 2 ? 65 : 100; }

int paddy_sound_mode_clamp(int v) { return v >= PADDY_SOUND_OFF && v <= PADDY_SOUND_ALL ? v : PADDY_SOUND_ALERTS; }

bool paddy_sound_allowed(int mode, paddy_tone_t t) {
    if (t == PADDY_TONE_NONE) return false;
    mode = paddy_sound_mode_clamp(mode);
    if (mode == PADDY_SOUND_OFF) return false;
    if (t == PADDY_TONE_TAP) return mode == PADDY_SOUND_ALL;
    return true;
}

int paddy_tone_notes(paddy_tone_t t, const paddy_note_t **notes) {
    if (t <= PADDY_TONE_NONE || t >= PADDY_TONE_COUNT) { *notes = NULL; return 0; }
    *notes = TONES[t].n;
    return TONES[t].count;
}

int paddy_tone_ms(paddy_tone_t t) {
    const paddy_note_t *n;
    int c = paddy_tone_notes(t, &n), end = 0;
    for (int i = 0; i < c; i++)
        if (n[i].start_ms + n[i].len_ms > end) end = n[i].start_ms + n[i].len_ms;
    return end;
}

size_t paddy_tone_render(paddy_tone_t t, int rate, int16_t *out, size_t cap, int peak) {
    const paddy_note_t *notes;
    int c = paddy_tone_notes(t, &notes);
    if (!c || rate <= 0 || !out || !cap) return 0;
    size_t total = (size_t)paddy_tone_ms(t) * (size_t)rate / 1000;
    if (total > cap) total = cap;
    float scale = t == PADDY_TONE_TAP ? 1.0f / 3.0f : 1.0f; /* the web app plays Tap at 0.06 against 0.18 */
    const float fade_in = 0.010f, floor_gain = 0.0001f;
    for (size_t i = 0; i < total; i++) {
        float sum = 0;
        for (int k = 0; k < c; k++) {
            long s0 = (long)notes[k].start_ms * rate / 1000, n = (long)notes[k].len_ms * rate / 1000;
            long off = (long)i - s0;
            if (off < 0 || off >= n) continue;
            float tm = (float)off / (float)rate, len = (float)notes[k].len_ms / 1000.0f, g;
            if (tm < fade_in) g = tm / fade_in;
            else g = expf(logf(floor_gain) * (tm - fade_in) / (len - fade_in));
            sum += sinf(6.28318530718f * (float)notes[k].hz * tm) * g;
        }
        sum *= scale * (float)peak;
        if (sum > 32767.0f) sum = 32767.0f;
        if (sum < -32768.0f) sum = -32768.0f;
        out[i] = (int16_t)sum;
    }
    return total;
}

/* ---------- alerts ---------- */

void paddy_alerts_init(paddy_alerts_t *a) { memset(a, 0, sizeof *a); }

void paddy_alerts_new_stream(paddy_alerts_t *a) { a->have_prev = false; }

paddy_tone_t paddy_alerts_link(paddy_alerts_t *a, paddy_link_t link) {
    if (link == PADDY_LINK_LIVE) {
        paddy_tone_t t = a->outage ? PADDY_TONE_ONLINE : PADDY_TONE_NONE;
        a->outage = false;
        a->was_live = true;
        return t;
    }
    if (link == PADDY_LINK_DOWN) {
        if (a->was_live) a->outage = true;
    } else { /* 401: signed out, which is not an outage */
        a->outage = false;
    }
    a->was_live = false;
    return PADDY_TONE_NONE;
}

static bool phase_is(const paddy_state_t *s, const char *p) { return strcmp(s->phase, p) == 0; }

static bool active_phase(const paddy_state_t *s) { return phase_is(s, "printing") || phase_is(s, "prepare") || phase_is(s, "paused"); }

/* One tone per change, in the same order as makeToner() in web/tones.js. */
paddy_tone_t paddy_alerts_state(paddy_alerts_t *a, const paddy_state_t *cur) {
    if (!a->have_prev) {
        a->prev = *cur;
        a->have_prev = true;
        return PADDY_TONE_NONE;
    }
    const paddy_state_t *pr = &a->prev;
    paddy_view_t pv, cv;
    paddy_view_derive(pr, false, &pv);
    paddy_view_derive(cur, false, &cv);
    paddy_tone_t t = PADDY_TONE_NONE;
    if (pr->online && !cur->online) t = PADDY_TONE_OFFLINE;
    else if (!pr->online && cur->online) t = PADDY_TONE_ONLINE;
    else if (!cur->online) t = PADDY_TONE_NONE;
    else if (!active_phase(pr) && (phase_is(cur, "printing") || phase_is(cur, "prepare"))) {
        a->first_sent = a->near_sent = a->cool_wait = false;
        t = PADDY_TONE_STARTED;
    } else if (!pr->door && cur->door) t = PADDY_TONE_DOOR;
    else if (cv.mode == PADDY_MODE_RUNOUT && pv.mode != PADDY_MODE_RUNOUT) t = PADDY_TONE_RUNOUT;
    else if (phase_is(cur, "failed") && !phase_is(pr, "failed")) { a->cool_wait = false; t = PADDY_TONE_FAILED; }
    else if (phase_is(cur, "done") && active_phase(pr)) { a->cool_wait = true; t = PADDY_TONE_SUCCESS; }
    else if (phase_is(cur, "paused") && phase_is(pr, "printing") && !cur->error[0]) t = PADDY_TONE_PAUSED;
    else if (cv.mode == PADDY_MODE_LOWFIL && pv.mode != PADDY_MODE_LOWFIL) t = PADDY_TONE_WARNING;
    else if (phase_is(cur, "printing") && !a->first_sent && cur->layer >= 2) { a->first_sent = true; t = PADDY_TONE_FIRSTLAYER; }
    else if (phase_is(cur, "printing") && !a->near_sent &&
             (cur->percent >= 95 || (cur->percent >= 50 && cur->minutes > 0 && cur->minutes <= 5))) {
        a->near_sent = true;
        t = PADDY_TONE_NEARLY;
    } else if (a->cool_wait && (phase_is(cur, "done") || phase_is(cur, "idle")) &&
               cur->bed_now > 0 && cur->bed_now <= PADDY_COOL_SAFE_C) {
        a->cool_wait = false;
        t = PADDY_TONE_COOLED;
    } else if (!pr->firmware_new[0] && cur->firmware_new[0]) t = PADDY_TONE_UPDATE;
    a->prev = *cur;
    return t;
}

/* ======================================================================================================
 * Later batches: session role, units, clock, quiet hours, idle screen, history, activity, people,
 * move and extrude, plate cooling and the alert prompt.
 * ====================================================================================================== */

/* ---------- session ---------- */

static bool session_key(const char *k, js_t *j, void *ctx) {
    paddy_session_t *s = ctx;
    if (!strcmp(k, "authed")) return js_bool(j, &s->authed);
    if (!strcmp(k, "open")) return js_bool(j, &s->open);
    if (!strcmp(k, "role")) {
        char r[12] = "";
        if (!js_string(j, r, sizeof r)) return false;
        s->view = strcmp(r, "view") == 0;
        return true;
    }
    return false;
}

bool paddy_session_parse(const char *body, size_t len, paddy_session_t *out) {
    paddy_session_t s;
    memset(&s, 0, sizeof s);
    js_t j = {body, body + len, 0};
    if (!js_object(&j, session_key, &s)) return false;
    *out = s;
    return true;
}

/* ---------- units and the clock ---------- */

int paddy_temp_value(double celsius, int units) {
    int c = rnd(celsius);
    return units == PADDY_UNITS_F ? rnd(c * 9.0 / 5.0 + 32.0) : c;
}

void paddy_temp_text(char *out, size_t n, double celsius, int units) {
    snprintf(out, n, "%d\xC2\xB0%c", paddy_temp_value(celsius, units), units == PADDY_UNITS_F ? 'F' : 'C');
}

static int64_t floor_div(int64_t a, int64_t b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0))); }

void paddy_local_hm(int64_t unix_s, int tz_min, int *hour, int *minute) {
    int64_t s = unix_s + (int64_t)tz_min * 60;
    int64_t sod = s - floor_div(s, 86400) * 86400;
    *hour = (int)(sod / 3600);
    *minute = (int)((sod % 3600) / 60);
}

void paddy_clock_text(char *out, size_t n, int64_t unix_s, int tz_min, bool clock24) {
    if (unix_s <= 0) { snprintf(out, n, "%s", ""); return; }
    int h, m;
    paddy_local_hm(unix_s, tz_min, &h, &m);
    if (clock24) snprintf(out, n, "%02d:%02d", h, m);
    else snprintf(out, n, "%d:%02d %s", h % 12 == 0 ? 12 : h % 12, m, h < 12 ? "AM" : "PM");
}

void paddy_clock_big(char *out, size_t n, char ampm[3], int64_t unix_s, int tz_min, bool clock24) {
    ampm[0] = 0;
    if (unix_s <= 0) { snprintf(out, n, "--:--"); return; }
    int h, m;
    paddy_local_hm(unix_s, tz_min, &h, &m);
    if (clock24) {
        snprintf(out, n, "%02d:%02d", h, m);
    } else {
        snprintf(out, n, "%d:%02d", h % 12 == 0 ? 12 : h % 12, m);
        memcpy(ampm, h < 12 ? "AM" : "PM", 3);
    }
}

/* The learned correction (the server sends ratio 1 unless "Use my learned finish times" is on): applied only with at least 5 long finished
 * prints behind it and never to the last 20 minutes of a print, so the screen shows the printer's own estimate unless the owner asked. */
int paddy_minutes_left(int minutes, double ratio, int samples) {
    if (samples >= 5 && ratio > 0 && minutes >= 20) return rnd(minutes * ratio);
    return minutes;
}

void paddy_done_at(char *out, size_t n, int64_t now_unix, int minutes_left, int tz_min, bool clock24) {
    out[0] = 0;
    if (now_unix <= 0 || minutes_left <= 0) return;
    char t[16];
    paddy_clock_text(t, sizeof t, now_unix + (int64_t)minutes_left * 60, tz_min, clock24);
    snprintf(out, n, "Done at %s", t);
}

void paddy_dur_text(char *out, size_t n, int minutes) {
    if (minutes >= 60) snprintf(out, n, "%d h %d m", minutes / 60, minutes % 60);
    else snprintf(out, n, "%d min", minutes);
}

static int64_t days_from_civil(int y, int m, int d) {
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    int64_t yoe = y - era * 400;
    int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

int64_t paddy_rfc3339(const char *s) {
    int y, mo, d, h, mi, se;
    int used = 0;
    if (sscanf(s, "%4d-%2d-%2dT%2d:%2d:%2d%n", &y, &mo, &d, &h, &mi, &se, &used) != 6 || used < 19) return 0;
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || se > 60) return 0;
    const char *p = s + used;
    if (*p == '.') { p++; while (*p >= '0' && *p <= '9') p++; }
    int64_t off = 0;
    if (*p == '+' || *p == '-') {
        int oh, om;
        if (sscanf(p + 1, "%2d:%2d", &oh, &om) == 2) off = (oh * 3600 + om * 60) * (*p == '-' ? -1 : 1);
    } else if (*p != 'Z' && *p != 0) {
        return 0;
    }
    return days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + se - off;
}

/* ---------- quiet hours ---------- */

bool paddy_quiet_active(const paddy_quiet_t *q, int64_t now_unix, int tz_min) {
    if (!q || !q->on || now_unix <= 0) return false;
    int h, m;
    paddy_local_hm(now_unix, tz_min, &h, &m);
    return q->from > q->to ? (h >= q->from || h < q->to) : (h >= q->from && h < q->to);
}

bool paddy_sound_allowed_quiet(int mode, paddy_tone_t t, bool quiet_now) {
    if (!paddy_sound_allowed(mode, t)) return false;
    return !quiet_now || paddy_tone_is_error(t);
}

/* ---------- idle screen ---------- */

int paddy_idle_clamp(int minutes) { return (minutes == 0 || minutes == 1 || minutes == 2 || minutes == 5 || minutes == 10 || minutes == 15 || minutes == 30) ? minutes : 5; }
int paddy_saver_delay_min(int idle_min, bool print_busy) { return idle_min > 0 && print_busy && idle_min < 10 ? 10 : idle_min; }

bool paddy_idle_tick(paddy_idle_t *s, int idle_min, uint32_t inactive_ms, bool blocked) {
    if (s->saver || blocked || idle_min <= 0) return false;
    if (inactive_ms >= (uint32_t)idle_min * 60000u) {
        s->saver = true;
        return true;
    }
    return false;
}

int paddy_off_clamp(int minutes) { return (minutes == 0 || minutes == 10 || minutes == 30 || minutes == 60) ? minutes : 30; }
int paddy_dim_clamp(int level) { return level >= 1 && level <= 3 ? level : 2; }
int paddy_dim_pct(int level) { return paddy_dim_clamp(level) == 1 ? 5 : paddy_dim_clamp(level) == 2 ? 12 : 25; }

paddy_screen_t paddy_idle_stage(int idle_min, int off_min, uint32_t inactive_ms, bool blocked, bool keep_dim) {
    if (blocked || idle_min <= 0) return PADDY_SCREEN_FULL;
    uint32_t dim_at = (uint32_t)idle_min * 60000u;
    if (inactive_ms < dim_at) return PADDY_SCREEN_FULL;
    if (off_min > 0 && !keep_dim && inactive_ms - dim_at >= (uint32_t)off_min * 60000u) return PADDY_SCREEN_OFF;
    return PADDY_SCREEN_DIM;
}

bool paddy_saver_blocked(bool camera_open, bool print_running) { return camera_open && print_running; }
bool paddy_saver_held(bool camera_open, bool print_running, bool overlay_open, bool help_open, bool alert_active) {
    (void)print_running; /* a running print does not hold it off: it only waits at least 10 minutes (paddy_saver_delay_min) */
    return camera_open || overlay_open || help_open || alert_active;
}

int paddy_dialog_timeout_s(paddy_dlg_t k) {
    switch (k) {
    case PADDY_DLG_TOAST: return 6;
    case PADDY_DLG_ALERT: return 60;
    case PADDY_DLG_DONE: return 0; /* the finished card stays until the person acts, or the plate is cool and ten minutes have passed */
    case PADDY_DLG_SHEET: return 30;
    default: return 0;
    }
}

int paddy_dialog_left_s(paddy_dlg_t k, uint32_t quiet_ms) {
    int t = paddy_dialog_timeout_s(k);
    if (t <= 0) return -1;
    uint32_t total = (uint32_t)t * 1000u;
    if (quiet_ms >= total) return 0;
    return (int)((total - quiet_ms + 999u) / 1000u);
}

int paddy_dialog_pct(paddy_dlg_t k, uint32_t quiet_ms) {
    int t = paddy_dialog_timeout_s(k);
    if (t <= 0) return 0;
    uint32_t total = (uint32_t)t * 1000u;
    if (quiet_ms >= total) return 0;
    return (int)((total - quiet_ms) * 100u / total);
}

/* A small integer hash (the same two multipliers and shifts as web/saver.js). */
static uint32_t mix32(uint32_t v) {
    v *= 2654435761u;
    v ^= v >> 15;
    v *= 2246822519u;
    v ^= v >> 13;
    return v;
}

#define SPOT_MARGIN 12
void paddy_saver_spot(uint32_t n, int box_w, int box_h, int scr_w, int scr_h, int *x, int *y) {
    static const int cx[4] = {0, 1, 1, 0}, cy[4] = {0, 1, 0, 1}; /* top left, bottom right, top right, bottom left */
    int rx = scr_w - box_w - 2 * SPOT_MARGIN, ry = scr_h - box_h - 2 * SPOT_MARGIN;
    if (rx < 0) rx = 0;
    if (ry < 0) ry = 0;
    int zw = rx * 3 / 10, zh = ry * 3 / 10, q = (int)(n % 4);
    int px = (int)(mix32(n * 2 + 1) % (uint32_t)(zw + 1)), py = (int)(mix32(n * 2 + 77) % (uint32_t)(zh + 1));
    *x = SPOT_MARGIN + (cx[q] ? rx - zw + px : px);
    *y = SPOT_MARGIN + (cy[q] ? ry - zh + py : py);
}

uint32_t paddy_saver_hop_ms(uint32_t n) { return 30000u + mix32(n + 1000003u) % 30001u; }

bool paddy_idle_touch(paddy_idle_t *s) {
    if (!s->saver) return false;
    s->saver = false;
    return true;
}

/* ---------- history ---------- */

static bool print_key(const char *k, js_t *j, void *ctx) {
    paddy_print_t *p = ctx;
    if (!strcmp(k, "name")) return js_string(j, p->name, sizeof p->name);
    if (!strcmp(k, "result")) return js_string(j, p->result, sizeof p->result);
    if (!strcmp(k, "seconds")) return js_int(j, &p->seconds);
    if (!strcmp(k, "end")) {
        char t[48];
        if (!js_string(j, t, sizeof t)) return false;
        p->end = paddy_rfc3339(t);
        return true;
    }
    return false;
}

static bool maint_key(const char *k, js_t *j, void *ctx) {
    paddy_maint_t *m = ctx;
    double d;
    if (!strcmp(k, "id")) return js_string(j, m->id, sizeof m->id);
    if (!strcmp(k, "name")) return js_string(j, m->name, sizeof m->name);
    if (!strcmp(k, "due")) return js_bool(j, &m->due);
    if (!strcmp(k, "soon")) return js_bool(j, &m->soon);
    if (!strcmp(k, "hours") || !strcmp(k, "sinceHours")) {
        ws(j);
        if (!js_number(j, &d)) return false;
        if (k[0] == 'h') m->hours = d; else m->since = d;
        return true;
    }
    return false;
}

static bool use_key(const char *k, js_t *j, void *ctx) {
    struct { int *prints; double *hours; } *u = ctx;
    if (!strcmp(k, "prints")) return js_int(j, u->prints);
    if (!strcmp(k, "hours")) { ws(j); return js_number(j, u->hours); }
    return false;
}

static bool totals_key(const char *k, js_t *j, void *ctx) {
    paddy_hist_t *h = ctx;
    double d;
    if (!strcmp(k, "hours")) {
        ws(j);
        if (!js_number(j, &d)) return false;
        h->total_hours = d;
        return true;
    }
    if (!strcmp(k, "prints")) return js_int(j, &h->total_prints);
    if (!strcmp(k, "done")) return js_int(j, &h->done);
    if (!strcmp(k, "failed")) return js_int(j, &h->failed);
    if (!strcmp(k, "successPct")) return js_int(j, &h->success_pct);
    return false;
}

/* Walks an array of objects. each(j, index, ctx) reads one object; items past what it keeps are still read. */
static bool js_array(js_t *j, js_item_fn each, void *ctx) {
    ws(j);
    if (j->p >= j->end || *j->p != '[') return false;
    if (++j->depth > 12) return false;
    j->p++;
    ws(j);
    if (j->p < j->end && *j->p == ']') { j->p++; j->depth--; return true; }
    for (int i = 0;; i++) {
        ws(j);
        if (!each(j, i, ctx)) return false;
        ws(j);
        if (j->p >= j->end) return false;
        if (*j->p == ',') { j->p++; continue; }
        if (*j->p == ']') { j->p++; j->depth--; return true; }
        return false;
    }
}

static bool print_item(js_t *j, int i, void *ctx) {
    paddy_hist_t *h = ctx;
    paddy_print_t p;
    memset(&p, 0, sizeof p);
    if (!js_object(j, print_key, &p)) return false;
    if (i < PADDY_HIST_PRINTS) { h->prints[i] = p; h->print_count = i + 1; }
    return true;
}

static bool maint_item(js_t *j, int i, void *ctx) {
    paddy_hist_t *h = ctx;
    paddy_maint_t m;
    memset(&m, 0, sizeof m);
    if (!js_object(j, maint_key, &m)) return false;
    if (i < PADDY_MAINT_MAX) { h->maint[i] = m; h->maint_count = i + 1; }
    return true;
}

static bool hist_key(const char *k, js_t *j, void *ctx) {
    paddy_hist_t *h = ctx;
    double d;
    if (!strcmp(k, "ratio")) {
        ws(j);
        if (!js_number(j, &d)) return false;
        h->ratio = d;
        return true;
    }
    if (!strcmp(k, "samples")) return js_int(j, &h->samples);
    if (!strcmp(k, "totals")) return js_object(j, totals_key, h);
    if (!strcmp(k, "week")) { struct { int *prints; double *hours; } u = {&h->week_prints, &h->week_hours}; return js_object(j, use_key, &u); }
    if (!strcmp(k, "month")) { struct { int *prints; double *hours; } u = {&h->month_prints, &h->month_hours}; return js_object(j, use_key, &u); }
    if (!strcmp(k, "prints")) return js_array(j, print_item, h);
    if (!strcmp(k, "maintenance")) return js_array(j, maint_item, h);
    return false;
}

bool paddy_hist_parse(const char *json, size_t len, paddy_hist_t *out) {
    static paddy_hist_t h; /* not on a task stack: the struct is a few KB */
    memset(&h, 0, sizeof h);
    h.ratio = 1;
    js_t j = {json, json + len, 0};
    if (!js_object(&j, hist_key, &h)) return false;
    h.loaded = true;
    *out = h;
    return true;
}

void paddy_hours_text(char *out, size_t n, double hours) {
    if (hours < 10) snprintf(out, n, "%.1f h", hours);
    else snprintf(out, n, "%d h", rnd(hours));
}

int paddy_maint_pct(const paddy_maint_t *m) {
    if (m->hours <= 0) return 0;
    int p = rnd(m->since / m->hours * 100.0);
    return p < 0 ? 0 : p > 100 ? 100 : p;
}

void paddy_maint_line(const paddy_maint_t *m, char *out, size_t n) {
    double left = m->hours - m->since;
    if (m->due) snprintf(out, n, "Due now");
    else snprintf(out, n, "%d print hours left", rnd(left < 0 ? 0 : left));
}

/* ---------- audit ---------- */

typedef struct { paddy_audit_t *out; int max, n; } audit_ctx_t;

static bool audit_key(const char *k, js_t *j, void *ctx) {
    paddy_audit_t *e = ctx;
    if (!strcmp(k, "who")) return js_string(j, e->who, sizeof e->who);
    if (!strcmp(k, "what")) return js_string(j, e->what, sizeof e->what);
    if (!strcmp(k, "at")) {
        char t[48];
        if (!js_string(j, t, sizeof t)) return false;
        e->at = paddy_rfc3339(t);
        return true;
    }
    return false;
}

static bool audit_item(js_t *j, int i, void *ctx) {
    audit_ctx_t *a = ctx;
    paddy_audit_t e;
    memset(&e, 0, sizeof e);
    if (!js_object(j, audit_key, &e)) return false;
    if (i < a->max) { a->out[i] = e; a->n = i + 1; }
    return true;
}

int paddy_audit_parse(const char *json, size_t len, paddy_audit_t *out, int max) {
    audit_ctx_t a = {out, max, 0};
    js_t j = {json, json + len, 0};
    if (!js_array(&j, audit_item, &a)) return -1;
    return a.n;
}

/* ---------- people ---------- */

static bool methods_count(js_t *j, int *n) {
    ws(j);
    if (j->p >= j->end || *j->p != '[') return false;
    j->p++;
    *n = 0;
    ws(j);
    if (j->p < j->end && *j->p == ']') { j->p++; return true; }
    for (;;) {
        if (!js_skip(j)) return false;
        (*n)++;
        ws(j);
        if (j->p >= j->end) return false;
        if (*j->p == ',') { j->p++; continue; }
        if (*j->p == ']') { j->p++; return true; }
        return false;
    }
}

static bool person_key(const char *k, js_t *j, void *ctx) {
    paddy_person_t *p = ctx;
    if (!strcmp(k, "id")) return js_string(j, p->id, sizeof p->id);
    if (!strcmp(k, "name")) return js_string(j, p->name, sizeof p->name);
    if (!strcmp(k, "always")) return js_bool(j, &p->always);
    if (!strcmp(k, "methods")) return methods_count(j, &p->methods);
    return false;
}

typedef struct { paddy_person_t *out; int max, n; } people_ctx_t;

static bool person_item(js_t *j, int i, void *ctx) {
    people_ctx_t *a = ctx;
    paddy_person_t p;
    memset(&p, 0, sizeof p);
    if (!js_object(j, person_key, &p)) return false;
    if (i < a->max) { a->out[i] = p; a->n = i + 1; }
    return true;
}

int paddy_people_parse(const char *json, size_t len, paddy_person_t *out, int max) {
    people_ctx_t a = {out, max, 0};
    js_t j = {json, json + len, 0};
    if (!js_array(&j, person_item, &a)) return -1;
    return a.n;
}

bool paddy_person_parse(const char *json, size_t len, paddy_person_t *out) {
    paddy_person_t p;
    memset(&p, 0, sizeof p);
    js_t j = {json, json + len, 0};
    if (!js_object(&j, person_key, &p)) return false;
    *out = p;
    return true;
}

static bool method_key(const char *k, js_t *j, void *ctx) {
    paddy_created_t *c = ctx;
    if (!strcmp(k, "type")) return js_string(j, c->type, sizeof c->type);
    if (!strcmp(k, "target")) return js_string(j, c->target, sizeof c->target);
    return false;
}

static bool person_obj(const char *k, js_t *j, void *ctx) {
    paddy_created_t *c = ctx;
    if (!strcmp(k, "person")) return js_object(j, person_key, &c->person);
    if (!strcmp(k, "method")) {
        if (!js_object(j, method_key, c)) return false; /* null is skipped, so has_method stays false */
        c->has_method = true;
        return true;
    }
    return false;
}

bool paddy_created_parse(const char *json, size_t len, paddy_created_t *out) {
    paddy_created_t c;
    memset(&c, 0, sizeof c);
    js_t j = {json, json + len, 0};
    if (!js_object(&j, person_obj, &c) || !c.person.id[0]) return false;
    *out = c;
    return true;
}

void paddy_ntfy_split(const char *url, char *host, size_t hn, char *topic, size_t tn) {
    const char *p = strstr(url, "://");
    p = p ? p + 3 : url;
    const char *slash = strchr(p, '/');
    size_t hl = slash ? (size_t)(slash - p) : strlen(p);
    if (hl >= hn) hl = hn - 1;
    memcpy(host, p, hl);
    host[hl] = 0;
    snprintf(topic, tn, "%s", slash ? slash + 1 : url);
}

/* ---------- more request bodies ---------- */

static void esc2(const char *in, char *out, size_t n) { paddy_json_escape(in ? in : "", out, n); }

void paddy_body_maint(char *out, size_t n, const char *id) {
    char i[48];
    esc2(id, i, sizeof i);
    snprintf(out, n, "{\"id\":\"%s\"}", i);
}

void paddy_body_subscribe(char *out, size_t n, const char *id, const char *pin, bool always, bool milestones) {
    char i[96], p[32];
    esc2(id, i, sizeof i);
    esc2(pin, p, sizeof p);
    snprintf(out, n, "{\"id\":\"%s\",\"pin\":\"%s\",\"always\":%s,\"milestones\":%s}", i, p, always ? "true" : "false",
             milestones ? "true" : "false");
}

void paddy_body_create(char *out, size_t n, const char *name, const char *pin, const char *type) {
    char nm[96], p[32], t[24];
    esc2(name, nm, sizeof nm);
    esc2(pin, p, sizeof p);
    esc2(type, t, sizeof t);
    snprintf(out, n, "{\"name\":\"%s\",\"pin\":\"%s\",\"type\":\"%s\"}", nm, p, t);
}

void paddy_body_method(char *out, size_t n, const char *id, const char *pin, const char *type) {
    char i[96], p[32], t[24];
    esc2(id, i, sizeof i);
    esc2(pin, p, sizeof p);
    esc2(type, t, sizeof t);
    snprintf(out, n, "{\"id\":\"%s\",\"pin\":\"%s\",\"type\":\"%s\"}", i, p, t);
}

void paddy_trim_text(const char *in, char *out, size_t n) {
    if (!n) return;
    size_t l = in ? strlen(in) : 0;
    while (l && (in[l - 1] == '\n' || in[l - 1] == '\r' || in[l - 1] == ' ')) l--;
    if (l >= n) l = n - 1;
    if (l) memcpy(out, in, l);
    out[l] = 0;
}

/* ---------- move and extrude ---------- */

int paddy_step_clamp(int mm) { return (mm == 1 || mm == 10 || mm == 50) ? mm : 10; }

bool paddy_move_allowed(bool link_live, paddy_mode_t mode) {
    return link_live && (mode == PADDY_MODE_IDLE || mode == PADDY_MODE_DONE);
}

bool paddy_jog_needs_confirm(char axis, int mm) { return axis == 'Z' && mm < 0; }

int paddy_extrude_mm(int step) { return step < 50 ? step : 50; }

const char *paddy_move_hint(bool link_live, paddy_mode_t mode) {
    return paddy_move_allowed(link_live, mode) ? "" : "Wait until the printer is idle to move it.";
}

/* ---------- plate cooling ---------- */

void paddy_cool_init(paddy_cool_t *c) { memset(c, 0, sizeof *c); }

void paddy_cool_feed(paddy_cool_t *c, paddy_mode_t mode, double bed_now, int64_t now_ms) {
    if (mode == PADDY_MODE_PRINTING || mode == PADDY_MODE_HEATING) {
        c->n = 0;
        c->cooled = false;
    } else if ((mode == PADDY_MODE_DONE || mode == PADDY_MODE_FAILED || mode == PADDY_MODE_IDLE) && bed_now > 35) {
        if (c->n == 0 || now_ms - c->t_ms[c->n - 1] > 15000) {
            if (c->n == PADDY_COOL_MAX) {
                memmove(c->t_ms, c->t_ms + 1, (PADDY_COOL_MAX - 1) * sizeof c->t_ms[0]);
                memmove(c->bed, c->bed + 1, (PADDY_COOL_MAX - 1) * sizeof c->bed[0]);
                c->n--;
            }
            c->t_ms[c->n] = now_ms;
            c->bed[c->n] = bed_now;
            c->n++;
        }
    } else if (bed_now > 0 && bed_now <= 35 && c->n > 0) {
        c->n = 0;
        c->cooled = true;
    }
}

void paddy_cool_text(const paddy_cool_t *c, paddy_mode_t mode, double bed_now, int units, char *out, size_t n) {
    out[0] = 0;
    if (mode != PADDY_MODE_DONE && mode != PADDY_MODE_IDLE && mode != PADDY_MODE_FAILED) return;
    int bed = rnd(bed_now);
    if (c->cooled || ((mode == PADDY_MODE_DONE || mode == PADDY_MODE_FAILED) && bed <= 35)) {
        if (mode == PADDY_MODE_DONE || mode == PADDY_MODE_FAILED) snprintf(out, n, "The plate is cool. Ready to take off.");
        return;
    }
    if (bed <= 35 || c->n < 1) return;
    char deg[16];
    paddy_temp_text(deg, sizeof deg, bed, units);
    if (c->n < 3 || c->t_ms[c->n - 1] - c->t_ms[0] < 60000) {
        snprintf(out, n, "Plate cooling: %s", deg);
        return;
    }
    double xs[PADDY_COOL_MAX], ys[PADDY_COOL_MAX], mx = 0, my = 0, num = 0, den = 0;
    for (int i = 0; i < c->n; i++) {
        xs[i] = (double)(c->t_ms[i] - c->t_ms[0]) / 60000.0;
        double v = c->bed[i] - 25;
        ys[i] = log(v < 1 ? 1 : v);
        mx += xs[i];
        my += ys[i];
    }
    mx /= c->n;
    my /= c->n;
    for (int i = 0; i < c->n; i++) {
        num += (xs[i] - mx) * (ys[i] - my);
        den += (xs[i] - mx) * (xs[i] - mx);
    }
    double k = den != 0 ? -num / den : 0;
    if (k <= 0.002) {
        snprintf(out, n, "Plate cooling: %s", deg);
        return;
    }
    int mins = rnd(log((bed - 25) / 10.0) / k);
    if (mins < 1) mins = 1;
    snprintf(out, n, "Plate cooling: about %d min until it is safe to take off", mins);
}

/* ---------- AI Watch ---------- */

void paddy_watch_chip(const paddy_state_t *s, paddy_mode_t mode, int64_t now_unix, paddy_watch_chip_t *c) {
    memset(c, 0, sizeof *c);
    if (!s->has_watch || !s->watch_on) return;
    if (mode != PADDY_MODE_PRINTING && mode != PADDY_MODE_PAUSED && mode != PADDY_MODE_HEATING && mode != PADDY_MODE_DONE &&
        mode != PADDY_MODE_FAILED && mode != PADDY_MODE_LOWFIL && mode != PADDY_MODE_RUNOUT)
        return;
    c->shown = true;
    bool fail = !strcmp(s->watch_status, "failing"), warn = !strcmp(s->watch_status, "warning"), ok = !strcmp(s->watch_status, "ok");
    c->level = fail ? PADDY_WATCH_FAIL : warn ? PADDY_WATCH_WARN : PADDY_WATCH_CALM;
    snprintf(c->text, sizeof c->text, "%s", fail ? "Looks like it is failing" : warn ? "Check the print" : ok ? "Watching, looks fine" : "Watching");
    static const struct { const char *k, *w; } words[] = {{"spaghetti", "tangled filament"}, {"detached", "the part came off"}, {"blob", "a lump on the nozzle"},
                                                         {"layer-shift", "layers shifted"}, {"no-extrusion", "nothing coming out"}, {"other", "something looks off"}};
    const char *why = "";
    if (fail || warn) {
        if (s->watch_reason[0]) why = s->watch_reason;
        else for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) if (!strcmp(s->watch_problem, words[i].k)) why = words[i].w;
    }
    char ago[24];
    if (s->watch_at > 0 && now_unix > 0) paddy_ago(ago, sizeof ago, s->watch_at, now_unix); else snprintf(ago, sizeof ago, "first look soon");
    if (why[0]) snprintf(c->sub, sizeof c->sub, "%s, %s", why, ago); else snprintf(c->sub, sizeof c->sub, "%s", ago);
}

static void ps_fill_kv(char *out, size_t n, const char *tmpl, const char *const *keys, const char *const *vals, int cnt);

void paddy_ai_cell(const paddy_state_t *s, paddy_mode_t mode, int64_t now_unix, paddy_cell_t *c) {
    memset(c, 0, sizeof *c);
    paddy_watch_chip_t w;
    paddy_watch_chip(s, mode, now_unix, &w);
    if (!w.shown) return;
    c->shown = true;
    char ago[24] = "";
    if (s->watch_at > 0 && now_unix > 0) paddy_ago(ago, sizeof ago, s->watch_at, now_unix); else snprintf(ago, sizeof ago, "%s", "first look soon");
    const char *why = "";
    static const struct { const char *k, *w; } words[] = {{"spaghetti", "tangled filament"}, {"detached", "the part came off"}, {"blob", "a lump on the nozzle"},
                                                         {"layer-shift", "layers shifted"}, {"no-extrusion", "nothing coming out"}, {"other", "something looks off"}};
    why = "something looks off"; /* the short class phrase, never the AI's full sentence: that stays in the detail sheet */
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) if (!strcmp(s->watch_problem, words[i].k)) why = words[i].w;
    const char *k[] = {"ago", "why"}, *v[] = {ago, why};
    if (s->watch_down) { c->level = 3; snprintf(c->t, sizeof c->t, "%s", PS_PANEL_AI_DOWN_T); snprintf(c->s, sizeof c->s, "%s", PS_PANEL_AI_DOWN_S); }
    else if (w.level == PADDY_WATCH_FAIL) { c->level = 2; ps_fill_kv(c->t, sizeof c->t, PS_PANEL_AI_FAIL_T, k, v, 2); ps_fill_kv(c->s, sizeof c->s, PS_PANEL_AI_FAIL_S, k, v, 2); }
    else if (w.level == PADDY_WATCH_WARN) { c->level = 1; ps_fill_kv(c->t, sizeof c->t, PS_PANEL_AI_SAW_T, k, v, 2); ps_fill_kv(c->s, sizeof c->s, PS_PANEL_AI_SAW_S, k, v, 2); }
    else if (s->watch_checking) { snprintf(c->t, sizeof c->t, "%s", PS_PANEL_AI_LOOKING_T); snprintf(c->s, sizeof c->s, "%s", PS_PANEL_AI_LOOKING_S); }
    else { ps_fill_kv(c->t, sizeof c->t, PS_PANEL_AI_FINE_T, k, v, 2); ps_fill_kv(c->s, sizeof c->s, PS_PANEL_AI_FINE_S, k, v, 2); }
}

void paddy_ai_notice(const paddy_state_t *s, paddy_cell_t *c) {
    memset(c, 0, sizeof *c);
    if (!s->has_watch || !s->watch_on) return;
    if (s->watch_down) { c->shown = true; c->level = 3; snprintf(c->t, sizeof c->t, "%s", PS_PANEL_AI_DOWN_T); snprintf(c->s, sizeof c->s, "%s", PS_PANEL_AI_DOWN_S); }
    else if (!strcmp(s->watch_class, "camera")) { c->shown = true; c->level = 1; snprintf(c->t, sizeof c->t, "%s", PS_PANEL_AI_CAMERA_T); snprintf(c->s, sizeof c->s, "%s", PS_PANEL_AI_CAMERA_S); }
    else if (!strcmp(s->watch_class, "light")) { c->shown = true; c->level = 1; snprintf(c->t, sizeof c->t, "%s", PS_PANEL_AI_LIGHT_T); snprintf(c->s, sizeof c->s, "%s", PS_PANEL_AI_LIGHT_S); }
}

void paddy_fil_cell(const paddy_state_t *s, const char *job_material, paddy_cell_t *c) {
    memset(c, 0, sizeof *c);
    char slot[16];
    const char *k[] = {"material", "slot"};
    for (int i = 0; i < s->tray_count && i < 4; i++) {
        const paddy_tray_t *t = &s->trays[i];
        if (t->active && t->type[0] && strcmp(t->type, "Empty")) {
            snprintf(slot, sizeof slot, "%d", i + 1);
            const char *v[] = {t->type, slot};
            c->shown = true;
            ps_fill_kv(c->t, sizeof c->t, PS_PANEL_FIL_SLOT_T, k, v, 2);
            snprintf(c->s, sizeof c->s, "%s", PS_PANEL_FIL_SLOT_S);
            return;
        }
    }
    if (s->has_ext && s->ext.active && s->ext.type[0]) {
        const char *v[] = {s->ext.type, ""};
        c->shown = true;
        ps_fill_kv(c->t, sizeof c->t, PS_PANEL_FIL_EXT_T, k, v, 2);
        snprintf(c->s, sizeof c->s, "%s", PS_PANEL_FIL_EXT_S);
        return;
    }
    if (job_material && job_material[0]) {
        const char *v[] = {job_material, ""};
        c->shown = true;
        ps_fill_kv(c->t, sizeof c->t, PS_PANEL_FIL_JOB_T, k, v, 2);
        snprintf(c->s, sizeof c->s, "%s", PS_PANEL_FIL_JOB_S);
    }
}

/* "Possible {what}, {pct}% sure": the placeholders of the shared strings filled in. Unknown ones stay as they are. */
static void ps_fill(char *out, size_t n, const char *tmpl, const char *material, int pct, const ps_problem_t *pr, const char *ago) {
    char what[40] = "", What[40] = "", sees[40] = "", words[40] = "", pc[8] = "", ag[24] = "";
    if (pr) {
        snprintf(what, sizeof what, "%s", pr->name);
        snprintf(What, sizeof What, "%s", pr->name);
        if (What[0] >= 'a' && What[0] <= 'z') What[0] = (char)(What[0] - 32);
        snprintf(sees, sizeof sees, "%s", pr->sees);
        snprintf(words, sizeof words, "%s", pr->words);
    }
    snprintf(pc, sizeof pc, "%d", pct);
    snprintf(ag, sizeof ag, "%s", ago ? ago : "");
    size_t o = 0;
    for (const char *p = tmpl; *p && o + 1 < n;) {
        if (*p == '{') {
            const char *e = strchr(p, '}');
            if (e) {
                char key[16];
                size_t kl = (size_t)(e - p - 1);
                if (kl < sizeof key) {
                    memcpy(key, p + 1, kl);
                    key[kl] = 0;
                    const char *val = !strcmp(key, "what") ? what : !strcmp(key, "What") ? What : !strcmp(key, "sees") ? sees : !strcmp(key, "words") ? words :
                                      !strcmp(key, "pct") ? pc : !strcmp(key, "ago") ? ag : !strcmp(key, "material") ? (material ? material : "") : NULL;
                    if (val) {
                        o += (size_t)snprintf(out + o, n - o, "%s", val);
                        p = e + 1;
                        continue;
                    }
                }
            }
        }
        out[o++] = *p++;
    }
    out[o < n ? o : n - 1] = 0;
}

static void ps_fill_kv(char *out, size_t n, const char *tmpl, const char *const *keys, const char *const *vals, int cnt) {
    size_t o = 0;
    for (const char *p = tmpl; *p && o + 1 < n;) {
        if (*p == '{') {
            const char *e = strchr(p, '}');
            if (e) {
                int hit = -1;
                for (int i = 0; i < cnt; i++) if (strlen(keys[i]) == (size_t)(e - p - 1) && !strncmp(p + 1, keys[i], (size_t)(e - p - 1))) hit = i;
                if (hit >= 0) {
                    o += (size_t)snprintf(out + o, n - o, "%s", vals[hit]);
                    p = e + 1;
                    continue;
                }
            }
        }
        out[o++] = *p++;
    }
    out[o < n ? o : n - 1] = 0;
}

void paddy_ai_evidence(const paddy_state_t *s, char out[4][100]) {
    for (int i = 0; i < 4; i++) out[i][0] = 0;
    if (!s->has_watch || !s->watch_on) return;
    const char *kind = !strcmp(s->watch_class, "print") ? PS_AI_KIND_PRINT : !strcmp(s->watch_class, "safety") ? PS_AI_KIND_SAFETY :
                       !strcmp(s->watch_class, "camera") ? PS_AI_KIND_CAMERA : !strcmp(s->watch_class, "light") ? PS_AI_KIND_LIGHT :
                       !strcmp(s->watch_class, "unclear") ? PS_AI_KIND_UNCLEAR : "";
    snprintf(out[0], 100, "%s", kind);
    char v[8], n[8], f[8];
    snprintf(v, sizeof v, "%d", s->watch_votes);
    snprintf(n, sizeof n, "%d", s->watch_need);
    snprintf(f, sizeof f, "%d", s->watch_frames);
    const char *k[] = {"votes", "need", "frames"}, *vl[] = {v, n, f};
    if (s->watch_need > 0 && s->watch_votes > 0) ps_fill_kv(out[1], 100, PS_AI_VOTES, k, vl, 3);
    if (s->watch_frames > 1) ps_fill_kv(out[2], 100, PS_AI_FRAMES, k, vl, 3);
    if (s->watch_light_auto) snprintf(out[3], 100, "%s", PS_AI_LIGHT_AUTO);
}

void paddy_ai_lines(const paddy_state_t *s, int64_t now_unix, char out[5][100]) {
    for (int i = 0; i < 5; i++) out[i][0] = 0;
    if (!s->has_watch || !s->watch_on) return;
    paddy_view_t v;
    memset(&v, 0, sizeof v);
    v.mode = PADDY_MODE_PRINTING;
    paddy_pcard_t c;
    paddy_printcard(s, &v, now_unix, &c);
    const char *state = c.ai == PADDY_AI_UNREACHABLE ? PS_AI_UNREACHABLE : c.ai == PADDY_AI_FAILING ? PS_AI_FAILING : c.ai == PADDY_AI_POSSIBLE ? PS_AI_POSSIBLE :
                        c.ai == PADDY_AI_CHECKING ? PS_AI_CHECKING : PS_AI_WATCHING;
    snprintf(out[0], 100, "%s", state);
    char pct[8], mn[8], ago[24];
    snprintf(pct, sizeof pct, "%d", s->watch_conf);
    snprintf(mn, sizeof mn, "%d", s->watch_every);
    if (s->watch_at > 0 && now_unix > 0) paddy_ago(ago, sizeof ago, s->watch_at, now_unix); else ago[0] = 0;
    const char *verdict = !strcmp(s->watch_status, "ok") ? "looks fine" : !strcmp(s->watch_status, "warning") ? "possible problem" : !strcmp(s->watch_status, "failing") ? "failing" : "";
    const char *k[] = {"verdict", "pct", "ago", "min", "model"};
    const char *vl[] = {verdict, pct, ago, mn, s->watch_model};
    if (verdict[0] && s->watch_conf > 0) ps_fill_kv(out[1], 100, PS_AI_VERDICT, k, vl, 5);
    else if (verdict[0]) snprintf(out[1], 100, "Last look: %s", verdict);
    if (ago[0]) ps_fill_kv(out[2], 100, PS_AI_WHEN, k, vl, 5);
    if (s->watch_every > 0) ps_fill_kv(out[3], 100, PS_AI_EVERY, k, vl, 5);
    if (s->watch_model[0]) ps_fill_kv(out[4], 100, PS_AI_WHO, k, vl, 5);
}

/* ---------- GET /api/health ---------- */
static bool hrow_key(const char *k, js_t *j, void *ctx) {
    paddy_hrow_t *r = ctx;
    if (!strcmp(k, "id")) return js_string(j, r->id, sizeof r->id);
    if (!strcmp(k, "group")) return js_string(j, r->group, sizeof r->group);
    if (!strcmp(k, "name")) return js_string(j, r->name, sizeof r->name);
    if (!strcmp(k, "status")) return js_string(j, r->status, sizeof r->status);
    if (!strcmp(k, "title")) return js_string(j, r->title, sizeof r->title);
    if (!strcmp(k, "sub")) return js_string(j, r->sub, sizeof r->sub);
    if (!strcmp(k, "action")) return js_string(j, r->action, sizeof r->action);
    return false;
}
static bool hrow_item(js_t *j, int i, void *ctx) {
    paddy_health_t *h = ctx;
    if (i >= PADDY_HEALTH_MAX) return js_skip(j);
    memset(&h->rows[i], 0, sizeof h->rows[i]);
    if (!js_object(j, hrow_key, &h->rows[i])) return false;
    h->count = i + 1;
    return true;
}
static bool health_key(const char *k, js_t *j, void *ctx) {
    paddy_health_t *h = ctx;
    if (!strcmp(k, "status")) return js_string(j, h->status, sizeof h->status);
    if (!strcmp(k, "rows")) {
        ws(j);
        if (j->p + 4 <= j->end && !strncmp(j->p, "null", 4)) { j->p += 4; return true; }
        return js_array(j, hrow_item, h);
    }
    return false;
}
bool paddy_health_parse(const char *json, size_t len, paddy_health_t *out) {
    static paddy_health_t h;
    memset(&h, 0, sizeof h);
    js_t j = {json, json + len, 0};
    if (!js_object(&j, health_key, &h)) return false;
    h.loaded = true;
    *out = h;
    return true;
}
static int hrank(const char *s) { return !strcmp(s, "bad") ? 0 : !strcmp(s, "warn") ? 1 : !strcmp(s, "ok") ? 2 : 3; }
void paddy_health_order(const paddy_health_t *h, int order[PADDY_HEALTH_MAX]) {
    int n = 0;
    for (int r = 0; r < 4; r++)
        for (int i = 0; i < h->count && i < PADDY_HEALTH_MAX; i++)
            if (hrank(h->rows[i].status) == r) order[n++] = i;
    for (; n < PADDY_HEALTH_MAX; n++) order[n] = -1;
}

static bool has_ci(const char *hay, const char *needle) {
    size_t n = strlen(needle);
    for (; *hay; hay++) if (!strncasecmp(hay, needle, n)) return true;
    return false;
}

void paddy_saver_card(const paddy_state_t *s, const paddy_view_t *v, const paddy_pcard_t *pc, int64_t now_unix, int rem_min, int tz_min, bool clock24, int units, paddy_saver_t *out) {
    memset(out, 0, sizeof *out);
    paddy_mode_t m = v->mode;
    out->level = pc->level;
    bool busy = m == PADDY_MODE_PRINTING || m == PADDY_MODE_PAUSED || m == PADDY_MODE_HEATING || m == PADDY_MODE_RUNOUT || m == PADDY_MODE_LOWFIL;
    char at[40] = "", ago[24] = "", temp[24] = "", pct[8];
    if (busy) {
        char fa[40];
        paddy_done_at(fa, sizeof fa, now_unix, rem_min, tz_min, clock24);
        if (!strncmp(fa, "Done at ", 8)) snprintf(at, sizeof at, "%s", fa + 8);
    }
    if (s->ended_at > 0 && now_unix > 0) paddy_ago(ago, sizeof ago, s->ended_at, now_unix);
    snprintf(pct, sizeof pct, "%d", s->percent < 0 ? 0 : s->percent > 100 ? 100 : s->percent);
    const char *ak[] = {"at", "pct", "temp", "ago", "name"};
    const double hot_now = v->bed_now > v->nozzle_now ? v->bed_now : v->nozzle_now; /* the worse of the two decides, and the line names it */
    const char *hot_name = v->nozzle_now > v->bed_now ? "Nozzle" : "Plate";
    /* A heater aimed above where it is means the printer is warming up, never cooling, whatever the mode word says yet. */
    const bool warming_up = (v->bed_target > v->bed_now + 3 || v->nozzle_target > v->nozzle_now + 3) && (m == PADDY_MODE_IDLE || m == PADDY_MODE_DONE);
    if (m == PADDY_MODE_HEATING || warming_up) {
        paddy_prep_t pr;
        paddy_prep(v, &pr);
        char a[16], b[16];
        paddy_temp_text(a, sizeof a, pr.now, units);
        paddy_temp_text(b, sizeof b, pr.target, units);
        if (pr.target > 0) snprintf(temp, sizeof temp, "%.8s of %.8s", a, b); else snprintf(temp, sizeof temp, "%.8s", a);
        out->kind = PADDY_SV_WARMING;
        out->bar = true;
        out->pct = pr.pct;
    } else if (busy) {
        out->kind = m == PADDY_MODE_PRINTING ? PADDY_SV_PRINTING : PADDY_SV_PAUSED;
        out->bar = true;
        out->pct = s->percent < 0 ? 0 : s->percent > 100 ? 100 : s->percent;
    } else if (m == PADDY_MODE_DONE) {
        out->kind = hot_now >= 40 ? PADDY_SV_COOLING : PADDY_SV_DONE;
    } else if (m == PADDY_MODE_FAILED) out->kind = PADDY_SV_FAILED;
    else out->kind = (hot_now >= 40 && m == PADDY_MODE_IDLE) ? PADDY_SV_COOLING : PADDY_SV_READY;
    if (out->kind == PADDY_SV_COOLING) { char a[16]; paddy_temp_text(a, sizeof a, hot_now, units); snprintf(temp, sizeof temp, "%s", a); }
    /* the status word */
    const char *st = out->kind == PADDY_SV_READY ? PS_SAVER_READY : out->kind == PADDY_SV_DONE ? PS_SAVER_DONE : out->kind == PADDY_SV_COOLING ? PS_STATUS_COOLING :
                     out->kind == PADDY_SV_FAILED ? PS_STATUS_FAILED : pc->status;
    snprintf(out->status, sizeof out->status, "%s", st);
    const char *vl[] = {at, pct, temp, ago, hot_name};
    if (busy) {
        out->time = true;
        const char *t = out->kind == PADDY_SV_WARMING ? PS_SAVER_READY_BY_BED : out->kind == PADDY_SV_PAUSED || out->kind == PADDY_SV_PRINTING ? PS_SAVER_READY_BY_PCT : PS_SAVER_READY_BY;
        if (at[0]) ps_fill_kv(out->line2, sizeof out->line2, t, ak, vl, 5);
        else if (out->kind != PADDY_SV_WARMING) snprintf(out->line2, sizeof out->line2, "%s%%", pct);
    } else if (out->kind == PADDY_SV_DONE || out->kind == PADDY_SV_COOLING) {
        if (ago[0]) ps_fill_kv(out->line1, sizeof out->line1, PS_SAVER_FINISHED, ak, vl, 5);
        if (out->kind == PADDY_SV_COOLING) ps_fill_kv(out->line2, sizeof out->line2, PS_SAVER_COOLING, ak, vl, 5);
        else snprintf(out->line2, sizeof out->line2, "%s", PS_SAVER_REMOVE);
    } else if (out->kind == PADDY_SV_FAILED) {
        if (ago[0]) ps_fill_kv(out->line1, sizeof out->line1, PS_SAVER_FAILED_AGO, ak, vl, 5);
    } else if (out->kind == PADDY_SV_COOLING) {
        ps_fill_kv(out->line2, sizeof out->line2, PS_SAVER_COOLING, ak, vl, 5);
    }
    if (pc->level != PADDY_PC_OK) {
        if (pc->ai_what[0] && pc->level == PADDY_PC_WARN) {
            const char *wk[] = {"what"};
            const char *wv[] = {pc->ai_what};
            ps_fill_kv(out->alert, sizeof out->alert, PS_SAVER_LOOK_WARN, wk, wv, 1);
        } else snprintf(out->alert, sizeof out->alert, "%s", PS_SAVER_LOOK);
    }
}

void paddy_printcard(const paddy_state_t *s, const paddy_view_t *v, int64_t now_unix, paddy_pcard_t *out) { paddy_printcard_u(s, v, now_unix, PADDY_UNITS_C, out); }

void paddy_printcard_u(const paddy_state_t *s, const paddy_view_t *v, int64_t now_unix, int units, paddy_pcard_t *out) {
    memset(out, 0, sizeof *out);
    paddy_mode_t m = v->mode;
    bool watch = s->has_watch && s->watch_on && (m == PADDY_MODE_PRINTING || m == PADDY_MODE_PAUSED || m == PADDY_MODE_HEATING);
    bool failing = !strcmp(s->watch_status, "failing"), warning = !strcmp(s->watch_status, "warning");
    bool twice = failing && !strcmp(s->watch_alert, "failing"); /* two failing looks in a row: the server raised the failing alert */
    out->level = PADDY_PC_OK;
    if (watch && twice) out->level = PADDY_PC_ERROR;
    else if (watch && (warning || failing)) out->level = PADDY_PC_WARN;
    if (m == PADDY_MODE_RUNOUT) out->level = PADDY_PC_ERROR;
    else if (m == PADDY_MODE_LOWFIL) out->level = PADDY_PC_WARN;
    /* the AI icon */
    if (!s->has_watch || !s->watch_on) out->ai = PADDY_AI_HIDDEN;
    else if (s->watch_down) out->ai = PADDY_AI_UNREACHABLE;
    else if (watch && twice) out->ai = PADDY_AI_FAILING;
    else if (watch && (warning || failing)) out->ai = PADDY_AI_POSSIBLE;
    else if (s->watch_checking) out->ai = PADDY_AI_CHECKING;
    else out->ai = PADDY_AI_WATCHING;
    /* the status word */
    const char *st = m == PADDY_MODE_HEATING ? PS_STATUS_WARMING : m == PADDY_MODE_PAUSED ? PS_STATUS_PAUSED : m == PADDY_MODE_FAILED ? PS_STATUS_FAILED :
                     m == PADDY_MODE_DONE ? ((v->bed_now > 45 || v->nozzle_now > 45) ? PS_STATUS_COOLING : PS_STATUS_FINISHED) : PS_STATUS_PRINTING;
    const bool fil = has_ci(s->error, "filament") || has_ci(s->error, "runout") || has_ci(s->error, "AMS") || !s->error[0];
    if (m == PADDY_MODE_RUNOUT) st = fil ? PS_STATUS_RUNOUT : PS_STATUS_ERROR;
    else if (m == PADDY_MODE_LOWFIL) st = PS_STATUS_LOWFIL;
    else if (out->level == PADDY_PC_ERROR) st = PS_STATUS_FAILING;
    else if (out->level == PADDY_PC_WARN) st = PS_STATUS_CHECK;
    snprintf(out->status, sizeof out->status, "%s", st);
    /* what the safety and mechanical watchdogs see: the worst issue takes the card (an error beats a warning, and either beats a quiet AI) */
    int wi = -1;
    bool busyish = m == PADDY_MODE_PRINTING || m == PADDY_MODE_PAUSED || m == PADDY_MODE_HEATING;
    for (int i = 0; busyish && i < s->issue_count && i < 3; i++) {
        bool err = !strcmp(s->issues[i].level, "error");
        if (wi < 0 || (err && strcmp(s->issues[wi].level, "error"))) wi = i;
    }
    if (wi >= 0 && (!strcmp(s->issues[wi].level, "error") || out->level == PADDY_PC_OK)) {
        bool err = !strcmp(s->issues[wi].level, "error");
        if (!(out->level == PADDY_PC_ERROR && !err)) out->level = err ? PADDY_PC_ERROR : PADDY_PC_WARN;
        out->issue = true;
        snprintf(out->status, sizeof out->status, "%.27s", s->issues[wi].word[0] ? s->issues[wi].word : err ? PS_STATUS_FAILING : PS_STATUS_CHECK);
        snprintf(out->line1, sizeof out->line1, "%s", s->issues[wi].title);
        snprintf(out->line2, sizeof out->line2, "%s", s->issues[wi].sub);
        snprintf(out->s1t, sizeof out->s1t, "%s", err ? PS_PANEL_ISSUE_ERROR_T : PS_PANEL_ISSUE_WARN_T);
        snprintf(out->s1s, sizeof out->s1s, "%s", err ? PS_PANEL_ISSUE_ERROR_S : PS_PANEL_ISSUE_WARN_S);
        if (v->nozzle_now > 45 || v->bed_now > 45) {
            snprintf(out->s2t, sizeof out->s2t, "%s", PS_PANEL_SAFETY_T);
            snprintf(out->s2s, sizeof out->s2s, "%s", PS_PANEL_SAFETY_S);
        }
        return;
    }
    /* the issue and the instruction slot 1 */
    const ps_problem_t *pr = &PS_PROBLEMS[sizeof PS_PROBLEMS / sizeof PS_PROBLEMS[0] - 1]; /* "other" is last */
    for (size_t i = 0; i < sizeof PS_PROBLEMS / sizeof PS_PROBLEMS[0]; i++) if (!strcmp(PS_PROBLEMS[i].key, s->watch_problem)) pr = &PS_PROBLEMS[i];
    char ago[24];
    if (s->watch_at > 0 && now_unix > 0) paddy_ago(ago, sizeof ago, s->watch_at, now_unix); else snprintf(ago, sizeof ago, "just now");
    int pct = s->watch_conf;
    if (m == PADDY_MODE_RUNOUT && fil) {
        out->issue = true;
        snprintf(out->line1, sizeof out->line1, "%s", PS_ISSUE_RUNOUT_TITLE);
        snprintf(out->line2, sizeof out->line2, "%s", PS_ISSUE_RUNOUT_PART);
        snprintf(out->s1t, sizeof out->s1t, "%s", PS_PANEL_PRINTER_ERROR_T);
        snprintf(out->s1s, sizeof out->s1s, "%s", PS_PANEL_PRINTER_ERROR_S);
    } else if (m == PADDY_MODE_RUNOUT) { /* any other printer error: the printer's own words, and what to do */
        out->issue = true;
        snprintf(out->line1, sizeof out->line1, "%.90s", s->error);
        const char *ck[] = {"code"};
        const char *cv[] = {s->error_code};
        if (s->error_code[0]) ps_fill_kv(out->line2, sizeof out->line2, PS_ISSUE_ERROR_CODE_LINE, ck, cv, 1);
        snprintf(out->s1t, sizeof out->s1t, "%s", PS_PANEL_PRINTER_FIX_T);
        snprintf(out->s1s, sizeof out->s1s, "%s", PS_PANEL_PRINTER_FIX_S);
    } else if (m == PADDY_MODE_LOWFIL) {
        out->issue = true;
        snprintf(out->line1, sizeof out->line1, "%s", PS_ISSUE_LOW_TITLE);
        snprintf(out->line2, sizeof out->line2, "%s", PS_ISSUE_LOW_PART);
        snprintf(out->s1t, sizeof out->s1t, "%s", PS_PANEL_LOW_FILAMENT_T);
        snprintf(out->s1s, sizeof out->s1s, "%s", PS_PANEL_LOW_FILAMENT_S);
    } else if (out->level == PADDY_PC_ERROR) {
        out->issue = true;
        /* smoke and flame are seen once, not "twice in a row": a problem may bring its own lines */
        snprintf(out->ai_what, sizeof out->ai_what, "%s", pr->name);
        ps_fill(out->line1, sizeof out->line1, pr->errTitle[0] ? pr->errTitle : PS_ISSUE_ERROR_TITLE, NULL, pct, pr, ago);
        ps_fill(out->line2, sizeof out->line2, pr->errPart[0] ? pr->errPart : PS_ISSUE_ERROR_PART, NULL, pct, pr, ago);
        ps_fill(out->s1t, sizeof out->s1t, PS_PANEL_ERROR_T, NULL, pct, pr, ago);
        ps_fill(out->s1s, sizeof out->s1s, pr->errTitle[0] ? pr->errTitle : PS_PANEL_ERROR_S, NULL, pct, pr, ago);
    } else if (out->level == PADDY_PC_WARN) {
        out->issue = true;
        snprintf(out->ai_what, sizeof out->ai_what, "%s", pr->name);
        ps_fill(out->line1, sizeof out->line1, PS_ISSUE_WARN_TITLE, NULL, pct, pr, ago);
        if (pct <= 0) { char *c = strstr(out->line1, ", 0% sure"); if (c) *c = 0; }
        ps_fill(out->line2, sizeof out->line2, PS_ISSUE_WARN_PART, NULL, pct, pr, ago);
        ps_fill(out->s1t, sizeof out->s1t, PS_PANEL_WARN_T, NULL, pct, pr, ago);
        ps_fill(out->s1s, sizeof out->s1s, PS_PANEL_WARN_S, NULL, pct, pr, ago);
    } else {
        if (m == PADDY_MODE_HEATING) { /* warming up: nothing to do, and how far along it is */
            paddy_prep_t pr;
            paddy_prep(v, &pr);
            char a[16], b[16], tt[40];
            paddy_temp_text(a, sizeof a, pr.now, units);
            paddy_temp_text(b, sizeof b, pr.target, units);
            if (pr.target > 0) snprintf(tt, sizeof tt, "%s of %s", a, b); else snprintf(tt, sizeof tt, "%s", a);
            const char *wk[] = {"name", "temp"};
            const char *wv[] = {pr.nozzle ? "Nozzle" : "Bed", tt};
            snprintf(out->s1t, sizeof out->s1t, "%s", s->stage_word[0] ? s->stage_word : PS_PANEL_WARMING_T);
            ps_fill_kv(out->s1s, sizeof out->s1s, PS_PANEL_WARMING_S, wk, wv, 2);
        } else {
        /* the door tip comes from the filament the printer reports in use, never from the file; unknown or other: no tip */
        const char *mat = NULL;
        for (int i = 0; i < s->tray_count && i < 4; i++) if (s->trays[i].active && s->trays[i].type[0]) mat = s->trays[i].type;
        if (!mat && s->ext.active && s->ext.type[0]) mat = s->ext.type;
        if (mat && (!strcasecmp(mat, "PLA") || !strcasecmp(mat, "PETG"))) {
            ps_fill(out->s1t, sizeof out->s1t, PS_PANEL_TIP_COOL_T, mat, pct, pr, ago);
            ps_fill(out->s1s, sizeof out->s1s, PS_PANEL_TIP_COOL_S, mat, pct, pr, ago);
        } else if (mat && (!strcasecmp(mat, "ABS") || !strcasecmp(mat, "ASA"))) {
            ps_fill(out->s1t, sizeof out->s1t, PS_PANEL_TIP_WARM_T, mat, pct, pr, ago);
            ps_fill(out->s1s, sizeof out->s1s, PS_PANEL_TIP_WARM_S, mat, pct, pr, ago);
        }
        }
    }
    /* slot 2: the safety line stays while anything is hot */
    if (v->nozzle_now > 45 || v->bed_now > 45) {
        snprintf(out->s2t, sizeof out->s2t, "%s", PS_PANEL_SAFETY_T);
        snprintf(out->s2s, sizeof out->s2s, "%s", PS_PANEL_SAFETY_S);
    }
}

int paddy_watch_tone(const paddy_state_t *s, int64_t *last_alert, bool *primed) {
    int tone = PADDY_TONE_NONE;
    if (*primed && s->has_watch && s->watch_alert_at > 0 && s->watch_alert_at != *last_alert)
        tone = !strcmp(s->watch_alert, "failing") ? PADDY_TONE_FAILED : PADDY_TONE_WARNING;
    if (s->has_watch) *last_alert = s->watch_alert_at;
    *primed = true;
    return tone;
}

/* ---------- heating up ---------- */

void paddy_heat_init(paddy_heat_t *h) { memset(h, 0, sizeof *h); }

bool paddy_heat_feed(paddy_heat_t *h, paddy_mode_t mode, double bed_now, double bed_target, double nozzle_now, double nozzle_target, int64_t now_ms) {
    double cur[PADDY_HEAT_N] = {bed_now, nozzle_now}, tgt[PADDY_HEAT_N] = {bed_target, nozzle_target};
    bool newly = false;
    for (int i = 0; i < PADDY_HEAT_N; i++) {
        if (mode != PADDY_MODE_IDLE) { /* a print has its own screens */
            h->st[i] = PADDY_HEAT_NONE;
            h->hold[i] = 0;
            continue;
        }
        if (h->st[i] == PADDY_HEAT_COOLED) {
            if (now_ms >= h->until[i]) h->st[i] = PADDY_HEAT_NONE;
            else continue;
        }
        if (rnd(tgt[i]) != h->seen_target[i]) { /* a new target re-arms everything: the line, the message and the tone */
            h->seen_target[i] = rnd(tgt[i]);
            h->hold[i] = 0;
            h->toned_target[i] = 0;
            if (h->st[i] == PADDY_HEAT_WARMING || h->st[i] == PADDY_HEAT_READY) h->st[i] = PADDY_HEAT_NONE;
        }
        if (tgt[i] <= 0) { /* switched off: warming stops, a hot heater keeps its hot chip until it is cool */
            if (h->st[i] == PADDY_HEAT_WARMING || h->st[i] == PADDY_HEAT_READY) h->st[i] = PADDY_HEAT_NONE;
            goto hotcool;
        }
        /* there is when the number on screen, rounded, has reached the target: 98 of 100 is still heating */
        if (rnd(cur[i]) >= rnd(tgt[i])) h->hold[i]++; else h->hold[i] = 0;
        if (h->st[i] == PADDY_HEAT_READY) {
            if (now_ms >= h->until[i]) h->st[i] = PADDY_HEAT_NONE;
            else continue;
        }
        if (h->st[i] == PADDY_HEAT_WARMING) {
            if (h->hold[i] >= PADDY_HEAT_REPORTS) {
                if (h->toned_target[i] == rnd(tgt[i])) { /* it dipped and came back: the same target does not announce itself twice */
                    h->st[i] = PADDY_HEAT_NONE;
                } else {
                    h->st[i] = PADDY_HEAT_READY;
                    h->until[i] = now_ms + PADDY_HEAT_READY_MS;
                    h->shown_target[i] = rnd(tgt[i]);
                    h->toned_target[i] = rnd(tgt[i]);
                    newly = true;
                }
            }
            continue;
        }
        if (cur[i] < tgt[i] - PADDY_HEAT_START) { h->st[i] = PADDY_HEAT_WARMING; continue; }
    hotcool:
        if (h->st[i] == PADDY_HEAT_NONE && cur[i] > PADDY_HEAT_HOT_C) h->st[i] = PADDY_HEAT_HOT;
        else if (h->st[i] == PADDY_HEAT_HOT && cur[i] < PADDY_HEAT_COOL_C) {
            h->st[i] = PADDY_HEAT_COOLED;
            h->until[i] = now_ms + PADDY_HEAT_READY_MS;
        }
    }
    /* the tone plays once, when the last heater that was heating has got there */
    bool still = h->st[PADDY_HEAT_BED] == PADDY_HEAT_WARMING || h->st[PADDY_HEAT_NOZZLE] == PADDY_HEAT_WARMING;
    return newly && !still;
}

paddy_heat_state_t paddy_heat_state(const paddy_heat_t *h, int which) { return h->st[which]; }

void paddy_heat_text(const paddy_heat_t *h, int which, double now, double target, int units, char *out, size_t n) {
    out[0] = 0;
    const char *name = which == PADDY_HEAT_BED ? "bed" : "nozzle";
    char a[16], b[16];
    if (h->st[which] == PADDY_HEAT_WARMING) {
        paddy_temp_text(a, sizeof a, now, units);
        paddy_temp_text(b, sizeof b, target, units);
        snprintf(out, n, "Heating the %s %s of %s", name, a, b);
    } else if (h->st[which] == PADDY_HEAT_READY) {
        paddy_temp_text(b, sizeof b, h->shown_target[which], units);
        snprintf(out, n, "%s ready, %s", which == PADDY_HEAT_BED ? "Bed" : "Nozzle", b);
    } else if (h->st[which] == PADDY_HEAT_HOT) {
        paddy_temp_text(a, sizeof a, now, units);
        snprintf(out, n, "%s hot, %s", which == PADDY_HEAT_BED ? "Bed" : "Nozzle", a);
    } else if (h->st[which] == PADDY_HEAT_COOLED) {
        snprintf(out, n, "%s cool", which == PADDY_HEAT_BED ? "Bed" : "Nozzle");
    }
}

int paddy_heat_pct(double now, double target) {
    if (target <= 0) return 0;
    int p = rnd(now * 100.0 / target);
    return p < 0 ? 0 : p > 100 ? 100 : p;
}

/* ---------- the alert prompt ---------- */

void paddy_al_init(paddy_al_t *a) {
    memset(a, 0, sizeof *a);
    a->person = -1;
}

bool paddy_al_should_open(const paddy_al_t *a, const paddy_state_t *st, int64_t now_unix) {
    if (a->step != PADDY_AL_CLOSED || !st->ask_alerts || st->print_id <= 0 || now_unix <= 0) return false;
    if (st->print_id == a->asked_print) return false;
    return now_unix - st->print_id < PADDY_AL_ASK_WINDOW_S;
}

static void al_clear_form(paddy_al_t *a) {
    a->pin[0] = 0;
    a->pin_len = 0;
    a->err[0] = 0;
    a->always = a->milestones = a->later = false;
    a->pending = PADDY_AL_OP_NONE;
}

void paddy_al_open(paddy_al_t *a, const paddy_state_t *st) {
    int64_t keep = a->asked_print;
    paddy_al_init(a);
    a->asked_print = st && st->print_id > 0 ? st->print_id : keep;
    a->step = PADDY_AL_ASK;
}

bool paddy_al_should_close(const paddy_al_t *a, const paddy_state_t *st) {
    return (a->step == PADDY_AL_ASK || a->step == PADDY_AL_PICK) && !st->ask_alerts;
}

paddy_al_op_t paddy_al_yes(paddy_al_t *a) {
    al_clear_form(a);
    a->step = PADDY_AL_PICK;
    return PADDY_AL_OP_PEOPLE;
}

void paddy_al_people_loaded(paddy_al_t *a, int count) {
    if (a->step == PADDY_AL_PICK && count == 0) {
        al_clear_form(a);
        a->name[0] = 0;
        a->step = PADDY_AL_NAME;
    }
}

paddy_al_op_t paddy_al_no(paddy_al_t *a) {
    al_clear_form(a);
    a->step = PADDY_AL_CLOSED;
    return PADDY_AL_OP_DISMISS;
}

void paddy_al_choose(paddy_al_t *a, int idx, const char *name, const char *id) {
    al_clear_form(a);
    a->person = idx;
    snprintf(a->who, sizeof a->who, "%s", name ? name : "");
    snprintf(a->person_id, sizeof a->person_id, "%s", id ? id : "");
    a->step = PADDY_AL_PIN;
}

void paddy_al_someone_new(paddy_al_t *a) {
    al_clear_form(a);
    a->person = -1;
    a->name[0] = 0;
    a->step = PADDY_AL_NAME;
}

void paddy_al_back(paddy_al_t *a) {
    a->err[0] = 0;
    a->pin[0] = 0;
    a->pin_len = 0;
    switch (a->step) {
    case PADDY_AL_PICK: a->step = PADDY_AL_ASK; break;
    case PADDY_AL_PIN: case PADDY_AL_NAME: a->step = PADDY_AL_PICK; break;
    case PADDY_AL_NEWPIN: a->step = PADDY_AL_NAME; break;
    default: break;
    }
}

void paddy_al_digit(paddy_al_t *a, int d) {
    if (d < 0 || d > 9 || a->pin_len >= 8) return;
    a->pin[a->pin_len++] = (char)('0' + d);
    a->pin[a->pin_len] = 0;
    a->err[0] = 0;
}

void paddy_al_delete(paddy_al_t *a) {
    if (a->pin_len > 0) a->pin[--a->pin_len] = 0;
}

bool paddy_al_pin_ok(const paddy_al_t *a) { return a->pin_len >= 4 && a->pin_len <= 8; }

bool paddy_al_name_set(paddy_al_t *a, const char *name) {
    while (*name == ' ') name++;
    size_t l = strlen(name);
    while (l && name[l - 1] == ' ') l--;
    if (l < 1 || l > 24) {
        snprintf(a->err, sizeof a->err, "Enter a name of 1 to 24 characters.");
        return false;
    }
    memcpy(a->name, name, l);
    a->name[l] = 0;
    a->pin[0] = 0;
    a->pin_len = 0;
    a->err[0] = 0;
    a->step = PADDY_AL_NEWPIN;
    return true;
}

paddy_al_op_t paddy_al_go(paddy_al_t *a) {
    if (a->pending != PADDY_AL_OP_NONE) return PADDY_AL_OP_NONE;
    if (a->step == PADDY_AL_PIN && paddy_al_pin_ok(a)) a->pending = PADDY_AL_OP_SUBSCRIBE;
    else if (a->step == PADDY_AL_NEWPIN && paddy_al_pin_ok(a)) a->pending = PADDY_AL_OP_CREATE;
    else if (a->step == PADDY_AL_METHOD) a->pending = PADDY_AL_OP_METHOD;
    a->err[0] = 0;
    return a->pending;
}

void paddy_al_body(const paddy_al_t *a, char *out, size_t n) {
    switch (a->pending) {
    case PADDY_AL_OP_SUBSCRIBE: paddy_body_subscribe(out, n, a->person_id, a->pin, a->always, a->milestones); break;
    case PADDY_AL_OP_CREATE: paddy_body_create(out, n, a->name, a->pin, a->later ? "" : "ntfy"); break;
    case PADDY_AL_OP_METHOD: paddy_body_method(out, n, a->person_id, a->pin, "ntfy"); break;
    default: snprintf(out, n, "{}"); break;
    }
}

const char *paddy_al_status_text(int st, const char *body, char *out, size_t n) {
    char t[120];
    paddy_trim_text(body ? body : "", t, sizeof t);
    if (st < 0) snprintf(out, n, "Can't reach Paddy. Check the server is running.");
    else if (st == 403) snprintf(out, n, "That PIN is not right."); /* 403 is a wrong person PIN, not a lost sign-in */
    else if (st == 429) snprintf(out, n, "%s", t[0] ? t : "Too many wrong PINs. Wait a minute and try again.");
    else if (t[0]) snprintf(out, n, "%s", t);
    else snprintf(out, n, "Something went wrong. Try again.");
    return out;
}

static void al_topic(paddy_al_t *a, const char *type, const char *target) {
    a->topic[0] = a->topic_host[0] = 0;
    if (type && !strcmp(type, "ntfy") && target && target[0]) paddy_ntfy_split(target, a->topic_host, sizeof a->topic_host, a->topic, sizeof a->topic);
}

paddy_al_op_t paddy_al_result(paddy_al_t *a, int st, const char *body, size_t len, char *toast, size_t toast_n) {
    paddy_al_op_t op = a->pending;
    a->pending = PADDY_AL_OP_NONE;
    if (toast_n) toast[0] = 0;
    if (op == PADDY_AL_OP_NONE) return PADDY_AL_OP_NONE;
    if (st != 200) {
        if (op == PADDY_AL_OP_SUBSCRIBE && a->step == PADDY_AL_MADE) return PADDY_AL_OP_NONE; /* the follow-up after create */
        paddy_al_status_text(st, body, a->err, sizeof a->err);
        if (op == PADDY_AL_OP_SUBSCRIBE || op == PADDY_AL_OP_METHOD) {
            a->pin[0] = 0;
            a->pin_len = 0;
        } else if (op == PADDY_AL_OP_CREATE) {
            if (strstr(a->err, "name")) a->step = PADDY_AL_NAME;
            a->pin[0] = 0;
            a->pin_len = 0;
        }
        return PADDY_AL_OP_NONE;
    }
    if (op == PADDY_AL_OP_SUBSCRIBE) {
        if (a->step == PADDY_AL_MADE) return PADDY_AL_OP_NONE;
        paddy_person_t p;
        if (paddy_person_parse(body, len, &p) && p.methods == 0) {
            a->step = PADDY_AL_METHOD;
        } else {
            a->step = PADDY_AL_CLOSED;
            snprintf(toast, toast_n, "You'll get alerts about this print.");
        }
    } else if (op == PADDY_AL_OP_CREATE) {
        paddy_created_t c;
        if (!paddy_created_parse(body, len, &c)) {
            snprintf(a->err, sizeof a->err, "Something went wrong. Try again.");
            return PADDY_AL_OP_NONE;
        }
        snprintf(a->person_id, sizeof a->person_id, "%s", c.person.id);
        snprintf(a->who, sizeof a->who, "%s", c.person.name);
        al_topic(a, c.has_method ? c.type : NULL, c.target);
        a->step = PADDY_AL_MADE;
        a->always = a->milestones = false;
        a->pending = PADDY_AL_OP_SUBSCRIBE; /* a person made for this print is signed up for it */
        return PADDY_AL_OP_SUBSCRIBE;
    } else if (op == PADDY_AL_OP_METHOD) {
        paddy_created_t c;
        memset(&c, 0, sizeof c);
        js_t j = {body, body + len, 0};
        js_object(&j, person_obj, &c);
        al_topic(a, c.has_method ? c.type : NULL, c.target);
        a->step = PADDY_AL_MADE;
    }
    return PADDY_AL_OP_NONE;
}

/* ---------- photos ---------- */

static bool snap_key(const char *k, js_t *j, void *ctx) {
    paddy_snap_t *s = ctx;
    if (!strcmp(k, "name")) return js_string(j, s->name, sizeof s->name);
    if (!strcmp(k, "label")) return js_string(j, s->label, sizeof s->label);
    if (!strcmp(k, "job")) return js_string(j, s->job, sizeof s->job);
    if (!strcmp(k, "when")) return js_string(j, s->when, sizeof s->when);
    return false;
}

typedef struct { paddy_snap_t *out; int max, n; } snap_ctx_t;

static bool snap_item(js_t *j, int i, void *ctx) {
    snap_ctx_t *a = ctx;
    paddy_snap_t s;
    memset(&s, 0, sizeof s);
    if (!js_object(j, snap_key, &s)) return false;
    if (i < a->max) { a->out[i] = s; a->n = i + 1; }
    return true;
}

int paddy_snaps_parse(const char *json, size_t len, paddy_snap_t *out, int max) {
    snap_ctx_t a = {out, max, 0};
    js_t j = {json, json + len, 0};
    if (!js_array(&j, snap_item, &a)) return -1;
    return a.n;
}

int64_t paddy_snap_unix(const char *when, int tz_min) {
    int y, mo, d, h, mi, se, used = 0;
    if (sscanf(when, "%4d%2d%2d-%2d%2d%2d%n", &y, &mo, &d, &h, &mi, &se, &used) != 6 || used != 15) return 0;
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || se > 60) return 0;
    return days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + se - (int64_t)tz_min * 60;
}

void paddy_snap_title(const paddy_snap_t *s, char *out, size_t n) {
    char job[sizeof s->job];
    size_t o = 0;
    for (const char *p = s->job; *p && o + 1 < sizeof job; p++) job[o++] = *p == '-' ? ' ' : *p;
    job[o] = 0;
    const char *word = !strcmp(s->label, "done") ? "finished" : !strcmp(s->label, "failed") ? "failed"
                       : !strcmp(s->label, "runout") ? "ran out of filament" : s->label;
    snprintf(out, n, "%s %s", job[0] ? job : "Print", word);
}

void paddy_snap_path(const char *name, char *out, size_t n) {
    char enc[160];
    size_t o = 0;
    for (const char *p = name; *p && o + 4 < sizeof enc; p++) {
        unsigned char ch = (unsigned char)*p;
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '_' || ch == '-') enc[o++] = (char)ch;
        else o += (size_t)snprintf(enc + o, 4, "%%%02X", ch);
    }
    enc[o] = 0;
    snprintf(out, n, "/api/snapshots/get?name=%s", enc);
}

/* ======================================================================================================
 * Planned features, built (see paddy_core.h)
 * ====================================================================================================== */

/* ---------- routes ---------- */

static const struct { int what; const char *method, *path; } API_ROUTES[] = {
    {PADDY_API_SERVER, "GET", "/api/server"},
    {PADDY_API_COSTS_GET, "GET", "/api/settings"},
    {PADDY_API_COSTS_SET, "POST", "/api/settings"},
    {PADDY_API_QUEUE, "GET", "/api/queue"},
    {PADDY_API_QADD, "POST", "/api/queue/add"},
    {PADDY_API_QREMOVE, "POST", "/api/queue/remove"},
    {PADDY_API_QSTART, "POST", "/api/queue/start"},
    {PADDY_API_QDISMISS, "POST", "/api/queue/dismiss"},
    {PADDY_API_LIBRARY, "GET", "/api/library"},
    {PADDY_API_LIBDELETE, "POST", "/api/library/delete"},
    {PADDY_API_PFILES, "GET", "/api/printer-files"},
    {PADDY_API_CHECK, "POST", "/api/print/check"},
    {PADDY_API_START, "POST", "/api/print/start"},
    {PADDY_API_PSTART, "POST", "/api/print/start"},
    {PADDY_API_OBJECTS, "GET", "/api/print/objects"},
    {PADDY_API_PRINTINFO, "GET", "/api/print/info"},
    {PADDY_API_HEALTH, "GET", "/api/health"},
    {PADDY_API_ALTEST, "POST", "/api/alerts/test-shared"},
    {PADDY_API_SKIP, "POST", "/api/print/skip"},
    {PADDY_API_TLIST, "GET", "/api/timelapse"},
    {PADDY_API_TDELETE, "POST", "/api/timelapse/delete"},
    {PADDY_API_TVLIST, "GET", "/api/timelapse/videos"},
    {PADDY_API_TVSYNC, "POST", "/api/timelapse/sync"},
    {PADDY_API_TVDEL, "POST", "/api/timelapse/video/delete"},
    {PADDY_API_PENDING, "GET", "/api/pair/pending"},
    {PADDY_API_APPROVE, "POST", "/api/pair/approve"},
    {PADDY_API_DENY, "POST", "/api/pair/deny"},
    {PADDY_API_DEVICES, "GET", "/api/devices"},
    {PADDY_API_ROLE, "POST", "/api/devices/role"},
    {PADDY_API_DEVDEL, "DELETE", "/api/devices"},
    {PADDY_API_PTEST, "POST", "/api/people/test"},
    {PADDY_API_PREMOVE, "POST", "/api/people/remove"},
    {PADDY_API_SITES, "GET", "/api/sites"},
    {PADDY_API_PRINTERS, "GET", "/api/printers"},
};

bool paddy_api_route(int what, const char *arg, const char **method, char *path, size_t path_n) {
    for (size_t i = 0; i < sizeof API_ROUTES / sizeof API_ROUTES[0]; i++) {
        if (API_ROUTES[i].what != what) continue;
        *method = API_ROUTES[i].method;
        if (what == PADDY_API_DEVDEL) { /* DELETE /api/devices?id=<id> */
            char enc[120];
            size_t o = 0;
            for (const char *c = arg ? arg : ""; *c && o + 4 < sizeof enc; c++) {
                unsigned char ch = (unsigned char)*c;
                if ((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '-' || ch == '_' || ch == '.') enc[o++] = (char)ch;
                else o += (size_t)snprintf(enc + o, 4, "%%%02X", ch);
            }
            enc[o] = 0;
            snprintf(path, path_n, "%s?id=%s", API_ROUTES[i].path, enc);
        } else {
            snprintf(path, path_n, "%s", API_ROUTES[i].path);
        }
        return true;
    }
    return false;
}

/* ---------- server ---------- */

static bool server_key(const char *k, js_t *j, void *ctx) {
    paddy_server_t *s = ctx;
    if (!strcmp(k, "version")) return js_string(j, s->version, sizeof s->version);
    if (!strcmp(k, "uptime")) return js_int(j, &s->uptime);
    if (!strcmp(k, "https")) return js_bool(j, &s->https);
    if (!strcmp(k, "devices")) return js_int(j, &s->devices);
    if (!strcmp(k, "urls")) {
        ws(j);
        if (j->p >= j->end || *j->p != '[') return false;
        j->p++;
        ws(j);
        if (j->p < j->end && *j->p == '"') {
            if (!js_string(j, s->url, sizeof s->url)) return false;
            ws(j);
        }
        while (j->p < j->end && *j->p != ']') { /* the rest of the addresses are not shown */
            if (!js_skip(j)) return false;
            ws(j);
            if (j->p < j->end && *j->p == ',') { j->p++; ws(j); }
        }
        if (j->p >= j->end) return false;
        j->p++;
        return true;
    }
    return false;
}

bool paddy_server_parse(const char *json, size_t len, paddy_server_t *out) {
    paddy_server_t s;
    memset(&s, 0, sizeof s);
    js_t j = {json, json + len, 0};
    if (!js_object(&j, server_key, &s)) return false;
    s.loaded = true;
    if (!strncmp(s.url, "http://", 7)) memmove(s.url, s.url + 7, strlen(s.url + 7) + 1);
    else if (!strncmp(s.url, "https://", 8)) memmove(s.url, s.url + 8, strlen(s.url + 8) + 1);
    *out = s;
    return true;
}

void paddy_uptime_text(char *out, size_t n, int seconds) {
    int m = seconds / 60;
    if (m < 60) snprintf(out, n, "%d min", m);
    else if (m < 1440) snprintf(out, n, "%d h %d min", m / 60, m % 60);
    else snprintf(out, n, "%d days", m / 1440);
}

/* ---------- costs ---------- */

static bool costs_key(const char *k, js_t *j, void *ctx) {
    paddy_costs_t *c = ctx;
    if (!strcmp(k, "pricePerKg")) { ws(j); return js_number(j, &c->price_kg); }
    if (!strcmp(k, "kwhPrice")) { ws(j); return js_number(j, &c->kwh); }
    if (!strcmp(k, "watts")) { ws(j); return js_number(j, &c->watts); }
    if (!strcmp(k, "currency")) return js_string(j, c->currency, sizeof c->currency);
    if (!strcmp(k, "timelapse")) return js_bool(j, &c->timelapse);
    if (!strcmp(k, "lightOff")) return js_bool(j, &c->light_off);
    if (!strcmp(k, "lightOffMin")) return js_int(j, &c->light_min);
    return false;
}

bool paddy_costs_parse(const char *json, size_t len, paddy_costs_t *out) {
    paddy_costs_t c;
    memset(&c, 0, sizeof c);
    snprintf(c.currency, sizeof c.currency, "$");
    c.light_off = true; c.light_min = 5; /* an older server does not say: its default */
    js_t j = {json, json + len, 0};
    if (!js_object(&j, costs_key, &c)) return false;
    c.loaded = true;
    if (c.price_kg < 0) c.price_kg = 0;
    if (c.kwh < 0) c.kwh = 0;
    if (c.watts < 0) c.watts = 0;
    *out = c;
    return true;
}

void paddy_body_costs(char *out, size_t n, const paddy_costs_t *c) {
    char cur[24];
    esc2(c->currency, cur, sizeof cur);
    snprintf(out, n, "{\"pricePerKg\":%.2f,\"kwhPrice\":%.2f,\"watts\":%.0f,\"currency\":\"%s\",\"timelapse\":%s,\"lightOff\":%s,\"lightOffMin\":%d}", c->price_kg, c->kwh,
             c->watts, cur, c->timelapse ? "true" : "false", c->light_off ? "true" : "false", c->light_min);
}

void paddy_costs_step(paddy_costs_t *c, int field, int dir) {
    double *v = field == 0 ? &c->price_kg : field == 1 ? &c->kwh : &c->watts;
    double step = field == 0 ? 1.0 : field == 1 ? 0.01 : 10.0;
    *v += dir * step;
    if (*v < 0.0001) *v = 0;
    *v = (double)(long)(*v * 100.0 + 0.5) / 100.0;
    if (field == 0 && *v > 10000) *v = 10000;
    if (field == 1 && *v > 100) *v = 100;
    if (field == 2 && *v > 5000) *v = 5000;
}

void paddy_money_text(char *out, size_t n, const char *currency, double v) {
    if (v <= 0) snprintf(out, n, "Off");
    else snprintf(out, n, "%s%.2f", currency && currency[0] ? currency : "$", v);
}

/* ---------- names ---------- */

void paddy_title_text(const char *file, char *out, size_t n) {
    snprintf(out, n, "%s", file ? file : "");
    size_t l = strlen(out);
    static const char *ext[] = {".gcode.3mf", ".3mf", ".GCODE.3MF", ".3MF"};
    for (int i = 0; i < 4; i++) {
        size_t e = strlen(ext[i]);
        if (l >= e && !strcmp(out + l - e, ext[i])) { out[l - e] = 0; return; }
    }
}

#include "paddy_jobnames.h" /* made from help/jobnames.txt by tools/genjobnames.py */
/* Does the pattern (words, a trailing * for a word start) appear, word for word, in the name? */
static const char *job_plain_name(const char *name) {
    char nw[160];
    char *wd[24];
    int nn = 0;
    size_t k = 0;
    for (const char *c = name; *c && k + 1 < sizeof nw; c++) nw[k++] = (char)((*c >= 'A' && *c <= 'Z') ? *c + 32 : ((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || (unsigned char)*c >= 128) ? *c : ' ');
    nw[k] = 0;
    for (char *c = nw; *c;) {
        while (*c == ' ') *c++ = 0;
        if (!*c) break;
        if (nn < 24) wd[nn++] = c;
        while (*c && *c != ' ') c++;
    }
    for (size_t e = 0; e < sizeof JOBNAMES / sizeof JOBNAMES[0]; e++) {
        char pb[80], *pw[12];
        int pn = 0;
        snprintf(pb, sizeof pb, "%s", JOBNAMES[e].pat);
        size_t pl = strlen(pb);
        bool pre = pl > 0 && pb[pl - 1] == '*';
        if (pre) pb[pl - 1] = 0;
        for (char *c = pb; *c;) {
            while (*c == ' ') *c++ = 0;
            if (!*c) break;
            if (pn < 12) pw[pn++] = c;
            while (*c && *c != ' ') c++;
        }
        for (int i = 0; i + pn <= nn; i++) {
            bool ok = true;
            for (int q = 0; q < pn && ok; q++)
                ok = (q == pn - 1 && pre) ? !strncmp(wd[i + q], pw[q], strlen(pw[q])) : !strcmp(wd[i + q], pw[q]);
            if (ok) return JOBNAMES[e].name;
        }
    }
    return NULL;
}

/* The name a person should see for a print: the 3MF's own title when it has one; else the file name without .gcode/.3mf and a plate suffix,
 * underscores and dashes as spaces, and a lower-case name capitalized. The printer's own jobs get plain names. Same rule in web/app.js
 * (printName); tab5/tests/names.txt holds the examples both are tested with. */
void paddy_print_name(const char *raw0, const char *title, char *out, size_t n) {
    char rawb[160];
    paddy_html_text(raw0, rawb, sizeof rawb);
    const char *raw = rawb;
    char b[160];
    size_t k = 0;
    if (n == 0) return;
    if (!raw) raw = "";
    snprintf(b, sizeof b, "%s", raw);
    for (int again = 1; again;) { /* .gcode.3mf, .3mf, .gcode, in any case, any number of times */
        again = 0;
        size_t l = strlen(b);
        static const char *ext[] = {".gcode", ".3mf"};
        for (int i = 0; i < 2; i++) {
            size_t e = strlen(ext[i]);
            if (l >= e && !strcasecmp(b + l - e, ext[i])) { b[l - e] = 0; again = 1; break; }
        }
    }
    for (char *c = b; *c; c++) if (*c == '_' || *c == '-') *c = ' ';
    char w[160];
    bool sp = true;
    for (const char *c = b; *c; c++) { /* one space between words, none at the ends */
        if (*c == ' ') { if (!sp && k + 1 < sizeof w) w[k++] = ' '; sp = true; }
        else if (k + 1 < sizeof w) { w[k++] = *c; sp = false; }
    }
    while (k > 0 && w[k - 1] == ' ') k--;
    w[k] = 0;
    {   /* a plate suffix: "plate 1" at the end */
        size_t l = strlen(w);
        size_t d = l;
        while (d > 0 && w[d - 1] >= '0' && w[d - 1] <= '9') d--;
        if (d < l && d >= 6 && !strncasecmp(w + d - 6, "plate ", 6) && (d == 6 || w[d - 7] == ' ')) {
            l = d - 6;
            while (l > 0 && w[l - 1] == ' ') l--;
            if (l > 0) w[l] = 0;
        }
    }
    {   /* the printer's own jobs: the shared table (help/jobnames.txt) */
        const char *pn = job_plain_name(w);
        if (pn) { snprintf(out, n, "%s", pn); return; }
    }
    if (title && title[0]) { snprintf(out, n, "%s", title); return; }
    if (!w[0]) { snprintf(out, n, "Print"); return; }
    bool lower = true;
    for (const char *c = w; *c; c++) if (*c >= 'A' && *c <= 'Z') lower = false;
    if (lower && w[0] >= 'a' && w[0] <= 'z') w[0] = (char)(w[0] - 32);
    snprintf(out, n, "%s", w);
}

static void dur_text(char *out, size_t n, int seconds) {
    int m = (seconds + 30) / 60;
    if (m < 60) snprintf(out, n, "%d min", m);
    else snprintf(out, n, "%d h %02d m", m / 60, m % 60);
}

/* ---------- queue ---------- */

static bool qreq_key(const char *k, js_t *j, void *ctx) {
    char *name = ctx;
    if (!strcmp(k, "name")) return js_string(j, name, 64);
    return false;
}

static bool qitem_key(const char *k, js_t *j, void *ctx) {
    paddy_qitem_t *q = ctx;
    if (!strcmp(k, "id")) return js_string(j, q->id, sizeof q->id);
    if (!strcmp(k, "addedBy")) return js_string(j, q->by, sizeof q->by);
    if (!strcmp(k, "req")) return js_object(j, qreq_key, q->name);
    if (!strcmp(k, "startAt")) { double d; ws(j); if (!js_number(j, &d)) return false; q->start_at = (int64_t)d; return true; }
    return false;
}

static bool qitem(js_t *j, int i, void *ctx) {
    paddy_queue_t *q = ctx;
    paddy_qitem_t it;
    memset(&it, 0, sizeof it);
    if (!js_object(j, qitem_key, &it)) return false;
    q->total = i + 1;
    if (i < PADDY_QUEUE_MAX) { q->items[i] = it; q->count = i + 1; }
    return true;
}

static bool queue_key(const char *k, js_t *j, void *ctx) {
    paddy_queue_t *q = ctx;
    if (!strcmp(k, "awaitingClear")) return js_bool(j, &q->awaiting_clear);
    if (!strcmp(k, "printerFree")) return js_bool(j, &q->printer_free);
    if (!strcmp(k, "items")) return js_array(j, qitem, q);
    return false;
}

bool paddy_queue_parse(const char *json, size_t len, paddy_queue_t *out) {
    static paddy_queue_t q;
    memset(&q, 0, sizeof q);
    q.printer_free = true; /* an older server does not say; the mode decides then */
    js_t j = {json, json + len, 0};
    if (!js_object(&j, queue_key, &q)) return false;
    q.loaded = true;
    *out = q;
    return true;
}

void paddy_body_id(char *out, size_t n, const char *id) {
    char i[64];
    esc2(id, i, sizeof i);
    snprintf(out, n, "{\"id\":\"%s\"}", i);
}

void paddy_body_qstart(char *out, size_t n, const char *id, bool force) {
    char i[64];
    esc2(id, i, sizeof i);
    snprintf(out, n, "{\"id\":\"%s\",\"force\":%s}", i, force ? "true" : "false");
}

bool paddy_plate_question_holds(const paddy_queue_t *q, bool view_only, paddy_mode_t mode, bool online) {
    if (!q || !q->loaded || !q->awaiting_clear || q->count < 1 || view_only || !online || !q->printer_free) return false;
    return mode == PADDY_MODE_IDLE || mode == PADDY_MODE_DONE || mode == PADDY_MODE_FAILED;
}

bool paddy_plate_question(const paddy_queue_t *q, bool dismissed, bool view_only, paddy_mode_t mode, bool online) {
    return !dismissed && paddy_plate_question_holds(q, view_only, mode, online);
}

int paddy_queue_next(const paddy_queue_t *q) {
    if (!q || q->count < 1) return -1;
    for (int i = 0; i < q->count; i++)
        if (!q->items[i].start_at) return i;
    return 0;
}

/* ---------- library ---------- */

static bool fil_key(const char *k, js_t *j, void *ctx) {
    paddy_fil_t *f = ctx;
    if (!strcmp(k, "id")) return js_int(j, &f->id);
    if (!strcmp(k, "type")) return js_string(j, f->type, sizeof f->type);
    if (!strcmp(k, "color")) return js_string(j, f->color, sizeof f->color);
    if (!strcmp(k, "usedG")) { ws(j); return js_number(j, &f->used_g); }
    return false;
}

static bool fil_item(js_t *j, int i, void *ctx) {
    paddy_plate_t *p = ctx;
    paddy_fil_t f;
    memset(&f, 0, sizeof f);
    if (!js_object(j, fil_key, &f)) return false;
    if (i < PADDY_FIL_MAX) { p->fil[i] = f; p->fil_count = i + 1; }
    return true;
}

static bool plate_key(const char *k, js_t *j, void *ctx) {
    paddy_plate_t *p = ctx;
    if (!strcmp(k, "index")) return js_int(j, &p->index);
    if (!strcmp(k, "seconds")) return js_int(j, &p->seconds);
    if (!strcmp(k, "grams")) { ws(j); return js_number(j, &p->grams); }
    if (!strcmp(k, "hasGcode")) return js_bool(j, &p->has_gcode);
    if (!strcmp(k, "filaments")) return js_array(j, fil_item, p);
    return false;
}

static bool plate_item(js_t *j, int i, void *ctx) {
    paddy_file_t *f = ctx;
    paddy_plate_t p;
    memset(&p, 0, sizeof p);
    if (!js_object(j, plate_key, &p)) return false;
    if (i < PADDY_PLATES_MAX) { f->plates[i] = p; f->plate_count = i + 1; }
    return true;
}

static bool file_key(const char *k, js_t *j, void *ctx) {
    paddy_file_t *f = ctx;
    if (!strcmp(k, "name")) return js_string(j, f->name, sizeof f->name);
    if (!strcmp(k, "error")) return js_string(j, f->error, sizeof f->error);
    if (!strcmp(k, "plates")) {
        ws(j);
        if (j->p + 4 <= j->end && !strncmp(j->p, "null", 4)) { j->p += 4; return true; }
        return js_array(j, plate_item, f);
    }
    return false;
}

static bool file_item(js_t *j, int i, void *ctx) {
    paddy_library_t *l = ctx;
    paddy_file_t f;
    memset(&f, 0, sizeof f);
    if (!js_object(j, file_key, &f)) return false;
    l->total = i + 1;
    if (i < PADDY_LIB_MAX) { l->files[i] = f; l->count = i + 1; }
    return true;
}

bool paddy_library_parse(const char *json, size_t len, paddy_library_t *out) {
    static paddy_library_t l;
    memset(&l, 0, sizeof l);
    js_t j = {json, json + len, 0};
    if (!js_array(&j, file_item, &l)) return false;
    l.loaded = true;
    *out = l;
    return true;
}

typedef struct { paddy_pfile_t *out; int max, n; } pf_ctx_t;
static bool pf_key(const char *k, js_t *j, void *ctx) {
    paddy_pfile_t *f = ctx;
    if (!strcmp(k, "name")) return js_string(j, f->name, sizeof f->name);
    if (!strcmp(k, "path")) return js_string(j, f->path, sizeof f->path);
    if (!strcmp(k, "size")) { double d; ws(j); if (!js_number(j, &d)) return false; f->size = (int64_t)d; return true; }
    return false;
}
static bool pf_item(js_t *j, int i, void *ctx) {
    pf_ctx_t *a = ctx;
    paddy_pfile_t f;
    memset(&f, 0, sizeof f);
    if (!js_object(j, pf_key, &f)) return false;
    if (i < a->max) { a->out[i] = f; a->n = i + 1; }
    return true;
}
int paddy_pfiles_parse(const char *json, size_t len, paddy_pfile_t *out, int max) {
    pf_ctx_t a = {out, max, 0};
    js_t j = {json, json + len, 0};
    if (!js_array(&j, pf_item, &a)) return -1;
    return a.n;
}

typedef struct { paddy_site_t *out; int max, n; } site_ctx_t;
static bool site_key(const char *k, js_t *j, void *ctx) {
    paddy_site_t *s = ctx;
    if (!strcmp(k, "name")) return js_string(j, s->name, sizeof s->name);
    if (!strcmp(k, "url")) return js_string(j, s->url, sizeof s->url);
    if (!strcmp(k, "note")) return js_string(j, s->note, sizeof s->note);
    return false;
}
static bool site_item(js_t *j, int i, void *ctx) {
    site_ctx_t *a = ctx;
    paddy_site_t s;
    memset(&s, 0, sizeof s);
    if (!js_object(j, site_key, &s)) return false;
    if (i < a->max && s.name[0] && s.url[0]) a->out[a->n++] = s;
    return true;
}
static bool sites_key(const char *k, js_t *j, void *ctx) {
    if (strcmp(k, "sites")) return false;
    return js_array(j, site_item, ctx);
}
static bool printer_key(const char *k, js_t *j, void *ctx) {
    paddy_printer_t *p = ctx;
    if (!strcmp(k, "id")) return js_string(j, p->id, sizeof p->id);
    if (!strcmp(k, "name")) return js_string(j, p->name, sizeof p->name);
    if (!strcmp(k, "model")) return js_string(j, p->model, sizeof p->model);
    if (!strcmp(k, "serialTail")) return js_string(j, p->tail, sizeof p->tail);
    if (!strcmp(k, "ip")) return js_string(j, p->ip, sizeof p->ip);
    if (!strcmp(k, "firmware")) return js_string(j, p->firmware, sizeof p->firmware);
    if (!strcmp(k, "online")) return js_bool(j, &p->online);
    if (!strcmp(k, "current")) return js_bool(j, &p->current);
    return false;
}
static bool printer_item(js_t *j, int i, void *ctx) {
    paddy_printers_t *a = ctx;
    paddy_printer_t p;
    memset(&p, 0, sizeof p);
    if (!js_object(j, printer_key, &p)) return false;
    if (i < PADDY_PRINTERS_MAX && p.id[0]) a->items[a->count++] = p;
    return true;
}
static bool printers_key(const char *k, js_t *j, void *ctx) {
    if (strcmp(k, "printers")) return false;
    return js_array(j, printer_item, ctx);
}
void paddy_body_presence(char *out, size_t n, bool on, int level) {
    snprintf(out, n, "{\"presence\":%s,\"presenceLevel\":%d}", on ? "true" : "false", level >= 1 && level <= 3 ? level : 2);
}

void paddy_body_ambient(char *out, size_t n, bool auto_bright, int dark_from, int dark_to) {
    snprintf(out, n, "{\"autoBright\":%s,\"darkFrom\":%d,\"darkTo\":%d}", auto_bright ? "true" : "false", dark_from >= 0 && dark_from <= 23 ? dark_from : 19,
             dark_to >= 0 && dark_to <= 23 ? dark_to : 7);
}

void paddy_body_zone(char *out, size_t n, const char *zone) {
    char z[64];
    esc2(zone ? zone : "", z, sizeof z);
    snprintf(out, n, "{\"zone\":\"%s\"}", z);
}

int paddy_tray_grams(const paddy_tray_t *t) {
    if (t->weight <= 0 || t->remain < 0 || t->remain > 100) return -1;
    return (t->weight * t->remain + 50) / 100;
}

bool paddy_printers_parse(const char *json, size_t len, paddy_printers_t *out) {
    paddy_printers_t a;
    memset(&a, 0, sizeof a);
    js_t j = {json, json + len, 0};
    if (!js_object(&j, printers_key, &a)) return false;
    a.loaded = true;
    *out = a;
    return true;
}

int paddy_sites_parse(const char *json, size_t len, paddy_site_t *out, int max) {
    site_ctx_t a = {out, max, 0};
    js_t j = {json, json + len, 0};
    if (!js_object(&j, sites_key, &a)) return -1;
    return a.n;
}

void paddy_file_line(const paddy_file_t *f, double ratio, int samples, char *out, size_t n) {
    out[0] = 0;
    if (f->error[0] || f->plate_count < 1) { snprintf(out, n, "Not sliced"); return; }
    const paddy_plate_t *p = &f->plates[0];
    int secs = samples >= 5 && p->seconds >= 1200 ? rnd(p->seconds * ratio) : p->seconds;
    char d[24];
    dur_text(d, sizeof d, secs);
    if (f->plate_count > 1) snprintf(out, n, "%s | %d g | %d plates", d, rnd(p->grams), f->plate_count);
    else snprintf(out, n, "%s | %d g", d, rnd(p->grams));
}

void paddy_cost_text(const paddy_costs_t *c, const paddy_plate_t *p, double ratio, int samples, char *out, size_t n) {
    out[0] = 0;
    char a[32] = "", b[32] = "";
    if (c->price_kg > 0 && p->grams > 0) snprintf(a, sizeof a, "%s%.2f filament", c->currency[0] ? c->currency : "$", p->grams * c->price_kg / 1000.0);
    if (c->kwh > 0 && p->seconds > 0) {
        double secs = samples >= 5 && p->seconds >= 1200 ? p->seconds * ratio : p->seconds;
        snprintf(b, sizeof b, "%s%.2f power", c->currency[0] ? c->currency : "$", secs / 3600.0 * c->watts / 1000.0 * c->kwh);
    }
    if (a[0] && b[0]) snprintf(out, n, "%s, %s", a, b);
    else snprintf(out, n, "%s%s", a, b);
}

/* ---------- starting a print ---------- */

static int tray_slot(const paddy_tray_t *t) { return t->unit * 4 + t->slot; }

void paddy_start_automap(paddy_start_t *s, const paddy_library_t *lib, const paddy_state_t *st) {
    memset(s->ams, 0, sizeof s->ams);
    s->use_ams = st->tray_count > 0;
    if (s->file < 0 || s->file >= lib->count) return;
    const paddy_file_t *f = &lib->files[s->file];
    if (s->plate < 0 || s->plate >= f->plate_count) return;
    const paddy_plate_t *p = &f->plates[s->plate];
    bool used[PADDY_MAX_TRAYS] = {false};
    for (int i = 0; i < p->fil_count && i < PADDY_FIL_MAX; i++) {
        int k = -1;
        for (int t = 0; t < st->tray_count && k < 0; t++)
            if (!used[t] && !strcasecmp(st->trays[t].type, p->fil[i].type)) k = t;
        for (int t = 0; t < st->tray_count && k < 0; t++)
            if (!used[t] && st->trays[t].type[0] && strcmp(st->trays[t].type, "Empty")) k = t;
        if (k < 0) k = 0;
        used[k] = true;
        s->ams[i] = st->tray_count ? tray_slot(&st->trays[k]) : 0;
    }
}

void paddy_start_init(paddy_start_t *s, int file, const paddy_library_t *lib, const paddy_state_t *st) {
    memset(s, 0, sizeof *s);
    s->file = file;
    s->level = s->flow = s->vibration = true;
    paddy_start_automap(s, lib, st);
}

static void start_body(char *out, size_t n, const paddy_start_t *s, const paddy_library_t *lib, bool with_force, bool force) {
    char nm[140] = "";
    int plate = 1, colors = 1;
    if (s->file >= 0 && s->file < lib->count) {
        const paddy_file_t *f = &lib->files[s->file];
        esc2(f->name, nm, sizeof nm);
        if (s->plate >= 0 && s->plate < f->plate_count) { plate = f->plates[s->plate].index; colors = f->plates[s->plate].fil_count; }
    }
    char ams[48] = "";
    size_t o = 0;
    if (s->use_ams)
        for (int i = 0; i < colors && i < PADDY_FIL_MAX && o + 8 < sizeof ams; i++) o += (size_t)snprintf(ams + o, sizeof ams - o, "%s%d", i ? "," : "", s->ams[i]);
    snprintf(out, n, "{\"source\":\"library\",\"name\":\"%s\",\"plate\":%d,\"useAms\":%s,\"ams\":[%s],\"options\":{\"bedLeveling\":%s,\"flowCali\":%s,\"vibrationCali\":%s,\"timelapse\":%s}%s%s}", nm, plate,
             s->use_ams ? "true" : "false", ams, s->level ? "true" : "false", s->flow ? "true" : "false", s->vibration ? "true" : "false",
             s->timelapse ? "true" : "false", with_force ? ",\"force\":" : "", with_force ? (force ? "true" : "false") : "");
}

void paddy_body_check(char *out, size_t n, const paddy_start_t *s, const paddy_library_t *lib) { start_body(out, n, s, lib, false, false); }
void paddy_body_start(char *out, size_t n, const paddy_start_t *s, const paddy_library_t *lib, bool force) { start_body(out, n, s, lib, true, force); }

void paddy_body_pstart(char *out, size_t n, const char *path, bool use_ams, int slot) {
    char p[180], ams[16] = "";
    esc2(path, p, sizeof p);
    if (use_ams) snprintf(ams, sizeof ams, "%d", slot);
    snprintf(out, n, "{\"source\":\"printer\",\"name\":\"%s\",\"plate\":1,\"useAms\":%s,\"ams\":[%s],\"options\":{\"bedLeveling\":true,\"flowCali\":true,\"vibrationCali\":true}}", p,
             use_ams ? "true" : "false", ams);
}

static bool strlist_item(js_t *j, int i, void *ctx) {
    struct { char (*dst)[140]; int *count; } *a = ctx;
    char tmp[140];
    if (!js_string(j, tmp, sizeof tmp)) return false;
    if (i < 3) { snprintf(a->dst[i], 140, "%s", tmp); *a->count = i + 1; }
    return true;
}

static bool check_key(const char *k, js_t *j, void *ctx) {
    paddy_check_t *c = ctx;
    if (!strcmp(k, "problems")) { struct { char (*dst)[140]; int *count; } a = {c->problem, &c->problems}; return js_array(j, strlist_item, &a); }
    if (!strcmp(k, "warnings")) { struct { char (*dst)[140]; int *count; } a = {c->warning, &c->warnings}; return js_array(j, strlist_item, &a); }
    return false;
}

bool paddy_check_parse(const char *json, size_t len, paddy_check_t *out) {
    static paddy_check_t c;
    memset(&c, 0, sizeof c);
    js_t j = {json, json + len, 0};
    if (!js_object(&j, check_key, &c)) return false;
    c.ok = c.problems == 0;
    *out = c;
    return true;
}

/* ---------- objects ---------- */

static bool box_item(js_t *j, int i, void *ctx) {
    double *b = ctx, d;
    ws(j);
    if (!js_number(j, &d)) return false;
    if (i < 4) b[i] = d;
    return true;
}

static bool obj_key(const char *k, js_t *j, void *ctx) {
    paddy_obj_t *o = ctx;
    if (!strcmp(k, "id")) return js_int(j, &o->id);
    if (!strcmp(k, "name")) return js_string(j, o->name, sizeof o->name);
    if (!strcmp(k, "skipped")) return js_bool(j, &o->skipped);
    if (!strcmp(k, "bbox")) {
        if (!js_array(j, box_item, o->box)) return false;
        o->has_box = true;
        return true;
    }
    return false;
}

static bool obj_item(js_t *j, int i, void *ctx) {
    paddy_objects_t *a = ctx;
    paddy_obj_t o;
    memset(&o, 0, sizeof o);
    if (!js_object(j, obj_key, &o)) return false;
    if (i < PADDY_OBJ_MAX) { a->objs[i] = o; a->count = i + 1; }
    return true;
}

static bool objects_key(const char *k, js_t *j, void *ctx) {
    paddy_objects_t *a = ctx;
    if (!strcmp(k, "found")) return js_bool(j, &a->found);
    if (!strcmp(k, "name")) return js_string(j, a->name, sizeof a->name);
    if (!strcmp(k, "plate")) return js_int(j, &a->plate);
    if (!strcmp(k, "imageW")) return js_int(j, &a->image_w);
    if (!strcmp(k, "imageH")) return js_int(j, &a->image_h);
    if (!strcmp(k, "objects")) {
        ws(j);
        if (j->p + 4 <= j->end && !strncmp(j->p, "null", 4)) { j->p += 4; return true; }
        return js_array(j, obj_item, a);
    }
    return false;
}

bool paddy_objects_parse(const char *json, size_t len, paddy_objects_t *out) {
    static paddy_objects_t o;
    memset(&o, 0, sizeof o);
    js_t j = {json, json + len, 0};
    if (!js_object(&j, objects_key, &o)) return false;
    o.loaded = true;
    if (o.image_w <= 0) o.image_w = 512;
    if (o.image_h <= 0) o.image_h = 384;
    *out = o;
    return true;
}

void paddy_body_skip(char *out, size_t n, const int *ids, int count) {
    size_t o = (size_t)snprintf(out, n, "{\"ids\":[");
    for (int i = 0; i < count && o + 12 < n; i++) o += (size_t)snprintf(out + o, n - o, "%s%d", i ? "," : "", ids[i]);
    snprintf(out + o, n - o, "]}");
}

bool paddy_skip_would_stop_all(const paddy_objects_t *o, const bool *selected) {
    int left = 0;
    for (int i = 0; i < o->count; i++)
        if (!o->objs[i].skipped && !selected[i]) left++;
    return o->count > 0 && left == 0;
}

/* ---------- timelapse ---------- */

typedef struct { paddy_tl_t *out; int max, n; } tl_ctx_t;
static bool tl_key(const char *k, js_t *j, void *ctx) {
    paddy_tl_t *t = ctx;
    if (!strcmp(k, "id")) return js_string(j, t->id, sizeof t->id);
    if (!strcmp(k, "name")) return js_string(j, t->name, sizeof t->name);
    if (!strcmp(k, "when")) return js_string(j, t->when, sizeof t->when);
    if (!strcmp(k, "frames")) return js_int(j, &t->frames);
    if (!strcmp(k, "live")) return js_bool(j, &t->live);
    return false;
}
static bool tl_item(js_t *j, int i, void *ctx) {
    tl_ctx_t *a = ctx;
    paddy_tl_t t;
    memset(&t, 0, sizeof t);
    if (!js_object(j, tl_key, &t)) return false;
    if (i < a->max) { a->out[i] = t; a->n = i + 1; }
    return true;
}
int paddy_tl_parse(const char *json, size_t len, paddy_tl_t *out, int max) {
    tl_ctx_t a = {out, max, 0};
    js_t j = {json, json + len, 0};
    ws(&j);
    if (j.p + 4 <= j.end && !strncmp(j.p, "null", 4)) return 0; /* the server sends null for an empty list */
    if (!js_array(&j, tl_item, &a)) return -1;
    return a.n;
}

/* ---- the printer's own videos ---- */

static bool tv_key(const char *k, js_t *j, void *ctx) {
    paddy_tv_t *t = ctx;
    if (!strcmp(k, "name")) return js_string(j, t->name, sizeof t->name);
    if (!strcmp(k, "when")) return js_string(j, t->when, sizeof t->when);
    if (!strcmp(k, "size")) {
        double d;
        if (!js_number(j, &d)) return false;
        t->size_kb = (int)(d / 1024);
        return true;
    }
    return false;
}
static bool tv_item(js_t *j, int i, void *ctx) {
    paddy_tvs_t *a = ctx;
    paddy_tv_t t;
    memset(&t, 0, sizeof t);
    if (!js_object(j, tv_key, &t)) return false;
    if (i < PADDY_TV_MAX) { a->v[i] = t; a->n = i + 1; }
    return true;
}
static bool tvst_key(const char *k, js_t *j, void *ctx) {
    paddy_tvs_t *a = ctx;
    if (!strcmp(k, "state")) return js_string(j, a->state, sizeof a->state);
    if (!strcmp(k, "message")) return js_string(j, a->message, sizeof a->message);
    return false;
}
static bool tvs_key(const char *k, js_t *j, void *ctx) {
    paddy_tvs_t *a = ctx;
    if (!strcmp(k, "videos")) {
        ws(j);
        if (j->p + 4 <= j->end && !strncmp(j->p, "null", 4)) { j->p += 4; return true; }
        return js_array(j, tv_item, a);
    }
    if (!strcmp(k, "status")) return js_object(j, tvst_key, a);
    if (!strcmp(k, "fetch")) return js_bool(j, &a->fetch);
    return false;
}
bool paddy_tvs_parse(const char *json, size_t len, paddy_tvs_t *out) {
    memset(out, 0, sizeof *out);
    js_t j = {json, json + len, 0};
    return js_object(&j, tvs_key, out);
}
void paddy_body_name(char *out, size_t n, const char *name) {
    char i[80];
    esc2(name, i, sizeof i);
    snprintf(out, n, "{\"name\":\"%s\"}", i);
}

/* ---------- screens that may sign in ---------- */

typedef struct { paddy_pending_t *out; int max, n; } pend_ctx_t;
static bool pend_key(const char *k, js_t *j, void *ctx) {
    paddy_pending_t *p = ctx;
    if (!strcmp(k, "id")) return js_string(j, p->id, sizeof p->id);
    if (!strcmp(k, "name")) return js_string(j, p->name, sizeof p->name);
    if (!strcmp(k, "code")) return js_string(j, p->code, sizeof p->code);
    if (!strcmp(k, "ip")) return js_string(j, p->ip, sizeof p->ip);
    return false;
}
static bool pend_item(js_t *j, int i, void *ctx) {
    pend_ctx_t *a = ctx;
    paddy_pending_t p;
    memset(&p, 0, sizeof p);
    if (!js_object(j, pend_key, &p)) return false;
    if (i < a->max) { a->out[i] = p; a->n = i + 1; }
    return true;
}
int paddy_pending_parse(const char *json, size_t len, paddy_pending_t *out, int max) {
    pend_ctx_t a = {out, max, 0};
    js_t j = {json, json + len, 0};
    ws(&j);
    if (j.p + 4 <= j.end && !strncmp(j.p, "null", 4)) return 0;
    if (!js_array(&j, pend_item, &a)) return -1;
    return a.n;
}

typedef struct { paddy_dev_t *out; int max, n; } dev_ctx_t;
static bool dev_key(const char *k, js_t *j, void *ctx) {
    paddy_dev_t *d = ctx;
    if (!strcmp(k, "id")) return js_string(j, d->id, sizeof d->id);
    if (!strcmp(k, "name")) return js_string(j, d->name, sizeof d->name);
    if (!strcmp(k, "current")) return js_bool(j, &d->current);
    if (!strcmp(k, "role")) { char r[12]; if (!js_string(j, r, sizeof r)) return false; d->view = !strcmp(r, "view"); return true; }
    if (!strcmp(k, "lastSeen")) { char t[48]; if (!js_string(j, t, sizeof t)) return false; d->last_seen = paddy_rfc3339(t); return true; }
    return false;
}
static bool dev_item(js_t *j, int i, void *ctx) {
    dev_ctx_t *a = ctx;
    paddy_dev_t d;
    memset(&d, 0, sizeof d);
    if (!js_object(j, dev_key, &d)) return false;
    if (i < a->max) { a->out[i] = d; a->n = i + 1; }
    return true;
}
int paddy_devices_parse(const char *json, size_t len, paddy_dev_t *out, int max) {
    dev_ctx_t a = {out, max, 0};
    js_t j = {json, json + len, 0};
    ws(&j);
    if (j.p + 4 <= j.end && !strncmp(j.p, "null", 4)) return 0;
    if (!js_array(&j, dev_item, &a)) return -1;
    return a.n;
}

void paddy_body_decide(char *out, size_t n, const char *id, bool view_only) {
    char i[96];
    esc2(id, i, sizeof i);
    snprintf(out, n, "{\"id\":\"%s\",\"role\":\"%s\"}", i, view_only ? "view" : "control");
}
void paddy_body_role(char *out, size_t n, const char *id, bool view_only) { paddy_body_decide(out, n, id, view_only); }

void paddy_body_person_pin(char *out, size_t n, const char *id, const char *pin) {
    char i[96], p[32];
    esc2(id, i, sizeof i);
    esc2(pin, p, sizeof p);
    snprintf(out, n, "{\"id\":\"%s\",\"pin\":\"%s\"}", i, p);
}

/* ---------- temperature icons and the filament chip ---------- */

paddy_temp_state_t paddy_temp_state(int now, int target) {
    if (target > 0) return now >= target - 3 ? PADDY_TEMP_AT : PADDY_TEMP_HEATING;
    return now > 45 ? PADDY_TEMP_HOT : PADDY_TEMP_COLD;
}

int paddy_temp_arrow(int now, int target) {
    paddy_temp_state_t t = paddy_temp_state(now, target);
    return t == PADDY_TEMP_HEATING ? 1 : t == PADDY_TEMP_HOT ? -1 : 0;
}

void paddy_chip(const paddy_state_t *s, double plate_g, paddy_chip_t *o) {
    memset(o, 0, sizeof *o);
    o->tray = -1;
    o->shown = true;
    for (int i = 0; i < s->tray_count; i++)
        if (s->trays[i].active) { o->tray = i; break; }
    if (s->tray_count == 0 || o->tray < 0) { o->external = true; return; }
    const paddy_tray_t *t = &s->trays[o->tray];
    o->slot = o->tray;
    o->remain = t->remain;
    snprintf(o->type, sizeof o->type, "%s", t->type);
    snprintf(o->color, sizeof o->color, "%s", t->color);
    o->known = t->remain >= 0;
    o->low = o->known && t->remain <= 12;
    o->show_slot = s->tray_count > 1 || o->tray > 0;
    if (o->known) {
        o->left_g = t->remain * 10; /* percent of 1000 g */
        o->need_g = (int)(plate_g + 0.5);
        o->short_ = plate_g > 0 && plate_g > o->left_g;
    }
}

double paddy_plate_grams(const paddy_library_t *lib, const char *job, int plate, const char *type) {
    if (!lib || !lib->loaded || !job || !job[0]) return 0;
    for (int i = 0; i < lib->count; i++) {
        char t[64];
        paddy_title_text(lib->files[i].name, t, sizeof t);
        if (strcmp(t, job)) continue;
        const paddy_file_t *f = &lib->files[i];
        if (f->plate_count < 1) return 0;
        const paddy_plate_t *p = &f->plates[0];
        for (int k = 0; k < f->plate_count; k++)
            if (f->plates[k].index == plate) { p = &f->plates[k]; break; }
        double same = 0;
        for (int k = 0; k < p->fil_count; k++)
            if (type && !strcasecmp(p->fil[k].type, type)) same += p->fil[k].used_g;
        return same > 0 ? same : p->grams;
    }
    return 0;
}

/* ---------- the safety bar ---------- */

static double cool_k(const paddy_cool_t *c) {
    if (c->n < 3 || c->t_ms[c->n - 1] - c->t_ms[0] < 60000) return 0;
    double mx = 0, my = 0, num = 0, den = 0, xs[PADDY_COOL_MAX], ys[PADDY_COOL_MAX];
    for (int i = 0; i < c->n; i++) {
        xs[i] = (double)(c->t_ms[i] - c->t_ms[0]) / 60000.0;
        double v = c->bed[i] - 25;
        ys[i] = log(v < 1 ? 1 : v);
        mx += xs[i];
        my += ys[i];
    }
    mx /= c->n;
    my /= c->n;
    for (int i = 0; i < c->n; i++) {
        num += (xs[i] - mx) * (ys[i] - my);
        den += (xs[i] - mx) * (xs[i] - mx);
    }
    double k = den != 0 ? -num / den : 0;
    return k > 0.002 ? k : 0;
}

int paddy_cool_minutes_to(const paddy_cool_t *c, double bed_now, double goal_c) {
    double k = cool_k(c);
    if (k <= 0) return -1;
    if (bed_now <= goal_c) return 0;
    double m = log((bed_now - 25) / (goal_c - 25 < 1 ? 1 : goal_c - 25)) / k;
    int r = ((int)(m + 2.5) / 5) * 5;
    return r < 5 ? 5 : r;
}

void paddy_safety(const paddy_state_t *s, paddy_mode_t mode, const paddy_cool_t *cool, paddy_safety_info_t *o) {
    memset(o, 0, sizeof *o);
    o->wait_min = -1;
    if (!s->online) return;
    if (mode == PADDY_MODE_PRINTING || mode == PADDY_MODE_HEATING || mode == PADDY_MODE_PAUSED) {
        o->level = PADDY_SAFE_HOT_INSIDE;
        snprintf(o->head, sizeof o->head, "Hot inside");
        snprintf(o->line, sizeof o->line, "Keep door closed");
        return;
    }
    const paddy_touch_t band = paddy_touch_band(PADDY_TOUCH_COOL, true, s->bed_now, s->nozzle_now); /* a missing reading is hot */
    bool hot = band == PADDY_TOUCH_HOT;
    bool warm = band == PADDY_TOUCH_WARM || (s->caps_chamber && s->chamber_now >= PADDY_SAFE_CHAMBER_C);
    bool ended = mode == PADDY_MODE_DONE || mode == PADDY_MODE_FAILED;
    if (hot) {
        o->level = PADDY_SAFE_TOO_HOT;
        snprintf(o->head, sizeof o->head, "Too hot to touch");
        o->wait_min = cool ? paddy_cool_minutes_to(cool, s->bed_now, 44) : -1;
        if (o->wait_min > 0) snprintf(o->line, sizeof o->line, "Wait about %d min", o->wait_min);
        else snprintf(o->line, sizeof o->line, "Wait, it is still cooling");
    } else if (warm) {
        o->level = PADDY_SAFE_WARM;
        snprintf(o->head, sizeof o->head, "Warm");
        snprintf(o->line, sizeof o->line, "Wait for the plate to cool");
    } else if (ended) { /* idle and cold shows no bar; a finished print says it is safe */
        o->level = PADDY_SAFE_OK;
        snprintf(o->head, sizeof o->head, "Safe to touch");
        snprintf(o->line, sizeof o->line, "Door can be opened");
    }
}

/* ---------- /api/print/info ---------- */

static bool pfil_key(const char *k, js_t *j, void *ctx) {
    paddy_pfil_t *f = ctx;
    if (!strcmp(k, "type")) return js_string(j, f->type, sizeof f->type);
    if (!strcmp(k, "color")) return js_string(j, f->color, sizeof f->color);
    if (!strcmp(k, "name")) return js_string(j, f->name, sizeof f->name);
    return false;
}
static bool pfil_item(js_t *j, int i, void *ctx) {
    paddy_pinfo_t *p = ctx;
    paddy_pfil_t f;
    memset(&f, 0, sizeof f);
    if (!js_object(j, pfil_key, &f)) return false;
    if (i < PADDY_PINFO_FIL) { p->fil[i] = f; p->nfil = i + 1; }
    return true;
}
static bool pparts_item(js_t *j, int i, void *ctx) {
    paddy_pinfo_t *p = ctx;
    char s[28] = "";
    if (!js_string(j, s, sizeof s)) return false;
    if (i >= 0 && i < 3) snprintf(p->parts[i], sizeof p->parts[i], "%s", s);
    return true;
}
static bool pinfo_key(const char *k, js_t *j, void *ctx) {
    paddy_pinfo_t *p = ctx;
    if (!strcmp(k, "job")) return js_string(j, p->job, sizeof p->job);
    if (!strcmp(k, "title")) return js_string(j, p->title, sizeof p->title);
    if (!strcmp(k, "designer")) return js_string(j, p->designer, sizeof p->designer);
    if (!strcmp(k, "grams")) return js_number(j, &p->grams);
    if (!strcmp(k, "plate")) return js_int(j, &p->plate);
    if (!strcmp(k, "layers")) return js_int(j, &p->layers);
    if (!strcmp(k, "plates")) return js_int(j, &p->plates);
    if (!strcmp(k, "partCount")) return js_int(j, &p->part_count);
    if (!strcmp(k, "layerMM")) return js_number(j, &p->layer_mm);
    if (!strcmp(k, "nozzleMM")) return js_number(j, &p->nozzle_mm);
    if (!strcmp(k, "jobNozzleC")) return js_int(j, &p->job_nozzle_c);
    if (!strcmp(k, "jobBedC")) return js_int(j, &p->job_bed_c);
    if (!strcmp(k, "tipType")) return js_string(j, p->tip_type, sizeof p->tip_type);
    if (!strcmp(k, "tipFrom")) return js_string(j, p->tip_from, sizeof p->tip_from);
    if (!strcmp(k, "parts")) {
        ws(j);
        if (j->p + 4 <= j->end && !strncmp(j->p, "null", 4)) { j->p += 4; return true; }
        return js_array(j, pparts_item, p);
    }
    if (!strcmp(k, "filaments")) {
        ws(j);
        if (j->p + 4 <= j->end && !strncmp(j->p, "null", 4)) { j->p += 4; return true; }
        return js_array(j, pfil_item, p);
    }
    return false;
}

void paddy_html_text(const char *in, char *out, size_t n) {
    char a[256], b[256];
    snprintf(a, sizeof a, "%s", in);
    for (int pass = 0; pass < 4; pass++) { /* escaped twice happens: decode until nothing changes */
        size_t o = 0;
        bool changed = false;
        for (const char *s = a; *s && o + 1 < sizeof b;) {
            static const struct { const char *e; char c; } ENT[] = {{"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&#39;", '\''}, {"&apos;", '\''}, {"&nbsp;", ' '}};
            bool hit = false;
            if (*s == '&')
                for (size_t k = 0; k < sizeof ENT / sizeof ENT[0]; k++) {
                    size_t l = strlen(ENT[k].e);
                    if (!strncmp(s, ENT[k].e, l)) { b[o++] = ENT[k].c; s += l; hit = changed = true; break; }
                }
            if (!hit) b[o++] = *s++;
        }
        b[o] = 0;
        memcpy(a, b, o + 1);
        if (!changed) break;
    }
    size_t o = 0; /* drop tags, collapse white space */
    bool tag = false, sp = true;
    for (const char *s = a; *s && o + 1 < n; s++) {
        if (*s == '<') { tag = true; if (!sp) { if (o + 1 < n) out[o++] = ' '; sp = true; } continue; }
        if (*s == '>' && tag) { tag = false; continue; }
        if (tag) continue;
        if (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') { if (!sp) out[o++] = ' '; sp = true; continue; }
        out[o++] = *s;
        sp = false;
    }
    while (o > 0 && out[o - 1] == ' ') o--;
    out[o] = 0;
}

/* ---------- Print tips ---------- */
#include "paddy_materials.h" /* made from help/materials.json by tools/genmaterials.py */

#define TIP_TOK_MAX 12
static int tip_tokens(const char *s, char tok[][16]) {
    int n = 0;
    while (*s && n < TIP_TOK_MAX) {
        while (*s && !((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9'))) s++;
        if (!*s) break;
        int k = 0;
        while ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9')) {
            if (k < 15) tok[n][k++] = (char)((*s >= 'A' && *s <= 'Z') ? *s + 32 : *s);
            s++;
        }
        tok[n++][k] = 0;
    }
    return n;
}

/* a match word (its parts separated by spaces) hits when the parts are consecutive tokens */
static bool tip_hit(const char *word, char tok[][16], int nt) {
    for (int i = 0; i < nt; i++) {
        const char *w = word;
        int k = i;
        bool ok = true;
        while (*w) {
            const char *e = w;
            while (*e && *e != ' ') e++;
            size_t l = (size_t)(e - w);
            if (k >= nt || strlen(tok[k]) != l || strncmp(tok[k], w, l)) { ok = false; break; }
            k++;
            w = *e ? e + 1 : e;
        }
        if (ok && *word) return true;
    }
    return false;
}

static bool tip_any(const char *const *words, char tok[][16], int nt) {
    for (; *words; words++)
        if (tip_hit(*words, tok, nt)) return true;
    return false;
}

static void tip_fill(int mat, int variant, const char *model, paddy_tip_t *o) {
    int mi = 7;
    if (model) {
        const char *m = TIP_MODELS;
        for (int i = 0; i < 7; i++) {
            const char *e = strchr(m, ' ');
            size_t l = e ? (size_t)(e - m) : strlen(m);
            if (strlen(model) == l && !strncmp(model, m, l)) { mi = i; break; }
            m = e ? e + 1 : m + l;
        }
    }
    const tip_rec_t *r = &TIP_REC[TIP_IDX[TIP_MAT[mat].idx + variant * 8 + mi]];
    memset(o, 0, sizeof *o);
    o->mat = mat;
    o->key = TIP_MAT[mat].key;
    o->name = TIP_MAT[mat].name;
    o->headline = TIP_TXT + r->head;
    for (int i = 0; i < 3; i++) o->details[i] = TIP_TXT + r->det[i];
    o->plate = TIP_TXT + r->plate;
    o->nozzle = TIP_TXT + r->nozzle;
    o->dry = TIP_TXT + r->dry;
    o->ams = TIP_TXT + r->ams;
    o->door = r->door;
    o->bed_over = r->bed_over;
    o->vent = r->vent != 0;
}

bool paddy_tip_resolve(const char *type, const char *model, paddy_tip_t *out) {
    char tok[TIP_TOK_MAX][16];
    int nt = tip_tokens(type ? type : "", tok);
    for (size_t i = 0; i < sizeof TIP_MAT / sizeof TIP_MAT[0]; i++) {
        if (!tip_any(TIP_MAT[i].match, tok, nt)) continue;
        int variant = 0;
        for (int v = 0; v < TIP_MAT[i].nvar; v++)
            if (tip_any(TIP_MAT[i].vmatch[v], tok, nt)) { variant = v + 1; break; }
        tip_fill((int)i, variant, model, out);
        return true;
    }
    return false;
}

static int tip_rank(const paddy_tip_t *t) { /* lower is more demanding */
    int d = t->door == PADDY_TIP_DOOR_CLOSED ? 2 : (t->door == PADDY_TIP_DOOR_CRACK || t->door == PADDY_TIP_DOOR_OPEN) ? 1 : 0;
    return (2 - d) * 1000 + (t->vent ? 0 : 1) * 100 + t->mat;
}

bool paddy_tip_pick(const char *const *types, int n, const char *model, paddy_tip_t *out) {
    bool found = false;
    paddy_tip_t best, t;
    memset(&best, 0, sizeof best);
    for (int i = 0; i < n; i++) {
        if (!types[i] || !paddy_tip_resolve(types[i], model, &t)) continue;
        if (!found || tip_rank(&t) < tip_rank(&best)) { best = t; found = true; }
    }
    if (found) *out = best;
    return found;
}

/* ---- the steady door and air tips ---- */
#define TIPMEM_HOLD_S 60
static bool tm_is(const char *ty, const char *const *list) {
    for (int i = 0; list[i]; i++) if (!strcasecmp(ty, list[i])) return true;
    return false;
}
static void tm_see(paddy_tipmem_t *m, const char *ty) {
    static const char *const warm[] = {"ABS", "ASA", "PC", "PA", "PET-CF", "PETCF", "PA-CF", "PAHT", "PPS", NULL};
    static const char *const fume[] = {"ABS", "ASA", "PC", "PA", NULL};
    static const char *const cool[] = {"PLA", "PETG", NULL};
    if (!ty || !ty[0]) return;
    if (tm_is(ty, warm)) { if (!m->seen_warm) snprintf(m->warm_mat, sizeof m->warm_mat, "%.15s", ty); m->seen_warm = true; }
    else if (tm_is(ty, cool)) { if (!m->seen_cool) snprintf(m->cool_mat, sizeof m->cool_mat, "%.15s", ty); m->seen_cool = true; }
    if (tm_is(ty, fume)) { if (!m->seen_vent) snprintf(m->vent_mat, sizeof m->vent_mat, "%.15s", ty); m->seen_vent = true; }
}

void paddy_tipmem_update(paddy_tipmem_t *m, const char *job, const char *const *types, int n, const char *active, int64_t now_s) {
    if (strcmp(m->job, job ? job : "")) { /* another print: start over */
        memset(m, 0, sizeof *m);
        snprintf(m->job, sizeof m->job, "%s", job ? job : "");
    }
    for (int i = 0; i < n; i++) tm_see(m, types[i]);
    tm_see(m, active);
    int kind = m->seen_warm ? 2 : m->seen_cool ? 1 : 0;
    const char *mat = kind == 2 ? m->warm_mat : kind == 1 ? m->cool_mat : "";
    if (kind == 0) { /* nothing known yet (or nothing that needs a tip): keep what is showing; the vent flag can still be new */
        if (m->seen_vent) { m->vent = true; snprintf(m->vmat, sizeof m->vmat, "%s", m->vent_mat); }
        return;
    }
    if (m->kind == 0) { m->kind = kind; snprintf(m->mat, sizeof m->mat, "%s", mat); m->at = now_s; }
    else if ((kind != m->kind || strcmp(mat, m->mat)) && now_s - m->at >= TIPMEM_HOLD_S) { m->kind = kind; snprintf(m->mat, sizeof m->mat, "%s", mat); m->at = now_s; }
    if (m->seen_vent) { m->vent = true; snprintf(m->vmat, sizeof m->vmat, "%s", m->vent_mat); }
}

int paddy_tipmem_slots(const paddy_tipmem_t *m, char t[2][64], char s[2][100]) {
    int n = 0;
    t[0][0] = t[1][0] = s[0][0] = s[1][0] = 0;
    if (m->kind) {
        ps_fill(t[0], 64, m->kind == 2 ? PS_PANEL_TIP_WARM_T : PS_PANEL_TIP_COOL_T, m->mat, 0, NULL, "");
        ps_fill(s[0], 100, m->kind == 2 ? PS_PANEL_TIP_WARM_S : PS_PANEL_TIP_COOL_S, m->mat, 0, NULL, "");
        n = 1;
    }
    if (m->vent) {
        ps_fill(t[n], 64, PS_PANEL_TIP_VENT_T, m->vmat, 0, NULL, "");
        ps_fill(s[n], 100, PS_PANEL_TIP_VENT_S, m->vmat, 0, NULL, "");
        n++;
    }
    return n;
}

int paddy_tip_door_at(const paddy_tip_t *t, double bed_c) {
    int v = t->door;
    if (t->bed_over == 0 || !(bed_c > 0)) return v;
    if (bed_c > t->bed_over) return v == PADDY_TIP_DOOR_CLOSED ? PADDY_TIP_DOOR_CRACK : v;
    return (v == PADDY_TIP_DOOR_CRACK || v == PADDY_TIP_DOOR_OPEN) ? PADDY_TIP_DOOR_SHUT_OK : v;
}

void paddy_tip_chip_text(const paddy_tip_t *t, double bed_c, char *out, size_t n) {
    switch (paddy_tip_door_at(t, bed_c)) {
    case PADDY_TIP_DOOR_CRACK: snprintf(out, n, "Door: crack open"); break;
    case PADDY_TIP_DOOR_OPEN: snprintf(out, n, "Door: open"); break;
    case PADDY_TIP_DOOR_CLOSED: snprintf(out, n, "%s", t->vent ? "Keep door closed, ventilate" : "Keep door closed"); break;
    case PADDY_TIP_DOOR_SHUT_OK: snprintf(out, n, "Door can stay shut"); break;
    default:
        if (t->vent) snprintf(out, n, "Print in fresh air");
        else snprintf(out, n, "%s tips", t->name);
    }
}

int paddy_tip_key_index(const char *key) {
    if (!key) return -1;
    for (size_t i = 0; i < sizeof TIP_MAT / sizeof TIP_MAT[0]; i++)
        if (!strcmp(TIP_MAT[i].key, key)) return (int)i;
    return -1;
}

void paddy_body_tips(char *out, size_t n, bool on, uint16_t mask) {
    size_t o = (size_t)snprintf(out, n, "{\"printTips\":%s,\"tipsHidden\":[", on ? "true" : "false");
    bool first = true;
    for (size_t i = 0; i < sizeof TIP_MAT / sizeof TIP_MAT[0] && i < 16; i++) {
        if (!(mask & (1u << i)) || o + 24 >= n) continue;
        o += (size_t)snprintf(out + o, n - o, "%s\"%s\"", first ? "" : ",", TIP_MAT[i].key);
        first = false;
    }
    if (o + 3 < n) snprintf(out + o, n - o, "]}");
}

int paddy_tip_lines(const paddy_tip_t *t, const char **out, int max) {
    const char *all[7] = {t->details[0], t->details[1], t->details[2], t->plate, t->nozzle, t->dry, t->ams};
    int n = 0;
    for (int i = 0; i < 7 && n < max; i++)
        if (all[i][0]) out[n++] = all[i];
    return n;
}

bool paddy_pinfo_parse(const char *json, size_t len, paddy_pinfo_t *out) {
    static paddy_pinfo_t p;
    memset(&p, 0, sizeof p);
    js_t j = {json, json + len, 0};
    if (!js_object(&j, pinfo_key, &p)) return false;
    p.loaded = true;
    paddy_html_text(p.title, p.title, sizeof p.title); /* a name or an author never shows "&lt;p&gt;" */
    paddy_html_text(p.designer, p.designer, sizeof p.designer);
    *out = p;
    return true;
}

void paddy_pinfo_card(const paddy_pinfo_t *p, const char *job, char *title, size_t tn, char *part, size_t pn, char *facts, size_t fn, char *material, size_t mn) {
    snprintf(title, tn, "%s", p->title[0] ? p->title : job ? job : "");
    part[0] = facts[0] = material[0] = 0;
    size_t o = 0;
    if (p->parts[0][0]) {
        if (p->part_count > 1) o += (size_t)snprintf(part + o, pn - o, "Part: %s and %d more", p->parts[0], p->part_count - 1);
        else o += (size_t)snprintf(part + o, pn - o, "Part: %s", p->parts[0]);
    }
    if (p->plate > 0 && p->plates > 0 && o + 24 < pn) snprintf(part + o, pn - o, "%splate %d of %d", o ? "  \xC2\xB7  " : "", p->plate, p->plates);
    else if (p->plate > 0 && o + 24 < pn) snprintf(part + o, pn - o, "%sPlate %d", o ? "  \xC2\xB7  " : "", p->plate);
    o = 0;
    if (p->part_count > 0) o += (size_t)snprintf(facts + o, fn - o, "%d part%s", p->part_count, p->part_count == 1 ? "" : "s");
    if (p->layer_mm > 0 && o + 32 < fn) o += (size_t)snprintf(facts + o, fn - o, "%s%g mm layers", o ? "  \xC2\xB7  " : "", p->layer_mm);
    if (p->nozzle_mm > 0 && o + 32 < fn) o += (size_t)snprintf(facts + o, fn - o, "%s%g mm nozzle", o ? "  \xC2\xB7  " : "", p->nozzle_mm);
    o = 0;
    for (int i = 0; i < p->nfil && o + 20 < mn; i++)
        if (p->fil[i].type[0]) o += (size_t)snprintf(material + o, mn - o, "%s%s", o ? " + " : "", p->fil[i].type);
    if (p->grams > 0 && o + 24 < mn) snprintf(material + o, mn - o, "%s%d g", o ? "  \xC2\xB7  " : "", (int)(p->grams + 0.5));
}

paddy_temp_label_t paddy_temp_label(int now, int target) {
    if (target > 0 && now < target - PADDY_HEAT_START) return PADDY_TL_HEATING;
    if (target > 0) return PADDY_TL_HOT;
    return now >= PADDY_HEAT_COOL_C ? PADDY_TL_COOLING : PADDY_TL_COOL;
}
const char *paddy_temp_label_text(paddy_temp_label_t l) {
    static const char *t[4] = {"Cool", "Heating", "Hot", "Cooling"};
    return t[l >= 0 && l < 4 ? l : 0];
}

void paddy_fil_used(const paddy_pinfo_t *p, const paddy_state_t *s, bool used[4], bool *known) {
    for (int i = 0; i < 4; i++) used[i] = false;
    *known = false;
    int n = s->tray_count < 4 ? s->tray_count : 4;
    if (n <= 0) return;
    bool taken[4] = {false, false, false, false};
    for (int i = 0; i < p->nfil; i++) {
        if (!p->fil[i].type[0]) continue;
        int hit = -1;
        for (int k = 0; k < n && hit < 0; k++)
            if (!taken[k] && !strcasecmp(s->trays[k].type, p->fil[i].type) && !strcasecmp(s->trays[k].color, p->fil[i].color)) hit = k;
        for (int k = 0; k < n && hit < 0; k++)
            if (!taken[k] && !strcasecmp(s->trays[k].type, p->fil[i].type)) hit = k;
        if (hit >= 0) { taken[hit] = true; used[hit] = true; *known = true; }
    }
    for (int k = 0; k < n; k++)
        if (s->trays[k].active) { used[k] = true; *known = true; }
}

void paddy_prep(const paddy_view_t *v, paddy_prep_t *out) {
    static const char *steps[4] = {"Warming the build plate", "Checking the bed", "Cleaning the nozzle", "Warming the nozzle"};
    memset(out, 0, sizeof *out);
    int st = v->stage >= 0 && v->stage < 4 ? v->stage : 0;
    out->step = steps[st];
    out->nozzle = st >= 2;
    out->now = out->nozzle ? v->nozzle_now : v->bed_now;
    out->target = out->nozzle ? v->nozzle_target : v->bed_target;
    out->pct = out->target > 0 ? out->now * 100 / out->target : 0;
    if (out->pct < 0) out->pct = 0;
    if (out->pct > 100) out->pct = 100;
    double gn = v->nozzle_target - v->nozzle_now, gb = v->bed_target - v->bed_now; /* about 3 degrees a second for the nozzle, a third for the bed */
    double sn = gn > 0 ? gn / 3.0 : 0, sb = gb > 0 ? gb / 0.35 : 0;
    out->minutes = (int)((sn > sb ? sn : sb) / 60.0 + 0.99);
}

void paddy_pinfo_facts(const paddy_pinfo_t *p, char *out, size_t n) {
    out[0] = 0;
    size_t o = 0;
    for (int i = 0; i < p->nfil && o + 40 < n; i++) {
        const paddy_pfil_t *f = &p->fil[i];
        if (!f->type[0] && !f->name[0]) continue;
        o += (size_t)snprintf(out + o, n - o, "%s%s%s%s", o ? ", " : "", f->name, f->name[0] && f->type[0] ? " " : "", f->type);
    }
    if (p->grams > 0 && o + 24 < n) o += (size_t)snprintf(out + o, n - o, "%s%d g", o ? "  \xC2\xB7  " : "", (int)(p->grams + 0.5));
    if (p->plate > 0 && o + 24 < n) o += (size_t)snprintf(out + o, n - o, "%sPlate %d", o ? "  \xC2\xB7  " : "", p->plate);
}

paddy_touch_t paddy_touch_band(paddy_touch_t prev, bool online, double bed, double nozzle) {
    if (!online || bed <= 0 || nozzle <= 0) return PADDY_TOUCH_HOT;
    const double w = bed > nozzle ? bed : nozzle;
    switch (prev) {
    case PADDY_TOUCH_COOL: return w >= 40 ? (w > 45 ? PADDY_TOUCH_HOT : PADDY_TOUCH_WARM) : PADDY_TOUCH_COOL;
    case PADDY_TOUCH_WARM: return w > 45 ? PADDY_TOUCH_HOT : w < 39 ? PADDY_TOUCH_COOL : PADDY_TOUCH_WARM;
    default: return w <= 44 ? (w < 39 ? PADDY_TOUCH_COOL : PADDY_TOUCH_WARM) : PADDY_TOUCH_HOT;
    }
}

bool paddy_safe_touch(bool online, double bed, double nozzle) {
    return paddy_touch_band(PADDY_TOUCH_COOL, online, bed, nozzle) == PADDY_TOUCH_COOL;
}
