# ValeOS

ValeOS ist ein schlankes Betriebssystem aus Linux-Kernel, Treibern und Firmware, einem kleinen Userland und einer eigenen Oberflaeche. Kein GNOME, kein KDE, kein X11, kein Wayland.

- Version: `0.1.0-beta.2`
- Nummerierung: 0.1.0-beta.1 ist der erste Stand der neuen Beta-Reihe (vormals 0.5.x); danach zaehlt jede Veroeffentlichung genau +1 (0.1.0-beta.2, ..., 0.1.0, 0.1.1 ...).
- Alter Stand: Tag `legacy/0.0.37` (Ubuntu/GNOME/Calamares)
- Ziel: Live-ISO fuer UEFI und BIOS, Installation auf eine geloeschte Partition, Schutz von Windows-Partitionen.
- Oberflaeche: Desktop aus Windows-10-Leiste unten und Startmenue links, duenner Statusleiste oben, Fenstern mit drei Knoepfen oben links (Mix aus Windows 10 und Apple), flach in Dunkelgrau/Bernstein.
  Neu in 0.1.0-beta.2: PNG-Vorschau im Bildbetrachter. Neu in 0.1.0-beta.1: Dateien-App als eigenes Fenster (Startmenue-Kachel und Desktop-Symbol) mit Seitenleiste (Startordner, Dokumente, Bilder, Downloads, Papierkorb, Laufwerke unter /media und /run/media), dichter Liste (Symbol, Name, Groesse, Aenderungsdatum, sortierbare Spalten), Navigation per Doppelklick, Zurueck/Vor/Start (Knopf und Alt+Pfeil), editierbarer Adressleiste und Pfad-Kruemeln, Suche im Ordner (Gross/Klein egal, Schalter „Unterordner“), Text-Viewer (scrollbar, grosse Dateien nur als Anfang mit Hinweis), Bildanzeige fuer PPM, BMP und PNG (eigener Dekoder ohne zusaetzliche Abhaengigkeit; 8 Bit, nicht verschraenkt), Neuer Ordner, Umbenennen, Kopieren, Ausschneiden, Einfuegen, Loeschen mit Nachfrage in den Papierkorb, Papierkorb leeren, Mehrfachauswahl mit Strg/Umschalt und Rechtsklick-Kontextmenue; Kopieren und Ausschneiden gelten fuer die ganze Auswahl, die Aktionsknoepfe haben sichtbare Abstaende, alle Texte nutzen ASCII-Anfuehrungszeichen. Jede Aktion meldet Erfolg oder Fehler auf Deutsch als Benachrichtigung; Systemordner wie /etc und /bin sind nur lesbar. Die Logik liegt in `src/ui_logic_files.c` (Schnittstelle `src/ui_logic.h`), unit-getestet.
  Aus 0.5.1: Benachrichtigungszentrum (Klick auf die Uhr: letzte Meldungen, einzeln oder alle loeschen, Nicht stoeren, Toast unten rechts fuer echte Meldungen aus Anmeldung, Fenster, Netzwerk, Installation/Update und Dateifehlern) und sechs Einstellungsseiten mit Vorschau, Uebernehmen, Zurueck und dauerhafter Speicherung unter /etc/valeos/settings.conf: Darstellung (Ton, Muster, Animation, Taskleiste unten/oben, Akzent), Uhr & Datum (12/24 h, Sekunden), Ton (an/aus, Lautstaerke), Bildschirm (Leerlauf-Sperre, Sprache), Konto (Benutzername, Passwort aendern) und Standard. Aus 0.5.0: Fenster und Taskleiste alltagsreif. Jedes offene Fenster hat eine Schaltflaeche in der Leiste (Symbol und Titel): Klick holt es nach vorn, Klick auf das aktive minimiert es, minimierte Fenster bleiben gedaempft sichtbar; Rechtsklick oeffnet „Minimieren“, „Wiederherstellen“, „Schließen“. Die drei Fensterknoepfe arbeiten zuverlaessig, Doppelklick auf die Titelleiste maximiert und stellt wieder her, Ziehen an den Raendern aendert die Groesse (Mindestgroesse 420x260), Ziehen an den linken/rechten Rand dockt halbseitig an, an den oberen Rand maximiert; Fenster bleiben immer ueber der Taskleiste und im Bildschirm. Alt+Tab zeigt eine Uebersicht aller Fenster, Halten und Tab schaltet durch, Loslassen wechselt, kurzes Tippen wechselt zum letzten Fenster, Esc bricht ab. Die Startmenue-Suche findet Anwendungen und Einstellungsseiten (z. B. „Ton“, „Netzwerk“, „Hintergrund“, „Sperren“), Enter startet den ersten Treffer, Pfeiltasten bewegen die Auswahl; leere Suche zeigt die Kacheln (jetzt mit „Netzwerk“). Immer genau ein Fenster ist aktiv, die aktive Schaltflaeche traegt den Bernstein-Akzent, die Tastatur geht an das aktive Fenster und nach dem Entsperren geht kein Fokus verloren. Fenster-, Fokus-, Andock- und Suchlogik liegt als reine Ganzzahl-Logik in `ui_logic.c` (`UiWinMan`), unit-getestet.
  Aus 0.4.5: Startmenue mit Gruppen, Scrollen und eigenen Symbolen; Fenster verschieben, Groesse ziehen, andocken (Maus und Tastatur); Einstellungen (Hintergrund, Uhrzeit-Format); Sperrbildschirm; Desktop-Symbole; Rechtsklick-Menue; Toasts; Tastaturbedienung mit Super, Tab, Pfeilen, Alt+Tab und Alt+F4.
  Neu in 0.4.6/0.4.7: UEFI-E2E blockierend und gruen. Ursache der eingefrorenen UEFI-Anzeige war der verzoegerte fbcon-Takeover (ohne Text auf tty0 band fbcon nie an bochs-drmdrmfb, also kein Modeset); Fix ist `fbcon=nodefer` in allen Boot-Eintraegen. 0.4.7 brachte ausserdem die UEFI-Installation mit GPT/ESP zum Laufen (Partitionsname ohne Leerzeichen).
  Neu in 0.4.7: Hintergrundbild-Auswahl (Raster, Streifen, Bloecke, Ruhig; flache Rechtecke, kein Verlauf, keine Fotos) und Akzentfarbe aus 8 Palettenfarben plus eigener RGB-Farbe (Bernstein `#d9a441` bleibt Standard, zu dunkle Farben werden lesbar aufgehellt). Beides gilt sofort und wird in `settings.conf` gespeichert.
  Neu in 0.4.8: Sperrbildschirm und Anmeldung mit echtem Passwort. Der Installer fragt auf der Bestaetigungsseite nach einem Anmeldepasswort (mind. 4 Zeichen, ohne Leerzeichen) und speichert nur einen gesalzenen, iterierten SHA-256-Hash in `/etc/valeos/login.conf`. Dasselbe Passwort entsperrt den Sperrbildschirm (Super+L) und wird beim Start des installierten Systems vor der Oberflaeche abgefragt. Das Live-System hat das dokumentierte Standardpasswort `valeos`. Falsche Eingabe zeigt eine klare Meldung, nach 3 Fehlversuchen sperrt die Anmeldung 15 Sekunden. Enter bestaetigt, Esc und Klick heben die Sperre nicht auf.
  Neu in 0.4.9: Der bewegte Hintergrund ist echt: sechs flache Punkte (6x6 Pixel in der Akzentfarbe) wandern langsam ueber den Desktop und prallen an den Raendern ab, statt zu springen. Er ist in den Einstellungen abschaltbar (Standard: aus) und laeuft nur, wenn er an ist und der Bildschirm nicht gesperrt ist; aus bleibt der Leerlauf bei den 22 Aufweckungen aus 0.4.5.
- Naechstes grosses Stueck: App-Store auf Basis von Flathub. Vorbereitung siehe [docs/STORE.md](docs/STORE.md).

## Dokumentation

- [docs/PLAN.md](docs/PLAN.md) - freigegebener Plan
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) - Aufbau, Sicherheitsregeln, Build
- [docs/STORE.md](docs/STORE.md) - Flathub-Store und Netzwerkvorbereitung
- [docs/TESTING.md](docs/TESTING.md) - Tests und Testanleitung
- [docs/PERFORMANCE.md](docs/PERFORMANCE.md) - Messwerte (Boot, RAM, Frames, Leerlauf)

## Build

Der Build laeuft in GitHub Actions auf einem Ubuntu-Runner. Das ISO wird als Asset eines privaten Releases veroeffentlicht. Iso-Dateien werden nicht ins Git gelegt.

## Lizenz

MIT, Valekuriel. Pakete behalten ihre eigenen Lizenzen.
