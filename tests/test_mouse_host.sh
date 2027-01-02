#!/bin/bash
# Build and run the host-side mouse test. Sends real pointer events through
# the LVGL input callback (move, click, double click, drag, wheel) and checks
# notes, window geometry, focus, Files, Settings, dialogs, context menus,
# the start menu, the taskbar, the Updates window and the installer privacy
# page. Modes: 1 notes, 2 geometry, 3 Files, 4 Settings, 5 start/context
# menus/taskbar/dialogs, 6 Updates with a local HTTP feed (no internet),
# 7 boot slot switch/fallback, 9 update packages with the local package feed,
# 10 local store in Settings (configurable source, signed test packages).
# Needs build/lvgl, build/liblvgl.a and build/fonts from a previous userland
# build, like tests/bench_host.sh.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
VERSION=$(tr -d '\n' < VERSION)
gcc -O2 -Wall -Wextra -Werror -U_FORTIFY_SOURCE -DLV_CONF_INCLUDE_SIMPLE \
  -DVALEOS_BENCH -DVALEOS_VERSION="\"$VERSION\"" \
  -Ibuild/lvgl -Isrc tests/host_ui_mouse.c src/ui_logic.c src/ui_logic_files.c src/ui_update.c src/ui_boot.c src/ui_pkg.c src/ui_pkg_sig.c src/ui_store.c \
  build/fonts/valeos_font_*.c build/liblvgl.a -lm \
  -Wl,--wrap=open -Wl,--wrap=ioctl -Wl,--wrap=mmap -Wl,--wrap=munmap \
  -Wl,--wrap=usleep -Wl,--wrap=poll \
  -o out/host_ui_mouse
rm -rf /tmp/pf/notizen /tmp/pf/files /tmp/pf/keys
mkdir -p /tmp/pf/notizen /tmp/pf/files/Ordner /tmp/pf/keys out
# Ephemeral test signing key; the host shell verifies with the matching public key.
openssl genpkey -algorithm ED25519 -out /tmp/pf/keys/test-sign.key
openssl pkey -in /tmp/pf/keys/test-sign.key -pubout -out /tmp/pf/keys/test-sign.pub
export VALEOS_PKG_SIGNING_KEY=/tmp/pf/keys/test-sign.key
export VALEOS_PKG_PUBKEY=/tmp/pf/keys/test-sign.pub
printf 'Brot\nMilch\n' > /tmp/pf/notizen/Arbeit.txt
printf 'Rezept\n' > /tmp/pf/files/Ordner/Rezept.txt
for i in $(seq -w 1 30); do echo "Datei $i" > "/tmp/pf/files/f$i.txt"; done
rm -f /tmp/valeos-settings.conf
export VALEOS_NOTES_DIR=/tmp/pf/notizen
export VALEOS_FILES_HOME=/tmp/pf/files
timeout 90 ./out/host_ui_mouse 1
timeout 30 ./out/host_ui_mouse 2
rm -f /tmp/valeos-settings.conf
timeout 60 ./out/host_ui_mouse 3
rm -f /tmp/valeos-settings.conf
# Mode 4 also drives Settings > Netzwerk against the fake network helper.
rm -rf /tmp/pf/net
mkdir -p /tmp/pf/net
printf 'Heimnetz\nBuro\n' > /tmp/pf/net/saved
printf '1\n' > /tmp/pf/net/wifi_enabled
VALEOS_NET_SCRIPT="$ROOT/tests/fake_network.sh" VALEOS_FAKE_NET_DIR=/tmp/pf/net VALEOS_FAKE_NET_DELAY=0.3 \
  timeout 60 ./out/host_ui_mouse 4
rm -f /tmp/valeos-settings.conf
rm -rf /tmp/pf/net
timeout 90 ./out/host_ui_mouse 5
# Mode 6: Updates against the local test feed (no internet access).
rm -rf /tmp/pf/update
mkdir -p /tmp/pf/update/data
rm -f /tmp/pf/update/state /tmp/pf/update/port /tmp/valeos-settings.conf
python3 tests/update_feed_server.py /tmp/pf/update/data /tmp/pf/update/port >/tmp/pf/update/server.log 2>&1 &
SRV=$!
trap 'kill "$SRV" 2>/dev/null || true' EXIT
for i in $(seq 1 100); do [ -s /tmp/pf/update/port ] && break; sleep 0.05; done
PORT=$(cat /tmp/pf/update/port)
# The test drives the opt-in switch itself: start with the check switched off.
printf 'update_check=0\n' > /tmp/valeos-settings.conf
VALEOS_UPDATE_STATE=/tmp/pf/update/state \
VALEOS_UPDATE_DIR=/tmp/pf/update/data \
VALEOS_BOOT_DIR=/tmp/pf/update/boot \
VALEOS_BOOT_GRUB=/tmp/pf/update/grub-valeos.cfg \
VALEOS_UPDATE_FEED="http://127.0.0.1:$PORT/releases.json" \
  timeout 120 ./out/host_ui_mouse 6
kill "$SRV" 2>/dev/null || true
wait "$SRV" 2>/dev/null || true
trap - EXIT

rm -f /tmp/valeos-settings.conf
rm -f /tmp/pf/update/state
# Mode 7: boot slot switch, start marker, automatic and manual fallback.
rm -rf /tmp/pf/boot
mkdir -p /tmp/pf/boot/data
rm -f /tmp/valeos-settings.conf
VALEOS_UPDATE_STATE=/tmp/pf/boot/state \
VALEOS_UPDATE_DIR=/tmp/pf/boot/data \
VALEOS_BOOT_DIR=/tmp/pf/boot/boot \
VALEOS_BOOT_GRUB=/tmp/pf/boot/grub-valeos.cfg \
VALEOS_BOOT_ROOT=test-root-uuid \
  timeout 90 ./out/host_ui_mouse 7
rm -f /tmp/valeos-settings.conf
rm -rf /tmp/pf/boot

# Mode 9: update packages against the local package feed (no internet access).
rm -rf /tmp/pf/pkg
mkdir -p /tmp/pf/pkg
mkdir -p /tmp/pf/pkg/feed /tmp/pf/pkg/update/data /tmp/pf/pkg/root/usr/bin \
  /tmp/pf/pkg/root/usr/sbin /tmp/pf/pkg/root/usr/lib/valeos \
  /tmp/pf/pkg/root/usr/share/valeos/qol /tmp/pf/pkg/root/usr/share/valeos/performance \
  /tmp/pf/pkg/root/boot
for b in valeos-shell valeos-boot valeosctl valeos-passwd; do
  printf 'harness-old-%s\n' "$b" > "/tmp/pf/pkg/root/usr/bin/$b"
done
printf 'harness-old-valeosd\n' > /tmp/pf/pkg/root/usr/sbin/valeosd
printf 'harness-old-helper\n' > /tmp/pf/pkg/root/usr/lib/valeos/helper.sh
printf 'old policy\n' > /tmp/pf/pkg/root/usr/lib/valeos/security-policy.conf
printf 'old tips from iso\n' > /tmp/pf/pkg/root/usr/share/valeos/qol/tips.txt
printf 'old profile\n' > /tmp/pf/pkg/root/usr/share/valeos/performance/profile.conf
printf 'harness-old-kernel\n' > /tmp/pf/pkg/root/boot/vmlinuz-lts
printf 'harness-old-initramfs\n' > /tmp/pf/pkg/root/boot/initramfs.img
# User data and settings must survive every package install (0.1.0-beta.19).
mkdir -p /tmp/pf/pkg/root/etc/valeos /tmp/pf/pkg/root/home/valeos
printf 'theme=1\nupdate_check=0\n' > /tmp/pf/pkg/root/etc/valeos/settings.conf
printf 'important user data\n' > /tmp/pf/pkg/root/home/valeos/update-test.txt
rm -f /tmp/valeos-settings.conf /tmp/pf/pkg/update/state /tmp/pf/pkg/update/port \
  /tmp/pf/pkg/update/data/packages.conf /tmp/pf/pkg/daemon.log /tmp/pf/pkg/daemon.sock
# Fake valeosd socket: records RELOAD and answers OK, so the host run proves
# the shell notifies the daemon after a live package install.
python3 - /tmp/pf/pkg/daemon.sock /tmp/pf/pkg/daemon.log <<'PY' &
import socket, sys, os
path, log = sys.argv[1], sys.argv[2]
try: os.unlink(path)
except OSError: pass
s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
s.bind(path); s.listen(4)
while True:
    c, _ = s.accept()
    d = c.recv(128)
    with open(log, "a") as f: f.write(d.decode("utf-8", "replace"))
    c.sendall(b"OK|reload password_min_length=4\n")
    c.close()
PY
DAEMON=$!
python3 tests/update_feed_server.py /tmp/pf/pkg/feed /tmp/pf/pkg/update/port >/tmp/pf/pkg/feed/server.log 2>&1 &
SRV=$!
trap 'kill "$SRV" "$DAEMON" 2>/dev/null || true' EXIT
for i in $(seq 1 200); do [ -s /tmp/pf/pkg/update/port ] && [ -S /tmp/pf/pkg/daemon.sock ] && break; sleep 0.05; done
PORT=$(cat /tmp/pf/pkg/update/port)
# Keep the package feed deterministic: only a click starts the check.
printf 'update_check=0\n' > /tmp/valeos-settings.conf
VALEOS_UPDATE_STATE=/tmp/pf/pkg/update/state \
VALEOS_UPDATE_DIR=/tmp/pf/pkg/update/data \
VALEOS_BOOT_DIR=/tmp/pf/pkg/update/boot \
VALEOS_BOOT_GRUB=/tmp/pf/pkg/update/grub-valeos.cfg \
VALEOS_SYSROOT=/tmp/pf/pkg/root \
VALEOS_SECURITY_POLICY=/tmp/pf/pkg/root/usr/lib/valeos/security-policy.conf \
VALEOS_DAEMON_SOCK=/tmp/pf/pkg/daemon.sock \
VALEOS_PKG_STATE=/tmp/pf/pkg/update/data/packages.conf \
VALEOS_UPDATE_FEED="http://127.0.0.1:$PORT/packages.json" \
  timeout 150 ./out/host_ui_mouse 9
kill "$SRV" "$DAEMON" 2>/dev/null || true
wait "$SRV" 2>/dev/null || true
trap - EXIT
grep -q "RELOAD" /tmp/pf/pkg/daemon.log || { echo "FAIL: daemon did not receive RELOAD"; exit 1; }

# Mode 10: local store in Settings with a configurable local source.
rm -rf /tmp/pf/store
mkdir -p /tmp/pf/store/root /tmp/pf/store/feed /tmp/pf/store/updates /tmp/pf/store/state \
  /tmp/pf/store/root/home/valeos/.local/share/valeos/apps/basis
bash tools/build-store-packages.sh /tmp/pf/store/feed /tmp/pf/keys/test-sign.key 0.1.0-beta.14 \
  >/tmp/pf/store/build.log
bash tools/build-store-packages.sh /tmp/pf/store/updates /tmp/pf/keys/test-sign.key 0.1.0-beta.14 "" updates \
  >>/tmp/pf/store/build.log
cp -r /tmp/pf/store/feed /tmp/pf/store/broken-later
printf 'home data\n' > /tmp/pf/store/root/home/valeos/.local/share/valeos/apps/basis/user.txt
printf '# ValeOS store sources\nsource=/tmp/pf/store/feed\nsource=/tmp/pf/store/broken\n' > /tmp/pf/store/config
unset VALEOS_STORE_SOURCE
rm -f /tmp/valeos-settings.conf
VALEOS_STORE_CONFIG=/tmp/pf/store/config \
VALEOS_STORE_DIR=/tmp/pf/store/state \
VALEOS_STORE_SYSROOT=/tmp/pf/store/root \
VALEOS_STORE_PUBKEY=/tmp/pf/keys/test-sign.pub \
  timeout 120 ./out/host_ui_mouse 10
unset VALEOS_PKG_SIGNING_KEY VALEOS_PKG_PUBKEY
rm -f /tmp/valeos-settings.conf

# Mode 11 (0.1.0-beta.19): start menu arrangement, settings search, password
# removal, taskbar symbols/auto-hide, start search over files.
rm -f /tmp/valeos-settings.conf /tmp/pf/start.conf /tmp/pf/login.conf
VALEOS_START_CONFIG=/tmp/pf/start.conf \
VALEOS_LOGIN_CONF=/tmp/pf/login.conf \
VALEOS_FILES_HOME=/tmp/pf/files \
VALEOS_NOTES_DIR=/tmp/pf/notizen \
  timeout 90 ./out/host_ui_mouse 11
rm -f /tmp/valeos-settings.conf /tmp/pf/start.conf /tmp/pf/login.conf

# Mode 12 (0.1.0-beta.21): quick panel shortcuts, calendar month navigation,
# taskbar customise entry, screenshot via Print, notes close prompt and the
# text editor in the Files viewer.
rm -rf /tmp/pf/shots /tmp/pf/net
mkdir -p /tmp/pf/shots /tmp/pf/net
printf 'Heimnetz\nBuro\n' > /tmp/pf/net/saved
printf '1\n' > /tmp/pf/net/wifi_enabled
rm -f /tmp/valeos-settings.conf /tmp/pf/start2.conf /tmp/pf/login2.conf
VALEOS_SHOT_DIR=/tmp/pf/shots \
VALEOS_START_CONFIG=/tmp/pf/start2.conf \
VALEOS_LOGIN_CONF=/tmp/pf/login2.conf \
VALEOS_FILES_HOME=/tmp/pf/files \
VALEOS_NOTES_DIR=/tmp/pf/notizen \
VALEOS_NET_SCRIPT="$ROOT/tests/fake_network.sh" VALEOS_FAKE_NET_DIR=/tmp/pf/net VALEOS_FAKE_NET_DELAY=0.1 \
  timeout 120 ./out/host_ui_mouse 12
rm -f /tmp/valeos-settings.conf /tmp/pf/start2.conf /tmp/pf/login2.conf
rm -rf /tmp/pf/shots /tmp/pf/net

# Mode 13 (0.1.0-beta.22): calculator in the start search, text clipboard
# (Ctrl+C/X/V, password fields skipped, Files path copy).
rm -f /tmp/valeos-settings.conf /tmp/pf/start3.conf /tmp/pf/login3.conf
VALEOS_START_CONFIG=/tmp/pf/start3.conf \
VALEOS_LOGIN_CONF=/tmp/pf/login3.conf \
VALEOS_FILES_HOME=/tmp/pf/files \
VALEOS_NOTES_DIR=/tmp/pf/notizen \
  timeout 90 ./out/host_ui_mouse 13
rm -f /tmp/valeos-settings.conf /tmp/pf/start3.conf /tmp/pf/login3.conf

# Mode 14 (0.1.0-beta.23): Files new empty file (suggested name, Enter,
# existing name refused, context menu) and Notes title search (filter,
# umlaut folding, Enter opens first hit, Ctrl+F, no-hits message).
rm -rf /tmp/pf/files23 /tmp/pf/notizen23
mkdir -p /tmp/pf/files23 /tmp/pf/notizen23
printf 'alt\n' > "/tmp/pf/files23/Neue Datei.txt"
printf 'Brot\n' > /tmp/pf/notizen23/Arbeit.txt
printf 'Liste\n' > /tmp/pf/notizen23/Einkauf.txt
printf 'Für dich\n' > "/tmp/pf/notizen23/Für dich.txt"
printf 'Meer\n' > /tmp/pf/notizen23/Urlaub.txt
rm -f /tmp/valeos-settings.conf /tmp/pf/start4.conf /tmp/pf/login4.conf
VALEOS_START_CONFIG=/tmp/pf/start4.conf \
VALEOS_LOGIN_CONF=/tmp/pf/login4.conf \
VALEOS_FILES_HOME=/tmp/pf/files23 \
VALEOS_NOTES_DIR=/tmp/pf/notizen23 \
  timeout 120 ./out/host_ui_mouse 14
rm -f /tmp/valeos-settings.conf /tmp/pf/start4.conf /tmp/pf/login4.conf
rm -rf /tmp/pf/files23 /tmp/pf/notizen23
