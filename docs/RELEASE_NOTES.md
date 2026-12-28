# ValeOS 0.5.2 (Entwurf, nicht veröffentlicht)

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberfläche auf
dem Framebuffer (kein X11/Wayland), Partitionierung über libparted, Schutz
für erkannte Windows-Partitionen, Löschbestätigung durch Tippen von
`LOESCHEN`, Installation mit GRUB für UEFI und BIOS.

Dieser Entwurf ist nicht als Release veröffentlicht: kein Tag `v0.5.2`,
kein Release-Post. Die Datei beschreibt nur den Stand auf `main`.
Version 0.5.2. Alle Funktionen aus 0.5.1 bleiben.

## Neu in 0.5.2: Dateien-App

- **Eigenes Fenster „Dateien“** im Startmenü (Kachel und Suchtreffer
  `dateien`) und auf dem Desktop (fünftes Symbol).
- **Seitenleiste links:** Startordner (`/home/<Benutzer>`), Dokumente,
  Bilder, Downloads, Papierkorb und Laufwerke (eingehängte Geräte unter
  `/media` und `/run/media`). Fehlende Standardordner werden beim ersten
  Öffnen angelegt.
- **Liste rechts:** dichte Zeilen mit Symbol, Name, Größe,
  Änderungsdatum; Klick auf die Spaltenköpfe sortiert (Name, Größe,
  Datum; zweiter Klick kehrt die Reihenfolge um), Ordner stehen oben.
- **Navigation:** Doppelklick öffnet Ordner und Dateien, Zurück/Vor/Start
  per Knopf und Alt+Pfeil links/rechts, Start per Alt+Pos1, editierbare
  Adressleiste für den direkten Pfad (Enter), Pfad-Krümel oben.
- **Suche** im aktuellen Ordner über das Suchfeld, Groß-/Kleinschreibung
  und Umlaute egal (`bucher` findet `Bücher`); Schalter „Unterordner“
  nimmt Unterordner mit auf, Treffer zeigen ihren relativen Pfad.
- **Ansehen:** Textdateien im internen Viewer (scrollbar, bei mehr als
  8 KiB nur der Anfang mit Hinweis „Nur der Anfang der Datei wird
  angezeigt“), Bilder als PPM (P6) und unkomprimiertes BMP (24/32 Bit)
  eingepasst mit Pixelangabe, PNG mit klarer Meldung; unbekannte Typen
  nennen den Dateinamen. Binärdaten werden nicht als Text geöffnet.
- **Verwalten:** Neuer Ordner, Umbenennen, Kopieren, Ausschneiden,
  Einfügen (auch Ordner mit Inhalt), Löschen mit Bestätigung in den
  Papierkorb (`/home/<Benutzer>/.papierkorb`, doppelte Namen werden zu
  `Name (2).ext`), Papierkorb leeren mit Nachfrage, endgültiges Löschen
  im Papierkorb mit Nachfrage. Mehrfachauswahl mit Strg (einzeln
  umschalten) und Umschalt (Bereich), Rechtsklick-Kontextmenü in der
  Liste (Öffnen, Umbenennen, Kopieren, Ausschneiden, Einfügen, Löschen;
  auf freier Fläche Aktualisieren, Neuer Ordner, Einfügen).
- **Meldungen:** Jede Aktion meldet Erfolg oder Fehler auf Deutsch als
  Statuszeile und als Benachrichtigung (0.5.1), z. B. „Ordner angelegt“,
  „In den Papierkorb verschoben“, „Keine Berechtigung.“, „Datei oder
  Ordner ist nicht mehr da.“, „Der Ordner ist nicht leer.“
- **Sicherheit:** Systemordner wie `/etc`, `/bin`, `/usr`, `/boot`, `/`
  sind nur lesbar; Schreibaktionen werden mit „Geschützter Ordner“
  abgelehnt. `/proc`, `/sys`, `/dev` und `/run` (außer `/run/media`) sind
  gesperrt. Erlaubt zum Schreiben sind nur Startordner, `/tmp`,
  `/var/tmp`, `/root`, `/srv`, `/mnt`, `/media` und `/run/media`.
  Pfade werden normalisiert (`..` wird aufgelöst) und Namen mit `/`,
  `..` oder Steuerzeichen abgelehnt.
- **Logik getrennt:** Sortierung, Größen-/Datumsformat, Suche/Filter,
  Pfad-Auflösung, Schreib-/Leseregel, Auswahl, Papierkorb-Namen,
  Texterkennung/-kürzung und Bild-Dekodierung (PPM/BMP) liegen in
  `src/ui_logic_files.c` (Schnittstelle in `src/ui_logic.h`) und sind
  unit-getestet; das Zeichnen in `src/ui_files.inc` und
  `src/ui_files_view.inc`.
- **Tests:** BIOS- und UEFI-E2E öffnen die App, gehen durch Ordner,
  öffnen Text-, BMP- und PPM-Dateien, legen einen Ordner an, benennen um,
  kopieren/einfügen, löschen in den Papierkorb, leeren ihn, suchen mit und
  ohne Unterordner und schließen das Fenster; jeder Schritt mit
  Screenshot. Host-Benchmark unverändert im Rahmen der Schwankung.
- Version 0.5.2. Alle Funktionen aus 0.5.1 bleiben.

## Neu in 0.5.1: Benachrichtigungen und Einstellungen, die wirken

- **Benachrichtigungszentrum:** Ein Klick auf die Uhr in der Taskleiste
  öffnet rechts ein Panel mit den letzten 20 Benachrichtigungen (Symbol,
  App-Name, Titel, Text, Uhrzeit, ungelesen/gelesen mit Bernsteinbalken).
  „Alle löschen“ leert die Liste, das × an einem Eintrag löscht ihn einzeln,
  ein Klick auf einen Eintrag markiert ihn als gelesen. Der Schalter
  „Nicht stören“ sammelt neue Meldungen nur noch, ohne Einblendung. Die Uhr
  zeigt die Zahl der ungelesenen Meldungen als kleines Bernsteinfeld.
  Esc oder ein Klick daneben schließt das Panel.
- **Echte Meldungen:** Jede Benachrichtigung kommt aus einer echten Aktion:
  Anmeldung/Entsperren („Angemeldet“, „Willkommen zurück, <Benutzer>“),
  Fenster minimiert/geschlossen (auch aus dem Taskleisten-Menü),
  Netzwerkstatus-Wechsel (operstate eines echten Anschlusses, geprüft im
  Sekundentakt der Uhr), Installation abgeschlossen/fehlgeschlagen,
  Update-Hinweis beim ersten Start einer neuen Version
  (`/etc/valeos/last-version`), Dateizugriffsfehler (z. B.
  `settings.conf` oder `login.conf` nicht schreibbar) und übernommene
  Einstellungen. Kein erfundener Text.
- **Toast:** Neue Meldungen erscheinen kurz (4,5 s) unten rechts mit
  App-Name, Titel und Text. Ein Klick auf den Toast öffnet das Zentrum.
  Bei „Nicht stören“ wird kein Toast gezeigt. Mit Ton an ertönt zusätzlich
  ein kurzer Signalton (PC-Speaker-Glocke auf dem ersten VT; der Test-QEMU
  hat keinen Lautsprecher, deshalb protokolliert der Serial-Log
  `valeos: sound beep volume=N` bzw. `sound off`).
- **Einstellungen in sechs Seiten** mit sofortiger Vorschau, „Übernehmen“
  und „Zurück“ (auch Schließen des Fensters verwirft die Vorschau):
  - Darstellung: Hintergrund-Ton, Muster, bewegter Hintergrund, Taskleiste
    unten/oben, Akzentfarbe (8 Schalter + eigene RGB-Werte).
  - Uhr & Datum: 24/12 Stunden, Sekunden an/aus.
  - Ton: Benachrichtigungston an/aus, Lautstärke 0–100 (Schritt, Leise 25,
    Mittel 60, Laut 100).
  - Bildschirm: Sperre nach 1, 5 oder 15 Minuten ohne Eingabe (oder aus),
    Sprache Deutsch/English.
  - Konto: Benutzername (1–20 Zeichen), Passwort ändern mit Prüfung des
    alten Passworts und Wiederholung (schreibt einen neuen gesalzenen
    Hash nach `/etc/valeos/login.conf`).
  - Standard: zweistufiges Zurücksetzen auf die Werte der frischen
    Installation (Passwort und Benachrichtigungen bleiben).
- **Alles bleibt nach dem Neustart:** Die Einstellungen liegen als
  Schlüssel-Wert-Datei in `/etc/valeos/settings.conf` (auf der
  installierten Platte; sonst `/run/valeos/`, `/tmp/`). Alte 0.5.0-Dateien
  werden weiter gelesen, fehlende Schlüssel erhalten die Standardwerte.
- **Taskleiste oben:** Statusleiste und Taskleiste tauschen die Plätze,
  die Arbeitsfläche bleibt gleich hoch; Fenster, Andocken, Desktop-Symbole,
  Startmenü, Kontextmenüs und Benachrichtigungs-Panel folgen der Position.
- **Sperrbildschirm:** Uhr und Datum folgen 12/24 h, Sekunden und Sprache;
  die Anmeldung zeigt den Benutzernamen („Anmeldung · joris“ /
  „Sign in · joris“).
- **Sprache:** English gilt für Leisten, Datum, Anmeldung, Meldungen und
  die Einstellungsseiten; die Texte der Programme (Hilfe, Installer,
  System, Netzwerk) bleiben vorerst deutsch.
- Logik (Benachrichtigungsliste, Einstellungen lesen/schreiben,
  Uhr/Datum, Arbeitsfläche, Leerlauf-Sperre, Netzwechsel, Update-Hinweis,
  Passwortwechsel-Prüfung) liegt rein in `ui_logic.c` und ist unit-getestet.

# ValeOS 0.5.0 (Entwurf, nicht veröffentlicht)

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberfläche auf
dem Framebuffer (kein X11/Wayland), Partitionierung über libparted, Schutz
für erkannte Windows-Partitionen, Löschbestätigung durch Tippen von
`LOESCHEN`, Installation mit GRUB für UEFI und BIOS.

Dieser Entwurf ist nicht als Release veröffentlicht: kein Tag `v0.5.0`,
kein Release-Post. Die Datei beschreibt nur den Stand auf `main`.

Änderungen gegenüber 0.4.9 (Fenster und Taskleiste alltagsreif):

- **Taskleiste mit Fensterschaltflächen:** Jedes offene Fenster erscheint
  als Schaltfläche mit Symbol und Titel (200×36 Pixel, ab x=96). Klick holt
  ein Fenster nach vorn, Klick auf das aktive minimiert es, ein weiterer
  Klick holt es zurück. Minimierte Fenster bleiben sichtbar, aber gedämpft.
  Die aktive Schaltfläche trägt den Bernstein-Akzent. Rechtsklick öffnet
  das Fenstermenü „Minimieren“, „Wiederherstellen“, „Schließen“.
- **Zuverlässige Fensterknöpfe:** Schließen (rot), Minimieren (gelb) und
  Maximieren/Wiederherstellen (grün) oben links arbeiten in jedem Zustand
  (normal, gedockt, maximiert). Doppelklick auf die Titelleiste maximiert
  und stellt wieder her. Ein gedocktes oder maximiertes Fenster lässt sich
  an der Titelleiste herunterziehen: es stellt sich wieder her und folgt
  dem Zeiger in derselben Geste, sodass es sich sofort neu andocken lässt.
- **Größe und Position:** Ziehen an rechtem, linkem oder unterem Rand
  ändert die Größe (Mindestgröße 420×260, Fenster bleiben über der
  Taskleiste und im Bildschirm). Verschieben wird auf die Arbeitsfläche
  begrenzt; ein Wiederherstellungs-Rechteck, das nicht mehr passt, wird
  beim Wiederherstellen geklemmt.
- **Andocken:** Ziehen an den linken oder rechten Bildschirmrand dockt das
  Fenster auf die halbe Breite, an den oberen Rand maximiert es. Die
  Andockzonen sind 6 Pixel breit (oben 2 Pixel unter der Statusleiste).
- **Alt+Tab:** Übersicht aller offenen Fenster; Alt halten und Tab schaltet
  durch (Shift+Tab rückwärts), Loslassen wechselt. Kurzes Alt+Tab wechselt
  zum zuletzt aktiven Fenster, Esc bricht ab. Minimierte Fenster stehen in
  der Übersicht und kommen beim Wählen zurück.
- **Startmenü-Suche:** Findet Anwendungen und Einstellungsseiten („Ton“,
  „Netzwerk“, „Hintergrund“, „Uhrzeit“, „Animation“, „Akzentfarbe“, „Sperren“
  u. a.) über Titel und Stichwörter, inklusive Umlaut-Varianten
  (`loeschen`/`löschen`). Nicht-leere Suche zeigt eine Trefferliste mit dem
  ersten Treffer ausgewählt; Enter startet den Treffer, Pfeiltasten bewegen
  die Auswahl. Leere Suche zeigt die Kacheln wie bisher, jetzt mit der
  Kachel „Netzwerk“ (Statusfenster, liest `/sys/class/net`).
- **Fokus:** Die Fenster- und Fokuslogik liegt als reine Ganzzahl-Logik in
  `UiWinMan` (`ui_logic.c`): Z-Reihenfolge, MRU, genau ein aktives Fenster,
  Minimieren/Wiederherstellen, Andocken, Größen- und Positionsgrenzen,
  Alt+Tab-Auswahl. `ui.c` hält nur noch LVGL-Handles. Nach dem Entsperren
  bleibt der Fokus erhalten, eine offene Alt+Tab-Übersicht wird beim
  Sperren geschlossen.
- **Performance:** Der Leerlauf bleibt unter der Vorgabe von 22
  Aufweckungen pro 2 s (Host-Benchmark: 16 im Leerlauf, 18 mit drei offenen
  Fenstern; Animation an 36). Der 200-ms-Takt läuft weiterhin nur bei
  aktivierter Animation. Neue Benchmarks messen Leerlauf mit drei offenen
  Fenstern und das Ziehen eines Fensters mit drei offenen Fenstern.
  Messwerte in `docs/PERFORMANCE.md`.
- **Tests:** Unit-Tests für Minimieren/Wiederherstellen, Taskleisten-Klicks,
  Z-Reihenfolge, Alt+Tab-Reihenfolge (halten, tippen, Shift+Tab, Esc),
  Andocken, Randbegrenzung, Größenänderung von jeder Kante, Andockzonen
  und Suchtreffer. BIOS- und UEFI-E2E erweitert um Suche „Netzwerk“ mit
  Enter, „hintergrund“ mit Pfeilauswahl, Doppelklick auf die Titelleiste,
  Minimieren über Knopf und Taskleiste, Fenstermenü, Alt+Tab (Übersicht,
  Wechsel, kurzes Tippen, Esc), Kantenziehen, Andocken links/rechts/oben,
  Zurücksetzen vom Maximiert-Knopf und Begrenzung über der Taskleiste.
- **Installationsseite:** Der Klick auf „LÖSCHEN & INSTALLIEREN“ zeigt
  wieder sofort die Fortschrittsseite und startet die Installation; ein
  Größenziehen des Fensters während der Installation baut die Seite neu
  auf, ohne eine zweite Installation zu starten.
- Version 0.5.0. Alle Funktionen aus 0.4.9 bleiben.

Änderungen aus 0.4.9 (weiterhin enthalten):

- **Bewegter Hintergrund ist echt:** Sechs flache Punkte (6×6 Pixel in der
  Akzentfarbe) wandern langsam über die Arbeitsfläche und prallen an den
  Rändern ab, statt am Rand zu springen. Die Bewegung ist reine
  Ganzzahl-Rechnung (`ui_anim_init`/`ui_anim_step` in `ui_logic.c`) und
  dadurch unit-testbar: ein Pixel Schritt pro Richtung, Positionen immer
  innerhalb der Fläche, Reflexion an jeder Kante.
- **Abschaltbar:** Einstellungen → „Bewegter Hintergrund“ An/Aus (Standard:
  Aus). Die Wahl wird in `settings.conf` gespeichert.
- **Sparsam:** Der Zeittakt (200 ms) existiert nur, solange die Animation
  an ist und der Bildschirm nicht gesperrt ist. Beim Sperren/Anmelden wird
  er gelöscht, beim Entsperren nur bei „An“ neu angelegt. Aus (Standard)
  bleibt der Leerlauf bei den 22 Aufweckungen pro 2 s aus 0.4.5; an kostet
  er 13 Aufweckungen pro 2 s (6,5/s) für sechs kleine Rechtecke.
  Host-Benchmark: aus 22 Wakeups / 6 Flushes / 72.176 Pixel, an 35 / 66 /
  89.006 Pixel (jeweils 2 s Leerlauf, `docs/PERFORMANCE.md`).
- **Tests:** Unit-Tests für die Punktbewegung (Startlage, Grenzen in 3000
  Schritten, Reflexion statt Sprung, winzige Fläche, leere Listen). E2E in
  BIOS und UEFI: Animation einschalten, Einstellungen schließen, zwei
  Aufnahmen 2,5 s auseinander vergleichen (Punkte bewegen sich), Animation
  ausschalten, zwei Aufnahmen 1,5 s auseinander vergleichen (Desktop
  still). Der Host-Benchmark misst beide Zustände.
- Version 0.4.9. Alle Funktionen aus 0.4.8 bleiben.

Änderungen aus 0.4.8 (weiterhin enthalten):

- **Sperrbildschirm mit echtem Passwort:** Super+L und „Sperren“ zeigen
  denselben Anmeldebildschirm wie der Start. Das Passwortfeld ist maskiert
  (`*`), Enter bestätigt, Esc und ein Klick auf den Hintergrund heben die
  Sperre nicht mehr auf. Falsche Eingabe zeigt eine klare Meldung
  („Falsches Passwort. Noch 2 Versuche.“), nach 3 Fehlversuchen ist die
  Anmeldung 15 Sekunden gesperrt; während der Sperre wird auch das richtige
  Passwort nicht angenommen.
- **Anmeldung nach dem Booten:** Das installierte System zeigt beim Start
  denselben Anmeldebildschirm, bevor die Oberfläche freigegeben wird
  („Anmeldung“ statt „Gesperrt“). Nach dem Entsperren ist das Startmenü
  offen und Tastatur sowie Maus funktionieren sofort.
- **Passwortquelle ist der Installer:** Es gab im Projekt bisher keine
  Passwort- oder LUKS-Abfrage (LUKS ist laut Architektur ausdrücklich nicht
  Teil von ValeOS). Die Bestätigungsseite des Installers fragt daher nach
  einem Anmeldepasswort (mind. 4 Zeichen, ohne Leerzeichen; physische
  Tastatur oder Bildschirmtastatur nach Klick ins Feld). Ohne gültiges
  Passwort bleibt „LÖSCHEN & INSTALLIEREN“ deaktiviert. Gespeichert wird
  nur ein gesalzener, 4096-fach iterierter SHA-256-Hash
  (`valeos-pw-v1 <salt> <hash>`) in `/etc/valeos/login.conf` (Modus 0600),
  nie Klartext; die Übergabe an den Dienst läuft über eine root-only-Datei
  und nicht über Kommandozeile oder Protokoll.
- **Live-System:** Dokumentiertes Standardpasswort `valeos`; der Installer
  überschreibt `/etc/valeos/login.conf` auf dem installierten System mit
  dem eingegebenen Passwort.
- **LUKS:** Es gibt keine LUKS-Verschlüsselung in ValeOS; ein LUKS-Passwort
  kann die Anmeldung daher nicht blockieren.

Bekannte Einschränkungen (offen):

- Dateien-App: PNG-Bilder werden nicht angezeigt (nur PPM und
  unkomprimiertes BMP; PNG zeigt einen Hinweis).
- Dateien-App: Drag and Drop zwischen Fenstern ist nicht eingebaut;
  Verschieben geht über Ausschneiden und Einfügen.
- Dateien-App: Der Papierkorb hat keinen eigenen Wiederherstellen-Knopf;
  Einträge lassen sich im Papierkorb öffnen, umbenennen, kopieren oder
  endgültig löschen.
- Dateien-App: Die Ansicht ist eine dichte Liste; eine Kachel-/Symbol-
  ansicht gibt es nicht. Laufwerke werden nur angezeigt, nicht
  eingehängt oder ausgehängt.
- Eine Andock-Vorschau beim Ziehen (halbtransparentes Zielrechteck) gibt es
  nicht; das Fenster dockt beim Loslassen an. Eine Tastaturvorschau fehlt.
- Ziehen mit gedrückter Maustaste über den Bildschirmrand hinaus wird über
  die Mausposition begrenzt (USB-Tablet); ein Fenster folgt dem Zeiger nicht
  über den Rand hinaus.
- Die Taskleiste zeigt höchstens acht Fensterschaltflächen (eine je App);
  mehr Apps gibt es derzeit nicht.
- Der Netzwerkstatus ist nur Anzeige (liest `/sys/class/net`); verwalten
  oder verbinden kann er nicht.

- Es gibt keine LUKS-Verschlüsselung; die geforderte Trennung von LUKS und
  Anmeldung ist damit gegenstandslos, aber auch nicht implementiert.
- Das Live-Standardpasswort `valeos` steht in der Dokumentation und ist
  kein Schutz für das Live-System; es ist nur die dokumentierte Vorgabe,
  damit derselbe Anmeldebildschirm überall gilt.
- Das installierte Passwort wird nur in `/etc/valeos/login.conf` (Root,
  0600) gespeichert; eine Benutzerverwaltung mit mehreren Konten gibt es
  nicht.
- Aufwachen aus Suspend: einen Suspend/Power-Management-Pfad gibt es noch
  nicht; die Anmeldung greift bei Super+L und beim Start.
- `VGA` und `virtio-vga` unter OVMF sowie ein sichtbares QEMU-Fenster sind
  nicht getestet; UEFI ist headless mit `bochs-display` getestet, BIOS mit
  Standard-`VGA`.
- Eigene Akzentfarben werden im E2E nur über einen RGB-Schritt geprüft;
  extreme Werte decken Unit-Tests ab.
- App-Store bleibt Platzhalter (Flathub folgt).
- Kein Start von echtem Windows getestet (nur Erkennung/Eintrag).
- Kein 32-Bit-Build; getestet ist x86_64.
- Kein Tag, kein Release, Repo bleibt privat.
