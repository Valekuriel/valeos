#!/bin/bash
# Host test for the partition-table restore (0.1.0-beta.14). Runs on a regular
# disk image with stub tools (sfdisk, blockdev, lsblk) and checks the shell
# script scripts/valeos-restore.sh and the daemon commands BACKUPS/RESTORE.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
T="$(mktemp -d /tmp/valeos-restore-test.XXXXXX)"
trap 'rm -rf "$T"' EXIT
FAIL=0
check() { if ! eval "$2"; then echo "FAIL: $1"; FAIL=1; fi; }

# --- stub tools -------------------------------------------------------------
STUB="$T/bin"; mkdir -p "$STUB"
cat > "$STUB/sfdisk" <<'EOF'
#!/bin/bash
# Stub: the table lives in <disk>.dump. --force stores the new dump.
if [ "${STUB_DUMP_SUFFIX:-}" != "" ] && [ "$1" = "--dump" ]; then
  cat "$2.dump" 2>/dev/null; printf '%s\n' "$STUB_DUMP_SUFFIX"; exit 0
fi
case "$1" in
  --dump) cat "$2.dump" 2>/dev/null || exit 1 ;;
  --force) cat > "$2.dump" ;;
  *) exit 1 ;;
esac
EOF
cat > "$STUB/blockdev" <<'EOF'
#!/bin/bash
case "$1" in
  --getsz) echo $(( $(stat -c %s "$2") / 512 )) ;;
  --rereadpt) exit "${STUB_REREADPT_RC:-0}" ;;
  *) exit 1 ;;
esac
EOF
cat > "$STUB/lsblk" <<'EOF'
#!/bin/bash
[ -n "${STUB_MOUNTS:-}" ] && printf '%s\n' "$STUB_MOUNTS"
exit 0
EOF
chmod +x "$STUB"/*
export PATH="$STUB:$PATH"

# --- fixture: 8 MiB image, one backup ---------------------------------------
IMG="$T/disk.img"
python3 - "$IMG" <<'EOF'
import sys
open(sys.argv[1], "wb").write(b"\xaa" * (8 * 1024 * 1024))
EOF
BK1="$T/backups"; BK2="$T/backups-system"; mkdir -p "$BK1" "$BK2"
NAME="sda-20261229T120000Z"
BASE="$BK1/$NAME"
cat > "$BASE.sfdisk" <<EOF
label: gpt
device: $IMG
unit: sectors
first-lba: 2048
last-lba: 14335
sector-size: 512

$IMG-part1 : start=2048, size=2048, type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B, name="EFI"
$IMG-part2 : start=4096, size=6144, type=0FC63DAF-8483-4772-8E79-3D69D8477DE4, name="ValeOS"
EOF
SHA=$(sha256sum "$BASE.sfdisk" | awk '{print $1}')
python3 - "$BASE" <<'EOF'
import sys
b = sys.argv[1]
head = bytes((i * 7 + 3) % 251 for i in range(1024 * 1024))
tail = bytes((i * 13 + 5) % 241 for i in range(1024 * 1024))
open(b + "-head.bin", "wb").write(head)
open(b + "-tail.bin", "wb").write(tail)
EOF
cat > "$BASE.meta" <<EOF
disk=$IMG
model=Testdisk
serial=unknown
sectors=16384
sector_size=512
time=20261229T120000Z
plan=0123456789abcdef
sfdisk_sha256=$SHA
note=Partition table only. Files are NOT backed up.
EOF
cp "$BASE".* "$BASE"-head.bin "$BASE"-tail.bin "$BK2/"

run() { ( cd "$ROOT" && VALEOS_RESTORE_TEST=1 VALEOS_RESTORE_DIRS="$BK1 $BK2" VALEOS_RESTORE_LOG="$T/restore.log" \
    STUB_MOUNTS="${STUB_MOUNTS:-}" STUB_DUMP_SUFFIX="${STUB_DUMP_SUFFIX:-}" STUB_REREADPT_RC="${STUB_REREADPT_RC:-0}" \
    bash scripts/valeos-restore.sh "$@" ); }
reset_img() { python3 - "$IMG" <<'EOF'
import sys
open(sys.argv[1], "wb").write(b"\xaa" * (8 * 1024 * 1024))
EOF
rm -f "$IMG.dump"; }
reset_img

# --- refusals: nothing may be written ---------------------------------------
OUT=$(run "$NAME" "");             check "empty token refused" '[[ "$OUT" == ERR\|*Bestaetigung* ]]'
OUT=$(run "$NAME" "LOESCHEN");     check "wrong token refused" '[[ "$OUT" == ERR\|*Bestaetigung* ]]'
OUT=$(run "../etc/passwd" "WIEDERHERSTELLEN"); check "bad name refused" '[[ "$OUT" == ERR\|*Name* ]]'
OUT=$(run "sda-19990101T000000Z" "WIEDERHERSTELLEN"); check "unknown backup refused" '[[ "$OUT" == ERR\|*nicht\ gefunden* ]]'
[ -f "$IMG.dump" ] && check "no write on refusal" 'false'

# wrong disk size (image too small)
truncate -s 4M "$IMG"
OUT=$(run "$NAME" "WIEDERHERSTELLEN"); check "wrong disk size refused" '[[ "$OUT" == ERR\|*passt\ nicht* ]]'
[ -f "$IMG.dump" ] && check "no write on wrong size" 'false'
reset_img

# mounted disk
OUT=$(STUB_MOUNTS="/mnt/daten" run "$NAME" "WIEDERHERSTELLEN"); check "mounted disk refused" '[[ "$OUT" == ERR\|*eingebunden* ]]'
[ -f "$IMG.dump" ] && check "no write when mounted" 'false'

# corrupted sfdisk dump
cp "$BASE.sfdisk" "$T/sfdisk.orig"
echo "# changed" >> "$BASE.sfdisk"
OUT=$(run "$NAME" "WIEDERHERSTELLEN"); check "bad checksum refused" '[[ "$OUT" == ERR\|*Pruefsumme* ]]'
[ -f "$IMG.dump" ] && check "no write on bad checksum" 'false'
cp "$T/sfdisk.orig" "$BASE.sfdisk"

# missing or short head.bin
cp "$BASE-head.bin" "$T/head.orig"
truncate -s 512 "$BASE-head.bin"
OUT=$(run "$NAME" "WIEDERHERSTELLEN"); check "short head refused" '[[ "$OUT" == ERR\|*Kopfbereich* ]]'
rm -f "$BASE-head.bin"
OUT=$(run "$NAME" "WIEDERHERSTELLEN"); check "missing head refused" '[[ "$OUT" == ERR\|*unvollstaendig* ]]'
cp "$T/head.orig" "$BASE-head.bin"
rm -f "$BASE-tail.bin"
OUT=$(run "$NAME" "WIEDERHERSTELLEN"); check "missing tail refused" '[[ "$OUT" == ERR\|*unvollstaendig* ]]'
cp "$BK2/$NAME-tail.bin" "$BASE-tail.bin"
reset_img

# --- successful restore -----------------------------------------------------
OUT=$(run "$NAME" "WIEDERHERSTELLEN"); RC=$?
check "restore succeeds (rc=$RC)" '[ "$RC" = 0 ]'
check "reply starts with OK" '[[ "$OUT" == OK\|Partitionstabelle\ wiederhergestellt.* ]]'
check "reply names disk and partitions" '[[ "$OUT" == *"2 Partitionen"* && "$OUT" == *"$IMG"* ]]'
check "reply says kernel reread table" '[[ "$OUT" == *"neu gelesen"* ]]'
check "sfdisk dump equals backup" 'cmp -s "$IMG.dump" "$BASE.sfdisk"'
check "head sector region restored" 'cmp -s -n 1048576 "$IMG" "$BASE-head.bin"'
check "tail sector region restored" 'cmp -s -i $(( (16384 - 2048) * 512 )):0 -n 1048576 "$IMG" "$BASE-tail.bin"'
check "data between head and tail untouched" 'python3 -c "import sys; d=open(sys.argv[1],\"rb\").read(); sys.exit(0 if d[1048576:1048576+4096]==b\"\\xaa\"*4096 else 1)" "$IMG"'
check "log written" 'grep -q "FERTIG: $IMG wiederhergestellt" "$T/restore.log"'
check "log has no token problem" '! grep -qi "FEHLER" "$T/restore.log"'

# restore from the system copy when the RAM copy is gone
rm -f "$IMG.dump"; reset_img
OUT=$(run "$NAME" "WIEDERHERSTELLEN"); check "restore from system copy" '[[ "$OUT" == OK\|* ]]'

# verification mismatch after writing: clear error, exit 0 with ERR line
rm -f "$IMG.dump"; reset_img
OUT=$(STUB_DUMP_SUFFIX="# x" run "$NAME" "WIEDERHERSTELLEN"); check "checksum mismatch reported" '[[ "$OUT" == ERR\|*Pruefsumme\ weicht\ ab* ]]'
# reread failure is only a hint, restore still succeeds
rm -f "$IMG.dump"; reset_img
OUT=$(STUB_REREADPT_RC=1 run "$NAME" "WIEDERHERSTELLEN"); check "reread failure is a hint" '[[ "$OUT" == OK\|* && "$OUT" == *"Neustart"* ]]'

# --- daemon: BACKUPS and RESTORE over the socket ----------------------------
SOCK="$T/valeos.sock"
mkdir -p "$T/backups-daemon" "$T/backups-daemon2"
cp "$BASE".* "$BASE"-head.bin "$BASE"-tail.bin "$T/backups-daemon/"
cp "$BK2/$NAME".* "$BK2/$NAME"-head.bin "$BK2/$NAME"-tail.bin "$T/backups-daemon2/"
# second, system copy with another name
NAME2="nvme0n1-20261228T081500Z"
for ext in .sfdisk .meta -head.bin -tail.bin; do cp "$BK2/$NAME$ext" "$T/backups-daemon2/$NAME2$ext"; done
sed -i "s/^disk=.*/disk=\/dev\/nvme0n1/" "$T/backups-daemon2/$NAME2.meta"
sed -i "s/^disk=.*/disk=\/dev\/sda/" "$T/backups-daemon/$NAME.meta"
gcc -O2 -Wall -Wextra -Werror -DSOCK_PATH="\"$SOCK\"" -DSCRIPT_DIR="\"$ROOT/scripts\"" \
  "$ROOT/src/valeosd.c" -o "$T/valeosd" || exit 1
VALEOS_BACKUP_DIRS="$T/backups-daemon:$T/backups-daemon2" VALEOS_RESTORE_TEST=1 \
  VALEOS_RESTORE_DIRS="$BK1 $BK2" VALEOS_RESTORE_LOG="$T/restore.log" \
  "$T/valeosd" > "$T/daemon.out" 2>&1 &
DPID=$!
for i in $(seq 1 50); do [ -S "$SOCK" ] && break; sleep 0.1; done
ask() { python3 - "$SOCK" "$1" <<'EOF'
import socket, sys
s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
s.connect(sys.argv[1]); s.sendall((sys.argv[2] + "\n").encode())
out = b""
while True:
    d = s.recv(65536)
    if not d: break
    out += d
sys.stdout.write(out.decode(errors="replace"))
EOF
}
reset_img
LIST=$(ask "BACKUPS")
check "daemon lists both backups" '[[ "$LIST" == "OK|"* ]] && [ "$(printf "%s\n" "$LIST" | grep -c "^BK|")" = 2 ]'
check "RAM backup listed first with source 0" 'printf "%s\n" "$LIST" | grep -qx "BK|$NAME|/dev/sda|20261229T120000Z|16384|0"'
check "system backup with source 1" 'printf "%s\n" "$LIST" | grep -qx "BK|$NAME2|/dev/nvme0n1|20261229T120000Z|16384|1"'
OUT=$(ask "RESTORE $NAME LOESCHEN"); check "daemon refuses wrong token" '[[ "$OUT" == ERR\|*Bestaetigung* ]]'
OUT=$(ask "RESTORE ../x WIEDERHERSTELLEN"); check "daemon refuses bad name" '[[ "$OUT" == ERR\|*Ungueltige* ]]'
[ -f "$IMG.dump" ] && check "daemon wrote nothing on refusal" 'false'
OUT=$(ask "RESTORE $NAME WIEDERHERSTELLEN")
check "daemon restore succeeds" '[[ "$OUT" == OK\|Partitionstabelle\ wiederhergestellt.* ]]'
check "daemon restore wrote table" 'cmp -s "$IMG.dump" "$BASE.sfdisk"'
OUT=$(ask "VERSION"); check "daemon still answers" '[[ "$OUT" == OK\|ValeOS* ]]'
kill "$DPID" 2>/dev/null; wait "$DPID" 2>/dev/null
SIDX=$(grep -c "valeosd: ready" "$T/daemon.out"); check "daemon started once" '[ "$SIDX" = 1 ]'

if [ "$FAIL" = 0 ]; then echo "restore tests: OK"; exit 0; fi
echo "restore tests: FAILED"; exit 1
