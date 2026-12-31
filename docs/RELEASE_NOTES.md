# ValeOS 0.1.0-beta.18

Achtzehnter Stand der Beta-Reihe. Dies ist ein Entwicklungsstand ohne neues
Release-Asset und ohne Tag; letztes Release ist 0.1.0-beta.17.

## Neu in 0.1.0-beta.18

- **Store-Grundlage:** Eigenes Paketformat `.vapp` (deterministisches
  `tar.zst` mit Manifest `format=1`, Icon `icon.ppm` und Dateien unter
  `files/usr/share/valeos/apps/<id>/...`) und eigener Index `store.idx`.
  Manifestfelder: Kennung, Name, Version, Beschreibung, Icon, Einstieg,
  Abhaengigkeiten (`id` oder `id>=version`), Mindestversion des Systems,
  `key_id`, Groesse und Dateianzahl. Paketpruefung wie bei Updates:
  SHA-256 aus dem Index, Ed25519-Signatur gegen alle oeffentlichen
  Schluessel unter `/usr/lib/valeos/keys/`, Bindung an `key_id` und
  Manifest-/Pfadpruefung vor dem Entpacken; nur Pfade unter
  `usr/share/valeos/apps/<id>/` sind erlaubt. Installierte Programme liegen
  unter `/usr/share/valeos/apps/<id>/`, Zustand und Icons unter
  `/var/lib/valeos/store/`. Abhaengigkeiten werden vor dem Download und
  beim Entfernen geprueft und in klarer Sprache gemeldet
  (`Abhaengigkeit fehlt: ...`, `Programm wird benoetigt von: ...`).
- **Konfigurierbare Quelle:** `VALEOS_STORE_SOURCE`, sonst `source=` aus
  `/etc/valeos/store.conf` (bzw. `VALEOS_STORE_CONFIG`), sonst
  `/usr/share/valeos/store`; lokale Verzeichnisse und `file://`, `http(s)`
  nur mit dem Datenschutz-Schalter `App-Store`.
- **Store in den Einstellungen:** neunter Reiter `Store` mit Quelle,
  `Aktualisieren`, verfuegbaren Programmen (Icon, Name, Version,
  Beschreibung, Abhaengigkeit, `Installieren`) und installierten Programmen
  (`Entfernen`). Downloads laufen im Hintergrund (`curl`, LVGL-Timer,
  `waitpid(WNOHANG)`), die Oberflaeche bleibt bedienbar. Die Kachel
  `App-Store` auf der Startseite springt in den Bereich.
- **Lokaler Test-Store im ISO:** `tools/build-store-packages.sh` baut drei
  signierte Testprogramme (`basis` 1.0.0, `notizen` 1.0.0 mit
  `depends=basis>=1.0.0`, `rechner` 1.2.0) mit dem Release-Schluessel nach
  `/usr/share/valeos/store`; `/etc/valeos/store.conf` zeigt dorthin. Kein
  Flatpak-Zwang, Flatpak/Flathub ist nicht Teil dieser Runde.
- **Tests:** `tests/test_store.sh` mit `tests/test_store.c` (Bau,
  Signatur, `key_id`, Pfadschutz, Installation, Abhaengigkeiten, Entfernen,
  Fehlerfaelle), neue Store-Pruefungen in `tests/test_ui_logic.c`, Modus 10
  im Maus-Harness (`tests/host_ui_mouse_parts/part_06.inc`) und ein
  Store-Check im QEMU-Live-Lauf; der Workflow prueft zusaetzlich Index,
  Pruefsummen, Signaturen, `key_id` und Manifeste der Store-Pakete.
- **Doku:** `docs/STORE.md` neu geschrieben, `docs/ARCHITECTURE.md`,
  `docs/UPDATES.md`, `docs/TESTING.md` und `README.md` nachgezogen.
- **Offen:** Starten installierter Programme aus dem Store, entfernte
  Quellen, Suche/Kategorien, Programm-Updates, Flatpak/Flathub.

# ValeOS 0.1.0-beta.17

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberflaeche auf
dem Framebuffer (kein X11/Wayland), Partitionierung ueber libparted, Schutz
fuer erkannte Windows-Partitionen, Loeschbestaetigung durch Tippen von
`LOESCHEN`, Installation mit GRUB fuer UEFI und BIOS.

Siebzehnter Stand der Beta-Reihe. Dieses Release ist ein Pre-Release. Es
enthaelt die ISO fuer Neuinstallationen sowie fuenf signierte Update-Pakete
fuer bestehende Systeme:

- `valeos-0.1.0-beta.17-amd64.iso` und `.sha256` (Neuinstallation)
- `valeos-0.1.0-beta.17-security.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.17-performance.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.17-qol.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.17-driver.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.17-system.vpkg`, `.sha256` und `.sig`
- `TESTING.md`

## Neu in 0.1.0-beta.17

- **Schluesselrotation:** Der Updater prueft Paketsignaturen gegen alle
  oeffentlichen Schluessel `*.pub.pem` unter `/usr/lib/valeos/keys/`.
  Jedes Paket traegt die `key_id` (SHA-256-Fingerabdruck des signierenden
  Schluessels) im Manifest; die Installation prueft die Bindung zwischen
  Signatur, Schluessel und `key_id`. ISO und Systempaket enthalten alle
  Schluessel aus `keys/`; alte und neue Schluessel sind waehrend einer
  Rotation parallel gueltig, nach dem Entfernen des alten Schluessels werden
  alte Pakete abgelehnt. Tests: `tests/test_pkg_sig.sh`,
  `tests/test_update_packages.sh`, `tests/test_ui_logic.c` und
  `tests/test_mouse_host.sh`.
- **Netzwerkbereich in den Einstellungen:** achter Reiter `Netzwerk` mit
  WLAN-Suche (`Scannen`), Verbinden mit Passwortdialog, Liste der gefundenen
  Netze (Signal, gesichert/offen, gespeichert, verbunden), gespeicherten
  Netzen mit `Vergessen`, `WLAN an`/`WLAN aus` und LAN-Karte mit
  Verbindungsart (Kabel, DHCP/Statisch) und IP-Adresse. Alle Systembefehle
  laufen ueber `scripts/valeos-network.sh` (`iw`, `wpa_supplicant`, `udhcpc`,
  `ip`; Konfiguration unter `/etc/valeos/wpa_supplicant.conf` und
  `/etc/valeos/network.conf`) in einem Hintergrundprozess; die Oberflaeche
  pollt mit `waitpid(WNOHANG)` und bleibt bedienbar. Passwoerter gehen ueber
  stdin an das Skript und stehen nicht in der Prozessliste. Fehler erscheinen
  in klarer Sprache (kein WLAN-Modul, WLAN aus, Anmeldung fehlgeschlagen,
  Passwortlaenge, DHCP fehlgeschlagen, fehlende Werkzeuge); ohne WLAN-Modul
  bleibt der Bereich bedienbar. Die Statusleiste wird aus dem Snapshot ohne
  blockierende Abfrage aktualisiert. Tests: `tests/test_ui_logic.c`
  (Protokoll, Texte, Passwortpruefung), `tests/test_network_script.sh`
  (Skript mit Fake-Werkzeugen) und `tests/test_mouse_host.sh` (Maus-Harness,
  Modus 4 mit Fake-Skript inklusive Fehlerfall und fehlendem Modul).
- **CI-QEMU-Tests ohne KVM:** QEMU laeuft in einem eigenen Matrix-Job
  (BIOS/UEFI, TCG, keine KVM-Abhaengigkeit) mit kurzen Timeouts; ISO und
  Test-Pakete kommen als Artefakt aus dem Build-Job. Der Workflow prueft
  zusaetzlich alle Paketsignaturen und `key_id`-Werte, die Paketpruefsummen,
  die Manifeste und die oeffentlichen Schluessel im ISO und Systempaket.

## Aus 0.1.0-beta.16

- **Paket-Signatur:** Jedes `.vpkg`-Paket wird mit Ed25519 signiert
  (`<name>.vpkg.sig`, 64 Byte). Der Updater laedt Signatur und Paket, prueft
  SHA-256 und Signatur vor dem Entpacken und lehnt fehlende, ungueltige oder
  nicht pruefbare Signaturen mit klarer Meldung ab, bevor eine Datei geaendert
  wird. Der oeffentliche Schluessel liegt in `keys/valeos-pkg-signing.pub.pem`,
  im ISO unter `/usr/lib/valeos/keys/valeos-pkg-signing.pub.pem` und im
  Systempaket. Schluessel, Fingerabdruck, Secret und Rotation stehen in
  `keys/README.md`.
- **Passwort-Policy in der Shell:** `password_min_length` aus
  `/usr/lib/valeos/security-policy.conf` gilt jetzt ueberall fuer neue
  Passwoerter: Shell-Installer, Einstellungen `Passwort aendern`,
  `valeos-passwd`, `valeos-install.sh` und `valeosd` (`COMMIT`). Die Shell
  liest die Datei beim Start und nach jedem Paketabschluss neu; `valeosd`
  liest sie per `RELOAD`/`SIGHUP` neu. Vorhandene Logins mit 4 Zeichen bleiben
  anmeldbar. Die Hinweise in der Oberflaeche nennen das aktuelle Minimum.
- **Release-Bau und CI:** Der Bau bricht ohne Signierschluessel ab; der
  Workflow prueft alle `.sig`-Dateien gegen den oeffentlichen Schluessel,
  prueft den Schluessel im ISO und fuehrt die QEMU-Update-Tests fuer BIOS und
  UEFI aus.

## Fehlerbehebungen aus 0.1.0-beta.15

- **Neustart-Knopf nach Paketinstallation:** `Jetzt neu starten` prueft den
  aktuellen Boot-Zustand und oeffnet nach der Installation eines Systempakets
  wieder die Rueckfrage. `Neu starten` loest den Neustart direkt aus, ohne
  Stromaus und Einschalten.
- **Paketstatus erst nach bestaetigtem Boot-Slot:** Ein Systempaket bleibt
  `pending`, bis der naechste Start den Boot-Slot mit `committed` bestaetigt.
  Erst dann steht es in `packages.conf` als `active`.
- **Rueckfall stellt Dateien und Status wieder her:** Bei `rolled_back`
  entfernt ValeOS die neuen Dateien, kopiert die gesicherten alten Dateien
  zurueck und setzt den Paketstatus auf `rolled_back`. Die Oberflaeche zeigt
  `Rueckfall`, nicht `aktiv`.
- **Backup-Pfad im initramfs:** Die Sicherung wird auch unter dem `sysroot`
  gefunden, wenn der direkte Pfad im fruehen Start nicht lesbar ist.

## Update-Pakete

Das Fenster `Updates` zeigt die verfuegbaren Update-Pakete mit Art, Groesse
und Neustart-Hinweis. Ein Klick auf eine Zeile waehlt sie ab oder wieder aus.
Ein Update ist freiwillig: nichts wird von selbst installiert, und es gibt
keinen Zwang, ein Paket zu installieren.

- **`security`** - Sicherheitsrichtlinie; ohne Neustart, die Oberflaeche
  laedt die neue Einstellung.
- **`performance`** - Performance-Profil; ohne Neustart.
- **`qol`** - Qualitaetsverbesserungen und Tipps; ohne Neustart.
- **`driver`** - Benutzermodus-Treiberkonfiguration; ohne Neustart.
- **`system`** - Kernel, Initramfs und Systemdateien inklusive oeffentlichem
  Paketschluessel; braucht einen Neustart. Das Systempaket ist nie
  vorausgewaehlt.

Jedes Paket traegt Version, Format, SHA-256 und eine Ed25519-Signatur. Vor
der Installation werden Pruefsumme, Signatur und Manifest geprueft; ein
fehlerhaftes, unsigniertes oder falsch signiertes Paket wird abgelehnt, ohne
Dateien zu aendern. Die Pakete aendern keine Nutzerdaten: `home`,
`etc/valeos` und `var/lib/valeos` sind nicht Teil der Pakete.

## Boot-Wechsel und Rueckfall

Beim Systempaket legt ValeOS einen wartenden Boot-Slot mit Kernel und
Initramfs an und erzeugt GRUB-Eintraege fuer Update und Rueckfall. Ein
erfolgreicher Start setzt den Start-Marker; das Paket bleibt bis zum naechsten
Start `pending`. Bestaetigt der naechste Start den Slot mit `committed`, wird
das Paket `active`. Fehlt der Marker, startet ValeOS automatisch die alte
Version, verwirft den wartenden Slot, stellt die gesicherten Dateien wieder
her und setzt den Status auf `rolled_back`. Das Fenster zeigt diesen Zustand
als `Rueckfall`.

Die Updates-Pruefung kommt direkt von GitHub, mit taeglicher Pruefung und
Beta/Stable-Kanal. Ohne Zustimmung wird nichts heruntergeladen oder
installiert. Weitere Funktionen aus der Beta-Reihe: Wiederherstellung der
Partitionstabelle, Notizen-App, Dateisuche, Drag and Drop zwischen zwei
Dateien-Fenstern, Einstellungsseite `Ton & Leiste`, Laufzeit im Fenster
`System` und gespeicherte Fenstergroessen. Einzelheiten und Testhinweise
stehen in `docs/TESTING.md`.
