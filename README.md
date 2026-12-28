# ValeOS

ValeOS ist ein schlankes Betriebssystem aus Linux-Kernel, Treibern und Firmware, einem kleinen Userland und einer eigenen Oberflaeche. Kein GNOME, kein KDE, kein X11, kein Wayland.

- Version: `0.4.9`
- Alter Stand: Tag `legacy/0.0.37` (Ubuntu/GNOME/Calamares)
- Ziel: Live-ISO fuer UEFI und BIOS, Installation auf eine geloeschte Partition, Schutz von Windows-Partitionen.
- Oberflaeche 0.4.9: Desktop aus Windows-10-Leiste unten und Startmenue links, duenner Statusleiste oben, Fenstern mit drei Knoepfen oben links (Mix aus Windows 10 und Apple), flach in Dunkelgrau/Bernstein.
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
