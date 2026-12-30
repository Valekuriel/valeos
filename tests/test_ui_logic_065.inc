/* 0.1.0-beta.14 update round 2: real GitHub feed fixture and boot-slot state
 * machine (activation checksum, double activation, marker, failed start
 * fallback, manual rollback, corrupt slot). Included from test_ui_logic.c. */
    printf("0.1.0-beta.14 boot slot and real feed tests...\n");
    {
        char *json = NULL;
        FILE *gf = fopen("tests/fixtures/github_releases_2026-12-30.json", "rb");
        CHECK(gf != NULL);
        if (gf) {
            fseek(gf, 0, SEEK_END);
            long gsz = ftell(gf);
            fseek(gf, 0, SEEK_SET);
            if (gsz > 0 && gsz < 400000) {
                json = malloc((size_t)gsz + 1);
                if (json) {
                    size_t rd = fread(json, 1, (size_t)gsz, gf);
                    json[rd] = 0;
                }
            }
            fclose(gf);
        }
        CHECK(json != NULL);
        if (json) {
            UiRelease rel;
            memset(&rel, 0, sizeof(rel));
            /* Real feed from 2026-12-30: v0.1.0-beta.13 (prerelease, newest
             * published), v0.4.3 (newest stable), v0.4.2. On Stable the
             * prerelease is filtered out; v0.4.3 is newer than beta.14. */
            CHECK(ui_update_pick_release(json, "0.1.0-beta.14", UI_UPD_CHANNEL_STABLE, &rel) == 1);
            CHECK(!strcmp(rel.tag, "v0.4.3") && rel.prerelease == 0);
            CHECK(strstr(rel.asset_name, "0.4.3") != NULL && strstr(rel.asset_name, ".iso") != NULL);
            CHECK(rel.has_sha && strstr(rel.sha_name, ".iso.sha256") != NULL);
            memset(&rel, 0, sizeof(rel));
            CHECK(ui_update_pick_release(json, "0.1.0-beta.14", UI_UPD_CHANNEL_BETA, &rel) == 1);
            CHECK(!strcmp(rel.tag, "v0.4.3") && rel.prerelease == 0);
            /* beta.13 is older than beta.14 in semver, so it is never offered
             * as an update to beta.14, on either channel. */
            memset(&rel, 0, sizeof(rel));
            CHECK(ui_update_pick_release(json, "0.4.3", UI_UPD_CHANNEL_STABLE, &rel) == 0);
            CHECK(ui_update_pick_release(json, "0.4.3", UI_UPD_CHANNEL_BETA, &rel) == 0);
            memset(&rel, 0, sizeof(rel));
            CHECK(ui_update_pick_release(json, "0.5.0", UI_UPD_CHANNEL_BETA, &rel) == 0);
            /* Feed prefix with only the prerelease release: Beta allows it,
             * Stable filters it out. */
            const char *first_end = strstr(json, "},\n  {");
            if (!first_end) first_end = strstr(json, "},\\n  {");
            if (!first_end) first_end = strstr(json, "},\r\n  {");
            if (first_end) {
                size_t flen = (size_t)(first_end - json) + 1;
                char *pre = malloc(flen + 4);
                CHECK(pre != NULL);
                if (pre) {
                    memcpy(pre, json, flen);
                    strcpy(pre + flen, "]\n");
                    memset(&rel, 0, sizeof(rel));
                    CHECK(ui_update_pick_release(pre, "0.1.0-beta.12", UI_UPD_CHANNEL_BETA, &rel) == 1);
                    CHECK(!strcmp(rel.tag, "v0.1.0-beta.13") && rel.prerelease == 1);
                    memset(&rel, 0, sizeof(rel));
                    CHECK(ui_update_pick_release(pre, "0.1.0-beta.12", UI_UPD_CHANNEL_STABLE, &rel) == 0);
                    free(pre);
                }
            }
            CHECK(strstr(json, "\"tag_name\": \"v0.1.0-beta.13\"") != NULL ||
                  strstr(json, "\"tag_name\":\"v0.1.0-beta.13\"") != NULL);
            CHECK(strstr(json, "\"tag_name\": \"v0.4.3\"") != NULL ||
                  strstr(json, "\"tag_name\":\"v0.4.3\"") != NULL);
            free(json);
        }
    }
    {
        const char *td = "/tmp/valeos-boot-test";
        char cmd[256];
        snprintf(cmd, sizeof(cmd), "rm -rf %s", td);
        CHECK(system(cmd) == 0);
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", td);
        CHECK(system(cmd) == 0);
        char grub[320], src[360], src2[360], bad[360], root[140] = "root-uuid-test";
        snprintf(grub, sizeof(grub), "%s/grub-valeos.cfg", td);
        snprintf(src, sizeof(src), "%s/valeos-0.2.0-beta.1-rootfs.squashfs", td);
        snprintf(src2, sizeof(src2), "%s/valeos-0.2.0-beta.2-rootfs.squashfs", td);
        snprintf(bad, sizeof(bad), "%s/bad.iso", td);
        FILE *f = fopen(src, "wb");
        CHECK(f != NULL);
        if (f) { fputs("dummy rootfs beta 1", f); fclose(f); }
        f = fopen(src2, "wb");
        CHECK(f != NULL);
        if (f) { fputs("dummy rootfs beta 2", f); fclose(f); }
        f = fopen(bad, "wb");
        CHECK(f != NULL);
        if (f) { fputs("dummy iso", f); fclose(f); }
        char sha[65] = "", sha2[65] = "", badsha[65] = "";
        CHECK(ui_sha256_file(src, sha) == 0 && ui_sha256_file(src2, sha2) == 0);
        memset(badsha, '0', 64); badsha[64] = 0;

        UiBootState st;
        char err[160] = "", sel[64] = "", from[64] = "";
        /* Wrong checksum and non-rootfs asset are rejected without changes. */
        CHECK(ui_boot_activate(td, grub, "v0.2.0-beta.1", src, badsha, "0.1.0-beta.14", root, err, sizeof(err)) == -1);
        CHECK(strstr(err, "Pruefsumme") != NULL);
        CHECK(ui_boot_load(td, &st) != 0 && !st.pending[0]);
        CHECK(ui_boot_activate(td, grub, "v0.2.0-beta.1", bad, sha, "0.1.0-beta.14", root, err, sizeof(err)) == -1);
        CHECK(ui_boot_load(td, &st) != 0 && !st.pending[0]);
        CHECK(ui_boot_activate(td, grub, "../evil", src, sha, "0.1.0-beta.14", root, err, sizeof(err)) == -1);

        /* First activation: verified copy in slot, pending set, old system kept. */
        CHECK(ui_boot_activate(td, grub, "v0.2.0-beta.1", src, sha, "0.1.0-beta.14", root, err, sizeof(err)) == 0);
        CHECK(ui_boot_load(td, &st) == 0);
        CHECK(!strcmp(st.active, "0.1.0-beta.14") && !strcmp(st.previous, "0.1.0-beta.14"));
        CHECK(!strcmp(st.pending, "v0.2.0-beta.1") && st.tries == 0);
        char slotfile[420];
        snprintf(slotfile, sizeof(slotfile), "%s/slots/v0.2.0-beta.1/rootfs.squashfs", td);
        CHECK(access(slotfile, R_OK) == 0);
        char gtxt[8192] = "";
        f = fopen(grub, "r");
        CHECK(f != NULL);
        if (f) { size_t n = fread(gtxt, 1, sizeof(gtxt) - 1, f); gtxt[n] = 0; fclose(f); }
        CHECK(strstr(gtxt, "ValeOS v0.2.0-beta.1 (Update)") != NULL);
        CHECK(strstr(gtxt, "ValeOS 0.1.0-beta.14 (Rueckfall)") != NULL);
        CHECK(strstr(gtxt, "valeos.slot=v0.2.0-beta.1") != NULL);
        CHECK(strstr(gtxt, "valeos.fallback=1") != NULL);
        CHECK(strstr(gtxt, "valeos.root=root-uuid-test") != NULL);

        /* Double activation of the same pending version is idempotent. */
        CHECK(ui_boot_activate(td, grub, "v0.2.0-beta.1", src, sha, "0.1.0-beta.14", root, err, sizeof(err)) == 2);
        CHECK(ui_boot_load(td, &st) == 0 && st.tries == 0 && !strcmp(st.pending, "v0.2.0-beta.1"));

        /* First boot tries the new slot; a failed start (no marker) falls back
         * to the old system on the next boot. */
        CHECK(ui_boot_begin(td, grub, "0.1.0-beta.14", 0, &st, sel, sizeof(sel)) == UI_BOOT_TRYING);
        CHECK(!strcmp(sel, "v0.2.0-beta.1") && st.tries == 1);
        CHECK(ui_boot_begin(td, grub, "0.1.0-beta.14", 0, &st, sel, sizeof(sel)) == UI_BOOT_ROLLED_BACK);
        CHECK(!sel[0] && !strcmp(st.active, "0.1.0-beta.14") && !st.pending[0]);
        CHECK(!strcmp(st.rolled_back, "v0.2.0-beta.1") && st.tries == 0);
        CHECK(access(slotfile, R_OK) == 0);
        CHECK(ui_boot_begin(td, grub, "0.1.0-beta.14", 0, &st, sel, sizeof(sel)) == UI_BOOT_ACTIVE);
        CHECK(!sel[0]);

        /* Successful start: marker written, next boot commits the new slot. */
        CHECK(ui_boot_activate(td, grub, "v0.2.0-beta.1", src, sha, "0.1.0-beta.14", root, err, sizeof(err)) == 0);
        CHECK(ui_boot_begin(td, grub, "0.1.0-beta.14", 0, &st, sel, sizeof(sel)) == UI_BOOT_TRYING);
        CHECK(ui_boot_mark_ok(td, "v0.2.0-beta.2") == 0);
        CHECK(ui_boot_mark_ok(td, "v0.2.0-beta.1") == 1);
        char marker[420];
        snprintf(marker, sizeof(marker), "%s/boot.ok", td);
        CHECK(access(marker, R_OK) == 0);
        CHECK(ui_boot_begin(td, grub, "v0.2.0-beta.1", 0, &st, sel, sizeof(sel)) == UI_BOOT_COMMITTED);
        CHECK(!strcmp(sel, "v0.2.0-beta.1") && !strcmp(st.active, "v0.2.0-beta.1"));
        CHECK(!strcmp(st.previous, "0.1.0-beta.14") && !st.pending[0]);
        CHECK(access(marker, R_OK) != 0);
        CHECK(ui_boot_begin(td, grub, "v0.2.0-beta.1", 0, &st, sel, sizeof(sel)) == UI_BOOT_ACTIVE);
        CHECK(!strcmp(sel, "v0.2.0-beta.1"));
        /* Activating the already active version changes nothing. */
        CHECK(ui_boot_activate(td, grub, "v0.2.0-beta.1", src, sha, "0.1.0-beta.14", root, err, sizeof(err)) == 1);
        CHECK(ui_boot_load(td, &st) == 0 && !strcmp(st.previous, "0.1.0-beta.14") && !st.pending[0]);

        /* Manual fallback switches active and previous and rewrites GRUB. */
        CHECK(ui_boot_rollback(td, grub, "v0.2.0-beta.1", &st, from, sizeof(from)) == 2);
        CHECK(!strcmp(from, "v0.2.0-beta.1") && !strcmp(st.active, "0.1.0-beta.14"));
        CHECK(!strcmp(st.previous, "v0.2.0-beta.1"));
        gtxt[0] = 0;
        f = fopen(grub, "r");
        if (f) { size_t n = fread(gtxt, 1, sizeof(gtxt) - 1, f); gtxt[n] = 0; fclose(f); }
        CHECK(strstr(gtxt, "ValeOS 0.1.0-beta.14 (Aktiv)") != NULL);
        CHECK(strstr(gtxt, "ValeOS v0.2.0-beta.1 (Rueckfall)") != NULL);
        CHECK(ui_boot_rollback(td, grub, "0.1.0-beta.14", &st, from, sizeof(from)) == 2);
        CHECK(!strcmp(st.active, "v0.2.0-beta.1") && !strcmp(st.previous, "0.1.0-beta.14"));

        /* Manual fallback cancels a pending slot. */
        CHECK(ui_boot_activate(td, grub, "v0.2.0-beta.2", src2, sha2, "v0.2.0-beta.1", root, err, sizeof(err)) == 0);
        CHECK(ui_boot_load(td, &st) == 0 && !strcmp(st.pending, "v0.2.0-beta.2"));
        CHECK(ui_boot_rollback(td, grub, "v0.2.0-beta.1", &st, from, sizeof(from)) == 1);
        CHECK(!strcmp(from, "v0.2.0-beta.2") && !st.pending[0] && !strcmp(st.active, "v0.2.0-beta.1"));
        /* GRUB fallback request cancels a pending slot too. */
        CHECK(ui_boot_activate(td, grub, "v0.2.0-beta.2", src2, sha2, "v0.2.0-beta.1", root, err, sizeof(err)) == 0);
        CHECK(ui_boot_begin(td, grub, "v0.2.0-beta.1", 1, &st, sel, sizeof(sel)) == UI_BOOT_ROLLED_BACK);
        CHECK(!sel[0] && !st.pending[0] && !strcmp(st.rolled_back, "v0.2.0-beta.2"));
        /* Corrupt/missing slot file falls back before trying. */
        CHECK(ui_boot_activate(td, grub, "v0.2.0-beta.2", src2, sha2, "v0.2.0-beta.1", root, err, sizeof(err)) == 0);
        char slot2[420];
        snprintf(slot2, sizeof(slot2), "%s/slots/v0.2.0-beta.2/rootfs.squashfs", td);
        CHECK(unlink(slot2) == 0);
        CHECK(ui_boot_begin(td, grub, "v0.2.0-beta.1", 0, &st, sel, sizeof(sel)) == UI_BOOT_ROLLED_BACK);
        CHECK(!st.pending[0] && !strcmp(st.active, "v0.2.0-beta.1"));

        snprintf(cmd, sizeof(cmd), "rm -rf %s", td);
        CHECK(system(cmd) == 0);
    }
