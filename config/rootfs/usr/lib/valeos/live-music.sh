#!/bin/sh
# Play every audio file in the ValeOS music directory, in file name order.
#
# This is the live session music. The installer starts it later with:
#   systemctl --user start valeos-live-music.service
#
# The directory can be changed with the first argument.
set -eu

MUSIC_DIR="${1:-/usr/share/valeos/music}"

if [ ! -d "$MUSIC_DIR" ]; then
	echo "live-music: no such directory: $MUSIC_DIR" >&2
	exit 1
fi

if command -v gst-play-1.0 > /dev/null 2>&1; then
	PLAY() { gst-play-1.0 --no-interactive --quiet "$1" > /dev/null 2>&1 || true; }
elif command -v pw-play > /dev/null 2>&1; then
	PLAY() { pw-play "$1" > /dev/null 2>&1 || true; }
else
	echo "live-music: no audio player found (install gstreamer1.0-tools)" >&2
	exit 1
fi

found=0
for file in "$MUSIC_DIR"/*; do
	[ -f "$file" ] || continue
	case "${file##*.}" in
		wav|WAV|ogg|OGG|oga|flac|FLAC|mp3|MP3|m4a|M4A)
			found=1
			PLAY "$file"
			;;
	esac
done

[ "$found" -eq 1 ] || echo "live-music: no music files in $MUSIC_DIR" >&2
