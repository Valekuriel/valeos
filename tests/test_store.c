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
             "entry=usr/share/valeos/apps/%s/run.sh\ndepends=%s\nrequires=0.1.0-beta.14\n"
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
    if (argc < 12) {
        printf("usage: test_store <feed> <work> <pubkey> <wrong_pub> <key_id> "
               "<badkeyid.vapp> <badkeyid.sig> <badpath.vapp> <badpath.sig> "
               "<badicon.vapp> <badicon.sig>\n");
        return 2;
    }
    const char *feed = argv[1], *work = argv[2], *pub = argv[3], *wrong_pub = argv[4];
    const char *key_id = argv[5];
    const char *badkeyid = argv[6], *badkeyid_sig = argv[7];
    const char *badpath = argv[8], *badpath_sig = argv[9];
    const char *badicon = argv[10], *badicon_sig = argv[11];
    char err[240] = "";

    /* ---- manifest parsing ---- */
    char txt[2048];
    UiStoreManifest m;
    manifest_text("basis", "1.0.0", "icon.ppm", "", key_id, txt, sizeof(txt));
    CHECK(ui_store_parse_manifest(txt, &m) == 1);
    CHECK(!strcmp(m.id, "basis") && !strcmp(m.version, "1.0.0") && !strcmp(m.icon, "icon.ppm"));
    CHECK(m.files == 1 && m.size == 10 && !strcmp(m.key_id, key_id));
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
    CHECK(!strcmp(apps[1].id, "notizen") && !strcmp(apps[1].depends, "basis>=1.0.0"));
    CHECK(!strcmp(apps[2].id, "rechner") && !strcmp(apps[2].version, "1.2.0"));
    for (int i = 0; i < n; i++) {
        CHECK(strlen(apps[i].sha256) == 64 && apps[i].size > 0 && strstr(apps[i].file, ".vapp"));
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
    CHECK(!strcmp(m.key_id, key_id) && !m.depends[0]);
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

    /* Dependency is now installed: notizen installs. */
    err[0] = 0;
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
