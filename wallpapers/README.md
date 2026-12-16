# Wallpapers

Two directories, both copied into the image by the build:

| Path | Contents | Installed to |
| --- | --- | --- |
| `static/` | PNG or JPEG still images | `/usr/share/backgrounds/valeos/` |
| `animated/` | MP4 or WebM videos and their `<video>.poster.png` posters | `/usr/share/backgrounds/valeos/animated/` |

## Shipped set

All artwork here is own work generated for ValeOS (dark warm gray and amber,
flat, angular) and covered by the project licence; no third-party images are
used.

Still images (`static/`, 1920x1080 JPEG or PNG):

| File | Name in Settings | Motif |
| --- | --- | --- |
| `valeos-default.png` | ValeOS Default | flat dark grid with the ValeOS mark; login background |
| `valeos-amber-rift.jpg` | ValeOS Amber Rift | angular dark canyon with an amber rift |
| `valeos-amber-dunes.jpg` | ValeOS Amber Dunes | layered dark dunes under an amber sun |
| `valeos-night-circuit.jpg` | ValeOS Night Circuit | dark panels with amber circuit traces |
| `valeos-night-fox.jpg` | ValeOS Night Fox | SFW adult fox man on a rooftop over an amber city |
| `valeos-fox-femboy.jpg` | ValeOS Fox Femboy | SFW adult femboy with fox ears and tail in a warm room |
| `valeos-cozy-wolf.jpg` | ValeOS Cozy Wolf | SFW adult wolf reading under an amber lamp |

Animated wallpapers (`animated/`, each with a `<video>.poster.png`):

| Video | Poster | Name in Settings |
| --- | --- | --- |
| `valeos-sample.webm` | `valeos-sample.poster.png` | ValeOS Sample (animated) |
| `valeos-amber-dunes.webm` | `valeos-amber-dunes.poster.png` | ValeOS Amber Dunes (animated) |

`valeos-sample.webm` is a 6 second VP9 sample made from the default static
image with a slow zoom. `valeos-amber-dunes.webm` is an 8 second 720p VP9 slow
zoom over the Amber Dunes still. The desktop defaults play the animated sample.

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
