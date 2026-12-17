# ValeOS

ValeOS is a small Linux distribution for one person. It is built from Ubuntu
24.04 LTS packages, with a plain GNOME desktop and the Calamares installer.

Public name: **Valekuriel**. Hostname: `valeos`. Version: `0.0.37`.

## Build

On a Linux machine with sudo:

```sh
sudo ./build/build-iso.sh
```

The result is `build/out/valeos-0.0.37-amd64.iso`, with its sha256 file and the
exact package list next to it. The build runs `build/check-iso.sh`, fails when
the check fails, and prints the ISO size when it finishes.

Check the build host first, without root:

```sh
./build/build-iso.sh --dry-run
```

The build host needs Ubuntu 24.04 or Debian 12, root, network access and about
12 GB of free disk. See [docs/build.md](docs/build.md) for the tools to install.

## Build on GitHub Actions

`.github/workflows/build-iso.yml` builds the ISO on a clean `ubuntu-24.04`
runner, checks it with `build/check-iso.sh`, fails the job if the check fails,
and tries to upload the ISO as a build artifact. An artifact upload failure
does not fail the run and does not block a release. It runs on manual start
(`workflow_dispatch`) and on a `v*` tag push. A run from a tag also publishes
the release with the ISO and its sha256 attached.

## What is in the image

- Ubuntu 24.04 LTS package base, built with `debootstrap`. It is not a remaster
  of the Ubuntu ISO, so no Ubuntu app comes along by accident.
- GNOME, minimal: no Firefox, no Thunderbird, no Snap store, no Ubuntu
  metapackages, no Ubuntu theme. Snaps are off.
- A **ValeOS App Store** in the dock: a GTK 4 app in the dark warm-gray and
  amber palette that installs curated apps from Ubuntu packages and Flatpak
  (Flathub and FlatPark) with progress, errors, search, a **Popular** filter and categories.
- A **first-start welcome window** on the installed system: it points to the App Store, the browser dialog and Settings.
- A **first-start browser dialog** in the same palette: on the first login of
  each user it offers Brave, Chrome, Zen, Helium, Firefox and more, installs the
  choice, makes it the default browser and saves the choice. A **Choose
  Browser** launcher in the app grid reopens the dialog later.
- A live session that logs in by itself, with an **Install ValeOS** launcher on
  the desktop and in the dock. Changes live in RAM; the writable overlay uses up
  to 80% of physical RAM, so Flatpak runtimes have room on a machine with
  enough RAM.
- The Calamares installer: automatic and manual partitioning, optional LUKS,
  locale, keyboard, user creation and GRUB for BIOS and UEFI.
- A ValeOS wallpaper set in dark warm gray and amber: seven stills (including
  three SFW furry/femboy character pieces) and two animated wallpapers, all
  own artwork generated for ValeOS. The stock Ubuntu/GNOME wallpapers are
  removed, so GNOME Settings only shows ValeOS wallpapers (and the user's own
  pictures).
- ValeOS wallpapers in GNOME Settings: still images and animated wallpapers,
  listed through `/usr/share/gnome-background-properties/valeos-wallpapers.xml`.
  A user service watches the selected picture: an animated wallpaper starts the
  Hanabi video, a still image turns Hanabi off. `valeos-set-wallpaper` changes
  an animated wallpaper without logout.
- The `valeos-extras` command-line client: it reads an extras manifest,
  downloads the chosen binary or AppImage into the user's home and verifies
  size and sha256. The ISO bundles a local manifest and the small
  `valeos-system-info` extra, so `valeos-extras list` works without a public
  release or `--manifest`.
- GRUB for UEFI and BIOS boot, with the ValeOS GRUB theme.
- zstd squashfs, no telemetry.

## Repository layout

| Path | What it holds |
| --- | --- |
| `.github/workflows/` | ISO build and release feed jobs on GitHub Actions |
| `build/` | build and ISO check scripts |
| `config/packages.list` | the base package list |
| `config/installer/packages.list` | packages the installer needs |
| `config/calamares/` | Calamares settings, modules and branding |
| `config/apt/` | packages that must never be installed |
| `config/rootfs/` | files copied into the image |
| `config/boot/` | GRUB menu files |
| `config/hooks/` | scripts run inside the image |
| `config/extensions/` | Hanabi extension source pin and checksum |
| `config/installer/` | installer hooks and notes |
| `branding/` | `os-release`, logo, GRUB and Plymouth themes |
| `wallpapers/` | static wallpapers, animated wallpapers and their posters |
| `music/` | audio for the live session |
| `extras/` | the extras client manifest format and rules |
| `release/` | release feed builder and current feed |
| `site/` | static website source |
| `docs/` | build, architecture, decisions, media, update and branding notes |

## Documentation

- [docs/build.md](docs/build.md) - build the ISO, locally or on GitHub Actions
- [docs/architecture.md](docs/architecture.md) - how the image is put together
- [docs/decisions.md](docs/decisions.md) - why each choice was made
- [docs/store.md](docs/store.md) - the App Store, its catalog and install paths
- [docs/welcome.md](docs/welcome.md) - the first-start welcome window
- [docs/browser.md](docs/browser.md) - the first-start browser dialog
- [docs/media.md](docs/media.md) - wallpapers, music and the extras client
- [docs/update.md](docs/update.md) - release feed and the update checker
- [docs/branding/README.md](docs/branding/README.md) - branding screenshots

## State

Version 0.0.37 builds a bootable live ISO with plain GNOME, the Calamares
installer, the App Store, the first-start browser dialog and a working
wallpaper picker in GNOME Settings. The ISO check writes command output to
temp files before it greps, so it cannot fail with SIGPIPE under `pipefail`. A real ISO build still needs a machine with root
and enough disk:
see [docs/build.md](docs/build.md).

## Licence

MIT, published by Valekuriel. See [LICENCE](LICENCE). Packages inside the image
keep their own licences.
