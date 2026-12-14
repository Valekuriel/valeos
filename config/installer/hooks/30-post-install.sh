#!/bin/bash
# Runs inside the installed system, as root, at the end of a Calamares run.
# Installed as /usr/lib/valeos/post-install.sh.
set -euo pipefail

# 1. Give the new user the whole wallpaper set.
/usr/lib/valeos/copy-wallpapers.sh || true

# 2. Remove the live-installer entry points from the installed system, so the
#    desktop has no installer icon and the dock has no dead entry. The
#    launcher stays in /usr/share/applications as a hidden entry, so the
#    favourite in the desktop defaults resolves to nothing visible.
if [ -f /usr/share/applications/valeos-install.desktop ]; then
	cat > /usr/share/applications/valeos-install.desktop << 'EOF'
[Desktop Entry]
Type=Application
Name=Install ValeOS
Exec=/usr/lib/valeos/install-now
Icon=calamares
Hidden=true
NoDisplay=true
EOF
fi

rm -f /usr/lib/valeos/install-now
rm -f "/etc/skel/Desktop/Install ValeOS.desktop"
rm -f /etc/skel/.config/systemd/user/graphical-session.target.wants/valeos-first-login.service
rm -f /usr/lib/systemd/user/valeos-first-login.service
rm -f /usr/lib/valeos/first-login.sh

# 3. The live music belongs to the live session only.
rm -f /usr/lib/systemd/user/valeos-live-music.service
rm -f /usr/lib/valeos/live-music.sh
rm -f /usr/lib/valeos/start-music.sh
rm -rf /usr/share/valeos/music

# 4. The installed system keeps the wallpapers, the Hanabi defaults and the
#    login wallpaper helper (/usr/lib/valeos/wallpaper.sh), which picks the
#    static background when the video cannot play.

# 5. Passwordless root and the polkit rule are for the live session only.
#    If the installed system kept them, its user would become root without a
#    password.
rm -f /etc/sudoers.d/valeos-live
rm -f /etc/polkit-1/rules.d/49-valeos-live-installer.rules

echo "ValeOS post-install done"
