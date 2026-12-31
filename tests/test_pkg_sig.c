/* Host tests for Ed25519 .vpkg signature verification and key rotation. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_pkg.h"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

int main(int argc, char **argv) {
    if (argc < 11) {
        printf("usage: test_pkg_sig <archive> <sig_old> <sig_new> <keys_dir> <keys_new_only> "
               "<old_pub> <new_pub> <wrong_pub> <old_id> <new_id>\n");
        return 2;
    }
    const char *archive = argv[1], *sig_old = argv[2], *sig_new = argv[3];
    const char *keys_dir = argv[4], *keys_new = argv[5];
    const char *old_pub = argv[6], *new_pub = argv[7], *wrong_pub = argv[8];
    const char *old_id = argv[9], *new_id = argv[10];
    char err[200] = "";
    char got[65] = "";

    /* Fingerprints are SHA-256 over the DER public key. */
    CHECK(ui_pkg_key_id(old_pub, got, err, sizeof(err)) == 0);
    CHECK(strcmp(got, old_id) == 0);
    CHECK(ui_pkg_key_id(new_pub, got, err, sizeof(err)) == 0);
    CHECK(strcmp(got, new_id) == 0);
    CHECK(ui_pkg_key_id("/nonexistent/key.pem", got, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Schluessel fehlt") != NULL);

    /* Both keys are trusted while the old key is still installed. */
    err[0] = 0; got[0] = 0;
    CHECK(ui_pkg_verify_signature_any(archive, sig_old, keys_dir, NULL, got, err, sizeof(err)) == 0);
    CHECK(strcmp(got, old_id) == 0);
    err[0] = 0; got[0] = 0;
    CHECK(ui_pkg_verify_signature_any(archive, sig_new, keys_dir, NULL, got, err, sizeof(err)) == 0);
    CHECK(strcmp(got, new_id) == 0);

    /* A package with a manifest key ID only matches the key with that ID. */
    err[0] = 0; got[0] = 0;
    CHECK(ui_pkg_verify_signature_any(archive, sig_old, keys_dir, old_id, got, err, sizeof(err)) == 0);
    CHECK(strcmp(got, old_id) == 0);
    err[0] = 0;
    CHECK(ui_pkg_verify_signature_any(archive, sig_new, keys_dir, new_id, got, err, sizeof(err)) == 0);
    err[0] = 0;
    CHECK(ui_pkg_verify_signature_any(archive, sig_old, keys_dir, new_id, got, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Signatur ungueltig") != NULL);

    /* Old key retired: old packages are rejected, new ones still verify. */
    err[0] = 0;
    CHECK(ui_pkg_verify_signature_any(archive, sig_old, keys_new, old_id, got, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Schluessel fehlt") != NULL);
    err[0] = 0;
    CHECK(ui_pkg_verify_signature_any(archive, sig_old, keys_new, NULL, got, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Signatur ungueltig") != NULL);
    err[0] = 0; got[0] = 0;
    CHECK(ui_pkg_verify_signature_any(archive, sig_new, keys_new, new_id, got, err, sizeof(err)) == 0);
    CHECK(strcmp(got, new_id) == 0);

    /* Single-key wrapper stays compatible. */
    CHECK(ui_pkg_verify_signature(archive, sig_old, old_pub, err, sizeof(err)) == 0);
    err[0] = 0;
    CHECK(ui_pkg_verify_signature(archive, sig_new, old_pub, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Signatur ungueltig") != NULL);

    /* Changed archive bytes: signature must fail with a clear message. */
    char tampered[512];
    snprintf(tampered, sizeof(tampered), "%s.tampered", archive);
    FILE *in = fopen(archive, "rb");
    FILE *out = fopen(tampered, "wb");
    CHECK(in != NULL && out != NULL);
    if (in && out) {
        int c = fgetc(in);
        if (c != EOF) fputc(c ^ 0x20, out);
        while ((c = fgetc(in)) != EOF) fputc(c, out);
    }
    if (in) fclose(in);
    if (out) fclose(out);
    err[0] = 0;
    CHECK(ui_pkg_verify_signature_any(tampered, sig_new, keys_dir, NULL, got, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Signatur ungueltig") != NULL);
    remove(tampered);

    /* Missing signature file. */
    err[0] = 0;
    CHECK(ui_pkg_verify_signature_any(archive, "/nonexistent/package.vpkg.sig", keys_dir, NULL, got, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Signatur fehlt") != NULL);

    /* Wrong public key / missing key file or empty directory. */
    err[0] = 0;
    CHECK(ui_pkg_verify_signature(archive, sig_old, wrong_pub, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Signatur ungueltig") != NULL);
    err[0] = 0;
    CHECK(ui_pkg_verify_signature_any(archive, sig_old, "/nonexistent/key.pem", NULL, got, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Schluessel fehlt") != NULL);
    err[0] = 0;
    CHECK(ui_pkg_verify_signature_any(archive, sig_old, "/nonexistent/keydir", NULL, got, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Schluessel fehlt") != NULL);

    if (failures) {
        printf("package signature tests: %d failure(s)\n", failures);
        return 1;
    }
    printf("package signature and rotation tests: OK\n");
    return 0;
}
