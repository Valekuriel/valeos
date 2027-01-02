/* ValeOS shell - flat desktop with top status bar, bottom taskbar, left start
 * menu and movable windows. LVGL on fbdev with evdev pointer and keyboard. */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <grp.h>
#include <pwd.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <linux/wireless.h>
#include <poll.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/reboot.h>
#include <sys/un.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include "lvgl.h"
#include "ui_logic.h"
#include "ui_update.h"
#include "ui_boot.h"
#include "ui_pkg.h"
#include "ui_store.h"

#ifndef VALEOS_VERSION
#define VALEOS_VERSION "dev"
#endif

LV_FONT_DECLARE(valeos_font_14)
LV_FONT_DECLARE(valeos_font_16)
LV_FONT_DECLARE(valeos_font_20)
LV_FONT_DECLARE(valeos_font_24)
LV_FONT_DECLARE(valeos_font_28)

/* Theme palette: dark (amber accent) and light (0.1.0-beta.11). The globals
 * switch at runtime; palette_apply() remaps the widgets that already exist. */
static uint32_t pal_bg = 0x1c1b19, pal_panel = 0x232120, pal_line = 0x3a3732;
static uint32_t pal_text = 0xe9e2d6, pal_muted = 0xa69d90, pal_dark = 0x141312;
static uint32_t pal_hover = 0x302d2a, pal_red = 0xc4553d, pal_green = 0x8fa36a;
static uint32_t pal_title = 0x2a2826, pal_title_act = 0x322f2b, pal_title_inact = 0x252321;
static uint32_t pal_task_act = 0x34312d, pal_task_hover = 0x3f3b35, pal_task_press = 0x45413a;
static uint32_t pal_muted_min = 0x7d766b, pal_icon_min = 0x6e675d, pal_title_inact_txt = 0x8a8275;
static uint32_t pal_sel = 0x4a3c20, pal_sel_hover = 0x5a4826, pal_unread = 0x4a4034, pal_err_bg = 0x3a221d;
static uint32_t pal_wall_line = 0x272522, pal_wall_block = 0x262320;
static uint32_t pal_row_sel = 0x4a3c20;
static int theme_light_now = 0;
#define C_BG pal_bg
#define C_PANEL pal_panel
#define C_LINE pal_line
#define C_TEXT pal_text
#define C_MUTED pal_muted
/* Accent colour is a runtime setting (default amber #d9a441). */
static uint32_t accent_rgb = UI_ACCENT_DEFAULT;
static uint32_t accent_hover_rgb = UI_ACCENT_LIGHT_DEFAULT;
#define C_AMBER accent_rgb
#define C_AMBER_LIGHT accent_hover_rgb
#define C_DARK pal_dark
#define C_RED pal_red
#define C_GREEN pal_green
#define C_HOVER pal_hover

#define TOP_H 30
/* Taskbar height follows the taskbar size setting (40, 48 or 60 px). */
static int task_h = 48;
#define TASK_H task_h
#define TITLE_H 42
#define START_W 520
#define TILE_W 224
#define TILE_H 96
#define APP_GROUP_COUNT 2

/* Work-area top and taskbar top follow the "Taskleiste oben/unten" setting. */
#define WORK_TOP (TOP_H + (settings.taskbar_top ? TASK_H : 0))
#define TASK_Y (settings.taskbar_top ? 0 : H - TASK_H)
#define PAL_TITLE pal_title
#define PAL_TITLE_ACT pal_title_act
#define PAL_TITLE_INACT pal_title_inact
#define PAL_TASK_ACT pal_task_act
#define PAL_TASK_HOVER pal_task_hover
#define PAL_TASK_PRESS pal_task_press
#define PAL_MUTED_MIN pal_muted_min
#define PAL_ICON_MIN pal_icon_min
#define PAL_TITLE_INACT_TXT pal_title_inact_txt
#define PAL_SEL pal_sel
#define PAL_SEL_HOVER pal_sel_hover
#define PAL_UNREAD pal_unread
#define PAL_ERR_BG pal_err_bg
#define PAL_WALL_LINE pal_wall_line
#define PAL_WALL_BLOCK pal_wall_block
#define PAL_ROW_SEL pal_row_sel

#include "cursor_map.h"
#define CURSOR_W 12
#define CURSOR_H 18
static const lv_img_dsc_t cursor_img = {
    .header = {
        .cf = LV_IMG_CF_TRUE_COLOR_ALPHA,
        .always_zero = 0,
        .reserved = 0,
        .w = CURSOR_W,
        .h = CURSOR_H,
    },
    .data_size = sizeof(cursor_map),
    .data = cursor_map,
};

/* ---------- display and input state ---------- */
static int fb_fd = -1;
static uint8_t *fb_mem;
static struct fb_var_screeninfo vinfo;
static struct fb_fix_screeninfo finfo;
static size_t fb_size;
static lv_disp_draw_buf_t draw_buf;
static lv_color_t draw_buf_data[1024 * 768 / 4];
static lv_disp_drv_t disp_drv;
static lv_indev_drv_t indev_drv;
static int pointer_x = 512, pointer_y = 384, pointer_down = 0;
static int W = 1024, H = 768;
static lv_obj_t *cursor_obj;
static int cursor_x = -1, cursor_y = -1;
static char mode_text[64] = "LIVE-SYSTEM";

static lv_obj_t *desktop;
static lv_obj_t *hover_obj;
static lv_obj_t *kb_focus;
static int shift_down = 0;
static int ctrl_down = 0;

/* Text clipboard (0.1.0-beta.22): one line of RAM, filled by Ctrl+C/Ctrl+X,
 * the Files path button and the start search calculator. */
static char text_clip[UI_CLIP_MAX] = "";
static size_t text_clip_len = 0;
static void text_clip_set(const char *s) {
    text_clip_len = ui_clip_take(text_clip, sizeof(text_clip), s);
    fprintf(stderr, "valeos: clip set len=%zu\n", text_clip_len);
    fflush(stderr);
}

/* Result of the start search calculator, kept while the menu is open. */
static char start_calc_result[40] = "";
static int start_calc_show = 0;

/* Desktop widgets (on the top layer, above all windows). */
static lv_obj_t *topbar, *taskbar, *start_menu;
static lv_obj_t *top_title_lbl;
static lv_obj_t *task_clock_lbl, *task_status_lbl;
/* Top bar controls (0.1.0-beta.12): network, volume, bell, clock. */
static lv_obj_t *top_net_btn, *top_net_lbl, *top_net_dot;
static lv_obj_t *top_clock_btn, *top_clock_lbl, *top_bell_btn, *top_mute_btn;
static lv_obj_t *task_bell_btn;
static int quick_is_open = 0, cal_is_open = 0;
static lv_obj_t *notif_badge, *notif_badge_lbl, *start_btn_lbl, *start_menu_title;
static lv_obj_t *start_btn, *search_ta, *search_clear, *start_empty_lbl;
static int start_open = 0;

/* ---------- app registry ---------- */
enum { APP_INSTALL, APP_DISKS, APP_SYSTEM, APP_SETTINGS, APP_NET, APP_FILES, APP_STORE, APP_NOTES, APP_HELP,
       APP_UPDATE, APP_LOCK, APP_COUNT };
static const char *const app_names[APP_COUNT] = {
    "Installieren", "Laufwerke", "System", "Einstellungen",
    "Netzwerk", "Dateien", "App-Store", "Notizen", "Hilfe", "Updates", "Sperren"
};
static const char *const app_subs[APP_COUNT] = {
    "Partition löschen, ValeOS installieren",
    "Platten und Partitionen prüfen",
    "Version, Kernel und Speicher",
    "Hintergrund, Uhrzeit, Animation",
    "Status der Netzwerkanschlüsse",
    "Ordner, Dateien und Papierkorb",
    "Lokale und Online-Quellen, Programme verwalten",
    "Texte schreiben und merken",
    "Tastatur, Maus und Shortcuts",
    "GitHub-Release pruefen und installieren",
    "Sperrt die Oberfläche"
};
static const int app_group[APP_COUNT] = { 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1 };
static const char *const group_names[APP_GROUP_COUNT] = { "System & Geräte", "Weitere Programme" };

/* Start-menu search: applications and settings pages with extra keywords.
 * Empty query shows the tiles as before; a query shows a flat result list. */
typedef struct {
    const char *name;
    const char *sub;
    const char *keywords;
    int app;      /* >= 0: open this application */
    int section;  /* >= 0: open the settings page at this section */
} StartItem;
static const StartItem start_items[] = {
    { "Installieren", "Partition löschen, ValeOS installieren", "installation partition loeschen löschen festplatte disk install", APP_INSTALL, -1 },
    { "Laufwerke", "Platten und Partitionen prüfen", "laufwerke laufwerk platten partitionen prüfen disks", APP_DISKS, -1 },
    { "System", "Version, Kernel und Speicher", "system version kernel speicher firmware info", APP_SYSTEM, -1 },
    { "Einstellungen", "Hintergrund, Uhrzeit, Animation", "einstellungen hintergrund uhrzeit akzent", APP_SETTINGS, -1 },
    { "Netzwerk", "Status der Netzwerkanschlüsse", "netzwerk netz lan internet verbindung status", APP_NET, -1 },
    { "Dateien", "Ordner, Dateien und Papierkorb", "dateien files ordner explorer durchsuchen papierkorb laufwerk", APP_FILES, -1 },
    { "App-Store", "Lokaler Store in den Einstellungen", "store app-store apps programme programme flathub", APP_STORE, -1 },
    { "Notizen", "Texte schreiben und merken", "notizen notes notiz text schreiben zettel merken speichern tagebuch", APP_NOTES, -1 },
    { "Hilfe", "Tastatur, Maus und Shortcuts", "hilfe shortcuts tastatur maus", APP_HELP, -1 },
    { "Updates", "GitHub-Release pruefen und installieren", "updates update aktualisieren version neu release github", APP_UPDATE, -1 },
    { "Sperren", "Sperrt die Oberfläche", "sperren lock bildschirm", APP_LOCK, -1 },
    { "Ton", "Einstellungen · Benachrichtigungston", "ton signalton lautstärke lautstaerke glocke benachrichtigung", -1, 2 },
    { "Hintergrund", "Einstellungen · Hintergrundbild", "hintergrund bild muster raster streifen blöcke bloecke ruhig wallpaper", -1, 0 },
    { "Uhrzeit", "Einstellungen · Uhrzeit-Format", "uhrzeit uhr format 24 12 stunden clock zeit", -1, 1 },
    { "Sekunden", "Einstellungen · Uhr mit Sekunden", "sekunden uhrzeit datum anzeige", -1, 1 },
    { "Animation", "Einstellungen · Bewegter Hintergrund", "animation bewegter punkte dots", -1, 0 },
    { "Akzentfarbe", "Einstellungen · Akzent", "akzent akzentfarbe farbe rgb palette bernstein", -1, 0 },
    { "Taskleiste", "Einstellungen · Position der Leiste", "taskleiste leiste position oben unten aufgabenleiste", -1, 0 },
    { "Bildschirm", "Einstellungen · Sperre und Sprache", "bildschirm sperre timeout sprache englisch english display", -1, 3 },
    { "Benutzername", "Einstellungen · Konto", "benutzername benutzer name konto anmeldung", -1, 4 },
    { "Passwort", "Einstellungen · Passwort ändern", "passwort kennwort aendern ändern konto anmeldung", -1, 4 },
    { "Benachrichtigungen", "Uhr in der Taskleiste öffnet das Zentrum", "benachrichtigungen mitteilungen nicht stoeren stören glocke uhr", -1, 2 },
};
#define START_ITEM_COUNT ((int)(sizeof(start_items) / sizeof(start_items[0])))
#define START_FILE_MAX 12
#define START_RESULT_MAX (START_ITEM_COUNT + START_FILE_MAX + 1)
static UiSearchItem start_search_items[START_ITEM_COUNT];

static lv_obj_t *start_tiles[APP_COUNT];
static lv_obj_t *start_group_lbl[APP_GROUP_COUNT];
static lv_obj_t *start_scroll, *start_tail, *start_results;
static lv_obj_t *start_result_rows[START_RESULT_MAX];
static int start_sel = -1;
static int start_visible[START_RESULT_MAX];
static int start_visible_n = 0;

/* Shell extras (ui_shell.inc). */
static lv_obj_t *win_preview, *ctx_backdrop, *ctx_menu;
static lv_obj_t *key_focus;
static int context_is_open = 0;
/* Keyboard state of the open context menu (0.1.0-beta.7): the actions of the
 * items, the highlighted item and the item count. */
#define CTX_MAX_ITEMS 16
static int ctx_actions[CTX_MAX_ITEMS];
static int ctx_n = 0;
static int ctx_sel = -1;
static UiSettings settings;
static UiAltTab alt_tab = { 0, 0 };
/* Last user input (monotonic ms) and last network state (-1 = not sampled yet). */
static long last_activity_ms = 0;
static int last_net_up = -1;
static int notif_is_open = 0;
/* Settings editor state: shared by the window code (ui_desktop.inc) and the
 * settings pages (ui_theme.inc). `saved_settings` is what is on disk. */
static UiSettings saved_settings;
/* Settings pages (ui_theme.inc); ST_STORE is the store area (0.1.0-beta.18). */
enum { ST_LOOK = 0, ST_CLOCK, ST_SOUND, ST_SCREEN, ST_ACCOUNT, ST_DEFAULT, ST_QUICK, ST_NETWORK, ST_STORE, ST_COUNT };
static int settings_tab = 0;
static char settings_search[64];
static char settings_search_last[64];
static int settings_dirty = 0;
static int reset_armed = 0;
static char settings_status[128] = "";

/* Pick the German or the English UI text (language setting). */
static const char *L(const char *de, const char *en) { return settings.lang ? en : de; }

/* ---------- windows ----------
 * Window state (exists, minimized, rect, z-order, active window, MRU) lives
 * in wm (ui_logic.c) and is unit-tested; AppWin only holds the LVGL objects. */
enum { WIN_INSTALL, WIN_SYSTEM, WIN_STORE, WIN_SETTINGS, WIN_HELP, WIN_NET, WIN_FILES, WIN_FILES2, WIN_TASKS,
       WIN_NOTES, WIN_UPDATE, WIN_COUNT };
/* Context-menu actions of the Files window (see ui_shell.inc and ui_files_view.inc). */
enum {
    CTX_FILE_BASE = 20, CTX_FILE_OPEN = CTX_FILE_BASE, CTX_FILE_RENAME, CTX_FILE_COPY,
    CTX_FILE_CUT, CTX_FILE_PASTE, CTX_FILE_DELETE, CTX_FILE_NEW, CTX_FILE_REFRESH,
    CTX_FILE_UNDO, CTX_FILE_EMPTY, CTX_FILE_RESTORE, CTX_FILE_NEWFILE
};
/* Context-menu actions of the Settings, Network and start search menus
 * (0.1.0-beta.8, see ui_shell.inc and ui_start.inc). */
enum {
    CTX_SET_APPLY = 40, CTX_SET_REVERT, CTX_SET_CLOSE, CTX_NET_REFRESH, CTX_NET_CLOSE,
    CTX_SEARCH_OPEN = 50, CTX_SEARCH_CLEAR
};
typedef struct {
    lv_obj_t *win, *content, *title, *title_lbl, *task_btn, *task_lbl, *task_icon, *task_mark, *grip;
    lv_obj_t *h_left, *h_right, *h_bottom;
    int rx0, ry0;
    long last_press_ms;
    int drag_suppress;
    int geom_moved;   /* title drag or resize changed the rectangle */
} AppWin;
static AppWin wins[WIN_COUNT];
static UiWinMan wm;
static int ctx_win_id = -1; /* window id of the open context menu, -1 for none */
#ifdef VALEOS_BENCH
/* Host benchmark hooks (tests/host_ui_bench.c, tests/host_ui_probe.c). */
static int bench_poll_cap = 150;
static void bench_hook(void);
static void bench_progress_hook(int done, int total);
#endif

/* Installer state. */
enum { IPAGE_DISKS, IPAGE_CONFIRM, IPAGE_PRIVACY, IPAGE_INSTALLING, IPAGE_RESULT, IPAGE_RESTORE };
static int install_page = IPAGE_DISKS;
static char install_title[32] = "Installation";
static lv_obj_t *confirm_text, *confirm_btn, *confirm_hint;
static lv_obj_t *confirm_pw, *confirm_pw_hint;
static int confirm_active = 0;
static char install_pw[UI_PW_MAX + 1];
static char plan_id[64] = "";
static char g_plan_msg[8192];
static char result_ok[4] = "0";
static char result_msg[4096];
static int CW = 1024, CH = 600;

/* ---------- small helpers ---------- */
static void set_style(lv_obj_t *o, uint32_t bg, uint32_t border, int bw) {
    lv_obj_set_style_bg_color(o, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(border), 0);
    lv_obj_set_style_border_width(o, bw, 0);
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
}

static void style_button(lv_obj_t *o, uint32_t bg, uint32_t border, uint32_t hover_bg) {
    set_style(o, bg, border, 1);
    lv_obj_set_style_bg_color(o, lv_color_hex(hover_bg), LV_STATE_HOVERED);
    lv_obj_set_style_border_color(o, lv_color_hex(C_AMBER), LV_STATE_HOVERED);
    lv_obj_set_style_bg_color(o, lv_color_hex(C_AMBER_LIGHT), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(o, lv_color_hex(C_AMBER_LIGHT), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(o, lv_color_hex(C_TEXT), LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(o, 2, LV_STATE_FOCUSED);
}

static lv_obj_t *make_label(lv_obj_t *parent, const char *txt, int x, int y, int w, int h,
                            uint32_t color, const lv_font_t *font) {
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, txt);
    lv_obj_set_pos(l, x, y);
    if (w > 0) {
        lv_obj_set_width(l, w);
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    }
    if (h > 0) lv_obj_set_height(l, h);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(l, font, 0);
    return l;
}

static lv_obj_t *make_btn(lv_obj_t *parent, const char *txt, int x, int y, int w, int h,
                          int primary, lv_event_cb_t cb, void *user) {
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    style_button(b, primary ? C_AMBER : C_PANEL, primary ? C_AMBER : C_LINE,
                 primary ? C_AMBER_LIGHT : C_HOVER);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_color(l, lv_color_hex(primary ? C_DARK : C_TEXT), 0);
    lv_obj_set_style_text_font(l, &valeos_font_16, 0);
    lv_obj_center(l);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    return b;
}

/* Start-menu tile: title above a smaller subtitle, left aligned. */
static lv_obj_t *make_tile(lv_obj_t *parent, const char *title, const char *subtitle,
                           int x, int y, int w, int h, int primary, lv_event_cb_t cb, void *user) {
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    style_button(b, primary ? C_AMBER : C_BG, primary ? C_AMBER : C_LINE,
                 primary ? C_AMBER_LIGHT : C_HOVER);
    lv_obj_t *t = lv_label_create(b);
    lv_label_set_text(t, title);
    lv_obj_set_style_text_color(t, lv_color_hex(primary ? C_DARK : C_TEXT), 0);
    lv_obj_set_style_text_font(t, &valeos_font_20, 0);
    lv_obj_align(t, LV_ALIGN_TOP_LEFT, 16, 16);
    lv_obj_t *s = lv_label_create(b);
    lv_label_set_text(s, subtitle);
    lv_obj_set_width(s, w - 32);
    lv_label_set_long_mode(s, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(s, lv_color_hex(primary ? C_DARK : C_MUTED), 0);
    lv_obj_set_style_text_opa(s, primary ? LV_OPA_80 : LV_OPA_COVER, 0);
    lv_obj_set_style_text_font(s, &valeos_font_14, 0);
    lv_obj_align(s, LV_ALIGN_TOP_LEFT, 16, 48);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    return b;
}

static lv_obj_t *make_small_btn(lv_obj_t *parent, const char *txt, int x, int y, int w, int h,
                                lv_event_cb_t cb, void *user) {
    lv_obj_t *b = make_btn(parent, txt, x, y, w, h, 0, cb, user);
    return b;
}

/* ---------- daemon ---------- */
static char *ask(const char *req) {
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return strdup("ERR|Dienst nicht erreichbar\n");
    struct sockaddr_un a;
    memset(&a, 0, sizeof(a));
    a.sun_family = AF_UNIX;
    /* The host test harness points VALEOS_SOCK at a private socket; on the
     * real system the path is always /run/valeos.sock. */
    const char *sock = getenv("VALEOS_SOCK");
    if (!sock || !sock[0]) sock = "/run/valeos.sock";
    strncpy(a.sun_path, sock, sizeof(a.sun_path) - 1);
    if (connect(fd, (struct sockaddr *)&a, sizeof(a)) < 0) {
        close(fd);
        return strdup("ERR|Plattendienst nicht erreichbar\n");
    }
    (void)!write(fd, req, strlen(req));
    (void)!write(fd, "\n", 1);
    size_t cap = 65536, len = 0;
    char *buf = malloc(cap);
    for (;;) {
        if (len + 4096 > cap) {
            cap *= 2;
            char *nb = realloc(buf, cap);
            if (!nb) break;
            buf = nb;
        }
        ssize_t n = read(fd, buf + len, cap - len - 1);
        if (n <= 0) break;
        len += (size_t)n;
    }
    buf[len] = 0;
    close(fd);
    return buf;
}

static void act_reboot(lv_event_t *e) { (void)e; free(ask("REBOOT")); }
static void act_poweroff(lv_event_t *e) { (void)e; free(ask("POWEROFF")); }

/* ---------- forward declarations ---------- */
static void hover_reset(void);
static void hover_update(void);
static void render_window(int id);
static void close_window(int id);
static void focus_window(int id);
static void start_menu_set_open(int open);
static void start_update_filter(void);
static int recent_apps[UI_RECENT_MAX];
static int recent_count = 0;
static void confirm_state_from_text(void);
static void start_activate_first(void);
static void taskbar_btn_cb(lv_event_t *e);
static void update_focus_for_input(void);
static void update_chrome(void);

/* Shell extras and usability helpers. */
static void make_app_icon(lv_obj_t *parent, int app, int x, int y, int size, uint32_t color);
static void wallpaper_build(void);
static void wallpaper_set(int theme);
static void wallpaper_draw(void);
static void accent_apply(unsigned rgb);
static void settings_load(void);
static void settings_apply(void);
static int settings_save(void);
static void settings_page(lv_obj_t *c);
static void toast_close(void);
static void help_page(lv_obj_t *c);
static void lock_show(void);
static void lock_show_login(void);
static void lock_hide(void);
static void lock_update_clock(void);
static void lock_update_focus(void);
static void lock_submit(void);
static void lock_typed(void);
static int lock_is_active(void);
static void context_open(int x, int y);
static void context_close(void);
static void context_popup(int x, int y, const int *actions, const char **labels, int n);
static void ctx_run(int action, int wid);
static int ctx_key(uint32_t code);
static int window_ctx_keyboard(void);
static int window_right_click(int px, int py);
static int start_ctx_keyboard(void);
static void desktop_icons_build(void);
static void toast_show(const char *msg, int ok);
static void notify_push(const char *app, const char *title, const char *body, int kind);
static void notif_toggle(void);
static void notif_close(void);
static void settings_revert(void);
static void chrome_layout_apply(void);
static void anim_set(int on);
static int shell_key_event(uint32_t code, int value);
static void focus_set(lv_obj_t *o);
static void focus_clear(void);
static int window_geom_load(int id, UiRect *r);
static void window_geom_store(int id);
static void focus_next(int dir);
static void start_tile_select(int dx, int dy);
static void start_select_index(int idx);
static int start_selected_app(void);
static void window_snap(int id, int edge);
static void window_minimize(int id);
static int taskbar_hit(int px, int py);
static void preview_update(void);
static void preview_hide(void);
static void preview_show_for(int id);
static void open_task_manager(void);
static void render_tasks(lv_obj_t *c);
static int win_app_id(int id);
static void win_title_for(int id, char *out, size_t n);
static void install_async_cancel(void);
static lv_obj_t *make_app_icon_obj(lv_obj_t *parent, int app, int x, int y, int size, uint32_t color);
static void icon_recolor(lv_obj_t *box, uint32_t color);
static void alt_tab_overlay_hide(void);
static void palette_apply(int light, int mode);
static void theme_auto_tick(int hour);
static void taskbar_apply_size(void);
static void render_network(lv_obj_t *c);
static void clock_update_cb(lv_timer_t *t);
static int read_network_status(char *out, size_t n);
static void topbar_update(void);
static void net_read_hw(UiNetInfo *out);
static void quick_build(void);
static void quick_close(void);
static void quick_toggle(void);
static void cal_build(void);
static void cal_close(void);
static void cal_toggle(void);
static void top_panels_close(void);
static void volume_ui_sync(void);
static void mute_icon_apply(void);
/* Volume bar (flat: track, fill and square knob) and top-bar panel state. */
typedef struct {
    lv_obj_t *box, *track, *fill, *knob;
    int w, h, last_val;
} UiVolBar;
static void top_net_cb(lv_event_t *e);
static void top_clock_cb(lv_event_t *e);
static void mute_btn_cb(lv_event_t *e);
static void volbar_build(UiVolBar *b, lv_obj_t *parent, int x, int y, int w, int h);
static void volbar_event_cb(lv_event_t *e);
static UiNetInfo net_info;
static UiVolBar top_volbar, quick_volbar;
static lv_obj_t *mute_blocks[3], *mute_slash;
static int quick_vol_lbl = 0;
static lv_obj_t *icon_part(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color);
static void files_enter_window(int id);
static void files_nav_back(void);
static void files_nav_fwd(void);
static int files_undo_key(void);
static int files_key_nav(uint32_t code, int ctrl, int shift);
static int files_view_key(uint32_t code);
static int files_view_wheel(int dir);
static void update_page(lv_obj_t *c);
static void update_open(void);
static void update_init(void);
static void update_settings_link_cb(lv_event_t *e);
static void tab_network(lv_obj_t *c);
static void net_tab_changed(int tab);
static void tab_store(lv_obj_t *c);
static int store_start_list(UiStoreInstalled *out, int max);
static void store_launch_id(const char *id);
static void open_app(int app);
static void take_screenshot(void);

#include "ui_pages.inc"
#include "ui_files.inc"
#include "ui_notes.inc"
#include "ui_desktop.inc"
#include "ui_shell.inc"
#include "ui_notify.inc"
#include "ui_topbar.inc"
#include "ui_network.inc"
#include "ui_update.inc"
#include "ui_store.inc"
#include "ui_login.inc"
#include "ui_runtime.inc"
