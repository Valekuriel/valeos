/* valeosd - small root service. Owns every disk-changing operation.
 * Protocol: one request line per connection on /run/valeos.sock.
 * The UI never writes to block devices directly. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef VALEOS_VERSION
#define VALEOS_VERSION "dev"
#endif

#ifndef SOCK_PATH
#define SOCK_PATH "/run/valeos.sock"
#endif
#ifndef SCRIPT_DIR
#define SCRIPT_DIR "/usr/lib/valeos"
#endif
#define MAX_REQ 2048
#define MAX_OUT (1024 * 1024)

static void reply(int fd, const char *fmt, ...) {
    char buf[4096];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n > (int)sizeof(buf) - 1) n = sizeof(buf) - 1;
    (void)!write(fd, buf, (size_t)n);
}

static int run_script(const char *script, const char *args1, const char *args2, const char *args3,
                      char **out, size_t *outlen) {
    char cmd[1024];
    if (args1 && args2 && args3)
        snprintf(cmd, sizeof(cmd), "%s/%s '%s' '%s' '%s' 2>&1", SCRIPT_DIR, script, args1, args2, args3);
    else if (args1 && args2)
        snprintf(cmd, sizeof(cmd), "%s/%s '%s' '%s' 2>&1", SCRIPT_DIR, script, args1, args2);
    else if (args1)
        snprintf(cmd, sizeof(cmd), "%s/%s '%s' 2>&1", SCRIPT_DIR, script, args1);
    else
        snprintf(cmd, sizeof(cmd), "%s/%s 2>&1", SCRIPT_DIR, script);
    FILE *p = popen(cmd, "r");
    if (!p) return -1;
    size_t cap = 8192, len = 0;
    char *buf = malloc(cap);
    if (!buf) { pclose(p); return -1; }
    size_t r;
    while ((r = fread(buf + len, 1, cap - len - 1, p)) > 0) {
        len += r;
        if (cap - len < 4096) {
            if (cap > MAX_OUT) break;
            cap *= 2;
            char *nb = realloc(buf, cap);
            if (!nb) break;
            buf = nb;
        }
    }
    buf[len] = 0;
    int st = pclose(p);
    *out = buf;
    *outlen = len;
    return WIFEXITED(st) ? WEXITSTATUS(st) : 1;
}

static int safe_disk(const char *s) {
    if (strncmp(s, "/dev/", 5) != 0 || strlen(s) > 80) return 0;
    for (const char *p = s + 5; *p; p++)
        if (!(isalnum((unsigned char)*p) || *p == '/' || *p == '_' || *p == '-' || *p == '.')) return 0;
    if (strstr(s, "..")) return 0;
    return 1;
}
static int safe_part(const char *s) {
    size_t n = strlen(s);
    if (n < 3 || n > 40) return 0;
    for (const char *p = s; *p; p++)
        if (!(isalnum((unsigned char)*p) || *p == '!' || *p == 'p')) return 0;
    if (strncmp(s, "/", 1) == 0) return 0;
    return 1;
}
static int safe_plan(const char *s) {
    size_t n = strlen(s);
    if (n < 8 || n > 32) return 0;
    for (const char *p = s; *p; p++)
        if (!isxdigit((unsigned char)*p)) return 0;
    return 1;
}
/* Backup names look like "sda-20261229T120000Z": letters, digits, dot,
 * dash and underscore, no slash, never starting with punctuation. */
static int safe_backup_name(const char *s) {
    size_t n = strlen(s);
    if (n < 1 || n > 80 || !isalnum((unsigned char)s[0])) return 0;
    for (const char *p = s; *p; p++)
        if (!(isalnum((unsigned char)*p) || *p == '.' || *p == '_' || *p == '-')) return 0;
    return 1;
}
/* Read one key from a backup .meta file (lines "key=value"). */
static int meta_value(const char *path, const char *key, char *out, size_t n) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    size_t kl = strlen(key);
    char line[512];
    int found = 0;
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        if (strncmp(line, key, kl) != 0 || line[kl] != '=') continue;
        snprintf(out, n, "%s", line + kl + 1);
        found = 1;
        break;
    }
    fclose(f);
    return found;
}
static int clean_field(const char *s, size_t max) {
    size_t n = strlen(s);
    if (n < 1 || n > max) return 0;
    for (const char *p = s; *p; p++)
        if ((unsigned char)*p < 0x20 || *p == '|' || (unsigned char)*p > 0x7e) return 0;
    return 1;
}
/* List partition-table backups: RAM first (live session), then the installed
 * system. Same name twice is listed once. Protocol: "OK|" then one line
 * "BK|name|disk|time|sectors|source" per backup (source 0 = RAM, 1 = system). */
static void list_backups(int fd) {
    const char *env = getenv("VALEOS_BACKUP_DIRS");
    char roots[512];
    snprintf(roots, sizeof(roots), "%s", env && *env ? env : "/run/valeos/backups:/var/lib/valeos/backups");
/* Names already listed; beyond this cap a backup is left out instead of
 * being listed twice (0.1.0-beta.14). */
#define BACKUP_SEEN_MAX 64
    char seen[BACKUP_SEEN_MAX][80];
    int nseen = 0, source = 0;
    reply(fd, "OK|\n");
    char *rsave = NULL;
    for (char *dir = strtok_r(roots, ":", &rsave); dir; dir = strtok_r(NULL, ":", &rsave), source++) {
        DIR *d = opendir(dir);
        if (!d) continue;
        struct dirent *de;
        while ((de = readdir(d)) != NULL) {
            char name[80];
            size_t nl = strlen(de->d_name);
            if (nl < 7 || nl > 76 || strcmp(de->d_name + nl - 5, ".meta") != 0) continue;
            snprintf(name, sizeof(name), "%.*s", (int)(nl - 5), de->d_name);
            if (!safe_backup_name(name)) continue;
            int dup = 0;
            for (int i = 0; i < nseen; i++) if (!strcmp(seen[i], name)) { dup = 1; break; }
            if (dup) continue;
            char base[700], disk[96] = "", stamp[32] = "", sectors[32] = "";
            snprintf(base, sizeof(base), "%s/%s.meta", dir, name);
            if (!meta_value(base, "disk", disk, sizeof(disk)) ||
                !meta_value(base, "time", stamp, sizeof(stamp)) ||
                !meta_value(base, "sectors", sectors, sizeof(sectors))) continue;
            if (strncmp(disk, "/dev/", 5) != 0 || strstr(disk, "..") || !clean_field(disk, 80)) continue;
            if (!clean_field(stamp, 24) || !clean_field(sectors, 20)) continue;
            int digits = sectors[0] != 0;
            for (const char *p = sectors; *p; p++) if (!isdigit((unsigned char)*p)) digits = 0;
            if (!digits) continue;
            if (nseen >= BACKUP_SEEN_MAX) continue;
            snprintf(seen[nseen++], sizeof(seen[0]), "%s", name);
            reply(fd, "BK|%s|%s|%s|%s|%d\n", name, disk, stamp, sectors, source > 0 ? 1 : 0);
        }
        closedir(d);
    }
}
/* Security policy: password_min_length (4..64) from security-policy.conf.
 * Reloaded at start, on SIGHUP and on the RELOAD command. */
static int pw_min = 4;
static volatile sig_atomic_t reload_pending = 0;

static void on_sighup(int sig) {
    (void)sig;
    reload_pending = 1;
}

static int policy_read_min(void) {
    const char *path = getenv("VALEOS_SECURITY_POLICY");
    if (!path || !path[0]) path = "/usr/lib/valeos/security-policy.conf";
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[256];
    int found = 0;
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (strncmp(p, "password_min_length", 19) != 0) continue;
        p += 19;
        while (*p == ' ' || *p == '\t') p++;
        if (*p != '=') continue;
        p++;
        char *end = NULL;
        long v = strtol(p, &end, 10);
        if (end == p) continue;
        while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') end++;
        if (*end) continue;
        if (v >= 4 && v <= 64) { found = (int)v; break; }
    }
    fclose(f);
    return found;
}

static int reload_policy(void) {
    int m = policy_read_min();
    if (m) pw_min = m;
    fprintf(stderr, "valeosd: reload password_min_length=%d\n", pw_min);
    fflush(stderr);
    return pw_min;
}

/* Same rule as ui_password_valid(): policy minimum..64 printable chars, no spaces. */
static int safe_password(const char *s) {
    size_t n = strlen(s);
    if (n < (size_t)pw_min || n > 64) return 0;
    for (const char *p = s; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c < 0x21 || c > 0x7e) return 0;
    }
    return 1;
}

static void handle(int fd, char *req) {
    char *nl = strpbrk(req, "\r\n");
    if (nl) *nl = 0;
    if (!strcmp(req, "VERSION")) { reply(fd, "OK|ValeOS " VALEOS_VERSION "|valeosd\n"); return; }
    if (!strcmp(req, "RELOAD")) {
        int m = reload_policy();
        reply(fd, "OK|reload password_min_length=%d\n", m);
        return;
    }
    if (!strcmp(req, "SCAN")) {
        char *out = NULL; size_t len = 0;
        run_script("valeos-scan.sh", NULL, NULL, NULL, &out, &len);
        if (out) { (void)!write(fd, out, len); free(out); } else reply(fd, "ERR|Scan fehlgeschlagen\n");
        return;
    }
    if (!strncmp(req, "PLAN ", 5)) {
        char disk[128] = {0}, part[64] = {0};
        if (sscanf(req + 5, "%127s %63s", disk, part) != 2 || !safe_disk(disk) || !safe_part(part)) {
            reply(fd, "ERR|Ungueltige Platte oder Partition\n"); return;
        }
        char *out = NULL; size_t len = 0;
        int st = run_script("valeos-plan.sh", disk, part, NULL, &out, &len);
        if (out) { (void)!write(fd, out, len); free(out); }
        else reply(fd, "ERR|Plan fehlgeschlagen (%d)\n", st);
        return;
    }
    if (!strncmp(req, "COMMIT ", 7)) {
        char plan[64] = {0}, token[64] = {0};
        int used = 0;
        if (sscanf(req + 7, "%63s %63s%n", plan, token, &used) != 2 || !safe_plan(plan)) {
            reply(fd, "ERR|Ungueltiger Auftrag\n"); return;
        }
        if (strcmp(token, "LOESCHEN") != 0) {
            reply(fd, "ERR|Bestaetigung fehlt. Bitte LOESCHEN eingeben.\n"); return;
        }
        const char *pw = req + 7 + used;
        while (*pw == ' ') pw++;
        /* Empty password is allowed: the installer then forces no login. */
        if (*pw && !safe_password(pw)) {
            reply(fd, "ERR|Anmeldepasswort ist ungueltig (%d bis 64 Zeichen, ohne Leerzeichen). Leer lassen = kein Login.\n", pw_min);
            return;
        }
        /* Hand the password to the installer through a root-only file, never
         * through the shell command line or the log. */
        int pfd = open("/run/valeos/install.pw", O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (pfd < 0) { reply(fd, "ERR|Passwortdatei nicht schreibbar\n"); return; }
        size_t pn = strlen(pw);
        ssize_t w = write(pfd, pw, pn);
        close(pfd);
        if (w != (ssize_t)pn) { unlink("/run/valeos/install.pw"); reply(fd, "ERR|Passwortdatei nicht schreibbar\n"); return; }
        char *out = NULL; size_t len = 0;
        int st = run_script("valeos-install.sh", plan, token, "/run/valeos/install.pw", &out, &len);
        unlink("/run/valeos/install.pw");
        if (out) { (void)!write(fd, out, len); free(out); }
        else reply(fd, "ERR|Installation konnte nicht gestartet werden (%d)\n", st);
        return;
    }
    if (!strcmp(req, "BACKUPS")) { list_backups(fd); return; }
    if (!strncmp(req, "RESTORE ", 8)) {
        char name[96] = {0}, token[64] = {0};
        if (sscanf(req + 8, "%95s %63s", name, token) != 2 || !safe_backup_name(name)) {
            reply(fd, "ERR|Ungueltige Sicherung\n"); return;
        }
        if (strcmp(token, "WIEDERHERSTELLEN") != 0) {
            reply(fd, "ERR|Bestaetigung fehlt. Bitte WIEDERHERSTELLEN eingeben.\n"); return;
        }
        char *out = NULL; size_t len = 0;
        int st = run_script("valeos-restore.sh", name, token, NULL, &out, &len);
        if (out) { (void)!write(fd, out, len); free(out); }
        else reply(fd, "ERR|Wiederherstellung konnte nicht gestartet werden (%d)\n", st);
        return;
    }
    if (!strcmp(req, "SHOWLOG")) {
        FILE *f = fopen("/run/valeos/install.log", "r");
        if (!f) { reply(fd, "ERR|Kein Protokoll vorhanden\n"); return; }
        char line[1024]; char last[1024] = "Keine Ausgabe";
        while (fgets(line, sizeof(line), f)) {
            size_t n = strlen(line);
            while (n && (line[n-1] == '\n' || line[n-1] == '\r')) line[--n] = 0;
            if (n) snprintf(last, sizeof(last), "%s", line);
        }
        fclose(f);
        reply(fd, "OK|%s\n", last);
        return;
    }
    if (!strcmp(req, "REBOOT")) { reply(fd, "OK|Neustart\n"); sync(); sleep(1); execl("/sbin/reboot", "reboot", "-f", NULL); _exit(0); }
    if (!strcmp(req, "POWEROFF")) { reply(fd, "OK|Ausschalten\n"); sync(); sleep(1); execl("/sbin/poweroff", "poweroff", "-f", NULL); _exit(0); }
    reply(fd, "ERR|Unbekannter Befehl\n");
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    signal(SIGPIPE, SIG_IGN);
    signal(SIGHUP, on_sighup);
    reload_policy();
    mkdir("/run/valeos", 0700);
    int srv = socket(AF_UNIX, SOCK_STREAM, 0);
    if (srv < 0) { perror("socket"); return 1; }
    struct sockaddr_un addr; memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX; strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);
    unlink(SOCK_PATH);
    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    chmod(SOCK_PATH, 0660);
    listen(srv, 8);
    {
        FILE *uf = fopen("/proc/uptime", "r");
        double up = 0.0;
        if (uf) { if (fscanf(uf, "%lf", &up) != 1) up = 0.0; fclose(uf); }
        fprintf(stderr, "valeosd: ready up=%.2fs\n", up);
    }
    for (;;) {
        if (reload_pending) { reload_pending = 0; reload_policy(); }
        int c = accept(srv, NULL, NULL);
        if (c < 0) { if (errno == EINTR) continue; perror("accept"); return 1; }
        if (reload_pending) { reload_pending = 0; reload_policy(); }
        char req[MAX_REQ]; ssize_t n = read(c, req, sizeof(req) - 1);
        if (n > 0) { req[n] = 0; handle(c, req); }
        close(c);
    }
}
