/* ---------- shell extras: settings, wallpaper, icons, lock, context, toast, keyboard ---------- */
static lv_obj_t *wallpaper, *wall_dots[6], *wall_deco[64];
static int wall_deco_n = 0, wall_deco_kind[64];
static lv_timer_t *anim_timer;
static lv_obj_t *lock_overlay;
static lv_obj_t *desk_icons[5];
static int lock_active_flag = 0;
static int meta_down = 0, alt_down = 0, meta_combo = 0;
static int anim_tick = 0;

static const uint32_t accent_palette[8] = {
    0xd9a441, 0xc4553d, 0x8fa36a, 0x6f9fc8, 0xa58ac9, 0xd98a41, 0x59b3a6, 0xc9c2b6
};
static const char *const accent_names[8] = {
    "Bernstein", "Rot", "Grün", "Blau", "Violett", "Orange", "Türkis", "Grau"
};

/* Login password file; the host harness can point it at a temporary file. */
static const char *login_conf_path(void) {
    const char *ov = getenv("VALEOS_LOGIN_CONF");
    return (ov && ov[0]) ? ov : "/etc/valeos/login.conf";
}

/* ---------- settings persistence ---------- */
/* Candidate settings files, read and written in this order. The last two are
 * fallbacks for a read-only /etc (live session, tests). */
static const char *const settings_files[3] = {
    "/etc/valeos/settings.conf", "/run/valeos/settings.conf", "/tmp/valeos-settings.conf"
};

/* 1 when path can be written: an existing file must be writable, a missing
 * file needs a writable directory. Never creates or truncates the file. */
static int settings_can_write(const char *path) {
    if (access(path, F_OK) == 0) return access(path, W_OK) == 0;
    char dir[256];
    snprintf(dir, sizeof(dir), "%s", path);
    char *slash = strrchr(dir, '/');
    if (!slash) return 0;
    *slash = 0;
    return access(dir[0] ? dir : "/", W_OK) == 0;
}

/* First file settings_save() can write, NULL when there is none. */
static const char *settings_write_path(void) {
    for (int i = 0; i < 3; i++)
        if (settings_can_write(settings_files[i])) return settings_files[i];
    return NULL;
}

/* The file settings_load() reads: the writable file when it already exists,
 * so a fallback copy in /run or /tmp is not shadowed by an older read-only
 * /etc file; otherwise the first file that exists. */
static const char *settings_read_path(void) {
    const char *w = settings_write_path();
    if (w && access(w, F_OK) == 0) return w;
    for (int i = 0; i < 3; i++) {
        FILE *f = fopen(settings_files[i], "r");
        if (f) { fclose(f); return settings_files[i]; }
    }
    return NULL;
}

/* ---------- window geometry (0.1.0-beta.14) ---------- */
/* Size and position are remembered per program in settings.conf as
 * win_<name>=x,y,w,h,max. The saved rectangle is used on the first open of a
 * program after the shell starts; a later open in the same session uses the
 * default rectangle again, so a closed window does not drift. */
static UiWinGeom saved_geoms[WIN_COUNT];
static int geom_restored[WIN_COUNT];
static const char *const win_geom_keys[WIN_COUNT] = {
    "install", "system", "store", "settings", "help", "net", "files", "files2", "tasks", "notes", "update"
};

static void geom_load_lines(const char *text) {
    const char *p = text;
    while (p && *p) {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        if (len > 4 && len < 64 && strncmp(p, "win_", 4) == 0) {
            char line[64];
            memcpy(line, p, len);
            line[len] = 0;
            char *eq = strchr(line, '=');
            if (eq) {
                *eq = 0;
                for (int id = 0; id < WIN_COUNT; id++) {
                    if (strcmp(line + 4, win_geom_keys[id]) == 0) {
                        ui_geom_parse(eq + 1, &saved_geoms[id]);
                        break;
                    }
                }
            }
        }
        if (!eol) break;
        p = eol + 1;
    }
}

/* Saved geometry for the first open of this program in this session; returns
 * 1 when the window opens maximized. Returns 0 with r->w = 0 when there is
 * no saved rectangle. */
static int window_geom_load(int id, UiRect *r) {
    if (r) memset(r, 0, sizeof(*r));
    if (!r || id < 0 || id >= WIN_COUNT) return 0;
    if (geom_restored[id] || !saved_geoms[id].valid) return 0;
    geom_restored[id] = 1;
    UiWinGeom g = saved_geoms[id];
    ui_geom_fit(&g, W, H, WORK_TOP, settings.taskbar_top ? 0 : TASK_H);
    r->x = g.x;
    r->y = g.y;
    r->w = g.w;
    r->h = g.h;
    return g.maximized ? 1 : 0;
}

static void settings_load(void) {
    ui_settings_default(&settings);
    memset(saved_geoms, 0, sizeof(saved_geoms));
    memset(geom_restored, 0, sizeof(geom_restored));
    const char *p = settings_read_path();
    if (p) {
        FILE *f = fopen(p, "r");
        if (f) {
            char buf[1024] = {0};
            size_t n = fread(buf, 1, sizeof(buf) - 1, f);
            fclose(f);
            buf[n] = 0;
            ui_settings_parse(buf, &settings);
            if (settings.theme < 0 || settings.theme > 2) settings.theme = 0;
            geom_load_lines(buf);
        }
    }
    if (settings.taskbar_size < 0 || settings.taskbar_size > 2) settings.taskbar_size = 1;
    settings.muted = settings.muted ? 1 : 0;
    settings.net_on = settings.net_on ? 1 : 0;
    saved_settings = settings;
}

/* Write the applied settings and the saved window rectangles to a temp file
 * and rename it over the settings file, so a failed write never truncates the
 * old file (0.1.0-beta.14). announce = 1 logs "settings saved to ...". */
static int settings_write(int announce) {
    const char *p = settings_write_path();
    if (!p) return -1;
    char buf[1024];
    ui_settings_format(&saved_settings, buf, sizeof(buf));
    size_t n = strlen(buf);
    for (int id = 0; id < WIN_COUNT && n + 64 < sizeof(buf); id++) {
        char val[40];
        if (!saved_geoms[id].valid || ui_geom_format(&saved_geoms[id], val, sizeof(val)) <= 0) continue;
        n += (size_t)snprintf(buf + n, sizeof(buf) - n, "win_%s=%s\n", win_geom_keys[id], val);
    }
    char tmp[300];
    snprintf(tmp, sizeof(tmp), "%s.tmp", p);
    FILE *f = fopen(tmp, "w");
    if (!f) return -1;
    size_t len = strlen(buf);
    size_t w = fwrite(buf, 1, len, f);
    int bad = w != len;
    if (fclose(f) != 0) bad = 1;
    if (!bad && rename(tmp, p) != 0) bad = 1;
    if (bad) {
        unlink(tmp);
        return -1;
    }
    if (announce) {
        fprintf(stderr, "valeos: settings saved to %s theme=%d taskbar_size=%d notify=%d volume=%d muted=%d net=%d\n", p,
                saved_settings.theme, saved_settings.taskbar_size, saved_settings.notify_allowed,
                saved_settings.volume, saved_settings.muted, saved_settings.net_on);
        fflush(stderr);
    }
    return 0;
}

/* Write the applied (saved) settings. Returns 0 on success, -1 when no file
 * could be written (the caller reports the file access error). */
static int settings_save(void) {
    return settings_write(1);
}

/* Remember the current rectangle of an open window (the restored rectangle
 * when it is maximized or snapped) and write settings.conf quietly. Windows
 * that are not open keep their last saved geometry. */
static void window_geom_store(int id) {
    if (id < 0 || id >= WIN_COUNT || !wm.w[id].exists) return;
    UiWinState *s = &wm.w[id];
    UiRect r = (s->maximized || s->snap != 0) ? s->restore : s->cur;
    if (r.w <= 0 || r.h <= 0) return;
    UiWinGeom *g = &saved_geoms[id];
    g->valid = 1;
    g->x = r.x;
    g->y = r.y;
    g->w = r.w;
    g->h = r.h;
    g->maximized = s->maximized ? 1 : 0;
    geom_restored[id] = 1;   /* already open in this session */
    settings_write(0);
}

/* Place bars, wallpaper, desktop icons, start menu and open windows for the
 * current taskbar position (bottom or top). */
static void chrome_layout_apply(void) {
    int work_y, work_h;
    ui_work_area(H, settings.taskbar_top, TOP_H, TASK_H, &work_y, &work_h);
    taskbar_apply_size();
    if (topbar) lv_obj_set_pos(topbar, 0, settings.taskbar_top ? TASK_H : 0);
    if (taskbar) lv_obj_set_pos(taskbar, 0, TASK_Y);
    if (wallpaper) {
        lv_obj_set_pos(wallpaper, 0, work_y);
        lv_obj_set_size(wallpaper, W, work_h);
    }
    for (int i = 0; i < 5; i++) {
        if (desk_icons[i]) lv_obj_set_pos(desk_icons[i], 16, work_y + 18 + i * 92);
    }
    if (start_menu) {
        lv_obj_set_pos(start_menu, 0, work_y);
        lv_obj_set_size(start_menu, START_W, work_h);
    }
    preview_hide();
    for (int id = 0; id < WIN_COUNT; id++) {
        if (!wm.w[id].exists || id == WIN_SETTINGS) continue;
        if (wm.w[id].maximized) ui_wm_snap(&wm, id, UI_SNAP_MAX, W, H, WORK_TOP, TASK_H);
        else if (wm.w[id].snap != 0) ui_wm_snap(&wm, id, wm.w[id].snap, W, H, WORK_TOP, TASK_H);
        else ui_clamp_window(&wm.w[id].cur.x, &wm.w[id].cur.y, wm.w[id].cur.w, wm.w[id].cur.h, W, H, WORK_TOP, TASK_H);
        wm_apply_rect(id);
        if (!wm.w[id].minimized) render_window(id);
    }
    if (notif_is_open) {
        notif_close();
        notif_toggle();
    }
    if (quick_is_open) {
        quick_close();
        quick_build();
    }
    if (cal_is_open) {
        cal_close();
        cal_build();
    }
    update_chrome();
}

#include "ui_theme.inc"
/* ---------- simple app icons drawn from flat rectangles ---------- */
static lv_obj_t *icon_part(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    set_style(o, color, color, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *make_app_icon_obj(lv_obj_t *parent, int app, int x, int y, int size, uint32_t color) {
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_pos(box, x, y);
    lv_obj_set_size(box, size, size);
    set_style(box, color, color, 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    int s = size;
    switch (app) {
        case APP_INSTALL:
            icon_part(box, s / 2 - 2, 2, 4, s - 10, color);
            icon_part(box, s / 2 - 8, s - 9, 16, 3, color);
            break;
        case APP_DISKS:
            for (int i = 0; i < 3; i++) icon_part(box, 3, 4 + i * (s / 3), s - 6, s / 5, color);
            break;
        case APP_SYSTEM: {
            lv_obj_t *o = icon_part(box, 2, 2, s - 4, s - 10, color);
            lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(o, 2, 0);
            icon_part(box, s / 2 - 1, s - 8, 2, 5, color);
            icon_part(box, s / 2 - 5, s - 3, 10, 2, color);
            break;
        }
        case APP_SETTINGS:
            for (int i = 0; i < 3; i++) {
                int yy = 5 + i * (s / 4);
                icon_part(box, 2, yy, s - 4, 2, color);
                icon_part(box, 5 + ((i * 7 + 2) % (s - 12)), yy - 3, 4, 8, color);
            }
            break;
        case APP_NET:
            icon_part(box, 2, s / 2 - 1, s - 4, 2, color);
            icon_part(box, 2, 3, 2, s - 6, color);
            icon_part(box, s - 4, 3, 2, s - 6, color);
            icon_part(box, s / 2 - 2, s - 7, 4, 4, color);
            break;
        case APP_STORE:
            for (int i = 0; i < 2; i++)
                for (int j = 0; j < 2; j++)
                    icon_part(box, 4 + j * (s / 2 - 2), 4 + i * (s / 2 - 2), s / 2 - 6, s / 2 - 6, color);
            break;
        case APP_HELP: {
            lv_obj_t *l = lv_label_create(box);
            lv_label_set_text(l, "?");
            lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
            lv_obj_set_style_text_font(l, &valeos_font_24, 0);
            lv_obj_center(l);
            break;
        }
        case APP_FILES:
            icon_part(box, 2, 6, s - 4, s - 10, color);
            icon_part(box, 2, 2, s / 2 - 1, 5, color);
            break;
        case APP_NOTES: {
            /* A sheet of paper with three text lines. */
            lv_obj_t *pg = icon_part(box, 5, 2, s - 10, s - 4, color);
            lv_obj_set_style_bg_opa(pg, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(pg, 2, 0);
            icon_part(box, 8, 7, s - 16, 2, color);
            icon_part(box, 8, 11, s - 16, 2, color);
            icon_part(box, 8, 15, (s - 16) * 2 / 3, 2, color);
            break;
        }
        case APP_LOCK:
            icon_part(box, 5, 2, 3, 9, color);
            icon_part(box, s - 8, 2, 3, 9, color);
            icon_part(box, 5, 2, s - 10, 3, color);
            icon_part(box, 3, 11, s - 6, s - 14, color);
            break;
        case APP_LOCK + 1:
        default:
            break;
    }
    return box;
}

static void make_app_icon(lv_obj_t *parent, int app, int x, int y, int size, uint32_t color) {
    (void)make_app_icon_obj(parent, app, x, y, size, color);
}

/* Recolor the flat parts of an icon drawn by make_app_icon_obj. */
static void icon_recolor(lv_obj_t *box, uint32_t color) {
    if (!box) return;
    uint32_t n = lv_obj_get_child_cnt(box);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(box, i);
        if (lv_obj_check_type(c, &lv_label_class)) {
            lv_obj_set_style_text_color(c, lv_color_hex(color), 0);
        } else {
            lv_obj_set_style_bg_color(c, lv_color_hex(color), 0);
            lv_obj_set_style_border_color(c, lv_color_hex(color), 0);
        }
    }
}

/* ---------- desktop icons ---------- */
static void desktop_icon_cb(lv_event_t *e) {
    int app = (int)(intptr_t)lv_event_get_user_data(e);
    context_close();
    if (start_open) start_menu_set_open(0);
    open_app(app);
}

static void desktop_icons_build(void) {
    static const int apps[5] = { APP_INSTALL, APP_SYSTEM, APP_SETTINGS, APP_LOCK, APP_FILES };
    static const char *labels[5] = { "Installieren", "System", "Einstellungen", "Sperren", "Dateien" };
    for (int i = 0; i < 5; i++) {
        lv_obj_t *b = lv_btn_create(desktop);
        desk_icons[i] = b;
        lv_obj_set_pos(b, 16, WORK_TOP + 18 + i * 92);
        lv_obj_set_size(b, 116, 82);
        style_button(b, C_BG, C_BG, C_HOVER);
        lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_opa(b, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_STATE_HOVERED);
        lv_obj_set_style_border_opa(b, LV_OPA_COVER, LV_STATE_HOVERED);
        make_app_icon(b, apps[i], 42, 8, 32, C_AMBER);
        lv_obj_t *l = make_label(b, labels[i], 0, 52, 116, 0, C_TEXT, &valeos_font_14);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_add_event_cb(b, desktop_icon_cb, LV_EVENT_CLICKED, (void *)(intptr_t)apps[i]);
    }
}

/* ---------- help page ---------- */
static void help_page(lv_obj_t *c) {
    make_label(c, "Hilfe und Tastenkürzel", 24, 18, CW - 48, 0, C_TEXT, &valeos_font_28);
    make_label(c,
               "Maus:\n"
               "  Start-Knopf oder Kachel öffnet Programme.  Rechte Maustaste öffnet das Kontextmenü.\n"
               "  Titelleiste ziehen verschiebt ein Fenster.  An den linken/rechten/oberen Rand ziehen dockt es an.\n"
               "  Ecke unten rechts oder ein Rand ziehen ändert die Größe.  Doppelklick auf die Titelleiste maximiert.\n"
               "  Aufgabenleiste: Klick holt das Fenster nach vorn, noch einmal klickt minimiert.  Rechte Maustaste öffnet das Fenstermenü.\n\n"
               "Tastatur:\n"
               "  Super                         Startmenü öffnen und schließen\n"
               "  Pfeiltasten, Enter           Kacheln im Startmenü wählen und öffnen\n"
               "  Tippen im Startmenü           Suche nach Programmen und Einstellungen;  Enter startet den ersten Treffer\n"
               "  Rechnen im Startmenü          z. B. 12*7 oder (2+3)^2;  Enter kopiert das Ergebnis in die Zwischenablage\n"
               "  Strg+C / Strg+X / Strg+V      Text kopieren / ausschneiden / einfügen (nicht in Passwortfeldern)\n"
               "  Strg+S / Strg+N               Notizen speichern / neue Notiz (im Notizen-Fenster)\n"
               "  Strg+F                        In Dateien und Notizen: Suchfeld fokussieren\n"
               "  Super + Pfeil links/rechts    Fenster links/rechts andocken\n"
               "  Super + Pfeil oben/unten      Maximieren / Minimieren\n"
               "  Super + L                     Bildschirm sperren\n"
               "  Druck (Print)                 Bildschirmfoto nach ~/Bilder/Bildschirmfoto-....ppm speichern\n"
               "  Alt + Tab halten und Tab      Übersicht aller Fenster;  loslassen wechselt, Esc bricht ab\n"
               "  Alt + F4                      Aktives Fenster schließen\n"
               "  Enter / Leertaste             Fokussierten Knopf auslösen;  Esc Fokus/Menü schließen\n"
               "  Strg + Z                      In Dateien: letztes Verschieben, Kopieren oder Löschen in den Papierkorb rückgängig machen\n"
               "  Strg + A                      In Dateien: alle Einträge auswählen\n"
               "  Neue Datei                    In Dateien: leere Textdatei im aktuellen Ordner anlegen\n"
               "  Pfeil hoch/runter, Pos1/Ende   In Dateien: Zeile in der Liste wählen;  Umschalt+Pfeil wählt den Bereich\n"
               "  Enter                         In Dateien: gewählte Datei oder gewählten Ordner öffnen\n"
               "  Entf                          In Dateien: Auswahl in den Papierkorb verschieben (mit Rückfrage, Strg+Z holt zurück)\n"
               "  Menütaste / Umschalt + F10     In Dateien: Kontextmenü öffnen;  Pfeile wählen, Enter führt aus, Esc schließt\n"
               "  Papierkorb                    In Dateien: Papierkorb leeren, Endgültig löschen je Eintrag (jeweils mit Rückfrage)\n\n"
               "Sperrbildschirm: Das Passwort der Installation entsperrt (im Live-System: valeos).\n"
               "  Enter bestätigt; Esc und Klick auf den Hintergrund heben die Sperre nicht auf.",
               24, 68, CW - 48, CH - 92, C_TEXT, &valeos_font_14);
}

/* Lock and login screen: see ui_login.inc, included from ui.c after this file. */

/* ---------- desktop context menu ---------- */
static void ctx_consume_cb(lv_event_t *e) { (void)e; }

static void ctx_backdrop_cb(lv_event_t *e) {
    (void)e;
    context_close();
}

/* Actions used by the desktop context menu and the window (taskbar) menu. */
enum {
    CTX_SETTINGS, CTX_START, CTX_LOCK, CTX_CLOSE, CTX_HELP, CTX_MINALL, CTX_SHOT,
    CTX_WIN_OPEN = 10, CTX_WIN_MIN, CTX_WIN_MAX, CTX_WIN_RESTORE, CTX_WIN_CLOSE,
    CTX_TB_TASKS = 16, CTX_TB_SETTINGS, CTX_TB_HINT
};
static void ctx_run(int action, int wid) {
    context_close();
    if (action == CTX_SETTINGS) open_app(APP_SETTINGS);
    else if (action == CTX_START) start_menu_set_open(1);
    else if (action == CTX_LOCK) lock_show();
    else if (action == CTX_CLOSE) { if (wm.active >= 0) close_window(wm.active); }
    else if (action == CTX_HELP) open_app(APP_HELP);
    else if (action == CTX_MINALL) {
        ui_wm_minimize_all(&wm);
        hover_reset();
        preview_hide();
        windows_sync();
        update_focus_for_input();
    } else if (action == CTX_WIN_OPEN || action == CTX_WIN_RESTORE) {
        focus_window(wid);
        if (wm.w[WIN_TASKS].exists) render_window(WIN_TASKS);
    }
    else if (action == CTX_WIN_MIN) window_minimize(wid);
    else if (action == CTX_WIN_MAX) {
        if (wid >= 0 && wid < WIN_COUNT && wm.w[wid].exists) {
            fprintf(stderr, "valeos: win ctx max id=%d on=%d\n", wid,
                    !(wm.w[wid].maximized || wm.w[wid].snap != 0));
            fflush(stderr);
            window_snap(wid, (wm.w[wid].maximized || wm.w[wid].snap != 0) ? UI_SNAP_NONE : UI_SNAP_MAX);
        }
    }
    else if (action == CTX_WIN_CLOSE) close_window(wid);
    else if (action == CTX_TB_TASKS) open_task_manager();
    else if (action == CTX_TB_SETTINGS) {
        settings_tab = ST_LOOK;
        open_app(APP_SETTINGS);
        fprintf(stderr, "valeos: taskbar settings\n");
        fflush(stderr);
    }
    else if (action == CTX_TB_HINT) {
        start_open_edit();
        fprintf(stderr, "valeos: taskbar customise\n");
        fflush(stderr);
    }
    else if (action == CTX_SHOT) take_screenshot();
    /* Settings, network and start search menus (0.1.0-beta.8). */
    else if (action == CTX_SET_APPLY) settings_apply_cb(NULL);
    else if (action == CTX_SET_REVERT) settings_back_cb(NULL);
    else if (action == CTX_SET_CLOSE || action == CTX_NET_CLOSE) close_window(wid);
    else if (action == CTX_NET_REFRESH) render_window(WIN_NET);
    else if (action == CTX_SEARCH_OPEN) {
        /* Only open something that exists: the selected hit, else the first hit
         * of a non-empty query. No hits or no selection: the menu just closes. */
        if (start_sel >= 0 && start_sel < start_visible_n) start_activate_item(start_visible[start_sel]);
        else if (start_searching() && start_visible_n > 0) start_activate_item(start_visible[0]);
    } else if (action == CTX_SEARCH_CLEAR) {
        if (search_ta) lv_textarea_set_text(search_ta, "");
        start_update_filter();
        if (start_open) kb_focus = search_ta;
    }
    else if (action >= CTX_FILE_BASE && action <= CTX_FILE_NEWFILE && wid >= 0) files_ctx_action(action, wid);
}

static void ctx_item_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= ctx_n) { context_close(); return; }
    ctx_run(ctx_actions[idx], ctx_win_id);
}

/* Highlight the item selected with the keyboard in the open context menu. */
static void ctx_highlight(void) {
    if (!ctx_menu) return;
    for (int i = 0; i < ctx_n; i++) {
        lv_obj_t *b = lv_obj_get_child(ctx_menu, (uint32_t)i);
        if (!b) continue;
        int on = i == ctx_sel;
        lv_obj_set_style_bg_color(b, lv_color_hex(on ? PAL_ROW_SEL : C_PANEL), 0);
        lv_obj_set_style_border_color(b, lv_color_hex(on ? C_AMBER : C_PANEL), 0);
        lv_obj_set_style_border_width(b, on ? 2 : 1, 0);
    }
}

/* Keyboard in the open context menu (0.1.0-beta.7): arrows and Pos1/Ende move
 * the highlight, Enter runs the item, Esc is handled by the caller. */
static int ctx_key(uint32_t code) {
    if (ctx_n < 1) return 0;
    if (code == KEY_UP || code == KEY_DOWN) {
        if (ctx_sel < 0 || ctx_sel >= ctx_n) ctx_sel = code == KEY_UP ? ctx_n - 1 : 0;
        else ctx_sel = (ctx_sel + (code == KEY_UP ? -1 : 1) + ctx_n) % ctx_n;
        ctx_highlight();
        return 1;
    }
    if (code == KEY_HOME) { ctx_sel = 0; ctx_highlight(); return 1; }
    if (code == KEY_END) { ctx_sel = ctx_n - 1; ctx_highlight(); return 1; }
    if (code == KEY_ENTER || code == KEY_KPENTER) {
        if (ctx_sel < 0 || ctx_sel >= ctx_n) return 0;
        int act = ctx_actions[ctx_sel];
        int wid = ctx_win_id;
        fprintf(stderr, "valeos: ctx key run item=%d\n", ctx_sel);
        fflush(stderr);
        ctx_run(act, wid);
        return 1;
    }
    return 0;
}

static void context_close(void) {
    ctx_n = 0;
    ctx_sel = -1;
    if (!ctx_backdrop) { ctx_win_id = -1; return; }
    lv_obj_del(ctx_backdrop);
    ctx_backdrop = NULL;
    ctx_menu = NULL;
    context_is_open = 0;
    ctx_win_id = -1;
    focus_clear();
    update_chrome();
    /* Give the keyboard focus back to the text field that opened the menu
     * (Files search field, start search); no-op elsewhere. */
    update_focus_for_input();
}

/* Build a floating menu with the given actions at (x, y), clamped to the work area. */
static void context_popup(int x, int y, const int *actions, const char **labels, int n) {
    ctx_backdrop = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(ctx_backdrop, 0, 0);
    lv_obj_set_size(ctx_backdrop, W, H);
    set_style(ctx_backdrop, C_BG, C_BG, 0);
    lv_obj_set_style_bg_opa(ctx_backdrop, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ctx_backdrop, 0, 0);
    lv_obj_clear_flag(ctx_backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ctx_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(ctx_backdrop, ctx_backdrop_cb, LV_EVENT_CLICKED, NULL);

    if (n > CTX_MAX_ITEMS) n = CTX_MAX_ITEMS;
    int mw = 248, mh = 8 + n * 42;
    int mx = x, my = y;
    /* Keep the menu fully on screen also in narrow windows (0.1.0-beta.8).
     * With the taskbar at the top the bottom limit is the screen edge. */
    int bottom = settings.taskbar_top ? H : TASK_Y;
    ui_ctx_place(x, y, mw, mh, W, bottom, WORK_TOP, &mx, &my);
    fprintf(stderr, "valeos: ctx popup n=%d x=%d y=%d w=%d h=%d right=%d bottom=%d\n",
            n, mx, my, mw, mh, mx + mw, my + mh);
    fflush(stderr);
    ctx_menu = lv_obj_create(ctx_backdrop);
    lv_obj_set_pos(ctx_menu, mx, my);
    lv_obj_set_size(ctx_menu, mw, mh);
    set_style(ctx_menu, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(ctx_menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ctx_menu, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(ctx_menu, ctx_consume_cb, LV_EVENT_CLICKED, NULL);
    if (n > CTX_MAX_ITEMS) n = CTX_MAX_ITEMS;
    ctx_n = n;
    ctx_sel = n > 0 ? 0 : -1;
    for (int i = 0; i < n; i++) {
        ctx_actions[i] = actions[i];
        lv_obj_t *b = lv_btn_create(ctx_menu);
        lv_obj_set_pos(b, 4, 4 + i * 42);
        lv_obj_set_size(b, mw - 8, 38);
        style_button(b, C_PANEL, C_PANEL, C_HOVER);
        lv_obj_t *l = make_label(b, labels[i], 12, 10, mw - 32, 0, C_TEXT, &valeos_font_16);
        (void)l;
        lv_obj_add_event_cb(b, ctx_item_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }
    ctx_highlight();
    context_is_open = 1;
    lv_obj_move_foreground(ctx_backdrop);
    update_chrome();
}

/* Context menu of the Settings and Network windows (0.1.0-beta.8). The same
 * menu is opened by right click and by the menu key / Shift+F10; the menu
 * anchor sits near the right edge of the window so the clamping is visible
 * when a narrow window stands at the screen edge. */
static void window_ctx_popup(int id, int px, int py) {
    if (context_is_open) context_close();
    ctx_win_id = id;
    if (id == WIN_SETTINGS) {
        const int acts[3] = { CTX_SET_APPLY, CTX_SET_REVERT, CTX_SET_CLOSE };
        const char *labs[3] = { "Übernehmen", "Vorschau verwerfen", "Schließen" };
        context_popup(px, py, acts, labs, 3);
    } else {
        const int acts[2] = { CTX_NET_REFRESH, CTX_NET_CLOSE };
        const char *labs[2] = { "Aktualisieren", "Schließen" };
        context_popup(px, py, acts, labs, 2);
    }
}

static int window_ctx_keyboard(void) {
    if (start_open || lock_is_active() || context_is_open) return 0;
    int id = wm.active;
    if (id != WIN_SETTINGS && id != WIN_NET) return 0;
    if (!wm.w[id].exists || wm.w[id].minimized || !wins[id].content) return 0;
    if (kb_focus && lv_obj_is_valid(kb_focus)) {
        /* A focused text field would swallow the menu key; Settings text
         * fields take no physical typing, so drop the focus and open the menu. */
        lv_obj_clear_state(kb_focus, LV_STATE_FOCUSED);
        kb_focus = NULL;
    }
    UiRect r = wm.w[id].cur;
    window_ctx_popup(id, r.x + r.w - 200, r.y + TITLE_H + 8);
    fprintf(stderr, "valeos: win ctx key win=%d items=%d\n", id, id == WIN_SETTINGS ? 3 : 2);
    fflush(stderr);
    return 1;
}

static int window_right_click(int px, int py) {
    int id = ui_wm_top_at(&wm, px, py);
    if (id != WIN_SETTINGS && id != WIN_NET) return 0;
    if (!wins[id].content) return 0;
    UiRect r = wm.w[id].cur;
    if (py < r.y + TITLE_H) return 0;
    if (wm.active != id) focus_window(id);
    window_ctx_popup(id, px, py);
    fprintf(stderr, "valeos: win ctx click win=%d items=%d\n", id, id == WIN_SETTINGS ? 3 : 2);
    fflush(stderr);
    return 1;
}

/* Taskbar button under the pointer, or -1. */
static int taskbar_hit(int px, int py) {
    if (settings.taskbar_top ? (py >= TASK_H) : (py < TASK_Y)) return -1;
    for (int id = 0; id < WIN_COUNT; id++) {
        AppWin *w = &wins[id];
        if (!wm.w[id].exists || !w->task_btn) continue;
        if (lv_obj_has_flag(w->task_btn, LV_OBJ_FLAG_HIDDEN)) continue;
        int bx = lv_obj_get_x(w->task_btn), by = TASK_Y + lv_obj_get_y(w->task_btn);
        int bw = lv_obj_get_width(w->task_btn), bh = lv_obj_get_height(w->task_btn);
        if (px >= bx && px < bx + bw && py >= by && py < by + bh) return id;
    }
    return -1;
}

static void context_open(int x, int y) {
    if (lock_is_active()) return;
    if (notif_is_open) notif_close();
    top_panels_close();
    if (ctx_backdrop) {
        lv_obj_del(ctx_backdrop);
        ctx_backdrop = NULL;
        ctx_menu = NULL;
        context_is_open = 0;
    }
    if (start_open) start_menu_set_open(0);
    preview_hide();
    focus_clear();
    int tid = taskbar_hit(x, y);
    if (tid >= 0 && wm.w[tid].exists) {
        ctx_win_id = tid;
        const int actions[4] = { CTX_WIN_OPEN, CTX_WIN_MIN, CTX_WIN_MAX, CTX_WIN_CLOSE };
        const char *labels[4] = { "Öffnen", "Minimieren", "Maximieren", "Schließen" };
        context_popup(x, y, actions, labels, 4);
        return;
    }
    /* Free taskbar area: task manager, taskbar settings, pin hint. */
    int in_taskbar = settings.taskbar_top ? (y < TASK_H) : (y >= TASK_Y);
    if (in_taskbar) {
        ctx_win_id = -1;
        const int actions[3] = { CTX_TB_TASKS, CTX_TB_SETTINGS, CTX_TB_HINT };
        const char *labels[3] = { "Task-Manager öffnen", "Taskleisten-Einstellungen", "Startmenü anpassen" };
        context_popup(x, y, actions, labels, 3);
        return;
    }
    ctx_win_id = -1;
    int actions[7];
    const char *labels[7];
    int n = 0;
    actions[n] = CTX_SETTINGS; labels[n++] = "Einstellungen";
    actions[n] = CTX_START; labels[n++] = "Startmenü öffnen";
    actions[n] = CTX_HELP; labels[n++] = "Hilfe und Shortcuts";
    actions[n] = CTX_LOCK; labels[n++] = "Bildschirm sperren";
    if (wm.active >= 0 && wm.w[wm.active].exists) { actions[n] = CTX_CLOSE; labels[n++] = "Aktives Fenster schließen"; }
    actions[n] = CTX_MINALL; labels[n++] = "Alle Fenster minimieren";
    actions[n] = CTX_SHOT; labels[n++] = "Bildschirmfoto speichern";
    context_popup(x, y, actions, labels, n);
}

/* Toasts and the notification centre live in ui_notify.inc. */

/* ---------- focus and keyboard navigation ---------- */
static int obj_visible_chain(lv_obj_t *o) {
    while (o) {
        if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return 0;
        o = lv_obj_get_parent(o);
    }
    return 1;
}

static void focus_clear(void) {
    if (key_focus) lv_obj_clear_state(key_focus, LV_STATE_FOCUSED);
    key_focus = NULL;
}

static void focus_set(lv_obj_t *o) {
    if (key_focus == o) return;
    if (key_focus) lv_obj_clear_state(key_focus, LV_STATE_FOCUSED);
    key_focus = o;
    if (key_focus) {
        lv_obj_add_state(key_focus, LV_STATE_FOCUSED);
        lv_obj_scroll_to_view(key_focus, LV_ANIM_OFF);
    }
    if (o && lv_obj_check_type(o, &lv_textarea_class)) kb_focus = o;
    else update_focus_for_input();
}

static void focus_collect(lv_obj_t *root, lv_obj_t **list, int *n, int max) {
    if (!root || !obj_visible_chain(root)) return;
    if (lv_obj_check_type(root, &lv_btn_class) || lv_obj_check_type(root, &lv_textarea_class)) {
        if (!lv_obj_has_state(root, LV_STATE_DISABLED) && lv_obj_has_flag(root, LV_OBJ_FLAG_CLICKABLE)) {
            if (*n < max) list[(*n)++] = root;
        }
    }
    uint32_t cnt = lv_obj_get_child_cnt(root);
    for (uint32_t i = 0; i < cnt; i++) focus_collect(lv_obj_get_child(root, i), list, n, max);
}

static void focus_next(int dir) {
    lv_obj_t *list[128];
    int n = 0;
    if (lock_is_active()) {
        if (lock_overlay) focus_collect(lock_overlay, list, &n, 128);
    } else if (context_is_open && ctx_menu) {
        focus_collect(ctx_menu, list, &n, 128);
    } else if (start_open && start_menu) {
        focus_collect(start_menu, list, &n, 128);
    } else {
        focus_collect(lv_layer_top(), list, &n, 128);
        if (wm.active >= 0 && wm.w[wm.active].exists && !wm.w[wm.active].minimized)
            focus_collect(wins[wm.active].win, list, &n, 128);
        else focus_collect(desktop, list, &n, 128);
    }
    if (n == 0) return;
    int cur = -1;
    for (int i = 0; i < n; i++) if (list[i] == key_focus) { cur = i; break; }
    int next;
    if (cur < 0) next = dir > 0 ? 0 : n - 1;
    else next = (cur + dir + n) % n;
    focus_set(list[next]);
}

static void cycle_windows(void) {
    if (wm.active < 0) return;
    int start = wm.active;
    for (int k = 1; k <= WIN_COUNT; k++) {
        int id = (start + k) % WIN_COUNT;
        if (wm.w[id].exists) { focus_window(id); return; }
    }
}

static void window_min_active(void) {
    if (wm.active < 0) return;
    window_minimize(wm.active);
}

static int shell_key_event(uint32_t code, int value) {
    if (code == KEY_LEFTMETA || code == KEY_RIGHTMETA) {
        if (value == 1) { meta_down = 1; meta_combo = 0; }
        else if (value == 0) {
            meta_down = 0;
            if (!meta_combo && !alt_down && !lock_is_active()) {
                context_close();
                start_menu_set_open(!start_open);
            }
        }
        return 1;
    }
    if (code == KEY_LEFTALT || code == KEY_RIGHTALT) {
        if (value == 1) { alt_down = 1; return 1; }
        /* Releasing Alt commits an open Alt+Tab overview. */
        alt_down = 0;
        if (alt_tab.open) {
            int id = ui_alt_tab_commit(&wm, &alt_tab);
            alt_tab_overlay_hide();
            if (id >= 0) focus_window(id);
        }
        return 1;
    }
    if (value != 1) return 0;

    /* Print key: save a screenshot of the current screen (0.1.0-beta.21). */
    if (code == KEY_SYSRQ) {
        if (!lock_is_active()) take_screenshot();
        return 1;
    }

    if (alt_tab.open && code == KEY_ESC) {
        /* Esc cancels the window switch without changing focus. */
        ui_alt_tab_cancel(&alt_tab);
        alt_tab_overlay_hide();
        return 1;
    }
    if (lock_is_active()) {
        if (code == KEY_ESC) return 1;            /* Esc never leaves the lock screen */
        if (code == KEY_ENTER || code == KEY_KPENTER) { lock_submit(); return 1; }
        return 0;                                 /* all other keys go to the password field */
    }
    if (meta_down) {
        meta_combo = 1;
        if (code == KEY_L) { lock_show(); return 1; }
        if (code == KEY_ENTER || code == KEY_KPENTER) { start_menu_set_open(1); return 1; }
        if (code == KEY_TAB) { cycle_windows(); return 1; }
        if (wm.active >= 0 && wm.w[wm.active].exists) {
            if (code == KEY_LEFT) { window_snap(wm.active, UI_SNAP_LEFT); return 1; }
            if (code == KEY_RIGHT) { window_snap(wm.active, UI_SNAP_RIGHT); return 1; }
            if (code == KEY_UP) { window_snap(wm.active, UI_SNAP_MAX); return 1; }
            if (code == KEY_DOWN) { window_min_active(); return 1; }
        }
        return 1;
    }
    if (alt_down) {
        if (code == KEY_TAB) {
            if (!alt_tab.open) ui_alt_tab_begin(&wm, &alt_tab);
            else ui_alt_tab_next(&wm, &alt_tab, shift_down ? -1 : 1);
            if (alt_tab.open) alt_tab_overlay_show();
            return 1;
        }
        if (alt_tab.open) return 1;              /* swallow other keys while the overview is open */
        if (code == KEY_F4) { if (wm.active >= 0) close_window(wm.active); return 1; }
        int fwin = files_active_window();
        if (fwin >= 0) {
            files_ctx_use_window(fwin);
            if (code == KEY_LEFT) { files_nav_back(); return 1; }
            if (code == KEY_RIGHT) { files_nav_fwd(); return 1; }
        }
        return 0;
    }
    /* An open context menu takes the arrows, Pos1/Ende and Enter (0.1.0-beta.7). */
    if (context_is_open && ctx_menu) {
        if (ctx_key(code)) return 1;
    }
    /* Menu key, compose key or Shift+F10 (0.1.0-beta.8): Settings and Network
     * windows, the open start search and the Files search field. */
    if (code == KEY_MENU || code == KEY_COMPOSE || (shift_down && code == KEY_F10)) {
        if (window_ctx_keyboard()) return 1;
        if (start_open && start_ctx_keyboard()) return 1;
        int fid = files_active_window();
        if (fid >= 0 && kb_focus) {
            FilesWin *f = fid == WIN_FILES ? &flw[0] : &flw[1];
            if (kb_focus == f->ta_search && f->view == 0 && !f->dialog_mode) {
                /* kb_which stays 2 so closing the menu gives the focus back. */
                kb_focus = NULL;
                if (files_ctx_keyboard(fid)) return 1;
            }
        }
    }
    /* Viewer keys (0.1.0-beta.8): text scrolling, image zoom/rotate/next. */
    if (code == KEY_UP || code == KEY_DOWN || code == KEY_PAGEUP || code == KEY_PAGEDOWN ||
        code == KEY_HOME || code == KEY_END || code == KEY_EQUAL || code == KEY_KPPLUS ||
        code == KEY_MINUS || code == KEY_R || code == KEY_RIGHT) {
        if (files_view_key(code)) return 1;
    }
    /* Notes shortcuts: Ctrl+S saves, Ctrl+N starts a new note (0.1.0-beta.14). */
    if (ctrl_down && code == KEY_S) {
        if (files_edit_save_key()) return 1;
    }
    if (ctrl_down && notes_shortcut(code)) return 1;
    if (ctrl_down && code == KEY_Z) {
        if (files_undo_key()) return 1;
    }
    /* Ctrl+F focuses the search field of the active Files window (0.1.0-beta.14). */
    if (ctrl_down && code == KEY_F) {
        if (files_search_focus()) return 1;
        if (notes_search_focus()) return 1;
    }
    /* Enter in a confirm dialog of the Files app runs "Ja, ..." (0.1.0-beta.10). */
    if (code == KEY_ENTER || code == KEY_KPENTER) {
        if (files_dialog_enter()) return 1;
    }
    /* File list keys (0.1.0-beta.6): arrows, Pos1/Ende, Enter, Entf, F2
     * (rename), Ctrl+A; menu key, compose key or Shift+F10 opens the context
     * menu (0.1.0-beta.7). */
    if (code == KEY_UP || code == KEY_DOWN || code == KEY_HOME || code == KEY_END ||
        code == KEY_DELETE || code == KEY_ENTER || code == KEY_KPENTER || code == KEY_F2 ||
        code == KEY_MENU || code == KEY_COMPOSE || (shift_down && code == KEY_F10) ||
        (ctrl_down && code == KEY_A)) {
        if (files_key_nav(code, ctrl_down, shift_down)) return 1;
    }
    if (code == KEY_TAB) { focus_next(shift_down ? -1 : 1); return 1; }
    if (code == KEY_ESC) {
        if (quick_is_open) { quick_close(); return 1; }
        if (cal_is_open) { cal_close(); return 1; }
        if (notif_is_open) { notif_close(); return 1; }
        if (context_is_open) { context_close(); return 1; }
        if (start_open) { start_menu_set_open(0); return 1; }
        if (notes_key_esc()) return 1;
        if (files_key_esc()) return 1;
        if (kb_focus && wm.active == WIN_SETTINGS && lv_obj_is_valid(kb_focus)) {
            lv_obj_clear_state(kb_focus, LV_STATE_FOCUSED);
            kb_focus = NULL;
            return 1;
        }
        if (key_focus) { focus_clear(); update_focus_for_input(); return 1; }
        return 0;
    }
    if (start_open) {
        if (code == KEY_LEFT) { start_tile_select(-1, 0); return 1; }
        if (code == KEY_RIGHT) { start_tile_select(1, 0); return 1; }
        if (code == KEY_UP) { start_tile_select(0, -1); return 1; }
        if (code == KEY_DOWN) { start_tile_select(0, 1); return 1; }
        if (code == KEY_ENTER || code == KEY_KPENTER) {
            if (key_focus && key_focus != search_ta && start_sel < 0 &&
                (lv_obj_check_type(key_focus, &lv_btn_class))) {
                lv_event_send(key_focus, LV_EVENT_CLICKED, NULL);
            } else {
                start_activate_first();
            }
            return 1;
        }
    }
    if (code == KEY_ENTER || code == KEY_KPENTER) {
        /* While a note title or text has the typing focus, Enter belongs to
         * the field even if a button was focused earlier (0.1.0-beta.14). */
        if (notes_key_enter()) return 1;
        if (key_focus && lv_obj_check_type(key_focus, &lv_btn_class)) {
            lv_event_send(key_focus, LV_EVENT_CLICKED, NULL);
            return 1;
        }
        return 0;
    }
    if (code == KEY_SPACE) {
        if (key_focus && lv_obj_check_type(key_focus, &lv_btn_class)) {
            lv_event_send(key_focus, LV_EVENT_CLICKED, NULL);
            return 1;
        }
        return 0;
    }
    return 0;
}
