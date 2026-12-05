/* Reads the real Paddy server (demo mode) with the same portable code the firmware uses:
 * sign in over HTTP, parse the live state stream, and split the MJPEG camera stream into frames.
 * Usage: live_check HOST PORT PIN. Run it through live.sh, which starts the server. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>

#include "paddy_core.h"

static int dial(const char *host, const char *port) {
    struct addrinfo hints = {0}, *res;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, port, &hints, &res)) return -1;
    int fd = socket(res->ai_family, res->ai_socktype, 0);
    if (fd < 0 || connect(fd, res->ai_addr, res->ai_addrlen)) return -1;
    freeaddrinfo(res);
    return fd;
}

static void sendall(int fd, const char *s) { send(fd, s, strlen(s), 0); }

/* Reads the response headers one byte at a time and returns the HTTP status. */
static int read_head(int fd) {
    char buf[4096];
    size_t n = 0;
    while (n < sizeof buf - 1) {
        ssize_t k = recv(fd, buf + n, 1, 0);
        if (k <= 0) return -1;
        n += (size_t)k;
        buf[n] = 0;
        if (n >= 4 && !memcmp(buf + n - 4, "\r\n\r\n", 4)) break;
    }
    int status = 0;
    sscanf(buf, "HTTP/1.1 %d", &status);
    char *d = strcasestr(buf, "\r\ndate:");
    if (d) {
        char line[80] = {0};
        sscanf(d + 7, " %79[^\r]", line);
        printf("Date header '%s' -> unix %lld\n", line, (long long)paddy_http_date(line));
    }
    return status;
}

static int events;
static void on_event(const char *d, size_t n, void *u) {
    (void)u;
    static paddy_state_t st;
    if (!paddy_state_parse(d, n, &st)) { printf("FAIL: could not parse event: %.*s\n", (int)n, d); exit(1); }
    paddy_view_t v;
    paddy_view_derive(&st, false, &v);
    events++;
    if (events == 1)
        printf("event 1: online=%d model=%s phase=%s mode=%d nozzle=%d/%d trays=%d percent=%d minutes=%d\n", st.online, st.model, st.phase,
               v.mode, v.nozzle_now, v.nozzle_target, st.tray_count, st.percent, st.minutes);
}

static int frames;
static void on_jpeg(const uint8_t *j, size_t n, void *u) {
    (void)u;
    if (n < 4 || j[0] != 0xFF || j[1] != 0xD8 || j[n - 2] != 0xFF || j[n - 1] != 0xD9) {
        printf("FAIL: frame %d is not a whole JPEG\n", frames);
        exit(1);
    }
    frames++;
    if (frames == 1) printf("camera frame 1: %zu bytes, starts with FFD8 and ends with FFD9\n", n);
}

/* The server answers streams with Transfer-Encoding: chunked. Strip the chunk framing, pass the payload on. */
typedef struct { size_t left; int stage; char sz[16]; size_t szn; } chunk_t;
typedef void (*sink_fn)(const uint8_t *p, size_t n);

static void dechunk(chunk_t *c, const uint8_t *b, ssize_t n, sink_fn sink) {
    for (ssize_t i = 0; i < n; i++) {
        if (c->stage == 0) {
            if (b[i] == '\n') {
                c->sz[c->szn] = 0;
                c->left = strtoul(c->sz, NULL, 16);
                c->szn = 0;
                c->stage = c->left ? 1 : 3;
            } else if (b[i] != '\r' && c->szn < sizeof c->sz - 1) {
                c->sz[c->szn++] = (char)b[i];
            }
        } else if (c->stage == 1) {
            size_t take = (size_t)(n - i) < c->left ? (size_t)(n - i) : c->left;
            sink(b + i, take);
            i += (ssize_t)take - 1;
            c->left -= take;
            if (!c->left) c->stage = 2;
        } else if (c->stage == 2) {
            if (b[i] == '\n') c->stage = 0;
        }
    }
}

static paddy_sse_t sse;
static void sse_sink(const uint8_t *p, size_t n) { paddy_sse_feed(&sse, (const char *)p, n, on_event, NULL); }
static paddy_mjpeg_t mj;
static void mjpeg_sink(const uint8_t *p, size_t n) { paddy_mjpeg_feed(&mj, p, n, on_jpeg, NULL); }

/* One small request with the response body. Returns the HTTP status, -1 when the server cannot be reached. */
static int http_do(const char *host, const char *port, const char *method, const char *path, const char *bearer, const char *body,
                   char *resp, size_t resp_n) {
    int fd = dial(host, port);
    if (fd < 0) return -1;
    char req[1024];
    int n = snprintf(req, sizeof req, "%s %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n", method, path, host);
    if (bearer) n += snprintf(req + n, sizeof req - (size_t)n, "Authorization: Bearer %s\r\n", bearer);
    if (body) snprintf(req + n, sizeof req - (size_t)n, "X-Paddy: 1\r\nContent-Type: application/json\r\nContent-Length: %zu\r\n\r\n%s", strlen(body), body);
    else snprintf(req + n, sizeof req - (size_t)n, "\r\n");
    sendall(fd, req);
    static char buf[40000];
    size_t have = 0;
    ssize_t k;
    while (have < sizeof buf - 1 && (k = recv(fd, buf + have, sizeof buf - 1 - have, 0)) > 0) have += (size_t)k;
    close(fd);
    buf[have] = 0;
    int status = -1;
    if (sscanf(buf, "HTTP/1.1 %d", &status) != 1) return -1;
    const char *b = strstr(buf, "\r\n\r\n");
    snprintf(resp, resp_n, "%s", b ? b + 4 : "");
    return status;
}

/* Drives paddy_core's pairing machine against the real server. Approving or denying is done the way a
 * signed-in screen does it, with the PIN token. Returns the final state. */
static const char *g_role = NULL; /* "view" approves the next paired screen as view only */

static paddy_pair_state_t pair_round(const char *host, const char *port, const char *token, bool approve, paddy_pair_t *p) {
    char resp[512], body[160], path[96];
    paddy_pair_start(p);
    bool decided = false;
    for (int i = 0; i < 200; i++) {
        uint32_t now = (uint32_t)(i * 250);
        switch (paddy_pair_step(p, now)) {
        case PADDY_PAIR_ACT_REQUEST:
            paddy_body_pair(body, sizeof body, "Tab5 live check");
            paddy_pair_on_request(p, now, http_do(host, port, "POST", "/api/pair/request", NULL, body, resp, sizeof resp), resp, strlen(resp));
            break;
        case PADDY_PAIR_ACT_POLL:
            paddy_pair_poll_path(p, path, sizeof path);
            paddy_pair_on_poll(p, http_do(host, port, "GET", path, NULL, NULL, resp, sizeof resp), resp, strlen(resp));
            break;
        default: break;
        }
        if (p->state == PADDY_PAIR_WAITING && !decided && i > 10) { /* a few polls come back "pending" first */
            if (g_role) snprintf(body, sizeof body, "{\"id\":\"%s\",\"role\":\"%s\"}", p->id, g_role);
            else snprintf(body, sizeof body, "{\"id\":\"%s\"}", p->id);
            int st = http_do(host, port, "POST", approve ? "/api/pair/approve" : "/api/pair/deny", token, body, resp, sizeof resp);
            if (st != 204) { printf("FAIL: the signed-in screen's decision got HTTP %d %s\n", st, resp); exit(1); }
            decided = true;
        }
        if (p->state != PADDY_PAIR_WAITING && p->state != PADDY_PAIR_ASKING) break;
        usleep(250 * 1000 / 25); /* 25 times faster than real time; the machine only sees the fake clock */
    }
    return p->state;
}

int main(int argc, char **argv) {
    if (argc < 4) return 2;
    const char *host = argv[1], *port = argv[2], *pin = argv[3];
    char req[1024], body[160];

    paddy_body_login(body, sizeof body, pin, "Tab5 live check");
    int fd = dial(host, port);
    if (fd < 0) { printf("FAIL: cannot connect\n"); return 1; }
    snprintf(req, sizeof req,
             "POST /api/login HTTP/1.1\r\nHost: %s\r\nX-Paddy: 1\r\nContent-Type: application/json\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
             host, strlen(body), body);
    sendall(fd, req);
    int status = read_head(fd);
    char resp[512] = {0};
    recv(fd, resp, sizeof resp - 1, 0);
    close(fd);
    const char *t = strstr(resp, "\"token\":\"");
    if (status != 200 || !t) { printf("FAIL: login status %d body %s\n", status, resp); return 1; }
    char token[80] = {0};
    sscanf(t + 9, "%79[^\"]", token);
    printf("login ok, token of %zu characters kept in memory only\n", strlen(token));

    /* a wrong token must give 401, which the app turns into the PIN pad */
    fd = dial(host, port);
    snprintf(req, sizeof req, "GET /api/events HTTP/1.1\r\nHost: %s\r\nAuthorization: Bearer nope\r\nConnection: close\r\n\r\n", host);
    sendall(fd, req);
    status = read_head(fd);
    close(fd);
    printf("events with a bad token: HTTP %d\n", status);
    if (status != 401) return 1;

    /* the live state stream */
    fd = dial(host, port);
    snprintf(req, sizeof req, "GET /api/events HTTP/1.1\r\nHost: %s\r\nAuthorization: Bearer %s\r\nAccept: text/event-stream\r\n\r\n", host, token);
    sendall(fd, req);
    status = read_head(fd);
    if (status != 200) { printf("FAIL: events status %d\n", status); return 1; }
    paddy_sse_init(&sse);
    chunk_t ck = {0};
    uint8_t buf[700]; /* an odd size on purpose, so chunk framing lands in the middle of events */
    while (events < 3) {
        ssize_t n = recv(fd, buf, sizeof buf, 0);
        if (n <= 0) break;
        dechunk(&ck, buf, n, sse_sink);
    }
    close(fd);
    printf("parsed %d state events from the live stream\n", events);
    if (events < 3) { printf("FAIL: expected at least 3 events\n"); return 1; }

    /* the camera */
    fd = dial(host, port);
    snprintf(req, sizeof req, "GET /api/camera HTTP/1.1\r\nHost: %s\r\nAuthorization: Bearer %s\r\n\r\n", host, token);
    sendall(fd, req);
    status = read_head(fd);
    if (status != 200) { printf("FAIL: camera status %d\n", status); return 1; }
    static uint8_t fb[512 * 1024];
    paddy_mjpeg_init(&mj, fb, sizeof fb);
    ck = (chunk_t){0};
    static uint8_t cbuf[3000];
    while (frames < 3) {
        ssize_t n = recv(fd, cbuf, sizeof cbuf, 0);
        if (n <= 0) break;
        dechunk(&ck, cbuf, n, mjpeg_sink);
    }
    close(fd);
    printf("split %d JPEG frames from the camera stream\n", frames);
    if (frames < 3) { printf("FAIL: expected at least 3 frames\n"); return 1; }
    /* pairing, as the Tab5 does it: a code, polling, approval hands over a token that works */
    paddy_pair_t pr;
    if (pair_round(host, port, token, true, &pr) != PADDY_PAIR_APPROVED) { printf("FAIL: pairing ended in state %d (%s)\n", pr.state, pr.message); return 1; }
    printf("pairing: code %s showed, approved, token of %zu characters\n", pr.code, strlen(pr.token));
    {
        char r2[256];
        int st = http_do(host, port, "GET", "/api/session", pr.token, NULL, r2, sizeof r2);
        printf("session with the paired token: HTTP %d %s\n", st, r2);
        if (st != 200 || !strstr(r2, "\"authed\":true")) { printf("FAIL: the paired token is not signed in\n"); return 1; }
        char tok2[80];
        snprintf(tok2, sizeof tok2, "%s", pr.token);
        if (pair_round(host, port, token, false, &pr) != PADDY_PAIR_DENIED || pr.token[0]) { printf("FAIL: deny ended in state %d\n", pr.state); return 1; }
        printf("pairing: denied by a signed-in screen, no token\n");
        /* the same id cannot be collected twice: a second poll after approval says expired */
        if (pair_round(host, port, token, true, &pr) != PADDY_PAIR_APPROVED) return 1;
        paddy_pair_t again = pr;
        again.state = PADDY_PAIR_WAITING;
        char path[96];
        paddy_pair_poll_path(&again, path, sizeof path);
        http_do(host, port, "GET", path, NULL, NULL, r2, sizeof r2);
        paddy_pair_on_poll(&again, 200, r2, strlen(r2));
        printf("a second poll of the same request: state %d (expired is %d)\n", again.state, PADDY_PAIR_EXPIRED);
        if (again.state != PADDY_PAIR_EXPIRED) { printf("FAIL: the token could be collected twice\n"); return 1; }
    }

    /* ---- the later batches, against the real routes ---- */
    static char big[40000];
    {
        paddy_session_t se;
        int st = http_do(host, port, "GET", "/api/session", token, NULL, big, sizeof big);
        if (st != 200 || !paddy_session_parse(big, strlen(big), &se) || !se.authed || se.view) { printf("FAIL: session of the PIN screen: %d %s\n", st, big); return 1; }
        printf("session role of the PIN screen: control\n");

        /* a screen approved as view only: the role comes back from /api/session and the server refuses control */
        g_role = "view";
        paddy_pair_t vp;
        if (pair_round(host, port, token, true, &vp) != PADDY_PAIR_APPROVED) { printf("FAIL: view-only pairing\n"); return 1; }
        g_role = NULL;
        st = http_do(host, port, "GET", "/api/session", vp.token, NULL, big, sizeof big);
        if (st != 200 || !paddy_session_parse(big, strlen(big), &se) || !se.authed || !se.view) { printf("FAIL: view role not read: %d %s\n", st, big); return 1; }
        paddy_body_cmd(body, sizeof body, "pause", NULL, 0, 0);
        st = http_do(host, port, "POST", "/api/cmd", vp.token, body, big, sizeof big);
        char msg[160];
        paddy_trim_text(big, msg, sizeof msg);
        printf("view-only screen pressing Pause: HTTP %d '%s'\n", st, msg);
        if (st != 403 || !strstr(msg, "view only")) { printf("FAIL: expected 403 view only\n"); return 1; }

        /* the state carries the new fields */
        st = http_do(host, port, "GET", "/api/state", token, NULL, big, sizeof big);
        static paddy_state_t ps;
        if (st != 200 || !paddy_state_parse(big, strlen(big), &ps)) { printf("FAIL: state\n"); return 1; }
        printf("state: phase=%s askAlerts=%d printId=%lld alerts=%d error='%s' code='%s'\n", ps.phase, ps.ask_alerts, (long long)ps.print_id, ps.alert_count, ps.error, ps.error_code);

        /* moving while the printer is busy: the server's own words come back as text */
        paddy_body_cmd(body, sizeof body, "move", "X", 10, 0);
        st = http_do(host, port, "POST", "/api/cmd", token, body, big, sizeof big);
        paddy_trim_text(big, msg, sizeof msg);
        printf("move X +10 (phase %s): HTTP %d '%s'\n", ps.phase, st, msg);
        bool idle = !strcmp(ps.phase, "idle") || !strcmp(ps.phase, "done") || !strcmp(ps.phase, "failed");
        if (idle ? st != 204 : (st != 400 || !strstr(msg, "idle"))) { printf("FAIL: move answer\n"); return 1; }
        paddy_body_cmd(body, sizeof body, "extrude", NULL, 10, 0);
        st = http_do(host, port, "POST", "/api/cmd", token, body, big, sizeof big);
        paddy_trim_text(big, msg, sizeof msg);
        printf("extrude 10: HTTP %d '%s'\n", st, msg);
        if (st != 204 && st != 400) { printf("FAIL: extrude answer\n"); return 1; }

        /* Pause the print, so the activity log has something */
        paddy_body_cmd(body, sizeof body, "light", NULL, 0, 1);
        st = http_do(host, port, "POST", "/api/cmd", token, body, big, sizeof big);
        if (st != 204) { printf("FAIL: light %d\n", st); return 1; }
        paddy_audit_t au[PADDY_AUDIT_MAX];
        st = http_do(host, port, "GET", "/api/audit", token, NULL, big, sizeof big);
        int na = paddy_audit_parse(big, strlen(big), au, PADDY_AUDIT_MAX);
        if (st != 200 || na < 1) { printf("FAIL: audit %d %d %s\n", st, na, big); return 1; }
        printf("activity: %d entries, newest '%s %s' at unix %lld\n", na, au[0].who, au[0].what, (long long)au[0].at);
        if (au[0].at <= 0 || !strstr(au[0].what, "light")) { printf("FAIL: audit entry\n"); return 1; }

        /* history and maintenance */
        static paddy_hist_t h;
        st = http_do(host, port, "GET", "/api/history", token, NULL, big, sizeof big);
        if (st != 200 || !paddy_hist_parse(big, strlen(big), &h)) { printf("FAIL: history %d %.200s\n", st, big); return 1; }
        printf("history: %d prints kept of %d, ratio %.2f from %d samples, %d maintenance tasks\n", h.print_count, h.total_prints, h.ratio, h.samples, h.maint_count);
        if (h.maint_count != 5 || strcmp(h.maint[0].id, "") == 0) { printf("FAIL: maintenance list\n"); return 1; }
        char id[12];
        snprintf(id, sizeof id, "%s", h.maint[0].id);
        paddy_body_maint(body, sizeof body, id);
        st = http_do(host, port, "POST", "/api/maintenance/done", token, body, big, sizeof big);
        printf("maintenance done '%s': HTTP %d\n", id, st);
        if (st != 204) return 1;
        st = http_do(host, port, "GET", "/api/history", token, NULL, big, sizeof big);
        paddy_hist_parse(big, strlen(big), &h);
        for (int i = 0; i < h.maint_count; i++)
            if (!strcmp(h.maint[i].id, id) && h.maint[i].since > 0.5) { printf("FAIL: the task did not start over\n"); return 1; }

        /* photos: the list parses (the demo has none until a print ends) */
        {
            paddy_snap_t sn[PADDY_SNAP_MAX];
            st = http_do(host, port, "GET", "/api/snapshots", token, NULL, big, sizeof big);
            int ns = paddy_snaps_parse(big, strlen(big), sn, PADDY_SNAP_MAX);
            printf("photos: HTTP %d, %d listed\n", st, ns);
            if (st != 200 || ns < 0) { printf("FAIL: photo list\n"); return 1; }
        }

        /* the alert prompt, driven by the same state machine the screens use */
        paddy_al_t a;
        paddy_state_t fake;
        memset(&fake, 0, sizeof fake);
        fake.ask_alerts = true;
        fake.print_id = 1700000000;
        paddy_al_init(&a);
        paddy_al_open(&a, &fake);
        paddy_al_someone_new(&a);
        if (!paddy_al_name_set(&a, "Nova")) return 1;
        for (const char *d = "2468"; *d; d++) paddy_al_digit(&a, *d - '0');
        paddy_al_op_t op = paddy_al_go(&a);
        char toast[80];
        if (op != PADDY_AL_OP_CREATE) return 1;
        paddy_al_body(&a, body, sizeof body);
        st = http_do(host, port, "POST", "/api/people/create", vp.token, body, big, sizeof big); /* a view-only screen may do this */
        op = paddy_al_result(&a, st, big, strlen(big), toast, sizeof toast);
        printf("create person (from a view-only screen): HTTP %d, step %d, topic host '%s' topic '%s', follow-up op %d\n", st, a.step, a.topic_host, a.topic, op);
        if (st != 200 || a.step != PADDY_AL_MADE || op != PADDY_AL_OP_SUBSCRIBE || !a.topic[0]) { printf("FAIL: create %s\n", big); return 1; }
        paddy_al_body(&a, body, sizeof body);
        st = http_do(host, port, "POST", "/api/people/subscribe", vp.token, body, big, sizeof big);
        paddy_al_result(&a, st, big, strlen(big), toast, sizeof toast);
        printf("subscribe the new person: HTTP %d\n", st);
        if (st != 200) return 1;

        paddy_person_t pp[PADDY_PEOPLE_MAX];
        st = http_do(host, port, "GET", "/api/people", vp.token, NULL, big, sizeof big);
        int np = paddy_people_parse(big, strlen(big), pp, PADDY_PEOPLE_MAX);
        printf("people list: %d, first '%s' with %d phone method(s)\n", np, np > 0 ? pp[0].name : "", np > 0 ? pp[0].methods : -1);
        if (st != 200 || np != 1 || strcmp(pp[0].name, "Nova") || pp[0].methods != 1) { printf("FAIL: people\n"); return 1; }

        /* a wrong person PIN is 403, and the screen says so in the right words */
        paddy_al_init(&a);
        paddy_al_open(&a, &fake);
        paddy_al_yes(&a);
        paddy_al_choose(&a, 0, pp[0].name, pp[0].id);
        for (const char *d = "1111"; *d; d++) paddy_al_digit(&a, *d - '0');
        op = paddy_al_go(&a);
        paddy_al_body(&a, body, sizeof body);
        st = http_do(host, port, "POST", "/api/people/subscribe", vp.token, body, big, sizeof big);
        paddy_al_result(&a, st, big, strlen(big), toast, sizeof toast);
        printf("subscribe with a wrong PIN: HTTP %d, shows '%s'\n", st, a.err);
        if (st != 403 || strcmp(a.err, "That PIN is not right.") || a.step != PADDY_AL_PIN) { printf("FAIL: wrong PIN handling\n"); return 1; }
        /* the right PIN gets through; a person with a phone method closes the prompt */
        for (const char *d = "2468"; *d; d++) paddy_al_digit(&a, *d - '0');
        paddy_al_go(&a);
        paddy_al_body(&a, body, sizeof body);
        st = http_do(host, port, "POST", "/api/people/subscribe", vp.token, body, big, sizeof big);
        paddy_al_result(&a, st, big, strlen(big), toast, sizeof toast);
        printf("subscribe with the right PIN: HTTP %d, step %d, '%s'\n", st, a.step, toast);
        if (st != 200 || a.step != PADDY_AL_CLOSED) return 1;
        st = http_do(host, port, "POST", "/api/alerts/dismiss", vp.token, "", big, sizeof big);
        printf("dismiss the question: HTTP %d\n", st);
        if (st != 204) return 1;
    }
    printf("live check passed\n");
    return 0;
}
