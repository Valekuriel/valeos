#!/bin/bash
# Build and run the host-side UI benchmark. Downloads nothing; needs build/lvgl,
# build/liblvgl.a and build/fonts from a previous userland build.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
VERSION=$(tr -d '\n' < VERSION)
build_bench() {
  gcc -O2 -Wall -Wextra -U_FORTIFY_SOURCE -DLV_CONF_INCLUDE_SIMPLE -DVALEOS_BENCH -DVALEOS_VERSION="\"$VERSION\"" $2 \
    -Ibuild/lvgl -Isrc tests/host_ui_bench.c src/ui_logic.c src/ui_logic_files.c src/ui_update.c src/ui_boot.c src/ui_pkg.c src/ui_pkg_sig.c src/ui_store.c build/fonts/valeos_font_*.c \
    build/liblvgl.a -lm \
    -Wl,--wrap=open -Wl,--wrap=ioctl -Wl,--wrap=mmap -Wl,--wrap=munmap \
    -Wl,--wrap=usleep -Wl,--wrap=poll \
    -o "$1"
}
# Idle desktop with the ambient dots off (default) and on (6 dots, 200 ms tick).
echo "== host bench: animation off (default) =="
build_bench out/host_ui_bench ""
./out/host_ui_bench
echo "== host bench: animation on =="
build_bench out/host_ui_bench_anim -DVALEOS_BENCH_ANIM
./out/host_ui_bench_anim
