# How the image is put together

## Boot chain

1. BIOS or UEFI firmware reads the ISO.
2. GRUB starts from the El Torito boot image:
   - BIOS: `boot/grub/bios.img`, built with `grub-mkimage`.
   - UEFI: `boot/grub/efi.img`, a FAT16 image with `EFI/BOOT/BOOTX64.EFI`,
     built with `grub-mkstandalone`.
   Both images carry a small `grub.cfg` that finds `/boot/grub/grub.cfg` on the
   ISO and hands over to it. This keeps the theme and the menu on the ISO,
   where they are easy to change.
3. The menu boots `/live/vmlinuz` with `/live/initrd.img` and `boot=live`.
4. live-boot mounts `/live/filesystem.squashfs` (zstd) as the root file system
   and live-config creates the live user `valeos`, named in
   `/etc/live/config.conf` and in the boot parameters. The GRUB entries pass
   `overlay-size=80%`, so the writable RAM overlay can use up to 80% of RAM
   instead of the default 50%.
5. GDM logs `valeos` in automatically and GNOME starts.

The ISO is a hybrid image: it boots from a CD/DVD, from a USB drive in BIOS
mode and from a USB drive in UEFI mode.

## Package policy

The build reads two package lists: `config/packages.list` for the base system
and `config/installer/packages.list` for Calamares. It installs both with
`--no-install-recommends`, so a package brings what it needs and nothing more,
and the installer is always part of the image.

`config/apt/preferences` pins packages that must never appear at priority -1:

- `snapd`, `snap-confine`
- `ubuntu-desktop`, `ubuntu-desktop-minimal`, `ubuntu-session`
- `ubuntu-report`, `ubuntu-pro-client`, `ubuntu-advantage-tools`
- `firefox`, `thunderbird`
- `yaru-theme-*`
- `gnome-software`, `gnome-software-plugin-snap`
- `popularity-contest`, `apport`, `whoopsie`

A pin at -1 stops apt from installing the package even as a dependency. If a
package needs one of them, the build fails with a clear apt error instead of
quietly adding Ubuntu software. After the install, the build checks the
package database against every package named in `config/apt/preferences` and
fails if one is there. `build/check-iso.sh` checks the same list in the
squashfs.

`gnome-shell` in Ubuntu depends on `ubuntu-wallpapers`. It is a hard
dependency, so the package stays installed, but the branding hook deletes the
artwork and the wallpaper XML (`noble-wallpapers.xml`) that GNOME Settings
reads. It deletes every XML in `/usr/share/gnome-background-properties`
except `valeos-wallpapers.xml` and every file under `/usr/share/backgrounds`
except the `valeos` directory. Settings then lists only the ValeOS wallpapers
and the user's own pictures.

## Image layout

```
/boot/grub/grub.cfg              menu, translated with the version
/boot/grub/bios.img              BIOS boot image
/boot/grub/efi.img               UEFI boot image
/boot/grub/themes/valeos/        GRUB theme, from branding/grub-theme
/boot/grub/fonts/unicode.pf2     font for the themed menu
/live/vmlinuz                    kernel
/live/initrd.img                 initramfs with live-boot
/live/filesystem.squashfs        zstd squashfs
/live/filesystem.size            size in bytes
/.disk/info                      image name and date
```

Inside the image:

```
/etc/live/config.conf            live user, hostname, locale
/etc/gdm3/custom.conf            autologin for the live user
/etc/dconf/db/local.d/00-valeos  desktop defaults, Hanabi under its real path
/etc/os-release                  ValeOS identity
/usr/share/backgrounds/valeos/   wallpapers, static and animated (with .poster.png)
/usr/share/gnome-background-properties/valeos-wallpapers.xml  wallpaper list for GNOME Settings
/usr/share/valeos/music/         live session music
/usr/share/valeos/store/         App Store catalog and stylesheet
/usr/share/valeos/extras/        bundled extras manifest and files
/usr/lib/valeos/                 helper scripts, the App Store and valeos-extras
/usr/bin/valeos-store            App Store command (symlink)
/usr/bin/valeos-extras           extras client command (symlink)
/usr/bin/valeos-browser-setup    first-start browser dialog command (symlink)
/usr/lib/systemd/user/           music, first-login, browser-setup and wallpaper watcher services
/etc/xdg/autostart/              the background chooser at login
/usr/share/gnome-shell/extensions/hanabi-extension@jeffshee.github.io/
/etc/calamares/                  installer settings and modules
/usr/share/calamares/branding/valeos/   installer branding
/usr/share/applications/valeos-install.desktop  installer launcher
/usr/share/applications/valeos-store.desktop    App Store launcher
/usr/share/applications/valeos-browser-setup.desktop  Choose Browser launcher
/usr/share/icons/hicolor/scalable/apps/valeos-store.svg
/usr/share/valeos/desktop/       Install ValeOS and App Store launchers for the desktop
```

## Live desktop and installer

GDM logs the live user `valeos` in and GNOME starts. Two extensions are on from
the start: Ding (desktop icons) and Ubuntu Dock (the dock). The desktop
defaults come from the system dconf database, so they apply to the live user
and to users created later.

GNOME Settings fills its Background panel from
`/usr/share/gnome-background-properties/*.xml`. The build generates
`valeos-wallpapers.xml` from the copied wallpapers: still images are listed
directly, animated wallpapers through their `<video>.poster.png` image, so the
panel has a normal image thumbnail for every choice. Selecting a ValeOS entry
sets `picture-uri` to that image.

`/usr/lib/valeos/wallpaper-watch.sh` keeps the background and Hanabi in sync.
It starts once at login from `etc/xdg/autostart/valeos-wallpaper.desktop`
(`wallpaper.sh --once`) and then runs as the user service
`valeos-wallpaper-watch.service` for the whole session. It watches
`org.gnome.desktop.background picture-uri`: when the URI is an animated
poster it checks the matching video with `gst-discoverer-1.0` and enables
Hanabi with that video; when the URI is any still image it turns Hanabi off,
so the chosen image is visible. Hanabi draws the video with a program of its
own that opens a window and depends on the shell to hide it; a video that
cannot play gives a window over the desktop instead of a wallpaper, so the
video test stays. If `picture-uri` is empty or points at a missing file, the
watcher restores the animated sample poster. It logs one line per change to
the journal. `build/check-iso.sh` checks the XML, every listed file, every
animated poster and the watcher.

At first login, `valeos-first-login.service` copies the **Install ValeOS**
launcher to the desktop and marks it trusted, so one click starts the
installer without a warning. The same launcher is in the dock through
`favorite-apps`.

`/usr/lib/valeos/install-now` starts the live music and then runs Calamares as
root in its own `--root-start` mode. Calamares is a Qt program and must reach
the display of the session, so root mode finds the session again from the
user id: it reads the X authority file (`XAUTHORITY`), the X display or the
Wayland socket, the session bus and `LANG`, and chooses the Qt platform
(`xcb` when an X display and authority file exist, `wayland` otherwise from
`qtwayland5`). Both `sudo` and `pkexec` run that same mode, so the polkit rule
in `/etc/polkit-1/rules.d/49-valeos-live-installer.rules` names
`/usr/lib/valeos/install-now` and never `env(1)` or `/usr/bin/calamares`.
Root comes from `/etc/sudoers.d/valeos-live` (passwordless sudo for the live
user) first, with `pkexec` as the second way. The launcher keeps every step
and the Calamares output in `~/valeos-install.log` and, when Calamares exits
within ten seconds with an error, shows a dialog and then the log in a window
with selectable text, so a click never fails silently. Both live privilege
files are removed from the installed system by
`/usr/lib/valeos/post-install.sh`.

Calamares 3.3 also stops at startup when the branding has no `images` map or
no `slideshow` key, or names an image file that is absent. The branding in
`config/calamares/branding/valeos/` ships `valeos-installer.png` and lists it
in both places; `build/check-iso.sh` fails the ISO when either key or a named
image is missing. The same check requires a text editor (`gnome-text-editor`)
with `text/plain` and `text/x-log` defaults in `/etc/xdg/mimeapps.list`,
`gnome-terminal`, and the deb `gnome-control-center` with its Keyboard panel;
`ibus` and `im-config` give the panel and GNOME Shell the input sources behind
keyboard layouts.

Calamares loads every module named in `/etc/calamares/settings.conf` before
it shows the first page. A sequence entry names an installed module
(`partition`) or a custom instance as `<module>@<id>`
(`shellprocess@valeos-postinstall`). A bare custom id is read as a module
name, and Calamares then opens with "Calamares Initialization Failed"; the
check fails the ISO when a sequence entry or an instance names a module that
is not in the image or a custom instance that is not defined.

NetworkManager manages wired, Wi-Fi and mobile broadband devices. Ubuntu's
default `/usr/lib/NetworkManager/conf.d/10-globally-managed-devices.conf` only
manages Wi-Fi and mobile broadband, which leaves Ethernet unmanaged. The image
overrides it with `/etc/NetworkManager/conf.d/10-globally-managed-devices.conf`
so a wired connection comes up in the live session and on the installed system.

The App Store is available in the live session and in the installed system.
In the live session its helper runs through the live user's passwordless sudo;
on the installed system it uses pkexec, which opens the normal GNOME password
dialog. The store's desktop defaults, launcher and Flatpak packages stay in the
installed system.

Calamares copies `/run/live/rootfs/filesystem.squashfs` with rsync, writes
fstab and crypttab, creates the user, installs GRUB for BIOS or UEFI and runs
`/usr/lib/valeos/post-install.sh`. That script copies the wallpaper set into
the new user's home, removes the live installer entry points and the live
music, restores the real `update-initramfs`, turns off the GDM live autologin
and writes the `display-manager.service` link. Calamares then rebuilds the
initramfs, enables NetworkManager and turns off the live services.

The installer configuration lives in `config/calamares/`. See
`config/installer/README.md` for the module list.

**App Store.** The image carries a native GTK 4 App Store, in the dock and in
the application grid. It installs curated apps from Ubuntu packages (apt) and
from Flatpak (Flathub, plus FlatPark for Helium) through one small root helper,
shows progress and errors, and detects installed apps. Its catalog is
`config/rootfs/usr/share/valeos/store/catalog.json`; the format is described in
`docs/store.md`. The store never opens a terminal for the user.

**First-start welcome window.** On an installed system,
`valeos-welcome.service` starts `/usr/lib/valeos/welcome.sh` at the first
graphical login. The window points to the App Store, the browser dialog and
GNOME Settings, and writes `~/.config/valeos/welcome.conf` when it closes. The
live session skips it through the `boot=live` check, because it has the browser
dialog and the installer launcher instead. `/usr/share/applications/valeos-welcome.desktop`
reopens it from the app grid with `valeos-welcome --force`. See
`docs/welcome.md`.

**First-start browser dialog.** `valeos-browser-setup.service` starts
`/usr/lib/valeos/browser-setup.sh` at the first graphical login of each user.
The launcher exits at once when `~/.config/valeos/browser-setup.conf` exists.
Otherwise `/usr/lib/valeos/valeos-browser-setup.py` opens a full-screen GTK 4
dialog with the browser entries of the App Store catalog. It installs the
chosen browser through the same helper as the App Store, sets it as the
default for web links and pages with `gio mime`, and writes the choice file.
"Set up later" closes the dialog without a choice so it asks again at the next
login. The live user's choice lives in the live overlay; the new installed user
is asked once after installation. Details are in `docs/browser.md`.

**Extras client.** The image stays small. Tools that are not needed on day one
come from GitHub releases through `valeos-extras`, a Python 3 standard-library
command-line client. It verifies the size and sha256 of each download and
installs into the user's own `~/.local/share/valeos/extras/<name>/`. See
extras/README.md and `docs/media.md`.

**Branding.** `branding/` holds `os-release`, the logo source files, the GRUB
theme and the Plymouth theme. The build copies the GRUB theme to the ISO and
the Plymouth theme into the image and its initramfs. `docs/branding/` holds
screenshots of the boot and login screens.
