# Plymouth theme

Flat warm dark gray boot splash with the ValeOS mark and a small amber level
line under it. The same screen is used for BIOS and UEFI boots and stays on
screen for shutdown and reboot. No boot messages scroll on it; a password
prompt, when needed, is drawn below the line in warm gray with amber bullets.

`valeos.plymouth` selects the script plugin; `valeos.script` draws
`valeos-mark.png`, `progress-track.png` and `progress-fill.png`. The build
copies the directory to `/usr/share/plymouth/themes/valeos/` and the branding
hook makes it the default plymouth alternative. `update-initramfs` then puts
it into the initramfs for both boot paths.
