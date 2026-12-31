/* Mode 11 (0.1.0-beta.19): start menu arrangement, settings search, password
 * removal without login, taskbar symbols/auto-hide, start search over files. */
static void run11(void) {
    lv_obj_t *sc = wins[WIN_SETTINGS].content;
    if (probe_step == 0) {
        if (!start_open) click_obj(start_btn);
        check(start_open && start_custom == 0, "start menu opens in default layout");
        check(!lv_obj_has_flag(start_tiles[APP_INSTALL], LV_OBJ_FLAG_HIDDEN), "install tile visible by default");
        click_obj(find_btn(start_menu, "Anpassen"));
        check(start_edit_mode == 1 && !lv_obj_has_flag(start_edit_scroll, LV_OBJ_FLAG_HIDDEN) &&
              lv_obj_has_flag(start_scroll, LV_OBJ_FLAG_HIDDEN), "Anpassen opens the edit list");
        dump_ppm("out/probe_w1_start_edit.ppm");
    } else if (probe_step == 1) {
        click_obj(find_btn_n(start_edit_scroll, "Runter", 0));
        check(start_order[0] == APP_DISKS && start_order[1] == APP_INSTALL,
              "Runter moves Installieren below Laufwerke");
        check(file_has("/tmp/pf/start.conf", "order=disks,install,system,settings,net,files,store,notes,help,update,lock"),
              "new order is saved to start.conf");
        lv_obj_t *edit = start_edit_scroll;
        click_obj(find_btn_n(edit, "Ausblenden", 0));
        check(start_show[APP_DISKS] == 0 && file_has("/tmp/pf/start.conf", "hidden=disks"),
              "Ausblenden hides the first app and saves it");
        dump_ppm("out/probe_w2_start_hidden.ppm");
    } else if (probe_step == 2) {
        click_obj(find_btn(start_menu, "Fertig"));
        check(start_edit_mode == 0 && start_custom == 1, "Fertig leaves edit mode with custom layout");
        check(lv_obj_has_flag(start_tiles[APP_DISKS], LV_OBJ_FLAG_HIDDEN),
              "hidden app tile is not shown in the custom layout");
        check(!lv_obj_has_flag(start_tiles[APP_INSTALL], LV_OBJ_FLAG_HIDDEN),
              "pinned app tile stays visible in the custom layout");
        check(start_group_lbl[0] && !strcmp(lv_label_get_text(start_group_lbl[0]), "Angeheftet"),
              "custom layout uses the flat Pinned group");
        dump_ppm("out/probe_w3_start_custom.ppm");
    } else if (probe_step == 3) {
        click_obj(find_btn(start_menu, "Anpassen"));
        click_obj(find_btn(start_edit_scroll, "Standard"));
        check(start_custom == 0 && !file_exists("/tmp/pf/start.conf"),
              "Standard restores the default layout and removes start.conf");
        click_obj(find_btn(start_menu, "Fertig"));
        check(!lv_obj_has_flag(start_tiles[APP_DISKS], LV_OBJ_FLAG_HIDDEN) &&
              start_group_lbl[0] && !strcmp(lv_label_get_text(start_group_lbl[0]), "System & Geräte"),
              "default groups and all tiles are back");
        if (start_open) click_obj(start_btn);
        open_app(APP_SETTINGS);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        dump_ppm("out/probe_w4_settings_open.ppm");
    } else if (probe_step == 4) {
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(set_search_ta);
        type_text("taskleiste");
        pump();
        check(!strcmp(settings_search, "taskleiste"), "typing in the settings search stores the query");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(find_btn(sc, "Taskleiste") != NULL, "settings search finds Taskleiste");
        dump_ppm("out/probe_w5_settings_search.ppm");
        click_obj(find_btn(sc, "Taskleiste"));
        pump();
        check(settings_tab == ST_QUICK && !settings_search[0], "settings search result opens Ton & Leiste");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(find_btn(sc, "Start: An") != NULL && find_btn(sc, "Status: An") != NULL &&
              find_btn(sc, "Glocke: An") != NULL && find_btn(sc, "Uhr: An") != NULL &&
              find_btn(sc, "Auto-Ausblenden: Aus") != NULL,
              "taskbar symbols and auto-hide are plain switches on the page");
        click_obj(set_search_ta);
        type_text("passwort");
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(find_btn(sc, "Konto & Passwort") != NULL, "settings search finds account/password");
        click_obj(find_btn(sc, "Konto & Passwort"));
        pump();
        check(settings_tab == ST_ACCOUNT && !settings_search[0], "search opens Konto tab");
    } else if (probe_step == 5) {
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(set_search_ta);
        type_text("xyz");
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(find_label_contains(sc, "Keine Einstellung gefunden.") != NULL,
              "empty settings search says so clearly");
        click_obj(find_btn(sc, "Darstellung"));
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(settings_tab == ST_LOOK && !settings_search[0], "tab click clears the settings search");
        /* Password removal (no login forced). */
        FILE *lf = fopen("/tmp/pf/login.conf", "w");
        if (lf) { fputs("dummy-record\n", lf); fclose(lf); }
        check(file_exists("/tmp/pf/login.conf"), "test password file exists");
        click_obj(find_btn(sc, "Konto"));
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(find_btn(sc, "Passwort entfernen (ohne Login)") != NULL,
              "account tab offers password removal without login");
        click_obj(find_btn(sc, "Passwort entfernen (ohne Login)"));
        pump();
        check(!file_exists("/tmp/pf/login.conf"), "password file is removed");
        check(set_pw_msg && strstr(lv_label_get_text(set_pw_msg), "ohne Login") != NULL,
              "account message confirms no login");
        lock_show();
        check(lock_is_active(), "lock overlay opens");
        lock_submit();
        check(!lock_is_active(), "without a password record, Anmelden unlocks without login");
    } else if (probe_step == 6) {
        /* Taskbar symbols and auto-hide via the quick page switches. */
        open_app(APP_SETTINGS);
        pump();
        settings_tab = ST_QUICK;
        render_window(WIN_SETTINGS);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn(sc, "Uhr: An"));
        pump();
        check(settings.taskbar_show_clock == 0 && task_clock_btn &&
              lv_obj_has_flag(task_clock_btn, LV_OBJ_FLAG_HIDDEN), "Uhr: An hides the taskbar clock");
        check(conf_has("taskbar_show_clock=0"), "clock switch is saved");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn(sc, "Uhr: Aus"));
        pump();
        check(settings.taskbar_show_clock == 1 && !lv_obj_has_flag(task_clock_btn, LV_OBJ_FLAG_HIDDEN),
              "Uhr: Aus shows the clock again");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn(sc, "Start: An"));
        pump();
        check(settings.taskbar_show_start == 0 && start_btn && lv_obj_has_flag(start_btn, LV_OBJ_FLAG_HIDDEN),
              "Start: An hides the start button");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn(sc, "Start: Aus"));
        pump();
        check(settings.taskbar_show_start == 1 && !lv_obj_has_flag(start_btn, LV_OBJ_FLAG_HIDDEN),
              "Start: Aus shows the start button again");
    } else if (probe_step == 7) {
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn(sc, "Glocke: An"));
        pump();
        check(settings.taskbar_show_bell == 0 && task_bell_btn &&
              lv_obj_has_flag(task_bell_btn, LV_OBJ_FLAG_HIDDEN), "Glocke: An hides the bell");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn(sc, "Glocke: Aus"));
        pump();
        check(settings.taskbar_show_bell == 1 && !lv_obj_has_flag(task_bell_btn, LV_OBJ_FLAG_HIDDEN),
              "Glocke: Aus shows the bell again");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn(sc, "Status: An"));
        pump();
        check(settings.taskbar_show_status == 0 && task_status_lbl &&
              lv_obj_has_flag(task_status_lbl, LV_OBJ_FLAG_HIDDEN), "Status: An hides the status text");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn(sc, "Status: Aus"));
        pump();
        check(settings.taskbar_show_status == 1 && !lv_obj_has_flag(task_status_lbl, LV_OBJ_FLAG_HIDDEN),
              "Status: Aus shows the status text again");
    } else if (probe_step == 8) {
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn(sc, "Auto-Ausblenden: Aus"));
        pump();
        check(settings.taskbar_autohide == 1 && taskbar && lv_obj_has_flag(taskbar, LV_OBJ_FLAG_HIDDEN),
              "Auto-Ausblenden hides the taskbar");
        check(task_reveal && !lv_obj_has_flag(task_reveal, LV_OBJ_FLAG_HIDDEN),
              "auto-hide shows the reveal edge");
        dump_ppm("out/probe_w6_taskbar_hidden.ppm");
        click_obj(task_reveal);
        pump();
        check(!lv_obj_has_flag(taskbar, LV_OBJ_FLAG_HIDDEN) && lv_obj_has_flag(task_reveal, LV_OBJ_FLAG_HIDDEN),
              "reveal edge brings the taskbar back");
        task_reveal_until_ms = 0;
        clock_update_cb(NULL);
        pump();
        check(lv_obj_has_flag(taskbar, LV_OBJ_FLAG_HIDDEN) &&
              !lv_obj_has_flag(task_reveal, LV_OBJ_FLAG_HIDDEN),
              "taskbar hides again after the reveal time");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn(sc, "Auto-Ausblenden: An"));
        pump();
        check(settings.taskbar_autohide == 0 && !lv_obj_has_flag(taskbar, LV_OBJ_FLAG_HIDDEN) &&
              lv_obj_has_flag(task_reveal, LV_OBJ_FLAG_HIDDEN),
              "Auto-Ausblenden: Aus shows the taskbar again");
    } else if (probe_step == 9) {
        /* Start search over files: Rezept.txt in /tmp/pf/files/Ordner. */
        if (!start_open) click_obj(start_btn);
        click_obj(search_ta);
        type_text("rezept");
        pump();
        check(start_open && start_file_n >= 1, "start search scans home files for rezept");
        check(find_btn(start_results, "Rezept.txt") != NULL, "start search lists Rezept.txt");
        dump_ppm("out/probe_w7_start_file_search.ppm");
        lv_obj_t *row = find_btn(start_results, "Rezept.txt");
        if (row) click_obj(row);
        pump();
        check((wm.w[WIN_FILES].exists || wm.w[WIN_FILES2].exists) &&
              (wm.active == WIN_FILES || wm.active == WIN_FILES2),
              "file result opens the Files window");
        check(fl_view != 0 && strstr(fl_view_name, "Rezept.txt") != NULL,
              "file result opens Rezept.txt in the viewer");
        dump_ppm("out/probe_w8_file_viewer.ppm");
    } else if (probe_step == 10) {
        /* Installer confirmation accepts an empty password (= no login). */
        open_app(APP_INSTALL);
        pump();
        install_page = IPAGE_CONFIRM;
        g_plan_msg[0] = 0;
        render_window(WIN_INSTALL);
        pump();
        check(confirm_text && confirm_pw && confirm_btn, "installer confirm page has token and password fields");
        lv_textarea_set_text(confirm_text, "LOESCHEN");
        lv_textarea_set_text(confirm_pw, "");
        confirm_state_from_text();
        check(!lv_obj_has_state(confirm_btn, LV_STATE_DISABLED),
              "empty password leaves LOESCHEN & INSTALLIEREN enabled (no login forced)");
        lv_textarea_set_text(confirm_pw, "ab");
        confirm_state_from_text();
        check(lv_obj_has_state(confirm_btn, LV_STATE_DISABLED),
              "too short password still disables install");
        dump_ppm("out/probe_w9_installer_optional_pw.ppm");
    } else if (probe_step == 11) {
        /* Point 16 (0.1.0-beta.20): remove and restore a bundled shell app. */
        if (!start_open) click_obj(start_btn);
        pump();
        click_obj(find_btn(start_menu, "Anpassen"));
        pump();
        lv_obj_t *edit = start_edit_scroll;
        lv_obj_update_layout(edit);
        click_obj(find_btn_n(edit, "Entfernen", 0));
        pump();
        check(start_removed[APP_INSTALL] == 1 && start_app_removed(APP_INSTALL),
              "Entfernen removes the first bundled app");
        check(file_has("/tmp/pf/start.conf", "removed=install"), "removed app is saved to start.conf");
        click_obj(find_btn(start_menu, "Fertig"));
        pump();
        check(lv_obj_has_flag(start_tiles[APP_INSTALL], LV_OBJ_FLAG_HIDDEN),
              "removed app tile is not shown");
        click_obj(search_ta);
        type_text("installieren");
        pump();
        check(find_btn(start_results, "Installieren") == NULL,
              "removed app does not show up in start search");
        lv_textarea_set_text(search_ta, "");
        start_layout_tiles();
        if (!start_open) click_obj(start_btn);
        pump();
        click_obj(find_btn(start_menu, "Anpassen"));
        pump();
        lv_obj_update_layout(start_edit_scroll);
        check(find_btn(start_edit_scroll, "Wiederherstellen") != NULL,
              "removed app offers Wiederherstellen");
        click_obj(find_btn(start_edit_scroll, "Wiederherstellen"));
        pump();
        check(start_removed[APP_INSTALL] == 0 && !start_app_removed(APP_INSTALL),
              "Wiederherstellen brings the bundled app back");
        click_obj(find_btn(start_menu, "Fertig"));
        pump();
        check(!lv_obj_has_flag(start_tiles[APP_INSTALL], LV_OBJ_FLAG_HIDDEN),
              "restored app tile is visible again");
        dump_ppm("out/probe_w10_restore_app.ppm");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}
