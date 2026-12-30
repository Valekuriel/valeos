/* ---------- notifications: store glue, toast, notification centre ----------
 * Included from ui.c after ui_shell.inc. The store itself (ui_notify_*) is pure
 * logic in ui_logic.c and unit-tested; this file only draws it and routes the
 * real actions of the shell (sign-in, window close/minimize, network change,
 * install/update, file errors, settings) into it. */
static UiNotifyCenter notify;
static lv_obj_t *notif_backdrop, *notif_panel, *notif_rows, *notif_dnd_btn;
static lv_obj_t *toast_obj;
static lv_timer_t *toast_timer;
static void toast_popup(const char *app, const char *title, const char *body, int kind);
static void toast_close(void);
static void notif_build(void);

static uint32_t notify_kind_color(int kind) {
    return kind == 1 ? C_GREEN : (kind == 2 ? C_RED : C_AMBER);
}

/* Short system tone for a new notification: PC speaker bell on the first VT,
 * gated by the sound switch and the volume (0 = silent). The QEMU test VM has
 * no speaker, so the serial log line is the observable proof of the gate. */
static void notify_sound(void) {
    int vol = ui_volume_effective(settings.volume, settings.muted);
    if (!settings.sound || vol <= 0) {
        fprintf(stderr, "valeos: sound off (sound=%d volume=%d muted=%d)\n", settings.sound, vol, settings.muted);
        fflush(stderr);
        return;
    }
    int fd = open("/dev/tty1", O_WRONLY | O_NONBLOCK);
    if (fd >= 0) {
        (void)!write(fd, "\a", 1);
        close(fd);
    }
    fprintf(stderr, "valeos: sound beep volume=%d\n", vol);
    fflush(stderr);
}

static void notif_update_badge(void);

/* Add one notification and show the toast unless "Do not disturb" is on. */
static void notify_push(const char *app, const char *title, const char *body, int kind) {
    if (!settings.notify_allowed) {
        /* Notifications switched off in Settings (0.1.0-beta.11). */
        fprintf(stderr, "valeos: notify blocked app=\"%s\"\n", app ? app : "");
        fflush(stderr);
        return;
    }
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    int toast = ui_notify_push(&notify, app, title, body, kind, tm.tm_hour * 60 + tm.tm_min);
    int unread = ui_notify_unread(&notify);
    fprintf(stderr, "valeos: notify app=\"%s\" kind=%d toast=%d dnd=%d unread=%d\n",
            app ? app : "", kind, toast, notify.dnd, unread);
    fflush(stderr);
    notif_update_badge();
    if (notif_is_open) {
        notif_close();
        notif_toggle();
    }
    if (toast) {
        toast_popup(app, title, body, kind);
        if (!lock_is_active()) notify_sound();
    }
}

/* Old callers (install result, start-menu hints) keep working: a plain message
 * becomes a ValeOS notification with a toast. */
static void toast_show(const char *msg, int ok) {
    notify_push("ValeOS", "", msg ? msg : "", ok ? 1 : 2);
}

static void toast_close(void) {
    if (toast_timer) { lv_timer_del(toast_timer); toast_timer = NULL; }
    if (toast_obj) { lv_obj_del(toast_obj); toast_obj = NULL; }
}

static void toast_timer_cb(lv_timer_t *t) {
    (void)t;
    toast_timer = NULL;
    toast_close();
}

/* Deleting the clicked object from inside its own event is deferred to the
 * next LVGL timer pass (no extra timer, lv_async_call). */
static void toast_click_async(void *p) {
    (void)p;
    toast_close();
    if (!notif_is_open) notif_toggle();
}

static void toast_click_cb(lv_event_t *e) {
    (void)e;
    lv_async_call(toast_click_async, NULL);
}

/* Bottom-right toast above the taskbar: app, title, body. Click opens the centre. */
static void toast_popup(const char *app, const char *title, const char *body, int kind) {
    toast_close();
    if (!title) title = "";
    if (!body) body = "";
    if (!title[0] && body[0]) { title = body; body = ""; }
    int tw = 372, th = body[0] ? 88 : 64;
    int ty = (settings.taskbar_top ? WORK_TOP + (H - TOP_H - TASK_H) : H - TASK_H) - th - 14;
    toast_obj = lv_btn_create(lv_layer_top());
    lv_obj_set_pos(toast_obj, W - tw - 12, ty);
    lv_obj_set_size(toast_obj, tw, th);
    style_button(toast_obj, C_PANEL, C_LINE, C_HOVER);
    lv_obj_clear_flag(toast_obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(toast_obj, toast_click_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *bar = lv_obj_create(toast_obj);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 4, th);
    set_style(bar, notify_kind_color(kind), notify_kind_color(kind), 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    make_label(toast_obj, app && app[0] ? app : "ValeOS", 16, 8, tw - 32, 0, notify_kind_color(kind), &valeos_font_14);
    make_label(toast_obj, title, 16, body[0] ? 28 : 30, tw - 32, 0, C_TEXT, &valeos_font_16);
    if (body[0]) make_label(toast_obj, body, 16, 50, tw - 32, 0, C_MUTED, &valeos_font_14);
    lv_obj_move_foreground(toast_obj);
    if (lock_overlay && lock_is_active()) lv_obj_move_foreground(lock_overlay);
    toast_timer = lv_timer_create(toast_timer_cb, 4500, NULL);
    /* One-shot (0.1.0-beta.14): before, the timer repeated forever, kept
     * waking the UI every 4.5 s and could close a newer toast early when an
     * older toast's timer fired. */
    if (toast_timer) lv_timer_set_repeat_count(toast_timer, 1);
}

/* ---------- notification centre ---------- */
#define NOTIF_W 396

static void notif_update_badge(void) {
    if (!notif_badge || !notif_badge_lbl) return;
    int u = ui_notify_unread(&notify);
    if (u > 0) {
        char b[8];
        snprintf(b, sizeof(b), "%d", u > 9 ? 9 : u);
        lv_label_set_text(notif_badge_lbl, b);
        lv_obj_clear_flag(notif_badge, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(notif_badge, LV_OBJ_FLAG_HIDDEN);
    }
}

static void notif_close_async(void *p) {
    (void)p;
    notif_close();
}

static void notif_rebuild_async(void *p) {
    (void)p;
    notif_close();
    notif_toggle();
}

static void notif_backdrop_cb(lv_event_t *e) {
    (void)e;
    lv_async_call(notif_close_async, NULL);
}

static void notif_consume_cb(lv_event_t *e) { (void)e; }

static void notif_build(void);

static void notif_clock_text(int hhmm, char *out, size_t n) {
    int h = hhmm / 60, m = hhmm % 60;
    if (h < 0 || h > 23 || m < 0 || m > 59) { snprintf(out, n, "--:--"); return; }
    if (ui_fmt_clock_mode(h, m, settings.clock12, out, n) != 0) snprintf(out, n, "--:--");
}

static void notif_close_cb(lv_event_t *e) {
    (void)e;
    lv_async_call(notif_close_async, NULL);
}

static void notif_clear_cb(lv_event_t *e) {
    (void)e;
    ui_notify_clear(&notify);
    fprintf(stderr, "valeos: notify cleared\n");
    fflush(stderr);
    notif_update_badge();
    lv_async_call(notif_rebuild_async, NULL);
}

static void notif_dnd_cb(lv_event_t *e) {
    (void)e;
    ui_notify_set_dnd(&notify, !notify.dnd);
    fprintf(stderr, "valeos: dnd=%d\n", notify.dnd);
    fflush(stderr);
    lv_async_call(notif_rebuild_async, NULL);
}

/* Row callbacks: user data is the entry index. Click marks read, X dismisses. */
static void notif_row_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= notify.count) return;
    ui_notify_mark_read(&notify, idx);
    fprintf(stderr, "valeos: notify read idx=%d unread=%d\n", idx, ui_notify_unread(&notify));
    fflush(stderr);
    notif_update_badge();
    lv_async_call(notif_rebuild_async, NULL);
}

static void notif_row_close_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    ui_notify_dismiss(&notify, idx);
    fprintf(stderr, "valeos: notify dismissed idx=%d left=%d unread=%d\n", idx, notify.count, ui_notify_unread(&notify));
    fflush(stderr);
    notif_update_badge();
    lv_async_call(notif_rebuild_async, NULL);
}

/* Flat bell-like mark for an entry: a small square and a bar. No emoji. */
static void notif_icon(lv_obj_t *parent, int x, int y, uint32_t color) {
    lv_obj_t *a = lv_obj_create(parent);
    lv_obj_set_pos(a, x + 5, y + 2);
    lv_obj_set_size(a, 18, 16);
    set_style(a, color, color, 0);
    lv_obj_clear_flag(a, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(a, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_set_pos(b, x + 2, y + 18);
    lv_obj_set_size(b, 24, 4);
    set_style(b, color, color, 0);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_set_pos(c, x + 11, y + 22);
    lv_obj_set_size(c, 6, 4);
    set_style(c, color, color, 0);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
}

/* Build the panel (backdrop + panel) from the current store. */
static void notif_build(void) {
    if (lock_is_active()) return;
    if (context_is_open) context_close();
    if (start_open) start_menu_set_open(0);
    top_panels_close();
    preview_hide();
    int work_y, work_h;
    ui_work_area(H, settings.taskbar_top, TOP_H, TASK_H, &work_y, &work_h);
    notif_backdrop = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(notif_backdrop, 0, 0);
    lv_obj_set_size(notif_backdrop, W, H);
    set_style(notif_backdrop, C_BG, C_BG, 0);
    lv_obj_set_style_bg_opa(notif_backdrop, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(notif_backdrop, 0, 0);
    lv_obj_clear_flag(notif_backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(notif_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(notif_backdrop, notif_backdrop_cb, LV_EVENT_CLICKED, NULL);

    int ph = work_h - 16;
    notif_panel = lv_obj_create(notif_backdrop);
    lv_obj_set_pos(notif_panel, W - NOTIF_W - 8, work_y + 8);
    lv_obj_set_size(notif_panel, NOTIF_W, ph);
    set_style(notif_panel, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(notif_panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(notif_panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(notif_panel, notif_consume_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *bar = lv_obj_create(notif_panel);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, NOTIF_W - 2, 3);
    set_style(bar, C_AMBER, C_AMBER, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    make_label(notif_panel, L("Benachrichtigungen", "Notifications"), 16, 14, NOTIF_W - 70, 0, C_TEXT, &valeos_font_20);
    make_btn(notif_panel, "×", NOTIF_W - 46, 12, 32, 32, 0, notif_close_cb, NULL);
    make_btn(notif_panel, L("Alle löschen", "Clear all"), NOTIF_W - 164, 52, 148, 34, 0, notif_clear_cb, NULL);

    make_label(notif_panel, L("Nicht stören", "Do not disturb"), 16, 56, 200, 0, C_TEXT, &valeos_font_16);
    notif_dnd_btn = make_btn(notif_panel, notify.dnd ? L("An", "On") : L("Aus", "Off"), 16, 84, 92, 34,
                             notify.dnd, notif_dnd_cb, NULL);
    (void)notif_dnd_btn;
    make_label(notif_panel, notify.dnd ? L("Sammelt neue Meldungen, ohne Einblendung.", "Collects new notices without toasts.")
                                       : L("Neue Meldungen werden eingeblendet.", "New notices are shown as toasts."),
               122, 94, NOTIF_W - 138, 0, C_MUTED, &valeos_font_14);

    lv_obj_t *sep = lv_obj_create(notif_panel);
    lv_obj_set_pos(sep, 0, 132);
    lv_obj_set_size(sep, NOTIF_W - 2, 1);
    set_style(sep, C_LINE, C_LINE, 0);
    lv_obj_clear_flag(sep, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(sep, LV_OBJ_FLAG_SCROLLABLE);

    notif_rows = lv_obj_create(notif_panel);
    lv_obj_set_pos(notif_rows, 0, 140);
    lv_obj_set_size(notif_rows, NOTIF_W - 2, ph - 148);
    set_style(notif_rows, C_PANEL, C_PANEL, 0);
    lv_obj_set_style_pad_all(notif_rows, 0, 0);
    lv_obj_clear_flag(notif_rows, LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_set_scroll_dir(notif_rows, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(notif_rows, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_bg_color(notif_rows, lv_color_hex(C_LINE), LV_PART_SCROLLBAR);
    lv_obj_set_style_width(notif_rows, 6, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(notif_rows, 0, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(notif_rows, LV_OPA_COVER, LV_PART_SCROLLBAR);

    if (notify.count == 0) {
        make_label(notif_rows, L("Keine Benachrichtigungen.", "No notifications."), 16, 8, NOTIF_W - 48, 0,
                   C_MUTED, &valeos_font_14);
    }
    int row_h = 88, row_w = NOTIF_W - 20;
    for (int i = 0; i < notify.count; i++) {
        const UiNotice *n = &notify.n[i];
        lv_obj_t *row = lv_btn_create(notif_rows);
        lv_obj_set_pos(row, 8, i * (row_h + 4));
        lv_obj_set_size(row, row_w, row_h);
        uint32_t kc = notify_kind_color(n->kind);
        style_button(row, C_BG, n->unread ? PAL_UNREAD : C_LINE, C_HOVER);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(row, notif_row_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        if (n->unread) {
            lv_obj_t *mark = lv_obj_create(row);
            lv_obj_set_pos(mark, 0, 0);
            lv_obj_set_size(mark, 4, row_h - 2);
            set_style(mark, C_AMBER, C_AMBER, 0);
            lv_obj_clear_flag(mark, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_clear_flag(mark, LV_OBJ_FLAG_SCROLLABLE);
        }
        notif_icon(row, 12, 12, kc);
        make_label(row, n->app, 52, 6, 180, 0, kc, &valeos_font_14);
        char tm[24];
        notif_clock_text(n->hhmm, tm, sizeof(tm));
        lv_obj_t *tl = make_label(row, tm, row_w - 136, 6, 78, 0, C_MUTED, &valeos_font_14);
        lv_obj_set_style_text_align(tl, LV_TEXT_ALIGN_RIGHT, 0);
        make_label(row, n->title, 52, 24, row_w - 100, 22, C_TEXT, &valeos_font_16);
        make_label(row, n->body, 52, 46, row_w - 66, 38, C_MUTED, &valeos_font_14);
        lv_obj_t *xb = make_btn(row, "×", row_w - 42, 8, 30, 30, 0, notif_row_close_cb, (void *)(intptr_t)i);
        (void)xb;
        if (!n->unread) {
            lv_obj_set_style_bg_color(row, lv_color_hex(0x1f1e1c), 0);
        }
    }
    /* The bars stay above the backdrop so the clock and Start remain usable. */
    lv_obj_move_foreground(notif_backdrop);
    if (topbar) lv_obj_move_foreground(topbar);
    if (taskbar) lv_obj_move_foreground(taskbar);
    if (win_preview) lv_obj_move_foreground(win_preview);
    notif_is_open = 1;
    update_chrome();
}

static void notif_close(void) {
    if (notif_backdrop) {
        lv_obj_del(notif_backdrop);
        notif_backdrop = NULL;
        notif_panel = NULL;
        notif_rows = NULL;
        notif_dnd_btn = NULL;
    }
    if (notif_is_open) {
        notif_is_open = 0;
        update_chrome();
    }
}

static void notif_toggle(void) {
    if (notif_is_open) notif_close();
    else notif_build();
}
