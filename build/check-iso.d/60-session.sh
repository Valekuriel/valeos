#!/bin/bash
# Checks for the installer branding, the launcher helper, the text editor,
# the terminal and the Settings keyboard panel.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, sq_exists, sq_cat and
# sq_executable, and the variables SQ and LISTING.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${LISTING:-}" ]; then
	fail "cannot check the live session tools: the root file system was not extracted"
	return 0
fi

	# -----------------------------------------------------------------
	# Calamares 3.3 refuses to start when the branding has no images map
	# or no slideshow key. A missing file also stops it at startup.
	# -----------------------------------------------------------------

	BRAND_DIR=usr/share/calamares/branding/valeos
	if sq_exists "$BRAND_DIR/branding.desc"; then
		# Read the file into a real file before grepping. Piping a variable
		# into grep -q lets grep exit early, printf gets SIGPIPE, and pipefail
		# then fails the check even when the line is present.
		sq_cat "$BRAND_DIR/branding.desc" > "${TMP_DIR}/calamares-branding.desc"
		BRAND_FILE="${TMP_DIR}/calamares-branding.desc"
		BRAND="$(cat "$BRAND_FILE")"
		if grep -q '^images:' "$BRAND_FILE"; then
			pass "Calamares branding has an images section"
		else
			fail "Calamares branding has no images section: Calamares exits at startup"
		fi
		if grep -q '^slideshow:' "$BRAND_FILE"; then
			pass "Calamares branding has a slideshow section"
		else
			fail "Calamares branding has no slideshow section: Calamares exits at startup"
		fi
		if grep -q '^componentName: valeos' "$BRAND_FILE"; then
			pass "Calamares branding names the valeos component"
		else
			fail "Calamares branding does not name the valeos component"
		fi
		IMAGES="$(printf '%s\n' "$BRAND" | awk '
			/^images:/ { f = 1; next }
			f && /^[^[:space:]]/ { exit }
			f && /^[[:space:]]+[A-Za-z]+:/ {
				sub(/^[^:]*:[[:space:]]*/, "")
				gsub(/"/, "")
				gsub(/[[:space:]]/, "")
				if (length($0) > 0) print
			}'
		)"
		if [ -n "$IMAGES" ]; then
			for img in $IMAGES; do
				if sq_exists "$BRAND_DIR/$img"; then
					pass "branding image /$BRAND_DIR/$img exists"
				else
					fail "branding image /$BRAND_DIR/$img is missing: Calamares exits at startup"
				fi
			done
		else
			fail "the Calamares branding images section names no image file"
		fi
		SLIDE="$(printf '%s\n' "$BRAND" | awk '
			/^slideshow:/ { f = 1; next }
			f && /^[^[:space:]]/ { exit }
			f && /^[[:space:]]*-[[:space:]]*/ {
				sub(/^[[:space:]]*-[[:space:]]*/, "")
				gsub(/"/, "")
				gsub(/[[:space:]]/, "")
				if (length($0) > 0) { print; exit }
			}'
		)"
		if [ -n "$SLIDE" ] && sq_exists "$BRAND_DIR/$SLIDE"; then
			pass "branding slideshow image /$BRAND_DIR/$SLIDE exists"
		else
			fail "the branding slideshow image is missing: Calamares exits at startup"
		fi
		if sq_exists "$BRAND_DIR/valeos-installer.png"; then
			sq_cat "$BRAND_DIR/valeos-installer.png" > "${TMP_DIR}/brand-head.bin"
			BHEAD="$(od -An -tx1 -N8 "${TMP_DIR}/brand-head.bin" | tr -d ' \n')"
			if [ "$BHEAD" = "89504e470d0a1a0a" ]; then
				pass "branding image valeos-installer.png is a PNG"
			else
				fail "branding image valeos-installer.png is not a PNG"
			fi
		fi
	else
		fail "$BRAND_DIR/branding.desc is missing: Calamares cannot start"
	fi

	# -----------------------------------------------------------------
	# The launcher logs to ~/valeos-install.log, shows a copyable log
	# window on failure and reaches root through its own root mode. The
	# polkit rule names that program, not env(1).
	# -----------------------------------------------------------------

	if sq_exists usr/lib/valeos/install-now; then
		sq_cat usr/lib/valeos/install-now > "${TMP_DIR}/install-now-session"
		if grep -q 'valeos-install.log' "${TMP_DIR}/install-now-session"; then
			pass "the installer launcher logs to ~/valeos-install.log"
		else
			fail "the installer launcher does not log to ~/valeos-install.log"
		fi
		if grep -qF -- '--text-info' "${TMP_DIR}/install-now-session"; then
			pass "the installer launcher shows the log in a window with selectable text"
		else
			fail "the installer launcher shows no copyable log when Calamares cannot start"
		fi
		if grep -qF 'sudo -n "$SELF" "$ROOT_START"' "${TMP_DIR}/install-now-session" &&
			grep -qF 'pkexec "$SELF" "$ROOT_START"' "${TMP_DIR}/install-now-session"; then
			pass "the launcher starts its root helper with sudo and with pkexec"
		else
			fail "the launcher does not start its root helper the same way with sudo and pkexec"
		fi
		if grep -q 'XAUTHORITY' "${TMP_DIR}/install-now-session" &&
			grep -q 'WAYLAND_DISPLAY' "${TMP_DIR}/install-now-session" &&
			grep -q 'QT_QPA_PLATFORM' "${TMP_DIR}/install-now-session"; then
			pass "the root helper finds the X or Wayland display of the session"
		else
			fail "the root helper does not set up DISPLAY, XAUTHORITY or QT_QPA_PLATFORM"
		fi
	fi

	RULE=etc/polkit-1/rules.d/49-valeos-live-installer.rules
	if sq_exists "$RULE"; then
		sq_cat "$RULE" > "${TMP_DIR}/valeos-live-installer.rules" || true
		RULE_FILE="${TMP_DIR}/valeos-live-installer.rules"
		if grep -qF '"/usr/lib/valeos/install-now"' "$RULE_FILE"; then
			pass "the polkit rule names the installer launcher program"
		else
			fail "the polkit rule does not name /usr/lib/valeos/install-now: pkexec asks for a password"
		fi
		if grep -qE '"/usr/bin/(env|calamares)"' "$RULE_FILE"; then
			fail "the polkit rule trusts /usr/bin/env or /usr/bin/calamares directly instead of the launcher"
		else
			pass "the polkit rule trusts no program other than the installer launcher"
		fi
	fi

	# -----------------------------------------------------------------
	# Text editor, terminal and the Settings Keyboard panel.
	# -----------------------------------------------------------------

	if sq_exists usr/bin/gnome-text-editor; then
		pass "text editor /usr/bin/gnome-text-editor is in the image"
	else
		fail "no text editor: /usr/bin/gnome-text-editor is missing"
	fi
	if sq_exists usr/share/applications/org.gnome.TextEditor.desktop &&
		sq_cat usr/share/applications/org.gnome.TextEditor.desktop > "${TMP_DIR}/text-editor.desktop" &&
		grep -q 'MimeType=.*text/plain' "${TMP_DIR}/text-editor.desktop"; then
		pass "Text Editor is the desktop handler for text/plain"
	else
		fail "the Text Editor desktop entry is missing or does not claim text/plain"
	fi
	if sq_exists etc/xdg/mimeapps.list &&
		sq_cat etc/xdg/mimeapps.list > "${TMP_DIR}/mimeapps.list" &&
		grep -qx 'text/plain=org.gnome.TextEditor.desktop' "${TMP_DIR}/mimeapps.list" &&
		grep -qx 'text/x-log=org.gnome.TextEditor.desktop' "${TMP_DIR}/mimeapps.list"; then
		pass "double click on a .log or text file opens Text Editor"
	else
		fail "no default text editor for text/plain and text/x-log: a .log file does not open on double click"
	fi
	if sq_exists usr/bin/gnome-terminal &&
		sq_exists usr/share/applications/org.gnome.Terminal.desktop; then
		pass "terminal emulator gnome-terminal is in the image"
	else
		fail "terminal emulator gnome-terminal is missing"
	fi
	if sq_exists usr/bin/gnome-control-center; then
		# Read the header through a file: piping a large binary into head(1)
		# ends in SIGPIPE, and pipefail then stops the whole check.
		sq_cat usr/bin/gnome-control-center > "${TMP_DIR}/settings-head.bin"
		CHEAD="$(od -An -tx1 -N4 "${TMP_DIR}/settings-head.bin" | tr -d ' \n')"
		if [ "$CHEAD" = "7f454c46" ]; then
			pass "Settings /usr/bin/gnome-control-center is the real binary, not a snap stub"
		else
			fail "Settings /usr/bin/gnome-control-center is not an ELF binary: a wrapper or snap stub"
		fi
	else
		fail "Settings /usr/bin/gnome-control-center is missing"
	fi
	if sq_exists usr/share/applications/gnome-keyboard-panel.desktop; then
		sq_cat usr/share/applications/gnome-keyboard-panel.desktop > "${TMP_DIR}/gnome-keyboard-panel.desktop" || true
		if grep -q '^Exec=gnome-control-center keyboard' "${TMP_DIR}/gnome-keyboard-panel.desktop"; then
			pass "Settings has the Keyboard panel with its input sources"
		else
			fail "the Keyboard panel desktop entry does not start gnome-control-center keyboard"
		fi
	else
		fail "the Settings Keyboard panel (gnome-keyboard-panel.desktop) is missing"
	fi

	# Packages the installer and the session tools need at run time.
	INSTALLED="$(sq_cat var/lib/dpkg/status 2>/dev/null |
		awk '/^Package: /{pkg=$2} /^Status: install ok installed/{print pkg}')"
	if [ -n "$INSTALLED" ]; then
		printf '%s\n' "$INSTALLED" > "${TMP_DIR}/session-installed.txt"
		for expected in calamares qtwayland5 xauth zenity pkexec python3 \
			python3-yaml python3-gi gnome-control-center gnome-control-center-data \
			gnome-text-editor gnome-terminal ibus im-config tecla xkb-data iso-codes; do
			if grep -qx "$expected" "${TMP_DIR}/session-installed.txt"; then
				pass "package $expected is installed"
			else
				fail "package $expected is not installed"
			fi
		done
	else
		fail "cannot read the installed package list for the session tool checks"
	fi
