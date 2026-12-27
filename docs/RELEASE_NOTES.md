# ValeOS 0.3.9 (Test-ISO)

Testbares ISO des neuen ValeOS: Alpine-3.22-Basis mit Linux-LTS, eigene
LVGL-Oberflaeche ohne X11/Wayland, Partitionierer auf Basis von libparted im
root-Dienst `valeosd`, Schutzklassen, Sicherung der Partitionstabelle,
Loeschbestaetigung mit `LOESCHEN`, Installation auf eine geloeschte Partition
und GRUB fuer UEFI und BIOS.

Enthalten: `valeos-<version>-amd64.iso` (BIOS+UEFI, hybrid), `.sha256`,
`TESTING.md` (kurze Testanleitung).

Automatisch geprueft in QEMU (headless): Live-Boot in BIOS und UEFI bis zur
Oberflaeche, BIOS- und UEFI-Installation mit Loeschen und Bestaetigung, Start
des installierten Systems ohne ISO.

Bekannte Grenzen: kein Secure Boot, Windows-Booten nicht mit echtem Windows
getestet, VirtualBox headless in der Build-Umgebung nicht testbar (kein
`/dev/vboxdrv`), Store/Flatpak nur vorbereitet. Abweichung vom urspruenglichen
Plan: Build mit Alpine-3.22-Paketen und `linux-lts` statt Buildroot
(siehe docs/ARCHITECTURE.md).
