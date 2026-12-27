#!/bin/bash
# QEMU headless end-to-end test: boot live ISO, delete a data partition through the UI,
# install ValeOS, then boot the installed system without the ISO.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
MODE="${1:-bios}"
V=$(tr -d '\n' < VERSION)
ISO="out/valeos-$V-amd64.iso"
D="out/e2e-$MODE"
export VALEOS_QMP="$D/qmp.sock"
export VALEOS_QMP_DEVICE="vga0"
rm -rf "$D" && mkdir -p "$D"
truncate -s 20G "$D/target.img"
if [ "$MODE" = uefi ]; then
  parted -s "$D/target.img" mklabel gpt mkpart data ext4 1MiB 100%
  mkfs.ext4 -q -F -E offset=1048576 "$D/target.img" 19G
else
  parted -s "$D/target.img" mklabel msdos mkpart primary ext4 1MiB 100%
  mkfs.ext4 -q -F -E offset=1048576 "$D/target.img" 19G
fi
FWARGS=()
if [ "$MODE" = uefi ]; then
  cp /usr/share/OVMF/OVMF_VARS_4M.fd "$D/OVMF_VARS.fd" 2>/dev/null || cp /usr/share/OVMF/OVMF_VARS.fd "$D/OVMF_VARS.fd"
  FW=/usr/share/OVMF/OVMF_CODE_4M.fd; [ -f "$FW" ] || FW=/usr/share/OVMF/OVMF_CODE.fd
  FWARGS=(-drive "if=pflash,format=raw,readonly=on,file=$FW" -drive "if=pflash,format=raw,file=$D/OVMF_VARS.fd")
fi
start_vm() {
  local extra=(-boot c)
  [ "$1" = live ] && extra=(-cdrom "$ISO" -boot d)
  rm -f "$D/qmp.sock"
  local gfx="VGA"
  [ "$MODE" = uefi ] && gfx="virtio-vga"
  qemu-system-x86_64 -accel tcg,thread=multi -m 2048 -smp 2 -vga none -device $gfx,id=vga0 -usb -device usb-tablet,id=tablet0,display=vga0 -drive file="$D/target.img",if=virtio,format=raw "${extra[@]}" -display none -qmp unix:"$D/qmp.sock",server=on,wait=off -serial file:"$2" "${FWARGS[@]}" >"$D/qemu-$1.out" 2>&1 &
  QPID=$!
}
wait_shell() {
  local n=$(( $2 / 2 ))
  for i in $(seq 1 "$n"); do
    if grep -q "valeos: starting shell" "$1" 2>/dev/null; then return 0; fi
    if ! kill -0 $QPID 2>/dev/null; then echo "QEMU exited early"; return 1; fi
    sleep 2
  done
  return 1
}
stop_vm() { kill $QPID 2>/dev/null || true; wait $QPID 2>/dev/null || true; }
fail_if_same() { if ! python3 tests/qemu_actions.py changed "$1" "$2"; then echo "CLICK NOT REGISTERED: $3"; exit 1; fi; }
echo "== [$MODE] live boot =="
start_vm live "$D/live-serial.log"
sleep 2
if ! wait_shell "$D/live-serial.log" 300; then echo "LIVE BOOT FAILED"; tail -80 "$D/live-serial.log"; cat "$D/qemu-live.out"; exit 1; fi
sleep 8
python3 tests/qemu_actions.py capture "$D/01-home.png" || exit 1
python3 tests/qemu_actions.py click 262 241; sleep 3
python3 tests/qemu_actions.py capture "$D/02-disks.png"
fail_if_same "$D/01-home.png" "$D/02-disks.png" "install tile"
python3 tests/qemu_actions.py click 1150 193; sleep 3
python3 tests/qemu_actions.py capture "$D/03-confirm.png"
fail_if_same "$D/02-disks.png" "$D/03-confirm.png" "delete partition button"
python3 tests/qemu_actions.py type_confirm; sleep 1
python3 tests/qemu_actions.py capture "$D/04-typed.png"
fail_if_same "$D/03-confirm.png" "$D/04-typed.png" "on-screen keyboard"
python3 tests/qemu_actions.py click 212 446; sleep 6
python3 tests/qemu_actions.py capture "$D/05-installing.png"
fail_if_same "$D/04-typed.png" "$D/05-installing.png" "confirm install button"
if ! python3 tests/qemu_actions.py wait_result "$D/06-result.png"; then echo "INSTALL FAILED OR TIMED OUT"; tail -80 "$D/live-serial.log"; stop_vm; exit 1; fi
stop_vm; sleep 2
echo "== [$MODE] installed boot without ISO =="
start_vm installed "$D/installed-serial.log"
sleep 2
if ! wait_shell "$D/installed-serial.log" 300; then echo "INSTALLED BOOT FAILED"; tail -100 "$D/installed-serial.log"; cat "$D/qemu-installed.out"; stop_vm; exit 1; fi
sleep 8
python3 tests/qemu_actions.py capture "$D/07-installed.png" || exit 1
grep -q "valeos: root init starting" "$D/installed-serial.log" && echo "installed root init: OK"
stop_vm
echo "E2E $MODE OK: screenshots in $D"
exit 0
