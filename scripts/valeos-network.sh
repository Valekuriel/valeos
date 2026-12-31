#!/bin/bash
# valeos-network.sh - network helper for the ValeOS settings area.
# Runs only from the shell in a background child process; never prints secrets.
# Usage: valeos-network.sh status|scan|connect SSID|forget SSID|wifi on|off
# connect reads the WLAN password from stdin (one line, may be empty for open).
# Output: key=value lines, SAVED<TAB>ssid, NET<TAB>ssid<TAB>signal<TAB>secure<...>
# on success OK, on failure ERR<TAB>code<TAB>detail and exit code 1.
set -u

WPA_CONF="${VALEOS_WPA_CONF:-/etc/valeos/wpa_supplicant.conf}"
NET_STATE="${VALEOS_NET_STATE:-/etc/valeos/network.conf}"
PID_PREFIX="${VALEOS_NET_PID_PREFIX:-/run/valeos-wpa}"
NET_DIR="${VALEOS_NET_DIR:-/sys/class/net}"

err() {
    printf 'ERR\t%s\t%s\n' "$1" "$2"
    exit 1
}

wifi_iface() {
    local d n
    for d in "$NET_DIR"/*; do
        [ -d "$d/wireless" ] || continue
        n="${d##*/}"
        [ "$n" = "lo" ] && continue
        printf '%s\n' "$n"
        return 0
    done
    return 1
}

lan_iface() {
    local d n
    for d in "$NET_DIR"/*; do
        [ -d "$d" ] || continue
        n="${d##*/}"
        [ "$n" = "lo" ] && continue
        [ -d "$d/wireless" ] && continue
        [ -e "$d/device" ] || continue
        printf '%s\n' "$n"
        return 0
    done
    return 1
}

read_state() {
    local key="$1" def="$2" v=""
    if [ -r "$NET_STATE" ]; then
        v=$(sed -n "s/^${key}=//p" "$NET_STATE" | head -n 1)
    fi
    if [ -z "$v" ]; then printf '%s\n' "$def"; else printf '%s\n' "$v"; fi
}

write_state() {
    local val="$1" tmp
    mkdir -p "$(dirname "$NET_STATE")" 2>/dev/null || true
    tmp=$(mktemp "${NET_STATE}.XXXXXX" 2>/dev/null) || return 1
    printf 'wifi_enabled=%s\n' "$val" > "$tmp" || { rm -f "$tmp"; return 1; }
    chmod 600 "$tmp" 2>/dev/null || true
    mv -f "$tmp" "$NET_STATE" || { rm -f "$tmp"; return 1; }
}

clean_field() {
    printf '%s' "$1" | tr -d '\r\n\t' | tr -d '\000'
}

wpa_escape() {
    printf '%s' "$1" | sed 's/\\/\\\\/g; s/"/\\"/g'
}

saved_ssids() {
    [ -r "$WPA_CONF" ] || return 0
    sed -n 's/^[[:space:]]*ssid="\(.*\)"[[:space:]]*$/\1/p' "$WPA_CONF"
}

signal_percent() {
    local dbm="$1" pct
    dbm=${dbm%%.*}
    [ -z "$dbm" ] && { printf '0\n'; return; }
    pct=$(( (dbm + 90) * 2 ))
    [ "$pct" -lt 0 ] && pct=0
    [ "$pct" -gt 100 ] && pct=100
    printf '%s\n' "$pct"
}

current_ssid() {
    local iface="$1"
    command -v iw >/dev/null 2>&1 || return 0
    iw dev "$iface" link 2>/dev/null | sed -n 's/^[[:space:]]*SSID: //p' | head -n 1
}

current_signal() {
    local iface="$1" dbm
    command -v iw >/dev/null 2>&1 || { printf '0\n'; return; }
    dbm=$(iw dev "$iface" link 2>/dev/null | sed -n 's/^[[:space:]]*signal: *\(-\{0,1\}[0-9.]*\).*/\1/p' | head -n 1)
    if [ -z "$dbm" ]; then printf '0\n'; else signal_percent "$dbm"; fi
}

print_status() {
    local wiface="" liface="" present=0 enabled=1 connected=0 ssid="" sig=-1
    local lanup=0 lanip="" lanmethod="none" oper
    wiface=$(wifi_iface 2>/dev/null || true)
    [ -n "$wiface" ] && present=1
    enabled=$(read_state wifi_enabled 1)
    [ "$enabled" = "0" ] || enabled=1
    if [ "$present" = "1" ] && [ "$enabled" = "1" ]; then
        ssid=$(current_ssid "$wiface")
        ssid=$(clean_field "$ssid")
        if [ -n "$ssid" ]; then
            connected=1
            sig=$(current_signal "$wiface")
        fi
    fi
    liface=$(lan_iface 2>/dev/null || true)
    if [ -n "$liface" ]; then
        oper=$(cat "$NET_DIR/$liface/operstate" 2>/dev/null || echo down)
        if [ "$oper" = "up" ] || [ "$oper" = "unknown" ]; then lanup=1; fi
        lanip=$(ip -4 -o addr show dev "$liface" 2>/dev/null | awk '{print $4}' | cut -d/ -f1 | head -n 1)
        [ -z "$lanip" ] && lanup=0
        if [ "$lanup" = "1" ]; then
            if [ -e "/run/udhcpc.$liface.pid" ] || [ -e "/var/run/udhcpc.$liface.pid" ] || \
               [ -e "/run/udhcpc.$liface.leases" ]; then
                lanmethod="dhcp"
            else
                lanmethod="static"
            fi
        fi
    fi
    printf 'wifi_present=%s\n' "$present"
    printf 'wifi_enabled=%s\n' "$enabled"
    printf 'wifi_iface=%s\n' "$wiface"
    printf 'wifi_connected=%s\n' "$connected"
    printf 'wifi_ssid=%s\n' "$ssid"
    printf 'wifi_signal=%s\n' "$sig"
    printf 'lan_iface=%s\n' "$liface"
    printf 'lan_up=%s\n' "$lanup"
    printf 'lan_ip=%s\n' "$lanip"
    printf 'lan_method=%s\n' "$lanmethod"
}

cmd_status() {
    print_status
}

cmd_scan() {
    local wiface enabled present=0 ssid connected
    wiface=$(wifi_iface 2>/dev/null || true)
    [ -n "$wiface" ] && present=1
    enabled=$(read_state wifi_enabled 1)
    [ "$enabled" = "0" ] || enabled=1
    print_status
    saved_ssids | while IFS= read -r s; do
        s=$(clean_field "$s")
        [ -n "$s" ] && printf 'SAVED\t%s\n' "$s"
    done
    if [ "$present" != "1" ]; then
        printf 'ERR\tno_wifi\tKein WLAN-Modul gefunden.\n'
        return 0
    fi
    if [ "$enabled" != "1" ]; then
        printf 'ERR\twifi_off\tWLAN ist ausgeschaltet.\n'
        return 0
    fi
    command -v iw >/dev/null 2>&1 || {
        printf 'ERR\tmissing_tools\tiw fehlt.\n'
        return 0
    }
    ssid=$(current_ssid "$wiface")
    ssid=$(clean_field "$ssid")
    [ -n "$ssid" ] && connected=1 || connected=0
    local raw
    raw=$(iw dev "$wiface" scan 2>/dev/null) || {
        printf 'ERR\tscan_failed\tWLAN-Suche fehlgeschlagen.\n'
        return 0
    }
    printf '%s\n' "$raw" | awk -v conf="$WPA_CONF" -v conn="$ssid" '
        BEGIN {
            n = 0
            if (conf != "") {
                while ((getline line < conf) > 0) {
                    if (line ~ /^[[:space:]]*ssid="/) {
                        sub(/^[[:space:]]*ssid="/, "", line)
                        sub(/"[[:space:]]*$/, "", line)
                        saved[line] = 1
                    }
                }
                close(conf)
            }
        }
        function flush() {
            if (cur_ssid != "") {
                if (!(cur_ssid in best) || cur_sig > best[cur_ssid]) {
                    best[cur_ssid] = cur_sig
                    sec[cur_ssid] = cur_sec
                } else if (cur_sec) {
                    sec[cur_ssid] = 1
                }
                if (!(cur_ssid in seen)) { seen[cur_ssid] = 1; order[++n] = cur_ssid }
            }
            cur_ssid = ""; cur_sig = 0; cur_sec = 0
        }
        /^BSS / { flush(); next }
        /^[[:space:]]*signal:/ {
            v = $2; sub(/\..*/, "", v)
            if (v == "") v = 0
            cur_sig = (v + 90) * 2
            if (cur_sig < 0) cur_sig = 0
            if (cur_sig > 100) cur_sig = 100
            next
        }
        /^[[:space:]]*SSID:/ {
            s = $0
            sub(/^[[:space:]]*SSID:[[:space:]]*/, "", s)
            gsub(/\t/, " ", s); gsub(/\r/, "", s)
            cur_ssid = s
            next
        }
        /^[[:space:]]*(RSN|WPA):/ { cur_sec = 1; next }
        END {
            flush()
            for (i = 1; i <= n; i++) {
                s = order[i]
                printf "NET\t%s\t%d\t%d\t%d\t%d\n", s, best[s], sec[s], (s in saved) ? 1 : 0, (s == conn) ? 1 : 0
            }
        }
    '
    return 0
}

wpa_stop() {
    local iface="$1" pidfile="$PID_PREFIX.$1.pid" pid
    if [ -r "$pidfile" ]; then
        pid=$(cat "$pidfile" 2>/dev/null || true)
        if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then
            kill "$pid" 2>/dev/null || true
            for _ in 1 2 3 4 5 6 7 8 9 10; do
                kill -0 "$pid" 2>/dev/null || break
                sleep 0.1
            done
        fi
        rm -f "$pidfile"
    fi
    if command -v wpa_cli >/dev/null 2>&1; then
        wpa_cli -i "$iface" terminate >/dev/null 2>&1 || true
    fi
}

wpa_rewrite() {
    # $1 = remove ssid (empty = none), $2 = new block (empty = none)
    local remove_ssid="$1" new_block="$2" tmp
    mkdir -p "$(dirname "$WPA_CONF")" 2>/dev/null || true
    if [ ! -e "$WPA_CONF" ]; then : > "$WPA_CONF" 2>/dev/null || return 1; fi
    tmp=$(mktemp "${WPA_CONF}.XXXXXX" 2>/dev/null) || return 1
    if [ -n "$remove_ssid" ]; then
        awk -v rm="$remove_ssid" '
            function out_block() { if (!skip && block != "") printf "%s", block; block=""; skip=0 }
            /^[[:space:]]*network[[:space:]]*=/ { inb=1; block=$0 "\n"; skip=0
                s=$0; if (match(s, /ssid="[^"]*"/)) { v=substr(s, RSTART+6, RLENGTH-7); if (v == rm) skip=1 }
                next }
            inb {
                if ($0 ~ /^[[:space:]]*}/) { block = block $0 "\n"; inb=0; out_block(); next }
                block = block $0 "\n"
                s=$0; if (match(s, /ssid="[^"]*"/)) { v=substr(s, RSTART+6, RLENGTH-7); if (v == rm) skip=1 }
                next
            }
            { out_block(); printf "%s\n", $0 }
            END { out_block() }
        ' "$WPA_CONF" > "$tmp" || { rm -f "$tmp"; return 1; }
    else
        cp "$WPA_CONF" "$tmp" || { rm -f "$tmp"; return 1; }
    fi
    if [ -n "$new_block" ]; then printf '%s\n' "$new_block" >> "$tmp" || { rm -f "$tmp"; return 1; }; fi
    chmod 600 "$tmp" 2>/dev/null || true
    mv -f "$tmp" "$WPA_CONF" || { rm -f "$tmp"; return 1; }
}

cmd_connect() {
    local ssid_raw="${1:-}" ssid iface enabled pass="" n
    ssid=$(clean_field "$ssid_raw")
    [ -n "$ssid" ] || err "bad_ssid" "SSID fehlt."
    [ "$ssid" = "$ssid_raw" ] || err "bad_ssid" "SSID enthaelt Steuerzeichen."
    IFS= read -r pass || true
    pass=${pass%$'\r'}
    iface=$(wifi_iface 2>/dev/null || true)
    [ -n "$iface" ] || err "no_wifi" "Kein WLAN-Modul gefunden."
    enabled=$(read_state wifi_enabled 1)
    [ "$enabled" = "1" ] || err "wifi_off" "WLAN ist ausgeschaltet."
    command -v wpa_supplicant >/dev/null 2>&1 && command -v iw >/dev/null 2>&1 || \
        err "missing_tools" "iw oder wpa_supplicant fehlt."
    if [ -n "$pass" ]; then
        n=${#pass}
        [ "$n" -ge 8 ] && [ "$n" -le 63 ] || err "bad_password" "Passwort: 8 bis 63 Zeichen."
        case "$pass" in *$'\n'*|*$'\t'*) err "bad_password" "Passwort enthaelt Steuerzeichen." ;; esac
    fi
    local block
    if [ -n "$pass" ]; then
        block="network={
	ssid=\"$(wpa_escape "$ssid")\"
	psk=\"$(wpa_escape "$pass")\"
}"
    else
        block="network={
	ssid=\"$(wpa_escape "$ssid")\"
	key_mgmt=NONE
}"
    fi
    wpa_rewrite "$ssid" "$block" || err "wpa_failed" "WLAN-Konfiguration nicht schreibbar."
    ip link set "$iface" up 2>/dev/null || err "wpa_failed" "Schnittstelle nicht aktivierbar."
    wpa_stop "$iface"
    mkdir -p /run/wpa_supplicant 2>/dev/null || true
    wpa_supplicant -B -i "$iface" -c "$WPA_CONF" -P "$PID_PREFIX.$iface.pid" >/dev/null 2>&1 || \
        err "wpa_failed" "wpa_supplicant startet nicht."
    local ok=0
    for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30; do
        if iw dev "$iface" link 2>/dev/null | grep -q "Connected to"; then ok=1; break; fi
        sleep 0.5
    done
    [ "$ok" = "1" ] || { wpa_stop "$iface"; err "auth_failed" "Keine Verbindung (Passwort oder Reichweite)."; }
    if command -v udhcpc >/dev/null 2>&1; then
        udhcpc -i "$iface" -q -n -t 8 -T 2 >/dev/null 2>&1 || err "dhcp_failed" "Keine IP-Adresse per DHCP."
    fi
    printf 'OK\tconnect\n'
    print_status
}

cmd_forget() {
    local ssid_raw="${1:-}" ssid iface
    ssid=$(clean_field "$ssid_raw")
    [ -n "$ssid" ] || err "bad_ssid" "SSID fehlt."
    wpa_rewrite "$ssid" "" || err "forget_failed" "Konfiguration nicht schreibbar."
    iface=$(wifi_iface 2>/dev/null || true)
    if [ -n "$iface" ]; then
        if [ "$(clean_field "$(current_ssid "$iface")")" = "$ssid" ]; then
            wpa_stop "$iface"
            ip link set "$iface" down 2>/dev/null || true
        fi
    fi
    printf 'OK\tforget\n'
}

cmd_wifi() {
    local want="${1:-}" iface
    iface=$(wifi_iface 2>/dev/null || true)
    [ -n "$iface" ] || err "no_wifi" "Kein WLAN-Modul gefunden."
    if [ "$want" = "on" ]; then
        write_state 1 || err "wpa_failed" "Zustand nicht schreibbar."
        ip link set "$iface" up 2>/dev/null || err "wpa_failed" "Schnittstelle nicht aktivierbar."
        if [ -s "$WPA_CONF" ] && command -v wpa_supplicant >/dev/null 2>&1; then
            mkdir -p /run/wpa_supplicant 2>/dev/null || true
            if ! ([ -r "$PID_PREFIX.$iface.pid" ] && kill -0 "$(cat "$PID_PREFIX.$iface.pid" 2>/dev/null)" 2>/dev/null); then
                wpa_supplicant -B -i "$iface" -c "$WPA_CONF" -P "$PID_PREFIX.$iface.pid" >/dev/null 2>&1 || true
            fi
            if command -v iw >/dev/null 2>&1; then
                for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do
                    iw dev "$iface" link 2>/dev/null | grep -q "Connected to" && break
                    sleep 0.5
                done
                if iw dev "$iface" link 2>/dev/null | grep -q "Connected to" && command -v udhcpc >/dev/null 2>&1; then
                    udhcpc -i "$iface" -q -n -t 4 -T 2 >/dev/null 2>&1 || true
                fi
            fi
        fi
        printf 'OK\twifi_on\n'
    elif [ "$want" = "off" ]; then
        write_state 0 || err "wpa_failed" "Zustand nicht schreibbar."
        wpa_stop "$iface"
        ip link set "$iface" down 2>/dev/null || true
        printf 'OK\twifi_off\n'
    else
        err "bad_ssid" "Unbekannter Schalter."
    fi
}

case "${1:-}" in
    status) cmd_status ;;
    scan) cmd_scan ;;
    connect) cmd_connect "${2:-}" ;;
    forget) cmd_forget "${2:-}" ;;
    wifi) cmd_wifi "${2:-}" ;;
    *) err "bad_ssid" "Unbekannter Befehl." ;;
esac
