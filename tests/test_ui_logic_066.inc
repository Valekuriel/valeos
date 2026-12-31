/* 0.1.0-beta.14 round 9: update packages (.vpkg tar.zst). Manifest parse,
 * type/restart rules, verified install with backup, wrong checksum, path
 * rejection, requires check, pending -> active and rollback on failed start.
 * Included from test_ui_logic.c. */
    printf("0.1.0-beta.14 update package tests...\n");
    {
        CHECK(ui_pkg_type_known("security") && ui_pkg_type_known("performance") &&
              ui_pkg_type_known("qol") && ui_pkg_type_known("driver") &&
              ui_pkg_type_known("system"));
        CHECK(!ui_pkg_type_known("iso") && !ui_pkg_type_known("") && !ui_pkg_type_known(NULL));
        CHECK(ui_pkg_type_restart("system") == 1);
        CHECK(ui_pkg_type_restart("security") == 0);
        CHECK(ui_pkg_type_restart("performance") == 0);
        CHECK(ui_pkg_type_restart("qol") == 0);
        CHECK(ui_pkg_type_restart("driver") == 0);
        char pt[16] = "";
        CHECK(ui_pkg_type_from_asset("valeos-0.2.0-beta.1-qol.vpkg", pt, sizeof(pt)) == 1 &&
              !strcmp(pt, "qol"));
        CHECK(ui_pkg_type_from_asset("valeos-0.2.0-beta.1-security.vpkg", pt, sizeof(pt)) == 1 &&
              !strcmp(pt, "security"));
        CHECK(ui_pkg_type_from_asset("valeos-0.2.0-beta.1-system.vpkg.sha256", pt, sizeof(pt)) == 0);
        CHECK(ui_pkg_type_from_asset("valeos-0.2.0-beta.1-amd64.iso", pt, sizeof(pt)) == 0);

        UiPkgManifest m;
        memset(&m, 0, sizeof(m));
        CHECK(ui_pkg_parse_manifest(
            "format=1\ntype=qol\nversion=0.2.0-beta.1\nsize=42\nrequires=0.1.0-beta.14\n"
            "replaces=qol-0.1.0-beta.14\nrestart=0\nmigration=1\nfiles=1\n", &m) == 1);
        CHECK(m.valid && m.format == 1 && !strcmp(m.type, "qol") &&
              !strcmp(m.version, "0.2.0-beta.1") && m.size == 42 && m.restart == 0 &&
              m.migration == 1 && m.files == 1 &&
              !strcmp(m.requires, "0.1.0-beta.14") && !strcmp(m.replaces, "qol-0.1.0-beta.14"));
        /* key_id is optional in the parser, but when present it must be a
         * 64-hex SHA-256 fingerprint and is normalized to lowercase. */
        CHECK(ui_pkg_parse_manifest(
            "format=1\ntype=qol\nversion=0.2.0-beta.1\nkey_id=02EBEA783A03903A5211A7A00041CBC6FF768D7621D5527C7151ED2C583BD7C0\n"
            "size=42\nrestart=0\nmigration=1\nfiles=1\n", &m) == 1);
        CHECK(!strcmp(m.key_id, "02ebea783a03903a5211a7a00041cbc6ff768d7621d5527c7151ed2c583bd7c0"));
        CHECK(ui_pkg_parse_manifest(
            "format=1\ntype=qol\nversion=0.2.0-beta.1\nkey_id=abc\nsize=42\nrestart=0\nmigration=1\nfiles=1\n", &m) == 0);
        CHECK(ui_pkg_parse_manifest(
            "format=1\ntype=qol\nversion=0.2.0-beta.1\nkey_id=zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\n"
            "size=42\nrestart=0\nmigration=1\nfiles=1\n", &m) == 0);
        /* system must request a restart, others must not. */
        CHECK(ui_pkg_parse_manifest(
            "format=1\ntype=system\nversion=0.2.0-beta.1\nsize=1\nrestart=0\nmigration=1\nfiles=1\n", &m) == 0);
        CHECK(ui_pkg_parse_manifest(
            "format=1\ntype=qol\nversion=0.2.0-beta.1\nsize=1\nrestart=1\nmigration=1\nfiles=1\n", &m) == 0);
        CHECK(ui_pkg_parse_manifest(
            "format=2\ntype=qol\nversion=0.2.0-beta.1\nrestart=0\nmigration=1\nfiles=1\n", &m) == 0);
        CHECK(ui_pkg_parse_manifest(
            "format=1\ntype=bogus\nversion=0.2.0-beta.1\nrestart=0\nmigration=1\nfiles=1\n", &m) == 0);
        CHECK(ui_pkg_parse_manifest(
            "format=1\ntype=qol\nversion=0.2.0-beta.1\nrestart=0\nmigration=99\nfiles=1\n", &m) == 0);
        CHECK(ui_pkg_parse_manifest(
            "format=1\ntype=qol\nversion=0.2.0-beta.1\nrestart=0\nmigration=1\nfiles=0\n", &m) == 0);
        CHECK(ui_pkg_parse_manifest("", &m) == 0);
        CHECK(ui_pkg_parse_manifest(NULL, &m) == 0);

        char tmpl[] = "/tmp/vpkgtestXXXXXX";
        char *td = mkdtemp(tmpl);
        CHECK(td != NULL);
        if (td) {
            char cmd[4096];
            char qol[256], qolsrc[256], root[256], updates[256], bootslot[300];
            snprintf(qol, sizeof(qol), "%s/qol.vpkg", td);
            snprintf(qolsrc, sizeof(qolsrc), "%s/qsrc", td);
            snprintf(root, sizeof(root), "%s/root", td);
            snprintf(updates, sizeof(updates), "%s/updates", td);
            snprintf(bootslot, sizeof(bootslot), "%s/bootslot", td);
            setenv("VALEOS_BOOT_DIR", bootslot, 1);
            setenv("VALEOS_BOOT_GRUB", "", 1);
            snprintf(cmd, sizeof(cmd),
                     "mkdir -p %s/files/usr/share/valeos %s/usr/share/valeos %s/boot %s/updates && "
                     "printf 'new tips\\n' > %s/files/usr/share/valeos/tips.txt && "
                     "printf 'old tips\\n' > %s/usr/share/valeos/tips.txt && "
                     "printf 'oldkernel\\n' > %s/boot/vmlinuz-lts && "
                     "printf 'format=1\\ntype=qol\\nversion=0.2.0-beta.1\\nsize=9\\nrequires=0.1.0-beta.14\\nreplaces=qol-0.1.0\\nrestart=0\\nmigration=1\\nfiles=1\\n' > %s/manifest && "
                     "tar --zstd -cf %s -C %s manifest files",
                     qolsrc, root, root, updates, qolsrc, root, root, qolsrc, qol, qolsrc);
            CHECK(system(cmd) == 0);
            UiPkgManifest rmf;
            char err[200] = "";
            CHECK(ui_pkg_read_manifest(qol, &rmf, err, sizeof(err)) == 0);
            CHECK(!strcmp(rmf.type, "qol") && !strcmp(rmf.version, "0.2.0-beta.1") && rmf.files == 1);
            /* Wrong checksum: rejected before extraction, nothing changes. */
            memset(&m, 0, sizeof(m));
            err[0] = 0;
            CHECK(ui_pkg_install(qol, "0000000000000000000000000000000000000000000000000000000000000000",
                                 "v0.2.0-beta.1", "0.1.0-beta.14", updates, root, &m, err, sizeof(err)) == -1);
            CHECK(strstr(err, "Pruefsumme") != NULL);
            CHECK(ui_pkg_state_load(updates, NULL, 0) == 0);
            char path[512], content[64] = "";
            snprintf(path, sizeof(path), "%s/usr/share/valeos/tips.txt", root);
            FILE *tf = fopen(path, "rb");
            CHECK(tf != NULL);
            if (tf) { size_t r = fread(content, 1, sizeof(content) - 1, tf); content[r] = 0; fclose(tf); }
            CHECK(!strcmp(content, "old tips\n"));

            /* Correct SHA-256: install live (active), old file backed up. */
            char sha[65] = "";
            CHECK(ui_sha256_file(qol, sha) == 0);
            memset(&m, 0, sizeof(m));
            err[0] = 0;
            CHECK(ui_pkg_install(qol, sha, "v0.2.0-beta.1", "0.1.0-beta.14", updates, root, &m, err, sizeof(err)) == 0);
            CHECK(m.restart == 0 && !strcmp(m.type, "qol"));
            content[0] = 0;
            tf = fopen(path, "rb");
            if (tf) { size_t r = fread(content, 1, sizeof(content) - 1, tf); content[r] = 0; fclose(tf); }
            CHECK(!strcmp(content, "new tips\n"));
            char bakpath[512];
            snprintf(bakpath, sizeof(bakpath), "%s/rollback/qol-0.2.0-beta.1/usr/share/valeos/tips.txt", updates);
            content[0] = 0;
            tf = fopen(bakpath, "rb");
            if (tf) { size_t r = fread(content, 1, sizeof(content) - 1, tf); content[r] = 0; fclose(tf); }
            CHECK(!strcmp(content, "old tips\n"));
            UiPkgInstalled ins[UI_PKG_MAX];
            int n = ui_pkg_state_load(updates, ins, UI_PKG_MAX);
            CHECK(n == 1 && !strcmp(ins[0].type, "qol") && !strcmp(ins[0].status, "active") &&
                  ins[0].restart == 0);
            CHECK(ui_pkg_mark_started(updates) == 0);

            /* Version mismatch and requires newer than running are rejected. */
            err[0] = 0;
            CHECK(ui_pkg_install(qol, sha, "v0.3.0", "0.1.0-beta.14", updates, root, &m, err, sizeof(err)) == -1);
            char reqsrc[256], req[256];
            snprintf(reqsrc, sizeof(reqsrc), "%s/reqsrc", td);
            snprintf(req, sizeof(req), "%s/req.vpkg", td);
            snprintf(cmd, sizeof(cmd),
                     "mkdir -p %s/files/usr/share/valeos && printf 'x\\n' > %s/files/usr/share/valeos/tips.txt && "
                     "printf 'format=1\\ntype=qol\\nversion=0.2.0-beta.1\\nsize=2\\nrequires=9.9.9\\nrestart=0\\nmigration=1\\nfiles=1\\n' > %s/manifest && "
                     "tar --zstd -cf %s -C %s manifest files",
                     reqsrc, reqsrc, reqsrc, req, reqsrc);
            CHECK(system(cmd) == 0);
            char rsha[65] = "";
            CHECK(ui_sha256_file(req, rsha) == 0);
            err[0] = 0;
            CHECK(ui_pkg_install(req, rsha, "v0.2.0-beta.1", "0.1.0-beta.14", updates, root, &m, err, sizeof(err)) == -1);
            CHECK(strstr(err, "braucht") != NULL);

            /* User data paths (home/etc/valeos/var/lib/valeos) are refused. */
            char bpsrc[256], bp[256];
            snprintf(bpsrc, sizeof(bpsrc), "%s/bpsrc", td);
            snprintf(bp, sizeof(bp), "%s/bp.vpkg", td);
            snprintf(cmd, sizeof(cmd),
                     "mkdir -p %s/files/home/user %s/files/etc/valeos && "
                     "printf 'x\\n' > %s/files/home/user/keep.txt && "
                     "printf 'x\\n' > %s/files/etc/valeos/keep.conf && "
                     "printf 'format=1\\ntype=qol\\nversion=0.2.0-beta.1\\nsize=2\\nrestart=0\\nmigration=1\\nfiles=2\\n' > %s/manifest && "
                     "tar --zstd -cf %s -C %s manifest files",
                     bpsrc, bpsrc, bpsrc, bpsrc, bpsrc, bp, bpsrc);
            CHECK(system(cmd) == 0);
            char bsha[65] = "";
            CHECK(ui_sha256_file(bp, bsha) == 0);
            err[0] = 0;
            CHECK(ui_pkg_install(bp, bsha, "v0.2.0-beta.1", "0.1.0-beta.14", updates, root, &m, err, sizeof(err)) == -1);
            snprintf(path, sizeof(path), "%s/home/user/keep.txt", root);
            CHECK(access(path, F_OK) != 0);

            /* System package: pending + "restart needed", boot files backed up.
             * Failed start restores old kernel and removes new files. */
            char syssrc[256], sysp[256];
            snprintf(syssrc, sizeof(syssrc), "%s/syssrc", td);
            snprintf(sysp, sizeof(sysp), "%s/sys.vpkg", td);
            snprintf(cmd, sizeof(cmd),
                     "mkdir -p %s/files/boot %s/files/usr/bin && "
                     "printf 'newkernel\\n' > %s/files/boot/vmlinuz-lts && "
                     "printf 'newinitrd\\n' > %s/files/boot/initramfs.img && "
                     "printf 'newtool\\n' > %s/files/usr/bin/newtool && "
                     "printf 'format=1\\ntype=system\\nversion=0.2.0-beta.1\\nsize=29\\nrequires=0.1.0-beta.14\\nrestart=1\\nmigration=1\\nfiles=3\\n' > %s/manifest && "
                     "tar --zstd -cf %s -C %s manifest files",
                     syssrc, syssrc, syssrc, syssrc, syssrc, syssrc, sysp, syssrc);
            CHECK(system(cmd) == 0);
            char syssha[65] = "";
            CHECK(ui_sha256_file(sysp, syssha) == 0);
            err[0] = 0;
            CHECK(ui_pkg_install(sysp, syssha, "v0.2.0-beta.1", "0.1.0-beta.14", updates, root, &m, err, sizeof(err)) == 0);
            CHECK(m.restart == 1);
            n = ui_pkg_state_load(updates, ins, UI_PKG_MAX);
            int sysi = -1;
            for (int i = 0; i < n; i++) if (!strcmp(ins[i].type, "system")) sysi = i;
            CHECK(sysi >= 0 && !strcmp(ins[sysi].status, "pending") && ins[sysi].restart == 1);
            char rolled[16] = "";
            CHECK(ui_pkg_failed_start(updates, root, rolled, sizeof(rolled)) == 1);
            CHECK(!strcmp(rolled, "system"));
            n = ui_pkg_state_load(updates, ins, UI_PKG_MAX);
            sysi = -1;
            for (int i = 0; i < n; i++) if (!strcmp(ins[i].type, "system")) sysi = i;
            CHECK(sysi >= 0 && !strcmp(ins[sysi].status, "rolled_back"));
            snprintf(path, sizeof(path), "%s/boot/vmlinuz-lts", root);
            content[0] = 0;
            tf = fopen(path, "rb");
            if (tf) { size_t r = fread(content, 1, sizeof(content) - 1, tf); content[r] = 0; fclose(tf); }
            CHECK(!strcmp(content, "oldkernel\n"));
            snprintf(path, sizeof(path), "%s/usr/bin/newtool", root);
            CHECK(access(path, F_OK) != 0);
            /* qol package was active and must stay untouched by the rollback. */
            n = ui_pkg_state_load(updates, ins, UI_PKG_MAX);
            int qoli = -1;
            for (int i = 0; i < n; i++) if (!strcmp(ins[i].type, "qol")) qoli = i;
            CHECK(qoli >= 0 && !strcmp(ins[qoli].status, "active"));
            snprintf(path, sizeof(path), "%s/usr/share/valeos/tips.txt", root);
            content[0] = 0;
            tf = fopen(path, "rb");
            if (tf) { size_t r = fread(content, 1, sizeof(content) - 1, tf); content[r] = 0; fclose(tf); }
            CHECK(!strcmp(content, "new tips\n"));

            /* Install system again, then a successful start marks it active. */
            err[0] = 0;
            CHECK(ui_pkg_install(sysp, syssha, "v0.2.0-beta.1", "0.1.0-beta.14", updates, root, &m, err, sizeof(err)) == 0);
            CHECK(ui_pkg_mark_started(updates) == 1);
            n = ui_pkg_state_load(updates, ins, UI_PKG_MAX);
            sysi = -1;
            for (int i = 0; i < n; i++) if (!strcmp(ins[i].type, "system")) sysi = i;
            CHECK(sysi >= 0 && !strcmp(ins[sysi].status, "active"));
            CHECK(ui_pkg_mark_started(updates) == 0);
            snprintf(cmd, sizeof(cmd), "rm -rf %s", td);
            CHECK(system(cmd) == 0);
        }
    }
