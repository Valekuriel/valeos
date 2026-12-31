#!/bin/bash
# Build the local ValeOS store: test app packages (.vapp, tar.zst with manifest,
# icon.ppm and files/usr/share/valeos/apps/<id>/...) signed with Ed25519 like
# update packages, plus the store index (store.idx).
# Usage: tools/build-store-packages.sh OUTDIR SIGNKEY [VERSION] [REQUIRES] [SET]
# VERSION is the minimum running ValeOS version written to manifests. SET is
# "base" (default, 1.0.0 apps) or "updates" (newer versions for update tests).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:?outdir}"
SIGNKEY="${2:-${VALEOS_PKG_SIGNING_KEY:-}}"
MINVER="${3:-0.1.0-beta.14}"
REQUIRES="${4:-$MINVER}"
SET="${5:-base}"
if [ -z "$SIGNKEY" ] || [ ! -r "$SIGNKEY" ]; then
  echo "signing key missing (argument 2 or VALEOS_PKG_SIGNING_KEY)" >&2
  exit 1
fi
command -v openssl >/dev/null || { echo "openssl missing" >&2; exit 1; }
command -v tar >/dev/null || { echo "tar missing" >&2; exit 1; }
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
KEY_ID=$(openssl pkey -in "$SIGNKEY" -pubout -outform DER 2>/dev/null | sha256sum | awk '{print $1}')
[ "${#KEY_ID}" = 64 ] || { echo "cannot compute key ID from signing key" >&2; exit 1; }
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

make_icon() { # path r g b
  awk -v r="$2" -v g="$3" -v b="$4" 'BEGIN{
    printf "P6\n16 16\n255\n";
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
      if (x == 0 || y == 0 || x == 15 || y == 15) printf "%c%c%c", 28, 28, 38;
      else if ((x + y) % 3 == 0) printf "%c%c%c", int(r / 2), int(g / 2), int(b / 2);
      else printf "%c%c%c", r, g, b;
    }
  }' > "$1"
}

build_app() { # id version name description depends category r g b
  local id="$1" ver="$2" name="$3" desc="$4" depends="$5" cat="$6" r="$7" g="$8" b="$9"
  local stage="$WORK/$id"
  rm -rf "$stage"
  mkdir -p "$stage/files/usr/share/valeos/apps/$id"
  make_icon "$stage/icon.ppm" "$r" "$g" "$b"
  cat > "$stage/files/usr/share/valeos/apps/$id/README.txt" <<EOF
$name $ver
$desc
Lokaler ValeOS-Store-Testapp (0.1.0-beta.18 ValeOS-Store).
EOF
  cat > "$stage/files/usr/share/valeos/apps/$id/run.sh" <<EOF
#!/bin/sh
echo "$name $ver"
EOF
  chmod 0755 "$stage/files/usr/share/valeos/apps/$id/run.sh"
  if [ "$SET" = "updates" ]; then
    echo "Aktualisierte Fassung $ver." > "$stage/files/usr/share/valeos/apps/$id/UPDATE.txt"
  fi
  local files size
  files=$(find "$stage/files" -type f | wc -l | tr -d ' ')
  size=$(find "$stage/files" -type f -exec stat -c %s {} + | awk '{s+=$1} END {print s+0}')
  cat > "$stage/manifest" <<MANIFEST
format=1
id=$id
name=$name
version=$ver
description=$desc
icon=icon.ppm
entry=usr/share/valeos/apps/$id/run.sh
depends=$depends
category=$cat
requires=$REQUIRES
key_id=$KEY_ID
size=$size
files=$files
MANIFEST
  local pkg="valeos-$id-$ver.vapp"
  rm -f "$OUT/$pkg" "$OUT/$pkg.sig" "$OUT/$pkg.sha256"
  tar --zstd --sort=name --mtime='UTC 1970-01-01' --owner=0 --group=0 --numeric-owner \
    -cf "$OUT/$pkg" -C "$stage" manifest icon.ppm files
  ( cd "$OUT" && sha256sum "$pkg" > "$pkg.sha256" )
  openssl pkeyutl -sign -inkey "$SIGNKEY" -rawin -in "$OUT/$pkg" -out "$OUT/$pkg.sig"
  local sha
  sha=$(awk '{print $1}' "$OUT/$pkg.sha256")
  printf 'APP\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
    "$id" "$ver" "$name" "$desc" "$pkg" "$sha" "$(stat -c %s "$OUT/$pkg")" "$depends" "$cat" \
    >> "$WORK/store.idx"
  echo "store app: $pkg ($(stat -c %s "$OUT/$pkg") bytes, files=$files, depends=${depends:-none}, category=$cat, key_id=$KEY_ID)"
}

printf 'format=1\n' > "$WORK/store.idx"
if [ "$SET" = "updates" ]; then
  build_app basis 1.1.0 "Basis-Demo" "Kleines Basisprogramm fuer den lokalen Store." "" "System" 110 70 20
  build_app notizen 1.1.0 "Notizen Plus" "Notizen mit Suche und Merkliste." "basis>=1.1.0" "Buero" 70 90 110
  build_app rechner 1.3.0 "Rechner" "Einfacher Taschenrechner." "" "Werkzeuge" 60 100 60
else
  build_app basis 1.0.0 "Basis-Demo" "Kleines Basisprogramm fuer den lokalen Store." "" "System" 110 70 20
  build_app notizen 1.0.0 "Notizen Plus" "Notizen mit Suche und Merkliste." "basis>=1.0.0" "Buero" 70 90 110
  build_app rechner 1.2.0 "Rechner" "Einfacher Taschenrechner." "" "Werkzeuge" 60 100 60
fi
cp "$WORK/store.idx" "$OUT/store.idx"
echo "store index: $OUT/store.idx ($(grep -c '^APP' "$OUT/store.idx") apps)"
