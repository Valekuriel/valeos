#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
int main(int argc, char **argv) {
    char req[2048] = {0};
    for (int i = 1; i < argc; i++) {
        if (i > 1) strncat(req, " ", sizeof(req) - strlen(req) - 1);
        strncat(req, argv[i], sizeof(req) - strlen(req) - 1);
    }
    strncat(req, "\n", sizeof(req) - strlen(req) - 1);
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return 1;
    struct sockaddr_un a; memset(&a, 0, sizeof(a)); a.sun_family = AF_UNIX;
    strncpy(a.sun_path, "/run/valeos.sock", sizeof(a.sun_path) - 1);
    if (connect(fd, (struct sockaddr *)&a, sizeof(a)) < 0) { perror("valeosd not reachable"); return 1; }
    (void)!write(fd, req, strlen(req));
    char buf[4096]; ssize_t n;
    while ((n = read(fd, buf, sizeof(buf))) > 0) (void)!write(1, buf, (size_t)n);
    close(fd);
    return 0;
}
