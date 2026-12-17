# First-start browser dialog

The first graphical login of each user opens a full-screen dialog in the ValeOS
palette (warm dark grays, amber, flat, sharp). It asks which browser the user
wants and offers the browser entries from the App Store catalog:

- **Brave**, **Google Chrome**, **Zen Browser**, **Helium**, **Firefox**,
  **Chromium**, **Vivaldi** and **GNOME Web** (an Ubuntu package).

A click selects a card. **Install and continue** installs the chosen browser
through the App Store helper (apt for GNOME Web, Flatpak from Flathub for the
others, FlatPark for Helium), shows the live progress and errors in the window,
then makes the browser the default for `http`, `https`, `text/html` and
`application/xhtml+xml` with `gio mime`. The desktop file is checked after the
change. On success the choice is stored in
`~/.config/valeos/browser-setup.conf`; the dialog is not shown again for that
user.

**Set up later** closes the dialog without saving a choice, so the user is asked
again at the next login. If an install fails, the error page shows a short hint
(no network connection or not enough free disk space), the output tail, and
**Back** and **Try again**.

## Files

| Path | What it is |
| --- | --- |
| `/usr/lib/valeos/valeos-browser-setup.py` | the full-screen GTK 4 dialog |
| `/usr/lib/valeos/browser-setup.sh` | launcher that checks the saved choice |
| `/usr/lib/systemd/user/valeos-browser-setup.service` | user service started after the graphical session |
| `/etc/skel/.config/systemd/user/graphical-session.target.wants/valeos-browser-setup.service` | enables the service for new users, including the live user |
| `/usr/bin/valeos-browser-setup` | symlink to the launcher |
| `/usr/share/applications/valeos-browser-setup.desktop` | **Choose Browser** launcher in the app grid |

The dialog works in the live session and in the installed system. The live
user's saved choice lives in the live overlay and does not carry over to an
installed system, so the new user is asked once more after installation.

## Choosing a browser again

Open **Choose Browser** in the app grid, or run:

```sh
valeos-browser-setup --force
```

The flag ignores the saved choice for this run. The choice is saved again when
the new browser is set as default.
