#!/bin/sh
# Launcher for the first-start welcome window.
#
# Runs once per user on an installed system from valeos-welcome.service. The
# live session skips it: the live desktop has the browser dialog and the
# installer launcher instead. When the window closes, it writes
# ~/.config/valeos/welcome.conf so it is not shown again for this user.
#
# Manual start, for tests or to reopen the window:
#   valeos-welcome --force
set -u

FORCE=0
for arg in "$@"; do
	case "$arg" in
		--force) FORCE=1 ;;
	esac
done
[ "${VALEOS_WELCOME_FORCE:-0}" = "1" ] && FORCE=1

if [ "$FORCE" -ne 1 ]; then
	if grep -q 'boot=live' /proc/cmdline 2> /dev/null; then
		exit 0
	fi
	STAMP="${XDG_CONFIG_HOME:-$HOME/.config}/valeos/welcome.conf"
	if [ -f "$STAMP" ]; then
		exit 0
	fi
fi

if [ -f /usr/lib/valeos/valeos-welcome.py ] &&
	command -v python3 > /dev/null 2>&1; then
	if [ "$FORCE" -eq 1 ]; then
		exec python3 /usr/lib/valeos/valeos-welcome.py --force
	fi
	exec python3 /usr/lib/valeos/valeos-welcome.py
fi
exit 0
