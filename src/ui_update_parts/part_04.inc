/* Shared state for signature download/verification in part_01. */
static char upd_pkg_sig_tmp[420] = "";
static char upd_pkg_sig_url[760] = "";

static const char *upd_pkg_pubkey_path(void) {
    const char *p = getenv("VALEOS_PKG_PUBKEY");
    if (p && p[0]) return p;
    return "/usr/lib/valeos/keys/valeos-pkg-signing.pub.pem";
}

/* Run curl twice in one helper process: 0 ok, 10 package failed, 20 signature
 * failed (so a missing .sig gets a clear message). */
static pid_t upd_spawn_curl2(const char *url1, const char *out1,
                             const char *url2, const char *out2, int timeout_s) {
    char ts[16];
    snprintf(ts, sizeof(ts), "%d", timeout_s);
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) {
        int fd = open("/dev/null", O_RDWR);
        if (fd >= 0) {
            (void)!dup2(fd, STDIN_FILENO);
            (void)!dup2(fd, STDOUT_FILENO);
            (void)!dup2(fd, STDERR_FILENO);
            if (fd > 2) close(fd);
        }
        for (int i = 0; i < 2; i++) {
            const char *url = i == 0 ? url1 : url2;
            const char *out = i == 0 ? out1 : out2;
            pid_t c = fork();
            if (c == 0) {
                execl("/usr/bin/curl", "curl", "-fsSL", "--connect-timeout", "10", "--max-time", ts,
                      "-A", "ValeOS-update", "-H", "Accept: application/vnd.github+json",
                      "-o", out, url, (char *)NULL);
                execlp("curl", "curl", "-fsSL", "--connect-timeout", "10", "--max-time", ts,
                       "-A", "ValeOS-update", "-H", "Accept: application/vnd.github+json",
                       "-o", out, url, (char *)NULL);
                _exit(127);
            }
            int st = 0;
            if (c < 0 || waitpid(c, &st, 0) != c || !WIFEXITED(st) || WEXITSTATUS(st) != 0)
                _exit(i == 0 ? 10 : 20);
        }
        _exit(0);
    }
    return p;
}

/* Read password_min_length from security-policy.conf into the UI logic. */
static int security_policy_reload(int logit) {
    const char *path = getenv("VALEOS_SECURITY_POLICY");
    if (!path || !path[0]) path = "/usr/lib/valeos/security-policy.conf";
    FILE *f = fopen(path, "r");
    if (f) {
        char text[4096];
        size_t n = fread(text, 1, sizeof(text) - 1, f);
        text[n] = 0;
        fclose(f);
        int m = ui_password_parse_min_length(text);
        if (m) ui_password_set_min_length(m);
    }
    if (logit) {
        fprintf(stderr, "valeos: policy reload password_min_length=%d\n", ui_password_min_length());
        fflush(stderr);
    }
    return ui_password_min_length();
}

/* Notify valeosd after package work so it reloads security-policy.conf.
 * VALEOS_DAEMON_SOCK overrides the socket path for host tests. */
static int upd_daemon_reload(void) {
    const char *path = getenv("VALEOS_DAEMON_SOCK");
    if (!path || !path[0]) path = "/run/valeos.sock";
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return 0;
    struct sockaddr_un a;
    memset(&a, 0, sizeof(a));
    a.sun_family = AF_UNIX;
    strncpy(a.sun_path, path, sizeof(a.sun_path) - 1);
    if (connect(fd, (struct sockaddr *)&a, sizeof(a)) != 0) { close(fd); return 0; }
    (void)!write(fd, "RELOAD\n", 7);
    char reply[160] = "";
    ssize_t n = read(fd, reply, sizeof(reply) - 1);
    close(fd);
    if (n <= 0) return 0;
    reply[n] = 0;
    return strncmp(reply, "OK|", 3) == 0;
}

static void upd_daemon_reload_note(void) {
    security_policy_reload(1);
    int ok = upd_daemon_reload();
    fprintf(stderr, "valeos: update daemon reload %s\n", ok ? "ok" : "unavailable");
    fflush(stderr);
}
