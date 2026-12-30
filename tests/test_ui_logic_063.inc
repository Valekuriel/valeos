/* 0.1.0-beta.14 checks: partition table backup list, backup time format,
 * restore confirmation token and taskbar button width. Included from
 * test_ui_logic.c. */
    printf("0.1.0-beta.14 restore and taskbar width tests...\n");
    {
        UiBackup bk[4];
        const char *ok =
            "OK|\n"
            "BK|sda-20261229T120000Z|/dev/sda|20261229T120000Z|3906250000|0\n"
            "BK|nvme0n1-20261228T081500Z|/dev/nvme0n1|20261228T081500Z|976773168|1\n";
        CHECK(ui_backup_parse(ok, bk, 4) == 2);
        CHECK(!strcmp(bk[0].name, "sda-20261229T120000Z"));
        CHECK(!strcmp(bk[0].disk, "/dev/sda"));
        CHECK(!strcmp(bk[0].time, "20261229T120000Z"));
        CHECK(bk[0].sectors == 3906250000LL);
        CHECK(bk[0].source == 0);
        CHECK(!strcmp(bk[1].name, "nvme0n1-20261228T081500Z"));
        CHECK(!strcmp(bk[1].disk, "/dev/nvme0n1"));
        CHECK(bk[1].sectors == 976773168LL);
        CHECK(bk[1].source == 1);
        /* max limit, empty slot after the last backup */
        CHECK(ui_backup_parse(ok, bk, 1) == 1 && !strcmp(bk[0].name, "sda-20261229T120000Z"));
        /* CRLF line ends and a duplicate name: listed once, first one wins */
        CHECK(ui_backup_parse("OK|\r\nBK|a-1|/dev/sda|20261229T120000Z|100|0\r\n"
                              "BK|a-1|/dev/sdb|20261229T120000Z|200|1\r\n", bk, 4) == 1);
        CHECK(bk[0].sectors == 100 && bk[0].source == 0);
        /* malformed lines are skipped, valid neighbours stay */
        const char *mixed =
            "OK|\n"
            "BK|short\n"
            "BK||/dev/sda|20261229T120000Z|100|0\n"
            "BK|x|sda|20261229T120000Z|100|0\n"
            "BK|x|/dev/../sda|20261229T120000Z|100|0\n"
            "BK|x|/dev/sda|20261229T120000Z|0|0\n"
            "BK|x|/dev/sda|20261229T120000Z|-5|0\n"
            "BK|x|/dev/sda|20261229T120000Z|abc|0\n"
            "BK|x|/dev/sda|20261229T120000Z|100|2\n"
            "BK|toolongtoolongtoolongtoolongtoolongtoolongtoolongtoolongtoolongtoolongtoolongtoolongtoolong|/dev/sda|t|100|0\n"
            "BK|good|/dev/sda|20261229T120000Z|100|1\n";
        CHECK(ui_backup_parse(mixed, bk, 4) == 1 && !strcmp(bk[0].name, "good"));
        /* only backups, never the OK line or another protocol */
        CHECK(ui_backup_parse("OK|\n", bk, 4) == 0);
        CHECK(ui_backup_parse("ERR|Dienst fehlt\n", bk, 4) == 0);
        CHECK(ui_backup_parse("OK|\nBK|a|/dev/sda|t|1|0\n", bk, 0) == 0);
        CHECK(ui_backup_parse(NULL, bk, 4) == 0);
        CHECK(ui_backup_parse(ok, NULL, 4) == 0);

        /* Backup time: UTC stamp to readable German text. */
        char when[64];
        CHECK(ui_backup_when("20261229T120000Z", when, sizeof(when)) == 0);
        CHECK(!strcmp(when, "29.12.2026, 12:00 UTC"));
        CHECK(ui_backup_when("20270101T000530Z", when, sizeof(when)) == 0);
        CHECK(!strcmp(when, "01.01.2027, 00:05 UTC"));
        /* Invalid stamps stay unchanged; a valid stamp must not be cut. */
        CHECK(ui_backup_when("gestern", when, sizeof(when)) == 0 && !strcmp(when, "gestern"));
        CHECK(ui_backup_when("20261229T120000", when, sizeof(when)) == 0 &&
              !strcmp(when, "20261229T120000"));
        CHECK(ui_backup_when("20261329T120000Z", when, sizeof(when)) == 0 &&
              !strcmp(when, "20261329T120000Z"));
        CHECK(ui_backup_when("20261229T250000Z", when, sizeof(when)) == 0 &&
              !strcmp(when, "20261229T250000Z"));
        CHECK(ui_backup_when("", when, sizeof(when)) == 0 && !strcmp(when, ""));
        CHECK(ui_backup_when(NULL, when, sizeof(when)) == 0 && !strcmp(when, ""));
        CHECK(ui_backup_when("20261229T120000Z", when, 10) == -1);
        CHECK(ui_backup_when("20261229T120000Z", NULL, 0) == -1);

        /* Restore confirmation token: exact word only. */
        CHECK(ui_restore_token_ok("WIEDERHERSTELLEN"));
        CHECK(!ui_restore_token_ok("wiederherstellen"));
        CHECK(!ui_restore_token_ok("WIEDERHERSTELLEN "));
        CHECK(!ui_restore_token_ok("WIEDERHERSTELLE"));
        CHECK(!ui_restore_token_ok(""));
        CHECK(!ui_restore_token_ok(NULL));

        /* Taskbar button width: full width while there is room, then shrink
         * so every button ends before the status area (x = W - 430). */
        CHECK(ui_taskbar_btn_width(0, 1024) == 200);
        CHECK(ui_taskbar_btn_width(1, 1024) == 200);
        CHECK(ui_taskbar_btn_width(2, 1024) == 200);   /* 2*206-6 = 406 <= 498 */
        CHECK(ui_taskbar_btn_width(3, 1024) == 160);   /* 498/3-6 */
        CHECK(ui_taskbar_btn_width(4, 1024) == 118);
        CHECK(ui_taskbar_btn_width(6, 1024) == 77);
        CHECK(ui_taskbar_btn_width(8, 1024) == 56);
        CHECK(ui_taskbar_btn_width(10, 1024) == 43);
        for (int n = 1; n <= 10; n++) {
            int bw = ui_taskbar_btn_width(n, 1024);
            CHECK(bw >= 40);
            CHECK(96 + n * (bw + 6) - 6 <= 1024 - 430);   /* never under the status text */
        }
        CHECK(ui_taskbar_btn_width(3, 1280) == 200);   /* 3*206-6 = 612 <= 754 */
        CHECK(ui_taskbar_btn_width(4, 1280) == 182);   /* 754/4-6 */
        CHECK(ui_taskbar_btn_width(5, 1280) == 144);   /* 754/5-6 */
        CHECK(ui_taskbar_btn_width(1, 420) == 40);      /* tiny screen: floor holds */
    }
    {
        /* Backspace removes whole UTF-8 characters (0.1.0-beta.14). */
        char b[32];
        strcpy(b, "abc"); CHECK(ui_text_backspace(b) == 2 && strcmp(b, "ab") == 0);
        strcpy(b, ""); CHECK(ui_text_backspace(b) == 0 && b[0] == 0);
        CHECK(ui_text_backspace(NULL) == 0);
        strcpy(b, "a\xc3\xb6"); CHECK(ui_text_backspace(b) == 1 && strcmp(b, "a") == 0);
        strcpy(b, "\xc3\xb6"); CHECK(ui_text_backspace(b) == 0 && b[0] == 0);
        strcpy(b, "\xe2\x82\xac" "1"); CHECK(ui_text_backspace(b) == 3 && strcmp(b, "\xe2\x82\xac") == 0);
        strcpy(b, "\xe2\x82\xac"); CHECK(ui_text_backspace(b) == 0 && b[0] == 0);
        strcpy(b, "\xc3"); CHECK(ui_text_backspace(b) == 0 && b[0] == 0);   /* lone lead byte */
        strcpy(b, "A\xc3\xb6\xc3\xbc"); CHECK(ui_text_backspace(b) == 3 && strcmp(b, "A\xc3\xb6") == 0);
    }
    {
        /* Uptime formatting for the system overview (0.1.0-beta.14). */
        char u[32];
        CHECK(ui_format_uptime(0, u, sizeof(u)) == 7 && strcmp(u, "< 1 min") == 0);
        CHECK(ui_format_uptime(59, u, sizeof(u)) == 7 && strcmp(u, "< 1 min") == 0);
        CHECK(ui_format_uptime(-5, u, sizeof(u)) == 7 && strcmp(u, "< 1 min") == 0);
        CHECK(ui_format_uptime(60, u, sizeof(u)) == 5 && strcmp(u, "1 min") == 0);
        CHECK(ui_format_uptime(3599, u, sizeof(u)) == 6 && strcmp(u, "59 min") == 0);
        CHECK(ui_format_uptime(3600, u, sizeof(u)) == 10 && strcmp(u, "1 h 00 min") == 0);
        CHECK(ui_format_uptime(7500, u, sizeof(u)) == 10 && strcmp(u, "2 h 05 min") == 0);
        CHECK(ui_format_uptime(86399, u, sizeof(u)) == 11 && strcmp(u, "23 h 59 min") == 0);
        CHECK(ui_format_uptime(86400, u, sizeof(u)) == 8 && strcmp(u, "1 d 00 h") == 0);
        CHECK(ui_format_uptime(90000, u, sizeof(u)) == 8 && strcmp(u, "1 d 01 h") == 0);
        CHECK(ui_format_uptime(3600, u, 5) == 4 && strcmp(u, "1 h ") == 0);
        CHECK(ui_format_uptime(60, NULL, 0) == 0);
        CHECK(ui_format_uptime(60, u, 0) == 0);
    }
    {
        /* Saved window geometry (0.1.0-beta.14): parse, format, fit. */
        UiWinGeom g;
        char v[40];
        CHECK(ui_geom_parse("64,70,1152,642,0", &g) == 1 && g.valid && g.x == 64 && g.y == 70 &&
              g.w == 1152 && g.h == 642 && g.maximized == 0);
        CHECK(ui_geom_format(&g, v, sizeof(v)) == 16 && strcmp(v, "64,70,1152,642,0") == 0);
        CHECK(ui_geom_parse(v, &g) == 1 && g.maximized == 0);
        CHECK(ui_geom_parse("128,108,420,260,1", &g) == 1 && g.maximized == 1);
        CHECK(ui_geom_format(&g, v, sizeof(v)) == 17 && strcmp(v, "128,108,420,260,1") == 0);
        /* Strict parsing: trailing text, missing fields, bad ranges. */
        CHECK(ui_geom_parse("64,70,1152,642,0x", &g) == 0 && !g.valid);
        CHECK(ui_geom_parse("64,70,1152,642", &g) == 0 && !g.valid);
        CHECK(ui_geom_parse("64,70,419,642,0", &g) == 0 && !g.valid);
        CHECK(ui_geom_parse("64,70,1152,259,0", &g) == 0 && !g.valid);
        CHECK(ui_geom_parse("64,70,1152,642,2", &g) == 0 && !g.valid);
        CHECK(ui_geom_parse("64,70,99999,642,0", &g) == 0 && !g.valid);
        CHECK(ui_geom_parse("", &g) == 0 && !g.valid);
        CHECK(ui_geom_parse(NULL, &g) == 0 && !g.valid);
        CHECK(ui_geom_parse("64,70,1152,642,0", NULL) == 0);
        CHECK(ui_geom_format(NULL, v, sizeof(v)) == 0 && v[0] == 0);
        g.valid = 0;
        CHECK(ui_geom_format(&g, v, sizeof(v)) == 0 && v[0] == 0);
        g.valid = 1; g.x = 64; g.y = 70; g.w = 1152; g.h = 642; g.maximized = 0;
        CHECK(ui_geom_format(&g, v, 8) == 0 && v[0] == 0);   /* buffer too small */
        /* Fit into the same screen: unchanged (bottom taskbar). */
        ui_geom_fit(&g, 1280, 800, 30, 48);
        CHECK(g.x == 64 && g.y == 70 && g.w == 1152 && g.h == 642);
        /* Window moved off screen: pulled back into the work area. */
        UiWinGeom o = { 900, 500, 1152, 642, 0, 1 };
        ui_geom_fit(&o, 1280, 800, 30, 48);
        CHECK(o.x == 128 && o.y == 110 && o.w == 1152 && o.h == 642);
        /* Smaller screen: size and position clamped. */
        UiWinGeom sm = { 900, 500, 1152, 642, 0, 1 };
        ui_geom_fit(&sm, 1024, 600, 30, 48);
        CHECK(sm.w == 1024 && sm.h == 522 && sm.x == 0 && sm.y == 30);
        /* Taskbar at the top: work area starts below both bars, no bar at the
         * bottom (top_bar = 30 + 48, task_bar_height = 0). */
        UiWinGeom tp = { 0, 500, 1000, 700, 1, 1 };
        ui_geom_fit(&tp, 1280, 800, 78, 0);
        CHECK(tp.w == 1000 && tp.h == 700 && tp.x == 0 && tp.y == 100 && tp.maximized == 1);
        /* Invalid geometry is left alone. */
        UiWinGeom bad = { 900, 500, 1152, 642, 0, 0 };
        ui_geom_fit(&bad, 1024, 600, 30, 48);
        CHECK(bad.x == 900 && bad.w == 1152);
        /* Default window rectangle with the taskbar at the bottom and top. */
        int rx, ry, rw, rh;
        ui_window_rect(1280, 800, 30, 48, &rx, &ry, &rw, &rh);
        CHECK(rx == 64 && ry == 70 && rw == 1152 && rh == 642);
        ui_window_rect(1280, 800, 78, 0, &rx, &ry, &rw, &rh);
        CHECK(rx == 64 && ry == 118 && rw == 1152 && rh == 642);
    }
    {
        /* Volume codes of the settings pages (0.1.0-beta.14). */
        CHECK(ui_volume_value(60, 1000) == 70);
        CHECK(ui_volume_value(100, 1000) == 100);
        CHECK(ui_volume_value(60, -1000) == 50);
        CHECK(ui_volume_value(0, -1000) == 0);
        CHECK(ui_volume_value(60, 25) == 25);
        CHECK(ui_volume_value(60, 0) == 0);
        CHECK(ui_volume_value(60, 500) == 100);
        CHECK(ui_volume_value(60, -5) == 0);
    }
    {
        /* Scroll follow for the files list (0.1.0-beta.14): row height 30,
         * view 434 px. A visible row leaves the scroll position alone, a row
         * above scrolls to its top, a row below scrolls to its bottom. */
        CHECK(ui_scroll_follow(50, 30, 434, 1200) == 1200);   /* 1500..1530 visible */
        CHECK(ui_scroll_follow(39, 30, 434, 1200) == 1170);   /* top 1170 < 1200 */
        CHECK(ui_scroll_follow(56, 30, 434, 1200) == 1276);   /* bottom 1710 > 1634 */
        CHECK(ui_scroll_follow(0, 30, 434, 0) == 0);
        CHECK(ui_scroll_follow(0, 30, 434, 1200) == 0);
        CHECK(ui_scroll_follow(1, 30, 434, 0) == 0);          /* 30..60 inside 0..434 */
        CHECK(ui_scroll_follow(14, 30, 434, 0) == 16);        /* 420..450 -> 450-434 */
        CHECK(ui_scroll_follow(5, 30, 434, -50) == 0);        /* negative scroll counts as 0 */
        CHECK(ui_scroll_follow(-1, 30, 434, 120) == 120);     /* invalid row */
        CHECK(ui_scroll_follow(5, 0, 434, 120) == 120);       /* invalid row height */
        CHECK(ui_scroll_follow(5, 30, 0, -5) == 0);
    }
    {
        /* Progress text of multi-entry operations (0.1.0-beta.14). */
        char t[64];
        CHECK(ui_op_progress_text("Kopiere", 12, 80, "foto.bmp", t, sizeof(t)) > 0);
        CHECK(strcmp(t, "Kopiere 12/80: foto.bmp") == 0);
        CHECK(ui_op_progress_text("Verschiebe", 2, 2, NULL, t, sizeof(t)) > 0);
        CHECK(strcmp(t, "Verschiebe 2/2: ") == 0);
        CHECK(ui_op_progress_text("Kopiere", 1, 1, "a", t, sizeof(t)) == 0 && t[0] == 0);
        CHECK(ui_op_progress_text("Kopiere", 0, 3, "a", t, sizeof(t)) == 0 && t[0] == 0);
        CHECK(ui_op_progress_text("Kopiere", 4, 3, "a", t, sizeof(t)) == 0 && t[0] == 0);
        CHECK(ui_op_progress_text(NULL, 1, 3, "a", t, sizeof(t)) == 0 && t[0] == 0);
        CHECK(ui_op_progress_text("Lösche", 3, 9, "a", NULL, 0) == 0);
        CHECK(ui_op_progress_text("Kopiere", 12, 80, "sehr-langer-dateiname.txt", t, 12) == 11);
        CHECK(strncmp(t, "Kopiere 12/", 11) == 0);
        /* Drop-target hint label (0.1.0-beta.14). */
        CHECK(ui_drop_label(0, "Bilder", t, sizeof(t)) > 0);
        CHECK(strcmp(t, "Verschieben nach Bilder") == 0);
        CHECK(ui_drop_label(1, "Bilder", t, sizeof(t)) > 0);
        CHECK(strcmp(t, "Kopieren nach Bilder") == 0);
        CHECK(ui_drop_label(0, "", t, sizeof(t)) > 0);
        CHECK(strcmp(t, "Verschieben nach /") == 0);
        CHECK(ui_drop_label(1, NULL, t, sizeof(t)) > 0);
        CHECK(strcmp(t, "Kopieren nach /") == 0);
        CHECK(ui_drop_label(0, "Bilder", t, 12) == 11);
        CHECK(ui_drop_label(0, "Bilder", NULL, 0) == 0);
        CHECK(ui_drop_label(0, "Bilder", t, 0) == 0);
        /* Row picked in the search results (0.1.0-beta.14). */
        CHECK(ui_search_row(-1, -1, 0, 0) == -1);
        CHECK(ui_search_row(0, 0, 0, 1) == -1);
        CHECK(ui_search_row(-1, -1, 5, 0) == 0);
        CHECK(ui_search_row(2, 0, 5, 0) == 2);
        CHECK(ui_search_row(-1, 3, 5, 0) == 3);
        CHECK(ui_search_row(99, -1, 5, 0) == 0);
        CHECK(ui_search_row(-1, -1, 5, 1) == 0);
        CHECK(ui_search_row(3, -1, 5, 1) == 4);
        CHECK(ui_search_row(4, -1, 5, 1) == 4);
        CHECK(ui_search_row(0, -1, 5, -1) == 0);
        CHECK(ui_search_row(2, -1, 5, -1) == 1);
        CHECK(ui_search_row(-1, 3, 5, -1) == 2);
    /* Notes app helpers (0.1.0-beta.14). */
    {
        char b[80];
        CHECK(ui_note_words(NULL) == 0);
        CHECK(ui_note_words("") == 0);
        CHECK(ui_note_words("Hallo") == 1);
        CHECK(ui_note_words("Hallo Welt") == 2);
        CHECK(ui_note_words("  a\n b\tc  ") == 3);
        CHECK(ui_note_words("eins\nzwei\ndrei") == 3);
        CHECK(ui_note_words("\xc3\xa4 \xc3\xb6") == 2);

        CHECK(ui_note_name("", b, sizeof(b)) == 5 && strcmp(b, "Notiz") == 0);
        CHECK(ui_note_name(NULL, b, sizeof(b)) == 5 && strcmp(b, "Notiz") == 0);
        CHECK(ui_note_name("  Hallo Welt  ", b, sizeof(b)) == 10 && strcmp(b, "Hallo Welt") == 0);
        CHECK(ui_note_name("a/b:c", b, sizeof(b)) == 5 && strcmp(b, "a-b-c") == 0);
        CHECK(ui_note_name("../../etc/passwd", b, sizeof(b)) == 10 && strcmp(b, "etc-passwd") == 0);
        CHECK(ui_note_name(".versteckt", b, sizeof(b)) == 9 && strcmp(b, "versteckt") == 0);
        CHECK(ui_note_name("a--b", b, sizeof(b)) == 3 && strcmp(b, "a-b") == 0);
        CHECK(ui_note_name("a  b", b, sizeof(b)) == 3 && strcmp(b, "a b") == 0);
        CHECK(ui_note_name("a - b", b, sizeof(b)) == 3 && strcmp(b, "a-b") == 0);
        CHECK(ui_note_name("Name...", b, sizeof(b)) == 4 && strcmp(b, "Name") == 0);
        CHECK(ui_note_name("a\tb", b, sizeof(b)) == 3 && strcmp(b, "a-b") == 0);
        CHECK(ui_note_name("\xc3\xa4/t", b, sizeof(b)) == 4 && strcmp(b, "\xc3\xa4-t") == 0);
        CHECK(ui_note_name("Hallo Welt", b, 6) == 5 && strcmp(b, "Hallo") == 0);
        CHECK(ui_note_name("Hallo Welt", b, 1) == 0 && b[0] == 0);
        CHECK(ui_note_name("Hallo", NULL, 0) == 0);
        CHECK(ui_note_name("\xc3\xa4\xc3\xb6\xc3\xbc", b, 3) == 2 && strcmp(b, "\xc3\xa4") == 0);
        CHECK(ui_note_name("\xc3\xa4\xc3\xb6\xc3\xbc", b, 2) == 1 && strcmp(b, "N") == 0);
        CHECK(ui_note_name("abc", b, 4) == 3 && strcmp(b, "abc") == 0);
        CHECK(ui_note_name("abc", b, 3) == 2 && strcmp(b, "ab") == 0);

        CHECK(ui_note_status_text(0, 0, 2, b, sizeof(b)) > 0);
        CHECK(strcmp(b, "0 Wörter · 0 Zeichen · neu") == 0);
        CHECK(ui_note_status_text(1, 1, 0, b, sizeof(b)) > 0);
        CHECK(strcmp(b, "1 Wort · 1 Zeichen · gespeichert") == 0);
        CHECK(ui_note_status_text(4, 23, 1, b, sizeof(b)) > 0);
        CHECK(strcmp(b, "4 Wörter · 23 Zeichen · ungespeichert") == 0);
        CHECK(ui_note_status_text(-2, -3, 9, b, sizeof(b)) > 0);
        CHECK(strcmp(b, "0 Wörter · 0 Zeichen · gespeichert") == 0);
        CHECK(ui_note_status_text(1, 1, 0, NULL, 0) == 0);
        CHECK(ui_note_status_text(1, 1, 0, b, 0) == 0);
    }
    }
