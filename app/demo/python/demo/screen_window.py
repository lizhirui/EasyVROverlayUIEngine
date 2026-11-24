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
        frame_rate_rectangle = self.label_frame_rate.rect
        self._initial_screen_rectangle = rect(screen_rectangle.left, screen_rectangle.top, screen_rectangle.width, screen_rectangle.height)
        self._initial_selector_rectangle = rect(selector_rectangle.left, selector_rectangle.top, selector_rectangle.width, selector_rectangle.height,)
        self._initial_status_rectangle = rect(status_rectangle.left, status_rectangle.top, status_rectangle.width, status_rectangle.height)
        self._initial_frame_rate_rectangle = rect(frame_rate_rectangle.left, frame_rate_rectangle.top, frame_rate_rectangle.width, frame_rate_rectangle.height,)
        self._horizontal_decoration = self.rect.width - screen_rectangle.width
        self._vertical_decoration = self.rect.height - screen_rectangle.height
        self._selector_right_margin = self.rect.width - (selector_rectangle.left + selector_rectangle.width)
        self._screen_option_list = get_available_screen_list()
        self.combobox_display.item_list = [f"Screen {screen_id + 1} · {name} ({width} x {height})" for screen_id, name, width, height in self._screen_option_list]
        self.combobox_display.enabled = bool(self._screen_option_list)
        owner = ref(self)

        def window_size_changed(source, event):
            target = owner()

            if target is not None:
                target.resize_display_area()

        self.on_size_changed += window_size_changed

        def combobox_display_selection_changed(source, event):
            target = owner()

            if target is not None:
                target.update_screen_selection()

        def screen_view_restored(source, event):
            target = owner()

            if target is not None:
                target.label_screen_error.visible = False
                target.update_frame_rate()

        def screen_view_unavailable(source, event):
            target = owner()

            if target is not None:
                target.label_screen_error.text = f"Screen {target.screen_view.screen_id + 1}: unavailable"
                target.label_screen_error.visible = True
                target.update_frame_rate()

        def screen_view_frame_rate_changed(source, event):
            target = owner()

            if target is not None:
                target.update_frame_rate()

        self.combobox_display.on_selection_changed += combobox_display_selection_changed
        self.screen_view.on_screen_restored += screen_view_restored
        self.screen_view.on_screen_unavailable += screen_view_unavailable
        self.screen_view.on_capture_frame_rate_changed += screen_view_frame_rate_changed
        self.screen_view.on_render_frame_rate_changed += screen_view_frame_rate_changed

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
        self.resize_display_area()

    def resize_display_area(self):
        current = self.rect
        content_width = max(0, current.width - self._horizontal_decoration)
        content_height = max(0, current.height - self._vertical_decoration)
        selector = self._initial_selector_rectangle
        screen_area = self._initial_screen_rectangle
        status_area = self._initial_status_rectangle
        frame_rate_area = self._initial_frame_rate_rectangle
        right = max(0, current.width - self._selector_right_margin)
        left = min(right, selector.left)
        self.combobox_display.rect = rect(left, selector.top, right - left, selector.height)
        frame_rate_width = min(frame_rate_area.width, content_width // 2)
        status_width = content_width - frame_rate_width
        status_gap = frame_rate_area.left - (status_area.left + status_area.width)
        self.label_screen_error.rect = rect(status_area.left, status_area.top, max(0, status_width - status_gap), status_area.height)
        self.label_frame_rate.rect = rect(status_area.left + status_width, frame_rate_area.top, frame_rate_width, frame_rate_area.height)
        self.screen_view.rect = rect(screen_area.left, screen_area.top, content_width, content_height)

    def update_screen_selection(self):
        selected_index = self.combobox_display.selected_index

        if (selected_index < 0) or (selected_index >= len(self._screen_option_list)):
            self.screen_view.visible = False
            self.label_screen_error.text = "No available displays"
            self.label_screen_error.visible = True
            self.update_frame_rate()
            self.update_layout()
            return

        screen_id = self._screen_option_list[selected_index][0]
        self.screen_view.screen_id = screen_id
        self.screen_view.visible = True
        self.label_screen_error.text = f"Screen {screen_id + 1}: unavailable"
        self.label_screen_error.visible = not self.screen_view.screen_available
        self.update_frame_rate()
        self.update_layout()

    def update_frame_rate(self):
        available = self.screen_view.visible and self.screen_view.screen_available
        capture_rate = self.screen_view.capture_frame_rate if available else 0.0
        render_rate = self.screen_view.render_frame_rate if available else 0.0
        self.label_frame_rate.text = f"Capture {capture_rate:.1f} / Render {render_rate:.1f} FPS"