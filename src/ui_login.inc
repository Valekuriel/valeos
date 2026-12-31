/* ---------- lock and login screen ----------
 * Included from ui.c after ui_shell.inc. The password comes from
 * /etc/valeos/login.conf (written by the installer as a salted hash).
 * Click, Enter and Esc alone no longer release the screen. */
static lv_obj_t *lock_clock_lbl, *lock_date_lbl, *lock_title_lbl, *lock_ta, *lock_msg_box, *lock_msg_lbl, *lock_hint_lbl;
static int lock_login_mode = 0;
static UiLockout lock_state;

static void lock_submit_cb(lv_event_t *e) {
    (void)e;
    lock_submit();
}

static void lock_ta_cb(lv_event_t *e) {
    (void)e;
    if (!lock_active_flag || !lock_ta) return;
    focus_clear();
    kb_focus = lock_ta;
}

static int lock_is_active(void) { return lock_active_flag; }

static void lock_update_focus(void) {
    kb_focus = lock_ta;
}

static void lock_clear_msg(void) {
    if (lock_msg_box) lv_obj_add_flag(lock_msg_box, LV_OBJ_FLAG_HIDDEN);
}

static void lock_set_msg(const char *msg, int error) {
    if (!lock_msg_box || !lock_msg_lbl) return;
    if (!msg || !msg[0]) { lock_clear_msg(); return; }
    set_style(lock_msg_box, error ? PAL_ERR_BG : C_PANEL, error ? C_RED : C_AMBER, 2);
    lv_label_set_text(lock_msg_lbl, msg);
    lv_obj_clear_flag(lock_msg_box, LV_OBJ_FLAG_HIDDEN);
}

static void lock_clear_pw(void) {
    if (lock_ta) lv_textarea_set_text(lock_ta, "");
}

static void lock_typed(void) {
    if (!lock_active_flag) return;
    if (!ui_lockout_is_locked(&lock_state, ui_mono_ms())) lock_clear_msg();
}

static int lock_read_conf(char *buf, size_t n) {
    FILE *f = fopen(login_conf_path(), "r");
    if (!f) return -1;
    size_t r = fread(buf, 1, n - 1, f);
    fclose(f);
    buf[r] = 0;
    return 0;
}

static void lock_build(void) {
    lock_overlay = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(lock_overlay, 0, 0);
    lv_obj_set_size(lock_overlay, W, H);
    set_style(lock_overlay, C_BG, C_BG, 0);
    lv_obj_clear_flag(lock_overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(lock_overlay, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *bar = lv_obj_create(lock_overlay);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, W, 4);
    set_style(bar, C_AMBER, C_AMBER, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *brand = make_label(lock_overlay, "VALEOS", 0, 40, W, 0, C_AMBER, &valeos_font_16);
    lv_obj_set_style_text_align(brand, LV_TEXT_ALIGN_CENTER, 0);
    lock_clock_lbl = make_label(lock_overlay, "--:--", 0, H / 2 - 180, W, 0, C_TEXT, &valeos_font_28);
    lv_obj_set_style_text_align(lock_clock_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lock_date_lbl = make_label(lock_overlay, "", 0, H / 2 - 128, W, 0, C_MUTED, &valeos_font_20);
    lv_obj_set_style_text_align(lock_date_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lock_title_lbl = make_label(lock_overlay, "Gesperrt", 0, H / 2 - 78, W, 0, C_TEXT, &valeos_font_24);
    lv_obj_set_style_text_align(lock_title_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lock_ta = lv_textarea_create(lock_overlay);
    lv_obj_set_pos(lock_ta, W / 2 - 180, H / 2 - 22);
    lv_obj_set_size(lock_ta, 360, 48);
    set_style(lock_ta, C_BG, C_AMBER, 2);
    lv_obj_set_style_pad_left(lock_ta, 14, 0);
    lv_obj_set_style_pad_top(lock_ta, 11, 0);
    lv_obj_set_style_text_color(lock_ta, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(lock_ta, &valeos_font_16, 0);
    lv_obj_set_style_text_color(lock_ta, lv_color_hex(C_MUTED), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_textarea_set_one_line(lock_ta, true);
    lv_textarea_set_max_length(lock_ta, UI_PW_MAX);
    lv_textarea_set_password_mode(lock_ta, true);
    lv_textarea_set_placeholder_text(lock_ta, "Passwort");
    lv_textarea_set_text(lock_ta, "");
    lv_obj_add_event_cb(lock_ta, lock_ta_cb, LV_EVENT_CLICKED, NULL);
    lock_msg_box = lv_obj_create(lock_overlay);
    lv_obj_set_pos(lock_msg_box, W / 2 - 280, H / 2 + 36);
    lv_obj_set_size(lock_msg_box, 560, 44);
    set_style(lock_msg_box, PAL_ERR_BG, C_RED, 2);
    lv_obj_clear_flag(lock_msg_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(lock_msg_box, LV_OBJ_FLAG_CLICKABLE);
    lock_msg_lbl = make_label(lock_msg_box, "", 14, 11, 532, 0, C_TEXT, &valeos_font_16);
    lv_obj_set_style_text_align(lock_msg_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_add_flag(lock_msg_box, LV_OBJ_FLAG_HIDDEN);
    make_btn(lock_overlay, "Anmelden", W / 2 - 100, H / 2 + 96, 200, 48, 1, lock_submit_cb, NULL);
    lock_hint_lbl = make_label(lock_overlay, "Passwort eingeben und mit Enter bestätigen. Esc hebt die Sperre nicht auf.",
                               0, H / 2 + 156, W, 0, C_MUTED, &valeos_font_14);
    lv_obj_set_style_text_align(lock_hint_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_add_flag(lock_overlay, LV_OBJ_FLAG_HIDDEN);
}

static void lock_update_clock(void) {
    if (!lock_overlay || !lock_clock_lbl || !lock_date_lbl) return;
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    char hm[32], date[96];
    if (ui_fmt_clock_ex(tm.tm_hour, tm.tm_min, tm.tm_sec, settings.clock12, settings.show_seconds, hm, sizeof(hm)) != 0)
        snprintf(hm, sizeof(hm), "--:--");
    if (ui_fmt_date(tm.tm_wday, tm.tm_mday, tm.tm_mon + 1, tm.tm_year + 1900, settings.lang, date, sizeof(date)) != 0)
        snprintf(date, sizeof(date), "--.--.----");
    lv_label_set_text(lock_clock_lbl, hm);
    lv_label_set_text(lock_date_lbl, date);
    if (!lock_active_flag) return;
    long mono = ui_mono_ms();
    long left = ui_lockout_ms_left(&lock_state, mono);
    if (lock_state.locked_until_ms != 0 && left == 0) {
        lock_state.locked_until_ms = 0;
        lock_set_msg("Sperre abgelaufen. Bitte erneut versuchen.", 1);
    } else if (left > 0) {
        char m[96];
        snprintf(m, sizeof(m), "Zu viele Fehlversuche. Noch %ld s warten.", (left + 999) / 1000);
        lock_set_msg(m, 1);
    }
}

static void lock_show_mode(int login) {
    if (!lock_overlay) lock_build();
    if (!login) {
        context_close();
        if (start_open) start_menu_set_open(0);
    }
    if (alt_tab.open) {
        ui_alt_tab_cancel(&alt_tab);
        alt_tab_overlay_hide();
    }
    if (notif_is_open) notif_close();
    top_panels_close();
    toast_close();
    lock_login_mode = login ? 1 : 0;
    lock_active_flag = 1;
    anim_set(0);                  /* no dot timer behind the opaque lock screen */
    ui_lockout_reset(&lock_state);
    lock_clear_pw();
    lock_clear_msg();
    {
        char tl[80];
        if (login) snprintf(tl, sizeof(tl), "%s · %s", L("Anmeldung", "Sign in"),
                            settings.user[0] ? settings.user : "valeos");
        else snprintf(tl, sizeof(tl), "%s", L("Gesperrt", "Locked"));
        lv_label_set_text(lock_title_lbl, tl);
    }
    if (lock_hint_lbl)
        lv_label_set_text(lock_hint_lbl, L("Passwort eingeben und mit Enter bestätigen. Esc hebt die Sperre nicht auf.",
                                           "Enter the password and press Enter. Esc does not unlock."));
    focus_clear();
    pointer_down = 0;
    hover_reset();
    kb_focus = lock_ta;
    lock_update_clock();
    lv_obj_clear_flag(lock_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(lock_overlay);
    preview_hide();
    update_chrome();
    lv_obj_add_state(lock_ta, LV_STATE_FOCUSED);
    {
        char conf[256];
        int have = lock_read_conf(conf, sizeof(conf)) == 0;
        if (lock_ta) lv_textarea_set_placeholder_text(lock_ta, have ? L("Passwort", "Password")
                                                                  : L("Kein Passwort gesetzt", "No password set"));
        if (lock_hint_lbl)
            lv_label_set_text(lock_hint_lbl, have
                ? L("Passwort eingeben und mit Enter bestätigen. Esc hebt die Sperre nicht auf.",
                    "Enter the password and press Enter. Esc does not unlock.")
                : L("Kein Passwort gesetzt: Anmelden oder Enter entsperrt.",
                    "No password set: sign in or Enter unlocks."));
    }
    fprintf(stderr, "valeos: %s\n", login ? "login required" : "lock shown");
    fflush(stderr);
}

static void lock_show(void) { lock_show_mode(0); }

static void lock_show_login(void) { lock_show_mode(1); }

static void lock_submit(void) {
    if (!lock_active_flag || !lock_ta) return;
    long now = ui_mono_ms();
    if (ui_lockout_is_locked(&lock_state, now)) {
        long left = ui_lockout_ms_left(&lock_state, now);
        char m[96];
        snprintf(m, sizeof(m), "Zu viele Fehlversuche. Noch %ld s warten.", (left + 999) / 1000);
        lock_clear_pw();
        lock_set_msg(m, 1);
        fprintf(stderr, "valeos: login locked (%lds left)\n", (left + 999) / 1000);
        fflush(stderr);
        return;
    }
    char conf[256];
    int have = lock_read_conf(conf, sizeof(conf)) == 0;
    /* No password record means no login is forced: Enter or Anmelden unlocks. */
    if (!have) {
        lock_hide();
        return;
    }
    const char *pw = lv_textarea_get_text(lock_ta);
    if (!pw || !pw[0]) {
        lock_set_msg("Bitte ein Passwort eingeben.", 1);
        return;
    }
    int res = ui_password_check(pw, conf);
    if (res == 1) {
        lock_hide();
        return;
    }
    lock_clear_pw();
    if (res < 0) {
        lock_set_msg("Kein gueltiges Passwort gespeichert. Anmeldung nicht moeglich.", 1);
        fprintf(stderr, "valeos: login denied (no valid password record)\n");
        fflush(stderr);
        return;
    }
    int locked = ui_lockout_fail(&lock_state, now);
    char m[128];
    if (locked > 0) {
        snprintf(m, sizeof(m), "Zu viele Fehlversuche. Gesperrt für %d s.", UI_LOCKOUT_MS / 1000);
        fprintf(stderr, "valeos: login wrong, locked for %dms\n", UI_LOCKOUT_MS);
    } else {
        int left = ui_lockout_tries_left(&lock_state, now);
        if (left == 1) snprintf(m, sizeof(m), "Falsches Passwort. Noch 1 Versuch.");
        else snprintf(m, sizeof(m), "Falsches Passwort. Noch %d Versuche.", left);
        fprintf(stderr, "valeos: login wrong, tries left %d\n", left);
    }
    fflush(stderr);
    lock_set_msg(m, 1);
}

static void lock_hide(void) {
    lock_active_flag = 0;
    if (lock_overlay) lv_obj_add_flag(lock_overlay, LV_OBJ_FLAG_HIDDEN);
    anim_set(settings.anim);      /* dots resume only if the user enabled them */
    if (lock_ta) lv_obj_clear_state(lock_ta, LV_STATE_FOCUSED);
    lock_clear_pw();
    lock_clear_msg();
    ui_lockout_reset(&lock_state);
    focus_clear();
    /* No stale button, modifier or focus state may leak into the desktop:
     * pointer and keyboard work at once after unlocking. */
    pointer_down = 0;
    shift_down = 0;
    meta_down = alt_down = meta_combo = 0;
    ui_alt_tab_cancel(&alt_tab);
    alt_tab_overlay_hide();
    hover_reset();
    kb_focus = NULL;
    update_chrome();
    update_focus_for_input();
    fprintf(stderr, "valeos: %s\n", lock_login_mode ? "login ok" : "unlock ok");
    fflush(stderr);
    {
        char body[128];
        snprintf(body, sizeof(body), L("Willkommen zurück, %s.", "Welcome back, %s."),
                 settings.user[0] ? settings.user : "valeos");
        notify_push(L("Anmeldung", "Sign in"),
                    lock_login_mode ? L("Angemeldet", "Signed in") : L("Entsperrt", "Unlocked"),
                    body, 1);
    }
}
