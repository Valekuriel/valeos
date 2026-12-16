# Installer

The live image carries **Calamares 3.3** with the ValeOS settings. The flow is
the Ubuntu flow: welcome, language, keyboard, partitioning, user, summary,
install, finish.

## What is wired

| Part | File |
| --- | --- |
| Module order and instances | `config/calamares/settings.conf` |
| Partitioning, automatic and manual, LUKS | `config/calamares/modules/partition.conf` |
| GRUB for BIOS and UEFI | `config/calamares/modules/bootloader.conf` |
| Mount /proc, /sys, /dev, /run and UEFI variables | `config/calamares/modules/mount.conf` |
| Copy the squashfs to the target | `config/calamares/modules/unpackfs.conf` |
| Locale and keyboard | `locale.conf`, `keyboard.conf` |
| User creation with Ubuntu groups | `users.conf` |
| First page and last page | `welcome.conf`, `finished.conf` |
| Installed system settings | `grubcfg.conf`, `fstab.conf`, `machineid.conf`, `initramfs.conf`, `displaymanager.conf`, `services-systemd.conf`, `luksbootkeyfile.conf` |
| Wallpapers into the new system | `hooks/10-install-wallpapers.sh` |
| Music when the installer starts | `hooks/20-start-music.sh` |
| Cleanup of the installed system | `hooks/30-post-install.sh` |
| Branding | `config/calamares/branding/valeos/branding.desc` |

`build/build-iso.sh` reads `packages.list` here and copies the Calamares tree
into the image. The hooks are installed as `/usr/lib/valeos/copy-wallpapers.sh`,
`/usr/lib/valeos/start-music.sh` and `/usr/lib/valeos/post-install.sh`.

## Defaults

- Partitioning starts on **Erase disk**, with swap off. The user can choose
  "install alongside", "replace a partition" or manual partitioning.
- LUKS is offered in automatic and manual partitioning. The generation is
  LUKS 1, which boots with GRUB on BIOS and UEFI without extra work.
- The filesystem is ext4.
- Root password is disabled, the new user is in `sudo`.
- The installed system keeps the ValeOS wallpapers, the desktop defaults and
  the Hanabi animated wallpaper. It does not keep the installer launcher or
  the live music.

## Unattended installs

The settings are ready for a scripted run: partitioning is preselected,
`prompt-install` is off and no page needs network access. Calamares 3.3 has no
preseed or fully unattended mode, so a person still clicks through the pages.
A truly hands-off install needs one of these, both a later piece:

1. A preset file generated before the run (user name, disk, passphrase) with
   a small front end that fills the Calamares answers.
2. A separate `shellprocess`-only install path that partitions, unpacks and
   installs GRUB without Calamares.

## Minimum disk size

`modules/welcome.conf` and `modules/partition.conf` both set
`requiredStorage: 3.5` (GiB). Calamares uses it for the space warning on the
welcome page and for the disk-size check in the partition module, so a disk
that is too small cannot be selected for installation.

## Not done yet

- Fully unattended installation (see above).
