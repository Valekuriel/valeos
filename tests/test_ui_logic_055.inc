/* 0.1.0-beta.6 checks: keyboard navigation in a file list (ui_kb_step) and
 * start menu grid movement without a current tile (left/up starts at the last
 * tile). Included from test_ui_logic.c. */
    printf("0.1.0-beta.6 start and list tests...\n");
    {
        int n = 5;
        /* Down/Up move one row and stop at the ends. */
        CHECK(ui_kb_step(0, n, UI_KBD_DOWN) == 1);
        CHECK(ui_kb_step(3, n, UI_KBD_DOWN) == 4);
        CHECK(ui_kb_step(4, n, UI_KBD_DOWN) == 4);
        CHECK(ui_kb_step(4, n, UI_KBD_UP) == 3);
        CHECK(ui_kb_step(1, n, UI_KBD_UP) == 0);
        CHECK(ui_kb_step(0, n, UI_KBD_UP) == 0);
        /* Home/End jump to the first/last row. */
        CHECK(ui_kb_step(3, n, UI_KBD_HOME) == 0);
        CHECK(ui_kb_step(1, n, UI_KBD_END) == 4);
        /* Without a current row: Down/Home start at the first row, Up/End at
         * the last row. */
        CHECK(ui_kb_step(-1, n, UI_KBD_DOWN) == 0);
        CHECK(ui_kb_step(-1, n, UI_KBD_HOME) == 0);
        CHECK(ui_kb_step(-1, n, UI_KBD_UP) == 4);
        CHECK(ui_kb_step(-1, n, UI_KBD_END) == 4);
        /* One row and out-of-range values. */
        CHECK(ui_kb_step(-1, 1, UI_KBD_DOWN) == 0);
        CHECK(ui_kb_step(-1, 1, UI_KBD_UP) == 0);
        CHECK(ui_kb_step(0, 1, UI_KBD_DOWN) == 0);
        CHECK(ui_kb_step(9, n, UI_KBD_UP) == 3);
        CHECK(ui_kb_step(9, n, UI_KBD_DOWN) == 4);
        CHECK(ui_kb_step(-5, n, UI_KBD_DOWN) == 0);
        CHECK(ui_kb_step(-5, n, UI_KBD_UP) == 4);
        /* Empty list, unknown action. */
        CHECK(ui_kb_step(0, 0, UI_KBD_DOWN) == -1);
        CHECK(ui_kb_step(-1, 0, UI_KBD_UP) == -1);
        CHECK(ui_kb_step(-1, -3, UI_KBD_END) == -1);
        CHECK(ui_kb_step(2, n, 99) == 2);
        /* Shift+arrow: range from the anchor; a plain step sets the anchor. */
        UiSelection s;
        ui_sel_clear(&s, n);
        int cur = ui_kb_step(-1, n, UI_KBD_DOWN);
        ui_sel_click(&s, cur, 0, 0);
        CHECK(cur == 0 && ui_sel_count(&s) == 1 && s.anchor == 0);
        cur = ui_kb_step(cur, n, UI_KBD_DOWN);
        ui_sel_click(&s, cur, 0, 0);
        cur = ui_kb_step(cur, n, UI_KBD_DOWN);
        ui_sel_click(&s, cur, 0, 1);
        CHECK(cur == 2 && ui_sel_count(&s) == 2 && s.anchor == 1);
        CHECK(ui_sel_has(&s, 1) && ui_sel_has(&s, 2) && !ui_sel_has(&s, 0) && !ui_sel_has(&s, 3));
        cur = ui_kb_step(cur, n, UI_KBD_UP);
        ui_sel_click(&s, cur, 0, 1);
        CHECK(cur == 1 && ui_sel_count(&s) == 1 && ui_sel_has(&s, 1) && s.anchor == 1);
        cur = ui_kb_step(cur, n, UI_KBD_END);
        ui_sel_click(&s, cur, 0, 0);
        CHECK(cur == 4 && ui_sel_count(&s) == 1 && s.anchor == 4);
    }
    {
        /* Start menu grid: with no tile selected, Left/Up starts at the last
         * tile and Right/Down at the first one. */
        CHECK(ui_grid_move(-1, 0, -1, 5) == 4);
        CHECK(ui_grid_move(-1, -1, 0, 5) == 4);
        CHECK(ui_grid_move(-1, 0, 1, 5) == 0);
        CHECK(ui_grid_move(-1, 1, 0, 5) == 0);
        CHECK(ui_grid_move(-1, 1, 0, 0) == -1);
    }
