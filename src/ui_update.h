/* Pure update logic for ValeOS: semver, release feed parsing, SHA-256.
 * Shared by the shell and host unit tests; no LVGL or network calls here. */
#ifndef VALEOS_UI_UPDATE_H
#define VALEOS_UI_UPDATE_H

#include <stddef.h>

#define UI_UPD_CHANNEL_STABLE 0
#define UI_UPD_CHANNEL_BETA 1
#define UI_UPD_INTERVAL_SEC (24LL * 60LL * 60LL)

typedef struct {
    int major, minor, patch;
    char pre[64];   /* pre-release identifiers without the leading '-' */
    int valid;
} UiVersion;

/* Parse a tag like "v0.1.0-beta.14" or "1.2.3". A leading v/V and build
 * metadata (+...) are ignored. Returns 1 on success, 0 on bad input. */
int ui_version_parse(const char *tag, UiVersion *out);

/* Semver comparison: <0, 0, >0. Build metadata is ignored; pre-release
 * order follows semver (numeric identifiers numeric, numeric < text, a
 * version without pre-release is newer than one with it). */
int ui_version_cmp(const UiVersion *a, const UiVersion *b);

/* 1 when a release with this prerelease flag is allowed on the channel. */
int ui_update_channel_allows(int prerelease, int channel);

#define UI_UPD_MAX_PKGS 8
typedef struct {
    char type[16];
    char name[160];
    char url[700];
    char sha_name[160];
    char sha_url[700];
    long long size;
    int has_sha;
} UiPkgAsset;

typedef struct {
    char tag[48];
    char name[160];
    char published[40];
    char url[400];
    char notes[1024];
    int prerelease;
    int has_asset;
    char asset_name[160];
    char asset_url[700];
    long long asset_size;
    int has_sha;
    char sha_name[160];
    char sha_url[700];
    /* Update packages (.vpkg assets) carried by this release. */
    int npkgs;
    UiPkgAsset pkgs[UI_UPD_MAX_PKGS];
} UiRelease;

/* Pick the newest allowed release from a GitHub releases JSON array that is
 * newer than current. Pre-releases are skipped on the stable channel. Drafts
 * are skipped. out is filled with the chosen release (including its asset and
 * optional .sha256 asset). Returns 1 if a newer release was found, 0 for no
 * newer release, -1 for NULL input or unreadable JSON. */
int ui_update_pick_release(const char *json, const char *current, int channel, UiRelease *out);

/* Copy release notes into out, normalising CR/LF, collapsing extra blank
 * lines and cutting at n-4 bytes (UTF-8 safe) with "...". */
void ui_update_notes_excerpt(const char *text, char *out, size_t n);

/* 1 when a check is due: last_check <= 0 or now - last_check >= interval.
 * A timestamp in the future counts as due so clock jumps cannot block checks. */
int ui_update_due(long long last_check, long long now, long long interval);

/* SHA-256 of a file as lowercase hex (65 bytes). Returns 0 on success. */
int ui_sha256_file(const char *path, char out[65]);
int ui_sha256_buffer(const void *data, size_t len, char out[65]);

/* Extract the first 64 hex digit token from a checksum text ("<hex>  name"
 * or "SHA256 (<name>) = <hex>"). Lowercased. Returns 1 on success. */
int ui_update_parse_sha(const char *text, char out[65]);

#define UI_UPDATE_LOCAL_MAX 8
#define UI_UPDATE_LOCAL_PATH 760
/* List .vpkg files in a local folder or USB mount (no network, no install).
 * Entries are sorted by name and written as full paths. total (optional)
 * receives the number of matching .vpkg files (may be larger than max).
 * Returns 0 on success, -1 with a German message in err when unreadable. */
int ui_update_local_scan(const char *dir, char out[][UI_UPDATE_LOCAL_PATH], int max,
                         int *total, char *err, size_t errn);

#endif
