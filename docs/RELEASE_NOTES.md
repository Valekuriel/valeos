# ValeOS 0.4.3 (Test-ISO)

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberfläche auf
dem Framebuffer (kein X11/Wayland), Partitionierung über libparted, Schutz
für erkannte Windows-Partitionen, Löschbestätigung durch Tippen von
`LOESCHEN`, Installation mit GRUB für UEFI und BIOS.

Enthalten: `valeos-0.4.3-amd64.iso` (BIOS+UEFI, hybrid), `.sha256`,
`docs/TESTING.md` (kurze Testanleitung).

Änderungen gegenüber 0.4.2:

- Fußzeile, Systemseite und Dienst melden die echte Version aus `VERSION`
  (0.4.3) statt des fest eingebauten Stands 0.2.5.
- Startseite: alle vier Kacheln haben linksbündig einen klaren Titel
  (20 px) und einen kleineren Untertitel (14 px) mit Abstand.
- Eigene Montserrat-Schriften mit Latin-1: Umlaute werden richtig
  dargestellt (z. B. „Partition löschen, Platz nutzen“, „Flathub · folgt
  als nächstes Stück“, „Zurück“, „Bestätigung“).
- Mauszeiger: sichtbarer Software-Pfeil auf dem Framebuffer, der dem
  Zeiger folgt und keine Klicks abfängt.
- Boot-Ablauf: Kernel-Cursor auf der Textkonsole aus, der
  Oberflächenhintergrund wird vor dem Start des Dienstes gesetzt (kein
  schwarzes Aufblitzen), Zeichnen wird auf die echte Bildschirmgröße
  begrenzt.

Automatisch geprüft in QEMU (headless): Live-Boot in BIOS und UEFI bis zur
Shell, BIOS-Installation mit Löschen und Bestätigung, Erfolgsseite und
Start des installierten Systems ohne ISO.

Bekannte Einschränkungen:

- UEFI: Kernel, Treiber und Shell starten, die sichtbare Anzeige unter
  OVMF/QEMU ist aber noch nicht bestätigt (Screenshot bleibt auf dem
  GRUB-Text stehen). Der UEFI-E2E-Lauf ist deshalb nicht blockierend.
- Ein echter Start von Windows ist nicht getestet (nur Erkennung/Eintrag).
- Secure Boot ist aus; VirtualBox headless war im Build-Umfeld nicht testbar.

Bitte zuerst im BIOS-Modus mit leerer Testplatte ausprobieren.
