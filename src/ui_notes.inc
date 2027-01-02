/* ---------- Notes app (0.1.0-beta.14) ----------
 * Flat note editor: list of .txt notes on the left, title and text on the
 * right, word count in the status bar. Notes are stored as UTF-8 text files
 * in ~/Notizen; VALEOS_NOTES_DIR overrides the folder for host tests (the
 * real system never sets it). Included from ui.c before ui_desktop.inc. */

#define NOTES_MAX 128
#define UI_NOTE_BUF 65537
#define NOTES_LIST_MAX_W 220

enum { NOTES_PROMPT_NONE = 0, NOTES_PROMPT_DELETE, NOTES_PROMPT_LEAVE };
enum { NOTES_ACT_CLOSE = -1, NOTES_ACT_NEW = 1, NOTES_ACT_OPEN = 2 };

typedef struct { char name[UI_NOTE_NAME_MAX]; } NoteEntry;

static NoteEntry notes_entries[NOTES_MAX];
static int notes_count = 0;
static int notes_current = -1;
static char notes_loaded[UI_NOTE_NAME_MAX];   /* base name on disk, "" = new */
static char notes_title_buf[UI_NOTE_NAME_MAX];
static char notes_body_buf[UI_NOTE_BUF];
static int notes_dirty = 0;
static int notes_prompt = NOTES_PROMPT_NONE;
static int notes_pending = 0;                 /* 0 none, NOTES_ACT_* (+ index) */
static int notes_focus = 0;                   /* 0 title, 1 body, 2 search */
static char notes_query[64];                  /* title filter (0.1.0-beta.23) */
static int notes_filter_queued = 0;
static lv_obj_t *notes_ta_title = NULL, *notes_ta_body = NULL, *notes_ta_search = NULL;
static lv_obj_t *notes_list_box = NULL, *notes_status_lbl = NULL;
static lv_obj_t *notes_btn_new = NULL, *notes_btn_save = NULL, *notes_btn_delete = NULL;

static void notes_render(void);
static void notes_render_list(void);
static void notes_new_now(void);
static int notes_open_now(int idx);
static int notes_save(void);
static void notes_do_pending(void);
static void notes_leave_or(int act);
static void notes_delete_request(void);
static void notes_delete_confirm(void);
static int notes_active(void);

/* ---------- storage ---------- */

static const char *notes_dir(void) {
    static char dir[256];
    const char *env = getenv("VALEOS_NOTES_DIR");
    if (env && env[0]) snprintf(dir, sizeof(dir), "%s", env);
    else snprintf(dir, sizeof(dir), "/home/%s/Notizen",
                  ui_user_valid(settings.user) ? settings.user : "valeos");
    return dir;
}

static void notes_mkdir_p(const char *path) {
    char tmp[300];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    mkdir(tmp, 0755);
}

static void notes_path(const char *name, char *out, size_t n) {
    snprintf(out, n, "%s/%s.txt", notes_dir(), name);
}

static int notes_name_cmp(const void *a, const void *b) {
    return strcmp(((const NoteEntry *)a)->name, ((const NoteEntry *)b)->name);
}

static void notes_scan(void) {
    notes_count = 0;
    DIR *d = opendir(notes_dir());
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && notes_count < NOTES_MAX) {
        const char *fn = de->d_name;
        if (fn[0] == '.') continue;
        size_t l = strlen(fn);
        if (l <= 4 || l - 4 >= UI_NOTE_NAME_MAX) continue;
        if (strcmp(fn + l - 4, ".txt") != 0) continue;
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", notes_dir(), fn);
        struct stat st;
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        memcpy(notes_entries[notes_count].name, fn, l - 4);
        notes_entries[notes_count].name[l - 4] = 0;
        notes_count++;
    }
    closedir(d);
    qsort(notes_entries, (size_t)notes_count, sizeof(notes_entries[0]), notes_name_cmp);
}

/* ---------- state and widgets ---------- */

static int notes_state(void) {
    return notes_dirty ? 1 : (notes_loaded[0] ? 0 : 2);
}

static void notes_update_status(void) {
    if (!notes_status_lbl) return;
    char buf[96];
    ui_note_status_text(ui_note_words(notes_body_buf), (int)strlen(notes_body_buf), notes_state(),
                        buf, sizeof(buf));
    lv_label_set_text(notes_status_lbl, buf);
}

static void notes_drop_widgets(void) {
    notes_ta_title = notes_ta_body = notes_ta_search = NULL;
    notes_list_box = notes_status_lbl = NULL;
    notes_btn_new = notes_btn_save = notes_btn_delete = NULL;
}

static void notes_reset_ui(void) {
    notes_drop_widgets();
    notes_prompt = NOTES_PROMPT_NONE;
    notes_pending = 0;
    notes_query[0] = 0;
}

static void notes_render(void) {
    if (wm.w[WIN_NOTES].exists) render_window(WIN_NOTES);
}

static void notes_title_changed_cb(lv_event_t *e) {
    (void)e;
    if (!notes_ta_title) return;
    const char *t = lv_textarea_get_text(notes_ta_title);
    if (!t) t = "";
    if (strcmp(t, notes_title_buf) == 0) return;
    snprintf(notes_title_buf, sizeof(notes_title_buf), "%s", t);
    notes_dirty = 1;
    notes_update_status();
}

static void notes_body_changed_cb(lv_event_t *e) {
    (void)e;
    if (!notes_ta_body) return;
    const char *t = lv_textarea_get_text(notes_ta_body);
    if (!t) t = "";
    if (strcmp(t, notes_body_buf) == 0) return;
    size_t n = strlen(t);
    if (n >= sizeof(notes_body_buf)) n = sizeof(notes_body_buf) - 1;
    memcpy(notes_body_buf, t, n);
    notes_body_buf[n] = 0;
    notes_dirty = 1;
    notes_update_status();
}

static void notes_title_click_cb(lv_event_t *e) {
    (void)e;
    focus_clear();
    notes_focus = 0;
    update_focus_for_input();
}

static void notes_body_click_cb(lv_event_t *e) {
    (void)e;
    focus_clear();
    notes_focus = 1;
    update_focus_for_input();
}

static void notes_search_click_cb(lv_event_t *e) {
    (void)e;
    focus_clear();
    notes_focus = 2;
    update_focus_for_input();
}

/* Rebuild the list after the textarea event (0.1.0-beta.23): rebuilding the
 * rows during VALUE_CHANGED made LVGL dot-truncate the fresh labels to "...". */
static void notes_filter_async(void *p) {
    (void)p;
    notes_filter_queued = 0;
    if (wm.active != WIN_NOTES || notes_prompt != NOTES_PROMPT_NONE) return;
    notes_render_list();
}

static void notes_search_changed_cb(lv_event_t *e) {
    (void)e;
    if (!notes_ta_search) return;
    const char *q = lv_textarea_get_text(notes_ta_search);
    if (!q) q = "";
    if (strcmp(notes_query, q) == 0) return;
    snprintf(notes_query, sizeof(notes_query), "%s", q);
    notes_focus = 2;
    if (!notes_filter_queued) {
        notes_filter_queued = 1;
        lv_async_call(notes_filter_async, NULL);
    }
    fprintf(stderr, "valeos: notes search q=\"%s\"\n", notes_query);
    fflush(stderr);
}

/* Ctrl+F in Notes focuses the title search, like Files (0.1.0-beta.23). */
static int notes_search_focus(void) {
    if (!notes_active() || notes_prompt != NOTES_PROMPT_NONE || !notes_ta_search) return 0;
    focus_clear();
    notes_focus = 2;
    update_focus_for_input();
    return kb_focus == notes_ta_search;
}

/* Original index of the first note that passes the title filter. */
static int notes_first_match(void) {
    for (int i = 0; i < notes_count; i++)
        if (!notes_query[0] || ui_files_matches(notes_entries[i].name, notes_query)) return i;
    return -1;
}

/* ---------- actions ---------- */

static int notes_save(void) {
    const char *dir = notes_dir();
    notes_mkdir_p(dir);
    char base[UI_NOTE_NAME_MAX];
    ui_note_name(notes_title_buf, base, sizeof(base));
    /* Free file name: never overwrite another note, add " 2", " 3", ... */
    char name[UI_NOTE_NAME_MAX];
    char path[512];
    snprintf(name, sizeof(name), "%s", base);
    for (int i = 2; i < 100; i++) {
        notes_path(name, path, sizeof(path));
        if ((notes_loaded[0] && strcmp(name, notes_loaded) == 0) || access(path, F_OK) != 0) break;
        char stem[UI_NOTE_NAME_MAX + 8];
        snprintf(stem, sizeof(stem), "%s %d", base, i);
        ui_note_name(stem, name, sizeof(name));
        notes_path(name, path, sizeof(path));
    }
    if (access(path, F_OK) == 0 && !(notes_loaded[0] && strcmp(name, notes_loaded) == 0)) {
        toast_show("Name schon vergeben", 0);
        return 0;
    }
    char tmp[560];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) {
        toast_show("Speichern fehlgeschlagen", 0);
        return 0;
    }
    size_t len = strlen(notes_body_buf);
    int bad = fwrite(notes_body_buf, 1, len, f) != len;
    if (fclose(f) != 0) bad = 1;
    if (!bad && rename(tmp, path) != 0) bad = 1;
    if (bad) {
        unlink(tmp);
        toast_show("Speichern fehlgeschlagen", 0);
        return 0;
    }
    if (notes_loaded[0] && strcmp(notes_loaded, name) != 0) {
        char old[512];
        notes_path(notes_loaded, old, sizeof(old));
        unlink(old);
    }
    snprintf(notes_loaded, sizeof(notes_loaded), "%s", name);
    if (strcmp(notes_title_buf, name) != 0) {
        snprintf(notes_title_buf, sizeof(notes_title_buf), "%s", name);
        /* VALUE_CHANGED compares with the buffer and ignores the update. */
        if (notes_ta_title) lv_textarea_set_text(notes_ta_title, notes_title_buf);
    }
    notes_dirty = 0;
    notes_prompt = NOTES_PROMPT_NONE;
    notes_scan();
    notes_current = -1;
    for (int i = 0; i < notes_count; i++)
        if (strcmp(notes_entries[i].name, notes_loaded) == 0) { notes_current = i; break; }
    fprintf(stderr, "valeos: notes save name=\"%s\" words=%d dirty=%d\n", notes_loaded,
            ui_note_words(notes_body_buf), notes_dirty);
    fflush(stderr);
    notes_render();
    toast_show("Notiz gespeichert", 1);
    return 1;
}

static void notes_new_now(void) {
    notes_loaded[0] = 0;
    notes_title_buf[0] = 0;
    notes_body_buf[0] = 0;
    notes_dirty = 0;
    notes_current = -1;
    notes_focus = 0;
    notes_prompt = NOTES_PROMPT_NONE;
    notes_pending = 0;
    notes_render();
    fprintf(stderr, "valeos: notes new\n");
    fflush(stderr);
}

static int notes_open_now(int idx) {
    if (idx < 0 || idx >= notes_count) return 0;
    char path[512];
    notes_path(notes_entries[idx].name, path, sizeof(path));
    FILE *f = fopen(path, "rb");
    if (!f) {
        toast_show("Notiz nicht lesbar", 0);
        return 0;
    }
    size_t n = fread(notes_body_buf, 1, sizeof(notes_body_buf) - 1, f);
    int more = fgetc(f) != EOF;
    fclose(f);
    notes_body_buf[n] = 0;
    snprintf(notes_title_buf, sizeof(notes_title_buf), "%s", notes_entries[idx].name);
    snprintf(notes_loaded, sizeof(notes_loaded), "%s", notes_entries[idx].name);
    notes_current = idx;
    notes_dirty = 0;
    notes_focus = 1;
    notes_prompt = NOTES_PROMPT_NONE;
    notes_pending = 0;
    notes_render();
    fprintf(stderr, "valeos: notes open name=\"%s\" bytes=%zu%s\n", notes_loaded, n,
            more ? " truncated" : "");
    fflush(stderr);
    return 1;
}

static void notes_do_pending(void) {
    int act = notes_pending;
    notes_pending = 0;
    notes_prompt = NOTES_PROMPT_NONE;
    if (act == NOTES_ACT_CLOSE) { close_window(WIN_NOTES); return; }
    if (act == NOTES_ACT_NEW) notes_new_now();
    else if (act >= NOTES_ACT_OPEN) notes_open_now(act - NOTES_ACT_OPEN);
}

static void notes_leave_or(int act) {
    if (notes_dirty) {
        notes_pending = act;
        notes_prompt = NOTES_PROMPT_LEAVE;
        notes_render();
        return;
    }
    notes_pending = act;
    notes_do_pending();
}

static void notes_new_request(void) {
    notes_leave_or(NOTES_ACT_NEW);
}

static void notes_open_request(int idx) {
    if (idx < 0 || idx >= notes_count) return;
    if (notes_loaded[0] && strcmp(notes_entries[idx].name, notes_loaded) == 0) {
        notes_focus = 1;
        update_focus_for_input();
        return;
    }
    notes_leave_or(NOTES_ACT_OPEN + idx);
}

static void notes_delete_request(void) {
    if (!notes_loaded[0]) {
        /* An unsaved new note is simply cleared. */
        notes_new_now();
        return;
    }
    notes_prompt = NOTES_PROMPT_DELETE;
    notes_render();
}

static void notes_delete_confirm(void) {
    if (!notes_loaded[0]) {
        notes_prompt = NOTES_PROMPT_NONE;
        notes_render();
        return;
    }
    char path[512], gone[UI_NOTE_NAME_MAX];
    snprintf(gone, sizeof(gone), "%s", notes_loaded);
    notes_path(notes_loaded, path, sizeof(path));
    if (unlink(path) != 0) {
        notes_prompt = NOTES_PROMPT_NONE;
        notes_render();
        toast_show("Löschen fehlgeschlagen", 0);
        return;
    }
    fprintf(stderr, "valeos: notes delete name=\"%s\"\n", gone);
    fflush(stderr);
    notes_prompt = NOTES_PROMPT_NONE;
    notes_loaded[0] = 0;
    notes_title_buf[0] = 0;
    notes_body_buf[0] = 0;
    notes_dirty = 0;
    notes_current = -1;
    notes_focus = 0;
    notes_scan();
    if (notes_count > 0) notes_open_now(0);
    else notes_render();
    toast_show("Notiz gelöscht", 1);
}

/* ---------- callbacks ---------- */

static void notes_new_cb(lv_event_t *e) { (void)e; notes_new_request(); }
static void notes_save_cb(lv_event_t *e) { (void)e; (void)notes_save(); }
static void notes_delete_cb(lv_event_t *e) { (void)e; notes_delete_request(); }

static void notes_row_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    notes_open_request(idx);
}

static void notes_prompt_save_cb(lv_event_t *e) {
    (void)e;
    notes_prompt = NOTES_PROMPT_NONE;
    if (notes_save()) notes_do_pending();
    else notes_render();
}

static void notes_prompt_discard_cb(lv_event_t *e) {
    (void)e;
    notes_prompt = NOTES_PROMPT_NONE;
    notes_dirty = 0;
    notes_do_pending();
}

static void notes_prompt_cancel_cb(lv_event_t *e) {
    (void)e;
    notes_prompt = NOTES_PROMPT_NONE;
    notes_pending = 0;
    notes_render();
}

static void notes_prompt_delete_cb(lv_event_t *e) { (void)e; notes_delete_confirm(); }

/* Keyboard hooks called from ui_shell.inc and ui_runtime.inc. */
static int notes_active(void) {
    return wm.active == WIN_NOTES && wm.w[WIN_NOTES].exists && !wm.w[WIN_NOTES].minimized;
}

static int notes_key_esc(void) {
    if (!notes_active() || notes_prompt == NOTES_PROMPT_NONE) return 0;
    notes_prompt = NOTES_PROMPT_NONE;
    notes_pending = 0;
    notes_render();
    return 1;
}

static int notes_shortcut(uint32_t code) {
    if (!notes_active() || notes_prompt != NOTES_PROMPT_NONE) return 0;
    if (code == KEY_S) { (void)notes_save(); return 1; }
    if (code == KEY_N) { notes_new_request(); return 1; }
    return 0;
}

/* Enter in the title jumps to the text; Enter in the text adds a new line. */
static int notes_key_enter(void) {
    if (!notes_active() || notes_prompt != NOTES_PROMPT_NONE) return 0;
    if (kb_focus == notes_ta_search) {
        int idx = notes_first_match();
        if (idx >= 0) notes_open_request(idx);
        return 1;
    }
    if (kb_focus == notes_ta_title && notes_ta_body) {
        notes_focus = 1;
        update_focus_for_input();
        lv_textarea_set_cursor_pos(notes_ta_body, LV_TEXTAREA_CURSOR_LAST);
        return 1;
    }
    if (kb_focus == notes_ta_body) {
        lv_textarea_set_cursor_pos(kb_focus, LV_TEXTAREA_CURSOR_LAST);
        lv_textarea_add_text(kb_focus, "\n");
        return 1;
    }
    return 0;
}

/* ---------- page ---------- */

static lv_obj_t *notes_make_ta(lv_obj_t *c, int x, int y, int w, int h, int one_line,
                               const char *ph, const char *txt, uint32_t max_len,
                               lv_event_cb_t change_cb, lv_event_cb_t click_cb) {
    lv_obj_t *ta = lv_textarea_create(c);
    lv_obj_set_pos(ta, x, y);
    lv_obj_set_size(ta, w, h);
    set_style(ta, C_BG, C_LINE, 1);
    lv_obj_set_style_pad_left(ta, 10, 0);
    lv_obj_set_style_pad_right(ta, 10, 0);
    lv_obj_set_style_pad_top(ta, one_line ? (h - 20) / 2 : 8, 0);
    lv_obj_set_style_text_color(ta, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(ta, &valeos_font_16, 0);
    lv_obj_set_style_border_color(ta, lv_color_hex(C_AMBER), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(ta, 2, LV_STATE_FOCUSED);
    lv_textarea_set_one_line(ta, one_line);
    lv_textarea_set_max_length(ta, max_len);
    if (ph) {
        lv_textarea_set_placeholder_text(ta, ph);
        lv_obj_set_style_text_color(ta, lv_color_hex(C_MUTED), LV_PART_TEXTAREA_PLACEHOLDER);
    }
    if (txt && txt[0]) lv_textarea_set_text(ta, txt);
    if (click_cb) lv_obj_add_event_cb(ta, click_cb, LV_EVENT_CLICKED, NULL);
    if (change_cb) lv_obj_add_event_cb(ta, change_cb, LV_EVENT_VALUE_CHANGED, NULL);
    return ta;
}

static void notes_render_list(void) {
    if (!notes_list_box) return;
    lv_obj_clean(notes_list_box);
    int w = lv_obj_get_width(notes_list_box);
    if (w < 40) w = 180;
    if (notes_count == 0) {
        make_label(notes_list_box, "Noch keine Notizen", 12, 12, w - 24, 0, C_MUTED, &valeos_font_14);
        return;
    }
    int shown = 0;
    for (int i = 0; i < notes_count; i++) {
        if (notes_query[0] && !ui_files_matches(notes_entries[i].name, notes_query)) continue;
        int sel = notes_loaded[0] && strcmp(notes_entries[i].name, notes_loaded) == 0;
        lv_obj_t *b = lv_btn_create(notes_list_box);
        lv_obj_set_pos(b, 8, 8 + shown * 38);
        lv_obj_set_size(b, w - 16, 32);
        if (sel) {
            set_style(b, C_HOVER, C_AMBER, 1);
            lv_obj_set_style_border_color(b, lv_color_hex(C_AMBER), LV_STATE_HOVERED);
            lv_obj_set_style_bg_color(b, lv_color_hex(PAL_TASK_HOVER), LV_STATE_HOVERED);
        } else {
            style_button(b, C_BG, C_LINE, C_HOVER);
        }
        lv_obj_t *l = make_label(b, notes_entries[i].name, 10, 8, w - 44, 0,
                                 sel ? C_AMBER : C_TEXT, &valeos_font_14);
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_height(l, 18);
        lv_obj_add_event_cb(b, notes_row_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        shown++;
    }
    if (shown == 0)
        make_label(notes_list_box, "Keine Treffer", 12, 12, w - 24, 0, C_MUTED, &valeos_font_14);
    lv_obj_update_layout(notes_list_box);
}

static lv_obj_t *notes_label_obj(lv_obj_t *btn) {
    uint32_t n = lv_obj_get_child_cnt(btn);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(btn, i);
        if (lv_obj_check_type(c, &lv_label_class)) return c;
    }
    return NULL;
}

static void notes_prompt_build(lv_obj_t *c) {
    int bw = CW - 48 < 480 ? CW - 48 : 480;
    if (bw < 280) bw = 280;
    int bh = notes_prompt == NOTES_PROMPT_LEAVE ? 188 : 168;
    lv_obj_t *ov = lv_obj_create(c);
    lv_obj_set_pos(ov, 0, 0);
    lv_obj_set_size(ov, CW, CH);
    set_style(ov, C_DARK, C_DARK, 0);
    lv_obj_set_style_bg_opa(ov, LV_OPA_60, 0);
    lv_obj_clear_flag(ov, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ov, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *box = lv_obj_create(ov);
    lv_obj_set_size(box, bw, bh);
    lv_obj_center(box);
    set_style(box, C_PANEL, C_AMBER, 2);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    char title[96], hint[160];
    if (notes_prompt == NOTES_PROMPT_DELETE) {
        make_label(box, "Notiz löschen?", 20, 16, bw - 40, 0, C_TEXT, &valeos_font_20);
        snprintf(hint, sizeof(hint), "\"%s.txt\" wird von der Platte entfernt.", notes_loaded);
        make_label(box, hint, 20, 50, bw - 40, 0, C_MUTED, &valeos_font_14);
        int by = bh - 54;
        lv_obj_t *del = make_btn(box, "Löschen", 20, by, 120, 38, 0, notes_prompt_delete_cb, NULL);
        lv_obj_t *dl = notes_label_obj(del);
        if (dl) lv_obj_set_style_text_color(dl, lv_color_hex(C_RED), 0);
        lv_obj_t *cancel = make_btn(box, "Abbrechen", bw - 20 - 136, by, 136, 38, 1,
                                    notes_prompt_cancel_cb, NULL);
        focus_set(cancel);
    } else {
        make_label(box, "Änderungen speichern?", 20, 16, bw - 40, 0, C_TEXT, &valeos_font_20);
        snprintf(title, sizeof(title), "%s", notes_title_buf[0] ? notes_title_buf : "Neue Notiz");
        snprintf(hint, sizeof(hint), "\"%s\" ist noch nicht gespeichert.", title);
        make_label(box, hint, 20, 50, bw - 40, 0, C_MUTED, &valeos_font_14);
        int by = bh - 54;
        int x = bw - 20 - 136;
        lv_obj_t *cancel = make_btn(box, "Abbrechen", x, by, 136, 38, 0, notes_prompt_cancel_cb, NULL);
        x -= 116 + 10;
        make_btn(box, "Verwerfen", x, by, 116, 38, 0, notes_prompt_discard_cb, NULL);
        x -= 128 + 10;
        make_btn(box, "Speichern", x, by, 128, 38, 1, notes_prompt_save_cb, NULL);
        focus_set(cancel);
    }
}

static void notes_page(lv_obj_t *c) {
    notes_drop_widgets();
    notes_mkdir_p(notes_dir());
    notes_scan();
    notes_current = -1;
    for (int i = 0; i < notes_count; i++)
        if (notes_loaded[0] && strcmp(notes_entries[i].name, notes_loaded) == 0) {
            notes_current = i;
            break;
        }
    int list_w = CW >= 720 ? NOTES_LIST_MAX_W : (CW >= 560 ? 190 : 150);
    if (list_w > CW - 220) list_w = CW - 220;
    if (list_w < 110) list_w = 110;
    int bar_y = CH - 36;

    notes_btn_new = make_btn(c, "Neu", 16, 10, 76, 34, 0, notes_new_cb, NULL);
    notes_btn_save = make_btn(c, "Speichern", 100, 10, 112, 34, 1, notes_save_cb, NULL);
    notes_btn_delete = make_btn(c, "Löschen", 220, 10, 96, 34, 0, notes_delete_cb, NULL);
    lv_obj_t *del_lbl = notes_label_obj(notes_btn_delete);
    if (del_lbl) lv_obj_set_style_text_color(del_lbl, lv_color_hex(C_RED), 0);
    lv_obj_t *hline = lv_obj_create(c);
    lv_obj_set_pos(hline, 0, 52);
    lv_obj_set_size(hline, CW, 1);
    set_style(hline, C_LINE, C_LINE, 0);
    lv_obj_clear_flag(hline, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(hline, LV_OBJ_FLAG_SCROLLABLE);

    /* Left: title search above the note list (0.1.0-beta.23); a thin line
     * separates the column from the editor. */
    notes_ta_search = notes_make_ta(c, 8, 58, list_w - 16, 30, 1, "Notizen suchen",
                                    notes_query, sizeof(notes_query) - 1,
                                    notes_search_changed_cb, notes_search_click_cb);
    notes_list_box = lv_obj_create(c);
    lv_obj_set_pos(notes_list_box, 0, 94);
    int list_h = bar_y - 94;
    if (list_h < 24) list_h = 24;
    lv_obj_set_size(notes_list_box, list_w, list_h);
    set_style(notes_list_box, C_PANEL, C_PANEL, 0);
    lv_obj_set_style_pad_all(notes_list_box, 0, 0);
    lv_obj_set_scroll_dir(notes_list_box, LV_DIR_VER);
    lv_obj_t *vline = lv_obj_create(c);
    lv_obj_set_pos(vline, list_w, 53);
    lv_obj_set_size(vline, 1, bar_y - 53);
    set_style(vline, C_LINE, C_LINE, 0);
    lv_obj_clear_flag(vline, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(vline, LV_OBJ_FLAG_SCROLLABLE);

    /* Right: title and text. */
    int ex = list_w + 12;
    int ew = CW - ex - 12;
    if (ew < 100) ew = 100;
    notes_ta_title = notes_make_ta(c, ex, 64, ew, 34, 1, "Titel", notes_title_buf,
                                   UI_NOTE_NAME_MAX - 1, notes_title_changed_cb, notes_title_click_cb);
    int body_y = 106;
    int body_h = bar_y - body_y - 8;
    if (body_h < 40) body_h = 40;
    notes_ta_body = notes_make_ta(c, ex, body_y, ew, body_h, 0, "Hier schreiben ...", notes_body_buf,
                                  32768, notes_body_changed_cb, notes_body_click_cb);

    /* Bottom: status bar with word and character count. */
    lv_obj_t *bar = lv_obj_create(c);
    lv_obj_set_pos(bar, 0, bar_y);
    lv_obj_set_size(bar, CW, 36);
    set_style(bar, C_PANEL, C_LINE, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *bline = lv_obj_create(c);
    lv_obj_set_pos(bline, 0, bar_y);
    lv_obj_set_size(bline, CW, 1);
    set_style(bline, C_LINE, C_LINE, 0);
    lv_obj_clear_flag(bline, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bline, LV_OBJ_FLAG_SCROLLABLE);
    notes_status_lbl = make_label(bar, "", 16, 9, CW - 32, 0, C_MUTED, &valeos_font_14);

    notes_render_list();
    notes_update_status();
    if (notes_prompt != NOTES_PROMPT_NONE) notes_prompt_build(c);
}
