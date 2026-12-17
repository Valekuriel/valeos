#!/usr/bin/env bash
#
# ValeOS live ISO build.
#
# One command builds the image:
#
#     sudo ./build/build-iso.sh
#
# Check the build host first, without root:
#
#     ./build/build-iso.sh --dry-run
#
# The image is built from Ubuntu 24.04 (noble) packages with debootstrap,
# not from the Ubuntu desktop ISO. Packages come from config/packages.list
# and config/installer/packages.list.
#
# Environment variables:
#   VALEOS_WORK          work directory                 (default: build/work)
#   VALEOS_OUT           output directory               (default: build/out)
#   VALEOS_CACHE         download cache                 (default: build/work/cache)
#   VALEOS_MIRROR        Ubuntu archive mirror
#   VALEOS_SECURITY_MIRROR  Ubuntu security mirror
#   VALEOS_MIN_FREE_GB   free disk space required        (default: 12)
#   VALEOS_KEEP_WORK     keep build/work after the build (default: 0)
#   VALEOS_SKIP_EXTENSION  set to 1 to build without the Hanabi extension
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

set -Eeuo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="$(tr -d '[:space:]' < "${REPO_DIR}/VERSION")"
ARCH="amd64"
SUITE="${VALEOS_SUITE:-noble}"
MIRROR="${VALEOS_MIRROR:-http://archive.ubuntu.com/ubuntu}"
SECURITY_MIRROR="${VALEOS_SECURITY_MIRROR:-http://security.ubuntu.com/ubuntu}"
COMPONENTS="main restricted universe multiverse"
WORK_DIR="${VALEOS_WORK:-${REPO_DIR}/build/work}"
OUT_DIR="${VALEOS_OUT:-${REPO_DIR}/build/out}"
CACHE_DIR="${VALEOS_CACHE:-${WORK_DIR}/cache}"
ROOTFS="${WORK_DIR}/rootfs"
ISO_TREE="${WORK_DIR}/iso"
ISO_NAME="valeos-${VERSION}-${ARCH}.iso"
ISO_PATH="${OUT_DIR}/${ISO_NAME}"
MIN_FREE_GB="${VALEOS_MIN_FREE_GB:-12}"
DRY_RUN=0
EXTENSION_ENABLED=1
[[ "${VALEOS_SKIP_EXTENSION:-0}" == "1" ]] && EXTENSION_ENABLED=0

msg()  { printf '[valeos] %s\n' "$*"; }
warn() { printf '[valeos] WARNING: %s\n' "$*" >&2; }
die()  { printf '[valeos] ERROR: %s\n' "$*" >&2; exit 1; }

validate_version() {
	[[ -n "${VERSION}" ]] || die "VERSION is empty"
	[[ "${VERSION}" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z.-]+)?(\+[0-9A-Za-z.-]+)?$ ]] ||
		die "VERSION is not semver: ${VERSION}"
}

usage() {
	sed -n '3,30p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
}

# ---------------------------------------------------------------------------
# Host checks
# ---------------------------------------------------------------------------

HOST_TOOLS=(
	debootstrap mksquashfs unsquashfs xorriso grub-mkstandalone
	grub-mkimage mkfs.vfat mmd mcopy curl sha256sum file python3
)

check_host_tools() {
	local missing=() tool
	for tool in "${HOST_TOOLS[@]}"; do
		command -v "${tool}" > /dev/null 2>&1 || missing+=("${tool}")
	done
	((${#missing[@]} == 0)) && return 0

	warn "missing build host tools: ${missing[*]}"
	warn "install them on the build host with:"
	warn "  sudo apt install debootstrap squashfs-tools xorriso grub-common \\"
	warn "      grub-pc-bin grub-efi-amd64-bin dosfstools mtools curl file python3"
	((${#missing[@]} > 0)) && return 1
}

check_arch() {
	[[ "$(uname -m)" == "x86_64" ]] || die "the build host must be x86_64, found $(uname -m)"
}

check_disk() {
	local free_gb
	free_gb="$(df -BG --output=avail "${WORK_DIR}" 2>/dev/null | tail -1 | tr -dc '0-9')"
	[[ -n "${free_gb}" ]] || free_gb="$(df -BG --output=avail / | tail -1 | tr -dc '0-9')"
	msg "free disk space: ${free_gb} GB, needed: ${MIN_FREE_GB} GB"
	((free_gb >= MIN_FREE_GB)) || die "not enough free disk space (need ${MIN_FREE_GB} GB, have ${free_gb} GB)"
}

require_root() {
	((EUID == 0)) || die "run with sudo: sudo ./build/build-iso.sh"
}

read_packages() {
	# One package per line. Blank lines and '#' comments are ignored.
	sed -e 's/#.*//' -e 's/[[:space:]]//g' "${REPO_DIR}/config/packages.list" | grep -v '^$'
	sed -e 's/#.*//' -e 's/[[:space:]]//g' "${REPO_DIR}/config/installer/packages.list" | grep -v '^$'
}

# ---------------------------------------------------------------------------
# Plan (dry run)
# ---------------------------------------------------------------------------

print_plan() {
	local pkg_count
	pkg_count="$(read_packages | wc -l)"
	cat <<-EOF

	ValeOS build plan
	  version       ${VERSION}
	  architecture  ${ARCH}
	  base          Ubuntu ${SUITE} (packages, not a remaster)
	  packages      ${pkg_count} from config/packages.list and
	                config/installer/packages.list
	  installer     Calamares, settings from config/calamares
	  squashfs      zstd
	  boot          GRUB, BIOS (El Torito) and UEFI (EFI system image)
	  hostname      valeos
	  live user     valeos
	  output        ${ISO_PATH}

	Repository layout the build reads:
	  config/packages.list      base package list
	  config/installer/packages.list  installer package list
	  config/apt/preferences    packages that must never be installed
	  config/rootfs/            files copied into the image
	  config/boot/grub.cfg      GRUB menu on the ISO
	  config/hooks/             scripts run inside the image
	  branding/                 os-release, logo, GRUB and Plymouth themes
	  wallpapers/               static and animated wallpapers
	  music/                    audio played with the installer

	The build will stop at the first error and leave build/work in place.

	EOF
}

# ---------------------------------------------------------------------------
# Stages
# ---------------------------------------------------------------------------

prepare_workdir() {
	msg "preparing work directories"
	mkdir -p "${WORK_DIR}" "${OUT_DIR}" "${CACHE_DIR}"
	rm -rf "${ROOTFS}" "${ISO_TREE}"
	mkdir -p "${ROOTFS}" "${ISO_TREE}"/{boot/grub,live,.disk}
}

stage_bootstrap() {
	msg "bootstrapping Ubuntu ${SUITE} base system (debootstrap)"
	debootstrap \
		--arch="${ARCH}" \
		--variant=minbase \
		--components="${COMPONENTS// /,}" \
		--include=ca-certificates \
		"${SUITE}" "${ROOTFS}" "${MIRROR}"
}

CHROOT_MOUNTS=()

mount_chroot() {
	CHROOT_MOUNTS=()
	mkdir -p "${ROOTFS}/proc" "${ROOTFS}/sys" "${ROOTFS}/dev/pts"
	mount -t proc proc "${ROOTFS}/proc"
	CHROOT_MOUNTS+=("${ROOTFS}/proc")
	mount -t sysfs sysfs "${ROOTFS}/sys"
	CHROOT_MOUNTS+=("${ROOTFS}/sys")
	mount --bind /dev "${ROOTFS}/dev"
	CHROOT_MOUNTS+=("${ROOTFS}/dev")
	mount --bind /dev/pts "${ROOTFS}/dev/pts"
	CHROOT_MOUNTS+=("${ROOTFS}/dev/pts")
	if [[ -f /etc/resolv.conf ]]; then
		cp -L /etc/resolv.conf "${ROOTFS}/etc/resolv.conf"
	fi
}

unmount_chroot() {
	local i target
	for ((i = ${#CHROOT_MOUNTS[@]} - 1; i >= 0; i--)); do
		target="${CHROOT_MOUNTS[$i]}"
		[[ -n "${target}" ]] || continue
		mountpoint -q "${target}" 2>/dev/null && umount -lf "${target}" 2>/dev/null || true
	done
	CHROOT_MOUNTS=()
}

cleanup() {
	local status=$?
	unmount_chroot
	if [[ "${status}" -ne 0 ]]; then
		printf '[valeos] build failed with status %s. Work dir: %s\n' "${status}" "${WORK_DIR}" >&2
	fi
	return "${status}"
}

chroot_run() {
	chroot "${ROOTFS}" env \
		DEBIAN_FRONTEND=noninteractive \
		LC_ALL=C.UTF-8 \
		LANG=C.UTF-8 \
		HOME=/root \
		"$@"
}

stage_apt_setup() {
	msg "writing apt sources and package pins"
	cat > "${ROOTFS}/etc/apt/sources.list" <<-EOF
	# ValeOS build sources. Ubuntu ${SUITE} package base.
	deb ${MIRROR} ${SUITE} ${COMPONENTS}
	deb ${MIRROR} ${SUITE}-updates ${COMPONENTS}
	deb ${SECURITY_MIRROR} ${SUITE}-security ${COMPONENTS}
	EOF

	install -D -m 0644 "${REPO_DIR}/config/apt/preferences" \
		"${ROOTFS}/etc/apt/preferences.d/valeos-never-install"

	# No service may start inside the chroot during the build.
	cat > "${ROOTFS}/usr/sbin/policy-rc.d" <<-'EOF'
	#!/bin/sh
	exit 101
	EOF
	chmod 0755 "${ROOTFS}/usr/sbin/policy-rc.d"

	chroot_run apt-get update
}

stage_packages() {
	local packages missing=() pkg
	mapfile -t packages < <(read_packages)
	((${#packages[@]} > 0)) || die "config/packages.list is empty"

	msg "checking ${#packages[@]} package names against ${SUITE}"
	for pkg in "${packages[@]}"; do
		chroot_run apt-cache show "${pkg}" > /dev/null 2>&1 || missing+=("${pkg}")
	done
	if ((${#missing[@]} > 0)); then
		die "unknown packages in config/packages.list: ${missing[*]}"
	fi

	msg "installing ${#packages[@]} packages with --no-install-recommends"
	chroot_run apt-get install -y \
		--no-install-recommends \
		-o Dpkg::Options::=--force-confdef \
		-o Dpkg::Options::=--force-confold \
		"${packages[@]}"

	msg "checking that no blocked package came in as a dependency"
	local blocked blocked_pkg
	blocked="$(chroot_run dpkg-query -W -f='${Package}\n' 2>/dev/null || true)"
	while read -r blocked_pkg; do
		[[ -n "${blocked_pkg}" ]] || continue
		if grep -qxF "${blocked_pkg}" <<< "${blocked}"; then
			die "blocked package installed: ${blocked_pkg}"
		fi
	done < <(awk '
		/^[[:space:]]*Package:/ {
			sub(/^[[:space:]]*Package:[[:space:]]*/, "")
			sub(/#.*/, "")
			for (i = 1; i <= NF; i++) print $i
		}' "${REPO_DIR}/config/apt/preferences")
}

stage_files() {
	msg "copying ValeOS files into the image"
	cp -a "${REPO_DIR}/config/rootfs/." "${ROOTFS}/"

	# Directory modes are not tracked by Git, and an edit tool or a clone can
	# leave them restrictive. Keep every copied directory readable and
	# traversable; /etc/gdm3 in particular must be readable by the gdm user.
	while IFS= read -r -d '' dir; do
		chmod u+rwx,go+rx "${ROOTFS}/${dir#./}"
	done < <(cd "${REPO_DIR}/config/rootfs" && find . -type d -print0)

	# The image must not depend on the executable bit stored in Git. A
	# checkout or an edit tool can drop it, so set it on the installed
	# helpers here: every file under /usr/lib/valeos is a script, and
	# /usr/bin/valeos-update is the updater.
	find "${ROOTFS}/usr/lib/valeos" -type f -exec chmod 0755 {} +
	if [[ -f "${ROOTFS}/usr/bin/valeos-update" ]]; then
		chmod 0755 "${ROOTFS}/usr/bin/valeos-update"
	fi

	# Make the documented wallpaper command available in PATH. The script stays
	# in /usr/lib/valeos, where the build sets its mode.
	[[ -f "${ROOTFS}/usr/lib/valeos/set-wallpaper.sh" ]] ||
		die "missing config/rootfs/usr/lib/valeos/set-wallpaper.sh"
	mkdir -p "${ROOTFS}/usr/bin"
	ln -sf /usr/lib/valeos/set-wallpaper.sh "${ROOTFS}/usr/bin/valeos-set-wallpaper"

	# App Store command in PATH. The program and its library stay in
	# /usr/lib/valeos, where the build sets their mode.
	[[ -f "${ROOTFS}/usr/lib/valeos/valeos-store.py" ]] ||
		die "missing config/rootfs/usr/lib/valeos/valeos-store.py"
	ln -sf /usr/lib/valeos/valeos-store.py "${ROOTFS}/usr/bin/valeos-store"

	# First-start browser dialog command in PATH.
	[[ -f "${ROOTFS}/usr/lib/valeos/valeos-browser-setup.py" ]] ||
		die "missing config/rootfs/usr/lib/valeos/valeos-browser-setup.py"
	ln -sf /usr/lib/valeos/browser-setup.sh "${ROOTFS}/usr/bin/valeos-browser-setup"

	# First-start welcome window command in PATH.
	[[ -f "${ROOTFS}/usr/lib/valeos/valeos-welcome.py" ]] ||
		die "missing config/rootfs/usr/lib/valeos/valeos-welcome.py"
	ln -sf /usr/lib/valeos/welcome.sh "${ROOTFS}/usr/bin/valeos-welcome"

	# Extras client command in PATH.
	[[ -f "${ROOTFS}/usr/lib/valeos/valeos-extras" ]] ||
		die "missing config/rootfs/usr/lib/valeos/valeos-extras"
	ln -sf /usr/lib/valeos/valeos-extras "${ROOTFS}/usr/bin/valeos-extras"

	msg "installing Calamares settings, modules and branding"
	mkdir -p "${ROOTFS}/etc/calamares" \
		"${ROOTFS}/usr/share/calamares/branding/valeos"
	cp -a "${REPO_DIR}/config/calamares/modules/." "${ROOTFS}/etc/calamares/modules/"
	cp -a "${REPO_DIR}/config/calamares/settings.conf" "${ROOTFS}/etc/calamares/settings.conf"
	cp -a "${REPO_DIR}/config/calamares/branding/valeos/." \
		"${ROOTFS}/usr/share/calamares/branding/valeos/"
	sed -i "s/@VERSION@/${VERSION}/g" \
		"${ROOTFS}/usr/share/calamares/branding/valeos/branding.desc"

	# Installer hooks, used in the image and in the installed system.
	install -m 0755 "${REPO_DIR}/config/installer/hooks/10-install-wallpapers.sh" \
		"${ROOTFS}/usr/lib/valeos/copy-wallpapers.sh"
	install -m 0755 "${REPO_DIR}/config/installer/hooks/20-start-music.sh" \
		"${ROOTFS}/usr/lib/valeos/start-music.sh"
	install -m 0755 "${REPO_DIR}/config/installer/hooks/30-post-install.sh" \
		"${ROOTFS}/usr/lib/valeos/post-install.sh"

	# The live desktop prepares the installer launcher at first login.
	install -d "${ROOTFS}/etc/skel/.config/systemd/user/graphical-session.target.wants"
	ln -sf /usr/lib/systemd/user/valeos-first-login.service \
		"${ROOTFS}/etc/skel/.config/systemd/user/graphical-session.target.wants/valeos-first-login.service"
	ln -sf /usr/lib/systemd/user/valeos-browser-setup.service \
		"${ROOTFS}/etc/skel/.config/systemd/user/graphical-session.target.wants/valeos-browser-setup.service"
	ln -sf /usr/lib/systemd/user/valeos-wallpaper-watch.service \
		"${ROOTFS}/etc/skel/.config/systemd/user/graphical-session.target.wants/valeos-wallpaper-watch.service"
	ln -sf /usr/lib/systemd/user/valeos-welcome.service \
		"${ROOTFS}/etc/skel/.config/systemd/user/graphical-session.target.wants/valeos-welcome.service"

	# The version lives in one file, VERSION. Everything that carries it is
	# rendered from that file: os-release here, the ISO volume id and the label
	# below, the release feed and the website in CI.
	mkdir -p "${ROOTFS}/tmp/valeos-branding"
	sed "s/@VERSION@/${VERSION}/g" "${REPO_DIR}/branding/os-release" \
		> "${ROOTFS}/tmp/valeos-branding/os-release"

	# The daily release check is on in the image and in the installed system.
	install -d "${ROOTFS}/etc/systemd/system/timers.target.wants"
	ln -sf /usr/lib/systemd/system/valeos-update.timer \
		"${ROOTFS}/etc/systemd/system/timers.target.wants/valeos-update.timer"
	sed "s/@VERSION@/${VERSION}/g" "${REPO_DIR}/config/boot/grub.cfg" \
		> "${ISO_TREE}/boot/grub/grub.cfg"

	mkdir -p "${ROOTFS}/usr/share/backgrounds/valeos/animated"
	cp -a "${REPO_DIR}/wallpapers/static/." "${ROOTFS}/usr/share/backgrounds/valeos/" 2>/dev/null || true
	cp -a "${REPO_DIR}/wallpapers/animated/." "${ROOTFS}/usr/share/backgrounds/valeos/animated/" 2>/dev/null || true

	# GNOME Settings reads /usr/share/gnome-background-properties/*.xml.
	# Generate the ValeOS list from the copied files: every still image and
	# every animated wallpaper (through its <video>.poster.png).
	[[ -f "${REPO_DIR}/build/make-wallpaper-xml.py" ]] ||
		die "missing build/make-wallpaper-xml.py"
	python3 "${REPO_DIR}/build/make-wallpaper-xml.py" \
		--local-dir "${ROOTFS}/usr/share/backgrounds/valeos" \
		--output "${ROOTFS}/usr/share/gnome-background-properties/valeos-wallpapers.xml"

	mkdir -p "${ROOTFS}/usr/share/valeos/music"
	find "${REPO_DIR}/music" -maxdepth 1 -type f \
		\( -name '*.wav' -o -name '*.ogg' -o -name '*.flac' -o -name '*.mp3' -o -name '*.m4a' \) \
		-exec cp -a {} "${ROOTFS}/usr/share/valeos/music/" \;

	# Markdown notes shipped in the image, also linked by the user services.
	install -d "${ROOTFS}/usr/share/doc/valeos"
	cp -a "${REPO_DIR}/docs/"*.md "${ROOTFS}/usr/share/doc/valeos/"

	# A custom GRUB theme stays optional: the menu loads one only if it exists.
	if [[ -f "${REPO_DIR}/branding/grub-theme/theme.txt" ]]; then
		msg "installing the GRUB theme"
		mkdir -p "${ISO_TREE}/boot/grub/themes/valeos"
		cp -a "${REPO_DIR}/branding/grub-theme/." "${ISO_TREE}/boot/grub/themes/valeos/"
	fi

	# The Plymouth theme is installed in the root file system. The branding
	# hook selects it and update-initramfs copies it into the initramfs.
	if [[ -f "${REPO_DIR}/branding/plymouth/valeos.plymouth" ]]; then
		msg "installing the Plymouth theme"
		install -d "${ROOTFS}/usr/share/plymouth/themes/valeos"
		cp -a "${REPO_DIR}/branding/plymouth/." "${ROOTFS}/usr/share/plymouth/themes/valeos/"
	fi

	printf 'ValeOS %s - %s - %s\n' "${VERSION}" "${ARCH}" "$(date -u +%Y-%m-%d)" \
		> "${ISO_TREE}/.disk/info"
}

stage_extension() {
	local conf="${REPO_DIR}/config/extensions/hanabi.conf"
	if ((EXTENSION_ENABLED == 0)); then
		warn "VALEOS_SKIP_EXTENSION=1: animated wallpapers will not work in this image"
		return 0
	fi
	[[ -f "${conf}" ]] || die "missing ${conf}"

	local url sha256 uuid tarball
	url="$(sed -n 's/^URL=//p' "${conf}")"
	sha256="$(sed -n 's/^SHA256=//p' "${conf}")"
	uuid="$(sed -n 's/^UUID=//p' "${conf}")"
	[[ -n "${url}" && -n "${sha256}" && -n "${uuid}" ]] || die "incomplete ${conf}"

	tarball="${CACHE_DIR}/hanabi-${sha256:0:12}.tar.gz"
	if [[ ! -f "${tarball}" ]]; then
		msg "downloading the Hanabi animated wallpaper extension"
		curl --fail --location --retry 2 --output "${tarball}.part" "${url}" ||
			die "cannot download the extension from ${url}"
		mv "${tarball}.part" "${tarball}"
	fi
	echo "${sha256}  ${tarball}" | sha256sum --check --status ||
		die "extension checksum mismatch for ${tarball}"

	msg "building the Hanabi extension inside the image"
	rm -rf "${ROOTFS}/tmp/valeos-hanabi"
	mkdir -p "${ROOTFS}/tmp/valeos-hanabi/src"
	tar -xzf "${tarball}" --strip-components=1 -C "${ROOTFS}/tmp/valeos-hanabi/src"

	chroot_run apt-get install -y --no-install-recommends meson ninja-build gettext

	chroot_run meson setup /tmp/valeos-hanabi/build /tmp/valeos-hanabi/src \
		--prefix=/usr --buildtype=release
	chroot_run ninja -C /tmp/valeos-hanabi/build install
	chroot_run glib-compile-schemas /usr/share/glib-2.0/schemas || true

	[[ -f "${ROOTFS}/usr/share/gnome-shell/extensions/${uuid}/metadata.json" ]] ||
		die "the Hanabi extension did not install to /usr/share/gnome-shell/extensions/${uuid}"

	# Build tools are not part of a minimal image.
	chroot_run apt-get purge -y meson ninja-build gettext
	chroot_run apt-get clean
	rm -rf "${ROOTFS}/tmp/valeos-hanabi"
}

stage_branding() {
	msg "applying branding and removing Ubuntu artwork"
	local hook="${REPO_DIR}/config/hooks/valeos-branding.chroot"
	install -D -m 0755 "${hook}" "${ROOTFS}/tmp/valeos-branding/branding.chroot"
	chroot_run /bin/bash /tmp/valeos-branding/branding.chroot
	rm -rf "${ROOTFS}/tmp/valeos-branding"

	# The ValeOS icon is copied after the packages are installed. Refresh the
	# hicolor cache so Ding, the dock and the app grid find valeos-store instead
	# of falling back to a generic icon.
	if [[ -f "${ROOTFS}/usr/share/icons/hicolor/index.theme" ]]; then
		chroot_run gtk-update-icon-cache -f -t /usr/share/icons/hicolor || true
	fi

	# The branding hook removes telemetry. It must never take Settings with
	# it: gnome-control-center depends on whoopsie-preferences.
	[[ -x "${ROOTFS}/usr/bin/gnome-control-center" ]] ||
		die "gnome-control-center is missing after branding: Settings and its Keyboard panel would be absent"
	[[ -f "${ROOTFS}/usr/share/applications/gnome-keyboard-panel.desktop" ]] ||
		die "gnome-keyboard-panel.desktop is missing after branding: Settings would have no Keyboard panel"
}

stage_cleanup_rootfs() {
	msg "cleaning the image"
	chroot_run apt-get clean
	rm -rf "${ROOTFS}/var/lib/apt/lists/"* \
		"${ROOTFS}/var/cache/apt/archives/"*.deb \
		"${ROOTFS}/var/cache/apt/archives/partial/"* 2>/dev/null || true
	rm -rf "${ROOTFS}/var/log/"*.log "${ROOTFS}/var/log/apt/"* 2>/dev/null || true
	rm -f "${ROOTFS}/etc/machine-id" "${ROOTFS}/var/lib/dbus/machine-id"
	printf '' > "${ROOTFS}/etc/machine-id"
	find "${ROOTFS}/usr/share/doc" -type f -name 'changelog*' -delete 2>/dev/null || true
}

stage_initramfs() {
	msg "building initramfs"
	chroot_run update-initramfs -u -k all
}

stage_squashfs_and_boot() {
	local kernel initrd
	kernel="$(find "${ROOTFS}/boot" -maxdepth 1 -name 'vmlinuz-*' | sort | tail -1)"
	initrd="$(find "${ROOTFS}/boot" -maxdepth 1 -name 'initrd.img-*' | sort | tail -1)"
	[[ -n "${kernel}" && -n "${initrd}" ]] || die "kernel or initramfs not found in the image"
	install -m 0644 "${kernel}" "${ISO_TREE}/live/vmlinuz"
	install -m 0644 "${initrd}" "${ISO_TREE}/live/initrd.img"

	du -sx --block-size=1 "${ROOTFS}" | cut -f1 > "${ISO_TREE}/live/filesystem.size"

	msg "compressing the root filesystem (squashfs, zstd)"
	mksquashfs "${ROOTFS}" "${ISO_TREE}/live/filesystem.squashfs" \
		-comp zstd -noappend -no-progress -wildcards || die "mksquashfs failed"
}

stage_iso() {
	msg "writing GRUB boot images"
	local grub_pc grub_efi
	grub_pc="$(ls -d /usr/lib/grub/i386-pc 2>/dev/null || true)"
	grub_efi="$(ls -d /usr/lib/grub/x86_64-efi 2>/dev/null || true)"
	[[ -n "${grub_pc}" ]] || die "missing /usr/lib/grub/i386-pc: install grub-pc-bin"
	[[ -n "${grub_efi}" ]] || die "missing /usr/lib/grub/x86_64-efi: install grub-efi-amd64-bin"

	# The BIOS El Torito core image has only about 480 KB of space, and a core
	# image that also carries the video, font and png modules is bigger than
	# that. So the core holds only what is needed to read the ISO and find the
	# menu. Every other module lives on the ISO in boot/grub/i386-pc, and GRUB
	# loads it from there because the prefix points at the ISO.
	grub-mkimage \
		-O i386-pc-eltorito \
		-d "${grub_pc}" \
		-p "(cd)/boot/grub" \
		-o "${ISO_TREE}/boot/grub/bios.img" \
		iso9660 biosdisk part_msdos part_gpt normal configfile linux \
		search search_fs_file echo test

	grub-mkstandalone \
		--format=x86_64-efi \
		--directory="${grub_efi}" \
		--locales="" \
		--fonts="" \
		--themes="" \
		--install-modules="" \
		--output="${WORK_DIR}/bootx64.efi" \
		--modules="iso9660 part_msdos part_gpt normal linux configfile search search_fs_file echo test all_video gfxterm font png efi_gop efi_uga" \
		"boot/grub/grub.cfg=${REPO_DIR}/config/boot/grub-eltorito.cfg"

	# GRUB modules and a font on the ISO, so a theme can load what it needs.
	mkdir -p "${ISO_TREE}/boot/grub/i386-pc" "${ISO_TREE}/boot/grub/x86_64-efi" \
		"${ISO_TREE}/boot/grub/fonts"
	cp -a "${grub_pc}"/*.mod "${grub_pc}"/*.lst "${ISO_TREE}/boot/grub/i386-pc/"
	cp -a "${grub_efi}"/*.mod "${grub_efi}"/*.lst "${ISO_TREE}/boot/grub/x86_64-efi/"
	if [[ -f /usr/share/grub/unicode.pf2 ]]; then
		install -m 0644 /usr/share/grub/unicode.pf2 "${ISO_TREE}/boot/grub/fonts/unicode.pf2"
	else
		warn "no /usr/share/grub/unicode.pf2: the menu uses the text console"
	fi

	msg "writing the UEFI boot image"
	rm -f "${ISO_TREE}/boot/grub/efi.img"
	dd if=/dev/zero of="${ISO_TREE}/boot/grub/efi.img" bs=1M count=16 status=none
	mkfs.vfat -F 16 -n VALEOSEFI "${ISO_TREE}/boot/grub/efi.img" > /dev/null
	mmd -i "${ISO_TREE}/boot/grub/efi.img" ::/EFI ::/EFI/BOOT
	mcopy -i "${ISO_TREE}/boot/grub/efi.img" "${WORK_DIR}/bootx64.efi" ::/EFI/BOOT/BOOTX64.EFI

	msg "assembling ${ISO_NAME}"
	rm -f "${ISO_PATH}"
	xorriso -as mkisofs \
		-iso-level 3 \
		-full-iso9660-filenames \
		-rock -joliet -joliet-long \
		-V "VALEOS_${VERSION//./_}" \
		-A "ValeOS ${VERSION} live ISO" \
		-p "Valekuriel" \
		-publisher "Valekuriel" \
		-b boot/grub/bios.img \
		-no-emul-boot -boot-load-size 4 -boot-info-table --grub2-boot-info \
		-eltorito-alt-boot \
		-e boot/grub/efi.img \
		-no-emul-boot \
		-isohybrid-mbr "${grub_pc}/boot_hybrid.img" \
		-isohybrid-gpt-basdat \
		-o "${ISO_PATH}" "${ISO_TREE}"
}

stage_report() {
	local size_bytes size_human
	[[ -f "${ISO_PATH}" ]] || die "the ISO was not written"
	size_bytes="$(stat --printf='%s' "${ISO_PATH}")"
	size_human="$(du -h "${ISO_PATH}" | cut -f1)"
	sha256sum "${ISO_PATH}" | sed 's#  .*/#  #' > "${ISO_PATH}.sha256"

	msg "verifying the ISO"
	bash "${REPO_DIR}/build/check-iso.sh" "${ISO_PATH}" ||
		die "the ISO check failed: fix the problems above before using this ISO"

	cat <<-EOF

	ValeOS ${VERSION} image is ready.

	  file      ${ISO_PATH}
	  size      ${size_human} (${size_bytes} bytes)
	  checksum  ${ISO_PATH}.sha256
	  packages  ${ISO_PATH%.iso}.packages.txt

	Write it to a USB drive with:
	  sudo dd if=${ISO_NAME} of=/dev/sdX bs=4M status=progress oflag=sync

	EOF
}

# ---------------------------------------------------------------------------

main() {
	local arg
	for arg in "$@"; do
		case "${arg}" in
			--dry-run) DRY_RUN=1 ;;
			-h|--help) usage; exit 0 ;;
			*) die "unknown option: ${arg}" ;;
		esac
	done

	msg "ValeOS ${VERSION} (${ARCH}) build"
	validate_version
	check_arch
	if ! check_host_tools; then
		die "install the missing tools and run again"
	fi
	mkdir -p "${WORK_DIR}"
	check_disk

	if ((DRY_RUN)); then
		print_plan
		msg "dry run only: no image was built"
		exit 0
	fi

	require_root
	trap cleanup EXIT

	prepare_workdir
	stage_bootstrap
	stage_apt_setup
	mount_chroot
	stage_packages
	stage_files
	stage_extension
	stage_branding
	stage_initramfs
	stage_cleanup_rootfs
	unmount_chroot
	stage_squashfs_and_boot
	stage_iso
	stage_report

	if [[ "${VALEOS_KEEP_WORK:-0}" != "1" ]]; then
		msg "removing the build trees (set VALEOS_KEEP_WORK=1 to keep them)"
		rm -rf "${ROOTFS}" "${ISO_TREE}" "${WORK_DIR}/bootx64.efi"
	fi
}

main "$@"
