/* 0.1.0-beta.5 checks: relative path join for search results (recursive
 * search stores "Sub/Datei.txt"), so open, copy, delete and rename work on
 * those entries too. Included from test_ui_logic.c. Needs <string.h>. */
    printf("0.1.0-beta.5 files tests...\n");
    {
        char out[256];
        /* Plain name and one or more subfolder levels. */
        CHECK(ui_path_join_rel("/home/valeos/Dokumente", "Notizen.txt", out, sizeof(out)) == 0);
        CHECK(!strcmp(out, "/home/valeos/Dokumente/Notizen.txt"));
        CHECK(ui_path_join_rel("/home/valeos/Dokumente", "Projekte/Rezept.txt", out, sizeof(out)) == 0);
        CHECK(!strcmp(out, "/home/valeos/Dokumente/Projekte/Rezept.txt"));
        CHECK(ui_path_join_rel("/home/valeos", "A/B/C/tief.txt", out, sizeof(out)) == 0);
        CHECK(!strcmp(out, "/home/valeos/A/B/C/tief.txt"));
        /* Root folder, trailing slash and repeated slashes normalise. */
        CHECK(ui_path_join_rel("/", "tmp/datei.txt", out, sizeof(out)) == 0);
        CHECK(!strcmp(out, "/tmp/datei.txt"));
        CHECK(ui_path_join_rel("/home/valeos/", "A/B/", out, sizeof(out)) == 0);
        CHECK(!strcmp(out, "/home/valeos/A/B"));
        CHECK(ui_path_join_rel("/home/valeos", "A//B.txt", out, sizeof(out)) == 0);
        CHECK(!strcmp(out, "/home/valeos/A/B.txt"));
        /* "..", ".", absolute rel, empty rel and bad characters are rejected. */
        CHECK(ui_path_join_rel("/home/valeos", "..", out, sizeof(out)) == -1);
        CHECK(ui_path_join_rel("/home/valeos", "A/../B", out, sizeof(out)) == -1);
        CHECK(ui_path_join_rel("/home/valeos", "A/./B", out, sizeof(out)) == -1);
        CHECK(ui_path_join_rel("/home/valeos", "/etc/passwd", out, sizeof(out)) == -1);
        CHECK(ui_path_join_rel("/home/valeos", "", out, sizeof(out)) == -1);
        CHECK(ui_path_join_rel("relativ", "A/B", out, sizeof(out)) == -1);
        CHECK(ui_path_join_rel(NULL, "A", out, sizeof(out)) == -1);
        CHECK(ui_path_join_rel("/home/valeos", NULL, out, sizeof(out)) == -1);
        CHECK(ui_path_join_rel("/home/valeos", "A", NULL, sizeof(out)) == -1);
        CHECK(ui_path_join_rel("/home/valeos", "A", out, 0) == -1);
        /* Buffer too small fails instead of truncating. */
        CHECK(ui_path_join_rel("/home/valeos", "Projekte/Rezept.txt", out, 10) == -1);
        /* A single name with a slash stays rejected by ui_path_join (folders
         * for create/rename still take plain names only). */
        CHECK(ui_path_join("/home/valeos", "Projekte/Rezept.txt", out, sizeof(out)) == -1);
        CHECK(ui_path_join("/home/valeos", "Rezept.txt", out, sizeof(out)) == 0);
    }
    {
        /* Topmost window under the pointer (fix: right click on the other
         * Files window used the active window instead of the clicked one). */
        UiWinMan m;
        ui_wm_init(&m);
        UiRect r0 = { 60, 70, 600, 500 }, r1 = { 400, 200, 500, 300 };
        CHECK(ui_wm_open(&m, 0, r0) == 0);
        CHECK(ui_wm_open(&m, 1, r1) == 0);
        CHECK(ui_wm_top_at(&m, 100, 100) == 0);          /* only window 0 */
        CHECK(ui_wm_top_at(&m, 800, 450) == 1);          /* only window 1 */
        CHECK(ui_wm_top_at(&m, 450, 250) == 1);          /* overlap: window 1 is on top */
        CHECK(ui_wm_top_at(&m, 60, 70) == 0);            /* corner belongs to window 0 */
        CHECK(ui_wm_top_at(&m, 900, 200) == -1);         /* outside both (right edge is exclusive) */
        CHECK(ui_wm_top_at(&m, 400, 200) == 1);          /* top-left corner is inside */
        ui_wm_focus(&m, 0);                              /* window 0 comes to front */
        CHECK(ui_wm_top_at(&m, 450, 250) == 0);
        CHECK(ui_wm_top_at(&m, 850, 450) == 1);          /* window 1 still visible at its edge */
        ui_wm_minimize(&m, 0);
        CHECK(ui_wm_top_at(&m, 450, 250) == 1);          /* minimized window is skipped */
        ui_wm_minimize(&m, 1);
        CHECK(ui_wm_top_at(&m, 450, 250) == -1);
        CHECK(ui_wm_top_at(&m, 0, 0) == -1);
        CHECK(ui_wm_top_at(NULL, 10, 10) == -1);
    }
