/* Pure boot-slot logic for ValeOS updates: activation, start marker, automatic
 * fallback and manual rollback. Shared by the shell, the initramfs helper
 * (valeos-boot) and host unit tests; no LVGL and no network calls here. */
#ifndef VALEOS_UI_BOOT_H
#define VALEOS_UI_BOOT_H

#include <stddef.h>

#define UI_BOOT_MAX_TAG 48
#define UI_BOOT_ACTIVE 0
#define UI_BOOT_TRYING 1
#define UI_BOOT_COMMITTED 2
#define UI_BOOT_ROLLED_BACK 3

typedef struct {
    char active[UI_BOOT_MAX_TAG];
    char previous[UI_BOOT_MAX_TAG];
    char pending[UI_BOOT_MAX_TAG];
    int tries;
    char rolled_back[UI_BOOT_MAX_TAG];
    char root[160];
} UiBootState;

/* Choose the boot-state directory: $VALEOS_BOOT_DIR, else the first writable
 * of /boot/valeos, /run/valeos/boot, /tmp/valeos-boot. Returns 0 on success. */
int ui_boot_dir_default(char *out, size_t n);

/* GRUB fragment path: $VALEOS_BOOT_GRUB, else /boot/grub/valeos-update.cfg
 * when the boot dir is the system one, else <dir>/grub-valeos.cfg. */
void ui_boot_grub_path(const char *dir, char *out, size_t n);

/* Root UUID for GRUB entries: $VALEOS_BOOT_ROOT, else valeos.root= from
 * /proc/cmdline. Empty when unknown. */
void ui_boot_root_default(char *out, size_t n);

/* Load/save boot.conf. load fills defaults for a missing file and returns 0
 * when loaded or -1 when no file existed yet. */
int ui_boot_load(const char *dir, UiBootState *st);
int ui_boot_save(const char *dir, const UiBootState *st);

/* Write the GRUB menu fragment with an explicit entry for the pending/active
 * slot and a manual fallback entry for the old system. Returns 0 on success. */
int ui_boot_write_grub(const char *dir, const UiBootState *st, const char *grub_path,
                       const char *running);

/* Activate a staged update as the next boot target. The asset must end in
 * .squashfs/.sqfs and match expected_sha (64 hex digits). The old state stays
 * active and becomes the fallback. Returns:
 *   0 activated, 1 already active, 2 already pending,
 *  -1 error (err holds the reason; nothing was changed). */
int ui_boot_activate(const char *dir, const char *grub_path, const char *tag,
                     const char *asset, const char *expected_sha,
                     const char *running, const char *root,
                     char *err, size_t errn);

/* Activate a system update package as pending boot slot: copy kernel and
 * initramfs into <dir>/slots/<tag>/ (vmlinuz-lts, initramfs.img), keep the old
 * active version as fallback, write boot.conf and the Update/Rueckfall GRUB
 * entries. No start marker is written here; the shell writes it after a
 * successful start. Returns 0 activated, 2 already pending, -1 error. */
int ui_boot_activate_pkg(const char *dir, const char *grub_path, const char *tag,
                         const char *kernel_file, const char *initramfs_file,
                         const char *running, const char *root,
                         char *err, size_t errn);

/* Boot decision, called early by the initramfs. With a pending slot:
 *  - boot.ok equals pending: commit it (active=pending, previous=old active);
 *  - no boot.ok and tries == 0: start it once (tries=1);
 *  - still no boot.ok on the next boot: clear pending, old active stays.
 * fallback_request (GRUB menu "Rueckfall" / valeos.fallback=1) cancels a
 * pending slot. Returns UI_BOOT_* and sets selected to the slot tag to boot
 * (empty means the base root filesystem). */
int ui_boot_begin(const char *dir, const char *grub_path, const char *running,
                  int fallback_request, UiBootState *st,
                  char *selected, size_t seln);

/* Called by the shell after a successful start. Writes boot.ok when the
 * running version is the pending slot. Returns 1 when the marker was written. */
int ui_boot_mark_ok(const char *dir, const char *running);

/* Manual fallback. A pending slot is cancelled (return 1). Otherwise active
 * and previous are swapped so the old version starts again (return 2).
 * Returns 0 when there is nothing to fall back to. from receives the tag that
 * was left. */
int ui_boot_rollback(const char *dir, const char *grub_path, const char *running,
                     UiBootState *st, char *from, size_t fromn);

#endif
