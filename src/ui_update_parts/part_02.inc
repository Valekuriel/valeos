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
            for (int i = 0; i < UI_UPD_MAX_PKGS; i++)
                upd_pkg_sel[i] = (i < rel.npkgs && !ui_pkg_type_restart(rel.pkgs[i].type)) ? 1 : 0;
            upd_log("found tag=%s channel=%d asset=%s size=%lld sha=%d pkgs=%d", rel.tag,
                    settings.update_channel, rel.asset_name, rel.asset_size, rel.has_sha, rel.npkgs);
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
            memset(upd_pkg_sel, 0, sizeof(upd_pkg_sel));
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
        if (upd_pkg_mode) {
            upd_pkg_err_msg(L("Pruefsumme nicht lesbar. Installation gestoppt.", "Checksum not readable. Installation stopped."));
            return;
        }
        upd_status = 2;
        snprintf(upd_error, sizeof(upd_error), "%s", "Pruefsumme nicht lesbar.");
        upd_log("checksum fetch failed");
        toast_show("Pruefsumme nicht lesbar. Download gestoppt.", 0);
        upd_ui_refresh();
        return;
    }
    if (upd_pkg_mode) {
        upd_log("package checksum ok type=%s sha256=%s", upd_pkg_type, upd_expected_sha);
        upd_pkg_start_download();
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
    if (upd_pkg_mode) {
        upd_pkg_finish_asset(rc);
        upd_daemon_reload_note();
        return;
    }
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
    for (int i = 0; i < UI_UPD_MAX_PKGS; i++)
        upd_pkg_sel[i] = (i < upd_latest.npkgs && !ui_pkg_type_restart(upd_latest.pkgs[i].type)) ? 1 : 0;
    update_auto_reset();
    if (upd_last_check > 0)
        upd_log("state loaded last_check=%lld newer=%d tag=%s", upd_last_check, upd_has_newer, upd_latest.tag);
}

/* ---------- update window actions ---------- */
static void update_check_cb(lv_event_t *e) { (void)e; update_check_start(1); }

/* ---------- local update source (0.1.0-beta.20) ---------- */
static void upd_local_scan(const char *dir, int logit) {
    char err[160] = "";
    int total = 0;
    upd_local_n = 0;
    upd_local_ok = 0;
    upd_local_msg[0] = 0;
    if (ui_update_local_scan(dir, upd_local_files, UI_UPDATE_LOCAL_MAX, &total, err, sizeof(err)) != 0) {
        snprintf(upd_local_msg, sizeof(upd_local_msg), "%s", err[0] ? err : "Ordner nicht lesbar.");
        if (logit) { fprintf(stderr, "valeos: update local scan dir=\"%s\" ok=0 err=\"%s\"\n", dir ? dir : "", upd_local_msg); fflush(stderr); }
        return;
    }
    upd_local_n = total < UI_UPDATE_LOCAL_MAX ? total : UI_UPDATE_LOCAL_MAX;
    upd_local_ok = 1;
    if (total == 0) snprintf(upd_local_msg, sizeof(upd_local_msg), "%s", L("Keine .vpkg-Dateien in diesem Ordner gefunden.", "No .vpkg files found in this folder."));
    else snprintf(upd_local_msg, sizeof(upd_local_msg), L("%d Update-Paket(e) gefunden. Installation nur auf Klick, ohne Netzwerk.", "%d update package(s) found. Install only on click, without network."), total);
    if (logit) { fprintf(stderr, "valeos: update local scan dir=\"%s\" ok=1 found=%d shown=%d\n", dir, total, upd_local_n); fflush(stderr); }
}

static void update_local_scan_cb(lv_event_t *e) {
    (void)e;
    const char *txt = upd_local_ta ? lv_textarea_get_text(upd_local_ta) : upd_local_dir;
    snprintf(upd_local_dir, sizeof(upd_local_dir), "%s", txt ? txt : "");
    upd_local_scan(upd_local_dir, 1);
    upd_ui_refresh();
}

static void update_local_usb_cb(lv_event_t *e) {
    (void)e;
    const char *found = NULL;
    const char *env = getenv("VALEOS_USB_DIR");
    if (env && env[0]) {
        upd_local_scan(env, 0);
        if (upd_local_n > 0) found = env;
    }
    if (!found) {
        static const char *const pat[2] = { "/media/*", "/run/media/*/*" };
        for (int k = 0; k < 2 && !found; k++) {
            glob_t g;
            if (glob(pat[k], GLOB_ONLYDIR, NULL, &g) != 0) continue;
            for (size_t i = 0; i < g.gl_pathc; i++) {
                upd_local_scan(g.gl_pathv[i], 0);
                if (upd_local_n > 0) {
                    snprintf(upd_local_dir, sizeof(upd_local_dir), "%s", g.gl_pathv[i]);
                    found = upd_local_dir;
                    break;
                }
            }
            globfree(&g);
        }
    }
    if (found) {
        snprintf(upd_local_dir, sizeof(upd_local_dir), "%s", found);
        upd_local_scan(upd_local_dir, 1);
        if (upd_local_ta) lv_textarea_set_text(upd_local_ta, upd_local_dir);
    } else {
        upd_local_n = 0;
        upd_local_ok = 0;
        snprintf(upd_local_msg, sizeof(upd_local_msg), "%s", L("Kein USB-Stick mit .vpkg-Dateien gefunden.", "No USB stick with .vpkg files found."));
        fprintf(stderr, "valeos: update local usb ok=0\n");
        fflush(stderr);
    }
    upd_ui_refresh();
}

static void update_local_install_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (upd_job != 0 || idx < 0 || idx >= upd_local_n) return;
    const char *file = upd_local_files[idx];
    const char *base = strrchr(file, '/');
    base = base ? base + 1 : file;
    upd_local_ok = 0;
    char sig[UI_UPDATE_LOCAL_PATH + 8];
    snprintf(sig, sizeof(sig), "%s.sig", file);
    char actual[65] = "";
    if (ui_sha256_file(file, actual) != 0) {
        snprintf(upd_local_msg, sizeof(upd_local_msg), L("Paket nicht lesbar: %s", "Package not readable: %s"), base);
        upd_log("local install file=%s ok=0 err=\"not readable\"", base);
        upd_ui_refresh();
        return;
    }
    char sigerr[200] = "", key_id[65] = "";
    if (ui_pkg_verify_signature_any(file, sig, upd_pkg_pubkey_path(), NULL, key_id, sigerr, sizeof(sigerr)) != 0) {
        snprintf(upd_local_msg, sizeof(upd_local_msg), "%s: %s", base,
                 sigerr[0] ? sigerr : L("Signatur ungueltig. Installation abgelehnt.", "Invalid signature. Installation rejected."));
        upd_log("local install file=%s ok=0 signature err=\"%s\"", base, sigerr);
        upd_ui_refresh();
        return;
    }
    UiPkgManifest man, out;
    char err[200] = "";
    if (ui_pkg_read_manifest(file, &man, err, sizeof(err)) != 0) {
        snprintf(upd_local_msg, sizeof(upd_local_msg), "%s: %s", base, err[0] ? err : L("Paket-Manifest ungueltig.", "Invalid package manifest."));
        upd_log("local install file=%s ok=0 manifest err=\"%s\"", base, err);
        upd_ui_refresh();
        return;
    }
    if (!man.key_id[0] || strcmp(man.key_id, key_id) != 0) {
        snprintf(upd_local_msg, sizeof(upd_local_msg), "%s: %s", base,
                 L("Paket-Key-ID passt nicht zur Signatur. Installation abgelehnt.", "Package key ID does not match the signature. Installation rejected."));
        upd_log("local install file=%s ok=0 key_id mismatch", base);
        upd_ui_refresh();
        return;
    }
    char sysroot[320] = "";
    const char *sr = getenv("VALEOS_SYSROOT");
    if (sr && sr[0]) snprintf(sysroot, sizeof(sysroot), "%s", sr);
    if (ui_pkg_install(file, actual, "", VALEOS_VERSION, upd_data_dir, sysroot, &out, err, sizeof(err)) != 0) {
        snprintf(upd_local_msg, sizeof(upd_local_msg), "%s: %s", base, err[0] ? err : L("Installation fehlgeschlagen.", "Installation failed."));
        upd_log("local install file=%s ok=0 install err=\"%s\"", base, err);
        upd_ui_refresh();
        return;
    }
    if (!out.restart) {
        char rp[400];
        snprintf(rp, sizeof(rp), "%s/reload", upd_data_dir);
        FILE *rf = fopen(rp, "a");
        if (rf) { fprintf(rf, "%s %s\n", out.type, out.version); fclose(rf); }
        upd_daemon_reload_note();
        snprintf(upd_local_msg, sizeof(upd_local_msg), L("%s %s installiert (ohne Neustart).", "%s %s installed (no restart)."), out.type, out.version);
    } else {
        snprintf(upd_local_msg, sizeof(upd_local_msg), L("%s %s installiert. Neustart noetig.", "%s %s installed. Restart needed."), out.type, out.version);
    }
    upd_local_ok = 1;
    upd_status = 1;
    upd_error[0] = 0;
    upd_log("local install file=%s type=%s version=%s ok=1 restart=%d key_id=%s", base, out.type, out.version, out.restart, key_id);
    upd_ui_refresh();
}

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
        memset(upd_pkg_sel, 0, sizeof(upd_pkg_sel));
        upd_status = 0;
        upd_error[0] = 0;
        upd_state_write();
        if (settings.update_check) update_auto_reset();
    }
    upd_ui_refresh();
}

static void update_install_click_cb(lv_event_t *e) {
    (void)e;
    if (!upd_has_newer || upd_job != 0) return;
    if (upd_latest.npkgs > 0) {
        int any = 0;
        for (int i = 0; i < upd_latest.npkgs; i++) if (upd_pkg_sel[i]) any = 1;
        if (!any) return;
    } else if (!upd_latest.has_asset || strstr(upd_latest.asset_name, ".iso")) {
        return;
    }
    upd_confirm = 1;
    upd_restart_confirm = 0;
    upd_ui_refresh();
}

static void update_pkg_toggle_cb(lv_event_t *e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (i >= 0 && i < UI_UPD_MAX_PKGS) upd_pkg_sel[i] = upd_pkg_sel[i] ? 0 : 1;
    upd_ui_refresh();
}

static void update_confirm_no_cb(lv_event_t *e) {
    (void)e;
    upd_confirm = 0;
    upd_ui_refresh();
}

static void update_confirm_yes_cb(lv_event_t *e) {
    (void)e;
    if (upd_job != 0 || !upd_has_newer) return;
    upd_paths_init();
    if (upd_latest.npkgs > 0) {
        int cnt = 0;
        for (int i = 0; i < upd_latest.npkgs; i++) if (upd_pkg_sel[i]) cnt++;
        if (cnt == 0) return;
        upd_confirm = 0;
        upd_restart_confirm = 0;
        upd_status = 1;
        upd_error[0] = 0;
        upd_progress = 0;
        upd_progress_pct = 0;
        upd_pkg_mode = 1;
        upd_pkg_idx = -1;
        upd_pkg_done = 0;
        upd_log("package install start tag=%s selected=%d", upd_latest.tag, cnt);
        upd_pkg_start_next();
        return;
    }
    if (!upd_latest.has_asset) return;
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
    upd_boot_paths_init();
    upd_boot_refresh();
    if (!upd_staged_tag[0] && !upd_boot_ready && !upd_boot.pending[0]) return;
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
    upd_boot_paths_init();
    upd_boot_refresh();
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
    /* Restart button (staged release or pending package) is scrolled into
     * view at the end of the page build, so it is visible without manual
     * scrolling even when the page is longer than the window. */
    lv_obj_t *restart_btn = NULL;
    upd_bar = NULL;
    upd_pct_lbl = NULL;
    upd_status_lbl = NULL;
    upd_local_ta = NULL;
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
