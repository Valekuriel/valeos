#!/bin/sh
# Draft hook: start the live session music when the installer starts.
#
# The installer piece runs this as the live user, not as root, so the music
# lands in the live session's audio. Example wrapper:
#
#   sudo -u valeos XDG_RUNTIME_DIR=/run/user/1000 \
#       systemctl --user start valeos-live-music.service
#
# The installer window opens straight away; the music plays behind it.
set -eu

if [ "$(id -u)" -eq 0 ]; then
	echo "20-start-music: run as the live user, not as root" >&2
	exit 1
fi

systemctl --user start valeos-live-music.service
