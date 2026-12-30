/* Package signature verification (0.1.0-beta.16 round): Ed25519 over the
 * exact .vpkg bytes with the public key installed in the system. The private
 * key is never in the repo or in the image; see keys/README.md. */
#include "ui_pkg.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static void set_err(char *err, size_t n, const char *msg) {
    if (err && n) snprintf(err, n, "%s", msg);
}

int ui_pkg_verify_signature(const char *archive, const char *sig_path,
                            const char *pubkey_path, char *err, size_t errn) {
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
    if (!pubkey_path || !pubkey_path[0] || access(pubkey_path, R_OK) != 0) {
        set_err(err, errn, "Signaturpruefung nicht moeglich (Schluessel fehlt).");
        return -1;
    }
    pid_t p = fork();
    if (p < 0) {
        set_err(err, errn, "Signaturpruefung konnte nicht gestartet werden.");
        return -1;
    }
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
    if (waitpid(p, &stt, 0) != p) {
        set_err(err, errn, "Signaturpruefung fehlgeschlagen.");
        return -1;
    }
    if (WIFEXITED(stt) && WEXITSTATUS(stt) == 0) return 0;
    if (WIFEXITED(stt) && WEXITSTATUS(stt) == 127) {
        set_err(err, errn, "Signaturpruefung nicht moeglich (openssl fehlt).");
        return -1;
    }
    set_err(err, errn, "Signatur ungueltig. Installation abgelehnt.");
    return -1;
}
