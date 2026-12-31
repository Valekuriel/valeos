#!/bin/bash
# QEMU headless smoke test: boot the live ISO, wait for the shell, capture an internal screenshot.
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
EVID="out/smoke-$MODE"
rm -rf "$EVID" && mkdir -p "$EVID"
qemu-img create -f qcow2 "$EVID/target.qcow2" 20G >/dev/null
qemu-img create -f qcow2 "$EVID/backup.qcow2" 256M >/dev/null
if [ "$MODE" = uefi ]; then
  cp $OVMF_DIR/OVMF_VARS_4M.fd "$EVID/OVMF_VARS.fd" 2>/dev/null || cp $OVMF_DIR/OVMF_VARS.fd "$EVID/OVMF_VARS.fd"
  FW="$OVMF_DIR/OVMF_CODE_4M.fd"; [ -f "$FW" ] || FW="$OVMF_DIR/OVMF_CODE.fd"
  FWARGS=(-drive "if=pflash,format=raw,readonly=on,file=$FW" -drive "if=pflash,format=raw,file=$EVID/OVMF_VARS.fd")
else
  FWARGS=()
fi
DISP=(-vga none -device VGA,id=vga0)
if [ "$MODE" = uefi ]; then DISP=(-vga none -device bochs-display,id=vga0); fi
"$QEMU_BIN" -accel "$QEMU_ACCEL" "${QEMU_EXTRA[@]}" -m "$QEMU_MEM" -smp "$QEMU_SMP" "${DISP[@]}" -usb -device usb-tablet,id=tablet0,display=vga0 -cdrom "$ISO" -drive file="$EVID/target.qcow2",if=virtio,format=qcow2 -drive file="$EVID/backup.qcow2",if=virtio,format=qcow2 -boot d -display none -qmp unix:"$EVID/qmp.sock",server=on,wait=off -serial file:"$EVID/serial.log" "${FWARGS[@]}" >"$EVID/qemu.out" 2>&1 &
QPID=$!
echo "QEMU pid $QPID mode $MODE"
ready=0
for i in $(seq 1 150); do
  if grep -q "valeos: starting shell" "$EVID/serial.log" 2>/dev/null; then ready=1; break; fi
  if ! kill -0 $QPID 2>/dev/null; then break; fi
  sleep 2
done
echo "ready=$ready"
sleep 8
if [ "$ready" = 1 ]; then
  VALEOS_QMP="$EVID/qmp.sock" python3 tests/qemu_actions.py capture "$EVID/live-$MODE.png" 2>"$EVID/capture.err" || { echo "screenshot failed"; cat "$EVID/capture.err"; }
fi
tail -80 "$EVID/serial.log" 2>/dev/null || true
tail -20 "$EVID/qemu.out" 2>/dev/null || true
kill $QPID 2>/dev/null || true
wait $QPID 2>/dev/null || true
if [ "$ready" != 1 ]; then echo "SMOKE $MODE FAILED: shell not reached"; exit 1; fi
test -s "$EVID/live-$MODE.png" || { echo "SMOKE $MODE FAILED: no screenshot"; exit 1; }
echo "screenshot: $(ls -lh "$EVID/live-$MODE.png")"
exit 0
