#!/bin/bash
# ValeOS live-system checks for the Files app (0.1.0-beta.7): open from the start
# menu, open folders, view a text file and images, unknown type message,
# new folder, rename, copy/paste, back/forward (button, Alt+arrow, address
# bar), multi-selection, context menu, delete to trash, empty trash, search
# with subfolders, second Files window, drag and drop between both windows,
# undo of copy and move (Ctrl+Z), selection range/toggle and selection kept
# across a reload, keyboard navigation (0.1.0-beta.6), trash view with original
# place and deletion time, "Endgueltig loeschen" per entry and "Papierkorb
# leeren" with clear questions, context menu by keyboard (Shift+F10, arrows,
# Enter, Esc) (0.1.0-beta.7), restore from the trash by context menu and trash
# size, image viewer zoom/rotate/next, text viewer scrolling, search and
# context menu by keyboard in Settings, Network and the search, narrow-window
# menu clamping (0.1.0-beta.8).
# Sourced by qemu-install.sh. Starts and ends on the plain desktop (bottom
# taskbar, default settings, no window open).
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
# Undo delete-to-trash (0.1.0-beta.5): Ctrl+Z brings Berichte back from the
# trash. It is then deleted again so the trash step below has something to
# empty.
python3 tests/qemu_actions.py combo ctrl z; sleep 3
python3 tests/qemu_actions.py capture "$D/u08-undo-trash.png"
fail_if_same "$D/f21-deleted.png" "$D/u08-undo-trash.png" "Ctrl+Z brings the folder back from the trash"
grep -qF 'valeos: files undo kind=trash n=1 ok=1 failed=0' "$D/live-serial.log" || { echo "UNDO TRASH NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 300 248; sleep 1
python3 tests/qemu_actions.py click 698 692; sleep 1
python3 tests/qemu_actions.py click 510 467; sleep 2
python3 tests/qemu_actions.py capture "$D/f21b-deleted-again.png"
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
# Drag and drop between two Files windows (0.1.0-beta.3). Window 1 shows
# Bilder (Muster.bmp row 0, Muster.png row 1). Opening Dateien again from the
# start menu adds a second, smaller window (480,200,736,536) with the home
# folder: Bilder row 0, Dokumente row 1, Downloads row 2.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type dateien; sleep 1
python3 tests/qemu_actions.py key ret; sleep 3
python3 tests/qemu_actions.py capture "$D/d00-two-windows.png"
fail_if_same "$D/f30-ppm.png" "$D/d00-two-windows.png" "second Dateien window opens"
# Move: drag Muster.bmp (row 0 of window 1, visible strip x=320, y=236) onto
# the empty lower area of window 2 (list below the rows) = home folder.
python3 tests/qemu_actions.py drag 320 236 900 600; sleep 3
python3 tests/qemu_actions.py capture "$D/d01-moved.png"
fail_if_same "$D/d00-two-windows.png" "$D/d01-moved.png" "drag moves the file out of Bilder"
grep -qF 'valeos: files dnd from="Bilder" to="valeos" n=1 copy=0 moved=1 failed=0' "$D/live-serial.log" || { echo "DRAG MOVE NOT LOGGED"; exit 1; }
# Same folder: drag Muster.png (row 0 after the move) onto the Bilder row of
# window 2 (row 0: y=352+14=366); nothing happens: the drop is rejected with
# a reject line and no new successful dnd line appears.
COUNT_BEFORE=$(grep -c 'valeos: files dnd from=' "$D/live-serial.log")
python3 tests/qemu_actions.py drag 320 236 800 366; sleep 3
python3 tests/qemu_actions.py capture "$D/d02-same-folder.png"
COUNT_AFTER=$(grep -c 'valeos: files dnd from=' "$D/live-serial.log")
[ "$COUNT_BEFORE" = "$COUNT_AFTER" ] || { echo "SAME FOLDER DROP DID SOMETHING"; exit 1; }
grep -qF 'valeos: files dnd reject reason="Quelle und Ziel sind derselbe Ordner."' "$D/live-serial.log" || { echo "SAME FOLDER DROP NOT REJECTED"; exit 1; }
# Copy: hold Ctrl and drag the remaining Muster.png onto the Downloads row of
# window 2 (row 2: y=352+60+14=426).
python3 tests/qemu_actions.py keydown ctrl; sleep 0.2
python3 tests/qemu_actions.py drag 320 236 800 426; sleep 3
python3 tests/qemu_actions.py keyup ctrl; sleep 0.5
python3 tests/qemu_actions.py capture "$D/d03-copied.png"
grep -qF 'valeos: files dnd from="Bilder" to="Downloads" n=1 copy=1 moved=1 failed=0' "$D/live-serial.log" || { echo "DRAG COPY NOT LOGGED"; exit 1; }
# Undo (0.1.0-beta.4): Ctrl+Z takes back the last copy, a second Ctrl+Z the
# move. Window 1 is active after the drag; its list is Bilder again with
# Muster.bmp (row 0) and Muster.png (row 1).
python3 tests/qemu_actions.py combo ctrl z; sleep 3
python3 tests/qemu_actions.py capture "$D/u01-undo-copy.png"
grep -qF 'valeos: files undo kind=copy n=1 ok=1 failed=0' "$D/live-serial.log" || { echo "UNDO COPY NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py combo ctrl z; sleep 3
python3 tests/qemu_actions.py capture "$D/u02-undo-move.png"
grep -qF 'valeos: files undo kind=move n=1 ok=1 failed=0' "$D/live-serial.log" || { echo "UNDO MOVE NOT LOGGED"; exit 1; }
fail_if_same "$D/u01-undo-copy.png" "$D/u02-undo-move.png" "undo of the move changes the list"
# Selection (0.1.0-beta.4): plain click selects one row, Shift+click the
# range, Ctrl+click toggles exactly that row. Each click logs the result.
python3 tests/qemu_actions.py click 320 236; sleep 1
python3 tests/qemu_actions.py capture "$D/u03-select-row.png"
grep -qF 'valeos: files sel count=1 anchor=0' "$D/live-serial.log" || { echo "PLAIN SELECT NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py click 320 266; sleep 0.5
python3 tests/qemu_actions.py keyup shift; sleep 0.5
python3 tests/qemu_actions.py capture "$D/u04-shift-range.png"
fail_if_same "$D/u03-select-row.png" "$D/u04-shift-range.png" "Shift+click extends the selection"
grep -qF 'valeos: files sel count=2 anchor=0' "$D/live-serial.log" || { echo "SHIFT RANGE NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py keydown ctrl; sleep 0.2
python3 tests/qemu_actions.py click 320 266; sleep 0.5
python3 tests/qemu_actions.py keyup ctrl; sleep 0.5
python3 tests/qemu_actions.py capture "$D/u05-ctrl-toggle.png"
grep -qF 'valeos: files sel count=1 anchor=1' "$D/live-serial.log" || { echo "CTRL TOGGLE NOT LOGGED"; exit 1; }
# The selection survives a reload: Kopieren + Einfuegen in the same folder
# fails (name exists) but reloads the list; Muster.bmp stays selected.
python3 tests/qemu_actions.py click 372 692; sleep 1
python3 tests/qemu_actions.py click 600 692; sleep 2
python3 tests/qemu_actions.py capture "$D/u06-selection-kept.png"
grep -qF 'valeos: files sel restored count=1' "$D/live-serial.log" || { echo "SELECTION NOT KEPT ON RELOAD"; exit 1; }
# Keyboard in the list (0.1.0-beta.6). Window 1 shows Bilder (Muster.bmp row 0,
# Muster.png row 1, Verlauf.ppm row 2). Pos1/Ende, Pfeil hoch/runter and
# Umschalt+Pfeil move the cursor row and select; Strg+A selects all; Enter
# opens the cursor row (Muster.png in the image viewer); Entf moves the
# selection to the trash with confirmation; Strg+Z brings it back.
python3 tests/qemu_actions.py key home; sleep 1
grep -qF 'valeos: files kb row=0 sel count=1 anchor=0' "$D/live-serial.log" || { echo "KB HOME NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key down; sleep 1
grep -qF 'valeos: files kb row=1 sel count=1 anchor=1' "$D/live-serial.log" || { echo "KB DOWN NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key down; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
grep -qF 'valeos: files kb row=2 sel count=2 anchor=1' "$D/live-serial.log" || { echo "KB SHIFT RANGE NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key end; sleep 1
grep -qF 'valeos: files kb row=2 sel count=1 anchor=2' "$D/live-serial.log" || { echo "KB END NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key up; sleep 1
grep -qF 'valeos: files kb row=1 sel count=1 anchor=1' "$D/live-serial.log" || { echo "KB UP NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py combo ctrl a; sleep 1
python3 tests/qemu_actions.py capture "$D/u09-kb-select-all.png"
grep -qF 'valeos: files sel all count=3' "$D/live-serial.log" || { echo "CTRL+A NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/u10-enter-open.png"
grep -qF 'valeos: files open name="Muster.png" view=2' "$D/live-serial.log" || { echo "ENTER OPEN NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 120 139; sleep 2
python3 tests/qemu_actions.py key home; sleep 1
python3 tests/qemu_actions.py key delete; sleep 1
python3 tests/qemu_actions.py capture "$D/u11-entf-confirm.png"
python3 tests/qemu_actions.py click 510 467; sleep 2
python3 tests/qemu_actions.py capture "$D/u12-entf-done.png"
fail_if_same "$D/u11-entf-confirm.png" "$D/u12-entf-done.png" "Entf moves the selected file to the trash"
TRASH_UNDOS_BEFORE=$(grep -c 'valeos: files undo kind=trash' "$D/live-serial.log")
python3 tests/qemu_actions.py combo ctrl z; sleep 3
python3 tests/qemu_actions.py capture "$D/u13-entf-undo.png"
fail_if_same "$D/u12-entf-done.png" "$D/u13-entf-undo.png" "Ctrl+Z brings the file back from the trash"
TRASH_UNDOS_AFTER=$(grep -c 'valeos: files undo kind=trash' "$D/live-serial.log")
[ "$TRASH_UNDOS_AFTER" -gt "$TRASH_UNDOS_BEFORE" ] || { echo "ENTF UNDO NOT LOGGED"; exit 1; }
# Ctrl+Shift+click adds a range (0.1.0-beta.5). Window 2 is brought to the
# front with a click on its title bar; its home list has Bilder (row 0),
# Dokumente (row 1), Downloads (row 2). Plain click on Downloads, Ctrl+click
# on Bilder, then Ctrl+Shift+click on Dokumente keeps the selection and adds
# rows 0..1: all three rows are selected, the anchor stays on Bilder.
python3 tests/qemu_actions.py click 900 215; sleep 1
python3 tests/qemu_actions.py click 800 426; sleep 1
grep -qF 'valeos: files sel count=1 anchor=2' "$D/live-serial.log" || { echo "WINDOW 2 SELECT NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py keydown ctrl; sleep 0.2
python3 tests/qemu_actions.py click 800 366; sleep 0.6
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py click 800 396; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.2
python3 tests/qemu_actions.py keyup ctrl; sleep 0.5
python3 tests/qemu_actions.py capture "$D/u07-ctrl-shift-add.png"
grep -qF 'valeos: files sel count=3 anchor=0' "$D/live-serial.log" || { echo "CTRL+SHIFT RANGE ADD NOT LOGGED"; exit 1; }
# Close window 2 (its close button at 480+16, 200+15), then window 1: back to
# the plain desktop.
python3 tests/qemu_actions.py click 500 215; sleep 2
python3 tests/qemu_actions.py capture "$D/d04-one-window.png"
fail_if_same "$D/d03-copied.png" "$D/d04-one-window.png" "closing the second Dateien window"
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/f31-closed.png"
fail_if_same "$D/d04-one-window.png" "$D/f31-closed.png" "close button returns to the desktop"
# Trash view and keyboard context menu (0.1.0-beta.7). Open Dateien again from
# the start menu search; it starts in the home folder (Bilder row 0, Dokumente
# row 1, Downloads row 2).
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type dateien; sleep 1
python3 tests/qemu_actions.py key ret; sleep 3
# The window reopens in the last folder (Bilder); Start goes back home.
python3 tests/qemu_actions.py click 244 139; sleep 2
# Delete Dokumente/Berichte into the trash: the trash keeps its original place
# and the deletion time.
python3 tests/qemu_actions.py dblclick 300 278; sleep 2
python3 tests/qemu_actions.py click 300 248; sleep 1
python3 tests/qemu_actions.py click 698 692; sleep 1
python3 tests/qemu_actions.py click 510 467; sleep 2
# Sidebar Papierkorb: the list shows name, original place and deletion time.
python3 tests/qemu_actions.py click 148 373; sleep 2
python3 tests/qemu_actions.py capture "$D/v01-trash-list.png"
TRASH_LINE=$(grep -m1 'valeos: files trash row=0' "$D/live-serial.log")
echo "$TRASH_LINE" | grep -qF 'name="Berichte"' || { echo "TRASH META NAME NOT LOGGED"; exit 1; }
echo "$TRASH_LINE" | grep -qF 'orig="/home/valeos/Dokumente/Berichte"' || { echo "TRASH META ORIG NOT LOGGED"; exit 1; }
echo "$TRASH_LINE" | grep -q 'when=""' && { echo "TRASH META TIME MISSING"; exit 1; }
echo "$TRASH_LINE" | grep -q 'when="-"' && { echo "TRASH META TIME MISSING"; exit 1; }
# Keyboard: Pos1 selects the first trash row, Umschalt+F10 opens the context
# menu (Oeffnen, Wiederherstellen, Endgueltig loeschen, Rueckgaengig).
python3 tests/qemu_actions.py key home; sleep 1
grep -qF 'valeos: files kb row=0 sel count=1 anchor=0' "$D/live-serial.log" || { echo "KB TRASH ROW NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py capture "$D/v02-ctx-key.png"
grep -qF 'valeos: files ctx key row=0 items=4' "$D/live-serial.log" || { echo "KB CONTEXT MENU NOT LOGGED"; exit 1; }
# Zweimal Pfeil runter waehlt "Endgueltig loeschen", Enter oeffnet die Rueckfrage.
python3 tests/qemu_actions.py key down; sleep 0.5
python3 tests/qemu_actions.py key down; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 1
python3 tests/qemu_actions.py capture "$D/v03-perm-confirm.png"
# Esc schliesst die Rueckfrage, nichts wird geloescht.
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/v04-perm-cancel.png"
fail_if_same "$D/v03-perm-confirm.png" "$D/v04-perm-cancel.png" "Esc closes the permanent delete question"
# Noch einmal: Umschalt+F10, zweimal runter, Enter, und mit "Ja, loeschen" bestaetigen.
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py key down; sleep 0.5
python3 tests/qemu_actions.py key down; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 1
python3 tests/qemu_actions.py capture "$D/v05-perm-armed.png"
python3 tests/qemu_actions.py click 510 467; sleep 2
python3 tests/qemu_actions.py capture "$D/v06-perm-done.png"
fail_if_same "$D/v05-perm-armed.png" "$D/v06-perm-done.png" "Endgueltig loeschen removes the trash entry"
grep -qF 'valeos: files trash delete n=1 ok=1' "$D/live-serial.log" || { echo "TRASH PERM DELETE NOT LOGGED"; exit 1; }
# Back to the home folder: delete Downloads into the trash, then empty the
# trash with the "Papierkorb leeren" button and confirm the clear question.
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py click 300 308; sleep 1
python3 tests/qemu_actions.py click 698 692; sleep 1
python3 tests/qemu_actions.py click 510 467; sleep 2
python3 tests/qemu_actions.py click 148 373; sleep 2
python3 tests/qemu_actions.py capture "$D/v07-trash-entry.png"
python3 tests/qemu_actions.py click 92 692; sleep 1
python3 tests/qemu_actions.py capture "$D/v08-empty-confirm.png"
python3 tests/qemu_actions.py click 510 467; sleep 2
python3 tests/qemu_actions.py capture "$D/v09-trash-empty.png"
fail_if_same "$D/v08-empty-confirm.png" "$D/v09-trash-empty.png" "Papierkorb leeren empties the trash"
grep -qF 'valeos: files trash empty n=1 ok=1' "$D/live-serial.log" || { echo "TRASH EMPTY NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/v10-closed.png"
fail_if_same "$D/v09-trash-empty.png" "$D/v10-closed.png" "close button returns to the desktop"

# ==== 0.1.0-beta.8 ====
# Open Dateien again from the start menu search; it reopens in the last folder
# (Papierkorb, empty). Start goes to the home folder: Bilder (row 0),
# Dokumente (row 1), Downloads (row 2), Langtext.txt (row 3, about 14 KiB
# for the text viewer).
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type dateien; sleep 1
python3 tests/qemu_actions.py key ret; sleep 3
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py capture "$D/x01-home-langtext.png"
# Trash: move Langtext.txt to the trash, open the trash; the status line shows
# the number of entries and the used space ("valeos: files trash size").
python3 tests/qemu_actions.py click 300 338; sleep 1
python3 tests/qemu_actions.py click 698 692; sleep 1
python3 tests/qemu_actions.py click 510 467; sleep 2
python3 tests/qemu_actions.py click 148 373; sleep 2
python3 tests/qemu_actions.py capture "$D/x02-trash-size.png"
TRASH_SIZE=$(grep 'valeos: files trash size' "$D/live-serial.log" | tail -1)
echo "$TRASH_SIZE" | grep -q 'n=1 bytes=' || { echo "TRASH SIZE NOT LOGGED"; exit 1; }
B1=$(echo "$TRASH_SIZE" | sed -n 's/.*bytes=\([0-9]*\).*/\1/p')
[ "$B1" -gt 8000 ] || { echo "TRASH SIZE BYTES WRONG"; exit 1; }
fail_if_same "$D/x01-home-langtext.png" "$D/x02-trash-size.png" "trash view shows the deleted file"
# Keyboard context menu in the trash: Oeffnen, Wiederherstellen, Endgueltig
# loeschen, Rueckgaengig. Down selects "Wiederherstellen", Enter restores the
# entry to its original place in the home folder.
python3 tests/qemu_actions.py key home; sleep 1
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py capture "$D/x03-trash-ctx.png"
grep -qF 'valeos: files ctx key row=0 items=4' "$D/live-serial.log" || { echo "TRASH KB MENU NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key down; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/x04-restored.png"
fail_if_same "$D/x03-trash-ctx.png" "$D/x04-restored.png" "Wiederherstellen removes the entry from the trash"
grep -qF 'valeos: files trash restore n=1 ok=1' "$D/live-serial.log" || { echo "TRASH RESTORE NOT LOGGED"; exit 1; }
# Home again: Langtext.txt is back. Double click opens the text viewer; the
# long file shows the start plus a hint, PageDown scrolls (log with y>0) and
# Esc leaves the viewer.
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py capture "$D/x05-home-restored.png"
fail_if_same "$D/x04-restored.png" "$D/x05-home-restored.png" "restored file is back in the home folder"
python3 tests/qemu_actions.py dblclick 300 338; sleep 2
python3 tests/qemu_actions.py capture "$D/x06-text-long.png"
grep -qF 'valeos: files text name="Langtext.txt" bytes=' "$D/live-serial.log" || { echo "TEXT LONG NOT LOGGED"; exit 1; }
grep -qF 'trunc=1' "$D/live-serial.log" || { echo "TEXT TRUNC NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key pgdn; sleep 1
python3 tests/qemu_actions.py key pgdn; sleep 1
python3 tests/qemu_actions.py capture "$D/x07-text-scrolled.png"
fail_if_same "$D/x06-text-long.png" "$D/x07-text-scrolled.png" "PageDown scrolls a long text file"
SCROLL_Y=$(grep 'valeos: files view scroll' "$D/live-serial.log" | tail -1 | sed -n 's/.*y=\([0-9-]*\).*/\1/p')
[ -n "$SCROLL_Y" ] && [ "$SCROLL_Y" -gt 0 ] || { echo "TEXT SCROLL NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key esc; sleep 2
python3 tests/qemu_actions.py capture "$D/x08-text-esc.png"
fail_if_same "$D/x07-text-scrolled.png" "$D/x08-text-esc.png" "Esc leaves the text viewer"
# Image viewer: Muster.bmp (row 0 in Bilder) is 24x14 pixels. Two clicks on
# "Vergroessern" (200 %), "Drehen" (90 degrees), "Naechstes Bild" (Muster.png),
# right arrow (Verlauf.ppm), then back to the list.
python3 tests/qemu_actions.py click 148 303; sleep 2
python3 tests/qemu_actions.py dblclick 300 248; sleep 2
python3 tests/qemu_actions.py capture "$D/x09-image.png"
grep -qF 'valeos: files open name="Muster.bmp" view=2 zoom=100 rot=0' "$D/live-serial.log" || { echo "IMAGE VIEW NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 234 139; sleep 1
python3 tests/qemu_actions.py click 234 139; sleep 1
python3 tests/qemu_actions.py capture "$D/x10-image-zoom.png"
fail_if_same "$D/x09-image.png" "$D/x10-image-zoom.png" "Vergroessern zooms the image"
grep -qF 'valeos: files image zoom=200 rot=0 w=48 h=28' "$D/live-serial.log" || { echo "IMAGE ZOOM NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 461 139; sleep 1
python3 tests/qemu_actions.py capture "$D/x11-image-rot.png"
fail_if_same "$D/x10-image-zoom.png" "$D/x11-image-rot.png" "Drehen rotates the image"
grep -qF 'valeos: files image zoom=200 rot=90 w=28 h=48' "$D/live-serial.log" || { echo "IMAGE ROTATE NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 569 139; sleep 2
python3 tests/qemu_actions.py capture "$D/x12-image-next.png"
fail_if_same "$D/x11-image-rot.png" "$D/x12-image-next.png" "Naechstes Bild opens Muster.png"
grep -qF 'valeos: files open name="Muster.png" view=2 zoom=100 rot=0' "$D/live-serial.log" || { echo "IMAGE NEXT NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key right; sleep 2
python3 tests/qemu_actions.py capture "$D/x13-image-next-key.png"
grep -qF 'valeos: files open name="Verlauf.ppm" view=2 zoom=100 rot=0' "$D/live-serial.log" || { echo "IMAGE NEXT KEY NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 120 139; sleep 2
python3 tests/qemu_actions.py capture "$D/x14-bilder-list.png"
fail_if_same "$D/x13-image-next-key.png" "$D/x14-bilder-list.png" "Zurueck returns to the image list"
# Narrow window (minimum width 429 px) at the right screen edge: the list
# context menu stays fully on screen (right <= 1272, bottom <= 744).
python3 tests/qemu_actions.py drag 1213 400 490 400; sleep 2
python3 tests/qemu_actions.py capture "$D/x15-narrow.png"
python3 tests/qemu_actions.py drag 300 90 1100 90; sleep 2
python3 tests/qemu_actions.py capture "$D/x16-narrow-right.png"
python3 tests/qemu_actions.py key home; sleep 1
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py capture "$D/x17-narrow-ctx.png"
CTX=$(grep 'valeos: ctx popup' "$D/live-serial.log" | tail -1)
echo "$CTX" | grep -q 'n=7 ' || { echo "NARROW CTX NOT LOGGED"; exit 1; }
RT=$(echo "$CTX" | sed -n 's/.*right=\([0-9]*\).*/\1/p')
BT=$(echo "$CTX" | sed -n 's/.*bottom=\([0-9]*\).*/\1/p')
[ -n "$RT" ] && [ "$RT" -le 1272 ] || { echo "NARROW CTX CUT OFF RIGHT"; exit 1; }
[ -n "$BT" ] && [ "$BT" -le 744 ] || { echo "NARROW CTX CUT OFF BOTTOM"; exit 1; }
python3 tests/qemu_actions.py key esc; sleep 1
# Close the narrow window (it sits at x=851): plain desktop again.
python3 tests/qemu_actions.py click 874 91; sleep 2
python3 tests/qemu_actions.py capture "$D/x18-desktop.png"
fail_if_same "$D/x17-narrow-ctx.png" "$D/x18-desktop.png" "close button closes the narrow window"
# Settings: context menu by keyboard (Uebernehmen, Vorschau verwerfen,
# Schliessen). Open with a double click on the desktop icon.
python3 tests/qemu_actions.py dblclick 66 273; sleep 2
python3 tests/qemu_actions.py capture "$D/x19-settings.png"
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py capture "$D/x20-settings-ctx.png"
grep -qF 'valeos: win ctx key win=3 items=3' "$D/live-serial.log" || { echo "SETTINGS CTX NOT LOGGED"; exit 1; }
# Down selects "Vorschau verwerfen", Enter runs it.
python3 tests/qemu_actions.py key down; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 1
grep -qF 'valeos: settings revert' "$D/live-serial.log" || { echo "SETTINGS REVERT NOT LOGGED"; exit 1; }
# Narrow settings window at the right screen edge: the menu is clamped.
python3 tests/qemu_actions.py drag 1213 400 490 400; sleep 2
python3 tests/qemu_actions.py drag 300 90 1100 90; sleep 2
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py capture "$D/x21-settings-narrow-ctx.png"
CTX=$(grep 'valeos: ctx popup' "$D/live-serial.log" | tail -1)
echo "$CTX" | grep -q 'n=3 ' || { echo "SETTINGS NARROW CTX NOT LOGGED"; exit 1; }
RT=$(echo "$CTX" | sed -n 's/.*right=\([0-9]*\).*/\1/p')
BT=$(echo "$CTX" | sed -n 's/.*bottom=\([0-9]*\).*/\1/p')
[ -n "$RT" ] && [ "$RT" -le 1272 ] || { echo "SETTINGS CTX CUT OFF RIGHT"; exit 1; }
[ -n "$BT" ] && [ "$BT" -le 744 ] || { echo "SETTINGS CTX CUT OFF BOTTOM"; exit 1; }
# Home, Enter runs "Uebernehmen": the settings are saved.
SET_BEFORE=$(grep -c 'valeos: settings saved to' "$D/live-serial.log")
python3 tests/qemu_actions.py key home; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
SET_AFTER=$(grep -c 'valeos: settings saved to' "$D/live-serial.log")
[ "$SET_AFTER" -gt "$SET_BEFORE" ] || { echo "SETTINGS APPLY VIA MENU NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py capture "$D/x22-settings-applied.png"
# Shift+F10, Ende selects "Schliessen", Enter closes the window.
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py key end; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/x23-settings-closed.png"
grep 'valeos: ctx key run' "$D/live-serial.log" | tail -1 | grep -qF 'item=2' || { echo "SETTINGS CLOSE VIA MENU NOT LOGGED"; exit 1; }
# Network: open from the start menu search, context menu by keyboard
# (Aktualisieren, Schliessen).
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type netzwerk; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/x24-network.png"
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py capture "$D/x25-network-ctx.png"
grep -qF 'valeos: win ctx key win=5 items=2' "$D/live-serial.log" || { echo "NETWORK CTX NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key ret; sleep 1
grep 'valeos: ctx key run' "$D/live-serial.log" | tail -1 | grep -qF 'item=0' || { echo "NETWORK REFRESH VIA MENU NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py key end; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/x26-network-closed.png"
grep 'valeos: ctx key run' "$D/live-serial.log" | tail -1 | grep -qF 'item=1' || { echo "NETWORK CLOSE VIA MENU NOT LOGGED"; exit 1; }
fail_if_same "$D/x25-network-ctx.png" "$D/x26-network-closed.png" "Schliessen via menu closes the network window"
# Start menu search: no hits (xyz), empty query (tiles), many hits (e) and the
# context menu (Oeffnen, Suche leeren) by keyboard.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type xyz; sleep 1
python3 tests/qemu_actions.py capture "$D/x27-search-none.png"
python3 tests/qemu_actions.py key backspace; sleep 0.4
python3 tests/qemu_actions.py key backspace; sleep 0.4
python3 tests/qemu_actions.py key backspace; sleep 1
python3 tests/qemu_actions.py capture "$D/x28-search-empty.png"
fail_if_same "$D/x27-search-none.png" "$D/x28-search-empty.png" "empty search shows the tiles again"
python3 tests/qemu_actions.py type e; sleep 1
python3 tests/qemu_actions.py capture "$D/x29-search-many.png"
fail_if_same "$D/x28-search-empty.png" "$D/x29-search-many.png" "many hits show the result list"
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py capture "$D/x30-search-ctx.png"
grep -qF 'valeos: start ctx key items=2' "$D/live-serial.log" || { echo "START CTX NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key end; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 1
python3 tests/qemu_actions.py capture "$D/x31-search-cleared.png"
fail_if_same "$D/x29-search-many.png" "$D/x31-search-cleared.png" "Suche leeren shows the tiles again"
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/x32-desktop.png"
fail_if_same "$D/x31-search-cleared.png" "$D/x32-desktop.png" "Esc closes the start menu"
# Files search: hits (e), empty input (all entries), no hits (xyz) and the
# context menu by keyboard from the search field.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type dateien; sleep 1
python3 tests/qemu_actions.py key ret; sleep 3
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py click 952 139; sleep 1
python3 tests/qemu_actions.py type e; sleep 1.5
python3 tests/qemu_actions.py capture "$D/x33-files-search.png"
grep -qF 'valeos: files search q="e" hits=9' "$D/live-serial.log" || { echo "FILES SEARCH HITS NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py capture "$D/x34-files-search-ctx.png"
grep -qF 'valeos: files ctx key row=0 items=7' "$D/live-serial.log" || { echo "FILES SEARCH CTX NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py click 952 139; sleep 0.8
python3 tests/qemu_actions.py key backspace; sleep 1.2
python3 tests/qemu_actions.py capture "$D/x35-files-search-empty.png"
grep -qF 'valeos: files search q="" hits=4' "$D/live-serial.log" || { echo "FILES SEARCH EMPTY NOT LOGGED"; exit 1; }
fail_if_same "$D/x33-files-search.png" "$D/x35-files-search-empty.png" "empty search shows all entries"
python3 tests/qemu_actions.py type xyz; sleep 1.5
python3 tests/qemu_actions.py capture "$D/x36-files-search-none.png"
grep -qF 'valeos: files search q="xyz" hits=0' "$D/live-serial.log" || { echo "FILES SEARCH NONE NOT LOGGED"; exit 1; }
fail_if_same "$D/x35-files-search-empty.png" "$D/x36-files-search-none.png" "no hits shows the empty message"
python3 tests/qemu_actions.py key backspace; sleep 0.4
python3 tests/qemu_actions.py key backspace; sleep 0.4
python3 tests/qemu_actions.py key backspace; sleep 1.2
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/x37-desktop.png"
fail_if_same "$D/x36-files-search-none.png" "$D/x37-desktop.png" "close button returns to the desktop"

# ==== 0.1.0-beta.9 ====
# Settings with the taskbar at the top: the keyboard context menu keeps its
# anchor near the top of the window (y=120) instead of jumping to the work
# area top. Then the taskbar goes back to the bottom.
python3 tests/qemu_actions.py dblclick 66 273; sleep 2
python3 tests/qemu_actions.py capture "$D/y01-settings.png"
python3 tests/qemu_actions.py click 364 428; sleep 1
python3 tests/qemu_actions.py click 914 594; sleep 1
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py capture "$D/y02-settings-ctx-topbar.png"
CTX=$(grep 'valeos: ctx popup' "$D/live-serial.log" | tail -1)
echo "$CTX" | grep -q 'n=3 ' || { echo "TOPBAR CTX NOT LOGGED"; exit 1; }
CY=$(echo "$CTX" | sed -n 's/.* y=\([0-9]*\).*/\1/p')
[ -n "$CY" ] && [ "$CY" -eq 120 ] || { echo "TOPBAR CTX ANCHOR LOST: $CTX"; exit 1; }
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py click 176 428; sleep 1
python3 tests/qemu_actions.py click 914 594; sleep 1
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/y03-desktop.png"
# Settings text fields: only one focus border, and the menu key still opens
# the context menu after clicking the user name field.
python3 tests/qemu_actions.py dblclick 66 273; sleep 2
python3 tests/qemu_actions.py click 634 172; sleep 1
python3 tests/qemu_actions.py click 228 247; sleep 1
python3 tests/qemu_actions.py capture "$D/y04-settings-account-field.png"
CTX_BEFORE=$(grep -c 'valeos: win ctx key win=3' "$D/live-serial.log")
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py capture "$D/y05-settings-account-ctx.png"
CTX_AFTER=$(grep -c 'valeos: win ctx key win=3' "$D/live-serial.log")
[ "$CTX_AFTER" -gt "$CTX_BEFORE" ] || { echo "SETTINGS FIELD BLOCKS MENU KEY"; exit 1; }
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py click 87 91; sleep 2
# Start menu, empty query: "Oeffnen" in the context menu opens nothing; the
# start menu stays open.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py capture "$D/y06-start-tiles.png"
python3 tests/qemu_actions.py keydown shift; sleep 0.2
python3 tests/qemu_actions.py key f10; sleep 0.6
python3 tests/qemu_actions.py keyup shift; sleep 0.3
python3 tests/qemu_actions.py capture "$D/y07-start-ctx-empty.png"
python3 tests/qemu_actions.py key ret; sleep 1
python3 tests/qemu_actions.py capture "$D/y08-start-stays.png"
# Compare only the start menu area: the clock in the top bar may tick between
# the two captures.
if python3 tests/qemu_actions.py region_changed "$D/y06-start-tiles.png" "$D/y08-start-stays.png" 0 0 510 745 50; then
  echo "CLICK NOT REGISTERED: Oeffnen without a search hit keeps the start menu"; exit 1
fi
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/y09-desktop.png"
python3 tests/qemu_actions.py region_changed "$D/y08-start-stays.png" "$D/y09-desktop.png" 0 0 510 745 50 || { echo "ESC DID NOT CLOSE THE START MENU"; exit 1; }
# Close the Files window left over from the earlier checks: the steps below use
# exactly one fresh window at the default place.
python3 tests/qemu_actions.py click 504 222; sleep 2
python3 tests/qemu_actions.py capture "$D/y09b-desktop-clean.png"
# Files: a search hit is renamed in place. Home: Bilder (0), Dokumente (1),
# Downloads (2), Langtext.txt (3).
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type dateien; sleep 1
python3 tests/qemu_actions.py key ret; sleep 3
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py click 952 139; sleep 1
python3 tests/qemu_actions.py type lang; sleep 1.5
python3 tests/qemu_actions.py capture "$D/y10-search-lang.png"
grep 'valeos: files search q="lang"' "$D/live-serial.log" | tail -1 | grep -qF 'hits=1' || { echo "SEARCH LANG HIT MISSING"; exit 1; }
python3 tests/qemu_actions.py click 300 248; sleep 1
python3 tests/qemu_actions.py click 262 692; sleep 1
python3 tests/qemu_actions.py capture "$D/y11-rename-dialog.png"
for i in $(seq 1 14); do python3 tests/qemu_actions.py key backspace; sleep 0.08; done
python3 tests/qemu_actions.py type Brief.txt; sleep 0.5
python3 tests/qemu_actions.py capture "$D/y12-rename-typed.png"
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/y13-renamed.png"
grep -qF 'valeos: notify app="Dateien" kind=1' "$D/live-serial.log" || { echo "RENAME NOT NOTIFIED"; exit 1; }
# Clear the search: the home folder still has 4 entries (no stray file).
python3 tests/qemu_actions.py click 952 139; sleep 0.8
for i in $(seq 1 8); do python3 tests/qemu_actions.py key backspace; sleep 0.08; done
sleep 1.5
python3 tests/qemu_actions.py capture "$D/y14-search-cleared.png"
grep 'valeos: files search q=""' "$D/live-serial.log" | tail -1 | grep -qF 'hits=4' || { echo "HOME LIST CHANGED AFTER RENAME"; exit 1; }
# The new name is found in the same folder.
python3 tests/qemu_actions.py type brief; sleep 1.5
python3 tests/qemu_actions.py capture "$D/y14b-search-brief.png"
grep 'valeos: files search q="brief"' "$D/live-serial.log" | tail -1 | grep -qF 'hits=1' || { echo "RENAMED FILE NOT FOUND BY SEARCH"; exit 1; }
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/y15-desktop.png"

# ==== 0.1.0-beta.10 ====
# Plain desktop, home with Bilder (0), Dokumente (1), Downloads (2),
# Brief.txt (3), empty trash. Open Dateien in a fresh default window.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type dateien; sleep 1
python3 tests/qemu_actions.py key ret; sleep 3
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py capture "$D/z01-home.png"
# Start -> Dateien again opens the second Files window at (480,200) in front.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type dateien; sleep 1
python3 tests/qemu_actions.py key ret; sleep 3
python3 tests/qemu_actions.py capture "$D/z02-two-windows.png"
grep 'valeos: win focus id=' "$D/live-serial.log" | tail -1 | grep -qF 'id=7' || { echo "SECOND FILES WINDOW NOT FOCUSED"; exit 1; }
# Move the second window by its title bar: (480,200) -> (0,100).
python3 tests/qemu_actions.py drag 900 220 300 120; sleep 1
python3 tests/qemu_actions.py capture "$D/z03-second-moved.png"
# Taskbar "Dateien" brings the first window to the front (stacking).
python3 tests/qemu_actions.py click 190 776; sleep 1
python3 tests/qemu_actions.py capture "$D/z04-first-front.png"
grep 'valeos: win focus id=' "$D/live-serial.log" | tail -1 | grep -qF 'id=6' || { echo "FIRST WINDOW NOT FOCUSED"; exit 1; }
# Taskbar "Dateien 2" brings the second window back to the front.
python3 tests/qemu_actions.py click 390 776; sleep 1
python3 tests/qemu_actions.py capture "$D/z05-second-front.png"
grep 'valeos: win focus id=' "$D/live-serial.log" | tail -1 | grep -qF 'id=7' || { echo "SECOND WINDOW NOT FOCUSED"; exit 1; }
# Move the second window to the right: (0,100) -> (544,40).
python3 tests/qemu_actions.py drag 300 120 1000 60; sleep 1
python3 tests/qemu_actions.py capture "$D/z06-second-right.png"
# Move the first window a little: (64,68) -> (128,108), clamped to the edge.
python3 tests/qemu_actions.py drag 200 90 300 140; sleep 1
python3 tests/qemu_actions.py capture "$D/z07-first-moved.png"
# Close "Dateien 2": its close button is now at (567,63).
python3 tests/qemu_actions.py click 567 63; sleep 2
python3 tests/qemu_actions.py capture "$D/z08-second-closed.png"
# Pull the remaining window to the right screen edge: it snaps right.
python3 tests/qemu_actions.py drag 500 130 1276 400; sleep 2
python3 tests/qemu_actions.py capture "$D/z09-snap-right.png"
SNAP=$(grep 'valeos: win snap' "$D/live-serial.log" | tail -1)
echo "$SNAP" | grep -qF 'id=6 edge=2 x=640 y=30 w=640 h=722' || { echo "SNAP RIGHT NOT LOGGED: $SNAP"; exit 1; }
# Pull it to the left screen edge: it snaps left.
python3 tests/qemu_actions.py drag 900 50 3 300; sleep 2
python3 tests/qemu_actions.py capture "$D/z10-snap-left.png"
SNAP=$(grep 'valeos: win snap' "$D/live-serial.log" | tail -1)
echo "$SNAP" | grep -qF 'id=6 edge=1 x=0 y=30 w=640 h=722' || { echo "SNAP LEFT NOT LOGGED: $SNAP"; exit 1; }
# Pull it to the top edge: it maximizes.
python3 tests/qemu_actions.py drag 300 50 600 29; sleep 2
python3 tests/qemu_actions.py capture "$D/z11-snap-max.png"
SNAP=$(grep 'valeos: win snap' "$D/live-serial.log" | tail -1)
echo "$SNAP" | grep -qF 'id=6 edge=3 x=0 y=30 w=1280 h=722' || { echo "SNAP MAX NOT LOGGED: $SNAP"; exit 1; }
# Pull the maximized window away from the edge: it floats again at (128,108).
python3 tests/qemu_actions.py drag 600 50 800 250; sleep 2
python3 tests/qemu_actions.py capture "$D/z12-unsnapped.png"
# Close it at its new place (128+23, 108+23).
python3 tests/qemu_actions.py click 151 131; sleep 2
python3 tests/qemu_actions.py capture "$D/z13-desktop-clean.png"
# Fresh default window, home folder.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type dateien; sleep 1
python3 tests/qemu_actions.py key ret; sleep 3
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py capture "$D/z14-home.png"
# Delete dialog: Esc closes it without deleting; Enter confirms "Ja, loeschen".
python3 tests/qemu_actions.py click 300 338; sleep 1
python3 tests/qemu_actions.py click 698 692; sleep 1
python3 tests/qemu_actions.py capture "$D/z15-delete-dialog.png"
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/z16-delete-cancel.png"
fail_if_same "$D/z15-delete-dialog.png" "$D/z16-delete-cancel.png" "Esc closes the delete dialog"
grep -qF 'valeos: files dialog cancel mode=3' "$D/live-serial.log" || { echo "DIALOG CANCEL NOT LOGGED"; exit 1; }
NOTE_BEFORE=$(grep -c 'valeos: notify app="Dateien" kind=1' "$D/live-serial.log")
python3 tests/qemu_actions.py click 698 692; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/z17-deleted.png"
NOTE_AFTER=$(grep -c 'valeos: notify app="Dateien" kind=1' "$D/live-serial.log")
[ "$NOTE_AFTER" -gt "$NOTE_BEFORE" ] || { echo "DELETE WITH ENTER NOT NOTIFIED"; exit 1; }
# Papierkorb: Brief.txt keeps its original place; Wiederherstellen brings it back.
python3 tests/qemu_actions.py click 148 373; sleep 2
python3 tests/qemu_actions.py capture "$D/z18-trash.png"
TRASH_LINE=$(grep 'valeos: files trash row=0' "$D/live-serial.log" | tail -1)
echo "$TRASH_LINE" | grep -qF 'name="Brief.txt"' || { echo "TRASH META NAME MISSING: $TRASH_LINE"; exit 1; }
echo "$TRASH_LINE" | grep -qF 'orig="/home/valeos/Brief.txt"' || { echo "TRASH META ORIG MISSING: $TRASH_LINE"; exit 1; }
python3 tests/qemu_actions.py click 300 248; sleep 1
python3 tests/qemu_actions.py click 556 692; sleep 2
python3 tests/qemu_actions.py capture "$D/z19-restored.png"
grep 'valeos: files trash restore' "$D/live-serial.log" | tail -1 | grep -qF 'n=1 ok=1' || { echo "RESTORE BRIEF NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 244 139; sleep 2
# Trash with subfolders: Kiste -> Innen, delete Innen, then delete Kiste.
# Restoring Innen first recreates the missing folder Kiste.
python3 tests/qemu_actions.py click 134 692; sleep 1
python3 tests/qemu_actions.py type Kiste; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/z20-kiste-created.png"
python3 tests/qemu_actions.py dblclick 300 338; sleep 2
python3 tests/qemu_actions.py capture "$D/z21-kiste-open.png"
grep 'valeos: files open dir=' "$D/live-serial.log" | tail -1 | grep -qF 'dir="Kiste"' || { echo "KISTE NOT OPENED"; exit 1; }
python3 tests/qemu_actions.py click 134 692; sleep 1
python3 tests/qemu_actions.py type Innen; sleep 0.5
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py click 300 248; sleep 1
python3 tests/qemu_actions.py click 698 692; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/z22-innen-deleted.png"
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py click 300 338; sleep 1
python3 tests/qemu_actions.py click 698 692; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/z23-kiste-deleted.png"
python3 tests/qemu_actions.py click 148 373; sleep 2
python3 tests/qemu_actions.py capture "$D/z24-trash-two.png"
TRASH_LINE=$(grep 'valeos: files trash row=0' "$D/live-serial.log" | tail -1)
echo "$TRASH_LINE" | grep -qF 'name="Innen"' || { echo "TRASH INNEN ROW MISSING: $TRASH_LINE"; exit 1; }
echo "$TRASH_LINE" | grep -qF 'orig="/home/valeos/Kiste/Innen"' || { echo "TRASH INNEN ORIG MISSING: $TRASH_LINE"; exit 1; }
python3 tests/qemu_actions.py click 300 248; sleep 1
python3 tests/qemu_actions.py click 556 692; sleep 2
python3 tests/qemu_actions.py capture "$D/z25-innen-restored.png"
grep 'valeos: files trash restore' "$D/live-serial.log" | tail -1 | grep -qF 'n=1 ok=1' || { echo "RESTORE INNEN NOT LOGGED"; exit 1; }
# Home: Kiste is back; opening it shows the restored Innen.
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py capture "$D/z26-home-kiste-back.png"
python3 tests/qemu_actions.py dblclick 300 338; sleep 2
python3 tests/qemu_actions.py capture "$D/z27-kiste-recreated.png"
grep 'valeos: files open dir=' "$D/live-serial.log" | tail -1 | grep -qF 'dir="Kiste"' || { echo "KISTE NOT RECREATED"; exit 1; }
# Back home, delete Kiste (now with Innen inside) again; the trash then holds
# the old empty "Kiste" and "Kiste (2)".
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py click 300 338; sleep 1
python3 tests/qemu_actions.py click 698 692; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py click 148 373; sleep 2
python3 tests/qemu_actions.py capture "$D/z28-trash-two-kiste.png"
# Papierkorb leeren: Esc closes the question, Enter confirms it.
python3 tests/qemu_actions.py click 92 692; sleep 1
python3 tests/qemu_actions.py capture "$D/z29-empty-confirm.png"
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/z30-empty-cancel.png"
fail_if_same "$D/z29-empty-confirm.png" "$D/z30-empty-cancel.png" "Esc closes the empty trash question"
grep -qF 'valeos: files dialog cancel mode=4' "$D/live-serial.log" || { echo "EMPTY DIALOG CANCEL NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 92 692; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/z31-trash-empty.png"
grep 'valeos: files trash empty' "$D/live-serial.log" | tail -1 | grep -qF 'n=2 ok=2' || { echo "TRASH EMPTY NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py capture "$D/z32-home-clean.png"
# Clipboard: Kopieren shows "1 kopiert" in amber; Esc cancels the pending
# copy; Einfuegen then reports the empty clipboard.
python3 tests/qemu_actions.py click 300 338; sleep 1
python3 tests/qemu_actions.py click 372 692; sleep 1
python3 tests/qemu_actions.py capture "$D/z33-copied.png"
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/z34-copy-cancelled.png"
fail_if_same "$D/z33-copied.png" "$D/z34-copy-cancelled.png" "Esc cancels the pending copy"
grep -qF 'valeos: files clip clear cut=0' "$D/live-serial.log" || { echo "CLIP CLEAR NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 600 692; sleep 1.5
python3 tests/qemu_actions.py capture "$D/z35-paste-empty.png"
# Long folder name with umlauts, spaces and brackets: create, search, open,
# delete to the trash and empty it again.
python3 tests/qemu_actions.py click 134 692; sleep 1
python3 tests/qemu_actions.py type "Übung (Größe) mit einem sehr langen Namen für die Ablage"; sleep 0.5
python3 tests/qemu_actions.py capture "$D/z36-long-typed.png"
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/z37-long-folder.png"
python3 tests/qemu_actions.py click 952 139; sleep 1
python3 tests/qemu_actions.py type "ung ("; sleep 1.5
python3 tests/qemu_actions.py capture "$D/z38-search-special.png"
grep 'valeos: files search q="ung ("' "$D/live-serial.log" | tail -1 | grep -qF 'hits=1' || { echo "SPECIAL SEARCH NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 952 139; sleep 0.8
for i in $(seq 1 5); do python3 tests/qemu_actions.py key backspace; sleep 0.08; done
sleep 1.5
python3 tests/qemu_actions.py capture "$D/z39-search-cleared.png"
grep 'valeos: files search q=""' "$D/live-serial.log" | tail -1 | grep -qF 'hits=5' || { echo "HOME ENTRIES AFTER LONG FOLDER WRONG"; exit 1; }
python3 tests/qemu_actions.py dblclick 300 338; sleep 2
python3 tests/qemu_actions.py capture "$D/z40-long-open.png"
grep 'valeos: files open dir=' "$D/live-serial.log" | tail -1 | grep -qF 'dir="Übung (Größe) mit einem sehr langen Namen für die Ablage"' || { echo "LONG FOLDER NOT OPENED"; exit 1; }
python3 tests/qemu_actions.py click 244 139; sleep 2
python3 tests/qemu_actions.py click 300 338; sleep 1
python3 tests/qemu_actions.py click 698 692; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py click 148 373; sleep 2
python3 tests/qemu_actions.py capture "$D/z41-trash-long.png"
TRASH_LINE=$(grep 'valeos: files trash row=0' "$D/live-serial.log" | tail -1)
echo "$TRASH_LINE" | grep -qF 'Übung (Größe) mit' || { echo "LONG TRASH NAME MISSING: $TRASH_LINE"; exit 1; }
python3 tests/qemu_actions.py click 92 692; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/z42-trash-empty-again.png"
python3 tests/qemu_actions.py click 244 139; sleep 2
# Very many entries: the first system folder with at least 300 rows (the
# live ISO has no folder above 512; /usr/bin has 320). End jumps to the
# last row, where the zebra rows show.
LIST=""
for DIR in /usr/bin /usr/lib /usr/sbin /etc /usr/share; do
  python3 tests/qemu_actions.py click 580 139; sleep 1
  for i in $(seq 1 16); do python3 tests/qemu_actions.py key backspace; sleep 0.06; done
  python3 tests/qemu_actions.py type "$DIR"; sleep 0.5
  python3 tests/qemu_actions.py key ret; sleep 4
  LIST=$(grep 'valeos: files list' "$D/live-serial.log" | tail -1)
  echo "$DIR -> $LIST"
  echo "$LIST" | grep -Eq 'n=[3-9][0-9][0-9] trunc=' && break
done
python3 tests/qemu_actions.py capture "$D/z43-many-files.png"
echo "$LIST" | grep -Eq 'n=[3-9][0-9][0-9] trunc=' || { echo "LONG LIST NOT LOGGED: $LIST"; exit 1; }
python3 tests/qemu_actions.py key end; sleep 4
python3 tests/qemu_actions.py capture "$D/z44-many-files-end.png"
fail_if_same "$D/z43-many-files.png" "$D/z44-many-files-end.png" "End jumps to the last row of a long list"
python3 tests/qemu_actions.py click 244 139; sleep 3
python3 tests/qemu_actions.py capture "$D/z45-home-again.png"
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/z46-desktop.png"

# ---- 0.1.0-beta.11: settings app (theme, taskbar size, notifications), recent
# apps, quarter snap by drag and the Alt+Tab switcher with window previews ----
# Settings opens through the start search: typing filters, Enter starts the
# first hit; the app lands at the top of the recent list.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type einst; sleep 1
python3 tests/qemu_actions.py capture "$D/z47-search-settings.png"
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py capture "$D/z48-settings-open.png"
grep -qF 'valeos: recent app=3 top=3' "$D/live-serial.log" || { echo "RECENT SETTINGS NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 146 172; sleep 1
# Light theme preview (Hell at 325,240), then large taskbar (Gross at 759,430).
python3 tests/qemu_actions.py click 325 240; sleep 1
python3 tests/qemu_actions.py capture "$D/z49-settings-light.png"
grep -qF 'valeos: theme light=1 mode=1' "$D/live-serial.log" || { echo "LIGHT THEME NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 759 430; sleep 1
python3 tests/qemu_actions.py capture "$D/z50-settings-taskbar-large.png"
grep -qF 'valeos: taskbar h=60' "$D/live-serial.log" || { echo "LARGE TASKBAR NOT LOGGED"; exit 1; }
# Automatic theme follows the clock (light 7..18, dark otherwise).
python3 tests/qemu_actions.py click 502 240; sleep 1
grep -Eq 'valeos: theme light=[01] mode=2' "$D/live-serial.log" || { echo "AUTO THEME NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 914 594; sleep 1
python3 tests/qemu_actions.py capture "$D/z51-settings-applied.png"
grep -qF 'valeos: settings saved to' "$D/live-serial.log" || { echo "SETTINGS NOT SAVED (beta.11)"; exit 1; }
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/z52-desktop-large-taskbar.png"
# Notifications off on the sound page, applied and saved.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type einst; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py click 390 172; sleep 1
python3 tests/qemu_actions.py click 280 444; sleep 1
python3 tests/qemu_actions.py capture "$D/z53-notify-off.png"
python3 tests/qemu_actions.py click 914 594; sleep 1
grep 'valeos: settings saved to' "$D/live-serial.log" | tail -1 | grep -qF 'notify=0' || { echo "NOTIFY OFF NOT SAVED"; exit 1; }
python3 tests/qemu_actions.py click 87 91; sleep 2
# With notifications off, minimizing a window is not announced.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type system; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py click 196 770; sleep 1
python3 tests/qemu_actions.py capture "$D/z54-notify-blocked.png"
grep -qF 'valeos: notify blocked app="Fenster"' "$D/live-serial.log" || { echo "NOTIFY BLOCKED NOT LOGGED"; exit 1; }
# Restore System from the taskbar and close it.
python3 tests/qemu_actions.py click 196 770; sleep 1
python3 tests/qemu_actions.py click 87 91; sleep 2
# Reset to defaults: dark theme, medium taskbar, notifications allowed again.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type einst; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py click 756 172; sleep 1
python3 tests/qemu_actions.py click 258 353; sleep 1
python3 tests/qemu_actions.py capture "$D/z55-reset-armed.png"
python3 tests/qemu_actions.py click 258 353; sleep 1
python3 tests/qemu_actions.py capture "$D/z56-reset-done.png"
python3 tests/qemu_actions.py click 87 91; sleep 2
# Dock by dragging the title bar: left half, then top-right quarter, then
# bottom-left quarter. The drop zone in the corner wins over the edge.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type system; sleep 1
python3 tests/qemu_actions.py key ret; sleep 2
python3 tests/qemu_actions.py drag 600 90 4 300; sleep 1
python3 tests/qemu_actions.py capture "$D/z57-snap-left.png"
grep -qF 'valeos: win snap id=1 edge=1 x=0 y=30 w=640 h=722' "$D/live-serial.log" || { echo "SNAP LEFT NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py drag 300 50 1276 40; sleep 1
python3 tests/qemu_actions.py capture "$D/z58-snap-quarter-tr.png"
grep -qF 'valeos: win snap id=1 edge=5 x=640 y=30 w=640 h=361' "$D/live-serial.log" || { echo "SNAP QUARTER TR NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py drag 900 50 10 750; sleep 1
python3 tests/qemu_actions.py capture "$D/z59-snap-quarter-bl.png"
grep -qF 'valeos: win snap id=1 edge=6 x=0 y=391 w=640 h=361' "$D/live-serial.log" || { echo "SNAP QUARTER BL NOT LOGGED"; exit 1; }
# Alt+Tab: open a second window, hold Alt, press Tab for the switcher with
# previews, release Alt to switch to the previous window.
python3 tests/qemu_actions.py click 48 776; sleep 2
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type dateien; sleep 1
python3 tests/qemu_actions.py key ret; sleep 3
grep -qF 'valeos: recent app=5 top=5' "$D/live-serial.log" || { echo "RECENT DATEIEN NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py keydown alt; sleep 0.4
python3 tests/qemu_actions.py key tab; sleep 1
python3 tests/qemu_actions.py capture "$D/z60-alttab.png"
python3 tests/qemu_actions.py keyup alt; sleep 1.5
python3 tests/qemu_actions.py capture "$D/z61-alttab-switched.png"
grep 'valeos: win focus id=' "$D/live-serial.log" | tail -1 | grep -qF 'id=1' || { echo "ALT TAB DID NOT FOCUS SYSTEM"; exit 1; }
# Close both windows and return to the plain desktop (defaults restored).
python3 tests/qemu_actions.py click 23 412; sleep 2
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/z62-desktop.png"

# ---- 0.1.0-beta.12: top bar (network, volume, mute), quick panel, calendar ----
# Defaults are back (dark, taskbar bottom, 48 px). The network area of the top
# bar opens the quick panel: network status, volume, theme, notifications.
python3 tests/qemu_actions.py click 720 15; sleep 1
python3 tests/qemu_actions.py capture "$D/z63-quick-dark.png"
fail_if_same "$D/z62-desktop.png" "$D/z63-quick-dark.png" "top bar opens quick panel"
grep -qF 'valeos: quick open net=' "$D/live-serial.log" || { echo "QUICK PANEL NOT LOGGED"; exit 1; }
# Volume + twice: 60 -> 80, saved each time.
python3 tests/qemu_actions.py click 992 324; sleep 0.8
python3 tests/qemu_actions.py click 992 324; sleep 0.8
python3 tests/qemu_actions.py capture "$D/z64-quick-volume.png"
grep -qF 'valeos: volume 80 muted=0' "$D/live-serial.log" || { echo "QUICK VOLUME NOT LOGGED"; exit 1; }
grep 'valeos: settings saved to' "$D/live-serial.log" | tail -1 | grep -qF 'volume=80 muted=0' || { echo "QUICK VOLUME NOT SAVED"; exit 1; }
# Mute with the speaker button in the top bar.
python3 tests/qemu_actions.py click 980 15; sleep 1
python3 tests/qemu_actions.py capture "$D/z65-muted.png"
grep -qF 'valeos: muted=1 volume=80' "$D/live-serial.log" || { echo "MUTE NOT LOGGED"; exit 1; }
grep 'valeos: settings saved to' "$D/live-serial.log" | tail -1 | grep -qF 'muted=1' || { echo "MUTE NOT SAVED"; exit 1; }
# Theme switch in the quick panel: light, no settings app involved.
python3 tests/qemu_actions.py click 1076 406; sleep 1.5
python3 tests/qemu_actions.py capture "$D/z66-quick-light.png"
grep -qF 'valeos: theme light=1 mode=1' "$D/live-serial.log" || { echo "QUICK THEME NOT LOGGED"; exit 1; }
grep 'valeos: settings saved to' "$D/live-serial.log" | tail -1 | grep -qF 'theme=1' || { echo "QUICK THEME NOT SAVED"; exit 1; }
# Notifications off and on again in the quick panel.
python3 tests/qemu_actions.py click 1076 488; sleep 1.5
python3 tests/qemu_actions.py capture "$D/z67-quick-notify-off.png"
grep -qF 'valeos: notify allowed=0' "$D/live-serial.log" || { echo "QUICK NOTIFY OFF NOT LOGGED"; exit 1; }
grep 'valeos: settings saved to' "$D/live-serial.log" | tail -1 | grep -qF 'notify=0' || { echo "QUICK NOTIFY OFF NOT SAVED"; exit 1; }
python3 tests/qemu_actions.py click 956 488; sleep 1.5
grep -qF 'valeos: notify allowed=1' "$D/live-serial.log" || { echo "QUICK NOTIFY ON NOT LOGGED"; exit 1; }
# Network off and on again: the interface is really brought down and up.
python3 tests/qemu_actions.py click 1200 184; sleep 1.5
python3 tests/qemu_actions.py capture "$D/z68-net-off.png"
grep -qF 'valeos: net on=0' "$D/live-serial.log" || { echo "NET OFF NOT LOGGED"; exit 1; }
grep 'valeos: settings saved to' "$D/live-serial.log" | tail -1 | grep -qF 'net=0' || { echo "NET OFF NOT SAVED"; exit 1; }
python3 tests/qemu_actions.py click 1104 184; sleep 1.5
grep -qF 'valeos: net on=1' "$D/live-serial.log" || { echo "NET ON NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/z69-quick-closed.png"
fail_if_same "$D/z68-net-off.png" "$D/z69-quick-closed.png" "Esc closes quick panel"
# The volume bar directly in the top bar: a click sets the value and unmutes.
python3 tests/qemu_actions.py click 928 15; sleep 1
python3 tests/qemu_actions.py capture "$D/z70-topbar-volume.png"
grep -Eq 'valeos: volume [0-9]+ muted=0' "$D/live-serial.log" || { echo "TOPBAR VOLUME NOT LOGGED"; exit 1; }
grep 'valeos: settings saved to' "$D/live-serial.log" | tail -1 | grep -qF 'muted=0' || { echo "TOPBAR VOLUME NOT SAVED"; exit 1; }
# Calendar: taskbar clock, then the top bar clock and date; Esc closes.
python3 tests/qemu_actions.py click 1214 776; sleep 1
python3 tests/qemu_actions.py capture "$D/z71-calendar.png"
fail_if_same "$D/z70-topbar-volume.png" "$D/z71-calendar.png" "taskbar clock opens calendar"
grep -qF 'valeos: calendar open year=' "$D/live-serial.log" || { echo "CALENDAR NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/z72-calendar-closed.png"
python3 tests/qemu_actions.py click 1160 15; sleep 1
python3 tests/qemu_actions.py capture "$D/z73-calendar-top.png"
fail_if_same "$D/z72-calendar-closed.png" "$D/z73-calendar-top.png" "top bar clock opens calendar"
python3 tests/qemu_actions.py key esc; sleep 1
# Light theme desktop with the new bars, then back to dark and check no leftover.
python3 tests/qemu_actions.py click 720 15; sleep 1
python3 tests/qemu_actions.py click 1076 406; sleep 1.5
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/z74-desktop-light.png"
python3 tests/qemu_actions.py click 720 15; sleep 1
python3 tests/qemu_actions.py click 956 406; sleep 1.5
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py capture "$D/z75-desktop-dark.png"

# ---- 0.1.0-beta.13: taskbar previews, context menus, task manager ----
# State: dark theme, taskbar bottom at 48 px, no window open. Open System,
# Hilfe, Dateien and a second Dateien window from the start menu search.
for app in system hilfe dateien dateien; do
  python3 tests/qemu_actions.py click 48 776; sleep 1
  python3 tests/qemu_actions.py click 200 110; sleep 1
  python3 tests/qemu_actions.py type "$app"; sleep 1
  python3 tests/qemu_actions.py key ret; sleep 2
done
python3 tests/qemu_actions.py capture "$D/z76-beta13-windows.png"
# Hover preview: move (no click) onto the System taskbar button -> preview
# panel with title and state. No log line, compared by screenshot.
python3 tests/qemu_actions.py move 196 776; sleep 1
python3 tests/qemu_actions.py capture "$D/z77-preview-single.png"
fail_if_same "$D/z76-beta13-windows.png" "$D/z77-preview-single.png" "hover opens the window preview"
# Hover onto the Dateien button: both Files windows are grouped in one list
# (Dateien 2 on top of the z-order, then Dateien). Taskbar order by window id:
# System (196), Hilfe (402), Dateien (608), Dateien 2 (814).
python3 tests/qemu_actions.py move 608 776; sleep 1
python3 tests/qemu_actions.py capture "$D/z78-preview-group.png"
fail_if_same "$D/z77-preview-single.png" "$D/z78-preview-group.png" "hover groups both Files windows"
# Move up into the preview list (pointer stays inside the 268 px panel at
# x=429..696) and click the second row (Dateien, row centre 560,714): that
# window comes to the front.
python3 tests/qemu_actions.py move 560 714; sleep 1
python3 tests/qemu_actions.py capture "$D/z79-preview-hover-row.png"
python3 tests/qemu_actions.py click 560 714; sleep 2
python3 tests/qemu_actions.py capture "$D/z80-preview-click.png"
grep 'valeos: win focus id=' "$D/live-serial.log" | tail -1 | grep -qF 'id=6' || { echo "PREVIEW CLICK DID NOT FOCUS DATEIEN"; exit 1; }
# Single preview of System: click brings it to the front as well.
python3 tests/qemu_actions.py move 196 776; sleep 1
python3 tests/qemu_actions.py click 300 640; sleep 2
python3 tests/qemu_actions.py capture "$D/z81-preview-focus-system.png"
grep 'valeos: win focus id=' "$D/live-serial.log" | tail -1 | grep -qF 'id=1' || { echo "PREVIEW CLICK DID NOT FOCUS SYSTEM"; exit 1; }
# Right click on a taskbar button: Oeffnen, Minimieren, Maximieren, Schliessen.
# System button at 196: menu x=196 y=568, item centres y=591/633/675/717.
python3 tests/qemu_actions.py rightclick 196 776; sleep 1
python3 tests/qemu_actions.py capture "$D/z82-ctx-taskbar-button.png"
fail_if_same "$D/z81-preview-focus-system.png" "$D/z82-ctx-taskbar-button.png" "taskbar button context menu opens"
# Minimieren on the Dateien 2 button (814) -> dimmed taskbar button.
python3 tests/qemu_actions.py key esc; sleep 0.6
python3 tests/qemu_actions.py rightclick 814 776; sleep 1
python3 tests/qemu_actions.py click 930 633; sleep 1.5
python3 tests/qemu_actions.py capture "$D/z83-taskbar-minimized.png"
fail_if_same "$D/z82-ctx-taskbar-button.png" "$D/z83-taskbar-minimized.png" "taskbar menu minimizes the window"
# Maximieren on the System button (196) -> snap to the full work area.
python3 tests/qemu_actions.py rightclick 196 776; sleep 1
python3 tests/qemu_actions.py click 320 675; sleep 2
python3 tests/qemu_actions.py capture "$D/z84-taskbar-maximized.png"
grep 'valeos: win snap id=1 edge=3' "$D/live-serial.log" | tail -1 | grep -qF 'w=1280' || { echo "TASKBAR MENU MAXIMIZE NOT LOGGED"; exit 1; }
# Schliessen on the same button (System) -> window and button go away.
python3 tests/qemu_actions.py rightclick 196 776; sleep 1
python3 tests/qemu_actions.py click 320 717; sleep 2
python3 tests/qemu_actions.py capture "$D/z85-taskbar-closed.png"
fail_if_same "$D/z84-taskbar-maximized.png" "$D/z85-taskbar-closed.png" "taskbar menu closes the window"
# Free taskbar area at (1000, 776): Task-Manager, Taskleisten-Einstellungen,
# Startmenue anpassen. Three buttons remain: Hilfe (96), Dateien (302),
# Dateien 2 (508); menu x=1000 y=610, item centres y=633/675/717.
python3 tests/qemu_actions.py rightclick 1000 776; sleep 1
python3 tests/qemu_actions.py capture "$D/z86-ctx-taskbar-free.png"
grep 'valeos: ctx popup' "$D/live-serial.log" | tail -1 | grep -qF 'n=3' || { echo "FREE TASKBAR MENU NOT LOGGED"; exit 1; }
python3 tests/qemu_actions.py click 1100 675; sleep 2
python3 tests/qemu_actions.py capture "$D/z87-taskbar-settings.png"
grep -qF 'valeos: taskbar settings' "$D/live-serial.log" || { echo "TASKBAR SETTINGS NOT LOGGED"; exit 1; }
grep 'valeos: recent app=' "$D/live-serial.log" | tail -1 | grep -qF 'app=3' || { echo "TASKBAR SETTINGS DID NOT OPEN SETTINGS"; exit 1; }
# Close Settings again (title bar X) and open the start menu in edit mode.
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py rightclick 1000 776; sleep 1
python3 tests/qemu_actions.py click 1100 717; sleep 1.5
python3 tests/qemu_actions.py capture "$D/z88-start-edit.png"
grep -qF 'valeos: start edit open' "$D/live-serial.log" || { echo "START EDIT NOT LOGGED"; exit 1; }
fail_if_same "$D/z87-taskbar-settings.png" "$D/z88-start-edit.png" "start menu opens in edit mode"
sleep 0.6
# Close the start menu, then open the task manager from the free taskbar menu.
python3 tests/qemu_actions.py key esc; sleep 1
python3 tests/qemu_actions.py rightclick 1000 776; sleep 1
python3 tests/qemu_actions.py click 1100 633; sleep 2
python3 tests/qemu_actions.py capture "$D/z89-taskmanager.png"
grep -qF 'valeos: taskmgr open' "$D/live-serial.log" || { echo "TASK MANAGER NOT LOGGED"; exit 1; }
# The task manager lists Hilfe (row 0, y 273), Dateien (row 1, y 323),
# Dateien 2 (row 2, y 373); "Oeffnen" sits at x 1106. Open Dateien from the list.
python3 tests/qemu_actions.py click 1106 323; sleep 2
python3 tests/qemu_actions.py capture "$D/z90-taskmanager-open.png"
grep 'valeos: win focus id=' "$D/live-serial.log" | tail -1 | grep -qF 'id=6' || { echo "TASK MANAGER DID NOT FOCUS DATEIEN"; exit 1; }

# ---- 0.1.0-beta.14: partition table restore (live system, no backup yet) ----
# Open "Laufwerke" from the start menu search: same window as the installer,
# titled "Laufwerke". No install has run on this live system, so the restore
# page has no backup to show. Window geometry: x=64 y=70 w=1152 h=642,
# content origin (64,112), CW=1152, CH=600.
python3 tests/qemu_actions.py click 48 776; sleep 1
python3 tests/qemu_actions.py click 200 110; sleep 1
python3 tests/qemu_actions.py type laufwerke; sleep 1
python3 tests/qemu_actions.py key ret; sleep 3
python3 tests/qemu_actions.py capture "$D/z91-live-laufwerke.png"
grep 'valeos: recent app=' "$D/live-serial.log" | tail -1 | grep -qF 'app=1' || { echo "LAUFWERKE NOT OPENED (LIVE)"; exit 1; }
# Header button "Wiederherstellen": local x=CW-200..CW-24, y=14..50.
python3 tests/qemu_actions.py click 1104 144; sleep 2
python3 tests/qemu_actions.py capture "$D/z92-live-restore-empty.png"
fail_if_same "$D/z91-live-laufwerke.png" "$D/z92-live-restore-empty.png" "restore page opens from Laufwerke"
# Token field (local 24..364, y=CH-102..CH-62; screen box 89,611-428,648).
# Typing the word without a selected backup keeps the button disabled: a
# click on it starts nothing.
python3 tests/qemu_actions.py click 258 629; sleep 0.5
python3 tests/qemu_actions.py type WIEDERHERSTELLEN; sleep 1
python3 tests/qemu_actions.py capture "$D/z93-live-restore-typed.png"
fail_if_same "$D/z92-live-restore-empty.png" "$D/z93-live-restore-typed.png" "token field accepts typing"
python3 tests/qemu_actions.py click 208 680; sleep 1.5
python3 tests/qemu_actions.py capture "$D/z94-live-restore-ignored.png"
if grep -q 'valeos: restore ' "$D/live-serial.log"; then echo "RESTORE STARTED WITHOUT A SELECTED BACKUP"; exit 1; fi
# "Zurueck" (local 280..440, y=CH-52..CH-12; screen box 345,661-504,700)
# returns to the disk list.
python3 tests/qemu_actions.py click 424 680; sleep 1.5
python3 tests/qemu_actions.py capture "$D/z95-live-restore-back.png"
fail_if_same "$D/z94-live-restore-ignored.png" "$D/z95-live-restore-back.png" "Zurueck returns to the disk list"
# Close the window; the four windows of the beta.13 block stay open.
python3 tests/qemu_actions.py click 87 91; sleep 2
python3 tests/qemu_actions.py capture "$D/z96-live-restore-closed.png"
fail_if_same "$D/z95-live-restore-back.png" "$D/z96-live-restore-closed.png" "Laufwerke window closes"

# ---- 0.1.0-beta.21: screenshot via Print key ----
# The desktop is not locked; Print (KEY_SYSRQ) writes a PPM into ~/Bilder and
# reports it as a notification. Check the serial log and the file list.
python3 tests/qemu_actions.py key sysrq; sleep 1.5
grep -qF 'valeos: screenshot ok=1 path=/home/valeos/Bilder/Bildschirmfoto-' "$D/live-serial.log" || { echo "SCREENSHOT NOT WRITTEN"; exit 1; }
grep -qF 'valeos: notify app="Bildschirmfoto" kind=1' "$D/live-serial.log" || { echo "SCREENSHOT NOT NOTIFIED"; exit 1; }
