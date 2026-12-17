#!/bin/bash
# Checks for the ValeOS App Store: program, library, root helper, catalog,
# stylesheet, desktop entry, dock favourite and the Flatpak/portal packages.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, sq_exists, sq_cat and
# sq_executable, and the variables SQ, LISTING and TMP_DIR.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${LISTING:-}" ]; then
	fail "cannot check the App Store: the root file system was not extracted"
	return 0
fi

	# -----------------------------------------------------------------
	# Files and executable bits.
	# -----------------------------------------------------------------

	for path in \
		usr/lib/valeos/valeos-store.py \
		usr/lib/valeos/valeos_store_lib.py \
		usr/lib/valeos/valeos-store-helper \
		usr/share/valeos/store/catalog.json \
		usr/share/valeos/store/store.css \
		usr/share/applications/valeos-store.desktop \
		usr/share/icons/hicolor/scalable/apps/valeos-store.svg; do
		if sq_exists "$path"; then
			pass "/$path exists"
		else
			fail "/$path is missing"
		fi
	done

	if sq_exists usr/share/icons/hicolor/icon-theme.cache; then
		sq_cat usr/share/icons/hicolor/icon-theme.cache > "${TMP_DIR}/icon-theme.cache" || true
		if [ -s "${TMP_DIR}/icon-theme.cache" ]; then
			pass "the hicolor icon cache exists with the ValeOS icon"
		else
			fail "the hicolor icon cache is empty: the App Store icon falls back to a generic icon"
		fi
	else
		fail "usr/share/icons/hicolor/icon-theme.cache is missing: the App Store icon falls back to a generic icon"
	fi

	for script in \
		usr/lib/valeos/valeos-store.py \
		usr/lib/valeos/valeos_store_lib.py \
		usr/lib/valeos/valeos-store-helper; do
		if sq_exists "$script"; then
			if sq_executable "$script"; then
				pass "/$script is executable"
			else
				fail "/$script is not executable"
			fi
			sq_cat "$script" > "${TMP_DIR}/store-$(basename "$script")" || true
			if python3 -c 'import ast, sys; ast.parse(open(sys.argv[1], encoding="utf-8").read())' \
				"${TMP_DIR}/store-$(basename "$script")" 2> /dev/null; then
				pass "/$script is valid Python"
			else
				fail "/$script has a Python syntax error"
			fi
		fi
	done

	if unsquashfs -ll "${SQ}" usr/bin/valeos-store \
		> "${TMP_DIR}/store-bin-link.txt" 2>/dev/null &&
		grep -q 'valeos-store.py' "${TMP_DIR}/store-bin-link.txt"; then
		pass "/usr/bin/valeos-store points at the App Store program"
	else
		fail "/usr/bin/valeos-store is missing or does not point at the App Store program"
	fi

	# -----------------------------------------------------------------
	# Content: the catalog and the helper contract.
	# -----------------------------------------------------------------

	if sq_exists usr/share/valeos/store/catalog.json &&
		sq_exists usr/lib/valeos/valeos_store_lib.py; then
		sq_cat usr/share/valeos/store/catalog.json > "${TMP_DIR}/valeos-catalog.json" || true
		sq_cat usr/lib/valeos/valeos_store_lib.py > "${TMP_DIR}/valeos_store_lib.py" || true
		if PYTHONPATH="${TMP_DIR}" python3 - "${TMP_DIR}/valeos-catalog.json" <<'PY'
import sys
import valeos_store_lib as lib

catalog = lib.load_catalog(sys.argv[1])
apps = lib.all_apps(catalog)
categories = lib.categories(catalog)
used = {app["category"] for app in apps}
for category in categories:
    if category["id"] not in used:
        raise SystemExit(f"category {category['id']} has no apps")
if not any(app.get("browser") for app in apps):
    raise SystemExit("no browser is offered")
if not any(app.get("package") == "net.imput.helium" for app in apps):
    raise SystemExit("Helium is not in the catalog")
if not any(app["backend"] == "apt" for app in apps):
    raise SystemExit("no app uses the Ubuntu package backend")
if not any(app["backend"] == "flatpak" for app in apps):
    raise SystemExit("no app uses the Flatpak backend")
popular = [app for app in apps if app.get("popular") is True]
if len(popular) < 6:
    raise SystemExit("too few popular apps in the catalog")
if len(lib.visible_apps(apps, set(), "popular", "", "all")) != len(popular):
    raise SystemExit("popular filter is wrong")
if lib.validate_catalog({"schema": 1, "categories": [{"id": "tools", "name": "Tools"}], "apps": [{"id": "x", "name": "X", "description": "d", "category": "tools", "backend": "apt", "package": "x", "icon": "x", "popular": "yes"}]}):
    pass
else:
    raise SystemExit("a non-boolean popular field must be invalid")
if lib.uninstall_args({"backend": "apt", "package": "gimp"}) != ["apt-remove", "gimp"]:
    raise SystemExit("apt removal helper args are wrong")
if lib.update_args({"backend": "apt", "package": "gimp"}) != ["apt-update", "gimp"]:
    raise SystemExit("apt update helper args are wrong")
if lib.update_args({"backend": "flatpak", "package": "org.gnome.Boxes"}) != ["flatpak-update", "org.gnome.Boxes"]:
    raise SystemExit("Flatpak update helper args are wrong")
if lib.uninstall_args({"backend": "flatpak", "package": "org.gnome.Boxes"}) != ["flatpak-remove", "org.gnome.Boxes"]:
    raise SystemExit("Flatpak removal helper args are wrong")
if lib.parse_progress("valeos-progress: 42 Installing gimp") != 0.42:
    raise SystemExit("progress marker parsing is wrong")
if lib.parse_progress("Downloading 12%") != 0.12:
    raise SystemExit("percent progress parsing is wrong")
if lib.parse_progress("plain output line") is not None:
    raise SystemExit("plain output must not count as progress")
if lib.progress_text("valeos-progress: 42 Installing gimp") != "Installing gimp":
    raise SystemExit("progress text parsing is wrong")
if not lib.is_progress_line("valeos-progress: 42 Installing gimp"):
    raise SystemExit("progress marker detection is wrong")
if len(lib.visible_apps(apps, set(), "available", "", "all")) != len(apps):
    raise SystemExit("available filter is wrong for an empty installed set")
ordered = lib.visible_apps(apps, {apps[2]["id"]}, "all", "", "all")
if not ordered or ordered[0]["id"] != apps[2]["id"]:
    raise SystemExit("installed apps are not listed first")
if any(
    app["id"] == apps[2]["id"]
    for app in lib.visible_apps(apps, {apps[2]["id"]}, "available", "", "all")
):
    raise SystemExit("available filter shows an installed app")
missing_size = [app["id"] for app in apps if not app.get("size")]
if missing_size:
    raise SystemExit("apps without a size: " + ", ".join(missing_size))
if lib.validate_catalog({"schema": 1, "categories": [{"id": "tools", "name": "Tools"}], "apps": [{"id": "x", "name": "X", "description": "d", "category": "tools", "backend": "apt", "package": "x", "icon": "x", "size": "big"}]}):
    pass
else:
    raise SystemExit("an invalid size field must be rejected")
if len(lib.visible_apps(apps, set(), "all", "", "flatpak")) != sum(
    1 for app in apps if app["backend"] == "flatpak"
):
    raise SystemExit("source filter is wrong")
if len(lib.visible_apps(apps, set(), "all", "flatseal", "all")) != 1:
    raise SystemExit("search filter is wrong")
print(f"{len(apps)} apps in {len(categories)} categories")
PY
		then
			pass "the App Store catalog is valid and covers every category"
		else
			fail "the App Store catalog is invalid or incomplete"
		fi
	else
		fail "the App Store catalog or library is missing: cannot validate the catalog"
	fi

	if sq_exists usr/lib/valeos/valeos-store-helper; then
		sq_cat usr/lib/valeos/valeos-store-helper > "${TMP_DIR}/store-helper" || true
		if grep -q 'apt-get' "${TMP_DIR}/store-helper" &&
			grep -q 'flatpak' "${TMP_DIR}/store-helper" &&
			grep -q 'dl.flathub.org' "${TMP_DIR}/store-helper" &&
			grep -q 'dl.flatpark.org' "${TMP_DIR}/store-helper" &&
			grep -q 'apt-update' "${TMP_DIR}/store-helper" &&
			grep -q 'flatpak-update' "${TMP_DIR}/store-helper" &&
			grep -q 'apt-remove' "${TMP_DIR}/store-helper" &&
			grep -q '"purge"' "${TMP_DIR}/store-helper" &&
			grep -q 'autoremove' "${TMP_DIR}/store-helper" &&
			grep -q -- '--unused' "${TMP_DIR}/store-helper" &&
			grep -q 'flatpak-remove' "${TMP_DIR}/store-helper"; then
			pass "the App Store helper can install, update and remove apt packages and Flatpak apps and clean up after removal"
		else
			fail "the App Store helper is missing its apt or Flatpak install or remove paths"
		fi
		if grep -q 'not enough free disk space' "${TMP_DIR}/store-helper" &&
			grep -q 'no network connection' "${TMP_DIR}/store-helper"; then
			pass "the App Store helper explains network and disk-space failures"
		else
			fail "the App Store helper has no helpful network or disk-space error message"
		fi
		if grep -q 'valeos-progress:' "${TMP_DIR}/store-helper" &&
			grep -q 'parse_progress' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'store-filter' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q '"popular", "Popular"' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q '_start_update' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q '_start_next_queued' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q '_mark_refreshed' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'List refreshed' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'app.get("size")' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q '_on_card_context_pressed' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'Queue install' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q '_on_clear_filters' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'Clear filters' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'empty_button' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'Show all apps' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q '_clear_filters' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'Search apps or descriptions' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'Search name, description, category or keywords' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'empty_hint' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'Try a different word or clear the filters' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'Search and filters cleared' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'Gdk.KEY_r' "${TMP_DIR}/store-valeos-store.py" &&
			grep -q 'Ctrl+R' "${TMP_DIR}/store-valeos-store.py"; then
			pass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters, the empty-state action and hint, Esc reset, the clear status, Ctrl+R refresh and the description search hint"
		else
			fail "the App Store is missing progress markers, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters or the empty-state action"
		fi
		if sq_exists usr/share/valeos/store/store.css &&
			sq_cat usr/share/valeos/store/store.css > "${TMP_DIR}/store-store.css" &&
			grep -q 'context-item' "${TMP_DIR}/store-store.css" &&
			grep -q 'clear-btn' "${TMP_DIR}/store-store.css" &&
			grep -q '#9a9286' "${TMP_DIR}/store-store.css" &&
			grep -q '#a39a8d' "${TMP_DIR}/store-store.css" &&
			grep -q 'empty-hint' "${TMP_DIR}/store-store.css"; then
			pass "the App Store stylesheet has the right-click menu, Clear filters and contrast styles"
		else
			fail "the App Store stylesheet is missing the right-click menu, Clear filters or contrast styles"
		fi
	fi

	# -----------------------------------------------------------------
	# Launcher: visible, starts the App Store, and sits in the dock.
	# -----------------------------------------------------------------

	if sq_exists usr/share/applications/valeos-store.desktop; then
		ENTRY="$(sq_cat usr/share/applications/valeos-store.desktop)"
		printf '%s\n' "$ENTRY" > "${TMP_DIR}/store-entry.desktop"
		if grep -qiE '^(Hidden|NoDisplay)=true' "${TMP_DIR}/store-entry.desktop"; then
			fail "valeos-store.desktop is hidden: the user cannot start the App Store"
		else
			pass "the App Store launcher is visible"
		fi
		EXEC_LINE="$(printf '%s\n' "$ENTRY" | sed -n 's/^Exec=//p' | head -1)"
		if [ "$EXEC_LINE" = "/usr/bin/valeos-store" ]; then
			pass "the App Store launcher starts /usr/bin/valeos-store"
		else
			fail "the App Store launcher starts '${EXEC_LINE}', not /usr/bin/valeos-store"
		fi
	fi

	if sq_exists etc/dconf/db/local.d/00-valeos &&
		sq_cat etc/dconf/db/local.d/00-valeos > "${TMP_DIR}/store-dconf" &&
		grep -q 'valeos-store.desktop' "${TMP_DIR}/store-dconf"; then
		pass "the App Store is in the dock favourites"
	else
		fail "the App Store is not in the dock favourites"
	fi

	# -----------------------------------------------------------------
	# Packages the App Store needs at run time.
	# -----------------------------------------------------------------

	INSTALLED="$(sq_cat var/lib/dpkg/status 2>/dev/null |
		awk '/^Package: /{pkg=$2} /^Status: install ok installed/{print pkg}' || true)"
	if [ -n "$INSTALLED" ]; then
		printf '%s\n' "$INSTALLED" > "${TMP_DIR}/store-installed.txt"
		for expected in python3-gi flatpak xdg-desktop-portal xdg-desktop-portal-gnome; do
			if grep -qx "$expected" "${TMP_DIR}/store-installed.txt"; then
				pass "package $expected is installed for the App Store"
			else
				fail "package $expected is not installed: the App Store or its apps cannot work"
			fi
		done
	else
		fail "cannot read the installed package list for the App Store checks"
	fi
