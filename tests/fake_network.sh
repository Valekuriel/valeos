#!/bin/bash
# Fake network helper for the host mouse harness (tests/test_mouse_host.sh).
# Keeps all state under VALEOS_FAKE_NET_DIR (default /tmp/pf/net) and never
# touches real hardware, wpa_supplicant or DHCP.
set -u
D="${VALEOS_FAKE_NET_DIR:-/tmp/pf/net}"
mkdir -p "$D"
# Optional delay so the harness can see a running background job.
[ -n "${VALEOS_FAKE_NET_DELAY:-}" ] && sleep "$VALEOS_FAKE_NET_DELAY"
NO_WIFI=0
[ -e "$D/no_wifi" ] && NO_WIFI=1
ENABLED=1
[ -r "$D/wifi_enabled" ] && ENABLED=$(cat "$D/wifi_enabled")
CONNECTED=""
[ -r "$D/connected" ] && CONNECTED=$(cat "$D/connected" | head -n 1)
SAVED="$D/saved"
touch "$SAVED"

err() { printf 'ERR\t%s\t%s\n' "$1" "$2"; exit 1; }
is_saved() { grep -Fxq "$1" "$SAVED" 2>/dev/null; }

print_status() {
    local sig=-1 conn=0 ssid=""
    if [ "$NO_WIFI" = "0" ] && [ "$ENABLED" = "1" ] && [ -n "$CONNECTED" ]; then
        conn=1
        ssid="$CONNECTED"
        sig=$([ "$ssid" = "Heimnetz" ] && echo 78 || echo 55)
    fi
    printf 'wifi_present=%s\n' "$([ "$NO_WIFI" = "0" ] && echo 1 || echo 0)"
    printf 'wifi_enabled=%s\n' "$ENABLED"
    printf 'wifi_iface=%s\n' "$([ "$NO_WIFI" = "0" ] && echo wlan0 || echo '')"
    printf 'wifi_connected=%s\n' "$conn"
    printf 'wifi_ssid=%s\n' "$ssid"
    printf 'wifi_signal=%s\n' "$sig"
    printf 'lan_iface=eth0\nlan_up=1\nlan_ip=10.0.2.15\nlan_method=dhcp\n'
}

case "${1:-}" in
    status)
        print_status
        ;;
    scan)
        print_status
        while IFS= read -r s; do
            [ -n "$s" ] && printf 'SAVED\t%s\n' "$s"
        done < "$SAVED"
        if [ "$NO_WIFI" = "1" ]; then
            printf 'ERR\tno_wifi\tKein WLAN-Modul gefunden.\n'
            exit 0
        fi
        if [ "$ENABLED" != "1" ]; then
            printf 'ERR\twifi_off\tWLAN ist ausgeschaltet.\n'
            exit 0
        fi
        if [ "$CONNECTED" = "Heimnetz" ]; then hc=1; else hc=0; fi
        if [ "$CONNECTED" = "Buro" ]; then bc=1; else bc=0; fi
        if is_saved "Heimnetz"; then hs=1; else hs=0; fi
        if is_saved "Buro"; then bs=1; else bs=0; fi
        printf 'NET\tHeimnetz\t78\t1\t%s\t%s\n' "$hs" "$hc"
        printf 'NET\tBuro\t64\t1\t%s\t%s\n' "$bs" "$bc"
        printf 'NET\tGast\t42\t0\t0\t0\n'
        ;;
    connect)
        ssid="${2:-}"
        IFS= read -r pass || true
        pass=${pass%$'\r'}
        [ -n "$ssid" ] || err bad_ssid "SSID fehlt."
        [ "$NO_WIFI" = "0" ] || err no_wifi "Kein WLAN-Modul gefunden."
        [ "$ENABLED" = "1" ] || err wifi_off "WLAN ist ausgeschaltet."
        if [ -n "$pass" ] && { [ "${#pass}" -lt 8 ] || [ "${#pass}" -gt 63 ]; }; then
            err bad_password "Passwort: 8 bis 63 Zeichen."
        fi
        if [ "$ssid" = "Heimnetz" ]; then
            [ "$pass" = "geheim123" ] || err auth_failed "Anmeldung fehlgeschlagen."
        fi
        if ! is_saved "$ssid"; then printf '%s\n' "$ssid" >> "$SAVED"; fi
        printf '%s\n' "$ssid" > "$D/connected"
        CONNECTED="$ssid"
        printf 'OK\tconnect\n'
        print_status
        ;;
    forget)
        ssid="${2:-}"
        [ -n "$ssid" ] || err bad_ssid "SSID fehlt."
        if [ -f "$SAVED" ]; then
            grep -Fxv "$ssid" "$SAVED" > "$SAVED.tmp" 2>/dev/null || true
            mv -f "$SAVED.tmp" "$SAVED"
        fi
        if [ "$CONNECTED" = "$ssid" ]; then rm -f "$D/connected"; fi
        printf 'OK\tforget\n'
        ;;
    wifi)
        want="${2:-}"
        [ "$NO_WIFI" = "0" ] || err no_wifi "Kein WLAN-Modul gefunden."
        if [ "$want" = "on" ]; then
            printf '1\n' > "$D/wifi_enabled"
            printf 'OK\twifi_on\n'
        elif [ "$want" = "off" ]; then
            printf '0\n' > "$D/wifi_enabled"
            rm -f "$D/connected"
            printf 'OK\twifi_off\n'
        else
            err bad_ssid "Unbekannter Schalter."
        fi
        ;;
    *)
        err bad_ssid "Unbekannter Befehl."
        ;;
esac
