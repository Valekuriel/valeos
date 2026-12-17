#!/usr/bin/env python3
"""ValeOS first-start browser dialog.

On the first graphical login of a user, a full-screen dialog in the ValeOS
palette asks which browser to use. The chosen browser is installed through the
same helper as the App Store, made the default for links and web pages, and
the choice is saved so the dialog is not shown again for this user.

Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.
"""

from __future__ import annotations

import os
import subprocess
import sys
import threading
from collections import deque
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import valeos_store_lib as lib  # noqa: E402

import gi  # noqa: E402

gi.require_version("Gtk", "4.0")
gi.require_version("Gdk", "4.0")
from gi.repository import Gdk, GLib, Gtk, Pango  # noqa: E402

APP_ID = "org.valeos.BrowserSetup"
CSS_PATH = Path(
    os.environ.get("VALEOS_STORE_CSS", "/usr/share/valeos/store/store.css")
)
CONFIG_DIR = Path(os.environ.get("XDG_CONFIG_HOME") or (Path.home() / ".config")) / "valeos"
STAMP_PATH = CONFIG_DIR / "browser-setup.conf"


def make_label(text: str, css_class: str = "", xalign: float = 0.0) -> Gtk.Label:
    label = Gtk.Label(label=text)
    label.set_xalign(xalign)
    if css_class:
        label.add_css_class(css_class)
    return label


def clear_box(box: Gtk.Box) -> None:
    child = box.get_first_child()
    while child is not None:
        next_child = child.get_next_sibling()
        box.remove(child)
        child = next_child


def make_button(text: str, css_class: str, callback, width_chars: int = 0) -> Gtk.Button:
    button = Gtk.Button()
    button.add_css_class(css_class)
    label = make_label(text, "button-label", 0.5)
    if width_chars:
        label.set_width_chars(width_chars)
    button.set_child(label)
    button.connect("clicked", lambda _button: callback())
    return button


def save_choice(app: dict) -> None:
    CONFIG_DIR.mkdir(parents=True, exist_ok=True)
    temporary = STAMP_PATH.with_suffix(".tmp")
    temporary.write_text(
        "browser={}\nname={}\ndesktop={}\n".format(
            app["id"], app["name"], app.get("desktop", "")
        ),
        "utf-8",
    )
    temporary.replace(STAMP_PATH)


class BrowserSetupWindow(Gtk.ApplicationWindow):
    def __init__(self, app: Gtk.Application, catalog: dict) -> None:
        super().__init__(application=app)
        self.catalog = catalog
        self.choices = lib.browser_choices(catalog)
        self.selected: dict | None = None
        self.current_app: dict | None = None
        self.busy = False
        self.operation_lines: deque[str] = deque(maxlen=60)
        self.pulse_source = 0

        self.set_title("Choose your browser")
        self.set_decorated(False)
        self.set_default_size(1024, 768)
        self.add_css_class("browser-window")

        self._load_css()
        self._build_ui()

    def _load_css(self) -> None:
        settings = Gtk.Settings.get_default()
        if settings is not None:
            settings.set_property("gtk-application-prefer-dark-theme", True)
        display = Gdk.Display.get_default()
        if display is None or not CSS_PATH.is_file():
            return
        provider = Gtk.CssProvider()
        try:
            provider.load_from_path(str(CSS_PATH))
        except Exception as error:  # pragma: no cover - only on broken installs
            print(f"valeos-browser-setup: CSS error: {error}", file=sys.stderr)
            return
        Gtk.StyleContext.add_provider_for_display(
            display, provider, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION
        )

    # -----------------------------------------------------------------
    # Layout
    # -----------------------------------------------------------------

    def _build_ui(self) -> None:
        root = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        root.set_hexpand(True)
        root.set_vexpand(True)
        self.set_child(root)

        topbar = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=12)
        topbar.add_css_class("welcome-top")
        mark = make_label("V", "welcome-brand-mark")
        mark.set_valign(Gtk.Align.CENTER)
        brand = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=0)
        brand.set_valign(Gtk.Align.CENTER)
        brand.append(make_label("ValeOS", "welcome-brand-name"))
        brand.append(make_label("FIRST START", "welcome-brand-sub"))
        topbar.append(mark)
        topbar.append(brand)
        spacer = Gtk.Box()
        spacer.set_hexpand(True)
        topbar.append(spacer)
        tag = make_label("BROWSER SETUP", "welcome-tag", 1.0)
        tag.set_valign(Gtk.Align.CENTER)
        topbar.append(tag)
        root.append(topbar)

        self.stack = Gtk.Stack()
        self.stack.set_transition_type(Gtk.StackTransitionType.CROSSFADE)
        self.stack.set_transition_duration(150)
        self.stack.set_hexpand(True)
        self.stack.set_vexpand(True)
        root.append(self.stack)

        self.stack.add_named(self._build_choose_page(), "choose")
        self.stack.add_named(self._build_progress_page(), "progress")
        self.stack.add_named(self._build_error_page(), "error")
        self.stack.add_named(self._build_done_page(), "done")

        footer = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=12)
        footer.add_css_class("welcome-footer")
        self.footer_left = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        footer.append(self.footer_left)
        footer_spacer = Gtk.Box()
        footer_spacer.set_hexpand(True)
        footer.append(footer_spacer)
        self.footer_right = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=10)
        footer.append(self.footer_right)
        root.append(footer)

        self._set_footer(
            left=[
                make_button(
                    "Set up later", "later-btn", self._on_later, 14
                )
            ],
            right=[
                self.continue_button,
            ],
        )
        self.stack.set_visible_child_name("choose")

    def _build_choose_page(self) -> Gtk.Widget:
        page = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        page.set_valign(Gtk.Align.CENTER)
        page.set_halign(Gtk.Align.CENTER)
        page.set_margin_top(14)
        page.set_margin_bottom(14)
        page.set_margin_start(36)
        page.set_margin_end(36)

        page.append(make_label("Choose your browser", "welcome-title", 0.5))
        sub = make_label(
            "ValeOS can install one browser now and make it the default for links and web pages.\n"
            "You can choose another one later in the App Store.",
            "welcome-sub",
            0.5,
        )
        sub.set_justify(Gtk.Justification.CENTER)
        sub.set_wrap(True)
        page.append(sub)

        self.grid = Gtk.FlowBox()
        self.grid.add_css_class("browser-grid")
        self.grid.set_selection_mode(Gtk.SelectionMode.SINGLE)
        self.grid.set_homogeneous(True)
        self.grid.set_max_children_per_line(4)
        self.grid.set_min_children_per_line(4)
        self.grid.set_row_spacing(10)
        self.grid.set_column_spacing(10)
        self.grid.set_margin_top(14)
        self.grid.set_valign(Gtk.Align.CENTER)
        self.grid.set_halign(Gtk.Align.FILL)
        for app in self.choices:
            self.grid.append(self._make_choice(app))
        self.grid.connect("selected-children-changed", self._on_selection_changed)
        self.grid.connect("child-activated", self._on_child_activated)
        page.append(self.grid)

        self.continue_button = make_button(
            "Install and continue", "welcome-btn", self._on_install_clicked, 20
        )
        self.continue_button.set_sensitive(False)
        return page

    def _build_progress_page(self) -> Gtk.Widget:
        page = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12)
        page.set_valign(Gtk.Align.CENTER)
        page.set_halign(Gtk.Align.CENTER)
        page.set_margin_start(36)
        page.set_margin_end(36)

        self.progress_icon_tile = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        self.progress_icon_tile.add_css_class("browser-icon")
        self.progress_icon_tile.set_halign(Gtk.Align.CENTER)
        self.progress_icon_tile.set_size_request(64, 64)
        self.progress_icon = Gtk.Image.new_from_icon_name("web-browser-symbolic")
        self.progress_icon.set_pixel_size(30)
        self.progress_icon.set_halign(Gtk.Align.CENTER)
        self.progress_icon.set_valign(Gtk.Align.CENTER)
        self.progress_icon_tile.append(self.progress_icon)
        page.append(self.progress_icon_tile)

        self.progress_title = make_label("Installing...", "welcome-title", 0.5)
        page.append(self.progress_title)
        self.progress_status = make_label("Preparing...", "welcome-sub", 0.5)
        self.progress_status.set_ellipsize(Pango.EllipsizeMode.END)
        self.progress_status.set_max_width_chars(70)
        page.append(self.progress_status)

        self.progress_bar = Gtk.ProgressBar()
        self.progress_bar.add_css_class("welcome-progress")
        self.progress_bar.set_size_request(360, -1)
        self.progress_bar.set_halign(Gtk.Align.CENTER)
        page.append(self.progress_bar)

        note = make_label(
            "Flatpak downloads can take a few minutes. Keep this window open.",
            "footer-note",
            0.5,
        )
        page.append(note)
        return page

    def _build_error_page(self) -> Gtk.Widget:
        page = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        page.set_valign(Gtk.Align.CENTER)
        page.set_halign(Gtk.Align.CENTER)
        page.set_margin_start(36)
        page.set_margin_end(36)

        page.append(make_label("The browser was not set up", "welcome-error", 0.5))
        self.error_message = make_label("", "welcome-sub", 0.5)
        self.error_message.set_wrap(True)
        self.error_message.set_justify(Gtk.Justification.CENTER)
        self.error_message.set_max_width_chars(70)
        page.append(self.error_message)

        scroll = Gtk.ScrolledWindow()
        scroll.set_size_request(560, 130)
        scroll.set_policy(Gtk.PolicyType.AUTOMATIC, Gtk.PolicyType.AUTOMATIC)
        self.error_details = Gtk.TextView()
        self.error_details.set_editable(False)
        self.error_details.set_cursor_visible(False)
        self.error_details.set_wrap_mode(Gtk.WrapMode.WORD_CHAR)
        self.error_details.add_css_class("error-log")
        scroll.set_child(self.error_details)
        page.append(scroll)
        return page

    def _build_done_page(self) -> Gtk.Widget:
        page = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12)
        page.set_valign(Gtk.Align.CENTER)
        page.set_halign(Gtk.Align.CENTER)
        page.set_margin_start(36)
        page.set_margin_end(36)

        mark = make_label("✓", "done-mark", 0.5)
        mark.set_halign(Gtk.Align.CENTER)
        mark.set_valign(Gtk.Align.CENTER)
        page.append(mark)
        self.done_title = make_label("Your browser is ready.", "welcome-title", 0.5)
        page.append(self.done_title)
        self.done_sub = make_label("", "welcome-sub", 0.5)
        self.done_sub.set_wrap(True)
        self.done_sub.set_justify(Gtk.Justification.CENTER)
        self.done_sub.set_max_width_chars(60)
        page.append(self.done_sub)
        return page

    def _make_choice(self, app: dict) -> Gtk.FlowBoxChild:
        child = Gtk.FlowBoxChild()
        child.add_css_class("browser-card")
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=5)
        box.set_margin_top(12)
        box.set_margin_bottom(12)
        box.set_margin_start(8)
        box.set_margin_end(8)

        tile = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        tile.add_css_class("browser-icon")
        tile.set_halign(Gtk.Align.CENTER)
        tile.set_size_request(48, 48)
        icon = self._icon_image(app.get("icon") or "web-browser")
        icon.set_halign(Gtk.Align.CENTER)
        icon.set_valign(Gtk.Align.CENTER)
        tile.append(icon)
        box.append(tile)

        name = make_label(app["name"], "browser-name", 0.5)
        name.set_ellipsize(Pango.EllipsizeMode.END)
        box.append(name)
        desc = make_label(app["description"], "browser-desc", 0.5)
        desc.set_wrap(True)
        desc.set_justify(Gtk.Justification.CENTER)
        desc.set_lines(2)
        desc.set_ellipsize(Pango.EllipsizeMode.END)
        desc.set_max_width_chars(20)
        box.append(desc)

        child.set_child(box)
        return child

    def _icon_image(self, name: str) -> Gtk.Image:
        display = Gdk.Display.get_default()
        theme = Gtk.IconTheme.get_for_display(display) if display is not None else None
        candidates = [name + "-symbolic", name, "web-browser-symbolic", "web-browser"]
        chosen = candidates[-1]
        if theme is not None:
            for candidate in candidates:
                if theme.has_icon(candidate):
                    chosen = candidate
                    break
        image = Gtk.Image.new_from_icon_name(chosen)
        image.set_pixel_size(24)
        return image

    # -----------------------------------------------------------------
    # Selection and pages
    # -----------------------------------------------------------------

    def _on_child_activated(self, flowbox: Gtk.FlowBox, child: Gtk.FlowBoxChild) -> None:
        flowbox.select_child(child)

    def _on_selection_changed(self, flowbox: Gtk.FlowBox) -> None:
        selected = flowbox.get_selected_children()
        self.selected = None
        if selected:
            child = selected[0]
            index = child.get_index()
            if 0 <= index < len(self.choices):
                self.selected = self.choices[index]
        self.continue_button.set_sensitive(self.selected is not None and not self.busy)

    def _set_footer(self, left=(), right=()) -> None:
        clear_box(self.footer_left)
        clear_box(self.footer_right)
        for widget in left:
            self.footer_left.append(widget)
        for widget in right:
            self.footer_right.append(widget)

    def _on_later(self) -> None:
        self.close()

    def _on_install_clicked(self) -> None:
        if self.selected is not None and not self.busy:
            self._start_install(self.selected)

    # -----------------------------------------------------------------
    # Install
    # -----------------------------------------------------------------

    def _start_install(self, app: dict) -> None:
        self.busy = True
        self.current_app = app
        self.operation_lines.clear()
        self.continue_button.set_sensitive(False)
        self.progress_title.set_label(f"Installing {app['name']}")
        self.progress_status.set_label("Preparing...")
        self.progress_bar.set_visible(True)
        self.stack.set_visible_child_name("progress")
        self._set_footer(
            left=[make_label(f"Installing {app['name']}...", "footer-note")],
            right=[],
        )
        self._start_pulse()
        thread = threading.Thread(target=self._install_thread, args=(app,), daemon=True)
        thread.start()

    def _install_thread(self, app: dict) -> None:
        try:
            apt = lib.installed_apt_packages()
            flatpak = lib.installed_flatpak_apps()
            already_installed = lib.is_installed(app, apt, flatpak)
        except Exception:
            already_installed = False

        if not already_installed:
            command = lib.install_command(app)
            try:
                process = subprocess.Popen(
                    command,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    text=True,
                    bufsize=1,
                    errors="replace",
                )
            except OSError as error:
                GLib.idle_add(
                    self._install_done,
                    False,
                    f"The install helper could not start: {error}",
                    "",
                )
                return
            assert process.stdout is not None
            for raw_line in process.stdout:
                for part in raw_line.replace("\r", "\n").splitlines():
                    line = part.strip()
                    if not line:
                        continue
                    self.operation_lines.append(line)
                    GLib.idle_add(self._show_progress_line, line)
            code = process.wait()
            if code != 0:
                message = lib.explain_install_failure(
                    list(self.operation_lines),
                    f"The installation failed with exit code {code}.",
                )
                GLib.idle_add(
                    self._install_done,
                    False,
                    message,
                    "",
                )
                return

        desktop_id = app.get("desktop") or ""
        ok, detail = lib.set_default_browser(desktop_id)
        if not ok:
            GLib.idle_add(
                self._install_done,
                False,
                f"{app['name']} is installed, but it could not be set as the default browser.",
                detail,
            )
            return

        try:
            save_choice(app)
        except OSError as error:
            GLib.idle_add(
                self._install_done,
                False,
                "Your browser choice could not be saved.",
                str(error),
            )
            return

        GLib.idle_add(self._install_done, True, "", "")

    def _show_progress_line(self, line: str) -> bool:
        if self.busy:
            self.progress_status.set_label(line[:110])
        return False

    def _install_done(self, ok: bool, message: str, detail: str) -> bool:
        self.busy = False
        self._stop_pulse()
        self.progress_bar.set_visible(False)
        app = self.current_app
        if ok and app is not None:
            self.done_title.set_label(f"{app['name']} is ready.")
            self.done_sub.set_label(
                f"{app['name']} was installed and set as the default browser "
                "for links and web pages."
            )
            self.stack.set_visible_child_name("done")
            self._set_footer(
                left=[],
                right=[make_button("Done", "welcome-btn", self.close, 10)],
            )
            return False

        self.error_message.set_label(message or "The browser could not be installed.")
        body = detail or "\n".join(self.operation_lines) or "(no output)"
        self.error_details.get_buffer().set_text(body)
        self.stack.set_visible_child_name("error")
        self._set_footer(
            left=[make_button("Back", "later-btn", self._go_back, 10)],
            right=[
                make_button(
                    "Try again",
                    "welcome-btn",
                    lambda: self._start_install(app) if app is not None else None,
                    14,
                )
            ],
        )
        return False

    def _go_back(self) -> None:
        if self.busy:
            return
        self.stack.set_visible_child_name("choose")
        self.continue_button.set_sensitive(self.selected is not None)
        self._set_footer(
            left=[make_button("Set up later", "later-btn", self._on_later, 14)],
            right=[self.continue_button],
        )

    def _start_pulse(self) -> None:
        self._stop_pulse()

        def tick() -> bool:
            if self.busy:
                self.progress_bar.pulse()
                return True
            self.pulse_source = 0
            return False

        self.pulse_source = GLib.timeout_add(120, tick)

    def _stop_pulse(self) -> None:
        if self.pulse_source:
            GLib.source_remove(self.pulse_source)
            self.pulse_source = 0


class BrowserSetupApplication(Gtk.Application):
    def __init__(self, forced: bool = False) -> None:
        super().__init__(application_id=APP_ID, flags=0)
        self.forced = forced
        self.window: Gtk.Window | None = None

    def do_activate(self) -> None:
        if STAMP_PATH.exists() and not self.forced:
            self.quit()
            return
        if self.window is not None:
            self.window.present()
            return
        try:
            catalog = lib.load_catalog()
        except lib.CatalogError as error:
            print(f"valeos-browser-setup: {error}", file=sys.stderr)
            self.quit()
            return
        window = BrowserSetupWindow(self, catalog)
        self.window = window
        display = Gdk.Display.get_default()
        if display is not None:
            monitors = display.get_monitors()
            if monitors is not None and monitors.get_n_items() > 0:
                geometry = monitors.get_item(0).get_geometry()
                window.set_default_size(geometry.width, geometry.height)
        window.present()
        window.fullscreen()
        GLib.idle_add(self._ensure_fullscreen, window)

    def _ensure_fullscreen(self, window: Gtk.Window) -> bool:
        if window.get_visible() and not window.is_fullscreen():
            window.fullscreen()
        return False


def main(argv: list[str]) -> int:
    forced = "--force" in argv
    app = BrowserSetupApplication(forced=forced)
    return app.run([arg for arg in argv if arg != "--force"])


if __name__ == "__main__":
    sys.exit(main(sys.argv))
