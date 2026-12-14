# Branding

Placeholders for ValeOS branding. No art is in the repository yet.

| Path | Use |
| --- | --- |
| `os-release` | image identity, installed to `/etc/os-release` |
| `grub-theme/` | GRUB menu theme, copied to the ISO when `theme.txt` exists |
| `plymouth/` | boot splash theme, not used yet |
| `logo/` | logo and icon source files, not used yet |

The publisher name is Valekuriel. Do not add personal names to these files.

## GRUB theme

Put a `theme.txt` and its images in `grub-theme/`. The build then copies the
directory to `/boot/grub/themes/valeos/` on the ISO, and the menu in
`config/boot/grub.cfg` uses it. Without a `theme.txt` the menu uses the GRUB
text theme, so a build always works.
