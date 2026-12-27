# ValeOS 0.4.5 (Entwurf, nicht veröffentlicht)

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberfläche auf
dem Framebuffer (kein X11/Wayland), Partitionierung über libparted, Schutz
für erkannte Windows-Partitionen, Löschbestätigung durch Tippen von
`LOESCHEN`, Installation mit GRUB für UEFI und BIOS.

Dieser Entwurf ist nicht als Release veröffentlicht: kein Tag `v0.4.5`,
kein Release-Post. Die Datei beschreibt nur den Stand auf `main`.

Änderungen gegenüber 0.4.4:

- Startmenü:
  - Gruppen „System & Geräte“ und „Weitere Programme“,
  - scrollbarer Bereich, Mausrad und Tastatur scrollen mit,
  - sieben Kacheln: Installieren, Laufwerke, System, Einstellungen,
    App-Store, Hilfe, Sperren,
  - eigenes, flach gezeichnetes Symbol je Programm,
  - Suche filtert weiterhin über alle Gruppen (inkl. Umlaute/ß).
- Fenster:
  - Größe über die Ecke unten rechts ziehen (Mindestgröße 420×260),
  - Andocken an linken/rechten Rand (halbe Breite) und oberen Rand
    (maximieren) beim Loslassen der Titelleiste,
  - Super+Pfeil links/rechts/oben/unten dockt an bzw. minimiert,
  - Vordergrund/Hintergrund über Klick, Alt+Tab, Aufgabenleiste;
    mehrere Fenster gleichzeitig möglich,
  - Vorschau-Titel über der Aufgabenleiste beim Überfahren (Titel + Zustand).
- Einstellungen (eigenes Fenster):
  - Hintergrund-Ton: Dunkelgrau, Anthrazit, Warm,
  - Uhrzeit-Format: 24 Stunden oder 12 Stunden (AM/PM), sofort sichtbar,
  - bewegter Hintergrund (Vorschau für animierte Hintergründe): sechs
    langsame Bernstein-Punkte, standardmäßig aus,
  - Akzent Bernstein `#d9a441` bleibt fest im Stil,
  - Einstellungen werden sofort angewendet und gespeichert
    (`/etc/valeos/settings.conf`, sonst `/run/valeos/settings.conf`).
- Sperrbildschirm: große Uhr, Datum, „Gesperrt“; Entsperren per Klick,
  Enter oder Esc (noch ohne Passwort). Auslöser: Kachel, Desktop-Symbol,
  Kontextmenü, Super+L.
- Desktop-Symbole: Installieren, System, Einstellungen, Sperren.
- Rechtsklick-Kontextmenü auf dem Desktop: Einstellungen, Startmenü öffnen,
  Hilfe, Bildschirm sperren, aktives Fenster schließen, alle Fenster
  minimieren. Schließt per Klick daneben oder Esc.
- Toasts (Benachrichtigungen oben rechts) für gespeicherte Einstellungen
  und das Installationsergebnis; verschwinden nach 3,6 s von selbst.
- Hilfe-Fenster mit Maus- und Tastaturübersicht.
- Tastatur:
  - Super öffnet/schließt das Startmenü (Toggle beim Loslassen),
  - Pfeiltasten wählen Kacheln im Startmenü, Enter öffnet,
  - Tab/Shift+Tab wandert durch alle bedienbaren Elemente, sichtbarer
    weißer Fokusrahmen; Enter/Leertaste löst aus,
  - Esc schließt Kontextmenü, Startmenü, Fokus bzw. entsperrt,
  - Super+Pfeile docken an/minimieren, Super+L sperrt,
  - Alt+Tab wechselt Fenster, Alt+F4 schließt das aktive Fenster,
  - Tippen im Startmenü filtert weiter; Bestätigung `LOESCHEN` bleibt.
- Installation: Der lange Installationsschritt blockiert die Oberfläche
  nicht mehr. Der Dialog zeigt einen laufenden Fortschrittsbalken und
  „Läuft seit N s“; Fehler erscheinen als klare Meldung und Toast.
- Oberfläche noch einmal aufgeräumt: keine doppelt belegten Tastenkürzel,
  App-Store ist weiterhin klar als „folgt“ gekennzeichnet, tote Elemente
  wurden entfernt oder funktional gemacht.
- Performance:
  - Boot: fester `sleep 1` und synchroner Platten-Scan vor der Shell
    entfernt; Socket wird kurz abgewartet, Scan läuft im Hintergrund.
  - Leerlauf: Eingabe wird über `poll()` auf evdev geweckt statt 100-mal
    pro Sekunde; LVGL-Eingabe-Timer auf 500 ms gesetzt und bei Ereignis
    sofort ausgelöst. Dadurch rund 90 % weniger Aufweckvorgänge im Leerlauf.
  - Flush: 32-bpp-Framebuffer kopiert Zeilen per `memcpy` (XRGB8888),
    16-bpp bleibt mit Umrechnung.
  - Speicher: keine Busy-Loops, Installationspuffer und Timer werden
    freigegeben; RSS bleibt trotz neuer Oberfläche nahezu gleich.
  - Kompilierung mit `-O2 -Wall -Wextra -Werror` für den Shell-Code und
    Host-Unit-Tests.
- Neue reine Logik mit Unit-Tests: 12h-Uhr, Snap-Rechtecke,
  Größen-Clamping, Raster-Navigation, Einstellungen lesen/schreiben.
- Messwerkzeuge: `tests/bench_host.sh` (Host: Aufweckvorgänge, Flushes,
  Pixel, RSS), Serial-Protokoll im Gast (Startzeit, RSS, Zähler) sowie
  Startzeit-/RSS-Zeilen in `valeosd`.

Automatisch geprüft in QEMU (headless, BIOS blockierend): Live-Boot, Start,
Suche, Einstellungen (12h, Hintergrund), Desktop-Symbol, Größe ziehen,
Super+Rechts andocken, Rechtsklick-Kontextmenü + Esc, Super-Startmenü,
Pfeilauswahl, Sperren/Entsperren, danach der bisherige Installationsablauf
mit Löschen, Bestätigung, Erfolgsseite und Start des installierten Systems.
UEFI-Smoke und UEFI-E2E bleiben nicht blockierend.

Bekannte Einschränkungen (offen):

- UEFI: sichtbare Ausgabe unter OVMF/QEMU bleibt GRUB-Text, der Klick auf
  die Install-Kachel wird dort nicht registriert (weiter nicht blockierend).
- Hintergrundbild-Auswahl und freie Akzentfarben sind nur als Hinweis in
  den Einstellungen genannt; aktuell gibt es drei Hintergrund-Töne und
  Akzent Bernstein.
- Animierte Hintergründe: Vorschau mit sechs Punkten; ein volles
  animiertes Hintergrundsystem (wie NyArch) ist nur vorbereitet.
- Sperrbildschirm hat noch keine Passwortabfrage.
- App-Store bleibt Platzhalter (Flathub folgt).
- Kein Start von echtem Windows getestet (nur Erkennung/Eintrag).
- Kein 32-Bit-Build; der Code bleibt portabel, getestet ist x86_64.
- Kein Tag, kein Release, Repo bleibt privat.
