/* ---------- Updates app: periodic GitHub check, confirmation, download ----
 * Included from ui.c after ui_topbar.inc. Pure semver/feed/SHA logic lives in
 * ui_update.c. Network access uses the system curl binary; only the update
 * check switch (privacy setting) controls automatic checks, while "Check now"
 * always works by hand. Downloads need a click and a confirmation, show a
 * progress bar, can be cancelled and are verified with SHA-256 when the
 * release carries a .sha256 asset. The verified file is staged under
 * <updates>/<tag>/ with the running version kept as fallback. */

#ifndef VALEOS_UPDATE_FEED_DEFAULT
#define VALEOS_UPDATE_FEED_DEFAULT "https://api.github.com/repos/Valekuriel/valeos/releases"
#endif

static char upd_state_path[320] = "";
static char upd_data_dir[320] = "";
static long long upd_last_check = 0;
static int upd_status = 0;        /* 0 never, 1 ok, 2 error */
static char upd_error[160] = "";
static UiRelease upd_latest;
static int upd_has_newer = 0;
static char upd_notified_tag[48] = "";
static char upd_staged_tag[48] = "";
static char upd_staged_path[700] = "";
static char upd_staged_sha[65] = "";
static char upd_prev_tag[48] = "";
static UiBootState upd_boot;
static char upd_boot_dir[320] = "";
static char upd_boot_grub[420] = "";
static int upd_boot_ready = 0;
static char upd_boot_err[160] = "";
/* Update packages: selection, sequential download/apply. */
static int upd_pkg_sel[UI_UPD_MAX_PKGS];
static int upd_pkg_mode = 0;
static int upd_pkg_idx = -1;
static int upd_pkg_done = 0;
static char upd_pkg_type[16] = "";
static char upd_pkg_name[160] = "";
static char upd_pkg_url[700] = "";
static long long upd_pkg_size = 0;
static int upd_pkg_has_sha = 0;

static int upd_confirm = 0;       /* install confirmation visible */
static int upd_restart_confirm = 0;
static int upd_reboot_requested = 0;
static int upd_job = 0;           /* 0 none, 1 check, 2 checksum, 3 asset */
static int upd_job_manual = 0;
static pid_t upd_pid = -1;
static long long upd_job_start_ms = 0;
static long long upd_progress = 0, upd_total = 0;
static int upd_progress_pct = 0;
static int upd_verified = 0;
static char upd_expected_sha[65] = "";
static char upd_asset_tmp[400] = "";
static char upd_sha_tmp[400] = "";
static lv_timer_t *upd_timer = NULL;
static lv_timer_t *upd_auto_timer = NULL;
static lv_obj_t *upd_bar = NULL, *upd_pct_lbl = NULL, *upd_status_lbl = NULL;
/* Local update source (0.1.0-beta.20): folder or USB stick with .vpkg files. */
static char upd_local_dir[700] = "";
static char upd_local_files[UI_UPDATE_LOCAL_MAX][UI_UPDATE_LOCAL_PATH];
static int upd_local_n = 0;
static char upd_local_msg[240] = "";
static int upd_local_ok = 0;
static lv_obj_t *upd_local_ta = NULL;
static int upd_last_pct_shown = -1;

static void update_page(lv_obj_t *c);
static void update_open(void);
static void update_auto_schedule(long long delay_s);
static void update_auto_reset(void);
static void upd_timer_cb(lv_timer_t *t);

static long long upd_now(void) { return (long long)time(NULL); }
static long long upd_mono_ms(void) { return ui_mono_ms(); }

static int upd_parent_writable(const char *path) {
    char d[320];
    snprintf(d, sizeof(d), "%s", path);
    char *slash = strrchr(d, '/');
    if (!slash) return 0;
    *slash = 0;
    return access(d[0] ? d : "/", W_OK) == 0;
}

static void upd_paths_init(void) {
    if (upd_state_path[0]) return;
    const char *ov = getenv("VALEOS_UPDATE_STATE");
    if (ov && ov[0]) {
        snprintf(upd_state_path, sizeof(upd_state_path), "%s", ov);
    } else {
        const char *cand[] = { "/var/lib/valeos/update.state", "/run/valeos/update.state", "/tmp/valeos-update.state" };
        for (int i = 0; i < 3; i++) {
            if (upd_parent_writable(cand[i])) { snprintf(upd_state_path, sizeof(upd_state_path), "%s", cand[i]); break; }
        }
        if (!upd_state_path[0]) snprintf(upd_state_path, sizeof(upd_state_path), "/tmp/valeos-update.state");
    }
    const char *od = getenv("VALEOS_UPDATE_DIR");
    if (od && od[0]) {
        snprintf(upd_data_dir, sizeof(upd_data_dir), "%s", od);
    } else {
        const char *dcand[] = { "/var/lib/valeos/updates", "/run/valeos/updates", "/tmp/valeos-updates" };
        for (int i = 0; i < 3; i++) {
            if (upd_parent_writable(dcand[i]) || access(dcand[i], W_OK) == 0) {
                snprintf(upd_data_dir, sizeof(upd_data_dir), "%s", dcand[i]);
                break;
            }
        }
        if (!upd_data_dir[0]) snprintf(upd_data_dir, sizeof(upd_data_dir), "/tmp/valeos-updates");
    }
    mkdir(upd_data_dir, 0755);
}

static const char *upd_feed_url(void) {
    const char *e = getenv("VALEOS_UPDATE_FEED");
    return (e && e[0]) ? e : VALEOS_UPDATE_FEED_DEFAULT;
}

/* State strings are one line per key: newlines/backslashes are escaped. */
static void upd_esc(const char *in, char *out, size_t n) {
    size_t w = 0;
    if (!out || n == 0) return;
    if (!in) { out[0] = 0; return; }
    for (const char *p = in; *p && w + 3 < n; p++) {
        if (*p == '\\') { out[w++] = '\\'; out[w++] = '\\'; }
        else if (*p == '\n') { out[w++] = '\\'; out[w++] = 'n'; }
        else if (*p == '\r') continue;
        else out[w++] = *p;
    }
    out[w] = 0;
}

static void upd_unesc(const char *in, char *out, size_t n) {
    size_t w = 0;
    if (!out || n == 0) return;
    if (!in) { out[0] = 0; return; }
    for (const char *p = in; *p && w + 1 < n; p++) {
        if (*p == '\\' && p[1]) {
            p++;
            if (*p == 'n') out[w++] = '\n';
            else out[w++] = *p;
        } else {
            out[w++] = *p;
        }
    }
    out[w] = 0;
}

static void upd_state_write(void) {
    upd_paths_init();
    char tmp[340];
    snprintf(tmp, sizeof(tmp), "%s.tmp", upd_state_path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    char esc[2200];
    fprintf(f, "last_check=%lld\nstatus=%d\n", upd_last_check, upd_status);
    upd_esc(upd_error, esc, sizeof(esc)); fprintf(f, "error=%s\n", esc);
    fprintf(f, "newer=%d\nnotified=", upd_has_newer);
    upd_esc(upd_notified_tag, esc, sizeof(esc)); fprintf(f, "%s\n", esc);
    upd_esc(upd_latest.tag, esc, sizeof(esc)); fprintf(f, "tag=%s\n", esc);
    upd_esc(upd_latest.name, esc, sizeof(esc)); fprintf(f, "name=%s\n", esc);
    upd_esc(upd_latest.published, esc, sizeof(esc)); fprintf(f, "published=%s\n", esc);
    upd_esc(upd_latest.url, esc, sizeof(esc)); fprintf(f, "url=%s\n", esc);
    upd_esc(upd_latest.notes, esc, sizeof(esc)); fprintf(f, "notes=%s\n", esc);
    fprintf(f, "prerelease=%d\nhas_asset=%d\nasset_size=%lld\nhas_sha=%d\n",
            upd_latest.prerelease, upd_latest.has_asset, upd_latest.asset_size, upd_latest.has_sha);
    upd_esc(upd_latest.asset_name, esc, sizeof(esc)); fprintf(f, "asset_name=%s\n", esc);
    upd_esc(upd_latest.asset_url, esc, sizeof(esc)); fprintf(f, "asset_url=%s\n", esc);
    upd_esc(upd_latest.sha_name, esc, sizeof(esc)); fprintf(f, "sha_name=%s\n", esc);
    upd_esc(upd_latest.sha_url, esc, sizeof(esc)); fprintf(f, "sha_url=%s\n", esc);
    upd_esc(upd_staged_tag, esc, sizeof(esc)); fprintf(f, "staged_tag=%s\n", esc);
    upd_esc(upd_staged_path, esc, sizeof(esc)); fprintf(f, "staged_path=%s\n", esc);
    upd_esc(upd_staged_sha, esc, sizeof(esc)); fprintf(f, "staged_sha=%s\n", esc);
    upd_esc(upd_prev_tag, esc, sizeof(esc)); fprintf(f, "prev_tag=%s\n", esc);
    fprintf(f, "npkgs=%d\n", upd_latest.npkgs);
    for (int i = 0; i < upd_latest.npkgs && i < UI_UPD_MAX_PKGS; i++) {
        fprintf(f, "pkg%d_type=%s\n", i, upd_latest.pkgs[i].type);
        upd_esc(upd_latest.pkgs[i].name, esc, sizeof(esc)); fprintf(f, "pkg%d_name=%s\n", i, esc);
        upd_esc(upd_latest.pkgs[i].url, esc, sizeof(esc)); fprintf(f, "pkg%d_url=%s\n", i, esc);
        upd_esc(upd_latest.pkgs[i].sha_name, esc, sizeof(esc)); fprintf(f, "pkg%d_sha_name=%s\n", i, esc);
        upd_esc(upd_latest.pkgs[i].sha_url, esc, sizeof(esc)); fprintf(f, "pkg%d_sha_url=%s\n", i, esc);
        fprintf(f, "pkg%d_size=%lld\npkg%d_has_sha=%d\n", i, upd_latest.pkgs[i].size, i, upd_latest.pkgs[i].has_sha);
    }
    fclose(f);
    rename(tmp, upd_state_path);
}

static void upd_state_load(void) {
    upd_paths_init();
    memset(&upd_latest, 0, sizeof(upd_latest));
    FILE *f = fopen(upd_state_path, "r");
    if (!f) return;
    char line[2200];
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if (!strcmp(k, "last_check")) upd_last_check = strtoll(v, NULL, 10);
        else if (!strcmp(k, "status")) upd_status = atoi(v);
        else if (!strcmp(k, "error")) upd_unesc(v, upd_error, sizeof(upd_error));
        else if (!strcmp(k, "newer")) upd_has_newer = atoi(v) ? 1 : 0;
        else if (!strcmp(k, "notified")) upd_unesc(v, upd_notified_tag, sizeof(upd_notified_tag));
        else if (!strcmp(k, "tag")) upd_unesc(v, upd_latest.tag, sizeof(upd_latest.tag));
        else if (!strcmp(k, "name")) upd_unesc(v, upd_latest.name, sizeof(upd_latest.name));
        else if (!strcmp(k, "published")) upd_unesc(v, upd_latest.published, sizeof(upd_latest.published));
        else if (!strcmp(k, "url")) upd_unesc(v, upd_latest.url, sizeof(upd_latest.url));
        else if (!strcmp(k, "notes")) upd_unesc(v, upd_latest.notes, sizeof(upd_latest.notes));
        else if (!strcmp(k, "prerelease")) upd_latest.prerelease = atoi(v) ? 1 : 0;
        else if (!strcmp(k, "has_asset")) upd_latest.has_asset = atoi(v) ? 1 : 0;
        else if (!strcmp(k, "asset_size")) upd_latest.asset_size = strtoll(v, NULL, 10);
        else if (!strcmp(k, "has_sha")) upd_latest.has_sha = atoi(v) ? 1 : 0;
        else if (!strcmp(k, "asset_name")) upd_unesc(v, upd_latest.asset_name, sizeof(upd_latest.asset_name));
        else if (!strcmp(k, "asset_url")) upd_unesc(v, upd_latest.asset_url, sizeof(upd_latest.asset_url));
        else if (!strcmp(k, "sha_name")) upd_unesc(v, upd_latest.sha_name, sizeof(upd_latest.sha_name));
        else if (!strcmp(k, "sha_url")) upd_unesc(v, upd_latest.sha_url, sizeof(upd_latest.sha_url));
        else if (!strcmp(k, "staged_tag")) upd_unesc(v, upd_staged_tag, sizeof(upd_staged_tag));
        else if (!strcmp(k, "staged_path")) upd_unesc(v, upd_staged_path, sizeof(upd_staged_path));
        else if (!strcmp(k, "staged_sha")) upd_unesc(v, upd_staged_sha, sizeof(upd_staged_sha));
        else if (!strcmp(k, "prev_tag")) upd_unesc(v, upd_prev_tag, sizeof(upd_prev_tag));
        else if (!strcmp(k, "npkgs")) upd_latest.npkgs = atoi(v);
        else if (!strncmp(k, "pkg", 3)) {
            int pi = -1;
            char field[24] = "";
            if (sscanf(k, "pkg%d_%23s", &pi, field) == 2 && pi >= 0 && pi < UI_UPD_MAX_PKGS) {
                if (pi + 1 > upd_latest.npkgs) upd_latest.npkgs = pi + 1;
                UiPkgAsset *pa = &upd_latest.pkgs[pi];
                if (!strcmp(field, "type")) upd_unesc(v, pa->type, sizeof(pa->type));
                else if (!strcmp(field, "name")) upd_unesc(v, pa->name, sizeof(pa->name));
                else if (!strcmp(field, "url")) upd_unesc(v, pa->url, sizeof(pa->url));
                else if (!strcmp(field, "sha_name")) upd_unesc(v, pa->sha_name, sizeof(pa->sha_name));
                else if (!strcmp(field, "sha_url")) upd_unesc(v, pa->sha_url, sizeof(pa->sha_url));
                else if (!strcmp(field, "size")) pa->size = strtoll(v, NULL, 10);
                else if (!strcmp(field, "has_sha")) pa->has_sha = atoi(v) ? 1 : 0;
            }
        }
    }
    if (upd_latest.npkgs < 0) upd_latest.npkgs = 0;
    if (upd_latest.npkgs > UI_UPD_MAX_PKGS) upd_latest.npkgs = UI_UPD_MAX_PKGS;
    fclose(f);
}

static void upd_log(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fputs("valeos: update ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    fflush(stderr);
    va_end(ap);
}

static void upd_ui_refresh(void) {
    if (wm.w[WIN_UPDATE].exists && !wm.w[WIN_UPDATE].minimized) render_window(WIN_UPDATE);
}

static void upd_boot_refresh(void) {
    ui_boot_load(upd_boot_dir, &upd_boot);
    if (!upd_boot.active[0]) snprintf(upd_boot.active, sizeof(upd_boot.active), "%s", VALEOS_VERSION);
}

static void upd_boot_paths_init(void) {
    if (upd_boot_dir[0]) return;
    ui_boot_dir_default(upd_boot_dir, sizeof(upd_boot_dir));
    ui_boot_grub_path(upd_boot_dir, upd_boot_grub, sizeof(upd_boot_grub));
}

static int upd_boot_activate_staged(void) {
    upd_boot_paths_init();
    char root[160] = "";
    ui_boot_root_default(root, sizeof(root));
    char err[160] = "";
    int r = ui_boot_activate(upd_boot_dir, upd_boot_grub, upd_staged_tag, upd_staged_path,
                             upd_staged_sha, VALEOS_VERSION, root, err, sizeof(err));
    if (r >= 0) {
        upd_boot_ready = 1;
        upd_boot_err[0] = 0;
        upd_boot_refresh();
        upd_log("boot activate rc=%d active=%s previous=%s pending=%s", r,
                upd_boot.active, upd_boot.previous, upd_boot.pending);
    } else {
        upd_boot_ready = 0;
        snprintf(upd_boot_err, sizeof(upd_boot_err), "%s", err[0] ? err : "Aktivierung fehlgeschlagen.");
        upd_log("boot activate failed tag=%s err=\"%s\"", upd_staged_tag, upd_boot_err);
        upd_boot_refresh();
    }
    return r;
}

static void upd_ui_progress(void) {
    if (!upd_bar || !lv_obj_is_valid(upd_bar)) return;
    if (upd_total > 0) {
        long long pct = upd_progress * 100 / upd_total;
        if (pct < 0) pct = 0;
        if (pct > 100) pct = 100;
        upd_progress_pct = (int)pct;
        lv_bar_set_value(upd_bar, (int32_t)pct, LV_ANIM_OFF);
        if (upd_progress_pct != upd_last_pct_shown && upd_pct_lbl && lv_obj_is_valid(upd_pct_lbl)) {
            char b[64];
            snprintf(b, sizeof(b), "%d %%  (%lld / %lld Bytes)", upd_progress_pct, upd_progress, upd_total);
            lv_label_set_text(upd_pct_lbl, b);
            upd_last_pct_shown = upd_progress_pct;
        }
    } else {
        int spin = (int)((ui_mono_ms() - upd_job_start_ms) / 250) % 4;
        lv_bar_set_value(upd_bar, 25 + spin * 20, LV_ANIM_OFF);
        if (upd_pct_lbl && lv_obj_is_valid(upd_pct_lbl)) lv_label_set_text(upd_pct_lbl, "Download laeuft ...");
    }
}

static pid_t upd_spawn_curl(const char *url, const char *out, int timeout_s) {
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
              "-A", "ValeOS-update", "-H", "Accept: application/vnd.github+json",
              "-o", out, url, (char *)NULL);
        execlp("curl", "curl", "-fsSL", "--connect-timeout", "10", "--max-time", ts,
               "-A", "ValeOS-update", "-H", "Accept: application/vnd.github+json",
               "-o", out, url, (char *)NULL);
        _exit(127);
    }
    return p;
}

static void upd_job_cancel(int quiet) {
    int was = upd_job;
    int was_pkg = upd_pkg_mode;
    int pkg_done = upd_pkg_done;
    if (upd_timer) { lv_timer_del(upd_timer); upd_timer = NULL; }
    if (upd_pid > 0) {
        kill(upd_pid, SIGTERM);
        int st;
        waitpid(upd_pid, &st, 0);
    }
    upd_pid = -1;
    upd_job = 0;
    if (was == 3 || was == 2) {
        if (upd_asset_tmp[0]) { unlink(upd_asset_tmp); upd_asset_tmp[0] = 0; }
        if (upd_pkg_sig_tmp[0]) { unlink(upd_pkg_sig_tmp); upd_pkg_sig_tmp[0] = 0; }
        if (upd_sha_tmp[0]) { unlink(upd_sha_tmp); upd_sha_tmp[0] = 0; }
        upd_status = 2;
        if (was_pkg) {
            snprintf(upd_error, sizeof(upd_error), "Installation abgebrochen (%d Pakete aktiv).", pkg_done);
            upd_log("package install canceled done=%d", pkg_done);
            if (!quiet) toast_show("Installation abgebrochen. Bereits aktive Pakete bleiben.", 0);
        } else {
            snprintf(upd_error, sizeof(upd_error), "%s", "Download abgebrochen.");
            upd_log("download canceled");
            if (!quiet) toast_show("Update-Download abgebrochen.", 0);
        }
        upd_pkg_mode = 0;
        upd_pkg_idx = -1;
    }
    upd_confirm = 0;
    upd_bar = NULL;
    upd_pct_lbl = NULL;
    upd_last_pct_shown = -1;
    upd_ui_refresh();
}

/* ---------- update package download and apply ---------- */
static void upd_pkg_err_msg(const char *msg) {
    upd_status = 2;
    snprintf(upd_error, sizeof(upd_error), "%s", msg);
    upd_log("package error: %s", msg);
    toast_show(msg, 0);
    upd_pkg_mode = 0;
    upd_pkg_idx = -1;
    upd_job = 0;
    upd_ui_refresh();
}

static void upd_pkg_start_next(void) {
    int next = -1;
    for (int i = upd_pkg_idx + 1; i < upd_latest.npkgs && i < UI_UPD_MAX_PKGS; i++) {
        if (upd_pkg_sel[i]) { next = i; break; }
    }
    if (next < 0) {
        upd_pkg_mode = 0;
        upd_pkg_idx = -1;
        upd_job = 0;
        upd_status = 1;
        upd_error[0] = 0;
        UiPkgInstalled ins[UI_PKG_MAX];
        int n = ui_pkg_state_load(upd_data_dir, ins, UI_PKG_MAX);
        int need_restart = 0;
        for (int i = 0; i < n; i++) if (!strcmp(ins[i].status, "pending")) need_restart = 1;
        char msg[200];
        snprintf(msg, sizeof(msg), "%s", need_restart
                 ? L("Pakete installiert. Neustart noetig.", "Packages installed. Restart needed.")
                 : L("Pakete installiert und aktiv.", "Packages installed and active."));
        upd_log("packages done count=%d restart=%d", upd_pkg_done, need_restart);
        toast_show(msg, 1);
        upd_ui_refresh();
        return;
    }
    upd_pkg_idx = next;
    UiPkgAsset *pa = &upd_latest.pkgs[next];
    snprintf(upd_pkg_type, sizeof(upd_pkg_type), "%s", pa->type);
    snprintf(upd_pkg_name, sizeof(upd_pkg_name), "%s", pa->name);
    snprintf(upd_pkg_url, sizeof(upd_pkg_url), "%s", pa->url);
    snprintf(upd_pkg_sig_url, sizeof(upd_pkg_sig_url), "%s.sig", upd_pkg_url);
    upd_pkg_size = pa->size;
    upd_pkg_has_sha = pa->has_sha;
    upd_expected_sha[0] = 0;
    upd_verified = 0;
    upd_progress = 0;
    upd_progress_pct = 0;
    upd_job_start_ms = upd_mono_ms();
    if (upd_timer) { lv_timer_del(upd_timer); upd_timer = NULL; }
    if (pa->has_sha && pa->sha_url[0]) {
        snprintf(upd_sha_tmp, sizeof(upd_sha_tmp), "%s/package.sha256", upd_data_dir);
        unlink(upd_sha_tmp);
        upd_job = 2;
        upd_pid = upd_spawn_curl(pa->sha_url, upd_sha_tmp, 25);
        if (upd_pid < 0) {
            upd_pkg_err_msg(L("Pruefsumme konnte nicht geladen werden.", "Checksum could not be loaded."));
            return;
        }
        upd_log("package checksum start type=%s url=%s", upd_pkg_type, pa->sha_url);
    } else {
        upd_pkg_err_msg(L("Paket ohne Pruefsumme abgelehnt.", "Package without checksum rejected."));
        return;
    }
    upd_timer = lv_timer_create(upd_timer_cb, 80, NULL);
    upd_ui_refresh();
}

static void upd_pkg_start_download(void) {
    snprintf(upd_asset_tmp, sizeof(upd_asset_tmp), "%s/package.part", upd_data_dir);
    unlink(upd_asset_tmp);
    snprintf(upd_pkg_sig_tmp, sizeof(upd_pkg_sig_tmp), "%s/package.sig", upd_data_dir);
    unlink(upd_pkg_sig_tmp);
    upd_total = upd_pkg_size > 0 ? upd_pkg_size : 0;
    upd_progress = 0;
    upd_progress_pct = 0;
    upd_job_start_ms = upd_mono_ms();
    if (upd_timer) { lv_timer_del(upd_timer); upd_timer = NULL; }
    upd_pid = upd_spawn_curl2(upd_pkg_url, upd_asset_tmp, upd_pkg_sig_url, upd_pkg_sig_tmp, 300);
    if (upd_pid < 0) {
        upd_pkg_err_msg(L("Download konnte nicht gestartet werden.", "Download could not be started."));
        return;
    }
    upd_job = 3;
    upd_log("package download start type=%s url=%s sig=%s size=%lld", upd_pkg_type, upd_pkg_url, upd_pkg_sig_url, upd_total);
    upd_timer = lv_timer_create(upd_timer_cb, 80, NULL);
    upd_ui_refresh();
}

static void upd_pkg_finish_asset(int rc) {
    if (rc != 0) {
        if (upd_asset_tmp[0]) unlink(upd_asset_tmp);
        upd_asset_tmp[0] = 0;
        if (upd_pkg_sig_tmp[0]) unlink(upd_pkg_sig_tmp);
        upd_pkg_sig_tmp[0] = 0;
        if (rc == 20) upd_pkg_err_msg(L("Signatur fehlt. Installation abgelehnt.", "Signature missing. Installation rejected."));
        else upd_pkg_err_msg(L("Paket-Download fehlgeschlagen.", "Package download failed."));
        return;
    }
    char actual[65] = "";
    if (ui_sha256_file(upd_asset_tmp, actual) != 0) {
        unlink(upd_asset_tmp);
        upd_asset_tmp[0] = 0;
        if (upd_pkg_sig_tmp[0]) unlink(upd_pkg_sig_tmp);
        upd_pkg_sig_tmp[0] = 0;
        upd_pkg_err_msg(L("Paket nicht lesbar.", "Package not readable."));
        return;
    }
    if (!upd_expected_sha[0] || strcmp(actual, upd_expected_sha) != 0) {
        unlink(upd_asset_tmp);
        upd_asset_tmp[0] = 0;
        if (upd_pkg_sig_tmp[0]) unlink(upd_pkg_sig_tmp);
        upd_pkg_sig_tmp[0] = 0;
        upd_log("package checksum mismatch type=%s expected=%s actual=%s", upd_pkg_type, upd_expected_sha, actual);
        upd_pkg_err_msg(L("Pruefsumme stimmt nicht. Installation abgelehnt.", "Checksum mismatch. Installation rejected."));
        return;
    }
    char sigerr[200] = "";
    char sig_key_id[65] = "";
    if (ui_pkg_verify_signature_any(upd_asset_tmp, upd_pkg_sig_tmp, upd_pkg_pubkey_path(),
                                    NULL, sig_key_id, sigerr, sizeof(sigerr)) != 0) {
        unlink(upd_asset_tmp);
        upd_asset_tmp[0] = 0;
        if (upd_pkg_sig_tmp[0]) unlink(upd_pkg_sig_tmp);
        upd_pkg_sig_tmp[0] = 0;
        upd_log("package signature rejected type=%s err=\"%s\"", upd_pkg_type, sigerr);
        upd_pkg_err_msg(sigerr[0] ? sigerr : L("Signatur ungueltig. Installation abgelehnt.", "Invalid signature. Installation rejected."));
        return;
    }
    if (upd_pkg_sig_tmp[0]) unlink(upd_pkg_sig_tmp);
    upd_pkg_sig_tmp[0] = 0;
    UiPkgManifest sigman;
    char sigmerr[200] = "";
    if (ui_pkg_read_manifest(upd_asset_tmp, &sigman, sigmerr, sizeof(sigmerr)) != 0) {
        unlink(upd_asset_tmp);
        upd_asset_tmp[0] = 0;
        upd_log("package manifest rejected type=%s err=\"%s\"", upd_pkg_type, sigmerr);
        upd_pkg_err_msg(sigmerr[0] ? sigmerr : L("Paket-Manifest ungueltig.", "Invalid package manifest."));
        return;
    }
    if (!sigman.key_id[0] || strcmp(sigman.key_id, sig_key_id) != 0) {
        unlink(upd_asset_tmp);
        upd_asset_tmp[0] = 0;
        upd_log("package key_id rejected type=%s manifest=%s signature=%s",
                upd_pkg_type, sigman.key_id, sig_key_id);
        upd_pkg_err_msg(L("Paket-Key-ID passt nicht zur Signatur. Installation abgelehnt.",
                          "Package key ID does not match the signature. Installation rejected."));
        return;
    }
    upd_log("package signature ok type=%s key_id=%s", upd_pkg_type, sig_key_id);
    char sysroot[320] = "";
    const char *sr = getenv("VALEOS_SYSROOT");
    if (sr && sr[0]) snprintf(sysroot, sizeof(sysroot), "%s", sr);
    UiPkgManifest man;
    char err[200] = "";
    int ir = ui_pkg_install(upd_asset_tmp, actual, upd_latest.tag, VALEOS_VERSION,
                            upd_data_dir, sysroot, &man, err, sizeof(err));
    unlink(upd_asset_tmp);
    upd_asset_tmp[0] = 0;
    if (ir != 0) {
        upd_log("package install failed type=%s err=\"%s\"", upd_pkg_type, err);
        upd_pkg_err_msg(err[0] ? err : L("Installation fehlgeschlagen.", "Installation failed."));
        return;
    }
    upd_pkg_done++;
    if (!man.restart) {
        char rp[400];
        snprintf(rp, sizeof(rp), "%s/reload", upd_data_dir);
        FILE *rf = fopen(rp, "a");
        if (rf) {
            fprintf(rf, "%s %s\n", man.type, man.version);
            fclose(rf);
        }
        upd_log("package active type=%s version=%s reload=ui", man.type, man.version);
    } else {
        upd_log("package staged type=%s version=%s restart=1 status=pending", man.type, man.version);
    }
    upd_status = 1;
    upd_error[0] = 0;
    upd_pkg_start_next();
}

static void upd_finish_check(int rc) {
    upd_paths_init();
    char json_path[360];
    snprintf(json_path, sizeof(json_path), "%s/feed.json", upd_data_dir);
    char *buf = NULL;
    long long now = upd_now();
    if (rc == 0) {
        FILE *f = fopen(json_path, "rb");
        if (f) {
