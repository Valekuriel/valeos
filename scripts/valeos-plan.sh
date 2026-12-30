#!/bin/bash
# Read-only plan. Writes nothing to disk.
set -u
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
DISK="${1:-}"; PART="${2:-}"; MIN=8589934592
ERR() { echo "ERR|$*"; exit 0; }
[[ "$DISK" =~ ^/dev/[A-Za-z0-9._/-]+$ ]] || ERR "Ungueltige Platte"
[[ "$PART" =~ ^[A-Za-z0-9]+$ ]] || ERR "Ungueltige Partition"
MODE=bios; [ -d /sys/firmware/efi ] && MODE=uefi
if [ "$MODE" = uefi ]; then
  sb=$(od -An -tu1 -j4 -N1 /sys/firmware/efi/efivars/SecureBoot-* 2>/dev/null | tr -d ' ')
  [ "${sb:-0}" = "1" ] && ERR "Secure Boot ist aktiv. Bitte im Firmware-Menue ausschalten und neu starten."
fi
scan=$(/usr/lib/valeos/valeos-scan.sh)
line=$(printf '%s\n' "$scan" | awk -F'|' -v d="$DISK" -v p="/dev/$PART" '$1=="PART" && $12==d && $2==p {print; exit}')
[ -n "$line" ] || ERR "Partition nicht gefunden"
IFS='|' read -r _ dev name size fs label uuid start end cls why dsk <<<"$line"
[ "$cls" = "confirm" ] || ERR "Diese Partition ist geschuetzt: $why"
[ "$size" -ge "$MIN" ] || ERR "Zu wenig Platz. Mindestens 8 GiB noetig."
dline=$(printf '%s\n' "$scan" | awk -F'|' -v d="$DISK" '$1=="DISK" && $2==d {print; exit}')
[ -n "$dline" ] || ERR "Platte nicht gefunden"
IFS='|' read -r _ _ model dsize pttype dmode <<<"$dline"
kname=$(basename "$DISK")
lba=$(cat "/sys/block/$kname/queue/logical_block_size" 2>/dev/null || echo 0)
[ "$lba" = "512" ] || ERR "Nur Platten mit 512-Byte-Sektoren werden unterstuetzt."
[ "$pttype" = "gpt" ] || [ "$pttype" = "dos" ] || ERR "Keine unterstuetzte Partitionstabelle (GPT oder MBR noetig)."
if [ "$MODE" = uefi ] && [ "$pttype" != "gpt" ]; then ERR "UEFI mit MBR wird nicht unterstuetzt. Bitte im BIOS-Modus starten."; fi
if printf '%s\n' "$scan" | awk -F'|' -v d="$DISK" '$1=="PART" && $12==d {print $11}' | grep -Eiq 'BitLocker|Dynamischer|RAID|LVM|Verschluesselung'; then ERR "Auf dieser Platte liegen BitLocker-, dynamische, RAID-, LVM- oder verschluesselte Partitionen. Installation gesperrt."; fi
ESP_PATH=""; WIN_PATH=""; WIN_FS=""; WINDOWS=0
while IFS='|' read -r _ pdev pname psize pfs plabel puuid pstart pend pcls preason pdsk; do
  [ "$pdsk" = "$DISK" ] || continue
  if printf '%s' "$preason" | grep -Eq 'EFI-Systempartition|EFI-/Startpartition'; then [ -z "$ESP_PATH" ] && ESP_PATH="$pdev"; fi
  if printf '%s' "$preason" | grep -Eq 'Windows-Systempartition|BitLocker'; then WINDOWS=1; [ "$preason" = "Windows-Systempartition" ] && { WIN_PATH="$pdev"; WIN_FS="$pfs"; }; fi
done <<<"$scan"
if [ "$MODE" = uefi ]; then
  if [ -n "$ESP_PATH" ]; then
    tmp=/run/valeos/espplan; mkdir -p "$tmp"; umount "$tmp" 2>/dev/null || true
    if mount -t vfat -o ro "$ESP_PATH" "$tmp" 2>/dev/null; then [ -e "$tmp/EFI/Microsoft/Boot/bootmgfw.efi" ] && WINDOWS=1; umount "$tmp" 2>/dev/null || true; fi
  elif [ "$WINDOWS" = 1 ]; then ERR "Windows erkannt, aber keine ESP gefunden. Abbruch aus Sicherheitsgruenden."; fi
else
  if [ "$pttype" = "gpt" ]; then
    if ! printf '%s\n' "$scan" | awk -F'|' -v d="$DISK" '$1=="PART" && $12==d {print $11}' | grep -q 'BIOS-Boot-Partition'; then ERR "BIOS mit GPT braucht eine BIOS-Boot-Partition. Bitte UEFI starten oder MBR-Platte verwenden."; fi
  fi
fi
PNUM=$(cat "/sys/class/block/$PART/partition" 2>/dev/null || echo 0)
[ "${PNUM:-0}" -gt 0 ] || ERR "Partitionsnummer nicht lesbar. Abbruch."
HAS_ESP=0; NEW_ESP=0; ESP_START_NEW=0; ESP_END_NEW=0
if [ -n "$ESP_PATH" ]; then HAS_ESP=1; fi
ROOT_START=$start; ROOT_END=$end
if [ "$MODE" = uefi ] && [ "$HAS_ESP" = 0 ]; then
  NEW_ESP=1; HAS_ESP=1
  ESP_START_NEW=$(( ((start + 2047) / 2048) * 2048 ))
  ESP_END_NEW=$(( ESP_START_NEW + 1048575 ))
  ROOT_START=$(( ((ESP_END_NEW + 1 + 2047) / 2048) * 2048 ))
  [ $((ROOT_END - ROOT_START + 1)) -ge $((6 * 1024 * 1024 * 1024 / 512)) ] || ERR "Nach Abzug der 512 MiB ESP bleibt zu wenig Platz fuer ValeOS."
fi
fp=$(printf '%s|%s|%s|%s|%s|%s|%s' "$DISK" "$dsize" "$dev" "$start" "$end" "$fs" "$uuid" | sha256sum | cut -c1-24)
PLANID=$(od -An -N8 -tx1 /dev/urandom | tr -d ' \n')
mkdir -p /run/valeos
# shellcheck source=/dev/null
. "$(dirname "$0")/valeos-plan-env.sh"
write_plan_env "/run/valeos/plan-$PLANID.env" \
  PLANID="$PLANID" DISK="$DISK" DISKNAME="$kname" DSIZE="$dsize" PTTYPE="$pttype" \
  BOOTMODE="$MODE" PARTDEV="$dev" PARTNAME="$PART" PARTNUM="$PNUM" \
  OLD_START="$start" OLD_END="$end" OLD_SIZE="$size" OLD_FS="$fs" \
  OLD_LABEL="$label" OLD_UUID="$uuid" FINGERPRINT="$fp" MODEL="$model" \
  HAS_ESP="$HAS_ESP" NEW_ESP="$NEW_ESP" ESP_PATH="$ESP_PATH" \
  ESP_START_NEW="$ESP_START_NEW" ESP_END_NEW="$ESP_END_NEW" \
  ROOT_START="$ROOT_START" ROOT_END="$ROOT_END" WINDOWS="$WINDOWS" \
  WIN_PATH="$WIN_PATH" WIN_FS="$WIN_FS" || ERR "Plan nicht speicherbar"
hs() { awk -v b="$1" 'BEGIN { if (b>=1073741824) printf "%.1f GiB", b/1073741824; else printf "%.0f MiB", b/1048576 }'; }
if [ "$MODE" = uefi ]; then [ "$NEW_ESP" = 1 ] && boottxt="Neue ESP: 512 MiB (aus der geloeschten Partition)" || boottxt="Vorhandene ESP wird weiterverwendet (nicht formatiert)"; else boottxt="GRUB 2 im MBR (BIOS)"; fi
[ "$WINDOWS" = 1 ] && wintxt="Windows erkannt: System- und Startpartitionen bleiben unangetastet. Ein Windows-Eintrag kommt ins Bootmenue." || wintxt="Kein Windows auf dieser Platte erkannt."
cat <<EOF
OK|$PLANID
Laufwerk: $DISK  ($model, $(hs "$dsize"))
Partition: $dev  ($(hs "$size"), ${fs:-unformatiert}, ${label:-ohne Name})
Aktion: Partition loeschen, danach eine neue ext4-Partition "ValeOS" anlegen.
Platz: $(hs $(( (ROOT_END - ROOT_START + 1) * 512 ))) fuer ValeOS.
Start: $boottxt
$wintxt
Sicherung: Partitionstabelle wird vor der Aenderung gesichert.
Daten auf $dev werden endgueltig geloescht. Eine Sicherung der Partitionstabelle rettet keine Dateien.
EOF
