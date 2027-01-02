/* ---------- files app: state, listing, navigation and drawing ----------
 * Included from ui.c after ui_notify.inc. All rules (paths, sort, search,
 * selection, trash names, text/image decoding) live in ui_logic.c and are
 * unit-tested; this file only reads directories, draws the window and routes
 * clicks into the pure state. The viewer and the file actions are in
 * ui_files_view.inc. */
#include "ui_files_state.h"

/* Viewer and actions (ui_files_view.inc). */
static void files_free_image(void);
static void files_view_page(lv_obj_t *c);
static void files_page(lv_obj_t *c, int ctx);
static void files_enter_window(int id);
static void files_reset_window(int id);
static int files_key_esc(void);
static int files_active_window(void);
static void files_reload_window(int id);
static void files_open_row(int idx);
static void files_dialog_build(lv_obj_t *c);
static int files_right_click(int px, int py);
static void files_ctx_use_window(int wid);
static void files_ctx_action(int action, int wid);
static void files_path_enter(void);
static void files_dialog_ok(void);
static void files_dialog_cancel(void);
static void files_actions_bar(lv_obj_t *c);
static void files_search_typed(lv_obj_t *ta);
static int files_search_key(uint32_t code);
static void fl_row_pressed_cb(lv_event_t *e);
static void fl_row_pressing_cb(lv_event_t *e);
static void fl_row_released_cb(lv_event_t *e);
static void fl_row_presslost_cb(lv_event_t *e);
static void fl_undo_push(FilesWin *w, int copy, char from[][700], char to[][700], int n);
static void files_undo(void);
static int files_undo_key(void);
static void files_reload_all(void);
static void fl_trash_meta_fill(int n);
static int files_ctx_keyboard(int id);
static void fl_restore_rows(int row);
static void files_sel_update(void);
static void fl_edit_cancel(void);
static int files_edit_save_key(void);

/* ---------- two-window contexts (0.1.0-beta.3) ---------- */
static int files_ctx_of_window(int id) { return id == WIN_FILES ? 0 : (id == WIN_FILES2 ? 1 : -1); }
static int files_win_of_ctx(int k) { return k == 1 ? WIN_FILES2 : (k == 0 ? WIN_FILES : -1); }
static void fl_use_ctx(int k) { if (k >= 0 && k < 2) F = &flw[k]; }

/* Set F from the Files window that raised the event: the content object of
 * each Files window carries FL_CTX_MAGIC + context index as user data. */
static void fl_event_use(lv_event_t *e) {
    if (!e) return;
    lv_obj_t *o = lv_event_get_current_target(e);
    while (o) {
        intptr_t v = (intptr_t)lv_obj_get_user_data(o);
        if (v >= FL_CTX_MAGIC && v < FL_CTX_MAGIC + 2) { F = &flw[v - FL_CTX_MAGIC]; return; }
        o = lv_obj_get_parent(o);
    }
}

static int files_active_window(void) {
    if ((wm.active == WIN_FILES || wm.active == WIN_FILES2) && wm.w[wm.active].exists &&
        !wm.w[wm.active].minimized) return wm.active;
    return -1;
}

static void files_ctx_use_window(int wid) {
    int k = files_ctx_of_window(wid);
    if (k >= 0) F = &flw[k];
}

/* Bounded string copy (never truncates in the middle of a multi-byte check by
 * the compiler; -Werror=format-truncation stays quiet). */
static void fl_copy(char *dst, size_t n, const char *src) {
    if (!n) return;
    size_t l = src ? strlen(src) : 0;
    if (l >= n) l = n - 1;
    if (l) memcpy(dst, src, l);
    dst[l] = 0;
}

static const char *files_home(void) {
    static char h[128];
    /* Host test harness only: point the Files app at a temporary folder. */
    const char *ov = getenv("VALEOS_FILES_HOME");
    if (ov && ov[0]) return ov;
    snprintf(h, sizeof(h), "/home/%s", ui_user_valid(settings.user) ? settings.user : "valeos");
    return h;
}

static const char *files_trash(void) {
    static char t[160];
    snprintf(t, sizeof(t), "%s/.papierkorb", files_home());
    return t;
}

static int files_in_trash(void) { return strcmp(fl_path, files_trash()) == 0; }

static void files_mkdir1(const char *p) {
    if (mkdir(p, 0755) != 0 && errno != EEXIST) {
        /* Errors are reported when an action fails; bootstrapping is silent. */
    }
}

/* Make sure the home folder and its standard places exist (fresh install,
 * renamed user). Missing folders are created so the sidebar always works. */
static void files_ensure_dirs(void) {
    char b[200];
    mkdir("/home", 0755);
    files_mkdir1(files_home());
    const char *sub[4] = { "Dokumente", "Bilder", "Downloads", ".papierkorb" };
    for (int i = 0; i < 4; i++) {
        snprintf(b, sizeof(b), "%s/%s", files_home(), sub[i]);
        files_mkdir1(b);
    }
}

static void files_scan_drives(void) {
    fl_drives_n = 0;
    const char *pat[2] = { "/media/*", "/run/media/*/*" };
    for (int k = 0; k < 2; k++) {
        glob_t g;
        if (glob(pat[k], GLOB_ONLYDIR, NULL, &g) == 0) {
            for (size_t i = 0; i < g.gl_pathc && fl_drives_n < 8; i++)
                snprintf(fl_drives[fl_drives_n++], 200, "%s", g.gl_pathv[i]);
            globfree(&g);
        }
    }
}

/* Recursive listing for the search with "Unterordner" on. Entry names carry
 * the relative path ("Projekte/Rezept.txt"). Depth is capped at 5. */
static void files_scan_tree(const char *dir, const char *rel, int depth, UiFileEntry *out, int *n) {
    if (depth > 5 || *n >= UI_FILE_MAX) return;
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && *n < UI_FILE_MAX) {
        if (de->d_name[0] == '.') continue;
        char full[700], rel2[UI_FILE_NAME];
        struct stat st;
        if (snprintf(full, sizeof(full), "%s/%s", dir, de->d_name) >= (int)sizeof(full)) continue;
        if (lstat(full, &st) != 0) continue;
        if (rel[0]) {
            fl_copy(rel2, sizeof(rel2), rel);
            size_t rl = strlen(rel2);
            if (rl + 1 < sizeof(rel2)) {
                rel2[rl++] = '/';
                fl_copy(rel2 + rl, sizeof(rel2) - rl, de->d_name);
            }
        } else {
            fl_copy(rel2, sizeof(rel2), de->d_name);
        }
        UiFileEntry *e = &out[(*n)++];
        memset(e, 0, sizeof(*e));
        fl_copy(e->name, sizeof(e->name), rel2);
        e->is_dir = S_ISDIR(st.st_mode);
        e->size = e->is_dir ? 0 : (long long)st.st_size;
        e->mtime = (long)st.st_mtime;
        e->mode = (unsigned)st.st_mode;
        e->uid = (unsigned)st.st_uid;
        e->gid = (unsigned)st.st_gid;
        if (e->is_dir) files_scan_tree(full, rel2, depth + 1, out, n);
    }
    closedir(d);
}

/* Read fl_path into fl_entries, apply the search filter and the sort order.
 * keep: 1 keeps the selection for entries that still exist (matched by
 * name), 0 clears it (new folder). Errors land in fl_err. */
static void files_load(int keep) {
    static UiFileEntry raw[UI_FILE_MAX];
    static UiFileEntry old_e[UI_FILE_MAX];
    static UiSelection old_sel;
    int raw_n = 0;
    if (!keep) {
        /* New folder or new listing: start at the top, the rows are rebuilt. */
        fl_scroll_y = 0;
        fl_rows_built = 0;
    }
    int old_n = 0;
    if (keep) {
        old_n = fl_count;
        if (old_n > 0) memcpy(old_e, fl_entries, (size_t)old_n * sizeof(UiFileEntry));
        old_sel = fl_sel;
    }
    fl_err[0] = 0;
    fl_trunc = 0;
    if (fl_search[0] && fl_recursive) {
        files_scan_tree(fl_path, "", 0, raw, &raw_n);
    } else {
        DIR *d = opendir(fl_path);
        if (!d) {
            if (errno == EACCES) snprintf(fl_err, sizeof(fl_err), "Keine Berechtigung für diesen Ordner.");
            else if (errno == ENOENT) snprintf(fl_err, sizeof(fl_err), "Diesen Ordner gibt es nicht mehr.");
            else snprintf(fl_err, sizeof(fl_err), "Ordner konnte nicht gelesen werden.");
        } else {
            struct dirent *de;
            int more = 0;
            while ((de = readdir(d)) != NULL) {
                if (de->d_name[0] == '.') continue;
                /* "more" only when an entry really does not fit (0.1.0-beta.14):
                 * a folder with exactly UI_FILE_MAX entries is not cut. */
                if (raw_n >= UI_FILE_MAX) { more = 1; break; }
                char full[700];
                struct stat st;
                if (snprintf(full, sizeof(full), "%s/%s", fl_path, de->d_name) >= (int)sizeof(full)) continue;
                if (lstat(full, &st) != 0) continue;
                UiFileEntry *e = &raw[raw_n++];
                memset(e, 0, sizeof(*e));
                fl_copy(e->name, sizeof(e->name), de->d_name);
                e->is_dir = S_ISDIR(st.st_mode);
                e->size = e->is_dir ? 0 : (long long)st.st_size;
                e->mtime = (long)st.st_mtime;
                e->mode = (unsigned)st.st_mode;
                e->uid = (unsigned)st.st_uid;
                e->gid = (unsigned)st.st_gid;
            }
            closedir(d);
            if (!fl_search[0] || !fl_recursive) fl_trunc = more;
        }
    }
    /* Too many entries for the list: remember it so the list can say so. */
    if (fl_search[0] && fl_recursive) fl_trunc = raw_n >= UI_FILE_MAX ? 1 : 0;
    if (fl_trunc) {
        fprintf(stderr, "valeos: files trunc n=%d\n", raw_n);
        fflush(stderr);
    }
    int n;
    if (fl_search[0]) n = ui_files_filter(raw, raw_n, fl_search, fl_recursive, fl_entries, UI_FILE_MAX);
    else {
        n = raw_n;
        if (n > 0) memcpy(fl_entries, raw, (size_t)n * sizeof(UiFileEntry));
    }
    ui_files_sort(fl_entries, n, fl_sort_key, fl_sort_desc);
    fl_count = n;
    fprintf(stderr, "valeos: files list n=%d trunc=%d\n", fl_count, fl_trunc);
    fflush(stderr);
    fl_click_row = -1;
    fl_ctx_row = -1;
    if (keep) {
        int kept = ui_sel_remap(&old_sel, old_e, old_n, fl_entries, n);
        fl_sel = old_sel;
        if (kept > 0 && F <= &flw[1]) {
            fprintf(stderr, "valeos: files sel restored count=%d\n", kept);
            fflush(stderr);
        }
    } else {
        ui_sel_clear(&fl_sel, n);
    }
    /* Keyboard cursor: drop it on a folder change or when the row is gone;
     * after a reload it keeps its index while that row still exists. */
    if (!keep || fl_kb_cur >= fl_count) fl_kb_cur = -1;
    /* Trash view: read the original place and deletion time per row. */
    if (files_in_trash()) fl_trash_meta_fill(fl_count);
}

static void fl_redraw_async(void *p) {
    int k = (int)(intptr_t)p - 1;
    int id = files_win_of_ctx(k);
    if (id < 0) return;
    if (wm.w[id].exists && wins[id].content) {
        FilesWin *save = F;
        F = &flw[k];
        render_window(id);
        F = save;
    }
}

/* Rebuild the window on the next timer pass (never delete a widget from inside
 * its own event callback). The list scroll position is kept across the
 * rebuild (0.1.0-beta.14): clicking a scrolled row no longer jumps to the top. */
static void fl_redraw(void) {
    if (fl_list) fl_scroll_y = (int)lv_obj_get_scroll_y(fl_list);
    lv_async_call(fl_redraw_async, (void *)(intptr_t)((int)(F - flw) + 1));
}

/* Reload the listing of another Files window (used after a drop). */
static void files_reload_window(int id) {
    int k = files_ctx_of_window(id);
    if (k < 0) return;
    FilesWin *save = F;
    F = &flw[k];
    files_load(1);
    fl_redraw();
    F = save;
}

static void files_reload(void) {
    files_load(1);
    fl_redraw();
}

/* Report an action result as a ValeOS notification and in the status line. */
static void fl_say(const char *title, const char *body, int kind) {
    notify_push("Dateien", title, body ? body : "", kind);
    fl_copy(fl_status, sizeof(fl_status), body ? body : "");
    fl_status_kind = kind;
}

/* Keep the current path and history in the active tab. */
static void fl_tab_sync(void) {
    if (fl_tab_n <= 0) { fl_tab_n = 1; fl_tab_cur = 0; }
    if (fl_tab_cur < 0 || fl_tab_cur >= fl_tab_n) fl_tab_cur = 0;
    FlTab *t = &fl_tabs[fl_tab_cur];
    fl_copy(t->path, sizeof(t->path), fl_path);
    t->nback = fl_nback < FL_TAB_HIST ? fl_nback : FL_TAB_HIST;
    for (int i = 0; i < t->nback; i++) fl_copy(t->back[i], sizeof(t->back[i]), fl_back[i]);
    t->nfwd = fl_nfwd < FL_TAB_HIST ? fl_nfwd : FL_TAB_HIST;
    for (int i = 0; i < t->nfwd; i++) fl_copy(t->fwd[i], sizeof(t->fwd[i]), fl_fwd[i]);
}

/* Restore tab idx into the window and reload its folder. */
static void fl_tab_restore(int idx) {
    if (idx < 0 || idx >= fl_tab_n) return;
    fl_tab_cur = idx;
    FlTab *t = &fl_tabs[idx];
    fl_copy(fl_path, sizeof(fl_path), t->path);
    fl_nback = t->nback;
    for (int i = 0; i < t->nback; i++) fl_copy(fl_back[i], sizeof(fl_back[i]), t->back[i]);
    fl_nfwd = t->nfwd;
    for (int i = 0; i < t->nfwd; i++) fl_copy(fl_fwd[i], sizeof(fl_fwd[i]), t->fwd[i]);
    fl_search[0] = 0;
    fl_view = 0;
    fl_view_name[0] = 0;
    fl_dialog_mode = 0;
    fl_kb_which = 0;
    fl_status[0] = 0;
    fl_ctx_row = -1;
    files_free_image();
    files_load(0);
    fl_redraw();
}

static void files_go(const char *path, int push) {
    char norm[512];
    if (ui_path_normalize(path, norm, sizeof(norm)) != 0) {
        fl_say("Pfad ungültig", "Bitte einen vollständigen Pfad ab / angeben.", 2);
        return;
    }
    if (!ui_files_readable(norm)) {
        fl_say("Nicht erlaubt", "Diesen Ordner darf die Dateien-App nicht öffnen.", 2);
        return;
    }
    struct stat st;
    if (stat(norm, &st) != 0 || !S_ISDIR(st.st_mode)) {
        fl_say("Nicht gefunden", "Diesen Ordner gibt es nicht.", 2);
        return;
    }
    if (push && fl_path[0] && strcmp(fl_path, norm) != 0) {
        if (fl_nback < 24) fl_copy(fl_back[fl_nback++], 512, fl_path);
        fl_nfwd = 0;
    }
    snprintf(fl_path, sizeof(fl_path), "%s", norm);
    fl_search[0] = 0;
    fl_view = 0;
    fl_view_name[0] = 0;
    fl_dialog_mode = 0;
    fl_kb_which = 0;
    fl_status[0] = 0;
    fl_ctx_row = -1;
    files_free_image();
    files_load(0);
    fl_tab_sync();
    fl_redraw();
}

static void files_nav_back(void) {
    if (fl_nback <= 0) { fl_say("Kein Verlauf", "Es gibt keinen vorherigen Ordner.", 0); fl_redraw(); return; }
    if (fl_nfwd < 24) fl_copy(fl_fwd[fl_nfwd++], 512, fl_path);
    char p[512];
    snprintf(p, sizeof(p), "%s", fl_back[--fl_nback]);
    fl_search[0] = 0;
    fl_view = 0;
    fl_dialog_mode = 0;
    fl_kb_which = 0;
    fl_status[0] = 0;
    fl_ctx_row = -1;
    files_free_image();
    fl_copy(fl_path, sizeof(fl_path), p);
    files_load(0);
    fl_tab_sync();
    fl_redraw();
}

static void files_nav_fwd(void) {
    if (fl_nfwd <= 0) { fl_say("Kein Verlauf", "Es gibt keinen nächsten Ordner.", 0); fl_redraw(); return; }
    if (fl_nback < 24) fl_copy(fl_back[fl_nback++], 512, fl_path);
    char p[512];
    snprintf(p, sizeof(p), "%s", fl_fwd[--fl_nfwd]);
    fl_search[0] = 0;
    fl_view = 0;
    fl_dialog_mode = 0;
    fl_kb_which = 0;
    fl_status[0] = 0;
    fl_ctx_row = -1;
    files_free_image();
    fl_copy(fl_path, sizeof(fl_path), p);
    files_load(0);
    fl_tab_sync();
    fl_redraw();
}

/* ---------- tabs and path clipboard (0.1.0-beta.20) ---------- */
static char fl_path_clip[512] = "";

static void fl_tab_switch_cb(lv_event_t *e) { fl_event_use(e);
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    context_close();
    if (idx < 0 || idx >= fl_tab_n || idx == fl_tab_cur) return;
    fl_tab_sync();
    fl_tab_restore(idx);
}

static void fl_tab_add_cb(lv_event_t *e) { fl_event_use(e);
    context_close();
    fl_tab_sync();
    if (fl_tab_n >= FL_TAB_MAX) {
        fl_say("Tabs voll", "Mehr als vier Registerkarten gehen nicht. Bitte zuerst eine schließen.", 0);
        fl_redraw();
        return;
    }
    int idx = fl_tab_n++;
    fl_tab_cur = idx;
    FlTab *t = &fl_tabs[idx];
    memset(t, 0, sizeof(*t));
    fl_copy(t->path, sizeof(t->path), files_home());
    t->nback = 0;
    t->nfwd = 0;
    fl_tab_restore(idx);
}

static void fl_tab_close_cb(lv_event_t *e) { fl_event_use(e);
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    context_close();
    fl_tab_sync();
    if (idx < 0 || idx >= fl_tab_n) return;
    if (fl_tab_n <= 1) {
        fl_say("Letzte Registerkarte", "Die letzte Registerkarte bleibt offen.", 0);
        fl_redraw();
        return;
    }
    for (int i = idx; i + 1 < fl_tab_n; i++) fl_tabs[i] = fl_tabs[i + 1];
    fl_tab_n--;
    int cur = fl_tab_cur;
    if (idx < cur) cur--;
    else if (idx == cur) cur = idx < fl_tab_n ? idx : fl_tab_n - 1;
    if (cur < 0) cur = 0;
    fl_tab_restore(cur);
}

static void fl_path_copy_cb(lv_event_t *e) { fl_event_use(e);
    (void)e;
    context_close();
    fl_copy(fl_path_clip, sizeof(fl_path_clip), fl_path);
    text_clip_set(fl_path);
    char msg[560];
    snprintf(msg, sizeof(msg), "\"%s\" ist in der Zwischenablage.", fl_path);
    fl_say("Pfad kopiert", msg, 0);
    fprintf(stderr, "valeos: files path copied path=\"%s\"\n", fl_path);
    fflush(stderr);
    fl_redraw();
}

/* ---------- callbacks ---------- */
static void fl_back_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); files_nav_back(); }
static void fl_fwd_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); files_nav_fwd(); }
static void fl_home_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); files_go(files_home(), 1); }

static void fl_side_cb(lv_event_t *e) { fl_event_use(e);
    const char *p = (const char *)lv_event_get_user_data(e);
    context_close();
    if (p) files_go(p, 1);
}

static void fl_crumb_cb(lv_event_t *e) { fl_event_use(e);
    const char *p = (const char *)lv_event_get_user_data(e);
    context_close();
    if (p) files_go(p, 1);
}

static void fl_recursive_cb(lv_event_t *e) { fl_event_use(e);
    fl_recursive = !fl_recursive;
    files_load(1);
    fprintf(stderr, "valeos: files search q=\"%s\" hits=%d\n", fl_search, fl_count);
    fflush(stderr);
    fl_redraw();
}

static void fl_sort_cb(lv_event_t *e) { fl_event_use(e);
    int key = (int)(intptr_t)lv_event_get_user_data(e);
    if (fl_sort_key == key) fl_sort_desc = !fl_sort_desc;
    else { fl_sort_key = key; fl_sort_desc = 0; }
    files_load(1);
    fl_redraw();
}

static void fl_path_focus_cb(lv_event_t *e) { fl_event_use(e);
    (void)e;
    focus_clear();
    kb_focus = fl_ta_path;
    fl_kb_which = 1;
    update_focus_for_input();
}

static void fl_search_focus_cb(lv_event_t *e) { fl_event_use(e);
    (void)e;
    focus_clear();
    kb_focus = fl_ta_search;
    fl_kb_which = 2;
    update_focus_for_input();
}

static void fl_input_focus_cb(lv_event_t *e) { fl_event_use(e);
    (void)e;
    focus_clear();
    kb_focus = fl_input_ta;
    fl_kb_which = 3;
}

static void fl_search_changed_cb(lv_event_t *e) { fl_event_use(e);
    if (!fl_ta_search) return;
    /* lv_textarea_set_text fires VALUE_CHANGED once per character and once
     * more at the end when a max length is set, and the physical keyboard
     * types through set_text. Ignore events for the text already searched
     * (0.1.0-beta.14): one folder scan per key instead of several. */
    const char *cur = lv_textarea_get_text(fl_ta_search);
    if (cur && strcmp(fl_search, cur) == 0) return;
    snprintf(fl_search, sizeof(fl_search), "%s", cur ? cur : "");
    kb_focus = fl_ta_search;
    fl_kb_which = 2;
    files_load(1);
    /* A new query starts at the first hit (0.1.0-beta.14). */
    fl_kb_cur = -1;
    fprintf(stderr, "valeos: files search q=\"%s\" hits=%d\n", fl_search, fl_count);
    fflush(stderr);
    fl_redraw();
}

/* Enter in the address field: navigate to the typed path. */
static void files_path_enter(void) {
    if (!fl_ta_path) return;
    char p[512];
    snprintf(p, sizeof(p), "%s", lv_textarea_get_text(fl_ta_path));
    if (!p[0]) return;
    fl_kb_which = 0;
    kb_focus = NULL;
    files_go(p, 1);
    fl_redraw();
}

/* Enter in the path or dialog field of the active Files window. */
/* Search field typed with the physical keyboard (event callback is NULL there). */
static void files_search_typed(lv_obj_t *ta) {
    for (int k = 0; k < 2; k++) {
        if (ta && ta == flw[k].ta_search) {
            F = &flw[k];
            /* lv_textarea_set_text already fired VALUE_CHANGED for this text:
             * do not scan the folder twice for one key. */
            const char *cur = lv_textarea_get_text(ta);
            if (cur && strcmp(fl_search, cur) == 0) return;
            fl_search_changed_cb(NULL);
            return;
        }
    }
}

static int files_key_enter(void) {
    int id = files_active_window();
    if (id < 0) return 0;
    fl_use_ctx(files_ctx_of_window(id));
    if (kb_focus && kb_focus == fl_ta_path) { files_path_enter(); return 1; }
    if (kb_focus && kb_focus == fl_ta_search) { return files_search_key(KEY_ENTER); }
    if (kb_focus && kb_focus == fl_input_ta) { files_dialog_ok(); return 1; }
    return 0;
}

/* Esc in the active Files window: cancel a dialog or leave the text field. */
static int files_key_esc(void) {
    int id = files_active_window();
    if (id < 0) return 0;
    fl_use_ctx(files_ctx_of_window(id));
    if (fl_dialog_mode && fl_dialog) { files_dialog_cancel(); return 1; }
    /* Esc leaves the text editor without saving the changes. */
    if (fl_view == 1 && fl_edit) { fl_edit_cancel(); return 1; }
    /* Esc in the search field clears the query first (0.1.0-beta.14): the
     * full folder comes back and the field loses the focus. */
    if (kb_focus && kb_focus == fl_ta_search && fl_search[0]) {
        lv_textarea_set_text(fl_ta_search, "");
        kb_focus = NULL;
        fl_kb_which = 0;
        update_focus_for_input();
        fprintf(stderr, "valeos: files search clear\n");
        fflush(stderr);
        return 1;
    }
    if (kb_focus && (kb_focus == fl_ta_path || kb_focus == fl_ta_search || kb_focus == fl_input_ta)) {
        kb_focus = NULL;
        fl_kb_which = 0;
        update_focus_for_input();
        return 1;
    }
    /* Esc leaves the text, image or message view (0.1.0-beta.8). */
    if (fl_view != 0) {
        fl_view = 0;
        fl_view_name[0] = 0;
        files_free_image();
        fl_redraw();
        return 1;
    }
    /* Esc with a filled clipboard cancels the pending copy or cut
     * (0.1.0-beta.10). */
    if (fl_clip_n > 0) {
        int cut = fl_clip_cut;
        fl_clip_n = 0;
        fl_clip_cut = 0;
        fprintf(stderr, "valeos: files clip clear cut=%d\n", cut);
        fflush(stderr);
        fl_say(cut ? "Ausschneiden abgebrochen" : "Kopieren abgebrochen", "Die Zwischenablage ist leer.", 0);
        fl_redraw();
        return 1;
    }
    return 0;
}

static void fl_row_cb(lv_event_t *e) { fl_event_use(e);
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (fl_drag_dot) { fl_drag_dot = 0; return; } /* click that ends a drag */
    if (idx < 0 || idx >= fl_count) return;
    long now = ui_mono_ms();
    if (!ctrl_down && !shift_down && idx == fl_click_row && now - fl_click_ms <= 500) {
        fl_click_row = -1;
        fl_click_ms = 0;
        files_open_row(idx);
        return;
    }
    fl_click_row = idx;
    fl_click_ms = now;
    fl_kb_cur = -1; /* the mouse takes over from the keyboard cursor */
    ui_sel_click(&fl_sel, idx, ctrl_down, shift_down);
    fprintf(stderr, "valeos: files sel count=%d anchor=%d\n", ui_sel_count(&fl_sel), fl_sel.anchor);
    fflush(stderr);
    files_sel_update();
}

static void fl_dlg_ok_cb(lv_event_t *e) { fl_event_use(e); (void)e; files_dialog_ok(); }
static void fl_dlg_cancel_cb(lv_event_t *e) { fl_event_use(e); (void)e; files_dialog_cancel(); }
static void fl_view_back_cb(lv_event_t *e) { fl_event_use(e); (void)e; fl_view = 0; files_free_image(); fl_redraw(); }

/* ---------- drawing helpers ---------- */
static lv_obj_t *fl_make_ta(lv_obj_t *c, int x, int y, int w, int h, const char *ph, const char *txt,
                            lv_event_cb_t focus_cb, lv_event_cb_t change_cb) {
    lv_obj_t *ta = lv_textarea_create(c);
    lv_obj_set_pos(ta, x, y);
    lv_obj_set_size(ta, w, h);
    set_style(ta, C_PANEL, C_LINE, 1);
    lv_obj_set_style_pad_left(ta, 10, 0);
    lv_obj_set_style_pad_top(ta, (h - 20) / 2, 0);
    lv_obj_set_style_text_color(ta, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(ta, &valeos_font_14, 0);
    lv_obj_set_style_border_color(ta, lv_color_hex(C_AMBER), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(ta, 2, LV_STATE_FOCUSED);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_max_length(ta, 120);
    if (ph) {
        lv_textarea_set_placeholder_text(ta, ph);
        lv_obj_set_style_text_color(ta, lv_color_hex(C_MUTED), LV_PART_TEXTAREA_PLACEHOLDER);
    }
    if (txt) lv_textarea_set_text(ta, txt);
    if (focus_cb) lv_obj_add_event_cb(ta, focus_cb, LV_EVENT_CLICKED, NULL);
    if (change_cb) lv_obj_add_event_cb(ta, change_cb, LV_EVENT_VALUE_CHANGED, NULL);
    return ta;
}

/* Flat folder / file mark for a list row. */
static void fl_entry_icon(lv_obj_t *row, int is_dir) {
    if (is_dir) {
        icon_part(row, 8, 7, 16, 14, C_AMBER);
        icon_part(row, 8, 5, 7, 3, C_AMBER);
    } else {
        lv_obj_t *p = icon_part(row, 10, 5, 12, 16, C_MUTED);
        lv_obj_set_style_bg_opa(p, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(p, 1, 0);
        icon_part(row, 12, 9, 8, 1, C_MUTED);
        icon_part(row, 12, 12, 8, 1, C_MUTED);
    }
}

static void fl_head_btn(lv_obj_t *c, const char *base, int key, int x, int w, int align_right) {
    char txt[40];
    if (fl_sort_key == key) snprintf(txt, sizeof(txt), "%s %s", base, fl_sort_desc ? "ab" : "auf");
    else snprintf(txt, sizeof(txt), "%s", base);
    lv_obj_t *b = lv_btn_create(c);
    lv_obj_set_pos(b, x, FL_LIST_Y - 30);
    lv_obj_set_size(b, w, 28);
    style_button(b, C_PANEL, 0x232120, C_HOVER);
    lv_obj_t *l = make_label(b, txt, 8, 7, w - 14, 0, fl_sort_key == key ? C_AMBER : C_MUTED, &valeos_font_14);
    if (align_right) lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
    /* Flat amber bar under the column that the list is sorted by (0.1.0-beta.10). */
    if (fl_sort_key == key) {
        lv_obj_t *bar = lv_obj_create(b);
        lv_obj_set_pos(bar, 6, 25);
        lv_obj_set_size(bar, w - 12, 2);
        set_style(bar, C_AMBER, C_AMBER, 0);
        lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    }
    lv_obj_add_event_cb(b, fl_sort_cb, LV_EVENT_CLICKED, (void *)(intptr_t)key);
}

static void fl_side_btn(lv_obj_t *side, const char *txt, int y, int active, const char *target) {
    lv_obj_t *b = lv_btn_create(side);
    lv_obj_set_pos(b, 8, y);
    lv_obj_set_size(b, FL_SIDE_W - 16, 34);
    style_button(b, active ? 0x34312d : C_PANEL, active ? C_AMBER : C_LINE, C_HOVER);
    lv_obj_t *l = make_label(b, txt, 12, 9, FL_SIDE_W - 44, 0, C_TEXT, &valeos_font_14);
    lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
    lv_obj_add_event_cb(b, fl_side_cb, LV_EVENT_CLICKED, (void *)target);
}

/* Sample path for the backend? Not present: the list is absolute. */
static void fl_side_path(int i, const char *rel) {
    if (i < 0 || i >= 12) return;
    if (rel) snprintf(fl_side_paths[i], 240, "%s/%s", files_home(), rel);
    else snprintf(fl_side_paths[i], 240, "%s", files_home());
    if (i + 1 > fl_side_paths_n) fl_side_paths_n = i + 1;
}

static void files_draw_toolbar(lv_obj_t *c) {
    make_btn(c, "Zurück", 8, 8, 72, 38, 0, fl_back_cb, NULL);
    make_btn(c, "Vor", 86, 8, 56, 38, 0, fl_fwd_cb, NULL);
    make_btn(c, "Start", 148, 8, 64, 38, 0, fl_home_cb, NULL);
    int pw = CW - 680;
    if (pw < 80) pw = 80;
    fl_ta_path = fl_make_ta(c, 220, 8, pw, 38, "Pfad eingeben", fl_path, fl_path_focus_cb, NULL);
    make_btn(c, "Pfad kopieren", CW - 470, 8, 110, 38, 0, fl_path_copy_cb, NULL);
    fl_ta_search = fl_make_ta(c, CW - 352, 8, 176, 38, "Im Ordner suchen", fl_search, fl_search_focus_cb, fl_search_changed_cb);
    char rl[40];
    snprintf(rl, sizeof(rl), "Unterordner: %s", fl_recursive ? "An" : "Aus");
    make_btn(c, rl, CW - 168, 8, 160, 38, fl_recursive, fl_recursive_cb, NULL);
}

/* Path buttons ("/", "home", "valeos", ...). Clicking one jumps there. */
static void files_draw_crumbs(lv_obj_t *c) {
    char acc[512];
    snprintf(acc, sizeof(acc), "/");
    char (*targets)[512] = F->crumb_paths;
    int ti = 0;
    int x = 8;
    snprintf(targets[ti++], 512, "/");
    make_btn(c, "/", x, 52, 34, 32, 0, fl_crumb_cb, targets[0]);
    x += 38;
    const char *p = fl_path;
    while (*p) {
        while (*p == '/') p++;
        if (!*p) break;
        const char *e = strchr(p, '/');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        char seg[160];
        if (len >= sizeof(seg)) len = sizeof(seg) - 1;
        memcpy(seg, p, len);
        seg[len] = 0;
        if (strlen(acc) > 1) strncat(acc, "/", sizeof(acc) - strlen(acc) - 1);
        strncat(acc, seg, sizeof(acc) - strlen(acc) - 1);
        int w = 24 + (int)len * 8;
        if (w < 44) w = 44;
        if (w > 150) w = 150;
        if (x + w > CW - 12 || ti >= 16) break;
        snprintf(targets[ti++], 512, "%s", acc);
        lv_obj_t *b = make_btn(c, seg, x, 52, w, 32, 0, NULL, NULL);
        lv_obj_add_event_cb(b, fl_crumb_cb, LV_EVENT_CLICKED, targets[ti - 1]);
        x += w + 4;
        p = e ? e : p + strlen(p);
    }
}

static void files_draw_sidebar(lv_obj_t *c) {
    lv_obj_t *side = lv_obj_create(c);
    lv_obj_set_pos(side, 0, FL_SIDE_Y);
    lv_obj_set_size(side, FL_SIDE_W, CH - FL_SIDE_Y - FL_BAR_H - FL_TAB_H - 2);
    set_style(side, C_PANEL, C_LINE, 1);
    lv_obj_set_style_border_side(side, LV_BORDER_SIDE_RIGHT | LV_BORDER_SIDE_TOP, 0);
    lv_obj_clear_flag(side, LV_OBJ_FLAG_SCROLLABLE);
    fl_side_paths_n = 0;
    const char *rel[5] = { NULL, "Dokumente", "Bilder", "Downloads", NULL };
    const char *lab[5] = { "Startordner", "Dokumente", "Bilder", "Downloads", "Papierkorb" };
    int y = 8;
    for (int i = 0; i < 5; i++) {
        if (i == 4) fl_side_path(4, ".papierkorb");
        else fl_side_path(i, rel[i]);
        fl_side_btn(side, lab[i], y, strcmp(fl_path, fl_side_paths[i]) == 0, fl_side_paths[i]);
        y += 36;
    }
    y += 6;
    make_label(side, "Laufwerke", 12, y, FL_SIDE_W - 24, 0, C_MUTED, &valeos_font_14);
    y += 24;
    if (fl_drives_n == 0) {
        make_label(side, "Keine eingehängt", 12, y, FL_SIDE_W - 24, 0, PAL_MUTED_MIN, &valeos_font_14);
    }
    for (int i = 0; i < fl_drives_n && i < FL_DRIVES_MAX && 5 + i < FL_SIDE_MAX; i++) {
        if (y + 36 > CH - FL_SIDE_Y - FL_BAR_H - FL_TAB_H - 4) break;
        fl_copy(fl_side_paths[5 + i], 240, fl_drives[i]);
        const char *nm = strrchr(fl_drives[i], '/');
        fl_side_btn(side, nm ? nm + 1 : fl_drives[i], y, strcmp(fl_path, fl_drives[i]) == 0, fl_side_paths[5 + i]);
        y += 36;
    }
}

/* Selected rows use a warm amber-brown fill and an amber border so the
 * selection stays visible even while the pointer hovers the row. */
static void fl_style_row(lv_obj_t *row, int i, int sel) {
    uint32_t rowbg = (i & 1) ? C_PANEL : C_BG;
    style_button(row, sel ? PAL_SEL : rowbg, sel ? C_AMBER : rowbg, sel ? PAL_SEL_HOVER : C_HOVER);
}

/* Scroll the list so that row is fully visible. When the row is already in
 * view the scroll position is left alone (0.1.0-beta.14): arrow keys no longer
 * pull a scrolled list back to the bottom row. */
static void files_scroll_to_row(int row) {
    if (!fl_list || row < 0 || row >= fl_count) return;
    int sy = (int)lv_obj_get_scroll_y(fl_list);
    int ny = ui_scroll_follow(row, FL_ROW_H, (int)lv_obj_get_height(fl_list), sy);
    if (ny != sy) lv_obj_scroll_to_y(fl_list, (lv_coord_t)ny, LV_ANIM_OFF);
}

static void files_draw_tabs(lv_obj_t *c) {
    int y = CH - FL_BAR_H - 2 - FL_TAB_H;
    int x = 8;
    for (int i = 0; i < fl_tab_n; i++) {
        FlTab *t = &fl_tabs[i];
        const char *nm = strrchr(t->path, '/');
        nm = (nm && nm[1]) ? nm + 1 : "/";
        char lab[40];
        snprintf(lab, sizeof(lab), "%.18s", nm);
        int active = (i == fl_tab_cur);
        lv_obj_t *b = lv_btn_create(c);
        lv_obj_set_pos(b, x, y + 2);
        lv_obj_set_size(b, 134, 26);
        style_button(b, active ? 0x34312d : C_PANEL, active ? C_AMBER : C_LINE, C_HOVER);
        lv_obj_t *l = make_label(b, lab, 8, 5, 120, 0, active ? C_TEXT : C_MUTED, &valeos_font_14);
        lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
        lv_obj_add_event_cb(b, fl_tab_switch_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_obj_t *cl = lv_btn_create(c);
        lv_obj_set_pos(cl, x + 136, y + 3);
        lv_obj_set_size(cl, 24, 24);
        style_button(cl, C_PANEL, C_LINE, C_HOVER);
        make_label(cl, "x", 8, 3, 16, 0, C_MUTED, &valeos_font_14);
        lv_obj_add_event_cb(cl, fl_tab_close_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        x += 164;
        if (x > CW - 70) break;
    }
    if (fl_tab_n < FL_TAB_MAX && x <= CW - 70)
        make_btn(c, "+ Tab", x, y + 2, 58, 26, 0, fl_tab_add_cb, NULL);
}

static void files_draw_list(lv_obj_t *c) {
    int lw = CW - FL_SIDE_W - 22;
    int rw = lw - 12;
    int trash = files_in_trash();
    /* Trash view (0.1.0-beta.7): name, original place and deletion time. */
    if (trash) {
        int tx = rw - 186 < 470 ? 470 : rw - 186;
        make_label(c, "Name", FL_SIDE_W + 8 + 32, FL_LIST_Y - 24, 200, 0, C_MUTED, &valeos_font_14);
        make_label(c, "Ursprünglicher Ort", FL_SIDE_W + 8 + 250, FL_LIST_Y - 24, 220, 0, C_MUTED, &valeos_font_14);
        make_label(c, "Gelöscht am", FL_SIDE_W + 8 + tx, FL_LIST_Y - 24, 180, 0, C_MUTED, &valeos_font_14);
    } else {
        fl_head_btn(c, "Name", UI_SORT_NAME, FL_SIDE_W + 8, 292, 0);
        make_label(c, "Rechte", 510, FL_LIST_Y - 24, 100, 0, C_MUTED, &valeos_font_14);
        make_label(c, "Besitzer", 614, FL_LIST_Y - 24, 120, 0, C_MUTED, &valeos_font_14);
        fl_head_btn(c, "Größe", UI_SORT_SIZE, 752, 130, 1);
        fl_head_btn(c, "Geändert", UI_SORT_DATE, 890, 210, 0);
    }
    int lh = (CH - FL_BAR_H - FL_TAB_H - 4) - FL_LIST_Y;
    fl_list = lv_obj_create(c);
    lv_obj_set_pos(fl_list, FL_SIDE_W + 8, FL_LIST_Y);
    lv_obj_set_size(fl_list, lw, lh);
    set_style(fl_list, C_BG, C_BG, 0);
    lv_obj_set_style_pad_all(fl_list, 0, 0);
    lv_obj_clear_flag(fl_list, LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_set_scroll_dir(fl_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(fl_list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_bg_color(fl_list, lv_color_hex(C_LINE), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(fl_list, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(fl_list, 6, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(fl_list, 0, LV_PART_SCROLLBAR);
    if (fl_err[0]) {
        make_label(fl_list, fl_err, 12, 12, rw - 24, 0, C_RED, &valeos_font_16);
    } else if (fl_count == 0) {
        make_label(fl_list, fl_search[0] ? "Keine Treffer für die Suche."
                                         : (trash ? "Der Papierkorb ist leer." : "Dieser Ordner ist leer."),
                   12, 12, rw - 24, 0, C_MUTED, &valeos_font_16);
        if (fl_search[0] && !fl_recursive)
            make_label(fl_list, "Tipp: \"Unterordner: An\" durchsucht auch alle Unterordner.",
                       12, 42, rw - 24, 0, C_MUTED, &valeos_font_14);
    }
    fl_rows_built = 0;
    for (int i = 0; i < fl_count && i < UI_FILE_MAX; i++) {
        const UiFileEntry *e = &fl_entries[i];
        int sel = ui_sel_has(&fl_sel, i);
        lv_obj_t *row = lv_btn_create(fl_list);
        lv_obj_set_pos(row, 0, i * FL_ROW_H);
        lv_obj_set_size(row, rw, FL_ROW_H - 2);
        /* Warm zebra stripes: odd rows one step lighter than the list ground. */
        fl_style_row(row, i, sel);
        fl_rows[i] = row;
        fl_rows_sel[i] = (unsigned char)sel;
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(row, fl_row_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_obj_add_event_cb(row, fl_row_pressed_cb, LV_EVENT_PRESSED, (void *)(intptr_t)i);
        lv_obj_add_event_cb(row, fl_row_pressing_cb, LV_EVENT_PRESSING, (void *)(intptr_t)i);
        lv_obj_add_event_cb(row, fl_row_released_cb, LV_EVENT_RELEASED, (void *)(intptr_t)i);
        lv_obj_add_event_cb(row, fl_row_presslost_cb, LV_EVENT_PRESS_LOST, (void *)(intptr_t)i);
        fl_entry_icon(row, e->is_dir);
        if (trash) {
            int tx = rw - 186 < 470 ? 470 : rw - 186;
            lv_obj_t *nm = make_label(row, e->name, 32, 7, 212, 0, C_TEXT, &valeos_font_14);
            lv_label_set_long_mode(nm, LV_LABEL_LONG_CLIP);
            const char *orig = i < FL_TRASH_META_MAX && fl_trash_orig[i][0] ? fl_trash_orig[i] : "-";
            const char *when = i < FL_TRASH_META_MAX && fl_trash_when[i][0] ? fl_trash_when[i] : "-";
            lv_obj_t *ol = make_label(row, orig, 250, 7, tx - 258, 0, C_MUTED, &valeos_font_14);
            lv_label_set_long_mode(ol, LV_LABEL_LONG_CLIP);
            make_label(row, when, tx, 7, 178, 0, C_MUTED, &valeos_font_14);
            continue;
        }
        lv_obj_t *nm = make_label(row, e->name, 32, 7, 282, 0, C_TEXT, &valeos_font_14);
        lv_label_set_long_mode(nm, LV_LABEL_LONG_CLIP);
        char pm[10], ow[40];
        ui_perm_format(e->mode, pm);
        snprintf(ow, sizeof(ow), "%u:%u", e->uid, e->gid);
        make_label(row, pm, 326, 7, 100, 0, C_MUTED, &valeos_font_14);
        make_label(row, ow, 430, 7, 118, 0, C_MUTED, &valeos_font_14);
        char sz[32] = "-", tm[40] = "-";
        if (!e->is_dir) ui_files_size(e->size, sz, sizeof(sz));
        ui_files_time(e->mtime, tm, sizeof(tm));
        lv_obj_t *sl = make_label(row, sz, 560, 7, 118, 0, C_MUTED, &valeos_font_14);
        lv_obj_set_style_text_align(sl, LV_TEXT_ALIGN_RIGHT, 0);
        make_label(row, tm, 698, 7, 200, 0, C_MUTED, &valeos_font_14);
    }
    fl_rows_built = fl_count < UI_FILE_MAX ? fl_count : UI_FILE_MAX;
    /* Folders with more entries than the list can hold say so (0.1.0-beta.10). */
    if (fl_trunc && !trash)
        make_label(fl_list, "Nur die ersten 512 Einträge werden angezeigt.", 12, fl_count * FL_ROW_H + 8, rw - 24, 0,
                   C_MUTED, &valeos_font_14);
    /* Keep the view: the keyboard cursor row is scrolled into view, otherwise
     * the saved scroll position is restored (clamped to the new content). */
    if (fl_kb_cur >= 0 && fl_kb_cur < fl_count) {
        files_scroll_to_row(fl_kb_cur);
    } else if (fl_scroll_y > 0) {
        int maxsy = fl_count * FL_ROW_H + ((fl_trunc && !trash) ? 30 : 0) - lh;
        if (maxsy < 0) maxsy = 0;
        lv_obj_scroll_to_y(fl_list, (lv_coord_t)(fl_scroll_y > maxsy ? maxsy : fl_scroll_y), LV_ANIM_OFF);
    }
}

/* ---------- main page ---------- */
static void files_page(lv_obj_t *c, int ctx) {
    fl_use_ctx(ctx);
    if (c) lv_obj_set_user_data(c, (void *)(intptr_t)(FL_CTX_MAGIC + ctx));
    files_ensure_dirs();
    if (!fl_path[0]) snprintf(fl_path, sizeof(fl_path), "%s", files_home());
    files_scan_drives();
    fl_list = NULL;
    fl_rows_built = 0;
    fl_status_lbl = NULL;
    fl_ta_path = NULL;
    fl_ta_search = NULL;
    fl_input_ta = NULL;
    fl_dialog = NULL;
    fl_img_obj = NULL;
    fl_text_box = NULL;
    if (fl_view != 0) {
        files_view_page(c);
        return;
    }
    if (fl_tab_n <= 0) fl_tab_sync();
    files_draw_toolbar(c);
    files_draw_crumbs(c);
    files_draw_sidebar(c);
    files_draw_list(c);
    files_draw_tabs(c);
    files_actions_bar(c);
    files_dialog_build(c);
}

/* Called when the app is opened from the start menu, the desktop icon or the
 * search: reset the viewer and reload the listing. */
static void files_enter_ctx(int ctx) {
    fl_use_ctx(ctx);
    files_ensure_dirs();
    if (!fl_path[0]) snprintf(fl_path, sizeof(fl_path), "%s", files_home());
    fl_view = 0;
    fl_view_name[0] = 0;
    fl_dialog_mode = 0;
    fl_kb_which = 0;
    fl_status[0] = 0;
    fl_ctx_row = -1;
    fl_click_row = -1;
    fl_drag_row = -1;
    fl_drag_active = 0;
    fl_drag_dot = 0;
    files_free_image();
    files_load(1);
    fl_tab_sync();
}

static void files_enter_window(int id) {
    int k = files_ctx_of_window(id);
    if (k >= 0) files_enter_ctx(k);
}

static void files_reset_ctx(int ctx) {
    fl_use_ctx(ctx);
    files_free_image();
    fl_view = 0;
    fl_view_name[0] = 0;
    fl_dialog_mode = 0;
    fl_dialog = NULL;
    fl_input_ta = NULL;
    fl_list = NULL;
    fl_rows_built = 0;
    fl_status_lbl = NULL;
    fl_scroll_y = 0;
    fl_ta_path = NULL;
    fl_ta_search = NULL;
    fl_img_obj = NULL;
    fl_text_box = NULL;
    fl_kb_which = 0;
    fl_ctx_row = -1;
    fl_click_row = -1;
    fl_drag_row = -1;
    fl_drag_active = 0;
    fl_drag_dot = 0;
    fl_status[0] = 0;
    fl_tab_n = 0;
    fl_tab_cur = 0;
    fl_dialog_err[0] = 0;
    fl_undo_n = 0;
}

static void files_reset_window(int id) {
    int k = files_ctx_of_window(id);
    if (k >= 0) files_reset_ctx(k);
}

#include "ui_files_view.inc"
#include "ui_files_undo.inc"
#include "ui_files_dnd.inc"
