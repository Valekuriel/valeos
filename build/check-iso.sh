#!/usr/bin/env bash
#
# Headless check of a ValeOS ISO. Does not need root and does not boot anything.
#
#     ./build/check-iso.sh build/out/valeos-0.0.0-amd64.iso
#
# It checks:
#   - BIOS (El Torito) and UEFI boot records
#   - kernel and initrd in /live
#   - squashfs compression type (zstd)
#   - GNOME Shell and the Hanabi extension inside the squashfs
#   - blocked packages (snapd, Ubuntu desktop metapackages) are absent
#   - the Calamares installer, its desktop entries and their real target
#   - a desktop that has a background and starts with no visible window
# and writes the exact package list next to the ISO.
#
# Needs: xorriso, squashfs-tools, file. isoinfo is used when it is installed.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

set -Eeuo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${VALEOS_OUT:-${REPO_DIR}/build/out}"
ISO="${1:-}"

FAILURES=0
pass() { printf '  ok    %s\n' "$*"; }
fail() { printf '  FAIL  %s\n' "$*"; FAILURES=$((FAILURES + 1)); }
note() { printf '        %s\n' "$*"; }
die() { printf 'check-iso: %s\n' "$*" >&2; exit 2; }

if [[ -z "${ISO}" ]]; then
	ISO="$(find "${OUT_DIR}" -maxdepth 1 -name 'valeos-*-amd64.iso' 2>/dev/null | sort | tail -1)"
fi
[[ -n "${ISO}" ]] || die "no ISO given and none found in ${OUT_DIR}"
[[ -f "${ISO}" ]] || die "no such file: ${ISO}"
[[ -s "${ISO}" ]] || die "the file is empty: ${ISO}"

TMP_DIR="$(mktemp -d)"
trap 'rm -rf "${TMP_DIR}"' EXIT

[[ -f "${REPO_DIR}/config/apt/preferences" ]] || die "missing config/apt/preferences"

pinned_packages() {
	awk '
		/^[[:space:]]*Package:/ {
			sub(/^[[:space:]]*Package:[[:space:]]*/, "")
			sub(/#.*/, "")
			for (i = 1; i <= NF; i++) print $i
		}' "${REPO_DIR}/config/apt/preferences"
}

printf 'Checking %s\n\n' "${ISO}"
pass "file exists, $(( $(stat --printf='%s' "${ISO}") / 1024 / 1024 )) MiB"

# ---------------------------------------------------------------------------
# 1. Volume descriptor and boot records
# ---------------------------------------------------------------------------

if xorriso -indev "${ISO}" -pvd_info > "${TMP_DIR}/pvd.txt" 2>&1; then
	pass "ISO 9660 volume descriptor is readable"
	grep -E 'Volume id|Publisher' "${TMP_DIR}/pvd.txt" | sed 's/^ */        /' || true
else
	fail "cannot read the ISO volume descriptor with xorriso"
fi

if xorriso -indev "${ISO}" -report_el_torito plain > "${TMP_DIR}/eltorito.txt" 2>&1; then
	if grep -qiE 'El Torito boot img *: *1 +BIOS' "${TMP_DIR}/eltorito.txt"; then
		pass "BIOS boot record present (El Torito, GRUB BIOS image)"
	else
		fail "no BIOS El Torito boot image"
	fi
	if grep -qiE 'El Torito boot img *: *[0-9]+ +UEFI' "${TMP_DIR}/eltorito.txt"; then
		pass "UEFI boot record present (El Torito, EFI system image)"
	else
		fail "no UEFI El Torito boot image"
	fi
	grep -qiE 'El Torito img path *: *[0-9]+ +/boot/grub/(bios|efi)\.img' "${TMP_DIR}/eltorito.txt" &&
		pass "boot images are /boot/grub/bios.img and /boot/grub/efi.img" ||
		fail "unexpected El Torito boot image paths"
	grep -E 'El Torito boot (img|path)' "${TMP_DIR}/eltorito.txt" | sed 's/^/        /' || true
else
	fail "cannot read the El Torito boot records with xorriso"
fi

if xorriso -indev "${ISO}" -report_system_area plain > "${TMP_DIR}/sysarea.txt" 2>&1; then
	grep -qi 'GPT' "${TMP_DIR}/sysarea.txt" && pass "GPT partition table present (UEFI USB boot)" ||
		fail "no GPT partition table"
	grep -qiE 'MBR partition *: *1 +0x80' "${TMP_DIR}/sysarea.txt" &&
		pass "MBR boot flag set (BIOS USB boot)" ||
		fail "no active MBR partition (BIOS USB boot will not work)"
fi

if command -v isoinfo > /dev/null 2>&1; then
	isoinfo -d -i "${ISO}" > "${TMP_DIR}/isoinfo.txt" 2>&1 || true
	if grep -qi 'El Torito' "${TMP_DIR}/isoinfo.txt"; then
		pass "isoinfo also sees El Torito boot information"
		grep -i 'El Torito' "${TMP_DIR}/isoinfo.txt" | sed 's/^ */        /' || true
	else
		fail "isoinfo finds no El Torito boot information"
	fi
fi

# ---------------------------------------------------------------------------
# 2. File list: kernel, initrd, squashfs, EFI loader
# ---------------------------------------------------------------------------

if xorriso -indev "${ISO}" -find / -type f -exec lsdl > "${TMP_DIR}/files.txt" 2>/dev/null; then
	pass "ISO contents listed"
else
	fail "cannot list the ISO contents"
fi

file_listed() {
	grep -qF "$1" "${TMP_DIR}/files.txt"
}

for wanted in live/vmlinuz live/initrd.img live/filesystem.squashfs boot/grub/grub.cfg; do
	if file_listed "/${wanted}'"; then
		pass "/${wanted} exists"
	else
		fail "/${wanted} is missing from the ISO"
	fi
done

if grep -qi 'EFI/BOOT/BOOTX64.EFI' "${TMP_DIR}/files.txt"; then
	pass "EFI/BOOT/BOOTX64.EFI exists"
else
	note "BOOTX64.EFI is inside boot/grub/efi.img, not in the ISO tree (normal)"
fi

# ---------------------------------------------------------------------------
# 3. Extract and inspect kernel, initrd and root file system
# ---------------------------------------------------------------------------

extract() {
	xorriso -osirrox on -indev "${ISO}" \
		-extract "$1" "${TMP_DIR}/$2" > /dev/null 2>&1
}

if extract /live/vmlinuz vmlinuz; then
	KERNEL_TYPE="$(file -b "${TMP_DIR}/vmlinuz")"
	if grep -qi 'Linux kernel' <<< "${KERNEL_TYPE}"; then
		pass "kernel is a Linux kernel ($(cut -c1-60 <<< "${KERNEL_TYPE}"))"
	else
		fail "live/vmlinuz is not a Linux kernel: ${KERNEL_TYPE}"
	fi
else
	fail "cannot extract live/vmlinuz"
fi

if extract /live/initrd.img initrd; then
	INITRD_TYPE="$(file -b "${TMP_DIR}/initrd")"
	if grep -qEi 'gzip|zstd|cpio|lz4|lzma|xz' <<< "${INITRD_TYPE}"; then
		pass "initrd is a compressed cpio archive ($(cut -c1-60 <<< "${INITRD_TYPE}"))"
	else
		fail "live/initrd.img does not look like an initrd: ${INITRD_TYPE}"
	fi
else
	fail "cannot extract live/initrd.img"
fi

if extract /live/filesystem.squashfs filesystem.squashfs; then
	pass "root file system extracted"

	SUMMARY="$(unsquashfs -s "${TMP_DIR}/filesystem.squashfs" 2>&1 || true)"
	if grep -qi 'Compression zstd' <<< "${SUMMARY}"; then
		pass "squashfs compression is zstd"
	else
		fail "squashfs compression is not zstd: $(grep -i compression <<< "${SUMMARY}" | head -1 || echo unknown)"
	fi
	grep -E 'Compression|Filesystem size|Number of fragments' <<< "${SUMMARY}" | sed 's/^/        /' || true

	LISTING="${TMP_DIR}/squashfs-files.txt"
	unsquashfs -l "${TMP_DIR}/filesystem.squashfs" > "${LISTING}" 2>/dev/null || true

	SQ="${TMP_DIR}/filesystem.squashfs"
	sq_exists() { grep -q "squashfs-root/$1" "${LISTING}"; }
	sq_cat() { unsquashfs -cat "${SQ}" "$1" 2>/dev/null; }
	sq_executable() { unsquashfs -ll "${SQ}" "$1" 2>/dev/null | grep -q '^-rwx'; }

	if grep -qx 'squashfs-root/usr/bin/gnome-shell' "${LISTING}"; then
		pass "GNOME Shell is in the image"
	else
		fail "GNOME Shell (/usr/bin/gnome-shell) is not in the image"
	fi

	if grep -q 'gnome-shell/extensions/hanabi-extension@jeffshee.github.io/metadata.json' "${LISTING}"; then
		pass "Hanabi animated wallpaper extension is in the image"
	else
		fail "Hanabi animated wallpaper extension is not in the image"
	fi

	if grep -q 'usr/lib/valeos/live-music.sh' "${LISTING}"; then
		pass "live session music player is in the image"
	else
		fail "live session music player is not in the image"
	fi

	if grep -qx 'squashfs-root/usr/bin/calamares' "${LISTING}"; then
		pass "Calamares installer is in the image"
	else
		fail "Calamares installer is not in the image"
	fi

	for path in \
		etc/calamares/settings.conf \
		etc/calamares/modules/partition.conf \
		etc/calamares/modules/bootloader.conf \
		etc/calamares/modules/users.conf \
		etc/calamares/modules/unpackfs.conf \
		usr/share/calamares/branding/valeos/branding.desc \
		usr/share/applications/valeos-install.desktop \
		usr/lib/valeos/install-now \
		usr/bin/valeos-update \
		usr/bin/valeos-set-wallpaper \
		usr/lib/valeos/set-wallpaper.sh \
		usr/lib/systemd/system/valeos-update.timer \
		etc/valeos/update.conf \
		usr/lib/systemd/user/valeos-first-login.service \
		usr/share/backgrounds/valeos/animated/valeos-sample.webm; do
		grep -q "squashfs-root/${path}" "${LISTING}" &&
			pass "/${path} exists" ||
			fail "/${path} is missing"
	done

	# The desktop, wallpaper and installer checks live in their own files, so
	# each one stays readable: build/check-iso.d/*.sh. A missing check file must
	# fail the check instead of silently skipping its checks.
	for check_name in 50-desktop.sh 60-session.sh 61-calamares.sh 70-branding.sh 80-store.sh 81-browser.sh 82-wallpapers.sh 83-stock-wallpapers.sh 84-extras.sh 85-network.sh 86-flatpak-live.sh; do
		if [[ -f "${REPO_DIR}/build/check-iso.d/${check_name}" ]]; then
			pass "check file build/check-iso.d/${check_name} exists"
		else
			fail "check file build/check-iso.d/${check_name} is missing"
		fi
	done
	for extra in "${REPO_DIR}/build/check-iso.d/"*.sh; do
		[ -f "$extra" ] || continue
		. "$extra"
	done

	# Exact package list from the image database.
	PACKAGES_FILE="${ISO%.iso}.packages.txt"
	unsquashfs -cat "${TMP_DIR}/filesystem.squashfs" var/lib/dpkg/status 2>/dev/null |
		awk '/^Package: /{pkg=$2} /^Status: install ok installed/{print pkg}' |
		sort -u > "${PACKAGES_FILE}" || true

	if [[ -s "${PACKAGES_FILE}" ]]; then
		pass "$(wc -l < "${PACKAGES_FILE}") installed packages, listed in $(basename "${PACKAGES_FILE}")"

		for expected in gnome-shell gdm3 live-boot live-config linux-image-generic pipewire calamares plymouth-label; do
			grep -qx "${expected}" "${PACKAGES_FILE}" &&
				pass "package ${expected} is installed" ||
				fail "package ${expected} is not installed"
		done
		while IFS= read -r forbidden; do
			[[ -n "${forbidden}" ]] || continue
			grep -qxF "${forbidden}" "${PACKAGES_FILE}" &&
				fail "blocked package ${forbidden} is installed" ||
				pass "blocked package ${forbidden} is absent"
		done < <(pinned_packages)
	else
		fail "cannot read the package database from the squashfs"
	fi
else
	fail "cannot extract live/filesystem.squashfs"
fi

printf '\n'
if ((FAILURES == 0)); then
	printf 'check passed\n'
	exit 0
fi
printf 'check failed: %s problem(s)\n' "${FAILURES}"
exit 1
