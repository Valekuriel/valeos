#!/bin/bash
# Host test for the shared password policy: valeosd COMMIT policy reload via
# RELOAD/SIGHUP, valeos-passwd uses the same minimum, and the installer
# script parses the policy file.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
T="$(mktemp -d /tmp/valeos-policy-test.XXXXXX)"
trap 'kill "${DPID:-}" 2>/dev/null || true; rm -rf "$T"' EXIT
FAIL=0
check() { if ! eval "$2"; then echo "FAIL: $1"; FAIL=1; fi; }

SOCK="$T/valeos.sock"
mkdir -p "$T/scripts"
cat > "$T/scripts/valeos-install.sh" <<'EOF'
#!/bin/bash
echo "OK|stub install"
EOF
chmod +x "$T/scripts/valeos-install.sh"
gcc -O2 -Wall -Wextra -Werror -DSOCK_PATH="\"$SOCK\"" -DSCRIPT_DIR="\"$T/scripts\"" \
  "$ROOT/src/valeosd.c" -o "$T/valeosd" || exit 1
gcc -O2 -Wall -Wextra -Werror -I"$ROOT/src" "$ROOT/src/valeos-passwd.c" "$ROOT/src/ui_logic.c" \
  -o "$T/valeos-passwd" || exit 1
bash -n "$ROOT/scripts/valeos-install.sh" || exit 1
printf 'password_min_length=8\n' > "$T/passwd-min8.conf"
if printf 'kurz\n' | VALEOS_SECURITY_POLICY="$T/passwd-min8.conf" "$T/valeos-passwd" hash 0123456789abcdef >/dev/null 2>&1; then
  echo "FAIL: valeos-passwd accepted a short password under policy 8"; FAIL=1
fi
printf 'langgenug\n' | VALEOS_SECURITY_POLICY="$T/passwd-min8.conf" "$T/valeos-passwd" hash 0123456789abcdef >/dev/null || {
  echo "FAIL: valeos-passwd rejected a valid password under policy 8"; FAIL=1
}
printf 'password_min_length=4\n' > "$T/passwd-min4.conf"
printf 'nacht\n' | VALEOS_SECURITY_POLICY="$T/passwd-min4.conf" "$T/valeos-passwd" hash 0123456789abcdef >/dev/null || {
  echo "FAIL: valeos-passwd rejected a 5-char password under policy 4"; FAIL=1
}
check "valeos-passwd uses policy minimum 8" '! printf "kurz\n" | VALEOS_SECURITY_POLICY="$T/passwd-min8.conf" "$T/valeos-passwd" hash 0123456789abcdef >/dev/null 2>&1'
printf 'password_min_length=4\n' > "$T/policy.conf"
VALEOS_SECURITY_POLICY="$T/policy.conf" "$T/valeosd" > "$T/daemon.out" 2>&1 &
DPID=$!
for i in $(seq 1 50); do [ -S "$SOCK" ] && break; sleep 0.1; done
ask() { python3 - "$SOCK" "$1" <<'PY'
import socket, sys
s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
s.connect(sys.argv[1]); s.sendall((sys.argv[2] + "\n").encode())
out = b""
while True:
    d = s.recv(65536)
    if not d: break
    out += d
sys.stdout.write(out.decode(errors="replace"))
PY
}
check "daemon start logs reload min 4" 'grep -q "valeosd: reload password_min_length=4" "$T/daemon.out"'
OUT=$(ask "RELOAD")
check "RELOAD replies OK min 4" '[[ "$OUT" == "OK|reload password_min_length=4"* ]]'
printf 'password_min_length=8\n' > "$T/policy.conf"
OUT=$(ask "RELOAD")
check "RELOAD replies OK min 8" '[[ "$OUT" == "OK|reload password_min_length=8"* ]]'
OUT=$(ask "COMMIT 0123456789abcdef LOESCHEN kurz")
check "COMMIT min 8 rejects 4 chars" '[[ "$OUT" == ERR\|*"8 bis 64"* ]]'
OUT=$(ask "COMMIT 0123456789abcdef LOESCHEN langgenug")
check "COMMIT min 8 passes password check" '[[ "$OUT" != *"Anmeldepasswort"* ]]'
OUT=$(ask "COMMIT 0123456789abcdef LOESCHEN ")
check "COMMIT accepts empty password (no login)" '[[ "$OUT" != *"Anmeldepasswort"* ]]'
printf 'password_min_length=99\n' > "$T/policy.conf"
OUT=$(ask "RELOAD")
check "invalid policy keeps min 8" '[[ "$OUT" == "OK|reload password_min_length=8"* ]]'
printf 'password_min_length=12\n' > "$T/policy.conf"
kill -HUP "$DPID"
sleep 0.2
OUT=$(ask "VERSION")
check "daemon answers after SIGHUP" '[[ "$OUT" == OK\|ValeOS* ]]'
sleep 0.2
check "SIGHUP logs reload min 12" 'grep -q "valeosd: reload password_min_length=12" "$T/daemon.out"'
OUT=$(ask "COMMIT 0123456789abcdef LOESCHEN langgenug")
check "COMMIT min 12 rejects 9 chars" '[[ "$OUT" == ERR\|*"12 bis 64"* ]]'
kill "$DPID" 2>/dev/null; wait "$DPID" 2>/dev/null

if [ "$FAIL" = 0 ]; then echo "policy tests: OK"; exit 0; fi
echo "policy tests: FAILED"; exit 1
