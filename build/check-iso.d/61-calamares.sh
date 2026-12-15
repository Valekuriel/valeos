#!/bin/bash
# Checks that Calamares can load every module named in
# /etc/calamares/settings.conf.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, sq_exists and sq_cat, and the
# variables SQ and LISTING.
#
# Calamares 3.3 loads every module in *sequence* and *instances* before the
# first page. One entry that names no installed module, or a custom instance
# written with a bare id instead of <module>@<id>, makes it show
# "Calamares Initialization Failed" instead of the installer.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${LISTING:-}" ]; then
	fail "cannot check the Calamares settings: the root file system was not extracted"
	return 0
fi

if ! sq_exists etc/calamares/settings.conf; then
	fail "/etc/calamares/settings.conf is missing: Calamares cannot start"
	return 0
fi

CAL_SETTINGS="${TMP_DIR}/calamares-settings.conf"
sq_cat etc/calamares/settings.conf > "$CAL_SETTINGS"

cal_module_installed() {
	grep -q "/calamares/modules/$1/module.desc" "$LISTING"
}

# Custom instances: one "module@id config" line per entry.
awk '
	/^[^[:space:]#]/ { section = $1; sub(/:.*/, "", section); next }
	section == "instances" && /^[[:space:]]*-[[:space:]]*id:/ {
		id = $0; sub(/^[[:space:]]*-[[:space:]]*id:[[:space:]]*/, "", id); gsub(/[[:space:]\"]/, "", id); next
	}
	section == "instances" && /^[[:space:]]*module:/ {
		mod = $0; sub(/^[[:space:]]*module:[[:space:]]*/, "", mod); gsub(/[[:space:]\"]/, "", mod); next
	}
	section == "instances" && /^[[:space:]]*config:/ {
		cfg = $0; sub(/^[[:space:]]*config:[[:space:]]*/, "", cfg); gsub(/[[:space:]\"]/, "", cfg)
		if (id != "" && mod != "") print mod "@" id, cfg
		id = ""; mod = ""; cfg = ""; next
	}
' "$CAL_SETTINGS" > "${TMP_DIR}/calamares-instances.txt"
awk '{print $1}' "${TMP_DIR}/calamares-instances.txt" > "${TMP_DIR}/calamares-instance-keys.txt"

while read -r key cfg; do
	[ -n "$key" ] || continue
	imod="${key%@*}"
	if cal_module_installed "$imod"; then
		pass "Calamares instance $key uses installed module $imod"
	else
		fail "Calamares instance $key names module $imod, which is not in the image: Calamares shows 'Calamares Initialization Failed'"
	fi
	if [ -n "$cfg" ]; then
		if sq_exists "etc/calamares/modules/$cfg"; then
			pass "Calamares instance $key has its config /etc/calamares/modules/$cfg"
		else
			fail "Calamares instance $key needs /etc/calamares/modules/$cfg, which is missing"
		fi
	fi
done < "${TMP_DIR}/calamares-instances.txt"

# Sequence entries: module names and module@id custom instances.
awk '
	/^[^[:space:]#]/ { section = $1; sub(/:.*/, "", section); next }
	section == "sequence" && /^[[:space:]]*-[[:space:]]*[A-Za-z0-9_@.-]+[[:space:]]*$/ {
		key = $0; sub(/^[[:space:]]*-[[:space:]]*/, "", key); gsub(/[[:space:]]/, "", key); print key
	}
' "$CAL_SETTINGS" > "${TMP_DIR}/calamares-sequence.txt"
if [ ! -s "${TMP_DIR}/calamares-sequence.txt" ]; then
	fail "Calamares settings.conf lists no modules in its sequence"
fi
while read -r key; do
	[ -n "$key" ] || continue
	mod="${key%@*}"
	id="${key#*@}"
	if ! cal_module_installed "$mod"; then
		fail "Calamares sequence entry $key names module $mod, which is not in the image: Calamares shows 'Calamares Initialization Failed'"
	elif [ "$mod" != "$id" ] && ! grep -qxF "$key" "${TMP_DIR}/calamares-instance-keys.txt"; then
		fail "Calamares sequence entry $key is a custom instance that is not listed under instances: Calamares cannot load module $key"
	else
		pass "Calamares sequence entry $key can load in the image"
	fi
done < "${TMP_DIR}/calamares-sequence.txt"

# The mount module needs its config. Without mount.conf, /proc, /sys, /dev and
# /run stay unmounted in the target and the chroot jobs fail.
if sq_exists etc/calamares/modules/mount.conf; then
	sq_cat etc/calamares/modules/mount.conf > "${TMP_DIR}/calamares-mount.conf"
	MISSING_MOUNTS=""
	for mp in /proc /sys /dev /run /sys/firmware/efi/efivars; do
		if ! grep -qE "^[[:space:]]*mountPoint:[[:space:]]*${mp}[[:space:]]*$" "${TMP_DIR}/calamares-mount.conf"; then
			MISSING_MOUNTS="${MISSING_MOUNTS} ${mp}"
		fi
	done
	if [ -z "$MISSING_MOUNTS" ]; then
		pass "Calamares mount.conf mounts the target system paths"
	else
		fail "Calamares mount.conf does not mount:${MISSING_MOUNTS}: chroot jobs can fail"
	fi
else
	fail "/etc/calamares/modules/mount.conf is missing: the target has no /proc, /sys or /dev and the initramfs and boot loader steps can fail"
fi

# live-boot mounts the squashfs on a directory. unpackfs must copy that
# directory with rsync (sourcefs file), not run unsquashfs on it.
if sq_exists etc/calamares/modules/unpackfs.conf; then
	sq_cat etc/calamares/modules/unpackfs.conf > "${TMP_DIR}/calamares-unpackfs.conf"
	if grep -qE '^[[:space:]]*sourcefs:[[:space:]]*"?file"?[[:space:]]*$' "${TMP_DIR}/calamares-unpackfs.conf"; then
		pass "Calamares unpackfs copies the mounted root directory with rsync"
	else
		fail "Calamares unpackfs does not use sourcefs file: unsquashfs runs on the mounted directory and the install fails"
	fi
else
	fail "/etc/calamares/modules/unpackfs.conf is missing"
fi

if grep -qx 'squashfs-root/usr/bin/rsync' "$LISTING"; then
	pass "rsync is in the image for unpackfs"
else
	fail "/usr/bin/rsync is missing: Calamares unpackfs cannot copy the root file system"
fi
