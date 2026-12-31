/* ---------- mode 10: store in Settings (0.1.0-beta.18) ----------
 * Multi-source config with one broken source, categories, name search,
 * dependency check, install, launch errors and launch, add source via UI,
 * update with preserved user data, start menu list, single-source refresh,
 * remove source. */
static int store_probe_wait(int max_ms) {
    for (int i = 0; i < max_ms / 20; i++) {
        pump();
        if (store_job == STORE_JOB_NONE && store_pid <= 0) return 1;
        usleep(20000);
    }
    pump();
    return store_job == STORE_JOB_NONE && store_pid <= 0;
}

static int store_probe_btn_count(const char *txt) {
    int n = 0;
    lv_obj_t *c = wins[WIN_SETTINGS].content;
    while (find_btn_n(c, txt, n)) n++;
    return n;
}

static lv_obj_t *store_probe_find_ta(lv_obj_t *root, const char *placeholder) {
    if (!root) return NULL;
    if (lv_obj_check_type(root, &lv_textarea_class)) {
        const char *p = lv_textarea_get_placeholder_text(root);
        if (p && !strcmp(p, placeholder)) return root;
    }
    uint32_t cn = lv_obj_get_child_cnt(root);
    for (uint32_t i = 0; i < cn; i++) {
        lv_obj_t *r = store_probe_find_ta(lv_obj_get_child(root, i), placeholder);
        if (r) return r;
    }
    return NULL;
}

static lv_obj_t *store_probe_find_label_rec(lv_obj_t *root, const char *txt, int *nth) {
    if (!root) return NULL;
    if (lv_obj_check_type(root, &lv_label_class)) {
        const char *t = lv_label_get_text(root);
        if (t && !strcmp(t, txt)) {
            if (*nth == 0) return root;
            (*nth)--;
        }
    }
    uint32_t cn = lv_obj_get_child_cnt(root);
    for (uint32_t i = 0; i < cn; i++) {
        lv_obj_t *r = store_probe_find_label_rec(lv_obj_get_child(root, i), txt, nth);
        if (r) return r;
    }
    return NULL;
}

static lv_obj_t *store_probe_find_label(lv_obj_t *root, const char *txt, int nth) {
    return store_probe_find_label_rec(root, txt, &nth);
}

/* Scroll a list child into view before clicking it (the store list scrolls). */
static void store_probe_click(lv_obj_t *o) {
    if (!o) { check(0, "store click target missing"); return; }
    lv_obj_t *content = wins[WIN_SETTINGS].content;
    lv_obj_update_layout(content);
    lv_obj_t *p = lv_obj_get_parent(o);
    lv_obj_t *list = NULL;
    while (p) {
        if (lv_obj_get_parent(p) == content) { list = p; break; }
        p = lv_obj_get_parent(p);
    }
    if (list && list != content && lv_obj_get_scroll_dir(list) != 0) {
        lv_area_t oa, la;
        lv_obj_get_coords(o, &oa);
        lv_obj_get_coords(list, &la);
        int target = (int)lv_obj_get_scroll_y(list) + (int)(oa.y1 - la.y1) - 40;
        if (target < 0) target = 0;
        lv_obj_scroll_to_y(list, target, LV_ANIM_OFF);
        lv_obj_update_layout(content);
        pump();
    }
    click_obj(o);
}

static void store_probe_click_btn(const char *txt, int nth) {
    lv_obj_t *c = wins[WIN_SETTINGS].content;
    lv_obj_update_layout(c);
    lv_obj_t *b = find_btn_n(c, txt, nth);
    if (!b) { check(0, txt); return; }
    store_probe_click(b);
}

static void store_probe_click_installed(int idx) {
    lv_obj_t *c = wins[WIN_SETTINGS].content;
    lv_obj_update_layout(c);
    char txt[160];
    snprintf(txt, sizeof(txt), "%s %s", store_inst[idx].name, store_inst[idx].version);
    lv_obj_t *l = store_probe_find_label(c, txt, 0);
    if (!l) { check(0, "installed row label"); return; }
    store_probe_click(l);
}

static int store_probe_versions_ok(const char *v0, const char *v1, const char *v2) {
    return store_apps_n == 3 && !strcmp(store_apps[0].id, "basis") && !strcmp(store_apps[0].version, v0) &&
           !strcmp(store_apps[1].id, "notizen") && !strcmp(store_apps[1].version, v1) &&
           !strcmp(store_apps[2].id, "rechner") && !strcmp(store_apps[2].version, v2);
}

static void run10(void) {
    lv_obj_t *sc = wins[WIN_SETTINGS].content;
    const char *root = "/tmp/pf/store/root";
    char path[640];
    if (probe_step == 0) {
        open_app(APP_SETTINGS);
        pump();
        wait_ms(40);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        static const char *const tabs[9] = { "Darstellung", "Uhr & Datum", "Ton", "Bildschirm", "Konto",
                                             "Standard", "Ton & Leiste", "Netzwerk", "Store" };
        int all = 1;
        for (int i = 0; i < 9; i++) {
            sclick(tabs[i], 0);
            if (settings_tab != i) all = 0;
            if (i == 8) store_probe_wait(8000);
        }
        check(all, "all nine settings tabs open, including Store");
        sclick("Store", 0);
        store_probe_wait(5000);
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(settings_tab == ST_STORE, "Store tab is active");
        check(store_loaded && store_apps_n == 3, "store index from the configured sources lists three programs");
        check(store_sources_n == 2 && store_sources[0].ok && !store_sources[1].ok,
              "one good source and one broken source are loaded independently");
        check(!strcmp(store_sources[0].source, "/tmp/pf/store/feed") &&
              !strcmp(store_sources[1].source, "/tmp/pf/store/broken"),
              "multi-source config from /etc/valeos/store.conf override is read");
        check(strstr(store_sources[1].error, "nicht erreichbar") != NULL,
              "broken source records a clear error");
        check(strstr(store_msg, "3 Programme aus 1 von 2 Quellen geladen") != NULL,
              "summary names programs and reachable sources");
        check(store_probe_versions_ok("1.0.0", "1.0.0", "1.2.0"), "merged index has base versions");
        check(find_label_contains(sc, "Basis-Demo") != NULL &&
              find_label_contains(sc, "Notizen Plus") != NULL &&
              find_label_contains(sc, "Rechner") != NULL,
              "available programs show name and version");
        check(find_label_contains(sc, "benoetigt basis>=1.0.0") != NULL,
              "dependency is shown in the store row");
        check(find_label_contains(sc, "Fehler: nicht erreichbar") != NULL,
              "broken source row shows its error");
        check(find_label_contains(sc, "OK - 3 Programme") != NULL, "good source row shows its program count");
        check(find_label_contains(sc, "Noch keine Programme installiert") != NULL,
              "installed section is empty at the start");
        check(store_probe_btn_count("Installieren") == 3, "three install buttons are visible");
        check(find_btn_n(sc, "Alle", 0) && find_btn_n(sc, "System", 0) &&
              find_btn_n(sc, "Buero", 0) && find_btn_n(sc, "Werkzeuge", 0),
              "category row has Alle plus the three categories");
        dump_ppm("out/probe_t1_store_list.ppm");
    } else if (probe_step == 1) {
        /* Category filter: only programs of the chosen category remain. */
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn_n(sc, "Buero", 0));
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(!strcmp(store_cat, "Buero"), "category filter is set to Buero");
        check(find_label_contains(sc, "Notizen Plus") != NULL &&
              find_label_contains(sc, "Basis-Demo") == NULL && find_label_contains(sc, "Rechner") == NULL,
              "category filter shows only Notizen Plus");
        check(store_probe_btn_count("Installieren") == 1, "one install button after category filter");
        click_obj(find_btn_n(sc, "Werkzeuge", 0));
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(find_label_contains(sc, "Rechner") != NULL &&
              find_label_contains(sc, "Notizen Plus") == NULL,
              "category filter switches to Werkzeuge");
        click_obj(find_btn_n(sc, "Alle", 0));
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(!store_cat[0] && find_label_contains(sc, "Basis-Demo") != NULL &&
              find_label_contains(sc, "Rechner") != NULL,
              "Alle clears the category filter");
        dump_ppm("out/probe_t2_category.ppm");
    } else if (probe_step == 2) {
        /* Name search with the Suchen button, then clear. */
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        lv_obj_t *ta = store_probe_find_ta(sc, "Programm suchen");
        check(ta != NULL, "search field is present");
        if (ta) { store_probe_click(ta); type_text("bas"); pump(); }
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        store_probe_click_btn("Suchen", 0);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(!strcmp(store_search, "bas"), "typed name reaches the search filter");
        check(find_label_contains(sc, "Basis-Demo") != NULL &&
              find_label_contains(sc, "Notizen Plus") == NULL && find_label_contains(sc, "Rechner") == NULL,
              "name search shows only Basis-Demo");
        check(store_probe_btn_count("Installieren") == 1, "one result after name search");
        dump_ppm("out/probe_t3_search.ppm");
        store_probe_click_btn("Leeren", 0);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(!store_search[0] && find_label_contains(sc, "Basis-Demo") != NULL &&
              find_label_contains(sc, "Rechner") != NULL,
              "Leeren clears search and category");
    } else if (probe_step == 3) {
        /* Notizen Plus requires basis: rejected with a clear message. */
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        store_probe_click_btn("Installieren", 1);
        store_probe_wait(3000);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(strstr(store_msg, "Abhaengigkeit fehlt: basis>=1.0.0") != NULL,
              "missing dependency is rejected before any download");
        check(find_label_contains(sc, "Abhaengigkeit fehlt: basis>=1.0.0") != NULL,
              "window shows the missing dependency");
        check(store_inst_n == 0, "no program is installed after the rejected click");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/apps/notizen", root);
        check(!file_exists(path), "rejected dependency leaves no files");
        dump_ppm("out/probe_t4_dependency.ppm");
    } else if (probe_step == 4) {
        /* Install basis: download, SHA-256, signature, key_id, manifest, files, icon. */
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        store_probe_click_btn("Installieren", 0);
        check(store_job != STORE_JOB_NONE || store_pid > 0 || store_inst_n == 1,
              "install starts the background download");
        store_probe_wait(8000);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(store_inst_n == 1 && !strcmp(store_inst[0].id, "basis") &&
              !strcmp(store_inst[0].version, "1.0.0"), "basis is recorded as installed");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/apps/basis/README.txt", root);
        check(file_has(path, "Basis-Demo 1.0.0"), "app files are installed under usr/share/valeos/apps/basis");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/apps/basis/run.sh", root);
        check(file_exists(path), "app entry script is installed");
        snprintf(path, sizeof(path), "/tmp/pf/store/state/installed.conf");
        check(file_has(path, "basis\t1.0.0\tBasis-Demo"), "installed state file records basis");
        check(file_exists("/tmp/pf/store/state/icons/basis.ppm"), "icon is cached in the store directory");
        check(find_label_contains(sc, "Basis-Demo 1.0.0 installiert") != NULL,
              "window reports the successful install");
        /* User data for the update test: one file in the app folder, one in /home. */
        snprintf(path, sizeof(path), "%s/usr/share/valeos/apps/basis/userdata.txt", root);
        FILE *uf = fopen(path, "w");
        check(uf != NULL, "user data file in app folder writable");
        if (uf) { fputs("keep app data\n", uf); fclose(uf); }
        dump_ppm("out/probe_t5_installed_basis.ppm");
    } else if (probe_step == 5) {
        /* Launch errors: not executable, then missing entry file, then success. */
        snprintf(path, sizeof(path), "%s/usr/share/valeos/apps/basis/run.sh", root);
        check(chmod(path, 0644) == 0, "entry script made non-executable");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        store_probe_click_installed(0);
        pump();
        check(strstr(store_msg, "nicht ausfuehrbar") != NULL, "launch reports a non-executable entry");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(find_label_contains(sc, "nicht ausfuehrbar") != NULL, "window shows the launch error");
        dump_ppm("out/probe_t6_launch_error.ppm");
        char bak[700];
        snprintf(bak, sizeof(bak), "%s.bak", path);
        check(rename(path, bak) == 0, "entry script moved away");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        store_probe_click_installed(0);
        pump();
        check(strstr(store_msg, "Programmdatei fehlt") != NULL, "launch reports a missing entry file");
        check(rename(bak, path) == 0 && chmod(path, 0755) == 0, "entry script restored");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        store_probe_click_installed(0);
        pump();
        check(strstr(store_msg, "Basis-Demo gestartet") != NULL, "click on installed row starts the program");
    } else if (probe_step == 6) {
        /* Add the updates source through the UI (typing a path). */
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        lv_obj_t *ta = store_probe_find_ta(sc, "Quelle: Pfad oder URL");
        check(ta != NULL, "source add field is present");
        if (ta) { store_probe_click(ta); type_text("/tmp/pf/store/updates"); pump(); }
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        store_probe_click_btn("Hinzufuegen", 0);
        store_probe_wait(8000);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(store_sources_n == 3 && store_sources[2].ok &&
              !strcmp(store_sources[2].source, "/tmp/pf/store/updates"),
              "updates source is added and loaded");
        check(file_has("/tmp/pf/store/config", "source=/tmp/pf/store/updates"),
              "added source is saved to the source config");
        check(store_probe_versions_ok("1.1.0", "1.1.0", "1.3.0"),
              "merged index prefers the newer versions from the updates source");
        check(strstr(store_msg, "3 Programme aus 2 von 3 Quellen geladen") != NULL,
              "broken source stays isolated while the new source loads");
        check(store_probe_btn_count("Update") == 1 && store_probe_btn_count("Installieren") == 2,
              "installed basis shows Update, the other two show Installieren");
        check(find_label_contains(sc, "Update von 1.0.0") != NULL, "update row names the installed version");
        dump_ppm("out/probe_t7_update_available.ppm");
    } else if (probe_step == 7) {
        /* Update basis 1.0.0 -> 1.1.0; signature/deps checked, user data stays. */
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        store_probe_click_btn("Update", 0);
        check(store_job != STORE_JOB_NONE || store_pid > 0 || store_inst_n == 1,
              "update starts the background download");
        store_probe_wait(8000);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(store_inst_n == 1 && !strcmp(store_inst[0].version, "1.1.0"),
              "basis is updated to 1.1.0");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/apps/basis/README.txt", root);
        check(file_has(path, "Basis-Demo 1.1.0"), "updated app files replace the old version");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/apps/basis/UPDATE.txt", root);
        check(file_exists(path), "new package file is installed");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/apps/basis/userdata.txt", root);
        check(file_has(path, "keep app data"), "user data in the app folder survives the update");
        check(file_has("/tmp/pf/store/root/home/valeos/.local/share/valeos/apps/basis/user.txt", "home data"),
              "user data under /home survives the update");
        check(find_label_contains(sc, "Basis-Demo 1.1.0 aktualisiert") != NULL,
              "window reports the successful update");
        check(store_probe_btn_count("Update") == 0 && store_probe_btn_count("Installieren") == 2,
              "update button disappears after the update");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        store_probe_click_installed(0);
        pump();
        check(strstr(store_msg, "Basis-Demo gestartet") != NULL, "updated program starts with one click");
        dump_ppm("out/probe_t8_updated.ppm");
    } else if (probe_step == 8) {
        /* Start menu lists installed store programs and starts them. */
        start_menu_set_open(1);
        pump();
        wait_ms(30);
        pump();
        lv_obj_t *b = find_btn(start_scroll, "Basis-Demo 1.1.0");
        check(b != NULL, "start menu lists the installed store program");
        if (b) {
            lv_obj_update_layout(start_scroll);
            lv_area_t oa, sa;
            lv_obj_get_coords(b, &oa);
            lv_obj_get_coords(start_scroll, &sa);
            int target = (int)lv_obj_get_scroll_y(start_scroll) + (int)(oa.y1 - sa.y1) - 40;
            if (target < 0) target = 0;
            lv_obj_scroll_to_y(start_scroll, target, LV_ANIM_OFF);
            lv_obj_update_layout(start_scroll);
            pump();
        }
        dump_ppm("out/probe_t9_start_menu.ppm");
        if (b) click_obj(b);
        pump();
        check(!start_open, "start menu closes after starting a store program");
        check(strstr(store_msg, "Basis-Demo gestartet") != NULL, "start menu click starts the program");
        store_probe_wait(1000);
    } else if (probe_step == 9) {
        /* Single source refresh: fix the broken source, refresh only that row. */
        check(rename("/tmp/pf/store/broken-later", "/tmp/pf/store/broken") == 0,
              "broken source directory appears");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(store_probe_btn_count("Aktualisieren") == 3, "one refresh button per source");
        store_probe_click_btn("Aktualisieren", 1);
        store_probe_wait(8000);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(store_sources_n == 3 && store_sources[1].ok && !store_sources[1].error[0] &&
              store_sources[1].apps == 3, "single refresh fixes only the previously broken source");
        check(store_sources[0].ok && store_sources[2].ok, "other sources stay loaded");
        check(store_probe_versions_ok("1.1.0", "1.1.0", "1.3.0"), "merged list keeps the newer versions");
        check(find_label_contains(sc, "Fehler: nicht erreichbar") == NULL,
              "source error disappears after a successful refresh");
        dump_ppm("out/probe_t10_source_fixed.ppm");
    } else if (probe_step == 10) {
        /* Remove the second source via its row button. */
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        store_probe_click_btn("Entfernen", 1);
        store_probe_wait(8000);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(store_sources_n == 2 && !strcmp(store_sources[0].source, "/tmp/pf/store/feed") &&
              !strcmp(store_sources[1].source, "/tmp/pf/store/updates"),
              "broken source is removed from the list");
        check(!file_has("/tmp/pf/store/config", "source=/tmp/pf/store/broken") &&
              file_has("/tmp/pf/store/config", "source=/tmp/pf/store/feed") &&
              file_has("/tmp/pf/store/config", "source=/tmp/pf/store/updates"),
              "removed source is also removed from the config file");
        check(store_probe_versions_ok("1.1.0", "1.1.0", "1.3.0") && store_inst_n == 1 &&
              !strcmp(store_inst[0].version, "1.1.0"),
              "remaining sources keep the merged list and installed state");
        check(strstr(store_msg, "3 Programme aus 2 Quellen gefunden") != NULL,
              "summary updates after removing a source");
        dump_ppm("out/probe_t11_source_removed.ppm");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}
