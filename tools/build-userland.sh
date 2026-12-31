#!/bin/bash
# Build the ValeOS userland binaries on the Ubuntu runner.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
mkdir -p build/obj assets
LVGL_VER=8.3.11
if [ ! -d build/lvgl ]; then
  curl -fsSL "https://github.com/lvgl/lvgl/archive/refs/tags/v${LVGL_VER}.tar.gz" -o build/lvgl.tar.gz
  tar -xzf build/lvgl.tar.gz -C build
  mv "build/lvgl-${LVGL_VER}" build/lvgl
fi
find build/lvgl/src -name '*.c' > build/lvgl-srcs.txt
echo "Compiling $(wc -l < build/lvgl-srcs.txt) LVGL source files"
cat build/lvgl-srcs.txt | xargs -P"$(nproc)" -I{} bash -c '
  f="$1"; o="build/obj/$(echo "$f" | tr "/" "_").o"
  gcc -O2 -w -DLV_CONF_INCLUDE_SIMPLE -Ibuild/lvgl -Isrc -c "$f" -o "$o"
' _ {}
ar rcs build/liblvgl.a build/obj/*.o
bash tools/gen-fonts.sh
VERSION=$(tr -d '\n' < VERSION)
gcc -O2 -Wall -Wextra -Werror -DLV_CONF_INCLUDE_SIMPLE -DVALEOS_VERSION=\"$VERSION\" -Ibuild/lvgl -Isrc \
  src/ui.c src/ui_logic.c src/ui_logic_files.c src/ui_update.c src/ui_boot.c src/ui_pkg.c src/ui_pkg_sig.c src/ui_store.c build/fonts/valeos_font_*.c build/liblvgl.a -lm -static -o assets/valeos-shell
gcc -O2 -Wall -Wextra -Werror -DVALEOS_VERSION=\"$VERSION\" src/valeos-boot.c src/ui_boot.c src/ui_update.c src/ui_pkg.c -static -o assets/valeos-boot
gcc -O2 -Wall -Wextra -Werror -DVALEOS_VERSION=\"$VERSION\" src/valeosd.c -static -o assets/valeosd
gcc -O2 -Wall -Wextra -Werror src/valeosctl.c -static -o assets/valeosctl
gcc -O2 -Wall -Wextra -Werror -Isrc src/valeos-passwd.c src/ui_logic.c -static -o assets/valeos-passwd
file assets/valeos-shell assets/valeosd assets/valeosctl assets/valeos-passwd
ls -lh assets
