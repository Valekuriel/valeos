#!/bin/bash
# Local proof that the release package builder produces all five update
# package types with manifest, SHA-256 and allowed paths (no ISO, no network).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$TMP/root/usr/bin" "$TMP/root/usr/sbin" "$TMP/root/usr/lib/valeos" "$TMP/boot" "$TMP/out"
for b in valeos-shell valeos-boot valeosctl valeos-passwd; do echo "old-$b" > "$TMP/root/usr/bin/$b"; done
echo "old-valeosd" > "$TMP/root/usr/sbin/valeosd"
echo "old-script" > "$TMP/root/usr/lib/valeos/helper.sh"
echo "old-kernel" > "$TMP/boot/vmlinuz-lts"
echo "old-initramfs" > "$TMP/boot/initramfs.img"

bash "$ROOT/tools/build-update-packages.sh" "$TMP/out" "$TMP/root" "$TMP/boot" 0.2.0-beta.1 0.1.0-beta.14

for t in security performance qol driver system; do
  p="$TMP/out/valeos-0.2.0-beta.1-$t.vpkg"
  [ -f "$p" ] || { echo "missing package $t" >&2; exit 1; }
  [ -f "$p.sha256" ] || { echo "missing checksum $t" >&2; exit 1; }
  ( cd "$TMP/out" && sha256sum -c "valeos-0.2.0-beta.1-$t.vpkg.sha256" >/dev/null )
  list="$(tar --zstd -tf "$p")"
  printf '%s\n' "$list" | grep -qx 'manifest' || { echo "$t: no manifest" >&2; exit 1; }
  printf '%s\n' "$list" | grep -q '^files/usr/' || { echo "$t: no files/usr" >&2; exit 1; }
  if printf '%s\n' "$list" | grep -Eq '^files/(home|etc/valeos|var/lib/valeos)(/|$)'; then
    echo "$t: user data path in package" >&2; exit 1
  fi
  man="$(tar --zstd -xOf "$p" manifest)"
  for want in "format=1" "type=$t" "version=0.2.0-beta.1" "requires=0.1.0-beta.14" "migration=1"; do
    printf '%s\n' "$man" | grep -qx "$want" || { echo "$t: manifest lacks $want" >&2; exit 1; }
  done
  if [ "$t" = system ]; then
    printf '%s\n' "$man" | grep -qx 'restart=1' || { echo "system: restart must be 1" >&2; exit 1; }
    printf '%s\n' "$list" | grep -qx 'files/boot/vmlinuz-lts' || { echo "system: no kernel" >&2; exit 1; }
    printf '%s\n' "$list" | grep -qx 'files/boot/initramfs.img' || { echo "system: no initramfs" >&2; exit 1; }
    printf '%s\n' "$list" | grep -qx 'files/usr/bin/valeos-shell' || { echo "system: no shell" >&2; exit 1; }
    printf '%s\n' "$list" | grep -qx 'files/usr/lib/valeos/security-policy.conf' || { echo "system: no payload" >&2; exit 1; }
    printf '%s\n' "$man" | grep -q '^files=' || { echo "system: no files count" >&2; exit 1; }
  else
    printf '%s\n' "$man" | grep -qx 'restart=0' || { echo "$t: restart must be 0" >&2; exit 1; }
    if printf '%s\n' "$list" | grep -q '^files/boot/'; then echo "$t: boot file in live package" >&2; exit 1; fi
  fi
  printf '%s\n' "$man" | grep -q '^size=[1-9][0-9]*$' || { echo "$t: no size" >&2; exit 1; }
  printf '%s\n' "$man" | grep -q '^files=[1-9][0-9]*$' || { echo "$t: no file count" >&2; exit 1; }
  echo "ok package $t"
done
echo "update package build: PASS"
