# ValeOS 0.4.7 (Entwurf, nicht veröffentlicht)

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberfläche auf
dem Framebuffer (kein X11/Wayland), Partitionierung über libparted, Schutz
für erkannte Windows-Partitionen, Löschbestätigung durch Tippen von
`LOESCHEN`, Installation mit GRUB für UEFI und BIOS.

Dieser Entwurf ist nicht als Release veröffentlicht: kein Tag `v0.4.7`,
kein Release-Post. Die Datei beschreibt nur den Stand auf `main`.

Änderungen gegenüber 0.4.5:

- **UEFI-E2E repariert und blockierend:** Der Test scheiterte mit
  „CLICK NOT REGISTERED: install tile“. Die Klicks kamen an der richtigen
  Position an, aber die UEFI-Anzeige blieb auf dem GRUB-Bild stehen: `fbcon`
  verschiebt seinen Takeover bis zum ersten Text auf tty0
  (`fbcon: Deferring console take-over`); mit `quiet` und
  `console=ttyS0` kam keiner, also band `fbcon` nie an `bochs-drmdrmfb`, kein
  Modeset, Framebuffer blieb unsichtbar. BIOS hatte eine Textkonsole und
  funktionierte. Fix: `fbcon=nodefer` in allen Boot-Eintraegen plus
  `initcall_blacklist=simpledrm_platform_driver_init`; BIOS und UEFI nutzen
  denselben `bochs-drm`-Pfad, die falsche UEFI-`nomodeset`/`efifb`-Regel ist
  entfernt. QEMUs `screendump`, die VGA-Variante und `simpledrm` allein waren
  nicht die Ursache (0.4.6 war der unvollständige erste Versuch).
- **UEFI-Installation repariert:** Die neue ESP hieß „ValeOS EFI“; `parted -s`
  trennt an Leerzeichen und brach mit „invalid token: EFI“ ab. Jetzt
  `ValeOS-EFI`. Der UEFI-E2E laeuft damit bis zum installierten System
  (GRUB in `/EFI/ValeOS`, NVRAM-Eintrag, `BOOTX64.EFI`-Fallback).
- **Installer-Diagnose:** Bei einem Fehler stehen die letzten Zeilen des
  Installationsprotokolls zusaetzlich auf `ttyS0`.
- **Hintergrundbild-Auswahl:** Vier flache Muster aus Rechtecken in drei
  dunklen Tönen: Raster (Standard), Streifen, Blöcke, Ruhig. Kein Verlauf,
  keine Fotos, kein Glitzer. Die Hintergrund-Töne Dunkelgrau
  (`#1c1b19`/`#232120`), Anthrazit und Warm färben das Muster mit.
- **Freie Akzentfarben:** 8 Palettenfarben (Bernstein `#d9a441` als
  Standard, Rot, Grün, Blau, Violett, Orange, Türkis, Sand) und eine eigene
  RGB-Farbe mit -/+ Schritten pro Kanal. Zu dunkle Farben werden auf eine
  lesbare Mindesthelligkeit aufgehellt, Schwarz fällt auf Bernstein zurück.
  Die Akzentfarbe wird zur Laufzeit auf die ganze Oberfläche angewendet
  (Statusleiste, Startmenü, Kacheln, Fensterknöpfe, Symbole, Aufgabenleiste,
  Deko).
- **Einstellungen erweitert:** Neue Reihen für Hintergrundbild und Akzent,
  RGB-Steuerung mit Vorschau und Hex-Wert. `pattern=` und `accent=` werden
  in `settings.conf` gespeichert; alte Einstellungsdateien bleiben gültig.
- **Tests:** Unit-Tests für Muster-/Akzentlogik und das neue
  Einstellungsformat; E2E-Schritte für Muster, Akzentfarbe, eigene Farbe
  und Schließen der Einstellungen in BIOS und UEFI.
- Version 0.4.7. Alle Funktionen aus 0.4.5 bleiben.

Bekannte Einschränkungen (offen):

- `VGA` und `virtio-vga` unter OVMF sowie ein sichtbares QEMU-Fenster sind
  nicht getestet; UEFI ist headless mit `bochs-display` getestet, BIOS mit
  Standard-`VGA`.
- Eigene Akzentfarben werden im E2E nur über einen RGB-Schritt geprüft;
  extreme Werte decken Unit-Tests ab.
- Animierte Hintergründe: Vorschau mit sechs Punkten; ein volles
  animiertes Hintergrundsystem (wie NyArch) ist nur vorbereitet.
- Sperrbildschirm hat noch keine Passwortabfrage.
- App-Store bleibt Platzhalter (Flathub folgt).
- Kein Start von echtem Windows getestet (nur Erkennung/Eintrag).
- Kein 32-Bit-Build; getestet ist x86_64.
- Kein Tag, kein Release, Repo bleibt privat.
