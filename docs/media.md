# Wallpapers, music and extras

## Wallpapers

| Path | Contents |
| --- | --- |
| `wallpapers/static/` | still images, PNG or JPEG |
| `wallpapers/animated/` | videos, MP4 or WebM with H.264 or VP9 |

The build copies both into the image at
`/usr/share/backgrounds/valeos/` and `/usr/share/backgrounds/valeos/animated/`.

`wallpapers/static/valeos-default.png` is the ValeOS default wallpaper: a flat
dark field with a faint grid and the ValeOS mark in the lower right corner.
It is the desktop and login background of the image.

`wallpapers/animated/valeos-sample.webm` is a 6 second VP9 sample, made from
the static image with a slow zoom. It is small (about 20 KB) and it makes the
animated wallpaper path testable without any other art. The desktop defaults
play it at login.

To add wallpapers, drop the files in the two directories and build the ISO
again. The default set will get furry and femboy style wallpapers later.

The installer copies the whole set, static and animated, into the new user's
`Pictures/ValeOS` directory. The system keeps the set in
`/usr/share/backgrounds/valeos/` as well.

### Animated wallpapers

The Hanabi extension is installed in the image. It draws the video with a
second program of its own, and the shell has to hide that program's window.
When the video cannot play, the program keeps a window open instead. So the
extension is **not** enabled in `org.gnome.shell enabled-extensions`.

At every login the autostart entry `etc/xdg/autostart/valeos-wallpaper.desktop`
runs `/usr/lib/valeos/wallpaper.sh`, which does this:

1. it sets the static wallpaper, so the desktop is never empty,
2. it tests the video without a window (`gst-discoverer-1.0`),
3. it enables Hanabi only when the video plays, and leaves it off otherwise.

It logs one line to the journal: `valeos-wallpaper: on: ...` or
`valeos-wallpaper: off: ...`.

Hanabi's settings are under its real dconf path,
`[io/github/jeffshee/hanabi-extension]` in
`/etc/dconf/db/local.d/00-valeos`. The schema id is
`io.github.jeffshee.hanabi-extension`. An animated wallpaper is set in one of
two ways:

1. GNOME Settings, Extensions, Hanabi, choose the video file.
2. From a terminal:

```sh
valeos-set-wallpaper /usr/share/backgrounds/valeos/animated/my-video.mp4
```

The setting is per user. A new video can be any file the extension can read,
not only files on the image. Hanabi watches the setting, so the new video
starts at once; no logout is needed.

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
