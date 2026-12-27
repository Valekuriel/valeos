# ValeOS testen (0.4.5)

Stand: 28.12.2026. Getestet wird headless in QEMU (SeaBIOS und OVMF/UEFI).

## ISO in einer VM starten (BIOS, empfohlen)

- VM mit 2 GB RAM, 20 GB leerer Platte (RAW/qcow2), ISO als CD/DVD, BIOS/SeaBIOS.
- 5 Sekunden warten oder Enter drücken: "ValeOS 0.4.5 starten".
- Nach dem Start erscheint der Desktop: dünne Statusleiste oben, Leiste unten
  (Start, offene Programme, Netzstatus, Uhr), Startmenü links mit Gruppen,
  Suche, sieben Kacheln mit Symbolen und Neu starten/Ausschalten. Hinter dem
  Menü: dunkler Hintergrund mit feinem Raster, Desktop-Symbole links.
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
5. Einstellungen: Hintergrund-Ton (Dunkelgrau/Anthrazit/Warm), Uhrzeit-Format
   (24/12 Stunden), bewegter Hintergrund (An/Aus). Änderungen gelten sofort,
   ein Toast bestätigt, die Datei wird gespeichert. Akzent bleibt Bernstein.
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
    oder physische Tastatur), „LOESCHEN & INSTALLIEREN“ bestätigen. Der
    Fortschrittsbalken läuft, „Läuft seit N s“ zählt mit; das Fenster bleibt
    bedienbar. Danach Erfolgsseite mit bernsteinfarbenem „Neu starten“.
11. Neu starten und ISO entfernen: das installierte System bootet von der
    Platte und zeigt wieder Desktop und Startmenü.

Hinweis: Windows-Partitionen werden erkannt und geschützt; eine echte
Windows-Installation startet der Test nicht.

## In einer VM starten (UEFI)

- OVMF/UEFI ohne Secure Boot, ISO als CD/DVD.
- GRUB-Eintrag "ValeOS 0.4.5 starten" wählen.
- Stand 0.4.5: Kernel, Treiber und Shell starten unter UEFI, die sichtbare
  Ausgabe unter OVMF/QEMU ist aber weiterhin nicht bestätigt (Screenshot
  bleibt auf dem GRUB-Text stehen). Der UEFI-E2E-Lauf ist nicht blockierend.
- Wenn die Anzeige unter UEFI schwarz bleibt: Eintrag
  "Sichere Grafik (nomodeset)" versuchen.

## Automatische Tests (GitHub Actions)

- Host-Unit-Tests der Oberflächenlogik (`tests/test_ui_logic.c`): Filter,
  Fenstergeometrie/Clamping, Snap-Rechtecke, Größen-Clamping, Raster-
  Navigation, Uhrzeit (24h/12h), Datum, Einstellungen lesen/schreiben,
  Textvergleich inkl. Umlauten; gebaut mit `-Werror`.
- Host-Benchmark (`tests/bench_host.sh`): echte UI-Schleife gegen einen
  Fake-Framebuffer; misst Aufweckvorgänge, Flushes, Pixel und RSS. Läuft in
  der CI nach dem Userland-Build.
- QEMU BIOS- und UEFI-Smoke: Live-ISO bootet bis zur Shell.
- QEMU BIOS-E2E (blockierend): Startmenü, Tastatursuche, Einstellungen
  (12h-Uhr, Hintergrund-Ton), Desktop-Symbol, Größe ziehen, Super+Rechts
  andocken, Rechtsklick-Kontextmenü + Esc, Super-Startmenü, Pfeilauswahl,
  Sperren/Entsperren, danach der bisherige Ablauf mit Install-Kachel,
  Fenster ziehen, minimieren, wiederherstellen, schließen, Start-Knopf,
  Löschen mit Bestätigung, Installation, Erfolgsseite, Neustart ins
  installierte System ohne ISO.
- QEMU UEFI-E2E: derselbe Ablauf mit GPT und ESP (nicht blockierend).
- Ein privates Release mit ISO, `.sha256` und dieser Anleitung entsteht nur
  bei Tag `v*`; für 0.4.5 ist kein Tag und kein Release vorgesehen.

## Was nicht geprüft ist

- Sichtbare UEFI-Ausgabe unter OVMF/QEMU (offen).
- Start von echtem Windows (nur Erkennung und Eintrag).
- VirtualBox headless (im Build-Umfeld nicht verfügbar).
- Echte schwache 32-Bit-Hardware; Messungen laufen auf dem Host und in QEMU
  mit TCG (Werte in `docs/PERFORMANCE.md`).
