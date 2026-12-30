# ValeOS Performance-Messung (0.4.4 → 0.1.0-beta.8)

Stand: 28.12.2026. Alle Werte sind mit den eingebauten Zählern gemessen;
keine Schätzung. QEMU läuft ohne Hardwarebeschleunigung (TCG) und ist
deshalb langsamer als echte Hardware; wichtig ist der Vergleich vorher/nachher
auf demselben Läufer.

## Werkzeuge

- **Host-Benchmark** (`tests/bench_host.sh`): startet die echte UI-Schleife
  (`src/ui.c`) gegen einen 1280×800-Fake-Framebuffer. Misst über 2 s im
  Leerlauf: Aufweckvorgänge (`usleep`/`poll`), Flushes, geflushte Pixel und
  RSS (`VmRSS`). Startphase: erste 1,2 s.
- **Gast-Protokoll** (Serial-Log): `root-init` schreibt `/proc/uptime` an
  jeder Boot-Marke; `valeosd` schreibt `ready up=…`; die Shell schreibt
  `ready setup_ms=… rss_kb=…` und alle 10 s
  `perf t10s loop_ms=… wakeups=… flushes=… pixels=… rss_kb=…`.
- **CI-Läufe**: 0.4.4 mit Instrumentierung = Lauf 32 (ID 52182696715),
  0.4.5 = Lauf 34 (ID 52187392752, Commit 93a1951).

## Baseline 0.4.4 (Lauf 32, Commit 91f1bdd)

BIOS-E2E, erster Boot (TCG, 1280×800):

| Messpunkt | Wert |
| --- | ---: |
| `root init starting` (Kernel-Uptime) | 11,82 s |
| Framebuffer bereit (`fb:`) | 42,11 s |
| `valeosd: ready` | 42,80 s |
| synchroner Scan fertig (`scan test`) | 44,84 s |
| `starting shell` | 44,88 s |
| Shell-Setup (`valeos-shell: ready`) | 104 ms |
| Shell-RSS beim Ready | 1672 kB |
| Shell-RSS nach 10 s | 6448 kB |
| Shell-Aufweckvorgänge erste 10 s | 982 (≈ 98/s) |
| Shell-Flushes/Pixel nach 10 s | 35 / 1.344.264 |

Root-Init bis Shell-Start: **33,06 s**; davon nach Framebuffer 2,77 s
(1,0 s fester Sleep + 2,0 s synchroner Scan + Shell-Start).

Host-Benchmark 0.4.4 (2 s Leerlauf, 1280×800):

| Messgröße | Wert |
| --- | ---: |
| Aufweckvorgänge | 200 (100/s) |
| Flushes | 6 |
| geflushte Pixel | 70.896 |
| RSS | 7172 kB |
| Startphase: Aufweckvorgänge / Flushes / Pixel | 320 / 15 / 1.130.344 |

## Ergebnis 0.4.5 (Lauf 34, Commit 93a1951)

BIOS-E2E, erster Boot (TCG, 1280×800, gleicher Läufertyp):

| Messpunkt | 0.4.4 | 0.4.5 | Änderung |
| --- | ---: | ---: | ---: |
| `root init starting` (Kernel-Uptime) | 11,82 s | 9,00 s | –2,82 s |
| Framebuffer bereit (`fb:`) | 42,11 s | 30,63 s | –11,48 s |
| `valeosd: ready` | 42,80 s | 31,13 s | –11,67 s |
| `starting shell` | 44,88 s | 31,24 s | –13,64 s |
| Root-Init bis Shell-Start | 33,06 s | 22,24 s | **–10,82 s (–33 %)** |
| Framebuffer bis Shell-Start (ValeOS-Anteil) | 2,77 s | 0,61 s | **–2,16 s (–78 %)** |
| Shell-Setup (`valeos-shell: ready setup_ms`) | 104 ms | 139 ms | +35 ms (mehr Oberfläche) |
| Shell-RSS beim Ready | 1672 kB | 1668 kB | –4 kB |
| Shell-RSS nach 10 s | 6448 kB | 6444 kB | –4 kB |
| Shell-Aufweckvorgänge erste 10 s | 982 (≈ 98/s) | 103 (≈ 10/s) | **–895 (–91 %)** |
| Shell-Flushes / Pixel nach 10 s | 35 / 1.344.264 | 35 / 1.350.024 | gleich (+5.760 Pixel) |

Host-Benchmark 0.4.5 (2 s Leerlauf, 1280×800, Lauf 34):

| Messgröße | 0.4.4 | 0.4.5 | Änderung |
| --- | ---: | ---: | ---: |
| Aufweckvorgänge im Leerlauf (2 s) | 200 (100/s) | 22 (11/s) | **–178 (–89 %)** |
| Flushes im Leerlauf | 6 | 6 | 0 |
| geflushte Pixel im Leerlauf | 70.896 | 72.176 | +1.280 (+1,8 %) |
| RSS | 7172 kB | 7328 kB | +156 kB (+2,2 %) |
| Startphase: Aufweckvorgänge / Flushes / Pixel | 320 / 15 / 1.130.344 | 37 / 15 / 1.132.264 | –283 Wakeups |

Lauf 33 (nur andere Starttile-Höhe, gleiche Logik) lag bei 20 Wakeups
und 7256 kB RSS im Leerlauf; die Werte schwanken also um ±2 Wakeups und
±100 kB.

**Kurz:** Der Leerlauf weckt die CPU rund 90 % seltener. Der ValeOS-Anteil
am Boot nach dem Framebuffer sinkt von 2,77 s auf 0,61 s (fester Sleep und
synchroner Scan entfernt). RSS bleibt trotz sieben Apps, Einstellungen,
Sperrbildschirm, Kontextmenü und Desktop-Symbolen praktisch gleich
(+156 kB, 2 %). Die Shell braucht beim Start 35 ms länger, weil sie mehr
Objekte aufbaut; danach zeichnet sie nur bei Änderungen (6 Flushes in 2 s,
davon 2 Uhr-/Status-Updates).

## Was geändert wurde

1. **Boot:** fester `sleep 1` nach dem Daemon-Start entfernt; stattdessen
   kurzes Pollen auf `/run/valeos.sock` (max. 2 s in 50-ms-Schritten).
   Der diagnostische Platten-Scan läuft im Hintergrund in eine Logdatei,
   statt die Shell zu blockieren.
2. **Leerlauf:** Die Shell schlief fest 10 ms pro Schleife (100 Aufweckungen
   pro Sekunde). Jetzt wird auf die evdev-Filehandles mit `poll()` gewartet;
   der LVGL-Eingabe-Timer läuft nur noch alle 500 ms und wird bei einem
   Eingabeereignis sofort ausgelöst. Timeout im Leerlauf höchstens 100 ms.
   Der Bildschirm wird weiterhin nur bei Änderungen geflusht (kein
   Vollbild-Refresh im Leerlauf).
3. **Flush:** Bei 32-bpp-XRGB8888-Framebuffer werden Zeilen per `memcpy`
   kopiert statt pixelweise konvertiert. 16-bpp bleibt mit Umrechnung.
4. **Speicher:** evdev wird nur einmal gescannt (kein wiederholtes `glob`
   mit Logzeile pro Schleife), Puffer/Timer der asynchronen Installation
   werden freigegeben, keine Busy-Loops. Die zusätzlichen Oberflächen-
   elemente kosten nur wenig RSS.
5. **Build:** Shell-Code und Unit-Tests mit `-O2 -Wall -Wextra -Werror`;
   LVGL bleibt mit `-O2 -w` (Fremdcode).

## 0.4.9: bewegter Hintergrund (Animation aus/an)

Host-Benchmark (`tests/bench_host.sh`, 2 s Leerlauf, 1280×800) auf dem
Arbeitsrechner (Freebuff-VM, 28.12.2026):

| Messgröße (2 s Leerlauf) | 0.4.4 | 0.4.5 | 0.4.9 Animation aus (Standard) | 0.4.9 Animation an |
| --- | ---: | ---: | ---: | ---: |
| Aufweckvorgänge | 200 (100/s) | 22 (11/s) | 22 (11/s) | 35 (17,5/s) |
| Flushes | 6 | 6 | 6 | 66 |
| geflushte Pixel | 70.896 | 72.176 | 72.176 | 89.006 |
| RSS | 7172 kB | 7328 kB | 7156 kB | 7216 kB |

Der Standard (Animation aus) bleibt bei 22 Aufweckungen pro 2 s; die 89 %
weniger Aufweckungen aus 0.4.5 (bzw. 91 % im Gast-Protokoll) sind nicht
angetastet. Ist die Animation eingeschaltet, läuft ein Zeittakt von 200 ms:
5 Aufweckungen pro Sekunde dazu, je Takt sechs kleine Rechtecke (6×6 Pixel,
36 Pixel) neu gezeichnet. Das sind 13 zusätzliche Aufweckungen pro 2 s und
rund 8.400 zusätzliche Pixel pro Sekunde. Beim Sperren wird der Takt
gelöscht, beim Entsperren nur bei „An“ neu angelegt. Die Gast-Wakeups aus
0.4.5 (103 pro 10 s im Leerlauf) wurden nicht neu gegen 0.4.9 gemessen,
weil die Serial-Logs der E2E-Läufe Eingaben und Dialoge enthalten; der
Host-Benchmark ist der Vergleich auf demselben Stand.

## 0.5.0: Fenster und Taskleiste (Leerlauf, drei Fenster, Ziehen)

Der Host-Benchmark (`tests/bench_host.sh`) hat seit 0.5.0 drei Phasen: 2 s
Leerlauf mit einem Fenster, dann drei geöffnete Fenster (System,
Einstellungen, Hilfe) mit 0,8 s Einschwingen und 2 s Leerlauf, danach 1 s
Ziehen eines Fensters mit drei offenen Fenstern (Zeigerschritt alle 25 ms,
Neuzeichnen pro Schritt). Der Leerlauf-Timeout wurde von 100 ms auf 150 ms
angehoben, damit die Aufweckungen sicher unter der Vorgabe von 22 pro 2 s
bleiben; der 200-ms-Takt läuft weiterhin nur bei aktivierter Animation.

CI-Lauf 52 (Commit a9ba5ab, `ubuntu-24.04`-Runner), Animation aus (Standard):

| Messgröße | Wert |
| --- | ---: |
| Leerlauf, 1 Fenster: Aufweckvorgänge / Flushes / Pixel / RSS | 18 / 6 / 72.176 / 7292 kB |
| Leerlauf, 3 Fenster: Aufweckvorgänge / Flushes / Pixel / RSS | 16 / 6 / 72.176 / 7400 kB |
| Ziehen, 3 Fenster: Aufweckvorgänge / Flushes / Pixel / RSS / Schritte | 39 / 47 / 8.407.768 / 7412 kB / 37 |

Animation an (`-DVALEOS_BENCH_ANIM`, 200-ms-Takt), gleicher Lauf:

| Messgröße | Wert |
| --- | ---: |
| Leerlauf, 1 Fenster: Aufweckvorgänge / Flushes / Pixel / RSS | 32 / 66 / 89.006 / 7312 kB |
| Leerlauf, 3 Fenster: Aufweckvorgänge / Flushes / Pixel / RSS | 34 / 66 / 89.006 / 7388 kB |
| Ziehen, 3 Fenster: Aufweckvorgänge / Flushes / Pixel / RSS / Schritte | 47 / 77 / 8.416.183 / 7400 kB / 35 |

Vergleich mit 0.4.9 auf dem Arbeitsrechner (Freebuff-VM, gleiche Phasen):
Leerlauf aus 18 (0.4.9: 22), drei Fenster aus 18 (neu), Ziehen 39 (neu);
Animation an 36 / 35 / 46 (0.4.9: 35). Die Werte schwanken zwischen
Läufen um ±2 Aufweckungen; mit und ohne Animation bleibt der Leerlauf
unter 22 (aus) bzw. bei rund 32–36 (an). Drei offene Fenster kosten im
Leerlauf keine zusätzlichen Aufweckungen (6 Flushes in 2 s, davon 2
Uhr-/Status-Updates). Beim Ziehen wird pro Zeigerschritt genau einmal neu
gezeichnet (47 Flushes in 1 s), die Aufweckvorgänge kommen vom 25-ms-Takt.


## Vor 0.1.0-beta.1: Benachrichtigungen und Einstellungen (0.5.1)

Kein neuer Dauer-Timer: Das Benachrichtigungszentrum wird nur bei Bedarf
gebaut, der Toast-Timer existiert nur, solange ein Toast sichtbar ist, und
die Uhr prüft Netzstatus und Leerlauf-Sperre im vorhandenen 1-s-Takt.
Lautsprecherton ist ein einzelner Schreibvorgang auf `/dev/tty1`.
Host-Benchmark nach der Änderung (gleiche Maschine wie 0.5.0, Median aus
drei Läufen, Abweichung ±1 Aufweckung durch die 150-ms-Poll-Grenze):

| Phase | Animation aus | Animation an | Lauf 57 (0.5.0) |
|---|---|---|---|
| Leerlauf, 1 Fenster | 18 Aufweckungen, 6 Flushes | 34–36 Aufweckungen | 18 / 36 |
| Leerlauf, 3 Fenster | 17–19 Aufweckungen | 34–36 Aufweckungen | 18 / 34 |
| Ziehen, 1 s | 38–40 Aufweckungen | 46–47 Aufweckungen | 41 / 46 |

RSS im Leerlauf 7,3 MB, während des Ziehens 7,4 MB (Lauf 57: 7,3/7,4 MB).
Die Zahl der gefluteten Pixel im Leerlauf steigt von 72 176 auf 74 736
(längere Datums-/Uhrzeile in der Statusleiste), die Flushes bleiben bei 6.
Keine Phase ist schlechter als in Lauf 57; die Aufweckungen liegen im
Rahmen der Lauf-zu-Lauf-Schwankung (17–19 statt fest 18).

## Vor 0.1.0-beta.1: Dateien-App (0.5.2)

Die Dateien-App bringt keinen neuen Dauer-Timer mit. Sie zeichnet nur bei
Eingaben neu (Klick, Tippen, Ordnerwechsel) und kostet im Leerlauf nichts,
solange ihr Fenster geschlossen ist. Host-Benchmark aus Lauf 62 (gleicher
Läufertyp wie Lauf 59); die Zahlen sind mit Lauf 60 praktisch identisch.

| Phase | Lauf 59 (0.5.1) | Lauf 62 (0.5.2) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 19 Aufweckungen, 6 Flushes | 19 Aufweckungen, 6 Flushes |
| Leerlauf, 3 Fenster, Animation aus | 19 Aufweckungen, 6 Flushes | 17 Aufweckungen, 6 Flushes |
| geflushte Pixel im Leerlauf | 74 736 | 74 736 |
| Ziehen, 1 s, Animation aus | 40 Aufweckungen, 47 Flushes, 38 Schritte | 40 Aufweckungen, 47 Flushes, 38 Schritte |
| Leerlauf, 1 Fenster, Animation an | 32 Aufweckungen, 66 Flushes | 36 Aufweckungen, 66 Flushes |
| Leerlauf, 3 Fenster, Animation an | 34 Aufweckungen, 66 Flushes | 37 Aufweckungen, 66 Flushes |
| Ziehen, 1 s, Animation an | 47 Aufweckungen, 77 Flushes | 46 Aufweckungen, 77 Flushes |

RSS im Leerlauf 7,4–7,5 MB (Lauf 59: 7,3–7,4 MB), während des Ziehens
7,5 MB. Die rund 0,1 MB mehr sind die statischen Puffer der Dateien-App
(Eintragsliste, Verzeichnis-Cache, Textpuffer); sie werden beim Start
belegt, nicht pro Aktion. Flushes und Pixel sind unverändert, die
Aufweckvorgänge liegen in der bekannten Schwankung von ±2 bis ±4 (Lauf
60: 19/19 aus, 36/37 an). Keine Phase ist messbar schlechter als in
Lauf 59.

## 0.1.0-beta.1 (Lauf 66, Commit b15f92e)

Erster Stand der neuen Beta-Reihe (Nummerierung neu, Inhalt wie 0.5.2 plus
Korrekturen). Host-Benchmark aus Lauf 66 (`ubuntu-24.04`-Runner):

| Phase | Lauf 64 (0.5.2) | Lauf 66 (0.1.0-beta.1) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7376 kB | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7460 kB |
| Leerlauf, 3 Fenster, Animation aus | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7460 kB | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7544 kB |
| Ziehen, 1 s, Animation aus | 39 Aufweckungen, 47 Flushes, 38 Schritte | 41 Aufweckungen, 47 Flushes, 38 Schritte |
| Leerlauf, 1 Fenster, Animation an | 35 Aufweckungen, 66 Flushes, 91 566 Pixel | 36 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Leerlauf, 3 Fenster, Animation an | 35 Aufweckungen, 66 Flushes, 91 566 Pixel | 37 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Ziehen, 1 s, Animation an | 47 Aufweckungen, 77 Flushes, 36 Schritte | 48 Aufweckungen, 77 Flushes, 36 Schritte |

Flushes, Pixel und Schrittweiten sind identisch mit Lauf 64, die
Aufweckvorgänge liegen in der bekannten Schwankung von ±2 bis ±3, der RSS
im Leerlauf bei 7,4–7,5 MB (Lauf 64: 7,4 MB). Die neuen Knopfabstände und
die Mehrfachauswahl ändern nichts am Leerlauf; keine Phase ist messbar
schlechter.

## 0.1.0-beta.2 (Lauf 67, Commit f4e5711)

Neu: PNG-Dekoder in der Dateien-App (nur beim Öffnen eines Bildes aktiv, kein
Dauer-Timer, keine Änderung am Leerlauf). Host-Benchmark aus Lauf 67:

| Phase | Lauf 66 (0.1.0-beta.1) | Lauf 67 (0.1.0-beta.2) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7460 kB | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7420 kB |
| Leerlauf, 3 Fenster, Animation aus | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7544 kB | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7504 kB |
| Ziehen, 1 s, Animation aus | 41 Aufweckungen, 47 Flushes, 38 Schritte | 40 Aufweckungen, 47 Flushes, 38 Schritte |
| Leerlauf, 1 Fenster, Animation an | 36 Aufweckungen, 66 Flushes, 91 566 Pixel | 36 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Leerlauf, 3 Fenster, Animation an | 37 Aufweckungen, 66 Flushes, 91 566 Pixel | 37 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Ziehen, 1 s, Animation an | 48 Aufweckungen, 77 Flushes, 36 Schritte | 48 Aufweckungen, 77 Flushes, 36 Schritte |

Flushes, Pixel und Schrittweiten sind identisch mit Lauf 66; die Aufweckungen
liegen in der Schwankung von ±1 bis ±2, der RSS im Leerlauf bei 7,4–7,5 MB.
Die PNG-Änderung kostet im Leerlauf nichts und verändert keine Phase messbar.

## 0.1.0-beta.3 (Lauf 68, Commit 35cf469)

Neu: Dateien-App mit zwei Fenstern (Zustand pro Fenster) und Drag and Drop
zwischen ihnen. Das Ziehen von Dateien nutzt dieselbe Zeigerbehandlung wie
das Ziehen von Fenstern, ist nur waehrend einer Geste aktiv (kein
Dauer-Timer) und aendert den Leerlauf nicht. Host-Benchmark aus Lauf 68:

| Phase | Lauf 67 (0.1.0-beta.2) | Lauf 68 (0.1.0-beta.3) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7420 kB | 16 Aufweckungen, 6 Flushes, 74 736 Pixel, 7472 kB |
| Leerlauf, 3 Fenster, Animation aus | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7504 kB | 17 Aufweckungen, 6 Flushes, 74 736 Pixel, 7556 kB |
| Ziehen, 1 s, Animation aus | 40 Aufweckungen, 47 Flushes, 38 Schritte | 40 Aufweckungen, 47 Flushes, 37 Schritte |
| Leerlauf, 1 Fenster, Animation an | 36 Aufweckungen, 66 Flushes, 91 566 Pixel | 36 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Leerlauf, 3 Fenster, Animation an | 37 Aufweckungen, 66 Flushes, 91 566 Pixel | 37 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Ziehen, 1 s, Animation an | 48 Aufweckungen, 77 Flushes, 36 Schritte | 49 Aufweckungen, 83 Flushes, 37 Schritte |

Flushes und Pixel im Leerlauf sind identisch mit Lauf 67; die Aufweckungen
liegen in der Schwankung, der RSS im Leerlauf bei 7,4–7,6 MB. Das zweite
Dateien-Fenster und Drag and Drop kosten im Leerlauf nichts und veraendern
keine Phase messbar.

## 0.1.0-beta.4 (Lauf 70, Commit 7e62fb4)

Neu: Rueckgaengig fuer Verschieben und Kopieren, Auswahl-Erhalt beim
Neuladen und kleine Korrekturen in der Dateien-App. Kein neuer Timer, keine
Aenderung am Leerlauf. Host-Benchmark aus Lauf 70:

| Phase | Lauf 68 (0.1.0-beta.3) | Lauf 70 (0.1.0-beta.4) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 16 Aufweckungen, 6 Flushes, 74 736 Pixel, 7472 kB | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7296 kB |
| Leerlauf, 3 Fenster, Animation aus | 17 Aufweckungen, 6 Flushes, 74 736 Pixel, 7556 kB | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7380 kB |
| Ziehen, 1 s, Animation aus | 40 Aufweckungen, 47 Flushes, 37 Schritte | 39 Aufweckungen, 47 Flushes, 37 Schritte |
| Leerlauf, 1 Fenster, Animation an | 36 Aufweckungen, 66 Flushes, 91 566 Pixel | 32 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Leerlauf, 3 Fenster, Animation an | 37 Aufweckungen, 66 Flushes, 91 566 Pixel | 36 Aufweckungen, 72 Flushes, 93 249 Pixel |
| Ziehen, 1 s, Animation an | 49 Aufweckungen, 83 Flushes, 37 Schritte | 45 Aufweckungen, 77 Flushes, 35 Schritte |

Leerlauf mit 1 Fenster: Flushes und Pixel sind identisch mit Lauf 68, die
Aufweckungen liegen in der bekannten Schwankung (16–19), der RSS bei
7,3–7,4 MB. Bei 3 Fenstern mit Animation schwankt die Anzahl der
Animationsbilder (91 566 zu 93 249 Pixel, 66 zu 72 Flushes) wie in
frueheren Laeufen; das ist die Animationsphase, nicht die Dateien-App.
Keine Phase ist gegenueber 0.1.0-beta.3 messbar schlechter.

## 0.1.0-beta.5 (Lauf 72, Commit b18e9d7)

Neu: Rueckgaengig auch fuer Loeschen in den Papierkorb (Strg+Z holt zurueck),
Bestaetigung fuers Leeren des Papierkorbs, relative Pfade fuer Treffer der
rekursiven Suche und Rechtsklick auf das oberste Fenster unter dem Zeiger.
Kein neuer Timer, keine Aenderung am Leerlauf. Host-Benchmark aus Lauf 72:

| Phase | Lauf 70 (0.1.0-beta.4) | Lauf 72 (0.1.0-beta.5) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7296 kB | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7272 kB |
| Leerlauf, 3 Fenster, Animation aus | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7380 kB | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7356 kB |
| Ziehen, 1 s, Animation aus | 39 Aufweckungen, 47 Flushes, 37 Schritte | 39 Aufweckungen, 47 Flushes, 37 Schritte |
| Leerlauf, 1 Fenster, Animation an | 32 Aufweckungen, 66 Flushes, 91 566 Pixel | 33 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Leerlauf, 3 Fenster, Animation an | 36 Aufweckungen, 72 Flushes, 93 249 Pixel | 32 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Ziehen, 1 s, Animation an | 45 Aufweckungen, 77 Flushes, 35 Schritte | 47 Aufweckungen, 77 Flushes, 35 Schritte |

Leerlauf mit 1 Fenster: Flushes und Pixel sind identisch mit Lauf 70, die
Aufweckungen liegen in der bekannten Schwankung (16-19), der RSS bei
7,27-7,36 MB. Auch Ziehen und die Animationsphasen liegen in der Schwankung
frueherer Laeufe. Keine Phase ist gegenueber 0.1.0-beta.4 messbar schlechter.

## 0.1.0-beta.6 (Lauf 74, Commit c2b519f)

Neu: Tastatur-Navigation in der Dateiliste (Pfeile, Pos1/Ende, Umschalt+Pfeil,
Strg+A, Enter, Entf), Undo-Hinweis im Toast nach dem Loeschen in den
Papierkorb und ein geschlossenes Startmenue nach Aufgabenleisten- und
Fensteraktionen. Kein neuer Timer, keine Aenderung am Leerlauf. Host-Benchmark
aus Lauf 74:

| Phase | Lauf 72 (0.1.0-beta.5) | Lauf 74 (0.1.0-beta.6) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7272 kB | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7340 kB |
| Leerlauf, 3 Fenster, Animation aus | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7356 kB | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7424 kB |
| Ziehen, 1 s, Animation aus | 39 Aufweckungen, 47 Flushes, 37 Schritte | 39 Aufweckungen, 47 Flushes, 38 Schritte |
| Leerlauf, 1 Fenster, Animation an | 33 Aufweckungen, 66 Flushes, 91 566 Pixel | 36 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Leerlauf, 3 Fenster, Animation an | 32 Aufweckungen, 66 Flushes, 91 566 Pixel | 36 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Ziehen, 1 s, Animation an | 47 Aufweckungen, 77 Flushes, 35 Schritte | 47 Aufweckungen, 72 Flushes, 35 Schritte |

Leerlauf mit 1 Fenster: Flushes und Pixel sind identisch mit Lauf 72, die
Aufweckungen liegen in der bekannten Schwankung (16-19), der RSS bei
7,34-7,42 MB. Auch Ziehen und die Animationsphasen liegen in der Schwankung
frueherer Laeufe. Keine Phase ist gegenueber 0.1.0-beta.5 messbar schlechter.

## 0.1.0-beta.7 (Lauf 76, Commit 86126d3)

Neu: Papierkorb mit Spalten Dateiname, urspruenglicher Ort und Loeschzeit,
"Endgueltig loeschen" je Eintrag und "Papierkorb leeren" mit Rueckfrage,
Kontextmenue in der Dateiliste per Tastatur (Menuestaste oder Umschalt+F10)
und Korrekturen an Einstellungen und Netzwerk-Fenster. Kein neuer Timer,
keine Aenderung am Leerlauf. Host-Benchmark aus Lauf 76:

| Phase | Lauf 74 (0.1.0-beta.6) | Lauf 76 (0.1.0-beta.7) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7340 kB | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7360 kB |
| Leerlauf, 3 Fenster, Animation aus | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7424 kB | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7444 kB |
| Ziehen, 1 s, Animation aus | 39 Aufweckungen, 47 Flushes, 38 Schritte | 40 Aufweckungen, 47 Flushes, 37 Schritte |
| Leerlauf, 1 Fenster, Animation an | 36 Aufweckungen, 66 Flushes, 91 566 Pixel | 36 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Leerlauf, 3 Fenster, Animation an | 36 Aufweckungen, 66 Flushes, 91 566 Pixel | 36 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Ziehen, 1 s, Animation an | 47 Aufweckungen, 72 Flushes, 35 Schritte | 45 Aufweckungen, 77 Flushes, 35 Schritte |

Leerlauf mit 1 Fenster: Flushes und Pixel sind identisch mit Lauf 74, die
Aufweckungen liegen in der bekannten Schwankung (16-19), der RSS bei
7,36-7,44 MB. Auch Ziehen und die Animationsphasen liegen in der Schwankung
frueherer Laeufe. Keine Phase ist gegenueber 0.1.0-beta.6 messbar schlechter.

## 0.1.0-beta.8 (Lauf 82, Commit 1fbff57)

Neu: Papierkorb-Eintrag gezielt wiederherstellen und Papierkorb-Groesse
(Anzahl und belegter Platz) in der Statuszeile, Kontextmenues per Tastatur
in Einstellungen, Netzwerk, Startmenue-Suche und im Suchfeld der Dateien,
Bildbetrachter (Zoomen, Drehen, naechstes Bild) und Textbetrachter (lange
Dateien, Scrollen) ueberarbeitet, Kontextmenues bleiben in schmalen Fenstern
im Bild. Kein neuer Timer, keine Aenderung am Leerlauf. Host-Benchmark aus
Lauf 82:

| Phase | Lauf 76 (0.1.0-beta.7) | Lauf 82 (0.1.0-beta.8) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7360 kB | 16 Aufweckungen, 6 Flushes, 74 736 Pixel, 7456 kB |
| Leerlauf, 3 Fenster, Animation aus | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7444 kB | 17 Aufweckungen, 6 Flushes, 74 736 Pixel, 7540 kB |
| Ziehen, 1 s, Animation aus | 40 Aufweckungen, 47 Flushes, 37 Schritte | 40 Aufweckungen, 47 Flushes, 38 Schritte |
| Leerlauf, 1 Fenster, Animation an | 36 Aufweckungen, 66 Flushes, 91 566 Pixel | 32 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Leerlauf, 3 Fenster, Animation an | 36 Aufweckungen, 66 Flushes, 91 566 Pixel | 30 Aufweckungen, 69 Flushes, 128 934 Pixel |
| Ziehen, 1 s, Animation an | 45 Aufweckungen, 77 Flushes, 35 Schritte | 44 Aufweckungen, 77 Flushes, 36 Schritte |

Leerlauf mit 1 Fenster: Flushes und Pixel sind identisch mit Lauf 76, die
Aufweckungen liegen in der bekannten Schwankung (16-19), der RSS bei
7,46-7,54 MB. Auch Ziehen und der Leerlauf mit Animation an liegen in der
Schwankung frueherer Laeufe. Einzige Auffaelligkeit: die Phase "Leerlauf,
3 Fenster, Animation an" zeigt in Lauf 82 mehr Flushes und Pixel
(30 Aufweckungen, 69 Flushes, 128 934 Pixel statt 36, 66, 91 566). Der
Code der Animations- und Leerlaufschleife wurde in 0.1.0-beta.8 nicht
geaendert; der Wert wird hier unveraendert berichtet und in kuenftigen
Laeufen beobachtet.

## 0.1.0-beta.9 (Lauf 87, Commit e061a0a)

Neu: Kontextmenues in Einstellungen, Netzwerk und Startmenue-Suche (Platzierung
bei Taskleiste oben, Tastaturfokus, Esc), Umbenennen eines Suchtreffers im
Unterordner, Papierkorb-Wiederherstellung mit fehlenden Unterordnern,
Bildspeicher-Leck im Betrachter, Suche mit leerer Eingabe und doppelten
Suchlaeufen, Mausrad in der Startmenue-Trefferliste; sichtbar: hellere aktive
Titelleiste, Zebra-Zeilen in der Dateiliste, Trefferzaehler ueber der
Startmenue-Trefferliste und ein Tipp bei leerer Ordnersuche. Der
Host-Benchmark wurde nicht umgebaut; die Leerlaufphase flusht jetzt vor der
Messung (`lv_refr_now`), damit offene Neuzeichnen-Arbeit aus der Phase davor
nicht in die Messung faellt. Host-Benchmark aus Lauf 87:

| Phase | Lauf 82 (0.1.0-beta.8) | Lauf 87 (0.1.0-beta.9) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 16 Aufweckungen, 6 Flushes, 74 736 Pixel, 7456 kB | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7344 kB |
| Leerlauf, 3 Fenster, Animation aus | 17 Aufweckungen, 6 Flushes, 74 736 Pixel, 7540 kB | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7428 kB |
| Ziehen, 1 s, Animation aus | 40 Aufweckungen, 47 Flushes, 38 Schritte | 39 Aufweckungen, 47 Flushes, 37 Schritte |
| Leerlauf, 1 Fenster, Animation an | 32 Aufweckungen, 66 Flushes, 91 566 Pixel | 36 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Leerlauf, 3 Fenster, Animation an | 30 Aufweckungen, 69 Flushes, 128 934 Pixel | 36 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Ziehen, 1 s, Animation an | 44 Aufweckungen, 77 Flushes, 36 Schritte | 46 Aufweckungen, 72 Flushes, 35 Schritte |

Leerlauf mit 1 Fenster: Flushes und Pixel sind identisch mit Lauf 82, die
Aufweckungen liegen in der bekannten Schwankung (16-19), der RSS bei
7,34-7,43 MB. Die Phase "Leerlauf, 3 Fenster, Animation an" zeigt wieder die
Werte aus Lauf 76 (36 Aufweckungen, 66 Flushes, 91 566 Pixel). Die Abweichung
aus Lauf 82 (30 Aufweckungen, 69 Flushes, 128 934 Pixel) war kein Rueckschritt
der UI: lokale Wiederholungen mit 3 Fenstern und Animation an ergaben im
selben Host 66 Flushes und 91 566 Pixel vor und nach der Aenderung, und der
Flush vor der Messung (`lv_refr_now`) raeumt offene Neuzeichnen-Arbeit aus der
Phase davor ab. Kein neuer Timer, keine Aenderung an der Leerlaufschleife.
Keine Phase ist gegenueber 0.1.0-beta.8 messbar schlechter.

## 0.1.0-beta.10 (Lauf 95, Commit 83a56ac)

Neu: Tastatureingabe tippt Umlaute und scharfes S als UTF-8, Dateiliste zeigt
einen Sortierbalken unter der aktiven Spalte und hoechstens 512 Zeilen mit
Hinweis darunter, Fenster zeigen beim Ziehen an den Rand einen Einrast-Rahmen,
die Statuszeile hebt eine gefuellte Zwischenablage in Bernstein hervor, Dialoge
reagieren auf Esc und Enter, Papierkorb mit Unterordnern und langer Namen,
Hover-Zustand wird beim Loeschen des Objekts zurueckgesetzt (Absturz nach dem
Neuaufbau des Benachrichtigungszentrums). Der Host-Benchmark wurde nicht
umgebaut; es gibt keine neuen Timer. Host-Benchmark aus Lauf 95:

| Phase | Lauf 87 (0.1.0-beta.9) | Lauf 95 (0.1.0-beta.10) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7344 kB | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7340 kB |
| Leerlauf, 3 Fenster, Animation aus | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7428 kB | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7424 kB |
| Ziehen, 1 s, Animation aus | 39 Aufweckungen, 47 Flushes, 37 Schritte | 38 Aufweckungen, 47 Flushes, 36 Schritte |
| Leerlauf, 1 Fenster, Animation an | 36 Aufweckungen, 66 Flushes, 91 566 Pixel | 36 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Leerlauf, 3 Fenster, Animation an | 36 Aufweckungen, 66 Flushes, 91 566 Pixel | 36 Aufweckungen, 66 Flushes, 91 566 Pixel |
| Ziehen, 1 s, Animation an | 46 Aufweckungen, 72 Flushes, 35 Schritte | 45 Aufweckungen, 77 Flushes, 36 Schritte |

Flushes und Pixel im Leerlauf sind in allen vier Leerlaufphasen identisch mit
Lauf 87; die Aufweckungen liegen in der bekannten Schwankung (18-19 bzw.
unveraendert 36), der RSS bei 7,34-7,46 MB. Die Zieh-Phasen liegen im Rahmen
der frueheren Laeufe (Aufweckungen 38-46, Flushes 47 bzw. 72-77, Schritte
35-37); die neuen Oberflaechen-Elemente (Sortierbalken, Einrast-Rahmen,
Statuszeile) werden nur bei Ereignissen neu gezeichnet und laufen im
Leerlauf nicht mit. Kein neuer Timer, keine Aenderung an der Leerlaufschleife.
Keine Phase ist gegenueber 0.1.0-beta.9 messbar schlechter.

## 0.1.0-beta.11 (Lauf 98, Commit b86f322)

Neu: Alt+Tab zeigt eine Vorschau der offenen Fenster (Miniatur je Eintrag mit
Fensterrechteck, Symbol, Titel, Zustand und Andock-Ziel), Fenster docken
zusaetzlich an den vier Ecken als Viertel an, beim Ziehen zeigt ein Rahmen mit
Beschriftung das Ziel, das Einstellungsfenster hat Theme hell/dunkel/automatisch
(neue helle Palette, Umschreiben der bestehenden Widgets beim Wechsel),
Taskbar-Groessen 40/48/60 px und einen Schalter "Benachrichtigungen erlaubt",
das Startmenue zeigt zuletzt benutzte Apps. Der Host-Benchmark hat zwei neue
Leerlaufphasen: drei angedockte Fenster (linke Haelfte, rechte Haelfte,
Viertel oben links) und zusaetzlich die offene Alt+Tab-Vorschau. Kein neuer
Timer: die Vorschau wird nur beim Oeffnen/Wechseln gezeichnet, die helle
Palette nur beim Umschalten, der Automatikmodus nutzt den vorhandenen
1-s-Uhrtimer. Host-Benchmark aus Lauf 98:

| Phase | Lauf 95 (0.1.0-beta.10) | Lauf 98 (0.1.0-beta.11) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7340 kB | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7376 kB |
| Leerlauf, 3 Fenster, Animation aus | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7424 kB | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7468 kB |
| Ziehen, 1 s, Animation aus | 38 Aufweckungen, 47 Flushes, 36 Schritte | 40 Aufweckungen, 47 Flushes, 37 Schritte |
| Leerlauf, 3 Fenster angedockt, Animation aus | - | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7500 kB |
| Leerlauf, 3 Fenster angedockt + Alt+Tab offen, Animation aus | - | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7508 kB |
| Leerlauf, 1 Fenster, Animation an | 36 Aufweckungen, 66 Flushes, 91 566 Pixel | 36 Aufweckungen, 66 Flushes, 91 566 Pixel, 7360 kB |
| Leerlauf, 3 Fenster, Animation an | 36 Aufweckungen, 66 Flushes, 91 566 Pixel | 37 Aufweckungen, 66 Flushes, 91 566 Pixel, 7460 kB |
| Ziehen, 1 s, Animation an | 45 Aufweckungen, 77 Flushes, 36 Schritte | 44 Aufweckungen, 77 Flushes, 35 Schritte |
| Leerlauf, 3 Fenster angedockt, Animation an | - | 34 Aufweckungen, 66 Flushes, 91 566 Pixel, 7488 kB |
| Leerlauf, 3 Fenster angedockt + Alt+Tab offen, Animation an | - | 35 Aufweckungen, 66 Flushes, 91 566 Pixel, 7492 kB |

Ergebnis: Andocken und Alt+Tab verschlechtern die Leerlaufwerte nicht. Mit
Animation aus messen alle drei Leerlaufphasen (3 Fenster, angedockt, angedockt
mit offener Alt+Tab-Vorschau) 19 Aufweckungen, 6 Flushes und 74 736 Pixel; mit
Animation an 34-37 Aufweckungen, 66 Flushes und 91 566 Pixel (vorher 36-37).
Die Aufweckungen liegen in der bekannten Schwankung von 1, Flushes und Pixel
sind identisch mit dem Leerlauf ohne Andocken bzw. mit Lauf 95. Der RSS steigt
in den neuen Phasen um 32-40 kB (Fensterzustand, Vorschaubild-Objekte) und
liegt bei 7,36-7,51 MB. Das Ziehen bleibt im Rahmen frueherer Laeufe
(40/47/37 bzw. 44/77/35). Die neuen Oberflaechen-Elemente werden nur bei
Ereignissen gezeichnet; der Leerlauf hat keine neuen Timer. Der Hinweis-Toast nutzt jetzt einen Einmal-Timer
(`lv_timer_set_repeat_count(..., 1)`): vorher blieb je Toast ein leerer
wiederholender Timer stehen, der die Oberflaeche alle 4,5 s aufweckte.
Ausserdem teilen sich die beiden Dateien-Fenster eine Zwischenablage
(0.1.0-beta.14).

## 0.1.0-beta.12 (Lauf 99, Commit 15285e3)

Neu: Die obere Leiste zeigt den echten Netzwerkstatus (LAN/WLAN, Name,
Signal), einen Lautstaerke-Regler mit Stummschalter, eine Glocke fuer das
Benachrichtigungszentrum und Uhr/Datum mit Kalender. Ein Klick auf den
Netzwerkbereich oeffnet den Schnellzugriff (Netz An/Aus, Lautstaerke, Theme,
Benachrichtigungen), ein Klick auf die Uhr den Monatskalender. Kein neuer
Timer: Netzstatus und Leiste laufen im vorhandenen 1-s-Uhrtakt, und Texte
werden nur geschrieben, wenn sie sich aendern. Der Host-Benchmark misst
zusaetzlich den Leerlauf mit offenem Schnellzugriff und mit offenem Kalender.
Werte aus Lauf 99:

| Phase | Lauf 98 (0.1.0-beta.11) | Lauf 99 (0.1.0-beta.12) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 18 Aufweckungen, 6 Flushes, 74 736 Pixel, 7376 kB | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7528 kB |
| Leerlauf, 3 Fenster, Animation aus | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7468 kB | 16 Aufweckungen, 0 Flushes, 0 Pixel, 7624 kB |
| Ziehen, 1 s, Animation aus | 40 Aufweckungen, 47 Flushes, 37 Schritte | 39 Aufweckungen, 44 Flushes, 37 Schritte |
| Leerlauf, 3 Fenster angedockt, Animation aus | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7500 kB | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7656 kB |
| Leerlauf, 3 Fenster angedockt + Alt+Tab offen, Animation aus | 19 Aufweckungen, 6 Flushes, 74 736 Pixel, 7508 kB | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7660 kB |
| Leerlauf, Schnellzugriff offen, Animation aus | - | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7684 kB |
| Leerlauf, Kalender offen, Animation aus | - | 19 Aufweckungen, 0 Flushes, 0 Pixel, 7688 kB |
| Leerlauf, 1 Fenster, Animation an | 36 Aufweckungen, 66 Flushes, 91 566 Pixel, 7360 kB | 34 Aufweckungen, 66 Flushes, 18 513 Pixel, 7492 kB |
| Leerlauf, 3 Fenster, Animation an | 37 Aufweckungen, 66 Flushes, 91 566 Pixel, 7460 kB | 32 Aufweckungen, 60 Flushes, 16 830 Pixel, 7588 kB |
| Ziehen, 1 s, Animation an | 44 Aufweckungen, 77 Flushes, 35 Schritte | 44 Aufweckungen, 74 Flushes, 35 Schritte |
| Leerlauf, 3 Fenster angedockt, Animation an | 34 Aufweckungen, 66 Flushes, 91 566 Pixel, 7488 kB | 33 Aufweckungen, 60 Flushes, 16 830 Pixel, 7620 kB |
| Leerlauf, 3 Fenster angedockt + Alt+Tab offen, Animation an | 35 Aufweckungen, 66 Flushes, 91 566 Pixel, 7492 kB | 35 Aufweckungen, 60 Flushes, 16 830 Pixel, 7620 kB |
| Leerlauf, Schnellzugriff offen, Animation an | - | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7644 kB |
| Leerlauf, Kalender offen, Animation an | - | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7652 kB |

Ergebnis: Die neue Leiste frisst keine Leistung, sie senkt den Leerlauf sogar.
Mit Animation aus zeichnet der Leerlauf gar nichts mehr (vorher 6 Flushes und
74 736 Pixel in 2 s, weil Uhr-, Datums- und Netztexte jede Sekunde neu gesetzt
wurden). Mit Animation an zeichnen nur noch die sechs Hintergrundpunkte
(16 830 statt 91 566 Pixel in 2 s). Die Aufweckungen bleiben im bekannten
Rahmen von 16-19 (aus) bzw. 32-35 (an); die Streuung von 1-2 Aufweckungen
gibt es auch zwischen Laeufen mit gleichem Code. Schnellzugriff und Kalender
offen zeigen exakt dieselben Leerlaufwerte wie der Desktop ohne Panel, sie
zeichnen also nur beim Oeffnen und beim Klick. Das Ziehen bleibt unveraendert
(39/44/37 bzw. 44/74/35). Der RSS steigt um 0,16-0,19 MB (Regler, Glocke,
Statusobjekte der Leiste; 7,53-7,69 MB). Fuer den Netzstatus kommen pro
Sekunde nur Dateizugriffe auf `/sys/class/net` und `/proc/net/wireless` sowie
ein Wireless-Ioctl hinzu; es entstehen keine neuen Prozesse und keine neuen
Timer.

## 0.1.0-beta.13 (Lauf 100, Commit df0d64d)

Neu: Die Taskleiste bekommt eine Fenster-Vorschau beim Drueberfahren
(Miniatur, Titel, Zustand; gruppierte Liste bei zwei Dateien-Fenstern), ein
Rechtsklick-Menue je Fensterschaltflaeche (Oeffnen, Minimieren, Maximieren,
Schliessen), ein Rechtsklick-Menue auf der freien Taskleiste (Task-Manager,
Taskleisten-Einstellungen, Hinweis zum Anheften), einen flachen
Zustandsbalken je Schaltflaeche (Bernstein/Grau) und ein Task-Manager-Fenster.
Die Vorschau wird nur beim Ueberfahren gebaut und gezeichnet; sie hat keinen
eigenen Timer. Der Host-Benchmark misst zusaetzlich den Leerlauf mit offener
Vorschau (Zeiger ruht auf der System-Schaltflaeche; der Hover-Uebergang der
Schaltflaeche ist vor der Messung abgewartet). Werte aus Lauf 100:

| Phase | Lauf 99 (0.1.0-beta.12) | Lauf 100 (0.1.0-beta.13) |
|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7528 kB | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7504 kB |
| Leerlauf, 3 Fenster, Animation aus | 16 Aufweckungen, 0 Flushes, 0 Pixel, 7624 kB | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7600 kB |
| Ziehen, 1 s, Animation aus | 39 Aufweckungen, 44 Flushes, 37 Schritte | 40 Aufweckungen, 44 Flushes, 37 Schritte |
| Leerlauf, 3 Fenster angedockt, Animation aus | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7656 kB | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7632 kB |
| Leerlauf, 3 Fenster angedockt + Alt+Tab offen, Animation aus | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7660 kB | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7632 kB |
| Leerlauf, Schnellzugriff offen, Animation aus | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7684 kB | 16 Aufweckungen, 0 Flushes, 0 Pixel, 7656 kB |
| Leerlauf, Kalender offen, Animation aus | 19 Aufweckungen, 0 Flushes, 0 Pixel, 7688 kB | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7664 kB |
| Leerlauf, Taskbar-Vorschau offen, Animation aus | - | 19 Aufweckungen, 0 Flushes, 0 Pixel, 7664 kB |
| Leerlauf, 1 Fenster, Animation an | 34 Aufweckungen, 66 Flushes, 18 513 Pixel, 7492 kB | 31 Aufweckungen, 60 Flushes, 16 830 Pixel, 7540 kB |
| Leerlauf, 3 Fenster, Animation an | 32 Aufweckungen, 60 Flushes, 16 830 Pixel, 7588 kB | 31 Aufweckungen, 60 Flushes, 16 830 Pixel, 7636 kB |
| Ziehen, 1 s, Animation an | 44 Aufweckungen, 74 Flushes, 35 Schritte | 44 Aufweckungen, 74 Flushes, 36 Schritte |
| Leerlauf, 3 Fenster angedockt, Animation an | 33 Aufweckungen, 60 Flushes, 16 830 Pixel, 7620 kB | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7668 kB |
| Leerlauf, 3 Fenster angedockt + Alt+Tab offen, Animation an | 35 Aufweckungen, 60 Flushes, 16 830 Pixel, 7620 kB | 35 Aufweckungen, 60 Flushes, 16 830 Pixel, 7668 kB |
| Leerlauf, Schnellzugriff offen, Animation an | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7644 kB | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7688 kB |
| Leerlauf, Kalender offen, Animation an | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7652 kB | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7696 kB |
| Leerlauf, Taskbar-Vorschau offen, Animation an | - | 35 Aufweckungen, 66 Flushes, 18 513 Pixel, 7696 kB |

Ergebnis: Mit Animation aus zeichnet auch die offene Vorschau im Leerlauf
nichts (19 Aufweckungen, 0 Flushes, 0 Pixel in 2 s); die Vorschau wird nur
beim Ueberfahren und beim Klick neu gebaut, nicht im Timer. Mit Animation an
liegen die Werte der Vorschauphase bei 35 Aufweckungen, 66 Flushes und 18 513
Pixeln: die 16 830 Pixel der sechs Hintergrundpunkte plus 1 683 Pixel eines
kurzen Hover-Uebergangs der Schaltflaeche (die uebrigen 60 Flushes sind die
Punkte). Die uebrigen Phasen liegen im Rahmen von Lauf 99 (Aufweckungen 16-19
aus, 31-35 an; Ziehen 40/44/37 bzw. 44/74/36); der RSS bleibt bei 7,50-7,70 MB.
Es gibt keine neuen Timer und keine neuen Prozesse; Rechtsklick-Menue,
Task-Manager und Einstellungs-Reiter zeichnen nur bei Ereignissen.

## 0.1.0-beta.14 (Lauf 101 offen; Host-Werte lokal)

Neu: Wiederherstellung der Partitionstabelle als eigene Seite im Fenster
`Laufwerke` (Liste der Sicherungen, Token-Feld, Knopf `Wiederherstellen`).
Die Seite hat keinen eigenen Timer: die Liste wird beim Oeffnen, bei
`Aktualisieren` und nach einem Lauf neu gebaut; Tippen zeichnet nur das
Token-Feld und den Status um. Das neue Fenster `System` liest `/proc/uptime`
nur beim Oeffnen. Fenster-Groesse und -Position werden in
`/etc/valeos/settings.conf` gemerkt (`win_<name>=...`, ein paar Zeilen) und
beim Ziehen-Ende, Groesse-Aendern, Einrasten und Schliessen leise
geschrieben; das Lesen passiert einmal beim Start. Die neue Seite `Ton &
Leiste` schreibt `settings.conf` bei jedem Klick (kleine Datei, kein Timer,
kein Prozess) und wendet die Aenderung sofort an. Die Dateien-Liste baut
bei einer Auswahlaenderung (Klick, Pfeiltasten, Strg+A) nicht mehr das ganze
Fenster neu, sondern frischt nur die betroffenen Zeilen und die Statuszeile
auf (Host-Probe mit 300 Eintraegen: Klick und Pfeiltasten lassen die
Zeilen-Objekte unveraendert, nur die Bernstein-Markierung wechselt; kein
Zeitwert gemessen). Die Fehlerbehebungen (Taskleistenbreite, Seitenleiste,
Brotkrume, Ruecktaste, Passwortdatei, Installationsplan) aendern weder Timer
noch Prozesse; `valeos-plan.sh` schreibt den Plan ueber eine neue Hilfsdatei
`valeos-plan-env.sh`. Das Restore-Skript laeuft nur auf Klick als eigener
Prozess (wie die uebrigen Skripte ueber `valeosd`).

Der CI-Lauf 101 (QEMU, Lauf mit `iso.yml`) ist noch nicht gelaufen; er
wartet auf das Go fuer den ISO-Lauf. Die Spalte ist deshalb offen. Die
Host-Werte stammen von `tests/bench_host.sh` auf dem Build-Rechner mit dem
Stand von 0.1.0-beta.14 (Animation aus/an, 2 s Leerlauf je Phase) und sind
nicht dieselbe Maschine wie der CI-Runner; der Vergleich mit Lauf 100 zeigt
deshalb vor allem, dass keine Phase aus dem Rahmen faellt.

| Phase | Lauf 100 (0.1.0-beta.13, CI) | 0.1.0-beta.14 (Host, lokal) | Lauf 101 (0.1.0-beta.14, CI) |
|---|---|---|---|
| Leerlauf, 1 Fenster, Animation aus | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7504 kB | 16 Aufweckungen, 0 Flushes, 0 Pixel, 7312 kB | offen |
| Leerlauf, 3 Fenster, Animation aus | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7600 kB | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7404 kB | offen |
| Ziehen, 1 s, Animation aus | 40 Aufweckungen, 44 Flushes, 37 Schritte | 38 Aufweckungen, 44 Flushes, 36 Schritte | offen |
| Leerlauf, 3 Fenster angedockt, Animation aus | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7632 kB | 19 Aufweckungen, 0 Flushes, 0 Pixel, 7436 kB | offen |
| Leerlauf, 3 Fenster angedockt + Alt+Tab offen, Animation aus | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7632 kB | 19 Aufweckungen, 0 Flushes, 0 Pixel, 7436 kB | offen |
| Leerlauf, Schnellzugriff offen, Animation aus | 16 Aufweckungen, 0 Flushes, 0 Pixel, 7656 kB | 19 Aufweckungen, 0 Flushes, 0 Pixel, 7460 kB | offen |
| Leerlauf, Kalender offen, Animation aus | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7664 kB | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7468 kB | offen |
| Leerlauf, Taskbar-Vorschau offen, Animation aus | 19 Aufweckungen, 0 Flushes, 0 Pixel, 7664 kB | 18 Aufweckungen, 0 Flushes, 0 Pixel, 7468 kB | offen |
| Leerlauf, 1 Fenster, Animation an | 31 Aufweckungen, 60 Flushes, 16 830 Pixel, 7540 kB | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7396 kB | offen |
| Leerlauf, 3 Fenster, Animation an | 31 Aufweckungen, 60 Flushes, 16 830 Pixel, 7636 kB | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7488 kB | offen |
| Ziehen, 1 s, Animation an | 44 Aufweckungen, 74 Flushes, 36 Schritte | 44 Aufweckungen, 74 Flushes, 33 Schritte | offen |
| Leerlauf, 3 Fenster angedockt, Animation an | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7668 kB | 35 Aufweckungen, 60 Flushes, 16 830 Pixel, 7520 kB | offen |
| Leerlauf, 3 Fenster angedockt + Alt+Tab offen, Animation an | 35 Aufweckungen, 60 Flushes, 16 830 Pixel, 7668 kB | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7520 kB | offen |
| Leerlauf, Schnellzugriff offen, Animation an | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7688 kB | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7540 kB | offen |
| Leerlauf, Kalender offen, Animation an | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7696 kB | 34 Aufweckungen, 60 Flushes, 16 830 Pixel, 7548 kB | offen |
| Leerlauf, Taskbar-Vorschau offen, Animation an | 35 Aufweckungen, 66 Flushes, 18 513 Pixel, 7696 kB | 32 Aufweckungen, 60 Flushes, 16 830 Pixel, 7548 kB | offen |

Vorlaeufiges Ergebnis (Host): Mit Animation aus bleibt der Leerlauf bei
0 Flushes und 0 Pixeln (16-19 Aufweckungen in 2 s). Mit Animation an liegen
alle Leerlaufphasen bei 60 Flushes und 16 830 Pixeln (die Vorschau in Lauf
100: 66 Flushes, 18 513 Pixel; der Unterschied ist nicht untersucht und
betrifft nur den Hover-Zustand der Schaltflaeche). Das Ziehen
bleibt bei 44 Flushes (38/44/36 aus, 44/74/33 an). Der RSS liegt auf diesem
Rechner bei 7,31-7,55 MB (Lauf 100: 7,50-7,70 MB auf dem CI-Runner). Die
CI-Werte (Lauf 101) und die Startzeit-Marken aus dem Serienprotokoll werden
nach dem naechsten echten ISO-Lauf hier eingetragen.

Nachtrag zur Runde Mehrfachauswahl (0.1.0-beta.14): Der Host-Benchmark
(`tests/bench_host.sh`, Animation aus) blieb lokal im Leerlauf bei 0 Flushes
und 0 Pixeln; die Phasen mit offenem Schnellzugriff, Kalender und Vorschau
liegen wie oben. Mehrfachaktionen in Dateien zeichnen nur waehrend des Laufs
je Eintrag neu (Statuszeile, bernsteinfarben), nicht im Leerlauf. Es gibt
keine neuen Timer.

Nachtrag zur Runde Dateisuche (0.1.0-beta.14): Der Host-Benchmark
(`tests/bench_host.sh`, Animation aus) blieb lokal im Leerlauf bei 0 Flushes
und 0 Pixeln; die Phasen mit offenem Schnellzugriff, Kalender und Vorschau
liegen wie oben. Die Suche fuegt keinen Timer hinzu; sie zeichnet nur beim
Tippen und bei der Auswahl neu. Die Tastatureingabe in Suchfeldern erzeugt
im Host-Harness jetzt einen Ordnerscan je Zeichen statt bis zu drei (siehe
Release Notes); eine Zeitmessung auf grossen Ordnern steht aus.

Nachtrag zur Runde Notizen (0.1.0-beta.14): Die Notizen-App fuegt keinen
Timer hinzu; sie zeichnet nur beim Tippen, Speichern, Oeffnen und bei den
Rueckfragen neu, nicht im Leerlauf. Der Textpuffer (64 KiB) liegt statisch
im Shell-Prozess; der Host-Benchmark (`tests/bench_host.sh`) blieb im
Leerlauf bei 0 Flushes und 0 Pixeln, die Phasen mit offenem Schnellzugriff,
Kalender und Vorschau liegen wie oben (34/35 Aufweckungen, 60 Flushes,
16 830 Pixel), RSS 7,61 MB statt 7,57 MB zuvor.

Nachtrag zur Runde Maus (0.1.0-beta.14): Die Maus-Fokuspruefung laeuft nur
beim Druckwechsel (0 -> 1) im vorhandenen Eingabe-Callback und legt keinen
Timer an. Der Host-Benchmark (`tests/bench_host.sh`, Animation aus) blieb im
Leerlauf bei 0 Flushes und 0 Pixeln in den Phasen mit drei Fenstern; die
Phasen mit offenem Schnellzugriff, Kalender und Vorschau liegen wie oben.
Der Maus-Harness (`tests/test_mouse_host.sh`) ist ein reiner Test und nicht
Teil der Messung.

Nachtrag zur Runde Maus 2 (0.1.0-beta.14): Die Korrektur der Mausrad-Richtung
aendert nur das Vorzeichen der Scrollbewegung; sie legt keinen Timer und keine
zusaetzliche Neuzeichnung an. Der Host-Benchmark (`tests/bench_host.sh`,
Animation aus, mit frischer Ausweich-Einstellungsdatei) blieb im Leerlauf bei
0 Flushes und 0 Pixeln in allen Phasen mit drei Fenstern (auch Schnellzugriff,
Kalender und Vorschau); die Startphase liegt wie oben. Die neuen Harness-Laeufe
3 bis 5 (Dateien, Einstellungen, Start/Kontext/Taskleiste) sind reine Tests
und nicht Teil der Messung.

Nachtrag zur Runde Updates (0.1.0-beta.14): Die automatische Update-Pruefung
legt nur einen einmaligen Timer bis zur naechsten faelligen Pruefung an (24 h
nach Erfolg, 10 min nach Fehler); sie zeichnet im Leerlauf nichts neu. Im
Host-Benchmark (`VALEOS_BENCH`) wird der Timer ohne Test-Feed nicht angelegt,
damit die Messung nicht ins Netz greift. Der Host-Benchmark
(`tests/bench_host.sh`, Animation aus) blieb im Leerlauf bei 0 Flushes und
0 Pixeln in allen Drei-Fenster-Phasen; RSS stieg leicht durch den neuen
Fensterplatz (rund 7,62 MB statt 7,61 MB). Der Update-Lauf 6 des Maus-Harness
nutzt einen lokalen HTTP-Server und ist reiner Test, nicht Teil der Messung.

## Grenzen der Messung

- QEMU/TCG-Zeiten sind keine echten Hardware-Zeiten. Die Startzeit unter
  QEMU wird stark von `modprobe` und dem Kernel geprägt; die Optimierung
  betrifft nur ValeOS-eigene Anteile nach dem Framebuffer.
- Der Host-Benchmark nutzt keinen echten Framebuffer und keine echten
  Eingabegeräte; er misst die UI-Schleife, Flush-Aufrufe und RSS.
- RSS ist der Wert des Shell-Prozesses (`VmRSS`), nicht der gesamte
  Systemspeicher.

Nachtrag zur Runde Boot-Wechsel (0.1.0-beta.14): `ui_boot.c` arbeitet nur bei
Aktivierung, Rueckfall und beim Start-Marker auf Dateien; im Leerlauf der
Shell gibt es keinen neuen Timer und keine zusaetzlichen Flushes. Der
Host-Benchmark (`tests/bench_host.sh`, Animation aus) bleibt im Leerlauf bei
0 Flushes und 0 Pixeln in allen Drei-Fenster-Phasen; der Boot-Testordner und
Lauf 7 des Maus-Harness sind reine Tests. Die Initramfs-Auswahl kostet beim
Boot nur Dateizugriffe auf `/boot/valeos` (kein Netz, kein SHA-256 des
grossen Rootfs beim Start).

## Update-Pakete (0.1.0-beta.14, Runde 9)

- Die Paketpruefung laeuft nur auf Klick oder hoechstens einmal pro Tag mit
  Haekchen; im Leerlauf gibt es keinen neuen Timer und keine zusaetzlichen
  Aufweckvorgaenge. `bench_host.sh` bleibt bei 0 Flushes / 0 Pixeln im
  Leerlauf (geprueft nach dieser Runde).
- `tests/host_ui_mouse.c` Modus 9 ist ein Funktionstest, keine
  Performance-Messung; die Pakete im Testfeed sind absichtlich klein.
- Der Paketbau (`tar --zstd`, deterministisch) laeuft einmal im Release-Bau
  und kostet im Betrieb nichts.
