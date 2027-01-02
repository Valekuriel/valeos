/* Mode 12 (0.1.0-beta.21): quick panel shortcuts, calendar month navigation,
 * taskbar "Startmenue anpassen", screenshot via the Print key, unsaved-notes
 * prompt on close, and the text editor in the Files viewer. */
static void run12(void) {
    if (probe_step == 0) {
        check(settings.update_check == 1 && settings.update_channel == 1,
              "update check and Beta/Stable channel are on by default");
        click_obj(top_net_btn);
        pump();
        check(quick_is_open == 1, "quick panel opens from the top bar");
        check(find_btn(quick_panel, "Netzwerk") != NULL && find_btn(quick_panel, "Einstellungen") != NULL,
              "quick panel offers Netzwerk and Einstellungen shortcuts");
        dump_ppm("out/probe_p21_quick.ppm");
        click_obj(find_btn(quick_panel, "Einstellungen"));
        pump();
        check(quick_is_open == 0 && wm.w[WIN_SETTINGS].exists && wm.active == WIN_SETTINGS,
              "Einstellungen shortcut opens the Settings window");
        check(settings_tab == ST_LOOK, "Einstellungen shortcut starts on the first tab");
    } else if (probe_step == 1) {
        click_obj(top_net_btn);
        pump();
        check(quick_is_open == 1, "quick panel opens again");
        click_obj(find_btn(quick_panel, "Netzwerk"));
        pump();
        check(quick_is_open == 0 && wm.active == WIN_SETTINGS && settings_tab == ST_NETWORK,
              "Netzwerk shortcut opens the network settings page");
        close_window(WIN_SETTINGS);
        pump();
        check(!wm.w[WIN_SETTINGS].exists, "settings window closes again");
    } else if (probe_step == 2) {
        time_t now = time(NULL);
        struct tm tm;
        localtime_r(&now, &tm);
        int ey = 0, em = 0;
        ui_cal_month_step(tm.tm_year + 1900, tm.tm_mon + 1, 1, &ey, &em);
        click_obj(top_clock_btn);
        pump();
        check(cal_is_open == 1 && find_btn(cal_panel, "<") && find_btn(cal_panel, ">") &&
              find_btn(cal_panel, "Heute") != NULL,
              "calendar has previous/next and Heute");
        click_obj(find_btn(cal_panel, ">"));
        pump();
        check(cal_is_open == 1 && cal_view_year == ey && cal_view_month == em,
              "> shows the next month");
        dump_ppm("out/probe_p21_calendar_next.ppm");
    } else if (probe_step == 3) {
        click_obj(find_btn(cal_panel, "Heute"));
        pump();
        check(cal_is_open == 1 && cal_view_year == 0 && cal_view_month == 0,
              "Heute returns to the current month");
        click_obj(find_btn(cal_panel, "<"));
        pump();
        check(cal_is_open == 1 && (cal_view_year != 0 || cal_view_month != 0),
              "< shows the previous month");
        click_obj(find_btn(cal_panel, ">"));
        pump();
        check(cal_view_year == 0 && cal_view_month == 0,
              "> back to the current month resets to today");
        click_obj(find_btn(cal_panel, "×"));
        pump();
        check(cal_is_open == 0, "calendar closes");
    } else if (probe_step == 4) {
        right_click(900, TASK_Y + TASK_H / 2);
        pump();
        check(context_is_open && find_btn(ctx_menu, "Startmenü anpassen") != NULL,
              "free taskbar menu offers Startmenü anpassen");
        click_obj(find_btn(ctx_menu, "Startmenü anpassen"));
        pump();
        check(start_open == 1 && start_edit_mode == 1,
              "Startmenü anpassen opens the start menu in edit mode");
        click_obj(find_btn(start_menu, "Fertig"));
        pump();
        check(start_open == 1 && start_edit_mode == 0, "Fertig leaves the edit view");
        start_menu_set_open(0);
        pump();
    } else if (probe_step == 5) {
        int handled = shell_key_event(KEY_SYSRQ, 1);
        pump();
        check(handled == 1, "Print key is handled");
        int found = 0;
        long size = -1;
        char head[32] = "";
        DIR *d = opendir("/tmp/pf/shots");
        if (d) {
            struct dirent *de;
            while ((de = readdir(d)) != NULL) {
                if (strncmp(de->d_name, "Bildschirmfoto-", 15) != 0 || !strstr(de->d_name, ".ppm")) continue;
                found++;
                char p[300];
                snprintf(p, sizeof(p), "/tmp/pf/shots/%s", de->d_name);
                struct stat st;
                if (stat(p, &st) == 0) size = (long)st.st_size;
                FILE *f = fopen(p, "rb");
                if (f) {
                    size_t n = fread(head, 1, sizeof(head) - 1, f);
                    head[n] = 0;
                    fclose(f);
                }
            }
            closedir(d);
        }
        check(found == 1, "Print key writes one screenshot file");
        check(!strncmp(head, "P6\n1280 800\n255\n", 16), "screenshot is a binary PPM of the screen");
        check(size == 16 + 1280L * 800L * 3L, "screenshot size matches the framebuffer");
        check(notify.count > 0 && !strcmp(notify.n[0].app, "Bildschirmfoto") && notify.n[0].kind == 1,
              "screenshot is reported as a notification with the path");
    } else if (probe_step == 6) {
        right_click(1100, 300);
        pump();
        check(context_is_open && find_btn(ctx_menu, "Bildschirmfoto speichern") != NULL,
              "desktop menu offers Bildschirmfoto speichern");
        context_close();
        pump();
        check(context_is_open == 0, "desktop menu closes");
    } else if (probe_step == 7) {
        open_app(APP_NOTES);
        pump();
        click_obj(find_btn(notes_list_box, "Arbeit"));
        pump();
        check(!strcmp(notes_loaded, "Arbeit"), "note Arbeit opens");
        click_obj(notes_ta_body);
        pump();
        type_text("x");
        pump();
        check(notes_dirty == 1, "typing marks the note dirty");
        close_window(WIN_NOTES);
        pump();
        check(wm.w[WIN_NOTES].exists && notes_prompt == NOTES_PROMPT_LEAVE &&
              notes_pending == NOTES_ACT_CLOSE,
              "closing a dirty note asks before leaving");
        click_obj(find_btn(wins[WIN_NOTES].content, "Abbrechen"));
        pump();
        check(wm.w[WIN_NOTES].exists && notes_prompt == NOTES_PROMPT_NONE && notes_dirty == 1,
              "Abbrechen keeps the note open and dirty");
        close_window(WIN_NOTES);
        pump();
        check(wm.w[WIN_NOTES].exists && notes_prompt == NOTES_PROMPT_LEAVE, "second close asks again");
        dump_ppm("out/probe_p21_notes_close.ppm");
        click_obj(find_btn(wins[WIN_NOTES].content, "Verwerfen"));
        pump();
        check(!wm.w[WIN_NOTES].exists, "Verwerfen closes the note window");
        check(!file_has("/tmp/pf/notizen/Arbeit.txt", "x"), "Verwerfen leaves the file unchanged");
    } else if (probe_step == 8) {
        open_app(APP_NOTES);
        pump();
        click_obj(find_btn(notes_list_box, "Arbeit"));
        pump();
        click_obj(notes_ta_body);
        pump();
        type_text("y");
        pump();
        close_window(WIN_NOTES);
        pump();
        check(wm.w[WIN_NOTES].exists && notes_prompt == NOTES_PROMPT_LEAVE &&
              notes_pending == NOTES_ACT_CLOSE,
              "close asks before saving");
        /* First "Speichern" is the toolbar button, second is the prompt. */
        click_obj(find_btn_n(wins[WIN_NOTES].content, "Speichern", 1));
        pump();
        check(!wm.w[WIN_NOTES].exists, "Speichern saves and closes the note window");
        check(file_has("/tmp/pf/notizen/Arbeit.txt", "y"), "saved note is on disk");
    } else if (probe_step == 9) {
        open_app(APP_FILES);
        pump();
        fl_use_ctx(0);
        lv_obj_t *row = find_btn(fl_list, "Ordner");
        if (row) {
            lv_area_t a;
            lv_obj_get_coords(row, &a);
            mouse_double_click((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
            wait_ms(100);
            pump();
        }
        fl_use_ctx(0);
        check(!strcmp(ui_path_base(fl_path), "Ordner"), "Dateien opens the Ordner folder");
        row = find_btn(fl_list, "Rezept.txt");
        if (row) {
            lv_area_t a;
            lv_obj_get_coords(row, &a);
            mouse_double_click((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
            wait_ms(100);
            pump();
        }
        fl_use_ctx(0);
        check(fl_view == 1 && find_btn(wins[WIN_FILES].content, "Bearbeiten") != NULL,
              "text viewer offers Bearbeiten");
        dump_ppm("out/probe_p21_textview.ppm");
    } else if (probe_step == 10) {
        click_obj(find_btn(wins[WIN_FILES].content, "Bearbeiten"));
        pump();
        fl_use_ctx(0);
        check(fl_edit == 1 && fl_edit_ta != NULL &&
              find_btn(wins[WIN_FILES].content, "Speichern") != NULL &&
              find_btn(wins[WIN_FILES].content, "Abbrechen") != NULL,
              "Bearbeiten opens the text editor");
        type_text("Neu");
        pump();
        click_obj(find_btn(wins[WIN_FILES].content, "Speichern"));
        pump();
        fl_use_ctx(0);
        check(fl_edit == 0 && fl_view == 1, "Speichern returns to the viewer");
        check(file_has("/tmp/pf/files/Ordner/Rezept.txt", "Neu") &&
              file_has("/tmp/pf/files/Ordner/Rezept.txt", "Rezept"),
              "edited text is written to the file");
        dump_ppm("out/probe_p21_textview_saved.ppm");
    } else if (probe_step == 11) {
        click_obj(find_btn(wins[WIN_FILES].content, "Bearbeiten"));
        pump();
        type_text("zz");
        pump();
        click_obj(find_btn(wins[WIN_FILES].content, "Abbrechen"));
        pump();
        fl_use_ctx(0);
        check(fl_edit == 0 && fl_view == 1, "Abbrechen returns to the viewer");
        check(!file_has("/tmp/pf/files/Ordner/Rezept.txt", "zz"), "Abbrechen discards the edit");
        click_obj(find_btn(wins[WIN_FILES].content, "Zurück"));
        pump();
        fl_use_ctx(0);
        check(fl_view == 0, "Zurück returns to the file list");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}
