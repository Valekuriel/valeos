# App Store

The ValeOS App Store is a native GTK 4 application in the ValeOS palette:
warm dark grays (`#1c1b19`, `#232120`), amber (`#d9a441`), flat and sharp.
It installs curated apps without a terminal, shows progress and errors in the
window, and marks apps that are already installed. Secondary text uses lighter
warm grays (`#9a9286`, `#a39a8d`) so small labels stay readable on the dark
background.

## Files in the image

| Path | What it is |
| --- | --- |
| `/usr/lib/valeos/valeos-store.py` | the GTK 4 store window |
| `/usr/lib/valeos/valeos_store_lib.py` | catalog, installed detection and install helpers (standard library only) |
| `/usr/lib/valeos/valeos-store-helper` | the root helper, run through sudo or pkexec |
| `/usr/share/valeos/store/catalog.json` | the curated app catalog |
| `/usr/share/valeos/store/store.css` | the flat dark/amber stylesheet |
| `/usr/share/applications/valeos-store.desktop` | the launcher "App Store" |
| `/usr/bin/valeos-store` | symlink to the store program |

The App Store is in the dock favourites and in the application grid.

## How installs work

Each catalog entry names one backend:

- `"backend": "apt"` installs an Ubuntu 24.04 package with
  `apt-get update` and `apt-get install -y --no-install-recommends`.
- `"backend": "flatpak"` installs a Flatpak app. `"remote"` is `flathub`
  (default) or `flatpark` for apps that are not on Flathub, such as Helium.
  The helper adds the remote if needed and installs system-wide.

The App Store itself runs as the logged-in user. It runs the helper with
`sudo -n` when the user has passwordless sudo (the live session), and with
`pkexec` otherwise (an installed system, where the normal GNOME password dialog
opens). After a Flatpak install the helper links the exported desktop files and
icons into `/usr/local/share`, so the new app appears in the app grid, in
Settings and as a default-browser choice without a logout.

During an install or remove, the helper prints `valeos-progress: <percent>
<text>` markers. The App Store turns them into a determinate progress bar and
shows the stage with its percent in the status bar. Percent values in the
output of `flatpak` also move the bar. When no percent is known, the bar pulses
as before. Progress markers are kept out of the error log.

## Search and filters

The sidebar has **All apps**, **Popular** (a hand-picked set with at least
one app from each big group), **Available** (not installed), the five
categories and **Installed**. The toolbar has a search field and a source
filter (**All sources**, **Ubuntu packages**, **Flatpak**). The search field
says **Search apps or descriptions...**; search matches the name, description,
category and keywords, and every word must match. `Ctrl+F`
focuses the search field, and `Esc` clears the search; when the search is
empty, it clears active filters, then leaves the field. The
count next to the search field shows how many apps match the current filter
and search. When a search or filter is active, a **Clear filters** button
appears in the toolbar. It resets the search, the source filter and the sidebar
filter to **All apps**. When no app matches, the empty state also shows a
**Show all apps** or **Clear search and filters** button below the message.
When a search finds nothing, a small hint suggests a different word or clearing
the filters. Clearing the filters or pressing `Esc` shows **Search and filters
cleared.** in the status bar. Installed apps are listed first in every view (All
apps, Popular, the categories and search results); **Available** shows only
apps that are not installed. Every card shows the category, the source and the approximate app
size (for example `~450 MB`). The first Flatpak app also downloads a shared
runtime; that is not included in the size.

Installed apps show a **Remove** button next to **Open**. Remove asks for
confirmation, then runs the same helper with `apt-remove` or `flatpak-remove`.
An apt app is purged with `apt-get purge -y`; the helper then runs
`apt-get autoremove -y` and `apt-get clean` to remove unused packages and the
package cache. A Flatpak app is removed with
`flatpak uninstall --system --noninteractive -y`; the helper then removes
unused runtimes with `flatpak uninstall --unused` and deletes dangling desktop
and icon links from `/usr/local/share`.

When an install fails, the error dialog keeps the full output and shows a short
hint first: no network connection, or not enough free disk space (the live
session keeps changes in RAM, so a large Flatpak runtime needs more RAM or an
installed system).

The live session writes to a RAM overlay. The GRUB menu entries pass
`overlay-size=80%` to live-boot, so the overlay can grow to 80% of physical RAM
instead of the default 50%. That gives a first Flatpak runtime room to fit on a
machine with enough RAM. Before a Flatpak install, `valeos-store-helper` asks
`flatpak remote-info` for the download and installed size of the app and its
shared runtime, adds a margin, and compares that with the free space on
`/var/lib/flatpak`. When space is short it stops before the download and names
the size it needs, the free space and the live-session hint. On an installed
system the same check reports disk space instead of RAM.

## Update an installed app

Installed apps have an **Update** button next to **Remove** in their card.
For an app from the Ubuntu package backend it runs `apt-update <package>`:
it refreshes the package lists, asks apt to upgrade only that package, and
reports either the new version or that the package is already up to date.
For a Flatpak app it runs `flatpak-update <app-id>`: it updates only that
app, refreshes the desktop entries, and reports the update or that the app
is already up to date.

## Install queue

While an install is running, the **Install** button of other apps stays
active. Pressing it adds the app to the queue and changes the button to
**Queued**. When the current install ends, the store starts the next queued
app by itself. Only installs use the queue; **Update**, **Remove** and
**Open** wait until the current install is done.

The bottom of the sidebar shows **List refreshed: HH:MM**. It is set when the
store opens and updates whenever the refresh button in the header is pressed,
or `Ctrl+R` is pressed,
or an install, update or remove finishes. The header refresh button also
reloads the installed app list and shows the time in the status line.

## Right-click menu

Right-click an app card for a menu. An installed app offers **Open**,
**Update** and **Remove**. An app that is not installed offers **Install**, or
**Queue install** while another install is running. A left click still starts
the default action.

## Catalog format

`catalog.json` has `schema: 1`, a list of `categories` (`id`, `name`) and a
list of `apps`. An app has:

| Field | Meaning |
| --- | --- |
| `id` | short unique id, lowercase letters, digits, `.`, `_`, `-` |
| `name` | display name |
| `description` | one line, at most 160 characters |
| `category` | one of the category ids |
| `backend` | `apt` or `flatpak` |
| `package` | apt package name or Flatpak app id |
| `remote` | Flatpak remote, `flathub` or `flatpark` (optional, default `flathub`) |
| `icon` | icon theme name; the store falls back to a package icon |
| `run` | command list that starts the app (optional; Flatpak defaults to `flatpak run`) |
| `desktop` | desktop file id, used to make a browser the default (optional) |
| `browser` | `true` makes the app a choice in the first-start browser dialog |
| `popular` | `true` lists the app under **Popular** (optional) |
| `size` | approximate app size, for example `450 MB` or `1.2 GB` (optional; shown with `~`) |
| `keywords` | search words (optional) |

`valeos_store_lib.validate_catalog` checks the whole file. The build check
`build/check-iso.d/80-store.sh` runs it inside the ISO check and also requires
that every category has an app, that browsers and Helium are present, and that
both backends are used.

Add or change an app by editing `catalog.json`. No code change is needed for a
new entry that follows the format.
