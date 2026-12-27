# ValeOS testen

## Voraussetzungen

- Secure Boot aus. Das ISO ist nicht signiert.
- 2 GB RAM, 20 GB freie Platte fuer die Ziel-VM, 8 GB Mindestgroesse der zu loeschenden Partition.
- Fuer echte Windows-Daten: vorher sichern. BitLocker-Schluessel bereithalten. ValeOS verkleinert Windows nicht.

## QEMU (headless)

```sh
qemu-img create -f qcow2 ziel.qcow2 20G
qemu-system-x86_64 -m 2048 -smp 2 -vga std -device usb-tablet -boot d \
  -cdrom valeos-0.1.0-amd64.iso -drive file=ziel.qcow2,if=virtio,format=qcow2
```

UEFI: OVMF einbinden. BIOS: ohne OVMF starten.

## VirtualBox (headless)

```sh
VBoxManage createvm --name ValeOS-Test --ostype Other_64 --register
VBoxManage modifyvm ValeOS-Test --memory 2048 --cpus 2 --firmware efi --vram 64 --nic1 none
VBoxManage createmedium disk --filename ziel.vdi --size 20480
VBoxManage storagectl ValeOS-Test --name SATA --add sata
VBoxManage storageattach ValeOS-Test --storagectl SATA --port 0 --device 0 --type hdd --medium ziel.vdi
VBoxManage storageattach ValeOS-Test --storagectl SATA --port 1 --device 0 --type dvddrive --medium valeos-0.1.0-amd64.iso
VBoxManage setextradata ValeOS-Test VBoxInternal2/EfiGraphicsResolution 1024x768
VBoxManage startvm ValeOS-Test --type headless
```

Fuer BIOS-Test `--firmware bios` verwenden. Kein Fenster, kein Host-Zeiger.

## Ablauf

1. Startseite: "ValeOS installieren".
2. Platte und loeschbare Partition waehlen. Geschuetzte Zeilen haben keine Loeschtaste.
3. Zusammenfassung pruefen, mit der Bildschirmtastatur `LOESCHEN` tippen.
4. "LOESCHEN & INSTALLIEREN" klicken. Warten. Danach "Neu starten".
5. ISO auswerfen bzw. als Zweitmedium lassen. Bootmenue: ValeOS und ggf. Windows.

Sicherung der Partitionstabelle: `/var/lib/valeos/backups/` auf der neuen Root-Partition, zusaetzlich im RAM unter `/run/valeos/backups/` und auf einer vorhandenen ESP unter `/EFI/ValeOS/backups/`.
