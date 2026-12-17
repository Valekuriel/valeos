#!/bin/bash
# Checks for the Plymouth and GRUB themes, the static wallpaper, the Calamares
# palette and the GDM login background.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, note, extract, sq_exists,
# sq_cat and the variables SQ, LISTING and TMP_DIR.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${LISTING:-}" ]; then
	fail "cannot check branding: the root file system was not extracted"
	return 0
fi

# -----------------------------------------------------------------
# Plymouth boot splash: theme files, config, default alternative and
# the label plugin that draws the password prompt.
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
	sq_cat etc/plymouth/plymouthd.conf > "${TMP_DIR}/plymouthd.conf" &&
	grep -qx 'Theme=valeos' "${TMP_DIR}/plymouthd.conf"; then
	pass "Plymouth default theme is valeos"
else
	fail "Plymouth default theme is not valeos: the boot splash shows a stock theme"
fi

if unsquashfs -ll "${SQ}" etc/alternatives/default.plymouth \
	> "${TMP_DIR}/default-plymouth-link.txt" 2>/dev/null &&
	grep -q 'valeos/valeos.plymouth' "${TMP_DIR}/default-plymouth-link.txt"; then
	pass "the default.plymouth alternative points to the ValeOS theme"
else
	fail "the default.plymouth alternative does not point to the ValeOS theme"
fi

if sq_exists usr/lib/x86_64-linux-gnu/plymouth/label-pango.so; then
	pass "Plymouth label plugin is present for the password prompt"
else
	fail "Plymouth label plugin label-pango.so is missing: the password prompt has no text"
fi

# -----------------------------------------------------------------
# GRUB theme: the repository ships one, so the ISO must carry it whole.
# -----------------------------------------------------------------

if [ -f "${REPO_DIR}/branding/grub-theme/theme.txt" ]; then
	missing_theme=()
	for src in "${REPO_DIR}/branding/grub-theme/"*; do
		[ -f "$src" ] || continue
		name="$(basename "$src")"
		[ "$name" = "README.md" ] && continue
		if [ -f "${TMP_DIR}/files.txt" ] &&
			grep -qF "/boot/grub/themes/valeos/${name}" "${TMP_DIR}/files.txt"; then
			continue
		fi
		missing_theme+=("$name")
	done
	if ((${#missing_theme[@]} == 0)); then
		pass "GRUB theme is on the ISO with every theme file"
	else
		fail "GRUB theme is on the ISO but files are missing: ${missing_theme[*]}"
	fi

	if [ -f "${TMP_DIR}/files.txt" ] &&
		grep -qF "/boot/grub/fonts/unicode.pf2" "${TMP_DIR}/files.txt"; then
		pass "GRUB menu font unicode.pf2 is on the ISO"
	else
		fail "GRUB menu font unicode.pf2 is missing: the themed menu cannot draw"
	fi

	if extract /boot/grub/grub.cfg grub.cfg &&
		grep -q 'themes/valeos/theme.txt' "${TMP_DIR}/grub.cfg"; then
		pass "GRUB menu loads the ValeOS theme"
	else
		fail "GRUB menu does not load /boot/grub/themes/valeos/theme.txt"
	fi
else
	note "GRUB theme is not in the repository; the text menu is used"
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
	sq_cat usr/share/calamares/branding/valeos/branding.desc > "${TMP_DIR}/branding-palette.desc" &&
	grep -q 'SidebarBackground: "#1c1b19"' "${TMP_DIR}/branding-palette.desc" &&
	grep -q 'SidebarBackgroundCurrent: "#d9a441"' "${TMP_DIR}/branding-palette.desc"; then
	pass "Calamares branding uses the warm dark and amber palette"
else
	fail "Calamares branding does not use the warm dark and amber palette"
fi

if sq_exists etc/gdm3/greeter.dconf-defaults &&
	sq_cat etc/gdm3/greeter.dconf-defaults > "${TMP_DIR}/greeter.dconf-defaults" &&
	grep -qx '\[com/ubuntu/login-screen\]' "${TMP_DIR}/greeter.dconf-defaults" &&
	grep -q "background-picture-uri='file:///usr/share/backgrounds/valeos/valeos-default.png'" "${TMP_DIR}/greeter.dconf-defaults"; then
	pass "GDM login background points to the ValeOS static wallpaper"
else
	fail "GDM login background does not point to the ValeOS static wallpaper"
fi
