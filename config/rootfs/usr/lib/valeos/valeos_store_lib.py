#!/usr/bin/env python3
"""Shared helpers for the ValeOS App Store and the first-start browser setup.

Only the Python standard library is used here. The GTK program and the
headless build checks both import this module.

Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.
"""

from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
from pathlib import Path

CATALOG_PATH = Path(
    os.environ.get("VALEOS_STORE_CATALOG", "/usr/share/valeos/store/catalog.json")
)
HELPER_PATH = os.environ.get(
    "VALEOS_STORE_HELPER", "/usr/lib/valeos/valeos-store-helper"
)

APP_ID_RE = re.compile(r"^[a-z][a-z0-9._-]*$")
FLATPAK_ID_RE = re.compile(r"^[A-Za-z][A-Za-z0-9._-]*$")
APT_PKG_RE = re.compile(r"^[a-z0-9][a-z0-9+.-]*$")
SIZE_RE = re.compile(r"^[0-9]+(\.[0-9]+)? (MB|GB)$")
PROGRESS_MARKER_RE = re.compile(r"^valeos-progress:\s*(\d{1,3})(?:\s+(.*))?$")
PERCENT_RE = re.compile(r"(?<![\d.])(\d{1,3})\s*%")
FLATPAK_REMOTES = ("flathub", "flatpark")
BROWSER_MIME_TYPES = (
    "x-scheme-handler/http",
    "x-scheme-handler/https",
    "text/html",
    "application/xhtml+xml",
)


class CatalogError(Exception):
    """The catalog is missing, unreadable or not valid."""


# ---------------------------------------------------------------------------
# Catalog
# ---------------------------------------------------------------------------


def load_catalog(path: str | Path | None = None) -> dict:
    """Read and validate the app catalog."""
    catalog_path = Path(path) if path is not None else CATALOG_PATH
    try:
        data = json.loads(catalog_path.read_text("utf-8"))
    except OSError as error:
        raise CatalogError(f"cannot read {catalog_path}: {error}") from error
    except json.JSONDecodeError as error:
        raise CatalogError(f"{catalog_path} is not valid JSON: {error}") from error
    errors = validate_catalog(data)
    if errors:
        raise CatalogError("; ".join(errors))
    return data


def validate_catalog(data: object) -> list[str]:
    """Return a list of problems with a catalog object, empty when valid."""
    errors: list[str] = []
    if not isinstance(data, dict):
        return ["catalog is not a JSON object"]
    if data.get("schema") != 1:
        errors.append("catalog schema is not 1")

    categories = data.get("categories")
    category_ids: set[str] = set()
    if not isinstance(categories, list) or not categories:
        errors.append("catalog has no categories")
    else:
        for category in categories:
            if (
                not isinstance(category, dict)
                or not isinstance(category.get("id"), str)
                or not isinstance(category.get("name"), str)
                or not category.get("name", "").strip()
            ):
                errors.append("a category needs an id and a name")
                continue
            cat_id = category["id"]
            if not APP_ID_RE.match(cat_id):
                errors.append(f"category id is invalid: {cat_id!r}")
            if cat_id in category_ids:
                errors.append(f"duplicate category id: {cat_id}")
            category_ids.add(cat_id)

    apps = data.get("apps")
    if not isinstance(apps, list) or not apps:
        errors.append("catalog has no apps")
        return errors

    seen: set[str] = set()
    for index, app in enumerate(apps):
        label = f"app {index + 1}"
        if not isinstance(app, dict):
            errors.append(f"{label} is not an object")
            continue
        app_id = app.get("id")
        if not isinstance(app_id, str) or not APP_ID_RE.match(app_id):
            errors.append(f"{label} has an invalid id")
            continue
        label = f"app {app_id}"
        if app_id in seen:
            errors.append(f"duplicate app id: {app_id}")
        seen.add(app_id)

        for field in ("name", "description", "category", "backend", "package", "icon"):
            value = app.get(field)
            if not isinstance(value, str) or not value.strip():
                errors.append(f"{label} has no {field}")

        if app.get("category") not in category_ids:
            errors.append(f"{label} uses unknown category {app.get('category')!r}")

        backend = app.get("backend")
        package = app.get("package")
        if backend == "apt":
            if not isinstance(package, str) or not APT_PKG_RE.match(package):
                errors.append(f"{label} has an invalid apt package name")
        elif backend == "flatpak":
            if not isinstance(package, str) or not FLATPAK_ID_RE.match(package):
                errors.append(f"{label} has an invalid flatpak app id")
            remote = app.get("remote", "flathub")
            if remote not in FLATPAK_REMOTES:
                errors.append(f"{label} uses unknown flatpak remote {remote!r}")
        else:
            errors.append(f"{label} has unknown backend {backend!r}")

        if "run" in app:
            run = app["run"]
            if (
                not isinstance(run, list)
                or not run
                or not all(isinstance(part, str) and part for part in run)
            ):
                errors.append(f"{label} has an invalid run command")

        if "popular" in app and not isinstance(app["popular"], bool):
            errors.append(f"{label} has a non-boolean popular field")

        if "keywords" in app:
            keywords = app["keywords"]
            if not isinstance(keywords, list) or not all(
                isinstance(word, str) for word in keywords
            ):
                errors.append(f"{label} has invalid keywords")

        if "size" in app:
            size = app["size"]
            if not isinstance(size, str) or not SIZE_RE.match(size):
                errors.append(f"{label} has an invalid size")

        if "desktop" in app and not isinstance(app["desktop"], str):
            errors.append(f"{label} has an invalid desktop id")

        if "browser" in app and not isinstance(app["browser"], bool):
            errors.append(f"{label} has a non-boolean browser flag")

        if len("\n".join(str(app.get("description", "")).splitlines())) > 160:
            errors.append(f"{label} has a description longer than 160 characters")

    return errors


def all_apps(catalog: dict) -> list[dict]:
    return list(catalog.get("apps", []))


def categories(catalog: dict) -> list[dict]:
    return list(catalog.get("categories", []))


def app_matches(app: dict, query: str) -> bool:
    """True when every word of the query appears in the app text."""
    words = query.strip().lower().split()
    if not words:
        return True
    haystack = " ".join(
        (
            str(app.get("name", "")),
            str(app.get("description", "")),
            str(app.get("category", "")),
            " ".join(str(word) for word in app.get("keywords", [])),
        )
    ).lower()
    return all(word in haystack for word in words)


def visible_apps(
    apps: list[dict],
    installed_ids: set[str],
    selected_filter: str = "all",
    query: str = "",
    backend: str = "all",
) -> list[dict]:
    """Apps that match the sidebar filter, the source filter and the search."""
    visible: list[dict] = []
    for app in apps:
        app_id = app.get("id", "")
        if selected_filter == "installed" and app_id not in installed_ids:
            continue
        if selected_filter == "available" and app_id in installed_ids:
            continue
        if selected_filter == "popular" and app.get("popular") is not True:
            continue
        if selected_filter not in ("all", "installed", "available", "popular"):
            if app.get("category") != selected_filter:
                continue
        if backend != "all" and app.get("backend") != backend:
            continue
        if not app_matches(app, query):
            continue
        visible.append(app)
    order = sorted(
        enumerate(visible),
        key=lambda pair: (pair[1].get("id", "") not in installed_ids, pair[0]),
    )
    return [app for _index, app in order]


def parse_progress(line: str) -> float | None:
    """Return a 0..1 progress fraction from a helper line, or None."""
    text = line.strip()
    marker = PROGRESS_MARKER_RE.match(text)
    if marker:
        value = int(marker.group(1))
        return max(0.0, min(1.0, value / 100.0))
    percent = PERCENT_RE.search(text)
    if percent:
        value = int(percent.group(1))
        if 0 <= value <= 100:
            return value / 100.0
    return None


def progress_text(line: str) -> str:
    """The user-facing text of a progress line, without the marker prefix."""
    text = line.strip()
    marker = PROGRESS_MARKER_RE.match(text)
    if marker:
        return (marker.group(2) or "").strip()
    return text


def is_progress_line(line: str) -> bool:
    """True for a helper progress marker that should not appear in error logs."""
    return PROGRESS_MARKER_RE.match(line.strip()) is not None


def browser_choices(catalog: dict) -> list[dict]:
    """Apps that the first-start browser dialog offers."""
    return [app for app in all_apps(catalog) if app.get("browser") is True]


# ---------------------------------------------------------------------------
# Installed apps
# ---------------------------------------------------------------------------


def _run(cmd: list[str]) -> subprocess.CompletedProcess:
    return subprocess.run(cmd, capture_output=True, text=True, check=False)


def installed_apt_packages() -> set[str]:
    """Installed Debian packages, read from dpkg-query."""
    result = _run(["dpkg-query", "-W", "-f=${Package}\t${Status}\n"])
    if result.returncode != 0:
        return set()
    installed: set[str] = set()
    for line in result.stdout.splitlines():
        package, separator, status = line.partition("\t")
        if separator and "install ok installed" in status:
            installed.add(package.split(":")[0])
    return installed


def installed_flatpak_apps() -> set[str]:
    """Application ids of installed system and user Flatpak apps."""
    if shutil.which("flatpak") is None:
        return set()
    result = _run(["flatpak", "list", "--app", "--columns=application"])
    if result.returncode != 0:
        return set()
    return {line.strip() for line in result.stdout.splitlines() if line.strip()}


def is_installed(
    app: dict,
    apt_packages: set[str] | None = None,
    flatpak_apps: set[str] | None = None,
) -> bool:
    if app.get("backend") == "apt":
        if apt_packages is None:
            apt_packages = installed_apt_packages()
        return app.get("package", "") in apt_packages
    if flatpak_apps is None:
        flatpak_apps = installed_flatpak_apps()
    return app.get("package", "") in flatpak_apps


def installed_app_ids(apps: list[dict]) -> set[str]:
    """Ids of the catalog apps that are installed on this system."""
    apt_packages = installed_apt_packages()
    flatpak_apps = installed_flatpak_apps()
    installed: set[str] = set()
    for app in apps:
        if is_installed(app, apt_packages, flatpak_apps):
            installed.add(app["id"])
    return installed


# ---------------------------------------------------------------------------
# Install commands
# ---------------------------------------------------------------------------


def privileged_command(args: list[str]) -> list[str]:
    """Run a root helper through sudo when the user has passwordless sudo,
    otherwise through pkexec, which opens the normal GNOME password dialog."""
    try:
        probe = subprocess.run(
            ["sudo", "-n", "true"],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            check=False,
        )
    except OSError:
        probe = None
    if probe is not None and probe.returncode == 0:
        return ["sudo", "-n", "--"] + args
    if shutil.which("pkexec"):
        return ["pkexec"] + args
    return ["sudo", "-n", "--"] + args


def install_args(app: dict) -> list[str]:
    """Helper arguments that install one catalog entry."""
    if app.get("backend") == "apt":
        return ["apt-install", str(app["package"])]
    return [
        "flatpak-install",
        str(app.get("remote", "flathub")),
        str(app["package"]),
    ]


def install_command(app: dict, helper: str | None = None) -> list[str]:
    """Full command that installs one catalog entry and can be run by Popen."""
    return privileged_command([helper or HELPER_PATH] + install_args(app))


def uninstall_args(app: dict) -> list[str]:
    """Helper arguments that remove one installed catalog entry."""
    if app.get("backend") == "apt":
        return ["apt-remove", str(app["package"])]
    return ["flatpak-remove", str(app["package"])]


def uninstall_command(app: dict, helper: str | None = None) -> list[str]:
    """Full command that removes one catalog entry and can be run by Popen."""
    return privileged_command([helper or HELPER_PATH] + uninstall_args(app))


def update_args(app: dict) -> list[str]:
    """Helper arguments that update one installed catalog entry."""
    if app.get("backend") == "apt":
        return ["apt-update", str(app["package"])]
    return ["flatpak-update", str(app["package"])]


def update_command(app: dict, helper: str | None = None) -> list[str]:
    """Full command that updates one catalog entry and can be run by Popen."""
    return privileged_command([helper or HELPER_PATH] + update_args(app))


def explain_install_failure(lines: list[str], fallback: str) -> str:
    """Turn install output into a short, helpful message for the user."""
    text = "\n".join(lines).lower()
    if "not enough free space for flatpak" in text:
        for line in lines:
            if "not enough free space for flatpak" in line.lower():
                return line.split("valeos-store-helper:", 1)[-1].strip()
        return (
            "Not enough free space for Flatpak. The live session keeps changes "
            "in RAM; install ValeOS to disk or use a machine with more RAM."
        )
    if "not enough disk space" in text or "no space left on device" in text:
        return (
            "Not enough free disk space. In the live session changes are kept in "
            "RAM; install ValeOS to disk or use a machine with more RAM."
        )
    if any(
        phrase in text
        for phrase in (
            "couldn't resolve host name",
            "could not resolve host",
            "temporary failure in name resolution",
            "name or service not known",
            "failed to fetch",
            "unable to connect",
            "network is unreachable",
            "connection timed out",
        )
    ):
        return "No network connection. Check the internet connection and try again."
    return fallback


def open_command(app: dict) -> list[str] | None:
    """Command that starts an installed app, or None when none is known."""
    run = app.get("run")
    if isinstance(run, list) and run:
        return [str(part) for part in run]
    if app.get("backend") == "flatpak":
        return ["flatpak", "run", str(app["package"])]
    return None


# ---------------------------------------------------------------------------
# Default browser
# ---------------------------------------------------------------------------


def set_default_browser(desktop_id: str) -> tuple[bool, str]:
    """Make desktop_id the default handler for web links and HTML files."""
    if not desktop_id:
        return False, "no desktop file is known for this browser"
    if shutil.which("gio") is None:
        return False, "gio is not available"
    for mime in BROWSER_MIME_TYPES:
        result = _run(["gio", "mime", mime, desktop_id])
        if result.returncode != 0:
            detail = (result.stderr or result.stdout).strip()
            return False, f"cannot set {mime} to {desktop_id}: {detail}"
    result = _run(["gio", "mime", "x-scheme-handler/https"])
    if desktop_id not in (result.stdout or ""):
        detail = (result.stdout or result.stderr).strip()
        return False, f"the default browser did not change: {detail}"
    return True, desktop_id
