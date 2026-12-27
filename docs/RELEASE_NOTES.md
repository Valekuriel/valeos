# ValeOS 0.4.7 (Entwurf, nicht veröffentlicht)

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberfläche auf
dem Framebuffer (kein X11/Wayland), Partitionierung über libparted, Schutz
für erkannte Windows-Partitionen, Löschbestätigung durch Tippen von
`LOESCHEN`, Installation mit GRUB für UEFI und BIOS.

Dieser Entwurf ist nicht als Release veröffentlicht: kein Tag `v0.4.7`,
kein Release-Post. Die Datei beschreibt nur den Stand auf `main`.

Änderungen gegenüber 0.4.5:

- **UEFI-E2E repariert und blockierend:** Der Test scheiterte mit
  „CLICK NOT REGISTERED: install tile“, weil QEMUs `screendump` (8.2) unter
  OVMF immer das alte GRUB-Bild zurücklieferte, obwohl der Gast die
  Oberfläche zeichnete (Seriell-Log: `fb 1280x800 32bpp`, `bochs-drmdrmfb`,
  laufende Flushes). Erste Annahme war `virtio-vga`; der Wechsel auf
  Standard-VGA allein brachte unter UEFI nichts. Der UEFI-Lauf nutzt jetzt
  `-device bochs-display` (lineare Framebuffer-Grafikkarte ohne alte
  VGA-Oberfläche, OVMF/QemuVideoDxe, Linux `bochs-drm`), der BIOS-Lauf bleibt
  bei Standard-VGA. Der UEFI-E2E-Schritt hat kein `continue-on-error` mehr
  und muss grün sein. 0.4.6 war der unvollständige erste Versuch dazu.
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

- `VGA` und `virtio-vga` unter OVMF mit sichtbarem QEMU-Fenster sind nicht
  getestet; die Screenshot-Aufnahme unter QEMU 8.2 ist auf diesen Pfaden
  unzuverlässig.
- Eigene Akzentfarben werden im E2E nur über einen RGB-Schritt geprüft;
  extreme Werte decken Unit-Tests ab.
- Animierte Hintergründe: Vorschau mit sechs Punkten; ein volles
  animiertes Hintergrundsystem (wie NyArch) ist nur vorbereitet.
- Sperrbildschirm hat noch keine Passwortabfrage.
- App-Store bleibt Platzhalter (Flathub folgt).
- Kein Start von echtem Windows getestet (nur Erkennung/Eintrag).
- Kein 32-Bit-Build; getestet ist x86_64.
- Kein Tag, kein Release, Repo bleibt privat.
