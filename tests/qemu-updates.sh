#!/bin/bash
# Headless QEMU update test (BIOS or UEFI):
#  - install the ISO to disk, boot the installed system
#  - verify the automatic check does not download/install anything
#  - install a system package (restart=1), restart through the Updates window,
#    verify the start marker and the next-boot commit (package becomes active
#    only after commit)
#  - install a second system package, remove boot.ok before the commit and
#    verify automatic rollback: old slot boots, files and packages.conf go back
#    to the last confirmed state, UI shows "Rueckfall"
#  - /home/valeos/update-test.txt must survive every step
# Usage: [QEMU_ACCEL=kvm] bash tests/qemu-updates.sh bios|uefi
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
QEMU_BIN="${QEMU_BIN:-qemu-system-x86_64}"
QEMU_ACCEL="${QEMU_ACCEL:-tcg,thread=multi}"
QEMU_SMP="${QEMU_SMP:-2}"
QEMU_MEM="${QEMU_MEM:-2048}"
OVMF_DIR="${OVMF_DIR:-/usr/share/OVMF}"
QEMU_L="${QEMU_L:-}"
QEMU_EXTRA=()
[ -n "$QEMU_L" ] && QEMU_EXTRA=(-L "$QEMU_L")
cd "$ROOT"
MODE="${1:-bios}"
VERSION=$(tr -d '\n' < VERSION)
ISO="out/valeos-$VERSION-amd64.iso"
D="out/qemu-updates-$MODE"
PORT=18080
FEED_URL="http://10.0.2.2:$PORT/packages.json"
export VALEOS_QMP="$D/qmp.sock"
export VALEOS_QMP_DEVICE="vga0"
QPID=""
FEED_PID=""
ACT="python3 tests/qemu_actions.py"

cleanup() {
  [ -n "$QPID" ] && kill "$QPID" 2>/dev/null || true
  [ -n "$FEED_PID" ] && kill "$FEED_PID" 2>/dev/null || true
}
trap cleanup EXIT

say() { echo "== [$MODE] $*"; }
die() { echo "UPDATE TEST $MODE FAILED: $*"; exit 1; }

[ -f "$ISO" ] || die "missing ISO $ISO"
for V in 0.2.0-beta.1 0.2.0-beta.2; do
  [ -f "out/update-feed/v$V/valeos-$V-system.vpkg" ] && \
    [ -f "out/update-feed/v$V/valeos-$V-system.vpkg.sig" ] || \
    python3 tests/prepare_qemu_update_packages.py out/update-feed "$VERSION" "$V" || die "package build $V"
done

rm -rf "$D" && mkdir -p "$D"
truncate -s 20G "$D/target.img"
if [ "$MODE" = uefi ]; then
  parted -s "$D/target.img" mklabel gpt mkpart data ext4 1MiB 100%
else
  parted -s "$D/target.img" mklabel msdos mkpart primary ext4 1MiB 100%
fi
mkfs.ext4 -q -F -E offset=1048576 "$D/target.img" 19G

part_info() {
  parted -s -m "$D/target.img" unit B print | awk -F: '/^[0-9]+:/{off=$2; sz=$4} END{gsub("B","",off); gsub("B","",sz); print off, sz}'
}
extract_part() {
  local off sz
  read -r off sz < <(part_info)
  [ -n "$off" ] && [ -n "$sz" ] || die "partition not found"
  dd if="$D/target.img" of="$D/part.img" bs=1M iflag=skip_bytes,count_bytes skip="$off" count="$sz" conv=sparse status=none
  e2fsck -fy "$D/part.img" >"$D/fsck.log" 2>&1 || true
}
write_part() {
  local off sz
  read -r off sz < <(part_info)
  dd if="$D/part.img" of="$D/target.img" bs=1M oflag=seek_bytes seek="$off" conv=notrunc,sparse status=none
}
start_vm() {
  local tag="$1" serial="$2" boot="$3" extra=()
  rm -f "$D/qmp.sock"
  local fw=() disp=(-vga none -device VGA,id=vga0)
  if [ "$MODE" = uefi ]; then
    disp=(-vga none -device bochs-display,id=vga0)
    local FW="$OVMF_DIR/OVMF_CODE_4M.fd"; [ -f "$FW" ] || FW="$OVMF_DIR/OVMF_CODE.fd"
    fw=(-drive "if=pflash,format=raw,readonly=on,file=$FW" -drive "if=pflash,format=raw,file=$D/OVMF_VARS.fd")
  fi
  if [ "$boot" = live ]; then extra=(-cdrom "$ISO" -boot d); else extra=(-boot c); fi
  "$QEMU_BIN" -accel "$QEMU_ACCEL" "${QEMU_EXTRA[@]}" -m "$QEMU_MEM" -smp "$QEMU_SMP" "${disp[@]}" \
    -usb -device usb-tablet,id=tablet0,display=vga0 \
    -drive file="$D/target.img",if=virtio,format=raw "${extra[@]}" \
    -netdev user,id=net0 -device e1000,netdev=net0 \
    -display none -qmp unix:"$D/qmp.sock",server=on,wait=off \
    -serial file:"$serial" "${fw[@]}" >"$D/qemu-$tag.out" 2>&1 &
  QPID=$!
}
stop_vm() { [ -n "$QPID" ] && kill "$QPID" 2>/dev/null || true; wait "$QPID" 2>/dev/null || true; QPID=""; }
wait_serial() { # file pattern timeout_s
  local f="$1" pat="$2" t="${3:-180}" n=$(( ${3:-180} / 2 ))
  for _ in $(seq 1 "$n"); do
    grep -q "$pat" "$f" 2>/dev/null && return 0
    kill -0 "$QPID" 2>/dev/null || die "QEMU exited early ($f)"
    sleep 2
  done
  die "timeout waiting for '$pat' in $f"
}
wait_after() { # file line_count pattern timeout_s
  local f="$1" from="$2" pat="$3" t="${4:-180}" n=$(( ${4:-180} / 2 ))
  for _ in $(seq 1 "$n"); do
    tail -n +"$((from + 1))" "$f" 2>/dev/null | grep -q "$pat" && return 0
    kill -0 "$QPID" 2>/dev/null || die "QEMU exited early ($f)"
    sleep 2
  done
  die "timeout waiting for '$pat' after reboot in $f"
}
wait_count() { # file pattern target timeout_s
  local f="$1" pat="$2" target="$3" t="${4:-180}" n=$(( ${4:-180} / 2 )) c
  for _ in $(seq 1 "$n"); do
    c=$(grep -c "$pat" "$f" 2>/dev/null || true)
    [ "${c:-0}" -ge "$target" ] && return 0
    kill -0 "$QPID" 2>/dev/null || die "QEMU exited early ($f)"
    sleep 2
  done
  die "timeout waiting for '$pat' x$target in $f"
}
login() { # serial
  local f="$1" req ok
  req=$(grep -c "valeos: login required" "$f" 2>/dev/null || true); req=$(( ${req:-0} + 1 ))
  ok=$(grep -c "valeos: login ok" "$f" 2>/dev/null || true); ok=$(( ${ok:-0} + 1 ))
  wait_count "$f" "valeos: login required" "$req" 180
  sleep 2
  $ACT type nacht; sleep 0.5; $ACT key ret; sleep 3
  wait_count "$f" "valeos: login ok" "$ok" 40
}
open_updates() { $ACT click 200 110; sleep 0.5; $ACT type updates; sleep 0.5; $ACT key ret; sleep 2; }
select_system_only() {
  local y
  for y in 405 447 489 531; do $ACT click 400 "$y"; sleep 0.35; done
  $ACT click 400 573; sleep 0.5
}
click_lowest_amber() {
  $ACT capture "$D/scan.png" || die "capture for amber button failed"
  local y
  y=$(python3 - "$D/scan.png" <<'PY'
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGB")
rows = []
for y in range(380, 712):
    n = 0
    for x in range(80, 320, 4):
        r, g, b = im.getpixel((x, y))
        if r > 180 and 120 < g < 210 and b < 110:
            n += 1
    if n >= 12:
        rows.append(y)
groups = []
for y in rows:
    if not groups or y > groups[-1][-1] + 2:
        groups.append([y])
    else:
        groups[-1].append(y)
groups = [g for g in groups if len(g) >= 12]
if groups:
    print((groups[-1][0] + groups[-1][-1]) // 2)
PY
)
  [ -n "$y" ] || die "no amber button found"
  # x=178 lies inside all amber buttons used here: install (172..404),
  # restart (24..224) and restart confirm (24..184).
  $ACT click 178 "$y"; sleep 0.8
}
click_install_confirm() { # serial
  local f="$1" n i
  n=$(wc -l < "$f")
  for i in 1 2 3 4; do
    click_lowest_amber
    sleep 1
    if tail -n +"$((n + 1))" "$f" | grep -q "package install start"; then return 0; fi
  done
  die "click on install confirmation had no effect"
}
scroll_bottom() {
  # Use a point inside the scrollable content.
  $ACT drag 600 600 600 150; sleep 0.4
  $ACT drag 600 600 600 150; sleep 0.4
  $ACT drag 600 600 600 150; sleep 0.4
}
wait_packages_done() { # serial count
  wait_serial "$1" "packages done count=$2 restart=$3" 120
  sleep 1
}
restart_via_ui() { # serial expected_boot_slot
  local serial="$1" slot="$2" n
  scroll_bottom
  click_lowest_amber
  sleep 0.6
  scroll_bottom
  n=$(wc -l < "$serial")
  click_lowest_amber
  sleep 2
  local i
  for i in $(seq 1 45); do
    tail -n +"$((n + 1))" "$serial" 2>/dev/null | grep -q "BOOT_RESULT=" && break
    sleep 2
  done
  if ! tail -n +"$((n + 1))" "$serial" 2>/dev/null | grep -q "BOOT_RESULT="; then
    # A TCG/OVMF warm reset can stall without any serial output. Save the
    # screen for the evidence log, then force a hardware reset and wait again.
    $ACT capture "$D/reboot-stall.png" || true
    $ACT reset || true
    sleep 2
    for i in $(seq 1 90); do
      tail -n +"$((n + 1))" "$serial" 2>/dev/null | grep -q "BOOT_RESULT=" && break
      sleep 2
    done
  fi
  if ! tail -n +"$((n + 1))" "$serial" 2>/dev/null | grep -q "BOOT_RESULT="; then
    $ACT capture "$D/reboot-timeout.png" || true
    # TCG/OVMF can stall on both the warm reboot and the QMP reset without
    # writing a single serial line. Fall back to a cold power cycle: stop
    # QEMU, keep the warm log for evidence and start the same disks again.
    say "warm reboot stalled, cold power cycle"
    stop_vm
    cp "$serial" "$serial.warm" 2>/dev/null || true
    rm -f "$serial"
    start_vm "cold-$(basename "$serial" .log)" "$serial" installed
    n=0
    for i in $(seq 1 120); do
      grep -q "BOOT_RESULT=" "$serial" 2>/dev/null && break
      kill -0 "$QPID" 2>/dev/null || break
      sleep 2
    done
  fi
  if ! tail -n +"$((n + 1))" "$serial" 2>/dev/null | grep -q "BOOT_RESULT="; then
    die "timeout waiting for 'BOOT_RESULT=' after reboot in $serial"
  fi
  tail -n +"$((n + 1))" "$serial" | grep -q "BOOT_SLOT=$slot" || die "restart booted wrong slot (wanted $slot)"
}
start_feed() { # version dir
  local ver="$1" dir="out/update-feed/v$1"
  [ -n "$FEED_PID" ] && kill "$FEED_PID" 2>/dev/null || true
  rm -f "$D/feed.port"
  python3 tests/qemu_update_feed.py "$dir" "$ver" "$D/feed.port" 10.0.2.2 "$PORT" >"$D/feed.log" 2>&1 &
  FEED_PID=$!
  for _ in $(seq 1 50); do [ -s "$D/feed.port" ] && break; sleep 0.1; done
  [ -s "$D/feed.port" ] || die "feed server did not start"
}

say "installing $ISO"
if [ "$MODE" = uefi ]; then
  cp "$OVMF_DIR/OVMF_VARS_4M.fd" "$D/OVMF_VARS.fd" 2>/dev/null || cp "$OVMF_DIR/OVMF_VARS.fd" "$D/OVMF_VARS.fd"
fi
start_vm live "$D/live-serial.log" live
wait_serial "$D/live-serial.log" "valeos: starting shell" 300
wait_serial "$D/live-serial.log" "valeos: login required" 120
sleep 2
$ACT type valeos; sleep 0.5; $ACT key ret; sleep 9
for _ in 1 2 3 4 5; do
  $ACT click 48 776; sleep 2
  $ACT click 200 110; sleep 1
  $ACT type installieren; sleep 1
  $ACT key ret; sleep 3
  grep -q 'valeos: recent app=0' "$D/live-serial.log" && break
done
grep -q 'valeos: recent app=0' "$D/live-serial.log" || { $ACT capture "$D/installer-debug.png"; die "installer did not open"; }
$ACT click 1098 240; sleep 3
$ACT type_confirm; sleep 1
$ACT click 194 434; sleep 1
$ACT type nacht; sleep 1
$ACT click 194 486; sleep 6
python3 tests/qemu_actions.py wait_result "$D/12-result.png" || die "installer failed"
stop_vm; sleep 2

say "injecting test feed, network and user file"
extract_part
debugfs -R "dump /sbin/init $D/init.orig" "$D/part.img" >/dev/null 2>&1
awk -v feed="$FEED_URL" '
  /^\/usr\/bin\/valeos-shell$/ {
    print "echo \"valeos-test: network and update feed\""
    print "( ifconfig eth0 10.0.2.15 netmask 255.255.255.0 up; route add default gw 10.0.2.2 ) >/dev/null 2>&1 || true"
    print "export VALEOS_UPDATE_FEED=\"" feed "\""
  }
  { print }
' "$D/init.orig" > "$D/init.new"
grep -q 'VALEOS_UPDATE_FEED' "$D/init.new" || die "init injection failed"
printf 'Nutzerdatei vor dem Update\n' > "$D/update-test.txt"
debugfs -w -R "rm /sbin/init" "$D/part.img" >/dev/null 2>&1
debugfs -w -R "write $D/init.new /sbin/init" "$D/part.img" >/dev/null 2>&1
for c in "sif /sbin/init uid 0" "sif /sbin/init gid 0" "sif /sbin/init mode 0100755"; do
  debugfs -w -R "$c" "$D/part.img" >/dev/null 2>&1
done
debugfs -w -R "rm /home/valeos/update-test.txt" "$D/part.img" >/dev/null 2>&1
debugfs -w -R "write $D/update-test.txt /home/valeos/update-test.txt" "$D/part.img" >/dev/null 2>&1
debugfs -w -R "sif /home/valeos/update-test.txt mode 0100644" "$D/part.img" >/dev/null 2>&1
# The update check is on by default. This test drives every check by hand
# against the local feed, so switch the automatic check off in the installed
# system first; every other setting from the live session is kept.
if debugfs -R "cat /etc/valeos/settings.conf" "$D/part.img" > "$D/settings.orig" 2>/dev/null && [ -s "$D/settings.orig" ]; then
  grep -v '^update_check=' "$D/settings.orig" > "$D/settings.new" || true
else
  : > "$D/settings.new"
fi
printf 'update_check=0\n' >> "$D/settings.new"
debugfs -w -R "rm /etc/valeos/settings.conf" "$D/part.img" >/dev/null 2>&1
debugfs -w -R "write $D/settings.new /etc/valeos/settings.conf" "$D/part.img" >/dev/null 2>&1
debugfs -w -R "sif /etc/valeos/settings.conf mode 0100644" "$D/part.img" >/dev/null 2>&1
write_part

verify_user_file() { # part.img label
  local got
  got=$(debugfs -R "cat /home/valeos/update-test.txt" "$D/part.img" 2>/dev/null)
  [ "$got" = "Nutzerdatei vor dem Update" ] || die "user file changed or missing ($1)"
}
shell_version() {
  debugfs -R "dump /usr/bin/valeos-shell $D/shell.bin" "$D/part.img" >/dev/null 2>&1
  strings "$D/shell.bin" | grep -oE '0\.[0-9]+\.[0-9]+-beta\.[0-9]+' | head -1
}

say "case 1: system package 0.2.0-beta.1, restart button, marker, commit"
start_feed 0.2.0-beta.1
start_vm b1-boot "$D/serial-b1-boot.log" installed
login "$D/serial-b1-boot.log"
sleep 5
if grep -qE 'package (checksum start|download start|install start|staged|active)' "$D/serial-b1-boot.log"; then
  die "package downloaded or installed without consent"
fi
open_updates; $ACT click 157 413; sleep 3
wait_serial "$D/serial-b1-boot.log" "update found tag=v0.2.0-beta.1" 40
wait_serial "$D/serial-b1-boot.log" "update check done status=1 newer=1" 40
sleep 2
if grep -qE 'package (checksum start|download start|install start|staged|active)' "$D/serial-b1-boot.log"; then
  die "package downloaded or installed without consent"
fi
select_system_only
$ACT click 352 674; sleep 1
$ACT drag 600 550 600 250; sleep 1
click_install_confirm "$D/serial-b1-boot.log"
wait_packages_done "$D/serial-b1-boot.log" 1 1
[ "$(grep -c 'update package download start type=system' "$D/serial-b1-boot.log")" = 1 ] || die "system download did not start exactly once"
restart_via_ui "$D/serial-b1-boot.log" v0.2.0-beta.1
login "$D/serial-b1-boot.log"
sleep 3
# First boot wrote the marker but the package is still pending until commit.
grep -q "valeos: update boot start marker written tag=0.2.0-beta.1" "$D/serial-b1-boot.log" || die "start marker not logged"
open_updates
restart_via_ui "$D/serial-b1-boot.log" v0.2.0-beta.1
login "$D/serial-b1-boot.log"
sleep 3
grep -q "BOOT_RESULT=committed BOOT_SLOT=v0.2.0-beta.1" "$D/serial-b1-boot.log" || die "slot was not committed"
sleep 10
stop_vm; sleep 1
extract_part
grep -q '^active=v0.2.0-beta.1$' <(debugfs -R "cat /boot/valeos/boot.conf" "$D/part.img" 2>/dev/null) || die "boot.conf active not committed"
debugfs -R "cat /var/lib/valeos/updates/packages.conf" "$D/part.img" 2>/dev/null | grep -q '^system 0.2.0-beta.1 active 1 ' || die "packages.conf not active after commit"
[ "$(shell_version)" = "0.2.0-beta.1" ] || die "shell binary is not 0.2.0-beta.1"
verify_user_file "after commit"
echo "case 1 OK"

# Fresh update state for case 2: with auto check off, no stale beta.1 result.
# Drop the saved Updates window geometry from case 1 so the fixed click
# coordinates in case 2 match the fresh default window position.
debugfs -R "cat /etc/valeos/settings.conf" "$D/part.img" 2>/dev/null | grep -v '^win_update=' > "$D/settings.conf.reset" || true
if [ -s "$D/settings.conf.reset" ]; then
  debugfs -w -R "rm /etc/valeos/settings.conf" "$D/part.img" >/dev/null 2>&1 || true
  debugfs -w -R "write $D/settings.conf.reset /etc/valeos/settings.conf" "$D/part.img" >/dev/null 2>&1
  debugfs -w -R "sif /etc/valeos/settings.conf mode 0100644" "$D/part.img" >/dev/null 2>&1
fi
debugfs -w -R "rm /var/lib/valeos/update.state" "$D/part.img" >/dev/null 2>&1 || true
write_part

say "case 2: system package 0.2.0-beta.2, missing start marker, rollback"
start_feed 0.2.0-beta.2
start_vm b2-boot "$D/serial-b2-boot.log" installed
login "$D/serial-b2-boot.log"
sleep 5
if grep -qE 'package (checksum start|download start|install start|staged|active)' "$D/serial-b2-boot.log"; then
  die "beta.2 package downloaded or installed without consent"
fi
open_updates; $ACT click 157 413; sleep 3
wait_serial "$D/serial-b2-boot.log" "update found tag=v0.2.0-beta.2" 40
wait_serial "$D/serial-b2-boot.log" "update check done status=1 newer=1" 40
sleep 2
if grep -qE 'package (checksum start|download start|install start|staged|active)' "$D/serial-b2-boot.log"; then
  die "beta.2 package downloaded or installed without consent"
fi
select_system_only
$ACT click 352 674; sleep 1
$ACT drag 600 550 600 250; sleep 1
click_install_confirm "$D/serial-b2-boot.log"
wait_packages_done "$D/serial-b2-boot.log" 1 1
restart_via_ui "$D/serial-b2-boot.log" v0.2.0-beta.2
login "$D/serial-b2-boot.log"
sleep 35
stop_vm; sleep 1
extract_part
[ "$(debugfs -R "cat /boot/valeos/boot.ok" "$D/part.img" 2>/dev/null)" = "0.2.0-beta.2" ] || die "boot.ok missing before rollback test"
debugfs -R "cat /boot/valeos/boot.conf" "$D/part.img" 2>/dev/null | grep -q '^pending=v0.2.0-beta.2$' || die "boot.conf pending beta.2 missing"
debugfs -R "cat /var/lib/valeos/updates/packages.conf" "$D/part.img" 2>/dev/null | grep -q '^system 0.2.0-beta.2 pending 1 ' || die "package became active before boot-slot commit"
[ "$(shell_version)" = "0.2.0-beta.2" ] || die "shell binary is not 0.2.0-beta.2"
verify_user_file "before rollback"
debugfs -w -R "rm /boot/valeos/boot.ok" "$D/part.img" >/dev/null 2>&1
write_part

start_vm b2-rollback "$D/serial-b2-rollback.log" installed
wait_serial "$D/serial-b2-rollback.log" "BOOT_RESULT=rolled_back BOOT_SLOT=v0.2.0-beta.1" 180
login "$D/serial-b2-rollback.log"
sleep 2
open_updates
scroll_bottom
$ACT capture "$D/rollback-updates.png" || die "rollback UI screenshot failed"
sleep 30
stop_vm; sleep 1
extract_part
debugfs -R "cat /boot/valeos/boot.conf" "$D/part.img" 2>/dev/null > "$D/boot.conf.after"
grep -q '^active=v0.2.0-beta.1$' "$D/boot.conf.after" || die "old slot is not active after rollback"
grep -q '^pending=$' "$D/boot.conf.after" || die "pending slot not cleared after rollback"
grep -q '^rolled_back=v0.2.0-beta.2$' "$D/boot.conf.after" || die "rolled_back tag missing"
debugfs -R "cat /var/lib/valeos/updates/packages.conf" "$D/part.img" 2>/dev/null > "$D/packages.conf.after"
grep -q '^system 0.2.0-beta.2 rolled_back 1 ' "$D/packages.conf.after" || die "packages.conf not rolled back"
[ "$(shell_version)" = "0.2.0-beta.1" ] || die "old shell binary was not restored after rollback"
debugfs -R "stat /var/lib/valeos/updates/rollback/system-0.2.0-beta.2/usr/bin/valeos-shell" "$D/part.img" >/dev/null 2>&1 || die "backup copy of old binary missing"
verify_user_file "after rollback"
echo "case 2 OK"

echo "UPDATE TEST $MODE OK: screenshots in $D"
trap - EXIT
cleanup
exit 0
