from pathlib import Path

def rep(path, old, new):
    p = Path(path)
    s = p.read_text()
    assert old in s, (path, old[:60])
    p.write_text(s.replace(old, new, 1))

Path('VERSION').write_text('0.0.34\n')
for name in ('README.md', 'docs/build.md'):
    p = Path(name)
    p.write_text(p.read_text().replace('0.0.33', '0.0.34'))

rep('config/rootfs/usr/lib/valeos/valeos-store.py', '''        self.search.set_placeholder_text("Search apps...")''', '''        self.search.set_placeholder_text("Search apps or descriptions...")''')
rep('config/rootfs/usr/lib/valeos/valeos-store.py', '''        self.search.set_tooltip_text("Search apps (Ctrl+F)")''', '''        self.search.set_tooltip_text("Search name, description, category or keywords (Ctrl+F)")''')

rep('docs/store.md', '''filter (**All sources**, **Ubuntu packages**, **Flatpak**). Search matches the
name, description, category and keywords; every word must match. `Ctrl+F`''', '''filter (**All sources**, **Ubuntu packages**, **Flatpak**). The search field
says **Search apps or descriptions...**; search matches the name, description,
category and keywords, and every word must match. `Ctrl+F`''')

rep('build/check-iso.d/80-store.sh', '''\t\t\tgrep -q 'Show all apps' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q '_clear_filters' "${TMP_DIR}/store-valeos-store.py"; then
\t\t\tpass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters, the empty-state action and Esc reset"''', '''\t\t\tgrep -q 'Show all apps' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q '_clear_filters' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Search apps or descriptions' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Search name, description, category or keywords' "${TMP_DIR}/store-valeos-store.py"; then
\t\t\tpass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters, the empty-state action, Esc reset and the description search hint"''')
print('ok')
