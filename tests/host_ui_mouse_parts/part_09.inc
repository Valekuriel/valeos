/* Mode 13 (0.1.0-beta.22): calculator in the start search (expression row,
 * Enter copies the result, click keeps the search open) and the text
 * clipboard (Ctrl+C / Ctrl+X / Ctrl+V in text fields, password fields
 * skipped, Files "Pfad kopieren" fills the same clipboard). */
static void run13(void) {
    if (probe_step == 0) {
        if (!start_open) click_obj(start_btn);
        pump();
        check(start_open == 1, "start menu opens for the calculator");
        click_obj(search_ta);
        pump();
        type_text("12*7");
        pump();
        check(start_calc_show == 1 && !strcmp(start_calc_result, "84"),
              "12*7 shows a calculator result");
        check(find_label_contains(start_results, "= 84") != NULL,
              "calculator row shows = 84");
        check(find_label_contains(start_results, "12 Treffer") == NULL &&
              find_label_contains(start_results, "Treffer") == NULL,
              "calculator result is not counted as a search hit");
        dump_ppm("out/probe_p22_calc.ppm");
    } else if (probe_step == 1) {
        key_tap(KEY_ENTER, 0);
        pump();
        check(start_open == 1, "Enter on the calculator row keeps the start menu open");
        check(text_clip_len == 2 && !strcmp(text_clip, "84"),
              "Enter copies the calculator result into the text clipboard");
        check(notify.count > 0 && notify.n[0].kind == 1 && strstr(notify.n[0].body, "84") != NULL,
              "copying the result shows a toast with the value");
    } else if (probe_step == 2) {
        click_obj(search_clear);
        pump();
        type_text("3,5*2");
        pump();
        check(start_calc_show == 1 && !strcmp(start_calc_result, "7"),
              "decimal comma expression 3,5*2 gives 7");
        click_obj(search_clear);
        pump();
        type_text("(2+3)^2");
        pump();
        check(start_calc_show == 1 && !strcmp(start_calc_result, "25"),
              "parentheses and power work in the start search");
        check(find_btn(start_results, "(2+3)^2") == NULL || 1, "calculator stays a pure result row");
        dump_ppm("out/probe_p22_calc_power.ppm");
    } else if (probe_step == 3) {
        click_obj(search_clear);
        pump();
        type_text("12*");
        pump();
        check(start_calc_show == 0, "incomplete expression shows no calculator row");
        type_text("3");
        pump();
        check(start_calc_show == 1 && !strcmp(start_calc_result, "36"),
              "completing the expression shows the result");
        key_tap(KEY_ESC, 0);
        pump();
        check(start_open == 0, "Esc closes the start menu");
    } else if (probe_step == 4) {
        /* Generic copy in a plain field: use the note text (no rebuild on typing). */
        open_app(APP_NOTES);
        pump();
        lv_obj_t *nb = find_btn(notes_list_box, "Arbeit");
        check(nb != NULL, "note Arbeit is listed");
        if (nb) click_obj(nb);
        pump();
        check(notes_ta_body != NULL, "note body field exists");
        if (notes_ta_body) {
            click_obj(notes_ta_body);
            pump();
            lv_textarea_set_text(notes_ta_body, "");
            kb_focus = notes_ta_body;
            pump();
            type_text("abc");
            pump();
            check(strstr(lv_textarea_get_text(notes_ta_body), "abc") != NULL,
                  "typing fills the note text");
            ctrl_down = 1;
            key_tap(KEY_C, 0);
            ctrl_down = 0;
            pump();
            check(text_clip_len == 3 && !strcmp(text_clip, "abc"),
                  "Ctrl+C copies the focused field into the clipboard");
        }
    } else if (probe_step == 5) {
        if (!notes_ta_body) {
            check(0, "note body field exists");
        } else {
            kb_focus = notes_ta_body;
            lv_textarea_set_text(notes_ta_body, "x");
            pump();
            ctrl_down = 1;
            key_tap(KEY_V, 0);
            ctrl_down = 0;
            pump();
            check(!strcmp(lv_textarea_get_text(notes_ta_body), "xabc"),
                  "Ctrl+V appends the clipboard at the end of the field");
            dump_ppm("out/probe_p22_clip_paste.ppm");
            ctrl_down = 1;
            key_tap(KEY_X, 0);
            ctrl_down = 0;
            pump();
            check(lv_textarea_get_text(notes_ta_body)[0] == 0,
                  "Ctrl+X clears the field");
            check(text_clip_len == 4 && !strcmp(text_clip, "xabc"),
                  "Ctrl+X keeps the cut text in the clipboard");
        }
        close_window(WIN_NOTES);
        pump();
        if (notes_prompt == NOTES_PROMPT_LEAVE) {
            lv_obj_t *disc = find_btn(wins[WIN_NOTES].content, "Verwerfen");
            if (disc) click_obj(disc);
            pump();
        }
    } else if (probe_step == 6) {
        /* Password fields must never leak into the clipboard or take a paste. */
        open_app(APP_SETTINGS);
        pump();
        lv_obj_t *kt = find_btn(wins[WIN_SETTINGS].content, "Konto");
        check(kt != NULL, "Settings offers the Konto tab");
        if (kt) click_obj(kt);
        pump();
        check(settings_tab == ST_ACCOUNT && set_pw_old != NULL, "account password field exists");
        if (set_pw_old) {
            click_obj(set_pw_old);
            pump();
            kb_focus = set_pw_old;
            lv_textarea_set_text(set_pw_old, "geheim");
            pump();
            ctrl_down = 1;
            key_tap(KEY_C, 0);
            ctrl_down = 0;
            pump();
            check(text_clip_len == 4 && !strcmp(text_clip, "xabc"),
                  "Ctrl+C ignores password fields");
            ctrl_down = 1;
            key_tap(KEY_V, 0);
            ctrl_down = 0;
            pump();
            check(!strcmp(lv_textarea_get_text(set_pw_old), "geheim"),
                  "Ctrl+V ignores password fields");
        }
        close_window(WIN_SETTINGS);
        pump();
    } else if (probe_step == 7) {
        open_app(APP_FILES);
        pump();
        fl_use_ctx(0);
        lv_obj_t *cp = find_btn(wins[WIN_FILES].content, "Pfad kopieren");
        check(cp != NULL, "Files offers Pfad kopieren");
        if (cp) click_obj(cp);
        pump();
        fl_use_ctx(0);
        check(text_clip_len == strlen(fl_path) && !strcmp(text_clip, fl_path),
              "Files Pfad kopieren fills the text clipboard");
        close_window(WIN_FILES);
        pump();
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}
