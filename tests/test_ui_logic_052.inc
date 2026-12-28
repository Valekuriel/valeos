/* 0.5.2 checks: files app logic (sort, size, time, search, paths, policy,
 * selection, trash names, text clip, PPM/BMP/PNG decode, image fit).
 * Included from test_ui_logic.c. Needs <stdlib.h>. */
    printf("0.1.0-beta.3 files tests...\n");
    {
        /* ---------- sorting ---------- */
        UiFileEntry fe[5];
        memset(fe, 0, sizeof(fe));
        snprintf(fe[0].name, sizeof(fe[0].name), "zeta.txt"); fe[0].size = 300; fe[0].mtime = 100;
        snprintf(fe[1].name, sizeof(fe[1].name), "Alpha"); fe[1].is_dir = 1; fe[1].mtime = 50;
        snprintf(fe[2].name, sizeof(fe[2].name), "beta.txt"); fe[2].size = 100; fe[2].mtime = 300;
        snprintf(fe[3].name, sizeof(fe[3].name), "Bücher"); fe[3].is_dir = 1; fe[3].mtime = 200;
        snprintf(fe[4].name, sizeof(fe[4].name), "a.bin"); fe[4].size = 200; fe[4].mtime = 400;
        CHECK(ui_files_sort(fe, 5, UI_SORT_NAME, 0) == 0);
        /* Folders first (Alpha, Bücher), then files by folded name (a.bin, beta.txt, zeta.txt). */
        CHECK(!strcmp(fe[0].name, "Alpha") && !strcmp(fe[1].name, "Bücher"));
        CHECK(!strcmp(fe[2].name, "a.bin") && !strcmp(fe[3].name, "beta.txt") && !strcmp(fe[4].name, "zeta.txt"));
        CHECK(ui_files_sort(fe, 5, UI_SORT_NAME, 1) == 0);
        CHECK(!strcmp(fe[0].name, "Bücher") && !strcmp(fe[1].name, "Alpha"));
        CHECK(!strcmp(fe[2].name, "zeta.txt") && !strcmp(fe[4].name, "a.bin"));
        CHECK(ui_files_sort(fe, 5, UI_SORT_SIZE, 0) == 0);
        CHECK(fe[0].is_dir && fe[1].is_dir && !strcmp(fe[0].name, "Alpha") && !strcmp(fe[1].name, "Bücher"));
        CHECK(!strcmp(fe[2].name, "beta.txt") && !strcmp(fe[3].name, "a.bin") && !strcmp(fe[4].name, "zeta.txt"));
        CHECK(ui_files_sort(fe, 5, UI_SORT_SIZE, 1) == 0);
        CHECK(fe[0].is_dir && fe[1].is_dir);
        CHECK(!strcmp(fe[0].name, "Alpha") && !strcmp(fe[1].name, "Bücher"));
        CHECK(!strcmp(fe[2].name, "zeta.txt") && !strcmp(fe[3].name, "a.bin") && !strcmp(fe[4].name, "beta.txt"));
        CHECK(ui_files_sort(fe, 5, UI_SORT_DATE, 0) == 0);
        CHECK(fe[0].is_dir && !strcmp(fe[0].name, "Alpha") && !strcmp(fe[1].name, "Bücher"));
        CHECK(!strcmp(fe[2].name, "zeta.txt") && !strcmp(fe[3].name, "beta.txt") && !strcmp(fe[4].name, "a.bin"));
        CHECK(ui_files_sort(fe, 5, UI_SORT_DATE, 1) == 0);
        CHECK(!strcmp(fe[0].name, "Bücher") && !strcmp(fe[1].name, "Alpha"));
        CHECK(!strcmp(fe[2].name, "a.bin") && !strcmp(fe[4].name, "zeta.txt"));
        CHECK(ui_files_sort(fe, 1, UI_SORT_NAME, 0) == 0 && ui_files_sort(fe, 0, UI_SORT_NAME, 0) == 0);
        CHECK(ui_files_sort(NULL, 3, UI_SORT_NAME, 0) == 0);
        CHECK(!strcmp(fe[4].name, "zeta.txt"));

        /* ---------- size formatting ---------- */
        char sb[40];
        ui_files_size(0, sb, sizeof(sb)); CHECK(!strcmp(sb, "0 B"));
        ui_files_size(512, sb, sizeof(sb)); CHECK(!strcmp(sb, "512 B"));
        ui_files_size(1023, sb, sizeof(sb)); CHECK(!strcmp(sb, "1023 B"));
        ui_files_size(1024, sb, sizeof(sb)); CHECK(!strcmp(sb, "1,0 KiB"));
        ui_files_size(1536, sb, sizeof(sb)); CHECK(!strcmp(sb, "1,5 KiB"));
        ui_files_size(1024LL * 1024 * 5 / 2, sb, sizeof(sb)); CHECK(!strcmp(sb, "2,5 MiB"));
        ui_files_size(3LL * 1024 * 1024 * 1024, sb, sizeof(sb)); CHECK(!strcmp(sb, "3,0 GiB"));
        ui_files_size(2LL * 1024 * 1024 * 1024 * 1024, sb, sizeof(sb)); CHECK(!strcmp(sb, "2,0 TiB"));
        ui_files_size(-5, sb, sizeof(sb)); CHECK(!strcmp(sb, "0 B"));
        ui_files_size(10, NULL, 8);
        ui_files_size(10, sb, 0);

        /* ---------- time formatting (local time from mktime) ---------- */
        struct tm tm;
        memset(&tm, 0, sizeof(tm));
        tm.tm_year = 2026 - 1900; tm.tm_mon = 11; tm.tm_mday = 28; tm.tm_hour = 8; tm.tm_min = 15;
        tm.tm_isdst = -1;
        time_t tt = mktime(&tm);
        ui_files_time((long)tt, sb, sizeof(sb));
        CHECK(!strcmp(sb, "28.12.2026 08:15"));
        ui_files_time((long)tt, NULL, 8);
        ui_files_time((long)tt, sb, 0);
        ui_files_time((long)tt, sb, 4);   /* too small: fallback text, still terminated */
        CHECK(strlen(sb) > 0);

        /* ---------- search ---------- */
        CHECK(ui_files_matches("Rezept.txt", ""));
        CHECK(ui_files_matches("Rezept.txt", NULL));
        CHECK(ui_files_matches("Rezept.txt", "rez"));
        CHECK(ui_files_matches("Rezept.txt", "REZEPT"));
        CHECK(!ui_files_matches("Rezept.txt", "xyz"));
        CHECK(ui_files_matches("Bücher", "bucher"));
        CHECK(ui_files_matches("Bücher", "BÜCHER"));
        CHECK(ui_files_matches("Große Straße", "strasse"));
        CHECK(!ui_files_matches(NULL, "a"));
        UiFileEntry src[4], dst[4];
        memset(src, 0, sizeof(src));
        snprintf(src[0].name, sizeof(src[0].name), "Projekte/Rezept.txt"); src[0].size = 10;
        snprintf(src[1].name, sizeof(src[1].name), "Rezept.txt");
        snprintf(src[2].name, sizeof(src[2].name), "Bücher"); src[2].is_dir = 1;
        snprintf(src[3].name, sizeof(src[3].name), "foto.bmp"); src[3].size = 99;
        CHECK(ui_files_filter(src, 4, "", 1, dst, 4) == 4);
        CHECK(ui_files_filter(src, 4, "", 0, dst, 4) == 3);   /* path entry skipped without recursive */
        CHECK(ui_files_filter(src, 4, "rezept", 0, dst, 4) == 1 && !strcmp(dst[0].name, "Rezept.txt"));
        CHECK(ui_files_filter(src, 4, "rezept", 1, dst, 4) == 2);
        CHECK(!strcmp(dst[0].name, "Projekte/Rezept.txt") && !strcmp(dst[1].name, "Rezept.txt"));
        CHECK(ui_files_filter(src, 4, "projekte", 0, dst, 4) == 0);   /* sub path not searched when off */
        CHECK(ui_files_filter(src, 4, "projekte", 1, dst, 4) == 1);
        CHECK(ui_files_filter(src, 4, "bucher", 0, dst, 4) == 1 && dst[0].is_dir);
        CHECK(ui_files_filter(src, 4, "", 0, dst, 2) == 2);           /* max limit */
        CHECK(ui_files_filter(src, 4, "zzz", 1, dst, 4) == 0);
        CHECK(ui_files_filter(NULL, 4, "x", 0, dst, 4) == 0);
        CHECK(ui_files_filter(src, 4, "x", 0, NULL, 4) == 0);
        CHECK(ui_files_filter(src, 4, "x", 0, dst, 0) == 0);

        /* ---------- path handling ---------- */
        char pb[300];
        CHECK(ui_path_normalize("/home//valeos/./Dokumente/", pb, sizeof(pb)) == 0 && !strcmp(pb, "/home/valeos/Dokumente"));
        CHECK(ui_path_normalize("/home/valeos/../etc", pb, sizeof(pb)) == 0 && !strcmp(pb, "/home/etc"));
        CHECK(ui_path_normalize("/home/valeos/../../..", pb, sizeof(pb)) == 0 && !strcmp(pb, "/"));
        CHECK(ui_path_normalize("/..", pb, sizeof(pb)) == 0 && !strcmp(pb, "/"));
        CHECK(ui_path_normalize("/", pb, sizeof(pb)) == 0 && !strcmp(pb, "/"));
        CHECK(ui_path_normalize("///", pb, sizeof(pb)) == 0 && !strcmp(pb, "/"));
        CHECK(ui_path_normalize("/a/./b/../c", pb, sizeof(pb)) == 0 && !strcmp(pb, "/a/c"));
        CHECK(ui_path_normalize("home/valeos", pb, sizeof(pb)) == -1);
        CHECK(ui_path_normalize("", pb, sizeof(pb)) == -1);
        CHECK(ui_path_normalize(NULL, pb, sizeof(pb)) == -1);
        CHECK(ui_path_normalize("/abc", NULL, 8) == -1);
        CHECK(ui_path_normalize("/abcdef", pb, 4) == -1);
        CHECK(ui_path_normalize("/abcdef", pb, 8) == 0 && !strcmp(pb, "/abcdef"));
        CHECK(ui_path_join("/home/valeos", "Notizen.txt", pb, sizeof(pb)) == 0 && !strcmp(pb, "/home/valeos/Notizen.txt"));
        CHECK(ui_path_join("/", "tmp", pb, sizeof(pb)) == 0 && !strcmp(pb, "/tmp"));
        CHECK(ui_path_join("/home/valeos/", "Neu", pb, sizeof(pb)) == 0 && !strcmp(pb, "/home/valeos/Neu"));
        CHECK(ui_path_join("/home", "a/b", pb, sizeof(pb)) == -1);
        CHECK(ui_path_join("/home", "..", pb, sizeof(pb)) == -1);
        CHECK(ui_path_join("/home", ".", pb, sizeof(pb)) == -1);
        CHECK(ui_path_join("/home", "", pb, sizeof(pb)) == -1);
        CHECK(ui_path_join("rel", "x", pb, sizeof(pb)) == -1);
        CHECK(ui_path_join("/home", "name", pb, 8) == -1);
        ui_path_parent("/home/valeos/Dokumente", pb, sizeof(pb)); CHECK(!strcmp(pb, "/home/valeos"));
        ui_path_parent("/home", pb, sizeof(pb)); CHECK(!strcmp(pb, "/"));
        ui_path_parent("/", pb, sizeof(pb)); CHECK(!strcmp(pb, "/"));
        ui_path_parent("/home/valeos/", pb, sizeof(pb)); CHECK(!strcmp(pb, "/home"));
        ui_path_parent("rel", pb, sizeof(pb)); CHECK(!strcmp(pb, "/"));
        ui_path_parent("/home/valeos", pb, 4); CHECK(!strcmp(pb, "/"));
        ui_path_parent(NULL, pb, sizeof(pb)); CHECK(!strcmp(pb, "/"));
        CHECK(!strcmp(ui_path_base("/home/valeos/Notizen.txt"), "Notizen.txt"));
        CHECK(!strcmp(ui_path_base("/home/valeos/"), "valeos/"));
        CHECK(!strcmp(ui_path_base("/"), ""));
        CHECK(!strcmp(ui_path_base(""), ""));
        CHECK(!strcmp(ui_path_base(NULL), ""));
        CHECK(ui_name_valid("Notizen.txt") && ui_name_valid("Ordnung 1") && ui_name_valid("Bücher"));
        CHECK(ui_name_valid("abcdefghijklmnopqrstuvwxyz0123456789abcdefghijklmnopqrstuvwxyz0123456789abcdefghij") );
        CHECK(!ui_name_valid(""));
        CHECK(!ui_name_valid("."));
        CHECK(!ui_name_valid(".."));
        CHECK(!ui_name_valid("a/b"));
        CHECK(!ui_name_valid("/"));
        CHECK(!ui_name_valid("a\tb"));
        CHECK(!ui_name_valid("a\x7f" "b"));
        CHECK(!ui_name_valid(NULL));
        char longname[120];
        memset(longname, 'x', 100);
        longname[100] = 0;
        CHECK(ui_name_valid(longname));
        longname[100] = 'x';
        longname[101] = 0;
        CHECK(!ui_name_valid(longname));

        /* ---------- write/read policy ---------- */
        CHECK(ui_files_writable("/home/valeos"));
        CHECK(ui_files_writable("/home/valeos/Dokumente/Neu"));
        CHECK(ui_files_writable("/tmp"));
        CHECK(ui_files_writable("/tmp/x/y"));
        CHECK(ui_files_writable("/var/tmp/a"));
        CHECK(ui_files_writable("/root"));
        CHECK(ui_files_writable("/srv/data"));
        CHECK(ui_files_writable("/mnt/usb"));
        CHECK(ui_files_writable("/media/stick"));
        CHECK(ui_files_writable("/run/media/valeos/stick"));
        CHECK(!ui_files_writable("/"));
        CHECK(!ui_files_writable("/etc"));
        CHECK(!ui_files_writable("/etc/valeos"));
        CHECK(!ui_files_writable("/bin"));
        CHECK(!ui_files_writable("/sbin"));
        CHECK(!ui_files_writable("/usr/share"));
        CHECK(!ui_files_writable("/boot"));
        CHECK(!ui_files_writable("/proc"));
        CHECK(!ui_files_writable("/run"));
        CHECK(!ui_files_writable("/run/valeos"));
        CHECK(!ui_files_writable("/home/../etc"));
        CHECK(!ui_files_writable("/home2"));
        CHECK(!ui_files_writable("/tmpfoo"));
        CHECK(!ui_files_writable("home/valeos"));
        CHECK(!ui_files_writable(NULL));
        CHECK(ui_files_readable("/etc"));
        CHECK(ui_files_readable("/etc/valeos/settings.conf"));
        CHECK(ui_files_readable("/bin"));
        CHECK(ui_files_readable("/home/valeos"));
        CHECK(ui_files_readable("/"));
        CHECK(ui_files_readable("/run/media/usb"));
        CHECK(!ui_files_readable("/proc"));
        CHECK(!ui_files_readable("/proc/1"));
        CHECK(!ui_files_readable("/sys/class/net"));
        CHECK(!ui_files_readable("/dev"));
        CHECK(!ui_files_readable("/dev/tty1"));
        CHECK(!ui_files_readable("/run"));
        CHECK(!ui_files_readable("/run/valeos"));
        CHECK(!ui_files_readable("relative"));
        CHECK(!ui_files_readable(NULL));

        /* ---------- selection ---------- */
        UiSelection sel;
        ui_sel_clear(&sel, 5);
        CHECK(sel.n == 5 && sel.anchor == -1 && ui_sel_count(&sel) == 0 && !ui_sel_has(&sel, 0));
        ui_sel_click(&sel, 2, 0, 0);
        CHECK(ui_sel_count(&sel) == 1 && ui_sel_has(&sel, 2) && sel.anchor == 2);
        ui_sel_click(&sel, 1, 1, 0);                 /* ctrl adds */
        CHECK(ui_sel_count(&sel) == 2 && ui_sel_has(&sel, 1) && ui_sel_has(&sel, 2) && sel.anchor == 1);
        ui_sel_click(&sel, 2, 1, 0);                 /* ctrl toggles off */
        CHECK(ui_sel_count(&sel) == 1 && !ui_sel_has(&sel, 2) && ui_sel_has(&sel, 1) && sel.anchor == 2);
        ui_sel_click(&sel, 4, 0, 0);
        CHECK(ui_sel_count(&sel) == 1 && ui_sel_has(&sel, 4) && sel.anchor == 4);
        ui_sel_click(&sel, 1, 0, 1);                 /* shift replaces with range 1..4 */
        CHECK(ui_sel_count(&sel) == 4 && sel.anchor == 4);
        CHECK(ui_sel_has(&sel, 1) && ui_sel_has(&sel, 2) && ui_sel_has(&sel, 3) && ui_sel_has(&sel, 4));
        CHECK(!ui_sel_has(&sel, 0));
        ui_sel_click(&sel, 2, 0, 1);                 /* shift up: range 2..4 */
        CHECK(ui_sel_count(&sel) == 3 && !ui_sel_has(&sel, 1) && ui_sel_has(&sel, 2) && ui_sel_has(&sel, 4));
        ui_sel_click(&sel, 0, 1, 0);                 /* ctrl click sets anchor 0, adds 0 */
        CHECK(ui_sel_count(&sel) == 4 && sel.anchor == 0 && ui_sel_has(&sel, 0));
        ui_sel_click(&sel, 2, 1, 1);                 /* ctrl+shift adds range 0..2 */
        CHECK(ui_sel_count(&sel) == 5 && ui_sel_has(&sel, 1) && sel.anchor == 0);
        ui_sel_select_all(&sel);
        CHECK(ui_sel_count(&sel) == 5 && sel.anchor == 0);
        ui_sel_clear(&sel, 5);
        ui_sel_click(&sel, 3, 0, 1);                 /* shift without anchor selects only idx */
        CHECK(ui_sel_count(&sel) == 1 && ui_sel_has(&sel, 3) && sel.anchor == 3);
        ui_sel_click(&sel, 99, 0, 0);
        ui_sel_click(&sel, -1, 1, 0);
        CHECK(ui_sel_count(&sel) == 1 && sel.anchor == 3);
        CHECK(!ui_sel_has(&sel, 99) && !ui_sel_has(&sel, -1));
        ui_sel_clear(&sel, UI_SEL_MAX + 10);
        CHECK(sel.n == UI_SEL_MAX);
        ui_sel_clear(&sel, -3);
        CHECK(sel.n == 0 && ui_sel_count(&sel) == 0);
        ui_sel_click(&sel, 0, 0, 0);                 /* out of range: ignored */
        CHECK(ui_sel_count(&sel) == 0);
        ui_sel_select_all(&sel);
        CHECK(ui_sel_count(&sel) == 0 && sel.anchor == -1);
        ui_sel_clear(&sel, 3);
        sel.n = UI_SEL_MAX + 5;                      /* corrupt count is ignored */
        ui_sel_click(&sel, 1, 0, 0);
        CHECK(ui_sel_count(&sel) == 0);
        ui_sel_clear(NULL, 3);
        ui_sel_click(NULL, 0, 0, 0);
        CHECK(ui_sel_count(NULL) == 0 && !ui_sel_has(NULL, 0));
        ui_sel_select_all(NULL);

        /* ---------- trash names ---------- */
        char tb[200];
        const char *taken0[1] = { "kram" };
        ui_trash_name("foto.bmp", NULL, 0, tb, sizeof(tb)); CHECK(!strcmp(tb, "foto.bmp"));
        ui_trash_name("foto.bmp", taken0, 1, tb, sizeof(tb)); CHECK(!strcmp(tb, "foto.bmp"));
        const char *taken1[1] = { "foto.bmp" };
        ui_trash_name("foto.bmp", taken1, 1, tb, sizeof(tb)); CHECK(!strcmp(tb, "foto (2).bmp"));
        const char *taken2[2] = { "foto.bmp", "foto (2).bmp" };
        ui_trash_name("foto.bmp", taken2, 2, tb, sizeof(tb)); CHECK(!strcmp(tb, "foto (3).bmp"));
        const char *taken3[2] = { "Notizen", "Notizen (2)" };
        ui_trash_name("Notizen", taken3, 2, tb, sizeof(tb)); CHECK(!strcmp(tb, "Notizen (3)"));
        ui_trash_name("Ordnung", NULL, 0, tb, sizeof(tb)); CHECK(!strcmp(tb, "Ordnung"));
        ui_trash_name(".profil", NULL, 0, tb, sizeof(tb)); CHECK(!strcmp(tb, ".profil"));
        ui_trash_name("", NULL, 0, tb, sizeof(tb)); CHECK(!strcmp(tb, "datei"));
        const char *taken4[1] = { "a (2)" };
        ui_trash_name("a", taken4, 1, tb, sizeof(tb)); CHECK(!strcmp(tb, "a"));
        char lname[140];
        memset(lname, 'n', 120);
        memcpy(lname + 120, ".txt", 5);
        char shortn[24];
        ui_trash_name(lname, NULL, 0, shortn, 24);
        CHECK(strlen(shortn) == 23 && strstr(shortn, ".txt") != NULL);
        const char *taken5[1] = { shortn };
        ui_trash_name(lname, taken5, 1, tb, 24);
        CHECK(strlen(tb) <= 23 && strstr(tb, " (2).txt") != NULL);
        ui_trash_name(lname, NULL, 0, tb, sizeof(tb)); CHECK(strlen(tb) == 124);
        ui_trash_name("foto.bmp", NULL, 0, NULL, 8);
        ui_trash_name("foto.bmp", NULL, 0, tb, 0);

        /* ---------- text detection and clipping ---------- */
        const unsigned char t1[] = "Hallo Welt\nZeile 2\tEnde\r\n";
        const unsigned char t2[] = "Bücher: äöüß\n";
        const unsigned char t3[] = { 'a', 'b', 0, 'c', 'd' };
        const unsigned char t4[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j' };
        CHECK(ui_files_is_text(t1, sizeof(t1) - 1));
        CHECK(ui_files_is_text(t2, sizeof(t2) - 1));
        CHECK(ui_files_is_text(NULL, 0));
        CHECK(ui_files_is_text(t3, 0));
        CHECK(!ui_files_is_text(t3, sizeof(t3)));
        CHECK(!ui_files_is_text(t4, sizeof(t4)));
        CHECK(ui_files_is_text((const unsigned char *)"ok", 2));

        char cb[32];
        int cut = 0;
        ui_text_clip("kurz", 4, cb, sizeof(cb), 100, &cut);
        CHECK(!strcmp(cb, "kurz") && cut == 0);
        ui_text_clip("0123456789", 10, cb, sizeof(cb), 4, &cut);
        CHECK(!strcmp(cb, "0123") && cut == 1);
        ui_text_clip("0123456789", 10, cb, 6, 100, &cut);
        CHECK(!strcmp(cb, "01234") && cut == 1);
        ui_text_clip("0123456789", 10, cb, sizeof(cb), 10, &cut);
        CHECK(!strcmp(cb, "0123456789") && cut == 0);
        ui_text_clip("", 0, cb, sizeof(cb), 10, &cut);
        CHECK(!strcmp(cb, "") && cut == 0);
        ui_text_clip(NULL, 5, cb, sizeof(cb), 10, &cut);
        CHECK(!strcmp(cb, "") && cut == 0);
        /* "äö" = C3 A4 C3 B6: a cut after the first byte of "ö" backs off. */
        const char *u8 = "\xc3\xa4\xc3\xb6!";
        ui_text_clip(u8, 5, cb, sizeof(cb), 3, &cut);
        CHECK(!strcmp(cb, "\xc3\xa4") && cut == 1);
        ui_text_clip(u8, 5, cb, sizeof(cb), 4, &cut);
        CHECK(!strcmp(cb, "\xc3\xa4\xc3\xb6") && cut == 1);
        ui_text_clip(u8, 5, cb, sizeof(cb), 2, &cut);
        CHECK(!strcmp(cb, "\xc3\xa4") && cut == 1);
        ui_text_clip(u8, 5, cb, sizeof(cb), 5, &cut);
        CHECK(!strcmp(cb, u8) && cut == 0);
        ui_text_clip("abc", 3, cb, sizeof(cb), 10, NULL);

        /* ---------- image decoding: PPM ---------- */
        /* 2x1 PPM: red, blue. */
        const unsigned char ppm[] = "P6\n# kommentar\n2 1\n255\n"
                                    "\xff\x00\x00\x00\x00\xff";
        UiImage img;
        CHECK(ui_image_decode(ppm, sizeof(ppm) - 1, &img) == 0);
        CHECK(img.w == 2 && img.h == 1 && img.rgb != NULL);
        CHECK(img.rgb[0] == 0xff && img.rgb[1] == 0 && img.rgb[2] == 0);
        CHECK(img.rgb[3] == 0 && img.rgb[4] == 0 && img.rgb[5] == 0xff);
        ui_image_free(&img);
        CHECK(img.rgb == NULL && img.w == 0 && img.h == 0);
        ui_image_free(&img);
        ui_image_free(NULL);
        /* maxval 15 scales to 255: 15 -> 255, 0 -> 0. */
        const unsigned char ppm15[] = "P6 1 1 15\n\x0f\x00\x08";
        CHECK(ui_image_decode(ppm15, sizeof(ppm15) - 1, &img) == 0);
        CHECK(img.w == 1 && img.h == 1 && img.rgb[0] == 0xff && img.rgb[1] == 0);
        CHECK(img.rgb[2] >= 135 && img.rgb[2] <= 137);
        ui_image_free(&img);
        /* Corrupt / short / unsupported PPM data. */
        const unsigned char ppm_short[] = "P6\n2 2\n255\n\xff\x00\x00";
        CHECK(ui_image_decode(ppm_short, sizeof(ppm_short) - 1, &img) == -1 && img.rgb == NULL);
        const unsigned char ppm_bad[] = "P6\n0 1\n255\n";
        CHECK(ui_image_decode(ppm_bad, sizeof(ppm_bad) - 1, &img) == -1);
        const unsigned char ppm_max[] = "P6 1 1 256\n\xff\x00\x00";
        CHECK(ui_image_decode(ppm_max, sizeof(ppm_max) - 1, &img) == -1);
        const unsigned char ppm_text[] = "P3\n1 1\n255\n255 0 0\n";
        CHECK(ui_image_decode(ppm_text, sizeof(ppm_text) - 1, &img) == -1);

        /* ---------- image decoding: BMP ---------- */
        /* 2x2, 24 bpp, bottom-up, rows padded to 4 bytes (2 px * 3 = 6 -> 8).
         * Bottom row stored first: green, white. Top row: red, blue. */
        unsigned char bmp[54 + 16];
        memset(bmp, 0, sizeof(bmp));
        bmp[0] = 'B'; bmp[1] = 'M';
        unsigned char *hdr = bmp;
        hdr[10] = 54;                               /* pixel offset */
        hdr[14] = 40;                               /* BITMAPINFOHEADER */
        hdr[18] = 2; hdr[22] = 2;                   /* width, height (bottom-up) */
        hdr[26] = 1;                                /* planes */
        hdr[28] = 24;                               /* bits per pixel */
        unsigned char *px = bmp + 54;
        /* bottom row (y = 1): green (BGR 0,255,0), white (255,255,255), pad */
        px[0] = 0;   px[1] = 255; px[2] = 0;
        px[3] = 255; px[4] = 255; px[5] = 255;
        /* top row (y = 0): red (BGR 0,0,255), blue (BGR 255,0,0), pad */
        px[8] = 0;   px[9] = 0;   px[10] = 255;
        px[11] = 255; px[12] = 0; px[13] = 0;
        CHECK(ui_image_decode(bmp, sizeof(bmp), &img) == 0);
        CHECK(img.w == 2 && img.h == 2);
        CHECK(img.rgb[0] == 255 && img.rgb[1] == 0 && img.rgb[2] == 0);            /* top-left red */
        CHECK(img.rgb[3] == 0 && img.rgb[4] == 0 && img.rgb[5] == 255);            /* top-right blue */
        CHECK(img.rgb[6] == 0 && img.rgb[7] == 255 && img.rgb[8] == 0);            /* bottom-left green */
        CHECK(img.rgb[9] == 255 && img.rgb[10] == 255 && img.rgb[11] == 255);      /* bottom-right white */
        ui_image_free(&img);
        /* 32-bit top-down (negative height): row 0 is top; pixels B,G,R,X. */
        unsigned char bmp32[54 + 16];
        memset(bmp32, 0, sizeof(bmp32));
        bmp32[0] = 'B'; bmp32[1] = 'M';
        bmp32[10] = 54;
        bmp32[14] = 40;
        bmp32[18] = 1;
        bmp32[22] = (unsigned char)(-2 & 0xff);
        bmp32[23] = 0xff; bmp32[24] = 0xff; bmp32[25] = 0xff;
        bmp32[26] = 1;
        bmp32[28] = 32;
        unsigned char *q = bmp32 + 54;
        q[0] = 10; q[1] = 20; q[2] = 30; q[3] = 0;      /* top: R=30 G=20 B=10 */
        q[4] = 40; q[5] = 50; q[6] = 60; q[7] = 255;    /* bottom: R=60 G=50 B=40 */
        CHECK(ui_image_decode(bmp32, sizeof(bmp32), &img) == 0);
        CHECK(img.w == 1 && img.h == 2);
        CHECK(img.rgb[0] == 30 && img.rgb[1] == 20 && img.rgb[2] == 10);
        CHECK(img.rgb[3] == 60 && img.rgb[4] == 50 && img.rgb[5] == 40);
        ui_image_free(&img);
        /* Truncated BMP and unsupported formats. */
        CHECK(ui_image_decode(bmp, sizeof(bmp) - 5, &img) == -1 && img.rgb == NULL);
        unsigned char badbmp[54];
        memset(badbmp, 0, sizeof(badbmp));
        badbmp[0] = 'B'; badbmp[1] = 'M'; badbmp[10] = 54; badbmp[14] = 40;
        badbmp[18] = 2; badbmp[22] = 2; badbmp[26] = 1; badbmp[28] = 8;
        CHECK(ui_image_decode(badbmp, sizeof(badbmp), &img) == -1);   /* 8 bpp unsupported */
        const unsigned char png[] = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 0 };
        CHECK(ui_image_decode(png, sizeof(png), &img) == -1 && img.rgb == NULL);
        CHECK(ui_image_decode(NULL, 10, &img) == -1);
        CHECK(ui_image_decode(ppm, sizeof(ppm) - 1, NULL) == -1);

        /* ---------- image decoding: PNG ---------- */
        /* 3x2 RGB, row 0 filter Sub, row 1 filter Up, fixed Huffman block. */
        const unsigned char p1[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44,
    0x52, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x02, 0x08, 0x02, 0x00, 0x00, 0x00, 0x12,
    0x16, 0xf1, 0x4d, 0x00, 0x00, 0x00, 0x1d, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0xfc,
    0xcf, 0xc0, 0xf0, 0x9b, 0x4b, 0x84, 0xed, 0xdb, 0x6b, 0x26, 0xc6, 0xff, 0x0c, 0x02, 0x1f,
    0x18, 0xfe, 0xff, 0x67, 0x00, 0x00, 0x4c, 0x82, 0x08, 0x01, 0x82, 0xa1, 0x72, 0xe9, 0x00,
    0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
        };
        const unsigned char p2[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44,
    0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x08, 0x06, 0x00, 0x00, 0x00, 0x72,
    0xb6, 0x0d, 0x24, 0x00, 0x00, 0x00, 0x1d, 0x49, 0x44, 0x41, 0x54, 0x78, 0x01, 0x01, 0x12,
    0x00, 0xed, 0xff, 0x00, 0x0a, 0x14, 0x1e, 0xff, 0x28, 0x32, 0x3c, 0x80, 0x00, 0x46, 0x50,
    0x5a, 0x00, 0x64, 0x6e, 0x78, 0xff, 0x28, 0xe9, 0x05, 0x8b, 0x43, 0x1c, 0x4d, 0x02, 0x00,
    0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
        };
        const unsigned char p3[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44,
    0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x08, 0x03, 0x00, 0x00, 0x00, 0xc3,
    0xfc, 0x8f, 0xb8, 0x00, 0x00, 0x00, 0x06, 0x50, 0x4c, 0x54, 0x45, 0xff, 0x00, 0x00, 0x00,
    0xff, 0x00, 0xd2, 0x87, 0xef, 0x71, 0x00, 0x00, 0x00, 0x0b, 0x49, 0x44, 0x41, 0x54, 0x78,
    0xda, 0x63, 0x60, 0x64, 0x00, 0x00, 0x00, 0x05, 0x00, 0x02, 0x42, 0xc2, 0x44, 0x9f, 0x00,
    0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
        };
        const unsigned char p4[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44,
    0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x08, 0x00, 0x00, 0x00, 0x00, 0xbc,
    0xea, 0xe9, 0xfb, 0x00, 0x00, 0x00, 0x0c, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0x49,
    0x61, 0x9e, 0x06, 0x00, 0x01, 0xdc, 0x01, 0x02, 0x73, 0x3e, 0x1e, 0x10, 0x00, 0x00, 0x00,
    0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
        };
        CHECK(ui_image_decode(p1, sizeof(p1), &img) == 0);
        CHECK(img.w == 3 && img.h == 2 && img.rgb != NULL);
        CHECK(img.rgb[0] == 0xff && img.rgb[1] == 0 && img.rgb[2] == 0);
        CHECK(img.rgb[3] == 0xfa && img.rgb[4] == 0x0a && img.rgb[5] == 0x14);
        CHECK(img.rgb[6] == 0 && img.rgb[7] == 0 && img.rgb[8] == 0xff);
        CHECK(img.rgb[9] == 0 && img.rgb[10] == 0xff && img.rgb[11] == 0);
        CHECK(img.rgb[12] == 0x0a && img.rgb[13] == 0xfa && img.rgb[14] == 0x14);
        CHECK(img.rgb[15] == 0xff && img.rgb[16] == 0xff && img.rgb[17] == 0xff);
        ui_image_free(&img);
        /* 2x2 RGBA in a stored (uncompressed) block; alpha is ignored. */
        CHECK(ui_image_decode(p2, sizeof(p2), &img) == 0);
        CHECK(img.w == 2 && img.h == 2);
        CHECK(img.rgb[0] == 10 && img.rgb[1] == 20 && img.rgb[2] == 30);
        CHECK(img.rgb[3] == 40 && img.rgb[4] == 50 && img.rgb[5] == 60);
        CHECK(img.rgb[6] == 70 && img.rgb[7] == 80 && img.rgb[8] == 90);
        CHECK(img.rgb[9] == 100 && img.rgb[10] == 110 && img.rgb[11] == 120);
        ui_image_free(&img);
        /* 2x1 palette image: index 1 (green), index 0 (red). */
        CHECK(ui_image_decode(p3, sizeof(p3), &img) == 0);
        CHECK(img.w == 2 && img.h == 1);
        CHECK(img.rgb[0] == 0 && img.rgb[1] == 0xff && img.rgb[2] == 0);
        CHECK(img.rgb[3] == 0xff && img.rgb[4] == 0 && img.rgb[5] == 0);
        ui_image_free(&img);
        /* 1x2 grey with Paeth (row 0) and Average (row 1). */
        CHECK(ui_image_decode(p4, sizeof(p4), &img) == 0);
        CHECK(img.w == 1 && img.h == 2);
        CHECK(img.rgb[0] == 100 && img.rgb[1] == 100 && img.rgb[2] == 100);
        CHECK(img.rgb[3] == 200 && img.rgb[4] == 200 && img.rgb[5] == 200);
        ui_image_free(&img);
        /* 24x12 RGB with a dynamic Huffman block and all five row filters. */
        const unsigned char p5[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44,
    0x52, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x0c, 0x08, 0x02, 0x00, 0x00, 0x00, 0xf7,
    0x52, 0xea, 0x22, 0x00, 0x00, 0x00, 0xf7, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0xcd, 0xd0,
    0xa1, 0x6e, 0xc2, 0x50, 0x00, 0x85, 0xe1, 0xd3, 0xb1, 0x21, 0x1a, 0xd4, 0x52, 0xb1, 0x64,
    0x49, 0x15, 0xa2, 0x41, 0x91, 0x0a, 0xd4, 0x55, 0x15, 0x04, 0x45, 0x10, 0xa8, 0xab, 0x10,
    0x27, 0xa8, 0x06, 0x81, 0xba, 0xaa, 0xa2, 0x41, 0x91, 0x0a, 0x54, 0x15, 0x82, 0xa0, 0x48,
    0xc5, 0x54, 0xd5, 0x04, 0x99, 0x5a, 0x8e, 0xae, 0xae, 0xe6, 0x39, 0xc6, 0x9e, 0x81, 0x0a,
    0x92, 0x4f, 0xff, 0xe2, 0x07, 0x00, 0x1f, 0xfd, 0x00, 0x83, 0x10, 0xef, 0x11, 0x3e, 0x62,
    0x84, 0x06, 0xc3, 0x29, 0x46, 0x0b, 0x8c, 0x2d, 0x26, 0x84, 0xd9, 0x20, 0x71, 0x98, 0xe5,
    0x98, 0x17, 0x58, 0x96, 0xb0, 0x27, 0xac, 0x2a, 0xac, 0x6b, 0xa4, 0x57, 0x6c, 0x05, 0xd7,
    0x20, 0x6b, 0xb1, 0xbb, 0x61, 0xef, 0x21, 0xe8, 0xdf, 0x43, 0x8f, 0x7b, 0xb9, 0x87, 0x3a,
    0xd1, 0x43, 0x34, 0x78, 0xf3, 0xfb, 0x8f, 0x7b, 0xfd, 0xef, 0xa1, 0x13, 0x0c, 0x7d, 0x0e,
    0x03, 0x8e, 0x42, 0x8e, 0x23, 0x4e, 0x62, 0x1a, 0xc3, 0x64, 0xca, 0xd9, 0x82, 0x73, 0xcb,
    0x25, 0x69, 0x37, 0x5c, 0x39, 0xae, 0x73, 0xa6, 0x05, 0xb7, 0x25, 0xdd, 0x89, 0x59, 0xc5,
    0x5d, 0xcd, 0xfd, 0x95, 0x07, 0xb1, 0x6c, 0x78, 0x6c, 0x79, 0xbe, 0xf1, 0xe2, 0xc1, 0x0d,
    0x9f, 0x6d, 0xb6, 0xfd, 0x7c, 0xb6, 0xd9, 0x32, 0xbe, 0x92, 0x40, 0xb3, 0x50, 0xf3, 0x48,
    0xcb, 0x58, 0xd6, 0x68, 0x35, 0xd5, 0x7a, 0xa1, 0xd4, 0x6a, 0x4b, 0xb9, 0x8d, 0x32, 0xa7,
    0x5d, 0xae, 0x7d, 0xa1, 0x43, 0xa9, 0xf2, 0xa4, 0x63, 0xa5, 0x73, 0xad, 0xcb, 0x55, 0x5f,
    0x52, 0xdd, 0xe8, 0xbb, 0xd5, 0xcf, 0x4d, 0xbf, 0x1e, 0xda, 0xa4, 0x93, 0xd9, 0x7f, 0x11,
    0x21, 0x69, 0x21, 0x84, 0x2d, 0x2c, 0x7b, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44,
    0xae, 0x42, 0x60, 0x82
        };
        CHECK(ui_image_decode(p5, sizeof(p5), &img) == 0);
        CHECK(img.w == 24 && img.h == 12);
        for (int yy = 0; yy < 12; yy++) {
            for (int xx = 0; xx < 24; xx++) {
                const unsigned char *q = img.rgb + ((size_t)yy * 24 + (size_t)xx) * 3;
                CHECK(q[0] == (unsigned char)(xx * 10) && q[1] == (unsigned char)(yy * 20) &&
                      q[2] == (unsigned char)((xx + yy) * 6));
            }
        }
        ui_image_free(&img);
        /* Broken PNG data is rejected and leaves no image behind. */
        unsigned char png_bad[sizeof(p1)];
        memcpy(png_bad, p1, sizeof(p1));
        png_bad[8 + 8 + 12] = 1;              /* interlace method 1 (Adam7) */
        CHECK(ui_image_decode(png_bad, sizeof(png_bad), &img) == -1 && img.rgb == NULL);
        memcpy(png_bad, p1, sizeof(p1));
        png_bad[8 + 8 + 8] = 16;              /* 16-bit depth is not supported */
        CHECK(ui_image_decode(png_bad, sizeof(png_bad), &img) == -1 && img.rgb == NULL);
        memcpy(png_bad, p1, sizeof(p1));
        png_bad[8 + 8 + 9] = 7;               /* unknown colour type */
        CHECK(ui_image_decode(png_bad, sizeof(png_bad), &img) == -1 && img.rgb == NULL);
        memcpy(png_bad, p1, sizeof(p1));
        png_bad[8 + 25 + 8] = 0x00;           /* broken zlib header in IDAT */
        CHECK(ui_image_decode(png_bad, sizeof(png_bad), &img) == -1 && img.rgb == NULL);
        memcpy(png_bad, p1, sizeof(p1));
        png_bad[8 + 8 + 7] = 0;               /* width 0 */
        CHECK(ui_image_decode(png_bad, sizeof(png_bad), &img) == -1 && img.rgb == NULL);
        memcpy(png_bad, p1, sizeof(p1));
        png_bad[8 + 8 + 4] = 0x7f;            /* huge height: over the limit */
        CHECK(ui_image_decode(png_bad, sizeof(png_bad), &img) == -1 && img.rgb == NULL);
        CHECK(ui_image_decode(p1, sizeof(p1) - 20, &img) == -1 && img.rgb == NULL);

        /* ---------- image fit ---------- */
        /* 4x2 source: columns red, green, blue, white; both rows equal. */
        unsigned char srcpix[4 * 2 * 3];
        for (int row = 0; row < 2; row++) {
            unsigned char *d = srcpix + row * 12;
            d[0] = 255; d[1] = 0; d[2] = 0;
            d[3] = 0; d[4] = 255; d[5] = 0;
            d[6] = 0; d[7] = 0; d[8] = 255;
            d[9] = 255; d[10] = 255; d[11] = 255;
        }
        UiImage si = { 4, 2, srcpix }, fo;
        CHECK(ui_image_fit(&si, 2, 2, &fo) == 0);
        CHECK(fo.w == 2 && fo.h == 1 && fo.rgb != NULL);
        CHECK(fo.rgb[0] == 255 && fo.rgb[1] == 0 && fo.rgb[2] == 0);       /* sample x=0 */
        CHECK(fo.rgb[3] == 0 && fo.rgb[4] == 0 && fo.rgb[5] == 255);       /* sample x=2 */
        ui_image_free(&fo);
        CHECK(ui_image_fit(&si, 2, 4, &fo) == 0 && fo.w == 2 && fo.h == 1);
        ui_image_free(&fo);
        CHECK(ui_image_fit(&si, 8, 8, &fo) == 0);                          /* no upscale */
        CHECK(fo.w == 4 && fo.h == 2 && fo.rgb != srcpix);
        CHECK(!memcmp(fo.rgb, srcpix, sizeof(srcpix)));
        ui_image_free(&fo);
        CHECK(ui_image_fit(&si, 3, 1, &fo) == 0 && fo.w == 2 && fo.h == 1);
        ui_image_free(&fo);
        CHECK(ui_image_fit(&si, 1, 1, &fo) == 0 && fo.w == 1 && fo.h == 1);
        ui_image_free(&fo);
        CHECK(ui_image_fit(NULL, 2, 2, &fo) == -1);
        CHECK(ui_image_fit(&si, 0, 2, &fo) == -1);
        UiImage empty = { 0, 0, NULL };
        CHECK(ui_image_fit(&empty, 2, 2, &fo) == -1);
        CHECK(ui_image_fit(&si, 2, 2, NULL) == -1);
    }

    /* Drag and drop decision (0.1.0-beta.3). */
    {
        char out[256];
        CHECK(ui_dnd_plan("/home/valeos/Bilder", "/home/valeos/Dokumente", 0, out, sizeof(out)) == 1);
        CHECK(!strcmp(out, "/home/valeos/Dokumente"));
        CHECK(ui_dnd_plan("/home/valeos/Bilder", "/home/valeos/Dokumente", 1, out, sizeof(out)) == 2);
        CHECK(ui_dnd_plan("/home/valeos/Bilder", "/home/valeos/Bilder", 0, out, sizeof(out)) == 0);
        CHECK(ui_dnd_plan("/home/valeos/Bilder", "/home/valeos/Bilder", 1, out, sizeof(out)) == 0);
        CHECK(ui_dnd_plan("/home/valeos/Bilder/", "/home/valeos/Bilder", 0, out, sizeof(out)) == 0);
        CHECK(ui_dnd_plan("/home/valeos/Bilder", "/home/valeos/./Bilder/../Bilder", 0, out, sizeof(out)) == 0);
        CHECK(ui_dnd_plan("/home/valeos", "/home/valeos/Bilder", 0, out, sizeof(out)) == 1);
        CHECK(ui_dnd_plan("/home/valeos/Bilder", "/home/valeos/Bilder/Projekte", 0, out, sizeof(out)) == 1);
        CHECK(!strcmp(out, "/home/valeos/Bilder/Projekte"));
        CHECK(ui_dnd_plan(NULL, "/home/valeos", 0, out, sizeof(out)) == -1);
        CHECK(ui_dnd_plan("/home/valeos", NULL, 0, out, sizeof(out)) == -1);
        CHECK(ui_dnd_plan("/home/valeos", "/home/valeos", 0, NULL, sizeof(out)) == -1);
        CHECK(ui_dnd_plan("/home/valeos/Bilder", "/home/valeos/Dokumente", 0, out, 4) == -1);
        CHECK(ui_dnd_plan("", "", 0, out, sizeof(out)) == -1);
        CHECK(ui_dnd_plan("relative/a", "relative/b", 1, out, sizeof(out)) == -1);
    }
