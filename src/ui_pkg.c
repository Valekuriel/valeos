/* Update package handling (0.1.0-beta.14 package round): manifest, verified
 * tar.zst extraction, atomic file swap with backup and rollback state.
 * Only system paths under usr/ (and boot/ for system packages) are written;
 * /home, /etc/valeos and /var/lib/valeos are never part of a package. */
#include "ui_pkg.h"
#include "ui_update.h"
#include "ui_boot.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static void set_err(char *err, size_t n, const char *msg) {
    if (err && n) snprintf(err, n, "%s", msg);
}

static void copy_str(char *dst, size_t n, const char *src) {
    if (!dst || n == 0) return;
    if (!src) src = "";
    size_t l = strlen(src);
    if (l >= n) l = n - 1;
    memcpy(dst, src, l);
    dst[l] = 0;
}

int ui_pkg_type_known(const char *type) {
    if (!type) return 0;
    return !strcmp(type, "system") || !strcmp(type, "security") ||
           !strcmp(type, "performance") || !strcmp(type, "qol") ||
           !strcmp(type, "driver");
}

int ui_pkg_type_restart(const char *type) {
    return type && !strcmp(type, "system") ? 1 : 0;
}

int ui_pkg_type_from_asset(const char *asset_name, char *type, size_t n) {
    if (type && n) type[0] = 0;
    if (!asset_name || !type || n == 0) return 0;
    size_t len = strlen(asset_name);
    if (len < 6 || strcmp(asset_name + len - 5, ".vpkg") != 0) return 0;
    if (strncmp(asset_name, "valeos-", 7) != 0) return 0;
    size_t end = len - 5;
    size_t start = end;
    while (start > 0 && asset_name[start - 1] != '-') start--;
    if (start == 0) return 0;
    size_t tl = end - start;
    if (tl == 0 || tl + 1 > n) return 0;
    memcpy(type, asset_name + start, tl);
    type[tl] = 0;
    return ui_pkg_type_known(type);
}

static void trim(char *s) {
    size_t l = strlen(s);
    while (l && (s[l - 1] == '\n' || s[l - 1] == '\r' || s[l - 1] == ' ' || s[l - 1] == '\t')) s[--l] = 0;
}

int ui_pkg_parse_manifest(const char *text, UiPkgManifest *out) {
    if (out) memset(out, 0, sizeof(*out));
    if (!text || !out) return 0;
    char line[512];
    const char *p = text;
    while (*p) {
        size_t w = 0;
        while (*p && *p != '\n' && w + 1 < sizeof(line)) line[w++] = *p++;
        if (*p == '\n') p++;
        line[w] = 0;
        trim(line);
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if (!strcmp(k, "format")) out->format = atoi(v);
        else if (!strcmp(k, "type")) copy_str(out->type, sizeof(out->type), v);
        else if (!strcmp(k, "version")) copy_str(out->version, sizeof(out->version), v);
        else if (!strcmp(k, "key_id")) copy_str(out->key_id, sizeof(out->key_id), v);
        else if (!strcmp(k, "size")) out->size = strtoll(v, NULL, 10);
        else if (!strcmp(k, "installed_size")) out->size = strtoll(v, NULL, 10);
        else if (!strcmp(k, "requires")) copy_str(out->requires, sizeof(out->requires), v);
        else if (!strcmp(k, "replaces")) copy_str(out->replaces, sizeof(out->replaces), v);
        else if (!strcmp(k, "restart")) out->restart = atoi(v);
        else if (!strcmp(k, "migration")) out->migration = atoi(v);
        else if (!strcmp(k, "files")) out->files = atoi(v);
    }
    UiVersion v;
    if (out->format != 1) return 0;
    if (!ui_pkg_type_known(out->type)) return 0;
    if (!ui_version_parse(out->version, &v)) return 0;
    if (out->restart != ui_pkg_type_restart(out->type)) return 0;
    if (out->migration < 1 || out->migration > UI_PKG_MIGRATION) return 0;
    if (out->files <= 0 || out->size < 0) return 0;
    if (out->requires[0] && !ui_version_parse(out->requires, &v)) return 0;
    if (out->key_id[0]) {
        if (strlen(out->key_id) != 64) return 0;
        for (int i = 0; i < 64; i++) {
            char c = out->key_id[i];
            if (!isxdigit((unsigned char)c)) return 0;
            out->key_id[i] = (char)tolower((unsigned char)c);
        }
    }
    out->valid = 1;
    return 1;
}

int ui_pkg_read_manifest(const char *archive, UiPkgManifest *out, char *err, size_t errn) {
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
    if (!ui_pkg_parse_manifest(buf, out)) {
        set_err(err, errn, "Paket-Manifest ungueltig.");
        return -1;
    }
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

static int mkdir_p(const char *path) {
    if (!path || !path[0]) return -1;
    char tmp[700];
    snprintf(tmp, sizeof(tmp), "%s", path);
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
                char sub[800];
                snprintf(sub, sizeof(sub), "%s/%s", path, e->d_name);
                rm_rf(sub);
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
    char tmp[900];
    snprintf(tmp, sizeof(tmp), "%s.vpkg-new", dst);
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

static int path_allowed(const char *rel, int restart_type) {
    if (!rel || !rel[0]) return 0;
    if (!strncmp(rel, "usr/", 4)) return 1;
    if (restart_type && !strncmp(rel, "boot/", 5)) return 1;
    return 0;
}

/* Validate that files/ only contains regular files and dirs in allowed paths
 * and count regular files. */
static int validate_tree(const char *root, const char *rel, int restart_type,
                         int *count, char *err, size_t errn) {
    char path[900];
    if (rel[0]) snprintf(path, sizeof(path), "%s/%s", root, rel);
    else snprintf(path, sizeof(path), "%s", root);
    struct stat sb;
    if (lstat(path, &sb) != 0) { set_err(err, errn, "Paketinhalt fehlt."); return -1; }
    if (S_ISLNK(sb.st_mode)) { set_err(err, errn, "Symlink im Paket abgelehnt."); return -1; }
    if (S_ISDIR(sb.st_mode)) {
        DIR *d = opendir(path);
        if (!d) { set_err(err, errn, "Paketordner nicht lesbar."); return -1; }
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            char next[900];
            if (rel[0]) snprintf(next, sizeof(next), "%s/%s", rel, e->d_name);
            else snprintf(next, sizeof(next), "%s", e->d_name);
            if (validate_tree(root, next, restart_type, count, err, errn) != 0) { closedir(d); return -1; }
        }
        closedir(d);
        return 0;
    }
    if (!S_ISREG(sb.st_mode)) { set_err(err, errn, "Unbekannter Eintrag im Paket."); return -1; }
    if (!path_allowed(rel, restart_type)) {
        set_err(err, errn, "Paketpfad nicht erlaubt (nur usr/ und boot/).");
        return -1;
    }
    (*count)++;
    return 0;
}

typedef struct {
    const char *srcroot;
    const char *backup;
    const char *sysroot;
    FILE *paths;
    int restart_type;
    char *err;
    size_t errn;
} InstallCtx;

static int install_tree(InstallCtx *c, const char *rel) {
    char src[900], dst[900], bak[900];
    if (rel[0]) snprintf(src, sizeof(src), "%s/%s", c->srcroot, rel);
    else snprintf(src, sizeof(src), "%s", c->srcroot);
    struct stat sb;
    if (lstat(src, &sb) != 0) { set_err(c->err, c->errn, "Paketinhalt fehlt."); return -1; }
    if (S_ISDIR(sb.st_mode)) {
        DIR *d = opendir(src);
        if (!d) { set_err(c->err, c->errn, "Paketordner nicht lesbar."); return -1; }
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            char next[900];
            if (rel[0]) snprintf(next, sizeof(next), "%s/%s", rel, e->d_name);
            else snprintf(next, sizeof(next), "%s", e->d_name);
            if (install_tree(c, next) != 0) { closedir(d); return -1; }
        }
        closedir(d);
        return 0;
    }
    if (rel[0] == 0 || !path_allowed(rel, c->restart_type)) {
        set_err(c->err, c->errn, "Paketpfad nicht erlaubt.");
        return -1;
    }
    snprintf(dst, sizeof(dst), "%s/%s", c->sysroot, rel);
    char parent[900];
    snprintf(parent, sizeof(parent), "%s", dst);
    char *slash = strrchr(parent, '/');
    if (slash) { *slash = 0; if (mkdir_p(parent) != 0) { set_err(c->err, c->errn, "Zielordner nicht schreibbar."); return -1; } }
    if (lstat(dst, &sb) == 0) {
        if (!S_ISREG(sb.st_mode)) { set_err(c->err, c->errn, "Ziel ist keine regulaere Datei."); return -1; }
        snprintf(bak, sizeof(bak), "%s/%s", c->backup, rel);
        char bparent[900];
        snprintf(bparent, sizeof(bparent), "%s", bak);
        char *bs = strrchr(bparent, '/');
        if (bs) { *bs = 0; if (mkdir_p(bparent) != 0) { set_err(c->err, c->errn, "Sicherung nicht schreibbar."); return -1; } }
        if (copy_file(dst, bak, c->err, c->errn) != 0) return -1;
        if (c->paths) fprintf(c->paths, "old %s\n", rel);
    } else {
        if (c->paths) fprintf(c->paths, "new %s\n", rel);
    }
    if (copy_file(src, dst, c->err, c->errn) != 0) return -1;
    return 0;
}

static void state_path(const char *updates_dir, char *out, size_t n) {
    const char *ov = getenv("VALEOS_PKG_STATE");
    if (ov && ov[0]) snprintf(out, n, "%s", ov);
    else snprintf(out, n, "%s/packages.conf", updates_dir ? updates_dir : "");
}

static int state_save(const char *updates_dir, UiPkgInstalled *list, int count) {
    char path[700], tmp[740];
    state_path(updates_dir, path, sizeof(path));
    char parent[700];
    snprintf(parent, sizeof(parent), "%s", path);
    char *slash = strrchr(parent, '/');
    if (slash) { *slash = 0; if (mkdir_p(parent[0] ? parent : "/") != 0) return -1; }
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return -1;
    for (int i = 0; i < count; i++)
        fprintf(f, "%s %s %s %d %s\n", list[i].type, list[i].version, list[i].status,
                list[i].restart, list[i].backup[0] ? list[i].backup : "-");
    if (fclose(f) != 0) { unlink(tmp); return -1; }
    if (rename(tmp, path) != 0) { unlink(tmp); return -1; }
    return 0;
}

int ui_pkg_state_load(const char *updates_dir, UiPkgInstalled *out, int max) {
    if (!out || max <= 0) return 0;
    memset(out, 0, sizeof(*out) * (size_t)max);
    char path[700];
    state_path(updates_dir, path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[700];
    int n = 0;
    while (n < max && fgets(line, sizeof(line), f)) {
        trim(line);
        if (!line[0]) continue;
        char type[UI_PKG_TYPE_LEN], ver[UI_PKG_VER_LEN], status[16], backup[400];
        int restart = 0;
        if (sscanf(line, "%15s %47s %15s %d %399s", type, ver, status, &restart, backup) != 5) continue;
        copy_str(out[n].type, sizeof(out[n].type), type);
        copy_str(out[n].version, sizeof(out[n].version), ver);
        copy_str(out[n].status, sizeof(out[n].status), status);
        out[n].restart = restart;
        copy_str(out[n].backup, sizeof(out[n].backup), strcmp(backup, "-") ? backup : "");
        n++;
    }
    fclose(f);
    return n;
}

/* Backup paths in packages.conf are guest-absolute (/var/lib/valeos/...).
 * The initramfs helper runs before switch_root, so retry under sysroot when
 * the direct path is not present there (host tests use paths outside root). */
static void backup_root(const UiPkgInstalled *p, const char *sysroot, char *out, size_t n) {
    snprintf(out, n, "%s", p->backup);
    if (sysroot && sysroot[0] && p->backup[0] == '/') {
        char pf[1400];
        snprintf(pf, sizeof(pf), "%s/paths", out);
        if (access(pf, R_OK) != 0) snprintf(out, n, "%s%s", sysroot, p->backup);
    }
}

static int restore_package(const UiPkgInstalled *p, const char *sysroot, char *err, size_t errn) {
    if (!p->backup[0]) return 0;
    char broot[1300], pf[1400];
    backup_root(p, sysroot, broot, sizeof(broot));
    snprintf(pf, sizeof(pf), "%s/paths", broot);
    FILE *f = fopen(pf, "r");
    if (!f) { set_err(err, errn, "Rueckfall-Liste fehlt."); return -1; }
    char line[900];
    int ok = 0;
    while (fgets(line, sizeof(line), f)) {
        trim(line);
        if (!strncmp(line, "old ", 4)) {
            const char *rel = line + 4;
            char src[2300], dst[1300];
            snprintf(src, sizeof(src), "%s/%s", broot, rel);
            snprintf(dst, sizeof(dst), "%s/%s", sysroot, rel);
            char parent[1300];
            snprintf(parent, sizeof(parent), "%s", dst);
            char *slash = strrchr(parent, '/');
            if (slash) { *slash = 0; mkdir_p(parent); }
            if (copy_file(src, dst, err, errn) != 0) { ok = -1; break; }
        } else if (!strncmp(line, "new ", 4)) {
            const char *rel = line + 4;
            char dst[1300];
            snprintf(dst, sizeof(dst), "%s/%s", sysroot, rel);
            unlink(dst);
        }
    }
    fclose(f);
    return ok;
}

int ui_pkg_install(const char *archive, const char *expected_sha,
                   const char *expected_version, const char *running,
                   const char *updates_dir, const char *sysroot,
                   UiPkgManifest *out, char *err, size_t errn) {
    if (out) memset(out, 0, sizeof(*out));
    if (err && errn) err[0] = 0;
    if (!archive || !updates_dir || !sysroot) { set_err(err, errn, "Paketpfad fehlt."); return -1; }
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
    if (mkdir_p(updates_dir) != 0) { set_err(err, errn, "Update-Ordner nicht schreibbar."); return -1; }
    char tmp[700];
    snprintf(tmp, sizeof(tmp), "%s/pkg-tmp", updates_dir);
    rm_rf(tmp);
    if (mkdir_p(tmp) != 0) { set_err(err, errn, "Temp-Ordner nicht schreibbar."); return -1; }
    if (run_tar_extract(archive, tmp) != 0) {
        rm_rf(tmp);
        set_err(err, errn, "Paket nicht entpackbar (tar.zst).");
        return -1;
    }
    char mpath[760];
    snprintf(mpath, sizeof(mpath), "%s/manifest", tmp);
    char mtxt[2048] = "";
    FILE *mf = fopen(mpath, "r");
    if (!mf) { rm_rf(tmp); set_err(err, errn, "Paket-Manifest fehlt."); return -1; }
    size_t mn = fread(mtxt, 1, sizeof(mtxt) - 1, mf);
    mtxt[mn] = 0;
    fclose(mf);
    UiPkgManifest m;
    if (!ui_pkg_parse_manifest(mtxt, &m)) {
        rm_rf(tmp);
        set_err(err, errn, "Paket-Manifest ungueltig.");
        return -1;
    }
    UiVersion a, b;
    if (expected_version && expected_version[0] &&
        (!ui_version_parse(expected_version, &a) || !ui_version_parse(m.version, &b) ||
         ui_version_cmp(&a, &b) != 0)) {
        rm_rf(tmp);
        set_err(err, errn, "Paketversion passt nicht zum Release.");
        return -1;
    }
    if (m.requires[0] && running && running[0]) {
        if (!ui_version_parse(running, &a) || !ui_version_parse(m.requires, &b) ||
            ui_version_cmp(&a, &b) < 0) {
            rm_rf(tmp);
            set_err(err, errn, "Paket braucht eine neuere Version.");
            return -1;
        }
    }
    char filesroot[760];
    snprintf(filesroot, sizeof(filesroot), "%s/files", tmp);
    int count = 0;
    if (validate_tree(filesroot, "", m.restart, &count, err, errn) != 0) {
        rm_rf(tmp);
        return -1;
    }
    if (count != m.files) {
        rm_rf(tmp);
        set_err(err, errn, "Paketinhalt passt nicht zum Manifest.");
        return -1;
    }
    char relbak[500];
    snprintf(relbak, sizeof(relbak), "rollback/%s-%s", m.type, m.version);
    char backup[700];
    snprintf(backup, sizeof(backup), "%s/%s", updates_dir, relbak);
    rm_rf(backup);
    if (mkdir_p(backup) != 0) { rm_rf(tmp); set_err(err, errn, "Sicherung nicht schreibbar."); return -1; }
    char pathsf[760];
    snprintf(pathsf, sizeof(pathsf), "%s/paths", backup);
    FILE *pf = fopen(pathsf, "w");
    if (!pf) { rm_rf(tmp); set_err(err, errn, "Sicherung nicht schreibbar."); return -1; }
    InstallCtx ctx;
    ctx.srcroot = filesroot;
    ctx.backup = backup;
    ctx.sysroot = sysroot;
    ctx.paths = pf;
    ctx.restart_type = m.restart;
    ctx.err = err;
    ctx.errn = errn;
    int rc = install_tree(&ctx, "");
    fclose(pf);
    if (rc != 0) {
        UiPkgInstalled tmpi;
        memset(&tmpi, 0, sizeof(tmpi));
        copy_str(tmpi.backup, sizeof(tmpi.backup), backup);
        restore_package(&tmpi, sysroot, NULL, 0);
        rm_rf(backup);
        rm_rf(tmp);
        return -1;
    }
    /* System package: create the pending boot slot and GRUB entries from the
     * extracted kernel/initramfs. No start marker is set here; the shell
     * writes it after a successful start, otherwise the next boot rolls back. */
    if (m.restart) {
        char bdir[420], bgrub[440], broot[160], berr[200] = "";
        ui_boot_dir_default(bdir, sizeof(bdir));
        ui_boot_grub_path(bdir, bgrub, sizeof(bgrub));
        ui_boot_root_default(broot, sizeof(broot));
        char kfile[900], ifile[900];
        snprintf(kfile, sizeof(kfile), "%s/boot/vmlinuz-lts", sysroot ? sysroot : "");
        snprintf(ifile, sizeof(ifile), "%s/boot/initramfs.img", sysroot ? sysroot : "");
        const char *btag = (expected_version && expected_version[0]) ? expected_version : m.version;
        if (ui_boot_activate_pkg(bdir, bgrub, btag, kfile, ifile, running, broot,
                                 berr, sizeof(berr)) < 0) {
            UiPkgInstalled tmpi;
            memset(&tmpi, 0, sizeof(tmpi));
            copy_str(tmpi.backup, sizeof(tmpi.backup), backup);
            restore_package(&tmpi, sysroot, NULL, 0);
            rm_rf(backup);
            rm_rf(tmp);
            set_err(err, errn, berr[0] ? berr : "Boot-Slot nicht anlegbar.");
            return -1;
        }
    }
    UiPkgInstalled list[UI_PKG_MAX];
    int n = ui_pkg_state_load(updates_dir, list, UI_PKG_MAX);
    int found = -1;
    for (int i = 0; i < n; i++) if (!strcmp(list[i].type, m.type)) { found = i; break; }
    if (found < 0 && n < UI_PKG_MAX) { found = n++; memset(&list[found], 0, sizeof(list[found])); }
    if (found >= 0) {
        memset(&list[found], 0, sizeof(list[found]));
        copy_str(list[found].type, sizeof(list[found].type), m.type);
        copy_str(list[found].version, sizeof(list[found].version), m.version);
        copy_str(list[found].status, sizeof(list[found].status), m.restart ? "pending" : "active");
        list[found].restart = m.restart;
        copy_str(list[found].backup, sizeof(list[found].backup), backup);
    }
    if (state_save(updates_dir, list, n) != 0) {
        UiPkgInstalled tmpi;
        memset(&tmpi, 0, sizeof(tmpi));
        copy_str(tmpi.backup, sizeof(tmpi.backup), backup);
        restore_package(&tmpi, sysroot, NULL, 0);
        rm_rf(backup);
        rm_rf(tmp);
        set_err(err, errn, "Paketzustand nicht speicherbar.");
        return -1;
    }
    rm_rf(tmp);
    if (out) *out = m;
    return 0;
}

int ui_pkg_mark_started(const char *updates_dir) {
    UiPkgInstalled list[UI_PKG_MAX];
    int n = ui_pkg_state_load(updates_dir, list, UI_PKG_MAX);
    int changed = 0;
    for (int i = 0; i < n; i++) {
        if (!strcmp(list[i].status, "pending")) {
            copy_str(list[i].status, sizeof(list[i].status), "active");
            changed++;
        }
    }
    if (changed) state_save(updates_dir, list, n);
    return changed;
}

int ui_pkg_boot_begin(const char *boot_dir, const char *grub_path,
                      const char *updates_dir, const char *sysroot,
                      const char *running, int fallback_request,
                      UiBootState *st, char *selected, size_t seln) {
    int rc = ui_boot_begin(boot_dir, grub_path, running, fallback_request, st, selected, seln);
    if (rc == UI_BOOT_COMMITTED)
        ui_pkg_mark_started(updates_dir);
    else if (rc == UI_BOOT_ROLLED_BACK) {
        char rolled[UI_PKG_TYPE_LEN] = "";
        ui_pkg_failed_start(updates_dir, sysroot, rolled, sizeof(rolled));
    }
    return rc;
}

int ui_pkg_failed_start(const char *updates_dir, const char *sysroot,
                        char *rolled_type, size_t n) {
    if (rolled_type && n) rolled_type[0] = 0;
    UiPkgInstalled list[UI_PKG_MAX];
    int count = ui_pkg_state_load(updates_dir, list, UI_PKG_MAX);
    int changed = 0;
    for (int i = count - 1; i >= 0; i--) {
        if (strcmp(list[i].status, "pending") != 0) continue;
        restore_package(&list[i], sysroot, NULL, 0);
        copy_str(list[i].status, sizeof(list[i].status), "rolled_back");
        if (rolled_type && n) snprintf(rolled_type, n, "%s", list[i].type);
        changed++;
    }
    if (changed) state_save(updates_dir, list, count);
    return changed;
}
