#!/bin/bash
# QEMU headless end-to-end test: boot live ISO, exercise the desktop shell
# (start menu, search, drag, minimize, restore, close, reopen), delete a data
# partition through the installer window, install ValeOS, then boot the
# installed system without the ISO.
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
python3 tests/qemu_actions.py capture "$D/01-startmenu.png" || exit 1

# Keyboard search in the start menu (non-blocking evidence; clear button resets).
python3 tests/qemu_actions.py click 200 92; sleep 1
python3 tests/qemu_actions.py type sys; sleep 1
python3 tests/qemu_actions.py capture "$D/01b-search.png"
if python3 tests/qemu_actions.py changed "$D/01-startmenu.png" "$D/01b-search.png"; then
  echo "keyboard search: OK"
else
  echo "WARNING: keyboard search not registered"
fi
python3 tests/qemu_actions.py click 472 116; sleep 1

# Open installer from the start-menu tile: window appears, menu closes.
python3 tests/qemu_actions.py click 136 238; sleep 3
python3 tests/qemu_actions.py capture "$D/02-disks.png"
fail_if_same "$D/01-startmenu.png" "$D/02-disks.png" "install tile"

# Drag the window by its title bar (+40, +20): new origin (104, 90).
python3 tests/qemu_actions.py drag 700 92 740 112; sleep 1
python3 tests/qemu_actions.py capture "$D/03-dragged.png"
fail_if_same "$D/02-disks.png" "$D/03-dragged.png" "window drag"

# Minimize at the moved position: window disappears, taskbar stays.
python3 tests/qemu_actions.py click 155 111; sleep 2
python3 tests/qemu_actions.py capture "$D/04-minimized.png"
fail_if_same "$D/03-dragged.png" "$D/04-minimized.png" "minimize button"

# Restore from taskbar.
python3 tests/qemu_actions.py click 196 776; sleep 2
python3 tests/qemu_actions.py capture "$D/05-restored.png"
fail_if_same "$D/04-minimized.png" "$D/05-restored.png" "taskbar restore"

# Close and reopen the start menu with the Start button.
python3 tests/qemu_actions.py click 127 111; sleep 2
python3 tests/qemu_actions.py capture "$D/06-closed.png"
fail_if_same "$D/05-restored.png" "$D/06-closed.png" "close button"
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py capture "$D/07-start-again.png"
fail_if_same "$D/06-closed.png" "$D/07-start-again.png" "start button"

# Open installer again at default geometry and install.
python3 tests/qemu_actions.py click 136 238; sleep 3
python3 tests/qemu_actions.py capture "$D/08-disks.png"
fail_if_same "$D/07-start-again.png" "$D/08-disks.png" "install tile again"
python3 tests/qemu_actions.py click 1098 240; sleep 3
python3 tests/qemu_actions.py capture "$D/09-confirm.png"
fail_if_same "$D/08-disks.png" "$D/09-confirm.png" "delete partition button"
python3 tests/qemu_actions.py type_confirm; sleep 1
python3 tests/qemu_actions.py capture "$D/10-typed.png"
fail_if_same "$D/09-confirm.png" "$D/10-typed.png" "on-screen keyboard"
python3 tests/qemu_actions.py click 258 488; sleep 6
python3 tests/qemu_actions.py capture "$D/11-installing.png"
fail_if_same "$D/10-typed.png" "$D/11-installing.png" "confirm install button"
if ! python3 tests/qemu_actions.py wait_result "$D/12-result.png"; then echo "INSTALL FAILED OR TIMED OUT"; tail -80 "$D/live-serial.log"; stop_vm; exit 1; fi
stop_vm; sleep 2
echo "== [$MODE] installed boot without ISO =="
start_vm installed "$D/installed-serial.log"
sleep 2
if ! wait_shell "$D/installed-serial.log" 300; then echo "INSTALLED BOOT FAILED"; tail -100 "$D/installed-serial.log"; cat "$D/qemu-installed.out"; stop_vm; exit 1; fi
sleep 8
python3 tests/qemu_actions.py capture "$D/13-installed.png" || exit 1
grep -q "valeos: root init starting" "$D/installed-serial.log" && echo "installed root init: OK"
stop_vm
echo "E2E $MODE OK: screenshots in $D"
exit 0
