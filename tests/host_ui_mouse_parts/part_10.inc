/* Mode 14 (0.1.0-beta.23): Files "Neue Datei" (suggested free name, Enter,
 * existing name refused, empty-area context menu entry) and the Notes title
 * search (filter, umlaut folding, Enter opens first hit, Ctrl+F, no hits). */
static void run14(void) {
    if (probe_step == 0) {
        open_app(APP_FILES);
        pump();
        fl_use_ctx(0);
        lv_obj_t *nb = find_btn(wins[WIN_FILES].content, "Neue Datei");
        check(nb != NULL, "Files action bar offers Neue Datei");
        if (nb) click_obj(nb);
        fl_use_ctx(0);
        pump();
        check(fl_dialog_mode == 6 && fl_dialog != NULL, "Neue Datei opens the new-file dialog");
        check(!strcmp(fl_pending, "Neue Datei 2.txt"),
              "suggested name skips the existing Neue Datei.txt");
        check(kb_focus == fl_input_ta && lv_obj_has_state(fl_input_ta, LV_STATE_FOCUSED),
              "new-file dialog focuses the name field");
        check(fl_input_ta && !strcmp(lv_textarea_get_text(fl_input_ta), "Neue Datei 2.txt"),
              "name field is prefilled with the suggestion");
        dump_ppm("out/probe_p23_newfile_dialog.ppm");
    } else if (probe_step == 1) {
        click_obj(find_btn(fl_dialog, "Anlegen"));
        fl_use_ctx(0);
        pump();
        struct stat st;
        check(fl_dialog_mode == 0 && fl_dialog == NULL, "Anlegen closes the new-file dialog");
        check(stat("/tmp/pf/files23/Neue Datei 2.txt", &st) == 0 && S_ISREG(st.st_mode) &&
              st.st_size == 0, "Anlegen creates an empty file Neue Datei 2.txt");
        check(fl_idx_of("Neue Datei 2.txt") >= 0, "new file appears in the list");
        check(strstr(fl_status, "wurde angelegt") != NULL, "status reports the new file");
        check(file_has("/tmp/pf/files23/Neue Datei.txt", "alt") &&
              !file_has("/tmp/pf/files23/Neue Datei.txt", "Neue"),
              "existing file stays unchanged");
        dump_ppm("out/probe_p23_newfile_created.ppm");
    } else if (probe_step == 2) {
        click_obj(find_btn(wins[WIN_FILES].content, "Neue Datei"));
        fl_use_ctx(0);
        pump();
        check(fl_dialog_mode == 6 && !strcmp(fl_pending, "Neue Datei 3.txt"),
              "second dialog suggests the next free name");
        check(!strcmp(lv_textarea_get_text(fl_input_ta), "Neue Datei 3.txt"),
              "next suggestion is Neue Datei 3.txt");
        lv_textarea_set_text(fl_input_ta, "Einkauf.txt");
        pump();
        key_tap(KEY_ENTER, 0);
        fl_use_ctx(0);
        pump();
        check(fl_dialog_mode == 0 && file_exists("/tmp/pf/files23/Einkauf.txt"),
              "Enter in the name field creates Einkauf.txt");
        check(!file_exists("/tmp/pf/files23/Neue Datei 3.txt"),
              "edited name creates only the typed file");
    } else if (probe_step == 3) {
        click_obj(find_btn(wins[WIN_FILES].content, "Neue Datei"));
        fl_use_ctx(0);
        pump();
        lv_textarea_set_text(fl_input_ta, "Neue Datei.txt");
        pump();
        click_obj(find_btn(fl_dialog, "Anlegen"));
        fl_use_ctx(0);
        pump();
        struct stat st;
        check(fl_dialog_mode == 0, "existing-name dialog closes");
        check(stat("/tmp/pf/files23/Neue Datei.txt", &st) == 0 && st.st_size == 4 &&
              file_has("/tmp/pf/files23/Neue Datei.txt", "alt"),
              "existing Neue Datei.txt is not overwritten");
        check(strstr(fl_status, "gibt es hier schon") != NULL,
              "status refuses an existing name");
    } else if (probe_step == 4) {
        /* Empty-area context menu has Neue Datei and opens the same dialog. */
        fl_use_ctx(0);
        lv_area_t a;
        lv_obj_get_coords(fl_list, &a);
        right_click(a.x1 + 40, a.y2 - 12);
        pump();
        check(context_is_open && ctx_win_id == WIN_FILES && ctx_menu != NULL,
              "empty-area right click opens the Files context menu");
        if (ctx_menu) check(find_btn(ctx_menu, "Neue Datei") != NULL,
                            "empty-area context menu offers Neue Datei");
        if (ctx_menu) click_obj(find_btn(ctx_menu, "Neue Datei"));
        fl_use_ctx(0);
        pump();
        check(!context_is_open && fl_dialog_mode == 6,
              "Neue Datei entry opens the new-file dialog");
        if (fl_dialog) click_obj(find_btn(fl_dialog, "Abbrechen"));
        fl_use_ctx(0);
        pump();
        check(fl_dialog_mode == 0, "Abbrechen closes the new-file dialog");
        close_window(WIN_FILES);
        pump();
    } else if (probe_step == 5) {
        open_app(APP_NOTES);
        pump();
        check(notes_ta_search != NULL, "Notes offers the title search field");
        check(find_btn(notes_list_box, "Arbeit") != NULL &&
              find_btn(notes_list_box, "Einkauf") != NULL &&
              find_btn(notes_list_box, "Urlaub") != NULL &&
              find_btn(notes_list_box, "Für dich") != NULL,
              "all notes are listed before filtering");
        if (notes_ta_search) click_obj(notes_ta_search);
        pump();
        check(kb_focus == notes_ta_search && notes_focus == 2 &&
              lv_obj_has_state(notes_ta_search, LV_STATE_FOCUSED),
              "clicking the search field focuses it");
        type_text("ein");
        pump();
        check(!strcmp(notes_query, "ein"), "typing fills the notes search query");
        check(find_btn(notes_list_box, "Einkauf") != NULL &&
              find_btn(notes_list_box, "Arbeit") == NULL &&
              find_btn(notes_list_box, "Urlaub") == NULL &&
              find_btn(notes_list_box, "Für dich") == NULL,
              "search shows only notes whose title contains ein");
        check(notes_count == 4, "filter keeps all notes in memory");
        dump_ppm("out/probe_p23_notes_search.ppm");
    } else if (probe_step == 6) {
        if (notes_ta_search) lv_textarea_set_text(notes_ta_search, "FÜR");
        pump();
        check(!strcmp(notes_query, "FÜR"), "uppercase umlaut query is stored");
        check(find_btn(notes_list_box, "Für dich") != NULL &&
              find_btn(notes_list_box, "Einkauf") == NULL,
              "search folds umlauts and case");
        check(kb_focus == notes_ta_search, "search field keeps keyboard focus");
        key_tap(KEY_ENTER, 0);
        pump();
        check(!strcmp(notes_loaded, "Für dich") && notes_dirty == 0,
              "Enter opens the first matching note");
        check(kb_focus == notes_ta_body, "opened note focuses the body");
        dump_ppm("out/probe_p23_notes_open.ppm");
    } else if (probe_step == 7) {
        if (notes_ta_body) click_obj(notes_ta_body);
        pump();
        ctrl_down = 1;
        key_tap(KEY_F, 0);
        ctrl_down = 0;
        pump();
        check(kb_focus == notes_ta_search && notes_focus == 2,
              "Ctrl+F focuses the Notes search field");
        if (notes_ta_search) lv_textarea_set_text(notes_ta_search, "xyz");
        pump();
        check(find_btn(notes_list_box, "Arbeit") == NULL &&
              find_btn(notes_list_box, "Für dich") == NULL,
              "no note matches xyz");
        check(find_label_contains(notes_list_box, "Keine Treffer") != NULL,
              "empty result shows Keine Treffer");
        if (notes_ta_search) lv_textarea_set_text(notes_ta_search, "");
        pump();
        check(!notes_query[0] && find_btn(notes_list_box, "Arbeit") != NULL &&
              find_btn(notes_list_box, "Für dich") != NULL,
              "clearing the search shows all notes again");
        dump_ppm("out/probe_p23_notes_clear.ppm");
        close_window(WIN_NOTES);
        pump();
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}
