#!/bin/bash
# Build and run the host-side mouse test. Sends real pointer events through
# the LVGL input callback (move, click, double click, drag, wheel) and checks
# notes, window geometry, focus, Files, Settings, dialogs, context menus,
# the start menu, the taskbar, the Updates window and the installer privacy
# page. Modes: 1 notes, 2 geometry, 3 Files, 4 Settings, 5 start/context
# menus/taskbar/dialogs, 6 Updates with a local HTTP feed (no internet).
# Needs build/lvgl, build/liblvgl.a and build/fonts from a previous userland
# build, like tests/bench_host.sh.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
VERSION=$(tr -d '\n' < VERSION)
gcc -O2 -Wall -Wextra -Werror -U_FORTIFY_SOURCE -DLV_CONF_INCLUDE_SIMPLE \
  -DVALEOS_BENCH -DVALEOS_VERSION="\"$VERSION\"" \
  -Ibuild/lvgl -Isrc tests/host_ui_mouse.c src/ui_logic.c src/ui_logic_files.c src/ui_update.c src/ui_boot.c \
  build/fonts/valeos_font_*.c build/liblvgl.a -lm \
  -Wl,--wrap=open -Wl,--wrap=ioctl -Wl,--wrap=mmap -Wl,--wrap=munmap \
  -Wl,--wrap=usleep -Wl,--wrap=poll \
  -o out/host_ui_mouse
rm -rf /tmp/pf/notizen /tmp/pf/files
mkdir -p /tmp/pf/notizen /tmp/pf/files/Ordner out
printf 'Brot\nMilch\n' > /tmp/pf/notizen/Arbeit.txt
printf 'Rezept\n' > /tmp/pf/files/Ordner/Rezept.txt
for i in $(seq -w 1 30); do echo "Datei $i" > "/tmp/pf/files/f$i.txt"; done
rm -f /tmp/valeos-settings.conf
export VALEOS_NOTES_DIR=/tmp/pf/notizen
export VALEOS_FILES_HOME=/tmp/pf/files
timeout 90 ./out/host_ui_mouse 1
timeout 30 ./out/host_ui_mouse 2
rm -f /tmp/valeos-settings.conf
timeout 60 ./out/host_ui_mouse 3
rm -f /tmp/valeos-settings.conf
timeout 60 ./out/host_ui_mouse 4
rm -f /tmp/valeos-settings.conf
timeout 90 ./out/host_ui_mouse 5
# Mode 6: Updates against the local test feed (no internet access).
rm -rf /tmp/pf/update
mkdir -p /tmp/pf/update/data
rm -f /tmp/pf/update/state /tmp/pf/update/port /tmp/valeos-settings.conf
python3 tests/update_feed_server.py /tmp/pf/update/data /tmp/pf/update/port >/tmp/pf/update/server.log 2>&1 &
SRV=$!
trap 'kill "$SRV" 2>/dev/null || true' EXIT
for i in $(seq 1 100); do [ -s /tmp/pf/update/port ] && break; sleep 0.05; done
PORT=$(cat /tmp/pf/update/port)
VALEOS_UPDATE_STATE=/tmp/pf/update/state \
VALEOS_UPDATE_DIR=/tmp/pf/update/data \
VALEOS_BOOT_DIR=/tmp/pf/update/boot \
VALEOS_BOOT_GRUB=/tmp/pf/update/grub-valeos.cfg \
VALEOS_UPDATE_FEED="http://127.0.0.1:$PORT/releases.json" \
  timeout 120 ./out/host_ui_mouse 6
kill "$SRV" 2>/dev/null || true
wait "$SRV" 2>/dev/null || true
trap - EXIT

rm -f /tmp/valeos-settings.conf
rm -f /tmp/pf/update/state
# Mode 7: boot slot switch, start marker, automatic and manual fallback.
rm -rf /tmp/pf/boot
mkdir -p /tmp/pf/boot/data
rm -f /tmp/valeos-settings.conf
VALEOS_UPDATE_STATE=/tmp/pf/boot/state \
VALEOS_UPDATE_DIR=/tmp/pf/boot/data \
VALEOS_BOOT_DIR=/tmp/pf/boot/boot \
VALEOS_BOOT_GRUB=/tmp/pf/boot/grub-valeos.cfg \
VALEOS_BOOT_ROOT=test-root-uuid \
  timeout 90 ./out/host_ui_mouse 7
rm -f /tmp/valeos-settings.conf
rm -rf /tmp/pf/boot
