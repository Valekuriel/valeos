#!/bin/bash
# Generate the valeos UI fonts (Montserrat Medium, Latin-1 incl. umlauts) for LVGL.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
mkdir -p build/fonts
TTF="build/fonts/Montserrat-Medium.ttf"
FONT_COMMIT=555facfb2a18c72c3c0380f0d9c0f060453a9058
FONT_SHA256=dae47428bb041f9716604e0e07b5b0c8585b3bdd8183362f75c69fe7bb3cfaf4
if [ ! -f "$TTF" ]; then
  curl -fsSL "https://raw.githubusercontent.com/JulietaUla/Montserrat/$FONT_COMMIT/fonts/ttf/Montserrat-Medium.ttf" -o "$TTF"
fi
echo "$FONT_SHA256  $TTF" | sha256sum -c - >/dev/null
for s in 14 16 20 24 28; do
  npx --yes lv_font_conv@1.5.3 --font "$TTF" --size "$s" --bpp 4 --no-compress \
    --range 0x20-0x7F,0xA0-0xFF --format lvgl --lv-include lvgl.h \
    --lv-font-name "valeos_font_$s" -o "build/fonts/valeos_font_$s.c" >/dev/null
done
ls -lh build/fonts/valeos_font_*.c
