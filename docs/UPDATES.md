# ValeOS Update-Pakete (0.1.0-beta.14)

Stand: 30.12.2026. Updates sind eigene Pakete (`.vpkg`), keine ISO. Die ISO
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
- Jedes Paket traegt Art, Version, Groesse, SHA-256, `requires`, `replaces`
  und die Neustart-Kennung.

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
  (Zeile `<sha256>  <name>`). Der Updater laedt die Pruefsumme zuerst, prueft
  die Archiv-SHA-256 vor dem Entpacken und lehnt jedes Paket ohne oder mit
  falscher Pruefsumme ab, bevor eine Datei geaendert wird.
- Eine kryptografische Signatur (`.sig`/`.asc`) ist im Feed-Leser vorgesehen
  und als naechster Schritt geplant; aktuell schuetzt die SHA-256 aus dem
  Release vor Uebertragungsfehlern und falschen Dateien, nicht vor einem
  kompromittierten Release-Kanal.

## Ablauf beim Installieren

1. Fuer jedes ausgewaehlte Paket: Pruefsumme laden, Paket nach
   `<updates>/package.part` laden, SHA-256 pruefen.
2. Manifest lesen und pruefen: Format, Art, Version muss zum Release passen,
   `requires` gegen die laufende Version, `migration`, `restart` passend zur
   Art, Dateianzahl und erlaubte Pfade.
3. Dateien werden atomar getauscht (`<ziel>.vpkg-new` + `rename`). Vorhandene
   Dateien kommen zuerst nach `<updates>/rollback/<type>-<version>/`; eine
   `paths`-Datei merkt `old <pfad>` und `new <pfad>`.
4. Zustand in `<updates>/packages.conf`:
   `<type> <version> <status> <restart> <backup>` mit Status `active`,
   `pending` oder `rolled_back`.
5. `restart=0`: Status `active`; die Oberflaeche laedt neu
   (`<updates>/reload` protokolliert die Pakete). Betroffene Prozesse lesen
   ihre Konfiguration beim Neuladen; ein Neustart ist nicht noetig.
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
| `system` | Userland-Binaries, ValeOS-Skripte, alle Payloads, `/boot/vmlinuz-lts`, `/boot/initramfs.img` | ja | ja | ja (pending, Neustart-Hinweis, Rollback) |

Der Paketbau (`tools/build-update-packages.sh`) erzeugt im Release-Bau
zusaetzlich zur ISO alle fuenf Pakete und ihre `.sha256`-Dateien unter
`out/packages/`. Die CI traegt sie im Release hoch; der Lauf selbst wurde in
dieser Runde nicht ausgefuehrt (kein Go, keine Actions-Laeufe).

## Updater-Fenster

- Paketliste mit `[x]`/`[ ]`, Art, Version, Groesse und Hinweis
  `kein Neustart` bzw. `Neustart noetig`; Klick auf eine Zeile waehlt ab.
- `Pakete installieren` zeigt eine Bestaetigung mit Anzahl, Groesse und
  Neustart-Hinweis; erst `Installieren` startet die Downloads.
- Statuszeile unter `Installierte Pakete`: `aktiv`, `Neustart noetig` oder
  `Rueckfall`. Bei `pending` erscheint `Jetzt neu starten`.
- Releases, die nur eine ISO enthielten, zeigen einen Hinweis und bieten
  keine Installation an; die ISO bleibt fuer Neuinstallation.

## Offen (Boot-Integration)

- Das Systempaket legt Kernel und Initramfs unter `/boot` ab und setzt den
  Status auf `pending`. Der eigentliche Boot-Wechsel (GRUB-Eintrag,
  Initramfs-Slot, automatischer Rueckfall beim naechsten Start) haengt noch
  an der bestehenden Boot-Slot-Integration (`valeos-boot`, `.squashfs`-Slots).
  Der Paket-Rueckfall ist als Logik und im Harness getestet, aber nicht in
  einem echten Neustart in QEMU.
- Prozess-Neustart nach Live-Paketen ist der UI-Reload; weitere Dienste
  (z. B. `valeosd`) uebernehmen neue Konfiguration erst beim naechsten Start
  oder Reload.
