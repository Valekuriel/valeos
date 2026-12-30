/* 0.1.0-beta.16 round: password_min_length shared by shell and daemon. */
    printf("0.1.0-beta.16 password policy tests...\n");
    {
        CHECK(ui_password_min_length() == UI_PW_MIN);
        CHECK(ui_password_parse_min_length("password_min_length=8\n") == 8);
        CHECK(ui_password_parse_min_length("login_hash_iterations=4096\npassword_min_length = 12\n") == 12);
        CHECK(ui_password_parse_min_length("password_min_length=64\n") == 64);
        CHECK(ui_password_parse_min_length("password_min_length=4\n") == 4);
        CHECK(ui_password_parse_min_length("password_min_length=3\n") == 0);
        CHECK(ui_password_parse_min_length("password_min_length=65\n") == 0);
        CHECK(ui_password_parse_min_length("password_min_length=abc\n") == 0);
        CHECK(ui_password_parse_min_length("password_min_length=8x\n") == 0);
        CHECK(ui_password_parse_min_length("") == 0);
        CHECK(ui_password_parse_min_length(NULL) == 0);
        CHECK(ui_password_set_min_length(8) == 1 && ui_password_min_length() == 8);
        CHECK(!ui_password_valid("abcd"));
        CHECK(ui_password_valid("abcdefgh"));
        CHECK(ui_password_set_min_length(3) == 0 && ui_password_min_length() == 8);
        CHECK(ui_password_set_min_length(65) == 0 && ui_password_min_length() == 8);
        /* Existing login records with 4 characters stay checkable. */
        char rec[160] = "";
        CHECK(ui_password_make_record("nacht", "0123456789abcdef", rec, sizeof(rec)) != 0);
        ui_password_set_min_length(4);
        CHECK(ui_password_make_record("nacht", "0123456789abcdef", rec, sizeof(rec)) == 0);
        ui_password_set_min_length(8);
        CHECK(ui_password_check("nacht", rec) == 1);
        CHECK(ui_password_change_check(rec, "nacht", "kurz", "kurz") == UI_PWCHANGE_INVALID);
        CHECK(ui_password_change_check(rec, "nacht", "langgenug", "langgenug") == UI_PWCHANGE_OK);
        CHECK(ui_password_make_record("kurz", "0123456789abcdef", rec, sizeof(rec)) != 0);
        CHECK(ui_password_set_min_length(UI_PW_MIN) == 1 && ui_password_min_length() == UI_PW_MIN);
        CHECK(ui_password_valid("abcd") && ui_password_change_check(NULL, "a", "b", "b") == UI_PWCHANGE_NO_RECORD);
    }
