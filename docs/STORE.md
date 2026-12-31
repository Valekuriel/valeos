# ValeOS Store (0.1.0-beta.18)

Die App-Store-Grundlage ist gebaut: ein eigenes Format (`.vapp`), ein
eigenes Verzeichnis, eine konfigurierbare Quelle und ein schlanker Bereich
`Einstellungen > Store`. Flatpak/Flathub ist nicht Voraussetzung und in
dieser Runde nicht gebaut.

## Verzeichnisse und Quelle

- Quelle: Umgebungsvariable `VALEOS_STORE_SOURCE`, sonst Konfigurationsdatei
  `VALEOS_STORE_CONFIG` bzw. `/etc/valeos/store.conf` mit einer Zeile
  `source=<Verzeichnis oder URL>`, sonst `/usr/share/valeos/store`.
  Ein lokales Verzeichnis wird als `file://<Pfad>` gelesen; `http://` und
  `https://` sind nur erlaubt, wenn der Datenschutz-Schalter `App-Store` in
  `Einstellungen > Standard` eingeschaltet ist.
- Index: `<quelle>/store.idx` mit `format=1` und je Programm einer
  Tab-getrennten Zeile
  `APP\tid\tversion\tname\tdescription\tdatei\tsha256\tgroesse\tdepends`.
  Die letzte Spalte darf leer sein (keine Abhaengigkeiten), die Zeile endet
  dann mit einem Tab.
- Installierte Programme: `<sysroot>/usr/share/valeos/apps/<id>/...`
  (Standard-Sysroot `/`, testbar ueber `VALEOS_STORE_SYSROOT`).
- Zustand: `<store_dir>/installed.conf` (Zeilen
  `id\tversion\tname\ticon\tentry\tdepends\tdescription`) und
  `<store_dir>/icons/<id>.ppm`; Standard `<store_dir>` ist
  `/var/lib/valeos/store` (testbar ueber `VALEOS_STORE_DIR`).
- Oeffentliche Schluessel: `/usr/lib/valeos/keys/*.pub.pem` wie beim Updater
  (testbar ueber `VALEOS_STORE_PUBKEY` oder `VALEOS_PKG_PUBKEY`).

## Paketformat `.vapp`

`.vapp` ist ein deterministisches `tar.zst`-Archiv:

```
manifest                              Schluessel=Wert, ASCII
icon.ppm                              Icon, PPM P6, 8 bis 64 Pixel
files/usr/share/valeos/apps/<id>/...  Programmdateien (nur dieser Pfad erlaubt)
```

Manifest (`format=1`):

| Feld | Bedeutung |
| --- | --- |
| `format=1` | Formatversion |
| `id` | Programm-Kennung (Kleinbuchstaben, Ziffern, `-` und `_`) |
| `name`, `description` | Anzeigename und Beschreibung |
| `version` | Semver, z. B. `1.0.0` |
| `icon` | relativer Name der Icon-Datei im Archiv (z. B. `icon.ppm`) |
| `entry` | Startdatei relativ zum System, z. B. `usr/share/valeos/apps/basis/run.sh` |
| `depends` | Komma-Liste `id` oder `id>=version` (z. B. `basis>=1.0.0`) |
| `requires` | Mindestversion von ValeOS (Semver) |
| `key_id` | SHA-256-Fingerabdruck des signierenden Schluessels (64 Hexzeichen) |
| `size`, `files` | Summe der Nutzdateigroessen und Anzahl der Dateien unter `files/` |

## Pruefung und Installation

Beim Installieren wird dasselbe Verfahren wie beim Updater benutzt:
Index-SHA-256 des Pakets, Ed25519-Signatur `<paket>.sig` gegen alle
oeffentlichen Schluessel, Bindung der Signatur an `key_id` im Manifest,
Manifest-Pruefung (Format, Kennung, Version, Icon, Pfad, Groessen), danach
erst das Entpacken. Jede Datei muss unter `usr/share/valeos/apps/<id>/`
liegen; Symlinks und Ausbruchspfade werden abgelehnt. Vor dem Download prueft
die Oberflaeche die Abhaengigkeiten gegen die installierten Programme
(`Programm wird benoetigt von: ...` beim Entfernen, `Abhaengigkeit fehlt:
...` beim Installieren); ein abgelehnter Klick aendert keine Datei.

Die Installation laeuft als Hintergrundprozess (`curl` fuer Index, Paket und
Signatur) mit LVGL-Timer und `waitpid(WNOHANG)`; die Oberflaeche bleibt
bedienbar. Meldungen und Protokollzeilen (`valeos: store index ...`,
`valeos: store install ...`, `valeos: store remove ...`) stehen auf der
Konsole.

## Oberflaeche

`Einstellungen > Store` ist der neunte Reiter (`ST_STORE`). Er zeigt die
Quelle, `Aktualisieren`, die verfuegbaren Programme mit Icon, Name, Version,
Beschreibung, Abhaengigkeit und `Installieren` sowie die installierten
Programme mit `Entfernen`. Bereits installierte Programme in gleicher Version
erscheinen als `installiert`; die Kachel `App-Store` auf der Startseite
springt in diesen Bereich.

## Testpakete

`tools/build-store-packages.sh <ziel> <signierschluessel> [version]` baut
drei signierte Testprogramme und den Index:

- `basis` 1.0.0 (keine Abhaengigkeiten, `Basis-Demo`)
- `notizen` 1.0.0 (`Notizen Plus`, `depends=basis>=1.0.0`)
- `rechner` 1.2.0 (`Rechner`)

Das ISO baut sie mit dem Release-Schluessel nach `/usr/share/valeos/store`
und legt `/etc/valeos/store.conf` mit `source=/usr/share/valeos/store` an.

## Offen

- Starten der installierten Programme aus dem Store (die Dateien und der
  Eintrag `entry` werden bereits installiert und gespeichert).
- Entfernte Quellen, Suche/Kategorien, Groessen- und Fortschrittsanzeige,
  Update von Programmen, Signaturrotation fuer den Store.
- Flatpak/Flathub als spaetere zweite Quelle; Sandbox und Portale.
- Der Bereich laeuft in der Shell als Benutzer; Pakete werden noch nicht
  nach `/home` oder in Benutzerprofile entpackt.
