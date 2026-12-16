#!/bin/sh
# Set an animated wallpaper with Hanabi, for the current user, right away.
#
#   valeos-set-wallpaper /path/to/video.mp4
#   valeos-set-wallpaper /usr/share/backgrounds/valeos/animated/valeos-sample.webm
#
# Hanabi watches its "video-path" setting, so the video starts without a
# logout. When the video has a poster image next to it (a ValeOS animated
# wallpaper has one), the GNOME background and lock screen use that poster,
# so Settings shows the animated choice and the screen is never black.
# Accepted: MP4, WebM, MKV, MOV, AVI, GIF.
set -eu

# The schema id of the Hanabi extension. Its dconf path is
# /io/github/jeffshee/hanabi-extension/, which is the group in
# /etc/dconf/db/local.d/00-valeos.
SCHEMA="io.github.jeffshee.hanabi-extension"
KEY="video-path"
EXTENSION="hanabi-extension@jeffshee.github.io"

if [ "$#" -ne 1 ]; then
	echo "usage: valeos-set-wallpaper /path/to/video" >&2
	exit 2
fi

if ! command -v gsettings > /dev/null 2>&1; then
	echo "valeos-set-wallpaper: gsettings is not available" >&2
	exit 1
fi

if ! gsettings get "$SCHEMA" "$KEY" > /dev/null 2>&1; then
	echo "valeos-set-wallpaper: the Hanabi extension is not installed" >&2
	exit 1
fi

file="$(readlink -f "$1")"
if [ ! -f "$file" ]; then
	echo "valeos-set-wallpaper: no such file: $1" >&2
	exit 1
fi

case "${file##*.}" in
	mp4|MP4|webm|WEBM|mkv|MKV|mov|MOV|avi|AVI|gif|GIF) ;;
	*)
		echo "valeos-set-wallpaper: $1 is not a video (use MP4 or WebM)" >&2
		exit 1
		;;
esac

gsettings set "$SCHEMA" "$KEY" "$file"
gsettings set "$SCHEMA" mute true 2> /dev/null || true

if [ "$(gsettings get "$SCHEMA" "$KEY" | tr -d "'")" != "$file" ]; then
	echo "valeos-set-wallpaper: the setting did not change" >&2
	exit 1
fi

# Use the poster of a ValeOS animated wallpaper for the GNOME background too.
poster="${file%.*}.poster.png"
if [ -f "$poster" ]; then
	poster_uri="file://$poster"
	gsettings set org.gnome.desktop.background picture-uri "$poster_uri" 2> /dev/null || true
	gsettings set org.gnome.desktop.background picture-uri-dark "$poster_uri" 2> /dev/null || true
	gsettings set org.gnome.desktop.screensaver picture-uri "$poster_uri" 2> /dev/null || true
fi

# Start Hanabi now, also when a still image had turned it off before.
if command -v gnome-extensions > /dev/null 2>&1; then
	gnome-extensions enable "$EXTENSION" > /dev/null 2>&1 || true
fi

echo "Wallpaper set to $file"
echo "The Hanabi extension applies it now. No logout is needed."
