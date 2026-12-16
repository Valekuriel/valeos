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
| `gdm-bios.png` | GDM login screen with the ValeOS background | BIOS |
| `gdm-uefi.png` | GDM login screen with the ValeOS background | UEFI (OVMF) |

## How they were taken

Both boots used `qemu-system-x86_64` with KVM, the `q35` machine, a virtio GPU
and a VNC server bound to `127.0.0.1` only. UEFI used OVMF 4M firmware.

- **GRUB and Plymouth:** captured with the QEMU monitor `screendump` command
  during boot, so the short splash is not missed.
- **GDM:** the live ISO logs the `valeos` user in automatically. For this
  screenshot, autologin was disabled in the running live session
  (`rm /etc/gdm3/custom.conf` followed by `systemctl restart gdm`) so the GDM
  greeter stays on screen. The shipped ISO keeps autologin enabled.
- The live desktop uses the same static wallpaper at
  `/usr/share/backgrounds/valeos/valeos-default.png` and the same palette as
  the animated sample in `/usr/share/backgrounds/valeos/animated/`.

The ISO used was `valeos-0.0.0-amd64.iso`, size 1667891200 bytes, built from
the commit that adds these screenshots' supporting fixes.
