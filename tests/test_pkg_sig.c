/* Host test for Ed25519 .vpkg signature verification. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_pkg.h"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

int main(int argc, char **argv) {
    if (argc < 5) {
        printf("usage: test_pkg_sig <archive> <sig> <pub> <wrongpub>\n");
        return 2;
    }
    const char *archive = argv[1], *sig = argv[2], *pub = argv[3], *wrong = argv[4];
    char err[200] = "";

    CHECK(ui_pkg_verify_signature(archive, sig, pub, err, sizeof(err)) == 0);
    CHECK(err[0] == 0);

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
    CHECK(ui_pkg_verify_signature(tampered, sig, pub, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Signatur ungueltig") != NULL);
    remove(tampered);

    /* Missing signature file. */
    err[0] = 0;
    CHECK(ui_pkg_verify_signature(archive, "/nonexistent/package.vpkg.sig", pub, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Signatur fehlt") != NULL);

    /* Wrong public key. */
    err[0] = 0;
    CHECK(ui_pkg_verify_signature(archive, sig, wrong, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Signatur ungueltig") != NULL);

    /* Missing public key file. */
    err[0] = 0;
    CHECK(ui_pkg_verify_signature(archive, sig, "/nonexistent/key.pem", err, sizeof(err)) != 0);
    CHECK(strstr(err, "Schluessel fehlt") != NULL);

    if (failures) {
        printf("package signature tests: %d failure(s)\n", failures);
        return 1;
    }
    printf("package signature tests: OK\n");
    return 0;
}
