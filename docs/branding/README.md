# Branding screenshots

Proof that the ValeOS branding reaches the boot and login screens. Each image
is a headless QEMU screendump, downscaled from 1280x800 to 960x600 PNG and kept
under 300 KB.

| File | Screen | Firmware |
| --- | --- | --- |
| `grub-bios.png` | GRUB menu with the ValeOS theme | BIOS |
| `grub-uefi.png` | GRUB menu with the ValeOS theme | UEFI (OVMF) |
| `plymouth-bios.png` | Plymouth boot splash | BIOS |
| `plymouth-uefi.png` | Plymouth boot splash | UEFI (OVMF) |
| `plymouth-reboot.png` | Plymouth splash during reboot | BIOS |
| `plymouth-shutdown.png` | Plymouth splash during shutdown | BIOS |
| `plymouth-password.png` | Plymouth password prompt below the progress line | BIOS |
| `gdm-bios.png` | GDM login screen with the ValeOS background | BIOS |
| `gdm-uefi.png` | GDM login screen with the ValeOS background | UEFI (OVMF) |

## How they were taken

Both boots used `qemu-system-x86_64` with KVM, the `q35` machine, a virtio GPU
and a VNC server bound to `127.0.0.1` only. UEFI used OVMF 4M firmware.

- **GRUB and Plymouth:** captured with the QEMU monitor `screendump` command
  during boot, so the short splash is not missed.
- **Reboot and shutdown:** inside the running live desktop, a terminal ran
  `sudo systemctl reboot` and `sudo systemctl poweroff` while the QEMU monitor
  saved framebuffer dumps. Both show the same splash as boot.
- **Plymouth password prompt:** the live ISO uses autologin, so no Plymouth
  prompt appears normally. For this screenshot, the stock kernel and initrd
  from the ISO booted with a test-only initrd hook that called
  `/usr/bin/plymouth ask-for-password --prompt password` right after
  `plymouth --show-splash`. The theme draws the prompt text below the line.
  The shipped initrd was not changed.
- **GDM:** the live ISO logs the `valeos` user in automatically. For this
  screenshot, autologin was disabled in the running live session
  (`rm /etc/gdm3/custom.conf` followed by `systemctl restart gdm`) so the GDM
  greeter stays on screen. The shipped ISO keeps autologin enabled.
- **Smaller screens:** the GRUB theme and the Plymouth theme were also checked
  in headless QEMU at 1024x768 and 800x600. The GRUB mark is a fixed-size image
  component on a flat background, so it keeps its shape and the menu text stays
  readable. Plymouth keeps the centered mark, line and prompt inside the
  screen.
- The live desktop uses the same static wallpaper at
  `/usr/share/backgrounds/valeos/valeos-default.png` and the same palette as
  the animated sample in `/usr/share/backgrounds/valeos/animated/`.

The ISO used was `valeos-0.0.0-amd64.iso`, size 1682915328 bytes, sha256
`9ebc7e8f6b1ca8566010751f6d378dd8ac13f88600c50956ebbcb0541dbd138c`.
It includes `plymouth-label`, which removes the initramfs `label-pango.so`
warning. The GRUB screenshots show the current flat theme with the separate
logo image; the boot splash is unchanged: the static mark, line and background
are the same, and only the moving amber fill position differs between frames.
