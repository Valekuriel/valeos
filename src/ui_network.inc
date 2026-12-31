/* ---------- Settings > Netzwerk: WLAN and LAN on the running system ----------
 * Included from ui.c after ui_topbar.inc. Every system command runs through
 * scripts/valeos-network.sh in a forked child; the UI polls with waitpid(WNOHANG)
 * on a paused LVGL timer, so scans, connects and the DHCP wait never block the
 * shell. Output is read from a private 0600 temp file; passwords go to the
 * child on stdin and never appear in argv. No Wi-Fi hardware is a normal state,
 * not a crash. The top bar is refreshed from the snapshot without blocking. */

enum {
    NET_JOB_NONE = 0,
    NET_JOB_SCAN,
    NET_JOB_CONNECT,
    NET_JOB_FORGET,
    NET_JOB_WIFI_ON,
    NET_JOB_WIFI_OFF
};

static UiNetStatus netst;
static UiWifiNet net_networks[UI_NET_NET_MAX];
static int net_networks_n = 0;
static char net_saved[UI_NET_NET_MAX][UI_NET_SSID_MAX];
static int net_saved_n = 0;
static int net_loaded = 0;
static int net_job = NET_JOB_NONE;
static int net_silent_scan = 0;
static pid_t net_pid = -1;
static char net_out_path[96] = "";
static char net_msg[256] = "";
static int net_msg_kind = 0; /* 0 = info, 1 = ok, 2 = error */
static char net_dialog_ssid[UI_NET_SSID_MAX] = "";
static char net_dialog_msg[192] = "";
static int net_pw_dialog = 0;
static lv_obj_t *net_pw_ta = NULL;
static lv_timer_t *net_timer = NULL;
static int net_auto_started = 0;

static void net_job_timer_cb(lv_timer_t *t);
static void net_finish_job(int job, int rc, const char *out);

static const char *net_script_path(void) {
    const char *p = getenv("VALEOS_NET_SCRIPT");
    return (p && p[0]) ? p : "/usr/lib/valeos/valeos-network.sh";
}

static void net_set_msg(const char *text, int kind) {
    snprintf(net_msg, sizeof(net_msg), "%s", text ? text : "");
    net_msg_kind = kind;
    settings_status[0] = 0;
}

static void net_render_if_open(void) {
    if (wm.w[WIN_SETTINGS].exists && settings_tab == ST_NETWORK) render_window(WIN_SETTINGS);
}

/* Start one helper command in the background. Returns 1 when a child runs. */
static int net_spawn_job(const char *cmd, const char *arg, const char *input, int job) {
    if (net_job != NET_JOB_NONE || net_pid > 0 || !cmd) return 0;
    char path[] = "/tmp/valeos-net-XXXXXX";
    int outfd = mkstemp(path);
    if (outfd < 0) {
        nt_str:
        net_set_msg(L("Temporäre Datei nicht verfügbar.", "Temporary file not available."), 2);
        return 0;
    }
    fchmod(outfd, 0600);
    int pfd[2] = { -1, -1 };
    if (input && pipe(pfd) != 0) {
        close(outfd);
        unlink(path);
        goto nt_str;
    }
    pid_t pid = fork();
    if (pid < 0) {
        if (input) { close(pfd[0]); close(pfd[1]); }
        close(outfd);
        unlink(path);
        goto nt_str;
    }
    if (pid == 0) {
        if (input) {
            dup2(pfd[0], 0);
            close(pfd[0]);
            close(pfd[1]);
        } else {
            int nfd = open("/dev/null", O_RDONLY);
            if (nfd >= 0) { dup2(nfd, 0); close(nfd); }
        }
        dup2(outfd, 1);
        dup2(outfd, 2);
        if (outfd > 2) close(outfd);
        const char *script = net_script_path();
        execl(script, script, cmd, arg ? arg : "", (char *)NULL);
        _exit(127);
    }
    if (input) {
        close(pfd[0]);
        size_t len = strlen(input);
        size_t off = 0;
        while (off < len) {
            ssize_t w = write(pfd[1], input + off, len - off);
            if (w <= 0) break;
            off += (size_t)w;
        }
        close(pfd[1]);
    }
    close(outfd);
    net_pid = pid;
    net_job = job;
    snprintf(net_out_path, sizeof(net_out_path), "%s", path);
    if (!net_timer) net_timer = lv_timer_create(net_job_timer_cb, 60, NULL);
    if (net_timer) {
        lv_timer_set_period(net_timer, 60);
        lv_timer_resume(net_timer);
    }
    return 1;
}

static void net_job_timer_cb(lv_timer_t *t) {
    (void)t;
    if (net_job == NET_JOB_NONE || net_pid <= 0) {
        if (net_timer) lv_timer_pause(net_timer);
        return;
    }
    int st = 0;
    pid_t r = waitpid(net_pid, &st, WNOHANG);
    if (r == 0) return;
    int rc = (r == net_pid && WIFEXITED(st)) ? WEXITSTATUS(st) : 1;
    net_pid = -1;
    if (net_timer) lv_timer_pause(net_timer);
    char out[8192];
    out[0] = 0;
    if (net_out_path[0]) {
        FILE *f = fopen(net_out_path, "r");
        if (f) {
            size_t n = fread(out, 1, sizeof(out) - 1, f);
            out[n] = 0;
            fclose(f);
        }
        unlink(net_out_path);
        net_out_path[0] = 0;
    }
    int job = net_job;
    net_job = NET_JOB_NONE;
    net_finish_job(job, rc, out);
}

static void net_start_scan_now(int silent, int render) {
    if (net_job != NET_JOB_NONE) return;
    net_silent_scan = silent;
    if (!silent) net_set_msg(L("Suche WLAN-Netze ...", "Scanning for Wi-Fi networks ..."), 0);
    net_spawn_job("scan", NULL, NULL, NET_JOB_SCAN);
    if (render) net_render_if_open();
}

static void net_start_scan(int silent) {
    net_start_scan_now(silent, 1);
}

static void net_finish_job(int job, int rc, const char *out) {
    char code[32] = "";
    char msg[256] = "";
    ui_net_reply_error(out, code, sizeof(code));
    if (rc == 127 && !code[0]) snprintf(code, sizeof(code), "missing_tools");
    int failed = (rc != 0) || code[0];

    UiNetStatus ns;
    int parsed = ui_net_status_parse(out, &ns);
    if (parsed > 0) {
        netst = ns;
        ui_net_status_apply(&netst, settings.net_on, &net_info);
        topbar_update();
    }
    if (job == NET_JOB_SCAN) {
        net_loaded = 1;
        net_networks_n = ui_net_scan_parse(out, net_networks, UI_NET_NET_MAX);
        net_saved_n = ui_net_saved_parse(out, net_saved, UI_NET_NET_MAX);
        if (failed) {
            if (!net_silent_scan) {
                ui_net_error_text(code, settings.lang, msg, sizeof(msg));
                net_set_msg(msg, 2);
            }
        } else {
            if (!net_silent_scan) {
                char line[96];
                snprintf(line, sizeof(line), settings.lang ? "%d Wi-Fi networks found." : "%d WLAN-Netze gefunden.",
                         net_networks_n);
                net_set_msg(line, 1);
            }
        }
    } else if (job == NET_JOB_CONNECT) {
        if (failed) {
            ui_net_error_text(code, settings.lang, msg, sizeof(msg));
            net_set_msg(msg, 2);
            snprintf(net_dialog_msg, sizeof(net_dialog_msg), "%s", msg);
        } else {
            net_pw_dialog = 0;
            net_dialog_msg[0] = 0;
            snprintf(msg, sizeof(msg), settings.lang ? "Connected to %.48s." : "Verbunden mit %.48s.",
                     net_dialog_ssid);
            net_set_msg(msg, 1);
            net_start_scan_now(1, 0);
        }
    } else if (job == NET_JOB_FORGET) {
        if (failed) {
            ui_net_error_text(code, settings.lang, msg, sizeof(msg));
            net_set_msg(msg, 2);
        } else {
            snprintf(msg, sizeof(msg), settings.lang ? "Forgot network %.48s." : "Netzwerk %.48s vergessen.",
                     net_dialog_ssid[0] ? net_dialog_ssid : "?");
            net_set_msg(msg, 1);
            net_start_scan_now(1, 0);
        }
    } else if (job == NET_JOB_WIFI_ON || job == NET_JOB_WIFI_OFF) {
        if (failed) {
            ui_net_error_text(code, settings.lang, msg, sizeof(msg));
            net_set_msg(msg, 2);
        } else {
            net_set_msg(job == NET_JOB_WIFI_ON ? L("WLAN ist an.", "Wi-Fi is on.")
                                               : L("WLAN ist aus.", "Wi-Fi is off."), 1);
            net_start_scan_now(1, 0);
        }
    }
    net_render_if_open();
}

static void net_scan_cb(lv_event_t *e) {
    (void)e;
    net_start_scan(0);
}

static void net_wifi_cb(lv_event_t *e) {
    int on = (int)(intptr_t)lv_event_get_user_data(e);
    if (net_job != NET_JOB_NONE) return;
    if (!netst.wifi_present) {
        char msg[128];
        ui_net_error_text("no_wifi", settings.lang, msg, sizeof(msg));
        net_set_msg(msg, 2);
        net_render_if_open();
        return;
    }
    net_set_msg(on ? L("Schalte WLAN ein ...", "Switching Wi-Fi on ...")
                   : L("Schalte WLAN aus ...", "Switching Wi-Fi off ..."), 0);
    net_spawn_job("wifi", on ? "on" : "off", NULL, on ? NET_JOB_WIFI_ON : NET_JOB_WIFI_OFF);
    net_render_if_open();
}

static void net_start_connect(const char *ssid, const char *password, int secure, int render) {
    (void)secure;
    if (net_job != NET_JOB_NONE) return;
    char target[UI_NET_SSID_MAX];
    snprintf(target, sizeof(target), "%s", ssid ? ssid : "");
    snprintf(net_dialog_ssid, sizeof(net_dialog_ssid), "%s", target);
    char input[96];
    snprintf(input, sizeof(input), "%s\n", password ? password : "");
    snprintf(net_dialog_msg, sizeof(net_dialog_msg), "%s", L("Verbinde ...", "Connecting ..."));
    if (!net_spawn_job("connect", net_dialog_ssid, input, NET_JOB_CONNECT)) {
        net_pw_dialog = 0;
        if (render) net_render_if_open();
        return;
    }
    if (render) net_render_if_open();
}

static void net_pick_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= net_networks_n) return;
    UiWifiNet *w = &net_networks[idx];
    if (net_job != NET_JOB_NONE) return;
    if (w->connected) {
        char msg[128];
        snprintf(msg, sizeof(msg), L("Bereits verbunden mit %.48s.", "Already connected to %.48s."), w->ssid);
        net_set_msg(msg, 1);
        net_render_if_open();
        return;
    }
    if (w->secure) {
        snprintf(net_dialog_ssid, sizeof(net_dialog_ssid), "%s", w->ssid);
        net_dialog_msg[0] = 0;
        net_pw_dialog = 1;
        net_msg[0] = 0;
        net_render_if_open();
        return;
    }
    net_start_connect(w->ssid, "", 0, 1);
}

static void net_pw_cancel_cb(lv_event_t *e) {
    (void)e;
    if (net_job == NET_JOB_CONNECT) return;
    net_pw_dialog = 0;
    net_dialog_msg[0] = 0;
    net_render_if_open();
}

static void net_pw_connect_cb(lv_event_t *e) {
    (void)e;
    if (net_job != NET_JOB_NONE) return;
    const char *pw = net_pw_ta ? lv_textarea_get_text(net_pw_ta) : "";
    int chk = ui_net_password_check(pw, 1);
    if (chk != 0) {
        if (chk == 1) snprintf(net_dialog_msg, sizeof(net_dialog_msg), "%s",
                               L("Passwort: 8 bis 63 Zeichen.", "Password: 8 to 63 characters."));
        else if (chk == 2) snprintf(net_dialog_msg, sizeof(net_dialog_msg), "%s",
                                    L("Passwort: höchstens 63 Zeichen.", "Password: at most 63 characters."));
        else snprintf(net_dialog_msg, sizeof(net_dialog_msg), "%s",
                      L("Passwort enthält Steuerzeichen.", "Password contains control characters."));
        net_render_if_open();
        return;
    }
    net_start_connect(net_dialog_ssid, pw, 1, 1);
}

static void net_forget_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= net_saved_n) return;
    if (net_job != NET_JOB_NONE) return;
    char ssid[UI_NET_SSID_MAX];
    snprintf(ssid, sizeof(ssid), "%s", net_saved[idx]);
    net_pw_dialog = 0;
    snprintf(net_dialog_ssid, sizeof(net_dialog_ssid), "%s", ssid);
    net_set_msg(L("Vergesse Netzwerk ...", "Forgetting network ..."), 0);
    net_spawn_job("forget", ssid, NULL, NET_JOB_FORGET);
    net_render_if_open();
}

/* Called by the settings tab switch: leaving the area closes its dialog. */
static void net_tab_changed(int tab) {
    if (tab != ST_NETWORK) {
        net_pw_dialog = 0;
        net_dialog_msg[0] = 0;
    }
}

static void tab_network(lv_obj_t *c) {
    net_pw_ta = NULL;
    if (!net_auto_started && !net_loaded && net_job == NET_JOB_NONE) {
        net_auto_started = 1;
        net_start_scan_now(0, 0);
    }
    int colw = (CW - 72) / 2;
    if (colw < 300) colw = CW - 48;
    int x2 = 24 + colw + 24;
    if (x2 + colw > CW - 24) x2 = CW - 24 - colw;

    /* Left column: WLAN status, controls and scan list. */
    make_label(c, L("WLAN", "Wi-Fi"), 24, 94, 80, 0, C_TEXT, &valeos_font_20);
    char line[192];
    ui_net_wifi_line(&netst, settings.lang, line, sizeof(line));
    make_label(c, line, 106, 99, colw - 86, 0, C_MUTED, &valeos_font_14);
    int by = 124;
    make_btn(c, L("Scannen", "Scan"), 24, by, 96, 32, 0, net_scan_cb, NULL);
    make_btn(c, L("WLAN an", "Wi-Fi on"), 128, by, 104, 32, 0, net_wifi_cb, (void *)(intptr_t)1);
    make_btn(c, L("WLAN aus", "Wi-Fi off"), 240, by, 104, 32, 0, net_wifi_cb, (void *)(intptr_t)0);
    if (net_msg[0])
        make_label(c, net_msg, 24, 162, colw, 20,
                   net_msg_kind == 2 ? C_RED : (net_msg_kind == 1 ? C_GREEN : C_MUTED), &valeos_font_14);
    lv_obj_t *wl = lv_obj_create(c);
    lv_obj_set_pos(wl, 24, 188);
    lv_obj_set_size(wl, colw, 166);
    set_style(wl, C_PANEL, C_LINE, 1);
    lv_obj_set_style_pad_all(wl, 0, 0);
    lv_obj_set_scroll_dir(wl, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(wl, LV_SCROLLBAR_MODE_AUTO);
    if (net_networks_n == 0) {
        const char *empty = net_job == NET_JOB_SCAN ? L("Suche WLAN-Netze ...", "Scanning ...")
                            : (!netst.wifi_present ? L("Kein WLAN-Modul gefunden.", "No Wi-Fi module found.")
                                                   : L("Keine Netze gefunden.", "No networks found."));
        make_label(wl, empty, 10, 10, colw - 20, 0, C_MUTED, &valeos_font_14);
    }
    for (int i = 0; i < net_networks_n; i++) {
        UiWifiNet *w = &net_networks[i];
        int ry = i * 38;
        make_btn(wl, w->ssid, 4, ry + 2, colw - 108, 32, 0, net_pick_cb, (void *)(intptr_t)i);
        const char *state = w->connected ? L("verbunden", "connected")
                          : (w->saved ? L("gespeichert", "saved")
                          : (w->secure ? L("gesichert", "secured") : L("offen", "open")));
        char meta[80];
        snprintf(meta, sizeof(meta), "%d %%\n%s", w->signal, state);
        make_label(wl, meta, colw - 100, ry + 2, 94, 32,
                   w->connected ? C_GREEN : C_MUTED, &valeos_font_14);
    }

    /* Right column: LAN card and saved WLAN networks. */
    make_label(c, L("LAN", "LAN"), x2, 94, 80, 0, C_TEXT, &valeos_font_20);
    ui_net_lan_line(&netst, settings.lang, line, sizeof(line));
    make_label(c, line, x2, 122, colw, 32,
               (netst.lan_up && netst.lan_ip[0]) ? C_GREEN : C_MUTED, &valeos_font_14);
    make_label(c, L("Gespeicherte Netze", "Saved networks"), x2, 158, colw, 0, C_TEXT, &valeos_font_20);
    lv_obj_t *sl = lv_obj_create(c);
    lv_obj_set_pos(sl, x2, 188);
    lv_obj_set_size(sl, colw, 166);
    set_style(sl, C_PANEL, C_LINE, 1);
    lv_obj_set_style_pad_all(sl, 0, 0);
    lv_obj_set_scroll_dir(sl, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(sl, LV_SCROLLBAR_MODE_AUTO);
    if (net_saved_n == 0) {
        make_label(sl, L("Keine gespeicherten Netze.", "No saved networks."), 10, 10, colw - 20, 0,
                   C_MUTED, &valeos_font_14);
    }
    for (int i = 0; i < net_saved_n; i++) {
        int ry = i * 36;
        make_label(sl, net_saved[i], 10, ry + 8, colw - 116, 20, C_TEXT, &valeos_font_16);
        make_btn(sl, L("Vergessen", "Forget"), colw - 104, ry + 2, 96, 32, 0, net_forget_cb,
                 (void *)(intptr_t)i);
    }

    /* Password dialog for a secured network, above the tab content. */
    if (net_pw_dialog) {
        int dw = 440;
        if (dw > CW - 40) dw = CW - 40;
        int dx = (CW - dw) / 2;
        lv_obj_t *dlg = lv_obj_create(c);
        lv_obj_set_pos(dlg, dx, 148);
        lv_obj_set_size(dlg, dw, 210);
        set_style(dlg, C_PANEL, C_AMBER, 2);
        lv_obj_clear_flag(dlg, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(dlg, LV_OBJ_FLAG_CLICKABLE);
        char title[128];
        snprintf(title, sizeof(title), L("Passwort für %.48s", "Password for %.48s"), net_dialog_ssid);
        make_label(dlg, title, 20, 14, dw - 40, 24, C_TEXT, &valeos_font_20);
        net_pw_ta = settings_text_field(dlg, 20, 46, dw - 40, 63, 1, "", L("WLAN-Passwort", "Wi-Fi password"));
        make_label(dlg, L("8 bis 63 Zeichen.", "8 to 63 characters."), 20, 94, dw - 40, 18, C_MUTED,
                   &valeos_font_14);
        if (net_dialog_msg[0])
            make_label(dlg, net_dialog_msg, 20, 116, dw - 40, 34, C_RED, &valeos_font_14);
        else if (net_job == NET_JOB_CONNECT)
            make_label(dlg, L("Verbinde ...", "Connecting ..."), 20, 116, dw - 40, 34, C_MUTED,
                       &valeos_font_14);
        make_btn(dlg, L("Verbinden", "Connect"), 20, 160, 190, 40, 1, net_pw_connect_cb, NULL);
        make_btn(dlg, L("Abbrechen", "Cancel"), dw - 210, 160, 190, 40, 0, net_pw_cancel_cb, NULL);
    }
}
