# Wallpapers

Two directories, both copied into the image by the build:

| Path | Contents | Installed to |
| --- | --- | --- |
| `static/` | PNG or JPEG still images | `/usr/share/backgrounds/valeos/` |
| `animated/` | MP4 or WebM videos | `/usr/share/backgrounds/valeos/animated/` |

`static/valeos-default.png` is the ValeOS default wallpaper: a flat dark field
with a faint grid and the ValeOS mark. It is the desktop and login background.

The default set will get more wallpapers later. Add the files here, then build
the ISO again.

Animated wallpapers work with the Hanabi extension, which the image installs.
`wallpaper.sh` enables it at login after it checks that the video plays. To set
one:

```sh
valeos-set-wallpaper /usr/share/backgrounds/valeos/animated/my-video.mp4
```

or use GNOME Settings, Extensions, Hanabi.
