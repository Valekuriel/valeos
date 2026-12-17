#!/bin/bash
# Checks for the ValeOS extras client: program, launcher symlink, bundled
# manifest, config and a smoke test of its command line.
#
# Sourced by build/check-iso.sh after it has extracted live/filesystem.squashfs.
# It uses the helpers of that script: pass, fail, sq_exists, sq_cat and
# sq_executable, and the variables SQ, LISTING and TMP_DIR.
#
# Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.

if [ -z "${SQ:-}" ] || [ ! -f "${SQ}" ] || [ -z "${LISTING:-}" ]; then
	fail "cannot check the extras client: the root file system was not extracted"
	return 0
fi

	for path in \
		usr/lib/valeos/valeos-extras \
		etc/valeos/extras.conf \
		usr/share/valeos/extras/valeos-extras.json \
		usr/share/valeos/extras/files/valeos-system-info; do
		if sq_exists "$path"; then
			pass "/$path exists"
		else
			fail "/$path is missing"
		fi
	done

	if sq_exists usr/lib/valeos/valeos-extras; then
		if sq_executable usr/lib/valeos/valeos-extras; then
			pass "/usr/lib/valeos/valeos-extras is executable"
		else
			fail "/usr/lib/valeos/valeos-extras is not executable"
		fi
		sq_cat usr/lib/valeos/valeos-extras > "${TMP_DIR}/valeos-extras" || true
		if python3 -c 'import ast, sys; ast.parse(open(sys.argv[1], encoding="utf-8").read())' \
			"${TMP_DIR}/valeos-extras" 2> /dev/null; then
			pass "the extras client is valid Python"
		else
			fail "the extras client has a Python syntax error"
		fi
		if grep -q 'sha256' "${TMP_DIR}/valeos-extras" &&
			grep -q 'urlopen' "${TMP_DIR}/valeos-extras" &&
			grep -q 'VALEOS_EXTRAS_MANIFEST' "${TMP_DIR}/valeos-extras"; then
			pass "the extras client checks sha256 and reads a configurable manifest"
		else
			fail "the extras client is missing its manifest or checksum path"
		fi
		if python3 "${TMP_DIR}/valeos-extras" --help > "${TMP_DIR}/extras-help.txt" 2>&1 &&
			grep -q 'install NAME' "${TMP_DIR}/extras-help.txt" &&
			grep -q 'remove NAME' "${TMP_DIR}/extras-help.txt"; then
			pass "the extras client shows its install and remove commands"
		else
			fail "the extras client does not start or has no usable help"
		fi
	fi

	if unsquashfs -ll "${SQ}" usr/bin/valeos-extras \
		> "${TMP_DIR}/extras-link.txt" 2>/dev/null &&
		grep -q 'valeos-extras' "${TMP_DIR}/extras-link.txt"; then
		pass "/usr/bin/valeos-extras points at the extras client"
	else
		fail "/usr/bin/valeos-extras is missing or does not point at the extras client"
	fi

	if sq_exists etc/valeos/extras.conf; then
		if sq_cat etc/valeos/extras.conf |
			grep -qx 'MANIFEST_URL=file:///usr/share/valeos/extras/valeos-extras.json'; then
			pass "the extras client defaults to the manifest bundled in the ISO"
		else
			fail "the extras client config does not point at the bundled manifest"
		fi
	fi

	if sq_exists usr/share/valeos/extras/valeos-extras.json &&
		sq_exists usr/share/valeos/extras/files/valeos-system-info; then
		sq_cat usr/share/valeos/extras/valeos-extras.json > "${TMP_DIR}/extras-manifest.json" || true
		sq_cat usr/share/valeos/extras/files/valeos-system-info > "${TMP_DIR}/valeos-system-info" || true
		if python3 - "${TMP_DIR}/extras-manifest.json" "${TMP_DIR}/valeos-system-info" <<'PY'
import hashlib
import json
import sys
from pathlib import Path

manifest = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
if manifest.get("schema") != 1:
    raise SystemExit("manifest schema is not 1")
extras = manifest.get("extras")
if not isinstance(extras, list) or not extras:
    raise SystemExit("manifest has no extras")
for extra in extras:
    if extra.get("name") != "valeos-system-info":
        continue
    data = Path(sys.argv[2]).read_bytes()
    if extra.get("size") != len(data):
        raise SystemExit("bundled extra size does not match the manifest")
    if extra.get("sha256") != hashlib.sha256(data).hexdigest():
        raise SystemExit("bundled extra sha256 does not match the manifest")
    if extra.get("url") != "file:///usr/share/valeos/extras/files/valeos-system-info":
        raise SystemExit("bundled extra URL is not the ISO path")
    break
else:
    raise SystemExit("valeos-system-info is not in the bundled manifest")
print(f"{len(extras)} bundled extra(s)")
PY
		then
			pass "the bundled extras manifest is valid and matches the bundled extra"
		else
			fail "the bundled extras manifest is invalid or does not match the bundled extra"
		fi
		if python3 "${TMP_DIR}/valeos-extras" list \
			--manifest "${TMP_DIR}/extras-manifest.json" > "${TMP_DIR}/extras-list.txt" 2>&1 &&
			grep -q 'valeos-system-info' "${TMP_DIR}/extras-list.txt"; then
			pass "valeos-extras list works with the bundled manifest and no network"
		else
			fail "valeos-extras list does not work with the bundled manifest"
		fi
	fi
