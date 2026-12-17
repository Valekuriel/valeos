#!/bin/bash
# Checks for the first-start browser dialog: program, launcher, user service,
# skel symlink, saved-choice stamp and the browser catalog entries.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, sq_exists, sq_cat and
# sq_executable, and the variables SQ, LISTING and TMP_DIR.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${LISTING:-}" ]; then
	fail "cannot check the browser setup: the root file system was not extracted"
	return 0
fi

	for path in \
		usr/lib/valeos/valeos-browser-setup.py \
		usr/lib/valeos/browser-setup.sh \
		usr/lib/systemd/user/valeos-browser-setup.service; do
		if sq_exists "$path"; then
			pass "/$path exists"
		else
			fail "/$path is missing"
		fi
	done

	if sq_exists usr/lib/valeos/browser-setup.sh; then
		if sq_executable usr/lib/valeos/browser-setup.sh; then
			pass "/usr/lib/valeos/browser-setup.sh is executable"
		else
			fail "/usr/lib/valeos/browser-setup.sh is not executable"
		fi
		sq_cat usr/lib/valeos/browser-setup.sh > "${TMP_DIR}/browser-setup.sh" || true
		if sh -n "${TMP_DIR}/browser-setup.sh" 2> /dev/null; then
			pass "the browser setup launcher is valid shell"
		else
			fail "the browser setup launcher has a syntax error"
		fi
		if grep -q 'browser-setup.conf' "${TMP_DIR}/browser-setup.sh"; then
			pass "the browser setup checks the saved choice"
		else
			fail "the browser setup does not check the saved choice: it asks again"
		fi
	fi

	if sq_exists usr/lib/valeos/valeos-browser-setup.py; then
		if sq_executable usr/lib/valeos/valeos-browser-setup.py; then
			pass "/usr/lib/valeos/valeos-browser-setup.py is executable"
		else
			fail "/usr/lib/valeos/valeos-browser-setup.py is not executable"
		fi
		sq_cat usr/lib/valeos/valeos-browser-setup.py > "${TMP_DIR}/valeos-browser-setup.py" || true
		if python3 -c 'import ast, sys; ast.parse(open(sys.argv[1], encoding="utf-8").read())' \
			"${TMP_DIR}/valeos-browser-setup.py" 2> /dev/null; then
			pass "the browser setup program is valid Python"
		else
			fail "the browser setup program has a Python syntax error"
		fi
		if grep -q 'fullscreen' "${TMP_DIR}/valeos-browser-setup.py" &&
			grep -q 'set_default_browser' "${TMP_DIR}/valeos-browser-setup.py" &&
			grep -q 'install_command' "${TMP_DIR}/valeos-browser-setup.py"; then
			pass "the browser setup is full screen, installs the choice and sets it as default"
		else
			fail "the browser setup is not wired to a full-screen install and default-browser step"
		fi
		if grep -q 'explain_install_failure' "${TMP_DIR}/valeos-browser-setup.py"; then
			pass "the browser setup shows a helpful hint when an install fails"
		else
			fail "the browser setup has no helpful install failure hint"
		fi
	fi

	if sq_exists usr/lib/systemd/user/valeos-browser-setup.service; then
		sq_cat usr/lib/systemd/user/valeos-browser-setup.service > "${TMP_DIR}/browser-setup.service" || true
		if grep -qx 'ExecStart=/usr/lib/valeos/browser-setup.sh' "${TMP_DIR}/browser-setup.service"; then
			pass "the browser setup service runs the launcher"
		else
			fail "the browser setup service does not run /usr/lib/valeos/browser-setup.sh"
		fi
	fi

	if unsquashfs -ll "${SQ}" \
		etc/skel/.config/systemd/user/graphical-session.target.wants/valeos-browser-setup.service \
		> "${TMP_DIR}/browser-skel-link.txt" 2>/dev/null &&
		grep -q 'valeos-browser-setup.service' "${TMP_DIR}/browser-skel-link.txt"; then
		pass "new users get the browser setup service at first login"
	else
		fail "the skel symlink for valeos-browser-setup.service is missing: users are never asked"
	fi

	if unsquashfs -ll "${SQ}" usr/bin/valeos-browser-setup \
		> "${TMP_DIR}/browser-setup-link.txt" 2>/dev/null &&
		grep -q 'browser-setup.sh' "${TMP_DIR}/browser-setup-link.txt"; then
		pass "/usr/bin/valeos-browser-setup points at the browser setup launcher"
	else
		fail "/usr/bin/valeos-browser-setup is missing or does not point at the launcher"
	fi

	if sq_exists usr/share/applications/valeos-browser-setup.desktop; then
		sq_cat usr/share/applications/valeos-browser-setup.desktop > "${TMP_DIR}/browser-setup.desktop" || true
		if grep -qiE '^(Hidden|NoDisplay)=true' "${TMP_DIR}/browser-setup.desktop"; then
			fail "valeos-browser-setup.desktop is hidden: the app grid has no Choose Browser launcher"
		elif grep -qxF 'Exec=/usr/bin/valeos-browser-setup --force' "${TMP_DIR}/browser-setup.desktop" &&
			grep -qxF 'TryExec=/usr/bin/valeos-browser-setup' "${TMP_DIR}/browser-setup.desktop"; then
			pass "the Choose Browser launcher in the app grid reopens the browser dialog"
		else
			fail "valeos-browser-setup.desktop does not run /usr/bin/valeos-browser-setup --force"
		fi
	else
		fail "usr/share/applications/valeos-browser-setup.desktop is missing: no Choose Browser launcher"
	fi

	if sq_exists usr/lib/valeos/post-install.sh; then
		if sq_cat usr/lib/valeos/post-install.sh |
			grep -v '^[[:space:]]*#' |
			grep -qE '(^|;[[:space:]]*)rm([[:space:]]+-[a-zA-Z]+)*[[:space:]].*valeos-browser-setup\.service'; then
			fail "post-install removes the browser setup service from the installed system"
		else
			pass "the installed system keeps the browser setup service"
		fi
	fi

	if sq_exists usr/share/valeos/store/catalog.json &&
		sq_exists usr/lib/valeos/valeos_store_lib.py; then
		sq_cat usr/share/valeos/store/catalog.json > "${TMP_DIR}/browser-catalog.json" || true
		sq_cat usr/lib/valeos/valeos_store_lib.py > "${TMP_DIR}/valeos_store_lib.py" || true
		if PYTHONPATH="${TMP_DIR}" python3 - "${TMP_DIR}/browser-catalog.json" <<'PY'
import sys
import valeos_store_lib as lib

catalog = lib.load_catalog(sys.argv[1])
choices = lib.browser_choices(catalog)
names = {app["name"].lower() for app in choices}
for wanted in ("brave", "google chrome", "zen browser", "helium"):
    if wanted not in names:
        raise SystemExit(f"browser {wanted} is not offered")
if len(choices) < 5:
    raise SystemExit("fewer than five browsers are offered")
for app in choices:
    if not app.get("desktop"):
        raise SystemExit(f"browser {app['id']} has no desktop id for the default")
print(f"{len(choices)} browsers")
PY
		then
			pass "the browser dialog offers Brave, Chrome, Zen, Helium and more"
		else
			fail "the browser choices in the catalog are incomplete"
		fi
	else
		fail "the browser catalog or library is missing: cannot check the browser choices"
	fi
