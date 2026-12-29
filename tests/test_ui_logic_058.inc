/* 0.1.0-beta.9 checks: rename target for search hits and context menu
 * placement when the taskbar is at the top. Included from test_ui_logic.c. */
    printf("0.1.0-beta.9 rename and menu tests...\n");
    {
        char t[256];
        CHECK(ui_rename_target("/home/u", "Rezept.txt", "Neu.txt", t, sizeof(t)) == 0 &&
              strcmp(t, "/home/u/Neu.txt") == 0);
        /* A hit of the recursive search keeps its subfolder on rename. */
        CHECK(ui_rename_target("/home/u", "Projekte/Rezept.txt", "Neu.txt", t, sizeof(t)) == 0 &&
              strcmp(t, "/home/u/Projekte/Neu.txt") == 0);
        CHECK(ui_rename_target("/home/u", "A/B/c.txt", "d.txt", t, sizeof(t)) == 0 &&
              strcmp(t, "/home/u/A/B/d.txt") == 0);
        /* Invalid old or new names and too small buffers are refused. */
        CHECK(ui_rename_target("/home/u", "Rezept.txt", "a/b", t, sizeof(t)) == -1);
        CHECK(ui_rename_target("/home/u", "Rezept.txt", "", t, sizeof(t)) == -1);
        CHECK(ui_rename_target("/home/u", "Rezept.txt", "..", t, sizeof(t)) == -1);
        CHECK(ui_rename_target("/home/u", "../x", "y", t, sizeof(t)) == -1);
        CHECK(ui_rename_target("/home/u", "Rezept.txt", "Neu.txt", t, 12) == -1);
        CHECK(ui_rename_target(NULL, "a", "b", t, sizeof(t)) == -1);
        CHECK(ui_rename_target("/home/u", "Rezept.txt", "Neu.txt", NULL, sizeof(t)) == -1);

        /* Context menu in the lower screen corner with the taskbar at the top:
         * the bottom limit is the screen edge, not the top bar. */
        int ox = 0, oy = 0;
        ui_ctx_place(300, 740, 248, 92, 1024, 768, 78, &ox, &oy);
        CHECK(ox == 300 && oy == 668);
    }
