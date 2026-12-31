#!/bin/bash
# Host proof for Ed25519 package signatures and key rotation: multiple public
# keys in the store are valid in parallel, the manifest key ID selects the
# key, a retired old key rejects old packages, and tampered/missing/wrong-key
# signatures fail with a clear message.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$TMP/out" "$TMP/keys" "$TMP/keys-new" "$TMP/empty"
openssl genpkey -algorithm ED25519 -out "$TMP/old.key"
openssl pkey -in "$TMP/old.key" -pubout -out "$TMP/keys/old.pub.pem"
openssl genpkey -algorithm ED25519 -out "$TMP/new.key"
openssl pkey -in "$TMP/new.key" -pubout -out "$TMP/keys/new.pub.pem"
openssl genpkey -algorithm ED25519 -out "$TMP/other.key"
openssl pkey -in "$TMP/other.key" -pubout -out "$TMP/other.pub"
cp "$TMP/keys/new.pub.pem" "$TMP/keys-new/new.pub.pem"
# Non-key files in the directory must be ignored.
printf 'not a key\n' > "$TMP/keys/README.txt"
printf 'valeos test package payload\n' > "$TMP/test.vpkg"
openssl pkeyutl -sign -inkey "$TMP/old.key" -rawin -in "$TMP/test.vpkg" -out "$TMP/test.vpkg.old.sig"
openssl pkeyutl -sign -inkey "$TMP/new.key" -rawin -in "$TMP/test.vpkg" -out "$TMP/test.vpkg.new.sig"
OLD_ID=$(openssl pkey -in "$TMP/old.key" -pubout -outform DER | sha256sum | awk '{print $1}')
NEW_ID=$(openssl pkey -in "$TMP/new.key" -pubout -outform DER | sha256sum | awk '{print $1}')
gcc -O2 -Wall -Wextra -Werror -I"$ROOT/src" "$ROOT/tests/test_pkg_sig.c" \
  "$ROOT/src/ui_pkg_sig.c" "$ROOT/src/ui_update.c" "$ROOT/src/ui_pkg.c" "$ROOT/src/ui_boot.c" \
  -o "$TMP/out/test_pkg_sig"
"$TMP/out/test_pkg_sig" "$TMP/test.vpkg" "$TMP/test.vpkg.old.sig" "$TMP/test.vpkg.new.sig" \
  "$TMP/keys" "$TMP/keys-new" "$TMP/keys/old.pub.pem" "$TMP/keys/new.pub.pem" \
  "$TMP/other.pub" "$OLD_ID" "$NEW_ID"
