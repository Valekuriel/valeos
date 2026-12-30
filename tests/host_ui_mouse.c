/* Host-side visual probe for the Files app (no QEMU, no real framebuffer).
 * Runs the real UI loop against a fake 1280x800 framebuffer, drives the real
 * LVGL pointer input and writes PPM screenshots to out/probe_*.ppm.
 * Build: see the command in out/probe_cmd.txt. */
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
static int probe_mode = 1;
static int probe_step = 0;
static int probe_fails = 0;
static double next_at = 0;
static char saved_notes_conf[128] = "";
static char saved_system_conf[128] = "";

static double now_s(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static void dump_ppm(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "probe: cannot write %s\n", path); return; }
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            const uint8_t *p = fakefb + ((size_t)y * (size_t)W + (size_t)x) * 4;
            fputc(p[2], f); fputc(p[1], f); fputc(p[0], f);
        }
    }
    fclose(f);
    fprintf(stderr, "probe: dump %s\n", path);
    fflush(stderr);
}

static void check(int cond, const char *msg) {
    fprintf(stderr, "probe: %s %s\n", cond ? "OK" : "FAIL", msg);
    fflush(stderr);
    if (!cond) probe_fails++;
}

static void wait_ms(int ms) { usleep((useconds_t)ms * 1000); }

static void pump(void) {
    for (int i = 0; i < 4; i++) lv_timer_handler();
}

static void send_input(void) {
    if (indev_read_timer) lv_timer_ready(indev_read_timer);
}

/* Real pointer input through the LVGL indev read callback (same path as
 * read_evdev on the device): the fake mouse moves, presses and releases. */
static void mouse_move(int x, int y) {
    pointer_x = x; pointer_y = y; pointer_down = 0;
    send_input(); pump();
    wait_ms(18); pump();
}

static void mouse_press(void) {
    pointer_down = 1;
    send_input(); pump();
    wait_ms(25); pump();
}

static void mouse_release(void) {
    pointer_down = 0;
    send_input(); pump();
    wait_ms(25); pump();
}

static void mouse_click(int x, int y) {
    mouse_move(x, y);
    mouse_press();
    mouse_release();
    wait_ms(30); pump();
}

static void mouse_double_click(int x, int y) {
    mouse_move(x, y);
    mouse_press(); mouse_release();
    wait_ms(35);
    mouse_press(); mouse_release();
    wait_ms(40); pump();
}

static void mouse_drag(int x0, int y0, int x1, int y1, int steps) {
    mouse_move(x0, y0);
    mouse_press();
    for (int i = 1; i <= steps; i++) {
        pointer_x = x0 + (x1 - x0) * i / steps;
        pointer_y = y0 + (y1 - y0) * i / steps;
        send_input(); pump();
        wait_ms(14); pump();
    }
    wait_ms(25); pump();
    mouse_release();
    wait_ms(40); pump();
}

static void click_obj(lv_obj_t *o) {
    if (!o) { check(0, "click target missing"); return; }
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    int x = (a.x1 + a.x2) / 2, y = (a.y1 + a.y2) / 2;
    fprintf(stderr, "probe: click %d,%d\n", x, y);
    mouse_click(x, y);
}

static void click_obj_at(lv_obj_t *o, int fx_pct, int fy_pct) {
    if (!o) { check(0, "click target missing"); return; }
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    int x = a.x1 + (a.x2 - a.x1) * fx_pct / 100;
    int y = a.y1 + (a.y2 - a.y1) * fy_pct / 100;
    fprintf(stderr, "probe: click %d,%d\n", x, y);
    mouse_click(x, y);
}

static int obj_has_label(lv_obj_t *o, const char *txt) {
    if (lv_obj_check_type(o, &lv_label_class)) {
        const char *t = lv_label_get_text(o);
        return t && !strcmp(t, txt);
    }
    uint32_t n = lv_obj_get_child_cnt(o);
    for (uint32_t i = 0; i < n; i++)
        if (obj_has_label(lv_obj_get_child(o, i), txt)) return 1;
    return 0;
}

static lv_obj_t *find_btn(lv_obj_t *root, const char *txt) {
    if (!root) return NULL;
    if (lv_obj_check_type(root, &lv_btn_class) && obj_has_label(root, txt)) return root;
    uint32_t n = lv_obj_get_child_cnt(root);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *r = find_btn(lv_obj_get_child(root, i), txt);
        if (r) return r;
    }
    return NULL;
}

static lv_obj_t *notes_content(void) { return wins[WIN_NOTES].content; }

static lv_obj_t *notes_prompt_root(void) {
    lv_obj_t *c = notes_content();
    if (!c) return NULL;
    uint32_t n = lv_obj_get_child_cnt(c);
    return n ? lv_obj_get_child(c, n - 1) : NULL;
}

static void key_tap(uint32_t code, int shift) {
    if (!shell_key_event(code, 1)) keyboard_key(code, shift);
    (void)shell_key_event(code, 0);
}

static void type_text(const char *s) {
    for (; *s; s++) {
        if (*s == ' ') { key_tap(KEY_SPACE, 0); continue; }
        int done = 0;
        for (uint32_t code = 1; code < 120 && !done; code++) {
            if (key_to_char(code, 0) == *s) { key_tap(code, 0); done = 1; }
            else if (key_to_char(code, 1) == *s) { key_tap(code, 1); done = 1; }
        }
    }
}

static int file_has(const char *path, const char *needle) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char buf[4096];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    return strstr(buf, needle) != NULL;
}

static void settings_lines(void) {
    const char *p = settings_write_path();
    fprintf(stderr, "probe: settings path %s\n", p ? p : "(none)");
    if (!p) return;
    FILE *f = fopen(p, "rb");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, "win_", 4)) {
            line[strcspn(line, "\n")] = 0;
            fprintf(stderr, "probe: settings %s\n", line);
        }
    }
    fclose(f);
}

static int settings_has(const char *p, const char *line) {
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    char buf[512];
    while (fgets(buf, sizeof(buf), f)) {
        buf[strcspn(buf, "\n")] = 0;
        if (!strcmp(buf, line)) { fclose(f); return 1; }
    }
    fclose(f);
    return 0;
}

static void finish(void) {
    fprintf(stderr, "probe: done mode=%d fails=%d\n", probe_mode, probe_fails);
    fflush(stderr);
    _exit(probe_fails ? 1 : 0);
}

static void run1(void) {
    lv_obj_t *c = notes_content();
    if (probe_step == 0) {
        check(start_open == 1, "start menu open at boot");
        click_obj(search_ta);
        type_text("notiz");
        check(start_visible_n == 1 && start_result_rows[0] != NULL, "search notiz shows one row");
        dump_ppm("out/probe_m1_start.ppm");
    } else if (probe_step == 1) {
        click_obj(start_result_rows[0]);
    } else if (probe_step == 2) {
        check(wm.w[WIN_NOTES].exists && wm.active == WIN_NOTES && !start_open,
              "click on start result opens Notes");
        check(notes_count == 1 && !strcmp(notes_entries[0].name, "Arbeit"), "notes list shows Arbeit");
        dump_ppm("out/probe_m2_notes_open.ppm");
    } else if (probe_step == 3) {
        click_obj_at(notes_ta_title, 50, 50);
        check(kb_focus == notes_ta_title && lv_obj_has_state(notes_ta_title, LV_STATE_FOCUSED),
              "click in title focuses title with amber frame");
        type_text("Hallo");
        check(!strcmp(notes_title_buf, "Hallo"), "typing goes into title");
    } else if (probe_step == 4) {
        click_obj_at(notes_ta_body, 50, 50);
        check(kb_focus == notes_ta_body && lv_obj_has_state(notes_ta_body, LV_STATE_FOCUSED),
              "click in body focuses body with amber frame");
        check(!lv_obj_has_state(notes_ta_title, LV_STATE_FOCUSED), "title frame cleared after body click");
        type_text("WELT EINS");
        key_tap(KEY_ENTER, 0);
        type_text("ZWEITE ZEILE");
        check(ui_note_words(notes_body_buf) == 4 && strlen(notes_body_buf) == 22, "body text with newline");
        dump_ppm("out/probe_m3_typed.ppm");
    } else if (probe_step == 5) {
        c = notes_content();
        click_obj(find_btn(c, "Speichern"));
        check(!strcmp(notes_loaded, "Hallo") && notes_dirty == 0, "Speichern button saves Hallo");
        check(file_has("/tmp/pf/notizen/Hallo.txt", "ZWEITE ZEILE"), "Hallo.txt written");
        dump_ppm("out/probe_m4_saved.ppm");
    } else if (probe_step == 6) {
        c = notes_content();
        click_obj(find_btn(c, "Neu"));
        check(!notes_loaded[0] && !notes_title_buf[0] && kb_focus == notes_ta_title,
              "Neu button starts blank note with title focus");
        type_text("Zweiter");
        key_tap(KEY_ENTER, 0);
        type_text("NOCH TEXT");
        check(kb_focus == notes_ta_body, "Enter in title moves to text");
        c = notes_content();
        click_obj(find_btn(c, "Speichern"));
        check(!strcmp(notes_loaded, "Zweiter") && notes_count == 3, "second note saved");
        dump_ppm("out/probe_m5_second.ppm");
    } else if (probe_step == 7) {
        lv_obj_t *row = find_btn(notes_list_box, "Arbeit");
        click_obj(row);
        check(!strcmp(notes_loaded, "Arbeit") && !strcmp(notes_body_buf, "Brot\nMilch\n"),
              "list click opens Arbeit");
        check(kb_focus == notes_ta_body, "opened note has body focus");
        dump_ppm("out/probe_m6_arbeit.ppm");
    } else if (probe_step == 8) {
        click_obj_at(notes_ta_body, 50, 50);
        type_text("x");
        check(notes_dirty == 1 && strchr(notes_body_buf, 'x') != NULL, "typing marks dirty");
        click_obj(find_btn(notes_list_box, "Hallo"));
        check(notes_prompt == NOTES_PROMPT_LEAVE, "dirty switch asks to save");
        dump_ppm("out/probe_m7_leave_prompt.ppm");
    } else if (probe_step == 9) {
        click_obj(find_btn(notes_prompt_root(), "Abbrechen"));
        check(notes_prompt == NOTES_PROMPT_NONE && !strcmp(notes_loaded, "Arbeit") && notes_dirty == 1,
              "Abbrechen keeps note and prompt closed");
        check(key_focus == NULL, "old button focus cleared after mouse click");
        check(file_has("/tmp/pf/notizen/Arbeit.txt", "x") == 0, "Arbeit.txt unchanged");
        dump_ppm("out/probe_m8_leave_cancel.ppm");
    } else if (probe_step == 10) {
        click_obj(find_btn(notes_list_box, "Hallo"));
        check(notes_prompt == NOTES_PROMPT_LEAVE, "leave prompt again");
        click_obj(find_btn(notes_prompt_root(), "Verwerfen"));
        check(notes_prompt == NOTES_PROMPT_NONE && !strcmp(notes_loaded, "Hallo") && notes_dirty == 0,
              "Verwerfen opens Hallo");
        check(strncmp(notes_body_buf, "WELT EINS", 9) == 0, "Hallo text loaded");
        dump_ppm("out/probe_m9_hallo.ppm");
    } else if (probe_step == 11) {
        c = notes_content();
        click_obj(find_btn(c, "Löschen"));
        check(notes_prompt == NOTES_PROMPT_DELETE, "Loeschen button asks");
        dump_ppm("out/probe_m10_delete_prompt.ppm");
    } else if (probe_step == 12) {
        click_obj(find_btn(notes_prompt_root(), "Abbrechen"));
        check(notes_prompt == NOTES_PROMPT_NONE && access("/tmp/pf/notizen/Hallo.txt", F_OK) == 0,
              "delete cancel keeps file");
    } else if (probe_step == 13) {
        c = notes_content();
        click_obj(find_btn(c, "Löschen"));
        check(notes_prompt == NOTES_PROMPT_DELETE, "delete prompt open");
        click_obj(find_btn(notes_prompt_root(), "Löschen"));
        check(notes_prompt == NOTES_PROMPT_NONE, "delete prompt closed");
        check(access("/tmp/pf/notizen/Hallo.txt", F_OK) != 0, "Hallo.txt removed by dialog click");
        check(!strcmp(notes_loaded, "Arbeit") && notes_count == 2, "next note opens after delete");
        dump_ppm("out/probe_m11_after_delete.ppm");
    } else if (probe_step == 14) {
        click_obj_at(notes_ta_body, 50, 50);
        check(kb_focus == notes_ta_body && lv_obj_has_state(notes_ta_body, LV_STATE_FOCUSED), "body focus");
        key_tap(KEY_TAB, 0);
        check(key_focus != NULL, "Tab sets a button focus");
        click_obj_at(notes_ta_body, 40, 30);
        check(key_focus == NULL && kb_focus == notes_ta_body, "body click clears button focus");
        type_text("Q");
        check(strstr(notes_body_buf, "Q") != NULL, "typing after click goes into body");
        dump_ppm("out/probe_m12_focus_body.ppm");
    } else if (probe_step == 15) {
        key_tap(KEY_TAB, 0);
        check(key_focus != NULL, "button focus before window switch");
        click_obj(start_btn);
        check(start_open == 1 && key_focus == NULL, "start button click clears button focus and opens menu");
        click_obj(search_ta);
        type_text("system");
        check(start_visible_n >= 1 && start_result_rows[0] != NULL, "search system shows row");
        click_obj(start_result_rows[0]);
        check(wm.active == WIN_SYSTEM && wm.w[WIN_SYSTEM].exists && !start_open, "start result opens System");
        check(notes_ta_body && !lv_obj_has_state(notes_ta_body, LV_STATE_FOCUSED) && kb_focus == NULL,
              "notes focus frame cleared when System active");
        dump_ppm("out/probe_m13_system.ppm");
    } else if (probe_step == 16) {
        click_obj(wins[WIN_NOTES].task_btn);
        check(wm.active == WIN_NOTES && !wm.w[WIN_NOTES].minimized, "taskbar click brings Notes back");
        check(kb_focus == notes_ta_body && lv_obj_has_state(notes_ta_body, LV_STATE_FOCUSED),
              "taskbar click restores body focus and amber frame");
        dump_ppm("out/probe_m14_taskbar_notes.ppm");
    } else if (probe_step == 17) {
        click_obj(wins[WIN_NOTES].task_btn);
        check(wm.w[WIN_NOTES].minimized == 1, "taskbar click on active window minimizes");
        click_obj(wins[WIN_NOTES].task_btn);
        check(wm.w[WIN_NOTES].minimized == 0 && wm.active == WIN_NOTES, "second taskbar click restores");
    } else if (probe_step == 18) {
        /* Toasts sit above the taskbar and cover the bottom-right corner for a
         * few seconds. Click the toast to open the notification centre, then
         * click the backdrop to close it, so the corner is free again. */
        if (toast_obj) {
            lv_area_t ta;
            lv_obj_get_coords(toast_obj, &ta);
            mouse_click((ta.x1 + ta.x2) / 2, (ta.y1 + ta.y2) / 2);
            wait_ms(80); pump();
            check(notif_is_open == 1, "toast click opens notification centre");
            dump_ppm("out/probe_m15_notif_center.ppm");
            mouse_click(640, 300);
            wait_ms(80); pump();
            check(notif_is_open == 0, "backdrop click closes notification centre");
        } else if (notif_is_open) {
            mouse_click(640, 300);
            wait_ms(80); pump();
            check(notif_is_open == 0, "backdrop click closes notification centre");
        }
        UiRect r0 = wm.w[WIN_NOTES].cur;
        lv_area_t a;
        lv_obj_get_coords(wins[WIN_NOTES].grip, &a);
        int gx = (a.x1 + a.x2) / 2, gy = (a.y1 + a.y2) / 2;
        mouse_drag(gx, gy, gx - 260, gy - 140, 8);
        UiRect r = wm.w[WIN_NOTES].cur;
        check(r.w == r0.w - 260 && r.h == r0.h - 140 && r.x == r0.x && r.y == r0.y,
              "grip drag resizes Notes by mouse");
        fprintf(stderr, "probe: notes rect after grip %d,%d,%d,%d\n", r.x, r.y, r.w, r.h);
        snprintf(saved_notes_conf, sizeof(saved_notes_conf), "win_notes=%d,%d,%d,%d,0", r.x, r.y, r.w, r.h);
        const char *sp = settings_write_path();
        check(saved_geoms[WIN_NOTES].valid && saved_geoms[WIN_NOTES].w == r.w &&
              saved_geoms[WIN_NOTES].h == r.h, "win_notes stored in memory");
        check(sp && settings_has(sp, saved_notes_conf), "win_notes line written to settings file");
        dump_ppm("out/probe_m16_notes_resized.ppm");
    } else if (probe_step == 19) {
        UiRect r0 = wm.w[WIN_NOTES].cur;
        int tx = r0.x + r0.w / 2, ty = r0.y + TITLE_H / 2;
        mouse_drag(tx, ty, tx + 80, ty + 40, 6);
        UiRect r = wm.w[WIN_NOTES].cur;
        check(r.x == r0.x + 80 && r.y == r0.y + 40 && r.w == r0.w && r.h == r0.h,
              "titlebar drag moves Notes by mouse");
        fprintf(stderr, "probe: notes rect after move %d,%d,%d,%d\n", r.x, r.y, r.w, r.h);
        snprintf(saved_notes_conf, sizeof(saved_notes_conf), "win_notes=%d,%d,%d,%d,0", r.x, r.y, r.w, r.h);
        const char *sp = settings_write_path();
        check(sp && settings_has(sp, saved_notes_conf), "moved win_notes written");
        dump_ppm("out/probe_m17_notes_moved.ppm");
    } else if (probe_step == 20) {
        /* Click visible part of the inactive System window (right strip). */
        key_tap(KEY_TAB, 0);
        check(key_focus != NULL, "Notes button focus before clicking other window");
        mouse_click(1120, 340);
        check(wm.active == WIN_SYSTEM, "window-to-window click activates System");
        check(key_focus == NULL, "old Notes button focus cleared on window click");
        check(notes_ta_body && !lv_obj_has_state(notes_ta_body, LV_STATE_FOCUSED) && kb_focus == NULL,
              "Notes body frame cleared on window click");
        dump_ppm("out/probe_m18_click_system.ppm");
    } else if (probe_step == 21) {
        UiRect r0 = wm.w[WIN_SYSTEM].cur;
        lv_area_t a;
        lv_obj_get_coords(wins[WIN_SYSTEM].grip, &a);
        int gx = (a.x1 + a.x2) / 2, gy = (a.y1 + a.y2) / 2;
        mouse_drag(gx, gy, gx - 430, gy - 260, 10);
        UiRect r = wm.w[WIN_SYSTEM].cur;
        check(r.w == r0.w - 430 && r.h == r0.h - 260, "grip drag resizes System by mouse");
        int tx = r.x + r.w / 2, ty = r.y + TITLE_H / 2;
        mouse_drag(tx, ty, tx + 470, ty + 300, 8);
        r = wm.w[WIN_SYSTEM].cur;
        fprintf(stderr, "probe: system rect %d,%d,%d,%d\n", r.x, r.y, r.w, r.h);
        snprintf(saved_system_conf, sizeof(saved_system_conf), "win_system=%d,%d,%d,%d,0", r.x, r.y, r.w, r.h);
        const char *sp = settings_write_path();
        check(sp && settings_has(sp, saved_system_conf), "win_system written after resize/move");
        dump_ppm("out/probe_m19_system_moved.ppm");
    } else if (probe_step == 22) {
        /* Click visible title bar of inactive Notes on the left. */
        UiRect r = wm.w[WIN_NOTES].cur;
        mouse_click(r.x + 250, r.y + TITLE_H / 2);
        check(wm.active == WIN_NOTES, "titlebar click focuses inactive Notes");
        check(kb_focus == notes_ta_body && lv_obj_has_state(notes_ta_body, LV_STATE_FOCUSED),
              "Notes body gets focus frame after titlebar click");
        dump_ppm("out/probe_m20_click_notes_title.ppm");
    } else if (probe_step == 23) {
        /* Click visible part of inactive System again, then visible Notes body. */
        mouse_click(1150, 450);
        check(wm.active == WIN_SYSTEM, "click on System content focuses System");
        UiRect r = wm.w[WIN_NOTES].cur;
        /* Notes body is visible left of System (System starts at x 534). */
        mouse_click(r.x + 232 + 40, r.y + TITLE_H + 130);
        check(wm.active == WIN_NOTES, "click on Notes body area focuses inactive Notes");
        check(kb_focus == notes_ta_body && lv_obj_has_state(notes_ta_body, LV_STATE_FOCUSED),
              "click on inactive Notes body gives body focus frame");
        type_text("M");
        check(strstr(notes_body_buf, "M") != NULL, "typing after window click lands in Notes body");
        dump_ppm("out/probe_m21_notes_body_inactive.ppm");
    } else if (probe_step == 24) {
        UiRect r = wm.w[WIN_NOTES].cur;
        mouse_double_click(r.x + r.w / 2, r.y + TITLE_H / 2);
        check(wm.w[WIN_NOTES].maximized == 1, "double click titlebar maximizes Notes");
        dump_ppm("out/probe_m22_maximized.ppm");
    } else if (probe_step == 25) {
        mouse_double_click(W / 2, WORK_TOP + TITLE_H / 2);
        check(wm.w[WIN_NOTES].maximized == 0, "double click again restores Notes");
        UiRect r = wm.w[WIN_NOTES].cur;
        fprintf(stderr, "probe: notes rect restored %d,%d,%d,%d\n", r.x, r.y, r.w, r.h);
        snprintf(saved_notes_conf, sizeof(saved_notes_conf), "win_notes=%d,%d,%d,%d,0", r.x, r.y, r.w, r.h);
        const char *sp = settings_write_path();
        check(sp && settings_has(sp, saved_notes_conf), "restored win_notes written");
        dump_ppm("out/probe_m23_restored.ppm");
        settings_lines();
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}

static void run2(void) {
    if (probe_step == 0) {
        check(settings_read_path() && strstr(settings_read_path(), "valeos-settings.conf") != NULL,
              "restart reads saved settings file");
        open_app(APP_NOTES);
        open_app(APP_SYSTEM);
        UiRect n = wm.w[WIN_NOTES].cur, sy = wm.w[WIN_SYSTEM].cur;
        fprintf(stderr, "probe: restored notes %d,%d,%d,%d system %d,%d,%d,%d\n",
                n.x, n.y, n.w, n.h, sy.x, sy.y, sy.w, sy.h);
        check(n.x == 144 && n.y == 110 && n.w == 892 && n.h == 502,
              "Notes geometry restored after restart");
        check(sy.x == 534 && sy.y == 370 && sy.w == 722 && sy.h == 382,
              "System geometry restored after restart");
        dump_ppm("out/probe_m24_restart.ppm");
        probe_step = 1;
        next_at = now_s() + 0.3;
        return;
    }
    finish();
}

static void bench_progress_hook(int done, int total) { (void)done; (void)total; }

static void bench_hook(void) {
    double t = now_s();
    if (t < next_at) return;
    if (probe_mode == 2) run2();
    else run1();
}

int __real_open(const char *path, int flags, ...);
int __wrap_open(const char *path, int flags, ...) {
    va_list ap;
    va_start(ap, flags);
    int mode = va_arg(ap, int);
    va_end(ap);
    if (!strcmp(path, "/dev/fb0")) return 42;
    return __real_open(path, flags, mode);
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
int __wrap_usleep(unsigned int us) { return __real_usleep(us); }
int __real_poll(struct pollfd *fds, nfds_t nfds, int timeout);
int __wrap_poll(struct pollfd *fds, nfds_t nfds, int timeout) { return __real_poll(fds, nfds, timeout); }

int main(int argc, char **argv) {
    if (argc > 1 && argv[1][0] == '2') probe_mode = 2;
    return valeos_main(argc, argv);
}
