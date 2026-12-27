# ValeOS 0.4.4 (Entwurf, nicht veröffentlicht)

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberfläche auf
dem Framebuffer (kein X11/Wayland), Partitionierung über libparted, Schutz
für erkannte Windows-Partitionen, Löschbestätigung durch Tippen von
`LOESCHEN`, Installation mit GRUB für UEFI und BIOS.

Dieser Entwurf ist nicht als Release veröffentlicht: kein Tag `v0.4.4`,
kein Release-Post. Die Datei beschreibt nur den Stand auf `main`.

Änderungen gegenüber 0.4.3:

- Desktop statt Einzel-Startseite:
  - dünne Statusleiste oben mit VALEOS, aktivem Programm, Wochentag, Datum,
    Uhrzeit, Firmware (BIOS/UEFI) und Modus (Live/Installiert),
  - Windows-10-Leiste unten mit Start-Knopf links, Knöpfen für offene
    Programme daneben sowie Netzstatus und Uhr rechts,
  - Startmenü links (nicht mittig) mit Suchfeld, Kachelraster (2 Spalten,
    Titel 20 px + Untertitel 14 px) und Neu starten/Ausschalten.
- Fenster mit Apple-Details: drei Knöpfe oben links (rot ×, gelb −, grün
  □), Titelzeile, Ziehen per Maus, Minimieren, Wiederherstellen über die
  Taskbar, Maximieren, Schließen.
- Programme als Fenster: Installation/Laufwerke (bisheriger Ablauf),
  Systemübersicht und App-Store-Platzhalter.
- Suche im Startmenü filtert die Kacheln; funktioniert mit physischer
  Tastatur (evdev) und zeigt ein × zum Leeren.
- Hover-Rahmen in Bernstein für Kacheln, Knöpfe, Titelknöpfe, Taskbar und
  Start-Knopf; keine toten Ecken im Startmenü.
- Neue reine Host-Logik `src/ui_logic.c/.h` für Filter, Textvergleich,
  Fenstergeometrie und Uhr/Datum mit Unit-Tests `tests/test_ui_logic.c`.
- Stil unverändert: flach, kantig, Dunkelgrau `#1c1b19`/`#232120`,
  Bernstein `#d9a441`, keine runden glänzenden Flächen.

Automatisch geprüft in QEMU (headless): Live-Boot in BIOS und UEFI bis zur
Shell, BIOS-Ablauf mit Startmenü, Tastatursuche, Fenster ziehen,
minimieren/wiederherstellen/schließen, Start-Knopf, Installation mit
Löschen und Bestätigung, Erfolgsseite und Start des installierten Systems
ohne ISO. Dazu Host-Unit-Tests der Oberflächenlogik.

Bekannte Einschränkungen:

- UEFI: Kernel, Treiber und Shell starten, die sichtbare Anzeige unter
  OVMF/QEMU ist aber noch nicht bestätigt (Screenshot bleibt auf dem
  GRUB-Text stehen). Der UEFI-E2E-Lauf ist deshalb nicht blockierend.
- App-Store bleibt Platzhalter; Flathub folgt als nächstes Stück.
- Kein Startmenü-Eintrag zum Sortieren/Anheften eigener Programme.
- Ein echter Start von Windows ist nicht getestet (nur Erkennung/Eintrag).
- Secure Boot ist aus; VirtualBox headless war im Build-Umfeld nicht testbar.

Bitte zuerst im BIOS-Modus mit leerer Testplatte ausprobieren.
