/* ---------- drag and drop between the two Files windows (0.1.0-beta.3) ----------
 * Included from ui_files.inc after ui_files_view.inc.
 * Press on a row and move past FL_DRAG_THRESH starts a drag of the selection
 * (or of the pressed row). Releasing over the other Files window drops the
 * entries into the folder shown there, or into the folder row under the
 * pointer. Without Ctrl the entries are moved, with Ctrl they are copied.
 * Dropping into the same folder does nothing. Keyboard users keep using
 * Kopieren/Ausschneiden and Einfuegen. */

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

static void files_drop_at(int rowsrc, int px, int py) {
    int k = (int)(F - flw);
    if (k < 0 || k > 1) return;
    FilesWin *src = &flw[k];
    UiRect dr;
    int o = fl_other_files_window(k, px, py, &dr);
    if (o < 0) return;
    FilesWin *dst = &flw[o];
    if (dst->view != 0 || dst->dialog_mode != 0) return;
    /* Local coordinates in the target window: a folder row under the pointer
     * becomes the target folder, everything else uses the folder shown there. */
    int lx = px - dr.x;
    int ly = py - dr.y;
    int dst_row = -1;
    if (dst->list && lx >= FL_SIDE_W + 8 && lx < dr.w - 14 && ly >= FL_LIST_Y && ly < dr.h - FL_BAR_H - 4) {
        int sy = (int)lv_obj_get_scroll_y(dst->list);
        int rel = ly - FL_LIST_Y + sy;
        int row = rel / FL_ROW_H;
        if (row >= 0 && row < dst->count && rel - row * FL_ROW_H < FL_ROW_H - 2) dst_row = row;
    }
    char want[1024];
    if (dst_row >= 0 && dst->entries[dst_row].is_dir) {
        if (ui_path_join_rel(dst->path, dst->entries[dst_row].name, want, sizeof(want)) != 0) return;
    } else {
        snprintf(want, sizeof(want), "%s", dst->path);
    }
    char dst_dir[1024];
    int plan = ui_dnd_plan(src->path, want, ctrl_down, dst_dir, sizeof(dst_dir));
    if (plan <= 0) return; /* same folder or invalid target: nothing happens */
    int copy = plan == 2;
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
    const char *to_name = ui_path_base(dst_dir);
    char where[80];
    snprintf(where, sizeof(where), "\"%s\"", to_name[0] ? to_name : "/");
    fprintf(stderr, "valeos: files dnd from=\"%s\" to=\"%s\" n=%d copy=%d moved=%d failed=%d\n",
            ui_path_base(src->path), to_name[0] ? to_name : "/", n, copy, done, failed);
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
    if (fl_drag_row < 0 || fl_drag_active) return;
    int px, py;
    fl_drag_point(&px, &py);
    int dx = px - fl_drag_x, dy = py - fl_drag_y;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (dx + dy < FL_DRAG_THRESH) return;
    fl_drag_active = 1;
    fl_drag_dot = 0;
    fl_drag_pause_scroll(1);
}

static void fl_row_released_cb(lv_event_t *e) {
    fl_event_use(e);
    int was_drag = fl_drag_active;
    int row = fl_drag_row;
    fl_drag_row = -1;
    fl_drag_active = 0;
    if (was_drag) fl_drag_pause_scroll(0);
    if (!was_drag) return;
    int px, py;
    fl_drag_point(&px, &py);
    fl_drag_dot = 1; /* the matching CLICKED event belongs to the drag */
    files_drop_at(row, px, py);
}

static void fl_row_presslost_cb(lv_event_t *e) {
    fl_event_use(e);
    if (fl_drag_active) fl_drag_pause_scroll(0);
    fl_drag_row = -1;
    fl_drag_active = 0;
}
