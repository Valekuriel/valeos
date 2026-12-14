#!/bin/sh
# Live session only: put the "Install ValeOS" launcher on the desktop and
# mark it trusted, so one click starts the installer.
#
# Runs once per user, from valeos-first-login.service.
set -eu

# The installed system must not get this.
if ! grep -q 'boot=live' /proc/cmdline 2> /dev/null; then
	exit 0
fi

STAMP="${XDG_STATE_HOME:-$HOME/.local/state}/valeos/first-login.done"
[ -e "$STAMP" ] && exit 0

LAUNCHER_SOURCE="/usr/share/valeos/desktop/Install ValeOS.desktop"
[ -f "$LAUNCHER_SOURCE" ] || exit 0

DESKTOP_DIR="$(xdg-user-dir DESKTOP 2> /dev/null || echo "$HOME/Desktop")"
mkdir -p "$DESKTOP_DIR"
install -m 0755 "$LAUNCHER_SOURCE" "$DESKTOP_DIR/Install ValeOS.desktop"

# GNOME asks before it runs an untrusted launcher. Mark this one trusted.
gio set "$DESKTOP_DIR/Install ValeOS.desktop" metadata::trusted true 2> /dev/null || true

mkdir -p "$(dirname "$STAMP")"
: > "$STAMP"
