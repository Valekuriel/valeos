#!/bin/bash
# Checks for the wallpaper picker and the animated wallpaper watcher:
# the GNOME background-properties XML, every listed file and poster, the
# animated watcher and its user service.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, sq_exists, sq_cat and
# sq_executable, and the variables SQ, LISTING and TMP_DIR.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${LISTING:-}" ]; then
	fail "cannot check the wallpaper picker: the root file system was not extracted"
	return 0
fi

	# -----------------------------------------------------------------
	# GNOME Settings reads /usr/share/gnome-background-properties/*.xml.
	# -----------------------------------------------------------------

	XML=usr/share/gnome-background-properties/valeos-wallpapers.xml
	if sq_exists "$XML"; then
		pass "/$XML exists for the GNOME Settings Background panel"
		sq_cat "$XML" > "${TMP_DIR}/valeos-wallpapers.xml" || true
		if python3 - "${TMP_DIR}/valeos-wallpapers.xml" <<'PY'
import sys
import xml.etree.ElementTree as ET

root = ET.parse(sys.argv[1]).getroot()
if root.tag != "wallpapers":
    raise SystemExit("root element is not wallpapers")
items = root.findall("wallpaper")
if not items:
    raise SystemExit("the XML lists no wallpapers")
for item in items:
    name = item.findtext("name") or ""
    filename = (item.findtext("filename") or "").strip()
    dark = (item.findtext("filename-dark") or "").strip()
    if not name.strip():
        raise SystemExit("a wallpaper has no name")
    if not filename.startswith("/usr/share/backgrounds/valeos/"):
        raise SystemExit(f"wallpaper {name} has an unexpected filename: {filename}")
    if not dark:
        raise SystemExit(f"wallpaper {name} has no filename-dark")
    if (item.findtext("options") or "").strip() != "zoom":
        raise SystemExit(f"wallpaper {name} does not use zoom")
print(f"{len(items)} wallpapers")
PY
		then
			pass "the wallpaper XML is valid and lists zoomed ValeOS wallpapers"
		else
			fail "the wallpaper XML is invalid"
		fi

		# Every path named in the XML must exist inside the image.
		missing=""
		for path in $(grep -oE '/usr/share/backgrounds/valeos/[^<"]+' "${TMP_DIR}/valeos-wallpapers.xml" | sort -u); do
			rel="${path#/}"
			if ! sq_exists "$rel"; then
				missing="${missing} ${path}"
			fi
		done
		if [ -z "$missing" ]; then
			pass "every wallpaper named in the XML is in the image"
		else
			fail "wallpaper XML names missing files:${missing}"
		fi
	else
		fail "/$XML is missing: GNOME Settings shows no ValeOS wallpapers"
	fi

	if sq_exists usr/share/backgrounds/valeos/valeos-default.png; then
		if grep -q '/usr/share/backgrounds/valeos/valeos-default.png' "${TMP_DIR}/valeos-wallpapers.xml" 2> /dev/null; then
			pass "the static default wallpaper is selectable in Settings"
		else
			fail "the static default wallpaper is not listed in the wallpaper XML"
		fi
	fi

	# Every animated wallpaper needs a poster (listed in the XML) and a video.
	ANIMATED_VIDEOS="$(grep -oE 'squashfs-root/usr/share/backgrounds/valeos/animated/[^ ]*\.(webm|mp4|mkv|mov|avi)' "${LISTING}" |
		sed 's|^squashfs-root||' || true)"
	if [ -n "$ANIMATED_VIDEOS" ]; then
		for video in $ANIMATED_VIDEOS; do
			poster="${video%.*}.poster.png"
			if sq_exists "${poster#/}"; then
				pass "animated wallpaper ${video##*/} has its poster"
			else
				fail "animated wallpaper ${video##*/} has no poster at ${poster}"
			fi
			if grep -qF "$poster" "${TMP_DIR}/valeos-wallpapers.xml" 2> /dev/null; then
				pass "animated wallpaper ${video##*/} is selectable in Settings"
			else
				fail "animated wallpaper ${video##*/} is not listed in the wallpaper XML"
			fi
		done
	else
		fail "no animated wallpaper is in the image"
	fi

	# -----------------------------------------------------------------
	# The default picture and Hanabi video path use the animated poster.
	# -----------------------------------------------------------------

	if sq_exists etc/dconf/db/local.d/00-valeos; then
		DCONF_TEXT="$(sq_cat etc/dconf/db/local.d/00-valeos)"
		if printf '%s\n' "$DCONF_TEXT" |
			grep -q "picture-uri='file:///usr/share/backgrounds/valeos/animated/valeos-sample.poster.png'"; then
			pass "the default desktop background is the animated sample poster"
		else
			fail "the default desktop background does not point at the animated sample poster"
		fi
		if printf '%s\n' "$DCONF_TEXT" |
			grep -q "picture-uri-dark='file:///usr/share/backgrounds/valeos/animated/valeos-sample.poster.png'"; then
			pass "the default dark background is the animated sample poster"
		else
			fail "the default dark background does not point at the animated sample poster"
		fi
		if printf '%s\n' "$DCONF_TEXT" |
			grep -q "video-path='/usr/share/backgrounds/valeos/animated/valeos-sample.webm'"; then
			pass "the default Hanabi video path is the shipped sample"
		else
			fail "the default Hanabi video path is not the shipped sample"
		fi
	fi

	# -----------------------------------------------------------------
	# Watcher scripts and the user service.
	# -----------------------------------------------------------------

	for path in \
		usr/lib/valeos/wallpaper-watch.sh \
		usr/lib/valeos/wallpaper.sh \
		usr/lib/valeos/set-wallpaper.sh \
		usr/lib/systemd/user/valeos-wallpaper-watch.service; do
		if sq_exists "$path"; then
			pass "/$path exists"
		else
			fail "/$path is missing"
		fi
	done

	if sq_exists usr/lib/valeos/wallpaper-watch.sh; then
		if sq_executable usr/lib/valeos/wallpaper-watch.sh; then
			pass "/usr/lib/valeos/wallpaper-watch.sh is executable"
		else
			fail "/usr/lib/valeos/wallpaper-watch.sh is not executable"
		fi
		sq_cat usr/lib/valeos/wallpaper-watch.sh > "${TMP_DIR}/wallpaper-watch.sh" || true
		if sh -n "${TMP_DIR}/wallpaper-watch.sh" 2> /dev/null; then
			pass "the wallpaper watcher is valid shell"
		else
			fail "the wallpaper watcher has a syntax error"
		fi
		if grep -q 'poster.png' "${TMP_DIR}/wallpaper-watch.sh" &&
			grep -q 'picture-uri' "${TMP_DIR}/wallpaper-watch.sh"; then
			pass "the watcher maps Settings picture-uri to the matching video or still image"
		else
			fail "the watcher does not translate picture-uri choices"
		fi
		if grep -qE 'gst-discoverer-1\.0|gst-play-1\.0' "${TMP_DIR}/wallpaper-watch.sh" &&
			grep -q 'gnome-extensions disable' "${TMP_DIR}/wallpaper-watch.sh"; then
			pass "the watcher tests videos and turns Hanabi off for still images"
		else
			fail "the watcher neither tests videos nor turns Hanabi off"
		fi
		if grep -q 'gsettings monitor' "${TMP_DIR}/wallpaper-watch.sh"; then
			pass "the watcher follows picture-uri changes without a logout"
		else
			fail "the watcher does not follow picture-uri changes"
		fi
	fi

	if sq_exists usr/lib/valeos/wallpaper.sh; then
		sq_cat usr/lib/valeos/wallpaper.sh > "${TMP_DIR}/wallpaper-login.sh" || true
		if sh -n "${TMP_DIR}/wallpaper-login.sh" 2> /dev/null; then
			pass "the login wallpaper helper is valid shell"
		else
			fail "the login wallpaper helper has a syntax error"
		fi
		if grep -q 'wallpaper-watch.sh' "${TMP_DIR}/wallpaper-login.sh"; then
			pass "the login wallpaper helper uses the shared watcher"
		else
			fail "the login wallpaper helper does not use the shared watcher"
		fi
	fi

	if sq_exists usr/lib/systemd/user/valeos-wallpaper-watch.service; then
		SERVICE_TEXT="$(sq_cat usr/lib/systemd/user/valeos-wallpaper-watch.service)"
		printf '%s\n' "$SERVICE_TEXT" > "${TMP_DIR}/wallpaper-watch.service"
		if grep -qx 'ExecStart=/bin/sh /usr/lib/valeos/wallpaper-watch.sh --watch' "${TMP_DIR}/wallpaper-watch.service"; then
			pass "the wallpaper watcher service runs in watch mode"
		else
			fail "the wallpaper watcher service does not run wallpaper-watch.sh --watch"
		fi
	fi

	if unsquashfs -ll "${SQ}" \
		etc/skel/.config/systemd/user/graphical-session.target.wants/valeos-wallpaper-watch.service \
		> "${TMP_DIR}/wallpaper-skel-link.txt" 2>/dev/null &&
		grep -q 'valeos-wallpaper-watch.service' "${TMP_DIR}/wallpaper-skel-link.txt"; then
		pass "new users get the wallpaper watcher service"
	else
		fail "the skel symlink for valeos-wallpaper-watch.service is missing"
	fi

	if sq_exists usr/lib/valeos/set-wallpaper.sh; then
		sq_cat usr/lib/valeos/set-wallpaper.sh > "${TMP_DIR}/set-wallpaper.sh" || true
		if sh -n "${TMP_DIR}/set-wallpaper.sh" 2> /dev/null &&
			grep -q 'poster.png' "${TMP_DIR}/set-wallpaper.sh" &&
			grep -q 'picture-uri' "${TMP_DIR}/set-wallpaper.sh"; then
			pass "valeos-set-wallpaper updates the GNOME background poster as well"
		else
			fail "valeos-set-wallpaper does not update the GNOME background poster"
		fi
	fi
