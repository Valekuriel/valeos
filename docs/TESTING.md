# ValeOS testen (0.1.0-beta.15)

Stand: 30.12.2026. Getestet wird headless in QEMU (SeaBIOS und OVMF/UEFI).
Fruehere Testrunden und Einzelheiten stehen in der Git-Historie.

## ISO in einer VM starten (BIOS, empfohlen)

- VM mit 2 GB RAM, 20 GB leerer Platte (RAW/qcow2), ISO als CD/DVD, BIOS/SeaBIOS.
- 5 Sekunden warten oder Enter druecken: "ValeOS 0.1.0-beta.15 starten".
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
- GRUB-Eintrag "ValeOS 0.1.0-beta.15 starten" waehlen.
- Der UEFI-Lauf prueft denselben Ablauf wie BIOS inklusive Screenshots,
  Anmeldung, Installation und Start des installierten Systems.

## Installation und erster Start

1. Kachel "Installieren" oeffnen. "LOESCHEN" waehlen und `LOESCHEN` tippen.
2. Anmeldepasswort eintragen (mindestens `password_min_length` aus
   `/usr/lib/valeos/security-policy.conf`, Standard 4 Zeichen, hoechstens 64,
   ohne Leerzeichen) und "LOESCHEN & INSTALLIEREN" starten.
3. Nach der Erfolgsseite "Neu starten" klicken und die ISO entfernen.
4. Das installierte System zeigt den Anmeldebildschirm. Das Installer-Passwort
   entsperrt den Desktop; Tastatur und Maus arbeiten sofort.

## Updates (0.1.0-beta.15)

- Das Fenster `Updates` oeffnen. Die automatische Pruefung laeuft hoechstens
  einmal pro Tag und nur mit gesetztem Haken. Ohne Zustimmung wird nichts
  heruntergeladen oder installiert.
- Pakete: `security`, `performance`, `qol` und `driver` brauchen keinen
  Neustart; `system` braucht einen Neustart und ist nie vorausgewaehlt.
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
  keinen Rest zurueck. Der oeffentliche Schluessel liegt unter
  `/usr/lib/valeos/keys/valeos-pkg-signing.pub.pem` (Details in
  `keys/README.md`).
- `password_min_length` aus `security-policy.conf` gilt auch in der Shell:
  Installer, Einstellungen `Passwort aendern`, `valeos-passwd` und
  `valeos-install.sh` nutzen dasselbe Minimum; die Shell liest die Datei nach
  jedem Paketabschluss neu.

## Automatische Tests

- **UI-Logik (Host, `-Werror`):**
  `gcc -O2 -Wall -Wextra -Werror -Isrc tests/test_ui_logic.c src/ui_logic.c src/ui_logic_files.c src/ui_update.c src/ui_boot.c src/ui_pkg.c src/ui_pkg_sig.c -o out/test_ui_logic && ./out/test_ui_logic`
  Prueft unter anderem Semver, Feed-Auswertung, Manifest, Pruefsumme,
  Pfadschutz, Pending/Active, Boot-Slot, Commit, Rueckfall, Signaturpruefung
  und die Passwort-Policy (Parser, Minimum, alte 4-Zeichen-Logins).
- **Paketsignatur:** `bash tests/test_pkg_sig.sh` prueft den Ed25519-Verifier
  mit gueltiger, veraenderter, fehlender und falsch signierter Datei.
- **Sicherheitsrichtlinie und Reload:** `bash tests/test_policy.sh` prueft
  den `RELOAD`-Befehl und `SIGHUP` von `valeosd`, die Passwortpruefung mit
  `password_min_length` im `COMMIT`-Befehl, `valeos-passwd` mit Policy 8 und
  die Syntax von `valeos-install.sh`.
- **Maus-Harness:** `bash tests/test_mouse_host.sh` schickt echte
  Zeigerereignisse durch LVGL und prueft Fenster, Dateien, Einstellungen,
  Updates und den Boot-Testordner, einschliesslich der Bestaetigung von
  `Jetzt neu starten` und des Commits; nach Live-Paketen prueft er auch den
  `RELOAD`-Aufruf an den Daemon, das Neuladen von `password_min_length` in der
  Shell und die Ablehnung eines Pakets mit ungueltiger Signatur.
- **Paketbau:** `bash tests/test_update_packages.sh` baut alle fuenf `.vpkg`
  mit `.sha256` und `.sig`, prueft Manifest, Typen, Neustartregeln,
  Pfadschutz, gueltige und manipulierte Signaturen sowie den oeffentlichen
  Schluessel im Systempaket.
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

## Was nicht geprueft ist

- Start einer echten Windows-Installation (nur Erkennung und Schutz).
- LUKS (ValeOS hat keine LUKS-Verschluesselung), RAID/LVM.
- Aufwachen aus Suspend (kein Suspend-Pfad vorhanden).
- Echte schwache 32-Bit-Hardware; Messungen laufen auf dem Host und in QEMU
  mit TCG.
- Das Live-Standardpasswort `valeos` ist dokumentiert und kein Schutz des
  Live-Systems.
