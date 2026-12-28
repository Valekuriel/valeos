# ValeOS 0.1.0-beta.1

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberfläche auf
dem Framebuffer (kein X11/Wayland), Partitionierung über libparted, Schutz
für erkannte Windows-Partitionen, Löschbestätigung durch Tippen von
`LOESCHEN`, Installation mit GRUB für UEFI und BIOS.

Erster Stand der neuen Beta-Reihe. Die Nummerierung beginnt neu bei
`0.1.0-beta.1`; danach zählt jede Veröffentlichung genau +1
(`0.1.0-beta.2`, ..., `0.1.0`, `0.1.1`, ...). Inhaltlich entspricht sie
der 0.5.2 plus den Korrekturen unten. Die ISO liegt als Asset dieses
Releases (`valeos-0.1.0-beta.1-amd64.iso` und `.sha256`), dazu
`TESTING.md`.

## Neu in 0.1.0-beta.1

- **Dateien-App** als eigenes Fenster (Kachel und Suchtreffer `dateien`,
  fünftes Desktop-Symbol): Seitenleiste (Startordner, Dokumente, Bilder,
  Downloads, Papierkorb, Laufwerke), dichte Liste mit Symbol, Name, Größe
  und Änderungsdatum, sortierbare Spalten, Navigation per Doppelklick,
  Zurück/Vor/Start (Knopf, Alt+Pfeil, Alt+Pos1), editierbare Adressleiste,
  Pfad-Krümel, Suche (Groß/Klein egal, Schalter „Unterordner“),
  Text-Viewer (scrollbar, große Dateien nur als Anfang mit Hinweis),
  Bildanzeige für PPM (P6) und BMP (24/32 Bit, unkomprimiert), PNG mit
  klarer Meldung, Neuer Ordner, Umbenennen, Kopieren, Ausschneiden,
  Einfügen, Löschen in den Papierkorb, Papierkorb leeren, Mehrfachauswahl
  mit Strg/Umschalt, Rechtsklick-Kontextmenü. Systemordner wie `/etc` und
  `/bin` sind nur lesbar. Die Logik liegt in `src/ui_logic_files.c`
  (Schnittstelle `src/ui_logic.h`), unit-getestet.
- **Benachrichtigungszentrum** (Klick auf die Uhr: letzte Meldungen,
  einzeln oder alle löschen, „Nicht stören“, Toast unten rechts) und
  **sechs Einstellungsseiten** mit Vorschau, Übernehmen, Zurück und
  Speicherung unter `/etc/valeos/settings.conf`: Darstellung (Ton,
  Muster, Animation, Taskleiste unten/oben, Akzent), Uhr & Datum (12/24 h,
  Sekunden), Ton (an/aus, Lautstärke), Bildschirm (Leerlauf-Sperre,
  Sprache), Konto (Benutzername, Passwort ändern) und Standard.
- **Fenster und Taskleiste:** jede offene App hat eine Schaltfläche mit
  Symbol und Titel (Klick holt nach vorn, Klick auf die aktive minimiert,
  Rechtsklick öffnet Minimieren/Wiederherstellen/Schließen, Überfahren
  zeigt eine Vorschau). Drei Fensterknöpfe, Doppelklick auf die
  Titelleiste, Größe an den Rändern ziehen (Mindestgröße 420×260),
  Andocken links/rechts, Maximieren am oberen Rand, Alt+Tab-Übersicht,
  Startmenü-Suche über Anwendungen und Einstellungsseiten.
- **Sperrbildschirm und Anmeldung** mit echtem Passwort (gesalzener,
  iterierter SHA-256-Hash in `/etc/valeos/login.conf`; Live-System:
  dokumentiertes Standardpasswort `valeos`), 3 Fehlversuche sperren 15 s,
  Leerlauf-Sperre nach 1/5/15 Minuten.
- **Hintergrund und Akzent:** Raster, Streifen, Blöcke, Ruhig; bewegter
  Hintergrund (sechs Punkte, Standard aus); 8 Akzentfarben plus eigene
  RGB-Farbe mit Lesbarkeits-Aufhellung, Bernstein `#d9a441` als Standard.
- **Installation** mit Lösch-Bestätigung, Passwortabfrage, Fortschritt,
  GRUB für BIOS und UEFI (GPT/ESP), Start des installierten Systems ohne
  ISO.

## Korrekturen in 0.1.0-beta.1

- **Aktionsleiste der Dateien-App:** die Knöpfe haben jetzt 10 px Abstand
  statt aneinanderzustoßen.
- **Mehrfachauswahl:** Kopieren und Ausschneiden gelten für die ganze
  Auswahl (bis zu 16 Einträge; die Zwischenablage hält absolute Pfade).
  Einfügen meldet „N verschoben/kopiert“ oder teilweise Fehler; beim
  Ausschneiden bleiben nicht verschiebbare Einträge in der Zwischenablage.
  Umbenennen mit mehr als einem ausgewählten Eintrag erklärt, dass nur
  einer umbenannt werden kann.
- **Anführungszeichen:** alle Texte der Oberfläche nutzen jetzt einfache
  ASCII-Anführungszeichen und Bindestriche (die Schrift kennt keine
  typografischen Zeichen); „Nicht stören“, die Lautstärke-Hilfe und der
  Vorschau-Hinweis in den Einstellungen zeigten vorher leere Kästchen.
- **Anonymisierung:** der Vorname des Autors kommt nicht mehr im Repo vor;
  Testkonto und Doku-Beispiele heißen `benutzer` bzw. `Valekuriel`.
- **Release-Bau:** der Workflow kann ein Release auch von Hand auslösen
  (`release: true`, legt Tag `v<VERSION>` am gebauten Commit an, Beta-Stände
  als Vorabversion) und weiterhin über einen Tag-Push `v*`.

## Bekannte Grenzen

- Das Live-System hat das dokumentierte Standardpasswort `valeos` und ist
  damit kein geschützter Betrieb; das installierte System nutzt das im
  Installer gewählte Passwort.
- PNG-Bilder zeigen im Bildbetrachter noch eine klare Meldung statt des
  Bildes (PPM und BMP werden angezeigt).
- Das Netzwerkfenster zeigt nur den Status der Anschlüsse aus
  `/sys/class/net`; der App-Store ist noch nicht gebaut
  ([docs/STORE.md](STORE.md)).
- Keine LUKS-Verschlüsselung, kein Suspend/Power-Management.

## Tests

- Host-Unit-Tests der Oberflächenlogik (`tests/test_ui_logic.c`, gebaut mit
  `-Werror`), Host-Benchmark (`tests/bench_host.sh`), QEMU-Smoke und QEMU-E2E
  für BIOS und UEFI (blockierend, mit echten Screenshots), siehe
  [TESTING.md](TESTING.md) und [PERFORMANCE.md](PERFORMANCE.md).
