/* ---------- start menu, top bar and taskbar ----------
 * Included from ui.c directly after ui_desktop.inc. */
/* ---------- start menu ---------- */
static lv_obj_t *start_recent_lbl, *start_recent_btns[UI_RECENT_MAX];
static lv_obj_t *task_clock_btn, *task_reveal;
static int task_taskbar_shown = 0;
static long task_reveal_until_ms = 0;
static void taskbar_apply_visibility(void);
static void start_layout_tiles(void);
static void start_edit_build(void);

/* ---------- start menu arrangement (0.1.0-beta.19) ---------- */
/* Every app can be pinned/hidden and reordered. The choice is saved in
 * /etc/valeos/start.conf (VALEOS_START_CONFIG for tests). No app is mandatory:
 * hiding every tile leaves an empty start menu, the search still works. */
static const char *const start_app_keys[APP_COUNT] = {
    "install", "disks", "system", "settings", "net", "files", "store", "notes", "help", "update", "lock"
};
static int start_order[APP_COUNT];
static int start_show[APP_COUNT];
/* Removed bundled shell apps (0.1.0-beta.20): they disappear from start menu,
 * search and recent tiles, but the shell and the restore list stay intact. */
static int start_removed[APP_COUNT];
static int start_custom = 0;
static lv_obj_t *start_edit_scroll, *start_edit_btn;
static int start_edit_mode = 0;
static char start_file_hits[START_FILE_MAX][700];
static char start_file_subs[START_FILE_MAX][240];
static int start_file_n = 0;

static void start_conf_defaults(void) {
    for (int i = 0; i < APP_COUNT; i++) { start_order[i] = i; start_show[i] = 1; start_removed[i] = 0; }
    start_custom = 0;
}

static int start_app_removed(int app) {
    return app >= 0 && app < APP_COUNT && start_removed[app];
}

static int start_key_index(const char *s, size_t len) {
    for (int i = 0; i < APP_COUNT; i++) {
        if (strlen(start_app_keys[i]) == len && !strncmp(start_app_keys[i], s, len)) return i;
    }
    return -1;
}

static const char *start_conf_read_path(void) {
    const char *ov = getenv("VALEOS_START_CONFIG");
    if (ov && ov[0]) return ov;
    static const char *const paths[3] = { "/etc/valeos/start.conf", "/run/valeos/start.conf", "/tmp/valeos-start.conf" };
    for (int i = 0; i < 3; i++) if (access(paths[i], F_OK) == 0) return paths[i];
    return paths[0];
}

static void start_conf_load(void) {
    start_conf_defaults();
    FILE *f = fopen(start_conf_read_path(), "r");
    if (!f) return;
    char buf[1024];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    int got_order = 0;
    char *save = NULL;
    for (char *line = strtok_r(buf, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        if (!strncmp(line, "order=", 6)) {
            start_custom = 1;
            got_order = 1;
            int seen[APP_COUNT] = {0};
            int pos = 0;
            char *p = line + 6;
            while (*p) {
                char *comma = strchr(p, ',');
                size_t len = comma ? (size_t)(comma - p) : strlen(p);
                int idx = start_key_index(p, len);
                if (idx >= 0 && !seen[idx]) { seen[idx] = 1; start_order[pos++] = idx; }
                if (!comma) break;
                p = comma + 1;
            }
            for (int i = 0; i < APP_COUNT; i++)
                if (!seen[i] && pos < APP_COUNT) start_order[pos++] = i;
            while (pos < APP_COUNT) { start_order[pos] = pos; pos++; }
        } else if (!strncmp(line, "hidden=", 7)) {
            start_custom = 1;
            char *p = line + 7;
            while (*p) {
                char *comma = strchr(p, ',');
                size_t len = comma ? (size_t)(comma - p) : strlen(p);
                int idx = start_key_index(p, len);
                if (idx >= 0) start_show[idx] = 0;
                if (!comma) break;
                p = comma + 1;
            }
        } else if (!strncmp(line, "removed=", 8)) {
            start_custom = 1;
            char *p = line + 8;
            while (*p) {
                char *comma = strchr(p, ',');
                size_t len = comma ? (size_t)(comma - p) : strlen(p);
                int idx = start_key_index(p, len);
                if (idx >= 0) start_removed[idx] = 1;
                if (!comma) break;
                p = comma + 1;
            }
        }
    }
    (void)got_order;
}

static int start_conf_write_file(const char *path) {
    char buf[768];
    size_t n = 0;
    n += (size_t)snprintf(buf + n, sizeof(buf) - n, "version=1\norder=");
    for (int i = 0; i < APP_COUNT && n + 16 < sizeof(buf); i++)
        n += (size_t)snprintf(buf + n, sizeof(buf) - n, "%s%s", i ? "," : "", start_app_keys[start_order[i]]);
    n += (size_t)snprintf(buf + n, sizeof(buf) - n, "\nhidden=");
    int any = 0;
    for (int i = 0; i < APP_COUNT && n + 16 < sizeof(buf); i++) {
        int app = start_order[i];
        if (start_show[app]) continue;
        n += (size_t)snprintf(buf + n, sizeof(buf) - n, "%s%s", any ? "," : "", start_app_keys[app]);
        any = 1;
    }
    n += (size_t)snprintf(buf + n, sizeof(buf) - n, "\nremoved=");
    any = 0;
    for (int i = 0; i < APP_COUNT && n + 16 < sizeof(buf); i++) {
        int app = start_order[i];
        if (!start_removed[app]) continue;
        n += (size_t)snprintf(buf + n, sizeof(buf) - n, "%s%s", any ? "," : "", start_app_keys[app]);
        any = 1;
    }
    n += (size_t)snprintf(buf + n, sizeof(buf) - n, "\n");
    char tmp[400];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return -1;
    size_t w = fwrite(buf, 1, n, f);
    int bad = w != n || fclose(f) != 0;
    if (!bad && rename(tmp, path) != 0) bad = 1;
    if (bad) { unlink(tmp); return -1; }
    return 0;
}

static void start_conf_save(void) {
    start_custom = 1;
    const char *ov = getenv("VALEOS_START_CONFIG");
    if (ov && ov[0]) {
        int ok = start_conf_write_file(ov) == 0;
        fprintf(stderr, "valeos: start config saved path=%s ok=%d\n", ov, ok);
        fflush(stderr);
        return;
    }
    static const char *const paths[3] = { "/etc/valeos/start.conf", "/run/valeos/start.conf", "/tmp/valeos-start.conf" };
    for (int i = 0; i < 3; i++) {
        if (start_conf_write_file(paths[i]) == 0) {
            fprintf(stderr, "valeos: start config saved path=%s\n", paths[i]);
            fflush(stderr);
            return;
        }
    }
    fprintf(stderr, "valeos: start config save failed\n");
    fflush(stderr);
}

static void start_conf_clear(void) {
    start_conf_defaults();
    const char *ov = getenv("VALEOS_START_CONFIG");
    if (ov && ov[0]) { unlink(ov); return; }
    unlink("/etc/valeos/start.conf");
    unlink("/run/valeos/start.conf");
    unlink("/tmp/valeos-start.conf");
}
static lv_obj_t *start_store_lbl, *start_store_btns[UI_STORE_MAX];
static UiStoreInstalled start_store_list[UI_STORE_MAX];
static int start_store_n = 0;

static void start_store_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= start_store_n) return;
    char id[UI_STORE_ID_LEN];
    snprintf(id, sizeof(id), "%s", start_store_list[idx].id);
    start_menu_set_open(0);
    store_launch_id(id);
}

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

/* 1 when hay contains needle, ignoring ASCII case (local file search). */
static int start_ci_contains(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0]) return 0;
    for (const char *h = hay; *h; h++) {
        const char *a = h, *b = needle;
        while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b)) { a++; b++; }
        if (!*b) return 1;
    }
    return 0;
}

/* Bounded search over the home folder: at most START_FILE_MAX hits, depth 4,
 * 1200 entries scanned. Hidden folders (trash) are skipped. */
static void start_scan_files(const char *dir, const char *home, const char *q, int depth, int *scanned) {
    if (start_file_n >= START_FILE_MAX || depth > 4 || *scanned >= 1200) return;
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && start_file_n < START_FILE_MAX && *scanned < 1200) {
        if (de->d_name[0] == '.') continue;
        (*scanned)++;
        char full[700];
        if (snprintf(full, sizeof(full), "%s/%s", dir, de->d_name) >= (int)sizeof(full)) continue;
        struct stat st;
        if (lstat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            start_scan_files(full, home, q, depth + 1, scanned);
        } else if (S_ISREG(st.st_mode) && start_ci_contains(de->d_name, q)) {
            int j = start_file_n++;
            snprintf(start_file_hits[j], sizeof(start_file_hits[j]), "%s", full);
            char parent[700];
            ui_path_parent(full, parent, sizeof(parent));
            size_t hl = strlen(home);
            if (strncmp(parent, home, hl) == 0 && parent[hl] == '/') {
                snprintf(start_file_subs[j], sizeof(start_file_subs[j]), "%.*s",
                         (int)sizeof(start_file_subs[j]) - 1, parent + hl + 1);
            } else {
                snprintf(start_file_subs[j], sizeof(start_file_subs[j]), "%.*s",
                         (int)sizeof(start_file_subs[j]) - 1, parent);
            }
        }
    }
    closedir(d);
}

/* Open a start-search file hit: focus Files, go to its folder and open it. */
static void start_open_file_path(const char *path) {
    open_app(APP_FILES);
    int wid = (wm.active == WIN_FILES || wm.active == WIN_FILES2) ? wm.active : WIN_FILES;
    int k = files_ctx_of_window(wid);
    if (k < 0) return;
    files_ctx_use_window(wid);
    char dir[700];
    ui_path_parent(path, dir, sizeof(dir));
    files_go(dir, 1);
    const char *base = ui_path_base(path);
    for (int i = 0; i < fl_count; i++) {
        if (!strcmp(fl_entries[i].name, base)) { files_open_row(i); break; }
    }
    render_window(wid);
}

/* Sentinel row for the start search calculator (0.1.0-beta.22). */
#define START_CALC_ITEM (-2)

static void start_activate_item(int idx) {
    if (idx == START_CALC_ITEM) {
        if (!start_calc_result[0]) return;
        text_clip_set(start_calc_result);
        char msg[160];
        snprintf(msg, sizeof(msg),
                 L("Ergebnis %s kopiert – mit Strg+V einfügen.",
                   "Result %s copied – paste with Ctrl+V."), start_calc_result);
        toast_show(msg, 1);
        fprintf(stderr, "valeos: calc copy result=%s\n", start_calc_result);
        fflush(stderr);
        return;
    }
    if (idx >= START_ITEM_COUNT) {
        int j = idx - START_ITEM_COUNT;
        start_menu_set_open(0);
        if (j >= 0 && j < start_file_n) start_open_file_path(start_file_hits[j]);
        return;
    }
    if (idx < 0) return;
    const StartItem *it = &start_items[idx];
    start_menu_set_open(0);
    if (it->app >= 0) { open_app(it->app); return; }
    if (it->section >= 0) {
        settings_tab = it->section;
        settings_search[0] = 0;
        settings_search_last[0] = 0;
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
    if (start_edit_mode) {
        if (start_scroll) lv_obj_add_flag(start_scroll, LV_OBJ_FLAG_HIDDEN);
        if (start_results) lv_obj_add_flag(start_results, LV_OBJ_FLAG_HIDDEN);
        if (search_ta) lv_obj_add_flag(search_ta, LV_OBJ_FLAG_HIDDEN);
        if (search_clear) lv_obj_add_flag(search_clear, LV_OBJ_FLAG_HIDDEN);
        if (start_edit_scroll) lv_obj_clear_flag(start_edit_scroll, LV_OBJ_FLAG_HIDDEN);
        if (start_edit_btn) {
            lv_obj_t *l = lv_obj_get_child(start_edit_btn, 0);
            if (l) lv_label_set_text(l, L("Fertig", "Done"));
        }
        start_edit_build();
        return;
    }
    if (start_edit_scroll) lv_obj_add_flag(start_edit_scroll, LV_OBJ_FLAG_HIDDEN);
    if (start_scroll) lv_obj_clear_flag(start_scroll, LV_OBJ_FLAG_HIDDEN);
    if (search_ta) lv_obj_clear_flag(search_ta, LV_OBJ_FLAG_HIDDEN);
    if (start_edit_btn) {
        lv_obj_t *l = lv_obj_get_child(start_edit_btn, 0);
        if (l) lv_label_set_text(l, L("Anpassen", "Customise"));
    }
    if (searching) {
        for (int i = 0; i < APP_COUNT; i++) {
            if (start_tiles[i]) lv_obj_add_flag(start_tiles[i], LV_OBJ_FLAG_HIDDEN);
        }
        for (int g = 0; g < APP_GROUP_COUNT; g++) {
            if (start_group_lbl[g]) lv_obj_add_flag(start_group_lbl[g], LV_OBJ_FLAG_HIDDEN);
        }
        if (start_empty_lbl) lv_obj_add_flag(start_empty_lbl, LV_OBJ_FLAG_HIDDEN);
        if (start_tail) lv_obj_add_flag(start_tail, LV_OBJ_FLAG_HIDDEN);
        if (start_store_lbl) lv_obj_add_flag(start_store_lbl, LV_OBJ_FLAG_HIDDEN);
        for (int i = 0; i < UI_STORE_MAX; i++)
            if (start_store_btns[i]) lv_obj_add_flag(start_store_btns[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(start_results, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clean(start_results);
        for (int i = 0; i < START_RESULT_MAX; i++) start_result_rows[i] = NULL;
        int idx[START_ITEM_COUNT];
        int n = ui_filter_items(start_search_items, START_ITEM_COUNT, q, idx);
        /* Removed shell apps do not show up in search (0.1.0-beta.20). */
        int keep = 0;
        for (int i = 0; i < n; i++) {
            int item = idx[i];
            if (start_items[item].app >= 0 && start_app_removed(start_items[item].app)) continue;
            idx[keep++] = item;
        }
        n = keep;
        /* Files in the home folder (0.1.0-beta.19): bounded, ad-free search. */
        start_file_n = 0;
        int scanned = 0;
        start_scan_files(files_home(), files_home(), q, 0, &scanned);
        /* Calculator (0.1.0-beta.22): an expression like 12*7 becomes the
         * first row; Enter or a click copies the result. */
        start_calc_show = 0;
        start_calc_result[0] = 0;
        if (q && q[0] &&
            ui_calc_eval(q, settings.lang != 0, start_calc_result, sizeof(start_calc_result)))
            start_calc_show = 1;
        int row_off = start_calc_show ? 1 : 0;
        int total = n + start_file_n;
        start_visible_n = total + row_off;
        if (start_calc_show) start_visible[0] = START_CALC_ITEM;
        for (int i = 0; i < n; i++) start_visible[row_off + i] = idx[i];
        for (int j = 0; j < start_file_n; j++) start_visible[row_off + n + j] = START_ITEM_COUNT + j;
        if (total == 0 && !start_calc_show) {
            make_label(start_results, L("Keine Programme, Dateien oder Einstellungen gefunden.",
                                         "No programs, files or settings found."),
                       24, 12, START_W - 48, 0, C_MUTED, &valeos_font_16);
        } else if (total > 0) {
            /* Flat hit counter above the result list (0.1.0-beta.9). */
            char cnt[48];
            snprintf(cnt, sizeof(cnt), "%d %s", total, L("Treffer", "hits"));
            make_label(start_results, cnt, 24, 2, START_W - 48, 0, C_MUTED, &valeos_font_14);
        }
        if (start_calc_show) {
            lv_obj_t *b = lv_btn_create(start_results);
            lv_obj_set_pos(b, 24, 30);
            lv_obj_set_size(b, START_W - 48, 60);
            style_button(b, C_PANEL, C_AMBER, C_HOVER);
            lv_obj_set_style_border_color(b, lv_color_hex(C_AMBER), LV_STATE_FOCUSED);
            lv_obj_set_style_border_width(b, 2, LV_STATE_FOCUSED);
            char res[64];
            snprintf(res, sizeof(res), "= %s", start_calc_result);
            make_label(b, res, 20, 6, START_W - 88, 0, C_AMBER, &valeos_font_24);
            make_label(b, L("Rechnen · Enter kopiert das Ergebnis",
                             "Calculator · Enter copies the result"),
                       20, 36, START_W - 88, 0, C_MUTED, &valeos_font_14);
            lv_obj_add_event_cb(b, start_result_cb, LV_EVENT_CLICKED, (void *)(intptr_t)START_CALC_ITEM);
            start_result_rows[0] = b;
        }
        for (int i = 0; i < n; i++) {
            const StartItem *it = &start_items[idx[i]];
            int row = row_off + i;
            lv_obj_t *b = lv_btn_create(start_results);
            lv_obj_set_pos(b, 24, 30 + row * 68);
            lv_obj_set_size(b, START_W - 48, 60);
            style_button(b, C_BG, C_LINE, C_HOVER);
            lv_obj_set_style_border_color(b, lv_color_hex(C_AMBER), LV_STATE_FOCUSED);
            lv_obj_set_style_border_width(b, 2, LV_STATE_FOCUSED);
            make_app_icon_obj(b, it->app >= 0 ? it->app : APP_SETTINGS, 12, 14, 28, C_AMBER);
            make_label(b, it->name, 52, 8, START_W - 120, 0, C_TEXT, &valeos_font_20);
            make_label(b, it->sub, 52, 34, START_W - 120, 0, C_MUTED, &valeos_font_14);
            lv_obj_add_event_cb(b, start_result_cb, LV_EVENT_CLICKED, (void *)(intptr_t)idx[i]);
            start_result_rows[row] = b;
        }
        for (int j = 0; j < start_file_n; j++) {
            int row = row_off + n + j;
            lv_obj_t *b = lv_btn_create(start_results);
            lv_obj_set_pos(b, 24, 30 + row * 68);
            lv_obj_set_size(b, START_W - 48, 60);
            style_button(b, C_BG, C_LINE, C_HOVER);
            lv_obj_set_style_border_color(b, lv_color_hex(C_AMBER), LV_STATE_FOCUSED);
            lv_obj_set_style_border_width(b, 2, LV_STATE_FOCUSED);
            make_app_icon_obj(b, APP_FILES, 12, 14, 28, C_AMBER);
            make_label(b, ui_path_base(start_file_hits[j]), 52, 8, START_W - 120, 0, C_TEXT, &valeos_font_20);
            char sub[260];
            snprintf(sub, sizeof(sub), "%s · %.200s", L("Datei", "File"), start_file_subs[j][0] ? start_file_subs[j] : "/");
            make_label(b, sub, 52, 34, START_W - 120, 0, C_MUTED, &valeos_font_14);
            lv_obj_add_event_cb(b, start_result_cb, LV_EVENT_CLICKED, (void *)(intptr_t)(START_ITEM_COUNT + j));
            start_result_rows[row] = b;
        }
        if (start_scroll) lv_obj_scroll_to_y(start_scroll, 0, LV_ANIM_OFF);
        lv_obj_scroll_to_y(start_results, 0, LV_ANIM_OFF);
    } else {
        if (start_results) lv_obj_add_flag(start_results, LV_OBJ_FLAG_HIDDEN);
        for (int i = 0; i < START_RESULT_MAX; i++) start_result_rows[i] = NULL;
        if (start_tail) lv_obj_clear_flag(start_tail, LV_OBJ_FLAG_HIDDEN);
        int indices[APP_COUNT];
        int n = 0;
        if (start_custom) {
            for (int i = 0; i < APP_COUNT; i++) {
                int app = start_order[i];
                if (app >= 0 && app < APP_COUNT && start_show[app] && !start_removed[app]) indices[n++] = app;
            }
        } else {
            n = ui_filter_apps(app_names, APP_COUNT, q, indices);
            int keep = 0;
            for (int i = 0; i < n; i++)
                if (!start_app_removed(indices[i])) indices[keep++] = indices[i];
            n = keep;
        }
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
            if (i < recent_count && !start_app_removed(recent_apps[i])) {
                int app = recent_apps[i];
                lv_obj_t *l = lv_obj_get_child(b, 0);
                if (l) lv_label_set_text(l, (app >= 0 && app < APP_COUNT) ? app_names[app] : "");
                lv_obj_set_pos(b, 24 + i * 160, 26);
                lv_obj_clear_flag(b, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (start_custom) {
            /* Custom order: one flat grid, every visible app in start_order. */
            if (start_group_lbl[0]) {
                lv_label_set_text(start_group_lbl[0], L("Angeheftet", "Pinned"));
                if (n > 0) {
                    lv_obj_set_pos(start_group_lbl[0], 24, y);
                    lv_obj_clear_flag(start_group_lbl[0], LV_OBJ_FLAG_HIDDEN);
                    y += 30;
                }
            }
            for (int k = 0; k < n; k++) {
                int app = indices[k];
                if (!start_tiles[app]) continue;
                int col = k % 2;
                int row = k / 2;
                lv_obj_set_pos(start_tiles[app], 24 + col * (TILE_W + 16), y + row * (TILE_H + 16));
                lv_obj_clear_flag(start_tiles[app], LV_OBJ_FLAG_HIDDEN);
            }
            if (n > 0) y += ((n + 1) / 2) * (TILE_H + 16) + 16;
        } else {
            if (start_group_lbl[0]) lv_label_set_text(start_group_lbl[0], group_names[0]);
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
        }
        start_visible_n = n;
        for (int k = 0; k < n; k++) start_visible[k] = indices[k];
        /* Installed store programs (0.1.0-beta.18): click starts via entry. */
        start_store_n = store_start_list(start_store_list, UI_STORE_MAX);
        if (start_store_n < 0) start_store_n = 0;
        if (start_store_lbl) {
            if (start_store_n > 0) {
                lv_obj_set_pos(start_store_lbl, 24, y);
                lv_obj_clear_flag(start_store_lbl, LV_OBJ_FLAG_HIDDEN);
                y += 30;
            } else {
                lv_obj_add_flag(start_store_lbl, LV_OBJ_FLAG_HIDDEN);
            }
        }
        for (int i = 0; i < UI_STORE_MAX; i++) {
            lv_obj_t *b = start_store_btns[i];
            if (!b) continue;
            if (i < start_store_n) {
                char txt[160];
                snprintf(txt, sizeof(txt), "%s %s", start_store_list[i].name, start_store_list[i].version);
                lv_obj_t *l = lv_obj_get_child(b, 0);
                if (l) lv_label_set_text(l, txt);
                lv_obj_set_pos(b, 24, y);
                lv_obj_clear_flag(b, LV_OBJ_FLAG_HIDDEN);
                y += 46;
            } else {
                lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (start_empty_lbl) {
            if (n == 0) {
                lv_label_set_text(start_empty_lbl, start_custom
                    ? L("Keine Programme angeheftet. Anpassen öffnet die Liste.",
                        "No programs pinned. Customise opens the list.")
                    : L("Keine Programme gefunden.", "No programs found."));
                lv_obj_clear_flag(start_empty_lbl, LV_OBJ_FLAG_HIDDEN);
            } else lv_obj_add_flag(start_empty_lbl, LV_OBJ_FLAG_HIDDEN);
        }
        if (start_tail) lv_obj_set_pos(start_tail, 0, y > 0 ? y : 1);
        if (start_scroll) lv_obj_scroll_to_y(start_scroll, 0, LV_ANIM_OFF);
    }
    if (search_clear) {
        if (q && q[0]) lv_obj_clear_flag(search_clear, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(search_clear, LV_OBJ_FLAG_HIDDEN);
    }
}

/* ---------- start edit controls (0.1.0-beta.19) ---------- */
static void start_edit_toggle_cb(lv_event_t *e) {
    (void)e;
    start_edit_mode = !start_edit_mode;
    if (search_ta) lv_textarea_set_text(search_ta, "");
    start_layout_tiles();
}

static void start_edit_move_cb(lv_event_t *e) {
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    int app = code / 2;
    int dir = (code & 1) ? 1 : -1;
    int pos = -1;
    for (int i = 0; i < APP_COUNT; i++) if (start_order[i] == app) { pos = i; break; }
    if (pos < 0) return;
    int other = pos + dir;
    if (other < 0 || other >= APP_COUNT) return;
    int tmp = start_order[pos];
    start_order[pos] = start_order[other];
    start_order[other] = tmp;
    start_conf_save();
    start_layout_tiles();
}

static void start_edit_show_cb(lv_event_t *e) {
    int app = (int)(intptr_t)lv_event_get_user_data(e);
    if (app < 0 || app >= APP_COUNT) return;
    start_show[app] = !start_show[app];
    start_conf_save();
    start_layout_tiles();
}

static void start_edit_reset_cb(lv_event_t *e) {
    (void)e;
    start_conf_clear();
    start_layout_tiles();
}

static void start_edit_remove_cb(lv_event_t *e) {
    int app = (int)(intptr_t)lv_event_get_user_data(e);
    if (app < 0 || app >= APP_COUNT) return;
    start_removed[app] = !start_removed[app];
    start_conf_save();
    fprintf(stderr, "valeos: start app removed app=%s removed=%d\n", start_app_keys[app], start_removed[app]);
    fflush(stderr);
    start_layout_tiles();
}

static void start_edit_build(void) {
    if (!start_edit_scroll) return;
    lv_obj_clean(start_edit_scroll);
    make_label(start_edit_scroll, L("Startmenü anpassen", "Customise start menu"), 24, 8, 320, 0, C_TEXT, &valeos_font_20);
    make_btn(start_edit_scroll, L("Standard", "Defaults"), START_W - 24 - 140, 2, 140, 34, 0, start_edit_reset_cb, NULL);
    make_label(start_edit_scroll,
               L("Hoch/Runter sortiert, Ausblenden verbirgt, Entfernen deinstalliert.\nJede App laesst sich hier wiederherstellen; die Shell bleibt bedienbar.",
                 "Up/down sorts, Hide hides, Remove uninstalls.\nEvery app can be restored here; the shell stays usable."),
               24, 44, START_W - 48, 0, C_MUTED, &valeos_font_14);
    int y = 92;
    for (int i = 0; i < APP_COUNT; i++) {
        int app = start_order[i];
        char lab[96];
        int off = start_show[app] && !start_removed[app];
        snprintf(lab, sizeof(lab), "%s%s%s", app_names[app], start_removed[app] ? L(" (entfernt)", " (removed)") :
                 (start_show[app] ? "" : L(" (aus)", " (off)")), "");
        make_label(start_edit_scroll, lab, 16, y + 10, 124, 0, off ? C_TEXT : C_MUTED, &valeos_font_16);
        make_btn(start_edit_scroll, L("Hoch", "Up"), 144, y, 56, 34, 0, start_edit_move_cb, (void *)(intptr_t)(app * 2));
        make_btn(start_edit_scroll, L("Runter", "Down"), 204, y, 66, 34, 0, start_edit_move_cb, (void *)(intptr_t)(app * 2 + 1));
        make_btn(start_edit_scroll, start_show[app] ? L("Ausblenden", "Hide") : L("Anheften", "Pin"),
                 274, y, 102, 34, start_show[app] ? 0 : 1, start_edit_show_cb, (void *)(intptr_t)app);
        make_btn(start_edit_scroll, start_removed[app] ? L("Wiederherstellen", "Restore") : L("Entfernen", "Remove"),
                 382, y, 126, 34, start_removed[app] ? 1 : 0, start_edit_remove_cb, (void *)(intptr_t)app);
        y += 42;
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

/* Query the start results were last built for (0.1.0-beta.14). The keyboard
 * types through lv_textarea_set_text, which fires VALUE_CHANGED once per
 * character and once more at the end; without this check every key rebuilt
 * the tiles several times. */
static char start_last_query[128];

static void search_changed_cb(lv_event_t *e) {
    (void)e;
    const char *q = search_ta ? lv_textarea_get_text(search_ta) : "";
    if (!strcmp(q, start_last_query)) {
        if (start_open) kb_focus = search_ta;
        return;
    }
    snprintf(start_last_query, sizeof(start_last_query), "%s", q);
    start_update_filter();
    if (start_open) kb_focus = search_ta;
}

static void search_clear_cb(lv_event_t *e) {
    (void)e;
    if (!search_ta) return;
    /* VALUE_CHANGED from set_text runs search_changed_cb when text was there. */
    lv_textarea_set_text(search_ta, "");
    if (start_open) kb_focus = search_ta;
}

static void start_activate_first(void) {
    if (start_searching()) {
        int item = start_sel >= 0 && start_sel < start_visible_n ? start_visible[start_sel]
                                                                 : (start_visible_n > 0 ? start_visible[0] : -1);
        if (item >= 0 || item == START_CALC_ITEM) start_activate_item(item);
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
    long t0 = ui_mono_ms();
    context_close();
    start_menu_set_open(!start_open);
    lv_refr_now(NULL);
    fprintf(stderr, "valeos: measure taskbar_start_ms=%ld open=%d\n", ui_mono_ms() - t0, start_open);
    fflush(stderr);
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
    if (open) {
        if (notif_is_open) notif_close();
        /* Quick panel and calendar are exclusive with the start menu
         * (0.1.0-beta.14): opening Start closes them. */
        top_panels_close();
    }
    start_open = open ? 1 : 0;
    start_edit_mode = 0;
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

/* Open the start menu directly in the edit view (taskbar context menu,
 * 0.1.0-beta.21). */
static void start_open_edit(void) {
    if (!start_menu) return;
    start_menu_set_open(1);
    start_edit_mode = 1;
    if (search_ta) lv_textarea_set_text(search_ta, "");
    start_layout_tiles();
    fprintf(stderr, "valeos: start edit open\n");
    fflush(stderr);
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
    start_conf_load();
    start_menu = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(start_menu, 0, WORK_TOP);
    lv_obj_set_size(start_menu, START_W, H - TOP_H - TASK_H);
    set_style(start_menu, C_PANEL, C_LINE, 1);
    lv_obj_set_style_border_side(start_menu, LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_clear_flag(start_menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(start_menu, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(start_menu, start_menu_consume_cb, LV_EVENT_CLICKED, NULL);

    start_menu_title = make_label(start_menu, L("Start", "Start"), 24, 16, 160, 0, C_TEXT, &valeos_font_24);
    lv_obj_t *ver = make_label(start_menu, "ValeOS " VALEOS_VERSION, 188, 24, 174, 0, C_MUTED, &valeos_font_14);
    (void)ver;
    start_edit_btn = make_btn(start_menu, L("Anpassen", "Customise"), START_W - 24 - 120, 12, 120, 30, 0,
                              start_edit_toggle_cb, NULL);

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
    lv_textarea_set_placeholder_text(search_ta, L("Suchen oder rechnen · z. B. 12*7", "Search or calculate · e.g. 12*7"));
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
    start_store_lbl = make_label(start_scroll, L("Installierte Programme", "Installed programs"), 24, 0, 300, 0,
                                 C_MUTED, &valeos_font_14);
    lv_obj_add_flag(start_store_lbl, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < UI_STORE_MAX; i++) {
        start_store_btns[i] = make_btn(start_scroll, "", 24, 0, START_W - 48, 40, 0, start_store_cb,
                                       (void *)(intptr_t)i);
        lv_obj_add_flag(start_store_btns[i], LV_OBJ_FLAG_HIDDEN);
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

    /* Edit list for own order, pinning and hiding (0.1.0-beta.19). */
    start_edit_scroll = make_scroll_area(start_menu, 124, menu_h - 124 - 76);
    lv_obj_add_flag(start_edit_scroll, LV_OBJ_FLAG_HIDDEN);

    int ay = (H - TOP_H - TASK_H) - 68;
    make_btn(start_menu, "Neu starten", 24, ay, TILE_W, 44, 0, act_reboot, NULL);
    make_btn(start_menu, "Ausschalten", 24 + TILE_W + 16, ay, TILE_W, 44, 0, act_poweroff, NULL);
    start_layout_tiles();
}

/* ---------- top bar and taskbar ---------- */
static int read_network_status(char *out, size_t n) {
    UiNetInfo ni;
    net_read_hw(&ni);
    if (out && n) ui_net_line(&ni, settings.lang, out, n);
    return ni.kind != UI_NET_NONE && ni.enabled && ni.up;
}

static void clock_update_cb(lv_timer_t *t) {
    (void)t;
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    theme_auto_tick(tm.tm_hour);
    net_read_hw(&net_info);
    char hm[32];
    if (ui_fmt_clock_ex(tm.tm_hour, tm.tm_min, tm.tm_sec, settings.clock12, settings.show_seconds, hm, sizeof(hm)) != 0)
        snprintf(hm, sizeof(hm), "--:--");
    static char last_hm[32] = "";
    if (task_clock_lbl && strcmp(hm, last_hm) != 0) {
        snprintf(last_hm, sizeof(last_hm), "%s", hm);
        lv_label_set_text(task_clock_lbl, hm);
    }
    topbar_update();
    if (settings.taskbar_autohide && task_taskbar_shown && ui_mono_ms() > task_reveal_until_ms) {
        task_taskbar_shown = 0;
        taskbar_apply_visibility();
    }
    int up = net_info.kind != UI_NET_NONE && net_info.enabled && net_info.up;
    /* A real network state change (link or connection of the selected port)
     * becomes a notification; the first sample only sets the reference value. */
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

/* Click on the taskbar clock: month calendar (0.1.0-beta.12). */
static void clock_btn_cb(lv_event_t *e) {
    (void)e;
    toast_close();
    if (start_open) start_menu_set_open(0);
    cal_toggle();
}

/* Click on a bell: notification centre. The start menu, the quick panel and
 * the calendar never stay open together with it. */
static void bell_btn_cb(lv_event_t *e) {
    (void)e;
    toast_close();
    if (start_open) start_menu_set_open(0);
    top_panels_close();
    notif_toggle();
}

/* Click on the thin reveal edge of the auto-hidden taskbar: show the bar for
 * five seconds (then the clock tick hides it again). */
static void task_reveal_cb(lv_event_t *e) {
    (void)e;
    task_taskbar_shown = 1;
    task_reveal_until_ms = ui_mono_ms() + 5000;
    taskbar_apply_visibility();
    update_chrome();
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
    /* Network status: a flat dot, the text and a click for the quick panel. */
    top_net_btn = lv_btn_create(topbar);
    lv_obj_set_pos(top_net_btn, W - 668, 3);
    lv_obj_set_size(top_net_btn, 226, 24);
    style_button(top_net_btn, C_PANEL, C_PANEL, C_HOVER);
    lv_obj_add_event_cb(top_net_btn, top_net_cb, LV_EVENT_CLICKED, NULL);
    top_net_dot = lv_obj_create(top_net_btn);
    lv_obj_set_pos(top_net_dot, 8, 8);
    lv_obj_set_size(top_net_dot, 8, 8);
    set_style(top_net_dot, C_MUTED, C_MUTED, 0);
    lv_obj_clear_flag(top_net_dot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(top_net_dot, LV_OBJ_FLAG_SCROLLABLE);
    top_net_lbl = make_label(top_net_btn, "", 24, 4, 194, 0, C_TEXT, &valeos_font_14);

    /* Volume bar with square knob, then the mute button. */
    memset(&top_volbar, 0, sizeof(top_volbar));
    volbar_build(&top_volbar, topbar, W - 430, 5, 104, 20);
    lv_obj_add_event_cb(top_volbar.box, volbar_event_cb, LV_EVENT_PRESSED, &top_volbar);
    lv_obj_add_event_cb(top_volbar.box, volbar_event_cb, LV_EVENT_PRESSING, &top_volbar);
    lv_obj_add_event_cb(top_volbar.box, volbar_event_cb, LV_EVENT_RELEASED, &top_volbar);
    top_mute_btn = lv_btn_create(topbar);
    lv_obj_set_pos(top_mute_btn, W - 318, 3);
    lv_obj_set_size(top_mute_btn, 36, 24);
    style_button(top_mute_btn, C_PANEL, C_PANEL, C_HOVER);
    lv_obj_add_event_cb(top_mute_btn, mute_btn_cb, LV_EVENT_CLICKED, NULL);
    for (int i = 0; i < 3; i++) {
        lv_obj_t *mb = lv_obj_create(top_mute_btn);
        static const int mx[3] = { 8, 14, 19 }, my[3] = { 5, 2, 0 }, mw[3] = { 6, 5, 5 }, mh[3] = { 6, 12, 16 };
        lv_obj_set_pos(mb, mx[i], my[i]);
        lv_obj_set_size(mb, mw[i], mh[i]);
        set_style(mb, C_TEXT, C_TEXT, 0);
        lv_obj_clear_flag(mb, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(mb, LV_OBJ_FLAG_SCROLLABLE);
        mute_blocks[i] = mb;
    }
    mute_slash = lv_obj_create(top_mute_btn);
    lv_obj_set_pos(mute_slash, 8, 10);
    lv_obj_set_size(mute_slash, 20, 3);
    set_style(mute_slash, C_RED, C_RED, 0);
    lv_obj_clear_flag(mute_slash, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(mute_slash, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(mute_slash, LV_OBJ_FLAG_HIDDEN);

    /* Bell: opens the notification centre. */
    top_bell_btn = lv_btn_create(topbar);
    lv_obj_set_pos(top_bell_btn, W - 278, 3);
    lv_obj_set_size(top_bell_btn, 36, 24);
    style_button(top_bell_btn, C_PANEL, C_PANEL, C_HOVER);
    lv_obj_add_event_cb(top_bell_btn, bell_btn_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *bb = lv_obj_create(top_bell_btn);
    lv_obj_set_pos(bb, 13, 4);
    lv_obj_set_size(bb, 10, 11);
    set_style(bb, C_MUTED, C_MUTED, 0);
    lv_obj_clear_flag(bb, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bb, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *bb2 = lv_obj_create(top_bell_btn);
    lv_obj_set_pos(bb2, 9, 15);
    lv_obj_set_size(bb2, 18, 4);
    set_style(bb2, C_MUTED, C_MUTED, 0);
    lv_obj_clear_flag(bb2, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bb2, LV_OBJ_FLAG_SCROLLABLE);

    /* Clock and date: a click opens the month calendar. */
    top_clock_btn = lv_btn_create(topbar);
    lv_obj_set_pos(top_clock_btn, W - 238, 0);
    lv_obj_set_size(top_clock_btn, 234, TOP_H);
    style_button(top_clock_btn, C_PANEL, C_PANEL, C_HOVER);
    lv_obj_add_event_cb(top_clock_btn, top_clock_cb, LV_EVENT_CLICKED, NULL);
    top_clock_lbl = make_label(top_clock_btn, "", 4, 7, 226, 0, C_TEXT, &valeos_font_14);
    lv_obj_set_style_text_align(top_clock_lbl, LV_TEXT_ALIGN_RIGHT, 0);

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

    task_status_lbl = make_label(taskbar, "", W - 420, (TASK_H - 18) / 2, 230, 0, C_MUTED, &valeos_font_14);
    lv_obj_set_style_text_align(task_status_lbl, LV_TEXT_ALIGN_RIGHT, 0);

    /* Bell with the unread badge: opens the notification centre. The badge is
     * a child of the button so a click on it reaches the button too. */
    task_bell_btn = lv_btn_create(taskbar);
    lv_obj_set_pos(task_bell_btn, W - 172, (TASK_H - 40) / 2);
    lv_obj_set_size(task_bell_btn, 40, 40);
    style_button(task_bell_btn, C_PANEL, C_PANEL, C_HOVER);
    lv_obj_add_event_cb(task_bell_btn, bell_btn_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *tb1 = lv_obj_create(task_bell_btn);
    lv_obj_set_pos(tb1, 15, 9);
    lv_obj_set_size(tb1, 10, 11);
    set_style(tb1, C_MUTED, C_MUTED, 0);
    lv_obj_clear_flag(tb1, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(tb1, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *tb2 = lv_obj_create(task_bell_btn);
    lv_obj_set_pos(tb2, 11, 20);
    lv_obj_set_size(tb2, 18, 4);
    set_style(tb2, C_MUTED, C_MUTED, 0);
    lv_obj_clear_flag(tb2, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(tb2, LV_OBJ_FLAG_SCROLLABLE);
    notif_badge = lv_obj_create(task_bell_btn);
    lv_obj_set_pos(notif_badge, 24, 0);
    lv_obj_set_size(notif_badge, 16, 16);
    set_style(notif_badge, C_AMBER, C_AMBER, 0);
    lv_obj_clear_flag(notif_badge, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(notif_badge, LV_OBJ_FLAG_SCROLLABLE);
    notif_badge_lbl = make_label(notif_badge, "1", 0, 0, 16, 16, C_DARK, &valeos_font_14);
    lv_obj_set_style_text_align(notif_badge_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(notif_badge_lbl);
    lv_obj_add_flag(notif_badge, LV_OBJ_FLAG_HIDDEN);

    /* The clock is a button: it opens the month calendar. */
    lv_obj_t *cbtn = lv_btn_create(taskbar);
    task_clock_btn = cbtn;
    lv_obj_set_pos(cbtn, W - 128, (TASK_H - 40) / 2);
    lv_obj_set_size(cbtn, 124, 40);
    style_button(cbtn, C_PANEL, C_PANEL, C_HOVER);
    lv_obj_add_event_cb(cbtn, clock_btn_cb, LV_EVENT_CLICKED, NULL);
    task_clock_lbl = make_label(cbtn, "--:--", 2, 8, 116, 0, C_TEXT, &valeos_font_16);
    lv_obj_set_style_text_align(task_clock_lbl, LV_TEXT_ALIGN_RIGHT, 0);

    /* Reveal edge for auto-hide: a thin amber strip at the taskbar side. */
    task_reveal = make_btn(lv_layer_top(), L("Taskleiste einblenden", "Show taskbar"), 0,
                           settings.taskbar_top ? 0 : H - 22, W, 22, 1, task_reveal_cb, NULL);
    lv_obj_add_flag(task_reveal, LV_OBJ_FLAG_HIDDEN);

    if (start_menu_title) lv_label_set_text(start_menu_title, L("Start", "Start"));

    /* Window preview panel (0.1.0-beta.13): filled by preview_show_for and
     * placed by preview_update; the panel itself is not clickable, its hit
     * areas are transparent buttons built with every preview. */
    win_preview = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(win_preview, 0, 0);
    lv_obj_set_size(win_preview, 268, 172);
    set_style(win_preview, C_PANEL, C_AMBER, 2);
    lv_obj_clear_flag(win_preview, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(win_preview, LV_OBJ_FLAG_CLICKABLE);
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
    if (task_bell_btn) lv_obj_set_pos(task_bell_btn, W - 172, (TASK_H - 40) / 2);
    if (task_status_lbl) lv_obj_set_pos(task_status_lbl, W - 420, (TASK_H - 18) / 2);
    taskbar_apply_visibility();
    update_chrome();
}

/* Apply which taskbar symbols are visible and the auto-hide state. The bar
 * always keeps room in the work area; hiding only removes it from view. */
static void taskbar_apply_visibility(void) {
    if (!settings.taskbar_autohide) {
        task_taskbar_shown = 0;
        task_reveal_until_ms = 0;
    }
    if (taskbar) {
        int hide = settings.taskbar_autohide && !task_taskbar_shown;
        if (hide) lv_obj_add_flag(taskbar, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(taskbar, LV_OBJ_FLAG_HIDDEN);
    }
    if (start_btn) {
        if (settings.taskbar_show_start) lv_obj_clear_flag(start_btn, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(start_btn, LV_OBJ_FLAG_HIDDEN);
    }
    if (task_status_lbl) {
        if (settings.taskbar_show_status) lv_obj_clear_flag(task_status_lbl, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(task_status_lbl, LV_OBJ_FLAG_HIDDEN);
    }
    if (task_bell_btn) {
        if (settings.taskbar_show_bell) lv_obj_clear_flag(task_bell_btn, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(task_bell_btn, LV_OBJ_FLAG_HIDDEN);
    }
    if (task_clock_btn) {
        if (settings.taskbar_show_clock) lv_obj_clear_flag(task_clock_btn, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(task_clock_btn, LV_OBJ_FLAG_HIDDEN);
    }
    if (task_reveal) {
        if (settings.taskbar_autohide && !task_taskbar_shown) {
            lv_obj_set_pos(task_reveal, 0, settings.taskbar_top ? 0 : H - 22);
            lv_obj_clear_flag(task_reveal, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(task_reveal);
        } else {
            lv_obj_add_flag(task_reveal, LV_OBJ_FLAG_HIDDEN);
        }
    }
}
