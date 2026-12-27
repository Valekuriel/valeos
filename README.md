# ValeOS

ValeOS ist ein schlankes Betriebssystem aus Linux-Kernel, Treibern und Firmware, einem kleinen Userland und einer eigenen Oberflaeche. Kein GNOME, kein KDE, kein X11, kein Wayland.

- Version: `0.4.4`
- Alter Stand: Tag `legacy/0.0.37` (Ubuntu/GNOME/Calamares)
- Ziel: Live-ISO fuer UEFI und BIOS, Installation auf eine geloeschte Partition, Schutz von Windows-Partitionen.
- Oberflaeche 0.4.4: Desktop aus Windows-10-Leiste unten und Startmenue links, duenner Statusleiste oben, Fenstern mit drei Knoepfen oben links (Mix aus Windows 10 und Apple), flach in Dunkelgrau/Bernstein.
- Naechstes grosses Stueck nach dem ISO: App-Store auf Basis von Flathub. Vorbereitung siehe [docs/STORE.md](docs/STORE.md).

## Dokumentation

- [docs/PLAN.md](docs/PLAN.md) - freigegebener Plan
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) - Aufbau, Sicherheitsregeln, Build
- [docs/STORE.md](docs/STORE.md) - Flathub-Store und Netzwerkvorbereitung
- [docs/TESTING.md](docs/TESTING.md) - Tests und Testanleitung

## Build

Der Build laeuft in GitHub Actions auf einem Ubuntu-Runner. Das ISO wird als Asset eines privaten Releases veroeffentlicht. Iso-Dateien werden nicht ins Git gelegt.

## Lizenz

MIT, Valekuriel. Pakete behalten ihre eigenen Lizenzen.
