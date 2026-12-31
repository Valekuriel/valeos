/* ---------- drag and drop between the two Files windows (0.1.0-beta.3) ----------
 * Included from ui_files.inc after ui_files_view.inc.
 * Press on a row and move past FL_DRAG_THRESH starts a drag of the selection
 * (or of the pressed row). Releasing over the other Files window drops the
 * entries into the folder shown there, or into the folder row under the
 * pointer. Without Ctrl the entries are moved, with Ctrl they are copied.
 * Dropping into the same folder does nothing. Keyboard users keep using
 * Kopieren/Ausschneiden and Einfuegen.
 * 0.1.0-beta.14: while dragging, the target window gets an outline and a
 * label: amber for an allowed drop ("Verschieben nach Bilder"), red with the
 * reason for a refused one (same folder, trash view, list not shown, folder
 * into itself). A refused drop also reports the reason in the status line. */

static void fl_drag_point(int *px, int *py) {
    lv_indev_t *ind = lv_indev_get_act();
    lv_point_t p = { 0, 0 };
    if (ind) lv_indev_get_point(ind, &p);
    *px = p.x;
    *py = p.y;
}

/* Visible content rectangle (screen coordinates) of a window, without title. */
static int fl_win_content_rect(int id, UiRect *out) {
    if (id < 0 || id >= WIN_COUNT) return 0;
    if (!wm.w[id].exists || wm.w[id].minimized || !wins[id].content) return 0;
    UiRect r = wm.w[id].cur;
    r.y += TITLE_H;
    r.h -= TITLE_H;
    if (out) *out = r;
    return 1;
}

/* The other Files window (context != k) that is visible under (px, py). */
static int fl_other_files_window(int k, int px, int py, UiRect *out) {
    for (int o = 0; o < 2; o++) {
        if (o == k) continue;
        int id = files_win_of_ctx(o);
        UiRect r;
        if (!fl_win_content_rect(id, &r)) continue;
        if (px < r.x || px >= r.x + r.w || py < r.y || py >= r.y + r.h) continue;
        if (out) *out = r;
        return o;
    }
    return -1;
}

/* Resolved drop target under the pointer. */
typedef struct {
    int o;              /* files context of the target window, -1 for none */
    int plan;           /* ui_dnd_plan result: 1 move, 2 copy */
    UiRect content;     /* target window content rectangle, to outline */
    char dir[1024];     /* destination folder (normalized) */
    char name[UI_FILE_NAME]; /* folder name shown in the hint, "/" for root */
    const char *why;    /* reason text when the drop is refused */
} FlDropTarget;

/* Resolve the drop target under (px, py). Returns 1 when the drop is allowed
 * and fills t, 0 when the pointer is not over the other Files window, -1 when
 * a Files window is under the pointer but refuses the drop (t->why says why
 * and t->content is the rectangle to mark). */
static int fl_drop_target(int k, int px, int py, int copy, FlDropTarget *t) {
    memset(t, 0, sizeof(*t));
    t->o = -1;
    int o = fl_other_files_window(k, px, py, &t->content);
    if (o < 0) return 0;
    t->o = o;
    FilesWin *src = &flw[k];
    FilesWin *dst = &flw[o];
    if (strcmp(src->path, files_trash()) == 0) {
        t->why = "Aus dem Papierkorb kann nichts abgelegt werden.";
        return -1;
    }
    if (dst->view != 0 || dst->dialog_mode != 0) {
        t->why = "Das Zielfenster zeigt keine Ordnerliste.";
        return -1;
    }
    if (strcmp(dst->path, files_trash()) == 0) {
        t->why = "In den Papierkorb bitte „Löschen“ nutzen.";
        return -1;
    }
    /* Local coordinates in the target window: a folder row under the pointer
     * becomes the target folder, everything else uses the folder shown there. */
    int lx = px - t->content.x;
    int ly = py - t->content.y;
    int dst_row = -1;
    if (dst->list && lx >= FL_SIDE_W + 8 && lx < t->content.w - 14 &&
        ly >= FL_LIST_Y && ly < t->content.h - FL_BAR_H - FL_TAB_H - 4) {
        int sy = (int)lv_obj_get_scroll_y(dst->list);
        int rel = ly - FL_LIST_Y + sy;
        int row = rel / FL_ROW_H;
        if (row >= 0 && row < dst->count && rel - row * FL_ROW_H < FL_ROW_H - 2) dst_row = row;
    }
    char want[1024];
    if (dst_row >= 0 && dst->entries[dst_row].is_dir) {
        if (ui_path_join_rel(dst->path, dst->entries[dst_row].name, want, sizeof(want)) != 0) {
            t->why = "Der Zielordner ist ungültig.";
            return -1;
        }
    } else {
        snprintf(want, sizeof(want), "%s", dst->path);
    }
    int plan = ui_dnd_plan(src->path, want, copy, t->dir, sizeof(t->dir));
    t->plan = plan;
    if (plan == 0) {
        t->why = "Quelle und Ziel sind derselbe Ordner.";
        return -1;
    }
    if (plan < 0) {
        t->why = "Der Zielordner ist ungültig.";
        return -1;
    }
    const char *nb = ui_path_base(t->dir);
    fl_copy(t->name, sizeof(t->name), nb[0] ? nb : "/");
    return 1;
}

/* 1 when the drag carries exactly one folder that would land inside itself. */
static int fl_drag_one_self(FilesWin *src, int rowsrc, const char *dst_dir) {
    int use_sel = rowsrc >= 0 && rowsrc < src->count && ui_sel_has(&src->sel, rowsrc);
    int n = 0, self = 0;
    for (int i = 0; i < src->count; i++) {
        if (use_sel ? !ui_sel_has(&src->sel, i) : i != rowsrc) continue;
        n++;
        if (n == 1) {
            struct stat st;
            char p[700];
            if (ui_path_join_rel(src->path, src->entries[i].name, p, sizeof(p)) == 0 &&
                lstat(p, &st) == 0 && S_ISDIR(st.st_mode) && ui_move_into_self(p, dst_dir))
                self = 1;
        }
    }
    return n == 1 && self;
}

/* ---------- drop target hint (0.1.0-beta.14) ---------- */
static lv_obj_t *fl_drop_hint, *fl_drop_hint_lbl;
static lv_timer_t *fl_drop_timer;
static int fl_drop_ctx = -1;

static void fl_drop_hint_hide(void) {
    if (fl_drop_hint) lv_obj_add_flag(fl_drop_hint, LV_OBJ_FLAG_HIDDEN);
}

static void fl_drop_timer_stop(void) {
    if (fl_drop_timer) {
        lv_timer_del(fl_drop_timer);
        fl_drop_timer = NULL;
    }
    fl_drop_ctx = -1;
}

static void fl_drop_hint_show(const FlDropTarget *t, int ok, const char *text) {
    if (!fl_drop_hint) {
        fl_drop_hint = lv_obj_create(lv_layer_top());
        lv_obj_clear_flag(fl_drop_hint, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(fl_drop_hint, LV_OBJ_FLAG_SCROLLABLE);
        set_style(fl_drop_hint, C_AMBER, C_AMBER, 3);
        lv_obj_set_style_bg_opa(fl_drop_hint, LV_OPA_10, 0);
        fl_drop_hint_lbl = lv_label_create(fl_drop_hint);
        lv_obj_set_style_text_font(fl_drop_hint_lbl, &valeos_font_20, 0);
        lv_obj_set_style_text_color(fl_drop_hint_lbl, lv_color_hex(C_TEXT), 0);
        lv_obj_center(fl_drop_hint_lbl);
    }
    uint32_t col = ok ? C_AMBER : C_RED;
    lv_obj_set_style_bg_color(fl_drop_hint, lv_color_hex(col), 0);
    lv_obj_set_style_border_color(fl_drop_hint, lv_color_hex(col), 0);
    lv_obj_set_style_bg_opa(fl_drop_hint, ok ? LV_OPA_10 : LV_OPA_20, 0);
    lv_obj_set_pos(fl_drop_hint, (lv_coord_t)t->content.x, (lv_coord_t)t->content.y);
    lv_obj_set_size(fl_drop_hint, (lv_coord_t)t->content.w, (lv_coord_t)t->content.h);
    if (fl_drop_hint_lbl) lv_label_set_text(fl_drop_hint_lbl, text ? text : "");
    lv_obj_clear_flag(fl_drop_hint, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(fl_drop_hint);
}

static void fl_drop_hint_update(int rowsrc, int px, int py) {
    int k = fl_drop_ctx;
    if (k < 0 || k > 1) return;
    FlDropTarget t;
    int v = fl_drop_target(k, px, py, ctrl_down, &t);
    if (v == 0) {
        fl_drop_hint_hide();
        return;
    }
    int ok = v == 1;
    char text[200];
    if (ok && fl_drag_one_self(&flw[k], rowsrc, t.dir)) {
        ok = 0;
        snprintf(text, sizeof(text), "Ordner kann nicht in sich selbst");
    } else if (ok) {
        ui_drop_label(ctrl_down, t.name, text, sizeof(text));
    } else {
        snprintf(text, sizeof(text), "%s", t.why ? t.why : "Kein gültiges Ziel");
    }
    fl_drop_hint_show(&t, ok, text);
}

/* Follows the pointer while a row drag is running (50 ms timer): the outline
 * can change when the pointer moves to another window or folder row. */
static void fl_drop_tick_cb(lv_timer_t *tm) {
    (void)tm;
    int k = fl_drop_ctx;
    if (k < 0 || k > 1 || !flw[k].drag_active) {
        fl_drop_hint_hide();
        fl_drop_timer_stop();
        return;
    }
    /* Outside an event there is no active LVGL indev, so use the pointer
     * position the shell already tracks. */
    fl_drop_hint_update(flw[k].drag_row, pointer_x, pointer_y);
}

static void files_drop_at(int rowsrc, int px, int py) {
    int k = (int)(F - flw);
    if (k < 0 || k > 1) return;
    FilesWin *src = &flw[k];
    FlDropTarget t;
    int v = fl_drop_target(k, px, py, ctrl_down, &t);
    if (v == 0) return; /* not over the other Files window: nothing happens */
    if (v < 0) {
        /* Refused target: say why instead of ignoring the drop (0.1.0-beta.14). */
        fprintf(stderr, "valeos: files dnd reject reason=\"%s\"\n", t.why ? t.why : "");
        fflush(stderr);
        F = src;
        fl_say("Kein gültiges Ziel", t.why ? t.why : "Kein gültiges Ziel.", 0);
        return;
    }
    int o = t.o;
    FilesWin *dst = &flw[o];
    const char *dst_dir = t.dir;
    int copy = t.plan == 2;
    /* Dragged entries: the selection when the pressed row is part of it,
     * otherwise just the pressed row. */
    int use_sel = rowsrc >= 0 && rowsrc < src->count && ui_sel_has(&src->sel, rowsrc);
    static char paths[FL_CLIP_MAX][700];
    int n = 0;
    for (int i = 0; i < src->count && i < src->sel.n && n < FL_CLIP_MAX; i++) {
        if (use_sel ? !ui_sel_has(&src->sel, i) : i != rowsrc) continue;
        char p[700];
        if (ui_path_join_rel(src->path, src->entries[i].name, p, sizeof(p)) != 0) continue;
        fl_copy(paths[n], sizeof(paths[0]), p);
        n++;
    }
    if (n < 1) return;
    int done = 0, failed = 0, undo_n = 0;
    char err[240];
    char one[120];
    static char undo_from[FL_UNDO_MAX][700];
    static char undo_to[FL_UNDO_MAX][700];
    err[0] = 0;
    one[0] = 0;
    for (int i = 0; i < n; i++) {
        const char *base = ui_path_base(paths[i]);
        {
            FilesWin *save = F;
            F = dst;
            fl_progress(i + 1, n, copy ? "Kopiere" : "Verschiebe", base);
            F = save;
        }
        char to[700];
        if (!base[0] || ui_path_join(dst_dir, base, to, sizeof(to)) != 0) {
            failed++;
            if (!err[0]) snprintf(err, sizeof(err), "\"%s\": Ungültiger Name", base);
            continue;
        }
        if (!strcmp(paths[i], to)) {
            /* Already in the target folder. */
            failed++;
            if (!err[0]) snprintf(err, sizeof(err), "\"%s\" liegt schon im Zielordner.", base);
            continue;
        }
        /* A folder cannot be moved or copied into itself or a subfolder
         * (0.1.0-beta.14): copying would recurse into its own new copy. */
        struct stat st0;
        if (lstat(paths[i], &st0) == 0 && S_ISDIR(st0.st_mode) && ui_move_into_self(paths[i], dst_dir)) {
            failed++;
            if (!err[0]) snprintf(err, sizeof(err), "\"%s\" kann nicht in sich selbst %s werden.",
                                  base, copy ? "kopiert" : "verschoben");
            continue;
        }
        struct stat st;
        if (lstat(to, &st) == 0) {
            failed++;
            if (!err[0]) snprintf(err, sizeof(err), "\"%s\" gibt es im Zielordner schon.", base);
            continue;
        }
        int ok = 0;
        int e = 0;
        if (copy) {
            ok = fl_copy_tree(paths[i], to, 0) == 0;
            e = errno;
        } else {
            ok = rename(paths[i], to) == 0;
            e = errno;
            if (!ok && e == EXDEV) {
                if (fl_copy_tree(paths[i], to, 0) == 0 && fl_remove_tree(paths[i], 0) == 0) ok = 1;
                else e = errno;
            }
        }
        if (ok) {
            done++;
            if (!one[0]) snprintf(one, sizeof(one), "\"%s\"", base);
            if (undo_n < FL_UNDO_MAX) {
                fl_copy(undo_from[undo_n], sizeof(undo_from[0]), paths[i]);
                fl_copy(undo_to[undo_n], sizeof(undo_to[0]), to);
                undo_n++;
            }
        } else {
            failed++;
            if (!err[0]) snprintf(err, sizeof(err), "\"%s\": %s", base, fl_errtext(e));
        }
    }
    if (undo_n > 0) fl_undo_push(src, copy, undo_from, undo_to, undo_n);
    const char *where = t.name;
    fprintf(stderr, "valeos: files dnd from=\"%s\" to=\"%s\" n=%d copy=%d moved=%d failed=%d\n",
            ui_path_base(src->path), where, n, copy, done, failed);
    fflush(stderr);
    char body[320];
    if (failed == 0) {
        if (done == 1) snprintf(body, sizeof(body), "%s wurde nach %s %s.", one, where, copy ? "kopiert" : "verschoben");
        else snprintf(body, sizeof(body), "%d Einträge wurden nach %s %s.", done, where, copy ? "kopiert" : "verschoben");
        if (done > undo_n)
            snprintf(body + strlen(body), sizeof(body) - strlen(body),
                     " Strg+Z nimmt die ersten %d zurück.", undo_n);
        F = src;
        fl_say(copy ? "Kopiert" : "Verschoben", body, 1);
    } else if (done > 0) {
        snprintf(body, sizeof(body), "%d %s, %d nicht: %s", done, copy ? "kopiert" : "verschoben", failed, err);
        F = src;
        fl_say(copy ? "Teilweise kopiert" : "Teilweise verschoben", body, 0);
    } else {
        F = src;
        fl_say(copy ? "Kopieren fehlgeschlagen" : "Verschieben fehlgeschlagen", err, 2);
    }
    int src_id = files_win_of_ctx(k);
    int dst_id = files_win_of_ctx(o);
    files_reload_window(dst_id);
    files_reload_window(src_id);
}

static void fl_row_pressed_cb(lv_event_t *e) {
    fl_event_use(e);
    /* Pressing a row also makes its window the active one, so keyboard
     * shortcuts such as Ctrl+Z apply to the window the user just used. */
    int wk = (int)(F - flw);
    int wid = files_win_of_ctx(wk);
    if (wid >= 0 && wm.active != wid && wm.w[wid].exists && !wm.w[wid].minimized) focus_window(wid);
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    fl_drag_row = idx;
    fl_drag_active = 0;
    fl_drag_dot = 0;
    fl_drag_point(&fl_drag_x, &fl_drag_y);
}

/* While a row drag is running the list must not scroll away under the
 * pointer, so LVGL's scroll flag is paused until the button is released. */
static void fl_drag_pause_scroll(int pause) {
    if (!fl_list) return;
    if (pause) lv_obj_clear_flag(fl_list, LV_OBJ_FLAG_SCROLLABLE);
    else lv_obj_add_flag(fl_list, LV_OBJ_FLAG_SCROLLABLE);
}

static void fl_row_pressing_cb(lv_event_t *e) {
    fl_event_use(e);
    if (fl_drag_row < 0) return;
    int px, py;
    fl_drag_point(&px, &py);
    if (!fl_drag_active) {
        int dx = px - fl_drag_x, dy = py - fl_drag_y;
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dx + dy < FL_DRAG_THRESH) return;
        fl_drag_active = 1;
        fl_drag_dot = 0;
        fl_drag_pause_scroll(1);
        fl_drop_ctx = (int)(F - flw);
        if (fl_drop_ctx < 0 || fl_drop_ctx > 1) fl_drop_ctx = -1;
        if (fl_drop_ctx >= 0 && !fl_drop_timer)
            fl_drop_timer = lv_timer_create(fl_drop_tick_cb, 50, NULL);
    }
    fl_drop_hint_update(fl_drag_row, px, py);
}

static void fl_row_released_cb(lv_event_t *e) {
    fl_event_use(e);
    int was_drag = fl_drag_active;
    int row = fl_drag_row;
    fl_drag_row = -1;
    fl_drag_active = 0;
    if (was_drag) {
        fl_drag_pause_scroll(0);
        fl_drop_hint_hide();
        fl_drop_timer_stop();
    }
    if (!was_drag) return;
    int px, py;
    fl_drag_point(&px, &py);
    fl_drag_dot = 1; /* the matching CLICKED event belongs to the drag */
    files_drop_at(row, px, py);
}

static void fl_row_presslost_cb(lv_event_t *e) {
    fl_event_use(e);
    if (fl_drag_active) fl_drag_pause_scroll(0);
    fl_drop_hint_hide();
    fl_drop_timer_stop();
    fl_drag_row = -1;
    fl_drag_active = 0;
}
