#!/usr/bin/env python3
"""Build the ValeOS release feed from a GitHub release.

The feed is the only machine-readable list of ValeOS releases. It is built
from the release itself, so it cannot list a version, a file or a checksum
that the release does not carry:

- the tag must be v<VERSION>, where VERSION is the one file in this repository
  that holds the version;
- the release must hold one ISO and one "<iso>.sha256" file;
- the ISO size comes from the release asset list;
- the checksum comes from the attached .sha256 file and must name the same
  file.

Usage, with the GitHub CLI and a release that exists:

    gh release view v0.0.0 --json tagName,name,body,publishedAt,url,assets \\
        > /tmp/release.json
    gh release download v0.0.0 --pattern '*.iso.sha256' --dir /tmp/release
    release/make-feed.py --release-json /tmp/release.json \\
        --sha256-file /tmp/release/valeos-0.0.0-amd64.iso.sha256

Before the first release, write a feed with the version and no releases:

    release/make-feed.py --no-release

Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from datetime import datetime, timezone
from pathlib import Path

SCHEMA = 1
REPO = "Valekuriel/valeos"
REPO_DIR = Path(__file__).resolve().parent.parent
VERSION_FILE = REPO_DIR / "VERSION"
OUT_FILE = REPO_DIR / "release" / "feed.json"
SITE_FILE = REPO_DIR / "site" / "data" / "feed.json"

SHA256 = re.compile(r"^[0-9a-f]{64}$")
SEMVER = re.compile(
    r"^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)"
    r"(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?$"
)
CHECKSUM_LINE = re.compile(r"^([0-9a-fA-F]{64})\s+\*?(\S+)$")


class FeedError(Exception):
    """The release does not match the version or the checksum files."""


def repo_version() -> str:
    version = VERSION_FILE.read_text("utf-8").strip()
    if not version:
        raise FeedError(f"{VERSION_FILE} is empty")
    if not SEMVER.match(version):
        raise FeedError(f"{VERSION_FILE} is not a normal semver version: {version}")
    return version


def find_asset(assets: list, name: str) -> dict:
    for asset in assets:
        if asset.get("name") == name:
            return asset
    raise FeedError(f"the release has no asset named {name}")


def read_checksum(path: Path, iso_name: str) -> str:
    try:
        text = path.read_text("utf-8")
    except OSError as error:
        raise FeedError(f"cannot read {path}: {error}") from error
    for line in text.splitlines():
        match = CHECKSUM_LINE.match(line.strip())
        if match and match.group(2).lstrip("./") == iso_name:
            return match.group(1).lower()
    raise FeedError(f"{path} holds no checksum for {iso_name}")


def release_entry(view: dict, sha256_file: Path, version: str) -> dict:
    tag = view.get("tagName", "")
    if tag != f"v{version}":
        raise FeedError(f"the release tag is {tag!r}, expected 'v{version}' from VERSION")

    assets = view.get("assets")
    if not isinstance(assets, list):
        raise FeedError("the release JSON has no asset list")

    iso_names = [asset["name"] for asset in assets if str(asset.get("name", "")).endswith(".iso")]
    if len(iso_names) != 1:
        raise FeedError(f"the release must hold one ISO, it holds {len(iso_names)}")
    iso_name = iso_names[0]
    iso_asset = find_asset(assets, iso_name)

    checksum_asset = find_asset(assets, iso_name + ".sha256")
    checksum = read_checksum(sha256_file, iso_name)
    if not SHA256.match(checksum):
        raise FeedError(f"{sha256_file} does not hold a sha256 checksum")

    size = iso_asset.get("size")
    if not isinstance(size, int) or size <= 0:
        raise FeedError(f"the release gives no size for {iso_name}")
    if checksum_asset.get("size") in (0, None):
        raise FeedError(f"the attached checksum file {iso_name}.sha256 is empty")

    published = view.get("publishedAt", "")
    try:
        date = datetime.fromisoformat(published.replace("Z", "+00:00")).astimezone(
            timezone.utc
        ).date().isoformat()
    except ValueError as error:
        raise FeedError(f"the release has no usable published date: {published!r}") from error

    return {
        "version": version,
        "tag": tag,
        "date": date,
        "url": f"https://github.com/{REPO}/releases/tag/{tag}",
        "notes": (view.get("body") or "").strip(),
        "iso": {
            "name": iso_name,
            "url": f"https://github.com/{REPO}/releases/download/{tag}/{iso_name}",
            "size": size,
            "sha256": checksum,
        },
    }


def older_releases(path: Path, version: str) -> list:
    """Keep the releases already in the feed, except this version."""
    if not path.is_file():
        return []
    try:
        feed = json.loads(path.read_text("utf-8"))
    except (OSError, json.JSONDecodeError):
        return []
    kept = []
    for release in feed.get("releases", []):
        if isinstance(release, dict) and release.get("version") != version:
            kept.append(release)
    return kept


def write_feed(path: Path, feed: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(feed, indent=2, ensure_ascii=False) + "\n", "utf-8")
    print(f"wrote {path} ({feed['version']}, {len(feed['releases'])} release(s))")


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        prog="make-feed.py",
        description="Build the ValeOS release feed from a GitHub release.",
    )
    parser.add_argument("--release-json", metavar="PATH", help="output of gh release view --json")
    parser.add_argument("--sha256-file", metavar="PATH", help="the ISO checksum file")
    parser.add_argument("--out", metavar="PATH", default=str(OUT_FILE))
    parser.add_argument("--site", metavar="PATH", help="also write the site data copy")
    parser.add_argument(
        "--no-release",
        action="store_true",
        help="write the version with no releases, for a site without a release yet",
    )
    args = parser.parse_args(argv)

    try:
        version = repo_version()
        releases = []
        generated = None
        if not args.no_release:
            if not args.release_json or not args.sha256_file:
                raise FeedError("--release-json and --sha256-file are both needed")
            view = json.loads(Path(args.release_json).read_text("utf-8"))
            entry = release_entry(view, Path(args.sha256_file), version)
            releases = [entry] + older_releases(Path(args.out), version)
            generated = datetime.now(timezone.utc).replace(microsecond=0).isoformat().replace(
                "+00:00", "Z"
            )
    except (FeedError, OSError, json.JSONDecodeError) as error:
        print(f"make-feed: {error}", file=sys.stderr)
        return 1

    feed = {
        "schema": SCHEMA,
        "project": "ValeOS",
        "version": version,
        "generated": generated,
        "releases": releases,
    }
    write_feed(Path(args.out), feed)
    if args.site:
        write_feed(Path(args.site), feed)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
