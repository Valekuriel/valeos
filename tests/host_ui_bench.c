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
static uint64_t wakeups_total = 0;
static double t_start = 0, t_mark = 0, t_move = 0;
static int phase = 0, moves = 0;
static uint64_t flush_mark = 0, pixel_mark = 0;
static int dx_sign = 1;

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

static void bench_reset_counters(void) {
    flush_mark = perf_flushes;
    pixel_mark = perf_pixels;
    wakeups_total = 0;
}

static void bench_report(const char *name, const char *extra) {
    printf("bench: %s wakeups=%llu flushes=%llu pixels=%llu rss_kb=%ld%s%s\n", name,
           (unsigned long long)wakeups_total, (unsigned long long)(perf_flushes - flush_mark),
           (unsigned long long)(perf_pixels - pixel_mark), rss_kb(), extra && extra[0] ? " " : "",
           extra ? extra : "");
    fflush(stdout);
}

/* Progress hook used by the Files app (out/host_ui_probe.c observes it). */
static void bench_progress_hook(int done, int total) {
    (void)done;
    (void)total;
}

/* Called once per main-loop iteration, before lv_timer_handler(). */
static void bench_hook(void) {
    double t = now_s();
    if (!t_start) { t_start = t; bench_reset_counters(); phase = 0; return; }
    switch (phase) {
        case 0: /* startup settles, then idle desktop with animation off */
            if (t - t_start >= 1.2) { bench_reset_counters(); t_mark = t; phase = 1; }
            break;
        case 1:
            if (t - t_mark >= 2.0) {
                bench_report("idle_seconds=2", "");
                open_app(APP_SYSTEM);
                open_app(APP_SETTINGS);
                open_app(APP_HELP);
                t_mark = t;
                phase = 2;
            }
            break;
        case 2: /* let the three windows render, then measure idle with them */
            if (t - t_mark >= 0.8) {
                /* Flush any pending redraw of the window setup before counting,
                 * so a slow machine cannot leak setup pixels into the idle
                 * phase (0.1.0-beta.9). */
                lv_refr_now(NULL);
                bench_reset_counters();
                t_mark = t;
                phase = 3;
            }
            break;
        case 3:
            if (t - t_mark >= 2.0) {
                bench_report("idle_seconds=2 windows=3", "");
                bench_reset_counters();
                t_mark = t;
                t_move = 0;
                moves = 0;
                bench_poll_cap = 25;
                phase = 4;
            }
            break;
        case 4: { /* drag the active window by its title bar for one second */
            if (t_move == 0 || t - t_move >= 0.025) {
                t_move = t;
                int id = wm.active;
                if (id >= 0 && wm.w[id].exists && !wm.w[id].maximized && wm.w[id].snap == 0) {
                    ui_wm_move(&wm, id, dx_sign * 6, 0, W, H, TOP_H, TASK_H);
                    if (wm.w[id].cur.x <= 64) dx_sign = 1;
                    if (wm.w[id].cur.x >= 1280 - 64 - 300) dx_sign = -1;
                    lv_obj_set_pos(wins[id].win, (lv_coord_t)wm.w[id].cur.x, (lv_coord_t)wm.w[id].cur.y);
                    lv_refr_now(NULL);
                    moves++;
                }
            }
            if (t - t_mark >= 1.0) {
                char ex[48];
                snprintf(ex, sizeof(ex), "moves=%d", moves);
                bench_report("drag_seconds=1 windows=3", ex);
                /* 0.1.0-beta.11: dock three windows (left half, right half,
                 * top-left quarter) and measure idle again, then hold the
                 * Alt+Tab switcher open with the previews and measure idle. */
                window_snap(WIN_SYSTEM, UI_SNAP_LEFT);
                window_snap(WIN_SETTINGS, UI_SNAP_RIGHT);
                window_snap(WIN_HELP, UI_SNAP_TL);
                lv_refr_now(NULL);
                bench_poll_cap = 150;
                bench_reset_counters();
                t_mark = t;
                phase = 5;
            }
            break;
        }
        case 5:
            if (t - t_mark >= 2.0) {
                bench_report("idle_seconds=2 windows=3 docked=1", "");
                ui_alt_tab_begin(&wm, &alt_tab);
                alt_tab_overlay_show();
                lv_refr_now(NULL);
                bench_reset_counters();
                t_mark = t;
                phase = 6;
            }
            break;
        case 6:
            if (t - t_mark >= 2.0) {
                bench_report("idle_seconds=2 windows=3 docked=1 alttab=1", "");
                ui_alt_tab_cancel(&alt_tab);
                alt_tab_overlay_hide();
                /* 0.1.0-beta.12: idle with the quick panel open, then with the
                 * month calendar open. */
                quick_toggle();
                lv_refr_now(NULL);
                bench_reset_counters();
                t_mark = t;
                phase = 7;
            }
            break;
        case 7:
            if (t - t_mark >= 2.0) {
                bench_report("idle_seconds=2 quick=1", "");
                quick_close();
                cal_toggle();
                lv_refr_now(NULL);
                bench_reset_counters();
                t_mark = t;
                phase = 8;
            }
            break;
        case 8:
            if (t - t_mark >= 2.0) {
                bench_report("idle_seconds=2 calendar=1", "");
                cal_close();
                /* 0.1.0-beta.13: idle with the taskbar window preview open;
                 * the pointer rests on the System taskbar button. The hover
                 * transition of the button runs first, then the preview stays
                 * open and idle. */
                pointer_x = 196;
                pointer_y = 776;
                hover_update();
                lv_refr_now(NULL);
                t_mark = t;
                phase = 9;
            }
            break;
        case 9: /* let the hover transition settle before counting */
            if (t - t_mark >= 0.4) {
                lv_refr_now(NULL);
                bench_reset_counters();
                t_mark = t;
                phase = 10;
            }
            break;
        case 10:
            if (t - t_mark >= 2.0) {
                bench_report("idle_seconds=2 preview=1", "");
                preview_hide();
                phase = 11;
                _exit(0);
            }
            break;
        default:
            break;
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
    wakeups_total++;
    return __real_usleep(us);
}
int __real_poll(struct pollfd *fds, nfds_t nfds, int timeout);
int __wrap_poll(struct pollfd *fds, nfds_t nfds, int timeout) {
    wakeups_total++;
    return __real_poll(fds, nfds, timeout);
}
int main(int argc, char **argv) {
    (void)argc; (void)argv;
    return valeos_main(argc, argv);
}
