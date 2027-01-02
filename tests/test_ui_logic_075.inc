/* 0.1.0-beta.23: suggested names for a new file. */
{
    char out[40];
    CHECK(ui_new_file_name("Neue Datei", ".txt", 1, out, sizeof(out)) == 14 &&
          !strcmp(out, "Neue Datei.txt"));
    CHECK(ui_new_file_name("Neue Datei", ".txt", 2, out, sizeof(out)) == 16 &&
          !strcmp(out, "Neue Datei 2.txt"));
    CHECK(ui_new_file_name("Neue Datei", ".txt", 12, out, sizeof(out)) == 17 &&
          !strcmp(out, "Neue Datei 12.txt"));
    CHECK(ui_new_file_name("Neue Datei", ".txt", 0, out, sizeof(out)) == 14 &&
          !strcmp(out, "Neue Datei.txt"));
    CHECK(ui_new_file_name("Plan", ".md", 3, out, sizeof(out)) == 9 &&
          !strcmp(out, "Plan 3.md"));
    CHECK(ui_new_file_name(NULL, ".txt", 1, out, sizeof(out)) == 0 && out[0] == 0);
    CHECK(ui_new_file_name("A", NULL, 1, out, sizeof(out)) == 0);
    CHECK(ui_new_file_name("Neue Datei", ".txt", 2, out, 10) == 0 && out[0] == 0);
    CHECK(ui_new_file_name("A", ".txt", 2, NULL, sizeof(out)) == 0);
    CHECK(ui_new_file_name("A", ".txt", 2, out, 0) == 0);

    /* The Notes title filter reuses the umlaut-aware file search matcher. */
    CHECK(ui_files_matches("Einkauf", "ein"));
    CHECK(!ui_files_matches("Arbeit", "ein"));
    CHECK(ui_files_matches("Für dich", "FÜR"));
    CHECK(ui_files_matches("Straße", "STRASSE"));
}
