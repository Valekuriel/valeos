# ValeOS Architektur (Stand 0.1.x)

## Ziel

Schlankes eigenes Betriebssystem: Linux-Kernel mit Treibern und Firmware, kleines Userland, eigene Oberflaeche. Kein Ubuntu-Desktop, kein GNOME/KDE, kein X11, kein Wayland.

## Schichten

| Schicht | Umsetzung |
|---|---|
| Kernel | Linux-LTS aus Alpine `linux-lts`, x86_64, Module und `linux-firmware` im System. |
| Userland | Alpine-Basis mit musl, BusyBox, Bash, util-linux, parted/libparted, e2fsprogs, dosfstools, GRUB 2, efibootmgr, os-prober, jq, ntfs-3g, wpa_supplicant, iw, ca-certificates. Kein systemd, kein GNOME, kein KDE. |
| Oberflaeche | `valeos-shell`, eigener C-Code, LVGL 8.3.11, Framebuffer (`/dev/fb0`), evdev-Zeiger. Softwarezeichnung, keine GPU-Beschleunigung. |
| Plattendienst | `valeosd`, root, Unix-Socket `/run/valeos.sock`. Whitelist: SCAN, PLAN, COMMIT, BACKUPS, RESTORE, SHOWLOG, REBOOT, POWEROFF. `COMMIT` verlangt Token `LOESCHEN`. |
| Plattenwerkzeuge | `parted` (libparted) fuer Tabellen, `sfdisk`/`dd` fuer Sicherung, `mkfs.ext4`, `mkfs.vfat`, `grub-install`. |
| Start | GRUB 2: UEFI `EFI/ValeOS/grubx64.efi` + NVRAM, BIOS im MBR. Live und installiert nutzen dasselbe Initramfs mit Modusweiche. |
| Live-System | Squashfs auf dem ISO, Overlayfs im RAM, ISO unter `/iso` lesbar. |
| Installation | Rootfs-Tar von der ISO auf neue ext4-Partition, Kernel und Initramfs nach `/boot`. |
| Version | `VERSION`, +1 je Stueck, Rollover `x.y.9 -> x.(y+1).0`. |

## Abweichung vom freigegebenen Plan

Der freigegebene Plan nannte Buildroot. Die Arbeitsumgebung hat 2 Kerne, 3,8 GB RAM, keinen root-Zugang und 7,6 GiB freien Platz; ein kalter Buildroot-Build mit Kernel war dort nicht in der verfuegbaren Zeit zuverlaessig zu bauen. Deshalb erzeugt der CI-Build das Userland nicht mit Buildroot, sondern installiert die freigegebenen Bausteine als Alpine-Pakete in einen Rootfs und baut daraus das ISO. Kernel, Treiber, Firmware, Userland und Oberflaeche entsprechen dem Plan, der Buildweg nicht. Diese Abweichung ist offen und muss nach dem 20-Uhr-Termin entschieden werden.

## Sicherheitsmodell

- `valeos-scan.sh` klassifiziert nur lesend. ESP, MSR, Windows-System, Recovery, BitLocker, LDM, RAID, LVM, fremde Verschluesselung, Unbekanntes und zu kleine Partitionen sind `protect`.
- Nur `confirm`-Partitionen sind loeschbar: Linux-Partitionen und Datenpartitionen ohne Windows-Systemdateien.
- Windows-NTFS wird nur lesend eingebunden, um `Windows/System32`, `bootmgr`, `Windows/WinSxS` oder `Windows` zu erkennen. Schlaegt das Einbinden fehl, bleibt die Partition geschuetzt.
- `valeos-plan.sh` prueft Secure Boot, Plattenformat, 512-Byte-Sektoren, BitLocker/LDM/RAID/LVM und erzeugt einen Plan mit Fingerabdruck. Es wird nichts geschrieben.
- `valeos-install.sh` prueft Token, Plan, Geometrie, UUID, Schutzklasse und freie Einbindung erneut. Danach sichert es die Partitionstabelle, loescht, legt an, formatiert, kopiert, installiert GRUB und schreibt den Windows-Eintrag.
- Vorhandene ESP wird nie formatiert. GRUB schreibt nur `EFI/ValeOS`; `EFI/Microsoft` und `EFI/BOOT` werden bei vorhandener ESP nicht angefasst. Nur bei neuer ESP ohne Windows entsteht ein Fallback `EFI/BOOT/BOOTX64.EFI`.
- Windows-Eintrag: UEFI `chainloader /EFI/Microsoft/Boot/bootmgfw.efi`, BIOS `bootmgr`/`+1`. os-prober laeuft als Gegenprobe.
- Anmeldung: Der Installer fragt auf der Bestaetigungsseite nach einem Anmeldepasswort (`password_min_length` bis 64 Zeichen, ohne Leerzeichen; Standard 4). Das Minimum steht in `/usr/lib/valeos/security-policy.conf` und gilt ueberall fuer neue Passwoerter: Shell-Installer und Passwort-aendern (`ui_password_valid`), `valeos-passwd`, `valeos-install.sh` und `valeosd` (`COMMIT`). `valeosd` liest die Datei per `RELOAD`/`SIGHUP` neu, die Shell beim Start und nach jedem Paketabschluss. Vorhandene Login-Hashes mit 4 Zeichen bleiben anmeldbar. Es wird nie im Klartext gespeichert oder protokolliert: `valeos-passwd` schreibt nur einen gesalzenen, 4096-fach iterierten SHA-256-Hash (`valeos-pw-v1 <salt> <hash>`) nach `/etc/valeos/login.conf` (Modus 0600). `valeosd` reicht das Passwort ueber die root-only-Datei `/run/valeos/install.pw` an `valeos-install.sh` weiter, die sie sofort loescht. Die Shell prueft gegen diesen Hash (Sperrbildschirm, Start des installierten Systems). Die Live-ISO bringt das dokumentierte Standardpasswort `valeos` mit; der Installer ueberschreibt es. LUKS gibt es nicht, daher kann kein LUKS-Passwort die Anmeldung blockieren.
- Sicherung: `sfdisk --dump`, erste und letzte 1 MiB roh, Metadaten mit Hashes. Ablage in `/run/valeos/backups`, auf `/var/lib/valeos/backups` und auf vorhandener ESP unter `EFI/ValeOS/backups`. Die Sicherung enthaelt keine Dateien.
- Wiederherstellung (0.1.0-beta.14): `BACKUPS` listet die Sicherungen aus RAM und System, `RESTORE <Name> WIEDERHERSTELLEN` ruft `valeos-restore.sh`. Das Skript prueft Token, Name, Plattengroesse und -seriennummer, dass auf der Platte nichts eingebunden ist, die Groesse von Kopf- und Fussbereich (je 2048 Sektoren) und die SHA-256-Pruefsumme der Tabelle. Dann schreibt es Kopf, Fuss und Tabelle (`sfdisk --force`) zurueck, laesst den Kernel neu lesen und vergleicht die zurueckgelesene Tabelle mit der Pruefsumme. Dateien werden nicht wiederhergestellt.

## Bekannte Grenzen

- Kein Secure Boot (nicht signiert).
- Kein Verkleinern von Windows, kein manueller Partitionierer, keine mehreren Luecken, kein RAID/LVM/LUKS.
- Die Wiederherstellung schreibt nur die Partitionstabelle zurueck, keine Dateien; ohne vorhandene Sicherung gibt es nichts wiederherzustellen.
- Windows-Start mit echtem Windows ist nicht automatisiert getestet, nur Erkennung und Eintrag.
- Store fuer ValeOS-Programme (`.vapp`, mehrere Quellen, Suche/Kategorien, Starten, Updates, Signaturpruefung, `Einstellungen > Store`) ist gebaut (0.1.0-beta.18, siehe unten). Flatpak/Flathub, Sandbox/Portale und Fortschrittsanzeige stehen noch aus.

## Boot-Wechsel fuer Updates (0.1.0-beta.14)

- Update-Paket: Rootfs-Update `.squashfs`/`.sqfs` aus dem Release. Der
  Installer legt `/boot/valeos/slots` an; die GRUB-Konfiguration bindet
  `/boot/grub/valeos-update.cfg` per `source` ein.
- Aktivierung (`ui_boot_activate`, CLI `valeos-boot activate <stage.conf>`):
  SHA-256 gegen `stage.conf` pruefen, Datei nach
  `/boot/valeos/slots/<tag>/rootfs.squashfs` kopieren, `boot.conf` mit
  `active`, `previous`, `pending`, `tries`, `rolled_back`, `root` schreiben und
  das GRUB-Fragment mit neuem Eintrag (`valeos.slot=<tag>`) und Rueckfall-
  Eintrag (`valeos.fallback=1`) neu erzeugen. Doppelte Aktivierung derselben
  Version ist ein No-op; falsche Pruefsumme oder ein Nicht-Rootfs-Asset wird
  abgelehnt.
- Start: Die Initramfs ruft `valeos-boot begin` auf. Ohne `pending` bootet die
  aktive Version (Slot, falls vorhanden, sonst die Basis-Rootfs). Mit
  `pending` und `tries=0` wird der Slot einmal gestartet (`tries=1`). Fehlt
  `boot.ok` beim naechsten Start, wird `pending` verworfen (`rolled_back`) und
  die alte Version startet. Steht `boot.ok` mit dem Pending-Tag, wird der Slot
  festgeschrieben (`active=pending`, `previous=alt`). Die Shell schreibt
  `boot.ok` in `update_init()` nach erfolgreichem Start.
- Rueckfall von Hand: Fensterknopf `Rueckfall` verwirft `pending` oder tauscht
  `active` und `previous`; das GRUB-Menue hat denselben Weg ueber
  `valeos.fallback=1`. Der Boot-Ordner wird in die Slot-Rootfs eingebunden,
  damit der Marker auf der Basispartition bleibt.
- Grenze: Der komplette Boot-Test braucht QEMU und eine neue ISO; die
  aktuellen GitHub-Releases liefern nur ISO-Dateien, keine `.squashfs`.

## Update-Pakete (0.1.0-beta.14)

- `.vpkg` = `tar.zst` mit `manifest` (`format=1`, `type`, `version`, `size`,
  `requires`, `replaces`, `restart`, `migration=1`, `files`) und
  `files/usr/...` (Systempaket zusaetzlich `files/boot/vmlinuz-lts`,
  `files/boot/initramfs.img`). Nutzerdaten (`/home`, `/etc/valeos`,
  `/var/lib/valeos`) sind nie Paketpfad.
- `src/ui_pkg.c` prueft SHA-256, Manifest, Version, `requires`, Pfade,
  sichert alte Dateien unter `<updates>/rollback/<type>-<version>/`, tauscht
  atomar und schreibt `<updates>/packages.conf` (`active`/`pending`/
  `rolled_back`). `ui_pkg_mark_started` macht `pending` nach erfolgreichem
  Start `active`; `ui_pkg_failed_start` stellt `pending`-Sicherungen wieder
  her. `src/ui_pkg_sig.c` verifiziert die Ed25519-Signatur (`<paket>.vpkg.sig`)
  mit `openssl` gegen alle `*.pub.pem` unter `/usr/lib/valeos/keys/` und
  prueft die `key_id` im Manifest gegen den verwendeten Schluessel.
- `src/ui_update.c` sammelt `.vpkg`-Assets mit ihren `.sha256`-Assets. Das
  Fenster zeigt fuer Releases mit Paketen eine einzeln waehlbare Liste; die
  Installation laeuft sequenziell (Pruefsumme, Download von Paket und `.sig`,
  SHA-256- und Signaturpruefung, Tausch), laedt die Oberflaeche nach
  Live-Paketen neu (`reload`) und schickt `valeosd` `RELOAD`; `valeosd`
  uebernimmt die Richtlinie auch per `SIGHUP`. Eine fehlende oder ungueltige
  Signatur lehnt das Paket vor dem Entpacken mit klarer Meldung ab.
- Release-Bau: `tools/build-update-packages.sh` erzeugt alle fuenf Pakete mit
  `.sha256` und `.vpkg.sig` (Ed25519, Schluessel aus Secret
  `VALEOS_PKG_SIGNING_KEY`, `key_id` im Manifest) und legt alle oeffentlichen
  Schluessel aus `keys/*.pub.pem` ins Systempaket; `tools/build-iso-alpine.sh` legt ihn ins ISO-Rootfs und die
  Pakete unter `out/packages/`, der Release-Job prueft Signaturen und laedt
  ISO, Pakete, Pruefsummen und Signaturen hoch. Schluessel und Rotation:
  `keys/README.md`, Details in `docs/UPDATES.md`.


## Systempaket und Boot-Slot (0.1.0-beta.14 Runde 10)

- `ui_pkg_install` legt fuer `restart=1` nach dem Entpacken mit
  `ui_boot_activate_pkg` den Pending-Slot `<boot>/slots/<tag>/` an (Kernel
  und Initramfs aus dem Paket), schreibt `boot.conf` und die GRUB-Eintraege
  Update (`valeos.slot=<tag>`, Slot-Kernel) und Rueckfall
  (`valeos.fallback=1`). Kein Start-Marker beim Installieren.
- `ui_boot_begin` akzeptiert Slots mit `rootfs.squashfs` oder
  Kernel+Initramfs. Erster Start setzt `tries=1`; `ui_boot_mark_ok` schreibt
  nach erfolgreichem Start `boot.ok` (Tag-Vergleich mit/ohne `v` tolerant)
  und `update_init` setzt `pending`-Pakete auf `active`. Naechster Start
  committet den Slot (`active=pending`, `previous` alt).
- Fehlt der Marker, verwirft `ui_boot_begin` den Pending-Slot; der neue
  Wrapper `ui_pkg_boot_begin` (in `ui_pkg_boot_begin`, verwendet von
  `valeos-boot begin` in der Initramfs) stellt die Sicherungen der
  `pending`-Pakete wieder her und setzt sie auf `rolled_back`.
- Updater: Systempakete sind nie vorausgewaehlt; Liste und Bestaetigung
  nennen den automatischen Rueckfall.
- Workflow `.github/workflows/iso.yml`: baut ISO und Pakete, prueft im Lauf
  Existenz, SHA-256 und Manifeste und haengt alles an das Release.

## Netzwerkbereich (0.1.0-beta.17)

- Einstellungen haben den achten Reiter `Netzwerk` (`ST_NETWORK` in
  `ui_theme.inc`, Aufbau in `src/ui_network.inc`). Er zeigt WLAN-Status,
  `Scannen`, `WLAN an`/`WLAN aus`, die gefundenen Netze mit Signal und
  Zustand, gespeicherte Netze mit `Vergessen` und eine LAN-Karte mit
  Verbindungsart (Kabel, DHCP/Statisch) und IP-Adresse. Ein Klick auf ein
  gesichertes Netz oeffnet den Passwortdialog; offene Netze verbinden direkt.
- Systemaufrufe laufen nur ueber `scripts/valeos-network.sh` in einem
  Hintergrundprozess (`fork`/`execl`, stdout/stderr in eine temporaere Datei
  mit Modus 0600). Die Shell pollt `waitpid(pid, ..., WNOHANG)` auf einem
  pausierten LVGL-Timer alle 60 ms, solange ein Auftrag laeuft; waehrend der
  Leerlaufphase weckt der Timer nicht. Passwoerter gehen ueber eine Pipe auf
  stdin an das Skript und stehen nicht in `argv`. Ein Auftrag laeuft zur Zeit
  (Scan, Verbinden, Vergessen, WLAN an/aus).
- `scripts/valeos-network.sh` nutzt `iw` fuer Scan und Link-Status,
  `wpa_supplicant` fuer die Verbindung, `udhcpc` (BusyBox) fuer DHCP und `ip`
  fuer Link und Adressen. WLAN-Konfiguration: `/etc/valeos/wpa_supplicant.conf`
  (Modus 0600, Bloecke werden bei `connect` ersetzt und bei `forget` entfernt),
  Schalterzustand: `/etc/valeos/network.conf`, PID-Datei:
  `/run/valeos-wpa.<iface>.pid`. Das Skript kennt `status`, `scan`,
  `connect <ssid>` (Passwort per stdin), `forget <ssid>`, `wifi on|off` und
  gibt ein einfaches Textprotokoll aus (`key=value`, `NET<TAB>...`,
  `SAVED<TAB>...`, `OK` oder `ERR<TAB>code`). Die Parser und Texte sind reine
  Logik in `src/ui_logic.c` (`ui_net_*`).
- Fehler werden auf klare Meldungen abgebildet: `no_wifi`, `wifi_off`,
  `auth_failed`, `bad_password`, `bad_ssid`, `dhcp_failed`, `missing_tools`,
  `wpa_failed`, `scan_failed`, `forget_failed`. Ohne WLAN-Modul erscheint
  `Kein WLAN-Modul gefunden.`, der Bereich bleibt bedienbar; die LAN-Karte
  funktioniert weiter.
- Nach einem Auftrag wird der Status aus dem Skript-Snapshot in `UiNetInfo`
  uebernommen und die Statusleiste per `topbar_update()` ohne blockierende
  Abfrage aktualisiert; der Sekundentimer der Statusleiste liest weiterhin
  nur schnelle `/sys`-, `/proc`- und ioctl-Werte.

## Store (0.1.0-beta.18)

- Die Logik liegt in `src/ui_store.c` (`src/ui_store.h`): Manifest- und
  Index-Parser (`store.idx` mit `format=1` und Tab-getrennten `APP`-Zeilen),
  Abhaengigkeitspruefung (`id` oder `id>=version`), Zustand
  (`installed.conf`, Icons unter `icons/<id>.ppm`), Installation und
  Entfernen. Die Plattform ist ein eigenes `tar.zst`-Format `.vapp` mit
  `manifest`, `icon.ppm` (PPM P6, 8 bis 64 Pixel) und
  `files/usr/share/valeos/apps/<id>/...`.
- Paketpruefung wie beim Updater: SHA-256 aus dem Index, Ed25519-Signatur
  `<paket>.sig` gegen alle Schluessel `*.pub.pem` unter
  `/usr/lib/valeos/keys/`, Bindung an `key_id` im Manifest, Manifest- und
  Pfadpruefung vor dem Entpacken. Installierte Programme liegen unter
  `<sysroot>/usr/share/valeos/apps/<id>/`, Zustand unter
  `<store_dir>` (Standard `/var/lib/valeos/store`).
- Quellen: mehrere `source=`-Zeilen in `/etc/valeos/store.conf` (bzw.
  `VALEOS_STORE_CONFIG`), sonst `/usr/share/valeos/store`;
  `VALEOS_STORE_SOURCE` setzt eine feste Einzelquelle. Jede Quelle wird
  einzeln geladen und zusammengefuehrt (hoechste Version je Kennung); eine
  kaputte Quelle hat nur in ihrer Zeile einen Fehler. Lokale Pfade werden
  als `file://` gelesen, `http(s)` nur mit dem Datenschutz-Schalter
  `App-Store`.
- Index: zehnte Spalte `category`; Manifestfeld `category` ist optional,
  alte Indexzeilen mit neun Feldern bleiben lesbar.
- Oberflaeche: neunter Reiter `Store` in den Einstellungen (`ST_STORE`,
  `src/ui_store.inc`, Tab-Leiste in `ui_theme.inc`); die Kachel
  `App-Store` der Startseite oeffnet diesen Reiter. Er verwaltet Quellen
  (Hinzufuegen, Entfernen, einzelne Aktualisierung), filtert nach Name
  (`store_search`) und Kategorie (`store_cat`), zeigt installierte und
  verfuegbare Programme samt `Update`-Knopf. Downloads laufen als
  Hintergrundprozess (`curl` fuer Index, Paket und Signatur) mit
  LVGL-Timer und `waitpid(WNOHANG)`; Abhaengigkeiten werden vor dem
  Download geprueft, `Entfernen` lehnt ab, wenn ein anderes Programm das
  Paket braucht. Ein abgelehnter Klick aendert keine Datei.
- Starten: installierte Zeile im Store oder Liste `Installierte Programme`
  im Startmenue (`ui_start.inc`) ruft `store_launch_id` /
  `ui_store_launch`; `entry` muss existieren und ausfuehrbar sein, sonst
  klare Meldung. Start per doppeltem `fork` und `setsid`.
- Updates: `ui_store_update_available` vergleicht Semver; `ui_store_install`
  akzeptiert nur eine hoehere Version und ueberlagert die App-Dateien,
  sodass Nutzerdaten in der App und unter `/home` erhalten bleiben.
- Das ISO baut mit `tools/build-store-packages.sh` drei signierte Testpakete
  (`basis` 1.0.0, `notizen` 1.0.0 mit `depends=basis>=1.0.0`, `rechner`
  1.2.0, Kategorien `System`, `Buero`, `Werkzeuge`) nach
  `/usr/share/valeos/store` und legt `/etc/valeos/store.conf` an. Das Set
  `updates` liefert neuere Fassungen fuer Tests. Plattform und Grenzen
  stehen in `docs/STORE.md`.
