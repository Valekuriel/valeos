/* Package signature verification (0.1.0-beta.16 round, key rotation next):
 * Ed25519 over the exact .vpkg bytes. The public keys are installed in
 * /usr/lib/valeos/keys/ (all .pub.pem files); every key in that directory is a valid
 * trust anchor during a rotation overlap. A package manifest names the
 * fingerprint (key_id) of the key that signed it. The private key is never
 * in the repo or in the image; see keys/README.md. */
#include "ui_pkg.h"
#include "ui_update.h"
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define KEY_SCAN_MAX 32
#define KEY_ID_LEN 64

static void set_err(char *err, size_t n, const char *msg) {
    if (err && n) snprintf(err, n, "%s", msg);
}

static int is_key_id(const char *s) {
    if (!s || strlen(s) != KEY_ID_LEN) return 0;
    for (int i = 0; i < KEY_ID_LEN; i++)
        if (!isxdigit((unsigned char)s[i])) return 0;
    return 1;
}

/* Run openssl pkey -pubin -in pub -outform DER and return the DER bytes. */
static int read_der(const char *pubkey_path, unsigned char *out, size_t cap,
                    size_t *out_len, char *err, size_t errn) {
    *out_len = 0;
    int pfd[2];
    if (pipe(pfd) != 0) {
        set_err(err, errn, "Signaturpruefung konnte nicht gestartet werden.");
        return -1;
    }
    pid_t p = fork();
    if (p < 0) {
        close(pfd[0]); close(pfd[1]);
        set_err(err, errn, "Signaturpruefung konnte nicht gestartet werden.");
        return -1;
    }
    if (p == 0) {
        close(pfd[0]);
        (void)!dup2(pfd[1], STDOUT_FILENO);
        close(pfd[1]);
        int fd = open("/dev/null", O_RDWR);
        if (fd >= 0) {
            (void)!dup2(fd, STDIN_FILENO);
            (void)!dup2(fd, STDERR_FILENO);
            if (fd > 2) close(fd);
        }
        execl("/usr/bin/openssl", "openssl", "pkey", "-pubin", "-in", pubkey_path,
              "-outform", "DER", (char *)NULL);
        execlp("openssl", "openssl", "pkey", "-pubin", "-in", pubkey_path,
               "-outform", "DER", (char *)NULL);
        _exit(127);
    }
    close(pfd[1]);
    size_t len = 0;
    ssize_t n;
    while (len < cap && (n = read(pfd[0], out + len, cap - len)) > 0) len += (size_t)n;
    close(pfd[0]);
    int stt = 0;
    if (waitpid(p, &stt, 0) != p) {
        set_err(err, errn, "Signaturpruefung fehlgeschlagen.");
        return -1;
    }
    if (WIFEXITED(stt) && WEXITSTATUS(stt) == 127) {
        set_err(err, errn, "Signaturpruefung nicht moeglich (openssl fehlt).");
        return -1;
    }
    if (!WIFEXITED(stt) || WEXITSTATUS(stt) != 0 || len == 0) {
        set_err(err, errn, "Schluessel ungueltig.");
        return -1;
    }
    *out_len = len;
    return 0;
}

int ui_pkg_key_id(const char *pubkey_path, char out[65], char *err, size_t errn) {
    if (out) out[0] = 0;
    if (err && errn) err[0] = 0;
    if (!pubkey_path || !pubkey_path[0] || !out) {
        set_err(err, errn, "Signaturpruefung nicht moeglich (Schluessel fehlt).");
        return -1;
    }
    struct stat st;
    if (stat(pubkey_path, &st) != 0 || !S_ISREG(st.st_mode)) {
        set_err(err, errn, "Signaturpruefung nicht moeglich (Schluessel fehlt).");
        return -1;
    }
    unsigned char der[4096];
    size_t len = 0;
    if (read_der(pubkey_path, der, sizeof(der), &len, err, errn) != 0) return -1;
    if (ui_sha256_buffer(der, len, out) != 0) {
        set_err(err, errn, "Signaturpruefung fehlgeschlagen.");
        return -1;
    }
    return 0;
}

/* 0 valid, -1 invalid, -2 openssl missing / not startable. */
static int verify_one(const char *archive, const char *sig_path,
                      const char *pubkey_path) {
    pid_t p = fork();
    if (p < 0) return -2;
    if (p == 0) {
        int fd = open("/dev/null", O_RDWR);
        if (fd >= 0) {
            (void)!dup2(fd, STDIN_FILENO);
            (void)!dup2(fd, STDOUT_FILENO);
            (void)!dup2(fd, STDERR_FILENO);
            if (fd > 2) close(fd);
        }
        execl("/usr/bin/openssl", "openssl", "pkeyutl", "-verify", "-pubin",
              "-inkey", pubkey_path, "-rawin", "-in", archive, "-sigfile", sig_path,
              (char *)NULL);
        execlp("openssl", "openssl", "pkeyutl", "-verify", "-pubin",
               "-inkey", pubkey_path, "-rawin", "-in", archive, "-sigfile", sig_path,
               (char *)NULL);
        _exit(127);
    }
    int stt = 0;
    if (waitpid(p, &stt, 0) != p) return -2;
    if (WIFEXITED(stt) && WEXITSTATUS(stt) == 0) return 0;
    if (WIFEXITED(stt) && WEXITSTATUS(stt) == 127) return -2;
    return -1;
}

static int has_pem_suffix(const char *name) {
    size_t n = strlen(name);
    return n > 8 && strcmp(name + n - 8, ".pub.pem") == 0;
}

static int cmp_str(const void *a, const void *b) {
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

/* Collect public keys from a directory or a single key file. */
static int collect_keys(const char *key_path, char paths[KEY_SCAN_MAX][768],
                        int *count, char *err, size_t errn) {
    *count = 0;
    struct stat st;
    if (!key_path || !key_path[0] || stat(key_path, &st) != 0) {
        set_err(err, errn, "Signaturpruefung nicht moeglich (Schluessel fehlt).");
        return -1;
    }
    if (S_ISREG(st.st_mode)) {
        if (strlen(key_path) >= 768) {
            set_err(err, errn, "Schluesselpfad zu lang.");
            return -1;
        }
        snprintf(paths[0], 768, "%s", key_path);
        *count = 1;
        return 0;
    }
    if (!S_ISDIR(st.st_mode)) {
        set_err(err, errn, "Signaturpruefung nicht moeglich (Schluessel fehlt).");
        return -1;
    }
    DIR *d = opendir(key_path);
    if (!d) {
        set_err(err, errn, "Signaturpruefung nicht moeglich (Schluessel fehlt).");
        return -1;
    }
    char *names[KEY_SCAN_MAX];
    int n = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.' || !has_pem_suffix(de->d_name)) continue;
        char full[768];
        if (snprintf(full, sizeof(full), "%s/%s", key_path, de->d_name) >= (int)sizeof(full))
            continue;
        struct stat kst;
        if (stat(full, &kst) != 0 || !S_ISREG(kst.st_mode)) continue;
        if (n < KEY_SCAN_MAX) {
            names[n] = strdup(de->d_name);
            if (names[n]) n++;
        }
    }
    closedir(d);
    qsort(names, (size_t)n, sizeof(names[0]), cmp_str);
    for (int i = 0; i < n; i++) {
        snprintf(paths[i], 768, "%s/%s", key_path, names[i]);
        free(names[i]);
    }
    *count = n;
    if (n == 0) {
        set_err(err, errn, "Signaturpruefung nicht moeglich (Schluessel fehlt).");
        return -1;
    }
    return 0;
}

int ui_pkg_verify_signature_any(const char *archive, const char *sig_path,
                                const char *key_path, const char *want_key_id,
                                char matched_key_id[65], char *err, size_t errn) {
    if (matched_key_id) matched_key_id[0] = 0;
    if (err && errn) err[0] = 0;
    if (!archive || !archive[0]) {
        set_err(err, errn, "Paket nicht lesbar.");
        return -1;
    }
    struct stat st;
    if (stat(archive, &st) != 0 || !S_ISREG(st.st_mode)) {
        set_err(err, errn, "Paket nicht lesbar.");
        return -1;
    }
    if (!sig_path || !sig_path[0] || access(sig_path, R_OK) != 0) {
        set_err(err, errn, "Signatur fehlt. Installation abgelehnt.");
        return -1;
    }
    if (want_key_id && want_key_id[0] && !is_key_id(want_key_id)) {
        set_err(err, errn, "Paket-Key-ID ungueltig. Installation abgelehnt.");
        return -1;
    }
    if (!key_path || !key_path[0]) key_path = "/usr/lib/valeos/keys";
    char paths[KEY_SCAN_MAX][768];
    int count = 0;
    if (collect_keys(key_path, paths, &count, err, errn) != 0) return -1;

    int openssl_missing = 0;
    if (want_key_id && want_key_id[0]) {
        int matched_key = 0;
        for (int i = 0; i < count; i++) {
            char id[65] = "";
            char kerr[160] = "";
            if (ui_pkg_key_id(paths[i], id, kerr, sizeof(kerr)) != 0) {
                if (strstr(kerr, "openssl fehlt") || strstr(kerr, "nicht gestartet")) {
                    openssl_missing = 1;
                    break;
                }
                continue;
            }
            if (strcasecmp(id, want_key_id) != 0) continue;
            matched_key = 1;
            int vr = verify_one(archive, sig_path, paths[i]);
            if (vr == 0) {
                if (matched_key_id) snprintf(matched_key_id, 65, "%s", id);
                return 0;
            }
            if (vr == -2) {
                openssl_missing = 1;
                break;
            }
            set_err(err, errn, "Signatur ungueltig. Installation abgelehnt.");
            return -1;
        }
        if (openssl_missing) {
            set_err(err, errn, "Signaturpruefung nicht moeglich (openssl fehlt).");
            return -1;
        }
        if (!matched_key) {
            set_err(err, errn, "Signaturpruefung nicht moeglich (Schluessel fehlt).");
            return -1;
        }
        set_err(err, errn, "Signatur ungueltig. Installation abgelehnt.");
        return -1;
    }

    /* No key ID given: try every trusted public key in the store. */
    for (int i = 0; i < count; i++) {
        int vr = verify_one(archive, sig_path, paths[i]);
        if (vr == 0) {
            char id[65] = "";
            char kerr[160] = "";
            if (ui_pkg_key_id(paths[i], id, kerr, sizeof(kerr)) == 0 && matched_key_id)
                snprintf(matched_key_id, 65, "%s", id);
            return 0;
        }
        if (vr == -2) openssl_missing = 1;
    }
    if (openssl_missing) {
        set_err(err, errn, "Signaturpruefung nicht moeglich (openssl fehlt).");
        return -1;
    }
    set_err(err, errn, "Signatur ungueltig. Installation abgelehnt.");
    return -1;
}

int ui_pkg_verify_signature(const char *archive, const char *sig_path,
                            const char *pubkey_path, char *err, size_t errn) {
    return ui_pkg_verify_signature_any(archive, sig_path, pubkey_path, NULL,
                                       NULL, err, errn);
}
