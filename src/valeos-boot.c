/* valeos-boot: small static helper around ui_boot.c for the initramfs and
 * tests. Commands: status, begin [--fallback], ok <tag>, rollback <tag>,
 * activate <stage.conf>. Reads VALEOS_BOOT_DIR / VALEOS_BOOT_GRUB. */
#define _GNU_SOURCE
#include "ui_boot.h"
#include "ui_pkg.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef VALEOS_VERSION
#define VALEOS_VERSION "dev"
#endif

static void get_paths(char *dir, size_t dn, char *grub, size_t gn) {
    ui_boot_dir_default(dir, dn);
    ui_boot_grub_path(dir, grub, gn);
}

static void print_state(const UiBootState *s) {
    printf("active=%s\nprevious=%s\npending=%s\ntries=%d\nrolled_back=%s\nroot=%s\n",
           s->active, s->previous, s->pending, s->tries, s->rolled_back, s->root);
}

static int do_activate(const char *conf) {
    char dir[320], grub[420];
    get_paths(dir, sizeof(dir), grub, sizeof(grub));
    char version[64] = "", asset[700] = "", sha[80] = "", prev[64] = "";
    FILE *f = fopen(conf, "r");
    if (!f) { fprintf(stderr, "stage.conf not readable: %s\n", conf); return 1; }
    char line[900];
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        if (!strncmp(line, "version=", 8)) snprintf(version, sizeof(version), "%.*s", (int)sizeof(version) - 1, line + 8);
        else if (!strncmp(line, "asset=", 6)) snprintf(asset, sizeof(asset), "%.*s", (int)sizeof(asset) - 1, line + 6);
        else if (!strncmp(line, "sha256=", 7)) snprintf(sha, sizeof(sha), "%.*s", (int)sizeof(sha) - 1, line + 7);
        else if (!strncmp(line, "running=", 8)) snprintf(prev, sizeof(prev), "%.*s", (int)sizeof(prev) - 1, line + 8);
    }
    fclose(f);
    char root[160];
    ui_boot_root_default(root, sizeof(root));
    char err[200] = "";
    int rc = ui_boot_activate(dir, grub, version, asset, sha, prev[0] ? prev : VALEOS_VERSION,
                              root, err, sizeof(err));
    if (rc < 0) { fprintf(stderr, "activate failed: %s\n", err); return 1; }
    printf("BOOT_RESULT=%s\nBOOT_SLOT=%s\n", rc == 0 ? "activated" : (rc == 1 ? "already_active" : "already_pending"), version);
    return 0;
}

int main(int argc, char **argv) {
    char dir[320], grub[420];
    get_paths(dir, sizeof(dir), grub, sizeof(grub));
    UiBootState st;
    int fallback = 0;
    const char *cmd = argc > 1 ? argv[1] : "status";
    for (int i = 2; i < argc; i++) if (!strcmp(argv[i], "--fallback")) fallback = 1;
    if (!strcmp(cmd, "activate")) {
        if (argc < 3) { fprintf(stderr, "usage: valeos-boot activate <stage.conf>\n"); return 2; }
        return do_activate(argv[2]);
    }
    if (!strcmp(cmd, "begin")) {
        char sel[UI_BOOT_MAX_TAG] = "";
        char sysroot[420] = "", updates[460] = "";
        const char *env_sys = getenv("VALEOS_SYSROOT");
        if (env_sys && env_sys[0]) snprintf(sysroot, sizeof(sysroot), "%s", env_sys);
        const char *env_upd = getenv("VALEOS_UPDATE_DIR");
        if (env_upd && env_upd[0]) snprintf(updates, sizeof(updates), "%s", env_upd);
        else if (sysroot[0]) snprintf(updates, sizeof(updates), "%s/var/lib/valeos/updates", sysroot);
        else snprintf(updates, sizeof(updates), "%s", "/var/lib/valeos/updates");
        int rc = ui_pkg_boot_begin(dir, grub, updates, sysroot, VALEOS_VERSION, fallback,
                                   &st, sel, sizeof(sel));
        const char *name = rc == UI_BOOT_TRYING ? "trying" : rc == UI_BOOT_COMMITTED ? "committed" :
                           rc == UI_BOOT_ROLLED_BACK ? "rolled_back" : "active";
        printf("BOOT_RESULT=%s\nBOOT_SLOT=%s\n", name, sel);
        return 0;
    }
    if (!strcmp(cmd, "ok")) {
        if (argc < 3) { fprintf(stderr, "usage: valeos-boot ok <tag>\n"); return 2; }
        int rc = ui_boot_mark_ok(dir, argv[2]);
        printf("BOOT_RESULT=%s\n", rc ? "marked" : "no_pending");
        return 0;
    }
    if (!strcmp(cmd, "rollback")) {
        char from[UI_BOOT_MAX_TAG] = "";
        int rc = ui_boot_rollback(dir, grub, argc > 2 ? argv[2] : VALEOS_VERSION, &st, from, sizeof(from));
        printf("BOOT_RESULT=%s\nBOOT_FROM=%s\n", rc == 1 ? "pending_canceled" : rc == 2 ? "switched" : "none", from);
        return 0;
    }
    if (!strcmp(cmd, "status")) {
        ui_boot_load(dir, &st);
        print_state(&st);
        return 0;
    }
    fprintf(stderr, "usage: valeos-boot status|begin [--fallback]|ok <tag>|rollback <tag>|activate <stage.conf>\n");
    return 2;
}
