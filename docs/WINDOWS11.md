# ValeOS gegen die Windows-11-Kritikpunkte

Stand: 0.1.0-beta.19 (Release-Stand nach der Runde). Jeder Punkt ist entweder
erfuellt oder mit klarer Begruendung in der Roadmap unten. Die Auditspalte
zeigt den Stand vor der Runde (beta.18).

| # | Punkt | Status beta.19 | Audit beta.18 / Umsetzung |
|---|-------|----------------|---------------------------|
| 1 | Kein Konto-Zwang, kein Online-Zwang | Erfuellt | Kein Microsoft-Konto und kein Online-Login; die Oberflaeche braucht kein Internet. Neu: Anmeldepasswort im Installer optional (leer = kein Login), Login ohne Passwort mit Enter, Passwort in den Einstellungen entfernbar. |
| 2 | Keine Werbung, keine Empfehlungen | Erfuellt | Keine Werbung, keine Empfehlungen, keine Vorschlaege in Start, Suche, Sperrbildschirm oder Einstellungen. App-Store-Platzhaltertext bereinigt. |
| 3 | Keine Pflicht-Updates, keine erzwungenen Neustarts | Erfuellt | Updates sind manuell auf Knopfdruck, kein Pflicht-Update, keine Mindestversion, keine Sperre, kein automatischer Neustart. Neu: Auto-Check und Netzwerkdienste standardmaessig aus (Opt-in). |
| 4 | Keine Bloatware, keine Vorinstallationen | Erfuellt | Nur die schlanke Alpine-Basis und die elf kleinen Shell-Programme; keine Spiele, kein Office, keine Drittanbieter-Apps, kein Store-Zwang. |
| 5 | Keine Telemetrie ohne Abschalter | Erfuellt | Vier einzelne Schalter im Installer und in den Einstellungen; Telemetrie sendet heute nichts. Neu: alle vier standardmaessig aus, nur nach ausdruecklichem Haken Kontakt. |
| 6 | Niedrige Hardware-Anforderungen | Erfuellt | QEMU-Referenz laeuft mit 2 GB RAM und 20-GB-Platte (Smoke, Installation, Update) unter TCG; Rootfs schlank, Mindestgroesse 8 GiB. Kein echtes Altgeraet im Projekt vorhanden; Referenztest bleibt QEMU. |
| 7 | Taskleiste frei | Erfuellt | Position (oben/unten) und Groesse (klein/mittel/gross) sind in den Einstellungen, ohne Registry. Neu: Schalter fuer Start, Status, Glocke und Uhr sowie Auto-Ausblenden mit Einstiegskante. |
| 8 | Startmenue mit eigener Anordnung | Erfuellt | Neu: Anpassen-Modus im Startmenue (Hoch/Runter, Anheften/Ausblenden, Standard), gespeichert in `/etc/valeos/start.conf`. |
| 9 | Schnelle, werbefreie Suche | Erfuellt | Start-Suche findet Programme, Einstellungen und seit beta.19 Dateien im Home-Bereich, ohne Werbung, per Tastatur bedienbar; Dateitreffer oeffnen direkt im Dateien-Fenster. |
| 10 | Keine versteckten Einstellungen | Erfuellt | Alle Einstellungen in neun Klartext-Reitern, keine alte Systemsteuerung. Neu: Suchfeld in den Einstellungen findet Reiter und Schalter im Klartext und springt direkt dorthin. |
| 11 | Kontextmenues flach und vollstaendig | Erfuellt | Kontextmenues sind flache Aktionslisten ohne Untermenue und ohne "Weitere Optionen anzeigen". |
| 12 | Datei-Explorer: Tabs, Adressleiste, Rechte/Besitzer | Erfuellt | Echte Adressleiste mit Pfad-Eingabe, Zurueck/Vorwaerts, "Pfad kopieren", bis zu vier Tabs pro Dateifenster (Neu, Wechseln, Schliessen, eigener Verlauf) sowie Rechte- und Besitzer-Spalte. Dialog "Rechte" aendert chmod (oktal) und chown (Benutzer/Gruppe, Name oder ID) mit klarer Fehlermeldung. |
| 13 | Updates duerfen keine Einstellungen zuruecksetzen | Erfuellt | System- und Programm-Updates aendern nur ihre Payload-Pfade; `/home`, `/etc/valeos` und `/var/lib/valeos` sind ausgeschlossen. Neu: Update-Tests pruefen ausdruecklich, dass `settings.conf` und Home-Daten erhalten bleiben. |
| 14 | Update-Rueckgaengig sichtbar und einfach | Erfuellt | System-Rollback auf den vorherigen Boot-Slot ist im Updates-Fenster als Knopf sichtbar. Neu: Bei jedem App-Update (`vapp`/`.vpkg`) sichert der Store die vorherige Version; in der Liste "Installiert" erscheint "Auf vorherige Version zurueck" und stellt die alte Programmversion wieder her, waehrend Nutzerdaten unter `/home` und eigene Dateien im App-Ordner erhalten bleiben. |
| 15 | Komplett offline faehig | Erfuellt | Installation und lokaler Store funktionieren offline. Neu: Im Updates-Fenster gibt es die lokale Update-Quelle fuer `.vpkg`-Dateien aus einem Ordner oder USB-Stick ("Ordner scannen", "USB-Stick") ohne Netzwerk; Signaturpruefung und Installation erfolgen erst auf Klick. |
| 16 | System- und mitgelieferte Apps deinstallierbar | Erfuellt | Store-Programme werden restlos entfernt (Dateien, Zustand, Icon). Neu: Jede der elf mitgelieferten Shell-Apps laesst sich im Startmenue unter "Anpassen" einzeln entfernen ("Entfernen") und mit "Wiederherstellen" zurueckholen; entfernte Apps verschwinden aus Start, Suche und Zuletzt-Benutzt, die Shell und die Wiederherstellungsliste bleiben immer bedienbar. Zustand in `/etc/valeos/start.conf`. |

## In dieser Runde umgesetzt (0.1.0-beta.19)

- Punkt 1: Anmeldepasswort im Installer optional (leer = kein Login), Login
  ohne Passwort mit Enter, Passwort in den Einstellungen entfernbar.
- Punkt 2/5: Auto-Update-Pruefung, Netzwerk-/Zeitdienste, Telemetrie und
  Online-Store standardmaessig aus; nur ausdrueckliche Haken erlauben Kontakt.
- Punkt 7: Symbolschalter fuer Start, Status, Glocke und Uhr sowie
  Auto-Ausblenden der Taskleiste mit Aufklapp-Kante.
- Punkt 8: Startmenue-Anpassung mit Reihenfolge, Anheften/Ausblenden und
  Zuruecksetzen auf Standard, gespeichert in `/etc/valeos/start.conf`.
- Punkt 9: Start-Suche findet zusaetzlich Dateien im Home-Bereich und oeffnet
  sie im Dateien-Fenster.
- Punkt 10: Suchfeld in den Einstellungen findet Reiter und Schalter im
  Klartext und springt direkt dorthin.
- Punkt 13: Zusaetzlicher Erhaltungstest fuer `settings.conf` und Home-Daten
  beim Update.

## Roadmap (bewusst nicht in dieser Runde)

1. **Datei-Explorer-Tabs und Rechte/Besitzer (Punkt 12):** Tab-Leiste mit
   mehreren Pfaden pro Fenster, Dialog "Rechte & Besitzer" (rwx-Bits,
   Besitzer/Gruppe) mit klarer Rechtepruefung und Tests. Der bisherige
   Doppelfenster-Weg bleibt bis dahin erhalten; die Adressleiste ist bereits
   echt und editierbar.
2. **Programm-Update-Rollback (Punkt 14):** Vorherige `.vapp`-Version samt
   Nutzerdaten sichern und im Store mit einem Klick zurueckholen.
3. **Lokale System-Update-Quelle in der Oberflaeche (Punkt 15):** Ordner oder
   Wechselmedium als Update-Quelle in den Einstellungen waehlen; die
   Paketpruefung und der Feed sind bereits lokal testbar.
4. **System- und mitgelieferte Apps deinstallierbar (Punkt 16):** Die
   Shell-Apps sind kompiliert und Teil des Systems. Geplant ist ein sicherer
   Deinstallations-/Deaktivierungspfad mit Komponentenschutz (Kern-App
   wiederherstellbar, Nutzerdaten entfernen, kein Startmenue-/Suchrest), ohne
   die Shell unbrauchbar zu machen.
5. **Echte Alt-Hardware-Messung (Punkt 6):** QEMU mit 2 GB/20 GB ist die
   Referenz; eine Messreihe auf realer alter Hardware bleibt offen.
