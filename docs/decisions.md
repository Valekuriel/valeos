# Decisions

Each decision below is fixed for this version.

## Ubuntu 24.04 package base, built with debootstrap

ValeOS installs its own package set into an empty root file system. It does not
remaster the Ubuntu desktop ISO, so no Ubuntu application or setting comes in
by accident. If a package is in the image, it is in `config/packages.list` or
`config/installer/packages.list`.

## GNOME, minimal, no Ubuntu apps

The base package list has the GNOME packages and nothing more: shell, session,
settings, terminal, files, text editor, GDM, network, sound and video support.
No Firefox, no Thunderbird, no Snap store, no Ubuntu metapackages, no Ubuntu
theme. Snaps are off: `snapd` is pinned out and the build fails if it appears.

## Live boot: live-boot, not casper

Ubuntu's `casper` depends on `ubiquity`, the old Ubuntu installer. Installing
casper would put ubiquity and its whole runtime into the image. ValeOS uses
`live-boot` and `live-config` from the Debian live tools instead. They mount
the squashfs with overlayfs, create the live user with sudo, set the hostname
and turn on the GDM autologin. They add about 200 KB to the image. Calamares
works with them the same way: it unpacks the squashfs and installs GRUB.

## GRUB for BIOS and UEFI
Both boot images are built from the same GRUB configuration, so the menu is the
same on old BIOS machines and on UEFI machines. The menu reads its theme from
`/boot/grub/themes/valeos/theme.txt` when that file exists. The ValeOS theme
ships in `branding/grub-theme/` and draws the mark from its own image so it is
not stretched at other screen sizes; the text menu remains the fallback when
the theme files are absent.

## Animated wallpapers: Hanabi

The extension is **Hanabi**, the GNOME Shell extension from the Hidamari
author. Reasons:

- It supports GNOME Shell 45 to 50, so GNOME 46 on Ubuntu 24.04 is supported.
- Its runtime needs only GStreamer with the GTK4 media sink. On Ubuntu 24.04
  that is `libgtk-4-media-gstreamer`, `gir1.2-gst-plugins-base-1.0` and
  `gir1.2-gst-plugins-bad-1.0`, all in the package list.
- It works on Wayland, which is the GNOME default.
- It installs as a normal system extension. The dconf defaults set its video
  path, and `wallpaper-watch.sh` enables it only after proving the video plays.

Komorebi was not chosen: it is unmaintained, it is from the GNOME 3 era, and it
needs `clutter-gtk`. Hidamari as an application was not chosen either: it
ships as a Flatpak and needs a downloaded runtime, which does not fit an image
that must work offline on first boot.

The extension is built from a pinned source tarball with a checked sha256, then
installed with meson inside the image. Source and checksum are recorded in
`config/extensions/hanabi.conf`.

## Small image, extras via a small client

Only what the first boot needs is in the image. Tools, helper apps and game
helpers arrive later from GitHub releases through `valeos-extras`. It is a
Python 3 standard-library command-line program, like the App Store helper
library, so it adds no runtime to the image. Downloads are checked against
the size and sha256 in the manifest and installed under the user's own
`~/.local/share/valeos/extras/<name>/`, with no root, no apt and no daemon
(see `extras/README.md`).

## Network: wired connections are managed too

Ubuntu's NetworkManager default only manages Wi-Fi and mobile broadband
devices, so Ethernet stays unmanaged. ValeOS ships its own
`/etc/NetworkManager/conf.d/10-globally-managed-devices.conf` that keeps
Ethernet managed as well. Without it a wired live session has no network and
the App Store and browser dialog cannot download anything.

## Performance

- zstd squashfs: small image, fast decompression.
- No snaps: no squashfs on squashfs, no snap daemon.
- No telemetry: `popularity-contest`, `apport`, `whoopsie` and
  `ubuntu-report` are pinned out, and the branding hook purges
  `popularity-contest`, `apport` and `ubuntu-report`.
- Only one wallpaper extension: Hanabi. Ding and Ubuntu Dock are the required
  GNOME Shell extensions for desktop icons and the dock; no other extension is
  added.

## Installer: Calamares 3.3

Calamares 3.3.5 is in the Ubuntu archive. ValeOS ships its own settings and
branding instead of the Ubuntu settings package, so no Ubuntu installer
branding comes in. The module order is the Ubuntu order. Automatic
partitioning is preselected, manual partitioning is available, and LUKS is
optional with LUKS 1 so GRUB boots it on BIOS and UEFI.

Calamares 3.3 has no preseed mode. The settings are ready for a scripted run,
but a person still clicks through the pages. A fully unattended install is a
separate piece, not a configuration flag.

## Dock: Ubuntu Dock, with a note

GNOME 46 as packaged in Ubuntu has no dock of its own. The only dock in the
archive for GNOME 46 is `gnome-shell-extension-ubuntu-dock`. ValeOS uses it
for the "launcher in the dock" requirement, pinned to the bottom, always
visible. It carries an Ubuntu name in GNOME Settings, Extensions. If that name
matters, the alternative is to build Dash to Dock from source like the Hanabi
extension; that is a later piece.

## Desktop icons: Ding

GNOME 46 shows no desktop icons without an extension. `desktop-icons-ng`
(Ding) is installed and enabled, home and trash icons are off. The installer
and App Store launchers are placed on the live desktop at first login and
marked trusted with `gio set metadata::trusted true`. The installed system has
no installer launcher; its post-install hook puts the App Store launcher on
the desktop for the new user and in `/etc/skel/Desktop` for later users. The
build runs `gtk-update-icon-cache` after copying the ValeOS icon, because the
cache from the package install does not know `valeos-store`.

## Wallpaper picker: generated XML and a poster watcher

GNOME Settings only lists wallpapers from XML files in
`/usr/share/gnome-background-properties/`, and it treats every entry as an
image file: it checks that the file exists and builds a thumbnail from it. A
WebM video cannot serve as that file. So the build generates
`valeos-wallpapers.xml` with every still image and, for every animated
wallpaper, a `<video>.poster.png` still image. Selecting an animated entry
sets `picture-uri` to the poster.

The old login script overwrote `picture-uri` on every login, and Hanabi kept
playing over a still image chosen in Settings. `wallpaper-watch.sh` replaces
both behaviours: it watches `picture-uri`, maps a ValeOS animated poster to
its video, tests the video and enables Hanabi, and turns Hanabi off for any
still image. It runs once at login from `wallpaper.sh` and as the user service
`valeos-wallpaper-watch.service` for the session. The system dconf default
`picture-uri` is the animated sample poster, so a fresh user gets the animated
wallpaper and Settings shows it as selected. The lock screen also uses the
poster, so a video that has not started yet never leaves a black screen.

## Stock wallpapers removed from Settings

Ubuntu 24.04 ships its wallpaper collection through `ubuntu-wallpapers`, a
hard dependency of `gnome-shell`, as `/usr/share/backgrounds/*` plus
`/usr/share/gnome-background-properties/noble-wallpapers.xml`. The Ubuntu
artwork clashes with the dark warm-gray/amber theme. The package stays
installed because apt needs it, but the branding hook removes every wallpaper
XML except the generated `valeos-wallpapers.xml` and every file in
`/usr/share/backgrounds` except `/usr/share/backgrounds/valeos`. GNOME
Settings therefore shows the ValeOS set only; the Pictures tab still shows
the user's own images, and the installer's copy in `Pictures/ValeOS` remains
available. `build/check-iso.sh` fails the image if any stock XML or background
file comes back.

## Wallpaper art: own set, generated for ValeOS

The shipped wallpapers are own artwork made for ValeOS with an image generation
tool in the palette of the system (dark warm gray, amber, flat, angular), then
cropped to 1920x1080 and stored as compact progressive JPEGs. Three of the
stills are SFW furry/femboy character motifs with adult, fully clothed
characters; all files are covered by the project licence and no third-party
art is included. The animated set is made from the stills with a slow zoom in
VP9, so the files stay small.

## Animated wallpaper on by default

Hanabi gets `video-path` from the system dconf database, pointing at the
shipped sample. `wallpaper-watch.sh` checks that the video plays, then enables
Hanabi, so the desktop shows a moving wallpaper on the live image and on the
installed system. `valeos-set-wallpaper <file>` changes it at once: Hanabi
watches the setting, so no logout is needed; for a ValeOS animated wallpaper
it also sets the GNOME background to the matching poster.

## App Store: GTK 4 over apt and Flatpak

The App Store is a native GTK 4 program with a catalog in
`config/rootfs/usr/share/valeos/store/catalog.json`. It does not rebuild GNOME
Software and brings no second AppImage or Snap stack into the image. Ubuntu
packages install through apt; Flatpak apps install from Flathub, and FlatPark
provides browsers that are not on Flathub (Helium). A small root helper is the
only root part; it checks every package name and app id before it runs
apt-get or flatpak. The image gets `flatpak`, `python3-gi` and the two desktop
portals, about 50 MB, and stays otherwise minimal.

## First-start browser dialog: one full-screen GTK 4 window

ValeOS ships no browser in the base image: the user picks one at the first
graphical login. A small user service runs once per user, checks the saved
choice and opens a full-screen window with the browser entries of the App
Store catalog. The dialog uses the same install helper and library as the
store, so there is one install path for apt and Flatpak. It sets the default
with `gio mime` and saves the choice in `~/.config/valeos/browser-setup.conf`.
"Set up later" leaves no file, so the question returns at the next login. The
service stays in the installed system; the user is asked once there too.

## Identity

The public name is Valekuriel. The hostname is `valeos`, the live user is
`valeos`, the distribution ID is `valeos`. His real name is not in the image,
not in the repository and not in the licence.
