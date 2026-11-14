from weakref import ref
from easyvr.common.font import font
from easyvr.control.combobox import combobox
from easyvr.control.label import label
from easyvr.control.screen import screen
from easyvr.control.window import window
from demo.driver.screen_list import get_available_screen_list

class screen_window(window):
    WINDOW_WIDTH = 1024
    WINDOW_HEIGHT = 768
    CONTENT_MARGIN = 24
    SELECTOR_LEFT = 156
    BODY_TOP = 178
    BODY_BOTTOM_MARGIN = 32
    DISPLAY_FONT_SIZE = 20
    SELECTOR_FONT_SIZE = 20
    SELECTOR_ROW_HEIGHT = 32
    STATUS_FONT_SIZE = 18
    TITLE_FONT_SIZE = 20
    SCREEN_BACKGROUND_COLOR = 0x000000FF

    def __init__(self, name):
        super().__init__(name)
        self.title = "Screen viewer"
        self.rect.width = self.WINDOW_WIDTH
        self.rect.height = self.WINDOW_HEIGHT
        self._display_label = label("display_label")
        self._display_label.rect.left = 24
        self._display_label.rect.top = 80
        self._display_label.rect.width = 120
        self._display_label.rect.height = 40
        self._display_label.text = "Display"
        self.control_list.add(self._display_label)
        self._display_selector = combobox("display_selector")
        self._display_selector.rect.left = 156
        self._display_selector.rect.top = 78
        self._display_selector.rect.width = 844
        self._display_selector.rect.height = 44
        self.control_list.add(self._display_selector)
        self._error_label = label("screen_error")
        self._error_label.rect.left = 24
        self._error_label.rect.top = 138
        self._error_label.rect.width = 976
        self._error_label.rect.height = 28
        self._error_label.visible = False
        self.control_list.add(self._error_label)
        self._screen_view = screen("screen_view")
        self._screen_view.background_color = self.SCREEN_BACKGROUND_COLOR
        self.control_list.add(self._screen_view)
        self._screen_option_list = get_available_screen_list()
        self._display_selector.item_list = [f"Screen {screen_id + 1} · {name} ({width} x {height})" for screen_id, name, width, height in self._screen_option_list]
        self._display_selector.enabled = bool(self._screen_option_list)
        owner = ref(self)

        def display_selector_selection_changed(event):
            target = owner()

            if target is not None:
                target.update_screen_selection()

        def screen_view_restored(event):
            target = owner()

            if target is not None:
                target._error_label.visible = False

        def screen_view_unavailable(event):
            target = owner()

            if target is not None:
                target._error_label.text = f"Screen {target._screen_view.screen_id + 1}: unavailable"
                target._error_label.visible = True

        self._display_selector.on_selection_changed += display_selector_selection_changed
        self._screen_view.on_screen_restored += screen_view_restored
        self._screen_view.on_screen_unavailable += screen_view_unavailable

        if self._screen_option_list:
            self._display_selector.selected_index = 0

        self.update_screen_selection()

    def update_layout(self):
        selected_index = self._display_selector.selected_index
        content_width = self.WINDOW_WIDTH - (self.CONTENT_MARGIN * 2)
        content_height = (self.WINDOW_HEIGHT - self.BODY_TOP) - self.BODY_BOTTOM_MARGIN

        if (selected_index >= 0) and (selected_index < len(self._screen_option_list)):
            _, _, content_width, content_height = self._screen_option_list[selected_index]

        window_width = content_width + (self.CONTENT_MARGIN * 2)
        window_height = (content_height + self.BODY_TOP) + self.BODY_BOTTOM_MARGIN
        self.set_size(window_width, window_height)
        self._display_label.rect.left = 24
        self._display_label.rect.top = 80
        self._display_label.rect.width = 120
        self._display_label.rect.height = 40
        self._display_selector.rect.left = self.SELECTOR_LEFT
        self._display_selector.rect.top = 78
        self._display_selector.rect.width = (window_width - self.SELECTOR_LEFT) - self.CONTENT_MARGIN
        self._display_selector.rect.height = 44
        self._error_label.rect.left = self.CONTENT_MARGIN
        self._error_label.rect.top = 138
        self._error_label.rect.width = content_width
        self._error_label.rect.height = 28
        self._screen_view.rect.left = self.CONTENT_MARGIN
        self._screen_view.rect.top = self.BODY_TOP
        self._screen_view.rect.width = content_width
        self._screen_view.rect.height = content_height
        self._display_label.font = font("Segoe UI", self.DISPLAY_FONT_SIZE)
        self._display_selector.font = font("Segoe UI", self.SELECTOR_FONT_SIZE)
        self._display_selector.row_height = self.SELECTOR_ROW_HEIGHT
        self._error_label.font = font("Segoe UI", self.STATUS_FONT_SIZE)
        self.title_font = font("Segoe UI", self.TITLE_FONT_SIZE)

    def update_screen_selection(self):
        selected_index = self._display_selector.selected_index

        if (selected_index < 0) or (selected_index >= len(self._screen_option_list)):
            self._screen_view.visible = False
            self._error_label.text = "No available displays"
            self._error_label.visible = True
            self.update_layout()
            return

        screen_id = self._screen_option_list[selected_index][0]
        self._screen_view.screen_id = screen_id
        self._screen_view.visible = True
        self._error_label.text = f"Screen {screen_id + 1}: unavailable"
        self._error_label.visible = not self._screen_view.screen_available
        self.update_layout()