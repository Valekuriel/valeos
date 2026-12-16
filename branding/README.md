# Branding

The ValeOS look: flat and angular, warm dark gray (`#1c1b19` / `#232120`),
one amber accent (`#d9a441`), light warm gray text (`#e8e2d8`). No gradients,
no glow, thin 1 px lines and sharp corners.

| Path | Use |
| --- | --- |
| `os-release` | image identity, installed to `/etc/os-release` |
| `grub-theme/` | GRUB menu theme, copied to the ISO when `theme.txt` exists |
| `plymouth/` | boot splash theme, copied to `/usr/share/plymouth/themes/valeos/` and made the default alternative |
| `logo/` | one mark: SVG and PNG at 512x512 and 128x128 |

The publisher name is Valekuriel. Do not add personal names to these files.

## GRUB theme

Put a `theme.txt` and its images in `grub-theme/`. The build then copies the
directory to `/boot/grub/themes/valeos/` on the ISO, and the menu in
`config/boot/grub.cfg` uses it. Without a `theme.txt` the menu uses the GRUB
text theme, so a build always works.

## Plymouth splash

The Plymouth theme lives in `plymouth/`. The build copies it to
`/usr/share/plymouth/themes/valeos/` and the branding hook makes it the
default plymouth alternative, so `update-initramfs` puts it into the initramfs
for BIOS and UEFI boots.

## Logo

`logo/valeos-mark.svg` is the source of the mark: five sharp amber signal bars
whose top edge forms a V and whose heights form a level line. The PNG copies
are transparent and work on the dark background, the installer tile and the
wallpaper. No personal name appears in the artwork.
