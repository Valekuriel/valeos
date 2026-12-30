/* ---------- undo for move and copy actions (0.1.0-beta.4) ----------
 * Included from ui_files.inc after ui_files_view.inc (files_paste records
 * batches) and before ui_files_dnd.inc (drop records batches too).
 * Every move or copy in a Files window (paste, cut+paste, drag and drop)
 * pushes one batch with the absolute source and target paths onto the undo
 * stack of that window. Ctrl+Z (or "Rueckgaengig" in the list context menu)
 * takes the newest batch: a copy is removed again, a move is moved back and
 * an entry deleted to the trash is moved back out of the trash.
 * Undo never overwrites: a target that exists again is reported as failed. */

static void fl_undo_push(FilesWin *w, int copy, char from[][700], char to[][700], int n) {
    if (!w || n < 1) return;
    if (n > FL_UNDO_MAX) n = FL_UNDO_MAX;
    if (w->undo_n >= FL_UNDO_DEPTH) {
        /* Drop the oldest batch so the newest one always fits. */
        for (int i = 1; i < FL_UNDO_DEPTH; i++) w->undo[i - 1] = w->undo[i];
        w->undo_n = FL_UNDO_DEPTH - 1;
    }
    FlUndoBatch *b = &w->undo[w->undo_n];
    memset(b, 0, sizeof(*b));
    b->copy = (copy == 1 || copy == 2) ? copy : 0; /* 0 move, 1 copy, 2 trash */
    b->n = n;
    for (int i = 0; i < n; i++) {
        fl_copy(b->from[i], sizeof(b->from[i]), from[i]);
        fl_copy(b->to[i], sizeof(b->to[i]), to[i]);
    }
    w->undo_n++;
}

/* Reload every open Files window (after an undo changed files on disk). */
static void files_reload_all(void) {
    FilesWin *save = F;
    for (int k = 0; k < 2; k++) {
        int id = files_win_of_ctx(k);
        if (id < 0 || !wm.w[id].exists) continue;
        F = &flw[k];
        files_load(1);
        fl_redraw();
    }
    F = save;
}

static void files_undo(void) {
    if (fl_undo_n <= 0) {
        fl_say("Nichts rückgängig", "Es gibt nichts zum Rückgängigmachen.", 0);
        fl_redraw();
        return;
    }
    FlUndoBatch *b = &fl_undo[fl_undo_n - 1];
    int copy = b->copy == 1, trash = b->copy == 2, total = b->n;
    int ok = 0, failed = 0;
    char err[200];
    char ename[UI_FILE_NAME];
    char one[UI_FILE_NAME];
    int bad[FL_UNDO_MAX];
    int nbad = 0;
    err[0] = 0;
    ename[0] = 0;
    one[0] = 0;
    for (int i = 0; i < total; i++) {
        const char *base = ui_path_base(b->to[i]);
        struct stat st;
        if (copy) {
            if (lstat(b->to[i], &st) != 0) {
                failed++;
                if (nbad < FL_UNDO_MAX) bad[nbad++] = i;
                if (!err[0]) { snprintf(err, sizeof(err), "\"%s\" ist nicht mehr da.", base); fl_copy(ename, sizeof(ename), base); }
                continue;
            }
            if (fl_remove_tree(b->to[i], 0) == 0) {
                ok++;
                if (!one[0]) fl_copy(one, sizeof(one), base);
            } else {
                failed++;
                if (nbad < FL_UNDO_MAX) bad[nbad++] = i;
                if (!err[0]) { snprintf(err, sizeof(err), "\"%s\": %s", base, fl_errtext(errno)); fl_copy(ename, sizeof(ename), base); }
            }
        } else {
            if (lstat(b->from[i], &st) == 0) {
                failed++;
                if (nbad < FL_UNDO_MAX) bad[nbad++] = i;
                if (!err[0]) { snprintf(err, sizeof(err), "\"%s\" gibt es am alten Ort wieder.", base); fl_copy(ename, sizeof(ename), base); }
                continue;
            }
            int good = rename(b->to[i], b->from[i]) == 0;
            int e = errno;
            if (!good && e == EXDEV) {
                if (fl_copy_tree(b->to[i], b->from[i], 0) == 0 && fl_remove_tree(b->to[i], 0) == 0) good = 1;
                else e = errno;
            }
            if (good) {
                ok++;
                if (trash) fl_trash_meta_remove(base);
                if (!one[0]) fl_copy(one, sizeof(one), base);
            } else {
                failed++;
                if (nbad < FL_UNDO_MAX) bad[nbad++] = i;
                if (!err[0]) { snprintf(err, sizeof(err), "\"%s\": %s", base, fl_errtext(e)); fl_copy(ename, sizeof(ename), base); }
            }
        }
    }
    fprintf(stderr, "valeos: files undo kind=%s n=%d ok=%d failed=%d\n", copy ? "copy" : (trash ? "trash" : "move"), total, ok, failed);
    fflush(stderr);
    if (ok > 0) {
        if (nbad == 0) {
            fl_undo_n--; /* whole batch undone */
        } else {
            /* Partial undo (0.1.0-beta.14 fix): keep the failed entries on the
             * stack so a later Ctrl+Z can try them again. */
            for (int k = 0; k < nbad; k++) {
                int src = bad[k];
                if (k != src) {
                    fl_copy(b->from[k], sizeof(b->from[k]), b->from[src]);
                    fl_copy(b->to[k], sizeof(b->to[k]), b->to[src]);
                }
            }
            b->n = nbad;
        }
    }
    char body[320];
    if (failed == 0) {
        if (ok == 1) {
            if (copy) snprintf(body, sizeof(body), "Die Kopie \"%s\" wurde wieder entfernt.", one);
            else if (trash) snprintf(body, sizeof(body), "\"%s\" wurde aus dem Papierkorb zurückgeholt.", one);
            else snprintf(body, sizeof(body), "\"%s\" wurde an den alten Ort zurückverschoben.", one);
        } else {
            snprintf(body, sizeof(body), "%d Einträge wurden %s.", ok,
                     copy ? "entfernt (Kopien)" : (trash ? "aus dem Papierkorb zurückgeholt" : "zurückverschoben"));
        }
        fl_say("Rückgängig", body, 1);
    } else if (ok > 0) {
        snprintf(body, sizeof(body), "%d rückgängig gemacht, %d nicht: %s", ok, failed, err);
        fl_say("Teilweise rückgängig", body, 0);
    } else {
        fl_say("Rückgängig fehlgeschlagen", err, 2);
    }
    files_reload_all();
}

/* Ctrl+Z in the active Files window (not while a text field has the focus).
 * When the active Files window has nothing to undo, the other visible Files
 * window is tried next (for example after a drop from it). */
static int files_undo_key(void) {
    int id = files_active_window();
    if (id < 0) return 0;
    if (kb_focus) return 0;
    int k = files_ctx_of_window(id);
    if (k < 0) return 0;
    if (flw[k].view != 0 || flw[k].dialog_mode != 0) return 0;
    if (flw[k].undo_n <= 0) {
        int o = 1 - k;
        int oid = files_win_of_ctx(o);
        if (oid < 0 || !wm.w[oid].exists || wm.w[oid].minimized) return 0;
        if (flw[o].view != 0 || flw[o].dialog_mode != 0 || flw[o].undo_n <= 0) return 0;
        k = o;
    }
    fl_use_ctx(k);
    if (context_is_open) context_close();
    files_undo();
    return 1;
}
