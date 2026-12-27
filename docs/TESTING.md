# ValeOS testen (0.4.3)

Stand: 27.12.2026. Getestet wurde headless in QEMU (SeaBIOS und OVMF/UEFI).

## ISO in einer VM starten (BIOS, empfohlen)

- VM mit 2 GB RAM, 20 GB leerer Platte (RAW/qcow2), ISO als CD/DVD, BIOS/SeaBIOS.
- 5 Sekunden warten oder Enter druecken: "ValeOS 0.4.3 starten".
- Nach dem Start erscheint die Startseite (dunkel, warm, eckig). Die Kacheln
  haben linksbündig Titel und Untertitel, die Fußzeile zeigt "ValeOS 0.4.3".
- Der Mauszeiger ist als Pfeil sichtbar und folgt der Maus.
- Kein Secure Boot. Kein Windows auf der Testplatte noetig.

## Ablauf in der Oberflaeche

1. Kachel "Laufwerke / Installieren" anklicken.
2. Eine Datenpartition auswaehlen und auf "Loeschen" klicken.
3. Im Dialog `LOESCHEN` mit der Bildschirmtastatur tippen, dann bestaetigen.
4. "Installieren" starten: ValeOS kopiert das System, legt EFI- bzw.
   Boot-Partition und GRUB an und zeigt am Ende die Erfolgsseite.
5. Neu starten und die ISO entfernen: das installierte System bootet von
   der Platte und zeigt wieder die Startseite.

Hinweis: Windows-Platten werden erkannt und geschuetzt; eine echte
Windows-Installation startet der Test nicht.

## In einer VM starten (UEFI)

- OVMF/UEFI ohne Secure Boot, ISO als CD/DVD.
- GRUB-Eintrag "ValeOS 0.4.3 starten" waehlen.
- Stand 0.4.3: Der Kernel bootet unter UEFI, der Grafiktreiber ist aktiv und
  Oberflaeche/Shell starten. Die sichtbare Ausgabe unter OVMF ist in QEMU
  jedoch noch nicht bestaetigt (Screenshot blieb auf dem GRUB-Text stehen).
  Der UEFI-Test in der CI ist deshalb nicht blockierend.
- Wenn die Anzeige unter UEFI schwarz bleibt: Eintrag
  "Sichere Grafik (nomodeset)" versuchen.

## Automatische Tests (GitHub Actions)

- QEMU BIOS- und UEFI-Smoke: Live-ISO bootet bis zur Shell.
- QEMU BIOS-E2E: Live-Boot, Loeschen mit Bestaetigung, Installation,
  Erfolgsseite, Neustart ins installierte System ohne ISO (blockierend).
- QEMU UEFI-E2E: derselbe Ablauf mit GPT und ESP (zurzeit nicht blockierend).
- Ein privates Release mit ISO, `.sha256` und dieser Anleitung entsteht nur
  bei gruenem BIOS-E2E-Lauf.

## Was nicht geprueft ist

- Sichtbare UEFI-Ausgabe unter OVMF/QEMU (offen).
- Start von echtem Windows (nur Erkennung und Eintrag).
- VirtualBox headless (im Build-Umfeld nicht verfuegbar).
