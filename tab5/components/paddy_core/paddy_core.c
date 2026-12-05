#include "paddy_core.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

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

static bool tray_key(const char *k, js_t *j, void *ctx) {
    paddy_tray_t *t = ctx;
    if (!strcmp(k, "unit")) return js_int(j, &t->unit);
    if (!strcmp(k, "slot")) return js_int(j, &t->slot);
    if (!strcmp(k, "remain")) return js_int(j, &t->remain);
    if (!strcmp(k, "active")) return js_bool(j, &t->active);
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
    if (!strcmp(k, "problem")) return js_string(j, s->problem, sizeof s->problem);
    if (!strcmp(k, "percent")) return js_int(j, &s->percent);
    if (!strcmp(k, "layer")) return js_int(j, &s->layer);
    if (!strcmp(k, "layers")) return js_int(j, &s->layers);
    if (!strcmp(k, "minutes")) return js_int(j, &s->minutes);
    if (!strcmp(k, "fanPart")) return js_int(j, &s->fan_part);
    if (!strcmp(k, "fanAux")) return js_int(j, &s->fan_aux);
    if (!strcmp(k, "fanExhaust")) return js_int(j, &s->fan_exhaust);
    if (!strcmp(k, "speed")) return js_int(j, &s->speed);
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
    return false;
}

bool paddy_state_parse(const char *json, size_t len, paddy_state_t *out) {
    paddy_state_t s;
    memset(&s, 0, sizeof s);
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
    else snprintf(out, n, "%d days ago", (int)((m + 720) / 1440));
}

bool paddy_offline_text(paddy_show_t show, const paddy_state_t *st, int64_t now, char *head, size_t hn,
                        char *sub, size_t sn) {
    switch (show) {
    case PADDY_SHOW_SERVER_OFFLINE:
        snprintf(head, hn, "Paddy is offline");
        snprintf(sub, sn, "Reconnecting...");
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
    } else if (!strcmp(action, "speed")) {
        snprintf(out, n, "{\"action\":\"speed\",\"value\":%d}", value);
    } else if (!strcmp(action, "fan") || !strcmp(action, "heat")) {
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

static const paddy_note_t N_SUCCESS[] = {{659, 0, 160}, {880, 140, 300}};
static const paddy_note_t N_WARNING[] = {{587, 0, 140}, {587, 220, 140}};
static const paddy_note_t N_ERROR[] = {{330, 0, 220}, {247, 200, 400}};
static const paddy_note_t N_TAP[] = {{1200, 0, 40}};

int paddy_sound_mode_clamp(int v) { return v >= PADDY_SOUND_OFF && v <= PADDY_SOUND_ALL ? v : PADDY_SOUND_ALERTS; }

bool paddy_sound_allowed(int mode, paddy_tone_t t) {
    if (t == PADDY_TONE_NONE) return false;
    mode = paddy_sound_mode_clamp(mode);
    if (mode == PADDY_SOUND_OFF) return false;
    if (t == PADDY_TONE_TAP) return mode == PADDY_SOUND_ALL;
    return true;
}

int paddy_tone_notes(paddy_tone_t t, const paddy_note_t **notes) {
    switch (t) {
    case PADDY_TONE_SUCCESS: *notes = N_SUCCESS; return 2;
    case PADDY_TONE_WARNING: *notes = N_WARNING; return 2;
    case PADDY_TONE_ERROR: *notes = N_ERROR; return 2;
    case PADDY_TONE_TAP: *notes = N_TAP; return 1;
    default: *notes = NULL; return 0;
    }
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
        paddy_tone_t t = a->outage ? PADDY_TONE_SUCCESS : PADDY_TONE_NONE;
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
    bool was_running = phase_is(pr, "printing") || phase_is(pr, "paused") || phase_is(pr, "prepare");
    if (phase_is(cur, "done") && was_running) t = PADDY_TONE_SUCCESS;
    else if (cv.mode == PADDY_MODE_RUNOUT && pv.mode != PADDY_MODE_RUNOUT) t = PADDY_TONE_ERROR;
    else if (phase_is(cur, "failed") && !phase_is(pr, "failed")) t = PADDY_TONE_ERROR;
    else if (cv.mode == PADDY_MODE_LOWFIL && pv.mode != PADDY_MODE_LOWFIL) t = PADDY_TONE_WARNING;
    else if (pr->online && !cur->online) t = PADDY_TONE_WARNING;
    a->prev = *cur;
    return t;
}
