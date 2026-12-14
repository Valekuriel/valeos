# Wallpapers

Two directories, both copied into the image by the build:

| Path | Contents | Installed to |
| --- | --- | --- |
| `static/` | PNG or JPEG still images | `/usr/share/backgrounds/valeos/` |
| `animated/` | MP4 or WebM videos | `/usr/share/backgrounds/valeos/animated/` |

`static/valeos-default.png` is a plain dark placeholder, not art. It is the
desktop background until real wallpapers are added.

The default set will get furry and femboy style wallpapers later. Add the real
art files here, then build the ISO again.

Animated wallpapers work with the Hanabi extension, which the image installs
and enables for the default user. To set one:

```sh
valeos-set-wallpaper /usr/share/backgrounds/valeos/animated/my-video.mp4
```

or use GNOME Settings, Extensions, Hanabi.
