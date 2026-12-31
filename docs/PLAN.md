# Freigegebener Plan und Stand

Der Plan wurde am 27.12.2026 freigegeben. Kernpunkte: Linux-LTS mit Treibern/Firmware, eigenes LVGL-UI ohne X11/Wayland, libparted im root-Dienst `valeosd`, GRUB fuer UEFI und BIOS, Schutzklassen, Sicherung der Partitionstabelle, Bestaetigung mit `LOESCHEN`, Flathub-Store nur vorbereiten.

## Umsetzungsstand

- [x] Repo entsperrt, Altstand als `legacy/0.0.37` gesichert, `main` neu aufgebaut.
- [x] Root-Dienst und Client, Schutzklassen, Plan, Sicherung, Installer, GRUB-Eintraege.
- [x] Eigene LVGL-Oberflaeche (Start, Laufwerke, Bestaetigung, Ergebnis).
- [x] Hybrides ISO fuer UEFI und BIOS im CI-Build.
- [x] Netzwerk-/TLS-Bausteine und Store-Platzhalter fuer Flathub.
- [ ] Buildroot statt Alpine-Paketbasis (offene Abweichung, siehe ARCHITECTURE.md).
- [x] Oberflaeche fuer Wiederherstellung der Partitionstabelle (0.1.0-beta.14).
- [x] Store fuer ValeOS-Programme: Quellen, Suche/Kategorien, Starten, Updates (0.1.0-beta.18, `docs/STORE.md`).
- [x] Netzwerkdialog (0.1.0-beta.17, `Einstellungen > Netzwerk`).
- [ ] Flatpak/Flathub als Store-Quelle.
- [ ] Tests in VirtualBox headless, falls die CI-Umgebung `vboxdrv` nicht laden kann.

## Windows-11-Vergleich (Runde beta.19)

- [x] Audit, Massnahmen und Roadmap in `docs/WINDOWS11.md` (alle 16 Punkte).
- [x] Nachgezogen: Login ohne Passwort (Punkt 1), Datenschutz-Opt-in als
  Standard (Punkte 2/5), Taskleisten-Symbole und Auto-Ausblenden (Punkt 7),
  Startmenue-Anpassung (Punkt 8), Dateisuche in Start (Punkt 9),
  Einstellungen-Suche (Punkt 10) und Erhaltungstest fuer Einstellungen bei
  Updates (Punkt 13).
- [ ] Roadmap: Datei-Tabs und Rechte/Besitzer (12), Programm-Rollback (14),
  lokale System-Update-Quelle in der Oberflaeche (15), sichere Deinstallation
  der Shell-Apps (16), Messung auf echter Alt-Hardware (6).

## Versionen

0.0.37 (Altstand) -> 0.0.38 (Geruest) -> 0.0.39 (Dienst) -> 0.1.0 (Oberflaeche, Build, ISO). Weitere Stuecke jeweils +1.
Aktuell: 0.1.0-beta.19 (Windows-11-Vergleich; Audit und Roadmap in `docs/WINDOWS11.md`).
