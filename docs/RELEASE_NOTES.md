# ValeOS 0.4.8 (Entwurf, nicht veröffentlicht)

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberfläche auf
dem Framebuffer (kein X11/Wayland), Partitionierung über libparted, Schutz
für erkannte Windows-Partitionen, Löschbestätigung durch Tippen von
`LOESCHEN`, Installation mit GRUB für UEFI und BIOS.

Dieser Entwurf ist nicht als Release veröffentlicht: kein Tag `v0.4.8`,
kein Release-Post. Die Datei beschreibt nur den Stand auf `main`.

Änderungen gegenüber 0.4.7:

- **Sperrbildschirm mit echtem Passwort:** Super+L und „Sperren“ zeigen
  denselben Anmeldebildschirm wie der Start. Das Passwortfeld ist maskiert
  (`*`), Enter bestätigt, Esc und ein Klick auf den Hintergrund heben die
  Sperre nicht mehr auf. Falsche Eingabe zeigt eine klare Meldung
  („Falsches Passwort. Noch 2 Versuche.“), nach 3 Fehlversuchen ist die
  Anmeldung 15 Sekunden gesperrt („Zu viele Fehlversuche. Gesperrt für 15 s.“,
  Countdown); während der Sperre wird auch das richtige Passwort nicht
  angenommen.
- **Anmeldung nach dem Booten:** Das installierte System zeigt beim Start
  denselben Anmeldebildschirm, bevor die Oberfläche freigegeben wird
  („Anmeldung“ statt „Gesperrt“). Die Shell startet wie bisher, die
  Anmeldung liegt vor dem Desktop; nach dem Entsperren ist das Startmenü
  offen und Tastatur sowie Maus funktionieren sofort.
- **Passwortquelle ist der Installer:** Entgegen der Annahme gab es im
  Projekt bisher **keine** Passwort- oder LUKS-Abfrage (LUKS ist laut
  Architektur ausdrücklich nicht Teil von ValeOS, `docs/ARCHITECTURE.md`:
  „kein RAID/LVM/LUKS“). Deshalb fragt die Bestätigungsseite des Installers
  jetzt nach einem Anmeldepasswort (mind. 4 Zeichen, ohne Leerzeichen; ein
  Feld, physische Tastatur oder Bildschirmtastatur nach Klick ins Feld).
  Ohne gültiges Passwort bleibt „LÖSCHEN & INSTALLIEREN“ deaktiviert.
  Gespeichert wird nur ein gesalzener, 4096-fach iterierter SHA-256-Hash
  (`valeos-pw-v1 <salt> <hash>`) in `/etc/valeos/login.conf` (Modus 0600),
  nie Klartext. Das Passwort wird dem Dienst über eine root-only-Datei
  übergeben und landet weder in der Kommandozeile noch im Protokoll.
- **Live-System:** Die Live-ISO hat kein Installationspasswort; sie bringt
  ein dokumentiertes Standardpasswort `valeos` mit (Hash in
  `/etc/valeos/login.conf` des Live-Rootfs). Der Installer überschreibt
  diese Datei auf dem installierten System mit dem eingegebenen Passwort.
  Ein neues Geheimnis für das installierte System entsteht nicht.
- **LUKS:** Es gibt keine LUKS-Verschlüsselung in ValeOS; ein LUKS-Passwort
  kann die Anmeldung daher nicht blockieren. Falls LUKS später kommt, muss
  die Reihenfolge LUKS → Login im Initramfs/Root-Init verdrahtet werden.
- **Nach dem Entsperren:** `pointer_down`, Modifikatoren (Shift/Super/Alt),
  Hover-, Fokus- und Tastaturfokus-Zustand werden zurückgesetzt, damit
  Tastatur und Maus sofort normal weiterlaufen (frühere Fehlerquelle).
- **Hilfe und Dokumentation:** Hilfe-Seite, README, `docs/TESTING.md` und
  diese Datei beschreiben Passwort, Sperre und den Live-Standard.
- **Tests:** Unit-Tests für Passwortprüfung (Länge, Zeichen, Hash-Vektor,
  Record-Parser, falsches Passwort, fremder Salt), Maskierung und die
  Sperrlogik (3 Versuche, 15 s, Verhalten während und nach der Sperre).
  E2E in BIOS und UEFI: Boot → Anmeldebildschirm → falsches Passwort →
  richtiges Passwort → Oberfläche, zusätzlich Sperren per Super+L mit Esc-,
  Klick- und Lockout-Prüfung; installierter Start mit dem Installer-Passwort,
  danach Tippen und Klicken direkt nach der Anmeldung.
- Version 0.4.8. Alle Funktionen aus 0.4.7 bleiben.

Bekannte Einschränkungen (offen):

- Es gibt keine LUKS-Verschlüsselung; die geforderte Trennung von LUKS und
  Anmeldung ist damit gegenstandslos, aber auch nicht implementiert.
- Das Live-Standardpasswort `valeos` steht in der Dokumentation und ist
  kein Schutz für das Live-System; es ist nur die dokumentierte Vorgabe,
  damit derselbe Anmeldebildschirm überall gilt.
- Das installierte Passwort wird nur in `/etc/valeos/login.conf` (Root,
  0600) gespeichert; eine Benutzerverwaltung mit mehreren Konten gibt es
  nicht.
- `VGA` und `virtio-vga` unter OVMF sowie ein sichtbares QEMU-Fenster sind
  nicht getestet; UEFI ist headless mit `bochs-display` getestet, BIOS mit
  Standard-`VGA`.
- Eigene Akzentfarben werden im E2E nur über einen RGB-Schritt geprüft;
  extreme Werte decken Unit-Tests ab.
- Animierte Hintergründe: Vorschau mit sechs Punkten; ein volles
  animiertes Hintergrundsystem (wie NyArch) ist nur vorbereitet.
- App-Store bleibt Platzhalter (Flathub folgt).
- Kein Start von echtem Windows getestet (nur Erkennung/Eintrag).
- Kein 32-Bit-Build; getestet ist x86_64.
- Kein Tag, kein Release, Repo bleibt privat.
