# Freigegebener Plan und Stand

Der Plan wurde am 27.12.2026 freigegeben. Kernpunkte: Linux-LTS mit Treibern/Firmware, eigenes LVGL-UI ohne X11/Wayland, libparted im root-Dienst `valeosd`, GRUB fuer UEFI und BIOS, Schutzklassen, Sicherung der Partitionstabelle, Bestaetigung mit `LOESCHEN`, Flathub-Store nur vorbereiten.

## Umsetzungsstand

- [x] Repo entsperrt, Altstand als `legacy/0.0.37` gesichert, `main` neu aufgebaut.
- [x] Root-Dienst und Client, Schutzklassen, Plan, Sicherung, Installer, GRUB-Eintraege.
- [x] Eigene LVGL-Oberflaeche (Start, Laufwerke, Bestaetigung, Ergebnis).
- [x] Hybrides ISO fuer UEFI und BIOS im CI-Build.
- [x] Netzwerk-/TLS-Bausteine und Store-Platzhalter fuer Flathub.
- [ ] Buildroot statt Alpine-Paketbasis (offene Abweichung, siehe ARCHITECTURE.md).
- [x] Oberflaeche fuer Wiederherstellung der Partitionstabelle (0.1.0-beta.14).
- [x] Store fuer ValeOS-Programme: Quellen, Suche/Kategorien, Starten, Updates (0.1.0-beta.18, `docs/STORE.md`).
- [x] Netzwerkdialog (0.1.0-beta.17, `Einstellungen > Netzwerk`).
- [ ] Flatpak/Flathub als Store-Quelle.
- [ ] Tests in VirtualBox headless, falls die CI-Umgebung `vboxdrv` nicht laden kann.

## Windows-11-Vergleich (Runde beta.20)

- [x] Audit und Umsetzung in `docs/WINDOWS11.md` (alle 16 Punkte erfuellt).
- [x] Runde beta.19: Login ohne Passwort (Punkt 1), Datenschutz-Opt-in als
  Standard (Punkte 2/5), Taskleisten-Symbole und Auto-Ausblenden (Punkt 7),
  Startmenue-Anpassung (Punkt 8), Dateisuche in Start (Punkt 9),
  Einstellungen-Suche (Punkt 10) und Erhaltungstest fuer Einstellungen bei
  Updates (Punkt 13).
- [x] Runde beta.20: Datei-Tabs, Pfad kopieren und Rechte/Besitzer (12),
  Programm-Update-Rollback mit erhaltenen Nutzerdaten (14), lokale
  `.vpkg`-Quelle fuer Ordner und USB-Stick (15), Shell-Apps einzeln
  entfernen und wiederherstellen (16), QEMU-Referenzmessung 2 GB/20 GB (6).
- [ ] Offener Rest: Messung auf echter Alt-Hardware; im Projekt ist kein
  solches Geraet vorhanden, die QEMU-TCG-Referenz ist in `docs/TESTING.md`
  dokumentiert und klar als Ersatzmessung benannt.

## Runde beta.23 (Neue Datei und Notizen-Suche)

- [x] Dateien: `Neue Datei` in Aktionsleiste und leerem Kontextmenue, freier
  Namensvorschlag (`Neue Datei.txt`, `Neue Datei 2.txt`, ...), Anlegen per
  Enter/Klick, vorhandener Name wird abgelehnt und nicht ueberschrieben.
- [x] Notizen: Titelsuche ueber der Liste (Strg+F, Gross/Klein und Umlaute,
  Enter oeffnet ersten Treffer, `Keine Treffer`, leeren zeigt alle).
- [x] QEMU-Workflow: BIOS und UEFI laufen nacheinander (`max-parallel: 1`),
  Zeitlimit angepasst; keine parallelen QEMU-Laeufe mehr.
- [x] Tests: `tests/test_ui_logic_075.inc`, Maus-Harness Modus 14,
  Host- und QEMU-Tests (BIOS/UEFI nacheinander) gruen.
- [ ] Offen bleibt unveraendert nur die Messung auf echter Alt-Hardware.

## Runde beta.22 (Rechnen und Zwischenablage)

- [x] Rechnen in der Start-Suche: `12*7`, Klammern, `^`, Komma/Punkt und `%`
  als erste bernsteinfarbene Zeile; Enter/Klick kopiert das Ergebnis, das
  Startmenue bleibt offen, Trefferzahl ohne Rechenzeile.
- [x] Text-Zwischenablage Strg+C/Strg+X/Strg+V in allen Textfeldern (ausser
  Passwortfeldern), Feldgrenzen und UTF-8 sauber, gemeinsam mit `Pfad
  kopieren` in Dateien und dem Rechenergebnis.
- [x] Tests: `tests/test_ui_logic_074.inc`, Maus-Harness Modus 13,
  Host- und QEMU-Tests (BIOS/UEFI) gruen.
- [ ] Offen bleibt unveraendert nur die Messung auf echter Alt-Hardware.

## Runde beta.21 (Alltag und Bedienung)

- [x] Luecken im Alltag geschlossen: Update-Pruefung ab Werk an (nur Pruefung,
  Installation weiter nur auf Klick), Schnellzugriffe auf Netzwerk und
  Einstellungen im Status-Popup, Monatsblaetter im Kalender, Rueckfrage beim
  Schliessen ungespeicherter Notizen, `Startmenue anpassen` im
  Taskleisten-Kontextmenue.
- [x] Neue Funktionen: Bildschirmfoto per Druck-Taste/Desktop-Menue (PPM in
  `~/Bilder`, Benachrichtigung mit Pfad) und Text-Editor im Dateien-Betrachter
  (Bearbeiten, Speichern per Temp-Datei + Umbenennen, Abbrechen/Esc).
- [x] Tests: `tests/test_ui_logic_073.inc`, Maus-Harness Modus 12,
  QEMU-Live-Schritt fuer das Bildschirmfoto; alle Host- und QEMU-Tests gruen.
- [ ] Offen bleibt unveraendert nur die Messung auf echter Alt-Hardware.

## Versionen

0.0.37 (Altstand) -> 0.0.38 (Geruest) -> 0.0.39 (Dienst) -> 0.1.0 (Oberflaeche, Build, ISO). Weitere Stuecke jeweils +1.
Aktuell: 0.1.0-beta.23 (Neue Datei in Dateien und Notizen-Suche; QEMU BIOS/UEFI nacheinander; offen nur echte Alt-Hardware-Messung, siehe `docs/WINDOWS11.md` und `docs/TESTING.md`).
