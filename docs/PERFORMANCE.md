# ValeOS Performance-Messung (0.4.4 → 0.4.5)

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

## Grenzen der Messung

- QEMU/TCG-Zeiten sind keine echten Hardware-Zeiten. Die Startzeit unter
  QEMU wird stark von `modprobe` und dem Kernel geprägt; die Optimierung
  betrifft nur ValeOS-eigene Anteile nach dem Framebuffer.
- Der Host-Benchmark nutzt keinen echten Framebuffer und keine echten
  Eingabegeräte; er misst die UI-Schleife, Flush-Aufrufe und RSS.
- RSS ist der Wert des Shell-Prozesses (`VmRSS`), nicht der gesamte
  Systemspeicher.
