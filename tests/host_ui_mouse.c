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

static lv_obj_t *find_btn_rec(lv_obj_t *root, const char *txt, int *nth) {
    if (!root) return NULL;
    if (lv_obj_check_type(root, &lv_btn_class) && obj_has_label(root, txt)) {
        if (*nth == 0) return root;
        (*nth)--;
    }
    uint32_t n = lv_obj_get_child_cnt(root);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *r = find_btn_rec(lv_obj_get_child(root, i), txt, nth);
        if (r) return r;
    }
    return NULL;
}

static lv_obj_t *find_btn_n(lv_obj_t *root, const char *txt, int nth) {
    return find_btn_rec(root, txt, &nth);
}

static int sclick(const char *txt, int nth) {
    lv_obj_t *c = wins[WIN_SETTINGS].content;
    lv_obj_t *b = find_btn_n(c, txt, nth);
    if (!b) { check(0, txt); return 0; }
    click_obj(b);
    return 1;
}

/* Fake evdev pipe: real EV_REL wheel and EV_KEY right-click events go through
 * read_evdev() exactly like the device. */
static int evpipe[2] = { -1, -1 };

static void ev_init(void) {
    if (evpipe[0] >= 0) return;
    if (pipe(evpipe) != 0) return;
    fcntl(evpipe[0], F_SETFL, O_NONBLOCK);
    evfds[0] = evpipe[0];
    nev = 1;
}

static void ev_push(uint16_t type, uint16_t code, int32_t val) {
    struct input_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = type;
    ev.code = code;
    ev.value = val;
    (void)!write(evpipe[1], &ev, sizeof(ev));
}

static void ev_flush(void) {
    send_input(); pump();
    wait_ms(25); pump();
}

static void right_click(int x, int y) {
    ev_init();
    mouse_move(x, y);
    ev_push(EV_KEY, BTN_RIGHT, 1);
    ev_flush();
    ev_push(EV_KEY, BTN_RIGHT, 0);
    ev_flush();
    wait_ms(35); pump();
}

static void wheel_turn(int dir) {
    ev_init();
    ev_push(EV_REL, REL_WHEEL, dir);
    ev_flush();
    wait_ms(35); pump();
}

static int conf_has(const char *line) {
    const char *sp = settings_write_path();
    return sp && settings_has(sp, line);
}

static int file_exists(const char *p) { return access(p, F_OK) == 0; }

static int fl_idx_of(const char *name) {
    fl_use_ctx(0);
    for (int i = 0; i < fl_count; i++)
        if (!strcmp(fl_entries[i].name, name)) return i;
    return -1;
}

static int ctx_menu_at(int x, int y, int n) {
    if (!ctx_menu) return 0;
    int mw = 248, mh = 8 + n * 42;
    int ex = x, ey = y;
    ui_ctx_place(x, y, mw, mh, W, settings.taskbar_top ? H : TASK_Y, WORK_TOP, &ex, &ey);
    return lv_obj_get_x(ctx_menu) == ex && lv_obj_get_y(ctx_menu) == ey;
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

static void run3(void) {
    lv_obj_t *c = wins[WIN_FILES].content;
    if (probe_step == 0) {
        ev_init();
        open_app(APP_FILES);
        fl_use_ctx(0);
        check(wm.w[WIN_FILES].exists && wm.active == WIN_FILES, "click/start opens Files window");
        check(!strcmp(files_home(), "/tmp/pf/files") && !strcmp(fl_path, files_home()),
              "Files uses harness fixture folder");
        check(fl_count >= 32, "Files lists fixture entries");
        dump_ppm("out/probe_f1_list.ppm");
    } else if (probe_step == 1) {
        fl_use_ctx(0);
        int i3 = fl_idx_of("f03.txt"), i5 = fl_idx_of("f05.txt"), i6 = fl_idx_of("f06.txt"), i8 = fl_idx_of("f08.txt");
        click_obj(find_btn(fl_list, "f05.txt"));
        check(ui_sel_count(&fl_sel) == 1 && ui_sel_has(&fl_sel, i5), "single click selects a row");
        ctrl_down = 1;
        click_obj(find_btn(fl_list, "f06.txt"));
        ctrl_down = 0;
        check(ui_sel_count(&fl_sel) == 2 && ui_sel_has(&fl_sel, i5) && ui_sel_has(&fl_sel, i6),
              "Ctrl+click adds a row to the selection");
        shift_down = 1;
        click_obj(find_btn(fl_list, "f08.txt"));
        shift_down = 0;
        check(ui_sel_count(&fl_sel) >= 3 && ui_sel_has(&fl_sel, i8), "Shift+click extends the selection");
        click_obj(find_btn(fl_list, "f03.txt"));
        check(ui_sel_count(&fl_sel) == 1 && ui_sel_has(&fl_sel, i3), "plain click selects one row again");
        dump_ppm("out/probe_f2_selected.ppm");
    } else if (probe_step == 2) {
        fl_use_ctx(0);
        lv_obj_t *row = find_btn(fl_list, "Ordner");
        if (!row) { check(0, "Ordner row"); }
        else {
            lv_area_t a;
            lv_obj_get_coords(row, &a);
            mouse_double_click((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
            wait_ms(100); pump();
        }
        fl_use_ctx(0);
        check(!strcmp(ui_path_base(fl_path), "Ordner") && fl_count == 1 &&
              !strcmp(fl_entries[0].name, "Rezept.txt"), "double click opens the folder");
        dump_ppm("out/probe_f3_folder.ppm");
    } else if (probe_step == 3) {
        fl_use_ctx(0);
        click_obj(find_btn(fl_list, "Rezept.txt"));
        lv_obj_t *row = find_btn(fl_list, "Rezept.txt");
        if (!row) { check(0, "Rezept.txt row"); }
        else {
            lv_area_t a;
            lv_obj_get_coords(row, &a);
            mouse_double_click((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
            wait_ms(100); pump();
        }
        fl_use_ctx(0);
        check(fl_view != 0, "double click opens the text viewer");
        dump_ppm("out/probe_f4_textview.ppm");
    } else if (probe_step == 4) {
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Zurück"));
        fl_use_ctx(0);
        check(fl_view == 0, "viewer Zurueck click returns to the list");
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Zurück"));
        fl_use_ctx(0);
        check(!strcmp(fl_path, files_home()), "toolbar Zurueck goes back to home");
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Vor"));
        fl_use_ctx(0);
        check(!strcmp(ui_path_base(fl_path), "Ordner"), "toolbar Vor goes forward to Ordner");
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Start"));
        fl_use_ctx(0);
        check(!strcmp(fl_path, files_home()), "toolbar Start goes home");
        dump_ppm("out/probe_f5_toolbar.ppm");
    } else if (probe_step == 5) {
        fl_use_ctx(0);
        c = wins[WIN_FILES].content;
        /* Click the path bar, then let Enter open the path from the field. */
        click_obj(fl_ta_path);
        check(kb_focus == fl_ta_path && lv_obj_has_state(fl_ta_path, LV_STATE_FOCUSED),
              "click on path field focuses it with amber frame");
        lv_textarea_set_text(fl_ta_path, "/tmp/pf/files/Ordner");
        key_tap(KEY_ENTER, 0);
        fl_use_ctx(0);
        check(!strcmp(fl_path, "/tmp/pf/files/Ordner"), "Enter in clicked path field navigates");
        /* Breadcrumb click back to /tmp/pf. */
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "pf"));
        fl_use_ctx(0);
        check(!strcmp(fl_path, "/tmp/pf"), "crumb click jumps to /tmp/pf");
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Start"));
        fl_use_ctx(0);
        check(!strcmp(fl_path, files_home()), "Start returns to fixture home");
        dump_ppm("out/probe_f6_pathbar.ppm");
    } else if (probe_step == 6) {
        fl_use_ctx(0);
        lv_area_t a;
        lv_obj_get_coords(fl_list, &a);
        mouse_move((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
        int y0 = (int)lv_obj_get_scroll_y(fl_list);
        wheel_turn(-1);
        int y1 = (int)lv_obj_get_scroll_y(fl_list);
        check(y1 > y0, "mouse wheel down scrolls the file list down");
        dump_ppm("out/probe_f7_scrolled.ppm");
        wheel_turn(1);
        int y2 = (int)lv_obj_get_scroll_y(fl_list);
        check(y2 < y1, "mouse wheel up scrolls back up");
    } else if (probe_step == 7) {
        fl_use_ctx(0);
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Neuer Ordner"));
        check(fl_dialog_mode == 1 && fl_dialog != NULL, "Neuer Ordner button opens the dialog");
        check(kb_focus == fl_input_ta && lv_obj_has_state(fl_input_ta, LV_STATE_FOCUSED),
              "new folder dialog focuses the name field");
        type_text("Klickordner");
        click_obj(find_btn(fl_dialog, "Anlegen"));
        fl_use_ctx(0);
        check(fl_dialog_mode == 0 && fl_idx_of("Klickordner") >= 0 &&
              file_exists("/tmp/pf/files/Klickordner"), "Anlegen click creates the folder");
        dump_ppm("out/probe_f8_new_folder.ppm");
    } else if (probe_step == 8) {
        fl_use_ctx(0);
        click_obj(find_btn(fl_list, "Klickordner"));
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Löschen"));
        check(fl_dialog_mode == 3 && fl_dialog != NULL, "Loeschen button opens the confirmation");
        lv_area_t ca;
        lv_obj_get_coords(c, &ca);
        mouse_click(ca.x1 + 20, ca.y1 + 20);
        check(fl_dialog_mode == 3 && file_exists("/tmp/pf/files/Klickordner"),
              "click beside the dialog does not trigger anything");
        key_tap(KEY_ESC, 0);
        check(fl_dialog_mode == 0 && file_exists("/tmp/pf/files/Klickordner"),
              "Esc closes the confirmation without deleting");
        dump_ppm("out/probe_f9_dialog_cancel.ppm");
    } else if (probe_step == 9) {
        /* The row is still selected after Esc. Clicking it again right away
         * would count as a double click and open the folder. */
        fl_use_ctx(0);
        c = wins[WIN_FILES].content;
        click_obj(find_btn(c, "Löschen"));
        check(fl_dialog_mode == 3, "confirmation open again");
        dump_ppm("out/probe_f10_dialog_confirm.ppm");
        click_obj(find_btn(fl_dialog, "Ja, löschen"));
        fl_use_ctx(0);
        check(fl_dialog_mode == 0 && !file_exists("/tmp/pf/files/Klickordner"),
              "Ja, loeschen click moves the folder to trash");
    } else if (probe_step == 10) {
        fl_use_ctx(0);
        lv_obj_t *row = find_btn(fl_list, "f07.txt");
        if (!row) { check(0, "f07 row"); }
        else {
            lv_area_t a;
            lv_obj_get_coords(row, &a);
            right_click((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
        }
        check(context_is_open && ctx_win_id == WIN_FILES && ctx_menu != NULL,
              "right click on a file row opens the file context menu");
        if (ctx_menu) {
            check(ctx_menu_at(pointer_x, pointer_y, ctx_n), "file context menu opens at expected place");
            click_obj(find_btn(ctx_menu, "Kopieren"));
        }
        fl_use_ctx(0);
        check(!context_is_open && fl_clip_n == 1, "Kopieren entry copies the selected file");
        dump_ppm("out/probe_f11_context.ppm");
    } else if (probe_step == 11) {
        fl_use_ctx(0);
        click_obj(find_btn(wins[WIN_FILES].content, "Papierkorb"));
        fl_use_ctx(0);
        check(fl_idx_of("Klickordner") >= 0, "Papierkorb button shows the trashed folder");
        dump_ppm("out/probe_f12_trash.ppm");
        click_obj(find_btn(wins[WIN_FILES].content, "Papierkorb leeren"));
        check(fl_dialog_mode == 4 && fl_dialog != NULL, "Papierkorb leeren opens the confirmation");
        if (fl_dialog) click_obj(find_btn(fl_dialog, "Abbrechen"));
        fl_use_ctx(0);
        check(fl_dialog_mode == 0 && fl_idx_of("Klickordner") >= 0, "Abbrechen keeps the trash entry");
        click_obj(find_btn(wins[WIN_FILES].content, "Papierkorb leeren"));
        check(fl_dialog_mode == 4 && fl_dialog != NULL, "trash confirmation open again");
        dump_ppm("out/probe_f13_trash_confirm.ppm");
        if (fl_dialog) click_obj(find_btn(fl_dialog, "Ja, leeren"));
        fl_use_ctx(0);
        check(fl_dialog_mode == 0 && fl_count == 0, "Ja, leeren click empties the trash");
        dump_ppm("out/probe_f14_trash_empty.ppm");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}

static void run4(void) {
    lv_obj_t *c = wins[WIN_SETTINGS].content;
    if (probe_step == 0) {
        open_app(APP_SETTINGS);
        check(wm.w[WIN_SETTINGS].exists && wm.active == WIN_SETTINGS, "Settings window opens");
        check(settings_tab == 0, "Settings starts on Look tab");
        dump_ppm("out/probe_s1_look.ppm");
    } else if (probe_step == 1) {
        static const char *const tabs[7] = { "Darstellung", "Uhr & Datum", "Ton", "Bildschirm", "Konto", "Standard", "Ton & Leiste" };
        for (int i = 0; i < 7; i++) {
            sclick(tabs[i], 0);
            check(settings_tab == i, tabs[i]);
        }
        sclick("Darstellung", 0);
        check(settings_tab == 0, "back on Look tab");
        dump_ppm("out/probe_s2_tabs.ppm");
    } else if (probe_step == 2) {
        sclick("Hell", 0);
        check(settings.theme == 1 && settings_dirty == 1, "Hell preview changes theme");
        sclick("Streifen", 0);
        check(settings.pattern == 1, "Streifen preview changes background");
        sclick("An", 0);
        check(settings.anim == 1, "ambient An changes anim");
        sclick("Oben", 0);
        check(settings.taskbar_top == 1, "taskbar Oben changes position");
        sclick("Groß", 0);
        check(settings.taskbar_size == 2, "taskbar Gross changes size");
        c = wins[WIN_SETTINGS].content;
        lv_area_t a;
        lv_obj_get_coords(c, &a);
        mouse_click(a.x1 + 24 + 44 + 18, a.y1 + 356 + 18);
        check(settings.accent == accent_palette[1], "accent swatch click selects palette colour 2");
        sclick("+", 0);
        check(settings.accent != accent_palette[1], "custom accent + button changes colour");
        unsigned acc = settings.accent;
        char line[64];
        dump_ppm("out/probe_s3_look_preview.ppm");
        sclick("Übernehmen", 0);
        check(saved_settings.theme == 1 && saved_settings.pattern == 1 && saved_settings.anim == 1 &&
              saved_settings.taskbar_top == 1 && saved_settings.taskbar_size == 2 && settings_dirty == 0,
              "Uebernehmen saves the preview values");
        check(conf_has("theme=1") && conf_has("pattern=1") && conf_has("anim=1") &&
              conf_has("taskbar_top=1") && conf_has("taskbar_size=2"), "settings file has Look values");
        snprintf(line, sizeof(line), "accent=%06x", acc);
        check(conf_has(line), "settings file has custom accent");
        dump_ppm("out/probe_s4_look_applied.ppm");
    } else if (probe_step == 3) {
        /* Preview a later change and discard it with Zurueck. */
        sclick("Dunkel", 0);
        check(settings.theme == 0 && settings_dirty == 1, "Dunkel is only a preview now");
        sclick("Zurück", 0);
        check(settings.theme == 1 && settings_dirty == 0 && saved_settings.theme == 1,
              "Zurueck discards the preview");
        check(conf_has("theme=1"), "Zurueck leaves the saved file alone");
        dump_ppm("out/probe_s5_back.ppm");
    } else if (probe_step == 4) {
        sclick("Uhr & Datum", 0);
        sclick("12 Stunden", 0);
        check(settings.clock12 == 1, "12 Stunden toggles clock12");
        sclick("An", 0);
        check(settings.show_seconds == 1, "seconds An toggles show_seconds");
        sclick("Übernehmen", 0);
        check(conf_has("clock12=1") && conf_has("show_seconds=1"), "clock values written to settings file");
        dump_ppm("out/probe_s6_clock.ppm");
    } else if (probe_step == 5) {
        sclick("Ton", 0);
        sclick("Aus", 0);
        check(settings.sound == 0, "sound Aus toggles sound");
        sclick("Mittel", 0);
        check(settings.volume == 60, "Mittel sets volume 60");
        sclick("Aus", 1);
        check(settings.notify_allowed == 0, "notifications Aus toggles notify_allowed");
        sclick("Übernehmen", 0);
        check(conf_has("sound=0") && conf_has("volume=60") && conf_has("notify_allowed=0"),
              "sound values written to settings file");
        dump_ppm("out/probe_s7_sound.ppm");
    } else if (probe_step == 6) {
        sclick("Bildschirm", 0);
        sclick("5 Minuten", 0);
        check(settings.timeout_min == 5, "5 Minuten sets timeout");
        sclick("English", 0);
        check(settings.lang == 1, "English toggles language");
        sclick("Deutsch", 0);
        check(settings.lang == 0, "Deutsch toggles language back");
        sclick("Übernehmen", 0);
        check(conf_has("timeout_min=5") && conf_has("lang=0"), "screen values written to settings file");
        dump_ppm("out/probe_s8_screen.ppm");
    } else if (probe_step == 7) {
        sclick("Konto", 0);
        c = wins[WIN_SETTINGS].content;
        click_obj(set_user_ta);
        check(kb_focus == set_user_ta && lv_obj_has_state(set_user_ta, LV_STATE_FOCUSED),
              "click in user name field focuses it");
        sclick("Passwort ändern", 0);
        check(set_pw_msg != NULL && strlen(lv_label_get_text(set_pw_msg)) > 0,
              "Passwort aendern click shows a message");
        dump_ppm("out/probe_s9_account.ppm");
    } else if (probe_step == 8) {
        sclick("Standard", 0);
        sclick("Auf Standard zurücksetzen", 0);
        check(reset_armed == 1, "Reset button arms the confirmation");
        sclick("Abbrechen", 0);
        check(reset_armed == 0, "Abbrechen disarms the reset");
        sclick("Auf Standard zurücksetzen", 0);
        check(reset_armed == 1, "Reset armed again");
        dump_ppm("out/probe_s10_reset_prompt.ppm");
        sclick("Wirklich zurücksetzen?", 0);
        check(reset_armed == 0 && settings.theme == 0 && settings.taskbar_top == 0 &&
              saved_settings.theme == 0, "second reset click restores defaults");
        check(conf_has("theme=0") && conf_has("taskbar_top=0") && conf_has("sound=1") &&
              conf_has("volume=60"), "reset writes default values");
        dump_ppm("out/probe_s11_reset_done.ppm");
    } else if (probe_step == 9) {
        sclick("Ton & Leiste", 0);
        sclick("+", 0);
        int v1 = settings.volume;
        char line[48];
        snprintf(line, sizeof(line), "volume=%d", v1);
        check(conf_has(line), "+ on quick page saves volume at once");
        sclick("Stumm: Aus", 0);
        check(settings.muted == 1 && conf_has("muted=1"), "mute switch saves muted=1");
        sclick("Oben", 0);
        check(settings.taskbar_top == 1 && conf_has("taskbar_top=1"), "Oben saves taskbar_top=1");
        sclick("Klein", 0);
        check(settings.taskbar_size == 0 && conf_has("taskbar_size=0"), "Klein saves taskbar_size=0");
        sclick("An", 0);
        check(settings.anim == 1 && conf_has("anim=1"), "An saves anim=1");
        sclick("Laut", 0);
        check(settings.volume == 100 && conf_has("volume=100") && settings.muted == 0 && conf_has("muted=0"),
              "Laut saves volume and unmutes");
        dump_ppm("out/probe_s12_quick.ppm");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}

static int start_tiles_clicked = 0;

static void run5(void) {
    if (probe_step == 0) {
        ev_init();
        if (!start_open) click_obj(start_btn);
        wait_ms(120); pump();
        check(start_open == 1, "Start menu is open for the tile clicks");
        dump_ppm("out/probe_mm1_start_menu.ppm");
        /* Click every app tile except Lock (the harness has no password file). */
        static const int apps[] = { APP_INSTALL, APP_DISKS, APP_SYSTEM, APP_SETTINGS, APP_NET, APP_FILES,
                                    APP_STORE, APP_NOTES, APP_HELP };
        for (size_t i = 0; i < sizeof(apps) / sizeof(apps[0]); i++) {
            if (!start_open) click_obj(start_btn);
            lv_obj_t *t = start_tiles[apps[i]];
            if (!t) { check(0, "start tile missing"); continue; }
            for (int k = 0; k < 8; k++) {
                lv_area_t ta, sa2;
                lv_obj_get_coords(t, &ta);
                lv_obj_get_coords(start_scroll, &sa2);
                int ty = (ta.y1 + ta.y2) / 2;
                if (ty > sa2.y1 + 12 && ty < sa2.y2 - 12) break;
                wheel_turn(-1); wait_ms(30); pump();
            }
            click_obj(t);
            if (apps[i] == APP_INSTALL || apps[i] == APP_DISKS)
                check(wm.w[WIN_INSTALL].exists && wm.active == WIN_INSTALL, "start tile opens Laufwerke/Installieren");
            else if (apps[i] == APP_SYSTEM)
                check(wm.w[WIN_SYSTEM].exists && wm.active == WIN_SYSTEM, "start tile opens System");
            else if (apps[i] == APP_SETTINGS)
                check(wm.w[WIN_SETTINGS].exists && wm.active == WIN_SETTINGS, "start tile opens Einstellungen");
            else if (apps[i] == APP_NET)
                check(wm.w[WIN_NET].exists && wm.active == WIN_NET, "start tile opens Netzwerk");
            else if (apps[i] == APP_FILES)
                check(wm.w[WIN_FILES].exists && wm.active == WIN_FILES, "start tile opens Dateien");
            else if (apps[i] == APP_STORE)
                check(wm.w[WIN_STORE].exists && wm.active == WIN_STORE, "start tile opens App-Store");
            else if (apps[i] == APP_NOTES)
                check(wm.w[WIN_NOTES].exists && wm.active == WIN_NOTES, "start tile opens Notizen");
            else if (apps[i] == APP_HELP)
                check(wm.w[WIN_HELP].exists && wm.active == WIN_HELP, "start tile opens Hilfe");
            start_tiles_clicked++;
        }
        check(start_tiles_clicked == 9, "all app tiles clicked");
    } else if (probe_step == 1) {
        /* Start search entry for a settings page (Ton -> Settings tab Sound). */
        click_obj(start_btn);
        check(start_open == 1, "Start menu reopened");
        click_obj(search_ta);
        type_text("ton");
        check(start_visible_n >= 1 && start_result_rows[0] != NULL, "start search ton finds an entry");
        click_obj(start_result_rows[0]);
        check(!start_open && wm.active == WIN_SETTINGS && settings_tab == 2,
              "start search result opens Settings on Ton tab");
        click_obj(start_btn);
        lv_area_t sa;
        lv_obj_get_coords(start_menu, &sa);
        (void)sa;
        mouse_click(W - 20, 400);
        check(start_open == 0, "click on free area closes the start menu");
        dump_ppm("out/probe_mm2_start_closed.ppm");
    } else if (probe_step == 2) {
        /* Taskbar button clicks for each open app. */
        click_obj(wins[WIN_NOTES].task_btn);
        check(wm.active == WIN_NOTES && !wm.w[WIN_NOTES].minimized, "taskbar click activates Notes");
        click_obj(wins[WIN_SYSTEM].task_btn);
        check(wm.active == WIN_SYSTEM && !wm.w[WIN_SYSTEM].minimized, "taskbar click activates System");
        click_obj(wins[WIN_FILES].task_btn);
        check(wm.active == WIN_FILES && !wm.w[WIN_FILES].minimized, "taskbar click activates Files");
        click_obj(wins[WIN_SETTINGS].task_btn);
        check(wm.active == WIN_SETTINGS && !wm.w[WIN_SETTINGS].minimized, "taskbar click activates Settings");
        dump_ppm("out/probe_mm3_taskbar.ppm");
    } else if (probe_step == 3) {
        /* Hover preview on the Notes taskbar button, click the preview. */
        lv_obj_t *tb = wins[WIN_NOTES].task_btn;
        if (!tb) check(0, "Notes taskbar button missing");
        else {
            lv_area_t a;
            lv_obj_get_coords(tb, &a);
            mouse_move((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
            wait_ms(40); pump();
        }
        check(preview_for == WIN_NOTES && win_preview && !lv_obj_has_flag(win_preview, LV_OBJ_FLAG_HIDDEN),
              "hover over taskbar button shows the preview");
        dump_ppm("out/probe_mm4_preview.ppm");
        if (win_preview) {
            lv_area_t pa;
            lv_obj_get_coords(win_preview, &pa);
            mouse_click((pa.x1 + pa.x2) / 2, (pa.y1 + pa.y2) / 2);
            check(wm.active == WIN_NOTES && lv_obj_has_flag(win_preview, LV_OBJ_FLAG_HIDDEN),
                  "preview click focuses Notes and closes the preview");
        }
        mouse_move(600, 300);
        wait_ms(40); pump();
        check(win_preview && lv_obj_has_flag(win_preview, LV_OBJ_FLAG_HIDDEN), "moving away hides the preview");
    } else if (probe_step == 4) {
        /* Taskbar context menu: every entry on the Notes button. */
        lv_obj_t *tb = wins[WIN_NOTES].task_btn;
        lv_area_t a;
        lv_obj_get_coords(tb, &a);
        int tx = (a.x1 + a.x2) / 2, ty = (a.y1 + a.y2) / 2;
        right_click(tx, ty);
        check(context_is_open && ctx_win_id == WIN_NOTES && ctx_n == 4,
              "right click on taskbar button opens 4-entry window menu");
        check(ctx_menu_at(tx, ty, 4), "taskbar context menu opens at expected place");
        dump_ppm("out/probe_mm5_taskbar_ctx.ppm");
        click_obj(find_btn(ctx_menu, "Maximieren"));
        check(!context_is_open && wm.w[WIN_NOTES].maximized == 1, "Maximieren entry maximizes Notes");
        right_click(tx, ty);
        click_obj(find_btn(ctx_menu, "Öffnen"));
        check(!context_is_open && wm.active == WIN_NOTES, "Oeffnen entry focuses Notes");
        right_click(tx, ty);
        click_obj(find_btn(ctx_menu, "Minimieren"));
        check(!context_is_open && wm.w[WIN_NOTES].minimized == 1, "Minimieren entry minimizes Notes");
        right_click(tx, ty);
        click_obj(find_btn(ctx_menu, "Schließen"));
        check(!context_is_open && !wm.w[WIN_NOTES].exists, "Schliessen entry closes Notes");
    } else if (probe_step == 5) {
        /* Free taskbar context menu entries. */
        right_click(900, TASK_Y + TASK_H / 2);
        check(context_is_open && ctx_win_id == -1 && ctx_n == 3, "right click on free taskbar opens 3 entries");
        click_obj(find_btn(ctx_menu, "Task-Manager öffnen"));
        check(!context_is_open && wm.w[WIN_TASKS].exists && wm.active == WIN_TASKS,
              "Task-Manager entry opens Tasks");
        right_click(900, TASK_Y + TASK_H / 2);
        click_obj(find_btn(ctx_menu, "Taskleisten-Einstellungen"));
        check(!context_is_open && wm.active == WIN_SETTINGS, "Taskleisten-Einstellungen entry opens Settings");
        right_click(900, TASK_Y + TASK_H / 2);
        click_obj(find_btn(ctx_menu, "Anheften von Apps"));
        check(!context_is_open, "Anheften entry closes the menu");
    } else if (probe_step == 6) {
        /* Desktop context menu near the bottom right: clamped position and entries. */
        right_click(1100, 730);
        check(context_is_open && ctx_n == 6, "right click on desktop opens 6 entries");
        check(ctx_menu_at(1100, 730, 6), "desktop context menu is clamped to the work area");
        dump_ppm("out/probe_mm6_desktop_ctx.ppm");
        mouse_click(1240, 400);
        check(!context_is_open, "click on free area closes the context menu");
        right_click(1100, 730);
        click_obj(find_btn(ctx_menu, "Einstellungen"));
        check(!context_is_open && wm.active == WIN_SETTINGS, "Einstellungen entry opens Settings");
        right_click(1100, 730);
        click_obj(find_btn(ctx_menu, "Startmenü öffnen"));
        check(!context_is_open && start_open == 1, "Startmenue entry opens the start menu");
        if (start_open) click_obj(start_btn);
        right_click(1100, 730);
        click_obj(find_btn(ctx_menu, "Hilfe und Shortcuts"));
        check(!context_is_open && wm.w[WIN_HELP].exists && wm.active == WIN_HELP,
              "Hilfe entry opens Help");
    } else if (probe_step == 7) {
        right_click(1100, 730);
        int n = ctx_n;
        check(n >= 5 && ctx_menu != NULL, "desktop context menu with active window");
        if (ctx_menu && find_btn(ctx_menu, "Aktives Fenster schließen"))
            click_obj(find_btn(ctx_menu, "Aktives Fenster schließen"));
        check(!context_is_open && !wm.w[WIN_HELP].exists, "Aktives Fenster schliessen closes Help");
        right_click(1100, 730);
        if (ctx_menu && find_btn(ctx_menu, "Alle Fenster minimieren"))
            click_obj(find_btn(ctx_menu, "Alle Fenster minimieren"));
        int any_vis = 0;
        for (int id = 0; id < WIN_COUNT; id++)
            if (wm.w[id].exists && !wm.w[id].minimized) any_vis = 1;
        check(!context_is_open && any_vis == 0, "Alle Fenster minimieren minimizes all windows");
        dump_ppm("out/probe_mm7_all_minimized.ppm");
    } else if (probe_step == 8) {
        /* Window context menus of Settings and Network (0.1.0-beta.8):
         * restore Settings from the taskbar, then right-click its content. */
        lv_obj_t *sb = wins[WIN_SETTINGS].task_btn;
        if (sb) click_obj(sb);
        check(wm.w[WIN_SETTINGS].exists && !wm.w[WIN_SETTINGS].minimized && wm.active == WIN_SETTINGS,
              "taskbar click restores minimized Settings");
        right_click(300, 300);
        check(context_is_open && ctx_win_id == WIN_SETTINGS && ctx_n == 3,
              "right click on Settings opens 3 entries");
        click_obj(find_btn(ctx_menu, "Übernehmen"));
        check(!context_is_open && wm.w[WIN_SETTINGS].exists, "Uebernehmen entry closes the Settings menu");
        right_click(300, 300);
        click_obj(find_btn(ctx_menu, "Vorschau verwerfen"));
        check(!context_is_open && wm.w[WIN_SETTINGS].exists, "Vorschau verwerfen entry closes the Settings menu");
        right_click(300, 300);
        click_obj(find_btn(ctx_menu, "Schließen"));
        check(!context_is_open && !wm.w[WIN_SETTINGS].exists, "Schliessen entry closes Settings");
        if (!start_open) click_obj(start_btn);
        click_obj(search_ta);
        type_text("netzwerk");
        pump();
        check(start_open && start_result_rows[0] != NULL, "start search finds Network");
        if (start_result_rows[0]) click_obj(start_result_rows[0]);
        check(wm.w[WIN_NET].exists && wm.active == WIN_NET, "start search result opens Network");
        right_click(300, 300);
        check(context_is_open && ctx_win_id == WIN_NET && ctx_n == 2,
              "right click on Network opens 2 entries");
        click_obj(find_btn(ctx_menu, "Aktualisieren"));
        check(!context_is_open && wm.w[WIN_NET].exists, "Aktualisieren entry closes the Network menu");
        right_click(300, 300);
        click_obj(find_btn(ctx_menu, "Schließen"));
        check(!context_is_open && !wm.w[WIN_NET].exists, "Schliessen entry closes Network");
        dump_ppm("out/probe_mm8_network_ctx.ppm");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}

static lv_obj_t *find_label_contains(lv_obj_t *root, const char *needle) {
    if (!root) return NULL;
    if (lv_obj_check_type(root, &lv_label_class)) {
        const char *t = lv_label_get_text(root);
        if (t && strstr(t, needle)) return root;
    }
    uint32_t n = lv_obj_get_child_cnt(root);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *r = find_label_contains(lv_obj_get_child(root, i), needle);
        if (r) return r;
    }
    return NULL;
}

static int upd_wait_idle(int max_ms) {
    for (int i = 0; i < max_ms / 20; i++) {
        pump();
        if (upd_job == 0) return 1;
        usleep(20000);
    }
    pump();
    return upd_job == 0;
}

static void run6(void) {
    lv_obj_t *uc = wins[WIN_UPDATE].content;
    if (probe_step == 0) {
        /* Automatic start check: scheduled shortly after start, no window. */
        for (int i = 0; i < 300 && upd_last_check == 0; i++) {
            pump();
            usleep(20000);
        }
        pump();
        check(upd_last_check > 0 && upd_status == 1 && upd_has_newer == 1 &&
              !strcmp(upd_latest.tag, "v0.2.0-beta.1"),
              "automatic check finds newer beta release");
        check(!wm.w[WIN_UPDATE].exists, "automatic check does not open the Updates window");
        check(toast_obj != NULL && notify.count >= 1, "update notice is a toast and a notification entry");
        check(file_has("/tmp/pf/update/state", "tag=v0.2.0-beta.1") &&
              file_has("/tmp/pf/update/state", "last_check="),
              "check result is written to the update state file");
        check(!strcmp(notify.n[0].app, "Updates"), "notification centre entry is from Updates");
        dump_ppm("out/probe_u1_notify.ppm");
    } else if (probe_step == 1) {
        if (!start_open) click_obj(start_btn);
        click_obj(search_ta);
        type_text("updates");
        pump();
        check(start_open && start_result_rows[0] != NULL, "start search finds Updates");
        if (start_result_rows[0]) click_obj(start_result_rows[0]);
        check(wm.w[WIN_UPDATE].exists && wm.active == WIN_UPDATE, "start search result opens Updates");
        uc = wins[WIN_UPDATE].content;
        check(find_btn(uc, "Check now") != NULL && find_btn(uc, "Download and install") != NULL,
              "Updates window has Check now and Download and install");
        check(find_btn(uc, "Stable") != NULL && find_btn(uc, "Beta") != NULL, "Updates window has channel buttons");
        check(find_label_contains(uc, "ValeOS 0.1.0-beta.14") != NULL, "Updates window shows current version");
        check(find_label_contains(uc, "v0.2.0-beta.1") != NULL, "Updates window shows found version");
        check(find_label_contains(uc, "Notes beta") != NULL, "Updates window shows release notes");
        dump_ppm("out/probe_u2_window.ppm");
    } else if (probe_step == 2) {
        click_obj(find_btn(uc, "Stable"));
        check(settings.update_channel == 0 && conf_has("update_channel=0"), "Stable channel click is saved");
        click_obj(find_btn(uc, "Check now"));
        check(upd_job == 1 || upd_last_check > 0, "Check now starts a manual check");
        upd_wait_idle(5000);
        check(upd_status == 1 && upd_has_newer && !strcmp(upd_latest.tag, "v0.1.1"),
              "Stable channel picks the newer stable release");
        check(!strcmp(upd_latest.asset_name, "valeos-0.1.1.iso"), "stable release asset is selected");
        uc = wins[WIN_UPDATE].content;
        check(find_label_contains(uc, "v0.1.1") != NULL, "window updates to the stable result");
        dump_ppm("out/probe_u3_stable.ppm");
    } else if (probe_step == 3) {
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Beta"));
        check(settings.update_channel == 1 && conf_has("update_channel=1"), "Beta channel click is saved");
        click_obj(find_btn(uc, "Check now"));
        upd_wait_idle(5000);
        check(upd_status == 1 && upd_has_newer && !strcmp(upd_latest.tag, "v0.2.0-beta.1"),
              "Beta channel includes pre-releases");
        check(file_has("/tmp/pf/update/state", "published=2026-12-30T10:00:00Z") &&
              file_has("/tmp/pf/update/state", "notes=Notes beta"),
              "version date and notes survive in the state file");
    } else if (probe_step == 4) {
        /* Failed check stays retryable: last successful check is not replaced. */
        const char *orig = getenv("VALEOS_UPDATE_FEED");
        char saved[300];
        snprintf(saved, sizeof(saved), "%s", orig ? orig : "");
        long long before = upd_last_check;
        setenv("VALEOS_UPDATE_FEED", "file:///tmp/pf/update/missing.json", 1);
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Check now"));
        upd_wait_idle(4000);
        check(upd_status == 2 && upd_error[0] && upd_last_check == before,
              "failed check reports an error and keeps the retry window");
        uc = wins[WIN_UPDATE].content;
        check(find_label_contains(uc, "fehlgeschlagen") != NULL, "window shows the check error");
        dump_ppm("out/probe_u4_error.ppm");
        setenv("VALEOS_UPDATE_FEED", saved, 1);
    } else if (probe_step == 5) {
        /* Privacy switch: automatic check off -> no request, Check now works. */
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Auto: An"));
        check(settings.update_check == 0 && conf_has("update_check=0"), "auto check switch is saved off");
        upd_last_check = 0;
        upd_has_newer = 0;
        memset(&upd_latest, 0, sizeof(upd_latest));
        upd_state_write();
        update_auto_reset();
        for (int i = 0; i < 90; i++) { pump(); usleep(20000); }
        check(upd_last_check == 0 && upd_job == 0, "with auto off no automatic request is made");
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Check now"));
        upd_wait_idle(5000);
        check(upd_has_newer && !strcmp(upd_latest.tag, "v0.2.0-beta.1"),
              "Check now still works with auto check off");
    } else if (probe_step == 6) {
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Download and install"));
        check(upd_confirm == 1, "Download and install opens the confirmation");
        check(find_label_contains(uc, "v0.2.0-beta.1") != NULL &&
              find_label_contains(uc, "installieren?") != NULL,
              "confirmation names version and size");
        check(upd_job == 0, "confirmation does not start a download");
        dump_ppm("out/probe_u5_confirm.ppm");
        click_obj(find_btn(uc, "Abbrechen"));
        check(upd_confirm == 0 && upd_job == 0 && !upd_staged_tag[0],
              "Abbrechen cancels the confirmation");
    } else if (probe_step == 7) {
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Download and install"));
        click_obj(find_btn(uc, "Installieren"));
        check(upd_job == 2 || upd_job == 3, "Installieren starts the download");
        for (int i = 0; i < 100 && upd_job != 3; i++) { pump(); usleep(20000); }
        for (int i = 0; i < 100 && upd_progress == 0; i++) { pump(); usleep(20000); }
        pump();
        check(upd_job == 3 && upd_progress > 0, "download reports progress");
        dump_ppm("out/probe_u6_progress.ppm");
        uc = wins[WIN_UPDATE].content;
        lv_obj_t *cb = find_btn(uc, "Abbrechen");
        if (cb) click_obj(cb);
        usleep(60000); pump();
        check(upd_job == 0 && upd_status == 2 && strstr(upd_error, "abgebrochen") != NULL,
              "Abbrechen stops the running download");
        check(!file_exists("/tmp/pf/update/data/v0.2.0-beta.1/valeos-0.2.0-beta.1-update.tar.gz"),
              "cancel leaves no staged file behind");
        check(!upd_staged_tag[0], "cancel does not stage anything");
        dump_ppm("out/probe_u7_cancel.ppm");
    } else if (probe_step == 8) {
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Check now"));
        upd_wait_idle(5000);
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Download and install"));
        click_obj(find_btn(uc, "Installieren"));
        upd_wait_idle(15000);
        usleep(60000); pump();
        check(upd_job == 0 && !strcmp(upd_staged_tag, "v0.2.0-beta.1"),
              "download finishes and stages the release");
        check(upd_verified == 1 && upd_expected_sha[0] && !strcmp(upd_staged_sha, upd_expected_sha),
              "SHA-256 from the release asset is checked");
        check(file_exists(upd_staged_path), "staged update file exists");
        char hx[65] = "";
        check(ui_sha256_file(upd_staged_path, hx) == 0 && !strcmp(hx, upd_staged_sha),
              "staged file hash matches the verified hash");
        check(file_has("/tmp/pf/update/data/stage.conf", "version=v0.2.0-beta.1") &&
              file_has("/tmp/pf/update/data/stage.conf", "running=0.1.0-beta.14") &&
              file_has("/tmp/pf/update/data/stage.conf", "verified=1"),
              "stage.conf records version, running fallback and verification");
        uc = wins[WIN_UPDATE].content;
        check(find_btn(uc, "Jetzt neu starten") != NULL, "staged update offers a restart");
        dump_ppm("out/probe_u8_staged.ppm");
    } else if (probe_step == 9) {
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Jetzt neu starten"));
        check(upd_restart_confirm == 1, "restart asks for confirmation");
        dump_ppm("out/probe_u9_restart.ppm");
        click_obj(find_btn(uc, "Neu starten"));
        check(upd_reboot_requested == 1 && !upd_restart_confirm,
              "restart confirmation records the request (no real reboot in the harness)");
    } else if (probe_step == 10) {
        /* Checksum mismatch: download is discarded, staged update untouched. */
        const char *orig = getenv("VALEOS_UPDATE_FEED");
        char saved[300];
        snprintf(saved, sizeof(saved), "%s", orig ? orig : "");
        char badurl[340];
        snprintf(badurl, sizeof(badurl), "%s", saved);
        char *rf = strstr(badurl, "/releases.json");
        if (rf) snprintf(rf, sizeof(badurl) - (size_t)(rf - badurl), "/bad.json");
        setenv("VALEOS_UPDATE_FEED", badurl, 1);
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Check now"));
        upd_wait_idle(5000);
        check(upd_has_newer && !strcmp(upd_latest.tag, "v0.2.0-beta.2"),
              "bad-checksum feed offers a newer release");
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Download and install"));
        click_obj(find_btn(uc, "Installieren"));
        upd_wait_idle(12000);
        usleep(60000); pump();
        check(upd_job == 0 && upd_status == 2 && strstr(upd_error, "Pruefsumme") != NULL,
              "checksum mismatch is rejected");
        check(!strcmp(upd_staged_tag, "v0.2.0-beta.1") &&
              !file_exists("/tmp/pf/update/data/v0.2.0-beta.2/valeos-0.2.0-beta.2-update.tar.gz"),
              "rejected download is removed and old staged release stays");
        uc = wins[WIN_UPDATE].content;
        check(find_label_contains(uc, "Pruefsumme") != NULL, "window shows the checksum error");
        dump_ppm("out/probe_u10_checksum_fail.ppm");
        setenv("VALEOS_UPDATE_FEED", saved, 1);
    } else if (probe_step == 11) {
        /* Updates reachable from Settings. */
        open_app(APP_SETTINGS);
        pump();
        wait_ms(40);
        pump();
        lv_obj_t *sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(find_btn(sc, "Updates") != NULL, "Settings has an Updates button");
        click_obj(find_btn(sc, "Updates"));
        check(wm.w[WIN_UPDATE].exists && wm.active == WIN_UPDATE, "Settings Updates button opens Updates");
    } else if (probe_step == 12) {
        /* Installer privacy page: all four switches, saved in settings.conf. */
        if (!wm.w[WIN_INSTALL].exists) create_window(WIN_INSTALL);
        install_page = IPAGE_PRIVACY;
        focus_window(WIN_INSTALL);
        render_window(WIN_INSTALL);
        pump();
        lv_obj_t *ic = wins[WIN_INSTALL].content;
        lv_obj_update_layout(ic);
        check(find_btn(ic, "Update-Pruefung: Aus") != NULL &&
              find_btn(ic, "Telemetrie/Absturz: Aus") != NULL &&
              find_btn(ic, "Netzwerk-/Zeitdienste: An") != NULL &&
              find_btn(ic, "App-Store: Aus") != NULL,
              "privacy page lists all four contacts with current switches");
        dump_ppm("out/probe_u11_privacy.ppm");
        click_obj(find_btn(ic, "Update-Pruefung: Aus"));
        pump(); lv_obj_update_layout(ic);
        check(settings.update_check == 1 && conf_has("update_check=1"), "privacy page turns update check on");
        click_obj(find_btn(ic, "Telemetrie/Absturz: Aus"));
        pump(); lv_obj_update_layout(ic);
        check(settings.telemetry == 1 && conf_has("telemetry=1"), "privacy page turns telemetry on");
        click_obj(find_btn(ic, "Netzwerk-/Zeitdienste: An"));
        pump(); lv_obj_update_layout(ic);
        check(settings.net_services == 0 && conf_has("net_services=0"), "privacy page turns network/time services off");
        click_obj(find_btn(ic, "App-Store: Aus"));
        pump(); lv_obj_update_layout(ic);
        check(settings.store_online == 1 && conf_has("store_online=1"), "privacy page turns App-Store on");
        dump_ppm("out/probe_u12_privacy_changed.ppm");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}


static char b7_dir[300], b7_grub[340], b7_asset1[360], b7_asset2[360], b7_bad[360];
static char b7_sha1[65], b7_sha2[65];

static void run7_setup(void) {
    if (b7_sha1[0]) return;
    system("rm -rf /tmp/pf/boot && mkdir -p /tmp/pf/boot/data");
    snprintf(b7_dir, sizeof(b7_dir), "%s", getenv("VALEOS_BOOT_DIR") ? getenv("VALEOS_BOOT_DIR") : "/tmp/pf/boot/boot");
    snprintf(b7_grub, sizeof(b7_grub), "%s", getenv("VALEOS_BOOT_GRUB") ? getenv("VALEOS_BOOT_GRUB") : "/tmp/pf/boot/grub-valeos.cfg");
    snprintf(b7_asset1, sizeof(b7_asset1), "/tmp/pf/boot/valeos-0.2.0-beta.1-rootfs.squashfs");
    snprintf(b7_asset2, sizeof(b7_asset2), "/tmp/pf/boot/valeos-0.2.0-beta.2-rootfs.squashfs");
    snprintf(b7_bad, sizeof(b7_bad), "/tmp/pf/boot/valeos-0.2.0-beta.3.iso");
    FILE *f = fopen(b7_asset1, "wb"); if (f) { fputs("dummy rootfs beta 1", f); fclose(f); }
    f = fopen(b7_asset2, "wb"); if (f) { fputs("dummy rootfs beta 2", f); fclose(f); }
    f = fopen(b7_bad, "wb"); if (f) { fputs("dummy iso image", f); fclose(f); }
    ui_sha256_file(b7_asset1, b7_sha1);
    ui_sha256_file(b7_asset2, b7_sha2);
}

static int boot_file_has(const char *path, const char *needle) {
    char buf[8192] = "";
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    buf[n] = 0;
    fclose(f);
    return strstr(buf, needle) != NULL;
}

static void run7(void) {
    run7_setup();
    UiBootState st;
    char err[160] = "", sel[80] = "";
    char slot1[400], slot2[400], marker[400];
    snprintf(slot1, sizeof(slot1), "%s/slots/v0.2.0-beta.1/rootfs.squashfs", b7_dir);
    snprintf(slot2, sizeof(slot2), "%s/slots/v0.2.0-beta.2/rootfs.squashfs", b7_dir);
    snprintf(marker, sizeof(marker), "%s/boot.ok", b7_dir);
    if (probe_step == 0) {
        check(ui_boot_load(b7_dir, &st) != 0 && !st.pending[0], "fresh boot directory has no pending slot");
        char badsha[65];
        memset(badsha, '0', 64); badsha[64] = 0;
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.1", b7_asset1, badsha,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == -1,
              "activation with a wrong checksum is rejected");
        check(strstr(err, "Pruefsumme") != NULL && !file_exists(b7_grub) &&
              ui_boot_load(b7_dir, &st) != 0 && !st.pending[0],
              "rejected activation leaves boot state and GRUB untouched");
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.1", b7_bad, b7_sha1,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == -1,
              "an ISO release is not accepted as a bootable rootfs slot");
    } else if (probe_step == 1) {
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.1", b7_asset1, b7_sha1,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == 0,
              "verified update is activated as pending boot target");
        check(ui_boot_load(b7_dir, &st) == 0 && !strcmp(st.pending, "v0.2.0-beta.1") &&
              !strcmp(st.active, "0.1.0-beta.14") && !strcmp(st.previous, "0.1.0-beta.14"),
              "old running version stays active and fallback");
        check(file_exists(slot1), "slot rootfs is copied into the boot directory");
        check(boot_file_has(b7_grub, "ValeOS v0.2.0-beta.1 (Update)") &&
              boot_file_has(b7_grub, "ValeOS 0.1.0-beta.14 (Rueckfall)") &&
              boot_file_has(b7_grub, "valeos.slot=v0.2.0-beta.1") &&
              boot_file_has(b7_grub, "valeos.fallback=1"),
              "GRUB fragment has the new entry and the old fallback entry");
        /* UI view of the pending boot target and manual fallback button. */
        upd_has_newer = 1; upd_status = 1; upd_last_check = (long long)time(NULL);
        memset(&upd_latest, 0, sizeof(upd_latest));
        snprintf(upd_latest.tag, sizeof(upd_latest.tag), "v0.2.0-beta.1");
        snprintf(upd_latest.published, sizeof(upd_latest.published), "2026-12-30T10:00:00Z");
        upd_latest.has_asset = 1; upd_latest.asset_size = 24;
        snprintf(upd_staged_tag, sizeof(upd_staged_tag), "v0.2.0-beta.1");
        snprintf(upd_staged_path, sizeof(upd_staged_path), "%s", b7_asset1);
        snprintf(upd_staged_sha, sizeof(upd_staged_sha), "%s", b7_sha1);
        upd_boot_ready = 1; upd_boot_err[0] = 0;
        upd_boot_refresh();
        update_open();
        pump(); wait_ms(60); pump();
        lv_obj_t *uc = wins[WIN_UPDATE].content;
        check(find_btn(uc, "Jetzt neu starten") != NULL, "pending update offers restart");
        check(find_label_contains(uc, "Boot-Ziel: v0.2.0-beta.1") != NULL,
              "update window shows the active boot target");
        check(find_btn(uc, "Rueckfall: 0.1.0-beta.14 starten") != NULL,
              "update window shows a manual fallback button");
        dump_ppm("out/probe_b1_pending.ppm");
    } else if (probe_step == 2) {
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.1", b7_asset1, b7_sha1,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == 2,
              "activating the same pending version twice is rejected as already pending");
        check(ui_boot_load(b7_dir, &st) == 0 && st.tries == 0 &&
              !strcmp(st.pending, "v0.2.0-beta.1"), "double activation leaves state unchanged");
        check(ui_boot_begin(b7_dir, b7_grub, "0.1.0-beta.14", 0, &st, sel, sizeof(sel)) == UI_BOOT_TRYING,
              "first boot tries the new slot");
        check(!strcmp(sel, "v0.2.0-beta.1") && st.tries == 1 && !file_exists(marker),
              "new slot is selected and no start marker exists yet");
    } else if (probe_step == 3) {
        check(ui_boot_begin(b7_dir, b7_grub, "0.1.0-beta.14", 0, &st, sel, sizeof(sel)) == UI_BOOT_ROLLED_BACK,
              "a failed start without marker falls back on the next boot");
        check(!sel[0] && !strcmp(st.active, "0.1.0-beta.14") && !st.pending[0] &&
              !strcmp(st.rolled_back, "v0.2.0-beta.1") && st.tries == 0,
              "automatic fallback keeps the old version active and clears pending");
        check(boot_file_has(b7_grub, "ValeOS 0.1.0-beta.14 (Aktiv)"),
              "GRUB fragment is rewritten for the old version after fallback");
        upd_staged_tag[0] = 0; upd_boot_ready = 0;
        upd_boot_refresh();
        render_window(WIN_UPDATE);
        pump();
        dump_ppm("out/probe_b2_auto_fallback.ppm");
    } else if (probe_step == 4) {
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.1", b7_asset1, b7_sha1,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == 0,
              "update can be activated again after an automatic fallback");
        check(ui_boot_begin(b7_dir, b7_grub, "0.1.0-beta.14", 0, &st, sel, sizeof(sel)) == UI_BOOT_TRYING &&
              !strcmp(sel, "v0.2.0-beta.1"), "second attempt starts the new slot");
        check(ui_boot_mark_ok(b7_dir, "0.1.0-beta.14") == 0,
              "marker is only written for the running pending version");
        check(ui_boot_mark_ok(b7_dir, "v0.2.0-beta.1") == 1 && file_exists(marker),
              "successful start writes the start marker");
        check(ui_boot_begin(b7_dir, b7_grub, "v0.2.0-beta.1", 0, &st, sel, sizeof(sel)) == UI_BOOT_COMMITTED,
              "next boot commits the marked slot");
        check(!strcmp(sel, "v0.2.0-beta.1") && !strcmp(st.active, "v0.2.0-beta.1") &&
              !strcmp(st.previous, "0.1.0-beta.14") && !st.pending[0] && !file_exists(marker),
              "committed slot becomes active and old version becomes fallback");
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.1", b7_asset1, b7_sha1,
                               "v0.2.0-beta.1", "test-root-uuid", err, sizeof(err)) == 1,
              "activating the already active version is a no-op");
        upd_boot_refresh();
        render_window(WIN_UPDATE);
        pump(); wait_ms(50); pump();
        lv_obj_t *uc = wins[WIN_UPDATE].content;
        check(find_btn(uc, "Rueckfall auf 0.1.0-beta.14") != NULL,
              "update window offers manual fallback to the previous version");
        dump_ppm("out/probe_b3_committed.ppm");
    } else if (probe_step == 5) {
        lv_obj_t *uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Rueckfall auf 0.1.0-beta.14"));
        pump(); wait_ms(50); pump();
        check(ui_boot_load(b7_dir, &st) == 0 && !strcmp(st.active, "0.1.0-beta.14") &&
              !strcmp(st.previous, "v0.2.0-beta.1") && !st.pending[0],
              "manual fallback swaps back to the previous version");
        check(!upd_staged_tag[0], "manual fallback clears the staged restart offer");
        dump_ppm("out/probe_b4_manual_fallback.ppm");
    } else if (probe_step == 6) {
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.2", b7_asset2, b7_sha2,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == 0,
              "second version can be activated");
        check(unlink(slot2) == 0, "test removes slot payload to simulate corruption");
        check(ui_boot_begin(b7_dir, b7_grub, "0.1.0-beta.14", 0, &st, sel, sizeof(sel)) == UI_BOOT_ROLLED_BACK,
              "missing slot payload falls back before trying");
        check(!st.pending[0] && !strcmp(st.active, "0.1.0-beta.14") &&
              !strcmp(st.rolled_back, "v0.2.0-beta.2"),
              "corrupt slot is discarded and the old version stays active");
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.2", b7_asset2, b7_sha2,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == 0,
              "second version can be staged again");
        check(ui_boot_begin(b7_dir, b7_grub, "0.1.0-beta.14", 1, &st, sel, sizeof(sel)) == UI_BOOT_ROLLED_BACK &&
              !st.pending[0] && !strcmp(st.active, "0.1.0-beta.14"),
              "GRUB fallback request cancels a pending update");
        check(boot_file_has(b7_grub, "valeos.fallback=1") &&
              boot_file_has(b7_grub, "valeos.root=test-root-uuid"),
              "GRUB fragment keeps the fallback flag and root UUID");
        finish();
        return;
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}

/* Live GitHub check: run manually only (not part of test_mouse_host.sh). */
static void run8(void) {
    lv_obj_t *uc;
    if (probe_step == 0) {
        settings.update_channel = 0;
        upd_last_check = 0; upd_status = 0; upd_has_newer = 0;
        upd_confirm = 0; upd_restart_confirm = 0; upd_job = 0;
        if (!wm.w[WIN_UPDATE].exists) create_window(WIN_UPDATE);
        focus_window(WIN_UPDATE);
        render_window(WIN_UPDATE);
        pump();
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Check now"));
        for (int i = 0; i < 400 && upd_job == 0; i++) { pump(); usleep(20000); }
        upd_wait_idle(10000);
        pump();
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(upd_status == 1 && upd_has_newer && !strcmp(upd_latest.tag, "v0.4.3") &&
              upd_latest.prerelease == 0 && upd_latest.has_asset &&
              strstr(upd_latest.asset_name, ".iso") != NULL,
              "live stable channel finds v0.4.3 as newest stable release");
        fprintf(stderr, "probe: live stable tag=%s published=%s asset=%s size=%lld error=%s\n",
                upd_latest.tag, upd_latest.published, upd_latest.asset_name, upd_latest.asset_size, upd_error);
        dump_ppm("out/probe_gh_stable.ppm");
        click_obj(find_btn(uc, "Beta"));
        pump();
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Check now"));
        for (int i = 0; i < 400 && upd_job == 0; i++) { pump(); usleep(20000); }
        upd_wait_idle(10000);
        pump();
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(upd_status == 1 && upd_has_newer && !strcmp(upd_latest.tag, "v0.4.3"),
              "live beta channel also chooses v0.4.3 (higher semver than beta.13 and installed beta.14)");
        fprintf(stderr, "probe: live beta tag=%s published=%s asset=%s size=%lld error=%s\n",
                upd_latest.tag, upd_latest.published, upd_latest.asset_name, upd_latest.asset_size, upd_error);
        dump_ppm("out/probe_gh_beta.ppm");
        finish();
        return;
    }
    finish();
}


/* ---------- mode 9: update packages against the local test feed ---------- */
static int file_equals_text(const char *p, const char *want) {
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    char buf[1024];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = 0;
    return !strcmp(buf, want);
}

static int btn_has_text_rec(lv_obj_t *o, const char *needle) {
    if (!o) return 0;
    if (lv_obj_check_type(o, &lv_label_class)) {
        const char *t = lv_label_get_text(o);
        return t && strstr(t, needle) != NULL;
    }
    uint32_t n = lv_obj_get_child_cnt(o);
    for (uint32_t i = 0; i < n; i++)
        if (btn_has_text_rec(lv_obj_get_child(o, i), needle)) return 1;
    return 0;
}

static lv_obj_t *find_btn_contains(lv_obj_t *root, const char *needle) {
    if (!root) return NULL;
    if (lv_obj_check_type(root, &lv_btn_class) && btn_has_text_rec(root, needle)) return root;
    uint32_t n = lv_obj_get_child_cnt(root);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *r = find_btn_contains(lv_obj_get_child(root, i), needle);
        if (r) return r;
    }
    return NULL;
}

static int ui_click_contains(lv_obj_t *uc, const char *needle) {
    lv_obj_t *b = find_btn_contains(uc, needle);
    if (!b) { check(0, needle); return 0; }
    lv_obj_scroll_to_view(b, LV_ANIM_OFF);
    lv_obj_update_layout(uc);
    pump();
    click_obj(b);
    return 1;
}

static int count_state_token(const char *path, const char *tok) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[1024];
    int n = 0;
    while (fgets(line, sizeof(line), f)) if (strstr(line, tok)) n++;
    fclose(f);
    return n;
}

static void run9(void) {
    lv_obj_t *uc = wins[WIN_UPDATE].content;
    const char *statef = "/tmp/pf/pkg/update/state";
    const char *pkgstate = "/tmp/pf/pkg/update/data/packages.conf";
    const char *root = "/tmp/pf/pkg/root";
    const char *bootdir = "/tmp/pf/pkg/update/boot";
    const char *grub = "/tmp/pf/pkg/update/grub-valeos.cfg";
    const char *updates = "/tmp/pf/pkg/update/data";
    char path[512];
    if (probe_step == 0) {
        for (int i = 0; i < 400 && upd_last_check == 0; i++) {
            pump();
            usleep(20000);
        }
        pump();
        check(upd_last_check > 0 && upd_status == 1 && upd_has_newer &&
              !strcmp(upd_latest.tag, "v0.2.0-beta.1"),
              "package feed check finds v0.2.0-beta.1");
        check(upd_latest.npkgs == 5, "feed carries five update packages");
        static const char *want[5] = {"security", "performance", "qol", "driver", "system"};
        int types_ok = 1, sel_ok = 1, meta_ok = 1;
        for (int i = 0; i < 5 && i < upd_latest.npkgs; i++) {
            if (strcmp(upd_latest.pkgs[i].type, want[i]) != 0) types_ok = 0;
            if (ui_pkg_type_restart(want[i]) ? upd_pkg_sel[i] != 0 : upd_pkg_sel[i] != 1) sel_ok = 0;
            if (upd_latest.pkgs[i].size <= 0 || !upd_latest.pkgs[i].has_sha ||
                !upd_latest.pkgs[i].sha_url[0]) meta_ok = 0;
        }
        check(types_ok, "packages list security, performance, qol, driver, system");
        check(sel_ok, "live packages are preselected, system package is not");
        check(meta_ok, "each package carries size and SHA-256 asset");
        check(file_has(statef, "npkgs=5") && file_has(statef, "pkg0_type=security"),
              "package list is persisted in update state");
    } else if (probe_step == 1) {
        update_open();
        pump();
        wait_ms(60);
        pump();
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(wm.w[WIN_UPDATE].exists && wm.active == WIN_UPDATE, "Updates window opens for packages");
        check(find_label_contains(uc, "Update-Pakete") != NULL &&
              find_label_contains(uc, "Klick auf eine Zeile") != NULL,
              "window has a clear package list with click hint");
        check(find_btn_contains(uc, "[x] security v0.2.0-beta.1") != NULL &&
              find_btn_contains(uc, "[x] performance v0.2.0-beta.1") != NULL &&
              find_btn_contains(uc, "[x] qol v0.2.0-beta.1") != NULL &&
              find_btn_contains(uc, "[x] driver v0.2.0-beta.1") != NULL &&
              find_btn_contains(uc, "[ ] system v0.2.0-beta.1") != NULL,
              "window lists all five packages with version; system is not preselected");
        check(find_btn_contains(uc, "qol v0.2.0-beta.1") != NULL &&
              find_label_contains(uc, "kein Neustart") != NULL,
              "live packages show no-restart hint");
        check(find_btn_contains(uc, "Neustart noetig") != NULL,
              "system package shows restart hint");
        check(find_label_contains(uc, "automatisch") != NULL &&
              find_label_contains(uc, "gesicherten Dateien") != NULL,
              "window explains automatic fallback and file restore after failed start");
        check(find_btn(uc, "Pakete installieren") != NULL, "package install button is present");
        check(find_btn(uc, "Stable") != NULL && find_btn(uc, "Beta") != NULL,
              "channel buttons stay available");
        dump_ppm("out/probe_p1_list.ppm");
    } else if (probe_step == 2) {
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "[x] security");
        check(upd_pkg_sel[0] == 0, "clicking a package row deselects it");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "[ ] security");
        check(upd_pkg_sel[0] == 1, "clicking again selects the package");
        /* Keep only security and qol selected; system stays deselected. */
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] performance");
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] driver");
        check(upd_pkg_sel[0] == 1 && upd_pkg_sel[1] == 0 && upd_pkg_sel[2] == 1 &&
              upd_pkg_sel[3] == 0 && upd_pkg_sel[4] == 0,
              "individual selection keeps only security and qol, system remains off");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Pakete installieren");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(upd_confirm == 1 && upd_job == 0, "install opens confirmation without downloading");
        check(find_label_contains(uc, "2 Pakete") != NULL &&
              find_label_contains(uc, "ohne Neustart") != NULL,
              "confirmation shows package count and no-restart hint");
        dump_ppm("out/probe_p2_confirm.ppm");
    } else if (probe_step == 3) {
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Installieren");
        upd_wait_idle(12000);
        usleep(100000);
        pump();
        check(upd_job == 0 && upd_status == 1 && upd_error[0] == 0,
              "security and qol install without error");
        check(file_has(pkgstate, "security 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "qol 0.2.0-beta.1 active 0 "),
              "state records security and qol as active");
        check(count_state_token(pkgstate, " pending ") == 0 &&
              !file_has(pkgstate, "performance"),
              "live-only install has no pending package and leaves others untouched");
        snprintf(path, sizeof(path), "%s/usr/lib/valeos/security-policy.conf", root);
        check(file_has(path, "ValeOS security baseline"), "security policy file is installed");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/qol/tips.txt", root);
        check(file_has(path, "ValeOS quality-of-life tips"), "qol tips file is installed");
        check(file_has("/tmp/pf/pkg/update/data/rollback/qol-0.2.0-beta.1/usr/share/valeos/qol/tips.txt",
                       "old tips from iso") &&
              file_has("/tmp/pf/pkg/update/data/rollback/security-0.2.0-beta.1/usr/lib/valeos/security-policy.conf",
                       "old policy"),
              "old versions are kept as backup");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/performance/profile.conf", root);
        check(file_equals_text(path, "old profile"), "performance file stays untouched");
        snprintf(path, sizeof(path), "%s/usr/lib/valeos/drivers/userspace.conf", root);
        check(!file_exists(path), "driver file is not installed when deselected");
        check(file_has("/tmp/pf/pkg/update/data/reload", "security 0.2.0-beta.1") &&
              file_has("/tmp/pf/pkg/update/data/reload", "qol 0.2.0-beta.1"),
              "live packages request a UI reload");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(find_label_contains(uc, "security 0.2.0-beta.1: aktiv") != NULL &&
              find_label_contains(uc, "qol 0.2.0-beta.1: aktiv") != NULL,
              "window shows active package status");
        dump_ppm("out/probe_p3_live.ppm");
    } else if (probe_step == 4) {
        /* Select only the system package. */
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] security");
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] qol");
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[ ] system");
        check(upd_pkg_sel[0] == 0 && upd_pkg_sel[2] == 0 && upd_pkg_sel[4] == 1,
              "only system package selected");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Pakete installieren");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(upd_confirm == 1 && find_label_contains(uc, "1 Paket") != NULL &&
              find_label_contains(uc, "Neustart noetig") != NULL &&
              find_label_contains(uc, "automatisch zurueck") != NULL,
              "system confirmation warns of restart and automatic fallback");
        dump_ppm("out/probe_p4_confirm_restart.ppm");
    } else if (probe_step == 5) {
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Installieren");
        upd_wait_idle(15000);
        usleep(100000);
        pump();
        check(upd_job == 0 && upd_status == 1, "system package install finishes");
        check(file_has(pkgstate, "system 0.2.0-beta.1 pending 1 "),
              "system package state is pending (restart needed)");
        snprintf(path, sizeof(path), "%s/boot/vmlinuz-lts", root);
        check(file_equals_text(path, "old-kernel"), "system package writes the new kernel");
        snprintf(path, sizeof(path), "%s/usr/bin/valeos-shell", root);
        check(file_equals_text(path, "old-valeos-shell"), "system package writes system binaries");
        check(file_equals_text("/tmp/pf/pkg/update/data/rollback/system-0.2.0-beta.1/boot/vmlinuz-lts",
                               "harness-old-kernel"),
              "previous kernel is kept as fallback");
        /* Pending boot slot, slot kernel/initramfs and GRUB Update/Rueckfall. */
        check(boot_file_has("/tmp/pf/pkg/update/boot/boot.conf", "pending=v0.2.0-beta.1") &&
              boot_file_has("/tmp/pf/pkg/update/boot/boot.conf", "active=0.1.0-beta.14") &&
              !file_exists("/tmp/pf/pkg/update/boot/boot.ok"),
              "install creates a pending boot slot without a start marker");
        check(file_equals_text("/tmp/pf/pkg/update/boot/slots/v0.2.0-beta.1/vmlinuz-lts", "old-kernel") &&
              file_equals_text("/tmp/pf/pkg/update/boot/slots/v0.2.0-beta.1/initramfs.img", "old-initramfs"),
              "slot holds kernel and initramfs from the system package");
        check(boot_file_has(grub, "ValeOS v0.2.0-beta.1 (Update)") &&
              boot_file_has(grub, "ValeOS 0.1.0-beta.14 (Rueckfall)") &&
              boot_file_has(grub, "/boot/valeos/slots/v0.2.0-beta.1/vmlinuz-lts") &&
              boot_file_has(grub, "/boot/valeos/slots/v0.2.0-beta.1/initramfs.img") &&
              boot_file_has(grub, "valeos.slot=v0.2.0-beta.1") &&
              boot_file_has(grub, "valeos.fallback=1"),
              "GRUB fragment has Update slot entry and Rueckfall entry");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(find_label_contains(uc, "system 0.2.0-beta.1: Neustart noetig") != NULL,
              "window shows that system needs a restart");
        check(find_btn(uc, "Jetzt neu starten") != NULL, "restart button is offered after system update");
        dump_ppm("out/probe_p5_pending.ppm");
    } else if (probe_step == 6) {
        /* Boot test folder: first start tries the slot, no marker follows. */
        UiBootState bst;
        char sel[UI_BOOT_MAX_TAG] = "";
        int rc = ui_pkg_boot_begin(bootdir, grub, updates, root, "0.1.0-beta.14", 0,
                                   &bst, sel, sizeof(sel));
        check(rc == UI_BOOT_TRYING && !strcmp(sel, "v0.2.0-beta.1") && bst.tries == 1,
              "first boot without marker tries the pending system slot");
        /* Second boot: still no start marker -> automatic rollback. */
        sel[0] = 0;
        rc = ui_pkg_boot_begin(bootdir, grub, updates, root, "0.1.0-beta.14", 0,
                               &bst, sel, sizeof(sel));
        upd_ui_refresh();
        pump();
        lv_obj_update_layout(wins[WIN_UPDATE].content);
        check(rc == UI_BOOT_ROLLED_BACK && !sel[0] && !bst.pending[0] &&
              !strcmp(bst.active, "0.1.0-beta.14") &&
              !strcmp(bst.rolled_back, "v0.2.0-beta.1"),
              "missing start marker discards the pending slot and keeps the old version active");
        check(file_has(pkgstate, "system 0.2.0-beta.1 rolled_back 1 "),
              "state marks system as rolled back after failed start");
        snprintf(path, sizeof(path), "%s/boot/vmlinuz-lts", root);
        check(file_equals_text(path, "harness-old-kernel"), "old kernel restored after failed start");
        snprintf(path, sizeof(path), "%s/usr/bin/valeos-shell", root);
        check(file_equals_text(path, "harness-old-valeos-shell"), "old system binary restored after failed start");
        snprintf(path, sizeof(path), "%s/usr/lib/valeos/helper.sh", root);
        check(file_equals_text(path, "harness-old-helper"), "old helper script restored after failed start");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/performance/profile.conf", root);
        check(file_equals_text(path, "old profile"), "old performance profile restored after failed start");
        snprintf(path, sizeof(path), "%s/usr/lib/valeos/drivers/userspace.conf", root);
        check(!file_exists(path), "files added by system package are removed on rollback");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/qol/tips.txt", root);
        check(file_has(path, "ValeOS quality-of-life tips"), "active qol package stays untouched by rollback");
        check(file_has(pkgstate, "qol 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "security 0.2.0-beta.1 active 0 "),
              "active packages keep status active");
        uc = wins[WIN_UPDATE].content;
        check(find_label_contains(uc, "system 0.2.0-beta.1: Rueckfall") != NULL,
              "window shows rolled-back status");
        check(boot_file_has(grub, "ValeOS 0.1.0-beta.14 (Aktiv)"),
              "GRUB fragment switches back to the old active version");
        dump_ppm("out/probe_p6_rollback.ppm");
    } else if (probe_step == 7) {
        /* Combined install: security + qol + system; only system must need a restart. */
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[ ] security");
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[ ] qol");
        check(upd_pkg_sel[0] == 1 && upd_pkg_sel[2] == 1 && upd_pkg_sel[4] == 1 &&
              upd_pkg_sel[1] == 0 && upd_pkg_sel[3] == 0,
              "combined selection has security, qol and system");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Pakete installieren");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(upd_confirm == 1 && find_label_contains(uc, "3 Pakete") != NULL &&
              find_label_contains(uc, "Neustart noetig") != NULL &&
              find_label_contains(uc, "automatisch zurueck") != NULL,
              "combined confirmation shows one restart hint and fallback message");
        ui_click_contains(uc, "Installieren");
        upd_wait_idle(18000);
        usleep(100000);
        pump();
        check(upd_job == 0 && upd_status == 1 && upd_error[0] == 0,
              "combined security, qol and system install finishes");
        check(file_has(pkgstate, "security 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "qol 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "system 0.2.0-beta.1 pending 1 "),
              "combined install leaves only system pending");
        check(count_state_token(pkgstate, " pending ") == 1,
              "exactly one package reports restart needed");
        check(boot_file_has("/tmp/pf/pkg/update/boot/boot.conf", "pending=v0.2.0-beta.1") &&
              file_equals_text("/tmp/pf/pkg/update/boot/slots/v0.2.0-beta.1/vmlinuz-lts", "old-kernel") &&
              !file_exists("/tmp/pf/pkg/update/boot/boot.ok"),
              "combined install creates pending slot and no start marker");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(find_label_contains(uc, "security 0.2.0-beta.1: aktiv") != NULL &&
              find_label_contains(uc, "qol 0.2.0-beta.1: aktiv") != NULL &&
              find_label_contains(uc, "system 0.2.0-beta.1: Neustart noetig") != NULL,
              "window shows active live packages and restart hint only for system");
        dump_ppm("out/probe_p7_combined.ppm");
    } else if (probe_step == 8) {
        /* Boot test folder: real start sequence with marker and commit. */
        UiBootState bst;
        char sel[UI_BOOT_MAX_TAG] = "";
        int rc = ui_pkg_boot_begin(bootdir, grub, updates, root, "0.1.0-beta.14", 0,
                                   &bst, sel, sizeof(sel));
        check(rc == UI_BOOT_TRYING && !strcmp(sel, "v0.2.0-beta.1") && bst.tries == 1,
              "start tries the pending system slot");
        /* Simulate the new shell after successful start: marker + active state. */
        check(ui_boot_mark_ok(bootdir, "v0.2.0-beta.1") == 1 &&
              file_exists("/tmp/pf/pkg/update/boot/boot.ok"),
              "successful start writes the boot start marker");
        check(ui_pkg_mark_started(updates) == 1 &&
              file_has(pkgstate, "system 0.2.0-beta.1 active 1 "),
              "start marker marks the system package active");
        sel[0] = 0;
        rc = ui_pkg_boot_begin(bootdir, grub, updates, root, "v0.2.0-beta.1", 0,
                               &bst, sel, sizeof(sel));
        upd_ui_refresh();
        pump();
        lv_obj_update_layout(wins[WIN_UPDATE].content);
        check(rc == UI_BOOT_COMMITTED && !strcmp(sel, "v0.2.0-beta.1") &&
              !strcmp(bst.active, "v0.2.0-beta.1") &&
              !strcmp(bst.previous, "0.1.0-beta.14") && !bst.pending[0],
              "marked start commits the pending slot and keeps the old version as fallback");
        check(!file_exists("/tmp/pf/pkg/update/boot/boot.ok"),
              "start marker is cleared after commit");
        check(boot_file_has(grub, "ValeOS v0.2.0-beta.1 (Aktiv)") &&
              boot_file_has(grub, "ValeOS 0.1.0-beta.14 (Rueckfall)") &&
              boot_file_has(grub, "valeos.slot=v0.2.0-beta.1") &&
              boot_file_has(grub, "valeos.fallback=1"),
              "GRUB fragment now lists the new active slot and old fallback");
        check(file_equals_text("/tmp/pf/pkg/update/boot/slots/v0.2.0-beta.1/vmlinuz-lts", "old-kernel") &&
              file_equals_text("/tmp/pf/pkg/update/boot/slots/v0.2.0-beta.1/initramfs.img", "old-initramfs"),
              "committed slot keeps kernel and initramfs");
        check(file_has(pkgstate, "security 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "qol 0.2.0-beta.1 active 0 "),
              "live packages stay active through the system boot");
        uc = wins[WIN_UPDATE].content;
        check(find_label_contains(uc, "system 0.2.0-beta.1: aktiv") != NULL &&
              find_label_contains(uc, "security 0.2.0-beta.1: aktiv") != NULL &&
              find_label_contains(uc, "qol 0.2.0-beta.1: aktiv") != NULL,
              "window shows all packages active after successful start");
        dump_ppm("out/probe_p8_boot_ok.ppm");
    } else if (probe_step == 9) {
        /* Wrong checksum in package feed: reject and leave state untouched. */
        const char *orig = getenv("VALEOS_UPDATE_FEED");
        static char saved[400];
        snprintf(saved, sizeof(saved), "%s", orig ? orig : "");
        char badurl[440];
        snprintf(badurl, sizeof(badurl), "%s", saved);
        char *rf = strstr(badurl, "/packages.json");
        if (rf) snprintf(rf, sizeof(badurl) - (size_t)(rf - badurl), "/packages-bad.json");
        setenv("VALEOS_UPDATE_FEED", badurl, 1);
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Check now");
        upd_wait_idle(5000);
        check(upd_has_newer && upd_latest.npkgs == 1 &&
              !strcmp(upd_latest.pkgs[0].type, "security") && upd_pkg_sel[0] == 1,
              "bad-checksum feed offers one security package");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Pakete installieren");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Installieren");
        upd_wait_idle(10000);
        usleep(100000);
        pump();
        check(upd_job == 0 && upd_status == 2 && strstr(upd_error, "Pruefsumme") != NULL,
              "package with wrong checksum is rejected");
        check(file_has(pkgstate, "security 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "system 0.2.0-beta.1 active 1 "),
              "rejected package leaves installed state unchanged");
        snprintf(path, sizeof(path), "%s/usr/lib/valeos/security-policy.conf", root);
        check(file_has(path, "ValeOS security baseline"), "active security file stays after rejection");
        check(!file_exists("/tmp/pf/pkg/update/data/package.part"), "rejected download is removed");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(find_label_contains(uc, "Pruefsumme") != NULL, "window shows the package checksum error");
        dump_ppm("out/probe_p9_checksum.ppm");
        setenv("VALEOS_UPDATE_FEED", saved, 1);
    } else if (probe_step == 10) {
        /* Slow performance package: cancel mid-download. */
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Check now");
        upd_wait_idle(5000);
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] security");
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] qol");
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] driver");
        check(upd_pkg_sel[1] == 1 && upd_pkg_sel[0] == 0 && upd_pkg_sel[2] == 0 &&
              upd_pkg_sel[3] == 0 && upd_pkg_sel[4] == 0,
              "only performance package selected for slow download (system stays off)");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Pakete installieren");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Installieren");
        for (int i = 0; i < 500 && upd_job != 3; i++) { pump(); usleep(20000); }
        check(upd_job == 3 && upd_pkg_mode == 1, "slow performance package download is running");
        for (int i = 0; i < 12; i++) { pump(); usleep(20000); }
        dump_ppm("out/probe_p10_downloading.ppm");
        toast_close();
        pump();
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Abbrechen");
        usleep(120000);
        pump();
        check(upd_job == 0 && upd_status == 2 && strstr(upd_error, "abgebrochen") != NULL,
              "cancel stops the package installation");
        check(!file_has(pkgstate, "performance"), "canceled performance package is not recorded");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/performance/profile.conf", root);
        check(file_has(path, "ValeOS performance profile"), "canceled package leaves files as before");
        check(!file_exists("/tmp/pf/pkg/update/data/package.part"), "cancel leaves no package part behind");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(find_label_contains(uc, "abgebrochen") != NULL, "window reports the canceled installation");
        dump_ppm("out/probe_p11_canceled.ppm");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}

static void bench_progress_hook(int done, int total) { (void)done; (void)total; }

static void bench_hook(void) {
    double t = now_s();
    if (t < next_at) return;
    if (probe_mode == 2) run2();
    else if (probe_mode == 3) run3();
    else if (probe_mode == 4) run4();
    else if (probe_mode == 5) run5();
    else if (probe_mode == 6) run6();
    else if (probe_mode == 7) run7();
    else if (probe_mode == 8) run8();
    else if (probe_mode == 9) run9();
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
    if (argc > 1 && argv[1][0] >= '2' && argv[1][0] <= '9') probe_mode = argv[1][0] - '0';
    return valeos_main(argc, argv);
}
