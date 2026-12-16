# GRUB theme

The ValeOS GRUB menu theme. `theme.txt` and its images are copied to
`/boot/grub/themes/valeos/` on the ISO when `theme.txt` exists. Without it,
`config/boot/grub.cfg` leaves the menu on the GRUB text theme, so a build
without the theme still boots.

`background.png` is the flat warm dark field. `logo.png` holds the mark, the
wordmark and the amber rule under it. It is placed by an `image` component at
its native size, so it keeps its shape on 1280x800, 1024x768, 800x600 and other
screen sizes instead of being stretched with the background. `menu_*.png` is
the dark panel and `select_*.png` is the amber selection for the current entry.
The menu text uses `boot/grub/fonts/unicode.pf2`, which `grub.cfg` loads before
the theme, so the existing entries and translated menu labels keep their
glyphs. The theme stays flat: sharp corners, 1 px borders, no gradients or glow.
