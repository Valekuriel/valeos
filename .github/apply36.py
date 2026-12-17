from pathlib import Path

def rep(path, old, new):
    p = Path(path)
    s = p.read_text()
    assert old in s, (path, old[:60])
    p.write_text(s.replace(old, new, 1))

Path('VERSION').write_text('0.0.36\n')
for name in ('README.md', 'docs/build.md'):
    p = Path(name)
    p.write_text(p.read_text().replace('0.0.35', '0.0.36'))

rep('config/rootfs/usr/lib/valeos/valeos-store.py', '''    def _clear_filters(self) -> None:
        self.search.set_text("")
        self.source_filter.set_selected(0)
        self.backend_filter = "all"
        self.selected_filter = "all"
        self.side_list.select_row(self.side_rows["all"][0])
        self._rebuild()''', '''    def _clear_filters(self) -> None:
        self.search.set_text("")
        self.source_filter.set_selected(0)
        self.backend_filter = "all"
        self.selected_filter = "all"
        self.side_list.select_row(self.side_rows["all"][0])
        self._rebuild()
        if not self.busy:
            self._set_status("Search and filters cleared.", error=False, busy=False)''')

rep('docs/store.md', '''When a search finds nothing, a small hint suggests a different word or clearing
the filters. Installed apps are listed first in every view (All''', '''When a search finds nothing, a small hint suggests a different word or clearing
the filters. Clearing the filters or pressing `Esc` shows **Search and filters
cleared.** in the status bar. Installed apps are listed first in every view (All''')

rep('build/check-iso.d/80-store.sh', '''\t\t\tgrep -q 'empty_hint' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Try a different word or clear the filters' "${TMP_DIR}/store-valeos-store.py"; then
\t\t\tpass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters, the empty-state action and hint, Esc reset and the description search hint"''', '''\t\t\tgrep -q 'empty_hint' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Try a different word or clear the filters' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Search and filters cleared' "${TMP_DIR}/store-valeos-store.py"; then
\t\t\tpass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters, the empty-state action and hint, Esc reset, the clear status and the description search hint"''')
print('ok')
