/* 0.1.0-beta.18: store manifest/index parsing and dependency checks. */
    {
        UiStoreManifest sm;
        const char *good =
            "format=1\nid=notizen\nname=Notizen Plus\nversion=1.0.0\n"
            "description=Notizen mit Suche.\nicon=icon.ppm\n"
            "entry=usr/share/valeos/apps/notizen/run.sh\ndepends=basis>=1.0.0\n"
            "requires=0.1.0-beta.14\n"
            "key_id=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n"
            "size=100\nfiles=2\n";
        CHECK(ui_store_parse_manifest(good, &sm) == 1);
        CHECK(!strcmp(sm.id, "notizen") && !strcmp(sm.version, "1.0.0"));
        CHECK(!strcmp(sm.icon, "icon.ppm") && !strcmp(sm.depends, "basis>=1.0.0"));
        CHECK(sm.files == 2 && sm.size == 100);
        CHECK(ui_store_id_ok("notizen") && ui_store_id_ok("demo-2") && ui_store_id_ok("a_b"));
        CHECK(!ui_store_id_ok("Notizen") && !ui_store_id_ok("../x") && !ui_store_id_ok(""));
        CHECK(ui_store_depends_ok("") && ui_store_depends_ok("basis>=1.0.0,rechner"));
        CHECK(!ui_store_depends_ok("basis>=") && !ui_store_depends_ok("basis,"));
        const char *badid =
            "format=1\nid=Notizen\nname=X\nversion=1.0.0\nicon=icon.ppm\n"
            "key_id=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n"
            "size=1\nfiles=1\n";
        CHECK(ui_store_parse_manifest(badid, &sm) == 0);
        const char *badicon =
            "format=1\nid=notizen\nname=X\nversion=1.0.0\nicon=../icon.ppm\n"
            "key_id=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n"
            "size=1\nfiles=1\n";
        CHECK(ui_store_parse_manifest(badicon, &sm) == 0);
        const char *badver =
            "format=1\nid=notizen\nname=X\nversion=1.0\nicon=icon.ppm\n"
            "key_id=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n"
            "size=1\nfiles=1\n";
        CHECK(ui_store_parse_manifest(badver, &sm) == 0);

        UiStoreApp sa[4];
        const char *idx =
            "format=1\n"
            "APP\tbasis\t1.0.0\tBasis-Demo\tKlein.\tvaleos-basis-1.0.0.vapp\t"
            "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\t597\t\n"
            "APP\tnotizen\t1.0.0\tNotizen Plus\tNotizen.\tvaleos-notizen-1.0.0.vapp\t"
            "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210\t606\tbasis>=1.0.0\n";
        CHECK(ui_store_parse_index(idx, sa, 4) == 2);
        CHECK(!strcmp(sa[0].id, "basis") && !sa[0].depends[0] && sa[0].size == 597);
        CHECK(!strcmp(sa[1].id, "notizen") && !strcmp(sa[1].depends, "basis>=1.0.0"));
        CHECK(!strcmp(sa[1].sha256, "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210"));
        CHECK(ui_store_parse_index("format=1\nAPP\tonly\n", sa, 4) == -1);
        CHECK(ui_store_parse_index("format=1\n", sa, 4) == 0);

        UiStoreInstalled si[2];
        memset(si, 0, sizeof(si));
        char miss[UI_STORE_DEP_LEN] = "";
        CHECK(!ui_store_deps_ok("basis>=1.0.0", si, 0, miss, sizeof(miss)));
        CHECK(!strcmp(miss, "basis>=1.0.0"));
        strcpy(si[0].id, "basis");
        strcpy(si[0].version, "1.0.0");
        CHECK(ui_store_deps_ok("basis>=1.0.0", si, 1, miss, sizeof(miss)));
        CHECK(!ui_store_deps_ok("basis>=1.1.0", si, 1, miss, sizeof(miss)));
        CHECK(ui_store_installed_find(si, 1, "basis") == 0);
        CHECK(ui_store_installed_find(si, 1, "rechner") == -1);
    }
