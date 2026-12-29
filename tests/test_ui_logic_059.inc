/* 0.1.0-beta.10 checks: names with umlauts, spaces and brackets, trash names
 * with collisions, moving and stacking several windows, snap edges and the
 * recursive search filter. Included from test_ui_logic.c. */
    printf("0.1.0-beta.10 name, window and search tests...\n");
    {
        /* Umlauts, spaces and brackets in file and folder names. */
        CHECK(ui_name_valid("Übung (Größe) mit Leerzeichen"));
        CHECK(ui_name_valid("Bericht (Entwurf) [Öl].txt"));
        CHECK(ui_name_valid("Straße ß"));
        CHECK(!ui_name_valid("Übung/Größe"));
        {
            char ln[200];
            memset(ln, 'a', 90);
            memcpy(ln, "Übung (Größe) ", 17);
            ln[90] = 0;
            CHECK(ui_name_valid(ln));
            char t[256];
            CHECK(ui_rename_target("/home/u", "Brief.txt", ln, t, sizeof(t)) == 0);
            char want[256];
            snprintf(want, sizeof(want), "/home/u/%s", ln);
            CHECK(strcmp(t, want) == 0);
            /* Renaming to the unchanged name yields the same path. */
            CHECK(ui_rename_target("/home/u", "Brief.txt", "Brief.txt", t, sizeof(t)) == 0 &&
                  strcmp(t, "/home/u/Brief.txt") == 0);
            CHECK(ui_rename_target("/home/u", "Kiste/Innen", "Innen (2)", t, sizeof(t)) == 0 &&
                  strcmp(t, "/home/u/Kiste/Innen (2)") == 0);
        }
        /* Trash names keep the extension and count collisions up. */
        char tn[UI_FILE_NAME];
        const char *taken[2] = { "Bericht.txt", "Bericht (2).txt" };
        ui_trash_name("Bericht.txt", taken, 2, tn, sizeof(tn));
        CHECK(strcmp(tn, "Bericht (3).txt") == 0);
        ui_trash_name("foto.png", NULL, 0, tn, sizeof(tn));
        CHECK(strcmp(tn, "foto.png") == 0);
        const char *one[1] = { "foto.png" };
        ui_trash_name("foto.png", one, 1, tn, sizeof(tn));
        CHECK(strcmp(tn, "foto (2).png") == 0);
        {
            char lname[UI_FILE_NAME];
            strcpy(lname, "Übung (Größe) ");
            size_t ll = strlen(lname);
            memset(lname + ll, 'x', 90 - ll - 4);
            strcpy(lname + 86, ".txt");
            CHECK(strlen(lname) == 90);
            char o2[UI_FILE_NAME];
            ui_trash_name(lname, NULL, 0, o2, sizeof(o2));
            CHECK(ui_name_valid(o2));
            CHECK(strlen(o2) <= 99);
            CHECK(strcmp(o2 + strlen(o2) - 4, ".txt") == 0);
        }
    }
    {
        /* Several windows: focus order, moving and stacking. */
        UiWinMan m;
        ui_wm_init(&m);
        UiRect r0 = { 64, 68, 1152, 644 };
        UiRect r1 = { 480, 200, 736, 544 };
        CHECK(ui_wm_open(&m, 0, r0) == 0);
        CHECK(ui_wm_open(&m, 1, r1) == 0);
        CHECK(m.active == 1 && m.nz == 2);
        CHECK(ui_wm_top_at(&m, 600, 300) == 1);
        CHECK(ui_wm_top_at(&m, 100, 100) == 0);
        /* Clicking the first window brings it to the front and stacks it over
         * the second one where they overlap. */
        ui_wm_focus(&m, 0);
        CHECK(m.active == 0 && ui_wm_top_at(&m, 600, 300) == 0);
        CHECK(ui_wm_top_at(&m, 100, 100) == 0);
        /* Moving keeps the rectangle inside the work area. */
        ui_wm_move(&m, 0, 400, 240, 1280, 800, 28, 48);
        CHECK(m.w[0].cur.x == 128 && m.w[0].cur.y == 108);
        ui_wm_move(&m, 0, -900, -900, 1280, 800, 28, 48);
        CHECK(m.w[0].cur.x == 0 && m.w[0].cur.y == 28);
        /* The second window can be focused again and moved on its own. */
        ui_wm_focus(&m, 1);
        CHECK(ui_wm_top_at(&m, 600, 300) == 1);
        ui_wm_move(&m, 1, -200, -80, 1280, 800, 28, 48);
        CHECK(m.w[1].cur.x == 280 && m.w[1].cur.y == 120);
        CHECK(m.w[0].cur.x == 0 && m.w[0].cur.y == 28);
        CHECK(ui_wm_top_at(&m, 500, 200) == 1);
        CHECK(ui_wm_top_at(&m, 280, 30) == 0);
        /* A minimized window is skipped by the hit test. */
        ui_wm_minimize(&m, 1);
        CHECK(ui_wm_top_at(&m, 600, 300) == 0);
        CHECK(m.active == 0);

        /* Snap edges while dragging a title bar. */
        CHECK(ui_wm_drop_edge(3, 400, 1280, 28) == UI_SNAP_LEFT);
        CHECK(ui_wm_drop_edge(1276, 400, 1280, 28) == UI_SNAP_RIGHT);
        CHECK(ui_wm_drop_edge(600, 29, 1280, 28) == UI_SNAP_MAX);
        CHECK(ui_wm_drop_edge(600, 400, 1280, 28) == UI_SNAP_NONE);
        CHECK(ui_wm_drop_edge(64, 400, 1280, 28) == UI_SNAP_NONE);
        CHECK(ui_wm_drop_edge(1272, 400, 1280, 28) == UI_SNAP_NONE);
        ui_wm_focus(&m, 0);
        ui_wm_snap(&m, 0, UI_SNAP_RIGHT, 1280, 800, 28, 48);
        CHECK(m.w[0].snap == UI_SNAP_RIGHT && !m.w[0].maximized);
        CHECK(m.w[0].cur.x == 640 && m.w[0].cur.w == 640 && m.w[0].cur.y == 28 && m.w[0].cur.h == 724);
        /* A snapped window does not move by dragging. */
        ui_wm_move(&m, 0, -100, 50, 1280, 800, 28, 48);
        CHECK(m.w[0].cur.x == 640 && m.w[0].cur.y == 28);
        /* Snapping again keeps the floating rectangle for the restore. */
        ui_wm_snap(&m, 0, UI_SNAP_MAX, 1280, 800, 28, 48);
        CHECK(m.w[0].maximized && m.w[0].snap == 0);
        CHECK(m.w[0].cur.x == 0 && m.w[0].cur.w == 1280);
        ui_wm_snap(&m, 0, UI_SNAP_NONE, 1280, 800, 28, 48);
        CHECK(!m.w[0].maximized && m.w[0].snap == 0);
        /* The floating rectangle before the first snap was (0, 28, 1152, 644). */
        CHECK(m.w[0].cur.x == 0 && m.w[0].cur.w == 1152 && m.w[0].cur.y == 28 && m.w[0].cur.h == 644);
        ui_wm_snap(&m, 0, UI_SNAP_LEFT, 1280, 800, 28, 48);
        CHECK(m.w[0].cur.x == 0 && m.w[0].cur.w == 640);
        ui_wm_snap(&m, 0, UI_SNAP_NONE, 1280, 800, 28, 48);
        CHECK(m.w[0].cur.x == 0 && m.w[0].cur.w == 1152 && m.w[0].cur.y == 28);
    }
    {
        /* Recursive search hits carry a relative path; a plain listing never
         * matches a path. */
        UiFileEntry in[3], out[3];
        memset(in, 0, sizeof(in));
        strcpy(in[0].name, "Projekte/Rezept.txt");
        strcpy(in[1].name, "Brief.txt");
        strcpy(in[2].name, "Rezepte");
        in[2].is_dir = 1;
        CHECK(ui_files_filter(in, 3, "re", 1, out, 3) == 2);
        CHECK(strcmp(out[0].name, "Projekte/Rezept.txt") == 0);
        CHECK(strcmp(out[1].name, "Rezepte") == 0);
        CHECK(ui_files_filter(in, 3, "re", 0, out, 3) == 1);
        CHECK(strcmp(out[0].name, "Rezepte") == 0);
        CHECK(ui_files_filter(in, 3, "projekte", 1, out, 3) == 1);
        CHECK(ui_files_filter(in, 3, "projekte", 0, out, 3) == 0);
        CHECK(ui_files_filter(in, 3, "ung (", 1, out, 3) == 0);
    }
