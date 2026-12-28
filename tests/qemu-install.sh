#!/bin/bash
# QEMU headless end-to-end test: boot live ISO, exercise the desktop shell
# (start menu, search, drag, minimize, restore, close, reopen), delete a data
# partition through the installer window, install ValeOS, then boot the
# installed system without the ISO.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
MODE="${1:-bios}"
V=$(tr -d '\n' < VERSION)
ISO="out/valeos-$V-amd64.iso"
D="out/e2e-$MODE"
export VALEOS_QMP="$D/qmp.sock"
export VALEOS_QMP_DEVICE="vga0"
rm -rf "$D" && mkdir -p "$D"
truncate -s 20G "$D/target.img"
if [ "$MODE" = uefi ]; then
  parted -s "$D/target.img" mklabel gpt mkpart data ext4 1MiB 100%
  mkfs.ext4 -q -F -E offset=1048576 "$D/target.img" 19G
else
  parted -s "$D/target.img" mklabel msdos mkpart primary ext4 1MiB 100%
  mkfs.ext4 -q -F -E offset=1048576 "$D/target.img" 19G
fi
FWARGS=()
if [ "$MODE" = uefi ]; then
  cp /usr/share/OVMF/OVMF_VARS_4M.fd "$D/OVMF_VARS.fd" 2>/dev/null || cp /usr/share/OVMF/OVMF_VARS.fd "$D/OVMF_VARS.fd"
  FW=/usr/share/OVMF/OVMF_CODE_4M.fd; [ -f "$FW" ] || FW=/usr/share/OVMF/OVMF_CODE.fd
  FWARGS=(-drive "if=pflash,format=raw,readonly=on,file=$FW" -drive "if=pflash,format=raw,file=$D/OVMF_VARS.fd")
fi
DISP=(-vga none -device VGA,id=vga0)
if [ "$MODE" = uefi ]; then DISP=(-vga none -device bochs-display,id=vga0); fi
start_vm() {
  local extra=(-boot c)
  [ "$1" = live ] && extra=(-cdrom "$ISO" -boot d)
  rm -f "$D/qmp.sock"
  # Display: BIOS boots on std VGA; UEFI uses bochs-display, the legacy-free
  # linear-framebuffer variant of std VGA. Both are driven by Linux' bochs-drm
  # (and by OVMF's QemuVideoDxe through the bochs dispi interface), so the
  # guest sees the same 1280x800 bochs-drmdrmfb. With std VGA or virtio-vga
  # under OVMF, QEMU 8.2's screendump keeps returning the stale GRUB frame even
  # though the shell renders, so the test saw a frozen screen and reported
  # lost clicks. bochs-display has no legacy VGA surface; QEMU dumps the
  # current linear framebuffer.
  qemu-system-x86_64 -accel tcg,thread=multi -m 2048 -smp 2 "${DISP[@]}" -usb -device usb-tablet,id=tablet0,display=vga0 -drive file="$D/target.img",if=virtio,format=raw "${extra[@]}" -display none -qmp unix:"$D/qmp.sock",server=on,wait=off -serial file:"$2" "${FWARGS[@]}" >"$D/qemu-$1.out" 2>&1 &
  QPID=$!
}
wait_shell() {
  local n=$(( $2 / 2 ))
  for i in $(seq 1 "$n"); do
    if grep -q "valeos: starting shell" "$1" 2>/dev/null; then return 0; fi
    if ! kill -0 $QPID 2>/dev/null; then echo "QEMU exited early"; return 1; fi
    sleep 2
  done
  return 1
}
stop_vm() { kill $QPID 2>/dev/null || true; wait $QPID 2>/dev/null || true; }
fail_if_same() { if ! python3 tests/qemu_actions.py changed "$1" "$2"; then echo "CLICK NOT REGISTERED: $3"; exit 1; fi; }
fail_if_changed() { if python3 tests/qemu_actions.py changed "$1" "$2"; then echo "UNEXPECTED CHANGE: $3"; exit 1; fi; }
# Lock/login message box region (560x44 at W/2-280, H/2+36): text changes are
# smaller than the full-screen threshold, so compare the box on its own.
msg_changed() { if ! python3 tests/qemu_actions.py region_changed "$1" "$2" 360 436 920 480 40; then echo "MESSAGE NOT SHOWN: $3"; exit 1; fi; }
# Region comparison: at least min_px pixels must change (or must not change).
region_changed() { if ! python3 tests/qemu_actions.py region_changed "$1" "$2" "$3" "$4" "$5" "$6" "$7"; then echo "NO CHANGE IN REGION: $8"; exit 1; fi; }
region_static() { if python3 tests/qemu_actions.py region_changed "$1" "$2" "$3" "$4" "$5" "$6" "$7"; then echo "UNEXPECTED CHANGE IN REGION: $8"; exit 1; fi; }
wait_login() {
  local n=$(( $2 / 2 ))
  for i in $(seq 1 "$n"); do
    if grep -q "valeos: login required" "$1" 2>/dev/null; then return 0; fi
    if ! kill -0 $QPID 2>/dev/null; then echo "QEMU exited early"; return 1; fi
    sleep 2
  done
  return 1
}
echo "== [$MODE] live boot =="
start_vm live "$D/live-serial.log"
sleep 2
if ! wait_shell "$D/live-serial.log" 300; then echo "LIVE BOOT FAILED"; tail -80 "$D/live-serial.log"; cat "$D/qemu-live.out"; exit 1; fi
# Boot -> login screen (live default password "valeos") -> wrong password -> right password -> UI.
if ! wait_login "$D/live-serial.log" 90; then echo "LIVE LOGIN SCREEN MISSING"; tail -80 "$D/live-serial.log"; cat "$D/qemu-live.out"; exit 1; fi
sleep 2
python3 tests/qemu_actions.py capture "$D/00-login.png" || exit 1
python3 tests/qemu_actions.py type falsch; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/00b-login-wrong.png"
fail_if_same "$D/00-login.png" "$D/00b-login-wrong.png" "wrong live password message"
if grep -q "valeos: login ok" "$D/live-serial.log"; then echo "WRONG LIVE PASSWORD UNLOCKED"; exit 1; fi
python3 tests/qemu_actions.py type valeos; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/00c-login-ok.png" || exit 1
fail_if_same "$D/00b-login-wrong.png" "$D/00c-login-ok.png" "live login unlock"
if ! grep -q "valeos: login ok" "$D/live-serial.log"; then echo "LIVE LOGIN NOT CONFIRMED ON SERIAL"; exit 1; fi
sleep 6
python3 tests/qemu_actions.py capture "$D/01-startmenu.png" || exit 1

# ---- 0.5.0 search: apps and settings pages, Enter opens the first hit ----
# "netzwerk" -> result list instead of tiles; Enter opens the network window.
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type netzwerk; sleep 1
python3 tests/qemu_actions.py capture "$D/01b-search-netzwerk.png"
fail_if_same "$D/01-startmenu.png" "$D/01b-search-netzwerk.png" "search results for netzwerk"
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/01c-net-window.png"
fail_if_same "$D/01b-search-netzwerk.png" "$D/01c-net-window.png" "Enter starts first hit (Netzwerk)"
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/01d-net-closed.png"
fail_if_same "$D/01c-net-window.png" "$D/01d-net-closed.png" "network window close"
# "hintergrund" -> apps and settings pages; Down moves the selection to the
# next hit ("Ton"); Enter opens Settings with the section toast.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py capture "$D/01e-start-again.png"
fail_if_same "$D/01d-net-closed.png" "$D/01e-start-again.png" "start menu after closing app"
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type hintergrund; sleep 1
python3 tests/qemu_actions.py capture "$D/01f-search-hintergrund.png"
fail_if_same "$D/01e-start-again.png" "$D/01f-search-hintergrund.png" "search results for hintergrund"
python3 tests/qemu_actions.py key down; sleep 1
python3 tests/qemu_actions.py capture "$D/01g-search-selected.png"
fail_if_same "$D/01f-search-hintergrund.png" "$D/01g-search-selected.png" "arrow key moves search selection"
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/01h-settings-section.png"
fail_if_same "$D/01g-search-selected.png" "$D/01h-settings-section.png" "Enter opens selected settings page"
python3 tests/qemu_actions.py click 87 91; sleep 2
# Back to the start menu for the installer flow.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py capture "$D/01i-start-for-install.png"
fail_if_same "$D/01h-settings-section.png" "$D/01i-start-for-install.png" "start menu reopen"

# Open installer from the start-menu tile: window appears, menu closes.
python3 tests/qemu_actions.py click 136 238; sleep 3
python3 tests/qemu_actions.py capture "$D/02-disks.png"
fail_if_same "$D/01-startmenu.png" "$D/02-disks.png" "install tile"

# Drag the window by its title bar (+40, +20): new origin (104, 90).
python3 tests/qemu_actions.py drag 700 92 740 112; sleep 1
python3 tests/qemu_actions.py capture "$D/03-dragged.png"
fail_if_same "$D/02-disks.png" "$D/03-dragged.png" "window drag"

# Minimize at the moved position: window disappears, taskbar stays.
python3 tests/qemu_actions.py click 155 111; sleep 2
python3 tests/qemu_actions.py capture "$D/04-minimized.png"
fail_if_same "$D/03-dragged.png" "$D/04-minimized.png" "minimize button"

# Restore from taskbar.
python3 tests/qemu_actions.py click 196 776; sleep 2
python3 tests/qemu_actions.py capture "$D/05-restored.png"
fail_if_same "$D/04-minimized.png" "$D/05-restored.png" "taskbar restore"

# Close and reopen the start menu with the Start button.
python3 tests/qemu_actions.py click 127 111; sleep 2
python3 tests/qemu_actions.py capture "$D/06-closed.png"
fail_if_same "$D/05-restored.png" "$D/06-closed.png" "close button"
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py capture "$D/07-start-again.png"
fail_if_same "$D/06-closed.png" "$D/07-start-again.png" "start button"

# Settings: clock format, background tone, wallpaper pattern, accent colour,
# custom RGB step; restore defaults; close.
python3 tests/qemu_actions.py click 376 338; sleep 2
python3 tests/qemu_actions.py capture "$D/07b-settings.png"
fail_if_same "$D/07-start-again.png" "$D/07b-settings.png" "settings tile"
python3 tests/qemu_actions.py click 364 364; sleep 1
python3 tests/qemu_actions.py capture "$D/07c-settings12.png"
fail_if_same "$D/07b-settings.png" "$D/07c-settings12.png" "clock format 12h"
python3 tests/qemu_actions.py click 176 364; sleep 1
python3 tests/qemu_actions.py click 552 212; sleep 1
python3 tests/qemu_actions.py capture "$D/07d-theme-warm.png"
fail_if_same "$D/07c-settings12.png" "$D/07d-theme-warm.png" "background tone warm"
python3 tests/qemu_actions.py click 176 212; sleep 1
python3 tests/qemu_actions.py capture "$D/07d2-theme-restored.png"
fail_if_same "$D/07d-theme-warm.png" "$D/07d2-theme-restored.png" "background tone default"
python3 tests/qemu_actions.py click 552 288; sleep 1
python3 tests/qemu_actions.py capture "$D/07p-pattern-blocks.png"
fail_if_same "$D/07d2-theme-restored.png" "$D/07p-pattern-blocks.png" "wallpaper pattern blocks"
python3 tests/qemu_actions.py click 176 288; sleep 1
python3 tests/qemu_actions.py capture "$D/07u0-raster.png"
fail_if_same "$D/07p-pattern-blocks.png" "$D/07u0-raster.png" "wallpaper pattern raster"
# Ambient background: off by default. Switch it on, close settings and check
# that the six dots move; switch it off again and check the desktop stays still.
python3 tests/qemu_actions.py click 143 441; sleep 1
python3 tests/qemu_actions.py capture "$D/07u1-anim-on.png"
fail_if_same "$D/07u0-raster.png" "$D/07u1-anim-on.png" "animation on button"
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/07u2-desktop-a.png"
sleep 2.5
python3 tests/qemu_actions.py capture "$D/07u3-desktop-b.png"
region_changed "$D/07u2-desktop-a.png" "$D/07u3-desktop-b.png" 80 40 1200 400 20 "animated dots move"
# Reopen settings from the desktop icon (third icon) and choose "Aus".
python3 tests/qemu_actions.py click 66 273; sleep 2
python3 tests/qemu_actions.py capture "$D/07u3b-settings-again.png"
python3 tests/qemu_actions.py click 280 441; sleep 1
python3 tests/qemu_actions.py capture "$D/07u4-anim-off.png"
fail_if_same "$D/07u3b-settings-again.png" "$D/07u4-anim-off.png" "animation off button"
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/07u5-desktop-c.png"
sleep 1.5
python3 tests/qemu_actions.py capture "$D/07u6-desktop-d.png"
region_static "$D/07u5-desktop-c.png" "$D/07u6-desktop-d.png" 80 40 1200 400 20 "desktop still with animation off"
# Reopen settings from the desktop at the same default position for the
# accent steps below.
python3 tests/qemu_actions.py click 66 273; sleep 2
python3 tests/qemu_actions.py capture "$D/07u6b-settings-accent.png"
python3 tests/qemu_actions.py click 194 514; sleep 1
python3 tests/qemu_actions.py capture "$D/07q-accent-green.png"
fail_if_same "$D/07p-pattern-blocks.png" "$D/07q-accent-green.png" "accent colour green"
python3 tests/qemu_actions.py click 106 514; sleep 1
python3 tests/qemu_actions.py capture "$D/07r-accent-amber.png"
fail_if_same "$D/07q-accent-green.png" "$D/07r-accent-amber.png" "accent colour amber"
python3 tests/qemu_actions.py click 260 560; sleep 1
python3 tests/qemu_actions.py capture "$D/07s-accent-custom.png"
fail_if_same "$D/07r-accent-amber.png" "$D/07s-accent-custom.png" "custom accent red step"
python3 tests/qemu_actions.py click 106 514; sleep 1
python3 tests/qemu_actions.py capture "$D/07t-restored.png"
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/07e-closed-settings.png"
fail_if_same "$D/07t-restored.png" "$D/07e-closed-settings.png" "settings close"

# Desktop icon opens System; resize from the bottom-right grip; close.
python3 tests/qemu_actions.py click 66 186; sleep 2
python3 tests/qemu_actions.py capture "$D/07f-system.png"
fail_if_same "$D/07e-closed-settings.png" "$D/07f-system.png" "desktop system icon"
python3 tests/qemu_actions.py drag 1206 702 1126 662; sleep 1
python3 tests/qemu_actions.py capture "$D/07g-resized.png"
fail_if_same "$D/07f-system.png" "$D/07g-resized.png" "window resize"
python3 tests/qemu_actions.py click 87 91; sleep 2

# Open System again and snap it to the right half with Super+Right.
python3 tests/qemu_actions.py click 66 186; sleep 2
python3 tests/qemu_actions.py combo meta_l right; sleep 2
python3 tests/qemu_actions.py capture "$D/07h-snapped.png"
fail_if_same "$D/07g-resized.png" "$D/07h-snapped.png" "window snap right"
python3 tests/qemu_actions.py click 663 51; sleep 2

# Right-click opens the context menu; Escape closes it.
python3 tests/qemu_actions.py rightclick 600 300; sleep 1
python3 tests/qemu_actions.py capture "$D/07i-context.png"
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/07j-context-closed.png"
fail_if_same "$D/07i-context.png" "$D/07j-context-closed.png" "context menu escape"

# Super opens the start menu; arrow keys select the last tile (Sperren);
# Enter locks, Enter again unlocks.
python3 tests/qemu_actions.py key meta_l; sleep 1
python3 tests/qemu_actions.py capture "$D/07k-super-start.png"
fail_if_same "$D/07j-context-closed.png" "$D/07k-super-start.png" "super start menu"
# Tiles are a 2-column grid: Installieren, Laufwerke / System,
# Einstellungen, Netzwerk / App-Store, Hilfe / Sperren. Start at
# Installieren; four Down reach Hilfe (left column), Right moves to
# Sperren (index 7, right column of the last row).
for i in 1 2 3 4; do python3 tests/qemu_actions.py key down; sleep 0.2; done
python3 tests/qemu_actions.py key right; sleep 0.2
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/07l-locked.png"
fail_if_same "$D/07k-super-start.png" "$D/07l-locked.png" "lock via keyboard"
# Esc must not leave the lock screen. Compare the lock controls and message
# area (not the whole screen): the large clock/date above it ticks once a
# minute and a full-screen compare would count that clock tick as a change.
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/07l2-esc.png"
region_static "$D/07l-locked.png" "$D/07l2-esc.png" 340 380 940 640 100 "Esc left the lock screen"
# A click on "Anmelden" with an empty field asks for a password, no unlock.
python3 tests/qemu_actions.py click 640 520; sleep 1
python3 tests/qemu_actions.py capture "$D/07l3-empty.png"
msg_changed "$D/07l2-esc.png" "$D/07l3-empty.png" "empty password message"
if grep -q "valeos: unlock ok" "$D/live-serial.log"; then echo "CLICK UNLOCKED WITHOUT PASSWORD"; exit 1; fi
# Wrong password: clear message, still locked.
python3 tests/qemu_actions.py type falsch; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/07l4-wrong.png"
msg_changed "$D/07l3-empty.png" "$D/07l4-wrong.png" "wrong password message"
if grep -q "valeos: unlock ok" "$D/live-serial.log"; then echo "WRONG PASSWORD UNLOCKED"; exit 1; fi
# Two more wrong tries trigger the short lockout (3 tries, 15 s).
python3 tests/qemu_actions.py type falsch; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py type falsch; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/07l5-lockout.png"
msg_changed "$D/07l4-wrong.png" "$D/07l5-lockout.png" "lockout message"
if ! grep -q "valeos: login wrong, locked for 15000ms" "$D/live-serial.log"; then echo "LOCKOUT NOT TRIGGERED"; tail -30 "$D/live-serial.log"; exit 1; fi
# The right password during the lockout must not unlock.
python3 tests/qemu_actions.py type valeos; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
if ! grep -q "valeos: login locked" "$D/live-serial.log"; then echo "LOCKOUT NOT ENFORCED"; tail -30 "$D/live-serial.log"; exit 1; fi
if grep -q "valeos: unlock ok" "$D/live-serial.log"; then echo "UNLOCKED DURING LOCKOUT"; exit 1; fi
sleep 16
python3 tests/qemu_actions.py type valeos; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/07m-unlocked.png" || exit 1
fail_if_same "$D/07l5-lockout.png" "$D/07m-unlocked.png" "unlock with password after lockout"
if ! grep -q "valeos: unlock ok" "$D/live-serial.log"; then echo "LOCK SCREEN NOT UNLOCKED"; tail -30 "$D/live-serial.log"; exit 1; fi

# Reopen the start menu with the Start button (also proves the keyboard and
# mouse work at once after unlocking).
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py capture "$D/07n-start-again.png"
fail_if_same "$D/07m-unlocked.png" "$D/07n-start-again.png" "start button after unlock"

# ---- 0.5.0 windows and taskbar ----
# Close the start menu, open Settings from the desktop icon.
python3 tests/qemu_actions.py click 48 776; sleep 1
python3 tests/qemu_actions.py capture "$D/w00-desktop.png"
python3 tests/qemu_actions.py click 66 273; sleep 2
python3 tests/qemu_actions.py capture "$D/w01-settings.png"
fail_if_same "$D/w00-desktop.png" "$D/w01-settings.png" "open settings from desktop icon"
# Double click on the title bar maximizes, a second double click restores.
python3 tests/qemu_actions.py dblclick 600 90; sleep 2
python3 tests/qemu_actions.py capture "$D/w02-maximized.png"
fail_if_same "$D/w01-settings.png" "$D/w02-maximized.png" "double click title bar maximizes"
python3 tests/qemu_actions.py dblclick 600 50; sleep 2
python3 tests/qemu_actions.py capture "$D/w03-restored.png"
fail_if_same "$D/w02-maximized.png" "$D/w03-restored.png" "double click title bar restores"
# Minimize button; taskbar button restores; clicking the active button minimizes.
python3 tests/qemu_actions.py click 115 91; sleep 2
python3 tests/qemu_actions.py capture "$D/w04-min-button.png"
fail_if_same "$D/w03-restored.png" "$D/w04-min-button.png" "minimize button"
python3 tests/qemu_actions.py click 196 776; sleep 2
python3 tests/qemu_actions.py capture "$D/w05-task-restore.png"
fail_if_same "$D/w04-min-button.png" "$D/w05-task-restore.png" "taskbar button restores minimized window"
python3 tests/qemu_actions.py click 196 776; sleep 2
python3 tests/qemu_actions.py capture "$D/w06-task-min.png"
fail_if_same "$D/w05-task-restore.png" "$D/w06-task-min.png" "active taskbar button minimizes"
# Taskbar context menu: Wiederherstellen, Minimieren, Schliessen.
python3 tests/qemu_actions.py rightclick 196 776; sleep 1
python3 tests/qemu_actions.py capture "$D/w07-winmenu.png"
fail_if_same "$D/w06-task-min.png" "$D/w07-winmenu.png" "taskbar window menu opens"
python3 tests/qemu_actions.py click 320 675; sleep 2
python3 tests/qemu_actions.py capture "$D/w08-menu-restore.png"
fail_if_same "$D/w07-winmenu.png" "$D/w08-menu-restore.png" "window menu Wiederherstellen"
python3 tests/qemu_actions.py rightclick 196 776; sleep 1
python3 tests/qemu_actions.py click 320 633; sleep 2
python3 tests/qemu_actions.py capture "$D/w09-menu-min.png"
fail_if_same "$D/w08-menu-restore.png" "$D/w09-menu-min.png" "window menu Minimieren"
python3 tests/qemu_actions.py rightclick 196 776; sleep 1
python3 tests/qemu_actions.py click 320 717; sleep 2
python3 tests/qemu_actions.py capture "$D/w10-menu-close.png"
fail_if_same "$D/w09-menu-min.png" "$D/w10-menu-close.png" "window menu Schliessen"

# Three open windows for Alt+Tab and snapping: System, Netzwerk, Hilfe.
python3 tests/qemu_actions.py click 66 186; sleep 2
python3 tests/qemu_actions.py click 48 776; sleep 1
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type netzwerk; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py click 48 776; sleep 1
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type hilfe; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/w11-three-windows.png"
# Alt+Tab: hold Alt, Tab moves the selection through the overview, releasing Alt switches.
# QEMU qcode for the left Alt key is "alt" (alt_l is only the evdev name).
python3 tests/qemu_actions.py keydown alt; sleep 0.3
python3 tests/qemu_actions.py key tab; sleep 0.6
python3 tests/qemu_actions.py capture "$D/w12-alttab-overview.png"
fail_if_same "$D/w11-three-windows.png" "$D/w12-alttab-overview.png" "Alt+Tab overview shown"
python3 tests/qemu_actions.py keyup alt; sleep 1
python3 tests/qemu_actions.py capture "$D/w13-alttab-switched.png"
fail_if_same "$D/w12-alttab-overview.png" "$D/w13-alttab-switched.png" "releasing Alt switches window"
# Quick Alt+Tab tap switches to the last window again.
python3 tests/qemu_actions.py combo alt tab; sleep 1
python3 tests/qemu_actions.py capture "$D/w14-alttab-quick.png"
fail_if_same "$D/w13-alttab-switched.png" "$D/w14-alttab-quick.png" "quick Alt+Tab switches to the last window"
# Esc cancels the overview and keeps the current window.
python3 tests/qemu_actions.py keydown alt; sleep 0.3
python3 tests/qemu_actions.py key tab; sleep 0.6
python3 tests/qemu_actions.py key esc; sleep 0.6
python3 tests/qemu_actions.py keyup alt; sleep 1
python3 tests/qemu_actions.py capture "$D/w15-alttab-cancelled.png"
# Esc must cancel: after cancelling there is no overview and the same window
# stays in front. Check the overview area (panel 432..848 x 78..262 and the
# window behind it) so the taskbar clock tick cannot mask a wrong result.
region_static "$D/w14-alttab-quick.png" "$D/w15-alttab-cancelled.png" 432 78 848 262 100 "Esc cancels Alt+Tab without switching"

# Resize by edges: right edge in, left edge in, minimum width, bottom edge up.
python3 tests/qemu_actions.py drag 1213 400 1113 400; sleep 1
python3 tests/qemu_actions.py capture "$D/w16-resize-right.png"
fail_if_same "$D/w15-alttab-cancelled.png" "$D/w16-resize-right.png" "drag right edge resizes"
python3 tests/qemu_actions.py drag 67 400 167 400; sleep 1
python3 tests/qemu_actions.py capture "$D/w17-resize-left.png"
fail_if_same "$D/w16-resize-right.png" "$D/w17-resize-left.png" "drag left edge resizes"
python3 tests/qemu_actions.py drag 1113 400 300 400; sleep 1
python3 tests/qemu_actions.py capture "$D/w18-min-width.png"
fail_if_same "$D/w17-resize-left.png" "$D/w18-min-width.png" "minimum width is respected"
python3 tests/qemu_actions.py drag 350 709 350 500; sleep 1
python3 tests/qemu_actions.py capture "$D/w19-resize-bottom.png"
fail_if_same "$D/w18-min-width.png" "$D/w19-resize-bottom.png" "drag bottom edge resizes"
# Snap: drag the title bar to the left edge, right edge and top edge.
python3 tests/qemu_actions.py drag 300 90 5 300; sleep 1
python3 tests/qemu_actions.py capture "$D/w20-snap-left.png"
fail_if_same "$D/w19-resize-bottom.png" "$D/w20-snap-left.png" "drag to left edge snaps left"
python3 tests/qemu_actions.py drag 300 50 1275 300; sleep 1
python3 tests/qemu_actions.py capture "$D/w21-snap-right.png"
fail_if_same "$D/w20-snap-left.png" "$D/w21-snap-right.png" "drag to right edge snaps right"
python3 tests/qemu_actions.py drag 900 50 700 31; sleep 1
python3 tests/qemu_actions.py capture "$D/w22-snap-max.png"
fail_if_same "$D/w21-snap-right.png" "$D/w22-snap-max.png" "drag to top edge maximizes"
# Maximize button on the maximized window restores it.
python3 tests/qemu_actions.py click 79 51; sleep 2
python3 tests/qemu_actions.py capture "$D/w23-restored-from-max.png"
fail_if_same "$D/w22-snap-max.png" "$D/w23-restored-from-max.png" "maximize button restores"
# Dragging down stops above the taskbar instead of sliding underneath it.
# The restored window sits where the drag started (x around 543, y 30).
python3 tests/qemu_actions.py drag 700 50 700 700; sleep 1
python3 tests/qemu_actions.py capture "$D/w24-clamped.png"
fail_if_same "$D/w23-restored-from-max.png" "$D/w24-clamped.png" "window clamps above the taskbar"
# Close the moved window, then the two remaining windows via their close button.
python3 tests/qemu_actions.py click 566 340; sleep 2
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/w25-all-closed.png"
fail_if_same "$D/w24-clamped.png" "$D/w25-all-closed.png" "close buttons close all windows"
# Reopen the start menu for the installer flow.
python3 tests/qemu_actions.py click 48 776; sleep 2

# Open installer again at default geometry and install.
python3 tests/qemu_actions.py click 136 238; sleep 3
python3 tests/qemu_actions.py capture "$D/08-disks.png"
fail_if_same "$D/07-start-again.png" "$D/08-disks.png" "install tile again"
python3 tests/qemu_actions.py click 1098 240; sleep 3
python3 tests/qemu_actions.py capture "$D/09-confirm.png"
fail_if_same "$D/08-disks.png" "$D/09-confirm.png" "delete partition button"
python3 tests/qemu_actions.py type_confirm; sleep 1
python3 tests/qemu_actions.py capture "$D/10-typed.png"
fail_if_same "$D/09-confirm.png" "$D/10-typed.png" "on-screen keyboard"
# The install button is still disabled without a login password; choosing the
# password field and typing "nacht" enables it (same secret for the login later).
python3 tests/qemu_actions.py click 194 434; sleep 1
python3 tests/qemu_actions.py type nacht; sleep 1
python3 tests/qemu_actions.py capture "$D/10b-pw-typed.png"
fail_if_same "$D/10-typed.png" "$D/10b-pw-typed.png" "installer password field"
python3 tests/qemu_actions.py click 194 486; sleep 6
python3 tests/qemu_actions.py capture "$D/11-installing.png"
fail_if_same "$D/10b-pw-typed.png" "$D/11-installing.png" "confirm install button"
if ! python3 tests/qemu_actions.py wait_result "$D/12-result.png"; then echo "INSTALL FAILED OR TIMED OUT"; tail -80 "$D/live-serial.log"; stop_vm; exit 1; fi
stop_vm; sleep 2
echo "== [$MODE] installed boot without ISO =="
start_vm installed "$D/installed-serial.log"
sleep 2
if ! wait_shell "$D/installed-serial.log" 300; then echo "INSTALLED BOOT FAILED"; tail -100 "$D/installed-serial.log"; cat "$D/qemu-installed.out"; stop_vm; exit 1; fi
# Installed boot: login screen before the desktop, same password as the installer.
if ! wait_login "$D/installed-serial.log" 120; then echo "INSTALLED LOGIN SCREEN MISSING"; tail -100 "$D/installed-serial.log"; stop_vm; exit 1; fi
sleep 2
python3 tests/qemu_actions.py capture "$D/13-login.png" || exit 1
grep -q "valeos: root init starting" "$D/installed-serial.log" && echo "installed root init: OK"
python3 tests/qemu_actions.py type falsch; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/14-login-wrong.png"
fail_if_same "$D/13-login.png" "$D/14-login-wrong.png" "installed login wrong password message"
if grep -q "valeos: login ok" "$D/installed-serial.log"; then echo "WRONG INSTALLED PASSWORD UNLOCKED"; stop_vm; exit 1; fi
python3 tests/qemu_actions.py type nacht; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/15-installed.png" || exit 1
fail_if_same "$D/14-login-wrong.png" "$D/15-installed.png" "installed login unlock"
if ! grep -q "valeos: login ok" "$D/installed-serial.log"; then echo "INSTALLED LOGIN NOT CONFIRMED"; tail -30 "$D/installed-serial.log"; stop_vm; exit 1; fi
# Keyboard and mouse must work at once after unlocking: type into the
# start-menu search, then close the menu with the Start button.
python3 tests/qemu_actions.py type sys; sleep 1
python3 tests/qemu_actions.py capture "$D/16-installed-typed.png"
fail_if_same "$D/15-installed.png" "$D/16-installed-typed.png" "keyboard after login"
python3 tests/qemu_actions.py click 48 776; sleep 1
python3 tests/qemu_actions.py capture "$D/17-installed-click.png"
fail_if_same "$D/16-installed-typed.png" "$D/17-installed-click.png" "mouse after login"
stop_vm
echo "E2E $MODE OK: screenshots in $D"
exit 0
