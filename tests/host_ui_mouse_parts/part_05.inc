        check(file_equals_text(path, "old-valeos-shell"), "system package writes system binaries");
        check(file_equals_text("/tmp/pf/pkg/update/data/rollback/system-0.2.0-beta.1/boot/vmlinuz-lts",
                               "harness-old-kernel"),
              "previous kernel is kept as fallback");
        /* Pending boot slot, slot kernel/initramfs and GRUB Update/Rueckfall. */
        check(boot_file_has("/tmp/pf/pkg/update/boot/boot.conf", "pending=v0.2.0-beta.1") &&
              boot_file_has("/tmp/pf/pkg/update/boot/boot.conf", "active=" VALEOS_VERSION) &&
              !file_exists("/tmp/pf/pkg/update/boot/boot.ok"),
              "install creates a pending boot slot without a start marker");
        check(file_equals_text("/tmp/pf/pkg/update/boot/slots/v0.2.0-beta.1/vmlinuz-lts", "old-kernel") &&
              file_equals_text("/tmp/pf/pkg/update/boot/slots/v0.2.0-beta.1/initramfs.img", "old-initramfs"),
              "slot holds kernel and initramfs from the system package");
        check(boot_file_has(grub, "ValeOS v0.2.0-beta.1 (Update)") &&
              boot_file_has(grub, "ValeOS " VALEOS_VERSION " (Rueckfall)") &&
              boot_file_has(grub, "/boot/valeos/slots/v0.2.0-beta.1/vmlinuz-lts") &&
              boot_file_has(grub, "/boot/valeos/slots/v0.2.0-beta.1/initramfs.img") &&
              boot_file_has(grub, "valeos.slot=v0.2.0-beta.1") &&
              boot_file_has(grub, "valeos.fallback=1"),
              "GRUB fragment has Update slot entry and Rueckfall entry");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(find_label_contains(uc, "system 0.2.0-beta.1: Neustart noetig") != NULL,
              "window shows that system needs a restart");
        check(find_btn(uc, "Jetzt neu starten") != NULL, "restart button is offered after system update");
        /* Package flow: the restart button must open the confirmation and
         * request the reboot (no legacy staged tag involved). */
        ui_click_contains(uc, "Jetzt neu starten");
        pump(); wait_ms(40); pump();
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(upd_restart_confirm == 1 &&
              find_label_contains(uc, "Jetzt neu starten?") != NULL &&
              find_btn(uc, "Neu starten") != NULL && find_btn(uc, "Abbrechen") != NULL,
              "restart after package install asks for confirmation");
        ui_click_contains(uc, "Neu starten");
        pump(); wait_ms(40); pump();
        check(upd_reboot_requested == 1 && upd_restart_confirm == 0,
              "confirmed restart after package install requests reboot");
        dump_ppm("out/probe_p5_pending.ppm");
    } else if (probe_step == 6) {
        /* Boot test folder: first start tries the slot, no marker follows. */
        UiBootState bst;
        char sel[UI_BOOT_MAX_TAG] = "";
        int rc = ui_pkg_boot_begin(bootdir, grub, updates, root, VALEOS_VERSION, 0,
                                   &bst, sel, sizeof(sel));
        check(rc == UI_BOOT_TRYING && !strcmp(sel, "v0.2.0-beta.1") && bst.tries == 1,
              "first boot without marker tries the pending system slot");
        /* Second boot: still no start marker -> automatic rollback. */
        sel[0] = 0;
        rc = ui_pkg_boot_begin(bootdir, grub, updates, root, VALEOS_VERSION, 0,
                               &bst, sel, sizeof(sel));
        upd_ui_refresh();
        pump();
        lv_obj_update_layout(wins[WIN_UPDATE].content);
        check(rc == UI_BOOT_ROLLED_BACK && !sel[0] && !bst.pending[0] &&
              !strcmp(bst.active, VALEOS_VERSION) &&
              !strcmp(bst.rolled_back, "v0.2.0-beta.1"),
              "missing start marker discards the pending slot and keeps the old version active");
        check(file_has(pkgstate, "system 0.2.0-beta.1 rolled_back 1 "),
              "state marks system as rolled back after failed start");
        snprintf(path, sizeof(path), "%s/boot/vmlinuz-lts", root);
        check(file_equals_text(path, "harness-old-kernel"), "old kernel restored after failed start");
        snprintf(path, sizeof(path), "%s/usr/bin/valeos-shell", root);
        check(file_equals_text(path, "harness-old-valeos-shell"), "old system binary restored after failed start");
        snprintf(path, sizeof(path), "%s/usr/lib/valeos/helper.sh", root);
        check(file_equals_text(path, "harness-old-helper"), "old helper script restored after failed start");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/performance/profile.conf", root);
        check(file_equals_text(path, "old profile"), "old performance profile restored after failed start");
        snprintf(path, sizeof(path), "%s/usr/lib/valeos/drivers/userspace.conf", root);
        check(!file_exists(path), "files added by system package are removed on rollback");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/qol/tips.txt", root);
        check(file_has(path, "ValeOS quality-of-life tips"), "active qol package stays untouched by rollback");
        check(file_has(pkgstate, "qol 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "security 0.2.0-beta.1 active 0 "),
              "active packages keep status active");
        uc = wins[WIN_UPDATE].content;
        check(find_label_contains(uc, "system 0.2.0-beta.1: Rueckfall") != NULL,
              "window shows rolled-back status");
        check(boot_file_has(grub, "ValeOS " VALEOS_VERSION " (Aktiv)"),
              "GRUB fragment switches back to the old active version");
        dump_ppm("out/probe_p6_rollback.ppm");
    } else if (probe_step == 7) {
        /* Combined install: security + qol + system; only system must need a restart. */
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[ ] security");
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[ ] qol");
        check(upd_pkg_sel[0] == 1 && upd_pkg_sel[2] == 1 && upd_pkg_sel[4] == 1 &&
              upd_pkg_sel[1] == 0 && upd_pkg_sel[3] == 0,
              "combined selection has security, qol and system");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Pakete installieren");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(upd_confirm == 1 && find_label_contains(uc, "3 Pakete") != NULL &&
              find_label_contains(uc, "Neustart noetig") != NULL &&
              find_label_contains(uc, "automatisch zurueck") != NULL,
              "combined confirmation shows one restart hint and fallback message");
        ui_click_contains(uc, "Installieren");
        upd_wait_idle(18000);
        usleep(100000);
        pump();
        check(upd_job == 0 && upd_status == 1 && upd_error[0] == 0,
              "combined security, qol and system install finishes");
        check(file_has(pkgstate, "security 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "qol 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "system 0.2.0-beta.1 pending 1 "),
              "combined install leaves only system pending");
        check(count_state_token(pkgstate, " pending ") == 1,
              "exactly one package reports restart needed");
        check(boot_file_has("/tmp/pf/pkg/update/boot/boot.conf", "pending=v0.2.0-beta.1") &&
              file_equals_text("/tmp/pf/pkg/update/boot/slots/v0.2.0-beta.1/vmlinuz-lts", "old-kernel") &&
              !file_exists("/tmp/pf/pkg/update/boot/boot.ok"),
              "combined install creates pending slot and no start marker");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(find_label_contains(uc, "security 0.2.0-beta.1: aktiv") != NULL &&
              find_label_contains(uc, "qol 0.2.0-beta.1: aktiv") != NULL &&
              find_label_contains(uc, "system 0.2.0-beta.1: Neustart noetig") != NULL,
              "window shows active live packages and restart hint only for system");
        dump_ppm("out/probe_p7_combined.ppm");
    } else if (probe_step == 8) {
        /* Boot test folder: real start sequence with marker and commit. */
        UiBootState bst;
        char sel[UI_BOOT_MAX_TAG] = "";
        int rc = ui_pkg_boot_begin(bootdir, grub, updates, root, VALEOS_VERSION, 0,
                                   &bst, sel, sizeof(sel));
        check(rc == UI_BOOT_TRYING && !strcmp(sel, "v0.2.0-beta.1") && bst.tries == 1,
              "start tries the pending system slot");
        /* Simulate the new shell after successful start: only the marker is
         * written; the package stays pending until the next boot commits. */
        check(ui_boot_mark_ok(bootdir, "v0.2.0-beta.1") == 1 &&
              file_exists("/tmp/pf/pkg/update/boot/boot.ok"),
              "successful start writes the boot start marker");
        check(file_has(pkgstate, "system 0.2.0-beta.1 pending 1 "),
              "start marker alone does not mark the system package active");
        sel[0] = 0;
        rc = ui_pkg_boot_begin(bootdir, grub, updates, root, "v0.2.0-beta.1", 0,
                               &bst, sel, sizeof(sel));
        upd_ui_refresh();
        pump();
        lv_obj_update_layout(wins[WIN_UPDATE].content);
        check(rc == UI_BOOT_COMMITTED && !strcmp(sel, "v0.2.0-beta.1") &&
              !strcmp(bst.active, "v0.2.0-beta.1") &&
              !strcmp(bst.previous, VALEOS_VERSION) && !bst.pending[0],
              "marked start commits the pending slot and keeps the old version as fallback");
        check(!file_exists("/tmp/pf/pkg/update/boot/boot.ok"),
              "start marker is cleared after commit");
        check(file_has(pkgstate, "system 0.2.0-beta.1 active 1 "),
              "boot slot commit marks the system package active");
        check(boot_file_has(grub, "ValeOS v0.2.0-beta.1 (Aktiv)") &&
              boot_file_has(grub, "ValeOS " VALEOS_VERSION " (Rueckfall)") &&
              boot_file_has(grub, "valeos.slot=v0.2.0-beta.1") &&
              boot_file_has(grub, "valeos.fallback=1"),
              "GRUB fragment now lists the new active slot and old fallback");
        check(file_equals_text("/tmp/pf/pkg/update/boot/slots/v0.2.0-beta.1/vmlinuz-lts", "old-kernel") &&
              file_equals_text("/tmp/pf/pkg/update/boot/slots/v0.2.0-beta.1/initramfs.img", "old-initramfs"),
              "committed slot keeps kernel and initramfs");
        check(file_has(pkgstate, "security 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "qol 0.2.0-beta.1 active 0 "),
              "live packages stay active through the system boot");
        uc = wins[WIN_UPDATE].content;
        check(find_label_contains(uc, "system 0.2.0-beta.1: aktiv") != NULL &&
              find_label_contains(uc, "security 0.2.0-beta.1: aktiv") != NULL &&
              find_label_contains(uc, "qol 0.2.0-beta.1: aktiv") != NULL,
              "window shows all packages active after successful start");
        dump_ppm("out/probe_p8_boot_ok.ppm");
    } else if (probe_step == 9) {
        /* Wrong checksum in package feed: reject and leave state untouched. */
        const char *orig = getenv("VALEOS_UPDATE_FEED");
        static char saved[400];
        snprintf(saved, sizeof(saved), "%s", orig ? orig : "");
        char badurl[440];
        snprintf(badurl, sizeof(badurl), "%s", saved);
        char *rf = strstr(badurl, "/packages.json");
        if (rf) snprintf(rf, sizeof(badurl) - (size_t)(rf - badurl), "/packages-bad.json");
        setenv("VALEOS_UPDATE_FEED", badurl, 1);
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Check now");
        upd_wait_idle(5000);
        check(upd_has_newer && upd_latest.npkgs == 1 &&
              !strcmp(upd_latest.pkgs[0].type, "security") && upd_pkg_sel[0] == 1,
              "bad-checksum feed offers one security package");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Pakete installieren");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Installieren");
        upd_wait_idle(10000);
        usleep(100000);
        pump();
        check(upd_job == 0 && upd_status == 2 && strstr(upd_error, "Pruefsumme") != NULL,
              "package with wrong checksum is rejected");
        check(file_has(pkgstate, "security 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "system 0.2.0-beta.1 active 1 "),
              "rejected package leaves installed state unchanged");
        snprintf(path, sizeof(path), "%s/usr/lib/valeos/security-policy.conf", root);
        check(file_has(path, "ValeOS security baseline"), "active security file stays after rejection");
        check(!file_exists("/tmp/pf/pkg/update/data/package.part"), "rejected download is removed");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(find_label_contains(uc, "Pruefsumme") != NULL, "window shows the package checksum error");
        dump_ppm("out/probe_p9_checksum.ppm");
        setenv("VALEOS_UPDATE_FEED", saved, 1);
    } else if (probe_step == 10) {
        /* Slow performance package: cancel mid-download. */
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Check now");
        upd_wait_idle(5000);
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] security");
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] qol");
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] driver");
        check(upd_pkg_sel[1] == 1 && upd_pkg_sel[0] == 0 && upd_pkg_sel[2] == 0 &&
              upd_pkg_sel[3] == 0 && upd_pkg_sel[4] == 0,
              "only performance package selected for slow download (system stays off)");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Pakete installieren");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Installieren");
        for (int i = 0; i < 500 && upd_job != 3; i++) { pump(); usleep(20000); }
        check(upd_job == 3 && upd_pkg_mode == 1, "slow performance package download is running");
        for (int i = 0; i < 12; i++) { pump(); usleep(20000); }
        dump_ppm("out/probe_p10_downloading.ppm");
        toast_close();
        pump();
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Abbrechen");
        usleep(120000);
        pump();
        check(upd_job == 0 && upd_status == 2 && strstr(upd_error, "abgebrochen") != NULL,
              "cancel stops the package installation");
        check(!file_has(pkgstate, "performance"), "canceled performance package is not recorded");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/performance/profile.conf", root);
        check(file_has(path, "ValeOS performance profile"), "canceled package leaves files as before");
        check(!file_exists("/tmp/pf/pkg/update/data/package.part"), "cancel leaves no package part behind");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(find_label_contains(uc, "abgebrochen") != NULL, "window reports the canceled installation");
        dump_ppm("out/probe_p11_canceled.ppm");
    } else if (probe_step == 11) {
        /* Shell policy reload: password_min_length from a policy file applies
         * to new passwords; existing 4-char login records stay checkable. */
        const char *oldpol = getenv("VALEOS_SECURITY_POLICY");
        static char savedpol[300];
        snprintf(savedpol, sizeof(savedpol), "%s", oldpol ? oldpol : "");
        snprintf(path, sizeof(path), "%s/policy-test.conf", updates);
        FILE *pf = fopen(path, "w");
        if (pf) { fputs("password_min_length=8\n", pf); fclose(pf); }
        setenv("VALEOS_SECURITY_POLICY", path, 1);
        check(security_policy_reload(1) == 8, "shell reloads password_min_length from policy file");
        check(!ui_password_valid("abcd") && ui_password_valid("langgenug"),
              "shell enforces the policy minimum for new passwords");
        if (savedpol[0]) setenv("VALEOS_SECURITY_POLICY", savedpol, 1);
        else unsetenv("VALEOS_SECURITY_POLICY");
        security_policy_reload(0);
    } else if (probe_step == 12) {
        /* Wrong signature: checksum passes, signature is rejected and the
         * installed state stays unchanged. */
        const char *orig = getenv("VALEOS_UPDATE_FEED");
        static char saved[400];
        snprintf(saved, sizeof(saved), "%s", orig ? orig : "");
        char badurl[440];
        snprintf(badurl, sizeof(badurl), "%s", saved);
        char *rf = strstr(badurl, "/packages.json");
        if (rf) snprintf(rf, sizeof(badurl) - (size_t)(rf - badurl), "/packages-badsig.json");
        setenv("VALEOS_UPDATE_FEED", badurl, 1);
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Check now");
        upd_wait_idle(5000);
        check(upd_has_newer && upd_latest.npkgs == 1 &&
              !strcmp(upd_latest.pkgs[0].type, "security"),
              "bad-signature feed offers one security package");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Pakete installieren");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Installieren");
        upd_wait_idle(12000);
        usleep(100000);
        pump();
        check(upd_job == 0 && upd_status == 2 && strstr(upd_error, "Signatur ungueltig") != NULL,
              "package with invalid signature is rejected with a clear message");
        check(file_has(pkgstate, "security 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "system 0.2.0-beta.1 active 1 "),
              "invalid-signature package leaves installed state unchanged");
        snprintf(path, sizeof(path), "%s/usr/lib/valeos/security-policy.conf", root);
        check(file_has(path, "ValeOS security baseline"),
              "active security file stays after invalid signature");
        check(!file_exists("/tmp/pf/pkg/update/data/package.part") &&
              !file_exists("/tmp/pf/pkg/update/data/package.sig"),
              "rejected package and signature are removed");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(find_label_contains(uc, "Signatur ungueltig") != NULL,
              "window shows the signature error");
        dump_ppm("out/probe_p12_badsig.ppm");
        setenv("VALEOS_UPDATE_FEED", saved, 1);
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}

static void run10(void);
static void run11(void);
static void run12(void);
static void run13(void);
static void run14(void);
static void bench_progress_hook(int done, int total) { (void)done; (void)total; }

static void bench_hook(void) {
    double t = now_s();
    if (t < next_at) return;
    if (probe_mode == 2) run2();
    else if (probe_mode == 3) run3();
    else if (probe_mode == 4) run4();
    else if (probe_mode == 5) run5();
    else if (probe_mode == 6) run6();
    else if (probe_mode == 7) run7();
    else if (probe_mode == 8) run8();
    else if (probe_mode == 9) run9();
    else if (probe_mode == 10) run10();
    else if (probe_mode == 11) run11();
    else if (probe_mode == 12) run12();
    else if (probe_mode == 13) run13();
    else if (probe_mode == 14) run14();
    else run1();
}

int __real_open(const char *path, int flags, ...);
int __wrap_open(const char *path, int flags, ...) {
    va_list ap;
    va_start(ap, flags);
    int mode = va_arg(ap, int);
    va_end(ap);
    if (!strcmp(path, "/dev/fb0")) return 42;
    return __real_open(path, flags, mode);
}
int __real_ioctl(int fd, unsigned long req, ...);
int __wrap_ioctl(int fd, unsigned long req, ...) {
    va_list ap;
    va_start(ap, req);
    void *arg = va_arg(ap, void *);
    va_end(ap);
    if (fd != 42) return -1;
    if (req == FBIOGET_VSCREENINFO) {
        struct fb_var_screeninfo *v = arg;
        memset(v, 0, sizeof(*v));
        v->xres = 1280; v->yres = 800; v->bits_per_pixel = 32;
        v->red.offset = 16; v->green.offset = 8; v->blue.offset = 0;
        v->red.length = 8; v->green.length = 8; v->blue.length = 8;
        return 0;
    }
    if (req == FBIOGET_FSCREENINFO) {
        struct fb_fix_screeninfo *f = arg;
        memset(f, 0, sizeof(*f));
        f->line_length = 1280 * 4;
        f->smem_len = sizeof(fakefb);
        return 0;
    }
    return -1;
}
void *__real_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off);
void *__wrap_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off) {
    if (fd == 42) return fakefb;
    return __real_mmap(addr, len, prot, flags, fd, off);
}
int __real_munmap(void *addr, size_t len);
int __wrap_munmap(void *addr, size_t len) {
    if (addr == fakefb) return 0;
    return __real_munmap(addr, len);
}
int __real_usleep(unsigned int us);
int __wrap_usleep(unsigned int us) { return __real_usleep(us); }
int __real_poll(struct pollfd *fds, nfds_t nfds, int timeout);
int __wrap_poll(struct pollfd *fds, nfds_t nfds, int timeout) { return __real_poll(fds, nfds, timeout); }

int main(int argc, char **argv) {
    if (argc > 1) {
        int m = atoi(argv[1]);
        if (m >= 2 && m <= 14) probe_mode = m;
    }
    return valeos_main(argc, argv);
}
