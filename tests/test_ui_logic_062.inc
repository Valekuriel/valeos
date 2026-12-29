/* 0.1.0-beta.13 checks: taskbar grouping (two Files windows), window state
 * flags and preview placement. Included from test_ui_logic.c. */
    printf("0.1.0-beta.13 taskbar preview, grouping and state tests...\n");
    {
        /* Group: the second Files window shares the group of the first. */
        CHECK(ui_win_group(6, 6, 7) == 6);
        CHECK(ui_win_group(7, 6, 7) == 6);
        CHECK(ui_win_group(1, 6, 7) == 1);
        CHECK(ui_win_group(0, 6, 7) == 0);

        UiWinMan m;
        ui_wm_init(&m);
        UiRect r = { 100, 100, 500, 300 };
        int grp[4];
        CHECK(ui_task_group(&m, 6, 6, 7, grp, 4) == 0);
        ui_wm_open(&m, 6, r);
        CHECK(ui_task_group(&m, 6, 6, 7, grp, 4) == 1 && grp[0] == 6);
        ui_wm_open(&m, 7, r);
        ui_wm_open(&m, 1, r);
        /* Top of the z-order first: 1 (System) is on top but not in the group,
         * the second Files window was opened after the first. */
        int n = ui_task_group(&m, 6, 6, 7, grp, 4);
        CHECK(n == 2 && grp[0] == 7 && grp[1] == 6);
        n = ui_task_group(&m, 7, 6, 7, grp, 4);
        CHECK(n == 2 && grp[0] == 7 && grp[1] == 6);
        n = ui_task_group(&m, 6, 6, 7, grp, 1);
        CHECK(n == 1 && grp[0] == 7);
        n = ui_task_group(&m, 1, 6, 7, grp, 4);
        CHECK(n == 1 && grp[0] == 1);
        CHECK(ui_task_group(&m, 0, 6, 7, grp, 4) == 0);
        CHECK(ui_task_group(NULL, 6, 6, 7, grp, 4) == 0);
        CHECK(ui_task_group(&m, 6, 6, 7, NULL, 4) == 0);
        CHECK(ui_task_group(&m, 6, 6, 7, grp, 0) == 0);
        CHECK(ui_task_group(&m, 99, 6, 7, grp, 4) == 0);

        /* State flags: open 4, active adds 1, minimized adds 2. */
        CHECK(ui_win_state_flags(&m, 99) == 0);
        CHECK(ui_win_state_flags(&m, 0) == 0);
        CHECK(ui_win_state_flags(&m, 6) == 4);          /* open, inactive */
        CHECK(ui_win_state_flags(&m, 1) == 5);          /* open and active */
        ui_wm_minimize(&m, 1);
        CHECK(ui_win_state_flags(&m, 1) == 6);          /* open and minimized, not active */
        CHECK(ui_win_state_flags(&m, 7) == 5);          /* next window in z-order became active */
        CHECK(ui_win_state_flags(&m, 6) == 4);          /* open, inactive */
        ui_wm_minimize(&m, 7);
        CHECK(ui_win_state_flags(&m, 7) == 6);
        CHECK(ui_win_state_flags(&m, 6) == 5);
        CHECK(ui_win_state_flags(NULL, 6) == 0);

        /* Preview placement: centred over the button, clamped at the edges;
         * above the taskbar at the bottom, below the top bar at the top. */
        int px, py;
        ui_preview_place(196, 200, 260, 180, 1280, 800, 0, 30, 48, &px, &py);
        CHECK(px == 166 && py == 800 - 48 - 180);
        ui_preview_place(10, 200, 260, 180, 1280, 800, 0, 30, 48, &px, &py);
        CHECK(px == 8);                                  /* left clamp */
        ui_preview_place(1200, 200, 260, 180, 1280, 800, 0, 30, 48, &px, &py);
        CHECK(px == 1280 - 8 - 260);                     /* right clamp */
        CHECK(px + 260 <= 1280 - 8);
        ui_preview_place(196, 200, 260, 180, 1280, 800, 1, 30, 48, &px, &py);
        CHECK(py == 48 + 30 + 4);
        ui_preview_place(196, 200, 320, 300, 1280, 800, 0, 30, 48, &px, &py);
        CHECK(py == 800 - 48 - 300 && px == 196 + (200 - 320) / 2);
        ui_preview_place(196, 200, 260, 180, 1024, 768, 0, 30, 48, &px, &py);
        CHECK(px == 166 && py == 768 - 48 - 180);
        ui_preview_place(0, 200, 300, 900, 1280, 800, 1, 30, 48, &px, &py);
        CHECK(px == 8 && py == 48 + 30 + 4);
    }
