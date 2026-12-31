/* Pure update package logic for ValeOS: manifest parsing, verified install
 * with backup, package state and rollback after a failed start. Packages are
 * tar.zst archives with a manifest and files under files/usr/ (plus files/boot/
 * for the system package). User data is never touched. */
#ifndef VALEOS_UI_PKG_H
#define VALEOS_UI_PKG_H

#include <stddef.h>
#include "ui_boot.h"

#define UI_PKG_MAX 16
#define UI_PKG_MIGRATION 1
#define UI_PKG_TYPE_LEN 16
#define UI_PKG_VER_LEN 48

typedef struct {
    int format;
    char type[UI_PKG_TYPE_LEN];
    char version[UI_PKG_VER_LEN];
    char key_id[65];   /* SHA-256 fingerprint of the signing public key */
    long long size;
    char requires[UI_PKG_VER_LEN];
    char replaces[64];
    int restart;
    int migration;
    int files;
    int valid;
} UiPkgManifest;

typedef struct {
    char type[UI_PKG_TYPE_LEN];
    char version[UI_PKG_VER_LEN];
    char status[16];   /* active, pending, rolled_back */
    int restart;
    char backup[400];
} UiPkgInstalled;

int ui_pkg_type_known(const char *type);
int ui_pkg_type_restart(const char *type);
/* Parse the type out of an asset name like valeos-0.2.0-qol.vpkg. */
int ui_pkg_type_from_asset(const char *asset_name, char *type, size_t n);
/* Parse a manifest text (key=value lines). Returns 1 when valid. */
int ui_pkg_parse_manifest(const char *text, UiPkgManifest *out);
/* Read just the manifest from a .vpkg archive (via tar --zstd). Returns 0 on
 * success and fills out. */
int ui_pkg_read_manifest(const char *archive, UiPkgManifest *out, char *err, size_t errn);

/* SHA-256 fingerprint (64 lowercase hex) of the DER public key in pubkey_path.
 * This is the package key_id. Returns 0 on success. */
int ui_pkg_key_id(const char *pubkey_path, char out[65], char *err, size_t errn);

/* Verify the Ed25519 signature sig_path over the archive. key_path is either
 * a directory with *.pub.pem keys (all are tried) or one public key file.
 * When want_key_id is non-empty, only the key with that fingerprint is used
 * and a missing key is reported as such. Returns 0 when valid, -1 otherwise;
 * matched_key_id (if not NULL) receives the fingerprint of the used key. */
int ui_pkg_verify_signature_any(const char *archive, const char *sig_path,
                                const char *key_path, const char *want_key_id,
                                char matched_key_id[65], char *err, size_t errn);

/* Single-key wrapper kept for existing callers and tests. */
int ui_pkg_verify_signature(const char *archive, const char *sig_path,
                            const char *pubkey_path, char *err, size_t errn);

/* Verify SHA-256 against expected_sha, extract, validate manifest and paths,
 * back up replaced files under <updates>/rollback/<type>-<version>/ and swap
 * files atomically under sysroot. <updates> gets packages.conf. status is
 * "pending" when the manifest needs a restart, "active" otherwise.
 * Returns 0 on success, -1 on error (err has the reason). */
int ui_pkg_install(const char *archive, const char *expected_sha,
                   const char *expected_version, const char *running,
                   const char *updates_dir, const char *sysroot,
                   UiPkgManifest *out, char *err, size_t errn);

/* Load the installed package list (returns count, newest last). */
int ui_pkg_state_load(const char *updates_dir, UiPkgInstalled *out, int max);

/* Successful start: pending packages become active. Returns count. */
int ui_pkg_mark_started(const char *updates_dir);

/* Failed start: restore backups of all pending packages, remove files they
 * added and mark them rolled_back. Returns count rolled back. */
int ui_pkg_failed_start(const char *updates_dir, const char *sysroot,
                        char *rolled_type, size_t n);

/* Boot hook used by the initramfs helper (valeos-boot begin): run the normal
 * ui_boot_begin decision and, when a pending update is rolled back (missing
 * start marker, corrupt slot or GRUB fallback), restore the backed-up files
 * of pending system packages and mark them rolled_back. Returns UI_BOOT_*. */
int ui_pkg_boot_begin(const char *boot_dir, const char *grub_path,
                      const char *updates_dir, const char *sysroot,
                      const char *running, int fallback_request,
                      UiBootState *st, char *selected, size_t seln);

#endif
