/* ---------- window management ----------
 * All window state (existence, rectangle, minimized/maximized, snap, z-order,
 * active window, MRU) lives in `wm` (pure logic in ui_logic.c). The helpers
 * here only copy that state to the LVGL objects and route input events into
 * the state machine. */
static lv_obj_t *preview_lbl;

#define TASK_BTN_W 200
#define TASK_BTN_GAP 6

static int win_app_id(int id) {
    switch (id) {
        case WIN_INSTALL: return APP_INSTALL;
        case WIN_SYSTEM: return APP_SYSTEM;
        case WIN_STORE: return APP_STORE;
        case WIN_SETTINGS: return APP_SETTINGS;
        case WIN_HELP: return APP_HELP;
        case WIN_NET: return APP_NET;
        default: return APP_HELP;
    }
}

static void win_title_for(int id, char *out, size_t n) {
    const char *t = "Fenster";
    if (id == WIN_INSTALL) t = install_title;
    else if (id == WIN_SYSTEM) t = "System";
    else if (id == WIN_STORE) t = "App-Store";
    else if (id == WIN_SETTINGS) t = "Einstellungen";
    else if (id == WIN_HELP) t = "Hilfe";
    else if (id == WIN_NET) t = "Netzwerk";
    snprintf(out, n, "%s", t);
}

/* Copy the window rectangle from the state machine to the LVGL objects. */
static void wm_apply_rect(int id) {
    AppWin *w = &wins[id];
    UiRect *r = &wm.w[id].cur;
    lv_obj_set_pos(w->win, (lv_coord_t)r->x, (lv_coord_t)r->y);
    lv_obj_set_size(w->win, (lv_coord_t)r->w, (lv_coord_t)r->h);
    if (w->title) lv_obj_set_size(w->title, (lv_coord_t)r->w, TITLE_H);
    if (w->title_lbl) lv_obj_set_width(w->title_lbl, r->w - 120 > 80 ? r->w - 120 : 80);
    lv_obj_set_pos(w->content, 0, TITLE_H);
    lv_obj_set_size(w->content, (lv_coord_t)r->w, (lv_coord_t)(r->h - TITLE_H));
    if (w->h_left) {
        lv_obj_set_pos(w->h_left, 0, TITLE_H);
        lv_obj_set_size(w->h_left, 6, r->h - TITLE_H - 20 > 6 ? r->h - TITLE_H - 20 : 6);
    }
    if (w->h_right) {
        lv_obj_set_pos(w->h_right, (lv_coord_t)(r->w - 6), TITLE_H);
        lv_obj_set_size(w->h_right, 6, r->h - TITLE_H - 20 > 6 ? r->h - TITLE_H - 20 : 6);
    }
    if (w->h_bottom) {
        lv_obj_set_pos(w->h_bottom, 0, (lv_coord_t)(r->h - 6));
        lv_obj_set_size(w->h_bottom, r->w - 20 > 6 ? r->w - 20 : 6, 6);
    }
    if (w->grip) lv_obj_set_pos(w->grip, (lv_coord_t)(r->w - 20), (lv_coord_t)(r->h - 20));
}

/* Apply visibility, stacking order (bottom to top) and the taskbar buttons. */
static void windows_sync(void) {
    for (int k = 0; k < wm.nz; k++) {
        int id = wm.z[k];
        if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists || !wins[id].win) continue;
        if (wm.w[id].minimized) {
            lv_obj_add_flag(wins[id].win, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_clear_flag(wins[id].win, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(wins[id].win);
        }
    }
    update_chrome();
}

static void render_window(int id) {
    AppWin *w = &wins[id];
    if (!wm.w[id].exists) return;
    if (id == WIN_INSTALL && install_page == IPAGE_INSTALLING) {
        /* Never restart a running install because the window was resized. */
        wm_apply_rect(id);
        update_focus_for_input();
        return;
    }
    hover_reset();
    lv_obj_clean(w->content);
    confirm_text = confirm_btn = confirm_hint = NULL;
    confirm_pw = confirm_pw_hint = NULL;
    confirm_active = 0;
    CW = wm.w[id].cur.w;
    CH = wm.w[id].cur.h - TITLE_H;
    if (id == WIN_INSTALL) render_install(w->content);
    else if (id == WIN_SYSTEM) render_system(w->content);
    else if (id == WIN_SETTINGS) settings_page(w->content);
    else if (id == WIN_HELP) help_page(w->content);
    else if (id == WIN_NET) render_network(w->content);
    else render_store(w->content);
    wm_apply_rect(id);
    update_focus_for_input();
    preview_hide();
}

static void window_snap(int id, int edge) {
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    ui_wm_snap(&wm, id, edge, W, H, TOP_H, TASK_H);
    hover_reset();
    wm_apply_rect(id);
    windows_sync();
    render_window(id);
}

static void window_minimize(int id) {
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    ui_wm_minimize(&wm, id);
    hover_reset();
    preview_hide();
    windows_sync();
    update_focus_for_input();
}

/* A title-bar drag on a docked or maximized window restores it first and
 * keeps the title bar under the pointer, so the window can be moved and
 * docked again in one drag. */
static void window_begin_drag(int id, int px) {
    UiRect old = wm.w[id].cur;
    ui_wm_snap(&wm, id, UI_SNAP_NONE, W, H, TOP_H, TASK_H);
    UiRect *r = &wm.w[id].cur;
    int dx = px - old.x;
    if (dx < 0) dx = 0;
    if (dx > old.w - 1) dx = old.w - 1;
    r->x = px - (old.w > 0 ? dx * r->w / old.w : 0);
    r->y = old.y;
    ui_clamp_window(&r->x, &r->y, r->w, r->h, W, H, TOP_H, TASK_H);
    wm_apply_rect(id);
    render_window(id);
    /* A drag-restore is not a title-bar click: the next press starts a fresh
     * single click, so a double click after a drag does not toggle back. */
    wins[id].last_press_ms = 0;
}

static void titlebar_event_cb(lv_event_t *e) {
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    AppWin *w = &wins[id];
    if (!wm.w[id].exists) return;
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        focus_window(id);
        context_close();
        long now = ui_mono_ms();
        if (w->last_press_ms > 0 && now - w->last_press_ms <= UI_DOUBLE_CLICK_MS) {
            /* Double click on the title bar toggles maximize/restore. */
            w->last_press_ms = 0;
            w->drag_suppress = 1;
            window_snap(id, wm.w[id].maximized ? UI_SNAP_NONE : UI_SNAP_MAX);
            return;
        }
        w->last_press_ms = now;
        w->drag_suppress = 0;
    } else if (code == LV_EVENT_PRESSING) {
        if (w->drag_suppress) return;
        lv_indev_t *indev = lv_indev_get_act();
        if (!indev) return;
        lv_point_t v;
        lv_indev_get_vect(indev, &v);
        if (v.x == 0 && v.y == 0) return;
        /* Only real pointer movement turns a docked/maximized title-bar
         * press into a drag; a press without movement stays a click, so the
         * double click to restore keeps working. */
        if (wm.w[id].maximized || wm.w[id].snap != 0) window_begin_drag(id, pointer_x);
        ui_wm_move(&wm, id, v.x, v.y, W, H, TOP_H, TASK_H);
        lv_obj_set_pos(w->win, (lv_coord_t)wm.w[id].cur.x, (lv_coord_t)wm.w[id].cur.y);
    } else if (code == LV_EVENT_RELEASED) {
        if (w->drag_suppress) { w->drag_suppress = 0; return; }
        if (wm.w[id].maximized || wm.w[id].snap != 0) return;
        int edge = ui_wm_drop_edge(pointer_x, pointer_y, W, TOP_H);
        if (edge != UI_SNAP_NONE) window_snap(id, edge);
    }
}

static void content_focus_cb(lv_event_t *e) {
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    if (wm.active != id) focus_window(id);
}

static void win_close_cb(lv_event_t *e) {
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    close_window(id);
}

static void win_min_cb(lv_event_t *e) {
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    window_minimize(id);
}

static void win_max_cb(lv_event_t *e) {
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    if (!wm.w[id].exists) return;
    window_snap(id, wm.w[id].maximized ? UI_SNAP_NONE : UI_SNAP_MAX);
}

/* Resize from a window edge or corner. User data: id | (UI_RESIZE_* << 8). */
static void resize_event_cb(lv_event_t *e) {
    int u = (int)(intptr_t)lv_event_get_user_data(e);
    int id = u & 0xff, edges = (u >> 8) & 0xff;
    AppWin *w = &wins[id];
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        focus_window(id);
        w->rx0 = pointer_x;
        w->ry0 = pointer_y;
    } else if (code == LV_EVENT_PRESSING) {
        int dx = pointer_x - w->rx0, dy = pointer_y - w->ry0;
        if (dx == 0 && dy == 0) return;
        UiRect before = wm.w[id].cur;
        ui_wm_resize(&wm, id, edges, dx, dy, W, H, TOP_H, TASK_H);
        w->rx0 = pointer_x;
        w->ry0 = pointer_y;
        UiRect *cur = &wm.w[id].cur;
        if (cur->x != before.x || cur->y != before.y || cur->w != before.w || cur->h != before.h)
            wm_apply_rect(id);
    } else if (code == LV_EVENT_RELEASED) {
        render_window(id);
    }
}

static lv_obj_t *make_win_icon(lv_obj_t *btn, int kind) {
    if (kind == 1) {
        lv_obj_t *line = lv_obj_create(btn);
        lv_obj_set_size(line, 8, 2);
        set_style(line, C_DARK, C_DARK, 0);
        lv_obj_center(line);
        lv_obj_clear_flag(line, LV_OBJ_FLAG_CLICKABLE);
        return line;
    }
    if (kind == 2) {
        lv_obj_t *box = lv_obj_create(btn);
        lv_obj_set_size(box, 8, 8);
        set_style(box, C_BG, C_DARK, 1);
        lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
        lv_obj_center(box);
        lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);
        return box;
    }
    lv_obj_t *l = lv_label_create(btn);
    lv_label_set_text(l, "×");
    lv_obj_set_style_text_color(l, lv_color_hex(C_DARK), 0);
    lv_obj_set_style_text_font(l, &valeos_font_16, 0);
    lv_obj_center(l);
    return l;
}

static void make_title_button(lv_obj_t *tb, int id, int kind, int x, uint32_t bg, lv_event_cb_t cb) {
    lv_obj_t *b = lv_btn_create(tb);
    lv_obj_set_pos(b, x, 10);
    lv_obj_set_size(b, 22, 22);
    style_button(b, bg, bg, bg);
    lv_obj_set_style_bg_color(b, lv_color_hex(C_TEXT), LV_STATE_HOVERED);
    lv_obj_set_style_border_color(b, lv_color_hex(C_TEXT), LV_STATE_HOVERED);
    lv_obj_set_style_bg_color(b, lv_color_hex(C_TEXT), LV_STATE_FOCUSED);
    lv_obj_set_style_border_color(b, lv_color_hex(C_TEXT), LV_STATE_FOCUSED);
    make_win_icon(b, kind);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)(intptr_t)id);
}

/* Invisible drag strip for resizing one window edge. */
static lv_obj_t *make_resize_strip(lv_obj_t *parent, int id, int edges) {
    lv_obj_t *o = lv_obj_create(parent);
    set_style(o, C_PANEL, C_PANEL, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o, resize_event_cb, LV_EVENT_PRESSED, (void *)(intptr_t)(id | (edges << 8)));
    lv_obj_add_event_cb(o, resize_event_cb, LV_EVENT_PRESSING, (void *)(intptr_t)(id | (edges << 8)));
    lv_obj_add_event_cb(o, resize_event_cb, LV_EVENT_RELEASED, (void *)(intptr_t)(id | (edges << 8)));
    return o;
}

static void create_window(int id) {
    AppWin *w = &wins[id];
    memset(w, 0, sizeof(*w));
    UiRect r;
    ui_window_rect(W, H, TOP_H, TASK_H, &r.x, &r.y, &r.w, &r.h);
    ui_wm_open(&wm, id, r);

    w->win = lv_obj_create(desktop);
    set_style(w->win, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(w->win, LV_OBJ_FLAG_SCROLLABLE);

    w->title = lv_obj_create(w->win);
    lv_obj_set_pos(w->title, 0, 0);
    set_style(w->title, 0x2a2826, C_LINE, 1);
    lv_obj_set_style_border_side(w->title, LV_BORDER_SIDE_BOTTOM | LV_BORDER_SIDE_TOP |
                                              LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_clear_flag(w->title, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(w->title, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(w->title, titlebar_event_cb, LV_EVENT_PRESSED, (void *)(intptr_t)id);
    lv_obj_add_event_cb(w->title, titlebar_event_cb, LV_EVENT_PRESSING, (void *)(intptr_t)id);
    lv_obj_add_event_cb(w->title, titlebar_event_cb, LV_EVENT_RELEASED, (void *)(intptr_t)id);
    make_title_button(w->title, id, 0, 12, C_RED, win_close_cb);
    make_title_button(w->title, id, 1, 40, C_AMBER, win_min_cb);
    make_title_button(w->title, id, 2, 68, C_GREEN, win_max_cb);
    w->title_lbl = make_label(w->title, "", 112, 11, TASK_BTN_W, 0, C_TEXT, &valeos_font_16);

    w->content = lv_obj_create(w->win);
    lv_obj_set_pos(w->content, 0, TITLE_H);
    set_style(w->content, C_BG, C_BG, 0);
    lv_obj_clear_flag(w->content, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(w->content, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(w->content, content_focus_cb, LV_EVENT_CLICKED, (void *)(intptr_t)id);

    /* Edge strips (right, bottom, left) and the bottom-right corner grip. */
    w->h_right = make_resize_strip(w->win, id, UI_RESIZE_RIGHT);
    w->h_bottom = make_resize_strip(w->win, id, UI_RESIZE_BOTTOM);
    w->h_left = make_resize_strip(w->win, id, UI_RESIZE_LEFT);
    w->grip = lv_obj_create(w->win);
    lv_obj_set_size(w->grip, 20, 20);
    set_style(w->grip, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(w->grip, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(w->grip, LV_OBJ_FLAG_CLICKABLE);
    for (int i = 0; i < 3; i++) {
        lv_obj_t *g = lv_obj_create(w->grip);
        lv_obj_set_pos(g, 5 + i * 4, 5 + i * 4);
        lv_obj_set_size(g, 12 - i * 4, 1);
        set_style(g, C_MUTED, C_MUTED, 0);
        lv_obj_clear_flag(g, LV_OBJ_FLAG_CLICKABLE);
    }
    int gdata = id | ((UI_RESIZE_RIGHT | UI_RESIZE_BOTTOM) << 8);
    lv_obj_add_event_cb(w->grip, resize_event_cb, LV_EVENT_PRESSED, (void *)(intptr_t)gdata);
    lv_obj_add_event_cb(w->grip, resize_event_cb, LV_EVENT_PRESSING, (void *)(intptr_t)gdata);
    lv_obj_add_event_cb(w->grip, resize_event_cb, LV_EVENT_RELEASED, (void *)(intptr_t)gdata);

    /* Taskbar button: app icon and title. */
    w->task_btn = lv_btn_create(taskbar);
    lv_obj_set_size(w->task_btn, TASK_BTN_W, 36);
    style_button(w->task_btn, C_BG, C_LINE, 0x3f3b35);
    lv_obj_add_event_cb(w->task_btn, taskbar_btn_cb, LV_EVENT_CLICKED, (void *)(intptr_t)id);
    w->task_icon = make_app_icon_obj(w->task_btn, win_app_id(id), 8, 8, 20, C_MUTED);
    w->task_lbl = make_label(w->task_btn, "", 36, 9, TASK_BTN_W - 44, 0, C_TEXT, &valeos_font_14);
    wm_apply_rect(id);
    update_chrome();
}

/* Active = amber border and amber icon; minimized = muted and flat. */
static void style_taskbar_btn(int id) {
    AppWin *w = &wins[id];
    int act = wm.active == id;
    int min = wm.w[id].minimized;
    uint32_t base = act ? 0x34312d : (min ? C_PANEL : C_BG);
    uint32_t txt = act ? C_TEXT : (min ? 0x7d766b : C_TEXT);
    uint32_t ico = act ? C_AMBER : (min ? 0x6e675d : C_MUTED);
    lv_obj_set_style_bg_color(w->task_btn, lv_color_hex(base), 0);
    lv_obj_set_style_border_color(w->task_btn, lv_color_hex(act ? C_AMBER : C_LINE), 0);
    lv_obj_set_style_border_width(w->task_btn, act ? 2 : 1, 0);
    lv_obj_set_style_bg_color(w->task_btn, lv_color_hex(0x3f3b35), LV_STATE_HOVERED);
    lv_obj_set_style_border_color(w->task_btn, lv_color_hex(C_AMBER), LV_STATE_HOVERED);
    lv_obj_set_style_bg_color(w->task_btn, lv_color_hex(0x45413a), LV_STATE_PRESSED);
    if (w->task_lbl) lv_obj_set_style_text_color(w->task_lbl, lv_color_hex(txt), 0);
    if (w->task_icon) icon_recolor(w->task_icon, ico);
}

static void update_chrome(void) {
    int count = 0;
    for (int id = 0; id < WIN_COUNT; id++) {
        if (wm.w[id].exists && wins[id].task_btn) count++;
    }
    int bw = TASK_BTN_W;
    int avail = W - 96 - 320;
    if (count > 0 && count * (TASK_BTN_W + TASK_BTN_GAP) - TASK_BTN_GAP > avail) {
        bw = avail / count - TASK_BTN_GAP;
        if (bw < 96) bw = 96;
    }
    int slot = 0;
    for (int id = 0; id < WIN_COUNT; id++) {
        if (!wm.w[id].exists || !wins[id].task_btn) continue;
        AppWin *w = &wins[id];
        lv_obj_set_pos(w->task_btn, 96 + slot * (bw + TASK_BTN_GAP), 6);
        lv_obj_set_size(w->task_btn, (lv_coord_t)bw, 36);
        lv_obj_clear_flag(w->task_btn, LV_OBJ_FLAG_HIDDEN);
        if (w->task_lbl) lv_obj_set_width(w->task_lbl, bw - 44 > 20 ? bw - 44 : 20);
        char title[48];
        win_title_for(id, title, sizeof(title));
        if (w->task_lbl) lv_label_set_text(w->task_lbl, title);
        if (w->title_lbl) lv_label_set_text(w->title_lbl, title);
        style_taskbar_btn(id);
        slot++;
    }
    char title[48];
    title[0] = 0;
    const char *tt = "Desktop";
    if (start_open) tt = "Start";
    else if (lock_is_active()) tt = "Gesperrt";
    else if (alt_tab.open) tt = "Fensterwechsel";
    else if (context_is_open) tt = "Menü";
    else if (wm.active >= 0 && wm.w[wm.active].exists) {
        win_title_for(wm.active, title, sizeof(title));
        tt = title;
    }
    if (top_title_lbl) lv_label_set_text(top_title_lbl, tt);
}

static void preview_hide(void) {
    if (win_preview) lv_obj_add_flag(win_preview, LV_OBJ_FLAG_HIDDEN);
}

static void preview_update(void) {
    if (!win_preview || !preview_lbl) return;
    if (lock_is_active() || start_open || context_is_open || alt_tab.open || !hover_obj) { preview_hide(); return; }
    lv_obj_t *o = hover_obj;
    while (o && o != taskbar) {
        int found = -1;
        for (int i = 0; i < WIN_COUNT; i++) {
            if (wm.w[i].exists && wins[i].task_btn == o) { found = i; break; }
        }
        if (found >= 0) {
            char title[48], line[128];
            win_title_for(found, title, sizeof(title));
            snprintf(line, sizeof(line), "%s  ·  %s", title,
                     wm.w[found].minimized ? "minimiert" : (wm.active == found ? "aktiv" : "offen"));
            lv_label_set_text(preview_lbl, line);
            int px = lv_obj_get_x(wins[found].task_btn) - 8;
            if (px + 260 > W) px = W - 260;
            lv_obj_set_pos(win_preview, px, H - TASK_H - 40);
            lv_obj_set_width(win_preview, 248);
            lv_obj_clear_flag(win_preview, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(win_preview);
            return;
        }
        o = lv_obj_get_parent(o);
    }
    preview_hide();
}

static void taskbar_btn_cb(lv_event_t *e) {
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    context_close();
    ui_wm_task_click(&wm, id);
    hover_reset();
    preview_hide();
    windows_sync();
    update_focus_for_input();
}

static void focus_window(int id) {
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    ui_wm_focus(&wm, id);
    if (start_open) start_menu_set_open(0);
    hover_reset();
    preview_hide();
    windows_sync();
    update_focus_for_input();
}

static void close_window(int id) {
    if (id < 0 || id >= WIN_COUNT) return;
    hover_reset();
    if (wm.w[id].exists) {
        if (wins[id].win) lv_obj_del(wins[id].win);
        if (wins[id].task_btn) lv_obj_del(wins[id].task_btn);
        ui_wm_close(&wm, id);
        memset(&wins[id], 0, sizeof(wins[id]));
    }
    if (id == WIN_INSTALL) {
        install_async_cancel();
        install_page = IPAGE_DISKS;
        confirm_text = confirm_btn = confirm_hint = NULL;
        confirm_pw = confirm_pw_hint = NULL;
    }
    preview_hide();
    windows_sync();
    update_focus_for_input();
}

static void update_focus_for_input(void) {
    if (lock_is_active()) { lock_update_focus(); return; }
    if (start_open) {
        kb_focus = search_ta;
        return;
    }
    if (wm.w[WIN_INSTALL].exists && !wm.w[WIN_INSTALL].minimized &&
        wm.active == WIN_INSTALL && install_page == IPAGE_CONFIRM && confirm_text) {
        kb_focus = (confirm_active && confirm_pw) ? confirm_pw : confirm_text;
        return;
    }
    kb_focus = NULL;
}

static void open_app(int app) {
    if (app == APP_LOCK) { lock_show(); return; }
    if (app == APP_INSTALL || app == APP_DISKS) {
        snprintf(install_title, sizeof(install_title), "%s", app == APP_INSTALL ? "Installation" : "Laufwerke");
        if (!wm.w[WIN_INSTALL].exists) create_window(WIN_INSTALL);
        install_page = IPAGE_DISKS;
        focus_window(WIN_INSTALL);
        render_window(WIN_INSTALL);
    } else if (app == APP_SYSTEM) {
        if (!wm.w[WIN_SYSTEM].exists) create_window(WIN_SYSTEM);
        focus_window(WIN_SYSTEM);
        render_window(WIN_SYSTEM);
    } else if (app == APP_SETTINGS) {
        if (!wm.w[WIN_SETTINGS].exists) create_window(WIN_SETTINGS);
        focus_window(WIN_SETTINGS);
        render_window(WIN_SETTINGS);
    } else if (app == APP_HELP) {
        if (!wm.w[WIN_HELP].exists) create_window(WIN_HELP);
        focus_window(WIN_HELP);
        render_window(WIN_HELP);
    } else if (app == APP_NET) {
        if (!wm.w[WIN_NET].exists) create_window(WIN_NET);
        focus_window(WIN_NET);
        render_window(WIN_NET);
    } else if (app == APP_STORE) {
        if (!wm.w[WIN_STORE].exists) create_window(WIN_STORE);
        focus_window(WIN_STORE);
        render_window(WIN_STORE);
    }
    update_chrome();
}

/* ---------- Alt+Tab overview ----------
 * Shown while Alt is held and Tab moves the selection through the MRU list
 * (wm.mru). Releasing Alt commits, Esc cancels. */
static lv_obj_t *attab_panel;

static void alt_tab_overlay_show(void) {
    if (!attab_panel) {
        attab_panel = lv_obj_create(lv_layer_top());
        set_style(attab_panel, C_PANEL, C_AMBER, 2);
        lv_obj_clear_flag(attab_panel, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(attab_panel, LV_OBJ_FLAG_CLICKABLE);
    }
    lv_obj_clean(attab_panel);
    int sel = ui_alt_tab_selected(&wm, &alt_tab);
    int n = wm.nmru;
    if (n > UI_WIN_MAX) n = UI_WIN_MAX;
    if (n > WIN_COUNT) n = WIN_COUNT;
    const int row_h = 52;
    int shown = 0;
    for (int i = 0; i < n; i++) {
        int id = wm.mru[i];
        if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) continue;
        int active = id == sel;
        lv_obj_t *row = lv_obj_create(attab_panel);
        lv_obj_set_pos(row, 8, 8 + shown * (row_h + 6));
        lv_obj_set_size(row, 400, row_h);
        set_style(row, active ? 0x34312d : C_BG, active ? C_AMBER : C_LINE, active ? 2 : 1);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
        make_app_icon_obj(row, win_app_id(id), 14, 12, 28, active ? C_AMBER : C_MUTED);
        char title[48];
        win_title_for(id, title, sizeof(title));
        make_label(row, title, 56, 8, 260, 0, active ? C_TEXT : C_MUTED, &valeos_font_16);
        make_label(row, wm.w[id].minimized ? "minimiert" : (id == wm.active ? "aktiv" : "offen"),
                   56, 28, 260, 0, C_MUTED, &valeos_font_14);
        shown++;
    }
    int ph = 16 + shown * (row_h + 6) - 6;
    lv_obj_set_size(attab_panel, 416, (lv_coord_t)ph);
    lv_obj_set_pos(attab_panel, (W - 416) / 2, TOP_H + 48);
    lv_obj_clear_flag(attab_panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(attab_panel);
    update_chrome();
}

static void alt_tab_overlay_hide(void) {
    if (attab_panel) lv_obj_add_flag(attab_panel, LV_OBJ_FLAG_HIDDEN);
    update_chrome();
}

/* ---------- start menu ---------- */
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
    open_app(APP_SETTINGS);
    if (it->section >= 0) {
        char msg[80];
        snprintf(msg, sizeof(msg), "Einstellungen: %s", it->name);
        toast_show(msg, 1);
    }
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
        }
        for (int i = 0; i < n; i++) {
            const StartItem *it = &start_items[idx[i]];
            lv_obj_t *b = lv_btn_create(start_results);
            lv_obj_set_pos(b, 24, i * 68);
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

static void start_menu_set_open(int open) {
    if (!start_menu) return;
    context_close();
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
    lv_obj_set_pos(start_menu, 0, TOP_H);
    lv_obj_set_size(start_menu, START_W, H - TOP_H - TASK_H);
    set_style(start_menu, C_PANEL, C_LINE, 1);
    lv_obj_set_style_border_side(start_menu, LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_clear_flag(start_menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(start_menu, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(start_menu, start_menu_consume_cb, LV_EVENT_CLICKED, NULL);

    make_label(start_menu, "Start", 24, 16, 160, 0, C_TEXT, &valeos_font_24);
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
static void read_network_status(char *out, size_t n) {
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
    snprintf(out, n, "Netz: %s", up ? "an" : "aus");
}

static void clock_update_cb(lv_timer_t *t) {
    (void)t;
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    char hm[32], line[256], net[32];
    if (ui_fmt_clock_mode(tm.tm_hour, tm.tm_min, settings.clock12, hm, sizeof(hm)) != 0)
        snprintf(hm, sizeof(hm), "--:--");
    const char *fw = access("/sys/firmware/efi", F_OK) == 0 ? "UEFI" : "BIOS";
    snprintf(line, sizeof(line), "%s %02d.%02d.   %s   |   %s   |   %s",
             ui_weekday_short(tm.tm_wday), tm.tm_mday, tm.tm_mon + 1, hm, fw, mode_text);
    if (top_status_lbl) lv_label_set_text(top_status_lbl, line);
    if (task_clock_lbl) lv_label_set_text(task_clock_lbl, hm);
    read_network_status(net, sizeof(net));
    if (task_status_lbl) lv_label_set_text(task_status_lbl, net);
    lock_update_clock();
}

static void build_chrome(void) {
    topbar = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(topbar, 0, 0);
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
    lv_obj_set_pos(taskbar, 0, H - TASK_H);
    lv_obj_set_size(taskbar, W, TASK_H);
    set_style(taskbar, C_PANEL, C_LINE, 1);
    lv_obj_set_style_border_side(taskbar, LV_BORDER_SIDE_TOP, 0);
    lv_obj_clear_flag(taskbar, LV_OBJ_FLAG_SCROLLABLE);

    start_btn = lv_btn_create(taskbar);
    lv_obj_set_pos(start_btn, 4, 6);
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
    lv_label_set_text(sl, "Start");
    lv_obj_set_style_text_color(sl, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(sl, &valeos_font_14, 0);
    lv_obj_align(sl, LV_ALIGN_LEFT_MID, 34, 0);
    lv_obj_add_event_cb(start_btn, start_btn_cb, LV_EVENT_CLICKED, NULL);

    task_status_lbl = make_label(taskbar, "Netz: aus", W - 300, 15, 210, 0, C_MUTED, &valeos_font_14);
    lv_obj_set_style_text_align(task_status_lbl, LV_TEXT_ALIGN_RIGHT, 0);
    task_clock_lbl = make_label(taskbar, "--:--", W - 100, 11, 92, 0, C_TEXT, &valeos_font_16);
    lv_obj_set_style_text_align(task_clock_lbl, LV_TEXT_ALIGN_RIGHT, 0);

    win_preview = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(win_preview, 0, 0);
    lv_obj_set_size(win_preview, 248, 32);
    set_style(win_preview, C_PANEL, C_AMBER, 1);
    lv_obj_clear_flag(win_preview, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(win_preview, LV_OBJ_FLAG_CLICKABLE);
    preview_lbl = make_label(win_preview, "", 12, 8, 224, 0, C_TEXT, &valeos_font_14);
    lv_obj_add_flag(win_preview, LV_OBJ_FLAG_HIDDEN);
}

