#!/bin/bash
# Plan environment writer (0.1.0-beta.14). valeos-plan.sh writes the plan for
# valeos-install.sh, which reads it with `source`. Every value is quoted with
# printf %q, so spaces (disk model "QEMU HARDDISK"), umlauts, quotes or shell
# syntax in a filesystem label stay data and are never executed as root.
# Usage: write_plan_env <file> KEY=value [KEY=value ...]
# Keys are upper-case letters, digits and underscore. The file is written via
# a temp file and renamed, so a plan is never half written. Returns 0 on
# success, 1 for a bad key or a write error.

write_plan_env() {
    local file="${1:-}"
    [ -n "$file" ] || return 1
    shift
    local tmp="$file.tmp"
    : > "$tmp" || return 1
    local kv key val
    for kv in "$@"; do
        key="${kv%%=*}"
        val="${kv#*=}"
        case "$key" in
            ''|*[!A-Z0-9_]*) rm -f "$tmp"; return 1 ;;
        esac
        printf '%s=%q\n' "$key" "$val" >> "$tmp" || { rm -f "$tmp"; return 1; }
    done
    mv "$tmp" "$file" || { rm -f "$tmp"; return 1; }
    return 0
}
