/* Boot-slot state machine (0.1.0-beta.14 update round 2): activate a verified
 * staged rootfs as next boot target, keep the running system as fallback,
 * commit on a successful start marker and roll back automatically when the
 * new slot fails to start. Pure file logic; compiled into the shell, the
 * initramfs helper valeos-boot and the host unit tests. */
#include "ui_boot.h"
#include "ui_update.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static void copy_str(char *dst, size_t n, const char *src) {
    if (!dst || n == 0) return;
    if (!src) src = "";
    snprintf(dst, n, "%s", src);
}

static int safe_tag(const char *tag, char *out, size_t n) {
    UiVersion v;
    if (!ui_version_parse(tag, &v)) return 0;
    size_t w = 0;
    if (!tag || !out || n == 0) return 0;
    for (const char *p = tag; *p && w + 1 < n; p++) {
        unsigned char c = (unsigned char)*p;
        out[w++] = (isalnum(c) || c == '.' || c == '-' || c == '_') ? (char)c : '_';
    }
    out[w] = 0;
    return w > 0;
}

static int parent_writable(const char *path) {
    char d[400];
    snprintf(d, sizeof(d), "%s", path);
    char *slash = strrchr(d, '/');
    if (!slash) return 0;
    *slash = 0;
    return access(d[0] ? d : "/", W_OK) == 0;
}

int ui_boot_dir_default(char *out, size_t n) {
    if (!out || n == 0) return -1;
    out[0] = 0;
    const char *ov = getenv("VALEOS_BOOT_DIR");
    if (ov && ov[0]) {
        snprintf(out, n, "%s", ov);
        return 0;
    }
    const char *cand[] = { "/boot/valeos", "/run/valeos/boot", "/tmp/valeos-boot" };
    for (int i = 0; i < 3; i++) {
        if (parent_writable(cand[i]) || access(cand[i], W_OK) == 0) {
            snprintf(out, n, "%s", cand[i]);
            return 0;
        }
    }
    snprintf(out, n, "%s", "/tmp/valeos-boot");
    return 0;
}

void ui_boot_grub_path(const char *dir, char *out, size_t n) {
    if (!out || n == 0) return;
    const char *ov = getenv("VALEOS_BOOT_GRUB");
    if (ov && ov[0]) {
        snprintf(out, n, "%s", ov);
        return;
    }
    if (dir && !strcmp(dir, "/boot/valeos")) {
        snprintf(out, n, "%s", "/boot/grub/valeos-update.cfg");
        return;
    }
    snprintf(out, n, "%s/grub-valeos.cfg", dir ? dir : "");
}

void ui_boot_root_default(char *out, size_t n) {
    if (!out || n == 0) return;
    out[0] = 0;
    const char *ov = getenv("VALEOS_BOOT_ROOT");
    if (ov && ov[0]) {
        snprintf(out, n, "%s", ov);
        return;
    }
    FILE *f = fopen("/proc/cmdline", "r");
    if (!f) return;
    char line[1024] = "";
    if (fgets(line, sizeof(line), f)) {
        const char *p = strstr(line, "valeos.root=");
        if (p) {
            p += strlen("valeos.root=");
            size_t w = 0;
            while (*p && *p != ' ' && *p != '\n' && *p != '\r' && w + 1 < n)
                out[w++] = *p++;
            out[w] = 0;
        }
    }
    fclose(f);
}

static void boot_path(const char *dir, const char *name, char *out, size_t n) {
    snprintf(out, n, "%s/%s", dir ? dir : "", name);
}

static void slot_dir(const char *dir, const char *tag, char *out, size_t n) {
    char safe[UI_BOOT_MAX_TAG + 8];
    safe_tag(tag, safe, sizeof(safe));
    snprintf(out, n, "%s/slots/%s", dir ? dir : "", safe);
}

static int mkdir_p(const char *path) {
    char tmp[420];
    snprintf(tmp, sizeof(tmp), "%s", path);
    size_t len = strlen(tmp);
    if (len == 0) return -1;
    if (tmp[len - 1] == '/') tmp[len - 1] = 0;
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

static void trim_line(char *s) {
    size_t l = strlen(s);
    while (l && (s[l - 1] == '\n' || s[l - 1] == '\r' || s[l - 1] == ' ' || s[l - 1] == '\t')) s[--l] = 0;
}

int ui_boot_load(const char *dir, UiBootState *st) {
    if (!st) return -1;
    memset(st, 0, sizeof(*st));
    if (!dir || !dir[0]) return -1;
    char path[420];
    boot_path(dir, "boot.conf", path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        trim_line(line);
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if (!strcmp(k, "active")) copy_str(st->active, sizeof(st->active), v);
        else if (!strcmp(k, "previous")) copy_str(st->previous, sizeof(st->previous), v);
        else if (!strcmp(k, "pending")) copy_str(st->pending, sizeof(st->pending), v);
        else if (!strcmp(k, "tries")) st->tries = atoi(v);
        else if (!strcmp(k, "rolled_back")) copy_str(st->rolled_back, sizeof(st->rolled_back), v);
        else if (!strcmp(k, "root")) copy_str(st->root, sizeof(st->root), v);
    }
    fclose(f);
    if (st->tries < 0) st->tries = 0;
    return 0;
}

int ui_boot_save(const char *dir, const UiBootState *st) {
    if (!dir || !dir[0] || !st) return -1;
    if (mkdir_p(dir) != 0) return -1;
    char path[420], tmp[440];
    boot_path(dir, "boot.conf", path, sizeof(path));
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return -1;
    fprintf(f, "active=%s\nprevious=%s\npending=%s\ntries=%d\nrolled_back=%s\nroot=%s\n",
            st->active, st->previous, st->pending, st->tries, st->rolled_back, st->root);
    if (fclose(f) != 0) { unlink(tmp); return -1; }
    if (rename(tmp, path) != 0) { unlink(tmp); return -1; }
    return 0;
}

static int regular_nonempty(const char *path) {
    struct stat sb;
    return stat(path, &sb) == 0 && S_ISREG(sb.st_mode) && sb.st_size > 0;
}

static int slot_kernel_files(const char *dir, const char *tag, char *kpath, size_t kn,
                             char *ipath, size_t in) {
    if (!dir || !tag || !tag[0]) return 0;
    char sd[420];
    slot_dir(dir, tag, sd, sizeof(sd));
    if (kpath && kn) snprintf(kpath, kn, "%s/vmlinuz-lts", sd);
    if (ipath && in) snprintf(ipath, in, "%s/initramfs.img", sd);
    char kp[440], ip[440];
    snprintf(kp, sizeof(kp), "%s/vmlinuz-lts", sd);
    snprintf(ip, sizeof(ip), "%s/initramfs.img", sd);
    return regular_nonempty(kp) && regular_nonempty(ip);
}

static int slot_present(const char *dir, const char *tag) {
    if (!dir || !tag || !tag[0]) return 0;
    UiVersion v;
    if (!ui_version_parse(tag, &v)) return 0;
    char sd[420], rf[440];
    slot_dir(dir, tag, sd, sizeof(sd));
    snprintf(rf, sizeof(rf), "%s/rootfs.squashfs", sd);
    if (regular_nonempty(rf)) return 1;
    return slot_kernel_files(dir, tag, NULL, 0, NULL, 0);
}

/* GRUB path of the slot kernel/initramfs when the slot is a system package
 * slot; returns 0 for classic rootfs.squashfs slots (global kernel is used). */
static int slot_grub_files(const char *dir, const char *tag, char *kpath, size_t kn,
                           char *ipath, size_t in) {
    if (!slot_kernel_files(dir, tag, NULL, 0, NULL, 0)) return 0;
    char safe[UI_BOOT_MAX_TAG + 8];
    if (!safe_tag(tag, safe, sizeof(safe))) return 0;
    if (kpath && kn) snprintf(kpath, kn, "/boot/valeos/slots/%s/vmlinuz-lts", safe);
    if (ipath && in) snprintf(ipath, in, "/boot/valeos/slots/%s/initramfs.img", safe);
    return 1;
}

int ui_boot_write_grub(const char *dir, const UiBootState *st, const char *grub_path,
                       const char *running) {
    if (!st || !grub_path || !grub_path[0]) return -1;
    char newtag[UI_BOOT_MAX_TAG], oldtag[UI_BOOT_MAX_TAG];
    copy_str(newtag, sizeof(newtag), st->pending[0] ? st->pending : st->active);
    copy_str(oldtag, sizeof(oldtag), st->pending[0] ? st->active : st->previous);
    if (!oldtag[0]) copy_str(oldtag, sizeof(oldtag), running);
    if (!newtag[0]) copy_str(newtag, sizeof(newtag), running);
    const char *root = st->root[0] ? st->root : "";
    char args[420];
    if (root[0]) {
        snprintf(args, sizeof(args),
                 "quiet loglevel=3 vt.global_cursor_default=0 valeos.root=%s console=ttyS0,115200 fbcon=nodefer initcall_blacklist=simpledrm_platform_driver_init",
                 root);
    } else {
        snprintf(args, sizeof(args),
                 "quiet loglevel=3 vt.global_cursor_default=0 console=ttyS0,115200 fbcon=nodefer initcall_blacklist=simpledrm_platform_driver_init");
    }
    char tmp[440];
    snprintf(tmp, sizeof(tmp), "%s.tmp", grub_path);
    FILE *f = fopen(tmp, "w");
    if (!f) return -1;
    char new_kernel[440] = "/boot/vmlinuz-lts", new_initrd[440] = "/boot/initramfs.img";
    char old_kernel[440] = "/boot/vmlinuz-lts", old_initrd[440] = "/boot/initramfs.img";
    slot_grub_files(dir, newtag, new_kernel, sizeof(new_kernel), new_initrd, sizeof(new_initrd));
    slot_grub_files(dir, oldtag, old_kernel, sizeof(old_kernel), old_initrd, sizeof(old_initrd));
    fprintf(f, "# Generated by valeos-boot (%s). Do not edit.\n", dir ? dir : "");
    fprintf(f, "menuentry \"ValeOS %s (%s)\" {\n", newtag, st->pending[0] ? "Update" : "Aktiv");
    fprintf(f, "  search --no-floppy --file --set=root /boot/valeos/boot.conf\n");
    fprintf(f, "  linux %s %s valeos.slot=%s\n", new_kernel, args, newtag);
    fprintf(f, "  initrd %s\n}\n", new_initrd);
    fprintf(f, "menuentry \"ValeOS %s (Rueckfall)\" {\n", oldtag);
    fprintf(f, "  search --no-floppy --file --set=root /boot/valeos/boot.conf\n");
    fprintf(f, "  linux %s %s valeos.fallback=1\n", old_kernel, args);
    fprintf(f, "  initrd %s\n}\n", old_initrd);
    if (fclose(f) != 0) { unlink(tmp); return -1; }
    if (rename(tmp, grub_path) != 0) { unlink(tmp); return -1; }
    return 0;
}

static int copy_file(const char *src, const char *dst, char *err, size_t errn) {
    FILE *in = fopen(src, "rb");
    if (!in) {
        if (err) snprintf(err, errn, "Update-Datei nicht lesbar.");
        return -1;
    }
    FILE *out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        if (err) snprintf(err, errn, "Boot-Ziel nicht schreibbar.");
        return -1;
    }
    unsigned char buf[8192];
    size_t n;
    int bad = 0;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) { bad = 1; break; }
    }
    if (ferror(in)) bad = 1;
    if (fclose(out) != 0) bad = 1;
    fclose(in);
    if (bad) {
        unlink(dst);
        if (err) snprintf(err, errn, "Boot-Ziel nicht schreibbar.");
        return -1;
    }
    return 0;
}

static int suffix_ci(const char *s, const char *suf) {
    size_t a = strlen(s), b = strlen(suf);
    if (a < b) return 0;
    for (size_t i = 0; i < b; i++)
        if (tolower((unsigned char)s[a - b + i]) != tolower((unsigned char)suf[i])) return 0;
    return 1;
}

int ui_boot_activate(const char *dir, const char *grub_path, const char *tag,
                     const char *asset, const char *expected_sha,
                     const char *running, const char *root,
                     char *err, size_t errn) {
    if (err && errn) err[0] = 0;
    char safe[UI_BOOT_MAX_TAG + 8];
    if (!dir || !dir[0] || !tag || !safe_tag(tag, safe, sizeof(safe))) {
        if (err) snprintf(err, errn, "Ungueltige Update-Version.");
        return -1;
    }
    if (!asset || !asset[0] || !(suffix_ci(asset, ".squashfs") || suffix_ci(asset, ".sqfs"))) {
        if (err) snprintf(err, errn, "Release enthaelt kein Rootfs-Update (.squashfs).");
        return -1;
    }
    char exp[65] = "";
    if (!expected_sha || !ui_update_parse_sha(expected_sha, exp)) {
        if (err) snprintf(err, errn, "Pruefsumme fehlt.");
        return -1;
    }
    UiBootState st;
    ui_boot_load(dir, &st);
    if (!strcmp(st.active, tag)) return 1;
    if (!strcmp(st.pending, tag)) return 2;
    char actual[65] = "";
    if (ui_sha256_file(asset, actual) != 0) {
        if (err) snprintf(err, errn, "Update-Datei nicht lesbar.");
        return -1;
    }
    if (strcmp(actual, exp) != 0) {
        if (err) snprintf(err, errn, "Pruefsumme stimmt nicht. Aktivierung abgelehnt.");
        return -1;
    }
    char sd[420], dst[460], part[480], meta[480];
    slot_dir(dir, tag, sd, sizeof(sd));
    if (mkdir_p(sd) != 0) {
        if (err) snprintf(err, errn, "Boot-Ziel nicht schreibbar.");
        return -1;
    }
    snprintf(dst, sizeof(dst), "%s/rootfs.squashfs", sd);
    snprintf(part, sizeof(part), "%s.part", dst);
    if (copy_file(asset, part, err, errn) != 0) return -1;
    size_t saved = 0;
    {
        FILE *f = fopen(part, "rb");
        if (f) {
            if (fseek(f, 0, SEEK_END) == 0) saved = (size_t)ftell(f);
            fclose(f);
        }
    }
    if (rename(part, dst) != 0) {
        unlink(part);
        if (err) snprintf(err, errn, "Boot-Ziel nicht ablegbar.");
        return -1;
    }
    snprintf(meta, sizeof(meta), "%s/slot.conf", sd);
    FILE *mf = fopen(meta, "w");
    if (mf) {
        fprintf(mf, "version=%s\nsha256=%s\nsize=%zu\n", tag, actual, saved);
        fclose(mf);
    }
    char cur[UI_BOOT_MAX_TAG];
    copy_str(cur, sizeof(cur), st.active[0] ? st.active : (running ? running : ""));
    if (st.active[0] && st.previous[0] && !strcmp(st.active, st.previous)) {
        /* keep an older fallback only if it differs from the new target */
    }
    if (!st.active[0] && cur[0]) copy_str(st.active, sizeof(st.active), cur);
    if (cur[0] && strcmp(cur, tag) != 0) copy_str(st.previous, sizeof(st.previous), cur);
    copy_str(st.pending, sizeof(st.pending), tag);
    st.tries = 0;
    st.rolled_back[0] = 0;
    if (root && root[0]) copy_str(st.root, sizeof(st.root), root);
    if (ui_boot_save(dir, &st) != 0) {
        if (err) snprintf(err, errn, "Boot-Zustand nicht speicherbar.");
        return -1;
    }
    if (grub_path && grub_path[0]) ui_boot_write_grub(dir, &st, grub_path, running);
    return 0;
}

static void marker_clear(const char *dir);

int ui_boot_activate_pkg(const char *dir, const char *grub_path, const char *tag,
                         const char *kernel_file, const char *initramfs_file,
                         const char *running, const char *root,
                         char *err, size_t errn) {
    if (err && errn) err[0] = 0;
    UiVersion v;
    char safe[UI_BOOT_MAX_TAG + 8];
    if (!dir || !dir[0] || !tag || !tag[0] || !safe_tag(tag, safe, sizeof(safe)) ||
        !ui_version_parse(tag, &v)) {
        if (err) snprintf(err, errn, "Ungueltiger Boot-Tag.");
        return -1;
    }
    if (!kernel_file || !initramfs_file || !regular_nonempty(kernel_file) ||
        !regular_nonempty(initramfs_file)) {
        if (err) snprintf(err, errn, "Kernel oder Initramfs fehlt im Systempaket.");
        return -1;
    }
    UiBootState st;
    ui_boot_load(dir, &st);
    char sd[420];
    slot_dir(dir, tag, sd, sizeof(sd));
    if (!strcmp(st.pending, tag) && slot_present(dir, tag)) return 2;
    if (mkdir_p(sd) != 0) {
        if (err) snprintf(err, errn, "Boot-Slot nicht anlegbar.");
        return -1;
    }
    char kdst[440], idst[440], kpart[460], ipart[460];
    snprintf(kdst, sizeof(kdst), "%s/vmlinuz-lts", sd);
    snprintf(idst, sizeof(idst), "%s/initramfs.img", sd);
    snprintf(kpart, sizeof(kpart), "%s.part", kdst);
    snprintf(ipart, sizeof(ipart), "%s.part", idst);
    if (copy_file(kernel_file, kpart, err, errn) != 0 ||
        copy_file(initramfs_file, ipart, err, errn) != 0) {
        unlink(kpart);
        unlink(ipart);
        if (err && !err[0]) snprintf(err, errn, "Boot-Slot nicht beschreibbar.");
        return -1;
    }
    if (rename(kpart, kdst) != 0 || rename(ipart, idst) != 0) {
        unlink(kpart);
        unlink(ipart);
        if (err) snprintf(err, errn, "Boot-Slot nicht ablegbar.");
        return -1;
    }
    char meta[460];
    snprintf(meta, sizeof(meta), "%s/slot.conf", sd);
    FILE *mf = fopen(meta, "w");
    if (mf) {
        fprintf(mf, "version=%s\nkind=package\nkernel=%s\ninitramfs=%s\n", tag, kdst, idst);
        fclose(mf);
    }
    if (!st.active[0] && running && running[0]) copy_str(st.active, sizeof(st.active), running);
    if (st.active[0] && strcmp(st.active, tag) != 0) copy_str(st.previous, sizeof(st.previous), st.active);
    copy_str(st.pending, sizeof(st.pending), tag);
    st.tries = 0;
    st.rolled_back[0] = 0;
    if (root && root[0]) copy_str(st.root, sizeof(st.root), root);
    marker_clear(dir);
    if (ui_boot_save(dir, &st) != 0) {
        if (err) snprintf(err, errn, "Boot-Zustand nicht speicherbar.");
        return -1;
    }
    if (grub_path && grub_path[0]) ui_boot_write_grub(dir, &st, grub_path, running);
    return 0;
}

static int tag_versions_equal(const char *a, const char *b) {
    if (!a || !b) return 0;
    if (!strcmp(a, b)) return 1;
    UiVersion va, vb;
    if (!ui_version_parse(a, &va) || !ui_version_parse(b, &vb)) return 0;
    return ui_version_cmp(&va, &vb) == 0;
}

static int marker_matches(const char *dir, const char *tag) {
    char path[420];
    boot_path(dir, "boot.ok", path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[UI_BOOT_MAX_TAG + 8] = "";
    if (!fgets(line, sizeof(line), f)) { fclose(f); return 0; }
    fclose(f);
    trim_line(line);
    return tag && tag_versions_equal(line, tag);
}

static void marker_clear(const char *dir) {
    char path[420];
    boot_path(dir, "boot.ok", path, sizeof(path));
    unlink(path);
}

int ui_boot_begin(const char *dir, const char *grub_path, const char *running,
                  int fallback_request, UiBootState *st,
                  char *selected, size_t seln) {
    if (selected && seln) selected[0] = 0;
    UiBootState local;
    UiBootState *s = st ? st : &local;
    ui_boot_load(dir, s);
    if (!s->active[0] && running && running[0]) copy_str(s->active, sizeof(s->active), running);
    if (fallback_request) {
        if (s->pending[0]) {
            copy_str(s->rolled_back, sizeof(s->rolled_back), s->pending);
            s->pending[0] = 0;
            s->tries = 0;
        }
        ui_boot_save(dir, s);
        if (grub_path && grub_path[0]) ui_boot_write_grub(dir, s, grub_path, running);
        return UI_BOOT_ROLLED_BACK;
    }
    if (!s->pending[0]) {
        if (slot_present(dir, s->active) && selected && seln)
            snprintf(selected, seln, "%s", s->active);
        return UI_BOOT_ACTIVE;
    }
    if (!slot_present(dir, s->pending)) {
        copy_str(s->rolled_back, sizeof(s->rolled_back), s->pending);
        s->pending[0] = 0;
        s->tries = 0;
        marker_clear(dir);
        ui_boot_save(dir, s);
        if (grub_path && grub_path[0]) ui_boot_write_grub(dir, s, grub_path, running);
        if (slot_present(dir, s->active) && selected && seln)
            snprintf(selected, seln, "%s", s->active);
        return UI_BOOT_ROLLED_BACK;
    }
    if (marker_matches(dir, s->pending)) {
        char old[UI_BOOT_MAX_TAG];
        copy_str(old, sizeof(old), s->active);
        copy_str(s->active, sizeof(s->active), s->pending);
        if (old[0] && strcmp(old, s->pending) != 0) copy_str(s->previous, sizeof(s->previous), old);
        s->pending[0] = 0;
        s->tries = 0;
        s->rolled_back[0] = 0;
        marker_clear(dir);
        ui_boot_save(dir, s);
        if (grub_path && grub_path[0]) ui_boot_write_grub(dir, s, grub_path, running);
        if (selected && seln) snprintf(selected, seln, "%s", s->active);
        return UI_BOOT_COMMITTED;
    }
    if (s->tries > 0) {
        copy_str(s->rolled_back, sizeof(s->rolled_back), s->pending);
        s->pending[0] = 0;
        s->tries = 0;
        ui_boot_save(dir, s);
        if (grub_path && grub_path[0]) ui_boot_write_grub(dir, s, grub_path, running);
        if (slot_present(dir, s->active) && selected && seln)
            snprintf(selected, seln, "%s", s->active);
        return UI_BOOT_ROLLED_BACK;
    }
    s->tries = 1;
    ui_boot_save(dir, s);
    if (selected && seln) snprintf(selected, seln, "%s", s->pending);
    return UI_BOOT_TRYING;
}

int ui_boot_mark_ok(const char *dir, const char *running) {
    if (!dir || !dir[0] || !running || !running[0]) return 0;
    UiBootState st;
    if (ui_boot_load(dir, &st) != 0) return 0;
    if (!st.pending[0] || !tag_versions_equal(st.pending, running)) return 0;
    if (mkdir_p(dir) != 0) return 0;
    char path[420], tmp[440];
    boot_path(dir, "boot.ok", path, sizeof(path));
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return 0;
    fprintf(f, "%s\n", running);
    if (fclose(f) != 0) { unlink(tmp); return 0; }
    if (rename(tmp, path) != 0) { unlink(tmp); return 0; }
    return 1;
}

int ui_boot_rollback(const char *dir, const char *grub_path, const char *running,
                     UiBootState *st, char *from, size_t fromn) {
    if (from && fromn) from[0] = 0;
    UiBootState local;
    UiBootState *s = st ? st : &local;
    ui_boot_load(dir, s);
    if (!s->active[0] && running && running[0]) copy_str(s->active, sizeof(s->active), running);
    if (s->pending[0]) {
        copy_str(s->rolled_back, sizeof(s->rolled_back), s->pending);
        if (from && fromn) snprintf(from, fromn, "%s", s->pending);
        s->pending[0] = 0;
        s->tries = 0;
        marker_clear(dir);
        ui_boot_save(dir, s);
        if (grub_path && grub_path[0]) ui_boot_write_grub(dir, s, grub_path, running);
        return 1;
    }
    if (s->previous[0] && strcmp(s->previous, s->active) != 0) {
        char old[UI_BOOT_MAX_TAG];
        copy_str(old, sizeof(old), s->active);
        if (from && fromn) snprintf(from, fromn, "%s", old);
        copy_str(s->active, sizeof(s->active), s->previous);
        copy_str(s->previous, sizeof(s->previous), old);
        s->rolled_back[0] = 0;
        s->tries = 0;
        marker_clear(dir);
        ui_boot_save(dir, s);
        if (grub_path && grub_path[0]) ui_boot_write_grub(dir, s, grub_path, running);
        return 2;
    }
    return 0;
}

int ui_boot_dir_writable(const char *dir) {
    if (!dir || !dir[0]) return 0;
    if (access(dir, W_OK) == 0) return 1;
    return parent_writable(dir);
}
