/* ---------- top bar: network, volume, quick panel and calendar ----------
 * Included from ui.c after ui_notify.inc (0.1.0-beta.12).
 *
 * The top bar shows the real network state (LAN or Wi-Fi, name, signal),
 * a volume bar with mute, a bell for the notification centre and the clock.
 * A click on the network area opens the quick panel (network on/off, volume,
 * theme, notifications); a click on the clock opens the month calendar.
 * Network data comes from /sys/class/net, /proc/net/wireless and two wireless
 * ioctls: no extra packages and no helper processes. */

/* ---------- network hardware ---------- */
static int net_ioctl_set_up(const char *iface, int on) {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return -1;
    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    snprintf(ifr.ifr_name, sizeof(ifr.ifr_name), "%s", iface);
    if (ioctl(fd, SIOCGIFFLAGS, &ifr) != 0) { close(fd); return -1; }
    if (on) ifr.ifr_flags |= IFF_UP;
    else ifr.ifr_flags &= (short)~IFF_UP;
    int rc = ioctl(fd, SIOCSIFFLAGS, &ifr);
    close(fd);
    return rc == 0 ? 0 : -1;
}

/* Wi-Fi name via the wireless extensions ioctl (falls back to an empty name). */
static void net_read_ssid(const char *iface, char *out, size_t n) {
    out[0] = 0;
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return;
    struct iwreq wrq;
    memset(&wrq, 0, sizeof(wrq));
    snprintf(wrq.ifr_name, sizeof(wrq.ifr_name), "%s", iface);
    char buf[33];
    memset(buf, 0, sizeof(buf));
    wrq.u.essid.pointer = buf;
    wrq.u.essid.length = sizeof(buf) - 1;
    wrq.u.essid.flags = 0;
    if (ioctl(fd, SIOCGIWESSID, &wrq) == 0 && wrq.u.essid.length > 0) {
        size_t len = wrq.u.essid.length;
        if (len > n - 1) len = n - 1;
        if (len > sizeof(buf) - 1) len = sizeof(buf) - 1;
        memcpy(out, buf, len);
        out[len] = 0;
    }
    close(fd);
}

/* Signal quality 0..100 from /proc/net/wireless ("wlan0: 0000 60. -48. ..."). */
static int net_read_quality(const char *iface) {
    FILE *f = fopen("/proc/net/wireless", "r");
    if (!f) return -1;
    char line[256];
    int q = -1;
    while (fgets(line, sizeof(line), f)) {
        char name[32] = {0};
        unsigned st = 0;
        int level = 0, qual = 0;
        if (sscanf(line, " %31[^:]: %x %d. %d.", name, &st, &qual, &level) >= 3 && !strcmp(name, iface)) {
            q = qual;
            break;
        }
    }
    fclose(f);
    if (q < 0) return -1;
    /* Most drivers report 0..70 (the kernel's "quality" scale); some 0..100. */
    int pct = q <= 70 ? q * 100 / 70 : q;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    return pct;
}

/* Read the interfaces and keep the best one: connected beats disconnected,
 * Wi-Fi beats LAN on the same level. Loops skipped. */
static void net_read_hw(UiNetInfo *out) {
    memset(out, 0, sizeof(*out));
    out->kind = UI_NET_NONE;
    out->enabled = settings.net_on ? 1 : 0;
    out->signal = -1;
    glob_t g;
    int best = 0;
    if (glob("/sys/class/net/*", 0, NULL, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc; i++) {
            const char *name = strrchr(g.gl_pathv[i], '/');
            if (!name) continue;
            name++;
            if (!strcmp(name, "lo") || strlen(name) > 15) continue;
            char path[128];
            int wifi = 0;
            snprintf(path, sizeof(path), "/sys/class/net/%s/wireless", name);
            if (access(path, F_OK) == 0) wifi = 1;
            snprintf(path, sizeof(path), "/sys/class/net/%s/device", name);
            /* Skip virtual interfaces (bridges, veth, tun) that are not Wi-Fi. */
            if (!wifi && access(path, F_OK) != 0) continue;
            int up = 0;
            snprintf(path, sizeof(path), "/sys/class/net/%s/operstate", name);
            FILE *f = fopen(path, "r");
            if (f) {
                char st[32] = {0};
                if (fgets(st, sizeof(st), f) && !strncmp(st, "up", 2)) up = 1;
                fclose(f);
            }
            int score = (up ? 2 : 0) + (wifi ? 2 : 1);
            if (score <= best) continue;
            best = score;
            out->kind = wifi ? UI_NET_WIFI : UI_NET_LAN;
            out->up = up;
            out->signal = -1;
            snprintf(out->iface, sizeof(out->iface), "%s", name);
            out->ssid[0] = 0;
            if (wifi) {
                net_read_ssid(name, out->ssid, sizeof(out->ssid));
                out->signal = net_read_quality(name);
            }
        }
        globfree(&g);
    }
    if (!out->enabled) out->up = 0;
}

/* Switch the selected interface on or off (quick panel). Returns 0 on ok. */
static int net_apply_link(int on) {
    int rc = -1;
    if (net_info.kind != UI_NET_NONE) rc = net_ioctl_set_up(net_info.iface, on);
    fprintf(stderr, "valeos: net on=%d iface=%s ok=%d\n", on, net_info.kind != UI_NET_NONE ? net_info.iface : "-", rc == 0);
    fflush(stderr);
    return rc;
}

/* ---------- volume bar (flat: track, fill and square knob) ---------- */
static void volbar_place(UiVolBar *b, int val) {
    if (!b->box) return;
    if (val < 0) val = 0;
    if (val > 100) val = 100;
    if (b->last_val == val) return;
    b->last_val = val;
    int inner = b->w;
    int fillw = inner * val / 100;
    if (fillw < 0) fillw = 0;
    if (fillw > inner) fillw = inner;
    lv_obj_set_width(b->fill, fillw);
    int kx = inner * val / 100 - 4;
    if (kx < 0) kx = 0;
    if (kx > inner - 8) kx = inner - 8;
    lv_obj_set_pos(b->knob, kx, (b->h - 16) / 2);
}

static void volbar_build(UiVolBar *b, lv_obj_t *parent, int x, int y, int w, int h) {
    b->box = lv_obj_create(parent);
    b->w = w;
    b->h = h;
    lv_obj_set_pos(b->box, x, y);
    lv_obj_set_size(b->box, w, h);
    set_style(b->box, C_LINE, C_LINE, 0);
    lv_obj_set_style_bg_opa(b->box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(b->box, 0, 0);
    lv_obj_clear_flag(b->box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(b->box, LV_OBJ_FLAG_CLICKABLE);
    b->track = lv_obj_create(b->box);
    lv_obj_set_pos(b->track, 0, (h - 6) / 2);
    lv_obj_set_size(b->track, w, 6);
    set_style(b->track, C_LINE, C_LINE, 0);
    lv_obj_clear_flag(b->track, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(b->track, LV_OBJ_FLAG_SCROLLABLE);
    b->fill = lv_obj_create(b->box);
    lv_obj_set_pos(b->fill, 0, (h - 6) / 2);
    lv_obj_set_size(b->fill, 0, 6);
    set_style(b->fill, C_AMBER, C_AMBER, 0);
    lv_obj_clear_flag(b->fill, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(b->fill, LV_OBJ_FLAG_SCROLLABLE);
    b->knob = lv_obj_create(b->box);
    lv_obj_set_size(b->knob, 8, 16);
    set_style(b->knob, C_TEXT, C_TEXT, 0);
    lv_obj_clear_flag(b->knob, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(b->knob, LV_OBJ_FLAG_SCROLLABLE);
    b->last_val = -1;
    volbar_place(b, settings.volume);
}

static void volbar_destroy(UiVolBar *b) {
    memset(b, 0, sizeof(*b));
}

/* ---------- mute icon (three flat blocks and a slash when muted) ---------- */
static void mute_icon_apply(void) {
    uint32_t c = settings.muted ? C_RED : C_TEXT;
    for (int i = 0; i < 3; i++) {
        if (mute_blocks[i]) lv_obj_set_style_bg_color(mute_blocks[i], lv_color_hex(c), 0);
    }
    if (mute_slash) {
        if (settings.muted) lv_obj_clear_flag(mute_slash, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(mute_slash, LV_OBJ_FLAG_HIDDEN);
    }
}

/* ---------- saving helper for the quick controls ---------- */
/* Copy the quick-controlled fields into the saved settings and write the file. */
static void quick_save_fields(int theme, int volume, int muted, int notify, int net_on) {
    if (theme >= 0) saved_settings.theme = settings.theme;
    if (volume) { saved_settings.volume = settings.volume; saved_settings.muted = settings.muted; }
    if (muted) saved_settings.muted = settings.muted;
    if (notify) saved_settings.notify_allowed = settings.notify_allowed;
    if (net_on) saved_settings.net_on = settings.net_on;
    if (settings_save() != 0) {
        fprintf(stderr, "valeos: settings not saved\n");
        fflush(stderr);
    }
    if (wm.w[WIN_SETTINGS].exists && !wm.w[WIN_SETTINGS].minimized) render_window(WIN_SETTINGS);
}

static lv_obj_t *quick_vol_val, *quick_mute_btn;
static void quick_rebuild_async(void *p);

/* Update the slider positions, value labels and the mute icon everywhere.
 * Every write is guarded by a value check so a quiet second redraws nothing. */
static void volume_ui_sync(void) {
    static int last_muted = -1;
    volbar_place(&top_volbar, settings.volume);
    volbar_place(&quick_volbar, settings.volume);
    if (last_muted != settings.muted) {
        last_muted = settings.muted;
        mute_icon_apply();
        if (quick_mute_btn) {
            const char *mt = settings.muted ? L("Ton an", "Unmute") : L("Stumm", "Mute");
            lv_obj_t *ml = lv_obj_get_child(quick_mute_btn, 0);
            if (ml) lv_label_set_text(ml, mt);
            lv_obj_set_style_border_color(quick_mute_btn, lv_color_hex(settings.muted ? C_AMBER : C_LINE), 0);
            lv_obj_set_style_border_width(quick_mute_btn, settings.muted ? 2 : 1, 0);
        }
    }
    if (quick_vol_val) {
        char v[24];
        if (settings.muted) snprintf(v, sizeof(v), "%s", L("Aus", "Off"));
        else snprintf(v, sizeof(v), "%d", settings.volume);
        if (strcmp(lv_label_get_text(quick_vol_val), v) != 0) lv_label_set_text(quick_vol_val, v);
    }
}

static void volume_set_from_point(UiVolBar *b, lv_event_t *e) {
    (void)e;
    lv_indev_t *in = lv_indev_get_act();
    if (!in || !b->box) return;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    lv_area_t a;
    lv_obj_get_coords(b->box, &a);
    int rel = p.x - a.x1;
    if (rel < 0) rel = 0;
    if (rel > b->w - 1) rel = b->w - 1;
    int val = b->w > 1 ? (rel * 100 + (b->w - 1) / 2) / (b->w - 1) : 0;
    if (val < 0) val = 0;
    if (val > 100) val = 100;
    if (val == settings.volume && !settings.muted) return;
    settings.volume = val;
    settings.muted = 0;
    volume_ui_sync();
}

/* Pressed/moving sets the volume live, releasing writes the file once. */
static void volbar_event_cb(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    UiVolBar *b = (UiVolBar *)lv_event_get_user_data(e);
    if (!b) return;
    if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING) {
        volume_set_from_point(b, e);
    } else if (code == LV_EVENT_RELEASED) {
        volume_set_from_point(b, e);
        fprintf(stderr, "valeos: volume %d muted=%d\n", settings.volume, settings.muted);
        fflush(stderr);
        quick_save_fields(0, 1, 0, 0, 0);
    }
}

static void volume_step(int delta) {
    int v = settings.volume + delta;
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    settings.volume = v;
    settings.muted = 0;
    volume_ui_sync();
    fprintf(stderr, "valeos: volume %d muted=%d\n", settings.volume, settings.muted);
    fflush(stderr);
    quick_save_fields(0, 1, 0, 0, 0);
}

static void mute_toggle(void) {
    settings.muted = settings.muted ? 0 : 1;
    volume_ui_sync();
    fprintf(stderr, "valeos: muted=%d volume=%d\n", settings.muted, settings.volume);
    fflush(stderr);
    quick_save_fields(0, 0, 1, 0, 0);
}

static void mute_btn_cb(lv_event_t *e) {
    (void)e;
    mute_toggle();
}

/* ---------- top bar widgets ---------- */
static void quick_toggle(void);
static void cal_toggle(void);

static void top_net_cb(lv_event_t *e) {
    (void)e;
    quick_toggle();
}

static void top_clock_cb(lv_event_t *e) {
    (void)e;
    toast_close();
    cal_toggle();
}

/* Refresh the network, clock, volume bar and mute icon. Called once a second
 * from the clock timer and after every change. Labels are only written when
 * the text changed, so a quiet system does not redraw the bar. */
static void topbar_update(void) {
    char nl[64], dt[48], hm[32], clock[96];
    ui_net_line(&net_info, settings.lang, nl, sizeof(nl));
    static char last_nl[64] = "", last_hint[64] = "", last_clock[96] = "";
    static int last_dot = -1;
    if (top_net_lbl && strcmp(nl, last_nl) != 0) {
        snprintf(last_nl, sizeof(last_nl), "%s", nl);
        lv_label_set_text(top_net_lbl, nl);
    }
    if (task_status_lbl && strcmp(nl, last_hint) != 0) {
        /* The taskbar keeps the short network line. */
        snprintf(last_hint, sizeof(last_hint), "%s", nl);
        lv_label_set_text(task_status_lbl, nl);
    }
    if (top_net_dot) {
        int st = net_info.kind == UI_NET_NONE || !net_info.enabled ? 0 : (net_info.up ? 2 : 1);
        if (st != last_dot) {
            last_dot = st;
            uint32_t c = st == 2 ? C_GREEN : (st == 1 ? C_AMBER : C_MUTED);
            lv_obj_set_style_bg_color(top_net_dot, lv_color_hex(c), 0);
        }
    }
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    if (ui_fmt_clock_ex(tm.tm_hour, tm.tm_min, tm.tm_sec, settings.clock12, settings.show_seconds, hm, sizeof(hm)) != 0)
        snprintf(hm, sizeof(hm), "--:--");
    if (ui_fmt_date(tm.tm_wday, tm.tm_mday, tm.tm_mon + 1, tm.tm_year + 1900, settings.lang, dt, sizeof(dt)) != 0)
        snprintf(dt, sizeof(dt), "--.--.----");
    snprintf(clock, sizeof(clock), "%s   %s", dt, hm);
    if (top_clock_lbl && strcmp(clock, last_clock) != 0) {
        snprintf(last_clock, sizeof(last_clock), "%s", clock);
        lv_label_set_text(top_clock_lbl, clock);
    }
    volume_ui_sync();
}

/* ---------- quick panel ---------- */
#define QP_W 388
#define QP_H 500
static lv_obj_t *quick_backdrop, *quick_panel, *quick_net_title, *quick_net_hint, *quick_net_dot;
static lv_obj_t *quick_theme_btns[3], *quick_notify_btns[2];

static void quick_close_async(void *p) {
    (void)p;
    quick_close();
}

static void quick_rebuild_async(void *p) {
    (void)p;
    quick_close();
    quick_build();
}

static void quick_backdrop_cb(lv_event_t *e) {
    (void)e;
    lv_async_call(quick_close_async, NULL);
}

static void quick_consume_cb(lv_event_t *e) { (void)e; }

static void quick_close_cb(lv_event_t *e) {
    (void)e;
    lv_async_call(quick_close_async, NULL);
}

/* Footer buttons of the quick panel (0.1.0-beta.21): jump straight to the
 * network settings (WLAN list, password) or to all settings. */
static void quick_open_cb(lv_event_t *e) {
    int which = (int)(intptr_t)lv_event_get_user_data(e);
    quick_close();
    settings_search[0] = 0;
    if (which == 1) {
        settings_tab = ST_LOOK;
    } else {
        settings_tab = ST_NETWORK;
    }
    net_tab_changed(settings_tab);
    open_app(APP_SETTINGS);
    fprintf(stderr, "valeos: quick open destination=%d\n", which);
    fflush(stderr);
}

static void quick_net_cb(lv_event_t *e) {
    int on = (int)(intptr_t)lv_event_get_user_data(e) ? 1 : 0;
    settings.net_on = on;
    quick_save_fields(0, 0, 0, 0, 1);
    net_read_hw(&net_info);
    net_apply_link(on);
    net_read_hw(&net_info);
    clock_update_cb(NULL);
    lv_async_call(quick_rebuild_async, NULL);
}

static void quick_theme_cb(lv_event_t *e) {
    int t = (int)(intptr_t)lv_event_get_user_data(e);
    if (t < 0 || t > 2) t = 0;
    settings.theme = t;
    /* Save first, then apply: settings_apply() rebuilds the open quick panel
     * once (chrome_layout_apply), so no second rebuild is queued here
     * (0.1.0-beta.14). */
    quick_save_fields(1, 0, 0, 0, 0);
    settings_apply();
}

static void quick_notify_cb(lv_event_t *e) {
    settings.notify_allowed = (int)(intptr_t)lv_event_get_user_data(e) ? 1 : 0;
    fprintf(stderr, "valeos: notify allowed=%d\n", settings.notify_allowed);
    fflush(stderr);
    quick_save_fields(0, 0, 0, 1, 0);
    lv_async_call(quick_rebuild_async, NULL);
}

static void quick_vol_cb(lv_event_t *e) {
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    if (code == 1000) volume_step(10);
    else if (code == -1000) volume_step(-10);
    else if (code == 999) mute_toggle();
}

/* Rebuild the quick panel from the current state. */
static void quick_build(void) {
    if (lock_is_active()) return;
    if (context_is_open) context_close();
    if (start_open) start_menu_set_open(0);
    if (notif_is_open) notif_close();
    if (cal_is_open) cal_close();
    preview_hide();
    int work_y, work_h;
    ui_work_area(H, settings.taskbar_top, TOP_H, TASK_H, &work_y, &work_h);
    quick_backdrop = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(quick_backdrop, 0, 0);
    lv_obj_set_size(quick_backdrop, W, H);
    set_style(quick_backdrop, C_BG, C_BG, 0);
    lv_obj_set_style_bg_opa(quick_backdrop, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(quick_backdrop, 0, 0);
    lv_obj_clear_flag(quick_backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(quick_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(quick_backdrop, quick_backdrop_cb, LV_EVENT_CLICKED, NULL);

    quick_panel = lv_obj_create(quick_backdrop);
    lv_obj_set_pos(quick_panel, W - QP_W - 8, work_y + 8);
    lv_obj_set_size(quick_panel, QP_W, QP_H);
    set_style(quick_panel, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(quick_panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(quick_panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(quick_panel, quick_consume_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *bar = lv_obj_create(quick_panel);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, QP_W - 2, 3);
    set_style(bar, C_AMBER, C_AMBER, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    make_label(quick_panel, L("Schnellzugriff", "Quick access"), 16, 14, QP_W - 70, 0, C_TEXT, &valeos_font_20);
    make_btn(quick_panel, "×", QP_W - 46, 12, 32, 32, 0, quick_close_cb, NULL);

    /* Network. */
    make_label(quick_panel, L("NETZWERK", "NETWORK"), 16, 58, QP_W - 32, 0, C_MUTED, &valeos_font_14);
    quick_net_dot = lv_obj_create(quick_panel);
    lv_obj_set_pos(quick_net_dot, 16, 90);
    lv_obj_set_size(quick_net_dot, 10, 10);
    uint32_t dc = net_info.kind == UI_NET_NONE || !net_info.enabled ? C_MUTED : (net_info.up ? C_GREEN : C_AMBER);
    set_style(quick_net_dot, dc, dc, 0);
    lv_obj_clear_flag(quick_net_dot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(quick_net_dot, LV_OBJ_FLAG_SCROLLABLE);
    char nl[64], hint[64];
    ui_net_line(&net_info, settings.lang, nl, sizeof(nl));
    ui_net_hint(&net_info, settings.lang, hint, sizeof(hint));
    quick_net_title = make_label(quick_panel, nl, 34, 84, QP_W - 52, 0, C_TEXT, &valeos_font_16);
    quick_net_hint = make_label(quick_panel, hint, 16, 110, QP_W - 32, 0, C_MUTED, &valeos_font_14);
    (void)quick_net_title; (void)quick_net_hint;
    if (net_info.kind != UI_NET_NONE) {
        char iptxt[32];
        snprintf(iptxt, sizeof(iptxt), "%s: %s", L("Anschluss", "Interface"), net_info.iface);
        make_label(quick_panel, iptxt, 16, 136, 150, 0, C_MUTED, &valeos_font_14);
        make_btn(quick_panel, L("An", "On"), 176, 130, 88, 32, settings.net_on, quick_net_cb, (void *)(intptr_t)1);
        make_btn(quick_panel, L("Aus", "Off"), 272, 130, 88, 32, !settings.net_on, quick_net_cb, (void *)(intptr_t)0);
    } else {
        make_btn(quick_panel, L("An", "On"), 176, 130, 88, 32, settings.net_on, quick_net_cb, (void *)(intptr_t)1);
        make_btn(quick_panel, L("Aus", "Off"), 272, 130, 88, 32, !settings.net_on, quick_net_cb, (void *)(intptr_t)0);
    }
    lv_obj_t *sep = lv_obj_create(quick_panel);
    lv_obj_set_pos(sep, 0, 176);
    lv_obj_set_size(sep, QP_W - 2, 1);
    set_style(sep, C_LINE, C_LINE, 0);
    lv_obj_clear_flag(sep, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(sep, LV_OBJ_FLAG_SCROLLABLE);

    /* Volume. */
    make_label(quick_panel, L("LAUTSTÄRKE", "VOLUME"), 16, 188, QP_W - 32, 0, C_MUTED, &valeos_font_14);
    char vv[24];
    if (settings.muted) snprintf(vv, sizeof(vv), "%s", L("Aus", "Off"));
    else snprintf(vv, sizeof(vv), "%d", settings.volume);
    quick_vol_val = make_label(quick_panel, vv, QP_W - 92, 228, 66, 0, C_TEXT, &valeos_font_20);
    lv_obj_set_style_text_align(quick_vol_val, LV_TEXT_ALIGN_RIGHT, 0);
    memset(&quick_volbar, 0, sizeof(quick_volbar));
    volbar_build(&quick_volbar, quick_panel, 16, 232, QP_W - 128, 20);
    lv_obj_add_event_cb(quick_volbar.box, volbar_event_cb, LV_EVENT_PRESSED, &quick_volbar);
    lv_obj_add_event_cb(quick_volbar.box, volbar_event_cb, LV_EVENT_PRESSING, &quick_volbar);
    lv_obj_add_event_cb(quick_volbar.box, volbar_event_cb, LV_EVENT_RELEASED, &quick_volbar);
    quick_vol_lbl = 1;
    make_btn(quick_panel, "-", 16, 268, 56, 36, 0, quick_vol_cb, (void *)(intptr_t)(-1000));
    make_btn(quick_panel, "+", 80, 268, 56, 36, 0, quick_vol_cb, (void *)(intptr_t)1000);
    quick_mute_btn = make_btn(quick_panel, settings.muted ? L("Ton an", "Unmute") : L("Stumm", "Mute"),
                              148, 268, 140, 36, 0, quick_vol_cb, (void *)(intptr_t)999);
    if (settings.muted) {
        lv_obj_set_style_border_color(quick_mute_btn, lv_color_hex(C_AMBER), 0);
        lv_obj_set_style_border_width(quick_mute_btn, 2, 0);
    }
    lv_obj_t *sep2 = lv_obj_create(quick_panel);
    lv_obj_set_pos(sep2, 0, 318);
    lv_obj_set_size(sep2, QP_W - 2, 1);
    set_style(sep2, C_LINE, C_LINE, 0);
    lv_obj_clear_flag(sep2, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(sep2, LV_OBJ_FLAG_SCROLLABLE);

    /* Theme. */
    make_label(quick_panel, L("DARSTELLUNG", "APPEARANCE"), 16, 330, QP_W - 32, 0, C_MUTED, &valeos_font_14);
    const char *tde[3] = { "Dunkel", "Hell", "Automatisch" };
    const char *ten[3] = { "Dark", "Light", "Automatic" };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *b = make_btn(quick_panel, L(tde[i], ten[i]), 16 + i * 120, 350, 112, 36,
                               settings.theme == i, quick_theme_cb, (void *)(intptr_t)i);
        quick_theme_btns[i] = b;
    }
    lv_obj_t *sep3 = lv_obj_create(quick_panel);
    lv_obj_set_pos(sep3, 0, 400);
    lv_obj_set_size(sep3, QP_W - 2, 1);
    set_style(sep3, C_LINE, C_LINE, 0);
    lv_obj_clear_flag(sep3, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(sep3, LV_OBJ_FLAG_SCROLLABLE);

    /* Notifications. */
    make_label(quick_panel, L("BENACHRICHTIGUNGEN", "NOTIFICATIONS"), 16, 406, QP_W - 32, 0, C_MUTED, &valeos_font_14);
    quick_notify_btns[0] = make_btn(quick_panel, L("An", "On"), 16, 424, 112, 32, settings.notify_allowed,
                                    quick_notify_cb, (void *)(intptr_t)1);
    quick_notify_btns[1] = make_btn(quick_panel, L("Aus", "Off"), 136, 424, 112, 32, !settings.notify_allowed,
                                    quick_notify_cb, (void *)(intptr_t)0);
    make_label(quick_panel, settings.notify_allowed ? L("Eingeblendet", "Shown") : L("Blockiert", "Blocked"),
               262, 432, QP_W - 278, 0, C_MUTED, &valeos_font_14);

    /* Footer: straight to the network page and to all settings. */
    lv_obj_t *sep4 = lv_obj_create(quick_panel);
    lv_obj_set_pos(sep4, 0, 462);
    lv_obj_set_size(sep4, QP_W - 2, 1);
    set_style(sep4, C_LINE, C_LINE, 0);
    lv_obj_clear_flag(sep4, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(sep4, LV_OBJ_FLAG_SCROLLABLE);
    make_btn(quick_panel, L("Netzwerk", "Network"), 16, 468, 172, 28, 0, quick_open_cb, (void *)(intptr_t)0);
    make_btn(quick_panel, L("Einstellungen", "Settings"), 196, 468, 176, 28, 0, quick_open_cb, (void *)(intptr_t)1);

    lv_obj_move_foreground(quick_backdrop);
    if (topbar) lv_obj_move_foreground(topbar);
    if (taskbar) lv_obj_move_foreground(taskbar);
    if (win_preview) lv_obj_move_foreground(win_preview);
    quick_is_open = 1;
    clock_update_cb(NULL);
    fprintf(stderr, "valeos: quick open net=\"%s\" theme=%d volume=%d muted=%d notify=%d\n",
            nl, settings.theme, settings.volume, settings.muted, settings.notify_allowed);
    fflush(stderr);
    update_chrome();
}

static void quick_close(void) {
    if (quick_backdrop) {
        lv_obj_del(quick_backdrop);
        quick_backdrop = NULL;
        quick_panel = NULL;
        quick_net_title = quick_net_hint = quick_net_dot = NULL;
        quick_vol_val = NULL;
        quick_mute_btn = NULL;
        quick_theme_btns[0] = quick_theme_btns[1] = quick_theme_btns[2] = NULL;
        quick_notify_btns[0] = quick_notify_btns[1] = NULL;
        quick_vol_lbl = 0;
        volbar_destroy(&quick_volbar);
    }
    if (quick_is_open) {
        quick_is_open = 0;
        update_chrome();
    }
}

static void quick_toggle(void) {
    if (quick_is_open) quick_close();
    else quick_build();
}

/* ---------- calendar ---------- */
#define CAL_W 292
static lv_obj_t *cal_backdrop, *cal_panel;
/* Month shown in the calendar (0 = current month). Closed resets to today. */
static int cal_view_year = 0, cal_view_month = 0;

static void cal_close(void);
static void cal_build(void);

static void cal_step_cb(lv_event_t *e) {
    int delta = (int)(intptr_t)lv_event_get_user_data(e);
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    int ty = tm.tm_year + 1900, tmom = tm.tm_mon + 1;
    int y = cal_view_year ? cal_view_year : ty;
    int m = cal_view_month ? cal_view_month : tmom;
    int ny = y, nm = m;
    if (ui_cal_month_step(y, m, delta, &ny, &nm) != 0) return;
    cal_close();
    if (ny == ty && nm == tmom) {
        cal_view_year = 0;
        cal_view_month = 0;
    } else {
        cal_view_year = ny;
        cal_view_month = nm;
    }
    cal_build();
}

static void cal_today_cb(lv_event_t *e) {
    (void)e;
    cal_close();
    cal_view_year = 0;
    cal_view_month = 0;
    cal_build();
}

static void cal_close_async(void *p) {
    (void)p;
    cal_close();
}

static void cal_backdrop_cb(lv_event_t *e) {
    (void)e;
    lv_async_call(cal_close_async, NULL);
}

static void cal_consume_cb(lv_event_t *e) { (void)e; }

static void cal_close_cb(lv_event_t *e) {
    (void)e;
    lv_async_call(cal_close_async, NULL);
}

/* Build the month calendar for today (Monday first, today highlighted). */
static void cal_build(void) {
    if (lock_is_active()) return;
    if (context_is_open) context_close();
    if (start_open) start_menu_set_open(0);
    if (notif_is_open) notif_close();
    if (quick_is_open) quick_close();
    preview_hide();
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    int year = tm.tm_year + 1900, month = tm.tm_mon + 1, today = tm.tm_mday;
    int view_year = cal_view_year ? cal_view_year : year;
    int view_month = cal_view_month ? cal_view_month : month;
    int is_today = (view_year == year && view_month == month);
    int days = ui_cal_days_in_month(view_year, view_month);
    int first = ui_cal_first_weekday(view_year, view_month);
    int rows = (first + days + 6) / 7;
    if (rows < 1) rows = 1;
    int cal_h = 82 + rows * 34 + 44;

    int work_y, work_h;
    ui_work_area(H, settings.taskbar_top, TOP_H, TASK_H, &work_y, &work_h);
    cal_backdrop = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(cal_backdrop, 0, 0);
    lv_obj_set_size(cal_backdrop, W, H);
    set_style(cal_backdrop, C_BG, C_BG, 0);
    lv_obj_set_style_bg_opa(cal_backdrop, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cal_backdrop, 0, 0);
    lv_obj_clear_flag(cal_backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(cal_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(cal_backdrop, cal_backdrop_cb, LV_EVENT_CLICKED, NULL);

    cal_panel = lv_obj_create(cal_backdrop);
    lv_obj_set_pos(cal_panel, W - CAL_W - 8, work_y + 8);
    lv_obj_set_size(cal_panel, CAL_W, cal_h);
    set_style(cal_panel, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(cal_panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(cal_panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(cal_panel, cal_consume_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *bar = lv_obj_create(cal_panel);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, CAL_W - 2, 3);
    set_style(bar, C_AMBER, C_AMBER, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    char head[48];
    snprintf(head, sizeof(head), "%s %d", ui_month_name(view_month, settings.lang), view_year);
    make_label(cal_panel, head, 16, 14, 0, 0, C_TEXT, &valeos_font_20);
    make_btn(cal_panel, "<", CAL_W - 118, 12, 32, 32, 0, cal_step_cb, (void *)(intptr_t)(-1));
    make_btn(cal_panel, ">", CAL_W - 82, 12, 32, 32, 0, cal_step_cb, (void *)(intptr_t)1);
    make_btn(cal_panel, "×", CAL_W - 46, 12, 32, 32, 0, cal_close_cb, NULL);

    int gx = (CAL_W - 7 * 36) / 2;
    for (int c = 0; c < 7; c++) {
        lv_obj_t *wl = make_label(cal_panel, ui_weekday_short_lang((c + 1) % 7, settings.lang), gx + c * 36, 54, 36, 0,
                                  C_MUTED, &valeos_font_14);
        lv_obj_set_style_text_align(wl, LV_TEXT_ALIGN_CENTER, 0);
    }
    lv_obj_t *sep = lv_obj_create(cal_panel);
    lv_obj_set_pos(sep, 12, 74);
    lv_obj_set_size(sep, CAL_W - 26, 1);
    set_style(sep, C_LINE, C_LINE, 0);
    lv_obj_clear_flag(sep, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(sep, LV_OBJ_FLAG_SCROLLABLE);
    for (int d = 1; d <= days; d++) {
        int idx = first + d - 1;
        int r = idx / 7, c = idx % 7;
        int x = gx + c * 36, y = 82 + r * 34;
        char num[16];
        snprintf(num, sizeof(num), "%d", d);
        if (d == today && is_today) {
            lv_obj_t *cell = lv_obj_create(cal_panel);
            lv_obj_set_pos(cell, x + 2, y);
            lv_obj_set_size(cell, 32, 30);
            set_style(cell, C_AMBER, C_AMBER, 0);
            lv_obj_clear_flag(cell, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_clear_flag(cell, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_t *tl = make_label(cell, num, 0, 0, 32, 30, C_DARK, &valeos_font_16);
            lv_obj_set_style_text_align(tl, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_center(tl);
        } else {
            lv_obj_t *dl = make_label(cal_panel, num, x, y + 4, 36, 0, C_TEXT, &valeos_font_16);
            lv_obj_set_style_text_align(dl, LV_TEXT_ALIGN_CENTER, 0);
        }
    }
    /* Footer: jump back to the current month from any month view. */
    int fy = 82 + rows * 34 + 6;
    make_btn(cal_panel, L("Heute", "Today"), 16, fy, 84, 30, is_today ? 0 : 1, cal_today_cb, NULL);
    if (!is_today) {
        char foot[64];
        snprintf(foot, sizeof(foot), "%s %d", ui_month_name(view_month, settings.lang), view_year);
        lv_obj_t *fl = make_label(cal_panel, foot, 108, fy + 7, CAL_W - 124, 0, C_MUTED, &valeos_font_14);
        lv_obj_set_style_text_align(fl, LV_TEXT_ALIGN_RIGHT, 0);
    }
    lv_obj_move_foreground(cal_backdrop);
    if (topbar) lv_obj_move_foreground(topbar);
    if (taskbar) lv_obj_move_foreground(taskbar);
    if (win_preview) lv_obj_move_foreground(win_preview);
    cal_is_open = 1;
    fprintf(stderr, "valeos: calendar open year=%d month=%d today=%d first=%d days=%d rows=%d view=%d\n",
            year, month, today, first, days, rows, is_today ? 0 : 1);
    fflush(stderr);
    update_chrome();
}

static void cal_close(void) {
    if (cal_backdrop) {
        lv_obj_del(cal_backdrop);
        cal_backdrop = NULL;
        cal_panel = NULL;
    }
    cal_view_year = 0;
    cal_view_month = 0;
    if (cal_is_open) {
        cal_is_open = 0;
        update_chrome();
    }
}

static void cal_toggle(void) {
    if (cal_is_open) cal_close();
    else cal_build();
}

/* Close both top-bar panels (used by the start menu, notifications and lock). */
static void top_panels_close(void) {
    if (quick_is_open) quick_close();
    if (cal_is_open) cal_close();
}
