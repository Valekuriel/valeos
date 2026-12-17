from pathlib import Path

def rep(path, old, new):
    p = Path(path)
    s = p.read_text()
    assert old in s, (path, old[:60])
    p.write_text(s.replace(old, new, 1))

Path('VERSION').write_text('0.0.35\n')
for name in ('README.md', 'docs/build.md'):
    p = Path(name)
    p.write_text(p.read_text().replace('0.0.34', '0.0.35'))

rep('config/rootfs/usr/lib/valeos/valeos-store.py', '''        self.empty_label = make_label("No apps match this search.", "empty-label", 0.5)
        empty_box.append(self.empty_label)
        self.empty_button = Gtk.Button()''', '''        self.empty_label = make_label("No apps match this search.", "empty-label", 0.5)
        empty_box.append(self.empty_label)
        self.empty_hint = make_label(
            "Try a different word or clear the filters.",
            "empty-hint",
            0.5,
        )
        empty_box.append(self.empty_hint)
        self.empty_button = Gtk.Button()''')

rep('config/rootfs/usr/lib/valeos/valeos-store.py', '''            if not query.strip() and self.selected_filter == "installed":
                self.empty_label.set_label("Nothing installed yet.")
                self.empty_button_label.set_label("Show all apps")
            elif not query.strip() and self.selected_filter == "available":
                self.empty_label.set_label("Every catalog app is installed.")
                self.empty_button_label.set_label("Show all apps")
            elif not query.strip() and self.selected_filter == "popular":
                self.empty_label.set_label("No popular apps match this filter.")
                self.empty_button_label.set_label("Show all apps")
            elif not query.strip() and self.backend_filter != "all":
                self.empty_label.set_label("No apps from this source.")
                self.empty_button_label.set_label("Show all apps")
            else:
                self.empty_label.set_label("No apps match this search.")
                self.empty_button_label.set_label("Clear search and filters")''', '''            show_hint = True
            if not query.strip() and self.selected_filter == "installed":
                self.empty_label.set_label("Nothing installed yet.")
                self.empty_button_label.set_label("Show all apps")
                show_hint = False
            elif not query.strip() and self.selected_filter == "available":
                self.empty_label.set_label("Every catalog app is installed.")
                self.empty_button_label.set_label("Show all apps")
                show_hint = False
            elif not query.strip() and self.selected_filter == "popular":
                self.empty_label.set_label("No popular apps match this filter.")
                self.empty_button_label.set_label("Show all apps")
                show_hint = False
            elif not query.strip() and self.backend_filter != "all":
                self.empty_label.set_label("No apps from this source.")
                self.empty_button_label.set_label("Show all apps")
                show_hint = False
            else:
                self.empty_label.set_label("No apps match this search.")
                self.empty_button_label.set_label("Clear search and filters")
            self.empty_hint.set_visible(show_hint)''')

rep('config/rootfs/usr/share/valeos/store/store.css', '''.empty-label {
  color: #b8b0a4;
  font-size: 11pt;
  padding: 40px 40px 6px;
}''', '''.empty-label {
  color: #b8b0a4;
  font-size: 11pt;
  padding: 40px 40px 2px;
}

.empty-hint {
  color: #9a9286;
  font-size: 9pt;
  padding: 0 40px 6px;
}''')

rep('docs/store.md', '''**Show all apps** or **Clear search and filters** button below the message.
Installed apps are listed first in every view (All''', '''**Show all apps** or **Clear search and filters** button below the message.
When a search finds nothing, a small hint suggests a different word or clearing
the filters. Installed apps are listed first in every view (All''')

rep('build/check-iso.d/80-store.sh', '''\t\t\tgrep -q 'Search apps or descriptions' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Search name, description, category or keywords' "${TMP_DIR}/store-valeos-store.py"; then
\t\t\tpass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters, the empty-state action, Esc reset and the description search hint"''', '''\t\t\tgrep -q 'Search apps or descriptions' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Search name, description, category or keywords' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'empty_hint' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Try a different word or clear the filters' "${TMP_DIR}/store-valeos-store.py"; then
\t\t\tpass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters, the empty-state action and hint, Esc reset and the description search hint"''')

rep('build/check-iso.d/80-store.sh', '''\t\t\tgrep -q '#9a9286' "${TMP_DIR}/store-store.css" &&
\t\t\tgrep -q '#a39a8d' "${TMP_DIR}/store-store.css"; then''', '''\t\t\tgrep -q '#9a9286' "${TMP_DIR}/store-store.css" &&
\t\t\tgrep -q '#a39a8d' "${TMP_DIR}/store-store.css" &&
\t\t\tgrep -q 'empty-hint' "${TMP_DIR}/store-store.css"; then''')
print('ok')
