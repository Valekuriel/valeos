# ValeOS Store (0.1.0-beta.18)

Der Store ist gebaut: eigenes Format (`.vapp`), mehrere konfigurierbare
Quellen, Suche und Kategorien, Starten installierter Programme,
Programm-Updates und der Bereich `Einstellungen > Store`. Flatpak/Flathub
ist nicht Voraussetzung und in dieser Runde nicht gebaut.

## Verzeichnisse und Quellen

- Quellen: `/etc/valeos/store.conf` (bzw. `VALEOS_STORE_CONFIG`) mit einer
  oder mehreren Zeilen `source=<Verzeichnis oder URL>`; zusaetzlich
  `VALEOS_STORE_SOURCE` fuer eine einzelne, feste Quelle (dann sind
  Hinzufuegen/Entfernen in der Oberflaeche gesperrt). Fehlt die
  Konfigurationsdatei, gilt `/usr/share/valeos/store`; eine vorhandene
  Datei ohne `source=`-Zeilen bedeutet keine Quelle. Ein lokales Verzeichnis
  wird als `file://<Pfad>` gelesen; `http://` und `https://` sind nur
  erlaubt, wenn der Datenschutz-Schalter `App-Store` in
  `Einstellungen > Standard` eingeschaltet ist.
- Jede Quelle wird einzeln gelesen. Eine nicht erreichbare oder ungueltige
  Quelle bekommt in ihrer Zeile `Fehler: ...` (`nicht erreichbar`,
  `Index nicht lesbar`, `Index ungueltig`), die anderen Quellen laden
  weiter. Angezeigt wird der zusammengefuehrte Index; bei gleicher Kennung
  gewinnt die hoechste Version.
- Index: `<quelle>/store.idx` mit `format=1` und je Programm einer
  Tab-getrennten Zeile
  `APP\tid\tversion\tname\tdescription\tdatei\tsha256\tgroesse\tdepends\tcategory`.
  `depends` darf leer sein (die Zeile enthaelt dann trotzdem den Tab vor der
  Kategorie). Alte Zeilen mit neun Feldern (ohne Kategorie) werden weiter
  gelesen.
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
| `category` | optionale Kategorie fuer die Kategorie-Zeile (z. B. `System`) |
| `requires` | Mindestversion von ValeOS (Semver) |
| `key_id` | SHA-256-Fingerabdruck des signierenden Schluessels (64 Hexzeichen) |
| `size`, `files` | Summe der Nutzdateigroessen und Anzahl der Dateien unter `files/` |

## Pruefung, Installation, Updates und Start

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
`valeos: store install ...`, `valeos: store update ...`,
`valeos: store launch ...`, `valeos: store remove ...`,
`valeos: store source ...`) stehen auf der Konsole.

Programm-Updates: Ist eine Kennung installiert und der Index bietet eine
hoehere Semver-Version, zeigt die Zeile `Update von <alte Version>` und
den Knopf `Update`. Der Knopf startet denselben signierten Ablauf wie eine
Installation, inklusive Abhaengigkeitspruefung. Alte und neue Paketdateien
werden ueberlagert; vorhandene Nutzerdateien in der App und unter `/home`
bleiben unangetastet. Gleiche oder aeltere Versionen werden mit
`Programm ist bereits installiert.` abgelehnt. Es gibt kein Pflicht-Update
und keinen automatischen Download.

Starten: Ein Klick auf die Zeile eines installierten Programms im
Store-Reiter oder auf den Eintrag in `Installierte Programme` im Startmenue
fuehrt `entry` unter dem Sysroot aus (Pruefung auf regulaere Datei und
Ausfuehrungsrecht, doppelter `fork`, `setsid`, `execve`). Fehlt die Datei
oder ist sie nicht ausfuehrbar, erscheint `Programmdatei fehlt: ...` bzw.
`Programmdatei ist nicht ausfuehrbar: ...` im Store und im Protokoll.

## Oberflaeche

`Einstellungen > Store` ist der neunte Reiter (`ST_STORE`). Oben stehen
Titel, Suchfeld (`Suchen`/`Leeren`), `Alle aktualisieren`, die Statuszeile
und die Kategorie-Zeile (`Alle` plus je Kategorie ein Knopf). Die Liste
zeigt zuerst `Quellen` mit Eingabefeld + `Hinzufuegen` und je Quelle Pfad,
Status, `Aktualisieren` und `Entfernen`, dann `Installiert` (Klick startet,
`Entfernen`) und `Verfuegbar` (Icon, Name, Version, Kategorie,
Beschreibung, Abhaengigkeit, `Installieren` bzw. `Update`/`installiert`).
Die Suche filtert nach Name (Gross-/Kleinschreibung egal), die
Kategorie-Zeile nach Kategorie; beide lassen sich kombinieren. Die Kachel
`App-Store` auf der Startseite springt in diesen Bereich.

## Testpakete

`tools/build-store-packages.sh <ziel> <signierschluessel> [version] [requires] [set]`
baut drei signierte Testprogramme und den Index; `set` ist `base` (Standard)
oder `updates`:

- `basis` 1.0.0 / 1.1.0 (`Basis-Demo`, Kategorie `System`)
- `notizen` 1.0.0 / 1.1.0 (`Notizen Plus`, `depends=basis>=1.0.0` bzw.
  `basis>=1.1.0`, Kategorie `Buero`)
- `rechner` 1.2.0 / 1.3.0 (`Rechner`, Kategorie `Werkzeuge`)

Die Update-Fassungen enthalten zusaetzlich `UPDATE.txt`. Das ISO baut das
Set `base` mit dem Release-Schluessel nach `/usr/share/valeos/store` und
legt `/etc/valeos/store.conf` mit `source=/usr/share/valeos/store` an.

## Offen

- Flatpak/Flathub als spaetere zweite Quelle; Sandbox und Portale.
- Groessen- und Fortschrittsanzeige, Signaturrotation fuer den Store.
- Automatische Update-Pruefung ist bewusst nicht eingebaut; Updates bleiben
  auf Knopfdruck.
- Der Bereich laeuft in der Shell als Benutzer; Pakete werden nicht nach
  `/home` oder in Benutzerprofile entpackt.
