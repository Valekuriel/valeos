#!/bin/bash
# Checks for the live desktop, the wallpaper and the installer.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, sq_exists, sq_cat and
# sq_executable, and the variables SQ and LISTING.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${LISTING:-}" ]; then
	fail "cannot check the live desktop: the root file system was not extracted"
	return 0
fi

	# -----------------------------------------------------------------
	# The installer must start from the menu, and the desktop must never
	# open a window by itself at login.
	# -----------------------------------------------------------------

	if sq_exists usr/bin/calamares; then
		pass "installer program /usr/bin/calamares is in the image"
	else
		fail "installer program /usr/bin/calamares is missing: Install ValeOS cannot work"
	fi

	for launcher in usr/share/applications/valeos-install.desktop \
		"usr/share/valeos/desktop/Install ValeOS.desktop"; do
		if ! sq_exists "$launcher"; then
			fail "/$launcher is missing from the image"
			continue
		fi
		pass "/$launcher exists"
		ENTRY="$(sq_cat "$launcher")"
		printf '%s\n' "$ENTRY" > "${TMP_DIR}/launcher-entry.desktop"
		if grep -qiE '^(Hidden|NoDisplay)=true' "${TMP_DIR}/launcher-entry.desktop"; then
			fail "/$launcher is hidden, so the user cannot start the installer"
		else
			pass "/$launcher is visible"
		fi
		EXEC_PROG="$(printf '%s\n' "$ENTRY" | sed -n 's/^Exec=//p' | head -1 | awk '{print $1}')"
		if [ -z "$EXEC_PROG" ]; then
			fail "/$launcher has no Exec= line"
		elif [ "$EXEC_PROG" != "/usr/lib/valeos/install-now" ]; then
			fail "/$launcher starts ${EXEC_PROG}, not /usr/lib/valeos/install-now"
		elif ! sq_exists usr/lib/valeos/install-now; then
			fail "/usr/lib/valeos/install-now is not in the image"
		elif ! sq_executable usr/lib/valeos/install-now; then
			fail "/usr/lib/valeos/install-now is not executable"
		else
			pass "/$launcher points at an executable /usr/lib/valeos/install-now"
		fi
	done

	STORE_LAUNCHER="usr/share/valeos/desktop/ValeOS App Store.desktop"
	if sq_exists "$STORE_LAUNCHER"; then
		pass "/$STORE_LAUNCHER exists"
		sq_cat "$STORE_LAUNCHER" > "${TMP_DIR}/store-launcher.desktop"
		if grep -qiE '^(Hidden|NoDisplay)=true' "${TMP_DIR}/store-launcher.desktop"; then
			fail "/$STORE_LAUNCHER is hidden"
		else
			pass "/$STORE_LAUNCHER is visible"
		fi
		if grep -qx 'Exec=/usr/bin/valeos-store' "${TMP_DIR}/store-launcher.desktop"; then
			pass "/$STORE_LAUNCHER starts the App Store"
		else
			fail "/$STORE_LAUNCHER does not start /usr/bin/valeos-store"
		fi
	else
		fail "/$STORE_LAUNCHER is missing from the image"
	fi
	if sq_exists usr/lib/valeos/first-login.sh &&
		sq_cat usr/lib/valeos/first-login.sh | grep -qF 'ValeOS App Store.desktop'; then
		pass "the live desktop places the App Store launcher on the desktop"
	else
		fail "the live desktop does not place the App Store launcher on the desktop"
	fi
	if sq_exists usr/lib/valeos/post-install.sh &&
		sq_cat usr/lib/valeos/post-install.sh | grep -qF 'ValeOS App Store.desktop' &&
		sq_cat usr/lib/valeos/post-install.sh | grep -qF '/etc/skel/Desktop/ValeOS App Store.desktop'; then
		pass "the installed system puts the App Store launcher on the desktop"
	else
		fail "the installed system has no App Store desktop launcher"
	fi

	if sq_exists usr/share/applications/calamares.desktop; then
		sq_cat usr/share/applications/calamares.desktop > "${TMP_DIR}/calamares.desktop" || true
		if grep -qi '^Hidden=true' "${TMP_DIR}/calamares.desktop"; then
			pass "the package Calamares entry is hidden: one installer launcher only"
		else
			fail "usr/share/applications/calamares.desktop is visible: two installer launchers"
		fi
	fi

	if sq_exists usr/lib/valeos/install-now; then
		sq_cat usr/lib/valeos/install-now > "${TMP_DIR}/install-now"
		if sh -n "${TMP_DIR}/install-now" 2> "${TMP_DIR}/install-now.err"; then
			pass "the installer launcher is valid shell"
		else
			fail "the installer launcher has a syntax error: $(head -1 "${TMP_DIR}/install-now.err")"
		fi
		if grep -qE '^[[:space:]]*(zenity|notify-send)[[:space:]]' "${TMP_DIR}/install-now"; then
			pass "the installer launcher shows a message when it cannot start"
		else
			fail "the installer launcher fails silently: no zenity or notify-send"
		fi
		if grep -q 'valeos-install.log' "${TMP_DIR}/install-now" &&
			grep -qF -- '--text-info' "${TMP_DIR}/install-now"; then
			pass "the installer launcher logs to ~/valeos-install.log and shows it on failure"
		else
			fail "the installer launcher does not log to ~/valeos-install.log with a readable window"
		fi
	fi

	for path in etc/sudoers.d/valeos-live \
		etc/polkit-1/rules.d/49-valeos-live-installer.rules; do
		if sq_exists "$path"; then
			pass "/$path is in the image"
		else
			fail "/$path is missing: the live user cannot start Calamares as root"
		fi
	done
	if sq_exists etc/sudoers.d/valeos-live &&
		sq_cat etc/sudoers.d/valeos-live > "${TMP_DIR}/valeos-live.sudoers" &&
		grep -q 'NOPASSWD' "${TMP_DIR}/valeos-live.sudoers"; then
		pass "the live user has passwordless sudo for the installer"
	else
		fail "the live sudoers rule has no NOPASSWD: sudo asks for a password the live user does not have"
	fi

	if sq_exists usr/share/backgrounds/valeos/valeos-default.png; then
		PNG_HEAD="$(sq_cat usr/share/backgrounds/valeos/valeos-default.png | head -c 8 | od -An -tx1 | tr -d ' \n')"
		if [ "$PNG_HEAD" = "89504e470d0a1a0a" ]; then
			pass "static wallpaper is in the image and is a PNG"
		else
			fail "static wallpaper has no PNG header: the desktop shows no image"
		fi
	else
		fail "static wallpaper /usr/share/backgrounds/valeos/valeos-default.png is missing: the desktop falls back to black"
	fi

	# The dconf group must be Hanabi's schema path, or the video path is never
	# read and the extension opens its preference window at login.
	if sq_exists etc/dconf/db/local.d/00-valeos; then
		# Write the file first: piping a variable into grep -q can end in
		# SIGPIPE and fail under pipefail even when the line is present.
		sq_cat etc/dconf/db/local.d/00-valeos > "${TMP_DIR}/00-valeos"
		DCONF_FILE="${TMP_DIR}/00-valeos"
		DCONF_TEXT="$(cat "$DCONF_FILE")"
		if grep -qx '\[io/github/jeffshee/hanabi-extension\]' "$DCONF_FILE"; then
			pass "Hanabi settings use the real dconf path"
		else
			fail "Hanabi settings are not under [io/github/jeffshee/hanabi-extension]: the video path is ignored"
		fi
		if grep -qx '\[org/gnome/shell/extensions/hanabi-extension\]' "$DCONF_FILE"; then
			fail "Hanabi settings also use the path org/gnome/shell/extensions/hanabi-extension, which no schema reads"
		else
			pass "no Hanabi setting uses a path without a schema"
		fi
		ENABLED="$(sed -n 's/^enabled-extensions=//p' "$DCONF_FILE" | head -1)"
		case "$ENABLED" in
			*hanabi*)
				fail "Hanabi is enabled at login before the video is checked: a video that cannot play leaves a window" ;;
			*)
				pass "Hanabi is not enabled before the wallpaper check" ;;
		esac
			for key in "clock-show-weekday=true" "clock-format='24h'" "enable-hot-corners=false" "show-weekdate=true" "button-layout=':minimize,maximize,close'"; do
			if grep -qF "$key" "$DCONF_FILE"; then
				pass "desktop default $key is set"
			else
				fail "desktop default $key is missing from 00-valeos"
			fi
		done
	else
		fail "/etc/dconf/db/local.d/00-valeos is missing: the desktop has no ValeOS defaults"
	fi

	for path in usr/lib/valeos/wallpaper.sh etc/xdg/autostart/valeos-wallpaper.desktop; do
		if sq_exists "$path"; then
			pass "/$path is in the image"
		else
			fail "/$path is missing: nothing chooses the background at login"
		fi
	done
	if sq_exists usr/lib/valeos/wallpaper.sh; then
		sq_cat usr/lib/valeos/wallpaper.sh > "${TMP_DIR}/wallpaper.sh"
		if sh -n "${TMP_DIR}/wallpaper.sh" 2> /dev/null; then
			pass "the wallpaper script is valid shell"
		else
			fail "the wallpaper script has a syntax error"
		fi
		# The video test and the Hanabi switch live in wallpaper-watch.sh,
		# which wallpaper.sh runs; check both scripts together.
		if sq_exists usr/lib/valeos/wallpaper-watch.sh; then
			sq_cat usr/lib/valeos/wallpaper-watch.sh >> "${TMP_DIR}/wallpaper.sh"
		fi
		if grep -qE 'gst-discoverer-1\.0|gst-play-1\.0' "${TMP_DIR}/wallpaper.sh"; then
			pass "the wallpaper script tests the video without a window"
		else
			fail "the wallpaper script enables Hanabi without testing the video"
		fi
		if grep -q 'gnome-extensions disable' "${TMP_DIR}/wallpaper.sh"; then
			pass "the wallpaper script turns Hanabi off when the video does not play"
		else
			fail "the wallpaper script cannot turn Hanabi off: a broken video can leave a window"
		fi
	fi

	# No autostart entry may start a program that opens a window. ValeOS uses
	# one silent helper; this catches an entry that comes back through a
	# package or a later config change.
	AUTOSTART="$(grep -oE 'squashfs-root/(etc/xdg/autostart|etc/skel/\.config/autostart)/[^ ]*\.desktop' "${LISTING}" |
		sed 's|^squashfs-root/||' || true)"
	if [ -z "$AUTOSTART" ]; then
		pass "no autostart entry starts a program at login"
	else
		for entry in $AUTOSTART; do
			ENTRY="$(sq_cat "$entry")"
			printf '%s\n' "$ENTRY" > "${TMP_DIR}/autostart-entry.desktop"
			if grep -qiE '^(Hidden=true|X-GNOME-Autostart-enabled=false)' "${TMP_DIR}/autostart-entry.desktop"; then
				pass "$entry is disabled"
				continue
			fi
			EXEC_LINE="$(printf '%s\n' "$ENTRY" | sed -n 's/^Exec=//p' | head -1)"
			EXEC_PROG="${EXEC_LINE%% *}"
			case "$EXEC_LINE" in
				/usr/lib/valeos/wallpaper.sh|/bin/sh\ /usr/lib/valeos/wallpaper.sh|/usr/lib/valeos/first-login.sh)
					pass "$entry runs the silent helper ${EXEC_PROG}" ;;
				*)
					# Our own entries are silent by design, so any other program in
					# one of them is a bug. A stock desktop entry is fine unless it
					# starts a program that really draws a window.
					WINDOW_PROGRAM=0
					for prog in $EXEC_LINE; do
						case "${prog##*/}" in
							gnome-terminal|xterm|gnome-console|kgx|calamares|firefox|chromium|chromium-browser|nautilus|gnome-text-editor)
								WINDOW_PROGRAM=1 ;;
						esac
					done
					case "$entry" in
						etc/skel/*|*valeos-*) WINDOW_PROGRAM=1 ;;
					esac
					if [ "$WINDOW_PROGRAM" = 1 ]; then
						fail "$entry starts ${EXEC_PROG}, which can open a window at login"
					else
						pass "$entry is a desktop service"
					fi ;;
			esac
		done
	fi
