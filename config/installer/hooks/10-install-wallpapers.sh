#!/bin/sh
# Copy the whole ValeOS wallpaper set into the new user's home.
#
# Runs after the install, from /usr/lib/valeos/post-install.sh, inside the
# target system as root. It also works by hand as a normal user in a live
# session: then it uses $HOME.
set -eu

SOURCE="${VALEOS_WALLPAPER_DIR:-/usr/share/backgrounds/valeos}"

if [ ! -d "$SOURCE" ]; then
	echo "copy-wallpapers: no wallpapers at $SOURCE" >&2
	exit 1
fi

if [ "$(id -u)" -eq 0 ]; then
	USER_NAME="$(awk -F: '$3 >= 1000 && $3 < 60000 && $7 !~ /(nologin|false)$/ { print $1; exit }' /etc/passwd)"
	if [ -z "$USER_NAME" ]; then
		echo "copy-wallpapers: no normal user in /etc/passwd" >&2
		exit 1
	fi
	HOME_DIR="$(getent passwd "$USER_NAME" | cut -d: -f6)"
else
	USER_NAME="$(id -un)"
	HOME_DIR="$HOME"
fi

[ -d "$HOME_DIR" ] || exit 1

TARGET="$HOME_DIR/Pictures/ValeOS"
mkdir -p "$TARGET/animated"

cp -a "$SOURCE"/*.png "$TARGET/" 2> /dev/null || true
cp -a "$SOURCE"/*.jpg "$TARGET/" 2> /dev/null || true
cp -a "$SOURCE"/animated/. "$TARGET/animated/" 2> /dev/null || true

if [ "$(id -u)" -eq 0 ]; then
	chown -R "$USER_NAME" "$HOME_DIR/Pictures"
fi

echo "Wallpapers copied to $TARGET"
