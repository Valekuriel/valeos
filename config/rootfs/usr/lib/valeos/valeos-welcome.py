#!/usr/bin/env python3
"""ValeOS first-start welcome window.

On the first graphical login of an installed system, this window points to
the three first steps: open the App Store, choose a browser and open Settings.
The live session skips it through welcome.sh; the app grid launcher reopens it
at any time with --force.

Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.
"""

from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path

import gi  # noqa: E402

gi.require_version("Gtk", "4.0")
gi.require_version("Gdk", "4.0")
from gi.repository import Gdk, Gtk  # noqa: E402

APP_ID = "org.valeos.Welcome"
CSS_PATH = Path(
    os.environ.get("VALEOS_STORE_CSS", "/usr/share/valeos/store/store.css")
)
CONFIG_DIR = Path(os.environ.get("XDG_CONFIG_HOME") or (Path.home() / ".config")) / "valeos"
STAMP_PATH = CONFIG_DIR / "welcome.conf"


def make_label(text: str, css_class: str = "", xalign: float = 0.0) -> Gtk.Label:
    label = Gtk.Label(label=text)
    label.set_xalign(xalign)
    if css_class:
        label.add_css_class(css_class)
    return label


def make_button(text: str, css_class: str, callback) -> Gtk.Button:
    button = Gtk.Button()
    button.add_css_class(css_class)
    label = make_label(text, "button-label", 0.5)
    button.set_child(label)
    button.connect("clicked", lambda _button: callback())
    return button


def save_stamp() -> None:
    CONFIG_DIR.mkdir(parents=True, exist_ok=True)
    temporary = STAMP_PATH.with_suffix(".tmp")
    temporary.write_text("welcome=done\n", "utf-8")
    temporary.replace(STAMP_PATH)


class WelcomeWindow(Gtk.ApplicationWindow):
    def __init__(self, app: Gtk.Application) -> None:
        super().__init__(application=app)
        self.set_title("Welcome to ValeOS")
        self.set_default_size(820, 560)
        self.add_css_class("browser-window")
        self._load_css()
        self._build_ui()
        self.connect("close-request", self._on_close_request)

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
            print(f"valeos-welcome: CSS error: {error}", file=sys.stderr)
            return
        Gtk.StyleContext.add_provider_for_display(
            display, provider, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION
        )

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
        tag = make_label("WELCOME", "welcome-tag", 1.0)
        tag.set_valign(Gtk.Align.CENTER)
        topbar.append(tag)
        root.append(topbar)

        body = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=14)
        body.set_hexpand(True)
        body.set_vexpand(True)
        body.set_valign(Gtk.Align.CENTER)
        body.set_halign(Gtk.Align.CENTER)
        body.set_margin_start(48)
        body.set_margin_end(48)
        body.set_margin_top(18)
        body.set_margin_bottom(18)

        body.append(make_label("Welcome to ValeOS", "welcome-title", 0.5))
        sub = make_label(
            "A few things to get your desktop ready. You can reopen this window\n"
            "from the app grid at any time.",
            "welcome-sub",
            0.5,
        )
        sub.set_justify(Gtk.Justification.CENTER)
        sub.set_wrap(True)
        body.append(sub)

        steps = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        steps.set_margin_top(8)
        steps.append(
            self._make_step(
                "system-software-install-symbolic",
                "Install apps",
                "Open the App Store to add browsers, tools, games and creative apps.",
                "Open App Store",
                self._open_store,
            )
        )
        steps.append(
            self._make_step(
                "web-browser-symbolic",
                "Choose your browser",
                "Pick the default browser for links and web pages, or change it later.",
                "Choose Browser",
                self._open_browser_setup,
            )
        )
        steps.append(
            self._make_step(
                "emblem-system-symbolic",
                "Make it yours",
                "Change the wallpaper, sound, display and keyboard in Settings.",
                "Open Settings",
                self._open_settings,
            )
        )
        body.append(steps)
        root.append(body)

        footer = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=12)
        footer.add_css_class("welcome-footer")
        note = make_label(
            "This window appears once after the installation.", "footer-note"
        )
        footer.append(note)
        footer_spacer = Gtk.Box()
        footer_spacer.set_hexpand(True)
        footer.append(footer_spacer)
        footer.append(make_button("Close", "welcome-btn", self._finish))
        root.append(footer)

    def _make_step(
        self,
        icon_name: str,
        title: str,
        description: str,
        button_text: str,
        callback,
    ) -> Gtk.Widget:
        row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=14)
        row.add_css_class("app-card")

        tile = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        tile.add_css_class("app-icon")
        tile.set_valign(Gtk.Align.CENTER)
        tile.set_halign(Gtk.Align.CENTER)
        tile.set_size_request(48, 48)
        icon = Gtk.Image.new_from_icon_name(icon_name)
        icon.set_pixel_size(24)
        icon.set_halign(Gtk.Align.CENTER)
        icon.set_valign(Gtk.Align.CENTER)
        tile.append(icon)
        row.append(tile)

        text = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        text.set_hexpand(True)
        text.set_valign(Gtk.Align.CENTER)
        text.append(make_label(title, "app-name"))
        desc = make_label(description, "app-desc")
        desc.set_wrap(True)
        desc.set_max_width_chars(52)
        text.append(desc)
        row.append(text)

        button = make_button(button_text, "welcome-btn", callback)
        button.set_valign(Gtk.Align.CENTER)
        button.set_size_request(170, -1)
        row.append(button)
        return row

    def _launch(self, *command: str) -> None:
        try:
            subprocess.Popen(
                list(command),
                start_new_session=True,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
        except OSError as error:
            print(f"valeos-welcome: cannot start {' '.join(command)}: {error}", file=sys.stderr)
        self._finish()

    def _open_store(self) -> None:
        self._launch("/usr/bin/valeos-store")

    def _open_browser_setup(self) -> None:
        self._launch("/usr/bin/valeos-browser-setup", "--force")

    def _open_settings(self) -> None:
        self._launch("gnome-control-center")

    def _finish(self) -> None:
        save_stamp()
        self.close()

    def _on_close_request(self, _window: Gtk.Window) -> bool:
        save_stamp()
        return False


class WelcomeApp(Gtk.Application):
    def __init__(self) -> None:
        super().__init__(application_id=APP_ID)

    def do_activate(self) -> None:
        window = self.get_active_window()
        if window is None:
            window = WelcomeWindow(self)
        window.present()


def main(argv: list[str]) -> int:
    app = WelcomeApp()
    return app.run([arg for arg in argv if arg != "--force"])


if __name__ == "__main__":
    sys.exit(main(sys.argv))
