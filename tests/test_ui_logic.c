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

    if (failures) {
        printf("UI logic tests: %d failure(s)\n", failures);
        return 1;
    }
    printf("UI logic tests: OK\n");
    return 0;
}
