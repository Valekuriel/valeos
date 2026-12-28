/* ---------- theme: wallpaper patterns, accent colour, settings page ---------- */
/* ---------- wallpaper and ambient dots ----------
 * Six flat squares drift slowly over the work area and bounce off its edges
 * (ui_anim_step in ui_logic.c). The timer only exists while the animation is
 * on and the screen is unlocked: off or locked, nothing wakes the shell, so
 * the idle wakeup rate of 0.4.5 stays intact. On: one tick every 200 ms
 * moves six tiny squares (low, calm, flat). */
#define WALL_DOT_SIZE 6
#define WALL_DOT_MS 200
static UiDot wall_dot_state[UI_ANIM_DOTS];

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
    if (theme < 0 || theme > 2) theme = 0;
    uint32_t bg = theme_bg[theme];
    if (desktop) lv_obj_set_style_bg_color(desktop, lv_color_hex(bg), 0);
    if (wallpaper) lv_obj_set_style_bg_color(wallpaper, lv_color_hex(bg), 0);
    for (int i = 0; i < wall_deco_n; i++) {
        if (!wall_deco[i]) continue;
        uint32_t c = wall_deco_kind[i] == 0 ? theme_line[theme] : theme_block[theme];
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
    int bg = settings.theme < 0 || settings.theme > 2 ? 0 : settings.theme;
    int pat = settings.pattern;
    if (pat == 1) {
        /* Streifen: broad vertical bars plus two accent edges. */
        wall_deco_add(W / 8, 0, W / 8, work_h, 1, theme_block[bg]);
        wall_deco_add(W * 5 / 8, 0, W / 16, work_h, 1, theme_block[bg]);
        wall_deco_add(W * 7 / 8, 0, W / 16, work_h, 1, theme_block[bg]);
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
            wall_deco_add(b[i].x, b[i].y, b[i].w, b[i].h, 1, theme_block[bg]);
        }
        for (int i = 0; i < 4; i++) {
            wall_deco_add(b[i].x, b[i].y, 22, 3, 2, C_AMBER);
        }
    } else if (pat == 0) {
        /* Raster: fine vertical and horizontal lines. */
        for (int i = 0; i < 7; i++) {
            wall_deco_add((i + 1) * W / 8, 0, 1, work_h, 0, theme_line[bg]);
        }
        for (int i = 0; i < 5; i++) {
            wall_deco_add(0, (i + 1) * work_h / 6, W, 1, 0, theme_line[bg]);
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
    lv_obj_set_pos(wallpaper, 0, TOP_H);
    lv_obj_set_size(wallpaper, W, H - TOP_H - TASK_H);
    set_style(wallpaper, theme_bg[0], theme_bg[0], 0);
    lv_obj_clear_flag(wallpaper, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(wallpaper, LV_OBJ_FLAG_CLICKABLE);
    wallpaper_draw();
}

static void settings_apply(void) {
    wallpaper_set(settings.theme);
    anim_set(settings.anim);
    accent_apply(settings.accent);
}


/* ---------- accent colour ---------- */
static int color_eq(uint32_t a, uint32_t b) { return (a & 0xffffffu) == (b & 0xffffffu); }

static void remap_tree(lv_obj_t *o, uint32_t old_a, uint32_t old_l, uint32_t new_a, uint32_t new_l) {
    if (!o) return;
    static const uint32_t states[6] = { LV_STATE_DEFAULT, LV_STATE_CHECKED, LV_STATE_FOCUSED,
                                        LV_STATE_HOVERED, LV_STATE_PRESSED, LV_STATE_DISABLED };
    static const uint32_t parts[2] = { LV_PART_MAIN, LV_PART_INDICATOR };
    for (int pi = 0; pi < 2; pi++) {
        for (int si = 0; si < 6; si++) {
            uint32_t sel = parts[pi] | states[si];
            lv_color_t c = lv_obj_get_style_bg_color(o, sel);
            if (color_eq(lv_color_to32(c), old_a)) lv_obj_set_style_bg_color(o, lv_color_hex(new_a), sel);
            else if (color_eq(lv_color_to32(c), old_l)) lv_obj_set_style_bg_color(o, lv_color_hex(new_l), sel);
            c = lv_obj_get_style_border_color(o, sel);
            if (color_eq(lv_color_to32(c), old_a)) lv_obj_set_style_border_color(o, lv_color_hex(new_a), sel);
            else if (color_eq(lv_color_to32(c), old_l)) lv_obj_set_style_border_color(o, lv_color_hex(new_l), sel);
            c = lv_obj_get_style_text_color(o, sel);
            if (color_eq(lv_color_to32(c), old_a)) lv_obj_set_style_text_color(o, lv_color_hex(new_a), sel);
            else if (color_eq(lv_color_to32(c), old_l)) lv_obj_set_style_text_color(o, lv_color_hex(new_l), sel);
        }
    }
    uint32_t cnt = lv_obj_get_child_cnt(o);
    for (uint32_t i = 0; i < cnt; i++) remap_tree(lv_obj_get_child(o, i), old_a, old_l, new_a, new_l);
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

static void settings_pattern_cb(lv_event_t *e) {
    settings.pattern = (int)(intptr_t)lv_event_get_user_data(e);
    if (settings.pattern < 0 || settings.pattern > 3) settings.pattern = 0;
    hover_reset();
    wallpaper_draw();
    settings_save();
    render_window(WIN_SETTINGS);
    toast_show("Hintergrundbild gespeichert.", 1);
}

static void settings_accent_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx > 7) return;
    accent_apply(accent_palette[idx]);
    settings_save();
    render_window(WIN_SETTINGS);
    char msg[80];
    snprintf(msg, sizeof(msg), "Akzentfarbe: %s.", accent_names[idx]);
    toast_show(msg, 1);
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
    settings_save();
    render_window(WIN_SETTINGS);
    toast_show("Eigene Akzentfarbe gesetzt.", 1);
}

/* ---------- settings page ---------- */
static void settings_theme_cb(lv_event_t *e) {
    settings.theme = (int)(intptr_t)lv_event_get_user_data(e);
    settings_apply();
    settings_save();
    render_window(WIN_SETTINGS);
    toast_show("Hintergrund-Ton gespeichert.", 1);
}

static void settings_clock_cb(lv_event_t *e) {
    settings.clock12 = (int)(intptr_t)lv_event_get_user_data(e);
    settings_save();
    clock_update_cb(NULL);
    render_window(WIN_SETTINGS);
    toast_show(settings.clock12 ? "Uhrzeit: 12-Stunden-Format." : "Uhrzeit: 24-Stunden-Format.", 1);
}

static void settings_anim_cb(lv_event_t *e) {
    settings.anim = (int)(intptr_t)lv_event_get_user_data(e);
    settings_apply();
    settings_save();
    render_window(WIN_SETTINGS);
    toast_show(settings.anim ? "Bewegter Hintergrund ist an." : "Bewegter Hintergrund ist aus.", 1);
}

static void settings_row_label(lv_obj_t *c, const char *txt, int y) {
    make_label(c, txt, 24, y, CW - 48, 0, C_MUTED, &valeos_font_14);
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

static void settings_page(lv_obj_t *c) {
    make_label(c, "Einstellungen", 24, 16, CW - 48, 0, C_TEXT, &valeos_font_28);
    settings_row_label(c, "HINTERGRUND-TON", 60);
    make_btn(c, "Dunkelgrau", 24, 80, 176, 40, settings.theme == 0, settings_theme_cb, (void *)(intptr_t)0);
    make_btn(c, "Anthrazit", 212, 80, 176, 40, settings.theme == 1, settings_theme_cb, (void *)(intptr_t)1);
    make_btn(c, "Warm", 400, 80, 176, 40, settings.theme == 2, settings_theme_cb, (void *)(intptr_t)2);

    settings_row_label(c, "HINTERGRUNDBILD", 136);
    make_btn(c, "Raster", 24, 156, 176, 40, settings.pattern == 0, settings_pattern_cb, (void *)(intptr_t)0);
    make_btn(c, "Streifen", 212, 156, 176, 40, settings.pattern == 1, settings_pattern_cb, (void *)(intptr_t)1);
    make_btn(c, "Blöcke", 400, 156, 176, 40, settings.pattern == 2, settings_pattern_cb, (void *)(intptr_t)2);
    make_btn(c, "Ruhig", 588, 156, 176, 40, settings.pattern == 3, settings_pattern_cb, (void *)(intptr_t)3);
    make_label(c, "Flache Muster aus Rechtecken, kein Verlauf, keine Fotos.", 780, 168, 350, 0, C_MUTED, &valeos_font_14);

    settings_row_label(c, "UHRZEIT-FORMAT", 212);
    make_btn(c, "24 Stunden", 24, 232, 176, 40, !settings.clock12, settings_clock_cb, (void *)(intptr_t)0);
    make_btn(c, "12 Stunden", 212, 232, 176, 40, settings.clock12, settings_clock_cb, (void *)(intptr_t)1);

    settings_row_label(c, "BEWEGTER HINTERGRUND", 288);
    make_btn(c, "An", 24, 308, 120, 40, settings.anim, settings_anim_cb, (void *)(intptr_t)1);
    make_btn(c, "Aus", 156, 308, 120, 40, !settings.anim, settings_anim_cb, (void *)(intptr_t)0);
    make_label(c, "Sechs langsame Punkte, die an den Rändern abprallen; aus bleibt der Desktop ruhig und die CPU schläft.",
               292, 320, CW - 330, 0, C_MUTED, &valeos_font_14);

    int active_swatch = -1;
    for (int i = 0; i < 8; i++) {
        if (color_eq(settings.accent, accent_palette[i])) active_swatch = i;
    }
    settings_row_label(c, "AKZENT", 364);
    for (int i = 0; i < 8; i++) settings_swatch(c, i, 24 + i * 44, 384);
    char act[128];
    if (active_swatch >= 0) snprintf(act, sizeof(act), "Aktiv: %s  #%06x", accent_names[active_swatch], settings.accent);
    else snprintf(act, sizeof(act), "Aktiv: Eigene Farbe  #%06x", settings.accent);
    make_label(c, act, 396, 394, 420, 0, C_TEXT, &valeos_font_16);

    make_label(c, "Eigene Farbe", 24, 442, 130, 0, C_TEXT, &valeos_font_14);
    settings_channel(c, 0, 160, 432);
    settings_channel(c, 1, 320, 432);
    settings_channel(c, 2, 480, 432);
    lv_obj_t *pv = lv_obj_create(c);
    lv_obj_set_pos(pv, 630, 432);
    lv_obj_set_size(pv, 32, 32);
    set_style(pv, C_AMBER, C_LINE, 1);
    lv_obj_clear_flag(pv, LV_OBJ_FLAG_CLICKABLE);
    char hex[32];
    snprintf(hex, sizeof(hex), "#%06x", settings.accent);
    make_label(c, hex, 674, 440, 160, 0, C_TEXT, &valeos_font_16);

    make_label(c, "Alles gilt sofort und wird unter /etc/valeos/settings.conf gespeichert (sonst /run).",
               24, 490, CW - 48, 0, C_MUTED, &valeos_font_14);
    make_label(c, "Bernstein #d9a441 ist Standard. Eigene Farben werden fuer dunkle Schrift hell genug gehalten.",
               24, 514, CW - 48, 0, C_MUTED, &valeos_font_14);
}

