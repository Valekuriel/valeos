/* Point 12 (0.1.0-beta.20): permission and owner-id helpers for the file
 * explorer rights dialog. */
{
    char pm[10];
    ui_perm_format(0644, pm);
    CHECK(!strcmp(pm, "rw-r--r--"));
    ui_perm_format(0755, pm);
    CHECK(!strcmp(pm, "rwxr-xr-x"));
    ui_perm_format(0600, pm);
    CHECK(!strcmp(pm, "rw-------"));
    ui_perm_format(0777, pm);
    CHECK(!strcmp(pm, "rwxrwxrwx"));
    unsigned mode = 0;
    CHECK(ui_perm_parse("0644", &mode) == 0 && mode == 0644);
    CHECK(ui_perm_parse("644", &mode) == 0 && mode == 0644);
    CHECK(ui_perm_parse(" 755 ", &mode) == 0 && mode == 0755);
    CHECK(ui_perm_parse("1777", &mode) == 0 && mode == 01777);
    CHECK(ui_perm_parse("", &mode) != 0);
    CHECK(ui_perm_parse("08", &mode) != 0);
    CHECK(ui_perm_parse("77777", &mode) != 0);
    CHECK(ui_perm_parse("abc", &mode) != 0);
    CHECK(ui_perm_parse(NULL, &mode) != 0);
    unsigned id = 0;
    CHECK(ui_id_parse("1000", &id) == 0 && id == 1000);
    CHECK(ui_id_parse(" 0 ", &id) == 0 && id == 0);
    CHECK(ui_id_parse("root", &id) != 0);
    CHECK(ui_id_parse("", &id) != 0);
    CHECK(ui_id_parse(NULL, &id) != 0);
}
