#!/bin/bash
# Checks for the ValeOS logo, the boot themes, the static wallpaper and the
# GDM login background.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, note, sq_exists, sq_cat and
# the variables SQ, LISTING and TMP_DIR.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${LISTING:-}" ]; then
    fail "cannot check branding: the root file system was not extracted"
    return 0
fi

    # -----------------------------------------------------------------
    # Plymouth boot splash: theme files, config and default alternative.
    # -----------------------------------------------------------------

    PLY=usr/share/plymouth/themes/valeos
    if sq_exists "$PLY/valeos.plymouth" &&
        sq_exists "$PLY/valeos.script" &&
        sq_exists "$PLY/valeos-mark.png" &&
        sq_exists "$PLY/progress-track.png" &&
        sq_exists "$PLY/progress-fill.png"; then
        pass "/$PLY has the complete Plymouth theme"
    else
        fail "/$PLY is incomplete: the boot splash falls back to a stock theme"
    fi

    if sq_exists etc/plymouth/plymouthd.conf &&
        sq_cat etc/plymouth/plymouthd.conf | grep -qx 'Theme=valeos'; then
        pass "Plymouth default theme is valeos"
    else
        fail "Plymouth default theme is not valeos: the boot splash shows a stock theme"
    fi

    if grep -F 'squashfs-root/etc/alternatives/default.plymouth' "${LISTING}" |
        grep -q 'valeos/valeos.plymouth'; then
        pass "the default.plymouth alternative points to the ValeOS theme"
    else
        fail "the default.plymouth alternative does not point to the ValeOS theme"
    fi

    # -----------------------------------------------------------------
    # GRUB theme: optional, but when present it must be complete.
    # -----------------------------------------------------------------

    if [ -f "${TMP_DIR}/files.txt" ] &&
        grep -q '/boot/grub/themes/valeos/theme.txt' "${TMP_DIR}/files.txt"; then
        if grep -q '/boot/grub/themes/valeos/background.png' "${TMP_DIR}/files.txt" &&
            grep -q '/boot/grub/themes/valeos/select_c.png' "${TMP_DIR}/files.txt" &&
            grep -q '/boot/grub/themes/valeos/menu_c.png' "${TMP_DIR}/files.txt"; then
            pass "GRUB theme and its pixmaps are on the ISO"
        else
            fail "GRUB theme is on the ISO but one of its images is missing"
        fi
    else
        note "GRUB theme is not on the ISO (optional); the text menu is used"
    fi

    # -----------------------------------------------------------------
    # Static wallpaper, installer colours and GDM login background.
    # -----------------------------------------------------------------

    if sq_exists usr/share/backgrounds/valeos/valeos-default.png; then
        sq_cat usr/share/backgrounds/valeos/valeos-default.png > "${TMP_DIR}/wallpaper-head.bin"
        WHEAD="$(od -An -tx1 -N8 "${TMP_DIR}/wallpaper-head.bin" | tr -d ' \n')"
        if [ "$WHEAD" = "89504e470d0a1a0a" ]; then
            pass "static wallpaper /usr/share/backgrounds/valeos/valeos-default.png is a PNG"
        else
            fail "static wallpaper /usr/share/backgrounds/valeos/valeos-default.png is not a PNG"
        fi
    else
        fail "static wallpaper /usr/share/backgrounds/valeos/valeos-default.png is missing"
    fi

    if sq_exists usr/share/calamares/branding/valeos/branding.desc &&
        sq_cat usr/share/calamares/branding/valeos/branding.desc |
        grep -q 'SidebarBackground: "#1c1b19"' &&
        sq_cat usr/share/calamares/branding/valeos/branding.desc |
        grep -q 'SidebarBackgroundCurrent: "#d9a441"'; then
        pass "Calamares branding uses the warm dark and amber palette"
    else
        fail "Calamares branding does not use the warm dark and amber palette"
    fi

    if sq_exists etc/gdm3/greeter.dconf-defaults &&
        sq_cat etc/gdm3/greeter.dconf-defaults |
        grep -q "picture-uri='file:///usr/share/backgrounds/valeos/valeos-default.png'" &&
        sq_cat etc/gdm3/greeter.dconf-defaults |
        grep -q "picture-uri-dark='file:///usr/share/backgrounds/valeos/valeos-default.png'"; then
        pass "GDM login background points to the ValeOS static wallpaper"
    else
        fail "GDM login background does not point to the ValeOS static wallpaper"
    fi
