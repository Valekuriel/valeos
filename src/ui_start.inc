/* ---------- start menu, top bar and taskbar ----------
 * Included from ui.c directly after ui_desktop.inc. */
/* ---------- start menu ---------- */
static lv_obj_t *start_recent_lbl, *start_recent_btns[UI_RECENT_MAX];
static lv_obj_t *task_clock_btn;

static void start_recent_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= recent_count) return;
    int app = recent_apps[idx];
    start_menu_set_open(0);
    open_app(app);
}

static void start_tile_cb(lv_event_t *e) {
    int app = (int)(intptr_t)lv_event_get_user_data(e);
    start_menu_set_open(0);
    open_app(app);
}

static int start_searching(void) {
    const char *q = search_ta ? lv_textarea_get_text(search_ta) : "";
    return q && q[0];
}

static void start_activate_item(int idx) {
    if (idx < 0 || idx >= START_ITEM_COUNT) return;
    const StartItem *it = &start_items[idx];
    start_menu_set_open(0);
    if (it->app >= 0) { open_app(it->app); return; }
    if (it->section >= 0) {
        settings_tab = it->section;
        reset_armed = 0;
        settings_status[0] = 0;
    }
    open_app(APP_SETTINGS);
    if (it->section >= 0) render_window(WIN_SETTINGS);
}

static void start_result_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    start_activate_item(idx);
}

/* Layout the tiles (empty query) or the flat result list (query given). */
static void start_layout_tiles(void) {
    const char *q = search_ta ? lv_textarea_get_text(search_ta) : "";
    int searching = q && q[0];
    if (searching) {
        for (int i = 0; i < APP_COUNT; i++) {
            if (start_tiles[i]) lv_obj_add_flag(start_tiles[i], LV_OBJ_FLAG_HIDDEN);
        }
        for (int g = 0; g < APP_GROUP_COUNT; g++) {
            if (start_group_lbl[g]) lv_obj_add_flag(start_group_lbl[g], LV_OBJ_FLAG_HIDDEN);
        }
        if (start_empty_lbl) lv_obj_add_flag(start_empty_lbl, LV_OBJ_FLAG_HIDDEN);
        if (start_tail) lv_obj_add_flag(start_tail, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(start_results, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clean(start_results);
        for (int i = 0; i < START_ITEM_COUNT; i++) start_result_rows[i] = NULL;
        int idx[START_ITEM_COUNT];
        int n = ui_filter_items(start_search_items, START_ITEM_COUNT, q, idx);
        start_visible_n = n;
        for (int i = 0; i < n; i++) start_visible[i] = idx[i];
        if (n == 0) {
            make_label(start_results, "Keine Programme oder Einstellungen gefunden.", 24, 12, START_W - 48, 0,
                       C_MUTED, &valeos_font_16);
        } else {
            /* Flat hit counter above the result list (0.1.0-beta.9). */
            char cnt[48];
            snprintf(cnt, sizeof(cnt), "%d Treffer", n);
            make_label(start_results, cnt, 24, 2, START_W - 48, 0, C_MUTED, &valeos_font_14);
        }
        for (int i = 0; i < n; i++) {
            const StartItem *it = &start_items[idx[i]];
            lv_obj_t *b = lv_btn_create(start_results);
            lv_obj_set_pos(b, 24, 30 + i * 68);
            lv_obj_set_size(b, START_W - 48, 60);
            style_button(b, C_BG, C_LINE, C_HOVER);
            lv_obj_set_style_border_color(b, lv_color_hex(C_AMBER), LV_STATE_FOCUSED);
            lv_obj_set_style_border_width(b, 2, LV_STATE_FOCUSED);
            make_app_icon_obj(b, it->app >= 0 ? it->app : APP_SETTINGS, 12, 14, 28, C_AMBER);
            make_label(b, it->name, 52, 8, START_W - 120, 0, C_TEXT, &valeos_font_20);
            make_label(b, it->sub, 52, 34, START_W - 120, 0, C_MUTED, &valeos_font_14);
            lv_obj_add_event_cb(b, start_result_cb, LV_EVENT_CLICKED, (void *)(intptr_t)idx[i]);
            start_result_rows[i] = b;
        }
        if (start_scroll) lv_obj_scroll_to_y(start_scroll, 0, LV_ANIM_OFF);
        lv_obj_scroll_to_y(start_results, 0, LV_ANIM_OFF);
    } else {
        if (start_results) lv_obj_add_flag(start_results, LV_OBJ_FLAG_HIDDEN);
        for (int i = 0; i < START_ITEM_COUNT; i++) start_result_rows[i] = NULL;
        if (start_tail) lv_obj_clear_flag(start_tail, LV_OBJ_FLAG_HIDDEN);
        int indices[APP_COUNT];
        int n = ui_filter_apps(app_names, APP_COUNT, q, indices);
        for (int i = 0; i < APP_COUNT; i++) {
            if (start_tiles[i]) lv_obj_add_flag(start_tiles[i], LV_OBJ_FLAG_HIDDEN);
        }
        for (int g = 0; g < APP_GROUP_COUNT; g++) {
            if (start_group_lbl[g]) lv_obj_add_flag(start_group_lbl[g], LV_OBJ_FLAG_HIDDEN);
        }
        int y = 0;
        /* Recently used apps on top (0.1.0-beta.11). */
        if (start_recent_lbl) {
            if (recent_count > 0) {
                lv_obj_set_pos(start_recent_lbl, 24, 0);
                lv_obj_clear_flag(start_recent_lbl, LV_OBJ_FLAG_HIDDEN);
                y = 82;
            } else {
                lv_obj_add_flag(start_recent_lbl, LV_OBJ_FLAG_HIDDEN);
            }
        }
        for (int i = 0; i < UI_RECENT_MAX; i++) {
            lv_obj_t *b = start_recent_btns[i];
            if (!b) continue;
            if (i < recent_count) {
                int app = recent_apps[i];
                lv_obj_t *l = lv_obj_get_child(b, 0);
                if (l) lv_label_set_text(l, (app >= 0 && app < APP_COUNT) ? app_names[app] : "");
                lv_obj_set_pos(b, 24 + i * 160, 26);
                lv_obj_clear_flag(b, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
            }
        }
        for (int g = 0; g < APP_GROUP_COUNT; g++) {
            int any = 0;
            for (int k = 0; k < n; k++) {
                if (app_group[indices[k]] == g) { any = 1; break; }
            }
            if (!any) continue;
            if (start_group_lbl[g]) {
                lv_obj_set_pos(start_group_lbl[g], 24, y);
                lv_obj_clear_flag(start_group_lbl[g], LV_OBJ_FLAG_HIDDEN);
            }
            y += 30;
            int gc = 0;
            for (int k = 0; k < n; k++) {
                int app = indices[k];
                if (app_group[app] != g || !start_tiles[app]) continue;
                int col = gc % 2;
                int row = gc / 2;
                lv_obj_set_pos(start_tiles[app], 24 + col * (TILE_W + 16), y + row * (TILE_H + 16));
                lv_obj_clear_flag(start_tiles[app], LV_OBJ_FLAG_HIDDEN);
                gc++;
            }
            if (gc > 0) y += ((gc + 1) / 2) * (TILE_H + 16) + 16;
        }
        start_visible_n = n;
        for (int k = 0; k < n; k++) start_visible[k] = indices[k];
        if (start_empty_lbl) {
            if (n == 0) lv_obj_clear_flag(start_empty_lbl, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(start_empty_lbl, LV_OBJ_FLAG_HIDDEN);
        }
        if (start_tail) lv_obj_set_pos(start_tail, 0, y > 0 ? y : 1);
        if (start_scroll) lv_obj_scroll_to_y(start_scroll, 0, LV_ANIM_OFF);
    }
    if (search_clear) {
        if (q && q[0]) lv_obj_clear_flag(search_clear, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(search_clear, LV_OBJ_FLAG_HIDDEN);
    }
}

static void start_select_index(int idx) {
    if (start_searching()) {
        if (start_sel >= 0 && start_sel < start_visible_n && start_result_rows[start_sel])
            lv_obj_clear_state(start_result_rows[start_sel], LV_STATE_FOCUSED);
        start_sel = (idx >= 0 && idx < start_visible_n) ? idx : -1;
        if (start_sel >= 0 && start_result_rows[start_sel]) {
            lv_obj_add_state(start_result_rows[start_sel], LV_STATE_FOCUSED);
            lv_obj_scroll_to_view(start_result_rows[start_sel], LV_ANIM_OFF);
        }
        return;
    }
    if (start_sel >= 0 && start_sel < start_visible_n) {
        int old_app = start_visible[start_sel];
        if (old_app >= 0 && old_app < APP_COUNT && start_tiles[old_app])
            lv_obj_clear_state(start_tiles[old_app], LV_STATE_FOCUSED);
    }
    start_sel = idx;
    if (idx >= 0 && idx < start_visible_n) {
        int app = start_visible[idx];
        if (app >= 0 && app < APP_COUNT && start_tiles[app]) {
            lv_obj_add_state(start_tiles[app], LV_STATE_FOCUSED);
            lv_obj_scroll_to_view(start_tiles[app], LV_ANIM_OFF);
        }
    }
}

static void start_tile_select(int dx, int dy) {
    if (start_visible_n <= 0) { start_select_index(-1); return; }
    if (start_searching()) {
        int delta = dy != 0 ? dy : dx;
        if (delta == 0) return;
        int next = start_sel < 0 ? 0 : start_sel + delta;
        if (next < 0) next = start_visible_n - 1;
        if (next >= start_visible_n) next = 0;
        start_select_index(next);
        return;
    }
    int next = ui_grid_move(start_sel, dx, dy, start_visible_n);
    start_select_index(next);
}

static int start_selected_app(void) {
    if (start_sel >= 0 && start_sel < start_visible_n) return start_visible[start_sel];
    return -1;
}

static void start_update_filter(void) {
    start_layout_tiles();
    start_select_index((start_visible_n > 0 && start_searching()) ? 0 : -1);
}

static void search_changed_cb(lv_event_t *e) {
    (void)e;
    start_update_filter();
    if (start_open) kb_focus = search_ta;
}

static void search_clear_cb(lv_event_t *e) {
    (void)e;
    if (!search_ta) return;
    lv_textarea_set_text(search_ta, "");
    start_update_filter();
    kb_focus = search_ta;
}

static void start_activate_first(void) {
    if (start_searching()) {
        int item = start_sel >= 0 && start_sel < start_visible_n ? start_visible[start_sel]
                                                                 : (start_visible_n > 0 ? start_visible[0] : -1);
        if (item >= 0) start_activate_item(item);
        return;
    }
    int app = start_selected_app();
    if (app < 0 && start_visible_n > 0) app = start_visible[0];
    if (app >= 0) {
        start_menu_set_open(0);
        open_app(app);
    }
}

static void start_btn_cb(lv_event_t *e) {
    (void)e;
    context_close();
    start_menu_set_open(!start_open);
}

static void desktop_click_cb(lv_event_t *e) {
    (void)e;
    context_close();
    if (start_open) start_menu_set_open(0);
}

static void start_menu_consume_cb(lv_event_t *e) { (void)e; }

/* Context menu of the start search (0.1.0-beta.8): opened by the menu key or
 * Shift+F10 while the start menu is open. Enter opens the selected hit (or the
 * first), "Suche leeren" clears the query and shows the tiles again. */
static int start_ctx_keyboard(void) {
    if (!start_open || context_is_open || lock_is_active() || !start_menu) return 0;
    const int acts[2] = { CTX_SEARCH_OPEN, CTX_SEARCH_CLEAR };
    const char *labs[2] = { "Öffnen", "Suche leeren" };
    context_popup(START_W - 272, WORK_TOP + 118, acts, labs, 2);
    ctx_win_id = -1;
    fprintf(stderr, "valeos: start ctx key items=2\n");
    fflush(stderr);
    return 1;
}

static void start_menu_set_open(int open) {
    if (!start_menu) return;
    context_close();
    if (open && notif_is_open) notif_close();
    start_open = open ? 1 : 0;
    if (start_open) {
        lv_obj_clear_flag(start_menu, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(start_menu);
        hover_reset();
        focus_clear();
        if (search_ta) lv_textarea_set_text(search_ta, "");
        start_layout_tiles();
        start_select_index(-1);
    } else {
        lv_obj_add_flag(start_menu, LV_OBJ_FLAG_HIDDEN);
        hover_reset();
        start_select_index(-1);
        focus_clear();
    }
    preview_hide();
    update_chrome();
    update_focus_for_input();
}

static lv_obj_t *make_scroll_area(lv_obj_t *parent, int y, int h) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_set_pos(o, 0, y);
    lv_obj_set_size(o, START_W, h);
    set_style(o, C_PANEL, C_PANEL, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_set_scroll_dir(o, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(o, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_bg_color(o, lv_color_hex(C_LINE), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(o, 6, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(o, 0, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(o, 0, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_add_event_cb(o, start_menu_consume_cb, LV_EVENT_CLICKED, NULL);
    return o;
}

static void build_start_menu(void) {
    for (int i = 0; i < START_ITEM_COUNT; i++) {
        start_search_items[i].name = start_items[i].name;
        start_search_items[i].keywords = start_items[i].keywords;
    }
    start_menu = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(start_menu, 0, WORK_TOP);
    lv_obj_set_size(start_menu, START_W, H - TOP_H - TASK_H);
    set_style(start_menu, C_PANEL, C_LINE, 1);
    lv_obj_set_style_border_side(start_menu, LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_clear_flag(start_menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(start_menu, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(start_menu, start_menu_consume_cb, LV_EVENT_CLICKED, NULL);

    start_menu_title = make_label(start_menu, L("Start", "Start"), 24, 16, 160, 0, C_TEXT, &valeos_font_24);
    lv_obj_t *ver = make_label(start_menu, "ValeOS " VALEOS_VERSION, START_W - 224, 22, 200, 0, C_MUTED, &valeos_font_14);
    lv_obj_set_style_text_align(ver, LV_TEXT_ALIGN_RIGHT, 0);

    search_ta = lv_textarea_create(start_menu);
    lv_obj_set_pos(search_ta, 24, 64);
    lv_obj_set_size(search_ta, START_W - 48, 44);
    set_style(search_ta, C_BG, C_LINE, 1);
    lv_obj_set_style_pad_left(search_ta, 14, 0);
    lv_obj_set_style_pad_top(search_ta, 11, 0);
    lv_obj_set_style_text_color(search_ta, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(search_ta, &valeos_font_16, 0);
    lv_obj_set_style_border_color(search_ta, lv_color_hex(C_AMBER), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(search_ta, 2, LV_STATE_FOCUSED);
    lv_textarea_set_one_line(search_ta, true);
    lv_textarea_set_max_length(search_ta, 32);
    lv_textarea_set_placeholder_text(search_ta, "Programme suchen");
    lv_obj_set_style_text_color(search_ta, lv_color_hex(C_MUTED), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_add_event_cb(search_ta, start_menu_consume_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(search_ta, search_changed_cb, LV_EVENT_VALUE_CHANGED, NULL);

    search_clear = make_small_btn(start_menu, "×", START_W - 24 - 40, 70, 32, 32, search_clear_cb, NULL);
    lv_obj_add_flag(search_clear, LV_OBJ_FLAG_HIDDEN);

    int menu_h = H - TOP_H - TASK_H;
    start_scroll = make_scroll_area(start_menu, 124, menu_h - 124 - 76);

    /* Recently used apps (0.1.0-beta.11): label and up to three buttons. */
    start_recent_lbl = make_label(start_scroll, L("ZULETZT BENUTZT", "RECENTLY USED"), 24, 0, 300, 0,
                                  C_MUTED, &valeos_font_14);
    lv_obj_add_flag(start_recent_lbl, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < UI_RECENT_MAX; i++) {
        start_recent_btns[i] = make_btn(start_scroll, "", 24, 26, 152, 42, 0, start_recent_cb,
                                        (void *)(intptr_t)i);
        lv_obj_add_flag(start_recent_btns[i], LV_OBJ_FLAG_HIDDEN);
    }

    for (int g = 0; g < APP_GROUP_COUNT; g++) {
        start_group_lbl[g] = make_label(start_scroll, group_names[g], 24, 0, 300, 0, C_MUTED, &valeos_font_14);
    }
    for (int app = 0; app < APP_COUNT; app++) {
        int primary = (app == APP_INSTALL);
        start_tiles[app] = make_tile(start_scroll, app_names[app], app_subs[app],
                                     24, 0, TILE_W, TILE_H, primary,
                                     start_tile_cb, (void *)(intptr_t)app);
        make_app_icon(start_tiles[app], app, TILE_W - 48, 12, 28, primary ? C_DARK : C_AMBER);
    }
    start_empty_lbl = make_label(start_scroll, "Keine Programme gefunden.", 24, 12, START_W - 48, 0,
                                 C_MUTED, &valeos_font_16);
    lv_obj_add_flag(start_empty_lbl, LV_OBJ_FLAG_HIDDEN);
    start_tail = lv_obj_create(start_scroll);
    lv_obj_set_pos(start_tail, 0, 1);
    lv_obj_set_size(start_tail, 1, 1);
    set_style(start_tail, C_PANEL, C_PANEL, 0);
    lv_obj_clear_flag(start_tail, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(start_tail, LV_OBJ_FLAG_SCROLLABLE);

    /* Result list shown while a search query is typed. */
    start_results = make_scroll_area(start_menu, 124, menu_h - 124 - 76);
    lv_obj_add_flag(start_results, LV_OBJ_FLAG_HIDDEN);

    int ay = (H - TOP_H - TASK_H) - 68;
    make_btn(start_menu, "Neu starten", 24, ay, TILE_W, 44, 0, act_reboot, NULL);
    make_btn(start_menu, "Ausschalten", 24 + TILE_W + 16, ay, TILE_W, 44, 0, act_poweroff, NULL);
    start_layout_tiles();
}

/* ---------- top bar and taskbar ---------- */
static int read_network_status(char *out, size_t n) {
    glob_t g;
    int up = 0;
    if (glob("/sys/class/net/*/operstate", 0, NULL, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc; i++) {
            if (strstr(g.gl_pathv[i], "/lo/")) continue;
            FILE *f = fopen(g.gl_pathv[i], "r");
            if (!f) continue;
            char st[32] = {0};
            if (fgets(st, sizeof(st), f) && !strncmp(st, "up", 2)) up = 1;
            fclose(f);
        }
        globfree(&g);
    }
    snprintf(out, n, "%s", up ? L("Netz: an", "Net: on") : L("Netz: aus", "Net: off"));
    return up;
}

static void clock_update_cb(lv_timer_t *t) {
    (void)t;
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    theme_auto_tick(tm.tm_hour);
    char hm[32], line[256], net[32], dt[48];
    if (ui_fmt_clock_ex(tm.tm_hour, tm.tm_min, tm.tm_sec, settings.clock12, settings.show_seconds, hm, sizeof(hm)) != 0)
        snprintf(hm, sizeof(hm), "--:--");
    if (ui_fmt_date(tm.tm_wday, tm.tm_mday, tm.tm_mon + 1, tm.tm_year + 1900, settings.lang, dt, sizeof(dt)) != 0)
        snprintf(dt, sizeof(dt), "--.--.----");
    const char *fw = access("/sys/firmware/efi", F_OK) == 0 ? "UEFI" : "BIOS";
    snprintf(line, sizeof(line), "%s   %s   |   %s   |   %s", dt, hm, fw, mode_text);
    if (top_status_lbl) lv_label_set_text(top_status_lbl, line);
    if (task_clock_lbl) lv_label_set_text(task_clock_lbl, hm);
    int up = read_network_status(net, sizeof(net));
    if (task_status_lbl) lv_label_set_text(task_status_lbl, net);
    /* A real network state change (operstate of a non-loopback port) becomes a
     * notification; the first sample only sets the reference value. */
    int tr = ui_net_transition(last_net_up, up);
    if (tr != 0) {
        char body[128];
        snprintf(body, sizeof(body), "%s", tr > 0 ? L("Ein Anschluss ist jetzt aktiv.", "An interface is up now.")
                                                    : L("Kein Anschluss ist mehr aktiv.", "No interface is up any more."));
        notify_push(L("Netzwerk", "Network"), tr > 0 ? L("Verbindung hergestellt", "Connected")
                                                        : L("Verbindung getrennt", "Disconnected"), body, tr > 0 ? 1 : 0);
    }
    last_net_up = up;
    /* Screen lock after the configured idle time. */
    if (!lock_is_active() && ui_idle_expired(last_activity_ms, ui_mono_ms(), settings.timeout_min)) {
        fprintf(stderr, "valeos: idle timeout lock after %d min\n", settings.timeout_min);
        fflush(stderr);
        last_activity_ms = ui_mono_ms();
        lock_show();
    }
    lock_update_clock();
}

static void clock_btn_cb(lv_event_t *e) {
    (void)e;
    toast_close();
    /* The start menu and the notification centre never stay open together. */
    if (start_open) start_menu_set_open(0);
    notif_toggle();
}

static void build_chrome(void) {
    topbar = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(topbar, 0, settings.taskbar_top ? TASK_H : 0);
    lv_obj_set_size(topbar, W, TOP_H);
    set_style(topbar, C_PANEL, C_LINE, 1);
    lv_obj_set_style_border_side(topbar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_clear_flag(topbar, LV_OBJ_FLAG_SCROLLABLE);
    make_label(topbar, "VALEOS", 16, 7, 0, 0, C_AMBER, &valeos_font_16);
    top_title_lbl = make_label(topbar, "Start", 104, 8, W - 780 > 100 ? W - 780 : 120, 0,
                               C_MUTED, &valeos_font_14);
    top_status_lbl = make_label(topbar, "", W - 670 > 360 ? W - 670 : 360, 8, 654, 0,
                                C_MUTED, &valeos_font_14);
    lv_obj_set_style_text_align(top_status_lbl, LV_TEXT_ALIGN_RIGHT, 0);

    taskbar = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(taskbar, 0, TASK_Y);
    lv_obj_set_size(taskbar, W, TASK_H);
    set_style(taskbar, C_PANEL, C_LINE, 1);
    lv_obj_set_style_border_side(taskbar, LV_BORDER_SIDE_TOP, 0);
    lv_obj_clear_flag(taskbar, LV_OBJ_FLAG_SCROLLABLE);

    start_btn = lv_btn_create(taskbar);
    lv_obj_set_pos(start_btn, 4, (TASK_H - 36) / 2);
    lv_obj_set_size(start_btn, 88, 36);
    style_button(start_btn, C_PANEL, C_PANEL, C_HOVER);
    for (int i = 0; i < 4; i++) {
        lv_obj_t *sq = lv_obj_create(start_btn);
        lv_obj_set_pos(sq, 11 + (i % 2) * 9, 9 + (i / 2) * 9);
        lv_obj_set_size(sq, 7, 7);
        set_style(sq, C_AMBER, C_AMBER, 0);
        lv_obj_clear_flag(sq, LV_OBJ_FLAG_CLICKABLE);
    }
    lv_obj_t *sl = lv_label_create(start_btn);
    start_btn_lbl = sl;
    lv_label_set_text(sl, L("Start", "Start"));
    lv_obj_set_style_text_color(sl, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(sl, &valeos_font_14, 0);
    lv_obj_align(sl, LV_ALIGN_LEFT_MID, 34, 0);
    lv_obj_add_event_cb(start_btn, start_btn_cb, LV_EVENT_CLICKED, NULL);

    task_status_lbl = make_label(taskbar, L("Netz: aus", "Net: off"), W - 400, (TASK_H - 18) / 2, 220, 0, C_MUTED, &valeos_font_14);
    lv_obj_set_style_text_align(task_status_lbl, LV_TEXT_ALIGN_RIGHT, 0);

    /* The clock is a button: it opens the notification centre. */
    lv_obj_t *cbtn = lv_btn_create(taskbar);
    task_clock_btn = cbtn;
    lv_obj_set_pos(cbtn, W - 128, (TASK_H - 40) / 2);
    lv_obj_set_size(cbtn, 124, 40);
    style_button(cbtn, C_PANEL, C_PANEL, C_HOVER);
    lv_obj_add_event_cb(cbtn, clock_btn_cb, LV_EVENT_CLICKED, NULL);
    task_clock_lbl = make_label(cbtn, "--:--", 2, 8, 116, 0, C_TEXT, &valeos_font_16);
    lv_obj_set_style_text_align(task_clock_lbl, LV_TEXT_ALIGN_RIGHT, 0);

    notif_badge = lv_obj_create(taskbar);
    lv_obj_set_pos(notif_badge, W - 146, (TASK_H - 18) / 2);
    lv_obj_set_size(notif_badge, 18, 18);
    set_style(notif_badge, C_AMBER, C_AMBER, 0);
    lv_obj_clear_flag(notif_badge, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(notif_badge, LV_OBJ_FLAG_SCROLLABLE);
    notif_badge_lbl = make_label(notif_badge, "1", 0, 2, 18, 0, C_DARK, &valeos_font_14);
    lv_obj_set_style_text_align(notif_badge_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_add_flag(notif_badge, LV_OBJ_FLAG_HIDDEN);

    if (start_menu_title) lv_label_set_text(start_menu_title, L("Start", "Start"));

    win_preview = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(win_preview, 0, 0);
    lv_obj_set_size(win_preview, 248, 32);
    set_style(win_preview, C_PANEL, C_AMBER, 1);
    lv_obj_clear_flag(win_preview, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(win_preview, LV_OBJ_FLAG_CLICKABLE);
    preview_lbl = make_label(win_preview, "", 12, 8, 224, 0, C_TEXT, &valeos_font_14);
    lv_obj_add_flag(win_preview, LV_OBJ_FLAG_HIDDEN);
}

/* Apply the taskbar size setting: bar height and the fixed widgets on it. */
static void taskbar_apply_size(void) {
    static int last_h = 48;
    if (!taskbar) return;
    if (TASK_H != last_h) {
        fprintf(stderr, "valeos: taskbar h=%d\n", TASK_H);
        fflush(stderr);
        last_h = TASK_H;
    }
    lv_obj_set_size(taskbar, W, TASK_H);
    if (start_btn) lv_obj_set_pos(start_btn, 4, (TASK_H - 36) / 2);
    if (task_clock_btn) lv_obj_set_pos(task_clock_btn, W - 128, (TASK_H - 40) / 2);
    if (notif_badge) lv_obj_set_pos(notif_badge, W - 146, (TASK_H - 18) / 2);
    if (task_status_lbl) lv_obj_set_pos(task_status_lbl, W - 400, (TASK_H - 18) / 2);
    update_chrome();
}
