# ValeOS testen

Stand: ValeOS 0.3.8, 27.12.2026. Getestet wurde headless in QEMU (BIOS und UEFI),
nicht in VirtualBox und nicht auf echter Hardware.

## ISO herunterladen und pruefen

1. Im privaten GitHub-Repo `Valekuriel/valeos` unter **Releases** das neueste
   Release oeffnen.
2. `valeos-<version>-amd64.iso` und `valeos-<version>-amd64.iso.sha256` laden.
3. Pruefen: `sha256sum -c valeos-<version>-amd64.iso.sha256`

## In einer VM starten (BIOS)

- ISO als CD/DVD einlegen, 20 GB Platte anhaengen, RAM 2 GB, 2 CPUs.
- Secure Boot muss **aus** sein. Der Kernel ist nicht signiert.
- Die Oberflaeche kommt ohne X11/Wayland aus und braucht einen Framebuffer
  (1024x768 oder groesser).
- VirtualBox headless wurde in der Build-Umgebung nicht getestet (kein
  `/dev/vboxdrv`). Bitte melden, falls die Oberflaeche schwarz bleibt: dann im
  ISO-GRUB den Menuepunkt "Sichere Grafik (nomodeset)" waehlen.

## In einer VM starten (UEFI)

- OVMF/UEFI ohne Secure Boot, ISO als CD/DVD. Im UEFI-GRUB startet der erste
  Eintrag automatisch mit `nomodeset`, weil der UEFI-Framebuffer von QEMU mit
  simpledrm sonst schwarz bleibt.

## Ablauf in der Oberflaeche

1. Startseite: **"ValeOS installieren"** klicken.
2. Laufwerke: Laufwerk und Partitionen werden angezeigt. Geschuetzte
   Partitionen (ESP, Windows, Recovery, BitLocker, RAID/LVM, unbekannt) haben
   keinen Loeschen-Knopf.
3. Bei einer loeschbaren Linux-Partition **"LOESCHEN"** klicken. Vorher wird die
   Partitionstabelle gesichert (`/run/valeos/backups/`, Kopie unter
   `/var/lib/valeos/backups`).
4. Auf der Bestaetigungsseite mit der Bildschirmtastatur **`LOESCHEN`** tippen.
   Erst dann wird "LOESCHEN & INSTALLIEREN" aktiv.
5. Bestaetigen. ValeOS formatiert die Partition, entpackt das System, kopiert
   Kernel und Initramfs und installiert GRUB (BIOS in den MBR, UEFI in die ESP
   mit Eintrag `ValeOS` und Fallback `EFI/BOOT/BOOTX64.EFI`).
6. Erfolgsseite "ValeOS ist installiert" mit Protokoll. **"Neu starten"**,
   ISO entfernen bzw. als Zweitmedium lassen, im GRUB **"ValeOS"** waehlen. Das
   installierte System meldet "INSTALLIERT" in der Kopfzeile.

## Was automatisch geprueft wird (GitHub Actions)

- Build des Userlands (statische UI, `valeosd`, `valeosctl`) und ISO-Bau im
  Alpine-3.22-Container.
- QEMU BIOS- und UEFI-Smoke: Live-ISO bootet bis zur Oberflaeche.
- QEMU BIOS-E2E: Live booten, Partition loeschen, `LOESCHEN` tippen,
  installieren, Erfolgsseite, dann ohne ISO vom installierten System booten.
- QEMU UEFI-E2E: derselbe Ablauf mit GPT, neuer ESP und UEFI-GRUB.
- Screenshots und Serienprotokolle stehen als Beweis im Job-Log (Base64-Bloecke
  am Ende des Schritts "Show test evidence in log").

## Bekannte Grenzen

- Kein Secure Boot.
- Windows wird nur erkannt und in das GRUB-Menue eingetragen; ein echter
  Windows-Start wurde ohne Windows-Abbild nicht getestet.
- Andere Grafikkarten als QEMU stdvga (z. B. VirtualBox VBoxVGA) sind ungetestet;
  Notausgang ist `nomodeset`.
- Netzwerk und App-Store (Flathub) sind nur vorbereitet, nicht gebaut.
