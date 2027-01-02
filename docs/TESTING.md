# ValeOS testen (0.1.0-beta.23)

Stand: 02.01.2027. Getestet wird headless in QEMU (SeaBIOS und OVMF/UEFI).
Neu in 0.1.0-beta.23: `Neue Datei` in Dateien (Aktionsleiste und leeres
Kontextmenue, freier Namensvorschlag, Enter, vorhandener Name wird
abgelehnt) und Titelsuche in Notizen (Strg+F, Gross/Klein und Umlaute,
Enter oeffnet ersten Treffer, `Keine Treffer`). Geprueft in
`tests/test_ui_logic_075.inc` (Namensvorschlag, Umlautsuche) und im
Maus-Harness Modus 14. QEMU laeuft BIOS und UEFI jetzt nacheinander
(`max-parallel: 1`). Neu in 0.1.0-beta.22: Rechnen in der Start-Suche
(`12*7`, `(2+3)^2`, `1,5+2,25`, `200*10%`; Enter kopiert das Ergebnis) und
Text-Zwischenablage Strg+C/Strg+X/Strg+V in Textfeldern ausser
Passwortfeldern. Geprueft in `tests/test_ui_logic_074.inc` (Rechner, Ablage,
UTF-8-Schnitt) und im Maus-Harness Modus 13. Neu in 0.1.0-beta.21: Bildschirmfoto per Druck-Taste (PPM in `~/Bilder`,
Benachrichtigung mit Pfad) und Text-Editor im Dateien-Betrachter
(`Bearbeiten`, `Speichern`/Strg+S atomar, `Abbrechen`/Esc); dazu
Update-Pruefung ab Werk an (nur Pruefung, Installation nur auf Klick),
Schnellzugriffe `Netzwerk`/`Einstellungen` im Status-Popup,
Kalender-Monatsblaetter, Rueckfrage beim Schliessen ungespeicherter Notizen
und `Startmenue anpassen` im Taskleisten-Menue. Geprueft in
`tests/test_ui_logic_073.inc` (Update-Standard, Monatsrechnung,
Bildschirmfoto-Name, Farbumwandlung 16/24/32 Bit), im Maus-Harness Modus 12
und im QEMU-Live-Lauf (Druck-Taste, Serienlog `valeos: screenshot ok=1`).

Neu in 0.1.0-beta.20: die restlichen fuenf Windows-11-Punkte: Datei-Explorer
mit Tabs, Pfad kopieren und Rechte/Besitzer (12), Programm-Update-Rollback
mit erhaltenen Nutzerdaten (14), lokale Update-Quelle fuer Ordner und
USB-Stick (15), Shell-Apps einzeln entfernen und wiederherstellen (16) und
die QEMU-Referenzmessung mit 2 GB RAM / 20 GB Platte (6). Audit und offener
Rest stehen in `docs/WINDOWS11.md`; die frueheren Beta-Funktionen (Store,
Netzwerk, Updates, Login-Opt-in) bleiben unten beschrieben. Fruehere
Testrunden und Einzelheiten stehen in der Git-Historie.

## Referenzmessung Alt-Hardware-Ersatz (QEMU, 2 GB RAM / 20 GB Platte)

Methode (Punkt 6, verbindlich fuer 0.1.0-beta.20): `tests/qemu-measure.sh`
startet ein frisches Live-ISO in QEMU mit `-m 2048`, einer leeren 20-GB-Qcow2-
Platte, Softwareemulation (TCG, `tcg,thread=multi`, keine
Hardwarebeschleunigung) und 4 virtuellen CPUs in der CI (`QEMU_SMP=4`;
Skriptstandard ist 2). Gemessen werden:

- **Bootzeit:** Wanduhr vom QEMU-Start bis zur Serial-Marke
  `valeos: starting shell` und zusaetzlich die Kernel-Uptime an dieser Marke.
- **RAM im Leerlauf:** `/proc/meminfo` (`MemTotal`, `MemAvailable`) sowie
  Shell-RSS aus dem Gast-Protokoll 10 s nach dem Start, ohne geoeffnete
  Fenster.
- **Reaktionszeit Taskleiste:** ein echter Zeigerklick auf den Start-Knopf
  (`48,776`); die Shell misst die Zeit vom Klick-Callback bis zum fertigen
  Neuzeichnen des Startmenues (`lv_refr_now`) und schreibt
  `valeos: measure taskbar_start_ms=...` ins Serial-Log.

Messwerte aus dem QEMU-Lauf 53020451514 (31.12.2026, BIOS, TCG,
`out/measure/summary.txt`):

| Messgroesse | Wert |
| --- | ---: |
| Bootzeit Wanduhr bis Shell | 38,2 s (38.215 ms) |
| Kernel-Uptime bei `starting shell` | 25,49 s |
| Shell-Setup (`ready setup_ms`) | 138 ms |
| RAM im Leerlauf (verfuegbar von gesamt) | 1.802.516 KiB verfuegbar von 2.018.924 KiB (ca. 1,72 GiB frei, 114 MiB belegt) |
| Shell-RSS nach 10 s | 7.056 KiB (ca. 6,9 MiB) |
| Taskleiste Startmenue (Klick bis fertig gezeichnet) | 8 ms |

**Offener Rest:** Das ist eine ehrliche QEMU-TCG-Referenz, keine Messung auf
echter Alt-Hardware. Ein reales Geraet (z. B. Dual-Core x86-64, 2-4 GB RAM,
SATA oder USB-Speicher) stand im Projekt nicht zur Verfuegung. Die Werte
sind daher eine Vergleichsbasis und keine Zusage fuer jede alte Maschine;
TCG ist typischerweise deutlich langsamer als echte CPU-Hardware.

## ISO in einer VM starten (BIOS, empfohlen)

- VM mit 2 GB RAM, 20 GB leerer Platte (RAW/qcow2), ISO als CD/DVD, BIOS/SeaBIOS.
- 5 Sekunden warten oder Enter druecken: "ValeOS 0.1.0-beta.19 starten".
- Nach dem Start erscheint der **Anmeldebildschirm**. Im Live-System ist das
  dokumentierte Standardpasswort `valeos`; das installierte System nutzt das
  im Installer gewaehlte Passwort. Passwort tippen, Enter. Esc und Klick auf
  den Hintergrund heben die Sperre nicht auf.
- Danach erscheint der Desktop: duenne Statusleiste oben, Leiste unten
  (Start, Fensterschaltflaechen, Netzstatus, Uhr), Startmenue links mit
  Gruppen, Suche, acht Kacheln und Neu starten/Ausschalten. Der Mauszeiger
  ist als Pfeil sichtbar und folgt der Maus.

## In einer VM starten (UEFI)

- OVMF/UEFI ohne Secure Boot, ISO als CD/DVD.
- Grafikkarte: `-device bochs-display` (UEFI) bzw. `-device VGA` (BIOS).
  Beide nutzen den linearen Framebuffer mit 1280x800, 32 bpp.
- GRUB-Eintrag "ValeOS 0.1.0-beta.19 starten" waehlen.
- Der UEFI-Lauf prueft denselben Ablauf wie BIOS inklusive Screenshots,
  Anmeldung, Installation und Start des installierten Systems.

## Installation und erster Start

1. Kachel "Installieren" oeffnen. "LOESCHEN" waehlen und `LOESCHEN` tippen.
2. Anmeldepasswort eintragen (optional; leer = kein Login) oder auf
   "LOESCHEN & INSTALLIEREN" starten. Ein Passwort braucht mindestens
   `password_min_length` Zeichen aus
   `/usr/lib/valeos/security-policy.conf` (Standard 4, hoechstens 64, ohne
   Leerzeichen).
3. Nach der Erfolgsseite "Neu starten" klicken und die ISO entfernen.
4. Mit Passwort zeigt das installierte System den Anmeldebildschirm; das
   Installer-Passwort entsperrt den Desktop. Ohne Passwort (leer) gibt es
   keinen Login-Zwang: der Sperrbildschirm entsperrt mit Enter bzw. Anmelden,
   und in `Einstellungen > Konto` entfernt `Passwort entfernen (ohne Login)`
   den Hash. Tastatur und Maus arbeiten sofort.

## Updates (0.1.0-beta.20)

- Das Fenster `Updates` oeffnen. Die automatische Pruefung ist standardmaessig
  aus (Opt-in ueber `Auto: Aus`), laeuft nur mit gesetztem Haken hoechstens
  einmal pro Tag; `Check now` prueft immer manuell. Ohne Zustimmung wird
  nichts heruntergeladen oder installiert. Ebenfalls standardmaessig aus:
  Telemetrie, Netzwerk-/Zeitdienste und Online-Store (`Datenschutz` im
  Installer bzw. `Einstellungen > Ton & Leiste`).
- Pakete: `security`, `performance`, `qol` und `driver` brauchen keinen
  Neustart; `system` braucht einen Neustart und ist nie vorausgewaehlt.
- **Lokale Quelle (Punkt 15):** Im Updates-Fenster unter `Lokale Quelle`
  `Ordner scannen` waehlen (oder `USB-Stick`, erkennt eingehaengte
  Wechselmedien unter `/media` und `/run/media`) und einen Ordner mit
  `.vpkg`-Dateien und `.vpkg.sig` angeben. Die Liste zeigt Paket, Version und
  Typ ohne jeden Netzzugriff; `Installieren` prueft Pruefsumme, Ed25519-
  Signatur, `key_id` und Manifest und installiert erst auf Klick. Fehler wie
  fehlende Signatur oder falsche Pruefsumme erscheinen klar in der Liste.
- **Neustart-Knopf:** Ein Systempaket installieren, dann `Jetzt neu starten`
  klicken. Die Rueckfrage `Jetzt neu starten?` erscheint; `Neu starten`
  loest den Neustart aus. Ein Stromaus/-ein ist nicht noetig.
- **Paketstatus:** Nach dem Neustart steht `system` in
  `/var/lib/valeos/updates/packages.conf` noch auf `pending`, auch wenn der
  Start-Marker `/boot/valeos/boot.ok` geschrieben wurde. Erst der naechste
  Start mit `committed` setzt den Status auf `active`.
- **Rueckfall:** Fehlt der Start-Marker beim naechsten Start, startet ValeOS
  den alten Slot. Dateien werden aus der Sicherung wiederhergestellt, neue
  Dateien entfernt, der Status wird `rolled_back` und das Fenster zeigt
  `Rueckfall` statt `aktiv`. Die alte Version bleibt aktiv.
- **Nutzerdaten:** `/home/valeos/...` bleibt in allen Faellen unveraendert.
  Die Pakete enthalten keine Pfade unter `home`, `etc/valeos` oder
  `var/lib/valeos`.
- Pruefsumme, Ed25519-Signatur (`.vpkg.sig`) und Manifest werden vor der
  Installation geprueft; ein Paket mit falscher Pruefsumme, fehlender oder
  ungueltiger Signatur wird mit klarer Meldung abgelehnt. Ein Abbruch laesst
  keinen Rest zurueck. Der Updater prueft gegen alle Schluessel
  `/usr/lib/valeos/keys/*.pub.pem` und prueft die `key_id` im Manifest gegen
  den verwendeten Schluessel; waehrend einer Rotation sind alter und neuer
  Schluessel parallel gueltig, nach dem Entfernen des alten werden alte
  Pakete abgelehnt (Details in `keys/README.md`).
- `password_min_length` aus `security-policy.conf` gilt auch in der Shell:
  Installer, Einstellungen `Passwort aendern`, `valeos-passwd` und
  `valeos-install.sh` nutzen dasselbe Minimum; die Shell liest die Datei nach
  jedem Paketabschluss neu.

## Schluesselrotation

- Alle oeffentlichen Schluessel `keys/*.pub.pem` sind gueltig. Jedes Paket
  traegt die `key_id` (SHA-256-Fingerabdruck des oeffentlichen Schluessels)
  im Manifest; der Updater probiert die Signatur gegen jeden Schluessel und
  prueft die Bindung zur `key_id` (`keys/README.md`).
- Fuer eine Rotation den neuen Schluessel neben den alten in `keys/` legen,
  neue Pakete mit dem neuen Schluessel signieren und ausliefern. Alte Pakete
  bleiben mit dem alten Schluessel gueltig. Danach den alten Schluessel
  entfernen; Pakete, die nur mit ihm signiert sind, werden abgelehnt.
- Automatische Pruefung: `tests/test_pkg_sig.sh` und
  `tests/test_update_packages.sh` (zwei parallel gueltige Schluessel,
  Key-ID-Bindung, Ablehnung nach Entfernen des alten Schluessels, alle
  oeffentlichen Schluessel im Systempaket und im ISO).

## Netzwerk (Einstellungen > Netzwerk)

- Der achte Reiter `Netzwerk` oeffnet den Netzwerkbereich. Ohne WLAN-Modul
  erscheint `Kein WLAN-Modul gefunden.`; der Bereich bleibt bedienbar.
- `Scannen` sucht WLAN-Netze im Hintergrund (`valeos-network.sh scan` mit
  `iw`). Gefundene Netze zeigen Signal und Zustand; `WLAN an`/`WLAN aus`
  schaltet das Funkmodul, `Vergessen` entfernt ein gespeichertes Netz
  (`/etc/valeos/wpa_supplicant.conf`).
- Klick auf ein gesichertes Netz oeffnet den Passwortdialog. Das Passwort
  wird ueber stdin an `valeos-network.sh connect` gegeben; das Skript schreibt
  die WLAN-Konfiguration (Modus 0600), startet `wpa_supplicant` und holt per
  `udhcpc` eine Adresse. Falsches Passwort, zu kurzes Passwort, fehlendes
  Modul, ausgeschaltetes WLAN und DHCP-Fehler erscheinen als klare Meldung.
- Die LAN-Karte zeigt Verbindungsart (Kabel, DHCP/Statisch) und IP-Adresse.
  Die Statusleiste oben wird ohne blockierende Abfrage aus dem Hintergrund-
  Snapshot aktualisiert.

## Store (Einstellungen > Store)

- Der neunte Reiter `Store` zeigt Quellenverwaltung, Suche (`Suchen`/`Leeren`),
  die Kategorie-Zeile (`Alle` plus Kategorien), verfuegbare Programme aus
  allen Quellen (`<quelle>/store.idx`, mit Icon, Name, Version, Kategorie,
  Beschreibung, Abhaengigkeit) und die installierten Programme. Quellen
  stehen als `source=...`-Zeilen in `/etc/valeos/store.conf` (oder
  `VALEOS_STORE_CONFIG`); `VALEOS_STORE_SOURCE` setzt eine feste
  Einzelquelle. Hinzufuegen, Entfernen und einzelne Aktualisierung sind im
  Reiter moeglich; eine kaputte Quelle zeigt `Fehler: ...`, die anderen
  laden weiter. `Alle aktualisieren` liest alle Quellen neu.
- `Installieren` prueft zuerst die Abhaengigkeiten (z. B. braucht `notizen`
  `basis>=1.0.0` und wird ohne `basis` mit `Abhaengigkeit fehlt:`
  abgelehnt), laedt dann Paket, Pruefsumme und Signatur im Hintergrund und
  prueft SHA-256, Ed25519-Signatur, `key_id` und Manifest vor dem Entpacken.
  Die Dateien landen unter `/usr/share/valeos/apps/<id>/`, der Zustand unter
  `/var/lib/valeos/store/installed.conf`, das Icon unter
  `/var/lib/valeos/store/icons/<id>.ppm`.
- Programm-Updates: Bietet der Index eine hoehere Version als die
  installierte, erscheint `Update` (mit `Update von <alt>`). Der Klick
  installiert wie ein Paket (Signatur, Abhaengigkeiten) und ueberlagert die
  Dateien; Nutzerdaten in der App und unter `/home` bleiben erhalten. Kein
  Pflicht-Update, gleiche/aeltere Versionen werden abgelehnt.
- **Rollback (Punkt 14):** Vor jedem App-Update sichert der Store die
  vorherige Version unter `/var/lib/valeos/store/rollback/<id>/` (`files/`,
  `meta`, `icon.ppm`). In `Installiert` erscheint `Auf vorherige Version
  zurueck`; ein Klick stellt die alte Programmversion wieder her. Dateien
  der alten Version werden ueberlagert, zusaetzliche Nutzerdateien im
  App-Ordner und `/home` bleiben erhalten; danach ist wieder ein Update
  moeglich (eine Rollback-Stufe pro Programm).
- Starten: Klick auf die installierte Zeile im Store oder auf den Eintrag
  `Installierte Programme` im Startmenue startet `entry`. Fehlt die Datei
  oder fehlt das Ausfuehrungsrecht, erscheint eine klare Meldung. Das
  Protokoll enthaelt `valeos: store launch ... ok=1` bzw. `ok=0`.
- `Entfernen` lehnt ab, solange ein anderes installiertes Programm das Paket
  braucht (`Programm wird benoetigt von: ...`).
- Das ISO enthaelt drei signierte Testpakete unter `/usr/share/valeos/store`
  (`basis` 1.0.0/`System`, `notizen` 1.0.0/`Buero`, `rechner`
  1.2.0/`Werkzeuge`). Fuer Update-Tests baut `tools/build-store-packages.sh`
  mit dem Set `updates` die Fassungen 1.1.0, 1.1.0 und 1.3.0.

## Automatische Tests

- **UI-Logik (Host, `-Werror`):**
  `gcc -O2 -Wall -Wextra -Werror -Isrc tests/test_ui_logic.c src/ui_logic.c src/ui_logic_files.c src/ui_update.c src/ui_boot.c src/ui_pkg.c src/ui_pkg_sig.c src/ui_store.c -o out/test_ui_logic && ./out/test_ui_logic`
  Prueft unter anderem Semver, Feed-Auswertung, Manifest, Pruefsumme,
  Pfadschutz, Pending/Active, Boot-Slot, Commit, Rueckfall, Signaturpruefung
  und die Passwort-Policy (Parser, Minimum, alte 4-Zeichen-Logins) sowie das
  Netzwerkprotokoll (`ui_net_*`: Status/Scan, gespeicherte Netze, Fehlertexte,
  LAN/WLAN-Zeilen, Passwortpruefung, Statusabbildung) und die Store-Logik
  (`ui_store_*`: Manifest, Index, Kennungen, Abhaengigkeiten, installierte
  Liste).
- **Store-Pakete und -Logik:** `bash tests/test_store.sh` baut mit einem
  temporaeren Schluessel die Testpakete (`tools/build-store-packages.sh`,
  Basis- und Update-Set), prueft Index mit Kategorie, Manifest, Icon,
  Pfadschutz, Signatur und `key_id`, installiert und entfernt Programme,
  prueft Abhaengigkeiten (Installieren und Entfernen), falsche Pruefsumme,
  falsche Signatur/`key_id`, unerlaubte Pfade und unpassende Version sowie
  Mehrquellen-Konfiguration, Zusammenfuehren, Suche/Kategorie, Update mit
  erhaltenen Nutzerdaten (App-Ordner und `/home`) und Startpruefung; der
  C-Test `tests/test_store.c` fuehrt alles durch.
- **Maus-Harness:** `bash tests/test_mouse_host.sh` schickt echte
  Zeigerereignisse durch LVGL und prueft Fenster, Dateien, Einstellungen,
  Updates und den Boot-Testordner, einschliesslich der Bestaetigung von
  `Jetzt neu starten` und des Commits; nach Live-Paketen prueft er auch den
  `RELOAD`-Aufruf an den Daemon, das Neuladen von `password_min_length` in der
  Shell und die Ablehnung eines Pakets mit ungueltiger Signatur. Modus 4
  prueft zusaetzlich den Netzwerkbereich mit `tests/fake_network.sh`:
  Tabwechsel, Scan-Liste, LAN-Karte mit IP/DHCP, falsches und richtiges
  Passwort, Hintergrundjob, Verbinden, Vergessen, WLAN aus/an und fehlendes
  WLAN-Modul. Modus 10 prueft den Store in den Einstellungen mit zwei
  konfigurierten Quellen, davon eine absichtlich kaputt
  (`VALEOS_STORE_CONFIG`): neun Reiter, Zusammenfuehren mit Fehlerzeile,
  Kategorie-Filter, Namenssuche mit `Suchen`/`Leeren`, abgelehnte
  Abhaengigkeit, Installation von `basis` samt Icon und Zustandsdatei,
  Startfehler (nicht ausfuehrbar, fehlende Datei) und Start per Klick,
  Hinzufuegen der Update-Quelle ueber die Oberflaeche, Update auf 1.1.0 mit
  erhaltenen Nutzerdaten, Start aus der Startmenue-Liste,
  Einzelaktualisierung der reparierten Quelle und Entfernen einer Quelle.
  Modus 11 prueft die Runden beta.19/beta.20: Startmenue-Anpassung
  (Hoch/Runter, Ausblenden, Standard, `start.conf`), Einstellungen-Suche,
  Passwort entfernen ohne Login, Taskleisten-Symbole und Auto-Ausblenden mit
  Einstiegskante, Dateisuche in Start mit Oeffnen im Dateien-Fenster, leeres
  Installer-Passwort sowie Shell-Apps einzeln entfernen und wiederherstellen
  (Punkt 16: verschwindet aus Start/Suche/Zuletzt, Shell bleibt bedienbar,
  `removed=` in `start.conf`). Modus 12 prueft die Runde beta.21: Update-
  Pruefung und Kanal ab Werk an, Schnellzugriffe `Netzwerk` und
  `Einstellungen` im Status-Popup, Kalender mit `>`/`<`/`Heute`, dritter
  Eintrag `Startmenue anpassen` im freien Taskleisten-Menue, Bildschirmfoto
  per Druck-Taste (PPM-Groesse und Kopf, Benachrichtigung) samt Desktop-
  Menueeintrag, Rueckfrage beim Schliessen ungespeicherter Notizen
  (`Abbrechen`, `Verwerfen`, `Speichern` mit Dateipruefung) und den
  Text-Editor in Dateien (`Bearbeiten`, Speichern auf Platte, `Abbrechen`
  verwirft, `Zurueck` in die Liste). Modus 9 prueft zusaetzlich, dass
  `settings.conf` und Home-Daten bei Live- und Systempaketen unveraendert
  bleiben (Punkt 13). Modus 13 prueft die Runde beta.22: Rechenzeile
  `= 84` fuer `12*7` ohne Trefferzaehlung, Enter kopiert `84` und meldet es
  als Toast, Komma-/Klammerausdruecke, unvollstaendige Eingabe ohne
  Rechenzeile, Strg+C/Strg+V/Strg+X im Einstellungen-Suchfeld,
  uebersprungene Passwortfelder sowie `Pfad kopieren` in Dateien. Modus 14
  prueft die Runde beta.23: `Neue Datei` in der Aktionsleiste und im leeren
  Kontextmenue, Vorschlag `Neue Datei 2.txt` bei vorhandener `Neue Datei.txt`,
  Anlegen per Klick und Enter, abgelehnter vorhandener Name ohne
  Ueberschreiben, Notizen-Titelsuche (Filter, Umlaute, Enter oeffnet ersten
  Treffer, Strg+F, `Keine Treffer`, leeren zeigt alle).
- **Paketsignatur und Rotation:** `bash tests/test_pkg_sig.sh` prueft den
  Ed25519-Verifier mit zwei parallel gueltigen Schluesseln, Key-ID-Bindung,
  Ablehnung nach Entfernen des alten Schluessels sowie gueltiger,
  veraenderter, fehlender und falsch signierter Datei.
- **Sicherheitsrichtlinie und Reload:** `bash tests/test_policy.sh` prueft
  den `RELOAD`-Befehl und `SIGHUP` von `valeosd`, die Passwortpruefung mit
  `password_min_length` im `COMMIT`-Befehl, `valeos-passwd` mit Policy 8 und
  die Syntax von `valeos-install.sh`.
- **Netzwerk-Skript:** `bash tests/test_network_script.sh` prueft
  `scripts/valeos-network.sh` mit Fake-Werkzeugen (`iw`, `ip`,
  `wpa_supplicant`, `udhcpc`, `wpa_cli`) und temporaemem sysfs-Baum: Status
  mit LAN-IP, kein WLAN-Modul, Scan mit leerer SSID, Passwortpruefung,
  Verbinden, Speichern, zweites Netz, Vergessen, WLAN aus/an.
- **Paketbau:** `bash tests/test_update_packages.sh` baut alle fuenf `.vpkg`
  mit `.sha256` und `.sig`, prueft Manifest samt `key_id`, Typen,
  Neustartregeln, Pfadschutz, gueltige und manipulierte Signaturen sowie alle
  oeffentlichen Rotationsschluessel im Systempaket.
- **QEMU-Update-Test (headless, BIOS und UEFI):**
  `bash tests/qemu-updates.sh bios` bzw. `bash tests/qemu-updates.sh uefi`.
  Der Lauf installiert die ISO auf eine Platte, startet das installierte
  System, prueft die automatische Pruefung ohne Download, installiert ein
  Systempaket, klickt `Jetzt neu starten` mit Rueckfrage und prueft Marker
  sowie Commit. Danach installiert er ein zweites Systempaket, entfernt den
  Marker vor dem Commit und prueft den automatischen Rueckfall: alter Slot,
  wiederhergestellte Dateien, `rolled_back`, Backup-Kopie und `Rueckfall` in
  der Oberflaeche. `/home/valeos/update-test.txt` wird in jedem Schritt
  geprueft. Screenshots und Logs liegen unter `out/qemu-updates-<modus>/`.

## CI-QEMU-Tests ohne KVM

Die QEMU-Tests im Workflow `.github/workflows/iso.yml` laufen auf dem
github-gehosteten Ubuntu-Runner ohne KVM mit Softwareemulation
(`QEMU_ACCEL=tcg,thread=multi`, `QEMU_SMP=4`, 2 GB RAM). Der Build-Job baut
ISO und Pakete und die zwei signierten Test-Paketstaende (0.2.0-beta.1 und
0.2.0-beta.2) und laedt sie als Artefakt hoch. Der eigene Job `qemu` laeuft
als Matrix fuer BIOS und UEFI parallel und fuehrt pro Modus Smoke-, Install-
und Update-Test mit kurzen Step-Timeouts aus (10, 35 und 45 Minuten; Job 95
Minuten). Die Skripte koennen die virtuellen CPUs und den RAM ueber
`QEMU_SMP` und `QEMU_MEM` anpassen; lokal ist mit `QEMU_ACCEL=kvm` weiterhin
der schnelle Lauf moeglich.

TCG ist deutlich langsamer als KVM. Ein voller Lauf mit `qemu=true` war am
31.12.2026 erfolgreich (Run `52893321811`): Build-Job ca. 3 Minuten, danach
je Modus ca. 51-52 Minuten (Smoke ca. 1 Minute, Install ca. 33 Minuten,
Update ca. 15-16 Minuten). Wenn ein Test auf einem Runner die Step-Grenze
ueberschreitet, ist die Ursache die Softwareemulation (kein `/dev/kvm` auf
dem hosted Runner); dann hilft nur ein laengeres Timeout, ein Runner mit KVM
oder die Aufteilung in weitere Jobs. Die frueheren Parallelsteps im
Build-Job wurden deshalb entfernt: dort liefen alle sechs QEMU-Tests
nacheinander im 150-Minuten-Job und der BIOS-Install-Lauf brach nach ueber
9 Minuten ab.

## Was nicht geprueft ist

- Start einer echten Windows-Installation (nur Erkennung und Schutz).
- LUKS (ValeOS hat keine LUKS-Verschluesselung), RAID/LVM.
- Aufwachen aus Suspend (kein Suspend-Pfad vorhanden).
- Echte schwache 32-Bit-Hardware; Messungen laufen auf dem Host und in QEMU
  mit TCG.
- Das Live-Standardpasswort `valeos` ist dokumentiert und kein Schutz des
  Live-Systems.
