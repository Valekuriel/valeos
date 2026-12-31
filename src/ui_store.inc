/* ---------- Settings > Store: local ValeOS store (0.1.0-beta.18) ----------
 * Included from ui.c after ui_update.inc. Shows installed programs, available
 * programs, multiple configurable sources, name search and category filter.
 * Sources come from /etc/valeos/store.conf (repeatable "source=" lines, env
 * VALEOS_STORE_CONFIG; VALEOS_STORE_SOURCE overrides with one read-only source;
 * default /usr/share/valeos/store). Index and packages are fetched with curl
 * in a forked child (local file:// or http(s)), polled with waitpid(WNOHANG)
 * on a paused LVGL timer. A broken source is marked in its row and the other
 * sources keep loading. Package checks (SHA-256, Ed25519 signature against
 * /usr/lib/valeos/keys, key_id binding, manifest, dependency check) run in
 * ui_store.c before any file is written. Local sources need no network;
 * http(s) sources require the privacy switch "App-Store" (settings.store_online).
 * Installed programs start with a click (entry from the manifest); updates are
 * only installed on a button click and keep user data. */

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

static UiStoreSource store_sources[UI_STORE_SOURCES_MAX];
static int store_sources_n = 0;
static int store_sources_env = 0;
static int store_sources_ready = 0;
static UiStoreApp store_src_apps[UI_STORE_SOURCES_MAX][UI_STORE_MAX];
static int store_src_n[UI_STORE_SOURCES_MAX];
static int store_cur_source = -1;
static int store_queue[UI_STORE_SOURCES_MAX];
static int store_queue_n = 0;
static int store_queue_pos = 0;

static char store_search[UI_STORE_NAME_LEN] = "";
static char store_cat[UI_STORE_CATEGORY_LEN] = "";
static char store_cat_list[8][UI_STORE_CATEGORY_LEN];
static int store_cat_n = 0;
static lv_obj_t *store_search_ta = NULL;
static lv_obj_t *store_add_ta = NULL;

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

static const char *store_cfg_path(void) {
    const char *cfg = getenv("VALEOS_STORE_CONFIG");
    if (!cfg || !cfg[0]) cfg = "/etc/valeos/store.conf";
    return cfg;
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

/* Forward declarations for the multi-source fetch queue. */
static void store_fetch_next(void);
static void store_finish_sources(void);
static void store_fetch_sources(int only_index);

static void store_sources_load_all(int preserve_env) {
    memset(store_sources, 0, sizeof(store_sources));
    memset(store_src_n, 0, sizeof(store_src_n));
    store_sources_n = 0;
    store_cur_source = -1;
    if (!preserve_env) {
        const char *env = getenv("VALEOS_STORE_SOURCE");
        if (env && env[0]) {
            store_sources_env = 1;
            if (ui_store_source_valid(env) && store_sources_n < UI_STORE_SOURCES_MAX) {
                snprintf(store_sources[0].source, sizeof(store_sources[0].source), "%s", env);
                store_sources_n = 1;
            }
            store_sources_ready = 1;
            return;
        }
    }
    store_sources_env = 0;
    store_sources_n = ui_store_sources_load(store_cfg_path(), store_sources, UI_STORE_SOURCES_MAX);
    store_sources_ready = 1;
}

static void store_sources_init(void) {
    if (store_sources_ready) return;
    store_sources_load_all(0);
}

static void store_rebuild_merged(void) {
    UiStoreApp merged[UI_STORE_MAX];
    int mn = 0;
    memset(merged, 0, sizeof(merged));
    for (int i = 0; i < store_sources_n; i++) {
        if (!store_sources[i].ok) continue;
        mn = ui_store_merge_apps(merged, mn, UI_STORE_MAX, store_src_apps[i], store_src_n[i],
                                 store_sources[i].source);
    }
    memcpy(store_apps, merged, sizeof(merged));
    store_apps_n = mn;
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
    int i = store_cur_source;
    store_cur_source = -1;
    char base[UI_STORE_SOURCE_LEN] = "";
    if (i >= 0 && i < store_sources_n)
        snprintf(base, sizeof(base), "%s", store_sources[i].source);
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
    if (i < 0 || i >= store_sources_n) {
        free(buf);
        store_fetch_next();
        return;
    }
    if (rc != 0) {
        store_sources[i].ok = 0;
        store_sources[i].apps = 0;
        store_src_n[i] = 0;
        snprintf(store_sources[i].error, sizeof(store_sources[i].error), "%s",
                 L("nicht erreichbar", "not reachable"));
        store_log("index error rc=%d source=%s", rc, base);
    } else if (!buf) {
        store_sources[i].ok = 0;
        store_sources[i].apps = 0;
        store_src_n[i] = 0;
        snprintf(store_sources[i].error, sizeof(store_sources[i].error), "%s",
                 L("Index nicht lesbar", "index not readable"));
        store_log("index unreadable source=%s", base);
    } else {
        UiStoreApp parsed[UI_STORE_MAX];
        memset(parsed, 0, sizeof(parsed));
        int n = ui_store_parse_index(buf, parsed, UI_STORE_MAX);
        if (n < 0) {
            store_sources[i].ok = 0;
            store_sources[i].apps = 0;
            store_src_n[i] = 0;
            snprintf(store_sources[i].error, sizeof(store_sources[i].error), "%s",
                     L("Index ungueltig", "index invalid"));
            store_log("index invalid source=%s", base);
        } else {
            memcpy(store_src_apps[i], parsed, sizeof(parsed));
            store_src_n[i] = n;
            store_sources[i].ok = 1;
            store_sources[i].apps = n;
            store_sources[i].error[0] = 0;
            store_log("index apps=%d source=%s", n, base);
        }
    }
    free(buf);
    store_fetch_next();
}

static void store_finish_sources(void) {
    store_rebuild_merged();
    store_loaded = 1;
    int total = store_sources_n, ok = 0;
    for (int i = 0; i < store_sources_n; i++) if (store_sources[i].ok) ok++;
    char line[220];
    if (total == 0) {
        snprintf(line, sizeof(line), "%s",
                 L("Keine Store-Quelle eingerichtet.", "No store source configured."));
        store_set_msg(line, 0);
    } else if (ok == 0) {
        snprintf(line, sizeof(line), "%s",
                 L("Keine Store-Quelle erreichbar.", "No store source reachable."));
        store_set_msg(line, 2);
    } else if (ok == total) {
        if (total == 1)
            snprintf(line, sizeof(line), L("%d Programme aus 1 Quelle gefunden.", "%d programs found in 1 source."),
                     store_apps_n);
        else
            snprintf(line, sizeof(line), L("%d Programme aus %d Quellen gefunden.", "%d programs found in %d sources."),
                     store_apps_n, total);
        store_set_msg(line, 1);
    } else {
        snprintf(line, sizeof(line),
                 L("%d Programme aus %d von %d Quellen geladen.", "%d programs loaded from %d of %d sources."),
                 store_apps_n, ok, total);
        store_set_msg(line, ok > 0 ? 1 : 2);
    }
    store_log("index summary apps=%d sources=%d ok=%d", store_apps_n, total, ok);
    store_render_if_open();
}

/* Returns 1 when an index job was started. Failures are recorded on the source
 * and return 0 so the queue moves on to the next source. */
static int store_start_source(int i) {
    if (i < 0 || i >= store_sources_n) return 0;
    const char *base = store_sources[i].source;
    if (store_source_online(base) && !settings.store_online) {
        store_sources[i].ok = 0;
        store_sources[i].apps = 0;
        store_src_n[i] = 0;
        snprintf(store_sources[i].error, sizeof(store_sources[i].error), "%s",
                 L("App-Store (Online) ist ausgeschaltet", "app store (online) is off"));
        store_log("index refused source=%s reason=privacy", base);
        return 0;
    }
    char url[800], out[700];
    store_url_join(base, "store.idx", url, sizeof(url));
    snprintf(out, sizeof(out), "%s/index.tmp", store_state_dir);
    store_log("index start source=%s", base);
    if (!store_start_job(STORE_JOB_INDEX, url, out, 30)) {
        store_sources[i].ok = 0;
        store_sources[i].apps = 0;
        store_src_n[i] = 0;
        snprintf(store_sources[i].error, sizeof(store_sources[i].error), "%s",
                 L("Index konnte nicht geladen werden", "index could not be loaded"));
        store_log("index spawn failed source=%s", base);
        return 0;
    }
    store_cur_source = i;
    return 1;
}

static void store_fetch_next(void) {
    while (store_queue_pos < store_queue_n) {
        int i = store_queue[store_queue_pos++];
        if (store_start_source(i)) return;
    }
    store_finish_sources();
}

static void store_fetch_sources(int only_index) {
    if (store_job != STORE_JOB_NONE || store_pid > 0) return;
    store_sources_init();
    store_paths_init();
    mkdir(store_state_dir, 0755);
    store_queue_n = 0;
    store_queue_pos = 0;
    if (only_index >= 0) {
        if (only_index < store_sources_n) store_queue[store_queue_n++] = only_index;
        if (store_queue_n == 0) return;
    } else {
        for (int i = 0; i < store_sources_n && store_queue_n < UI_STORE_SOURCES_MAX; i++)
            store_queue[store_queue_n++] = i;
    }
    if (store_queue_n == 0) {
        store_finish_sources();
        return;
    }
    store_set_msg(L("Lade Store-Index ...", "Loading store index ..."), 0);
    store_fetch_next();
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
    store_reload_installed();
    int was_installed = ui_store_installed_find(store_inst, store_inst_n, store_pending.id) >= 0;
    UiStoreManifest man;
    char err[240] = "";
    int r = ui_store_install(pkgp, sigp, store_pending.sha256, store_pending.version,
                             store_key_path(), VALEOS_VERSION, store_state_dir, store_sysroot(),
                             &man, err, sizeof(err));
    unlink(pkgp);
    unlink(sigp);
    if (r == 0) {
        char line[160];
        if (was_installed)
            snprintf(line, sizeof(line), L("%s %s aktualisiert.", "%s %s updated."),
                     store_pending.name, store_pending.version);
        else
            snprintf(line, sizeof(line), L("%s %s installiert.", "%s %s installed."),
                     store_pending.name, store_pending.version);
        store_set_msg(line, 1);
        store_log("install id=%s version=%s key_id=%s ok=1 update=%d", man.id, man.version,
                  man.key_id, was_installed);
        store_reload_installed();
    } else {
        store_set_msg(err[0] ? err : L("Installation fehlgeschlagen.", "Installation failed."), 2);
        store_log("install id=%s version=%s ok=0 update=%d err=\"%s\"", store_pending.id,
                  store_pending.version, was_installed, err);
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

static void store_refresh_all_cb(lv_event_t *e) {
    (void)e;
    if (store_job != STORE_JOB_NONE || store_pid > 0) return;
    store_fetch_sources(-1);
    store_render_if_open();
}

static void store_source_refresh_cb(lv_event_t *e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (store_job != STORE_JOB_NONE || store_pid > 0) return;
    if (i < 0 || i >= store_sources_n) return;
    store_log("source refresh source=%s", store_sources[i].source);
    store_fetch_sources(i);
    store_render_if_open();
}

static void store_source_remove_cb(lv_event_t *e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (store_job != STORE_JOB_NONE || store_pid > 0) return;
    if (i < 0 || i >= store_sources_n) return;
    if (store_sources_env) {
        store_set_msg(L("Quellen sind ueber VALEOS_STORE_SOURCE festgelegt.", "Sources are fixed by VALEOS_STORE_SOURCE."), 2);
        store_render_if_open();
        return;
    }
    char removed[UI_STORE_SOURCE_LEN];
    snprintf(removed, sizeof(removed), "%s", store_sources[i].source);
    UiStoreSource list[UI_STORE_SOURCES_MAX];
    int n = 0;
    for (int k = 0; k < store_sources_n; k++) {
        if (k == i) continue;
        list[n++] = store_sources[k];
    }
    if (ui_store_sources_save(store_cfg_path(), list, n) != 0) {
        store_set_msg(L("Quellen konnten nicht gespeichert werden.", "Sources could not be saved."), 2);
        store_render_if_open();
        return;
    }
    store_log("source remove source=%s", removed);
    store_sources_load_all(1);
    store_render_if_open();
    store_fetch_sources(-1);
}

static void store_source_add_cb(lv_event_t *e) {
    (void)e;
    if (store_job != STORE_JOB_NONE || store_pid > 0) return;
    if (store_sources_env) {
        store_set_msg(L("Quellen sind ueber VALEOS_STORE_SOURCE festgelegt.", "Sources are fixed by VALEOS_STORE_SOURCE."), 2);
        store_render_if_open();
        return;
    }
    if (!store_add_ta) return;
    char src[UI_STORE_SOURCE_LEN];
    snprintf(src, sizeof(src), "%s", lv_textarea_get_text(store_add_ta));
    size_t l = strlen(src);
    while (l && (src[l - 1] == ' ' || src[l - 1] == '\t' || src[l - 1] == '\n' || src[l - 1] == '\r')) src[--l] = 0;
    char *p = src;
    while (*p == ' ' || *p == '\t') p++;
    if (p != src) memmove(src, p, strlen(p) + 1);
    l = strlen(src);
    while (l > 1 && src[l - 1] == '/') src[--l] = 0;
    if (!ui_store_source_valid(src)) {
        store_set_msg(L("Quelle ungueltig (Pfad oder URL).", "Source invalid (path or URL)."), 2);
        store_render_if_open();
        return;
    }
    for (int i = 0; i < store_sources_n; i++) {
        if (!strcmp(store_sources[i].source, src)) {
            store_set_msg(L("Quelle ist bereits vorhanden.", "Source is already present."), 2);
            store_render_if_open();
            return;
        }
    }
    if (store_sources_n >= UI_STORE_SOURCES_MAX) {
        store_set_msg(L("Zu viele Quellen.", "Too many sources."), 2);
        store_render_if_open();
        return;
    }
    UiStoreSource list[UI_STORE_SOURCES_MAX];
    int n = 0;
    for (int i = 0; i < store_sources_n; i++) list[n++] = store_sources[i];
    memset(&list[n], 0, sizeof(list[n]));
    snprintf(list[n].source, sizeof(list[n].source), "%s", src);
    n++;
    if (ui_store_sources_save(store_cfg_path(), list, n) != 0) {
        store_set_msg(L("Quellen konnten nicht gespeichert werden.", "Sources could not be saved."), 2);
        store_render_if_open();
        return;
    }
    store_log("source add source=%s", src);
    store_sources_load_all(1);
    store_add_ta = NULL;
    store_render_if_open();
    store_fetch_sources(-1);
}

static void store_install_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (store_job != STORE_JOB_NONE || store_pid > 0) return;
    if (idx < 0 || idx >= store_apps_n) return;
    store_reload_installed();
    UiStoreApp *a = &store_apps[idx];
    const char *base = a->source[0] ? a->source : (store_sources_n > 0 ? store_sources[0].source : "");
    store_paths_init();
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
    int is_update = ui_store_update_available(a, store_inst, store_inst_n);
    if (have >= 0 && !is_update) {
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
    store_log("install start id=%s version=%s update=%d url=%s", a->id, a->version, is_update,
              store_pending_url);
    if (!store_start_job(STORE_JOB_PKG, store_pending_url, out, 120)) {
        store_set_msg(L("Download konnte nicht gestartet werden.", "Download could not be started."), 2);
    }
    store_render_if_open();
}

static void store_rollback_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= store_inst_n) return;
    char id[UI_STORE_ID_LEN], name[UI_STORE_NAME_LEN];
    snprintf(id, sizeof(id), "%s", store_inst[idx].id);
    snprintf(name, sizeof(name), "%s", store_inst[idx].name);
    char ver[UI_PKG_VER_LEN] = "", err[220] = "";
    store_paths_init();
    int r = ui_store_rollback(id, store_state_dir, store_sysroot(), ver, sizeof(ver), err, sizeof(err));
    if (r == 0) {
        char line[200];
        snprintf(line, sizeof(line), L("%s auf %s zurueckgesetzt. Nutzerdaten bleiben erhalten.",
                                         "%s rolled back to %s. User data kept."), name, ver);
        store_set_msg(line, 1);
        store_log("rollback id=%s version=%s ok=1", id, ver);
        store_reload_installed();
    } else {
        store_set_msg(err[0] ? err : L("Rueckfall fehlgeschlagen.", "Rollback failed."), 2);
        store_log("rollback id=%s ok=0 err=\"%s\"", id, err);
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

/* Start menu helpers: also called from ui_start.inc (forward declared in ui.c). */
static int store_start_list(UiStoreInstalled *out, int max) {
    store_paths_init();
    return ui_store_installed_load(store_state_dir, out, max);
}

static void store_launch_id(const char *id) {
    store_reload_installed();
    int idx = ui_store_installed_find(store_inst, store_inst_n, id);
    if (idx < 0) {
        store_set_msg(L("Programm ist nicht installiert.", "Program is not installed."), 2);
        store_log("launch id=%s ok=0 err=\"not installed\"", id ? id : "");
        store_render_if_open();
        return;
    }
    char entry[UI_STORE_ENTRY_LEN];
    snprintf(entry, sizeof(entry), "%s", store_inst[idx].entry);
    char err[260] = "";
    int r = ui_store_launch(entry, store_sysroot(), err, sizeof(err));
    if (r == 0) {
        char line[200];
        snprintf(line, sizeof(line), L("%s gestartet.", "%s started."), store_inst[idx].name);
        store_set_msg(line, 1);
        store_log("launch id=%s entry=%s ok=1", store_inst[idx].id, entry);
    } else {
        store_set_msg(err[0] ? err : L("Programm konnte nicht gestartet werden.", "Program could not be started."), 2);
        store_log("launch id=%s entry=%s ok=0 err=\"%s\"", store_inst[idx].id, entry, err);
    }
    store_render_if_open();
}

static int store_is_btn(lv_obj_t *o, lv_obj_t *stop) {
    while (o && o != stop) {
        if (lv_obj_check_type(o, &lv_btn_class)) return 1;
        o = lv_obj_get_parent(o);
    }
    return 0;
}

static void store_launch_cb(lv_event_t *e) {
    lv_obj_t *row = lv_event_get_current_target(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (store_is_btn(target, row)) return;
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= store_inst_n) return;
    char id[UI_STORE_ID_LEN];
    snprintf(id, sizeof(id), "%s", store_inst[idx].id);
    store_launch_id(id);
}

static void store_search_typed_cb(lv_event_t *e) {
    lv_obj_t *ta = lv_event_get_target(e);
    if (!ta) return;
    snprintf(store_search, sizeof(store_search), "%s", lv_textarea_get_text(ta));
}

static void store_apply_search_field(void) {
    if (store_search_ta) snprintf(store_search, sizeof(store_search), "%s", lv_textarea_get_text(store_search_ta));
}

static void store_search_btn_cb(lv_event_t *e) {
    (void)e;
    store_apply_search_field();
    store_render_if_open();
    if (store_search_ta) {
        kb_focus = store_search_ta;
        lv_obj_add_state(kb_focus, LV_STATE_FOCUSED);
    }
}

static void store_clear_btn_cb(lv_event_t *e) {
    (void)e;
    store_search[0] = 0;
    store_cat[0] = 0;
    store_render_if_open();
}

static void store_cat_cb(lv_event_t *e) {
    int ci = (int)(intptr_t)lv_event_get_user_data(e);
    store_apply_search_field();
    if (ci < 0 || ci >= store_cat_n) store_cat[0] = 0;
    else snprintf(store_cat, sizeof(store_cat), "%s", store_cat_list[ci]);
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

static lv_obj_t *store_make_field(lv_obj_t *parent, int x, int y, int w, int h, const char *placeholder,
                                  int max_len) {
    lv_obj_t *ta = lv_textarea_create(parent);
    lv_obj_set_pos(ta, x, y);
    lv_obj_set_size(ta, w, h);
    set_style(ta, C_BG, C_LINE, 1);
    lv_obj_set_style_pad_left(ta, 10, 0);
    lv_obj_set_style_pad_top(ta, 6, 0);
    lv_obj_set_style_text_color(ta, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(ta, &valeos_font_14, 0);
    lv_obj_set_style_border_color(ta, lv_color_hex(C_AMBER), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(ta, 2, LV_STATE_FOCUSED);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_max_length(ta, max_len);
    lv_textarea_set_placeholder_text(ta, placeholder);
    lv_obj_set_style_text_color(ta, lv_color_hex(C_MUTED), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_add_event_cb(ta, set_ta_cb, LV_EVENT_CLICKED, ta);
    return ta;
}

static void tab_store(lv_obj_t *c) {
    store_icons_free();
    store_reload_installed();
    store_sources_init();
    if (!store_auto_started) {
        store_auto_started = 1;
        if (!store_loaded && store_job == STORE_JOB_NONE && store_pid <= 0) store_fetch_sources(-1);
    }
    store_paths_init();

    make_label(c, L("Store", "Store"), 24, 94, 96, 0, C_TEXT, &valeos_font_20);
    store_search_ta = store_make_field(c, 120, 87, 300, 34, L("Programm suchen", "Search program"),
                                       UI_STORE_NAME_LEN - 1);
    if (store_search[0]) lv_textarea_set_text(store_search_ta, store_search);
    lv_obj_add_event_cb(store_search_ta, store_search_typed_cb, LV_EVENT_VALUE_CHANGED, NULL);
    make_btn(c, L("Suchen", "Search"), 426, 90, 70, 30, 0, store_search_btn_cb, NULL);
    make_btn(c, L("Leeren", "Clear"), 502, 90, 72, 30, 0, store_clear_btn_cb, NULL);
    make_btn(c, L("Alle aktualisieren", "Refresh all"), CW - 194, 90, 170, 30, 0, store_refresh_all_cb, NULL);
    if (store_msg[0])
        make_label(c, store_msg, 24, 124, CW - 48, 20,
                   store_msg_kind == 2 ? C_RED : (store_msg_kind == 1 ? C_GREEN : C_MUTED), &valeos_font_14);

    /* Simple category row: "Alle" plus one button per category seen in the index. */
    store_cat_n = ui_store_categories(store_apps, store_apps_n, store_cat_list, 8);
    int cx = 24;
    make_btn(c, L("Alle", "All"), cx, 148, 54, 28, store_cat[0] == 0, store_cat_cb, (void *)(intptr_t)-1);
    cx += 60;
    for (int i = 0; i < store_cat_n && i < 5; i++) {
        int w = 24 + (int)strlen(store_cat_list[i]) * 8;
        if (w < 64) w = 64;
        if (w > 130) w = 130;
        if (cx + w > CW - 24) break;
        make_btn(c, store_cat_list[i], cx, 148, w, 28, !strcmp(store_cat, store_cat_list[i]), store_cat_cb,
                 (void *)(intptr_t)i);
        cx += w + 6;
    }

    int list_y = 186;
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

    /* Sources: add field and one row per source with refresh/remove. */
    make_label(list, L("Quellen", "Sources"), 10, y, 200, 0, C_TEXT, &valeos_font_16);
    y += 24;
    store_add_ta = store_make_field(list, 10, y, row_w - 136, 30,
                                    L("Quelle: Pfad oder URL", "Source: path or URL"), UI_STORE_SOURCE_LEN - 1);
    make_btn(list, L("Hinzufuegen", "Add"), row_w - 118, y, 110, 28, 0, store_source_add_cb, NULL);
    y += 36;
    if (store_sources_n == 0)
        make_label(list, L("Keine Quelle eingerichtet.", "No source configured."), 10, y + 2, row_w - 20, 0,
                   C_MUTED, &valeos_font_14);
    for (int i = 0; i < store_sources_n; i++) {
        UiStoreSource *s = &store_sources[i];
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_set_pos(row, 6, y);
        lv_obj_set_size(row, row_w, 42);
        set_style(row, C_DARK, C_LINE, 1);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *sl = make_label(row, s->source, 8, 4, row_w - 8 - 204, 16, C_TEXT, &valeos_font_14);
        lv_label_set_long_mode(sl, LV_LABEL_LONG_DOT);
        char st[180];
        if (s->error[0])
            snprintf(st, sizeof(st), L("Fehler: %.110s", "Error: %.110s"), s->error);
        else if (s->ok)
            snprintf(st, sizeof(st), L("OK - %d Programme", "OK - %d programs"), s->apps);
        else
            snprintf(st, sizeof(st), "%s", L("noch nicht geladen", "not loaded yet"));
        make_label(row, st, 8, 22, row_w - 8 - 204, 0,
                   s->error[0] ? C_RED : (s->ok ? C_GREEN : C_MUTED), &valeos_font_14);
        make_btn(row, L("Aktualisieren", "Refresh"), row_w - 196, 6, 94, 28, 0, store_source_refresh_cb,
                 (void *)(intptr_t)i);
        make_btn(row, L("Entfernen", "Remove"), row_w - 96, 6, 88, 28, 0, store_source_remove_cb,
                 (void *)(intptr_t)i);
        y += 46;
    }
    y += 4;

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
        lv_obj_set_size(row, row_w, 42);
        set_style(row, C_DARK, C_LINE, 1);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(row, store_launch_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        store_icon_at(row, in->id, 6, 9, 24);
        int has_rb = ui_store_has_rollback(in->id, store_state_dir);
        int right = has_rb ? 340 : 110;
        char nm[128];
        snprintf(nm, sizeof(nm), "%s %s", in->name, in->version);
        lv_obj_t *nl = make_label(row, nm, 38, 5, row_w - 38 - right, 20, C_TEXT, &valeos_font_16);
        lv_label_set_long_mode(nl, LV_LABEL_LONG_CLIP);
        lv_obj_t *dl = make_label(row, in->description, 38, 22, row_w - 38 - right, 16, C_MUTED, &valeos_font_14);
        lv_label_set_long_mode(dl, LV_LABEL_LONG_DOT);
        if (has_rb)
            make_btn(row, L("Auf vorherige Version zurueck", "Roll back to previous version"),
                     row_w - 332, 7, 226, 28, 0, store_rollback_cb, (void *)(intptr_t)i);
        make_btn(row, L("Entfernen", "Remove"), row_w - 96, 7, 88, 28, 0, store_remove_cb,
                 (void *)(intptr_t)i);
        y += 46;
    }
    y += 4;
    make_label(list, L("Verfuegbar", "Available"), 10, y, 200, 0, C_TEXT, &valeos_font_16);
    y += 24;

    int shown[UI_STORE_MAX];
    int fn = ui_store_filter_apps(store_apps, store_apps_n, store_search, store_cat, shown, UI_STORE_MAX);
    if (fn == 0) {
        const char *empty = store_job == STORE_JOB_INDEX ? L("Lade Store-Index ...", "Loading store index ...")
                            : (store_apps_n == 0 ? (!store_loaded ? L("Noch keine Store-Daten geladen.", "No store data loaded yet.")
                                                                  : L("Keine Programme im Store.", "No programs in the store."))
                                                 : L("Keine Programme gefunden.", "No programs found."));
        make_label(list, empty, 10, y + 2, row_w - 20, 0, C_MUTED, &valeos_font_14);
        y += 30;
    }
    for (int k = 0; k < fn; k++) {
        int i = shown[k];
        UiStoreApp *a = &store_apps[i];
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_set_pos(row, 6, y);
        lv_obj_set_size(row, row_w, 42);
        set_style(row, C_DARK, C_LINE, 1);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
        store_icon_at(row, a->id, 6, 9, 24);
        char nm[128];
        snprintf(nm, sizeof(nm), "%s %s", a->name, a->version);
        make_label(row, nm, 38, 5, row_w - 38 - 120, 20, C_TEXT, &valeos_font_16);
        int have = ui_store_installed_find(store_inst, store_inst_n, a->id);
        int upd = ui_store_update_available(a, store_inst, store_inst_n);
        char meta[360];
        if (upd) {
            snprintf(meta, sizeof(meta), L("Update von %s  ·  %s", "Update from %s  ·  %s"),
                     store_inst[have].version, a->description);
        } else if (a->depends[0]) {
            snprintf(meta, sizeof(meta), "%s%s  ·  %s %s %s", a->category[0] ? a->category : "",
                     a->category[0] ? "  ·  " : "", a->description, L("benoetigt", "requires"), a->depends);
        } else if (a->category[0]) {
            snprintf(meta, sizeof(meta), "%s  ·  %s", a->category, a->description);
        } else {
            snprintf(meta, sizeof(meta), "%s", a->description);
        }
        make_label(row, meta, 38, 22, row_w - 38 - 120, 16, C_MUTED, &valeos_font_14);
        if (have >= 0 && upd)
            make_btn(row, L("Update", "Update"), row_w - 112, 7, 104, 28, 1, store_install_cb,
                     (void *)(intptr_t)i);
        else if (have >= 0)
            make_label(row, L("installiert", "installed"), row_w - 102, 14, 94, 16, C_GREEN, &valeos_font_14);
        else
            make_btn(row, L("Installieren", "Install"), row_w - 112, 7, 104, 28, 0, store_install_cb,
                     (void *)(intptr_t)i);
        y += 46;
    }
}
