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
        if (connect(fd, (struct sockaddr *)&a, sizeof(a)) == 0) {
            char req[256];
            snprintf(req, sizeof(req), "COMMIT %s LOESCHEN\n", plan_id);
            (void)!write(fd, req, strlen(req));
            int fl = fcntl(fd, F_GETFL, 0);
            if (fl >= 0) fcntl(fd, F_SETFL, fl | O_NONBLOCK);
            install_fd = fd;
            ok = 1;
        } else {
            close(fd);
        }
    }
    if (!ok) {
        snprintf(install_reply, install_cap, "ERR|Installationsdienst nicht erreichbar. Bitte erneut versuchen.\n");
        install_len = strlen(install_reply);
    }
    install_timer = lv_timer_create(install_poll_cb, 80, NULL);
}

static void install_finish(void) {
    char *r = install_reply ? strdup(install_reply) : strdup("ERR|Keine Antwort vom Dienst.\n");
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
    free(r);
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

static void show_disks_page(lv_obj_t *c) {
    char *r = ask("SCAN");
    parse_scan(r);
    hover_reset();
    lv_obj_clean(c);
    make_label(c, "Partition wählen", 24, 18, 700, 0, C_TEXT, &valeos_font_28);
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
    if (!strcmp(buf, "LOESCHEN")) {
        lv_obj_clear_state(confirm_btn, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(confirm_btn, lv_color_hex(C_AMBER), 0);
        lv_obj_set_style_border_color(confirm_btn, lv_color_hex(C_AMBER), 0);
        lv_obj_set_style_bg_color(confirm_btn, lv_color_hex(C_AMBER_LIGHT), LV_STATE_HOVERED);
        lv_label_set_text(confirm_hint, "Bestätigt. Der nächste Klick löscht die Partition endgültig.");
    } else {
        lv_obj_add_state(confirm_btn, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(confirm_btn, lv_color_hex(C_LINE), 0);
        lv_obj_set_style_border_color(confirm_btn, lv_color_hex(C_LINE), 0);
        lv_obj_set_style_bg_color(confirm_btn, lv_color_hex(C_LINE), LV_STATE_HOVERED);
        lv_label_set_text(confirm_hint, "Tippe LOESCHEN über die Tasten. Die Partition wird dabei endgültig gelöscht.");
    }
}

static void on_key(lv_event_t *e) {
    const char *ch = (const char *)lv_event_get_user_data(e);
    if (!confirm_text) return;
    const char *cur = lv_textarea_get_text(confirm_text);
    char buf[64];
    snprintf(buf, sizeof(buf), "%s", cur);
    if (!strcmp(ch, "<-")) {
        size_t n = strlen(buf);
        if (n) buf[n - 1] = 0;
    } else if (!strcmp(ch, "CLR")) {
        buf[0] = 0;
    } else if (strlen(buf) < 24) {
        strncat(buf, ch, sizeof(buf) - strlen(buf) - 1);
    }
    lv_textarea_set_text(confirm_text, buf);
    confirm_state_from_text();
}

static void show_confirm_page(lv_obj_t *c) {
    make_label(c, "Partition löschen und ValeOS installieren", 24, 18, CW - 48, 0, C_TEXT, &valeos_font_24);
    lv_obj_t *box = lv_obj_create(c);
    lv_obj_set_pos(box, 24, 60);
    lv_obj_set_size(box, CW - 48, 190);
    set_style(box, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    make_label(box, g_plan_msg, 16, 14, CW - 100, 160, C_TEXT, &valeos_font_14);
    make_label(c, "Tippe LOESCHEN:", 24, 264, 400, 0, C_TEXT, &valeos_font_16);
    confirm_text = lv_textarea_create(c);
    lv_obj_set_pos(confirm_text, 24, 292);
    lv_obj_set_size(confirm_text, 340, 46);
    set_style(confirm_text, C_BG, C_AMBER, 1);
    lv_obj_set_style_pad_left(confirm_text, 12, 0);
    lv_obj_set_style_pad_top(confirm_text, 10, 0);
    lv_obj_set_style_text_color(confirm_text, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(confirm_text, &valeos_font_20, 0);
    lv_textarea_set_one_line(confirm_text, true);
    lv_textarea_set_max_length(confirm_text, 20);
    lv_textarea_set_text(confirm_text, "");
    confirm_hint = make_label(c, "Tippe LOESCHEN. Die Partition wird endgültig gelöscht.",
                              384, 292, CW - 408, 60, C_MUTED, &valeos_font_14);
    confirm_btn = make_btn(c, "LOESCHEN & INSTALLIEREN", 24, 352, 340, 48, 1, on_commit, NULL);
    make_btn(c, "Abbrechen", 380, 352, 160, 48, 0, act_cancel_confirm, NULL);
    confirm_state_from_text();
    const char *keys[] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N",
                          "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "<-", "CLR"};
    for (int i = 0; i < 28; i++) {
        int col = i % 14;
        int row = i / 14;
        make_btn(c, keys[i], 24 + col * 60, 416 + row * 44, 54, 38, 0, on_key, (void *)keys[i]);
    }
    make_label(c, "Sicherung der Partitionstabelle wird vorher angelegt. Gelöschte Dateien sind nicht darin.",
               24, CH - 34, CW - 48, 0, C_MUTED, &valeos_font_14);
    lv_obj_update_layout(c);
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
        if (i != WIN_INSTALL && wins[i].exists && !wins[i].minimized) {
            lv_obj_move_foreground(wins[i].win);
        }
    }
    lv_obj_move_foreground(wins[WIN_INSTALL].win);
    install_async_start();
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

static void render_install(lv_obj_t *c) {
    switch (install_page) {
        case IPAGE_DISKS: show_disks_page(c); break;
        case IPAGE_CONFIRM: show_confirm_page(c); break;
        case IPAGE_INSTALLING: show_installing_page(c); break;
        case IPAGE_RESULT: show_result_page(c); break;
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
    if (!confirm_text) return;
    const char *tok = lv_textarea_get_text(confirm_text);
    if (strcmp(tok, "LOESCHEN")) return;
    install_async_cancel();
    install_page = IPAGE_INSTALLING;
    render_window(WIN_INSTALL);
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

static void render_store(lv_obj_t *c) {
    make_label(c, "App-Store", 24, 22, CW - 48, 0, C_TEXT, &valeos_font_28);
    make_label(c, "Flathub · folgt als nächstes Stück", 24, 82, CW - 48, 0, C_TEXT, &valeos_font_20);
    make_label(c, "Der Store ist vorbereitet: Netzwerk-Treiber, DHCP und TLS sind an Bord.\n"
                  "Die Flathub-Anbindung kommt nach diesem Oberflächen-Schritt.",
               24, 126, CW - 48, 80, C_MUTED, &valeos_font_16);
}

