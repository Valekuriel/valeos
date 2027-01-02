        dump_ppm("out/probe_mm3_taskbar.ppm");
    } else if (probe_step == 3) {
        /* Hover preview on the Notes taskbar button, click the preview. */
        lv_obj_t *tb = wins[WIN_NOTES].task_btn;
        if (!tb) check(0, "Notes taskbar button missing");
        else {
            lv_area_t a;
            lv_obj_get_coords(tb, &a);
            mouse_move((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
            wait_ms(40); pump();
        }
        check(preview_for == WIN_NOTES && win_preview && !lv_obj_has_flag(win_preview, LV_OBJ_FLAG_HIDDEN),
              "hover over taskbar button shows the preview");
        dump_ppm("out/probe_mm4_preview.ppm");
        if (win_preview) {
            lv_area_t pa;
            lv_obj_get_coords(win_preview, &pa);
            mouse_click((pa.x1 + pa.x2) / 2, (pa.y1 + pa.y2) / 2);
            check(wm.active == WIN_NOTES && lv_obj_has_flag(win_preview, LV_OBJ_FLAG_HIDDEN),
                  "preview click focuses Notes and closes the preview");
        }
        mouse_move(600, 300);
        wait_ms(40); pump();
        check(win_preview && lv_obj_has_flag(win_preview, LV_OBJ_FLAG_HIDDEN), "moving away hides the preview");
    } else if (probe_step == 4) {
        /* Taskbar context menu: every entry on the Notes button. */
        lv_obj_t *tb = wins[WIN_NOTES].task_btn;
        lv_area_t a;
        lv_obj_get_coords(tb, &a);
        int tx = (a.x1 + a.x2) / 2, ty = (a.y1 + a.y2) / 2;
        right_click(tx, ty);
        check(context_is_open && ctx_win_id == WIN_NOTES && ctx_n == 4,
              "right click on taskbar button opens 4-entry window menu");
        check(ctx_menu_at(tx, ty, 4), "taskbar context menu opens at expected place");
        dump_ppm("out/probe_mm5_taskbar_ctx.ppm");
        click_obj(find_btn(ctx_menu, "Maximieren"));
        check(!context_is_open && wm.w[WIN_NOTES].maximized == 1, "Maximieren entry maximizes Notes");
        right_click(tx, ty);
        click_obj(find_btn(ctx_menu, "Öffnen"));
        check(!context_is_open && wm.active == WIN_NOTES, "Oeffnen entry focuses Notes");
        right_click(tx, ty);
        click_obj(find_btn(ctx_menu, "Minimieren"));
        check(!context_is_open && wm.w[WIN_NOTES].minimized == 1, "Minimieren entry minimizes Notes");
        right_click(tx, ty);
        click_obj(find_btn(ctx_menu, "Schließen"));
        check(!context_is_open && !wm.w[WIN_NOTES].exists, "Schliessen entry closes Notes");
    } else if (probe_step == 5) {
        /* Free taskbar context menu entries. */
        right_click(900, TASK_Y + TASK_H / 2);
        check(context_is_open && ctx_win_id == -1 && ctx_n == 3, "right click on free taskbar opens 3 entries");
        click_obj(find_btn(ctx_menu, "Task-Manager öffnen"));
        check(!context_is_open && wm.w[WIN_TASKS].exists && wm.active == WIN_TASKS,
              "Task-Manager entry opens Tasks");
        right_click(900, TASK_Y + TASK_H / 2);
        click_obj(find_btn(ctx_menu, "Taskleisten-Einstellungen"));
        check(!context_is_open && wm.active == WIN_SETTINGS, "Taskleisten-Einstellungen entry opens Settings");
        right_click(900, TASK_Y + TASK_H / 2);
        click_obj(find_btn(ctx_menu, "Startmenü anpassen"));
        check(!context_is_open && start_open && start_edit_mode == 1,
              "Startmenü anpassen opens the start menu in edit mode");
        click_obj(find_btn(start_menu, "Fertig"));
        check(start_edit_mode == 0, "Fertig leaves the edit mode");
        start_menu_set_open(0);
    } else if (probe_step == 6) {
        /* Desktop context menu near the bottom right: clamped position and entries.
         * Active window Settings adds "Aktives Fenster schließen" and beta.21 adds
         * "Bildschirmfoto speichern": seven entries. */
        right_click(1100, 730);
        check(context_is_open && ctx_n == 7, "right click on desktop opens 7 entries");
        check(ctx_menu_at(1100, 730, 7), "desktop context menu is clamped to the work area");
        dump_ppm("out/probe_mm6_desktop_ctx.ppm");
        mouse_click(1240, 400);
        check(!context_is_open, "click on free area closes the context menu");
        right_click(1100, 730);
        click_obj(find_btn(ctx_menu, "Einstellungen"));
        check(!context_is_open && wm.active == WIN_SETTINGS, "Einstellungen entry opens Settings");
        right_click(1100, 730);
        click_obj(find_btn(ctx_menu, "Startmenü öffnen"));
        check(!context_is_open && start_open == 1, "Startmenue entry opens the start menu");
        if (start_open) click_obj(start_btn);
        right_click(1100, 730);
        click_obj(find_btn(ctx_menu, "Hilfe und Shortcuts"));
        check(!context_is_open && wm.w[WIN_HELP].exists && wm.active == WIN_HELP,
              "Hilfe entry opens Help");
    } else if (probe_step == 7) {
        right_click(1100, 730);
        int n = ctx_n;
        check(n >= 5 && ctx_menu != NULL, "desktop context menu with active window");
        if (ctx_menu && find_btn(ctx_menu, "Aktives Fenster schließen"))
            click_obj(find_btn(ctx_menu, "Aktives Fenster schließen"));
        check(!context_is_open && !wm.w[WIN_HELP].exists, "Aktives Fenster schliessen closes Help");
        right_click(1100, 730);
        if (ctx_menu && find_btn(ctx_menu, "Alle Fenster minimieren"))
            click_obj(find_btn(ctx_menu, "Alle Fenster minimieren"));
        int any_vis = 0;
        for (int id = 0; id < WIN_COUNT; id++)
            if (wm.w[id].exists && !wm.w[id].minimized) any_vis = 1;
        check(!context_is_open && any_vis == 0, "Alle Fenster minimieren minimizes all windows");
        dump_ppm("out/probe_mm7_all_minimized.ppm");
    } else if (probe_step == 8) {
        /* Window context menus of Settings and Network (0.1.0-beta.8):
         * restore Settings from the taskbar, then right-click its content. */
        lv_obj_t *sb = wins[WIN_SETTINGS].task_btn;
        if (sb) click_obj(sb);
        check(wm.w[WIN_SETTINGS].exists && !wm.w[WIN_SETTINGS].minimized && wm.active == WIN_SETTINGS,
              "taskbar click restores minimized Settings");
        right_click(300, 300);
        check(context_is_open && ctx_win_id == WIN_SETTINGS && ctx_n == 3,
              "right click on Settings opens 3 entries");
        click_obj(find_btn(ctx_menu, "Übernehmen"));
        check(!context_is_open && wm.w[WIN_SETTINGS].exists, "Uebernehmen entry closes the Settings menu");
        right_click(300, 300);
        click_obj(find_btn(ctx_menu, "Vorschau verwerfen"));
        check(!context_is_open && wm.w[WIN_SETTINGS].exists, "Vorschau verwerfen entry closes the Settings menu");
        right_click(300, 300);
        click_obj(find_btn(ctx_menu, "Schließen"));
        check(!context_is_open && !wm.w[WIN_SETTINGS].exists, "Schliessen entry closes Settings");
        if (!start_open) click_obj(start_btn);
        click_obj(search_ta);
        type_text("netzwerk");
        pump();
        check(start_open && start_result_rows[0] != NULL, "start search finds Network");
        if (start_result_rows[0]) click_obj(start_result_rows[0]);
        check(wm.w[WIN_NET].exists && wm.active == WIN_NET, "start search result opens Network");
        right_click(300, 300);
        check(context_is_open && ctx_win_id == WIN_NET && ctx_n == 2,
              "right click on Network opens 2 entries");
        click_obj(find_btn(ctx_menu, "Aktualisieren"));
        check(!context_is_open && wm.w[WIN_NET].exists, "Aktualisieren entry closes the Network menu");
        right_click(300, 300);
        click_obj(find_btn(ctx_menu, "Schließen"));
        check(!context_is_open && !wm.w[WIN_NET].exists, "Schliessen entry closes Network");
        dump_ppm("out/probe_mm8_network_ctx.ppm");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}

static lv_obj_t *find_label_contains(lv_obj_t *root, const char *needle) {
    if (!root) return NULL;
    if (lv_obj_check_type(root, &lv_label_class)) {
        const char *t = lv_label_get_text(root);
        if (t && strstr(t, needle)) return root;
    }
    uint32_t n = lv_obj_get_child_cnt(root);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *r = find_label_contains(lv_obj_get_child(root, i), needle);
        if (r) return r;
    }
    return NULL;
}

static int upd_wait_idle(int max_ms) {
    for (int i = 0; i < max_ms / 20; i++) {
        pump();
        if (upd_job == 0) return 1;
        usleep(20000);
    }
    pump();
    return upd_job == 0;
}

static void run6(void) {
    lv_obj_t *uc = wins[WIN_UPDATE].content;
    if (probe_step == 0) {
        /* Privacy default (0.1.0-beta.19): no automatic check without opt-in. */
        for (int i = 0; i < 80; i++) {
            pump();
            usleep(20000);
        }
        check(upd_last_check == 0 && upd_job == 0 && !wm.w[WIN_UPDATE].exists,
              "default auto check off makes no request and opens no window");
        check(toast_obj == NULL, "no update toast without consent");
        dump_ppm("out/probe_u1_default_off.ppm");
        probe_step++;
        next_at = now_s() + 0.16;
        return;
    } else if (probe_step == 1) {
        if (!start_open) click_obj(start_btn);
        click_obj(search_ta);
        type_text("updates");
        pump();
        check(start_open && start_result_rows[0] != NULL, "start search finds Updates");
        if (start_result_rows[0]) click_obj(start_result_rows[0]);
        check(wm.w[WIN_UPDATE].exists && wm.active == WIN_UPDATE, "start search result opens Updates");
        uc = wins[WIN_UPDATE].content;
        check(find_btn(uc, "Check now") != NULL && find_btn(uc, "Download and install") != NULL,
              "Updates window has Check now and Download and install");
        check(find_btn(uc, "Stable") != NULL && find_btn(uc, "Beta") != NULL, "Updates window has channel buttons");
        check(find_btn(uc, "Auto: Aus") != NULL, "auto check starts off (opt-in)");
        check(find_label_contains(uc, "ValeOS " VALEOS_VERSION) != NULL, "Updates window shows current version");
        dump_ppm("out/probe_u2_window.ppm");
    } else if (probe_step == 2) {
        click_obj(find_btn(uc, "Stable"));
        check(settings.update_channel == 0 && conf_has("update_channel=0"), "Stable channel click is saved");
        click_obj(find_btn(uc, "Check now"));
        check(upd_job == 1 || upd_last_check > 0, "Check now starts a manual check");
        upd_wait_idle(5000);
        check(upd_status == 1 && upd_has_newer && !strcmp(upd_latest.tag, "v0.1.1"),
              "Stable channel picks the newer stable release");
        check(!strcmp(upd_latest.asset_name, "valeos-0.1.1.iso"), "stable release asset is selected");
        uc = wins[WIN_UPDATE].content;
        check(find_label_contains(uc, "v0.1.1") != NULL, "window updates to the stable result");
        dump_ppm("out/probe_u3_stable.ppm");
    } else if (probe_step == 3) {
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Beta"));
        check(settings.update_channel == 1 && conf_has("update_channel=1"), "Beta channel click is saved");
        click_obj(find_btn(uc, "Check now"));
        upd_wait_idle(5000);
        check(upd_status == 1 && upd_has_newer && !strcmp(upd_latest.tag, "v0.2.0-beta.1"),
              "Beta channel includes pre-releases");
        check(file_has("/tmp/pf/update/state", "published=2026-12-30T10:00:00Z") &&
              file_has("/tmp/pf/update/state", "notes=Notes beta"),
              "version date and notes survive in the state file");
    } else if (probe_step == 4) {
        /* Failed check stays retryable: last successful check is not replaced. */
        const char *orig = getenv("VALEOS_UPDATE_FEED");
        char saved[300];
        snprintf(saved, sizeof(saved), "%s", orig ? orig : "");
        long long before = upd_last_check;
        setenv("VALEOS_UPDATE_FEED", "file:///tmp/pf/update/missing.json", 1);
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Check now"));
        upd_wait_idle(4000);
        check(upd_status == 2 && upd_error[0] && upd_last_check == before,
              "failed check reports an error and keeps the retry window");
        uc = wins[WIN_UPDATE].content;
        check(find_label_contains(uc, "fehlgeschlagen") != NULL, "window shows the check error");
        dump_ppm("out/probe_u4_error.ppm");
        setenv("VALEOS_UPDATE_FEED", saved, 1);
    } else if (probe_step == 5) {
        /* Privacy switch: default off; turning it on schedules an auto check. */
        uc = wins[WIN_UPDATE].content;
        check(find_btn(uc, "Auto: Aus") != NULL, "auto check is off before opt-in");
        click_obj(find_btn(uc, "Auto: Aus"));
        check(settings.update_check == 1 && conf_has("update_check=1"), "privacy switch turns auto check on");
        upd_last_check = 0;
        upd_has_newer = 0;
        memset(&upd_latest, 0, sizeof(upd_latest));
        upd_state_write();
        update_auto_reset();
        for (int i = 0; i < 200 && upd_last_check == 0; i++) { pump(); usleep(20000); }
        pump();
        check(upd_last_check > 0 && upd_has_newer && !strcmp(upd_latest.tag, "v0.2.0-beta.1"),
              "auto check finds the newer beta release only after opt-in");
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Auto: An"));
        check(settings.update_check == 0 && conf_has("update_check=0"), "auto check switch can be saved off again");
        upd_last_check = 0;
        upd_has_newer = 0;
        memset(&upd_latest, 0, sizeof(upd_latest));
        upd_state_write();
        update_auto_reset();
        for (int i = 0; i < 90; i++) { pump(); usleep(20000); }
        check(upd_last_check == 0 && upd_job == 0, "with auto off no automatic request is made");
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Check now"));
        upd_wait_idle(5000);
        check(upd_has_newer && !strcmp(upd_latest.tag, "v0.2.0-beta.1"),
              "Check now still works with auto check off");
    } else if (probe_step == 6) {
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Download and install"));
        check(upd_confirm == 1, "Download and install opens the confirmation");
        check(find_label_contains(uc, "v0.2.0-beta.1") != NULL &&
              find_label_contains(uc, "installieren?") != NULL,
              "confirmation names version and size");
        check(upd_job == 0, "confirmation does not start a download");
        dump_ppm("out/probe_u5_confirm.ppm");
        click_obj(find_btn(uc, "Abbrechen"));
        check(upd_confirm == 0 && upd_job == 0 && !upd_staged_tag[0],
              "Abbrechen cancels the confirmation");
    } else if (probe_step == 7) {
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Download and install"));
        click_obj(find_btn(uc, "Installieren"));
        check(upd_job == 2 || upd_job == 3, "Installieren starts the download");
        for (int i = 0; i < 100 && upd_job != 3; i++) { pump(); usleep(20000); }
        for (int i = 0; i < 100 && upd_progress == 0; i++) { pump(); usleep(20000); }
        pump();
        check(upd_job == 3 && upd_progress > 0, "download reports progress");
        dump_ppm("out/probe_u6_progress.ppm");
        /* A toast from an earlier step can cover the bottom-right cancel button. */
        toast_close();
        pump();
        uc = wins[WIN_UPDATE].content;
        lv_obj_t *cb = find_btn(uc, "Abbrechen");
        if (cb) click_obj(cb);
        usleep(60000); pump();
        check(upd_job == 0 && upd_status == 2 && strstr(upd_error, "abgebrochen") != NULL,
              "Abbrechen stops the running download");
        check(!file_exists("/tmp/pf/update/data/v0.2.0-beta.1/valeos-0.2.0-beta.1-update.tar.gz"),
              "cancel leaves no staged file behind");
        check(!upd_staged_tag[0], "cancel does not stage anything");
        dump_ppm("out/probe_u7_cancel.ppm");
    } else if (probe_step == 8) {
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Check now"));
        upd_wait_idle(5000);
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Download and install"));
        click_obj(find_btn(uc, "Installieren"));
        upd_wait_idle(15000);
        usleep(60000); pump();
        check(upd_job == 0 && !strcmp(upd_staged_tag, "v0.2.0-beta.1"),
              "download finishes and stages the release");
        check(upd_verified == 1 && upd_expected_sha[0] && !strcmp(upd_staged_sha, upd_expected_sha),
              "SHA-256 from the release asset is checked");
        check(file_exists(upd_staged_path), "staged update file exists");
        char hx[65] = "";
        check(ui_sha256_file(upd_staged_path, hx) == 0 && !strcmp(hx, upd_staged_sha),
              "staged file hash matches the verified hash");
        check(file_has("/tmp/pf/update/data/stage.conf", "version=v0.2.0-beta.1") &&
              file_has("/tmp/pf/update/data/stage.conf", "running=" VALEOS_VERSION) &&
              file_has("/tmp/pf/update/data/stage.conf", "verified=1"),
              "stage.conf records version, running fallback and verification");
        uc = wins[WIN_UPDATE].content;
        check(find_btn(uc, "Jetzt neu starten") != NULL, "staged update offers a restart");
        dump_ppm("out/probe_u8_staged.ppm");
    } else if (probe_step == 9) {
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Jetzt neu starten"));
        check(upd_restart_confirm == 1, "restart asks for confirmation");
        dump_ppm("out/probe_u9_restart.ppm");
        click_obj(find_btn(uc, "Neu starten"));
        check(upd_reboot_requested == 1 && !upd_restart_confirm,
              "restart confirmation records the request (no real reboot in the harness)");
    } else if (probe_step == 10) {
        /* Checksum mismatch: download is discarded, staged update untouched. */
        const char *orig = getenv("VALEOS_UPDATE_FEED");
        char saved[300];
        snprintf(saved, sizeof(saved), "%s", orig ? orig : "");
        char badurl[340];
        snprintf(badurl, sizeof(badurl), "%s", saved);
        char *rf = strstr(badurl, "/releases.json");
        if (rf) snprintf(rf, sizeof(badurl) - (size_t)(rf - badurl), "/bad.json");
        setenv("VALEOS_UPDATE_FEED", badurl, 1);
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Check now"));
        upd_wait_idle(5000);
        check(upd_has_newer && !strcmp(upd_latest.tag, "v0.2.0-beta.2"),
              "bad-checksum feed offers a newer release");
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Download and install"));
        click_obj(find_btn(uc, "Installieren"));
        upd_wait_idle(12000);
        usleep(60000); pump();
        check(upd_job == 0 && upd_status == 2 && strstr(upd_error, "Pruefsumme") != NULL,
              "checksum mismatch is rejected");
        check(!strcmp(upd_staged_tag, "v0.2.0-beta.1") &&
              !file_exists("/tmp/pf/update/data/v0.2.0-beta.2/valeos-0.2.0-beta.2-update.tar.gz"),
              "rejected download is removed and old staged release stays");
        uc = wins[WIN_UPDATE].content;
        check(find_label_contains(uc, "Pruefsumme") != NULL, "window shows the checksum error");
        dump_ppm("out/probe_u10_checksum_fail.ppm");
        setenv("VALEOS_UPDATE_FEED", saved, 1);
    } else if (probe_step == 11) {
        /* Updates reachable from Settings. */
        open_app(APP_SETTINGS);
        pump();
        wait_ms(40);
        pump();
        lv_obj_t *sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(find_btn(sc, "Updates") != NULL, "Settings has an Updates button");
        click_obj(find_btn(sc, "Updates"));
        check(wm.w[WIN_UPDATE].exists && wm.active == WIN_UPDATE, "Settings Updates button opens Updates");
    } else if (probe_step == 12) {
        /* Installer privacy page: all four switches, saved in settings.conf. */
        if (!wm.w[WIN_INSTALL].exists) create_window(WIN_INSTALL);
        install_page = IPAGE_PRIVACY;
        focus_window(WIN_INSTALL);
        render_window(WIN_INSTALL);
        pump();
        lv_obj_t *ic = wins[WIN_INSTALL].content;
        lv_obj_update_layout(ic);
        check(find_btn(ic, "Update-Pruefung: Aus") != NULL &&
              find_btn(ic, "Telemetrie/Absturz: Aus") != NULL &&
              find_btn(ic, "Netzwerk-/Zeitdienste: Aus") != NULL &&
              find_btn(ic, "App-Store: Aus") != NULL,
              "privacy page lists all four contacts, all off by default");
        dump_ppm("out/probe_u11_privacy.ppm");
        click_obj(find_btn(ic, "Update-Pruefung: Aus"));
        pump(); lv_obj_update_layout(ic);
        check(settings.update_check == 1 && conf_has("update_check=1"), "privacy page turns update check on");
        click_obj(find_btn(ic, "Telemetrie/Absturz: Aus"));
        pump(); lv_obj_update_layout(ic);
        check(settings.telemetry == 1 && conf_has("telemetry=1"), "privacy page turns telemetry on");
        click_obj(find_btn(ic, "Netzwerk-/Zeitdienste: Aus"));
        pump(); lv_obj_update_layout(ic);
        check(settings.net_services == 1 && conf_has("net_services=1"), "privacy page turns network/time services on");
        click_obj(find_btn(ic, "App-Store: Aus"));
        pump(); lv_obj_update_layout(ic);
        check(settings.store_online == 1 && conf_has("store_online=1"), "privacy page turns App-Store on");
        dump_ppm("out/probe_u12_privacy_changed.ppm");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}


static char b7_dir[300], b7_grub[340], b7_asset1[360], b7_asset2[360], b7_bad[360];
static char b7_sha1[65], b7_sha2[65];

static void run7_setup(void) {
    if (b7_sha1[0]) return;
    system("rm -rf /tmp/pf/boot && mkdir -p /tmp/pf/boot/data");
    snprintf(b7_dir, sizeof(b7_dir), "%s", getenv("VALEOS_BOOT_DIR") ? getenv("VALEOS_BOOT_DIR") : "/tmp/pf/boot/boot");
    snprintf(b7_grub, sizeof(b7_grub), "%s", getenv("VALEOS_BOOT_GRUB") ? getenv("VALEOS_BOOT_GRUB") : "/tmp/pf/boot/grub-valeos.cfg");
    snprintf(b7_asset1, sizeof(b7_asset1), "/tmp/pf/boot/valeos-0.2.0-beta.1-rootfs.squashfs");
    snprintf(b7_asset2, sizeof(b7_asset2), "/tmp/pf/boot/valeos-0.2.0-beta.2-rootfs.squashfs");
    snprintf(b7_bad, sizeof(b7_bad), "/tmp/pf/boot/valeos-0.2.0-beta.3.iso");
    FILE *f = fopen(b7_asset1, "wb"); if (f) { fputs("dummy rootfs beta 1", f); fclose(f); }
    f = fopen(b7_asset2, "wb"); if (f) { fputs("dummy rootfs beta 2", f); fclose(f); }
