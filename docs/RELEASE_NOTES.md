# ValeOS 0.4.2 (Test-ISO)

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberflaeche auf
dem Framebuffer (kein X11/Wayland), Partitionierung ueber libparted, Schutz
fuer erkannte Windows-Partitionen, Loeschbestaetigung durch Tippen von
`LOESCHEN`, Installation mit GRUB fuer UEFI und BIOS.

Enthalten: `valeos-0.4.2-amd64.iso` (BIOS+UEFI, hybrid), `.sha256`,
`docs/TESTING.md` (kurze Testanleitung).

Automatisch geprueft in QEMU (headless): Live-Boot in BIOS und UEFI bis zur
Shell, BIOS-Installation mit Loeschen und Bestaetigung, Erfolgsseite und
Start des installierten Systems ohne ISO.

Bekannte Einschraenkungen:

- UEFI: Kernel, Treiber und Shell starten, die sichtbare Anzeige unter
  OVMF/QEMU ist aber noch nicht bestaetigt (Screenshot bleibt auf dem
  GRUB-Text stehen). Der UEFI-E2E-Lauf ist deshalb nicht blockierend.
- Ein echter Start von Windows ist nicht getestet (nur Erkennung/Eintrag).
- Secure Boot ist aus; VirtualBox headless war im Build-Umfeld nicht testbar.

Bitte zuerst im BIOS-Modus mit leerer Testplatte ausprobieren.
