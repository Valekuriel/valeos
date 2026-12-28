# ValeOS testen (0.4.9)

Stand: 28.12.2026. Getestet wird headless in QEMU (SeaBIOS und OVMF/UEFI).

## ISO in einer VM starten (BIOS, empfohlen)

- VM mit 2 GB RAM, 20 GB leerer Platte (RAW/qcow2), ISO als CD/DVD, BIOS/SeaBIOS.
- 5 Sekunden warten oder Enter drücken: "ValeOS 0.4.9 starten".
- Nach dem Start erscheint der **Anmeldebildschirm**. Im Live-System ist das
  dokumentierte Standardpasswort `valeos` (das installierte System nutzt das
  im Installer gewählte Passwort). Passwort tippen, Enter. Esc und Klick auf
  den Hintergrund heben die Sperre nicht auf.
- Danach erscheint der Desktop: dünne Statusleiste oben, Leiste unten
  (Start, offene Programme, Netzstatus, Uhr), Startmenü links mit Gruppen,
  Suche, sieben Kacheln mit Symbolen und Neu starten/Ausschalten. Hinter dem
  Menü: dunkelgrauer Hintergrund mit flachem Raster, Desktop-Symbole links.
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
8. Tastatur: Super öffnet/schließt das Startmenü. Pfeiltasten wählen Kacheln,
   Enter öffnet. Tab/Shift+Tab wandert mit sichtbarem Fokusrahmen durch
   Knöpfe; Enter/Leertaste löst aus. Super+Pfeil dockt an/minimiert, Super+L
   sperrt, Alt+Tab wechselt Fenster, Alt+F4 schließt das aktive Fenster.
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

Hinweis: Windows-Partitionen werden erkannt und geschützt; eine echte
Windows-Installation startet der Test nicht.

## In einer VM starten (UEFI)

- OVMF/UEFI ohne Secure Boot, ISO als CD/DVD.
- Grafikkarte: `-device bochs-display` (für UEFI) bzw. `-device VGA`
  (für BIOS). Beide nutzen den linearen Framebuffer und den `bochs-drm`-Treiber
  im Linux-Gast (1280x800, 32bpp); OVMF nutzt dafür QemuVideoDxe/GOP.
- GRUB-Eintrag "ValeOS 0.4.9 starten" wählen.
- Stand 0.4.9: Der UEFI-E2E-Lauf ist blockierend und prüft denselben Ablauf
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
  Sprung, Fläche kleiner als ein Punkt, leere Listen); gebaut mit `-Werror`.
- Host-Benchmark (`tests/bench_host.sh`): echte UI-Schleife gegen einen
  Fake-Framebuffer; misst Aufweckvorgänge, Flushes, Pixel und RSS. Läuft in
  der CI nach dem Userland-Build zweimal: Animation aus (Standard) und
  Animation an (`-DVALEOS_BENCH_ANIM`, 200-ms-Takt).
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
  Sperren/Entsperren, danach der bisherige Ablauf mit Install-Kachel, Fenster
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
- Ein privates Release mit ISO, `.sha256` und dieser Anleitung entsteht nur
  bei Tag `v*`; für 0.4.9 ist kein Tag und kein Release vorgesehen.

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
- VirtualBox headless (im Build-Umfeld nicht verfügbar).
- Echte schwache 32-Bit-Hardware; Messungen laufen auf dem Host und in QEMU
  mit TCG (Werte in `docs/PERFORMANCE.md`).
