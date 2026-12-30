#!/bin/bash
# Restore a partition-table backup that valeos-install.sh wrote before it
# touched the disk (0.1.0-beta.14). The backup holds the sfdisk dump and the
# first and last 2048 sectors (1 MiB) of the disk. Files are not restored.
# Runs only through valeosd with the confirmation token WIEDERHERSTELLEN.
# Arguments: $1 backup name (e.g. sda-20261229T120000Z), $2 token.
set -u
TESTMODE="${VALEOS_RESTORE_TEST:-0}"
if [ "$TESTMODE" != 1 ]; then
  export PATH=/usr/sbin:/usr/bin:/sbin:/bin
fi
NAME="${1:-}"; TOKEN="${2:-}"
LOG="${VALEOS_RESTORE_LOG:-/run/valeos/restore.log}"
BACKUP_DIRS="${VALEOS_RESTORE_DIRS:-/run/valeos/backups /var/lib/valeos/backups}"
mkdir -p "$(dirname "$LOG")" 2>/dev/null || true
: > "$LOG"
log() { printf '%s\n' "$*" | tee -a "$LOG" >/dev/null; }
fail() {
  log "FEHLER: $*"
  sync
  echo "ERR|$* Protokoll: $LOG"
  exit 0
}
run() { log "+ $*"; "$@" >> "$LOG" 2>&1 || fail "Schritt fehlgeschlagen: $1"; }

[[ "$NAME" =~ ^[A-Za-z0-9][A-Za-z0-9._-]{0,79}$ ]] || { echo "ERR|Ungueltiger Name der Sicherung. Protokoll: $LOG"; exit 0; }
[ "$TOKEN" = "WIEDERHERSTELLEN" ] || { echo "ERR|Bestaetigung fehlt. Bitte WIEDERHERSTELLEN eingeben."; exit 0; }
command -v sfdisk >/dev/null || fail "sfdisk fehlt"

# 1. find the backup: live session (RAM) first, then the installed system
BASE=""
# shellcheck disable=SC2086
for d in $BACKUP_DIRS; do
  if [ -f "$d/$NAME.meta" ]; then BASE="$d/$NAME"; break; fi
done
[ -n "$BASE" ] || fail "Sicherung nicht gefunden: $NAME"

meta_get() { sed -n "s/^$1=//p" "$BASE.meta" 2>/dev/null | head -n 1; }
DISK=$(meta_get disk); SERIAL=$(meta_get serial)
SECTORS=$(meta_get sectors | sed -E 's/^0+([0-9])/\1/')
SHA=$(meta_get sfdisk_sha256); STAMP=$(meta_get time)
log "Sicherung $NAME ($BASE): Platte $DISK, $SECTORS Sektoren, Zeit $STAMP"

# 2. check the backup itself before touching anything
if [ "$TESTMODE" = 1 ]; then
  # Test mode: the disk is a regular image file on the host.
  [[ "$DISK" =~ ^/[A-Za-z0-9/_.-]+$ ]] && [[ "$DISK" != *..* ]] || fail "Ungueltige Platte in der Sicherung"
else
  [[ "$DISK" =~ ^/dev/[A-Za-z0-9/_.-]+$ ]] && [[ "$DISK" != *..* ]] || fail "Ungueltige Platte in der Sicherung"
fi
[[ "$SECTORS" =~ ^[0-9]+$ ]] && [ "$SECTORS" -gt 4096 ] || fail "Ungueltige Groesse in der Sicherung"
[[ "$SHA" =~ ^[0-9a-f]{64}$ ]] || fail "Ungueltige Pruefsumme in der Sicherung"
[ -f "$BASE.sfdisk" ] || fail "Sicherung unvollstaendig: $BASE.sfdisk fehlt"
[ -f "$BASE-head.bin" ] || fail "Sicherung unvollstaendig: $BASE-head.bin fehlt"
TAIL=$((SECTORS - 2048))
if [ "$SECTORS" -gt 4096 ] && [ ! -f "$BASE-tail.bin" ]; then fail "Sicherung unvollstaendig: $BASE-tail.bin fehlt"; fi
HSZ=$(wc -c < "$BASE-head.bin" | tr -d ' ')
[ "$HSZ" = 1048576 ] || fail "Sicherung beschaedigt: Kopfbereich hat $HSZ Byte statt 1048576"
if [ -f "$BASE-tail.bin" ]; then
  TSZ=$(wc -c < "$BASE-tail.bin" | tr -d ' ')
  [ "$TSZ" = 1048576 ] || fail "Sicherung beschaedigt: Fussbereich hat $TSZ Byte statt 1048576"
fi
got_sha=$(sha256sum "$BASE.sfdisk" | awk '{print $1}')
[ "$got_sha" = "$SHA" ] || fail "Sicherung beschaedigt: Pruefsumme der Partitionstabelle weicht ab"

# 3. check that the target disk is still the same, empty and unused
if [ "$TESTMODE" != 1 ]; then
  [ -b "$DISK" ] || fail "Platte nicht gefunden: $DISK"
fi
CUR_SECTORS=$(blockdev --getsz "$DISK" 2>/dev/null || echo 0)
[ "$CUR_SECTORS" = "$SECTORS" ] || fail "Platte passt nicht zur Sicherung: $CUR_SECTORS Sektoren statt $SECTORS"
if [ -n "$SERIAL" ] && [ "$SERIAL" != unknown ]; then
  CUR_SERIAL=$(cat "/sys/block/$(basename "$DISK")/device/serial" 2>/dev/null || echo unreadable)
  [ "$CUR_SERIAL" = "$SERIAL" ] || fail "Platte passt nicht zur Sicherung: Seriennummer weicht ab"
fi
MNTS=$(lsblk -n -o MOUNTPOINT "$DISK" 2>/dev/null | sed '/^[[:space:]]*$/d' | head -n 1)
[ -z "$MNTS" ] || fail "Auf der Platte ist noch etwas eingebunden: $MNTS"

# 4. write the old table back: first and last 1 MiB, then the sfdisk table
log "+ dd Kopfbereich nach $DISK"
dd if="$BASE-head.bin" of="$DISK" bs=512 count=2048 conv=notrunc,fsync status=none >> "$LOG" 2>&1 || fail "Kopfbereich nicht schreibbar"
if [ -f "$BASE-tail.bin" ]; then
  log "+ dd Fussbereich nach $DISK (ab Sektor $TAIL)"
  dd if="$BASE-tail.bin" of="$DISK" bs=512 seek="$TAIL" count=2048 conv=notrunc,fsync status=none >> "$LOG" 2>&1 || fail "Fussbereich nicht schreibbar"
fi
log "+ sfdisk --force $DISK < $BASE.sfdisk"
sfdisk --force "$DISK" < "$BASE.sfdisk" >> "$LOG" 2>&1 || fail "Partitionstabelle nicht schreibbar"
sync

# 5. let the kernel read the table again (a reboot would do it too)
REREAD="Kernel liest die Tabelle erst beim Neustart neu"
if blockdev --rereadpt "$DISK" >> "$LOG" 2>&1; then
  REREAD="Kernel hat die Partitionstabelle neu gelesen"
else
  log "+ blockdev --rereadpt fehlgeschlagen"
  if command -v partprobe >/dev/null 2>&1 && partprobe "$DISK" >> "$LOG" 2>&1; then
    REREAD="Kernel hat die Partitionstabelle neu gelesen"
  fi
fi
log "$REREAD"

# 6. read the table back and compare it with the backup
NOW=$(sfdisk --dump "$DISK" 2>/dev/null | sha256sum | awk '{print $1}')
if [ "$NOW" != "$SHA" ]; then
  fail "Partitionstabelle geschrieben, aber die Pruefsumme weicht ab. Bitte nicht neu starten, sondern Protokoll pruefen."
fi
# awk never prints two numbers: grep -c prints 0 and exits 1 on no match, so
# "grep -c ... || echo 0" gave "0\n0" for a table without partitions.
PARTS=$(awk '/^\// { n++ } END { print n + 0 }' "$BASE.sfdisk" 2>/dev/null)
log "FERTIG: $DISK wiederhergestellt ($PARTS Partitionen, Pruefsumme stimmt)"
cat <<EOF
OK|Partitionstabelle wiederhergestellt.
Platte: $DISK  ($SECTORS Sektoren, $PARTS Partitionen)
Sicherung: $NAME (Zeit $STAMP)
$REREAD
Protokoll: $LOG
EOF
