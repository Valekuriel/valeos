#!/bin/bash
# Runs inside the installed system, as root, before the initramfs step.
# Installed as /usr/lib/valeos/post-install.sh.
set -euo pipefail

# 1. Restore the real update-initramfs. live-tools diverts it to a wrapper
#    that disables the update while the live boot command line is visible.
#    Inside the target chroot /proc shows the live command line, so the
#    initramfs step that runs after this script would skip its work.
if [ -e /usr/sbin/update-initramfs.orig.initramfs-tools ]; then
	rm -f /usr/sbin/update-initramfs
	dpkg-divert --package live-tools --quiet --remove --rename \
		--divert /usr/sbin/update-initramfs.orig.initramfs-tools \
		/usr/sbin/update-initramfs
fi
if [ -e /usr/share/man/man8/update-initramfs.orig.initramfs-tools.8.gz ]; then
	rm -f /usr/share/man/man8/update-initramfs.8.gz
	dpkg-divert --package live-tools --quiet --remove --rename \
		--divert /usr/share/man/man8/update-initramfs.orig.initramfs-tools.8.gz \
		/usr/share/man/man8/update-initramfs.8.gz
fi

# 2. Give the new user the whole wallpaper set.
/usr/lib/valeos/copy-wallpapers.sh || true

# 3. Remove the live-installer entry points from the installed system, so the
#    desktop has no installer icon and the dock has no dead entry. The
#    launcher stays in /usr/share/applications as a hidden entry, so the
#    favourite in the desktop defaults resolves to nothing visible.
if [ -f /usr/share/applications/valeos-install.desktop ]; then
	cat > /usr/share/applications/valeos-install.desktop << 'EOF'
[Desktop Entry]
Type=Application
Name=Install ValeOS
Exec=/usr/lib/valeos/install-now
Icon=calamares
Hidden=true
NoDisplay=true
EOF
fi

rm -f /usr/lib/valeos/install-now
rm -f "/etc/skel/Desktop/Install ValeOS.desktop"

# Put the App Store on the desktop of the installed system: new users get it
# from /etc/skel, the user created by the installer gets it now.
STORE_LAUNCHER="/usr/share/valeos/desktop/ValeOS App Store.desktop"
if [ -f "$STORE_LAUNCHER" ]; then
	mkdir -p /etc/skel/Desktop
	install -m 0755 "$STORE_LAUNCHER" "/etc/skel/Desktop/ValeOS App Store.desktop"
	for user_home in /home/*; do
		[ -d "$user_home" ] || continue
		mkdir -p "$user_home/Desktop"
		install -m 0755 "$STORE_LAUNCHER" "$user_home/Desktop/ValeOS App Store.desktop"
		chown -R "$(basename "$user_home")" "$user_home/Desktop"
	done
fi
rm -f /etc/skel/.config/systemd/user/graphical-session.target.wants/valeos-first-login.service
for user_home in /home/* /root; do
	rm -f "$user_home/.config/systemd/user/graphical-session.target.wants/valeos-first-login.service"
done
rm -f /usr/lib/systemd/user/valeos-first-login.service
rm -f /usr/lib/valeos/first-login.sh

# 4. The live music belongs to the live session only.
rm -f /usr/lib/systemd/user/valeos-live-music.service
rm -f /usr/lib/valeos/live-music.sh
rm -f /usr/lib/valeos/start-music.sh
rm -rf /usr/share/valeos/music

# 5. The installed system keeps the wallpapers, the Hanabi defaults, the
#    wallpaper watcher service (valeos-wallpaper-watch.service) and the
#    first-start browser dialog service (valeos-browser-setup.service).

# 6. Passwordless root and the polkit rule are for the live session only.
#    If the installed system kept them, its user would become root without a
#    password.
rm -f /etc/sudoers.d/valeos-live
rm -f /etc/polkit-1/rules.d/49-valeos-live-installer.rules

# 7. The installed system must not log in the live user automatically.
#    GDM reads /etc/gdm3/custom.conf.
if [ -f /etc/gdm3/custom.conf ]; then
	sed -i \
		-e 's/^[[:space:]]*AutomaticLoginEnable=.*/AutomaticLoginEnable=false/' \
		-e '/^[[:space:]]*AutomaticLogin=/d' \
		/etc/gdm3/custom.conf
fi

# 8. gdm3.service has no [Install] section; enable the display manager with the
#    link that GDM's own package postinst would write.
mkdir -p /etc/X11 /etc/systemd/system
printf '/usr/sbin/gdm3\n' > /etc/X11/default-display-manager
ln -sf /usr/lib/systemd/system/gdm3.service /etc/systemd/system/display-manager.service

# 9. The UEFI fallback loader needs a config. Calamares copies grubx64.efi
#    to EFI/BOOT/BOOTX64.EFI but no grub.cfg, so a firmware without a boot
#    entry stops at the GRUB prompt. Point the fallback at the installed menu.
if [ -d /boot/efi/EFI/BOOT ]; then
	cat > /boot/efi/EFI/BOOT/grub.cfg << 'EOF'
search --no-floppy --set=root --file /boot/grub/grub.cfg
if [ -f ($root)/boot/grub/grub.cfg ]; then
  set prefix=($root)/boot/grub
  configfile ($root)/boot/grub/grub.cfg
fi
EOF
fi

# 10. On an encrypted install, include the root key file in the initramfs.
#     Debian's cryptsetup hook copies a key file only when KEYFILE_PATTERN
#     matches it. Without this pattern the root mapping has no usable key at
#     boot and the initramfs stops waiting for the encrypted device.
if [ -f /etc/crypttab ] && grep -q '/crypto_keyfile.bin' /etc/crypttab; then
	if [ -f /etc/cryptsetup-initramfs/conf-hook ]; then
		sed -i 's|^#\?KEYFILE_PATTERN=.*|KEYFILE_PATTERN="/crypto_keyfile.bin"|' \
			/etc/cryptsetup-initramfs/conf-hook
		grep -q '^KEYFILE_PATTERN=' /etc/cryptsetup-initramfs/conf-hook ||
			printf 'KEYFILE_PATTERN="/crypto_keyfile.bin"\n' >> /etc/cryptsetup-initramfs/conf-hook
	fi
fi

echo "ValeOS post-install done"
