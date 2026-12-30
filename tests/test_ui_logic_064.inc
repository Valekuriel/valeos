/* 0.1.0-beta.14 update round: semver, channel filter, GitHub release feed,
 * release notes excerpt, check interval, SHA-256. Included from test_ui_logic.c. */
    printf("0.1.0-beta.14 update logic tests...\n");
    {
        UiVersion a, b, c;
        CHECK(ui_version_parse("v0.1.0-beta.14", &a) && a.major == 0 && a.minor == 1 && a.patch == 0);
        CHECK(!strcmp(a.pre, "beta.14"));
        CHECK(ui_version_parse("0.2.0", &b) && b.valid && !b.pre[0]);
        CHECK(ui_version_parse("V1.2.3+build.5", &c) && c.major == 1 && c.minor == 2 && c.patch == 3 && !c.pre[0]);
        CHECK(!ui_version_parse("1.2", &a) && !ui_version_parse("1.2.x", &a));
        CHECK(!ui_version_parse("v1.2.3-", &a) && !ui_version_parse("v1.2.3-beta..1", &a));
        CHECK(!ui_version_parse(NULL, &a));

        ui_version_parse("1.0.0-alpha", &a);
        ui_version_parse("1.0.0-alpha.1", &b);
        ui_version_parse("1.0.0-alpha.beta", &c);
        CHECK(ui_version_cmp(&a, &b) < 0 && ui_version_cmp(&b, &c) < 0);
        ui_version_parse("1.0.0-beta", &a);
        ui_version_parse("1.0.0-beta.2", &b);
        ui_version_parse("1.0.0-beta.11", &c);
        CHECK(ui_version_cmp(&a, &b) < 0 && ui_version_cmp(&b, &c) < 0);
        ui_version_parse("1.0.0-rc.1", &a);
        ui_version_parse("1.0.0", &b);
        CHECK(ui_version_cmp(&a, &b) < 0);
        ui_version_parse("0.1.0-beta.14", &a);
        ui_version_parse("0.1.0-beta.14", &b);
        CHECK(ui_version_cmp(&a, &b) == 0);
        ui_version_parse("1.2.10", &a);
        ui_version_parse("1.2.9", &b);
        CHECK(ui_version_cmp(&a, &b) > 0);
        CHECK(ui_version_cmp(NULL, &b) == 0);

        CHECK(ui_update_channel_allows(1, UI_UPD_CHANNEL_BETA));
        CHECK(!ui_update_channel_allows(1, UI_UPD_CHANNEL_STABLE));
        CHECK(ui_update_channel_allows(0, UI_UPD_CHANNEL_STABLE));
        CHECK(ui_update_channel_allows(0, UI_UPD_CHANNEL_BETA));

        const char *feed =
            "[\n"
            " {\"tag_name\":\"v0.2.0-beta.1\",\"name\":\"Beta 1\",\"prerelease\":true,\"draft\":false,"
            "\"published_at\":\"2026-12-30T10:00:00Z\",\"html_url\":\"https://example.test/r/1\","
            "\"body\":\"Line one.\\n\\nLine two \\\"quoted\\\" \\u00e4.\","
            "\"assets\":[{\"name\":\"valeos-0.2.0-beta.1-update.tar.gz\",\"size\":2048,"
            "\"browser_download_url\":\"https://example.test/a/update.tar.gz\"},"
            "{\"name\":\"valeos-0.2.0-beta.1-update.tar.gz.sha256\",\"size\":90,"
            "\"browser_download_url\":\"https://example.test/a/update.tar.gz.sha256\"}]},\n"
            " {\"tag_name\":\"v0.1.1\",\"name\":\"Stable 0.1.1\",\"prerelease\":false,\"draft\":false,"
            "\"published_at\":\"2026-12-20T10:00:00Z\",\"html_url\":\"https://example.test/r/2\","
            "\"body\":\"Stable notes\",\"assets\":["
            "{\"name\":\"valeos-0.1.1.iso\",\"size\":4096,\"browser_download_url\":\"https://example.test/a/stable.iso\"}]},\n"
            " {\"tag_name\":\"v9.9.9\",\"name\":\"Draft\",\"prerelease\":false,\"draft\":true,"
            "\"published_at\":\"2026-12-31T10:00:00Z\",\"body\":\"draft\",\"assets\":[]},\n"
            " {\"tag_name\":\"v0.1.0-beta.13\",\"name\":\"Old\",\"prerelease\":true,\"draft\":false,"
            "\"published_at\":\"2026-12-01T10:00:00Z\",\"body\":\"old\",\"assets\":[]}\n"
            "]\n";
        UiRelease rel;
        memset(&rel, 0, sizeof(rel));
        CHECK(ui_update_pick_release(feed, "0.1.0-beta.14", UI_UPD_CHANNEL_BETA, &rel) == 1);
        CHECK(!strcmp(rel.tag, "v0.2.0-beta.1") && rel.prerelease == 1);
        CHECK(!strcmp(rel.name, "Beta 1") && !strcmp(rel.published, "2026-12-30T10:00:00Z"));
        CHECK(!strcmp(rel.url, "https://example.test/r/1"));
        CHECK(strstr(rel.notes, "Line one.\n") != NULL && strstr(rel.notes, "\"quoted\"") != NULL);
        CHECK(rel.has_asset && !strcmp(rel.asset_name, "valeos-0.2.0-beta.1-update.tar.gz"));
        CHECK(!strcmp(rel.asset_url, "https://example.test/a/update.tar.gz") && rel.asset_size == 2048);
        CHECK(rel.has_sha && !strcmp(rel.sha_name, "valeos-0.2.0-beta.1-update.tar.gz.sha256"));
        CHECK(!strcmp(rel.sha_url, "https://example.test/a/update.tar.gz.sha256"));

        memset(&rel, 0, sizeof(rel));
        CHECK(ui_update_pick_release(feed, "0.1.0-beta.14", UI_UPD_CHANNEL_STABLE, &rel) == 1);
        CHECK(!strcmp(rel.tag, "v0.1.1") && rel.prerelease == 0 && rel.has_asset);
        CHECK(!strcmp(rel.asset_name, "valeos-0.1.1.iso") && !rel.has_sha);
        /* Same feed against a current version that is already newer: none. */
        CHECK(ui_update_pick_release(feed, "0.2.0", UI_UPD_CHANNEL_BETA, &rel) == 0);
        CHECK(ui_update_pick_release(feed, "0.2.0-beta.1", UI_UPD_CHANNEL_BETA, &rel) == 0);
        CHECK(ui_update_pick_release("[]", "0.1.0", UI_UPD_CHANNEL_BETA, &rel) == 0);
        CHECK(ui_update_pick_release("{}", "0.1.0", UI_UPD_CHANNEL_BETA, &rel) == -1);
        CHECK(ui_update_pick_release("bad", "0.1.0", UI_UPD_CHANNEL_BETA, &rel) == -1);
        CHECK(ui_update_pick_release(NULL, "0.1.0", UI_UPD_CHANNEL_BETA, &rel) == -1);
        CHECK(ui_update_pick_release(feed, "bad", UI_UPD_CHANNEL_BETA, &rel) == -1);

        char ex[64];
        ui_update_notes_excerpt("Line one.\r\n\r\n\r\nLine two   with   spaces\n", ex, sizeof(ex));
        CHECK(!strcmp(ex, "Line one.\nLine two with spaces"));
        ui_update_notes_excerpt("", ex, sizeof(ex));
        CHECK(ex[0] == 0);
        ui_update_notes_excerpt(NULL, ex, sizeof(ex));
        CHECK(ex[0] == 0);
        ui_update_notes_excerpt("abcdefghijklmnopqrstuvwxyz", ex, 10);
        CHECK(!strcmp(ex, "abcdef..."));
        ui_update_notes_excerpt("123456789", ex, 4);
        CHECK(!strcmp(ex, "123"));

        CHECK(ui_update_due(0, 1000, 86400));
        CHECK(ui_update_due(100, 100 + 86400, 86400));
        CHECK(!ui_update_due(100, 100 + 86399, 86400));
        CHECK(ui_update_due(500, 100, 86400));   /* clock went back: due again */
        CHECK(!ui_update_due(100, 100, 0));      /* bad interval falls back to day */
        CHECK(ui_update_due(100, 100 + 86400, 0));

        const char *sha_abc = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
        char hex[65] = "";
        char path[] = "/tmp/valeos-sha-test-XXXXXX";
        int fd = mkstemp(path);
        CHECK(fd >= 0);
        if (fd >= 0) {
            (void)!write(fd, "abc", 3);
            close(fd);
            CHECK(ui_sha256_file(path, hex) == 0 && !strcmp(hex, sha_abc));
            unlink(path);
        }
        CHECK(ui_sha256_file("/tmp/valeos-no-such-file", hex) != 0 && hex[0] == 0);
        CHECK(ui_update_parse_sha("BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD  file.bin\n", hex)
              && !strcmp(hex, sha_abc));
        CHECK(ui_update_parse_sha("SHA256 (file.bin) = ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\n", hex)
              && !strcmp(hex, sha_abc));
        CHECK(!ui_update_parse_sha("not a hash", hex) && !ui_update_parse_sha(NULL, hex));
    }
