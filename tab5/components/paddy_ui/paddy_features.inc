/* The screens that were planned for the Tab5 and are built now: printer and server, costs, queue and the plate-clear
 * question, print library with the start sheet, skip objects, timelapse, signed-in screens, alert people. This file is
 * part of paddy_ui.c (#included by it, after the helpers and before build_page) so it can use them. The requests, the
 * parsers and the rules are in paddy_core; this file only draws and wires. */

/* ---------- state ---------- */

enum { F_SHEET_NONE, F_SHEET_CONFIRM, F_SHEET_START, F_SHEET_PLATE, F_SHEET_PPIN, F_SHEET_TIP };

/* sub-actions of A_F */
enum {
    F_LIB_TAB, F_PG, F_OPEN_FILE, F_PLATE_SEL, F_MAP, F_OPT, F_START, F_START_GO, F_QUEUE_ADD, F_LIBDEL,
    F_QSTART, F_QREMOVE, F_PLATE_YES, F_PLATE_NO, F_PFSTART, F_COSTS_STEP, F_COSTS_CUR, F_COSTS_TL, F_COSTS_LIGHT, F_PRINTER_PICK,
    F_OBJ_TOGGLE, F_OBJ_SKIP, F_TLDEL, F_APPROVE, F_APPROVE_VIEW, F_DENY, F_ROLE, F_DEVDEL,
    F_ALTEST, F_PTEST, F_PREMOVE, F_PADD, F_CONF_OK, F_SHEET_CLOSE, F_PPIN_DIGIT, F_PPIN_DEL, F_PPIN_GO,
    F_TL_TAB, F_TV_SYNC, F_TVDEL,
    F_TIP_OPEN, F_TIP_GOT, F_TIP_HIDE, F_TIPS_SWITCH, F_TIPS_RESET
};

#ifndef EXT_RAM_BSS_ATTR
#define EXT_RAM_BSS_ATTR /* the simulator and host tests have no PSRAM */
#endif
static struct {
    paddy_server_t server;
    uint32_t srv_asked; /* lv tick of the last server-details request from the Printer & server screen */
    paddy_printers_t printers; /* the printer picker */
    paddy_site_t sites[PADDY_SITE_MAX]; /* the model sites on the Find something to print screen */
    int sites_n;
    paddy_costs_t costs;
    paddy_queue_t queue;
    paddy_library_t lib;
    paddy_pfile_t pf[PADDY_PF_MAX];
    int pf_n;
    int tab;                   /* library: 0 files here, 1 files on the printer */
    paddy_start_t st;          /* the start sheet's choices */
    paddy_check_t chk;
    int chk_state;             /* 0 not asked, 1 asking, 2 answered, 3 could not ask */
    bool starting;
    char err[160];
    bool plate_dismissed;      /* "Not yet" was said for this question */
    paddy_objects_t obj;
    paddy_health_t health; /* the Health page: one row per check */
    paddy_pinfo_t pinfo; /* what the running print is: model name, description, designer, filaments, weight */
    bool objsel[PADDY_OBJ_MAX];
    paddy_tl_t tl[PADDY_TL_MAX];
    int tl_n, tl_state;
    paddy_tvs_t tv; /* the printer's own videos, saved by the server */
    int tl_tab, tv_state; /* 0 pictures, 1 videos; 1 loading, 2 loaded, 3 failed */
    paddy_pending_t pend[PADDY_PEND_MAX];
    int pend_n;
    paddy_dev_t dev[PADDY_DEV_MAX];
    int dev_n;
    int pg[8];                 /* page of each list, by key */
    int sheet;                 /* F_SHEET_* shown in the sheet layer when G.sheet == SH_FEAT */
    int sheet_rev;
    char conf_t[64], conf_b[200], conf_ok[24];
    int conf_act, conf_arg;    /* what OK does */
    bool conf_dng;
    int pfile;                 /* printer file chosen on the start sheet */
    char ppin[10];
    int ppin_len, ppin_op, ppin_person;
    int poll;                  /* seconds since the queue and the waiting screens were asked about */
    bool lib_tried;            /* the library was asked for once while printing, for the filament chip */
    int last_pend;
    paddy_tip_t tip;           /* the advice the details sheet shows */
    bool tip_got;              /* "Got it" was tapped on the start card of this start sheet */
    bool tip_hold;             /* a tips setting was changed here: keep it for a few seconds, a state on its way still has the old one */
    bool tip_on_local;
    uint16_t tip_hidden_local;
    uint32_t tip_hold_at;
} FT EXT_RAM_BSS_ATTR; /* PSRAM: internal RAM is scarce, see LESSONS.md */

enum { PK_LIB, PK_PF, PK_QUEUE, PK_TL, PK_OBJ, PK_DEV, PK_TV };
#define SH_FEAT 99

static void f_get(int what) { if (G.cb.fetch) G.cb.fetch(what, G.cb.user); }
static void f_post(int what, const char *body) { if (G.cb.post) G.cb.post(what, body ? body : "", G.cb.user); }
static void f_sheet(int kind) {
    FT.sheet = kind;
    FT.sheet_rev++;
    G.sheet = kind ? SH_FEAT : SH_NONE;
    G.rev++;
    render(true);
}
static void f_close(void) { f_sheet(F_SHEET_NONE); }

static void f_confirm(const char *t, const char *b, const char *ok, bool dng, int act_id, int arg) {
    snprintf(FT.conf_t, sizeof FT.conf_t, "%s", t);
    snprintf(FT.conf_b, sizeof FT.conf_b, "%s", b);
    snprintf(FT.conf_ok, sizeof FT.conf_ok, "%s", ok);
    FT.conf_dng = dng;
    FT.conf_act = act_id;
    FT.conf_arg = arg;
    f_sheet(F_SHEET_CONFIRM);
}

/* ---------- small drawing helpers ---------- */

static lv_obj_t *f_row(lv_obj_t *r, int y, int h) { return card(r, PADX, y, PW, h); }
static int f_tip_card(lv_obj_t *c, int y); /* print tips, below */
static void f_tip_sheet(lv_obj_t *c);

/* "< 1 / 2 >" at the right of a header; pages is how many pages the list has. */
static void f_pager(lv_obj_t *r, int x, int key, int pages) {
    if (pages < 2) return;
    char t[40];
    snprintf(t, sizeof t, "%d / %d", FT.pg[key] + 1, pages);
    btn(r, x, 24, 88, 88, LV_SYMBOL_LEFT, 30, K_ICON, A_F, F_PG, key * 2);
    lab(r, t, 30, P.dim, x + 88, 24 + 28, 110, LV_TEXT_ALIGN_CENTER);
    btn(r, x + 198, 24, 88, 88, LV_SYMBOL_RIGHT, 30, K_ICON, A_F, F_PG, key * 2 + 1);
}

static int f_pages(int n, int per) { return n < 1 ? 1 : (n + per - 1) / per; }

static void f_page_clamp(int key, int n, int per) {
    int pages = f_pages(n, per);
    if (FT.pg[key] >= pages) FT.pg[key] = pages - 1;
    if (FT.pg[key] < 0) FT.pg[key] = 0;
}

static lv_color_t f_hex(const char *c) {
    if (!c || c[0] != '#' || strlen(c) < 7) return hx(0x888888);
    return hx((uint32_t)strtoul(c + 1, NULL, 16));
}

static void f_loading(lv_obj_t *r, const char *t) { lab(r, t, 32, P.dim, PADX + 8, 150, PW - 16, LV_TEXT_ALIGN_LEFT); }

/* ---------- the printer and server screen ---------- */

#define KVS 56 /* the height of one key and value row */
static void f_kv(lv_obj_t *c, int i, const char *k, const char *v, lv_color_t vc) {
    lv_obj_update_layout(c);
    int cw = lv_obj_get_width(c), kw = paddy_ui_text_width(k, 26) + 24, vw = cw - 26 - 26 - kw;
    lab(c, k, 26, P.dim, 26, 14 + i * KVS + 2, kw, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *vl = lab(c, v, 28, vc, 26 + kw, 14 + i * KVS, vw, LV_TEXT_ALIGN_RIGHT);
    lv_label_set_long_mode(vl, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_add_flag(vl, LV_OBJ_FLAG_USER_1);
}

static void feat_build_network(lv_obj_t *r) {
    top_sub(r, "Printer & server", false);
    lv_obj_t *p = card(r, PADX, 128, HW, 5 * KVS + 28);
    char nm[96], fw[64];
    if (G.st.name[0] && strcmp(G.st.name, G.st.model) != 0) snprintf(nm, sizeof nm, "%s (%s)", G.st.name, G.st.model);
    else snprintf(nm, sizeof nm, "%s", G.st.name[0] ? G.st.name : "-");
    f_kv(p, 0, "Printer", nm, P.text);
    f_kv(p, 1, "Status", online_ok() ? "Connected" : "Not connected", online_ok() ? P.ok : P.err);
    if (G.st.firmware_new[0]) { /* a newer printer firmware is available */
        snprintf(fw, sizeof fw, "%s  (update %s)", G.st.firmware[0] ? G.st.firmware : "-", G.st.firmware_new);
        f_kv(p, 2, "Firmware", fw, P.warn);
    } else {
        f_kv(p, 2, "Firmware", G.st.firmware[0] ? G.st.firmware : "-", P.text);
    }
    f_kv(p, 3, "Wi-Fi signal", G.st.wifi[0] ? G.st.wifi : "-", P.text);
    f_kv(p, 4, "Model", G.st.model[0] ? G.st.model : "-", P.text);
    if (!FT.server.loaded && (FT.srv_asked == 0 || lv_tick_elaps(FT.srv_asked) > 3000)) { /* arrived here without the details: ask once every 3 s until they come */
        FT.srv_asked = lv_tick_get();
        f_get(PADDY_API_SERVER);
    }
    lv_obj_t *s = card(r, PADX + HW + 24, 128, HW, 5 * KVS + 28);
    char up[32], dv[12];
    const paddy_server_t *sv = &FT.server;
    if (sv->loaded) paddy_uptime_text(up, sizeof up, sv->uptime);
    snprintf(dv, sizeof dv, "%d", sv->devices);
    f_kv(s, 0, "Version", sv->loaded ? sv->version : "-", P.text);
    f_kv(s, 1, "Running for", sv->loaded ? up : "-", P.text);
    f_kv(s, 2, "Address", sv->url[0] ? sv->url : (G.server_label[0] ? G.server_label : "-"), P.text);
    f_kv(s, 3, "Secure (https)", sv->loaded ? (sv->https ? "Yes" : "No") : "-", P.text);
    f_kv(s, 4, "Signed in", sv->loaded ? dv : "-", P.text);
    int y = 128 + 5 * KVS + 28 + 20;
    btn(r, PADX, y, HW, 88, "Change Wi-Fi or server", 30, K_NORM, A_SETUP, 0, 0);
    btn(r, PADX + HW + 24, y, HW, 88, "Sign out this screen", 30, K_DNG, A_ASK, C_SIGNOUT, 0);
    /* the Tab5's own software, updated from this server over the home network (ota.c) */
    lv_obj_t *u = card(r, PADX, y + 88 + 18, PW, 88);
    char ut[120];
    if (G.ota.state == PADDY_OTA_LOADING) snprintf(ut, sizeof ut, "Downloading... %d%%", G.ota.pct);
    else snprintf(ut, sizeof ut, "%s", G.ota.text[0] ? G.ota.text : "Tab5 software");
    lab(u, "Tab5 software", 26, P.dim, 28, 6, 400, LV_TEXT_ALIGN_LEFT);
    lab(u, ut, 28, G.ota.state == PADDY_OTA_FAILED ? P.err : (G.ota.state == PADDY_OTA_CURRENT ? P.ok : P.text), 28, 42, PW - 28 - 300 - 28 - 28, LV_TEXT_ALIGN_LEFT);
    if (!G.view && G.ota.state != PADDY_OTA_CHECKING && G.ota.state != PADDY_OTA_LOADING && G.ota.state != PADDY_OTA_RESTART) {
        if (G.ota.state == PADDY_OTA_AVAILABLE) btn(u, PW - 28 - 300, 0, 300, 88, "Install", 30, K_PRI, A_OTA, 1, 0);
        else btn(u, PW - 28 - 300, 0, 300, 88, "Check for update", 28, K_NORM, A_OTA, 0, 0);
    }
    lab(r, "Unofficial. Not endorsed by Bambu Lab.", 26, P.dim, PADX + 8, y + 88 + 18 + 88 + 2, PW - 16, LV_TEXT_ALIGN_LEFT);
}

/* ---------- connection info, the printer picker, printer details ---------- */

static const char *f_signal_word(int rssi) {
    return rssi >= -55 ? "Strong" : rssi >= -67 ? "Good" : rssi >= -78 ? "Fair" : "Weak";
}

static void feat_build_wifi(lv_obj_t *r) {
    top_sub(r, "Connection", false);
    {   /* the health in plain words, in the color of the icon */
        int hh = net_health();
        lab(r, net_health_words(), 32, hh == 0 ? P.ok : hh == 1 ? P.warn : P.err, 500, 44, 640, LV_TEXT_ALIGN_RIGHT);
    }
    lv_obj_t *p = card(r, PADX, 128, HW, 5 * KVS + 28);
    char sig[48];
    if (G.net.ssid[0]) snprintf(sig, sizeof sig, "%s (%d dBm)", f_signal_word(G.net.rssi), G.net.rssi);
    else snprintf(sig, sizeof sig, "-");
    f_kv(p, 0, "Wi-Fi", G.net.ssid[0] ? G.net.ssid : "-", P.text);
    f_kv(p, 1, "Signal", sig, G.net.ssid[0] && G.net.rssi < -78 ? P.warn : P.text);
    f_kv(p, 2, "Address", G.net.ip[0] ? G.net.ip : "-", P.text);
    f_kv(p, 3, "Paddy server", FT.server.url[0] ? FT.server.url : (G.server_label[0] ? G.server_label : "-"), P.text);
    char up[40] = "-";
    if (G.link_up_at > 0 && now_s() >= G.link_up_at) paddy_ago(up, sizeof up, G.link_up_at, now_s());
    f_kv(p, 4, "Last reconnect", G.link == PADDY_LINK_LIVE ? up : "Not connected", G.link == PADDY_LINK_LIVE ? P.ok : P.err);
    lv_obj_t *q = card(r, PADX + HW + 24, 128, HW, 5 * KVS + 28);
    const paddy_printer_t *pr = FT.printers.count > 0 ? &FT.printers.items[G.printer_sel < FT.printers.count ? G.printer_sel : 0] : NULL;
    f_kv(q, 0, "Printer", G.st.online && !G.pr_pending ? "Connected" : G.pr_pending ? "Not answering" : "Not connected", G.st.online && !G.pr_pending ? P.ok : G.pr_pending ? P.warn : P.err);
    f_kv(q, 1, "Printer address", pr && pr->ip[0] ? pr->ip : "-", P.text);
    f_kv(q, 2, "Printer Wi-Fi", G.st.wifi[0] ? G.st.wifi : "-", P.text);
    char ls[40] = "-";
    if (G.st.last_seen > 0 && now_s() >= G.st.last_seen) paddy_ago(ls, sizeof ls, G.st.last_seen, now_s());
    f_kv(q, 3, "Last report", ls, P.text);
    f_kv(q, 4, "Server link", G.down_pending ? "Reconnecting" : G.link == PADDY_LINK_LIVE ? "Connected" : G.link == PADDY_LINK_401 ? "Needs sign-in" : "Not connected", G.link == PADDY_LINK_LIVE && !G.down_pending ? P.ok : G.down_pending ? P.warn : P.err);
    int y = 128 + 5 * KVS + 28 + 20;
    btn(r, PADX, y, HW, 88, "Printer details", 30, K_NORM, A_GO, S_PRINTER, 0);
    btn(r, PADX + HW + 24, y, HW, 88, "Change Wi-Fi or server", 30, K_NORM, A_SETUP, 0, 0);
}

static void feat_build_printers(lv_obj_t *r) {
    top_sub(r, "Printers", false);
    const paddy_printers_t *pl = &FT.printers;
    if (!pl->loaded) { f_loading(r, "Loading..."); return; }
    for (int i = 0; i < pl->count; i++) {
        const paddy_printer_t *pr = &pl->items[i];
        bool sel = i == G.printer_sel || pl->count == 1;
        lv_obj_t *c = btn(r, PADX, 128 + i * 114, PW, 96, NULL, 0, K_ICON, A_F, F_PRINTER_PICK, i);
        lv_obj_set_style_bg_color(c, sel ? P.card2 : P.card, 0);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(c, 28, 0);
        dot(c, 30, 33, 28, pr->online ? P.ok : P.err);
        char sub[96];
        snprintf(sub, sizeof sub, "%s%s%s%s%s", pr->model, pr->tail[0] ? "  |  serial ends " : "", pr->tail, pr->ip[0] ? "  |  " : "", pr->ip);
        lv_obj_t *pn = lab(c, pr->name[0] ? pr->name : pr->model, 34, P.text, 84, 10, PW - 84 - 260 - 56, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(pn, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(pn, LV_OBJ_FLAG_USER_1);
        lv_obj_t *ps = lab(c, sub, 26, P.dim, 84, 54, PW - 84 - 260 - 56, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(ps, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(ps, LV_OBJ_FLAG_USER_1);
        lab(c, sel ? "Selected  " LV_SYMBOL_RIGHT : "Select", 28, sel ? acct() : P.dim, PW - 28 - 260, 30, 260, LV_TEXT_ALIGN_RIGHT);
    }
    if (pl->count <= 1) labw(r, "Paddy talks to one printer. Tap it for its details.", 26, P.dim, PADX + 8, 128 + 114 + 4, PW - 16);
}

static void feat_build_printer(lv_obj_t *r) {
    top_sub(r, "Printer details", false);
    const paddy_printers_t *pl = &FT.printers;
    const paddy_printer_t *pr = pl->count > 0 ? &pl->items[G.printer_sel < pl->count ? G.printer_sel : 0] : NULL;
    lv_obj_t *p = card(r, PADX, 128, HW, 5 * KVS + 28);
    f_kv(p, 0, "Name", pr && pr->name[0] ? pr->name : (G.st.name[0] ? G.st.name : "-"), P.text);
    f_kv(p, 1, "Model", pr && pr->model[0] ? pr->model : (G.st.model[0] ? G.st.model : "-"), P.text);
    char sn[16];
    snprintf(sn, sizeof sn, "...%s", pr && pr->tail[0] ? pr->tail : "-");
    f_kv(p, 2, "Serial", sn, P.text);
    f_kv(p, 3, "Address", pr && pr->ip[0] ? pr->ip : "-", P.text);
    char fw[64];
    if (G.st.firmware_new[0]) snprintf(fw, sizeof fw, "%s  (update %s)", G.st.firmware[0] ? G.st.firmware : "-", G.st.firmware_new);
    else snprintf(fw, sizeof fw, "%s", G.st.firmware[0] ? G.st.firmware : "-");
    f_kv(p, 4, "Firmware", fw, G.st.firmware_new[0] ? P.warn : P.text);
    lv_obj_t *q = card(r, PADX + HW + 24, 128, HW, 5 * KVS + 28);
    char st[40], nz[40], wf[24];
    snprintf(st, sizeof st, "%s", !online_ok() ? "Not connected" : G.v.mode == PADDY_MODE_IDLE ? "Ready" : G.v.mode == PADDY_MODE_PRINTING ? "Printing" : G.v.mode == PADDY_MODE_PAUSED ? "Paused" : G.v.mode == PADDY_MODE_DONE ? "Finished" : G.v.mode == PADDY_MODE_FAILED ? "Failed" : "Busy");
    if (G.st.nozzle_mm > 0) snprintf(nz, sizeof nz, "%.1f mm", G.st.nozzle_mm);
    else snprintf(nz, sizeof nz, "-");
    snprintf(wf, sizeof wf, "%s", G.st.wifi[0] ? G.st.wifi : "-");
    f_kv(q, 0, "State", st, online_ok() ? P.ok : P.err);
    f_kv(q, 1, "Nozzle", nz, P.text);
    f_kv(q, 2, "Wi-Fi signal", wf, P.text);
    f_kv(q, 3, "Light", G.st.light ? "On" : "Off", P.text);
    f_kv(q, 4, "AMS slots", G.st.tray_count > 0 ? "Yes" : "No", P.text);
    int y = 128 + 5 * KVS + 28 + 20;
    btn(r, PADX, y, HW, 88, "All printers", 30, K_NORM, A_GO, S_PRINTERS, 0);
    btn(r, PADX + HW + 24, y, HW, 88, "Connection info", 30, K_NORM, A_GO, S_WIFI, 0);
}

/* ---------- costs and timelapse ---------- */

static void f_stepper_row(lv_obj_t *r, int x, int y, int w, const char *name, const char *val, int field) {
    lv_obj_t *c = card(r, x, y, w, 128);
    lab(c, name, 26, P.dim, 24, 4, w - 48, LV_TEXT_ALIGN_LEFT);
    btn(c, 24, 38, 88, 88, LV_SYMBOL_MINUS, 34, K_NORM, A_F, F_COSTS_STEP, field * 2);
    lab(c, val, 40, P.text, 24 + 88, 62, w - 48 - 176, LV_TEXT_ALIGN_CENTER);
    btn(c, w - 24 - 88, 38, 88, 88, LV_SYMBOL_PLUS, 34, K_NORM, A_F, F_COSTS_STEP, field * 2 + 1);
}

static void feat_build_costs(lv_obj_t *r) {
    top_sub(r, "Costs & timelapse", false);
    const paddy_costs_t *c = &FT.costs;
    if (!c->loaded) { f_loading(r, "Loading..."); return; }
    char t[32];
    const int rx = PADX + HW + 24;
    paddy_money_text(t, sizeof t, c->currency, c->price_kg);
    f_stepper_row(r, PADX, 120, HW, "Filament per kg", t, 0);
    paddy_money_text(t, sizeof t, c->currency, c->kwh);
    f_stepper_row(r, PADX, 266, HW, "Power per kWh", t, 1);
    snprintf(t, sizeof t, "%d W", (int)c->watts);
    f_stepper_row(r, PADX, 412, HW, "Printer watts", t, 2);
    lv_obj_t *cu = card(r, rx, 120, HW, 128);
    lab(cu, "Currency", 26, P.dim, 24, 4, 300, LV_TEXT_ALIGN_LEFT);
    static const char *sym[3] = {"$", "\xE2\x82\xAC", "\xC2\xA3"};
    const int cw3 = (HW - 48 - 2 * 28) / 3;
    for (int i = 0; i < 3; i++) btn(cu, 24 + i * (cw3 + 28), 38, cw3, 88, sym[i], 34, !strcmp(c->currency, sym[i]) ? K_SEL : K_NORM, A_F, F_COSTS_CUR, i);
    lv_obj_t *tl = card(r, rx, 266, HW, 128);
    lab(tl, "Record timelapses", 26, P.dim, 24, 4, 300, LV_TEXT_ALIGN_LEFT);
    btn(tl, 24, 38, HW - 48, 88, c->timelapse ? "On" : "Off", 34, c->timelapse ? K_SEL : K_NORM, A_F, F_COSTS_TL, 0);
    /* the server turns the light off when nothing has printed for a while */
    lv_obj_t *lo = card(r, PADX, 558, PW, 130);
    lab(lo, "Turn the light off after", 26, P.dim, 24, 4, 500, LV_TEXT_ALIGN_LEFT);
    static const int lm[6] = {1, 5, 10, 15, 30, 0};
    static const char *ln[6] = {"1 min", "5 min", "10 min", "15 min", "30 min", "Never"};
    const int lw = (PW - 48 - 5 * 28) / 6;
    for (int i = 0; i < 6; i++) {
        bool sel = lm[i] == 0 ? !c->light_off : (c->light_off && c->light_min == lm[i]);
        btn(lo, 24 + i * (lw + 28), 36, lw, 88, ln[i], 24, sel ? K_SEL : K_NORM, A_F, F_COSTS_LIGHT, lm[i]);
    }
}

/* ---------- queue ---------- */

#define Q_PER 4

static void feat_build_queue(lv_obj_t *r) {
    const paddy_queue_t *q = &FT.queue;
    f_page_clamp(PK_QUEUE, q->count, Q_PER);
    top_sub(r, "Queue", false);
    f_pager(r, PGX, PK_QUEUE, f_pages(q->count, Q_PER));
    if (!q->loaded) { f_loading(r, "Loading..."); return; }
    if (q->count == 0) {
        lab(r, "Nothing waiting. Open a file in the library and tap Queue.", 32, P.dim, PADX + 8, 150, PW - 16, LV_TEXT_ALIGN_LEFT);
    }
    int from = FT.pg[PK_QUEUE] * Q_PER;
    for (int i = 0; i < Q_PER && from + i < q->count; i++) {
        const paddy_qitem_t *it = &q->items[from + i];
        lv_obj_t *c = f_row(r, 128 + i * 114, 96);
        char nm[64], sub[80];
        paddy_title_text(it->name, nm, sizeof nm);
        if (it->start_at) {
            int h, m;
            paddy_local_hm(it->start_at, G.pf.tz_min, &h, &m);
            snprintf(sub, sizeof sub, "Starts at %02d:%02d%s%s", h, m, it->by[0] ? " | " : "", it->by);
        } else {
            snprintf(sub, sizeof sub, "Waiting%s%s", it->by[0] ? " | " : "", it->by);
        }
        lab(c, nm, 34, P.text, 26, 10, PW - 26 - 190 - 28 - 96 - 26 - 26, LV_TEXT_ALIGN_LEFT);
        lab(c, sub, 26, P.dim, 26, 56, PW - 26 - 190 - 28 - 96 - 26 - 26, LV_TEXT_ALIGN_LEFT);
        cbtn(c, PW - 26 - 190 - 28 - 96, 4, 190, 88, "Start", 32, K_PRI, A_F, F_QSTART, from + i);
        cbtn(c, PW - 26 - 96, 4, 96, 88, LV_SYMBOL_CLOSE, 30, K_NORM, A_F, F_QREMOVE, from + i);
    }
    labw(r, "Nothing starts by itself. Paddy asks if the plate is clear.", 26, P.dim, PADX + 8, 128 + Q_PER * 114 + 4, PW - 16);
}

/* ---------- library ---------- */

#define LIB_PER 6
#define PF_PER 4

static void f_dots(lv_obj_t *c, const paddy_plate_t *p, int x, int y) {
    for (int i = 0; i < p->fil_count; i++) {
        lv_obj_t *d = dot(c, x + i * 34, y, 26, f_hex(p->fil[i].color));
        lv_obj_set_style_border_width(d, 2, 0);
        lv_obj_set_style_border_color(d, P.line, 0);
    }
}

/* the plate's picture in a rounded square, when it has arrived; the filament dots say the rest */
static void f_pic(lv_obj_t *p, const char *file, int plate, int x, int y, int sz) {
    const lv_image_dsc_t *pic = thumb_get(file, plate);
    if (!pic) return;
    lv_obj_t *c = box(p, x, y, sz, sz, hx(0x15171a), 16);
    lv_obj_set_style_clip_corner(c, true, 0);
    lv_obj_t *img = lv_image_create(c);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
    place_img(img, pic, sz, sz, false);
}

static void feat_build_library(lv_obj_t *r) {
    top_sub(r, "Print", false);
    btn(r, PADX, 128, 270, 80, "Library", 32, FT.tab == 0 ? K_SEL : K_NORM, A_F, F_LIB_TAB, 0);
    btn(r, PADX + 298, 128, 330, 80, "On the printer", 32, FT.tab == 1 ? K_SEL : K_NORM, A_F, F_LIB_TAB, 1);
    btn(r, PADX + 656, 128, 200, 80, "Find more", 30, K_NORM, A_GO, S_FIND, 0);
    if (FT.lib.loaded && FT.lib.count > 0) { /* a small QR for the phone page; the empty page has a big one */
        char su[120];
        find_send_url(su, sizeof su);
        (void)su; /* the phone page's QR is on the empty page and in Find more */
    }
    if (FT.tab == 0) {
        const paddy_library_t *l = &FT.lib;
        f_page_clamp(PK_LIB, l->count, LIB_PER);
        f_pager(r, PGX, PK_LIB, f_pages(l->count, LIB_PER));
        if (!l->loaded) { f_loading(r, "Loading..."); lv_obj_move_to_index(lv_obj_get_child(r, -1), -1); return; }
        if (l->count == 0) {
            help_sync();
            char su[120];
            find_send_url(su, sizeof su);
            const lv_image_dsc_t *ep = pose_get(POSE_EMPTY);
            if (ep) pose_img(r, ep, PADX, 224, 160, true); /* the shrugging mascot beside the heading */
            paddy_guide_ui_empty(r, 236, su, ep ? 176 : 0); /* four ways to add a file, and a QR for the phone page */
            return;
        }
        int from = FT.pg[PK_LIB] * LIB_PER, w = (PW - 28) / 2, th = 136;
        for (int i = 0; i < LIB_PER && from + i < l->count; i++) {
            const paddy_file_t *f = &l->files[from + i];
            int x = PADX + (i % 2) * (w + 28), y = 224 + (i / 2) * (th + 28);
            lv_obj_t *b = btn(r, x, y, w, th, NULL, 0, K_ICON, A_F, F_OPEN_FILE, from + i);
            char nm[64], ln[80];
            paddy_title_text(f->name, nm, sizeof nm);
            paddy_file_line(f, G.hist.ratio, G.hist.samples, ln, sizeof ln);
            lv_obj_t *fn = lab(b, nm, 32, P.text, 22, 14, w - 44 - 100, LV_TEXT_ALIGN_LEFT);
            lv_label_set_long_mode(fn, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_add_flag(fn, LV_OBJ_FLAG_USER_1);
            lab(b, ln, 26, f->error[0] ? P.warn : P.dim, 22, 58, w - 44 - 100, LV_TEXT_ALIGN_LEFT);
            if (f->plate_count > 0) {
                f_dots(b, &f->plates[0], 22, 96);
                f_pic(b, f->name, f->plates[0].index, w - 22 - 92, 22, 92);
            }
            else lab(b, "Export it as .gcode.3mf.", 26, P.dim, 22, 96, w - 44, LV_TEXT_ALIGN_LEFT);
        }
    } else {
        f_page_clamp(PK_PF, FT.pf_n, PF_PER);
        f_pager(r, PGX, PK_PF, f_pages(FT.pf_n, PF_PER));
        if (FT.pf_n < 0) { f_loading(r, "Loading..."); return; }
        if (FT.pf_n == 0) {
            lab(r, "No .3mf files on the printer.", 32, P.dim, PADX + 8, 240, PW - 16, LV_TEXT_ALIGN_LEFT);
            return;
        }
        int from = FT.pg[PK_PF] * PF_PER;
        for (int i = 0; i < PF_PER && from + i < FT.pf_n; i++) {
            lv_obj_t *c = f_row(r, 224 + i * 108, 96);
            char nm[64], sz[24];
            paddy_title_text(FT.pf[from + i].name, nm, sizeof nm);
            snprintf(sz, sizeof sz, "%d MB", (int)((FT.pf[from + i].size + 524288) / 1048576));
            lab(c, nm, 34, P.text, 26, 10, 800, LV_TEXT_ALIGN_LEFT);
            lab(c, sz, 26, P.dim, 26, 56, 300, LV_TEXT_ALIGN_LEFT);
            cbtn(c, PW - 26 - 190, 8, 190, 80, "Print", 32, K_PRI, A_F, F_PFSTART, from + i);
        }
    }
}

static const paddy_file_t *f_file(void) { return FT.st.file >= 0 && FT.st.file < FT.lib.count ? &FT.lib.files[FT.st.file] : NULL; }
static const paddy_plate_t *f_plate(void) {
    const paddy_file_t *f = f_file();
    return f && FT.st.plate >= 0 && FT.st.plate < f->plate_count ? &f->plates[FT.st.plate] : NULL;
}

static void feat_build_file(lv_obj_t *r) {
    const paddy_file_t *f = f_file();
    const paddy_plate_t *p = f_plate();
    char nm[64] = "Print";
    if (f) paddy_title_text(f->name, nm, sizeof nm);
    top_sub(r, nm, false);
    if (!f || !p) {
        lab(r, f && f->error[0] ? f->error : "That file is not in the library.", 30, P.dim, PADX + 8, 150, PW - 16, LV_TEXT_ALIGN_LEFT);
        return;
    }
    char ln[96], cost[96], d[24];
    int secs = G.hist.samples >= 3 ? (int)(p->seconds * G.hist.ratio + 0.5) : p->seconds;
    snprintf(d, sizeof d, "%d h %02d m", (secs + 30) / 60 / 60, (secs + 30) / 60 % 60);
    if ((secs + 30) / 60 < 60) snprintf(d, sizeof d, "%d min", (secs + 30) / 60);
    snprintf(ln, sizeof ln, "%s  |  %d g", d, (int)(p->grams + 0.5));
    lab(r, ln, 40, P.text, PADX + 8, 124, PW - 16, LV_TEXT_ALIGN_LEFT);
    paddy_cost_text(&FT.costs, p, G.hist.ratio, G.hist.samples, cost, sizeof cost);
    if (cost[0]) lab(r, cost, 26, P.dim, PADX + 8, 176, PW - 16, LV_TEXT_ALIGN_LEFT);
    {
        paddy_guide_facts_t gf;
        guide_facts(&gf);
        help_sync();
        paddy_guide_ui_hint(r, 600, 112, 636, &gf); /* the Check step: plate, filament, then Start */
    }
    int y = 212;
    if (f->plate_count > 1) {
        for (int i = 0; i < f->plate_count; i++) {
            char t[16];
            snprintf(t, sizeof t, "Plate %d", f->plates[i].index);
            btn(r, PADX + i * 196, y, 180, 80, t, 30, FT.st.plate == i ? K_SEL : K_NORM, A_F, F_PLATE_SEL, i);
        }
        y += 92;
    }
    int ntray = G.st.tray_count > 8 ? 8 : G.st.tray_count;
    if (ntray <= 4) f_pic(r, f->name, p->index, 1280 - PADX - 168, 212, 160); /* room beside the slot buttons */
    for (int i = 0; i < p->fil_count; i++) {
        char t[48];
        snprintf(t, sizeof t, "%s  %d g", p->fil[i].type[0] ? p->fil[i].type : "?", (int)(p->fil[i].used_g + 0.5));
        dot(r, PADX + 4, y + 26, 30, f_hex(p->fil[i].color));
        lab(r, t, 30, P.text, PADX + 46, y + 22, 250, LV_TEXT_ALIGN_LEFT);
        int bx = PADX + 300;
        for (int k = 0; k < ntray; k++) {
            char s[8];
            snprintf(s, sizeof s, "%d", k + 1);
            bool sel = FT.st.use_ams && FT.st.ams[i] == G.st.trays[k].unit * 4 + G.st.trays[k].slot;
            lv_obj_t *b = btn(r, bx + k * 92, y, 84, 80, s, 32, sel ? K_SEL : K_NORM, A_F, F_MAP, i * 100 + k);
            lv_obj_t *tdot = dot(b, 8, 8, 18, f_hex(G.st.trays[k].color));
            (void)tdot;
        }
        if (p->fil_count == 1) btn(r, bx + ntray * 92 + 8, y, 150, 80, "Holder", 28, !FT.st.use_ams ? K_SEL : K_NORM, A_F, F_MAP, 9999);
        y += 90;
    }
    static const char *on[4] = {"Level bed", "Flow cal.", "Vibration", "Timelapse"};
    bool ov[4] = {FT.st.level, FT.st.flow, FT.st.vibration, FT.st.timelapse};
    for (int i = 0; i < 4; i++) btn(r, PADX + i * 232, y, 220, 80, on[i], 28, ov[i] ? K_SEL : K_NORM, A_F, F_OPT, i);
    int by = 720 - 32 - 96;
    cbtn(r, PADX, by, 456, 96, LV_SYMBOL_PLAY "  Start print", 34, K_PRI, A_F, F_START, 0);
    cbtn(r, PADX + 476, by, 330, 96, "Queue", 34, K_NORM, A_F, F_QUEUE_ADD, 0);
    cbtn(r, PADX + 826, by, 150, 96, LV_SYMBOL_TRASH, 34, K_DNG, A_F, F_LIBDEL, 0);
}

/* ---------- skip objects ---------- */

#define OBJ_PER 5

static void feat_build_objects(lv_obj_t *r) {
    const paddy_objects_t *o = &FT.obj;
    top_sub(r, "Skip objects", false);
    if (!o->loaded) { f_loading(r, "Loading..."); return; }
    if (!o->found || o->count == 0) {
        labw(r, "Paddy does not have this print's file, so it cannot show what is on the plate. Add the file to the library before you start a print to skip objects.", 32, P.dim, PADX + 8, 150, PW - 16);
        return;
    }
    f_page_clamp(PK_OBJ, o->count, OBJ_PER);
    f_pager(r, PGX, PK_OBJ, f_pages(o->count, OBJ_PER));
    /* the plate: each object is a box the size and place it has in the file; tap one to pick it */
    int pw = 500, ph = pw * o->image_h / o->image_w;
    if (ph > 400) { ph = 400; pw = ph * o->image_w / o->image_h; }
    lv_obj_t *plate = box(r, PADX, 128, pw, ph, hx(0x15171a), 20);
    for (int i = 0; i < o->count; i++) {
        const paddy_obj_t *ob = &o->objs[i];
        if (!ob->has_box) continue;
        int x = (int)(ob->box[0] * pw / o->image_w), y = (int)(ob->box[1] * ph / o->image_h);
        int w = (int)((ob->box[2] - ob->box[0]) * pw / o->image_w), h = (int)((ob->box[3] - ob->box[1]) * ph / o->image_h);
        if (w < 40) w = 40;
        if (h < 40) h = 40;
        lv_color_t c = ob->skipped ? P.err : FT.objsel[i] ? P.warn : P.acc;
        lv_obj_t *b = btn(plate, x, y, w, h, ob->skipped ? LV_SYMBOL_CLOSE : "", 30, K_NORM, A_F, F_OBJ_TOGGLE, i);
        lv_obj_set_style_bg_color(b, c, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_60, 0);
        lv_obj_set_style_border_width(b, 3, 0);
        lv_obj_set_style_border_color(b, c, 0);
        lv_obj_set_style_radius(b, 8, 0);
        if (ob->skipped) disable(b);
    }
    int from = FT.pg[PK_OBJ] * OBJ_PER;
    int sel = 0;
    for (int i = 0; i < o->count; i++) sel += FT.objsel[i] && !o->objs[i].skipped;
    for (int i = 0; i < OBJ_PER && from + i < o->count; i++) {
        const paddy_obj_t *ob = &o->objs[from + i];
        char t[48];
        snprintf(t, sizeof t, "%s%s", ob->name[0] ? ob->name : "Object", ob->skipped ? " (skipped)" : "");
        lv_obj_t *b = btn(r, PADX + pw + 28, 128 + i * 98, PW - pw - 28, 80, t, 30, ob->skipped ? K_DNG : FT.objsel[from + i] ? K_SEL : K_NORM, A_F, F_OBJ_TOGGLE, from + i);
        if (ob->skipped) disable(b);
    }
    char t[40];
    snprintf(t, sizeof t, LV_SYMBOL_CLOSE "  Skip %d selected", sel);
    lv_obj_t *s = cbtn(r, PADX, 720 - 24 - 88, PW, 88, sel ? t : LV_SYMBOL_CLOSE "  Skip selected", 34, K_DNG, A_F, F_OBJ_SKIP, 0);
    if (!sel) disable(s);
}

/* ---------- timelapse ---------- */

#define TL_PER 4

#define TV_PER 3

/* the printer's own videos: what the server said about the last fetch, and the saved ones (played in the web app) */
static void feat_build_videos(lv_obj_t *r) {
    f_page_clamp(PK_TV, FT.tv.n, TV_PER);
    f_pager(r, PGX, PK_TV, f_pages(FT.tv.n, TV_PER));
    btn(r, PADX + 476, 128, 250, 80, "Fetch now", 30, K_NORM, A_F, F_TV_SYNC, 0);
    if (FT.tv_state < 2) { f_loading(r, FT.tv_state == 3 ? "Could not load the videos. Check the server and try again." : "Loading..."); return; }
    bool bad = !strcmp(FT.tv.state, "nosd") || !strcmp(FT.tv.state, "error") || !strcmp(FT.tv.state, "off");
    labw(r, FT.tv.message[0] ? FT.tv.message : "Not checked yet.", 26, bad ? P.warn : P.dim, PADX + 8, 216, PW - 16);
    if (FT.tv.n == 0) {
        labw(r, "No saved videos yet. They appear here after a print ends.", 32, P.dim, PADX + 8, 330, PW - 16);
        return;
    }
    int from = FT.pg[PK_TV] * TV_PER;
    for (int i = 0; i < TV_PER && from + i < FT.tv.n; i++) {
        const paddy_tv_t *t = &FT.tv.v[from + i];
        lv_obj_t *c = f_row(r, 290 + i * 114, 96);
        char nm[64], sub[64];
        snprintf(nm, sizeof nm, "%s", t->name);
        char *dot = strrchr(nm, '.');
        if (dot) *dot = 0;
        snprintf(sub, sizeof sub, "%d MB  |  saved %.10s", (t->size_kb + 512) / 1024 > 0 ? (t->size_kb + 512) / 1024 : 1, t->when);
        lv_obj_t *vn = lab(c, nm, 32, P.text, 26, 10, PW - 26 - 190 - 28 - 26, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(vn, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(vn, LV_OBJ_FLAG_USER_1);
        lab(c, sub, 26, P.dim, 26, 56, 600, LV_TEXT_ALIGN_LEFT);
        cbtn(c, PW - 26 - 190, 4, 190, 88, "Delete", 30, K_DNG, A_F, F_TVDEL, from + i);
    }
    lab(r, "Play and save videos in the web app.", 26, P.dim, PADX + 8, 290 + TV_PER * 114 + 4, PW - 16, LV_TEXT_ALIGN_LEFT);
}

static void feat_build_timelapse(lv_obj_t *r) {
    top_sub(r, "Timelapse", false);
    btn(r, PADX, 128, 200, 80, "Pictures", 30, FT.tl_tab == 0 ? K_SEL : K_NORM, A_F, F_TL_TAB, 0);
    btn(r, PADX + 228, 128, 220, 80, "Printer videos", 28, FT.tl_tab == 1 ? K_SEL : K_NORM, A_F, F_TL_TAB, 1);
    if (FT.tl_tab == 1) { feat_build_videos(r); return; }
    f_page_clamp(PK_TL, FT.tl_n, TL_PER);
    f_pager(r, PGX, PK_TL, f_pages(FT.tl_n, TL_PER));
    if (FT.tl_state < 2) { f_loading(r, FT.tl_state == 3 ? "Could not load the recordings. Check the server and try again." : "Loading..."); return; }
    if (FT.tl_n == 0) {
        labw(r, "No timelapses yet. Turn on Record timelapses in Costs & timelapse.", 32, P.dim, PADX + 8, 240, PW - 16);
        return;
    }
    int from = FT.pg[PK_TL] * TL_PER;
    for (int i = 0; i < TL_PER && from + i < FT.tl_n; i++) {
        const paddy_tl_t *t = &FT.tl[from + i];
        lv_obj_t *c = f_row(r, 224 + i * 106, 88);
        char sub[48];
        snprintf(sub, sizeof sub, "%d pictures%s", t->frames, t->live ? " (recording)" : "");
        lv_obj_t *tn = lab(c, t->name, 34, P.text, 26, 8, PW - 26 - 190 - 28 - 26, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(tn, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(tn, LV_OBJ_FLAG_USER_1);
        lab(c, sub, 26, P.dim, 26, 50, 500, LV_TEXT_ALIGN_LEFT);
        cbtn(c, PW - 26 - 190, 0, 190, 88, "Delete", 30, K_DNG, A_F, F_TLDEL, from + i);
    }
    lab(r, "Play recordings in the web app.", 26, P.dim, PADX + 8, 224 + TL_PER * 106 + 2, PW - 16, LV_TEXT_ALIGN_LEFT);
}

/* ---------- signed-in screens ---------- */

static void f_ago(char *out, size_t n, int64_t t) {
    paddy_ago(out, n, t, now_s());
}

static void feat_build_devices(lv_obj_t *r) {
    top_sub(r, "Signed-in screens", false);
    int y = 128, rows = 0;
    for (int i = 0; i < FT.pend_n && rows < 4; i++, rows++, y += 176 + 18) { /* a screen asking to join: who, then three big buttons */
        const paddy_pending_t *p = &FT.pend[i];
        lv_obj_t *c = f_row(r, y, 176);
        lv_obj_set_style_bg_color(c, P.warnbg, 0);
        char t[80], s[80];
        snprintf(t, sizeof t, "%s wants to join", p->name);
        snprintf(s, sizeof s, "Code %s from %s", p->code, p->ip);
        lab(c, t, 30, P.text, 24, 6, PW - 48, LV_TEXT_ALIGN_LEFT);
        lab(c, s, 26, P.dim, 24, 44, PW - 48, LV_TEXT_ALIGN_LEFT);
        const int bw3 = (PW - 48 - 2 * 28) / 3;
        cbtn(c, 24, 80, bw3, 88, "Deny", 28, K_NORM, A_F, F_DENY, i);
        cbtn(c, 24 + bw3 + 28, 80, bw3, 88, "View only", 28, K_NORM, A_F, F_APPROVE_VIEW, i);
        cbtn(c, 24 + 2 * (bw3 + 28), 80, bw3, 88, "Approve", 30, K_PRI, A_F, F_APPROVE, i);
    }
    if (FT.dev_n == 0 && FT.pend_n == 0) f_loading(r, "Loading...");
    for (int i = 0; i < FT.dev_n && rows < 5 && y < 520; i++, rows++, y += 110) {
        const paddy_dev_t *d = &FT.dev[i];
        lv_obj_t *c = f_row(r, y, 92);
        char s[96], ago[32];
        f_ago(ago, sizeof ago, d->last_seen);
        snprintf(s, sizeof s, "%s%sLast used %s", d->current ? "This screen  |  " : "", d->view ? "View only, " : "", ago);
        const bool role = !d->current && !G.view;
        const int bwr = 220, textw = PW - 24 - (role ? bwr + 28 : 0) - 24 - bwr - 28;
        lv_obj_t *dn = lab(c, d->name, 30, P.text, 24, 8, textw, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(dn, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(dn, LV_OBJ_FLAG_USER_1);
        lv_obj_t *dl = lab(c, s, 24, d->current ? acct() : P.dim, 24, 50, textw, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(dl, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(dl, LV_OBJ_FLAG_USER_1);
        if (role) cbtn(c, PW - 24 - bwr - 28 - bwr, 2, bwr, 88, d->view ? "Give control" : "View only", 26, K_NORM, A_F, F_ROLE, i);
        cbtn(c, PW - 24 - bwr, 2, bwr, 88, d->current ? "Sign out" : "Remove", 28, d->current ? K_NORM : K_DNG, A_F, F_DEVDEL, i);
    }
}

/* ---------- alert people ---------- */

#define PPL_PER 4

static void feat_build_people(lv_obj_t *r) {
    if (G.st.alerts_to[0]) { /* the owner set one address for every alert: nobody picks their own, nobody is asked per print */
        char t[80];
        top_sub(r, "Alerts", false);
        snprintf(t, sizeof t, "Every alert goes to %s", G.st.alerts_to);
        lab(r, t, 44, P.text, PADX + 8, 140, PW - 16, LV_TEXT_ALIGN_LEFT);
        lab(r, "One address for the whole house, set on the server. Nobody is asked per print. You get a failed print, filament that ran out, an AI Watch alert or pause, a safety alert and the printer going offline. A finished print sends nothing.", 30, P.dim, PADX + 8, 220, PW - 16, LV_TEXT_ALIGN_LEFT);
        btn(r, PADX, 720 - 24 - 88, PW, 88, "Send a test alert", 34, K_PRI, A_F, F_ALTEST, 0);
        return;
    }
    top_sub(r, "Alert people", false);
    int n = G.people_n;
    f_page_clamp(PK_DEV, n, PPL_PER);
    f_pager(r, PGX, PK_DEV, f_pages(n, PPL_PER));
    if (G.people_state < 2) { f_loading(r, G.people_state == 3 ? "Could not load the list. Check the server and try again." : "Loading..."); return; }
    if (n == 0) lab(r, "Nobody yet. Add a person to get alerts about prints.", 32, P.dim, PADX + 8, 150, PW - 16, LV_TEXT_ALIGN_LEFT);
    int from = FT.pg[PK_DEV] * PPL_PER;
    for (int i = 0; i < PPL_PER && from + i < n; i++) {
        const paddy_person_t *p = &G.people[from + i];
        lv_obj_t *c = f_row(r, 128 + i * 110, 92);
        char s[60];
        snprintf(s, sizeof s, "%s%s", p->methods ? "Phone alerts on" : "No phone alerts", p->always ? ", every print" : "");
        const int pbw = 190, ptw = PW - 24 - pbw - 28 - pbw - 28 - 24;
        lv_obj_t *pn = lab(c, p->name, 32, P.text, 24, 8, ptw, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(pn, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(pn, LV_OBJ_FLAG_USER_1);
        lv_obj_t *ps = lab(c, s, 24, P.dim, 24, 52, ptw, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(ps, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_flag(ps, LV_OBJ_FLAG_USER_1);
        btn(c, PW - 24 - pbw - 28 - pbw, 2, pbw, 88, "Send test", 26, K_NORM, A_F, F_PTEST, from + i);
        btn(c, PW - 24 - pbw, 2, pbw, 88, "Remove", 26, K_DNG, A_F, F_PREMOVE, from + i);
    }
    btn(r, PADX, 720 - 24 - 88, PW, 88, LV_SYMBOL_PLUS "  Add a person", 34, K_PRI, A_F, F_PADD, 0);
}

/* ---------- sheets ---------- */

static void f_start_sheet(lv_obj_t *c) {
    const paddy_file_t *f = f_file();
    char nm[64] = "this print", t[100];
    if (f) paddy_title_text(f->name, nm, sizeof nm);
    if (FT.pfile >= 0) paddy_title_text(FT.pf[FT.pfile].name, nm, sizeof nm);
    snprintf(t, sizeof t, "Start %s?", nm);
    lab(c, t, 46, P.text, 48, 28, 860, LV_TEXT_ALIGN_LEFT);
    lab(c, "Make sure the plate is clear.", 32, P.dim, 48, 92, 860, LV_TEXT_ALIGN_LEFT);
    /* the findings can be several sentences long: measure each, and make the card as tall as it needs */
    int y = 138;
    lv_obj_t *l;
    for (int i = 0; i < FT.chk.problems; i++) { l = labw(c, FT.chk.problem[i], 26, P.err, 48, y, 864); lv_obj_update_layout(l); y += lv_obj_get_height(l) + 8; }
    for (int i = 0; i < FT.chk.warnings; i++) { l = labw(c, FT.chk.warning[i], 26, P.warn, 48, y, 864); lv_obj_update_layout(l); y += lv_obj_get_height(l) + 8; }
    if (FT.err[0]) { l = labw(c, FT.err, 26, P.err, 48, y, 864); lv_obj_update_layout(l); y += lv_obj_get_height(l) + 8; }
    if (FT.chk_state == 3) { l = labw(c, "Could not check the print. Check the server and try again.", 26, P.err, 48, y, 864); lv_obj_update_layout(l); y += lv_obj_get_height(l) + 8; }
    {   /* print tips: the short card for this material, under the findings */
        int th = f_tip_card(c, y);
        if (th) y += th + 12;
    }
    if (y < 290) y = 290;
    if (y < 360) { /* a short list: the reminder fits; a long one drops it to make room */
        l = labw(c, "New and untested on real printers. Watch the first layer.", 26, P.dim, 48, y, 864);
        lv_obj_update_layout(l);
        y += lv_obj_get_height(l) + 10;
    }
    int by = y + 6;
    btn(c, 48, by, 420, 80, "Cancel", 32, K_NORM, A_F, F_SHEET_CLOSE, 0);
    const char *go = FT.starting ? "Sending..." : FT.chk.warnings ? "Start anyway" : "Start print";
    lv_obj_t *b = btn(c, 492, by, 420, 80, go, 32, K_PRI, A_F, F_START_GO, 0);
    int total = by + 80 + 28, top = 150;
    if (top + total > 708) top = 708 - total < 8 ? 8 : 708 - total;
    lv_obj_set_size(c, 960, total);
    lv_obj_set_y(c, top);
    if (FT.chk.problems || FT.starting || FT.chk_state == 1 || FT.chk_state == 3) disable(b);
}

static void f_plate_sheet(lv_obj_t *c) {
    int i = paddy_queue_next(&FT.queue);
    char nm[64] = "", t[160];
    if (i >= 0) paddy_title_text(FT.queue.items[i].name, nm, sizeof nm);
    lab(c, LV_SYMBOL_OK "  Print finished", 50, P.text, 48, 32, 860, LV_TEXT_ALIGN_LEFT);
    snprintf(t, sizeof t, "Is the plate clear? Next in the queue: %s.", nm);
    labw(c, t, 34, P.dim, 48, 112, 860);
    {
        paddy_guide_facts_t gf;
        guide_facts(&gf);
        help_sync();
        paddy_guide_ui_hint(c, 48, 204, 860, &gf); /* what to do and why: look inside, a part left there can crash the next print */
    }
    if (FT.err[0]) lab(c, FT.err, 26, P.err, 48, 266, 864, LV_TEXT_ALIGN_LEFT);
    btn(c, 48, 300, 420, 100, "Not yet", 34, K_NORM, A_F, F_PLATE_NO, 0);
    lv_obj_t *yes = btn(c, 492, 300, 420, 100, "Plate is clear, start it", 30, K_PRI, A_F, F_PLATE_YES, 0);
    if (!paddy_plate_question_holds(&FT.queue, G.view, G.v.mode, online_ok() && G.have_state && G.st.online && G.touch == PADDY_TOUCH_COOL)) {
        disable(yes); /* the printer stopped being free while this was open: say why, it closes by itself */
        if (!FT.err[0]) lab(c, online_ok() && G.have_state && G.st.online ? "A print is already running. This will wait in the queue." : "The printer is offline. This will wait in the queue.",
                            26, P.dim, 48, 266, 864, LV_TEXT_ALIGN_LEFT);
    }
}

static void f_ppin_sheet(lv_obj_t *c) {
    char t[80];
    const paddy_person_t *p = FT.ppin_person >= 0 && FT.ppin_person < G.people_n ? &G.people[FT.ppin_person] : NULL;
    snprintf(t, sizeof t, "%s, enter your PIN", p ? p->name : "Enter your PIN");
    lab(c, t, 44, P.text, 40, 24, 520, LV_TEXT_ALIGN_LEFT);
    labw(c, FT.ppin_op == 1 ? "To remove this person." : "To send a test alert.", 28, P.dim, 40, 90, 480);
    for (int i = 0; i < 8; i++) dot(c, 40 + i * 44, 170, 24, i < FT.ppin_len ? P.text : P.line);
    if (FT.err[0]) lab(c, FT.err, 26, P.err, 40, 214, 520, LV_TEXT_ALIGN_LEFT);
    btn(c, 40, 320, 230, 80, "Cancel", 30, K_NORM, A_F, F_SHEET_CLOSE, 0);
    lv_obj_t *go = btn(c, 290, 320, 270, 80, FT.ppin_op == 1 ? "Remove" : "Send test", 30, FT.ppin_op == 1 ? K_DNG : K_PRI, A_F, F_PPIN_GO, 0);
    if (FT.ppin_len < 4) disable(go);
    for (int i = 0; i < 12; i++) {
        int x = 600 + (i % 3) * 112, y = 8 + (i / 3) * 100;
        char d[4];
        if (i < 9) { snprintf(d, sizeof d, "%d", i + 1); btn(c, x, y, 104, 92, d, 40, K_NORM, A_F, F_PPIN_DIGIT, i + 1); }
        else if (i == 10) btn(c, x, y, 104, 92, "0", 40, K_NORM, A_F, F_PPIN_DIGIT, 0);
        else if (i == 11) btn(c, x, y, 104, 92, LV_SYMBOL_BACKSPACE, 34, K_NORM, A_F, F_PPIN_DEL, 0);
    }
}

static void feat_build_sheet(lv_obj_t *l) {
    int h = FT.sheet == F_SHEET_START ? 456 : 420;
    lv_obj_t *c = box(l, 160, 150, 960, h, P.card, 32);
    if (FT.sheet == F_SHEET_CONFIRM) {
        lab(c, FT.conf_t, 50, P.text, 48, 32, 860, LV_TEXT_ALIGN_LEFT);
        labw(c, FT.conf_b, 32, P.dim, 48, 112, 860);
        btn(c, 48, 290, 420, 100, "Not now", 34, K_NORM, A_F, F_SHEET_CLOSE, 0);
        btn(c, 492, 290, 420, 100, FT.conf_ok, 34, FT.conf_dng ? K_DNG : K_PRI, A_F, F_CONF_OK, 0);
    } else if (FT.sheet == F_SHEET_START) f_start_sheet(c);
    else if (FT.sheet == F_SHEET_PLATE) f_plate_sheet(c);
    else if (FT.sheet == F_SHEET_PPIN) f_ppin_sheet(c);
    else if (FT.sheet == F_SHEET_TIP) f_tip_sheet(c);
    if (FT.sheet != F_SHEET_PPIN) help_btn(c, 960 - 88 - 20, 16); /* the ? in the corner of every sheet (the PIN pad uses the corner for digits) */
}

/* ---------- the filament chip on the print screen ---------- */

/* The spool in use: swatch, material, slot and percent left. Red when low, amber when the print needs more than is
 * left; it opens Filaments. A printer with no AMS, or the spool holder in use, shows "unknown": the printer does not say. */
static void chip_model(paddy_chip_t *c) {
    char type[16] = "";
    for (int i = 0; i < G.st.tray_count; i++)
        if (G.st.trays[i].active) snprintf(type, sizeof type, "%s", G.st.trays[i].type);
    paddy_chip(&G.st, paddy_plate_grams(&FT.lib, G.st.job, G.st.plate, type), c);
}

static const paddy_pinfo_t *pinfo_get(void) { return &FT.pinfo; }

static bool fil_alarm(void) {
    paddy_chip_t c;
    chip_model(&c);
    return c.shown && (c.low || c.short_);
}

static bool skip_offered(void) {
    if (!FT.obj.loaded || !FT.obj.found) return false;
    int live = 0;
    for (int i = 0; i < FT.obj.count; i++) live += !FT.obj.objs[i].skipped;
    return live >= 2;
}

/* The external spool is a card only when the printer says something is loaded there or it is the one in use. */
static bool ext_shown(void) {
    if (!G.st.has_ext) return false;
    bool empty = !G.st.ext.type[0] || !strcmp(G.st.ext.type, "Empty");
    return !empty || G.st.ext.active;
}

static void fil_chip(lv_obj_t *p, int x, int y, int h, int maxw) {
    paddy_chip_t c;
    chip_model(&c);
    if (!c.shown || maxw < 120) return;
    bool alarm = c.low || c.short_;
    lv_obj_t *b = btn(p, x, y, 240, h, NULL, 0, K_ICON, A_GO, S_FILAMENTS, 0);
    lv_obj_set_style_radius(b, h / 2, 0);
    if (c.low) lv_obj_set_style_bg_color(b, P.errbg, 0);
    else if (c.short_) lv_obj_set_style_bg_color(b, P.warnbg, 0);
    lv_color_t tc = c.low ? P.err : c.short_ ? P.warn : P.text, dc = c.low ? P.err : c.short_ ? P.warn : P.dim;
    int cx = 12;
    if (alarm) {
        lv_obj_t *w = lab(b, LV_SYMBOL_WARNING, 26, tc, cx, (h - 32) / 2, 0, LV_TEXT_ALIGN_LEFT);
        lv_obj_update_layout(w);
        cx += lv_obj_get_width(w) + 6;
    }
    int sw = h - 28;
    if (c.external) {
        lv_obj_t *d = dot(b, cx, 14, sw, P.line);
        lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
    } else {
        unsigned rgb = 0x555555;
        if (c.color[0] == '#' && strlen(c.color) >= 7) rgb = (unsigned)strtoul(c.color + 1, NULL, 16);
        lv_obj_t *d = dot(b, cx, 14, sw, hx(rgb));
        lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
    }
    cx += sw + 8;
    char t1[24], t2[48];
    snprintf(t1, sizeof t1, "%s", c.external ? "Spool holder" : c.type[0] ? c.type : "Spool");
    if (c.external || !c.known) snprintf(t2, sizeof t2, "unknown");
    else if (c.show_slot) snprintf(t2, sizeof t2, "Slot %d  %d%%", c.slot + 1, c.remain);
    else snprintf(t2, sizeof t2, "%d%%", c.remain);
    lv_obj_t *l1 = lab(b, t1, 26, tc, cx, (h - 32) / 2, 0, LV_TEXT_ALIGN_LEFT);
    lv_obj_update_layout(l1);
    cx += lv_obj_get_width(l1) + 6;
    lv_obj_t *l2 = lab(b, t2, 26, dc, cx, (h - 32) / 2, 0, LV_TEXT_ALIGN_LEFT);
    lv_obj_update_layout(l2);
    cx += lv_obj_get_width(l2) + 14;
    lv_obj_set_width(b, cx < maxw ? cx : maxw);
}

/* ---------- print tips ---------- */

/* The server keeps "Show print tips" and the materials told "don't show again", and sends both with every state. A change made here
 * shows at once and is held for a few seconds: a state that was already on its way still carries the old values. An older server
 * sends nothing, and then no tip is shown anywhere. */
static bool tips_on(void) { return G.have_state && G.st.has_tips && G.st.tips_on; }

static void tips_apply_hold(paddy_state_t *s) {
    if (!FT.tip_hold) return;
    if (!s->has_tips || (uint32_t)(lv_tick_get() - FT.tip_hold_at) >= 4000) { FT.tip_hold = false; return; }
    s->tips_on = FT.tip_on_local;
    s->tips_hidden = FT.tip_hidden_local;
}

static void tips_save(bool on, uint16_t hidden) {
    char b[200];
    FT.tip_on_local = on;
    FT.tip_hidden_local = hidden;
    FT.tip_hold = true;
    FT.tip_hold_at = lv_tick_get();
    G.st.tips_on = on;
    G.st.tips_hidden = hidden;
    paddy_body_tips(b, sizeof b, on, hidden);
    f_post(PADDY_API_COSTS_SET, b);
}

static const char *tip_active_type(void) {
    for (int i = 0; i < G.st.tray_count; i++)
        if (G.st.trays[i].active && G.st.trays[i].type[0] && strcmp(G.st.trays[i].type, "Empty")) return G.st.trays[i].type;
    if (G.st.has_ext && G.st.ext.active && G.st.ext.type[0]) return G.st.ext.type;
    return NULL;
}

/* The material of the print that is running: the sliced file's filament types (GET /api/print/info), else the spool in use. With several
 * filaments the most demanding wins (closed door first, then fresh air). An unknown material gives nothing. */
static bool tip_of_print(paddy_tip_t *t) {
    const paddy_pinfo_t *pi = pinfo_get();
    const char *ty[PADDY_PINFO_FIL + 1];
    int n = 0;
    if (pi->loaded && pi->job[0] && !strcmp(pi->job, G.st.job))
        for (int i = 0; i < pi->nfil && i < PADDY_PINFO_FIL; i++)
            if (pi->fil[i].type[0]) ty[n++] = pi->fil[i].type;
    if (n == 0 && tip_active_type()) ty[n++] = tip_active_type();
    if (n == 0 && pi->job[0] && !strcmp(pi->job, G.st.job) && pi->tip_type[0]) ty[n++] = pi->tip_type; /* inferred by the server from the job's temperatures */
    return n > 0 && paddy_tip_pick(ty, n, G.st.model, t);
}

/* The material a print would use, on the start sheet: the file's filament types for the chosen plate, else the spool it is mapped to
 * (a file that is only on the printer says nothing about itself), else the spool in use. */
static bool tip_of_start(paddy_tip_t *t) {
    const char *ty[PADDY_FIL_MAX + 1];
    int n = 0;
    const paddy_plate_t *pl = FT.pfile < 0 ? f_plate() : NULL;
    if (pl)
        for (int i = 0; i < pl->fil_count && i < PADDY_FIL_MAX; i++)
            if (pl->fil[i].type[0]) ty[n++] = pl->fil[i].type;
    if (n == 0 && FT.st.use_ams)
        for (int i = 0; i < G.st.tray_count; i++)
            if (G.st.trays[i].unit * 4 + G.st.trays[i].slot == FT.st.ams[0] && G.st.trays[i].type[0]) ty[n++] = G.st.trays[i].type;
    if (n == 0 && tip_active_type()) ty[n++] = tip_active_type();
    return n > 0 && paddy_tip_pick(ty, n, G.st.model, t);
}

/* A spool on the Filaments page: tray i, or -1 for the external one. */
static bool tip_of_spool(int i, paddy_tip_t *t) {
    const paddy_tray_t *tr = i >= 0 && i < G.st.tray_count ? &G.st.trays[i] : i == -1 && G.st.has_ext ? &G.st.ext : NULL;
    if (!tr || !tr->type[0] || !strcmp(tr->type, "Empty")) return false;
    const char *ty[1] = {tr->type};
    return paddy_tip_pick(ty, 1, G.st.model, t);
}

/* The chip on the printing screen shows while it prints, heats or is paused: not when it has ended (the safety bar has its own words then). */
static bool tip_chip_model(paddy_tip_t *t) {
    paddy_mode_t m = G.v.mode;
    if (!tips_on() || (m != PADDY_MODE_PRINTING && m != PADDY_MODE_HEATING && m != PADDY_MODE_PAUSED)) return false;
    return tip_of_print(t);
}

/* The tip chip: the one thing to do ("Door: crack open"), small, with a chevron. A tap opens the details. right puts it at the right end of the
 * row that starts at x and is maxw wide; otherwise at x. Returns the width it took. */
static int f_tip_open_id(void) { return F_TIP_OPEN; }
static int tip_chip_draw(lv_obj_t *p, const paddy_tip_t *t, int x, int y, int h, int maxw, bool right) {
    char s[48];
    paddy_tip_chip_text(t, G.st.bed_target, s, sizeof s);
    lv_point_t sz;
    lv_text_get_size(&sz, s, F(26), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    int w = 16 + 28 + 10 + sz.x + 14 + 24 + 14;
    if (w > maxw) w = maxw;
    lv_obj_t *b = btn(p, right ? x + maxw - w : x, y, w, h, NULL, 0, K_ICON, A_F, F_TIP_OPEN, 0);
    lv_obj_set_style_radius(b, h / 2, 0);
    lv_obj_set_style_bg_color(b, lv_color_mix(P.acc, P.card, 38), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_t *i = box(b, 14, (h - 28) / 2, 28, 28, P.acc, LV_RADIUS_CIRCLE);
    lv_obj_remove_flag(i, LV_OBJ_FLAG_CLICKABLE);
    lab(i, "i", 24, hx(0xffffff), 0, 0, 28, LV_TEXT_ALIGN_CENTER);
    lv_obj_t *l = lab(b, s, 26, P.text, 14 + 28 + 10, (h - 32) / 2, w - 14 - 28 - 10 - 14 - 24, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_CLIP);
    lab(b, LV_SYMBOL_RIGHT, 24, P.dim, w - 14 - 24, (h - 30) / 2, 0, LV_TEXT_ALIGN_LEFT);
    return w;
}

/* The details sheet: the headline, the 2 or 3 lines that matter, then plate, nozzle, drying and AMS. It grows to fit and shrinks the type to stay on the screen. */
static void f_tip_sheet(lv_obj_t *c) {
    const paddy_tip_t *t = &FT.tip;
    char title[60];
    snprintf(title, sizeof title, "%s tips", t->name);
    const char *lines[7];
    int nl = paddy_tip_lines(t, lines, 7);
    static const char *const LAB[4] = {"Plate", "Nozzle", "Drying", "AMS"};
    for (int pass = 0; pass < 3; pass++) {
        static const int fa[3] = {28, 26, 24}, fb[3] = {26, 24, 24};
        lv_obj_clean(c); /* a pass that does not fit is drawn again smaller */
        lab(c, title, 46, P.text, 48, 28, 760, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *hl = labw(c, t->headline, 30, P.dim, 48, 92, 780);
        lv_obj_update_layout(hl);
        int y = 92 + lv_obj_get_height(hl) + 16;
        int nd = 0;
        for (int i = 0; i < 3; i++) if (t->details[i][0]) nd++;
        for (int i = 0; i < nl; i++) {
            bool note = i >= nd;
            const char *label = NULL;
            if (note) { /* which of plate, nozzle, drying, AMS this line is */
                const char *all[4] = {t->plate, t->nozzle, t->dry, t->ams};
                int seen = nd;
                for (int k = 0; k < 4; k++) if (all[k][0] && seen++ == i) label = LAB[k];
            }
            char buf[200];
            if (label) snprintf(buf, sizeof buf, "%s: %s", label, lines[i]);
            else snprintf(buf, sizeof buf, "%s", lines[i]);
            lv_obj_t *l = labw(c, buf, note ? fb[pass] : fa[pass], note ? P.dim : P.text, 48, y, 864);
            lv_obj_update_layout(l);
            y += lv_obj_get_height(l) + (note ? 6 : 8);
            if (i == nd - 1 && nd > 0) y += 10;
        }
        y += 6;
        lv_obj_t *src = labw(c, "From Bambu Lab's own guidance. Paddy is unofficial.", 24, P.dim, 48, y, 864);
        lv_obj_update_layout(src);
        y += lv_obj_get_height(src) + 14;
        int total = y + 80 + 28, top = 150;
        if (pass < 2 && total > 700) continue;
        btn(c, 48, y, 864, 80, "Close", 32, K_PRI, A_F, F_SHEET_CLOSE, 0);
        if (top + total > 708) top = 708 - total < 8 ? 8 : 708 - total;
        lv_obj_set_size(c, 960, total);
        lv_obj_set_y(c, top);
        break;
    }
}

/* The short card on the start sheet: "PLA: crack the door open", one line more, and two buttons. Not shown when tips are off, the material is
 * unknown or hidden, or "Got it" was tapped. Returns the height it took (0 for none). */
static int f_tip_card(lv_obj_t *c, int y) {
    paddy_tip_t t;
    if (!tips_on() || FT.tip_got || !tip_of_start(&t) || (G.st.tips_hidden & (1u << t.mat))) return 0;
    lv_obj_t *cd = box(c, 48, y, 864, 10, lv_color_mix(P.acc, P.card, 40), 24);
    lv_obj_t *i = box(cd, 20, 18, 28, 28, P.acc, LV_RADIUS_CIRCLE);
    lab(i, "i", 24, hx(0xffffff), 0, 0, 28, LV_TEXT_ALIGN_CENTER);
    lab(cd, t.headline, 30, P.text, 64, 12, 780, LV_TEXT_ALIGN_LEFT);
    int h = 56;
    if (t.details[0][0]) {
        lv_obj_t *l = labw(cd, t.details[0], 26, P.dim, 64, h, 780);
        lv_obj_update_layout(l);
        h += lv_obj_get_height(l) + 8;
    }
    btn(cd, 20, h, 200, 80, "Got it", 30, K_PRI, A_F, F_TIP_GOT, 0);
    btn(cd, 236, h, 520, 80, "Don't show again for this material", 26, K_NORM, A_F, F_TIP_HIDE, t.mat);
    h += 80 + 16;
    lv_obj_set_height(cd, h);
    return h;
}

/* The Filaments page: a small "Print tips" under each spool that holds a material the tips know (n AMS spools, then the external one). */
static void fil_tip_buttons(lv_obj_t *r, int n, int cols, int w, int gap, int y) {
    if (!tips_on()) return;
    paddy_tip_t tp;
    for (int i = 0; i < cols; i++) {
        bool is_ext = i >= n;
        if (!tip_of_spool(is_ext ? -1 : i, &tp)) continue;
        btn(r, PADX + i * (w + gap), y, w, 80, w >= 170 ? "Print tips" : "Tips", 26, K_NORM, A_F, F_TIP_OPEN, is_ext ? 100 : i + 1);
    }
}

/* The Print tips settings screen. */
static void feat_build_tips(lv_obj_t *r) {
    top_sub(r, "Print tips", false);
    lv_obj_t *c = f_row(r, 120, 176);
    lab(c, "Show print tips", 32, P.text, 28, 26, PW - 28 - 200 - 40, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *sw = btn(c, PW - 28 - 200, 4, 200, 88, tips_on() ? "On" : "Off", 32, tips_on() ? K_SEL : K_NORM, A_F, F_TIPS_SWITCH, 0);
    if (!G.have_state || !G.st.has_tips) disable(sw);
    labw(c, "Advice for the filament you print: door or lid, plate, nozzle, drying. It comes from Bambu Lab's own guidance.", 24, P.dim, 28, 100, PW - 56);
    int hid = 0;
    for (int i = 0; i < 16; i++) if (G.st.tips_hidden & (1u << i)) hid++;
    lv_obj_t *h = f_row(r, 314, 96);
    char t[80];
    if (hid) snprintf(t, sizeof t, "Start cards are hidden for %d material%s", hid, hid == 1 ? "" : "s");
    else snprintf(t, sizeof t, "No start card is hidden");
    lab(h, t, 26, P.text, 28, 32, PW - 28 - 300 - 28 - 28, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *rb = btn(h, PW - 28 - 300, 4, 300, 88, "Show them again", 28, K_NORM, A_F, F_TIPS_RESET, 0);
    if (!hid) disable(rb);
    labw(r, !G.have_state || !G.st.has_tips ? "This server is too old to keep the setting, so no tips are shown. Update the server."
            : "The server keeps this setting. The web app shows the same switch.", 24, P.dim, PADX + 8, 428, PW - 16);
}

/* ---------- actions ---------- */

/* What a view-only screen may not do. */
static bool f_is_control(int s) {
    switch (s) {
    case F_START: case F_START_GO: case F_QUEUE_ADD: case F_LIBDEL: case F_QSTART: case F_QREMOVE: case F_PLATE_YES: case F_PFSTART:
    case F_COSTS_STEP: case F_COSTS_CUR: case F_COSTS_TL: case F_COSTS_LIGHT: case F_OBJ_SKIP: case F_TLDEL: case F_TV_SYNC: case F_TVDEL: case F_APPROVE: case F_APPROVE_VIEW:
    case F_DENY: case F_ROLE: case F_ALTEST: case F_PTEST: case F_PREMOVE: case F_CONF_OK:
    case F_TIP_HIDE: case F_TIPS_SWITCH: case F_TIPS_RESET:
        return true;
    default:
        return false;
    }
}

static void f_asked_start(void) {
    FT.chk_state = 1;
    FT.chk.problems = FT.chk.warnings = 0;
    FT.err[0] = 0;
    FT.starting = false;
    char b[600];
    if (FT.pfile >= 0) { /* a file that is only on the printer cannot be checked */
        FT.chk_state = 2;
        return;
    }
    paddy_body_check(b, sizeof b, &FT.st, &FT.lib);
    f_post(PADDY_API_CHECK, b);
}

static void f_save_costs(void) {
    char b[200];
    paddy_body_costs(b, sizeof b, &FT.costs);
    f_post(PADDY_API_COSTS_SET, b);
}

static void f_refresh_lists(int screen) {
    if (screen == S_LIBRARY) { f_get(PADDY_API_LIBRARY); f_get(PADDY_API_COSTS_GET); FT.pf_n = -1; }
    else if (screen == S_QUEUE) f_get(PADDY_API_QUEUE);
    else if (screen == S_COSTS) f_get(PADDY_API_COSTS_GET);
    else if (screen == S_OBJECTS) { FT.obj.loaded = false; memset(FT.objsel, 0, sizeof FT.objsel); f_get(PADDY_API_OBJECTS); }
    else if (screen == S_TIMELAPSE) { FT.tl_state = 1; FT.tv_state = 1; FT.tl_tab = 0; f_get(PADDY_API_TLIST); f_get(PADDY_API_TVLIST); }
    else if (screen == S_DEVICES) { f_get(PADDY_API_PENDING); f_get(PADDY_API_DEVICES); }
    else if (screen == S_PEOPLE) { G.people_state = 1; f_get(PADDY_NET_PEOPLE); }
    else if (screen == S_NETWORK) f_get(PADDY_API_SERVER);
    else if (screen == S_WIFI) { f_get(PADDY_API_SERVER); f_get(PADDY_API_PRINTERS); }
    else if (screen == S_PRINTERS || screen == S_PRINTER) f_get(PADDY_API_PRINTERS);
    else if (screen == S_HEALTH) { FT.health.loaded = false; f_get(PADDY_API_HEALTH); }
    else if (screen == S_FIND) { f_get(PADDY_API_SITES); f_get(PADDY_API_SERVER); }
    for (int i = 0; i < 8; i++) FT.pg[i] = 0;
}

static void feat_act(int s, int k) {
    if (G.view && f_is_control(s)) {
        paddy_ui_notice("This screen is view only. Sign in with the full PIN to control the printer.", true);
        return;
    }
    switch (s) {
    case F_LIB_TAB:
        FT.tab = k;
        FT.pg[PK_LIB] = FT.pg[PK_PF] = 0;
        if (k == 1 && FT.pf_n <= 0) { FT.pf_n = -1; f_get(PADDY_API_PFILES); }
        break;
    case F_PG: {
        int key = k / 2;
        if (key >= 0 && key < 8) FT.pg[key] += (k & 1) ? 1 : -1;
        if (FT.pg[key] < 0) FT.pg[key] = 0;
        break;
    }
    case F_OPEN_FILE:
        if (k < 0 || k >= FT.lib.count) break;
        paddy_start_init(&FT.st, k, &FT.lib, &G.st);
        FT.pfile = -1;
        go(S_FILE);
        break;
    case F_PLATE_SEL:
        FT.st.plate = k;
        paddy_start_automap(&FT.st, &FT.lib, &G.st);
        break;
    case F_MAP: {
        if (k == 9999) { FT.st.use_ams = false; break; }
        int fil = k / 100, tray = k % 100;
        if (tray < G.st.tray_count && fil < PADDY_FIL_MAX) {
            FT.st.use_ams = true;
            FT.st.ams[fil] = G.st.trays[tray].unit * 4 + G.st.trays[tray].slot;
        }
        break;
    }
    case F_OPT:
        if (k == 0) FT.st.level = !FT.st.level;
        else if (k == 1) FT.st.flow = !FT.st.flow;
        else if (k == 2) FT.st.vibration = !FT.st.vibration;
        else FT.st.timelapse = !FT.st.timelapse;
        break;
    case F_START:
        FT.pfile = -1;
        FT.tip_got = false;
        f_sheet(F_SHEET_START);
        f_asked_start();
        return;
    case F_PFSTART:
        if (k < 0 || k >= FT.pf_n) break;
        FT.pfile = k;
        FT.tip_got = false;
        FT.st.use_ams = G.st.tray_count > 0;
        FT.st.ams[0] = G.st.tray_count ? G.st.trays[0].unit * 4 + G.st.trays[0].slot : 0;
        f_sheet(F_SHEET_START);
        FT.chk.problems = FT.chk.warnings = 0;
        FT.chk_state = 2;
        FT.err[0] = 0;
        FT.starting = false;
        return;
    case F_START_GO: {
        char b[600];
        if (FT.pfile >= 0) paddy_body_pstart(b, sizeof b, FT.pf[FT.pfile].path, FT.st.use_ams, FT.st.ams[0]);
        else paddy_body_start(b, sizeof b, &FT.st, &FT.lib, FT.chk.warnings > 0);
        FT.starting = true;
        FT.err[0] = 0;
        f_post(PADDY_API_START, b);
        f_sheet(F_SHEET_START);
        return;
    }
    case F_QUEUE_ADD: {
        char b[600];
        paddy_body_check(b, sizeof b, &FT.st, &FT.lib); /* the same body the queue takes */
        f_post(PADDY_API_QADD, b);
        break;
    }
    case F_LIBDEL: {
        const paddy_file_t *f = f_file();
        if (!f) break;
        f_confirm("Delete this file?", "It is removed from the library. It stays on the printer if it was already sent.", "Delete", true, F_LIBDEL, 0);
        return;
    }
    case F_QSTART:
        if (k >= 0 && k < FT.queue.count) {
            char b[96];
            paddy_body_qstart(b, sizeof b, FT.queue.items[k].id, false);
            f_post(PADDY_API_QSTART, b);
        }
        break;
    case F_QREMOVE:
        if (k >= 0 && k < FT.queue.count) {
            char b[64];
            paddy_body_id(b, sizeof b, FT.queue.items[k].id);
            f_post(PADDY_API_QREMOVE, b);
        }
        break;
    case F_PLATE_YES: {
        int i = paddy_queue_next(&FT.queue);
        if (i < 0) { f_close(); return; }
        char b[96];
        paddy_body_qstart(b, sizeof b, FT.queue.items[i].id, false);
        FT.err[0] = 0;
        f_post(PADDY_API_QSTART, b);
        return;
    }
    case F_PLATE_NO:
        FT.plate_dismissed = true;
        FT.queue.awaiting_clear = false;
        f_post(PADDY_API_QDISMISS, "");
        f_close();
        return;
    case F_AGAIN: { /* Print again: the file page of the file that just finished */
        int idx = -1;
        size_t jl = strlen(G.st.job);
        for (int i = 0; i < FT.lib.count && jl; i++)
            if (!strncmp(FT.lib.files[i].name, G.st.job, jl) && (FT.lib.files[i].name[jl] == 0 || FT.lib.files[i].name[jl] == '.')) idx = i;
        if (idx < 0) { f_refresh_lists(S_LIBRARY); go(S_LIBRARY); break; }
        paddy_start_init(&FT.st, idx, &FT.lib, &G.st);
        FT.pfile = -1;
        go(S_FILE);
        break;
    }
    case F_CLEAR: /* the plate is clear: the end is answered and the waiting queue is told */
        FT.plate_dismissed = true;
        FT.queue.awaiting_clear = false;
        f_post(PADDY_API_QDISMISS, "");
        act(A_DONE, 0, 0);
        break;
    case F_COSTS_STEP: paddy_costs_step(&FT.costs, k / 2, (k & 1) ? 1 : -1); f_save_costs(); break;
    case F_COSTS_CUR: {
        static const char *sym[3] = {"$", "\xE2\x82\xAC", "\xC2\xA3"};
        snprintf(FT.costs.currency, sizeof FT.costs.currency, "%s", sym[k % 3]);
        f_save_costs();
        break;
    }
    case F_PRINTER_PICK: G.printer_sel = k; go(S_PRINTER); break;
    case F_COSTS_TL: FT.costs.timelapse = !FT.costs.timelapse; f_save_costs(); break;
    case F_COSTS_LIGHT: /* k: 0 never, else the idle minutes */
        FT.costs.light_off = k > 0;
        if (k > 0) FT.costs.light_min = k;
        f_save_costs();
        break;
    case F_OBJ_TOGGLE:
        if (k >= 0 && k < FT.obj.count && !FT.obj.objs[k].skipped) FT.objsel[k] = !FT.objsel[k];
        break;
    case F_OBJ_SKIP: {
        int n = 0;
        for (int i = 0; i < FT.obj.count; i++) n += FT.objsel[i] && !FT.obj.objs[i].skipped;
        if (!n) break;
        if (paddy_skip_would_stop_all(&FT.obj, FT.objsel)) {
            paddy_ui_notice("That would skip everything. Use Stop to end the print.", true);
            break;
        }
        char t[48];
        snprintf(t, sizeof t, "Skip %d object%s?", n, n > 1 ? "s" : "");
        f_confirm(t, "The printer stops printing them. This cannot be undone.", "Skip", true, F_OBJ_SKIP, 0);
        return;
    }
    case F_TL_TAB: FT.tl_tab = k ? 1 : 0; FT.pg[PK_TV] = 0; FT.pg[PK_TL] = 0; return;
    case F_TV_SYNC:
        snprintf(FT.tv.message, sizeof FT.tv.message, "Checking the printer...");
        strcpy(FT.tv.state, "busy");
        f_post(PADDY_API_TVSYNC, "{}");
        return;
    case F_TVDEL:
        if (k >= 0 && k < FT.tv.n) f_confirm("Delete this video?", "The saved copy is removed from the server. The printer keeps its own.", "Delete", true, F_TVDEL, k);
        return;
    case F_TLDEL:
        if (k >= 0 && k < FT.tl_n) f_confirm("Delete this recording?", "The pictures are removed from the server.", "Delete", true, F_TLDEL, k);
        return;
    case F_APPROVE: case F_APPROVE_VIEW: case F_DENY:
        if (k >= 0 && k < FT.pend_n) {
            char b[160];
            paddy_body_decide(b, sizeof b, FT.pend[k].id, s == F_APPROVE_VIEW);
            f_post(s == F_DENY ? PADDY_API_DENY : PADDY_API_APPROVE, b);
        }
        break;
    case F_ROLE:
        if (k >= 0 && k < FT.dev_n) {
            char b[160];
            paddy_body_role(b, sizeof b, FT.dev[k].id, !FT.dev[k].view);
            f_post(PADDY_API_ROLE, b);
        }
        break;
    case F_DEVDEL:
        if (k >= 0 && k < FT.dev_n) {
            if (FT.dev[k].current) f_confirm("Sign out this screen?", "You will need the PIN to use Paddy here again.", "Sign out", true, F_DEVDEL, k);
            else f_confirm("Remove this screen?", "It will have to sign in with the PIN again.", "Remove", true, F_DEVDEL, k);
        }
        return;
    case F_PTEST: case F_PREMOVE:
        FT.ppin_op = s == F_PREMOVE;
        FT.ppin_person = k;
        FT.ppin_len = 0;
        FT.ppin[0] = 0;
        FT.err[0] = 0;
        f_sheet(F_SHEET_PPIN);
        return;
    case F_ALTEST:
        f_post(PADDY_API_ALTEST, "{}");
        return;
    case F_PADD:
        paddy_al_open(&G.al, &G.st);
        paddy_al_yes(&G.al);
        paddy_al_someone_new(&G.al);
        G.rev++;
        break;
    case F_PPIN_DIGIT:
        if (FT.ppin_len < 8) { FT.ppin[FT.ppin_len++] = (char)('0' + k); FT.ppin[FT.ppin_len] = 0; }
        FT.err[0] = 0;
        f_sheet(F_SHEET_PPIN);
        return;
    case F_PPIN_DEL:
        if (FT.ppin_len > 0) FT.ppin[--FT.ppin_len] = 0;
        f_sheet(F_SHEET_PPIN);
        return;
    case F_PPIN_GO:
        if (FT.ppin_len >= 4 && FT.ppin_person >= 0 && FT.ppin_person < G.people_n) {
            char b[160];
            paddy_body_person_pin(b, sizeof b, G.people[FT.ppin_person].id, FT.ppin);
            f_post(FT.ppin_op ? PADDY_API_PREMOVE : PADDY_API_PTEST, b);
        }
        return;
    case F_SHEET_CLOSE: f_close(); return;
    case F_TIP_OPEN: { /* k: 0 the running print, 1 + n spool n of the AMS, 100 the external spool */
        bool ok = k == 0 ? tip_of_print(&FT.tip) : k == 100 ? tip_of_spool(-1, &FT.tip) : tip_of_spool(k - 1, &FT.tip);
        if (!ok) break;
        f_sheet(F_SHEET_TIP);
        return;
    }
    case F_TIP_GOT:
        FT.tip_got = true;
        f_sheet(F_SHEET_START);
        return;
    case F_TIP_HIDE:
        if (k >= 0 && k < 16) tips_save(G.st.tips_on, (uint16_t)(G.st.tips_hidden | (1u << k)));
        FT.tip_got = true;
        f_sheet(F_SHEET_START);
        return;
    case F_TIPS_SWITCH:
        tips_save(!tips_on(), G.st.tips_hidden);
        break;
    case F_TIPS_RESET:
        tips_save(G.st.tips_on, 0);
        break;
    case F_CONF_OK: {
        int a = FT.conf_act, arg = FT.conf_arg;
        f_close();
        if (a == F_LIBDEL) {
            const paddy_file_t *f = f_file();
            if (f) { char b[160]; char e[130]; paddy_json_escape(f->name, e, sizeof e); snprintf(b, sizeof b, "{\"name\":\"%s\"}", e); f_post(PADDY_API_LIBDELETE, b); }
            G.screen = S_LIBRARY;
            if (G.sp > 0) G.sp--;
        } else if (a == F_OBJ_SKIP) {
            int ids[PADDY_OBJ_MAX], n = 0;
            for (int i = 0; i < FT.obj.count; i++)
                if (FT.objsel[i] && !FT.obj.objs[i].skipped) ids[n++] = FT.obj.objs[i].id;
            char b[200];
            paddy_body_skip(b, sizeof b, ids, n);
            f_post(PADDY_API_SKIP, b);
        } else if (a == F_TVDEL && arg >= 0 && arg < FT.tv.n) {
            char b[120];
            paddy_body_name(b, sizeof b, FT.tv.v[arg].name);
            f_post(PADDY_API_TVDEL, b);
        } else if (a == F_TLDEL && arg >= 0 && arg < FT.tl_n) {
            char b[96];
            paddy_body_id(b, sizeof b, FT.tl[arg].id);
            f_post(PADDY_API_TDELETE, b);
        } else if (a == F_DEVDEL && arg >= 0 && arg < FT.dev_n) {
            if (FT.dev[arg].current) {
                G.screen = S_HOME; G.sp = 0;
                if (G.cb.sign_out) G.cb.sign_out(G.cb.user);
            } else {
                f_post(PADDY_API_DEVDEL, FT.dev[arg].id);
            }
        }
        return;
    }
    }
    G.rev++;
}

/* ---------- answers from the server ---------- */

static void f_toast_status(int status, const char *body, size_t len, const char *ok_text) {
    char m[160];
    if (status == 204 || status == 200) { if (ok_text) paddy_ui_notice(ok_text, false); return; }
    if (status < 0) { paddy_ui_notice("Can't reach Paddy. Check the server is running.", true); return; }
    char tmp[200];
    size_t n = len < sizeof tmp - 1 ? len : sizeof tmp - 1;
    memcpy(tmp, body ? body : "", n);
    tmp[n] = 0;
    paddy_trim_text(tmp, m, sizeof m);
    paddy_ui_notice(m[0] ? m : "That did not work. Try again.", true);
}

static void feat_http(int what, int status, const char *body, size_t len) {
    /* The queue and the waiting screens are asked about every few seconds. Redraw only when the answer changed, or the
     * screen would be rebuilt under a finger every few seconds. */
    if (what == PADDY_API_QUEUE && status == 200 && FT.queue.loaded) {
        static paddy_queue_t before;
        before = FT.queue;
        if (paddy_queue_parse(body, len, &FT.queue) && !memcmp(&before, &FT.queue, sizeof before)) return;
        if (!FT.queue.awaiting_clear) FT.plate_dismissed = false;
        G.rev++;
        render(false);
        return;
    }
    if (what == PADDY_API_PENDING && status == 200 && FT.pend_n >= 0) {
        paddy_pending_t before[PADDY_PEND_MAX];
        int bn = FT.pend_n;
        memcpy(before, FT.pend, sizeof before);
        int n = paddy_pending_parse(body, len, FT.pend, PADDY_PEND_MAX);
        if (n < 0) { memcpy(FT.pend, before, sizeof before); return; }
        if (n > FT.last_pend) {
            paddy_ui_notice("A screen wants to join. Open Settings, then Signed-in screens.", false);
            play(PADDY_TONE_ASK);
        }
        FT.last_pend = FT.pend_n = n;
        if (n == bn && !memcmp(before, FT.pend, sizeof before)) return;
        G.rev++;
        render(false);
        return;
    }
    switch (what) {
    case PADDY_API_SERVER:
        if (status == 200) paddy_server_parse(body, len, &FT.server);
        break;
    case PADDY_API_PRINTERS:
        if (status == 200) paddy_printers_parse(body, len, &FT.printers);
        break;
    case PADDY_API_SITES:
        if (status == 200) {
            int n = paddy_sites_parse(body, len, FT.sites, PADDY_SITE_MAX);
            if (n >= 0) FT.sites_n = n;
        }
        break;
    case PADDY_API_COSTS_GET:
        if (status == 200) paddy_costs_parse(body, len, &FT.costs);
        break;
    case PADDY_API_COSTS_SET:
        if (status != 204 && status != 200) { f_toast_status(status, body, len, NULL); f_get(PADDY_API_COSTS_GET); }
        break;
    case PADDY_API_QUEUE:
        if (status == 200 && paddy_queue_parse(body, len, &FT.queue)) {
            if (!FT.queue.awaiting_clear) FT.plate_dismissed = false;
        }
        break;
    case PADDY_API_QADD:
        f_toast_status(status, body, len, "Added to the queue.");
        break;
    case PADDY_API_QREMOVE: f_toast_status(status, body, len, NULL); f_get(PADDY_API_QUEUE); break;
    case PADDY_API_QSTART:
        if (status == 204 || status == 200) {
            paddy_ui_notice("Sent to the printer.", false);
            FT.queue.awaiting_clear = false;
            if (FT.sheet) f_close();
            G.screen = S_HOME; G.sp = 0;
            f_get(PADDY_API_QUEUE);
        } else if (FT.sheet == F_SHEET_PLATE && (status == 409 || status == 503 || status == 400 || status == 422) &&
                   body && (strstr(body, "busy") || strstr(body, "offline") || strstr(body, "already"))) {
            /* The click raced a print that began another way: say it plainly, close, and keep the item in the queue. */
            FT.plate_dismissed = true;
            f_close();
            paddy_ui_notice(strstr(body, "offline") ? "The printer is offline. This will wait in the queue."
                                                   : "A print is already running. This will wait in the queue.", false);
            f_get(PADDY_API_QUEUE);
        } else if (FT.sheet == F_SHEET_PLATE) { /* say why in the question itself */
            char tmp[200];
            size_t n = len < sizeof tmp - 1 ? len : sizeof tmp - 1;
            memcpy(tmp, body ? body : "", n);
            tmp[n] = 0;
            paddy_trim_text(tmp, FT.err, sizeof FT.err);
            if (status < 0) snprintf(FT.err, sizeof FT.err, "Can't reach Paddy. Check the server is running.");
            f_sheet(F_SHEET_PLATE);
        } else {
            f_toast_status(status, body, len, NULL);
        }
        break;
    case PADDY_API_QDISMISS: break;
    case PADDY_API_LIBRARY:
        if (status == 200) paddy_library_parse(body, len, &FT.lib);
        break;
    case PADDY_API_LIBDELETE: f_toast_status(status, body, len, "Deleted."); f_get(PADDY_API_LIBRARY); break;
    case PADDY_API_PFILES: {
        int n = status == 200 ? paddy_pfiles_parse(body, len, FT.pf, PADDY_PF_MAX) : -1;
        FT.pf_n = n < 0 ? 0 : n;
        break;
    }
    case PADDY_API_CHECK:
        if (FT.sheet != F_SHEET_START) break;
        if (status == 200 && paddy_check_parse(body, len, &FT.chk)) FT.chk_state = 2;
        else FT.chk_state = 3;
        f_sheet(F_SHEET_START);
        return;
    case PADDY_API_START:
        FT.starting = false;
        if (status == 204 || status == 200) {
            paddy_ui_notice("Sent to the printer.", false);
            f_close();
            G.screen = S_HOME; G.sp = 0;
        } else {
            char tmp[200];
            size_t n = len < sizeof tmp - 1 ? len : sizeof tmp - 1;
            memcpy(tmp, body ? body : "", n);
            tmp[n] = 0;
            paddy_trim_text(tmp, FT.err, sizeof FT.err);
            if (status < 0) snprintf(FT.err, sizeof FT.err, "Can't reach Paddy. Check the server is running.");
            f_sheet(F_SHEET_START);
            return;
        }
        break;
    case PADDY_API_HEALTH:
        if (status == 200) paddy_health_parse(body, len, &FT.health);
        else { memset(&FT.health, 0, sizeof FT.health); FT.health.loaded = true; FT.health.count = -1; }
        G.rev++;
        render(false);
        break;
    case PADDY_API_PRINTINFO:
        if (status == 200) paddy_pinfo_parse(body, len, &FT.pinfo);
        else { memset(&FT.pinfo, 0, sizeof FT.pinfo); FT.pinfo.loaded = true; }
        G.rev++;
        render(false);
        break;
    case PADDY_API_OBJECTS:
        if (status == 200) paddy_objects_parse(body, len, &FT.obj);
        else { memset(&FT.obj, 0, sizeof FT.obj); FT.obj.loaded = true; }
        break;
    case PADDY_API_SKIP:
        f_toast_status(status, body, len, "Skipping.");
        memset(FT.objsel, 0, sizeof FT.objsel);
        f_get(PADDY_API_OBJECTS);
        break;
    case PADDY_API_TLIST: {
        int n = status == 200 ? paddy_tl_parse(body, len, FT.tl, PADDY_TL_MAX) : -1;
        FT.tl_n = n < 0 ? 0 : n;
        FT.tl_state = n < 0 ? 3 : 2;
        break;
    }
    case PADDY_API_TDELETE: f_toast_status(status, body, len, NULL); f_get(PADDY_API_TLIST); break;
    case PADDY_API_TVLIST:
        FT.tv_state = status == 200 && paddy_tvs_parse(body, len, &FT.tv) ? 2 : 3;
        break;
    case PADDY_API_TVSYNC: f_get(PADDY_API_TVLIST); break; /* the answer is the new status; the list has it with the videos */
    case PADDY_API_TVDEL: f_toast_status(status, body, len, NULL); f_get(PADDY_API_TVLIST); break;
    case PADDY_API_PENDING: {
        int n = status == 200 ? paddy_pending_parse(body, len, FT.pend, PADDY_PEND_MAX) : -1;
        if (n >= 0) {
            if (n > FT.last_pend) { /* a screen wants to join */
                paddy_ui_notice("A screen wants to join. Open Settings, then Signed-in screens.", false);
                play(PADDY_TONE_ASK);
            }
            FT.last_pend = FT.pend_n = n;
        }
        break;
    }
    case PADDY_API_APPROVE: case PADDY_API_DENY:
        f_toast_status(status, body, len, NULL);
        f_get(PADDY_API_PENDING); f_get(PADDY_API_DEVICES);
        break;
    case PADDY_API_DEVICES: {
        int n = status == 200 ? paddy_devices_parse(body, len, FT.dev, PADDY_DEV_MAX) : -1;
        if (n >= 0) FT.dev_n = n;
        break;
    }
    case PADDY_API_ROLE: case PADDY_API_DEVDEL:
        f_toast_status(status, body, len, NULL);
        f_get(PADDY_API_DEVICES);
        break;
    case PADDY_API_ALTEST:
        if (status == 204 || status == 200) paddy_ui_notice("Test sent. Check your phone.", false);
        else if (status < 0) paddy_ui_notice("Can't reach Paddy. Check the server is running.", true);
        else {
            char tmp[160];
            size_t n = len < sizeof tmp - 1 ? len : sizeof tmp - 1;
            memcpy(tmp, body ? body : "", n);
            tmp[n] = 0;
            paddy_trim_text(tmp, FT.err, sizeof FT.err);
            paddy_ui_notice(FT.err[0] ? FT.err : "The test alert did not go out.", true);
        }
        break;
    case PADDY_API_PTEST: case PADDY_API_PREMOVE:
        if (status == 204 || status == 200) {
            paddy_ui_notice(what == PADDY_API_PTEST ? "Test sent. Check your phone." : "Removed.", false);
            f_close();
            if (what == PADDY_API_PREMOVE) f_get(PADDY_NET_PEOPLE);
        } else {
            char tmp[200];
            size_t n = len < sizeof tmp - 1 ? len : sizeof tmp - 1;
            memcpy(tmp, body ? body : "", n);
            tmp[n] = 0;
            paddy_trim_text(tmp, FT.err, sizeof FT.err);
            if (status < 0) snprintf(FT.err, sizeof FT.err, "Can't reach Paddy. Check the server is running.");
            else if (!FT.err[0]) snprintf(FT.err, sizeof FT.err, "That PIN is not right.");
            FT.ppin_len = 0;
            FT.ppin[0] = 0;
            play(PADDY_TONE_ERROR);
            f_sheet(F_SHEET_PPIN);
            return;
        }
        break;
    default: break;
    }
    G.rev++;
    render(false);
}

/* The plate-clear question comes first: it opens by itself when a print ended with files waiting. */
static void feat_check_plate(void) {
    /* An open question goes away by itself when the printer is no longer free, or the item left the queue. */
    if (G.sheet == SH_FEAT && FT.sheet == F_SHEET_PLATE &&
        !paddy_plate_question_holds(&FT.queue, G.view, G.v.mode, online_ok() && G.have_state && G.st.online && G.touch == PADDY_TOUCH_COOL)) {
        f_close();
        return;
    }
    if (G.sheet != SH_NONE || G.screen == S_CAMERA) return;
    if (!paddy_plate_question(&FT.queue, FT.plate_dismissed, G.view, G.v.mode, online_ok() && G.have_state && G.st.online && G.touch == PADDY_TOUCH_COOL)) return;
    FT.err[0] = 0;
    play(PADDY_TONE_ASK);
    saver_wake_for_event();
    f_sheet(F_SHEET_PLATE);
}

/* Once a second: ask for the queue and for screens waiting to join now and then. */
static void feat_tick(void) {
    if (G.show != PADDY_SHOW_NORMAL || G.setup) return;
    FT.poll++;
    if (!FT.lib_tried && !FT.lib.loaded && (G.v.mode == PADDY_MODE_PRINTING || G.v.mode == PADDY_MODE_HEATING || G.v.mode == PADDY_MODE_PAUSED ||
                                          G.v.mode == PADDY_MODE_LOWFIL || G.v.mode == PADDY_MODE_RUNOUT)) {
        FT.lib_tried = true; /* the plate's grams for the filament chip */
        f_get(PADDY_API_LIBRARY);
    }
    if (FT.poll % 10 == 0 && !G.view) f_get(PADDY_API_QUEUE);
    if (FT.poll % 5 == 0 && !G.view) f_get(PADDY_API_PENDING);
    feat_check_plate();
}
