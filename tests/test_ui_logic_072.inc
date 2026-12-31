/* Point 15 (0.1.0-beta.20): local update source scans a folder or USB mount
 * for .vpkg files without any network access. */
{
    char dir[192], cmd[2400];
    snprintf(dir, sizeof(dir), "/tmp/valeos-local-upd-%d", (int)getpid());
    snprintf(cmd, sizeof(cmd),
             "rm -rf '%s' && mkdir -p '%s/sub.vpkg' && "
             "printf x > '%s/valeos-1.0-qol.vpkg' && printf x > '%s/valeos-1.0-system.vpkg' && "
             "printf x > '%s/readme.txt' && printf x > '%s/other.vpkg.sig'",
             dir, dir, dir, dir, dir, dir);
    CHECK(system(cmd) == 0);
    char out[UI_UPDATE_LOCAL_MAX][UI_UPDATE_LOCAL_PATH];
    char err[160] = "";
    int total = 0;
    CHECK(ui_update_local_scan(dir, out, UI_UPDATE_LOCAL_MAX, &total, err, sizeof(err)) == 0);
    CHECK(total == 2);
    /* Directory order is filesystem dependent; both packages must be present. */
    CHECK((strstr(out[0], "valeos-1.0-qol.vpkg") != NULL && strstr(out[1], "valeos-1.0-system.vpkg") != NULL) ||
          (strstr(out[1], "valeos-1.0-qol.vpkg") != NULL && strstr(out[0], "valeos-1.0-system.vpkg") != NULL));
    /* max smaller than total still reports the full count and fills max rows. */
    char one[1][UI_UPDATE_LOCAL_PATH];
    total = 0;
    CHECK(ui_update_local_scan(dir, one, 1, &total, err, sizeof(err)) == 0 && total == 2);
    CHECK(strstr(one[0], "valeos-1.0-qol.vpkg") != NULL || strstr(one[0], "valeos-1.0-system.vpkg") != NULL);
    /* Empty folder is valid and yields zero entries. */
    char empty[256];
    snprintf(empty, sizeof(empty), "%s/empty", dir);
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", empty);
    CHECK(system(cmd) == 0);
    total = -1;
    CHECK(ui_update_local_scan(empty, out, UI_UPDATE_LOCAL_MAX, &total, err, sizeof(err)) == 0 && total == 0);
    /* Missing or empty path gives a clear German error. */
    err[0] = 0;
    CHECK(ui_update_local_scan("/tmp/valeos-does-not-exist-xyz", out, UI_UPDATE_LOCAL_MAX, &total, err, sizeof(err)) != 0);
    CHECK(strstr(err, "nicht lesbar") != NULL);
    err[0] = 0;
    CHECK(ui_update_local_scan("", out, UI_UPDATE_LOCAL_MAX, &total, err, sizeof(err)) != 0);
    CHECK(strstr(err, "Ordner angeben") != NULL);
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir);
    CHECK(system(cmd) == 0);
}
