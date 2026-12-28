/* Files app (0.5.2) logic: sorting, path handling, search, selection,
 * trash names, text clipping and image decoding (PPM/BMP). Pure C, no LVGL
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

int ui_image_decode(const unsigned char *data, size_t n, UiImage *out) {
    if (!out) return -1;
    out->w = 0;
    out->h = 0;
    out->rgb = NULL;
    if (!data || n < 2) return -1;
    if (data[0] == 'P' && data[1] == '6') return decode_ppm(data, n, out);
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
