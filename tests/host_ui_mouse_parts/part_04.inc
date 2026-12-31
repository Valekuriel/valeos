    f = fopen(b7_bad, "wb"); if (f) { fputs("dummy iso image", f); fclose(f); }
    ui_sha256_file(b7_asset1, b7_sha1);
    ui_sha256_file(b7_asset2, b7_sha2);
}

static int boot_file_has(const char *path, const char *needle) {
    char buf[8192] = "";
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    buf[n] = 0;
    fclose(f);
    return strstr(buf, needle) != NULL;
}

static void run7(void) {
    run7_setup();
    UiBootState st;
    char err[160] = "", sel[80] = "";
    char slot1[400], slot2[400], marker[400];
    snprintf(slot1, sizeof(slot1), "%s/slots/v0.2.0-beta.1/rootfs.squashfs", b7_dir);
    snprintf(slot2, sizeof(slot2), "%s/slots/v0.2.0-beta.2/rootfs.squashfs", b7_dir);
    snprintf(marker, sizeof(marker), "%s/boot.ok", b7_dir);
    if (probe_step == 0) {
        check(ui_boot_load(b7_dir, &st) != 0 && !st.pending[0], "fresh boot directory has no pending slot");
        char badsha[65];
        memset(badsha, '0', 64); badsha[64] = 0;
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.1", b7_asset1, badsha,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == -1,
              "activation with a wrong checksum is rejected");
        check(strstr(err, "Pruefsumme") != NULL && !file_exists(b7_grub) &&
              ui_boot_load(b7_dir, &st) != 0 && !st.pending[0],
              "rejected activation leaves boot state and GRUB untouched");
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.1", b7_bad, b7_sha1,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == -1,
              "an ISO release is not accepted as a bootable rootfs slot");
    } else if (probe_step == 1) {
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.1", b7_asset1, b7_sha1,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == 0,
              "verified update is activated as pending boot target");
        check(ui_boot_load(b7_dir, &st) == 0 && !strcmp(st.pending, "v0.2.0-beta.1") &&
              !strcmp(st.active, "0.1.0-beta.14") && !strcmp(st.previous, "0.1.0-beta.14"),
              "old running version stays active and fallback");
        check(file_exists(slot1), "slot rootfs is copied into the boot directory");
        check(boot_file_has(b7_grub, "ValeOS v0.2.0-beta.1 (Update)") &&
              boot_file_has(b7_grub, "ValeOS 0.1.0-beta.14 (Rueckfall)") &&
              boot_file_has(b7_grub, "valeos.slot=v0.2.0-beta.1") &&
              boot_file_has(b7_grub, "valeos.fallback=1"),
              "GRUB fragment has the new entry and the old fallback entry");
        /* UI view of the pending boot target and manual fallback button. */
        upd_has_newer = 1; upd_status = 1; upd_last_check = (long long)time(NULL);
        memset(&upd_latest, 0, sizeof(upd_latest));
        snprintf(upd_latest.tag, sizeof(upd_latest.tag), "v0.2.0-beta.1");
        snprintf(upd_latest.published, sizeof(upd_latest.published), "2026-12-30T10:00:00Z");
        upd_latest.has_asset = 1; upd_latest.asset_size = 24;
        snprintf(upd_staged_tag, sizeof(upd_staged_tag), "v0.2.0-beta.1");
        snprintf(upd_staged_path, sizeof(upd_staged_path), "%s", b7_asset1);
        snprintf(upd_staged_sha, sizeof(upd_staged_sha), "%s", b7_sha1);
        upd_boot_ready = 1; upd_boot_err[0] = 0;
        upd_boot_refresh();
        update_open();
        pump(); wait_ms(60); pump();
        lv_obj_t *uc = wins[WIN_UPDATE].content;
        check(find_btn(uc, "Jetzt neu starten") != NULL, "pending update offers restart");
        check(find_label_contains(uc, "Boot-Ziel: v0.2.0-beta.1") != NULL,
              "update window shows the active boot target");
        check(find_btn(uc, "Rueckfall: 0.1.0-beta.14 starten") != NULL,
              "update window shows a manual fallback button");
        dump_ppm("out/probe_b1_pending.ppm");
    } else if (probe_step == 2) {
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.1", b7_asset1, b7_sha1,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == 2,
              "activating the same pending version twice is rejected as already pending");
        check(ui_boot_load(b7_dir, &st) == 0 && st.tries == 0 &&
              !strcmp(st.pending, "v0.2.0-beta.1"), "double activation leaves state unchanged");
        check(ui_boot_begin(b7_dir, b7_grub, "0.1.0-beta.14", 0, &st, sel, sizeof(sel)) == UI_BOOT_TRYING,
              "first boot tries the new slot");
        check(!strcmp(sel, "v0.2.0-beta.1") && st.tries == 1 && !file_exists(marker),
              "new slot is selected and no start marker exists yet");
    } else if (probe_step == 3) {
        check(ui_boot_begin(b7_dir, b7_grub, "0.1.0-beta.14", 0, &st, sel, sizeof(sel)) == UI_BOOT_ROLLED_BACK,
              "a failed start without marker falls back on the next boot");
        check(!sel[0] && !strcmp(st.active, "0.1.0-beta.14") && !st.pending[0] &&
              !strcmp(st.rolled_back, "v0.2.0-beta.1") && st.tries == 0,
              "automatic fallback keeps the old version active and clears pending");
        check(boot_file_has(b7_grub, "ValeOS 0.1.0-beta.14 (Aktiv)"),
              "GRUB fragment is rewritten for the old version after fallback");
        upd_staged_tag[0] = 0; upd_boot_ready = 0;
        upd_boot_refresh();
        render_window(WIN_UPDATE);
        pump();
        dump_ppm("out/probe_b2_auto_fallback.ppm");
    } else if (probe_step == 4) {
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.1", b7_asset1, b7_sha1,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == 0,
              "update can be activated again after an automatic fallback");
        check(ui_boot_begin(b7_dir, b7_grub, "0.1.0-beta.14", 0, &st, sel, sizeof(sel)) == UI_BOOT_TRYING &&
              !strcmp(sel, "v0.2.0-beta.1"), "second attempt starts the new slot");
        check(ui_boot_mark_ok(b7_dir, "0.1.0-beta.14") == 0,
              "marker is only written for the running pending version");
        check(ui_boot_mark_ok(b7_dir, "v0.2.0-beta.1") == 1 && file_exists(marker),
              "successful start writes the start marker");
        check(ui_boot_begin(b7_dir, b7_grub, "v0.2.0-beta.1", 0, &st, sel, sizeof(sel)) == UI_BOOT_COMMITTED,
              "next boot commits the marked slot");
        check(!strcmp(sel, "v0.2.0-beta.1") && !strcmp(st.active, "v0.2.0-beta.1") &&
              !strcmp(st.previous, "0.1.0-beta.14") && !st.pending[0] && !file_exists(marker),
              "committed slot becomes active and old version becomes fallback");
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.1", b7_asset1, b7_sha1,
                               "v0.2.0-beta.1", "test-root-uuid", err, sizeof(err)) == 1,
              "activating the already active version is a no-op");
        upd_boot_refresh();
        render_window(WIN_UPDATE);
        pump(); wait_ms(50); pump();
        lv_obj_t *uc = wins[WIN_UPDATE].content;
        check(find_btn(uc, "Rueckfall auf 0.1.0-beta.14") != NULL,
              "update window offers manual fallback to the previous version");
        dump_ppm("out/probe_b3_committed.ppm");
    } else if (probe_step == 5) {
        lv_obj_t *uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Rueckfall auf 0.1.0-beta.14"));
        pump(); wait_ms(50); pump();
        check(ui_boot_load(b7_dir, &st) == 0 && !strcmp(st.active, "0.1.0-beta.14") &&
              !strcmp(st.previous, "v0.2.0-beta.1") && !st.pending[0],
              "manual fallback swaps back to the previous version");
        check(!upd_staged_tag[0], "manual fallback clears the staged restart offer");
        dump_ppm("out/probe_b4_manual_fallback.ppm");
    } else if (probe_step == 6) {
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.2", b7_asset2, b7_sha2,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == 0,
              "second version can be activated");
        check(unlink(slot2) == 0, "test removes slot payload to simulate corruption");
        check(ui_boot_begin(b7_dir, b7_grub, "0.1.0-beta.14", 0, &st, sel, sizeof(sel)) == UI_BOOT_ROLLED_BACK,
              "missing slot payload falls back before trying");
        check(!st.pending[0] && !strcmp(st.active, "0.1.0-beta.14") &&
              !strcmp(st.rolled_back, "v0.2.0-beta.2"),
              "corrupt slot is discarded and the old version stays active");
        check(ui_boot_activate(b7_dir, b7_grub, "v0.2.0-beta.2", b7_asset2, b7_sha2,
                               "0.1.0-beta.14", "test-root-uuid", err, sizeof(err)) == 0,
              "second version can be staged again");
        check(ui_boot_begin(b7_dir, b7_grub, "0.1.0-beta.14", 1, &st, sel, sizeof(sel)) == UI_BOOT_ROLLED_BACK &&
              !st.pending[0] && !strcmp(st.active, "0.1.0-beta.14"),
              "GRUB fallback request cancels a pending update");
        check(boot_file_has(b7_grub, "valeos.fallback=1") &&
              boot_file_has(b7_grub, "valeos.root=test-root-uuid"),
              "GRUB fragment keeps the fallback flag and root UUID");
        finish();
        return;
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}

/* Live GitHub check: run manually only (not part of test_mouse_host.sh). */
static void run8(void) {
    lv_obj_t *uc;
    if (probe_step == 0) {
        settings.update_channel = 0;
        upd_last_check = 0; upd_status = 0; upd_has_newer = 0;
        upd_confirm = 0; upd_restart_confirm = 0; upd_job = 0;
        if (!wm.w[WIN_UPDATE].exists) create_window(WIN_UPDATE);
        focus_window(WIN_UPDATE);
        render_window(WIN_UPDATE);
        pump();
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Check now"));
        for (int i = 0; i < 400 && upd_job == 0; i++) { pump(); usleep(20000); }
        upd_wait_idle(10000);
        pump();
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(upd_status == 1 && upd_has_newer && !strcmp(upd_latest.tag, "v0.4.3") &&
              upd_latest.prerelease == 0 && upd_latest.has_asset &&
              strstr(upd_latest.asset_name, ".iso") != NULL,
              "live stable channel finds v0.4.3 as newest stable release");
        fprintf(stderr, "probe: live stable tag=%s published=%s asset=%s size=%lld error=%s\n",
                upd_latest.tag, upd_latest.published, upd_latest.asset_name, upd_latest.asset_size, upd_error);
        dump_ppm("out/probe_gh_stable.ppm");
        click_obj(find_btn(uc, "Beta"));
        pump();
        uc = wins[WIN_UPDATE].content;
        click_obj(find_btn(uc, "Check now"));
        for (int i = 0; i < 400 && upd_job == 0; i++) { pump(); usleep(20000); }
        upd_wait_idle(10000);
        pump();
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(upd_status == 1 && upd_has_newer && !strcmp(upd_latest.tag, "v0.4.3"),
              "live beta channel also chooses v0.4.3 (higher semver than beta.13 and installed beta.14)");
        fprintf(stderr, "probe: live beta tag=%s published=%s asset=%s size=%lld error=%s\n",
                upd_latest.tag, upd_latest.published, upd_latest.asset_name, upd_latest.asset_size, upd_error);
        dump_ppm("out/probe_gh_beta.ppm");
        finish();
        return;
    }
    finish();
}


/* ---------- mode 9: update packages against the local test feed ---------- */
static int file_equals_text(const char *p, const char *want) {
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    char buf[1024];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = 0;
    return !strcmp(buf, want);
}

static int btn_has_text_rec(lv_obj_t *o, const char *needle) {
    if (!o) return 0;
    if (lv_obj_check_type(o, &lv_label_class)) {
        const char *t = lv_label_get_text(o);
        return t && strstr(t, needle) != NULL;
    }
    uint32_t n = lv_obj_get_child_cnt(o);
    for (uint32_t i = 0; i < n; i++)
        if (btn_has_text_rec(lv_obj_get_child(o, i), needle)) return 1;
    return 0;
}

static lv_obj_t *find_btn_contains(lv_obj_t *root, const char *needle) {
    if (!root) return NULL;
    if (lv_obj_check_type(root, &lv_btn_class) && btn_has_text_rec(root, needle)) return root;
    uint32_t n = lv_obj_get_child_cnt(root);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *r = find_btn_contains(lv_obj_get_child(root, i), needle);
        if (r) return r;
    }
    return NULL;
}

static int ui_click_contains(lv_obj_t *uc, const char *needle) {
    lv_obj_t *b = find_btn_contains(uc, needle);
    if (!b) { check(0, needle); return 0; }
    lv_obj_scroll_to_view(b, LV_ANIM_OFF);
    lv_obj_update_layout(uc);
    pump();
    click_obj(b);
    return 1;
}

static int count_state_token(const char *path, const char *tok) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[1024];
    int n = 0;
    while (fgets(line, sizeof(line), f)) if (strstr(line, tok)) n++;
    fclose(f);
    return n;
}

static void run9(void) {
    lv_obj_t *uc = wins[WIN_UPDATE].content;
    const char *statef = "/tmp/pf/pkg/update/state";
    const char *pkgstate = "/tmp/pf/pkg/update/data/packages.conf";
    const char *root = "/tmp/pf/pkg/root";
    const char *bootdir = "/tmp/pf/pkg/update/boot";
    const char *grub = "/tmp/pf/pkg/update/grub-valeos.cfg";
    const char *updates = "/tmp/pf/pkg/update/data";
    char path[512];
    if (probe_step == 0) {
        /* Privacy default (0.1.0-beta.19): explicit manual check, no auto request. */
        check(upd_last_check == 0 && upd_job == 0, "mode 9 starts without automatic request");
        update_check_start(1);
        upd_wait_idle(8000);
        pump();
        check(upd_last_check > 0 && upd_status == 1 && upd_has_newer &&
              !strcmp(upd_latest.tag, "v0.2.0-beta.1"),
              "package feed check finds v0.2.0-beta.1");
        check(upd_latest.npkgs == 5, "feed carries five update packages");
        static const char *want[5] = {"security", "performance", "qol", "driver", "system"};
        int types_ok = 1, sel_ok = 1, meta_ok = 1;
        for (int i = 0; i < 5 && i < upd_latest.npkgs; i++) {
            if (strcmp(upd_latest.pkgs[i].type, want[i]) != 0) types_ok = 0;
            if (ui_pkg_type_restart(want[i]) ? upd_pkg_sel[i] != 0 : upd_pkg_sel[i] != 1) sel_ok = 0;
            if (upd_latest.pkgs[i].size <= 0 || !upd_latest.pkgs[i].has_sha ||
                !upd_latest.pkgs[i].sha_url[0]) meta_ok = 0;
        }
        check(types_ok, "packages list security, performance, qol, driver, system");
        check(sel_ok, "live packages are preselected, system package is not");
        check(meta_ok, "each package carries size and SHA-256 asset");
        check(file_has(statef, "npkgs=5") && file_has(statef, "pkg0_type=security"),
              "package list is persisted in update state");
    } else if (probe_step == 1) {
        update_open();
        pump();
        wait_ms(60);
        pump();
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(wm.w[WIN_UPDATE].exists && wm.active == WIN_UPDATE, "Updates window opens for packages");
        check(find_label_contains(uc, "Update-Pakete") != NULL &&
              find_label_contains(uc, "Klick auf eine Zeile") != NULL,
              "window has a clear package list with click hint");
        check(find_btn_contains(uc, "[x] security v0.2.0-beta.1") != NULL &&
              find_btn_contains(uc, "[x] performance v0.2.0-beta.1") != NULL &&
              find_btn_contains(uc, "[x] qol v0.2.0-beta.1") != NULL &&
              find_btn_contains(uc, "[x] driver v0.2.0-beta.1") != NULL &&
              find_btn_contains(uc, "[ ] system v0.2.0-beta.1") != NULL,
              "window lists all five packages with version; system is not preselected");
        check(find_btn_contains(uc, "qol v0.2.0-beta.1") != NULL &&
              find_label_contains(uc, "kein Neustart") != NULL,
              "live packages show no-restart hint");
        check(find_btn_contains(uc, "Neustart noetig") != NULL,
              "system package shows restart hint");
        check(find_label_contains(uc, "automatisch") != NULL &&
              find_label_contains(uc, "gesicherten Dateien") != NULL,
              "window explains automatic fallback and file restore after failed start");
        check(find_btn(uc, "Pakete installieren") != NULL, "package install button is present");
        check(find_btn(uc, "Stable") != NULL && find_btn(uc, "Beta") != NULL,
              "channel buttons stay available");
        dump_ppm("out/probe_p1_list.ppm");
    } else if (probe_step == 2) {
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "[x] security");
        check(upd_pkg_sel[0] == 0, "clicking a package row deselects it");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "[ ] security");
        check(upd_pkg_sel[0] == 1, "clicking again selects the package");
        /* Keep only security and qol selected; system stays deselected. */
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] performance");
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] driver");
        check(upd_pkg_sel[0] == 1 && upd_pkg_sel[1] == 0 && upd_pkg_sel[2] == 1 &&
              upd_pkg_sel[3] == 0 && upd_pkg_sel[4] == 0,
              "individual selection keeps only security and qol, system remains off");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Pakete installieren");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(upd_confirm == 1 && upd_job == 0, "install opens confirmation without downloading");
        check(find_label_contains(uc, "2 Pakete") != NULL &&
              find_label_contains(uc, "ohne Neustart") != NULL,
              "confirmation shows package count and no-restart hint");
        dump_ppm("out/probe_p2_confirm.ppm");
    } else if (probe_step == 3) {
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Installieren");
        upd_wait_idle(12000);
        usleep(100000);
        pump();
        check(upd_job == 0 && upd_status == 1 && upd_error[0] == 0,
              "security and qol install without error");
        check(file_has(pkgstate, "security 0.2.0-beta.1 active 0 ") &&
              file_has(pkgstate, "qol 0.2.0-beta.1 active 0 "),
              "state records security and qol as active");
        check(count_state_token(pkgstate, " pending ") == 0 &&
              !file_has(pkgstate, "performance"),
              "live-only install has no pending package and leaves others untouched");
        snprintf(path, sizeof(path), "%s/usr/lib/valeos/security-policy.conf", root);
        check(file_has(path, "ValeOS security baseline"), "security policy file is installed");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/qol/tips.txt", root);
        check(file_has(path, "ValeOS quality-of-life tips"), "qol tips file is installed");
        check(file_has("/tmp/pf/pkg/update/data/rollback/qol-0.2.0-beta.1/usr/share/valeos/qol/tips.txt",
                       "old tips from iso") &&
              file_has("/tmp/pf/pkg/update/data/rollback/security-0.2.0-beta.1/usr/lib/valeos/security-policy.conf",
                       "old policy"),
              "old versions are kept as backup");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/performance/profile.conf", root);
        check(file_equals_text(path, "old profile"), "performance file stays untouched");
        snprintf(path, sizeof(path), "%s/usr/lib/valeos/drivers/userspace.conf", root);
        check(!file_exists(path), "driver file is not installed when deselected");
        check(file_has("/tmp/pf/pkg/update/data/reload", "security 0.2.0-beta.1") &&
              file_has("/tmp/pf/pkg/update/data/reload", "qol 0.2.0-beta.1"),
              "live packages request a UI reload");
        snprintf(path, sizeof(path), "%s/etc/valeos/settings.conf", root);
        check(file_has(path, "theme=1") && file_has(path, "update_check=0"),
              "settings.conf survives live package install unchanged");
        snprintf(path, sizeof(path), "%s/home/valeos/update-test.txt", root);
        check(file_has(path, "important user data"), "home user data survives live package install");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(find_label_contains(uc, "security 0.2.0-beta.1: aktiv") != NULL &&
              find_label_contains(uc, "qol 0.2.0-beta.1: aktiv") != NULL,
              "window shows active package status");
        dump_ppm("out/probe_p3_live.ppm");
    } else if (probe_step == 4) {
        /* Select only the system package. */
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] security");
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[x] qol");
        uc = wins[WIN_UPDATE].content; ui_click_contains(uc, "[ ] system");
        check(upd_pkg_sel[0] == 0 && upd_pkg_sel[2] == 0 && upd_pkg_sel[4] == 1,
              "only system package selected");
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Pakete installieren");
        uc = wins[WIN_UPDATE].content;
        lv_obj_update_layout(uc);
        check(upd_confirm == 1 && find_label_contains(uc, "1 Paket") != NULL &&
              find_label_contains(uc, "Neustart noetig") != NULL &&
              find_label_contains(uc, "automatisch zurueck") != NULL,
              "system confirmation warns of restart and automatic fallback");
        dump_ppm("out/probe_p4_confirm_restart.ppm");
    } else if (probe_step == 5) {
        uc = wins[WIN_UPDATE].content;
        ui_click_contains(uc, "Installieren");
        upd_wait_idle(15000);
        usleep(100000);
        pump();
        check(upd_job == 0 && upd_status == 1, "system package install finishes");
        snprintf(path, sizeof(path), "%s/etc/valeos/settings.conf", root);
        check(file_has(path, "theme=1") && file_has(path, "update_check=0"),
              "settings.conf survives system package install unchanged");
        snprintf(path, sizeof(path), "%s/home/valeos/update-test.txt", root);
        check(file_has(path, "important user data"), "home user data survives system package install");
        check(file_has(pkgstate, "system 0.2.0-beta.1 pending 1 "),
              "system package state is pending (restart needed)");
        snprintf(path, sizeof(path), "%s/boot/vmlinuz-lts", root);
        check(file_equals_text(path, "old-kernel"), "system package writes the new kernel");
        snprintf(path, sizeof(path), "%s/usr/bin/valeos-shell", root);
