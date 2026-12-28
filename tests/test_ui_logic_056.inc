/* 0.1.0-beta.7 checks: trash metadata records (format/split) and the texts
 * for permanently deleting entries. Included from test_ui_logic.c. */
    printf("0.1.0-beta.7 trash metadata tests...\n");
    {
        char line[400], nm[160], orig[704];
        long when = 0;
        CHECK(ui_trash_meta_format(NULL, "/home/valeos/Bilder/a.png", 100, line, sizeof(line)) == -1);
        CHECK(ui_trash_meta_format("", "/home/valeos/Bilder/a.png", 100, line, sizeof(line)) == -1);
        CHECK(ui_trash_meta_format("a.png", "/home/valeos/Bilder/a.png", 100, NULL, 10) == -1);
        CHECK(ui_trash_meta_format("a.png", "/home/valeos/Bilder/a.png", 100, line, 0) == -1);
        CHECK(ui_trash_meta_format("a.png", "/home/valeos/Bilder/a.png", 100, line, 8) == -1);
        CHECK(ui_trash_meta_format("a.png", "/home/valeos/Bilder/a.png", 100, line, sizeof(line)) == 0);
        CHECK(!strcmp(line, "a.png\t/home/valeos/Bilder/a.png\t100"));
        CHECK(ui_trash_meta_split(line, nm, sizeof(nm), orig, sizeof(orig), &when) == 0);
        CHECK(!strcmp(nm, "a.png") && !strcmp(orig, "/home/valeos/Bilder/a.png") && when == 100);
        /* Newlines at the end of a line from fgets are ignored. */
        CHECK(ui_trash_meta_split("a.png\t/tmp/x\t42\n", nm, sizeof(nm), orig, sizeof(orig), &when) == 0);
        CHECK(!strcmp(nm, "a.png") && !strcmp(orig, "/tmp/x") && when == 42);
        CHECK(ui_trash_meta_split("b (2).txt\t/home/u/Dokumente/b.txt\t1700000000\r\n", nm, sizeof(nm), orig, sizeof(orig), &when) == 0);
        CHECK(!strcmp(nm, "b (2).txt") && !strcmp(orig, "/home/u/Dokumente/b.txt") && when == 1700000000L);
        /* Tabs and line breaks in the fields become spaces: one record stays one line. */
        CHECK(ui_trash_meta_format("ta\tb\nc", "/tmp/a\tb", 7, line, sizeof(line)) == 0);
        CHECK(!strchr(line, '\n') && strchr(line, '\t') == line + 6);
        CHECK(ui_trash_meta_split(line, nm, sizeof(nm), orig, sizeof(orig), &when) == 0);
        CHECK(!strcmp(nm, "ta b c") && !strcmp(orig, "/tmp/a b") && when == 7);
        /* Missing fields: a name alone is valid, a time stays 0 when missing or bad. */
        CHECK(ui_trash_meta_split("nur-name\n", nm, sizeof(nm), orig, sizeof(orig), &when) == 0);
        CHECK(!strcmp(nm, "nur-name") && !strcmp(orig, "") && when == 0);
        CHECK(ui_trash_meta_split("x\t/y\tabc", nm, sizeof(nm), orig, sizeof(orig), &when) == 0);
        CHECK(!strcmp(nm, "x") && !strcmp(orig, "/y") && when == 0);
        CHECK(ui_trash_meta_split("x\t/y\t-5", nm, sizeof(nm), orig, sizeof(orig), &when) == 0 && when == 0);
        CHECK(ui_trash_meta_format("z", "", 0, line, sizeof(line)) == 0 && !strcmp(line, "z\t\t0"));
        CHECK(ui_trash_meta_split(line, nm, sizeof(nm), orig, sizeof(orig), &when) == 0);
        CHECK(!strcmp(nm, "z") && !strcmp(orig, "") && when == 0);
        /* Empty or junk lines and missing arguments are rejected. */
        CHECK(ui_trash_meta_split("", nm, sizeof(nm), orig, sizeof(orig), &when) == -1);
        CHECK(ui_trash_meta_split("\n", nm, sizeof(nm), NULL, 0, NULL) == -1);
        CHECK(ui_trash_meta_split("\t/y\t5", nm, sizeof(nm), orig, sizeof(orig), &when) == -1);
        CHECK(ui_trash_meta_split(NULL, nm, sizeof(nm), orig, sizeof(orig), &when) == -1);
        CHECK(ui_trash_meta_split("a\tb\t1", NULL, 0, orig, sizeof(orig), &when) == -1);
        CHECK(ui_trash_meta_split("a\tb\t1", nm, 0, orig, sizeof(orig), &when) == -1);
        /* Truncation never overflows the output buffers. */
        CHECK(ui_trash_meta_split("abcdef\t/very/long/path\t99", nm, 4, orig, 4, &when) == 0);
        CHECK(!strcmp(nm, "abc") && !strcmp(orig, "/ve") && when == 99);
        CHECK(ui_trash_meta_split("a\tb\t1", nm, sizeof(nm), NULL, 0, NULL) == 0 && !strcmp(nm, "a"));
        /* Round trip with a long original path and a big time value. */
        char longp[600];
        memset(longp, 'p', sizeof(longp) - 1);
        longp[0] = '/';
        longp[sizeof(longp) - 1] = 0;
        char big[1400];
        CHECK(ui_trash_meta_format("datei (3).bmp", longp, 1893455999L, big, sizeof(big)) == 0);
        CHECK(ui_trash_meta_format("datei (3).bmp", longp, 1893455999L, big, 20) == -1);
        CHECK(ui_trash_meta_split(big, nm, sizeof(nm), orig, sizeof(orig), &when) == 0);
        CHECK(!strcmp(nm, "datei (3).bmp") && !strcmp(orig, longp) && when == 1893455999L);
    }
    {
        char title[64], msg[320];
        ui_trash_perm_text("Berichte", 1, title, sizeof(title), msg, sizeof(msg));
        CHECK(!strcmp(title, "Endgültig löschen"));
        CHECK(strstr(msg, "\"Berichte\"") != NULL);
        CHECK(strstr(msg, "endgültig löschen") != NULL);
        CHECK(strstr(msg, "nicht rückgängig") != NULL);
        ui_trash_perm_text(NULL, 3, title, sizeof(title), msg, sizeof(msg));
        CHECK(strstr(msg, "3 Einträge") != NULL);
        CHECK(strstr(msg, "nicht rückgängig") != NULL);
        ui_trash_perm_text("NurEins", 3, title, sizeof(title), msg, sizeof(msg));
        CHECK(strstr(msg, "3 Einträge") != NULL);
        ui_trash_perm_text("NurEins", 0, title, sizeof(title), msg, sizeof(msg));
        CHECK(strstr(msg, "\"NurEins\"") != NULL && strstr(msg, "Einträge") == NULL);
        ui_trash_perm_text(NULL, 0, title, sizeof(title), msg, sizeof(msg));
        CHECK(strstr(msg, "1 Eintrag ") != NULL);
        ui_trash_perm_text("x", 1, NULL, 0, NULL, 0);
        ui_trash_perm_text("x", 1, title, sizeof(title), NULL, 0);
    }
