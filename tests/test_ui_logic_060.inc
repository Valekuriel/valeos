/* 0.1.0-beta.11 checks: quarter snap, corner drop zones, snap names, theme
 * (dark/light/automatic by clock), taskbar size, notifications toggle and the
 * recent apps list. Included from test_ui_logic.c. */
    printf("0.1.0-beta.11 window, theme, taskbar and recent tests...\n");
    {
        /* Quarter snaps fill one corner of the work area. */
        int qx, qy, qw, qh;
        ui_snap_rect(UI_SNAP_TL, 1280, 800, 30, 48, &qx, &qy, &qw, &qh);
        CHECK(qx == 0 && qy == 30 && qw == 640 && qh == 361);
        ui_snap_rect(UI_SNAP_TR, 1280, 800, 30, 48, &qx, &qy, &qw, &qh);
        CHECK(qx == 640 && qy == 30 && qw == 640 && qh == 361);
        ui_snap_rect(UI_SNAP_BL, 1280, 800, 30, 48, &qx, &qy, &qw, &qh);
        CHECK(qx == 0 && qy == 391 && qw == 640 && qh == 361);
        ui_snap_rect(UI_SNAP_BR, 1280, 800, 30, 48, &qx, &qy, &qw, &qh);
        CHECK(qx == 640 && qy == 391 && qw == 640 && qh == 361);
        CHECK(qx + qw == 1280 && qy + qh == 752);
        CHECK(ui_snap_is_quarter(UI_SNAP_TL) && ui_snap_is_quarter(UI_SNAP_BR));
        CHECK(!ui_snap_is_quarter(UI_SNAP_LEFT) && !ui_snap_is_quarter(UI_SNAP_MAX) &&
              !ui_snap_is_quarter(UI_SNAP_NONE));
        CHECK(!strcmp(ui_snap_name(UI_SNAP_LEFT), "Links"));
        CHECK(!strcmp(ui_snap_name(UI_SNAP_RIGHT), "Rechts"));
        CHECK(!strcmp(ui_snap_name(UI_SNAP_MAX), "Maximiert"));
        CHECK(!strcmp(ui_snap_name(UI_SNAP_TL), "Viertel oben links"));
        CHECK(!strcmp(ui_snap_name(UI_SNAP_TR), "Viertel oben rechts"));
        CHECK(!strcmp(ui_snap_name(UI_SNAP_BL), "Viertel unten links"));
        CHECK(!strcmp(ui_snap_name(UI_SNAP_BR), "Viertel unten rechts"));
        CHECK(!strcmp(ui_snap_name(UI_SNAP_NONE), ""));

        /* Corner drop zones win over the edges; the middle of an edge stays a half. */
        CHECK(ui_wm_drop_edge_ex(3, 600, 1280, 800, 30, 48) == UI_SNAP_LEFT);
        CHECK(ui_wm_drop_edge_ex(1276, 600, 1280, 800, 30, 48) == UI_SNAP_RIGHT);
        CHECK(ui_wm_drop_edge_ex(640, 31, 1280, 800, 30, 48) == UI_SNAP_MAX);
        CHECK(ui_wm_drop_edge_ex(10, 40, 1280, 800, 30, 48) == UI_SNAP_TL);
        CHECK(ui_wm_drop_edge_ex(1270, 40, 1280, 800, 30, 48) == UI_SNAP_TR);
        CHECK(ui_wm_drop_edge_ex(10, 755, 1280, 800, 30, 48) == UI_SNAP_BL);
        CHECK(ui_wm_drop_edge_ex(1270, 755, 1280, 800, 30, 48) == UI_SNAP_BR);
        CHECK(ui_wm_drop_edge_ex(100, 300, 1280, 800, 30, 48) == UI_SNAP_NONE);
        CHECK(ui_wm_drop_edge_ex(640, 400, 1280, 800, 30, 48) == UI_SNAP_NONE);

        /* Window state machine: quarters set snap, not maximized; restore works. */
        UiWinMan wq;
        ui_wm_init(&wq);
        UiRect r = { 100, 100, 600, 400 };
        ui_wm_open(&wq, 0, r);
        ui_wm_snap(&wq, 0, UI_SNAP_TL, 1280, 800, 30, 48);
        CHECK(wq.w[0].cur.x == 0 && wq.w[0].cur.y == 30 && wq.w[0].cur.w == 640 &&
              wq.w[0].cur.h == 361);
        CHECK(wq.w[0].snap == UI_SNAP_TL && !wq.w[0].maximized);
        /* A quarter window cannot be moved while docked. */
        ui_wm_move(&wq, 0, 20, 20, 1280, 800, 30, 48);
        CHECK(wq.w[0].cur.x == 0 && wq.w[0].cur.y == 30);
        ui_wm_snap(&wq, 0, UI_SNAP_BR, 1280, 800, 30, 48);
        CHECK(wq.w[0].cur.x == 640 && wq.w[0].cur.y == 391 && wq.w[0].snap == UI_SNAP_BR);
        CHECK(wq.w[0].restore.x == 100 && wq.w[0].restore.w == 600);
        ui_wm_snap(&wq, 0, UI_SNAP_NONE, 1280, 800, 30, 48);
        CHECK(wq.w[0].cur.x == 100 && wq.w[0].cur.y == 100 && wq.w[0].snap == 0);
        /* A quarter snap is picked up again by ui_wm_snap(same edge). */
        ui_wm_snap(&wq, 0, UI_SNAP_TR, 1280, 800, 30, 48);
        CHECK(wq.w[0].cur.x == 640 && wq.w[0].cur.y == 30 && wq.w[0].cur.w == 640 &&
              wq.w[0].cur.h == 361);
        /* Maximize on top of a quarter restores the original rectangle, not the quarter. */
        ui_wm_snap(&wq, 0, UI_SNAP_MAX, 1280, 800, 30, 48);
        CHECK(wq.w[0].maximized && wq.w[0].snap == 0);
        ui_wm_snap(&wq, 0, UI_SNAP_NONE, 1280, 800, 30, 48);
        CHECK(wq.w[0].cur.w == 600 && wq.w[0].cur.h == 400 && wq.w[0].cur.x == 100);

        /* Theme: dark, light, automatic by the hour (7..18 light). */
        CHECK(ui_theme_light(0, 12) == 0 && ui_theme_light(0, 3) == 0 && ui_theme_light(0, 20) == 0);
        CHECK(ui_theme_light(1, 3) == 1 && ui_theme_light(1, 12) == 1 && ui_theme_light(1, 23) == 1);
        CHECK(ui_theme_light(2, 6) == 0);
        CHECK(ui_theme_light(2, 7) == 1);
        CHECK(ui_theme_light(2, 12) == 1);
        CHECK(ui_theme_light(2, 18) == 1);
        CHECK(ui_theme_light(2, 19) == 0);
        CHECK(ui_theme_light(2, 23) == 0);
        CHECK(ui_theme_light(9, 12) == 0);

        /* Taskbar sizes: small 40, medium 48, large 60 px. */
        CHECK(ui_taskbar_height(0) == 40);
        CHECK(ui_taskbar_height(1) == 48);
        CHECK(ui_taskbar_height(2) == 60);
        CHECK(ui_taskbar_height(-1) == 48 && ui_taskbar_height(7) == 48);

        /* Recent apps: new app goes to the front, existing one moves up, cap 3. */
        int rec[UI_RECENT_MAX];
        int rn = 0;
        rn = ui_recent_push(rec, rn, UI_RECENT_MAX, 6);
        CHECK(rn == 1 && rec[0] == 6);
        rn = ui_recent_push(rec, rn, UI_RECENT_MAX, 3);
        CHECK(rn == 2 && rec[0] == 3 && rec[1] == 6);
        rn = ui_recent_push(rec, rn, UI_RECENT_MAX, 6);
        CHECK(rn == 2 && rec[0] == 6 && rec[1] == 3);
        rn = ui_recent_push(rec, rn, UI_RECENT_MAX, 1);
        CHECK(rn == 3 && rec[0] == 1 && rec[1] == 6 && rec[2] == 3);
        rn = ui_recent_push(rec, rn, UI_RECENT_MAX, 4);
        CHECK(rn == 3 && rec[0] == 4 && rec[1] == 1 && rec[2] == 6);
        rn = ui_recent_push(rec, rn, UI_RECENT_MAX, 4);
        CHECK(rn == 3 && rec[0] == 4 && rec[1] == 1 && rec[2] == 6);
        rn = ui_recent_push(rec, rn, UI_RECENT_MAX, 6);
        CHECK(rn == 3 && rec[0] == 6 && rec[1] == 4 && rec[2] == 1);
        CHECK(ui_recent_push(NULL, 0, 3, 1) == 0);

        /* Settings: new fields default, survive format/parse, reject bad values. */
        UiSettings s;
        ui_settings_default(&s);
        CHECK(s.theme == 0 && s.pattern == 0 && s.taskbar_size == 1 && s.notify_allowed == 1);
        CHECK(ui_taskbar_height(s.taskbar_size) == 48);
        CHECK(ui_settings_parse("theme=1\ntaskbar_size=2\nnotify_allowed=0\n", &s) == 0);
        CHECK(s.theme == 1 && s.taskbar_size == 2 && s.notify_allowed == 0);
        char buf[512];
        ui_settings_format(&s, buf, sizeof(buf));
        CHECK(strstr(buf, "taskbar_size=2\n") != NULL);
        CHECK(strstr(buf, "notify_allowed=0\n") != NULL);
        UiSettings back;
        CHECK(ui_settings_parse(buf, &back) == 0);
        CHECK(back.theme == 1 && back.taskbar_size == 2 && back.notify_allowed == 0);
        CHECK(ui_settings_parse("taskbar_size=9\nnotify_allowed=0\n", &s) == 0);
        CHECK(s.taskbar_size == 1 && s.notify_allowed == 0);
        s.taskbar_size = 7;
        s.notify_allowed = 5;
        ui_settings_format(&s, buf, sizeof(buf));
        CHECK(strstr(buf, "taskbar_size=2\n") != NULL);
        CHECK(strstr(buf, "notify_allowed=1\n") != NULL);
    }
