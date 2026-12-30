#!/bin/bash
# Build and run the host-side mouse test. Sends real pointer events through
# the LVGL input callback (move, click, double click, drag, wheel) and checks
# notes, window geometry, focus, Files, Settings, dialogs, context menus,
# the start menu and the taskbar. Modes: 1 notes, 2 geometry, 3 Files,
# 4 Settings, 5 start/context menus/taskbar/dialogs. Needs build/lvgl,
# build/liblvgl.a and build/fonts from a previous userland build, like
# tests/bench_host.sh.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
VERSION=$(tr -d '\n' < VERSION)
gcc -O2 -Wall -Wextra -Werror -U_FORTIFY_SOURCE -DLV_CONF_INCLUDE_SIMPLE \
  -DVALEOS_BENCH -DVALEOS_VERSION="\"$VERSION\"" \
  -Ibuild/lvgl -Isrc tests/host_ui_mouse.c src/ui_logic.c src/ui_logic_files.c \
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

rm -f /tmp/valeos-settings.conf
