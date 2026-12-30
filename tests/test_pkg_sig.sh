#!/bin/bash
# Host proof that the Ed25519 package signature verifier accepts a valid
# signature and rejects tampered, missing or wrong-key signatures with a clear
# message.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$TMP/out"
openssl genpkey -algorithm ED25519 -out "$TMP/sign.key"
openssl pkey -in "$TMP/sign.key" -pubout -out "$TMP/sign.pub"
openssl genpkey -algorithm ED25519 -out "$TMP/other.key"
openssl pkey -in "$TMP/other.key" -pubout -out "$TMP/other.pub"
printf 'valeos test package payload\n' > "$TMP/test.vpkg"
openssl pkeyutl -sign -inkey "$TMP/sign.key" -rawin -in "$TMP/test.vpkg" -out "$TMP/test.vpkg.sig"
gcc -O2 -Wall -Wextra -Werror -I"$ROOT/src" "$ROOT/tests/test_pkg_sig.c" "$ROOT/src/ui_pkg_sig.c" -o "$TMP/out/test_pkg_sig"
"$TMP/out/test_pkg_sig" "$TMP/test.vpkg" "$TMP/test.vpkg.sig" "$TMP/sign.pub" "$TMP/other.pub"
