/* 0.1.0-beta.21: update check default on (check only), calendar month step.
 * Included from test_ui_logic.c. */

    printf("0.1.0-beta.21 fixes and calendar step tests...\n");
    {
        /* Update check is on by default: it only asks GitHub; installing an
         * update still needs a click. The other contacts stay off. */
        UiSettings d;
        ui_settings_default(&d);
        CHECK(d.update_check == 1);
        CHECK(d.update_channel == 1);
        CHECK(d.net_services == 0 && d.telemetry == 0 && d.store_online == 0);
        CHECK(ui_settings_parse("update_check=0\n", &d) == 0 && d.update_check == 0);
        char dfmt[384];
        ui_settings_default(&d);
        ui_settings_format(&d, dfmt, sizeof(dfmt));
        CHECK(strstr(dfmt, "update_check=1\n") != NULL);
        CHECK(strstr(dfmt, "update_channel=1\n") != NULL);
        CHECK(strstr(dfmt, "telemetry=0\n") != NULL);

        /* Calendar month step: forward, backward, year wrap, leap year. */
        int y = 0, m = 0;
        CHECK(ui_cal_month_step(2026, 12, 1, &y, &m) == 0 && y == 2027 && m == 1);
        CHECK(ui_cal_month_step(2026, 1, -1, &y, &m) == 0 && y == 2025 && m == 12);
        CHECK(ui_cal_month_step(2026, 6, 0, &y, &m) == 0 && y == 2026 && m == 6);
        CHECK(ui_cal_month_step(2024, 2, 1, &y, &m) == 0 && y == 2024 && m == 3);
        CHECK(ui_cal_month_step(2024, 1, 12, &y, &m) == 0 && y == 2025 && m == 1);
        CHECK(ui_cal_month_step(2026, 1, -13, &y, &m) == 0 && y == 2024 && m == 12);
        /* Round trip over 48 months stays inside valid months. */
        y = 2026; m = 1;
        for (int i = 0; i < 48; i++) {
            int ay = y, am = m;
            CHECK(ui_cal_month_step(y, m, 1, &y, &m) == 0);
            CHECK(y > 0 && m >= 1 && m <= 12);
            CHECK(ui_cal_month_step(y, m, -1, &y, &m) == 0 && y == ay && m == am);
        }
        /* Invalid input is rejected and leaves the outputs untouched. */
        int oy = 77, om = 88;
        CHECK(ui_cal_month_step(2026, 0, 1, &oy, &om) == -1 && oy == 77 && om == 88);
        CHECK(ui_cal_month_step(2026, 13, 1, &oy, &om) == -1);
        CHECK(ui_cal_month_step(0, 5, 1, &oy, &om) == -1);
        CHECK(ui_cal_month_step(2026, 1, -30000, &oy, &om) == -1);
        CHECK(ui_cal_month_step(9999, 12, 1, &oy, &om) == -1);
        /* NULL outputs are allowed. */
        CHECK(ui_cal_month_step(2026, 12, 1, NULL, NULL) == 0);
    }
    {
        /* Screenshot filename and framebuffer conversion. */
        setenv("TZ", "UTC", 1);
        tzset();
        char name[64];
        CHECK(ui_screenshot_name(0, name, sizeof(name)) == 0 &&
              !strcmp(name, "Bildschirmfoto-19700101-000000.ppm"));
        CHECK(ui_screenshot_name(1767268800L, name, sizeof(name)) == 0 &&
              !strcmp(name, "Bildschirmfoto-20260101-120000.ppm"));
        CHECK(ui_screenshot_name(0, name, 10) == -1 && name[0] == 0);
        CHECK(ui_screenshot_name(0, NULL, 64) == -1);
        CHECK(ui_screenshot_name(0, name, 0) == -1);

        /* 32 bpp XRGB8888 (little endian), stride wider than one row. */
        uint8_t fb32[2 * 16];
        memset(fb32, 0xEE, sizeof(fb32));
        const uint8_t p32[4] = { 0x33, 0x22, 0x11, 0xFF };   /* 0xFF112233 */
        const uint8_t p32b[4] = { 0xAA, 0xBB, 0xCC, 0xFF };  /* 0xFFCCBBAA */
        memcpy(fb32 + 0, p32, 4);
        memcpy(fb32 + 4, p32b, 4);
        memcpy(fb32 + 16 + 0, p32b, 4);
        memcpy(fb32 + 16 + 4, p32, 4);
        uint8_t rgb[2 * 2 * 3];
        memset(rgb, 0, sizeof(rgb));
        CHECK(ui_fb_to_rgb(fb32, 2, 2, 16, 32, 16, 8, 0, 8, 8, 8, rgb) == 0);
        CHECK(rgb[0] == 0x11 && rgb[1] == 0x22 && rgb[2] == 0x33);
        CHECK(rgb[3] == 0xCC && rgb[4] == 0xBB && rgb[5] == 0xAA);
        CHECK(rgb[6] == 0xCC && rgb[7] == 0xBB && rgb[8] == 0xAA);
        CHECK(rgb[9] == 0x11 && rgb[10] == 0x22 && rgb[11] == 0x33);
        /* Stride shorter than one row is rejected. */
        CHECK(ui_fb_to_rgb(fb32, 2, 2, 4, 32, 16, 8, 0, 8, 8, 8, rgb) == -1);

        /* 16 bpp RGB565: red, green, blue, white. */
        uint8_t fb16[4 * 2];
        uint16_t px16[4] = { 0xF800, 0x07E0, 0x001F, 0xFFFF };
        for (int i = 0; i < 4; i++) {
            fb16[i * 2] = (uint8_t)(px16[i] & 0xff);
            fb16[i * 2 + 1] = (uint8_t)(px16[i] >> 8);
        }
        uint8_t rgb16[4 * 3];
        CHECK(ui_fb_to_rgb(fb16, 4, 1, 8, 16, 11, 5, 0, 5, 6, 5, rgb16) == 0);
        CHECK(rgb16[0] == 255 && rgb16[1] == 0 && rgb16[2] == 0);
        CHECK(rgb16[3] == 0 && rgb16[4] == 255 && rgb16[5] == 0);
        CHECK(rgb16[6] == 0 && rgb16[7] == 0 && rgb16[8] == 255);
        CHECK(rgb16[9] == 255 && rgb16[10] == 255 && rgb16[11] == 255);

        /* 24 bpp BGR. */
        uint8_t fb24[3] = { 0x33, 0x22, 0x11 };
        uint8_t rgb24[3];
        CHECK(ui_fb_to_rgb(fb24, 1, 1, 3, 24, 16, 8, 0, 8, 8, 8, rgb24) == 0);
        CHECK(rgb24[0] == 0x11 && rgb24[1] == 0x22 && rgb24[2] == 0x33);

        /* Bad arguments are rejected. */
        CHECK(ui_fb_to_rgb(NULL, 1, 1, 4, 32, 16, 8, 0, 8, 8, 8, rgb24) == -1);
        CHECK(ui_fb_to_rgb(fb32, 0, 1, 4, 32, 16, 8, 0, 8, 8, 8, rgb24) == -1);
        CHECK(ui_fb_to_rgb(fb32, 1, 1, 4, 8, 0, 0, 0, 8, 8, 8, rgb24) == -1);
        CHECK(ui_fb_to_rgb(fb32, 1, 1, 4, 32, 30, 8, 0, 8, 8, 8, rgb24) == -1);
        CHECK(ui_fb_to_rgb(fb32, 1, 1, 4, 32, 16, 8, 0, 0, 8, 8, rgb24) == -1);
        CHECK(ui_fb_to_rgb(fb32, 1, 1, 4, 32, 16, 8, 0, 8, 8, 8, NULL) == -1);
    }
