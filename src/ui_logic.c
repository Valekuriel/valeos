/* Pure UI helpers for the ValeOS shell. No LVGL or OS dependencies. */
#include "ui_logic.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Fold one character of a UTF-8 string to a lowercase ASCII letter. German
 * umlauts and sharp s fold to a/o/u/s; middle dot is skipped; *out is 0 when
 * the character has no ASCII equivalent. Returns the next position. */
static const char *fold_next(const char *s, char *out) {
    unsigned char c = (unsigned char)*s;
    if (c == 0) { *out = 0; return s; }
    if (c == 0xC2 && (unsigned char)s[1] == 0xB7) { *out = 0; return s + 2; }
    if (c == 0xC3) {
        switch ((unsigned char)s[1]) {
            case 0xA4: case 0x84: *out = 'a'; return s + 2; /* ä Ä */
            case 0xB6: case 0x96: *out = 'o'; return s + 2; /* ö Ö */
            case 0xBC: case 0x9C: *out = 'u'; return s + 2; /* ü Ü */
            case 0x9F: *out = 's'; return s + 2;           /* ß */
            default: *out = 0; return s + ((unsigned char)s[1] ? 2 : 1);
        }
    }
    *out = (char)tolower(c);
    return s + 1;
}

int ui_text_matches(const char *text, const char *query) {
    if (!text) return 0;
    if (!query) query = "";
    while (*query == ' ') query++;
    if (*query == 0) return 1;
    for (const char *start = text; *start; start++) {
        const char *t = start;
        const char *q = query;
        int failed = 0;
        while (*q) {
            char qc;
            q = fold_next(q, &qc);
            if (!qc) continue;
            int found = 0;
            while (*t) {
                char tc;
                t = fold_next(t, &tc);
                if (!tc) continue;
                if (tc != qc) { failed = 1; break; }
                found = 1;
                break;
            }
            if (failed || !found) break;
        }
        if (!failed && !*q) return 1;
    }
    return 0;
}

int ui_filter_apps(const char *const *names, int count, const char *query, int *out_indices) {
    int n = 0;
    if (!names || !out_indices) return 0;
    for (int i = 0; i < count; i++) {
        if (ui_text_matches(names[i], query)) out_indices[n++] = i;
    }
    return n;
}

int ui_fmt_clock(int hour, int minute, char *out, size_t out_size) {
    if (!out || out_size == 0) return -1;
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) {
        out[0] = 0;
        return -1;
    }
    int n = snprintf(out, out_size, "%02d:%02d", hour, minute);
    return (n > 0 && (size_t)n < out_size) ? 0 : -1;
}

const char *ui_weekday_short(int weekday) {
    static const char *names[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
    if (weekday < 0 || weekday > 6) return "??";
    return names[weekday];
}

void ui_clamp_window(int *x, int *y, int w, int h, int screen_w, int screen_h,
                     int top_bar, int task_bar_height) {
    if (!x || !y || w <= 0 || h <= 0) return;
    int min_x = 0;
    int max_x = screen_w - w;
    if (max_x < min_x) max_x = min_x;
    if (*x < min_x) *x = min_x;
    if (*x > max_x) *x = max_x;

    int min_y = top_bar;
    int max_y = screen_h - task_bar_height - h;
    if (max_y < min_y) max_y = min_y;
    if (*y < min_y) *y = min_y;
    if (*y > max_y) *y = max_y;
}

void ui_window_rect(int screen_w, int screen_h, int top_bar, int task_bar_height,
                    int *x, int *y, int *w, int *h) {
    int margin = screen_w >= 1200 ? 64 : 40;
    int ww = screen_w - margin * 2;
    int wy = top_bar + 40;
    int wh = (screen_h - task_bar_height) - wy - 40;
    if (ww < 640) ww = screen_w;
    if (wh < 480) wh = (screen_h - top_bar - task_bar_height);
    if (x) *x = margin;
    if (y) *y = wy;
    if (w) *w = ww;
    if (h) *h = wh;
}

int ui_geom_parse(const char *text, UiWinGeom *g) {
    if (!g) return 0;
    memset(g, 0, sizeof(*g));
    if (!text) return 0;
    int x = 0, y = 0, w = 0, h = 0, m = 0, end = 0;
    if (sscanf(text, "%d,%d,%d,%d,%d%n", &x, &y, &w, &h, &m, &end) != 5) return 0;
    if (text[end] != 0) return 0;
    if (w < 420 || h < 260 || w > 10000 || h > 10000) return 0;
    if (x < -10000 || x > 10000 || y < -10000 || y > 10000) return 0;
    if (m != 0 && m != 1) return 0;
    g->x = x;
    g->y = y;
    g->w = w;
    g->h = h;
    g->maximized = m;
    g->valid = 1;
    return 1;
}

int ui_geom_format(const UiWinGeom *g, char *out, size_t out_size) {
    if (!out || out_size == 0) return 0;
    out[0] = 0;
    if (!g || !g->valid || g->w <= 0 || g->h <= 0) return 0;
    int n = snprintf(out, out_size, "%d,%d,%d,%d,%d", g->x, g->y, g->w, g->h, g->maximized ? 1 : 0);
    if (n < 0 || (size_t)n >= out_size) {
        out[0] = 0;
        return 0;
    }
    return n;
}

int ui_volume_value(int volume, int code) {
    if (code == 1000) volume += 10;
    else if (code == -1000) volume -= 10;
    else volume = code;
    if (volume < 0) volume = 0;
    if (volume > 100) volume = 100;
    return volume;
}

int ui_op_progress_text(const char *verb, int done, int total, const char *name,
                        char *out, size_t out_size) {
    if (!out || out_size == 0) return 0;
    out[0] = 0;
    if (!verb || total < 2 || done < 1 || done > total) return 0;
    snprintf(out, out_size, "%s %d/%d: %s", verb, done, total, name ? name : "");
    return (int)strlen(out);
}

int ui_drop_label(int copy, const char *target, char *out, size_t out_size) {
    if (!out || out_size == 0) return 0;
    out[0] = 0;
    snprintf(out, out_size, "%s nach %s", copy ? "Kopieren" : "Verschieben",
             (target && target[0]) ? target : "/");
    return (int)strlen(out);
}

int ui_search_row(int kb_cur, int first_sel, int count, int dir) {
    if (count <= 0) return -1;
    int cur = (kb_cur >= 0 && kb_cur < count) ? kb_cur : -1;
    if (cur < 0 && first_sel >= 0 && first_sel < count) cur = first_sel;
    if (dir == 0) return cur >= 0 ? cur : 0;
    if (cur < 0) return dir > 0 ? 0 : 0;
    int next = cur + (dir > 0 ? 1 : -1);
    if (next < 0) next = 0;
    if (next >= count) next = count - 1;
    return next;
}

int ui_scroll_follow(int row, int row_h, int view_h, int scroll_y) {
    if (scroll_y < 0) scroll_y = 0;
    if (row < 0 || row_h <= 0 || view_h <= 0) return scroll_y;
    int top = row * row_h;
    int bot = top + row_h;
    if (top < scroll_y) return top;
    if (bot > scroll_y + view_h) return bot - view_h;
    return scroll_y;
}

void ui_geom_fit(UiWinGeom *g, int screen_w, int screen_h, int top_bar, int task_bar_height) {
    if (!g || !g->valid || screen_w <= 0 || screen_h <= 0) return;
    const int min_w = 420, min_h = 260;
    int max_w = screen_w;
    int max_h = screen_h - top_bar - task_bar_height;
    if (max_w < min_w) max_w = min_w;
    if (max_h < min_h) max_h = min_h;
    if (g->w < min_w) g->w = min_w;
    if (g->w > max_w) g->w = max_w;
    if (g->h < min_h) g->h = min_h;
    if (g->h > max_h) g->h = max_h;
    ui_clamp_window(&g->x, &g->y, g->w, g->h, screen_w, screen_h, top_bar, task_bar_height);
}

int ui_fmt_clock_mode(int hour, int minute, int use12h, char *out, size_t out_size) {
    if (!out || out_size == 0) return -1;
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) { out[0] = 0; return -1; }
    int n;
    if (!use12h) {
        n = snprintf(out, out_size, "%02d:%02d", hour, minute);
    } else {
        const char *suffix = hour < 12 ? "AM" : "PM";
        int h12 = hour % 12;
        if (h12 == 0) h12 = 12;
        n = snprintf(out, out_size, "%d:%02d %s", h12, minute, suffix);
    }
    return (n > 0 && (size_t)n < out_size) ? 0 : -1;
}

int ui_snap_is_quarter(int edge) {
    return edge >= UI_SNAP_TL && edge <= UI_SNAP_BR;
}

const char *ui_snap_name(int edge) {
    switch (edge) {
        case UI_SNAP_LEFT: return "Links";
        case UI_SNAP_RIGHT: return "Rechts";
        case UI_SNAP_MAX: return "Maximiert";
        case UI_SNAP_TL: return "Viertel oben links";
        case UI_SNAP_TR: return "Viertel oben rechts";
        case UI_SNAP_BL: return "Viertel unten links";
        case UI_SNAP_BR: return "Viertel unten rechts";
        default: return "";
    }
}

void ui_snap_rect(int edge, int screen_w, int screen_h, int top_bar, int task_bar_height,
                  int *x, int *y, int *w, int *h) {
    int work_h = screen_h - top_bar - task_bar_height;
    int half = screen_w / 2;
    int half_h = work_h / 2;
    if (work_h < 1) work_h = 1;
    if (half < 1) half = 1;
    if (half_h < 1) half_h = 1;
    int nx = 0, ny = top_bar, nw = half, nh = work_h;
    switch (edge) {
        case UI_SNAP_LEFT:
            break;
        case UI_SNAP_RIGHT:
            nx = screen_w - half;
            break;
        case UI_SNAP_MAX:
            nw = screen_w;
            break;
        case UI_SNAP_TL:
            nw = half;
            nh = half_h;
            break;
        case UI_SNAP_TR:
            nx = screen_w - half;
            nw = half;
            nh = half_h;
            break;
        case UI_SNAP_BL:
            ny = top_bar + work_h - half_h;
            nw = half;
            nh = work_h - half_h;
            break;
        case UI_SNAP_BR:
            nx = screen_w - half;
            ny = top_bar + work_h - half_h;
            nw = half;
            nh = work_h - half_h;
            break;
        default:
            return;
    }
    if (x) *x = nx;
    if (y) *y = ny;
    if (w) *w = nw;
    if (h) *h = nh;
}

void ui_resize_clamp(int *w, int *h, int x, int y, int screen_w, int screen_h,
                     int top_bar, int task_bar_height) {
    if (!w || !h) return;
    const int min_w = 420, min_h = 260;
    int max_w = screen_w - x;
    int max_h = screen_h - task_bar_height - y;
    if (max_w < min_w) max_w = min_w;
    if (max_h < min_h) max_h = min_h;
    if (*w < min_w) *w = min_w;
    if (*h < min_h) *h = min_h;
    if (*w > max_w) *w = max_w;
    if (*h > max_h) *h = max_h;
    (void)top_bar;
}

int ui_grid_move(int current, int dx, int dy, int count) {
    if (count <= 0) return -1;
    int cols = 2;
    /* No selection yet: a movement to the left/up starts at the last tile,
     * a movement to the right/down at the first one. */
    if (current < 0 || current >= count) return (dx < 0 || dy < 0) ? count - 1 : 0;
    int col = current % cols;
    int row = current / cols;
    int rows = (count + cols - 1) / cols;
    if (dx) {
        col += dx;
        if (col < 0) col = cols - 1;
        if (col >= cols) col = 0;
        int idx = row * cols + col;
        if (idx >= count) idx = count - 1;
        return idx;
    }
    if (dy) {
        row += dy;
        if (row < 0) row = rows - 1;
        if (row >= rows) row = 0;
        int idx = row * cols + col;
        if (idx >= count) idx = count - 1;
        return idx;
    }
    return current;
}

static int hex6_value(const char *s, unsigned *out) {
    if (!s || !out) return -1;
    unsigned v = 0;
    for (int i = 0; i < 6; i++) {
        int c = (unsigned char)s[i];
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else return -1;
        v = (v << 4) | (unsigned)d;
    }
    *out = v;
    return 0;
}

unsigned ui_accent_light(unsigned rgb) {
    rgb &= 0xffffffu;
    unsigned r = (rgb >> 16) & 0xff, g = (rgb >> 8) & 0xff, b = rgb & 0xff;
    r = r + (255 - r) * 25 / 100;
    g = g + (255 - g) * 25 / 100;
    b = b + (255 - b) * 25 / 100;
    return (r << 16) | (g << 8) | b;
}

int ui_accent_luma(unsigned rgb) {
    rgb &= 0xffffffu;
    unsigned r = (rgb >> 16) & 0xff, g = (rgb >> 8) & 0xff, b = rgb & 0xff;
    return (int)((299 * r + 587 * g + 114 * b) / 1000);
}

unsigned ui_accent_readable(unsigned rgb) {
    rgb &= 0xffffffu;
    if (rgb == 0) return UI_ACCENT_DEFAULT;
    for (int i = 0; i < 12 && ui_accent_luma(rgb) < 105; i++) {
        unsigned r = (rgb >> 16) & 0xff, g = (rgb >> 8) & 0xff, b = rgb & 0xff;
        r = r + (255 - r) * 22 / 100;
        g = g + (255 - g) * 22 / 100;
        b = b + (255 - b) * 22 / 100;
        rgb = (r << 16) | (g << 8) | b;
    }
    return rgb;
}

void ui_settings_default(UiSettings *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->theme = 0;
    s->pattern = 0;
    s->anim = 0;
    s->clock12 = 0;
    s->accent = UI_ACCENT_DEFAULT;
    s->taskbar_top = 0;
    s->taskbar_size = 1;
    s->taskbar_show_start = 1;
    s->taskbar_show_status = 1;
    s->taskbar_show_bell = 1;
    s->taskbar_show_clock = 1;
    s->taskbar_autohide = 0;
    s->notify_allowed = 1;
    s->show_seconds = 0;
    s->sound = 1;
    s->volume = 60;
    s->muted = 0;
    s->net_on = 1;
    s->timeout_min = 0;
    s->lang = 0;
    /* Update check: on by default, checks only and never installs without a
     * click. Network services, telemetry and the online store stay off. */
    s->update_check = 1;
    s->update_channel = 1;
    s->net_services = 0;
    s->telemetry = 0;
    s->store_online = 0;
    snprintf(s->user, sizeof(s->user), "valeos");
}

int ui_theme_light(int theme, int hour) {
    if (theme == 1) return 1;
    if (theme == 2) return hour >= 7 && hour < 19;
    return 0;
}

int ui_taskbar_height(int size) {
    if (size == 0) return 40;
    if (size == 2) return 60;
    return 48;
}

int ui_recent_push(int *list, int count, int max, int app) {
    if (!list || max <= 0) return count < 0 ? 0 : count;
    if (count < 0) count = 0;
    if (count > max) count = max;
    int at = -1;
    for (int i = 0; i < count; i++) {
        if (list[i] == app) { at = i; break; }
    }
    if (at == 0) return count;
    int n = at >= 0 ? count : (count < max ? count + 1 : count);
    int start = at >= 0 ? at : (count < max ? count : max - 1);
    for (int i = start; i > 0; i--) list[i] = list[i - 1];
    list[0] = app;
    return n;
}

int ui_user_valid(const char *name) {
    if (!name || !name[0]) return 0;
    size_t n = 0;
    for (const char *p = name; *p; p++, n++) {
        unsigned char c = (unsigned char)*p;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '-' || c == '_')) return 0;
    }
    return n >= 1 && n <= UI_USER_MAX;
}

/* Copy at most UI_USER_MAX characters; stop at the first character that is
 * not a letter, digit, dot, dash or underscore. */
static void copy_user(char *dst, size_t n, const char *src) {
    size_t i = 0;
    if (!dst || n == 0) return;
    for (; src && src[i] && i < n - 1 && i < UI_USER_MAX; i++) {
        unsigned char c = (unsigned char)src[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '-' || c == '_')) break;
        dst[i] = (char)c;
    }
    dst[i] = 0;
    if (i == 0) snprintf(dst, n, "valeos");
}

int ui_settings_parse(const char *text, UiSettings *s) {
    if (!text || !s) return -1;
    ui_settings_default(s);
    const char *p = text;
    while (*p) {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        char line[96];
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = 0;
        int v = -1;
        unsigned u = 0;
        if (sscanf(line, "theme=%d", &v) == 1 && v >= 0 && v <= 2) s->theme = v;
        else if (sscanf(line, "pattern=%d", &v) == 1 && v >= 0 && v <= 3) s->pattern = v;
        else if (sscanf(line, "anim=%d", &v) == 1) s->anim = v ? 1 : 0;
        else if (sscanf(line, "clock12=%d", &v) == 1) s->clock12 = v ? 1 : 0;
        else if (!strncmp(line, "accent=", 7) && strlen(line) == 13 &&
                 hex6_value(line + 7, &u) == 0) s->accent = u;
        else if (sscanf(line, "taskbar_top=%d", &v) == 1) s->taskbar_top = v ? 1 : 0;
        else if (sscanf(line, "taskbar_size=%d", &v) == 1 && v >= 0 && v <= 2) s->taskbar_size = v;
        else if (sscanf(line, "taskbar_show_start=%d", &v) == 1) s->taskbar_show_start = v ? 1 : 0;
        else if (sscanf(line, "taskbar_show_status=%d", &v) == 1) s->taskbar_show_status = v ? 1 : 0;
        else if (sscanf(line, "taskbar_show_bell=%d", &v) == 1) s->taskbar_show_bell = v ? 1 : 0;
        else if (sscanf(line, "taskbar_show_clock=%d", &v) == 1) s->taskbar_show_clock = v ? 1 : 0;
        else if (sscanf(line, "taskbar_autohide=%d", &v) == 1) s->taskbar_autohide = v ? 1 : 0;
        else if (sscanf(line, "notify_allowed=%d", &v) == 1) s->notify_allowed = v ? 1 : 0;
        else if (sscanf(line, "show_seconds=%d", &v) == 1) s->show_seconds = v ? 1 : 0;
        else if (sscanf(line, "sound=%d", &v) == 1) s->sound = v ? 1 : 0;
        else if (sscanf(line, "volume=%d", &v) == 1 && v >= 0 && v <= 100) s->volume = v;
        else if (sscanf(line, "muted=%d", &v) == 1) s->muted = v ? 1 : 0;
        else if (sscanf(line, "net_on=%d", &v) == 1) s->net_on = v ? 1 : 0;
        else if (sscanf(line, "timeout_min=%d", &v) == 1 && (v == 0 || v == 1 || v == 5 || v == 15))
            s->timeout_min = v;
        else if (sscanf(line, "lang=%d", &v) == 1) s->lang = v ? 1 : 0;
        else if (sscanf(line, "update_check=%d", &v) == 1) s->update_check = v ? 1 : 0;
        else if (sscanf(line, "update_channel=%d", &v) == 1) s->update_channel = v ? 1 : 0;
        else if (sscanf(line, "net_services=%d", &v) == 1) s->net_services = v ? 1 : 0;
        else if (sscanf(line, "telemetry=%d", &v) == 1) s->telemetry = v ? 1 : 0;
        else if (sscanf(line, "store_online=%d", &v) == 1) s->store_online = v ? 1 : 0;
        else if (!strncmp(line, "user=", 5)) copy_user(s->user, sizeof(s->user), line + 5);
        if (!eol) break;
        p = eol + 1;
    }
    return 0;
}

void ui_settings_format(const UiSettings *s, char *out, size_t out_size) {
    if (!s || !out || out_size == 0) return;
    int theme = s->theme < 0 ? 0 : (s->theme > 2 ? 2 : s->theme);
    int pattern = s->pattern < 0 ? 0 : (s->pattern > 3 ? 3 : s->pattern);
    int vol = s->volume < 0 ? 0 : (s->volume > 100 ? 100 : s->volume);
    int tmo = (s->timeout_min == 1 || s->timeout_min == 5 || s->timeout_min == 15) ? s->timeout_min : 0;
    int tsz = s->taskbar_size < 0 ? 0 : (s->taskbar_size > 2 ? 2 : s->taskbar_size);
    char user[UI_USER_MAX + 1];
    copy_user(user, sizeof(user), s->user);
    snprintf(out, out_size,
             "theme=%d\npattern=%d\nanim=%d\nclock12=%d\naccent=%06x\n"
             "taskbar_top=%d\ntaskbar_size=%d\n"
             "taskbar_show_start=%d\ntaskbar_show_status=%d\ntaskbar_show_bell=%d\ntaskbar_show_clock=%d\ntaskbar_autohide=%d\n"
             "notify_allowed=%d\nshow_seconds=%d\nsound=%d\nvolume=%d\n"
             "muted=%d\nnet_on=%d\ntimeout_min=%d\nlang=%d\nuser=%s\n"
             "update_check=%d\nupdate_channel=%d\nnet_services=%d\ntelemetry=%d\nstore_online=%d\n",
             theme, pattern, s->anim ? 1 : 0, s->clock12 ? 1 : 0, s->accent & 0xffffffu,
             s->taskbar_top ? 1 : 0, tsz,
             s->taskbar_show_start ? 1 : 0, s->taskbar_show_status ? 1 : 0,
             s->taskbar_show_bell ? 1 : 0, s->taskbar_show_clock ? 1 : 0, s->taskbar_autohide ? 1 : 0,
             s->notify_allowed ? 1 : 0, s->show_seconds ? 1 : 0,
             s->sound ? 1 : 0, vol, s->muted ? 1 : 0, s->net_on ? 1 : 0, tmo, s->lang ? 1 : 0, user,
             s->update_check ? 1 : 0, s->update_channel ? 1 : 0, s->net_services ? 1 : 0,
             s->telemetry ? 1 : 0, s->store_online ? 1 : 0);
}

int ui_fmt_clock_ex(int hour, int minute, int second, int use12h, int with_seconds,
                    char *out, size_t out_size) {
    if (!out || out_size == 0) return -1;
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
        out[0] = 0;
        return -1;
    }
    int n;
    if (!use12h) {
        n = with_seconds ? snprintf(out, out_size, "%02d:%02d:%02d", hour, minute, second)
                         : snprintf(out, out_size, "%02d:%02d", hour, minute);
    } else {
        const char *suffix = hour < 12 ? "AM" : "PM";
        int h12 = hour % 12;
        if (h12 == 0) h12 = 12;
        n = with_seconds ? snprintf(out, out_size, "%d:%02d:%02d %s", h12, minute, second, suffix)
                         : snprintf(out, out_size, "%d:%02d %s", h12, minute, suffix);
    }
    return (n > 0 && (size_t)n < out_size) ? 0 : -1;
}

const char *ui_weekday_short_lang(int weekday, int lang) {
    static const char *de[] = { "So", "Mo", "Di", "Mi", "Do", "Fr", "Sa" };
    static const char *en[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    if (weekday < 0 || weekday > 6) return "??";
    return lang ? en[weekday] : de[weekday];
}

int ui_fmt_date(int weekday, int day, int month, int year, int lang, char *out, size_t out_size) {
    if (!out || out_size == 0) return -1;
    if (weekday < 0 || weekday > 6 || day < 1 || day > 31 || month < 1 || month > 12) {
        out[0] = 0;
        return -1;
    }
    int n = snprintf(out, out_size, "%s, %02d.%02d.%04d", ui_weekday_short_lang(weekday, lang),
                     day, month, year);
    return (n > 0 && (size_t)n < out_size) ? 0 : -1;
}

void ui_work_area(int screen_h, int taskbar_top, int top_bar, int task_bar_height,
                  int *work_y, int *work_h) {
    int h = screen_h - top_bar - task_bar_height;
    if (h < 0) h = 0;
    if (work_y) *work_y = top_bar + (taskbar_top ? task_bar_height : 0);
    if (work_h) *work_h = h;
}

int ui_idle_expired(long last_activity_ms, long now_ms, int timeout_min) {
    if (timeout_min <= 0) return 0;
    if (now_ms < last_activity_ms) return 0;
    return (now_ms - last_activity_ms) >= (long)timeout_min * 60000L;
}

int ui_net_transition(int was_up, int is_up) {
    if (was_up < 0) return 0;              /* first sample: nothing to report */
    if (was_up == is_up) return 0;
    return is_up ? 1 : -1;
}

/* ---------- 0.1.0-beta.12: network text, volume, calendar ---------- */
int ui_net_signal_bars(int quality) {
    if (quality <= 0) return 0;
    if (quality < 25) return 1;
    if (quality < 50) return 2;
    if (quality < 75) return 3;
    return 4;
}

void ui_net_line(const UiNetInfo *n, int lang, char *out, size_t out_size) {
    if (!out || out_size == 0) return;
    out[0] = 0;
    if (!n || n->kind == UI_NET_NONE) {
        snprintf(out, out_size, "%s", lang ? "No network" : "Kein Netz");
        return;
    }
    if (!n->enabled) {
        snprintf(out, out_size, "%s", lang ? "Network off" : "Netz aus");
        return;
    }
    if (n->kind == UI_NET_WIFI) {
        if (!n->up) {
            snprintf(out, out_size, "%s", lang ? "Wi-Fi disconnected" : "WLAN getrennt");
            return;
        }
        int sig = n->signal < 0 ? 0 : (n->signal > 100 ? 100 : n->signal);
        if (n->ssid[0]) snprintf(out, out_size, "WLAN %s %d%%", n->ssid, sig);
        else snprintf(out, out_size, "WLAN %d%%", sig);
        return;
    }
    if (n->up) snprintf(out, out_size, "%s", lang ? "LAN connected" : "LAN verbunden");
    else snprintf(out, out_size, "%s", lang ? "LAN disconnected" : "LAN getrennt");
}

void ui_net_hint(const UiNetInfo *n, int lang, char *out, size_t out_size) {
    if (!out || out_size == 0) return;
    out[0] = 0;
    if (!n || n->kind == UI_NET_NONE) {
        snprintf(out, out_size, "%s", lang ? "No network interface found" : "Kein Netzwerkanschluss gefunden");
        return;
    }
    if (!n->enabled) {
        snprintf(out, out_size, "%s", lang ? "Connection is switched off." : "Verbindung ist ausgeschaltet.");
        return;
    }
    if (n->kind == UI_NET_WIFI) {
        if (!n->up) { snprintf(out, out_size, "%s", lang ? "Not connected" : "Nicht verbunden"); return; }
        int sig = n->signal < 0 ? 0 : (n->signal > 100 ? 100 : n->signal);
        snprintf(out, out_size, "%s %d%%", lang ? "Signal" : "Signal", sig);
        return;
    }
    if (!n->up) snprintf(out, out_size, "%s", lang ? "No cable connected" : "Kein Kabel angeschlossen");
}

int ui_volume_effective(int volume, int muted) {
    if (muted) return 0;
    if (volume < 0) return 0;
    if (volume > 100) return 100;
    return volume;
}

/* ---------- network settings area ---------- */
static void net_copy(char *dst, size_t n, const char *src, size_t len) {
    if (!dst || n == 0) return;
    if (!src) { dst[0] = 0; return; }
    if (len >= n) len = n - 1;
    memcpy(dst, src, len);
    dst[len] = 0;
}

static int net_bool(const char *v) {
    return v && (v[0] == '1' || v[0] == 't' || v[0] == 'T' || v[0] == 'y' || v[0] == 'Y');
}

int ui_net_status_parse(const char *text, UiNetStatus *out) {
    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    out->wifi_enabled = 1;
    out->wifi_signal = -1;
    snprintf(out->lan_method, sizeof(out->lan_method), "none");
    if (!text) return 0;
    const char *p = text;
    int fields = 0;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        if (len && p[len - 1] == '\r') len--;
        char line[320];
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = 0;
        char *eq = strchr(line, '=');
        if (eq) {
            *eq = 0;
            const char *k = line, *v = eq + 1;
            if (!strcmp(k, "wifi_present")) { out->wifi_present = net_bool(v); fields++; }
            else if (!strcmp(k, "wifi_enabled")) { out->wifi_enabled = net_bool(v); fields++; }
            else if (!strcmp(k, "wifi_connected")) { out->wifi_connected = net_bool(v); fields++; }
            else if (!strcmp(k, "wifi_iface")) { net_copy(out->wifi_iface, sizeof(out->wifi_iface), v, strlen(v)); fields++; }
            else if (!strcmp(k, "wifi_ssid")) { net_copy(out->wifi_ssid, sizeof(out->wifi_ssid), v, strlen(v)); fields++; }
            else if (!strcmp(k, "wifi_signal")) {
                char *end = NULL;
                long sig = strtol(v, &end, 10);
                if (end == v || (end && *end)) sig = -1;
                if (sig < 0) sig = -1;
                if (sig > 100) sig = 100;
                out->wifi_signal = (int)sig;
                fields++;
            }
            else if (!strcmp(k, "lan_iface")) { net_copy(out->lan_iface, sizeof(out->lan_iface), v, strlen(v)); fields++; }
            else if (!strcmp(k, "lan_up")) { out->lan_up = net_bool(v); fields++; }
            else if (!strcmp(k, "lan_ip")) { net_copy(out->lan_ip, sizeof(out->lan_ip), v, strlen(v)); fields++; }
            else if (!strcmp(k, "lan_method")) {
                net_copy(out->lan_method, sizeof(out->lan_method), v, strlen(v));
                if (strcmp(out->lan_method, "dhcp") && strcmp(out->lan_method, "static"))
                    snprintf(out->lan_method, sizeof(out->lan_method), "none");
                fields++;
            }
        }
        p = e ? e + 1 : p + strlen(p);
    }
    out->fields = fields;
    return fields;
}

int ui_net_scan_parse(const char *text, UiWifiNet *out, int max) {
    if (!text || !out || max <= 0) return 0;
    memset(out, 0, sizeof(*out) * (size_t)max);
    int n = 0;
    const char *p = text;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        if (len && p[len - 1] == '\r') len--;
        char line[320];
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = 0;
        p = e ? e + 1 : p + strlen(p);
        if (strncmp(line, "NET\t", 4) != 0) continue;
        char *f[6] = {0};
        int nf = 0;
        char *q = line;
        while (nf < 6) {
            f[nf++] = q;
            char *tab = strchr(q, '\t');
            if (!tab) break;
            *tab = 0;
            q = tab + 1;
        }
        if (nf < 6 || !f[1][0]) continue;
        int sig = atoi(f[2]);
        if (sig < 0) sig = 0;
        if (sig > 100) sig = 100;
        int secure = net_bool(f[3]), saved = net_bool(f[4]), conn = net_bool(f[5]);
        int found = -1;
        for (int i = 0; i < n; i++) {
            if (!strcmp(out[i].ssid, f[1])) { found = i; break; }
        }
        if (found >= 0) {
            if (sig > out[found].signal) out[found].signal = sig;
            out[found].secure |= secure;
            out[found].saved |= saved;
            out[found].connected |= conn;
            continue;
        }
        if (n >= max) continue;
        net_copy(out[n].ssid, sizeof(out[n].ssid), f[1], strlen(f[1]));
        out[n].signal = sig;
        out[n].secure = secure;
        out[n].saved = saved;
        out[n].connected = conn;
        n++;
    }
    return n;
}

int ui_net_saved_parse(const char *text, char (*out)[UI_NET_SSID_MAX], int max) {
    if (!text || !out || max <= 0) return 0;
    memset(out, 0, (size_t)UI_NET_SSID_MAX * (size_t)max);
    int n = 0;
    const char *p = text;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        if (len && p[len - 1] == '\r') len--;
        char line[320];
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = 0;
        p = e ? e + 1 : p + strlen(p);
        if (strncmp(line, "SAVED\t", 6) != 0) continue;
        const char *ssid = line + 6;
        if (!ssid[0]) continue;
        int dup = 0;
        for (int i = 0; i < n; i++) if (!strcmp(out[i], ssid)) { dup = 1; break; }
        if (dup || n >= max) continue;
        net_copy(out[n], UI_NET_SSID_MAX, ssid, strlen(ssid));
        n++;
    }
    return n;
}

void ui_net_reply_error(const char *text, char *out, size_t out_size) {
    if (!out || out_size == 0) return;
    out[0] = 0;
    if (!text) return;
    const char *p = text;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        if (len && p[len - 1] == '\r') len--;
        if (len > 4 && !strncmp(p, "ERR\t", 4)) {
            const char *c = p + 4;
            size_t cl = len - 4;
            for (size_t i = 0; i < cl; i++) if (c[i] == '\t') { cl = i; break; }
            net_copy(out, out_size, c, cl);
            return;
        }
        p = e ? e + 1 : p + strlen(p);
    }
}

void ui_net_error_text(const char *code, int lang, char *out, size_t out_size) {
    if (!out || out_size == 0) return;
    out[0] = 0;
    const char *c = code ? code : "";
    if (!strcmp(c, "no_wifi"))
        snprintf(out, out_size, "%s", lang ? "No Wi-Fi module found." : "Kein WLAN-Modul gefunden.");
    else if (!strcmp(c, "wifi_off"))
        snprintf(out, out_size, "%s", lang ? "Wi-Fi is switched off." : "WLAN ist ausgeschaltet.");
    else if (!strcmp(c, "auth_failed"))
        snprintf(out, out_size, "%s", lang ? "Connection failed. Check the password." : "Anmeldung fehlgeschlagen. Passwort prüfen.");
    else if (!strcmp(c, "bad_password"))
        snprintf(out, out_size, "%s", lang ? "Password: 8 to 63 characters." : "Passwort: 8 bis 63 Zeichen.");
    else if (!strcmp(c, "bad_ssid"))
        snprintf(out, out_size, "%s", lang ? "Invalid network name." : "Ungueltiger Netzwerkname.");
    else if (!strcmp(c, "dhcp_failed"))
        snprintf(out, out_size, "%s", lang ? "Connected, but no IP address via DHCP." : "Verbunden, aber keine IP-Adresse per DHCP erhalten.");
    else if (!strcmp(c, "missing_tools"))
        snprintf(out, out_size, "%s", lang ? "Wi-Fi tools are missing (iw, wpa_supplicant)." : "WLAN-Werkzeuge fehlen (iw, wpa_supplicant).");
    else if (!strcmp(c, "wpa_failed"))
        snprintf(out, out_size, "%s", lang ? "Wi-Fi service could not be started." : "WLAN-Dienst konnte nicht gestartet werden.");
    else if (!strcmp(c, "scan_failed"))
        snprintf(out, out_size, "%s", lang ? "Wi-Fi scan failed." : "WLAN-Suche fehlgeschlagen.");
    else if (!strcmp(c, "forget_failed"))
        snprintf(out, out_size, "%s", lang ? "Network could not be forgotten." : "Netzwerk konnte nicht vergessen werden.");
    else if (!c[0])
        snprintf(out, out_size, "%s", lang ? "Operation failed." : "Vorgang fehlgeschlagen.");
    else
        snprintf(out, out_size, "%s: %s", lang ? "Error" : "Fehler", c);
}

void ui_net_lan_line(const UiNetStatus *s, int lang, char *out, size_t out_size) {
    if (!out || out_size == 0) return;
    out[0] = 0;
    if (!s || !s->lan_iface[0]) {
        snprintf(out, out_size, "%s", lang ? "No LAN adapter found." : "Kein LAN-Adapter gefunden.");
        return;
    }
    if (!s->lan_up || !s->lan_ip[0]) {
        snprintf(out, out_size, "%s", lang ? "LAN (cable) · disconnected" : "LAN (Kabel) · Getrennt");
        return;
    }
    const char *method = !strcmp(s->lan_method, "dhcp") ? "DHCP"
                       : (!strcmp(s->lan_method, "static") ? (lang ? "static" : "Statisch") : (lang ? "unknown" : "unbekannt"));
    snprintf(out, out_size, lang ? "LAN (cable) · %s · IP %s" : "LAN (Kabel) · %s · IP %s", method, s->lan_ip);
}

void ui_net_wifi_line(const UiNetStatus *s, int lang, char *out, size_t out_size) {
    if (!out || out_size == 0) return;
    out[0] = 0;
    if (!s || !s->wifi_present) {
        snprintf(out, out_size, "%s", lang ? "No Wi-Fi module found." : "Kein WLAN-Modul gefunden.");
        return;
    }
    if (!s->wifi_enabled) {
        snprintf(out, out_size, "%s", lang ? "Wi-Fi is switched off." : "WLAN ist ausgeschaltet.");
        return;
    }
    if (s->wifi_connected && s->wifi_ssid[0]) {
        int sig = s->wifi_signal < 0 ? 0 : (s->wifi_signal > 100 ? 100 : s->wifi_signal);
        snprintf(out, out_size, lang ? "Connected to %s (%d%%)" : "Verbunden mit %s (%d %%)", s->wifi_ssid, sig);
        return;
    }
    snprintf(out, out_size, "%s", lang ? "Wi-Fi disconnected" : "WLAN getrennt");
}

int ui_net_password_check(const char *password, int secure) {
    const char *p = password ? password : "";
    size_t n = strlen(p);
    if (!n) return secure ? 1 : 0;
    if (n < 8) return 1;
    if (n > 63) return 2;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)p[i];
        if (c < 0x20 || c == 0x7f) return 3;
    }
    return 0;
}

void ui_net_status_apply(const UiNetStatus *s, int net_on, UiNetInfo *info) {
    if (!info) return;
    memset(info, 0, sizeof(*info));
    info->kind = UI_NET_NONE;
    info->enabled = net_on ? 1 : 0;
    info->signal = -1;
    if (!s) return;
    if (s->wifi_present && s->wifi_enabled && s->wifi_connected) {
        info->kind = UI_NET_WIFI;
        info->up = 1;
        info->signal = s->wifi_signal;
        net_copy(info->iface, sizeof(info->iface), s->wifi_iface, strlen(s->wifi_iface));
        net_copy(info->ssid, sizeof(info->ssid), s->wifi_ssid, strlen(s->wifi_ssid));
    } else if (s->lan_up && s->lan_ip[0]) {
        info->kind = UI_NET_LAN;
        info->up = 1;
        net_copy(info->iface, sizeof(info->iface), s->lan_iface, strlen(s->lan_iface));
    } else if (s->wifi_present && s->wifi_iface[0]) {
        info->kind = UI_NET_WIFI;
        net_copy(info->iface, sizeof(info->iface), s->wifi_iface, strlen(s->wifi_iface));
    } else if (s->lan_iface[0]) {
        info->kind = UI_NET_LAN;
        net_copy(info->iface, sizeof(info->iface), s->lan_iface, strlen(s->lan_iface));
    }
}

static int cal_leap(int year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int ui_cal_days_in_month(int year, int month) {
    static const int days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month < 1 || month > 12) return 0;
    if (month == 2 && cal_leap(year)) return 29;
    return days[month - 1];
}

int ui_cal_first_weekday(int year, int month) {
    /* Sakamoto: day 1 of the month, 0 = Sunday; result shifted to Monday = 0. */
    static const int t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    if (month < 1 || month > 12) return 0;
    int y = year;
    if (month < 3) y -= 1;
    int w = (y + y / 4 - y / 100 + y / 400 + t[month - 1] + 1) % 7;
    if (w < 0) w += 7;
    return (w + 6) % 7;
}

/* Step the calendar view by delta months. Keeps the month in 1..12 and the
 * year in 1..9999; returns 0 on success and -1 for invalid input. */
int ui_cal_month_step(int year, int month, int delta, int *out_year, int *out_month) {
    if (year < 1 || year > 9999 || month < 1 || month > 12) return -1;
    int idx = year * 12 + (month - 1) + delta;
    if (idx < 0) return -1;
    int ny = idx / 12, nm = idx % 12 + 1;
    if (ny < 1 || ny > 9999) return -1;
    if (out_year) *out_year = ny;
    if (out_month) *out_month = nm;
    return 0;
}

/* ---------- 0.1.0-beta.21: screenshot helpers ---------- */
int ui_screenshot_name(long now_s, char *out, size_t out_size) {
    if (!out || out_size == 0) return -1;
    out[0] = 0;
    time_t t = (time_t)now_s;
    struct tm tm;
    if (!localtime_r(&t, &tm)) return -1;
    int n = snprintf(out, out_size, "Bildschirmfoto-%04d%02d%02d-%02d%02d%02d.ppm",
                     tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    if (n < 0 || (size_t)n >= out_size) {
        out[0] = 0;
        return -1;
    }
    return 0;
}

static uint8_t fb_chan(uint32_t px, int off, int bits) {
    uint32_t mask = (1u << bits) - 1u;
    uint32_t v = (px >> off) & mask;
    if (bits == 8) return (uint8_t)v;
    return (uint8_t)((v * 255u + mask / 2u) / mask);
}

int ui_fb_to_rgb(const uint8_t *fb, int w, int h, int line_len, int bpp,
                 int r_off, int g_off, int b_off, int r_bits, int g_bits, int b_bits,
                 uint8_t *rgb) {
    if (!fb || !rgb || w <= 0 || h <= 0) return -1;
    if (bpp != 16 && bpp != 24 && bpp != 32) return -1;
    int bytes = bpp / 8;
    if (line_len < w * bytes) return -1;
    int offs[3] = { r_off, g_off, b_off };
    int bits[3] = { r_bits, g_bits, b_bits };
    for (int i = 0; i < 3; i++) {
        if (offs[i] < 0 || bits[i] < 1 || bits[i] > 8 || offs[i] + bits[i] > bpp) return -1;
    }
    for (int y = 0; y < h; y++) {
        const uint8_t *row = fb + (size_t)y * (size_t)line_len;
        uint8_t *dst = rgb + (size_t)y * (size_t)w * 3u;
        for (int x = 0; x < w; x++) {
            const uint8_t *p = row + (size_t)x * (size_t)bytes;
            uint32_t px = (uint32_t)p[0] | ((uint32_t)p[1] << 8);
            if (bytes >= 3) px |= (uint32_t)p[2] << 16;
            if (bytes == 4) px |= (uint32_t)p[3] << 24;
            dst[x * 3 + 0] = fb_chan(px, offs[0], bits[0]);
            dst[x * 3 + 1] = fb_chan(px, offs[1], bits[1]);
            dst[x * 3 + 2] = fb_chan(px, offs[2], bits[2]);
        }
    }
    return 0;
}

const char *ui_month_name(int month, int lang) {
    static const char *de[12] = { "Januar", "Februar", "März", "April", "Mai", "Juni",
                                  "Juli", "August", "September", "Oktober", "November", "Dezember" };
    static const char *en[12] = { "January", "February", "March", "April", "May", "June",
                                  "July", "August", "September", "October", "November", "December" };
    if (month < 1 || month > 12) return "";
    return lang ? en[month - 1] : de[month - 1];
}

/* ---------- 0.1.0-beta.13: taskbar grouping, state flags, preview place ---------- */
int ui_win_group(int win_id, int files_id, int files2_id) {
    return win_id == files2_id ? files_id : win_id;
}

int ui_task_group(const UiWinMan *m, int win_id, int files_id, int files2_id, int *out, int max) {
    if (!m || !out || max <= 0) return 0;
    if (win_id < 0 || win_id >= UI_WIN_MAX || !m->w[win_id].exists) return 0;
    int grp = ui_win_group(win_id, files_id, files2_id);
    int n = 0;
    for (int k = m->nz - 1; k >= 0 && n < max; k--) {
        int id = m->z[k];
        if (id < 0 || id >= UI_WIN_MAX || !m->w[id].exists) continue;
        if (ui_win_group(id, files_id, files2_id) != grp) continue;
        out[n++] = id;
    }
    return n;
}

int ui_win_state_flags(const UiWinMan *m, int id) {
    if (!m || id < 0 || id >= UI_WIN_MAX || !m->w[id].exists) return 0;
    int f = 4;
    if (m->active == id) f |= 1;
    if (m->w[id].minimized) f |= 2;
    return f;
}

void ui_preview_place(int btn_x, int btn_w, int panel_w, int panel_h, int screen_w, int screen_h,
                      int taskbar_top, int top_h, int task_h, int *x, int *y) {
    int px = btn_x + (btn_w - panel_w) / 2;
    if (px < 8) px = 8;
    if (px + panel_w > screen_w - 8) px = screen_w - 8 - panel_w;
    if (px < 0) px = 0;
    int py = taskbar_top ? task_h + top_h + 4 : screen_h - task_h - panel_h;
    if (py < 0) py = 0;
    if (x) *x = px;
    if (y) *y = py;
}

int ui_update_notice(const char *old_version, const char *new_version, char *out, size_t out_size) {
    if (out && out_size) out[0] = 0;
    if (!old_version || !new_version || !old_version[0] || !new_version[0]) return 0;
    if (!strcmp(old_version, new_version)) return 0;
    if (out && out_size)
        snprintf(out, out_size, "ValeOS %s ist aktiv (vorher %s).", new_version, old_version);
    return 1;
}

/* ---------- notifications ---------- */
void ui_notify_init(UiNotifyCenter *c) {
    if (!c) return;
    memset(c, 0, sizeof(*c));
}

static void notice_copy(char *dst, size_t n, const char *src) {
    if (!dst || n == 0) return;
    if (!src) src = "";
    snprintf(dst, n, "%s", src);
}

int ui_notify_push(UiNotifyCenter *c, const char *app, const char *title, const char *body,
                   int kind, int hhmm) {
    if (!c) return 0;
    int last = c->count;
    if (last >= UI_NOTIFY_MAX) last = UI_NOTIFY_MAX - 1;
    else c->count++;
    for (int i = last; i > 0; i--) c->n[i] = c->n[i - 1];
    UiNotice *e = &c->n[0];
    memset(e, 0, sizeof(*e));
    e->used = 1;
    e->unread = 1;
    e->kind = kind < 0 ? 0 : (kind > 2 ? 2 : kind);
    e->hhmm = hhmm;
    notice_copy(e->app, sizeof(e->app), app);
    notice_copy(e->title, sizeof(e->title), title);
    notice_copy(e->body, sizeof(e->body), body);
    return c->dnd ? 0 : 1;
}

int ui_notify_dismiss(UiNotifyCenter *c, int idx) {
    if (!c || idx < 0 || idx >= c->count) return -1;
    for (int i = idx; i < c->count - 1; i++) c->n[i] = c->n[i + 1];
    c->count--;
    memset(&c->n[c->count], 0, sizeof(c->n[0]));
    return c->count;
}

void ui_notify_clear(UiNotifyCenter *c) {
    if (!c) return;
    int dnd = c->dnd;
    memset(c, 0, sizeof(*c));
    c->dnd = dnd;
}

void ui_notify_mark_read(UiNotifyCenter *c, int idx) {
    if (!c || idx < 0 || idx >= c->count) return;
    c->n[idx].unread = 0;
}

int ui_notify_unread(const UiNotifyCenter *c) {
    if (!c) return 0;
    int n = 0;
    for (int i = 0; i < c->count; i++) if (c->n[i].unread) n++;
    return n;
}

void ui_notify_set_dnd(UiNotifyCenter *c, int on) {
    if (c) c->dnd = on ? 1 : 0;
}

/* ---------- password change ---------- */
int ui_password_change_check(const char *conf_text, const char *old_pw, const char *new_pw,
                             const char *repeat) {
    if (!conf_text) return UI_PWCHANGE_NO_RECORD;
    if (!old_pw || !old_pw[0]) return UI_PWCHANGE_OLD_WRONG;
    int chk = ui_password_check(old_pw, conf_text);
    if (chk < 0) return UI_PWCHANGE_NO_RECORD;
    if (chk == 0) return UI_PWCHANGE_OLD_WRONG;
    if (!new_pw || !repeat || strcmp(new_pw, repeat) != 0) return UI_PWCHANGE_MISMATCH;
    if (!ui_password_valid(new_pw)) return UI_PWCHANGE_INVALID;
    if (!strcmp(old_pw, new_pw)) return UI_PWCHANGE_SAME;
    return UI_PWCHANGE_OK;
}

/* ---------- ambient background dots ---------- */
void ui_anim_init(UiDot *dots, int count, int width, int height, int size) {
    static const int dxs[UI_ANIM_DOTS] = { 1, -1, 1, -1, 1, -1 };
    static const int dys[UI_ANIM_DOTS] = { 0, 1, 0, -1, 1, 0 };
    if (!dots || count <= 0) return;
    if (size < 1) size = 1;
    if (width < size) width = size;
    if (height < size) height = size;
    int span_x = width - size, span_y = height - size;
    for (int i = 0; i < count; i++) {
        /* x spreads evenly; y uses a different stride so the dots do not sit
         * on one diagonal line. */
        dots[i].x = span_x * (i + 1) / (count + 1);
        dots[i].y = span_y * (i * 5 + 2) / (6 * count);
        dots[i].dx = dxs[i % UI_ANIM_DOTS];
        dots[i].dy = dys[i % UI_ANIM_DOTS];
    }
}

void ui_anim_step(UiDot *dots, int count, int width, int height, int size) {
    if (!dots || count <= 0) return;
    if (size < 1) size = 1;
    if (width < size) width = size;
    if (height < size) height = size;
    int span_x = width - size, span_y = height - size;
    for (int i = 0; i < count; i++) {
        UiDot *d = &dots[i];
        d->x += d->dx;
        d->y += d->dy;
        if (d->x < 0) { d->x = 0; d->dx = -d->dx; }
        else if (d->x > span_x) { d->x = span_x; d->dx = -d->dx; }
        if (d->y < 0) { d->y = 0; d->dy = -d->dy; }
        else if (d->y > span_y) { d->y = span_y; d->dy = -d->dy; }
    }
}

/* ---------- SHA-256 (FIPS 180-4), self-contained for password hashes ---------- */
typedef struct {
    unsigned h[8];
    unsigned long long bits;
    unsigned char buf[64];
    size_t n;
} Sha256;

static const unsigned sha_k[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

static unsigned rotr32(unsigned x, int n) { return (x >> n) | (x << (32 - n)); }

static void sha256_block(Sha256 *s, const unsigned char *p) {
    unsigned w[64];
    for (int i = 0; i < 16; i++)
        w[i] = ((unsigned)p[i * 4] << 24) | ((unsigned)p[i * 4 + 1] << 16) |
               ((unsigned)p[i * 4 + 2] << 8) | (unsigned)p[i * 4 + 3];
    for (int i = 16; i < 64; i++) {
        unsigned s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        unsigned s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    unsigned a = s->h[0], b = s->h[1], c = s->h[2], d = s->h[3];
    unsigned e = s->h[4], f = s->h[5], g = s->h[6], h = s->h[7];
    for (int i = 0; i < 64; i++) {
        unsigned S1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
        unsigned ch = (e & f) ^ (~e & g);
        unsigned t1 = h + S1 + ch + sha_k[i] + w[i];
        unsigned S0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
        unsigned maj = (a & b) ^ (a & c) ^ (b & c);
        unsigned t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d;
    s->h[4] += e; s->h[5] += f; s->h[6] += g; s->h[7] += h;
}

static void sha256_init(Sha256 *s) {
    static const unsigned iv[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u,
    };
    for (int i = 0; i < 8; i++) s->h[i] = iv[i];
    s->bits = 0;
    s->n = 0;
}

static void sha256_update(Sha256 *s, const void *data, size_t len) {
    const unsigned char *p = (const unsigned char *)data;
    s->bits += (unsigned long long)len * 8u;
    while (len > 0) {
        size_t take = 64 - s->n;
        if (take > len) take = len;
        memcpy(s->buf + s->n, p, take);
        s->n += take;
        p += take;
        len -= take;
        if (s->n == 64) { sha256_block(s, s->buf); s->n = 0; }
    }
}

static void sha256_final(Sha256 *s, unsigned char out[32]) {
    unsigned long long bits = s->bits;
    s->buf[s->n++] = 0x80;
    if (s->n > 56) {
        while (s->n < 64) s->buf[s->n++] = 0;
        sha256_block(s, s->buf);
        s->n = 0;
    }
    while (s->n < 56) s->buf[s->n++] = 0;
    for (int i = 0; i < 8; i++) s->buf[56 + i] = (unsigned char)(bits >> (56 - i * 8));
    sha256_block(s, s->buf);
    s->n = 0;
    for (int i = 0; i < 8; i++) {
        out[i * 4] = (unsigned char)(s->h[i] >> 24);
        out[i * 4 + 1] = (unsigned char)(s->h[i] >> 16);
        out[i * 4 + 2] = (unsigned char)(s->h[i] >> 8);
        out[i * 4 + 3] = (unsigned char)(s->h[i]);
    }
}

/* ---------- login password ---------- */
static int lower_hex_n(const char *s, size_t n) {
    if (!s) return 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return 0;
    }
    return 1;
}

int ui_password_salt_valid(const char *salt) {
    return salt && strlen(salt) == 16 && lower_hex_n(salt, 16);
}

static int g_pw_min = UI_PW_MIN;

int ui_password_min_length(void) {
    return g_pw_min;
}

int ui_password_parse_min_length(const char *text) {
    if (!text) return 0;
    const char *p = text;
    while (*p) {
        const char *line = p;
        while (*p && *p != '\n') p++;
        size_t len = (size_t)(p - line);
        if (*p == '\n') p++;
        while (len && (line[0] == ' ' || line[0] == '\t')) { line++; len--; }
        if (len < 19 || strncmp(line, "password_min_length", 19) != 0) continue;
        const char *q = line + 19;
        size_t rem = len - 19;
        while (rem && (*q == ' ' || *q == '\t')) { q++; rem--; }
        if (!rem || *q != '=') continue;
        q++; rem--;
        while (rem && (*q == ' ' || *q == '\t')) { q++; rem--; }
        char vb[16];
        size_t vn = 0;
        while (rem && *q >= '0' && *q <= '9' && vn + 1 < sizeof(vb)) { vb[vn++] = *q++; rem--; }
        vb[vn] = 0;
        while (rem && (*q == ' ' || *q == '\t' || *q == '\r')) { q++; rem--; }
        if (!vn || rem) continue;
        int v = atoi(vb);
        if (v >= UI_PW_MIN && v <= UI_PW_MAX) return v;
    }
    return 0;
}

int ui_password_set_min_length(int min) {
    if (min < UI_PW_MIN || min > UI_PW_MAX) return 0;
    g_pw_min = min;
    return 1;
}

static int password_chars_ok(const char *pw, int min) {
    if (!pw) return 0;
    size_t n = strlen(pw);
    if (n < (size_t)min || n > UI_PW_MAX) return 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)pw[i];
        if (c < 0x21 || c > 0x7e) return 0;
    }
    return 1;
}

int ui_password_valid(const char *pw) {
    return password_chars_ok(pw, g_pw_min);
}

void ui_password_mask(const char *pw, char *out, size_t out_size) {
    if (!out || out_size == 0) return;
    size_t len = pw ? strlen(pw) : 0;
    if (len > out_size - 1) len = out_size - 1;
    memset(out, '*', len);
    out[len] = 0;
}

int ui_password_hash(const char *pw, const char *salt, char *out, size_t out_size) {
    if (!pw || !out || out_size < 65 || !ui_password_salt_valid(salt)) return -1;
    unsigned char d[32];
    Sha256 s;
    sha256_init(&s);
    sha256_update(&s, salt, 16);
    sha256_update(&s, pw, strlen(pw));
    sha256_final(&s, d);
    for (int i = 1; i < UI_PW_ITER; i++) {
        sha256_init(&s);
        sha256_update(&s, d, 32);
        sha256_update(&s, salt, 16);
        sha256_final(&s, d);
    }
    static const char hexd[] = "0123456789abcdef";
    for (int i = 0; i < 32; i++) {
        out[i * 2] = hexd[d[i] >> 4];
        out[i * 2 + 1] = hexd[d[i] & 15];
    }
    out[64] = 0;
    return 0;
}

int ui_password_make_record(const char *pw, const char *salt, char *out, size_t out_size) {
    if (!out || !ui_password_valid(pw) || !ui_password_salt_valid(salt)) return -1;
    char h[65];
    if (ui_password_hash(pw, salt, h, sizeof(h)) != 0) return -1;
    int w = snprintf(out, out_size, "valeos-pw-v1 %s %s\n", salt, h);
    return (w > 0 && (size_t)w < out_size) ? 0 : -1;
}

int ui_password_parse(const char *text, UiPasswordRecord *rec) {
    if (!text || !rec) return -1;
    char tag[24] = {0}, salt[24] = {0}, hash[80] = {0};
    if (sscanf(text, "%23s %23s %79s", tag, salt, hash) != 3) return -1;
    if (strcmp(tag, "valeos-pw-v1") != 0 || !ui_password_salt_valid(salt)) return -1;
    if (strlen(hash) != 64 || !lower_hex_n(hash, 64)) return -1;
    memcpy(rec->salt, salt, 17);
    memcpy(rec->hash, hash, 65);
    return 0;
}

int ui_password_check(const char *pw, const char *conf_text) {
    if (!pw || !conf_text) return -1;
    UiPasswordRecord rec;
    if (ui_password_parse(conf_text, &rec) != 0) return -1;
    if (!password_chars_ok(pw, UI_PW_MIN)) return 0;
    char h[65];
    if (ui_password_hash(pw, rec.salt, h, sizeof(h)) != 0) return -1;
    unsigned diff = 0;
    for (int i = 0; i < 64; i++) diff |= (unsigned)(h[i] ^ rec.hash[i]);
    return diff == 0 ? 1 : 0;
}

void ui_lockout_reset(UiLockout *l) {
    if (!l) return;
    l->fails = 0;
    l->locked_until_ms = 0;
}

long ui_lockout_ms_left(const UiLockout *l, long now_ms) {
    if (!l || l->locked_until_ms <= now_ms) return 0;
    return l->locked_until_ms - now_ms;
}

int ui_lockout_is_locked(const UiLockout *l, long now_ms) {
    return ui_lockout_ms_left(l, now_ms) > 0;
}

int ui_lockout_tries_left(const UiLockout *l, long now_ms) {
    if (!l) return 0;
    if (ui_lockout_is_locked(l, now_ms)) return 0;
    int left = UI_LOCKOUT_MAX_TRIES - l->fails;
    return left < 0 ? 0 : left;
}

int ui_lockout_fail(UiLockout *l, long now_ms) {
    if (!l) return 0;
    long left = ui_lockout_ms_left(l, now_ms);
    if (left > 0) return (int)left;
    if (l->locked_until_ms != 0 && l->locked_until_ms <= now_ms) l->locked_until_ms = 0;
    l->fails++;
    if (l->fails >= UI_LOCKOUT_MAX_TRIES) {
        l->fails = 0;
        l->locked_until_ms = now_ms + UI_LOCKOUT_MS;
        return UI_LOCKOUT_MS;
    }
    return 0;
}

/* ---------- window manager ---------- */
static int wm_valid(int id) { return id >= 0 && id < UI_WIN_MAX; }

static void mru_remove(UiWinMan *m, int id) {
    int k = 0;
    for (int i = 0; i < m->nmru; i++) {
        if (m->mru[i] != id) m->mru[k++] = m->mru[i];
    }
    m->nmru = k;
}

static void mru_touch(UiWinMan *m, int id) {
    if (!wm_valid(id)) return;
    mru_remove(m, id);
    int n = m->nmru;
    if (n >= UI_WIN_MAX) n = UI_WIN_MAX - 1;
    for (int i = n; i > 0; i--) m->mru[i] = m->mru[i - 1];
    m->mru[0] = id;
    m->nmru = n + 1;
}

static void z_remove(UiWinMan *m, int id) {
    int k = 0;
    for (int i = 0; i < m->nz; i++) {
        if (m->z[i] != id) m->z[k++] = m->z[i];
    }
    m->nz = k;
}

static void z_top(UiWinMan *m, int id) {
    z_remove(m, id);
    if (m->nz < UI_WIN_MAX) m->z[m->nz++] = id;
}

static int top_non_min(const UiWinMan *m, int skip) {
    for (int k = m->nz - 1; k >= 0; k--) {
        int id = m->z[k];
        if (id == skip || !wm_valid(id)) continue;
        if (m->w[id].exists && !m->w[id].minimized) return id;
    }
    return -1;
}

static void set_active(UiWinMan *m, int id) {
    m->active = id;
    if (id >= 0) mru_touch(m, id);
}

void ui_wm_init(UiWinMan *m) {
    if (!m) return;
    memset(m, 0, sizeof(*m));
    m->active = -1;
}

int ui_wm_open(UiWinMan *m, int id, UiRect r) {
    if (!m || !wm_valid(id) || r.w <= 0 || r.h <= 0) return -1;
    UiWinState *w = &m->w[id];
    if (w->exists) { ui_wm_focus(m, id); return 0; }
    memset(w, 0, sizeof(*w));
    w->exists = 1;
    w->cur = r;
    w->restore = r;
    z_top(m, id);
    set_active(m, id);
    return 0;
}

void ui_wm_close(UiWinMan *m, int id) {
    if (!m || !wm_valid(id)) return;
    if (!m->w[id].exists) return;
    int was_active = m->active == id;
    z_remove(m, id);
    mru_remove(m, id);
    memset(&m->w[id], 0, sizeof(m->w[id]));
    if (was_active) set_active(m, top_non_min(m, -1));
}

void ui_wm_focus(UiWinMan *m, int id) {
    if (!m || !wm_valid(id) || !m->w[id].exists) return;
    m->w[id].minimized = 0;
    z_top(m, id);
    set_active(m, id);
}

void ui_wm_minimize(UiWinMan *m, int id) {
    if (!m || !wm_valid(id) || !m->w[id].exists) return;
    m->w[id].minimized = 1;
    if (m->active == id) set_active(m, top_non_min(m, id));
}

void ui_wm_minimize_all(UiWinMan *m) {
    if (!m) return;
    for (int id = 0; id < UI_WIN_MAX; id++) {
        if (m->w[id].exists) m->w[id].minimized = 1;
    }
    m->active = -1;
}

void ui_wm_task_click(UiWinMan *m, int id) {
    if (!m || !wm_valid(id) || !m->w[id].exists) return;
    if (m->w[id].minimized) ui_wm_focus(m, id);
    else if (m->active == id) ui_wm_minimize(m, id);
    else ui_wm_focus(m, id);
}

void ui_wm_snap(UiWinMan *m, int id, int edge, int screen_w, int screen_h,
                int top_bar, int task_bar_height) {
    if (!m || !wm_valid(id) || !m->w[id].exists) return;
    UiWinState *w = &m->w[id];
    int special = w->maximized || w->snap != 0;
    if (edge == UI_SNAP_NONE) {
        if (!special) return;
        UiRect r = w->restore;
        ui_clamp_window(&r.x, &r.y, r.w, r.h, screen_w, screen_h, top_bar, task_bar_height);
        w->cur = r;
        w->maximized = 0;
        w->snap = 0;
        return;
    }
    if (edge != UI_SNAP_MAX && edge != UI_SNAP_LEFT && edge != UI_SNAP_RIGHT &&
        !ui_snap_is_quarter(edge)) return;
    if (!special) w->restore = w->cur;
    UiRect nr = w->cur;
    ui_snap_rect(edge, screen_w, screen_h, top_bar, task_bar_height, &nr.x, &nr.y, &nr.w, &nr.h);
    w->cur = nr;
    w->maximized = edge == UI_SNAP_MAX ? 1 : 0;
    w->snap = (edge == UI_SNAP_LEFT || edge == UI_SNAP_RIGHT || ui_snap_is_quarter(edge)) ? edge : 0;
}

void ui_wm_move(UiWinMan *m, int id, int dx, int dy, int screen_w, int screen_h,
                int top_bar, int task_bar_height) {
    if (!m || !wm_valid(id) || !m->w[id].exists) return;
    UiWinState *w = &m->w[id];
    if (w->maximized || w->snap != 0) return;
    w->cur.x += dx;
    w->cur.y += dy;
    ui_clamp_window(&w->cur.x, &w->cur.y, w->cur.w, w->cur.h, screen_w, screen_h, top_bar, task_bar_height);
}

void ui_wm_resize(UiWinMan *m, int id, int edges, int dx, int dy, int screen_w, int screen_h,
                  int top_bar, int task_bar_height) {
    if (!m || !wm_valid(id) || !m->w[id].exists || edges == 0) return;
    UiWinState *w = &m->w[id];
    if (w->maximized || w->snap != 0) return;
    const int min_w = 420, min_h = 260;
    UiRect r = w->cur;
    if (edges & UI_RESIZE_RIGHT) {
        int nw = r.w + dx;
        if (nw < min_w) nw = min_w;
        int max_w = screen_w - r.x;
        if (max_w < min_w) max_w = min_w;
        if (nw > max_w) nw = max_w;
        r.w = nw;
    }
    if (edges & UI_RESIZE_LEFT) {
        int right = r.x + r.w;
        int nx = r.x + dx;
        int nw = right - nx;
        if (nw < min_w) { nw = min_w; nx = right - min_w; }
        if (nx < 0) { nx = 0; nw = right; }
        r.x = nx;
        r.w = nw;
    }
    if (edges & UI_RESIZE_BOTTOM) {
        int nh = r.h + dy;
        if (nh < min_h) nh = min_h;
        int max_h = screen_h - task_bar_height - r.y;
        if (max_h < min_h) max_h = min_h;
        if (nh > max_h) nh = max_h;
        r.h = nh;
    }
    if (edges & UI_RESIZE_TOP) {
        int bottom = r.y + r.h;
        int ny = r.y + dy;
        int nh = bottom - ny;
        if (nh < min_h) { nh = min_h; ny = bottom - min_h; }
        if (ny < top_bar) { ny = top_bar; nh = bottom - top_bar; }
        r.y = ny;
        r.h = nh;
    }
    w->cur = r;
}

int ui_wm_drop_edge(int pointer_x, int pointer_y, int screen_w, int top_bar) {
    if (pointer_x <= 6) return UI_SNAP_LEFT;
    if (pointer_x >= screen_w - 7) return UI_SNAP_RIGHT;
    if (pointer_y <= top_bar + 2) return UI_SNAP_MAX;
    return UI_SNAP_NONE;
}

int ui_wm_drop_edge_ex(int pointer_x, int pointer_y, int screen_w, int screen_h, int top_bar,
                       int task_bar_height) {
    const int zone = 96;
    int near_l = pointer_x <= zone, near_r = pointer_x >= screen_w - zone - 1;
    int near_t = pointer_y <= top_bar + zone, near_b = pointer_y >= screen_h - task_bar_height - zone - 1;
    if (near_l && near_t) return UI_SNAP_TL;
    if (near_r && near_t) return UI_SNAP_TR;
    if (near_l && near_b) return UI_SNAP_BL;
    if (near_r && near_b) return UI_SNAP_BR;
    return ui_wm_drop_edge(pointer_x, pointer_y, screen_w, top_bar);
}

int ui_wm_top_at(const UiWinMan *m, int x, int y) {
    if (!m) return -1;
    for (int k = m->nz - 1; k >= 0; k--) {
        int id = m->z[k];
        if (id < 0 || id >= UI_WIN_MAX) continue;
        const UiWinState *w = &m->w[id];
        if (!w->exists || w->minimized) continue;
        if (x >= w->cur.x && x < w->cur.x + w->cur.w &&
            y >= w->cur.y && y < w->cur.y + w->cur.h) return id;
    }
    return -1;
}

void ui_alt_tab_begin(const UiWinMan *m, UiAltTab *at) {
    if (!at) return;
    at->open = 0;
    at->idx = 0;
    if (!m || m->nmru <= 0) return;
    at->open = 1;
    int found = -1;
    for (int i = 0; i < m->nmru; i++) {
        if (m->mru[i] == m->active) { found = i; break; }
    }
    /* The first Tab selects the previous window (the one that was active
     * before); with no active window (all minimized) it picks the most recent. */
    at->idx = found >= 0 ? (found + 1) % m->nmru : 0;
}

void ui_alt_tab_next(const UiWinMan *m, UiAltTab *at, int dir) {
    if (!m || !at || !at->open || m->nmru <= 0) return;
    int n = m->nmru;
    int step = dir < 0 ? -1 : 1;
    at->idx = (at->idx + step + n) % n;
}

int ui_alt_tab_selected(const UiWinMan *m, const UiAltTab *at) {
    if (!m || !at || !at->open || at->idx < 0 || at->idx >= m->nmru) return -1;
    int id = m->mru[at->idx];
    return (wm_valid(id) && m->w[id].exists) ? id : -1;
}

int ui_alt_tab_commit(UiWinMan *m, UiAltTab *at) {
    int id = ui_alt_tab_selected(m, at);
    if (at) { at->open = 0; at->idx = 0; }
    if (m && id >= 0) ui_wm_focus(m, id);
    return id;
}

void ui_alt_tab_cancel(UiAltTab *at) {
    if (!at) return;
    at->open = 0;
    at->idx = 0;
}

/* ---------- start menu search ---------- */
int ui_filter_items(const UiSearchItem *items, int count, const char *query, int *out_indices) {
    int n = 0;
    if (!items || !out_indices) return 0;
    for (int i = 0; i < count; i++) {
        if (ui_text_matches(items[i].name, query) || ui_text_matches(items[i].keywords, query))
            out_indices[n++] = i;
    }
    return n;
}

/* ---------- 0.1.0-beta.14: partition table restore, taskbar button width ---------- */
int ui_backup_parse(const char *reply, UiBackup *out, int max) {
    if (!reply || !out || max <= 0) return 0;
    if (strncmp(reply, "OK|", 3) != 0) return 0;
    char *copy = strdup(reply);
    if (!copy) return 0;
    int n = 0;
    char *save = NULL;
    for (char *line = strtok_r(copy, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        size_t l = strlen(line);
        while (l && line[l - 1] == '\r') line[--l] = 0;
        if (strncmp(line, "BK|", 3) != 0) continue;
        char *f[6] = {0};
        int nf = 0;
        char *p = line;
        while (nf < 6) {
            f[nf++] = p;
            char *q = strchr(p, '|');
            if (!q) break;
            *q = 0;
            p = q + 1;
        }
        if (nf != 6) continue;
        const char *name = f[1], *disk = f[2], *stamp = f[3], *secs = f[4], *src = f[5];
        size_t nl = strlen(name), dl = strlen(disk), tl = strlen(stamp);
        if (nl < 1 || nl >= sizeof(out[0].name) || dl < 5 || dl >= sizeof(out[0].disk) ||
            strncmp(disk, "/dev/", 5) != 0 || strstr(disk, "..") || tl < 1 || tl >= sizeof(out[0].time))
            continue;
        char *end = NULL;
        long long s = strtoll(secs, &end, 10);
        if (!end || *end || s <= 0) continue;
        if (strcmp(src, "0") && strcmp(src, "1")) continue;
        int dup = 0;
        for (int i = 0; i < n; i++) if (!strcmp(out[i].name, name)) { dup = 1; break; }
        if (dup) continue;
        if (n >= max) break;
        UiBackup *b = &out[n];
        memset(b, 0, sizeof(*b));
        snprintf(b->name, sizeof(b->name), "%s", name);
        snprintf(b->disk, sizeof(b->disk), "%s", disk);
        snprintf(b->time, sizeof(b->time), "%s", stamp);
        b->sectors = s;
        b->source = src[0] == '1' ? 1 : 0;
        n++;
    }
    free(copy);
    return n;
}

int ui_backup_when(const char *stamp, char *out, size_t n) {
    if (!out || n == 0) return -1;
    if (!stamp) stamp = "";
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, se = 0, used = 0;
    int ok = strlen(stamp) == 16 &&
             sscanf(stamp, "%4d%2d%2dT%2d%2d%2dZ%n", &y, &mo, &d, &h, &mi, &se, &used) == 6 &&
             used == 16 && y >= 1970 && y <= 2999 && mo >= 1 && mo <= 12 && d >= 1 && d <= 31 &&
             h >= 0 && h <= 23 && mi >= 0 && mi <= 59 && se >= 0 && se <= 59;
    int w;
    if (ok)
        w = snprintf(out, n, "%02d.%02d.%04d, %02d:%02d UTC", d, mo, y, h, mi);
    else
        w = snprintf(out, n, "%s", stamp);
    if (w < 0 || (size_t)w >= n) return -1;
    return 0;
}

int ui_restore_token_ok(const char *token) {
    return token && strcmp(token, "WIEDERHERSTELLEN") == 0;
}

int ui_text_backspace(char *buf) {
    if (!buf) return 0;
    size_t n = strlen(buf);
    if (n == 0) return 0;
    n--;
    while (n && ((unsigned char)buf[n] & 0xC0) == 0x80) n--;
    buf[n] = 0;
    return (int)n;
}

int ui_format_uptime(long seconds, char *out, size_t out_size) {
    if (!out || out_size == 0) return 0;
    out[0] = 0;
    if (seconds < 0) seconds = 0;
    long d = seconds / 86400, h = (seconds / 3600) % 24, m = (seconds / 60) % 60;
    if (seconds < 60) snprintf(out, out_size, "< 1 min");
    else if (d > 0) snprintf(out, out_size, "%ld d %02ld h", d, h);
    else if (h > 0) snprintf(out, out_size, "%ld h %02ld min", h, m);
    else snprintf(out, out_size, "%ld min", m);
    return (int)strlen(out);
}

int ui_taskbar_btn_width(int count, int win_w) {
    const int base = 200, gap = 6, left = 96, right = 430, min_w = 40;
    if (count <= 0) return base;
    int avail = win_w - left - right;
    if (count * (base + gap) - gap <= avail) return base;
    int bw = avail / count - gap;
    if (bw < min_w) bw = min_w;
    return bw;
}

size_t ui_note_name(const char *in, char *out, size_t out_size) {
    if (!out || out_size == 0) return 0;
    out[0] = 0;
    if (!in) in = "";
    char tmp[512];
    size_t n = 0;
    int started = 0, prev_sep = 0; /* 0 none, 1 space, 2 dash */
    for (const unsigned char *p = (const unsigned char *)in; *p && n < sizeof(tmp) - 1; p++) {
        unsigned char c = *p;
        int dash = (c == '-' || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
                    c == '"' || c == '<' || c == '>' || c == '|' || c == 0x7f || c < 0x20);
        if (!started && (dash || c == ' ' || c == '.')) continue;
        if (dash) {
            if (prev_sep == 1 && n > 0 && tmp[n - 1] == ' ') {
                tmp[n - 1] = '-';
                prev_sep = 2;
            } else if (prev_sep != 2 && n < sizeof(tmp) - 1) {
                tmp[n++] = '-';
                prev_sep = 2;
            }
            started = 1;
            continue;
        }
        if (c == ' ') {
            if (prev_sep != 1 && prev_sep != 2 && n < sizeof(tmp) - 1) { tmp[n++] = ' '; prev_sep = 1; }
            started = 1;
            continue;
        }
        if (n < sizeof(tmp) - 1) {
            tmp[n++] = (char)c;
            prev_sep = 0;
            started = 1;
        }
    }
    while (n > 0 && (tmp[n - 1] == ' ' || tmp[n - 1] == '-' || tmp[n - 1] == '.')) n--;
    if (n == 0) {
        snprintf(tmp, sizeof(tmp), "Notiz");
        n = strlen(tmp);
    }
    size_t lim = out_size - 1;
    if (n > lim) {
        n = lim;
        while (n > 0 && ((unsigned char)tmp[n] & 0xC0) == 0x80) n--;
    }
    while (n > 0 && (tmp[n - 1] == ' ' || tmp[n - 1] == '-' || tmp[n - 1] == '.')) n--;
    if (n == 0 && lim > 0) {
        size_t k = lim < 5 ? lim : 5;
        memcpy(tmp, "Notiz", k);
        n = k;
    }
    memcpy(out, tmp, n);
    out[n] = 0;
    return n;
}

int ui_note_words(const char *text) {
    int words = 0, in_word = 0;
    for (const unsigned char *p = (const unsigned char *)(text ? text : ""); *p; p++) {
        int sp = (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t' || *p == '\f' || *p == '\v');
        if (sp) in_word = 0;
        else if (!in_word) { in_word = 1; words++; }
    }
    return words;
}

int ui_note_status_text(int words, int chars, int state, char *out, size_t out_size) {
    if (!out || out_size == 0) return 0;
    if (words < 0) words = 0;
    if (chars < 0) chars = 0;
    const char *st = state == 1 ? "ungespeichert" : (state == 2 ? "neu" : "gespeichert");
    snprintf(out, out_size, "%d %s · %d %s · %s", words, words == 1 ? "Wort" : "Wörter",
             chars, chars == 1 ? "Zeichen" : "Zeichen", st);
    return (int)strlen(out);
}

/* ---------- 0.1.0-beta.23: new file names ---------- */

size_t ui_new_file_name(const char *base, const char *ext, int n, char *out, size_t out_size) {
    if (out && out_size) out[0] = 0;
    if (!out || out_size == 0 || !base || !ext) return 0;
    if (n < 1) n = 1;
    int w = n == 1 ? snprintf(out, out_size, "%s%s", base, ext)
                   : snprintf(out, out_size, "%s %d%s", base, n, ext);
    if (w < 0 || (size_t)w >= out_size) {
        out[0] = 0;
        return 0;
    }
    return (size_t)w;
}

/* ---------- 0.1.0-beta.22: calculator in the start search ---------- */

typedef struct {
    const char *p;
    int op;     /* at least one binary operator or percent seen */
    int depth;  /* parenthesis depth, capped at 16 */
    int bad;    /* syntax or range error */
} UiCalc;

static void calc_ws(UiCalc *c) {
    while (*c->p == ' ' || *c->p == '\t') c->p++;
}

static double calc_expr(UiCalc *c);

static double calc_num(UiCalc *c) {
    calc_ws(c);
    int any = 0, frac = 0;
    double v = 0, scale = 1;
    while (isdigit((unsigned char)*c->p)) {
        any = 1;
        if (!frac) {
            v = v * 10 + (*c->p - '0');
            if (v > 1e13) { c->bad = 1; return 0; }
        } else {
            scale /= 10;
            v += (*c->p - '0') * scale;
        }
        c->p++;
    }
    if (*c->p == '.' || *c->p == ',') {
        c->p++;
        frac = 1;
        int fa = 0;
        while (isdigit((unsigned char)*c->p)) {
            fa = 1;
            scale /= 10;
            v += (*c->p - '0') * scale;
            c->p++;
        }
        if (!fa) { c->bad = 1; return 0; }
        any = 1;
    }
    if (!any) { c->bad = 1; return 0; }
    return v;
}

static double calc_abs(double v) { return v < 0 ? -v : v; }

/* Integer powers only, so the shell does not need libm. Exponents beyond
 * +/-100 or results at or above 1e12 are range errors. */
static double calc_pow(UiCalc *c, double base, double ex) {
    if (ex != (double)(long long)ex) { c->bad = 1; return 0; }
    long long e = (long long)ex;
    int neg = e < 0;
    if (neg) e = -e;
    if (e > 100) { c->bad = 1; return 0; }
    double r = 1;
    for (long long i = 0; i < e; i++) {
        r *= base;
        if (!isfinite(r) || calc_abs(r) >= 1e12) { c->bad = 1; return 0; }
    }
    if (neg) {
        if (calc_abs(r) < 1e-12) { c->bad = 1; return 0; }
        r = 1.0 / r;
        if (calc_abs(r) >= 1e12) { c->bad = 1; return 0; }
    }
    return r;
}

static double calc_primary(UiCalc *c) {
    calc_ws(c);
    double v;
    if (*c->p == '(') {
        if (++c->depth > 16) { c->bad = 1; return 0; }
        c->p++;
        v = calc_expr(c);
        calc_ws(c);
        if (c->bad) return 0;
        if (*c->p != ')') { c->bad = 1; return 0; }
        c->p++;
        c->depth--;
    } else {
        v = calc_num(c);
    }
    if (c->bad) return 0;
    calc_ws(c);
    while (*c->p == '%') {
        v /= 100.0;
        c->op = 1;
        c->p++;
        calc_ws(c);
    }
    return v;
}

static double calc_unary(UiCalc *c);

static double calc_power(UiCalc *c) {
    double base = calc_primary(c);
    if (c->bad) return 0;
    calc_ws(c);
    if (*c->p != '^') return base;
    c->p++;
    c->op = 1;
    double ex = calc_unary(c);
    if (c->bad) return 0;
    return calc_pow(c, base, ex);
}

static double calc_unary(UiCalc *c) {
    calc_ws(c);
    if (*c->p == '-') { c->p++; return -calc_unary(c); }
    if (*c->p == '+') { c->p++; return calc_unary(c); }
    return calc_power(c);
}

static double calc_term(UiCalc *c) {
    double v = calc_unary(c);
    if (c->bad) return 0;
    for (;;) {
        calc_ws(c);
        char op = *c->p;
        if (op != '*' && op != '/') break;
        c->p++;
        c->op = 1;
        double r = calc_unary(c);
        if (c->bad) return 0;
        if (op == '/') {
            if (calc_abs(r) < 1e-12) { c->bad = 1; return 0; }
            v /= r;
        } else {
            v *= r;
        }
        if (!isfinite(v) || calc_abs(v) >= 1e12) { c->bad = 1; return 0; }
    }
    return v;
}

static double calc_expr(UiCalc *c) {
    double v = calc_term(c);
    if (c->bad) return 0;
    for (;;) {
        calc_ws(c);
        char op = *c->p;
        if (op != '+' && op != '-') break;
        c->p++;
        c->op = 1;
        double r = calc_term(c);
        if (c->bad) return 0;
        v = (op == '+') ? v + r : v - r;
        if (!isfinite(v) || calc_abs(v) >= 1e12) { c->bad = 1; return 0; }
    }
    return v;
}

int ui_calc_eval(const char *expr, int comma, char *out, size_t outn) {
    if (out && outn) out[0] = 0;
    if (!expr || !out || outn < 2) return 0;
    UiCalc c = { expr, 0, 0, 0 };
    calc_ws(&c);
    if (*c.p == '=') { c.p++; calc_ws(&c); }
    size_t len = strlen(c.p);
    if (len == 0 || len > 63) return 0;
    double v = calc_expr(&c);
    calc_ws(&c);
    if (*c.p == '=') { c.p++; calc_ws(&c); }
    if (c.bad || *c.p || !c.op || !isfinite(v) || calc_abs(v) >= 1e12) return 0;
    if (calc_abs(v) < 5e-7) v = 0.0;
    char buf[64];
    if (calc_abs(v - (double)(long long)v) < 1e-9) {
        snprintf(buf, sizeof(buf), "%lld", (long long)v);
    } else {
        snprintf(buf, sizeof(buf), "%.6f", v);
        char *dot = strchr(buf, '.');
        if (dot) {
            char *e = buf + strlen(buf) - 1;
            while (e > dot && *e == '0') *e-- = 0;
            if (e == dot) *e = 0;
            if (comma) { dot = strchr(buf, '.'); if (dot) *dot = ','; }
        }
    }
    if (strlen(buf) >= outn) return 0;
    strcpy(out, buf);
    return 1;
}

/* ---------- 0.1.0-beta.22: text clipboard helpers ---------- */

/* Length of the valid UTF-8 prefix of s[0..n) when the sequence was cut at
 * byte n: an incomplete trailing character (lead plus missing continuation
 * bytes) is dropped. */
static size_t utf8_trim_prefix(const char *s, size_t n) {
    size_t i = n;
    while (i > 0 && ((unsigned char)s[i - 1] & 0xC0) == 0x80) i--;
    if (i == 0) return n;
    unsigned char lead = (unsigned char)s[i - 1];
    size_t need = 1;
    if ((lead & 0xE0) == 0xC0) need = 2;
    else if ((lead & 0xF0) == 0xE0) need = 3;
    else if ((lead & 0xF8) == 0xF0) need = 4;
    size_t have = n - (i - 1);
    return have < need ? i - 1 : n;
}

size_t ui_clip_take(char *clip, size_t cap, const char *text) {
    if (!clip || cap == 0) return 0;
    clip[0] = 0;
    if (!text) return 0;
    size_t n = 0;
    int cut = 0;
    for (const char *s = text; *s; s++) {
        char ch = *s;
        if (ch == '\r') continue;
        if (ch == '\n' || ch == '\t') ch = ' ';
        if (n + 1 >= cap) { cut = 1; break; }
        clip[n++] = ch;
    }
    if (cut) n = utf8_trim_prefix(clip, n);
    clip[n] = 0;
    return n;
}

size_t ui_text_fit(const char *add, size_t room) {
    if (!add || room == 0) return 0;
    size_t len = strlen(add);
    size_t n = len > room ? room : len;
    if (n < len) n = utf8_trim_prefix(add, n);
    return n;
}
