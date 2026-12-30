#!/bin/bash
# Read-only disk inventory and protection classification.
set -u
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
MIN=8589934592
MODE=bios; [ -d /sys/firmware/efi ] && MODE=uefi
mkdir -p /run/valeos/scanmnt 2>/dev/null || true
raw=$(lsblk -J -b -o NAME,KNAME,PATH,TYPE,SIZE,FSTYPE,LABEL,UUID,PARTTYPE,PARTLABEL,MOUNTPOINT,PTTYPE,MODEL,SERIAL 2>/dev/null) || { echo "NOTE|lsblk fehlgeschlagen"; exit 0; }
if ! printf '%s' "$raw" | jq -e '.blockdevices' >/dev/null 2>&1; then echo "NOTE|Laufwerke nicht lesbar"; exit 0; fi
JQOUT=/run/valeos/scan.lines
if ! printf '%s' "$raw" | jq -r --arg mode "$MODE" '
  .blockdevices[] | select(.type=="disk")
  | select((.size|tonumber) >= 8589934592)
  | select((.fstype // "") != "iso9660")
  | select((.name|startswith("loop"))|not)
  | "DISK|\(.path)|\(((.model // "Laufwerk")|gsub("[|\\n\\r]";" ")))| \(.size)| \((.pttype // "")|gsub("[|\\n\\r]";" "))|\($mode)",
    ((.children // [])[] | select(.type=="part") |
      "RAW|\(.path)|\(.name)|\(.size)|\((.fstype // "")|gsub("[|\\n\\r]";" "))|\((.parttype // "")|gsub("[|\\n\\r]";" "))|\(((.label // .partlabel // "")|tostring)|gsub("[|\\n\\r]";" "))|\(.uuid // "")|\((.mountpoint // "")|gsub("[|\\n\\r]";" "))|\(.kname // .name)")' > "$JQOUT" 2>/dev/null; then
  echo "NOTE|Laufwerke nicht lesbar"; exit 0
fi
mapfile -t lines < "$JQOUT"
DISK=""
if [ "${#lines[@]}" -eq 0 ]; then echo "NOTE|Keine Zielplatte mit mindestens 8 GiB gefunden."; exit 0; fi
for line in "${lines[@]}"; do
  IFS='|' read -r kind a b c d e f g h i <<<"$line"
  if [ "$kind" = "DISK" ]; then DISK="$a"; c="${c//[[:space:]]/}"; d="${d//[[:space:]]/}"; printf 'DISK|%s|%s|%s|%s|%s\n' "$a" "$b" "$c" "$d" "$e"; continue; fi
  dev="$a"; name="$b"; size="$c"; fs="${d,,}"; pt="${e,,}"; label="$f"; uuid="$g"; mnt="$h"; kname="$i"
  [ -n "$DISK" ] || continue
  start=$(cat "/sys/class/block/$kname/start" 2>/dev/null || echo 0)
  cnt=$(cat "/sys/class/block/$kname/size" 2>/dev/null || echo 0)
  end=$((start + cnt - 1))
  cls="protect"; why="Unbekannter Typ"; esp=0
  case "$pt" in c12a7328-f81f-11d2-ba4b-00a0c93ec93b|0xef) esp=1 ;; esac
  if [ "$esp" = 1 ]; then cls="protect"; why="EFI-Systempartition"
  elif [ "$fs" = "vfat" ] || [ "$fs" = "fat" ] || [ "$fs" = "msdos" ]; then
    # A mounted FAT volume (stick, data disk) is in use: protect it (0.1.0-beta.14 fix).
    if [ -n "$mnt" ]; then cls="protect"; why="Eingebunden ($mnt)"
    elif printf '%s' "$label" | grep -Eiq '^(efi|esp|system|boot|valeos_efi)$'; then cls="protect"; why="EFI-/Startpartition"; esp=1; else cls="confirm"; why="Datenpartition (FAT)"; fi
  elif [ "$pt" = "e3c9e316-0b5c-4db8-817d-f92df00215ae" ]; then cls="protect"; why="Microsoft Reserved (MSR)"
  elif [ "$pt" = "de94bba4-06d1-4d40-a16a-bfd50179d6ac" ] || [ "$pt" = "0x27" ] || printf '%s' "$label" | grep -Eiq 'recovery|winre'; then cls="protect"; why="Windows-Wiederherstellung"
  elif [ "$pt" = "5808c8aa-7e8f-42e0-85d2-e1e90434cfb3" ] || [ "$pt" = "af9b60a0-1431-4f62-bc68-3311714a69ad" ] || [ "$pt" = "0x42" ]; then cls="protect"; why="Dynamischer Datentraeger (LDM)"
  elif [ "$pt" = "a19d880f-05fc-4d3b-a006-743f0f84911e" ] || [ "$pt" = "0xfd" ]; then cls="protect"; why="RAID / unbekannter Verbund"
  elif [ "$pt" = "e6d6d379-f507-44c2-a23c-238f2a3df928" ] || [ "$pt" = "0x8e" ]; then cls="protect"; why="LVM"
  elif [ "$pt" = "0x5" ] || [ "$pt" = "0xf" ] || [ "$pt" = "0x85" ]; then cls="protect"; why="Erweiterte Partition"
  elif [ "$pt" = "21686148-6449-6e6f-744e-656564454649" ]; then cls="protect"; why="BIOS-Boot-Partition"
  elif [ "$fs" = "bitlocker" ] || printf '%s' "$label" | grep -Eiq 'bitlocker|winre'; then cls="protect"; why="BitLocker - kein Entsperren"
  elif [ "$fs" = "crypto_luks" ] || [[ "$pt" == 7ffec5c9-* ]] || [[ "$pt" == ca7d7ccb-* ]]; then cls="protect"; why="Fremde Verschluesselung"
  elif [ -n "$mnt" ]; then cls="protect"; why="Eingebunden ($mnt)"
  elif [ "$fs" = "ntfs" ] || [ "$fs" = "ntfs3" ] || [ "$fs" = "fuseblk" ]; then
    if [ "$pt" = "ebd0a0a2-b9e5-4433-87c0-68b6b72699c7" ] || [ "$pt" = "0x7" ] || [ "$pt" = "0x17" ]; then
      tmp=/run/valeos/scanmnt; umount "$tmp" 2>/dev/null || true
      if mount -t ntfs3 -o ro "$dev" "$tmp" 2>/dev/null || mount -t ntfs-3g -o ro "$dev" "$tmp" 2>/dev/null; then
        if [ -d "$tmp/Windows/System32" ] || [ -e "$tmp/bootmgr" ] || [ -d "$tmp/Windows/WinSxS" ] || [ -d "$tmp/Windows" ]; then cls="protect"; why="Windows-Systempartition"; else cls="confirm"; why="Datenpartition (NTFS, ohne Windows-Dateien)"; fi
        sync; umount "$tmp" 2>/dev/null || true
      else cls="protect"; why="NTFS nicht lesbar (gesperrt/unsicher)"; fi
    else cls="protect"; why="Windows-Partition"; fi
  elif [ "$fs" = "ext4" ] || [ "$fs" = "ext3" ] || [ "$fs" = "ext2" ] || [ "$fs" = "btrfs" ] || [ "$fs" = "xfs" ] || [ "$fs" = "f2fs" ] || [ "$fs" = "swap" ]; then cls="confirm"; why="Linux-Partition"
  elif [ "$fs" = "exfat" ] || [ "$fs" = "vfat" ]; then cls="confirm"; why="Datenpartition"
  else cls="protect"; why="Unbekannt / unformatiert"; fi
  if [ "$cls" = "confirm" ] && [ "$size" -lt "$MIN" ]; then cls="protect"; why="Zu klein (mindestens 8 GiB)"; fi
  [ "$start" -gt 0 ] || { cls="protect"; why="Ungueltige Geometrie"; }
  printf 'PART|%s|%s|%s|%s|%s|%s|%s|%s|%s|%s|%s\n' "$dev" "$kname" "$size" "$fs" "$label" "$uuid" "$start" "$end" "$cls" "$why" "$DISK"
done
echo "END"
