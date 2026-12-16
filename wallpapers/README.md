# Wallpapers

Two directories, both copied into the image by the build:

| Path | Contents | Installed to |
| --- | --- | --- |
| `static/` | PNG or JPEG still images | `/usr/share/backgrounds/valeos/` |
| `animated/` | MP4 or WebM videos and their `<video>.poster.png` posters | `/usr/share/backgrounds/valeos/animated/` |

`static/valeos-default.png` is the ValeOS default wallpaper: a flat dark field
with a faint grid and the ValeOS mark. It is the login background and the
first still image in the set.

`animated/valeos-sample.webm` is the 6 second VP9 sample, made from the static
image with a slow zoom. Its poster is
`animated/valeos-sample.poster.png`. The desktop defaults play this animated
wallpaper.

## Picking wallpapers in GNOME Settings

The build writes `/usr/share/gnome-background-properties/valeos-wallpapers.xml`
with `build/make-wallpaper-xml.py`. The file lists every still image and every
animated wallpaper (through its poster image), so all of them appear in GNOME
Settings, Background. Selecting an animated entry starts its video through the
Hanabi extension; selecting a still image turns Hanabi off.
`/usr/lib/valeos/wallpaper-watch.sh` keeps the two in sync for the session.

## Adding wallpapers

1. Put still images (PNG or JPEG, 1920x1080) in `static/`. The file name gives
   the name in Settings: `valeos-night-fox.jpg` becomes "ValeOS Night Fox".
2. Put videos (MP4 or WebM, H.264 or VP9) in `animated/` and, for each one, a
   still image named `<video>.poster.png` next to it. Without a poster the
   build stops with an error. The name in Settings is the video name plus
   " (animated)".
3. Build the ISO again. The XML is generated for you.

To set an animated wallpaper from a terminal without logout:

```sh
valeos-set-wallpaper /usr/share/backgrounds/valeos/animated/valeos-sample.webm
```
