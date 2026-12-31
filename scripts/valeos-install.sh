#!/bin/bash
# Destructive step. Runs only after confirmation LOESCHEN and a valid plan.
set -u
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
PLANID="${1:-}"; TOKEN="${2:-}"; PWFILE="${3:-}"
LOG=/run/valeos/install.log
mkdir -p /run/valeos/backups /run/valeos
: > "$LOG"
log() { printf '%s\n' "$*" | tee -a "$LOG" >/dev/null; }
fail() {
  log "FEHLER: $*"
  if [ -c /dev/ttyS0 ]; then { echo "valeos-install: FEHLER: $*"; tail -n 20 "$LOG"; } > /dev/ttyS0 2>/dev/null || true; fi
  sync
  echo "ERR|$* Bitte Protokoll pruefen: $LOG"
  exit 0
}
run() { log "+ $*"; "$@" >> "$LOG" 2>&1 || fail "Schritt fehlgeschlagen: $1"; }
[[ "$PLANID" =~ ^[0-9a-f]{16}$ ]] || { echo "ERR|Ungueltiger Plan"; exit 0; }
[ "$TOKEN" = "LOESCHEN" ] || { echo "ERR|Bestaetigung fehlt"; exit 0; }
PFILE="/run/valeos/plan-$PLANID.env"
[ -f "$PFILE" ] || { echo "ERR|Plan abgelaufen. Bitte neu waehlen."; exit 0; }
# Login password for the installed system: read from the root-only handoff
# file and remove it at once. It is never logged and only stored as a hash.
PW=""
if [ -n "$PWFILE" ] && [ -f "$PWFILE" ]; then
  PW="$(cat "$PWFILE")"
  rm -f "$PWFILE"
fi
POLICY_FILE="${VALEOS_SECURITY_POLICY:-/usr/lib/valeos/security-policy.conf}"
PW_MIN=4
if [ -r "$POLICY_FILE" ]; then
  while IFS= read -r pline; do
    case "$pline" in
      password_min_length=*)
        pv="${pline#*=}"
        case "$pv" in
          ''|*[!0-9]*) ;;
          *) if [ "$pv" -ge 4 ] && [ "$pv" -le 64 ]; then PW_MIN="$pv"; fi ;;
        esac
        ;;
    esac
  done < "$POLICY_FILE"
fi
# The password is optional: empty means the installed system forces no login.
if [ -n "$PW" ]; then
  [ "${#PW}" -ge "$PW_MIN" ] && [ "${#PW}" -le 64 ] || fail "Anmeldepasswort ist zu kurz ($PW_MIN bis 64 Zeichen) oder zu lang."
  case "$PW" in *[!\ -~]*) fail "Anmeldepasswort enthaelt ungueltige Zeichen." ;; esac
fi
# shellcheck disable=SC1090
source "$PFILE"
log "ValeOS $PLANID: $(date -u +%FT%TZ) auf $DISK, Partition $PARTDEV"
command -v parted >/dev/null || fail "parted fehlt"
command -v mkfs.ext4 >/dev/null || fail "mkfs.ext4 fehlt"
command -v grub-install >/dev/null || fail "grub-install fehlt"
# 1. revalidate the world
SCAN=$(/usr/lib/valeos/valeos-scan.sh)
NOW=$(printf '%s\n' "$SCAN" | awk -F'|' -v d="$DISK" -v p="$PARTDEV" '$1=="PART" && $12==d && $2==p {print; exit}')
[ -n "$NOW" ] || fail "Die gewaehlte Partition existiert nicht mehr."
IFS='|' read -r _ n_dev n_name n_size n_fs n_label n_uuid n_start n_end n_cls n_why _ <<<"$NOW"
[ "$n_start" = "$OLD_START" ] && [ "$n_end" = "$OLD_END" ] && [ "$n_uuid" = "$OLD_UUID" ] || fail "Die Partition hat sich seit der Vorschau geaendert. Abbruch."
[ "$n_cls" = "confirm" ] || fail "Schutzklasse hat sich geaendert: $n_why"
[ "$(cat /sys/class/block/$PARTNAME/partition 2>/dev/null || echo 0)" = "$PARTNUM" ] || fail "Partitionsnummer hat sich geaendert."
(cur=$(lsblk -n -o MOUNTPOINT "$DISK" 2>/dev/null | grep -v '^$' | head -1); [ -z "$cur" ]) || fail "Auf der Zielplatte ist noch etwas eingebunden: $cur"
if [ "$BOOTMODE" = uefi ]; then
  sb=$(od -An -tu1 -j4 -N1 /sys/firmware/efi/efivars/SecureBoot-* 2>/dev/null | tr -d ' ')
  [ "${sb:-0}" = "1" ] && fail "Secure Boot ist aktiv. Bitte ausschalten."
fi
log "Neustart-Pruefung bestanden: $n_dev $n_start..$n_end ($n_fs)"
# 2. backup partition table before any write
TS=$(date -u +%Y%m%dT%H%M%SZ)
BDIR=/run/valeos/backups
BASE="$BDIR/$DISKNAME-$TS"
log "+ sfdisk --dump $DISK"
sfdisk --dump "$DISK" > "$BASE.sfdisk" 2>>"$LOG" || fail "sfdisk-Sicherung fehlgeschlagen"
SECTORS=$(blockdev --getsz "$DISK") || fail "Plattengroesse nicht lesbar"
run dd if="$DISK" of="$BASE-head.bin" bs=512 count=2048 status=none
TAIL=$((SECTORS > 4096 ? SECTORS - 2048 : 0))
[ "$TAIL" -gt 0 ] && run dd if="$DISK" of="$BASE-tail.bin" bs=512 skip="$TAIL" count=2048 status=none
sc=$(sha256sum "$BASE.sfdisk" | awk '{print $1}')
# Model and serial come from the device. Strip control characters (newlines)
# and limit the length, so they cannot add extra key=value lines to the
# metadata that valeos-restore.sh trusts (0.1.0-beta.14).
META_MODEL=$(printf '%s' "${MODEL:-unknown}" | tr -d '\000-\037' | cut -c1-80)
META_SERIAL=$(cat "/sys/block/$DISKNAME/device/serial" 2>/dev/null | tr -d '\000-\037' | cut -c1-80)
[ -n "$META_SERIAL" ] || META_SERIAL=unknown
cat > "$BASE.meta" <<EOF
disk=$DISK
model=$META_MODEL
serial=$META_SERIAL
sectors=$SECTORS
sector_size=512
time=$TS
plan=$PLANID
sfdisk_sha256=$sc
note=Partition table only. Files are NOT backed up.
EOF
run sync
log "Partitionstabelle gesichert: $BASE.*"
# persistent copy of backup on an existing ESP
BK_PERSIST=""
if [ "$HAS_ESP" = 1 ] && [ "$NEW_ESP" = 0 ]; then
  mkdir -p /run/valeos/esp-bk
  if mount -t vfat -o rw "$ESP_PATH" /run/valeos/esp-bk >>"$LOG" 2>&1; then
    mkdir -p /run/valeos/esp-bk/EFI/ValeOS/backups
    cp "$BASE"* /run/valeos/esp-bk/EFI/ValeOS/backups/ >>"$LOG" 2>&1 && BK_PERSIST="ESP:/EFI/ValeOS/backups"
    sync; umount /run/valeos/esp-bk >>"$LOG" 2>&1 || true
  fi
fi
# 3. edit the partition table (libparted via parted)
run parted -s "$DISK" unit s rm "$PARTNUM"
if [ "$BOOTMODE" = uefi ] && [ "$NEW_ESP" = 1 ]; then
  if [ "$PTTYPE" = gpt ]; then
    run parted -s "$DISK" unit s mkpart "ValeOS-EFI" fat32 "${ESP_START_NEW}s" "${ESP_END_NEW}s"
    ESP_NUM=$(lsblk -J -b -o PATH,TYPE,START "$DISK" | jq -r --argjson s "$ESP_START_NEW" '.. | objects | select(.type?=="part" and ((.start|tonumber)==$s)) | .path' | head -1)
    [ -n "$ESP_NUM" ] || fail "Neue ESP nicht gefunden"
    PN=$(lsblk -n -o PARTN "$ESP_NUM" | tr -d ' ')
    run parted -s "$DISK" set "$PN" esp on
  else fail "UEFI mit MBR ist nicht erlaubt"; fi
fi
if [ "$PTTYPE" = gpt ]; then
  run parted -s "$DISK" unit s mkpart "ValeOS" ext4 "${ROOT_START}s" "${ROOT_END}s"
else
  run parted -s "$DISK" unit s mkpart primary ext4 "${ROOT_START}s" "${ROOT_END}s"
fi
run partprobe "$DISK"
sleep 2; mdev -s 2>/dev/null || true
find_by_start() { lsblk -J -b -o PATH,TYPE,START "$DISK" | jq -r --argjson s "$1" '.. | objects | select(.type?=="part" and ((.start|tonumber)==$s)) | .path' | head -1; }
ROOTDEV=$(find_by_start "$ROOT_START"); [ -n "$ROOTDEV" ] || fail "Neue ValeOS-Partition nicht gefunden"
log "Neue Partition: $ROOTDEV"
if [ "$NEW_ESP" = 1 ]; then
  ESP_PATH=$(find_by_start "$ESP_START_NEW"); [ -n "$ESP_PATH" ] || fail "Neue ESP nicht gefunden"
  run mkfs.vfat -F32 -n VALEOS_EFI "$ESP_PATH"
fi
run mkfs.ext4 -F -L ValeOS "$ROOTDEV"
run mkdir -p /mnt/valeos
run mount "$ROOTDEV" /mnt/valeos
ROOT_UUID=$(blkid -s UUID -o value "$ROOTDEV"); [ -n "$ROOT_UUID" ] || fail "Root-UUID nicht lesbar"
# 4. install system files
ROOTFS_TAR=/iso/valeos/rootfs.tar
[ -f "$ROOTFS_TAR" ] || fail "rootfs.tar nicht gefunden. Live-ISO unvollstaendig?"
run tar -xpf "$ROOTFS_TAR" -C /mnt/valeos
mkdir -p /mnt/valeos/boot /mnt/valeos/boot/efi /mnt/valeos/boot/valeos/slots /mnt/valeos/var/lib/valeos/backups
cp /iso/valeos/vmlinuz-lts /mnt/valeos/boot/vmlinuz-lts || fail "Kernel nicht kopierbar"
cp /iso/valeos/initramfs.img /mnt/valeos/boot/initramfs.img || fail "Initramfs nicht kopierbar"
cp "$BASE"* /mnt/valeos/var/lib/valeos/backups/ || fail "Sicherung nicht kopierbar"
mkdir -p /mnt/valeos/etc/valeos
# Privacy and update switches chosen in the installer live in settings.conf;
# copy the live-session file (fallbacks: /run, /tmp) into the installed system.
for sf in /etc/valeos/settings.conf /run/valeos/settings.conf /tmp/valeos-settings.conf; do
  if [ -f "$sf" ]; then cp "$sf" /mnt/valeos/etc/valeos/settings.conf || true; break; fi
done
INSTALLED_VERSION=$(cat /mnt/valeos/etc/valeos/version 2>/dev/null || echo unknown)
cat > /mnt/valeos/etc/valeos/install.json <<EOF
{"version":"$INSTALLED_VERSION","installed_utc":"$TS","disk":"$DISK","partition":"$ROOTDEV","root_uuid":"$ROOT_UUID","boot_mode":"$BOOTMODE","source":"live-iso"}
EOF
# Login password: same source as the installer prompt (no extra secret). Only a
# salted iterated SHA-256 hash is written; the live default is overwritten.
# Empty password: remove the live default and force no login at all.
if [ -n "$PW" ]; then
  if ! printf '%s' "$PW" | /usr/bin/valeos-passwd hash > /mnt/valeos/etc/valeos/login.conf 2>>"$LOG"; then
    PW=""; rm -f /mnt/valeos/etc/valeos/login.conf
    fail "Anmeldepasswort konnte nicht gespeichert werden."
  fi
  chmod 0600 /mnt/valeos/etc/valeos/login.conf
  PW=""
  log "Anmeldepasswort als Hash gespeichert: /etc/valeos/login.conf"
else
  rm -f /mnt/valeos/etc/valeos/login.conf
  log "Kein Anmeldepasswort gesetzt: kein Login-Zwang."
fi
cat > /mnt/valeos/etc/fstab <<EOF
UUID=$ROOT_UUID  /  ext4  defaults  0 1
EOF
if [ "$HAS_ESP" = 1 ]; then
  ESP_UUID=$(blkid -s UUID -o value "$ESP_PATH" 2>/dev/null || true)
  [ -n "$ESP_UUID" ] && echo "UUID=$ESP_UUID  /boot/efi  vfat  umask=0077  0 2" >> /mnt/valeos/etc/fstab
fi
# 5. bootloader
BOOT_OK=0; BOOT_NOTE=""
if [ "$BOOTMODE" = uefi ]; then
  run mount -t vfat "$ESP_PATH" /mnt/valeos/boot/efi
  if grub-install --target=x86_64-efi --efi-directory=/mnt/valeos/boot/efi --boot-directory=/mnt/valeos/boot --bootloader-id=ValeOS --recheck --no-floppy >>"$LOG" 2>&1; then
    BOOT_OK=1; BOOT_NOTE="GRUB UEFI in /EFI/ValeOS, NVRAM-Eintrag ValeOS"
  else
    log "grub-install UEFI mit NVRAM fehlgeschlagen, versuche ohne NVRAM"
    if grub-install --target=x86_64-efi --efi-directory=/mnt/valeos/boot/efi --boot-directory=/mnt/valeos/boot --bootloader-id=ValeOS --recheck --no-floppy --no-nvram >>"$LOG" 2>&1; then
      BOOT_OK=1; BOOT_NOTE="GRUB UEFI in /EFI/ValeOS (ohne NVRAM)"
      ESP_PN=$(lsblk -n -o PARTN "$ESP_PATH" | tr -d ' ')
      efibootmgr -c -d "$DISK" -p "$ESP_PN" -L ValeOS -l '\EFI\ValeOS\grubx64.efi' >>"$LOG" 2>&1 && BOOT_NOTE="GRUB UEFI in /EFI/ValeOS, NVRAM-Eintrag ValeOS" || log "efibootmgr fehlgeschlagen"
    fi
  fi
  if [ "$BOOT_OK" = 1 ] && [ "$WINDOWS" = 0 ] && [ "$NEW_ESP" = 1 ]; then
    mkdir -p /mnt/valeos/boot/efi/EFI/BOOT
    cp /mnt/valeos/boot/efi/EFI/ValeOS/grubx64.efi /mnt/valeos/boot/efi/EFI/BOOT/BOOTX64.EFI >>"$LOG" 2>&1 && BOOT_NOTE="$BOOT_NOTE, Fallback BOOTX64.EFI"
  fi
else
  if grub-install --target=i386-pc --boot-directory=/mnt/valeos/boot --recheck "$DISK" >>"$LOG" 2>&1; then
    BOOT_OK=1; BOOT_NOTE="GRUB BIOS im MBR von $DISK"
  fi
fi
[ "$BOOT_OK" = 1 ] || fail "Bootloader konnte nicht installiert werden. Die neue Partition existiert bereits; Protokoll: $LOG"
# Windows entry + os-prober cross-check
WIN_ENTRY=""
os-prober >>"$LOG" 2>&1 || true
if [ "$WINDOWS" = 1 ]; then
  if [ "$BOOTMODE" = uefi ] && [ -n "$ESP_UUID" ]; then
    WIN_ENTRY=$(cat <<EOF

menuentry "Windows Boot Manager" {
  insmod part_gpt
  insmod fat
  insmod chain
  search --no-floppy --fs-uuid --set=root $ESP_UUID
  chainloader /EFI/Microsoft/Boot/bootmgfw.efi
}
EOF
)
    BOOT_NOTE="$BOOT_NOTE, Windows-Eintrag (bootmgfw.efi)"
  elif [ "$BOOTMODE" = bios ]; then
    WIN_ENTRY=$(cat <<'EOF'

menuentry "Windows (BIOS)" {
  insmod part_msdos
  insmod ntfs
  insmod chain
  search --no-floppy --file --set=root /bootmgr
  chainloader +1
}
EOF
)
    BOOT_NOTE="$BOOT_NOTE, Windows-Eintrag (bootmgr)"
  fi
fi
mkdir -p /mnt/valeos/boot/grub
cat > /mnt/valeos/boot/grub/grub.cfg <<EOF
set timeout=5
set default=0
insmod part_gpt
insmod part_msdos
insmod ext2
insmod fat
menuentry "ValeOS" {
  search --no-floppy --fs-uuid --set=root $ROOT_UUID
  linux /boot/vmlinuz-lts quiet loglevel=3 vt.global_cursor_default=0 valeos.root=$ROOT_UUID console=ttyS0,115200 fbcon=nodefer initcall_blacklist=simpledrm_platform_driver_init
  initrd /boot/initramfs.img
}
menuentry "ValeOS (Sichere Grafik)" {
  search --no-floppy --fs-uuid --set=root $ROOT_UUID
  linux /boot/vmlinuz-lts nomodeset quiet loglevel=3 vt.global_cursor_default=0 valeos.root=$ROOT_UUID console=ttyS0,115200 fbcon=nodefer initcall_blacklist=simpledrm_platform_driver_init
  initrd /boot/initramfs.img
}
if [ -f /boot/grub/valeos-update.cfg ]; then
  source /boot/grub/valeos-update.cfg
fi
$WIN_ENTRY
EOF
sync
umount /mnt/valeos/boot/efi >>"$LOG" 2>&1 || true
umount /mnt/valeos >>"$LOG" 2>&1 || fail "Aushaengen fehlgeschlagen"
sync
log "FERTIG: root=$ROOTDEV uuid=$ROOT_UUID boot=$BOOT_NOTE backup=$BASE"
cat <<EOF
OK|ValeOS ist installiert.
Root-Partition: $ROOTDEV  (ext4, UUID $ROOT_UUID)
Start: $BOOT_NOTE
Sicherung der Partitionstabelle: $BASE (Kopie: /var/lib/valeos/backups${BK_PERSIST:+, ESP:$BK_PERSIST})
Protokoll: $LOG
Naechster Schritt: "Neu starten". Im Bootmenue erscheint Windows, falls erkannt.
EOF
