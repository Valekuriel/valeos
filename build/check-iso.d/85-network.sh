#!/bin/bash
# Checks that NetworkManager manages wired network devices in the image.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, sq_exists and sq_cat, and
# the variables SQ and LISTING.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${LISTING:-}" ]; then
	fail "cannot check the network setup: the root file system was not extracted"
	return 0
fi

	CONF=etc/NetworkManager/conf.d/10-globally-managed-devices.conf
	if sq_exists "$CONF"; then
		pass "/$CONF exists"
		sq_cat "$CONF" > "${TMP_DIR}/nm-managed.conf" || true
		if grep -q '^\[keyfile\]' "${TMP_DIR}/nm-managed.conf" &&
			grep -q 'except:type:ethernet' "${TMP_DIR}/nm-managed.conf" &&
			! grep -qE 'unmanaged-devices=\*' "${TMP_DIR}/nm-managed.conf"; then
			pass "NetworkManager manages Ethernet, Wi-Fi and mobile broadband devices"
		else
			fail "NetworkManager config does not manage Ethernet devices"
		fi
	else
		fail "/$CONF is missing: Ethernet stays unmanaged and the live session has no network"
	fi

	INSTALLED="$(sq_cat var/lib/dpkg/status 2>/dev/null |
		awk '/^Package: /{pkg=$2} /^Status: install ok installed/{print pkg}' || true)"
	if [ -n "$INSTALLED" ]; then
		printf '%s\n' "$INSTALLED" > "${TMP_DIR}/network-installed.txt"
		if grep -qx 'network-manager' "${TMP_DIR}/network-installed.txt"; then
			pass "package network-manager is installed"
		else
			fail "package network-manager is not installed"
		fi
	else
		fail "cannot read the installed package list for the network check"
	fi
