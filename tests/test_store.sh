#!/bin/bash
# Host proof for the local ValeOS store: the store builder creates signed .vapp
# packages (manifest, icon, files, dependencies) and store.idx; the C test
# installs/removes apps, checks dependencies and rejects bad checksums, wrong
# keys, key_id mismatch, bad paths and invalid icons.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$TMP/feed" "$TMP/updates" "$TMP/work" "$TMP/keys"
openssl genpkey -algorithm ED25519 -out "$TMP/sign.key"
openssl pkey -in "$TMP/sign.key" -pubout -out "$TMP/sign.pub"
openssl genpkey -algorithm ED25519 -out "$TMP/other.key"
openssl pkey -in "$TMP/other.key" -pubout -out "$TMP/other.pub"
KEY_ID=$(openssl pkey -in "$TMP/sign.key" -pubout -outform DER | sha256sum | awk '{print $1}')

bash "$ROOT/tools/build-store-packages.sh" "$TMP/feed" "$TMP/sign.key" 0.1.0-beta.14
bash "$ROOT/tools/build-store-packages.sh" "$TMP/updates" "$TMP/sign.key" 0.1.0-beta.14 "" updates

# Basic package checks: existence, signature, checksum, manifest and paths.
for app in basis-1.0.0 notizen-1.0.0 rechner-1.2.0; do
  p="$TMP/feed/valeos-$app.vapp"
  [ -s "$p" ] || { echo "missing $p" >&2; exit 1; }
  [ "$(stat -c %s "$p.sig")" = 64 ] || { echo "$app: sig not 64 bytes" >&2; exit 1; }
  ( cd "$TMP/feed" && sha256sum -c "valeos-$app.vapp.sha256" >/dev/null )
  openssl pkeyutl -verify -pubin -inkey "$TMP/sign.pub" -rawin -in "$p" -sigfile "$p.sig" >/dev/null
  list=$(tar --zstd -tf "$p")
  printf '%s\n' "$list" | grep -qx 'manifest'
  printf '%s\n' "$list" | grep -qx 'icon.ppm'
  id=${app%-*}
  printf '%s\n' "$list" | grep -q "^files/usr/share/valeos/apps/$id/"
  man=$(tar --zstd -xOf "$p" manifest)
	for want in "format=1" "id=$id" "icon=icon.ppm" "key_id=$KEY_ID" "requires=0.1.0-beta.14"; do
    printf '%s\n' "$man" | grep -qx "$want" || { echo "$app: manifest lacks $want" >&2; exit 1; }
  done
  if printf '%s\n' "$list" | grep -Eq '^files/(etc|home|var/lib/valeos|usr/bin|usr/lib)(/|$)'; then
    echo "$app: system path in store package" >&2; exit 1
  fi
done
man=$(tar --zstd -xOf "$TMP/feed/valeos-notizen-1.0.0.vapp" manifest)
	printf '%s\n' "$man" | grep -q '^category=Buero$' || { echo "notizen: missing category" >&2; exit 1; }
printf '%s\n' "$man" | grep -qx 'depends=basis>=1.0.0' || { echo "notizen: missing dependency" >&2; exit 1; }
printf '%s\n' "$(cat "$TMP/feed/store.idx")" | grep -q '^APP	basis	1.0.0	Basis-Demo	' || { echo "index lacks basis" >&2; exit 1; }
	printf '%s\n' "$(cat "$TMP/feed/store.idx")" | grep -q $'^APP\tnotizen\t1.0.0\tNotizen Plus\t.*\tbasis>=1.0.0\tBuero$' || { echo "index lacks notizen dependency/category" >&2; exit 1; }
	printf '%s\n' "$(cat "$TMP/updates/store.idx")" | grep -q $'^APP\tbasis\t1.1.0\tBasis-Demo\t.*\tSystem$' || { echo "updates index lacks basis 1.1.0" >&2; exit 1; }
	var_list=$(tar --zstd -tf "$TMP/updates/valeos-basis-1.1.0.vapp")
	printf '%s\n' "$var_list" | grep -q '^files/usr/share/valeos/apps/basis/UPDATE.txt$' || { echo "updates package lacks UPDATE.txt" >&2; exit 1; }
	openssl pkeyutl -verify -pubin -inkey "$TMP/sign.pub" -rawin -in "$TMP/updates/valeos-basis-1.1.0.vapp" -sigfile "$TMP/updates/valeos-basis-1.1.0.vapp.sig" >/dev/null

# Variant packages: signed with the real key but with one broken property.
make_variant() { # name, source app, shell snippet run on stage
  local name="$1" src="$2" snippet="$3"
  local stage="$TMP/var-$name"
  mkdir -p "$stage"
  tar --zstd -xf "$TMP/feed/valeos-$src.vapp" -C "$stage"
  ( cd "$stage" && eval "$snippet" )
  # Recompute size/files in the manifest and repack deterministically.
  local files size
  files=$(find "$stage/files" -type f | wc -l | tr -d ' ')
  size=$(find "$stage/files" -type f -exec stat -c %s {} + | awk '{s+=$1} END {print s+0}')
  sed -i "s/^files=.*/files=$files/; s/^size=.*/size=$size/" "$stage/manifest"
  tar --zstd --sort=name --mtime='UTC 1970-01-01' --owner=0 --group=0 --numeric-owner \
    -cf "$TMP/$name.vapp" -C "$stage" manifest icon.ppm files
  openssl pkeyutl -sign -inkey "$TMP/sign.key" -rawin -in "$TMP/$name.vapp" -out "$TMP/$name.sig"
}
ZEROS=$(printf '0%.0s' $(seq 1 64))
make_variant badkeyid basis-1.0.0 "sed -i 's/^key_id=.*/key_id=$ZEROS/' manifest"
make_variant badpath basis-1.0.0 'mkdir -p files/etc/valeos && printf "evil\n" > files/etc/valeos/evil.txt'
make_variant badicon basis-1.0.0 'printf "P6\n4 4\n255\n" > icon.ppm && awk "BEGIN{for(i=0;i<48;i++) printf \"%c\", 10}" >> icon.ppm'

# Store package with a second (unrelated) key in the vault must still accept
# the real key: verify the trust store has only the test key here.
cd "$ROOT"
gcc -O2 -Wall -Wextra -Werror -Isrc -DVALEOS_TEST_VER='"0.1.0-beta.14"' \
  tests/test_store.c src/ui_store.c src/ui_pkg_sig.c src/ui_update.c src/ui_pkg.c src/ui_boot.c \
  -o "$TMP/test_store"
"$TMP/test_store" "$TMP/feed" "$TMP/work" "$TMP/sign.pub" "$TMP/other.pub" "$KEY_ID" \
  "$TMP/badkeyid.vapp" "$TMP/badkeyid.sig" \
  "$TMP/badpath.vapp" "$TMP/badpath.sig" \
  "$TMP/badicon.vapp" "$TMP/badicon.sig" "$TMP/updates"
echo "store packages and logic: PASS"
