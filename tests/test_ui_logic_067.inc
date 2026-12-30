/* 0.1.0-beta.14 round 10: system package boot slot integration. Install
 * creates pending slot (kernel + initramfs), GRUB Update/Rueckfall entries;
 * missing marker rolls back slot and restores backed-up files; marker +
 * successful start commits slot and marks the package active. */
    printf("0.1.0-beta.14 package boot slot tests...\n");
    {
        char tmpl[] = "/tmp/vpkgbootXXXXXX";
        char *td = mkdtemp(tmpl);
        CHECK(td != NULL);
        if (td) {
            char cmd[12000];
            char bootdir[300], grub[360], root[300], updates[300], src[300], pkg[300];
            snprintf(bootdir, sizeof(bootdir), "%s/boot", td);
            snprintf(grub, sizeof(grub), "%s/grub-valeos.cfg", td);
            snprintf(root, sizeof(root), "%s/root", td);
            snprintf(updates, sizeof(updates), "%s/updates", td);
            snprintf(src, sizeof(src), "%s/src", td);
            snprintf(pkg, sizeof(pkg), "%s/sys.vpkg", td);
            setenv("VALEOS_BOOT_DIR", bootdir, 1);
            setenv("VALEOS_BOOT_GRUB", grub, 1);
            setenv("VALEOS_BOOT_ROOT", "root-uuid", 1);
            setenv("VALEOS_PKG_STATE", "", 1);
            snprintf(cmd, sizeof(cmd),
                     "mkdir -p %s/root/boot %s/root/usr/bin %s/updates %s/files/boot %s/files/usr/bin && "
                     "printf 'oldkernel\\n' > %s/boot/vmlinuz-lts && "
                     "printf 'oldinitrd\\n' > %s/boot/initramfs.img && "
                     "printf 'oldtool\\n' > %s/usr/bin/tool && "
                     "printf 'newkernel\\n' > %s/files/boot/vmlinuz-lts && "
                     "printf 'newinitrd\\n' > %s/files/boot/initramfs.img && "
                     "printf 'newtool\\n' > %s/files/usr/bin/tool && "
                     "printf 'format=1\\ntype=system\\nversion=0.2.0-beta.1\\nsize=29\\nrequires=0.1.0-beta.14\\nrestart=1\\nmigration=1\\nfiles=3\\n' > %s/manifest && "
                     "tar --zstd -cf %s -C %s manifest files",
                     td, td, updates, src, src, root, root, root, src, src, src, src, pkg, src);
            CHECK(system(cmd) == 0);
            char sha[65] = "";
            CHECK(ui_sha256_file(pkg, sha) == 0);
            UiPkgManifest m;
            char err[200] = "";
            /* Missing initramfs is refused before any boot state changes. */
            char konly[360];
            snprintf(konly, sizeof(konly), "%s/root/boot/vmlinuz-lts", td);
            CHECK(ui_boot_activate_pkg(bootdir, grub, "v0.2.0-beta.1", konly,
                                       "/nonexistent/initramfs.img", "0.1.0-beta.14",
                                       "root-uuid", err, sizeof(err)) == -1);
            CHECK(access(bootdir, F_OK) != 0);

            /* Install system package: creates pending slot + GRUB entries. */
            err[0] = 0;
            CHECK(ui_pkg_install(pkg, sha, "v0.2.0-beta.1", "0.1.0-beta.14", updates, root,
                                 &m, err, sizeof(err)) == 0);
            UiBootState st;
            CHECK(ui_boot_load(bootdir, &st) == 0);
            CHECK(!strcmp(st.active, "0.1.0-beta.14") && !strcmp(st.pending, "v0.2.0-beta.1") &&
                  st.tries == 0);
            char slotk[440], sloti[440], marker[360];
            snprintf(slotk, sizeof(slotk), "%s/slots/v0.2.0-beta.1/vmlinuz-lts", bootdir);
            snprintf(sloti, sizeof(sloti), "%s/slots/v0.2.0-beta.1/initramfs.img", bootdir);
            snprintf(marker, sizeof(marker), "%s/boot.ok", bootdir);
            CHECK(access(slotk, R_OK) == 0 && access(sloti, R_OK) == 0);
            CHECK(access(marker, F_OK) != 0);
            char gtxt[8192] = "";
            FILE *gf = fopen(grub, "r");
            if (gf) { size_t n = fread(gtxt, 1, sizeof(gtxt) - 1, gf); gtxt[n] = 0; fclose(gf); }
            CHECK(strstr(gtxt, "ValeOS v0.2.0-beta.1 (Update)") != NULL);
            CHECK(strstr(gtxt, "ValeOS 0.1.0-beta.14 (Rueckfall)") != NULL);
            CHECK(strstr(gtxt, "/boot/valeos/slots/v0.2.0-beta.1/vmlinuz-lts") != NULL);
            CHECK(strstr(gtxt, "/boot/valeos/slots/v0.2.0-beta.1/initramfs.img") != NULL);
            CHECK(strstr(gtxt, "valeos.fallback=1") != NULL && strstr(gtxt, "valeos.root=root-uuid") != NULL);

            /* First boot tries the pending package slot; no marker -> next
             * boot rolls back the slot and restores the backed-up files. */
            char sel[UI_BOOT_MAX_TAG] = "";
            CHECK(ui_pkg_boot_begin(bootdir, grub, updates, root, "0.1.0-beta.14", 0,
                                    &st, sel, sizeof(sel)) == UI_BOOT_TRYING);
            CHECK(!strcmp(sel, "v0.2.0-beta.1") && st.tries == 1);
            CHECK(ui_pkg_boot_begin(bootdir, grub, updates, root, "0.1.0-beta.14", 0,
                                    &st, sel, sizeof(sel)) == UI_BOOT_ROLLED_BACK);
            CHECK(!sel[0] && !st.pending[0] && !strcmp(st.active, "0.1.0-beta.14") &&
                  !strcmp(st.rolled_back, "v0.2.0-beta.1"));
            UiPkgInstalled ins[UI_PKG_MAX];
            int n = ui_pkg_state_load(updates, ins, UI_PKG_MAX);
            CHECK(n == 1 && !strcmp(ins[0].type, "system") && !strcmp(ins[0].status, "rolled_back"));
            char kbuf[64] = "";
            FILE *f = fopen(konly, "rb");
            if (f) { size_t r = fread(kbuf, 1, sizeof(kbuf) - 1, f); kbuf[r] = 0; fclose(f); }
            CHECK(strstr(kbuf, "oldkernel") != NULL);
            char path[420];
            snprintf(path, sizeof(path), "%s/root/usr/bin/tool", td);
            kbuf[0] = 0;
            f = fopen(path, "rb");
            if (f) { size_t r = fread(kbuf, 1, sizeof(kbuf) - 1, f); kbuf[r] = 0; fclose(f); }
            CHECK(strstr(kbuf, "oldtool") != NULL);
            gtxt[0] = 0;
            gf = fopen(grub, "r");
            if (gf) { size_t r = fread(gtxt, 1, sizeof(gtxt) - 1, gf); gtxt[r] = 0; fclose(gf); }
            CHECK(strstr(gtxt, "ValeOS 0.1.0-beta.14 (Aktiv)") != NULL &&
                  strstr(gtxt, "valeos.fallback=1") != NULL);

            /* Reinstall; successful start writes the marker, marks the
             * package active and commits the slot on the next boot. */
            err[0] = 0;
            CHECK(ui_pkg_install(pkg, sha, "v0.2.0-beta.1", "0.1.0-beta.14", updates, root,
                                 &m, err, sizeof(err)) == 0);
            CHECK(ui_pkg_boot_begin(bootdir, grub, updates, root, "0.1.0-beta.14", 0,
                                    &st, sel, sizeof(sel)) == UI_BOOT_TRYING);
            CHECK(ui_boot_mark_ok(bootdir, "0.2.0-beta.1") == 1);
            CHECK(access(marker, R_OK) == 0);
            n = ui_pkg_state_load(updates, ins, UI_PKG_MAX);
            CHECK(n == 1 && !strcmp(ins[0].status, "pending"));
            CHECK(ui_pkg_boot_begin(bootdir, grub, updates, root, "v0.2.0-beta.1", 0,
                                    &st, sel, sizeof(sel)) == UI_BOOT_COMMITTED);
            n = ui_pkg_state_load(updates, ins, UI_PKG_MAX);
            CHECK(n == 1 && !strcmp(ins[0].status, "active"));
            CHECK(!strcmp(sel, "v0.2.0-beta.1") && !strcmp(st.active, "v0.2.0-beta.1") &&
                  !strcmp(st.previous, "0.1.0-beta.14") && !st.pending[0]);
            CHECK(access(marker, F_OK) != 0);
            kbuf[0] = 0;
            f = fopen(konly, "rb");
            if (f) { size_t r = fread(kbuf, 1, sizeof(kbuf) - 1, f); kbuf[r] = 0; fclose(f); }
            CHECK(strstr(kbuf, "newkernel") != NULL);
            snprintf(cmd, sizeof(cmd), "rm -rf %s", td);
            CHECK(system(cmd) == 0);
        }
    }
