#!/bin/sh
# Live session only: put the "Install ValeOS" and "ValeOS App Store" launchers
# on the desktop and mark them trusted, so one click starts them.
#
# Runs once per user, from valeos-first-login.service.
set -eu

# The installed system must not get this.
if ! grep -q 'boot=live' /proc/cmdline 2> /dev/null; then
	exit 0
fi

STAMP="${XDG_STATE_HOME:-$HOME/.local/state}/valeos/first-login.done"
[ -e "$STAMP" ] && exit 0

LAUNCHER_DIR="/usr/share/valeos/desktop"

DESKTOP_DIR="$(xdg-user-dir DESKTOP 2> /dev/null || echo "$HOME/Desktop")"
mkdir -p "$DESKTOP_DIR"
for NAME in "Install ValeOS.desktop" "ValeOS App Store.desktop"; do
	[ -f "$LAUNCHER_DIR/$NAME" ] || continue
	install -m 0755 "$LAUNCHER_DIR/$NAME" "$DESKTOP_DIR/$NAME"
	# GNOME asks before it runs an untrusted launcher. Mark these trusted.
	gio set "$DESKTOP_DIR/$NAME" metadata::trusted true 2> /dev/null || true
done

mkdir -p "$(dirname "$STAMP")"
: > "$STAMP"
