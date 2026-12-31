/* ValeOS store logic (0.1.0-beta.18): app packages (.vapp) are tar.zst files
 * with manifest, icon.ppm and files/usr/share/valeos/apps/<id>/... . Package
 * checks use the same Ed25519 trust store and key_id binding as update
 * packages; only files below the app's own directory are installed, so an app
 * can never replace system files or user data. */
#include "ui_store.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static void set_err(char *err, size_t n, const char *msg) {
    if (err && n) snprintf(err, n, "%s", msg ? msg : "");
}

static void copy_str(char *dst, size_t n, const char *src) {
    if (!dst || n == 0) return;
    if (!src) src = "";
    size_t l = strlen(src);
    if (l >= n) l = n - 1;
    memcpy(dst, src, l);
    dst[l] = 0;
}

static void trim_line(char *s) {
    size_t l = strlen(s);
    while (l && (s[l - 1] == '\n' || s[l - 1] == '\r' || s[l - 1] == ' ' || s[l - 1] == '\t')) s[--l] = 0;
}

static int text_clean(const char *s) {
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p < 0x20 || *p == 0x7f) return 0;
    }
    return 1;
}

int ui_store_id_ok(const char *id) {
    if (!id || !id[0]) return 0;
    size_t n = strlen(id);
    if (n > UI_STORE_ID_LEN - 1) return 0;
    if (!isalnum((unsigned char)id[0])) return 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)id[i];
        if (!(islower(c) || isdigit(c) || c == '_' || c == '-')) return 0;
    }
    return 1;
}

/* One dependency item: id or id>=version. */
static int dep_item_ok(const char *s, size_t n, char *id, size_t idn, UiVersion *minv, int *has_min) {
    if (n == 0) return 0;
    char buf[UI_PKG_VER_LEN + UI_STORE_ID_LEN + 4];
    if (n >= sizeof(buf)) return 0;
    memcpy(buf, s, n);
    buf[n] = 0;
    char *ge = strstr(buf, ">=");
    UiVersion dummy;
    if (!minv) minv = &dummy;
    if (has_min) *has_min = 0;
    if (ge) {
        *ge = 0;
        if (!ui_version_parse(ge + 2, minv)) return 0;
        if (has_min) *has_min = 1;
    }
    if (!ui_store_id_ok(buf)) return 0;
    if (id && idn) copy_str(id, idn, buf);
    return 1;
}

int ui_store_depends_ok(const char *depends) {
    if (!depends || !depends[0]) return 1;
    if (strlen(depends) >= UI_STORE_DEP_LEN) return 0;
    const char *p = depends;
    for (;;) {
        const char *e = strchr(p, ',');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (!dep_item_ok(p, n, NULL, 0, NULL, NULL)) return 0;
        if (!e) break;
        p = e + 1;
        if (!*p) return 0;
    }
    return 1;
}

static int icon_name_ok(const char *name) {
    if (!name || !name[0]) return 0;
    size_t n = strlen(name);
    if (n < 5 || n >= UI_STORE_ICON_LEN) return 0;
    if (strcmp(name + n - 4, ".ppm") != 0) return 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        if (!(isalnum(c) || c == '_' || c == '-' || c == '.')) return 0;
    }
    if (name[0] == '.') return 0;
    return 1;
}

static int entry_ok(const char *entry) {
    if (!entry || !entry[0]) return 1;
    if (strlen(entry) >= UI_STORE_ENTRY_LEN) return 0;
    if (strncmp(entry, "usr/", 4) != 0) return 0;
    if (strstr(entry, "..") || strchr(entry, ' ') || !text_clean(entry)) return 0;
    return 1;
}

int ui_store_parse_manifest(const char *text, UiStoreManifest *out) {
    if (out) memset(out, 0, sizeof(*out));
    if (!text || !out) return 0;
    char line[512];
    const char *p = text;
    while (*p) {
        size_t w = 0;
        while (*p && *p != '\n' && w + 1 < sizeof(line)) line[w++] = *p++;
        if (*p == '\n') p++;
        line[w] = 0;
        trim_line(line);
        if (!line[0] || line[0] == '#') continue;
        char *eq = strchr(line, '=');
        if (!eq) return 0;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if (!strcmp(k, "format")) out->format = atoi(v);
        else if (!strcmp(k, "id")) copy_str(out->id, sizeof(out->id), v);
        else if (!strcmp(k, "name")) copy_str(out->name, sizeof(out->name), v);
        else if (!strcmp(k, "version")) copy_str(out->version, sizeof(out->version), v);
        else if (!strcmp(k, "description")) copy_str(out->description, sizeof(out->description), v);
        else if (!strcmp(k, "icon")) copy_str(out->icon, sizeof(out->icon), v);
        else if (!strcmp(k, "entry")) copy_str(out->entry, sizeof(out->entry), v);
        else if (!strcmp(k, "depends")) copy_str(out->depends, sizeof(out->depends), v);
        else if (!strcmp(k, "requires")) copy_str(out->requires, sizeof(out->requires), v);
        else if (!strcmp(k, "category")) copy_str(out->category, sizeof(out->category), v);
        else if (!strcmp(k, "key_id")) copy_str(out->key_id, sizeof(out->key_id), v);
        else if (!strcmp(k, "size")) out->size = strtoll(v, NULL, 10);
        else if (!strcmp(k, "files")) out->files = atoi(v);
    }
    UiVersion ver;
    if (out->format != 1) return 0;
    if (!ui_store_id_ok(out->id)) return 0;
    if (!out->name[0] || strlen(out->name) >= UI_STORE_NAME_LEN || !text_clean(out->name)) return 0;
    if (!ui_version_parse(out->version, &ver)) return 0;
    if (!text_clean(out->description)) return 0;
    if (!icon_name_ok(out->icon)) return 0;
    if (!entry_ok(out->entry)) return 0;
    if (!ui_store_depends_ok(out->depends)) return 0;
    if (out->requires[0] && !ui_version_parse(out->requires, &ver)) return 0;
    if (out->category[0] && (strlen(out->category) >= UI_STORE_CATEGORY_LEN || !text_clean(out->category))) return 0;
    if (out->files <= 0 || out->size < 0) return 0;
    if (!out->key_id[0] || strlen(out->key_id) != 64) return 0;
    for (int i = 0; i < 64; i++) {
        if (!isxdigit((unsigned char)out->key_id[i])) return 0;
        out->key_id[i] = (char)tolower((unsigned char)out->key_id[i]);
    }
    out->valid = 1;
    return 1;
}

int ui_store_read_manifest(const char *archive, UiStoreManifest *out, char *err, size_t errn) {
    if (out) memset(out, 0, sizeof(*out));
    if (!archive) { set_err(err, errn, "Paket fehlt."); return -1; }
    int pfd[2];
    if (pipe(pfd) != 0) { set_err(err, errn, "Pipe nicht moeglich."); return -1; }
    pid_t p = fork();
    if (p < 0) { close(pfd[0]); close(pfd[1]); set_err(err, errn, "tar nicht startbar."); return -1; }
    if (p == 0) {
        close(pfd[0]);
        (void)!dup2(pfd[1], STDOUT_FILENO);
        close(pfd[1]);
        execlp("tar", "tar", "--zstd", "-xOf", archive, "manifest", (char *)NULL);
        _exit(127);
    }
    close(pfd[1]);
    char buf[4096];
    size_t len = 0;
    ssize_t n;
    while (len + 1 < sizeof(buf) && (n = read(pfd[0], buf + len, sizeof(buf) - len - 1)) > 0) len += (size_t)n;
    buf[len] = 0;
    close(pfd[0]);
    int st = 0;
    waitpid(p, &st, 0);
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) {
        set_err(err, errn, "Paket nicht lesbar (tar.zst).");
        return -1;
    }
    if (!ui_store_parse_manifest(buf, out)) {
        set_err(err, errn, "Programm-Manifest ungueltig.");
        return -1;
    }
    return 0;
}

/* Split a tab-separated line into exactly max fields; returns field count or -1. */
static int split_tabs(char *line, char **fields, int max) {
    int n = 0;
    char *p = line;
    fields[n++] = p;
    while (*p) {
        if (*p == '\t') {
            if (n >= max) return -1;
            *p = 0;
            fields[n++] = p + 1;
        }
        p++;
    }
    return n;
}

static int hex64_ok(const char *s) {
    if (!s || strlen(s) != 64) return 0;
    for (int i = 0; i < 64; i++) if (!isxdigit((unsigned char)s[i])) return 0;
    return 1;
}

int ui_store_parse_index(const char *text, UiStoreApp *out, int max) {
    if (out && max > 0) memset(out, 0, sizeof(*out) * (size_t)max);
    if (!text || !out || max <= 0) return -1;
    int saw_format = 0, count = 0;
    char line[1024];
    const char *p = text;
    while (*p) {
        size_t w = 0;
        while (*p && *p != '\n' && w + 1 < sizeof(line)) line[w++] = *p++;
        if (*p == '\n') p++;
        line[w] = 0;
        while (w && (line[w - 1] == '\r' || line[w - 1] == '\n')) line[--w] = 0;
        if (!line[0] || line[0] == '#') continue;
        if (!strcmp(line, "format=1")) { saw_format = 1; continue; }
        char *f[10];
        int nf = split_tabs(line, f, 10);
        if ((nf != 9 && nf != 10) || strcmp(f[0], "APP") != 0) return -1;
        if (nf == 9) f[9] = "";
        if (!ui_store_id_ok(f[1])) return -1;
        UiVersion v;
        if (!ui_version_parse(f[2], &v)) return -1;
        if (!f[3][0] || strlen(f[3]) >= UI_STORE_NAME_LEN || !text_clean(f[3])) return -1;
        if (!text_clean(f[4]) || strlen(f[4]) >= UI_STORE_DESC_LEN) return -1;
        size_t fl = strlen(f[5]);
        if (fl < 6 || fl >= UI_STORE_FILE_LEN || strcmp(f[5] + fl - 5, ".vapp") != 0 ||
            strchr(f[5], '/')) return -1;
        if (!hex64_ok(f[6])) return -1;
        char *end = NULL;
        long long sz = strtoll(f[7], &end, 10);
        if (end == f[7] || *end || sz < 0) return -1;
        if (!ui_store_depends_ok(f[8])) return -1;
        if (strlen(f[9]) >= UI_STORE_CATEGORY_LEN || !text_clean(f[9])) return -1;
        if (count < max) {
            UiStoreApp *a = &out[count];
            copy_str(a->id, sizeof(a->id), f[1]);
            copy_str(a->version, sizeof(a->version), f[2]);
            copy_str(a->name, sizeof(a->name), f[3]);
            copy_str(a->description, sizeof(a->description), f[4]);
            copy_str(a->file, sizeof(a->file), f[5]);
            for (int i = 0; i < 64; i++) a->sha256[i] = (char)tolower((unsigned char)f[6][i]);
            a->sha256[64] = 0;
            a->size = sz;
            copy_str(a->depends, sizeof(a->depends), f[8]);
            copy_str(a->category, sizeof(a->category), f[9]);
        }
        count++;
    }
    if (!saw_format) return -1;
    return count > max ? max : count;
}

/* ---------- sources, merging, filtering ---------- */

static void trim_copy(char *dst, size_t n, const char *src) {
    if (!dst || n == 0) return;
    if (!src) src = "";
    while (*src == ' ' || *src == '\t') src++;
    size_t l = strlen(src);
    while (l && (src[l - 1] == ' ' || src[l - 1] == '\t' || src[l - 1] == '\r' || src[l - 1] == '\n')) l--;
    if (l >= n) l = n - 1;
    memcpy(dst, src, l);
    dst[l] = 0;
}

int ui_store_source_valid(const char *source) {
    if (!source || !source[0]) return 0;
    size_t n = strlen(source);
    if (n >= UI_STORE_SOURCE_LEN) return 0;
    if (!text_clean(source)) return 0;
    for (size_t i = 0; i < n; i++) if (source[i] == ' ') return 0;
    if (strncmp(source, "/", 1) == 0) return n > 1;
    if (strncmp(source, "file://", 7) == 0) return n > 7;
    if (strncmp(source, "http://", 7) == 0 || strncmp(source, "https://", 8) == 0)
        return n > (source[4] == 's' ? 8u : 7u);
    return 0;
}

int ui_store_sources_load(const char *cfg_path, UiStoreSource *out, int max) {
    if (!out || max <= 0) return 0;
    memset(out, 0, sizeof(*out) * (size_t)max);
    int n = 0;
    FILE *f = (cfg_path && cfg_path[0]) ? fopen(cfg_path, "r") : NULL;
    if (!f) {
        copy_str(out[0].source, sizeof(out[0].source), "/usr/share/valeos/store");
        return 1;
    }
    char line[UI_STORE_SOURCE_LEN + 32];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (!*p || *p == '#' || *p == '\n' || *p == '\r') continue;
        if (strncmp(p, "source=", 7) != 0) continue;
        char val[UI_STORE_SOURCE_LEN];
        trim_copy(val, sizeof(val), p + 7);
        size_t l = strlen(val);
        while (l > 1 && val[l - 1] == '/') val[--l] = 0;
        if (!ui_store_source_valid(val)) continue;
        int dup = 0;
        for (int i = 0; i < n; i++) if (!strcmp(out[i].source, val)) { dup = 1; break; }
        if (dup || n >= max) continue;
        copy_str(out[n].source, sizeof(out[n].source), val);
        n++;
    }
    fclose(f);
    return n;
}

int ui_store_sources_save(const char *cfg_path, const UiStoreSource *list, int count) {
    if (!cfg_path || !cfg_path[0] || count < 0 || (count > 0 && !list)) return -1;
    char tmp[700];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", cfg_path) >= (int)sizeof(tmp)) return -1;
    FILE *f = fopen(tmp, "w");
    if (!f) return -1;
    fprintf(f, "# ValeOS store sources\n");
    for (int i = 0; i < count; i++) {
        if (!ui_store_source_valid(list[i].source)) { fclose(f); unlink(tmp); return -1; }
        fprintf(f, "source=%s\n", list[i].source);
    }
    if (fclose(f) != 0) { unlink(tmp); return -1; }
    if (rename(tmp, cfg_path) != 0) { unlink(tmp); return -1; }
    return 0;
}

int ui_store_merge_apps(UiStoreApp *dst, int dst_n, int max, const UiStoreApp *src, int src_n,
                        const char *source) {
    if (!dst || !src || max <= 0) return dst_n;
    if (dst_n < 0) dst_n = 0;
    if (dst_n > max) dst_n = max;
    for (int i = 0; i < src_n; i++) {
        const UiStoreApp *a = &src[i];
        if (!ui_store_id_ok(a->id)) continue;
        int found = -1;
        for (int k = 0; k < dst_n; k++) if (!strcmp(dst[k].id, a->id)) { found = k; break; }
        if (found < 0) {
            if (dst_n >= max) continue;
            found = dst_n++;
            dst[found] = *a;
            copy_str(dst[found].source, sizeof(dst[found].source), source ? source : "");
            continue;
        }
        UiVersion have, want;
        if (ui_version_parse(dst[found].version, &have) && ui_version_parse(a->version, &want) &&
            ui_version_cmp(&want, &have) > 0) {
            dst[found] = *a;
            copy_str(dst[found].source, sizeof(dst[found].source), source ? source : "");
        }
    }
    return dst_n;
}

int ui_store_filter_apps(const UiStoreApp *apps, int n, const char *query, const char *category,
                         int *out, int max) {
    if (!apps || !out || max <= 0) return 0;
    int m = 0;
    char q[64] = "";
    if (query) {
        size_t l = strlen(query);
        if (l >= sizeof(q)) l = sizeof(q) - 1;
        for (size_t i = 0; i < l; i++) q[i] = (char)tolower((unsigned char)query[i]);
        q[l] = 0;
    }
    for (int i = 0; i < n && m < max; i++) {
        if (category && category[0] && strcmp(apps[i].category, category) != 0) continue;
        if (q[0]) {
            char name[UI_STORE_NAME_LEN];
            size_t l = strlen(apps[i].name);
            if (l >= sizeof(name)) l = sizeof(name) - 1;
            for (size_t k = 0; k < l; k++) name[k] = (char)tolower((unsigned char)apps[i].name[k]);
            name[l] = 0;
            if (!strstr(name, q)) continue;
        }
        out[m++] = i;
    }
    return m;
}

int ui_store_categories(const UiStoreApp *apps, int n, char (*cats)[UI_STORE_CATEGORY_LEN], int max) {
    if (!apps || !cats || max <= 0) return 0;
    int m = 0;
    for (int i = 0; i < n; i++) {
        const char *c = apps[i].category;
        if (!c[0]) continue;
        int dup = 0;
        for (int k = 0; k < m; k++) if (!strcmp(cats[k], c)) { dup = 1; break; }
        if (dup || m >= max) continue;
        copy_str(cats[m], UI_STORE_CATEGORY_LEN, c);
        m++;
    }
    return m;
}

int ui_store_update_available(const UiStoreApp *app, const UiStoreInstalled *installed, int installed_n) {
    if (!app || !installed) return 0;
    int idx = ui_store_installed_find(installed, installed_n, app->id);
    if (idx < 0) return 0;
    UiVersion have, want;
    if (!ui_version_parse(installed[idx].version, &have) || !ui_version_parse(app->version, &want)) return 0;
    return ui_version_cmp(&want, &have) > 0;
}

static int mkdir_p(const char *path) {
    if (!path || !path[0]) return -1;
    char tmp[900];
    if (snprintf(tmp, sizeof(tmp), "%s", path) >= (int)sizeof(tmp)) return -1;
    size_t len = strlen(tmp);
    if (len > 1 && tmp[len - 1] == '/') tmp[len - 1] = 0;
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1;
            *p = '/';
        }
    }
    if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1;
    return 0;
}

static void rm_rf(const char *path) {
    struct stat sb;
    if (lstat(path, &sb) != 0) return;
    if (S_ISDIR(sb.st_mode)) {
        DIR *d = opendir(path);
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
                char sub[1000];
                if (snprintf(sub, sizeof(sub), "%s/%s", path, e->d_name) < (int)sizeof(sub)) rm_rf(sub);
            }
            closedir(d);
        }
        rmdir(path);
    } else {
        unlink(path);
    }
}

static int copy_file(const char *src, const char *dst, char *err, size_t errn) {
    FILE *in = fopen(src, "rb");
    if (!in) { set_err(err, errn, "Datei nicht lesbar."); return -1; }
    char tmp[1100];
    if (snprintf(tmp, sizeof(tmp), "%s.store-new", dst) >= (int)sizeof(tmp)) {
        fclose(in); set_err(err, errn, "Zielpfad zu lang."); return -1;
    }
    FILE *out = fopen(tmp, "wb");
    if (!out) { fclose(in); set_err(err, errn, "Ziel nicht schreibbar."); return -1; }
    unsigned char buf[8192];
    size_t n;
    int bad = 0;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) { bad = 1; break; }
    }
    if (ferror(in)) bad = 1;
    if (fclose(out) != 0) bad = 1;
    fclose(in);
    if (bad) { unlink(tmp); set_err(err, errn, "Datei nicht schreibbar."); return -1; }
    mode_t mode = 0644;
    struct stat sb;
    if (stat(src, &sb) == 0) mode = sb.st_mode & 0777;
    chmod(tmp, mode);
    if (rename(tmp, dst) != 0) { unlink(tmp); set_err(err, errn, "Atomarer Tausch fehlgeschlagen."); return -1; }
    return 0;
}

static void state_path(const char *store_dir, char *out, size_t n) {
    snprintf(out, n, "%s/installed.conf", store_dir ? store_dir : "");
}

int ui_store_installed_load(const char *store_dir, UiStoreInstalled *out, int max) {
    if (!out || max <= 0) return 0;
    memset(out, 0, sizeof(*out) * (size_t)max);
    char path[700];
    state_path(store_dir, path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[900];
    int n = 0;
    while (n < max && fgets(line, sizeof(line), f)) {
        trim_line(line);
        if (!line[0]) continue;
        char *fld[7];
        int nf = split_tabs(line, fld, 7);
        if (nf < 2) continue;
        for (int k = nf; k < 7; k++) fld[k] = "";
        if (!ui_store_id_ok(fld[0]) || !fld[1][0]) continue;
        UiStoreInstalled *e = &out[n];
        copy_str(e->id, sizeof(e->id), fld[0]);
        copy_str(e->version, sizeof(e->version), fld[1]);
        copy_str(e->name, sizeof(e->name), fld[2]);
        copy_str(e->icon, sizeof(e->icon), fld[3]);
        copy_str(e->entry, sizeof(e->entry), fld[4]);
        copy_str(e->depends, sizeof(e->depends), fld[5]);
        copy_str(e->description, sizeof(e->description), fld[6]);
        n++;
    }
    fclose(f);
    return n;
}

int ui_store_installed_save(const char *store_dir, const UiStoreInstalled *list, int count) {
    if (!store_dir || !store_dir[0] || !list || count < 0) return -1;
    if (mkdir_p(store_dir) != 0) return -1;
    char path[700], tmp[740];
    state_path(store_dir, path, sizeof(path));
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return -1;
    for (int i = 0; i < count; i++)
        fprintf(f, "%s\t%s\t%s\t%s\t%s\t%s\t%s\n", list[i].id, list[i].version, list[i].name,
                list[i].icon, list[i].entry, list[i].depends, list[i].description);
    if (fclose(f) != 0) { unlink(tmp); return -1; }
    if (rename(tmp, path) != 0) { unlink(tmp); return -1; }
    return 0;
}

int ui_store_installed_find(const UiStoreInstalled *list, int count, const char *id) {
    if (!list || !id) return -1;
    for (int i = 0; i < count; i++) if (!strcmp(list[i].id, id)) return i;
    return -1;
}

int ui_store_deps_ok(const char *depends, const UiStoreInstalled *installed, int installed_n,
                     char *missing, size_t missing_n) {
    if (missing && missing_n) missing[0] = 0;
    if (!depends || !depends[0]) return 1;
    const char *p = depends;
    for (;;) {
        const char *e = strchr(p, ',');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        char item[UI_PKG_VER_LEN + UI_STORE_ID_LEN + 4];
        if (n >= sizeof(item)) return 0;
        memcpy(item, p, n);
        item[n] = 0;
        char id[UI_STORE_ID_LEN] = "";
        char itemname[UI_PKG_VER_LEN + UI_STORE_ID_LEN + 4];
        snprintf(itemname, sizeof(itemname), "%s", item);
        UiVersion want;
        memset(&want, 0, sizeof(want));
        int has_min = 0;
        if (!dep_item_ok(p, n, id, sizeof(id), &want, &has_min)) {
            if (missing && missing_n) snprintf(missing, missing_n, "%s", itemname);
            return 0;
        }
        int idx = ui_store_installed_find(installed, installed_n, id);
        int ok = 0;
        if (idx >= 0) {
            UiVersion have;
            if (!has_min) ok = 1;
            else if (ui_version_parse(installed[idx].version, &have))
                ok = ui_version_cmp(&have, &want) >= 0;
        }
        if (!ok) {
            if (missing && missing_n) snprintf(missing, missing_n, "%s", itemname);
            return 0;
        }
        if (!e) break;
        p = e + 1;
    }
    return 1;
}

/* ---------- package checks and install ---------- */

static int validate_ppm_icon(const char *path, char *err, size_t errn) {
    FILE *f = fopen(path, "rb");
    if (!f) { set_err(err, errn, "Icon fehlt im Programm."); return -1; }
    unsigned char buf[UI_STORE_ICON_MAX];
    size_t n = fread(buf, 1, sizeof(buf), f);
    int extra = fgetc(f);
    fclose(f);
    if (n < 10 || extra != EOF) { set_err(err, errn, "Icon ungueltig (PPM P6)."); return -1; }
    if (buf[0] != 'P' || buf[1] != '6') { set_err(err, errn, "Icon ungueltig (PPM P6)."); return -1; }
    size_t pos = 2;
    long vals[3] = { 0, 0, 0 };
    for (int i = 0; i < 3; i++) {
        for (;;) {
            if (pos >= n) { set_err(err, errn, "Icon ungueltig (PPM P6)."); return -1; }
            if (buf[pos] == '#') { while (pos < n && buf[pos] != '\n') pos++; continue; }
            if (buf[pos] == ' ' || buf[pos] == '\t' || buf[pos] == '\n' || buf[pos] == '\r') { pos++; continue; }
            break;
        }
        if (!isdigit(buf[pos])) { set_err(err, errn, "Icon ungueltig (PPM P6)."); return -1; }
        long v = 0;
        while (pos < n && isdigit(buf[pos])) {
            v = v * 10 + (buf[pos] - '0');
            if (v > 100000) { set_err(err, errn, "Icon ungueltig (PPM P6)."); return -1; }
            pos++;
        }
        vals[i] = v;
    }
    if (vals[0] < 8 || vals[0] > 64 || vals[1] < 8 || vals[1] > 64 || vals[2] != 255) {
        set_err(err, errn, "Icon ungueltig (8 bis 64 Pixel, 255 Stufen).");
        return -1;
    }
    if (pos >= n || !(buf[pos] == ' ' || buf[pos] == '\t' || buf[pos] == '\n' || buf[pos] == '\r')) {
        set_err(err, errn, "Icon ungueltig (PPM P6).");
        return -1;
    }
    pos++;
    size_t need = (size_t)vals[0] * (size_t)vals[1] * 3;
    if (n - pos != need) { set_err(err, errn, "Icon ungueltig (PPM P6)."); return -1; }
    return 0;
}

static int run_tar_extract(const char *archive, const char *dest) {
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) {
        execlp("tar", "tar", "--zstd", "-xf", archive, "-C", dest, (char *)NULL);
        _exit(127);
    }
    int st = 0;
    if (waitpid(p, &st, 0) != p) return -1;
    return (WIFEXITED(st) && WEXITSTATUS(st) == 0) ? 0 : -1;
}

/* Check that the archive root only holds manifest, the declared icon and files/. */
static int validate_aux(const char *tmp, const UiStoreManifest *m, char *err, size_t errn) {
    DIR *d = opendir(tmp);
    if (!d) { set_err(err, errn, "Paketordner nicht lesbar."); return -1; }
    int saw_manifest = 0, saw_icon = 0, saw_files = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (!strcmp(e->d_name, "manifest")) { saw_manifest = 1; continue; }
        if (!strcmp(e->d_name, m->icon)) { saw_icon = 1; continue; }
        if (!strcmp(e->d_name, "files")) { saw_files = 1; continue; }
        closedir(d);
        set_err(err, errn, "Unerlaubter Eintrag im Programm-Paket.");
        return -1;
    }
    closedir(d);
    if (!saw_manifest || !saw_icon || !saw_files) {
        set_err(err, errn, "Programm-Paket unvollstaendig.");
        return -1;
    }
    char icon[1000];
    snprintf(icon, sizeof(icon), "%s/%s", tmp, m->icon);
    struct stat sb;
    if (lstat(icon, &sb) != 0 || !S_ISREG(sb.st_mode)) {
        set_err(err, errn, "Icon fehlt im Programm.");
        return -1;
    }
    return validate_ppm_icon(icon, err, errn);
}

static int validate_tree(const char *root, const char *rel, const char *prefix,
                         int *count, long long *bytes, char *err, size_t errn) {
    char path[1000];
    if (rel[0]) snprintf(path, sizeof(path), "%s/%s", root, rel);
    else snprintf(path, sizeof(path), "%s", root);
    struct stat sb;
    if (lstat(path, &sb) != 0) { set_err(err, errn, "Paketinhalt fehlt."); return -1; }
    if (S_ISLNK(sb.st_mode)) { set_err(err, errn, "Symlink im Programm-Paket abgelehnt."); return -1; }
    if (S_ISDIR(sb.st_mode)) {
        DIR *d = opendir(path);
        if (!d) { set_err(err, errn, "Paketordner nicht lesbar."); return -1; }
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            char next[1000];
            if (rel[0]) snprintf(next, sizeof(next), "%s/%s", rel, e->d_name);
            else snprintf(next, sizeof(next), "%s", e->d_name);
            if (validate_tree(root, next, prefix, count, bytes, err, errn) != 0) { closedir(d); return -1; }
        }
        closedir(d);
        return 0;
    }
    if (!S_ISREG(sb.st_mode)) { set_err(err, errn, "Unbekannter Eintrag im Programm-Paket."); return -1; }
    if (!rel[0] || strncmp(rel, prefix, strlen(prefix)) != 0 || !rel[strlen(prefix)]) {
        set_err(err, errn, "Programmpfad nicht erlaubt.");
        return -1;
    }
    (*count)++;
    (*bytes) += (long long)sb.st_size;
    return 0;
}

static int copy_tree(const char *src, const char *dst, char *err, size_t errn) {
    struct stat sb;
    if (lstat(src, &sb) != 0) { set_err(err, errn, "Paketinhalt fehlt."); return -1; }
    if (S_ISDIR(sb.st_mode)) {
        if (mkdir_p(dst) != 0) { set_err(err, errn, "Zielordner nicht schreibbar."); return -1; }
        DIR *d = opendir(src);
        if (!d) { set_err(err, errn, "Paketordner nicht lesbar."); return -1; }
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            char s2[1000], d2[1000];
            snprintf(s2, sizeof(s2), "%s/%s", src, e->d_name);
            snprintf(d2, sizeof(d2), "%s/%s", dst, e->d_name);
            if (copy_tree(s2, d2, err, errn) != 0) { closedir(d); return -1; }
        }
        closedir(d);
        return 0;
    }
    if (copy_file(src, dst, err, errn) != 0) return -1;
    chmod(dst, sb.st_mode & 0777);
    return 0;
}

static int dep_has_id(const char *depends, const char *id) {
    if (!depends || !depends[0] || !id) return 0;
    const char *p = depends;
    for (;;) {
        const char *e = strchr(p, ',');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        char item[UI_STORE_ID_LEN + 4];
        if (n < sizeof(item)) {
            memcpy(item, p, n);
            item[n] = 0;
            char *ge = strstr(item, ">=");
            if (ge) *ge = 0;
            if (!strcmp(item, id)) return 1;
        }
        if (!e) break;
        p = e + 1;
    }
    return 0;
}

int ui_store_install(const char *archive, const char *sig_path, const char *expected_sha,
                     const char *expected_version, const char *key_path,
                     const char *running, const char *store_dir, const char *sysroot,
                     UiStoreManifest *out, char *err, size_t errn) {
    if (out) memset(out, 0, sizeof(*out));
    if (err && errn) err[0] = 0;
    if (!archive || !store_dir || !store_dir[0]) { set_err(err, errn, "Paketpfad fehlt."); return -1; }
    if (!sysroot) sysroot = "";
    char exp[65] = "";
    if (!expected_sha || !ui_update_parse_sha(expected_sha, exp)) {
        set_err(err, errn, "Pruefsumme fehlt.");
        return -1;
    }
    char actual[65] = "";
    if (ui_sha256_file(archive, actual) != 0) {
        set_err(err, errn, "Paket nicht lesbar.");
        return -1;
    }
    if (strcmp(actual, exp) != 0) {
        set_err(err, errn, "Pruefsumme stimmt nicht. Installation abgelehnt.");
        return -1;
    }
    /* Same signature check as update packages: all keys in the trust store,
     * manifest key_id must match the key that verified the archive. */
    char sig_key[65] = "";
    char sigerr[200] = "";
    if (ui_pkg_verify_signature_any(archive, sig_path, key_path, NULL, sig_key,
                                    sigerr, sizeof(sigerr)) != 0) {
        set_err(err, errn, sigerr[0] ? sigerr : "Signatur ungueltig. Installation abgelehnt.");
        return -1;
    }
    if (mkdir_p(store_dir) != 0) { set_err(err, errn, "Store-Ordner nicht schreibbar."); return -1; }
    char tmp[900];
    snprintf(tmp, sizeof(tmp), "%s/pkg-tmp", store_dir);
    rm_rf(tmp);
    if (mkdir_p(tmp) != 0) { set_err(err, errn, "Temp-Ordner nicht schreibbar."); return -1; }
    if (run_tar_extract(archive, tmp) != 0) {
        rm_rf(tmp);
        set_err(err, errn, "Paket nicht entpackbar (tar.zst).");
        return -1;
    }
    char mpath[1000];
    snprintf(mpath, sizeof(mpath), "%s/manifest", tmp);
    char mtxt[4096] = "";
    FILE *mf = fopen(mpath, "r");
    if (!mf) { rm_rf(tmp); set_err(err, errn, "Programm-Manifest fehlt."); return -1; }
    size_t mn = fread(mtxt, 1, sizeof(mtxt) - 1, mf);
    mtxt[mn] = 0;
    fclose(mf);
    UiStoreManifest m;
    if (!ui_store_parse_manifest(mtxt, &m)) {
        rm_rf(tmp);
        set_err(err, errn, "Programm-Manifest ungueltig.");
        return -1;
    }
    if (!m.key_id[0] || strcmp(m.key_id, sig_key) != 0) {
        rm_rf(tmp);
        set_err(err, errn, "Paket-Key-ID passt nicht zur Signatur. Installation abgelehnt.");
        return -1;
    }
    UiVersion a, b;
    if (expected_version && expected_version[0] &&
        (!ui_version_parse(expected_version, &a) || !ui_version_parse(m.version, &b) ||
         ui_version_cmp(&a, &b) != 0)) {
        rm_rf(tmp);
        set_err(err, errn, "Programmversion passt nicht zum Store-Eintrag.");
        return -1;
    }
    if (m.requires[0] && running && running[0]) {
        if (!ui_version_parse(running, &a) || !ui_version_parse(m.requires, &b) ||
            ui_version_cmp(&a, &b) < 0) {
            rm_rf(tmp);
            set_err(err, errn, "Programm braucht eine neuere ValeOS-Version.");
            return -1;
        }
    }
    if (dep_has_id(m.depends, m.id)) {
        rm_rf(tmp);
        set_err(err, errn, "Programm haengt von sich selbst ab.");
        return -1;
    }
    UiStoreInstalled list[UI_STORE_MAX];
    int n = ui_store_installed_load(store_dir, list, UI_STORE_MAX);
    int found = ui_store_installed_find(list, n, m.id);
    if (found >= 0) {
        UiVersion cur;
        if (!ui_version_parse(list[found].version, &cur) || !ui_version_parse(m.version, &b) ||
            ui_version_cmp(&b, &cur) <= 0) {
            rm_rf(tmp);
            set_err(err, errn, "Programm ist bereits installiert.");
            return -1;
        }
    } else if (n >= UI_STORE_MAX) {
        rm_rf(tmp);
        set_err(err, errn, "Zu viele installierte Programme.");
        return -1;
    }
    char missing[UI_STORE_DEP_LEN] = "";
    if (!ui_store_deps_ok(m.depends, list, n, missing, sizeof(missing))) {
        rm_rf(tmp);
        char msg[220];
        snprintf(msg, sizeof(msg), "Abhaengigkeit fehlt: %s", missing[0] ? missing : "?");
        set_err(err, errn, msg);
        return -1;
    }
    if (validate_aux(tmp, &m, err, errn) != 0) {
        rm_rf(tmp);
        return -1;
    }
    char prefix[128], filesroot[1000], apprel[160];
    snprintf(prefix, sizeof(prefix), "usr/share/valeos/apps/%s/", m.id);
    snprintf(apprel, sizeof(apprel), "usr/share/valeos/apps/%s", m.id);
    snprintf(filesroot, sizeof(filesroot), "%s/files", tmp);
    int count = 0;
    long long bytes = 0;
    if (validate_tree(filesroot, "", prefix, &count, &bytes, err, errn) != 0) {
        rm_rf(tmp);
        return -1;
    }
    if (count != m.files || bytes != m.size) {
        rm_rf(tmp);
        set_err(err, errn, "Programminhalt passt nicht zum Manifest.");
        return -1;
    }
    char srcapp[1100], dstapp[1100], dstparent[1100];
    snprintf(srcapp, sizeof(srcapp), "%s/files/%s", tmp, apprel);
    snprintf(dstapp, sizeof(dstapp), "%s/%s", sysroot, apprel);
    snprintf(dstparent, sizeof(dstparent), "%s", dstapp);
    char *slash = strrchr(dstparent, '/');
    if (!slash || mkdir_p(dstparent) != 0) {
        rm_rf(tmp);
        set_err(err, errn, "Zielordner nicht schreibbar.");
        return -1;
    }
    /* Fresh install starts clean; an update overlays only package files so
     * user files in the app folder and under /home stay untouched. Before an
     * update the previous program folder is kept for one-click rollback. */
    int fresh = (found < 0);
    if (fresh) rm_rf(dstapp);
    if (!fresh) {
        char rb[900], rbfiles[950], rbmeta[950], rbicon[950], oldicon[950];
        snprintf(rb, sizeof(rb), "%s/rollback/%s", store_dir, m.id);
        snprintf(rbfiles, sizeof(rbfiles), "%s/files", rb);
        snprintf(rbmeta, sizeof(rbmeta), "%s/meta", rb);
        snprintf(rbicon, sizeof(rbicon), "%s/icon.ppm", rb);
        rm_rf(rb);
        char rberr[200] = "";
        if (mkdir_p(rb) != 0 || copy_tree(dstapp, rbfiles, rberr, sizeof(rberr)) != 0) {
            rm_rf(rb);
            rm_rf(tmp);
            set_err(err, errn, "Vorherige Version konnte nicht gesichert werden.");
            return -1;
        }
        FILE *mf = fopen(rbmeta, "w");
        if (!mf) {
            rm_rf(rb);
            rm_rf(tmp);
            set_err(err, errn, "Vorherige Version konnte nicht gesichert werden.");
            return -1;
        }
        fprintf(mf, "%s\t%s\t%s\t%s\t%s\t%s\t%s\n", list[found].id, list[found].version,
                list[found].name, list[found].icon, list[found].entry, list[found].depends,
                list[found].description);
        if (fclose(mf) != 0) {
            rm_rf(rb);
            rm_rf(tmp);
            set_err(err, errn, "Vorherige Version konnte nicht gesichert werden.");
            return -1;
        }
        snprintf(oldicon, sizeof(oldicon), "%s/icons/%s.ppm", store_dir, m.id);
        if (access(oldicon, F_OK) == 0) {
            char icerr[120] = "";
            if (copy_file(oldicon, rbicon, icerr, sizeof(icerr)) != 0) {
                rm_rf(rb);
                rm_rf(tmp);
                set_err(err, errn, "Vorherige Version konnte nicht gesichert werden.");
                return -1;
            }
        }
    }
    char ierr[200] = "";
    if (copy_tree(srcapp, dstapp, ierr, sizeof(ierr)) != 0) {
        if (fresh) rm_rf(dstapp);
        rm_rf(tmp);
        set_err(err, errn, ierr[0] ? ierr : "Programm konnte nicht kopiert werden.");
        return -1;
    }
    /* Cache the icon for the store list. */
    char icondir[900], iconfile[900], iconsrc[1000];
    snprintf(icondir, sizeof(icondir), "%s/icons", store_dir);
    snprintf(iconfile, sizeof(iconfile), "%s/icons/%s.ppm", store_dir, m.id);
    snprintf(iconsrc, sizeof(iconsrc), "%s/%s", tmp, m.icon);
    if (mkdir_p(icondir) != 0 || copy_file(iconsrc, iconfile, ierr, sizeof(ierr)) != 0) {
        rm_rf(dstapp);
        rm_rf(tmp);
        set_err(err, errn, "Icon konnte nicht gespeichert werden.");
        return -1;
    }
    if (found < 0) { found = n++; memset(&list[found], 0, sizeof(list[found])); }
    memset(&list[found], 0, sizeof(list[found]));
    copy_str(list[found].id, sizeof(list[found].id), m.id);
    copy_str(list[found].version, sizeof(list[found].version), m.version);
    copy_str(list[found].name, sizeof(list[found].name), m.name);
    copy_str(list[found].description, sizeof(list[found].description), m.description);
    copy_str(list[found].icon, sizeof(list[found].icon), m.icon);
    copy_str(list[found].entry, sizeof(list[found].entry), m.entry);
    copy_str(list[found].depends, sizeof(list[found].depends), m.depends);
    if (ui_store_installed_save(store_dir, list, n) != 0) {
        if (fresh) rm_rf(dstapp);
        unlink(iconfile);
        rm_rf(tmp);
        set_err(err, errn, "Store-Zustand nicht speicherbar.");
        return -1;
    }
    rm_rf(tmp);
    if (out) *out = m;
    return 0;
}

int ui_store_has_rollback(const char *id, const char *store_dir) {
    if (!ui_store_id_ok(id) || !store_dir || !store_dir[0]) return 0;
    char p[1000];
    snprintf(p, sizeof(p), "%s/rollback/%s/meta", store_dir, id);
    return access(p, F_OK) == 0;
}

int ui_store_rollback(const char *id, const char *store_dir, const char *sysroot,
                      char *restored_version, size_t version_n, char *err, size_t errn) {
    if (err && errn) err[0] = 0;
    if (restored_version && version_n) restored_version[0] = 0;
    if (!ui_store_id_ok(id)) { set_err(err, errn, "Programm-ID ungueltig."); return -1; }
    if (!store_dir || !store_dir[0]) { set_err(err, errn, "Store-Ordner fehlt."); return -1; }
    if (!sysroot) sysroot = "";
    UiStoreInstalled list[UI_STORE_MAX];
    int n = ui_store_installed_load(store_dir, list, UI_STORE_MAX);
    int found = ui_store_installed_find(list, n, id);
    if (found < 0) { set_err(err, errn, "Programm ist nicht installiert."); return -1; }
    char rb[900], rbfiles[950], rbmeta[950], rbicon[950];
    snprintf(rb, sizeof(rb), "%s/rollback/%s", store_dir, id);
    snprintf(rbfiles, sizeof(rbfiles), "%s/files", rb);
    snprintf(rbmeta, sizeof(rbmeta), "%s/meta", rb);
    snprintf(rbicon, sizeof(rbicon), "%s/icon.ppm", rb);
    FILE *mf = fopen(rbmeta, "r");
    if (!mf) { set_err(err, errn, "Keine vorherige Version gesichert."); return -1; }
    char line[900];
    if (!fgets(line, sizeof(line), mf)) { fclose(mf); set_err(err, errn, "Sicherung ist leer."); return -1; }
    fclose(mf);
    trim_line(line);
    char *fld[7];
    int nf = split_tabs(line, fld, 7);
    if (nf < 2) { set_err(err, errn, "Sicherung ist ungueltig."); return -1; }
    for (int k = nf; k < 7; k++) fld[k] = "";
    if (!ui_store_id_ok(fld[0]) || !fld[1][0]) { set_err(err, errn, "Sicherung ist ungueltig."); return -1; }
    char dstapp[1100];
    snprintf(dstapp, sizeof(dstapp), "%s/usr/share/valeos/apps/%s", sysroot, id);
    char ierr[200] = "";
    if (mkdir_p(dstapp) != 0 || copy_tree(rbfiles, dstapp, ierr, sizeof(ierr)) != 0) {
        set_err(err, errn, ierr[0] ? ierr : "Vorherige Version konnte nicht wiederhergestellt werden.");
        return -1;
    }
    char iconfile[900];
    snprintf(iconfile, sizeof(iconfile), "%s/icons/%s.ppm", store_dir, id);
    if (access(rbicon, F_OK) == 0 && copy_file(rbicon, iconfile, ierr, sizeof(ierr)) != 0) {
        set_err(err, errn, "Icon der vorherigen Version konnte nicht wiederhergestellt werden.");
        return -1;
    }
    UiStoreInstalled *e = &list[found];
    memset(e, 0, sizeof(*e));
    copy_str(e->id, sizeof(e->id), fld[0]);
    copy_str(e->version, sizeof(e->version), fld[1]);
    copy_str(e->name, sizeof(e->name), fld[2]);
    copy_str(e->icon, sizeof(e->icon), fld[3]);
    copy_str(e->entry, sizeof(e->entry), fld[4]);
    copy_str(e->depends, sizeof(e->depends), fld[5]);
    copy_str(e->description, sizeof(e->description), fld[6]);
    if (ui_store_installed_save(store_dir, list, n) != 0) {
        set_err(err, errn, "Store-Zustand nicht speicherbar.");
        return -1;
    }
    if (restored_version && version_n) copy_str(restored_version, version_n, fld[1]);
    rm_rf(rb);
    return 0;
}

int ui_store_entry_check(const char *entry, const char *sysroot, char *err, size_t errn) {
    if (err && errn) err[0] = 0;
    if (!entry || !entry[0]) { set_err(err, errn, "Programm hat keinen Starteintrag."); return -1; }
    if (!entry_ok(entry)) { set_err(err, errn, "Starteintrag ungueltig."); return -1; }
    if (!sysroot) sysroot = "";
    char path[1200];
    if (snprintf(path, sizeof(path), "%s/%s", sysroot, entry) >= (int)sizeof(path)) {
        set_err(err, errn, "Programmpfad zu lang.");
        return -1;
    }
    struct stat sb;
    if (stat(path, &sb) != 0 || !S_ISREG(sb.st_mode)) {
        char msg[260];
        snprintf(msg, sizeof(msg), "Programmdatei fehlt: %.200s", path);
        set_err(err, errn, msg);
        return -1;
    }
    if (access(path, X_OK) != 0) {
        char msg[260];
        snprintf(msg, sizeof(msg), "Programmdatei ist nicht ausfuehrbar: %.180s", path);
        set_err(err, errn, msg);
        return -1;
    }
    return 0;
}

int ui_store_launch(const char *entry, const char *sysroot, char *err, size_t errn) {
    if (ui_store_entry_check(entry, sysroot, err, errn) != 0) return -1;
    if (!sysroot) sysroot = "";
    char path[1200];
    if (snprintf(path, sizeof(path), "%s/%s", sysroot, entry) >= (int)sizeof(path)) {
        set_err(err, errn, "Programmpfad zu lang.");
        return -1;
    }
    pid_t p = fork();
    if (p < 0) { set_err(err, errn, "Programm konnte nicht gestartet werden."); return -1; }
    if (p == 0) {
        (void)setsid();
        pid_t g = fork();
        if (g < 0) _exit(127);
        if (g > 0) _exit(0);
        int fd = open("/dev/null", O_RDONLY);
        if (fd >= 0) {
            (void)!dup2(fd, STDIN_FILENO);
            if (fd > 2) close(fd);
        }
        execl(path, path, (char *)NULL);
        _exit(127);
    }
    int st = 0;
    while (waitpid(p, &st, 0) < 0 && errno == EINTR) { }
    return 0;
}

int ui_store_remove(const char *id, const char *store_dir, const char *sysroot,
                    char *err, size_t errn) {
    if (err && errn) err[0] = 0;
    if (!ui_store_id_ok(id)) { set_err(err, errn, "Programm-ID ungueltig."); return -1; }
    if (!store_dir || !store_dir[0]) { set_err(err, errn, "Store-Ordner fehlt."); return -1; }
    if (!sysroot) sysroot = "";
    UiStoreInstalled list[UI_STORE_MAX];
    int n = ui_store_installed_load(store_dir, list, UI_STORE_MAX);
    int idx = ui_store_installed_find(list, n, id);
    if (idx < 0) { set_err(err, errn, "Programm ist nicht installiert."); return -1; }
    for (int i = 0; i < n; i++) {
        if (i == idx) continue;
        if (dep_has_id(list[i].depends, id)) {
            char msg[200];
            snprintf(msg, sizeof(msg), "Programm wird benoetigt von: %s", list[i].id);
            set_err(err, errn, msg);
            return -1;
        }
    }
    char appdir[1100], iconfile[900];
    snprintf(appdir, sizeof(appdir), "%s/usr/share/valeos/apps/%s", sysroot, id);
    rm_rf(appdir);
    snprintf(iconfile, sizeof(iconfile), "%s/icons/%s.ppm", store_dir, id);
    unlink(iconfile);
    for (int i = idx; i + 1 < n; i++) list[i] = list[i + 1];
    n--;
    if (ui_store_installed_save(store_dir, list, n) != 0) {
        set_err(err, errn, "Store-Zustand nicht speicherbar.");
        return -1;
    }
    return 0;
}
