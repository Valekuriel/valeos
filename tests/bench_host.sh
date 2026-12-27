#!/bin/bash
# Build and run the host-side UI benchmark. Downloads nothing; needs build/lvgl,
# build/liblvgl.a and build/fonts from a previous userland build.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
VERSION=$(tr -d '\n' < VERSION)
gcc -O2 -Wall -Wextra -U_FORTIFY_SOURCE -DLV_CONF_INCLUDE_SIMPLE -DVALEOS_VERSION="\"$VERSION\"" \
  -Ibuild/lvgl -Isrc tests/host_ui_bench.c src/ui_logic.c build/fonts/valeos_font_*.c \
  build/liblvgl.a -lm \
  -Wl,--wrap=open -Wl,--wrap=ioctl -Wl,--wrap=mmap -Wl,--wrap=munmap \
  -Wl,--wrap=usleep -Wl,--wrap=poll \
  -o out/host_ui_bench
./out/host_ui_bench
