/* ---------- installer / disk pages ---------- */
typedef struct {
    char disk[128], psize[64], fstype[64], plabel[128], puuid[128], ppath[256];
    char pname[64], pstart[32], pend[32], pclass[32], preason[160];
} Part;
static Part parts[64];
static int nparts = 0;
typedef struct { char path[128], model[128], size[64], pttype[32]; } Disk;
static Disk disks[16];
static int ndisks = 0;
static char scan_note[512] = "";

/* Async install: the daemon keeps the socket open until the install script
 * finishes. The UI reads it from an LVGL timer so the window stays responsive
 * and shows progress while the long operation runs. */
static int install_fd = -1;
static char *install_reply = NULL;
static size_t install_len = 0, install_cap = 0;
static lv_timer_t *install_timer = NULL;
static lv_obj_t *install_bar = NULL, *install_elapsed_lbl = NULL;
static long install_start_ms = 0;
static void install_poll_cb(lv_timer_t *t);

static long ui_mono_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long)ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static void install_async_cancel(void) {
    if (install_timer) { lv_timer_del(install_timer); install_timer = NULL; }
    if (install_fd >= 0) { close(install_fd); install_fd = -1; }
    free(install_reply);
    install_reply = NULL;
    install_len = install_cap = 0;
    install_bar = NULL;
    install_elapsed_lbl = NULL;
    install_pw[0] = 0;
}

static void install_async_start(void) {
    install_reply = malloc(8192);
    if (!install_reply) return;
    install_cap = 8192;
    install_len = 0;
    install_reply[0] = 0;
    install_start_ms = ui_mono_ms();
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    int ok = 0;
    if (fd >= 0) {
        struct sockaddr_un a;
        memset(&a, 0, sizeof(a));
        a.sun_family = AF_UNIX;
        strncpy(a.sun_path, "/run/valeos.sock", sizeof(a.sun_path) - 1);
        /* The password was copied out of the textarea in on_commit() before
         * the confirm page (and with it the textarea) was destroyed. */
        const char *pw = install_pw;
        if (pw[0] && !ui_password_valid(pw)) {
            snprintf(install_reply, install_cap, "ERR|Anmeldepasswort ist ungueltig (%d bis 64 Zeichen, ohne Leerzeichen). Leer lassen = kein Login.\n",
                     ui_password_min_length());
            install_len = strlen(install_reply);
            ok = -1;
        } else if (connect(fd, (struct sockaddr *)&a, sizeof(a)) == 0) {
            char req[256];
            snprintf(req, sizeof(req), "COMMIT %s LOESCHEN %s\n", plan_id, pw);
            (void)!write(fd, req, strlen(req));
            install_pw[0] = 0;
            int fl = fcntl(fd, F_GETFL, 0);
            if (fl >= 0) fcntl(fd, F_SETFL, fl | O_NONBLOCK);
            install_fd = fd;
            ok = 1;
        } else {
            close(fd);
        }
    }
    if (ok == 0) {
        snprintf(install_reply, install_cap, "ERR|Installationsdienst nicht erreichbar. Bitte erneut versuchen.\n");
        install_len = strlen(install_reply);
    }
    install_timer = lv_timer_create(install_poll_cb, 80, NULL);
}

static void install_finish(void) {
    char r[512];
    snprintf(r, sizeof(r), "%s", install_reply ? install_reply : "ERR|Keine Antwort vom Dienst.\n");
    size_t n = strlen(r);
    while (n && (r[n - 1] == '\n' || r[n - 1] == '\r')) r[--n] = 0;
    if (!strncmp(r, "OK|", 3)) {
        snprintf(result_ok, sizeof(result_ok), "1");
        snprintf(result_msg, sizeof(result_msg), "%s", r + 3);
    } else {
        snprintf(result_ok, sizeof(result_ok), "0");
        snprintf(result_msg, sizeof(result_msg), "%s", r + (strncmp(r, "ERR|", 4) == 0 ? 4 : 0));
    }
    int good = result_ok[0] == '1';
    install_async_cancel();
    install_page = IPAGE_RESULT;
    render_window(WIN_INSTALL);
    toast_show(good ? "Installation abgeschlossen." : "Installation fehlgeschlagen. Siehe Meldung im Fenster.", good);
}

static void install_poll_cb(lv_timer_t *t) {
    (void)t;
    long elapsed = ui_mono_ms() - install_start_ms;
    if (install_bar) {
        int v = install_fd >= 0 ? (int)((elapsed / 60) % 71) + 15 : 100;
        lv_bar_set_value(install_bar, v, LV_ANIM_OFF);
    }
    if (install_elapsed_lbl) {
        char e[64];
        snprintf(e, sizeof(e), "Läuft seit %ld s", elapsed / 1000);
        lv_label_set_text(install_elapsed_lbl, e);
    }
    if (install_fd < 0) { install_finish(); return; }
    int done = 0;
    for (;;) {
        if (install_len + 4096 + 1 > install_cap) {
            size_t nc = install_cap * 2;
            char *nb = realloc(install_reply, nc);
            if (!nb) { done = 1; break; }
            install_reply = nb;
            install_cap = nc;
        }
        ssize_t n = read(install_fd, install_reply + install_len, install_cap - install_len - 1);
        if (n > 0) {
            install_len += (size_t)n;
            install_reply[install_len] = 0;
            continue;
        }
        if (n == 0) done = 1;
        else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) done = 1;
        break;
    }
    if (done) install_finish();
}

static void parse_scan(const char *data) {
    nparts = 0;
    ndisks = 0;
    scan_note[0] = 0;
    char *copy = strdup(data ? data : "");
    char *save = NULL;
    for (char *line = strtok_r(copy, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        char *f[16] = {0};
        int nf = 0;
        char *p = line;
        while (nf < 16) {
            f[nf++] = p;
            char *q = strchr(p, '|');
            if (!q) break;
            *q = 0;
            p = q + 1;
        }
        if (!strcmp(f[0], "DISK") && nf >= 6 && ndisks < 16) {
            snprintf(disks[ndisks].path, sizeof(disks[ndisks].path), "%s", f[1]);
            snprintf(disks[ndisks].model, sizeof(disks[ndisks].model), "%s", f[2]);
            snprintf(disks[ndisks].size, sizeof(disks[ndisks].size), "%s", f[3]);
            snprintf(disks[ndisks].pttype, sizeof(disks[ndisks].pttype), "%s", f[4]);
            ndisks++;
        } else if (!strcmp(f[0], "PART") && nf >= 12 && nparts < 64) {
            Part *x = &parts[nparts++];
            memset(x, 0, sizeof(*x));
            snprintf(x->ppath, sizeof(x->ppath), "%s", f[1]);
            snprintf(x->pname, sizeof(x->pname), "%s", f[2]);
            snprintf(x->psize, sizeof(x->psize), "%s", f[3]);
            snprintf(x->fstype, sizeof(x->fstype), "%s", f[4]);
            snprintf(x->plabel, sizeof(x->plabel), "%s", f[5]);
            snprintf(x->puuid, sizeof(x->puuid), "%s", f[6]);
            snprintf(x->pstart, sizeof(x->pstart), "%s", f[7]);
            snprintf(x->pend, sizeof(x->pend), "%s", f[8]);
            snprintf(x->pclass, sizeof(x->pclass), "%s", f[9]);
            snprintf(x->preason, sizeof(x->preason), "%s", f[10]);
            snprintf(x->disk, sizeof(x->disk), "%s", f[11]);
        } else if (!strcmp(f[0], "NOTE")) {
            snprintf(scan_note, sizeof(scan_note), "%s", f[1]);
        }
    }
    free(copy);
}

static void human_size(const char *s, char *out, size_t n) {
    double v = atof(s);
    const char *u = "B";
    if (v >= 1024.0 * 1024 * 1024) { v /= 1024.0 * 1024 * 1024; u = "GiB"; }
    else if (v >= 1024.0 * 1024) { v /= 1024.0 * 1024; u = "MiB"; }
    else if (v >= 1024.0) { v /= 1024.0; u = "KiB"; }
    snprintf(out, n, "%.1f %s", v, u);
}

static void on_part_click(lv_event_t *e);
static void on_key(lv_event_t *e);
static void on_commit(lv_event_t *e);
static void act_go_home(lv_event_t *e);
static void act_cancel_confirm(lv_event_t *e);
static void act_result_back(lv_event_t *e);
static void on_restore_open(lv_event_t *e);
static void privacy_open_cb(lv_event_t *e);
static void privacy_back_cb(lv_event_t *e);
static void privacy_toggle_cb(lv_event_t *e);

static void show_disks_page(lv_obj_t *c) {
    char *r = ask("SCAN");
    parse_scan(r);
    hover_reset();
    lv_obj_clean(c);
    make_label(c, "Partition wählen", 24, 18, CW - 240, 0, C_TEXT, &valeos_font_28);
    /* Partition table restore (0.1.0-beta.14): reachable from the disk list. */
    make_btn(c, "Wiederherstellen", CW - 200, 14, 176, 36, 0, on_restore_open, NULL);
    if (ndisks == 0) {
        make_label(c, "Kein geeignetes Laufwerk gefunden.", 24, 84, CW - 48, 0, C_TEXT, &valeos_font_20);
        make_label(c, scan_note[0] ? scan_note
                                   : "Zielplatte braucht mindestens 8 GiB und eine Partition, die gelöscht werden darf.",
                   24, 122, CW - 48, 80, C_MUTED, &valeos_font_16);
        free(r);
        return;
    }
    char sub[512], hs[64];
    human_size(disks[0].size, hs, sizeof(hs));
    snprintf(sub, sizeof(sub), "%s  |  %s  |  %s  |  %s", disks[0].path, disks[0].model, hs,
             disks[0].pttype[0] ? disks[0].pttype : "keine Partitionstabelle");
    make_label(c, sub, 24, 58, CW - 48, 0, C_MUTED, &valeos_font_14);
    int y = 96;
    int row_w = CW - 48;
    for (int i = 0; i < nparts && y + 64 < CH - 40; i++) {
        Part *p = &parts[i];
        if (strcmp(p->disk, disks[0].path)) continue;
        int deletable = !strcmp(p->pclass, "confirm");
        lv_obj_t *row = lv_obj_create(c);
        lv_obj_set_pos(row, 24, y);
        lv_obj_set_size(row, row_w, 64);
        set_style(row, C_PANEL, C_LINE, 1);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        char line1[512], line2[512], sh[64];
        human_size(p->psize, sh, sizeof(sh));
        snprintf(line1, sizeof(line1), "%s  |  %s  |  %s", p->pname, sh,
                 p->fstype[0] ? p->fstype : "unformatiert");
        snprintf(line2, sizeof(line2), "%s  |  %s", deletable ? "LÖSCHBAR" : "GESCHÜTZT", p->preason);
        make_label(row, line1, 16, 10, row_w - 220, 0, C_TEXT, &valeos_font_16);
        make_label(row, line2, 16, 36, row_w - 220, 0, deletable ? C_AMBER : C_MUTED, &valeos_font_14);
        if (deletable) make_btn(row, "LÖSCHEN", row_w - 172, 12, 156, 40, 1, on_part_click, (void *)(intptr_t)i);
        else make_label(row, "GESCHÜTZT", row_w - 162, 22, 146, 0, C_MUTED, &valeos_font_14);
        y += 72;
    }
    if (y == 96) make_label(c, "Keine Partitionen auf diesem Laufwerk.", 24, y, CW - 48, 0, C_MUTED, &valeos_font_16);
    make_label(c, "Geschützt: ESP, Windows-System, Recovery, BitLocker, RAID/LVM, unbekannt.",
               24, CH - 34, CW - 48, 0, C_MUTED, &valeos_font_14);
    free(r);
}

static void confirm_state_from_text(void) {
    if (!confirm_text || !confirm_btn || !confirm_hint) return;
    const char *buf = lv_textarea_get_text(confirm_text);
    const char *pw = confirm_pw ? lv_textarea_get_text(confirm_pw) : "";
    int tok_ok = !strcmp(buf, "LOESCHEN");
    /* Password is optional: empty means no login is forced after install. */
    int pw_ok = !pw[0] || ui_password_valid(pw);
    if (confirm_pw) {
        lv_obj_set_style_border_color(confirm_pw, lv_color_hex(confirm_active ? C_AMBER : C_LINE), 0);
        lv_obj_set_style_border_width(confirm_pw, confirm_active ? 2 : 1, 0);
    }
    lv_obj_set_style_border_color(confirm_text, lv_color_hex(confirm_active ? C_LINE : C_AMBER), 0);
    lv_obj_set_style_border_width(confirm_text, confirm_active ? 1 : 2, 0);
    if (confirm_pw_hint) {
        char pwhint[180];
        if (!pw[0]) {
            snprintf(pwhint, sizeof(pwhint), "Optional: leer = kein Login. Passwort: mind. %d Zeichen, ohne Leerzeichen.",
                     ui_password_min_length());
            lv_label_set_text(confirm_pw_hint, pwhint);
        } else if (pw_ok) lv_label_set_text(confirm_pw_hint, "Passwort ok. Es wird nur als gesalzener Hash gespeichert.");
        else {
            snprintf(pwhint, sizeof(pwhint), "Zu kurz oder ungueltig: %d bis 64 Zeichen, ohne Leerzeichen.",
                     ui_password_min_length());
            lv_label_set_text(confirm_pw_hint, pwhint);
        }
        lv_obj_set_style_text_color(confirm_pw_hint,
            lv_color_hex(!pw[0] ? C_AMBER : (pw_ok ? C_GREEN : C_RED)), 0);
    }
    if (tok_ok && pw_ok) {
        lv_obj_clear_state(confirm_btn, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(confirm_btn, lv_color_hex(C_AMBER), 0);
        lv_obj_set_style_border_color(confirm_btn, lv_color_hex(C_AMBER), 0);
        lv_obj_set_style_bg_color(confirm_btn, lv_color_hex(C_AMBER_LIGHT), LV_STATE_HOVERED);
        lv_label_set_text(confirm_hint, "Bestätigt. Der nächste Klick löscht die Partition endgültig.");
        lv_obj_set_style_text_color(confirm_hint, lv_color_hex(C_GREEN), 0);
    } else {
        lv_obj_add_state(confirm_btn, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(confirm_btn, lv_color_hex(C_LINE), 0);
        lv_obj_set_style_border_color(confirm_btn, lv_color_hex(C_LINE), 0);
        lv_obj_set_style_bg_color(confirm_btn, lv_color_hex(C_LINE), LV_STATE_HOVERED);
        lv_obj_set_style_text_color(confirm_hint, lv_color_hex(C_MUTED), 0);
        if (!tok_ok) lv_label_set_text(confirm_hint, "Tippe LOESCHEN. Das Passwort ist optional (leer = kein Login).");
        else lv_label_set_text(confirm_hint, "Anmeldepasswort ungueltig: mindestens 4 Zeichen, ohne Leerzeichen.");
    }
}

static void confirm_field_cb(lv_event_t *e) {
    int which = (int)(intptr_t)lv_event_get_user_data(e);
    confirm_active = which ? 1 : 0;
    focus_clear();
    kb_focus = confirm_active ? confirm_pw : confirm_text;
    confirm_state_from_text();
}

static void on_key(lv_event_t *e) {
    const char *ch = (const char *)lv_event_get_user_data(e);
    lv_obj_t *ta = confirm_active ? confirm_pw : confirm_text;
    if (!ta) return;
    const char *cur = lv_textarea_get_text(ta);
    char buf[96];
    snprintf(buf, sizeof(buf), "%s", cur ? cur : "");
    if (!strcmp(ch, "<-")) {
        size_t n = strlen(buf);
        if (n) buf[n - 1] = 0;
    } else if (!strcmp(ch, "CLR")) {
        buf[0] = 0;
    } else if (strlen(buf) < (confirm_active ? UI_PW_MAX : 20)) {
        strncat(buf, ch, sizeof(buf) - strlen(buf) - 1);
    }
    lv_textarea_set_text(ta, buf);
    confirm_state_from_text();
}

static void show_confirm_page(lv_obj_t *c) {
    confirm_active = 0;
    make_label(c, "Partition löschen und ValeOS installieren", 24, 10, CW - 48, 0, C_TEXT, &valeos_font_24);
    lv_obj_t *box = lv_obj_create(c);
    lv_obj_set_pos(box, 24, 48);
    lv_obj_set_size(box, CW - 48, 148);
    set_style(box, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    make_label(box, g_plan_msg, 16, 12, CW - 100, 124, C_TEXT, &valeos_font_14);
    make_label(c, "Tippe LOESCHEN:", 24, 206, 400, 0, C_TEXT, &valeos_font_16);
    confirm_text = lv_textarea_create(c);
    lv_obj_set_pos(confirm_text, 24, 228);
    lv_obj_set_size(confirm_text, 340, 40);
    set_style(confirm_text, C_BG, C_AMBER, 2);
    lv_obj_set_style_pad_left(confirm_text, 12, 0);
    lv_obj_set_style_pad_top(confirm_text, 9, 0);
    lv_obj_set_style_text_color(confirm_text, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(confirm_text, &valeos_font_20, 0);
    lv_textarea_set_one_line(confirm_text, true);
    lv_textarea_set_max_length(confirm_text, 20);
    lv_textarea_set_text(confirm_text, "");
    lv_obj_add_event_cb(confirm_text, confirm_field_cb, LV_EVENT_CLICKED, (void *)(intptr_t)0);
    confirm_hint = make_label(c, "Tippe LOESCHEN. Die Partition wird endgültig gelöscht.",
                              384, 228, CW - 408, 40, C_MUTED, &valeos_font_14);
    make_label(c, "Anmeldepasswort (optional, leer = kein Login):", 24, 278, 500, 0, C_TEXT, &valeos_font_16);
    confirm_pw = lv_textarea_create(c);
    lv_obj_set_pos(confirm_pw, 24, 300);
    lv_obj_set_size(confirm_pw, 340, 40);
    set_style(confirm_pw, C_BG, C_LINE, 1);
    lv_obj_set_style_pad_left(confirm_pw, 12, 0);
    lv_obj_set_style_pad_top(confirm_pw, 9, 0);
    lv_obj_set_style_text_color(confirm_pw, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(confirm_pw, &valeos_font_20, 0);
    lv_textarea_set_one_line(confirm_pw, true);
    lv_textarea_set_max_length(confirm_pw, UI_PW_MAX);
    lv_textarea_set_password_mode(confirm_pw, true);
    lv_textarea_set_text(confirm_pw, "");
    lv_obj_add_event_cb(confirm_pw, confirm_field_cb, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    confirm_pw_hint = make_label(c, "Leer lassen = kein Login. Passwort fuer Sperrbildschirm und Start (mind. 4 Zeichen).",
                                 384, 300, CW - 408, 60, C_MUTED, &valeos_font_14);
    confirm_btn = make_btn(c, "LOESCHEN & INSTALLIEREN", 24, 350, 340, 44, 1, on_commit, NULL);
    make_btn(c, "Abbrechen", 380, 350, 160, 44, 0, act_cancel_confirm, NULL);
    make_btn(c, "Datenschutz...", 560, 350, 190, 44, 0, privacy_open_cb, NULL);
    confirm_state_from_text();
    const char *keys[] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N",
                          "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "<-", "CLR"};
    for (int i = 0; i < 28; i++) {
        int col = i % 14;
        int row = i / 14;
        make_btn(c, keys[i], 24 + col * 60, 408 + row * 44, 54, 38, 0, on_key, (void *)keys[i]);
    }
    make_label(c, "Die Bildschirmtastatur schreibt in das angeklickte Feld. Die Partitionstabelle wird vorher gesichert.",
               24, CH - 28, CW - 48, 0, C_MUTED, &valeos_font_14);
    lv_obj_update_layout(c);
}

/* Privacy page of the installer (0.1.0-beta.14 update round): all places
 * where ValeOS can contact the outside, each with its own switch. Unchecked
 * means no contact. The choice is stored in settings.conf at once and copied
 * into the installed system by valeos-install.sh. */
static void privacy_label(char *out, size_t n, const char *name, int on) {
    snprintf(out, n, "%s: %s", name, on ? "An" : "Aus");
}

static void show_privacy_page(lv_obj_t *c) {
    make_label(c, "Datenschutz - Kontakte nach aussen", 24, 20, CW - 48, 0, C_TEXT, &valeos_font_28);
    make_label(c, "Jede Stelle einzeln. Update-Pruefung ist standardmaessig an (nur Pruefung); alles andere nur mit Haken. Die Wahl landet in /etc/valeos/settings.conf.",
               24, 64, CW - 48, 44, C_MUTED, &valeos_font_14);
    static const char *names[4] = {
        "Update-Pruefung", "Telemetrie/Absturz", "Netzwerk-/Zeitdienste", "App-Store"
    };
    static const char *descs[4] = {
        "Fragt hoechstens einmal pro Tag GitHub nach neuen Releases (api.github.com/repos/Valekuriel/valeos/releases). Standard: An. Geladen oder installiert wird nichts ohne Klick.",
        "Absturzberichte und Telemetrie. Noch nicht eingebaut; dieser Schalter sperrt sie fuer die Zukunft.",
        "Netzwerk- und Zeitdienste. Der lokale Netzschalter oben bleibt davon unberuehrt.",
        "App-Store (Online-Quellen). Der lokale Store braucht kein Netz; Online-Quellen sind nur mit diesem Schalter erlaubt."
    };
    int vals[4] = { settings.update_check, settings.telemetry, settings.net_services, settings.store_online };
    int y = 120;
    for (int i = 0; i < 4; i++) {
        char lab[64];
        privacy_label(lab, sizeof(lab), names[i], vals[i] ? 1 : 0);
        lv_obj_t *row = lv_obj_create(c);
        lv_obj_set_pos(row, 24, y);
        lv_obj_set_size(row, CW - 48, 82);
        set_style(row, C_PANEL, C_LINE, 1);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        int row_w = CW - 48;
        make_label(row, names[i], 16, 10, row_w - 270, 0, C_TEXT, &valeos_font_16);
        make_label(row, descs[i], 16, 34, row_w - 270, 0, C_MUTED, &valeos_font_14);
        make_btn(row, lab, row_w - 240, 22, 224, 38, vals[i] ? 1 : 0, privacy_toggle_cb, (void *)(intptr_t)i);
        y += 90;
    }
    make_btn(c, "Zurueck", 24, y + 6, 180, 44, 1, privacy_back_cb, NULL);
    make_label(c, "Update-Pruefung: An standardmaessig, keine Installation ohne Klick. Uebrige Kontakte nur mit Haken.", 220, y + 18, CW - 244, 0,
               C_MUTED, &valeos_font_14);
}

static void privacy_open_cb(lv_event_t *e) {
    (void)e;
    install_page = IPAGE_PRIVACY;
    render_window(WIN_INSTALL);
}

static void privacy_back_cb(lv_event_t *e) {
    (void)e;
    install_page = IPAGE_CONFIRM;
    render_window(WIN_INSTALL);
}

static void privacy_toggle_cb(lv_event_t *e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (i < 0 || i > 3) return;
    if (i == 0) { settings.update_check = settings.update_check ? 0 : 1; saved_settings.update_check = settings.update_check; }
    else if (i == 1) { settings.telemetry = settings.telemetry ? 0 : 1; saved_settings.telemetry = settings.telemetry; }
    else if (i == 2) { settings.net_services = settings.net_services ? 0 : 1; saved_settings.net_services = settings.net_services; }
    else { settings.store_online = settings.store_online ? 0 : 1; saved_settings.store_online = settings.store_online; }
    int ok = settings_save() == 0;
    fprintf(stderr, "valeos: privacy toggle %d update=%d telemetry=%d net=%d store=%d saved=%d\n",
            i, settings.update_check, settings.telemetry, settings.net_services, settings.store_online, ok);
    fflush(stderr);
    render_window(WIN_INSTALL);
}

static void install_poll_cb(lv_timer_t *t);
static void install_async_start(void);

static void show_installing_page(lv_obj_t *c) {
    make_label(c, "ValeOS wird installiert.", 24, 48, CW - 48, 0, C_TEXT, &valeos_font_28);
    make_label(c,
               "Sicherung der Partitionstabelle, Partition löschen, ValeOS anlegen, Startdateien schreiben.\n"
               "Dieser Schritt kann einige Minuten dauern. Nicht ausschalten.",
               24, 96, CW - 48, 100, C_MUTED, &valeos_font_16);
    install_bar = lv_bar_create(c);
    lv_obj_set_pos(install_bar, 24, 168);
    lv_obj_set_size(install_bar, CW - 72, 14);
    lv_bar_set_range(install_bar, 0, 100);
    lv_bar_set_value(install_bar, 15, LV_ANIM_OFF);
    lv_obj_set_style_radius(install_bar, 0, 0);
    lv_obj_set_style_bg_color(install_bar, lv_color_hex(C_PANEL), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(install_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(install_bar, lv_color_hex(C_LINE), LV_PART_MAIN);
    lv_obj_set_style_border_width(install_bar, 1, LV_PART_MAIN);
    lv_obj_set_style_bg_color(install_bar, lv_color_hex(C_AMBER), LV_PART_INDICATOR);
    lv_obj_set_style_radius(install_bar, 0, LV_PART_INDICATOR);
    install_elapsed_lbl = make_label(c, "Läuft seit 0 s", 24, 196, CW - 48, 0, C_MUTED, &valeos_font_16);
    make_label(c, "Das Fenster bleibt bedienbar. Bei Fehler erscheint eine klare Meldung.",
               24, 226, CW - 48, 0, C_MUTED, &valeos_font_14);
    for (int i = 0; i < WIN_COUNT; i++) {
        if (i != WIN_INSTALL && wm.w[i].exists && !wm.w[i].minimized && wins[i].win) {
            lv_obj_move_foreground(wins[i].win);
        }
    }
    if (wins[WIN_INSTALL].win) lv_obj_move_foreground(wins[WIN_INSTALL].win);
    /* A rebuild of this page (first show, or a re-render after a resize) must
     * not start a second install; the running timer keeps polling. on_commit()
     * draws the first installing page itself because render_window() skips
     * this page while an install is running. */
    if (!install_timer) install_async_start();
}

static void show_result_page(lv_obj_t *c) {
    int good = result_ok[0] == '1';
    make_label(c, good ? "ValeOS ist installiert." : "Installation nicht abgeschlossen.",
               24, 34, CW - 48, 0, good ? C_TEXT : C_RED, &valeos_font_28);
    lv_obj_t *box = lv_obj_create(c);
    lv_obj_set_pos(box, 24, 92);
    lv_obj_set_size(box, CW - 48, 360);
    set_style(box, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    make_label(box, result_msg[0] ? result_msg : "(keine Ausgabe)", 18, 16, CW - 100, 330, C_TEXT, &valeos_font_16);
    if (good) make_btn(c, "Neu starten", 24, CH - 90, 240, 48, 1, act_reboot, NULL);
    make_btn(c, good ? "Startmenü" : "Zurück", good ? 280 : 24, CH - 90, 180, 48, 0,
             good ? act_go_home : act_result_back, NULL);
    if (!good) make_btn(c, "Sicherung wiederherstellen", 220, CH - 90, 270, 48, 0, on_restore_open, NULL);
    make_label(c, good
                    ? "ISO entfernen bzw. als Zweitmedium lassen. Im Bootmenü erscheint Windows, falls erkannt."
                    : "Sicherung der Partitionstabelle liegt auf der ESP oder im RAM.",
               24, CH - 32, CW - 48, 0, C_MUTED, &valeos_font_14);
}

static void act_go_home(lv_event_t *e) {
    (void)e;
    close_window(WIN_INSTALL);
    start_menu_set_open(1);
}

static void act_cancel_confirm(lv_event_t *e) {
    (void)e;
    install_page = IPAGE_DISKS;
    render_window(WIN_INSTALL);
}

static void act_result_back(lv_event_t *e) {
    (void)e;
    install_page = IPAGE_DISKS;
    render_window(WIN_INSTALL);
}

/* ---------- partition table restore (0.1.0-beta.14) ----------
 * The installer and the disk list offer the backups that valeos-install.sh
 * wrote before it touched a disk. A restore overwrites the partition table
 * of that disk (not the files), so it needs a selected backup and the typed
 * word WIEDERHERSTELLEN; the daemon and the script check it again. */
static UiBackup restore_list[UI_RESTORE_MAX];
static int restore_count = 0;
static int restore_sel = -1;
static lv_obj_t *restore_ta = NULL, *restore_btn = NULL, *restore_hint = NULL;
static lv_obj_t *restore_row_objs[UI_RESTORE_MAX];
static char restore_status[1024] = "";
static int restore_status_kind = 0; /* 0 = none, 1 = ok, 2 = error */

static void restore_state_from_text(void) {
    if (!restore_btn || !restore_hint) return;
    const char *tok = restore_ta ? lv_textarea_get_text(restore_ta) : "";
    int sel = restore_sel >= 0 && restore_sel < restore_count;
    int tok_ok = ui_restore_token_ok(tok);
    for (int i = 0; i < restore_count && i < UI_RESTORE_MAX; i++) {
        lv_obj_t *row = restore_row_objs[i];
        if (!row) continue;
        int on = i == restore_sel;
        lv_obj_set_style_bg_color(row, lv_color_hex(on ? PAL_ROW_SEL : C_PANEL), 0);
        lv_obj_set_style_border_color(row, lv_color_hex(on ? C_AMBER : C_LINE), 0);
        lv_obj_set_style_border_width(row, on ? 2 : 1, 0);
    }
    if (sel && tok_ok) {
        lv_obj_clear_state(restore_btn, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(restore_btn, lv_color_hex(C_AMBER), 0);
        lv_obj_set_style_border_color(restore_btn, lv_color_hex(C_AMBER), 0);
        lv_obj_set_style_bg_color(restore_btn, lv_color_hex(C_AMBER_LIGHT), LV_STATE_HOVERED);
        lv_obj_set_style_border_color(restore_btn, lv_color_hex(C_AMBER_LIGHT), LV_STATE_HOVERED);
        lv_label_set_text(restore_hint, "Bestätigt. Der nächste Klick schreibt die alte Partitionstabelle zurück.");
        lv_obj_set_style_text_color(restore_hint, lv_color_hex(C_GREEN), 0);
    } else {
        lv_obj_add_state(restore_btn, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(restore_btn, lv_color_hex(C_LINE), 0);
        lv_obj_set_style_border_color(restore_btn, lv_color_hex(C_LINE), 0);
        lv_obj_set_style_bg_color(restore_btn, lv_color_hex(C_LINE), LV_STATE_HOVERED);
        lv_obj_set_style_border_color(restore_btn, lv_color_hex(C_LINE), LV_STATE_HOVERED);
        lv_obj_set_style_text_color(restore_hint, lv_color_hex(C_MUTED), 0);
        if (!sel) lv_label_set_text(restore_hint, "Zuerst eine Sicherung auswählen.");
        else lv_label_set_text(restore_hint, "Tippe WIEDERHERSTELLEN. Die Partitionstabelle wird dabei überschrieben.");
    }
}

static void restore_field_cb(lv_event_t *e) {
    (void)e;
    kb_focus = restore_ta;
    restore_state_from_text();
}

static void restore_row_cb(lv_event_t *e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (i < 0 || i >= restore_count) return;
    restore_sel = i;
    restore_state_from_text();
}

/* Run the restore for the selected backup (daemon RESTORE). */
static void restore_commit(void) {
    if (restore_sel < 0 || restore_sel >= restore_count || !restore_ta) return;
    if (!ui_restore_token_ok(lv_textarea_get_text(restore_ta))) return;
    char name[80];
    snprintf(name, sizeof(name), "%s", restore_list[restore_sel].name);
    char req[256];
    snprintf(req, sizeof(req), "RESTORE %s WIEDERHERSTELLEN", name);
    char *r = ask(req);
    size_t n = strlen(r);
    while (n && (r[n - 1] == '\n' || r[n - 1] == '\r')) r[--n] = 0;
    int ok = !strncmp(r, "OK|", 3);
    const char *msg = r + (ok ? 3 : (strncmp(r, "ERR|", 4) == 0 ? 4 : 0));
    /* Summary line plus the kernel line, so the two-line box never cuts a line. */
    char line1[512] = "", kern[256] = "";
    const char *nl = strchr(msg, '\n');
    size_t l1 = nl ? (size_t)(nl - msg) : strlen(msg);
    if (l1 >= sizeof(line1)) l1 = sizeof(line1) - 1;
    memcpy(line1, msg, l1);
    line1[l1] = 0;
    const char *kp = strstr(msg, "\nKernel");
    if (kp) {
        kp++;
        const char *ke = strchr(kp, '\n');
        size_t kl = ke ? (size_t)(ke - kp) : strlen(kp);
        if (kl >= sizeof(kern)) kl = sizeof(kern) - 1;
        memcpy(kern, kp, kl);
        kern[kl] = 0;
    }
    if (kern[0]) snprintf(restore_status, sizeof(restore_status), "%s\n%s", line1, kern);
    else snprintf(restore_status, sizeof(restore_status), "%s", line1);
    restore_status_kind = ok ? 1 : 2;
    fprintf(stderr, "valeos: restore name=%s ok=%d\n", name, ok);
    fflush(stderr);
    toast_show(ok ? "Partitionstabelle wiederhergestellt."
                  : "Wiederherstellung fehlgeschlagen. Siehe Meldung im Fenster.", ok);
    free(r);
    /* Rebuild the page: clears the typed word and shows the result line. */
    render_window(WIN_INSTALL);
}

static void on_restore_commit(lv_event_t *e) {
    (void)e;
    restore_commit();
}

static void restore_refresh_cb(lv_event_t *e) {
    (void)e;
    render_window(WIN_INSTALL);
}

static void restore_back_cb(lv_event_t *e) {
    (void)e;
    restore_status_kind = 0;
    restore_status[0] = 0;
    install_page = IPAGE_DISKS;
    render_window(WIN_INSTALL);
}

static void on_restore_open(lv_event_t *e) {
    (void)e;
    restore_status_kind = 0;
    restore_status[0] = 0;
    restore_sel = -1;
    install_page = IPAGE_RESTORE;
    render_window(WIN_INSTALL);
}

static void show_restore_page(lv_obj_t *c) {
    char *r = ask("BACKUPS");
    restore_count = ui_backup_parse(r, restore_list, UI_RESTORE_MAX);
    free(r);
    if (restore_sel >= restore_count) restore_sel = -1;
    hover_reset();
    lv_obj_clean(c);
    for (int i = 0; i < UI_RESTORE_MAX; i++) restore_row_objs[i] = NULL;
    restore_ta = restore_btn = restore_hint = NULL;
    make_label(c, "Partitionstabelle wiederherstellen", 24, 14, CW - 240, 0, C_TEXT, &valeos_font_28);
    make_btn(c, "Aktualisieren", CW - 180, 12, 156, 36, 0, restore_refresh_cb, NULL);
    make_label(c, "Wählt eine Sicherung. Die Partitionstabelle der Platte wird auf den gesicherten Stand zurückgeschrieben. Dateien werden nicht wiederhergestellt.",
               24, 56, CW - 48, 38, C_MUTED, &valeos_font_14);
    const int list_top = 98, row_h = 54, row_gap = 6, bottom_h = 176;
    int max_rows = (CH - bottom_h - list_top) / (row_h + row_gap);
    if (max_rows < 0) max_rows = 0;
    if (max_rows > UI_RESTORE_MAX) max_rows = UI_RESTORE_MAX;
    int shown = 0;
    for (int i = 0; i < restore_count && i < max_rows; i++) {
        const UiBackup *b = &restore_list[i];
        int y = list_top + i * (row_h + row_gap);
        lv_obj_t *row = lv_btn_create(c);
        lv_obj_set_pos(row, 24, y);
        lv_obj_set_size(row, CW - 48, row_h);
        set_style(row, C_PANEL, C_LINE, 1);
        lv_obj_set_style_bg_color(row, lv_color_hex(C_HOVER), LV_STATE_HOVERED);
        lv_obj_set_style_border_color(row, lv_color_hex(C_AMBER), LV_STATE_HOVERED);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        make_label(row, b->name, 16, 7, CW - 48 - 32, 0, C_TEXT, &valeos_font_16);
        char when[64], szb[32], sz[32], line[256];
        ui_backup_when(b->time, when, sizeof(when));
        snprintf(szb, sizeof(szb), "%lld", b->sectors * 512LL);
        human_size(szb, sz, sizeof(sz));
        snprintf(line, sizeof(line), "Platte %s  ·  %s  ·  %s  ·  %s", b->disk, when, sz,
                 b->source ? "System (installiert)" : "RAM (Live-Sitzung)");
        make_label(row, line, 16, 30, CW - 48 - 32, 0, C_MUTED, &valeos_font_14);
        lv_obj_add_event_cb(row, restore_row_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        restore_row_objs[i] = row;
        shown++;
    }
    if (restore_count == 0) {
        make_label(c, "Keine Sicherung der Partitionstabelle gefunden.", 24, list_top + 8, CW - 48, 0, C_MUTED, &valeos_font_16);
        make_label(c, "Sicherungen entstehen beim Installieren: im RAM und im installierten System unter /var/lib/valeos/backups.",
                   24, list_top + 40, CW - 48, 40, C_MUTED, &valeos_font_14);
    } else if (shown < restore_count) {
        char more[96];
        snprintf(more, sizeof(more), "… und %d weitere (Fenster vergrößern zeigt alle).", restore_count - shown);
        make_label(c, more, 24, list_top + shown * (row_h + row_gap), CW - 48, 0, C_MUTED, &valeos_font_14);
    }
    if (restore_status_kind != 0 && restore_status[0]) {
        uint32_t col = restore_status_kind == 1 ? C_GREEN : C_RED;
        lv_obj_t *box = lv_obj_create(c);
        lv_obj_set_pos(box, 24, CH - bottom_h);
        lv_obj_set_size(box, CW - 48, 44);
        set_style(box, restore_status_kind == 1 ? C_PANEL : PAL_ERR_BG, restore_status_kind == 1 ? C_GREEN : C_RED, 1);
        lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *sl = make_label(box, restore_status, 12, 6, CW - 72, 34, col, &valeos_font_14);
        lv_label_set_long_mode(sl, LV_LABEL_LONG_CLIP);
    }
    make_label(c, "Tippe WIEDERHERSTELLEN:", 24, CH - 126, 400, 0, C_TEXT, &valeos_font_16);
    restore_ta = lv_textarea_create(c);
    lv_obj_set_pos(restore_ta, 24, CH - 102);
    lv_obj_set_size(restore_ta, 340, 40);
    set_style(restore_ta, C_BG, C_AMBER, 2);
    lv_obj_set_style_pad_left(restore_ta, 12, 0);
    lv_obj_set_style_pad_top(restore_ta, 9, 0);
    lv_obj_set_style_text_color(restore_ta, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(restore_ta, &valeos_font_20, 0);
    lv_textarea_set_one_line(restore_ta, true);
    lv_textarea_set_max_length(restore_ta, 32);
    lv_textarea_set_text(restore_ta, "");
    lv_obj_add_event_cb(restore_ta, restore_field_cb, LV_EVENT_CLICKED, NULL);
    restore_hint = make_label(c, "Zuerst eine Sicherung auswählen.", 384, CH - 102, CW - 408, 40, C_MUTED, &valeos_font_14);
    restore_btn = make_btn(c, "Wiederherstellen", 24, CH - 52, 240, 40, 1, on_restore_commit, NULL);
    make_btn(c, "Zurück", 280, CH - 52, 160, 40, 0, restore_back_cb, NULL);
    restore_state_from_text();
}

static void render_install(lv_obj_t *c) {
    switch (install_page) {
        case IPAGE_DISKS: show_disks_page(c); break;
        case IPAGE_CONFIRM: show_confirm_page(c); break;
        case IPAGE_PRIVACY: show_privacy_page(c); break;
        case IPAGE_INSTALLING: show_installing_page(c); break;
        case IPAGE_RESULT: show_result_page(c); break;
        case IPAGE_RESTORE: show_restore_page(c); break;
        default: show_disks_page(c); break;
    }
}

static void on_part_click(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= nparts) return;
    Part *p = &parts[idx];
    char req[512];
    snprintf(req, sizeof(req), "PLAN %s %s", p->disk, p->pname);
    char *r = ask(req);
    if (!strncmp(r, "OK|", 3)) {
        char *cp = strdup(r), *s = NULL;
        char *id = strtok_r(cp + 3, "|\n", &s);
        if (id) snprintf(plan_id, sizeof(plan_id), "%s", id);
        else plan_id[0] = 0;
        free(cp);
        char *nl = strchr(r, '\n');
        snprintf(g_plan_msg, sizeof(g_plan_msg), "%s", nl ? nl + 1 : r);
        free(r);
        install_page = IPAGE_CONFIRM;
        render_window(WIN_INSTALL);
    } else {
        snprintf(result_ok, sizeof(result_ok), "0");
        snprintf(result_msg, sizeof(result_msg), "%s", r + (strncmp(r, "ERR|", 4) == 0 ? 4 : 0));
        free(r);
        install_page = IPAGE_RESULT;
        render_window(WIN_INSTALL);
    }
}

static void on_commit(lv_event_t *e) {
    (void)e;
    if (!confirm_text || !confirm_pw) return;
    const char *tok = lv_textarea_get_text(confirm_text);
    const char *pw = lv_textarea_get_text(confirm_pw);
    if (strcmp(tok, "LOESCHEN") || (pw[0] && !ui_password_valid(pw))) return;
    install_async_cancel();
    snprintf(install_pw, sizeof(install_pw), "%s", pw);
    install_page = IPAGE_INSTALLING;
    /* render_window() keeps a running install untouched when the window is
     * resized, so it must not be used to enter the page: the first switch
     * to the installing page is drawn here, and starts the install. */
    lv_obj_t *c = wins[WIN_INSTALL].content;
    if (c) {
        if (wins[WIN_INSTALL].win) lv_obj_set_pos(wins[WIN_INSTALL].win, (lv_coord_t)wm.w[WIN_INSTALL].cur.x,
                                                  (lv_coord_t)wm.w[WIN_INSTALL].cur.y);
        hover_reset();
        confirm_text = confirm_btn = confirm_hint = NULL;
        confirm_pw = confirm_pw_hint = NULL;
        confirm_active = 0;
        lv_obj_clean(c);
        render_install(c);
        update_focus_for_input();
    }
}

/* ---------- system and store apps ---------- */
static void render_system(lv_obj_t *c) {
    make_label(c, "Systemübersicht", 24, 22, CW - 48, 0, C_TEXT, &valeos_font_28);
    char buf[2048];
    int n = 0;
    n += snprintf(buf + n, sizeof(buf) - n, "Version:      ValeOS " VALEOS_VERSION "\nModus:        %s\n", mode_text);
    FILE *f = fopen("/proc/version", "r");
    if (f) {
        char line[512] = {0};
        if (fgets(line, sizeof(line), f))
            n += snprintf(buf + n, sizeof(buf) - n, "Kernel:       %s", line);
        fclose(f);
    }
    /* Uptime from the kernel (/proc/uptime), formatted by ui_format_uptime
     * (0.1.0-beta.14). */
    long up_s = 0;
    f = fopen("/proc/uptime", "r");
    if (f) {
        if (fscanf(f, "%ld", &up_s) != 1) up_s = 0;
        fclose(f);
    }
    char uptime[32];
    ui_format_uptime(up_s, uptime, sizeof(uptime));
    n += snprintf(buf + n, sizeof(buf) - n, "Laufzeit:     %s\n", uptime);
    long mem = 0;
    f = fopen("/proc/meminfo", "r");
    if (f) {
        char k[64];
        long v;
        while (fscanf(f, "%63s %ld kB\n", k, &v) == 2) {
            if (!strcmp(k, "MemTotal:")) { mem = v; break; }
        }
        fclose(f);
    }
    n += snprintf(buf + n, sizeof(buf) - n, "Arbeitsspeicher: %ld MiB\nFirmware:     %s\n",
                  mem / 1024, access("/sys/firmware/efi", F_OK) == 0 ? "UEFI" : "BIOS");
    n += snprintf(buf + n, sizeof(buf) - n,
                  "\nOberfläche:   eigener C-Code, LVGL, Framebuffer\n"
                  "Platten:      libparted im root-Dienst valeosd\n"
                  "Start:        GRUB 2 für UEFI und BIOS\n"
                  "Netz/Store:   Treiber und TLS vorbereitet; Flathub folgt\n");
    make_label(c, buf, 24, 78, CW - 48, CH - 110, C_TEXT, &valeos_font_16);
}

static void store_settings_open_cb(lv_event_t *e) {
    (void)e;
    settings_tab = ST_STORE;
    net_tab_changed(ST_STORE);
    open_app(APP_SETTINGS);
}

static void render_store(lv_obj_t *c) {
    make_label(c, "App-Store", 24, 22, CW - 48, 0, C_TEXT, &valeos_font_28);
    make_label(c, "Lokaler Store in den Einstellungen", 24, 82, CW - 48, 0, C_TEXT, &valeos_font_20);
    make_label(c, "Eigene ValeOS-Programme (.vapp) mit Manifest, Icon, Version, Abhaengigkeiten\n"
                  "und derselben Signaturpruefung wie bei Updates. Der Store-Bereich sitzt in\n"
                  "den Einstellungen unter Store; Flatpak folgt spaeter.",
               24, 126, CW - 48, 100, C_MUTED, &valeos_font_16);
    make_btn(c, "Store in Einstellungen öffnen", 24, 246, 340, 44, 1, store_settings_open_cb, NULL);
}


/* ---------- task manager (0.1.0-beta.13) ---------- */
static void taskmgr_refresh_cb(lv_event_t *e) {
    (void)e;
    render_window(WIN_TASKS);
}

static void taskmgr_row_cb(lv_event_t *e) {
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    focus_window(id);
    if (wm.w[WIN_TASKS].exists) render_window(WIN_TASKS);
}

static void render_tasks(lv_obj_t *c) {
    make_label(c, "Task-Manager", 24, 22, CW - 200, 0, C_TEXT, &valeos_font_28);
    make_btn(c, "Aktualisieren", CW - 180, 16, 156, 36, 0, taskmgr_refresh_cb, NULL);
    double up_s = 0;
    FILE *f = fopen("/proc/uptime", "r");
    if (f) {
        if (fscanf(f, "%lf", &up_s) != 1) up_s = 0;
        fclose(f);
    }
    long mem_total = 0, mem_avail = 0;
    char line[128];
    f = fopen("/proc/meminfo", "r");
    if (f) {
        while (fgets(line, sizeof(line), f)) {
            long kb;
            if (sscanf(line, "MemTotal: %ld kB", &kb) == 1) mem_total = kb;
            else if (sscanf(line, "MemAvailable: %ld kB", &kb) == 1) mem_avail = kb;
        }
        fclose(f);
    }
    if (mem_avail <= 0) mem_avail = mem_total;
    int up = (int)up_s;
    char info[192];
    snprintf(info, sizeof(info), "Laufzeit %d:%02d:%02d   ·   Speicher %ld MB frei von %ld MB",
             up / 3600, (up / 60) % 60, up % 60, (mem_total - mem_avail) / 1024, mem_total / 1024);
    make_label(c, info, 24, 72, CW - 48, 0, C_MUTED, &valeos_font_16);
    make_label(c, "Offene Fenster", 24, 106, CW - 48, 0, C_TEXT, &valeos_font_20);
    int shown = 0;
    for (int i = 0; i < WIN_COUNT; i++) {
        if (i == WIN_TASKS || !wm.w[i].exists) continue;
        int y = 142 + shown * 50;
        if (y + 46 > CH - 10) break;
        lv_obj_t *row = lv_obj_create(c);
        lv_obj_set_pos(row, 24, y);
        lv_obj_set_size(row, CW - 48, 42);
        set_style(row, C_PANEL, C_LINE, 1);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
        int flags = ui_win_state_flags(&wm, i);
        int act = (flags & 1) != 0, min = (flags & 2) != 0;
        make_app_icon_obj(row, win_app_id(i), 10, 9, 24, act ? C_AMBER : (min ? PAL_ICON_MIN : C_MUTED));
        char title[48];
        win_title_for(i, title, sizeof(title));
        make_label(row, title, 46, 11, CW - 48 - 46 - 120, 0, min ? PAL_MUTED_MIN : C_TEXT, &valeos_font_16);
        make_label(row, min ? "minimiert" : (act ? "aktiv" : "offen"), CW - 48 - 210, 12, 100, 0,
                   act ? C_AMBER : C_MUTED, &valeos_font_14);
        make_btn(row, "Öffnen", CW - 48 - 114, 5, 104, 32, 0, taskmgr_row_cb, (void *)(intptr_t)i);
        shown++;
    }
    if (shown == 0) make_label(c, "Keine offenen Fenster.", 24, 148, CW - 48, 0, C_MUTED, &valeos_font_16);
}

/* ---------- network status (display only) ---------- */
static void net_refresh_cb(lv_event_t *e) {
    (void)e;
    render_window(WIN_NET);
}

static void render_network(lv_obj_t *c) {
    make_label(c, "Netzwerk", 24, 22, CW - 260, 0, C_TEXT, &valeos_font_28);
    /* Refresh reads the network interfaces again (0.1.0-beta.7). */
    make_btn(c, "Aktualisieren", CW - 180, 16, 156, 36, 0, net_refresh_cb, NULL);
    char buf[2048];
    int n = 0, count = 0, up = 0;
    glob_t g;
    if (glob("/sys/class/net/*", 0, NULL, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc && n < (int)sizeof(buf) - 200; i++) {
            const char *name = strrchr(g.gl_pathv[i], '/');
            if (!name) continue;
            name++;
            if (!strcmp(name, "lo")) continue;
            char st[32] = "unbekannt", mac[64] = "-";
            char path[320];
            snprintf(path, sizeof(path), "/sys/class/net/%s/operstate", name);
            FILE *f = fopen(path, "r");
            if (f) {
                if (fgets(st, sizeof(st), f)) {
                    size_t l = strlen(st);
                    while (l && (st[l - 1] == '\n' || st[l - 1] == '\r')) st[--l] = 0;
                }
                fclose(f);
            }
            snprintf(path, sizeof(path), "/sys/class/net/%s/address", name);
            f = fopen(path, "r");
            if (f) {
                if (fgets(mac, sizeof(mac), f)) {
                    size_t l = strlen(mac);
                    while (l && (mac[l - 1] == '\n' || mac[l - 1] == '\r')) mac[--l] = 0;
                }
                fclose(f);
            }
            if (!strcmp(st, "up")) up = 1;
            n += snprintf(buf + n, sizeof(buf) - n, "%-12s  %-10s  MAC %s\n", name, st, mac);
            count++;
        }
        globfree(&g);
    }
    if (count == 0) snprintf(buf, sizeof(buf), "Keine Netzwerkanschlüsse gefunden.\n");
    /* Same source as the taskbar indicator: the window and the status line
     * never disagree about the connection state. */
    char net[32];
    int up_now = read_network_status(net, sizeof(net));
    (void)up;
    make_label(c, up_now ? "Status: verbunden (mindestens ein Anschluss ist aktiv)"
                         : "Status: getrennt (kein Anschluss ist aktiv)",
               24, 78, CW - 48, 0, up_now ? C_GREEN : C_MUTED, &valeos_font_16);
    make_label(c, buf, 24, 124, CW - 48, CH - 190, C_TEXT, &valeos_font_16);
    make_label(c, "Anschluss, Zustand und Hardware-Adresse. WLAN, Passwoerter und IP-Adressen stehen in den Einstellungen unter Netzwerk.",
               24, CH - 44, CW - 48, 0, C_MUTED, &valeos_font_14);
}
