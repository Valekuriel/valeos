/* Host-side benchmark for the ValeOS shell (no QEMU, no real framebuffer).
 * Build: see tests/bench_host.sh. Runs the real UI event loop against a fake
 * 1280x800 framebuffer and reports idle wakeups, flushes, flushed pixels and RSS. */
#define _GNU_SOURCE
#include <poll.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <linux/fb.h>

#define main valeos_main
#include "../src/ui.c"
#undef main

static uint8_t fakefb[1280 * 800 * 4];
static uint64_t wakeups_total = 0, wakeups_idle = 0;
static uint64_t flush_mark = 0, pixel_mark = 0;
static double t_start = 0, t_mark = 0;
static int idle_phase = 0, done = 0;

static double now_s(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static long rss_kb(void) {
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return -1;
    char line[256];
    long kb = -1;
    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, "VmRSS:", 6)) { sscanf(line + 6, "%ld", &kb); break; }
    }
    fclose(f);
    return kb;
}

static void sample_phase(void) {
    if (done) return;
    double t = now_s();
    if (!idle_phase && t - t_start >= 1.2) {
        idle_phase = 1;
        t_mark = t;
        flush_mark = perf_flushes;
        pixel_mark = perf_pixels;
        wakeups_idle = 0;
    }
    if (idle_phase && t - t_mark >= 2.0) {
        done = 1;
        printf("bench: wakeups_startup=%llu flushes_startup=%llu pixels_startup=%llu\n",
               (unsigned long long)wakeups_total, (unsigned long long)perf_flushes,
               (unsigned long long)perf_pixels);
        printf("bench: idle_seconds=2 wakeups_idle=%llu flushes_idle=%llu pixels_idle=%llu rss_kb=%ld\n",
               (unsigned long long)wakeups_idle, (unsigned long long)(perf_flushes - flush_mark),
               (unsigned long long)(perf_pixels - pixel_mark), rss_kb());
        fflush(stdout);
        _exit(0);
    }
}

int __real_open(const char *path, int flags, ...);
int __wrap_open(const char *path, int flags, ...) {
    (void)flags;
    if (!strcmp(path, "/dev/fb0")) return 42;
    return -1;
}
int __real_ioctl(int fd, unsigned long req, ...);
int __wrap_ioctl(int fd, unsigned long req, ...) {
    va_list ap;
    va_start(ap, req);
    void *arg = va_arg(ap, void *);
    va_end(ap);
    if (fd != 42) return -1;
    if (req == FBIOGET_VSCREENINFO) {
        struct fb_var_screeninfo *v = arg;
        memset(v, 0, sizeof(*v));
        v->xres = 1280; v->yres = 800; v->bits_per_pixel = 32;
        v->red.offset = 16; v->green.offset = 8; v->blue.offset = 0;
        return 0;
    }
    if (req == FBIOGET_FSCREENINFO) {
        struct fb_fix_screeninfo *f = arg;
        memset(f, 0, sizeof(*f));
        f->line_length = 1280 * 4;
        f->smem_len = sizeof(fakefb);
        return 0;
    }
    return -1;
}
void *__real_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off);
void *__wrap_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off) {
    if (fd == 42) return fakefb;
    return __real_mmap(addr, len, prot, flags, fd, off);
}
int __real_munmap(void *addr, size_t len);
int __wrap_munmap(void *addr, size_t len) {
    if (addr == fakefb) return 0;
    return __real_munmap(addr, len);
}

int __real_usleep(unsigned int us);
int __wrap_usleep(unsigned int us) {
    if (!t_start) t_start = now_s();
    sample_phase();
    wakeups_total++;
    if (idle_phase) wakeups_idle++;
    int r = __real_usleep(us);
    sample_phase();
    return r;
}
int __real_poll(struct pollfd *fds, nfds_t nfds, int timeout);
int __wrap_poll(struct pollfd *fds, nfds_t nfds, int timeout) {
    if (!t_start) t_start = now_s();
    sample_phase();
    wakeups_total++;
    if (idle_phase) wakeups_idle++;
    int r = __real_poll(fds, nfds, timeout);
    sample_phase();
    return r;
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    return valeos_main(argc, argv);
}
