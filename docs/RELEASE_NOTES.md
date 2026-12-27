# ValeOS 0.4.6 (Entwurf, nicht veröffentlicht)

Schlankes Alpine-Linux (3.22, Kernel LTS) mit eigener LVGL-Oberfläche auf
dem Framebuffer (kein X11/Wayland), Partitionierung über libparted, Schutz
für erkannte Windows-Partitionen, Löschbestätigung durch Tippen von
`LOESCHEN`, Installation mit GRUB für UEFI und BIOS.

Dieser Entwurf ist nicht als Release veröffentlicht: kein Tag `v0.4.6`,
kein Release-Post. Die Datei beschreibt nur den Stand auf `main`.

Änderungen gegenüber 0.4.5:

- **UEFI-E2E repariert und blockierend:** Der Test scheiterte bisher mit
  „CLICK NOT REGISTERED: install tile“, weil er unter UEFI `virtio-vga`
  benutzte. Der Gast zeichnete über `virtio-gpudrmfb`, aber QEMUs
  `screendump` (8.2) lieferte weiter das alte GRUB-Bild zurück. Der Klick kam
  an, die Screenshot-Prüfung sah aber keine Änderung. Der Test nutzt jetzt
  auch unter UEFI die VGA-Karte (OVMF/QemuVideoDxe, Linux `bochs-drm`), wie
  im BIOS-Lauf. Der UEFI-E2E-Schritt hat kein `continue-on-error` mehr und
  muss grün sein.
- Version 0.4.6. Oberfläche und Verhalten sind gegenüber 0.4.5 unverändert;
  alle Funktionen aus 0.4.5 bleiben.
- Dokumentation: `docs/TESTING.md` beschreibt den UEFI-Test und die
  Einschränkung von QEMU-`screendump` mit `virtio-gpu`.

Bekannte Einschränkungen (offen):

- `virtio-vga`/`virtio-gpu` unter QEMU mit sichtbarem Fenster ist nicht
  getestet; die Screenshot-Aufnahme unter QEMU 8.2 ist auf diesem Pfad
  unzuverlässig.
- Hintergrundbild-Auswahl und freie Akzentfarben folgen als nächstes Stück.
- Animierte Hintergründe: Vorschau mit sechs Punkten; ein volles
  animiertes Hintergrundsystem (wie NyArch) ist nur vorbereitet.
- Sperrbildschirm hat noch keine Passwortabfrage.
- App-Store bleibt Platzhalter (Flathub folgt).
- Kein Start von echtem Windows getestet (nur Erkennung/Eintrag).
- Kein 32-Bit-Build; getestet ist x86_64.
- Kein Tag, kein Release, Repo bleibt privat.
