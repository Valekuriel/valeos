#!/bin/bash
# ValeOS 0.5.1 installed-system checks: change every setting, power cycle,
# verify persistence, idle lock, reset. Sourced by qemu-install.sh.
# ---- 0.5.1: change every setting on the installed system ----
sleep 5
python3 tests/qemu_actions.py click 66 273; sleep 2
python3 tests/qemu_actions.py capture "$D/18-settings-installed.png"
# Look: Warm, Blöcke, animation on, blue accent, taskbar top.
python3 tests/qemu_actions.py click 552 246; sleep 1
python3 tests/qemu_actions.py click 552 308; sleep 1
python3 tests/qemu_actions.py click 148 368; sleep 1
python3 tests/qemu_actions.py click 238 486; sleep 1
python3 tests/qemu_actions.py click 364 428; sleep 1
python3 tests/qemu_actions.py capture "$D/18b-look-preview.png"
fail_if_same "$D/18-settings-installed.png" "$D/18b-look-preview.png" "look changes preview live"
# Clock: 12h + seconds. Sound: Laut (volume 100). Screen: 5 minutes, English.
python3 tests/qemu_actions.py click 319 172; sleep 1
python3 tests/qemu_actions.py click 364 246; sleep 1
python3 tests/qemu_actions.py click 148 308; sleep 1
python3 tests/qemu_actions.py click 475 172; sleep 1
python3 tests/qemu_actions.py click 412 368; sleep 1
python3 tests/qemu_actions.py capture "$D/18c-sound-tab.png"
python3 tests/qemu_actions.py click 631 172; sleep 1
python3 tests/qemu_actions.py click 442 246; sleep 1
python3 tests/qemu_actions.py click 280 308; sleep 1
python3 tests/qemu_actions.py capture "$D/18d-screen-tab.png"
python3 tests/qemu_actions.py click 914 594; sleep 1
python3 tests/qemu_actions.py capture "$D/18e-applied.png"
grep -q "valeos: settings saved to" "$D/installed-serial.log" || { echo "SETTINGS NOT SAVED (INSTALLED)"; stop_vm; exit 1; }
# Account: user name benutzer, password change nacht -> fenster51.
python3 tests/qemu_actions.py click 787 172; sleep 1
python3 tests/qemu_actions.py click 268 247; sleep 0.5
for i in 1 2 3 4 5 6; do python3 tests/qemu_actions.py key backspace; sleep 0.15; done
python3 tests/qemu_actions.py type benutzer; sleep 0.5
python3 tests/qemu_actions.py click 248 365; sleep 0.5
python3 tests/qemu_actions.py type nacht; sleep 0.5
python3 tests/qemu_actions.py click 596 365; sleep 0.5
python3 tests/qemu_actions.py type fenster51; sleep 0.5
python3 tests/qemu_actions.py click 944 365; sleep 0.5
python3 tests/qemu_actions.py type fenster51; sleep 0.5
python3 tests/qemu_actions.py capture "$D/19-account-filled.png"
python3 tests/qemu_actions.py click 198 422; sleep 1
python3 tests/qemu_actions.py capture "$D/19b-password-changed.png"
grep -q "valeos: password changed" "$D/installed-serial.log" || { echo "PASSWORD CHANGE NOT LOGGED"; stop_vm; exit 1; }
python3 tests/qemu_actions.py click 914 594; sleep 1
python3 tests/qemu_actions.py capture "$D/20-account-applied.png"
# 0.1.0-beta.12: set volume and mute in the quick panel (top bar sits under
# the top taskbar, y 48..78); both must survive the power cycle.
python3 tests/qemu_actions.py click 720 63; sleep 1
python3 tests/qemu_actions.py capture "$D/20b-quick-before-reboot.png"
grep -qF 'valeos: quick open' "$D/installed-serial.log" || { echo "QUICK PANEL NOT OPENED (INSTALLED)"; stop_vm; exit 1; }
for i in 1 2 3; do python3 tests/qemu_actions.py click 928 372; sleep 0.6; done
python3 tests/qemu_actions.py click 1102 372; sleep 1
python3 tests/qemu_actions.py capture "$D/20c-quick-muted.png"
grep 'valeos: settings saved to' "$D/installed-serial.log" | tail -1 | grep -qF 'volume=70 muted=1' || { echo "QUICK VOLUME/MUTE NOT SAVED"; stop_vm; exit 1; }
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py click 87 91; sleep 3
python3 tests/qemu_actions.py capture "$D/21-desktop-before-reboot.png"

# ---- 0.5.1: power cycle (real restart) and check everything survived ----
stop_vm; sleep 3
echo "== [$MODE] installed boot after power cycle =="
start_vm installed "$D/installed2-serial.log"
sleep 2
if ! wait_shell "$D/installed2-serial.log" 300; then echo "SECOND INSTALLED BOOT FAILED"; tail -100 "$D/installed2-serial.log"; stop_vm; exit 1; fi
if ! wait_login "$D/installed2-serial.log" 150; then echo "SECOND INSTALLED LOGIN MISSING"; tail -100 "$D/installed2-serial.log"; stop_vm; exit 1; fi
sleep 2
python3 tests/qemu_actions.py capture "$D/22-login-after-reboot.png" || exit 1
# The old password must fail, the new one must work.
python3 tests/qemu_actions.py type valeos; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/22b-old-pw-rejected.png"
if grep -q "valeos: login ok" "$D/installed2-serial.log"; then echo "OLD PASSWORD STILL WORKS"; stop_vm; exit 1; fi
python3 tests/qemu_actions.py type fenster51; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/23-after-reboot-desktop.png" || exit 1
if ! grep -q "valeos: login ok" "$D/installed2-serial.log"; then echo "NEW PASSWORD FAILED AFTER REBOOT"; tail -40 "$D/installed2-serial.log"; stop_vm; exit 1; fi
# Persisted clock shows seconds: two captures one second apart differ in the
# taskbar clock at the top right.
python3 tests/qemu_actions.py capture "$D/23b-clock-a.png"
sleep 1.2
python3 tests/qemu_actions.py capture "$D/23c-clock-b.png"
region_changed "$D/23b-clock-a.png" "$D/23c-clock-b.png" 1152 4 1276 44 10 "clock shows seconds after reboot"
# 0.1.0-beta.12: volume and mute from the quick panel came through the reboot.
python3 tests/qemu_actions.py click 720 63; sleep 1
python3 tests/qemu_actions.py capture "$D/23e-persist-quick.png"
grep 'valeos: quick open' "$D/installed2-serial.log" | tail -1 | grep -qF 'volume=70 muted=1' || { echo "QUICK VOLUME/MUTE LOST AFTER REBOOT"; stop_vm; exit 1; }
python3 tests/qemu_actions.py key esc; sleep 1
# Close the start menu that opens with the login, then open it again from the
# Start button at the TOP left (persisted taskbar position).
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/23d-desktop-after-reboot.png"
python3 tests/qemu_actions.py click 48 24; sleep 1
python3 tests/qemu_actions.py capture "$D/24-start-top.png"
fail_if_same "$D/23d-desktop-after-reboot.png" "$D/24-start-top.png" "Start button on the top taskbar after reboot"
python3 tests/qemu_actions.py key esc; sleep 1
# Persisted values on every settings page (window opens at work top 78, content y 160).
python3 tests/qemu_actions.py click 66 321; sleep 2
python3 tests/qemu_actions.py capture "$D/25-persist-look.png"
python3 tests/qemu_actions.py click 319 220; sleep 1
python3 tests/qemu_actions.py capture "$D/26-persist-clock.png"
fail_if_same "$D/25-persist-look.png" "$D/26-persist-clock.png" "clock page after reboot"
python3 tests/qemu_actions.py click 475 220; sleep 1
python3 tests/qemu_actions.py capture "$D/27-persist-sound.png"
python3 tests/qemu_actions.py click 631 220; sleep 1
python3 tests/qemu_actions.py capture "$D/28-persist-screen.png"
python3 tests/qemu_actions.py click 787 220; sleep 1
python3 tests/qemu_actions.py capture "$D/29-persist-account.png"
# Back discards a preview: pick 24h, go back, the 12h clock with seconds returns.
python3 tests/qemu_actions.py click 319 220; sleep 1
python3 tests/qemu_actions.py click 176 294; sleep 1
python3 tests/qemu_actions.py capture "$D/30-preview-24h.png"
python3 tests/qemu_actions.py click 1104 594; sleep 1
python3 tests/qemu_actions.py capture "$D/30b-back.png"
# The clock ticks every second, so compare the two time-format buttons in the
# window instead: 12 hours must be highlighted again after Zurück.
region_changed "$D/30-preview-24h.png" "$D/30b-back.png" 88 274 452 314 800 "Zurück restores the persisted 12h format"
# Idle timeout: 1 minute, applied, then no input for 68 s -> lock screen shows
# clock and date in the stored format (English, 12h, seconds) and user benutzer.
python3 tests/qemu_actions.py click 631 220; sleep 1
python3 tests/qemu_actions.py click 290 294; sleep 1
python3 tests/qemu_actions.py click 914 594; sleep 1
python3 tests/qemu_actions.py capture "$D/31-timeout-applied.png"
grep -q "valeos: settings saved to" "$D/installed2-serial.log" || { echo "TIMEOUT NOT SAVED"; stop_vm; exit 1; }
python3 tests/qemu_actions.py click 87 139; sleep 2
python3 tests/qemu_actions.py capture "$D/31b-desktop.png"
sleep 68
python3 tests/qemu_actions.py capture "$D/32-timeout-locked.png"
if ! grep -q "valeos: idle timeout lock after 1 min" "$D/installed2-serial.log"; then echo "IDLE TIMEOUT DID NOT LOCK"; tail -40 "$D/installed2-serial.log"; stop_vm; exit 1; fi
python3 tests/qemu_actions.py type fenster51; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/33-unlocked-after-timeout.png"
if ! grep -q "valeos: unlock ok" "$D/installed2-serial.log"; then echo "UNLOCK AFTER TIMEOUT FAILED"; tail -40 "$D/installed2-serial.log"; stop_vm; exit 1; fi
# Reset to defaults on the installed system brings the look back at once.
sleep 5
python3 tests/qemu_actions.py click 66 321; sleep 2
python3 tests/qemu_actions.py click 943 220; sleep 1
python3 tests/qemu_actions.py capture "$D/34-defaults-page.png"
python3 tests/qemu_actions.py click 258 403; sleep 1
python3 tests/qemu_actions.py capture "$D/35-reset-armed.png"
python3 tests/qemu_actions.py click 258 403; sleep 1
python3 tests/qemu_actions.py capture "$D/36-reset-done.png"
fail_if_same "$D/35-reset-armed.png" "$D/36-reset-done.png" "reset to defaults (installed)"
python3 tests/qemu_actions.py click 87 139; sleep 2
sleep 4
python3 tests/qemu_actions.py capture "$D/37-desktop-after-reset.png"
stop_vm
echo "E2E $MODE OK: screenshots in $D"
exit 0
