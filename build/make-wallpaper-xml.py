#!/usr/bin/env python3
"""Write the GNOME background-properties XML for the ValeOS wallpapers.

GNOME Settings reads /usr/share/gnome-background-properties/*.xml to fill its
Background panel. The build runs this script after copying the wallpapers, so
every static wallpaper and every animated wallpaper (through its poster image)
appears in Settings.

Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path
from xml.sax.saxutils import escape

IMAGE_EXTS = {".png", ".jpg", ".jpeg"}
VIDEO_EXTS = {".webm", ".mp4", ".mkv", ".mov", ".avi"}
POSTER_SUFFIX = ".poster.png"


def display_name(stem: str) -> str:
    words = []
    for word in stem.split("-"):
        if not word:
            continue
        if word.lower() == "valeos":
            words.append("ValeOS")
        elif word.isdigit():
            words.append(word)
        else:
            words.append(word[:1].upper() + word[1:])
    return " ".join(words)


def collect(local_dir: Path, system_prefix: str) -> tuple[list[tuple[str, str]], list[str]]:
    errors: list[str] = []
    entries: list[tuple[str, str]] = []

    static = sorted(
        item
        for item in local_dir.iterdir()
        if item.is_file()
        and item.suffix.lower() in IMAGE_EXTS
        and not item.name.endswith(POSTER_SUFFIX)
    )
    for item in static:
        entries.append(
            (display_name(item.stem), f"{system_prefix}/{item.name}")
        )

    animated_dir = local_dir / "animated"
    if animated_dir.is_dir():
        videos = sorted(
            item
            for item in animated_dir.iterdir()
            if item.is_file() and item.suffix.lower() in VIDEO_EXTS
        )
        posters = {
            item.name[: -len(POSTER_SUFFIX)]: item
            for item in animated_dir.iterdir()
            if item.is_file() and item.name.endswith(POSTER_SUFFIX)
        }
        for video in videos:
            poster = posters.get(video.stem)
            if poster is None:
                errors.append(
                    f"missing poster for animated wallpaper {video.name} "
                    f"(expected {video.stem}{POSTER_SUFFIX})"
                )
                continue
            entries.append(
                (
                    display_name(video.stem) + " (animated)",
                    f"{system_prefix}/animated/{poster.name}",
                )
            )
        video_stems = {video.stem for video in videos}
        for stem, poster in sorted(posters.items()):
            if stem not in video_stems:
                errors.append(
                    f"poster {poster.name} has no matching animated wallpaper"
                )

    if not entries:
        errors.append(f"no wallpapers found in {local_dir}")
    return entries, errors


def render(entries: list[tuple[str, str]]) -> str:
    lines = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        '<!DOCTYPE wallpapers SYSTEM "gnome-wp-list.dtd">',
        "<wallpapers>",
    ]
    for name, path in entries:
        safe_name = escape(name)
        safe_path = escape(path)
        lines.extend(
            [
                '  <wallpaper deleted="false">',
                f"    <name>{safe_name}</name>",
                f"    <filename>{safe_path}</filename>",
                f"    <filename-dark>{safe_path}</filename-dark>",
                "    <options>zoom</options>",
                "    <shade_type>solid</shade_type>",
                "    <pcolor>#1c1b19</pcolor>",
                "    <scolor>#232120</scolor>",
                "  </wallpaper>",
            ]
        )
    lines.append("</wallpapers>")
    return "\n".join(lines) + "\n"


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        prog="make-wallpaper-xml.py",
        description="Write the GNOME background-properties XML for ValeOS wallpapers.",
    )
    parser.add_argument("--local-dir", required=True, help="directory holding the copied wallpapers")
    parser.add_argument("--output", required=True, help="XML file to write")
    parser.add_argument(
        "--system-prefix",
        default="/usr/share/backgrounds/valeos",
        help="path of the wallpaper directory inside the image",
    )
    args = parser.parse_args(argv)

    local_dir = Path(args.local_dir)
    if not local_dir.is_dir():
        print(f"make-wallpaper-xml: no such directory: {local_dir}", file=sys.stderr)
        return 1

    entries, errors = collect(local_dir, args.system_prefix.rstrip("/"))
    if errors:
        for error in errors:
            print(f"make-wallpaper-xml: {error}", file=sys.stderr)
        return 1

    output = Path(args.output)
    try:
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(render(entries), "utf-8")
    except OSError as error:
        print(f"make-wallpaper-xml: cannot write {output}: {error}", file=sys.stderr)
        return 1
    print(f"make-wallpaper-xml: wrote {output} ({len(entries)} wallpapers)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
