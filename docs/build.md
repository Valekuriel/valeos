# Building the ValeOS ISO

## What the build host needs

- Ubuntu 24.04 or Debian 12, x86_64, with root (sudo).
- Network access to the Ubuntu archive and to GitHub.
- About 12 GB of free disk space in the workspace.
- About 4 GB of RAM.
- 30 to 60 minutes, depending on the network.

Install the build tools:

```sh
sudo apt update
sudo apt install debootstrap squashfs-tools xorriso grub-common \
    grub-pc-bin grub-efi-amd64-bin dosfstools mtools curl file python3
```

## Build

```sh
cd valeos
./build/build-iso.sh --dry-run    # checks the host, builds nothing
sudo ./build/build-iso.sh
```

Output:

```
build/out/valeos-0.0.32-amd64.iso
build/out/valeos-0.0.16-amd64.iso.sha256
build/out/valeos-0.0.16-amd64.packages.txt   (written by the ISO check)
```

The script prints the ISO size at the end.

## What the script does

1. Checks the host: root, x86_64, tools, free disk space.
2. Runs `debootstrap` with Ubuntu `noble`, variant `minbase`.
3. Writes the Ubuntu apt sources and the pin file that blocks snapd, Ubuntu
   desktop metapackages, Firefox, Thunderbird and the Ubuntu theme.
4. Installs the packages from `config/packages.list` and
   `config/installer/packages.list`, with `--no-install-recommends`.
5. Fails the build if a package pinned in `config/apt/preferences` came in as
   a dependency.
6. Copies `config/rootfs/`, the wallpapers, the music and the branding files
   into the image. That includes the static wallpaper, the installer branding,
   the GDM login background, the Plymouth theme and the GRUB theme on the ISO.
   It also writes `/usr/share/gnome-background-properties/valeos-wallpapers.xml`
   from the copied wallpapers with `build/make-wallpaper-xml.py`.
7. Downloads the Hanabi extension, checks its sha256, builds and installs it.
8. Runs `config/hooks/valeos-branding.chroot`: identity, wallpaper cleanup,
   the Plymouth default theme and no telemetry.
9. Builds the initramfs, cleans the image and writes the zstd squashfs.
10. Writes the BIOS and UEFI GRUB boot images and assembles the ISO.
11. Runs `build/check-iso.sh`, fails the build when the check fails, and prints
    the size.

## Options

| Variable | Default | Use |
| --- | --- | --- |
| `VALEOS_WORK` | `build/work` | work directory |
| `VALEOS_OUT` | `build/out` | output directory |
| `VALEOS_CACHE` | `build/work/cache` | downloads |
| `VALEOS_SUITE` | `noble` | Ubuntu suite |
| `VALEOS_MIRROR` | `http://archive.ubuntu.com/ubuntu` | package mirror |
| `VALEOS_SECURITY_MIRROR` | `http://security.ubuntu.com/ubuntu` | security mirror |
| `VALEOS_MIN_FREE_GB` | `12` | free disk space needed |
| `VALEOS_KEEP_WORK` | `0` | keep the rootfs and ISO trees |
| `VALEOS_SKIP_EXTENSION` | `0` | build without animated wallpapers |

Example with a closer mirror:

```sh
sudo VALEOS_MIRROR=https://mirror.example.net/ubuntu ./build/build-iso.sh
```

## Build on GitHub Actions

The workflow `.github/workflows/build-iso.yml` does the same steps on a clean
`ubuntu-24.04` runner:

1. Free disk space on the runner.
2. Install the build tools.
3. Run `sudo ./build/build-iso.sh`.
4. Run `./build/check-iso.sh` as a normal user. The job fails when the check
   fails.
5. Write the ISO size and the package list to the job summary.
6. Try to upload the ISO, its sha256 and the package list as the artifact
   `valeos-iso`. A failed upload (for example when the ISO is larger than the
   artifact storage of a private repository) does not fail the run and does
   not block a release run.

Start it with Actions, Build ValeOS ISO, Run workflow. It also runs when a tag
that starts with `v` is pushed. A run from a tag also publishes the release
with the ISO and its sha256 attached.

## Check the ISO

```sh
./build/check-iso.sh build/out/valeos-0.0.16-amd64.iso
```

It needs no root and boots nothing. It reads the boot records with `xorriso`,
extracts the kernel, the initrd and the squashfs, and confirms:

- BIOS (El Torito) and UEFI boot records exist,
- a kernel and an initrd are on the ISO,
- the squashfs uses zstd,
- GNOME Shell and the Hanabi extension are inside,
- the Calamares installer, its branding and its launcher are wired,
- the App Store, its catalog, helper and dock launcher are wired,
- the first-start browser dialog, its service, skel link and browser catalog
  entries are wired,
- the GRUB theme, the Plymouth theme, the wallpaper and the GDM background
  are present and complete,
- the wallpaper XML lists every ValeOS wallpaper, every animated wallpaper has
  its poster, and the wallpaper watcher and its user service are wired,
- no stock Ubuntu or GNOME wallpaper XML or image remains, so Settings lists
  only ValeOS wallpapers,
- the extras client, its PATH link and its manifest config are present and
  the client starts,
- NetworkManager is configured to manage Ethernet as well as Wi-Fi, so the
  live session gets a wired network,
- no package pinned in `config/apt/preferences` is installed.

It also writes the exact package list to
`build/out/valeos-0.0.16-amd64.packages.txt`.

## Write the ISO to a USB drive

```sh
sudo dd if=build/out/valeos-0.0.16-amd64.iso of=/dev/sdX bs=4M status=progress oflag=sync
```

Replace `/dev/sdX` with the USB device. This overwrites the whole device.

## Troubleshooting

**`debootstrap` fails with 404 or connection errors.** The mirror is down or
wrong for this suite. Try `VALEOS_MIRROR=http://de.archive.ubuntu.com/ubuntu`.

**`apt-get install` fails with "but it is not going to be installed".** A
package needs one that `config/apt/preferences` blocks. Read the apt output:
it names the package. Either add it to the package list or remove the pin.

**Not enough disk space.** Free space, or move the work directory to another
disk: `VALEOS_WORK=/mnt/bigdisk/valeos-build`.

**The extension download fails.** The build stops. Put the tarball in
`build/work/cache/` with the name the script prints, or set
`VALEOS_SKIP_EXTENSION=1` to build without animated wallpapers.
