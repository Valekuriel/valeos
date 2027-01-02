/* ---------- files app: actions, dialogs, viewer, context menu ----------
 * Included from ui_files.inc. Every filesystem change goes through the write
 * guard (ui_files_writable) and reports its result as a notification. */
#define FL_TEXT_VIEW_MAX FL_VIEW_MAX

static void files_free_image(void) {
    /* The widget tree may already be gone (window close, redraw): only touch
     * an image object that LVGL still knows. */
    if (fl_img_obj) {
        if (lv_obj_is_valid(fl_img_obj)) lv_obj_del(fl_img_obj);
        fl_img_obj = NULL;
    }
    free(fl_img_buf);
    fl_img_buf = NULL;
    ui_image_free(&fl_img);
    fl_img_valid = 0;
    ui_image_free(&fl_img_src);
    fl_img_src_valid = 0;
    fl_img_zoom = 100;
    fl_img_rot = 0;
    fl_view_idx = -1;
    fl_text_box = NULL;
    fl_edit = 0;
    fl_edit_ta = NULL;
    free(fl_text);
    fl_text = NULL;
    fl_text_trunc = 0;
    fl_text_bytes = 0;
}

static const char *fl_errtext(int e) {
    switch (e) {
        case EACCES:
        case EPERM: return "Keine Berechtigung.";
        case ENOENT: return "Datei oder Ordner ist nicht mehr da.";
        case EEXIST: return "Ein Eintrag mit diesem Namen existiert schon.";
        case EROFS: return "Der Ordner ist schreibgeschützt (Systemordner).";
        case ENOSPC: return "Kein Speicherplatz mehr frei.";
        case ENOTEMPTY: return "Der Ordner ist nicht leer.";
        case EXDEV: return "Verschieben über Laufwerksgrenzen geht nicht.";
        case ENAMETOOLONG: return "Der Name ist zu lang.";
        default: return "Der Zugriff ist fehlgeschlagen.";
    }
}

/* Refuse any write action in a read-only or system folder. */
static int fl_write_guard(void) {
    if (ui_files_writable(fl_path)) return 1;
    fl_say("Geschützter Ordner",
           "Dieser Ordner ist schreibgeschützt (Systemordner). Bitte in Startordner, Dokumente, Bilder, Downloads oder auf einem Laufwerk arbeiten.", 2);
    return 0;
}

static int fl_ext_is(const char *name, const char *ext) {
    size_t n = strlen(name), m = strlen(ext);
    if (n < m) return 0;
    for (size_t i = 0; i < m; i++)
        if (tolower((unsigned char)name[n - m + i]) != tolower((unsigned char)ext[i])) return 0;
    return 1;
}

static int fl_sel_first(void) {
    for (int i = 0; i < fl_count && i < fl_sel.n; i++)
        if (ui_sel_has(&fl_sel, i)) return i;
    return -1;
}

/* ---------- small filesystem helpers ---------- */
static int fl_read_all(const char *path, unsigned char **out, size_t *out_len, size_t cap) {
    *out = NULL;
    *out_len = 0;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    size_t size = 0, alloc = 65536;
    unsigned char *buf = malloc(alloc);
    if (!buf) { close(fd); errno = ENOMEM; return -1; }
    for (;;) {
        if (size == alloc) {
            if (alloc >= cap) break;
            alloc *= 2;
            if (alloc > cap) alloc = cap;
            unsigned char *nb = realloc(buf, alloc);
            if (!nb) { free(buf); close(fd); errno = ENOMEM; return -1; }
            buf = nb;
        }
        ssize_t n = read(fd, buf + size, alloc - size);
        if (n < 0) {
            if (errno == EINTR) continue;
            free(buf);
            close(fd);
            return -1;
        }
        if (n == 0) break;
        size += (size_t)n;
    }
    close(fd);
    *out = buf;
    *out_len = size;
    return 0;
}

/* Set by fl_copy_file when Esc aborts a running copy (0.1.0-beta.10). */
static int fl_op_canceled;
static int ui_cancel_poll(void);

/* Progress of a multi-entry operation in the action bar (0.1.0-beta.14):
 * amber "Kopiere 12/80: name" text while the loop runs, one redraw per entry.
 * Does nothing without a valid status label (dialog, viewer). */
static void fl_progress(int done, int total, const char *verb, const char *name) {
    if (total < 2 || !fl_status_lbl || !lv_obj_is_valid(fl_status_lbl)) return;
    char st[240];
    if (ui_op_progress_text(verb, done, total, name, st, sizeof(st)) <= 0) return;
    lv_label_set_text(fl_status_lbl, st);
    lv_obj_set_style_text_color(fl_status_lbl, lv_color_hex(C_AMBER), 0);
    lv_refr_now(NULL);
#ifdef VALEOS_BENCH
    bench_progress_hook(done, total);
#endif
}

static int fl_copy_file(const char *src, const char *dst) {
    int in = open(src, O_RDONLY);
    if (in < 0) return -1;
    int outfd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (outfd < 0) { int e = errno; close(in); errno = e; return -1; }
    char buf[8192];
    int rc = 0;
    for (;;) {
        if (ui_cancel_poll()) { fl_op_canceled = 1; errno = EINTR; rc = -1; break; }
        ssize_t n = read(in, buf, sizeof(buf));
        if (n < 0) { if (errno == EINTR) continue; rc = -1; break; }
        if (n == 0) break;
        ssize_t off = 0;
        while (off < n) {
            ssize_t w = write(outfd, buf + off, (size_t)(n - off));
            if (w < 0) { if (errno == EINTR) continue; rc = -1; break; }
            off += w;
        }
        if (rc != 0) break;
    }
    int e = errno;
    close(in);
    if (close(outfd) != 0 && rc == 0) { rc = -1; e = errno; }
    if (rc != 0) { errno = e; unlink(dst); }
    return rc;
}

static int fl_copy_tree(const char *src, const char *dst, int depth) {
    struct stat st;
    if (lstat(src, &st) != 0) return -1;
    if (S_ISDIR(st.st_mode)) {
        if (depth > 16) { errno = ELOOP; return -1; }
        if (mkdir(dst, st.st_mode & 0777) != 0) return -1;
        DIR *d = opendir(src);
        if (!d) return -1;
        struct dirent *de;
        int rc = 0;
        while (rc == 0 && (de = readdir(d)) != NULL) {
            if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
            char s2[700], d2[700];
            if (snprintf(s2, sizeof(s2), "%s/%s", src, de->d_name) >= (int)sizeof(s2) ||
                snprintf(d2, sizeof(d2), "%s/%s", dst, de->d_name) >= (int)sizeof(d2)) {
                errno = ENAMETOOLONG;
                rc = -1;
                break;
            }
            rc = fl_copy_tree(s2, d2, depth + 1);
        }
        closedir(d);
        return rc;
    }
    return fl_copy_file(src, dst);
}

static int fl_remove_tree(const char *path, int depth) {
    struct stat st;
    if (lstat(path, &st) != 0) return -1;
    if (S_ISDIR(st.st_mode)) {
        if (depth > 16) { errno = ELOOP; return -1; }
        DIR *d = opendir(path);
        if (!d) return -1;
        struct dirent *de;
        int rc = 0;
        while (rc == 0 && (de = readdir(d)) != NULL) {
            if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
            char sub[700];
            if (snprintf(sub, sizeof(sub), "%s/%s", path, de->d_name) >= (int)sizeof(sub)) {
                errno = ENAMETOOLONG;
                rc = -1;
                break;
            }
            rc = fl_remove_tree(sub, depth + 1);
        }
        int e = errno;
        closedir(d);
        if (rc != 0) { errno = e; return -1; }
        return rmdir(path);
    }
    return unlink(path);
}

/* Used space of a file or folder in bytes (0.1.0-beta.8): files count with
 * their size, folders are summed up recursively. Errors count as 0. */
static long long fl_path_bytes(const char *path, int depth) {
    struct stat st;
    if (lstat(path, &st) != 0) return 0;
    if (!S_ISDIR(st.st_mode)) return S_ISREG(st.st_mode) ? (long long)st.st_size : 0;
    if (depth > 16) return 0;
    DIR *d = opendir(path);
    if (!d) return 0;
    long long sum = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
        char sub[700];
        if (snprintf(sub, sizeof(sub), "%s/%s", path, de->d_name) >= (int)sizeof(sub)) continue;
        sum += fl_path_bytes(sub, depth + 1);
    }
    closedir(d);
    return sum;
}

static const char *fl_trash_meta_path(void);

/* Drop index records whose entry is gone from the trash (0.1.0-beta.14).
 * One pass over the index file instead of one rewrite per deleted entry. */
static void fl_trash_meta_prune(void) {
    const char *mp = fl_trash_meta_path();
    FILE *f = fopen(mp, "r");
    if (!f) return;
    char tmp[260];
    snprintf(tmp, sizeof(tmp), "%s.tmp", mp);
    FILE *o = fopen(tmp, "w");
    if (!o) { fclose(f); return; }
    char line[1400];
    while (fgets(line, sizeof(line), f)) {
        char nm[UI_FILE_NAME], og[FL_TRASH_ORIG];
        long w = 0;
        if (ui_trash_meta_split(line, nm, sizeof(nm), og, sizeof(og), &w) != 0) continue;
        char p[700];
        struct stat st;
        if (ui_path_join(files_trash(), nm, p, sizeof(p)) == 0 && lstat(p, &st) == 0) fputs(line, o);
    }
    fclose(f);
    int ok = fclose(o) == 0;
    if (ok) rename(tmp, mp);
    else unlink(tmp);
}

/* Names currently in the trash, up to max, for picking a free trash name. */
static int fl_trash_list(const char *taken[], char buf[][UI_FILE_NAME], int max) {
    int nt = 0;
    if (max < 1) return 0;
    DIR *d = opendir(files_trash());
    if (!d) return 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && nt < max) {
        if (de->d_name[0] == '.') continue;
        fl_copy(buf[nt], UI_FILE_NAME, de->d_name);
        taken[nt] = buf[nt];
        nt++;
    }
    closedir(d);
    return nt;
}

/* Free trash name for a deleted entry (0.1.0-beta.14). The name list is
 * capped, so every candidate is also checked with lstat: a full trash must
 * never make a delete overwrite an older entry. Returns 0, or -1 when no
 * free name is found. */
#define FL_TRASH_TAKEN 128
static int fl_trash_free_name(const char *name, char *out, size_t out_n) {
    static char tbuf[FL_TRASH_TAKEN][UI_FILE_NAME];
    const char *taken[FL_TRASH_TAKEN];
    int nt = fl_trash_list(taken, tbuf, FL_TRASH_TAKEN);
    for (int attempt = 0; attempt < FL_TRASH_TAKEN && nt < FL_TRASH_TAKEN; attempt++) {
        char cand[UI_FILE_NAME];
        ui_trash_name(name, taken, nt, cand, sizeof(cand));
        char dst[700];
        if (ui_path_join(files_trash(), cand, dst, sizeof(dst)) != 0) return -1;
        struct stat st;
        if (lstat(dst, &st) != 0) {
            fl_copy(out, out_n, cand);
            return 0;
        }
        fl_copy(tbuf[nt], sizeof(tbuf[nt]), cand);
        taken[nt] = tbuf[nt];
        nt++;
    }
    return -1;
}

/* ---------- trash metadata (0.1.0-beta.7) ----------
 * The trash folder keeps the deleted entries under their trash name. A hidden
 * index file (one "name<TAB>original<TAB>time" line per entry) remembers
 * where an entry came from and when it was deleted, so the trash view can show
 * the original place and the deletion time. Entries without a record (for
 * example from an older version) still show up with "-" in those columns. */
static const char *fl_trash_meta_path(void) {
    static char p[240];
    snprintf(p, sizeof(p), "%s/.valeos-trash.tsv", files_trash());
    return p;
}

static int fl_trash_meta_lookup(const char *name, char *orig, size_t on, long *when) {
    if (orig && on) orig[0] = 0;
    if (when) *when = 0;
    if (!name || !name[0]) return 0;
    FILE *f = fopen(fl_trash_meta_path(), "r");
    if (!f) return 0;
    char line[1400];
    int found = 0;
    while (fgets(line, sizeof(line), f)) {
        char nm[UI_FILE_NAME], og[FL_TRASH_ORIG];
        long w = 0;
        if (ui_trash_meta_split(line, nm, sizeof(nm), og, sizeof(og), &w) != 0) continue;
        if (strcmp(nm, name) != 0) continue;
        if (orig && on) snprintf(orig, on, "%s", og);
        if (when) *when = w;
        found = 1;
    }
    fclose(f);
    return found;
}

static void fl_trash_meta_fill(int n) {
    for (int i = 0; i < FL_TRASH_META_MAX; i++) {
        fl_trash_orig[i][0] = 0;
        fl_trash_when[i][0] = 0;
    }
    for (int i = 0; i < n && i < FL_TRASH_META_MAX; i++) {
        char orig[FL_TRASH_ORIG];
        long when = 0;
        if (fl_trash_meta_lookup(fl_entries[i].name, orig, sizeof(orig), &when)) {
            if (orig[0]) snprintf(fl_trash_orig[i], FL_TRASH_ORIG, "%s", orig);
            if (when > 0) ui_files_time(when, fl_trash_when[i], FL_TRASH_WHEN);
        }
    }
    if (n > 0) {
        fprintf(stderr, "valeos: files trash row=0 name=\"%s\" orig=\"%s\" when=\"%s\"\n", fl_entries[0].name,
                fl_trash_orig[0][0] ? fl_trash_orig[0] : "-", fl_trash_when[0][0] ? fl_trash_when[0] : "-");
        fflush(stderr);
    }
    /* Trash size (0.1.0-beta.8): number of entries and used space. */
    long long total = 0;
    for (int i = 0; i < n; i++) {
        char p[700];
        if (ui_path_join(files_trash(), fl_entries[i].name, p, sizeof(p)) == 0)
            total += fl_path_bytes(p, 0);
    }
    fl_trash_bytes = total;
    fprintf(stderr, "valeos: files trash size n=%d bytes=%lld\n", n, total);
    fflush(stderr);
}

static void fl_trash_meta_add(const char *name, const char *orig) {
    if (!name || !name[0]) return;
    char line[1400];
    if (ui_trash_meta_format(name, orig ? orig : "", (long)time(NULL), line, sizeof(line)) != 0) return;
    FILE *f = fopen(fl_trash_meta_path(), "a");
    if (!f) return;
    fprintf(f, "%s\n", line);
    fclose(f);
}

static void fl_trash_meta_remove(const char *name) {
    if (!name || !name[0]) return;
    const char *mp = fl_trash_meta_path();
    FILE *f = fopen(mp, "r");
    if (!f) return;
    char tmp[260];
    snprintf(tmp, sizeof(tmp), "%s.tmp", mp);
    FILE *o = fopen(tmp, "w");
    if (!o) { fclose(f); return; }
    char line[1400];
    int left = 0;
    while (fgets(line, sizeof(line), f)) {
        char nm[UI_FILE_NAME];
        if (ui_trash_meta_split(line, nm, sizeof(nm), NULL, 0, NULL) != 0) continue;
        if (strcmp(nm, name) == 0) continue;
        fputs(line, o);
        left++;
    }
    fclose(f);
    if (fclose(o) != 0) { unlink(tmp); return; }
    /* Last record gone: remove the index too, not just the temp file
     * (0.1.0-beta.14 fix: stale records stayed on disk). */
    if (left == 0) { unlink(tmp); unlink(mp); }
    else rename(tmp, mp);
}

/* ---------- viewer ---------- */
static const int fl_zoom_steps[8] = { 25, 50, 75, 100, 150, 200, 300, 400 };

/* Render the zoomed and rotated source image for the viewer (0.1.0-beta.8).
 * The result fits into the viewer box so large zooms never leave the screen. */
static void fl_image_build(void) {
    ui_image_free(&fl_img);
    fl_img_valid = 0;
    if (fl_img_src_valid && ui_image_render(&fl_img_src, fl_img_rot, fl_img_zoom, CW - 40, CH - 110, &fl_img) == 0)
        fl_img_valid = 1;
    fprintf(stderr, "valeos: files image zoom=%d rot=%d w=%d h=%d\n", fl_img_zoom, fl_img_rot, fl_img.w, fl_img.h);
    fflush(stderr);
}

static int fl_image_ext(const char *name) {
    return fl_ext_is(name, ".ppm") || fl_ext_is(name, ".bmp") || fl_ext_is(name, ".png");
}

static void fl_zoom_step(int dir) {
    if (fl_view != 2 || !fl_img_src_valid) return;
    int idx = 3;
    for (int i = 0; i < 8; i++) {
        if (fl_zoom_steps[i] == fl_img_zoom) idx = i;
    }
    idx += dir;
    if (idx < 0) idx = 0;
    if (idx > 7) idx = 7;
    if (fl_zoom_steps[idx] == fl_img_zoom) return;
    fl_img_zoom = fl_zoom_steps[idx];
    fl_image_build();
    fl_redraw();
}

static void fl_rotate(void) {
    if (fl_view != 2 || !fl_img_src_valid) return;
    fl_img_rot = (fl_img_rot + 90) % 360;
    fl_image_build();
    fl_redraw();
}

/* Open the next image file in the current folder, wrapping around at the end
 * of the list. Folders and other files are skipped. */
static void fl_next_image(void) {
    if (fl_view != 2 || fl_count < 1) return;
    int start = fl_view_idx >= 0 && fl_view_idx < fl_count ? fl_view_idx : 0;
    for (int k = 1; k <= fl_count; k++) {
        int i = (start + k) % fl_count;
        if (fl_entries[i].is_dir || !fl_image_ext(fl_entries[i].name)) continue;
        files_open_row(i);
        return;
    }
}

static void fl_zoom_in_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_zoom_step(1); }
static void fl_zoom_out_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_zoom_step(-1); }
static void fl_rot_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_rotate(); }
static void fl_next_img_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_next_image(); }

static void files_open_row(int idx) {
    if (idx < 0 || idx >= fl_count) return;
    char path[700];
    /* Search with subfolders stores relative paths ("Projekte/Rezept.txt"). */
    if (ui_path_join_rel(fl_path, fl_entries[idx].name, path, sizeof(path)) != 0) return;
    struct stat st;
    if (stat(path, &st) != 0) {
        fl_say("Datei weg", "Die Datei oder der Ordner ist nicht mehr da.", 2);
        files_reload();
        return;
    }
    fl_click_row = -1;
    if (S_ISDIR(st.st_mode)) {
        fprintf(stderr, "valeos: files open dir=\"%s\"\n", fl_entries[idx].name);
        fflush(stderr);
        files_go(path, 1);
        return;
    }
    fl_view = 3;
    fl_kb_which = 0;
    fl_view_name[0] = 0;
    fl_view_msg[0] = 0;
    files_free_image();
    fl_copy(fl_view_name, sizeof(fl_view_name), fl_entries[idx].name);
    if ((unsigned long long)st.st_size > FL_FILE_READ_MAX) {
        char sz[32];
        ui_files_size((long long)st.st_size, sz, sizeof(sz));
        snprintf(fl_view_msg, sizeof(fl_view_msg), "Die Datei ist zu groß für die Vorschau (%s).", sz);
        fl_redraw();
        return;
    }
    unsigned char *buf = NULL;
    size_t len = 0;
    if (fl_read_all(path, &buf, &len, FL_FILE_READ_MAX) != 0) {
        int e = errno;
        snprintf(fl_view_msg, sizeof(fl_view_msg), "Die Datei konnte nicht gelesen werden: %s", fl_errtext(e));
        fl_say("Datei nicht lesbar", fl_view_msg, 2);
        fl_redraw();
        return;
    }
    if (fl_image_ext(fl_view_name)) {
        /* Image extensions win over the text heuristic: pixel data can look
         * like printable bytes and must not open in the text viewer. */
        UiImage img;
        memset(&img, 0, sizeof(img));
        if (ui_image_decode(buf, len, &img) == 0) {
            /* The viewer keeps the decoded source and renders zoom and rotation
             * from it (0.1.0-beta.8). */
            fl_img_src = img;
            fl_img_src_valid = 1;
            memset(&img, 0, sizeof(img));
            fl_img_zoom = 100;
            fl_img_rot = 0;
            fl_view = 2;
            fl_view_idx = idx;
            fl_image_build();
            if (!fl_img_valid) snprintf(fl_view_msg, sizeof(fl_view_msg), "Das Bild konnte nicht dargestellt werden.");
        } else {
            snprintf(fl_view_msg, sizeof(fl_view_msg),
                     "Das Bild konnte nicht gelesen werden. Unterstützt werden PPM, BMP und PNG.");
        }
        ui_image_free(&img);
    } else if (ui_files_is_text(buf, len)) {
        size_t cap = FL_TEXT_VIEW_MAX + 1;
        fl_text = malloc(cap);
        if (fl_text) {
            ui_text_clip((const char *)buf, len, fl_text, cap, FL_TEXT_VIEW_MAX, &fl_text_trunc);
            fl_text_bytes = len;
            fl_view = 1;
            fprintf(stderr, "valeos: files text name=\"%s\" bytes=%zu trunc=%d\n", fl_view_name, fl_text_bytes, fl_text_trunc);
            fflush(stderr);
        }
    } else {
        snprintf(fl_view_msg, sizeof(fl_view_msg), "Dieser Dateityp kann nicht angezeigt werden: %s", fl_view_name);
    }
    free(buf);
    if (fl_view == 3 && fl_view_msg[0]) fl_say("Vorschau nicht möglich", fl_view_msg, 0);
    else fl_status[0] = 0;
    if (fl_view == 2)
        fprintf(stderr, "valeos: files open name=\"%s\" view=2 zoom=%d rot=%d\n", fl_view_name, fl_img_zoom, fl_img_rot);
    else
        fprintf(stderr, "valeos: files open name=\"%s\" view=%d\n", fl_view_name, fl_view);
    fflush(stderr);
    fl_redraw();
}

/* ---------- text editor in the viewer (0.1.0-beta.21) ----------
 * "Bearbeiten" turns the read-only text viewer into a plain editor for files
 * in writable folders. "Speichern" (or Ctrl+S) writes a temp file and renames
 * it over the original, so a failed write never truncates the old file.
 * "Abbrechen" and Esc leave without saving. */
static void fl_edit_focus_cb(lv_event_t *e) {
    fl_event_use(e);
    if (fl_edit_ta) {
        kb_focus = fl_edit_ta;
        fl_kb_which = 0;
    }
}

static void fl_edit_open_cb(lv_event_t *e) {
    fl_event_use(e);
    context_close();
    if (fl_view != 1 || !fl_text) return;
    if (fl_text_trunc) {
        fl_say("Zu groß zum Bearbeiten", "Die Datei ist größer als die Vorschau und wird nur gelesen angezeigt.", 0);
        fl_redraw();
        return;
    }
    if (!fl_write_guard()) { fl_redraw(); return; }
    fl_edit = 1;
    fprintf(stderr, "valeos: files edit start name=\"%s\"\n", fl_view_name);
    fflush(stderr);
    fl_redraw();
}

static void fl_edit_cancel_cb(lv_event_t *e) {
    fl_event_use(e);
    fl_edit_cancel();
}

static void fl_edit_save_cb(lv_event_t *e) {
    fl_event_use(e);
    (void)e;
    if (!files_edit_save_key()) return;
    /* files_edit_save_key resolves the active Files window itself. */
}

static void fl_edit_cancel(void) {
    if (!fl_edit) return;
    fl_edit = 0;
    fl_edit_ta = NULL;
    kb_focus = NULL;
    fl_kb_which = 0;
    fprintf(stderr, "valeos: files edit cancel name=\"%s\"\n", fl_view_name);
    fflush(stderr);
    fl_redraw();
}

static int files_edit_save_key(void) {
    int id = files_active_window();
    if (id < 0) return 0;
    fl_use_ctx(files_ctx_of_window(id));
    if (fl_view != 1 || !fl_edit || !fl_edit_ta) return 0;
    const char *txt = lv_textarea_get_text(fl_edit_ta);
    if (!txt) txt = "";
    char path[700];
    if (ui_path_join_rel(fl_path, fl_view_name, path, sizeof(path)) != 0) {
        fl_say("Speichern fehlgeschlagen", "Der Pfad ist ungültig.", 2);
        fl_redraw();
        return 1;
    }
    char tmp[720];
    snprintf(tmp, sizeof(tmp), "%s.valeos-tmp", path);
    size_t len = strlen(txt);
    FILE *f = fopen(tmp, "wb");
    int bad = !f;
    if (f) {
        bad = fwrite(txt, 1, len, f) != len;
        if (fclose(f) != 0) bad = 1;
    }
    if (!bad && rename(tmp, path) != 0) bad = 1;
    if (bad) {
        int err = errno;
        unlink(tmp);
        char body[260];
        snprintf(body, sizeof(body), "\"%s\" konnte nicht gespeichert werden: %s", fl_view_name, fl_errtext(err));
        fl_say("Speichern fehlgeschlagen", body, 2);
        fprintf(stderr, "valeos: files edit save name=\"%s\" ok=0 err=%d\n", fl_view_name, err);
        fflush(stderr);
        fl_redraw();
        return 1;
    }
    free(fl_text);
    fl_text = NULL;
    size_t cap = FL_TEXT_VIEW_MAX + 1;
    fl_text = malloc(cap);
    if (fl_text) ui_text_clip(txt, len, fl_text, cap, FL_TEXT_VIEW_MAX, &fl_text_trunc);
    fl_text_bytes = len;
    fl_edit = 0;
    fl_edit_ta = NULL;
    kb_focus = NULL;
    fl_kb_which = 0;
    char body[260];
    snprintf(body, sizeof(body), "\"%s\" wurde gespeichert.", fl_view_name);
    fl_say("Gespeichert", body, 1);
    fprintf(stderr, "valeos: files edit save name=\"%s\" ok=1 bytes=%zu\n", fl_view_name, len);
    fflush(stderr);
    fl_redraw();
    return 1;
}

static void files_view_page(lv_obj_t *c) {
    fl_text_box = NULL;
    fl_edit_ta = NULL;
    int edit = fl_view == 1 && fl_edit;
    if (edit) {
        make_btn(c, "Speichern", 8, 8, 120, 38, 1, fl_edit_save_cb, NULL);
        make_btn(c, "Abbrechen", 138, 8, 116, 38, 0, fl_edit_cancel_cb, NULL);
    } else {
        make_btn(c, "Zurück", 8, 8, 96, 38, 0, fl_view_back_cb, NULL);
    }
    char head[240];
    int tools = fl_view == 2 && fl_img_valid;
    int can_edit = fl_view == 1 && fl_text && !fl_edit && !fl_text_trunc && ui_files_writable(fl_path);
    if (tools) {
        /* Image tools (0.1.0-beta.8): zoom, rotate and open the next image. */
        make_btn(c, "Vergrößern", 112, 8, 116, 38, 0, fl_zoom_in_cb, NULL);
        make_btn(c, "Verkleinern", 234, 8, 118, 38, 0, fl_zoom_out_cb, NULL);
        make_btn(c, "Drehen", 358, 8, 84, 38, 0, fl_rot_cb, NULL);
        make_btn(c, "Nächstes Bild", 448, 8, 132, 38, 0, fl_next_img_cb, NULL);
        snprintf(head, sizeof(head), "%s  ·  Zoom %d %%  ·  %d°  ·  %d × %d Pixel", fl_view_name, fl_img_zoom,
                 fl_img_rot, fl_img.w, fl_img.h);
    } else if (can_edit) {
        make_btn(c, "Bearbeiten", 112, 8, 116, 38, 0, fl_edit_open_cb, NULL);
        snprintf(head, sizeof(head), "%s", fl_view_name);
    } else if (edit) {
        snprintf(head, sizeof(head), "%s  ·  Bearbeiten", fl_view_name);
    } else {
        snprintf(head, sizeof(head), "%s", fl_view_name);
    }
    int hx = edit ? 264 : (can_edit ? 236 : (tools ? 588 : 116));
    int hw = CW - hx - 12;
    if (hw < 80) hw = 80;
    lv_obj_t *hl = make_label(c, head, hx, 17, hw, 0, C_TEXT, &valeos_font_16);
    lv_label_set_long_mode(hl, LV_LABEL_LONG_CLIP);
    if (edit) {
        lv_obj_t *ta = lv_textarea_create(c);
        fl_edit_ta = ta;
        lv_obj_set_pos(ta, 8, 54);
        lv_obj_set_size(ta, CW - 16, CH - 62);
        set_style(ta, C_PANEL, C_LINE, 1);
        lv_obj_set_style_pad_all(ta, 10, 0);
        lv_obj_set_style_text_color(ta, lv_color_hex(C_TEXT), 0);
        lv_obj_set_style_text_font(ta, &valeos_font_14, 0);
        lv_obj_set_style_border_color(ta, lv_color_hex(C_AMBER), LV_STATE_FOCUSED);
        lv_obj_set_style_border_width(ta, 2, LV_STATE_FOCUSED);
        lv_textarea_set_max_length(ta, FL_TEXT_VIEW_MAX);
        lv_textarea_set_text(ta, fl_text ? fl_text : "");
        lv_obj_add_event_cb(ta, fl_edit_focus_cb, LV_EVENT_CLICKED, NULL);
        kb_focus = ta;
        fl_kb_which = 0;
    } else if (fl_view == 1) {
        lv_obj_t *box = lv_obj_create(c);
        fl_text_box = box;
        lv_obj_set_pos(box, 8, 54);
        lv_obj_set_size(box, CW - 16, CH - 92);
        set_style(box, C_PANEL, C_LINE, 1);
        lv_obj_set_style_pad_all(box, 0, 0);
        lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLL_ELASTIC);
        lv_obj_set_scroll_dir(box, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_bg_color(box, lv_color_hex(C_LINE), LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_opa(box, LV_OPA_COVER, LV_PART_SCROLLBAR);
        lv_obj_set_style_width(box, 6, LV_PART_SCROLLBAR);
        lv_obj_set_style_radius(box, 0, LV_PART_SCROLLBAR);
        make_label(box, fl_text ? fl_text : "", 14, 10, CW - 54, 0, C_TEXT, &valeos_font_14);
        if (fl_text_trunc) {
            char sz1[32], sz2[32], hint[160];
            ui_files_size((long long)FL_TEXT_VIEW_MAX, sz1, sizeof(sz1));
            ui_files_size((long long)fl_text_bytes, sz2, sizeof(sz2));
            snprintf(hint, sizeof(hint), "Nur der Anfang der Datei wird angezeigt (%s von %s).", sz1, sz2);
            make_label(c, hint, 8, CH - 32, CW - 16, 0, C_AMBER, &valeos_font_14);
        }
    } else if (fl_view == 2 && fl_img_valid) {
        lv_obj_t *box = lv_obj_create(c);
        lv_obj_set_pos(box, 8, 54);
        lv_obj_set_size(box, CW - 16, CH - 62);
        set_style(box, C_PANEL, C_LINE, 1);
        lv_obj_set_style_pad_all(box, 0, 0);
        lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLL_ELASTIC);
        lv_obj_set_scroll_dir(box, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_bg_color(box, lv_color_hex(C_LINE), LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_opa(box, LV_OPA_COVER, LV_PART_SCROLLBAR);
        lv_obj_set_style_width(box, 6, LV_PART_SCROLLBAR);
        lv_obj_set_style_radius(box, 0, LV_PART_SCROLLBAR);
        size_t px = (size_t)fl_img.w * (size_t)fl_img.h;
        /* A redraw (zoom, rotate, resize) rebuilds the page: drop the pixel
         * buffer of the previous build before allocating a new one. */
        free(fl_img_buf);
        fl_img_buf = NULL;
        memset(&fl_img_dsc, 0, sizeof(fl_img_dsc));
        fl_img_buf = malloc(px * sizeof(lv_color_t));
        if (fl_img_buf) {
            for (size_t i = 0; i < px; i++)
                fl_img_buf[i] = lv_color_make(fl_img.rgb[i * 3], fl_img.rgb[i * 3 + 1], fl_img.rgb[i * 3 + 2]);
            memset(&fl_img_dsc, 0, sizeof(fl_img_dsc));
            fl_img_dsc.header.cf = LV_IMG_CF_TRUE_COLOR;
            fl_img_dsc.header.always_zero = 0;
            fl_img_dsc.header.w = (uint32_t)fl_img.w;
            fl_img_dsc.header.h = (uint32_t)fl_img.h;
            fl_img_dsc.data_size = (uint32_t)(px * sizeof(lv_color_t));
            fl_img_dsc.data = (const uint8_t *)fl_img_buf;
            fl_img_obj = lv_img_create(box);
            lv_img_set_src(fl_img_obj, &fl_img_dsc);
            lv_obj_set_pos(fl_img_obj, 8, 8);
            lv_obj_clear_flag(fl_img_obj, LV_OBJ_FLAG_CLICKABLE);
        }
    } else {
        make_label(c, fl_view_msg[0] ? fl_view_msg : "Keine Vorschau möglich.", 24, 70, CW - 48, 0,
                   C_TEXT, &valeos_font_16);
    }
}

/* ---------- actions ---------- */
static void files_paste(void);

static void fl_do_new(void) {
    if (!fl_write_guard()) { fl_redraw(); return; }
    fl_dialog_mode = 1;
    fl_pending[0] = 0;
    fl_dialog_err[0] = 0;
    fl_redraw();
}

/* New empty text file (0.1.0-beta.23): suggest the first free name
 * "Neue Datei.txt", "Neue Datei 2.txt", ... in the current folder. */
static void fl_do_new_file(void) {
    if (!fl_write_guard()) { fl_redraw(); return; }
    fl_dialog_mode = 6;
    fl_pending[0] = 0;
    fl_dialog_err[0] = 0;
    for (int n = 1; n < 1000; n++) {
        char cand[UI_FILE_NAME], path[700];
        if (!ui_new_file_name("Neue Datei", ".txt", n, cand, sizeof(cand))) break;
        if (ui_path_join(fl_path, cand, path, sizeof(path)) != 0) continue;
        if (access(path, F_OK) != 0) {
            fl_copy(fl_pending, sizeof(fl_pending), cand);
            break;
        }
    }
    fl_redraw();
}

/* ---------- permissions and owner (0.1.0-beta.20) ---------- */
static void fl_do_perm(void) {
    int n = ui_sel_count(&fl_sel);
    int idx = fl_sel_first();
    if (n != 1 || idx < 0) {
        fl_say("Nichts ausgewählt", "Bitte genau eine Datei oder einen Ordner auswählen.", 0);
        fl_redraw();
        return;
    }
    if (!fl_write_guard()) { fl_redraw(); return; }
    const UiFileEntry *e = &fl_entries[idx];
    fl_copy(fl_pending, sizeof(fl_pending), e->name);
    snprintf(fl_perm_mode, sizeof(fl_perm_mode), "%04o", e->mode & 07777u);
    snprintf(fl_perm_owner, sizeof(fl_perm_owner), "%u", e->uid);
    snprintf(fl_perm_group, sizeof(fl_perm_group), "%u", e->gid);
    fl_dialog_err[0] = 0;
    fl_dialog_mode = 5;
    fl_redraw();
}

static void fl_act_perm_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_do_perm(); }

static int fl_perm_user(const char *s, uid_t *out) {
    if (!s || !s[0]) return 1;
    unsigned id = 0;
    if (ui_id_parse(s, &id) == 0) { *out = (uid_t)id; return 0; }
    struct passwd *pw = getpwnam(s);
    if (pw) { *out = pw->pw_uid; return 0; }
    return -1;
}

static int fl_perm_resolve_group(const char *s, gid_t *out) {
    if (!s || !s[0]) return 1;
    unsigned id = 0;
    if (ui_id_parse(s, &id) == 0) { *out = (gid_t)id; return 0; }
    struct group *gr = getgrnam(s);
    if (gr) { *out = gr->gr_gid; return 0; }
    return -1;
}

static void files_dialog_perm_apply(void) {
    char mode_s[16] = "", owner_s[64] = "", group_s[64] = "";
    if (fl_input_ta) snprintf(mode_s, sizeof(mode_s), "%s", lv_textarea_get_text(fl_input_ta));
    if (fl_perm_owner_ta) snprintf(owner_s, sizeof(owner_s), "%s", lv_textarea_get_text(fl_perm_owner_ta));
    if (fl_perm_group_ta) snprintf(group_s, sizeof(group_s), "%s", lv_textarea_get_text(fl_perm_group_ta));
    fl_copy(fl_perm_mode, sizeof(fl_perm_mode), mode_s);
    fl_copy(fl_perm_owner, sizeof(fl_perm_owner), owner_s);
    fl_copy(fl_perm_group, sizeof(fl_perm_group), group_s);
    char path[700];
    if (ui_path_join_rel(fl_path, fl_pending, path, sizeof(path)) != 0) {
        fl_copy(fl_dialog_err, sizeof(fl_dialog_err), "Der Pfad ist ungültig.");
        fl_redraw();
        return;
    }
    struct stat st;
    if (stat(path, &st) != 0) {
        snprintf(fl_dialog_err, sizeof(fl_dialog_err), "Eintrag nicht gefunden: %s", fl_errtext(errno));
        fl_redraw();
        return;
    }
    unsigned mode = (unsigned)st.st_mode & 07777u;
    int set_mode = 0;
    if (mode_s[0]) {
        if (ui_perm_parse(mode_s, &mode) != 0) {
            fl_copy(fl_dialog_err, sizeof(fl_dialog_err), "Rechte ungültig: 3 oder 4 oktale Ziffern, z.B. 0644.");
            fl_redraw();
            return;
        }
        set_mode = 1;
    }
    uid_t uid = st.st_uid;
    gid_t gid = st.st_gid;
    if (fl_perm_user(owner_s, &uid) < 0) {
        snprintf(fl_dialog_err, sizeof(fl_dialog_err), "Benutzer \"%.40s\" nicht gefunden.", owner_s);
        fl_redraw();
        return;
    }
    if (fl_perm_resolve_group(group_s, &gid) < 0) {
        snprintf(fl_dialog_err, sizeof(fl_dialog_err), "Gruppe \"%.40s\" nicht gefunden.", group_s);
        fl_redraw();
        return;
    }
    int set_owner = (uid != st.st_uid || gid != st.st_gid);
    if (set_owner && chown(path, uid, gid) != 0) {
        int e = errno;
        snprintf(fl_dialog_err, sizeof(fl_dialog_err), "Besitzer konnte nicht geändert werden: %s", fl_errtext(e));
        fl_say("Rechte nicht geändert", fl_dialog_err, 2);
        fprintf(stderr, "valeos: files perm path=\"%s\" ok=0 err=\"%s\"\n", path, fl_dialog_err);
        fflush(stderr);
        fl_redraw();
        return;
    }
    if (set_mode && chmod(path, (mode_t)mode) != 0) {
        int e = errno;
        snprintf(fl_dialog_err, sizeof(fl_dialog_err), "Rechte konnten nicht geändert werden: %s", fl_errtext(e));
        fl_say("Rechte nicht geändert", fl_dialog_err, 2);
        fprintf(stderr, "valeos: files perm path=\"%s\" ok=0 err=\"%s\"\n", path, fl_dialog_err);
        fflush(stderr);
        fl_redraw();
        return;
    }
    fl_dialog_err[0] = 0;
    fl_dialog_mode = 0;
    fl_kb_which = 0;
    kb_focus = NULL;
    fl_input_ta = NULL;
    char body[260];
    snprintf(body, sizeof(body), "\"%s\": Rechte %04o, Besitzer %u:%u.", fl_pending, mode, (unsigned)uid, (unsigned)gid);
    fl_say("Rechte geändert", body, 1);
    fprintf(stderr, "valeos: files perm path=\"%s\" mode=%04o owner=%u:%u ok=1\n", path, mode, (unsigned)uid, (unsigned)gid);
    fflush(stderr);
    files_reload();
}

static void fl_do_rename(void) {
    int n = ui_sel_count(&fl_sel);
    int idx = fl_sel_first();
    if (n > 1) {
        fl_say("Mehrfachauswahl", "Umbenennen geht nur für einen Eintrag. Bitte einen Eintrag auswählen.", 0);
        fl_redraw();
        return;
    }
    if (n != 1 || idx < 0) {
        fl_say("Nichts ausgewählt", "Bitte genau eine Datei oder einen Ordner auswählen.", 0);
        fl_redraw();
        return;
    }
    if (!fl_write_guard()) { fl_redraw(); return; }
    fl_copy(fl_pending, sizeof(fl_pending), fl_entries[idx].name);
    fl_dialog_mode = 2;
    fl_redraw();
}

/* Copy or cut every selected entry. The clipboard holds up to FL_CLIP_MAX
 * absolute paths; extra entries are reported as not taken over. */
static void fl_do_copy_or_cut(int cut) {
    int sel = ui_sel_count(&fl_sel);
    if (sel < 1) {
        fl_say("Nichts ausgewählt", "Bitte zuerst eine Datei oder einen Ordner auswählen.", 0);
        fl_redraw();
        return;
    }
    fl_clip_n = 0;
    int skipped = 0;
    for (int i = 0; i < fl_count && i < fl_sel.n; i++) {
        if (!ui_sel_has(&fl_sel, i)) continue;
        if (fl_clip_n >= FL_CLIP_MAX) { skipped++; continue; }
        char path[700];
        if (ui_path_join_rel(fl_path, fl_entries[i].name, path, sizeof(path)) != 0) continue;
        fl_copy(fl_clip[fl_clip_n], sizeof(fl_clip[0]), path);
        fl_clip_n++;
    }
    if (fl_clip_n < 1) {
        fl_say("Fehler", "Die Auswahl konnte nicht übernommen werden.", 2);
        fl_redraw();
        return;
    }
    fl_clip_cut = cut;
    char m[240];
    if (fl_clip_n == 1 && skipped == 0) {
        snprintf(m, sizeof(m), "\"%s\" %s. Jetzt Zielordner öffnen und \"Einfügen\" wählen.",
                 ui_path_base(fl_clip[0]), cut ? "ausgeschnitten" : "kopiert");
    } else if (skipped == 0) {
        snprintf(m, sizeof(m), "%d Einträge %s. Jetzt Zielordner öffnen und \"Einfügen\" wählen.",
                 fl_clip_n, cut ? "ausgeschnitten" : "kopiert");
    } else {
        snprintf(m, sizeof(m), "%d Einträge %s, %d nicht übernommen (höchstens %d auf einmal).",
                 fl_clip_n, cut ? "ausgeschnitten" : "kopiert", skipped, FL_CLIP_MAX);
    }
    fl_say(cut ? "Ausgeschnitten" : "Kopiert", m, 0);
    fl_redraw();
}

static void fl_do_delete(void) {
    if (ui_sel_count(&fl_sel) < 1) {
        fl_say("Nichts ausgewählt", "Bitte zuerst eine Datei oder einen Ordner auswählen.", 0);
        fl_redraw();
        return;
    }
    if (!files_in_trash() && !fl_write_guard()) { fl_redraw(); return; }
    fl_dialog_mode = 3;
    fl_redraw();
}

/* Context menu by keyboard (0.1.0-beta.7): the menu key, the compose key or
 * Shift+F10 opens the same popup as a right click, for the cursor row (or the
 * anchor row) of the active Files window. The shell then moves the highlight
 * with the arrow keys, runs the item with Enter and closes the menu with Esc. */
static int files_ctx_keyboard(int id) {
    fl_use_ctx(files_ctx_of_window(id));
    if (start_open || fl_view != 0 || fl_dialog_mode != 0) return 0;
    int row = fl_kb_cur >= 0 && fl_kb_cur < fl_count ? fl_kb_cur : fl_sel.anchor;
    /* In a search with hits, open the menu for the first hit (0.1.0-beta.8). */
    if ((row < 0 || row >= fl_count) && fl_search[0] && fl_count > 0) row = 0;
    if (row < 0 || row >= fl_count) row = -1;
    if (row >= 0 && !ui_sel_has(&fl_sel, row)) {
        fl_kb_cur = row;
        ui_sel_click(&fl_sel, row, 0, 0);
        files_sel_update();
    }
    if (context_is_open) context_close();
    UiRect r = wm.w[id].cur;
    int sy = fl_list ? (int)lv_obj_get_scroll_y(fl_list) : 0;
    int px = r.x + FL_SIDE_W + 8 + 260;
    int py = r.y + TITLE_H + FL_LIST_Y + 4;
    if (row >= 0) py += row * FL_ROW_H - sy;
    ctx_win_id = id;
    fl_ctx_row = row;
    int n;
    if (files_in_trash()) {
        if (row >= 0) {
            const int acts[4] = { CTX_FILE_OPEN, CTX_FILE_RESTORE, CTX_FILE_DELETE, CTX_FILE_UNDO };
            const char *labs[4] = { "Öffnen", "Wiederherstellen", "Endgültig löschen", "Rückgängig" };
            context_popup(px, py, acts, labs, 4);
            n = 4;
        } else {
            const int acts[3] = { CTX_FILE_REFRESH, CTX_FILE_EMPTY, CTX_FILE_UNDO };
            const char *labs[3] = { "Aktualisieren", "Papierkorb leeren", "Rückgängig" };
            context_popup(px, py, acts, labs, 3);
            n = 3;
        }
    } else if (row >= 0) {
        const int acts[7] = { CTX_FILE_OPEN, CTX_FILE_RENAME, CTX_FILE_COPY, CTX_FILE_CUT, CTX_FILE_PASTE, CTX_FILE_DELETE, CTX_FILE_UNDO };
        const char *labs[7] = { "Öffnen", "Umbenennen", "Kopieren", "Ausschneiden", "Einfügen", "Löschen", "Rückgängig" };
        context_popup(px, py, acts, labs, 7);
        n = 7;
    } else {
        const int acts[5] = { CTX_FILE_REFRESH, CTX_FILE_NEW, CTX_FILE_NEWFILE, CTX_FILE_PASTE, CTX_FILE_UNDO };
        const char *labs[5] = { "Aktualisieren", "Neuer Ordner", "Neue Datei", "Einfügen", "Rückgängig" };
        context_popup(px, py, acts, labs, 5);
        n = 5;
    }
    fprintf(stderr, "valeos: files ctx key row=%d items=%d\n", row, n);
    fflush(stderr);
    return 1;
}

/* Keyboard in the list (0.1.0-beta.6): Ctrl+A selects all, arrow keys move the
 * cursor row, Shift+arrow extends the range from the anchor, Home/End jump,
 * Enter opens the cursor row, Delete (Entf) starts the delete dialog for the
 * selection (moves to the trash, with undo hint). Only in the list view of
 * the active Files window, without a text field, dialog, menu or start menu. */
/* Ctrl+F: focus the search field of the active Files window (0.1.0-beta.14). */
static int files_search_focus(void) {
    int id = files_active_window();
    if (id < 0) return 0;
    if (start_open || context_is_open || key_focus) return 0;
    fl_use_ctx(files_ctx_of_window(id));
    if (fl_view != 0 || fl_dialog_mode != 0 || !fl_ta_search) return 0;
    focus_clear();
    kb_focus = fl_ta_search;
    fl_kb_which = 2;
    update_focus_for_input();
    fprintf(stderr, "valeos: files search focus q=\"%s\"\n", fl_search);
    fflush(stderr);
    return 1;
}

/* Keys in the search field (0.1.0-beta.14): Enter opens the selected hit (or
 * the first hit), Down/Up leave the field and step through the hits. */
static int files_search_key(uint32_t code) {
    int enter = code == KEY_ENTER || code == KEY_KPENTER;
    if (fl_count < 1) {
        if (enter) {
            fprintf(stderr, "valeos: files search open row=-1\n");
            fflush(stderr);
            fl_say("Keine Treffer", "Die Suche hat keine Treffer.", 0);
            fl_redraw();
        }
        return 1;
    }
    int dir = enter ? 0 : (code == KEY_DOWN ? 1 : (code == KEY_UP ? -1 : 0));
    if (!enter && code != KEY_DOWN && code != KEY_UP) return 0;
    int row = ui_search_row(fl_kb_cur, fl_sel_first(), fl_count, dir);
    if (row < 0) return 1;
    kb_focus = NULL;
    fl_kb_which = 0;
    update_focus_for_input();
    if (enter) {
        fprintf(stderr, "valeos: files search open row=%d name=\"%s\"\n", row, fl_entries[row].name);
        fflush(stderr);
        files_open_row(row);
        return 1;
    }
    fl_kb_cur = row;
    ui_sel_click(&fl_sel, row, 0, 0);
    fprintf(stderr, "valeos: files search nav row=%d sel count=%d\n", row, ui_sel_count(&fl_sel));
    fflush(stderr);
    files_sel_update();
    return 1;
}

static int files_key_nav(uint32_t code, int ctrl, int shift) {
    int id = files_active_window();
    if (id < 0) return 0;
    if (start_open || context_is_open || key_focus) return 0;
    fl_use_ctx(files_ctx_of_window(id));
    /* Search field keys before the general text-field guard (0.1.0-beta.14). */
    if (kb_focus == fl_ta_search && fl_view == 0 && fl_dialog_mode == 0 &&
        (code == KEY_ENTER || code == KEY_KPENTER || code == KEY_UP || code == KEY_DOWN))
        return files_search_key(code);
    if (fl_view != 0 || fl_dialog_mode != 0 || kb_focus) return 0;
    if (ctrl && code == KEY_A) {
        if (fl_count <= 0) return 1;
        ui_sel_select_all(&fl_sel);
        if (fl_kb_cur < 0) fl_kb_cur = 0;
        fprintf(stderr, "valeos: files sel all count=%d\n", ui_sel_count(&fl_sel));
        fflush(stderr);
        files_sel_update();
        return 1;
    }
    if (code == KEY_MENU || code == KEY_COMPOSE || (shift && code == KEY_F10)) return files_ctx_keyboard(id);
    if (ctrl) return 0;
    if (code == KEY_UP || code == KEY_DOWN || code == KEY_HOME || code == KEY_END) {
        if (fl_count <= 0) return 1;
        int act = code == KEY_UP ? UI_KBD_UP : code == KEY_DOWN ? UI_KBD_DOWN
                : code == KEY_HOME ? UI_KBD_HOME : UI_KBD_END;
        int cur = fl_kb_cur >= 0 && fl_kb_cur < fl_count ? fl_kb_cur : fl_sel.anchor;
        int next = ui_kb_step(cur, fl_count, act);
        if (next < 0) return 1;
        fl_kb_cur = next;
        ui_sel_click(&fl_sel, next, 0, shift ? 1 : 0);
        fprintf(stderr, "valeos: files kb row=%d sel count=%d anchor=%d\n", next,
                ui_sel_count(&fl_sel), fl_sel.anchor);
        fflush(stderr);
        files_sel_update();
        return 1;
    }
    if (code == KEY_ENTER || code == KEY_KPENTER) {
        int row = fl_kb_cur >= 0 && fl_kb_cur < fl_count ? fl_kb_cur : fl_sel.anchor;
        if (row < 0 || row >= fl_count || !ui_sel_has(&fl_sel, row)) return 0;
        files_open_row(row);
        return 1;
    }
    if (code == KEY_DELETE) {
        if (ui_sel_count(&fl_sel) < 1) return 0;
        fl_do_delete();
        return 1;
    }
    /* F2 renames the selected entry (or the row under the keyboard cursor);
     * the dialog opens with the current name filled in (0.1.0-beta.14). */
    if (code == KEY_F2) {
        if (files_in_trash()) {
            fl_say("Papierkorb", "Im Papierkorb gibt es kein Umbenennen. Bitte den Eintrag erst wiederherstellen.", 0);
            fl_redraw();
            return 1;
        }
        int row = fl_kb_cur >= 0 && fl_kb_cur < fl_count ? fl_kb_cur : -1;
        if (ui_sel_count(&fl_sel) < 1) {
            if (row < 0) return 0;
            ui_sel_click(&fl_sel, row, 0, 0);
            fl_kb_cur = row;
        }
        fl_do_rename();
        return 1;
    }
    return 0;
}

/* Keyboard in the viewer (0.1.0-beta.8): the text viewer scrolls with the
 * arrow keys, PageUp/PageDown and Pos1/Ende; the image viewer zooms with + and
 * -, rotates with R and opens the next image with the right arrow. */
static int files_view_key(uint32_t code) {
    int id = files_active_window();
    if (id < 0) return 0;
    if (start_open || context_is_open || key_focus || kb_focus) return 0;
    fl_use_ctx(files_ctx_of_window(id));
    if (fl_view == 0 || fl_dialog_mode != 0) return 0;
    if (fl_view == 1 && fl_text_box) {
        int dy = 0;
        if (code == KEY_UP) dy = -40;
        else if (code == KEY_DOWN) dy = 40;
        else if (code == KEY_PAGEUP) dy = -(CH - 160);
        else if (code == KEY_PAGEDOWN) dy = CH - 160;
        else if (code == KEY_HOME) lv_obj_scroll_to_y(fl_text_box, 0, LV_ANIM_OFF);
        else if (code == KEY_END) lv_obj_scroll_to_y(fl_text_box, (lv_coord_t)32000, LV_ANIM_OFF);
        else return 0;
        if (dy) lv_obj_scroll_by(fl_text_box, 0, (lv_coord_t)dy, LV_ANIM_OFF);
        { int sy = (int)lv_obj_get_scroll_y(fl_text_box); if (sy < 0) sy = -sy;
          fprintf(stderr, "valeos: files view scroll y=%d\n", sy); }
        fflush(stderr);
        return 1;
    }
    if (fl_view == 2 && fl_img_valid) {
        if (code == KEY_EQUAL || code == KEY_KPPLUS) { fl_zoom_step(1); return 1; }
        if (code == KEY_MINUS) { fl_zoom_step(-1); return 1; }
        if (code == KEY_R) { fl_rotate(); return 1; }
        if (code == KEY_RIGHT) { fl_next_image(); return 1; }
    }
    return 0;
}

/* Mouse wheel in the text viewer: dir > 0 scrolls down, dir < 0 up. */
static int files_view_wheel(int dir) {
    int id = files_active_window();
    if (id < 0) return 0;
    if (start_open || context_is_open) return 0;
    fl_use_ctx(files_ctx_of_window(id));
    if (fl_view != 1 || !fl_text_box) return 0;
    lv_obj_scroll_by(fl_text_box, 0, dir > 0 ? 56 : -56, LV_ANIM_OFF);
    { int sy = (int)lv_obj_get_scroll_y(fl_text_box); if (sy < 0) sy = -sy;
      fprintf(stderr, "valeos: files view scroll y=%d\n", sy); }
    fflush(stderr);
    return 1;
}

/* Mouse wheel in the list view scrolls the rows (0.1.0-beta.10). */
static int files_list_wheel(int dir) {
    int id = files_active_window();
    if (id < 0) return 0;
    if (start_open || context_is_open) return 0;
    fl_use_ctx(files_ctx_of_window(id));
    if (fl_view != 0 || fl_dialog_mode != 0 || !fl_list) return 0;
    lv_obj_scroll_by(fl_list, 0, dir > 0 ? 90 : -90, LV_ANIM_OFF);
    { int sy = (int)lv_obj_get_scroll_y(fl_list); if (sy < 0) sy = -sy;
      fprintf(stderr, "valeos: files list scroll y=%d\n", sy); }
    fflush(stderr);
    return 1;
}

static void fl_do_empty(void) {
    if (fl_count < 1) {
        fl_say("Papierkorb leer", "Der Papierkorb ist bereits leer.", 0);
        fl_redraw();
        return;
    }
    fl_dialog_mode = 4;
    fl_redraw();
}

static void fl_do_paste(void) {
    if (fl_clip_n < 1) {
        fl_say("Zwischenablage leer", "Bitte zuerst etwas kopieren oder ausschneiden.", 0);
        fl_redraw();
        return;
    }
    files_paste();
}

static void fl_do_refresh(void) {
    fl_status[0] = 0;
    files_reload();
}

static void fl_act_new_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_do_new(); }
static void fl_act_newfile_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_do_new_file(); }
static void fl_act_rename_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_do_rename(); }
static void fl_act_copy_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_do_copy_or_cut(0); }
static void fl_act_cut_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_do_copy_or_cut(1); }
static void fl_act_paste_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_do_paste(); }
static void fl_act_delete_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_do_delete(); }
static void fl_act_empty_cb(lv_event_t *e) { fl_event_use(e); (void)e; context_close(); fl_do_empty(); }
static void fl_act_open_cb(lv_event_t *e) { fl_event_use(e);
    (void)e;
    int idx = fl_sel_first();
    if (idx >= 0) files_open_row(idx);
}
static void fl_act_restore_cb(lv_event_t *e) { fl_event_use(e);
    (void)e;
    context_close();
    if (ui_sel_count(&fl_sel) < 1) {
        fl_say("Nichts ausgewählt", "Bitte zuerst einen Eintrag im Papierkorb auswählen.", 0);
        fl_redraw();
        return;
    }
    fl_restore_rows(-1);
}

/* Colour of the action bar status line for a status kind. */
static uint32_t files_status_color(int kind) {
    return kind == 1 ? C_GREEN : (kind == 2 ? C_RED : (kind == 3 ? C_AMBER : C_MUTED));
}

/* Text and kind of the action bar status line. Extracted (0.1.0-beta.14) so
 * the incremental selection update refreshes the line without rebuilding the
 * page. kind: 0 muted, 1 green, 2 red, 3 amber. */
static void files_status_line(char *st, size_t cap, int *kind) {
    if (!st || cap == 0) return;
    st[0] = 0;
    if (kind) *kind = 0;
    if (fl_err[0]) {
        snprintf(st, cap, "%s", fl_err);
        if (kind) *kind = 2;
    } else if (files_in_trash() && !fl_search[0]) {
        /* The trash view always shows its size (0.1.0-beta.8): number of
         * entries and used space; action results appear as notifications. */
        char ts[64];
        ui_trash_size_text(fl_count, fl_trash_bytes, ts, sizeof(ts));
        snprintf(st, cap, "%s", ts);
    } else if (fl_status[0]) {
        snprintf(st, cap, "%s", fl_status);
        if (kind) *kind = fl_status_kind;
    } else if (fl_search[0]) {
        snprintf(st, cap, "%d Treffer für \"%s\"", fl_count, fl_search);
    } else {
        int sel = ui_sel_count(&fl_sel);
        if (sel > 0) snprintf(st, cap, "%d %s · %d ausgewählt", fl_count, fl_count == 1 ? "Eintrag" : "Einträge", sel);
        else snprintf(st, cap, "%d %s", fl_count, fl_count == 1 ? "Eintrag" : "Einträge");
        /* A filled clipboard shows in amber next to the count (0.1.0-beta.10). */
        if (fl_clip_n > 0) {
            char more[48];
            snprintf(more, sizeof(more), " · %d %s", fl_clip_n, fl_clip_cut ? "ausgeschnitten" : "kopiert");
            if (strlen(st) + strlen(more) < cap - 1) strcat(st, more);
            if (kind) *kind = 3;
        }
    }
}

/* Selection changed without changing the listing (mouse click, arrow keys,
 * Ctrl+A, right click): redraw only the rows whose state differs and refresh
 * the status line, instead of rebuilding the page with every row button
 * (0.1.0-beta.14, long folders stay responsive on weak hardware). Falls back
 * to a full redraw when the list widgets are not built. */
static void files_sel_update(void) {
    if (fl_view != 0 || fl_dialog_mode != 0 || !fl_list || fl_rows_built != fl_count) {
        fl_redraw();
        return;
    }
    for (int i = 0; i < fl_count && i < UI_FILE_MAX; i++) {
        int sel = ui_sel_has(&fl_sel, i);
        lv_obj_t *row = fl_rows[i];
        if (!row || fl_rows_sel[i] == (unsigned char)sel) continue;
        fl_rows_sel[i] = (unsigned char)sel;
        fl_style_row(row, i, sel);
    }
    if (fl_kb_cur >= 0 && fl_kb_cur < fl_count) files_scroll_to_row(fl_kb_cur);
    if (fl_status_lbl) {
        char st[240];
        int kind = 0;
        files_status_line(st, sizeof(st), &kind);
        lv_label_set_text(fl_status_lbl, st);
        lv_obj_set_style_text_color(fl_status_lbl, lv_color_hex(files_status_color(kind)), 0);
    }
}

static void files_actions_bar(lv_obj_t *c) {
    int y = CH - FL_BAR_H + 2;
    int x = 8;
    /* Button widths leave room for the 16 px labels so no label is clipped;
     * the 10 px gap keeps neighbouring buttons visibly apart. */
    if (files_in_trash()) {
        make_btn(c, "Papierkorb leeren", x, y, 168, 36, 0, fl_act_empty_cb, NULL);
        x += 178;
        make_btn(c, "Öffnen", x, y, 88, 36, 0, fl_act_open_cb, NULL);
        x += 98;
        make_btn(c, "Endgültig löschen", x, y, 176, 36, 0, fl_act_delete_cb, NULL);
        x += 186;
        make_btn(c, "Wiederherstellen", x, y, 172, 36, 0, fl_act_restore_cb, NULL);
        x += 182;
    } else {
        make_btn(c, "Neuer Ordner", x, y, 124, 36, 0, fl_act_new_cb, NULL);
        x += 134;
        make_btn(c, "Umbenennen", x, y, 112, 36, 0, fl_act_rename_cb, NULL);
        x += 122;
        make_btn(c, "Kopieren", x, y, 88, 36, 0, fl_act_copy_cb, NULL);
        x += 98;
        make_btn(c, "Ausschneiden", x, y, 120, 36, 0, fl_act_cut_cb, NULL);
        x += 130;
        make_btn(c, "Einfügen", x, y, 88, 36, 0, fl_act_paste_cb, NULL);
        x += 98;
        make_btn(c, "Löschen", x, y, 88, 36, 0, fl_act_delete_cb, NULL);
        x += 98;
        /* After Löschen so the older buttons keep their positions for the
         * live QEMU checks, which click them by coordinate (0.1.0-beta.23). */
        make_btn(c, "Neue Datei", x, y, 104, 36, 0, fl_act_newfile_cb, NULL);
        x += 114;
        make_btn(c, "Rechte", x, y, 82, 36, 0, fl_act_perm_cb, NULL);
        x += 92;
    }
    char st[240];
    int kind = 0;
    files_status_line(st, sizeof(st), &kind);
    /* Keep a usable width on narrow windows: the buttons end at x = 688, the
     * minimum window width is 420 (0.1.0-beta.14). */
    int sw = CW - x - 34;
    if (sw < 60) sw = 60;
    lv_obj_t *sl = make_label(c, st, x + 6, y + 10, sw, 0, files_status_color(kind), &valeos_font_14);
    lv_label_set_long_mode(sl, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(sl, LV_TEXT_ALIGN_RIGHT, 0);
    fl_status_lbl = sl;
}

/* ---------- dialog (new folder, rename, confirm delete / empty trash) ---------- */
static void files_dialog_build(lv_obj_t *c) {
    if (!fl_dialog_mode) return;
    fl_input_ta = NULL;
    fl_dialog = lv_obj_create(c);
    lv_obj_set_pos(fl_dialog, 0, 0);
    lv_obj_set_size(fl_dialog, CW, CH);
    set_style(fl_dialog, C_BG, C_BG, 0);
    lv_obj_set_style_bg_opa(fl_dialog, LV_OPA_80, 0);
    lv_obj_clear_flag(fl_dialog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(fl_dialog, LV_OBJ_FLAG_CLICKABLE);
    int perm = (fl_dialog_mode == 5);
    int pw = perm ? 540 : 480;
    int ph = perm ? 356 : 184;
    lv_obj_t *p = lv_obj_create(fl_dialog);
    lv_obj_set_pos(p, (CW - pw) / 2, (CH - ph) / 2);
    lv_obj_set_size(p, pw, ph);
    set_style(p, C_PANEL, C_AMBER, 1);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    const char *title = "";
    char msg[320];
    msg[0] = 0;
    int sel = ui_sel_count(&fl_sel);
    int first = fl_sel_first();
    const char *fn = first >= 0 ? fl_entries[first].name : "";
    if (fl_dialog_mode == 1) {
        title = "Neuer Ordner";
        snprintf(msg, sizeof(msg), "Name des neuen Ordners in \"%s\":", ui_path_base(fl_path));
    } else if (fl_dialog_mode == 6) {
        title = "Neue Datei";
        snprintf(msg, sizeof(msg), "Name der neuen Datei in \"%s\":", ui_path_base(fl_path));
    } else if (fl_dialog_mode == 2) {
        title = "Umbenennen";
        snprintf(msg, sizeof(msg), "Neuer Name für \"%s\":", fl_pending);
    } else if (fl_dialog_mode == 3) {
        if (files_in_trash()) {
            char pt[64];
            ui_trash_perm_text(sel == 1 ? fn : NULL, sel, pt, sizeof(pt), msg, sizeof(msg));
            title = pt;
        } else {
            title = "In den Papierkorb";
            if (sel == 1) snprintf(msg, sizeof(msg), "\"%s\" in den Papierkorb verschieben?", fn);
            else snprintf(msg, sizeof(msg), "%d Einträge in den Papierkorb verschieben?", sel);
        }
    } else if (fl_dialog_mode == 5) {
        title = "Rechte und Besitzer";
        snprintf(msg, sizeof(msg), "Für \"%s\" in \"%s\":", fl_pending, ui_path_base(fl_path));
    } else {
        title = "Papierkorb leeren";
        snprintf(msg, sizeof(msg), "Papierkorb leeren? %d %s endgültig gelöscht. Das lässt sich nicht rückgängig machen.", fl_count,
                 fl_count == 1 ? "Eintrag wird" : "Einträge werden");
    }
    make_label(p, title, 20, 14, pw - 40, 0, C_TEXT, &valeos_font_20);
    int input_mode = (fl_dialog_mode == 1 || fl_dialog_mode == 2 || fl_dialog_mode == 6);
    int perm_mode = (fl_dialog_mode == 5);
    fl_perm_owner_ta = NULL;
    fl_perm_group_ta = NULL;
    if (perm_mode) {
        make_label(p, msg, 20, 42, pw - 40, 24, C_MUTED, &valeos_font_14);
        make_label(p, "Rechte (oktal, z. B. 0644)", 20, 70, pw - 40, 20, C_MUTED, &valeos_font_14);
        fl_input_ta = fl_make_ta(p, 20, 90, 140, 36, "0644", fl_perm_mode, fl_input_focus_cb, NULL);
        make_label(p, "Besitzer (Name oder UID)", 176, 70, 160, 20, C_MUTED, &valeos_font_14);
        fl_perm_owner_ta = fl_make_ta(p, 176, 90, 160, 36, "1000", fl_perm_owner, fl_input_focus_cb, NULL);
        make_label(p, "Gruppe (Name oder GID)", 352, 70, 160, 20, C_MUTED, &valeos_font_14);
        fl_perm_group_ta = fl_make_ta(p, 352, 90, 168, 36, "1000", fl_perm_group, fl_input_focus_cb, NULL);
        if (fl_dialog_err[0]) make_label(p, fl_dialog_err, 20, 136, pw - 40, 42, C_RED, &valeos_font_14);
        make_btn(p, "Übernehmen", 20, 300, 180, 38, 1, fl_dlg_ok_cb, NULL);
        make_btn(p, "Abbrechen", 208, 300, 150, 38, 0, fl_dlg_cancel_cb, NULL);
        if (fl_input_ta) {
            kb_focus = fl_input_ta;
            fl_kb_which = 3;
        }
        return;
    }
    if (input_mode) {
        make_label(p, msg, 20, 44, 440, 34, C_MUTED, &valeos_font_14);
        fl_input_ta = fl_make_ta(p, 20, 84, 440, 38,
                                 fl_dialog_mode == 1 ? "Ordnername" : (fl_dialog_mode == 6 ? "Dateiname" : "Neuer Name"),
                                 fl_dialog_mode == 2 ? ui_path_base(fl_pending) : (fl_dialog_mode == 6 ? fl_pending : ""),
                                 fl_input_focus_cb, NULL);
        if (fl_input_ta) {
            kb_focus = fl_input_ta;
            fl_kb_which = 3;
        }
    } else {
        make_label(p, msg, 20, 56, 440, 60, C_TEXT, &valeos_font_16);
    }
    make_btn(p, input_mode ? ((fl_dialog_mode == 1 || fl_dialog_mode == 6) ? "Anlegen" : "Umbenennen")
                           : (fl_dialog_mode == 3 ? "Ja, löschen" : "Ja, leeren"),
             20, 128, 180, 38, 1, fl_dlg_ok_cb, NULL);
    make_btn(p, "Abbrechen", 208, 128, 150, 38, 0, fl_dlg_cancel_cb, NULL);
}

static void files_dialog_cancel(void) {
    int mode = fl_dialog_mode;
    fl_dialog_mode = 0;
    fl_input_ta = NULL;
    fl_perm_owner_ta = NULL;
    fl_perm_group_ta = NULL;
    fl_dialog_err[0] = 0;
    fl_kb_which = 0;
    kb_focus = NULL;
    fprintf(stderr, "valeos: files dialog cancel mode=%d\n", mode);
    fflush(stderr);
    fl_redraw();
}

/* Enter in a confirm dialog without a text field runs the primary button
 * ("Ja, loeschen" / "Ja, leeren"); Esc stays the way out (0.1.0-beta.10). */
static int files_dialog_enter(void) {
    int id = files_active_window();
    if (id < 0) return 0;
    fl_use_ctx(files_ctx_of_window(id));
    if (fl_view != 0 || !fl_dialog_mode || !fl_dialog || fl_input_ta) return 0;
    files_dialog_ok();
    return 1;
}

static void files_delete_selected(void) {
    int trash_mode = files_in_trash();
    int done = 0, failed = 0, seen = 0;
    char first_err[200] = "";
    char ename[UI_FILE_NAME] = "";
    char selname[UI_FILE_NAME] = "";
    int sel = ui_sel_count(&fl_sel);
    int undo_n = 0;
    static char undo_from[FL_UNDO_MAX][700];
    static char undo_to[FL_UNDO_MAX][700];
    for (int i = 0; i < fl_count; i++) {
        if (!ui_sel_has(&fl_sel, i)) continue;
        if (!selname[0]) fl_copy(selname, sizeof(selname), fl_entries[i].name);
        fl_progress(++seen, sel, trash_mode ? "Lösche" : "Verschiebe", fl_entries[i].name);
        char src[700];
        if (ui_path_join_rel(fl_path, fl_entries[i].name, src, sizeof(src)) != 0) {
            failed++;
            if (!first_err[0]) { fl_copy(first_err, sizeof(first_err), "Der Name ist zu lang."); fl_copy(ename, sizeof(ename), fl_entries[i].name); }
            continue;
        }
        if (trash_mode) {
            if (fl_remove_tree(src, 0) == 0) {
                done++;
            } else {
                failed++;
                if (!first_err[0]) { fl_copy(first_err, sizeof(first_err), fl_errtext(errno)); fl_copy(ename, sizeof(ename), fl_entries[i].name); }
            }
            continue;
        }
        char tname[UI_FILE_NAME], dst[700];
        if (fl_trash_free_name(fl_entries[i].name, tname, sizeof(tname)) != 0 ||
            ui_path_join(files_trash(), tname, dst, sizeof(dst)) != 0) {
            failed++;
            if (!first_err[0]) { fl_copy(first_err, sizeof(first_err), "Kein freier Name im Papierkorb."); fl_copy(ename, sizeof(ename), fl_entries[i].name); }
            continue;
        }
        int ok = rename(src, dst) == 0;
        if (!ok) {
            int e = errno;
            if (e == EXDEV && fl_copy_tree(src, dst, 0) == 0 && fl_remove_tree(src, 0) == 0) ok = 1;
            else if (!first_err[0]) { fl_copy(first_err, sizeof(first_err), fl_errtext(e)); fl_copy(ename, sizeof(ename), fl_entries[i].name); }
        }
        if (ok) {
            done++;
            /* Remember original place and deletion time for the trash view. */
            fl_trash_meta_add(tname, src);
            /* Deleting to the trash can be undone with Ctrl+Z (first
             * FL_UNDO_MAX entries of a large selection). */
            if (undo_n < FL_UNDO_MAX) {
                fl_copy(undo_from[undo_n], sizeof(undo_from[0]), src);
                fl_copy(undo_to[undo_n], sizeof(undo_to[0]), dst);
                undo_n++;
            }
        } else {
            failed++;
        }
    }
    if (undo_n > 0) fl_undo_push(F, 2, undo_from, undo_to, undo_n);
    char body[340];
    char undo_note[96] = "";
    if (!trash_mode && done > undo_n)
        snprintf(undo_note, sizeof(undo_note), " Strg+Z nimmt die ersten %d zurück.", undo_n);
    if (first_err[0] && done > 0) {
        snprintf(body, sizeof(body), "%d %s, %d nicht: \"%s\": %s", done,
                 trash_mode ? "gelöscht" : "verschoben", failed, ename, first_err);
        fl_say("Teilweise fehlgeschlagen", body, 0);
    } else if (first_err[0]) {
        snprintf(body, sizeof(body), "\"%s\": %s", ename, first_err);
        fl_say(trash_mode ? "Löschen fehlgeschlagen" : "Verschieben fehlgeschlagen", body, 2);
    } else if (sel <= 1) {
        if (trash_mode) snprintf(body, sizeof(body), "\"%s\" wurde endgültig gelöscht.", selname);
        else snprintf(body, sizeof(body), "\"%s\" wurde in den Papierkorb verschoben. Strg+Z macht das rückgängig.", selname);
        fl_say(trash_mode ? "Endgültig gelöscht" : "In den Papierkorb verschoben", body, 1);
    } else {
        if (trash_mode) snprintf(body, sizeof(body), "%d Einträge wurden endgültig gelöscht.", done);
        else snprintf(body, sizeof(body), "%d Einträge wurden in den Papierkorb verschoben. Strg+Z macht das rückgängig.%s", done, undo_note);
        fl_say(trash_mode ? "Endgültig gelöscht" : "In den Papierkorb verschoben", body, 1);
    }
    if (trash_mode) {
        if (done > 0) fl_trash_meta_prune();
        fprintf(stderr, "valeos: files trash delete n=%d ok=%d\n", sel, done);
        fflush(stderr);
    }
    files_reload();
}

static void files_empty_trash(void) {
    /* Walk the trash folder itself instead of the visible list (0.1.0-beta.14):
     * the list stops at UI_FILE_MAX entries, so emptying a big trash used to
     * leave the rest behind and still say it was emptied. */
    int total = 0, seen = 0, removed = 0, failed = 0;
    char first_err[200] = "";
    char ename[UI_FILE_NAME] = "";
    DIR *d = opendir(fl_path);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) != NULL)
            if (de->d_name[0] != '.') total++;
        closedir(d);
    }
    d = opendir(fl_path);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) != NULL) {
            if (de->d_name[0] == '.') continue;
            char src[700];
            if (ui_path_join_rel(fl_path, de->d_name, src, sizeof(src)) != 0) {
                failed++;
                if (!first_err[0]) { fl_copy(first_err, sizeof(first_err), "Der Name ist zu lang."); fl_copy(ename, sizeof(ename), de->d_name); }
                continue;
            }
            fl_progress(++seen, total, "L\u00f6sche", de->d_name);
            if (fl_remove_tree(src, 0) == 0) {
                removed++;
            } else {
                failed++;
                if (!first_err[0]) { fl_copy(first_err, sizeof(first_err), fl_errtext(errno)); fl_copy(ename, sizeof(ename), de->d_name); }
            }
        }
        closedir(d);
    }
    if (removed > 0) fl_trash_meta_prune();
    fprintf(stderr, "valeos: files trash empty n=%d ok=%d failed=%d\n", total, removed, failed);
    fflush(stderr);
    char body[300];
    if (failed > 0 && removed > 0) {
        snprintf(body, sizeof(body), "%d gel\u00f6scht, %d nicht: \"%s\": %s", removed, failed, ename, first_err);
        fl_say("Papierkorb nicht ganz geleert", body, 0);
    } else if (failed > 0) {
        snprintf(body, sizeof(body), "\"%s\": %s", ename, first_err);
        fl_say("Papierkorb nicht ganz geleert", body, 2);
    } else {
        snprintf(body, sizeof(body), "%d %s endg\u00fcltig gel\u00f6scht.", removed,
                 removed == 1 ? "Eintrag wurde" : "Eintr\u00e4ge wurden");
        fl_say("Papierkorb geleert", body, 1);
    }
    files_reload();
}

/* Create a folder and every missing parent folder above it (0.1.0-beta.9).
 * Used when restoring trash entries whose original folders are gone; the
 * caller has already checked that the target lies in a writable area. */
static int fl_mkdir_parents(const char *path) {
    struct stat st;
    if (stat(path, &st) == 0) return S_ISDIR(st.st_mode) ? 0 : -1;
    char up[700];
    fl_copy(up, sizeof(up), path);
    char *sl = strrchr(up, '/');
    if (!sl || sl == up) return -1;
    *sl = 0;
    if (fl_mkdir_parents(up) != 0) return -1;
    if (mkdir(path, 0755) != 0 && errno != EEXIST) return -1;
    return 0;
}

/* Bring entries from the trash back to their original place (0.1.0-beta.8).
 * row >= 0 restores exactly that row (context menu); row < 0 restores the
 * selected rows (action bar button). The original place comes from the trash
 * index. Missing parent folders inside the home tree are created again; an
 * entry that already exists there is not overwritten. */
static void fl_restore_rows(int row) {
    if (!files_in_trash()) return;
    int tried = 0, done = 0, first_err = 0;
    int total = 0;
    for (int i = 0; i < fl_count; i++)
        if (row >= 0 ? i == row : ui_sel_has(&fl_sel, i)) total++;
    char errname[UI_FILE_NAME] = "", errmsg[200] = "";
    char firstrest[UI_FILE_NAME] = "";
    for (int i = 0; i < fl_count; i++) {
        if (row >= 0 ? i != row : !ui_sel_has(&fl_sel, i)) continue;
        tried++;
        fl_progress(tried, total, "Stelle wieder her", fl_entries[i].name);
        const char *name = fl_entries[i].name;
        char orig[FL_TRASH_ORIG];
        long when = 0;
        if (!fl_trash_meta_lookup(name, orig, sizeof(orig), &when) || !orig[0]) {
            if (!first_err) { first_err = 1; fl_copy(errname, sizeof(errname), name); fl_copy(errmsg, sizeof(errmsg), "Der ursprüngliche Ort ist nicht bekannt."); }
            continue;
        }
        char srcp[700];
        if (ui_path_join(files_trash(), name, srcp, sizeof(srcp)) != 0) {
            if (!first_err) { first_err = 1; fl_copy(errname, sizeof(errname), name); fl_copy(errmsg, sizeof(errmsg), "Der Name ist zu lang."); }
            continue;
        }
        const char *base = ui_path_base(orig);
        char parent[700];
        fl_copy(parent, sizeof(parent), orig);
        char *sl = strrchr(parent, '/');
        if (!base[0] || !sl) {
            if (!first_err) { first_err = 1; fl_copy(errname, sizeof(errname), name); fl_copy(errmsg, sizeof(errmsg), "Der Ursprungsort ist ungültig."); }
            continue;
        }
        if (sl == parent) sl[1] = 0; else *sl = 0;
        if (!ui_files_writable(parent)) {
            if (!first_err) { first_err = 1; fl_copy(errname, sizeof(errname), name); fl_copy(errmsg, sizeof(errmsg), "Der ursprüngliche Ordner ist geschützt."); }
            continue;
        }
        struct stat st;
        if (fl_mkdir_parents(parent) != 0) {
            if (!first_err) { first_err = 1; fl_copy(errname, sizeof(errname), name); fl_copy(errmsg, sizeof(errmsg), "Der ursprüngliche Ordner fehlt."); }
            continue;
        }
        if (stat(parent, &st) != 0 || !S_ISDIR(st.st_mode)) {
            if (!first_err) { first_err = 1; fl_copy(errname, sizeof(errname), name); fl_copy(errmsg, sizeof(errmsg), "Der Ursprungsort ist kein Ordner."); }
            continue;
        }
        if (lstat(orig, &st) == 0) {
            if (!first_err) { first_err = 1; fl_copy(errname, sizeof(errname), name); fl_copy(errmsg, sizeof(errmsg), "Am ursprünglichen Ort gibt es den Eintrag schon."); }
            continue;
        }
        int ok = rename(srcp, orig) == 0;
        if (!ok) {
            int e = errno;
            if (e == EXDEV && fl_copy_tree(srcp, orig, 0) == 0 && fl_remove_tree(srcp, 0) == 0) ok = 1;
            else if (!first_err) { first_err = 1; fl_copy(errname, sizeof(errname), name); fl_copy(errmsg, sizeof(errmsg), fl_errtext(e)); }
        }
        if (ok) {
            done++;
            if (!firstrest[0]) fl_copy(firstrest, sizeof(firstrest), name);
            fl_trash_meta_remove(name);
        }
    }
    fprintf(stderr, "valeos: files trash restore n=%d ok=%d\n", tried, done);
    fflush(stderr);
    char body[340];
    if (first_err && done == 0) {
        snprintf(body, sizeof(body), "\"%s\": %s", errname, errmsg);
        fl_say("Wiederherstellen fehlgeschlagen", body, 2);
    } else if (first_err) {
        snprintf(body, sizeof(body), "%d Einträge wiederhergestellt, \"%s\" nicht: %s", done, errname, errmsg);
        fl_say("Teilweise wiederhergestellt", body, 0);
    } else if (done == 1) {
        snprintf(body, sizeof(body), "\"%s\" wurde wiederhergestellt.", firstrest);
        fl_say("Wiederhergestellt", body, 1);
    } else if (done > 1) {
        snprintf(body, sizeof(body), "%d Einträge wurden wiederhergestellt.", done);
        fl_say("Wiederhergestellt", body, 1);
    }
    files_reload();
}

static void files_dialog_ok(void) {
    int mode = fl_dialog_mode;
    if (!mode) return;
    if (mode == 5) { files_dialog_perm_apply(); return; }
    char name[UI_FILE_NAME];
    name[0] = 0;
    if ((mode == 1 || mode == 2 || mode == 6) && fl_input_ta)
        snprintf(name, sizeof(name), "%s", lv_textarea_get_text(fl_input_ta));
    fl_dialog_mode = 0;
    fl_kb_which = 0;
    kb_focus = NULL;
    fl_input_ta = NULL;
    if (mode == 3) { files_delete_selected(); return; }
    if (mode == 4) { files_empty_trash(); return; }
    if (strlen(name) > 99) {
        fl_say("Name zu lang", "Ein Name darf höchstens 99 Zeichen lang sein.", 2);
        files_reload();
        return;
    }
    if (!ui_name_valid(name)) {
        fl_say("Name ungültig", "Bitte einen Namen ohne / eingeben (nicht \".\" oder \"..\").", 2);
        files_reload();
        return;
    }
    if (!fl_write_guard()) { files_reload(); return; }
    char dst[700], body[300];
    char src[700];
    src[0] = 0;
    if (mode == 2) {
        /* A hit of the recursive search carries a relative name
         * ("Projekte/Datei"): the new name stays in that subfolder. */
        if (ui_rename_target(fl_path, fl_pending, name, dst, sizeof(dst)) != 0) {
            fl_say("Name ungültig", "Der Name ist ungültig oder zu lang.", 2);
            files_reload();
            return;
        }
        if (ui_path_join_rel(fl_path, fl_pending, src, sizeof(src)) != 0) {
            fl_say("Fehler", "Der alte Name ist ungültig.", 2);
            files_reload();
            return;
        }
    } else if (ui_path_join(fl_path, name, dst, sizeof(dst)) != 0) {
        fl_say("Name ungültig", "Der Name ist zu lang.", 2);
        files_reload();
        return;
    }
    struct stat st;
    /* Renaming to the unchanged name is not a name clash (0.1.0-beta.10). */
    if (mode == 2 && !strcmp(src, dst)) {
        fl_status[0] = 0;
        files_reload();
        return;
    }
    if (stat(dst, &st) == 0) {
        snprintf(body, sizeof(body), "\"%s\" gibt es hier schon.", name);
        fl_say("Schon vorhanden", body, 2);
        files_reload();
        return;
    }
    if (mode == 1) {
        if (mkdir(dst, 0755) == 0) {
            snprintf(body, sizeof(body), "\"%s\" wurde angelegt.", name);
            fl_say("Ordner angelegt", body, 1);
        } else {
            snprintf(body, sizeof(body), "\"%s\" konnte nicht angelegt werden: %s", name, fl_errtext(errno));
            fl_say("Anlegen fehlgeschlagen", body, 2);
        }
    } else if (mode == 6) {
        int fd = open(dst, O_WRONLY | O_CREAT | O_EXCL, 0644);
        int e = errno;
        if (fd >= 0) {
            close(fd);
            snprintf(body, sizeof(body), "\"%s\" wurde angelegt.", name);
            fl_say("Datei angelegt", body, 1);
        } else {
            snprintf(body, sizeof(body), "\"%s\" konnte nicht angelegt werden: %s", name, fl_errtext(e));
            fl_say("Anlegen fehlgeschlagen", body, 2);
        }
    } else {
        if (rename(src, dst) == 0) {
            snprintf(body, sizeof(body), "\"%s\" heißt jetzt \"%s\".", fl_pending, name);
            fl_say("Umbenannt", body, 1);
        } else {
            snprintf(body, sizeof(body), "\"%s\" konnte nicht umbenannt werden: %s", fl_pending, fl_errtext(errno));
            fl_say("Umbenennen fehlgeschlagen", body, 2);
        }
    }
    files_reload();
}

/* Paste every entry in the clipboard. Failed entries stay on the clipboard
 * when cutting, so nothing is lost silently. */
static void files_paste(void) {
    if (!fl_write_guard()) { fl_redraw(); return; }
    int cut = fl_clip_cut;
    int done = 0, failed = 0, left = 0, undo_n = 0;
    int canceled = 0, stop_at = -1;
    char err[240];
    char one[240];
    static char keep[FL_CLIP_MAX][700];
    static char undo_from[FL_UNDO_MAX][700];
    static char undo_to[FL_UNDO_MAX][700];
    err[0] = 0;
    one[0] = 0;
    fl_op_canceled = 0;
    for (int k = 0; k < fl_clip_n; k++) {
        /* Esc cancels the operation before the next entry (0.1.0-beta.10). */
        if (ui_cancel_poll()) { canceled = 1; stop_at = k; break; }
        const char *srcp = fl_clip[k];
        const char *base = ui_path_base(srcp);
        fl_progress(k + 1, fl_clip_n, cut ? "Verschiebe" : "Kopiere", base);
        char dst[700];
        const char *why = NULL;
        int moved = 0;
        if (!ui_files_writable(srcp)) why = "Geschützter Ordner";
        else if (!base[0] || ui_path_join(fl_path, base, dst, sizeof(dst)) != 0) why = "Ungültiger Name";
        else if (!strcmp(srcp, dst)) why = "Liegt schon in diesem Ordner";
        /* Copying a folder into itself or a subfolder is refused too
         * (0.1.0-beta.14): it would recurse into its own new copy. */
        else if (ui_move_into_self(srcp, fl_path))
            why = cut ? "Ein Ordner kann nicht in sich selbst verschoben werden"
                      : "Ein Ordner kann nicht in sich selbst kopiert werden";
        else {
            struct stat st;
            if (lstat(dst, &st) == 0) why = "Existiert hier bereits";
        }
        if (!why) {
            if (cut) {
                int ok = rename(srcp, dst) == 0;
                int e = errno;
                if (!ok && e == EXDEV) {
                    if (fl_copy_tree(srcp, dst, 0) == 0 && fl_remove_tree(srcp, 0) == 0) ok = 1;
                    else e = fl_op_canceled ? EINTR : errno;
                }
                if (ok) moved = 1;
                else if (fl_op_canceled) { fl_remove_tree(dst, 0); canceled = 1; stop_at = k; }
                else if (!err[0]) snprintf(err, sizeof(err), "\"%s\" konnte nicht verschoben werden: %s", base, fl_errtext(e));
            } else if (fl_copy_tree(srcp, dst, 0) == 0) {
                moved = 1;
            } else if (fl_op_canceled) {
                /* Drop the partial copy; the clipboard keeps its entries. */
                fl_remove_tree(dst, 0);
                canceled = 1;
                stop_at = k;
            } else if (!err[0]) {
                snprintf(err, sizeof(err), "\"%s\" konnte nicht kopiert werden: %s", base, fl_errtext(errno));
            }
        }
        if (moved) {
            done++;
            if (!one[0]) snprintf(one, sizeof(one), "\"%s\"", base);
            if (undo_n < FL_UNDO_MAX) {
                fl_copy(undo_from[undo_n], sizeof(undo_from[0]), srcp);
                fl_copy(undo_to[undo_n], sizeof(undo_to[0]), dst);
                undo_n++;
            }
        } else {
            failed++;
            if (!err[0]) snprintf(err, sizeof(err), "%s: \"%s\"", why ? why : "Fehler", base);
            if (cut && left < FL_CLIP_MAX) {
                fl_copy(keep[left], sizeof(keep[0]), srcp);
                left++;
            }
        }
    }
    if (undo_n > 0) fl_undo_push(F, cut ? 0 : 1, undo_from, undo_to, undo_n);
    char body[340];
    if (cut) {
        /* Entries not handled yet when Esc cancelled stay on the clipboard. */
        if (canceled) {
            for (int k = stop_at; k >= 0 && k < fl_clip_n && left < FL_CLIP_MAX; k++)
                fl_copy(keep[left++], sizeof(keep[0]), fl_clip[k]);
        }
        for (int k = 0; k < left; k++) fl_copy(fl_clip[k], sizeof(fl_clip[0]), keep[k]);
        fl_clip_n = left;
        if (left == 0) fl_clip_cut = 0;
    }
    if (canceled) {
        if (done == 0)
            snprintf(body, sizeof(body), "Mit Esc abgebrochen, nichts wurde %s.", cut ? "verschoben" : "kopiert");
        else
            snprintf(body, sizeof(body), "Mit Esc abgebrochen, %d %s %s.", done,
                     done == 1 ? "Eintrag wurde" : "Einträge wurden", cut ? "verschoben" : "kopiert");
        fl_say(cut ? "Verschieben abgebrochen" : "Kopieren abgebrochen", body, 0);
        fprintf(stderr, "valeos: files paste cancel cut=%d done=%d\n", cut, done);
        fflush(stderr);
        files_reload();
        return;
    }
    if (failed == 0) {
        if (done == 1) snprintf(body, sizeof(body), "%s wurde hierher %s.", one, cut ? "verschoben" : "kopiert");
        else snprintf(body, sizeof(body), "%d Einträge wurden hierher %s.", done, cut ? "verschoben" : "kopiert");
        if (done > undo_n)
            snprintf(body + strlen(body), sizeof(body) - strlen(body),
                     " Strg+Z nimmt die ersten %d zurück.", undo_n);
        fl_say(cut ? "Verschoben" : "Kopiert", body, 1);
    } else if (done > 0) {
        snprintf(body, sizeof(body), "%d %s, %d nicht: %s", done, cut ? "verschoben" : "kopiert", failed, err);
        fl_say(cut ? "Teilweise verschoben" : "Teilweise kopiert", body, 0);
    } else {
        fl_say(cut ? "Verschieben fehlgeschlagen" : "Kopieren fehlgeschlagen", err, 2);
    }
    files_reload();
}

/* ---------- right-click menu inside the list ---------- */
static void files_ctx_action(int action, int wid) {
    files_ctx_use_window(wid);
    int row = fl_ctx_row;
    fl_ctx_row = -1;
    if (action == CTX_FILE_OPEN) {
        if (row >= 0 && row < fl_count) files_open_row(row);
    } else if (action == CTX_FILE_RESTORE) fl_restore_rows(row);
    else if (action == CTX_FILE_RENAME) fl_do_rename();
    else if (action == CTX_FILE_COPY) fl_do_copy_or_cut(0);
    else if (action == CTX_FILE_CUT) fl_do_copy_or_cut(1);
    else if (action == CTX_FILE_PASTE) fl_do_paste();
    else if (action == CTX_FILE_DELETE) fl_do_delete();
    else if (action == CTX_FILE_EMPTY) fl_do_empty();
    else if (action == CTX_FILE_NEW) fl_do_new();
    else if (action == CTX_FILE_NEWFILE) fl_do_new_file();
    else if (action == CTX_FILE_REFRESH) fl_do_refresh();
    else if (action == CTX_FILE_UNDO) files_undo();
}

/* Called from the pointer handler for a right button press. Returns 1 when
 * the Files window handled it (its own menu opened or swallowed). The window
 * is the topmost Files window under the pointer, not simply the active one:
 * a right click on the other Files window focuses it and opens its menu. */
static int files_right_click(int px, int py) {
    int wid = ui_wm_top_at(&wm, px, py);
    if (wid != WIN_FILES && wid != WIN_FILES2) return 0;
    if (!wins[wid].content) return 0;
    int ck = files_ctx_of_window(wid);
    if (ck < 0) return 0;
    if (wm.active != wid) focus_window(wid);
    F = &flw[ck];
    if (fl_view != 0 || fl_dialog_mode != 0) {
        if (context_is_open) context_close();
        return 1;
    }
    UiRect r = wm.w[wid].cur;
    int lx = px - r.x;
    int ly = py - r.y - TITLE_H;
    if (lx < FL_SIDE_W + 8 || lx >= r.w - 14 || ly < FL_LIST_Y || ly >= r.h - TITLE_H - FL_BAR_H - FL_TAB_H - 4) return 0;
    int idx = -1;
    if (fl_list) {
        int sy = (int)lv_obj_get_scroll_y(fl_list);
        int rel = ly - FL_LIST_Y + sy;
        int row = rel / FL_ROW_H;
        if (row >= 0 && row < fl_count && rel - row * FL_ROW_H < FL_ROW_H - 2) idx = row;
    }
    if (context_is_open) context_close();
    ctx_win_id = wid;
    fl_ctx_row = idx;
    if (idx >= 0) {
        if (!ui_sel_has(&fl_sel, idx)) {
            ui_sel_click(&fl_sel, idx, 0, 0);
            files_sel_update();
        }
        if (files_in_trash()) {
            const int acts[4] = { CTX_FILE_OPEN, CTX_FILE_RESTORE, CTX_FILE_DELETE, CTX_FILE_UNDO };
            const char *labs[4] = { "Öffnen", "Wiederherstellen", "Endgültig löschen", "Rückgängig" };
            context_popup(px, py, acts, labs, 4);
        } else {
            const int acts[7] = { CTX_FILE_OPEN, CTX_FILE_RENAME, CTX_FILE_COPY, CTX_FILE_CUT, CTX_FILE_PASTE, CTX_FILE_DELETE, CTX_FILE_UNDO };
            const char *labs[7] = { "Öffnen", "Umbenennen", "Kopieren", "Ausschneiden", "Einfügen", "Löschen", "Rückgängig" };
            context_popup(px, py, acts, labs, 7);
        }
    } else if (files_in_trash()) {
        const int acts[3] = { CTX_FILE_REFRESH, CTX_FILE_EMPTY, CTX_FILE_UNDO };
        const char *labs[3] = { "Aktualisieren", "Papierkorb leeren", "Rückgängig" };
        context_popup(px, py, acts, labs, 3);
    } else {
        const int acts[5] = { CTX_FILE_REFRESH, CTX_FILE_NEW, CTX_FILE_NEWFILE, CTX_FILE_PASTE, CTX_FILE_UNDO };
        const char *labs[5] = { "Aktualisieren", "Neuer Ordner", "Neue Datei", "Einfügen", "Rückgängig" };
        context_popup(px, py, acts, labs, 5);
    }
    return 1;
}
