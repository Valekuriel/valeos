/* ---------- hover, keyboard, pointer ---------- */
/* The hovered object can be deleted while the pointer rests on it (a rebuilt
 * notification centre, a closed dialog, a removed row). Without this hook the
 * next hover move touched freed memory and could crash the shell
 * (0.1.0-beta.10: crash after toggling "Nicht stoeren"). */
static void hover_deleted_cb(lv_event_t *e) {
    if (lv_event_get_target(e) == hover_obj) hover_obj = NULL;
}

static void hover_clear(void) {
    if (hover_obj) {
        lv_obj_remove_event_cb(hover_obj, hover_deleted_cb);
        lv_obj_clear_state(hover_obj, LV_STATE_HOVERED);
        hover_obj = NULL;
    }
}

static void hover_reset(void) {
    hover_clear();
}

static void hover_update(void) {
    lv_point_t p = { (lv_coord_t)pointer_x, (lv_coord_t)pointer_y };
    lv_obj_t *hit = NULL;
    if (start_open && start_menu && !lv_obj_has_flag(start_menu, LV_OBJ_FLAG_HIDDEN)) {
        hit = lv_indev_search_obj(start_menu, &p);
    }
    if (!hit) hit = lv_indev_search_obj(lv_layer_top(), &p);
    if (!hit) hit = lv_indev_search_obj(desktop, &p);
    if (hit == desktop) hit = NULL;
    if (hit != hover_obj) {
        hover_clear();
        hover_obj = hit;
        if (hover_obj) {
            lv_obj_add_event_cb(hover_obj, hover_deleted_cb, LV_EVENT_DELETE, NULL);
            lv_obj_add_state(hover_obj, LV_STATE_HOVERED);
        }
    }
    preview_update();
}

static char key_to_char(uint32_t code, int shift) {
    static const char *row1 = "qwertyuiop";
    static const char *row2 = "asdfghjkl";
    static const char *row3 = "zxcvbnm";
    static const char *num = "1234567890";
    static const char *num_shift = "!@#$%^&*()";
    char c = 0;
    if (code >= KEY_Q && code <= KEY_P) c = row1[code - KEY_Q];
    else if (code >= KEY_A && code <= KEY_L) c = row2[code - KEY_A];
    else if (code >= KEY_Z && code <= KEY_M) c = row3[code - KEY_Z];
    else if (code >= KEY_1 && code <= KEY_0) c = shift ? num_shift[code - KEY_1] : num[code - KEY_1];
    else if (code == KEY_SPACE) c = ' ';
    else if (code == KEY_MINUS) c = shift ? '_' : '-';
    else if (code == KEY_EQUAL) c = shift ? '+' : '=';
    else if (code == KEY_KPPLUS) c = '+';
    else if (code == KEY_DOT) c = '.';
    else if (code == KEY_SLASH) c = '/';
    else if (code == KEY_COMMA) c = ',';
    /* German umlauts and sharp s (0.1.0-beta.10): they sit on keys that the
     * plain letter/digit rows above leave open. */
    else if (code == KEY_APOSTROPHE) c = shift ? (char)0xC4 : (char)0xE4;   /* ä / Ä */
    else if (code == KEY_SEMICOLON) c = shift ? (char)0xD6 : (char)0xF6;    /* ö / Ö */
    else if (code == KEY_LEFTBRACE) c = shift ? (char)0xDC : (char)0xFC;    /* ü / Ü */
    else if (code == KEY_BACKSLASH) c = (char)0xDF;                          /* ß */
    if (c && shift && (unsigned char)c < 0x80) c = (char)toupper((unsigned char)c);
    return c;
}

static void keyboard_apply_text(void) {
    if (!kb_focus) return;
    if (kb_focus == search_ta) start_update_filter();
    else if (kb_focus == confirm_text || kb_focus == confirm_pw) confirm_state_from_text();
    else if (kb_focus == restore_ta) restore_state_from_text();
    else if (kb_focus == lock_ta) lock_typed();
    else files_search_typed(kb_focus);
}

/* Byte limit of the focused text field (0.1.0-beta.22, shared by typing and
 * pasting). Names may be up to 99 bytes; passwords are checked where they are
 * used. The note text takes up to a whole note and the title a note name; the
 * Files editor takes the viewer limit. */
static size_t kb_field_limit(lv_obj_t *o) {
    if (o == notes_ta_body) return UI_NOTE_BUF - 1;
    if (o == notes_ta_title) return UI_NOTE_NAME_MAX - 1;
    if (o == flw[0].edit_ta || o == flw[1].edit_ta) return FL_VIEW_MAX;
    return 99;
}

/* Ctrl+C / Ctrl+X / Ctrl+V on the focused text field (0.1.0-beta.22).
 * Password fields are skipped so a secret never lands in the clipboard. */
static void text_clip_key(uint32_t code) {
    if (!kb_focus || !lv_obj_is_valid(kb_focus)) return;
    if (lv_obj_check_type(kb_focus, &lv_textarea_class) && lv_textarea_get_password_mode(kb_focus))
        return;
    const char *cur = lv_textarea_get_text(kb_focus);
    if (!cur) cur = "";
    if (code == KEY_C || code == KEY_X) {
        if (!cur[0]) return;
        text_clip_set(cur);
        if (code == KEY_X) {
            lv_textarea_set_text(kb_focus, "");
            fprintf(stderr, "valeos: clip cut len=%zu\n", text_clip_len);
            fflush(stderr);
            keyboard_apply_text();
        }
    } else if (code == KEY_V) {
        if (!text_clip_len) return;
        size_t limit = kb_field_limit(kb_focus);
        size_t n = strlen(cur);
        if (n >= limit) return;
        size_t fit = ui_text_fit(text_clip, limit - n);
        if (fit == 0) return;
        char tmp[UI_CLIP_MAX + 1];
        memcpy(tmp, text_clip, fit);
        tmp[fit] = 0;
        lv_textarea_set_cursor_pos(kb_focus, LV_TEXTAREA_CURSOR_LAST);
        lv_textarea_add_text(kb_focus, tmp);
        fprintf(stderr, "valeos: clip paste len=%zu\n", fit);
        fflush(stderr);
        keyboard_apply_text();
    }
}

static void keyboard_key(uint32_t code, int shift) {
    if (code == KEY_LEFTSHIFT || code == KEY_RIGHTSHIFT) {
        shift_down = shift ? 1 : 0;
        return;
    }
    if (!kb_focus) return;
    /* An open context menu takes no typing (0.1.0-beta.9): letters must not
     * change the start search query behind the popup. */
    if (context_is_open) return;
    if (ctrl_down && (code == KEY_C || code == KEY_X || code == KEY_V)) {
        text_clip_key(code);
        return;
    }
    if (code == KEY_BACKSPACE) {
        /* Delete the last character in place (0.1.0-beta.14): lv_textarea_del_char
         * removes one whole UTF-8 character and sends one VALUE_CHANGED.
         * Before, set_text sent one event per remaining character, so every
         * key in the Files and Start search ran the folder scan or tile
         * rebuild once per character of the query. */
        lv_textarea_set_cursor_pos(kb_focus, LV_TEXTAREA_CURSOR_LAST);
        lv_textarea_del_char(kb_focus);
        keyboard_apply_text();
        return;
    }
    if (code == KEY_ENTER || code == KEY_KPENTER) {
        if (notes_key_enter()) return;
        if (kb_focus == search_ta) start_activate_first();
        else if (kb_focus == restore_ta) restore_commit();
        else if (kb_focus && files_key_enter()) { }
        return;
    }
    if (code == KEY_ESC) {
        if (kb_focus == search_ta && start_open) start_menu_set_open(0);
        return;
    }
    char c = key_to_char(code, shift);
    if (!c) return;
    /* Append one UTF-8 character in place (0.1.0-beta.14). key_to_char
     * returns Latin-1 for umlauts and sharp s; encode it as UTF-8 and add it
     * with lv_textarea_add_text, which sends one VALUE_CHANGED for the single
     * character. Before, set_text sent one event per character of the whole
     * text, so every key ran the folder scan or tile rebuild many times. */
    unsigned char uc = (unsigned char)c;
    char enc[3];
    size_t el;
    if (uc < 0x80) { enc[0] = (char)uc; enc[1] = 0; el = 1; }
    else { enc[0] = (char)(0xC0 | (uc >> 6)); enc[1] = (char)(0x80 | (uc & 0x3F)); enc[2] = 0; el = 2; }
    const char *cur = lv_textarea_get_text(kb_focus);
    size_t n = cur ? strlen(cur) : 0;
    size_t limit = kb_field_limit(kb_focus);
    if (n + el <= limit) {
        lv_textarea_set_cursor_pos(kb_focus, LV_TEXTAREA_CURSOR_LAST);
        lv_textarea_add_text(kb_focus, enc);
        keyboard_apply_text();
    }
}

static int evfds[16];
static int nev = 0;
static int ev_scanned = 0;
static lv_timer_t *indev_read_timer;
static void scan_evdev(void) {
    if (ev_scanned) return;
    ev_scanned = 1;
    glob_t g;
    if (glob("/dev/input/event*", 0, NULL, &g) != 0) return;
    for (size_t i = 0; i < g.gl_pathc && nev < 16; i++) {
        int fd = open(g.gl_pathv[i], O_RDONLY | O_NONBLOCK);
        if (fd >= 0) evfds[nev++] = fd;
    }
    globfree(&g);
    fprintf(stderr, "valeos-shell: evdev %d devices\n", nev);
}

static void cursor_init(void) {
    cursor_obj = lv_img_create(lv_layer_sys());
    lv_img_set_src(cursor_obj, &cursor_img);
    lv_obj_clear_flag(cursor_obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(cursor_obj, LV_OBJ_FLAG_SCROLLABLE);
}

static void cursor_update(void) {
    if (!cursor_obj) return;
    int cx = pointer_x;
    int cy = pointer_y;
    if (cx > W - CURSOR_W) cx = W - CURSOR_W;
    if (cy > H - CURSOR_H) cy = H - CURSOR_H;
    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
    if (cx != cursor_x || cy != cursor_y) {
        lv_obj_set_pos(cursor_obj, cx, cy);
        cursor_x = cx;
        cursor_y = cy;
    }
}

static void read_evdev(void) {
    if (nev == 0) scan_evdev();
    int any = 0;
    for (int i = 0; i < nev; i++) {
        struct input_event ev;
        while (read(evfds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
            any = 1;
            if (ev.type == EV_ABS) {
                if (ev.code == ABS_X || ev.code == ABS_MT_POSITION_X)
                    pointer_x = (int)((long)ev.value * W / 32767);
                else if (ev.code == ABS_Y || ev.code == ABS_MT_POSITION_Y)
                    pointer_y = (int)((long)ev.value * H / 32767);
            } else if (ev.type == EV_REL) {
                if (ev.code == REL_X) pointer_x += ev.value;
                else if (ev.code == REL_Y) pointer_y += ev.value;
                else if (ev.code == REL_WHEEL) {
                    /* Start menu: scroll the visible list - the result list
                     * while searching, else the tile area (0.1.0-beta.9). */
                    lv_obj_t *sc = NULL;
                    if (start_open) {
                        if (start_results && !lv_obj_has_flag(start_results, LV_OBJ_FLAG_HIDDEN)) sc = start_results;
                        else if (start_scroll) sc = start_scroll;
                    }
                    /* Wheel up (positive value) moves the view up: children
                     * down, so the scroll offset grows (0.1.0-beta.14 fix). */
                    if (sc) lv_obj_scroll_by(sc, 0, ev.value > 0 ? 96 : -96, LV_ANIM_OFF);
                    else {
                        int wd = ev.value > 0 ? 1 : -1;
                        if (!files_view_wheel(wd)) files_list_wheel(wd);
                    }
                }
            } else if (ev.type == EV_KEY) {
                if (ev.code == BTN_LEFT || ev.code == BTN_TOUCH) {
                    pointer_down = ev.value ? 1 : 0;
                } else if (ev.code == BTN_RIGHT) {
                    if (ev.value == 1) {
                        if (!files_right_click(pointer_x, pointer_y) && !window_right_click(pointer_x, pointer_y))
                            context_open(pointer_x, pointer_y);
                    }
                } else if (ev.code == KEY_LEFTSHIFT || ev.code == KEY_RIGHTSHIFT) {
                    shift_down = ev.value ? 1 : 0;
                } else if (ev.code == KEY_LEFTCTRL || ev.code == KEY_RIGHTCTRL) {
                    ctrl_down = ev.value ? 1 : 0;
                } else if (shell_key_event(ev.code, ev.value)) {
                    /* Handled as shortcut, focus move or overlay key. */
                } else if (ev.code < BTN_MISC && (ev.value == 1 || ev.value == 2)) {
                    keyboard_key(ev.code, shift_down);
                }
            } else if (ev.type == EV_SYN) {
                if (pointer_x < 0) pointer_x = 0;
                if (pointer_x >= W) pointer_x = W - 1;
                if (pointer_y < 0) pointer_y = 0;
                if (pointer_y >= H) pointer_y = H - 1;
            }
        }
    }
    if (any) last_activity_ms = ui_mono_ms();
    cursor_update();
    if (!pointer_down) hover_update();
}

/* While a long file operation runs the main loop cannot read input. This
 * drains the pending events so pointer and buttons stay current and reports
 * a press of Esc as a cancel request (0.1.0-beta.10). Letters typed during
 * the operation are dropped. */
static int ui_cancel_poll(void) {
    if (nev == 0) scan_evdev();
    int cancel = 0;
    for (int i = 0; i < nev; i++) {
        struct input_event ev;
        while (read(evfds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
            if (ev.type == EV_ABS) {
                if (ev.code == ABS_X || ev.code == ABS_MT_POSITION_X)
                    pointer_x = (int)((long)ev.value * W / 32767);
                else if (ev.code == ABS_Y || ev.code == ABS_MT_POSITION_Y)
                    pointer_y = (int)((long)ev.value * H / 32767);
            } else if (ev.type == EV_REL) {
                if (ev.code == REL_X) pointer_x += ev.value;
                else if (ev.code == REL_Y) pointer_y += ev.value;
            } else if (ev.type == EV_KEY) {
                if (ev.code == BTN_LEFT || ev.code == BTN_TOUCH) pointer_down = ev.value ? 1 : 0;
                else if (ev.code == KEY_ESC && ev.value == 1) cancel = 1;
                /* Track Ctrl and Shift here too (0.1.0-beta.14): a key-up
                 * consumed during an operation must not leave them stuck. */
                else if (ev.code == KEY_LEFTSHIFT || ev.code == KEY_RIGHTSHIFT) shift_down = ev.value ? 1 : 0;
                else if (ev.code == KEY_LEFTCTRL || ev.code == KEY_RIGHTCTRL) ctrl_down = ev.value ? 1 : 0;
            } else if (ev.type == EV_SYN) {
                if (pointer_x < 0) pointer_x = 0;
                if (pointer_x >= W) pointer_x = W - 1;
                if (pointer_y < 0) pointer_y = 0;
                if (pointer_y >= H) pointer_y = H - 1;
            }
        }
    }
    return cancel;
}

/* A mouse press clears any keyboard button focus and brings the clicked
 * window to the front before LVGL sends the click (0.1.0-beta.14). Without
 * this, a click on a child of an inactive window (text field, list row) left
 * the old window active and an old Tab focus ring on a button. Overlays on
 * the top layer (start menu, taskbar, menus, dialogs) keep their behaviour. */
static void pointer_press_focus(void) {
    focus_clear();
    if (lock_is_active() || !desktop) return;
    lv_point_t p = { (lv_coord_t)pointer_x, (lv_coord_t)pointer_y };
    if (lv_indev_search_obj(lv_layer_top(), &p)) return;
    lv_obj_t *hit = lv_indev_search_obj(desktop, &p);
    if (!hit) return;
    for (lv_obj_t *o = hit; o && o != desktop; o = lv_obj_get_parent(o)) {
        for (int id = 0; id < WIN_COUNT; id++) {
            if (wm.w[id].exists && wins[id].win == o) {
                if (wm.active != id) focus_window(id);
                return;
            }
        }
    }
}

static void pointer_read_cb(lv_indev_drv_t *drv, lv_indev_data_t *data) {
    (void)drv;
    static int prev_down = 0;
    read_evdev();
    if (pointer_down && !prev_down) pointer_press_focus();
    prev_down = pointer_down;
    data->point.x = pointer_x;
    data->point.y = pointer_y;
    data->state = pointer_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

/* ---------- display ---------- */
static void fb_fill(uint32_t rgb) {
    if (!fb_mem) return;
    for (int y = 0; y < H; y++) {
        uint8_t *row = fb_mem + (size_t)y * finfo.line_length;
        if (vinfo.bits_per_pixel == 16) {
            uint16_t r = (rgb >> 19) & 0x1f, g = (rgb >> 10) & 0x3f, b = (rgb >> 3) & 0x1f;
            uint16_t px = (uint16_t)((r << 11) | (g << 5) | b);
            for (int x = 0; x < W; x++) ((uint16_t *)row)[x] = px;
        } else {
            uint32_t px = rgb & 0xffffff;
            for (int x = 0; x < W; x++) ((uint32_t *)row)[x] = px;
        }
    }
}

/* Performance counters: logged periodically to serial and read by the host bench. */
static uint64_t perf_frames = 0, perf_flushes = 0, perf_pixels = 0;
static struct timespec perf_start = {0, 0};

static long perf_now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long)(ts.tv_sec - perf_start.tv_sec) * 1000L + (ts.tv_nsec - perf_start.tv_nsec) / 1000000L;
}

static long perf_rss_kb(void) {
    FILE *f = fopen("/proc/self/statm", "r");
    if (!f) return -1;
    long size = 0, resident = 0;
    int got = fscanf(f, "%ld %ld", &size, &resident);
    fclose(f);
    return got == 2 ? resident * (long)(sysconf(_SC_PAGESIZE) / 1024) : -1;
}

static void flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p) {
    (void)drv;
    if (!fb_mem) { lv_disp_flush_ready(&disp_drv); return; }
    int w = area->x2 - area->x1 + 1;
    int x1 = area->x1 < 0 ? 0 : area->x1;
    int x2 = area->x2 >= W ? W - 1 : area->x2;
    int y1 = area->y1 < 0 ? 0 : area->y1;
    int y2 = area->y2 >= H ? H - 1 : area->y2;
    perf_flushes++;
    if (x2 >= x1 && y2 >= y1)
        perf_pixels += (uint64_t)(x2 - x1 + 1) * (uint64_t)(y2 - y1 + 1);
    if (vinfo.bits_per_pixel == 32 && vinfo.red.offset == 16 && vinfo.green.offset == 8 &&
        vinfo.blue.offset == 0) {
        /* Fast path: LVGL's 32-bit colour layout matches XRGB8888, copy whole rows. */
        size_t row_bytes = (size_t)(x2 - x1 + 1) * 4;
        for (int y = y1; y <= y2; y++) {
            uint8_t *dst = fb_mem + (size_t)y * finfo.line_length + (size_t)x1 * 4;
            lv_color_t *src = color_p + (size_t)(y - area->y1) * w + (size_t)(x1 - area->x1);
            memcpy(dst, src, row_bytes);
        }
    } else {
        for (int y = y1; y <= y2; y++) {
            uint8_t *dst = fb_mem + (size_t)y * finfo.line_length + (size_t)x1 * (vinfo.bits_per_pixel / 8);
            lv_color_t *src = color_p + (size_t)(y - area->y1) * w;
            for (int x = x1; x <= x2; x++) {
                uint32_t c = lv_color_to32(src[x - area->x1]);
                if (vinfo.bits_per_pixel == 16) {
                    uint16_t r = (c >> 19) & 0x1f, g = (c >> 10) & 0x3f, b = (c >> 3) & 0x1f;
                    ((uint16_t *)dst)[x - x1] = (uint16_t)((r << 11) | (g << 5) | b);
                } else {
                    ((uint32_t *)dst)[x - x1] = c & 0xffffff;
                }
            }
        }
    }
    lv_disp_flush_ready(&disp_drv);
}

static int fb_open_dev(void) {
    fb_fd = open("/dev/fb0", O_RDWR);
    if (fb_fd < 0) {
        fprintf(stderr, "valeos-shell: /dev/fb0 fehlt: %s\n", strerror(errno));
        return -1;
    }
    if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo) < 0 ||
        ioctl(fb_fd, FBIOGET_FSCREENINFO, &finfo) < 0) {
        perror("fb ioctl");
        return -1;
    }
    W = (int)vinfo.xres;
    H = (int)vinfo.yres;
    if (W < 1 || H < 1) { W = 1024; H = 768; }
    fb_size = (size_t)finfo.line_length * (size_t)vinfo.yres;
    fb_mem = mmap(NULL, fb_size, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
    if (fb_mem == MAP_FAILED) {
        fb_mem = NULL;
        perror("mmap fb");
        return -1;
    }
    return 0;
}

/* Guest memory (0.1.0-beta.20): idle RAM reference measurement in /proc/meminfo. */
static long perf_mem_kb(const char *key) {
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return -1;
    char line[160];
    long kb = -1;
    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, key, strlen(key))) {
            if (sscanf(line + strlen(key), " %ld", &kb) != 1) kb = -1;
            break;
        }
    }
    fclose(f);
    return kb;
}

static void perf_log(const char *tag) {
    char buf[128];
    snprintf(buf, sizeof(buf), "valeos-shell: perf %s", tag);
    fprintf(stderr, "%s loop_ms=%ld wakeups=%llu flushes=%llu pixels=%llu rss_kb=%ld mem_total_kb=%ld mem_avail_kb=%ld\n",
            buf, perf_now_ms(), (unsigned long long)perf_frames,
            (unsigned long long)perf_flushes, (unsigned long long)perf_pixels, perf_rss_kb(),
            perf_mem_kb("MemTotal:"), perf_mem_kb("MemAvailable:"));
}

static void perf_log_cb(lv_timer_t *t) {
    (void)t;
    perf_log("t10s");
}

/* Save a screenshot of the framebuffer as binary PPM (P6), which the Files
 * image viewer can open. The Print key and the desktop menu call this; the
 * result is reported as a notification with the full path (0.1.0-beta.21). */
static void shot_mkdir_p(const char *path) {
    char tmp[320];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') { *p = 0; mkdir(tmp, 0755); *p = '/'; }
    }
    mkdir(tmp, 0755);
}

static void take_screenshot(void) {
    if (!fb_mem || fb_fd < 0) {
        notify_push("Bildschirmfoto", L("Nicht gespeichert", "Not saved"),
                    L("Kein Bildschirmspeicher verfügbar.", "No screen memory available."), 2);
        fprintf(stderr, "valeos: screenshot ok=0 err=nofb\n");
        fflush(stderr);
        return;
    }
    lv_refr_now(NULL);
    int w = (int)vinfo.xres, h = (int)vinfo.yres;
    if (w <= 0 || h <= 0) {
        fprintf(stderr, "valeos: screenshot ok=0 err=size\n");
        fflush(stderr);
        return;
    }
    size_t px = (size_t)w * (size_t)h;
    uint8_t *rgb = malloc(px * 3u);
    if (!rgb) {
        notify_push("Bildschirmfoto", L("Nicht gespeichert", "Not saved"),
                    L("Zu wenig Speicher für das Bild.", "Not enough memory for the image."), 2);
        fprintf(stderr, "valeos: screenshot ok=0 err=mem\n");
        fflush(stderr);
        return;
    }
    if (ui_fb_to_rgb(fb_mem, w, h, (int)finfo.line_length, (int)vinfo.bits_per_pixel,
                     (int)vinfo.red.offset, (int)vinfo.green.offset, (int)vinfo.blue.offset,
                     (int)vinfo.red.length, (int)vinfo.green.length, (int)vinfo.blue.length, rgb) != 0) {
        free(rgb);
        notify_push("Bildschirmfoto", L("Nicht gespeichert", "Not saved"),
                    L("Dieses Bildschirmformat wird nicht unterstützt.", "This screen format is not supported."), 2);
        fprintf(stderr, "valeos: screenshot ok=0 err=format bpp=%d\n", (int)vinfo.bits_per_pixel);
        fflush(stderr);
        return;
    }
    char dir[320];
    const char *ov = getenv("VALEOS_SHOT_DIR");
    if (ov && ov[0]) {
        snprintf(dir, sizeof(dir), "%s", ov);
    } else {
        snprintf(dir, sizeof(dir), "/home/%s/Bilder",
                 ui_user_valid(settings.user) ? settings.user : "valeos");
    }
    shot_mkdir_p(dir);
    char name[64];
    if (ui_screenshot_name((long)time(NULL), name, sizeof(name)) != 0) snprintf(name, sizeof(name), "Bildschirmfoto.ppm");
    char path[420];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    FILE *f = fopen(path, "wb");
    int bad = 1;
    if (f) {
        bad = fprintf(f, "P6\n%d %d\n255\n", w, h) < 0;
        if (!bad && fwrite(rgb, 1, px * 3u, f) != px * 3u) bad = 1;
        if (fclose(f) != 0) bad = 1;
        if (bad) unlink(path);
    }
    free(rgb);
    if (bad) {
        char body[480];
        snprintf(body, sizeof(body), L("Konnte %s nicht schreiben.", "Could not write %s."), path);
        notify_push("Bildschirmfoto", L("Nicht gespeichert", "Not saved"), body, 2);
        fprintf(stderr, "valeos: screenshot ok=0 path=%s\n", path);
        fflush(stderr);
        return;
    }
    char body[480];
    snprintf(body, sizeof(body), "%s", path);
    notify_push("Bildschirmfoto", L("Gespeichert", "Saved"), body, 1);
    fprintf(stderr, "valeos: screenshot ok=1 path=%s %dx%d bpp=%d\n", path, w, h, (int)vinfo.bits_per_pixel);
    fflush(stderr);
}

int main(int argc, char **argv) {
    clock_gettime(CLOCK_MONOTONIC, &perf_start);
    if (fb_open_dev() != 0) return 1;
    if (argc > 1 && !strcmp(argv[1], "--fill-bg")) {
        fb_fill(C_BG);
        munmap(fb_mem, fb_size);
        close(fb_fd);
        return 0;
    }
    fprintf(stderr, "valeos-shell: fb %dx%d %dbpp\n", W, H, vinfo.bits_per_pixel);
    if (access("/etc/valeos/install.json", F_OK) == 0) snprintf(mode_text, sizeof(mode_text), "INSTALLIERT");
    pointer_x = W / 2;
    pointer_y = H / 2;
    lv_init();
    lv_disp_draw_buf_init(&draw_buf, draw_buf_data, NULL, sizeof(draw_buf_data) / sizeof(lv_color_t));
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = (lv_coord_t)W;
    disp_drv.ver_res = (lv_coord_t)H;
    disp_drv.flush_cb = flush_cb;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = pointer_read_cb;
    lv_indev_t *indev = lv_indev_drv_register(&indev_drv);
    if (indev) {
        /* Read input when poll() reports an event or at least twice a second.
         * This avoids the default 100 Hz input polling wakeup in idle. */
        indev_read_timer = indev->driver->read_timer;
        if (indev_read_timer) lv_timer_set_period(indev_read_timer, 500);
    }
    scan_evdev();

    desktop = lv_scr_act();
    set_style(desktop, C_BG, C_BG, 0);
    lv_obj_clear_flag(desktop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(desktop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(desktop, desktop_click_cb, LV_EVENT_CLICKED, NULL);

    ui_notify_init(&notify);
    last_activity_ms = ui_mono_ms();
    settings_load();
    security_policy_reload(0);
    /* Real update notice: the version on disk differs from the running shell. */
    {
        char old[32] = "", msg[128];
        FILE *vf = fopen("/etc/valeos/last-version", "r");
        if (vf) {
            if (fgets(old, sizeof(old), vf)) {
                size_t l = strlen(old);
                while (l && (old[l - 1] == '\n' || old[l - 1] == '\r')) old[--l] = 0;
            }
            fclose(vf);
        }
        if (ui_update_notice(old, VALEOS_VERSION, msg, sizeof(msg))) {
            fprintf(stderr, "valeos: update notice %s -> %s\n", old, VALEOS_VERSION);
            fflush(stderr);
            notify_push("Update", L("ValeOS aktualisiert", "ValeOS updated"), msg, 1);
        }
        FILE *vw = fopen("/etc/valeos/last-version", "w");
        if (vw) {
            fprintf(vw, "%s\n", VALEOS_VERSION);
            fclose(vw);
        }
    }
    ui_wm_init(&wm);
#ifdef VALEOS_BENCH_ANIM
    /* Host benchmark only: force the ambient dots on to measure their cost. */
    settings.anim = 1;
#endif
    cursor_init();
    wallpaper_build();
    desktop_icons_build();
    build_chrome();
    build_start_menu();
    settings_apply();
    update_init();
    lv_timer_create(clock_update_cb, 1000, NULL);
    lv_timer_create(perf_log_cb, 10000, NULL);
    clock_update_cb(NULL);
    cursor_update();
    start_menu_set_open(1);
    /* Installed system (and live ISO with its default password): the login
     * screen appears before the desktop is released. */
    if (access("/etc/valeos/login.conf", F_OK) == 0) lock_show_login();
    else fprintf(stderr, "valeos: no login.conf, login skipped\n");
    fprintf(stderr, "valeos-shell: ready setup_ms=%ld rss_kb=%ld\n", perf_now_ms(), perf_rss_kb());

    for (;;) {
#ifdef VALEOS_BENCH
        bench_hook();
#endif
        uint32_t idle = lv_timer_handler();
        perf_frames++;
        int timeout = idle == LV_NO_TIMER_READY ? 150 : (int)idle;
        if (timeout > 150) timeout = 150;
#ifdef VALEOS_BENCH
        if (timeout > bench_poll_cap) timeout = bench_poll_cap;
#endif
        if (timeout < 1) timeout = 1;
        struct pollfd pfds[16];
        for (int i = 0; i < nev; i++) {
            pfds[i].fd = evfds[i];
            pfds[i].events = POLLIN;
            pfds[i].revents = 0;
        }
        int pr = poll(pfds, (nfds_t)nev, timeout);
        if (pr > 0 && indev_read_timer) lv_timer_ready(indev_read_timer);
    }
    return 0;
}
