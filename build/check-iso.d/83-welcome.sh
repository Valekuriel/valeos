#!/bin/bash
# Checks the first-start welcome window, its service, skel link and launcher.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, sq_exists and sq_cat, and the
# variables SQ, TMP_DIR and LISTING.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${LISTING:-}" ]; then
	fail "cannot check the welcome window: the root file system was not extracted"
	return 0
fi

if sq_exists usr/lib/valeos/valeos-welcome.py &&
	sq_exists usr/lib/valeos/welcome.sh; then
	pass "the first-start welcome window files are in the image"
else
	fail "the first-start welcome window files are missing"
fi

if sq_exists usr/lib/valeos/valeos-welcome.py; then
	sq_cat usr/lib/valeos/valeos-welcome.py > "${TMP_DIR}/valeos-welcome.py" || true
	if grep -q 'Open App Store' "${TMP_DIR}/valeos-welcome.py" &&
		grep -q "Choose Browser" "${TMP_DIR}/valeos-welcome.py" &&
		grep -q 'Open Settings' "${TMP_DIR}/valeos-welcome.py" &&
		grep -q '/usr/bin/valeos-store' "${TMP_DIR}/valeos-welcome.py" &&
		grep -q 'save_stamp' "${TMP_DIR}/valeos-welcome.py"; then
		pass "the welcome window points to the App Store, browser dialog and Settings"
	else
		fail "the welcome window is missing one of its first-step buttons"
	fi
fi

if sq_exists usr/lib/valeos/welcome.sh; then
	sq_cat usr/lib/valeos/welcome.sh > "${TMP_DIR}/welcome.sh" || true
	if grep -q 'boot=live' "${TMP_DIR}/welcome.sh" &&
		grep -q 'welcome.conf' "${TMP_DIR}/welcome.sh" &&
		grep -q 'VALEOS_WELCOME_FORCE' "${TMP_DIR}/welcome.sh"; then
		pass "the welcome launcher skips the live session and the saved stamp"
	else
		fail "the welcome launcher does not skip the live session or the saved stamp"
	fi
fi

if sq_exists usr/lib/systemd/user/valeos-welcome.service; then
	sq_cat usr/lib/systemd/user/valeos-welcome.service > "${TMP_DIR}/welcome.service" || true
	if grep -qx 'ExecStart=/usr/lib/valeos/welcome.sh' "${TMP_DIR}/welcome.service"; then
		pass "the welcome service runs the launcher"
	else
		fail "the welcome service does not run /usr/lib/valeos/welcome.sh"
	fi
else
	fail "usr/lib/systemd/user/valeos-welcome.service is missing"
fi

if unsquashfs -ll "${SQ}" \
	etc/skel/.config/systemd/user/graphical-session.target.wants/valeos-welcome.service \
	> "${TMP_DIR}/welcome-skel-link.txt" 2>/dev/null &&
	grep -q 'valeos-welcome.service' "${TMP_DIR}/welcome-skel-link.txt"; then
	pass "new users get the welcome service at first login"
else
	fail "the skel symlink for valeos-welcome.service is missing: users do not see the welcome window"
fi

if unsquashfs -ll "${SQ}" usr/bin/valeos-welcome \
	> "${TMP_DIR}/welcome-link.txt" 2>/dev/null &&
	grep -q 'welcome.sh' "${TMP_DIR}/welcome-link.txt"; then
	pass "/usr/bin/valeos-welcome points at the welcome launcher"
else
	fail "/usr/bin/valeos-welcome is missing or does not point at the launcher"
fi

if sq_exists usr/share/applications/valeos-welcome.desktop; then
	sq_cat usr/share/applications/valeos-welcome.desktop > "${TMP_DIR}/welcome.desktop" || true
	if grep -qiE '^(Hidden|NoDisplay)=true' "${TMP_DIR}/welcome.desktop"; then
		fail "valeos-welcome.desktop is hidden: the app grid has no Welcome launcher"
	elif grep -qxF 'Exec=/usr/bin/valeos-welcome --force' "${TMP_DIR}/welcome.desktop" &&
		grep -qxF 'TryExec=/usr/bin/valeos-welcome' "${TMP_DIR}/welcome.desktop"; then
		pass "the Welcome to ValeOS launcher in the app grid reopens the window"
	else
		fail "valeos-welcome.desktop does not run /usr/bin/valeos-welcome --force"
	fi
else
	fail "usr/share/applications/valeos-welcome.desktop is missing: no Welcome launcher"
fi

if sq_exists usr/share/doc/valeos/welcome.md; then
	pass "the welcome window documentation is in the image"
else
	fail "usr/share/doc/valeos/welcome.md is missing"
fi
