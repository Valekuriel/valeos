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
DISP=(-vga none -device VGA,id=vga0)
if [ "$MODE" = uefi ]; then DISP=(-vga none -device bochs-display,id=vga0); fi
start_vm() {
  local extra=(-boot c)
  [ "$1" = live ] && extra=(-cdrom "$ISO" -boot d)
  rm -f "$D/qmp.sock"
  # Display: BIOS boots on std VGA; UEFI uses bochs-display, the legacy-free
  # linear-framebuffer variant of std VGA. Both are driven by Linux' bochs-drm
  # (and by OVMF's QemuVideoDxe through the bochs dispi interface), so the
  # guest sees the same 1280x800 bochs-drmdrmfb. With std VGA or virtio-vga
  # under OVMF, QEMU 8.2's screendump keeps returning the stale GRUB frame even
  # though the shell renders, so the test saw a frozen screen and reported
  # lost clicks. bochs-display has no legacy VGA surface; QEMU dumps the
  # current linear framebuffer.
  qemu-system-x86_64 -accel tcg,thread=multi -m 2048 -smp 2 "${DISP[@]}" -usb -device usb-tablet,id=tablet0,display=vga0 -drive file="$D/target.img",if=virtio,format=raw "${extra[@]}" -display none -qmp unix:"$D/qmp.sock",server=on,wait=off -serial file:"$2" "${FWARGS[@]}" >"$D/qemu-$1.out" 2>&1 &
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

# Settings: clock format, background tone, wallpaper pattern, accent colour,
# custom RGB step; restore defaults; close.
python3 tests/qemu_actions.py click 376 338; sleep 2
python3 tests/qemu_actions.py capture "$D/07b-settings.png"
fail_if_same "$D/07-start-again.png" "$D/07b-settings.png" "settings tile"
python3 tests/qemu_actions.py click 364 334; sleep 1
python3 tests/qemu_actions.py capture "$D/07c-settings12.png"
fail_if_same "$D/07b-settings.png" "$D/07c-settings12.png" "clock format 12h"
python3 tests/qemu_actions.py click 176 334; sleep 1
python3 tests/qemu_actions.py click 552 212; sleep 1
python3 tests/qemu_actions.py capture "$D/07d-theme-warm.png"
fail_if_same "$D/07c-settings12.png" "$D/07d-theme-warm.png" "background tone warm"
python3 tests/qemu_actions.py click 176 212; sleep 1
python3 tests/qemu_actions.py capture "$D/07d2-theme-restored.png"
fail_if_same "$D/07d-theme-warm.png" "$D/07d2-theme-restored.png" "background tone default"
python3 tests/qemu_actions.py click 552 288; sleep 1
python3 tests/qemu_actions.py capture "$D/07p-pattern-blocks.png"
fail_if_same "$D/07d2-theme-restored.png" "$D/07p-pattern-blocks.png" "wallpaper pattern blocks"
python3 tests/qemu_actions.py click 176 288; sleep 1
python3 tests/qemu_actions.py click 194 514; sleep 1
python3 tests/qemu_actions.py capture "$D/07q-accent-green.png"
fail_if_same "$D/07p-pattern-blocks.png" "$D/07q-accent-green.png" "accent colour green"
python3 tests/qemu_actions.py click 106 514; sleep 1
python3 tests/qemu_actions.py capture "$D/07r-accent-amber.png"
fail_if_same "$D/07q-accent-green.png" "$D/07r-accent-amber.png" "accent colour amber"
python3 tests/qemu_actions.py click 260 560; sleep 1
python3 tests/qemu_actions.py capture "$D/07s-accent-custom.png"
fail_if_same "$D/07r-accent-amber.png" "$D/07s-accent-custom.png" "custom accent red step"
python3 tests/qemu_actions.py click 106 514; sleep 1
python3 tests/qemu_actions.py capture "$D/07t-restored.png"
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/07e-closed-settings.png"
fail_if_same "$D/07t-restored.png" "$D/07e-closed-settings.png" "settings close"

# Desktop icon opens System; resize from the bottom-right grip; close.
python3 tests/qemu_actions.py click 66 186; sleep 2
python3 tests/qemu_actions.py capture "$D/07f-system.png"
fail_if_same "$D/07e-closed-settings.png" "$D/07f-system.png" "desktop system icon"
python3 tests/qemu_actions.py drag 1206 702 1126 662; sleep 1
python3 tests/qemu_actions.py capture "$D/07g-resized.png"
fail_if_same "$D/07f-system.png" "$D/07g-resized.png" "window resize"
python3 tests/qemu_actions.py click 87 91; sleep 2

# Open System again and snap it to the right half with Super+Right.
python3 tests/qemu_actions.py click 66 186; sleep 2
python3 tests/qemu_actions.py combo meta_l right; sleep 2
python3 tests/qemu_actions.py capture "$D/07h-snapped.png"
fail_if_same "$D/07g-resized.png" "$D/07h-snapped.png" "window snap right"
python3 tests/qemu_actions.py click 663 51; sleep 2

# Right-click opens the context menu; Escape closes it.
python3 tests/qemu_actions.py rightclick 600 300; sleep 1
python3 tests/qemu_actions.py capture "$D/07i-context.png"
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/07j-context-closed.png"
fail_if_same "$D/07i-context.png" "$D/07j-context-closed.png" "context menu escape"

# Super opens the start menu; arrow keys select the last tile (Sperren);
# Enter locks, Enter again unlocks.
python3 tests/qemu_actions.py key meta_l; sleep 1
python3 tests/qemu_actions.py capture "$D/07k-super-start.png"
fail_if_same "$D/07j-context-closed.png" "$D/07k-super-start.png" "super start menu"
for i in 1 2 3 4; do python3 tests/qemu_actions.py key down; sleep 0.2; done
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/07l-locked.png"
fail_if_same "$D/07k-super-start.png" "$D/07l-locked.png" "lock via keyboard"
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/07m-unlocked.png"
fail_if_same "$D/07l-locked.png" "$D/07m-unlocked.png" "unlock"

# Reopen the start menu with the Start button, then open the installer.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py capture "$D/07n-start-again.png"
fail_if_same "$D/07m-unlocked.png" "$D/07n-start-again.png" "start button after unlock"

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
