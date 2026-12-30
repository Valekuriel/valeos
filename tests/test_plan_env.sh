#!/bin/bash
# Host test for the plan environment writer (0.1.0-beta.14): valeos-plan.sh
# writes the install plan with scripts/valeos-plan-env.sh, valeos-install.sh
# reads it with `source`. Values from the disk (model, filesystem label) must
# survive exactly, including spaces and shell syntax, and must never run.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
T="$(mktemp -d /tmp/valeos-plan-env-test.XXXXXX)"
trap 'rm -rf "$T"' EXIT
FAIL=0
check() { if ! eval "$2"; then echo "FAIL: $1"; FAIL=1; fi; }
# shellcheck source=/dev/null
. "$ROOT/scripts/valeos-plan-env.sh"

P="$T/plan.env"
check "write returns 0" 'write_plan_env "$P" \
    PLANID=ab12cd34 DISK=/dev/vda DSIZE=34359738368 BOOTMODE=uefi \
    OLD_FS=vfat OLD_LABEL="EFI System" OLD_UUID=1234-ABCD \
    MODEL="QEMU HARDDISK" WIN_PATH="" WIN_FS=ntfs \
    FINGERPRINT=0123456789abcdef01234567 HAS_ESP=1 NEW_ESP=0'
check "file exists" '[ -f "$P" ] && [ ! -e "$P.tmp" ]'
# Read back the way valeos-install.sh does.
( set -u; source "$P";
  [ "$OLD_LABEL" = "EFI System" ] || exit 11
  [ "$MODEL" = "QEMU HARDDISK" ] || exit 12
  [ "$DISK" = "/dev/vda" ] || exit 13
  [ "$WIN_PATH" = "" ] || exit 14
  [ "$WIN_FS" = "ntfs" ] || exit 15
  [ "$OLD_UUID" = "1234-ABCD" ] || exit 16
  [ "$FINGERPRINT" = "0123456789abcdef01234567" ] || exit 17 ) 2>"$T/err"
check "values round-trip without errors" '[ $? = 0 ] && [ ! -s "$T/err" ]'

# Shell syntax in a label must stay data: no command runs, no substitution.
MARK="$T/injected"
LABEL="$(printf '$(touch %s) `touch %s` ; touch %s' "$MARK" "$MARK" "$MARK")"
MODEL="Platte \"Quatsch\" 'x' & <y>"
write_plan_env "$P" OLD_LABEL="$LABEL" MODEL="$MODEL" FINGERPRINT=none
check "second plan written" '[ -f "$P" ]'
( source "$P" )
check "no command ran" '[ ! -e "$MARK" ]'
( source "$P"; [ "$OLD_LABEL" = "$LABEL" ] && [ "$MODEL" = "$MODEL" ] ) 2>"$T/err2"
check "syntax label and quotes round-trip" '[ $? = 0 ] && [ ! -s "$T/err2" ]'

# Umlauts, newline and a value containing = survive too.
write_plan_env "$P" OLD_LABEL="Größe" MODEL=$'Zeile1\nZeile2' FINGERPRINT="a=b"
( source "$P"; [ "$OLD_LABEL" = "Größe" ] && [ "$MODEL" = $'Zeile1\nZeile2' ] && [ "$FINGERPRINT" = "a=b" ] )
check "umlaut, newline and = round-trip" '[ $? = 0 ]'

# Bad keys are rejected and leave the old file untouched.
cp "$P" "$T/keep.env"
check "bad key returns 1" '! write_plan_env "$P" "BAD-KEY=1" "lower=2"'
check "bad key writes nothing" 'cmp -s "$P" "$T/keep.env" && [ ! -e "$P.tmp" ]'
check "empty key returns 1" '! write_plan_env "$P" "=1"'
check "no file name returns 1" '! write_plan_env "" "A=1"'

if [ "$FAIL" = 0 ]; then echo "plan env tests: OK"; exit 0; fi
echo "plan env tests: FAILED"; exit 1
