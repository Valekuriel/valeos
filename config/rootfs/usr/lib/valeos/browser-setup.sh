#!/bin/sh
# Launcher for the first-start browser dialog.
#
# Runs once per user from valeos-browser-setup.service. A saved choice is
# kept in ~/.config/valeos/browser-setup.conf and the dialog is not shown
# again for this user.
#
# Manual start, for tests or to change the default browser:
#   valeos-browser-setup --force
set -u

FORCE=0
for arg in "$@"; do
	case "$arg" in
		--force) FORCE=1 ;;
	esac
done
[ "${VALEOS_BROWSER_SETUP_FORCE:-0}" = "1" ] && FORCE=1

CONFIG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/valeos"
STAMP="$CONFIG_DIR/browser-setup.conf"
if [ "$FORCE" -ne 1 ] && [ -f "$STAMP" ]; then
	exit 0
fi

if [ -f /usr/lib/valeos/valeos-browser-setup.py ] &&
	command -v python3 > /dev/null 2>&1; then
	if [ "$FORCE" -eq 1 ]; then
		exec python3 /usr/lib/valeos/valeos-browser-setup.py --force
	fi
	exec python3 /usr/lib/valeos/valeos-browser-setup.py
fi
exit 0
