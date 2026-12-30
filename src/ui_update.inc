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
static int upd_last_pct_shown = -1;

static void update_page(lv_obj_t *c);
static void update_open(void);
static void update_auto_schedule(long long delay_s);
static void update_auto_reset(void);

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
    }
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
        if (upd_sha_tmp[0]) { unlink(upd_sha_tmp); upd_sha_tmp[0] = 0; }
        upd_status = 2;
        snprintf(upd_error, sizeof(upd_error), "%s", "Download abgebrochen.");
        upd_log("download canceled");
        if (!quiet) toast_show("Update-Download abgebrochen.", 0);
    }
    upd_confirm = 0;
    upd_bar = NULL;
    upd_pct_lbl = NULL;
    upd_last_pct_shown = -1;
    upd_ui_refresh();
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
            if (fseek(f, 0, SEEK_END) == 0) {
                long sz = ftell(f);
                if (sz > 0 && sz < 4 * 1024 * 1024) {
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
    UiRelease rel;
    int pick = buf ? ui_update_pick_release(buf, VALEOS_VERSION, settings.update_channel, &rel) : -1;
    free(buf);
    unlink(json_path);
    upd_confirm = 0;
    if (pick < 0) {
        upd_status = 2;
        snprintf(upd_error, sizeof(upd_error), "%s", rc == 0 ? "Release-Feed nicht lesbar." : "GitHub nicht erreichbar.");
        upd_log("check failed manual=%d err=\"%s\"", upd_job_manual, upd_error);
        if (upd_job_manual) toast_show("Update-Pruefung fehlgeschlagen.", 0);
    } else {
        upd_status = 1;
        upd_error[0] = 0;
        upd_last_check = now;
        upd_has_newer = pick;
        if (pick) {
            upd_latest = rel;
            upd_log("found tag=%s channel=%d asset=%s size=%lld sha=%d", rel.tag,
                    settings.update_channel, rel.asset_name, rel.asset_size, rel.has_sha);
            const char *short_tag = rel.tag;
            if (!strcmp(upd_notified_tag, rel.tag)) {
                /* already announced this version */
            } else {
                snprintf(upd_notified_tag, sizeof(upd_notified_tag), "%s", rel.tag);
                char title[160], body[240];
                snprintf(title, sizeof(title), "Neue Version %s", rel.tag);
                snprintf(body, sizeof(body), "ValeOS %s ist verfuegbar. Oeffne Updates, um zu installieren.", short_tag);
                notify_push("Updates", title, body, 0);
            }
        } else {
            memset(&upd_latest, 0, sizeof(upd_latest));
            upd_log("no newer release current=%s channel=%d", VALEOS_VERSION, settings.update_channel);
        }
    }
    upd_state_write();
    upd_ui_refresh();
    if (upd_job_manual) {
        upd_log("check done status=%d newer=%d", upd_status, upd_has_newer);
    }
}

static void upd_finish_sha(int rc) {
    upd_paths_init();
    char text[512] = "";
    if (rc == 0 && upd_sha_tmp[0]) {
        FILE *f = fopen(upd_sha_tmp, "r");
        if (f) {
            size_t n = fread(text, 1, sizeof(text) - 1, f);
            text[n] = 0;
            fclose(f);
        }
    }
    if (upd_sha_tmp[0]) unlink(upd_sha_tmp);
    upd_sha_tmp[0] = 0;
    if (rc != 0 || !ui_update_parse_sha(text, upd_expected_sha)) {
        upd_status = 2;
        snprintf(upd_error, sizeof(upd_error), "%s", "Pruefsumme nicht lesbar.");
        upd_log("checksum fetch failed");
        toast_show("Pruefsumme nicht lesbar. Download gestoppt.", 0);
        upd_ui_refresh();
        return;
    }
    /* Start the asset download now. */
    snprintf(upd_asset_tmp, sizeof(upd_asset_tmp), "%s/download.part", upd_data_dir);
    unlink(upd_asset_tmp);
    upd_total = upd_latest.asset_size > 0 ? upd_latest.asset_size : 0;
    upd_progress = 0;
    upd_progress_pct = 0;
    upd_job_start_ms = upd_mono_ms();
    upd_pid = upd_spawn_curl(upd_latest.asset_url, upd_asset_tmp, 600);
    if (upd_pid < 0) {
        upd_status = 2;
        snprintf(upd_error, sizeof(upd_error), "%s", "Download konnte nicht gestartet werden.");
        upd_job = 0;
        upd_ui_refresh();
        return;
    }
    upd_job = 3;
    upd_log("download start tag=%s url=%s size=%lld", upd_latest.tag, upd_latest.asset_url, upd_total);
    upd_ui_refresh();
}

static void upd_finish_asset(int rc) {
    upd_paths_init();
    if (rc != 0) {
        if (upd_asset_tmp[0]) unlink(upd_asset_tmp);
        upd_asset_tmp[0] = 0;
        upd_status = 2;
        snprintf(upd_error, sizeof(upd_error), "%s", "Download fehlgeschlagen.");
        upd_log("download failed rc=%d", rc);
        toast_show("Update-Download fehlgeschlagen.", 0);
        upd_ui_refresh();
        return;
    }
    /* Verify checksum when the release offers one; otherwise compute it. */
    char actual[65] = "";
    if (ui_sha256_file(upd_asset_tmp, actual) != 0) {
        unlink(upd_asset_tmp);
        upd_asset_tmp[0] = 0;
        upd_status = 2;
        snprintf(upd_error, sizeof(upd_error), "%s", "Heruntergeladene Datei nicht lesbar.");
        upd_log("download hash read failed");
        toast_show("Update nicht lesbar. Download verworfen.", 0);
        upd_ui_refresh();
        return;
    }
    if (upd_expected_sha[0]) {
        if (strcmp(actual, upd_expected_sha) != 0) {
            unlink(upd_asset_tmp);
            upd_asset_tmp[0] = 0;
            upd_verified = 0;
            upd_status = 2;
            snprintf(upd_error, sizeof(upd_error), "%s", "Pruefsumme stimmt nicht.");
            upd_log("checksum mismatch expected=%s actual=%s", upd_expected_sha, actual);
            toast_show("Pruefsumme stimmt nicht. Update verworfen.", 0);
            upd_ui_refresh();
            return;
        }
        upd_verified = 1;
        upd_log("checksum ok sha256=%s", actual);
    } else {
        upd_verified = 0;
        upd_log("checksum computed (no .sha256 asset) sha256=%s", actual);
    }
    /* Stage the verified file and keep the previous staged release. */
    char safe_tag[64];
    snprintf(safe_tag, sizeof(safe_tag), "%s", upd_latest.tag);
    for (char *p = safe_tag; *p; p++)
        if (!(isalnum((unsigned char)*p) || *p == '.' || *p == '-' || *p == '_')) *p = '_';
    char dir[400], final[700], stageconf[700];
    snprintf(dir, sizeof(dir), "%s/%s", upd_data_dir, safe_tag);
    mkdir(upd_data_dir, 0755);
    mkdir(dir, 0755);
    snprintf(final, sizeof(final), "%s/%s", dir, upd_latest.asset_name[0] ? upd_latest.asset_name : "update.bin");
    if (rename(upd_asset_tmp, final) != 0) {
        unlink(upd_asset_tmp);
        upd_asset_tmp[0] = 0;
        upd_status = 2;
        snprintf(upd_error, sizeof(upd_error), "%s", "Update konnte nicht abgelegt werden.");
        upd_log("stage rename failed dir=%s", dir);
        toast_show("Update konnte nicht abgelegt werden.", 0);
        upd_ui_refresh();
        return;
    }
    upd_asset_tmp[0] = 0;
    if (upd_staged_tag[0] && strcmp(upd_staged_tag, upd_latest.tag) != 0)
        snprintf(upd_prev_tag, sizeof(upd_prev_tag), "%s", upd_staged_tag);
    snprintf(upd_staged_tag, sizeof(upd_staged_tag), "%s", upd_latest.tag);
    snprintf(upd_staged_path, sizeof(upd_staged_path), "%s", final);
    snprintf(upd_staged_sha, sizeof(upd_staged_sha), "%s", actual);
    snprintf(stageconf, sizeof(stageconf), "%s/stage.conf", upd_data_dir);
    FILE *sf = fopen(stageconf, "w");
    if (sf) {
        fprintf(sf, "version=%s\nasset=%s\nsha256=%s\nverified=%d\nrunning=%s\nprevious=%s\n",
                upd_latest.tag, final, actual, upd_verified, VALEOS_VERSION, upd_prev_tag);
        fclose(sf);
    }
    upd_status = 1;
    upd_error[0] = 0;
    upd_log("staged tag=%s path=%s verified=%d previous=%s fallback=%s",
            upd_latest.tag, final, upd_verified, upd_prev_tag, VALEOS_VERSION);
    int boot_rc = upd_boot_activate_staged();
    upd_state_write();
    if (boot_rc >= 0) toast_show("Update bereitgestellt und fuer den Neustart aktiviert.", 1);
    else toast_show("Update bereitgestellt, aber nicht bootfaehig.", 0);
    upd_ui_refresh();
}

static void upd_timer_cb(lv_timer_t *t) {
    (void)t;
    upd_timer = NULL;
    if (upd_job == 0) return;
    if (upd_pid > 0) {
        int st = 0;
        pid_t r = waitpid(upd_pid, &st, WNOHANG);
        if (r == 0) {
            if (upd_job == 3) {
                struct stat sb;
                if (stat(upd_asset_tmp, &sb) == 0) {
                    upd_progress = (long long)sb.st_size;
                    upd_ui_progress();
                }
            }
            return;
        }
        pid_t done_pid = upd_pid;
        upd_pid = -1;
        int rc = (r == done_pid) ? (WIFEXITED(st) ? WEXITSTATUS(st) : 1) : 1;
        int job = upd_job;
        if (job == 2) {
            upd_job = 0;
            upd_finish_sha(rc);
        } else if (job == 3) {
            upd_job = 0;
            upd_finish_asset(rc);
        } else if (job == 1) {
            upd_job = 0;
            upd_finish_check(rc);
            upd_job_manual = 0;
            if (settings.update_check && settings.net_on)
                update_auto_schedule(upd_status == 1 ? UI_UPD_INTERVAL_SEC : 600);
            else if (settings.update_check)
                update_auto_schedule(3600);
            return;
        }
    }
}

static void update_check_start(int manual) {
    if (upd_job != 0) return;
    if (!manual && (!settings.update_check || !settings.net_on)) {
        upd_log("check skipped auto allowed=%d net=%d", settings.update_check, settings.net_on);
        return;
    }
    if (manual && !settings.net_on) {
        upd_status = 2;
        snprintf(upd_error, sizeof(upd_error), "%s", "Netzwerk ist aus.");
        upd_ui_refresh();
        return;
    }
    upd_paths_init();
    char json_path[360];
    snprintf(json_path, sizeof(json_path), "%s/feed.json", upd_data_dir);
    unlink(json_path);
    upd_job = 1;
    upd_job_manual = manual ? 1 : 0;
    upd_job_start_ms = upd_mono_ms();
    upd_pid = upd_spawn_curl(upd_feed_url(), json_path, 25);
    if (upd_pid < 0) {
        upd_job = 0;
        upd_status = 2;
        snprintf(upd_error, sizeof(upd_error), "%s", "Pruefung konnte nicht gestartet werden.");
        upd_log("check spawn failed");
        upd_ui_refresh();
        return;
    }
    upd_log("check start manual=%d channel=%d url=%s", manual, settings.update_channel, upd_feed_url());
    if (upd_timer) lv_timer_del(upd_timer);
    upd_timer = lv_timer_create(upd_timer_cb, 80, NULL);
    upd_ui_refresh();
}

static void upd_auto_cb(lv_timer_t *t) {
    (void)t;
    upd_auto_timer = NULL;
    if (!settings.update_check) return;
    if (!settings.net_on) {
        update_auto_schedule(3600);
        return;
    }
    long long now = upd_now();
    if (!ui_update_due(upd_last_check, now, UI_UPD_INTERVAL_SEC)) {
        long long left = UI_UPD_INTERVAL_SEC - (now - upd_last_check);
        if (left < 1) left = 1;
        update_auto_schedule(left);
        return;
    }
    update_check_start(0);
    if (upd_job == 0 && settings.update_check) update_auto_schedule(600);
}

static void update_auto_schedule(long long delay_s) {
    if (upd_auto_timer) { lv_timer_del(upd_auto_timer); upd_auto_timer = NULL; }
    if (!settings.update_check) return;
#ifdef VALEOS_BENCH
    if (!getenv("VALEOS_UPDATE_FEED")) return;
#endif
    if (delay_s < 1) delay_s = 1;
    long long ms = delay_s * 1000;
    if (ms > 86400000LL) ms = 86400000LL;
    upd_auto_timer = lv_timer_create(upd_auto_cb, (uint32_t)ms, NULL);
    if (upd_auto_timer) lv_timer_set_repeat_count(upd_auto_timer, 1);
}

static void update_auto_reset(void) {
    if (upd_auto_timer) { lv_timer_del(upd_auto_timer); upd_auto_timer = NULL; }
    if (!settings.update_check || upd_job != 0) return;
    long long now = upd_now();
    if (ui_update_due(upd_last_check, now, UI_UPD_INTERVAL_SEC))
        update_auto_schedule(1);
    else
        update_auto_schedule(UI_UPD_INTERVAL_SEC - (now - upd_last_check));
}

static void update_init(void) {
    upd_paths_init();
    upd_state_load();
    upd_boot_paths_init();
    if (ui_boot_mark_ok(upd_boot_dir, VALEOS_VERSION))
        upd_log("boot start marker written tag=%s", VALEOS_VERSION);
    upd_boot_refresh();
    update_auto_reset();
    if (upd_last_check > 0)
        upd_log("state loaded last_check=%lld newer=%d tag=%s", upd_last_check, upd_has_newer, upd_latest.tag);
}

/* ---------- update window actions ---------- */
static void update_check_cb(lv_event_t *e) { (void)e; update_check_start(1); }

static void update_channel_cb(lv_event_t *e) {
    int ch = (int)(intptr_t)lv_event_get_user_data(e);
    ch = ch ? 1 : 0;
    if (settings.update_channel != ch) {
        settings.update_channel = ch;
        saved_settings.update_channel = ch;
        settings_save();
        upd_last_check = 0;
        upd_has_newer = 0;
        memset(&upd_latest, 0, sizeof(upd_latest));
        upd_status = 0;
        upd_error[0] = 0;
        upd_state_write();
        if (settings.update_check) update_auto_reset();
    }
    upd_ui_refresh();
}

static void update_install_click_cb(lv_event_t *e) {
    (void)e;
    if (!upd_has_newer || !upd_latest.has_asset || upd_job != 0) return;
    upd_confirm = 1;
    upd_restart_confirm = 0;
    upd_ui_refresh();
}

static void update_confirm_no_cb(lv_event_t *e) {
    (void)e;
    upd_confirm = 0;
    upd_ui_refresh();
}

static void update_confirm_yes_cb(lv_event_t *e) {
    (void)e;
    if (upd_job != 0 || !upd_has_newer || !upd_latest.has_asset) return;
    upd_paths_init();
    upd_confirm = 0;
    upd_verified = 0;
    upd_expected_sha[0] = 0;
    upd_status = 1;
    upd_error[0] = 0;
    upd_progress = 0;
    upd_progress_pct = 0;
    if (upd_latest.has_sha && upd_latest.sha_url[0]) {
        snprintf(upd_sha_tmp, sizeof(upd_sha_tmp), "%s/checksum.sha256", upd_data_dir);
        unlink(upd_sha_tmp);
        upd_job = 2;
        upd_job_start_ms = upd_mono_ms();
        upd_pid = upd_spawn_curl(upd_latest.sha_url, upd_sha_tmp, 25);
        if (upd_pid < 0) {
            upd_job = 0;
            upd_status = 2;
            snprintf(upd_error, sizeof(upd_error), "%s", "Pruefsumme konnte nicht geladen werden.");
            upd_ui_refresh();
            return;
        }
        upd_log("checksum start url=%s", upd_latest.sha_url);
        if (upd_timer) lv_timer_del(upd_timer);
        upd_timer = lv_timer_create(upd_timer_cb, 80, NULL);
        upd_ui_refresh();
        return;
    }
    /* No checksum asset: download directly and compute the hash afterwards. */
    snprintf(upd_asset_tmp, sizeof(upd_asset_tmp), "%s/download.part", upd_data_dir);
    unlink(upd_asset_tmp);
    upd_total = upd_latest.asset_size > 0 ? upd_latest.asset_size : 0;
    upd_progress = 0;
    upd_job = 3;
    upd_job_start_ms = upd_mono_ms();
    upd_pid = upd_spawn_curl(upd_latest.asset_url, upd_asset_tmp, 600);
    if (upd_pid < 0) {
        upd_job = 0;
        upd_status = 2;
        snprintf(upd_error, sizeof(upd_error), "%s", "Download konnte nicht gestartet werden.");
    } else {
        upd_log("download start tag=%s url=%s size=%lld", upd_latest.tag, upd_latest.asset_url, upd_total);
    }
    if (upd_timer) lv_timer_del(upd_timer);
    upd_timer = lv_timer_create(upd_timer_cb, 80, NULL);
    upd_ui_refresh();
}

static void update_cancel_cb(lv_event_t *e) {
    (void)e;
    if (upd_job == 1) return;   /* a running check is short; cancel not needed */
    if (upd_job != 0) upd_job_cancel(0);
}

static void update_restart_click_cb(lv_event_t *e) {
    (void)e;
    if (!upd_staged_tag[0]) return;
    upd_restart_confirm = 1;
    upd_confirm = 0;
    upd_ui_refresh();
}

static void update_restart_no_cb(lv_event_t *e) {
    (void)e;
    upd_restart_confirm = 0;
    upd_ui_refresh();
}

static void update_rollback_cb(lv_event_t *e) {
    (void)e;
    if (upd_job != 0) return;
    upd_boot_paths_init();
    char from[UI_BOOT_MAX_TAG] = "";
    int r = ui_boot_rollback(upd_boot_dir, upd_boot_grub, VALEOS_VERSION, &upd_boot, from, sizeof(from));
    if (r == 1) {
        upd_staged_tag[0] = 0;
        upd_staged_path[0] = 0;
        upd_staged_sha[0] = 0;
        upd_prev_tag[0] = 0;
        upd_boot_ready = 0;
        upd_boot_err[0] = 0;
        char sc[420];
        snprintf(sc, sizeof(sc), "%s/stage.conf", upd_data_dir);
        unlink(sc);
        upd_state_write();
        upd_boot_refresh();
        upd_log("boot rollback canceled pending tag=%s active=%s", from, upd_boot.active);
        toast_show("Bereitgestelltes Update verworfen. Die alte Version bleibt aktiv.", 1);
    } else if (r == 2) {
        upd_staged_tag[0] = 0;
        upd_staged_path[0] = 0;
        upd_staged_sha[0] = 0;
        upd_prev_tag[0] = 0;
        upd_boot_ready = 0;
        upd_boot_err[0] = 0;
        upd_state_write();
        upd_boot_refresh();
        upd_log("boot rollback switched active=%s previous=%s", upd_boot.active, upd_boot.previous);
        char msg[200];
        snprintf(msg, sizeof(msg), "Rueckfall: %s wird beim naechsten Start aktiv.", from);
        toast_show(msg, 1);
    } else {
        toast_show("Kein Rueckfall verfuegbar.", 0);
    }
    upd_ui_refresh();
}

static void update_restart_yes_cb(lv_event_t *e) {
    (void)e;
    if (!upd_boot_ready && !upd_boot.pending[0]) {
        upd_restart_confirm = 0;
        toast_show("Kein startbares Update aktiviert.", 0);
        upd_ui_refresh();
        return;
    }
    upd_restart_confirm = 0;
    upd_reboot_requested = 1;
    upd_log("reboot requested staged=%s", upd_staged_tag);
#ifdef VALEOS_BENCH
    toast_show("Neustart angefordert (Testmodus: kein echter Neustart).", 1);
#else
    toast_show("Neustart wird ausgefuehrt ...", 1);
    sync();
    reboot(RB_AUTOBOOT);
#endif
    upd_ui_refresh();
}

static void update_settings_link_cb(lv_event_t *e) { (void)e; update_open(); }

static void update_auto_toggle_cb(lv_event_t *e) {
    (void)e;
    settings.update_check = settings.update_check ? 0 : 1;
    saved_settings.update_check = settings.update_check;
    if (settings_save() == 0) upd_log("auto check setting=%d", settings.update_check);
    else toast_show("Einstellungen nicht schreibbar.", 0);
    update_auto_reset();
    upd_ui_refresh();
}

/* ---------- update window page ---------- */
static void upd_fmt_time(long long epoch, char *out, size_t n) {
    time_t t = (time_t)epoch;
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(out, n, "%d.%m.%Y %H:%M", &tm);
}

static void update_page(lv_obj_t *c) {
    upd_bar = NULL;
    upd_pct_lbl = NULL;
    upd_status_lbl = NULL;
    upd_last_pct_shown = -1;
    lv_obj_t *sc = lv_obj_create(c);
    lv_obj_set_pos(sc, 0, 0);
    lv_obj_set_size(sc, CW, CH);
    set_style(sc, C_BG, C_BG, 0);
    lv_obj_set_style_pad_all(sc, 0, 0);
    lv_obj_set_scroll_dir(sc, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(sc, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_clear_flag(sc, LV_OBJ_FLAG_SCROLL_ELASTIC);
    int w = CW - 48;
    if (w < 200) w = 200;

    make_label(sc, L("Updates", "Updates"), 24, 12, w, 0, C_TEXT, &valeos_font_28);
    char cur[160];
    snprintf(cur, sizeof(cur), "%s: ValeOS %s", L("Installiert", "Installed"), VALEOS_VERSION);
    make_label(sc, cur, 24, 52, w, 0, C_TEXT, &valeos_font_20);

    make_label(sc, L("Kanal", "Channel"), 24, 94, 90, 0, C_MUTED, &valeos_font_14);
    lv_obj_t *bs = make_btn(sc, "Stable", 112, 84, 100, 36, settings.update_channel == 0, update_channel_cb, (void *)(intptr_t)0);
    lv_obj_t *bb = make_btn(sc, "Beta", 220, 84, 100, 36, settings.update_channel == 1, update_channel_cb, (void *)(intptr_t)1);
    if (settings.update_channel == 0) { lv_obj_set_style_border_color(bs, lv_color_hex(C_AMBER), 0); lv_obj_set_style_border_width(bs, 2, 0); }
    else { lv_obj_set_style_border_color(bb, lv_color_hex(C_AMBER), 0); lv_obj_set_style_border_width(bb, 2, 0); }
    make_btn(sc, settings.update_check ? L("Auto: An", "Auto: on") : L("Auto: Aus", "Auto: off"),
             340, 84, 132, 36, 0, update_auto_toggle_cb, NULL);

    char st[700];
    if (upd_job == 1) snprintf(st, sizeof(st), "%s", L("Pruefung laeuft ...", "Checking ..."));
    else if (upd_status == 2) snprintf(st, sizeof(st), "%s: %s", L("Letzte Pruefung fehlgeschlagen", "Last check failed"), upd_error);
    else if (upd_status == 1) {
        char when[48] = "";
        if (upd_last_check > 0) upd_fmt_time(upd_last_check, when, sizeof(when));
        if (upd_has_newer) snprintf(st, sizeof(st), "%s: %s  -  %s %s", L("Zuletzt geprueft", "Last checked"), when,
                                    L("neue Version", "new version"), upd_latest.tag);
        else snprintf(st, sizeof(st), "%s: %s  -  %s", L("Zuletzt geprueft", "Last checked"), when,
                      L("alles aktuell", "up to date"));
    } else snprintf(st, sizeof(st), "%s", L("Noch nicht geprueft.", "Not checked yet."));
    upd_status_lbl = make_label(sc, st, 24, 132, w, 0,
                                upd_status == 2 ? C_RED : (upd_has_newer ? C_AMBER : C_MUTED), &valeos_font_16);

    int y = 166;
    if (upd_has_newer && upd_latest.tag[0]) {
        char head[240];
        snprintf(head, sizeof(head), "%s %s%s", L("Gefundene Version:", "Found version:"), upd_latest.tag,
                 upd_latest.prerelease ? " (Beta)" : "");
        make_label(sc, head, 24, y, w, 0, C_TEXT, &valeos_font_20);
        y += 30;
        char date[180];
        snprintf(date, sizeof(date), "%s: %s", L("Veroeffentlicht", "Published"),
                 upd_latest.published[0] ? upd_latest.published : "-");
        make_label(sc, date, 24, y, w, 0, C_MUTED, &valeos_font_14);
        y += 24;
        char ex[420];
        ui_update_notes_excerpt(upd_latest.notes, ex, sizeof(ex));
        int has_notes = ex[0] != 0;
        if (!has_notes) snprintf(ex, sizeof(ex), "%s", L("Keine Release-Notizen.", "No release notes."));
        make_label(sc, ex, 24, y, w, has_notes ? 126 : 24, C_TEXT, &valeos_font_14);
        y += has_notes ? 132 : 30;
    } else {
        make_label(sc, L("Kein neueres Release auf diesem Kanal.", "No newer release on this channel."),
                   24, y, w, 0, C_MUTED, &valeos_font_16);
        y += 34;
    }
    if (y < 280) y = 280;
    int can_install = upd_has_newer && upd_latest.has_asset && upd_job == 0;
    make_btn(sc, "Check now", 24, y, 136, 42, 0, update_check_cb, NULL);
    lv_obj_t *di = make_btn(sc, "Download and install", 172, y, 232, 42, can_install, update_install_click_cb, NULL);
    if (!can_install) {
        lv_obj_set_style_bg_opa(di, LV_OPA_50, 0);
        lv_obj_set_style_border_color(di, lv_color_hex(C_LINE), 0);
    }
    y += 56;

    if (upd_confirm && upd_has_newer) {
        char hs[64];
        if (upd_latest.asset_size > 0) {
            char num[32];
            snprintf(num, sizeof(num), "%lld", upd_latest.asset_size);
            human_size(num, hs, sizeof(hs));
        } else snprintf(hs, sizeof(hs), "?");
        char q[420];
        snprintf(q, sizeof(q), "%s %s (%s, %s) %s", L("Version", "Version"), upd_latest.tag, hs,
                 upd_latest.asset_name[0] ? upd_latest.asset_name : "update", L("installieren?", "install?"));
        make_label(sc, q, 24, y, w, 44, C_TEXT, &valeos_font_16);
        y += 48;
        make_btn(sc, L("Installieren", "Install"), 24, y, 160, 42, 1, update_confirm_yes_cb, NULL);
        make_btn(sc, L("Abbrechen", "Cancel"), 196, y, 140, 42, 0, update_confirm_no_cb, NULL);
        y += 56;
    } else if (upd_job == 2 || upd_job == 3) {
        char ptitle[240];
        if (upd_job == 2) snprintf(ptitle, sizeof(ptitle), "%s", L("Pruefsumme wird geladen ...", "Loading checksum ..."));
        else snprintf(ptitle, sizeof(ptitle), "%s %s", L("Lade", "Downloading"), upd_latest.tag);
        make_label(sc, ptitle, 24, y, w, 0, C_TEXT, &valeos_font_16);
        y += 28;
        upd_bar = lv_bar_create(sc);
        lv_obj_set_pos(upd_bar, 24, y);
        lv_obj_set_size(upd_bar, w - 150, 16);
        lv_bar_set_range(upd_bar, 0, 100);
        lv_bar_set_value(upd_bar, 0, LV_ANIM_OFF);
        lv_obj_set_style_radius(upd_bar, 0, 0);
        lv_obj_set_style_bg_color(upd_bar, lv_color_hex(C_PANEL), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(upd_bar, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_border_color(upd_bar, lv_color_hex(C_LINE), LV_PART_MAIN);
        lv_obj_set_style_border_width(upd_bar, 1, LV_PART_MAIN);
        lv_obj_set_style_bg_color(upd_bar, lv_color_hex(C_AMBER), LV_PART_INDICATOR);
        lv_obj_set_style_radius(upd_bar, 0, LV_PART_INDICATOR);
        upd_pct_lbl = make_label(sc, "", 24, y + 22, w - 150, 0, C_MUTED, &valeos_font_14);
        make_btn(sc, L("Abbrechen", "Cancel"), CW - 140, y - 4, 116, 42, 0, update_cancel_cb, NULL);
        y += 58;
        upd_ui_progress();
    } else if (upd_staged_tag[0]) {
        upd_boot_refresh();
        char sb[520];
        snprintf(sb, sizeof(sb), "%s: %s  (%s %s)", L("Bereitgestellt", "Staged"), upd_staged_tag,
                 L("Rueckfall", "Fallback"),
                 upd_boot.previous[0] ? upd_boot.previous : VALEOS_VERSION);
        make_label(sc, sb, 24, y, w, 44, C_GREEN, &valeos_font_16);
        y += 44;
        if (upd_boot_ready) {
            char bl[420];
            snprintf(bl, sizeof(bl), "%s: %s %s. %s: %s.",
                     L("Boot-Ziel", "Boot target"), upd_staged_tag, L("wird beim Neustart aktiv", "becomes active on restart"),
                     L("Alter Stand", "Old system"), upd_boot.previous[0] ? upd_boot.previous : VALEOS_VERSION);
            make_label(sc, bl, 24, y, w, 44, C_TEXT, &valeos_font_16);
            y += 46;
        } else if (upd_boot_err[0]) {
            char eb[420];
            snprintf(eb, sizeof(eb), "%s: %s", L("Nicht bootfaehig", "Not bootable"), upd_boot_err);
            make_label(sc, eb, 24, y, w, 44, C_RED, &valeos_font_16);
            y += 46;
        }
        if (upd_boot_ready) {
            if (upd_restart_confirm) {
                make_label(sc, L("Jetzt neu starten? Die neue Version wird beim Start aktiv; der alte Stand bleibt als Rueckfall.",
                                 "Restart now? The new version becomes active at boot; the old system stays as fallback."),
                           24, y, w, 44, C_TEXT, &valeos_font_16);
                y += 48;
                make_btn(sc, L("Neu starten", "Restart"), 24, y, 160, 42, 1, update_restart_yes_cb, NULL);
                make_btn(sc, L("Abbrechen", "Cancel"), 196, y, 140, 42, 0, update_restart_no_cb, NULL);
                y += 56;
            } else {
                make_btn(sc, L("Jetzt neu starten", "Restart now"), 24, y, 200, 42, 1, update_restart_click_cb, NULL);
                y += 56;
            }
        }
    }
    if (upd_job == 0) {
        upd_boot_refresh();
        char fb_label[240] = "";
        if (upd_boot.pending[0]) {
            const char *old = upd_boot.active[0] ? upd_boot.active : VALEOS_VERSION;
            snprintf(fb_label, sizeof(fb_label), "%s: %s %s", L("Rueckfall", "Fallback"), old, L("starten", "boot"));
        } else if (upd_boot.previous[0] && strcmp(upd_boot.previous, upd_boot.active) != 0) {
            snprintf(fb_label, sizeof(fb_label), "%s %s", L("Rueckfall auf", "Fallback to"), upd_boot.previous);
        }
        if (fb_label[0]) {
            make_btn(sc, fb_label, 24, y, 320, 42, 0, update_rollback_cb, NULL);
            y += 56;
        }
    }
    make_label(sc, L("Downloads kommen direkt von GitHub (browser_download_url).\n"
                     "Automatische Pruefung: hoechstens einmal pro Tag, nur mit Haekchen;\n"
                     "ohne Haekchen fragt Check now von Hand.",
                     "Downloads come directly from GitHub (browser_download_url).\n"
                     "Automatic check: at most once a day, only when enabled;\n"
                     "without it, Check now asks by hand."),
               24, y + 8, w, 0, C_MUTED, &valeos_font_14);
}

static void update_open(void) {
    if (lock_is_active()) return;
    top_panels_close();
    if (!wm.w[WIN_UPDATE].exists) create_window(WIN_UPDATE);
    focus_window(WIN_UPDATE);
    render_window(WIN_UPDATE);
    fprintf(stderr, "valeos: update window open\n");
    fflush(stderr);
    update_chrome();
}
