#!/usr/bin/env python3
"""ValeOS App Store.

A flat, dense GTK 4 app in the ValeOS palette (warm dark grays with amber)
that installs curated apps from Ubuntu packages and from Flathub/FlatPark.
It never opens a terminal and shows progress and errors in the window.

Copyright (c) 2026 Valekuriel. MIT licence, see LICENCE.
"""

from __future__ import annotations

import os
import subprocess
import sys
import threading
import time
from collections import deque
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import valeos_store_lib as lib  # noqa: E402

import gi  # noqa: E402

gi.require_version("Gtk", "4.0")
from gi.repository import Gdk, GLib, Gtk, Pango  # noqa: E402

APP_ID = "org.valeos.Store"
CSS_PATH = Path(
    os.environ.get("VALEOS_STORE_CSS", "/usr/share/valeos/store/store.css")
)


def make_label(text: str, css_class: str = "", xalign: float = 0.0) -> Gtk.Label:
    label = Gtk.Label(label=text)
    label.set_xalign(xalign)
    if css_class:
        label.add_css_class(css_class)
    return label


class StoreWindow(Gtk.ApplicationWindow):
    def __init__(self, app: Gtk.Application, catalog: dict) -> None:
        super().__init__(application=app)
        self.catalog = catalog
        self.apps = lib.all_apps(catalog)
        self.app_by_id = {app["id"]: app for app in self.apps}
        self.categories = lib.categories(catalog)
        self.installed = lib.installed_app_ids(self.apps)

        self.selected_filter = "all"
        self.backend_filter = "all"
        self.cards: dict[str, dict] = {}
        self.side_rows: dict[str, tuple[Gtk.ListBoxRow, Gtk.Label]] = {}
        self.busy = False
        self.busy_app: str | None = None
        self.busy_operation: str | None = None
        self.queue: list[str] = []
        self.operation_lines: deque[str] = deque(maxlen=60)
        self.pulse_source = 0
        self.progress_fraction: float | None = None
        self.last_refreshed = time.strftime("%H:%M")

        self.set_title("App Store")
        self.set_default_size(1080, 700)
        self.set_size_request(720, 480)
        self.add_css_class("store-window")

        self._load_css()
        self._build_ui()

        key_controller = Gtk.EventControllerKey()
        key_controller.connect("key-pressed", self._on_key_pressed)
        self.add_controller(key_controller)

        # Select the all-apps entry last, so every widget exists when the
        # row-selected signal fires.
        self.side_list.select_row(self.side_rows["all"][0])

    # -----------------------------------------------------------------
    # Styling
    # -----------------------------------------------------------------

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
            print(f"valeos-store: CSS error: {error}", file=sys.stderr)
            return
        Gtk.StyleContext.add_provider_for_display(
            display, provider, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION
        )

    # -----------------------------------------------------------------
    # Interface
    # -----------------------------------------------------------------

    def _build_ui(self) -> None:
        header = Gtk.HeaderBar()
        header.add_css_class("store-header")
        header.set_show_title_buttons(True)
        title_box = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        title_box.set_valign(Gtk.Align.CENTER)
        mark = make_label("V", "header-mark")
        mark.set_valign(Gtk.Align.CENTER)
        title = make_label("APP STORE", "header-title")
        title_box.append(mark)
        title_box.append(title)
        header.set_title_widget(title_box)

        refresh = Gtk.Button.new_from_icon_name("view-refresh-symbolic")
        refresh.set_tooltip_text("Refresh installed apps and the list (Ctrl+R)")
        refresh.add_css_class("header-btn")
        refresh.connect("clicked", self._on_refresh)
        self.refresh_button = refresh
        header.pack_end(refresh)
        self.set_titlebar(header)

        root = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL)
        root.set_hexpand(True)
        root.set_vexpand(True)
        self.set_child(root)

        # --- sidebar -------------------------------------------------
        sidebar = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        sidebar.add_css_class("sidebar")
        sidebar.set_size_request(194, -1)
        root.append(sidebar)

        brand = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=10)
        brand.set_margin_top(16)
        brand.set_margin_bottom(14)
        brand.set_margin_start(14)
        brand.set_margin_end(12)
        brand_mark = make_label("V", "brand-mark")
        brand_mark.set_valign(Gtk.Align.CENTER)
        brand_text = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=0)
        brand_text.append(make_label("ValeOS", "brand-title"))
        brand_text.append(make_label("APP STORE", "brand-sub"))
        brand.append(brand_mark)
        brand.append(brand_text)
        sidebar.append(brand)

        rule = Gtk.Separator(orientation=Gtk.Orientation.HORIZONTAL)
        rule.add_css_class("sidebar-rule")
        sidebar.append(rule)

        self.side_list = Gtk.ListBox()
        self.side_list.add_css_class("sidebar-list")
        self.side_list.set_selection_mode(Gtk.SelectionMode.SINGLE)
        self.side_list.set_activate_on_single_click(True)
        entries = [("all", "All apps"), ("popular", "Popular"), ("available", "Available")]
        entries += [(category["id"], category["name"]) for category in self.categories]
        entries.append(("installed", "Installed"))
        for key, label_text in entries:
            row = Gtk.ListBoxRow()
            row.set_activatable(True)
            box = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
            box.set_margin_top(9)
            box.set_margin_bottom(9)
            box.set_margin_start(14)
            box.set_margin_end(12)
            label = make_label(label_text, "side-label")
            label.set_hexpand(True)
            count = make_label("", "side-count", 1.0)
            box.append(label)
            box.append(count)
            row.set_child(box)
            self.side_list.append(row)
            self.side_rows[key] = (row, count)
        self.side_list.connect("row-selected", self._on_side_selected)
        sidebar.append(self.side_list)

        spacer = Gtk.Box()
        spacer.set_vexpand(True)
        sidebar.append(spacer)
        footer = make_label(
            "Ubuntu packages + Flatpak\nThe first Flatpak app also downloads a shared runtime.",
            "side-footer",
        )
        footer.set_wrap(True)
        footer.set_max_width_chars(24)
        footer.set_margin_start(14)
        footer.set_margin_end(14)
        footer.set_margin_bottom(4)
        sidebar.append(footer)
        self.refresh_label = make_label(
            f"List refreshed: {self.last_refreshed}",
            "side-footer",
        )
        self.refresh_label.set_margin_start(14)
        self.refresh_label.set_margin_end(14)
        self.refresh_label.set_margin_bottom(14)
        sidebar.append(self.refresh_label)

        # --- main area -----------------------------------------------
        main = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        main.set_hexpand(True)
        main.set_vexpand(True)
        root.append(main)

        toolbar = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=12)
        toolbar.add_css_class("toolbar")
        self.search = Gtk.SearchEntry()
        self.search.set_placeholder_text("Search apps or descriptions...")
        self.search.set_hexpand(True)
        self.search.set_max_width_chars(48)
        self.search.add_css_class("store-search")
        self.search.connect("search-changed", self._on_search_changed)
        self.search.set_tooltip_text("Search name, description, category or keywords (Ctrl+F)")
        toolbar.append(self.search)
        self.source_filter = Gtk.DropDown.new_from_strings(
            ["All sources", "Ubuntu packages", "Flatpak"]
        )
        self.source_filter.set_selected(0)
        self.source_filter.set_valign(Gtk.Align.CENTER)
        self.source_filter.set_tooltip_text("Filter by app source")
        self.source_filter.add_css_class("store-filter")
        self.source_filter.connect("notify::selected", self._on_source_changed)
        toolbar.append(self.source_filter)
        self.count_label = make_label("", "count-label", 1.0)
        self.count_label.set_valign(Gtk.Align.CENTER)
        toolbar.append(self.count_label)
        self.clear_button = Gtk.Button()
        self.clear_button.add_css_class("clear-btn")
        self.clear_button.set_valign(Gtk.Align.CENTER)
        self.clear_button.set_tooltip_text("Clear search and filters")
        self.clear_button.set_child(make_label("Clear filters", "button-label", 0.5))
        self.clear_button.set_visible(False)
        self.clear_button.connect("clicked", self._on_clear_filters)
        toolbar.append(self.clear_button)
        main.append(toolbar)

        self.content_stack = Gtk.Stack()
        self.content_stack.set_hexpand(True)
        self.content_stack.set_vexpand(True)
        main.append(self.content_stack)

        scroller = Gtk.ScrolledWindow()
        scroller.set_hexpand(True)
        scroller.set_vexpand(True)
        scroller.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        scroller.add_css_class("store-scroll")

        self.flow = Gtk.FlowBox()
        self.flow.set_selection_mode(Gtk.SelectionMode.NONE)
        self.flow.set_homogeneous(True)
        self.flow.set_max_children_per_line(2)
        self.flow.set_min_children_per_line(1)
        self.flow.set_row_spacing(10)
        self.flow.set_column_spacing(10)
        self.flow.set_margin_top(6)
        self.flow.set_margin_bottom(18)
        self.flow.set_margin_start(16)
        self.flow.set_margin_end(16)
        self.flow.set_valign(Gtk.Align.START)
        self.flow.set_halign(Gtk.Align.FILL)
        scroller.set_child(self.flow)
        self.content_stack.add_named(scroller, "list")

        empty_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        empty_box.set_valign(Gtk.Align.CENTER)
        empty_box.set_halign(Gtk.Align.CENTER)
        self.empty_label = make_label("No apps match this search.", "empty-label", 0.5)
        empty_box.append(self.empty_label)
        self.empty_hint = make_label(
            "Try a different word or clear the filters.",
            "empty-hint",
            0.5,
        )
        empty_box.append(self.empty_hint)
        self.empty_button = Gtk.Button()
        self.empty_button.add_css_class("card-button")
        self.empty_button.set_halign(Gtk.Align.CENTER)
        self.empty_button.set_valign(Gtk.Align.CENTER)
        self.empty_button_label = make_label("Show all apps", "button-label", 0.5)
        self.empty_button.set_child(self.empty_button_label)
        self.empty_button.connect("clicked", self._on_clear_filters)
        empty_box.append(self.empty_button)
        self.content_stack.add_named(empty_box, "empty")

        self.status_revealer = Gtk.Revealer()
        self.status_revealer.set_reveal_child(False)
        self.status_revealer.set_transition_type(Gtk.RevealerTransitionType.SLIDE_UP)
        status = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=10)
        status.add_css_class("statusbar")
        self.status_spinner = Gtk.Spinner()
        status.append(self.status_spinner)
        self.status_label = make_label("", "status-text")
        self.status_label.set_hexpand(True)
        self.status_label.set_ellipsize(Pango.EllipsizeMode.END)
        status.append(self.status_label)
        self.progress = Gtk.ProgressBar()
        self.progress.set_size_request(150, -1)
        self.progress.set_valign(Gtk.Align.CENTER)
        self.progress.add_css_class("store-progress")
        self.progress.set_visible(False)
        status.append(self.progress)
        self.status_revealer.set_child(status)
        main.append(self.status_revealer)

    # -----------------------------------------------------------------
    # Filtering and cards
    # -----------------------------------------------------------------

    def _on_side_selected(self, _listbox: Gtk.ListBox, row: Gtk.ListBoxRow | None) -> None:
        if row is None:
            return
        for key, (candidate, _count) in self.side_rows.items():
            if candidate == row:
                self.selected_filter = key
                break
        self._rebuild()

    def _on_search_changed(self, _entry: Gtk.SearchEntry) -> None:
        self._rebuild()

    def _on_source_changed(self, dropdown: Gtk.DropDown, _pspec: object) -> None:
        selected = dropdown.get_selected()
        self.backend_filter = {0: "all", 1: "apt", 2: "flatpak"}.get(selected, "all")
        self._rebuild()

    def _update_clear_button(self) -> None:
        if getattr(self, "clear_button", None) is None:
            return
        active = (
            bool(self.search.get_text().strip())
            or self.backend_filter != "all"
            or self.selected_filter != "all"
        )
        self.clear_button.set_visible(active)

    def _on_clear_filters(self, _button: Gtk.Button) -> None:
        self._clear_filters()

    def _clear_filters(self) -> None:
        self.search.set_text("")
        self.source_filter.set_selected(0)
        self.backend_filter = "all"
        self.selected_filter = "all"
        self.side_list.select_row(self.side_rows["all"][0])
        self._rebuild()
        if not self.busy:
            self._set_status("Search and filters cleared.", error=False, busy=False)

    def _on_key_pressed(
        self,
        _controller: Gtk.EventControllerKey,
        keyval: int,
        _keycode: int,
        state: Gdk.ModifierType,
    ) -> bool:
        if keyval in (Gdk.KEY_f, Gdk.KEY_F) and state & Gdk.ModifierType.CONTROL_MASK:
            self.search.grab_focus()
            return True
        if keyval in (Gdk.KEY_r, Gdk.KEY_R) and state & Gdk.ModifierType.CONTROL_MASK:
            self._on_refresh(self.refresh_button)
            return True
        if keyval == Gdk.KEY_Escape:
            if self.search.get_text():
                self.search.set_text("")
                return True
            if self.selected_filter != "all" or self.backend_filter != "all":
                self._clear_filters()
                return True
            if self.search.has_focus():
                self.set_focus(None)
                return True
        return False

    def _mark_refreshed(self) -> None:
        self.last_refreshed = time.strftime("%H:%M")
        if getattr(self, "refresh_label", None) is not None:
            self.refresh_label.set_label(
                f"List refreshed: {self.last_refreshed}"
            )

    def _on_refresh(self, _button: Gtk.Button) -> None:
        if self.busy:
            return
        self.installed = lib.installed_app_ids(self.apps)
        self._rebuild()
        self._mark_refreshed()
        self._set_status(
            f"App list refreshed at {self.last_refreshed}.",
            error=False,
            busy=False,
        )

    def _clear_flow(self) -> None:
        child = self.flow.get_first_child()
        while child is not None:
            next_child = child.get_next_sibling()
            self.flow.remove(child)
            child = next_child

    def _rebuild(self) -> None:
        query = self.search.get_text()
        self._clear_flow()
        self.cards = {}
        visible = lib.visible_apps(
            self.apps,
            self.installed,
            self.selected_filter,
            query,
            self.backend_filter,
        )
        for app in visible:
            self.flow.append(self._make_card(app))

        count = len(visible)
        self.count_label.set_label(f"{count} app" + ("" if count == 1 else "s"))
        if visible:
            self.content_stack.set_visible_child_name("list")
        else:
            show_hint = True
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
            self.empty_hint.set_visible(show_hint)
            self.content_stack.set_visible_child_name("empty")
        self._update_clear_button()
        self._update_side_counts()

    def _update_side_counts(self) -> None:
        for key, (_row, count_label) in self.side_rows.items():
            if key == "all":
                count = len(self.apps)
            elif key == "installed":
                count = len(self.installed)
            elif key == "available":
                count = max(0, len(self.apps) - len(self.installed))
            elif key == "popular":
                count = sum(1 for app in self.apps if app.get("popular") is True)
            else:
                count = sum(1 for app in self.apps if app["category"] == key)
            count_label.set_label(str(count))

    def _icon_image(self, name: str) -> Gtk.Image:
        display = Gdk.Display.get_default()
        theme = Gtk.IconTheme.get_for_display(display) if display is not None else None
        candidates = [name + "-symbolic", name, "package-x-generic-symbolic", "package-x-generic"]
        chosen = candidates[-1]
        if theme is not None:
            for candidate in candidates:
                if theme.has_icon(candidate):
                    chosen = candidate
                    break
        image = Gtk.Image.new_from_icon_name(chosen)
        image.set_pixel_size(24)
        return image

    def _make_card(self, app: dict) -> Gtk.FlowBoxChild:
        cell = Gtk.FlowBoxChild()
        cell.add_css_class("card-cell")
        card = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=11)
        card.add_css_class("app-card")
        if app["id"] in self.installed:
            card.add_css_class("is-installed")

        icon_tile = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        icon_tile.add_css_class("app-icon")
        icon_tile.set_valign(Gtk.Align.START)
        icon_tile.set_size_request(42, 42)
        icon = self._icon_image(app.get("icon") or "package-x-generic")
        icon.set_halign(Gtk.Align.CENTER)
        icon.set_valign(Gtk.Align.CENTER)
        icon_tile.append(icon)
        card.append(icon_tile)

        text = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        text.set_hexpand(True)
        name = make_label(app["name"], "app-name")
        name.set_ellipsize(Pango.EllipsizeMode.END)
        desc = make_label(app["description"], "app-desc")
        desc.set_wrap(True)
        desc.set_wrap_mode(Pango.WrapMode.WORD_CHAR)
        desc.set_lines(2)
        desc.set_ellipsize(Pango.EllipsizeMode.END)
        desc.set_max_width_chars(28)
        source = "Flatpak" if app["backend"] == "flatpak" else "Ubuntu package"
        meta_text = f"{app['category'].upper()}  ·  {source.upper()}"
        if app.get("size"):
            meta_text += f"  ·  ~{app['size']}"
        meta = make_label(meta_text, "pill")
        text.append(name)
        text.append(desc)
        text.append(meta)
        card.append(text)

        right = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=5)
        right.set_valign(Gtk.Align.CENTER)
        right.set_halign(Gtk.Align.END)
        badge = make_label("", "installed-badge", 1.0)
        right.append(badge)
        button = Gtk.Button()
        button.add_css_class("card-button")
        button.set_valign(Gtk.Align.CENTER)
        button.connect("clicked", self._on_card_clicked, app["id"])
        right.append(button)
        update = Gtk.Button()
        update.add_css_class("card-button")
        update.add_css_class("update-btn")
        update.set_valign(Gtk.Align.CENTER)
        update.set_child(make_label("Update", "button-label", 0.5))
        update.connect("clicked", self._on_update_clicked, app["id"])
        right.append(update)
        remove = Gtk.Button()
        remove.add_css_class("card-button")
        remove.add_css_class("remove-btn")
        remove.set_valign(Gtk.Align.CENTER)
        remove.set_child(make_label("Remove", "button-label", 0.5))
        remove.connect("clicked", self._on_remove_clicked, app["id"])
        right.append(remove)
        card.append(right)

        gesture = Gtk.GestureClick()
        gesture.set_button(3)
        gesture.connect("pressed", self._on_card_context_pressed, app["id"], card)
        card.add_controller(gesture)

        cell.set_child(card)
        self.cards[app["id"]] = {
            "cell": cell,
            "card": card,
            "button": button,
            "update": update,
            "remove": remove,
            "badge": badge,
        }
        self._refresh_card(app["id"])
        return cell

    def _refresh_card(self, app_id: str) -> None:
        card = self.cards.get(app_id)
        if card is None:
            return
        installed = app_id in self.installed
        app = self.app_by_id.get(app_id) or {}
        button = card["button"]
        update = card["update"]
        remove = card["remove"]
        badge = card["badge"]
        card_box = card["card"]

        for css_class in ("install-btn", "open-btn", "busy-btn"):
            button.remove_css_class(css_class)
        card_box.remove_css_class("is-installed")

        if self.busy and self.busy_app == app_id:
            if self.busy_operation == "remove":
                text = "Removing..."
                css_class = "busy-btn"
                sensitive = False
            elif self.busy_operation == "update":
                text = "Open"
                css_class = "open-btn"
                sensitive = False
            else:
                text = "Installing..."
                css_class = "busy-btn"
                sensitive = False
        elif installed:
            text = "Open"
            css_class = "open-btn"
            sensitive = not self.busy
        elif app_id in self.queue:
            text = "Queued"
            css_class = "open-btn"
            sensitive = False
        else:
            text = "Install"
            css_class = "install-btn"
            sensitive = not self.busy or self.busy_operation == "install"

        label = make_label(text, "button-label", 0.5)
        label.set_width_chars(11)
        button.set_child(label)
        button.set_sensitive(sensitive)
        button.add_css_class(css_class)
        can_update = installed
        update.set_visible(can_update)
        update.set_sensitive(can_update and not self.busy)
        updating = (
            self.busy
            and self.busy_app == app_id
            and self.busy_operation == "update"
        )
        update.set_child(
            make_label("Updating..." if updating else "Update", "button-label", 0.5)
        )
        remove.set_visible(installed)
        remove.set_sensitive(installed and not self.busy)

        if installed:
            card_box.add_css_class("is-installed")
        badge.set_label("INSTALLED" if installed else "")

    def _refresh_all_cards(self) -> None:
        for app_id in list(self.cards):
            self._refresh_card(app_id)
        self._mark_refreshed()

    # -----------------------------------------------------------------
    # Actions
    # -----------------------------------------------------------------

    def _on_card_clicked(self, _button: Gtk.Button, app_id: str) -> None:
        app = self.app_by_id.get(app_id)
        if app is None:
            return
        if app_id in self.installed:
            if not self.busy:
                self._open_app(app)
        elif self.busy:
            if self.busy_operation == "install":
                self._enqueue_install(app)
        else:
            self._start_install(app)

    def _on_card_context_pressed(
        self,
        _gesture: Gtk.GestureClick,
        _n_press: int,
        _x: float,
        _y: float,
        app_id: str,
        card: Gtk.Widget,
    ) -> None:
        app = self.app_by_id.get(app_id)
        if app is None:
            return
        popover = Gtk.Popover()
        popover.add_css_class("context-menu")
        popover.set_parent(card)
        menu = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=0)
        menu.add_css_class("context-menu-box")
        if app_id in self.installed:
            self._add_context_item(
                menu, popover, "Open", lambda: self._open_app(app)
            )
            self._add_context_item(
                menu,
                popover,
                "Update",
                lambda: self._start_update(app),
                sensitive=not self.busy,
            )
            self._add_context_item(
                menu,
                popover,
                "Remove",
                lambda: self._show_remove_confirm(app),
                sensitive=not self.busy,
            )
        elif self.busy:
            self._add_context_item(
                menu,
                popover,
                "Queue install",
                lambda: self._enqueue_install(app),
                sensitive=(
                    self.busy_operation == "install"
                    and app_id not in self.queue
                    and app_id != self.busy_app
                ),
            )
        else:
            self._add_context_item(
                menu, popover, "Install", lambda: self._start_install(app)
            )
        popover.set_child(menu)
        popover.connect("closed", self._on_context_closed)
        popover.popup()

    def _on_context_closed(self, popover: Gtk.Popover) -> None:
        popover.unparent()

    def _add_context_item(
        self,
        menu: Gtk.Box,
        popover: Gtk.Popover,
        text: str,
        action,
        sensitive: bool = True,
    ) -> None:
        button = Gtk.Button()
        button.add_css_class("context-item")
        button.set_sensitive(sensitive)
        button.set_child(make_label(text, "context-label"))

        def on_clicked(_button: Gtk.Button) -> None:
            popover.popdown()
            action()

        button.connect("clicked", on_clicked)
        menu.append(button)

    def _enqueue_install(self, app: dict) -> None:
        if app["id"] in self.queue or app["id"] == self.busy_app:
            return
        self.queue.append(app["id"])
        self._refresh_card(app["id"])
        current = self.app_by_id.get(self.busy_app or "")
        current_name = current["name"] if current else "the current app"
        self._set_status(
            f"Queued {app['name']} after {current_name} (#{len(self.queue)}).",
            error=False,
            busy=True,
        )

    def _start_next_queued(self) -> None:
        while self.queue:
            next_id = self.queue.pop(0)
            app = self.app_by_id.get(next_id)
            if app is None or next_id in self.installed:
                continue
            self._start_install(app)
            return

    def _on_remove_clicked(self, _button: Gtk.Button, app_id: str) -> None:
        if self.busy:
            return
        app = self.app_by_id.get(app_id)
        if app is None or app_id not in self.installed:
            return
        self._show_remove_confirm(app)

    def _on_update_clicked(self, _button: Gtk.Button, app_id: str) -> None:
        if self.busy:
            return
        app = self.app_by_id.get(app_id)
        if app is None or app_id not in self.installed:
            return
        self._start_update(app)

    def _show_remove_confirm(self, app: dict) -> None:
        dialog = Gtk.Window()
        dialog.set_transient_for(self)
        dialog.set_modal(True)
        dialog.set_title(f"Remove {app['name']}?")
        dialog.set_default_size(500, 220)
        dialog.add_css_class("store-dialog")

        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12)
        box.set_margin_top(18)
        box.set_margin_bottom(16)
        box.set_margin_start(18)
        box.set_margin_end(18)
        box.append(make_label(f"Remove {app['name']}?", "dialog-title"))
        message = make_label(
            f"This removes {app['name']} from this system. "
            "You can install it again from the App Store later.",
            "dialog-body",
        )
        message.set_wrap(True)
        box.append(message)

        buttons = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        buttons.set_halign(Gtk.Align.END)
        buttons.set_valign(Gtk.Align.END)
        buttons.set_vexpand(True)
        cancel = Gtk.Button()
        cancel.add_css_class("open-btn")
        cancel.set_child(make_label("Cancel", "button-label", 0.5))
        cancel.connect("clicked", lambda _button: dialog.close())
        confirm = Gtk.Button()
        confirm.add_css_class("install-btn")
        confirm.set_child(make_label("Remove", "button-label", 0.5))
        confirm.connect("clicked", self._on_remove_confirmed, app, dialog)
        buttons.append(cancel)
        buttons.append(confirm)
        box.append(buttons)

        dialog.set_child(box)
        dialog.present()

    def _on_remove_confirmed(
        self, _button: Gtk.Button, app: dict, dialog: Gtk.Window
    ) -> None:
        dialog.close()
        self._start_remove(app)

    def _open_app(self, app: dict) -> None:
        command = lib.open_command(app)
        if not command:
            self._show_error_dialog(
                f"Cannot open {app['name']}",
                "The App Store has no start command for this app.",
                "",
            )
            return
        try:
            subprocess.Popen(
                command,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
                start_new_session=True,
            )
        except OSError as error:
            self._show_error_dialog(
                f"Cannot start {app['name']}",
                "The start command failed.",
                f"{' '.join(command)}\n{error}",
            )

    def _start_install(self, app: dict) -> None:
        self.busy = True
        self.busy_app = app["id"]
        self.busy_operation = "install"
        self.operation_lines.clear()
        self.progress_fraction = None
        self._refresh_all_cards()
        self._set_status(f"Preparing {app['name']}...", error=False, busy=True)
        thread = threading.Thread(target=self._install_thread, args=(app,), daemon=True)
        thread.start()

    def _install_thread(self, app: dict) -> None:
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
                self._finish_install,
                app["id"],
                127,
                f"Cannot start the install helper: {error}",
            )
            return

        assert process.stdout is not None
        for raw_line in process.stdout:
            for part in raw_line.replace("\r", "\n").splitlines():
                line = part.strip()
                if not line:
                    continue
                if not lib.is_progress_line(line):
                    self.operation_lines.append(line)
                GLib.idle_add(self._show_progress_line, line)
        code = process.wait()
        GLib.idle_add(self._finish_install, app["id"], code, "")

    def _show_progress_line(self, line: str) -> bool:
        if not self.busy:
            return False
        fraction = lib.parse_progress(line)
        text = lib.progress_text(line)
        if fraction is not None:
            self._set_progress(fraction)
            if text:
                self.status_label.set_label(
                    f"{text[:105]}  {int(round(fraction * 100))}%"
                )
        elif text:
            if self.progress_fraction is not None:
                self.status_label.set_label(
                    f"{text[:105]}  {int(round(self.progress_fraction * 100))}%"
                )
            else:
                self.status_label.set_label(text[:130])
        return False

    def _finish_install(self, app_id: str, code: int, message: str) -> bool:
        self.busy = False
        self.busy_app = None
        self.busy_operation = None
        app = self.app_by_id.get(app_id)
        name = app["name"] if app else app_id
        if code == 0:
            self.installed = lib.installed_app_ids(self.apps)
            self.installed.add(app_id)
            self._rebuild()
            self._set_status(f"{name} installed.", error=False, busy=False)
            self._start_next_queued()
            return False

        detail = message or "\n".join(self.operation_lines) or "(no output)"
        friendly = lib.explain_install_failure(
            list(self.operation_lines),
            message or f"The installation failed with exit code {code}.",
        )
        self._refresh_all_cards()
        self._set_status(f"Could not install {name}.", error=True, busy=False)
        self._show_error_dialog(
            f"Could not install {name}",
            friendly,
            detail,
        )
        self._start_next_queued()
        return False

    def _start_remove(self, app: dict) -> None:
        self.busy = True
        self.busy_app = app["id"]
        self.busy_operation = "remove"
        self.operation_lines.clear()
        self.progress_fraction = None
        self._refresh_all_cards()
        self._set_status(f"Removing {app['name']}...", error=False, busy=True)
        thread = threading.Thread(target=self._remove_thread, args=(app,), daemon=True)
        thread.start()

    def _remove_thread(self, app: dict) -> None:
        command = lib.uninstall_command(app)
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
                self._finish_remove,
                app["id"],
                127,
                f"Cannot start the remove helper: {error}",
            )
            return

        assert process.stdout is not None
        for raw_line in process.stdout:
            for part in raw_line.replace("\r", "\n").splitlines():
                line = part.strip()
                if not line:
                    continue
                if not lib.is_progress_line(line):
                    self.operation_lines.append(line)
                GLib.idle_add(self._show_progress_line, line)
        code = process.wait()
        GLib.idle_add(self._finish_remove, app["id"], code, "")

    def _finish_remove(self, app_id: str, code: int, message: str) -> bool:
        self.busy = False
        self.busy_app = None
        self.busy_operation = None
        app = self.app_by_id.get(app_id)
        name = app["name"] if app else app_id
        if code == 0:
            self.installed = lib.installed_app_ids(self.apps)
            self.installed.discard(app_id)
            self._rebuild()
            self._set_status(f"{name} removed.", error=False, busy=False)
            return False

        detail = message or "\n".join(self.operation_lines) or "(no output)"
        friendly = lib.explain_install_failure(
            list(self.operation_lines),
            message or f"The removal failed with exit code {code}.",
        )
        self._refresh_all_cards()
        self._set_status(f"Could not remove {name}.", error=True, busy=False)
        self._show_error_dialog(
            f"Could not remove {name}",
            friendly,
            detail,
        )
        return False

    def _start_update(self, app: dict) -> None:
        self.busy = True
        self.busy_app = app["id"]
        self.busy_operation = "update"
        self.operation_lines.clear()
        self.progress_fraction = None
        self._refresh_all_cards()
        self._set_status(f"Checking updates for {app['name']}...", error=False, busy=True)
        thread = threading.Thread(target=self._update_thread, args=(app,), daemon=True)
        thread.start()

    def _update_thread(self, app: dict) -> None:
        command = lib.update_command(app)
        if command is None:
            GLib.idle_add(
                self._finish_update,
                app["id"],
                127,
                f"{app['name']} is not an Ubuntu package.",
            )
            return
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
                self._finish_update,
                app["id"],
                127,
                f"Cannot start the update helper: {error}",
            )
            return

        assert process.stdout is not None
        for raw_line in process.stdout:
            for part in raw_line.replace("\r", "\n").splitlines():
                line = part.strip()
                if not line:
                    continue
                if not lib.is_progress_line(line):
                    self.operation_lines.append(line)
                GLib.idle_add(self._show_progress_line, line)
        code = process.wait()
        GLib.idle_add(self._finish_update, app["id"], code, "")

    def _finish_update(self, app_id: str, code: int, message: str) -> bool:
        self.busy = False
        self.busy_app = None
        self.busy_operation = None
        app = self.app_by_id.get(app_id)
        name = app["name"] if app else app_id
        if code == 0:
            self.installed = lib.installed_app_ids(self.apps)
            self._rebuild()
            summary = (
                self.operation_lines[-1]
                if self.operation_lines
                else f"{name} is already up to date."
            )
            self._set_status(summary, error=False, busy=False)
            return False

        detail = message or "\n".join(self.operation_lines) or "(no output)"
        friendly = lib.explain_install_failure(
            list(self.operation_lines),
            message or f"The update failed with exit code {code}.",
        )
        self._refresh_all_cards()
        self._set_status(f"Could not update {name}.", error=True, busy=False)
        self._show_error_dialog(
            f"Could not update {name}",
            friendly,
            detail,
        )
        return False

    # -----------------------------------------------------------------
    # Status and errors
    # -----------------------------------------------------------------

    def _set_status(self, text: str, error: bool, busy: bool) -> None:
        self.status_label.set_label(text)
        if error:
            self.status_label.add_css_class("status-error")
        else:
            self.status_label.remove_css_class("status-error")
        self.status_revealer.set_reveal_child(True)
        if busy:
            self.status_spinner.start()
            self.progress.set_visible(True)
            if self.progress_fraction is None:
                self._start_pulse()
            else:
                self._stop_pulse()
                self.progress.set_fraction(self.progress_fraction)
        else:
            self.status_spinner.stop()
            self.progress.set_visible(False)
            self.progress_fraction = None
            self._stop_pulse()

    def _set_progress(self, fraction: float) -> None:
        self.progress_fraction = max(0.0, min(1.0, fraction))
        self._stop_pulse()
        self.progress.set_fraction(self.progress_fraction)

    def _start_pulse(self) -> None:
        self._stop_pulse()

        def tick() -> bool:
            if self.busy:
                self.progress.pulse()
                return True
            self.pulse_source = 0
            return False

        self.pulse_source = GLib.timeout_add(120, tick)

    def _stop_pulse(self) -> None:
        if self.pulse_source:
            GLib.source_remove(self.pulse_source)
            self.pulse_source = 0

    def _show_error_dialog(self, title: str, message: str, details: str) -> None:
        dialog = Gtk.Window()
        dialog.set_transient_for(self)
        dialog.set_modal(True)
        dialog.set_title(title)
        dialog.set_default_size(640, 380)
        dialog.add_css_class("store-dialog")

        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        box.set_margin_top(16)
        box.set_margin_bottom(16)
        box.set_margin_start(16)
        box.set_margin_end(16)
        box.append(make_label(title, "dialog-title"))
        body = make_label(message, "dialog-body")
        body.set_wrap(True)
        box.append(body)

        scroll = Gtk.ScrolledWindow()
        scroll.set_hexpand(True)
        scroll.set_vexpand(True)
        scroll.set_min_content_height(170)
        textview = Gtk.TextView()
        textview.set_editable(False)
        textview.set_cursor_visible(False)
        textview.set_wrap_mode(Gtk.WrapMode.WORD_CHAR)
        textview.add_css_class("error-log")
        textview.get_buffer().set_text(details or "(no output)")
        scroll.set_child(textview)
        box.append(scroll)

        close = Gtk.Button()
        close.set_halign(Gtk.Align.END)
        close.add_css_class("install-btn")
        close.set_child(make_label("Close", "button-label", 0.5))
        close.connect("clicked", lambda _button: dialog.close())
        box.append(close)

        dialog.set_child(box)
        dialog.present()


class StoreApplication(Gtk.Application):
    def __init__(self) -> None:
        super().__init__(application_id=APP_ID, flags=0)
        self.window: Gtk.Window | None = None

    def do_activate(self) -> None:
        if self.window is not None:
            self.window.present()
            return
        try:
            catalog = lib.load_catalog()
        except lib.CatalogError as error:
            window = Gtk.ApplicationWindow(application=self)
            window.set_title("App Store")
            window.set_default_size(560, 240)
            box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
            box.set_margin_top(20)
            box.set_margin_bottom(20)
            box.set_margin_start(20)
            box.set_margin_end(20)
            box.append(make_label("The app catalog cannot be read.", "dialog-title"))
            detail = make_label(str(error), "dialog-body")
            detail.set_wrap(True)
            box.append(detail)
            window.set_child(box)
            self.window = window
        else:
            self.window = StoreWindow(self, catalog)
        self.window.present()


def main(argv: list[str]) -> int:
    app = StoreApplication()
    return app.run(argv)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
