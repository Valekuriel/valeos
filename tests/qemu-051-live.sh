#!/bin/bash
# ValeOS 0.5.1 live-system checks: settings preview/apply/back, notification
# centre, toast, Do Not Disturb, reset. Sourced by qemu-install.sh.
# ---- 0.5.1 settings: live preview, apply, back, six pages ----
python3 tests/qemu_actions.py click 376 420; sleep 2
python3 tests/qemu_actions.py capture "$D/07b-settings.png"
fail_if_same "$D/07-start-again.png" "$D/07b-settings.png" "settings tile"
# Clock page: 12h and seconds preview live in the top bar; "Zurueck" reverts.
python3 tests/qemu_actions.py click 268 172; sleep 1
python3 tests/qemu_actions.py capture "$D/s01-clock-page.png"
fail_if_same "$D/07b-settings.png" "$D/s01-clock-page.png" "settings tab Uhr & Datum"
python3 tests/qemu_actions.py click 364 246; sleep 1
python3 tests/qemu_actions.py capture "$D/s02-clock12-preview.png"
fail_if_same "$D/s01-clock-page.png" "$D/s02-clock12-preview.png" "12h preview"
python3 tests/qemu_actions.py click 148 308; sleep 1
python3 tests/qemu_actions.py capture "$D/s03-seconds-preview.png"
region_changed "$D/s02-clock12-preview.png" "$D/s03-seconds-preview.png" 1000 0 1280 30 20 "top bar shows seconds in preview"
python3 tests/qemu_actions.py click 1104 594; sleep 1
python3 tests/qemu_actions.py capture "$D/s04-back.png"
region_changed "$D/s03-seconds-preview.png" "$D/s04-back.png" 1000 0 1280 30 20 "Zurück discards the preview"
if grep -q "valeos: settings saved to" "$D/live-serial.log"; then echo "ZURUECK SAVED SETTINGS"; exit 1; fi
# Apply 12h + seconds.
python3 tests/qemu_actions.py click 364 246; sleep 1
python3 tests/qemu_actions.py click 148 308; sleep 1
python3 tests/qemu_actions.py click 914 594; sleep 1
python3 tests/qemu_actions.py capture "$D/s05-applied.png"
if ! grep -q "valeos: settings saved to" "$D/live-serial.log"; then echo "SETTINGS NOT SAVED"; exit 1; fi
# 0.1.0-beta.18: Store tab shows the three signed local test programs.
python3 tests/qemu_actions.py click 1122 172; sleep 3
python3 tests/qemu_actions.py capture "$D/s05b-store.png"
fail_if_same "$D/s05-applied.png" "$D/s05b-store.png" "Store tab"
grep -q "valeos: store index apps=3 source=/usr/share/valeos/store" "$D/live-serial.log" || { echo "STORE INDEX NOT LOADED"; exit 1; }
# Look page: theme, pattern, animation, accent and taskbar position preview live.
python3 tests/qemu_actions.py click 146 172; sleep 1
python3 tests/qemu_actions.py click 325 240; sleep 1
python3 tests/qemu_actions.py click 163 240; sleep 1
python3 tests/qemu_actions.py click 364 308; sleep 1
python3 tests/qemu_actions.py click 148 368; sleep 1
python3 tests/qemu_actions.py click 194 486; sleep 1
python3 tests/qemu_actions.py capture "$D/s06-look-preview.png"
fail_if_same "$D/s05-applied.png" "$D/s06-look-preview.png" "look preview"
python3 tests/qemu_actions.py click 364 428; sleep 1
python3 tests/qemu_actions.py capture "$D/s07-taskbar-top.png"
fail_if_same "$D/s06-look-preview.png" "$D/s07-taskbar-top.png" "taskbar top preview"
python3 tests/qemu_actions.py click 914 594; sleep 1
python3 tests/qemu_actions.py capture "$D/s08-look-applied.png"
python3 tests/qemu_actions.py click 87 91; sleep 5
python3 tests/qemu_actions.py capture "$D/s09-desktop-top.png"
fail_if_same "$D/s08-look-applied.png" "$D/s09-desktop-top.png" "settings closed with top taskbar"

# ---- 0.5.1 notification centre and toast (taskbar on top) ----
# 0.1.0-beta.12: the bell button next to the taskbar clock opens the centre.
python3 tests/qemu_actions.py click 1128 24; sleep 1
python3 tests/qemu_actions.py capture "$D/s10-notif-open.png"
fail_if_same "$D/s09-desktop-top.png" "$D/s10-notif-open.png" "bell opens notification centre"
# First entry: click marks it read.
python3 tests/qemu_actions.py click 1076 270; sleep 1
python3 tests/qemu_actions.py capture "$D/s11-notif-read.png"
fail_if_same "$D/s10-notif-open.png" "$D/s11-notif-read.png" "entry marked read"
grep -q "valeos: notify read" "$D/live-serial.log" || { echo "NOTIFY READ NOT LOGGED"; exit 1; }
# Second entry: close button dismisses it.
python3 tests/qemu_actions.py click 1233 341; sleep 1
python3 tests/qemu_actions.py capture "$D/s12-notif-dismissed.png"
fail_if_same "$D/s11-notif-read.png" "$D/s12-notif-dismissed.png" "entry dismissed"
grep -q "valeos: notify dismissed" "$D/live-serial.log" || { echo "NOTIFY DISMISS NOT LOGGED"; exit 1; }
# Do Not Disturb on.
python3 tests/qemu_actions.py click 938 187; sleep 1
python3 tests/qemu_actions.py capture "$D/s13-dnd-on.png"
fail_if_same "$D/s12-notif-dismissed.png" "$D/s13-dnd-on.png" "Nicht stören on"
grep -q "valeos: dnd=1" "$D/live-serial.log" || { echo "DND ON NOT LOGGED"; exit 1; }
# A real action (minimize System) under DND: collected, no toast.
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/s14-panel-closed.png"
python3 tests/qemu_actions.py click 66 229; sleep 2
python3 tests/qemu_actions.py capture "$D/s15-system-top.png"
fail_if_same "$D/s14-panel-closed.png" "$D/s15-system-top.png" "System opens with top taskbar"
python3 tests/qemu_actions.py click 115 139; sleep 1
python3 tests/qemu_actions.py capture "$D/s16-dnd-collected.png"
grep -q 'valeos: notify app="Fenster" kind=0 toast=0 dnd=1' "$D/live-serial.log" || { echo "DND DID NOT COLLECT"; exit 1; }
# The collected entry is in the centre and unread.
python3 tests/qemu_actions.py click 1128 24; sleep 1
python3 tests/qemu_actions.py capture "$D/s17-dnd-entry.png"
fail_if_same "$D/s16-dnd-collected.png" "$D/s17-dnd-entry.png" "centre shows collected entry"
# Do Not Disturb off again, then "Alle löschen".
python3 tests/qemu_actions.py click 938 187; sleep 1
python3 tests/qemu_actions.py capture "$D/s18-dnd-off.png"
fail_if_same "$D/s17-dnd-entry.png" "$D/s18-dnd-off.png" "Nicht stören off"
grep -q "valeos: dnd=0" "$D/live-serial.log" || { echo "DND OFF NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 1182 155; sleep 1
python3 tests/qemu_actions.py capture "$D/s19-cleared.png"
fail_if_same "$D/s18-dnd-off.png" "$D/s19-cleared.png" "Alle löschen"
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/s20-panel-closed.png"
# Restore System from the taskbar button (top taskbar) and close it: toast.
python3 tests/qemu_actions.py click 196 24; sleep 2
# Move off the taskbar first: the hover preview sits below the top taskbar
# (over the window corner) and would take the click on the close button.
python3 tests/qemu_actions.py move 700 400; sleep 1
python3 tests/qemu_actions.py click 87 139; sleep 1
python3 tests/qemu_actions.py capture "$D/s21-toast.png"
fail_if_same "$D/s20-panel-closed.png" "$D/s21-toast.png" "close window shows toast"
grep -q 'valeos: notify app="Fenster" kind=0 toast=1 dnd=0' "$D/live-serial.log" || { echo "TOAST NOT REQUESTED"; exit 1; }
grep -q "valeos: sound beep volume=60" "$D/live-serial.log" || { echo "NOTIFICATION TONE NOT LOGGED"; exit 1; }
# Click on the toast opens the centre.
python3 tests/qemu_actions.py click 1082 742; sleep 1
python3 tests/qemu_actions.py capture "$D/s22-toast-opens-centre.png"
fail_if_same "$D/s21-toast.png" "$D/s22-toast-opens-centre.png" "toast click opens centre"
python3 tests/qemu_actions.py key esc; sleep 1

# ---- 0.5.1 reset to defaults brings everything back (incl. taskbar bottom) ----
# With the taskbar on top the settings window opens at work top 78 (content y 160).
python3 tests/qemu_actions.py click 66 321; sleep 2
python3 tests/qemu_actions.py capture "$D/s23-settings-top.png"
python3 tests/qemu_actions.py click 844 220; sleep 1
python3 tests/qemu_actions.py capture "$D/s24-defaults-page.png"
fail_if_same "$D/s23-settings-top.png" "$D/s24-defaults-page.png" "Standard page"
python3 tests/qemu_actions.py click 258 403; sleep 1
python3 tests/qemu_actions.py capture "$D/s25-reset-armed.png"
fail_if_same "$D/s24-defaults-page.png" "$D/s25-reset-armed.png" "reset asks again"
python3 tests/qemu_actions.py click 258 403; sleep 1
python3 tests/qemu_actions.py capture "$D/s26-reset-done.png"
fail_if_same "$D/s25-reset-armed.png" "$D/s26-reset-done.png" "reset to defaults"
python3 tests/qemu_actions.py click 87 139; sleep 5
python3 tests/qemu_actions.py capture "$D/07e-closed-settings.png"
