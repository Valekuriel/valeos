/* ---------- window management ----------
 * All window state (existence, rectangle, minimized/maximized, snap, z-order,
 * active window, MRU) lives in `wm` (pure logic in ui_logic.c). The helpers
 * here only copy that state to the LVGL objects and route input events into
 * the state machine. */
/* Window id whose preview is currently shown, -1 for none (0.1.0-beta.13). */
static int preview_for = -1;
/* Number of windows in the shown preview group (rebuild when it changes). */
static int preview_n = 0;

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
        case WIN_FILES: case WIN_FILES2: return APP_FILES;
        case WIN_TASKS: return APP_SYSTEM;
        case WIN_NOTES: return APP_NOTES;
        case WIN_UPDATE: return APP_UPDATE;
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
    else if (id == WIN_FILES) t = "Dateien";
    else if (id == WIN_FILES2) t = "Dateien 2";
    else if (id == WIN_TASKS) t = "Task-Manager";
    else if (id == WIN_NOTES) t = "Notizen";
    else if (id == WIN_UPDATE) t = "Updates";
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

/* Forget focus on widgets inside a content area that is about to be rebuilt
 * (0.1.0-beta.8): the old pointers would dangle after the clean. */
static void focus_drop_in(lv_obj_t *root) {
    if (!root) return;
    lv_obj_t *lists[2] = { key_focus, kb_focus };
    for (int i = 0; i < 2; i++) {
        lv_obj_t *o = lists[i];
        while (o) {
            if (o == root) {
                if (i == 0) key_focus = NULL;
                else kb_focus = NULL;
                break;
            }
            o = lv_obj_get_parent(o);
        }
    }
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
    focus_drop_in(w->content);
    lv_obj_clean(w->content);
    confirm_text = confirm_btn = confirm_hint = NULL;
    confirm_pw = confirm_pw_hint = NULL;
    confirm_active = 0;
    CW = wm.w[id].cur.w;
    CH = wm.w[id].cur.h - TITLE_H;
    if (id == WIN_INSTALL) {
        restore_ta = restore_btn = restore_hint = NULL;
        render_install(w->content);
    }
    else if (id == WIN_SYSTEM) render_system(w->content);
    else if (id == WIN_SETTINGS) settings_page(w->content);
    else if (id == WIN_HELP) help_page(w->content);
    else if (id == WIN_NET) render_network(w->content);
    else if (id == WIN_FILES || id == WIN_FILES2) files_page(w->content, id == WIN_FILES ? 0 : 1);
    else if (id == WIN_TASKS) render_tasks(w->content);
    else if (id == WIN_NOTES) notes_page(w->content);
    else if (id == WIN_UPDATE) update_page(w->content);
    else render_store(w->content);
    wm_apply_rect(id);
    update_focus_for_input();
    preview_hide();
}

/* Amber outline of the area a dragged window would snap to (0.1.0-beta.10).
 * Shown while the title bar is dragged close to a screen edge. */
static lv_obj_t *snap_hint, *snap_hint_lbl;

static void snap_hint_show(int edge) {
    if (edge == UI_SNAP_NONE) {
        if (snap_hint) lv_obj_add_flag(snap_hint, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (!snap_hint) {
        snap_hint = lv_obj_create(lv_layer_top());
        lv_obj_clear_flag(snap_hint, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(snap_hint, LV_OBJ_FLAG_SCROLLABLE);
        set_style(snap_hint, C_AMBER, C_AMBER, 2);
        lv_obj_set_style_bg_opa(snap_hint, LV_OPA_20, 0);
        snap_hint_lbl = lv_label_create(snap_hint);
        lv_obj_set_style_text_color(snap_hint_lbl, lv_color_hex(C_TEXT), 0);
        lv_obj_set_style_text_font(snap_hint_lbl, &valeos_font_20, 0);
        lv_obj_center(snap_hint_lbl);
    }
    int x = 0, y = 0, w = 0, h = 0;
    ui_snap_rect(edge, W, H, WORK_TOP, TASK_H, &x, &y, &w, &h);
    lv_obj_set_pos(snap_hint, (lv_coord_t)x, (lv_coord_t)y);
    lv_obj_set_size(snap_hint, (lv_coord_t)w, (lv_coord_t)h);
    if (snap_hint_lbl) lv_label_set_text(snap_hint_lbl, ui_snap_name(edge));
    lv_obj_clear_flag(snap_hint, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(snap_hint);
}

static void window_snap(int id, int edge) {
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    ui_wm_snap(&wm, id, edge, W, H, WORK_TOP, TASK_H);
    UiRect *r = &wm.w[id].cur;
    fprintf(stderr, "valeos: win snap id=%d edge=%d x=%d y=%d w=%d h=%d\n", id, edge, r->x, r->y, r->w, r->h);
    fflush(stderr);
    hover_reset();
    wm_apply_rect(id);
    windows_sync();
    render_window(id);
    window_geom_store(id);
}

static void window_minimize(int id) {
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    if (start_open) start_menu_set_open(0);
    char t[48], body[128];
    win_title_for(id, t, sizeof(t));
    if (id != WIN_INSTALL || install_page != IPAGE_INSTALLING) {
        snprintf(body, sizeof(body), "\"%s\" %s", t, L("wurde minimiert.", "was minimized."));
        notify_push(L("Fenster", "Window"), L("Fenster minimiert", "Window minimized"), body, 0);
    }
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
    ui_wm_snap(&wm, id, UI_SNAP_NONE, W, H, WORK_TOP, TASK_H);
    UiRect *r = &wm.w[id].cur;
    int dx = px - old.x;
    if (dx < 0) dx = 0;
    if (dx > old.w - 1) dx = old.w - 1;
    r->x = px - (old.w > 0 ? dx * r->w / old.w : 0);
    r->y = old.y;
    ui_clamp_window(&r->x, &r->y, r->w, r->h, W, H, WORK_TOP, TASK_H);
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
        w->geom_moved = 0;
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
        ui_wm_move(&wm, id, v.x, v.y, W, H, WORK_TOP, TASK_H);
        lv_obj_set_pos(w->win, (lv_coord_t)wm.w[id].cur.x, (lv_coord_t)wm.w[id].cur.y);
        w->geom_moved = 1;
        snap_hint_show(ui_wm_drop_edge_ex(pointer_x, pointer_y, W, H, WORK_TOP, TASK_H));
    } else if (code == LV_EVENT_RELEASED) {
        snap_hint_show(UI_SNAP_NONE);
        if (w->drag_suppress) { w->drag_suppress = 0; return; }
        int moved = w->geom_moved;
        w->geom_moved = 0;
        if (wm.w[id].maximized || wm.w[id].snap != 0) return;
        int edge = ui_wm_drop_edge_ex(pointer_x, pointer_y, W, H, WORK_TOP, TASK_H);
        if (edge != UI_SNAP_NONE) window_snap(id, edge);
        else if (moved) window_geom_store(id);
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
    if (start_open) start_menu_set_open(0);
    window_snap(id, wm.w[id].maximized ? UI_SNAP_NONE : UI_SNAP_MAX);
}

/* Resize from a window edge or corner. User data: id | (UI_RESIZE_* << 8). */
static void resize_event_cb(lv_event_t *e) {
    int u = (int)(intptr_t)lv_event_get_user_data(e);
    int id = u & 0xff, edges = (u >> 8) & 0xff;
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    AppWin *w = &wins[id];
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        focus_window(id);
        w->rx0 = pointer_x;
        w->ry0 = pointer_y;
        w->geom_moved = 0;
    } else if (code == LV_EVENT_PRESSING) {
        int dx = pointer_x - w->rx0, dy = pointer_y - w->ry0;
        if (dx == 0 && dy == 0) return;
        UiRect before = wm.w[id].cur;
        ui_wm_resize(&wm, id, edges, dx, dy, W, H, WORK_TOP, TASK_H);
        w->rx0 = pointer_x;
        w->ry0 = pointer_y;
        UiRect *cur = &wm.w[id].cur;
        if (cur->x != before.x || cur->y != before.y || cur->w != before.w || cur->h != before.h) {
            wm_apply_rect(id);
            w->geom_moved = 1;
        }
    } else if (code == LV_EVENT_RELEASED) {
        render_window(id);
        if (w->geom_moved) {
            w->geom_moved = 0;
            window_geom_store(id);
        }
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
    /* Saved size and position from the last session (0.1.0-beta.14), fitted
     * to the current screen; otherwise the default rectangle. WORK_TOP
     * already contains the taskbar when it is at the top. */
    UiRect r;
    int maxed = window_geom_load(id, &r);
    if (r.w <= 0)
        ui_window_rect(W, H, WORK_TOP, settings.taskbar_top ? 0 : TASK_H, &r.x, &r.y, &r.w, &r.h);
    ui_wm_open(&wm, id, r);
    if (maxed) ui_wm_snap(&wm, id, UI_SNAP_MAX, W, H, WORK_TOP, TASK_H);

    w->win = lv_obj_create(desktop);
    set_style(w->win, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(w->win, LV_OBJ_FLAG_SCROLLABLE);

    w->title = lv_obj_create(w->win);
    lv_obj_set_pos(w->title, 0, 0);
    set_style(w->title, PAL_TITLE, C_LINE, 1);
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
    style_button(w->task_btn, C_BG, C_LINE, PAL_TASK_HOVER);
    lv_obj_add_event_cb(w->task_btn, taskbar_btn_cb, LV_EVENT_CLICKED, (void *)(intptr_t)id);
    w->task_icon = make_app_icon_obj(w->task_btn, win_app_id(id), 8, 8, 20, C_MUTED);
    w->task_lbl = make_label(w->task_btn, "", 36, 9, TASK_BTN_W - 44, 0, C_TEXT, &valeos_font_14);
    /* State bar at the bottom of the taskbar button (0.1.0-beta.13): amber
     * for the active window, grey for open windows, dark grey for minimized. */
    w->task_mark = lv_obj_create(w->task_btn);
    lv_obj_clear_flag(w->task_mark, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(w->task_mark, LV_OBJ_FLAG_SCROLLABLE);
    set_style(w->task_mark, C_AMBER, C_AMBER, 0);
    wm_apply_rect(id);
    update_chrome();
}

/* Active = amber border, amber icon and amber state bar; open = text colour
 * and grey bar; minimized = muted text, flat panel and dark grey bar. Only
 * amber and grey, no other colours (0.1.0-beta.13). */
static void style_taskbar_btn(int id) {
    AppWin *w = &wins[id];
    int flags = ui_win_state_flags(&wm, id);
    int act = (flags & 1) != 0;
    int min = (flags & 2) != 0;
    int open = flags != 0;
    uint32_t base = act ? PAL_TASK_ACT : (min ? C_PANEL : C_BG);
    uint32_t txt = act ? C_TEXT : (min ? PAL_MUTED_MIN : C_TEXT);
    uint32_t ico = act ? C_AMBER : (min ? PAL_ICON_MIN : C_MUTED);
    lv_obj_set_style_bg_color(w->task_btn, lv_color_hex(base), 0);
    lv_obj_set_style_border_color(w->task_btn, lv_color_hex(act ? C_AMBER : C_LINE), 0);
    lv_obj_set_style_border_width(w->task_btn, act ? 2 : 1, 0);
    lv_obj_set_style_bg_color(w->task_btn, lv_color_hex(PAL_TASK_HOVER), LV_STATE_HOVERED);
    lv_obj_set_style_border_color(w->task_btn, lv_color_hex(C_AMBER), LV_STATE_HOVERED);
    lv_obj_set_style_bg_color(w->task_btn, lv_color_hex(PAL_TASK_PRESS), LV_STATE_PRESSED);
    if (w->task_lbl) lv_obj_set_style_text_color(w->task_lbl, lv_color_hex(txt), 0);
    if (w->task_icon) icon_recolor(w->task_icon, ico);
    if (w->task_mark) {
        int bw = lv_obj_get_width(w->task_btn);
        uint32_t bar = act ? C_AMBER : (min ? C_DARK : C_MUTED);
        lv_obj_set_pos(w->task_mark, act ? 4 : 10, 31);
        lv_obj_set_size(w->task_mark, bw - (act ? 8 : 20) > 8 ? bw - (act ? 8 : 20) : 8, 3);
        lv_obj_set_style_bg_color(w->task_mark, lv_color_hex(bar), 0);
        lv_obj_set_style_border_color(w->task_mark, lv_color_hex(bar), 0);
        lv_obj_set_style_bg_opa(w->task_mark, open ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    }
}

/* Active window: a lighter title bar with an accent border; inactive windows
 * keep a quieter title bar, so the active one stands out (0.1.0-beta.9). */
static void style_titlebar(int id) {
    AppWin *w = &wins[id];
    if (!w->title) return;
    int act = wm.active == id;
    lv_obj_set_style_bg_color(w->title, lv_color_hex(act ? PAL_TITLE_ACT : PAL_TITLE_INACT), 0);
    lv_obj_set_style_border_color(w->title, lv_color_hex(act ? C_AMBER : C_LINE), 0);
    if (w->title_lbl) lv_obj_set_style_text_color(w->title_lbl, lv_color_hex(act ? C_TEXT : PAL_TITLE_INACT_TXT), 0);
}

static void update_chrome(void) {
    int count = 0;
    for (int id = 0; id < WIN_COUNT; id++) {
        if (wm.w[id].exists && wins[id].task_btn) count++;
    }
    /* Shrink the buttons so they never run under the status text (0.1.0-beta.14). */
    int bw = ui_taskbar_btn_width(count, W);
    int x0 = settings.taskbar_show_start ? 96 : 8;
    int slot = 0;
    for (int id = 0; id < WIN_COUNT; id++) {
        if (!wm.w[id].exists || !wins[id].task_btn) continue;
        AppWin *w = &wins[id];
        lv_obj_set_pos(w->task_btn, x0 + slot * (bw + TASK_BTN_GAP), (TASK_H - 36) / 2);
        lv_obj_set_size(w->task_btn, (lv_coord_t)bw, 36);
        lv_obj_clear_flag(w->task_btn, LV_OBJ_FLAG_HIDDEN);
        /* Narrow buttons drop the icon so more of the title stays readable. */
        int narrow = bw < 120;
        if (w->task_icon) {
            if (narrow) lv_obj_add_flag(w->task_icon, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_clear_flag(w->task_icon, LV_OBJ_FLAG_HIDDEN);
        }
        if (w->task_lbl) {
            lv_obj_set_pos(w->task_lbl, narrow ? 10 : 36, 9);
            lv_obj_set_width(w->task_lbl, narrow ? (bw - 20 > 20 ? bw - 20 : 20) : (bw - 44 > 20 ? bw - 44 : 20));
        }
        char title[48];
        win_title_for(id, title, sizeof(title));
        if (w->title_lbl) lv_label_set_text(w->title_lbl, title);
        if (w->task_lbl) lv_label_set_text(w->task_lbl, title);
        style_taskbar_btn(id);
        style_titlebar(id);
        slot++;
    }
    char title[48];
    title[0] = 0;
    const char *tt = "Desktop";
    if (start_open) tt = L("Start", "Start");
    else if (lock_is_active()) tt = L("Gesperrt", "Locked");
    else if (alt_tab.open) tt = L("Fensterwechsel", "Window switch");
    else if (quick_is_open) tt = L("Schnellzugriff", "Quick access");
    else if (cal_is_open) tt = L("Kalender", "Calendar");
    else if (context_is_open) tt = L("Menü", "Menu");
    else if (wm.active >= 0 && wm.w[wm.active].exists) {
        win_title_for(wm.active, title, sizeof(title));
        tt = title;
    }
    if (top_title_lbl) lv_label_set_text(top_title_lbl, tt);
    if (start_btn_lbl) lv_label_set_text(start_btn_lbl, L("Start", "Start"));
    if (start_menu_title) lv_label_set_text(start_menu_title, L("Start", "Start"));
}

static void preview_hide(void) {
    preview_for = -1;
    if (win_preview) lv_obj_add_flag(win_preview, LV_OBJ_FLAG_HIDDEN);
}

/* Click on a preview (single window or one row of a group): bring the
 * window to the front and close the preview. */
static void preview_row_cb(lv_event_t *e) {
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    focus_window(id);
    if (wm.w[WIN_TASKS].exists) render_window(WIN_TASKS);
}

/* Mini map of the screen with the window rectangle drawn in. */
static void preview_thumb(lv_obj_t *parent, int x, int y, int id, int w, int h) {
    lv_obj_t *frame = lv_obj_create(parent);
    lv_obj_set_pos(frame, x, y);
    lv_obj_set_size(frame, w, h);
    set_style(frame, C_BG, C_LINE, 1);
    lv_obj_clear_flag(frame, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(frame, LV_OBJ_FLAG_CLICKABLE);
    UiRect *r = &wm.w[id].cur;
    int iw = w - 2, ih = h - 2;
    int mx = r->x * iw / (W > 0 ? W : 1);
    int my = r->y * ih / (H > 0 ? H : 1);
    int mw = r->w * iw / (W > 0 ? W : 1);
    int mh = r->h * ih / (H > 0 ? H : 1);
    if (mw < 8) mw = 8;
    if (mh < 6) mh = 6;
    if (mx + mw > iw) mx = iw - mw;
    if (my + mh > ih) my = ih - mh;
    if (mx < 0) mx = 0;
    if (my < 0) my = 0;
    int min = wm.w[id].minimized;
    lv_obj_t *mini = lv_obj_create(frame);
    lv_obj_set_pos(mini, mx, my);
    lv_obj_set_size(mini, mw, mh);
    set_style(mini, PAL_TITLE_INACT, min ? C_MUTED : C_AMBER, 1);
    lv_obj_clear_flag(mini, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(mini, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *bar = lv_obj_create(mini);
    lv_obj_set_pos(bar, 1, 1);
    lv_obj_set_size(bar, mw - 2 > 4 ? mw - 2 : 4, 5);
    set_style(bar, min ? C_MUTED : C_AMBER, min ? C_MUTED : C_AMBER, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
}

/* Build and show the preview panel for the group of `id`. One window: mini
 * map, title and state; several windows of the same app (two Files windows):
 * header and one clickable row per window, top of the z-order first. */
static void preview_show_for(int id) {
    if (!win_preview) return;
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) { preview_hide(); return; }
    int grp[WIN_COUNT];
    int n = ui_task_group(&wm, id, WIN_FILES, WIN_FILES2, grp, WIN_COUNT);
    if (n <= 0) { preview_hide(); return; }
    if (preview_for == id && preview_n == n && !lv_obj_has_flag(win_preview, LV_OBJ_FLAG_HIDDEN)) return;
    lv_obj_clean(win_preview);
    const int pw = 268;
    int ph = 172;
    if (n == 1) {
        int wid = grp[0];
        preview_thumb(win_preview, 12, 10, wid, pw - 24, 92);
        char title[48];
        win_title_for(wid, title, sizeof(title));
        make_label(win_preview, title, 12, 110, pw - 24, 0, C_TEXT, &valeos_font_16);
        int flags = ui_win_state_flags(&wm, wid);
        const char *st = (flags & 2) ? "Minimiert" : ((flags & 1) ? "Aktiv" : "Offen");
        make_label(win_preview, st, 12, 136, pw - 24, 0, C_MUTED, &valeos_font_14);
        lv_obj_t *hit = lv_btn_create(win_preview);
        lv_obj_set_pos(hit, 0, 0);
        lv_obj_set_size(hit, pw, ph);
        lv_obj_set_style_bg_opa(hit, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(hit, 0, 0);
        lv_obj_clear_flag(hit, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(hit, preview_row_cb, LV_EVENT_CLICKED, (void *)(intptr_t)wid);
    } else {
        const int row_w = pw - 24, row_h = 58;
        /* Header names the group, not the top window (which may be "Dateien 2"). */
        char head[96], first[48];
        win_title_for(ui_win_group(id, WIN_FILES, WIN_FILES2), first, sizeof(first));
        snprintf(head, sizeof(head), "%s  ·  %d Fenster", first, n);
        make_label(win_preview, head, 12, 10, pw - 24, 0, C_TEXT, &valeos_font_16);
        for (int i = 0; i < n; i++) {
            int wid = grp[i];
            lv_obj_t *row = lv_btn_create(win_preview);
            lv_obj_set_pos(row, 12, 38 + i * (row_h + 6));
            lv_obj_set_size(row, row_w, row_h);
            set_style(row, C_BG, C_LINE, 1);
            lv_obj_set_style_bg_color(row, lv_color_hex(PAL_TASK_HOVER), LV_STATE_HOVERED);
            lv_obj_set_style_border_color(row, lv_color_hex(C_AMBER), LV_STATE_HOVERED);
            lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
            preview_thumb(row, 8, 9, wid, 72, 40);
            char title[48];
            win_title_for(wid, title, sizeof(title));
            make_label(row, title, 88, 10, row_w - 96, 0, C_TEXT, &valeos_font_14);
            int flags = ui_win_state_flags(&wm, wid);
            const char *st = (flags & 2) ? "Minimiert" : ((flags & 1) ? "Aktiv" : "Offen");
            make_label(row, st, 88, 32, row_w - 96, 0, C_MUTED, &valeos_font_14);
            lv_obj_add_event_cb(row, preview_row_cb, LV_EVENT_CLICKED, (void *)(intptr_t)wid);
        }
        ph = 38 + n * (row_h + 6) + 2;
    }
    lv_obj_set_size(win_preview, pw, ph);
    int bx = wins[id].task_btn ? lv_obj_get_x(wins[id].task_btn) : 96;
    int bw = wins[id].task_btn ? lv_obj_get_width(wins[id].task_btn) : TASK_BTN_W;
    int px, py;
    ui_preview_place(bx, bw, pw, ph, W, H, settings.taskbar_top, TOP_H, TASK_H, &px, &py);
    lv_obj_set_pos(win_preview, px, py);
    lv_obj_clear_flag(win_preview, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(win_preview);
    preview_for = id;
    preview_n = n;
}

/* Hover over a taskbar window button opens its preview. The preview stays
 * while the pointer is on it (or on the short way between the taskbar and the
 * panel when the taskbar is on top), so its rows can be clicked. */
static void preview_update(void) {
    if (!win_preview) return;
    if (lock_is_active() || start_open || context_is_open || alt_tab.open) { preview_hide(); return; }
    int hit = taskbar_hit(pointer_x, pointer_y);
    if (hit < 0 && hover_obj) {
        lv_obj_t *o = hover_obj;
        while (o && o != taskbar) {
            for (int i = 0; i < WIN_COUNT; i++) {
                if (wm.w[i].exists && wins[i].task_btn == o) { hit = i; break; }
            }
            if (hit >= 0) break;
            o = lv_obj_get_parent(o);
        }
    }
    if (hit >= 0 && wm.w[hit].exists) { preview_show_for(hit); return; }
    if (preview_for >= 0 && wm.w[preview_for].exists && !lv_obj_has_flag(win_preview, LV_OBJ_FLAG_HIDDEN)) {
        int px = lv_obj_get_x(win_preview), py = lv_obj_get_y(win_preview);
        int pw2 = lv_obj_get_width(win_preview), ph2 = lv_obj_get_height(win_preview);
        if (pointer_x >= px && pointer_x < px + pw2 && pointer_y >= py && pointer_y < py + ph2) return;
        if (pointer_x >= px && pointer_x < px + pw2) {
            if (settings.taskbar_top) {
                if (pointer_y >= TASK_H && pointer_y <= py + 2) return;
            } else if (pointer_y >= py + ph2 && pointer_y <= TASK_Y + 2) {
                return;
            }
        }
    }
    preview_hide();
}

static void taskbar_btn_cb(lv_event_t *e) {
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    context_close();
    /* A taskbar click always closes the start menu, also when it only
     * minimizes the active window. */
    if (start_open) start_menu_set_open(0);
    int was_active = wm.active;
    ui_wm_task_click(&wm, id);
    if (wm.active != was_active && wm.active >= 0) {
        fprintf(stderr, "valeos: win focus id=%d\n", wm.active);
        fflush(stderr);
    }
    hover_reset();
    preview_hide();
    windows_sync();
    update_focus_for_input();
}

static void focus_window(int id) {
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    ui_wm_focus(&wm, id);
    fprintf(stderr, "valeos: win focus id=%d\n", id);
    fflush(stderr);
    if (start_open) start_menu_set_open(0);
    hover_reset();
    preview_hide();
    windows_sync();
    update_focus_for_input();
}

static void close_window(int id) {
    if (id < 0 || id >= WIN_COUNT) return;
    if (start_open) start_menu_set_open(0);
    hover_reset();
    if (id == WIN_SETTINGS && settings_dirty) settings_revert();
    /* Unsaved notes: ask Save / Discard / Cancel instead of silently dropping
     * the edits (0.1.0-beta.21). */
    if (id == WIN_NOTES && wm.w[id].exists && notes_dirty) {
        notes_pending = NOTES_ACT_CLOSE;
        notes_prompt = NOTES_PROMPT_LEAVE;
        if (wm.active != id) focus_window(id);
        render_window(WIN_NOTES);
        fprintf(stderr, "valeos: notes close prompt dirty=1\n");
        fflush(stderr);
        return;
    }
    if (wm.w[id].exists) {
        char t[48], body[128];
        win_title_for(id, t, sizeof(t));
        if (id != WIN_INSTALL || install_page != IPAGE_INSTALLING) {
            snprintf(body, sizeof(body), "\"%s\" %s", t, L("wurde geschlossen.", "was closed."));
            notify_push(L("Fenster", "Window"), L("Fenster geschlossen", "Window closed"), body, 0);
        }
        window_geom_store(id);
        focus_drop_in(wins[id].win);
        focus_drop_in(wins[id].task_btn);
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
    if (id == WIN_FILES || id == WIN_FILES2) files_reset_window(id);
    if (id == WIN_NOTES) notes_reset_ui();
    preview_hide();
    windows_sync();
    update_focus_for_input();
}

static void update_focus_for_input(void) {
    if (lock_is_active()) { lock_update_focus(); return; }
    /* Amber border marks the field that keys go to (0.1.0-beta.14). */
    if (search_ta) lv_obj_clear_state(search_ta, LV_STATE_FOCUSED);
    if (notes_ta_title) lv_obj_clear_state(notes_ta_title, LV_STATE_FOCUSED);
    if (notes_ta_body) lv_obj_clear_state(notes_ta_body, LV_STATE_FOCUSED);
    if (notes_ta_search) lv_obj_clear_state(notes_ta_search, LV_STATE_FOCUSED);
    if (start_open) {
        kb_focus = search_ta;
        if (search_ta) lv_obj_add_state(search_ta, LV_STATE_FOCUSED);
        return;
    }
    if (wm.w[WIN_INSTALL].exists && !wm.w[WIN_INSTALL].minimized &&
        wm.active == WIN_INSTALL && install_page == IPAGE_CONFIRM && confirm_text) {
        kb_focus = (confirm_active && confirm_pw) ? confirm_pw : confirm_text;
        return;
    }
    if (wm.w[WIN_INSTALL].exists && !wm.w[WIN_INSTALL].minimized &&
        wm.active == WIN_INSTALL && install_page == IPAGE_RESTORE) {
        kb_focus = restore_ta;
        return;
    }
    if ((wm.active == WIN_FILES || wm.active == WIN_FILES2) && wm.w[wm.active].exists &&
        !wm.w[wm.active].minimized) {
        FilesWin *f = wm.active == WIN_FILES ? &flw[0] : &flw[1];
        /* Mark the focused field with the amber border (0.1.0-beta.14): the
         * state used to get lost when the page was rebuilt while searching. */
        if (f->ta_search) lv_obj_clear_state(f->ta_search, LV_STATE_FOCUSED);
        if (f->ta_path) lv_obj_clear_state(f->ta_path, LV_STATE_FOCUSED);
        if (f->input_ta) lv_obj_clear_state(f->input_ta, LV_STATE_FOCUSED);
        if (f->dialog_mode && f->input_ta) {
            kb_focus = f->input_ta;
            lv_obj_add_state(kb_focus, LV_STATE_FOCUSED);
            return;
        }
        if (f->view == 1 && f->edit && f->edit_ta) {
            kb_focus = f->edit_ta;
            lv_obj_add_state(kb_focus, LV_STATE_FOCUSED);
            return;
        }
        if (f->kb_which == 2 && f->ta_search) {
            kb_focus = f->ta_search;
            lv_obj_add_state(kb_focus, LV_STATE_FOCUSED);
            return;
        }
        if (f->kb_which == 1 && f->ta_path) {
            kb_focus = f->ta_path;
            lv_obj_add_state(kb_focus, LV_STATE_FOCUSED);
            return;
        }
        kb_focus = NULL;
        return;
    }
    if (wm.active == WIN_NOTES && wm.w[WIN_NOTES].exists && !wm.w[WIN_NOTES].minimized) {
        if (notes_prompt != NOTES_PROMPT_NONE) {
            kb_focus = NULL;
            return;
        }
        lv_obj_t *ta = notes_focus == 0 ? notes_ta_title : (notes_focus == 1 ? notes_ta_body : notes_ta_search);
        kb_focus = ta;
        if (ta) lv_obj_add_state(ta, LV_STATE_FOCUSED);
        return;
    }
    kb_focus = NULL;
}

/* Open (or focus) the task manager window (0.1.0-beta.13). */
static void open_task_manager(void) {
    if (lock_is_active()) return;
    top_panels_close();
    if (!wm.w[WIN_TASKS].exists) create_window(WIN_TASKS);
    focus_window(WIN_TASKS);
    render_window(WIN_TASKS);
    fprintf(stderr, "valeos: taskmgr open\n");
    fflush(stderr);
    update_chrome();
}

static void open_app(int app) {
    if (app == APP_LOCK) { lock_show(); return; }
    top_panels_close();
    if (app >= 0 && app < APP_COUNT) {
        recent_count = ui_recent_push(recent_apps, recent_count, UI_RECENT_MAX, app);
        fprintf(stderr, "valeos: recent app=%d top=%d count=%d\n", app, recent_apps[0], recent_count);
        fflush(stderr);
    }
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
    } else if (app == APP_NOTES) {
        if (!wm.w[WIN_NOTES].exists) create_window(WIN_NOTES);
        focus_window(WIN_NOTES);
        render_window(WIN_NOTES);
    } else if (app == APP_STORE) {
        if (!wm.w[WIN_STORE].exists) create_window(WIN_STORE);
        focus_window(WIN_STORE);
        render_window(WIN_STORE);
    } else if (app == APP_UPDATE) {
        if (!wm.w[WIN_UPDATE].exists) create_window(WIN_UPDATE);
        focus_window(WIN_UPDATE);
        render_window(WIN_UPDATE);
    } else if (app == APP_FILES) {
        if (!wm.w[WIN_FILES].exists) {
            create_window(WIN_FILES);
            files_enter_window(WIN_FILES);
            focus_window(WIN_FILES);
            render_window(WIN_FILES);
        } else if (!wm.w[WIN_FILES2].exists) {
            /* Second Files window: a smaller window in the lower right corner,
             * so both windows stay visible side by side for drag and drop. */
            create_window(WIN_FILES2);
            wm.w[WIN_FILES2].cur.x = 480;
            wm.w[WIN_FILES2].cur.y = 200;
            wm.w[WIN_FILES2].cur.w = W - 480 - 64;
            wm.w[WIN_FILES2].cur.h = H - 200 - TASK_H - 8;
            files_enter_window(WIN_FILES2);
            wm_apply_rect(WIN_FILES2);
            focus_window(WIN_FILES2);
            windows_sync();
            render_window(WIN_FILES2);
        } else {
            int id = wm.active == WIN_FILES ? WIN_FILES2 : WIN_FILES;
            files_enter_window(id);
            focus_window(id);
            render_window(id);
        }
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
    /* Preview of the open windows (0.1.0-beta.11): every row carries a small
     * map of the screen with the window rectangle drawn in, so halves,
     * quarters and maximized windows are visible at a glance. */
    int sel = ui_alt_tab_selected(&wm, &alt_tab);
    int n = wm.nmru;
    if (n > UI_WIN_MAX) n = UI_WIN_MAX;
    if (n > WIN_COUNT) n = WIN_COUNT;
    const int row_w = 560, row_h = 68, thumb_w = 168, thumb_h = 48;
    int shown = 0;
    for (int i = 0; i < n; i++) {
        int id = wm.mru[i];
        if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) continue;
        int active = id == sel;
        lv_obj_t *row = lv_obj_create(attab_panel);
        lv_obj_set_pos(row, 10, 10 + shown * (row_h + 6));
        lv_obj_set_size(row, row_w, row_h);
        set_style(row, active ? PAL_TASK_ACT : C_BG, active ? C_AMBER : C_LINE, active ? 2 : 1);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *frame = lv_obj_create(row);
        lv_obj_set_pos(frame, 12, 9);
        lv_obj_set_size(frame, thumb_w, thumb_h);
        set_style(frame, C_PANEL, C_LINE, 1);
        lv_obj_clear_flag(frame, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(frame, LV_OBJ_FLAG_CLICKABLE);
        UiRect *r = &wm.w[id].cur;
        int mx = r->x * (thumb_w - 2) / (W > 0 ? W : 1);
        int my = r->y * (thumb_h - 2) / (H > 0 ? H : 1);
        int mw = r->w * (thumb_w - 2) / (W > 0 ? W : 1);
        int mh = r->h * (thumb_h - 2) / (H > 0 ? H : 1);
        if (mw < 6) mw = 6;
        if (mh < 4) mh = 4;
        if (mx + mw > thumb_w - 2) mx = thumb_w - 2 - mw;
        if (my + mh > thumb_h - 2) my = thumb_h - 2 - mh;
        if (mx < 0) mx = 0;
        if (my < 0) my = 0;
        lv_obj_t *mini = lv_obj_create(frame);
        lv_obj_set_pos(mini, mx, my);
        lv_obj_set_size(mini, mw, mh);
        set_style(mini, active ? C_AMBER : C_LINE, active ? C_AMBER : C_MUTED, 1);
        lv_obj_set_style_bg_opa(mini, active ? LV_OPA_60 : LV_OPA_40, 0);
        lv_obj_clear_flag(mini, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(mini, LV_OBJ_FLAG_CLICKABLE);
        make_app_icon_obj(row, win_app_id(id), 196, 20, 28, active ? C_AMBER : C_MUTED);
        char title[48];
        win_title_for(id, title, sizeof(title));
        make_label(row, title, 238, 12, 310, 0, active ? C_TEXT : C_MUTED, &valeos_font_16);
        const char *state = wm.w[id].minimized ? "minimiert" : (id == wm.active ? "aktiv" : "offen");
        char info[96];
        if (!wm.w[id].minimized && wm.w[id].snap != 0)
            snprintf(info, sizeof(info), "%s  ·  %s", state, ui_snap_name(wm.w[id].snap));
        else
            snprintf(info, sizeof(info), "%s", state);
        make_label(row, info, 238, 34, 310, 0, C_MUTED, &valeos_font_14);
        shown++;
    }
    int ph = 20 + shown * (row_h + 6) - 6;
    lv_obj_set_size(attab_panel, row_w + 20, (lv_coord_t)ph);
    lv_obj_set_pos(attab_panel, (W - (row_w + 20)) / 2, WORK_TOP + 40);
    lv_obj_clear_flag(attab_panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(attab_panel);
    update_chrome();
}

static void alt_tab_overlay_hide(void) {
    if (attab_panel) lv_obj_add_flag(attab_panel, LV_OBJ_FLAG_HIDDEN);
    update_chrome();
}

#include "ui_start.inc"
