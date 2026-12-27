# App-Store und Flathub (Vorbereitung, nicht gebaut)

Der Store kommt als naechstes Stueck nach dem 20-Uhr-ISO. In 0.1.x ist er nur vorbereitet.

## Offizielle Quelle

- Flathub API v2: `https://flathub.org/api/v2`
- Offene API-Beschreibung: `https://flathub.org/api/v2/openapi.json`, Doku: `https://flathub.org/api/v2/docs`
- Wichtige Endpunkte: `GET /appstream` (App-IDs), `GET /appstream/{app_id}` (AppStream-Metadaten, lokalisiert), `POST /search` (Suche), `GET /summary/{app_id}` (Groessen), `GET /collection/{name}` (Sammlungen, z. B. popular).
- Kein API-Schluessel fuer lesende Metadaten. Hoehe der erlaubten Anfragen ist nicht veroeffentlicht; Antworten werden lokal zwischengespeichert.
- Installation erfolgt ueber Flatpak und den Remote `flathub` (`https://dl.flathub.org/repo/flathub.flatpakrepo`), nicht durch direkte Downloads einzelner Dateien. Der Store zeigt Metadaten und startet `flatpak install --user flathub <app-id>`; Updates laufen ueber `flatpak update --user`.

## Was in 0.1.x vorbereitet ist

1. **Kernel und Firmware:** Netzwerktreiber (`virtio_net`, `e1000`, `r8169`, `iwlwifi`) und `linux-firmware` sind im System. `valeos-network.sh` kann eine Schnittstelle per DHCP konfigurieren und WLAN mit `wpa_supplicant` verbinden.
2. **Werkzeuge:** `wpa_supplicant`, `iw`, `curl` und `ca-certificates` (TLS-Vertrauensspeicher) sind installiert. BusyBox liefert `udhcpc` fuer DHCP. `/etc/resolv.conf` kommt spaeter aus DHCP.
3. **Platzhalter:** `/usr/share/valeos/store/README` und die Kachel `App-Store` auf der Startseite (deaktiviert, als naechstes Stueck markiert).
4. **Oberflaeche:** Der Store wird ein eigener Bildschirm in `valeos-shell` mit derselben Palette. Kein zweiter Fenstermanager.
5. **Rechte:** `valeosd` bleibt aussen vor. Der Store laeuft spaeter als Benutzer und spricht nur mit Flatpak und dem lokalen Netzwerkdienst.

## Naechste Schritte fuer den Store

- Benutzerkonten und Rechte fuer `flatpak --user` einfuehren.
- Netzwerkdienst mit DHCP/DNS, WLAN-Auswahl und Status in der Oberflaeche.
- Flatpak und `flathub`-Remote ins Rootfs; Sandbox-Unterstuetzung (bubblewrap, Portale) pruefen.
- Store-Bildschirm: Suche, Kategorien, Details, Installieren/Entfernen, Fortschritt, Fehler.
- Metadaten-Cache mit SHA-256 und Abbildungs-Cache; keine Telemetrie.
- Erst danach Test mit echten Flathub-Apps und Netzwerk.
