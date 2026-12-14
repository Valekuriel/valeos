# Music

Audio for the live session. The build copies every audio file in this
directory to `/usr/share/valeos/music/` in the image.

Accepted files: WAV, OGG, FLAC, MP3, M4A. Files play in file name order, so
number them if the order matters (`01-intro.ogg`, `02-theme.ogg`).

`silence.wav` is a short silent placeholder. It keeps the build working before
the real audio arrives, and it makes the player testable.

Do not commit audio you do not have the right to publish.

The player is `/usr/lib/valeos/live-music.sh` in the image. The systemd user
service `valeos-live-music.service` runs it when the installer starts:

```sh
systemctl --user start valeos-live-music.service
```

To try it in a live session before the installer exists:

```sh
/usr/lib/valeos/live-music.sh
```
