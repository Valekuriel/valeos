/* Host tests for the ValeOS store logic: index and manifest parsing,
 * dependency checks, verified install/remove, icon validation and rejection of
 * bad checksum, wrong key, key_id mismatch, bad path, bad icon and tampering. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "ui_store.h"
#include "ui_update.h"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

static int file_exists(const char *p) { return access(p, F_OK) == 0; }

static int file_has(const char *p, const char *needle) {
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    char buf[4096];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    return strstr(buf, needle) != NULL;
}

static int read_text(const char *p, char *out, size_t n) {
    if (!out || n == 0) return -1;
    out[0] = 0;
    FILE *f = fopen(p, "rb");
    if (!f) return -1;
    size_t rd = fread(out, 1, n - 1, f);
    out[rd] = 0;
    fclose(f);
    return 0;
}

static void manifest_text(const char *id, const char *version, const char *icon,
                          const char *depends, const char *key_id, char *out, size_t n) {
    snprintf(out, n,
             "format=1\nid=%s\nname=Test\ndescription=Test app\nversion=%s\nicon=%s\n"
             "entry=usr/share/valeos/apps/%s/run.sh\ndepends=%s\ncategory=System\nrequires=0.1.0-beta.14\n"
             "key_id=%s\nsize=10\nfiles=1\n",
             id, version, icon, id, depends, key_id);
}

static void fresh_dirs(const char *work, const char *tag, char *store, size_t sn,
                       char *root, size_t rn) {
    snprintf(store, sn, "%s/%s/state", work, tag);
    snprintf(root, rn, "%s/%s/root", work, tag);
    char cmd[1200];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s/%s' && mkdir -p '%s' '%s'", work, tag, store, root);
    CHECK(system(cmd) == 0);
}

int main(int argc, char **argv) {
    if (argc < 13) {
        printf("usage: test_store <feed> <work> <pubkey> <wrong_pub> <key_id> "
               "<badkeyid.vapp> <badkeyid.sig> <badpath.vapp> <badpath.sig> "
               "<badicon.vapp> <badicon.sig> <updates_feed>\n");
        return 2;
    }
    const char *feed = argv[1], *work = argv[2], *pub = argv[3], *wrong_pub = argv[4];
    const char *key_id = argv[5];
    const char *badkeyid = argv[6], *badkeyid_sig = argv[7];
    const char *badpath = argv[8], *badpath_sig = argv[9];
    const char *badicon = argv[10], *badicon_sig = argv[11];
    const char *updates = argv[12];
    char err[240] = "";

    /* ---- manifest parsing ---- */
    char txt[2048];
    UiStoreManifest m;
    manifest_text("basis", "1.0.0", "icon.ppm", "", key_id, txt, sizeof(txt));
    CHECK(ui_store_parse_manifest(txt, &m) == 1);
    CHECK(!strcmp(m.id, "basis") && !strcmp(m.version, "1.0.0") && !strcmp(m.icon, "icon.ppm"));
    CHECK(m.files == 1 && m.size == 10 && !strcmp(m.key_id, key_id));
    CHECK(!strcmp(m.category, "System"));
    {
        char badcat[2048];
        snprintf(badcat, sizeof(badcat), "%s", txt);
        char *c = strstr(badcat, "category=System");
        CHECK(c != NULL);
        if (c) c[9] = '\x01';
        CHECK(ui_store_parse_manifest(badcat, &m) == 0);
    }
    manifest_text("basis", "1.0.0", "icon.ppm", "notizen>=1.0.0,rechner", key_id, txt, sizeof(txt));
    CHECK(ui_store_parse_manifest(txt, &m) == 1 && m.depends[0]);
    manifest_text("Basis", "1.0.0", "icon.ppm", "", key_id, txt, sizeof(txt));
    CHECK(ui_store_parse_manifest(txt, &m) == 0);
    manifest_text("basis", "1.0", "icon.ppm", "", key_id, txt, sizeof(txt));
    CHECK(ui_store_parse_manifest(txt, &m) == 0);
    manifest_text("basis", "1.0.0", "icon.png", "", key_id, txt, sizeof(txt));
    CHECK(ui_store_parse_manifest(txt, &m) == 0);
    manifest_text("basis", "1.0.0", "sub/icon.ppm", "", key_id, txt, sizeof(txt));
    CHECK(ui_store_parse_manifest(txt, &m) == 0);
    manifest_text("basis", "1.0.0", "icon.ppm", "basis>>1", key_id, txt, sizeof(txt));
    CHECK(ui_store_parse_manifest(txt, &m) == 0);
    manifest_text("basis", "1.0.0", "icon.ppm", "basis,", key_id, txt, sizeof(txt));
    CHECK(ui_store_parse_manifest(txt, &m) == 0);
    manifest_text("basis", "1.0.0", "icon.ppm", ",basis", key_id, txt, sizeof(txt));
    CHECK(ui_store_parse_manifest(txt, &m) == 0);
    CHECK(ui_store_id_ok("basis") && ui_store_id_ok("notizen-plus_2"));
    CHECK(!ui_store_id_ok("") && !ui_store_id_ok("Basis") && !ui_store_id_ok("../basis") && !ui_store_id_ok("a/b"));
    CHECK(ui_store_depends_ok("") && ui_store_depends_ok("basis") && ui_store_depends_ok("basis>=1.0.0,rechner>=0.5.0"));
    CHECK(!ui_store_depends_ok("basis>=") && !ui_store_depends_ok("basis ,rechner"));

    /* ---- dependency check ---- */
    UiStoreInstalled inst[4];
    memset(inst, 0, sizeof(inst));
    char missing[UI_STORE_DEP_LEN] = "";
    CHECK(!ui_store_deps_ok("basis>=1.0.0", inst, 0, missing, sizeof(missing)));
    CHECK(!strcmp(missing, "basis>=1.0.0"));
    snprintf(inst[0].id, sizeof(inst[0].id), "basis");
    snprintf(inst[0].version, sizeof(inst[0].version), "1.0.0");
    CHECK(ui_store_deps_ok("basis>=1.0.0", inst, 1, missing, sizeof(missing)));
    CHECK(ui_store_deps_ok("basis", inst, 1, missing, sizeof(missing)));
    CHECK(!ui_store_deps_ok("basis>=2.0.0", inst, 1, missing, sizeof(missing)));
    CHECK(!strcmp(missing, "basis>=2.0.0"));
    snprintf(inst[0].version, sizeof(inst[0].version), "0.9.0");
    CHECK(!ui_store_deps_ok("basis>=1.0.0", inst, 1, missing, sizeof(missing)));
    snprintf(inst[0].version, sizeof(inst[0].version), "1.0.0");
    CHECK(!ui_store_deps_ok("basis>=1.0.0,rechner", inst, 1, missing, sizeof(missing)));
    CHECK(!strcmp(missing, "rechner"));

    /* ---- store index ---- */
    char idxpath[600], idxbuf[8192];
    snprintf(idxpath, sizeof(idxpath), "%s/store.idx", feed);
    CHECK(read_text(idxpath, idxbuf, sizeof(idxbuf)) == 0);
    UiStoreApp apps[UI_STORE_MAX];
    int n = ui_store_parse_index(idxbuf, apps, UI_STORE_MAX);
    CHECK(n == 3);
    CHECK(!strcmp(apps[0].id, "basis") && !strcmp(apps[0].version, "1.0.0") && !apps[0].depends[0]);
    CHECK(!strcmp(apps[0].category, "System"));
    CHECK(!strcmp(apps[1].id, "notizen") && !strcmp(apps[1].depends, "basis>=1.0.0"));
    CHECK(!strcmp(apps[1].category, "Buero"));
    CHECK(!strcmp(apps[2].id, "rechner") && !strcmp(apps[2].version, "1.2.0"));
    CHECK(!strcmp(apps[2].category, "Werkzeuge"));
    for (int i = 0; i < n; i++) {
        CHECK(strlen(apps[i].sha256) == 64 && apps[i].size > 0 && strstr(apps[i].file, ".vapp"));
    }
    /* Old 9-field index lines stay readable (empty category). */
    {
        UiStoreApp old[2];
        char oldidx[512];
        snprintf(oldidx, sizeof(oldidx), "format=1\nAPP\tbasis\t1.0.0\tB\tD\tx.vapp\t%s\t1\t\n", apps[0].sha256);
        CHECK(ui_store_parse_index(oldidx, old, 2) == 1 && !old[0].category[0]);
    }

    /* ---- multi-source config, merge, filter, categories, update detect ---- */
    CHECK(ui_store_source_valid("/usr/share/valeos/store"));
    CHECK(ui_store_source_valid("https://example.test/store"));
    CHECK(ui_store_source_valid("file:///srv/store"));
    CHECK(!ui_store_source_valid("") && !ui_store_source_valid("relative/path") &&
          !ui_store_source_valid("http://") && !ui_store_source_valid("/tmp/with space"));
    {
        char cfg[700], line2[8192], cfg2[700];
        snprintf(cfg, sizeof(cfg), "%s/sources.conf", work);
        FILE *cf = fopen(cfg, "w");
        CHECK(cf != NULL);
        if (cf) {
            fprintf(cf, "# comment\nsource=/tmp/one/\nsource=/tmp/two\nsource=/tmp/one\nsource=bad\nsource=/tmp/with space\n");
            fclose(cf);
        }
        UiStoreSource srcs[UI_STORE_SOURCES_MAX];
        int sn = ui_store_sources_load(cfg, srcs, UI_STORE_SOURCES_MAX);
        CHECK(sn == 2 && !strcmp(srcs[0].source, "/tmp/one") && !strcmp(srcs[1].source, "/tmp/two"));
        srcs[0].ok = 1;
        CHECK(ui_store_sources_save(cfg, srcs, 2) == 0);
        UiStoreSource reload[UI_STORE_SOURCES_MAX];
        CHECK(ui_store_sources_load(cfg, reload, UI_STORE_SOURCES_MAX) == 2);
        CHECK(ui_store_sources_save(cfg, reload, 0) == 0);
        CHECK(ui_store_sources_load(cfg, reload, UI_STORE_SOURCES_MAX) == 0);
        snprintf(cfg2, sizeof(cfg2), "%s/missing.conf", work);
        CHECK(ui_store_sources_load(cfg2, reload, UI_STORE_SOURCES_MAX) == 1);
        CHECK(!strcmp(reload[0].source, "/usr/share/valeos/store"));
        snprintf(line2, sizeof(line2), "%s/store.idx", updates);
        char upbuf[8192];
        CHECK(read_text(line2, upbuf, sizeof(upbuf)) == 0);
        UiStoreApp upapps[UI_STORE_MAX];
        int upn = ui_store_parse_index(upbuf, upapps, UI_STORE_MAX);
        CHECK(upn == 3);
        UiStoreApp merged[UI_STORE_MAX];
        memset(merged, 0, sizeof(merged));
        int mn = ui_store_merge_apps(merged, 0, UI_STORE_MAX, apps, n, "/feed/base");
        mn = ui_store_merge_apps(merged, mn, UI_STORE_MAX, upapps, upn, "/feed/updates");
        CHECK(mn == 3);
        CHECK(!strcmp(merged[0].version, "1.1.0") && !strcmp(merged[0].source, "/feed/updates"));
        CHECK(!strcmp(merged[1].version, "1.1.0") && !strcmp(merged[2].version, "1.3.0"));
        /* Merging the older feed again keeps the newer versions. */
        mn = ui_store_merge_apps(merged, mn, UI_STORE_MAX, apps, n, "/feed/base");
        CHECK(mn == 3 && !strcmp(merged[0].version, "1.1.0") && !strcmp(merged[0].source, "/feed/updates"));
        /* Filter by name (case-insensitive) and category. */
        int flt[UI_STORE_MAX];
        CHECK(ui_store_filter_apps(merged, mn, "BASIS", "", flt, UI_STORE_MAX) == 1 && flt[0] == 0);
        CHECK(ui_store_filter_apps(merged, mn, "", "Buero", flt, UI_STORE_MAX) == 1 && flt[0] == 1);
        CHECK(ui_store_filter_apps(merged, mn, "er", "", flt, UI_STORE_MAX) == 1 && flt[0] == 2);
        CHECK(ui_store_filter_apps(merged, mn, "nope", "", flt, UI_STORE_MAX) == 0);
        char cats[8][UI_STORE_CATEGORY_LEN];
        int cn = ui_store_categories(merged, mn, cats, 8);
        CHECK(cn == 3 && !strcmp(cats[0], "System") && !strcmp(cats[1], "Buero") &&
              !strcmp(cats[2], "Werkzeuge"));
        UiStoreInstalled insts[2];
        memset(insts, 0, sizeof(insts));
        snprintf(insts[0].id, sizeof(insts[0].id), "basis");
        snprintf(insts[0].version, sizeof(insts[0].version), "1.0.0");
        CHECK(ui_store_update_available(&merged[0], insts, 1) == 1);
        CHECK(ui_store_update_available(&merged[1], insts, 1) == 0);
        snprintf(insts[0].version, sizeof(insts[0].version), "1.1.0");
        CHECK(ui_store_update_available(&merged[0], insts, 1) == 0);
        snprintf(insts[0].version, sizeof(insts[0].version), "2.0.0");
        CHECK(ui_store_update_available(&merged[0], insts, 1) == 0);
    }
    UiStoreApp badapps[4];
    CHECK(ui_store_parse_index("format=1\nAPP\tbad\n", badapps, 4) == -1);
    CHECK(ui_store_parse_index("APP\tbasis\t1.0.0\tB\tD\tx.vapp\t123\t1\t\n", badapps, 4) == -1);
    CHECK(ui_store_parse_index("format=1\n", badapps, 4) == 0);

    /* ---- manifest from package ---- */
    char basis_vapp[600], notizen_vapp[600], rechner_vapp[600];
    snprintf(basis_vapp, sizeof(basis_vapp), "%s/%s", feed, apps[0].file);
    snprintf(notizen_vapp, sizeof(notizen_vapp), "%s/%s", feed, apps[1].file);
    snprintf(rechner_vapp, sizeof(rechner_vapp), "%s/%s", feed, apps[2].file);
    CHECK(ui_store_read_manifest(basis_vapp, &m, err, sizeof(err)) == 0);
    CHECK(!strcmp(m.id, "basis") && !strcmp(m.icon, "icon.ppm") && m.files == 2 && m.size > 0);
    CHECK(!strcmp(m.key_id, key_id) && !m.depends[0] && !strcmp(m.category, "System"));
    CHECK(ui_store_read_manifest(notizen_vapp, &m, err, sizeof(err)) == 0);
    CHECK(!strcmp(m.id, "notizen") && !strcmp(m.depends, "basis>=1.0.0"));

    /* ---- install, dependency, remove ---- */
    char store[700], root[700], p[1200], line[4096];
    fresh_dirs(work, "a", store, sizeof(store), root, sizeof(root));
    char basis_sig[620], notizen_sig[620];
    snprintf(basis_sig, sizeof(basis_sig), "%s.sig", basis_vapp);
    snprintf(notizen_sig, sizeof(notizen_sig), "%s.sig", notizen_vapp);
    UiStoreInstalled list[UI_STORE_MAX];

    /* notizen requires basis: rejected before any file is written. */
    err[0] = 0;
    CHECK(ui_store_install(notizen_vapp, notizen_sig, apps[1].sha256, apps[1].version, pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Abhaengigkeit fehlt: basis>=1.0.0") != NULL);
    snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/notizen", root);
    CHECK(!file_exists(p));
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 0);

    /* basis installs with manifest, files, state and cached icon. */
    err[0] = 0;
    CHECK(ui_store_install(basis_vapp, basis_sig, apps[0].sha256, apps[0].version, pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) == 0);
    CHECK(!strcmp(m.id, "basis") && m.files == 2);
    snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/basis/README.txt", root);
    CHECK(file_has(p, "Basis-Demo 1.0.0"));
    snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/basis/run.sh", root);
    struct stat sb;
    CHECK(stat(p, &sb) == 0 && (sb.st_mode & 0111) != 0);
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 1);
    CHECK(!strcmp(list[0].id, "basis") && !strcmp(list[0].version, "1.0.0"));
    CHECK(!strcmp(list[0].icon, "icon.ppm") && !strcmp(list[0].entry, "usr/share/valeos/apps/basis/run.sh"));
    snprintf(p, sizeof(p), "%s/icons/basis.ppm", store);
    CHECK(file_exists(p));

    /* Same version again is rejected. */
    err[0] = 0;
    CHECK(ui_store_install(basis_vapp, basis_sig, apps[0].sha256, apps[0].version, pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) != 0);
    CHECK(strstr(err, "bereits installiert") != NULL);

    /* Update: newer signed package overlays files and keeps user data. */
    char upbasis_vapp[700], upbasis_sig[720], upbuf2[8192], upidx[700];
    snprintf(upidx, sizeof(upidx), "%s/store.idx", updates);
    CHECK(read_text(upidx, upbuf2, sizeof(upbuf2)) == 0);
    UiStoreApp upapps[UI_STORE_MAX];
    int upn = ui_store_parse_index(upbuf2, upapps, UI_STORE_MAX);
    CHECK(upn == 3);
    snprintf(upbasis_vapp, sizeof(upbasis_vapp), "%s/%s", updates, upapps[0].file);
    snprintf(upbasis_sig, sizeof(upbasis_sig), "%s.sig", upbasis_vapp);
    snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/basis/userdata.txt", root);
    {
        FILE *uf = fopen(p, "w");
        CHECK(uf != NULL);
        if (uf) { fputs("keep me\n", uf); fclose(uf); }
    }
    snprintf(p, sizeof(p), "%s/home/valeos/.local/share/valeos/apps/basis", root);
    {
        char cmd[2400];
        snprintf(cmd, sizeof(cmd), "mkdir -p '%.900s' && printf 'home data\\n' > '%.900s/user.txt'", p, p);
        CHECK(system(cmd) == 0);
    }
    err[0] = 0;
    CHECK(ui_store_install(upbasis_vapp, upbasis_sig, upapps[0].sha256, upapps[0].version, pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) == 0);
    CHECK(!strcmp(m.version, "1.1.0"));
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 1);
    CHECK(!strcmp(list[0].version, "1.1.0"));
    snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/basis/README.txt", root);
    CHECK(file_has(p, "Basis-Demo 1.1.0"));
    snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/basis/UPDATE.txt", root);
    CHECK(file_exists(p));
    snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/basis/userdata.txt", root);
    CHECK(file_has(p, "keep me"));
    snprintf(p, sizeof(p), "%s/home/valeos/.local/share/valeos/apps/basis/user.txt", root);
    CHECK(file_has(p, "home data"));
    /* Rollback (0.1.0-beta.20): the previous version is kept and can be
     * restored with one call; user data in the app folder and /home stays. */
    CHECK(ui_store_has_rollback("basis", store) == 1);
    CHECK(ui_store_has_rollback("notizen", store) == 0);
    {
        char oldver[UI_PKG_VER_LEN] = "";
        err[0] = 0;
        CHECK(ui_store_rollback("basis", store, root, oldver, sizeof(oldver), err, sizeof(err)) == 0);
        CHECK(!strcmp(oldver, "1.0.0"));
        CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 1);
        CHECK(!strcmp(list[0].version, "1.0.0") && !strcmp(list[0].name, "Basis-Demo"));
        CHECK(!strcmp(list[0].entry, "usr/share/valeos/apps/basis/run.sh"));
        snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/basis/README.txt", root);
        CHECK(file_has(p, "Basis-Demo 1.0.0"));
        snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/basis/userdata.txt", root);
        CHECK(file_has(p, "keep me"));
        snprintf(p, sizeof(p), "%s/home/valeos/.local/share/valeos/apps/basis/user.txt", root);
        CHECK(file_has(p, "home data"));
        CHECK(ui_store_has_rollback("basis", store) == 0);
        err[0] = 0;
        CHECK(ui_store_rollback("basis", store, root, oldver, sizeof(oldver), err, sizeof(err)) != 0);
        CHECK(strstr(err, "Keine vorherige Version") != NULL);
        /* Update back to 1.1.0 so the rest of the test keeps its version. */
        CHECK(ui_store_install(upbasis_vapp, upbasis_sig, upapps[0].sha256, upapps[0].version, pub,
                               VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) == 0);
        CHECK(ui_store_has_rollback("basis", store) == 1);
    }
    /* Downgrade to the old version is rejected and leaves 1.1.0 in place. */
    err[0] = 0;
    CHECK(ui_store_install(basis_vapp, basis_sig, apps[0].sha256, apps[0].version, pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) != 0);
    CHECK(strstr(err, "bereits installiert") != NULL);
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 1 && !strcmp(list[0].version, "1.1.0"));

    /* Launch checks: entry exists, is executable, missing/not executable errors. */
    {
        char ldir[800], lpath[900], script[1400], mark[800];
        snprintf(ldir, sizeof(ldir), "%s/usr/share/valeos/apps/launchtest", root);
        snprintf(mark, sizeof(mark), "%s/launched.txt", work);
        unlink(mark);
        char cmd[3600];
        snprintf(cmd, sizeof(cmd), "mkdir -p '%.600s' && printf '#!/bin/sh\\necho launched > \"%.600s\"\\n' > '%.600s/run.sh' && chmod 0755 '%.600s/run.sh'",
                 ldir, mark, ldir, ldir);
        CHECK(system(cmd) == 0);
        snprintf(lpath, sizeof(lpath), "usr/share/valeos/apps/launchtest/run.sh");
        char lerr[260] = "";
        CHECK(ui_store_entry_check(lpath, root, lerr, sizeof(lerr)) == 0);
        CHECK(ui_store_launch(lpath, root, lerr, sizeof(lerr)) == 0);
        for (int i = 0; i < 100 && !file_exists(mark); i++) usleep(20000);
        CHECK(file_exists(mark));
        snprintf(script, sizeof(script), "%s/usr/share/valeos/apps/launchtest/missing.sh", root);
        snprintf(lpath, sizeof(lpath), "usr/share/valeos/apps/launchtest/missing.sh");
        lerr[0] = 0;
        CHECK(ui_store_entry_check(lpath, root, lerr, sizeof(lerr)) != 0 && strstr(lerr, "fehlt") != NULL);
        snprintf(cmd, sizeof(cmd), "printf '#!/bin/sh\\necho no\\n' > '%.600s' && chmod 0644 '%.600s'", script, script);
        CHECK(system(cmd) == 0);
        snprintf(lpath, sizeof(lpath), "usr/share/valeos/apps/launchtest/missing.sh");
        lerr[0] = 0;
        CHECK(ui_store_entry_check(lpath, root, lerr, sizeof(lerr)) != 0 &&
              strstr(lerr, "nicht ausfuehrbar") != NULL);
        lerr[0] = 0;
        CHECK(ui_store_launch("usr/share/valeos/apps/basis/run.sh", root, lerr, sizeof(lerr)) == 0);
    }

    /* Dependency is now installed: notizen installs. */
    err[0] = 0;
    /* notizen 1.0.0 still installs next to basis 1.1.0 (depends basis>=1.0.0). */
    CHECK(ui_store_install(notizen_vapp, notizen_sig, apps[1].sha256, apps[1].version, pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) == 0);
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 2);
    snprintf(p, sizeof(p), "%s/icons/notizen.ppm", store);
    CHECK(file_exists(p));
    snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/notizen/README.txt", root);
    CHECK(file_has(p, "Notizen Plus 1.0.0"));

    /* Required dependency cannot be removed. */
    err[0] = 0;
    CHECK(ui_store_remove("basis", store, root, err, sizeof(err)) != 0);
    CHECK(strstr(err, "benoetigt von: notizen") != NULL);
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 2);
    snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/basis/README.txt", root);
    CHECK(file_exists(p));

    /* Remove dependent first, then the base. */
    err[0] = 0;
    CHECK(ui_store_remove("notizen", store, root, err, sizeof(err)) == 0);
    snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/notizen", root);
    CHECK(!file_exists(p));
    snprintf(p, sizeof(p), "%s/icons/notizen.ppm", store);
    CHECK(!file_exists(p));
    CHECK(ui_store_remove("basis", store, root, err, sizeof(err)) == 0);
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 0);
    err[0] = 0;
    CHECK(ui_store_remove("basis", store, root, err, sizeof(err)) != 0);
    CHECK(strstr(err, "nicht installiert") != NULL);
    CHECK(!file_exists(basis_vapp + 0) == 0);

    /* ---- rejection cases: no file or state change ---- */
    fresh_dirs(work, "b", store, sizeof(store), root, sizeof(root));
    char zeros[65];
    memset(zeros, '0', 64);
    zeros[64] = 0;
    err[0] = 0;
    CHECK(ui_store_install(basis_vapp, basis_sig, zeros, apps[0].version, pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Pruefsumme") != NULL);
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 0);

    err[0] = 0;
    CHECK(ui_store_install(basis_vapp, basis_sig, apps[0].sha256, apps[0].version, wrong_pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Signatur ungueltig") != NULL);
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 0);

    /* Package version must match the index entry. */
    err[0] = 0;
    CHECK(ui_store_install(basis_vapp, basis_sig, apps[0].sha256, "9.9.9", pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Programmversion") != NULL);

    /* Signed archive whose manifest key_id names another key. */
    char badsha[65] = "";
    err[0] = 0;
    CHECK(ui_sha256_file(badkeyid, badsha) == 0);
    CHECK(ui_store_install(badkeyid, badkeyid_sig, badsha, "1.0.0", pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Key-ID") != NULL);
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 0);

    /* Signed archive with a file outside usr/share/valeos/apps/<id>/. */
    badsha[0] = 0;
    err[0] = 0;
    CHECK(ui_sha256_file(badpath, badsha) == 0);
    CHECK(ui_store_install(badpath, badpath_sig, badsha, "1.0.0", pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) != 0);
    CHECK(strstr(err, "nicht erlaubt") != NULL || strstr(err, "Pfad") != NULL);
    snprintf(p, sizeof(p), "%s/etc/valeos/evil.txt", root);
    CHECK(!file_exists(p));
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 0);

    /* Signed archive with an invalid icon. */
    badsha[0] = 0;
    err[0] = 0;
    CHECK(ui_sha256_file(badicon, badsha) == 0);
    CHECK(ui_store_install(badicon, badicon_sig, badsha, "1.0.0", pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Icon") != NULL);
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 0);

    /* Tampered archive: original checksum fails, new checksum fails signature. */
    char tampered[700];
    snprintf(tampered, sizeof(tampered), "%s/tampered.vapp", work);
    FILE *in = fopen(basis_vapp, "rb");
    FILE *out = fopen(tampered, "wb");
    CHECK(in && out);
    if (in && out) {
        int c = fgetc(in);
        if (c != EOF) fputc(c ^ 0x20, out);
        while ((c = fgetc(in)) != EOF) fputc(c, out);
    }
    if (in) fclose(in);
    if (out) fclose(out);
    err[0] = 0;
    CHECK(ui_store_install(tampered, basis_sig, apps[0].sha256, apps[0].version, pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Pruefsumme") != NULL);
    char tsha[65] = "";
    CHECK(ui_sha256_file(tampered, tsha) == 0);
    err[0] = 0;
    CHECK(ui_store_install(tampered, basis_sig, tsha, apps[0].version, pub,
                           VALEOS_TEST_VER, store, root, &m, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Signatur ungueltig") != NULL);
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 0);
    snprintf(p, sizeof(p), "%s/usr/share/valeos/apps/basis", root);
    CHECK(!file_exists(p));

    /* Installed state file roundtrip and malformed lines are ignored. */
    UiStoreInstalled save[2];
    memset(save, 0, sizeof(save));
    snprintf(save[0].id, sizeof(save[0].id), "basis");
    snprintf(save[0].version, sizeof(save[0].version), "1.0.0");
    snprintf(save[0].name, sizeof(save[0].name), "Basis-Demo");
    snprintf(save[0].description, sizeof(save[0].description), "Kleines Basisprogramm.");
    snprintf(save[1].id, sizeof(save[1].id), "notizen");
    snprintf(save[1].version, sizeof(save[1].version), "1.0.0");
    snprintf(save[1].name, sizeof(save[1].name), "Notizen Plus");
    snprintf(save[1].depends, sizeof(save[1].depends), "basis>=1.0.0");
    CHECK(ui_store_installed_save(store, save, 2) == 0);
    CHECK(ui_store_installed_load(store, list, UI_STORE_MAX) == 2);
    CHECK(!strcmp(list[0].name, "Basis-Demo") && !strcmp(list[1].depends, "basis>=1.0.0"));
    snprintf(p, sizeof(p), "%s/installed.conf", store);
    CHECK(read_text(p, line, sizeof(line)) == 0 && strstr(line, "notizen\t1.0.0\tNotizen Plus"));
    CHECK(file_exists(rechner_vapp) && file_exists(notizen_vapp));

    if (failures) {
        printf("store tests: %d failure(s)\n", failures);
        return 1;
    }
    printf("store tests: OK\n");
    return 0;
}
