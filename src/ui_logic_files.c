/* Files app logic: sorting, path handling, search, selection, trash names,
 * text clipping and image decoding (PPM/BMP/PNG). Pure C, no LVGL
 * or OS UI dependencies; compiled together with ui_logic.c. */
#include "ui_logic.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Fold one character of a UTF-8 string to a lowercase ASCII letter. German
 * umlauts and sharp s fold to a/o/u/s; middle dot is skipped; *out is 0 when
 * the character has no ASCII equivalent. Returns the next position. */
static const char *fold_next(const char *s, char *out) {
    unsigned char c = (unsigned char)*s;
    if (c == 0) { *out = 0; return s; }
    if (c == 0xC2 && (unsigned char)s[1] == 0xB7) { *out = 0; return s + 2; }
    if (c == 0xC3) {
        switch ((unsigned char)s[1]) {
            case 0xA4: case 0x84: *out = 'a'; return s + 2; /* ä Ä */
            case 0xB6: case 0x96: *out = 'o'; return s + 2; /* ö Ö */
            case 0xBC: case 0x9C: *out = 'u'; return s + 2; /* ü Ü */
            case 0x9F: *out = 's'; return s + 2;           /* ß */
            default: *out = 0; return s + ((unsigned char)s[1] ? 2 : 1);
        }
    }
    *out = (char)tolower(c);
    return s + 1;
}

/* ---------- files app (0.5.2) ---------- */

void ui_perm_format(unsigned mode, char out[10]) {
    if (!out) return;
    static const char rwx[] = "rwx";
    for (int i = 0; i < 9; i++) {
        unsigned bit = 1u << (8 - i);
        out[i] = (mode & bit) ? rwx[i % 3] : '-';
    }
    out[9] = 0;
}

int ui_perm_parse(const char *text, unsigned *mode) {
    if (!text || !mode) return -1;
    while (*text == ' ' || *text == '\t') text++;
    size_t n = 0;
    unsigned v = 0;
    while (text[n] >= '0' && text[n] <= '7') {
        if (n >= 4) return -1;
        v = (v << 3) | (unsigned)(text[n] - '0');
        n++;
    }
    while (text[n] == ' ' || text[n] == '\t' || text[n] == '\n' || text[n] == '\r') n++;
    if (text[n] || n == 0) return -1;
    if (v > 07777) return -1;
    *mode = v;
    return 0;
}

int ui_id_parse(const char *text, unsigned *id) {
    if (!text || !id) return -1;
    while (*text == ' ' || *text == '\t') text++;
    if (!*text) return -1;
    char *end = NULL;
    unsigned long v = strtoul(text, &end, 10);
    if (end == text) return -1;
    while (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r') end++;
    if (*end || v > 4294967295UL) return -1;
    *id = (unsigned)v;
    return 0;
}


/* Fold a string to lowercase ASCII for name comparison: umlauts fold to
 * a/o/u, sharp s to "ss", the middle dot is skipped. */
static void files_fold(const char *s, char *out, size_t n) {
    size_t o = 0;
    if (!out || n == 0) return;
    out[0] = 0;
    for (const char *p = s ? s : ""; *p && o + 2 < n;) {
        if ((unsigned char)p[0] == 0xC3 && (unsigned char)p[1] == 0x9F) {
            out[o++] = 's'; out[o++] = 's'; p += 2; continue;
        }
        char c;
        const char *nx = fold_next(p, &c);
        if (c) out[o++] = c;
        p = (nx > p) ? nx : p + 1;
    }
    out[o] = 0;
}

static int files_name_cmp(const char *a, const char *b) {
    char fa[512], fb[512];
    files_fold(a, fa, sizeof(fa));
    files_fold(b, fb, sizeof(fb));
    int c = strcmp(fa, fb);
    if (c == 0) c = strcmp(a ? a : "", b ? b : "");
    return c;
}

int ui_files_matches(const char *text, const char *query) {
    if (!text) return 0;
    if (!query) query = "";
    char fq[512];
    files_fold(query, fq, sizeof(fq));
    if (!fq[0]) return 1;
    char ft[512];
    files_fold(text, ft, sizeof(ft));
    return strstr(ft, fq) != NULL;
}

static int files_cmp(const UiFileEntry *a, const UiFileEntry *b, int key, int desc) {
    if (a->is_dir != b->is_dir) return a->is_dir ? -1 : 1; /* folders first */
    int c = 0;
    if (key == UI_SORT_SIZE) c = (a->size > b->size) - (a->size < b->size);
    else if (key == UI_SORT_DATE) c = (a->mtime > b->mtime) - (a->mtime < b->mtime);
    else c = files_name_cmp(a->name, b->name);
    if (desc) c = -c;
    if (c == 0 && key != UI_SORT_NAME) c = files_name_cmp(a->name, b->name);
    return c;
}

int ui_files_sort(UiFileEntry *e, int n, int key, int desc) {
    if (!e || n < 2) return 0;
    /* Insertion sort: stable, no qsort callback state, n is at most UI_FILE_MAX. */
    for (int i = 1; i < n; i++) {
        UiFileEntry tmp = e[i];
        int j = i - 1;
        while (j >= 0 && files_cmp(&e[j], &tmp, key, desc) > 0) {
            e[j + 1] = e[j];
            j--;
        }
        e[j + 1] = tmp;
    }
    return 0;
}

void ui_files_size(long long bytes, char *out, size_t n) {
    if (!out || n == 0) return;
    if (bytes < 0) { snprintf(out, n, "0 B"); return; }
    static const char *const units[5] = { "B", "KiB", "MiB", "GiB", "TiB" };
    if (bytes < 1024) { snprintf(out, n, "%lld B", bytes); return; }
    double v = (double)bytes;
    int u = 0;
    while (v >= 1024.0 && u < 4) { v /= 1024.0; u++; }
    long long tenths = (long long)(v * 10.0 + 0.5);
    snprintf(out, n, "%lld,%lld %s", tenths / 10, tenths % 10, units[u]);
}

void ui_files_time(long mtime, char *out, size_t n) {
    if (!out || n == 0) return;
    time_t t = (time_t)mtime;
    struct tm tm;
    if (!localtime_r(&t, &tm) || strftime(out, n, "%d.%m.%Y %H:%M", &tm) == 0)
        snprintf(out, n, "--.--.---- --:--");
}

int ui_files_filter(const UiFileEntry *in, int n, const char *query, int recursive,
                    UiFileEntry *out, int max) {
    int kept = 0;
    if (!in || !out || max <= 0) return 0;
    for (int i = 0; i < n && kept < max; i++) {
        /* In a recursive listing the entry carries a relative path; the base
         * name is its tail, so matching the full path covers both. A plain
         * listing only searches its own plain names (never a path). */
        if (!recursive && strchr(in[i].name, '/')) continue;
        if (!ui_files_matches(in[i].name, query)) continue;
        out[kept++] = in[i];
    }
    return kept;
}

int ui_path_normalize(const char *in, char *out, size_t n) {
    if (!in || !out || n == 0 || in[0] != '/') return -1;
    char tmp[1024];
    size_t tl = 0;
    tmp[0] = 0;
    const char *p = in;
    while (*p) {
        while (*p == '/') p++;
        if (!*p) break;
        const char *s = p;
        while (*p && *p != '/') p++;
        size_t len = (size_t)(p - s);
        if (len == 1 && s[0] == '.') continue;
        if (len == 2 && s[0] == '.' && s[1] == '.') {
            while (tl > 0 && tmp[tl - 1] != '/') tl--;
            if (tl > 0) tl--;
            tmp[tl] = 0;
            continue;
        }
        if (tl + 1 + len >= sizeof(tmp)) return -1;
        tmp[tl++] = '/';
        memcpy(tmp + tl, s, len);
        tl += len;
        tmp[tl] = 0;
    }
    if (tl == 0) {
        if (n < 2) return -1;
        out[0] = '/'; out[1] = 0;
        return 0;
    }
    if (tl + 1 > n) return -1;
    memcpy(out, tmp, tl + 1);
    return 0;
}

int ui_name_valid(const char *name) {
    if (!name || !name[0]) return 0;
    if (!strcmp(name, ".") || !strcmp(name, "..")) return 0;
    size_t len = 0;
    for (const unsigned char *p = (const unsigned char *)name; *p; p++, len++) {
        if (*p == '/' || *p < 0x20 || *p == 0x7f) return 0;
        if (len >= 100) return 0;
    }
    return 1;
}

int ui_path_join(const char *dir, const char *name, char *out, size_t n) {
    if (!dir || !out || n == 0 || !ui_name_valid(name)) return -1;
    char base[1024];
    if (ui_path_normalize(dir, base, sizeof(base)) != 0) return -1;
    int w;
    if (!strcmp(base, "/")) w = snprintf(out, n, "/%s", name);
    else w = snprintf(out, n, "%s/%s", base, name);
    return (w > 0 && (size_t)w < n) ? 0 : -1;
}

static int path_under(const char *path, const char *root);

int ui_path_join_rel(const char *dir, const char *rel, char *out, size_t n) {
    if (!dir || !rel || !out || n == 0 || !rel[0]) return -1;
    char base[1024];
    if (ui_path_normalize(dir, base, sizeof(base)) != 0) return -1;
    /* Split rel into segments; each one must be a plain valid name. */
    const char *p = rel;
    while (*p) {
        const char *sl = strchr(p, '/');
        size_t len = sl ? (size_t)(sl - p) : strlen(p);
        if (len == 0 || len >= 128) return -1;
        char seg[128];
        memcpy(seg, p, len);
        seg[len] = 0;
        if (!ui_name_valid(seg)) return -1;
        p += len;
        while (*p == '/') p++;
    }
    char path[1024];
    int w = !strcmp(base, "/") ? snprintf(path, sizeof(path), "/%s", rel)
                                : snprintf(path, sizeof(path), "%s/%s", base, rel);
    if (w < 0 || (size_t)w >= sizeof(path)) return -1;
    char norm[1024];
    if (ui_path_normalize(path, norm, sizeof(norm)) != 0) return -1;
    if (strcmp(base, "/") != 0 && !path_under(norm, base)) return -1;
    if (strlen(norm) + 1 > n) return -1;
    memcpy(out, norm, strlen(norm) + 1);
    return 0;
}

int ui_rename_target(const char *dir, const char *old_name, const char *new_name, char *out, size_t n) {
    if (!dir || !old_name || !new_name || !out || n == 0 || !ui_name_valid(new_name)) return -1;
    char path[1024];
    if (ui_path_join_rel(dir, old_name, path, sizeof(path)) != 0) return -1;
    char *sl = strrchr(path, '/');
    if (!sl) return -1;
    size_t dlen = (size_t)(sl - path);
    size_t nlen = strlen(new_name);
    if (dlen + 1 + nlen + 1 > n) return -1;
    memcpy(out, path, dlen + 1);
    memcpy(out + dlen + 1, new_name, nlen + 1);
    return 0;
}

void ui_path_parent(const char *path, char *out, size_t n) {
    if (!out || n == 0) return;
    char tmp[1024];
    if (!path || ui_path_normalize(path, tmp, sizeof(tmp)) != 0) {
        snprintf(out, n, "/");
        return;
    }
    char *sl = strrchr(tmp, '/');
    if (!sl || sl == tmp) {
        snprintf(out, n, "/");
        return;
    }
    *sl = 0;
    if (strlen(tmp) + 1 > n) { snprintf(out, n, "/"); return; }
    memcpy(out, tmp, strlen(tmp) + 1);
}

const char *ui_path_base(const char *path) {
    if (!path || !path[0]) return "";
    size_t len = strlen(path);
    while (len > 1 && path[len - 1] == '/') len--;
    if (len == 1 && path[0] == '/') return "";
    size_t i = len;
    while (i > 0 && path[i - 1] != '/') i--;
    return path + i;
}

/* 1 when path equals root or lies below it (root without trailing slash). */
static int path_under(const char *path, const char *root) {
    size_t rl = strlen(root);
    if (strncmp(path, root, rl) != 0) return 0;
    return path[rl] == 0 || path[rl] == '/';
}

int ui_files_writable(const char *path) {
    char tmp[1024];
    if (!path || ui_path_normalize(path, tmp, sizeof(tmp)) != 0) return 0;
    static const char *const roots[] = { "/home", "/root", "/tmp", "/var/tmp", "/srv", "/mnt", "/media", "/run/media" };
    for (size_t i = 0; i < sizeof(roots) / sizeof(roots[0]); i++) {
        if (path_under(tmp, roots[i])) return 1;
    }
    return 0;
}

int ui_files_readable(const char *path) {
    char tmp[1024];
    if (!path || ui_path_normalize(path, tmp, sizeof(tmp)) != 0) return 0;
    if (path_under(tmp, "/proc") || path_under(tmp, "/sys") || path_under(tmp, "/dev")) return 0;
    if (path_under(tmp, "/run") && !path_under(tmp, "/run/media")) return 0;
    return 1;
}

void ui_sel_clear(UiSelection *s, int n) {
    if (!s) return;
    if (n < 0) n = 0;
    if (n > UI_SEL_MAX) n = UI_SEL_MAX;
    s->n = n;
    s->anchor = -1;
    memset(s->on, 0, sizeof(s->on));
}

void ui_sel_click(UiSelection *s, int idx, int ctrl, int shift) {
    if (!s || s->n > UI_SEL_MAX || idx < 0 || idx >= s->n) return;
    if (shift) {
        int valid = s->anchor >= 0 && s->anchor < s->n;
        int a = valid ? s->anchor : idx;
        if (!ctrl) memset(s->on, 0, sizeof(s->on));
        int lo = a < idx ? a : idx, hi = a > idx ? a : idx;
        for (int i = lo; i <= hi; i++) s->on[i] = 1;
        if (!valid) s->anchor = idx;
        return;
    }
    if (ctrl) {
        s->on[idx] = s->on[idx] ? 0 : 1;
        s->anchor = idx;
        return;
    }
    memset(s->on, 0, sizeof(s->on));
    s->on[idx] = 1;
    s->anchor = idx;
}

int ui_sel_count(const UiSelection *s) {
    if (!s) return 0;
    int n = s->n > UI_SEL_MAX ? UI_SEL_MAX : s->n;
    int c = 0;
    for (int i = 0; i < n; i++) if (s->on[i]) c++;
    return c;
}

int ui_sel_has(const UiSelection *s, int idx) {
    if (!s || idx < 0 || idx >= s->n || idx >= UI_SEL_MAX) return 0;
    return s->on[idx] ? 1 : 0;
}

void ui_sel_select_all(UiSelection *s) {
    if (!s) return;
    int n = s->n > UI_SEL_MAX ? UI_SEL_MAX : s->n;
    if (n < 0) n = 0;
    memset(s->on, 0, sizeof(s->on));
    for (int i = 0; i < n; i++) s->on[i] = 1;
    s->anchor = n > 0 ? 0 : -1;
}

int ui_kb_step(int cur, int n, int act) {
    if (n <= 0) return -1;
    int last = n - 1;
    if (cur >= n) cur = last;
    switch (act) {
        case UI_KBD_UP: return cur < 0 ? last : (cur > 0 ? cur - 1 : 0);
        case UI_KBD_DOWN: return cur < 0 ? 0 : (cur < last ? cur + 1 : last);
        case UI_KBD_HOME: return 0;
        case UI_KBD_END: return last;
        default: return cur < 0 ? 0 : cur;
    }
}

int ui_sel_remap(UiSelection *s, const UiFileEntry *old_e, int old_n,
                 const UiFileEntry *new_e, int new_n) {
    if (!s) return 0;
    if (old_n < 0) old_n = 0;
    if (old_n > UI_SEL_MAX) old_n = UI_SEL_MAX;
    if (new_n < 0) new_n = 0;
    if (new_n > UI_SEL_MAX) new_n = UI_SEL_MAX;
    unsigned char next[UI_SEL_MAX];
    unsigned char used[UI_SEL_MAX];
    memset(next, 0, sizeof(next));
    memset(used, 0, sizeof(used));
    int anchor = -1;
    for (int i = 0; i < new_n && new_e; i++) {
        for (int j = 0; j < old_n && old_e; j++) {
            if (!ui_sel_has(s, j) || used[j]) continue;
            if (strcmp(old_e[j].name, new_e[i].name) != 0) continue;
            next[i] = 1;
            used[j] = 1;
            break;
        }
    }
    if (s->anchor >= 0 && s->anchor < old_n && old_e && new_e) {
        for (int i = 0; i < new_n; i++) {
            if (strcmp(old_e[s->anchor].name, new_e[i].name) == 0) { anchor = i; break; }
        }
    }
    s->n = new_n;
    s->anchor = anchor;
    memset(s->on, 0, sizeof(s->on));
    for (int i = 0; i < new_n; i++) s->on[i] = next[i];
    return ui_sel_count(s);
}

int ui_move_into_self(const char *src_dir, const char *dst_dir) {
    char s[1024], d[1024];
    if (!src_dir || !dst_dir) return 0;
    if (ui_path_normalize(src_dir, s, sizeof(s)) != 0) return 0;
    if (ui_path_normalize(dst_dir, d, sizeof(d)) != 0) return 0;
    if (s[0] == '/' && s[1] == 0) return 1; /* every folder is below the root */
    return path_under(d, s);
}

void ui_trash_name(const char *name, const char *const *taken, int ntaken, char *out, size_t n) {
    if (!out || n == 0) return;
    if (!name || !name[0]) name = "datei";
    char stem[UI_FILE_NAME];
    char ext[32];
    const char *dot = strrchr(name, '.');
    if (dot && dot != name && strlen(dot) <= 20) {
        size_t sl = (size_t)(dot - name);
        if (sl >= sizeof(stem)) sl = sizeof(stem) - 1;
        memcpy(stem, name, sl);
        stem[sl] = 0;
        snprintf(ext, sizeof(ext), "%s", dot);
    } else {
        snprintf(stem, sizeof(stem), "%s", name);
        ext[0] = 0;
    }
    for (int k = 1; k < 1000; k++) {
        char suffix[48];
        if (k == 1) snprintf(suffix, sizeof(suffix), "%s", ext);
        else snprintf(suffix, sizeof(suffix), " (%d)%s", k, ext);
        size_t sl = strlen(suffix);
        char cand[UI_FILE_NAME + 64];
        size_t room = sizeof(cand) - 1;
        size_t avail = n - 1 < room ? n - 1 : room;
        size_t keep = strlen(stem);
        if (keep + sl > avail) keep = avail > sl ? avail - sl : 0;
        memcpy(cand, stem, keep);
        cand[keep] = 0;
        strncat(cand, suffix, sizeof(cand) - strlen(cand) - 1);
        if (strlen(cand) > avail) cand[avail] = 0;
        int clash = 0;
        for (int i = 0; i < ntaken; i++) {
            if (taken && taken[i] && !strcmp(taken[i], cand)) { clash = 1; break; }
        }
        if (clash) continue;
        memcpy(out, cand, strlen(cand) + 1);
        return;
    }
    snprintf(out, n, "datei");
}

/* Copy a field into a metadata record: tabs and line breaks become spaces. */
static size_t trash_meta_put(char *out, size_t room, const char *s) {
    size_t k = 0;
    if (!s) return 0;
    for (; s[k] && k < room; k++) out[k] = (s[k] == '\t' || s[k] == '\n' || s[k] == '\r') ? ' ' : s[k];
    return k;
}

int ui_trash_meta_format(const char *name, const char *orig, long when, char *out, size_t n) {
    if (!name || !name[0] || !out || n == 0) return -1;
    size_t pos = 0;
    pos += trash_meta_put(out + pos, n - 1 - pos, name);
    if (pos + 2 >= n) return -1;
    out[pos++] = '\t';
    pos += trash_meta_put(out + pos, n - 1 - pos, orig ? orig : "");
    if (pos + 2 >= n) return -1;
    out[pos++] = '\t';
    int w = snprintf(out + pos, n - pos, "%ld", when > 0 ? when : 0L);
    if (w < 0 || pos + (size_t)w >= n) return -1;
    return 0;
}

int ui_trash_meta_split(const char *line, char *name, size_t nn, char *orig, size_t no, long *when) {
    if (name && nn) name[0] = 0;
    if (orig && no) orig[0] = 0;
    if (when) *when = 0;
    if (!line || !name || nn == 0) return -1;
    while (*line == ' ' || *line == '\r' || *line == '\n') line++;
    if (!*line) return -1;
    const char *t1 = strchr(line, '\t');
    const char *nend = t1 ? t1 : line + strlen(line);
    size_t nl = (size_t)(nend - line);
    while (nl && (line[nl - 1] == '\r' || line[nl - 1] == '\n')) nl--;
    if (nl == 0) return -1;
    if (nl >= nn) nl = nn - 1;
    memcpy(name, line, nl);
    name[nl] = 0;
    if (!t1) return 0;
    const char *o = t1 + 1;
    const char *t2 = strchr(o, '\t');
    const char *oend = t2 ? t2 : o + strlen(o);
    size_t ol = (size_t)(oend - o);
    while (ol && (o[ol - 1] == '\r' || o[ol - 1] == '\n')) ol--;
    if (orig && no) {
        if (ol >= no) ol = no - 1;
        memcpy(orig, o, ol);
        orig[ol] = 0;
    }
    if (t2 && when) {
        long v = 0;
        int any = 0, bad = 0;
        for (const char *p = t2 + 1; *p && *p != '\t' && *p != '\r' && *p != '\n'; p++) {
            if (*p < '0' || *p > '9') { bad = 1; break; }
            any = 1;
            if (v < 100000000000L) v = v * 10 + (*p - '0');
        }
        *when = (any && !bad) ? v : 0;
    }
    return 0;
}

void ui_trash_perm_text(const char *name, int count, char *title, size_t tn, char *msg, size_t mn) {
    if (title && tn) title[0] = 0;
    if (msg && mn) msg[0] = 0;
    int one = name && name[0] && count <= 1;
    if (title && tn) snprintf(title, tn, "%s", "Endgültig löschen");
    if (!msg || !mn) return;
    if (one) snprintf(msg, mn, "\"%s\" endgültig löschen? Das lässt sich nicht rückgängig machen.", name);
    else {
        int n = count < 1 ? 1 : count;
        snprintf(msg, mn, "%d %s endgültig löschen? Das lässt sich nicht rückgängig machen.", n, n == 1 ? "Eintrag" : "Einträge");
    }
}

int ui_files_is_text(const unsigned char *data, size_t n) {
    if (!data || n == 0) return 1;
    size_t lim = n < 512 ? n : 512;
    size_t nonprint = 0;
    for (size_t i = 0; i < lim; i++) {
        unsigned char c = data[i];
        if (c == 0) return 0;
        if (c == '\t' || c == '\n' || c == '\r') continue;
        if (c < 0x20 || c == 0x7f) nonprint++;
    }
    return nonprint * 100 <= lim * 30;
}

void ui_text_clip(const char *data, size_t n, char *out, size_t out_size, size_t max_bytes,
                  int *truncated) {
    if (truncated) *truncated = 0;
    if (!out || out_size == 0) return;
    out[0] = 0;
    if (!data || n == 0) return;
    size_t want = n < max_bytes ? n : max_bytes;
    if (want > out_size - 1) want = out_size - 1;
    size_t cut = want;
    if (cut < n) {
        /* Back off over UTF-8 continuation bytes so no character is split. */
        while (cut > 0 && ((unsigned char)data[cut] & 0xC0) == 0x80) cut--;
    }
    memcpy(out, data, cut);
    out[cut] = 0;
    if (truncated && cut < n) *truncated = 1;
}

void ui_image_free(UiImage *img) {
    if (!img) return;
    free(img->rgb);
    img->rgb = NULL;
    img->w = 0;
    img->h = 0;
}

#define UI_IMG_MAX_PIXELS 16000000LL
#define UI_IMG_MAX_SIDE 8192

/* Skip white space and '#' comments in a PPM header; returns the next token. */
static const char *ppm_token(const char *p, const char *end, long *val) {
    while (p < end) {
        if (*p == '#') { while (p < end && *p != '\n') p++; continue; }
        if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') { p++; continue; }
        break;
    }
    long v = 0;
    int any = 0;
    while (p < end && *p >= '0' && *p <= '9') {
        v = v * 10 + (*p - '0');
        any = 1;
        if (v > 100000000L) return NULL;
        p++;
    }
    if (!any) return NULL;
    *val = v;
    return p;
}

static int decode_ppm(const unsigned char *data, size_t n, UiImage *out) {
    if (n < 8 || data[0] != 'P' || data[1] != '6') return -1;
    const char *p = (const char *)data + 2;
    const char *end = (const char *)data + n;
    if (p >= end || !(*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == '#')) return -1;
    long w = 0, h = 0, maxv = 0;
    p = ppm_token(p, end, &w);
    if (!p) return -1;
    p = ppm_token(p, end, &h);
    if (!p) return -1;
    p = ppm_token(p, end, &maxv);
    if (!p) return -1;
    if (w < 1 || h < 1 || w > UI_IMG_MAX_SIDE || h > UI_IMG_MAX_SIDE) return -1;
    if (maxv < 1 || maxv > 255) return -1;
    if ((long long)w * h > UI_IMG_MAX_PIXELS) return -1;
    if (p >= end || !(*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) return -1;
    p++;
    size_t need = (size_t)w * (size_t)h * 3;
    if ((size_t)(end - p) < need) return -1;
    unsigned char *rgb = malloc(need);
    if (!rgb) return -1;
    if (maxv == 255) {
        memcpy(rgb, p, need);
    } else {
        for (size_t i = 0; i < need; i++) {
            int v = (int)((unsigned char)p[i] * 255L / maxv);
            rgb[i] = (unsigned char)(v > 255 ? 255 : v);
        }
    }
    out->w = (int)w;
    out->h = (int)h;
    out->rgb = rgb;
    return 0;
}

static unsigned long le32(const unsigned char *p) {
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

static long le32s(const unsigned char *p) {
    return (long)(int)(unsigned int)le32(p);
}

static int decode_bmp(const unsigned char *data, size_t n, UiImage *out) {
    if (n < 54 || data[0] != 'B' || data[1] != 'M') return -1;
    unsigned long off = le32(data + 10);
    unsigned long dib = le32(data + 14);
    if (dib < 40) return -1;
    long w = le32s(data + 18), hh = le32s(data + 22);
    unsigned bpp = (unsigned)(data[28] | (data[29] << 8));
    unsigned long comp = le32(data + 30);
    if (w < 1 || hh == 0 || w > UI_IMG_MAX_SIDE || hh < -UI_IMG_MAX_SIDE || hh > UI_IMG_MAX_SIDE) return -1;
    if (bpp != 24 && bpp != 32) return -1;
    if (comp != 0 && !(bpp == 32 && comp == 3)) return -1;
    int h = (int)hh;
    int topdown = h < 0;
    if (topdown) h = -h;
    if ((long long)w * h > UI_IMG_MAX_PIXELS) return -1;
    size_t row = ((size_t)w * bpp + 31) / 32 * 4;
    if (off > n || (size_t)(n - off) < row * (size_t)h) return -1;
    unsigned char *rgb = malloc((size_t)w * (size_t)h * 3);
    if (!rgb) return -1;
    for (int y = 0; y < h; y++) {
        int srcrow = topdown ? y : (h - 1 - y);
        const unsigned char *s = data + off + (size_t)srcrow * row;
        unsigned char *d = rgb + (size_t)y * (size_t)w * 3;
        for (int x = 0; x < w; x++) {
            d[x * 3 + 0] = s[x * (bpp / 8) + 2];
            d[x * 3 + 1] = s[x * (bpp / 8) + 1];
            d[x * 3 + 2] = s[x * (bpp / 8) + 0];
        }
    }
    out->w = (int)w;
    out->h = h;
    out->rgb = rgb;
    return 0;
}

/* ---------- PNG (own DEFLATE decoder, no zlib) ----------
 * Supports 8-bit grey, RGB, palette, grey+alpha and RGBA without interlacing.
 * Chunk CRCs and the zlib check value are not verified; all lengths, Huffman
 * codes and distances are bounds-checked. */
#define UI_PNG_MAX_RAW (24u * 1024u * 1024u)

typedef struct {
    const unsigned char *in;
    size_t len, pos;
    unsigned int bitbuf;
    int bitcnt;
} PngBits;

static int pb_bits(PngBits *b, int need) {
    while (b->bitcnt < need) {
        if (b->pos >= b->len) return -1;
        b->bitbuf |= (unsigned int)b->in[b->pos++] << b->bitcnt;
        b->bitcnt += 8;
    }
    int v = (int)(b->bitbuf & ((1u << need) - 1u));
    b->bitbuf >>= need;
    b->bitcnt -= need;
    return v;
}

typedef struct {
    short count[16];
    short sym[288];
} PngHuff;

static int ph_build(PngHuff *h, const unsigned char *lens, int n) {
    memset(h->count, 0, sizeof(h->count));
    for (int i = 0; i < n; i++) {
        if (lens[i] > 15) return -1;
        h->count[lens[i]]++;
    }
    int left = 1;
    for (int l = 1; l <= 15; l++) {
        left <<= 1;
        left -= h->count[l];
        if (left < 0) return -1;
    }
    short offs[16];
    offs[1] = 0;
    for (int l = 1; l < 15; l++) offs[l + 1] = (short)(offs[l] + h->count[l]);
    for (int i = 0; i < n; i++)
        if (lens[i]) h->sym[offs[lens[i]]++] = (short)i;
    return 0;
}

static int ph_decode(PngBits *b, const PngHuff *h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; len++) {
        int bit = pb_bits(b, 1);
        if (bit < 0) return -1;
        code |= bit;
        int count = h->count[len];
        if (code - count < first) return h->sym[index + (code - first)];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    return -1;
}

/* Read the dynamic Huffman tables of one block (code lengths with repeats). */
static int ph_dynamic(PngBits *b, PngHuff *lh, PngHuff *dh) {
    static const unsigned char order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    int hlit = pb_bits(b, 5), hdist = pb_bits(b, 5), hclen = pb_bits(b, 4);
    if (hlit < 0 || hdist < 0 || hclen < 0) return -1;
    hlit += 257;
    hdist += 1;
    hclen += 4;
    if (hlit > 286 || hdist > 30) return -1;
    unsigned char cl[19];
    memset(cl, 0, sizeof(cl));
    for (int i = 0; i < hclen; i++) {
        int v = pb_bits(b, 3);
        if (v < 0) return -1;
        cl[order[i]] = (unsigned char)v;
    }
    PngHuff ch;
    if (ph_build(&ch, cl, 19) != 0) return -1;
    unsigned char lens[286 + 30];
    int n = 0, total = hlit + hdist;
    while (n < total) {
        int s = ph_decode(b, &ch);
        if (s < 0) return -1;
        if (s < 16) {
            lens[n++] = (unsigned char)s;
            continue;
        }
        int rep, val = 0;
        if (s == 16) {
            if (n == 0) return -1;
            val = lens[n - 1];
            rep = pb_bits(b, 2);
            if (rep < 0) return -1;
            rep += 3;
        } else if (s == 17) {
            rep = pb_bits(b, 3);
            if (rep < 0) return -1;
            rep += 3;
        } else {
            rep = pb_bits(b, 7);
            if (rep < 0) return -1;
            rep += 11;
        }
        if (n + rep > total) return -1;
        while (rep-- > 0) lens[n++] = (unsigned char)val;
    }
    if (ph_build(lh, lens, hlit) != 0) return -1;
    if (ph_build(dh, lens + hlit, hdist) != 0) return -1;
    return 0;
}

static int ph_block(PngBits *b, const PngHuff *lh, const PngHuff *dh,
                    unsigned char *out, size_t cap, size_t *o) {
    static const unsigned short lbase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27,
                                              31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const unsigned char lext[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                            2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static const unsigned short dbase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
                                              193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097,
                                              6145, 8193, 12289, 16385, 24577 };
    static const unsigned char dext[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6,
                                            6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    for (;;) {
        int sym = ph_decode(b, lh);
        if (sym < 0) return -1;
        if (sym < 256) {
            if (*o >= cap) return -1;
            out[(*o)++] = (unsigned char)sym;
            continue;
        }
        if (sym == 256) return 0;
        sym -= 257;
        if (sym >= 29) return -1;
        int e = pb_bits(b, lext[sym]);
        if (e < 0) return -1;
        size_t len = (size_t)lbase[sym] + (size_t)e;
        int ds = ph_decode(b, dh);
        if (ds < 0 || ds >= 30) return -1;
        int de = pb_bits(b, dext[ds]);
        if (de < 0) return -1;
        size_t dist = (size_t)dbase[ds] + (size_t)de;
        if (dist > *o || len > cap - *o) return -1;
        for (size_t i = 0; i < len; i++) {
            out[*o] = out[*o - dist];
            (*o)++;
        }
    }
}

static int png_inflate(const unsigned char *in, size_t n, unsigned char *out, size_t cap, size_t *out_len) {
    PngBits b = { in, n, 0, 0, 0 };
    size_t o = 0;
    int final = 0;
    do {
        final = pb_bits(&b, 1);
        int type = pb_bits(&b, 2);
        if (final < 0 || type < 0) return -1;
        if (type == 0) {
            b.bitbuf = 0;
            b.bitcnt = 0;
            if (b.pos + 4 > b.len) return -1;
            unsigned len = (unsigned)b.in[b.pos] | ((unsigned)b.in[b.pos + 1] << 8);
            unsigned nlen = (unsigned)b.in[b.pos + 2] | ((unsigned)b.in[b.pos + 3] << 8);
            b.pos += 4;
            if ((len ^ 0xffffu) != nlen) return -1;
            if (len > b.len - b.pos || len > cap - o) return -1;
            memcpy(out + o, b.in + b.pos, len);
            b.pos += len;
            o += len;
        } else if (type == 1 || type == 2) {
            PngHuff lh, dh;
            if (type == 1) {
                unsigned char ll[288], dl[32];
                for (int i = 0; i < 144; i++) ll[i] = 8;
                for (int i = 144; i < 256; i++) ll[i] = 9;
                for (int i = 256; i < 280; i++) ll[i] = 7;
                for (int i = 280; i < 288; i++) ll[i] = 8;
                for (int i = 0; i < 32; i++) dl[i] = 5;
                if (ph_build(&lh, ll, 288) != 0 || ph_build(&dh, dl, 32) != 0) return -1;
            } else if (ph_dynamic(&b, &lh, &dh) != 0) {
                return -1;
            }
            if (ph_block(&b, &lh, &dh, out, cap, &o) != 0) return -1;
        } else {
            return -1;
        }
    } while (!final);
    *out_len = o;
    return 0;
}

/* zlib stream wrapper around DEFLATE: header check, no preset dictionary. */
static int png_zlib_inflate(const unsigned char *in, size_t n, unsigned char *out, size_t cap, size_t *out_len) {
    if (n < 6) return -1;
    unsigned cmf = in[0], flg = in[1];
    if ((cmf & 0x0f) != 8 || (cmf >> 4) > 7) return -1;
    if (((cmf << 8) | flg) % 31 != 0) return -1;
    if (flg & 0x20) return -1;
    return png_inflate(in + 2, n - 2, out, cap, out_len);
}

static unsigned long be32(const unsigned char *p) {
    return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) | ((unsigned long)p[2] << 8) | (unsigned long)p[3];
}

static int png_paeth(int a, int b, int c) {
    int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

static int decode_png(const unsigned char *data, size_t n, UiImage *out) {
    static const unsigned char sig[8] = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a };
    if (n < 33 || memcmp(data, sig, 8) != 0) return -1;
    long w = 0, h = 0;
    int ctype = 0, have_ihdr = 0, have_plte = 0, have_iend = 0;
    size_t idat_total = 0, pos = 8;
    unsigned char plte[768];
    while (pos + 12 <= n) {
        unsigned long clen = be32(data + pos);
        if (clen > n - pos - 12) return -1;
        const unsigned char *type = data + pos + 4;
        const unsigned char *cd = data + pos + 8;
        if (!memcmp(type, "IHDR", 4)) {
            if (have_ihdr || clen != 13) return -1;
            w = (long)be32(cd);
            h = (long)be32(cd + 4);
            ctype = cd[9];
            if (cd[8] != 8 || cd[10] != 0 || cd[11] != 0 || cd[12] != 0) return -1;
            if (w < 1 || h < 1 || w > UI_IMG_MAX_SIDE || h > UI_IMG_MAX_SIDE) return -1;
            if ((long long)w * h > UI_IMG_MAX_PIXELS) return -1;
            if (ctype != 0 && ctype != 2 && ctype != 3 && ctype != 4 && ctype != 6) return -1;
            have_ihdr = 1;
        } else if (!memcmp(type, "PLTE", 4)) {
            if (!have_ihdr || clen == 0 || clen > 768 || (clen % 3) != 0) return -1;
            memcpy(plte, cd, clen);
            have_plte = (int)clen / 3;
        } else if (!memcmp(type, "IDAT", 4)) {
            if (!have_ihdr) return -1;
            if (clen > UI_PNG_MAX_RAW - idat_total) return -1;
            idat_total += clen;
        } else if (!memcmp(type, "IEND", 4)) {
            have_iend = 1;
            break;
        }
        pos += 12 + clen;
    }
    if (!have_ihdr || !have_iend || idat_total == 0) return -1;
    if (ctype == 3 && !have_plte) return -1;
    int ch = ctype == 0 ? 1 : (ctype == 2 ? 3 : (ctype == 3 ? 1 : (ctype == 4 ? 2 : 4)));
    size_t row = (size_t)w * (size_t)ch;
    if ((size_t)h > UI_PNG_MAX_RAW / (row + 1)) return -1;
    size_t raw_cap = (row + 1) * (size_t)h;
    unsigned char *z = malloc(idat_total);
    unsigned char *raw = malloc(raw_cap);
    unsigned char *rgb = malloc((size_t)w * (size_t)h * 3);
    if (!z || !raw || !rgb) {
        free(z);
        free(raw);
        free(rgb);
        return -1;
    }
    size_t zi = 0, got = 0;
    pos = 8;
    while (pos + 12 <= n) {
        unsigned long clen = be32(data + pos);
        if (clen > n - pos - 12) break;
        if (!memcmp(data + pos + 4, "IDAT", 4)) {
            memcpy(z + zi, data + pos + 8, clen);
            zi += clen;
        } else if (!memcmp(data + pos + 4, "IEND", 4)) {
            break;
        }
        pos += 12 + clen;
    }
    if (zi != idat_total || png_zlib_inflate(z, zi, raw, raw_cap, &got) != 0 || got != raw_cap) {
        free(z);
        free(raw);
        free(rgb);
        return -1;
    }
    free(z);
    /* Undo the per-row filters (None, Sub, Up, Average, Paeth). */
    for (long y = 0; y < h; y++) {
        unsigned char *r = raw + (size_t)y * (row + 1);
        unsigned char *cur = r + 1;
        const unsigned char *prev = y > 0 ? raw + (size_t)(y - 1) * (row + 1) + 1 : NULL;
        int f = r[0];
        if (f > 4) {
            free(raw);
            free(rgb);
            return -1;
        }
        for (size_t i = 0; i < row; i++) {
            int a = i >= (size_t)ch ? cur[i - (size_t)ch] : 0;
            int b = prev ? prev[i] : 0;
            int c = (prev && i >= (size_t)ch) ? prev[i - (size_t)ch] : 0;
            int v = cur[i];
            if (f == 1) v += a;
            else if (f == 2) v += b;
            else if (f == 3) v += (a + b) / 2;
            else if (f == 4) v += png_paeth(a, b, c);
            cur[i] = (unsigned char)(v & 0xff);
        }
    }
    for (size_t i = 0; i < (size_t)w * (size_t)h; i++) {
        unsigned char *d = rgb + i * 3;
        const unsigned char *s = raw + (i / (size_t)w) * (row + 1) + 1 + (i % (size_t)w) * (size_t)ch;
        if (ctype == 2 || ctype == 6) {
            d[0] = s[0];
            d[1] = s[1];
            d[2] = s[2];
        } else if (ctype == 0 || ctype == 4) {
            d[0] = s[0];
            d[1] = s[0];
            d[2] = s[0];
        } else {
            unsigned idx = s[0];
            if ((int)idx >= have_plte) {
                free(raw);
                free(rgb);
                return -1;
            }
            d[0] = plte[idx * 3];
            d[1] = plte[idx * 3 + 1];
            d[2] = plte[idx * 3 + 2];
        }
    }
    free(raw);
    out->w = (int)w;
    out->h = (int)h;
    out->rgb = rgb;
    return 0;
}

int ui_image_decode(const unsigned char *data, size_t n, UiImage *out) {
    if (!out) return -1;
    out->w = 0;
    out->h = 0;
    out->rgb = NULL;
    if (!data || n < 2) return -1;
    if (data[0] == 'P' && data[1] == '6') return decode_ppm(data, n, out);
    if (n >= 8 && data[0] == 0x89 && data[1] == 'P' && data[2] == 'N' && data[3] == 'G') return decode_png(data, n, out);
    if (data[0] == 'B' && data[1] == 'M') return decode_bmp(data, n, out);
    return -1;
}

int ui_image_fit(const UiImage *src, int max_w, int max_h, UiImage *out) {
    if (!out) return -1;
    out->w = 0;
    out->h = 0;
    out->rgb = NULL;
    if (!src || !src->rgb || src->w < 1 || src->h < 1 || max_w < 1 || max_h < 1) return -1;
    int w = src->w, h = src->h;
    if (w > max_w || h > max_h) {
        if ((long long)w * max_h > (long long)h * max_w) {
            w = max_w;
            h = (int)((long long)src->h * max_w / src->w);
        } else {
            h = max_h;
            w = (int)((long long)src->w * max_h / src->h);
        }
        if (w < 1) w = 1;
        if (h < 1) h = 1;
    }
    unsigned char *rgb = malloc((size_t)w * (size_t)h * 3);
    if (!rgb) return -1;
    for (int y = 0; y < h; y++) {
        int sy = (int)((long long)y * src->h / h);
        for (int x = 0; x < w; x++) {
            int sx = (int)((long long)x * src->w / w);
            memcpy(rgb + ((size_t)y * (size_t)w + (size_t)x) * 3,
                   src->rgb + ((size_t)sy * (size_t)src->w + (size_t)sx) * 3, 3);
        }
    }
    out->w = w;
    out->h = h;
    out->rgb = rgb;
    return 0;
}

int ui_dnd_plan(const char *src_dir, const char *dst_dir, int copy, char *out_dir, size_t n) {
    char s[1024], d[1024];
    if (!src_dir || !dst_dir || !out_dir || n == 0) return -1;
    if (ui_path_normalize(src_dir, s, sizeof(s)) != 0) return -1;
    if (ui_path_normalize(dst_dir, d, sizeof(d)) != 0) return -1;
    if (strlen(d) + 1 > n) return -1;
    memcpy(out_dir, d, strlen(d) + 1);
    if (!strcmp(s, d)) return 0;
    return copy ? 2 : 1;
}

/* ---------- 0.1.0-beta.8 helpers ---------- */

int ui_trash_size_text(int count, long long bytes, char *out, size_t n) {
    if (!out || n == 0) return -1;
    out[0] = 0;
    if (count <= 0) {
        snprintf(out, n, "Papierkorb leer");
        return 0;
    }
    if (bytes < 0) bytes = 0;
    char sz[32];
    ui_files_size(bytes, sz, sizeof(sz));
    snprintf(out, n, "%d %s · %s belegt", count, count == 1 ? "Eintrag" : "Einträge", sz);
    return 0;
}

void ui_ctx_place(int x, int y, int w, int h, int screen_w, int task_y, int work_top,
                  int *out_x, int *out_y) {
    int mx = x, my = y;
    if (mx + w > screen_w - 8) mx = screen_w - w - 8;
    if (mx < 8) mx = 8;
    if (my + h > task_y - 8) my = task_y - h - 8;
    if (my < work_top + 4) my = work_top + 4;
    if (out_x) *out_x = mx;
    if (out_y) *out_y = my;
}

int ui_image_render(const UiImage *src, int rot, int zoom_pct, int max_w, int max_h, UiImage *out) {
    if (out) {
        out->w = 0;
        out->h = 0;
        out->rgb = NULL;
    }
    if (!src || !src->rgb || src->w < 1 || src->h < 1 || !out || max_w < 1 || max_h < 1) return -1;
    rot %= 360;
    if (rot < 0) rot += 360;
    if (rot != 0 && rot != 90 && rot != 180 && rot != 270) rot = (rot / 90) * 90;
    if (zoom_pct < 10) zoom_pct = 10;
    if (zoom_pct > 800) zoom_pct = 800;
    int rw = (rot == 90 || rot == 270) ? src->h : src->w;
    int rh = (rot == 90 || rot == 270) ? src->w : src->h;
    long long zw = (long long)rw * zoom_pct / 100;
    long long zh = (long long)rh * zoom_pct / 100;
    if (zw < 1) zw = 1;
    if (zh < 1) zh = 1;
    int w = (int)zw, h = (int)zh;
    if (w > max_w || h > max_h) {
        if ((long long)w * max_h > (long long)h * max_w) {
            w = max_w;
            h = (int)((long long)h * max_w / zw);
        } else {
            h = max_h;
            w = (int)((long long)w * max_h / zh);
        }
        if (w < 1) w = 1;
        if (h < 1) h = 1;
    }
    if ((long long)w * h > 16000000LL) return -1;
    unsigned char *rgb = malloc((size_t)w * (size_t)h * 3);
    if (!rgb) return -1;
    for (int y = 0; y < h; y++) {
        int ry = (int)((long long)y * rh / h);
        for (int x = 0; x < w; x++) {
            int rx = (int)((long long)x * rw / w);
            int sx, sy;
            if (rot == 90) { sx = ry; sy = src->h - 1 - rx; }
            else if (rot == 180) { sx = src->w - 1 - rx; sy = src->h - 1 - ry; }
            else if (rot == 270) { sx = src->w - 1 - ry; sy = rx; }
            else { sx = rx; sy = ry; }
            if (sx < 0) sx = 0;
            if (sx >= src->w) sx = src->w - 1;
            if (sy < 0) sy = 0;
            if (sy >= src->h) sy = src->h - 1;
            memcpy(rgb + ((size_t)y * (size_t)w + (size_t)x) * 3,
                   src->rgb + ((size_t)sy * (size_t)src->w + (size_t)sx) * 3, 3);
        }
    }
    out->w = w;
    out->h = h;
    out->rgb = rgb;
    return 0;
}
