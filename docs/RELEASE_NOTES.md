# ValeOS 0.1.0-beta.23

Dreiundzwanzigster Stand der Beta-Reihe. Dieses Release ist ein Pre-Release.
Es enthaelt die ISO fuer Neuinstallationen sowie fuenf signierte
Update-Pakete fuer bestehende Systeme:

- `valeos-0.1.0-beta.23-amd64.iso` und `.sha256` (Neuinstallation)
- `valeos-0.1.0-beta.23-security.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.23-performance.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.23-qol.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.23-driver.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.23-system.vpkg`, `.sha256` und `.sig`
- `TESTING.md`

## Neu in 0.1.0-beta.23

- **Neue Datei in Dateien:** Die Aktionsleiste und das Kontextmenue im
  leeren Listenbereich haben den Eintrag `Neue Datei`. Der Dialog schlaegt
  den ersten freien Namen vor (`Neue Datei.txt`, `Neue Datei 2.txt`, ...),
  Enter oder `Anlegen` legt eine leere Textdatei an, ein vorhandener Name
  wird mit klarer Meldung abgelehnt und nie ueberschrieben. Reine Namenslogik
  in `ui_new_file_name()` (`tests/test_ui_logic_075.inc`), Bedienung im
  Maus-Harness Modus 14.
- **Notizen durchsuchen:** Ueber der Notizliste sitzt das Feld
  `Notizen suchen` (Strg+F fokussiert es). Es filtert die Titel ohne Ruecksicht
  auf Gross/Klein und Umlaute, Enter oeffnet den ersten Treffer, leere
  Ergebnisse zeigen `Keine Treffer`, leeren des Feldes zeigt wieder alle
  Notizen. Die Dateien selbst bleiben unveraendert. Test: Maus-Harness
  Modus 14.
- **Ruhigere QEMU-Tests:** BIOS- und UEFI-Jobs laufen im Workflow jetzt
  nacheinander (`max-parallel: 1`) statt gleichzeitig auf einem Runner; das
  vermeidet die Ressourcenkonkurrenz, die in beta.22 zu einem flakigen
  UEFI-Boot gefuehrt hatte. Die Zeitlimits sind entsprechend angepasst.
- **Doku und Tests:** `docs/TESTING.md` beschreibt Maus-Modus 14,
  `README.md`, `docs/PLAN.md`, `docs/WINDOWS11.md` und die Versionsdatei sind
  auf beta.23 gezogen.

# ValeOS 0.1.0-beta.22

Zweiundzwanzigster Stand der Beta-Reihe. Dieses Release ist ein Pre-Release.
Es enthaelt die ISO fuer Neuinstallationen sowie fuenf signierte
Update-Pakete fuer bestehende Systeme:

- `valeos-0.1.0-beta.22-amd64.iso` und `.sha256` (Neuinstallation)
- `valeos-0.1.0-beta.22-security.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.22-performance.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.22-qol.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.22-driver.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.22-system.vpkg`, `.sha256` und `.sig`
- `TESTING.md`

## Neu in 0.1.0-beta.22

- **Rechnen in der Start-Suche:** Ein Ausdruck wie `12*7`, `(2+3)^2`,
  `1,5+2,25` oder `200*10%` erscheint als erste, bernsteinfarbene Zeile
  (`= 84`) in der Start-Suche. Enter oder Klick kopiert das Ergebnis in die
  Zwischenablage und meldet es als Toast; das Startmenue bleibt offen, die
  Trefferzahl zaehlt die Rechenzeile nicht mit. Unterstuetzt werden `+ - * /`,
  `^`, Klammern, Dezimalkomma und -punkt, Vorzeichen und `%` (geteilt durch
  100); Division durch null, unvollstaendige Ausdruecke und Ueberlaeufe
  ergeben keine Rechenzeile. Dezimaltrenner im Ergebnis folgt der Sprache
  (`3,5` bzw. `3.5`). Reine Logik in `ui_calc_eval()`
  (`tests/test_ui_logic_074.inc`), Bedienung im Maus-Harness Modus 13.
- **Text-Zwischenablage (Strg+C / Strg+X / Strg+V):** In jedem fokussierten
  Textfeld (Start-Suche, Dateien-Suche und Pfadzeile, Text-Editor, Notizen,
  Einstellungen) kopiert Strg+C den ganzen Inhalt, Strg+X kopiert und leert
  das Feld, Strg+V haengt den Inhalt hinten an und beachtet die Feldgrenze
  (99 Bytes, Notiztext, Notiztitel, Editor `FL_VIEW_MAX`) ohne ein UTF-8-
  Zeichen zu zerschneiden. Passwortfelder werden uebersprungen; `Pfad
  kopieren` in Dateien und das Rechenergebnis fuellen dieselbe Ablage.
  Einzeilige Ablage (`ui_clip_take()`, `ui_text_fit()`), Hinweis in `Hilfe`.
- **Doku und Tests:** `docs/TESTING.md` beschreibt Maus-Modus 13,
  `docs/WINDOWS11.md` Punkt 9 nennt das Rechnen in der Suche, `README.md`,
  `docs/PLAN.md` und die Versionsdatei sind auf beta.22 gezogen.

# ValeOS 0.1.0-beta.21

Einundzwanzigster Stand der Beta-Reihe. Dieses Release ist ein Pre-Release.
Es enthaelt die ISO fuer Neuinstallationen sowie fuenf signierte
Update-Pakete fuer bestehende Systeme:

- `valeos-0.1.0-beta.21-amd64.iso` und `.sha256` (Neuinstallation)
- `valeos-0.1.0-beta.21-security.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.21-performance.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.21-qol.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.21-driver.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.21-system.vpkg`, `.sha256` und `.sig`
- `TESTING.md`

## Neu in 0.1.0-beta.21

- **Bildschirmfoto (Druck-Taste):** Die Druck-Taste (`Print`/`SysRq`) oder
  der Eintrag `Bildschirmfoto speichern` im Desktop-Kontextmenue schreibt
  den aktuellen Bildschirm als `~/Bilder/Bildschirmfoto-JJJJMMTT-HHMMSS.ppm`
  (PPM, 16/24/32 Bit Framebuffer) und meldet den Pfad als Benachrichtigung.
  Die Datei oeffnet der Bildbetrachter in Dateien direkt. Gesperrt ist die
  Taste auf dem Sperrbildschirm wirkungslos. Test: Modus 12 im Maus-Harness
  und der QEMU-Live-Lauf.
- **Text-Editor in Dateien:** Der Textbetrachter hat fuer Dateien in
  beschreibbaren Ordnern den Knopf `Bearbeiten` (nicht bei gekuerzten
  Vorschauen). `Speichern` oder Strg+S schreibt erst in eine Temp-Datei und
  benennt sie dann um, sodass ein Fehler die alte Datei nie beschneidet;
  `Abbrechen` und Esc verwerfen ohne Speichern. Gespeichert wird als
  Benachrichtigung bestaetigt. Test: Modus 12 im Maus-Harness.
- **Update-Pruefung standardmaessig an:** Die taegliche Pruefung nach
  Updates ist wie vorgegeben ab Werk eingeschaltet und prueft nur; Downloads
  und Installation starten weiterhin nur auf ausdruecklichen Klick. Kein
  Pflicht-Update, kein Neustart ohne Nachfrage. Netzwerkdienste, Telemetrie
  und Online-Store bleiben standardmaessig aus. Der Installer-Hinweis nennt
  den neuen Standard.
- **Schnellzugriff im Status-Bereich:** Das Schnellfenster (Klick auf das
  Netz-/Akkusymbol) hat unten die Knoepfe `Netzwerk` und `Einstellungen`,
  die direkt den Netzwerk-Reiter bzw. die Einstellungen oeffnen.
- **Kalender mit Monatsblaettern:** Der Kalender im Uhr-Popup hat `<`, `>`
  und `Heute`, merkt sich das angezeigte Monat und markiert den heutigen Tag
  nur im aktuellen Monat; die Fusszeile zeigt Monat und Jahr.
- **Notizen fragen vor dem Schliessen:** Schliessen eines Fensters mit
  ungespeicherten Aenderungen fragt jetzt `Speichern` / `Verwerfen` /
  `Abbrechen`, statt die Eingabe still zu verlieren. Speichern schreibt und
  schliesst, Verwerfen schliesst ohne Speichern, Abbrechen bleibt im Text.
- **Taskleisten-Menue:** Der dritte Eintrag im Kontextmenue der freien
  Taskleiste ist jetzt `Startmenue anpassen` und oeffnet das Startmenue im
  Anpassen-Modus statt eines toten Endes; `Hilfe` nennt die Druck-Taste.
- **Doku und Tests:** `docs/TESTING.md` beschreibt den neuen Maus-Modus 12,
  den QEMU-Screenshot-Schritt und die Standardaenderung; `docs/WINDOWS11.md`
  fuehrt Punkt 3 und 5 mit der neuen Update-Pruefung; `README.md`,
  `docs/PLAN.md` und die Versionsdatei sind auf beta.21 gezogen.

# ValeOS 0.1.0-beta.20

Zwanzigster Stand der Beta-Reihe. Dieses Release ist ein Pre-Release. Es
enthaelt die ISO fuer Neuinstallationen sowie fuenf signierte Update-Pakete
fuer bestehende Systeme:

- `valeos-0.1.0-beta.20-amd64.iso` und `.sha256` (Neuinstallation)
- `valeos-0.1.0-beta.20-security.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.20-performance.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.20-qol.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.20-driver.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.20-system.vpkg`, `.sha256` und `.sig`
- `TESTING.md`

## Neu in 0.1.0-beta.20 (die restlichen fuenf Win11-Punkte)

- **Datei-Explorer (Punkt 12):** Bis zu vier Tabs pro Dateifenster mit
  eigenem Pfad und Verlauf ("+ Tab", Wechseln, Schliessen), "Pfad kopieren",
  Zurueck/Vorwaerts sowie eine Spalte fuer Rechte und Besitzer. Der Dialog
  "Rechte" aendert `chmod` (oktal) und `chown` (Benutzer/Gruppe als Name oder
  ID) und meldet Fehler klar im Dialog und als Benachrichtigung.
- **Programm-Update-Rollback (Punkt 14):** Bei jedem App-Update sichert der
  Store die vorherige Version. In "Installiert" erscheint
  "Auf vorherige Version zurueck"; ein Klick stellt die alte Programmversion
  wieder her. Nutzerdaten unter `/home` und zusaetzliche Dateien im
  App-Ordner bleiben erhalten.
- **Lokale Update-Quelle (Punkt 15):** Im Updates-Fenster lassen sich ein
  Ordner oder ein USB-Stick mit `.vpkg`-Dateien scannen ("Ordner scannen",
  "USB-Stick") und Pakete ohne Netzwerk installieren. Signatur, `key_id` und
  Manifest werden geprueft; installiert wird nur auf ausdruecklichen Klick.
- **Shell-Apps deinstallieren (Punkt 16):** Jede der elf mitgelieferten
  Shell-Apps laesst sich im Startmenue unter "Anpassen" einzeln entfernen
  und mit "Wiederherstellen" zurueckholen. Entfernte Apps verschwinden aus
  Start, Suche und Zuletzt-Benutzt; Shell und Wiederherstellungsliste bleiben
  immer bedienbar. Zustand in `/etc/valeos/start.conf` (`removed=`).
- **Alt-Hardware-Referenz (Punkt 6):** `tests/qemu-measure.sh` misst in QEMU
  mit 2 GB RAM und 20-GB-Platte Bootzeit, RAM im Leerlauf und die
  Reaktionszeit der Taskleiste; die ehrlichen TCG-Referenzwerte und der klar
  benannte offene Rest (echte Alt-Hardware) stehen in `docs/TESTING.md`.
- **Doku:** `docs/WINDOWS11.md` fuehrt alle 16 Punkte als erfuellt; offen
  bleibt nur die Messung auf echter Alt-Hardware.

# ValeOS 0.1.0-beta.19

Neunzehnter Stand der Beta-Reihe. Dieses Release ist ein Pre-Release. Es
enthaelt die ISO fuer Neuinstallationen sowie fuenf signierte Update-Pakete
fuer bestehende Systeme:

- `valeos-0.1.0-beta.19-amd64.iso` und `.sha256` (Neuinstallation)
- `valeos-0.1.0-beta.19-security.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.19-performance.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.19-qol.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.19-driver.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.19-system.vpkg`, `.sha256` und `.sig`
- `TESTING.md`

## Neu in 0.1.0-beta.19 (Windows-11-Vergleich)

- **Kein Login-Zwang (Punkt 1):** Das Anmeldepasswort im Installer ist
  optional; leer lassen heisst kein Login. `valeos-install.sh` und `valeosd`
  akzeptieren ein leeres Passwort und entfernen dann `login.conf`. Ohne
  Passwort entsperrt der Sperrbildschirm mit Enter bzw. Klick auf Anmelden;
  in `Einstellungen > Konto` entfernt `Passwort entfernen (ohne Login)` den
  Hash.
- **Datenschutz-Opt-in (Punkte 2/5):** Auto-Update-Pruefung,
  Netzwerk-/Zeitdienste, Telemetrie und Online-Store sind standardmaessig aus.
  Jeder Kontakt braucht einen ausdruecklichen Haken im Installer oder in den
  Einstellungen; ohne Haken startet kein automatischer Abruf. Der
  App-Store-Platzhalter nennt keine Empfehlungen mehr.
- **Taskleiste (Punkt 7):** In `Einstellungen > Ton & Leiste` lassen sich
  Start, Status, Glocke und Uhr einzeln ein-/ausblenden und ein
  Auto-Ausblenden mit schmaler Einstiegskante aktivieren; die Leiste kommt
  per Klick auf die Kante fuer fuenf Sekunden zurueck.
- **Startmenue anpassen (Punkt 8):** `Anpassen` im Startmenue oeffnet eine
  Liste mit `Hoch`/`Runter` fuer die Reihenfolge und `Ausblenden`/`Anheften`
  fuer jedes Programm; `Standard` setzt alles zurueck. Gespeichert wird in
  `/etc/valeos/start.conf` (Schluessel `order=` und `hidden=`); ausgeblendete
  Programme bleiben ueber die Suche erreichbar.
- **Dateisuche in Start (Punkt 9):** Die Start-Suche findet zusaetzlich
  Dateien im Home-Bereich (bis zu 3000 Eintraege, Tiefe 5) und oeffnet einen
  Dateitreffer direkt im Dateien-Fenster.
- **Einstellungen durchsuchen (Punkt 10):** Das Suchfeld oben in den
  Einstellungen filtert Reiter und Schalter im Klartext und springt per Klick
  zur passenden Seite; keine versteckten Optionen.
- **Einstellungen bleiben bei Updates (Punkt 13):** Der Update-Test prueft
  jetzt ausdruecklich, dass `/etc/valeos/settings.conf` und Home-Daten bei
  Live- und Systempaketen unveraendert bleiben.
- **Audit und Roadmap:** `docs/WINDOWS11.md` listet alle 16 Punkte mit Stand,
  Umsetzung und Roadmap (Datei-Tabs/Rechte, Programm-Rollback, lokale
  System-Update-Quelle in der Oberflaeche, sichere Shell-App-Deinstallation,
  echte Alt-Hardware-Messung).

# ValeOS 0.1.0-beta.18

Achtzehnter Stand der Beta-Reihe. Dieses Release ist ein Pre-Release. Es
enthaelt die ISO fuer Neuinstallationen sowie fuenf signierte Update-Pakete
fuer bestehende Systeme:

- `valeos-0.1.0-beta.18-amd64.iso` und `.sha256` (Neuinstallation)
- `valeos-0.1.0-beta.18-security.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.18-performance.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.18-qol.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.18-driver.vpkg`, `.sha256` und `.sig`
- `valeos-0.1.0-beta.18-system.vpkg`, `.sha256` und `.sig`
- `TESTING.md`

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
- **Mehrere Quellen:** `/etc/valeos/store.conf` (bzw. `VALEOS_STORE_CONFIG`)
  nimmt beliebig viele `source=`-Zeilen auf (lokale Verzeichnisse, `file://`,
  `http(s)` nur mit Datenschutz-Schalter `App-Store`); ohne Datei gilt
  `/usr/share/valeos/store`, `VALEOS_STORE_SOURCE` setzt eine einzelne
  Quelle. Im Store lassen sich Quellen hinzufuegen, entfernen und einzeln
  aktualisieren. Jede Quelle hat einen eigenen Status; eine kaputte Quelle
  zeigt `Fehler: ...` und die anderen Quellen laden weiter. Der Index wird
  pro Quelle gelesen und zusammengefuehrt (je Kennung gewinnt die hoechste
  Version).
- **Store in den Einstellungen:** neunter Reiter `Store` mit Quellenverwaltung,
  Suche nach Name (`Suchen`/`Leeren`), einer Kategorie-Zeile (`Alle` plus
  Kategorien aus dem Index), verfuegbaren Programmen (Icon, Name, Version,
  Kategorie, Beschreibung, Abhaengigkeit, `Installieren`) und installierten
  Programmen (`Entfernen`). Downloads laufen im Hintergrund (`curl`,
  LVGL-Timer, `waitpid(WNOHANG)`), die Oberflaeche bleibt bedienbar. Die
  Kachel `App-Store` auf der Startseite springt in den Bereich.
- **Programme starten:** Ein Klick auf ein installiertes Programm im
  Store-Reiter oder in der Liste `Installierte Programme` im Startmenue
  startet die Datei aus `entry` (doppelter `fork`, `setsid`, `exec`). Fehlt
  die Datei oder ist sie nicht ausfuehrbar, erscheint eine klare Meldung
  (`Programmdatei fehlt: ...` / `Programmdatei ist nicht ausfuehrbar: ...`)
  im Store und im Protokoll.
- **Programm-Updates:** Der Store vergleicht die installierte Version mit dem
  Index und zeigt bei neueren Versionen `Update` samt `Update von <alt>`.
  Ein Klick installiert das neue Paket mit denselben Pruefungen wie eine
  Neuinstallation (SHA-256, Ed25519-Signatur, `key_id`, Manifest,
  Abhaengigkeiten). Die Dateien werden nur ueberlagert; Nutzerdaten in der
  App und unter `/home` bleiben erhalten. Kein Pflicht-Update, kein
  automatischer Download; gleiche oder aeltere Versionen werden abgelehnt.
- **Kategorien im Index:** Manifestfeld `category` und zehnte Spalte in
  `APP`-Zeilen (`...\tdepends\tcategory`); alte Index-Zeilen mit neun Feldern
  bleiben lesbar. Testprogramme: `basis`/`System`, `notizen`/`Buero`,
  `rechner`/`Werkzeuge`. `tools/build-store-packages.sh` baut zusaetzlich mit
  dem Set `updates` neuere Fassungen (`basis` 1.1.0, `notizen` 1.1.0,
  `rechner` 1.3.0) fuer Update-Tests.
- **Lokaler Test-Store im ISO:** `tools/build-store-packages.sh` baut drei
  signierte Testprogramme (`basis` 1.0.0, `notizen` 1.0.0 mit
  `depends=basis>=1.0.0`, `rechner` 1.2.0) mit dem Release-Schluessel nach
  `/usr/share/valeos/store`; `/etc/valeos/store.conf` zeigt dorthin. Kein
  Flatpak-Zwang, Flatpak/Flathub ist nicht Teil dieser Runde.
- **Tests:** `tests/test_store.sh` mit `tests/test_store.c` (Bau, Signatur,
  `key_id`, Pfadschutz, Installation, Abhaengigkeiten, Entfernen,
  Quellen-Konfiguration, Zusammenfuehren, Filter, Update mit erhaltenen
  Nutzerdaten, Startpruefung und Fehlerfaelle), neue Store-Pruefungen in
  `tests/test_ui_logic.c`, Modus 10 im Maus-Harness
  (`tests/host_ui_mouse_parts/part_06.inc`: kaputte Quelle, Kategorie, Suche,
  Installation, Startfehler, Start, Quelle hinzufuegen, Update, Startmenue,
  Einzelaktualisierung, Quelle entfernen) und ein Store-Check im
  QEMU-Live-Lauf; der Workflow prueft zusaetzlich Index, Pruefsummen,
  Signaturen, `key_id`, Kategorien und Manifeste der Store-Pakete.
- **Doku:** `docs/STORE.md` neu geschrieben, `docs/ARCHITECTURE.md`,
  `docs/UPDATES.md`, `docs/TESTING.md` und `README.md` nachgezogen.
- **Offen:** Flatpak/Flathub als zweite Quelle, Sandbox/Portale,
  Fortschritts- und Groessenanzeige, Signaturrotation fuer den Store,
  automatische Update-Pruefung (bleibt bewusst manuell).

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
