# Welcome window

The installed system shows a **Welcome to ValeOS** window once at the first
graphical login of a user. It points to the first steps:

- **Open App Store** starts the App Store.
- **Choose Browser** starts the first-start browser dialog again.
- **Open Settings** starts GNOME Settings.
- **Close** writes `~/.config/valeos/welcome.conf` so the window does not show
  again for this user.

The live session skips the window: it has the browser dialog and the
**Install ValeOS** desktop launcher instead.

The app grid has a **Welcome to ValeOS** launcher that reopens the window with
`valeos-welcome --force`.

## Files

| Path | Purpose |
| --- | --- |
| `/usr/lib/valeos/welcome.sh` | launcher; skips the live session and a saved stamp |
| `/usr/lib/valeos/valeos-welcome.py` | the GTK 4 window |
| `/usr/lib/valeos/welcome.sh` at `/usr/bin/valeos-welcome` | command in `PATH` |
| `/usr/lib/systemd/user/valeos-welcome.service` | starts the window at login |
| `/etc/skel/.config/systemd/user/graphical-session.target.wants/valeos-welcome.service` | enables the service for new users |
| `/usr/share/applications/valeos-welcome.desktop` | app grid launcher |
