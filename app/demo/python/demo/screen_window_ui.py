from pathlib import Path
import easyvrui

class screen_window_ui(easyvrui.window):
    def __init__(self, name = "screen_window_ui"):
        super().__init__(name)
        self.label_display = easyvrui.label("label_display")
        self.combobox_display = easyvrui.combobox("combobox_display")
        self.label_screen_error = easyvrui.label("label_screen_error")
        self.screen_view = easyvrui.screen("screen_view")
        self.control_list.add(self.label_display)
        self.control_list.add(self.combobox_display)
        self.control_list.add(self.label_screen_error)
        self.control_list.add(self.screen_view)
        self.rect = easyvrui.rect(0, 0, 1024, 768)
        self.title = "Screen viewer"
        self.title_font = easyvrui.font("Segoe UI", 20, False, False)
        self.label_display.font = easyvrui.font("Segoe UI", 20, False, False)
        self.label_display.rect = easyvrui.rect(24, 80, 120, 40)
        self.label_display.text = "Display"
        self.combobox_display.font = easyvrui.font("Segoe UI", 20, False, False)
        self.combobox_display.rect = easyvrui.rect(156, 78, 844, 44)
        self.combobox_display.row_height = 32
        self.label_screen_error.font = easyvrui.font("Segoe UI", 18, False, False)
        self.label_screen_error.rect = easyvrui.rect(24, 138, 976, 28)
        self.label_screen_error.visible = False
        self.screen_view.background_color = 255
        self.screen_view.rect = easyvrui.rect(24, 178, 976, 558)