# ValeOS 0.1.0-beta.14

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberflaeche auf
dem Framebuffer (kein X11/Wayland), Partitionierung ueber libparted, Schutz
fuer erkannte Windows-Partitionen, Loeschbestaetigung durch Tippen von
`LOESCHEN`, Installation mit GRUB fuer UEFI und BIOS.

Vierzehnter Stand der Beta-Reihe. Dieses Release ist ein Pre-Release. Es
enthaelt die ISO fuer Neuinstallationen sowie fuenf Update-Pakete fuer
bestehende Systeme:

- `valeos-0.1.0-beta.14-amd64.iso` und `.sha256` (Neuinstallation)
- `valeos-0.1.0-beta.14-security.vpkg` und `.sha256`
- `valeos-0.1.0-beta.14-performance.vpkg` und `.sha256`
- `valeos-0.1.0-beta.14-qol.vpkg` und `.sha256`
- `valeos-0.1.0-beta.14-driver.vpkg` und `.sha256`
- `valeos-0.1.0-beta.14-system.vpkg` und `.sha256`
- `TESTING.md`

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

Jedes Paket traegt Version, Format und SHA-256. Vor der Installation werden
Pruefsumme und Manifest geprueft; ein fehlerhaftes Paket wird abgelehnt.
Die Pakete aendern keine Nutzerdaten: `home`, `etc/valeos` und
`var/lib/valeos` sind nicht Teil der Pakete.

## Boot-Wechsel und Rueckfall

Beim Systempaket legt ValeOS einen wartenden Boot-Slot mit Kernel und
Initramfs an und erzeugt GRUB-Eintraege fuer Update und Rueckfall. Erst nach
einem erfolgreichen Start wird der Start-Marker gesetzt und das Paket
`aktiv`. Fehlt der Marker beim naechsten Start, startet ValeOS automatisch
die alte Version, verwirft den wartenden Slot und stellt die gesicherten
Dateien wieder her. Das Fenster zeigt diesen Zustand als `Rueckfall`.

Weitere Neuerungen dieser Beta: Update-Pruefung direkt von GitHub mit
taeglicher Pruefung und Beta/Stable-Kanal, Wiederherstellung der
Partitionstabelle, Notizen-App, Dateisuche, Drag and Drop zwischen zwei
Dateien-Fenstern, Einstellungsseite `Ton & Leiste`, Laufzeit im Fenster
`System` und gespeicherte Fenstergroessen. Einzelheiten und Testhinweise
stehen in `docs/TESTING.md`.
