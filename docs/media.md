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

### Shipped set

All artwork in `wallpapers/` is own work generated for ValeOS in the dark
warm-gray and amber palette; no third-party images are used. The set has seven
stills (1920x1080) and two animated wallpapers:

| File | Name in Settings | Motif |
| --- | --- | --- |
| `static/valeos-default.png` | ValeOS Default | flat dark grid with the ValeOS mark |
| `static/valeos-amber-rift.jpg` | ValeOS Amber Rift | angular dark canyon with an amber rift |
| `static/valeos-amber-dunes.jpg` | ValeOS Amber Dunes | layered dark dunes under an amber sun |
| `static/valeos-night-circuit.jpg` | ValeOS Night Circuit | dark panels with amber circuit traces |
| `static/valeos-night-fox.jpg` | ValeOS Night Fox | SFW adult fox man on a rooftop over an amber city |
| `static/valeos-fox-femboy.jpg` | ValeOS Fox Femboy | SFW adult femboy with fox ears and tail in a warm room |
| `static/valeos-cozy-wolf.jpg` | ValeOS Cozy Wolf | SFW adult wolf reading under an amber lamp |
| `animated/valeos-sample.webm` | ValeOS Sample (animated) | 6 second VP9 slow zoom of the default still |
| `animated/valeos-amber-dunes.webm` | ValeOS Amber Dunes (animated) | 8 second 720p VP9 slow zoom of Amber Dunes |

Each animated video has a matching `<video>.poster.png` in `animated/`. Those
posters are what GNOME Settings lists. The system dconf default for
`picture-uri`, `picture-uri-dark` and the lock screen is the animated sample
poster, so a fresh user gets the animated sample and Settings shows it as the
selected wallpaper. More wallpapers are listed in `wallpapers/README.md`;
adding files and building again is all it takes.

The installer copies the whole set, static and animated, into the new user's
`Pictures/ValeOS` directory. The system keeps the set in
`/usr/share/backgrounds/valeos/` as well.

The stock Ubuntu wallpapers (`noble-wallpapers.xml` and the files under
`/usr/share/backgrounds/`) are removed by the branding hook, so GNOME Settings
lists only the ValeOS wallpapers and the user's own Pictures. The package
`ubuntu-wallpapers` stays installed only because `gnome-shell` depends on it;
none of its artwork remains.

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

The ISO stays small. Tools that are not needed on day one come from GitHub
releases through `valeos-extras`, a small command-line client written in
Python 3 with only the standard library:

| Path | What it is |
| --- | --- |
| `/usr/lib/valeos/valeos-extras` | the client |
| `/usr/bin/valeos-extras` | symlink in `PATH` |
| `/etc/valeos/extras.conf` | default manifest URL (`MANIFEST_URL=...`), pointing at the bundled manifest |
| `/usr/share/valeos/extras/valeos-extras.json` | bundled extras manifest |
| `/usr/share/valeos/extras/files/` | files for bundled extras |

`valeos-extras list` shows the manifest entries, `install NAME` downloads the
asset to `~/.local/share/valeos/extras/<name>/` after checking size and
sha256, `installed` lists local extras and `remove NAME` deletes one. The ISO
ships a local manifest at `/usr/share/valeos/extras/valeos-extras.json` and
`/etc/valeos/extras.conf` points at it, so `list` and `install` work without a
public release and without `--manifest`. The bundled extra `valeos-system-info`
shows ValeOS version, hardware, network and disk information. A manifest can
still be passed with `--manifest` or `VALEOS_EXTRAS_MANIFEST`; http, https and
`file://` URLs work. The manifest format and rules are in `extras/README.md`.
