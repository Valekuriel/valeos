# Wallpapers, music and extras

## Wallpapers

| Path | Contents |
| --- | --- |
| `wallpapers/static/` | still images, PNG or JPEG |
| `wallpapers/animated/` | videos, MP4 or WebM with H.264 or VP9, plus `<video>.poster.png` |

The build copies both into the image at
`/usr/share/backgrounds/valeos/` and `/usr/share/backgrounds/valeos/animated/`.
It then runs `build/make-wallpaper-xml.py`, which writes
`/usr/share/gnome-background-properties/valeos-wallpapers.xml`. GNOME Settings
reads that XML for its Background panel: every still image is listed directly,
and every animated wallpaper is listed through its poster image, so each entry
has a thumbnail and can be selected like a normal picture. The display name
comes from the file name (`valeos-night-fox.jpg` becomes "ValeOS Night Fox",
an animated video gets " (animated)" appended).

`wallpapers/static/valeos-default.png` is the ValeOS default still wallpaper:
a flat dark field with a faint grid and the ValeOS mark. The login screen uses
it.

`wallpapers/animated/valeos-sample.webm` is a 6 second VP9 sample, made from
the static image with a slow zoom. `valeos-sample.poster.png` is its poster.
The system dconf default for `picture-uri`, `picture-uri-dark` and the lock
screen is this poster, so a fresh user gets the animated sample and Settings
shows it as the selected wallpaper. More wallpapers are listed in
`wallpapers/README.md`; adding files and building again is all it takes.

The installer copies the whole set, static and animated, into the new user's
`Pictures/ValeOS` directory. The system keeps the set in
`/usr/share/backgrounds/valeos/` as well.

### How selecting a wallpaper works

GNOME Settings sets `org.gnome.desktop.background picture-uri` (and the dark
and lock-screen variants) to the image file of the chosen entry.
`/usr/lib/valeos/wallpaper-watch.sh` follows that setting:

- If `picture-uri` points at an animated poster, it finds the matching video
  next to it, tests the video without a window (`gst-discoverer-1.0`), sets
  Hanabi's `video-path` and enables the extension. The poster stays the
  background and lock screen image, so the screen is never black while the
  video starts.
- If `picture-uri` is any other image, it turns Hanabi off, so the chosen
  still image is really visible.
- If the setting is empty or points at a missing file, it restores the
  animated sample poster (`file:///usr/share/backgrounds/valeos/animated/valeos-sample.poster.png`).

The watcher runs once at login from the autostart entry
`etc/xdg/autostart/valeos-wallpaper.desktop` (`/usr/lib/valeos/wallpaper.sh`)
and keeps running as the user service `valeos-wallpaper-watch.service` for the
whole session. It logs one line per change to the journal:
`valeos-wallpaper: on: animated wallpaper playing ...` or
`valeos-wallpaper: off: still background ...`.

Hanabi's settings are under its real dconf path,
`[io/github/jeffshee/hanabi-extension]` in
`/etc/dconf/db/local.d/00-valeos`. The schema id is
`io.github.jeffshee.hanabi-extension`. The extension is **not** enabled in
`org.gnome.shell enabled-extensions`: it starts only when the watcher has a
video that plays. That avoids the preference window a failed video would
leave on screen.

### Change an animated wallpaper from a terminal

```sh
valeos-set-wallpaper /usr/share/backgrounds/valeos/animated/valeos-sample.webm
```

`valeos-set-wallpaper` sets Hanabi's video path, updates the GNOME background
to the matching poster if the video has one, and starts the extension at
once. No logout is needed. Any video file works, not only files on the image.

## Music

| Path | Contents |
| --- | --- |
| `music/` | audio files: WAV, OGG, FLAC, MP3, M4A |

The build copies the audio files into `/usr/share/valeos/music/`. The files
stay out of git if they are large; add them on the build machine before the
build, or keep them in the directory if they are small.

If `music/` holds no audio file, the build still works: the player prints a
message and exits. To add a quiet placeholder before the real audio arrives,
put a short silent `music/silence.wav` there before the build.

The player is `/usr/lib/valeos/live-music.sh`. It plays every file in the music
directory in file name order. `valeos-live-music.service` is the systemd user
service that runs it. The installer starts it when the installer window opens:

```sh
systemctl --user start valeos-live-music.service
```

The service is not started at login: music belongs to the installer, not to
every live session. It can also be started by hand with
`systemctl --user start valeos-live-music.service`, or by running
`/usr/lib/valeos/live-music.sh`.

## Extras client

The ISO stays small. The extras client is a small program that downloads extra
packages from GitHub releases of the ValeOS repository. It is not in the image
in version 0.0.0; `extras/README.md` describes the plan and the manifest
format. The image leaves space for it:

- `/usr/lib/valeos/` for binaries and helpers,
- `/var/lib/valeos/` for installed extras and their manifest,
- no second package manager in the image.
