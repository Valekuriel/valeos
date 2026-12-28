#!/bin/bash
# ValeOS live-system checks for the Files app (0.1.0-beta.2): open from the start
# menu, open folders, view a text file and images, unknown type message,
# new folder, rename, copy/paste, back/forward (button, Alt+arrow, address
# bar), multi-selection, context menu, delete to trash, empty trash, search
# with subfolders. Sourced by qemu-install.sh. Starts and ends on the plain
# desktop (bottom taskbar, default settings, no window open).
# ---- Files app ----
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type dateien; sleep 1
python3 tests/qemu_actions.py capture "$D/f00-search-dateien.png"
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/f01-open-home.png"
fail_if_same "$D/f00-search-dateien.png" "$D/f01-open-home.png" "Enter opens Dateien from the start menu search"
# Home folder: rows are Bilder (0), Dokumente (1), Downloads (2).
python3 tests/qemu_actions.py click 300 248; sleep 1
python3 tests/qemu_actions.py capture "$D/f01b-selected.png"
fail_if_same "$D/f01-open-home.png" "$D/f01b-selected.png" "click selects a row"
# Shift-click selects the range, Ctrl-click toggles one row.
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py click 300 308; sleep 0.5
python3 tests/qemu_actions.py keyup shift; sleep 0.5
python3 tests/qemu_actions.py capture "$D/f01c-shift-select.png"
fail_if_same "$D/f01b-selected.png" "$D/f01c-shift-select.png" "Shift+click selects a range"
python3 tests/qemu_actions.py keydown ctrl; sleep 0.2
python3 tests/qemu_actions.py click 300 278; sleep 0.5
python3 tests/qemu_actions.py keyup ctrl; sleep 0.5
python3 tests/qemu_actions.py capture "$D/f01d-ctrl-select.png"
fail_if_same "$D/f01c-shift-select.png" "$D/f01d-ctrl-select.png" "Ctrl+click toggles one row"
# Right-click opens the context menu; Esc closes it; plain click resets.
python3 tests/qemu_actions.py rightclick 300 248; sleep 1
python3 tests/qemu_actions.py capture "$D/f01e-context.png"
fail_if_same "$D/f01d-ctrl-select.png" "$D/f01e-context.png" "right click opens the files context menu"
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/f01f-context-closed.png"
fail_if_same "$D/f01e-context.png" "$D/f01f-context-closed.png" "Esc closes the files context menu"
python3 tests/qemu_actions.py click 300 248; sleep 1
# Open Dokumente with a double click.
python3 tests/qemu_actions.py dblclick 300 278; sleep 2
python3 tests/qemu_actions.py capture "$D/f02-dokumente.png"
fail_if_same "$D/f01f-context-closed.png" "$D/f02-dokumente.png" "double click opens the folder Dokumente"
grep -qF 'valeos: files open dir="Dokumente"' "$D/live-serial.log" || { echo "FOLDER OPEN NOT LOGGED"; exit 1; }
# Rows: Projekte (0), Daten.bin (1), Notizen.txt (2), Willkommen.txt (3).
python3 tests/qemu_actions.py dblclick 300 338; sleep 2
python3 tests/qemu_actions.py capture "$D/f03-text-viewer.png"
fail_if_same "$D/f02-dokumente.png" "$D/f03-text-viewer.png" "double click opens the text viewer"
grep -qF 'valeos: files open name="Willkommen.txt" view=1' "$D/live-serial.log" || { echo "TEXT VIEW NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 120 139; sleep 2
python3 tests/qemu_actions.py capture "$D/f04-back-list.png"
fail_if_same "$D/f03-text-viewer.png" "$D/f04-back-list.png" "viewer back returns to the list"
# Unknown type (Daten.bin, row 1) shows a clear message page.
python3 tests/qemu_actions.py dblclick 300 278; sleep 2
python3 tests/qemu_actions.py capture "$D/f05-unknown-type.png"
fail_if_same "$D/f04-back-list.png" "$D/f05-unknown-type.png" "unknown file type message"
grep -qF 'valeos: files open name="Daten.bin" view=3' "$D/live-serial.log" || { echo "UNKNOWN TYPE NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 120 139; sleep 2
# New folder through the dialog (keyboard focus is in the name field).
python3 tests/qemu_actions.py click 134 692; sleep 1
python3 tests/qemu_actions.py capture "$D/f06-new-dialog.png"
python3 tests/qemu_actions.py type Testordner; sleep 0.5
python3 tests/qemu_actions.py capture "$D/f07-new-typed.png"
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/f08-folder-created.png"
fail_if_same "$D/f07-new-typed.png" "$D/f08-folder-created.png" "new folder is created"
grep -qF 'valeos: notify app="Dateien" kind=1' "$D/live-serial.log" || { echo "NEW FOLDER NOT NOTIFIED"; exit 1; }
# Rows now: Projekte (0), Testordner (1), Daten.bin (2), Notizen.txt (3), Willkommen.txt (4).
python3 tests/qemu_actions.py click 300 278; sleep 1
python3 tests/qemu_actions.py click 262 692; sleep 1
python3 tests/qemu_actions.py capture "$D/f09-rename-dialog.png"
for i in 1 2 3 4 5 6 7 8 9 10; do python3 tests/qemu_actions.py key backspace; sleep 0.08; done
python3 tests/qemu_actions.py type Berichte; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/f10-renamed.png"
fail_if_same "$D/f09-rename-dialog.png" "$D/f10-renamed.png" "rename closes the dialog and shows the new name"
# Rows now: Berichte (0), Projekte (1), Daten.bin (2), Notizen.txt (3), Willkommen.txt (4).
python3 tests/qemu_actions.py click 300 248; sleep 1
python3 tests/qemu_actions.py click 372 692; sleep 1
python3 tests/qemu_actions.py capture "$D/f11-copied.png"
python3 tests/qemu_actions.py dblclick 300 278; sleep 2
python3 tests/qemu_actions.py capture "$D/f12-projekte.png"
python3 tests/qemu_actions.py click 600 692; sleep 2
python3 tests/qemu_actions.py capture "$D/f13-pasted.png"
fail_if_same "$D/f12-projekte.png" "$D/f13-pasted.png" "paste copies the folder into Projekte"
# Alt+Left back to Dokumente, Alt+Right forward, toolbar Zurueck again.
python3 tests/qemu_actions.py combo alt left; sleep 2
python3 tests/qemu_actions.py capture "$D/f14-alt-back.png"
fail_if_same "$D/f13-pasted.png" "$D/f14-alt-back.png" "Alt+Left goes back"
python3 tests/qemu_actions.py combo alt right; sleep 2
python3 tests/qemu_actions.py capture "$D/f15-alt-forward.png"
fail_if_same "$D/f14-alt-back.png" "$D/f15-alt-forward.png" "Alt+Right goes forward"
python3 tests/qemu_actions.py click 108 139; sleep 2
python3 tests/qemu_actions.py capture "$D/f16-toolbar-back.png"
fail_if_same "$D/f15-alt-forward.png" "$D/f16-toolbar-back.png" "Zurueck button goes back"
# Address bar: type /tmp and press Enter; Start button returns home.
python3 tests/qemu_actions.py click 580 139; sleep 1
for i in $(seq 1 24); do python3 tests/qemu_actions.py key backspace; sleep 0.06; done
python3 tests/qemu_actions.py type /tmp; sleep 0.5
python3 tests/qemu_actions.py capture "$D/f17-path-typed.png"
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/f18-tmp.png"
fail_if_same "$D/f17-path-typed.png" "$D/f18-tmp.png" "address bar opens /tmp"
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py capture "$D/f19-home-again.png"
fail_if_same "$D/f18-tmp.png" "$D/f19-home-again.png" "Start button returns to the home folder"
# Delete Berichte (Dokumente: Berichte row 0) into the trash with confirmation.
python3 tests/qemu_actions.py dblclick 300 278; sleep 2
python3 tests/qemu_actions.py click 300 248; sleep 1
python3 tests/qemu_actions.py click 698 692; sleep 1
python3 tests/qemu_actions.py capture "$D/f20-delete-confirm.png"
python3 tests/qemu_actions.py click 510 467; sleep 2
python3 tests/qemu_actions.py capture "$D/f21-deleted.png"
fail_if_same "$D/f20-delete-confirm.png" "$D/f21-deleted.png" "confirmed delete removes the folder from the list"
# Sidebar: Papierkorb shows Berichte; empty it with confirmation.
python3 tests/qemu_actions.py click 148 373; sleep 2
python3 tests/qemu_actions.py capture "$D/f22-trash.png"
python3 tests/qemu_actions.py click 156 692; sleep 1
python3 tests/qemu_actions.py capture "$D/f23-empty-confirm.png"
python3 tests/qemu_actions.py click 510 467; sleep 2
python3 tests/qemu_actions.py capture "$D/f24-trash-empty.png"
fail_if_same "$D/f23-empty-confirm.png" "$D/f24-trash-empty.png" "Papierkorb leeren empties the trash"
# Search: "rezept" finds nothing in Dokumente, with Unterordner on it finds
# Projekte/Rezept.txt.
python3 tests/qemu_actions.py click 148 229; sleep 2
python3 tests/qemu_actions.py dblclick 300 278; sleep 2
python3 tests/qemu_actions.py click 952 139; sleep 1
python3 tests/qemu_actions.py type rezept; sleep 1
python3 tests/qemu_actions.py capture "$D/f25-search-none.png"
python3 tests/qemu_actions.py click 1128 139; sleep 1
python3 tests/qemu_actions.py capture "$D/f26-search-recursive.png"
fail_if_same "$D/f25-search-none.png" "$D/f26-search-recursive.png" "Unterordner switch finds Projekte/Rezept.txt"
python3 tests/qemu_actions.py click 952 139; sleep 1
for i in 1 2 3 4 5 6; do python3 tests/qemu_actions.py key backspace; sleep 0.08; done
sleep 1
python3 tests/qemu_actions.py capture "$D/f27-search-cleared.png"
# Images: Bilder folder, rows are Muster.bmp (0), Muster.png (1), Verlauf.ppm (2);
# BMP, PNG and PPM all open in the image viewer.
python3 tests/qemu_actions.py click 148 301; sleep 2
python3 tests/qemu_actions.py capture "$D/f28-bilder.png"
python3 tests/qemu_actions.py dblclick 300 248; sleep 2
python3 tests/qemu_actions.py capture "$D/f29-bmp.png"
fail_if_same "$D/f28-bilder.png" "$D/f29-bmp.png" "BMP opens in the image viewer"
grep -qF 'valeos: files open name="Muster.bmp" view=2' "$D/live-serial.log" || { echo "BMP VIEW NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 120 139; sleep 2
python3 tests/qemu_actions.py dblclick 300 278; sleep 2
python3 tests/qemu_actions.py capture "$D/f29b-png.png"
fail_if_same "$D/f28-bilder.png" "$D/f29b-png.png" "PNG opens in the image viewer"
grep -qF 'valeos: files open name="Muster.png" view=2' "$D/live-serial.log" || { echo "PNG VIEW NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 120 139; sleep 2
python3 tests/qemu_actions.py dblclick 300 308; sleep 2
python3 tests/qemu_actions.py capture "$D/f30-ppm.png"
grep -qF 'valeos: files open name="Verlauf.ppm" view=2' "$D/live-serial.log" || { echo "PPM VIEW NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 120 139; sleep 2
# Close the Files window: back to the plain desktop.
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/f31-closed.png"
fail_if_same "$D/f30-ppm.png" "$D/f31-closed.png" "close button returns to the desktop"
