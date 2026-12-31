/* ---------- Settings > Store: local ValeOS store (0.1.0-beta.18) ----------
 * Included from ui.c after ui_update.inc. Shows installed programs and the
 * available programs from a configurable source (default /usr/share/valeos/store,
 * config /etc/valeos/store.conf, override VALEOS_STORE_SOURCE). The index and
 * packages are fetched with curl in a forked child (local file:// or http(s)),
 * polled with waitpid(WNOHANG) on a paused LVGL timer. Package checks (SHA-256,
 * Ed25519 signature against /usr/lib/valeos/keys, key_id binding, manifest,
 * dependency check) run in ui_store.c before any file is written. Local
 * sources need no network; http(s) sources require the privacy switch
 * "App-Store" (settings.store_online). No Flatpak in this round. */

enum {
    STORE_JOB_NONE = 0,
    STORE_JOB_INDEX,
    STORE_JOB_PKG,
    STORE_JOB_SIG
};

static UiStoreApp store_apps[UI_STORE_MAX];
static int store_apps_n = 0;
static UiStoreInstalled store_inst[UI_STORE_MAX];
static int store_inst_n = 0;
static int store_loaded = 0;
static int store_auto_started = 0;
static int store_job = STORE_JOB_NONE;
static pid_t store_pid = -1;
static lv_timer_t *store_timer = NULL;
static char store_state_dir[320] = "";
static char store_tmp_path[700] = "";
static char store_pending_url[820] = "";
static char store_pending_sig_url[860] = "";
static UiStoreApp store_pending;
static char store_msg[300] = "";
static int store_msg_kind = 0; /* 0 = info, 1 = ok, 2 = error */
static char store_source_shown[160] = "";

/* Cached icon pixels for the current Store render (freed on the next one). */
#define STORE_ICON_SLOTS (UI_STORE_MAX * 2)
static unsigned char *store_icon_buf[STORE_ICON_SLOTS];
static lv_img_dsc_t store_icon_dsc[STORE_ICON_SLOTS];
static int store_icon_n = 0;

static void store_paths_init(void) {
    if (store_state_dir[0]) return;
    const char *e = getenv("VALEOS_STORE_DIR");
    if (e && e[0]) snprintf(store_state_dir, sizeof(store_state_dir), "%s", e);
    else snprintf(store_state_dir, sizeof(store_state_dir), "/var/lib/valeos/store");
}

static const char *store_source_base(void) {
    static char base[512];
    base[0] = 0;
    const char *e = getenv("VALEOS_STORE_SOURCE");
    if (e && e[0]) {
        snprintf(base, sizeof(base), "%s", e);
    } else {
        const char *cfg = getenv("VALEOS_STORE_CONFIG");
        if (!cfg || !cfg[0]) cfg = "/etc/valeos/store.conf";
        FILE *f = fopen(cfg, "r");
        if (f) {
            char line[600];
            while (fgets(line, sizeof(line), f)) {
                size_t l = strlen(line);
                while (l && (line[l - 1] == '\n' || line[l - 1] == '\r' || line[l - 1] == ' ' ||
                             line[l - 1] == '\t')) line[--l] = 0;
                char *p = line;
                while (*p == ' ' || *p == '\t') p++;
                if (!*p || *p == '#') continue;
                if (!strncmp(p, "source=", 7)) {
                    const char *v = p + 7;
                    while (*v == ' ' || *v == '\t') v++;
                    snprintf(base, sizeof(base), "%s", v);
                    break;
                }
            }
            fclose(f);
        }
        if (!base[0]) snprintf(base, sizeof(base), "/usr/share/valeos/store");
    }
    size_t l = strlen(base);
    while (l > 1 && base[l - 1] == '/') base[--l] = 0;
    return base;
}

static int store_source_online(const char *base) {
    if (strncmp(base, "http://", 7) == 0 || strncmp(base, "https://", 8) == 0) return 1;
    return 0;
}

static void store_url_join(const char *base, const char *name, char *out, size_t n) {
    if (strstr(base, "://")) snprintf(out, n, "%s/%s", base, name);
    else snprintf(out, n, "file://%s/%s", base, name);
}

static const char *store_sysroot(void) {
    const char *e = getenv("VALEOS_STORE_SYSROOT");
    return (e && e[0]) ? e : "";
}

static const char *store_key_path(void) {
    const char *e = getenv("VALEOS_STORE_PUBKEY");
    return (e && e[0]) ? e : "/usr/lib/valeos/keys";
}

static void store_log(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fputs("valeos: store ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    fflush(stderr);
    va_end(ap);
}

static void store_set_msg(const char *text, int kind) {
    snprintf(store_msg, sizeof(store_msg), "%s", text ? text : "");
    store_msg_kind = kind;
    settings_status[0] = 0;
}

static void store_reload_installed(void) {
    store_paths_init();
    store_inst_n = ui_store_installed_load(store_state_dir, store_inst, UI_STORE_MAX);
}

static void store_render_if_open(void) {
    if (wm.w[WIN_SETTINGS].exists && settings_tab == ST_STORE) render_window(WIN_SETTINGS);
}

static pid_t store_spawn_curl(const char *url, const char *out, int timeout_s) {
    char ts[16];
    snprintf(ts, sizeof(ts), "%d", timeout_s);
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) {
        int fd = open("/dev/null", O_RDWR);
        if (fd >= 0) {
            (void)!dup2(fd, STDIN_FILENO);
            (void)!dup2(fd, STDOUT_FILENO);
            (void)!dup2(fd, STDERR_FILENO);
            if (fd > 2) close(fd);
        }
        execl("/usr/bin/curl", "curl", "-fsSL", "--connect-timeout", "10", "--max-time", ts,
              "-A", "ValeOS-store", "-o", out, url, (char *)NULL);
        execlp("curl", "curl", "-fsSL", "--connect-timeout", "10", "--max-time", ts,
               "-A", "ValeOS-store", "-o", out, url, (char *)NULL);
        _exit(127);
    }
    return p;
}

static void store_job_timer_cb(lv_timer_t *t);

static int store_start_job(int job, const char *url, const char *out, int timeout_s) {
    if (store_job != STORE_JOB_NONE || store_pid > 0) return 0;
    store_paths_init();
    mkdir(store_state_dir, 0755);
    unlink(out);
    pid_t pid = store_spawn_curl(url, out, timeout_s);
    if (pid < 0) {
        store_set_msg(L("Store-Auftrag konnte nicht gestartet werden.", "Store job could not be started."), 2);
        store_log("spawn failed job=%d url=%s", job, url);
        return 0;
    }
    store_pid = pid;
    store_job = job;
    snprintf(store_tmp_path, sizeof(store_tmp_path), "%s", out);
    if (!store_timer) store_timer = lv_timer_create(store_job_timer_cb, 80, NULL);
    if (store_timer) {
        lv_timer_set_period(store_timer, 80);
        lv_timer_resume(store_timer);
    }
    return 1;
}

static void store_finish_index(int rc) {
    char *buf = NULL;
    if (rc == 0) {
        FILE *f = fopen(store_tmp_path, "rb");
        if (f) {
            if (fseek(f, 0, SEEK_END) == 0) {
                long sz = ftell(f);
                if (sz > 0 && sz < 512 * 1024) {
                    buf = malloc((size_t)sz + 1);
                    if (buf) {
                        fseek(f, 0, SEEK_SET);
                        size_t rd = fread(buf, 1, (size_t)sz, f);
                        buf[rd] = 0;
                    }
                }
            }
            fclose(f);
        }
    }
    unlink(store_tmp_path);
    const char *base = store_source_base();
    if (rc != 0) {
        store_set_msg(L("Store-Quelle nicht erreichbar.", "Store source not reachable."), 2);
        store_log("index error rc=%d source=%s", rc, base);
    } else if (!buf) {
        store_set_msg(L("Store-Index nicht lesbar.", "Store index not readable."), 2);
        store_log("index unreadable source=%s", base);
    } else {
        UiStoreApp parsed[UI_STORE_MAX];
        int n = ui_store_parse_index(buf, parsed, UI_STORE_MAX);
        if (n < 0) {
            store_set_msg(L("Store-Index ungueltig.", "Store index invalid."), 2);
            store_log("index invalid source=%s", base);
        } else {
            memcpy(store_apps, parsed, sizeof(parsed));
            store_apps_n = n;
            store_loaded = 1;
            char line[128];
            snprintf(line, sizeof(line), L("%d Programme im Store gefunden.", "%d programs found in the store."), n);
            store_set_msg(line, 1);
            store_log("index apps=%d source=%s", n, base);
        }
    }
    free(buf);
    store_render_if_open();
}

static void store_finish_pkg(int rc) {
    if (rc != 0) {
        unlink(store_tmp_path);
        store_set_msg(L("Programm-Download fehlgeschlagen.", "Program download failed."), 2);
        store_log("download failed id=%s rc=%d", store_pending.id, rc);
        store_render_if_open();
        return;
    }
    char out[700];
    snprintf(out, sizeof(out), "%s/package.sig", store_state_dir);
    if (!store_start_job(STORE_JOB_SIG, store_pending_sig_url, out, 60)) {
        unlink(store_tmp_path);
        store_render_if_open();
    }
}

static void store_finish_sig(int rc) {
    store_paths_init();
    char pkgp[700], sigp[700];
    snprintf(pkgp, sizeof(pkgp), "%s/package.part", store_state_dir);
    snprintf(sigp, sizeof(sigp), "%s/package.sig", store_state_dir);
    if (rc != 0) {
        unlink(pkgp);
        unlink(sigp);
        if (rc == 22) store_set_msg(L("Signatur fehlt. Installation abgelehnt.", "Signature missing. Installation rejected."), 2);
        else store_set_msg(L("Signatur-Download fehlgeschlagen.", "Signature download failed."), 2);
        store_log("signature download failed id=%s rc=%d", store_pending.id, rc);
        store_render_if_open();
        return;
    }
    UiStoreManifest man;
    char err[240] = "";
    int r = ui_store_install(pkgp, sigp, store_pending.sha256, store_pending.version,
                             store_key_path(), VALEOS_VERSION, store_state_dir, store_sysroot(),
                             &man, err, sizeof(err));
    unlink(pkgp);
    unlink(sigp);
    if (r == 0) {
        char line[160];
        snprintf(line, sizeof(line), L("%s %s installiert.", "%s %s installed."),
                 store_pending.name, store_pending.version);
        store_set_msg(line, 1);
        store_log("install id=%s version=%s key_id=%s ok=1", man.id, man.version, man.key_id);
        store_reload_installed();
    } else {
        store_set_msg(err[0] ? err : L("Installation fehlgeschlagen.", "Installation failed."), 2);
        store_log("install id=%s version=%s ok=0 err=\"%s\"", store_pending.id,
                  store_pending.version, err);
    }
    store_render_if_open();
}

static void store_job_timer_cb(lv_timer_t *t) {
    (void)t;
    if (store_job == STORE_JOB_NONE || store_pid <= 0) {
        if (store_timer) lv_timer_pause(store_timer);
        return;
    }
    int st = 0;
    pid_t r = waitpid(store_pid, &st, WNOHANG);
    if (r == 0) return;
    int rc = (r == store_pid && WIFEXITED(st)) ? WEXITSTATUS(st) : 1;
    store_pid = -1;
    int job = store_job;
    store_job = STORE_JOB_NONE;
    if (store_timer) lv_timer_pause(store_timer);
    if (job == STORE_JOB_INDEX) store_finish_index(rc);
    else if (job == STORE_JOB_PKG) store_finish_pkg(rc);
    else if (job == STORE_JOB_SIG) store_finish_sig(rc);
}

static void store_fetch_index(void) {
    store_paths_init();
    mkdir(store_state_dir, 0755);
    const char *base = store_source_base();
    snprintf(store_source_shown, sizeof(store_source_shown), "%s", base);
    if (store_source_online(base) && !settings.store_online) {
        store_set_msg(L("App-Store (Online-Quellen) ist ausgeschaltet.", "App store (online sources) is off."), 2);
        store_log("index refused source=%s reason=privacy", base);
        return;
    }
    char url[800], out[700];
    store_url_join(base, "store.idx", url, sizeof(url));
    snprintf(out, sizeof(out), "%s/index.tmp", store_state_dir);
    store_set_msg(L("Lade Store-Index ...", "Loading store index ..."), 0);
    store_log("index start source=%s", base);
    if (!store_start_job(STORE_JOB_INDEX, url, out, 30)) {
        store_set_msg(L("Store-Index konnte nicht geladen werden.", "Store index could not be loaded."), 2);
    }
}

static void store_refresh_cb(lv_event_t *e) {
    (void)e;
    if (store_job != STORE_JOB_NONE || store_pid > 0) return;
    store_fetch_index();
    store_render_if_open();
}

static void store_install_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (store_job != STORE_JOB_NONE || store_pid > 0) return;
    if (idx < 0 || idx >= store_apps_n) return;
    store_reload_installed();
    UiStoreApp *a = &store_apps[idx];
    store_paths_init();
    const char *base = store_source_base();
    snprintf(store_source_shown, sizeof(store_source_shown), "%s", base);
    if (store_source_online(base) && !settings.store_online) {
        store_set_msg(L("App-Store (Online-Quellen) ist ausgeschaltet.", "App store (online sources) is off."), 2);
        store_render_if_open();
        return;
    }
    char missing[UI_STORE_DEP_LEN] = "";
    if (!ui_store_deps_ok(a->depends, store_inst, store_inst_n, missing, sizeof(missing))) {
        char line[240];
        snprintf(line, sizeof(line), L("Abhaengigkeit fehlt: %s", "Dependency missing: %s"),
                 missing[0] ? missing : "?");
        store_set_msg(line, 2);
        store_log("install id=%s rejected missing_dependency=%s", a->id, missing);
        store_render_if_open();
        return;
    }
    int have = ui_store_installed_find(store_inst, store_inst_n, a->id);
    if (have >= 0 && !strcmp(store_inst[have].version, a->version)) {
        store_set_msg(L("Programm ist bereits installiert.", "Program is already installed."), 1);
        store_render_if_open();
        return;
    }
    store_pending = *a;
    store_url_join(base, a->file, store_pending_url, sizeof(store_pending_url));
    snprintf(store_pending_sig_url, sizeof(store_pending_sig_url), "%s.sig", store_pending_url);
    char out[700];
    snprintf(out, sizeof(out), "%s/package.part", store_state_dir);
    char line[160];
    snprintf(line, sizeof(line), L("Lade %s ...", "Loading %s ..."), a->name);
    store_set_msg(line, 0);
    store_log("install start id=%s version=%s url=%s", a->id, a->version, store_pending_url);
    if (!store_start_job(STORE_JOB_PKG, store_pending_url, out, 120)) {
        store_set_msg(L("Download konnte nicht gestartet werden.", "Download could not be started."), 2);
    }
    store_render_if_open();
}

static void store_remove_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= store_inst_n) return;
    char id[UI_STORE_ID_LEN], name[UI_STORE_NAME_LEN];
    snprintf(id, sizeof(id), "%s", store_inst[idx].id);
    snprintf(name, sizeof(name), "%s", store_inst[idx].name);
    char err[220] = "";
    int r = ui_store_remove(id, store_state_dir, store_sysroot(), err, sizeof(err));
    if (r == 0) {
        char line[160];
        snprintf(line, sizeof(line), L("%s entfernt.", "%s removed."), name);
        store_set_msg(line, 1);
        store_log("remove id=%s ok=1", id);
        store_reload_installed();
    } else {
        store_set_msg(err[0] ? err : L("Entfernen fehlgeschlagen.", "Remove failed."), 2);
        store_log("remove id=%s ok=0 err=\"%s\"", id, err);
    }
    store_render_if_open();
}

static void store_icons_free(void) {
    for (int i = 0; i < store_icon_n; i++) {
        free(store_icon_buf[i]);
        store_icon_buf[i] = NULL;
    }
    store_icon_n = 0;
}

/* Draw the cached PPM icon of an app into c. Returns 1 when an icon was drawn. */
static int store_draw_icon(lv_obj_t *c, const char *id, int x, int y, int size) {
    store_paths_init();
    char path[700];
    snprintf(path, sizeof(path), "%s/icons/%s.ppm", store_state_dir, id);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    unsigned char data[UI_STORE_ICON_MAX];
    size_t n = fread(data, 1, sizeof(data), f);
    fclose(f);
    if (n == 0 || n >= sizeof(data)) return 0;
    UiImage src, fit;
    if (ui_image_decode(data, n, &src) != 0) return 0;
    if (ui_image_fit(&src, size, size, &fit) != 0) { ui_image_free(&src); return 0; }
    ui_image_free(&src);
    if (store_icon_n >= STORE_ICON_SLOTS) { ui_image_free(&fit); return 0; }
    size_t px = (size_t)fit.w * (size_t)fit.h;
    unsigned char *buf = malloc(px * sizeof(lv_color_t));
    if (!buf) { ui_image_free(&fit); return 0; }
    lv_color_t *cols = (lv_color_t *)buf;
    for (size_t i = 0; i < px; i++)
        cols[i] = lv_color_make(fit.rgb[i * 3], fit.rgb[i * 3 + 1], fit.rgb[i * 3 + 2]);
    lv_img_dsc_t *dsc = &store_icon_dsc[store_icon_n];
    memset(dsc, 0, sizeof(*dsc));
    dsc->header.cf = LV_IMG_CF_TRUE_COLOR;
    dsc->header.always_zero = 0;
    dsc->header.w = (uint32_t)fit.w;
    dsc->header.h = (uint32_t)fit.h;
    dsc->data_size = (uint32_t)(px * sizeof(lv_color_t));
    dsc->data = buf;
    store_icon_buf[store_icon_n] = buf;
    store_icon_n++;
    ui_image_free(&fit);
    lv_obj_t *img = lv_img_create(c);
    lv_img_set_src(img, dsc);
    lv_obj_set_pos(img, x, y);
    lv_obj_clear_flag(img, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(img, LV_OBJ_FLAG_SCROLLABLE);
    return 1;
}

static void store_icon_at(lv_obj_t *row, const char *id, int x, int y, int size) {
    if (!store_draw_icon(row, id, x, y, size))
        make_app_icon_obj(row, APP_STORE, x, y, size, C_AMBER);
}

static void tab_store(lv_obj_t *c) {
    store_icons_free();
    store_reload_installed();
    if (!store_auto_started) {
        store_auto_started = 1;
        if (!store_loaded && store_job == STORE_JOB_NONE && store_pid <= 0) store_fetch_index();
    }
    const char *base = store_source_base();
    store_paths_init();

    make_label(c, L("Store", "Store"), 24, 94, 160, 0, C_TEXT, &valeos_font_20);
    make_btn(c, L("Aktualisieren", "Refresh"), CW - 164, 90, 140, 30, 0, store_refresh_cb, NULL);
    char src[220];
    snprintf(src, sizeof(src), L("Quelle: %.96s", "Source: %.96s"), base);
    make_label(c, src, 110, 99, CW - 110 - 180, 20, C_MUTED, &valeos_font_14);
    if (store_msg[0])
        make_label(c, store_msg, 24, 124, CW - 48, 20,
                   store_msg_kind == 2 ? C_RED : (store_msg_kind == 1 ? C_GREEN : C_MUTED), &valeos_font_14);

    int list_y = 148;
    int list_h = CH - 140 - 12 - list_y - 4;
    if (list_h < 120) list_h = 120;
    lv_obj_t *list = lv_obj_create(c);
    lv_obj_set_pos(list, 16, list_y);
    lv_obj_set_size(list, CW - 32, list_h);
    set_style(list, C_PANEL, C_LINE, 1);
    lv_obj_set_style_pad_all(list, 0, 0);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, 0);
    lv_obj_clear_flag(list, LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);

    int row_w = CW - 32 - 12;
    int y = 6;
    make_label(list, L("Installiert", "Installed"), 10, y, 200, 0, C_TEXT, &valeos_font_16);
    y += 24;
    if (store_inst_n == 0) {
        make_label(list, L("Noch keine Programme installiert.", "No programs installed yet."), 10, y + 2, row_w - 20, 0,
                   C_MUTED, &valeos_font_14);
        y += 30;
    }
    for (int i = 0; i < store_inst_n; i++) {
        UiStoreInstalled *in = &store_inst[i];
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_set_pos(row, 6, y);
        lv_obj_set_size(row, row_w, 38);
        set_style(row, C_DARK, C_LINE, 1);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
        store_icon_at(row, in->id, 6, 7, 24);
        char nm[128];
        snprintf(nm, sizeof(nm), "%s %s", in->name, in->version);
        make_label(row, nm, 38, 4, row_w - 38 - 110, 20, C_TEXT, &valeos_font_16);
        make_label(row, in->description, 38, 20, row_w - 38 - 110, 16, C_MUTED, &valeos_font_14);
        make_btn(row, L("Entfernen", "Remove"), row_w - 96, 5, 88, 28, 0, store_remove_cb,
                 (void *)(intptr_t)i);
        y += 42;
    }
    y += 4;
    make_label(list, L("Verfuegbar", "Available"), 10, y, 200, 0, C_TEXT, &valeos_font_16);
    y += 24;
    if (store_apps_n == 0) {
        const char *empty = store_job == STORE_JOB_INDEX ? L("Lade Store-Index ...", "Loading store index ...")
                            : (!store_loaded ? L("Noch keine Store-Daten geladen.", "No store data loaded yet.")
                                             : L("Keine Programme im Store.", "No programs in the store."));
        make_label(list, empty, 10, y + 2, row_w - 20, 0, C_MUTED, &valeos_font_14);
        y += 30;
    }
    for (int i = 0; i < store_apps_n; i++) {
        UiStoreApp *a = &store_apps[i];
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_set_pos(row, 6, y);
        lv_obj_set_size(row, row_w, 38);
        set_style(row, C_DARK, C_LINE, 1);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
        store_icon_at(row, a->id, 6, 7, 24);
        char nm[128];
        snprintf(nm, sizeof(nm), "%s %s", a->name, a->version);
        make_label(row, nm, 38, 4, row_w - 38 - 116, 20, C_TEXT, &valeos_font_16);
        char meta[320];
        if (a->depends[0])
            snprintf(meta, sizeof(meta), "%s  ·  %s %s", a->description,
                     L("benoetigt", "requires"), a->depends);
        else
            snprintf(meta, sizeof(meta), "%s", a->description);
        make_label(row, meta, 38, 20, row_w - 38 - 116, 16, C_MUTED, &valeos_font_14);
        int have = ui_store_installed_find(store_inst, store_inst_n, a->id);
        if (have >= 0 && !strcmp(store_inst[have].version, a->version))
            make_label(row, L("installiert", "installed"), row_w - 102, 12, 94, 16, C_GREEN, &valeos_font_14);
        else
            make_btn(row, L("Installieren", "Install"), row_w - 112, 5, 104, 28, 0, store_install_cb,
                     (void *)(intptr_t)i);
        y += 42;
    }
}
