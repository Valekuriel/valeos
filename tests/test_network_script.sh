#!/bin/bash
# Tests scripts/valeos-network.sh with fake iw/ip/wpa_supplicant/udhcpc and a
# temporary sysfs tree. No real network hardware or root changes are touched.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
S="$ROOT/scripts/valeos-network.sh"
D=/tmp/pf/netscript
rm -rf "$D"
mkdir -p "$D/bin" "$D/net/wlan0/wireless" "$D/net/eth0/device" "$D/etc" "$D/run"
printf 'up\n' > "$D/net/eth0/operstate"
mkdir -p "$D/netnowifi/eth0/device"
printf 'up\n' > "$D/netnowifi/eth0/operstate"

cat > "$D/bin/iw" <<'EOF'
#!/bin/bash
# iw dev <iface> scan | link; state under $FAKE_NET
if [ "${1:-}" = "dev" ] && [ "${3:-}" = "scan" ]; then
    cat <<'OUT'
BSS 00:11:22:33:44:55(on wlan0)
	freq: 2437
	signal: -45.00 dBm
	SSID: Heimnetz
	RSN:	 * Version: 1
BSS 00:11:22:33:44:66(on wlan0)
	freq: 2412
	signal: -70.00 dBm
	SSID: Gast
BSS 00:11:22:33:44:77(on wlan0)
	signal: -55.00 dBm
	SSID: 
OUT
    exit 0
fi
if [ "${1:-}" = "dev" ] && [ "${3:-}" = "link" ]; then
    if [ -r "$FAKE_NET/connected" ]; then
        s=$(cat "$FAKE_NET/connected")
        printf 'Connected to 00:11:22:33:44:55 (on wlan0)\n\tSSID: %s\n\tsignal: -45 dBm\n' "$s"
    else
        printf 'Not connected.\n'
    fi
    exit 0
fi
exit 0
EOF
cat > "$D/bin/ip" <<'EOF'
#!/bin/bash
if [ "${1:-}" = "link" ] && [ "${2:-}" = "set" ]; then
    printf '%s %s\n' "$3" "$4" >> "$FAKE_NET/ip.log"
    exit 0
fi
if [ "${1:-}" = "-4" ] && [ "${2:-}" = "-o" ] && [ "${3:-}" = "addr" ]; then
    if [ -r "$FAKE_NET/lan_up" ]; then
        printf '2: eth0    inet 10.0.2.15/24 brd 10.0.2.255 scope global eth0\n'
    fi
    exit 0
fi
exit 0
EOF
cat > "$D/bin/wpa_supplicant" <<'EOF'
#!/bin/bash
# -B -i iface -c conf -P pid
conf=""
while [ $# -gt 0 ]; do
    case "$1" in
        -c) conf="${2:-}"; shift 2 ;;
        -P) pidf="${2:-}"; shift 2 ;;
        *) shift ;;
    esac
done
[ -n "$conf" ] && [ -r "$conf" ] || exit 1
[ -n "${pidf:-}" ] && printf '%s\n' "$$" > "$pidf"
if grep -q 'psk="geheim123"' "$conf"; then
    sed -n 's/^[[:space:]]*ssid="\(.*\)"$/\1/p' "$conf" | tail -n 1 > "$FAKE_NET/connected"
else
    rm -f "$FAKE_NET/connected"
fi
exit 0
EOF
cat > "$D/bin/udhcpc" <<'EOF'
#!/bin/bash
touch "$FAKE_NET/ip_up"
exit 0
EOF
cat > "$D/bin/wpa_cli" <<'EOF'
#!/bin/bash
exit 0
EOF
chmod +x "$D/bin"/*

export FAKE_NET="$D/run"
: > "$D/run/lan_up"
export VALEOS_NET_DIR="$D/net"
export VALEOS_WPA_CONF="$D/etc/wpa_supplicant.conf"
export VALEOS_NET_STATE="$D/etc/network.conf"
export VALEOS_NET_PID_PREFIX="$D/run/wpa"
export PATH="$D/bin:$PATH"
fail=0
has() { if ! grep -Fq "$2" "$1"; then echo "FAIL: missing '$2' in $1"; fail=1; fi; }
not_has() { if grep -Fq "$2" "$1"; then echo "FAIL: unexpected '$2' in $1"; fail=1; fi; }

# Status: LAN cable with an IP (static, no udhcpc pid in the test environment).
"$S" status > "$D/status.out"
has "$D/status.out" "wifi_present=1"
has "$D/status.out" "lan_iface=eth0"
has "$D/status.out" "lan_up=1"
has "$D/status.out" "lan_ip=10.0.2.15"
has "$D/status.out" "lan_method=static"

# No Wi-Fi module: clear error, no crash, LAN still reported.
VALEOS_NET_DIR="$D/netnowifi" "$S" scan > "$D/nowifi.out"
has "$D/nowifi.out" "wifi_present=0"
has "$D/nowifi.out" "ERR	no_wifi"
if VALEOS_NET_DIR="$D/netnowifi" "$S" connect Heimnetz </dev/null > "$D/nowifi_conn.out"; then
    echo "FAIL: connect without Wi-Fi module must fail"; fail=1
fi
has "$D/nowifi_conn.out" "ERR	no_wifi"
if VALEOS_NET_DIR="$D/netnowifi" "$S" wifi on > "$D/nowifi_wifi.out"; then
    echo "FAIL: wifi on without Wi-Fi module must fail"; fail=1
fi
has "$D/nowifi_wifi.out" "ERR	no_wifi"

# Empty scan and saved list before any connection.
"$S" scan > "$D/scan0.out"
has "$D/scan0.out" "NET	Heimnetz	90	1	0	0"
has "$D/scan0.out" "NET	Gast	40	0	0	0"
if grep -q "NET	" "$D/scan0.out" && grep -q "NET		" "$D/scan0.out"; then
    echo "FAIL: empty SSID was listed"; fail=1
fi

# Invalid password is rejected before touching wpa_supplicant.
if printf 'kurz\n' | "$S" connect Heimnetz > "$D/badpw.out"; then
    echo "FAIL: short password must fail"; fail=1
fi
has "$D/badpw.out" "ERR	bad_password"
[ ! -e "$VALEOS_WPA_CONF" ] || { echo "FAIL: config written for bad password"; fail=1; }

# Connect with a good password: config is written, DHCP runs, scan marks saved/connected.
printf 'geheim123\n' | "$S" connect Heimnetz > "$D/connect.out"
has "$D/connect.out" "OK	connect"
has "$D/connect.out" "wifi_connected=1"
has "$D/connect.out" "wifi_ssid=Heimnetz"
has "$VALEOS_WPA_CONF" 'ssid="Heimnetz"'
has "$VALEOS_WPA_CONF" 'psk="geheim123"'
[ -f "$D/run/ip_up" ] || { echo "FAIL: udhcpc did not run"; fail=1; }
"$S" scan > "$D/scan1.out"
has "$D/scan1.out" "SAVED	Heimnetz"
has "$D/scan1.out" "NET	Heimnetz	90	1	1	1"
has "$D/scan1.out" "NET	Gast	40	0	0	0"
[ "$(cat "$D/run/connected")" = "Heimnetz" ] || { echo "FAIL: connected marker"; fail=1; }

# A second network is appended; forgetting the first leaves the second in place.
printf 'geheim123\n' | "$S" connect Gast > "$D/connect2.out"
has "$VALEOS_WPA_CONF" 'ssid="Gast"'
"$S" forget Heimnetz > "$D/forget.out"
has "$D/forget.out" "OK	forget"
not_has "$VALEOS_WPA_CONF" 'ssid="Heimnetz"'
has "$VALEOS_WPA_CONF" 'ssid="Gast"'
"$S" scan > "$D/scan2.out"
has "$D/scan2.out" "SAVED	Gast"
not_has "$D/scan2.out" "SAVED	Heimnetz"

# Wi-Fi off/on persists state and scans stop while off.
"$S" wifi off > "$D/off.out"
has "$D/off.out" "OK	wifi_off"
"$S" scan > "$D/scanoff.out"
has "$D/scanoff.out" "wifi_enabled=0"
has "$D/scanoff.out" "ERR	wifi_off"
"$S" wifi on > "$D/on.out"
has "$D/on.out" "OK	wifi_on"
"$S" scan > "$D/scanon.out"
has "$D/scanon.out" "wifi_enabled=1"
grep -Eq $'NET\tGast\t40\t0\t1\t[01]' "$D/scanon.out" || { echo "FAIL: scan after wifi on"; fail=1; }
not_has "$D/scanon.out" "ERR"

if [ "$fail" != "0" ]; then
    echo "network script tests: FAILED"
    exit 1
fi
rm -rf "$D"
echo "network script tests: OK"
