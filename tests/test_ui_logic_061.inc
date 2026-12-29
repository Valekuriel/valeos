/* 0.1.0-beta.12 checks: top bar logic (network text, signal bars, volume and
 * mute, calendar month math, new settings keys). Included from
 * test_ui_logic.c. */
    printf("0.1.0-beta.12 top bar, calendar and volume tests...\n");
    {
        char b[80];

        /* Signal bars: 0..4 for quality 0..100. */
        CHECK(ui_net_signal_bars(-5) == 0);
        CHECK(ui_net_signal_bars(0) == 0);
        CHECK(ui_net_signal_bars(1) == 1);
        CHECK(ui_net_signal_bars(24) == 1);
        CHECK(ui_net_signal_bars(25) == 2);
        CHECK(ui_net_signal_bars(49) == 2);
        CHECK(ui_net_signal_bars(50) == 3);
        CHECK(ui_net_signal_bars(74) == 3);
        CHECK(ui_net_signal_bars(75) == 4);
        CHECK(ui_net_signal_bars(100) == 4);
        CHECK(ui_net_signal_bars(250) == 4);

        /* Network line and hint in German and English. */
        UiNetInfo n;
        memset(&n, 0, sizeof(n));
        n.kind = UI_NET_NONE;
        n.enabled = 1;
        n.signal = -1;
        ui_net_line(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "Kein Netz"));
        ui_net_line(&n, 1, b, sizeof(b));
        CHECK(!strcmp(b, "No network"));
        ui_net_hint(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "Kein Netzwerkanschluss gefunden"));
        ui_net_hint(&n, 1, b, sizeof(b));
        CHECK(!strcmp(b, "No network interface found"));

        /* LAN: connected, disconnected, switched off. */
        n.kind = UI_NET_LAN;
        snprintf(n.iface, sizeof(n.iface), "eth0");
        n.up = 1;
        ui_net_line(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "LAN verbunden"));
        ui_net_line(&n, 1, b, sizeof(b));
        CHECK(!strcmp(b, "LAN connected"));
        ui_net_hint(&n, 0, b, sizeof(b));
        CHECK(b[0] == 0);
        n.up = 0;
        ui_net_line(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "LAN getrennt"));
        ui_net_line(&n, 1, b, sizeof(b));
        CHECK(!strcmp(b, "LAN disconnected"));
        ui_net_hint(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "Kein Kabel angeschlossen"));
        ui_net_hint(&n, 1, b, sizeof(b));
        CHECK(!strcmp(b, "No cable connected"));
        n.up = 1;
        n.enabled = 0;
        ui_net_line(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "Netz aus"));
        ui_net_line(&n, 1, b, sizeof(b));
        CHECK(!strcmp(b, "Network off"));
        ui_net_hint(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "Verbindung ist ausgeschaltet."));
        ui_net_hint(&n, 1, b, sizeof(b));
        CHECK(!strcmp(b, "Connection is switched off."));

        /* Wi-Fi: name and signal, without name, disconnected, signal clamped. */
        n.kind = UI_NET_WIFI;
        n.enabled = 1;
        n.up = 1;
        n.signal = 80;
        snprintf(n.iface, sizeof(n.iface), "wlan0");
        snprintf(n.ssid, sizeof(n.ssid), "Heimat");
        ui_net_line(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "WLAN Heimat 80%"));
        ui_net_line(&n, 1, b, sizeof(b));
        CHECK(!strcmp(b, "WLAN Heimat 80%"));
        ui_net_hint(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "Signal 80%"));
        n.signal = 140;
        ui_net_line(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "WLAN Heimat 100%"));
        n.signal = 55;
        n.ssid[0] = 0;
        ui_net_line(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "WLAN 55%"));
        n.signal = -1;
        ui_net_line(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "WLAN 0%"));
        n.up = 0;
        n.signal = 40;
        snprintf(n.ssid, sizeof(n.ssid), "Heimat");
        ui_net_line(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "WLAN getrennt"));
        ui_net_line(&n, 1, b, sizeof(b));
        CHECK(!strcmp(b, "Wi-Fi disconnected"));
        ui_net_hint(&n, 0, b, sizeof(b));
        CHECK(!strcmp(b, "Nicht verbunden"));
        ui_net_hint(&n, 1, b, sizeof(b));
        CHECK(!strcmp(b, "Not connected"));
        /* NULL and tiny buffers never crash or overflow. */
        ui_net_line(NULL, 0, b, sizeof(b));
        CHECK(!strcmp(b, "Kein Netz"));
        ui_net_hint(NULL, 1, b, sizeof(b));
        CHECK(!strcmp(b, "No network interface found"));
        char tiny[4];
        ui_net_line(&n, 0, tiny, sizeof(tiny));
        CHECK(tiny[sizeof(tiny) - 1] == 0 && strlen(tiny) == 3);
        tiny[0] = 'x';
        ui_net_hint(&n, 0, tiny, sizeof(tiny));
        CHECK(tiny[sizeof(tiny) - 1] == 0);
        ui_net_line(&n, 0, NULL, 10);
        ui_net_line(&n, 0, b, 0);

        /* Volume with mute: mute wins, values clamped. */
        CHECK(ui_volume_effective(60, 0) == 60);
        CHECK(ui_volume_effective(60, 1) == 0);
        CHECK(ui_volume_effective(0, 0) == 0);
        CHECK(ui_volume_effective(100, 0) == 100);
        CHECK(ui_volume_effective(-20, 0) == 0);
        CHECK(ui_volume_effective(180, 0) == 100);
        CHECK(ui_volume_effective(180, 1) == 0);

        /* Calendar month lengths, leap years and first weekday (Monday = 0). */
        CHECK(ui_cal_days_in_month(2026, 1) == 31);
        CHECK(ui_cal_days_in_month(2026, 2) == 28);
        CHECK(ui_cal_days_in_month(2024, 2) == 29);
        CHECK(ui_cal_days_in_month(2000, 2) == 29);
        CHECK(ui_cal_days_in_month(1900, 2) == 28);
        CHECK(ui_cal_days_in_month(2026, 4) == 30);
        CHECK(ui_cal_days_in_month(2026, 12) == 31);
        CHECK(ui_cal_days_in_month(2026, 0) == 0);
        CHECK(ui_cal_days_in_month(2026, 13) == 0);
        /* 1 January 2026 is a Thursday (Monday = 0 -> 3). */
        CHECK(ui_cal_first_weekday(2026, 1) == 3);
        /* 1 February 2026 is a Sunday (6); 1 December 2026 a Tuesday (1). */
        CHECK(ui_cal_first_weekday(2026, 2) == 6);
        CHECK(ui_cal_first_weekday(2026, 12) == 1);
        /* 1 February 2024 was a Thursday (3). */
        CHECK(ui_cal_first_weekday(2024, 2) == 3);
        /* 1 January 2000 was a Saturday (5); 1 March 2024 a Friday (4). */
        CHECK(ui_cal_first_weekday(2000, 1) == 5);
        CHECK(ui_cal_first_weekday(2024, 3) == 4);
        /* Every month starts on Monday..Sunday and fits six weeks. */
        for (int y = 2020; y <= 2030; y++) {
            for (int m = 1; m <= 12; m++) {
                int f = ui_cal_first_weekday(y, m);
                int d = ui_cal_days_in_month(y, m);
                CHECK(f >= 0 && f <= 6);
                CHECK(d >= 28 && d <= 31);
                CHECK((f + d + 6) / 7 <= 6);
            }
        }
        CHECK(ui_cal_first_weekday(2026, 0) == 0);
        CHECK(ui_cal_first_weekday(2026, 13) == 0);

        /* Month names. */
        CHECK(!strcmp(ui_month_name(1, 0), "Januar"));
        CHECK(!strcmp(ui_month_name(3, 0), "März"));
        CHECK(!strcmp(ui_month_name(12, 0), "Dezember"));
        CHECK(!strcmp(ui_month_name(1, 1), "January"));
        CHECK(!strcmp(ui_month_name(3, 1), "March"));
        CHECK(!strcmp(ui_month_name(12, 1), "December"));
        CHECK(!strcmp(ui_month_name(0, 0), ""));
        CHECK(!strcmp(ui_month_name(13, 1), ""));

        /* New settings keys: defaults, round trip, defaults for old files. */
        UiSettings s;
        ui_settings_default(&s);
        CHECK(s.muted == 0 && s.net_on == 1);
        CHECK(ui_settings_parse("volume=45\nmuted=1\nnet_on=0\n", &s) == 0);
        CHECK(s.volume == 45 && s.muted == 1 && s.net_on == 0);
        CHECK(ui_settings_parse("muted=7\nnet_on=0\n", &s) == 0);
        CHECK(s.muted == 1 && s.net_on == 0);
        CHECK(ui_settings_parse("volume=30\n", &s) == 0);
        CHECK(s.muted == 0 && s.net_on == 1);
        char fmt[384];
        s.volume = 45;
        s.muted = 1;
        s.net_on = 0;
        ui_settings_format(&s, fmt, sizeof(fmt));
        CHECK(strstr(fmt, "volume=45\nmuted=1\nnet_on=0\n") != NULL);
        CHECK(ui_settings_parse(fmt, &s) == 0);
        CHECK(s.volume == 45 && s.muted == 1 && s.net_on == 0);
        s.muted = 9;
        s.net_on = 0;
        ui_settings_format(&s, fmt, sizeof(fmt));
        CHECK(strstr(fmt, "muted=1\nnet_on=0\n") != NULL);
    }
