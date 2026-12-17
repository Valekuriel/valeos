#!/bin/bash
# Checks for live-session Flatpak space: a larger writable overlay in the GRUB
# menu, and a size preflight in the App Store helper before Flatpak downloads.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, sq_cat, extract and TMP_DIR.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${TMP_DIR:-}" ]; then
	fail "cannot check Flatpak live handling: the root file system was not extracted"
	return 0
fi

	if extract /boot/grub/grub.cfg grub.cfg; then
		count="$(grep -c 'linux /live/vmlinuz.*overlay-size=80%' "${TMP_DIR}/grub.cfg" || true)"
		if [ "${count}" -ge 3 ]; then
			pass "all live menu entries give the writable overlay 80% of RAM"
		else
			fail "the live menu entries do not all use overlay-size=80%"
		fi
	else
		fail "cannot extract /boot/grub/grub.cfg to check the live overlay size"
	fi

	if sq_exists usr/lib/valeos/valeos-store-helper; then
		sq_cat usr/lib/valeos/valeos-store-helper > "${TMP_DIR}/store-helper-live" || true
		if grep -q 'Not enough free space for Flatpak' "${TMP_DIR}/store-helper-live" &&
			grep -q 'including its shared runtime' "${TMP_DIR}/store-helper-live" &&
			grep -q 'overlay-size' "${REPO_DIR}/config/boot/grub.cfg"; then
			pass "the App Store checks Flatpak size and explains live RAM limits"
		else
			fail "the App Store helper has no Flatpak size preflight for the live session"
		fi
		if PYTHONPATH="${TMP_DIR}" python3 - "${TMP_DIR}/store-helper-live" <<'PY'
import importlib.machinery
import importlib.util
import sys

loader = importlib.machinery.SourceFileLoader("store_helper", sys.argv[1])
spec = importlib.util.spec_from_loader("store_helper", loader)
module = importlib.util.module_from_spec(spec)
loader.exec_module(module)

text = """        ID: org.gnome.gedit
      Ref: app/org.gnome.gedit/x86_64/stable
  Download: 10.3 MB
 Installed: 22.8 MB
   Runtime: org.gnome.Platform/x86_64/46
"""
info = module.parse_info_size(text)
assert info["download"] == 10300000, info
assert info["installed"] == 22800000, info
assert info["runtime"] == "org.gnome.Platform/x86_64/46", info
PY
		then
			pass "Flatpak remote-info sizes are parsed correctly"
		else
			fail "Flatpak remote-info size parsing is broken"
		fi
	fi
