from weakref import ref
from easyvrui.common.rect import rect
from demo.driver.screen_list import get_available_screen_list
from demo.screen_window_ui import screen_window_ui

class screen_window(screen_window_ui):
    def __init__(self, name):
        super().__init__(name)
        screen_rectangle = self.screen_view.rect
        selector_rectangle = self.combobox_display.rect
        status_rectangle = self.label_screen_error.rect
        self._initial_screen_rectangle = rect(screen_rectangle.left, screen_rectangle.top, screen_rectangle.width, screen_rectangle.height)
        self._initial_selector_rectangle = rect(selector_rectangle.left, selector_rectangle.top, selector_rectangle.width, selector_rectangle.height,)
        self._initial_status_rectangle = rect(status_rectangle.left, status_rectangle.top, status_rectangle.width, status_rectangle.height)
        self._horizontal_decoration = self.rect.width - screen_rectangle.width
        self._vertical_decoration = self.rect.height - screen_rectangle.height
        self._selector_right_margin = self.rect.width - (selector_rectangle.left + selector_rectangle.width)
        self._screen_option_list = get_available_screen_list()
        self.combobox_display.item_list = [f"Screen {screen_id + 1} · {name} ({width} x {height})" for screen_id, name, width, height in self._screen_option_list]
        self.combobox_display.enabled = bool(self._screen_option_list)
        owner = ref(self)

        def combobox_display_selection_changed(event):
            target = owner()

            if target is not None:
                target.update_screen_selection()

        def screen_view_restored(event):
            target = owner()

            if target is not None:
                target.label_screen_error.visible = False

        def screen_view_unavailable(event):
            target = owner()

            if target is not None:
                target.label_screen_error.text = f"Screen {target.screen_view.screen_id + 1}: unavailable"
                target.label_screen_error.visible = True

        self.combobox_display.on_selection_changed += combobox_display_selection_changed
        self.screen_view.on_screen_restored += screen_view_restored
        self.screen_view.on_screen_unavailable += screen_view_unavailable

        if self._screen_option_list:
            self.combobox_display.selected_index = 0

        self.update_screen_selection()

    def update_layout(self):
        selected_index = self.combobox_display.selected_index
        content_width = self._initial_screen_rectangle.width
        content_height = self._initial_screen_rectangle.height

        if (selected_index >= 0) and (selected_index < len(self._screen_option_list)):
            _, _, content_width, content_height = self._screen_option_list[selected_index]

        window_width = content_width + self._horizontal_decoration
        window_height = content_height + self._vertical_decoration
        self.set_size(window_width, window_height)
        selector = self._initial_selector_rectangle
        screen_area = self._initial_screen_rectangle
        self.combobox_display.rect = rect(selector.left, selector.top, (window_width - selector.left) - self._selector_right_margin, selector.height,)
        self.label_screen_error.rect = rect(screen_area.left, self._initial_status_rectangle.top, content_width, self._initial_status_rectangle.height,)
        self.screen_view.rect = rect(screen_area.left, screen_area.top, content_width, content_height)

    def update_screen_selection(self):
        selected_index = self.combobox_display.selected_index

        if (selected_index < 0) or (selected_index >= len(self._screen_option_list)):
            self.screen_view.visible = False
            self.label_screen_error.text = "No available displays"
            self.label_screen_error.visible = True
            self.update_layout()
            return

        screen_id = self._screen_option_list[selected_index][0]
        self.screen_view.screen_id = screen_id
        self.screen_view.visible = True
        self.label_screen_error.text = f"Screen {screen_id + 1}: unavailable"
        self.label_screen_error.visible = not self.screen_view.screen_available
        self.update_layout()