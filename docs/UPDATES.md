# ValeOS Update-Pakete (0.1.0-beta.18)

Updates sind eigene Pakete (`.vpkg`), keine ISO. Die ISO
bleibt nur fuer Neuinstallation. Es gibt keine Pflicht-Updates, keine
Versionssperre und keine automatische Installation: Der Updater prueft auf
Wunsch (oder mit eingeschaltetem Haekchen hoechstens einmal pro Tag) und
installiert nur, was der Nutzer auswaehlt und bestaetigt.

## Regeln

- Jedes Paket ist freiwillig. Nichts wird im Hintergrund eingespielt.
- Nutzerdaten bleiben unberuehrt: `/home`, `/etc/valeos`, `/var/lib/valeos`
  und eigene Dateien sind nie Paketpfade. Systemdateien liegen getrennt
  darunter ( `/usr/...`, beim Systempaket zusaetzlich `/boot/...`).
- Laufende Pakete (Sicherheit, Performance, Quality of Life, Treiber) tragen
  `restart=0`. Sie werden live getauscht und die Oberflaeche neu geladen.
- Nur das Systempaket traegt `restart=1` (Kernel, Initramfs, Boot-relevante
  Dateien). Es zeigt im Fenster klar `Neustart noetig`.
- Jedes Paket traegt Art, Version, Key-ID, Groesse, SHA-256, eine
  Ed25519-Signatur (`.vpkg.sig`), `requires`, `replaces` und die
  Neustart-Kennung.

## Format

`.vpkg` ist ein `tar.zst`-Archiv mit zwei Teilen:

```
manifest                 Schluessel=Wert, ASCII, eine Zeile pro Feld
files/usr/...            Systemdateien (nur usr/ erlaubt)
files/boot/vmlinuz-lts   nur Systempaket: Kernel und Initramfs
files/boot/initramfs.img
```

Manifest (`format=1`):

| Feld | Bedeutung |
| --- | --- |
| `format=1` | Formatversion des Manifests |
| `type` | `security`, `performance`, `qol`, `driver` oder `system` |
| `version` | Paketversion (Semver, z. B. `0.2.0-beta.1`) |
| `key_id` | SHA-256-Fingerabdruck des signierenden oeffentlichen Schluessels (64 Hexzeichen) |
| `size` | Summe der Nutzdateigroessen in Bytes |
| `requires` | Mindestversion des laufenden Systems (Semver) |
| `replaces` | Kennung der ersetzten Fassung, z. B. `qol-0.1.0-beta.14` |
| `restart` | `1` nur fuer `system`, sonst `0` (wird geprueft) |
| `migration` | Migrationsversion, aktuell `1` (hoehere wird abgelehnt) |
| `files` | Anzahl regulaerer Dateien unter `files/` (wird geprueft) |

Der Bau ist deterministisch: sortierte Eintraege, `mtime=1970-01-01`,
Eigentuemer 0:0, `tar --zstd`. Symlinks und Pfade ausserhalb von `usr/`
(und `boot/` nur beim Systempaket) werden beim Installieren abgelehnt.

## Pruefsumme und Signatur

- Jedes Release-Asset `<name>.vpkg` hat ein Nachbarasset `<name>.vpkg.sha256`
  (Zeile `<sha256>  <name>`) und `<name>.vpkg.sig` (64 Byte Ed25519). Der
  Updater laedt die Pruefsumme zuerst, prueft die Archiv-SHA-256 vor dem
  Entpacken und lehnt jedes Paket ohne oder mit falscher Pruefsumme ab, bevor
  eine Datei geaendert wird.
- Zusaetzlich laedt der Updater die Signatur von `<paket-url>.sig` (bei
  GitHub-Release-Assets ist das `<name>.vpkg.sig`) und prueft sie mit
  `openssl pkeyutl -verify` gegen **alle** oeffentlichen Schluessel
  `*.pub.pem` in `/usr/lib/valeos/keys/` (im ISO und im Systempaket; fuer
  Tests via `VALEOS_PKG_PUBKEY`, Verzeichnis oder einzelne Datei). Damit
  koennen waehrend einer Schluesselrotation alter und neuer Schluessel
  parallel gueltig sein. Nach der Signaturpruefung muss die `key_id` im
  Manifest zum verwendeten Schluessel passen; fehlt die Signatur, fehlt der
  passende Schluessel, ist die Signatur ungueltig oder passt die `key_id`
  nicht, wird die Installation mit klarer Meldung abgelehnt, bevor
  `ui_pkg_install` etwas entpackt oder tauscht. Wird der alte oeffentliche
  Schluessel aus `/usr/lib/valeos/keys/` entfernt, werden mit ihm signierte
  Pakete abgelehnt. Schluessel, Fingerabdruck, Secret und die einzelnen
  Rotationsschritte stehen in `keys/README.md`.

## Ablauf beim Installieren

1. Fuer jedes ausgewaehlte Paket: Pruefsumme laden, Paket nach
   `<updates>/package.part` und Signatur nach `<updates>/package.sig` laden,
   SHA-256 pruefen, Ed25519-Signatur pruefen.
2. Manifest lesen und pruefen: Format, Art, Version muss zum Release passen,
   `key_id` muss zur Signatur passen, `requires` gegen die laufende Version,
   `migration`, `restart` passend zur Art, Dateianzahl und erlaubte Pfade.
3. Dateien werden atomar getauscht (`<ziel>.vpkg-new` + `rename`). Vorhandene
   Dateien kommen zuerst nach `<updates>/rollback/<type>-<version>/`; eine
   `paths`-Datei merkt `old <pfad>` und `new <pfad>`.
4. Zustand in `<updates>/packages.conf`:
   `<type> <version> <status> <restart> <backup>` mit Status `active`,
   `pending` oder `rolled_back`.
5. `restart=0`: Status `active`; die Oberflaeche laedt neu
   (`<updates>/reload` protokolliert die Pakete) und schickt `valeosd` den
   Befehl `RELOAD`, damit der Dienst die neue `security-policy.conf` liest.
   Ein Neustart ist nicht noetig.
6. `restart=1`: Status `pending` mit Hinweis `Neustart noetig`. Beim
   naechsten erfolgreichen Start werden `pending`-Pakete `active`
   (`ui_pkg_mark_started`). Schlaegt der Start fehl, stellt
   `ui_pkg_failed_start` alle `pending`-Pakete aus ihrer Sicherung wieder her,
   entfernt neu hinzugekommene Dateien und setzt sie auf `rolled_back`
   (`Rueckfall` im Fenster).

Abgebrochene Downloads loeschen ihre Teildatei; bereits aktive Pakete bleiben
aktiv. Ein Fehler bei einem Paket stoppt die Auswahl und meldet den Grund im
Fenster.

## Paketarten

| Art | Inhalt (Beispiele) | Neustart | Gebaut | Getestet |
| --- | --- | --- | --- | --- |
| `security` | `/usr/lib/valeos/security-policy.conf` | nein | ja | ja (live, falsche Pruefsumme, Rollback) |
| `performance` | `/usr/share/valeos/performance/profile.conf` | nein | ja | ja (Download, Abbruch) |
| `qol` | `/usr/share/valeos/qol/tips.txt` | nein | ja | ja (live, Sicherung) |
| `driver` | `/usr/lib/valeos/drivers/userspace.conf` | nein | ja | ja (Bau, Manifest, Auswahl im Fenster; kein Live-Install im Harness) |
| `system` | Userland-Binaries, ValeOS-Skripte, alle Payloads, oeffentlicher Paketschluessel, `/boot/vmlinuz-lts`, `/boot/initramfs.img` | ja | ja | ja (pending, Neustart-Hinweis, Rollback) |

Der Paketbau (`tools/build-update-packages.sh`) erzeugt im Release-Bau
zusaetzlich zur ISO alle fuenf Pakete, ihre `.sha256`-Dateien und
`.vpkg.sig`-Signaturen unter `out/packages/`. Der Schluessel kommt aus dem
GitHub-Secret `VALEOS_PKG_SIGNING_KEY`; ohne Schluessel bricht der Bau ab.
Der Workflow `.github/workflows/iso.yml` prueft vor dem Release, dass ISO und
alle fuenf `.vpkg` samt `.sha256` und `.sig` vorhanden sind, die Pruefsummen
und Signaturen gegen einen der oeffentlichen Schluessel aus `keys/*.pub.pem`
stimmen, die `key_id` im Manifest zum verwendeten Schluessel passt, Manifeste
(`format`, `type`, `version`, `migration`, `size`, `files`, `restart`)
passen, ISO und Systempaket alle oeffentlichen Schluessel enthalten und kein
Nutzerdatenpfad vorkommt. Danach haengt `gh release create` ISO, Pakete,
Pruefsummen, Signaturen und `TESTING.md` an das Release. Die QEMU-Tests
laufen in einem eigenen Matrix-Job (BIOS/UEFI) mit TCG und kurzen Timeouts;
Einzelheiten in `docs/TESTING.md`.

## Updater-Fenster

- Paketliste mit `[x]`/`[ ]`, Art, Version, Groesse und Hinweis
  `kein Neustart` bzw. `Neustart noetig`; Klick auf eine Zeile waehlt ab oder
  wieder aus. Die Liste traegt den Hinweis `Klick auf eine Zeile waehlt ab
  oder aus`.
- Keine Vorauswahl von Systempaketen: `security`, `performance`, `qol` und
  `driver` sind vorgeschaltet, `system` ist immer abgewaehlt und muss bewusst
  gewaehlt werden.
- Die Liste und die Bestaetigung fuer ein Systempaket sagen klar: Scheitert
  der Start nach dem Neustart, faellt ValeOS automatisch auf die alte Version
  zurueck und stellt die gesicherten Dateien wieder her.
- `Pakete installieren` zeigt eine Bestaetigung mit Anzahl, Groesse und
  Neustart-Hinweis; erst `Installieren` startet die Downloads.
- Statuszeile unter `Installierte Pakete`: `aktiv`, `Neustart noetig` oder
  `Rueckfall`. Bei `pending` erscheint `Jetzt neu starten`.
- Releases, die nur eine ISO enthielten, zeigen einen Hinweis und bieten
  keine Installation an; die ISO bleibt fuer Neuinstallation.

## Boot-Wechsel fuer das Systempaket

Das Systempaket haengt an der bestehenden `valeos-boot`-Slot-Logik:

1. Nach dem Entpacken prueft `ui_pkg_install`, dass Kernel und Initramfs im
   Paket sind, und ruft `ui_boot_activate_pkg` auf. Es legt den Pending-Slot
   `<boot>/slots/<tag>/` mit `vmlinuz-lts`, `initramfs.img` und `slot.conf`
   an, schreibt `boot.conf` (`active` = laufende Version, `pending` = Tag,
   `tries=0`, `root`) und erzeugt das GRUB-Fragment mit Update-Eintrag
   (`valeos.slot=<tag>`) und Rueckfall-Eintrag (`valeos.fallback=1`). Beim
   Update-Eintrag zeigen `linux` und `initrd` auf die Dateien im Slot. Ein
   Start-Marker (`boot.ok`) wird hier absichtlich noch nicht geschrieben.
2. Erster Start: `valeos-boot begin` (Initramfs) ruft `ui_pkg_boot_begin`
   auf; `ui_boot_begin` setzt `tries=1` und waehlt den Pending-Slot
   (`UI_BOOT_TRYING`). Die Initramfs startet die Basis-Rootfs mit den bereits
   getauschten Dateien.
3. Erfolgreicher Start: Die Shell schreibt in `update_init` den Start-Marker
   `boot.ok` (Tag-Vergleich mit/ohne `v` toleriert) und setzt das Paket von
   `pending` auf `active` (`ui_pkg_mark_started`). Beim naechsten Start sieht
   `ui_boot_begin` den Marker, schreibt `active=pending`,
   `previous=<alte Version>` und entfernt den Marker (`UI_BOOT_COMMITTED`).
4. Fehlgeschlagener Start: Fehlt `boot.ok` beim naechsten Start, verwirft
   `ui_boot_begin` den Pending-Slot (`rolled_back`, `pending` leer, alte
   Version bleibt `active`), schreibt das GRUB-Fragment auf die alte aktive
   Version zurueck und `ui_pkg_boot_begin` stellt die gesicherten Dateien
   aller `pending`-Pakete wieder her und setzt sie auf `rolled_back`
   (`Rueckfall` im Fenster). Dasselbe passiert bei `valeos.fallback=1` oder
   wenn Slot-Dateien fehlen.
5. `valeos-boot begin` uebergibt der Initramfs die Pfade
   `VALEOS_SYSROOT=/newroot` und
   `VALEOS_UPDATE_DIR=/newroot/var/lib/valeos/updates`, damit die Sicherungen
   auf der echten Root-Partition liegen.

Im Harness (Modus 9, Boot-Testordner ohne QEMU) geprueft: Paketinstallation
legt Pending-Slot, Kernel/Initramfs und GRUB-Eintraege an; Start ohne Marker
verwirft den Slot und stellt die alten Dateien wieder her (`rolled_back`);
Start mit Marker setzt das Paket auf `active` und schreibt beim naechsten
Start den Slot fest (`previous` bleibt als Rueckfall). Ebenso geprueft:
security + qol + system zusammen installiert, nur `system` meldet
`Neustart noetig`, `security` und `qol` bleiben `aktiv`.

## Sicherheitsrichtlinie und Reload

- `valeosd` und die Shell lesen `/usr/lib/valeos/security-policy.conf` beim
  Start. Gueltig ist `password_min_length` von 4 bis 64. `valeosd` liest die
  Datei bei `SIGHUP` und beim Socket-Befehl `RELOAD` neu; die Shell liest sie
  nach jedem Paketabschluss neu (`valeos: policy reload
  password_min_length=<n>`).
- Das Minimum gilt ueberall fuer neue Passwoerter: Shell-Installer,
  Passwort-aendern, `valeos-passwd`, `valeos-install.sh` und den
  `COMMIT`-Befehl von `valeosd`. Vorhandene Login-Hashes mit 4 Zeichen
  bleiben weiter anmeldbar; `login_hash_iterations` bleibt 4096.
- `RELOAD` antwortet `OK|reload password_min_length=<n>` und protokolliert
  `valeosd: reload password_min_length=<n>`. Fehlt die Datei oder ist der
  Wert ungueltig, bleibt das bisherige Minimum erhalten.
- Nach einem Paketabschluss meldet sich die Shell per `RELOAD` bei
  `valeosd` (Socket-Pfad ueber `VALEOS_DAEMON_SOCK` testbar) und
  protokolliert `valeos: update daemon reload ok` bzw. `unavailable`.

## Programm-Updates im Store (0.1.0-beta.18)

- Programm-Updates folgen denselben Regeln wie System-Updates: kein
  Pflicht-Update, kein automatischer Download, Installation nur auf
  Knopfdruck. Der Store vergleicht die installierte Version mit dem Index
  und zeigt `Update von <alt>`; der Klick prueft Abhaengigkeiten, laedt
  Paket, Pruefsumme und Signatur und prueft SHA-256, Ed25519-Signatur und
  `key_id` wie bei einer Neuinstallation.
- Die Paketdateien werden ueberlagert; Nutzerdaten der App (im App-Ordner
  und unter `/home`) bleiben erhalten. Gleiche oder aeltere Versionen werden
  abgelehnt. Details in `docs/STORE.md`.
- System-Updates bleiben beim Updater (`ui_pkg`, `.vpkg`, Boot-Slot,
  Rueckfall) und aendern nichts an `/home`, `/etc/valeos` oder
  `/var/lib/valeos`.

## Offen

- Die Schluesselrotation ist als Mehrfach-Trust-Store umgesetzt und getestet
  (parallel gueltige `*.pub.pem`, `key_id` im Manifest, alter Schluessel
  entfernen); die praktische Rotation mit einem neuen GitHub-Secret und einem
  Release steht noch aus.
- Der Store fuer ValeOS-Programme ist gebaut (0.1.0-beta.18: eigenes
  `.vapp`-Format, mehrere Quellen, Suche/Kategorien, Starten,
  Programm-Updates, `Einstellungen > Store`, siehe `docs/STORE.md`).
  Flatpak/Flathub, Sandbox/Portale und Fortschrittsanzeige stehen noch aus.
- Der Netzwerkdialog ist gebaut (0.1.0-beta.17); der Buildroot-Umstieg steht
  noch aus (siehe `docs/PLAN.md`).
