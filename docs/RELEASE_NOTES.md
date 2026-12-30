# ValeOS 0.1.0-beta.14

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberflaeche auf
dem Framebuffer (kein X11/Wayland), Partitionierung ueber libparted, Schutz
fuer erkannte Windows-Partitionen, Loeschbestaetigung durch Tippen von
`LOESCHEN`, Installation mit GRUB fuer UEFI und BIOS.

Vierzehnter Stand der Beta-Reihe (`0.1.0-beta.13` + 1). Die ISO liegt als
Asset dieses Releases (`valeos-0.1.0-beta.14-amd64.iso` und `.sha256`), dazu
`TESTING.md`.

## Neu in 0.1.0-beta.14

- **Partitionstabelle wiederherstellen.** Die Sicherung, die der Installer
  vor dem ersten Schreiben anlegt, laesst sich jetzt aus der Oberflaeche
  zurueckholen.
  - **Einstieg.** Im Fenster `Laufwerke` ueber den Knopf `Wiederherstellen`
    in der Kopfzeile, auf der Fehlerseite der Installation ueber
    `Sicherung wiederherstellen`.
  - **Liste der Sicherungen.** Jede Zeile zeigt Name, Platte, Zeit (UTC),
    Groesse und Quelle (`RAM (Live-Sitzung)` oder `System (installiert)`).
    Gesucht wird zuerst im RAM (`/run/valeos/backups`), dann im installierten
    System (`/var/lib/valeos/backups`); gleiche Namen erscheinen einmal.
    `Aktualisieren` liest die Liste neu.
  - **Bestaetigung.** Sicherung anklicken und `WIEDERHERSTELLEN` tippen; erst
    dann wird der Knopf bernsteinfarben und Enter oder Klick startet.
    Protokoll `valeos: restore name=... ok=...`.
  - **Ablauf.** Der Dienst `valeosd` kennt neu `BACKUPS` und
    `RESTORE <Name> WIEDERHERSTELLEN`. Das Skript `valeos-restore.sh` prueft
    Name, Token, Plattenidentitaet (Groesse und Seriennummer), dass auf der
    Platte nichts eingebunden ist, die Groesse von Kopf- und Fussbereich (je
    1 MiB) und die SHA-256-Pruefsumme der sfdisk-Sicherung. Dann schreibt es
    die ersten und letzten 2048 Sektoren und die Tabelle mit `sfdisk --force`
    zurueck, laesst den Kernel die Tabelle neu lesen (`blockdev --rereadpt`,
    sonst `partprobe`) und vergleicht die zurueckgelesene Tabelle mit der
    Sicherung. Dateien werden ausdruecklich nicht wiederhergestellt.
    Protokoll `/run/valeos/restore.log`; das Fenster zeigt eine gruene oder
    rote Ergebniszeile und einen Toast.
- **Fehlerbehebungen.**
  - **Taskleiste mit vielen Fenstern.** Die Schaltflaechen schrumpfen jetzt
    so, dass sie nie unter Status, Glocke oder Uhr laufen (vorher ab sechs
    Fenstern); schmale Schaltflaechen lassen das Symbol weg, damit vom Titel
    mehr lesbar bleibt. Die Breite rechnet die neue reine Funktion
    `ui_taskbar_btn_width` (unit-getestet).
  - **Gruppierte Vorschau.** Die Kopfzeile nennt immer die Gruppe (`Dateien ·
    2 Fenster`), auch wenn das zweite Dateien-Fenster oben liegt.
  - **Papierkorb-Index.** Nach dem letzten Eintrag wird die Indexdatei jetzt
    wirklich entfernt; vorher blieb ein alter Eintrag liegen und wurde einem
    spaeteren Eintrag zugeordnet.
  - **Rueckgaengig.** Ein teilweise fehlgeschlagener Stapel behaelt die
    fehlgeschlagenen Eintraege, sodass ein weiteres Strg+Z sie erneut
    versuchen kann.
  - **Laufwerksscan.** Eine eingebundene FAT-Partition (z. B. Stick unter
    `/run/media`) gilt jetzt als geschuetzt (`Eingebunden (...)`), nicht mehr
    als loeschbar.
  - **Dateien-Seitenleiste.** Mit acht einghaengten Laufwerken schrieb die
    Seitenleiste ueber ihre Pfadliste hinaus; die Liste hat jetzt Platz fuer
    alle acht (mit Pruefung beim Uebersetzen).
  - **Brotkrume.** Bei Pfaden mit mehr als 16 Abschnitten fuehrten die
    hinteren Knoepfe in den falschen Ordner; die Kette endet jetzt beim
    16. Abschnitt.
  - **Ruecktaste bei Umlauten.** Sie entfernt jetzt ein ganzes UTF-8-Zeichen
    statt nur des letzten Bytes (neue Funktion `ui_text_backspace`,
    unit-getestet). Vorher blieb ein kaputtes Zeichen stehen.
  - **Passwort aendern.** Die neue Datei wird zuerst als
    `/etc/valeos/login.conf.tmp` geschrieben (Rechte 0600) und dann ueber
    `login.conf` umbenannt; ein Schreibfehler kann so keine abgeschnittene
    Pruefsumme hinterlassen, die die Anmeldung sperrt.
  - **Installationsplan.** `valeos-plan.sh` schreibt seine Werte jetzt ueber
    `scripts/valeos-plan-env.sh` mit `printf %q`. Plattenmodell (`QEMU
    HARDDISK`) und Dateisystemnamen mit Leerzeichen (`EFI System`) kamen
    vorher beim Einlesen durch `valeos-install.sh` falsch an, und
    Shell-Syntax in einem Namen waere als root ausgefuehrt worden. Host-Test
    `tests/test_plan_env.sh`.

## Kleine Ergaenzung in 0.1.0-beta.14

- **Systemuebersicht mit Laufzeit.** Das Fenster `System` zeigt die Laufzeit
  aus `/proc/uptime` (`< 1 min`, `59 min`, `2 h 05 min`, `3 d 04 h`),
  formatiert von der neuen Funktion `ui_format_uptime` (unit-getestet).
- **Fenster merken sich Groesse und Position.** Jedes Programm speichert sein
  Rechteck in `/etc/valeos/settings.conf` als `win_<name>=x,y,w,h,max`
  (Namen: `install`, `system`, `store`, `settings`, `help`, `net`, `files`,
  `files2`, `tasks`, `notes`), geschrieben nach Ziehen, Groesse-Aendern, Einrasten und
  Schliessen. Beim ersten Oeffnen nach dem Start stellt die Shell das
  gespeicherte Rechteck wieder her und passt es an den aktuellen Bildschirm
  an (auch bei kleinerem Bildschirm oder anderer Taskleistenposition);
  ein maximiertes Fenster oeffnet wieder maximiert. Ein spaeteres Oeffnen in
  derselben Sitzung nutzt wieder das Standardrechteck, damit ein
  geschlossenes Fenster nicht wandert. Neue reine Funktionen `ui_geom_parse`,
  `ui_geom_format` und `ui_geom_fit` (unit-getestet).
- **Weitere Fehlerbehebungen.**
  - **Einstellungsdatei.** `settings_save` waehlt die Datei jetzt mit einer
    Schreibrechte-Pruefung (vorher wurde `/etc/valeos/settings.conf` beim
    Suchen schon abgeschnitten) und schreibt sie ueber eine Temp-Datei mit
    `rename`. Laden und Speichern nutzen dieselbe Datei, sodass eine
    Ausweichdatei in `/run` oder `/tmp` nicht mehr von einer alten
    schreibgeschuetzten `/etc`-Datei verdeckt wird.
  - **Tastaturfokus beim Schliessen.** `close_window` setzt den Fokus jetzt
    vor dem Loeschen zurueck (`focus_drop_in`); vorher zeigte er auf einen
    geloeschten Knopf, wenn ein Fenster per Alt+F4 oder Taskleiste mit
    Tastaturfokus geschlossen wurde.
  - **Taskleiste oben.** Neue Fenster waren 48 px zu niedrig, weil
    `ui_window_rect` die Taskleiste doppelt abzog; jetzt stimmt die Hoehe.
  - **Sicherungs-Metadaten.** Plattenmodell und Seriennummer werden vor dem
    Schreiben in die `.meta`-Datei von Steuerzeichen befreit und begrenzt,
    damit sie keine zusaetzlichen Schluesselzeilen einschleusen koennen.
  - **Installationsende.** `install_finish` arbeitet mit einem festen Puffer
    statt `strdup` und kann bei Speichermangel nicht mehr abstuerzen.
- **Neue Seite `Ton & Leiste` in den Einstellungen.** Sieben Reiter; der neue
  letzte Reiter buendelt die haeufigsten Schalter auf einer Seite:
  Lautstaerke (`-`, `+`, Leise/Mittel/Laut), `Stumm`, Taskleiste
  unten/oben, Groesse klein/mittel/gross und bewegter Hintergrund an/aus.
  Jeder Klick wirkt sofort und wird sofort in `/etc/valeos/settings.conf`
  gespeichert; es gibt keinen Vorschau-Schritt und keinen Neustart. Die
  Reiter bleiben auf dem Standardfenster an ihren alten Positionen und
  schrumpfen nur auf schmalen Fenstern gleichmaessig. Die Lautstaerke-Codes
  rechnet die neue reine Funktion `ui_volume_value` (unit-getestet).
- **Weitere Fehlerbehebungen (Runde 2).**
  - **Startmenue.** Oeffnen von `Start` schliesst jetzt Schnellzugriff und
    Kalender; vorher konnten beide uebereinander stehen.
  - **Schnellzugriff.** Ein Themenwechsel baut das Panel nur noch einmal auf
    (vorher zweimal, mit Loeschen im eigenen Callback).
  - **Wiederherstellung.** Die Partitionszahl im Ergebnis war bei einer
    Tabelle ohne Partitionen `0\n0` (`grep -c ... || echo 0`); jetzt zaehlt
    `awk` sauber.
  - **Dateien-Aktionsleiste.** Die Statuszeile hat auf schmalen Fenstern
    mindestens 60 px Breite und wird nicht mehr abgeschnitten.
  - **Sicherungsliste.** `valeosd` merkt sich bis zu 64 Namen fuer die
    Dublettenpruefung; weitere Sicherungen werden ausgelassen statt doppelt
    gelistet.
- **Dateien-Liste: Auswahl ohne Neuaufbau.** Klick, Pfeiltasten, Pos1/Ende,
  Umschalt+Pfeil, Strg+A und Rechtsklick bauen das Fenster nicht mehr neu.
  Die neue Funktion `files_sel_update` frischt nur die Zeilen auf, deren
  Auswahl sich aendert, und die Statuszeile (Text aus der herausgeloesten
  Funktion `files_status_line`). Der Listenaufbau mit allen Zeilen-Knopfen
  entfaellt beim Wechsel der Auswahl also; lange Ordner bleiben auch auf
  schwacher Hardware bedienbar. Fehlt die Liste (Dialog, Viewer), wird wie
  bisher neu gezeichnet.
  - **Scrollposition.** Ein Klick auf eine gescrollte Zeile springt nicht
    mehr an den Listenanfang; ein Neuaufbau stellt die Scrollposition wieder
    her (geklemmt auf den neuen Inhalt), ein Ordnerwechsel beginnt oben.
    Die Pfeiltasten scrollen nur, wenn die Zeile ausserhalb des sichtbaren
    Bereichs liegt, und schieben eine gescrollte Liste nicht mehr ans Ende
    (neue reine Funktion `ui_scroll_follow`, unit-getestet).
  - **F2 benennt um.** F2 oeffnet in der Dateiliste den Umbenennen-Dialog mit
    dem bisherigen Namen (auch ohne vorherige Auswahl, dann die Zeile unter
    dem Tastaturzeiger). Im Papierkorb erscheint ein Hinweis; dort gibt es
    kein Umbenennen. Bisher war F2 nicht belegt.
- **Mehrfachauswahl in Dateien: 64 Eintraege, Fortschritt, sichere Fehler.**
  - **Groessere Stapel.** Kopieren, Ausschneiden, Einfuegen, Ziehen und
    Loeschen nehmen jetzt bis zu 64 Eintraege auf einmal statt 16
    (`FL_CLIP_MAX`). Die Puffer dafuer liegen statisch statt auf dem Stack.
  - **Fortschritt in der Aktionsleiste.** Bei mehreren Eintraegen zeigt die
    Statuszeile bernsteinfarben `Kopiere 12/80: name`, `Verschiebe ...`,
    `Loesche ...` oder `Stelle wieder her ...` und zeichnet je Eintrag neu;
    Esc bricht wie bisher vor dem naechsten Eintrag ab. Der Text kommt aus
    der neuen reinen Funktion `ui_op_progress_text` (unit-getestet).
  - **Ordner nicht in sich selbst kopieren.** Kopieren eines Ordners in sich
    oder einen Unterordner wird jetzt wie beim Verschieben abgelehnt, auch
    beim Ziehen mit gedrueckter Strg-Taste (vorher konnte die Kopie in die
    eigene Kopie laufen).
  - **Papierkorb ohne Ueberschreiben.** Der freie Name wird zusaetzlich per
    `lstat` geprueft, auch wenn die Namensliste voll ist; ein Loeschen
    ueberschreibt keinen aelteren Eintrag mehr. Findet sich kein freier
    Name, bleibt die Datei unangetastet und die Meldung nennt den Grund.
  - **Teilfehler und Rueckgaengig ehrlich.** Scheitern einzelne Eintraege
    einer Mehrfachauswahl, meldet die Leiste `n verschoben, m nicht: ...`
    statt eines Totalfehlers. Passt nicht alles in das Rueckgaengig-Limit
    von 16, sagt die Meldung `Strg+Z nimmt die ersten 16 zurueck.`
  - **Strg und Umschalt bleiben nicht haengen.** Die Abbruchabfrage waehrend
    laufender Dateioperationen fuehrt die Tastenstaende fuer Strg und
    Umschalt jetzt mit; ein waehrend der Operation losgelassener Tastenstatus
    bleibt nicht mehr gesetzt.
- **Drag and Drop zwischen zwei Dateien-Fenstern mit sichtbarem Ziel.**
  - **Markierung.** Waehrend eine Zeile gezogen wird, umrahmt die Shell das
    andere Dateien-Fenster: bernsteinfarben mit Beschriftung
    `Verschieben nach <Ordner>` (mit Strg `Kopieren nach <Ordner>`), bei
    ungueltigem Ziel rot mit Grund (`Gleicher Ordner`, `Ordner kann nicht in
    sich selbst`, `Zielfenster zeigt keine Ordnerliste`, Papierkorb). Die
    Markierung folgt dem Zeiger und verschwindet beim Loslassen oder Abbruch.
  - **Ablehnung mit Meldung.** Ein abgelehnter Drop wird nicht mehr still
    ignoriert: die Statuszeile und ein Hinweis nennen den Grund. Ordner
    werden auch beim Kopieren nicht in sich selbst abgelegt; Ablage in den
    oder aus dem Papierkorb wird abgelehnt (dafuer gibt es `Loeschen` und
    `Wiederherstellen`). Waehrend des Ablegens zeigt das Zielfenster den
    Fortschritt. Die Beschriftung kommt aus der neuen reinen Funktion
    `ui_drop_label` (unit-getestet).
  - **Gemeinsame Zwischenablage.** Kopieren oder Ausschneiden in `Dateien`
    und Einfuegen in `Dateien 2` funktioniert jetzt; vorher hatte jedes
    Fenster eine eigene Zwischenablage und Einfuegen im anderen Fenster
    meldete `Zwischenablage leer`.
  - **Hinweis-Toasts.** Der Toast-Timer war wiederholend, blieb nach jedem
    Toast als leerer Timer stehen (Aufweckruf alle 4,5 s) und konnte einen
    neueren Toast vorzeitig schliessen. Er laeuft jetzt einmal.
  - **Papierkorb leeren und Listenbegrenzung.** `Papierkorb leeren` loescht
    jetzt alle Eintraege im Papierkorb-Ordner, auch wenn die sichtbare Liste
    bei 512 Eintraegen abgeschnitten ist, und meldet Teilfehler statt
    `geleert`. Der Papierkorb-Index wird danach in einem Durchgang bereinigt
    statt pro Eintrag neu geschrieben. Ein Ordner mit genau 512 Eintraegen
    zeigt den Hinweis auf abgeschnittene Eintraege nicht mehr.

- **Dateisuche ueber Strg+F und Tastatur.** Das Suchfeld `Im Ordner suchen`
  im Dateien-Fenster (mit Schalter `Unterordner`) ist jetzt vollstaendig per
  Tastatur bedienbar:
  - **Strg+F** setzt den Fokus in das Suchfeld des aktiven Dateien-Fensters
    (auch im zweiten Fenster); der Fokusrahmen ist bernsteinfarben.
  - **Enter** oeffnet den gewaehlten Treffer, ohne Auswahl den ersten; bei
    null Treffern meldet die Statuszeile `Keine Treffer`.
  - **Pfeil hoch/runter** verlaesst das Suchfeld und bewegt die Auswahl in
    der Trefferliste; die Statuszeile zeigt `N Treffer fuer "..."`.
  - **Esc** im Suchfeld leert die Suche und zeigt wieder den ganzen Ordner;
    ein weiteres Esc schliesst wie bisher das Fenster.
  - **Fokusrahmen.** Suchfeld, Pfadfeld und Dialog-Eingabe behalten ihren
    bernsteinfarbenen Rahmen auch nach einem Neuaufbau der Seite (vorher
    ging er beim Tippen in der Suche verloren). Das Suchfeld im Startmenue
    zeigt den Rahmen jetzt ebenfalls.
  - Die Zeilenwahl der Trefferliste kommt aus der neuen reinen Funktion
    `ui_search_row` (unit-getestet). Sichtpruefung im Host-Harness:
    Suche `re` mit Unterordner findet `Ordner/Rezept.txt`, Enter oeffnet
    die Datei, Esc leert die Suche, `not` waehlt `Ordner/Notiz.txt` aus und
    Enter oeffnet sie.
- **Weitere Fehlerbehebungen (Runde 3).**
  - **Mehrfache Ordnerscans pro Tastendruck.** Tippen und Ruecktaste
    schrieben den ganzen Text per `lv_textarea_set_text` zurueck. Bei
    gesetzter Hoechstlaenge sendet LVGL dabei `VALUE_CHANGED` einmal je
    Zeichen und noch einmal am Ende; jede Meldung startete im
    Dateien-Fenster einen neuen Ordnerscan und im Startmenue einen neuen
    Kachelaufbau. Bis zu drei Scans fuer ein einzelnes `r` im Harness-Log.
    Die Tastatur fuegt jetzt ein Zeichen an der Cursorposition ein bzw.
    loescht eines (`lv_textarea_add_text` mit einem UTF-8-Zeichen bzw.
    `lv_textarea_del_char`, ein Ereignis, ganze UTF-8-Zeichen) und beide Suchfelder ignorieren
    Meldungen fuer unveraenderten Text. Im Harness-Log erzeugt jedes
    Zeichen und die Ruecktaste jetzt genau einen Scan.
  - **Startmenue-Suche.** Das Leeren ueber den X-Knopf filterte doppelt
    (Ereignis aus `set_text` plus direkter Aufruf); jetzt genuegt das
    Ereignis.

- **Notizen-App.** Eigenes Fenster `Notizen` (Startmenue unter `Weitere
  Programme`, Startmenue-Suche nach `notiz`, Taskleiste, eigene gespeicherte
  Fenstergroesse `win_notes`): links die Liste der Notizen, rechts Titel und
  Text, unten die Statuszeile `N Wort/Woerter · M Zeichen · gespeichert/
  ungespeichert/neu`. Knoepfe `Neu`, `Speichern`, `Loeschen`; Strg+S
  speichert, Strg+N beginnt eine neue Notiz, Enter im Titel springt in den
  Text, Enter im Text macht eine neue Zeile. Ein Klick in Titel oder Text
  setzt den bernsteinfarbenen Fokusrahmen. Notizen liegen als UTF-8-
  Textdateien in `~/Notizen` (`<Titel>.txt`; `VALEOS_NOTES_DIR` nur fuer den
  Host-Test). Speichern schreibt ueber eine Temp-Datei und benennt beim
  neuen Titel um; ein belegter Titel bekommt automatisch ` 2`, ` 3` usw.,
  statt eine andere Notiz zu ueberschreiben. Wechseln oder Neu bei
  ungespeicherten Aenderungen fragt `Aenderungen speichern?` (Speichern,
  Verwerfen, Abbrechen; Esc bricht ab); Loeschen fragt nach und entfernt
  die Datei. Umlaute im Titel bleiben als UTF-8 erhalten. Dateinamen
  bereinigt die neue reine Funktion `ui_note_name`, Wortzahl und Status
  kommen aus `ui_note_words` und `ui_note_status_text` (alle
  unit-getestet). Sichtpruefung im Host-Harness: leere Notiz, Tippen mit
  Zeilenumbruch, Speichern mit Strg+S, zweite Notiz mit Umlaut im Titel
  (`Gr[ue]ne`), Oeffnen von `Arbeit`, Rueckfrage beim Wechsel, Verwerfen,
  Loeschen mit Rueckfrage, Startmenue-Suche `notiz`.
- **Weitere Fehlerbehebungen (Runde 4).**
  - **Fensterarray.** `UI_WIN_MAX` steigt von 9 auf 12: das neue Fenster hat
    Platz und es bleibt Luft fuer weitere Programme.
  - **Enter und Fokus in Textfeldern.** Enter im Titel oder Text einer Notiz
    gehoert jetzt dem Feld, auch wenn vorher per Tab ein Knopf den
    Tastaturfokus hatte (vorher loeste Enter den alten Knopf aus). Ein Klick
    in Titel oder Text entfernt den Knopf-Fokus und setzt den Rahmen neu.
  - **Fokus beim ersten Oeffnen.** Eine neue Notiz startet mit dem Fokus im
    Titel; vorher landete der erste Buchstabe im Text.
- **Weitere Fehlerbehebungen (Runde 5).**
  - **Mausklick in ein inaktives Fenster.** Ein Druck auf ein Fenster unter
    dem Zeiger holt es jetzt vor der Klickausloesung nach vorn
    (`pointer_press_focus` in `ui_runtime.inc`). Vorher blieb beim Klick in
    ein Textfeld, eine Listenzeile oder einen Knopf eines inaktiven Fensters
    das alte Fenster aktiv; auch der Maximieren-Knopf der Titelleiste
    maximierte ein inaktives Fenster, ohne es zu aktivieren. Menues,
    Startmenue, Taskleiste, Dialoge und Benachrichtigungen auf der obersten
    Ebene behalten ihr Verhalten; im Sperrbildschirm aendert sich nichts.
  - **Alter Knopf-Fokus.** Jeder Mausdruck loescht jetzt einen per Tab
    gesetzten Knopf-Fokus (`focus_clear`), bevor der Klick verarbeitet wird.
    Vorher blieb der weisse Fokusrahmen eines Knopfes stehen, wenn man in
    ein anderes Fenster oder in ein Textfeld klickte.
  - **Maus im Host-Harness.** Neuer Harness-Test `tests/host_ui_mouse.c` mit
    `tests/test_mouse_host.sh`: schickt echte Zeigerereignisse durch den
    LVGL-Eingabe-Callback (Bewegung, Klick, Doppelklick, Ziehen) und prueft
    Notizen (Titel, Text, Neu, Speichern, Loeschen, Liste, Rueckfrage-Knoepfe),
    Startmenue-Suche, Taskleisten-Knopf, Toast/Benachrichtigungszentrum,
    Groesse-Ziehen an der Ecke und Verschieben an der Titelleiste fuer Notizen
    und System, `win_notes`/`win_system` in der Einstellungsdatei sowie die
    Wiederherstellung nach Neustart. Sichtpruefungen: `out/probe_m1_start.png`
    bis `out/probe_m24_restart.png`.
- **Weitere Fehlerbehebungen (Runde 6, Maus).**
  - **Mausrad-Richtung.** Im Startmenue (Programmliste und Trefferliste) und
    in Dateien (Liste und Textansicht) war das Mausrad vertauscht: Rad nach
    unten scrollte nach oben, Rad nach oben nach unten. Jetzt bewegt Rad hoch
    die Ansicht hoch und Rad runter die Ansicht runter (`ui_runtime.inc`).
    Der Maus-Harness prueft die Scrollrichtung in der Dateiliste und im
    Startmenue (vorher wurde nur "hat sich bewegt" geprueft).
  - **Maus-Harness fuer die uebrigen Apps.** `tests/host_ui_mouse.c` hat jetzt
    fuenf Laeufe mit 201 Pruefungen (`tests/test_mouse_host.sh`):
    Dateien (Zeile anklicken, Strg-/Umschalt-Mehrfachauswahl, Doppelklick auf
    Ordner und Textdatei, Textansicht zurueck, Zurueck/Vor/Start, Pfadleiste
    mit Enter, Pfadkruemel, Mausrad, Neuer Ordner, Loeschen mit Klick daneben,
    Esc und `Ja, loeschen`, Papierkorb mit `Abbrechen` und `Ja, leeren`,
    Datei-Kontextmenue), Einstellungen (alle sieben Reiter, jede Zeile und
    jeder Schalter, Uebernehmen/Zurueck mit Dateipruefung in
    `/tmp/valeos-settings.conf`), Startmenue (alle App-Kacheln inklusive
    Scrollen, Suche, Treffer, Klick auf freie Flaeche), Kontextmenues
    (Taskleiste frei und je App, Desktop mit Klemmen an den Rand, Einstellungen,
    Netzwerk), Taskleiste (jeder App-Knopf, Vorschau per Hover und Klick) und
    Dialoge. Fuer den Dateien-Lauf gibt es die Test-Umgebungsvariable
    `VALEOS_FILES_HOME` (nur Testpfad, Standard bleibt `/home/valeos`).
    Sichtpruefungen: `out/probe_f1_list.png` bis `out/probe_f14_trash_empty.png`,
    `out/probe_s1_look.png` bis `out/probe_s12_quick.png` und
    `out/probe_mm1_start_menu.png` bis `out/probe_mm8_network_ctx.png`.
- **Updates direkt von GitHub (Runde 7, 0.1.0-beta.14).**
  - **Update-Pruefung.** Neues Fenster `Updates` (Startmenue-Kachel, Suche und
    Knopf in den Einstellungen). Es fragt hoechstens einmal pro Tag
    `https://api.github.com/repos/Valekuriel/valeos/releases` ab, dazu einmal
    kurz nach dem Start. Pre-Releases werden mitgezaehlt; der Kanal `Stable`
    ignoriert sie, `Beta` schliesst sie ein. Der Versionsvergleich ist echtes
    Semver inklusive Pre-Release-Reihenfolge (`src/ui_update.c`), kein
    Stringvergleich; Entwuerfe werden uebersprungen. Das Ergebnis landet in
    `/var/lib/valeos/update.state` (Ausweichpfade `/run/valeos` und `/tmp`),
    damit ein Neustart nicht sofort neu fragt. Fehler bleiben still und
    werden beim naechsten Mal erneut versucht; eine erfolgreiche Pruefung
    setzt die Tagesmarke. `Check now` fragt immer von Hand.
  - **Hinweis ohne Ueberfall.** Eine neue Version erscheint als Toast und als
    Eintrag im Benachrichtigungszentrum (App `Updates`), einmal je Version.
    Das Fenster oeffnet sich nicht von selbst und draengt sich nicht in den
    Vordergrund.
  - **Installieren nur nach Klick.** `Download and install` fragt mit Version
    und Groesse nach (`Installieren`/`Abbrechen`). Der Download kommt direkt
    von der `browser_download_url` des Release-Assets mit dem System-`curl`
    und zeigt Fortschritt in Prozent und Bytes; `Abbrechen` beendet ihn und
    entfernt die Teildatei. Eine angebotene `.sha256`-Datei wird geprueft;
    ohne sie wird die SHA-256 der Datei berechnet und angezeigt. Stimmt die
    Pruefsumme nicht, wird die Datei verworfen.
  - **Bereitstellung und Rueckfall.** Die gepruefte Datei wird unter
    `/var/lib/valeos/updates/<tag>/` abgelegt; `stage.conf` nennt Version,
    Pruefsumme, laufende Version als Rueckfall und die zuvor bereitgestellte
    Version. `Jetzt neu starten` fragt noch einmal nach. Ein echter Wechsel
    des laufenden Systems braucht weiter einen ISO-Neubau; diese Stufe
    downloadet, prueft und stellt bereit (siehe `docs/TESTING.md`).
  - **Datenschutz im Installer.** Die Seite `Datenschutz...` auf der
    Bestaetigungsseite listet alle Stellen mit Kontakt nach aussen einzeln:
    automatische Update-Pruefung, Telemetrie/Absturzberichte (noch nicht
    eingebaut), Netzwerk-/Zeitdienste und App-Store (noch Platzhalter). Jeder
    Schalter speichert sofort in `settings.conf`; ohne Haken kein Kontakt.
    `valeos-install.sh` kopiert die Datei ins installierte System. Wer die
    automatische Pruefung abwaehlt, behaelt `Check now` von Hand.
  - **Tests.** Unit-Tests fuer Semver, Kanal, Feed-Auswertung, Notizen-Kuerzung,
    Tagesintervall und SHA-256 (`tests/test_ui_logic_064.inc`). Der Maus-Harness
    hat Lauf 6 mit 53 weiteren Pruefungen gegen einen lokalen HTTP-Testfeed
    (`tests/update_feed_server.py`): automatische Pruefung, Kanalwechsel,
    Hinweis als Toast und Meldung, Fehlerfall, Abschalten der Automatik,
    Rueckfrage, Fortschritt, Abbruch, SHA-256, Bereitstellung, Neustartdialog,
    falsche Pruefsumme, Einstellungen-Knopf und Datenschutzseite. Insgesamt
    254 Maus-Pruefungen. Sichtpruefungen: `out/probe_u1_notify.png` bis
    `out/probe_u12_privacy_changed.png`.
- **Echter GitHub-Test und Boot-Wechsel (Runde 8, 0.1.0-beta.14).**
  - **Echter Feed.** Die echte Release-Liste vom 30.12.2026 liegt als
    `tests/fixtures/github_releases_2026-12-30.json` bei (drei Releases:
    `v0.1.0-beta.13` als neuestes veroeffentlichtes Pre-Release, `v0.4.3` als
    hoechstes Stable, `v0.4.2`). Der Unit-Test prueft die Einordnung: Stable
    filtert das Pre-Release, `v0.4.3` gewinnt nach Semver; `v0.1.0-beta.13`
    ist aelter als das installierte `0.1.0-beta.14` und wird deshalb nicht
    angeboten. Ein einmaliger Live-Lauf des Fensters (Stable und Beta, ohne
    Token) fand beide Male `v0.4.3`, Veroeffentlichung 2026-12-27T21:31:51Z,
    Asset `valeos-0.4.3-amd64.iso` (1.708.072.960 Bytes).
  - **Boot-Ziel und Rueckfall.** `src/ui_boot.c` und `valeos-boot` pruefen die
    Stufe erneut (SHA-256 und Endung `.squashfs`/`.sqfs`), legen das neue
    Rootfs unter `/boot/valeos/slots/<tag>/rootfs.squashfs` ab und setzen
    `pending=<tag>`; die laufende Version bleibt `active` und wird
    `previous`. Die Datei `/boot/grub/valeos-update.cfg` bekommt einen
    Eintrag fuer die neue Version und einen sichtbaren Rueckfall-Eintrag mit
    `valeos.fallback=1`; die Installer-`grub.cfg` bindet sie ein. Die
    Initramfs ruft beim Start `valeos-boot begin` auf: ohne Start-Marker darf
    die neue Version einmal starten; fehlt der Marker beim naechsten Start,
    wird sie verworfen und die alte Version startet. Schreibt die Shell nach
    erfolgreichem Start `boot.ok`, wird der Slot beim naechsten Start
    festgeschrieben. Die Shell bindet den Boot-Ordner in die neue Rootfs ein,
    damit der Marker erhalten bleibt.
  - **Rueckfall von Hand.** Das Update-Fenster zeigt `Boot-Ziel` und
    `Rueckfall auf <alte Version>`; ein Klick verwirft ein wartendes Update
    oder tauscht aktive und vorherige Version. Im GRUB-Menue steht der
    Rueckfall-Eintrag. `valeos-install.sh` legt `/boot/valeos/slots` an und
    bindet den GRUB-Fragment ein. Release-Assets, die kein Rootfs-Update sind
    (ISO), werden beim Aktivieren mit klarer Meldung abgelehnt.
  - **Tests.** `tests/test_ui_logic_065.inc` prueft den echten Feed sowie
    Aktivierung mit falscher Pruefsumme, doppelte Aktivierung, Start-Marker,
    fehlgeschlagenen Start, automatischen und manuellen Rueckfall und einen
    fehlenden Slot. Maus-Lauf 7 prueft dieselben Faelle im Boot-Testordner
    und ueber die Fenster-Knoepfe (35 Pruefungen). Insgesamt 289
    Maus-Pruefungen. Sichtpruefungen: `out/probe_b1_pending.png` bis
    `out/probe_b4_manual_fallback.png`, `out/probe_gh_stable.png`,
    `out/probe_gh_beta.png`. Ein echter Boot-Test in QEMU/ISO steht aus.

## Enthalten aus 0.1.0-beta.13

Taskleiste mit Fenster-Vorschau (einzeln und gruppiert), Kontextmenues auf
Fensterschaltflaechen und freier Flaeche, Task-Manager und Zustandsbalken in
Bernstein und Grau; obere Leiste mit Netzwerkstatus, Ton, Kalender und
Benachrichtigungen. Einzelheiten unter `0.1.0-beta.13`.

## Enthalten aus 0.1.0-beta.12

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberflaeche auf
dem Framebuffer (kein X11/Wayland), Partitionierung ueber libparted, Schutz
fuer erkannte Windows-Partitionen, Loeschbestaetigung durch Tippen von
`LOESCHEN`, Installation mit GRUB fuer UEFI und BIOS.

Zwoelfter Stand der Beta-Reihe (`0.1.0-beta.11` + 1). Die ISO liegt als Asset
dieses Releases (`valeos-0.1.0-beta.12-amd64.iso` und `.sha256`), dazu
`TESTING.md`.

## Neu in 0.1.0-beta.12

- **Obere Leiste fertig: Status und Eingriff an einem Ort.** Sie bleibt
  flach, kantig und dicht im dunklen Grau #1c1b19 / #232120 mit Bernstein
  #d9a441; die helle Variante zieht mit.
  - **Netzwerkstatus echt.** Die Leiste liest die Anschluesse aus
    `/sys/class/net`, die Signalguete aus `/proc/net/wireless` und den
    WLAN-Namen per Wireless-Extensions-Ioctl (kein neues Paket, kein
    Hilfsprozess). Angezeigt werden ein Statuspunkt, `LAN verbunden`,
    `WLAN <Name> <Signal>%` oder `Kein Netz`; bei fehlender Verbindung
    zusaetzlich der Hinweis `Kein Kabel angeschlossen` bzw. `Nicht
    verbunden` (im Schnellzugriff). Ein Wechsel an/aus loest wie bisher eine
    Benachrichtigung aus.
  - **Lautstaerke.** Regler direkt in der Leiste (flache Spur, Bernstein-
    Fuellung, eckiger Knopf) mit +/- und Stummschalter (Lautsprecher-Symbol,
    bei Stumm rot durchgestrichen). Der Wert liegt als `volume=` bzw.
    `muted=` in `/etc/valeos/settings.conf` und uebersteht den Neustart.
    Bei Stumm bleibt der Ton aus (`valeos: sound off (..., muted=1)`).
  - **Schnellzugriff.** Klick auf den Netzwerkbereich der Leiste oeffnet ein
    kleines Panel, ohne die Einstellungen-App zu starten: Netzwerk An/Aus
    (schaltet den Anschluss wirklich per `ip link`-Ioctl ab und wieder an,
    `valeos: net on=...`), Lautstaerke mit -/+/Stumm, Theme Dunkel/Hell/
    Automatisch und Benachrichtigungen An/Aus. Jede Aenderung wird sofort
    gespeichert; das Panel traegt den Titel `Schnellzugriff`.
  - **Uhr, Datum und Kalender.** Uhr und Datum stehen rechts in der Leiste
    (und die Uhr weiter in der Taskleiste). Ein Klick darauf oeffnet einen
    kleinen Kalender des aktuellen Monats (Montag zuerst, heutiger Tag
    bernsteinfarben hervorgehoben). Die Glocke mit Zaehler oeffnet das
    Benachrichtigungszentrum; Esc oder ein Klick daneben schliesst Panel und
    Kalender.
  - **Keine neuen Timer.** Netzstatus und Leiste werden im vorhandenen
    1-s-Uhrtakt aktualisiert, Texte nur bei Aenderung geschrieben. Der
    Host-Benchmark misst den Leerlauf jetzt zusaetzlich mit offenem
    Schnellzugriff und offenem Kalender: gleiche Aufweckungen und Flushes
    wie der Leerlauf ohne Panel (Details in `docs/PERFORMANCE.md`), die
    Leerlauf-Flushes sinken sogar, weil die Leiste nicht mehr jede Sekunde
    neu gezeichnet wird.
  - **Tests.** Neue Unit-Tests in `tests/test_ui_logic_061.inc` (Netztext
    und Hinweis, Signalbalken, Lautstaerke mit Stumm, Monatslaengen,
    Schaltjahre, erster Wochentag, Monatsnamen, neue Schluessel im
    Datei-Rundlauf). E2E-Block `0.1.0-beta.12` (`z63`-`z75`) in
    `tests/qemu-052-live.sh`; der installierte Neustart-Test setzt Lautstaerke
    70 und Stumm und prueft beides nach dem Stromaus-/-ein im Schnellzugriff.
    Die Glocke in der Taskleiste ersetzt die Uhr als Zugang zum
    Benachrichtigungszentrum (`tests/qemu-051-live.sh` angepasst).

## Enthalten aus 0.1.0-beta.11


Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberfläche auf
dem Framebuffer (kein X11/Wayland), Partitionierung über libparted, Schutz
für erkannte Windows-Partitionen, Löschbestätigung durch Tippen von
`LOESCHEN`, Installation mit GRUB für UEFI und BIOS.

Elfter Stand der Beta-Reihe (`0.1.0-beta.10` + 1). Die ISO liegt als Asset
dieses Releases (`valeos-0.1.0-beta.11-amd64.iso` und `.sha256`), dazu
`TESTING.md`.

## Neu in 0.1.0-beta.11

- **Fensterverwaltung nachgezogen.**
  - Alt+Tab ist ein Umschalter mit Vorschau: Jeder Eintrag zeigt ein kleines
    Bild des Bildschirms mit dem Fensterrechteck (Halb, Viertel, maximiert)
    darin, dazu Symbol, Titel und Zustand inklusive Andock-Ziel. Alt halten
    und Tab durchschaltet, loslassen wechselt, Esc bricht ab.
  - Andocken: linke/rechte Haelfte und oben maximieren wie bisher; neu sind
    die vier Ecken fuer Viertel (oben/unten links/rechts). Beim Ziehen zeigt
    ein bernsteinfarbener Rahmen mit Beschriftung die Zielflaeche
    ("Links", "Rechts", "Maximiert", "Viertel oben links" ...); die Ecke
    gewinnt gegen den Rand. Ein gezogenes Fenster an der Kante dockt beim
    Loslassen an, Log `valeos: win snap id=... edge=... x=... y=... w=... h=...`.
  - Ecken: 1280x800 mit Taskleiste unten: Viertel 640x361, oben y=30,
    unten y=391.
- **Einstellungen als eigene App.** Das Einstellungsfenster (Startmenue,
  Suche, Desktop) buendelt jetzt das Erscheinungsbild und speichert alles in
  `/etc/valeos/settings.conf`; ein Neustart behaelt die Werte.
  - Theme: Dunkel (mit Bernstein), Hell (helle Palette, dunkle Schrift) und
    Automatisch (hell von 7 bis 19 Uhr, sonst dunkel). Der Wechsel faerbt
    auch schon offene Fenster um (Log `valeos: theme light=... mode=...`);
    im Automatikbetrieb prueft die Uhr jede Sekunde die Stunde.
  - Hintergrund: Raster, Streifen, Bloecke oder Ruhig (neu mit der hellen
    Palette zusammen), weiterhin mit bewegten Punkten an/aus.
  - Taskbar-Groesse: Klein (40 px), Mittel (48 px), Gross (60 px), dazu
    weiterhin Taskleiste unten/oben. Fenster, Startmenue und Symbole folgen
    der neuen Hoehe (Log `valeos: taskbar h=...`).
  - Uhrzeitformat: 24 h / 12 h und Sekunden an/aus (unveraendert).
  - Benachrichtigungen erlaubt: An/Aus auf der Ton-Seite. Bei Aus werden
    keine neuen Eintraege gesammelt und keine Einblendungen gezeigt
    (Log `valeos: notify blocked app="..."`).
  - Akzentfarbe, Ton, Sperre, Sprache, Konto und "Standard" bleiben; das
    Speichern-Log nennt jetzt `theme=... taskbar_size=... notify=...`.
- **Startmenue mit Suche und zuletzt benutzten Apps.** Tippen filtert
  Programme und Einstellungsseiten weiterhin; Enter startet den ersten
  Treffer. Neu stehen die zuletzt benutzten Apps (hoechstens drei, der
  letzte Start zuerst) unter "ZULETZT BENUTZT" oben im Startmenue
  (Log `valeos: recent app=... top=... count=...`).
- **Service und Benchmark.** Unit-Tests in `tests/test_ui_logic_060.inc`
  (Viertel-Andocken, Eck-Zonen, Themewahl nach Uhrzeit, Taskbar-Hoehen,
  zuletzt benutzte Apps, neue Einstellungsschluessel im Datei-Rundlauf); der
  Host-Benchmark misst zusaetzlich den Leerlauf mit drei angedockten
  Fenstern und mit offener Alt+Tab-Vorschau. E2E-Block `0.1.0-beta.11`
  (`z47`-`z62`) in `tests/qemu-052-live.sh`; die festen Kachel-Klicks in
  `tests/qemu-install.sh` und `tests/qemu-051-live.sh` sind an die neue
  Zeile "Zuletzt benutzt" angepasst.

## Enthalten aus 0.1.0-beta.10

- **Bug-Sweep ueber die beta.9-Stellen und neue Ecken.**
  - Tastatur: Umlaute und scharfes S fehlten in der Zeichentabelle (`ä ö ü ß`,
    auch gross); sie werden jetzt als UTF-8 getippt, damit die Schrift sie
    zeigt. Damit lassen sich Namen mit Umlauten, Leerzeichen und Klammern
    tippen (E2E `z36`-`z40`).
  - Umbenennen auf den unveraenderten Namen meldete "Schon vorhanden"; jetzt
    bleibt die Datei ruhig liegen. Zu lange Namen (ueber 99 Zeichen) bekommen
    eine eigene Meldung statt der allgemeinen "Name ungueltig".
  - Dateien-Liste: Sie zeigt hoechstens 512 Zeilen und sagt darunter, wenn
    mehr da sind ("Nur die ersten 512 Eintraege werden angezeigt."), Log
    `valeos: files list n=... trunc=...`. Die E2E prueft eine lange Liste
    (`/usr/bin`, 320 Eintraege, `valeos: files list n=320 trunc=0`) bis zum
    Listenende mit Zebra-Zeilen (`z43`, `z44`).
  - Mausrad scrollt jetzt auch die Dateiliste; Leerer Papierkorb heisst
    "Der Papierkorb ist leer."
  - Dialoge: Esc schliesst jede Rueckfrage ohne Aenderung (Log
    `valeos: files dialog cancel mode=...`), Enter bestaetigt die
    Rueckfrage "Ja, loeschen" / "Ja, leeren" (E2E `z15`-`z17`, `z29`-`z31`).
  - Kopieren abbrechen: Esc leert eine gefuellte Zwischenablage
    ("Kopieren abgebrochen", Log `valeos: files clip clear cut=...`); waehrend
    eines laufenden Kopierens/Verschiebens bricht Esc ab, raeumt die
    Teilkopie weg und laesst den Rest in der Zwischenablage (Log
    `valeos: files paste cancel cut=... done=...`).
  - Fenster: fokussieren, verschieben und stapeln mehrerer Fenster sowie
    Ziehen an den linken, rechten und oberen Rand sind jetzt mit Logs
    (`valeos: win focus id=...`, `valeos: win snap id=... edge=...`) und E2E
    `z02`-`z13` abgesichert.
  - Absturz behoben: Wurde das Objekt unter dem Mauszeiger geloescht (z. B.
    der Neuaufbau des Benachrichtigungszentrums nach "Nicht stoeren"), zeigte
    der Hover-Zustand auf freigegebenen Speicher. Die Mausbewegung danach
    konnte die Oberflaeche abstuerzen lassen; jetzt wird der Zeiger beim
    Loeschen zurueckgesetzt.
- **Kleine Verbesserungen der Oberflaeche.**
  - Dateiliste: Die Spalte, nach der sortiert wird, traegt einen flachen
    bernsteinfarbenen Balken unter der Beschriftung.
  - Fenster ziehen: Nahe dem linken/rechten/oberen Bildschirmrand zeigt ein
    bernsteinfarbener Rahmen mit leichter Fuellung die Flaeche, in die das
    Fenster einrastet.
  - Statuszeile der Dateien: Eine gefuellte Zwischenablage steht in Bernstein
    neben der Anzahl ("1 kopiert" / "1 ausgeschnitten").
- **Tests.** Unit-Tests in `tests/test_ui_logic_059.inc` (Namen mit Umlauten,
  Papierkorb-Namen mit Kollisionen, Fokus/Stapeln/Verschieben mehrerer
  Fenster, Einrasten an den Raendern, rekursiver Suchfilter); E2E-Block
  `0.1.0-beta.10` (`z01`-`z46`) in `tests/qemu-052-live.sh`; die
  Tastaturhilfe `tests/qemu_actions.py` tippt Umlaute und Klammern.

## Enthalten aus 0.1.0-beta.9

## Neu in 0.1.0-beta.9

- **Bug-Sweep ueber die neuen Stellen.**
  - Kontextmenues bei Taskleiste oben: Das Menue rutschte an den oberen Rand
    des Arbeitsbereichs, weil die Untergrenze die obere Leiste war. Jetzt
    bleibt der Anker erhalten (Mausposition bzw. Fenster); Unit-Test in
    `tests/test_ui_logic_058.inc`, E2E `y02`.
  - Bildbetrachter: Der Pixelpuffer der Vorschau wird bei jedem Neuaufbau
    (Zoomen, Drehen, Groessenaenderung) vorher freigegeben; vorher ging bei
    jedem Schritt Speicher verloren.
  - Umbenennen eines Suchtreffers: Ein Treffer der rekursiven Suche heisst
    `Projekte/Datei`. Der Dialog schlug den vollen Namen vor (wegen `/`
    abgelehnt), und ein neuer Name verschob die Datei in den Startordner.
    Jetzt bleibt die Datei im Unterordner; reine Regel `ui_rename_target`
    (Unit-getestet), E2E `y10`-`y14`.
  - Wiederherstellen aus dem Papierkorb legt jetzt auch mehrere fehlende
    Ordner-Ebenen wieder an (vorher nur eine).
  - Einstellungen: Nach einem Klick in ein Textfeld (Benutzername, Passwort)
    oeffnet die Menuestaste wieder das Kontextmenue, und nur ein Feld zeigt
    den Fokusrahmen.
  - Suchfeld der Dateien: Nach dem Schliessen des Kontextmenues tippt die
    Tastatur wieder im Suchfeld (vorher ging der Fokus verloren). Im
    Startmenue startet `Oeffnen` ohne Suchtreffer nichts mehr, und waehrend
    ein Kontextmenue offen ist, aendern Tastendruecke den Suchtext nicht.
  - Mausrad im Startmenue scrollt bei einer Suche die Trefferliste (vorher
    die ausgeblendete Kachelflaeche).
  - Dateien-Suche: jede Taste loest nur noch einen Suchlauf aus, und das
    Suchfeld nutzt bis zu 120 Zeichen.
  - Absturz behoben: Wurde das Objekt unter dem Mauszeiger geloescht (z. B.
    der Neuaufbau des Benachrichtigungszentrums nach "Nicht stoeren"), zeigte
    der Hover-Zustand auf freigegebenen Speicher. Die Mausbewegung danach
    konnte die Oberflaeche abstuerzen lassen; jetzt wird der Zeiger beim
    Loeschen zurueckgesetzt.
- **Kleine Verbesserungen der Oberflaeche.**
  - Aktives Fenster: Die Titelleiste ist heller und traegt einen Rand in der
    Akzentfarbe; inaktive Fenster sind gedaempft.
  - Dateiliste: Zeilen wechseln zwischen zwei warmen Dunkelgrautoenen
    (Zebra); die Auswahl bleibt bernsteinfarben.
  - Startmenue-Suche: ueber der Trefferliste steht die Anzahl der Treffer;
    die Dateien-Suche gibt ohne Treffer einen Tipp auf `Unterordner: An`.
- **Benchmark.** Die auffaellige Phase "Leerlauf, 3 Fenster, Animation an"
  aus Lauf 82 (69 Flushes, 128 934 Pixel) ist kein Rueckschritt der
  Oberflaeche: derselbe Code liefert im Host-Benchmark reproduzierbar 66
  Flushes und 91 566 Pixel. Der Harness flusht jetzt vor Beginn der
  Leerlaufmessung offene Neuzeichnungen des Fensteraufbaus, damit ein
  langsamer Runner keine Aufbau-Pixel in die Messung traegt.

## Enthalten aus 0.1.0-beta.8

## Neu in 0.1.0-beta.8

- **Papierkorb aufgeraeumt.**
  - Neuer Menuepunkt "Wiederherstellen" im Kontextmenue (Maus und Tastatur)
    und neuer Knopf "Wiederherstellen" in der Aktionsleiste. Ein Eintrag
    geht an seinen urspruenglichen Ort aus dem Papierkorb-Index zurueck; ein
    fehlender Ursprungsordner im Startbereich wird wieder angelegt, ein dort
    schon vorhandener Eintrag wird nicht ueberschrieben, und welche
    Laufwerksgrenze (EXDEV) wird per Kopieren und Loeschen ueberbrueckt.
    Log `valeos: files trash restore n=... ok=...`.
  - Die Statuszeile des Papierkorbs zeigt jetzt seine Groesse: Anzahl der
    Eintraege und belegter Platz (Ordner rekursiv gezaehlt), z. B. "1 Eintrag
    · 14,2 KiB belegt" oder "Papierkorb leer". Log
    `valeos: files trash size n=... bytes=...`. Die reine Textregel
    `ui_trash_size_text` ist unit-getestet (`tests/test_ui_logic_057.inc`).
- **Kontextmenue per Tastatur an mehr Stellen.** Menuestaste,
  Kompositionstaste oder Umschalt+F10 oeffnen das Menue auch in den
  Einstellungen ("Uebernehmen", "Vorschau verwerfen", "Schliessen"), im
  Netzwerk-Fenster ("Aktualisieren", "Schliessen") und in der
  Startmenue-Suche ("Oeffnen", "Suche leeren"); in Einstellungen und
  Netzwerk gibt es dasselbe Menue zusaetzlich per Rechtsklick. Im Suchfeld
  der Dateien oeffnet die Menuestaste das Listenmenue fuer den ersten
  Treffer (bzw. die Hintergrund-Punkte ohne Treffer).
- **Bug-Sweep Datei-Ansicht und Suche.**
  - Bildbetrachter: neue Knoepfe "Vergroessern", "Verkleinern", "Drehen"
    und "Naechstes Bild"; Zoom in Stufen von 25 bis 400 Prozent,
    Drehung in 90-Grad-Schritten, grosse Bilder werden in den Rahmen
    eingepasst. Tastatur: "+"/"=", "-", "R" und Pfeil rechts. Die reine
    Bildlogik `ui_image_render` (Drehen, Zoomen, Einpassen,
    Nearest-Neighbour) ist unit-getestet.
  - Textbetrachter: lange Dateien (ueber 8 KiB) zeigen weiterhin den Anfang
    mit Hinweis und lassen sich jetzt per Bild auf/ab, Pfeiltasten,
    Pos1/Ende und Mausrad scrollen (Log `valeos: files view scroll y=...`).
    Esc verlaesst jede Ansicht (Text, Bild, Meldung) und fuehrt zur Liste
    zurueck.
  - Suche: leere Eingabe, keine Treffer und viele Treffer in Startmenue und
    Dateien sind geprueft; der Fokus auf dem aktiven Textfeld geht beim
    Neuaufbau der Fenster nicht mehr verloren (alte Widget-Zeiger werden
    vor dem Aufraeumen fallen gelassen), die Dateien-Suche protokolliert
    `valeos: files search q="..." hits=...`.
- **Kontextmenues bleiben im Bild.** Alle Menues werden ueber die reine
  Regel `ui_ctx_place` platziert, die auch bei schmalem Fenster am rechten
  oder unteren Bildschirmrand den kompletten Menue-Rahmen im Arbeitsbereich
  haelt (Log `valeos: ctx popup n=... x=... y=... w=... h=... right=...
  bottom=...`). Geprueft mit einem schmalen Dateien- und
  Einstellungs-Fenster am rechten Rand.

## Enthalten aus 0.1.0-beta.7

- **Papierkorb aufgeraeumt.**
  - Die Papierkorb-Ansicht zeigt drei Spalten: Name, urspruenglicher Ort und
    Zeitpunkt des Loeschens. Beim Verschieben in den Papierkorb merkt sich
    die App Ort und Zeit in einer versteckten Indexdatei im Papierkorb; alte
    Eintraege ohne diesen Vermerk zeigen "-" in den beiden Spalten.
  - Neuer Knopf "Endgueltig loeschen" in der Aktionsleiste und im
    Kontextmenue des Papierkorbs; "Papierkorb leeren" bleibt. Jedes
    endgueltige Loeschen fragt vorher klar nach ("... endgueltig loeschen?
    Das laesst sich nicht rueckgaengig machen."), auch beim Leeren.
  - Nach dem Loeschen wird der Eintrag aus dem Index entfernt; Strg+Z holt
    einen Eintrag weiterhin zurueck und entfernt dann seinen Vermerk.
  - Unit-Tests fuer die Indexzeilen und die Rueckfrage-Texte in
    `tests/test_ui_logic_056.inc` (Format/Split in `src/ui_logic_files.c`).
- **Kontextmenue per Tastatur.** In der Dateiliste oeffnen die Menuestaste,
  die Kompositionstaste oder Umschalt+F10 dasselbe Menue wie ein Rechtsklick:
  fuer die Zeile unter dem Tastatur-Cursor (ohne Auswahl erscheint das
  Hintergrund-Menue). Pfeil hoch/runter und Pos1/Ende bewegen die Markierung,
  Enter fuehrt den Punkt aus, Esc schliesst das Menue. Im Papierkorb bietet
  das Menue "Oeffnen", "Endgueltig loeschen" und "Rueckgaengig".
- **Bug-Sweep Einstellungen und Netzwerk.**
  - Die sechs Reiter der Einstellungen liefen in einem 944 Pixel breiten
    Fenster (1024er-Bildschirm) rechts ueber den Rand; sie sind jetzt
    schmaler und enden bei 906 Pixeln.
  - Im Konto-Reiter war das Feld "Neues Passwort wiederholen" in solch einem
    Fenster abgeschnitten; die drei Passwortfelder sind jetzt je 280 Pixel
    breit und passen nebeneinander.
  - Nach dem Schliessen der Einstellungen mit verworfener Vorschau blieb die
    alte Statuszeile stehen; sie wird jetzt geleert.
  - Das Netzwerk-Fenster hat einen Knopf "Aktualisieren" (liest die
    Anschluesse neu) und zeigt den Verbindungsstatus aus derselben Quelle wie
    die Aufgabenleiste, sodass Fenster und Leiste nie verschiedenes sagen.
    Schnittstellennamen haben eine feste Spaltenbreite.

## Enthalten aus 0.1.0-beta.6

- **Tastatur in der Dateiliste.** Wenn ein Dateien-Fenster aktiv ist und kein
  Textfeld, Dialog oder Menü davor liegt:
  - Strg+A wählt alle Einträge aus (Log `valeos: files sel all count=...`).
  - Pfeil hoch/runter bewegt die Auswahl Zeile für Zeile und stoppt am Ende,
    Pos1/Ende springt zur ersten/letzten Zeile, die Liste scrollt mit.
  - Umschalt+Pfeil erweitert den Bereich vom Anker bis zur neuen Zeile
    (ersetzt die Auswahl, wie Umschalt+Klick), Umschalt+Pos1/Ende ebenso.
    Jeder Schritt schreibt `valeos: files kb row=... sel count=... anchor=...`.
  - Enter öffnet die Zeile unter dem Tastatur-Cursor (Ordner, Datei, Bild).
  - Entf öffnet für die Auswahl die Rückfrage "In den Papierkorb" und
    verschiebt sie danach; der Cursor wird per neuer reiner Regel
    `ui_kb_step` bewegt (Unit-Tests in `tests/test_ui_logic_055.inc`).
- **Löschen mit Undo-Hinweis.** Nach dem Verschieben in den Papierkorb
  (Knopf, Kontextmenü oder Entf) sagt die Meldung jetzt ausdrücklich
  "Strg+Z macht das rückgängig." (bei mehreren Einträgen ebenso).
- **Bug-Sweep Startmenü und Aufgabenleiste.** Gefunden und behoben:
  - Das Startmenü blieb offen, wenn man in dieser Zeit ein Fenster über die
    Aufgabenleiste minimierte oder aktivierte, über die Titelleisten-Knöpfe
    minimierte, maximierte oder schloss, oder die Uhr (Mitteilungszentrum)
    anklickte. Jetzt schließt das Startmenü in all diesen Fällen.
  - Im Startmenü sprang der Pfeil nach oben oder links ohne vorherige
    Auswahl auf die erste Kachel statt auf die letzte (Umlauf gedacht, aber
    nur für die andere Richtung). `ui_grid_move` startet jetzt richtungs-
    abhängig bei der letzten Kachel.
- **Tests:** neue Unit-Tests für `ui_kb_step`, Tastatur-Auswahl und
  `ui_grid_move`; E2E in BIOS und UEFI um Pos1/Pfeil/Umschalt+Pfeil/Strg+A/
  Enter/Entf/Strg+Z erweitert (Screenshots `u09`–`u13`).

## Enthalten aus 0.1.0-beta.5

- **Rückgängig auch für den Papierkorb.** Löschen in den Papierkorb legt
  jetzt ebenfalls einen Undo-Schritt an. Strg+Z (oder "Rückgängig" im
  Kontextmenü) holt den Eintrag aus dem Papierkorb an seinen alten Ort
  zurück; gibt es den Namen dort schon, wird nichts überschrieben und die
  Meldung sagt das. Im Papierkorb selbst (endgültig löschen) gibt es
  weiterhin kein Rückgängig. Log: `valeos: files undo kind=trash n=...`.
- **Papierkorb leeren nur mit Rückfrage.** Der Knopf "Papierkorb leeren"
  öffnet den Bestätigungsdialog ("Papierkorb leeren?" mit "Ja, leeren" /
  "Abbrechen"); erst die Bestätigung löscht endgültig (im E2E geprüft).
- **Bug-Sweep Fenster- und Suchlogik.** Gefunden und behoben:
  - Treffer der rekursiven Suche tragen einen relativen Namen
    ("Projekte/Rezept.txt"). Öffnen, Kopieren, Ausschneiden, Löschen,
    Umbenennen und Ziehen lehnten solche Namen als ungültig ab. Neuer
    Helfer `ui_path_join_rel` prüft jeden Abschnitt einzeln und hält das
    Ergebnis im Ordner; alle Datei-Aktionen nutzen ihn jetzt.
  - Ein Rechtsklick auf das nicht aktive Dateien-Fenster öffnete das Menü
    des aktiven Fensters mit dessen Koordinaten. Jetzt wird das oberste
    Fenster unter dem Zeiger bestimmt (`ui_wm_top_at`), bei Bedarf
    aktiviert und dessen Menü geöffnet.
- **Strg+Umschalt-Klick im E2E geprüft.** Neuer Schritt in Fenster 2:
  Klick auf Downloads, Strg+Klick auf Bilder, Strg+Umschalt+Klick auf
  Dokumente ergänzt den Bereich (Auswahl 3, Anker 0); Screenshot
  `u07-ctrl-shift-add.png`.
- **Tests:** neue Unit-Tests für `ui_path_join_rel` und `ui_wm_top_at`
  (`tests/test_ui_logic_054.inc`), E2E in BIOS und UEFI um Papierkorb-Undo
  (Screenshot `u08-undo-trash.png`) und Strg+Umschalt-Klick erweitert.

## Enthalten aus 0.1.0-beta.4

- **Bug-Sweep Dateien- und Fensterlogik.** Gefunden und behoben:
  - Schließen eines Dateien-Fensters mit offener Bildvorschau konnte den
    Bild-Zeiger ein zweites Mal freigeben (Fenster löscht seine Widgets, der
    Reset löschte das Bild-Widget noch einmal). Jetzt wird nur ein noch
    gültiges Widget angefasst.
  - Nach einem Neuladen konnte ein Klick auf die Zeile mit der alten
    Doppelklick-Nummer die Datei öffnen, statt sie auszuwählen. Der
    Klick-Zustand wird beim Laden zurückgesetzt.
  - Ein Ordner ließ sich per Ziehen oder Ausschneiden/Einfügen in sich
    selbst oder in einen seiner Unterordner verschieben und schlug dann mit
    einer unklaren Fehlermeldung fehl. Das wird jetzt vorher abgelehnt
    ("kann nicht in sich selbst verschoben werden").
  - Ein Ablegen auf den eigenen Ordner (Ziel = Quellordner des Eintrags)
    meldete "0 Einträge kopiert". Jetzt kommt eine klare Meldung
    ("liegt schon im Zielordner").
  - Zurück/Vor lassen die Statuszeile nicht mehr mit der Meldung aus dem
    vorigen Ordner stehen.
- **Mehrfachauswahl sauber getrennt.** Klick wählt nur diese Zeile,
  Umschalt-Klick wählt den Bereich vom Anker bis zur Zeile (ersetzt die
  Auswahl), Strg-Klick schaltet genau eine Zeile um, Strg+Umschalt-Klick
  ergänzt den Bereich. Die Auswahl bleibt beim Neuladen des Fensters
  erhalten (Sortieren, Suchen, Aktualisieren, nach Verschieben/Kopieren,
  Wiederöffnen), solange der Eintrag noch da ist; der Anker folgt seinem
  Eintrag. Beim Ordnerwechsel wird sie geleert. Jede Auswahländerung und
  jedes Wiederherstellen steht im Serial-Log (`valeos: files sel ...`).
- **Rückgängig für Verschieben und Kopieren.** Jedes Verschieben oder
  Kopieren in einem Dateien-Fenster (Einfügen, Ausschneiden+Einfügen,
  Drag and Drop) legt einen Stapel mit Quell- und Zielpfaden an (bis zu
  3 Schritte je Fenster, 16 Einträge je Schritt). Strg+Z oder
  "Rückgängig" im Listen-Kontextmenü nimmt den letzten Schritt zurück:
  eine Kopie wird wieder entfernt, ein Verschieben wird zurückverschoben.
  Vorhandene Ziele werden nie überschrieben; Teilerfolge und Fehler kommen
  als Meldung und als Log-Zeile
  (`valeos: files undo kind=move|copy n=... ok=... failed=...`).
- **Tests:** neue Unit-Tests für Auswahlbereich, Auswahl-Übernahme beim
  Neuladen und die Selbst-Verschieben-Prüfung (`tests/test_ui_logic_053.inc`),
  E2E in BIOS und UEFI um Strg+Z (zweimal), Klick/Umschalt/Strg-Auswahl und
  Auswahl-Erhalt beim Neuladen erweitert, neue Screenshots `u01`–`u06`.

## Enthalten aus 0.1.0-beta.3

- **Zwei Dateien-Fenster gleichzeitig.** Die App kann zweimal offen sein:
  einmal über Kachel, Desktop-Symbol oder Suche `dateien` geöffnet, öffnet
  derselbe Weg ein zweites Fenster (`Dateien 2`, kleiner unten rechts),
  danach wechselt der Aufruf zwischen beiden. Der gesamte Zustand (Pfad,
  Verlauf, Einträge, Auswahl, Sortierung, Suche, Ansicht, Dialog,
  Zwischenablage, Text-/Bilddaten, Drag-Zustand) liegt jetzt pro Fenster in
  `src/ui_files_state.h` (`FilesWin`, zwei Kontexte) statt in globalen
  Variablen; die Oberfläche setzt den Kontext aus dem Fenster, das das
  Ereignis auslöst. Tastatur (Adressleiste, Suche, Dialog, Alt+Pfeil, Esc,
  Kontextmenü) wirkt auf das aktive Dateien-Fenster.
- **Drag and Drop zwischen den Fenstern.** Eine Zeile oder die ganze
  Auswahl mit der linken Taste auf das andere Dateien-Fenster ziehen und
  dort loslassen: ohne Strg wird verschoben, mit Strg kopiert; fällt die
  Datei auf einen Ordner-Eintrag des Zielfensters, ist dieser Ordner das
  Ziel, sonst der dort angezeigte Ordner. Gleicher Ordner oder ungültiges
  Ziel: nichts passiert. Namen, die im Ziel schon existieren, werden nicht
  überschrieben. Meldungen auf Deutsch („Verschoben“, „Kopiert“,
  teilweise, Fehler), beide Fenster laden danach neu; der Quellliste
  scrollt während des Ziehens nicht weg. Die Entscheidung (gleicher Ordner
  / verschieben / kopieren) steht als `ui_dnd_plan` in
  `src/ui_logic_files.c` und ist unit-getestet; das Ziehen selbst liegt in
  `src/ui_files_dnd.inc`.
- **E2E (BIOS und UEFI):** zweites Fenster öffnen, Verschieben, gleicher
  Ordner ohne Wirkung, Strg-Kopie in einen Ordner, beide Fenster schließen
  (Serial: `valeos: files dnd from=... to=... n=1 copy=0 moved=1 failed=0`),
  neue Screenshots `d00`–`d04`.
- **Tastatur:** Kopieren/Ausschneiden/Einfügen über die Aktionsleiste und
  das Kontextmenü funktioniert unverändert weiter.

## Enthalten aus 0.1.0-beta.2

- **PNG-Vorschau im Bildbetrachter.** Der eigene Bild-Dekoder in
  `src/ui_logic_files.c` liest jetzt auch PNG: zlib/DEFLATE selbst
  entpackt (gespeicherte, feste und dynamische Huffman-Blöcke), Filter
  0–4 (None, Sub, Up, Average, Paeth), 8 Bit tief, Farbtypen 0 (Grau),
  2 (RGB), 3 (Palette mit PLTE), 4 (Grau + Alpha), 6 (RGBA); Alpha wird
  ignoriert, transparente Pixel werden wie RGB gezeigt. Nicht unterstützt
  und mit klarer Meldung abgelehnt: verschränkte (Adam7) Bilder, andere
  Bittiefen, unbekannte Farbtypen, kaputte oder abgeschnittene Dateien,
  Bilder über 4096 Pixel Kantenlänge oder 24 MB Rohdaten. Keine neue
  Abhängigkeit, alles in reinem C, unit-getestet mit festen Byte-Folgen
  (alle fünf Filter, gespeicherter/fester/dynamischer Block, Palette,
  Grau, RGBA) und sieben Fehlerfällen.
- **Beispielbild im Live-System:** `Bilder/Muster.png` wird beim ISO-Bau
  erzeugt; der BIOS- und UEFI-E2E öffnen es und prüfen `view=2`.
- **Unit-Test-Ausgabe** nennt die neue Version.

## Enthalten aus 0.1.0-beta.1 (Korrekturen)

- **Files-E2E:** die Klickpunkte für die Aktionsleiste rechneten den
  Fensterursprung (x = 64) nicht mit und lagen 64 Pixel zu weit links;
  korrigiert, der BIOS-Lauf 66 ist damit grün.

## Enthalten aus 0.1.0-beta.1 (Dateien-App)

- **Dateien-App** als eigenes Fenster (Kachel und Suchtreffer `dateien`,
  fünftes Desktop-Symbol): Seitenleiste (Startordner, Dokumente, Bilder,
  Downloads, Papierkorb, Laufwerke), dichte Liste mit Symbol, Name, Größe
  und Änderungsdatum, sortierbare Spalten, Navigation per Doppelklick,
  Zurück/Vor/Start (Knopf, Alt+Pfeil, Alt+Pos1), editierbare Adressleiste,
  Pfad-Krümel, Suche (Groß/Klein egal, Schalter „Unterordner“),
  Text-Viewer (scrollbar, große Dateien nur als Anfang mit Hinweis),
  Bildanzeige für PPM (P6), BMP (24/32 Bit, unkomprimiert) und PNG,
  Neuer Ordner, Umbenennen, Kopieren, Ausschneiden, Einfügen, Löschen in
  den Papierkorb, Papierkorb leeren, Mehrfachauswahl mit Strg/Umschalt,
  Rechtsklick-Kontextmenü. Kopieren und Ausschneiden gelten für die ganze
  Auswahl (bis zu 16 Einträge), Einfügen meldet „N verschoben/kopiert“
  oder teilweise Fehler. Die Knöpfe der Aktionsleiste haben 10 px Abstand.
  Systemordner wie `/etc` und `/bin` sind nur lesbar; die Logik liegt in
  `src/ui_logic_files.c` (Schnittstelle `src/ui_logic.h`), unit-getestet.
- **Anführungszeichen:** alle Texte der Oberfläche nutzen ASCII-Zeichen
  (die Schrift kennt keine typografischen Anführungszeichen).
- **Benachrichtigungszentrum** (Klick auf die Uhr: letzte Meldungen,
  einzeln oder alle löschen, „Nicht stören“, Toast unten rechts) und
  **sechs Einstellungsseiten** mit Vorschau, Übernehmen, Zurück und
  Speicherung unter `/etc/valeos/settings.conf`: Darstellung (Ton,
  Muster, Animation, Taskleiste unten/oben, Akzent), Uhr & Datum (12/24 h,
  Sekunden), Ton (an/aus, Lautstärke), Bildschirm (Leerlauf-Sperre,
  Sprache), Konto (Benutzername, Passwort ändern) und Standard.
- **Fenster und Taskleiste:** Schaltflächen mit Symbol und Titel
  (Rechtsklick öffnet Minimieren/Wiederherstellen/Schließen, Überfahren
  zeigt eine Vorschau), drei Fensterknöpfe, Doppelklick auf die
  Titelleiste, Größe an den Rändern ziehen (Mindestgröße 420×260),
  Andocken links/rechts, Maximieren am oberen Rand, Alt+Tab-Übersicht,
  Startmenü-Suche über Anwendungen und Einstellungsseiten.
- **Sperrbildschirm und Anmeldung** mit echtem Passwort (gesalzener,
  iterierter SHA-256-Hash in `/etc/valeos/login.conf`; Live-System:
  dokumentiertes Standardpasswort `valeos`), 3 Fehlversuche sperren 15 s,
  Leerlauf-Sperre nach 1/5/15 Minuten.
- **Hintergrund und Akzent:** Raster, Streifen, Blöcke, Ruhig; bewegter
  Hintergrund (sechs Punkte, Standard aus); 8 Akzentfarben plus eigene
  RGB-Farbe mit Lesbarkeits-Aufhellung, Bernstein `#d9a441` als Standard.
- **Installation** mit Lösch-Bestätigung, Passwortabfrage, Fortschritt,
  GRUB für BIOS und UEFI (GPT/ESP), Start des installierten Systems ohne
  ISO.
- **Anonymisierung:** der Vorname des Autors kommt nicht im Repo vor;
  Testkonto und Doku-Beispiele heißen `benutzer` bzw. `Valekuriel`.

## Bekannte Grenzen

- Das Live-System hat das dokumentierte Standardpasswort `valeos` und ist
  damit kein geschützter Betrieb; das installierte System nutzt das im
  Installer gewählte Passwort.
- PNG: nur 8 Bit, nicht verschränkt, Alpha wird ignoriert; Interlaced- und
  16-Bit-PNGs werden mit klarer Meldung abgelehnt.
- Ziehen und Ablegen geht zwischen den beiden Dateien-Fenstern (auf einen
  Ordner-Eintrag oder in den angezeigten Ordner), nicht auf Desktop-Symbole,
  die Seitenleiste oder andere Fenster.
- Das Netzwerkfenster zeigt nur den Status der Anschlüsse aus
  `/sys/class/net`; der App-Store ist noch nicht gebaut
  ([docs/STORE.md](STORE.md)).
- Keine LUKS-Verschlüsselung, kein Suspend/Power-Management.

## Tests

- Host-Unit-Tests der Oberflächenlogik (`tests/test_ui_logic.c`, gebaut mit
  `-Werror`), Host-Benchmark (`tests/bench_host.sh`), QEMU-Smoke und QEMU-E2E
  für BIOS und UEFI (blockierend, mit echten Screenshots), siehe
  [TESTING.md](TESTING.md) und [PERFORMANCE.md](PERFORMANCE.md).

## Runde 9 (0.1.0-beta.14): Update-Pakete statt ISO

- **Update-Pakete.** Releases liefern neben der ISO (nur Neuinstallation)
  fuenf `.vpkg`-Pakete: `security`, `performance`, `qol`, `driver` (live,
  `restart=0`) und `system` (Kernel/Initramfs/Userland, `restart=1`).
  Format, Manifest, Pruefsumme, Migrationsversion und Rueckfall stehen in
  `docs/UPDATES.md`.
- **Bau.** `tools/build-update-packages.sh` erzeugt Manifest + `files/usr/...`
  (Systempaket zusaetzlich Userland, Skripte, `/boot/vmlinuz-lts`,
  `/boot/initramfs.img`) als deterministisches `tar.zst` mit `.sha256`.
  `tools/build-iso-alpine.sh` baut die Pakete nach `out/packages/`; der
  Release-Job laedt sie mit hoch. Lokal geprueft mit
  `tests/test_update_packages.sh` (kein Actions-Lauf, kein QEMU).
- **Updater.** Paketliste einzeln waehlbar mit Art, Version, Groesse und
  Neustart-Hinweis; Bestaetigung mit Anzahl/Groesse; Installation live mit
  atomarem Tausch, Sicherung der alten Dateien unter
  `<updates>/rollback/<type>-<version>/`, Zustand in `packages.conf`
  (`active`, `pending`, `rolled_back`) und Statusanzeige im Fenster.
  ISO-only-Releases bieten keine Paketinstallation an.
- **Testfeed und Harness.** `tests/update_feed_server.py` baut die fuenf
  Pakete lokal und liefert `/packages.json`, `/packages-bad.json` sowie einen
  gedrosselten Download. Modus 9 (`tests/host_ui_mouse.c`) prueft:
  Auswahl einzelner Pakete (security+qol), Live-Installation mit Sicherung,
  Systempaket mit `Neustart noetig`, Rueckfall nach fehlgeschlagenem Start,
  falsche Pruefsumme, Abbruch eines laufenden Paket-Downloads. Die
  Unit-Tests (`tests/test_ui_logic_066.inc`) pruefen Manifest, Typen,
  Neustartregeln, Pruefsumme, Pfadschutz, `requires`, `pending -> active`
  und Rollback.
- **Offen.** Boot-Wechsel fuer das Systempaket (GRUB/Initramfs-Slot) und
  echter Neustart-Test in QEMU haengen noch an der Boot-Integration; der
  Release-Bau wurde nicht in Actions ausgefuehrt.


## Runde 10 (0.1.0-beta.14): Systempaket im Boot-Wechsel

- **Pending-Slot:** Das Systempaket legt nach dem Entpacken einen
  Boot-Slot mit Kernel und Initramfs an, schreibt `boot.conf` und erzeugt
  GRUB-Eintraege fuer Update und Rueckfall. Der Start-Marker wird erst nach
  erfolgreichem Start gesetzt.
- **Automatischer Rueckfall:** Fehlt der Marker beim naechsten Start,
  verwirft `ui_boot_begin` den Slot und `ui_pkg_boot_begin` stellt die
  gesicherten Dateien wieder her; das Paket wird `rolled_back`.
  Erfolgreicher Start setzt das Paket auf `aktiv` und committet den Slot.
- **Updater:** Systempakete sind nicht vorausgewaehlt; Liste und
  Bestaetigung zeigen Art, Groesse, Neustart-Hinweis und die Meldung, dass
  ein fehlgeschlagener Start automatisch zurueckfaellt.
- **Release-Workflow:** neuer Pruefschritt vor dem Release (ISO + fuenf
  `.vpkg` + `.sha256`, Pruefsummen, Manifeste, Systempaket-Inhalt,
  Pfadschutz); Upload unveraendert an das Release. Nicht ausgeloest.
- **Tests:** `test_ui_logic_067.inc` und Harness Modus 9 mit Boot-Testordner
  (erfolgreicher Start mit Marker, fehlender Marker mit Rollback,
  gemeinsame Installation security+qol+system). Kein QEMU/ISO-/Actions-Lauf.
