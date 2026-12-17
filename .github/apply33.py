from pathlib import Path

def rep(path, old, new):
    p = Path(path)
    s = p.read_text()
    assert old in s, (path, old[:60])
    p.write_text(s.replace(old, new, 1))

Path('VERSION').write_text('0.0.33\n')
for name in ('README.md', 'docs/build.md'):
    p = Path(name)
    p.write_text(p.read_text().replace('0.0.32', '0.0.33'))

rep('config/rootfs/usr/lib/valeos/valeos-store.py', '''    def _on_clear_filters(self, _button: Gtk.Button) -> None:
        self.search.set_text("")
        self.source_filter.set_selected(0)
        self.backend_filter = "all"
        self.selected_filter = "all"
        self.side_list.select_row(self.side_rows["all"][0])
        self._rebuild()''', '''    def _on_clear_filters(self, _button: Gtk.Button) -> None:
        self._clear_filters()

    def _clear_filters(self) -> None:
        self.search.set_text("")
        self.source_filter.set_selected(0)
        self.backend_filter = "all"
        self.selected_filter = "all"
        self.side_list.select_row(self.side_rows["all"][0])
        self._rebuild()''')

rep('config/rootfs/usr/lib/valeos/valeos-store.py', '''        if keyval == Gdk.KEY_Escape:
            if self.search.get_text():
                self.search.set_text("")
                return True
            if self.search.has_focus():
                self.set_focus(None)
                return True''', '''        if keyval == Gdk.KEY_Escape:
            if self.search.get_text():
                self.search.set_text("")
                return True
            if self.selected_filter != "all" or self.backend_filter != "all":
                self._clear_filters()
                return True
            if self.search.has_focus():
                self.set_focus(None)
                return True''')

rep('docs/store.md', '''focuses the search field, and `Esc` clears the search or leaves the field. The''', '''focuses the search field, and `Esc` clears the search; when the search is
empty, it clears active filters, then leaves the field. The''')

rep('build/check-iso.d/80-store.sh', '''\t\t\tgrep -q 'empty_button' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Show all apps' "${TMP_DIR}/store-valeos-store.py"; then
\t\t\tpass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters and the empty-state action"''', '''\t\t\tgrep -q 'empty_button' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Show all apps' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q '_clear_filters' "${TMP_DIR}/store-valeos-store.py"; then
\t\t\tpass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters, the empty-state action and Esc reset"''')
print('ok')
