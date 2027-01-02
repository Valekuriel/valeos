/* Host-side tests for pure UI helpers (no LVGL). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "ui_logic.h"
#include "ui_update.h"
#include "ui_boot.h"
#include "ui_pkg.h"
#include "ui_store.h"
#include <sys/stat.h>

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
    char sfmt[384];
    ui_settings_default(&st);
    CHECK(st.theme == 0 && st.pattern == 0 && st.anim == 0 && st.clock12 == 0);
    CHECK(st.accent == UI_ACCENT_DEFAULT);
    CHECK(st.taskbar_top == 0 && st.show_seconds == 0 && st.sound == 1 && st.volume == 60);
    CHECK(st.timeout_min == 0 && st.lang == 0 && !strcmp(st.user, "valeos"));
    CHECK(st.update_check == 1 && st.net_services == 0 && st.telemetry == 0 && st.store_online == 0);
    CHECK(st.taskbar_show_start == 1 && st.taskbar_show_status == 1 && st.taskbar_show_bell == 1 &&
          st.taskbar_show_clock == 1 && st.taskbar_autohide == 0);
    CHECK(ui_settings_parse("theme=2\npattern=2\nanim=1\nclock12=1\naccent=6f9fc8\n", &st) == 0);
    CHECK(st.theme == 2 && st.pattern == 2 && st.anim == 1 && st.clock12 == 1);
    CHECK(st.accent == 0x6f9fc8u);
    ui_settings_format(&st, sfmt, sizeof(sfmt));
    CHECK(!strcmp(sfmt, "theme=2\npattern=2\nanim=1\nclock12=1\naccent=6f9fc8\ntaskbar_top=0\n"
                       "taskbar_size=1\ntaskbar_show_start=1\ntaskbar_show_status=1\n"
                       "taskbar_show_bell=1\ntaskbar_show_clock=1\ntaskbar_autohide=0\n"
                       "notify_allowed=1\nshow_seconds=0\nsound=1\nvolume=60\nmuted=0\nnet_on=1\n"
                       "timeout_min=0\nlang=0\nuser=valeos\n"
                       "update_check=1\nupdate_channel=1\nnet_services=0\ntelemetry=0\n"
                       "store_online=0\n"));
    /* 0.5.1 keys survive a write/read round trip. */
    CHECK(ui_settings_parse("taskbar_top=1\nshow_seconds=1\nsound=0\nvolume=85\n"
                            "timeout_min=5\nlang=1\nuser=Valekuriel\n", &st) == 0);
    CHECK(st.taskbar_top == 1 && st.show_seconds == 1 && st.sound == 0 && st.volume == 85);
    CHECK(st.timeout_min == 5 && st.lang == 1 && !strcmp(st.user, "Valekuriel"));
    ui_settings_format(&st, sfmt, sizeof(sfmt));
    UiSettings rt;
    CHECK(ui_settings_parse(sfmt, &rt) == 0);
    CHECK(rt.taskbar_top == 1 && rt.show_seconds == 1 && rt.sound == 0 && rt.volume == 85);
    CHECK(rt.timeout_min == 5 && rt.lang == 1 && !strcmp(rt.user, "Valekuriel"));
    /* Bad values fall back to the defaults; user names are filtered. */
    CHECK(ui_settings_parse("volume=150\ntimeout_min=7\ntaskbar_top=9\nlang=5\nuser=Jo ris!\n", &st) == 0);
    CHECK(st.volume == 60 && st.timeout_min == 0 && st.taskbar_top == 1 && st.lang == 1);
    CHECK(!strcmp(st.user, "Jo"));
    CHECK(ui_settings_parse("user=\n", &st) == 0 && !strcmp(st.user, "valeos"));
    CHECK(ui_settings_parse("user=abcdefghijklmnopqrstuvwxyz\n", &st) == 0 && strlen(st.user) == UI_USER_MAX);
    CHECK(ui_user_valid("Valekuriel") && ui_user_valid("a.b-c_1") && ui_user_valid("abcdefghijklmnopqrst"));
    CHECK(!ui_user_valid("") && !ui_user_valid("abc def") && !ui_user_valid("abcdefghijklmnopqrstu"));
    CHECK(!ui_user_valid("a!b") && !ui_user_valid(NULL));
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

    /* ---------- login password ---------- */
    CHECK(!ui_password_valid(NULL));
    CHECK(!ui_password_valid(""));
    CHECK(!ui_password_valid("abc"));            /* too short */
    CHECK(ui_password_valid("abcd"));
    CHECK(ui_password_valid("nacht"));
    CHECK(!ui_password_valid("mit leer"));       /* space not allowed */
    CHECK(!ui_password_valid("abc\tdef"));
    CHECK(!ui_password_valid("wei\xc3\x9f"));    /* no umlauts / non-ASCII */
    CHECK(ui_password_valid("0123456789012345678901234567890123456789012345678901234567890123"));   /* 64 */
    CHECK(!ui_password_valid("01234567890123456789012345678901234567890123456789012345678901234")); /* 65 */
    CHECK(ui_password_valid("Abc!-#."));

    char mask[8];
    ui_password_mask("nacht", mask, sizeof(mask));
    CHECK(!strcmp(mask, "*****"));
    ui_password_mask("", mask, sizeof(mask));
    CHECK(!strcmp(mask, ""));
    ui_password_mask("0123456789", mask, sizeof(mask));
    CHECK(!strcmp(mask, "*******"));
    ui_password_mask("abc", NULL, 8);
    ui_password_mask("abc", mask, 0);

    CHECK(ui_password_salt_valid("5a1f6c2b9d4e7a30"));
    CHECK(!ui_password_salt_valid("5A1F6C2B9D4E7A30"));
    CHECK(!ui_password_salt_valid("5a1f6c2b9d4e7a3"));
    CHECK(!ui_password_salt_valid("zzzzzzzzzzzzzzzz"));
    CHECK(!ui_password_salt_valid(NULL));

    char ph[70];
    CHECK(ui_password_hash("valeos", "5a1f6c2b9d4e7a30", ph, sizeof(ph)) == 0);
    CHECK(!strcmp(ph, "ff5d89fc25b278bcf2e6ec3b3bb24cf79dd372cb4ccec353ccb38ce86005f9c7"));
    CHECK(ui_password_hash("valeos", "5a1f6c2b9d4e7a31", ph, sizeof(ph)) == 0);
    CHECK(strcmp(ph, "ff5d89fc25b278bcf2e6ec3b3bb24cf79dd372cb4ccec353ccb38ce86005f9c7") != 0);
    CHECK(ui_password_hash("valeos", "bad", ph, sizeof(ph)) == -1);
    CHECK(ui_password_hash("valeos", "5a1f6c2b9d4e7a30", ph, 64) == -1);
    CHECK(ui_password_hash(NULL, "5a1f6c2b9d4e7a30", ph, sizeof(ph)) == -1);

    char rec[160];
    CHECK(ui_password_make_record("valeos", "5a1f6c2b9d4e7a30", rec, sizeof(rec)) == 0);
    CHECK(!strcmp(rec, "valeos-pw-v1 5a1f6c2b9d4e7a30 ff5d89fc25b278bcf2e6ec3b3bb24cf79dd372cb4ccec353ccb38ce86005f9c7\n"));
    CHECK(ui_password_make_record("abc", "5a1f6c2b9d4e7a30", rec, sizeof(rec)) == -1);
    CHECK(ui_password_make_record("valeos", "bad", rec, sizeof(rec)) == -1);
    CHECK(ui_password_make_record("valeos", "5a1f6c2b9d4e7a30", rec, 20) == -1);

    UiPasswordRecord pr;
    CHECK(ui_password_make_record("nacht", "0123456789abcdef", rec, sizeof(rec)) == 0);
    CHECK(ui_password_parse(rec, &pr) == 0);
    CHECK(!strcmp(pr.salt, "0123456789abcdef"));
    CHECK(!strcmp(pr.hash, "ddc3e8fe28f06a7852d2a694a4f81be4c063b6e5e1a05e88a4616e0397582f6e"));
    CHECK(ui_password_parse("", &pr) == -1);
    CHECK(ui_password_parse("valeos-pw-v1 0123456789abcdef", &pr) == -1);
    CHECK(ui_password_parse("valeos-pw-v1 0123456789abcdef xyz", &pr) == -1);
    CHECK(ui_password_parse("valeos-pw-v2 0123456789abcdef ddc3e8fe28f06a7852d2a694a4f81be4c063b6e5e1a05e88a4616e0397582f6e", &pr) == -1);
    CHECK(ui_password_parse("valeos-pw-v1 0123456789ABCDEF ddc3e8fe28f06a7852d2a694a4f81be4c063b6e5e1a05e88a4616e0397582f6e", &pr) == -1);
    CHECK(ui_password_parse(NULL, &pr) == -1);

    CHECK(ui_password_check("nacht", rec) == 1);
    CHECK(ui_password_check("Nacht", rec) == 0);
    CHECK(ui_password_check("falsch", rec) == 0);
    CHECK(ui_password_check("", rec) == 0);
    CHECK(ui_password_check("nacht", "") == -1);
    CHECK(ui_password_check("nacht", "kaputt") == -1);
    CHECK(ui_password_check(NULL, rec) == -1);
    /* A different salt with the same password must not verify. */
    CHECK(ui_password_make_record("nacht", "fedcba9876543210", rec, sizeof(rec)) == 0);
    CHECK(ui_password_check("nacht", rec) == 1);
    rec[22] = '0'; /* change the salt but keep the old hash */
    if (rec[22] == '0') rec[22] = '1';
    CHECK(ui_password_check("nacht", rec) == 0);

    /* Lockout: 3 wrong tries lock for 15 s, then the counter starts fresh. */
    UiLockout lo;
    ui_lockout_reset(&lo);
    CHECK(lo.fails == 0 && lo.locked_until_ms == 0);
    CHECK(ui_lockout_tries_left(&lo, 1000) == 3);
    CHECK(!ui_lockout_is_locked(&lo, 1000));
    CHECK(ui_lockout_ms_left(&lo, 1000) == 0);
    CHECK(ui_lockout_fail(&lo, 1000) == 0);
    CHECK(ui_lockout_tries_left(&lo, 1000) == 2);
    CHECK(ui_lockout_fail(&lo, 2000) == 0);
    CHECK(ui_lockout_tries_left(&lo, 2000) == 1);
    CHECK(ui_lockout_fail(&lo, 3000) == UI_LOCKOUT_MS);
    CHECK(lo.locked_until_ms == 3000 + UI_LOCKOUT_MS);
    CHECK(ui_lockout_is_locked(&lo, 3000));
    CHECK(ui_lockout_tries_left(&lo, 3000) == 0);
    CHECK(ui_lockout_ms_left(&lo, 3000) == UI_LOCKOUT_MS);
    CHECK(ui_lockout_ms_left(&lo, 3000 + UI_LOCKOUT_MS - 1) == 1);
    CHECK(ui_lockout_is_locked(&lo, 3000 + UI_LOCKOUT_MS - 1));
    CHECK(ui_lockout_ms_left(&lo, 3000 + UI_LOCKOUT_MS) == 0);
    CHECK(!ui_lockout_is_locked(&lo, 3000 + UI_LOCKOUT_MS));
    CHECK(ui_lockout_tries_left(&lo, 3000 + UI_LOCKOUT_MS) == 3);
    /* A fail during the lockout changes nothing and reports the rest. */
    CHECK(ui_lockout_fail(&lo, 4000) == 3000 + UI_LOCKOUT_MS - 4000);
    CHECK(lo.locked_until_ms == 3000 + UI_LOCKOUT_MS);
    CHECK(ui_lockout_fail(&lo, 3000 + UI_LOCKOUT_MS) == 0);
    CHECK(ui_lockout_tries_left(&lo, 3000 + UI_LOCKOUT_MS) == 2);
    ui_lockout_reset(&lo);
    CHECK(ui_lockout_tries_left(&lo, 0) == 3 && !ui_lockout_is_locked(&lo, 0));
    CHECK(ui_lockout_fail(NULL, 0) == 0 && ui_lockout_tries_left(NULL, 0) == 0);
    CHECK(ui_lockout_ms_left(NULL, 0) == 0 && !ui_lockout_is_locked(NULL, 0));

    /* ---------- ambient background dots ---------- */
    UiDot dots[UI_ANIM_DOTS], dots2[UI_ANIM_DOTS];
    const int AW = 1280, AH = 722, ADOT = 6;
    ui_anim_init(dots, UI_ANIM_DOTS, AW, AH, ADOT);
    ui_anim_init(dots2, UI_ANIM_DOTS, AW, AH, ADOT);
    int dots_ok = 1, dot_moved[UI_ANIM_DOTS] = {0}, dot_flipped[UI_ANIM_DOTS] = {0};
    int first_dx[UI_ANIM_DOTS];
    for (int i = 0; i < UI_ANIM_DOTS; i++) {
        UiDot *d = &dots[i];
        first_dx[i] = d->dx;
        if (d != &dots[i]) dots_ok = 0;
        if (d->x < 0 || d->x > AW - ADOT || d->y < 0 || d->y > AH - ADOT) dots_ok = 0;
        if (d->dx == 0) dots_ok = 0;
        if (d->x != dots2[i].x || d->y != dots2[i].y || d->dx != dots2[i].dx || d->dy != dots2[i].dy) dots_ok = 0;
    }
    CHECK(dots_ok);
    /* All dots start at different positions. */
    for (int i = 0; i < UI_ANIM_DOTS; i++)
        for (int j = i + 1; j < UI_ANIM_DOTS; j++)
            CHECK(dots[i].x != dots[j].x || dots[i].y != dots[j].y);
    /* Dots stay inside the work area on every step and bounce at the edges. */
    for (int step = 0; step < 3000; step++) {
        int px[UI_ANIM_DOTS], py[UI_ANIM_DOTS];
        for (int i = 0; i < UI_ANIM_DOTS; i++) { px[i] = dots[i].x; py[i] = dots[i].y; }
        ui_anim_step(dots, UI_ANIM_DOTS, AW, AH, ADOT);
        for (int i = 0; i < UI_ANIM_DOTS; i++) {
            UiDot *d = &dots[i];
            if (d->x < 0 || d->x > AW - ADOT || d->y < 0 || d->y > AH - ADOT) dots_ok = 0;
            if (d->x != px[i] || d->y != py[i]) dot_moved[i] = 1;
            if (d->dx != first_dx[i] && !dot_flipped[i]) dot_flipped[i] = 1;
            /* A step moves at most one pixel in each direction (calm motion). */
            int step_x = d->x - px[i], step_y = d->y - py[i];
            if (step_x < -1 || step_x > 1 || step_y < -1 || step_y > 1) dots_ok = 0;
        }
    }
    CHECK(dots_ok);
    int moved_n = 0, flipped_n = 0;
    for (int i = 0; i < UI_ANIM_DOTS; i++) { moved_n += dot_moved[i]; flipped_n += dot_flipped[i]; }
    CHECK(moved_n == UI_ANIM_DOTS);
    CHECK(flipped_n > 0);          /* at least one dot bounced instead of wrapping */
    /* A dot exactly on the right edge is reflected, not teleported. */
    UiDot edge = { AW - ADOT, 10, 1, 0 };
    ui_anim_step(&edge, 1, AW, AH, ADOT);
    CHECK(edge.x == AW - ADOT && edge.dx == -1);
    edge.x = 0; edge.dx = -1;
    ui_anim_step(&edge, 1, AW, AH, ADOT);
    CHECK(edge.x == 0 && edge.dx == 1);
    /* Area smaller than a dot: the dot stays at 0,0 and does not crash. */
    UiDot tiny[UI_ANIM_DOTS];
    ui_anim_init(tiny, UI_ANIM_DOTS, 3, 3, ADOT);
    for (int step = 0; step < 10; step++) ui_anim_step(tiny, UI_ANIM_DOTS, 3, 3, ADOT);
    for (int i = 0; i < UI_ANIM_DOTS; i++) CHECK(tiny[i].x == 0 && tiny[i].y == 0);
    ui_anim_init(NULL, UI_ANIM_DOTS, AW, AH, ADOT);
    ui_anim_init(dots, 0, AW, AH, ADOT);
    ui_anim_step(NULL, UI_ANIM_DOTS, AW, AH, ADOT);
    ui_anim_step(dots, -1, AW, AH, ADOT);
    ui_anim_step(dots, UI_ANIM_DOTS, 1280, 722, 0);   /* size 0 treated as 1 */


    /* ---------- window manager ---------- */
    UiWinMan wm;
    UiRect r0 = { 64, 70, 1152, 642 };
    UiRect r1 = { 200, 150, 800, 500 };
    UiRect bad = { 0, 0, 0, 0 };
    ui_wm_init(&wm);
    CHECK(wm.active == -1 && wm.nz == 0 && wm.nmru == 0);
    CHECK(ui_wm_open(&wm, 0, bad) == -1);
    CHECK(ui_wm_open(&wm, -1, r0) == -1 && ui_wm_open(&wm, UI_WIN_MAX, r0) == -1);
    CHECK(ui_wm_open(&wm, 0, r0) == 0);
    CHECK(wm.w[0].exists && !wm.w[0].minimized && !wm.w[0].maximized && wm.w[0].snap == 0);
    CHECK(wm.active == 0 && wm.nz == 1 && wm.z[0] == 0 && wm.nmru == 1 && wm.mru[0] == 0);
    CHECK(wm.w[0].cur.x == 64 && wm.w[0].cur.y == 70 && wm.w[0].cur.w == 1152 && wm.w[0].cur.h == 642);

    /* Open front to back: the newest window is active and on top. */
    CHECK(ui_wm_open(&wm, 1, r1) == 0);
    CHECK(wm.active == 1 && wm.nz == 2 && wm.z[0] == 0 && wm.z[1] == 1);
    CHECK(wm.nmru == 2 && wm.mru[0] == 1 && wm.mru[1] == 0);
    CHECK(ui_wm_open(&wm, 2, r0) == 0);
    CHECK(wm.active == 2 && wm.nz == 3 && wm.z[2] == 2);
    CHECK(wm.nmru == 3 && wm.mru[0] == 2 && wm.mru[1] == 1 && wm.mru[2] == 0);

    /* Focus raises to the top of the z-order and the front of the MRU list. */
    ui_wm_focus(&wm, 0);
    CHECK(wm.active == 0 && wm.z[0] == 1 && wm.z[1] == 2 && wm.z[2] == 0 && wm.nz == 3);
    CHECK(wm.mru[0] == 0 && wm.mru[1] == 2 && wm.mru[2] == 1);
    /* Opening an existing window just focuses it (no duplicate). */
    CHECK(ui_wm_open(&wm, 1, r1) == 0);
    CHECK(wm.active == 1 && wm.nz == 3 && wm.z[2] == 1 && wm.nmru == 3);
    CHECK(wm.w[1].cur.x == 200 && wm.w[1].cur.w == 800);
    /* Focus on a missing or invalid window changes nothing. */
    ui_wm_focus(&wm, 5);
    CHECK(wm.active == 1 && wm.nz == 3);
    ui_wm_focus(&wm, -1);
    CHECK(wm.active == 1);

    /* Closing the active window hands focus to the next one below it. */
    ui_wm_focus(&wm, 2);
    CHECK(wm.z[2] == 2 && wm.mru[0] == 2);
    ui_wm_close(&wm, 2);
    CHECK(!wm.w[2].exists && wm.nz == 2 && wm.nmru == 2);
    CHECK(wm.active == 1 && wm.mru[0] == 1 && wm.mru[1] == 0);
    /* Closing a background window keeps the active one. */
    CHECK(ui_wm_open(&wm, 3, r1) == 0);
    ui_wm_focus(&wm, 0);
    ui_wm_close(&wm, 3);
    CHECK(wm.active == 0 && wm.nz == 2 && wm.nmru == 2);
    /* Closing a missing window is a no-op. */
    ui_wm_close(&wm, 3);
    CHECK(wm.active == 0 && wm.nz == 2);

    /* Minimize the active window: the next open window below becomes active. */
    CHECK(ui_wm_open(&wm, 2, r0) == 0);   /* z: 1,0,2; mru: 2,0,1 */
    ui_wm_minimize(&wm, 2);
    CHECK(wm.w[2].minimized && wm.active == 0 && wm.mru[0] == 0 && wm.mru[1] == 2 && wm.mru[2] == 1);
    CHECK(wm.nz == 3);
    /* Minimizing a background window does not change the active one. */
    ui_wm_minimize(&wm, 2);
    CHECK(wm.w[2].minimized && wm.active == 0);
    /* Minimizing the last visible window leaves no active window. */
    ui_wm_minimize(&wm, 0);
    CHECK(wm.active == 1);
    ui_wm_minimize(&wm, 1);
    CHECK(wm.active == -1 && wm.w[0].minimized && wm.w[1].minimized && wm.w[2].minimized);

    /* Taskbar clicks: minimized -> restore, active -> minimize, other -> focus. */
    ui_wm_focus(&wm, 2);                       /* z: 1,0,2; active 2 */
    CHECK(wm.active == 2 && !wm.w[2].minimized);
    ui_wm_focus(&wm, 1);
    CHECK(wm.active == 1 && wm.z[2] == 1 && !wm.w[1].minimized);
    ui_wm_task_click(&wm, 2);                  /* background window: focus */
    CHECK(wm.active == 2 && wm.z[2] == 2 && wm.mru[0] == 2);
    ui_wm_task_click(&wm, 2);                  /* active: minimize */
    CHECK(wm.w[2].minimized && wm.active == 1);
    CHECK(wm.mru[0] == 1 && wm.mru[1] == 2);
    ui_wm_task_click(&wm, 2);                  /* minimized: restore */
    CHECK(!wm.w[2].minimized && wm.active == 2 && wm.z[2] == 2);
    ui_wm_task_click(&wm, 6);                  /* missing window: no-op */
    CHECK(wm.active == 2);
    ui_wm_minimize_all(&wm);
    CHECK(wm.active == -1 && wm.w[0].minimized && wm.w[1].minimized && wm.w[2].minimized);
    ui_wm_task_click(&wm, 0);
    CHECK(wm.active == 0 && !wm.w[0].minimized && wm.w[1].minimized && wm.w[2].minimized);

    /* Snap: left half, right half, maximized, and back to the saved rect. */
    ui_wm_init(&wm);
    CHECK(ui_wm_open(&wm, 0, r0) == 0);
    ui_wm_snap(&wm, 0, UI_SNAP_LEFT, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 0 && wm.w[0].cur.y == 30 && wm.w[0].cur.w == 640 && wm.w[0].cur.h == 722);
    CHECK(wm.w[0].snap == UI_SNAP_LEFT && !wm.w[0].maximized);
    CHECK(wm.w[0].restore.x == 64 && wm.w[0].restore.w == 1152);
    ui_wm_snap(&wm, 0, UI_SNAP_RIGHT, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 640 && wm.w[0].cur.w == 640 && wm.w[0].snap == UI_SNAP_RIGHT);
    CHECK(wm.w[0].restore.x == 64 && wm.w[0].restore.w == 1152);
    ui_wm_snap(&wm, 0, UI_SNAP_MAX, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 0 && wm.w[0].cur.y == 30 && wm.w[0].cur.w == 1280 && wm.w[0].cur.h == 722);
    CHECK(wm.w[0].maximized && wm.w[0].snap == 0);
    ui_wm_snap(&wm, 0, UI_SNAP_NONE, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 64 && wm.w[0].cur.y == 70 && wm.w[0].cur.w == 1152 && wm.w[0].cur.h == 642);
    CHECK(!wm.w[0].maximized && wm.w[0].snap == 0);
    /* Restore without a previous snap changes nothing. */
    ui_wm_snap(&wm, 0, UI_SNAP_NONE, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 64 && wm.w[0].cur.w == 1152);
    /* Maximize directly, then restore. */
    ui_wm_snap(&wm, 0, UI_SNAP_MAX, 1280, 800, 30, 48);
    CHECK(wm.w[0].maximized && wm.w[0].cur.w == 1280);
    ui_wm_snap(&wm, 0, UI_SNAP_MAX, 1280, 800, 30, 48);
    CHECK(wm.w[0].maximized && wm.w[0].cur.w == 1280 && wm.w[0].restore.w == 1152);
    ui_wm_snap(&wm, 0, UI_SNAP_NONE, 1280, 800, 30, 48);
    CHECK(!wm.w[0].maximized && wm.w[0].cur.w == 1152);
    /* A restore rect that no longer fits the screen is clamped. */
    ui_wm_init(&wm);
    UiRect off = { 900, 500, 500, 400 };
    CHECK(ui_wm_open(&wm, 0, off) == 0);
    ui_wm_snap(&wm, 0, UI_SNAP_MAX, 1280, 800, 30, 48);
    ui_wm_snap(&wm, 0, UI_SNAP_NONE, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 780 && wm.w[0].cur.y == 352 && wm.w[0].cur.w == 500 && wm.w[0].cur.h == 400);
    /* Unknown edges and missing windows do not change anything. */
    ui_wm_snap(&wm, 0, 99, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 780 && !wm.w[0].maximized);
    ui_wm_snap(&wm, 4, UI_SNAP_MAX, 1280, 800, 30, 48);
    CHECK(!wm.w[4].exists);

    /* Dragging: stays inside the work area (never under the taskbar). */
    ui_wm_init(&wm);
    CHECK(ui_wm_open(&wm, 0, r0) == 0);
    ui_wm_move(&wm, 0, 40, 20, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 104 && wm.w[0].cur.y == 90);
    ui_wm_move(&wm, 0, -500, -500, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 0 && wm.w[0].cur.y == 30);
    ui_wm_move(&wm, 0, 5000, 5000, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 128 && wm.w[0].cur.y == 110);
    /* Snapped or maximized windows do not move. */
    ui_wm_snap(&wm, 0, UI_SNAP_RIGHT, 1280, 800, 30, 48);
    ui_wm_move(&wm, 0, -100, 50, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 640 && wm.w[0].cur.y == 30);
    ui_wm_snap(&wm, 0, UI_SNAP_MAX, 1280, 800, 30, 48);
    ui_wm_move(&wm, 0, -100, 50, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 0 && wm.w[0].cur.y == 30);

    /* Resize from each edge and corner, with minimum and maximum limits. */
    ui_wm_init(&wm);
    CHECK(ui_wm_open(&wm, 0, r0) == 0);
    ui_wm_resize(&wm, 0, UI_RESIZE_RIGHT, -100, 0, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 64 && wm.w[0].cur.y == 70 && wm.w[0].cur.w == 1052 && wm.w[0].cur.h == 642);
    ui_wm_resize(&wm, 0, UI_RESIZE_RIGHT, 500, 0, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.w == 1216);
    ui_wm_resize(&wm, 0, UI_RESIZE_RIGHT, -2000, 0, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.w == 420 && wm.w[0].cur.x == 64);
    ui_wm_resize(&wm, 0, UI_RESIZE_RIGHT, 732, 0, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.w == 1152);
    ui_wm_resize(&wm, 0, UI_RESIZE_LEFT, 100, 0, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 164 && wm.w[0].cur.w == 1052);
    ui_wm_resize(&wm, 0, UI_RESIZE_LEFT, 2000, 0, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 796 && wm.w[0].cur.w == 420);   /* right edge stays at 1216 */
    ui_wm_resize(&wm, 0, UI_RESIZE_LEFT, -100, 0, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 696 && wm.w[0].cur.w == 520);
    ui_wm_resize(&wm, 0, UI_RESIZE_LEFT, -5000, 0, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 0 && wm.w[0].cur.w == 1216);
    ui_wm_resize(&wm, 0, UI_RESIZE_BOTTOM, 0, -500, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.h == 260 && wm.w[0].cur.y == 70);
    ui_wm_resize(&wm, 0, UI_RESIZE_BOTTOM, 0, 5000, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.h == 682);   /* 800 - 48 - 70: stops above the taskbar */
    /* Bottom edge is now at 70 + 682 = 752 (right above the taskbar). */
    ui_wm_resize(&wm, 0, UI_RESIZE_TOP, 0, 100, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.y == 170 && wm.w[0].cur.h == 582);   /* bottom edge stays */
    ui_wm_resize(&wm, 0, UI_RESIZE_TOP, 0, 2000, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.y == 492 && wm.w[0].cur.h == 260);
    ui_wm_resize(&wm, 0, UI_RESIZE_TOP, 0, -5000, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.y == 30 && wm.w[0].cur.h == 722);    /* stops below the top bar */
    ui_wm_resize(&wm, 0, UI_RESIZE_RIGHT | UI_RESIZE_BOTTOM, -2000, -2000, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.w == 420 && wm.w[0].cur.h == 260);
    /* Zero delta, no edges, snapped window: no change. */
    int rx = wm.w[0].cur.x, ry = wm.w[0].cur.y, rw2 = wm.w[0].cur.w, rh2 = wm.w[0].cur.h;
    ui_wm_resize(&wm, 0, 0, 50, 50, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == rx && wm.w[0].cur.y == ry && wm.w[0].cur.w == rw2 && wm.w[0].cur.h == rh2);
    ui_wm_snap(&wm, 0, UI_SNAP_MAX, 1280, 800, 30, 48);
    ui_wm_resize(&wm, 0, UI_RESIZE_RIGHT | UI_RESIZE_BOTTOM, -200, -200, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.w == 1280 && wm.w[0].cur.h == 722);
    /* Snap regions when a title-bar drag is released. */
    CHECK(ui_wm_drop_edge(0, 300, 1280, 30) == UI_SNAP_LEFT);
    CHECK(ui_wm_drop_edge(6, 300, 1280, 30) == UI_SNAP_LEFT);
    CHECK(ui_wm_drop_edge(7, 300, 1280, 30) == UI_SNAP_NONE);
    CHECK(ui_wm_drop_edge(1273, 300, 1280, 30) == UI_SNAP_RIGHT);
    CHECK(ui_wm_drop_edge(1272, 300, 1280, 30) == UI_SNAP_NONE);
    CHECK(ui_wm_drop_edge(640, 30, 1280, 30) == UI_SNAP_MAX);
    CHECK(ui_wm_drop_edge(640, 32, 1280, 30) == UI_SNAP_MAX);
    CHECK(ui_wm_drop_edge(640, 33, 1280, 30) == UI_SNAP_NONE);
    CHECK(ui_wm_drop_edge(2, 31, 1280, 30) == UI_SNAP_LEFT);   /* left edge wins in the corner */

    /* Alt+Tab: MRU order, hold and tap, quick tap, Esc cancel. */
    ui_wm_init(&wm);
    CHECK(ui_wm_open(&wm, 0, r0) == 0 && ui_wm_open(&wm, 1, r1) == 0 && ui_wm_open(&wm, 2, r0) == 0);
    CHECK(wm.active == 2 && wm.mru[0] == 2 && wm.mru[1] == 1 && wm.mru[2] == 0);
    UiAltTab at;
    /* MRU is [2, 1, 0], active 2. The first Tab selects the previous window. */
    ui_alt_tab_begin(&wm, &at);
    CHECK(at.open && ui_alt_tab_selected(&wm, &at) == 1);
    ui_alt_tab_next(&wm, &at, 1);
    CHECK(ui_alt_tab_selected(&wm, &at) == 0);
    ui_alt_tab_next(&wm, &at, 1);
    CHECK(ui_alt_tab_selected(&wm, &at) == 2);
    ui_alt_tab_next(&wm, &at, 1);
    CHECK(ui_alt_tab_selected(&wm, &at) == 1);                 /* wraps around */
    ui_alt_tab_next(&wm, &at, -1);
    CHECK(ui_alt_tab_selected(&wm, &at) == 2);
    ui_alt_tab_next(&wm, &at, -1);
    CHECK(ui_alt_tab_selected(&wm, &at) == 0);                 /* Shift+Tab goes back */
    CHECK(ui_alt_tab_commit(&wm, &at) == 0);
    CHECK(!at.open && wm.active == 0 && wm.z[2] == 0);
    CHECK(wm.mru[0] == 0 && wm.mru[1] == 2 && wm.mru[2] == 1);
    /* Quick tap: one Tab and release switches to the previous window. */
    ui_alt_tab_begin(&wm, &at);
    CHECK(ui_alt_tab_selected(&wm, &at) == 2);
    CHECK(ui_alt_tab_commit(&wm, &at) == 2);
    CHECK(wm.active == 2 && wm.z[2] == 2);
    CHECK(wm.mru[0] == 2 && wm.mru[1] == 0 && wm.mru[2] == 1);
    /* Hold and tap twice: second previous window, then commit. */
    ui_alt_tab_begin(&wm, &at);
    CHECK(ui_alt_tab_selected(&wm, &at) == 0);
    ui_alt_tab_next(&wm, &at, 1);
    CHECK(ui_alt_tab_selected(&wm, &at) == 1);
    CHECK(ui_alt_tab_commit(&wm, &at) == 1);
    CHECK(wm.active == 1 && wm.z[2] == 1 && wm.mru[0] == 1 && wm.mru[1] == 2 && wm.mru[2] == 0);
    /* Esc cancels: selection is discarded and nothing is focused. */
    ui_alt_tab_begin(&wm, &at);
    CHECK(ui_alt_tab_selected(&wm, &at) == 2);
    ui_alt_tab_cancel(&at);
    CHECK(!at.open && ui_alt_tab_selected(&wm, &at) == -1);
    CHECK(wm.active == 1 && wm.mru[0] == 1 && wm.z[2] == 1);
    /* Minimized windows stay in the Alt+Tab list and come back when chosen. */
    ui_wm_minimize(&wm, 0);
    ui_alt_tab_begin(&wm, &at);
    ui_alt_tab_next(&wm, &at, 1);
    CHECK(ui_alt_tab_selected(&wm, &at) == 0);
    CHECK(ui_alt_tab_commit(&wm, &at) == 0);
    CHECK(wm.active == 0 && !wm.w[0].minimized && wm.z[2] == 0);
    /* All minimized (no active window): the first Tab picks the most recent. */
    ui_wm_minimize(&wm, 0);
    ui_wm_minimize(&wm, 1);
    ui_wm_minimize(&wm, 2);
    CHECK(wm.active == -1 && wm.nmru == 3);
    ui_alt_tab_begin(&wm, &at);
    CHECK(at.open && ui_alt_tab_selected(&wm, &at) == wm.mru[0]);
    CHECK(ui_alt_tab_commit(&wm, &at) == wm.mru[0]);
    /* Empty manager and NULL arguments are safe. */
    ui_wm_init(&wm);
    ui_alt_tab_begin(&wm, &at);
    CHECK(!at.open && ui_alt_tab_commit(&wm, &at) == -1);
    ui_alt_tab_next(&wm, &at, 1);
    ui_alt_tab_cancel(NULL);
    ui_alt_tab_next(NULL, NULL, 1);
    CHECK(ui_alt_tab_selected(NULL, NULL) == -1);
    ui_wm_init(NULL);
    ui_wm_open(NULL, 0, r0);
    ui_wm_close(NULL, 0);
    ui_wm_focus(NULL, 0);
    ui_wm_minimize(NULL, 0);
    ui_wm_minimize_all(NULL);
    ui_wm_task_click(NULL, 0);
    ui_wm_snap(NULL, 0, UI_SNAP_MAX, 1280, 800, 30, 48);
    ui_wm_move(NULL, 0, 1, 1, 800, 600, 30, 48);
    ui_wm_resize(NULL, 0, UI_RESIZE_RIGHT, 1, 1, 800, 600, 30, 48);
    ui_alt_tab_begin(NULL, &at);
    ui_wm_init(&wm);
    ui_wm_open(&wm, 0, r0);
    ui_wm_move(&wm, 0, 10, 10, 1280, 800, 30, 48);
    ui_wm_resize(&wm, 0, UI_RESIZE_RIGHT, 10, 10, 1280, 800, 30, 48);
    CHECK(wm.w[0].cur.x == 74 && wm.w[0].cur.w == 1162);

    /* ---------- start menu search over apps and settings pages ---------- */
    static const UiSearchItem sitems[] = {
        {"Installieren", "installation partition loeschen löschen festplatte disk"},
        {"Laufwerke", "laufwerke platten partitionen pruefen disks"},
        {"System", "version kernel speicher firmware info"},
        {"Einstellungen", "hintergrund uhrzeit akzent"},
        {"Netzwerk", "netz lan internet verbindung status"},
        {"App-Store", "store flathub apps"},
        {"Hilfe", "hilfe shortcuts tastatur maus"},
        {"Sperren", "lock bildschirm"},
        {"Ton", "einstellungen hintergrund-ton dunkelgrau anthrazit warm"},
        {"Hintergrund", "einstellungen hintergrundbild raster streifen bloecke ruhig"},
        {"Uhrzeit", "einstellungen uhrzeit-format 24 12 stunden"},
        {"Animation", "einstellungen bewegter hintergrund punkte dots"},
        {"Akzentfarbe", "einstellungen akzent rgb palette bernstein"},
    };
    const int SI = (int)(sizeof(sitems) / sizeof(sitems[0]));
    int so[16];
    CHECK(ui_filter_items(sitems, SI, "netzwerk", so) == 1 && so[0] == 4);
    CHECK(ui_filter_items(sitems, SI, "Netz", so) == 1 && so[0] == 4);
    CHECK(ui_filter_items(sitems, SI, "ton", so) == 1 && so[0] == 8);
    CHECK(ui_filter_items(sitems, SI, "sperren", so) == 1 && so[0] == 7);
    CHECK(ui_filter_items(sitems, SI, "hintergrund", so) == 4);
    CHECK(so[0] == 3 && so[1] == 8 && so[2] == 9 && so[3] == 11);
    CHECK(ui_filter_items(sitems, SI, "uhr", so) == 2 && so[0] == 3 && so[1] == 10);
    CHECK(ui_filter_items(sitems, SI, "AKZENT", so) == 2 && so[0] == 3 && so[1] == 12);
    CHECK(ui_filter_items(sitems, SI, "loeschen", so) == 1 && so[0] == 0);
    CHECK(ui_filter_items(sitems, SI, "löschen", so) == 1 && so[0] == 0);
    CHECK(ui_filter_items(sitems, SI, "loschen", so) == 1 && so[0] == 0);
    CHECK(ui_filter_items(sitems, SI, "xyz", so) == 0);
    CHECK(ui_filter_items(sitems, SI, "", so) == SI);
    CHECK(ui_filter_items(sitems, SI, "store", so) == 1 && so[0] == 5);
    CHECK(ui_filter_items(NULL, SI, "ton", so) == 0);
    CHECK(ui_filter_items(sitems, SI, "ton", NULL) == 0);
    CHECK(ui_filter_items(sitems, 0, "ton", so) == 0);

#include "test_ui_logic_051.inc"
#include "test_ui_logic_052.inc"
#include "test_ui_logic_053.inc"
#include "test_ui_logic_054.inc"
#include "test_ui_logic_055.inc"
#include "test_ui_logic_056.inc"
#include "test_ui_logic_057.inc"

    if (failures) {
        printf("UI logic tests: %d failure(s)\n", failures);
        return 1;
    }
#include "test_ui_logic_058.inc"
#include "test_ui_logic_059.inc"
#include "test_ui_logic_060.inc"
#include "test_ui_logic_061.inc"
#include "test_ui_logic_062.inc"
#include "test_ui_logic_063.inc"
#include "test_ui_logic_064.inc"
#include "test_ui_logic_065.inc"
#include "test_ui_logic_066.inc"
#include "test_ui_logic_067.inc"
#include "test_ui_logic_068.inc"
#include "test_ui_logic_069.inc"
#include "test_ui_logic_070.inc"
#include "test_ui_logic_071.inc"
#include "test_ui_logic_072.inc"
#include "test_ui_logic_073.inc"
#include "test_ui_logic_074.inc"
#include "test_ui_logic_075.inc"
    if (failures) {
        printf("UI logic tests: %d failure(s)\n", failures);
        return 1;
    }
    printf("UI logic tests: OK\n");
    return 0;
}
