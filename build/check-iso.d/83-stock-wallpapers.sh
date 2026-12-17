#!/bin/bash
# Checks that the stock Ubuntu/GNOME wallpapers are gone from GNOME Settings:
# only the generated ValeOS wallpaper list remains, and the only background
# files are the ValeOS set.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, sq_exists and the variables
# SQ, LISTING and TMP_DIR.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${LISTING:-}" ]; then
	fail "cannot check the stock wallpapers: the root file system was not extracted"
	return 0
fi

	# Every XML in /usr/share/gnome-background-properties is listed by GNOME
	# Settings, so only valeos-wallpapers.xml may stay.
	STOCK_XML="$(grep -E 'squashfs-root/usr/share/gnome-background-properties/[^/]+\.xml$' "${LISTING}" |
		sed 's|^.*/||' | grep -vx 'valeos-wallpapers.xml' || true)"
	if [ -z "$STOCK_XML" ]; then
		pass "only the ValeOS wallpaper XML is listed in /usr/share/gnome-background-properties"
	else
		fail "stock wallpaper XML still appears in GNOME Settings: $(printf '%s' "$STOCK_XML" | tr '\n' ' ')"
	fi

	if sq_exists usr/share/gnome-background-properties/valeos-wallpapers.xml; then
		pass "the ValeOS wallpaper list stays in place"
	else
		fail "the ValeOS wallpaper XML is missing after the stock cleanup"
	fi

	# An explicit adwaita.xml list is also read by GNOME Settings.
	ADWAITA_LIST="$(grep -E 'squashfs-root/usr/share/.*/adwaita\.xml$' "${LISTING}" || true)"
	if [ -z "$ADWAITA_LIST" ]; then
		pass "no adwaita.xml wallpaper list is in the image"
	else
		fail "an adwaita.xml wallpaper list is still in the image"
	fi

	# No stock image or contest playlist may stay under /usr/share/backgrounds.
	STOCK_BG="$(grep -E '^squashfs-root/usr/share/backgrounds/.+' "${LISTING}" |
		grep -vE '^squashfs-root/usr/share/backgrounds/valeos(/|$)' || true)"
	if [ -z "$STOCK_BG" ]; then
		pass "only the ValeOS wallpapers remain in /usr/share/backgrounds"
	else
		fail "stock wallpaper files remain in /usr/share/backgrounds: $(printf '%s' "$STOCK_BG" | sed 's|^squashfs-root||' | head -5 | tr '\n' ' ')"
	fi

	for gone in \
		usr/share/gnome-background-properties/noble-wallpapers.xml \
		usr/share/gnome-background-properties/ubuntu-wallpapers.xml \
		usr/share/backgrounds/contest/noble.xml \
		usr/share/backgrounds/warty-final-ubuntu.png; do
		if sq_exists "$gone"; then
			fail "stock wallpaper file /$gone is still in the image"
		else
			pass "stock wallpaper file /$gone is gone"
		fi
	done

	# Settings itself must stay intact.
	for keep in usr/bin/gnome-control-center usr/share/applications/gnome-background-panel.desktop; do
		if sq_exists "$keep"; then
			pass "/$keep is still in the image"
		else
			fail "/$keep is missing: the Background panel cannot open"
		fi
	done
