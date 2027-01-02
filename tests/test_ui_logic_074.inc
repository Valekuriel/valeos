/* 0.1.0-beta.22: calculator in the start search, text clipboard helpers. */
{
    char out[40];
    CHECK(ui_calc_eval("12*7", 0, out, sizeof(out)) == 1 && !strcmp(out, "84"));
    CHECK(ui_calc_eval(" 7 - 2 ", 0, out, sizeof(out)) == 1 && !strcmp(out, "5"));
    CHECK(ui_calc_eval("1,5+2,25", 0, out, sizeof(out)) == 1 && !strcmp(out, "3.75"));
    CHECK(ui_calc_eval("1,5+2,25", 1, out, sizeof(out)) == 1 && !strcmp(out, "3,75"));
    CHECK(ui_calc_eval("12/8", 1, out, sizeof(out)) == 1 && !strcmp(out, "1,5"));
    CHECK(ui_calc_eval("1/3", 1, out, sizeof(out)) == 1 && !strcmp(out, "0,333333"));
    CHECK(ui_calc_eval("0.1+0.2", 0, out, sizeof(out)) == 1 && !strcmp(out, "0.3"));
    CHECK(ui_calc_eval("(2+3)^2", 0, out, sizeof(out)) == 1 && !strcmp(out, "25"));
    CHECK(ui_calc_eval("-2^2", 0, out, sizeof(out)) == 1 && !strcmp(out, "-4"));
    CHECK(ui_calc_eval("2^3^2", 0, out, sizeof(out)) == 1 && !strcmp(out, "512"));
    CHECK(ui_calc_eval("3--2", 0, out, sizeof(out)) == 1 && !strcmp(out, "5"));
    CHECK(ui_calc_eval("50%", 0, out, sizeof(out)) == 1 && !strcmp(out, "0.5"));
    CHECK(ui_calc_eval("200*10%", 0, out, sizeof(out)) == 1 && !strcmp(out, "20"));
    CHECK(ui_calc_eval("=6*7", 0, out, sizeof(out)) == 1 && !strcmp(out, "42"));
    CHECK(ui_calc_eval("6*7=", 0, out, sizeof(out)) == 1 && !strcmp(out, "42"));
    CHECK(ui_calc_eval("2*-3", 0, out, sizeof(out)) == 1 && !strcmp(out, "-6"));
    CHECK(ui_calc_eval("999999*999999", 0, out, sizeof(out)) == 1 && !strcmp(out, "999998000001"));

    /* No operator, syntax errors, division by zero and range overflow. */
    CHECK(ui_calc_eval("12", 0, out, sizeof(out)) == 0 && out[0] == 0);
    CHECK(ui_calc_eval("-12", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("12+", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("12*/3", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("1/0", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("2+3)", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("(2+3", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("()", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("abc", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("12a", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("2,5,5", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("1e5", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("  ", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval(NULL, 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("999999999999*2", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("10^300", 0, out, sizeof(out)) == 0);
    CHECK(ui_calc_eval("12*7", 0, out, 2) == 0 && out[0] == 0);
    CHECK(ui_calc_eval("12*7", 0, NULL, sizeof(out)) == 0);

    /* Clipboard stores one line and never cuts a UTF-8 sequence. */
    char clip[16];
    CHECK(ui_clip_take(clip, sizeof(clip), "a\r\nb\tc") == 5 && !strcmp(clip, "a b c"));
    CHECK(ui_clip_take(clip, sizeof(clip), "") == 0 && clip[0] == 0);
    CHECK(ui_clip_take(clip, sizeof(clip), NULL) == 0 && clip[0] == 0);
    CHECK(ui_clip_take(NULL, sizeof(clip), "x") == 0);
    CHECK(ui_clip_take(clip, 0, "x") == 0);
    CHECK(ui_clip_take(clip, 5, "äää") == 4 && !strcmp(clip, "ää"));
    CHECK(ui_clip_take(clip, 4, "äää") == 2 && !strcmp(clip, "ä"));
    CHECK(ui_clip_take(clip, sizeof(clip), "12345678901234567890") == 15 && strlen(clip) == 15);

    CHECK(ui_text_fit("ää", 4) == 4);
    CHECK(ui_text_fit("ää", 3) == 2);
    CHECK(ui_text_fit("ää", 1) == 0);
    CHECK(ui_text_fit("abc", 10) == 3);
    CHECK(ui_text_fit("abc", 0) == 0);
    CHECK(ui_text_fit(NULL, 5) == 0);
}
