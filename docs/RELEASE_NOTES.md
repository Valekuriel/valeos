# ValeOS 0.1.0-beta.15

> **Naechste Runde (in Arbeit, noch kein Release/Tag):** Update-Pakete werden
> mit Ed25519 signiert (`.vpkg.sig`, oeffentlicher Schluessel im ISO und im
> Systempaket, ungueltige oder fehlende Signatur lehnt die Installation mit
> klarer Meldung ab; Schluessel in `keys/README.md`), und
> `password_min_length` aus `security-policy.conf` gilt jetzt auch in der
> Shell, im Passwort-aendern, in `valeos-passwd` und im Installer-Skript.
> Die Doku ist nachgezogen; ein neues Release oder Tag gibt es in dieser
> Runde nicht.

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberflaeche auf
dem Framebuffer (kein X11/Wayland), Partitionierung ueber libparted, Schutz
fuer erkannte Windows-Partitionen, Loeschbestaetigung durch Tippen von
`LOESCHEN`, Installation mit GRUB fuer UEFI und BIOS.

Fuenfzehnter Stand der Beta-Reihe. Dieses Release ist ein Pre-Release. Es
enthaelt die ISO fuer Neuinstallationen sowie fuenf Update-Pakete fuer
bestehende Systeme:

- `valeos-0.1.0-beta.15-amd64.iso` und `.sha256` (Neuinstallation)
- `valeos-0.1.0-beta.15-security.vpkg` und `.sha256`
- `valeos-0.1.0-beta.15-performance.vpkg` und `.sha256`
- `valeos-0.1.0-beta.15-qol.vpkg` und `.sha256`
- `valeos-0.1.0-beta.15-driver.vpkg` und `.sha256`
- `valeos-0.1.0-beta.15-system.vpkg` und `.sha256`
- `TESTING.md`

## Fehlerbehebungen in 0.1.0-beta.15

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
- **`system`** - Kernel, Initramfs und Systemdateien; braucht einen Neustart.
  Das Systempaket ist nie vorausgewaehlt.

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
