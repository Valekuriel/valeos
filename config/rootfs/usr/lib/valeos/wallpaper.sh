#!/bin/sh
# ValeOS background at login.
#
# The animated wallpaper is the Hanabi extension. It starts the video in a
# program of its own that draws a window, and the shell has to hide that
# window. That only works while the video really plays. So this script decides
# once per login:
#
#   1. it sets the static wallpaper, so the desktop is never empty,
#   2. it tests the video without opening anything,
#   3. it enables Hanabi only when the video plays, and leaves it off
#      otherwise.
#
# It logs one line to the journal and never opens a window.
set -u

VIDEO=/usr/share/backgrounds/valeos/animated/valeos-sample.webm
STATIC=/usr/share/backgrounds/valeos/valeos-default.png
SCHEMA=io.github.jeffshee.hanabi-extension
EXTENSION=hanabi-extension@jeffshee.github.io

log() {
	logger -t valeos-wallpaper -- "$*" 2> /dev/null ||
		printf 'valeos-wallpaper: %s\n' "$*" >&2
}

if ! command -v gsettings > /dev/null 2>&1; then
	log "off: gsettings is not available, static background stays"
	exit 0
fi

# 1. The static wallpaper. It is the background for this session, and it is
#    what remains visible when the video cannot play.
if [ -f "$STATIC" ]; then
	gsettings set org.gnome.desktop.background picture-uri "file://$STATIC" 2> /dev/null || true
	gsettings set org.gnome.desktop.background picture-uri-dark "file://$STATIC" 2> /dev/null || true
fi

hanabi_off() {
	if command -v gnome-extensions > /dev/null 2>&1; then
		gnome-extensions disable "$EXTENSION" > /dev/null 2>&1 || true
	fi
}

# 2. No video, or no Hanabi: the static wallpaper is the whole answer.
if [ ! -f "$VIDEO" ]; then
	hanabi_off
	log "off: no video at $VIDEO, static background in use"
	exit 0
fi

if ! gsettings get "$SCHEMA" video-path > /dev/null 2>&1; then
	hanabi_off
	log "off: the Hanabi extension is not installed, static background in use"
	exit 0
fi

# 3. Test the video headless. Both probes decode the file and write no window.
video_ok=0
if command -v gst-discoverer-1.0 > /dev/null 2>&1; then
	timeout 30 gst-discoverer-1.0 "$VIDEO" > /dev/null 2>&1 && video_ok=1
elif command -v gst-play-1.0 > /dev/null 2>&1; then
	timeout 45 gst-play-1.0 --no-interactive --quiet \
		--audiosink=fakesink --videosink=fakesink "$VIDEO" > /dev/null 2>&1 &&
		video_ok=1
fi

if [ "$video_ok" -ne 1 ]; then
	hanabi_off
	log "off: $VIDEO does not play, static background in use"
	exit 0
fi

# 4. The video plays: set it, then enable Hanabi. The path is set before the
#    extension starts, so it never opens its preference window.
if ! gsettings set "$SCHEMA" video-path "$VIDEO" 2> /dev/null; then
	hanabi_off
	log "off: cannot write the Hanabi settings, static background in use"
	exit 0
fi
gsettings set "$SCHEMA" mute true 2> /dev/null || true

# The shell answers on the extensions interface a moment after login.
tries=0
while [ "$tries" -lt 30 ]; do
	if gnome-extensions enable "$EXTENSION" > /dev/null 2>&1; then
		log "on: animated wallpaper playing $VIDEO"
		exit 0
	fi
	tries=$((tries + 1))
	sleep 1
done

log "off: the Hanabi extension did not start, static background in use"
exit 0
