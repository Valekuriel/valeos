#!/bin/sh
# ValeOS background helper.
#
# GNOME Settings sets org.gnome.desktop.background picture-uri to the image the
# user picked. ValeOS wallpapers live in /usr/share/backgrounds/valeos and are
# listed in /usr/share/gnome-background-properties/valeos-wallpapers.xml.
#
# Animated wallpapers are listed by a poster image named <video>.poster.png.
# When picture-uri points at such a poster, this script starts Hanabi with the
# matching video. When the user picks a still image, it turns Hanabi off so the
# image is really visible. That is the piece that makes changing the wallpaper
# in GNOME Settings reliable.
#
# Modes:
#   --once    apply the current setting once (login, autostart helper)
#   --watch   apply once, then follow picture-uri changes for the whole session
set -u

BG_DIR=/usr/share/backgrounds/valeos
ANIM_DIR="$BG_DIR/animated"
DEFAULT_POSTER="$ANIM_DIR/valeos-sample.poster.png"
SCHEMA=io.github.jeffshee.hanabi-extension
EXTENSION=hanabi-extension@jeffshee.github.io

log() {
	logger -t valeos-wallpaper -- "$*" 2> /dev/null ||
		printf 'valeos-wallpaper: %s\n' "$*" >&2
}

read_uri() {
	if ! command -v gsettings > /dev/null 2>&1; then
		printf '\n'
		return 0
	fi
	gsettings get org.gnome.desktop.background picture-uri 2> /dev/null |
		tr -d "'"
}

set_uri() {
	gsettings set org.gnome.desktop.background picture-uri "$1" 2> /dev/null || true
	gsettings set org.gnome.desktop.background picture-uri-dark "$1" 2> /dev/null || true
	gsettings set org.gnome.desktop.screensaver picture-uri "$1" 2> /dev/null || true
}

poster_to_video() {
	uri="$1"
	case "$uri" in
		"file://$ANIM_DIR/"*.poster.png) ;;
		*) return 1 ;;
	esac
	poster="${uri#file://}"
	base="${poster%.poster.png}"
	for ext in webm mp4 mkv mov avi WEBM MP4 MKV MOV AVI; do
		if [ -f "$base.$ext" ]; then
			printf '%s\n' "$base.$ext"
			return 0
		fi
	done
	return 1
}

video_plays() {
	[ -f "$1" ] || return 1
	if command -v gst-discoverer-1.0 > /dev/null 2>&1; then
		timeout 30 gst-discoverer-1.0 "$1" > /dev/null 2>&1
	elif command -v gst-play-1.0 > /dev/null 2>&1; then
		timeout 45 gst-play-1.0 --no-interactive --quiet \
			--audiosink=fakesink --videosink=fakesink "$1" > /dev/null 2>&1
	else
		return 1
	fi
}

hanabi_off() {
	if command -v gnome-extensions > /dev/null 2>&1; then
		gnome-extensions disable "$EXTENSION" > /dev/null 2>&1 || true
	fi
}

hanabi_on() {
	video="$1"
	if ! video_plays "$video"; then
		hanabi_off
		log "off: $video does not play, the still poster or background stays"
		return 1
	fi
	if ! command -v gsettings > /dev/null 2>&1 ||
		! gsettings get "$SCHEMA" video-path > /dev/null 2>&1; then
		hanabi_off
		log "off: the Hanabi extension is not installed"
		return 1
	fi
	if ! gsettings set "$SCHEMA" video-path "$video" 2> /dev/null; then
		hanabi_off
		log "off: cannot write the Hanabi video path"
		return 1
	fi
	gsettings set "$SCHEMA" mute true 2> /dev/null || true
	if ! command -v gnome-extensions > /dev/null 2>&1; then
		log "off: gnome-extensions is not available"
		return 1
	fi
	tries=0
	while [ "$tries" -lt 30 ]; do
		if gnome-extensions enable "$EXTENSION" > /dev/null 2>&1; then
			log "on: animated wallpaper playing $video"
			return 0
		fi
		tries=$((tries + 1))
		sleep 1
	done
	log "off: the Hanabi extension did not start"
	return 1
}

apply_current() {
	uri="$(read_uri)"
	if [ -z "$uri" ] || [ ! -f "${uri#file://}" ]; then
		if [ -f "$DEFAULT_POSTER" ]; then
			set_uri "file://$DEFAULT_POSTER"
			uri="file://$DEFAULT_POSTER"
		else
			hanabi_off
			log "off: no ValeOS default wallpaper at $DEFAULT_POSTER"
			return 0
		fi
	fi

	if video="$(poster_to_video "$uri")"; then
		hanabi_on "$video" || true
	else
		hanabi_off
		log "off: still background $uri"
	fi
}

case "${1:---once}" in
	--once)
		apply_current
		;;
	--watch)
		apply_current
		if ! command -v gsettings > /dev/null 2>&1; then
			log "off: gsettings is not available"
			exit 0
		fi
		while true; do
			if command -v stdbuf > /dev/null 2>&1; then
				stdbuf -oL gsettings monitor org.gnome.desktop.background picture-uri 2> /dev/null |
					while IFS= read -r _line; do
						apply_current
					done
			else
				gsettings monitor org.gnome.desktop.background picture-uri 2> /dev/null |
					while IFS= read -r _line; do
						apply_current
					done
			fi
			sleep 2
		done
		;;
	*)
		echo "usage: wallpaper-watch.sh --once|--watch" >&2
		exit 2
		;;
esac
