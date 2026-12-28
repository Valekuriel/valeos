/* 0.1.0-beta.4 checks: selection remap across reloads, clean separation of
 * Shift (range), Ctrl (single toggle) and Ctrl+Shift (add range), and the
 * move-into-self guard. Included from test_ui_logic.c. Needs <string.h>. */
    printf("0.1.0-beta.4 files tests...\n");
    {
        /* ---------- Shift = range, Ctrl = single toggle, Ctrl+Shift = add range ---------- */
        UiSelection s;
        ui_sel_clear(&s, 6);
        ui_sel_click(&s, 1, 0, 0);                       /* plain: only 1, anchor 1 */
        CHECK(s.anchor == 1 && ui_sel_count(&s) == 1 && ui_sel_has(&s, 1));
        ui_sel_click(&s, 3, 0, 1);                       /* shift: range 1..3 replaces */
        CHECK(s.anchor == 1 && ui_sel_count(&s) == 3);
        CHECK(ui_sel_has(&s, 1) && ui_sel_has(&s, 2) && ui_sel_has(&s, 3));
        CHECK(!ui_sel_has(&s, 0) && !ui_sel_has(&s, 4));
        ui_sel_click(&s, 4, 1, 1);                       /* ctrl+shift: adds 4 */
        CHECK(s.anchor == 1 && ui_sel_count(&s) == 4 && ui_sel_has(&s, 4));
        ui_sel_click(&s, 2, 1, 0);                       /* ctrl: toggles 2 off, anchor 2 */
        CHECK(s.anchor == 2 && ui_sel_count(&s) == 3 && !ui_sel_has(&s, 2));
        CHECK(ui_sel_has(&s, 1) && ui_sel_has(&s, 3) && ui_sel_has(&s, 4));
        ui_sel_click(&s, 2, 1, 0);                       /* ctrl again: toggles 2 on */
        CHECK(ui_sel_count(&s) == 4 && ui_sel_has(&s, 2));
        ui_sel_click(&s, 4, 0, 1);                       /* shift from anchor 2: range 2..4 replaces */
        CHECK(s.anchor == 2 && ui_sel_count(&s) == 3);
        CHECK(ui_sel_has(&s, 2) && ui_sel_has(&s, 3) && ui_sel_has(&s, 4));
        CHECK(!ui_sel_has(&s, 1));
        ui_sel_click(&s, 0, 0, 0);                       /* plain: clears everything else */
        CHECK(s.anchor == 0 && ui_sel_count(&s) == 1 && ui_sel_has(&s, 0));
        /* Shift with no valid anchor selects just the clicked row. */
        ui_sel_clear(&s, 6);
        ui_sel_click(&s, 4, 0, 1);
        CHECK(s.anchor == 4 && ui_sel_count(&s) == 1 && ui_sel_has(&s, 4));
        /* Shift downwards and upwards both give the closed range. */
        ui_sel_clear(&s, 6);
        ui_sel_click(&s, 4, 0, 0);
        ui_sel_click(&s, 1, 0, 1);
        CHECK(ui_sel_count(&s) == 4 && ui_sel_has(&s, 1) && ui_sel_has(&s, 4) && !ui_sel_has(&s, 0));
        /* Out of range and empty listings are ignored. */
        ui_sel_click(&s, 9, 0, 0);
        ui_sel_click(&s, -1, 1, 0);
        CHECK(ui_sel_count(&s) == 4 && s.anchor == 4);
        ui_sel_clear(&s, 0);
        ui_sel_click(&s, 0, 0, 0);
        CHECK(ui_sel_count(&s) == 0 && s.anchor == -1);
    }
    {
        /* ---------- selection survives a reload (matched by entry name) ---------- */
        UiFileEntry old_e[4], new_e[4];
        UiSelection s;
        memset(old_e, 0, sizeof(old_e));
        memset(new_e, 0, sizeof(new_e));
        snprintf(old_e[0].name, sizeof(old_e[0].name), "Bilder.txt");
        snprintf(old_e[1].name, sizeof(old_e[1].name), "Muster.bmp");
        snprintf(old_e[2].name, sizeof(old_e[2].name), "Muster.png");
        snprintf(old_e[3].name, sizeof(old_e[3].name), "Notizen.txt");
        ui_sel_clear(&s, 4);
        ui_sel_click(&s, 1, 0, 0);      /* Muster.bmp, anchor 1 */
        ui_sel_click(&s, 2, 1, 0);      /* Ctrl: add Muster.png, anchor 2 */
        CHECK(ui_sel_count(&s) == 2 && s.anchor == 2);
        /* Reload in another sort order: new row 0 = Muster.png, row 1 = Muster.bmp; Notizen.txt moved out. */
        snprintf(new_e[0].name, sizeof(new_e[0].name), "Muster.png");
        snprintf(new_e[1].name, sizeof(new_e[1].name), "Muster.bmp");
        snprintf(new_e[2].name, sizeof(new_e[2].name), "Alpha.txt");
        snprintf(new_e[3].name, sizeof(new_e[3].name), "Zeta.txt");
        CHECK(ui_sel_remap(&s, old_e, 4, new_e, 4) == 2);
        CHECK(s.n == 4 && ui_sel_has(&s, 0) && ui_sel_has(&s, 1) && !ui_sel_has(&s, 2) && !ui_sel_has(&s, 3));
        CHECK(s.anchor == 0);           /* anchor followed Muster.png to row 0 */
        /* An entry that disappeared is dropped from the selection. */
        ui_sel_clear(&s, 4);
        ui_sel_click(&s, 0, 0, 0);      /* Bilder.txt */
        ui_sel_click(&s, 3, 1, 0);      /* Notizen.txt */
        CHECK(ui_sel_count(&s) == 2 && s.anchor == 3);
        CHECK(ui_sel_remap(&s, old_e, 4, new_e, 4) == 0);
        CHECK(ui_sel_count(&s) == 0 && s.anchor == -1);
        /* A short listing and an empty folder keep nothing selected. */
        ui_sel_clear(&s, 4);
        ui_sel_click(&s, 1, 0, 0);      /* Muster.bmp */
        CHECK(ui_sel_remap(&s, old_e, 4, new_e, 0) == 0);
        CHECK(s.n == 0 && ui_sel_count(&s) == 0 && s.anchor == -1);
        ui_sel_clear(&s, 4);
        ui_sel_select_all(&s);
        CHECK(ui_sel_count(&s) == 4 && s.anchor == 0);
        CHECK(ui_sel_remap(&s, old_e, 4, new_e, 2) == 2);
        CHECK(ui_sel_has(&s, 0) && ui_sel_has(&s, 1) && s.n == 2 && s.anchor == -1); /* anchor entry gone */
        /* NULL and empty inputs are harmless. */
        CHECK(ui_sel_remap(NULL, old_e, 4, new_e, 4) == 0);
        ui_sel_clear(&s, 0);
        CHECK(ui_sel_remap(&s, NULL, 0, NULL, 0) == 0);
        /* Duplicate names map one-to-one: one old row selects one new row. */
        UiFileEntry dup_old[2], dup_new[2];
        memset(dup_old, 0, sizeof(dup_old));
        memset(dup_new, 0, sizeof(dup_new));
        snprintf(dup_old[0].name, sizeof(dup_old[0].name), "gleich.txt");
        snprintf(dup_old[1].name, sizeof(dup_old[1].name), "gleich.txt");
        snprintf(dup_new[0].name, sizeof(dup_new[0].name), "gleich.txt");
        snprintf(dup_new[1].name, sizeof(dup_new[1].name), "gleich.txt");
        ui_sel_clear(&s, 2);
        ui_sel_click(&s, 0, 0, 0);
        CHECK(ui_sel_remap(&s, dup_old, 2, dup_new, 2) == 1);
        CHECK(ui_sel_has(&s, 0) && !ui_sel_has(&s, 1));
    }
    {
        /* ---------- move into self (fix: folder into itself or a subfolder) ---------- */
        CHECK(ui_move_into_self("/home/valeos/Bilder", "/home/valeos/Bilder") == 1);
        CHECK(ui_move_into_self("/home/valeos/Bilder", "/home/valeos/Bilder/Unter") == 1);
        CHECK(ui_move_into_self("/home/valeos/Bilder", "/home/valeos/Bilder/Unter/Tief") == 1);
        CHECK(ui_move_into_self("/home/valeos/Bilder/", "/home/valeos/Bilder//Unter") == 1);
        CHECK(ui_move_into_self("/home/valeos/Bilder", "/home/valeos/Bilder2") == 0);
        CHECK(ui_move_into_self("/home/valeos/Bilder/Unter", "/home/valeos/Bilder") == 0);
        CHECK(ui_move_into_self("/home/valeos/Bilder", "/home/valeos/Dokumente") == 0);
        CHECK(ui_move_into_self("/home/valeos/Bilder", "/home/valeos/Bilder/../Dokumente") == 0);
        CHECK(ui_move_into_self(NULL, "/home/valeos") == 0);
        CHECK(ui_move_into_self("/home/valeos", NULL) == 0);
        CHECK(ui_move_into_self("relativ", "/home/valeos") == 0);
        CHECK(ui_move_into_self("/", "/tmp") == 1);
    }
