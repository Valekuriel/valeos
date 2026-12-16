# Music

Audio for the live session. The build copies every audio file in this
directory to `/usr/share/valeos/music/` in the image.

Accepted files: WAV, OGG, FLAC, MP3, M4A. Files play in file name order, so
number them if the order matters (`01-intro.ogg`, `02-theme.ogg`).

The directory may be empty: the build still works and the player prints a
message. To add a short silent placeholder before the real audio arrives, put
`silence.wav` here.

Do not commit audio you do not have the right to publish.

The player is `/usr/lib/valeos/live-music.sh` in the image. The systemd user
service `valeos-live-music.service` runs it when the installer starts:

```sh
systemctl --user start valeos-live-music.service
```

To try it by hand in a live session:

```sh
/usr/lib/valeos/live-music.sh
```
