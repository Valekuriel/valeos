#!/bin/sh
# ValeOS background at login.
#
# The real work is in wallpaper-watch.sh: it keeps the GNOME background
# setting and the Hanabi animated wallpaper in sync, and turns Hanabi off
# when a still image is chosen in Settings. This autostart entry runs it once
# at login; the user service valeos-wallpaper-watch.service keeps watching
# picture-uri changes for the rest of the session.
#
# It opens no window and logs one line to the journal.
set -u

exec /bin/sh /usr/lib/valeos/wallpaper-watch.sh --once
