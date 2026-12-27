/* Host-side tests for pure UI helpers (no LVGL). */
#include <stdio.h>
#include <string.h>
#include "ui_logic.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { \
    printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

int main(void) {
    CHECK(ui_text_matches("ValeOS installieren", ""));
    CHECK(ui_text_matches("ValeOS installieren", "vale"));
    CHECK(ui_text_matches("ValeOS installieren", "INSTALL"));
    CHECK(!ui_text_matches("ValeOS installieren", "xyz"));
    CHECK(ui_text_matches("Partition löschen", "loeschen") == 0);
    CHECK(ui_text_matches("Partition löschen", "löschen"));
    CHECK(ui_text_matches("Partition löschen", "lösch"));
    CHECK(ui_text_matches("Flathub · folgt", "flathub") == 1);
    CHECK(ui_text_matches("Flathub · folgt", "folgt") == 1);
    CHECK(ui_text_matches("Laufwerke prüfen", "prüf"));
    CHECK(ui_text_matches("Straße", "strasse") == 0);
    CHECK(ui_text_matches("Straße", "straße"));
    CHECK(ui_text_matches("Straße", "stras"));
    CHECK(!ui_text_matches(NULL, "a"));
    CHECK(ui_text_matches("abc", NULL));

    const char *names[4] = {"ValeOS installieren", "Laufwerke", "System", "App-Store"};
    int out[4] = {-1, -1, -1, -1};
    CHECK(ui_filter_apps(names, 4, "", out) == 4);
    CHECK(out[0] == 0 && out[1] == 1 && out[2] == 2 && out[3] == 3);
    CHECK(ui_filter_apps(names, 4, "sys", out) == 1);
    CHECK(out[0] == 2);
    CHECK(ui_filter_apps(names, 4, "store", out) == 1);
    CHECK(out[0] == 3);
    CHECK(ui_filter_apps(names, 4, "lauf", out) == 1);
    CHECK(out[0] == 1);
    CHECK(ui_filter_apps(names, 4, "s", out) == 3);
    CHECK(out[0] == 0 && out[1] == 2 && out[2] == 3);
    CHECK(ui_filter_apps(names, 4, "zzz", out) == 0);
    CHECK(ui_filter_apps(NULL, 4, "x", out) == 0);

    char buf[32];
    CHECK(ui_fmt_clock(9, 5, buf, sizeof(buf)) == 0 && !strcmp(buf, "09:05"));
    CHECK(ui_fmt_clock(23, 59, buf, sizeof(buf)) == 0 && !strcmp(buf, "23:59"));
    CHECK(ui_fmt_clock(0, 0, buf, sizeof(buf)) == 0 && !strcmp(buf, "00:00"));
    CHECK(ui_fmt_clock(24, 0, buf, sizeof(buf)) == -1);
    CHECK(ui_fmt_clock(-1, 0, buf, sizeof(buf)) == -1);
    CHECK(ui_fmt_clock(12, 60, buf, sizeof(buf)) == -1);
    CHECK(ui_fmt_clock(12, 0, buf, 4) == -1);
    CHECK(ui_fmt_clock(12, 0, NULL, 8) == -1);

    CHECK(!strcmp(ui_weekday_short(0), "So"));
    CHECK(!strcmp(ui_weekday_short(1), "Mo"));
    CHECK(!strcmp(ui_weekday_short(6), "Sa"));
    CHECK(!strcmp(ui_weekday_short(7), "??"));
    CHECK(!strcmp(ui_weekday_short(-1), "??"));

    int x, y, w, h;
    ui_window_rect(1280, 800, 30, 48, &x, &y, &w, &h);
    CHECK(x == 64 && y == 70 && w == 1152 && h == 642);
    ui_window_rect(1024, 768, 30, 48, &x, &y, &w, &h);
    CHECK(x == 40 && y == 70 && w == 944 && h == 610);
    ui_window_rect(800, 600, 30, 48, &x, &y, &w, &h);
    CHECK(x == 40 && y == 70 && w == 720 && h == 522);

    x = 64; y = 70;
    ui_clamp_window(&x, &y, 1152, 642, 1280, 800, 30, 48);
    CHECK(x == 64 && y == 70);
    x = 164; y = 110;
    ui_clamp_window(&x, &y, 1152, 642, 1280, 800, 30, 48);
    CHECK(x == 128 && y == 110);
    x = -500; y = -500;
    ui_clamp_window(&x, &y, 1152, 642, 1280, 800, 30, 48);
    CHECK(x == 0 && y == 30);
    x = 5000; y = 5000;
    ui_clamp_window(&x, &y, 1152, 642, 1280, 800, 30, 48);
    CHECK(x == 128 && y == 110);
    x = 10; y = 20;
    ui_clamp_window(&x, &y, 0, 642, 1280, 800, 30, 48);
    CHECK(x == 10 && y == 20);
    ui_clamp_window(NULL, &y, 1152, 642, 1280, 800, 30, 48);
    CHECK(y == 20);

    CHECK(ui_fmt_clock_mode(9, 5, 0, buf, sizeof(buf)) == 0 && !strcmp(buf, "09:05"));
    CHECK(ui_fmt_clock_mode(0, 0, 1, buf, sizeof(buf)) == 0 && !strcmp(buf, "12:00 AM"));
    CHECK(ui_fmt_clock_mode(9, 5, 1, buf, sizeof(buf)) == 0 && !strcmp(buf, "9:05 AM"));
    CHECK(ui_fmt_clock_mode(12, 30, 1, buf, sizeof(buf)) == 0 && !strcmp(buf, "12:30 PM"));
    CHECK(ui_fmt_clock_mode(21, 5, 1, buf, sizeof(buf)) == 0 && !strcmp(buf, "9:05 PM"));
    CHECK(ui_fmt_clock_mode(24, 0, 1, buf, sizeof(buf)) == -1);

    int sx, sy, sw, sh;
    ui_snap_rect(UI_SNAP_LEFT, 1280, 800, 30, 48, &sx, &sy, &sw, &sh);
    CHECK(sx == 0 && sy == 30 && sw == 640 && sh == 722);
    ui_snap_rect(UI_SNAP_RIGHT, 1280, 800, 30, 48, &sx, &sy, &sw, &sh);
    CHECK(sx == 640 && sy == 30 && sw == 640 && sh == 722);
    ui_snap_rect(UI_SNAP_MAX, 1280, 800, 30, 48, &sx, &sy, &sw, &sh);
    CHECK(sx == 0 && sy == 30 && sw == 1280 && sh == 722);
    ui_snap_rect(UI_SNAP_NONE, 1280, 800, 30, 48, &sx, &sy, &sw, &sh);
    CHECK(sw == 1280 && sh == 722);

    int rw = 100, rh = 100;
    ui_resize_clamp(&rw, &rh, 100, 100, 1280, 800, 30, 48);
    CHECK(rw == 420 && rh == 260);
    rw = 5000; rh = 5000;
    ui_resize_clamp(&rw, &rh, 100, 100, 1280, 800, 30, 48);
    CHECK(rw == 1180 && rh == 652);
    rw = 600; rh = 400;
    ui_resize_clamp(&rw, &rh, 200, 120, 1280, 800, 30, 48);
    CHECK(rw == 600 && rh == 400);

    CHECK(ui_grid_move(-1, 1, 0, 5) == 0);
    CHECK(ui_grid_move(0, 1, 0, 5) == 1);
    CHECK(ui_grid_move(1, 1, 0, 5) == 0);
    CHECK(ui_grid_move(0, 0, 1, 5) == 2);
    CHECK(ui_grid_move(4, 0, 1, 5) == 0);
    CHECK(ui_grid_move(0, 0, -1, 5) == 4);
    CHECK(ui_grid_move(0, 0, 0, 5) == 0);
    CHECK(ui_grid_move(0, 1, 0, 0) == -1);

    UiSettings st;
    char sfmt[160];
    ui_settings_default(&st);
    CHECK(st.theme == 0 && st.pattern == 0 && st.anim == 0 && st.clock12 == 0);
    CHECK(st.accent == UI_ACCENT_DEFAULT);
    CHECK(ui_settings_parse("theme=2\npattern=2\nanim=1\nclock12=1\naccent=6f9fc8\n", &st) == 0);
    CHECK(st.theme == 2 && st.pattern == 2 && st.anim == 1 && st.clock12 == 1);
    CHECK(st.accent == 0x6f9fc8u);
    ui_settings_format(&st, sfmt, sizeof(sfmt));
    CHECK(!strcmp(sfmt, "theme=2\npattern=2\nanim=1\nclock12=1\naccent=6f9fc8\n"));
    CHECK(ui_settings_parse("theme=9\npattern=8\nanim=7\nclock12=0\naccent=zzzzzz\n", &st) == 0);
    CHECK(st.theme == 0 && st.pattern == 0 && st.anim == 1 && st.clock12 == 0);
    CHECK(st.accent == UI_ACCENT_DEFAULT);
    /* Old 0.4.5 settings file: new keys keep their defaults. */
    CHECK(ui_settings_parse("theme=1\nanim=0\nclock12=1\n", &st) == 0);
    CHECK(st.theme == 1 && st.pattern == 0 && st.clock12 == 1 && st.accent == UI_ACCENT_DEFAULT);
    CHECK(ui_settings_parse("accent=D9A441\n", &st) == 0 && st.accent == 0xd9a441u);
    CHECK(ui_settings_parse("accent=d9a44\n", &st) == 0 && st.accent == UI_ACCENT_DEFAULT);
    CHECK(ui_settings_parse(NULL, &st) == -1);
    UiSettings st2;
    ui_settings_parse("unknown=1\n", &st2);
    CHECK(st2.theme == 0 && st2.pattern == 0 && st2.anim == 0 && st2.clock12 == 0);
    CHECK(st2.accent == UI_ACCENT_DEFAULT);
    /* Accent helpers: lighter variant, brightness, readability floor. */
    CHECK(ui_accent_light(0x000000) == 0x3f3f3fu);
    CHECK(ui_accent_light(0xffffff) == 0xffffffu);
    CHECK(ui_accent_light(UI_ACCENT_DEFAULT) == UI_ACCENT_LIGHT_DEFAULT);
    CHECK(ui_accent_luma(0x000000) == 0 && ui_accent_luma(0xffffff) == 255);
    CHECK(ui_accent_readable(0x000000) == UI_ACCENT_DEFAULT);
    CHECK(ui_accent_readable(UI_ACCENT_DEFAULT) == UI_ACCENT_DEFAULT);
    unsigned blue = ui_accent_readable(0x102040u);
    CHECK(ui_accent_luma(blue) >= 105);
    CHECK((blue & 0xff) >= 0x40 && ((blue >> 8) & 0xff) >= 0x20 && ((blue >> 16) & 0xff) >= 0x10);
    CHECK(ui_accent_readable(0xffffff) == 0xffffffu);

    if (failures) {
        printf("UI logic tests: %d failure(s)\n", failures);
        return 1;
    }
    printf("UI logic tests: OK\n");
    return 0;
}
