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
    int ok = upd_daemon_reload();
    fprintf(stderr, "valeos: update daemon reload %s\n", ok ? "ok" : "unavailable");
    fflush(stderr);
}
