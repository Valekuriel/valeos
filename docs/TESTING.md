# ValeOS testen (0.1.0-beta.14)

Stand: 30.12.2026. Getestet wird headless in QEMU (SeaBIOS und OVMF/UEFI).

## ISO in einer VM starten (BIOS, empfohlen)

- VM mit 2 GB RAM, 20 GB leerer Platte (RAW/qcow2), ISO als CD/DVD, BIOS/SeaBIOS.
- 5 Sekunden warten oder Enter drücken: "ValeOS 0.1.0-beta.14 starten".
- Nach dem Start erscheint der **Anmeldebildschirm**. Im Live-System ist das
  dokumentierte Standardpasswort `valeos` (das installierte System nutzt das
  im Installer gewählte Passwort). Passwort tippen, Enter. Esc und Klick auf
  den Hintergrund heben die Sperre nicht auf.
- Danach erscheint der Desktop: dünne Statusleiste oben, Leiste unten
  (Start, Fensterschaltflächen, Netzstatus, Uhr), Startmenü links mit Gruppen,
  Suche, acht Kacheln mit Symbolen (jetzt mit „Netzwerk“) und Neu
  starten/Ausschalten. Hinter dem
  Menü: dunkelgrauer Hintergrund mit flachem Raster, Desktop-Symbole links.
- Der Mauszeiger ist als Pfeil sichtbar und folgt der Maus.

## Wiederherstellung (0.1.0-beta.14)

- Eine Sicherung der Partitionstabelle entsteht bei jedem Installationslauf
  vor dem ersten Schreiben: im Live-System unter `/run/valeos/backups`, im
  installierten System unter `/var/lib/valeos/backups` (Dateien `<name>.sfdisk`,
  `<name>.meta`, `<name>-head.bin`, `<name>-tail.bin`).
- Fenster `Laufwerke` öffnen und in der Kopfzeile `Wiederherstellen` klicken
  (oder auf der Fehlerseite der Installation `Sicherung wiederherstellen`).
- Die Liste zeigt Name, Platte, Zeit (UTC), Größe und Quelle (`RAM
  (Live-Sitzung)` oder `System (installiert)`). Eine Zeile anklicken, dann
  `WIEDERHERSTELLEN` tippen (Feld oder physische Tastatur): Der Knopf wird
  bernsteinfarben; Enter oder Klick schreibt die alte Partitionstabelle
  zurück.
- Ergebnis: grüne Zeile mit Kernelsatz („Kernel hat die Partitionstabelle neu
  gelesen“ oder „… erst beim Neustart neu“) und Toast, sonst rote Zeile mit
  Grund. Protokoll: `/run/valeos/restore.log`; Log `valeos: restore name=...
  ok=...`.
- Sicherheit: falscher Token, unbekannter Name, falsche Plattengröße oder
  -seriennummer, eingebundene Platte oder beschädigte Sicherung (Prüfsumme,
  fehlende oder zu kurze Kopf-/Fussdatei) brechen ohne Schreiben ab. Dateien
  werden nicht wiederhergestellt.
- Taskleiste mit vielen Fenstern: ab sechs Fenstern schrumpfen die
  Schaltflächen, bleiben vor Status, Glocke und Uhr und lassen unter 120 px
  Breite das Symbol weg.

## Taskleiste (0.1.0-beta.13)

- Mit der Maus (ohne Klick) auf eine Fensterschaltflaeche der Taskleiste
  fahren: Darueber erscheint die Vorschau mit Miniatur, Titel und Zustand.
  Klick auf die Vorschau holt das Fenster nach vorn.
- Zwei Dateien-Fenster oeffnen (Startmenue, Suche `dateien`, Enter, noch
  einmal): Ueber der Dateien-Schaltflaeche erscheint die gruppierte Liste
  `Dateien · 2 Fenster`; Klick auf eine Zeile holt dieses Fenster nach vorn.
- Rechtsklick auf eine Fensterschaltflaeche: `Oeffnen`, `Minimieren`,
  `Maximieren`, `Schliessen`.
- Rechtsklick auf die freie Flaeche der Taskleiste: `Task-Manager oeffnen`,
  `Taskleisten-Einstellungen` (Einstellungen, Reiter Darstellung) und
  `Anheften von Apps` (Hinweis-Toast). Der Task-Manager zeigt Laufzeit,
  Speicher und alle offenen Fenster mit Zustand und `Oeffnen`.
- Zustaende: aktives Fenster bernsteinfarben (Rahmen, Symbol, Balken),
  offenes Fenster mit grauem Balken, minimiertes Fenster gedämpft.

## Ablauf in der Oberfläche

1. Startmenü: Kacheln sind in „System & Geräte“ und „Weitere Programme“
   gruppiert. Der Bereich scrollt (Mausrad, Ziehen, Pfeiltasten/Tab).
2. Suche: ins Suchfeld klicken und tippen. Die Suche findet Anwendungen
   und Einstellungsseiten über Titel und Stichwörter (z. B. `netzwerk`,
   `ton`, `hintergrund`, `sperren`, `loeschen`). Nicht-leere Suche zeigt eine
   Trefferliste, der erste Treffer ist ausgewählt; Pfeiltasten bewegen die
   Auswahl, Enter startet den Treffer (bei Einstellungsseiten öffnet sich
   Einstellungen mit Toast, z. B. „Einstellungen: Ton“). Leere Suche zeigt
   die Kacheln; das × leert die Suche.
3. Kachel „Installieren“ öffnet das Fenster „Installation“; das Startmenü
   schließt sich. „System“, „Einstellungen“, „Netzwerk“, „Hilfe“ und
   „App-Store“ und „Notizen“ öffnen eigene Fenster. „Sperren“ zeigt den
   Sperrbildschirm. Notizen: Text schreiben, Strg+S speichert in
   `~/Notizen`, Strg+N beginnt eine neue Notiz, die Statuszeile zeigt
   Wort- und Zeichenzahl.
   Das Netzwerkfenster zeigt nur den Status der Anschlüsse aus
   `/sys/class/net` (keine Verwaltung).
4. Fenster: Titelleiste ziehen verschiebt (bleibt über der Taskleiste und im
   Bildschirm). An den linken/rechten Rand ziehen dockt halbseitig an, an
   den oberen Rand maximiert. Ziehen an linkem, rechtem oder unterem Rand
   ändert die Größe (Mindestgröße 420×260); die Ecke unten rechts zieht
   ebenfalls. Drei Knöpfe oben links: schließen (rot), minimieren (gelb),
   maximieren/wiederherstellen (grün); Doppelklick auf die Titelleiste
   maximiert und stellt wieder her. Ziehen an der Titelleiste eines
   gedockten oder maximierten Fensters stellt es zuerst wieder her und
   verschiebt es dann in derselben Geste (Neu-Docken inklusive). Taskleiste: jede offene App hat eine
   Schaltfläche mit Symbol und Titel. Klick holt ein Fenster nach vorn,
   Klick auf die aktive Schaltfläche minimiert es, ein weiterer Klick holt
   es zurück; minimierte Schaltflächen sind gedämpft, die aktive trägt den
   Bernstein-Akzent. Rechtsklick auf eine Schaltfläche öffnet „Minimieren“,
   „Wiederherstellen“, „Schließen“. Überfahren zeigt eine Vorschau mit Titel
   und Zustand.
   Alt+Tab: Alt halten, Tab schaltet durch die Übersicht aller offenen
   Fenster (Shift+Tab rückwärts), Loslassen wechselt; kurzes Alt+Tab wechselt
   zum zuletzt aktiven Fenster; Esc bricht ab. Immer genau ein Fenster ist
   aktiv, die Tastatur geht an das aktive Fenster.
5. Einstellungen:
   - Hintergrund-Ton: Dunkelgrau (`#232120`/`#1c1b19`), Anthrazit, Warm.
   - Hintergrundbild: Raster, Streifen, Blöcke, Ruhig. Flache Muster aus
     Rechtecken in drei Tönen, kein Verlauf, keine Fotos, keine Effekte.
   - Uhrzeit-Format (24/12 Stunden).
   - Bewegter Hintergrund (An/Aus, Standard: Aus): sechs langsame Punkte
     (6×6 Pixel in der Akzentfarbe) wandern über die Arbeitsfläche und
     prallen an den Rändern ab. Bei „An“ läuft ein Zeittakt von 200 ms; bei
     „Aus“ und während der Sperre gibt es keinen Takt (CPU schläft).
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
8. Tastatur: Super öffnet/schließt das Startmenü. Pfeiltasten wählen Kacheln
   (zwei Spalten: Installieren, Laufwerke / System, Einstellungen / Netzwerk,
   Dateien / App-Store, Hilfe), Enter öffnet; Super+L sperrt. In der Trefferliste bewegen
   Pfeile die Auswahl. Tab/Shift+Tab wandert mit sichtbarem Fokusrahmen durch
   Knöpfe; Enter/Leertaste löst aus. Super+Pfeil dockt an/minimiert, Super+L
   sperrt, Alt+Tab wechselt Fenster (siehe 4.), Alt+F4 schließt das aktive
   Fenster.
9. Sperrbildschirm (Super+L, „Sperren“, Kontextmenü): große Uhr/Datum,
   maskiertes Passwortfeld, „Anmelden“. Enter bestätigt; Esc und Klick auf den
   Hintergrund heben die Sperre nicht auf. Falsches Passwort: klare Meldung
   („Falsches Passwort. Noch 2 Versuche.“). Nach 3 Fehlversuchen ist die
   Anmeldung 15 s gesperrt („Gesperrt für 15 s.“, Countdown); während der
   Sperre wird auch das richtige Passwort abgelehnt. Im Live-System lautet
   das Passwort `valeos`, im installierten System das des Installers.
10. Installation: „LÖSCHEN“ wählen, `LOESCHEN` tippen (Bildschirmtastatur
    oder physische Tastatur). Danach ins Passwortfeld klicken (die
    Bildschirmtastatur schreibt in das angeklickte Feld) und ein
    Anmeldepasswort mit mindestens 4 Zeichen ohne Leerzeichen eingeben
    (physisch oder per Bildschirmtastatur). Ohne Passwort bleibt
    „LÖSCHEN & INSTALLIEREN“ deaktiviert. Bestätigen: Der Fortschrittsbalken
    läuft, „Läuft seit N s“ zählt mit; das Fenster bleibt bedienbar. Danach
    Erfolgsseite mit bernsteinfarbenem „Neu starten“.
11. Neu starten und ISO entfernen: das installierte System bootet von der
    Platte und zeigt zuerst denselben Anmeldebildschirm („Anmeldung“) mit
    dem im Installer gewählten Passwort. Falsches Passwort zeigt die Meldung,
    das richtige öffnet Desktop und Startmenü; Tastatur und Maus arbeiten
    sofort (Tippen in die Suche, Klick auf Start).
12. Dateien-App: Kachel „Dateien“ im Startmenü oder das fünfte
    Desktop-Symbol öffnet das Fenster „Dateien“. Links die Seitenleiste
    (Startordner, Dokumente, Bilder, Downloads, Papierkorb, Laufwerke),
    rechts die Liste mit Symbol, Name, Größe und Änderungsdatum;
    Spaltenkopf anklicken sortiert, noch einmal kehrt um. Doppelklick
    öffnet Ordner und Dateien; Zurück/Vor/Start per Knopf oder
    Alt+Pfeil links/rechts bzw. Alt+Pos1; der Pfad lässt sich in der
    Adressleiste eintippen (Enter), die Krümel oben zeigen den Weg.
    Das Suchfeld filtert den aktuellen Ordner ohne Rücksicht auf Groß-/
    Kleinschreibung; „Unterordner“ nimmt Unterordner mit auf. Textdateien
    öffnen scrollbar im Viewer (große Dateien nur als Anfang mit Hinweis),
    PPM, BMP und PNG als Bild, unbekannte Typen mit klarer Meldung.
    Unten: Neuer Ordner, Umbenennen, Kopieren, Ausschneiden, Einfügen,
    Löschen (mit Nachfrage in den Papierkorb); im Papierkorb: Leeren (mit
    Nachfrage), Öffnen, Umbenennen, endgültig Löschen. Strg-Klick schaltet
    einzelne Einträge zur Auswahl, Umschalt-Klick wählt einen Bereich,
    Rechtsklick öffnet das Kontextmenü. In Systemordnern wie `/etc` oder
    `/bin` ist nur Lesen erlaubt (Meldung „Geschützter Ordner“).

Hinweis: Windows-Partitionen werden erkannt und geschützt; eine echte
Windows-Installation startet der Test nicht.

## In einer VM starten (UEFI)

- OVMF/UEFI ohne Secure Boot, ISO als CD/DVD.
- Grafikkarte: `-device bochs-display` (für UEFI) bzw. `-device VGA`
  (für BIOS). Beide nutzen den linearen Framebuffer und den `bochs-drm`-Treiber
  im Linux-Gast (1280x800, 32bpp); OVMF nutzt dafür QemuVideoDxe/GOP.
- GRUB-Eintrag "ValeOS 0.1.0-beta.12 starten" wählen.
- Stand 0.1.0-beta.7: Der UEFI-E2E-Lauf ist blockierend und prüft denselben Ablauf
  wie BIOS inklusive Screenshots, Anmeldung, Installation und Start des
  installierten Systems.
- Ursache des früheren Fehlers „CLICK NOT REGISTERED: install tile“: Der Klick
  kam an der richtigen Position an, aber die Anzeige blieb auf dem GRUB-Bild
  stehen. Unter UEFI übernimmt `fbcon` die Konsole erst beim ersten Text auf
  tty0 (`fbcon: Deferring console take-over`). Mit `quiet` und
  `console=ttyS0` kam kein solcher Text, also band `fbcon` nie an
  `bochs-drmdrmfb`; ohne `fb_set_par` blieb der Framebuffer ohne Modeset
  (BO nicht im Scanout), und OVMF/QEMU zeigten weiter den alten VRAM-Inhalt.
  Unter BIOS band `fbcon` sofort (Textkonsole), deshalb lief nur der
  BIOS-Lauf. QEMUs `screendump` war nicht schuld, ebenso wenig die
  VGA-Variante oder `simpledrm` allein.
- Fix: `fbcon=nodefer` in allen Kernel-Zeilen (Live-ISO, installiertes System,
  BIOS und UEFI); dazu `initcall_blacklist=simpledrm_platform_driver_init`,
  damit der Firmware-Schatten-Framebuffer gar nicht erst entsteht. BIOS und
  UEFI nehmen denselben DRM-Pfad (`bochs-drm`). Die frühere UEFI-Sonderregel
  mit `nomodeset`/`efifb` ist entfernt.
- Zusätzlich repariert: Die UEFI-Installation legte die ESP als GPT-Partition
  „ValeOS EFI“ an; `parted -s` trennt Argumente an Leerzeichen und brach mit
  „invalid token: EFI“ ab. Die Partition heißt jetzt `ValeOS-EFI`. Das fiel
  erst auf, nachdem die Anzeige ging und der Klick auf „Löschen & Installieren“
  wirklich ankam.
- Die Protokollausgabe des Installers steht bei Fehlern zusätzlich auf
  `ttyS0` (`valeos-install: FEHLER: ...` plus die letzten Log-Zeilen).
- Wenn die Anzeige unter UEFI schwarz bleibt: Eintrag
  "Sichere Grafik (nomodeset)" versuchen; der Fallback in `root-init` lädt
  dann `bochs-drm`, und `fbcon=nodefer` bindet ihn ebenfalls.

## Automatische Tests (GitHub Actions)

- Host-Unit-Tests der Oberflächenlogik (`tests/test_ui_logic.c`): Filter,
  Fenstergeometrie/Clamping, Snap-Rechtecke, Größen-Clamping, Raster-
  Navigation, Uhrzeit (24h/12h), Datum, Einstellungen lesen/schreiben
  (inklusive `pattern=` und `accent=`), Akzentfarben (Palette, Lesbarkeit,
  Aufhellung, Rückfall auf Bernstein), Textvergleich inkl. Umlauten;
  Passwortlogik (Länge 4–64, keine Leerzeichen/Nicht-ASCII, Maskierung,
  gesalzener iterierter SHA-256 mit festem Prüfvektor, Record-Parser,
  falsches Passwort, fremder Salt, kaputter Record), Sperrlogik (3
  Fehlversuche, 15 s Sperre, Verhalten während der Sperre, Neustart nach
  Ablauf) und Punktebewegung des Hintergrunds (Startlage, Grenzen in 3000
  Schritten, höchstens ein Pixel Schritt, Reflexion an der Kante statt
  Sprung, Fläche kleiner als ein Punkt, leere Listen); Fensterverwaltung
  (`UiWinMan`: Öffnen/Schließen/Fokus, Z-Reihenfolge, MRU, Taskleisten-Klick
  minimieren/wiederherstellen, genau ein aktives Fenster, Minimieren aller
  Fenster), Andocken (links/rechts/maximiert und zurück), Verschieben und
  Größenänderung von jeder Kante mit Mindest-/Höchstgrenzen, Andockzonen,
  Alt+Tab (Reihenfolge, Halten, kurzes Tippen, Shift+Tab, Esc, minimierte
  Fenster, leere Verwaltung) und Suchtreffer über Apps und
  Einstellungsseiten (Titel, Stichwörter, Umlaute); gebaut mit `-Werror`.
- Host-Benchmark (`tests/bench_host.sh`): echte UI-Schleife gegen einen
  Fake-Framebuffer; misst Aufweckvorgänge, Flushes, Pixel und RSS. Drei
  Phasen: Leerlauf mit einem Fenster, Leerlauf mit drei offenen Fenstern
  (System, Einstellungen, Hilfe) und eine Sekunde Ziehen mit drei offenen
  Fenstern. Läuft in der CI nach dem Userland-Build zweimal: Animation aus
  (Standard) und Animation an (`-DVALEOS_BENCH_ANIM`, 200-ms-Takt).
- QEMU BIOS- und UEFI-Smoke: Live-ISO bootet bis zur Shell und liefert einen
  Screenshot.
- QEMU BIOS-E2E (blockierend): Anmeldebildschirm nach dem Boot (Screenshot),
  falsches Passwort (Meldung, kein Entsperren), richtiges Passwort
  (Startmenü), Lockout-Prüfung am Sperrbildschirm (Esc, Klick, 3 Fehlversuche,
  15 s Sperre, Entsperren danach), Startmenü, Tastatursuche, Einstellungen
  (12h-Uhr, Hintergrund-Ton Warm und zurück, Muster Blöcke und zurück auf
  Raster, bewegter Hintergrund An → Punkte bewegen sich → Aus → Desktop
  still, Akzent Grün und zurück auf Bernstein, eigene Farbe per R-Schritt,
  alles zurück, Schließen), Desktop-Symbol, Größe ziehen, Super+Rechts
  andocken, Rechtsklick-Kontextmenü + Esc, Super-Startmenü, Pfeilauswahl,
  Sperren/Entsperren (Super+L), danach der Ablauf für Fenster und Taskleiste (Doppelklick
  maximiert/wiederherstellt, Minimieren-Knopf, Taskleisten-Klick holt
  zurück/minimiert, Fenstermenü Wiederherstellen/Minimieren/Schließen, drei
  Fenster System/Netzwerk/Hilfe, Alt+Tab-Übersicht, Loslassen wechselt,
  kurzes Alt+Tab, Esc bricht ab, Kantenziehen rechts/links/Mindestbreite/
  unten, Andocken links/rechts/oben, Maximiert-Knopf stellt wieder her,
  Ziehen nach unten klemmt über der Taskleiste, Schließen aller Fenster),
  Suche „Netzwerk“ mit Enter, Suche „hintergrund“ mit Pfeilauswahl, danach
  der bisherige Ablauf mit Install-Kachel, Fenster
  ziehen, minimieren, wiederherstellen, schließen, Start-Knopf, Löschen mit
  Bestätigung, Installation (Passwortfeld, „nacht“), Erfolgsseite, Neustart
  ins installierte System ohne ISO, dort Anmeldebildschirm mit falschem und
  richtigem (= Installer-)Passwort, danach Tippen in die Suche und Klick
  auf Start als Prüfung für Tastatur und Maus direkt nach der Anmeldung.
- QEMU UEFI-E2E (blockierend): derselbe Ablauf mit OVMF, GPT, ESP und
  `bochs-display`. Jeder Schritt prüft die Screenshots; der Klick auf die
  Install-Kachel muss ankommen. UEFI legt eine neue ESP an und installiert
  GRUB nach `/EFI/ValeOS` (mit NVRAM-Eintrag und `BOOTX64.EFI`-Fallback),
  danach startet das installierte System ohne ISO.
- Ein privates Release mit ISO, `.sha256` und dieser Anleitung entsteht bei
  Tag `v*` (z. B. `v0.1.0-beta.1`) und wird zusätzlich von Hand aus dem
  Workflow heraus veröffentlicht.
- Unit-Tests der Oberflächenlogik bauen: `gcc -O2 -Wall -Wextra -Werror
  -Isrc tests/test_ui_logic.c src/ui_logic.c src/ui_logic_files.c -o
  out/test_ui_logic` (die Dateien-Logik liegt in `src/ui_logic_files.c`;
  `tests/test_ui_logic_052.inc` wird von `tests/test_ui_logic.c` eingebunden);
  dort stehen auch die Bild-Dekoder-Tests (PPM, BMP, PNG mit festen
  Byte-Folgen, Filtern, Huffman-Bloecken und Fehlerfaellen).

### Enthalten: Dateien-App

Der E2E-Lauf prüft auf dem Live-System:

- Startmenü-Suche „dateien“ → Enter öffnet das Fenster „Dateien“ mit dem
  Startordner; die Beispieldateien aus dem ISO-Build (Dokumente, Bilder,
  Downloads) sind sichtbar.
- Auswahl per Klick, Umschalt-Klick (Bereich) und Strg-Klick (einzeln),
  Rechtsklick-Kontextmenü öffnet und Esc schließt es.
- Doppelklick auf „Dokumente“ öffnet den Ordner (Serial:
  `valeos: files open dir="Dokumente"`), Doppelklick auf „Willkommen.txt“
  zeigt den Text im Viewer (`files open name="Willkommen.txt" view=1`),
  „Daten.bin“ zeigt die Meldung für unbekannte Typen (view=3).
- Neuer Ordner „Testordner“ (Name tippen, Anlegen), Umbenennen in
  „Berichte“, Kopieren von „Notizen.txt“ und Einfügen in „Projekte“.
- Alt+Pfeil links/rechts wechselt zurück und vor, „Zurück“-Knopf, Pfad
  `/tmp` in der Adressleiste, „Start“-Knopf.
- Löschen mit Bestätigung (in den Papierkorb), Papierkorb öffnen, Leeren
  mit Bestätigung.
- Suche „rezept“ (Groß/Klein egal) und mit „Unterordner“ (findet
  `Projekte/Rezept.txt`).
- Bilder: „Muster.bmp“, „Muster.png“ und „Verlauf.ppm“ im Bild-Viewer
  (`view=2`, PNG seit 0.1.0-beta.2), Zurück und Fenster schließen.
- Zwei Dateien-Fenster und Drag and Drop: „Dateien“ erneut öffnen (zweites
  Fenster `Dateien 2` unten rechts, zeigt den Startordner), `Muster.bmp` aus
  Fenster 1 in den freien Bereich von Fenster 2 ziehen (verschoben nach
  Dateien/Startordner), `Muster.png` auf den Ordner `Bilder` in Fenster 2
  ziehen (gleicher Ordner, nichts passiert), mit gehaltener Strg auf
  `Downloads` ziehen (kopiert); Serial jeweils
  `valeos: files dnd from="Bilder" to="..." n=1 copy=0|1 moved=1 failed=0`,
  Screenshots `d00-two-windows.png` bis `d04-one-window.png`; danach beide
  Fenster schließen.
- Rückgängig, Auswahl (ab 0.1.0-beta.6): Strg+Z nimmt die Kopie zurück
  (`valeos: files undo kind=copy n=1 ok=1 failed=0`), ein zweites Strg+Z
  das Verschieben (`valeos: files undo kind=move n=1 ok=1 failed=0`);
  Klick wählt eine Zeile (`valeos: files sel count=1 anchor=0`),
  Umschalt+Klick den Bereich (`count=2 anchor=0`), Strg+Klick schaltet eine
  Zeile um (`count=1 anchor=1`); Kopieren+Einfügen in denselben Ordner
  scheitert, lädt aber neu und die Auswahl bleibt
  (`valeos: files sel restored count=1`). Screenshots `u01`–`u06`.
- Rückgängig Papierkorb, Strg+Umschalt (ab 0.1.0-beta.5): Nach dem Löschen
  von `Berichte` in den Papierkorb holt Strg+Z den Ordner zurück
  (`valeos: files undo kind=trash n=1 ok=1 failed=0`, Screenshot
  `u08-undo-trash.png`), danach wird er erneut gelöscht und der Papierkorb
  wie oben mit Rückfrage geleert. In Fenster 2 (Startordner): Klick auf
  `Downloads` (`valeos: files sel count=1 anchor=2`), Strg+Klick auf
  `Bilder`, Strg+Umschalt+Klick auf `Dokumente` ergänzt den Bereich
  (`valeos: files sel count=3 anchor=0`, Screenshot
  `u07-ctrl-shift-add.png`).
- Tastatur in der Liste (ab 0.1.0-beta.6): In Fenster 1 (`Bilder`: `Muster.bmp`,
  `Muster.png`, `Verlauf.ppm`) wählt Pos1 die erste Zeile
  (`valeos: files kb row=0 sel count=1 anchor=0`), Pfeil runter die zweite
  (`row=1 sel count=1 anchor=1`), Umschalt+Pfeil runter den Bereich
  (`row=2 sel count=2 anchor=1`), Ende die letzte (`row=2 ... anchor=2`),
  Pfeil hoch die mittlere; Strg+A wählt alle drei
  (`valeos: files sel all count=3`, Screenshot `u09-kb-select-all.png`).
  Enter öffnet `Muster.png` im Bildbetrachter (Screenshot
  `u10-enter-open.png`). Nach Zurück und Pos1 verschiebt Entf `Muster.bmp`
  in den Papierkorb (Dialog `u11-entf-confirm.png`, bestätigt mit
  `u12-entf-done.png`, Meldung mit Hinweis "Strg+Z macht das rückgängig.");
  Strg+Z holt die Datei zurück (Screenshot `u13-entf-undo.png`, Zähler von
  `valeos: files undo kind=trash` steigt).
- Papierkorb und Kontextmenue per Tastatur (0.1.0-beta.7): `Dateien` neu
  oeffnen, in `Dokumente` `Berichte` in den Papierkorb loeschen, auf
  `Papierkorb` klicken: die Liste zeigt Name, urspruenglichen Ort und
  Zeitpunkt des Loeschens (Serial `valeos: files trash row=0 name="Berichte"
  orig="/home/valeos/Dokumente/Berichte" when="..."`, Screenshot
  `v01-trash-list.png`). Pos1 waehlt die erste Zeile
  (`valeos: files kb row=0 sel count=1 anchor=0`), Umschalt+F10 oeffnet das
  Kontextmenue (`valeos: files ctx key row=0 items=4`, Screenshot
  `v02-ctx-key.png`), zweimal Pfeil runter und Enter die Rueckfrage "Endgueltig
  loeschen?" (`v03-perm-confirm.png`); Esc bricht ab (`v04-perm-cancel.png`),
  erneut Umschalt+F10, zweimal runter, Enter und "Ja, loeschen" (`v05`/`v06`,
  `valeos: files trash delete n=1 ok=1`). Danach in `Startordner`
  `Downloads` in den Papierkorb loeschen, `Papierkorb` oeffnen
  (`v07-trash-entry.png`), "Papierkorb leeren" (`v08-empty-confirm.png`,
  klare Rueckfrage) und bestaetigen (`v09-trash-empty.png`,
  `valeos: files trash empty n=1 ok=1`), Fenster schliessen
  (`v10-closed.png`).
- Papierkorb wiederherstellen, Bild- und Textbetrachter, Suche und
  Kontextmenues per Tastatur (0.1.0-beta.8): `Dateien` neu oeffnen und auf
  `Startordner` gehen; dort liegen `Bilder`, `Dokumente` und die lange
  Beispieldatei `Langtext.txt` (ca. 14 KiB, Zeile 2). `Langtext.txt`
  auswaehlen und loeschen (`x01-home-langtext.png`), `Papierkorb` oeffnen:
  die Statuszeile zeigt die Groesse (Serial `valeos: files trash size n=1
  bytes=...`, Screenshot `x02-trash-size.png`). Pos1 waehlt die Zeile,
  Umschalt+F10 oeffnet das Menue mit vier Punkten (`valeos: files ctx key
  row=0 items=4`, `x03-trash-ctx.png`), Pfeil runter und Enter waehlt
  "Wiederherstellen" (`valeos: files trash restore n=1 ok=1`, der Eintrag
  verschwindet aus dem Papierkorb, `x04-restored.png`) und ist im
  `Startordner` wieder da (`x05-home-restored.png`). Doppelklick auf
  `Langtext.txt`: der Textbetrachter zeigt den Anfang mit Hinweis
  (`valeos: files text name="Langtext.txt" bytes=... trunc=1`,
  `x06-text-long.png`); zweimal Bild ab scrollt (`valeos: files view
  scroll y=...` mit y groesser 0, `x07-text-scrolled.png`), Esc fuehrt zur
  Liste zurueck (`x08-text-esc.png`). In `Bilder` `Muster.bmp` oeffnen
  (`valeos: files open name="Muster.bmp" view=2 zoom=100 rot=0`,
  `x09-image.png`), zweimal "Vergroessern" (`valeos: files image zoom=200
  rot=0 w=48 h=28`, `x10-image-zoom.png`), "Drehen" (`zoom=200 rot=90 w=28
  h=48`, `x11-image-rot.png`), "Naechstes Bild" (`Muster.png`,
  `x12-image-next.png`), Pfeil rechts (`Verlauf.ppm`,
  `x13-image-next-key.png`), "Zurueck" (`x14-bilder-list.png`). Schmaler
  Test: Dateien-Fenster am rechten Rand auf Mindestbreite ziehen und an den
  rechten Bildschirmrand schieben (`x15`/`x16`), Pos1 und Umschalt+F10: das
  Menue bleibt vollstaendig sichtbar (Serial `valeos: ctx popup n=7 ...
  right<=1272 bottom<=744`, `x17-narrow-ctx.png`), Fenster schliessen
  (`x18-desktop.png`). Einstellungen per Doppelklick auf das Desktop-Symbol:
  Umschalt+F10 oeffnet das Menue (`valeos: win ctx key win=3 items=3`,
  `x20-settings-ctx.png`), Pfeil runter und Enter "Vorschau verwerfen"
  (`valeos: settings revert`); schmal am rechten Rand (`x21`) bleibt das
  Menue im Bild (n=3), Pos1 und Enter "Uebernehmen" speichert
  (`valeos: settings saved to`, `x22-settings-applied.png`), Ende und Enter
  "Schliessen" schliesst das Fenster (`x23-settings-closed.png`). Netzwerk
  ueber die Startmenue-Suche `netzwerk` oeffnen (`x24-network.png`),
  Umschalt+F10 (`valeos: win ctx key win=5 items=2`, `x25-network-ctx.png`),
  Enter "Aktualisieren", Ende und Enter "Schliessen"
  (`x26-network-closed.png`). Startmenue-Suche: `xyz` ohne Treffer
  (`x27-search-none.png`), Feld leeren zeigt die Kacheln
  (`x28-search-empty.png`), `e` viele Treffer (`x29-search-many.png`),
  Umschalt+F10 (`valeos: start ctx key items=2`, `x30-search-ctx.png`),
  Ende und Enter "Suche leeren" (`x31-search-cleared.png`), Esc schliesst
  das Startmenue (`x32-desktop.png`). Dateien-Suche: Feld anklicken, `e`
  (`valeos: files search q="e" hits=9`, `x33-files-search.png`),
  Umschalt+F10 im Suchfeld (`valeos: files ctx key row=0 items=7`,
  `x34-files-search-ctx.png`), Esc, Feld leeren (`q="" hits=4`,
  `x35-files-search-empty.png`), `xyz` (`q="xyz" hits=0`,
  `x36-files-search-none.png`), leeren und Fenster schliessen
  (`x37-desktop.png`).
- Bug-Sweep und Oberflaeche (0.1.0-beta.9): Einstellungen oeffnen, Taskleiste
  auf `Oben` stellen und anwenden, Umschalt+F10: das Kontextmenue haelt seinen
  Anker (Serial `valeos: ctx popup n=3 ... y=120`, `y02-settings-ctx-topbar.png`).
  Taskleiste wieder auf `Unten`, Fenster schliessen (`y03-desktop.png`).
  Einstellungen erneut oeffnen, Reiter `Konto`, in das Feld Benutzername
  klicken (`y04-settings-account-field.png`), Umschalt+F10: das Menue oeffnet
  trotz Feld (`valeos: win ctx key win=3`, `y05-settings-account-ctx.png`),
  Esc zweimal, Fenster schliessen. Startmenue ohne Eingabe: Umschalt+F10
  (`y07-start-ctx-empty.png`), Enter auf `Oeffnen` startet nichts, das
  Startmenue bleibt offen (`y06`/`y08-start-stays.png`). In `Dateien`
  (Startordner) `rezept` suchen, `Unterordner: An`
  (`valeos: files search q="rezept" hits=1`, `y10-search-rezept.png`),
  Treffer waehlen, `Umbenennen` (`y11-rename-dialog.png`; das Feld schlaegt
  nur `Rezept.txt` vor), `Neu.txt` tippen (`y12-rename-typed.png`), Enter
  (`y13-renamed.png`, Meldung `Umbenannt`), Suche leeren: der Startordner hat
  weiterhin 4 Eintraege (`valeos: files search q="" hits=4`,
  `y14-search-cleared.png`), die Datei blieb also in `Projekte`. Fenster
  schliessen (`y15-desktop.png`). Dazu kommen die Unit-Tests in
  `tests/test_ui_logic_058.inc` (Umbenennungsziel, Menueplatzierung) und die
  sichtbaren Aenderungen (aktive Titelleiste, Zebra-Zeilen, Trefferzaehler).
- Neue Ecken und Oberflaeche (0.1.0-beta.10): In `Dateien` (frisches
  Standardfenster, Startordner) ein zweites Fenster ueber `Start` ->
  `Dateien` oeffnen (`Dateien 2` bei 480,200 im Vordergrund, Log
  `valeos: win focus id=7`, `z02-two-windows.png`), es per Titelleiste nach
  (0,100) ziehen (`z03-second-moved.png`), ueber die Taskleiste `Dateien`
  nach vorn holen (`valeos: win focus id=6`, `z04-first-front.png`) und
  `Dateien 2` wieder nach vorn (`id=7`, `z05-second-front.png`), das zweite
  Fenster nach (544,40) ziehen (`z06-second-right.png`) und das erste nach
  (128,108) (`z07-first-moved.png`); `Dateien 2` schliessen
  (`z08-second-closed.png`). Dann das Fenster an den rechten Rand ziehen
  (`valeos: win snap id=6 edge=2 x=640 y=30 w=640 h=722`, `z09-snap-right.png`),
  an den linken Rand (`edge=1 x=0 ... w=640`, `z10-snap-left.png`), an den
  oberen Rand (`edge=3 x=0 y=30 w=1280 h=722`, `z11-snap-max.png`) und wieder
  wegziehen (`z12-unsnapped.png`), schliessen (`z13-desktop-clean.png`). In
  einem frischen Fenster: `Brief.txt` loeschen, Dialog mit Esc schliessen
  (`valeos: files dialog cancel mode=3`, `z15`/`z16`), erneut oeffnen und mit
  Enter bestaetigen (`z17-deleted.png`); im Papierkorb `Brief.txt` mit
  Ursprungsort (`z18-trash.png`) und `Wiederherstellen` (`n=1 ok=1`,
  `z19-restored.png`). Papierkorb mit Unterordnern: `Kiste` -> `Innen`
  anlegen, `Innen` und dann `Kiste` loeschen (`z24-trash-two.png`: `Innen`
  mit `orig="/home/valeos/Kiste/Innen"`), `Innen` wiederherstellen legt
  `Kiste` neu an (`z25`-`z27`), `Kiste` erneut loeschen, `Papierkorb leeren`
  mit Esc abbrechen (`mode=4`) und mit Enter leeren (`n=2 ok=2`,
  `z31-trash-empty.png`). `Kopieren` (`z33-copied.png`), Esc bricht ab
  (`valeos: files clip clear cut=0`, `z34-copy-cancelled.png`), `Einfuegen`
  meldet die leere Zwischenablage (`z35-paste-empty.png`). Langer Ordner
  `Übung (Größe) mit einem sehr langen Namen für die Ablage` anlegen
  (`z37-long-folder.png`), Suche `ung (` (`hits=1`, `z38-search-special.png`),
  Suche leeren (`q="" hits=5`), Ordner oeffnen (`z40-long-open.png`), in den
  Papierkorb (`z41-trash-long.png`) und leeren. Sehr viele Eintraege: der
  erste Systemordner mit mindestens 300 Eintraegen (auf der Live-ISO
  `/usr/bin` mit 320; `valeos: files list n=320 trunc=0`,
  `z43-many-files.png`), `Ende` springt ans Listenende mit Zebra-Zeilen
  (`z44-many-files-end.png`), `Start` (`z45-home-again.png`), Fenster
  schliessen (`z46-desktop.png`). Dazu die Unit-Tests in
  `tests/test_ui_logic_059.inc` und die sichtbaren Aenderungen (Sortierbalken,
  Einrast-Rahmen, Bernstein-Status der Zwischenablage).
- Fensterverwaltung, Einstellungen und zuletzt benutzte Apps
  (0.1.0-beta.11): Einstellungen ueber die Start-Suche `einst` + Enter
  oeffnen (`z47-search-settings.png`, `z48-settings-open.png`, Log
  `valeos: recent app=3 top=3`), auf der Seite Darstellung `Hell` waehlen
  (`valeos: theme light=1 mode=1`, `z49-settings-light.png`), Taskbar `Gross`
  (`valeos: taskbar h=60`, `z50-settings-taskbar-large.png`), `Automatisch`
  (`valeos: theme light=... mode=2`), `Uebernehmen` (`valeos: settings saved to
  ... theme=... taskbar_size=... notify=...`, `z51-settings-applied.png`),
  Fenster schliessen (`z52-desktop-large-taskbar.png`). Auf der Seite Ton
  `Benachrichtigungen erlaubt: Aus`, uebernehmen (Log `notify=0`,
  `z53-notify-off.png`); `System` oeffnen und ueber die Taskbar minimieren:
  keine Meldung, Log `valeos: notify blocked app="Fenster"`
  (`z54-notify-blocked.png`). Zuruecksetzen auf Standard
  (`z55-reset-armed.png`, `z56-reset-done.png`, Logs `theme light=0 mode=0`,
  `taskbar h=48`). Dann `System` oeffnen und die Titelleiste an den linken
  Rand ziehen (`valeos: win snap id=1 edge=1 x=0 y=30 w=640 h=722`,
  `z57-snap-left.png`), in die Ecke oben rechts (`edge=5 x=640 y=30 w=640
  h=361`, `z58-snap-quarter-tr.png`) und in die Ecke unten links (`edge=6
  x=0 y=391 w=640 h=361`, `z59-snap-quarter-bl.png`). Danach `Dateien`
  oeffnen (`valeos: recent app=5 top=5`), Alt halten, Tab druecken: der
  Umschalter mit Miniatur-Vorschau erscheint (`z60-alttab.png`), Alt
  loslassen wechselt zurueck zu `System` (`valeos: win focus id=1`,
  `z61-alttab-switched.png`), beide Fenster schliessen (`z62-desktop.png`).
  Dazu die Unit-Tests in `tests/test_ui_logic_060.inc` und der
  Host-Benchmark mit angedockten Fenstern und offener Alt+Tab-Vorschau
  (`docs/PERFORMANCE.md`). Die Einstellungen liegen in
  `/etc/valeos/settings.conf`; der Neustart-Test des installierten Systems
  (`tests/qemu-051-installed.sh`) aendert Werte vor dem Stromaus-/-ein und
  prueft sie danach in der Oberflaeche.
- Obere Leiste, Schnellzugriff und Kalender (0.1.0-beta.12): Klick auf den
  Netzwerkbereich der Leiste oeffnet den Schnellzugriff
  (`valeos: quick open net=...`, `z63-quick-dark.png`), Lautstaerke zweimal
  `+` (`valeos: volume 80 muted=0`, gespeichert `volume=80 muted=0`,
  `z64-quick-volume.png`), Stumm ueber das Lautsprecher-Symbol in der Leiste
  (`valeos: muted=1 volume=80`, `z65-muted.png`), Theme `Hell` im Panel
  (`valeos: theme light=1 mode=1`, `z66-quick-light.png`),
  Benachrichtigungen `Aus` und wieder `An` (`valeos: notify allowed=0/1`,
  `z67-quick-notify-off.png`), Netzwerk `Aus` und wieder `An`
  (`valeos: net on=0/1`, gespeichert `net=0`, `z68-net-off.png`), Esc
  schliesst (`z69-quick-closed.png`). Klick auf den Regler in der Leiste
  setzt die Lautstaerke und hebt Stumm auf (`valeos: volume ... muted=0`,
  `z70-topbar-volume.png`). Klick auf die Taskleisten-Uhr und auf Uhr/Datum
  in der Leiste oeffnet den Kalender (`valeos: calendar open year=...
  month=... today=... first=... days=... rows=...`, `z71-calendar.png`,
  `z73-calendar-top.png`), Esc schliesst (`z72-calendar-closed.png`).
  Desktop im hellen Theme (`z74-desktop-light.png`) und wieder dunkel
  (`z75-desktop-dark.png`). Auf dem installierten System setzt der
  Neustart-Test Lautstaerke 70 und Stumm im Schnellzugriff, prueft
  `volume=70 muted=1` in der gespeicherten Datei und nach dem Stromaus-/-ein
  im Schnellzugriff (`23e-persist-quick.png`). Dazu die Unit-Tests in
  `tests/test_ui_logic_061.inc` und der Host-Benchmark mit offenem
  Schnellzugriff und offenem Kalender (`docs/PERFORMANCE.md`). Die Glocke
  neben der Taskleisten-Uhr oeffnet das Benachrichtigungszentrum.
- Benachrichtigungen: Erfolgsmeldungen erscheinen als Toast/Zentrum
  (Serial: `valeos: notify app="Dateien" kind=1`).
- Jeder Schritt erzeugt einen echten Screenshot in `out/e2e-bios/` bzw.
  `out/e2e-uefi/` (im CI-Log als Base64, in `out/evidence/` gesammelt).


### Enthalten: Benachrichtigungen und Einstellungen

Der E2E-Lauf prüft zusätzlich auf dem Live-System und auf dem installierten
System (nach echtem Neustart):

- Einstellungsseiten: Vorschau (Uhr/Datum, Hintergrund, Taskleiste oben,
  Akzent), „Zurück“ verwirft die Vorschau ohne Speichern, „Übernehmen“
  schreibt `/etc/valeos/settings.conf` (im Serial-Log `valeos: settings
  saved to ...`), „Standard“ setzt zweistufig zurück.
- Benachrichtigungen: Uhr in der Taskleiste öffnet das Zentrum, Eintrag
  als gelesen markieren, Eintrag mit × löschen, „Nicht stören“ an/aus
  (Serial: `valeos: dnd=1/0`), echte Meldung unter „Nicht stören“ nur
  gesammelt (`toast=0 dnd=1`), „Alle löschen“, Toast unten rechts, Klick
  auf den Toast öffnet das Zentrum, Signalton-Protokoll (`sound beep`).
- Installiertes System: alle Einstellungsseiten ändern (Warm, Blöcke,
  Animation, Blau, Taskleiste oben, 12 h + Sekunden, Lautstärke 100,
  5 Minuten, English), Benutzername `benutzer`, Passwort `nacht` → `fenster51`;
  danach Strom aus/ein (Neustart). Danach: altes Passwort wird abgelehnt,
  neues Passwort funktioniert, Uhr zeigt Sekunden, Start-Knopf ist oben,
  jede Einstellungsseite zeigt die gespeicherten Werte, „Zurück“ stellt die
  gespeicherte Uhr wieder her, 1 Minute Leerlauf sperrt den Bildschirm
  (Sperrbildschirm auf English mit 12 h, Sekunden und Benutzer `benutzer`),
  Entsperren mit neuem Passwort, zuletzt „Standard“ setzt alles zurück.
- Jeder Schritt erzeugt einen echten Screenshot in `out/e2e-bios/` bzw.
  `out/e2e-uefi/` (im CI-Log als Base64, in `out/evidence/` gesammelt).

### Host-Harness mit echten Mausereignissen (0.1.0-beta.14)

`tests/test_mouse_host.sh` baut `tests/host_ui_mouse.c` (setzt `build/lvgl`,
`build/liblvgl.a` und `build/fonts` voraus, wie `tests/bench_host.sh`) und
schickt echte Zeigerereignisse durch den LVGL-Eingabe-Callback: Bewegung,
Klick, Doppelklick und Ziehen. Lauf 1 oeffnet Notizen ueber die
Startmenue-Suche, klickt Titel, Text, `Neu`, `Speichern`, `Loeschen`,
Notizliste, `Abbrechen`/`Verwerfen`/`Loeschen` im Dialog, Taskleisten-Knopf,
Toast und Benachrichtigungszentrum, zieht die Fensterecke (Groesse) und die
Titelleiste (Position) fuer Notizen und System und prueft `win_notes` und
`win_system` in `/tmp/valeos-settings.conf` (Ausweichdatei, weil `/etc/valeos`
im Harness nicht beschreibbar ist). Dazu Fokuswechsel zwischen Fenstern,
bernsteinfarbener Rahmen im richtigen Feld und geloeschter Knopf-Fokus nach
einem Klick; Doppelklick auf die Titelleiste maximiert und stellt wieder her.
Lauf 2 startet neu und prueft die wiederhergestellten Fensterrechtecke.
Screenshots: `out/probe_m1_start.png` bis `out/probe_m24_restart.png`.

Erweiterung Runde 6 (0.1.0-beta.14): `tests/host_ui_mouse.c` hat die Laeufe 3
bis 5; `tests/test_mouse_host.sh` legt dafuer `/tmp/pf/files` mit `Ordner/`
und 30 Textdateien an und setzt `VALEOS_FILES_HOME=/tmp/pf/files` (der
Standardpfad `/home/valeos` ist im Harness nicht beschreibbar). Lauf 3
(Dateien) klickt Zeilen einzeln, mit Strg und Umschalt, doppelklickt Ordner
und Textdatei, prueft Textansicht, Zurueck/Vor/Start, Pfadleiste, Pfadkruemel,
Mausrad (Richtung), Neuer Ordner, Loeschen mit Klick daneben/Esc/`Ja,
loeschen`, Papierkorb mit `Abbrechen`/`Ja, leeren` und das Datei-Kontextmenue.
Lauf 4 (Einstellungen) klickt alle sieben Reiter, jede Zeile und jeden
Schalter, `Uebernehmen`/`Zurueck` und prueft die Werte in
`/tmp/valeos-settings.conf`. Lauf 5 klickt alle Start-Kacheln (mit Scrollen
per Mausrad), Suche und Treffer, schliesst das Startmenue per Klick auf freie
Flaeche, prueft Taskleisten-Knoepfe, Vorschau per Hover und Klick,
Rechtsklick-Menues der Taskleiste (frei und je App), des Desktops (mit
Klemmen), der Einstellungen und des Netzwerks; der Eintrag
`Bildschirm sperren` wird nicht geklickt, weil der Harness kein Passwort zum
Entsperren hat. Insgesamt 201 Pruefungen. Screenshots: `out/probe_f1_list.png`
bis `out/probe_f14_trash_empty.png`, `out/probe_s1_look.png` bis
`out/probe_s12_quick.png`, `out/probe_mm1_start_menu.png` bis
`out/probe_mm8_network_ctx.png`.

Erweiterung Runde 7 (Updates, 0.1.0-beta.14): Lauf 6 des Maus-Harness prueft
das Fenster `Updates` und die Datenschutzseite des Installers. Als Testfeed
dient `tests/update_feed_server.py` auf 127.0.0.1 (kein Internet): er liefert
eine GitHub-aehnliche Release-Liste mit Beta-, Stable-, Entwurfs- und alten
Eintraegen, ein langsames Beta-Asset (fuer Fortschritt und Abbruch), ein
Stable-Asset und einen Feed mit falscher Pruefsumme. Der Lauf setzt
`VALEOS_UPDATE_FEED`, `VALEOS_UPDATE_STATE` und `VALEOS_UPDATE_DIR` auf
Testpfade (ohne diese Variablen gilt GitHub bzw. `/var/lib/valeos`). Geprueft
werden: automatische Pruefung kurz nach dem Start, Kanal Stable/Beta,
Speichern der Wahl, Fehlerfall ohne Tagesmarke, Abschalten der Automatik ohne
Anfrage, `Check now` von Hand, Rueckfrage mit Version und Groesse, Fortschritt,
Abbruch, SHA-256-Pruefung, Bereitstellung mit Rueckfall, Neustartdialog ohne
echten Neustart im Testmodus, falsche Pruefsumme, Updates-Knopf in den
Einstellungen sowie alle vier Schalter der Datenschutzseite mit Pruefung in
`/tmp/valeos-settings.conf`. Die Unit-Tests pruefen Semver, Kanal-Logik,
Feed-Auswertung, Notizen-Kuerzung, Tagesintervall und SHA-256
(`tests/test_ui_logic_064.inc`). Sichtpruefungen: `out/probe_u1_notify.png`
bis `out/probe_u12_privacy_changed.png`. Insgesamt 254 Maus-Pruefungen.

Hinweis zum Wechsel auf eine neue Version: Diese Stufe laedt das Release-Asset,
prueft die Pruefsumme und legt es mit `stage.conf` und dem laufenden Stand als
Rueckfall unter `/var/lib/valeos/updates/<tag>/` ab; `Jetzt neu starten` ist
vorbereitet. Ein vollstaendiger A/B-Wechsel des laufenden Systems (Kernel,
Initramfs, Root-Dateisystem) braucht weiter einen ISO-Neubau und ist nicht
Teil dieser Runde.

## Was nicht geprüft ist

- LUKS: ValeOS hat keine LUKS-Verschlüsselung (`docs/ARCHITECTURE.md`:
  „kein RAID/LVM/LUKS“), daher gibt es keine LUKS-Abfrage, die mit der
  Anmeldung kollidieren könnte; das Zusammenspiel mit LUKS ist offen.
- Aufwachen aus Suspend: der Sperrbildschirm wird über Super+L und beim
  Start geprüft; einen Suspend/Power-Management-Pfad gibt es noch nicht.
- Das Live-Standardpasswort `valeos` ist dokumentiert, aber bewusst kein
  Schutz des Live-Systems.
- Start von echtem Windows (nur Erkennung und Eintrag).
- `virtio-vga`/`virtio-gpu` und Standard-`VGA` unter OVMF (der UEFI-Lauf nutzt
  `bochs-display`, der BIOS-Lauf Standard-`VGA`); mit sichtbarem QEMU-Fenster
  ist nur `bochs-display`/`VGA` headless getestet.
- Eigene Akzentfarben außerhalb des RGB-Schritts um 16 (z. B. sehr dunkle
  Ausgangswerte) nur über Unit-Tests, nicht im E2E-Lauf.
- Automatisches Theme nur über die Uhrzeitpruefung (Unit-Tests und
  Logzeile `valeos: theme light=... mode=2`); im E2E wird der Stundenwechsel
  nicht abgewartet.
- Andocken per Tastatur (Super+Pfeile) nur für links/rechts/maximiert; die
  Viertel entstehen per Maus an den Ecken.
- VirtualBox headless (im Build-Umfeld nicht verfügbar).
- Echte schwache 32-Bit-Hardware; Messungen laufen auf dem Host und in QEMU
  mit TCG (Werte in `docs/PERFORMANCE.md`).

Erweiterung Runde 8 (echter GitHub-Test und Boot-Wechsel, 0.1.0-beta.14):
- Echter Feed: `tests/fixtures/github_releases_2026-12-30.json` ist die
  einmalige Antwort von
  `https://api.github.com/repos/Valekuriel/valeos/releases` (User-Agent
  gesetzt, kein Token). Die Unit-Tests (`tests/test_ui_logic_065.inc`)
  pruefen die Einordnung von `v0.1.0-beta.13` (Pre-Release, neuestes
  veroeffentlichtes Release) und `v0.4.3` (hoechstes Stable) sowie den
  Pre-Release-Filter im Stable-Kanal. Lauf 8 des Maus-Harness fragt das echte
  GitHub-Repo ab und prueft das Fenster (nicht Teil von
  `test_mouse_host.sh`, nur von Hand, um das Rate Limit zu schonen).
- Boot-Wechsel im Testordner: Lauf 7 des Maus-Harness setzt
  `VALEOS_BOOT_DIR=/tmp/pf/boot/boot`, `VALEOS_BOOT_GRUB` und
  `VALEOS_BOOT_ROOT` und prueft: Aktivierung mit falscher Pruefsumme wird
  abgelehnt, ISO-Asset wird abgelehnt, gueltige Aktivierung kopiert den Slot
  und schreibt das GRUB-Fragment mit neuem und Rueckfall-Eintrag, doppelte
  Aktivierung derselben Version aendert nichts, erster Start setzt `tries=1`,
  fehlender Start-Marker fuehrt beim naechsten Start zum automatischen
  Rueckfall, `boot.ok` fuehrt beim naechsten Start zum Festschreiben,
  manueller Rueckfall im Fenster tauscht die Versionen, fehlender Slot faellt
  zurueck, `valeos.fallback=1` verwirft ein wartendes Update. Insgesamt 289
  Maus-Pruefungen; Unit-Tests zusaetzlich mit `src/ui_boot.c` gebaut.
- Was fuer den echten Boot-Test fehlt: ein QEMU-Lauf mit neu gebauter ISO
  (BIOS und UEFI), in dem ein Rootfs-Update als Slot aktiviert, gestartet,
  per fehlendem Marker zum Rueckfall gebracht und der GRUB-Eintrag gesehen
  wird. Dafuer muessen die Releases kuenftig ein Rootfs-Update (`.squashfs`)
  mitliefern; die aktuellen Releases enthalten nur die ISO. Ohne QEMU/ISO
  sind Initramfs-Overlay, Einbinden des Boot-Ordners und die
  GRUB-`source`-Zeile nicht real gebootet geprueft.

## Update-Pakete (0.1.0-beta.14, Runde 9)

- **Paketbau lokal pruefen** (kein Netz, kein QEMU):
  `bash tests/test_update_packages.sh` baut mit einer Test-Sysroot und
  Dummy-Kernel/Initramfs alle fuenf `.vpkg` + `.sha256` und prueft Manifest,
  Typen, Neustartregeln, Pfadschutz und dass das Systempaket Kernel,
  Initramfs und Userland enthaelt.
- **Unit-Tests:** `tests/test_ui_logic_066.inc` (in `tests/test_ui_logic.c`)
  prueft Manifest-Parser, Typen/Neustartregeln, `ui_pkg_read_manifest`,
  korrekte und falsche Pruefsumme, Versions-/`requires`-Pruefung,
  Pfadschutz gegen `/home` und `/etc/valeos`, Sicherung, `pending -> active`
  und Rollback nach fehlgeschlagenem Start. Kompilieren mit
  `src/ui_pkg.c` (siehe CI-Schritt `Host unit tests`).
- **Harness Modus 9** (im Skript `tests/test_mouse_host.sh`):
  `tests/update_feed_server.py` baut die Pakete lokal und liefert
  `/packages.json` (fuenf Pakete + ISO), `/packages-bad.json` (falsche
  Security-Pruefsumme) und `/slow/<paket>` (gedrosselter Download).
  Faelle: Liste aller fuenf Pakete mit Groesse/Art/Neustart-Hinweis,
  Auswahl security+qol, Live-Installation mit Sicherung und `aktiv`,
  Systempaket mit `Neustart noetig`, Rollback nach fehlgeschlagenem Start
  (`Rueckfall`), falsche Pruefsumme ohne Zustandsaenderung, Abbruch des
  Performance-Downloads. Screenshots `out/probe_p1_list.ppm` bis
  `out/probe_p9_canceled.ppm`.
- **Nicht automatisiert:** der komplette Release-Lauf in GitHub Actions und
  ein echter Neustart mit Systempaket in QEMU (Boot-Slot-Integration offen).


## Runde 10 (0.1.0-beta.14): Boot-Wechsel fuer das Systempaket

- **Unit-Test** `tests/test_ui_logic_067.inc`: Systempaket anlegen,
  Pending-Slot mit Kernel/Initramfs und GRUB-Update/Rueckfall pruefen,
  fehlender Marker fuehrt zu `rolled_back` und stellt Kernel, Initramfs und
  Dateien wieder her, Marker + erfolgreicher Start setzt Paket auf `aktiv`
  und committet den Slot (`previous` = alte Version).
- **Harness Modus 9** (im Skript `tests/test_mouse_host.sh`): zusaetzlich
  Boot-Testordner `/tmp/pf/pkg/update/boot` und GRUB-Fragment.
  Faelle: Systempaket installieren (Pending-Slot, Slot-Kernel/Initramfs,
  GRUB-Eintraege Update/Rueckfall, kein Marker), Start ohne Marker -> Slot
  verworfen + Dateien wiederhergestellt + `rolled_back`, security+qol+system
  zusammen -> nur `system` `Neustart noetig`, Start mit Marker -> `active`
  und naechster Start committet Slot. Screenshots `out/probe_p1_list.ppm` bis
  `out/probe_p11_canceled.ppm`, u. a. `probe_p7_combined.ppm` und
  `probe_p8_boot_ok.ppm`.
- **Nicht automatisiert:** echter Neustart in QEMU/BIOS/UEFI und der
  Release-Workflow-Lauf in GitHub Actions.
