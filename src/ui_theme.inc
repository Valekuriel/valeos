/* ---------- theme: wallpaper patterns, accent colour, settings pages ---------- */
/* ---------- wallpaper and ambient dots ----------
 * Six flat squares drift slowly over the work area and bounce off its edges
 * (ui_anim_step in ui_logic.c). The timer only exists while the animation is
 * on and the screen is unlocked: off or locked, nothing wakes the shell, so
 * the idle wakeup rate of 0.4.5 stays intact. On: one tick every 200 ms
 * moves six tiny squares (low, calm, flat). */
#define WALL_DOT_SIZE 6
#define WALL_DOT_MS 200
static UiDot wall_dot_state[UI_ANIM_DOTS];
static int settings_search_queued;
static int settings_search_refocus;

static void anim_apply(void) {
    for (int i = 0; i < UI_ANIM_DOTS; i++) {
        if (wall_dots[i])
            lv_obj_set_pos(wall_dots[i], (lv_coord_t)wall_dot_state[i].x, (lv_coord_t)wall_dot_state[i].y);
    }
}

static void anim_timer_cb(lv_timer_t *t) {
    (void)t;
    int work_h = H - TOP_H - TASK_H;
    if (!settings.anim || work_h <= 0) return;
    anim_tick++;
    ui_anim_step(wall_dot_state, UI_ANIM_DOTS, W, work_h, WALL_DOT_SIZE);
    anim_apply();
}

static void anim_set(int on) {
    if (anim_timer) { lv_timer_del(anim_timer); anim_timer = NULL; }
    for (int i = 0; i < UI_ANIM_DOTS; i++) {
        if (!wall_dots[i]) continue;
        if (on) lv_obj_clear_flag(wall_dots[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(wall_dots[i], LV_OBJ_FLAG_HIDDEN);
    }
    if (on) anim_timer = lv_timer_create(anim_timer_cb, WALL_DOT_MS, NULL);
}

static void wallpaper_set(int theme) {
    (void)theme;
    if (desktop) lv_obj_set_style_bg_color(desktop, lv_color_hex(C_BG), 0);
    if (wallpaper) lv_obj_set_style_bg_color(wallpaper, lv_color_hex(C_BG), 0);
    for (int i = 0; i < wall_deco_n; i++) {
        if (!wall_deco[i]) continue;
        uint32_t c = wall_deco_kind[i] == 0 ? PAL_WALL_LINE : PAL_WALL_BLOCK;
        lv_obj_set_style_bg_color(wall_deco[i], lv_color_hex(c), 0);
        lv_obj_set_style_border_color(wall_deco[i], lv_color_hex(c), 0);
    }
}

static void wall_deco_add(int x, int y, int w, int h, int kind, uint32_t color) {
    if (!wallpaper || wall_deco_n >= 64) return;
    lv_obj_t *o = lv_obj_create(wallpaper);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    set_style(o, color, color, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    wall_deco_kind[wall_deco_n] = kind;
    wall_deco[wall_deco_n++] = o;
}

/* Build the flat background pattern and the ambient dots. Patterns are plain
 * rectangles only: no gradients, no photos, dark grey with accent marks. */
static void wallpaper_draw(void) {
    if (!wallpaper) return;
    lv_obj_clean(wallpaper);
    wall_deco_n = 0;
    for (int i = 0; i < 6; i++) wall_dots[i] = NULL;
    int work_h = H - TOP_H - TASK_H;
    int pat = settings.pattern;
    if (pat == 1) {
        /* Streifen: broad vertical bars plus two accent edges. */
        wall_deco_add(W / 8, 0, W / 8, work_h, 1, PAL_WALL_BLOCK);
        wall_deco_add(W * 5 / 8, 0, W / 16, work_h, 1, PAL_WALL_BLOCK);
        wall_deco_add(W * 7 / 8, 0, W / 16, work_h, 1, PAL_WALL_BLOCK);
        wall_deco_add(W / 8, 0, 2, work_h, 2, C_AMBER);
        wall_deco_add(W * 13 / 16, 0, 2, work_h, 2, C_AMBER);
    } else if (pat == 2) {
        /* Bloecke: dense flat rectangles with small accent corners. */
        struct { int x, y, w, h; } b[8] = {
            { W / 16, work_h / 7, W / 9, work_h / 2 },
            { W * 3 / 8, work_h / 9, W / 5, work_h / 3 },
            { W * 5 / 16, work_h * 2 / 3, W / 4, work_h / 5 },
            { W * 11 / 16, work_h / 6, W / 8, work_h * 2 / 3 },
            { W * 13 / 16, work_h / 2, W / 8, work_h / 4 },
            { W / 2, work_h / 3, W / 16, work_h / 6 },
            { W / 4, work_h / 14, W / 16, work_h / 9 },
            { W * 3 / 4, work_h / 12, W / 12, work_h / 7 },
        };
        for (int i = 0; i < 8; i++) {
            wall_deco_add(b[i].x, b[i].y, b[i].w, b[i].h, 1, PAL_WALL_BLOCK);
        }
        for (int i = 0; i < 4; i++) {
            wall_deco_add(b[i].x, b[i].y, 22, 3, 2, C_AMBER);
        }
    } else if (pat == 0) {
        /* Raster: fine vertical and horizontal lines. */
        for (int i = 0; i < 7; i++) {
            wall_deco_add((i + 1) * W / 8, 0, 1, work_h, 0, PAL_WALL_LINE);
        }
        for (int i = 0; i < 5; i++) {
            wall_deco_add(0, (i + 1) * work_h / 6, W, 1, 0, PAL_WALL_LINE);
        }
    }
    ui_anim_init(wall_dot_state, UI_ANIM_DOTS, W, work_h > 0 ? work_h : 1, WALL_DOT_SIZE);
    for (int i = 0; i < UI_ANIM_DOTS; i++) {
        lv_obj_t *d = lv_obj_create(wallpaper);
        lv_obj_set_pos(d, (lv_coord_t)wall_dot_state[i].x, (lv_coord_t)wall_dot_state[i].y);
        lv_obj_set_size(d, WALL_DOT_SIZE, WALL_DOT_SIZE);
        set_style(d, C_AMBER, C_AMBER, 0);
        lv_obj_clear_flag(d, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(d, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(d, LV_OBJ_FLAG_HIDDEN);
        wall_dots[i] = d;
    }
    anim_set(settings.anim);
}

static void wallpaper_build(void) {
    wallpaper = lv_obj_create(desktop);
    lv_obj_set_pos(wallpaper, 0, WORK_TOP);
    lv_obj_set_size(wallpaper, W, H - TOP_H - TASK_H);
    set_style(wallpaper, C_BG, C_BG, 0);
    lv_obj_clear_flag(wallpaper, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(wallpaper, LV_OBJ_FLAG_CLICKABLE);
    wallpaper_draw();
}

/* Apply every look setting to the live desktop (no file access). */
static int local_hour(void) {
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    return tm.tm_hour;
}

static void settings_apply(void) {
    if (settings.theme < 0 || settings.theme > 2) settings.theme = 0;
    if (settings.pattern < 0 || settings.pattern > 3) settings.pattern = 0;
    if (settings.lang < 0 || settings.lang > 1) settings.lang = 0;
    if (settings.taskbar_size < 0 || settings.taskbar_size > 2) settings.taskbar_size = 1;
    settings.notify_allowed = settings.notify_allowed ? 1 : 0;
    if (settings.volume < 0) settings.volume = 0;
    if (settings.volume > 100) settings.volume = 100;
    settings.muted = settings.muted ? 1 : 0;
    settings.net_on = settings.net_on ? 1 : 0;
    if (settings.timeout_min != 0 && settings.timeout_min != 1 && settings.timeout_min != 5 &&
        settings.timeout_min != 15) settings.timeout_min = 0;
    task_h = ui_taskbar_height(settings.taskbar_size);
    palette_apply(ui_theme_light(settings.theme, local_hour()), settings.theme);
    accent_apply(settings.accent);
    wallpaper_set(settings.theme);
    anim_set(settings.anim && !lock_is_active());
    chrome_layout_apply();
    clock_update_cb(NULL);
    if (lock_overlay) lock_update_clock();
}

/* Automatic theme (0.1.0-beta.11): called once a second from the clock; flips
 * between light (7..18) and dark when the hour crosses the boundary. */
static void theme_auto_tick(int hour) {
    if (settings.theme != 2) return;
    int light = ui_theme_light(settings.theme, hour);
    if (light == theme_light_now) return;
    palette_apply(light, settings.theme);
    accent_apply(settings.accent);
    wallpaper_draw();
    chrome_layout_apply();
    update_chrome();
}

/* ---------- accent colour and theme palette ---------- */
static int color_eq(uint32_t a, uint32_t b) { return (a & 0xffffffu) == (b & 0xffffffu); }

/* Find a colour in the from list and return the matching to entry, or -1. */
static int color_map(uint32_t c, const uint32_t *from, const uint32_t *to, int n) {
    for (int i = 0; i < n; i++) {
        if (color_eq(c, from[i])) return (int)to[i];
    }
    return -1;
}

/* Rewrite one local colour property for a part/state selector. Local
 * properties are read directly so hover, pressed and focused colours are
 * remapped too (lv_obj_get_style_* only sees the current state). */
static void remap_prop(lv_obj_t *o, lv_style_prop_t prop, lv_style_selector_t sel,
                       const uint32_t *from, const uint32_t *to, int n) {
    lv_style_value_t v;
    if (lv_obj_get_local_style_prop(o, prop, &v, sel) != LV_STYLE_RES_FOUND) return;
    int m = color_map(lv_color_to32(v.color), from, to, n);
    if (m < 0) return;
    v.color = lv_color_hex((uint32_t)m);
    lv_obj_set_local_style_prop(o, prop, v, sel);
}

/* Rewrite bg, border and text colours of one widget for all common states. */
static void remap_colors(lv_obj_t *o, const uint32_t *from, const uint32_t *to, int n) {
    if (!o) return;
    static const uint32_t states[6] = { LV_STATE_DEFAULT, LV_STATE_CHECKED, LV_STATE_FOCUSED,
                                        LV_STATE_HOVERED, LV_STATE_PRESSED, LV_STATE_DISABLED };
    static const uint32_t parts[3] = { LV_PART_MAIN, LV_PART_INDICATOR, LV_PART_KNOB };
    for (int pi = 0; pi < 3; pi++) {
        for (int si = 0; si < 6; si++) {
            lv_style_selector_t sel = (lv_style_selector_t)(parts[pi] | states[si]);
            remap_prop(o, LV_STYLE_BG_COLOR, sel, from, to, n);
            remap_prop(o, LV_STYLE_BORDER_COLOR, sel, from, to, n);
            remap_prop(o, LV_STYLE_TEXT_COLOR, sel, from, to, n);
        }
    }
    uint32_t cnt = lv_obj_get_child_cnt(o);
    for (uint32_t i = 0; i < cnt; i++) remap_colors(lv_obj_get_child(o, i), from, to, n);
}

static void remap_tree(lv_obj_t *o, uint32_t old_a, uint32_t old_l, uint32_t new_a, uint32_t new_l) {
    uint32_t from[2] = { old_a, old_l };
    uint32_t to[2] = { new_a, new_l };
    remap_colors(o, from, to, 2);
}

/* Switch the accent colour at runtime: update every existing widget that
 * uses the old accent (or its light hover variant) and keep the default
 * amber as the reference for persistence. */
static void accent_apply(unsigned rgb) {
    rgb = ui_accent_readable(rgb);
    uint32_t old_a = accent_rgb, old_l = accent_hover_rgb;
    settings.accent = rgb;
    if (old_a == rgb) return;
    accent_rgb = rgb;
    accent_hover_rgb = ui_accent_light(rgb);
    remap_tree(lv_layer_top(), old_a, old_l, rgb, accent_hover_rgb);
    remap_tree(desktop, old_a, old_l, rgb, accent_hover_rgb);
}

/* Dark and light palettes, in the same order (0.1.0-beta.11). */
enum {
    PK_BG, PK_PANEL, PK_LINE, PK_TEXT, PK_MUTED, PK_DARK, PK_HOVER, PK_RED, PK_GREEN,
    PK_TITLE, PK_TITLE_ACT, PK_TITLE_INACT, PK_TASK_ACT, PK_TASK_HOVER, PK_TASK_PRESS,
    PK_MUTED_MIN, PK_ICON_MIN, PK_TITLE_INACT_TXT, PK_SEL, PK_SEL_HOVER, PK_UNREAD,
    PK_ERR_BG, PK_WALL_LINE, PK_WALL_BLOCK, PK_ROW_SEL, PK_COUNT
};
static const uint32_t pal_dark_cols[PK_COUNT] = {
    0x1c1b19, 0x232120, 0x3a3732, 0xe9e2d6, 0xa69d90, 0x141312, 0x302d2a, 0xc4553d, 0x8fa36a,
    0x2a2826, 0x322f2b, 0x252321, 0x34312d, 0x3f3b35, 0x45413a,
    0x7d766b, 0x6e675d, 0x8a8275, 0x4a3c20, 0x5a4826, 0x4a4034,
    0x3a221d, 0x272522, 0x262320, 0x4a3c20
};
static const uint32_t pal_light_cols[PK_COUNT] = {
    0xf0ece4, 0xf7f4ee, 0xbfb7a8, 0x1f1d1a, 0x6b6459, 0x141312, 0xe2dbce, 0xb23f2b, 0x4f7a35,
    0xe6e0d4, 0xede7db, 0xdad3c6, 0xe9e2d5, 0xdfd8ca, 0xd4ccbd,
    0x7d7568, 0x968e80, 0x6f675a, 0xf3e3c0, 0xe9d5a8, 0xe8dcc0,
    0xf2d9d3, 0xdcd5c8, 0xe2dbce, 0xf3e3c0
};

/* Set the palette globals for dark or light mode. */
static void palette_vars(int light) {
    pal_bg = light ? pal_light_cols[PK_BG] : pal_dark_cols[PK_BG];
    pal_panel = light ? pal_light_cols[PK_PANEL] : pal_dark_cols[PK_PANEL];
    pal_line = light ? pal_light_cols[PK_LINE] : pal_dark_cols[PK_LINE];
    pal_text = light ? pal_light_cols[PK_TEXT] : pal_dark_cols[PK_TEXT];
    pal_muted = light ? pal_light_cols[PK_MUTED] : pal_dark_cols[PK_MUTED];
    pal_dark = light ? pal_light_cols[PK_DARK] : pal_dark_cols[PK_DARK];
    pal_hover = light ? pal_light_cols[PK_HOVER] : pal_dark_cols[PK_HOVER];
    pal_red = light ? pal_light_cols[PK_RED] : pal_dark_cols[PK_RED];
    pal_green = light ? pal_light_cols[PK_GREEN] : pal_dark_cols[PK_GREEN];
    pal_title = light ? pal_light_cols[PK_TITLE] : pal_dark_cols[PK_TITLE];
    pal_title_act = light ? pal_light_cols[PK_TITLE_ACT] : pal_dark_cols[PK_TITLE_ACT];
    pal_title_inact = light ? pal_light_cols[PK_TITLE_INACT] : pal_dark_cols[PK_TITLE_INACT];
    pal_task_act = light ? pal_light_cols[PK_TASK_ACT] : pal_dark_cols[PK_TASK_ACT];
    pal_task_hover = light ? pal_light_cols[PK_TASK_HOVER] : pal_dark_cols[PK_TASK_HOVER];
    pal_task_press = light ? pal_light_cols[PK_TASK_PRESS] : pal_dark_cols[PK_TASK_PRESS];
    pal_muted_min = light ? pal_light_cols[PK_MUTED_MIN] : pal_dark_cols[PK_MUTED_MIN];
    pal_icon_min = light ? pal_light_cols[PK_ICON_MIN] : pal_dark_cols[PK_ICON_MIN];
    pal_title_inact_txt = light ? pal_light_cols[PK_TITLE_INACT_TXT] : pal_dark_cols[PK_TITLE_INACT_TXT];
    pal_sel = light ? pal_light_cols[PK_SEL] : pal_dark_cols[PK_SEL];
    pal_sel_hover = light ? pal_light_cols[PK_SEL_HOVER] : pal_dark_cols[PK_SEL_HOVER];
    pal_unread = light ? pal_light_cols[PK_UNREAD] : pal_dark_cols[PK_UNREAD];
    pal_err_bg = light ? pal_light_cols[PK_ERR_BG] : pal_dark_cols[PK_ERR_BG];
    pal_wall_line = light ? pal_light_cols[PK_WALL_LINE] : pal_dark_cols[PK_WALL_LINE];
    pal_wall_block = light ? pal_light_cols[PK_WALL_BLOCK] : pal_dark_cols[PK_WALL_BLOCK];
    pal_row_sel = light ? pal_light_cols[PK_ROW_SEL] : pal_dark_cols[PK_ROW_SEL];
}

/* Switch the palette at runtime: rewrite all existing widgets and redraw the
 * wallpaper (mode 0 dark, 1 light, 2 automatic). */
static void palette_apply(int light, int mode) {
    static int theme_mode_now = -1;
    light = light ? 1 : 0;
    int changed = light != theme_light_now;
    if (changed) {
        const uint32_t *from = theme_light_now ? pal_light_cols : pal_dark_cols;
        const uint32_t *to = light ? pal_light_cols : pal_dark_cols;
        remap_colors(lv_layer_top(), from, to, PK_COUNT);
        remap_colors(desktop, from, to, PK_COUNT);
        theme_light_now = light;
        palette_vars(light);
        wallpaper_set(0);
        wallpaper_draw();
    }
    /* Also log a mode change without a palette change (for example Hell ->
     * Automatisch during the day), so the log always shows the chosen mode. */
    if (changed || mode != theme_mode_now) {
        theme_mode_now = mode;
        fprintf(stderr, "valeos: theme light=%d mode=%d\n", light, mode);
        fflush(stderr);
    }
}

/* ---------- settings pages ----------
 * Seven pages share one window. Every change is a live preview of the
 * `settings` struct; "Uebernehmen" copies it to `saved_settings` and writes
 * the file, "Zurueck" (or closing the window) restores `saved_settings`.
 * The last page ("Ton & Leiste", 0.1.0-beta.14) has no preview step: every
 * click applies at once and is written to settings.conf at once. */
static lv_obj_t *set_user_ta, *set_pw_old, *set_pw_new, *set_pw_rep, *set_pw_msg;
static lv_obj_t *set_search_ta;

static void settings_note(const char *de, const char *en) {
    snprintf(settings_status, sizeof(settings_status), "%s", L(de, en));
}

/* A preview change is live at once but not written until "Uebernehmen". */
static void settings_preview_done(void) {
    settings_dirty = 1;
    settings_note("Vorschau - noch nicht übernommen.", "Preview - not applied yet.");
    settings_apply();
    render_window(WIN_SETTINGS);
    update_chrome();
}

/* Restore the saved settings (close without apply, or the "Zurueck" button). */
static void settings_revert(void) {
    saved_settings.theme = saved_settings.theme < 0 || saved_settings.theme > 2 ? 0 : saved_settings.theme;
    settings = saved_settings;
    accent_apply(settings.accent);
    wallpaper_draw();
    settings_dirty = 0;
    reset_armed = 0;
    settings_status[0] = 0;
    settings_apply();
}

static void settings_tab_cb(lv_event_t *e) {
    settings_tab = (int)(intptr_t)lv_event_get_user_data(e);
    if (settings_tab < 0 || settings_tab >= ST_COUNT) settings_tab = 0;
    settings_search[0] = 0;
    settings_search_last[0] = 0;
    settings_search_refocus = 0;
    net_tab_changed(settings_tab);
    reset_armed = 0;
    settings_status[0] = 0;
    hover_reset();
    render_window(WIN_SETTINGS);
}

static void settings_theme_cb(lv_event_t *e) {
    settings.theme = (int)(intptr_t)lv_event_get_user_data(e);
    if (settings.theme < 0 || settings.theme > 2) settings.theme = 0;
    settings_preview_done();
}

static void settings_pattern_cb(lv_event_t *e) {
    settings.pattern = (int)(intptr_t)lv_event_get_user_data(e);
    if (settings.pattern < 0 || settings.pattern > 3) settings.pattern = 0;
    wallpaper_draw();
    settings_preview_done();
}

static void settings_anim_cb(lv_event_t *e) {
    settings.anim = (int)(intptr_t)lv_event_get_user_data(e) ? 1 : 0;
    settings_preview_done();
}

static void settings_taskbar_cb(lv_event_t *e) {
    settings.taskbar_top = (int)(intptr_t)lv_event_get_user_data(e) ? 1 : 0;
    settings_preview_done();
}

static void settings_taskbar_size_cb(lv_event_t *e) {
    settings.taskbar_size = (int)(intptr_t)lv_event_get_user_data(e);
    if (settings.taskbar_size < 0 || settings.taskbar_size > 2) settings.taskbar_size = 1;
    settings_preview_done();
}

static void settings_notify_cb(lv_event_t *e) {
    settings.notify_allowed = (int)(intptr_t)lv_event_get_user_data(e) ? 1 : 0;
    settings_preview_done();
}

static void settings_clock_cb(lv_event_t *e) {
    settings.clock12 = (int)(intptr_t)lv_event_get_user_data(e) ? 1 : 0;
    settings_preview_done();
}

static void settings_seconds_cb(lv_event_t *e) {
    settings.show_seconds = (int)(intptr_t)lv_event_get_user_data(e) ? 1 : 0;
    settings_preview_done();
}

static void settings_sound_cb(lv_event_t *e) {
    settings.sound = (int)(intptr_t)lv_event_get_user_data(e) ? 1 : 0;
    settings_preview_done();
}

static void settings_volume_cb(lv_event_t *e) {
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    settings.volume = ui_volume_value(settings.volume, code);
    settings.muted = 0; /* changing the volume also unmutes */
    settings_preview_done();
}

static void settings_timeout_cb(lv_event_t *e) {
    int v = (int)(intptr_t)lv_event_get_user_data(e);
    settings.timeout_min = (v == 1 || v == 5 || v == 15) ? v : 0;
    settings_preview_done();
}

static void settings_lang_cb(lv_event_t *e) {
    settings.lang = (int)(intptr_t)lv_event_get_user_data(e) ? 1 : 0;
    settings_preview_done();
}

static void settings_accent_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx > 7) return;
    accent_apply(accent_palette[idx]);
    settings_preview_done();
}

static void settings_accent_step_cb(lv_event_t *e) {
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    int ch = code / 2, up = code & 1;
    unsigned r = (settings.accent >> 16) & 0xff, g = (settings.accent >> 8) & 0xff, b = settings.accent & 0xff;
    int v = (int)(ch == 0 ? r : (ch == 1 ? g : b));
    v += up ? 16 : -16;
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    if (ch == 0) r = (unsigned)v;
    else if (ch == 1) g = (unsigned)v;
    else b = (unsigned)v;
    accent_apply((r << 16) | (g << 8) | b);
    settings_preview_done();
}

static void set_row_label(lv_obj_t *c, const char *de, const char *en, int y);

/* ---------- quick page "Ton & Leiste" (0.1.0-beta.14) ---------- */
/* Every click on this page applies the setting live, copies it into
 * saved_settings and writes settings.conf at once; there is no preview step
 * and no restart. A write error keeps the live value and shows a note. */
static void settings_quick_saved(void) {
    saved_settings = settings;
    settings_dirty = 0;
    reset_armed = 0;
    settings_apply();
    if (settings_save() != 0) {
        settings_note("Dateizugriff fehlgeschlagen: Einstellungen nicht gespeichert.",
                      "File access error: settings were not saved.");
        notify_push(L("Dateizugriff", "File access"), L("Einstellungen nicht gespeichert", "Settings not saved"),
                    "/etc/valeos/settings.conf ist nicht schreibbar.", 2);
    } else {
        settings_note("Gespeichert und sofort aktiv.", "Saved and active at once.");
    }
    render_window(WIN_SETTINGS);
    update_chrome();
}

static void quick_volume_cb(lv_event_t *e) {
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    settings.volume = ui_volume_value(settings.volume, code);
    settings.muted = 0; /* changing the volume also unmutes */
    settings_quick_saved();
}

static void quick_mute_cb(lv_event_t *e) {
    (void)e;
    settings.muted = settings.muted ? 0 : 1;
    settings_quick_saved();
}

static void quick_taskbar_cb(lv_event_t *e) {
    settings.taskbar_top = (int)(intptr_t)lv_event_get_user_data(e) ? 1 : 0;
    settings_quick_saved();
}

static void quick_taskbar_size_cb(lv_event_t *e) {
    settings.taskbar_size = (int)(intptr_t)lv_event_get_user_data(e);
    if (settings.taskbar_size < 0 || settings.taskbar_size > 2) settings.taskbar_size = 1;
    settings_quick_saved();
}

static void quick_anim_cb(lv_event_t *e) {
    settings.anim = (int)(intptr_t)lv_event_get_user_data(e) ? 1 : 0;
    settings_quick_saved();
}

static void quick_taskbar_toggle_cb(lv_event_t *e) {
    int which = (int)(intptr_t)lv_event_get_user_data(e);
    if (which == 0) settings.taskbar_show_start = !settings.taskbar_show_start;
    else if (which == 1) settings.taskbar_show_status = !settings.taskbar_show_status;
    else if (which == 2) settings.taskbar_show_bell = !settings.taskbar_show_bell;
    else if (which == 3) settings.taskbar_show_clock = !settings.taskbar_show_clock;
    else if (which == 4) settings.taskbar_autohide = !settings.taskbar_autohide;
    settings_quick_saved();
}

static void tab_quick(lv_obj_t *c) {
    set_row_label(c, "LAUTSTÄRKE", "VOLUME", 92);
    make_btn(c, "-", 24, 108, 44, 36, 0, quick_volume_cb, (void *)(intptr_t)(-1000));
    char vol[24];
    if (settings.muted) snprintf(vol, sizeof(vol), "%s", L("Aus", "Off"));
    else snprintf(vol, sizeof(vol), "%d %%", settings.volume);
    make_label(c, vol, 76, 120, 80, 0, settings.muted ? C_RED : C_TEXT, &valeos_font_16);
    make_btn(c, "+", 164, 108, 44, 36, 0, quick_volume_cb, (void *)(intptr_t)1000);
    make_btn(c, L("Leise", "Low"), 232, 108, 104, 36, settings.volume == 25, quick_volume_cb, (void *)(intptr_t)25);
    make_btn(c, L("Mittel", "Medium"), 344, 108, 104, 36, settings.volume == 60, quick_volume_cb, (void *)(intptr_t)60);
    make_btn(c, L("Laut", "High"), 456, 108, 104, 36, settings.volume == 100, quick_volume_cb, (void *)(intptr_t)100);
    make_btn(c, settings.muted ? L("Stumm: An", "Muted: On") : L("Stumm: Aus", "Muted: Off"),
             584, 108, 150, 36, settings.muted, quick_mute_cb, NULL);

    set_row_label(c, "TASKLEISTE  ·  POSITION UND GRÖSSE", "TASKBAR  ·  POSITION AND SIZE", 154);
    make_btn(c, L("Unten", "Bottom"), 24, 172, 150, 36, !settings.taskbar_top, quick_taskbar_cb, (void *)(intptr_t)0);
    make_btn(c, L("Oben", "Top"), 182, 172, 150, 36, settings.taskbar_top, quick_taskbar_cb, (void *)(intptr_t)1);
    make_btn(c, L("Klein", "Small"), 356, 172, 100, 36, settings.taskbar_size == 0, quick_taskbar_size_cb, (void *)(intptr_t)0);
    make_btn(c, L("Mittel", "Medium"), 464, 172, 100, 36, settings.taskbar_size == 1, quick_taskbar_size_cb, (void *)(intptr_t)1);
    make_btn(c, L("Groß", "Large"), 572, 172, 100, 36, settings.taskbar_size == 2, quick_taskbar_size_cb, (void *)(intptr_t)2);

    set_row_label(c, "TASKLEISTE  ·  SYMBOLE", "TASKBAR  ·  SYMBOLS", 216);
    {
        static const char *const sym_de[4] = { "Start", "Status", "Glocke", "Uhr" };
        static const char *const sym_en[4] = { "Start", "Status", "Bell", "Clock" };
        int on[4] = { settings.taskbar_show_start, settings.taskbar_show_status,
                      settings.taskbar_show_bell, settings.taskbar_show_clock };
        for (int i = 0; i < 4; i++) {
            char lab[48];
            snprintf(lab, sizeof(lab), "%s: %s", L(sym_de[i], sym_en[i]), on[i] ? L("An", "On") : L("Aus", "Off"));
            make_btn(c, lab, 24 + i * 138, 234, 130, 34, on[i], quick_taskbar_toggle_cb, (void *)(intptr_t)i);
        }
        char ah[64];
        snprintf(ah, sizeof(ah), "%s: %s", L("Auto-Ausblenden", "Auto-hide"),
                 settings.taskbar_autohide ? L("An", "On") : L("Aus", "Off"));
        make_btn(c, ah, 24, 274, 260, 34, settings.taskbar_autohide, quick_taskbar_toggle_cb, (void *)(intptr_t)4);
    }

    set_row_label(c, "BEWEGTER HINTERGRUND", "AMBIENT BACKGROUND", 316);
    make_btn(c, L("An", "On"), 24, 332, 110, 34, settings.anim, quick_anim_cb, (void *)(intptr_t)1);
    make_btn(c, L("Aus", "Off"), 142, 332, 110, 34, !settings.anim, quick_anim_cb, (void *)(intptr_t)0);

    make_label(c, L("Jede Änderung gilt sofort und wird in /etc/valeos/settings.conf gespeichert.\n"
                    "Auto-Ausblenden zeigt eine schmale Kante an der Leiste; Klick darauf holt sie zurueck.",
                    "Every change applies at once and is saved in /etc/valeos/settings.conf.\n"
                    "Auto-hide shows a thin edge on the taskbar; click it to bring the bar back."),
               24, 380, CW - 48, 0, C_MUTED, &valeos_font_14);
}

/* ---------- settings search (0.1.0-beta.19) ---------- */
/* Plain-text search over every settings page and its switches. Typing shows
 * a result list; a click jumps straight to the page. Nothing is hidden. */
typedef struct { const char *name; const char *keywords; int tab; } SettingHit;
static const SettingHit setting_hits[] = {
    { "Darstellung", "theme dunkel hell automatisch farbe akzent hintergrund raster streifen bloecke ruhig animation bewegter", ST_LOOK },
    { "Taskleiste", "taskleiste leiste position oben unten groesse klein mittel gross symbole start status glocke uhr auto ausblenden ausblenden", ST_QUICK },
    { "Uhrzeit & Datum", "uhr uhrzeit datum format 24 12 stunden sekunden anzeigen", ST_CLOCK },
    { "Benachrichtigungston", "ton lautstaerke lautstaerke stumm mute benachrichtigungen erlaubt signalton glocke", ST_SOUND },
    { "Sperre & Sprache", "bildschirm sperre inaktivitaet timeout minute sprache deutsch english", ST_SCREEN },
    { "Konto & Passwort", "konto benutzername passwort aendern andern entfernen login anmeldung ohne passwort", ST_ACCOUNT },
    { "Standardwerte", "standard zuruecksetzen zurucksetzen reset wiederherstellen", ST_DEFAULT },
    { "Datenschutz & Update", "datenschutz telemetrie update pruefung prufung auto check github netzwerk zeitdienste store online", ST_LOOK },
    { "Netzwerk", "netzwerk netz lan wlan wifi verbinden verbindung netzwerke", ST_NETWORK },
    { "App-Store", "store app-store programme installieren entfernen quellen online", ST_STORE },
};
#define SETTING_HIT_COUNT ((int)(sizeof(setting_hits) / sizeof(setting_hits[0])))

static void settings_search_open_cb(lv_event_t *e) {
    int tab = (int)(intptr_t)lv_event_get_user_data(e);
    if (tab < 0 || tab >= ST_COUNT) tab = 0;
    settings_tab = tab;
    settings_search[0] = 0;
    settings_search_last[0] = 0;
    settings_search_refocus = 0;
    settings_status[0] = 0;
    kb_focus = NULL;
    render_window(WIN_SETTINGS);
}

static void settings_search_async(void *p) {
    (void)p;
    settings_search_queued = 0;
    settings_search_refocus = 1;
    render_window(WIN_SETTINGS);
}

static void settings_search_changed_cb(lv_event_t *e) {
    (void)e;
    const char *q = set_search_ta ? lv_textarea_get_text(set_search_ta) : "";
    if (!strcmp(q, settings_search)) return;
    snprintf(settings_search, sizeof(settings_search), "%s", q ? q : "");
    snprintf(settings_search_last, sizeof(settings_search_last), "%s", settings_search);
    if (!settings_search_queued) {
        settings_search_queued = 1;
        lv_async_call(settings_search_async, NULL);
    }
}

static void settings_search_focus_cb(lv_event_t *e) {
    (void)e;
    if (!set_search_ta) return;
    focus_clear();
    kb_focus = set_search_ta;
}

static void settings_search_results(lv_obj_t *c) {
    UiSearchItem items[SETTING_HIT_COUNT];
    int idx[SETTING_HIT_COUNT];
    for (int i = 0; i < SETTING_HIT_COUNT; i++) {
        items[i].name = setting_hits[i].name;
        items[i].keywords = setting_hits[i].keywords;
    }
    int n = ui_filter_items(items, SETTING_HIT_COUNT, settings_search, idx);
    if (n == 0) {
        make_label(c, L("Keine Einstellung gefunden.", "No setting found."), 24, 104, CW - 48, 0,
                   C_MUTED, &valeos_font_16);
        return;
    }
    char cnt[64];
    snprintf(cnt, sizeof(cnt), L("%d Einstellungen gefunden", "%d settings found"), n);
    make_label(c, cnt, 24, 96, CW - 48, 0, C_MUTED, &valeos_font_14);
    lv_obj_t *list = lv_obj_create(c);
    lv_obj_set_pos(list, 24, 124);
    lv_obj_set_size(list, CW - 48, CH - 280 > 120 ? CH - 280 : 120);
    set_style(list, C_BG, C_BG, 0);
    lv_obj_set_style_pad_all(list, 0, 0);
    lv_obj_clear_flag(list, LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    static const char *const tab_de[ST_COUNT] = { "Darstellung", "Uhr & Datum", "Ton", "Bildschirm", "Konto", "Standard", "Ton & Leiste", "Netzwerk", "Store" };
    static const char *const tab_en[ST_COUNT] = { "Look", "Time & date", "Sound", "Screen", "Account", "Defaults", "Sound & taskbar", "Network", "Store" };
    for (int i = 0; i < n; i++) {
        const SettingHit *h = &setting_hits[idx[i]];
        lv_obj_t *b = make_btn(list, "", 0, i * 54, CW - 60, 48, 0, settings_search_open_cb, (void *)(intptr_t)h->tab);
        make_label(b, h->name, 16, 6, CW - 100, 0, C_TEXT, &valeos_font_16);
        char sub[128];
        snprintf(sub, sizeof(sub), "%s · %s", L("Einstellungen", "Settings"), L(tab_de[h->tab], tab_en[h->tab]));
        make_label(b, sub, 16, 26, CW - 100, 0, C_MUTED, &valeos_font_14);
    }
}

static void settings_apply_cb(lv_event_t *e) {
    (void)e;
    if (settings_tab == ST_ACCOUNT && set_user_ta) {
        const char *u = lv_textarea_get_text(set_user_ta);
        if (!ui_user_valid(u)) {
            settings_note("Benutzername: 1 bis 20 Zeichen, nur Buchstaben, Ziffern, Punkt, Strich, Unterstrich.",
                          "User name: 1 to 20 characters: letters, digits, dot, dash, underscore.");
            render_window(WIN_SETTINGS);
            return;
        }
        snprintf(settings.user, sizeof(settings.user), "%s", u);
    }
    accent_apply(settings.accent);
    saved_settings = settings;
    settings_dirty = 0;
    reset_armed = 0;
    if (settings_save() != 0) {
        settings_note("Dateizugriff fehlgeschlagen: Einstellungen nicht gespeichert.",
                      "File access error: settings were not saved.");
        notify_push(L("Dateizugriff", "File access"), L("Einstellungen nicht gespeichert", "Settings not saved"),
                    "/etc/valeos/settings.conf ist nicht schreibbar.", 2);
    } else {
        settings_note("Übernommen und gespeichert.", "Applied and saved.");
        notify_push(L("Einstellungen", "Settings"), L("Einstellungen übernommen", "Settings applied"),
                    L("Die Änderungen sind gespeichert und gelten auch nach einem Neustart.",
                      "The changes are saved and stay after a restart."), 1);
    }
    settings_apply();
    render_window(WIN_SETTINGS);
}

static void settings_back_cb(lv_event_t *e) {
    (void)e;
    settings = saved_settings;
    accent_apply(settings.accent);
    wallpaper_draw();
    settings_dirty = 0;
    reset_armed = 0;
    fprintf(stderr, "valeos: settings revert\n");
    fflush(stderr);
    settings_note("Vorschau verworfen. Die gespeicherten Einstellungen gelten.",
                  "Preview discarded. The saved settings are active.");
    settings_apply();
    render_window(WIN_SETTINGS);
}

static void settings_reset_cb(lv_event_t *e) {
    (void)e;
    if (!reset_armed) {
        reset_armed = 1;
        render_window(WIN_SETTINGS);
        return;
    }
    UiSettings d;
    ui_settings_default(&d);
    settings = d;
    saved_settings = d;
    accent_apply(settings.accent);
    wallpaper_draw();
    settings_dirty = 0;
    reset_armed = 0;
    settings_note("Standard wiederhergestellt und gespeichert. Das Anmelde-Passwort bleibt.",
                  "Defaults restored and saved. The login password stays.");
    settings_apply();
    if (settings_save() != 0) {
        notify_push(L("Dateizugriff", "File access"), L("Einstellungen nicht gespeichert", "Settings not saved"),
                    "/etc/valeos/settings.conf ist nicht schreibbar.", 2);
    } else {
        notify_push(L("Einstellungen", "Settings"), L("Standard wiederhergestellt", "Defaults restored"),
                    L("Alle Einstellungen sind zurückgesetzt. Das Anmelde-Passwort bleibt.",
                      "All settings are reset. The login password stays."), 1);
    }
    render_window(WIN_SETTINGS);
}

static void settings_reset_cancel_cb(lv_event_t *e) {
    (void)e;
    reset_armed = 0;
    render_window(WIN_SETTINGS);
}

static void set_ta_cb(lv_event_t *e) {
    lv_obj_t *ta = (lv_obj_t *)lv_event_get_user_data(e);
    if (!ta) return;
    focus_clear();
    /* Only one Settings text field shows the focus border (0.1.0-beta.9). */
    lv_obj_t *fields[4] = { set_user_ta, set_pw_old, set_pw_new, set_pw_rep };
    for (int i = 0; i < 4; i++) {
        if (fields[i] && fields[i] != ta && lv_obj_is_valid(fields[i]))
            lv_obj_clear_state(fields[i], LV_STATE_FOCUSED);
    }
    kb_focus = ta;
    lv_obj_add_state(ta, LV_STATE_FOCUSED);
}

static lv_obj_t *settings_text_field(lv_obj_t *c, int x, int y, int w, int maxlen, int password,
                                     const char *text, const char *placeholder) {
    lv_obj_t *ta = lv_textarea_create(c);
    lv_obj_set_pos(ta, x, y);
    lv_obj_set_size(ta, w, 42);
    set_style(ta, C_BG, C_LINE, 1);
    lv_obj_set_style_pad_left(ta, 12, 0);
    lv_obj_set_style_pad_top(ta, 9, 0);
    lv_obj_set_style_text_color(ta, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(ta, &valeos_font_16, 0);
    lv_obj_set_style_text_color(ta, lv_color_hex(C_MUTED), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_border_color(ta, lv_color_hex(C_AMBER), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(ta, 2, LV_STATE_FOCUSED);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_max_length(ta, maxlen);
    lv_textarea_set_password_mode(ta, password ? true : false);
    lv_textarea_set_placeholder_text(ta, placeholder);
    lv_textarea_set_text(ta, text ? text : "");
    lv_obj_add_event_cb(ta, set_ta_cb, LV_EVENT_CLICKED, ta);
    return ta;
}

/* Change the login password: checks the old one, writes a fresh salted hash. */
static void settings_pw_cb(lv_event_t *e) {
    (void)e;
    if (!set_pw_old || !set_pw_new || !set_pw_rep || !set_pw_msg) return;
    char conf[256];
    int have = 0;
    FILE *f = fopen("/etc/valeos/login.conf", "r");
    if (f) {
        size_t k = fread(conf, 1, sizeof(conf) - 1, f);
        conf[k] = 0;
        fclose(f);
        have = 1;
    }
    const char *o = lv_textarea_get_text(set_pw_old);
    const char *n = lv_textarea_get_text(set_pw_new);
    const char *r = lv_textarea_get_text(set_pw_rep);
    int res = ui_password_change_check(have ? conf : NULL, o, n, r);
    const char *msg = "";
    int ok = 0;
    switch (res) {
        case UI_PWCHANGE_OK: ok = 1; break;
        case UI_PWCHANGE_OLD_WRONG: msg = L("Das aktuelle Passwort ist falsch.", "The current password is wrong."); break;
        case UI_PWCHANGE_INVALID: {
            static char pwmsg[128];
            snprintf(pwmsg, sizeof(pwmsg), L("Neues Passwort: %d bis 64 Zeichen ohne Leerzeichen.",
                                             "New password: %d to 64 characters without spaces."),
                     ui_password_min_length());
            msg = pwmsg;
            break;
        }
        case UI_PWCHANGE_MISMATCH: msg = L("Die neuen Passwörter stimmen nicht überein.",
                                           "The new passwords do not match."); break;
        case UI_PWCHANGE_NO_RECORD: msg = L("Kein gültiges Passwort gespeichert.", "No valid password record."); break;
        case UI_PWCHANGE_SAME: msg = L("Das neue Passwort ist gleich dem alten.", "The new password equals the old one."); break;
        default: break;
    }
    if (ok) {
        unsigned char raw[8];
        FILE *ur = fopen("/dev/urandom", "rb");
        if (!ur || fread(raw, 1, sizeof(raw), ur) != sizeof(raw)) {
            if (ur) fclose(ur);
            msg = L("Kein Zufall für den neuen Schlüssel verfügbar.", "No randomness for the new key.");
            ok = 0;
        } else {
            fclose(ur);
            static const char hexd[] = "0123456789abcdef";
            char salt[24], rec[200];
            for (int i = 0; i < 8; i++) {
                salt[i * 2] = hexd[raw[i] >> 4];
                salt[i * 2 + 1] = hexd[raw[i] & 15];
            }
            salt[16] = 0;
            if (ui_password_make_record(n, salt, rec, sizeof(rec)) != 0) {
                msg = L("Passwort konnte nicht berechnet werden.", "Could not hash the password.");
                ok = 0;
            } else {
                /* Write a temp file and rename it over login.conf, so a failed
                 * write never leaves a truncated hash that blocks the login
                 * (0.1.0-beta.14). Mode 0600, same as the installer copy. */
                const char *tmp = "/etc/valeos/login.conf.tmp";
                FILE *w = fopen(tmp, "w");
                if (!w) {
                    msg = L("Dateizugriff fehlgeschlagen: login.conf nicht schreibbar.",
                            "File access error: login.conf is not writable.");
                    ok = 0;
                } else {
                    int bad = fputs(rec, w) < 0;
                    if (fclose(w) != 0) bad = 1;
                    if (!bad) {
                        chmod(tmp, 0600);
                        bad = rename(tmp, "/etc/valeos/login.conf") != 0;
                    }
                    if (bad) {
                        unlink(tmp);
                        msg = L("Dateizugriff fehlgeschlagen: login.conf nicht schreibbar.",
                                "File access error: login.conf is not writable.");
                        ok = 0;
                    }
                }
            }
        }
    }
    if (ok) msg = L("Passwort geändert. Es gilt ab der nächsten Anmeldung.", "Password changed. It is valid from the next sign-in.");
    lv_label_set_text(set_pw_msg, msg);
    lv_obj_set_style_text_color(set_pw_msg, lv_color_hex(ok ? C_GREEN : C_RED), 0);
    if (ok) {
        lv_textarea_set_text(set_pw_old, "");
        lv_textarea_set_text(set_pw_new, "");
        lv_textarea_set_text(set_pw_rep, "");
        update_focus_for_input();
        fprintf(stderr, "valeos: password changed\n");
        fflush(stderr);
        notify_push(L("Konto", "Account"), L("Passwort geändert", "Password changed"),
                    L("Das neue Passwort gilt ab der nächsten Anmeldung.", "The new password is valid from the next sign-in."), 1);
    } else {
        fprintf(stderr, "valeos: password change rejected code=%d\n", res);
        fflush(stderr);
    }
}

/* Remove the login password: the system then starts and unlocks without a
 * password (no login is forced). The message says exactly what happened. */
static void settings_pw_remove_cb(lv_event_t *e) {
    (void)e;
    const char *path = login_conf_path();
    int had = access(path, F_OK) == 0;
    int ok = !had || unlink(path) == 0;
    if (set_pw_msg) {
        lv_label_set_text(set_pw_msg, ok
            ? (had ? L("Passwort entfernt. Das System startet und entsperrt ohne Login.",
                       "Password removed. The system starts and unlocks without login.")
                   : L("Es ist kein Passwort gesetzt. Kein Login-Zwang.",
                       "No password is set. No login is forced."))
            : L("Dateizugriff fehlgeschlagen: Passwort nicht entfernbar.",
                "File access error: password could not be removed."));
        lv_obj_set_style_text_color(set_pw_msg, lv_color_hex(ok ? C_GREEN : C_RED), 0);
    }
    fprintf(stderr, "valeos: password remove had=%d ok=%d\n", had, ok);
    fflush(stderr);
    if (ok) notify_push(L("Konto", "Account"), L("Passwort entfernt", "Password removed"),
                        L("Das System startet und entsperrt ohne Passwort.",
                          "The system starts and unlocks without a password."), 1);
}

/* ---------- page builders ---------- */
static void set_row_label(lv_obj_t *c, const char *de, const char *en, int y) {
    make_label(c, L(de, en), 24, y, CW - 48, 0, C_MUTED, &valeos_font_14);
}

static void settings_swatch(lv_obj_t *c, int idx, int x, int y) {
    lv_obj_t *b = lv_btn_create(c);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, 36, 36);
    uint32_t col = accent_palette[idx];
    int sel = color_eq(settings.accent, col);
    set_style(b, col, sel ? C_TEXT : C_LINE, sel ? 2 : 1);
    lv_obj_set_style_border_color(b, lv_color_hex(C_TEXT), LV_STATE_HOVERED);
    lv_obj_set_style_border_color(b, lv_color_hex(C_TEXT), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(b, 2, LV_STATE_FOCUSED);
    lv_obj_add_event_cb(b, settings_accent_cb, LV_EVENT_CLICKED, (void *)(intptr_t)idx);
}

static void settings_channel(lv_obj_t *c, int ch, int x, int y) {
    static const char *const names[3] = { "R", "G", "B" };
    make_label(c, names[ch], x, y + 8, 16, 0, C_TEXT, &valeos_font_14);
    make_btn(c, "-", x + 20, y, 32, 32, 0, settings_accent_step_cb, (void *)(intptr_t)(ch * 2));
    make_btn(c, "+", x + 100, y, 32, 32, 0, settings_accent_step_cb, (void *)(intptr_t)(ch * 2 + 1));
    char v[8];
    unsigned val = ch == 0 ? ((settings.accent >> 16) & 0xff) :
                   (ch == 1 ? ((settings.accent >> 8) & 0xff) : (settings.accent & 0xff));
    snprintf(v, sizeof(v), "%u", val);
    lv_obj_t *l = make_label(c, v, x + 56, y + 8, 40, 0, C_TEXT, &valeos_font_14);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
}

static void tab_look(lv_obj_t *c) {
    set_row_label(c, "THEME", "THEME", 92);
    make_btn(c, L("Dunkel", "Dark"), 24, 110, 150, 36, settings.theme == 0, settings_theme_cb, (void *)(intptr_t)0);
    make_btn(c, L("Hell", "Light"), 186, 110, 150, 36, settings.theme == 1, settings_theme_cb, (void *)(intptr_t)1);
    make_btn(c, L("Automatisch", "Automatic"), 348, 110, 180, 36, settings.theme == 2, settings_theme_cb, (void *)(intptr_t)2);
    make_label(c, L("Automatisch: hell von 7 bis 19 Uhr, sonst dunkel.",
                    "Automatic: light from 7 to 19 o'clock, dark otherwise."),
               544, 120, CW - 568, 0, C_MUTED, &valeos_font_14);

    set_row_label(c, "HINTERGRUND", "BACKGROUND", 152);
    make_btn(c, L("Raster", "Grid"), 24, 170, 150, 36, settings.pattern == 0, settings_pattern_cb, (void *)(intptr_t)0);
    make_btn(c, L("Streifen", "Stripes"), 186, 170, 150, 36, settings.pattern == 1, settings_pattern_cb, (void *)(intptr_t)1);
    make_btn(c, L("Blöcke", "Blocks"), 348, 170, 150, 36, settings.pattern == 2, settings_pattern_cb, (void *)(intptr_t)2);
    make_btn(c, L("Ruhig", "Plain"), 510, 170, 150, 36, settings.pattern == 3, settings_pattern_cb, (void *)(intptr_t)3);

    set_row_label(c, "BEWEGTER HINTERGRUND", "AMBIENT BACKGROUND", 212);
    make_btn(c, L("An", "On"), 24, 230, 120, 36, settings.anim, settings_anim_cb, (void *)(intptr_t)1);
    make_btn(c, L("Aus", "Off"), 156, 230, 120, 36, !settings.anim, settings_anim_cb, (void *)(intptr_t)0);

    set_row_label(c, "TASKLEISTE  ·  POSITION UND GRÖSSE", "TASKBAR  ·  POSITION AND SIZE", 272);
    make_btn(c, L("Unten", "Bottom"), 24, 290, 176, 36, !settings.taskbar_top, settings_taskbar_cb, (void *)(intptr_t)0);
    make_btn(c, L("Oben", "Top"), 212, 290, 176, 36, settings.taskbar_top, settings_taskbar_cb, (void *)(intptr_t)1);
    make_btn(c, L("Klein", "Small"), 404, 290, 110, 36, settings.taskbar_size == 0, settings_taskbar_size_cb, (void *)(intptr_t)0);
    make_btn(c, L("Mittel", "Medium"), 522, 290, 110, 36, settings.taskbar_size == 1, settings_taskbar_size_cb, (void *)(intptr_t)1);
    make_btn(c, L("Groß", "Large"), 640, 290, 110, 36, settings.taskbar_size == 2, settings_taskbar_size_cb, (void *)(intptr_t)2);

    int active_swatch = -1;
    for (int i = 0; i < 8; i++) {
        if (color_eq(settings.accent, accent_palette[i])) active_swatch = i;
    }
    set_row_label(c, "AKZENT", "ACCENT", 338);
    for (int i = 0; i < 8; i++) settings_swatch(c, i, 24 + i * 44, 356);
    char act[128];
    if (active_swatch >= 0) snprintf(act, sizeof(act), "%s: %s  #%06x", L("Aktiv", "Active"), L(accent_names[active_swatch], accent_names[active_swatch]), settings.accent);
    else snprintf(act, sizeof(act), "%s: #%06x", L("Eigene Farbe", "Custom colour"), settings.accent);
    make_label(c, act, 396, 364, 420, 0, C_TEXT, &valeos_font_16);

    make_label(c, L("Eigene Farbe", "Custom colour"), 24, 404, 130, 0, C_TEXT, &valeos_font_14);
    settings_channel(c, 0, 160, 398);
    settings_channel(c, 1, 320, 398);
    settings_channel(c, 2, 480, 398);
    lv_obj_t *pv = lv_obj_create(c);
    lv_obj_set_pos(pv, 630, 398);
    lv_obj_set_size(pv, 32, 32);
    set_style(pv, C_AMBER, C_LINE, 1);
    lv_obj_clear_flag(pv, LV_OBJ_FLAG_CLICKABLE);
    char hex[32];
    snprintf(hex, sizeof(hex), "#%06x", settings.accent);
    make_label(c, hex, 674, 406, 160, 0, C_TEXT, &valeos_font_16);
}

static void tab_clock(lv_obj_t *c) {
    set_row_label(c, "UHRZEIT-FORMAT", "TIME FORMAT", 96);
    make_btn(c, L("24 Stunden", "24 hours"), 24, 114, 176, 40, !settings.clock12, settings_clock_cb, (void *)(intptr_t)0);
    make_btn(c, L("12 Stunden", "12 hours"), 212, 114, 176, 40, settings.clock12, settings_clock_cb, (void *)(intptr_t)1);
    set_row_label(c, "SEKUNDEN ANZEIGEN", "SHOW SECONDS", 158);
    make_btn(c, L("An", "On"), 24, 176, 120, 40, settings.show_seconds, settings_seconds_cb, (void *)(intptr_t)1);
    make_btn(c, L("Aus", "Off"), 156, 176, 120, 40, !settings.show_seconds, settings_seconds_cb, (void *)(intptr_t)0);
    make_label(c, L("Die Uhr in der Taskleiste, die obere Leiste und der Sperrbildschirm folgen diesem Format.\n"
                    "Der Sperrbildschirm zeigt Uhr und Datum mit denselben Einstellungen.",
                    "The taskbar clock, the top bar and the lock screen follow this format.\n"
                    "The lock screen shows the time and date with the same settings."),
               24, 238, CW - 48, 0, C_MUTED, &valeos_font_14);
}

static void tab_sound(lv_obj_t *c) {
    set_row_label(c, "BENACHRICHTIGUNGSTON", "NOTIFICATION TONE", 96);
    make_btn(c, L("An", "On"), 24, 114, 120, 40, settings.sound, settings_sound_cb, (void *)(intptr_t)1);
    make_btn(c, L("Aus", "Off"), 156, 114, 120, 40, !settings.sound, settings_sound_cb, (void *)(intptr_t)0);
    set_row_label(c, "LAUTSTÄRKE", "VOLUME", 158);
    make_btn(c, "-", 24, 176, 44, 40, 0, settings_volume_cb, (void *)(intptr_t)(-1000));
    char vol[16];
    snprintf(vol, sizeof(vol), "%d", settings.volume);
    lv_obj_t *vl = make_label(c, vol, 76, 186, 66, 0, C_TEXT, &valeos_font_16);
    lv_obj_set_style_text_align(vl, LV_TEXT_ALIGN_CENTER, 0);
    make_btn(c, "+", 150, 176, 44, 40, 0, settings_volume_cb, (void *)(intptr_t)1000);
    make_btn(c, L("Leise", "Low"), 24, 236, 120, 40, settings.volume == 25, settings_volume_cb, (void *)(intptr_t)25);
    make_btn(c, L("Mittel", "Medium"), 156, 236, 120, 40, settings.volume == 60, settings_volume_cb, (void *)(intptr_t)60);
    make_btn(c, L("Laut", "High"), 288, 236, 120, 40, settings.volume == 100, settings_volume_cb, (void *)(intptr_t)100);
    set_row_label(c, "BENACHRICHTIGUNGEN ERLAUBT", "NOTIFICATIONS ALLOWED", 296);
    make_btn(c, L("An", "On"), 24, 314, 120, 36, settings.notify_allowed, settings_notify_cb, (void *)(intptr_t)1);
    make_btn(c, L("Aus", "Off"), 156, 314, 120, 36, !settings.notify_allowed, settings_notify_cb, (void *)(intptr_t)0);
    make_label(c, L("Aus: keine neuen Benachrichtigungen und keine Einblendungen.\n"
                    "Kurzer Signalton bei neuen Benachrichtigungen (nicht bei \"Nicht stören\").\n"
                    "Lautstärke 0 ist stumm. Stumm schalten: Lautsprechersymbol in der oberen Leiste.",
                    "Off: no new notifications and no pop-ups.\n"
                    "Short tone for new notifications (not with \"Do not disturb\").\n"
                    "Volume 0 is silent. To mute: speaker symbol in the top bar."),
               24, 362, CW - 48, 0, C_MUTED, &valeos_font_14);
}

static void tab_screen(lv_obj_t *c) {
    set_row_label(c, "SPERRE NACH INAKTIVITÄT", "LOCK AFTER IDLE TIME", 96);
    make_btn(c, L("Aus", "Off"), 24, 114, 120, 40, settings.timeout_min == 0, settings_timeout_cb, (void *)(intptr_t)0);
    make_btn(c, L("1 Minute", "1 minute"), 156, 114, 140, 40, settings.timeout_min == 1, settings_timeout_cb, (void *)(intptr_t)1);
    make_btn(c, L("5 Minuten", "5 minutes"), 308, 114, 140, 40, settings.timeout_min == 5, settings_timeout_cb, (void *)(intptr_t)5);
    make_btn(c, L("15 Minuten", "15 minutes"), 460, 114, 140, 40, settings.timeout_min == 15, settings_timeout_cb, (void *)(intptr_t)15);
    set_row_label(c, "SPRACHE", "LANGUAGE", 158);
    make_btn(c, "Deutsch", 24, 176, 120, 40, settings.lang == 0, settings_lang_cb, (void *)(intptr_t)0);
    make_btn(c, "English", 156, 176, 120, 40, settings.lang == 1, settings_lang_cb, (void *)(intptr_t)1);
    make_label(c, L("Sprache: Leisten, Datum, Anmeldung, Benachrichtigungen und diese Einstellungsseiten.\n"
                    "Die Texte der Programme (Hilfe, Installer, System) bleiben vorerst deutsch.\n"
                    "Sperre: ohne Eingabe von Maus und Tastatur für diese Zeit.",
                    "Language: bars, date, sign-in, notifications and these settings pages.\n"
                    "Application texts (Help, installer, System) stay German for now.\n"
                    "Lock: no mouse or keyboard input for this time."),
               24, 238, CW - 48, 0, C_MUTED, &valeos_font_14);
}

static void tab_account(lv_obj_t *c) {
    set_row_label(c, "BENUTZERNAME", "USER NAME", 96);
    set_user_ta = settings_text_field(c, 24, 114, 280, UI_USER_MAX, 0, settings.user, L("Benutzername", "User name"));
    make_label(c, L("Wird bei der Anmeldung und in Benachrichtigungen angezeigt.",
                    "Shown at sign-in and in notifications."),
               326, 126, CW - 350, 0, C_MUTED, &valeos_font_14);
    set_row_label(c, "PASSWORT ÄNDERN", "CHANGE PASSWORD", 194);
    /* Three fields of 280 px fit a 944 px wide window (1024 px screen). */
    make_label(c, L("Aktuelles Passwort", "Current password"), 24, 214, 280, 0, C_TEXT, &valeos_font_14);
    make_label(c, L("Neues Passwort", "New password"), 326, 214, 280, 0, C_TEXT, &valeos_font_14);
    make_label(c, L("Neues Passwort wiederholen", "Repeat new password"), 628, 214, 280, 0, C_TEXT, &valeos_font_14);
    set_pw_old = settings_text_field(c, 24, 232, 280, UI_PW_MAX, 1, "", L("Aktuelles Passwort", "Current password"));
    set_pw_new = settings_text_field(c, 326, 232, 280, UI_PW_MAX, 1, "", L("Neues Passwort", "New password"));
    set_pw_rep = settings_text_field(c, 628, 232, 280, UI_PW_MAX, 1, "", L("Wiederholen", "Repeat"));
    make_btn(c, L("Passwort ändern", "Change password"), 24, 288, 220, 44, 1, settings_pw_cb, NULL);
    {
        char pwhint[96];
        snprintf(pwhint, sizeof(pwhint), L("%d bis 64 Zeichen, ohne Leerzeichen.",
                                           "%d to 64 characters, no spaces."),
                 ui_password_min_length());
        make_label(c, pwhint, 260, 302, 220, 40, C_MUTED, &valeos_font_14);
    }
    make_btn(c, L("Passwort entfernen (ohne Login)", "Remove password (no login)"),
             500, 288, CW - 524 > 200 ? CW - 524 : 200, 44, 0, settings_pw_remove_cb, NULL);
    set_pw_msg = make_label(c, "", 24, 344, CW - 48, 44, C_MUTED, &valeos_font_16);
}

static void tab_default(lv_obj_t *c) {
    make_label(c, L("Auf Standard zurücksetzen", "Reset to defaults"), 24, 100, CW - 48, 0, C_TEXT, &valeos_font_20);
    make_label(c, L("Setzt Theme, Hintergrund, Taskleiste, Uhr, Ton, Bildschirm, Sprache und Benutzername auf\n"
                    "die Werte der frischen Installation zurück. Das Anmelde-Passwort bleibt.",
                    "Resets theme, background, taskbar, clock, sound, screen, language and user name to the\n"
                    "values of a fresh installation. The login password stays."),
               24, 138, CW - 48, 0, C_MUTED, &valeos_font_14);
    if (!reset_armed) {
        make_btn(c, L("Auf Standard zurücksetzen", "Reset to defaults"), 24, 220, 340, 46, 0, settings_reset_cb, NULL);
    } else {
        make_btn(c, L("Wirklich zurücksetzen?", "Really reset?"), 24, 220, 340, 46, 1, settings_reset_cb, NULL);
        make_btn(c, L("Abbrechen", "Cancel"), 380, 220, 150, 46, 0, settings_reset_cancel_cb, NULL);
    }
}

static void settings_page(lv_obj_t *c) {
    set_user_ta = set_pw_old = set_pw_new = set_pw_rep = set_pw_msg = NULL;
    set_search_ta = NULL;
    if (settings_tab < 0 || settings_tab >= ST_COUNT) settings_tab = 0;
    static const char *const tab_de[ST_COUNT] = { "Darstellung", "Uhr & Datum", "Ton", "Bildschirm", "Konto", "Standard", "Ton & Leiste", "Netzwerk", "Store" };
    static const char *const tab_en[ST_COUNT] = { "Look", "Time & date", "Sound", "Screen", "Account", "Defaults", "Sound & taskbar", "Network", "Store" };
    make_label(c, L("Einstellungen", "Settings"), 24, 8, 220, 0, C_TEXT, &valeos_font_24);
    make_btn(c, L("Updates", "Updates"), CW - 176, 6, 152, 32, 0, update_settings_link_cb, NULL);
    {
        int sw = CW - 250 - 200;
        if (sw > 420) sw = 420;
        if (sw < 140) sw = 140;
        set_search_ta = lv_textarea_create(c);
        lv_obj_set_pos(set_search_ta, 250, 6);
        lv_obj_set_size(set_search_ta, sw, 32);
        set_style(set_search_ta, C_BG, C_LINE, 1);
        lv_obj_set_style_pad_left(set_search_ta, 10, 0);
        lv_obj_set_style_pad_top(set_search_ta, 6, 0);
        lv_obj_set_style_text_color(set_search_ta, lv_color_hex(C_TEXT), 0);
        lv_obj_set_style_text_font(set_search_ta, &valeos_font_14, 0);
        lv_obj_set_style_text_color(set_search_ta, lv_color_hex(C_MUTED), LV_PART_TEXTAREA_PLACEHOLDER);
        lv_obj_set_style_border_color(set_search_ta, lv_color_hex(C_AMBER), LV_STATE_FOCUSED);
        lv_obj_set_style_border_width(set_search_ta, 2, LV_STATE_FOCUSED);
        lv_textarea_set_one_line(set_search_ta, true);
        lv_textarea_set_max_length(set_search_ta, 40);
        lv_textarea_set_placeholder_text(set_search_ta, L("Einstellungen durchsuchen", "Search settings"));
        lv_textarea_set_text(set_search_ta, settings_search);
        lv_obj_add_event_cb(set_search_ta, settings_search_focus_cb, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(set_search_ta, settings_search_changed_cb, LV_EVENT_VALUE_CHANGED, NULL);
        if (settings_search[0] || settings_search_refocus) {
            settings_search_refocus = 0;
            kb_focus = set_search_ta;
            lv_obj_add_state(set_search_ta, LV_STATE_FOCUSED);
        }
    }
    /* 142 px tabs with a 148 px step end at 1054 px: they fit the default
     * 1152 px wide window and keep the old tab positions. On a narrower
     * window (down to 944 px on a 1024 px screen) every tab shrinks evenly. */
    int tab_step = (CW - 48) / ST_COUNT;
    int tab_w = tab_step - 6;
    if (tab_step > 148) { tab_step = 148; tab_w = 142; }
    for (int i = 0; i < ST_COUNT; i++) {
        lv_obj_t *b = make_btn(c, L(tab_de[i], tab_en[i]), 24 + i * tab_step, 44, tab_w, 32, 0, settings_tab_cb, (void *)(intptr_t)i);
        if (settings_tab == i) {
            lv_obj_set_style_border_color(b, lv_color_hex(C_AMBER), 0);
            lv_obj_set_style_border_width(b, 2, 0);
        }
    }
    lv_obj_t *sep = lv_obj_create(c);
    lv_obj_set_pos(sep, 0, 86);
    lv_obj_set_size(sep, CW, 1);
    set_style(sep, C_LINE, C_LINE, 0);
    lv_obj_clear_flag(sep, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(sep, LV_OBJ_FLAG_SCROLLABLE);
    if (settings_search[0]) {
        settings_search_results(c);
    } else {
        switch (settings_tab) {
            case ST_LOOK: tab_look(c); break;
            case ST_CLOCK: tab_clock(c); break;
            case ST_SOUND: tab_sound(c); break;
            case ST_SCREEN: tab_screen(c); break;
            case ST_ACCOUNT: tab_account(c); break;
            case ST_QUICK: tab_quick(c); break;
            case ST_NETWORK: tab_network(c); break;
            case ST_STORE: tab_store(c); break;
            default: tab_default(c); break;
        }
    }
    int fy = CH - 140;
    lv_obj_t *fsep = lv_obj_create(c);
    lv_obj_set_pos(fsep, 0, fy - 12);
    lv_obj_set_size(fsep, CW, 1);
    set_style(fsep, C_LINE, C_LINE, 0);
    lv_obj_clear_flag(fsep, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(fsep, LV_OBJ_FLAG_SCROLLABLE);
    make_label(c, settings_status, 24, fy + 14, CW - 440, 0, settings_dirty ? C_AMBER : C_MUTED, &valeos_font_14);
    make_btn(c, L("Übernehmen", "Apply"), CW - 392, fy, 180, 44, 1, settings_apply_cb, NULL);
    make_btn(c, L("Zurück", "Back"), CW - 200, fy, 176, 44, 0, settings_back_cb, NULL);
}
