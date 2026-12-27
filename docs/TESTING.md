# ValeOS testen (0.4.4)

Stand: 27.12.2026. Getestet wurde headless in QEMU (SeaBIOS und OVMF/UEFI).

## ISO in einer VM starten (BIOS, empfohlen)

- VM mit 2 GB RAM, 20 GB leerer Platte (RAW/qcow2), ISO als CD/DVD, BIOS/SeaBIOS.
- 5 Sekunden warten oder Enter drücken: "ValeOS 0.4.4 starten".
- Nach dem Start erscheint der Desktop: dünne Statusleiste oben (VALEOS,
  aktives Fenster, Datum, Uhrzeit, Firmware, Modus), Leiste unten (Start,
  offene Programme, Netzstatus, Uhr) und das Startmenü links mit Suche,
  vier Kacheln und Neu starten/Ausschalten.
- Der Mauszeiger ist als Pfeil sichtbar und folgt der Maus.
- Kein Secure Boot. Kein Windows auf der Testplatte nötig.

## Ablauf in der Oberfläche

1. Mit der Maus über Kacheln, Knöpfe und Taskbar-Einträge fahren: sichtbarer
   bernsteinfarbener Hover-Rahmen.
2. Suche im Startmenü: unten ins Suchfeld klicken und mit der physischen
   Tastatur tippen (z. B. `sys`) oder die Bildschirmtasten im Dialog nutzen.
   Die Kacheln filtern sich; das × leert die Suche.
3. Kachel "ValeOS installieren" anklicken: Das Fenster "Installation" öffnet
   sich, das Startmenü schließt.
4. Fenster ziehen (Titelleiste), minimieren (gelber Strich), über den
   Taskbar-Eintrag wiederherstellen, schließen (rotes ×), maximieren (grünes
   Quadrat).
5. Start-Knopf unten links öffnet und schließt das Startmenü. "System" und
   "App-Store" öffnen eigene Fenster; der App-Store ist ein Platzhalter.
6. Im Fenster "Installation" die Datenpartition auswählen und auf "LÖSCHEN"
   klicken.
7. Im Dialog `LOESCHEN` tippen (Bildschirmtastatur oder physische Tastatur),
   dann "LOESCHEN & INSTALLIEREN" bestätigen. "Abbrechen" führt zurück.
8. ValeOS kopiert das System, legt Boot-Partition und GRUB an und zeigt die
   Erfolgsseite mit bernsteinfarbenem "Neu starten".
9. Neu starten und die ISO entfernen: das installierte System bootet von
   der Platte und zeigt wieder den Desktop mit Startmenü.

Hinweis: Windows-Partitionen werden erkannt und geschützt; eine echte
Windows-Installation startet der Test nicht.

## In einer VM starten (UEFI)

- OVMF/UEFI ohne Secure Boot, ISO als CD/DVD.
- GRUB-Eintrag "ValeOS 0.4.4 starten" wählen.
- Stand 0.4.4: Der Kernel bootet unter UEFI, der Grafiktreiber ist aktiv und
  Oberfläche/Shell starten. Die sichtbare Ausgabe unter OVMF ist in QEMU
  jedoch noch nicht bestätigt (Screenshot blieb auf dem GRUB-Text stehen).
  Der UEFI-Test in der CI ist deshalb nicht blockierend.
- Wenn die Anzeige unter UEFI schwarz bleibt: Eintrag
  "Sichere Grafik (nomodeset)" versuchen.

## Automatische Tests (GitHub Actions)

- Host-Unit-Tests der Oberflächenlogik (`tests/test_ui_logic.c`): Filter,
  Fenstergeometrie/Clamping, Uhrzeit, Datum, Textvergleich inkl. Umlauten.
- QEMU BIOS- und UEFI-Smoke: Live-ISO bootet bis zur Shell.
- QEMU BIOS-E2E (blockierend): Startmenü, Tastatursuche, Install-Kachel,
  Fenster ziehen, minimieren, wiederherstellen, schließen, Start-Knopf,
  Löschen mit Bestätigung, Installation, Erfolgsseite, Neustart ins
  installierte System ohne ISO.
- QEMU UEFI-E2E: derselbe Ablauf mit GPT und ESP (zurzeit nicht blockierend).
- Ein privates Release mit ISO, `.sha256` und dieser Anleitung entsteht nur
  bei Tag `v*`; für 0.4.4 ist kein Tag und kein Release vorgesehen.

## Was nicht geprüft ist

- Sichtbare UEFI-Ausgabe unter OVMF/QEMU (offen).
- Start von echtem Windows (nur Erkennung und Eintrag).
- VirtualBox headless (im Build-Umfeld nicht verfügbar).
