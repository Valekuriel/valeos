from pathlib import Path

def rep(path, old, new):
    p = Path(path)
    s = p.read_text()
    assert old in s, (path, old[:60])
    p.write_text(s.replace(old, new, 1))

Path('VERSION').write_text('0.0.32\n')
for name in ('README.md', 'docs/build.md'):
    p = Path(name)
    p.write_text(p.read_text().replace('0.0.31', '0.0.32'))

rep('config/rootfs/usr/lib/valeos/valeos-store.py', '''        empty_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        empty_box.set_valign(Gtk.Align.CENTER)
        empty_box.set_halign(Gtk.Align.CENTER)
        self.empty_label = make_label("No apps match this search.", "empty-label", 0.5)
        empty_box.append(self.empty_label)
        self.content_stack.add_named(empty_box, "empty")''', '''        empty_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        empty_box.set_valign(Gtk.Align.CENTER)
        empty_box.set_halign(Gtk.Align.CENTER)
        self.empty_label = make_label("No apps match this search.", "empty-label", 0.5)
        empty_box.append(self.empty_label)
        self.empty_button = Gtk.Button()
        self.empty_button.add_css_class("card-button")
        self.empty_button.set_halign(Gtk.Align.CENTER)
        self.empty_button.set_valign(Gtk.Align.CENTER)
        self.empty_button_label = make_label("Show all apps", "button-label", 0.5)
        self.empty_button.set_child(self.empty_button_label)
        self.empty_button.connect("clicked", self._on_clear_filters)
        empty_box.append(self.empty_button)
        self.content_stack.add_named(empty_box, "empty")''')

rep('config/rootfs/usr/lib/valeos/valeos-store.py', '''            if not query.strip() and self.selected_filter == "installed":
                self.empty_label.set_label("Nothing installed yet.")
            elif not query.strip() and self.selected_filter == "available":
                self.empty_label.set_label("Every catalog app is installed.")
            elif not query.strip() and self.selected_filter == "popular":
                self.empty_label.set_label("No popular apps match this filter.")
            elif not query.strip() and self.backend_filter != "all":
                self.empty_label.set_label("No apps from this source.")
            else:
                self.empty_label.set_label("No apps match this search.")''', '''            if not query.strip() and self.selected_filter == "installed":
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
                self.empty_button_label.set_label("Clear search and filters")''')

rep('config/rootfs/usr/share/valeos/store/store.css', '''.empty-label {
  color: #b8b0a4;
  font-size: 11pt;
  padding: 40px;
}''', '''.empty-label {
  color: #b8b0a4;
  font-size: 11pt;
  padding: 40px 40px 6px;
}''')

rep('docs/store.md', '''appears in the toolbar. It resets the search, the source filter and the sidebar
filter to **All apps**. Installed apps are listed first in every view (All''', '''appears in the toolbar. It resets the search, the source filter and the sidebar
filter to **All apps**. When no app matches, the empty state also shows a
**Show all apps** or **Clear search and filters** button below the message.
Installed apps are listed first in every view (All''')

rep('build/check-iso.d/80-store.sh', '''\t\t\tgrep -q '_on_clear_filters' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Clear filters' "${TMP_DIR}/store-valeos-store.py"; then
\t\t\tpass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu and Clear filters"
\t\telse
\t\t\tfail "the App Store is missing progress markers, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu or Clear filters"
\t\tfi''', '''\t\t\tgrep -q '_on_clear_filters' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Clear filters' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'empty_button' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Show all apps' "${TMP_DIR}/store-valeos-store.py"; then
\t\t\tpass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters and the empty-state action"
\t\telse
\t\t\tfail "the App Store is missing progress markers, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters or the empty-state action"
\t\tfi''')
print('ok')
