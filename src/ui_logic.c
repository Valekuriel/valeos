/* Pure UI helpers for the ValeOS shell. No LVGL or OS dependencies. */
#include "ui_logic.h"

#include <ctype.h>
#include <stdio.h>

/* Compare one UTF-8 character of text against one ASCII query character. */
static const char *match_unit(const char *t, const char *q) {
    unsigned char c = (unsigned char)*t;
    if (c == 0xC3) {
        switch ((unsigned char)t[1]) {
            case 0xA4: case 0x84: if (*q == 'a' || *q == 'A') return t + 2; break; /* ä Ä */
            case 0xB6: case 0x96: if (*q == 'o' || *q == 'O') return t + 2; break; /* ö Ö */
            case 0xBC: case 0x9C: if (*q == 'u' || *q == 'U') return t + 2; break; /* ü Ü */
            case 0x9F: if (*q == 's' || *q == 'S') return t + 2; break; /* ß */
            default: break;
        }
    } else if (tolower(c) == tolower((unsigned char)*q)) {
        return t + 1;
    }
    return NULL;
}

static int skip_query_dot(const char *q) {
    return ((unsigned char)q[0] == 0xC2 && (unsigned char)q[1] == 0xB7) ? 2 : 0;
}

int ui_text_matches(const char *text, const char *query) {
    if (!text) return 0;
    if (!query) query = "";
    while (*query == ' ') query++;
    if (*query == 0) return 1;
    for (const char *start = text; *start; start++) {
        const char *t = start;
        const char *q = query;
        while (*q) {
            int dot = skip_query_dot(q);
            if (dot) { q += dot; continue; }
            const char *next = match_unit(t, q);
            if (!next) break;
            t = next;
            q++;
        }
        if (*q == 0) return 1;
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
