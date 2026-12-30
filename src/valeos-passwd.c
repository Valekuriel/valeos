/* valeos-passwd - build a login password hash for /etc/valeos/login.conf.
 * The password is read from stdin (first line) and never appears in argv or
 * in any log. Output: "valeos-pw-v1 <salt> <hash>".
 * Usage: valeos-passwd hash [salt-hex]
 * Without a salt, 8 random bytes from /dev/urandom are used. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_logic.h"

int main(int argc, char **argv) {
    if (argc < 2 || strcmp(argv[1], "hash") != 0 || argc > 3) {
        fprintf(stderr, "usage: valeos-passwd hash [salt-hex]\n");
        return 2;
    }
    char pw[256];
    if (!fgets(pw, sizeof(pw), stdin)) {
        fprintf(stderr, "valeos-passwd: no password on stdin\n");
        return 1;
    }
    size_t n = strlen(pw);
    while (n && (pw[n - 1] == '\n' || pw[n - 1] == '\r')) pw[--n] = 0;
    const char *pp = getenv("VALEOS_SECURITY_POLICY");
    if (!pp || !pp[0]) pp = "/usr/lib/valeos/security-policy.conf";
    FILE *pf = fopen(pp, "r");
    if (pf) {
        char pt[4096];
        size_t pn = fread(pt, 1, sizeof(pt) - 1, pf);
        pt[pn] = 0;
        fclose(pf);
        int m = ui_password_parse_min_length(pt);
        if (m) ui_password_set_min_length(m);
    }
    if (!ui_password_valid(pw)) {
        fprintf(stderr, "valeos-passwd: password must be %d to 64 printable characters without spaces\n",
                ui_password_min_length());
        return 1;
    }
    char salt[24];
    if (argc == 3) {
        if (!ui_password_salt_valid(argv[2])) {
            fprintf(stderr, "valeos-passwd: salt must be 16 lowercase hex characters\n");
            return 1;
        }
        snprintf(salt, sizeof(salt), "%s", argv[2]);
    } else {
        unsigned char raw[8];
        FILE *f = fopen("/dev/urandom", "rb");
        if (!f || fread(raw, 1, sizeof(raw), f) != sizeof(raw)) {
            if (f) fclose(f);
            fprintf(stderr, "valeos-passwd: cannot read /dev/urandom\n");
            return 1;
        }
        fclose(f);
        static const char hexd[] = "0123456789abcdef";
        for (int i = 0; i < 8; i++) {
            salt[i * 2] = hexd[raw[i] >> 4];
            salt[i * 2 + 1] = hexd[raw[i] & 15];
        }
        salt[16] = 0;
    }
    char rec[160];
    if (ui_password_make_record(pw, salt, rec, sizeof(rec)) != 0) {
        fprintf(stderr, "valeos-passwd: hash failed\n");
        return 1;
    }
    fputs(rec, stdout);
    return 0;
}
