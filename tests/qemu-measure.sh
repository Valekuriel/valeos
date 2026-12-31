#!/bin/bash
# QEMU reference measurement (0.1.0-beta.20, point 6): fresh live ISO with
# 2 GB RAM and a 20 GB disk under TCG. Measures wall boot time to the shell,
# kernel uptime at shell start, idle guest RAM at 10 s and taskbar Start
# response inside the shell. Writes out/measure/summary.txt.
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
V=$(tr -d '\n' < VERSION)
ISO="out/valeos-$V-amd64.iso"
D="out/measure"
rm -rf "$D" && mkdir -p "$D"
[ -s "$ISO" ] || { echo "measure: ISO missing: $ISO" >&2; exit 1; }
qemu-img create -f qcow2 "$D/disk.qcow2" 20G >/dev/null
export VALEOS_QMP="$D/qmp.sock"
export VALEOS_QMP_DEVICE="vga0"
ACT="python3 tests/qemu_actions.py"
"$QEMU_BIN" -accel "$QEMU_ACCEL" "${QEMU_EXTRA[@]}" -m "$QEMU_MEM" -smp "$QEMU_SMP" \
  -vga none -device VGA,id=vga0 -usb -device usb-tablet,id=tablet0,display=vga0 \
  -cdrom "$ISO" -drive file="$D/disk.qcow2",if=virtio,format=qcow2 -boot d \
  -display none -qmp unix:"$D/qmp.sock",server=on,wait=off \
  -serial file:"$D/serial.log" >"$D/qemu.out" 2>&1 &
QPID=$!
trap 'kill "$QPID" 2>/dev/null || true; wait "$QPID" 2>/dev/null || true' EXIT
T0=$(date +%s%N)
wait_line() {
  local pat="$1" lim="${2:-300}" i
  for i in $(seq 1 "$lim"); do
    grep -q "$pat" "$D/serial.log" 2>/dev/null && return 0
    kill -0 "$QPID" 2>/dev/null || return 1
    sleep 0.5
  done
  return 1
}
wait_line "valeos: starting shell" 300 || { tail -60 "$D/serial.log"; echo "measure: shell not reached" >&2; exit 1; }
T1=$(date +%s%N)
BOOT_MS=$(( (T1 - T0) / 1000000 ))
SPAWN_LINE=$(grep -m1 "valeos: starting shell" "$D/serial.log" || true)
KERNEL_UPTIME=$(sed -n 's/.* t=\([0-9.]*\).*/\1/p' <<<"$SPAWN_LINE" | head -1)
READY_LINE=$(grep -m1 "valeos-shell: ready" "$D/serial.log" || true)
SETUP_MS=$(sed -n 's/.*setup_ms=\([0-9]*\).*/\1/p' <<<"$READY_LINE" | head -1)
wait_line "valeos: login required" 120 || true
sleep 2
$ACT type valeos; sleep 0.5; $ACT key ret; sleep 11
wait_line "valeos: perf t10s" 120 || { tail -40 "$D/serial.log"; echo "measure: t10s perf log missing" >&2; exit 1; }
PERF_LINE=$(grep -m1 "valeos: perf t10s" "$D/serial.log" || true)
RSS_KB=$(sed -n 's/.* rss_kb=\([0-9]*\).*/\1/p' <<<"$PERF_LINE" | head -1)
MEM_TOTAL=$(sed -n 's/.* mem_total_kb=\([0-9]*\).*/\1/p' <<<"$PERF_LINE" | head -1)
MEM_AVAIL=$(sed -n 's/.* mem_avail_kb=\([0-9]*\).*/\1/p' <<<"$PERF_LINE" | head -1)
# Open the start menu from the taskbar with a real pointer click.
MEASURE_BEFORE=$(grep -c "measure taskbar_start_ms=" "$D/serial.log" 2>/dev/null || true)
$ACT click 48 776; sleep 2
MEASURE_LINE=$(grep "valeos: measure taskbar_start_ms=" "$D/serial.log" | tail -1 || true)
TASKBAR_MS=$(sed -n 's/.*taskbar_start_ms=\([0-9]*\).*/\1/p' <<<"$MEASURE_LINE" | head -1)
if [ -z "$KERNEL_UPTIME" ] || [ -z "$MEM_TOTAL" ] || [ -z "$MEM_AVAIL" ] || [ -z "$TASKBAR_MS" ]; then
  echo "measure: missing values (kernel='$KERNEL_UPTIME' mem='$MEM_TOTAL/$MEM_AVAIL' taskbar='$TASKBAR_MS')" >&2
  tail -60 "$D/serial.log" >&2
  exit 1
fi
{
  echo "version=$V"
  echo "mode=bios"
  echo "accel=$QEMU_ACCEL"
  echo "smp=$QEMU_SMP"
  echo "mem_mb=$QEMU_MEM"
  echo "disk_gb=20"
  echo "boot_wall_ms=$BOOT_MS"
  echo "kernel_uptime_s=$KERNEL_UPTIME"
  echo "shell_ready_setup_ms=${SETUP_MS:-?}"
  echo "shell_rss_kb=${RSS_KB:-?}"
  echo "guest_mem_total_kb=$MEM_TOTAL"
  echo "guest_mem_avail_kb=$MEM_AVAIL"
  echo "taskbar_start_ms=$TASKBAR_MS"
} | tee "$D/summary.txt"
echo "measure: summary=$D/summary.txt"
exit 0
