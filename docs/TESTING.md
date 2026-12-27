# ValeOS testen (0.4.7)

Stand: 28.12.2026. Getestet wird headless in QEMU (SeaBIOS und OVMF/UEFI).

## ISO in einer VM starten (BIOS, empfohlen)

- VM mit 2 GB RAM, 20 GB leerer Platte (RAW/qcow2), ISO als CD/DVD, BIOS/SeaBIOS.
- 5 Sekunden warten oder Enter drücken: "ValeOS 0.4.7 starten".
- Nach dem Start erscheint der Desktop: dünne Statusleiste oben, Leiste unten
  (Start, offene Programme, Netzstatus, Uhr), Startmenü links mit Gruppen,
  Suche, sieben Kacheln mit Symbolen und Neu starten/Ausschalten. Hinter dem
  Menü: dunkelgrauer Hintergrund mit flachem Raster, Desktop-Symbole links.
- Der Mauszeiger ist als Pfeil sichtbar und folgt der Maus.

## Ablauf in der Oberfläche

1. Startmenü: Kacheln sind in „System & Geräte“ und „Weitere Programme“
   gruppiert. Der Bereich scrollt (Mausrad, Ziehen, Pfeiltasten/Tab).
2. Suche: ins Suchfeld klicken und tippen (z. B. `sys`); die Kacheln filtern
   sich, das × leert die Suche. Enter öffnet die ausgewählte bzw. erste Kachel.
3. Kachel „Installieren“ öffnet das Fenster „Installation“; das Startmenü
   schließt sich. „System“, „Einstellungen“, „Hilfe“ und „App-Store“ öffnen
   eigene Fenster. „Sperren“ zeigt den Sperrbildschirm.
4. Fenster: Titelleiste ziehen verschiebt. An den linken/rechten Rand ziehen
   dockt halbseitig an, an den oberen Rand maximiert. Ecke unten rechts zieht
   die Größe. Drei Knöpfe oben links: schließen (rot), minimieren (gelb),
   maximieren (grün). Aufgabenleiste: Klick wechselt/minimiert/holt zurück;
   Überfahren zeigt eine Vorschau mit Titel und Zustand.
5. Einstellungen:
   - Hintergrund-Ton: Dunkelgrau (`#1c1b19`/`#232120`), Anthrazit, Warm.
   - Hintergrundbild: Raster, Streifen, Blöcke, Ruhig. Flache Muster aus
     Rechtecken in drei Tönen, kein Verlauf, keine Fotos, keine Effekte.
   - Uhrzeit-Format (24/12 Stunden), bewegter Hintergrund (An/Aus, sechs
     langsame Punkte als Vorschau).
   - Akzent: 8 feste Farben (Bernstein `#d9a441` als Standard, Rot, Grün,
     Blau, Violett, Orange, Türkis, Sand) plus eigene RGB-Farbe mit
     -/+ Schritten pro Kanal (je 16). Eigene Farben werden über eine
     Mindesthelligkeit lesbar gehalten; Bernstein bleibt Rückfall.
   - Alles gilt sofort für die ganze Oberfläche (Leisten, Menü, Fenster,
     Symbole, Hintergrund-Deko), ein Toast bestätigt, die Datei wird
     gespeichert. Nach einem Neustart sind Ton, Muster, Uhrformat, Animation
     und Akzent wieder gesetzt.
6. Desktop-Symbole: Installieren, System, Einstellungen, Sperren.
7. Rechtsklick auf den Desktop öffnet das Kontextmenü; Esc oder Klick daneben
   schließt es.
8. Tastatur: Super öffnet/schließt das Startmenü. Pfeiltasten wählen Kacheln,
   Enter öffnet. Tab/Shift+Tab wandert mit sichtbarem Fokusrahmen durch
   Knöpfe; Enter/Leertaste löst aus. Super+Pfeil dockt an/minimiert, Super+L
   sperrt, Alt+Tab wechselt Fenster, Alt+F4 schließt das aktive Fenster.
9. Sperrbildschirm: große Uhr/Datum; Klick, Enter oder Esc entsperrt (noch
   ohne Passwort).
10. Installation: „LÖSCHEN“ wählen, `LOESCHEN` tippen (Bildschirmtastatur
    oder physische Tastatur), „LÖSCHEN & INSTALLIEREN“ bestätigen. Der
    Fortschrittsbalken läuft, „Läuft seit N s“ zählt mit; das Fenster bleibt
    bedienbar. Danach Erfolgsseite mit bernsteinfarbenem „Neu starten“.
11. Neu starten und ISO entfernen: das installierte System bootet von der
    Platte und zeigt wieder Desktop und Startmenü.

Hinweis: Windows-Partitionen werden erkannt und geschützt; eine echte
Windows-Installation startet der Test nicht.

## In einer VM starten (UEFI)

- OVMF/UEFI ohne Secure Boot, ISO als CD/DVD.
- Grafikkarte: `-device bochs-display` (für UEFI) bzw. `-device VGA`
  (für BIOS). Beide nutzen den linearen Framebuffer und den `bochs-drm`-Treiber
  im Linux-Gast (1280x800, 32bpp); OVMF nutzt dafür QemuVideoDxe/GOP.
- GRUB-Eintrag "ValeOS 0.4.7 starten" wählen.
- Stand 0.4.7: Der UEFI-E2E-Lauf ist blockierend und prüft denselben Ablauf
  wie BIOS inklusive Screenshots, Installation und Start des installierten
  Systems.
- Warum nicht `VGA` oder `virtio-vga` unter UEFI: Der Gast bootet und zeichnet
  in beiden Fällen (Seriell-Log zeigt `fb 1280x800 32bpp`, `bochs-drmdrmfb`
  bzw. `virtio-gpudrmfb`), aber QEMUs `screendump` (Version 8.2) liefert unter
  OVMF weiter das alte GRUB-Bild („Booting 'ValeOS … starten'“) zurück. Der
  Test sah dadurch ein eingefrorenes Bild und meldete jeden Klick als „nicht
  angekommen“. Mit `bochs-display` gibt es keine alte VGA-Oberfläche mehr;
  `screendump` liest den aktuellen linearen Framebuffer. Auf echter Hardware
  und mit sichtbarem QEMU-Fenster sind diese Pfade davon nicht betroffen;
  getestet ist das hier nicht.
- Wenn die Anzeige unter UEFI schwarz bleibt: Eintrag
  "Sichere Grafik (nomodeset)" versuchen.

## Automatische Tests (GitHub Actions)

- Host-Unit-Tests der Oberflächenlogik (`tests/test_ui_logic.c`): Filter,
  Fenstergeometrie/Clamping, Snap-Rechtecke, Größen-Clamping, Raster-
  Navigation, Uhrzeit (24h/12h), Datum, Einstellungen lesen/schreiben
  (inklusive `pattern=` und `accent=`), Akzentfarben (Palette, Lesbarkeit,
  Aufhellung, Rückfall auf Bernstein), Textvergleich inkl. Umlauten; gebaut
  mit `-Werror`.
- Host-Benchmark (`tests/bench_host.sh`): echte UI-Schleife gegen einen
  Fake-Framebuffer; misst Aufweckvorgänge, Flushes, Pixel und RSS. Läuft in
  der CI nach dem Userland-Build.
- QEMU BIOS- und UEFI-Smoke: Live-ISO bootet bis zur Shell und liefert einen
  Screenshot.
- QEMU BIOS-E2E (blockierend): Startmenü, Tastatursuche, Einstellungen
  (12h-Uhr, Hintergrund-Ton Warm und zurück, Muster Blöcke, Akzent Grün und
  zurück auf Bernstein, eigene Farbe per R-Schritt, alles zurück, Schließen),
  Desktop-Symbol, Größe ziehen, Super+Rechts andocken, Rechtsklick-
  Kontextmenü + Esc, Super-Startmenü, Pfeilauswahl, Sperren/Entsperren,
  danach der bisherige Ablauf mit Install-Kachel, Fenster ziehen, minimieren,
  wiederherstellen, schließen, Start-Knopf, Löschen mit Bestätigung,
  Installation, Erfolgsseite, Neustart ins installierte System ohne ISO.
- QEMU UEFI-E2E (blockierend): derselbe Ablauf mit OVMF, GPT, ESP und
  `bochs-display`. Jeder Schritt prüft die Screenshots; der Klick auf die
  Install-Kachel muss ankommen.
- Ein privates Release mit ISO, `.sha256` und dieser Anleitung entsteht nur
  bei Tag `v*`; für 0.4.7 ist kein Tag und kein Release vorgesehen.

## Was nicht geprüft ist

- Start von echtem Windows (nur Erkennung und Eintrag).
- `virtio-vga`/`virtio-gpu` und `VGA` unter OVMF mit sichtbarem QEMU-Fenster
  (nur Screenshot-Aufnahme unter QEMU 8.2 ist dort unzuverlässig; siehe oben).
- Eigene Akzentfarben außerhalb des RGB-Schritts um 16 (z. B. sehr dunkle
  Ausgangswerte) nur über Unit-Tests, nicht im E2E-Lauf.
- VirtualBox headless (im Build-Umfeld nicht verfügbar).
- Echte schwache 32-Bit-Hardware; Messungen laufen auf dem Host und in QEMU
  mit TCG (Werte in `docs/PERFORMANCE.md`).
