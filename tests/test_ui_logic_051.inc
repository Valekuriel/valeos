/* 0.5.1 checks: clock/date, work area, idle lock, network, update notice,
 * notification centre and password change. Included from test_ui_logic.c. */
    /* ---------- 0.5.1: clock/date, work area, idle lock, network, update ---------- */
    char cf[48];
    CHECK(ui_fmt_clock_ex(9, 5, 7, 0, 0, cf, sizeof(cf)) == 0 && !strcmp(cf, "09:05"));
    CHECK(ui_fmt_clock_ex(9, 5, 7, 0, 1, cf, sizeof(cf)) == 0 && !strcmp(cf, "09:05:07"));
    CHECK(ui_fmt_clock_ex(21, 5, 7, 1, 0, cf, sizeof(cf)) == 0 && !strcmp(cf, "9:05 PM"));
    CHECK(ui_fmt_clock_ex(0, 0, 3, 1, 1, cf, sizeof(cf)) == 0 && !strcmp(cf, "12:00:03 AM"));
    CHECK(ui_fmt_clock_ex(24, 0, 0, 0, 0, cf, sizeof(cf)) == -1);
    CHECK(ui_fmt_clock_ex(1, 60, 0, 0, 0, cf, sizeof(cf)) == -1);
    CHECK(ui_fmt_clock_ex(1, 0, 60, 0, 1, cf, sizeof(cf)) == -1);
    CHECK(!strcmp(ui_weekday_short_lang(1, 0), "Mo") && !strcmp(ui_weekday_short_lang(1, 1), "Mon"));
    CHECK(!strcmp(ui_weekday_short_lang(0, 1), "Sun") && !strcmp(ui_weekday_short_lang(9, 0), "??"));
    CHECK(ui_fmt_date(1, 28, 12, 2026, 0, cf, sizeof(cf)) == 0 && !strcmp(cf, "Mo, 28.12.2026"));
    CHECK(ui_fmt_date(1, 28, 12, 2026, 1, cf, sizeof(cf)) == 0 && !strcmp(cf, "Mon, 28.12.2026"));
    CHECK(ui_fmt_date(8, 28, 12, 2026, 0, cf, sizeof(cf)) == -1);
    CHECK(ui_fmt_date(1, 0, 12, 2026, 0, cf, sizeof(cf)) == -1);
    int wy = 0, wh = 0;
    ui_work_area(800, 0, 30, 48, &wy, &wh);
    CHECK(wy == 30 && wh == 722);
    ui_work_area(800, 1, 30, 48, &wy, &wh);
    CHECK(wy == 78 && wh == 722);
    ui_work_area(800, 0, 30, 48, NULL, NULL);
    CHECK(!ui_idle_expired(1000, 5000, 0));
    CHECK(!ui_idle_expired(1000, 5000, 1));
    CHECK(ui_idle_expired(1000, 61000, 1));
    CHECK(ui_idle_expired(1000, 301000, 5));
    CHECK(!ui_idle_expired(5000, 1000, 1));
    CHECK(ui_net_transition(-1, 1) == 0 && ui_net_transition(-1, 0) == 0);
    CHECK(ui_net_transition(0, 1) == 1 && ui_net_transition(1, 0) == -1);
    CHECK(ui_net_transition(1, 1) == 0 && ui_net_transition(0, 0) == 0);
    char upmsg[128];
    CHECK(ui_update_notice("0.5.0", "0.5.1", upmsg, sizeof(upmsg)) == 1);
    CHECK(!strcmp(upmsg, "ValeOS 0.5.1 ist aktiv (vorher 0.5.0)."));
    CHECK(ui_update_notice("0.5.1", "0.5.1", upmsg, sizeof(upmsg)) == 0 && upmsg[0] == 0);
    CHECK(ui_update_notice("", "0.5.1", upmsg, sizeof(upmsg)) == 0);
    CHECK(ui_update_notice(NULL, "0.5.1", upmsg, sizeof(upmsg)) == 0);

    /* ---------- 0.5.1: notification centre ---------- */
    UiNotifyCenter nc;
    ui_notify_init(&nc);
    CHECK(nc.count == 0 && ui_notify_unread(&nc) == 0 && nc.dnd == 0);
    CHECK(ui_notify_push(&nc, "Fenster", "Fenster geschlossen", "\"Hilfe\" wurde geschlossen.", 0, 620) == 1);
    CHECK(ui_notify_push(&nc, "Anmeldung", "Angemeldet", "Willkommen zurück, valeos.", 1, 621) == 1);
    CHECK(nc.count == 2 && ui_notify_unread(&nc) == 2);
    CHECK(!strcmp(nc.n[0].app, "Anmeldung") && !strcmp(nc.n[1].app, "Fenster")); /* newest first */
    CHECK(nc.n[0].unread == 1 && nc.n[0].kind == 1 && nc.n[0].hhmm == 621);
    CHECK(!strcmp(nc.n[0].title, "Angemeldet") && !strcmp(nc.n[0].body, "Willkommen zurück, valeos."));
    ui_notify_mark_read(&nc, 0);
    CHECK(ui_notify_unread(&nc) == 1);
    ui_notify_mark_read(&nc, 0);          /* already read: no change */
    ui_notify_mark_read(&nc, 99);
    ui_notify_mark_read(NULL, 0);
    CHECK(ui_notify_dismiss(&nc, 1) == 1);
    CHECK(nc.count == 1 && !strcmp(nc.n[0].app, "Anmeldung"));
    CHECK(ui_notify_dismiss(&nc, 5) == -1 && ui_notify_dismiss(NULL, 0) == -1);
    /* Do Not Disturb: the entry is stored, no toast is requested. */
    ui_notify_set_dnd(&nc, 1);
    CHECK(nc.dnd == 1);
    CHECK(ui_notify_push(&nc, "Netzwerk", "Getrennt", "Kein Anschluss.", 0, 622) == 0);
    CHECK(nc.count == 2 && nc.n[0].unread == 1);
    CHECK(ui_notify_unread(&nc) == 1);      /* the read entry stays read */
    ui_notify_set_dnd(&nc, 0);
    CHECK(ui_notify_push(&nc, "Update", "Aktualisiert", "Neu.", 1, 623) == 1);
    ui_notify_clear(&nc);
    CHECK(nc.count == 0 && ui_notify_unread(&nc) == 0 && nc.dnd == 0);
    /* Full list: the oldest entry is dropped. */
    for (int i = 0; i < UI_NOTIFY_MAX + 5; i++) {
        char b[32];
        snprintf(b, sizeof(b), "Nr %d", i);
        ui_notify_push(&nc, "Test", b, "x", 0, 600);
    }
    CHECK(nc.count == UI_NOTIFY_MAX);
    CHECK(!strcmp(nc.n[0].title, "Nr 24") && !strcmp(nc.n[UI_NOTIFY_MAX - 1].title, "Nr 5"));
    CHECK(ui_notify_unread(&nc) == UI_NOTIFY_MAX);
    CHECK(ui_notify_push(NULL, "a", "b", "c", 0, 0) == 0 && ui_notify_unread(NULL) == 0);
    ui_notify_init(NULL);
    ui_notify_clear(NULL);
    ui_notify_set_dnd(NULL, 1);

    /* ---------- 0.5.1: password change ---------- */
    rec[0] = 0;
    CHECK(ui_password_make_record("nacht", "0123456789abcdef", rec, sizeof(rec)) == 0);
    CHECK(ui_password_change_check(rec, "falsch", "neu51", "neu51") == UI_PWCHANGE_OLD_WRONG);
    CHECK(ui_password_change_check(rec, "", "neu51", "neu51") == UI_PWCHANGE_OLD_WRONG);
    CHECK(ui_password_change_check(rec, "nacht", "neu51", "neu52") == UI_PWCHANGE_MISMATCH);
    CHECK(ui_password_change_check(rec, "nacht", "abc", "abc") == UI_PWCHANGE_INVALID);
    CHECK(ui_password_change_check(rec, "nacht", "mit leer", "mit leer") == UI_PWCHANGE_INVALID);
    CHECK(ui_password_change_check(rec, "nacht", "nacht", "nacht") == UI_PWCHANGE_SAME);
    CHECK(ui_password_change_check(rec, "nacht", "neu51", "neu51") == UI_PWCHANGE_OK);
    CHECK(ui_password_change_check("kaputt", "nacht", "neu51", "neu51") == UI_PWCHANGE_NO_RECORD);
    CHECK(ui_password_change_check(NULL, "nacht", "neu51", "neu51") == UI_PWCHANGE_NO_RECORD);
    CHECK(ui_password_change_check(rec, "nacht", NULL, NULL) == UI_PWCHANGE_MISMATCH);
