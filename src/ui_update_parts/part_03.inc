                                    L("neue Version", "new version"), upd_latest.tag);
        else snprintf(st, sizeof(st), "%s: %s  -  %s", L("Zuletzt geprueft", "Last checked"), when,
                      L("alles aktuell", "up to date"));
    } else snprintf(st, sizeof(st), "%s", L("Noch nicht geprueft.", "Not checked yet."));
    upd_status_lbl = make_label(sc, st, 24, 132, w, 0,
                                upd_status == 2 ? C_RED : (upd_has_newer ? C_AMBER : C_MUTED), &valeos_font_16);

    int y = 166;
    if (upd_has_newer && upd_latest.tag[0]) {
        char head[240];
        snprintf(head, sizeof(head), "%s %s%s", L("Gefundene Version:", "Found version:"), upd_latest.tag,
                 upd_latest.prerelease ? " (Beta)" : "");
        make_label(sc, head, 24, y, w, 0, C_TEXT, &valeos_font_20);
        y += 30;
        char date[180];
        snprintf(date, sizeof(date), "%s: %s", L("Veroeffentlicht", "Published"),
                 upd_latest.published[0] ? upd_latest.published : "-");
        make_label(sc, date, 24, y, w, 0, C_MUTED, &valeos_font_14);
        y += 24;
        char ex[420];
        ui_update_notes_excerpt(upd_latest.notes, ex, sizeof(ex));
        int has_notes = ex[0] != 0;
        if (!has_notes) snprintf(ex, sizeof(ex), "%s", L("Keine Release-Notizen.", "No release notes."));
        make_label(sc, ex, 24, y, w, has_notes ? 126 : 24, C_TEXT, &valeos_font_14);
        y += has_notes ? 132 : 30;
    } else {
        make_label(sc, L("Kein neueres Release auf diesem Kanal.", "No newer release on this channel."),
                   24, y, w, 0, C_MUTED, &valeos_font_16);
        y += 34;
    }
    int have_pkgs = upd_has_newer && upd_latest.npkgs > 0;
    int any_pkg_sel = 0;
    int has_system_pkg = 0;
    if (have_pkgs) {
        make_label(sc, L("Update-Pakete (Klick auf eine Zeile waehlt ab oder aus):",
                         "Update packages (click a row to select or deselect):"),
                   24, y, w, 0, C_MUTED, &valeos_font_14);
        y += 24;
        for (int i = 0; i < upd_latest.npkgs && i < UI_UPD_MAX_PKGS; i++) {
            UiPkgAsset *pa = &upd_latest.pkgs[i];
            if (ui_pkg_type_restart(pa->type)) has_system_pkg = 1;
            char hs[48] = "?";
            if (pa->size > 0) {
                char num[32];
                snprintf(num, sizeof(num), "%lld", pa->size);
                human_size(num, hs, sizeof(hs));
            }
            char row[320];
            snprintf(row, sizeof(row), "%s %s %s  -  %s  -  %s",
                     upd_pkg_sel[i] ? "[x]" : "[ ]", pa->type, upd_latest.tag, hs,
                     ui_pkg_type_restart(pa->type) ? L("Neustart noetig", "Restart needed")
                                                   : L("kein Neustart", "no restart"));
            if (upd_pkg_sel[i]) any_pkg_sel = 1;
            make_btn(sc, row, 24, y, w < 680 ? w : 680, 36, upd_pkg_sel[i] ? 1 : 0,
                     update_pkg_toggle_cb, (void *)(intptr_t)i);
            y += 42;
        }
        if (has_system_pkg) {
            make_label(sc, L("Hinweis: Scheitert der Start nach dem Neustart, faellt ValeOS automatisch auf die alte Version zurueck.\nDie gesicherten Dateien werden wiederhergestellt.",
                             "Note: If the start after reboot fails, ValeOS automatically falls back to the old version.\nThe backed-up files are restored."),
                       24, y, w, 42, C_AMBER, &valeos_font_14);
            y += 48;
        }
        y += 6;
    }
    if (y < 280) y = 280;
    int iso_only = upd_has_newer && !have_pkgs && upd_latest.has_asset &&
                   strstr(upd_latest.asset_name, ".iso") != NULL;
    if (iso_only) {
        make_label(sc, L("Dieses Release enthaelt nur eine ISO (Neuinstallation), kein Update-Paket.",
                         "This release has only an ISO (fresh install), no update package."),
                   24, y, w, 24, C_MUTED, &valeos_font_14);
        y += 30;
    }
    int can_install = upd_has_newer && upd_job == 0 &&
                      (have_pkgs ? any_pkg_sel : (upd_latest.has_asset && !iso_only));
    make_btn(sc, "Check now", 24, y, 136, 42, 0, update_check_cb, NULL);
    lv_obj_t *di = make_btn(sc, have_pkgs ? L("Pakete installieren", "Install packages") : "Download and install",
                            172, y, 232, 42, can_install, update_install_click_cb, NULL);
    if (!can_install) {
        lv_obj_set_style_bg_opa(di, LV_OPA_50, 0);
        lv_obj_set_style_border_color(di, lv_color_hex(C_LINE), 0);
    }
    y += 56;

    /* Local update source: .vpkg folder or USB stick, fully offline. */
    make_label(sc, L("Lokale Update-Quelle (offline)", "Local update source (offline)"),
               24, y, w, 0, C_TEXT, &valeos_font_20);
    y += 30;
    make_label(sc, L("Ordner oder USB-Stick mit .vpkg-Dateien waehlen; es wird nichts automatisch installiert.",
                     "Choose a folder or USB stick with .vpkg files; nothing is installed automatically."),
               24, y, w, 0, C_MUTED, &valeos_font_14);
    y += 24;
    {
        upd_local_ta = lv_textarea_create(sc);
        lv_obj_set_pos(upd_local_ta, 24, y);
        lv_obj_set_size(upd_local_ta, 420, 38);
        set_style(upd_local_ta, C_PANEL, C_LINE, 1);
        lv_obj_set_style_pad_left(upd_local_ta, 10, 0);
        lv_obj_set_style_pad_top(upd_local_ta, 8, 0);
        lv_obj_set_style_text_color(upd_local_ta, lv_color_hex(C_TEXT), 0);
        lv_obj_set_style_text_font(upd_local_ta, &valeos_font_14, 0);
        lv_textarea_set_one_line(upd_local_ta, true);
        lv_textarea_set_max_length(upd_local_ta, 400);
        lv_textarea_set_placeholder_text(upd_local_ta, L("z.B. /media/usb oder /home/valeos/Updates", "e.g. /media/usb or /home/valeos/Updates"));
        if (upd_local_dir[0]) lv_textarea_set_text(upd_local_ta, upd_local_dir);
        make_btn(sc, L("Ordner scannen", "Scan folder"), 456, y, 168, 38, 0, update_local_scan_cb, NULL);
        make_btn(sc, L("USB-Stick", "USB stick"), 634, y, 116, 38, 0, update_local_usb_cb, NULL);
        y += 46;
    }
    if (upd_local_msg[0]) {
        make_label(sc, upd_local_msg, 24, y, w, 0, upd_local_ok ? C_GREEN : C_RED, &valeos_font_14);
        y += 24;
    }
    for (int i = 0; i < upd_local_n && i < UI_UPDATE_LOCAL_MAX; i++) {
        const char *fn = strrchr(upd_local_files[i], '/');
        fn = fn ? fn + 1 : upd_local_files[i];
        char lb[420];
        snprintf(lb, sizeof(lb), "%s  -  %.80s", L("Installieren", "Install"), fn);
        lv_obj_t *b = make_btn(sc, lb, 24, y, w < 560 ? w : 560, 36, 0, update_local_install_cb, (void *)(intptr_t)i);
        if (upd_job != 0) lv_obj_set_style_bg_opa(b, LV_OPA_50, 0);
        y += 42;
    }
    y += 12;

    if (upd_confirm && upd_has_newer) {
        char hs[64];
        char q[520];
        if (have_pkgs) {
            int cnt = 0, rs = 0;
            long long total = 0;
            for (int i = 0; i < upd_latest.npkgs; i++) {
                if (!upd_pkg_sel[i]) continue;
                cnt++;
                total += upd_latest.pkgs[i].size;
                if (ui_pkg_type_restart(upd_latest.pkgs[i].type)) rs = 1;
            }
            if (total > 0) {
                char num[32];
                snprintf(num, sizeof(num), "%lld", total);
                human_size(num, hs, sizeof(hs));
            } else snprintf(hs, sizeof(hs), "?");
            snprintf(q, sizeof(q), "%s %s: %d %s (%s)%s", L("Version", "Version"), upd_latest.tag,
                     cnt, cnt == 1 ? L("Paket", "package") : L("Pakete", "packages"), hs,
                     rs ? L(", Neustart noetig", ", restart needed") : L(", ohne Neustart", ", no restart"));
        } else {
            if (upd_latest.asset_size > 0) {
                char num[32];
                snprintf(num, sizeof(num), "%lld", upd_latest.asset_size);
                human_size(num, hs, sizeof(hs));
            } else snprintf(hs, sizeof(hs), "?");
            snprintf(q, sizeof(q), "%s %s (%s, %s) %s", L("Version", "Version"), upd_latest.tag, hs,
                     upd_latest.asset_name[0] ? upd_latest.asset_name : "update", L("installieren?", "install?"));
        }
        make_label(sc, q, 24, y, w, 44, C_TEXT, &valeos_font_16);
        y += 44;
        if (have_pkgs) {
            int rs_sel = 0;
            for (int i = 0; i < upd_latest.npkgs; i++)
                if (upd_pkg_sel[i] && ui_pkg_type_restart(upd_latest.pkgs[i].type)) rs_sel = 1;
            if (rs_sel) {
                make_label(sc, L("Nach dem Neustart: Scheitert der Start, faellt ValeOS automatisch zurueck.",
                                 "After reboot: if the start fails, ValeOS falls back automatically."),
                           24, y, w, 40, C_AMBER, &valeos_font_14);
                y += 42;
            }
        }
        y += 4;
        make_btn(sc, L("Installieren", "Install"), 24, y, 160, 42, 1, update_confirm_yes_cb, NULL);
        make_btn(sc, L("Abbrechen", "Cancel"), 196, y, 140, 42, 0, update_confirm_no_cb, NULL);
        y += 56;
    } else if (upd_job == 2 || upd_job == 3) {
        char ptitle[240];
        if (upd_job == 2) snprintf(ptitle, sizeof(ptitle), "%s", L("Pruefsumme wird geladen ...", "Loading checksum ..."));
        else if (upd_pkg_mode) snprintf(ptitle, sizeof(ptitle), "%s %s %s", L("Lade", "Downloading"), upd_pkg_type, upd_latest.tag);
        else snprintf(ptitle, sizeof(ptitle), "%s %s", L("Lade", "Downloading"), upd_latest.tag);
        make_label(sc, ptitle, 24, y, w, 0, C_TEXT, &valeos_font_16);
        y += 28;
        upd_bar = lv_bar_create(sc);
        lv_obj_set_pos(upd_bar, 24, y);
        lv_obj_set_size(upd_bar, w - 150, 16);
        lv_bar_set_range(upd_bar, 0, 100);
        lv_bar_set_value(upd_bar, 0, LV_ANIM_OFF);
        lv_obj_set_style_radius(upd_bar, 0, 0);
        lv_obj_set_style_bg_color(upd_bar, lv_color_hex(C_PANEL), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(upd_bar, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_border_color(upd_bar, lv_color_hex(C_LINE), LV_PART_MAIN);
        lv_obj_set_style_border_width(upd_bar, 1, LV_PART_MAIN);
        lv_obj_set_style_bg_color(upd_bar, lv_color_hex(C_AMBER), LV_PART_INDICATOR);
        lv_obj_set_style_radius(upd_bar, 0, LV_PART_INDICATOR);
        upd_pct_lbl = make_label(sc, "", 24, y + 22, w - 150, 0, C_MUTED, &valeos_font_14);
        make_btn(sc, L("Abbrechen", "Cancel"), CW - 140, y - 4, 116, 42, 0, update_cancel_cb, NULL);
        y += 58;
        upd_ui_progress();
    } else if (upd_staged_tag[0]) {
        upd_boot_refresh();
        char sb[520];
        snprintf(sb, sizeof(sb), "%s: %s  (%s %s)", L("Bereitgestellt", "Staged"), upd_staged_tag,
                 L("Rueckfall", "Fallback"),
                 upd_boot.previous[0] ? upd_boot.previous : VALEOS_VERSION);
        make_label(sc, sb, 24, y, w, 44, C_GREEN, &valeos_font_16);
        y += 44;
        if (upd_boot_ready) {
            char bl[420];
            snprintf(bl, sizeof(bl), "%s: %s %s. %s: %s.",
                     L("Boot-Ziel", "Boot target"), upd_staged_tag, L("wird beim Neustart aktiv", "becomes active on restart"),
                     L("Alter Stand", "Old system"), upd_boot.previous[0] ? upd_boot.previous : VALEOS_VERSION);
            make_label(sc, bl, 24, y, w, 44, C_TEXT, &valeos_font_16);
            y += 46;
        } else if (upd_boot_err[0]) {
            char eb[420];
            snprintf(eb, sizeof(eb), "%s: %s", L("Nicht bootfaehig", "Not bootable"), upd_boot_err);
            make_label(sc, eb, 24, y, w, 44, C_RED, &valeos_font_16);
            y += 46;
        }
        if (upd_boot_ready) {
            if (upd_restart_confirm) {
                make_label(sc, L("Jetzt neu starten? Die neue Version wird beim Start aktiv; der alte Stand bleibt als Rueckfall.",
                                 "Restart now? The new version becomes active at boot; the old system stays as fallback."),
                           24, y, w, 44, C_TEXT, &valeos_font_16);
                y += 48;
                restart_btn = make_btn(sc, L("Neu starten", "Restart"), 24, y, 160, 42, 1, update_restart_yes_cb, NULL);
                make_btn(sc, L("Abbrechen", "Cancel"), 196, y, 140, 42, 0, update_restart_no_cb, NULL);
                y += 56;
            } else {
                restart_btn = make_btn(sc, L("Jetzt neu starten", "Restart now"), 24, y, 200, 42, 1, update_restart_click_cb, NULL);
                y += 56;
            }
        }
    }
    if (upd_job == 0) {
        upd_boot_refresh();
        char fb_label[240] = "";
        if (upd_boot.pending[0]) {
            const char *old = upd_boot.active[0] ? upd_boot.active : VALEOS_VERSION;
            snprintf(fb_label, sizeof(fb_label), "%s: %s %s", L("Rueckfall", "Fallback"), old, L("starten", "boot"));
        } else if (upd_boot.previous[0] && strcmp(upd_boot.previous, upd_boot.active) != 0) {
            snprintf(fb_label, sizeof(fb_label), "%s %s", L("Rueckfall auf", "Fallback to"), upd_boot.previous);
        }
        if (fb_label[0]) {
            make_btn(sc, fb_label, 24, y, 320, 42, 0, update_rollback_cb, NULL);
            y += 56;
        }
    }
    {
        UiPkgInstalled ins[UI_PKG_MAX];
        int n = ui_pkg_state_load(upd_data_dir, ins, UI_PKG_MAX);
        if (n > 0) {
            int pkg_pending = 0;
            make_label(sc, L("Installierte Pakete:", "Installed packages:"), 24, y, w, 0, C_MUTED, &valeos_font_14);
            y += 24;
            for (int i = 0; i < n; i++) {
                const char *sl = !strcmp(ins[i].status, "pending") ? L("Neustart noetig", "restart needed") :
                                 !strcmp(ins[i].status, "rolled_back") ? L("Rueckfall", "rolled back") :
                                 L("aktiv", "active");
                uint32_t col = !strcmp(ins[i].status, "pending") ? C_AMBER :
                               !strcmp(ins[i].status, "rolled_back") ? C_RED : C_GREEN;
                if (!strcmp(ins[i].status, "pending")) pkg_pending = 1;
                char line[200];
                snprintf(line, sizeof(line), "%s %s: %s", ins[i].type, ins[i].version, sl);
                make_label(sc, line, 24, y, w, 0, col, &valeos_font_16);
                y += 24;
            }
            y += 4;
            if (pkg_pending && upd_job == 0) {
                if (upd_restart_confirm) {
                    make_label(sc, L("Jetzt neu starten? Die neue Version wird beim Start aktiv; der alte Stand bleibt als Rueckfall.",
                                     "Restart now? The new version becomes active at boot; the old system stays as fallback."),
                               24, y, w, 44, C_TEXT, &valeos_font_16);
                    y += 48;
                    restart_btn = make_btn(sc, L("Neu starten", "Restart"), 24, y, 160, 42, 1, update_restart_yes_cb, NULL);
                    make_btn(sc, L("Abbrechen", "Cancel"), 196, y, 140, 42, 0, update_restart_no_cb, NULL);
                    y += 56;
                } else {
                    restart_btn = make_btn(sc, L("Jetzt neu starten", "Restart now"), 24, y, 200, 42, 1,
                                           update_restart_click_cb, NULL);
                    y += 56;
                }
            }
        }
    }
    make_label(sc, L("Updates kommen als Pakete direkt von GitHub; Nutzerdaten bleiben unberuehrt.\n"
                     "Automatische Pruefung: hoechstens einmal pro Tag, nur mit Haekchen;\n"
                     "ohne Haekchen fragt Check now von Hand.",
                     "Updates come as packages directly from GitHub; user data is never touched.\n"
                     "Automatic check: at most once a day, only when enabled;\n"
                     "without it, Check now asks by hand."),
               24, y + 8, w, 0, C_MUTED, &valeos_font_14);
    if (restart_btn) {
        lv_obj_update_layout(sc);
        lv_obj_scroll_to_view(restart_btn, LV_ANIM_OFF);
    }
}

static void update_open(void) {
    if (lock_is_active()) return;
    top_panels_close();
    if (!wm.w[WIN_UPDATE].exists) create_window(WIN_UPDATE);
    focus_window(WIN_UPDATE);
    render_window(WIN_UPDATE);
    fprintf(stderr, "valeos: update window open\n");
    fflush(stderr);
    update_chrome();
}
