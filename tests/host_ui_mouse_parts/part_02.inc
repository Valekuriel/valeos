        UiRect r = wm.w[WIN_NOTES].cur;
        mouse_double_click(r.x + r.w / 2, r.y + TITLE_H / 2);
        check(wm.w[WIN_NOTES].maximized == 1, "double click titlebar maximizes Notes");
        dump_ppm("out/probe_m22_maximized.ppm");
    } else if (probe_step == 25) {
        mouse_double_click(W / 2, WORK_TOP + TITLE_H / 2);
        check(wm.w[WIN_NOTES].maximized == 0, "double click again restores Notes");
        UiRect r = wm.w[WIN_NOTES].cur;
        fprintf(stderr, "probe: notes rect restored %d,%d,%d,%d\n", r.x, r.y, r.w, r.h);
        snprintf(saved_notes_conf, sizeof(saved_notes_conf), "win_notes=%d,%d,%d,%d,0", r.x, r.y, r.w, r.h);
        const char *sp = settings_write_path();
        check(sp && settings_has(sp, saved_notes_conf), "restored win_notes written");
        dump_ppm("out/probe_m23_restored.ppm");
        settings_lines();
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}

static void run2(void) {
    if (probe_step == 0) {
        check(settings_read_path() && strstr(settings_read_path(), "valeos-settings.conf") != NULL,
              "restart reads saved settings file");
        open_app(APP_NOTES);
        open_app(APP_SYSTEM);
        UiRect n = wm.w[WIN_NOTES].cur, sy = wm.w[WIN_SYSTEM].cur;
        fprintf(stderr, "probe: restored notes %d,%d,%d,%d system %d,%d,%d,%d\n",
                n.x, n.y, n.w, n.h, sy.x, sy.y, sy.w, sy.h);
        check(n.x == 144 && n.y == 110 && n.w == 892 && n.h == 502,
              "Notes geometry restored after restart");
        check(sy.x == 534 && sy.y == 370 && sy.w == 722 && sy.h == 382,
              "System geometry restored after restart");
        dump_ppm("out/probe_m24_restart.ppm");
        probe_step = 1;
        next_at = now_s() + 0.3;
        return;
    }
    finish();
}

static void run3(void) {
    lv_obj_t *c = wins[WIN_FILES].content;
    if (probe_step == 0) {
        ev_init();
        open_app(APP_FILES);
        fl_use_ctx(0);
        check(wm.w[WIN_FILES].exists && wm.active == WIN_FILES, "click/start opens Files window");
        check(!strcmp(files_home(), "/tmp/pf/files") && !strcmp(fl_path, files_home()),
              "Files uses harness fixture folder");
        check(fl_count >= 32, "Files lists fixture entries");
        dump_ppm("out/probe_f1_list.ppm");
    } else if (probe_step == 1) {
        fl_use_ctx(0);
        int i3 = fl_idx_of("f03.txt"), i5 = fl_idx_of("f05.txt"), i6 = fl_idx_of("f06.txt"), i8 = fl_idx_of("f08.txt");
        click_obj(find_btn(fl_list, "f05.txt"));
        check(ui_sel_count(&fl_sel) == 1 && ui_sel_has(&fl_sel, i5), "single click selects a row");
        ctrl_down = 1;
        click_obj(find_btn(fl_list, "f06.txt"));
        ctrl_down = 0;
        check(ui_sel_count(&fl_sel) == 2 && ui_sel_has(&fl_sel, i5) && ui_sel_has(&fl_sel, i6),
              "Ctrl+click adds a row to the selection");
        shift_down = 1;
        click_obj(find_btn(fl_list, "f08.txt"));
        shift_down = 0;
        check(ui_sel_count(&fl_sel) >= 3 && ui_sel_has(&fl_sel, i8), "Shift+click extends the selection");
        click_obj(find_btn(fl_list, "f03.txt"));
        check(ui_sel_count(&fl_sel) == 1 && ui_sel_has(&fl_sel, i3), "plain click selects one row again");
        dump_ppm("out/probe_f2_selected.ppm");
    } else if (probe_step == 2) {
        fl_use_ctx(0);
        lv_obj_t *row = find_btn(fl_list, "Ordner");
        if (!row) { check(0, "Ordner row"); }
        else {
            lv_area_t a;
            lv_obj_get_coords(row, &a);
            mouse_double_click((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
            wait_ms(100); pump();
        }
        fl_use_ctx(0);
        check(!strcmp(ui_path_base(fl_path), "Ordner") && fl_count == 1 &&
              !strcmp(fl_entries[0].name, "Rezept.txt"), "double click opens the folder");
        dump_ppm("out/probe_f3_folder.ppm");
    } else if (probe_step == 3) {
        fl_use_ctx(0);
        click_obj(find_btn(fl_list, "Rezept.txt"));
        lv_obj_t *row = find_btn(fl_list, "Rezept.txt");
        if (!row) { check(0, "Rezept.txt row"); }
        else {
            lv_area_t a;
            lv_obj_get_coords(row, &a);
            mouse_double_click((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
            wait_ms(100); pump();
        }
        fl_use_ctx(0);
        check(fl_view != 0, "double click opens the text viewer");
        dump_ppm("out/probe_f4_textview.ppm");
    } else if (probe_step == 4) {
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Zurück"));
        fl_use_ctx(0);
        check(fl_view == 0, "viewer Zurueck click returns to the list");
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Zurück"));
        fl_use_ctx(0);
        check(!strcmp(fl_path, files_home()), "toolbar Zurueck goes back to home");
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Vor"));
        fl_use_ctx(0);
        check(!strcmp(ui_path_base(fl_path), "Ordner"), "toolbar Vor goes forward to Ordner");
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Start"));
        fl_use_ctx(0);
        check(!strcmp(fl_path, files_home()), "toolbar Start goes home");
        dump_ppm("out/probe_f5_toolbar.ppm");
    } else if (probe_step == 5) {
        fl_use_ctx(0);
        c = wins[WIN_FILES].content;
        /* Click the path bar, then let Enter open the path from the field. */
        click_obj(fl_ta_path);
        check(kb_focus == fl_ta_path && lv_obj_has_state(fl_ta_path, LV_STATE_FOCUSED),
              "click on path field focuses it with amber frame");
        lv_textarea_set_text(fl_ta_path, "/tmp/pf/files/Ordner");
        key_tap(KEY_ENTER, 0);
        fl_use_ctx(0);
        check(!strcmp(fl_path, "/tmp/pf/files/Ordner"), "Enter in clicked path field navigates");
        /* Breadcrumb click back to /tmp/pf. */
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "pf"));
        fl_use_ctx(0);
        check(!strcmp(fl_path, "/tmp/pf"), "crumb click jumps to /tmp/pf");
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Start"));
        fl_use_ctx(0);
        check(!strcmp(fl_path, files_home()), "Start returns to fixture home");
        dump_ppm("out/probe_f6_pathbar.ppm");
    } else if (probe_step == 6) {
        fl_use_ctx(0);
        lv_area_t a;
        lv_obj_get_coords(fl_list, &a);
        mouse_move((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
        int y0 = (int)lv_obj_get_scroll_y(fl_list);
        wheel_turn(-1);
        int y1 = (int)lv_obj_get_scroll_y(fl_list);
        check(y1 > y0, "mouse wheel down scrolls the file list down");
        dump_ppm("out/probe_f7_scrolled.ppm");
        wheel_turn(1);
        int y2 = (int)lv_obj_get_scroll_y(fl_list);
        check(y2 < y1, "mouse wheel up scrolls back up");
    } else if (probe_step == 7) {
        fl_use_ctx(0);
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Neuer Ordner"));
        check(fl_dialog_mode == 1 && fl_dialog != NULL, "Neuer Ordner button opens the dialog");
        check(kb_focus == fl_input_ta && lv_obj_has_state(fl_input_ta, LV_STATE_FOCUSED),
              "new folder dialog focuses the name field");
        type_text("Klickordner");
        click_obj(find_btn(fl_dialog, "Anlegen"));
        fl_use_ctx(0);
        check(fl_dialog_mode == 0 && fl_idx_of("Klickordner") >= 0 &&
              file_exists("/tmp/pf/files/Klickordner"), "Anlegen click creates the folder");
        dump_ppm("out/probe_f8_new_folder.ppm");
    } else if (probe_step == 8) {
        fl_use_ctx(0);
        click_obj(find_btn(fl_list, "Klickordner"));
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Löschen"));
        check(fl_dialog_mode == 3 && fl_dialog != NULL, "Loeschen button opens the confirmation");
        lv_area_t ca;
        lv_obj_get_coords(c, &ca);
        mouse_click(ca.x1 + 20, ca.y1 + 20);
        check(fl_dialog_mode == 3 && file_exists("/tmp/pf/files/Klickordner"),
              "click beside the dialog does not trigger anything");
        key_tap(KEY_ESC, 0);
        check(fl_dialog_mode == 0 && file_exists("/tmp/pf/files/Klickordner"),
              "Esc closes the confirmation without deleting");
        dump_ppm("out/probe_f9_dialog_cancel.ppm");
    } else if (probe_step == 9) {
        /* The row is still selected after Esc. Clicking it again right away
         * would count as a double click and open the folder. */
        fl_use_ctx(0);
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Löschen"));
        check(fl_dialog_mode == 3, "confirmation open again");
        dump_ppm("out/probe_f10_dialog_confirm.ppm");
        click_obj(find_btn(fl_dialog, "Ja, löschen"));
        fl_use_ctx(0);
        check(fl_dialog_mode == 0 && !file_exists("/tmp/pf/files/Klickordner"),
              "Ja, loeschen click moves the folder to trash");
    } else if (probe_step == 10) {
        fl_use_ctx(0);
        lv_obj_t *row = find_btn(fl_list, "f07.txt");
        if (!row) { check(0, "f07 row"); }
        else {
            lv_area_t a;
            lv_obj_get_coords(row, &a);
            right_click((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
        }
        check(context_is_open && ctx_win_id == WIN_FILES && ctx_menu != NULL,
              "right click on a file row opens the file context menu");
        if (ctx_menu) {
            check(ctx_menu_at(pointer_x, pointer_y, ctx_n), "file context menu opens at expected place");
            click_obj(find_btn(ctx_menu, "Kopieren"));
        }
        fl_use_ctx(0);
        check(!context_is_open && fl_clip_n == 1, "Kopieren entry copies the selected file");
        dump_ppm("out/probe_f11_context.ppm");
    } else if (probe_step == 11) {
        fl_use_ctx(0);
        click_obj(find_btn(wins[WIN_FILES].content, "Papierkorb"));
        fl_use_ctx(0);
        check(fl_idx_of("Klickordner") >= 0, "Papierkorb button shows the trashed folder");
        dump_ppm("out/probe_f12_trash.ppm");
        click_obj(find_btn(wins[WIN_FILES].content, "Papierkorb leeren"));
        check(fl_dialog_mode == 4 && fl_dialog != NULL, "Papierkorb leeren opens the confirmation");
        if (fl_dialog) click_obj(find_btn(fl_dialog, "Abbrechen"));
        fl_use_ctx(0);
        check(fl_dialog_mode == 0 && fl_idx_of("Klickordner") >= 0, "Abbrechen keeps the trash entry");
        click_obj(find_btn(wins[WIN_FILES].content, "Papierkorb leeren"));
        check(fl_dialog_mode == 4 && fl_dialog != NULL, "trash confirmation open again");
        dump_ppm("out/probe_f13_trash_confirm.ppm");
        if (fl_dialog) click_obj(find_btn(fl_dialog, "Ja, leeren"));
        fl_use_ctx(0);
        check(fl_dialog_mode == 0 && fl_count == 0, "Ja, leeren click empties the trash");
        dump_ppm("out/probe_f14_trash_empty.ppm");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}

static lv_obj_t *find_label_contains(lv_obj_t *root, const char *needle);

static void probe_net_wait(void) {
    for (int i = 0; i < 150 && (net_job != NET_JOB_NONE || net_pid > 0); i++) {
        pump();
        usleep(20000);
    }
    pump();
    pump();
    if (wins[WIN_SETTINGS].content) lv_obj_update_layout(wins[WIN_SETTINGS].content);
}

static void run4(void) {
    lv_obj_t *c = wins[WIN_SETTINGS].content;
    if (probe_step == 0) {
        open_app(APP_SETTINGS);
        check(wm.w[WIN_SETTINGS].exists && wm.active == WIN_SETTINGS, "Settings window opens");
        check(settings_tab == 0, "Settings starts on Look tab");
        dump_ppm("out/probe_s1_look.ppm");
    } else if (probe_step == 1) {
        static const char *const tabs[9] = { "Darstellung", "Uhr & Datum", "Ton", "Bildschirm", "Konto", "Standard", "Ton & Leiste", "Netzwerk", "Store" };
        for (int i = 0; i < 9; i++) {
            if (i == 8) break; /* Store tab is driven by mode 10. */
            sclick(tabs[i], 0);
            check(settings_tab == i, tabs[i]);
        }
        probe_net_wait();
        sclick("Darstellung", 0);
        check(settings_tab == 0, "back on Look tab");
        dump_ppm("out/probe_s2_tabs.ppm");
    } else if (probe_step == 2) {
        sclick("Hell", 0);
        check(settings.theme == 1 && settings_dirty == 1, "Hell preview changes theme");
        sclick("Streifen", 0);
        check(settings.pattern == 1, "Streifen preview changes background");
        sclick("An", 0);
        check(settings.anim == 1, "ambient An changes anim");
        sclick("Oben", 0);
        check(settings.taskbar_top == 1, "taskbar Oben changes position");
        sclick("Groß", 0);
        check(settings.taskbar_size == 2, "taskbar Gross changes size");
        c = wins[WIN_SETTINGS].content;
        lv_area_t a;
        lv_obj_get_coords(c, &a);
        mouse_click(a.x1 + 24 + 44 + 18, a.y1 + 356 + 18);
        check(settings.accent == accent_palette[1], "accent swatch click selects palette colour 2");
        sclick("+", 0);
        check(settings.accent != accent_palette[1], "custom accent + button changes colour");
        unsigned acc = settings.accent;
        char line[64];
        dump_ppm("out/probe_s3_look_preview.ppm");
        sclick("Übernehmen", 0);
        check(saved_settings.theme == 1 && saved_settings.pattern == 1 && saved_settings.anim == 1 &&
              saved_settings.taskbar_top == 1 && saved_settings.taskbar_size == 2 && settings_dirty == 0,
              "Uebernehmen saves the preview values");
        check(conf_has("theme=1") && conf_has("pattern=1") && conf_has("anim=1") &&
              conf_has("taskbar_top=1") && conf_has("taskbar_size=2"), "settings file has Look values");
        snprintf(line, sizeof(line), "accent=%06x", acc);
        check(conf_has(line), "settings file has custom accent");
        dump_ppm("out/probe_s4_look_applied.ppm");
    } else if (probe_step == 3) {
        /* Preview a later change and discard it with Zurueck. */
        sclick("Dunkel", 0);
        check(settings.theme == 0 && settings_dirty == 1, "Dunkel is only a preview now");
        sclick("Zurück", 0);
        check(settings.theme == 1 && settings_dirty == 0 && saved_settings.theme == 1,
              "Zurueck discards the preview");
        check(conf_has("theme=1"), "Zurueck leaves the saved file alone");
        dump_ppm("out/probe_s5_back.ppm");
    } else if (probe_step == 4) {
        sclick("Uhr & Datum", 0);
        sclick("12 Stunden", 0);
        check(settings.clock12 == 1, "12 Stunden toggles clock12");
        sclick("An", 0);
        check(settings.show_seconds == 1, "seconds An toggles show_seconds");
        sclick("Übernehmen", 0);
        check(conf_has("clock12=1") && conf_has("show_seconds=1"), "clock values written to settings file");
        dump_ppm("out/probe_s6_clock.ppm");
    } else if (probe_step == 5) {
        sclick("Ton", 0);
        sclick("Aus", 0);
        check(settings.sound == 0, "sound Aus toggles sound");
        sclick("Mittel", 0);
        check(settings.volume == 60, "Mittel sets volume 60");
        sclick("Aus", 1);
        check(settings.notify_allowed == 0, "notifications Aus toggles notify_allowed");
        sclick("Übernehmen", 0);
        check(conf_has("sound=0") && conf_has("volume=60") && conf_has("notify_allowed=0"),
              "sound values written to settings file");
        dump_ppm("out/probe_s7_sound.ppm");
    } else if (probe_step == 6) {
        sclick("Bildschirm", 0);
        sclick("5 Minuten", 0);
        check(settings.timeout_min == 5, "5 Minuten sets timeout");
        sclick("English", 0);
        check(settings.lang == 1, "English toggles language");
        sclick("Deutsch", 0);
        check(settings.lang == 0, "Deutsch toggles language back");
        sclick("Übernehmen", 0);
        check(conf_has("timeout_min=5") && conf_has("lang=0"), "screen values written to settings file");
        dump_ppm("out/probe_s8_screen.ppm");
    } else if (probe_step == 7) {
        sclick("Konto", 0);
        c = wins[WIN_SETTINGS].content;
        click_obj(set_user_ta);
        check(kb_focus == set_user_ta && lv_obj_has_state(set_user_ta, LV_STATE_FOCUSED),
              "click in user name field focuses it");
        sclick("Passwort ändern", 0);
        check(set_pw_msg != NULL && strlen(lv_label_get_text(set_pw_msg)) > 0,
              "Passwort aendern click shows a message");
        dump_ppm("out/probe_s9_account.ppm");
    } else if (probe_step == 8) {
        sclick("Standard", 0);
        sclick("Auf Standard zurücksetzen", 0);
        check(reset_armed == 1, "Reset button arms the confirmation");
        sclick("Abbrechen", 0);
        check(reset_armed == 0, "Abbrechen disarms the reset");
        sclick("Auf Standard zurücksetzen", 0);
        check(reset_armed == 1, "Reset armed again");
        dump_ppm("out/probe_s10_reset_prompt.ppm");
        sclick("Wirklich zurücksetzen?", 0);
        check(reset_armed == 0 && settings.theme == 0 && settings.taskbar_top == 0 &&
              saved_settings.theme == 0, "second reset click restores defaults");
        check(conf_has("theme=0") && conf_has("taskbar_top=0") && conf_has("sound=1") &&
              conf_has("volume=60"), "reset writes default values");
        dump_ppm("out/probe_s11_reset_done.ppm");
    } else if (probe_step == 9) {
        sclick("Ton & Leiste", 0);
        sclick("+", 0);
        int v1 = settings.volume;
        char line[48];
        snprintf(line, sizeof(line), "volume=%d", v1);
        check(conf_has(line), "+ on quick page saves volume at once");
        sclick("Stumm: Aus", 0);
        check(settings.muted == 1 && conf_has("muted=1"), "mute switch saves muted=1");
        sclick("Oben", 0);
        check(settings.taskbar_top == 1 && conf_has("taskbar_top=1"), "Oben saves taskbar_top=1");
        sclick("Klein", 0);
        check(settings.taskbar_size == 0 && conf_has("taskbar_size=0"), "Klein saves taskbar_size=0");
        sclick("An", 0);
        check(settings.anim == 1 && conf_has("anim=1"), "An saves anim=1");
        sclick("Laut", 0);
        check(settings.volume == 100 && conf_has("volume=100") && settings.muted == 0 && conf_has("muted=0"),
              "Laut saves volume and unmutes");
        dump_ppm("out/probe_s12_quick.ppm");
    } else if (probe_step == 10) {
        sclick("Netzwerk", 0);
        probe_net_wait();
        c = wins[WIN_SETTINGS].content;
        check(settings_tab == ST_NETWORK, "Netzwerk tab opens");
        check(net_networks_n == 3 && find_btn(c, "Heimnetz") != NULL && find_btn(c, "Buro") != NULL &&
              find_btn(c, "Gast") != NULL, "network scan lists found WLAN networks");
        check(net_saved_n == 2 && find_btn(c, "Vergessen") != NULL, "saved networks are listed with forget");
        check(find_label_contains(c, "LAN (Kabel)") != NULL && find_label_contains(c, "DHCP") != NULL &&
              find_label_contains(c, "10.0.2.15") != NULL, "LAN status shows connection type and IP");
        check(find_label_contains(c, "WLAN getrennt") != NULL, "WLAN status starts disconnected");
        dump_ppm("out/probe_s13_network.ppm");
    } else if (probe_step == 11) {
        /* Secured network: wrong password gives a clear error, dialog stays. */
        c = wins[WIN_SETTINGS].content;
        click_obj(find_btn(c, "Heimnetz"));
        check(net_pw_dialog == 1 && net_pw_ta != NULL, "click on secured network opens the password dialog");
        click_obj(net_pw_ta);
        check(kb_focus == net_pw_ta, "password field gets keyboard focus");
        type_text("falsch12");
        sclick("Verbinden", 0);
        check(net_job == NET_JOB_CONNECT, "connect runs as a background job");
        probe_net_wait();
        c = wins[WIN_SETTINGS].content;
        check(net_pw_dialog == 1 && find_label_contains(c, "Anmeldung fehlgeschlagen") != NULL,
              "wrong password shows a clear message in the dialog");
        check(!file_has("/tmp/pf/net/connected", "Heimnetz"), "wrong password does not connect");
        dump_ppm("out/probe_s14_network_error.ppm");
        sclick("Abbrechen", 0);
        check(net_pw_dialog == 0 && find_btn(wins[WIN_SETTINGS].content, "Heimnetz") != NULL,
              "Abbrechen closes the password dialog without connecting");
    } else if (probe_step == 12) {
        c = wins[WIN_SETTINGS].content;
        click_obj(find_btn(c, "Heimnetz"));
        check(net_pw_dialog == 1 && net_pw_ta != NULL, "password dialog reopens for the right password");
        click_obj(net_pw_ta);
        type_text("geheim123");
        sclick("Verbinden", 0);
        probe_net_wait();
        c = wins[WIN_SETTINGS].content;
        check(file_has("/tmp/pf/net/connected", "Heimnetz"), "right password connects to Heimnetz");
        check(net_info.kind == UI_NET_WIFI && net_info.up && !strcmp(net_info.ssid, "Heimnetz"),
              "top bar status uses the connected WLAN without blocking");
        check(net_pw_dialog == 0 && find_label_contains(c, "Verbunden mit Heimnetz") != NULL,
              "network area reports the successful connection");
        check(net_networks_n >= 2 && net_networks[0].connected, "refreshed list marks the connected network");
        dump_ppm("out/probe_s15_network_connected.ppm");
    } else if (probe_step == 13) {
        c = wins[WIN_SETTINGS].content;
        click_obj(find_btn(c, "Vergessen"));
        probe_net_wait();
        check(net_saved_n == 1 && !file_has("/tmp/pf/net/saved", "Heimnetz") &&
              file_has("/tmp/pf/net/saved", "Buro"), "Vergessen removes only the chosen saved network");
        check(!file_has("/tmp/pf/net/connected", "Heimnetz"), "forgetting disconnects that network");
        c = wins[WIN_SETTINGS].content;
        check(find_label_contains(c, "Netzwerk Heimnetz vergessen") != NULL,
              "network area confirms the forgotten network");
        dump_ppm("out/probe_s16_network_forgot.ppm");
    } else if (probe_step == 14) {
        sclick("WLAN aus", 0);
        probe_net_wait();
        c = wins[WIN_SETTINGS].content;
        check(file_has("/tmp/pf/net/wifi_enabled", "0") && netst.wifi_enabled == 0,
              "WLAN aus switches Wi-Fi off");
        check(find_label_contains(c, "WLAN ist ausgeschaltet") != NULL,
              "network area shows the Wi-Fi off state");
        dump_ppm("out/probe_s17_network_off.ppm");
        sclick("WLAN an", 0);
        probe_net_wait();
        c = wins[WIN_SETTINGS].content;
        check(file_has("/tmp/pf/net/wifi_enabled", "1") && netst.wifi_enabled == 1,
              "WLAN an switches Wi-Fi on again");
        check(find_btn(c, "Heimnetz") != NULL && find_btn(c, "Gast") != NULL,
              "scan after WLAN an lists networks again");
    } else if (probe_step == 15) {
        FILE *nf = fopen("/tmp/pf/net/no_wifi", "w");
        if (nf) { fputs("1\n", nf); fclose(nf); }
        sclick("Scannen", 0);
        probe_net_wait();
        c = wins[WIN_SETTINGS].content;
        check(net_networks_n == 0 && find_label_contains(c, "Kein WLAN-Modul gefunden") != NULL,
              "missing Wi-Fi module shows a clear state without a crash");
        dump_ppm("out/probe_s18_network_no_wifi.ppm");
        sclick("WLAN an", 0);
        probe_net_wait();
        check(net_job == NET_JOB_NONE && find_label_contains(wins[WIN_SETTINGS].content, "Kein WLAN-Modul gefunden") != NULL,
              "Wi-Fi switch without hardware fails cleanly");
        unlink("/tmp/pf/net/no_wifi");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}

static int start_tiles_clicked = 0;

static void run5(void) {
    if (probe_step == 0) {
        ev_init();
        if (!start_open) click_obj(start_btn);
        wait_ms(120); pump();
        check(start_open == 1, "Start menu is open for the tile clicks");
        dump_ppm("out/probe_mm1_start_menu.ppm");
        /* Click every app tile except Lock (the harness has no password file). */
        static const int apps[] = { APP_INSTALL, APP_DISKS, APP_SYSTEM, APP_SETTINGS, APP_NET, APP_FILES,
                                    APP_STORE, APP_NOTES, APP_HELP };
        for (size_t i = 0; i < sizeof(apps) / sizeof(apps[0]); i++) {
            if (!start_open) click_obj(start_btn);
            lv_obj_t *t = start_tiles[apps[i]];
            if (!t) { check(0, "start tile missing"); continue; }
            for (int k = 0; k < 8; k++) {
                lv_area_t ta, sa2;
                lv_obj_get_coords(t, &ta);
                lv_obj_get_coords(start_scroll, &sa2);
                int ty = (ta.y1 + ta.y2) / 2;
                if (ty > sa2.y1 + 12 && ty < sa2.y2 - 12) break;
                wheel_turn(-1); wait_ms(30); pump();
            }
            click_obj(t);
            if (apps[i] == APP_INSTALL || apps[i] == APP_DISKS)
                check(wm.w[WIN_INSTALL].exists && wm.active == WIN_INSTALL, "start tile opens Laufwerke/Installieren");
            else if (apps[i] == APP_SYSTEM)
                check(wm.w[WIN_SYSTEM].exists && wm.active == WIN_SYSTEM, "start tile opens System");
            else if (apps[i] == APP_SETTINGS)
                check(wm.w[WIN_SETTINGS].exists && wm.active == WIN_SETTINGS, "start tile opens Einstellungen");
            else if (apps[i] == APP_NET)
                check(wm.w[WIN_NET].exists && wm.active == WIN_NET, "start tile opens Netzwerk");
            else if (apps[i] == APP_FILES)
                check(wm.w[WIN_FILES].exists && wm.active == WIN_FILES, "start tile opens Dateien");
            else if (apps[i] == APP_STORE)
                check(wm.w[WIN_STORE].exists && wm.active == WIN_STORE, "start tile opens App-Store");
            else if (apps[i] == APP_NOTES)
                check(wm.w[WIN_NOTES].exists && wm.active == WIN_NOTES, "start tile opens Notizen");
            else if (apps[i] == APP_HELP)
                check(wm.w[WIN_HELP].exists && wm.active == WIN_HELP, "start tile opens Hilfe");
            start_tiles_clicked++;
        }
        check(start_tiles_clicked == 9, "all app tiles clicked");
    } else if (probe_step == 1) {
        /* Start search entry for a settings page (Ton -> Settings tab Sound). */
        click_obj(start_btn);
        check(start_open == 1, "Start menu reopened");
        click_obj(search_ta);
        type_text("ton");
        check(start_visible_n >= 1 && start_result_rows[0] != NULL, "start search ton finds an entry");
        click_obj(start_result_rows[0]);
        check(!start_open && wm.active == WIN_SETTINGS && settings_tab == 2,
              "start search result opens Settings on Ton tab");
        click_obj(start_btn);
        lv_area_t sa;
        lv_obj_get_coords(start_menu, &sa);
        (void)sa;
        mouse_click(W - 20, 400);
        check(start_open == 0, "click on free area closes the start menu");
        dump_ppm("out/probe_mm2_start_closed.ppm");
    } else if (probe_step == 2) {
        /* Taskbar button clicks for each open app. */
        click_obj(wins[WIN_NOTES].task_btn);
        check(wm.active == WIN_NOTES && !wm.w[WIN_NOTES].minimized, "taskbar click activates Notes");
        click_obj(wins[WIN_SYSTEM].task_btn);
        check(wm.active == WIN_SYSTEM && !wm.w[WIN_SYSTEM].minimized, "taskbar click activates System");
        click_obj(wins[WIN_FILES].task_btn);
        check(wm.active == WIN_FILES && !wm.w[WIN_FILES].minimized, "taskbar click activates Files");
        click_obj(wins[WIN_SETTINGS].task_btn);
        check(wm.active == WIN_SETTINGS && !wm.w[WIN_SETTINGS].minimized, "taskbar click activates Settings");
