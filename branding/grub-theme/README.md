# GRUB theme

The ValeOS GRUB menu theme. `theme.txt` and its images are copied to
`/boot/grub/themes/valeos/` on the ISO when `theme.txt` exists. Without it,
`config/boot/grub.cfg` leaves the menu on the GRUB text theme, so a build
without the theme still boots.

The menu text uses `boot/grub/fonts/unicode.pf2`, which `grub.cfg` loads before
the theme, so the existing entries and translated menu labels keep their
glyphs. `background.png` (1280x800) carries the dark flat field, the angular frame,
the small pixel ValeOS wordmark and the amber rule. `menu_*.png` is the dark panel and
`select_*.png` is the amber selection for the current entry. The theme stays
flat: sharp corners, 1 px borders, no gradients or glow.
