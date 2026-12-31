    /* Network settings area: script protocol, status text and password rules. */
    {
        UiNetStatus st;
        UiNetInfo ni;
        UiWifiNet nets[4];
        char saved[4][UI_NET_SSID_MAX];
        char out[256], code[32];

        CHECK(ui_net_status_parse(NULL, &st) == 0 && st.wifi_enabled == 1 && st.wifi_signal == -1 &&
              !strcmp(st.lan_method, "none") && !st.wifi_present && !st.lan_up);
        CHECK(ui_net_status_parse("", NULL) == 0);
        const char *status =
            "wifi_present=1\nwifi_enabled=1\nwifi_iface=wlan0\nwifi_connected=1\n"
            "wifi_ssid=Heimnetz\nwifi_signal=78\nlan_iface=eth0\nlan_up=1\n"
            "lan_ip=10.0.2.15\nlan_method=dhcp\nunknown_key=7\n\n";
        CHECK(ui_net_status_parse(status, &st) == 10);
        CHECK(st.wifi_present && st.wifi_enabled && st.wifi_connected && st.fields == 10);
        CHECK(!strcmp(st.wifi_iface, "wlan0") && !strcmp(st.wifi_ssid, "Heimnetz") && st.wifi_signal == 78);
        CHECK(!strcmp(st.lan_iface, "eth0") && st.lan_up && !strcmp(st.lan_ip, "10.0.2.15") &&
              !strcmp(st.lan_method, "dhcp"));
        CHECK(ui_net_status_parse("wifi_signal=180\nlan_method=weird\n", &st) == 2 &&
              st.wifi_signal == 100 && !strcmp(st.lan_method, "none"));
        CHECK(ui_net_status_parse("wifi_signal=abc\nlan_up=0\n", &st) == 2 && st.wifi_signal == -1 && !st.lan_up);
        CHECK(ui_net_status_parse("ERR\tno_wifi\ttext\n", &st) == 0 && st.fields == 0);

        const char *scan =
            "SAVED\tHeimnetz\nSAVED\tBuro\nSAVED\tHeimnetz\nSAVED\t\n"
            "NET\tHeimnetz\t40\t1\t1\t0\n"
            "NET\tGast\t55\t0\t0\t0\n"
            "NET\tHeimnetz\t78\t1\t0\t1\n"
            "NET\t\t90\t0\t0\t0\n"
            "NET\tZuWenig\n"
            "NET\tGast\tabc\t0\t0\t0\n"
            "GARBAGE\n";
        int nn = ui_net_scan_parse(scan, nets, 4);
        CHECK(nn == 2);
        CHECK(!strcmp(nets[0].ssid, "Heimnetz") && nets[0].signal == 78 && nets[0].secure == 1 &&
              nets[0].saved == 1 && nets[0].connected == 1);
        CHECK(!strcmp(nets[1].ssid, "Gast") && nets[1].signal == 55 && nets[1].secure == 0 &&
              !nets[1].saved && !nets[1].connected);
        CHECK(ui_net_scan_parse(scan, nets, 1) == 1 && !strcmp(nets[0].ssid, "Heimnetz"));
        CHECK(ui_net_scan_parse(NULL, nets, 4) == 0 && ui_net_scan_parse(scan, NULL, 4) == 0 &&
              ui_net_scan_parse(scan, nets, 0) == 0);
        int ns = ui_net_saved_parse(scan, saved, 4);
        CHECK(ns == 2 && !strcmp(saved[0], "Heimnetz") && !strcmp(saved[1], "Buro"));
        CHECK(ui_net_saved_parse(scan, saved, 1) == 1 && !strcmp(saved[0], "Heimnetz"));
        CHECK(ui_net_saved_parse(NULL, saved, 4) == 0 && ui_net_saved_parse(scan, NULL, 4) == 0);

        ui_net_reply_error("wifi_present=1\nERR\tauth_failed\tmore words\nERR\tdhcp_failed\n", code, sizeof(code));
        CHECK(!strcmp(code, "auth_failed"));
        ui_net_reply_error("OK\n", code, sizeof(code));
        CHECK(code[0] == 0);
        ui_net_reply_error(NULL, code, sizeof(code));
        CHECK(code[0] == 0);
        ui_net_reply_error("ERR\tno_wifi\n", NULL, 0);
        ui_net_reply_error("ERR\tno_wifi\n", code, 3);
        CHECK(!strcmp(code, "no"));

        ui_net_error_text("no_wifi", 0, out, sizeof(out));
        CHECK(strstr(out, "Kein WLAN-Modul") != NULL);
        ui_net_error_text("no_wifi", 1, out, sizeof(out));
        CHECK(strstr(out, "No Wi-Fi module") != NULL);
        ui_net_error_text("wifi_off", 0, out, sizeof(out));
        CHECK(strstr(out, "ausgeschaltet") != NULL);
        ui_net_error_text("auth_failed", 0, out, sizeof(out));
        CHECK(strstr(out, "Anmeldung fehlgeschlagen") != NULL && strstr(out, "Passwort") != NULL);
        ui_net_error_text("auth_failed", 1, out, sizeof(out));
        CHECK(strstr(out, "Connection failed") != NULL);
        ui_net_error_text("bad_password", 0, out, sizeof(out));
        CHECK(strstr(out, "8 bis 63") != NULL);
        ui_net_error_text("dhcp_failed", 0, out, sizeof(out));
        CHECK(strstr(out, "DHCP") != NULL);
        ui_net_error_text("missing_tools", 0, out, sizeof(out));
        CHECK(strstr(out, "wpa_supplicant") != NULL);
        ui_net_error_text("scan_failed", 0, out, sizeof(out));
        CHECK(strstr(out, "WLAN-Suche") != NULL);
        ui_net_error_text("forget_failed", 0, out, sizeof(out));
        CHECK(strstr(out, "vergessen") != NULL);
        ui_net_error_text("", 0, out, sizeof(out));
        CHECK(strstr(out, "fehlgeschlagen") != NULL);
        ui_net_error_text("something_else", 0, out, sizeof(out));
        CHECK(strstr(out, "something_else") != NULL);
        ui_net_error_text(NULL, 1, out, sizeof(out));
        CHECK(strstr(out, "Operation failed") != NULL);
        ui_net_error_text("no_wifi", 0, NULL, 0);

        memset(&st, 0, sizeof(st));
        snprintf(st.lan_method, sizeof(st.lan_method), "none");
        ui_net_lan_line(&st, 0, out, sizeof(out));
        CHECK(strstr(out, "Kein LAN-Adapter") != NULL);
        snprintf(st.lan_iface, sizeof(st.lan_iface), "eth0");
        ui_net_lan_line(&st, 0, out, sizeof(out));
        CHECK(strstr(out, "Getrennt") != NULL && strstr(out, "Kabel") != NULL);
        ui_net_lan_line(&st, 1, out, sizeof(out));
        CHECK(strstr(out, "disconnected") != NULL && strstr(out, "cable") != NULL);
        st.lan_up = 1;
        snprintf(st.lan_ip, sizeof(st.lan_ip), "10.0.2.15");
        snprintf(st.lan_method, sizeof(st.lan_method), "dhcp");
        ui_net_lan_line(&st, 0, out, sizeof(out));
        CHECK(!strcmp(out, "LAN (Kabel) · DHCP · IP 10.0.2.15"));
        ui_net_lan_line(&st, 1, out, sizeof(out));
        CHECK(!strcmp(out, "LAN (cable) · DHCP · IP 10.0.2.15"));
        snprintf(st.lan_method, sizeof(st.lan_method), "static");
        ui_net_lan_line(&st, 0, out, sizeof(out));
        CHECK(strstr(out, "Statisch") != NULL && strstr(out, "IP 10.0.2.15") != NULL);
        ui_net_lan_line(&st, 1, out, sizeof(out));
        CHECK(strstr(out, "static") != NULL);
        snprintf(st.lan_method, sizeof(st.lan_method), "weird");
        ui_net_lan_line(&st, 0, out, sizeof(out));
        CHECK(strstr(out, "unbekannt") != NULL);
        ui_net_lan_line(NULL, 0, out, sizeof(out));
        CHECK(strstr(out, "Kein LAN-Adapter") != NULL);
        ui_net_lan_line(&st, 0, NULL, 0);

        memset(&st, 0, sizeof(st));
        st.wifi_signal = -1;
        ui_net_wifi_line(&st, 0, out, sizeof(out));
        CHECK(strstr(out, "Kein WLAN-Modul") != NULL);
        st.wifi_present = 1;
        st.wifi_enabled = 0;
        ui_net_wifi_line(&st, 0, out, sizeof(out));
        CHECK(strstr(out, "ausgeschaltet") != NULL);
        st.wifi_enabled = 1;
        ui_net_wifi_line(&st, 0, out, sizeof(out));
        CHECK(!strcmp(out, "WLAN getrennt"));
        st.wifi_connected = 1;
        snprintf(st.wifi_ssid, sizeof(st.wifi_ssid), "Heimnetz");
        st.wifi_signal = 78;
        ui_net_wifi_line(&st, 0, out, sizeof(out));
        CHECK(!strcmp(out, "Verbunden mit Heimnetz (78 %)"));
        ui_net_wifi_line(&st, 1, out, sizeof(out));
        CHECK(!strcmp(out, "Connected to Heimnetz (78%)"));
        ui_net_wifi_line(NULL, 1, out, sizeof(out));
        CHECK(strstr(out, "No Wi-Fi module") != NULL);
        ui_net_wifi_line(&st, 0, NULL, 0);

        CHECK(ui_net_password_check("", 1) == 1);
        CHECK(ui_net_password_check("", 0) == 0);
        CHECK(ui_net_password_check("kurz", 1) == 1);
        CHECK(ui_net_password_check("geheim12", 1) == 0);
        CHECK(ui_net_password_check("1234567890123456789012345678901234567890123456789012345678901234", 1) == 2);
        CHECK(ui_net_password_check("geheim\t12", 1) == 3);
        CHECK(ui_net_password_check("geheim\n12", 1) == 3);
        CHECK(ui_net_password_check(NULL, 0) == 0);

        ui_net_status_apply(NULL, 1, &ni);
        CHECK(ni.kind == UI_NET_NONE && ni.enabled == 1 && ni.signal == -1);
        ui_net_status_apply(NULL, 0, NULL);
        memset(&st, 0, sizeof(st));
        st.wifi_present = 1; st.wifi_enabled = 1; st.wifi_connected = 1;
        snprintf(st.wifi_iface, sizeof(st.wifi_iface), "wlan0");
        snprintf(st.wifi_ssid, sizeof(st.wifi_ssid), "Heimnetz");
        st.wifi_signal = 78;
        snprintf(st.lan_iface, sizeof(st.lan_iface), "eth0"); st.lan_up = 1;
        snprintf(st.lan_ip, sizeof(st.lan_ip), "10.0.2.15");
        ui_net_status_apply(&st, 1, &ni);
        CHECK(ni.kind == UI_NET_WIFI && ni.enabled && ni.up && ni.signal == 78 &&
              !strcmp(ni.ssid, "Heimnetz") && !strcmp(ni.iface, "wlan0"));
        ui_net_status_apply(&st, 0, &ni);
        CHECK(ni.kind == UI_NET_WIFI && !ni.enabled);
        st.wifi_connected = 0;
        ui_net_status_apply(&st, 1, &ni);
        CHECK(ni.kind == UI_NET_LAN && ni.up && !strcmp(ni.iface, "eth0") && ni.signal == -1);
        st.lan_up = 0;
        ui_net_status_apply(&st, 1, &ni);
        CHECK(ni.kind == UI_NET_WIFI && !ni.up);
        st.wifi_present = 0; st.wifi_iface[0] = 0;
        ui_net_status_apply(&st, 1, &ni);
        CHECK(ni.kind == UI_NET_LAN && !ni.up);
        st.lan_iface[0] = 0;
        ui_net_status_apply(&st, 1, &ni);
        CHECK(ni.kind == UI_NET_NONE);
    }
