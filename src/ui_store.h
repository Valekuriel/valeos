/* Pure ValeOS store logic (0.1.0-beta.18 store round): app manifest (.vapp),
 * store index parsing, installed state, dependency checks and verified
 * install/remove. A store app is a tar.zst archive with manifest, icon and
 * files/usr/share/valeos/apps/<id>/... signed with Ed25519 like update
 * packages (ui_pkg_verify_signature_any + key_id binding). No LVGL calls. */
#ifndef VALEOS_UI_STORE_H
#define VALEOS_UI_STORE_H

#include <stddef.h>
#include "ui_pkg.h"
#include "ui_update.h"

#define UI_STORE_MAX 24
#define UI_STORE_ID_LEN 40
#define UI_STORE_NAME_LEN 64
#define UI_STORE_DESC_LEN 160
#define UI_STORE_FILE_LEN 96
#define UI_STORE_DEP_LEN 160
#define UI_STORE_ICON_LEN 64
#define UI_STORE_ENTRY_LEN 160
#define UI_STORE_ICON_MAX 20000

typedef struct {
    int format;
    char id[UI_STORE_ID_LEN];
    char name[UI_STORE_NAME_LEN];
    char version[UI_PKG_VER_LEN];
    char description[UI_STORE_DESC_LEN];
    char icon[UI_STORE_ICON_LEN];       /* icon file in the archive root */
    char entry[UI_STORE_ENTRY_LEN];     /* optional path under usr/ */
    char depends[UI_STORE_DEP_LEN];     /* comma-separated id or id>=version */
    char requires[UI_PKG_VER_LEN];      /* optional minimum system version */
    char key_id[65];                    /* signing key fingerprint */
    long long size;                     /* total regular file bytes under files/ */
    int files;                          /* regular file count under files/ */
    int valid;
} UiStoreManifest;

typedef struct {
    char id[UI_STORE_ID_LEN];
    char version[UI_PKG_VER_LEN];
    char name[UI_STORE_NAME_LEN];
    char description[UI_STORE_DESC_LEN];
    char file[UI_STORE_FILE_LEN];
    char sha256[65];
    long long size;
    char depends[UI_STORE_DEP_LEN];
} UiStoreApp;

typedef struct {
    char id[UI_STORE_ID_LEN];
    char version[UI_PKG_VER_LEN];
    char name[UI_STORE_NAME_LEN];
    char description[UI_STORE_DESC_LEN];
    char icon[UI_STORE_ICON_LEN];
    char entry[UI_STORE_ENTRY_LEN];
    char depends[UI_STORE_DEP_LEN];
} UiStoreInstalled;

/* App id: 1..32 chars, starts with a letter/digit, then a-z, 0-9, '_' or '-'. */
int ui_store_id_ok(const char *id);
/* Validate a dependency list ("id", "id>=1.0.0", comma-separated, may be empty). */
int ui_store_depends_ok(const char *depends);
/* Parse a .vapp manifest text (key=value lines). Returns 1 when valid. */
int ui_store_parse_manifest(const char *text, UiStoreManifest *out);
/* Read the manifest from a .vapp archive (via tar --zstd). Returns 0 on success. */
int ui_store_read_manifest(const char *archive, UiStoreManifest *out, char *err, size_t errn);
/* Parse the store index text (format=1 plus APP records, tab-separated).
 * Returns the number of apps, or -1 on malformed input. */
int ui_store_parse_index(const char *text, UiStoreApp *out, int max);

/* Installed apps: <store_dir>/installed.conf (tab-separated, one line each). */
int ui_store_installed_load(const char *store_dir, UiStoreInstalled *out, int max);
int ui_store_installed_save(const char *store_dir, const UiStoreInstalled *list, int count);
int ui_store_installed_find(const UiStoreInstalled *list, int count, const char *id);
/* Check all dependencies against installed list. Returns 1 when satisfied,
 * else 0 and writes the first missing item ("basis>=1.0.0") into missing. */
int ui_store_deps_ok(const char *depends, const UiStoreInstalled *installed, int installed_n,
                     char *missing, size_t missing_n);

/* Verify SHA-256, Ed25519 signature (same trust store as update packages),
 * manifest and key_id binding, then install files under <sysroot>/usr/share/
 * valeos/apps/<id>/ and record the app in <store_dir>/installed.conf. The
 * icon is cached at <store_dir>/icons/<id>.ppm. Dependencies in the manifest
 * must already be installed (checked here too). Returns 0 on success. */
int ui_store_install(const char *archive, const char *sig_path, const char *expected_sha,
                     const char *expected_version, const char *key_path,
                     const char *running, const char *store_dir, const char *sysroot,
                     UiStoreManifest *out, char *err, size_t errn);
/* Remove an installed app and its cached icon. Refuses when another installed
 * app depends on it. Returns 0 on success. */
int ui_store_remove(const char *id, const char *store_dir, const char *sysroot,
                    char *err, size_t errn);

#endif
