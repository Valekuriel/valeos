# How the image is put together

## Boot chain

1. BIOS or UEFI firmware reads the ISO.
2. GRUB starts from the El Torito boot image:
   - BIOS: `boot/grub/bios.img`, built with `grub-mkstandalone`.
   - UEFI: `boot/grub/efi.img`, a FAT16 image with `EFI/BOOT/BOOTX64.EFI`.
   Both images carry a small `grub.cfg` that finds `/boot/grub/grub.cfg` on the
   ISO and hands over to it. This keeps the theme and the menu on the ISO,
   where they are easy to change.
3. The menu boots `/live/vmlinuz` with `/live/initrd.img` and `boot=live`.
4. live-boot mounts `/live/filesystem.squashfs` (zstd) as the root file system
   and live-config creates the live user `valeos`, named in
   `/etc/live/config.conf` and in the boot parameters.
5. GDM logs `valeos` in automatically and GNOME starts.

The ISO is a hybrid image: it boots from a CD/DVD, from a USB drive in BIOS
mode and from a USB drive in UEFI mode.

## Package policy

`config/packages.list` is the only package list. The build installs it with
`--no-install-recommends`, so a package brings what it needs and nothing more.

`config/apt/preferences` pins packages that must never appear at priority -1:

- `snapd`, `snap-confine`
- `ubuntu-desktop`, `ubuntu-desktop-minimal`, `ubuntu-session`
- `ubuntu-report`, `ubuntu-pro-client`, `ubuntu-advantage-tools`
- `firefox`, `thunderbird`
- `yaru-theme-*`
- `gnome-software`, `gnome-software-plugin-snap`
- `popularity-contest`, `apport`, `whoopsie`

A pin at -1 stops apt from installing the package even as a dependency. If a
package needs one of them, the build fails with a clear apt error instead of
quietly adding Ubuntu software. After the install, the build also checks the
package database and fails if a blocked package is there.

`gnome-shell` in Ubuntu depends on `ubuntu-wallpapers`. It is a hard
dependency, so it stays installed. The branding hook deletes the artwork and
the GNOME background definitions that point at it, and ValeOS sets its own
wallpaper.

## Image layout

```
/boot/grub/grub.cfg              menu, translated with the version
/boot/grub/bios.img              BIOS boot image
/boot/grub/efi.img               UEFI boot image
/boot/grub/themes/valeos/        optional theme, from branding/grub-theme
/live/vmlinuz                    kernel
/live/initrd.img                 initramfs with live-boot
/live/filesystem.squashfs        zstd squashfs
/live/filesystem.size            size in bytes
/.disk/info                      image name and date
```

Inside the image:

```
/etc/live/config.conf            live user, hostname, locale
/etc/gdm3/custom.conf            autologin for the live user
/etc/dconf/db/local.d/00-valeos  desktop defaults, Hanabi under its real path
/etc/os-release                  ValeOS identity
/usr/share/backgrounds/valeos/   wallpapers, static and animated
/usr/share/valeos/music/         live session music
/usr/lib/valeos/                 helper scripts
/usr/lib/systemd/user/           music and first-login services
/etc/xdg/autostart/              the background chooser at login
/usr/share/gnome-shell/extensions/hanabi-extension@jeffshee.github.io/
/etc/calamares/                  installer settings and modules
/usr/share/calamares/branding/valeos/   installer branding
/usr/share/applications/valeos-install.desktop  installer launcher
/usr/share/valeos/desktop/       the same launcher, for the desktop icon
```

## Additions that come later

## Live desktop and installer

GDM logs the live user `valeos` in and GNOME starts. Two extensions are on from
the start: Ding (desktop icons) and Ubuntu Dock (the dock). The desktop
defaults come from the system dconf database, so they apply to the live user
and to users created later.

Hanabi (the animated wallpaper) is enabled at login by
`/usr/lib/valeos/wallpaper.sh`, and only when it has checked that the video
plays. Hanabi draws the video with a program of its own that opens a window
and depends on the shell to hide it; a video that cannot play gives a window
over the desktop instead of a wallpaper. The script sets the static wallpaper
first, so the desktop always has a background, and it logs one line either
way. The static wallpaper is the background of every boot; when the image for
it is missing from the squashed root, `build/check-iso.sh` fails the ISO,
because a missing image is a black desktop.

At first login, `valeos-first-login.service` copies the **Install ValeOS**
launcher to the desktop and marks it trusted, so one click starts the
installer without a warning. The same launcher is in the dock through
`favorite-apps`.

`/usr/lib/valeos/install-now` starts the live music and then runs Calamares as
root. Calamares is a Qt program and must reach the display of the session, so
the launcher hands the display variables to `env(1)` instead of using
`sudo -E`, which the default sudo setting refuses. Root comes from
`/etc/sudoers.d/valeos-live` (passwordless sudo for the live user) with
`pkexec` and `/etc/polkit-1/rules.d/49-valeos-live-installer.rules` as the
second way. The launcher keeps the output in
`~/.local/state/valeos/installer.log` and shows a dialog when Calamares exits
within ten seconds with an error, so a click never fails silently. Both live
privilege files are removed from the installed system by
`/usr/lib/valeos/post-install.sh`.

Calamares unpacks `/run/live/rootfs/filesystem.squashfs`, writes fstab and
crypttab, creates the user, installs GRUB for BIOS or UEFI, rebuilds the
initramfs, enables gdm3 and runs `/usr/lib/valeos/post-install.sh`. That
script copies the wallpaper set into the new user's home and removes the live
installer entry points and the live music from the installed system.

The installer configuration lives in `config/calamares/`. See
`config/installer/README.md` for the module list.

**Extras client.** The image stays small. Tools that are not needed on day one
come from GitHub releases through a small client. See `extras/README.md`.

**Branding.** `branding/` holds placeholders for the GRUB theme, the plymouth
splash and the logo. `branding/os-release` is in use now.
