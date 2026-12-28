# ValeOS 0.4.9 (Entwurf, nicht veröffentlicht)

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberfläche auf
dem Framebuffer (kein X11/Wayland), Partitionierung über libparted, Schutz
für erkannte Windows-Partitionen, Löschbestätigung durch Tippen von
`LOESCHEN`, Installation mit GRUB für UEFI und BIOS.

Dieser Entwurf ist nicht als Release veröffentlicht: kein Tag `v0.4.9`,
kein Release-Post. Die Datei beschreibt nur den Stand auf `main`.

Änderungen gegenüber 0.4.8:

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
