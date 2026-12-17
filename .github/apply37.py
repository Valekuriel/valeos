from pathlib import Path

def rep(path, old, new):
    p = Path(path)
    s = p.read_text()
    assert old in s, (path, old[:60])
    p.write_text(s.replace(old, new, 1))

Path('VERSION').write_text('0.0.37\n')
for name in ('README.md', 'docs/build.md'):
    p = Path(name)
    p.write_text(p.read_text().replace('0.0.36', '0.0.37'))

rep('config/rootfs/usr/lib/valeos/valeos-store.py', '''        refresh = Gtk.Button.new_from_icon_name("view-refresh-symbolic")
        refresh.set_tooltip_text("Refresh installed apps and the list")
        refresh.add_css_class("header-btn")
        refresh.connect("clicked", self._on_refresh)
        header.pack_end(refresh)''', '''        refresh = Gtk.Button.new_from_icon_name("view-refresh-symbolic")
        refresh.set_tooltip_text("Refresh installed apps and the list (Ctrl+R)")
        refresh.add_css_class("header-btn")
        refresh.connect("clicked", self._on_refresh)
        self.refresh_button = refresh
        header.pack_end(refresh)''')

rep('config/rootfs/usr/lib/valeos/valeos-store.py', '''        if keyval in (Gdk.KEY_f, Gdk.KEY_F) and state & Gdk.ModifierType.CONTROL_MASK:
            self.search.grab_focus()
            return True''', '''        if keyval in (Gdk.KEY_f, Gdk.KEY_F) and state & Gdk.ModifierType.CONTROL_MASK:
            self.search.grab_focus()
            return True
        if keyval in (Gdk.KEY_r, Gdk.KEY_R) and state & Gdk.ModifierType.CONTROL_MASK:
            self._on_refresh(self.refresh_button)
            return True''')

rep('docs/store.md', '''The bottom of the sidebar shows **List refreshed: HH:MM**. It is set when the
store opens and updates whenever the refresh button in the header is pressed''', '''The bottom of the sidebar shows **List refreshed: HH:MM**. It is set when the
store opens and updates whenever the refresh button in the header is pressed,
or `Ctrl+R` is pressed,''')

rep('build/check-iso.d/80-store.sh', '''\t\t\tgrep -q 'Search and filters cleared' "${TMP_DIR}/store-valeos-store.py"; then
\t\t\tpass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters, the empty-state action and hint, Esc reset, the clear status and the description search hint"''', '''\t\t\tgrep -q 'Search and filters cleared' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Gdk.KEY_r' "${TMP_DIR}/store-valeos-store.py" &&
\t\t\tgrep -q 'Ctrl+R' "${TMP_DIR}/store-valeos-store.py"; then
\t\t\tpass "the App Store shows install progress, the source filter, Popular, Update, the install queue, the last refresh time, app sizes, the right-click menu, Clear filters, the empty-state action and hint, Esc reset, the clear status, Ctrl+R refresh and the description search hint"''')
print('ok')
