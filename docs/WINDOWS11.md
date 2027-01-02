# ValeOS gegen die Windows-11-Kritikpunkte

Stand: 0.1.0-beta.23 (Release-Stand nach der Runde). Alle 16 Punkte sind
erfuellt; offen bleibt nur die Messung auf echter Alt-Hardware (QEMU-Referenz
in `docs/TESTING.md`).

| # | Punkt | Status beta.23 | Umsetzung |
|---|-------|----------------|---------------------------|
| 1 | Kein Konto-Zwang, kein Online-Zwang | Erfuellt | Kein Microsoft-Konto und kein Online-Login; die Oberflaeche braucht kein Internet. Neu: Anmeldepasswort im Installer optional (leer = kein Login), Login ohne Passwort mit Enter, Passwort in den Einstellungen entfernbar. |
| 2 | Keine Werbung, keine Empfehlungen | Erfuellt | Keine Werbung, keine Empfehlungen, keine Vorschlaege in Start, Suche, Sperrbildschirm oder Einstellungen. App-Store-Platzhaltertext bereinigt. |
| 3 | Keine Pflicht-Updates, keine erzwungenen Neustarts | Erfuellt | Updates sind manuell auf Knopfdruck, kein Pflicht-Update, keine Mindestversion, keine Sperre, kein automatischer Neustart. Neu: Update-Pruefung (Auto-Check) standardmaessig an, prueft aber nur; Netzwerkdienste, Telemetrie und Online-Store bleiben standardmaessig aus (Opt-in). |
| 4 | Keine Bloatware, keine Vorinstallationen | Erfuellt | Nur die schlanke Alpine-Basis und die elf kleinen Shell-Programme; keine Spiele, kein Office, keine Drittanbieter-Apps, kein Store-Zwang. |
| 5 | Keine Telemetrie ohne Abschalter | Erfuellt | Vier einzelne Schalter im Installer und in den Einstellungen; Telemetrie sendet heute nichts. Neu: Telemetrie, Netzwerk-/Zeitdienste und Online-Store standardmaessig aus, nur nach ausdruecklichem Haken Kontakt; die Update-Pruefung ist standardmaessig an und laedt ohne Klick nichts. |
| 6 | Niedrige Hardware-Anforderungen | Erfuellt | QEMU-Referenz laeuft mit 2 GB RAM und 20-GB-Platte unter TCG: Boot 38,2 s bis zur Shell, 1,72 GiB RAM im Leerlauf frei, Taskleiste 8 ms (`docs/TESTING.md`, Lauf 53020451514). Rootfs schlank, Mindestgroesse 8 GiB. Kein echtes Altgeraet im Projekt vorhanden; der offene Rest ist die Messung auf echter Alt-Hardware. |
| 7 | Taskleiste frei | Erfuellt | Position (oben/unten) und Groesse (klein/mittel/gross) sind in den Einstellungen, ohne Registry. Neu: Schalter fuer Start, Status, Glocke und Uhr sowie Auto-Ausblenden mit Einstiegskante. |
| 8 | Startmenue mit eigener Anordnung | Erfuellt | Neu: Anpassen-Modus im Startmenue (Hoch/Runter, Anheften/Ausblenden, Standard), gespeichert in `/etc/valeos/start.conf`. |
| 9 | Schnelle, werbefreie Suche | Erfuellt | Start-Suche findet Programme, Einstellungen und seit beta.19 Dateien im Home-Bereich, ohne Werbung, per Tastatur bedienbar; Dateitreffer oeffnen direkt im Dateien-Fenster. Neu: Rechnen direkt in der Suche (`12*7`, Enter kopiert das Ergebnis); Strg+C/X/V als Text-Zwischenablage in allen Feldern ausser Passwortfeldern. |
| 10 | Keine versteckten Einstellungen | Erfuellt | Alle Einstellungen in neun Klartext-Reitern, keine alte Systemsteuerung. Neu: Suchfeld in den Einstellungen findet Reiter und Schalter im Klartext und springt direkt dorthin. |
| 11 | Kontextmenues flach und vollstaendig | Erfuellt | Kontextmenues sind flache Aktionslisten ohne Untermenue und ohne "Weitere Optionen anzeigen". |
| 12 | Datei-Explorer: Tabs, Adressleiste, Rechte/Besitzer | Erfuellt | Echte Adressleiste mit Pfad-Eingabe, Zurueck/Vorwaerts, "Pfad kopieren", bis zu vier Tabs pro Dateifenster (Neu, Wechseln, Schliessen, eigener Verlauf) sowie Rechte- und Besitzer-Spalte. Dialog "Rechte" aendert chmod (oktal) und chown (Benutzer/Gruppe, Name oder ID) mit klarer Fehlermeldung. |
| 13 | Updates duerfen keine Einstellungen zuruecksetzen | Erfuellt | System- und Programm-Updates aendern nur ihre Payload-Pfade; `/home`, `/etc/valeos` und `/var/lib/valeos` sind ausgeschlossen. Neu: Update-Tests pruefen ausdruecklich, dass `settings.conf` und Home-Daten erhalten bleiben. |
| 14 | Update-Rueckgaengig sichtbar und einfach | Erfuellt | System-Rollback auf den vorherigen Boot-Slot ist im Updates-Fenster als Knopf sichtbar. Neu: Bei jedem App-Update (`vapp`/`.vpkg`) sichert der Store die vorherige Version; in der Liste "Installiert" erscheint "Auf vorherige Version zurueck" und stellt die alte Programmversion wieder her, waehrend Nutzerdaten unter `/home` und eigene Dateien im App-Ordner erhalten bleiben. |
| 15 | Komplett offline faehig | Erfuellt | Installation und lokaler Store funktionieren offline. Neu: Im Updates-Fenster gibt es die lokale Update-Quelle fuer `.vpkg`-Dateien aus einem Ordner oder USB-Stick ("Ordner scannen", "USB-Stick") ohne Netzwerk; Signaturpruefung und Installation erfolgen erst auf Klick. |
| 16 | System- und mitgelieferte Apps deinstallierbar | Erfuellt | Store-Programme werden restlos entfernt (Dateien, Zustand, Icon). Neu: Jede der elf mitgelieferten Shell-Apps laesst sich im Startmenue unter "Anpassen" einzeln entfernen ("Entfernen") und mit "Wiederherstellen" zurueckholen; entfernte Apps verschwinden aus Start, Suche und Zuletzt-Benutzt, die Shell und die Wiederherstellungsliste bleiben immer bedienbar. Zustand in `/etc/valeos/start.conf`. |

## In dieser Runde umgesetzt (0.1.0-beta.23)

- Dateien: `Neue Datei` legt eine leere Textdatei mit freiem Namensvorschlag
  an; vorhandene Namen werden abgelehnt und nie ueberschrieben (Aktionsleiste
  und leeres Kontextmenue, Enter/Klick).
- Notizen: Titelsuche ueber der Liste (Strg+F, Gross/Klein und Umlaute,
  Enter oeffnet den ersten Treffer, `Keine Treffer`).
- Tests: `tests/test_ui_logic_075.inc`, Maus-Harness Modus 14; QEMU BIOS/UEFI
  laufen im Workflow nacheinander.

## In dieser Runde umgesetzt (0.1.0-beta.22)

- Rechnen in der Start-Suche: Ausdruck mit `+ - * / ^ %`, Klammern und
  Dezimalkomma erscheint als erste Zeile; Enter oder Klick kopiert das
  Ergebnis (Toast), das Startmenue bleibt offen.
- Text-Zwischenablage Strg+C/Strg+X/Strg+V in allen Textfeldern ausser
  Passwortfeldern, inklusive `Pfad kopieren` in Dateien und Rechenergebnis.
- Tests: `tests/test_ui_logic_074.inc`, Maus-Harness Modus 13, QEMU BIOS/UEFI.

## In dieser Runde umgesetzt (0.1.0-beta.21)

- Alltagsluecken: Update-Pruefung standardmaessig an (nur Pruefung, kein
  Download/Installation ohne Klick; Punkte 3 und 5 bleiben erfuellt),
  Schnellzugriffe `Netzwerk` und `Einstellungen` im Status-Popup,
  Kalender mit Monatsblaettern und `Heute`, Rueckfrage vor dem Schliessen
  ungespeicherter Notizen, `Startmenue anpassen` im freien
  Taskleisten-Kontextmenue statt eines toten Endes.
- Neue Funktionen: Bildschirmfoto per Druck-Taste oder Desktop-Menue nach
  `~/Bilder/Bildschirmfoto-JJJJMMTT-HHMMSS.ppm` mit Benachrichtigung und
  Text-Editor im Dateien-Betrachter (`Bearbeiten`, `Speichern`/Strg+S ueber
  Temp-Datei und Umbenennen, `Abbrechen`/Esc).
- Tests: `tests/test_ui_logic_073.inc`, Maus-Harness Modus 12 und
  QEMU-Live-Schritt fuer das Bildschirmfoto.

## In dieser Runde umgesetzt (0.1.0-beta.20)

- Punkt 12: Datei-Explorer mit bis zu vier Tabs pro Fenster (eigener Pfad und
  Verlauf, Neu/Wechseln/Schliessen), "Pfad kopieren", Zurueck/Vorwaerts,
  Rechte- und Besitzer-Spalte sowie Dialog "Rechte" fuer `chmod` und `chown`
  mit klarer Fehlermeldung. Tests: `tests/test_ui_logic_071.inc`,
  Maus-Harness/Policy unveraendert gruen.
- Punkt 14: Programm-Update-Rollback. Vor jedem App-Update sichert der Store
  die vorherige Version nach `/var/lib/valeos/store/rollback/<id>/`; in
  "Installiert" erscheint "Auf vorherige Version zurueck" und stellt die alte
  Programmversion wieder her. Nutzerdaten unter `/home` und zusaetzliche
  Dateien im App-Ordner bleiben erhalten. Tests in `tests/test_store.c`.
- Punkt 15: Lokale System-Update-Quelle im Updates-Fenster. Ordner oder
  USB-Stick mit `.vpkg`-Dateien werden ohne Netz gescannt; Signatur,
  `key_id` und Manifest werden geprueft, installiert wird nur auf Klick.
  Tests: `tests/test_ui_logic_072.inc` (Scan) und Update-Paket-Tests.
- Punkt 16: Shell-Apps einzeln deinstallieren und wiederherstellen. Unter
  Start > Anpassen entfernt "Entfernen" eine der elf mitgelieferten Apps;
  "Wiederherstellen" bringt sie zurueck. Entfernte Apps fehlen in Start,
  Suche und Zuletzt-Benutzt; die Shell und die Wiederherstellungsliste bleiben
  bedienbar. Zustand in `/etc/valeos/start.conf` (`removed=`). Test: Modus 11
  im Maus-Harness.
- Punkt 6: QEMU-Referenzmessung mit 2 GB RAM und 20-GB-Platte (Bootzeit,
  Leerlauf-RAM, Reaktionszeit der Taskleiste) in `docs/TESTING.md`. Ehrlicher
  offener Rest: keine echte Alt-Hardware im Projekt, TCG ist eine
  Ersatzmessung.

## Offener Rest

1. **Echte Alt-Hardware-Messung (Punkt 6):** Die QEMU-TCG-Referenz mit
   2 GB/20 GB ist dokumentiert und getestet; eine Messreihe auf realer alter
   Hardware bleibt offen, weil kein solches Geraet vorhanden ist. Die 16
   Windows-11-Punkte selbst sind fachlich umgesetzt und getestet.
