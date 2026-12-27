/* Pure UI helpers for the ValeOS shell. No LVGL or OS dependencies. */
#include "ui_logic.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

void ui_snap_rect(int edge, int screen_w, int screen_h, int top_bar, int task_bar_height,
                  int *x, int *y, int *w, int *h) {
    int work_h = screen_h - top_bar - task_bar_height;
    int half = screen_w / 2;
    if (work_h < 1) work_h = 1;
    if (half < 1) half = 1;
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
    if (current < 0 || current >= count) return 0;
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
    s->theme = 0;
    s->pattern = 0;
    s->anim = 0;
    s->clock12 = 0;
    s->accent = UI_ACCENT_DEFAULT;
}

int ui_settings_parse(const char *text, UiSettings *s) {
    if (!text || !s) return -1;
    ui_settings_default(s);
    const char *p = text;
    while (*p) {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        char line[64];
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
        if (!eol) break;
        p = eol + 1;
    }
    return 0;
}

void ui_settings_format(const UiSettings *s, char *out, size_t out_size) {
    if (!s || !out || out_size == 0) return;
    int theme = s->theme < 0 ? 0 : (s->theme > 2 ? 2 : s->theme);
    int pattern = s->pattern < 0 ? 0 : (s->pattern > 3 ? 3 : s->pattern);
    snprintf(out, out_size, "theme=%d\npattern=%d\nanim=%d\nclock12=%d\naccent=%06x\n",
             theme, pattern, s->anim ? 1 : 0, s->clock12 ? 1 : 0, s->accent & 0xffffffu);
}
