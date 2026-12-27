/* ---------- shell extras: settings, wallpaper, icons, lock, context, toast, keyboard ---------- */
static lv_obj_t *wallpaper, *wall_dots[6], *wall_deco[64];
static int wall_deco_n = 0, wall_deco_kind[64];
static lv_timer_t *anim_timer;
static lv_obj_t *lock_overlay, *lock_clock_lbl, *lock_date_lbl;
static lv_obj_t *toast_lbl;
static lv_timer_t *toast_timer;
static int lock_active_flag = 0;
static int meta_down = 0, alt_down = 0, meta_combo = 0;
static int anim_tick = 0;

static const uint32_t theme_bg[3] = { 0x1c1b19, 0x15171a, 0x211c17 };
static const uint32_t theme_line[3] = { 0x272522, 0x22262c, 0x30271e };
static const uint32_t theme_block[3] = { 0x262320, 0x1d2127, 0x2c241c };
static const uint32_t accent_palette[8] = {
    0xd9a441, 0xc4553d, 0x8fa36a, 0x6f9fc8, 0xa58ac9, 0xd98a41, 0x59b3a6, 0xc9c2b6
};
static const char *const accent_names[8] = {
    "Bernstein", "Rot", "Grün", "Blau", "Violett", "Orange", "Türkis", "Grau"
};

/* ---------- settings persistence ---------- */
static const char *settings_path(int for_write) {
    static const char *ro_paths[3] = { "/etc/valeos/settings.conf", "/run/valeos/settings.conf", "/tmp/valeos-settings.conf" };
    if (!for_write) {
        for (int i = 0; i < 3; i++) {
            FILE *f = fopen(ro_paths[i], "r");
            if (f) { fclose(f); return ro_paths[i]; }
        }
        return NULL;
    }
    for (int i = 0; i < 3; i++) {
        FILE *f = fopen(ro_paths[i], "w");
        if (f) { fclose(f); return ro_paths[i]; }
    }
    return NULL;
}

static void settings_load(void) {
    ui_settings_default(&settings);
    const char *p = settings_path(0);
    if (!p) return;
    FILE *f = fopen(p, "r");
    if (!f) return;
    char buf[256] = {0};
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    ui_settings_parse(buf, &settings);
    if (settings.theme < 0 || settings.theme > 2) settings.theme = 0;
}

static void settings_save(void) {
    const char *p = settings_path(1);
    if (!p) return;
    char buf[128];
    ui_settings_format(&settings, buf, sizeof(buf));
    FILE *f = fopen(p, "w");
    if (!f) return;
    fwrite(buf, 1, strlen(buf), f);
    fclose(f);
}

#include "ui_theme.inc"
/* ---------- simple app icons drawn from flat rectangles ---------- */
static lv_obj_t *icon_part(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    set_style(o, color, color, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static void make_app_icon(lv_obj_t *parent, int app, int x, int y, int size, uint32_t color) {
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_pos(box, x, y);
    lv_obj_set_size(box, size, size);
    set_style(box, color, color, 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    int s = size;
    switch (app) {
        case APP_INSTALL:
            icon_part(box, s / 2 - 2, 2, 4, s - 10, color);
            icon_part(box, s / 2 - 8, s - 9, 16, 3, color);
            break;
        case APP_DISKS:
            for (int i = 0; i < 3; i++) icon_part(box, 3, 4 + i * (s / 3), s - 6, s / 5, color);
            break;
        case APP_SYSTEM: {
            lv_obj_t *o = icon_part(box, 2, 2, s - 4, s - 10, color);
            lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(o, 2, 0);
            icon_part(box, s / 2 - 1, s - 8, 2, 5, color);
            icon_part(box, s / 2 - 5, s - 3, 10, 2, color);
            break;
        }
        case APP_SETTINGS:
            for (int i = 0; i < 3; i++) {
                int yy = 5 + i * (s / 4);
                icon_part(box, 2, yy, s - 4, 2, color);
                icon_part(box, 5 + ((i * 7 + 2) % (s - 12)), yy - 3, 4, 8, color);
            }
            break;
        case APP_STORE:
            for (int i = 0; i < 2; i++)
                for (int j = 0; j < 2; j++)
                    icon_part(box, 4 + j * (s / 2 - 2), 4 + i * (s / 2 - 2), s / 2 - 6, s / 2 - 6, color);
            break;
        case APP_HELP: {
            lv_obj_t *l = lv_label_create(box);
            lv_label_set_text(l, "?");
            lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
            lv_obj_set_style_text_font(l, &valeos_font_24, 0);
            lv_obj_center(l);
            break;
        }
        case APP_LOCK:
            icon_part(box, 5, 2, 3, 9, color);
            icon_part(box, s - 8, 2, 3, 9, color);
            icon_part(box, 5, 2, s - 10, 3, color);
            icon_part(box, 3, 11, s - 6, s - 14, color);
            break;
        case APP_LOCK + 1:
        default:
            break;
    }
}

/* ---------- desktop icons ---------- */
static void desktop_icon_cb(lv_event_t *e) {
    int app = (int)(intptr_t)lv_event_get_user_data(e);
    context_close();
    if (start_open) start_menu_set_open(0);
    open_app(app);
}

static void desktop_icons_build(void) {
    static const int apps[4] = { APP_INSTALL, APP_SYSTEM, APP_SETTINGS, APP_LOCK };
    static const char *labels[4] = { "Installieren", "System", "Einstellungen", "Sperren" };
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = lv_btn_create(desktop);
        lv_obj_set_pos(b, 16, TOP_H + 18 + i * 92);
        lv_obj_set_size(b, 116, 82);
        style_button(b, C_BG, C_BG, C_HOVER);
        lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_opa(b, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_STATE_HOVERED);
        lv_obj_set_style_border_opa(b, LV_OPA_COVER, LV_STATE_HOVERED);
        make_app_icon(b, apps[i], 42, 8, 32, C_AMBER);
        lv_obj_t *l = make_label(b, labels[i], 0, 52, 116, 0, C_TEXT, &valeos_font_14);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_add_event_cb(b, desktop_icon_cb, LV_EVENT_CLICKED, (void *)(intptr_t)apps[i]);
    }
}

/* ---------- help page ---------- */
static void help_page(lv_obj_t *c) {
    make_label(c, "Hilfe und Tastenkürzel", 24, 18, CW - 48, 0, C_TEXT, &valeos_font_28);
    make_label(c,
               "Maus:\n"
               "  Start-Knopf oder Kachel öffnet Programme.  Rechte Maustaste öffnet das Kontextmenü.\n"
               "  Titelleiste ziehen verschiebt ein Fenster.  An den linken/rechten/oberen Rand ziehen dockt es an.\n"
               "  Ecke unten rechts ziehen ändert die Größe.  Aufgabenleiste: Klick wechselt, minimiert oder holt zurück.\n\n"
               "Tastatur:\n"
               "  Super                         Startmenü öffnen und schließen\n"
               "  Pfeiltasten, Enter           Kacheln im Startmenü wählen und öffnen\n"
               "  Tippen im Startmenü           Suche;  Tab wechselt den Fokus, Esc schließt\n"
               "  Super + Pfeil links/rechts    Fenster links/rechts andocken\n"
               "  Super + Pfeil oben/unten      Maximieren / Minimieren\n"
               "  Super + L                     Bildschirm sperren\n"
               "  Alt + Tab                     Nächstes Fenster in den Vordergrund\n"
               "  Alt + F4                      Aktives Fenster schließen\n"
               "  Enter / Leertaste             Fokussierten Knopf auslösen;  Esc Fokus/Menü schließen\n\n"
               "Sperrbildschirm: Enter, Esc oder Klick auf Entsperren hebt die Sperre auf (ohne Passwort).",
               24, 68, CW - 48, CH - 92, C_TEXT, &valeos_font_14);
}

/* ---------- lock screen ---------- */
static void lock_unlock_cb(lv_event_t *e) {
    (void)e;
    lock_hide();
}

static int lock_is_active(void) { return lock_active_flag; }

static void lock_build(void) {
    lock_overlay = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(lock_overlay, 0, 0);
    lv_obj_set_size(lock_overlay, W, H);
    set_style(lock_overlay, C_BG, C_BG, 0);
    lv_obj_clear_flag(lock_overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(lock_overlay, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(lock_overlay, lock_unlock_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *bar = lv_obj_create(lock_overlay);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, W, 4);
    set_style(bar, C_AMBER, C_AMBER, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *brand = make_label(lock_overlay, "VALEOS", 0, 44, W, 0, C_AMBER, &valeos_font_16);
    lv_obj_set_style_text_align(brand, LV_TEXT_ALIGN_CENTER, 0);
    lock_clock_lbl = make_label(lock_overlay, "--:--", 0, H / 2 - 130, W, 0, C_TEXT, &valeos_font_28);
    lv_obj_set_style_text_align(lock_clock_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lock_date_lbl = make_label(lock_overlay, "", 0, H / 2 - 76, W, 0, C_MUTED, &valeos_font_20);
    lv_obj_set_style_text_align(lock_date_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *l = make_label(lock_overlay, "Gesperrt", 0, H / 2 - 16, W, 0, C_TEXT, &valeos_font_24);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *h = make_label(lock_overlay, "Enter, Esc oder Klick auf Entsperren hebt die Sperre auf.", 0, H / 2 + 26, W, 0, C_MUTED, &valeos_font_14);
    lv_obj_set_style_text_align(h, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *b = make_btn(lock_overlay, "Entsperren", W / 2 - 100, H / 2 + 84, 200, 48, 1, lock_unlock_cb, NULL);
    lv_obj_add_flag(lock_overlay, LV_OBJ_FLAG_HIDDEN);
    (void)b;
}

static void lock_update_clock(void) {
    if (!lock_overlay || !lock_clock_lbl || !lock_date_lbl) return;
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    char hm[32], date[96];
    if (ui_fmt_clock_mode(tm.tm_hour, tm.tm_min, settings.clock12, hm, sizeof(hm)) != 0) snprintf(hm, sizeof(hm), "--:--");
    snprintf(date, sizeof(date), "%s, %02d.%02d.%04d", ui_weekday_short(tm.tm_wday), tm.tm_mday, tm.tm_mon + 1, tm.tm_year + 1900);
    lv_label_set_text(lock_clock_lbl, hm);
    lv_label_set_text(lock_date_lbl, date);
}

static void lock_show(void) {
    context_close();
    if (start_open) start_menu_set_open(0);
    if (!lock_overlay) lock_build();
    lock_active_flag = 1;
    focus_clear();
    kb_focus = NULL;
    lock_update_clock();
    lv_obj_clear_flag(lock_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(lock_overlay);
    preview_hide();
    update_chrome();
    update_focus_for_input();
}

static void lock_hide(void) {
    lock_active_flag = 0;
    if (lock_overlay) lv_obj_add_flag(lock_overlay, LV_OBJ_FLAG_HIDDEN);
    focus_clear();
    update_chrome();
    update_focus_for_input();
}

/* ---------- desktop context menu ---------- */
static void ctx_consume_cb(lv_event_t *e) { (void)e; }

static void ctx_backdrop_cb(lv_event_t *e) {
    (void)e;
    context_close();
}

static void ctx_item_cb(lv_event_t *e) {
    int action = (int)(intptr_t)lv_event_get_user_data(e);
    context_close();
    if (action == 0) open_app(APP_SETTINGS);
    else if (action == 1) start_menu_set_open(1);
    else if (action == 2) lock_show();
    else if (action == 3) { if (active_win >= 0) close_window(active_win); }
    else if (action == 4) { open_app(APP_HELP); }
    else if (action == 5) {
        for (int i = 0; i < WIN_COUNT; i++) {
            if (wins[i].exists && !wins[i].minimized) {
                wins[i].minimized = 1;
                lv_obj_add_flag(wins[i].win, LV_OBJ_FLAG_HIDDEN);
            }
        }
        active_win = -1;
        hover_reset();
        preview_hide();
        update_chrome();
        update_focus_for_input();
    }
}

static void context_close(void) {
    if (!ctx_backdrop) return;
    lv_obj_del(ctx_backdrop);
    ctx_backdrop = NULL;
    ctx_menu = NULL;
    context_is_open = 0;
    focus_clear();
    update_chrome();
}

static void context_open(int x, int y) {
    if (lock_is_active()) return;
    if (ctx_backdrop) {
        lv_obj_del(ctx_backdrop);
        ctx_backdrop = NULL;
        ctx_menu = NULL;
        context_is_open = 0;
    }
    if (start_open) start_menu_set_open(0);
    preview_hide();
    focus_clear();
    enum { CTX_SETTINGS, CTX_START, CTX_LOCK, CTX_CLOSE, CTX_HELP, CTX_MINALL };
    int actions[6];
    const char *labels[6];
    int n = 0;
    actions[n] = CTX_SETTINGS; labels[n++] = "Einstellungen";
    actions[n] = CTX_START; labels[n++] = "Startmenü öffnen";
    actions[n] = CTX_HELP; labels[n++] = "Hilfe und Shortcuts";
    actions[n] = CTX_LOCK; labels[n++] = "Bildschirm sperren";
    if (active_win >= 0 && wins[active_win].exists) { actions[n] = CTX_CLOSE; labels[n++] = "Aktives Fenster schließen"; }
    actions[n] = CTX_MINALL; labels[n++] = "Alle Fenster minimieren";

    ctx_backdrop = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(ctx_backdrop, 0, 0);
    lv_obj_set_size(ctx_backdrop, W, H);
    set_style(ctx_backdrop, C_BG, C_BG, 0);
    lv_obj_set_style_bg_opa(ctx_backdrop, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ctx_backdrop, 0, 0);
    lv_obj_clear_flag(ctx_backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ctx_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(ctx_backdrop, ctx_backdrop_cb, LV_EVENT_CLICKED, NULL);

    int mw = 248, mh = 8 + n * 42;
    int mx = x, my = y;
    if (mx + mw > W - 8) mx = W - mw - 8;
    if (mx < 8) mx = 8;
    if (my + mh > H - TASK_H - 8) my = H - TASK_H - mh - 8;
    if (my < TOP_H + 4) my = TOP_H + 4;
    ctx_menu = lv_obj_create(ctx_backdrop);
    lv_obj_set_pos(ctx_menu, mx, my);
    lv_obj_set_size(ctx_menu, mw, mh);
    set_style(ctx_menu, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(ctx_menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ctx_menu, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(ctx_menu, ctx_consume_cb, LV_EVENT_CLICKED, NULL);
    for (int i = 0; i < n; i++) {
        lv_obj_t *b = lv_btn_create(ctx_menu);
        lv_obj_set_pos(b, 4, 4 + i * 42);
        lv_obj_set_size(b, mw - 8, 38);
        style_button(b, C_PANEL, C_PANEL, C_HOVER);
        lv_obj_t *l = make_label(b, labels[i], 12, 10, mw - 32, 0, C_TEXT, &valeos_font_16);
        (void)l;
        lv_obj_add_event_cb(b, ctx_item_cb, LV_EVENT_CLICKED, (void *)(intptr_t)actions[i]);
    }
    context_is_open = 1;
    lv_obj_move_foreground(ctx_backdrop);
    update_chrome();
}

/* ---------- toast notifications ---------- */
static void toast_timer_cb(lv_timer_t *t) {
    (void)t;
    if (toast_obj) { lv_obj_del(toast_obj); toast_obj = NULL; toast_lbl = NULL; }
    toast_timer = NULL;
}

static void toast_show(const char *msg, int ok) {
    if (toast_timer) { lv_timer_del(toast_timer); toast_timer = NULL; }
    if (toast_obj) { lv_obj_del(toast_obj); toast_obj = NULL; toast_lbl = NULL; }
    toast_obj = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(toast_obj, W - 388, TOP_H + 12);
    lv_obj_set_size(toast_obj, 372, 52);
    set_style(toast_obj, C_PANEL, ok ? C_AMBER : C_RED, 1);
    lv_obj_clear_flag(toast_obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(toast_obj, LV_OBJ_FLAG_CLICKABLE);
    toast_lbl = make_label(toast_obj, msg ? msg : "", 14, 10, 344, 0, C_TEXT, &valeos_font_14);
    lv_obj_move_foreground(toast_obj);
    if (lock_overlay && lock_is_active()) lv_obj_move_foreground(lock_overlay);
    toast_timer = lv_timer_create(toast_timer_cb, 3600, NULL);
}

/* ---------- focus and keyboard navigation ---------- */
static int obj_visible_chain(lv_obj_t *o) {
    while (o) {
        if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return 0;
        o = lv_obj_get_parent(o);
    }
    return 1;
}

static void focus_clear(void) {
    if (key_focus) lv_obj_clear_state(key_focus, LV_STATE_FOCUSED);
    key_focus = NULL;
}

static void focus_set(lv_obj_t *o) {
    if (key_focus == o) return;
    if (key_focus) lv_obj_clear_state(key_focus, LV_STATE_FOCUSED);
    key_focus = o;
    if (key_focus) {
        lv_obj_add_state(key_focus, LV_STATE_FOCUSED);
        lv_obj_scroll_to_view(key_focus, LV_ANIM_OFF);
    }
    if (o && lv_obj_check_type(o, &lv_textarea_class)) kb_focus = o;
    else update_focus_for_input();
}

static void focus_collect(lv_obj_t *root, lv_obj_t **list, int *n, int max) {
    if (!root || !obj_visible_chain(root)) return;
    if (lv_obj_check_type(root, &lv_btn_class) || lv_obj_check_type(root, &lv_textarea_class)) {
        if (!lv_obj_has_state(root, LV_STATE_DISABLED) && lv_obj_has_flag(root, LV_OBJ_FLAG_CLICKABLE)) {
            if (*n < max) list[(*n)++] = root;
        }
    }
    uint32_t cnt = lv_obj_get_child_cnt(root);
    for (uint32_t i = 0; i < cnt; i++) focus_collect(lv_obj_get_child(root, i), list, n, max);
}

static void focus_next(int dir) {
    lv_obj_t *list[128];
    int n = 0;
    if (lock_is_active()) {
        if (lock_overlay) focus_collect(lock_overlay, list, &n, 128);
    } else if (context_is_open && ctx_menu) {
        focus_collect(ctx_menu, list, &n, 128);
    } else if (start_open && start_menu) {
        focus_collect(start_menu, list, &n, 128);
    } else {
        focus_collect(lv_layer_top(), list, &n, 128);
        if (active_win >= 0 && wins[active_win].exists) focus_collect(wins[active_win].win, list, &n, 128);
        else focus_collect(desktop, list, &n, 128);
    }
    if (n == 0) return;
    int cur = -1;
    for (int i = 0; i < n; i++) if (list[i] == key_focus) { cur = i; break; }
    int next;
    if (cur < 0) next = dir > 0 ? 0 : n - 1;
    else next = (cur + dir + n) % n;
    focus_set(list[next]);
}

static void cycle_windows(void) {
    if (WIN_COUNT < 1) return;
    int start = active_win >= 0 ? active_win : 0;
    for (int k = 1; k <= WIN_COUNT; k++) {
        int id = (start + k) % WIN_COUNT;
        if (wins[id].exists) { focus_window(id); return; }
    }
}

static void window_min_active(void) {
    if (active_win < 0) return;
    AppWin *w = &wins[active_win];
    if (!w->exists) return;
    int id = active_win;
    w->minimized = 1;
    lv_obj_add_flag(w->win, LV_OBJ_FLAG_HIDDEN);
    active_win = -1;
    hover_reset();
    preview_hide();
    update_chrome();
    update_focus_for_input();
    (void)id;
}

static int shell_key_event(uint32_t code, int value) {
    if (code == KEY_LEFTMETA || code == KEY_RIGHTMETA) {
        if (value == 1) { meta_down = 1; meta_combo = 0; }
        else if (value == 0) {
            meta_down = 0;
            if (!meta_combo && !alt_down && !lock_is_active()) {
                context_close();
                start_menu_set_open(!start_open);
            }
        }
        return 1;
    }
    if (code == KEY_LEFTALT || code == KEY_RIGHTALT) {
        alt_down = value ? 1 : 0;
        return 1;
    }
    if (value != 1) return 0;

    if (lock_is_active()) {
        if (code == KEY_ENTER || code == KEY_KPENTER || code == KEY_ESC || code == KEY_SPACE) lock_hide();
        return 1;
    }
    if (meta_down) {
        meta_combo = 1;
        if (code == KEY_L) { lock_show(); return 1; }
        if (code == KEY_ENTER || code == KEY_KPENTER) { start_menu_set_open(1); return 1; }
        if (code == KEY_TAB) { cycle_windows(); return 1; }
        if (active_win >= 0 && wins[active_win].exists) {
            if (code == KEY_LEFT) { window_snap(active_win, UI_SNAP_LEFT); return 1; }
            if (code == KEY_RIGHT) { window_snap(active_win, UI_SNAP_RIGHT); return 1; }
            if (code == KEY_UP) { window_snap(active_win, UI_SNAP_MAX); return 1; }
            if (code == KEY_DOWN) { window_min_active(); return 1; }
        }
        return 1;
    }
    if (alt_down) {
        if (code == KEY_TAB) { cycle_windows(); return 1; }
        if (code == KEY_F4) { if (active_win >= 0) close_window(active_win); return 1; }
        return 0;
    }
    if (code == KEY_TAB) { focus_next(shift_down ? -1 : 1); return 1; }
    if (code == KEY_ESC) {
        if (context_is_open) { context_close(); return 1; }
        if (start_open) { start_menu_set_open(0); return 1; }
        if (key_focus) { focus_clear(); update_focus_for_input(); return 1; }
        return 0;
    }
    if (start_open) {
        if (code == KEY_LEFT) { start_tile_select(-1, 0); return 1; }
        if (code == KEY_RIGHT) { start_tile_select(1, 0); return 1; }
        if (code == KEY_UP) { start_tile_select(0, -1); return 1; }
        if (code == KEY_DOWN) { start_tile_select(0, 1); return 1; }
        if (code == KEY_ENTER || code == KEY_KPENTER) {
            if (key_focus && key_focus != search_ta && start_sel < 0 &&
                (lv_obj_check_type(key_focus, &lv_btn_class))) {
                lv_event_send(key_focus, LV_EVENT_CLICKED, NULL);
            } else {
                start_activate_first();
            }
            return 1;
        }
    }
    if (code == KEY_ENTER || code == KEY_KPENTER) {
        if (key_focus && lv_obj_check_type(key_focus, &lv_btn_class)) {
            lv_event_send(key_focus, LV_EVENT_CLICKED, NULL);
            return 1;
        }
        return 0;
    }
    if (code == KEY_SPACE) {
        if (key_focus && lv_obj_check_type(key_focus, &lv_btn_class)) {
            lv_event_send(key_focus, LV_EVENT_CLICKED, NULL);
            return 1;
        }
        return 0;
    }
    return 0;
}
