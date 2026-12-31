/* ---------- mode 10: local store in Settings (0.1.0-beta.18) ---------- */
static int store_probe_wait(int max_ms) {
    for (int i = 0; i < max_ms / 20; i++) {
        pump();
        if (store_job == STORE_JOB_NONE && store_pid <= 0) return 1;
        usleep(20000);
    }
    pump();
    return store_job == STORE_JOB_NONE && store_pid <= 0;
}

static void store_probe_config(const char *source) {
    FILE *f = fopen("/tmp/pf/store/config", "w");
    if (!f) { check(0, "store config writable"); return; }
    fprintf(f, "# ValeOS store source\nsource=%s\n", source);
    fclose(f);
}

static int store_probe_btn_count(const char *txt) {
    int n = 0;
    lv_obj_t *c = wins[WIN_SETTINGS].content;
    while (find_btn_n(c, txt, n)) n++;
    return n;
}

static void run10(void) {
    lv_obj_t *sc = wins[WIN_SETTINGS].content;
    const char *root = "/tmp/pf/store/root";
    char path[512];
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
            if (i == 8) {
                /* Store tab auto-loads the index; wait for the job to finish. */
                store_probe_wait(8000);
            }
        }
        check(all, "all nine settings tabs open, including Store");
        sclick("Store", 0);
        store_probe_wait(5000);
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(settings_tab == ST_STORE, "Store tab is active");
        check(store_loaded && store_apps_n == 3, "store index from the configured source lists three programs");
        check(!strcmp(store_source_shown, "/tmp/pf/store/feed"), "store source comes from /etc/valeos/store.conf override");
        check(find_label_contains(sc, "Basis-Demo") != NULL &&
              find_label_contains(sc, "Notizen Plus") != NULL &&
              find_label_contains(sc, "Rechner") != NULL,
              "available programs show name and version");
        check(find_label_contains(sc, "benoetigt basis>=1.0.0") != NULL,
              "dependency is shown in the store row");
        check(find_label_contains(sc, "Quelle: /tmp/pf/store/feed") != NULL, "store source is shown");
        check(find_label_contains(sc, "3 Programme im Store gefunden") != NULL, "store status names the program count");
        check(store_probe_btn_count("Installieren") == 3, "three install buttons are visible");
        check(find_label_contains(sc, "Noch keine Programme installiert") != NULL,
              "installed section is empty at the start");
        dump_ppm("out/probe_t1_store_list.ppm");
    } else if (probe_step == 1) {
        /* Notizen Plus requires basis: rejected with a clear message. */
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn_n(sc, "Installieren", 1));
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
        dump_ppm("out/probe_t2_dependency.ppm");
    } else if (probe_step == 2) {
        /* Install basis: download, SHA-256, signature, key_id, manifest, files, icon. */
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn_n(sc, "Installieren", 0));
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
        check(find_btn_n(sc, "Entfernen", 0) != NULL, "installed row has a remove button");
        dump_ppm("out/probe_t3_installed_basis.ppm");
    } else if (probe_step == 3) {
        /* Now Notizen Plus installs: the dependency is satisfied. */
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(store_probe_btn_count("Installieren") == 2,
              "installed basis row shows its state instead of an install button");
        click_obj(find_btn_n(sc, "Installieren", 0));
        store_probe_wait(8000);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(store_inst_n == 2 && !strcmp(store_inst[1].id, "notizen"),
              "notizen installs once its dependency is present");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/apps/notizen/README.txt", root);
        check(file_has(path, "Notizen Plus 1.0.0"), "notizen files are installed");
        check(file_exists("/tmp/pf/store/state/icons/notizen.ppm"), "notizen icon is cached");
        check(store_probe_btn_count("Entfernen") == 2, "both installed programs have remove buttons");
        dump_ppm("out/probe_t4_installed_two.ppm");
    } else if (probe_step == 4) {
        /* Removing basis while notizen depends on it must fail. */
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn_n(sc, "Entfernen", 0));
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(strstr(store_msg, "benoetigt von: notizen") != NULL,
              "required dependency cannot be removed");
        check(find_label_contains(sc, "benoetigt von: notizen") != NULL,
              "window explains why the remove failed");
        check(store_inst_n == 2, "state keeps both programs");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/apps/basis/README.txt", root);
        check(file_exists(path), "basis files stay on disk");
        dump_ppm("out/probe_t5_remove_blocked.ppm");
    } else if (probe_step == 5) {
        /* Remove notizen, then basis. */
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn_n(sc, "Entfernen", 1));
        pump();
        check(store_inst_n == 1 && !strcmp(store_inst[0].id, "basis"), "notizen is removed first");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/apps/notizen", root);
        check(!file_exists(path), "notizen files are removed");
        check(!file_exists("/tmp/pf/store/state/icons/notizen.ppm"), "notizen icon is removed");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn_n(sc, "Entfernen", 0));
        pump();
        check(store_inst_n == 0, "basis is removed after notizen");
        snprintf(path, sizeof(path), "%s/usr/share/valeos/apps/basis", root);
        check(!file_exists(path), "basis files are removed");
        check(!file_exists("/tmp/pf/store/state/icons/basis.ppm"), "basis icon is removed");
        snprintf(path, sizeof(path), "/tmp/pf/store/state/installed.conf");
        check(!file_has(path, "basis") && !file_has(path, "notizen"), "state file is empty again");
        dump_ppm("out/probe_t6_removed.ppm");
    } else if (probe_step == 6) {
        /* Configurable source: a broken source shows an error, a fixed one reloads. */
        store_probe_config("/tmp/pf/store/missing");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn_n(sc, "Aktualisieren", 0));
        store_probe_wait(5000);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(strstr(store_msg, "nicht erreichbar") != NULL, "broken store source reports an error");
        check(find_label_contains(sc, "Store-Quelle nicht erreichbar") != NULL,
              "window shows the source error");
        dump_ppm("out/probe_t7_source_error.ppm");
        store_probe_config("/tmp/pf/store/feed");
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        click_obj(find_btn_n(sc, "Aktualisieren", 0));
        store_probe_wait(5000);
        pump();
        sc = wins[WIN_SETTINGS].content;
        lv_obj_update_layout(sc);
        check(store_apps_n == 3 && find_label_contains(sc, "3 Programme im Store gefunden") != NULL,
              "fixed source reloads the three programs");
        dump_ppm("out/probe_t8_source_ok.ppm");
    } else {
        finish();
        return;
    }
    probe_step++;
    next_at = now_s() + 0.16;
}
