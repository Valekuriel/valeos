#!/bin/bash
# Build ValeOS update packages (.vpkg = tar.zst with manifest + files/usr/...).
# Usage: tools/build-update-packages.sh OUTDIR SYSROOT BOOTDIR [VERSION] [REQUIRES]
# SYSROOT is the built root filesystem (or a test tree), BOOTDIR contains
# vmlinuz-lts and initramfs.img for the system package.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:?outdir}"
SYSROOT="${2:?sysroot}"
BOOTDIR="${3:?bootdir}"
PKGVER="${4:-$(tr -d '\n' < "$ROOT/VERSION")}"
REQUIRES="${5:-0.1.0-beta.14}"
mkdir -p "$OUT" "$OUT/.work"
OUT="$(cd "$OUT" && pwd)"
SYSROOT="$(cd "$SYSROOT" && pwd)"
BOOTDIR="$(cd "$BOOTDIR" && pwd)"
PAYLOAD="$ROOT/tools/update-payload"
SIGNKEY="${VALEOS_PKG_SIGNING_KEY:-}"
if [ -z "$SIGNKEY" ] || [ ! -r "$SIGNKEY" ]; then
  echo "VALEOS_PKG_SIGNING_KEY must point to the Ed25519 signing key (see keys/README.md)" >&2
  exit 1
fi
command -v openssl >/dev/null || { echo "openssl missing" >&2; exit 1; }
KEYS_DIR="${VALEOS_PKG_KEYS_DIR:-$ROOT/keys}"
# Package key ID = SHA-256 over the DER SubjectPublicKeyInfo of the signing key.
KEY_ID=$(openssl pkey -in "$SIGNKEY" -pubout -outform DER 2>/dev/null | sha256sum | awk '{print $1}')
[ "${#KEY_ID}" = 64 ] || { echo "cannot compute package key ID from signing key" >&2; exit 1; }

copy_payload() {
  local type="$1" dest="$2"
  mkdir -p "$dest"
  cp -a "$PAYLOAD/$type/." "$dest/"
}

add_system_files() {
  local dest="$1"
  copy_payload security "$dest"
  copy_payload performance "$dest"
  copy_payload qol "$dest"
  copy_payload driver "$dest"
  local f
  for f in usr/bin/valeos-shell usr/bin/valeos-boot usr/bin/valeosctl usr/bin/valeos-passwd usr/sbin/valeosd; do
    if [ -f "$SYSROOT/$f" ]; then
      mkdir -p "$dest/$(dirname "$f")"
      cp -a "$SYSROOT/$f" "$dest/$f"
    fi
  done
  if [ -d "$SYSROOT/usr/lib/valeos" ]; then
    mkdir -p "$dest/usr/lib/valeos"
    for f in "$SYSROOT"/usr/lib/valeos/*.sh; do
      [ -f "$f" ] && cp -a "$f" "$dest/usr/lib/valeos/"
    done
  fi
  local k keys=0
  if [ -d "$KEYS_DIR" ]; then
    for k in "$KEYS_DIR"/*.pub.pem; do
      [ -f "$k" ] || continue
      mkdir -p "$dest/usr/lib/valeos/keys"
      cp -a "$k" "$dest/usr/lib/valeos/keys/$(basename "$k")"
      keys=$((keys + 1))
    done
  fi
  [ "$keys" -gt 0 ] || { echo "no public keys (*.pub.pem) in $KEYS_DIR" >&2; exit 1; }
  mkdir -p "$dest/boot"
  for f in vmlinuz-lts initramfs.img; do
    if [ -f "$BOOTDIR/$f" ]; then
      cp -a "$BOOTDIR/$f" "$dest/boot/$f"
    else
      echo "warning: $BOOTDIR/$f missing, system package has no $f" >&2
    fi
  done
}

build_pkg() {
  local type="$1"
  local restart=0
  [ "$type" = system ] && restart=1
  local stage="$OUT/.work/$type"
  rm -rf "$stage"
  mkdir -p "$stage/files"
  if [ "$type" = system ]; then
    add_system_files "$stage/files"
  else
    copy_payload "$type" "$stage/files"
  fi
  local files size
  files=$(find "$stage/files" -type f | wc -l | tr -d ' ')
  size=$(find "$stage/files" -type f -exec stat -c %s {} + | awk '{s+=$1} END {print s+0}')
  [ "$files" -gt 0 ] || { echo "no files for package $type" >&2; exit 1; }
  cat > "$stage/manifest" <<MANIFEST
format=1
type=$type
version=$PKGVER
key_id=$KEY_ID
size=$size
requires=$REQUIRES
replaces=$type-$REQUIRES
restart=$restart
migration=1
files=$files
MANIFEST
  local name="valeos-$PKGVER-$type.vpkg"
  rm -f "$OUT/$name" "$OUT/$name.sha256" "$OUT/$name.sig"
  tar --zstd --sort=name --mtime='UTC 1970-01-01' --owner=0 --group=0 --numeric-owner \
    -cf "$OUT/$name" -C "$stage" manifest files
  ( cd "$OUT" && sha256sum "$name" > "$name.sha256" )
  openssl pkeyutl -sign -inkey "$SIGNKEY" -rawin -in "$OUT/$name" -out "$OUT/$name.sig"
  echo "package: $name ($(stat -c %s "$OUT/$name") bytes, files=$files, sig=Ed25519, key_id=$KEY_ID)"
}

for t in security performance qol driver system; do
  build_pkg "$t"
done
rm -rf "$OUT/.work"
