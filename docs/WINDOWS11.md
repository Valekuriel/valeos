# ValeOS gegen die Windows-11-Kritikpunkte

Stand: 0.1.0-beta.18 (Audit vor der Runde). Die Tabelle wird nach den
Umsetzungen auf den Release-Stand gezogen. Jeder Punkt ist entweder heute
erfuellt, in dieser Runde nachgezogen oder mit klarer Begruendung in der
Roadmap unten.

| # | Punkt | Status beta.18 | Was fehlt / Massnahme |
|---|-------|----------------|------------------------|
| 1 | Kein Konto-Zwang, kein Online-Zwang | Teilweise | Kein Microsoft-Konto und kein Online-Login; die Oberflaeche braucht kein Internet. Aber der Installer verlangt ein lokales Passwort und der Start-/Sperrbildschirm verlangt es immer. Massnahme: Passwort optional, leer = kein Login, Login ohne Passwort ueberspringbar, Passwort in den Einstellungen entfernbar. |
| 2 | Keine Werbung, keine Empfehlungen | Erfuellt | Keine Werbung, keine Empfehlungen, keine Vorschlaege in Start, Suche, Sperrbildschirm oder Einstellungen. Platzhaltertext beim App-Store wird bereinigt. |
| 3 | Keine Pflicht-Updates, keine erzwungenen Neustarts | Erfuellt | Updates sind manuell auf Knopfdruck, kein Pflicht-Update, keine Mindestversion, keine Sperre, kein automatischer Neustart. Auto-Check ist nur ein Schalter. Massnahme: Auto-Check und Netzwerkdienste standardmaessig aus (Opt-in). |
| 4 | Keine Bloatware, keine Vorinstallationen | Erfuellt | Nur die schlanke Alpine-Basis und die elf kleinen Shell-Programme; keine Spiele, kein Office, keine Drittanbieter-Apps, kein Store-Zwang. |
| 5 | Keine Telemetrie ohne Abschalter | Teilweise | Vier einzelne Schalter im Installer und in den Einstellungen; Telemetrie sendet heute nichts. Aber Update-Pruefung und Netzwerkdienste sind standardmaessig an. Massnahme: alle standardmaessig aus, nur nach ausdruecklichem Haken Kontakt. |
| 6 | Niedrige Hardware-Anforderungen | Erfuellt | QEMU-Referenz laeuft mit 2 GB RAM und 20-GB-Platte (Smoke, Installation, Update) unter TCG; Rootfs schlank, Mindestgroesse 8 GiB. Kein echtes Altgeraet im Projekt vorhanden; Referenztest bleibt QEMU. |
| 7 | Taskleiste frei | Teilweise | Position (oben/unten) und Groesse (klein/mittel/gross) sind in den Einstellungen, ohne Registry. Es fehlen Symbolauswahl (Start, Status, Glocke, Uhr) und Ausblenden. Massnahme: Schalter fuer jedes Symbol und Auto-Ausblenden mit Einstiegskante. |
| 8 | Startmenue mit eigener Anordnung | Nein | Feste Gruppen und Kacheln, keine Reihenfolge, kein An-/Abheften, kein Ausblenden. Massnahme: Anpassen-Modus im Startmenue (Hoch/Runter, Anheften/Ausblenden, Standard), gespeichert in `/etc/valeos/start.conf`. |
| 9 | Schnelle, werbefreie Suche | Teilweise | Start-Suche findet Programme und Einstellungen, ohne Werbung, per Tastatur bedienbar. Dateisuche fehlt in der Start-Suche. Massnahme: zusaetzlich Dateien im Home-Bereich suchen und Treffer in Dateien oeffnen. |
| 10 | Keine versteckten Einstellungen | Teilweise | Alle Einstellungen in neun Klartext-Reitern, keine alte Systemsteuerung. Es fehlt eine Suche in den Einstellungen. Massnahme: Suchfeld in den Einstellungen, das Reiter und Einstellung im Klartext findet. |
| 11 | Kontextmenues flach und vollstaendig | Erfuellt | Kontextmenues sind flache Aktionslisten ohne Untermenue und ohne "Weitere Optionen anzeigen". |
| 12 | Datei-Explorer: Tabs, Adressleiste, Rechte/Besitzer | Teilweise | Echte Adressleiste mit Pfad-Eingabe, zwei Dateifenster, Papierkorb, Suche, Sortierung, DnD. Es fehlen Tabs und sichtbare/aenderbare Rechte und Besitzer. Massnahme in dieser Runde: Roadmap, da Tab-Zustand und Rechte-Dialog groessere Umbauten sind. |
| 13 | Updates duerfen keine Einstellungen zuruecksetzen | Erfuellt | System- und Programm-Updates aendern nur ihre Payload-Pfade; `/home`, `/etc/valeos` und `/var/lib/valeos` sind ausgeschlossen. Massnahme: zusaetzliche Pruefung im Update-Test, dass `settings.conf` erhalten bleibt. |
| 14 | Update-Rueckgaengig sichtbar und einfach | Teilweise | System-Rollback auf den vorherigen Boot-Slot ist im Updates-Fenster als Knopf sichtbar; Programm-Updates haben keinen Rueckfall. Massnahme: Programm-Rollback in der Roadmap. |
| 15 | Komplett offline faehig | Teilweise | Installation und lokaler Store funktionieren offline; System-Updates gehen in der Oberflaeche nur gegen den GitHub-Feed. Massnahme: lokale Update-Quelle in der Oberflaeche in der Roadmap. |
| 16 | System- und mitgelieferte Apps deinstallierbar | Teilweise | Store-Programme werden restlos entfernt (Dateien, Zustand, Icon). Die elf mitkompilierten Shell-Apps lassen sich nicht deinstallieren. Massnahme: sicheres Abwaehlen/Deinstallieren mit Komponentenschutz in der Roadmap. |

## In dieser Runde umgesetzt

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
- Punkt 13: Zusaetzlicher Erhaltungstest fuer `settings.conf` beim Update.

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
